// Wall 1: the army reaches a sector where our mercs are on assignment, lie dead
// or landed from nowhere, or where every one of them is unconscious; and an
// unconscious squad reaches the army. Real squads and heap-owned groups, the real
// preparation, entry and retreat; no assignment, route or battle rule is
// replaced. Each case runs in its own process.
#include "DedicatedCoopArrival.h"
#include "DedicatedCoopAssignment.h"
#include "DedicatedCoopBattleMenus.h"
#include "DedicatedCoopMapOrders.h"
#include "Dialogue Control.h"
#include "Isometric Utils.h"
#include "Soldier Profile Constants.h"
#include "TacticalActorEmploymentTypes.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "CampaignClockAdapter.h"
#include "CampaignEventAdapter.h"
#include "Game Clock.h"
#include "Game Events.h"
#include "Strategic Movement.h"
#include "StrategicGroupHost.h"
#include "StrategicSquadHost.h"
#include "Campaign Types.h"
#include "strategicmap.h"
#include "strategic.h"
#include "worlddef.h"
#include "Strategic AI.h"
#include "Map Screen Interface.h"
#include "Map Screen Interface Map.h"
#include "Animation Control.h"
#include "Animation Data.h"
#include "PreBattle Interface.h"
#include "Assignments.h"
#include "Squads.h"
#include "SoldierRepository.h"
#include "TacticalActor.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "Soldier Profile.h"
#include "Overhead.h"
#include "screenids.h"
#include "gameloop.h"
#include "MemMan.h"
#include "random.h"
#include <Engine/Core/SimulationRandom.h>
#include <vfs/Core/vfs_init.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{ std::fprintf(stderr, "ShutdownWithErrorBox: %s\n", message ? message : ""); std::exit(1); }
extern BOOLEAN fInMapMode;
extern GARRISON_GROUP* gGarrisonGroup;
extern INT32 giGarrisonArraySize;

namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)
constexpr UINT32 Minute = 1875;
constexpr UINT8 Nowhere = 255; // previous sector of a merc who landed here

TacticalActor& Merc(unsigned slot, UINT8 previousSector)
{
	auto& actor = *GetJa2SoldierRepository().resolve(slot);
	actor.identity().id() = SoldierID{static_cast<UINT16>(slot)}; actor.identity().incarnation() = 101 + slot;
	actor.identity().profile() = static_cast<UINT8>(21 + slot); actor.identity().bodyType() = REGMALE;
	actor.roster().active() = TRUE; actor.roster().team() = OUR_TEAM; actor.roster().inSector() = FALSE;
	actor.deployment().setSector(9, 1, 0); actor.deployment().groupId() = 0;
	actor.deployment().previousSectorId() = previousSector;
	actor.vitals().health() = actor.vitals().maximumHealth() = 100;
	actor.vitals().breath() = actor.vitals().maximumBreath() = 100;
	actor.statistics().experienceLevel() = 6; actor.statistics().leadership() = 20; actor.statistics().strength() = 100;
	actor.assignment().current() = actor.assignment().previous() = NO_ASSIGNMENT;
	CHECK(AdoptJa2TacticalEntity(actor), "merc adopted");
	return actor;
}

// Off every squad and in a group of their own, as stock's assignment menu leaves a merc.
TacticalActor& OnAssignment(unsigned slot, UINT8 previousSector, INT8 assignment)
{
	auto& actor = Merc(slot, previousSector);
	actor.assignment().current() = assignment;
	CHECK(AssignMercToAMovementGroup(&actor) && actor.deployment().groupId(), "stock gives a merc on assignment a group of their own");
	return actor;
}

TacticalActor& OnSquad(unsigned slot, UINT8 previousSector, INT8 squad)
{
	auto& actor = Merc(slot, previousSector);
	CHECK(AddCharacterToSquad(&actor, squad) && actor.assignment().current() == squad, "merc joins a real squad");
	return actor;
}

// Somebody the squad escorts, or Madlab's robot: both know no orders of their own.
void MakeEscorted(TacticalActor& actor, UINT8 profile)
{
	actor.identity().profile() = profile; actor.employment().mercenaryType() = MERC_TYPE__EPC;
	auto& known = gMercProfiles[profile];
	known.Type = PROFILETYPE_NPC; known.ubMiscFlags = PROFILE_MISC_FLAG_EPCACTIVE; known.bLife = known.bLifeMax = 80;
}

void MakeRobot(TacticalActor& actor)
{
	constexpr UINT8 Robot = 62; // Madlab's robot in the stock profiles
	actor.identity().profile() = Robot; actor.identity().bodyType() = ROBOTNOWEAPON;
	gMercProfiles[Robot].ubBodyType = ROBOTNOWEAPON;
}

// Stock's EPC box, Unescort: the escorted stay behind in this sector.
int LeavingAnEscortBehind()
{
	using Code = DedicatedCoopAssignmentCode;
	constexpr auto Unescort = static_cast<std::uint8_t>(DedicatedCoopAssignmentKind::Unescort);
	// The game's map array exists whether or not a sector is loaded.
	std::vector<MAP_ELEMENT> tiles(static_cast<std::size_t>(WORLD_MAX));
	gpWorldLevelData = tiles.data();
	auto& status = gTacticalStatus;
	status.Team[OUR_TEAM].bLastID = SoldierID{3};
	status.Team[CIV_TEAM].bFirstID = SoldierID{8}; status.Team[CIV_TEAM].bLastID = SoldierID{12};
	auto& merc = OnSquad(0, Nowhere, FIRST_SQUAD);
	auto& john = OnSquad(1, Nowhere, FIRST_SQUAD);
	auto& mary = OnAssignment(2, Nowhere, PATIENT);
	const UINT8 squad = merc.deployment().groupId(), herOwn = mary.deployment().groupId();
	const auto escorted = [](TacticalActor& actor, UINT8 profile, INT8 health) {
		actor.identity().profile() = profile; actor.employment().mercenaryType() = MERC_TYPE__EPC;
		actor.vitals().health() = health; actor.vitals().maximumHealth() = 80; actor.position().gridNo() = NOWHERE;
		auto& known = gMercProfiles[profile];
		known.Type = PROFILETYPE_NPC; known.ubMiscFlags = PROFILE_MISC_FLAG_EPCACTIVE; known.bLife = known.bLifeMax = 80;
		known.sSectorX = 1; known.sSectorY = 1; known.bSectorZ = 0; known.fUseProfileInsertionInfo = FALSE;
	};
	escorted(john, JOHN, 60); escorted(mary, MARY, 9); // she lies unconscious
	john.deployment().strategicInsertionCode() = INSERTION_CODE_GRIDNO; john.deployment().strategicInsertionData() = 12345;
	mary.deployment().strategicInsertionCode() = INSERTION_CODE_EAST; mary.deployment().strategicInsertionData() = 77;
	const auto order = [&](const TacticalActor& actor) {
		return ApplyDedicatedCoopAssignment(GetJa2TacticalEntityId(actor), Unescort, 0);
	};
	CHECK(squad && herOwn && GetGroup(squad)->ubGroupSize == 2 && GetGroup(herOwn)->ubGroupSize == 1, "one in the squad, one a patient");
	CHECK(order(merc) == Code::Refused && merc.assignment().current() == FIRST_SQUAD, "nobody else can be sent away like that");
	john.deployment().betweenSectors() = TRUE;
	CHECK(order(john) == Code::BetweenSectors && john.roster().active(), "not on the road");
	john.deployment().betweenSectors() = FALSE;
	if (failures) return 1;

	const TacticalEntityId johnBefore = GetJa2TacticalEntityId(john);
	CHECK(order(mary) == Code::Applied, "she can be left behind unconscious");
	for (const UINT8 profile : {JOHN, MARY})
	{
		CHECK(!FindSoldierByProfileID(profile, TRUE), "John and Mary both leave the team");
		CHECK(!FindSoldierByProfileID(profile, FALSE), "and no civilian stands in a sector that is not loaded");
		const auto& left = gMercProfiles[profile];
		CHECK(!(left.ubMiscFlags & PROFILE_MISC_FLAG_EPCACTIVE) && left.sSectorX == 9 && left.sSectorY == 1 && left.bSectorZ == 0 &&
			left.fUseProfileInsertionInfo && left.ubStrategicInsertionCode == INSERTION_CODE_GRIDNO, "they wait in this sector");
	}
	CHECK(gMercProfiles[JOHN].usStrategicInsertionData == 12345, "he waits where he stood");
	CHECK(gMercProfiles[MARY].usStrategicInsertionData == static_cast<UINT32>(WORLD_ROWS / 2 * WORLD_COLS + WORLD_COLS / 2),
		"she never stood here, and waits near the middle");
	CHECK(gMercProfiles[JOHN].bLife == 60 && gMercProfiles[MARY].bLife == 9 && gMercProfiles[MARY].bLifeMax == 80, "their wounds stay with them");
	CHECK(GetGroup(squad) && GetGroup(squad)->ubGroupSize == 1 && merc.deployment().groupId() == squad, "the merc keeps the squad");
	CHECK(!GetGroup(herOwn), "no group is left with nobody in it");
	CHECK(DialogueQueueIsEmpty() && !PauseStateLocked(), "nothing waits for a screen the server does not run");
	CHECK(ApplyDedicatedCoopAssignment(johnBefore, Unescort, 0) == Code::MercUnavailable, "they are gone");
	RemoveAllGroups(); GetJa2CampaignEventQueue().clear(); gpWorldLevelData = nullptr;
	if (!failures) std::printf("leaving an escort behind passed\n");
	return failures ? 1 : 0;
}

// The squad box for somebody who hides among the enemies: out of hiding, where they
// vanished, and into the battle that starts.
int OutOfHiding()
{
	using Code = DedicatedCoopAssignmentCode;
	constexpr auto Squad = static_cast<std::uint8_t>(DedicatedCoopAssignmentKind::Squad);
	const UINT8 west = SECTOR(8, 1);
	// As stock's skill leaves them: no squad, no group, and ten levels deeper.
	auto& spy = Merc(0, west);
	ChangeSoldiersAssignment(&spy, GATHERINTEL);
	spy.longAction().rememberContextGrid(12345);
	CHECK(spy.deployment().sectorZ() == 10 && !spy.deployment().groupId(), "in hiding");
	CHECK(!DedicatedCoopSquadChangeDeferred(spy) && CanCharacterSquad(&spy, FIRST_SQUAD) == CHARACTER_CAN_JOIN_SQUAD,
		"the squad box offers an empty squad");
	SectorInfo[SECTOR(9, 1)].ubNumTroops = 5;
	DedicatedCoopArrivalState state;
	CHECK(BindDedicatedCoopArrivalState(state), "the arrivals are kept");
	CHECK(ApplyDedicatedCoopAssignment(GetJa2TacticalEntityId(spy), Squad, FIRST_SQUAD + 1) == Code::Applied &&
		spy.assignment().current() == FIRST_SQUAD, "out of hiding, into a squad");
	const GROUP* const group = GetGroup(spy.deployment().groupId());
	CHECK(group && group->ubSectorX == 9 && group->ubSectorY == 1 && !group->ubSectorZ && !group->fBetweenSectors &&
		spy.deployment().sectorX() == 9 && spy.deployment().sectorY() == 1 && !spy.deployment().sectorZ(), "in the sector they hid in");
	CHECK(spy.deployment().strategicInsertionCode() == INSERTION_CODE_GRIDNO && spy.deployment().strategicInsertionData() == 12345,
		"where they vanished");
	CHECK(!state.failure() && state.size() == 1 && state.front() && state.front()->kind == DedicatedCoopArrivalKind::Battle &&
		state.front()->x == 9 && state.front()->y == 1, "and the enemies there are a battle for both players");
	if (!state.front()) return 1;
	NativePreBattlePreparation report;
	CHECK(PrepareDedicatedCoopArrivalBattle(state.front()->id, report) == DedicatedCoopArrivalPrepareResult::Prepared &&
		report.encounterCode == CONCEALINSERTION_CODE && report.involvedMercs == 1 && report.actions.enterSector && !report.actions.retreat,
		"stock's words for it, and no way back");
	if (IsHeadlessPreBattleActive()) ResetHeadlessPreBattle();
	RemoveAllGroups(); GetJa2CampaignEventQueue().clear();
	if (!failures) std::printf("coming out of hiding passed\n");
	return failures ? 1 : 0;
}

// Stock's assignment menu beside a merc in a loaded sector (the battle menus' order).
int InALoadedSector()
{
	using Code = DedicatedCoopAssignmentCode;
	using Kind = DedicatedCoopAssignmentKind;
	std::vector<MAP_ELEMENT> tiles(static_cast<std::size_t>(WORLD_MAX));
	gpWorldLevelData = tiles.data();
	SectorInfo[SECTOR(9, 1)].ubTraversability[THROUGH_STRATEGIC_MOVE] = ROAD; // stock gives nobody work where no one can walk
	auto& merc = OnSquad(0, Nowhere, FIRST_SQUAD);
	(void)OnSquad(1, Nowhere, FIRST_SQUAD);
	merc.vitals().health() = 60;
	merc.roster().inSector() = TRUE;
	const auto order = [&](Kind kind, std::uint8_t parameter, bool inSector) {
		return ApplyDedicatedCoopAssignment(GetJa2TacticalEntityId(merc), static_cast<std::uint8_t>(kind), parameter, inSector);
	};
	SetJa2TacticalWorldSector(9, 1, 0); // their sector: stock takes a merc of another one off the map
	NotifyJa2TacticalWorldLoaded(1);
	CHECK(order(Kind::Patient, 0, false) == Code::WorldLoaded && merc.assignment().current() == FIRST_SQUAD,
		"the map's order changes nobody under a loaded sector");
	CHECK(order(Kind::Patient, 0, true) == Code::Applied && merc.assignment().current() == PATIENT, "the sector's own menu does");
	CHECK(order(Kind::Patient, 0, true) == Code::Unchanged, "a patient stays one");
	CHECK(order(Kind::Squad, FIRST_SQUAD + 1, true) == Code::Applied && merc.assignment().current() == FIRST_SQUAD,
		"and takes the merc back into the squad");

	// The same as a player's order, and who and when it is refused for. Each is refused
	// before anything changes.
	using Outcome = CoopSession::CoopBookOutcome;
	CoopSession::CoopBookView view;
	view.tactical = true;
	view.securedSector = 1;
	view.mercs = {GetJa2TacticalEntityId(merc)};
	CoopSession::CoopBookOrder sent;
	sent.kind = CoopSession::CoopSectorAssignOrder;
	const auto ask = [&](const CoopSession::CoopBookView& player, TacticalEntityId who, Kind kind) {
		CoopSession::CoopBookWriter bytes;
		CoopSession::WriteCoopSectorAssign(bytes, {who, static_cast<std::uint8_t>(kind), 0});
		sent.bytes = bytes.bytes();
		return RunDedicatedCoopSectorAssign(player, sent);
	};
	const TacticalEntityId whom = GetJa2TacticalEntityId(merc);
	sent.bytes = {1, 2, 3};
	CHECK(RunDedicatedCoopSectorAssign(view, sent).outcome == Outcome::Invalid, "strange bytes are no order");
	auto elsewhere = view;
	elsewhere.tactical = false;
	CHECK(ask(elsewhere, whom, Kind::Patient).outcome == Outcome::NotNow, "not on the map");
	auto fighting = view;
	fighting.securedSector = 0;
	const auto battle = ask(fighting, whom, Kind::Patient);
	CHECK(battle.outcome == Outcome::NotNow && !battle.text.empty(), "not in a battle, and the player is told");
	auto teammate = view;
	teammate.mercs.clear();
	const auto others = ask(teammate, whom, Kind::Patient);
	CHECK(others.outcome == Outcome::Refused && !others.text.empty(), "not another player's merc");
	CHECK(ask(view, {whom.slot, whom.incarnation + 1}, Kind::Patient).outcome == Outcome::Stale, "not somebody who is gone");
	CHECK(ask(view, whom, Kind::Rest).outcome == Outcome::Invalid, "sleep is the map's");
	gTacticalStatus.fAutoBandageMode = TRUE;
	const auto bandaging = ask(view, whom, Kind::Patient);
	gTacticalStatus.fAutoBandageMode = FALSE;
	CHECK(bandaging.outcome == Outcome::NotNow && !bandaging.text.empty(), "not while the squad gives first aid by itself");
	CHECK(merc.assignment().current() == FIRST_SQUAD, "none of these changed the merc's work");

	// Enemies come while a merc is at work: only calling them back to a squad is left.
	const auto refusal = [&](Kind kind) { return DedicatedCoopSectorAssignRefusal(fighting, merc, static_cast<std::uint8_t>(kind)); };
	CHECK(refusal(Kind::Squad) != nullptr, "a merc of a squad keeps to it in a battle");
	merc.assignment().current() = DOCTOR;
	CHECK(!refusal(Kind::Squad), "one at work can be called back");
	CHECK(refusal(Kind::Patient) && refusal(Kind::Unescort), "but gets no other work");
	RestoreJa2TacticalTurnState(TURNBASED | INCOMBAT, ENEMY_TEAM, 0);
	CHECK(refusal(Kind::Squad) != nullptr, "not in the enemies' turn");
	RestoreJa2TacticalTurnState(TURNBASED | INCOMBAT, OUR_TEAM, 1);
	CHECK(refusal(Kind::Squad) != nullptr, "nor while a shot is still in the air");
	RestoreJa2TacticalTurnState(TURNBASED | INCOMBAT, OUR_TEAM, 0);
	CHECK(!refusal(Kind::Squad), "but in the players' own");
	RestoreJa2TacticalTurnState(0, OUR_TEAM, 0);
	merc.assignment().current() = FIRST_SQUAD;

	merc.roster().inSector() = FALSE;
	CHECK(order(Kind::Patient, 0, true) == Code::MercUnavailable, "only for a merc who stands in the sector");
	merc.roster().inSector() = TRUE;

	// The map over the sector (DedicatedCoopMapOrders.h): only whoever stands elsewhere is
	// given other work during the battle, and only their own player gives it here.
	gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{2};
	SectorInfo[SECTOR(5, 5)].ubTraversability[THROUGH_STRATEGIC_MOVE] = ROAD;
	auto& away = OnSquad(2, Nowhere, static_cast<INT8>(FIRST_SQUAD + 1));
	GROUP* const awayGroup = GetGroup(away.deployment().groupId());
	CHECK(awayGroup, "a squad of its own");
	if (failures) return 1;
	awayGroup->ubSectorX = awayGroup->ubSectorY = 5;
	away.deployment().setSector(5, 5, 0);
	away.vitals().health() = 60;
	CoopSession::CoopBookView over;
	over.tactical = true;
	const auto fromMap = [&](const TacticalActor& who, CoopSession::CoopCampaignAction action, Kind kind = Kind::Patient,
		std::uint8_t parameter = 0) {
		const TacticalEntityId id = GetJa2TacticalEntityId(who);
		CoopSession::CoopCampaignActionRequest wish;
		wish.action = action;
		wish.decision = static_cast<std::uint64_t>(id.slot) | (static_cast<std::uint64_t>(id.incarnation) << 16);
		if (action == CoopSession::CoopCampaignAction::SetAssignment)
		{
			wish.destinationX = static_cast<std::uint8_t>(kind);
			wish.destinationY = parameter;
		}
		return RunDedicatedCoopMapActionOverSector(over, wish);
	};
	using Action = CoopSession::CoopCampaignAction;
	using Done = CoopSession::CoopCampaignActionOutcome;
	const auto refusedFor = [](const CoopSession::CoopCampaignActionNativeResult& result, Code why) {
		return result.outcome == Done::NativeRejected && result.nativeDetail == static_cast<std::uint16_t>(why);
	};
	CHECK(DedicatedCoopMapMercNow(over, merc) == DedicatedCoopMapMerc::Fighting &&
		refusedFor(fromMap(merc, Action::SetAssignment), Code::WorldLoaded) && merc.assignment().current() == FIRST_SQUAD,
		"nobody is taken out of a fight");
	merc.animationPlayback().state() = WKAEUP_FROM_SLEEP; // this fixture has no animations to change
	CHECK(order(Kind::Patient, 0, true) == Code::Applied && merc.assignment().current() == PATIENT &&
		fromMap(merc, Action::SetAssignment, Kind::Squad, FIRST_SQUAD + 1).outcome == Done::Applied && merc.assignment().current() == FIRST_SQUAD,
		"but one who was at work when the enemy came is called back to a squad from the map too");
	CHECK(DedicatedCoopMapMercNow(over, away) == DedicatedCoopMapMerc::Elsewhere && fromMap(away, Action::SetAssignment).outcome == Done::Applied &&
		away.assignment().current() == PATIENT, "a merc in another sector lies down during it");
	over.securedSector = 4;
	CHECK(DedicatedCoopMapMercNow(over, merc) == DedicatedCoopMapMerc::Others && refusedFor(fromMap(merc, Action::SetAssignment), Code::OthersMerc),
		"in a won sector another player's merc keeps their work");
	over.mercs = {GetJa2TacticalEntityId(merc)};
	CHECK(DedicatedCoopMapMercNow(over, merc) == DedicatedCoopMapMerc::Here, "their own player may give it");
	CHECK(fromMap(merc, Action::DismissMerc).outcome == Done::NativeRejected && fromMap(away, Action::DismissMerc).outcome == Done::NativeRejected &&
		merc.roster().active() && away.roster().active(), "the living are asked about their gear first");
	CHECK(fromMap(merc, Action::Travel).outcome == Done::NativeRejected, "a squad is sent off with the book's route");
	merc.deployment().setSector(5, 5, 0);
	CHECK(DedicatedCoopMapMercNow(over, merc) == DedicatedCoopMapMerc::Elsewhere, "the sector is where the merc stands, not the squad's name");
	merc.deployment().setSector(9, 1, 0);

	NotifyJa2TacticalWorldUnloaded();
	CHECK(order(Kind::Patient, 0, true) == Code::WorldLoaded && merc.assignment().current() == FIRST_SQUAD, "and only while one is loaded");
	RemoveAllGroups(); GetJa2CampaignEventQueue().clear(); gpWorldLevelData = nullptr;
	if (!failures) std::printf("an assignment in a loaded sector passed\n");
	return failures ? 1 : 0;
}
}

int main(int argc, char** argv)
{
	using Prepared = DedicatedCoopArrivalPrepareResult;
	using Enter = DedicatedCoopArrivalEnterResult;
	using Retreat = DedicatedCoopArrivalRetreatResult;
	const auto option = [=](const char* name) { return argc == 2 && std::strcmp(argv[1], name) == 0; };
	const bool patient = option("--patient"), withSquad = option("--with-squad"), dead = option("--dead"), landed = option("--landed");
	const bool captive = option("--captive"), spy = option("--spy"), vehicle = option("--vehicle"), closed = option("--closed");
	const bool unconscious = option("--unconscious");
	const bool hiding = option("--hiding");
	const bool escort = option("--escort"), escorted = option("--escorted"), robot = option("--robot"), inSector = option("--in-sector");
	const bool refused = captive || spy || vehicle || closed;
	if (argc > 2 || (argc == 2 && !hiding && !escort && !inSector && !patient && !withSquad && !dead && !landed && !unconscious && !escorted && !robot && !refused)) return 2;
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	CHECK(InstallGameSimulationRandom(20261215) == GameSimulationRandomInstallError::None, "native RNG installed");
	auto& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(),
		"actual native fixture starts");
	CHECK(InitializeMemoryManager(), "native allocator starts");
	vfs_init::VfsConfig config;
	auto* profile = new vfs_init::Profile();
	profile->m_name = L"native-coop-on-assignment-battle-fixture";
	profile->m_root = vfs::Path(NATIVE_COOP_TRAVEL_FIXTURE_ROOT); profile->m_writable = false;
	auto* location = new vfs_init::Location(); location->m_type = L"DIRECTORY";
	profile->addLocation(location, true); config.addProfile(profile, true);
	CHECK(vfs_init::initVirtualFileSystem(config, false), "test-owned Lua mounted without installed assets");
	if (failures) return 1;
	auto& repository = GetJa2SoldierRepository(); repository.initializeSlots(); ResetJa2TacticalActorRosters();
	[[maybe_unused]] auto screen = OverrideCurrentScreen(MAP_SCREEN);
	fInMapMode = TRUE; gTacticalStatus.fDidGameJustStart = FALSE; gTacticalStatus.fEnemyInSector = FALSE;
	gbPlayerNum = OUR_TEAM; gfAtLeastOneMercWasHired = TRUE;
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0}; gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{1};
	gGameOptions.fNewTraitSystem = FALSE; gGameExternalOptions.fDisease = FALSE; gGameOptions.ubSquadSize = 6;
	gGameExternalOptions.iStrengthToLiftHalfKilo = 2; gGameExternalOptions.gfAllowReinforcements = FALSE;
	RestoreJa2TacticalTurnState(0, OUR_TEAM, 0); RestoreJa2CampaignClock(Minute * 60, Minute * 60);
	SetJa2TacticalWorldSector(0, 0, -1); SetPendingNewScreen(NO_PENDING_SCREEN); gusSelectedSoldier = NOBODY;
	SetSelectedDestChar(-1); UnLockPauseState(); PauseGame(); SetEnemyEncounterCode(NO_ENCOUNTER_CODE);
	for (auto& sector : SectorInfo)
	{
		sector.ubGarrisonID = NO_GARRISON;
		for (auto& terrain : sector.ubTraversability) terrain = GROUNDBARRIER;
	}
	// A9 opens to the east and the west: stock tries the east first.
	if (!closed)
	{
		SectorInfo[SECTOR(9, 1)].ubTraversability[EAST_STRATEGIC_MOVE] = SectorInfo[SECTOR(9, 1)].ubTraversability[WEST_STRATEGIC_MOVE] = ROAD;
		SectorInfo[SECTOR(10, 1)].ubTraversability[WEST_STRATEGIC_MOVE] = SectorInfo[SECTOR(8, 1)].ubTraversability[EAST_STRATEGIC_MOVE] = ROAD;
	}
	StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 1)].bNameId = BLANK_SECTOR;
	InitSquads(); // the native, heap-owned movement groups
	if (escort) return LeavingAnEscortBehind();
	if (inSector) return InALoadedSector();
	if (hiding) return OutOfHiding();
	const UINT8 west = SECTOR(8, 1);
	TacticalActor* const first = patient ? &OnAssignment(0, west, PATIENT) : captive ? &OnAssignment(0, west, ASSIGNMENT_POW) :
		spy ? &OnAssignment(0, west, CONCEALED) : vehicle ? &OnSquad(0, west, FIRST_SQUAD) : dead ? &OnSquad(0, west, FIRST_SQUAD) :
		landed || unconscious || escorted || robot ? &OnSquad(0, west, FIRST_SQUAD) : &OnAssignment(0, Nowhere, TRAIN_TOWN);
	if (vehicle) first->assignment().current() = VEHICLE;
	if (patient) first->assignment().fallAsleep();
	TacticalActor* second = nullptr;
	if (withSquad || unconscious || escorted || robot) second = &OnSquad(1, west, FIRST_SQUAD);
	if (escorted) MakeEscorted(*second, JOHN);
	if (robot) MakeRobot(*second); // and nobody carries its remote control
	if (landed) second = &OnSquad(1, Nowhere, static_cast<INT8>(FIRST_SQUAD + 1));
	if (dead)
	{
		// What a finished skull panel leaves: on the roster, off squad and group, still lying here.
		second = &Merc(1, west);
		second->assignment().current() = ASSIGNMENT_DEAD; second->vitals().health() = 0;
		second->status().flags() |= SOLDIER_DEAD;
	}
	ENEMYGROUP enemies{}; enemies.ubNumTroops = 7;
	GROUP attacker{};
	for (unsigned id = 1; id < 256 && !attacker.ubGroupID; ++id)
		if (!GetGroup(static_cast<UINT8>(id))) attacker.ubGroupID = static_cast<UINT8>(id);
	attacker.usGroupTeam = ENEMY_TEAM; attacker.ubGroupSize = 7; attacker.ubTransportationMask = FOOT;
	attacker.ubSectorX = 9; attacker.ubSectorY = 1; attacker.ubPrevX = 10; attacker.ubPrevY = 1; attacker.pEnemyGroup = &enemies;
	GROUP** tail = &gpGroupList; while (*tail) tail = &(*tail)->next;
	*tail = &attacker;
	CHECK(attacker.ubGroupID && AdoptJa2StrategicGroup(attacker), "hostile group joins the native list");
	GROUP* const own = GetGroup(first->deployment().groupId());
	CHECK(own && own->pPlayerList, "the first merc leads the dialog group");
	if (failures) return 1;

	const auto endFixture = [&] {
		for (tail = &gpGroupList; *tail; tail = &(*tail)->next)
			if (*tail == &attacker) { *tail = attacker.next; break; }
		RemovePGroupWaypoints(&attacker); (void)ReleaseJa2StrategicGroup(attacker);
		RemoveAllGroups(); GetJa2CampaignEventQueue().clear();
	};
	if (unconscious)
	{
		// Stock calls an attack on a town or a SAM site an invasion.
		auto& town = StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 1)].bNameId;
		CHECK(NativeGroupAttackEncounterCode(attacker) == ENEMY_ENCOUNTER_CODE, "the army meets us in the wilderness");
		town = OMERTA;
		CHECK(NativeGroupAttackEncounterCode(attacker) == ENEMY_INVASION_CODE, "the army invades a town");
		town = BLANK_SECTOR; SectorInfo[SECTOR(9, 1)].uiFlags |= SF_SAM_SITE;
		CHECK(NativeGroupAttackEncounterCode(attacker) == ENEMY_INVASION_CODE, "the army invades a SAM site");
		SectorInfo[SECTOR(9, 1)].uiFlags &= ~SF_SAM_SITE; enemies.ubIntention = TRANSPORT;
		CHECK(NativeGroupAttackEncounterCode(attacker) == TRANSPORT_INTERCEPT_CODE, "a transport is intercepted");
		enemies.ubIntention = ASSAULT;

		// Whose battle is it? Deferred as stock reports it: no squad to ask.
		const auto kind = [&] {
			DedicatedCoopArrivalState asked;
			CHECK(BindDedicatedCoopArrivalState(asked) && DeferDedicatedCoopArrival(DedicatedCoopArrivalKind::Battle, &attacker, nullptr) &&
				asked.front() && !asked.failure(), "the arrival is kept for the server");
			const auto result = asked.front() ? asked.front()->kind : DedicatedCoopArrivalKind::WildernessNpc;
			UnbindDedicatedCoopArrivalState(asked);
			return result;
		};
		CHECK(!NativeOnlyUnconsciousMercsDefend(9, 1) && kind() == DedicatedCoopArrivalKind::Battle, "two mercs on their feet fight for themselves");
		first->vitals().health() = OKLIFE - 1;
		CHECK(!NativeOnlyUnconsciousMercsDefend(9, 1) && kind() == DedicatedCoopArrivalKind::Battle, "one merc on their feet still fights");
		second->vitals().health() = 1;
		CHECK(NativeOnlyUnconsciousMercsDefend(9, 1) && kind() == DedicatedCoopArrivalKind::MilitiaBattle,
			"with everybody unconscious the server settles the battle, as stock's autoresolve does");
		CHECK(!NativeOnlyUnconsciousMercsDefend(8, 1) && !NativeOnlyUnconsciousMercsDefend(9, 2), "only in their own sector");
		{
			// Beside an unconscious merc neither of these two can fight, on their feet or not.
			const UINT8 profile = second->identity().profile();
			second->vitals().health() = 80;
			MakeEscorted(*second, JOHN);
			CHECK(NativeOnlyUnconsciousMercsDefend(9, 1) && kind() == DedicatedCoopArrivalKind::MilitiaBattle,
				"a person the squad escorts shares its fate");
			gMercProfiles[JOHN].ubMiscFlags = 0; second->employment().mercenaryType() = MERC_TYPE__AIM_MERC;
			MakeRobot(*second);
			CHECK(NativeOnlyUnconsciousMercsDefend(9, 1) && kind() == DedicatedCoopArrivalKind::MilitiaBattle,
				"the robot does nothing without somebody to control it");
			second->identity().profile() = profile; second->identity().bodyType() = REGMALE; second->vitals().health() = 1;
		}

		// The other way round: our squad walks into the army.
		const auto ourKind = [&] {
			DedicatedCoopArrivalState asked;
			CHECK(BindDedicatedCoopArrivalState(asked) && DeferDedicatedCoopArrival(DedicatedCoopArrivalKind::Battle, own, own) &&
				asked.front() && !asked.failure(), "our own arrival is kept for the server");
			const auto result = asked.front() ? asked.front()->kind : DedicatedCoopArrivalKind::WildernessNpc;
			UnbindDedicatedCoopArrivalState(asked);
			return result;
		};
		auto& here = SectorInfo[SECTOR(9, 1)];
		CHECK(ourKind() == DedicatedCoopArrivalKind::MilitiaBattle, "a squad that arrives unconscious is settled by the server too");
		SetEnemyEncounterCode(BLOODCAT_AMBUSH_CODE);
		CHECK(ourKind() == DedicatedCoopArrivalKind::Battle, "bloodcats have no autoresolve");
		SetEnemyEncounterCode(ENTERING_BLOODCAT_LAIR_CODE);
		CHECK(ourKind() == DedicatedCoopArrivalKind::Battle, "nor has their lair");
		SetEnemyEncounterCode(NO_ENCOUNTER_CODE); attacker.ubSectorX = 10;
		CHECK(ourKind() == DedicatedCoopArrivalKind::Battle, "without an enemy there is nothing to settle");
		attacker.ubSectorX = 9; second->vitals().health() = OKLIFE;
		CHECK(ourKind() == DedicatedCoopArrivalKind::Battle, "one merc on their feet keeps the battle the players' own");
		second->vitals().health() = 1;
		CHECK(NativeGroupAttackEncounterCode(*own) == ENEMY_ENCOUNTER_CODE, "we meet the army on the road");
		enemies.ubIntention = TRANSPORT;
		CHECK(NativeGroupAttackEncounterCode(*own) == TRANSPORT_INTERCEPT_CODE, "we meet a transport");
		enemies.ubIntention = ASSAULT;
		GARRISON_GROUP garrison{};
		gGarrisonGroup = &garrison; giGarrisonArraySize = 1; here.ubGarrisonID = 0; here.ubNumTroops = 3;
		CHECK(NativeGroupAttackEncounterCode(*own) == ENTERING_ENEMY_SECTOR_CODE, "we walk into a garrison");
		gGarrisonGroup = nullptr; giGarrisonArraySize = 0; here.ubGarrisonID = NO_GARRISON; here.ubNumTroops = 0;

		// A squad nobody can speak for is no question of its own, unless another squad in the sector can fight.
		const auto preparedWith = [&](INT8 rescuer) {
			second->vitals().health() = rescuer; RemoveCharacterFromSquads(second);
			CHECK(AddCharacterToSquad(second, static_cast<INT8>(FIRST_SQUAD + 1)), "the second merc leads another squad");
			GROUP& down = *GetGroup(first->deployment().groupId());
			NativePreBattlePreparation report;
			const auto result = PrepareHeadlessPreBattle(down, down, false, NativePreBattleReinforcement::Unasked, report);
			const bool held = IsHeadlessPreBattleActive();
			if (held) ResetHeadlessPreBattle();
			return result == NativePreBattlePrepareResult::Prepared && held && report.involvedMercs == 2;
		};
		CHECK(!preparedWith(1), "two unconscious squads are nobody's question");
		CHECK(preparedWith(100), "an unconscious squad beside one that can fight is the players' battle");
		RemoveCharacterFromSquads(second); CHECK(AddCharacterToSquad(second, FIRST_SQUAD), "back in one squad");
		SetEnemyEncounterCode(NO_ENCOUNTER_CODE);

		second->vitals().health() = 0; RemoveCharacterFromSquads(second); second->assignment().current() = ASSIGNMENT_DEAD;
		CHECK(NativeOnlyUnconsciousMercsDefend(9, 1), "the dead are not asked");
		first->vitals().health() = 0; first->assignment().current() = ASSIGNMENT_DEAD;
		CHECK(!NativeOnlyUnconsciousMercsDefend(9, 1), "nobody alive is nobody to defend");
		first->vitals().health() = 100; first->assignment().current() = FIRST_SQUAD;
		auto& body = gMercProfiles[first->identity().profile()].ubBodyType;
		const auto human = body; body = ROBOTNOWEAPON;
		CHECK(NativeOnlyUnconsciousMercsDefend(9, 1) && kind() == DedicatedCoopArrivalKind::MilitiaBattle,
			"a robot left behind on its own decides nothing");
		body = human;
		first->vitals().health() = OKLIFE - 1; first->assignment().current() = ASSIGNMENT_POW;
		CHECK(!NativeOnlyUnconsciousMercsDefend(9, 1), "a prisoner does not defend the sector");
		first->assignment().current() = CONCEALED;
		CHECK(!NativeOnlyUnconsciousMercsDefend(9, 1) && kind() == DedicatedCoopArrivalKind::Battle, "a spy's battle stays unsupported");
		endFixture();
		if (!failures) std::printf("on-assignment battle (unconscious) passed\n");
		return failures ? 1 : 0;
	}

	auto& queue = GetJa2CampaignEventQueue(); queue.clear();
	const INT8 assignment = first->assignment().current();
	const UINT8 ownId = first->deployment().groupId();
	DedicatedCoopArrivalState state;
	CHECK(BindDedicatedCoopArrivalState(state) && DeferDedicatedCoopArrival(DedicatedCoopArrivalKind::Battle, &attacker, own) &&
		state.front() && !state.failure(), "the arrival becomes the shared battle decision");
	if (!state.front()) return 1;
	const auto decision = state.front()->id;
	const auto random = GetGameSimulationRandomSource()->checkpoint();
	NativePreBattlePreparation report;
	const auto prepared = PrepareDedicatedCoopArrivalBattle(decision, report);
	if (refused)
	{
		CHECK(prepared != Prepared::Prepared && !state.failure() && !state.preparedBattle() && !IsHeadlessPreBattleActive() &&
			first->assignment().current() == assignment && first->deployment().groupId() == ownId && queue.empty() &&
			GetGameSimulationRandomSource()->checkpoint() == random,
			"what co-op cannot play is refused before anything changes");
	}
	else
	{
		const unsigned involved = withSquad || landed || escorted ? 2 : 1;
		CHECK(prepared == Prepared::Prepared && state.preparedBattle() && IsHeadlessPreBattleActive() && !first->assignment().isAsleep(),
			"a merc on assignment defends the sector, and is woken for it");
		CHECK(report.involvedMercs == involved && report.actions.enterSector && report.actions.retreat && !report.actions.tacticalPlacement,
			"stock counts the merc as involved and leaves both ways open; the dead are not counted");
		CHECK(report.uninvolvedMercs == (robot ? 1u : 0u), "a robot nobody controls only stands there");
		CHECK(first->assignment().current() == assignment, "the question alone ends no assignment");
		if (!state.preparedBattle()) return 1;
		const auto held = GetGameSimulationRandomSource()->checkpoint();
		CHECK(EnterDedicatedCoopArrivalBattle(decision, NativePreBattleDeployment::Forced) == Enter::MapUnavailable &&
			state.size() == 1 && !state.failure() && first->assignment().current() == assignment && first->deployment().groupId() == ownId &&
			GetGameSimulationRandomSource()->checkpoint() == held && queue.empty(),
			"Go To Sector passes every merc check and stops only at the fixture's missing map, with nothing changed");

		CHECK(RetreatFromDedicatedCoopArrivalBattle(decision) == Retreat::Retreated && !state.failure() && !state.size() &&
			!IsHeadlessPreBattleActive(), "the retreat succeeds");
		const auto left = [&](const TacticalActor& actor, UINT8 x, const char* what) {
			GROUP* const group = GetGroup(actor.deployment().groupId());
			CHECK(group && group->fBetweenSectors && group->ubSectorX == 9 && group->ubSectorY == 1 && group->ubNextX == x && group->ubNextY == 1 &&
				group->uiArrivalTime == Minute + group->uiTraverseTime && group->uiTraverseTime &&
				(group->uiFlags & GROUPFLAG_JUST_RETREATED_FROM_BATTLE) && actor.deployment().isBetweenSectors(), what);
			CHECK(actor.assignment().current() >= FIRST_SQUAD && actor.assignment().current() < ON_DUTY &&
				GetJa2StrategicSquadActor(static_cast<std::size_t>(actor.assignment().current()), 0).valid(), "the merc walks with a real squad");
			unsigned arrivals = 0;
			for (const auto* event = queue.head(); event; event = event->next)
				if (group && event->callbackId == EVENT_GROUP_ARRIVAL && event->parameter == group->ubGroupID) ++arrivals;
			CHECK(arrivals == 1, "one arrival event for the group");
		};
		if (withSquad)
		{
			left(*first, 8, "the trainer leaves with the squad in that sector, the way that squad came");
			left(*second, 8, "the squad retreats the way it came");
			CHECK(first->deployment().groupId() == second->deployment().groupId() && GetGroup(second->deployment().groupId())->ubGroupSize == 2,
				"they walk together");
		}
		else if (escorted || robot)
		{
			left(*first, 8, "the squad retreats the way it came");
			left(*second, 8, "and takes the escorted or the robot along");
			CHECK(first->deployment().groupId() == second->deployment().groupId() && GetGroup(first->deployment().groupId())->ubGroupSize == 2,
				"in the same squad");
		}
		else if (landed)
		{
			left(*first, 8, "the first squad retreats the way it came");
			left(*second, 10, "the squad that landed here takes stock's first open side");
			CHECK(first->deployment().groupId() != second->deployment().groupId(), "two squads stay two groups");
		}
		else left(*first, patient || dead ? 8 : 10, patient || dead ? "the merc retreats the way they came" : "a trainer who landed here takes stock's first open side");
		if (dead) CHECK(second->assignment().current() == ASSIGNMENT_DEAD && !second->deployment().isBetweenSectors() && !second->deployment().groupId(),
			"the dead stay where they lie");
		if (assignment >= ON_DUTY) CHECK(!GetGroup(ownId) || GetGroup(ownId) == GetGroup(first->deployment().groupId()), "the merc's own group ended");
		CHECK(queue.validate() && GamePaused() && !PauseStateLocked() && GetWorldTotalMin() == Minute && !IsJa2TacticalWorldLoaded() &&
			GetPendingNewScreen() != MSG_BOX_SCREEN, "the clock stays paused, with no box and no world");
	}
	UnbindDedicatedCoopArrivalState(state);
	endFixture();
	if (!failures) std::printf("on-assignment battle (%s) passed\n", argc == 2 ? argv[1] + 2 : "trainer");
	return failures ? 1 : 0;
}
