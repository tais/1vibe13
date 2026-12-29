#include "DedicatedCoopArrival.h"
#include "DedicatedCoopCampaignGroups.h"
#include "DedicatedCoopMissionBootstrap.h"
#include "StrategicGroupHost.h"
#include "Strategic Movement.h"
#include "Strategic Pathing.h"
#include "Map Screen Helicopter.h"
#include "PreBattle Interface.h"
#include "Auto Resolve.h"
#include "Auto Resolve Coop.h"
#include "Queen Command.h"
#include "Creature Spreading.h"
#include "Game Clock.h"
#include "gameloop.h"
#include "screenids.h"
#include "TacticalWorldAdapter.h"
#include "TacticalActor.h"
#include "TacticalEntityHost.h"
#include "Strategic Path Types.h"
#include "Overhead.h"
#include "random.h"
#include "strategicmap.h"
#include "Game Events.h"
#include "Merc Hiring.h"
#include <Engine/Core/SimulationRandom.h>
#include <algorithm>
#include <cstdio>
#include <exception>

extern BOOLEAN gfProcessingGameEvents;
static_assert(CoopSession::CoopCampaignBloodcatLairCode == ENTERING_BLOODCAT_LAIR_CODE,
	"the coordination question names bloodcats by stock's own encounter code");
namespace
{
DedicatedCoopArrivalState* bound = nullptr;
bool arrivalWaitsForMap = false;
std::optional<DedicatedCoopArrivalSaveState> staged;
static_assert(CREATURE_BATTLE_CODE_PREBATTLEINTERFACE == DedicatedCoopArrivalSavedCreatures::PlayersBattle &&
	CREATURE_BATTLE_CODE_AUTORESOLVE == DedicatedCoopArrivalSavedCreatures::OthersBattle &&
	CREATURE_ATTACK_TYPE_BANDIT == DedicatedCoopArrivalSavedCreatures::LastType, "saved attackers name these codes");
static_assert(static_cast<unsigned>(DedicatedCoopArrivalKind::Battle) == 2 &&
	static_cast<unsigned>(DedicatedCoopArrivalKind::MilitiaBattle) == 3 &&
	DedicatedCoopArrivalState::Capacity == DedicatedCoopArrivalSaveMaximumDecisions, "saved arrivals name these kinds");
// What a save and its resume both ask of a decision: its group stands in the
// sector of the decision at this very second, as every answer requires.
bool FitsCampaign(const GROUP* group, std::uint8_t x, std::uint8_t y, std::uint8_t z, std::uint32_t worldSeconds) noexcept
{
	return group && !group->fBetweenSectors && group->ubSectorX == x && group->ubSectorY == y && group->ubSectorZ == z &&
		worldSeconds == GetWorldTotalSeconds();
}
// Only inside a catch: the failure names the step, and what threw in it is for the server's own output.
void TellWhatThrew(const char* step) noexcept
{
	try { throw; }
	catch (const std::exception& error) { std::printf("[dedicated] %s threw: %s\n", step, error.what()); }
	catch (...) { std::printf("[dedicated] %s threw\n", step); }
	std::fflush(stdout);
}
// Nobody arrived: the attack itself has to wait still.
bool AttackWaits(std::uint8_t x, std::uint8_t y, std::uint8_t z, std::uint32_t worldSeconds) noexcept
{
	return !z && worldSeconds == GetWorldTotalSeconds() && CreaturesAreAttacking(x, y);
}
bool SameContext(const DedicatedCoopArrivalDecision& a, const DedicatedCoopArrivalDecision& b) noexcept
{
	return a.kind == b.kind && a.group == b.group && a.dialogGroup == b.dialogGroup &&
		a.worldSeconds == b.worldSeconds && a.x == b.x && a.y == b.y && a.z == b.z &&
		a.encounterCode == b.encounterCode && a.finalDestination == b.finalDestination;
}
bool ValidNpcRoutePaths(const GROUP& group) noexcept
{
	// Native path destruction (Stop) follows links and owns each list
	// separately, and Continue rebuilds the waypoints from the first member's
	// list. Check links and ownership before either: coherent doubly-linked
	// lists can only share a tail if they also share the same head.
	std::array<const PathSt*, 256> heads{};
	std::size_t members = 0;
	for (const auto* member = group.pPlayerList; member; member = member->next)
	{
		const auto* actor = ResolvePlayerGroupMember(member);
		if (!actor || members == heads.size()) return false;
		const auto* head = actor->strategicPath().head();
		if (head && std::find(heads.begin(), heads.begin() + members, head) != heads.begin() + members) return false;
		heads[members++] = head;
		const PathSt* previous = nullptr;
		std::size_t nodes = 0;
		for (const auto* path = head; path; path = path->pNext)
		{
			if (++nodes > 1024 || path->pPrev != previous) return false;
			previous = path;
		}
	}
	return true;
}

// Exactly one ordinary arrival event stands for the group, at the minute the
// group itself expects: what the checkpoint's own group check asks for.
bool ArrivesOnceAt(const GROUP& group, std::uint32_t minute) noexcept
{
	unsigned arrivals = 0, exact = 0;
	for (const STRATEGICEVENT* event = GetStrategicEventListHead(); event; event = event->next)
		if (event->ubCallbackID == EVENT_GROUP_ARRIVAL && static_cast<UINT8>(event->uiParam) == group.ubGroupID)
		{
			++arrivals;
			exact += event->uiTimeStamp == minute * 60 && event->ubEventType == ONETIME_EVENT && !event->ubFlags;
		}
	return group.fBetweenSectors && group.uiArrivalTime == minute && arrivals == 1 && exact == 1;
}

// No player group (alive, unconscious or empty vehicle) stands in the sector.
// Stock leaves out a group of prisoners or the dead wherever it looks for one.
bool NoPlayerGroupInSector(std::uint8_t x, std::uint8_t y) noexcept
{
	for (GROUP* group = gpGroupList; group; group = group->next)
		if (group->usGroupTeam == OUR_TEAM && group->ubGroupSize && !group->fBetweenSectors &&
			group->ubSectorX == x && group->ubSectorY == y && !group->ubSectorZ && !GroupHasInTransitDeadOrPOWMercs(group)) return false;
	return true;
}

bool ValidBattleEntryPaths(const CoopSession::CoopCampaignGroups& groups) noexcept
{
	// Capture already bounded all groups, members and waypoint chains. Validate
	// ownership across groups as well: shared tails would double-free native
	// waypoints, and coherent doubly linked paths can only alias at their heads.
	std::array<const WAYPOINT*, CoopSession::MaximumCoopCampaignGroups> tails{};
	std::array<const PathSt*, CoopSession::MaximumCoopCampaignGroupMembers> heads{};
	std::size_t nativeGroups = 0;
	for (const GROUP* group = gpGroupList; group; group = group->next)
	{
		if (nativeGroups == tails.size()) return false;
		std::size_t nodes = 0;
		for (const auto* waypoint = group->pWaypoints; waypoint; waypoint = waypoint->next)
		{
			if (++nodes > 1024) return false;
			tails[nativeGroups] = waypoint;
		}
		if (tails[nativeGroups] && std::find(tails.begin(), tails.begin() + nativeGroups, tails[nativeGroups]) != tails.begin() + nativeGroups) return false;
		++nativeGroups;
	}
	for (std::size_t i = 0; i < groups.groupCount; ++i)
	{
		const auto& group = groups.groups[i];
		if (group.betweenSectors || group.x != gubPBSectorX || group.y != gubPBSectorY || group.z != gubPBSectorZ) continue;
		// Their own group may have stayed where the prisoners or the dead were lost.
		if (GROUP* const native = ResolveJa2StrategicGroup(group.id); native && GroupHasInTransitDeadOrPOWMercs(native)) continue;
		if (!group.vehicle && group.transportationMask != FOOT) return false;
		for (std::size_t j = group.firstMember; j < group.firstMember + group.memberCount; ++j)
		{
			const auto* actor = ResolveJa2TacticalEntity(groups.members[j].actor);
			if (!actor || actor->deployment().isBetweenSectors() || actor->deployment().sectorX() != group.x ||
				actor->deployment().sectorY() != group.y || actor->deployment().sectorZ() != group.z) return false;
		}
	}
	for (std::size_t i = 0; i < groups.memberCount; ++i)
	{
		const auto* actor = ResolveJa2TacticalEntity(groups.members[i].actor);
		if (!actor) return false;
		heads[i] = actor->strategicPath().head();
		if (heads[i] && std::find(heads.begin(), heads.begin() + i, heads[i]) != heads.begin() + i) return false;
		const PathSt* previous = nullptr;
		std::size_t nodes = 0;
		for (const auto* path = heads[i]; path; path = path->pNext)
		{
			if (++nodes > 1024 || path->pPrev != previous) return false;
			previous = path;
		}
	}
	return true;
}

void ReadOutcome(const DedicatedCoopArrivalDecision& pending, NativeHeadlessAutoResolveResult result,
	const NativeHeadlessAutoResolveSummary& summary, DedicatedCoopMilitiaBattleOutcome& outcome) noexcept
{
	outcome = {};
	outcome.x = pending.x; outcome.y = pending.y;
	outcome.held = result == NativeHeadlessAutoResolveResult::Victory;
	outcome.militia = summary.militia; outcome.militiaLost = summary.militiaLost;
	outcome.enemies = summary.enemies; outcome.enemiesKilled = summary.enemiesKilled;
	outcome.mercs = summary.mercs; outcome.mercsKilled = summary.mercsKilled;
	outcome.captured = result == NativeHeadlessAutoResolveResult::Captured;
	outcome.battleSeconds = summary.battleSeconds;
	outcome.sectorLost = summary.sectorLost;
}
}

DedicatedCoopArrivalState::~DedicatedCoopArrivalState() { UnbindDedicatedCoopArrivalState(*this); }
bool DedicatedCoopArrivalState::captureObservation(CoopSession::CoopCampaignArrival& output) const noexcept
{
	using namespace CoopSession;
	CoopCampaignArrival captured;
	if (failure_ && !count_) return false;
	if (const auto* decision = front(); decision && decision->kind != DedicatedCoopArrivalKind::MilitiaBattle)
	{
		// A militia battle is resolved by the server on its next frame; it has
		// no player choice to show.
		captured.decision = decision->id;
		switch (decision->kind)
		{
			case DedicatedCoopArrivalKind::WildernessNpc: captured.kind = CoopCampaignArrivalKind::WildernessNpc; break;
			case DedicatedCoopArrivalKind::CoordinateAttack: captured.kind = CoopCampaignArrivalKind::CoordinateAttack; break;
			case DedicatedCoopArrivalKind::Battle: captured.kind = CoopCampaignArrivalKind::Battle; break;
			default: return false;
		}
		captured.stage = failure_ ? CoopCampaignArrivalStage::Failed :
			captured.kind == CoopCampaignArrivalKind::Battle ? battleStage_ : CoopCampaignArrivalStage::Pending;
		captured.x = decision->x; captured.y = decision->y; captured.z = decision->z;
		captured.pendingCount = static_cast<std::uint16_t>(count_);
		captured.finalDestination = decision->finalDestination;
		if (captured.kind == CoopCampaignArrivalKind::WildernessNpc) captured.squad = decision->squad;
		if (captured.kind == CoopCampaignArrivalKind::CoordinateAttack)
		{
			captured.severalSquads = decision->severalSquads;
			captured.encounterCode = decision->encounterCode == CoopCampaignBloodcatLairCode ? CoopCampaignBloodcatLairCode : 0;
		}
		if (captured.kind == CoopCampaignArrivalKind::Battle)
			captured.encounterCode = battlePrepared_ ? battlePreparation_.encounterCode : decision->encounterCode;
		if (captured.stage == CoopCampaignArrivalStage::Prepared)
		{
			if (!battlePrepared_ || battlePreparation_.involvedMercs > 256 || battlePreparation_.uninvolvedMercs > 256) return false;
			captured.involvedMercs = static_cast<std::uint16_t>(battlePreparation_.involvedMercs);
			captured.uninvolvedMercs = static_cast<std::uint16_t>(battlePreparation_.uninvolvedMercs);
			captured.nativeAutoResolve = battlePreparation_.actions.autoResolve;
			captured.nativeEnterSector = battlePreparation_.actions.enterSector;
			captured.nativeRetreat = battlePreparation_.actions.retreat;
			captured.nativePlacement = battlePreparation_.actions.tacticalPlacement;
			if (battlePreparation_.enemies > 0xFFFF || (!battlePreparation_.enemiesKnown && battlePreparation_.enemies)) return false;
			captured.enemiesKnown = battlePreparation_.enemiesKnown;
			captured.enemies = static_cast<std::uint16_t>(battlePreparation_.enemies);
			// CODE_MAXIMUM_NUMBER_OF_REBELS bounds a sector's militia far below this.
			captured.militia = static_cast<std::uint8_t>(std::min<std::uint32_t>(battlePreparation_.militia, 255));
		}
	}
	if (!ValidCoopCampaignArrival(captured)) return false;
	output = captured;
	return true;
}

void DedicatedCoopArrivalState::reset() noexcept
{
	if (bound == this && battlePreparationStarted_) ResetHeadlessPreBattle();
	decisions_ = {}; count_ = 0; failure_ = nullptr;
	establishedAimArrivals_ = false;
	battlePreparation_ = {}; battlePreparationStarted_ = battlePrepared_ = fighting_ = false;
	preparedGroups_ = {};
	battleStage_ = CoopSession::CoopCampaignArrivalStage::Pending;
}

void DedicatedCoopArrivalState::consumeFought() noexcept
{
	std::move(decisions_.begin() + 1, decisions_.begin() + count_, decisions_.begin());
	decisions_[--count_] = {};
	// The battle took its time, and stock runs no event meanwhile: what arrived with it
	// is still here, and can only be answered at the present minute.
	for (std::size_t i = 0; i < count_; ++i) decisions_[i].worldSeconds = GetWorldTotalSeconds();
}
bool DedicatedCoopArrivalsSavable() noexcept { return bound && bound->savable(); }

bool CaptureDedicatedCoopArrivals(std::optional<DedicatedCoopArrivalSaveState>& output) noexcept
{
	output.reset();
	if (!DedicatedCoopArrivalDecisionPending()) return true;
	if (!bound->savable()) return false;
	try
	{
		DedicatedCoopArrivalSaveState saved;
		saved.encounterCode = GetEnemyEncounterCode();
		saved.highPotentialForAmbush = gfHighPotentialForAmbush != FALSE;
		saved.autoAmbush = gfAutoAmbush != FALSE; saved.cantRetreat = gfCantRetreatInPBI != FALSE;
		saved.prepared = bound->battlePrepared_;
		if (saved.prepared) saved.preparation = bound->battlePreparation_;
		for (std::size_t i = 0; i < bound->count_; ++i)
		{
			const auto& pending = bound->decisions_[i];
			const GROUP* group = pending.group.valid() ? ResolveJa2StrategicGroup(pending.group) : nullptr;
			const GROUP* dialog = pending.dialogGroup.valid() ? ResolveJa2StrategicGroup(pending.dialogGroup) : nullptr;
			if (pending.withoutGroup())
			{
				if (!AttackWaits(pending.x, pending.y, pending.z, pending.worldSeconds)) return false;
			}
			else if (!FitsCampaign(group, pending.x, pending.y, pending.z, pending.worldSeconds) ||
				(pending.dialogGroup.valid() && !FitsCampaign(dialog, pending.x, pending.y, pending.z, pending.worldSeconds)))
				return false;
			DedicatedCoopArrivalSavedDecision decision;
			decision.kind = static_cast<std::uint8_t>(pending.kind);
			decision.group = group ? group->ubGroupID : 0; decision.dialogGroup = dialog ? dialog->ubGroupID : 0;
			decision.reinforcement = static_cast<std::uint8_t>(pending.reinforcement);
			decision.x = pending.x; decision.y = pending.y; decision.z = pending.z;
			decision.encounterCode = pending.encounterCode; decision.squad = pending.squad;
			decision.finalDestination = pending.finalDestination; decision.severalSquads = pending.severalSquads;
			decision.justRetreated = pending.justRetreated;
			decision.highPotentialForAmbush = pending.highPotentialForAmbush;
			decision.autoAmbush = pending.autoAmbush; decision.cantRetreat = pending.cantRetreat;
			decision.worldSeconds = pending.worldSeconds;
			saved.decisions.push_back(decision);
			if (CreaturesAreAttacking(pending.x, pending.y) && !pending.z)
				saved.creatures = {gubNumCreaturesAttackingTown, gubSectorIDOfCreatureAttack, guCreatureAttackType,
					gubCreatureBattleCode, gsCreatureInsertionCode, gsCreatureInsertionGridNo};
		}
		if (!ValidDedicatedCoopArrivalSaveState(saved)) return false;
		output = std::move(saved);
		return true;
	}
	catch (...) { return false; }
}

void StageDedicatedCoopArrivals(std::optional<DedicatedCoopArrivalSaveState>&& saved) noexcept { staged = std::move(saved); }

void AdoptStagedDedicatedCoopArrivals(DedicatedCoopArrivalState& state) noexcept
{
	if (!staged) return;
	const auto saved = std::move(*staged);
	staged.reset();
	const auto refuse = [&]() { state.failure_ = "the saved arrival decisions do not fit the loaded campaign"; };
	CoopSession::CoopCampaignGroups groups;
	if (state.count_ || state.failure_ || !ValidDedicatedCoopArrivalSaveState(saved) ||
		CaptureDedicatedCoopCampaignGroups(groups)) return refuse();
	SetEnemyEncounterCode(saved.encounterCode);
	gfHighPotentialForAmbush = saved.highPotentialForAmbush; gfAutoAmbush = saved.autoAmbush;
	gfCantRetreatInPBI = saved.cantRetreat;
	if (saved.creatures.number)
	{
		ResetCreatureAttackVariables();
		gubNumCreaturesAttackingTown = saved.creatures.number;
		gubSectorIDOfCreatureAttack = saved.creatures.sector;
		guCreatureAttackType = saved.creatures.type;
		gubCreatureBattleCode = saved.creatures.battleCode;
		gsCreatureInsertionCode = saved.creatures.insertionCode;
		gsCreatureInsertionGridNo = saved.creatures.insertionGridNo;
	}
	for (const auto& decision : saved.decisions)
	{
		DedicatedCoopArrivalDecision pending;
		pending.kind = static_cast<DedicatedCoopArrivalKind>(decision.kind);
		if (decision.group) pending.group = GetJa2StrategicGroupId(decision.group);
		if (decision.dialogGroup) pending.dialogGroup = GetJa2StrategicGroupId(decision.dialogGroup);
		if (!decision.group && !AttackWaits(decision.x, decision.y, decision.z, decision.worldSeconds)) return refuse();
		if (decision.group &&
			!FitsCampaign(ResolveJa2StrategicGroup(pending.group), decision.x, decision.y, decision.z, decision.worldSeconds)) return refuse();
		if (decision.dialogGroup && !FitsCampaign(ResolveJa2StrategicGroup(pending.dialogGroup), decision.x, decision.y,
				decision.z, decision.worldSeconds)) return refuse();
		pending.worldSeconds = decision.worldSeconds;
		pending.x = decision.x; pending.y = decision.y; pending.z = decision.z;
		pending.encounterCode = decision.encounterCode; pending.squad = decision.squad;
		pending.finalDestination = decision.finalDestination; pending.severalSquads = decision.severalSquads;
		pending.justRetreated = decision.justRetreated;
		pending.highPotentialForAmbush = decision.highPotentialForAmbush;
		pending.autoAmbush = decision.autoAmbush; pending.cantRetreat = decision.cantRetreat;
		pending.reinforcement = static_cast<NativePreBattleReinforcement>(decision.reinforcement);
		pending.id = state.nextId_++;
		state.decisions_[state.count_++] = pending;
	}
	if (saved.prepared)
	{
		if (!RestoreHeadlessPreBattle(*ResolveJa2StrategicGroup(state.decisions_[0].group), saved.preparation)) return refuse();
		state.battlePreparation_ = saved.preparation;
		state.preparedGroups_ = groups;
		state.battlePreparationStarted_ = state.battlePrepared_ = true;
		state.battleStage_ = CoopSession::CoopCampaignArrivalStage::Prepared;
	}
	InterruptTime(); StopTimeCompression(); PauseGame();
}

bool BindDedicatedCoopArrivalState(DedicatedCoopArrivalState& state) noexcept
{
	if (bound && bound != &state) return false;
	bound = &state;
	AdoptStagedDedicatedCoopArrivals(state);
	return true;
}
void UnbindDedicatedCoopArrivalState(DedicatedCoopArrivalState& state) noexcept
{
	if (bound != &state) return;
	if (state.battlePreparationStarted_) ResetHeadlessPreBattle();
	bound = nullptr;
	arrivalWaitsForMap = false;
}

bool DedicatedCoopArrivalsKept() noexcept { return bound != nullptr; }

bool PostponeDedicatedCoopArrivalForMap(GROUP* group) noexcept
{
	if (!bound || !group || IsDedicatedCoopStarterMissionMapReady() || GetCurrentScreen() != GAME_SCREEN ||
		!IsJa2TacticalWorldLoaded() || IsJa2TacticalCombatActive() || gTacticalStatus.fEnemyInSector)
		return false;
	// One game minute: the clock holds while the players return, so the
	// arrival happens on the map once time runs again. No random draw.
	group->uiArrivalTime += 1;
	if (!AddStrategicEvent(EVENT_GROUP_ARRIVAL, group->uiArrivalTime, group->ubGroupID)) return false;
	arrivalWaitsForMap = true;
	std::printf("[dedicated] battle arrival waits for the map: group=%u; team=%u; sector=%u,%u,%u; world=%d,%d,%d; minute=%u\n",
		static_cast<unsigned>(group->ubGroupID), static_cast<unsigned>(group->usGroupTeam),
		static_cast<unsigned>(group->ubNextX), static_cast<unsigned>(group->ubNextY), static_cast<unsigned>(group->ubSectorZ),
		static_cast<int>(gWorldSectorX), static_cast<int>(gWorldSectorY), static_cast<int>(gbWorldSectorZ),
		static_cast<unsigned>(group->uiArrivalTime));
	std::fflush(stdout);
	return true;
}

bool DedicatedCoopArrivalJoinsLoadedBattle(const GROUP* group) noexcept
{
	return bound && group && group->usGroupTeam != OUR_TEAM && IsJa2TacticalWorldLoaded() &&
		gTacticalStatus.fEnemyInSector && gbWorldSectorZ == 0 && group->ubSectorZ == 0 &&
		group->ubSectorX == gWorldSectorX && group->ubSectorY == gWorldSectorY;
}

bool DedicatedCoopArrivalWaitsForMap() noexcept
{
	if (arrivalWaitsForMap && IsDedicatedCoopStarterMissionMapReady()) arrivalWaitsForMap = false;
	return arrivalWaitsForMap;
}

void SettleDedicatedCoopArrivalMapWait() noexcept
{
	(void)DedicatedCoopArrivalWaitsForMap();
}

DedicatedCoopAimLandingWait PostponeDedicatedCoopAimLanding(const CampaignAimArrivalRequest& request) noexcept
{
	using Wait = DedicatedCoopAimLandingWait;
	if (!bound) return Wait::Arrive;
	// Stock lands a merc where the landing zone is now, not where it was at the
	// hire (MercArrivesCallback). The zone can have moved without them: by stock
	// when the enemy takes its airspace (UpdateAirspaceControl), or by a script.
	// The checked landing refuses a merc bound for the old place, and that
	// refusal ends the campaign server.
	UpdateAnyInTransitMercsWithGlobalArrivalSector();
	const auto path = ClassifyCampaignAimLanding(CaptureCampaignAimLandingState());
	if (path != CampaignAimLandingPath::WaitForMap && path != CampaignAimLandingPath::WaitForBattle &&
		!CampaignAimArrivalOverdue(request)) return Wait::Arrive;
	const auto postponed = PostponeAimMercArrivalChecked(request);
	if (!postponed)
	{
		std::fprintf(stderr, "[dedicated] AIM landing could not wait: code=%u; mutation=%u\n",
			static_cast<unsigned>(postponed.error), postponed.mutationMayHaveStarted ? 1u : 0u);
		return Wait::Refused;
	}
	// Into the loaded sector: the runtime's hold and shared return to the map
	// follow this flag, and the landing then happens worldless, as stock's
	// strategic placement. A battle needs nothing: the landing comes due again.
	// Nor does an overdue landing elsewhere: it lands at the booked minute.
	if (postponed.path == CampaignAimLandingPath::WaitForMap) arrivalWaitsForMap = true;
	std::printf("[dedicated] AIM landing waits for the %s: actor=%u:%u; landing=%d,%d; world=%d,%d,%d; "
		"minute=%u->%u; contract-end=%d; overdue=%u\n",
		postponed.path == CampaignAimLandingPath::WaitForMap ? "map" :
		postponed.path == CampaignAimLandingPath::WaitForBattle ? "battle" : "next minute",
		static_cast<unsigned>(postponed.actor.slot), static_cast<unsigned>(postponed.actor.incarnation),
		static_cast<int>(gsMercArriveSectorX), static_cast<int>(gsMercArriveSectorY),
		static_cast<int>(gWorldSectorX), static_cast<int>(gWorldSectorY), static_cast<int>(gbWorldSectorZ),
		static_cast<unsigned>(postponed.fromMinute), static_cast<unsigned>(postponed.toMinute),
		static_cast<int>(postponed.contractEndMinute), postponed.overdue ? 1u : 0u);
	std::fflush(stdout);
	return Wait::Waited;
}

void ReportDedicatedCoopAimLanding(const CampaignAimArrivalResult& result) noexcept
{
	const bool beside = IsJa2TacticalWorldLoaded();
	std::printf("[dedicated] AIM merc landed: path=%s; actor=%u:%u; landing=%u,%u; group=%u:%u; minute=%u; "
		"contract-end=%u; world=%d,%d,%d\n", beside ? "beside-loaded-world" : "map",
		static_cast<unsigned>(result.actor.slot), static_cast<unsigned>(result.actor.incarnation),
		static_cast<unsigned>(result.landingX), static_cast<unsigned>(result.landingY),
		static_cast<unsigned>(result.group.slot), static_cast<unsigned>(result.group.incarnation),
		static_cast<unsigned>(GetWorldTotalMin()), static_cast<unsigned>(result.contractEndMinute),
		beside ? static_cast<int>(gWorldSectorX) : 0, beside ? static_cast<int>(gWorldSectorY) : 0,
		beside ? static_cast<int>(gbWorldSectorZ) : -1);
	std::fflush(stdout);
}

void DeferDedicatedCoopLandingBattle(const CampaignAimArrivalRequest& request, const CampaignAimArrivalResult& result) noexcept
{
	if (!bound || IsJa2TacticalWorldLoaded() ||
		!NumNonPlayerTeamMembersInSector(result.landingX, result.landingY, ENEMY_TEAM)) return;
	for (const STRATEGICEVENT* event = GetStrategicEventListHead(); event; event = event->next)
		if (event->ubCallbackID == EVENT_DELAYED_HIRING_OF_MERC && event->id != request.event &&
			event->uiTimeStamp <= GetWorldTotalSeconds()) return;
	const GROUP* group = ResolveJa2StrategicGroup(result.group);
	if (!DidGameJustStart()) SetEnemyEncounterCode(NO_ENCOUNTER_CODE);
	const bool deferred = DeferDedicatedCoopArrival(DedicatedCoopArrivalKind::Battle, group, group);
	std::printf("[dedicated] AIM mercs landed among the enemy: landing=%u,%u; group=%u:%u; battle=%u\n",
		static_cast<unsigned>(result.landingX), static_cast<unsigned>(result.landingY),
		static_cast<unsigned>(result.group.slot), static_cast<unsigned>(result.group.incarnation), deferred ? 1u : 0u);
	std::fflush(stdout);
}

bool DedicatedCoopArrivalDecisionPending() noexcept
{ return bound && (bound->size() || bound->failure()); }
bool UsesCheckedDedicatedCoopAimArrivals() noexcept
{ return bound && bound->establishedAimArrivals(); }

bool DeferDedicatedCoopArrival(DedicatedCoopArrivalKind kind, const GROUP* group,
	const GROUP* dialogGroup, unsigned otherSquads) noexcept
{
	if (!bound || !IsDedicatedCoopStarterMissionMapReady()) return false;
	// Interrupt the current event batch as well as subsequent clock frames. Do
	// not take/release the native global pause lock owned by other subsystems.
	InterruptTime(); StopTimeCompression(); PauseGame();
	if (bound->failure_) return true;
	// Identity gateways traverse the legacy list. Bound/validate the whole graph
	// first, including friendly member/waypoint lists, before resolving a slot.
	CoopSession::CoopCampaignGroups groups;
	if (const char* failure = CaptureDedicatedCoopCampaignGroups(groups))
	{ bound->failure_ = failure; return true; }
	DedicatedCoopArrivalDecision candidate;
	candidate.kind = kind;
	if (group) candidate.group = GetJa2StrategicGroupId(group->ubGroupID);
	if (dialogGroup) candidate.dialogGroup = GetJa2StrategicGroupId(dialogGroup->ubGroupID);
	if (!group || !candidate.group.valid() || ResolveJa2StrategicGroup(candidate.group) != group ||
		group->fBetweenSectors || !CoopSession::ValidCoopCampaignSector(group->ubSectorX, group->ubSectorY) || group->ubSectorZ > 3 ||
		(dialogGroup && (!candidate.dialogGroup.valid() || ResolveJa2StrategicGroup(candidate.dialogGroup) != dialogGroup)) ||
		(kind == DedicatedCoopArrivalKind::WildernessNpc && (group->usGroupTeam != OUR_TEAM || !group->pPlayerList)) ||
		static_cast<unsigned>(kind) > static_cast<unsigned>(DedicatedCoopArrivalKind::Battle))
	{ bound->failure_ = "invalid native arrival context"; return true; }
	// The stock autoresolve-only battles: an army group reaches a surface sector
	// where all our mercs lie unconscious, or that militia hold and no player
	// group stands in.
	if (kind == DedicatedCoopArrivalKind::Battle && !dialogGroup && group->usGroupTeam == ENEMY_TEAM && !group->ubSectorZ &&
		(NativeOnlyUnconsciousMercsDefend(group->ubSectorX, group->ubSectorY) ||
		 (NumNonPlayerTeamMembersInSector(group->ubSectorX, group->ubSectorY, MILITIA_TEAM) &&
		  NoPlayerGroupInSector(group->ubSectorX, group->ubSectorY))))
		candidate.kind = DedicatedCoopArrivalKind::MilitiaBattle;
	// The same the other way round: our squad reaches the army, and nobody in
	// that sector is on their feet. Bloodcats have no autoresolve.
	if (kind == DedicatedCoopArrivalKind::Battle && group->usGroupTeam == OUR_TEAM && !group->ubSectorZ &&
		GetEnemyEncounterCode() != BLOODCAT_AMBUSH_CODE && GetEnemyEncounterCode() != ENTERING_BLOODCAT_LAIR_CODE &&
		NumNonPlayerTeamMembersInSector(group->ubSectorX, group->ubSectorY, ENEMY_TEAM) &&
		NativeOnlyUnconsciousMercsDefend(group->ubSectorX, group->ubSectorY))
		candidate.kind = DedicatedCoopArrivalKind::MilitiaBattle;
	candidate.worldSeconds = GetWorldTotalSeconds();
	candidate.x = group->ubSectorX; candidate.y = group->ubSectorY; candidate.z = group->ubSectorZ;
	candidate.encounterCode = GetEnemyEncounterCode();
	candidate.justRetreated = dialogGroup && (dialogGroup->uiFlags & GROUPFLAG_JUST_RETREATED_FROM_BATTLE);
	candidate.highPotentialForAmbush = gfHighPotentialForAmbush != FALSE;
	candidate.severalSquads = kind == DedicatedCoopArrivalKind::CoordinateAttack && otherSquads > 1;
	candidate.autoAmbush = gfAutoAmbush != FALSE; candidate.cantRetreat = gfCantRetreatInPBI != FALSE;
	// Only the NPC choice needs a route query. Friendly routes were bounded
	// above; never walk an enemy waypoint list just to display a battle notice.
	candidate.finalDestination = kind == DedicatedCoopArrivalKind::WildernessNpc &&
		GroupAtFinalDestination(const_cast<GROUP*>(group)) != FALSE;
	// Stock's notice names the squad of the group's first merc
	// (HandlePlayerGroupEnteringSectorToCheckForNPCsOfNote), read here, where
	// stock would format it.
	if (kind == DedicatedCoopArrivalKind::WildernessNpc)
	{
		const TacticalActor* first = ResolvePlayerGroupMember(group->pPlayerList);
		if (!first || first->assignment().current() < 0)
		{ bound->failure_ = "invalid native arrival context"; return true; }
		candidate.squad = static_cast<std::uint8_t>(first->assignment().current());
	}
	for (std::size_t i = 0; i < bound->count_; ++i)
		if (SameContext(bound->decisions_[i], candidate)) return true;
	if (bound->count_ == bound->decisions_.size() || !bound->nextId_)
	{ bound->failure_ = "arrival decision capacity exhausted"; return true; }
	candidate.id = bound->nextId_++;
	bound->decisions_[bound->count_++] = candidate;
	return true;
}

DedicatedCoopCreatureAttackResult DeferDedicatedCoopCreatureAttack() noexcept
{
	using Result = DedicatedCoopCreatureAttackResult;
	const std::uint8_t x = SECTORX(gubSectorIDOfCreatureAttack), y = SECTORY(gubSectorIDOfCreatureAttack);
	if (!bound || !CreaturesAreAttacking(x, y)) return Result::NoBattle;
	if (!IsDedicatedCoopStarterMissionMapReady())
	{
		// Another sector is loaded and quiet: as an army's arrival, this waits a minute for the map.
		if (GetCurrentScreen() != GAME_SCREEN || !IsJa2TacticalWorldLoaded() || IsJa2TacticalCombatActive() ||
			gTacticalStatus.fEnemyInSector) return Result::NoBattle;
		arrivalWaitsForMap = true;
		std::printf("[dedicated] creatures wait for the map: sector=%u,%u; world=%d,%d,%d\n", unsigned(x), unsigned(y),
			static_cast<int>(gWorldSectorX), static_cast<int>(gWorldSectorY), static_cast<int>(gbWorldSectorZ));
		std::fflush(stdout);
		return Result::WaitsForMap;
	}
	GROUP* const squad = FindNativePreBattleSquad(x, y);
	if (!squad && !NativeOnlyUnconsciousMercsDefend(x, y) &&
		(!NumNonPlayerTeamMembersInSector(x, y, MILITIA_TEAM) || !NoPlayerGroupInSector(x, y))) return Result::NoBattle;
	SetEnemyEncounterCode(CreatureAttackEncounterCode());
	std::printf("[dedicated] creatures attack: sector=%u,%u; number=%u; encounter=%u; by=%s\n", unsigned(x), unsigned(y),
		unsigned(gubNumCreaturesAttackingTown), unsigned(GetEnemyEncounterCode()), squad ? "the players" : "autoresolve");
	std::fflush(stdout);
	if (squad) return DeferDedicatedCoopArrival(DedicatedCoopArrivalKind::Battle, squad, squad) ? Result::Pending : Result::NoBattle;
	InterruptTime(); StopTimeCompression(); PauseGame();
	if (bound->failure_) return Result::Pending;
	DedicatedCoopArrivalDecision candidate;
	candidate.kind = DedicatedCoopArrivalKind::MilitiaBattle;
	candidate.worldSeconds = GetWorldTotalSeconds();
	candidate.x = x; candidate.y = y;
	candidate.encounterCode = GetEnemyEncounterCode();
	for (std::size_t i = 0; i < bound->count_; ++i)
		if (SameContext(bound->decisions_[i], candidate)) return Result::Pending;
	if (bound->count_ == bound->decisions_.size() || !bound->nextId_)
	{ bound->failure_ = "arrival decision capacity exhausted"; return Result::Pending; }
	candidate.id = bound->nextId_++;
	bound->decisions_[bound->count_++] = candidate;
	return Result::Pending;
}

DedicatedCoopArrivalReplyResult ReplyToDedicatedCoopArrival(std::uint64_t decision,
	DedicatedCoopArrivalReply reply) noexcept
{
	using Result = DedicatedCoopArrivalReplyResult;
	if (!bound || !bound->front()) return Result::NotPending;
	const auto pending = *bound->front();
	if (!decision || decision != pending.id) return Result::StaleDecision;
	if (bound->failure_ || gfProcessingGameEvents || GetWorldTotalSeconds() != pending.worldSeconds || !IsDedicatedCoopStarterMissionMapReady() ||
		GetPendingNewScreen() == MSG_BOX_SCREEN || gfPreBattleInterfaceActive || gfTacticalTraversal) return Result::NativeContextUnavailable;
	// Stock's box offers OK where the route ends and Continue or Stop on the
	// way (S4c): there is no Stop at the end.
	if (pending.kind != DedicatedCoopArrivalKind::WildernessNpc ||
		(reply != DedicatedCoopArrivalReply::Acknowledge && reply != DedicatedCoopArrivalReply::Stop) ||
		(reply == DedicatedCoopArrivalReply::Stop && pending.finalDestination)) return Result::UnsupportedDecision;
	CoopSession::CoopCampaignGroups groups;
	if (CaptureDedicatedCoopCampaignGroups(groups)) return Result::GroupChanged;
	GROUP* group = ResolveJa2StrategicGroup(pending.group);
	if (!group || group->usGroupTeam != OUR_TEAM || !group->pPlayerList || group->fBetweenSectors ||
		group->ubSectorX != pending.x || group->ubSectorY != pending.y || group->ubSectorZ != pending.z ||
		(GroupAtFinalDestination(group) != FALSE) != pending.finalDestination) return Result::GroupChanged;
	// Continue and Stop both walk the members' routes: check them first.
	if (!pending.finalDestination && !ValidNpcRoutePaths(*group)) return Result::GroupChanged;
	// Stock's callback (HandlePlayerGroupEnteringSectorToCheckForNPCsOfNoteCallback)
	// without its GUI selection: OK and Continue arrive safely, which walks on
	// to the next waypoint as any arrival on the way does (the multi-leg
	// route's own path, Phase 6.1) and does nothing more at the route's end;
	// Stop clears the route.
	if (reply == DedicatedCoopArrivalReply::Stop) ClearMercPathsAndWaypointsForAllInGroup(group);
	else PlayerGroupArrivedSafelyInSector(group, FALSE);
	std::move(bound->decisions_.begin() + 1, bound->decisions_.begin() + bound->count_, bound->decisions_.begin());
	bound->decisions_[--bound->count_] = {};
	PauseGame();
	return Result::Applied;
}

bool DedicatedCoopArrivalBattleMustWait() noexcept
{
	return gfProcessingGameEvents || !IsDedicatedCoopStarterMissionMapReady() || GetPendingNewScreen() == MSG_BOX_SCREEN;
}

DedicatedCoopArrivalPrepareResult PrepareDedicatedCoopArrivalBattle(std::uint64_t decision,
	NativePreBattlePreparation& output) noexcept
{
	using Result = DedicatedCoopArrivalPrepareResult;
	if (!bound || !bound->front()) return Result::NotPending;
	const auto& pending = *bound->front();
	if (!decision || decision != pending.id) return Result::StaleDecision;
	if (bound->failure_) return Result::Failed;
	if (pending.kind != DedicatedCoopArrivalKind::Battle) return Result::UnsupportedDecision;
	const auto unavailable = [&](Result result) {
		// Describe a refused preparation/context honestly; keep its native cache
		// for exact-once retries, but do not advertise choices while it is stale.
		bound->battleStage_ = CoopSession::CoopCampaignArrivalStage::Unsupported;
		return result;
	};
	// These pass by themselves within a few frames (the server answers its own
	// boxes), and the battle is asked about again then.
	if (DedicatedCoopArrivalBattleMustWait()) return Result::NativeContextUnavailable;
	if (GetWorldTotalSeconds() != pending.worldSeconds || gfPreBattleInterfaceActive || gfTacticalTraversal)
		return unavailable(Result::NativeContextUnavailable);
	CoopSession::CoopCampaignGroups groups;
	if (CaptureDedicatedCoopCampaignGroups(groups)) return unavailable(Result::GroupChanged);
	GROUP* group = ResolveJa2StrategicGroup(pending.group);
	GROUP* dialog = ResolveJa2StrategicGroup(pending.dialogGroup);
	if (!group || !dialog || group->fBetweenSectors || dialog->fBetweenSectors ||
		group->ubSectorX != pending.x || group->ubSectorY != pending.y || group->ubSectorZ != pending.z ||
		dialog->ubSectorX != pending.x || dialog->ubSectorY != pending.y || dialog->ubSectorZ != pending.z)
		return unavailable(Result::GroupChanged);
	if (bound->battlePreparationStarted_)
	{
		if (!CoopSession::SameCoopCampaignGroups(groups, bound->preparedGroups_)) return unavailable(Result::GroupChanged);
		if (!bound->battlePrepared_ || !IsHeadlessPreBattleActive() || ResolvePreBattleGroup() != group ||
			gubPBSectorX != pending.x || gubPBSectorY != pending.y || gubPBSectorZ != pending.z ||
			GetEnemyEncounterCode() != bound->battlePreparation_.encounterCode) return unavailable(Result::NativeContextUnavailable);
		bound->battleStage_ = CoopSession::CoopCampaignArrivalStage::Prepared;
		output = bound->battlePreparation_;
		return Result::Prepared;
	}
	if (GetEnemyEncounterCode() != pending.encounterCode || (gfHighPotentialForAmbush != FALSE) != pending.highPotentialForAmbush ||
		(gfAutoAmbush != FALSE) != pending.autoAmbush || (gfCantRetreatInPBI != FALSE) != pending.cantRetreat)
		return unavailable(Result::NativeContextUnavailable);
	auto* random = GetGameSimulationRandomSource();
	if (!random || !random->healthy())
	{
		bound->failure_ = "native pre-battle simulation RNG unavailable";
		return Result::Failed;
	}
	bound->battlePreparationStarted_ = true;
	try
	{
		NativePreBattlePreparation prepared;
		const auto result = PrepareHeadlessPreBattle(*group, *dialog, pending.justRetreated, pending.reinforcement, prepared);
		if (!random->healthy())
		{
			bound->failure_ = "native pre-battle simulation RNG failed";
			return Result::Failed;
		}
		if (result != NativePreBattlePrepareResult::Prepared)
		{
			bound->battlePreparationStarted_ = false; // rejection precedes all native side effects
			bound->battleStage_ = result == NativePreBattlePrepareResult::ReinforcementDecisionRequired
				? CoopSession::CoopCampaignArrivalStage::ReinforcementsRequired : CoopSession::CoopCampaignArrivalStage::Unsupported;
			if (result == NativePreBattlePrepareResult::ReinforcementDecisionRequired) return Result::ReinforcementDecisionRequired;
			if (result == NativePreBattlePrepareResult::UnsupportedContext) return Result::UnsupportedDecision;
			return Result::NativeContextUnavailable;
		}
		bound->battlePreparation_ = prepared;
		bound->preparedGroups_ = groups;
		bound->battlePrepared_ = true;
		bound->battleStage_ = CoopSession::CoopCampaignArrivalStage::Prepared;
		output = prepared;
		return Result::Prepared;
	}
	catch (...)
	{
		bound->failure_ = "native pre-battle preparation failed";
		return Result::Failed;
	}
}

DedicatedCoopArrivalEnterResult EnterDedicatedCoopArrivalBattle(std::uint64_t decision,
	NativePreBattleDeployment deployment) noexcept
{
	using Result = DedicatedCoopArrivalEnterResult;
	if (!bound || !bound->front()) return Result::NotPending;
	if (!decision || bound->front()->id != decision) return Result::StaleDecision;
	if (bound->failure_) return Result::Failed;
	if (bound->front()->kind != DedicatedCoopArrivalKind::Battle) return Result::UnsupportedDecision;
	if (!bound->battlePrepared_) return Result::NotPrepared;
	if (bound->count_ != 1) return Result::OtherDecisionsPending;
	NativePreBattlePreparation preparation;
	const auto prepared = PrepareDedicatedCoopArrivalBattle(decision, preparation);
	if (prepared == DedicatedCoopArrivalPrepareResult::GroupChanged) return Result::GroupChanged;
	if (prepared != DedicatedCoopArrivalPrepareResult::Prepared) return Result::NativeContextUnavailable;
	if (!ValidBattleEntryPaths(bound->preparedGroups_)) return Result::GroupChanged;
	auto* random = GetGameSimulationRandomSource();
	if (!random || !random->healthy())
	{
		bound->failure_ = "native battle entry simulation RNG unavailable";
		return Result::Failed;
	}
	try
	{
		const auto entered = EnterHeadlessPreBattle(deployment);
		if (!random->healthy() || entered == NativePreBattleEnterResult::Failed)
		{
			bound->failure_ = !random->healthy() ? "native battle entry simulation RNG failed" : "native battle world entry failed";
			InterruptTime(); StopTimeCompression(); PauseGame();
			return Result::Failed;
		}
		switch (entered)
		{
			case NativePreBattleEnterResult::InvalidContext: return Result::NativeContextUnavailable;
			case NativePreBattleEnterResult::UnsupportedContext: return Result::UnsupportedDecision;
			case NativePreBattleEnterResult::DeploymentRequired: return Result::DeploymentRequired;
			case NativePreBattleEnterResult::MapUnavailable: return Result::MapUnavailable;
			case NativePreBattleEnterResult::Entered: break;
			default: bound->failure_ = "invalid native battle entry result"; return Result::Failed;
		}
		bound->decisions_[0] = {}; bound->count_ = 0;
		bound->battlePreparation_ = {}; bound->preparedGroups_ = {};
		bound->battlePreparationStarted_ = bound->battlePrepared_ = false;
		bound->battleStage_ = CoopSession::CoopCampaignArrivalStage::Pending;
		return Result::Entered;
	}
	catch (...)
	{
		bound->failure_ = "native battle world entry threw";
		InterruptTime(); StopTimeCompression(); PauseGame();
		return Result::Failed;
	}
}

DedicatedCoopArrivalRetreatResult RetreatFromDedicatedCoopArrivalBattle(std::uint64_t decision) noexcept
{
	using Result = DedicatedCoopArrivalRetreatResult;
	if (!bound || !bound->front()) return Result::NotPending;
	if (!decision || bound->front()->id != decision) return Result::StaleDecision;
	if (bound->failure_) return Result::Failed;
	if (bound->front()->kind != DedicatedCoopArrivalKind::Battle) return Result::UnsupportedDecision;
	if (!bound->battlePrepared_) return Result::NotPrepared;
	if (bound->count_ != 1) return Result::OtherDecisionsPending;
	NativePreBattlePreparation preparation;
	const auto prepared = PrepareDedicatedCoopArrivalBattle(decision, preparation);
	if (prepared == DedicatedCoopArrivalPrepareResult::GroupChanged) return Result::GroupChanged;
	if (prepared != DedicatedCoopArrivalPrepareResult::Prepared) return Result::NativeContextUnavailable;
	if (!ValidBattleEntryPaths(bound->preparedGroups_)) return Result::GroupChanged;
	auto* random = GetGameSimulationRandomSource();
	if (!random || !random->healthy())
	{
		bound->failure_ = "native battle retreat simulation RNG unavailable";
		return Result::Failed;
	}
	try
	{
		GROUP* const attacker = ResolveHeadlessPreBattleMilitiaFight();
		const StrategicGroupId attackers = attacker ? GetJa2StrategicGroupId(attacker->ubGroupID) : StrategicGroupId{};
		const auto retreated = RetreatHeadlessPreBattle();
		if (!random->healthy() || retreated == NativePreBattleRetreatResult::Failed)
		{
			bound->failure_ = !random->healthy() ? "native battle retreat simulation RNG failed" : "native battle retreat failed";
			InterruptTime(); StopTimeCompression(); PauseGame();
			return Result::Failed;
		}
		switch (retreated)
		{
			case NativePreBattleRetreatResult::InvalidContext: return Result::NativeContextUnavailable;
			case NativePreBattleRetreatResult::UnsupportedContext: return Result::UnsupportedDecision;
			case NativePreBattleRetreatResult::NotPermitted: return Result::NotPermitted;
			case NativePreBattleRetreatResult::AutoResolveRequired: return Result::AutoResolveRequired;
			case NativePreBattleRetreatResult::Retreated: break;
			case NativePreBattleRetreatResult::RetreatedMilitiaFightsOn: break;
			default: bound->failure_ = "invalid native battle retreat result"; return Result::Failed;
		}
		const auto battle = bound->decisions_[0];
		bound->decisions_[0] = {}; bound->count_ = 0;
		bound->battlePreparation_ = {}; bound->preparedGroups_ = {};
		bound->battlePreparationStarted_ = bound->battlePrepared_ = false;
		bound->battleStage_ = CoopSession::CoopCampaignArrivalStage::Pending;
		if (retreated == NativePreBattleRetreatResult::RetreatedMilitiaFightsOn)
		{
			// The militia's own battle comes next, at the same minute.
			if (!attackers.valid() || !ResolveJa2StrategicGroup(attackers))
			{
				bound->failure_ = "the militia's enemies were gone after the retreat";
				return Result::Failed;
			}
			auto& fight = bound->decisions_[0];
			fight = battle;
			fight.kind = DedicatedCoopArrivalKind::MilitiaBattle;
			fight.group = attackers; fight.dialogGroup = {};
			bound->count_ = 1;
		}
		return Result::Retreated;
	}
	catch (...)
	{
		bound->failure_ = "native battle retreat threw";
		InterruptTime(); StopTimeCompression(); PauseGame();
		return Result::Failed;
	}
}

DedicatedCoopMilitiaBattleResult ResolveDedicatedCoopMilitiaBattle(std::uint64_t decision,
	DedicatedCoopMilitiaBattleOutcome& outcome) noexcept
{
	using Result = DedicatedCoopMilitiaBattleResult;
	if (!bound || !bound->front()) return Result::NotPending;
	const auto pending = *bound->front();
	if (!decision || decision != pending.id || pending.kind != DedicatedCoopArrivalKind::MilitiaBattle) return Result::StaleDecision;
	if (bound->failure_) return Result::Failed;
	if (gfProcessingGameEvents || GetWorldTotalSeconds() != pending.worldSeconds || !IsDedicatedCoopStarterMissionMapReady() ||
		GetPendingNewScreen() == MSG_BOX_SCREEN || gfPreBattleInterfaceActive || gfTacticalTraversal || IsAutoResolveActive())
		return Result::NativeContextUnavailable;
	CoopSession::CoopCampaignGroups groups;
	const bool bounded = !CaptureDedicatedCoopCampaignGroups(groups), creatures = pending.withoutGroup();
	GROUP* group = bounded && !creatures ? ResolveJa2StrategicGroup(pending.group) : nullptr;
	if (creatures ? !bounded || !CreaturesAreAttacking(pending.x, pending.y) :
		!group || (group->usGroupTeam != ENEMY_TEAM && group->usGroupTeam != OUR_TEAM) || group->fBetweenSectors ||
		group->ubSectorX != pending.x || group->ubSectorY != pending.y || group->ubSectorZ != pending.z)
	{ bound->failure_ = "militia battle attacker changed before autoresolve"; return Result::Failed; }
	auto* random = GetGameSimulationRandomSource();
	if (!random || !random->healthy())
	{ bound->failure_ = "headless autoresolve simulation RNG unavailable"; return Result::Failed; }
	NativeHeadlessAutoResolveSummary summary;
	NativeHeadlessAutoResolveResult result;
	try
	{
		if (creatures) result = RunHeadlessCreatureAutoResolve(pending.x, pending.y, summary);
		else result = RunHeadlessMilitiaAutoResolve(*group, summary);
	}
	catch (...) { TellWhatThrew("autoresolve"); bound->failure_ = "headless militia autoresolve threw"; return Result::Failed; }
	if (!random->healthy()) { bound->failure_ = "headless autoresolve simulation RNG failed"; return Result::Failed; }
	switch (result)
	{
		case NativeHeadlessAutoResolveResult::InvalidContext: return Result::NativeContextUnavailable;
		case NativeHeadlessAutoResolveResult::UnsupportedContext:
			bound->failure_ = "militia battle context not supported by headless autoresolve"; return Result::Failed;
		case NativeHeadlessAutoResolveResult::Stalled:
			bound->failure_ = "headless militia autoresolve did not finish"; return Result::Failed;
		default: break;
	}
	ReadOutcome(pending, result, summary, outcome);
	bound->consumeFought();
	InterruptTime(); StopTimeCompression(); PauseGame();
	return Result::Resolved;
}

DedicatedCoopArrivalFightResult BeginDedicatedCoopArrivalFight(std::uint64_t decision) noexcept
{
	using Result = DedicatedCoopArrivalFightResult;
	if (!bound || !bound->front()) return Result::NotPending;
	const auto pending = *bound->front();
	if (!decision || decision != pending.id) return Result::StaleDecision;
	if (bound->failure_) return Result::Failed;
	if (bound->fighting_ || (pending.kind != DedicatedCoopArrivalKind::Battle && pending.kind != DedicatedCoopArrivalKind::MilitiaBattle))
		return Result::NotOffered;
	if (gfProcessingGameEvents || GetWorldTotalSeconds() != pending.worldSeconds || !IsDedicatedCoopStarterMissionMapReady() ||
		GetPendingNewScreen() == MSG_BOX_SCREEN || gfPreBattleInterfaceActive || gfTacticalTraversal)
		return Result::NativeContextUnavailable;
	const bool prepared = pending.kind == DedicatedCoopArrivalKind::Battle;
	GROUP* group = nullptr;
	if (prepared)
	{
		if (!bound->battlePrepared_) return Result::NotPrepared;
		if (!bound->battlePreparation_.actions.autoResolve) return Result::NotOffered;
		if (bound->count_ != 1) return Result::OtherDecisionsPending;
		NativePreBattlePreparation preparation;
		const auto ready = PrepareDedicatedCoopArrivalBattle(decision, preparation);
		if (ready == DedicatedCoopArrivalPrepareResult::GroupChanged) return Result::GroupChanged;
		if (ready != DedicatedCoopArrivalPrepareResult::Prepared) return Result::NativeContextUnavailable;
		// A retreat out of the battle frees and rebuilds the squads' routes.
		if (!ValidBattleEntryPaths(bound->preparedGroups_)) return Result::GroupChanged;
	}
	else
	{
		CoopSession::CoopCampaignGroups groups;
		const bool bounded = !CaptureDedicatedCoopCampaignGroups(groups);
		if (bounded && !pending.withoutGroup()) group = ResolveJa2StrategicGroup(pending.group);
		if (pending.withoutGroup() ? !bounded || !CreaturesAreAttacking(pending.x, pending.y) :
			!group || group->fBetweenSectors || group->ubSectorX != pending.x || group->ubSectorY != pending.y || group->ubSectorZ != pending.z)
			return Result::GroupChanged;
	}
	auto* random = GetGameSimulationRandomSource();
	if (!random || !random->healthy())
	{
		bound->failure_ = "native autoresolve simulation RNG unavailable";
		return Result::Failed;
	}
	try
	{
		switch (prepared ? BeginPreparedPacedBattle() : group ? BeginMilitiaPacedBattle(*group) :
			BeginCreaturePacedBattle(pending.x, pending.y))
		{
			case NativePacedBattleStart::InvalidContext: return Result::NativeContextUnavailable;
			case NativePacedBattleStart::UnsupportedContext: return Result::NotOffered;
			case NativePacedBattleStart::Started: break;
		}
	}
	catch (...) { TellWhatThrew("the start of autoresolve"); bound->failure_ = "native autoresolve start threw"; return Result::Failed; }
	bound->fighting_ = true;
	InterruptTime(); StopTimeCompression(); PauseGame();
	return Result::Started;
}

DedicatedCoopMilitiaBattleResult CloseDedicatedCoopArrivalFight(std::uint64_t decision,
	DedicatedCoopMilitiaBattleOutcome& outcome) noexcept
{
	using Result = DedicatedCoopMilitiaBattleResult;
	if (!bound || !bound->front() || !bound->fighting_) return Result::NotPending;
	const auto pending = *bound->front();
	if (!decision || decision != pending.id) return Result::StaleDecision;
	if (bound->failure_) return Result::Failed;
	if (gfProcessingGameEvents || !IsDedicatedCoopStarterMissionMapReady() || GetPendingNewScreen() == MSG_BOX_SCREEN)
		return Result::NativeContextUnavailable;
	auto* random = GetGameSimulationRandomSource();
	NativeHeadlessAutoResolveSummary summary;
	NativeHeadlessAutoResolveResult result;
	try { result = ClosePacedBattle(summary); }
	catch (...) { TellWhatThrew("the end of autoresolve"); bound->failure_ = "native autoresolve end threw"; return Result::Failed; }
	if (!random || !random->healthy()) { bound->failure_ = "native autoresolve simulation RNG failed"; return Result::Failed; }
	if (result == NativeHeadlessAutoResolveResult::InvalidContext || result == NativeHeadlessAutoResolveResult::Stalled)
	{ bound->failure_ = "native autoresolve did not finish"; return Result::Failed; }
	ReadOutcome(pending, result, summary, outcome);
	bound->consumeFought();
	bound->battlePreparation_ = {}; bound->preparedGroups_ = {};
	bound->battlePreparationStarted_ = bound->battlePrepared_ = bound->fighting_ = false;
	bound->battleStage_ = CoopSession::CoopCampaignArrivalStage::Pending;
	InterruptTime(); StopTimeCompression(); PauseGame();
	// Squads that were only passing through go on, or meet somebody: a new decision.
	try { ContinueAfterPacedBattle(); }
	catch (...) { TellWhatThrew("the way on after autoresolve"); bound->failure_ = "squads could not go on after autoresolve"; return Result::Failed; }
	PauseGame();
	return Result::Resolved;
}

DedicatedCoopArrivalPrepareResult AnswerDedicatedCoopArrivalReinforcements(std::uint64_t decision, bool accept,
	NativePreBattlePreparation& output) noexcept
{
	using Result = DedicatedCoopArrivalPrepareResult;
	if (!bound || !bound->front()) return Result::NotPending;
	auto& pending = bound->decisions_[0];
	if (!decision || decision != pending.id) return Result::StaleDecision;
	if (bound->failure_) return Result::Failed;
	if (pending.kind != DedicatedCoopArrivalKind::Battle || bound->battlePreparationStarted_ ||
		bound->battleStage_ != CoopSession::CoopCampaignArrivalStage::ReinforcementsRequired ||
		pending.reinforcement != NativePreBattleReinforcement::Unasked) return Result::UnsupportedDecision;
	const unsigned before = NumNonPlayerTeamMembersInSector(pending.x, pending.y, MILITIA_TEAM);
	pending.reinforcement = accept ? NativePreBattleReinforcement::Accepted : NativePreBattleReinforcement::Declined;
	const auto result = PrepareDedicatedCoopArrivalBattle(decision, output);
	if (result != Result::Prepared && !bound->battlePreparationStarted_)
		pending.reinforcement = NativePreBattleReinforcement::Unasked; // refused before any native effect
	std::printf("[dedicated] militia reinforcements %s: id=%llu; sector=%u,%u; militia_before=%u; militia_after=%u; prepared=%u\n",
		accept ? "called" : "declined", static_cast<unsigned long long>(decision), unsigned(pending.x), unsigned(pending.y),
		before, unsigned(NumNonPlayerTeamMembersInSector(pending.x, pending.y, MILITIA_TEAM)), unsigned(result == Result::Prepared));
	std::fflush(stdout);
	return result;
}

DedicatedCoopArrivalCoordinationResult AnswerDedicatedCoopArrivalCoordination(std::uint64_t decision, bool together) noexcept
{
	using Result = DedicatedCoopArrivalCoordinationResult;
	if (!bound || !bound->front()) return Result::NotPending;
	const auto pending = *bound->front();
	if (!decision || decision != pending.id) return Result::StaleDecision;
	if (bound->failure_) return Result::Failed;
	if (pending.kind != DedicatedCoopArrivalKind::CoordinateAttack) return Result::UnsupportedDecision;
	if (gfProcessingGameEvents || GetWorldTotalSeconds() != pending.worldSeconds || !IsDedicatedCoopStarterMissionMapReady() ||
		GetPendingNewScreen() == MSG_BOX_SCREEN || gfPreBattleInterfaceActive || gfTacticalTraversal ||
		GetEnemyEncounterCode() != pending.encounterCode || (gfHighPotentialForAmbush != FALSE) != pending.highPotentialForAmbush ||
		(gfAutoAmbush != FALSE) != pending.autoAmbush || (gfCantRetreatInPBI != FALSE) != pending.cantRetreat)
		return Result::NativeContextUnavailable;
	CoopSession::CoopCampaignGroups groups;
	if (CaptureDedicatedCoopCampaignGroups(groups)) return Result::GroupChanged;
	GROUP* group = ResolveJa2StrategicGroup(pending.group);
	if (!group || group->fBetweenSectors || group->ubSectorX != pending.x || group->ubSectorY != pending.y ||
		group->ubSectorZ != pending.z) return Result::GroupChanged;
	// Co-op orders no militia to another sector: only mercs, on foot or in a
	// vehicle, can be the first to arrive.
	if (group->usGroupTeam != OUR_TEAM || !group->pPlayerList) return Result::UnsupportedDecision;
	const auto consume = [&]() {
		std::move(bound->decisions_.begin() + 1, bound->decisions_.begin() + bound->count_, bound->decisions_.begin());
		bound->decisions_[--bound->count_] = {};
	};
	if (!together)
	{
		// Stock's NO (PlanSimultaneousGroupArrivalCallback) starts the battle
		// with this squad, and does not ask about the militia next door. With
		// nobody on their feet that battle is settled without a question.
		consume();
		(void)DeferDedicatedCoopArrival(DedicatedCoopArrivalKind::Battle, group, group);
		if (bound->failure_) return Result::Failed;
		auto& battle = bound->decisions_[bound->count_ ? bound->count_ - 1 : 0];
		if (battle.id <= decision || battle.group != pending.group ||
			(battle.kind != DedicatedCoopArrivalKind::Battle && battle.kind != DedicatedCoopArrivalKind::MilitiaBattle))
		{ bound->failure_ = "declined coordination left no battle"; return Result::Failed; }
		battle.reinforcement = NativePreBattleReinforcement::Declined;
		std::printf("[dedicated] coordinated arrival declined: id=%llu; sector=%u,%u; group=%u:%u; battle=%llu\n",
			static_cast<unsigned long long>(decision), unsigned(pending.x), unsigned(pending.y), unsigned(pending.group.slot),
			unsigned(pending.group.incarnation), static_cast<unsigned long long>(battle.id));
		std::fflush(stdout);
		return Result::Applied;
	}
	// Stock's YES waits for the last of the squads on their way here
	// (PrepareGroupsForSimultaneousArrival's own rule).
	std::array<const GROUP*, CoopSession::MaximumCoopCampaignGroups> others{};
	std::size_t count = 0;
	std::uint32_t minute = 0;
	for (const GROUP* other = gpGroupList; other; other = other->next)
		if (other != group && (other->usGroupTeam == OUR_TEAM || other->usGroupTeam == MILITIA_TEAM) && other->fBetweenSectors &&
			other->ubNextX == pending.x && other->ubNextY == pending.y && !IsGroupTheHelicopterGroup(const_cast<GROUP*>(other)))
		{
			others[count++] = other;
			minute = (std::max)(minute, static_cast<std::uint32_t>(other->uiArrivalTime));
		}
	// The squad goes back on the road from the sector it came from.
	const int dx = static_cast<int>(group->ubPrevX) - pending.x, dy = static_cast<int>(group->ubPrevY) - pending.y;
	if (!count || minute <= GetWorldTotalMin() || pending.z || !CoopSession::ValidCoopCampaignSector(group->ubPrevX, group->ubPrevY) ||
		dx * dx + dy * dy != 1) return Result::GroupChanged;
	auto* random = GetGameSimulationRandomSource();
	if (!random || !random->healthy()) return Result::NativeContextUnavailable;
	bool planned = PlanHeadlessSimultaneousArrival(group) != FALSE && random->healthy();
	// Stock leaves mercs on foot marked as arrived. They travel with their
	// squad here: the roster and the checkpoint take merc and group together.
	unsigned mercs = 0;
	for (const PLAYERGROUP* member = group->pPlayerList; member; member = member->next)
		if (TacticalActor* actor = ResolvePlayerGroupMember(member))
		{
			actor->deployment().sectorX() = group->ubSectorX; actor->deployment().sectorY() = group->ubSectorY;
			actor->deployment().beginStrategicTransit();
			++mercs;
		}
	// The first arrival took this step off a route that goes on. Put it back,
	// as stock does when a squad turns round (AddWaypointToPGroup), or the
	// second arrival takes the battle sector off as well and strands them.
	if (planned && GetGroupMercPathPtr(group))
		AddSectorToFrontOfMercPathForAllSoldiersInGroup(group, group->ubSectorX, group->ubSectorY);
	planned = planned && ArrivesOnceAt(*group, minute);
	for (std::size_t i = 0; i < count; ++i) planned = planned && ArrivesOnceAt(*others[i], minute);
	if (!planned)
	{
		bound->failure_ = "coordinated arrival could not be scheduled";
		InterruptTime(); StopTimeCompression(); PauseGame();
		return Result::Failed;
	}
	consume();
	PauseGame();
	std::printf("[dedicated] coordinated arrival planned: id=%llu; sector=%u,%u; group=%u:%u; mercs=%u; from=%u,%u; others=%zu; minute=%u; now=%u\n",
		static_cast<unsigned long long>(decision), unsigned(pending.x), unsigned(pending.y), unsigned(pending.group.slot),
		unsigned(pending.group.incarnation), mercs, unsigned(group->ubSectorX), unsigned(group->ubSectorY), count, minute,
		unsigned(GetWorldTotalMin()));
	std::fflush(stdout);
	return Result::Applied;
}
