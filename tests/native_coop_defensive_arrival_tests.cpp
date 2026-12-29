// Actual native defensive pre-battle preparation. Installed qualification proves
// the enemy movement callback reaches DeferDedicatedCoopArrival; this isolated
// fixture checks that continuation without an installed map or local UI.
#include "DedicatedCoopArrival.h"
#include "DedicatedCoopMissionBootstrap.h"
#include "GameContext.h"
#include "CampaignClockAdapter.h"
#include "CampaignEventAdapter.h"
#include "CampaignEventScheduling.h"
#include "Game Clock.h"
#include "Game Events.h"
#include "Strategic Movement.h"
#include "StrategicGroupHost.h"
#include "Campaign Types.h"
#include "strategicmap.h"
#include "strategic.h"
#include "Map Screen Interface.h"
#include "Map Screen Interface Map.h"
#include "PreBattle Interface.h"
#include "Assignments.h"
#include "SoldierRepository.h"
#include "TacticalActor.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "Overhead.h"
#include "Queen Command.h"
#include "screenids.h"
#include "gameloop.h"
#include "Dialogue Control.h"
#include "random.h"
#include "LaptopSave.h"
#include "Auto Resolve.h"
#include "Strategic AI.h"
#include "Quests.h"
#include "TacticalActorStateFlags.h"
#include "Tactical Placement GUI.h"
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

namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)
bool SamePreparation(const NativePreBattlePreparation& a, const NativePreBattlePreparation& b)
{
	return a.encounterCode == b.encounterCode && a.involvedMercs == b.involvedMercs &&
		a.uninvolvedMercs == b.uninvolvedMercs && a.ambushRadiusModifier == b.ambushRadiusModifier &&
		a.actions.autoResolve == b.actions.autoResolve && a.actions.enterSector == b.actions.enterSector &&
		a.actions.retreat == b.actions.retreat && a.actions.tacticalPlacement == b.actions.tacticalPlacement;
}
}

int main(int argc, char** argv)
{
	using Prepared = DedicatedCoopArrivalPrepareResult;
	using Enter = DedicatedCoopArrivalEnterResult;
	using Retreat = DedicatedCoopArrivalRetreatResult;
	using Deployment = NativePreBattleDeployment;
	const bool invasion = argc == 2 && std::strcmp(argv[1], "--invasion") == 0;
	const bool retreat = argc == 2 && std::strcmp(argv[1], "--retreat") == 0;
	const bool pendingHire = invasion || retreat || (argc == 2 && std::strcmp(argv[1], "--pending-hire") == 0);
	const bool loadedSector = argc == 2 && std::strcmp(argv[1], "--loaded-sector") == 0;
	const bool militiaStays = argc == 2 && std::strcmp(argv[1], "--militia-stays") == 0;
	const bool meetsSomebody = argc == 2 && std::strcmp(argv[1], "--meets-somebody") == 0;
	const bool soldiersLand = argc == 2 && std::strcmp(argv[1], "--soldiers-land") == 0;
	if (argc > 2 || (argc == 2 && !pendingHire && !loadedSector && !militiaStays && !meetsSomebody && !soldiersLand)) return 2;
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	CHECK(InstallGameSimulationRandom(20260922) == GameSimulationRandomInstallError::None, "native RNG installed");
	auto& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(),
		"actual native fixture starts");
	vfs_init::VfsConfig config;
	auto* profile = new vfs_init::Profile();
	profile->m_name = L"native-coop-defensive-arrival-fixture";
	profile->m_root = vfs::Path(NATIVE_COOP_TRAVEL_FIXTURE_ROOT); profile->m_writable = false;
	auto* location = new vfs_init::Location(); location->m_type = L"DIRECTORY";
	profile->addLocation(location, true); config.addProfile(profile, true);
	CHECK(vfs_init::initVirtualFileSystem(config, false), "test-owned Lua mounted without installed assets");
	if (failures) return 1;
	auto& repository = GetJa2SoldierRepository(); repository.initializeSlots(); ResetJa2TacticalActorRosters();
	[[maybe_unused]] auto screen = OverrideCurrentScreen(MAP_SCREEN);
	fInMapMode = TRUE; gTacticalStatus.fDidGameJustStart = FALSE; gTacticalStatus.fEnemyInSector = FALSE;
	gbPlayerNum = OUR_TEAM; gfAtLeastOneMercWasHired = TRUE;
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0};
	gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{static_cast<UINT16>(pendingHire ? 2 : 1)};
	gGameOptions.fNewTraitSystem = FALSE; gGameExternalOptions.fDisease = FALSE;
	gGameExternalOptions.iStrengthToLiftHalfKilo = 2; gGameExternalOptions.gfAllowReinforcements = FALSE;
	RestoreJa2TacticalTurnState(0, OUR_TEAM, 0); RestoreJa2CampaignClock(112500, 112500);
	SetJa2TacticalWorldSector(0, 0, -1); SetPendingNewScreen(NO_PENDING_SCREEN);
	SetSelectedDestChar(-1); UnLockPauseState(); PauseGame(); SetEnemyEncounterCode(NO_ENCOUNTER_CODE);
	GROUP defenders{}, attacker{}; PLAYERGROUP members[2]{}; ENEMYGROUP enemies{};
	defenders.ubGroupID = 20; defenders.usGroupTeam = OUR_TEAM; defenders.ubGroupSize = 2;
	defenders.ubSectorX = 9; defenders.ubSectorY = 1; defenders.ubPrevX = 10; defenders.ubPrevY = 1;
	defenders.ubTransportationMask = FOOT; defenders.pPlayerList = members; defenders.next = &attacker;
	attacker.ubGroupID = 80; attacker.usGroupTeam = ENEMY_TEAM; attacker.ubGroupSize = 7;
	attacker.ubSectorX = 9; attacker.ubSectorY = 1; attacker.ubPrevX = 10; attacker.ubPrevY = 1;
	attacker.ubTransportationMask = FOOT; attacker.pEnemyGroup = &enemies; enemies.ubNumTroops = 7;
	CHECK(gpGroupList == nullptr, "isolated native strategic groups"); gpGroupList = &defenders;
	CHECK(AdoptJa2StrategicGroup(defenders) && AdoptJa2StrategicGroup(attacker), "exact friendly and hostile identities adopted");
	for (unsigned index = 0; index < (pendingHire ? 3u : 2u); ++index)
	{
		auto& actor = *repository.resolve(index);
		actor.identity().id() = SoldierID{static_cast<UINT16>(index)}; actor.identity().incarnation() = 101 + index;
		actor.identity().profile() = index == 2 ? 6 : 21 + index;
		actor.roster().active() = TRUE; actor.roster().team() = OUR_TEAM; actor.roster().inSector() = FALSE;
		actor.deployment().setSector(9, 1, 0); actor.deployment().groupId() = index == 2 ? 0 : 20;
		actor.deployment().previousSectorId() = SECTOR(10, 1);
		actor.assignment().current() = index == 2 ? IN_TRANSIT : 0;
		actor.vitals().health() = actor.vitals().maximumHealth() = 100;
		actor.vitals().breath() = actor.vitals().maximumBreath() = 100;
		actor.statistics().experienceLevel() = 6; actor.statistics().leadership() = 20; actor.statistics().strength() = 100;
		if (index == 2) { actor.deployment().arrivalTime() = 2250; actor.employment().endTime() = 13740; }
		CHECK(AdoptJa2TacticalEntity(actor), "native defender or pending hire adopted");
		if (index < 2) members[index].actor = GetJa2TacticalEntityId(actor);
	}
	members[0].next = &members[1];
	for (auto& sector : SectorInfo)
	{
		sector.ubGarrisonID = NO_GARRISON;
		for (auto& terrain : sector.ubTraversability) terrain = GROUNDBARRIER;
	}
	SectorInfo[SECTOR(9, 1)].ubTraversability[1] = ROAD;
	SectorInfo[SECTOR(10, 1)].ubTraversability[3] = ROAD;
	StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 1)].bNameId = invasion ? 1 : BLANK_SECTOR;
	auto& queue = GetJa2CampaignEventQueue();
	CHECK(queue.empty(), "isolated event queue");
	const auto sentinel = queue.schedule({112501, 27, 0, ONETIME_EVENT, EVENT_GROUP_ABOUT_TO_ARRIVE, 0});
	CampaignEventQueueNode* hireEvent = nullptr;
	if (pendingHire)
	{
		CHECK(AddStrategicEventChecked(EVENT_DELAYED_HIRING_OF_MERC, 2250, 2), "one real delayed-hiring event remains scheduled");
		hireEvent = queue.head() ? queue.head()->next : nullptr;
	}
	std::vector<CampaignEventSnapshot> initialEvents;
	CHECK(sentinel && queue.capture(initialEvents), "native event snapshot captured before any decision");
	const auto balance = LaptopSaveInfo.iCurrentBalance;
	const auto hireIdentity = pendingHire ? GetJa2TacticalEntityId(*repository.resolve(2)) : TacticalEntityId{};
	const auto hireEventId = hireEvent ? hireEvent->id : CampaignEventId{};
	const auto hireEventSnapshot = hireEvent ? hireEvent->snapshot() : CampaignEventSnapshot{};
	const auto pendingUnchanged = [&]() {
		if (!pendingHire) return true;
		if (!queue.validate()) return false;
		unsigned hires = 0;
		for (const auto* event = queue.head(); event; event = event->next)
			if (event->callbackId == EVENT_DELAYED_HIRING_OF_MERC)
			{
				if (event != hireEvent || event->id != hireEventId || !(event->snapshot() == hireEventSnapshot)) return false;
				++hires;
			}
		const auto* hire = repository.resolve(2);
		return hires == 1 && hire && GetJa2TacticalEntityId(*hire) == hireIdentity &&
			hire->assignment().current() == IN_TRANSIT && hire->deployment().arrivalTime() == 2250 &&
			hire->employment().endTime() == 13740 && !hire->roster().inSector() &&
			!hire->deployment().isBetweenSectors() && !hire->deployment().groupId() &&
			hire->deployment().sectorX() == 9 && hire->deployment().sectorY() == 1 && !hire->deployment().sectorZ();
	};
	const auto unchanged = [&]() {
		std::vector<CampaignEventSnapshot> current;
		return queue.validate() && queue.capture(current) && current == initialEvents && queue.head() == sentinel.event &&
			GetWorldTotalSeconds() == 112500 && GamePaused() && !IsTimeBeingCompressed() &&
			!IsJa2TacticalWorldLoaded() && !gfPreBattleInterfaceActive && !fDisableMapInterfaceDueToBattle &&
			!gfTacticalPlacementGUIActive && !gfEnterTacticalPlacementGUI &&
			DialogueQueueIsEmpty() && !DialogueActive() && !PauseStateLocked() &&
			GetPendingNewScreen() != MSG_BOX_SCREEN && LaptopSaveInfo.iCurrentBalance == balance && pendingUnchanged();
	};
	DedicatedCoopArrivalState state;
	if (soldiersLand)
	{
		// The queen's helicopters set their soldiers down in the sector itself, without a group. Stock would open
		// its panel at once; for the server they become an army that arrives a minute later.
		CHECK(BindDedicatedCoopArrivalState(state), "arrival state bound");
		gpGroupList = &defenders; defenders.next = nullptr;
		gGameExternalOptions.iMaxEnemyGroupSize = 20;
		auto& landed = SectorInfo[SECTOR(9, 1)];
		SectorInfo[SECTOR(7, 1)].ubNumElites = 6;
		CheckCombatInSectorDueToUnusualEnemyArrival(ENEMY_TEAM, 7, 1, 0);
		CHECK(SectorInfo[SECTOR(7, 1)].ubNumElites == 6 && !defenders.next && unchanged(), "with nobody to fight they stay where they landed");
		landed.ubNumElites = 26;
		CheckCombatInSectorDueToUnusualEnemyArrival(ENEMY_TEAM, 9, 1, 0);
		GROUP* const army = defenders.next;
		CHECK(army && army->usGroupTeam == ENEMY_TEAM && army->pEnemyGroup && army->pEnemyGroup->ubNumElites == 20 && army->ubGroupSize == 20 &&
			landed.ubNumElites == 6 && army->fBetweenSectors && army->ubNextX == 9 && army->ubNextY == 1 && army->ubSectorX == 8 &&
			army->uiArrivalTime == 1876, "they become one army of the size the queen may send, and nobody is lost");
		CHECK(!state.size() && !state.failure() && !PauseStateLocked() && !fDisableMapInterfaceDueToBattle && !gfPreBattleInterfaceActive &&
			GetPendingNewScreen() == NO_PENDING_SCREEN && DialogueQueueIsEmpty(), "without a box, a panel or a lock");
		if (failures) return 1;
		unsigned arrivals = 0;
		for (const auto* event = queue.head(); event; event = event->next)
			if (event->callbackId == EVENT_GROUP_ARRIVAL && event->parameter == army->ubGroupID && event->scheduledSeconds == 1876u * 60u) ++arrivals;
		CHECK(arrivals == 1, "and arrive a minute later");
		DeleteStrategicEvent(EVENT_GROUP_ARRIVAL, army->ubGroupID);
		GroupArrivedAtSector(army->ubGroupID, TRUE, FALSE);
		CHECK(state.size() == 1 && !state.failure() && state.front()->kind == DedicatedCoopArrivalKind::Battle && state.front()->x == 9 &&
			state.front()->y == 1 && state.front()->group == GetJa2StrategicGroupId(army->ubGroupID) && !army->fBetweenSectors && !PauseStateLocked() &&
			!gfPreBattleInterfaceActive && GetPendingNewScreen() == NO_PENDING_SCREEN, "the players are asked about it as about any army");
		if (failures) return 1;
		NativePreBattlePreparation report;
		CHECK(PrepareDedicatedCoopArrivalBattle(state.front()->id, report) == Prepared::Prepared && report.encounterCode == ENEMY_INVASION_AIRDROP_CODE &&
			report.involvedMercs == 2 && report.actions.enterSector && report.actions.autoResolve && report.actions.retreat,
			"in the panel stock has for an attack from the air");
		// Once they go on they are an army as any other.
		CHECK(AddWaypointToPGroup(army, 10, 1), "the queen sends them on");
		InitiateGroupMovementToNextSector(army);
		CHECK(army->fBetweenSectors && army->ubNextX == 10 && NativeGroupAttackEncounterCode(*army) != ENEMY_INVASION_AIRDROP_CODE,
			"and nobody says any more that they came through the air");
		UnbindDedicatedCoopArrivalState(state);
		RemovePGroup(army);
		gpGroupList = nullptr; ResetJa2StrategicGroupDirectory(); queue.clear();
		if (!failures) std::puts("soldiers who land from the air passed");
		return failures ? 1 : 0;
	}
	if (meetsSomebody)
	{
		// The other players stand in a quiet, loaded sector while this squad reaches
		// one with bloodcats, or with somebody nobody has spoken to. Stock's boxes
		// for them could not be answered there: the squad arrives once the players are
		// on the map.
		CHECK(BindDedicatedCoopArrivalState(state), "arrival state bound");
		gpGroupList = &defenders; defenders.next = nullptr;
		const UINT8 ahead = SECTOR(10, 1);
		auto& there = StrategicMap[CALCULATE_STRATEGIC_INDEX(10, 1)];
		for (auto& place : gBloodcatPlacements[ahead]) place = {};
		for (auto& profile : gMercProfiles) { profile.Type = PROFILETYPE_AIM; profile.sSectorX = profile.sSectorY = 0; }
		SectorInfo[ahead].bBloodCats = 0; SectorInfo[ahead].uiTimeCurrentSectorWasLastLoaded = 0; there.bNameId = BLANK_SECTOR;
		const auto meets = [&](const char* what, bool expected) {
			defenders.ubSectorX = 9; defenders.ubSectorY = 1; defenders.ubNextX = 10; defenders.ubNextY = 1;
			defenders.fBetweenSectors = TRUE; defenders.uiArrivalTime = 1875; defenders.uiTraverseTime = 60;
			[[maybe_unused]] auto tactical = OverrideCurrentScreen(GAME_SCREEN);
			fInMapMode = FALSE; SetJa2TacticalWorldSector(5, 5, 0); NotifyJa2TacticalWorldLoaded(1);
			const auto random = GetGameSimulationRandomSource()->checkpoint();
			if (expected)
			{
				GroupArrivedAtSector(20, TRUE, FALSE);
				unsigned arrivals = 0;
				for (const auto* event = queue.head(); event; event = event->next)
					if (event->callbackId == EVENT_GROUP_ARRIVAL && event->parameter == 20) ++arrivals;
				CHECK(arrivals == 1 && defenders.fBetweenSectors && defenders.uiArrivalTime == 1876 && defenders.ubSectorX == 9 &&
					DedicatedCoopArrivalWaitsForMap() && GetPendingNewScreen() == NO_PENDING_SCREEN && !state.failure() &&
					GetGameSimulationRandomSource()->checkpoint() == random, what);
				DeleteStrategicEvent(EVENT_GROUP_ARRIVAL, 20);
			}
			else CHECK(!DedicatedCoopArrivalWaitsForMap(), what);
			NotifyJa2TacticalWorldUnloaded(); SetJa2TacticalWorldSector(0, 0, -1); fInMapMode = TRUE;
		};
		// While the players fight elsewhere the squad waits for the end of that, the
		// 3 to 5 minutes stock gives a second battle.
		const auto waitsForTheBattle = [&](const char* what) {
			{ [[maybe_unused]] auto map = OverrideCurrentScreen(MAP_SCREEN); SettleDedicatedCoopArrivalMapWait(); }
			defenders.ubSectorX = 9; defenders.ubSectorY = 1; defenders.ubNextX = 10; defenders.ubNextY = 1;
			defenders.fBetweenSectors = TRUE; defenders.uiArrivalTime = 1875; defenders.uiTraverseTime = 60;
			[[maybe_unused]] auto tactical = OverrideCurrentScreen(GAME_SCREEN);
			fInMapMode = FALSE; SetJa2TacticalWorldSector(5, 5, 0); NotifyJa2TacticalWorldLoaded(1);
			gTacticalStatus.fEnemyInSector = TRUE; RestoreJa2TacticalTurnState(TURNBASED | INCOMBAT, OUR_TEAM, 0);
			GroupArrivedAtSector(20, TRUE, FALSE);
			unsigned arrivals = 0;
			for (const auto* event = queue.head(); event; event = event->next)
				if (event->callbackId == EVENT_GROUP_ARRIVAL && event->parameter == 20)
				{
					++arrivals;
					CHECK(event->scheduledSeconds == defenders.uiArrivalTime * 60u, what);
				}
			CHECK(arrivals == 1 && defenders.fBetweenSectors && defenders.uiArrivalTime >= 1878 && defenders.uiArrivalTime <= 1880 &&
				defenders.ubSectorX == 9 && defenders.ubNextX == 10 && !DedicatedCoopArrivalWaitsForMap() && !state.size() && !state.failure() &&
				GetPendingNewScreen() == NO_PENDING_SCREEN && DialogueQueueIsEmpty() && !PauseStateLocked(), what);
			DeleteStrategicEvent(EVENT_GROUP_ARRIVAL, 20);
			gTacticalStatus.fEnemyInSector = FALSE; RestoreJa2TacticalTurnState(0, OUR_TEAM, 0);
			NotifyJa2TacticalWorldUnloaded(); SetJa2TacticalWorldSector(0, 0, -1); fInMapMode = TRUE;
		};
		auto& person = gMercProfiles[60];
		person.Type = PROFILETYPE_NPC; person.sSectorX = 10; person.sSectorY = 1; person.bSectorZ = 0;
		person.bLife = 80; person.bMercStatus = 0; person.ubLastDateSpokenTo = 0; person.ubMiscFlags = 0;
		meets("somebody unspoken to in the wilderness waits for the map", true);
		waitsForTheBattle("nobody is asked about a stranger during a battle elsewhere");
		{ [[maybe_unused]] auto map = OverrideCurrentScreen(MAP_SCREEN); SettleDedicatedCoopArrivalMapWait(); }
		person.sSectorX = 0;
		SectorInfo[ahead].bBloodCats = 6;
		meets("so do the bloodcats of a lair", true);
		waitsForTheBattle("a lair of bloodcats waits for the end of a battle elsewhere");
		{ [[maybe_unused]] auto map = OverrideCurrentScreen(MAP_SCREEN); SettleDedicatedCoopArrivalMapWait(); }
		SectorInfo[ahead].bBloodCats = 0;
		for (auto& place : gBloodcatPlacements[ahead]) { place.PlacementType = BLOODCAT_PLACEMENT_AMBUSH; place.ubAmbushChance = 20; }
		meets("and a sector where they may ambush the squad", true);
		waitsForTheBattle("so does a sector where they may ambush the squad");
		{ [[maybe_unused]] auto map = OverrideCurrentScreen(MAP_SCREEN); SettleDedicatedCoopArrivalMapWait(); }
		meets("nothing waits any more on the map", false);
		{
			// Somebody still fights elsewhere: the squad waits like one that reaches
			// the army, and nobody is asked anything.
			defenders.ubSectorX = 9; defenders.ubSectorY = 1; defenders.ubNextX = 10; defenders.ubNextY = 1;
			defenders.fBetweenSectors = TRUE; defenders.uiArrivalTime = 1875; defenders.uiTraverseTime = 60;
			[[maybe_unused]] auto tactical = OverrideCurrentScreen(GAME_SCREEN);
			fInMapMode = FALSE; SetJa2TacticalWorldSector(5, 5, 0); NotifyJa2TacticalWorldLoaded(1);
			gTacticalStatus.fEnemyInSector = TRUE;
			GroupArrivedAtSector(20, TRUE, FALSE);
			CHECK(defenders.fBetweenSectors && defenders.ubSectorX == 9 && defenders.uiArrivalTime >= 1878 &&
				defenders.uiArrivalTime <= 1880 && !DedicatedCoopArrivalWaitsForMap() && !state.failure() &&
				GetPendingNewScreen() == NO_PENDING_SCREEN, "during a battle elsewhere the squad waits a few minutes at a time");
			DeleteStrategicEvent(EVENT_GROUP_ARRIVAL, 20);
			gTacticalStatus.fEnemyInSector = FALSE;
			NotifyJa2TacticalWorldUnloaded(); SetJa2TacticalWorldSector(0, 0, -1); fInMapMode = TRUE;
		}
		UnbindDedicatedCoopArrivalState(state);
		gpGroupList = nullptr; ResetJa2StrategicGroupDirectory(); queue.clear();
		if (!failures) std::puts("all native arrivals that meet somebody passed");
		return failures ? 1 : 0;
	}
	if (loadedSector)
	{
		// Walls 3/3n: the players stand in the quiet, loaded sector the army
		// group reaches. Stock would ask for reinforcements or open its
		// pre-battle panel there, and nobody could answer; instead the arrival
		// waits a minute for the map, where it is the ordinary decision.
		CHECK(BindDedicatedCoopArrivalState(state), "arrival state bound");
		attacker.ubSectorX = 10; attacker.ubPrevX = 11; attacker.ubNextX = 9; attacker.ubNextY = 1;
		attacker.fBetweenSectors = TRUE; attacker.uiArrivalTime = 1875; attacker.uiTraverseTime = 60;
		const auto marching = attacker;
		const auto random = GetGameSimulationRandomSource()->checkpoint();
		const auto stillMarching = [&](UINT32 arrival) {
			return attacker.ubSectorX == 10 && attacker.ubNextX == 9 && attacker.fBetweenSectors &&
				attacker.uiArrivalTime == arrival && enemies.ubNumTroops == 7 && !state.size() && !state.failure() &&
				GetGameSimulationRandomSource()->checkpoint() == random && !gfPreBattleInterfaceActive &&
				!fDisableMapInterfaceDueToBattle && !gfEnteringMapScreen && !PauseStateLocked() && DialogueQueueIsEmpty() &&
				!DialogueActive() && GetPendingNewScreen() == NO_PENDING_SCREEN;
		};
		const auto setInSector = [&](BOOLEAN inSector) {
			for (unsigned index = 0; index < 2; ++index) repository.resolve(index)->roster().inSector() = inSector;
		};
		{
			[[maybe_unused]] auto tactical = OverrideCurrentScreen(GAME_SCREEN);
			fInMapMode = FALSE; setInSector(TRUE);
			SetJa2TacticalWorldSector(9, 1, 0); NotifyJa2TacticalWorldLoaded(1);
			std::vector<CampaignEventSnapshot> current;
			gTacticalStatus.fEnemyInSector = TRUE;
			CHECK(!PostponeDedicatedCoopArrivalForMap(&attacker) && queue.capture(current) && current == initialEvents &&
				stillMarching(1875) && !DedicatedCoopArrivalWaitsForMap(), "a known enemy in the sector leaves the arrival to stock's reinforcements");
			gTacticalStatus.fEnemyInSector = FALSE;
			RestoreJa2TacticalTurnState(TURNBASED | INCOMBAT, OUR_TEAM, 0);
			CHECK(!PostponeDedicatedCoopArrivalForMap(&attacker) && queue.capture(current) && current == initialEvents &&
				stillMarching(1875) && !DedicatedCoopArrivalWaitsForMap(), "a battle in the sector leaves the arrival to stock's reinforcements");
			RestoreJa2TacticalTurnState(0, OUR_TEAM, 0);
			GroupArrivedAtSector(80, TRUE, FALSE);
			unsigned arrivals = 0;
			for (const auto* event = queue.head(); event; event = event->next)
				if (event->callbackId == EVENT_GROUP_ARRIVAL && event->parameter == 80)
				{
					++arrivals;
					CHECK(event->snapshot() == (CampaignEventSnapshot{1876u * 60u, 80, 0, ONETIME_EVENT, EVENT_GROUP_ARRIVAL, 0}),
						"the arrival is booked again exactly one game minute later");
				}
			CHECK(arrivals == 1 && queue.validate() && stillMarching(1876) && DedicatedCoopArrivalWaitsForMap(),
				"an army group reaching the loaded sector waits for the map before it moves, without a draw, box, quote or lock");
			NotifyJa2TacticalWorldUnloaded(); SetJa2TacticalWorldSector(0, 0, -1);
			fInMapMode = TRUE; setInSector(FALSE);
		}
		SettleDedicatedCoopArrivalMapWait();
		CHECK(IsDedicatedCoopStarterMissionMapReady() && !DedicatedCoopArrivalWaitsForMap() &&
			!PostponeDedicatedCoopArrivalForMap(&attacker) && stillMarching(1876), "back on the map nothing waits any more");
		GroupArrivedAtSector(80, TRUE, FALSE);
		const auto* decision = state.front();
		CHECK(decision && state.size() == 1 && !state.failure() && decision->kind == DedicatedCoopArrivalKind::Battle &&
			decision->group == GetJa2StrategicGroupId(80) && decision->dialogGroup == GetJa2StrategicGroupId(20) &&
			decision->x == 9 && decision->y == 1 && attacker.ubSectorX == 9 && !attacker.fBetweenSectors &&
			attacker.ubGroupSize == marching.ubGroupSize, "the same arrival on the map is the ordinary battle decision");
		UnbindDedicatedCoopArrivalState(state);
		RemovePGroupWaypoints(&attacker); RemovePGroupWaypoints(&defenders);
		gpGroupList = nullptr; ResetJa2StrategicGroupDirectory(); queue.clear();
		if (!failures) std::puts("all native loaded-sector arrival tests passed");
		return failures ? 1 : 0;
	}
	CHECK(BindDedicatedCoopArrivalState(state) &&
		DeferDedicatedCoopArrival(DedicatedCoopArrivalKind::Battle, &attacker, &defenders) && state.front() && !state.failure(),
		"native enemy arrival retains the attacker and distinct friendly dialog group");
	if (!state.front()) return 1;
	const auto pending = *state.front();
	CHECK(pending.group == GetJa2StrategicGroupId(80) && pending.dialogGroup == GetJa2StrategicGroupId(20) &&
		pending.x == 9 && pending.y == 1 && pending.worldSeconds == 112500 && unchanged(), "exact defensive context is deferred without native mutation");
	if (militiaStays) SectorInfo[SECTOR(9, 1)].ubNumberOfCivsAtLevel[0] = 3;
	auto& defender = *repository.resolve(0); defender.assignment().fallAsleep();
	NativePreBattlePreparation report; report.encounterCode = 244;
	const auto untouched = report;
	const auto before = GetGameSimulationRandomSource()->checkpoint();
	CHECK(PrepareDedicatedCoopArrivalBattle(pending.id + 1, report) == Prepared::StaleDecision && SamePreparation(report, untouched),
		"stale defensive decision cannot prepare or overwrite output");
	const auto exactAttacker = attacker; const auto exactEnemies = enemies;
	for (unsigned fault = 0; fault < 12; ++fault)
	{
		if (fault == 0) attacker.pEnemyGroup = nullptr;
		if (fault == 1) attacker.usGroupTeam = MILITIA_TEAM;
		if (fault == 2) attacker.fVehicle = TRUE;
		if (fault == 3) attacker.ubTransportationMask = CAR;
		if (fault == 4) attacker.ubGroupSize = 0;
		if (fault == 5) attacker.ubGroupSize = 6;
		if (fault == 6) enemies.ubNumTroops = 0;
		if (fault == 7) enemies.ubNumElites = 1;
		if (fault == 8) attacker.fBetweenSectors = TRUE;
		if (fault == 9) attacker.ubSectorX = 10;
		if (fault == 10) defender.assignment().current() = IN_TRANSIT;
		if (fault == 11) members[1].actor = members[0].actor;
		CHECK(PrepareDedicatedCoopArrivalBattle(pending.id, report) != Prepared::Prepared && SamePreparation(report, untouched) &&
			!state.failure() && !state.preparedBattle() && !IsHeadlessPreBattleActive() && defender.assignment().isAsleep() &&
			GetGameSimulationRandomSource()->checkpoint() == before && unchanged(),
			"invalid enemy union/team/vehicle/count/location or defender identity rejects before wake, RNG, events or UI");
		attacker = exactAttacker; enemies = exactEnemies; defender.assignment().current() = 0;
		members[1].actor = GetJa2TacticalEntityId(*repository.resolve(1));
	}
	// A patrol can have moved on during a battle, and keep the numbers of it.
	enemies.ubTroopsInBattle = 2;
	CHECK(PrepareDedicatedCoopArrivalBattle(pending.id, report) == Prepared::Prepared && state.preparedBattle() &&
		!enemies.ubTroopsInBattle && IsHeadlessPreBattleActive() && !defender.assignment().isAsleep(), "native defensive battle prepares exactly once and wakes its defenders");
	if (!state.preparedBattle()) return 1;
	CHECK(report.encounterCode == (invasion ? ENEMY_INVASION_CODE : ENEMY_ENCOUNTER_CODE) &&
		report.involvedMercs == 2 && report.uninvolvedMercs == (pendingHire ? 1u : 0u) &&
		report.actions.enterSector && report.actions.autoResolve && report.actions.retreat && !report.actions.tacticalPlacement,
		"native defensive encounter/invasion and permissions exclude the pending hire from involved mercs");
	CHECK(ResolvePreBattleGroup() == &attacker && PlayerMercInvolvedInThisCombat(&defender) &&
		(!pendingHire || !PlayerMercInvolvedInThisCombat(repository.resolve(2))) && unchanged(),
		"logical defensive battle uses the hostile group while preserving the unrelated pending hire and event");
	CoopSession::CoopCampaignArrival observation;
	CHECK(state.captureObservation(observation) && observation.stage == CoopSession::CoopCampaignArrivalStage::Prepared &&
		observation.involvedMercs == 2 && observation.uninvolvedMercs == (pendingHire ? 1u : 0u) && observation.nativeEnterSector &&
		!observation.nativePlacement, "published native preparation exposes a usable forced-entry decision");
	const auto preparedRandom = GetGameSimulationRandomSource()->checkpoint();
	for (unsigned retry = 0; retry < 32; ++retry)
	{
		NativePreBattlePreparation duplicate;
		CHECK(PrepareDedicatedCoopArrivalBattle(pending.id, duplicate) == Prepared::Prepared && SamePreparation(duplicate, report) &&
			GetGameSimulationRandomSource()->checkpoint() == preparedRandom && unchanged(), "defensive retries return the exact native cache without another draw or event");
	}
	CHECK(EnterDedicatedCoopArrivalBattle(pending.id, Deployment::Spread) == Enter::UnsupportedDecision && unchanged(),
		"defending an occupied sector never substitutes player-arrival Spread deployment");
	for (unsigned retry = 0; retry < 4; ++retry)
		CHECK(EnterDedicatedCoopArrivalBattle(pending.id, Deployment::Forced) == Enter::MapUnavailable &&
			state.size() == 1 && !state.failure() && GetGameSimulationRandomSource()->checkpoint() == preparedRandom && unchanged(),
			"valid defensive entry reaches the actual missing-map boundary, not an IN_TRANSIT eligibility rejection");
	if (militiaStays)
	{
		// Stock's Retreat button hands the battle to autoresolve when militia stay.
		CHECK(RetreatFromDedicatedCoopArrivalBattle(pending.id) == Retreat::Retreated && !state.failure() && state.size() == 1 &&
			!IsHeadlessPreBattleActive() && !state.preparedBattle(), "the mercs retreat though militia stay");
		const auto* fight = state.front();
		CHECK(fight && fight->kind == DedicatedCoopArrivalKind::MilitiaBattle && fight->group == GetJa2StrategicGroupId(80) &&
			!fight->dialogGroup.valid() && fight->x == 9 && fight->y == 1 && fight->z == 0 && fight->worldSeconds == GetWorldTotalSeconds(),
			"and the militia's own battle comes next, at the same minute");
		CHECK(state.captureObservation(observation) && !observation.decision && defenders.fBetweenSectors &&
			(defenders.uiFlags & GROUPFLAG_JUST_RETREATED_FROM_BATTLE) && !attacker.fBetweenSectors && attacker.ubSectorX == 9 &&
			NumNonPlayerTeamMembersInSector(9, 1, MILITIA_TEAM) == 3 && enemies.ubIntention != PURSUIT,
			"nobody has to decide it, the squad is on the road, and the army stays to fight the militia");
	}
	if (retreat)
	{
		const auto firstRecords = gMercProfiles[21].records.usBattlesRetreated;
		const auto secondRecords = gMercProfiles[22].records.usBattlesRetreated;
		const auto hireRecords = gMercProfiles[6].records.usBattlesRetreated;
		const auto cost = GetSectorMvtTimeForGroupWithoutUiCache(SECTOR(9, 1), EAST_STRATEGIC_MOVE, &defenders);
		CHECK(cost >= 0, "native defensive retreat destination is reachable");
		if (cost < 0) return 1;
		const auto minutes = cost ? static_cast<UINT32>(cost) : 5u;
		CHECK(RetreatFromDedicatedCoopArrivalBattle(pending.id + 1) == Retreat::StaleDecision && unchanged(),
			"stale retreat preserves the defensive decision and delayed hire");
		CHECK(RetreatFromDedicatedCoopArrivalBattle(pending.id) == Retreat::Retreated &&
			!state.failure() && !state.size() && !IsHeadlessPreBattleActive(),
			"actual defensive retreat succeeds with an unrelated pending hire at the same landing sector");
		CHECK(defenders.fBetweenSectors && defenders.ubNextX == 10 && defenders.ubNextY == 1 &&
			defenders.uiTraverseTime == minutes && defenders.uiArrivalTime == 1875 + minutes &&
			(defenders.uiFlags & GROUPFLAG_JUST_RETREATED_FROM_BATTLE) && !defenders.pWaypoints,
			"native defenders depart for their previous sector with the exact native traversal and arrival time");
		for (unsigned index = 0; index < 2; ++index)
		{
			const auto* actor = repository.resolve(index);
			CHECK(actor && actor->deployment().isBetweenSectors() && !actor->roster().inSector() &&
				actor->deployment().groupId() == defenders.ubGroupID && actor->assignment().current() == 0 &&
				actor->strategicPath().empty(), "only ordinary defenders join native retreat movement");
		}
		CHECK(gMercProfiles[21].records.usBattlesRetreated == firstRecords + 1 &&
			gMercProfiles[22].records.usBattlesRetreated == secondRecords + 1 &&
			gMercProfiles[6].records.usBattlesRetreated == hireRecords && pendingUnchanged(),
			"retreat records apply once to defenders while the pending actor and exact delayed-hire event remain untouched");
		unsigned arrivals = 0, warnings = 0, pursuits = 0;
		CHECK(queue.validate(), "native defensive retreat leaves a valid event queue");
		for (const auto* event = queue.head(); event; event = event->next)
		{
			if (event == sentinel.event || event == hireEvent) continue;
			if (event->callbackId == EVENT_GROUP_ARRIVAL && event->parameter == defenders.ubGroupID)
			{
				++arrivals;
				CHECK(event->snapshot() == (CampaignEventSnapshot{defenders.uiArrivalTime * 60u, 20, 0,
					ONETIME_EVENT, EVENT_GROUP_ARRIVAL, 0}), "native retreat posts the exact ordinary-group arrival event");
			}
			else if (event->callbackId == EVENT_GROUP_ABOUT_TO_ARRIVE && event->parameter == defenders.ubGroupID)
			{
				++warnings;
				CHECK(event->snapshot() == (CampaignEventSnapshot{(defenders.uiArrivalTime - 30u) * 60u, 20, 0,
					ONETIME_EVENT, EVENT_GROUP_ABOUT_TO_ARRIVE, 0}), "native retreat posts the exact advance warning when required");
			}
			else if (event->callbackId == EVENT_GROUP_ARRIVAL && event->parameter == attacker.ubGroupID)
			{
				++pursuits;
				CHECK(event->snapshot() == (CampaignEventSnapshot{attacker.uiArrivalTime * 60u, 80, 0,
					ONETIME_EVENT, EVENT_GROUP_ARRIVAL, 0}), "native enemy pursuit retains its actual delayed arrival event");
			}
			else CHECK(false, "retreat must not manufacture another event or replay the delayed hire");
		}
		CHECK(arrivals == 1 && warnings == (minutes > 30u ? 1u : 0u) && pursuits == 1 &&
			attacker.fBetweenSectors && attacker.ubNextX == 10 && attacker.ubNextY == 1 &&
			enemies.ubIntention == PURSUIT && attacker.uiArrivalTime >= defenders.uiArrivalTime + 5u,
			"real native retreat schedules one departure and enemy pursuit without merging the pending hire");
		CHECK(queue.head() == sentinel.event && sentinel.event->snapshot() == initialEvents.front() &&
			GamePaused() && !IsTimeBeingCompressed() && GetWorldTotalSeconds() == pending.worldSeconds &&
			!IsJa2TacticalWorldLoaded() && !gfPreBattleInterfaceActive && !fDisableMapInterfaceDueToBattle &&
			!gfTacticalPlacementGUIActive && !gfEnterTacticalPlacementGUI && !PauseStateLocked() &&
			DialogueQueueIsEmpty() && !DialogueActive() && GetPendingNewScreen() != MSG_BOX_SCREEN &&
			LaptopSaveInfo.iCurrentBalance == balance && state.captureObservation(observation) && !observation.decision,
			"retreat clears only the prepared decision and preserves paused clock, funds, unrelated event and headless state");
		std::vector<CampaignEventSnapshot> committedEvents;
		CHECK(queue.capture(committedEvents), "committed native retreat queue captured");
		const auto committedRandom = GetGameSimulationRandomSource()->checkpoint();
		for (unsigned retry = 0; retry < 32; ++retry)
		{
			std::vector<CampaignEventSnapshot> current;
			CHECK(RetreatFromDedicatedCoopArrivalBattle(pending.id) == Retreat::NotPending && queue.capture(current) &&
				current == committedEvents && GetGameSimulationRandomSource()->checkpoint() == committedRandom && pendingUnchanged() &&
				gMercProfiles[21].records.usBattlesRetreated == firstRecords + 1 &&
				gMercProfiles[22].records.usBattlesRetreated == secondRecords + 1 &&
				gMercProfiles[6].records.usBattlesRetreated == hireRecords,
				"duplicate defensive retreat cannot replay movement, records, enemy pursuit or delayed hire");
		}
	}
	else if (!militiaStays)
	{
		const auto old = GetJa2TacticalEntityId(defender);
		CHECK(ReleaseJa2TacticalEntity(defender), "release defender identity for stale cache test");
		++defender.identity().incarnation();
		CHECK(AdoptJa2TacticalEntity(defender) && GetJa2TacticalEntityId(defender) != old, "defender slot reincarnated");
		members[0].actor = GetJa2TacticalEntityId(defender);
		CHECK(PrepareDedicatedCoopArrivalBattle(pending.id, report) == Prepared::GroupChanged &&
			EnterDedicatedCoopArrivalBattle(pending.id, Deployment::Forced) == Enter::GroupChanged && unchanged(),
			"prepared defense cannot follow a replaced friendly actor");
		CHECK(ReleaseJa2StrategicGroup(attacker) && AdoptJa2StrategicGroup(attacker) &&
			PrepareDedicatedCoopArrivalBattle(pending.id, report) == Prepared::GroupChanged && unchanged(),
			"prepared defense cannot follow a reincarnated enemy group slot");
	}
	UnbindDedicatedCoopArrivalState(state);
	CHECK(!DedicatedCoopArrivalDecisionPending() && !IsHeadlessPreBattleActive(), "native logical battle tears down without a screen");
	RemovePGroupWaypoints(&attacker); RemovePGroupWaypoints(&defenders);
	gpGroupList = nullptr; ResetJa2StrategicGroupDirectory(); queue.clear();
	if (!failures) std::puts("all native defensive arrival tests passed");
	return failures ? 1 : 0;
}
