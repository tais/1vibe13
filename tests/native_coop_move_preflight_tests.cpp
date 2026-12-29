#include "move_diagnostic_capture.h"
#include "TacticalActorAnimationTransitions.h"
#include "TacticalActorRouteExecution.h"
// Native pathfinding and MoveToGrid execution with inert animation pixels.
// Reproduce the exhausted standing tile-wait seen in the closed co-op trace.
#include "DedicatedCoopBattleMenus.h"
#include "DedicatedCoopBattleView.h"
#include "DedicatedCoopConversation.h"
#include "DedicatedCoopTacticalHost.h"
#include "DedicatedServerOptions.h"
#include "Animation Control.h"
#include "Animation Data.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "Isometric Utils.h"
#include "Items.h"
#include "Weapons.h"
#include "Game Clock.h"
#include "Timer Control.h"
#include "MemMan.h"
#include "FileMan.h"
#include "Font.h"
#include "Font Control.h"
#include "message.h"
#include "Overhead.h"
#include "PATHAI.H"
#include "Points.h"
#include "renderworld.h"
#include "Soldier Profile Constants.h"
#include "SoldierRepository.h"
#include "Simulation Commands.h"
#include "Handle Doors.h"
#include "HandItemUse.h"
#include "Rotting Corpses.h"
#include "Handle Items.h"
#include "Dialogue Control.h"
#include "opplist.h"
#include "Keys.h"
#include "Interactive Tiles.h"
#include "Explosion Control.h"
#include "World Items.h"
#include "Render Fun.h"
#include "TacticalActorVisibility.h"
#include "TacticalActorWeaponHandling.h"
#include "Interface.h"
#include "interface Dialogue.h"
#include "faces.h"
#include "TacticalActor.h"
#include "TacticalActorAnimationState.h"
#include "TacticalActorConditions.h"
#include "TacticalActorMedicalSession.h"
#include "TacticalActorSkills.h"
#include "TacticalActorMovementState.h"
#include "TacticalActorPendingActionTypes.h"
#include "TacticalActorWorldPlacement.h"
#include "TacticalActorStateFlags.h"
#include "TacticalCheckpointReadiness.h"
#include "ai.h"
#include "TacticalEntityHost.h"
#include "TacticalInterruptHost.h"
#include "TacticalWorldAdapter.h"
#include "World Tile Map.h"
#include "structure.h"
#include "worldman.h"
#include "connect.h"
#include "random.h"
#include "sgp.h"
#include "worlddef.h"
#include "Exit Grids.h"
#include "Tile Animation.h"
#include "Event Pump.h"
#include <Engine/Core/SimulationRandom.h>
#include <array>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <tuple>
#include <vector>
#include <thread>
#include <chrono>
#include <filesystem>
#include <memory>
#include <fstream>
#include <vfs/Core/vfs.h>
#include <vfs/Core/vfs_init.h>

extern UINT8* gubGridNoMarkers;
extern BOOLEAN gfConversationPending;
extern FACETYPE* gpCurrentTalkingFace;
extern void HandlePendingInitConv();
extern UINT16 gubAnimSurfaceIndex[TOTALBODYTYPES][NUMANIMATIONSTATES];
extern UINT16 gubAnimSurfaceItemSubIndex[TOTALBODYTYPES][NUMANIMATIONSTATES];
int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
extern EXITGRID* ExitGridTable;
extern HVOBJECT FontObjs[MAX_FONTS];
extern UINT16 gusNumExitGrids;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{ std::fprintf(stderr, "unexpected shutdown: %s\n", message ? message : ""); std::exit(1); }

int main()
{
	int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::fprintf(stderr, "FAIL %d: %s\n", __LINE__, m); } } while (0)
	const auto fixtureRoot = std::filesystem::temp_directory_path() /
		("ja2-native-retained-movement-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
	std::filesystem::create_directories(fixtureRoot / "scripts");
	{
		std::ofstream script(fixtureRoot / "scripts/Overhead.lua");
		script << "function HandleAtNewGridNo() end\n";
		CHECK(script.good(), "native arrival Lua callback fixture written");
		std::ofstream plans(fixtureRoot / "AI.ini");
		plans << "[Modularized Tactical AI]\nNumFactories = 1\nFactory_0 = NullPlanFactory\n";
		CHECK(plans.good(), "an AI plan that does nothing is written for an enemy who hears something");
	}
	CHECK(InitializeMemoryManager(), "native memory manager initialized");
	vfs_init::VfsConfig vfsConfig;
	auto* profile = new vfs_init::Profile();
	profile->m_name = L"native-retained-movement";
	profile->m_root = vfs::Path(fixtureRoot.generic_u8string()); profile->m_writable = false;
	auto* location = new vfs_init::Location(); location->m_type = L"DIRECTORY";
	profile->addLocation(location, true); vfsConfig.addProfile(profile, true);
	CHECK(vfs_init::initVirtualFileSystem(vfsConfig, false) && InitializeFileManager(nullptr),
		"native arrival callback VFS mounted");
	if (failures) return 1;
	CHECK(InstallGameSimulationRandom(20260928) == GameSimulationRandomInstallError::None, "native RNG installed");
	auto& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(),
		"native runtime starts");
	auto& repository = GetJa2SoldierRepository();
	repository.initializeSlots(); ResetJa2TacticalActorRosters(); ResetJa2TacticalInterruptForNewWorld();
	CHECK(AllocateWorldTileMap(static_cast<std::uint32_t>(WORLD_MAX)), "native logical world allocated");
	gubWorldMovementCosts = static_cast<UINT8 (*)[MAXDIR][2]>(
		MemAlloc(static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2));
	if (!gubWorldMovementCosts || !GetWorldTileMapSize() || failures) return 1;
	std::memset(gubWorldMovementCosts, TRAVELCOST_FLAT, static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2);
	InitRenderParams(0); NotifyJa2TacticalWorldLoaded(1);
	CHECK(InitPathAI(), "real native pathfinder initializes");
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
	gbPlayerNum = OUR_TEAM; gusSelectedSoldier = NOBODY;
	is_networked = is_client = is_server = false;
	gGameOptions.fNewTraitSystem = FALSE;
	gGameSettings.fOptions[TOPTION_ALT_PATHFINDING] = FALSE;
	APBPConstants[AP_MAXIMUM] = 100;
	APBPConstants[AP_GET_WOUNDED_DIVISOR] = 4;
	APBPConstants[AP_MOVEMENT_FLAT] = 4;
	APBPConstants[AP_MODIFIER_WALK] = 0;
	APBPConstants[BP_RATIO_RED_PTS_TO_NORMAL] = 100;
	for (auto& team : gTacticalStatus.Team)
	{ team.bFirstID = SoldierID{1}; team.bLastID = SoldierID{0}; }
	gTacticalStatus.Team[OUR_TEAM].bFirstID = gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{4};
	auto& actor = *repository.resolve(4);
	actor.identity().id() = SoldierID{4}; actor.identity().incarnation() = 5;
	actor.identity().profile() = NO_PROFILE; actor.identity().bodyType() = REGMALE;
	actor.roster().active() = actor.roster().inSector() = TRUE;
	actor.roster().team() = OUR_TEAM; actor.status().flags() = SOLDIER_PC;
	actor.assignment().current() = 0;
	actor.vitals().health() = actor.vitals().maximumHealth() = 80;
	actor.vitals().breath() = actor.vitals().maximumBreath() = 76;
	actor.actionPoints().current() = 82;
	const INT32 origin = 20546, oldDestination = 20555, newDestination = 18965;
	actor.position().gridNo() = origin; actor.position().level() = FIRST_LEVEL;
	actor.position().direction() = NORTH; actor.pathing().desiredDirection() = NORTH;
	actor.movement().mode() = WALKING;
	actor.animationPlayback().state() = STANDING;
	actor.pathing().destinationGrid() = origin;
	actor.pathing().finalDestinationGrid() = oldDestination;
	actor.pathing().pathIndex() = actor.pathing().pathSize() = 30;
	actor.movement().waitForGrid(origin + 1, 1);
	actor.runtime().pendingAction.pathSearchSourceGrid = 731;
	CHECK(AdoptJa2TacticalEntity(actor), "exact native actor adopted");
	const auto id = GetJa2TacticalEntityId(actor);
	DedicatedCoopTacticalJa2LiveState live(game);
	const TacticalActor stopped = actor;
	auto* campaignRandom = GetGameSimulationRandomSource();
	CHECK(campaignRandom != nullptr, "campaign random stream available");
	gubGlobalPathFlags = PATH_THROUGH_PEOPLE | PATH_IGNORE_PERSON_AT_DEST;
	gubNPCAPBudget = 1; gubNPCDistLimit = 1; gfEstimatePath = TRUE;
	gfPathAroundObstacles = FALSE; gfPlotPathToExitGrid = TRUE; gfNPCCircularDistLimit = TRUE;
	gfPlotPathEndDirection = 7;
	std::fill_n(guiPathingData, MAX_PATH_DATA_LENGTH, UINT32(77));
	auto state = [&] {
		std::array<UINT16, MAX_PATH_LIST_SIZE> path{};
		std::copy_n(actor.pathing().path(), path.size(), path.begin());
		return std::make_tuple(actor.position().gridNo(), actor.position().worldX(), actor.position().worldY(),
			actor.pathing().destinationGrid(), actor.pathing().destinationX(), actor.pathing().destinationY(),
			actor.movement().outOfActionPoints(), actor.actionPoints().current(), actor.vitals().breath(),
			actor.pathing().pathIndex(), actor.pathing().pathSize(), actor.pathing().finalDestinationGrid(), path,
			actor.movement().delayCounter(), actor.movement().delayedFlags(), actor.movement().continuedPathValid(),
			actor.animationPlayback().state(), actor.animationIntent().pendingAnimation(),
			actor.animationIntent().pendingDirection(), actor.animationIntent().continuationMode(),
			actor.position().direction(), actor.pathing().desiredDirection(), actor.animationActivity().turningIncrement(),
			actor.pendingAction().action(), actor.status().flags(), actor.runtime().pendingAction.pathSearchSourceGrid,
			campaignRandom->checkpoint(), campaignRandom->consumptionEpoch(),
			gubGlobalPathFlags, gubNPCAPBudget, gubNPCDistLimit, gfEstimatePath, gfPathAroundObstacles,
			gfPlotPathToExitGrid, gfNPCCircularDistLimit, gfPlotPathEndDirection, guiPathingData,
			std::vector<UINT32>(guiPathingData, guiPathingData + MAX_PATH_DATA_LENGTH));
	};
	auto rejected = [&](TacticalMoveFailure expected, const char* message) {
		const auto before = state();
		TacticalMoveDiagnostic diagnostic;
		CHECK(!TacticalActorRouteExecution::canBeginMoveToGrid(actor, newDestination, WALKING, false, &diagnostic) &&
			diagnostic.reason == expected && state() == before, message);
	};
	actor.actionPoints().current() = 0;
	rejected(TacticalMoveFailure::InsufficientPoints, "unaffordable stopped route fails preflight without spending or clearing state");
	actor = stopped; actor.identity().bodyType() = TOTALBODYTYPES;
	rejected(TacticalMoveFailure::LiveRouteContext, "invalid native body type is rejected before animation/path indexing");
	actor = stopped; actor.position().level() = SECOND_LEVEL + 1;
	rejected(TacticalMoveFailure::LiveRouteContext, "invalid native level is rejected before tile-cost indexing");
	actor = stopped; actor.position().gridNo() = WORLD_MAX;
	rejected(TacticalMoveFailure::LiveRouteContext, "invalid native origin is rejected before pathfinding");
	actor = stopped; actor.vitals().health() = 0;
	rejected(TacticalMoveFailure::Health, "dead actor cannot begin a native route");
	actor = stopped; actor.animationPlayback().state() = WALKING;
	rejected(TacticalMoveFailure::NonIdlePose, "live locomotion cannot be replaced using a delayed flag");
	actor = stopped; actor.pathing().pathIndex() = 29;
	rejected(TacticalMoveFailure::PathUnconsumed, "unconsumed route cannot be replaced even in standing animation");
	actor = stopped; actor.animationPlayback().state() = HOPFENCE;
	rejected(TacticalMoveFailure::AnimationActivity, "active HOPFENCE remains excluded despite ANIM_STATIONARY");
	actor = stopped; actor.movement().clearDelay(); actor.pathing().finalDestinationGrid() = origin;
	auto accepted = [&](INT32 destination, const char* message) {
		const auto before = state();
		TacticalMoveDiagnostic diagnostic;
		CHECK(TacticalActorRouteExecution::canBeginMoveToGrid(actor, destination, WALKING, false, &diagnostic) &&
			diagnostic.reason == TacticalMoveFailure::None && state() == before, message);
	};
	// All thirty stored steps taken and no further way found: they stand there.
	actor.pathing().finalDestinationGrid() = oldDestination;
	accepted(newDestination, "a merc whose long route ended short of its destination takes a new one");
	actor.pathing().finalDestinationGrid() = origin;
	// Pressed to the ground by fire: the player's order ends it, as in stock
	// (requestPath, StopCowering). Civilians' and enemies' cowering is not the player's.
	for (UINT16 animation : {UINT16(COWERING), UINT16(COWERING_PRONE)})
	{
		actor.animationPlayback().state() = animation;
		accepted(newDestination, "a player's merc who cowers under fire takes a walk order");
		CHECK(!TacticalActorRouteExecution::haltedEnRoute(actor), "a cowering merc without route left is not halted on the way");
		actor.roster().team() = ENEMY_TEAM;
		rejected(TacticalMoveFailure::NonIdlePose, "nobody else's cowering ends with a walk order");
		actor.roster().team() = OUR_TEAM;
		actor.identity().bodyType() = FATCIV;
		rejected(TacticalMoveFailure::NonIdlePose, "a civilian body's cowering is not stock's merc cowering");
		actor.identity().bodyType() = REGMALE;
	}
	// A merc's fidget, which stock plays for the mercs nobody selected: the order cuts it off.
	for (UINT16 animation : {UINT16(BIGBUY_HEADTURN), UINT16(BIGGUY_STONE), UINT16(REG_SPIT), UINT16(FEM_LOOK)})
	{
		actor.animationPlayback().state() = animation;
		accepted(newDestination, "a player's merc who fidgets takes a walk order");
		actor.roster().team() = ENEMY_TEAM;
		rejected(TacticalMoveFailure::NonIdlePose, "nobody else's fidget ends with a walk order");
		actor.roster().team() = OUR_TEAM;
	}
	actor.animationPlayback().state() = PRONE_UP;
	rejected(TacticalMoveFailure::NonIdlePose, "getting up is no fidget");
	actor.animationPlayback().state() = STANDING;
	// A merc who stops in deep water treads it. A walk order takes them out, and
	// so does an order to run, as in stock: they swim until it is dry.
	{
		const auto ground = gpWorldLevelData[origin].ubTerrainID;
		const auto dry = actor.position().terrainType();
		gpWorldLevelData[origin].ubTerrainID = actor.position().terrainType() = DEEP_WATER;
		actor.animationPlayback().state() = DEEP_WATER_TRED;
		accepted(newDestination, "a merc who treads deep water takes a walk order");
		TacticalMoveDiagnostic swims;
		CHECK(TacticalActorRouteExecution::canBeginMoveToGrid(actor, newDestination, RUNNING, false, &swims), "and an order to run");
		CHECK(!TacticalActorRouteExecution::canBeginMoveToGrid(actor, newDestination, CRAWLING, false, &swims) &&
			swims.reason == TacticalMoveFailure::MovementMode, "nobody crawls in water");
		actor.animationPlayback().state() = LOW_TO_DEEP_WATER;
		rejected(TacticalMoveFailure::NonIdlePose, "wading into deep water is not rest");
		// Why a stance is refused: stock names each reason in its own line.
		actor.animationPlayback().state() = STANDING;
		CHECK(AnswerDedicatedCoopStance(id, ANIM_CROUCH) == DedicatedCoopStanceAnswer::NotHere, "nobody crouches in water");
		gpWorldLevelData[origin].ubTerrainID = ground;
		actor.position().terrainType() = dry;
		const auto points = actor.actionPoints().current();
		const auto crouch = APBPConstants[AP_CROUCH];
		APBPConstants[AP_CROUCH] = 6;
		CHECK(AnswerDedicatedCoopStance(id, ANIM_CROUCH) == DedicatedCoopStanceAnswer::Allowed, "a merc with points crouches");
		actor.actionPoints().current() = 1;
		CHECK(AnswerDedicatedCoopStance(id, ANIM_CROUCH) == DedicatedCoopStanceAnswer::TooFewPoints, "one point is too few");
		actor.animationActivity().nonInterruptible() = TRUE;
		CHECK(AnswerDedicatedCoopStance(id, ANIM_CROUCH) == DedicatedCoopStanceAnswer::NotNow, "nor in the middle of something");
		actor.animationActivity().nonInterruptible() = FALSE;
		actor.actionPoints().current() = points; APBPConstants[AP_CROUCH] = crouch;
	}
	actor.animationPlayback().state() = END_COWER;
	rejected(TacticalMoveFailure::NonIdlePose, "stance transition is not an ordinary idle boundary even on a completed route");
	actor = stopped; actor.status().flags() |= SOLDIER_COWERING;
	rejected(TacticalMoveFailure::ActionLockOrCowering, "retained cowering work cannot be cleared by replacement admission");
	for (UINT16 animation : {UINT16(READY_RIFLE_STAND), UINT16(END_RIFLE_STAND),
		UINT16(SHOOT_RIFLE_STAND), UINT16(CATCH_STANDING)})
	{
		actor = stopped; actor.animationPlayback().state() = animation;
		rejected((animation == SHOOT_RIFLE_STAND || animation == CATCH_STANDING) ? TacticalMoveFailure::AnimationActivity : TacticalMoveFailure::NonIdlePose, "raising, lowering, firing and catch animations are not steady ready poses");
	}
	actor = stopped; actor.animationIntent().queueAnimation(HOPFENCE);
	actor.animationActivity().turningUntilDone() = TRUE;
	actor.animationIntent().continueAfterStance(2);
	actor.status().flags() |= SOLDIER_LOCKPENDINGACTIONCOUNTER;
	rejected(TacticalMoveFailure::PendingAnimation, "pending standing HOPFENCE preserves its continuation and action lock");
	actor = stopped; actor.animationIntent().queueDirection(EAST);
	rejected(TacticalMoveFailure::PendingDirection, "queued facing work is not an ordinary tile wait");
	actor = stopped; actor.pathing().desiredDirection() = EAST; actor.animationActivity().turningIncrement() = 1;
	rejected(TacticalMoveFailure::DirectionMismatch, "native facing work remains pending without an intent direction or movement turn flag");
	actor = stopped; actor.pendingAction().begin(1);
	rejected(TacticalMoveFailure::PendingAction, "pending native action cannot be cleared by replacement admission");
	actor = stopped; actor.schedule().beginDoorContinuation(origin + 1);
	rejected(TacticalMoveFailure::ScheduleDoor, "schedule door work cannot be replaced");
	actor = stopped; actor.animationActivity().turningToShoot() = TRUE;
	rejected(TacticalMoveFailure::TurningToShoot, "attack work cannot be replaced");
	actor = stopped; actor.movement().setContinuedPath(oldDestination);
	rejected(TacticalMoveFailure::ContinuedPath, "native path continuation remains pending");
	actor = stopped; actor.movement().delayedFlags() = DELAYED_MOVEMENT_FLAG_PATH_THROUGH_PEOPLE;
	CHECK(TacticalActorRouteExecution::canBeginMoveToGrid(actor, newDestination, WALKING, false),
		"a merc who has come to push through people takes a new order too");
	actor.roster().team() = CIV_TEAM;
	rejected(TacticalMoveFailure::RetainedRoute, "somebody else's escalated wait cannot lend its old policy to a new destination");
	actor.roster().team() = gbPlayerNum;
	actor = stopped; actor.movement().pauseMovement();
	rejected(TacticalMoveFailure::MovementPaused, "paused native movement is not an ordinary tile wait");
	CHECK(TacticalActorRouteExecution::movementPausedEnRoute(actor), "a pause with an unreached final tile holds the merc");
	actor.movement().clearDelay(); actor.pathing().finalDestinationGrid() = origin;
	CHECK(!TacticalActorRouteExecution::movementPausedEnRoute(actor),
		"a pause left from a finished route is stale (stock's next walk lifts it before its first step)");
	actor.pathing().pathIndex() = 29;
	CHECK(TacticalActorRouteExecution::movementPausedEnRoute(actor), "a pause with path left to walk holds the merc");
	actor = stopped;
	const auto before = state();
	UINT8 offThreadDirection = 255;
	bool offThreadAccepted = true;
	TacticalMoveFailure offThreadFailure = TacticalMoveFailure::None;
	std::thread other([&] {
		offThreadAccepted = FindBestPathForMoveAdmission(actor, newDestination, FIRST_LEVEL, WALKING, offThreadDirection, &offThreadFailure);
	});
	other.join();
	CHECK(!offThreadAccepted && offThreadFailure == TacticalMoveFailure::ProbeWrongThread && offThreadDirection == 255 && state() == before,
		"path admission refuses other threads without touching native globals or output");
	// 10.10: stock's move cursor cost (PlotPath) runs in the same probe scope:
	// never on another thread, nothing without a path, and every borrowed
	// global (the poisoned ones above and the path scratch) comes back.
	{
		const auto previewBefore = state();
		INT16 offThreadCost = -1;
		bool offThreadPriced = true;
		std::thread previewer([&] { offThreadPriced = PreviewPlotPathCost(actor, newDestination, WALKING, offThreadCost); });
		previewer.join();
		CHECK(!offThreadPriced && offThreadCost == -1 && state() == previewBefore,
			"the move preview refuses other threads without touching native globals or output");
		INT16 cost = -1;
		CHECK(PreviewPlotPathCost(actor, newDestination, WALKING, cost) && cost > 0 && state() == previewBefore,
			"the move preview prices a route and restores the path globals, the actor and the campaign stream");
		// The coloured path of the same route: the same scope, and nothing is drawn here.
		std::vector<PlottedFootstep> steps;
		const bool plotted = PreviewPlotPathSteps(actor, newDestination, WALKING, steps);
		CHECK(plotted && !steps.empty() && state() == previewBefore,
			"the footsteps of a route are read without touching the path globals, the actor or the campaign stream");
		bool drawn = false, known = true;
		for (const PlottedFootstep& step : steps)
		{
			known = known && !TileIsOutOfBounds(step.grid) && step.entering >= 1 && step.entering <= 8 &&
				step.leaving >= 9 && step.leaving <= 16 && step.colour <= 4;
			drawn = drawn || (!TileIsOutOfBounds(step.grid) && GetMapElement(step.grid).pObjectHead != nullptr);
		}
		CHECK(known, "every footstep has a tile, stock's two feet and one of stock's colours");
		CHECK(!drawn, "and none of them is put into the server's world");
		std::memset(gubWorldMovementCosts, TRAVELCOST_BLOCKED, static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2);
		INT16 blockedCost = -1;
		CHECK(!PreviewPlotPathCost(actor, newDestination, WALKING, blockedCost) && blockedCost == -1 &&
			state() == previewBefore, "a move without a path has no price and changes nothing");
		CHECK(!PreviewPlotPathSteps(actor, newDestination, WALKING, steps) && steps.empty() && state() == previewBefore,
			"nor has it footsteps");
		std::memset(gubWorldMovementCosts, TRAVELCOST_FLAT, static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2);
	}
	CHECK(!live.canBeginMoveToGrid(id, origin, WALKING, false, false) && state() == before,
		"same-tile request does not cancel the old route");
	std::memset(gubWorldMovementCosts, TRAVELCOST_BLOCKED, static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2);
	rejected(TacticalMoveFailure::NoPath, "unreachable replacement preserves the old delayed route and path scratch");
	std::memset(gubWorldMovementCosts, TRAVELCOST_FLAT, static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2);
	for (bool alternate : {false, true})
	{
		gGameSettings.fOptions[TOPTION_ALT_PATHFINDING] = alternate;
		actor = stopped;
		const auto preserved = state();
		const bool ready = live.canBeginMoveToGrid(id, newDestination, WALKING, false, false);
		CHECK(ready && state() == preserved,
			"both native pathfinders isolate poisoned policy, output scratch and campaign RNG including monotonic work");
		actor.actionPoints().current() = 0;
		rejected(TacticalMoveFailure::InsufficientPoints, "both native pathfinders preserve campaign RNG and poisoned globals on low-AP rejection");
		actor = stopped;
		std::memset(gubWorldMovementCosts, TRAVELCOST_BLOCKED, static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2);
		rejected(TacticalMoveFailure::NoPath, "both native pathfinders preserve campaign RNG and poisoned globals when no path exists");
		std::memset(gubWorldMovementCosts, TRAVELCOST_FLAT, static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2);
	}
	gGameSettings.fOptions[TOPTION_ALT_PATHFINDING] = FALSE;
	// Stock's exit walk (11.26b): an exit tile is an obstacle to every route
	// (TRAVELCOST_EXITGRID) but the one stock plans with gfPlotPathToExitGrid
	// (strategicmap.cpp, JumpIntoAdjacentSector). The fixture's poisoned TRUE
	// flag must neither open an ordinary route nor be left changed.
	{
		const INT32 exitTile = newDestination;
		for (int direction = 0; direction < MAXDIR; ++direction)
			gubWorldMovementCosts[exitTile][direction][0] = TRAVELCOST_EXITGRID;
		EXITGRID* const savedTable = ExitGridTable;
		const UINT16 savedCount = gusNumExitGrids;
		EXITGRID basement;
		basement.iMapIndex = exitTile; basement.usGridNo = 8048;
		basement.ubGotoSectorX = 10; basement.ubGotoSectorY = 1; basement.ubGotoSectorZ = 0;
		ExitGridTable = &basement; gusNumExitGrids = 1;
		auto exitWalk = [&](bool reverse, bool exitGridPath, INT8 level, TacticalMoveFailure expected,
			const char* message) {
			actor = stopped; actor.position().level() = level;
			const auto before = state();
			TacticalMoveDiagnostic diagnostic;
			const bool admitted = TacticalActorRouteExecution::canBeginMoveToGrid(
				actor, exitTile, WALKING, reverse, &diagnostic, exitGridPath);
			CHECK(admitted == (expected == TacticalMoveFailure::None) && diagnostic.reason == expected &&
				state() == before, message);
		};
		exitWalk(false, false, FIRST_LEVEL, TacticalMoveFailure::NoPath, "an ordinary walk cannot end on an exit tile");
		exitWalk(false, true, FIRST_LEVEL, TacticalMoveFailure::None,
			"stock's exit walk reaches the exit tile and leaves the path policy as it found it");
		exitWalk(true, true, FIRST_LEVEL, TacticalMoveFailure::ExitGridDestination, "an exit walk is never backwards");
		exitWalk(false, true, SECOND_LEVEL, TacticalMoveFailure::ExitGridDestination, "an exit walk starts on the ground");
		actor = stopped;
		CHECK(live.canBeginMoveToGrid(id, exitTile, WALKING, false, true) &&
			!live.canBeginMoveToGrid(id, exitTile, WALKING, false, false),
			"the live state passes stock's exit walk on");
		TacticalMoveFailure why = TacticalMoveFailure::None;
		CHECK(!live.canBeginMoveToGrid(id, exitTile, WALKING, false, false, &why) && why == TacticalMoveFailure::NoPath,
			"and says why a walk is refused");
		gusNumExitGrids = 0;
		exitWalk(false, true, FIRST_LEVEL, TacticalMoveFailure::ExitGridDestination, "an exit walk goes only to an exit tile");
		ExitGridTable = savedTable; gusNumExitGrids = savedCount;
		std::memset(gubWorldMovementCosts, TRAVELCOST_FLAT, static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2);
	}
	actor = stopped;
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED, OUR_TEAM, 0);
	for (UINT16 animation : {UINT16(AIM_RIFLE_STAND), UINT16(AIM_RIFLE_CROUCH), UINT16(AIM_RIFLE_PRONE),
		UINT16(AIM_DUAL_STAND), UINT16(AIM_DUAL_CROUCH), UINT16(AIM_DUAL_PRONE),
		UINT16(AIM_ALTERNATIVE_STAND), UINT16(PUNCH_BREATH), UINT16(NINJA_BREATH), UINT16(KNIFE_BREATH)})
	{
		actor = stopped; actor.animationPlayback().state() = animation;
		const auto readyBefore = state();
		CHECK(live.canBeginMoveToGrid(id, newDestination, WALKING, false, false) && state() == readyBefore,
			"quiescent native weapon-ready poses preserve fresh-move eligibility");
	}
	actor = stopped;
	actor.movement().clearDelay(); actor.pathing().finalDestinationGrid() = origin;
	actor.animationPlayback().state() = WALKING;
	const auto completedBefore = state();
	CHECK(live.canBeginMoveToGrid(id, newDestination, WALKING, false, false) && state() == completedBefore,
		"completed native locomotion presentation remains eligible for a fresh move");
	// A route that ended on stock's do-not-move frame (code 402) leaves the
	// pause set; stock ignores it and the next walk lifts it.
	actor.movement().pauseMovement();
	const auto stalePausedBefore = state();
	CHECK(live.canBeginMoveToGrid(id, newDestination, WALKING, false, false) && state() == stalePausedBefore,
		"a stale pause on completed locomotion does not hold the merc");
	actor.animationPlayback().state() = STANDING;
	const auto stalePausedStanding = state();
	CHECK(live.canBeginMoveToGrid(id, newDestination, WALKING, false, false) && state() == stalePausedStanding,
		"a stale pause on a merc standing at his finished route does not hold him");
	actor = stopped;
	const auto noncombatBefore = state();
	const bool admitted = live.canBeginMoveToGrid(id, newDestination, WALKING, false, false);
	CHECK(admitted && state() == noncombatBefore, "installed noncombat tile wait admits a fresh route without side effects");
	gubGlobalPathFlags = 0; gubNPCAPBudget = 0; gubNPCDistLimit = 0;
	gfEstimatePath = FALSE; gfPathAroundObstacles = TRUE; gfPlotPathToExitGrid = FALSE; gfNPCCircularDistLimit = FALSE;

	for (bool enabled : {false, true})
	{
		actor = stopped; actor.animationIntent().queueDirection(EAST);
		const auto beforeTrace = state();
		MoveDiagnosticCapture trace(enabled);
		CHECK(trace.valid(), "trace capture opens");
		const bool accepted = live.canBeginMoveToGrid(id, newDestination, WALKING, false, false);
		const auto output = trace.finish();
		CHECK(!accepted && state() == beforeTrace, "opt-in admission trace preserves native rejection, route, actor and RNG");
		CHECK(enabled ? output.find("stage=admission reason=pending-direction") != std::string::npos : output.empty(),
			"admission diagnostics are explicit opt-in and name the actual guard");
	}
	actor = stopped;
	ETRLEObject frames[8]{}; SGPVObject video{};
	video.usNumberOfObjects = 8; video.pETRLEObject = frames;
	const auto savedSurface = gAnimSurfaceDatabase[0];
	gAnimSurfaceDatabase[0].hVideoObject = &video;
	gAnimSurfaceDatabase[0].uiNumDirections = 8; gAnimSurfaceDatabase[0].uiNumFramesPerDir = 1;
	gAnimSurfaceDatabase[0].bStructDataType = NO_STRUCT; gAnimSurfaceDatabase[0].bProfile = -1;
	for (UINT16 animation : {UINT16(STANDING), UINT16(WALKING), UINT16(RUNNING)})
	{ gubAnimSurfaceIndex[REGMALE][animation] = 0; gubAnimSurfaceItemSubIndex[REGMALE][animation] = INVALID_ANIMATION; }
	CHECK(BindJa2SimulationCommandExecutor(game), "real native MoveToGrid executor binds");
	std::uint64_t frame = 0;
	auto dispatchTo = [&](INT32 destination, UINT16 mode) {
		BeginSimulationCommandFrameBudget(++frame, 1);
		return TryDispatchSimulationCommandNow(SimulationCommand{MoveToGridCommand{
			id, destination, mode, false, false, SimulationCommandSource::NetworkPeer,
			TacticalMoveOrigin::TeamAwareUi, TacticalPendingActionPolicy::Clear, TacticalCommandAuthorityPolicy::DedicatedCoop}});
	};
	auto dispatch = [&] { return dispatchTo(newDestination, WALKING); };
	actor.animationIntent().queueAnimation(HOPFENCE); actor.animationActivity().turningUntilDone() = TRUE;
	actor.animationIntent().continueAfterStance(2); actor.status().flags() |= SOLDIER_LOCKPENDINGACTIONCOUNTER;
	const auto pendingRace = state();
	{
		MoveDiagnosticCapture trace(true);
		const auto result = dispatch();
		const auto output = trace.finish();
		CHECK(result.status == SimulationCommandDispatchStatus::Discarded && state() == pendingRace,
			"traversal beginning after admission is rejected by actual Move execution before any route/pending mutation");
		CHECK(output.find("stage=execution-readiness reason=pending-animation") != std::string::npos,
			"actual execution labels its own single revalidation failure");
	}
	actor = stopped;
	auto& blocker = *repository.resolve(5);
	blocker.position().gridNo() = newDestination; blocker.position().level() = FIRST_LEVEL;
	blocker.roster().active() = blocker.roster().inSector() = TRUE; blocker.vitals().health() = 80;
	STRUCTURE occupied{}; occupied.usStructureID = 5; occupied.fFlags = STRUCTURE_PERSON;
	GetMapElement(newDestination).pStructureHead = GetMapElement(newDestination).pStructureTail = &occupied;
	CHECK(WhoIsThere2(newDestination, FIRST_LEVEL) == SoldierID{5}, "native target occupancy is real");
	const auto occupiedRace = state();
	CHECK(dispatch().status == SimulationCommandDispatchStatus::Discarded && state() == occupiedRace,
		"target occupied after admission rejects execution without inheriting delayed ignore-person policy or losing old route");
	GetMapElement(newDestination).pStructureHead = GetMapElement(newDestination).pStructureTail = nullptr;
	actor = stopped;
	gubNPCAPBudget = 1;
	{
		MoveDiagnosticCapture trace(true);
		const auto result = dispatch();
		const auto output = trace.finish();
		CHECK(result.status == SimulationCommandDispatchStatus::Discarded &&
			output.find("stage=execution-path-start reason=native-path-start-rejected") != std::string::npos &&
			output.find("firstStep=1") != std::string::npos,
			"actual legacy path start failure is distinct from successful fresh preflight");
	}
	gubNPCAPBudget = 0;
	actor = stopped;
	if (admitted)
	{
		const auto nativeDrawsBefore = campaignRandom->consumptionEpoch();
		const auto result = dispatch();
		CHECK(result.status == SimulationCommandDispatchStatus::Applied && !actor.movement().delayed() &&
			!actor.movement().continuedPathValid() && actor.pathing().finalDestinationGrid() == newDestination &&
			actor.pathing().pathIndex() < actor.pathing().pathSize() && actor.animationPlayback().state() == WALKING,
			"actual accepted MoveToGrid releases old wait and starts a fresh native route");
		CHECK(actor.position().gridNo() == origin && actor.actionPoints().current() == 82,
			"route acceptance does not claim arrival or spend later movement AP");
		CHECK(campaignRandom->consumptionEpoch() > nativeDrawsBefore,
			"accepted ordinary native path execution retains its existing campaign RNG behavior");
	}
	actor.animationCache().reset(); actor = stopped;
	actor.animationPlayback().state() = AIM_RIFLE_STAND;
	actor.movement().clearDelay(); actor.pathing().pathIndex() = actor.pathing().pathSize() = 0;
	actor.pathing().finalDestinationGrid() = origin;
	CHECK(dispatch().status == SimulationCommandDispatchStatus::Applied &&
		actor.animationPlayback().state() == WALKING && actor.pathing().pathIndex() < actor.pathing().pathSize() &&
		actor.pathing().finalDestinationGrid() == newDestination && actor.position().gridNo() == origin &&
		actor.actionPoints().current() == 82,
		"actual dedicated move preserves native ready-to-walking transition without claiming arrival");

	gubGridNoMarkers = static_cast<UINT8*>(MemAlloc(WORLD_MAX));
	CHECK(gubGridNoMarkers != nullptr, "native arrival sight markers allocated");
	if (!gubGridNoMarkers) return 1;
	std::memset(gubGridNoMarkers, 0, WORLD_MAX);
	// Drive the real Overhead final-destination branch: arrival cancels the
	// route before the option deliberately retains locomotion and pauses it.
	// Pixel frames are inert; native arrival, policy, admission and dispatch run.
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
	gGameExternalOptions.fNoStandingAnimAdjustInCombat = TRUE;
	APBPConstants[AP_START_RUN_COST] = 7;
	CHECK(AddJa2ActiveTacticalActor(id) >= 0, "arrival actor enters real overhead roster");
	for (UINT16 retainedAnimation : {UINT16(WALKING), UINT16(RUNNING)})
	{
		actor.animationCache().reset(); actor = stopped;
		actor.movement().clearDelay();
		actor.animationPlayback().state() = retainedAnimation;
		actor.animationPlayback().code() = 0;
		actor.movement().mode() = retainedAnimation;
		actor.pathing().pathIndex() = 0; actor.pathing().pathSize() = 1;
		actor.pathing().path()[0] = NORTH;
		actor.pathing().finalDestinationGrid() = origin;
		INT16 centerX = 0, centerY = 0;
		ConvertGridNoToCenterCellXY(origin, &centerX, &centerY);
		actor.position().setWorldCoordinates(centerX, centerY);
		actor.pathing().destinationX() = centerX; actor.pathing().destinationY() = centerY;
		actor.movement().markPastXDestination(); actor.movement().markPastYDestination();
		actor.renderBindings().faceIndex() = -1;
		actor.timing().start(SoldierTimingComponent::Timer::AnimationUpdate, 0);
		gusAnimInst[retainedAnimation][0] = 1;
		giTimerCounters[TOVERHEAD] = 0;
		CHECK(ExecuteOverhead(), "real native overhead arrival runs");
		CHECK(actor.animationPlayback().state() == retainedAnimation &&
			actor.pathing().pathIndex() == 0 && actor.pathing().pathSize() == 0 &&
			actor.pathing().finalDestinationGrid() == origin && actor.movement().outOfActionPoints() &&
			actor.position().worldX() == centerX && actor.position().worldY() == centerY &&
			!actor.animationIntent().hasPendingAnimation() && actor.actionPoints().current() == 82,
			"native arrival retains paused locomotion at tile center after clearing its route");
		const TacticalActor retained = actor;
		for (bool alternate : {false, true})
		{
			gGameSettings.fOptions[TOPTION_ALT_PATHFINDING] = alternate;
			const auto preserved = state();
			CHECK(live.canBeginMoveToGrid(id, newDestination, retainedAnimation, false, false) && state() == preserved,
				"both native pathfinders admit actual retained zero-route arrival without mutation");
		}
		gGameSettings.fOptions[TOPTION_ALT_PATHFINDING] = FALSE;
		actor.movement().setOutOfActionPoints(false);
		rejected(TacticalMoveFailure::NonIdlePose, "zero-route locomotion without native pause marker remains active");
		actor = retained; actor.pathing().finalDestinationGrid() = oldDestination;
		rejected(TacticalMoveFailure::NonIdlePose, "unreached zero-route destination is not retained arrival");
		actor = retained; actor.position().worldX() += 0.25f;
		rejected(TacticalMoveFailure::NonIdlePose, "subtile locomotion cannot be mistaken for centered arrival");
		actor = retained; actor.pathing().destinationGrid() = oldDestination;
		rejected(TacticalMoveFailure::NonIdlePose, "inconsistent next tile is not completed arrival");
		actor = retained; actor.pathing().destinationY() += 1;
		rejected(TacticalMoveFailure::NonIdlePose, "inconsistent destination center is not completed arrival");
		// Halted on the way (out of points, a sighting, an interrupt): stock's
		// next move click plans a new route from here.
		actor = retained; actor.pathing().pathSize() = 2; actor.pathing().pathIndex() = 1;
		actor.pathing().finalDestinationGrid() = oldDestination;
		CHECK(TacticalActorRouteExecution::haltedEnRoute(actor), "the out-of-AP marker with route left is a halt");
		accepted(newDestination, "a halted merc's old route gives way to a new one");
		const TacticalActor haltedHere = actor;
		actor.movement().pauseMovement();
		accepted(newDestination, "a pause on the halted stride ends with the new order too");
		actor = haltedHere; actor.movement().setOutOfActionPoints(false);
		rejected(TacticalMoveFailure::PathUnconsumed, "a merc still walking is not halted");
		actor = haltedHere; actor.movement().waitForGrid(origin + 1, 1);
		rejected(TacticalMoveFailure::PathUnconsumed, "a wait for a tile on the way is not a halt");
		actor = haltedHere; actor.movement().setContinuedPath(oldDestination);
		rejected(TacticalMoveFailure::ContinuedPath, "a continued path is still pending work");
		actor = haltedHere; actor.actionPoints().current() = 0;
		rejected(TacticalMoveFailure::InsufficientPoints, "a halted merc needs the points for the first step");
		RestoreJa2TacticalTurnState(ACTIVE | TURNBASED, OUR_TEAM, 0);
		actor = haltedHere;
		rejected(TacticalMoveFailure::PathUnconsumed, "outside combat a route left is not a halt");
		// At rest on the way in real time: out of breath, they fell and got up again,
		// or the route found no further way after its last stored step.
		actor.movement().setOutOfActionPoints(false);
		for (const UINT16 taken : {UINT16(1), UINT16(2)})
		{
			actor.pathing().pathIndex() = taken;
			for (UINT16 animation : {UINT16(STANDING), UINT16(CROUCHING), UINT16(PRONE)})
			{
				actor.animationPlayback().state() = animation;
				accepted(newDestination, "a merc at rest on the way takes a new route in real time");
			}
			const TacticalActor rested = actor;
			CHECK(!TacticalActorRouteExecution::waitsForTile(actor) && !TacticalActorRouteExecution::endTileWait(actor),
				"at rest is no wait");
			actor.movement().waitForGrid(origin + 1, 1);
			CHECK(TacticalActorRouteExecution::waitsForTile(actor) && !TacticalActorRouteExecution::haltedEnRoute(actor),
				"a merc who stands until the next tile is free");
			actor.movement().delayedFlags() |= DELAYED_MOVEMENT_FLAG_PATH_THROUGH_PEOPLE;
			CHECK(TacticalActorRouteExecution::endTileWait(actor) && !actor.movement().delayed() &&
				(actor.movement().delayedFlags() & DELAYED_MOVEMENT_FLAG_PATH_THROUGH_PEOPLE) == 0 &&
				actor.pathing().pathSize() == 0 && actor.pathing().finalDestinationGrid() == origin,
				"another order ends the wait and the way");
			actor = rested;
			actor.movement().waitForGrid(origin + 1, 1); actor.movement().pauseMovement();
			rejected(TacticalMoveFailure::MovementPaused, "not while they wait for a tile or a pause to end");
			actor = rested; actor.animationPlayback().state() = KNEEL_UP;
			CHECK(!TacticalActorRouteExecution::haltedEnRoute(actor), "nor while they get up for it");
			actor = rested; actor.animationIntent().queueAnimation(WALKING);
			CHECK(!TacticalActorRouteExecution::haltedEnRoute(actor), "nor with the next step already queued");
			actor = rested;
		}
		CHECK(TacticalActorRouteExecution::endHaltedRoute(actor) && actor.pathing().pathSize() == 0 &&
			actor.pathing().finalDestinationGrid() == origin, "another order ends what is left of it");
		actor = haltedHere; actor.movement().setOutOfActionPoints(false); actor.animationPlayback().state() = STANDING;
		// What ExitCombatMode leaves of a halted walk: the steps, with the merc's own tile as destination.
		actor.pathing().finalDestinationGrid() = origin;
		for (UINT16 animation : {UINT16(STANDING), UINT16(CROUCHING), UINT16(PRONE), UINT16(COWERING_PRONE)})
		{
			actor.animationPlayback().state() = animation;
			accepted(newDestination, "the rest of a walk the battle ended does not hold the merc in real time");
		}
		actor.animationPlayback().state() = WALKING;
		rejected(TacticalMoveFailure::PathUnconsumed, "a merc still in stride in real time is not halted");
		RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
		for (UINT16 animation : {UINT16(STANDING), UINT16(PRONE), UINT16(COWERING_PRONE)})
		{
			actor = haltedHere; actor.animationPlayback().state() = animation;
			actor.movement().setOutOfActionPoints(false);
			accepted(newDestination, "a merc stopped on the way in an idle or cowering pose takes a new route");
		}
		actor = retained; actor.animationIntent().queueAnimation(HOPFENCE);
		rejected(TacticalMoveFailure::PendingAnimation, "retained arrival cannot replace pending fence traversal");
		actor = retained; actor.animationPlayback().state() = HOPFENCE;
		rejected(TacticalMoveFailure::AnimationActivity, "active traversal cannot reuse retained arrival marker");
		actor = retained; actor.animationPlayback().state() = SWATTING;
		rejected(TacticalMoveFailure::NonIdlePose, "crouched movement excluded by native retention policy stays rejected");
		actor = retained; actor.movement().setNetworkDelayed(true);
		rejected(TacticalMoveFailure::NonIdlePose, "network-delayed locomotion is not the native retained boundary");
		actor = retained; actor.status().flags() |= SOLDIER_PAUSEANIMOVE;
		rejected(TacticalMoveFailure::NonIdlePose, "animation-move pause flag cannot reuse retained arrival marker");
		actor = retained; actor.status().flags() &= ~SOLDIER_PC;
		rejected(TacticalMoveFailure::NonIdlePose, "native retention is limited to player merc policy");
		actor = retained; gGameExternalOptions.fNoStandingAnimAdjustInCombat = FALSE;
		rejected(TacticalMoveFailure::NonIdlePose, "disabled retention policy cannot admit zero-route locomotion");
		gGameExternalOptions.fNoStandingAnimAdjustInCombat = TRUE;
		RestoreJa2TacticalTurnState(ACTIVE | TURNBASED, OUR_TEAM, 0);
		rejected(TacticalMoveFailure::NonIdlePose, "realtime zero-route locomotion cannot use combat retention policy");
		RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
		actor = retained; actor.actionPoints().current() = 0;
		rejected(TacticalMoveFailure::InsufficientPoints, "retained arrival still requires native first-step AP");
		actor = retained;
		if (retainedAnimation == RUNNING)
		{
			const INT32 nextGrid = NewGridNo(origin, DirectionInc(NORTH));
			const INT16 retainedCost = ActionPointCost(&actor, nextGrid, NORTH, RUNNING);
			actor.animationPlayback().state() = STANDING;
			const INT16 restartedCost = ActionPointCost(&actor, nextGrid, NORTH, RUNNING);
			CHECK(restartedCost == retainedCost + GetAPsStartRun(&actor) && restartedCost > retainedCost,
				"native cost proves forcing standing would add the run restart surcharge");
			actor = retained;
		}
		for (bool alternate : {false, true})
		{
			gGameSettings.fOptions[TOPTION_ALT_PATHFINDING] = alternate;
			actor.animationCache().reset(); actor = retained;
			actor.position().direction() = WEST; actor.pathing().desiredDirection() = WEST;
			actor.movement().animationDirection() = WEST;
			for (INT32 destination : {origin - 1, origin - 2})
			{
				INT16 targetX = 0, targetY = 0;
				ConvertGridNoToCenterCellXY(destination, &targetX, &targetY);
				const INT16 beforeAP = actor.actionPoints().current();
				const INT16 stepCost = ActionPointCost(&actor, destination, WEST, retainedAnimation);
				CHECK(stepCost == 4, "retained native step excludes the seven-AP run restart surcharge");
				CHECK(dispatchTo(destination, retainedAnimation).status == SimulationCommandDispatchStatus::Applied &&
					actor.animationPlayback().state() == retainedAnimation && !actor.movement().outOfActionPoints() &&
					actor.pathing().pathIndex() == 0 && actor.pathing().pathSize() == 1 &&
					actor.pathing().destinationGrid() == destination && actor.pathing().finalDestinationGrid() == destination &&
					actor.pathing().destinationX() == targetX && actor.pathing().destinationY() == targetY &&
					actor.actionPoints().current() == beforeAP - stepCost,
					"retained route restart initializes the first native tile and charges its exact AP once");
				for (unsigned tick = 0; tick < 64; ++tick)
				{
					// Pixel frames are inert; only scheduling is advanced by the fixture.
					// Overhead owns locomotion, grid updates, route cursor and arrival.
					actor.animationPlayback().code() = 0;
					actor.timing().start(SoldierTimingComponent::Timer::AnimationUpdate, 0);
					giTimerCounters[TOVERHEAD] = 0;
					CHECK(ExecuteOverhead(), "native retained replan movement tick runs");
					if (actor.movement().outOfActionPoints() || actor.animationPlayback().state() == STANDING ||
						(actor.pathing().pathSize() != 0 && actor.pathing().pathIndex() == actor.pathing().pathSize())) break;
				}
				CHECK(actor.position().gridNo() == destination && actor.position().worldX() == targetX && actor.position().worldY() == targetY &&
					actor.pathing().destinationGrid() == destination && actor.pathing().finalDestinationGrid() == destination &&
					actor.pathing().pathIndex() == 0 && actor.pathing().pathSize() == 0 && actor.movement().outOfActionPoints() &&
					actor.animationPlayback().state() == retainedAnimation,
					"consecutive native retained route reaches exact next tile center and native arrival boundary");
				CHECK(actor.actionPoints().current() == beforeAP - stepCost,
					"actual retained arrival preserves the one native step debit without a run restart charge");
			}
			CHECK(TacticalActorWorldPlacement::removeFromGrid(actor), "consecutive arrival fixture releases native world placement");
		}
		gGameSettings.fOptions[TOPTION_ALT_PATHFINDING] = FALSE;
		actor.animationCache().reset(); actor = retained;
	}

	// Use a real rifle: the earlier ready-pose admission case has empty hands
	// and therefore never enters WALKING_WEAPON_RDY. Pixels remain inert while
	// native Overhead owns every coordinate, route cursor, debit and arrival.
	gGameExternalOptions.fAllowWalkingWithWeaponRaised = TRUE;
	gGameExternalOptions.ubEnergyCostForWeaponWeight = 0;
	gGameExternalOptions.ubAllowAlternativeWeaponHolding = 0;
	APBPConstants[AP_MODIFIER_READY] = 1;
	gMAXITEMS_READ = 7;
	Item[5].usItemClass = IC_GUN;
	Weapon[5].ubWeaponType = GUN_RIFLE; Weapon[5].ubReadyTime = 6;
	Weapon[5].ubWeaponClass = RIFLECLASS; Weapon[5].ubCalibre = 1; Weapon[5].ubMagSize = 30;
	Item[6].usItemClass = IC_AMMO; Item[6].ubClassIndex = 0;
	Magazine[0].ubCalibre = 1; Magazine[0].ubMagSize = 30; Magazine[0].ubAmmoType = 0;
	Magazine[1].ubCalibre = NOAMMO; AmmoTypes[0].standardIssue = TRUE;
	for (UINT16 animation : {UINT16(AIM_RIFLE_STAND), UINT16(WALKING_WEAPON_RDY)})
	{
		gubAnimSurfaceIndex[REGMALE][animation] = 0;
		gubAnimSurfaceItemSubIndex[REGMALE][animation] = INVALID_ANIMATION;
		gusAnimInst[animation][0] = 1;
	}
	auto raisedTick = [&] {
		actor.animationPlayback().code() = 0;
		actor.timing().start(SoldierTimingComponent::Timer::AnimationUpdate, 0);
		giTimerCounters[TOVERHEAD] = 0;
		CHECK(ExecuteOverhead(), "native raised-rifle movement tick runs");
	};
	auto raisedTrace = [&](const char* stage, bool alternate) {
		std::printf("raised-walk stage=%s alternate=%u grid=%d xy=%.3f,%.3f next=%d dest=%d,%d final=%d path=%u/%u anim=%u pending=%u ap=%d noAP=%u reason=%u delay=%u paused=%u pauseAnim=%u\n",
			stage, alternate, actor.position().gridNo(), actor.position().worldX(), actor.position().worldY(),
			actor.pathing().destinationGrid(), actor.pathing().destinationX(), actor.pathing().destinationY(),
			actor.pathing().finalDestinationGrid(), actor.pathing().pathIndex(), actor.pathing().pathSize(),
			actor.animationPlayback().state(), actor.animationIntent().pendingAnimation(), actor.actionPoints().current(),
			actor.movement().outOfActionPoints(), actor.movement().stopReason(), actor.movement().delayCounter(),
			actor.movement().movementPaused(), !!(actor.status().flags() & SOLDIER_PAUSEANIMOVE));
	};
	// An enemy in plain sight behind the walking merc, so a shot has to turn it.
	auto& enemy = *repository.resolve(20);
	enemy.identity().id() = SoldierID{20}; enemy.identity().incarnation() = 6;
	enemy.identity().bodyType() = REGMALE; enemy.identity().profile() = NO_PROFILE;
	enemy.roster().active() = enemy.roster().inSector() = TRUE;
	enemy.roster().team() = ENEMY_TEAM; enemy.roster().side() = 1;
	enemy.vitals().health() = enemy.vitals().maximumHealth() = 80;
	enemy.vitals().breath() = enemy.vitals().maximumBreath() = 100;
	enemy.awareness().visibility() = 1;
	enemy.animationPlayback().state() = STANDING;
	enemy.position().gridNo() = 16415; enemy.position().level() = FIRST_LEVEL;
	CHECK(AdoptJa2TacticalEntity(enemy), "exact native enemy adopted");
	const auto enemyId = GetJa2TacticalEntityId(enemy);
	DedicatedServerOptions coopOptions; coopOptions.enabled = true; coopOptions.mode = DedicatedServerMode::Coop;
	auto fireAtTarget = [&] {
		InstallDedicatedServerOptions(coopOptions); // the attack tracker only follows a co-op server's shots
		actor.awareness().opponentKnowledge()[enemy.identity().id()] = SEEN_CURRENTLY;
		actor.attackSelection().hand() = HANDPOS;
		actor.inventory()[HANDPOS][0]->data.gun.ubGunShotsLeft = 30;
		actor.inventory()[HANDPOS][0]->data.gun.ubGunState |= GS_CARTRIDGE_IN_CHAMBER;
		return TryDispatchSimulationCommandNow(SimulationCommand{AimedFirearmAttackCommand{
			id, enemyId, enemy.position().gridNo(), enemy.position().level(), 0, 5, SimulationCommandSource::NetworkPeer}});
	};
	for (bool alternate : {false, true})
	// 1 and 2 stop the halted merc first; 3 gives the new order at once. 4 to 6
	// give another order than a walk: turn, crouch, shoot. 7 stops the server.
	for (unsigned scenario : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u})
	{
		const bool sighting = scenario != 0, traceEnabled = scenario == 2, atOnce = scenario == 3;
		gGameSettings.fOptions[TOPTION_ALT_PATHFINDING] = alternate;
		actor.animationCache().reset(); actor = stopped;
		actor.movement().clearDelay();
		actor.pathing().pathIndex() = actor.pathing().pathSize() = 0;
		actor.position().gridNo() = actor.pathing().destinationGrid() = actor.pathing().finalDestinationGrid() = 16255;
		INT16 startX = 0, startY = 0;
		ConvertGridNoToCenterCellXY(actor.position().gridNo(), &startX, &startY);
		actor.position().setWorldCoordinates(startX, startY);
		actor.pathing().destinationX() = startX; actor.pathing().destinationY() = startY;
		actor.renderBindings().faceIndex() = -1;
		actor.animationPlayback().state() = AIM_RIFLE_STAND;
		CHECK(CreateItem(5, 100, &actor.inventory()[HANDPOS]), "raised route carries a real native rifle");
		const INT16 initialAP = actor.actionPoints().current();
		// 10.10: a co-op client's move preview is stock's move cursor number,
		// and asking changes nothing. Stock's cursor prices a walk as a plain
		// walk (PlotPath leaves out the raised-weapon modifier: `0 &&`), while
		// the walk below raises the rifle (ALLOW_WALKING_WITH_WEAPON_RAISED)
		// and debits that modifier per tile; the final check pins the gap.
		// 11.22: stock's door menu greys what the merc cannot try; the preview is
		// exactly DoorMenuActionAvailable per HANDLE_DOOR_* code, and asking
		// changes nothing.
		{
			const auto before = state();
			TacticalDoorMenuPreview door, nobody;
			bool same = PreviewTacticalDoorMenu(id, actor.position().gridNo() + 1, door) && door.computed &&
				door.actionPointsAvailable == actor.actionPoints().current();
			for (UINT8 code = HANDLE_DOOR_EXAMINE; code <= HANDLE_DOOR_CROWBAR; ++code)
				same = same && (((door.available >> (code - HANDLE_DOOR_EXAMINE)) & 1u) != 0) ==
					(DoorMenuActionAvailable(&actor, code, FALSE) != FALSE);
			CHECK(same && (door.available & (1u << (HANDLE_DOOR_LOCK - HANDLE_DOOR_EXAMINE))) == 0 &&
				state() == before, "the door menu preview is stock's DoorMenuActionAvailable per row, without side effects");
			CHECK(!PreviewTacticalDoorMenu(TacticalEntityId{}, actor.position().gridNo() + 1, nobody) &&
				!PreviewTacticalDoorMenu(id, -1, nobody) && !nobody.computed, "no merc or no door is no menu");
			// The battle menus' page: what each choice costs, and what stock's
			// right-button menu greys.
			using Entry = CoopSession::CoopBattleMenuEntry;
			const CoopSession::CoopBattleMenuMerc menus = CaptureDedicatedCoopBattleMenus(actor);
			CHECK(menus.merc == id && menus.doorCost(HANDLE_DOOR_OPEN) == GetAPsToOpenDoor(&actor) &&
				menus.doorCost(HANDLE_DOOR_LOCKPICK) == GetAPsToPicklock(&actor) &&
				menus.doorCost(HANDLE_DOOR_EXAMINE) == APBPConstants[AP_EXAMINE_DOOR] &&
				menus.doorCost(HANDLE_DOOR_CROWBAR) == APBPConstants[AP_USE_CROWBAR] && menus.doorCost(HANDLE_DOOR_LOCK) == 0 &&
				!menus.isGreyed(Entry::Walk) && !menus.isGreyed(Entry::Run) && !menus.isGreyed(Entry::Look) &&
				!menus.isGreyed(Entry::Action) && !menus.isGreyed(Entry::Talk) && !menus.isGreyed(Entry::Hand) &&
				!menus.climbUp && !menus.climbDown && state() == before,
				"a merc's row has stock's door costs and greys nothing they can do, without side effects");
			CHECK(DoorMenuActionAvailable(&actor, HANDLE_DOOR_OPEN, FALSE) ==
				EnoughPoints(&actor, GetAPsToOpenDoor(&actor), APBPConstants[BP_OPEN_DOOR], FALSE), "opening asks for points alone");
			const UINT32 flags = actor.status().flags();
			actor.status().flags() |= SOLDIER_ROBOT;
			const CoopSession::CoopBattleMenuMerc robot = CaptureDedicatedCoopBattleMenus(actor);
			actor.status().flags() = flags;
			CHECK(robot.isGreyed(Entry::Run) && !robot.isGreyed(Entry::Hand), "a robot never runs");

			// Stock's words with Alt over a person: for one the merc sees, never for one the team does not.
			const INT8 seen = enemy.awareness().visibility();
			const INT8 knows = actor.awareness().opponentKnowledge()[enemy.identity().id()];
			const auto range = gGameExternalOptions.ubStraightSightRange;
			const auto helmet = gGameExternalOptions.fEnableSoldierTooltipHelmet;
			gGameExternalOptions.ubStraightSightRange = 20; gGameExternalOptions.fEnableSoldierTooltipHelmet = TRUE;
			actor.awareness().opponentKnowledge()[enemy.identity().id()] = SEEN_CURRENTLY;
			CHECK(!DedicatedCoopPersonText(actor, enemy).empty(), "a seen enemy has words");
			actor.awareness().opponentKnowledge()[enemy.identity().id()] = NOT_HEARD_OR_SEEN;
			CHECK(DedicatedCoopPersonText(actor, enemy).empty(), "one this merc does not see has none");
			actor.awareness().opponentKnowledge()[enemy.identity().id()] = SEEN_CURRENTLY;
			enemy.awareness().visibility() = -1;
			CHECK(DedicatedCoopPersonText(actor, enemy).empty(), "nor has one the team can't know of");
			enemy.awareness().visibility() = seen;
			actor.awareness().opponentKnowledge()[enemy.identity().id()] = knows;
			gGameExternalOptions.ubStraightSightRange = range; gGameExternalOptions.fEnableSoldierTooltipHelmet = helmet;
			CHECK(state() == before, "looking changes nothing");
		}
		TacticalMovePreview raisedPreview;
		{
			const auto previewBefore = state();
			TacticalMovePreview here, invalid;
			CHECK(PreviewTacticalMove(id, 15455, WALKING, raisedPreview) && raisedPreview.computed &&
				raisedPreview.possible && raisedPreview.actionPointCost == 20 &&
				raisedPreview.actionPointsAvailable == initialAP && state() == previewBefore,
				"the move preview prices the five-tile walk as stock's cursor does, without side effects");
			CHECK(PreviewTacticalMove(id, actor.position().gridNo(), WALKING, here) && !here.computed &&
				PreviewTacticalMove(id, 15455, 0xffff, invalid) && !invalid.computed && state() == previewBefore,
				"the merc's own tile and an unknown movement mode have no price");
		}
		CHECK(dispatchTo(15455, WALKING).status == SimulationCommandDispatchStatus::Applied &&
			actor.animationPlayback().state() == WALKING_WEAPON_RDY && actor.pathing().pathSize() == 5 &&
			actor.actionPoints().current() == initialAP - 5,
			"actual ready-rifle route starts native weapon-raised locomotion and charges its first tile");
		raisedTrace("start", alternate);
		INT32 observedGrid = actor.position().gridNo();
		for (unsigned tick = 0; tick < 512; ++tick)
		{
			raisedTick();
			if (actor.position().gridNo() != observedGrid)
			{
				observedGrid = actor.position().gridNo(); raisedTrace("tile", alternate);
				if (sighting && actor.pathing().pathIndex() >= 2) break;
			}
			if (actor.animationPlayback().state() != WALKING_WEAPON_RDY || actor.movement().outOfActionPoints()) break;
		}
		if (sighting)
		{
			INT16 sightX = 0, sightY = 0;
			ConvertGridNoToCenterCellXY(actor.position().gridNo(), &sightX, &sightY);
			CHECK(actor.animationPlayback().state() == WALKING_WEAPON_RDY &&
				actor.pathing().pathIndex() < actor.pathing().pathSize() &&
				(actor.position().worldX() != sightX || actor.position().worldY() != sightY),
				"sighting fixture reaches a real off-center unconsumed raised route");
			const auto beforeSighting = std::make_tuple(actor.position().gridNo(), actor.position().worldX(), actor.position().worldY(),
				actor.pathing().pathIndex(), actor.pathing().pathSize(), actor.pathing().finalDestinationGrid(), actor.actionPoints().current());
			const auto sightingRandom = std::make_pair(campaignRandom->checkpoint(), campaignRandom->consumptionEpoch());
			{
				MoveDiagnosticCapture trace(traceEnabled);
				const bool traceValid = trace.valid();
				const bool haltedForSighting = TacticalActorRouteExecution::haltForSighting(actor, true);
				const auto output = trace.finish();
				CHECK(traceValid && haltedForSighting, "actual native sighting halt accepts moving actor");
				char expected[512]{};
				std::snprintf(expected, sizeof(expected),
					"[coop-move] stage=sighting-halt actor=4:5 sightingEnemy=1 reason=1 noAP=1 "
					"animation=331 ap=67 path=2/5 grid=15775 final=15455 next=15775 "
					"world=%.6f,%.6f destination=955,985\n",
					double(actor.position().worldX()), double(actor.position().worldY()));
				CHECK(traceEnabled ? output == expected : output.empty(),
					"native sighting trace is default off and reports the exact actual halt only when enabled");
			}
			CHECK(sightingRandom == std::make_pair(campaignRandom->checkpoint(), campaignRandom->consumptionEpoch()),
				"enabled and disabled native sighting observations preserve RNG state and draw epoch");
			CHECK(beforeSighting == std::make_tuple(actor.position().gridNo(), actor.position().worldX(), actor.position().worldY(),
				actor.pathing().pathIndex(), actor.pathing().pathSize(), actor.pathing().finalDestinationGrid(), actor.actionPoints().current()) &&
				actor.movement().outOfActionPoints() && actor.movement().stopReason() == REASON_STOPPED_SIGHT &&
				actor.animationPlayback().state() == WALKING_WEAPON_RDY,
				"combat sighting deliberately pauses off-center with route and AP retained");
			raisedTrace("sighting-halt", alternate);
			const auto halted = state();
			for (unsigned tick = 0; tick < 8; ++tick) raisedTick();
			CHECK(state() == halted, "native overhead preserves the deliberate sighting halt");
			CHECK(live.canBeginMoveToGrid(id, 15455, WALKING, false, false) && state() == halted,
				"a sighting-halted route gives way to a new order, and asking changes nothing");
			const INT16 stoppedAP = actor.actionPoints().current();
			if (scenario == 7)
			{
				// The battle can be saved only when nobody is on the way. The merc
				// halted at the sighting, and an enemy who ran out of points on the
				// way to them, would stay so until their next turn.
				using Hazard = Ja2TacticalCheckpointActorHazard;
				const TacticalActor enemyBefore = enemy;
				const BOOLEAN blockerBefore = blocker.roster().active(); // an earlier fixture, never a whole actor
				blocker.roster().active() = FALSE;
				LEVELNODE enemyLand{}; // standing somewhere takes the light of the ground there
				LEVELNODE* const landBefore = GetMapElement(enemy.position().gridNo()).pLandHead;
				GetMapElement(enemy.position().gridNo()).pLandHead = &enemyLand;
				enemy.position().setWorldCoordinates(enemy.position().gridNo() % WORLD_COLS * CELL_X_SIZE + CELL_X_SIZE / 2,
					enemy.position().gridNo() / WORLD_COLS * CELL_Y_SIZE + CELL_Y_SIZE / 2);
				enemy.pathing().desiredDirection() = enemy.position().direction();
				enemy.movement().reservedGrid() = NOWHERE;
				enemy.pathing().pathSize() = 4; enemy.pathing().pathIndex() = 1;
				enemy.pathing().finalDestinationGrid() = actor.position().gridNo();
				enemy.movement().setOutOfActionPoints(true);
				enemy.aiPlanning().action() = AI_ACTION_SEEK_OPPONENT;
				enemy.aiPlanning().actionData() = actor.position().gridNo();
				enemy.aiPlanning().actionInProgress() = TRUE;
				const auto onTheWay = CaptureJa2TacticalCheckpointReadiness().actors;
				CHECK(onTheWay.busyActors == 2 && (onTheWay.hazards & Ja2TacticalCheckpointBlockingActorHazards) ==
					(static_cast<std::uint32_t>(Hazard::RouteContinuation) | static_cast<std::uint32_t>(Hazard::NonIdleAnimation)),
					"a merc and an enemy who stopped with steps left both count as moving");
				// Whoever still walks goes on, and somebody who still changes stance
				// settles that first.
				enemy.animationIntent().queueStance(ANIM_CROUCH);
				actor.movement().setOutOfActionPoints(false);
				CHECK(EndJa2HaltedRoutes() == 0 && actor.pathing().pathIndex() < actor.pathing().pathSize(),
					"the stop leaves a merc who is still walking alone");
				actor.movement().setOutOfActionPoints(true);
				CHECK(EndJa2HaltedRoutes() == 1 && enemy.pathing().pathIndex() == 1 && enemy.aiPlanning().actionInProgress(),
					"the stop ends the merc's way and leaves the busy enemy alone");
				enemy.animationIntent().clearPendingStance();
				CHECK(EndJa2HaltedRoutes() == 1 && EndJa2HaltedRoutes() == 0, "then the enemy's, and nothing is left to end");
				CHECK(actor.position().gridNo() == observedGrid && actor.position().worldX() == sightX && actor.position().worldY() == sightY &&
					actor.pathing().finalDestinationGrid() == observedGrid && actor.pathing().pathSize() == 0 &&
					actor.animationPlayback().state() == AIM_RIFLE_STAND && actor.actionPoints().current() == stoppedAP,
					"the merc stays where they halted, for no action points");
				// An enemy left with a move in progress and no way would wait for it all their next turn.
				CHECK(enemy.position().gridNo() == enemyBefore.position().gridNo() && enemy.pathing().pathSize() == 0 &&
					enemy.aiPlanning().action() == AI_ACTION_NONE && !enemy.aiPlanning().actionInProgress(),
					"the enemy stays too and decides anew in their next turn");
				const auto atRest = CaptureJa2TacticalCheckpointReadiness().actors;
				CHECK(atRest.busyActors == 0 && (atRest.hazards & Ja2TacticalCheckpointBlockingActorHazards) == 0,
					"then nobody holds the save up");
				CHECK(TacticalActorWorldPlacement::removeFromGrid(enemy) && TacticalActorWorldPlacement::removeFromGrid(actor),
					"server-stop fixture releases native world placement");
				enemy = enemyBefore;
				GetMapElement(enemy.position().gridNo()).pLandHead = landBefore;
				blocker.roster().active() = blockerBefore;
				continue;
			}
			if (scenario >= 4)
			{
				// Turning a merc who still holds a moving pose used to walk the
				// old route on: the shot never came and the battle waited for it.
				BeginSimulationCommandFrameBudget(++frame, 1);
				const auto ordered = scenario == 4
					? TryDispatchSimulationCommandNow(SimulationCommand{SetFacingCommand{id, SOUTH,
						SimulationCommandSource::NetworkPeer, TacticalEventPolicy::LocalOnly, TacticalCommandAuthorityPolicy::DedicatedCoop}})
					: scenario == 5
					? TryDispatchSimulationCommandNow(SimulationCommand{ChangeStanceCommand{id, ANIM_CROUCH,
						SimulationCommandSource::NetworkPeer, TacticalEventPolicy::LocalOnly, TacticalCommandAuthorityPolicy::DedicatedCoop}})
					: fireAtTarget();
				CHECK(ordered.status == SimulationCommandDispatchStatus::Applied, "a halted merc takes a turn, stance or fire order");
				CHECK(actor.pathing().pathIndex() == 0 && actor.pathing().pathSize() == 0 &&
					actor.pathing().finalDestinationGrid() == observedGrid,
					"another order ends what is left of the halted walk");
				const INT32 orderedGrid = actor.position().gridNo();
				bool turnedToShoot = false;
				for (unsigned tick = 0; tick < 64; ++tick)
				{
					CHECK(DequeAllGameEvents(TRUE), "stock's queued events run");
					turnedToShoot = turnedToShoot || actor.animationActivity().turningToShoot();
					raisedTick();
				}
				raisedTrace("other-order", alternate);
				CHECK(orderedGrid == observedGrid && actor.position().gridNo() == observedGrid &&
					actor.position().worldX() == sightX && actor.position().worldY() == sightY,
					"the merc stays where it halted instead of walking the old route on");
				CHECK(scenario != 4 || actor.position().direction() == SOUTH, "the turn order is carried out");
				CHECK(scenario != 6 || (turnedToShoot && actor.position().direction() == SOUTH),
					"the merc turns to the enemy to shoot");
				CHECK(TacticalActorWorldPlacement::removeFromGrid(actor), "other-order fixture releases native world placement");
				continue;
			}
			if (!atOnce)
			{
			BeginSimulationCommandFrameBudget(++frame, 1);
			CHECK(TryDispatchSimulationCommandNow(SimulationCommand{StopMovementCommand{
				id, SimulationCommandSource::NetworkPeer, TacticalCommandAuthorityPolicy::DedicatedCoop}}).status == SimulationCommandDispatchStatus::Applied,
				"ordinary dedicated Stop command applies to an off-center sighting halt");
			CHECK(actor.position().gridNo() == observedGrid && actor.position().worldX() == sightX && actor.position().worldY() == sightY &&
				actor.pathing().finalDestinationGrid() == observedGrid && actor.pathing().pathIndex() == 0 && actor.pathing().pathSize() == 0 &&
				!actor.movement().delayed() && !actor.pendingAction().active() && !actor.animationIntent().hasPendingAnimation() &&
				actor.animationPlayback().state() == AIM_RIFLE_STAND && actor.actionPoints().current() == stoppedAP,
				"native Stop centers the current tile, cancels route and preserves rifle readiness without AP cost");
			raisedTrace("stop", alternate);
			}
			CHECK(dispatchTo(15455, WALKING).status == SimulationCommandDispatchStatus::Applied &&
				actor.animationPlayback().state() == WALKING_WEAPON_RDY && !actor.movement().outOfActionPoints() &&
				actor.pathing().pathSize() > 0 && actor.pathing().finalDestinationGrid() == 15455,
				"a new route resumes raised-rifle locomotion, after an explicit Stop or at once");
			raisedTrace("again", alternate);
			for (unsigned tick = 0; tick < 512; ++tick)
			{
				raisedTick();
				if (actor.animationPlayback().state() != WALKING_WEAPON_RDY || actor.movement().outOfActionPoints()) break;
			}
		}
		INT16 finishX = 0, finishY = 0;
		ConvertGridNoToCenterCellXY(15455, &finishX, &finishY);
		raisedTrace("finish", alternate);
		CHECK(actor.position().gridNo() == 15455 && actor.position().worldX() == finishX && actor.position().worldY() == finishY &&
			actor.pathing().finalDestinationGrid() == 15455 && actor.pathing().pathIndex() == 0 && actor.pathing().pathSize() == 0 &&
			actor.animationPlayback().state() == AIM_RIFLE_STAND && actor.actionPoints().current() == initialAP - 25,
			"both pathfinders complete a real five-tile raised route with exact native AP debit, including Stop recovery");
		CHECK(25 == raisedPreview.actionPointCost + 5 * APBPConstants[AP_MODIFIER_READY],
			"a raised walk debits stock's cursor price plus the raised-weapon modifier per tile, as in stock");
		CHECK(TacticalActorWorldPlacement::removeFromGrid(actor), "raised-rifle fixture releases native world placement");
	}
	// A merc who finished a crawl keeps the crawling pose, held by the same marker
	// (NO_STANDING_ANIM_ADJUSTMENT_IN_COMBAT). Stock turns a prone merc by getting
	// up first, but not out of a moving pose: they turned on the ground and the
	// shot, which waits for a weapon-ready pose, never came.
	for (bool shoots : {true, false})
	{
	INT16 proneCost = -1;
	for (UINT16 pose : {UINT16(PRONE), UINT16(CRAWLING)})
	{
		actor.animationCache().reset(); actor = stopped;
		actor.movement().clearDelay();
		actor.pathing().pathIndex() = actor.pathing().pathSize() = 0;
		actor.position().gridNo() = actor.pathing().destinationGrid() = actor.pathing().finalDestinationGrid() = 16255;
		INT16 crawlX = 0, crawlY = 0;
		ConvertGridNoToCenterCellXY(actor.position().gridNo(), &crawlX, &crawlY);
		actor.position().setWorldCoordinates(crawlX, crawlY);
		actor.pathing().destinationX() = crawlX; actor.pathing().destinationY() = crawlY;
		actor.renderBindings().faceIndex() = -1;
		actor.animationPlayback().state() = pose; actor.movement().mode() = CRAWLING;
		actor.movement().setOutOfActionPoints(pose == CRAWLING);
		CHECK(CreateItem(5, 100, &actor.inventory()[HANDPOS]), "the crawling merc carries a real native rifle");
		CHECK(TacticalActorRouteExecution::retainedLocomotionAtDestination(actor) == (pose == CRAWLING),
			"the crawl has ended in its moving pose");
		const INT16 beforeAP = actor.actionPoints().current();
		APBPConstants[AP_LOOK_PRONE] = 4;
		BeginSimulationCommandFrameBudget(++frame, 1);
		const auto ordered = shoots ? fireAtTarget()
			: TryDispatchSimulationCommandNow(SimulationCommand{SetFacingCommand{id, SOUTH,
				SimulationCommandSource::NetworkPeer, TacticalEventPolicy::LocalOnly, TacticalCommandAuthorityPolicy::DedicatedCoop}});
		CHECK(ordered.status == SimulationCommandDispatchStatus::Applied, "a merc at the end of a crawl takes a turn or fire order");
		bool rises = false;
		for (unsigned tick = 0; tick < 4; ++tick)
		{
			CHECK(DequeAllGameEvents(TRUE), "stock's queued events run");
			rises = rises || actor.animationActivity().turningFromProneMode() == TURNING_FROM_PRONE_ON;
			raisedTick();
		}
		CHECK(rises && (gAnimControl[actor.animationPlayback().state()].uiFlags & ANIM_MOVING) == 0,
			"the merc leaves the crawling pose and gets up to turn, as stock's prone merc does");
		const INT16 spent = static_cast<INT16>(beforeAP - actor.actionPoints().current());
		if (pose == PRONE) proneCost = spent;
		CHECK(spent == proneCost && spent >= APBPConstants[AP_LOOK_PRONE],
			"it costs what it costs a merc who simply lies there");
		CHECK(TacticalActorWorldPlacement::removeFromGrid(actor), "crawl fixture releases native world placement");
	}
	}
	// Someone who collapsed lies in a pose no weapon is raised from. Such a shot was
	// accepted and never came, and the battle waited for it for good. Stock's cursor
	// offers no action there, and a turn is refused too. The same goes for someone who
	// climbs or jumps, for a swimmer, and for a shot straight up at a roof.
	enum class Shooter { Lying, Collapsed, Climbing, Swimming, Below };
	for (const Shooter shooter : {Shooter::Lying, Shooter::Collapsed, Shooter::Climbing, Shooter::Swimming, Shooter::Below})
	{
		const bool collapsed = shooter == Shooter::Collapsed, canShoot = shooter == Shooter::Lying;
		const INT32 enemyGrid = enemy.position().gridNo();
		const auto ground = gpWorldLevelData[16255].ubTerrainID;
		actor.animationCache().reset(); actor = stopped;
		actor.movement().clearDelay();
		actor.pathing().pathIndex() = actor.pathing().pathSize() = 0;
		actor.position().gridNo() = actor.pathing().destinationGrid() = actor.pathing().finalDestinationGrid() = 16255;
		actor.renderBindings().faceIndex() = -1;
		actor.animationPlayback().state() = collapsed ? UINT16(STAND_FALLFORWARD_STOP) : UINT16(PRONE);
		if (collapsed) { actor.collapseState().collapse(); actor.vitals().breath() = 4; }
		if (shooter == Shooter::Climbing) actor.animationActivity().nonInterruptible() = TRUE;
		if (shooter == Shooter::Swimming) gpWorldLevelData[16255].ubTerrainID = DEEP_WATER;
		if (shooter == Shooter::Below) { enemy.position().gridNo() = 16255; enemy.position().level() = SECOND_LEVEL; }
		CHECK(CreateItem(5, 100, &actor.inventory()[HANDPOS]), "the fallen merc still holds a real native rifle");
		actor.attackSelection().hand() = HANDPOS;
		actor.inventory()[HANDPOS][0]->data.gun.ubGunShotsLeft = 30;
		actor.inventory()[HANDPOS][0]->data.gun.ubGunState |= GS_CARTRIDGE_IN_CHAMBER;
		actor.awareness().opponentKnowledge()[enemy.identity().id()] = SEEN_CURRENTLY;
		AimedFirearmAttackPreview shot;
		AuthoritativeFireAtTileCommand tile;
		CHECK(PreviewAimedFirearmAttack(id, enemyId, 0, shot) && shot.computed && shot.possible == canShoot,
			"a merc who cannot raise the weapon is offered no shot at an enemy; one who lies down is");
		// The price would tell how far away somebody is whom nobody sees any more.
		auto& seenBySide = gbPublicOpplist[OUR_TEAM][enemy.identity().id()];
		const auto seenBefore = seenBySide;
		seenBySide = actor.awareness().opponentKnowledge()[enemy.identity().id()] = HEARD_THIS_TURN;
		CHECK(PreviewAimedFirearmAttack(id, enemyId, 0, shot) && !shot.computed && shot.actionPointCost == 0,
			"nothing is said about an enemy the side has lost");
		seenBySide = SEEN_CURRENTLY;
		CHECK(PreviewAimedFirearmAttack(id, enemyId, 0, shot) && shot.computed, "one a comrade sees has a price");
		seenBySide = seenBefore;
		actor.awareness().opponentKnowledge()[enemy.identity().id()] = SEEN_CURRENTLY;
		enemy.position().gridNo() = enemyGrid; enemy.position().level() = FIRST_LEVEL;
		const bool canAct = canShoot || shooter == Shooter::Below;
		CHECK(PrepareAuthoritativeFireAtTileCommand(id, 16415, 0, 0, tile) == canAct, "nor at a tile");
		Item[5].usItemClass = IC_GRENADE; Item[5].ubCursor = TOSSCURS;
		gItemSettings.fShotsPer10TurnsModifierThrowGrenade = 1.0f;	// divides the cost of a throw
		CHECK(CreateItem(5, 100, &actor.inventory()[HANDPOS]), "the fallen merc holds something to throw");
		AuthoritativeThrowCommand toss;
		CHECK(PrepareAuthoritativeThrowCommand(id, 16415, 0, toss) == canAct, "nor a throw");
		gpWorldLevelData[16255].ubTerrainID = ground;
		Item[5].usItemClass = IC_GUN; Item[5].ubCursor = 0;
		actor.inventory()[HANDPOS].initialize();
		// Without the points to look the other way stock does not turn anyone either.
		for (const INT16 points : {INT16(0), INT16(60)})
		{
			if (!collapsed && !canShoot) break;
			actor.actionPoints().current() = points;
			const auto before = state();
			BeginSimulationCommandFrameBudget(++frame, 1);
			const auto turned = TryDispatchSimulationCommandNow(SimulationCommand{SetFacingCommand{id, SOUTH,
				SimulationCommandSource::NetworkPeer, TacticalEventPolicy::LocalOnly, TacticalCommandAuthorityPolicy::DedicatedCoop}});
			const bool turns = !collapsed && points != 0;
			CHECK((turned.status == SimulationCommandDispatchStatus::Applied) == turns && (turns || state() == before),
				"a merc who cannot get up, or cannot pay for it, is not turned");
		}
		CHECK(GetJa2PendingTacticalCombatActions() == 0, "no refused order leaves an attack pending");
		(void)TacticalActorWorldPlacement::removeFromGrid(actor);
	}
	// Stock fires a mortar only with a free tile in front of the merc, and looks at
	// that before it counts the points. The refusal says which of the two it was.
	{
		const INT32 stands = 16255, inFront = NewGridNo(stands, DirectionInc(NORTH));
		const INT32 target = NewGridNo(NewGridNo(inFront, DirectionInc(NORTH)), DirectionInc(NORTH));
		const UINT8 way = gubWorldMovementCosts[inFront][NORTH][0];
		const auto flags = Item[5].usItemFlag;
		actor.animationCache().reset(); actor = stopped;
		actor.movement().clearDelay();
		actor.pathing().pathIndex() = actor.pathing().pathSize() = 0;
		actor.position().gridNo() = actor.pathing().destinationGrid() = actor.pathing().finalDestinationGrid() = stands;
		actor.renderBindings().faceIndex() = -1;
		actor.attackSelection().hand() = HANDPOS;
		CHECK(CreateItem(5, 100, &actor.inventory()[HANDPOS]), "the merc holds something to fire in an arc");
		Item[5].usItemClass = IC_GRENADE; Item[5].ubCursor = TOSSCURS;
		CHECK(CreateItem(5, 100, &actor.inventory()[HANDPOS]), "and it is no gun");
		const INT16 points = actor.actionPoints().current();
		AuthoritativeThrowCommand shot;
		DedicatedCoopThrowRefusal why = DedicatedCoopThrowRefusal::NotNow;
		Item[5].usItemFlag |= ITEM_mortar;
		CHECK(PrepareAuthoritativeThrowCommand(id, target, 0, shot, &why), "a mortar with a free tile in front of it fires");
		actor.actionPoints().current() = 0;
		CHECK(!PrepareAuthoritativeThrowCommand(id, target, 0, shot, &why) && why == DedicatedCoopThrowRefusal::TooFewPoints,
			"without the points it does not, and the refusal says so");
		gubWorldMovementCosts[inFront][NORTH][0] = TRAVELCOST_BLOCKED;
		CHECK(!PrepareAuthoritativeThrowCommand(id, target, 0, shot, &why) && why == DedicatedCoopThrowRefusal::NoRoom,
			"a blocked tile in front is told before the points, as in stock");
		actor.actionPoints().current() = points;
		CHECK(!PrepareAuthoritativeThrowCommand(id, target, 0, shot, &why) && why == DedicatedCoopThrowRefusal::NoRoom,
			"and with points it is refused all the same");
		CHECK(!PrepareAuthoritativeThrowCommand(id, stands, 0, shot, &why) && why == DedicatedCoopThrowRefusal::NotNow,
			"every other refusal is the plain one");
		Item[5].usItemFlag = flags;
		CHECK(PrepareAuthoritativeThrowCommand(id, target, 0, shot, &why), "only a mortar needs the room");
		gubWorldMovementCosts[inFront][NORTH][0] = way;
		Item[5].usItemClass = IC_GUN; Item[5].ubCursor = 0;
		actor.inventory()[HANDPOS].initialize();
	}
	// A magazine put onto a gun in the merc's panel is stock's reload: for the points
	// it costs in a battle and for nothing outside one. What was left in the gun
	// stays in the pocket the full magazine came from.
	{
		// Stock tells the player who reloads, and its message list measures the line.
		auto* table = CreateEnglishTransTable();
		CHECK(table && InitializeFontManager(8, table), "a font for stock's messages");
		if (!table) return 1;
		std::vector<ETRLEObject> glyphs(table->usNumberOfSymbols);
		MemFree(table);
		for (auto& glyph : glyphs) { glyph.usWidth = 6; glyph.usHeight = 10; }
		SGPVObject font{};
		font.usNumberOfObjects = static_cast<UINT16>(glyphs.size());
		font.pETRLEObject = glyphs.data();
		const auto tinyFont = TINYFONT1;
		FontObjs[0] = &font; TINYFONT1 = 0;

		const auto rifle = Weapon[5];
		const auto magazine = Magazine[0];
		const auto reloadModifier = gItemSettings.fAPtoReloadModifierGun[GUN_RIFLE];
		Weapon[5].swapClips = 1; Weapon[5].APsToReload = 10;
		gItemSettings.fAPtoReloadModifierGun[GUN_RIFLE] = 1.0f;
		const auto carries = [&](INT16 points) {
			actor.animationCache().reset(); actor = stopped;
			actor.movement().clearDelay();
			actor.pathing().pathIndex() = actor.pathing().pathSize() = 0;
			actor.pathing().finalDestinationGrid() = origin;
			actor.renderBindings().faceIndex() = -1;
			actor.actionPoints().current() = points;
			CHECK(CreateItem(5, 100, &actor.inventory()[HANDPOS]) && CreateAmmo(6, &actor.inventory()[BIGPOCK1POS], 30),
				"the merc holds a rifle and has a full magazine in a pocket");
			actor.inventory()[HANDPOS][0]->data.gun.ubGunShotsLeft = 12;
		};
		const auto prepared = [&](AuthoritativeAttachItemCommand& order) {
			return PrepareAuthoritativeAttachItemCommand(id, BIGPOCK1POS, HANDPOS, order);
		};
		const auto reloaded = [&](INT16 cost, INT16 pointsLeft) {
			AuthoritativeAttachItemCommand order;
			if (!prepared(order) || order.expectedActionPointCost != cost) return false;
			BeginSimulationCommandFrameBudget(++frame, 1);
			if (TryDispatchSimulationCommandNow(SimulationCommand{order}).status != SimulationCommandDispatchStatus::Applied)
				return false;
			const OBJECTTYPE& gun = actor.inventory()[HANDPOS];
			const OBJECTTYPE& pocket = actor.inventory()[BIGPOCK1POS];
			return gun.usItem == 5 && gun[0]->data.gun.ubGunShotsLeft == 30 && gun[0]->data.gun.usGunAmmoItem == 6 &&
				pocket.usItem == 6 && pocket.ubNumberOfObjects == 1 && pocket[0]->data.ubShotsLeft == 12 &&
				actor.actionPoints().current() == pointsLeft;
		};
		AuthoritativeAttachItemCommand refused;
		carries(60);
		CHECK(reloaded(10, 50), "in a battle the reload takes stock's points and leaves the old rounds in the pocket");
		carries(9);
		CHECK(!prepared(refused), "without the points nothing is loaded");
		RestoreJa2TacticalTurnState(ACTIVE | TURNBASED, OUR_TEAM, 0);
		CHECK(reloaded(0, 9), "outside a battle it costs nothing");
		RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
		carries(60);
		Magazine[0].ubMagType = AMMO_BOX;
		CHECK(!prepared(refused), "a box of ammunition does not go into a gun");
		Magazine[0].ubMagType = AMMO_MAGAZINE; Magazine[0].ubCalibre = 2;
		CHECK(!prepared(refused), "nor does a magazine of another calibre");
		Magazine[0].ubCalibre = 1;
		CHECK(prepared(refused), "the same magazine fits again");
		CHECK(!PrepareAuthoritativeAttachItemCommand(id, HANDPOS, BIGPOCK1POS, refused), "a gun does not go onto a magazine");

		Weapon[5] = rifle; Magazine[0] = magazine;
		gItemSettings.fAPtoReloadModifierGun[GUN_RIFLE] = reloadModifier;
		actor.inventory()[HANDPOS].initialize(); actor.inventory()[BIGPOCK1POS].initialize();
		ClearTacticalMessageQueue();
		FreeGlobalMessageList();
		FontObjs[0] = nullptr; TINYFONT1 = tinyFont;
		ShutdownFontManager();
	}
	// Fire control as in single player: the rounds of full auto, the aimed body
	// part, a spread and the sight. The price the cursor shows is the price of the
	// order that is given for it, and the order puts what it names on the merc.
	{
		const auto weapon = Weapon[5];
		const auto classIndex = Item[5].ubClassIndex;
		const auto maximumPoints = gubMaxActionPoints[REGMALE];
		const auto rateOfFire = gItemSettings.fShotsPer4TurnsModifierGun[GUN_RIFLE];
		const auto autoRate = gItemSettings.fAFShotsPer5APModifierGun[GUN_RIFLE];
		const auto autoPoints = APBPConstants[AUTOFIRE_SHOTS_AP_VALUE];
		const auto firstCount = gGameExternalOptions.ubSetDefaultAutofireBulletsAR;
		const auto scopeModes = gGameExternalOptions.fScopeModes;
		const auto weaponHold = gGameExternalOptions.ubAllowAlternativeWeaponHolding;
		gubMaxActionPoints[REGMALE] = 100;
		gItemSettings.fShotsPer4TurnsModifierGun[GUN_RIFLE] = 1.0f;
		gItemSettings.fAFShotsPer5APModifierGun[GUN_RIFLE] = 1.0f;
		APBPConstants[AUTOFIRE_SHOTS_AP_VALUE] = 20;
		Weapon[5].ubShotsPer4Turns = 20; Weapon[5].bAutofireShotsPerFiveAP = 5; Weapon[5].ubShotsPerBurst = 3;
		auto armed = [&](INT8 mode, UINT16 pose) {
			(void)TacticalActorWorldPlacement::removeFromGrid(actor);
			actor.animationCache().reset(); actor = stopped;
			actor.movement().clearDelay();
			actor.pathing().pathIndex() = actor.pathing().pathSize() = 0;
			actor.position().gridNo() = actor.pathing().destinationGrid() = actor.pathing().finalDestinationGrid() = 16255;
			INT16 armedX = 0, armedY = 0;
			ConvertGridNoToCenterCellXY(actor.position().gridNo(), &armedX, &armedY);
			actor.position().setWorldCoordinates(armedX, armedY);
			actor.pathing().destinationX() = armedX; actor.pathing().destinationY() = armedY;
			actor.renderBindings().faceIndex() = -1;
			actor.animationPlayback().state() = pose;
			CHECK(CreateItem(5, 100, &actor.inventory()[HANDPOS]), "the merc holds a real native rifle");
			actor.attackSelection().hand() = HANDPOS;
			actor.inventory()[HANDPOS][0]->data.gun.ubGunShotsLeft = 30;
			actor.inventory()[HANDPOS][0]->data.gun.ubGunState |= GS_CARTRIDGE_IN_CHAMBER;
			actor.awareness().opponentKnowledge()[enemy.identity().id()] = SEEN_CURRENTLY;
			// As stock's fire-mode key leaves a merc who has not fired yet.
			actor.attackSelection().weaponMode() = mode;
			actor.fireControl().burstCounter() = mode == WM_NORMAL || mode == WM_ATTACHED_UB || mode == WM_ATTACHED_GL ? 0 : 1;
			actor.fireControl().autofireShots() = mode == WM_AUTOFIRE || mode == WM_ATTACHED_UB_AUTO ? 1 : 0;
			actor.actionPoints().current() = 100;
		};
		auto priced = [&](std::uint8_t rounds) {
			TacticalShotDetails details;
			details.rounds = rounds;
			AimedFirearmAttackPreview shot;
			CHECK(PreviewAimedFirearmAttack(id, enemyId, 0, shot, details) && shot.computed && shot.possible,
				"the shot is priced");
			return shot;
		};
		auto given = [&](const SimulationCommand& command) {
			BeginSimulationCommandFrameBudget(++frame, 1);
			return TryDispatchSimulationCommandNow(command).status == SimulationCommandDispatchStatus::Applied;
		};

		armed(WM_AUTOFIRE, PRONE);
		const auto before = state();
		const auto one = priced(1), six = priced(6), seven = priced(7);
		CHECK(one.rounds == 1 && six.rounds == 6 && seven.rounds == 7 && six.loadedRounds == 30 &&
			one.actionPointCost < six.actionPointCost && six.actionPointCost < seven.actionPointCost,
			"more rounds of full auto cost more");
		CHECK(six.moreRounds == 7 && !six.moreIsLast && six.fewerRounds == 5 && one.fewerRounds == 1,
			"a step of the cursor goes to the next count with another price");
		actor.actionPoints().current() = six.actionPointCost;
		const auto most = priced(30);
		CHECK(most.rounds == 6 && most.actionPointCost == six.actionPointCost && most.moreRounds == 6 && most.moreIsLast,
			"the cursor counts no more rounds than the merc can pay for");
		actor.actionPoints().current() = 100;
		CHECK(state() == before && actor.fireControl().autofireShots() == 1 && actor.fireControl().burstCounter() == 1 &&
			actor.fireControl().spreadIndex() == FALSE && actor.attackSelection().shotLocation() == AIM_SHOT_RANDOM,
			"a preview leaves nothing behind on the merc");
		// Stock's cursor starts at the highest aim the merc can pay (TOPTION_ALT_START_AIM).
		{
			const auto aimPoints = APBPConstants[AP_CLICK_AIM];
			APBPConstants[AP_CLICK_AIM] = 3;
			const auto at = [&](std::uint8_t aim) {
				AimedFirearmAttackPreview shot;
				CHECK(PreviewAimedFirearmAttack(id, enemyId, aim, shot) && shot.computed, "a shot at this aim is priced");
				return shot;
			};
			for (const INT8 mode : {WM_NORMAL, WM_BURST, WM_AUTOFIRE})
			{
				armed(mode, PRONE);
				const auto unaimed = at(0), once = at(1);
				const std::uint8_t top = unaimed.maximumAim;
				CHECK(unaimed.aim == 0 && once.aim == 1 && top >= 2 && once.actionPointCost > unaimed.actionPointCost,
					"aim costs points");
				const auto best = at(TacticalHighestPayableAim);
				CHECK(best.aim == top && best.rounds == unaimed.rounds && best.actionPointCost > once.actionPointCost,
					"with points enough it is the highest there is");
				actor.actionPoints().current() = best.actionPointCost - 1;
				CHECK(at(TacticalHighestPayableAim).aim == top - 1, "else the highest that can be paid");
				actor.actionPoints().current() = once.actionPointCost - 1;
				const auto poor = at(TacticalHighestPayableAim);
				CHECK(poor.aim == 0 && poor.rounds == unaimed.rounds && poor.actionPointCost == unaimed.actionPointCost,
					"or none, with the rounds and the price of a shot without aim");
			}
			APBPConstants[AP_CLICK_AIM] = aimPoints;
			armed(WM_AUTOFIRE, PRONE);
		}
		AimedFirearmAttackCommand order;
		actor.inventory()[HANDPOS][0]->data.gun.ubGunShotsLeft = 3;
		CHECK(!PrepareAimedFirearmAttackCommand(id, enemyId, 0, order, 4) &&
			PrepareAimedFirearmAttackCommand(id, enemyId, 0, order, 3) && order.rounds == 3,
			"an order names no more rounds than are loaded");
		actor.inventory()[HANDPOS][0]->data.gun.ubGunShotsLeft = 30;
		// Without a number stock's own first count for this class of gun.
		Item[5].ubClassIndex = 5;
		gGameExternalOptions.ubSetDefaultAutofireBulletsAR = 4;
		CHECK(priced(0).rounds == 4 && PrepareAimedFirearmAttackCommand(id, enemyId, 0, order) && order.rounds == 4,
			"the first count is the one stock's option sets");
		Item[5].ubClassIndex = classIndex;
		// The points for six rounds and no more: stock's extra rounds, for a merc who
		// holds the trigger too long, cannot be paid and do not blur the count.
		actor.actionPoints().current() = six.actionPointCost;
		CHECK(PrepareAimedFirearmAttackCommand(id, enemyId, 0, order, 6, AIM_SHOT_LEGS) && order.rounds == 6 &&
			order.bodyPart == AIM_SHOT_LEGS && given(SimulationCommand{order}),
			"six rounds at the legs are ordered at the price that was shown");
		CHECK(actor.fireControl().autofireShots() == 6 && actor.attackSelection().shotLocation() == AIM_SHOT_LEGS &&
			actor.fireControl().spreadIndex() == FALSE, "and are what the merc is about to fire");

		// A gun under the barrel fires its own rounds, though the rifle is empty.
		armed(WM_ATTACHED_UB_AUTO, PRONE);
		{
			OBJECTTYPE under;
			CHECK(CreateItem(5, 100, &under), "a gun goes under the barrel");
			under[0]->data.gun.ubGunShotsLeft = 2;
			under[0]->data.gun.ubGunState |= GS_CARTRIDGE_IN_CHAMBER;
			actor.inventory()[HANDPOS][0]->attachments.push_back(under);
			actor.inventory()[HANDPOS][0]->data.gun.ubGunShotsLeft = 0;
		}
		CHECK(priced(9).rounds == 2 && priced(9).loadedRounds == 2, "the cursor counts the rounds of the gun under the barrel");
		CHECK(!PrepareAimedFirearmAttackCommand(id, enemyId, 0, order, 3) &&
			PrepareAimedFirearmAttackCommand(id, enemyId, 0, order, 2), "and an order names no more than those");
		actor.attackSelection().weaponMode() = WM_AUTOFIRE;
		CHECK(!PrepareAimedFirearmAttackCommand(id, enemyId, 0, order, 1), "the rifle itself has none");

		// Stock's click fires what is under the barrel, not the rifle that holds it:
		// its price is taken, its bullets fly, its launch is written down.
		{
			const auto itemsRead = gMAXITEMS_READ;
			const auto launcherRate = gItemSettings.fShotsPer4TurnsModifierLauncher;
			const auto lowest = gGameExternalOptions.ubMinimumCTH, highest = gGameExternalOptions.ubMaximumCTH;
			gMAXITEMS_READ = 11; gItemSettings.fShotsPer4TurnsModifierLauncher = 1.0f;
			gGameExternalOptions.ubMinimumCTH = 1; gGameExternalOptions.ubMaximumCTH = 99;
			Item[8].usItemClass = IC_GUN; Item[8].uiIndex = 8; Weapon[8] = Weapon[5];
			Item[9].usItemClass = IC_LAUNCHER; Item[9].uiIndex = 9; Item[9].ubCursor = TRAJECTORYCURS;
			Item[9].usItemFlag |= ITEM_grenadelauncher;
			Weapon[9] = Weapon[5]; Weapon[9].usRange = 500;
			Item[10].usItemClass = IC_GRENADE; Item[10].uiIndex = 10;
			Launchable[0][0] = 10; Launchable[0][1] = 9;
			auto carrying = [&](INT8 mode, std::initializer_list<UINT16> parts) {
				armed(mode, PRONE);
				actor.inventory()[HANDPOS][0]->data.gun.ubGunShotsLeft = 0;
				for (const UINT16 part : parts)
				{
					OBJECTTYPE attached;
					CHECK(CreateItem(part, 100, &attached), "a part goes on the rifle");
					actor.inventory()[HANDPOS][0]->attachments.push_back(attached);
				}
			};
			carrying(WM_ATTACHED_UB, {8});
			CHECK(PrepareAimedFirearmAttackCommand(id, enemyId, 0, order) && order.expectedHandItem == 5 &&
				given(SimulationCommand{order}) && actor.attackSelection().weapon() == 8,
				"a shot from the gun under the barrel is that gun's");
			carrying(WM_ATTACHED_UB, {8});
			AuthoritativeFireAtTileCommand ground;
			CHECK(PrepareAuthoritativeFireAtTileCommand(id, 16416, 0, 0, ground) && given(SimulationCommand{ground}) &&
				actor.attackSelection().weapon() == 8, "also at a tile");

			carrying(WM_ATTACHED_GL, {9, 10});
			actor.statistics().wisdom() = 10;
			const auto dull = priced(0);
			actor.statistics().wisdom() = 90;
			const auto bright = priced(0);
			CHECK(bright.chanceToHit == CalcThrownChanceToHit(&actor, 16415, 0, AIM_SHOT_TORSO) &&
				bright.chanceToHit > dull.chanceToHit, "the chance of a grenade is that of a launch, which takes wits");
			// In real time nobody aims: stock gives such a shot all the aim there is.
			RestoreJa2TacticalTurnState(ACTIVE | TURNBASED, OUR_TEAM, 0);
			const UINT8 most = AllowedAimingLevels(&actor, 16415);
			CHECK(most != 0 && priced(0).chanceToHit > bright.chanceToHit &&
				PrepareAimedFirearmAttackCommand(id, enemyId, 0, order) && given(SimulationCommand{order}) &&
				actor.aiPlanning().aimTime() == most, "a shot in real time is an aimed one, and its chance says so");
			carrying(WM_ATTACHED_GL, {9, 10});
			CHECK(PrepareAuthoritativeFireAtTileCommand(id, 16416, 0, 0, ground) && given(SimulationCommand{ground}) &&
				actor.aiPlanning().aimTime() == AllowedAimingLevels(&actor, 16416), "also at a tile");
			RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
			carrying(WM_ATTACHED_GL, {9, 10});
			CHECK(PrepareAimedFirearmAttackCommand(id, enemyId, 0, order) && order.expectedHandItem == 5 &&
				given(SimulationCommand{order}) && actor.attackSelection().weapon() == 9 && actor.aiPlanning().aimTime() == 0,
				"a grenade is the launcher's, so that its launch costs what was shown");

			// A rifle grenade is driven by a round in the rifle.
			Item[9].attachmentclass |= AC_RIFLEGRENADE;
			carrying(WM_ATTACHED_GL, {9, 10});
			CHECK(!PrepareAimedFirearmAttackCommand(id, enemyId, 0, order) &&
				!PrepareAuthoritativeFireAtTileCommand(id, 16415, 0, 0, ground), "with an empty rifle a rifle grenade stays on it");
			actor.inventory()[HANDPOS][0]->data.gun.ubGunShotsLeft = 1;
			CHECK(PrepareAimedFirearmAttackCommand(id, enemyId, 0, order) &&
				PrepareAuthoritativeFireAtTileCommand(id, 16415, 0, 0, ground), "with one round in it, it goes");
			Item[9].attachmentclass &= ~static_cast<UINT32>(AC_RIFLEGRENADE);
			actor.inventory()[HANDPOS].initialize();
			Launchable[0][0] = Launchable[0][1] = 0;
			gMAXITEMS_READ = itemsRead; gItemSettings.fShotsPer4TurnsModifierLauncher = launcherRate;
			gGameExternalOptions.ubMinimumCTH = lowest; gGameExternalOptions.ubMaximumCTH = highest;
		}

		// A burst drawn over three tiles.
		const std::array<std::int32_t, TacticalMaximumSpreadTiles> line{{16415, 16416, 16417}};
		AuthoritativeFireAtTileCommand sweep;
		armed(WM_NORMAL, PRONE);
		CHECK(!PrepareAuthoritativeFireAtTileCommand(id, 16415, 0, 0, sweep, 0, line, 3),
			"a single shot is not spread over tiles");
		CHECK(!PrepareAimedFirearmAttackCommand(id, enemyId, 0, order, 2), "nor has it rounds to name");
		armed(WM_BURST, PRONE);
		CHECK(PrepareAuthoritativeFireAtTileCommand(id, 16415, 0, 0, sweep, 0, line, 3) && given(SimulationCommand{sweep}),
			"a burst is spread over the tiles of the drag");
		const auto& tiles = actor.fireControl().spreadLocations();
		CHECK(actor.fireControl().spreadIndex() != FALSE && tiles[0] == 16415 && tiles[1] == 16416 && tiles[2] == 16417 &&
			tiles[3] == 0, "one tile for each round, as stock picks them");
		// A drag that was let go before it had a price names no rounds: every tile gets one.
		{
			const std::array<std::int32_t, TacticalMaximumSpreadTiles> wide{{16415, 16416, 16417, 16418, 16419, 16420}};
			armed(WM_AUTOFIRE, PRONE);
			Item[5].ubClassIndex = 5;
			CHECK(PrepareAuthoritativeFireAtTileCommand(id, 16415, 0, 0, sweep) && sweep.rounds == 4 &&
				PrepareAuthoritativeFireAtTileCommand(id, 16415, 0, 0, sweep, 0, wide, 6) && sweep.rounds == 6 &&
				sweep.spreadCount == 6, "the first count is raised to the tiles of the drag");
			Item[5].ubClassIndex = classIndex;
		}

		// Stock's key for the sights: a rifle with none but its own is fired from the hip next.
		gGameExternalOptions.fScopeModes = TRUE;
		gGameExternalOptions.ubAllowAlternativeWeaponHolding = 3;
		armed(WM_NORMAL, STANDING);
		AuthoritativeScopeModeCommand sight;
		CHECK(!PrepareAuthoritativeScopeModeCommand(id, 5, 1, sight), "another sight than the player saw is not left");
		CHECK(PrepareAuthoritativeScopeModeCommand(id, 5, 0, sight) && given(SimulationCommand{sight}) &&
			actor.attackSelection().scopeMode() == USE_ALT_WEAPON_HOLD && TacticalActorWeaponHandling::gunSight(actor) == 1,
			"the key goes from the iron sights to the hip");
		CHECK(!given(SimulationCommand{sight}) && actor.attackSelection().scopeMode() == USE_ALT_WEAPON_HOLD,
			"the same order does not step twice");
		CHECK(GetJa2PendingTacticalCombatActions() == 0, "no attack of these is under way yet");

		(void)TacticalActorWorldPlacement::removeFromGrid(actor);
		actor.inventory()[HANDPOS].initialize();
		Weapon[5] = weapon; gubMaxActionPoints[REGMALE] = maximumPoints;
		gItemSettings.fShotsPer4TurnsModifierGun[GUN_RIFLE] = rateOfFire;
		gItemSettings.fAFShotsPer5APModifierGun[GUN_RIFLE] = autoRate;
		APBPConstants[AUTOFIRE_SHOTS_AP_VALUE] = autoPoints;
		gGameExternalOptions.ubSetDefaultAutofireBulletsAR = firstCount;
		gGameExternalOptions.fScopeModes = scopeModes;
		gGameExternalOptions.ubAllowAlternativeWeaponHolding = weaponHold;
	}
	// 10.10: a plain walk debits exactly what stock's move cursor, and so the
	// co-op preview, priced for it.
	for (bool alternate : {false, true})
	{
		gGameSettings.fOptions[TOPTION_ALT_PATHFINDING] = alternate;
		actor.animationCache().reset(); actor = stopped;
		actor.movement().clearDelay();
		actor.pathing().pathIndex() = actor.pathing().pathSize() = 0;
		actor.position().gridNo() = actor.pathing().destinationGrid() = actor.pathing().finalDestinationGrid() = 16255;
		INT16 startX = 0, startY = 0;
		ConvertGridNoToCenterCellXY(actor.position().gridNo(), &startX, &startY);
		actor.position().setWorldCoordinates(startX, startY);
		actor.pathing().destinationX() = startX; actor.pathing().destinationY() = startY;
		actor.renderBindings().faceIndex() = -1;
		actor.animationPlayback().state() = STANDING;
		const INT16 initialAP = actor.actionPoints().current();
		TacticalMovePreview plain;
		CHECK(PreviewTacticalMove(id, 15455, WALKING, plain) && plain.computed && plain.possible &&
			plain.actionPointCost == 20 && plain.actionPointsAvailable == initialAP,
			"the move preview prices a plain five-tile walk");
		CHECK(dispatchTo(15455, WALKING).status == SimulationCommandDispatchStatus::Applied &&
			actor.animationPlayback().state() == WALKING, "the plain walk starts");
		for (unsigned tick = 0; tick < 512; ++tick)
		{
			raisedTick();
			if (actor.animationPlayback().state() != WALKING || actor.movement().outOfActionPoints()) break;
		}
		CHECK(actor.position().gridNo() == 15455 && actor.actionPoints().current() == initialAP - plain.actionPointCost,
			"both pathfinders debit a plain walk exactly the previewed points");
		CHECK(TacticalActorWorldPlacement::removeFromGrid(actor), "plain-walk fixture releases native world placement");
	}
	// The order to walk ends the cowering itself (stock's StopCowering) and the
	// route is on its way.
	for (UINT16 animation : {UINT16(COWERING), UINT16(COWERING_PRONE)})
	{
		actor.animationCache().reset(); actor = stopped;
		actor.movement().clearDelay();
		actor.pathing().pathIndex() = actor.pathing().pathSize() = 0;
		actor.position().gridNo() = actor.pathing().destinationGrid() = actor.pathing().finalDestinationGrid() = 16255;
		INT16 cowerX = 0, cowerY = 0;
		ConvertGridNoToCenterCellXY(actor.position().gridNo(), &cowerX, &cowerY);
		actor.position().setWorldCoordinates(cowerX, cowerY);
		actor.pathing().destinationX() = cowerX; actor.pathing().destinationY() = cowerY;
		actor.renderBindings().faceIndex() = -1;
		actor.animationPlayback().state() = animation;
		const UINT16 mode = animation == COWERING_PRONE ? UINT16(CRAWLING) : UINT16(WALKING);
		CHECK(dispatchTo(15455, mode).status == SimulationCommandDispatchStatus::Applied &&
			!TacticalActorConditions::isCowering(actor) && actor.pathing().pathSize() > 0 &&
			actor.pathing().finalDestinationGrid() == 15455,
			"a walk order ends the cowering and starts the route");
		CHECK(TacticalActorWorldPlacement::removeFromGrid(actor), "cowering fixture releases native world placement");
	}
	// So does somebody the squad escorts, who walks upright from there on.
	{
		constexpr UINT8 villager = 60;
		const auto savedVillager = gMercProfiles[villager].ubMiscFlags;
		gMercProfiles[villager].ubMiscFlags |= PROFILE_MISC_FLAG_EPCACTIVE;
		actor.animationCache().reset(); actor = stopped;
		actor.movement().clearDelay();
		actor.pathing().pathIndex() = actor.pathing().pathSize() = 0;
		actor.position().gridNo() = actor.pathing().destinationGrid() = actor.pathing().finalDestinationGrid() = 16255;
		INT16 cowerX = 0, cowerY = 0;
		ConvertGridNoToCenterCellXY(actor.position().gridNo(), &cowerX, &cowerY);
		actor.position().setWorldCoordinates(cowerX, cowerY);
		actor.pathing().destinationX() = cowerX; actor.pathing().destinationY() = cowerY;
		actor.renderBindings().faceIndex() = -1;
		actor.identity().profile() = villager;
		actor.animationPlayback().state() = COWERING; actor.status().flags() |= SOLDIER_COWERING;
		CHECK(dispatchTo(15455, SWATTING).status == SimulationCommandDispatchStatus::Applied &&
			(actor.status().flags() & SOLDIER_COWERING) == 0 && actor.pathing().finalDestinationGrid() == 15455 &&
			actor.movement().mode() == WALKING, "an escorted person gets up and walks all the way");
		CHECK(TacticalActorWorldPlacement::removeFromGrid(actor), "the escorted person releases native world placement");
		gMercProfiles[villager].ubMiscFlags = savedVillager;
	}
	gGameSettings.fOptions[TOPTION_ALT_PATHFINDING] = FALSE;

	// The item in hand (UseHandItem): stock's answer to it, the walk there, and
	// the box stock would open, all without a change or a roll of the dice.
	{
		using Answer = DedicatedCoopHandItemAnswer;
		actor.animationCache().reset(); actor = stopped;
		actor.movement().clearDelay();
		actor.pathing().pathIndex() = actor.pathing().pathSize() = 0;
		actor.position().gridNo() = actor.pathing().destinationGrid() = actor.pathing().finalDestinationGrid() = 16255;
		INT16 handX = 0, handY = 0;
		ConvertGridNoToCenterCellXY(actor.position().gridNo(), &handX, &handY);
		actor.position().setWorldCoordinates(handX, handY);
		actor.pathing().destinationX() = handX; actor.pathing().destinationY() = handY;
		actor.renderBindings().faceIndex() = -1;
		actor.animationPlayback().state() = STANDING;
		constexpr UINT16 thing = 6;
		const INVTYPE savedThing = Item[thing];
		const INT16 savedBury = APBPConstants[AP_BURY_MINE], savedRemote = APBPConstants[AP_USE_REMOTE],
			savedPutDown = APBPConstants[AP_DROP_BOMB];
		APBPConstants[AP_BURY_MINE] = 10; APBPConstants[AP_USE_REMOTE] = 6; APBPConstants[AP_DROP_BOMB] = 4;
		const auto hold = [&](UINT32 itemClass, UINT8 cursor, UINT64 flags) {
			Item[thing] = INVTYPE{};
			Item[thing].usItemClass = itemClass; Item[thing].ubCursor = cursor; Item[thing].usItemFlag2 = flags;
			CHECK(CreateItem(thing, 100, &actor.inventory()[HANDPOS]), "the merc holds the item");
		};
		AuthoritativeUseHandItemCommand use; MoveToGridCommand walk{}; HandItemQuestion asked = HandItemQuestion::None;
		const auto ask = [&](INT32 grid, INT8 level, HandItemQuestion question = HandItemQuestion::None, UINT8 answer = 0,
			UINT16 item = thing) {
			use = {}; walk = {}; asked = HandItemQuestion::None;
			const auto before = state();
			const Answer result = PrepareDedicatedCoopUseHandItem(id, grid, level, item, question, answer, use, walk, asked);
			CHECK(state() == before, "looking at the use changes nothing and rolls no dice");
			return result;
		};
		hold(IC_BOMB, BOMBCURS, 0);
		CHECK(ask(15455, 0) == Answer::NoDetonator, "a bomb without a detonator is not planted, and stock says so");
		actor.inventory()[HANDPOS].fFlags |= OBJECT_ARMED_BOMB;
		CHECK(ask(15455, 0) == Answer::AlreadyArmed, "nor one that is armed already");
		hold(IC_BOMB, BOMBCURS, ITEM_mine);
		CHECK(ask(15455, 0) == Answer::Walk && walk.soldier == id && walk.destinationGrid == 15455 &&
			walk.source == SimulationCommandSource::NetworkPeer, "a mine is laid where the player clicked: the walk there first");
		CHECK(ask(16255, 0) == Answer::Use && use.soldier == id && use.targetGrid == 16255 &&
			use.expectedActorGrid == 16255 && use.expectedHandItem == thing && use.question == HandItemQuestion::None,
			"and underfoot once the merc is there");
		CHECK(ask(16255, 0, HandItemQuestion::None, 0, thing + 1) == Answer::NotNow, "only with the item the player saw");
		CHECK(ask(15455, 1) == Answer::NothingThere, "nobody lays a mine on another level");
		CHECK(ask(-1, 0) == Answer::NotNow && ask(WORLD_MAX, 0) == Answer::NotNow, "nor outside the map");
		TacticalHandItemPreview price;
		{
			const auto before = state();
			CHECK(PreviewTacticalHandItem(id, 15455, 0, price) && price.computed && price.useful &&
				price.actionPointCost == 30 && price.actionPointsAvailable == actor.actionPoints().current() &&
				PreviewTacticalHandItem(id, 15455, 1, price) && price.computed && !price.useful && price.actionPointCost == 0 &&
				!PreviewTacticalHandItem(TacticalEntityId{}, 15455, 0, price) && state() == before,
				"stock's cursor adds the walk and the use, and shows no number over nothing");
		}
		const INT16 points = actor.actionPoints().current();
		actor.actionPoints().current() = 29;
		CHECK(ask(15455, 0) == Answer::TooFewPoints && PreviewTacticalHandItem(id, 15455, 0, price) && price.useful &&
			price.actionPointCost == 30, "stock wants the points for both before the first step");
		actor.actionPoints().current() = points;
		{
			// A charge with a timer is put down, not buried: stock's smaller number.
			constexpr UINT16 fuse = 4;
			const INVTYPE savedFuse = Item[fuse];
			Item[fuse].attachmentclass = AC_DETONATOR;
			hold(IC_BOMB, INVALIDCURS, 0);
			OBJECTTYPE timer;
			timer.usItem = fuse; timer.ubNumberOfObjects = 1;
			actor.inventory()[HANDPOS][0]->attachments.push_back(timer);
			CHECK(ask(15455, 0) == Answer::Asks && asked == HandItemQuestion::Timer &&
				PreviewTacticalHandItem(id, 15455, 0, price) && price.useful && price.actionPointCost == 24,
				"a charge costs less than a mine, as stock's cursor says");
			actor.actionPoints().current() = 24;
			CHECK(ask(15455, 0, HandItemQuestion::Timer, 2) == Answer::Walk && walk.destinationGrid == 15455,
				"and those points are enough to go and put it down");
			actor.actionPoints().current() = points;
			Item[fuse] = savedFuse;
		}
		{
			// From the next tile (sandbags), never from behind a wall: stock's own
			// search may end on the tile itself, and then the nearest side counts.
			const INT32 pile = 16255 - 3 * WORLD_COLS, nearSide = pile + WORLD_COLS;
			UINT8 facing = 0; INT32 usedTile = NOWHERE; INT16 walkCost = 0;
			const auto spot = [&] {
				return FindHandItemActionGrid(actor, pile, HandItemReach::Beside, nullptr, facing, usedTile, walkCost);
			};
			CHECK(spot() == nearSide, "the near side of a bare tile");
			const UINT8 back = gubWorldMovementCosts[nearSide][SOUTH][0], forth = gubWorldMovementCosts[pile][NORTH][0];
			gubWorldMovementCosts[nearSide][SOUTH][0] = gubWorldMovementCosts[pile][NORTH][0] = TRAVELCOST_WALL;
			const INT32 around = spot();
			CHECK(!TileIsOutOfBounds(around) && around != nearSide && around != pile, "a wall in between sends the merc round it");
			gubWorldMovementCosts[nearSide][SOUTH][0] = back; gubWorldMovementCosts[pile][NORTH][0] = forth;
		}
		hold(IC_MISC, WIRECUTCURS, ITEM_wirecutters);
		CHECK(ask(15455, 0) == Answer::NothingThere && PreviewTacticalHandItem(id, 15455, 0, price) && !price.useful,
			"cutters need a fence");
		{
			// A wire of ours under a fence: the cutters see to it first, after stock's
			// yes and for stock's price of a disarm; without it they cut the fence.
			const INT32 fenceGrid = NewGridNo(16255, DirectionInc(NORTH));
			STRUCTURE fence{}; fence.usStructureID = 7; fence.fFlags = STRUCTURE_WIREFENCE; fence.ubWallOrientation = INSIDE_TOP_RIGHT;
			auto& tile = GetMapElement(fenceGrid);
			STRUCTURE* const headBefore = tile.pStructureHead; STRUCTURE* const tailBefore = tile.pStructureTail;
			tile.pStructureHead = tile.pStructureTail = &fence;
			const INT16 savedCut = APBPConstants[AP_USEWIRECUTTERS], savedDisarm = APBPConstants[AP_DISARM_MINE],
				savedBreath = APBPConstants[BP_DISARM_MINE];
			APBPConstants[AP_USEWIRECUTTERS] = 5; APBPConstants[AP_DISARM_MINE] = 9; APBPConstants[BP_DISARM_MINE] = 0;
			constexpr UINT16 wire = 4;
			const INVTYPE savedWire = Item[wire];
			Item[wire] = INVTYPE{};
			Item[wire].usItemClass = IC_BOMB; Item[wire].usItemFlag2 = ITEM_mine | ITEM_tripwire;
			const auto itemsBefore = gWorldItems;
			WORLDBOMB* const bombsBefore = gWorldBombs; const UINT32 bombCount = guiNumWorldBombs;
			gWorldItems.clear(); gWorldItems.resize(1);
			gWorldItems[0].fExists = TRUE; gWorldItems[0].sGridNo = fenceGrid;
			CHECK(CreateItem(wire, 100, &gWorldItems[0].object), "a wire lies under the fence");
			WORLDBOMB laid{}; laid.fExists = TRUE;
			gWorldBombs = &laid; guiNumWorldBombs = 1;
			TacticalHandItemPreview cut;
			CHECK(ask(fenceGrid, 0) == Answer::Use && use.question == HandItemQuestion::None,
				"a wire nobody knows of does not stop the cutters, nor give itself away");
			gWorldItems[0].object[0]->data.ubWireNetworkFlag |= TRIPWIRE_NETWORK_OWNER_PLAYER;
			CHECK(ask(fenceGrid, 0) == Answer::Asks && asked == HandItemQuestion::DisarmTripwire &&
				PreviewTacticalHandItem(id, fenceGrid, 0, cut) && cut.useful && cut.actionPointCost == 9,
				"a known one asks first, and costs what a disarm costs");
			CHECK(ask(fenceGrid, 0, HandItemQuestion::DisarmTripwire, 1) == Answer::Use && use.answer == 1 &&
				use.question == HandItemQuestion::DisarmTripwire, "and the yes is enough");
			gfExplosionQueueActive = TRUE;
			CHECK(ask(fenceGrid, 0) == Answer::Refused, "nobody touches one that was set off");
			gfExplosionQueueActive = FALSE;
			gWorldBombs = bombsBefore; guiNumWorldBombs = bombCount; gWorldItems = itemsBefore;
			CHECK(ask(fenceGrid, 0, HandItemQuestion::DisarmTripwire, 1) == Answer::NothingThere,
				"a yes to a wire that is gone does not cut the fence");
			Item[wire] = savedWire;
			APBPConstants[AP_USEWIRECUTTERS] = savedCut; APBPConstants[AP_DISARM_MINE] = savedDisarm;
			APBPConstants[BP_DISARM_MINE] = savedBreath;
			tile.pStructureHead = headBefore; tile.pStructureTail = tailBefore;
		}
		hold(IC_KIT, REPAIRCURS, ITEM_toolkit);
		CHECK(ask(15455, 0) == Answer::NothingThere, "a tool kit something to mend");
		actor.inventory()[HANDPOS][0]->data.objectStatus = USABLE - 1;
		Item[thing].usItemFlag |= ITEM_damageable;
		CHECK(ask(15455, 0) == Answer::Broken, "and one that is worn out does nothing");
		hold(IC_MISC, REMOTECURS, ITEM_remotetrigger);
		CHECK(ask(16255, 0) == Answer::Asks && asked == HandItemQuestion::TriggerFrequency &&
			ask(16255, 0, HandItemQuestion::Timer, 1) == Answer::Asks, "a detonator asks for its frequency first");
		CHECK(ask(16255, 0, HandItemQuestion::TriggerFrequency, 9) == Answer::Refused, "one it has");
		CHECK(ask(15455, 0, HandItemQuestion::TriggerFrequency, 5) == Answer::Use &&
			use.question == HandItemQuestion::TriggerFrequency && use.answer == 5, "and then works from where the merc stands");
		actor.inventory()[HANDPOS].initialize();
		CHECK(ask(16255, 0) == Answer::NotNow, "an empty hand uses nothing");

		// A body beside the merc and a knife: stock's four choices, before the cut.
		const INT32 bodyGrid = NewGridNo(16255, DirectionInc(NORTH));
		DB_STRUCTURE lying{}; DB_STRUCTURE_REF lyingRef{}; DB_STRUCTURE_TILE lyingTile{};
		DB_STRUCTURE_TILE* lyingTiles[] = {&lyingTile}; LEVELNODE lyingNode{}; ANITILE lyingAnimation{};
		lying.ubHitPoints = 100; lying.ubNumberOfTiles = 1; lying.fFlags = STRUCTURE_CORPSE;
		lyingRef.pDBStructure = &lying; lyingRef.ppTile = lyingTiles;
		lyingNode.pAniTile = &lyingAnimation;
		lyingAnimation.uiUserData = static_cast<UINT32>(gRottingCorpse.size());
		auto body = std::make_unique<ROTTING_CORPSE>();
		body->def.ubType = SMERC_FWD; body->def.sGridNo = bodyGrid; body->def.bVisible = 1; body->fActivated = TRUE;
		gRottingCorpse.push_back(*body);
		GetMapElement(bodyGrid).pStructHead = &lyingNode;
		CHECK(AddStructureToWorld(bodyGrid, 0, &lyingRef, &lyingNode) && lyingNode.pStructureData &&
			GetCorpseAtGridNo(bodyGrid, 0) == &gRottingCorpse.back(), "a native body lies beside the merc");
		hold(IC_BLADE, KNIFECURS, 0);
		CHECK(ask(bodyGrid, 0) == Answer::Asks && asked == HandItemQuestion::CorpseUse, "stock asks what to do with a body");
		CHECK(ask(bodyGrid, 0, HandItemQuestion::CorpseUse, 1) == Answer::Use && use.answer == 1 && use.targetGrid == bodyGrid,
			"the head is taken from where the merc stands");
		CHECK(ask(bodyGrid, 0, HandItemQuestion::CorpseUse, 2) == Answer::Refused, "nobody guts a person");
		gRottingCorpse.back().def.usFlags |= ROTTING_CORPSE_HEAD_TAKEN;
		CHECK(ask(bodyGrid, 0, HandItemQuestion::CorpseUse, 1) == Answer::Refused, "nor takes the same head twice");
		gRottingCorpse.back().def.bVisible = -1;
		CHECK(ask(bodyGrid, 0) == Answer::NothingThere, "a body the team never saw is not there");
		CHECK(DeleteStructureFromWorld(lyingNode.pStructureData), "the body is taken away");
		GetMapElement(bodyGrid).pStructHead = nullptr;
		gRottingCorpse.pop_back();

		// A vehicle beside the merc and a fuel can: the animation that pours looks
		// for the vehicle on the pending action's tile (Soldier Ani.cpp).
		{
			auto& car = *repository.resolve(5);
			const auto savedCar = std::make_unique<TacticalActor>(car);
			const INT32 carGrid = NewGridNo(16255, DirectionInc(EAST));
			car.identity().id() = SoldierID{5};
			car.roster().active() = car.roster().inSector() = TRUE; car.roster().team() = OUR_TEAM;
			car.status().flags() = SOLDIER_VEHICLE; car.vitals().health() = 80;
			car.position().gridNo() = carGrid; car.position().level() = FIRST_LEVEL;
			STRUCTURE carBody{}; carBody.usStructureID = 5; carBody.fFlags = STRUCTURE_PERSON;
			GetMapElement(carGrid).pStructureHead = GetMapElement(carGrid).pStructureTail = &carBody;
			for (const UINT16 animation : {UINT16(REFUEL_VEHICLE), UINT16(KNEEL_DOWN)})
			{ gubAnimSurfaceIndex[REGMALE][animation] = 0; gubAnimSurfaceItemSubIndex[REGMALE][animation] = INVALID_ANIMATION; gusAnimInst[animation][0] = 1; }
			hold(IC_MISC, REFUELCURS, ITEM_gascan);
			CHECK(ask(carGrid, 0) == Answer::Use && use.targetGrid == carGrid, "a vehicle is refuelled from the next tile");
			const HandItemUsePlan fuel = PlanHandItemUse(actor, carGrid, 0);
			actor.pendingAction().secondaryData() = 1;
			CHECK(fuel.kind == HandItemUseKind::Refuel && BeginHandItemUse(actor, fuel, 0) &&
				actor.pendingAction().secondaryData() == carGrid, "and the fuel goes into that vehicle");
			GetMapElement(carGrid).pStructureHead = GetMapElement(carGrid).pStructureTail = nullptr;
			(void)TacticalActorWorldPlacement::removeFromGrid(actor);
			actor.animationCache().reset(); actor = stopped;
			car = *savedCar;
		}
		actor.inventory()[HANDPOS].initialize();
		Item[thing] = savedThing;
		APBPConstants[AP_BURY_MINE] = savedBury; APBPConstants[AP_USE_REMOTE] = savedRemote;
		APBPConstants[AP_DROP_BOMB] = savedPutDown;
	}

	// A merc who walked up to a door or a fence in combat still holds the last
	// stride. Stock opens, kicks and jumps from there; so does the co-op order.
	// A sneaking merc may use a door too. Stock rolls for a quiet one: this merc's
	// skill always passes, so the enemy who hears the plain door hears nothing.
	enum class AtWalksEnd { OpenDoor, KickDoor, JumpFence };
	for (const bool sneaks : {false, true})
	for (const AtWalksEnd order : {AtWalksEnd::OpenDoor, AtWalksEnd::KickDoor, AtWalksEnd::JumpFence})
	{
		const INT32 walkEnd = 15455, object = NewGridNo(walkEnd, DirectionInc(NORTH));
		const bool isDoor = order != AtWalksEnd::JumpFence;
		DB_STRUCTURE definitions[2]{}; DB_STRUCTURE_REF references[2]{}; DB_STRUCTURE_TILE tile{};
		DB_STRUCTURE_TILE* tiles[] = {&tile}; LEVELNODE node{};
		for (int open = 0; open < 2; ++open)
		{
			definitions[open].ubHitPoints = 100; definitions[open].ubNumberOfTiles = 1;
			definitions[open].fFlags = isDoor ? STRUCTURE_OPENABLE | STRUCTURE_DOOR : STRUCTURE_FENCE;
			definitions[open].bPartnerDelta = open ? -1 : 1;
			references[open].pDBStructure = &definitions[open]; references[open].ppTile = tiles;
		}
		definitions[1].fFlags |= STRUCTURE_OPEN;
		node.usIndex = static_cast<UINT16>(gOpenDoorList[0]);
		GetMapElement(object).pStructHead = &node;
		CHECK(AddStructureToWorld(object, 0, &references[0], &node) && node.pStructureData,
			"a native door or fence stands at the end of the walk");
		const TacticalWorldObjectId door{object, node.pStructureData->usStructureID};
		if (order == AtWalksEnd::KickDoor)
		{
			DOOR lock{}; lock.sGridNo = object; lock.fLocked = TRUE;
			AddDoorInfoToTable(&lock);
		}
		else if (order == AtWalksEnd::OpenDoor)
		{
			DOOR lock{}; lock.sGridNo = object; lock.fLocked = TRUE; lock.ubTrapID = EXPLOSION; lock.ubTrapLevel = 3;
			AddDoorInfoToTable(&lock);
		}
		APBPConstants[AP_OPEN_DOOR] = 3; APBPConstants[AP_BOOT_DOOR] = 8; APBPConstants[AP_JUMPFENCE] = 6;
		gGameExternalOptions.ubStraightSightRange = 13;
		std::fill(std::begin(gGameExternalOptions.ubBrightnessVisionMod), std::end(gGameExternalOptions.ubBrightnessVisionMod), 100);
		TacticalActorVisibility::initializeRanges();
		for (const UINT16 animation : {UINT16(STANDING), UINT16(KICK_DOOR), UINT16(HOPFENCE)})
		{ gubAnimSurfaceIndex[REGMALE][animation] = 0; gubAnimSurfaceItemSubIndex[REGMALE][animation] = INVALID_ANIMATION; gusAnimInst[animation][0] = 1; }

		actor.animationCache().reset(); actor = stopped;
		actor.movement().clearDelay();
		actor.pathing().pathIndex() = actor.pathing().pathSize() = 0;
		actor.position().gridNo() = actor.pathing().destinationGrid() = actor.pathing().finalDestinationGrid() = 16255;
		INT16 walkX = 0, walkY = 0;
		ConvertGridNoToCenterCellXY(actor.position().gridNo(), &walkX, &walkY);
		actor.position().setWorldCoordinates(walkX, walkY);
		actor.pathing().destinationX() = walkX; actor.pathing().destinationY() = walkY;
		actor.renderBindings().faceIndex() = -1;
		actor.animationPlayback().state() = STANDING;
		CHECK(CreateItem(5, 100, &actor.inventory()[HANDPOS]), "the merc carries a real native rifle");
		actor.movement().setStealth(sneaks);
		actor.statistics().experienceLevel() = 10; actor.statistics().agility() = 100;
		enemy.perception().noiseVolume() = 0; enemy.perception().setBlindness(1); // hears, but does not see who it was
		enemy.awareness().opponentKnowledge()[actor.identity().id()] = NOT_HEARD_OR_SEEN;
		const auto enemyTeam = std::make_pair(gTacticalStatus.Team[ENEMY_TEAM].bFirstID, gTacticalStatus.Team[ENEMY_TEAM].bLastID);
		CHECK(dispatchTo(walkEnd, WALKING).status == SimulationCommandDispatchStatus::Applied, "the walk to it starts");
		for (unsigned tick = 0; tick < 512 && !actor.movement().outOfActionPoints(); ++tick) raisedTick();
		CHECK(actor.position().gridNo() == walkEnd && actor.animationPlayback().state() == WALKING &&
			actor.position().direction() == NORTH && TacticalActorRouteExecution::retainedLocomotionAtDestination(actor),
			"the merc keeps the last stride in front of it");
		{
			// Without the marker the merc is still walking, and that is not an idle pose.
			AuthoritativeDoorOpenCloseCommand open; AuthoritativeDoorActionCommand kick; AuthoritativeTraverseCommand jump;
			actor.movement().setOutOfActionPoints(false);
			CHECK(!PrepareAuthoritativeDoorOpenCloseCommand(id, door, true, open) &&
				!PrepareAuthoritativeDoorActionCommand(id, door, HANDLE_DOOR_FORCE, kick) &&
				!PrepareAuthoritativeTraverseCommand(id, false, jump), "a merc who is still walking takes none of these orders");
			actor.movement().setOutOfActionPoints(true);
		}
		const INT16 beforeAP = actor.actionPoints().current();
		auto applied = [&](const auto& command) {
			BeginSimulationCommandFrameBudget(++frame, 1);
			return TryDispatchSimulationCommandNow(SimulationCommand{command}).status == SimulationCommandDispatchStatus::Applied;
		};
		if (order == AtWalksEnd::OpenDoor)
		{
			AuthoritativeDoorOpenCloseCommand command;
			gTacticalStatus.Team[ENEMY_TEAM].bFirstID = gTacticalStatus.Team[ENEMY_TEAM].bLastID = enemy.identity().id();
			CHECK(SetTacticalTeamPopulation(ENEMY_TEAM, 1, TRUE), "the enemy is there to hear it");
			CHECK(!PrepareAuthoritativeDoorOpenCloseCommand(id, door, true, command), "a locked door does not open");
			// The trap is in the lock: stock sets it off at a locked door only.
			FindDoorInfoAtGridNo(object)->fLocked = FALSE;
			CHECK(PrepareAuthoritativeDoorOpenCloseCommand(id, door, true, command) && applied(command),
				"a merc at the end of a walk opens the door, sneaking or not, with a trap in its open lock");
			CHECK(FindDoorInfoAtGridNo(object)->ubTrapID == EXPLOSION && actor.vitals().health() == stopped.vitals().health(),
				"and the trap stays quiet");
			CHECK((enemy.perception().noiseVolume() != 0) == !sneaks, "a sneaking merc opens it without a noise");
			CHECK((node.pStructureData->fFlags & STRUCTURE_OPEN) != 0 && actor.actionPoints().current() == beforeAP - 3 &&
				actor.animationPlayback().state() == STANDING && !actor.movement().outOfActionPoints(),
				"the door stands open, at its price, and the merc at rest");
		}
		else if (order == AtWalksEnd::KickDoor)
		{
			AuthoritativeDoorActionCommand command;
			CHECK(PrepareAuthoritativeDoorActionCommand(id, door, HANDLE_DOOR_FORCE, command) && applied(command),
				"a merc at the end of a walk kicks a locked door");
			CHECK(actor.pendingAction().action() == MERC_OPENDOOR && actor.pendingAction().secondaryData() == object &&
				actor.runtime().worldObject.active() && actor.animationPlayback().state() == KICK_DOOR,
				"the kick is under way, with its door");
			CHECK(!TacticalActorRouteExecution::endInterruptedDoorAction(actor) && actor.pendingAction().active(),
				"a kick that still runs goes on");
			// The merc falls in the middle of it, gets up and stands there. The kick never
			// comes to its end, and as long as it is left the server takes no order.
			(void)TacticalActorAnimationTransitions::initializeAnimation(actor, STANDING, 0, TRUE);
			CHECK(actor.animationPlayback().state() == STANDING && GetJa2PendingTacticalCombatActions() == 0 &&
				actor.pendingAction().active(), "nothing but the door action is left of it");
			TacticalMoveDiagnostic refused;
			CHECK(!TacticalActorRouteExecution::canBeginMoveToGrid(actor, object + 2 * WORLD_COLS + 1, WALKING, false, &refused) &&
				refused.reason == TacticalMoveFailure::PendingAction, "what is left of the kick blocks every order");
			actor.animationIntent().queueAnimation(KICK_DOOR);
			CHECK(!TacticalActorRouteExecution::endInterruptedDoorAction(actor), "a merc who still gets up for the kick goes on");
			actor.animationIntent().clearPendingAnimations();
			CHECK(TacticalActorRouteExecution::endInterruptedDoorAction(actor) && !actor.pendingAction().active() &&
				!actor.runtime().worldObject.active() && !TacticalActorRouteExecution::endInterruptedDoorAction(actor),
				"the rest of a kick that was cut short goes once the merc is at rest");
			CHECK(PrepareAuthoritativeDoorActionCommand(id, door, HANDLE_DOOR_FORCE, command) && applied(command),
				"and the merc kicks again");
			// Whoever walks up to it otherwise gets stock's door menu. A server has nobody
			// to click it, and it stops the clock: the merc just stands there.
			actor.animationPlayback().state() = STANDING;
			actor.animationIntent().clearPendingAnimations();
			const bool paused = GamePaused();
			if (paused) UnPauseGame();
			InteractWithOpenableStruct(&actor, node.pStructureData, NORTH, TRUE);
			CHECK(!GamePaused() && !PauseStateLocked() && !IsJA2ClockPaused() &&
				actor.pendingAction().action() == NO_PENDING_ACTION && !actor.runtime().worldObject.active() &&
				(node.pStructureData->fFlags & STRUCTURE_OPEN) == 0,
				"a merc who reaches a locked door opens no menu on the server, and is free for the next order");
			if (paused) PauseGame();
		}
		else
		{
			AuthoritativeTraverseCommand command;
			CHECK(PrepareAuthoritativeTraverseCommand(id, false, command) && applied(command),
				"a merc at the end of a walk jumps the fence");
			CHECK(actor.animationIntent().pendingAnimation() == HOPFENCE && actor.animationPlayback().state() == STANDING &&
				!actor.movement().outOfActionPoints(), "the jump follows the ended stride");
		}
		ResetJa2TacticalCombatActions(); // the kick counts as an attack until its animation ends
		enemy.perception().setBlindness(0);
		(void)SetTacticalTeamPopulation(ENEMY_TEAM, 0, FALSE);
		std::tie(gTacticalStatus.Team[ENEMY_TEAM].bFirstID, gTacticalStatus.Team[ENEMY_TEAM].bLastID) = enemyTeam;
		if (STRUCTURE* const left = node.pStructureData) CHECK(DeleteStructureFromWorld(left), "the door or fence goes");
		GetMapElement(object).pStructHead = nullptr;
		TrashDoorTable(); TrashDoorStatusArray();
		CHECK(TacticalActorWorldPlacement::removeFromGrid(actor), "walk's-end fixture releases native world placement");
	}

	// A crate, locker or cupboard opens and closes by the same order as a door,
	// with stock's own change (HandleStructChangeFromGridNo).
	{
		const INT32 crate = 15455, south = NewGridNo(crate, DirectionInc(SOUTH));
		constexpr UINT32 Kind = STRUCTURE_OPENABLE | STRUCTURE_GENERIC;
		APBPConstants[AP_OPEN_DOOR] = 3;
		DB_STRUCTURE definitions[2]{}; DB_STRUCTURE_REF references[2]{}; DB_STRUCTURE_TILE tile{}, eastOfIt{};
		eastOfIt.sPosRelToBase = eastOfIt.bXPosRelToBase = 1;
		DB_STRUCTURE_TILE* tiles[] = {&tile, &eastOfIt}; LEVELNODE node{};
		const auto build = [&](UINT32 kind, bool partnerOpens, UINT8 wide = 1, UINT8 wall = NO_ORIENTATION) {
			if (node.pStructureData) CHECK(DeleteStructureFromWorld(node.pStructureData), "the last crate goes");
			node = LEVELNODE{};
			for (int open = 0; open < 2; ++open)
			{
				definitions[open] = DB_STRUCTURE{};
				definitions[open].ubHitPoints = 100; definitions[open].ubNumberOfTiles = wide;
				definitions[open].fFlags = kind; definitions[open].ubWallOrientation = wall;
				definitions[open].bPartnerDelta = open ? -1 : 1;
				references[open].pDBStructure = &definitions[open]; references[open].ppTile = tiles;
			}
			if (partnerOpens) definitions[1].fFlags |= STRUCTURE_OPEN;
			node.usIndex = 40;
			GetMapElement(crate).pStructHead = &node;
			CHECK(AddStructureToWorld(crate, 0, &references[0], &node) && node.pStructureData, "a native crate stands there");
			return TacticalWorldObjectId{crate, node.pStructureData->usStructureID};
		};
		const auto stand = [&](INT32 grid) {
			actor.animationCache().reset(); actor = stopped;
			actor.movement().clearDelay();
			actor.pathing().pathIndex() = actor.pathing().pathSize() = 0;
			actor.position().gridNo() = actor.pathing().destinationGrid() = actor.pathing().finalDestinationGrid() = grid;
			INT16 x = 0, y = 0;
			ConvertGridNoToCenterCellXY(grid, &x, &y);
			actor.position().setWorldCoordinates(x, y);
			actor.pathing().destinationX() = x; actor.pathing().destinationY() = y;
			actor.renderBindings().faceIndex() = -1;
			actor.animationPlayback().state() = STANDING;
			actor.actionPoints().current() = 40;
		};
		const auto isOpen = [&] { return node.pStructureData && (node.pStructureData->fFlags & STRUCTURE_OPEN) != 0; };
		const auto thing = [&] { return TacticalWorldObjectId{crate, node.pStructureData->usStructureID}; };
		AuthoritativeDoorOpenCloseCommand command;
		const auto prepared = [&](bool open) { return PrepareAuthoritativeDoorOpenCloseCommand(id, thing(), open, command); };
		const auto applied = [&] {
			BeginSimulationCommandFrameBudget(++frame, 1);
			return TryDispatchSimulationCommandNow(SimulationCommand{command}).status == SimulationCommandDispatchStatus::Applied;
		};

		build(Kind, true);
		stand(south);
		// Stock's round of looking (AllTeamsLookForAll) ends with this cleared.
		gubInterruptProvoker = SoldierID{20};
		CHECK(prepared(true) && command.expectedActionPointCost == 3 && applied() && isOpen() && node.usIndex == 41 &&
			actor.actionPoints().current() == 37 && IsJa2TacticalWorldIntegrityValid(),
			"a merc beside a crate opens it, at stock's price, and its picture changes");
		CHECK(gubInterruptProvoker == NOBODY, "opening one lets everybody look");
		gubInterruptProvoker = SoldierID{20};
		CHECK(!prepared(true) && prepared(false) && applied() && !isOpen() && node.usIndex == 40 &&
			actor.actionPoints().current() == 34, "and closes it again");
		CHECK(gubInterruptProvoker == SoldierID{20}, "closing one changes nothing anybody could see");
		gubInterruptProvoker = NOBODY;
		const auto stale = command;
		CHECK(prepared(true) && applied(), "somebody else opens it");
		command = stale;
		CHECK(!applied() && isOpen(), "and an order for the crate as it was is refused");

		// One of two tiles goes by its first tile, and both change.
		{
			build(Kind, true, 2);
			const auto half = [&] { return FindStructure(crate + 1, STRUCTURE_OPENABLE); };
			CHECK(half() && !IsWorkingContainer(half()) && !PrepareAuthoritativeDoorOpenCloseCommand(id,
				TacticalWorldObjectId{crate + 1, half()->usStructureID}, true, command), "the second tile of a cupboard is no crate");
			CHECK(prepared(true) && applied() && isOpen() && half() && (half()->fFlags & STRUCTURE_OPEN) != 0 &&
				prepared(false) && applied() && !isOpen() && half() && (half()->fFlags & STRUCTURE_OPEN) == 0,
				"a cupboard of two tiles opens and closes as one");
		}

		// The lock, and the trap stock springs only while it is locked.
		build(Kind, true);
		{
			DOOR lock{}; lock.sGridNo = crate; lock.fLocked = TRUE; lock.ubTrapID = EXPLOSION; lock.ubTrapLevel = 3;
			AddDoorInfoToTable(&lock);
			CHECK(!prepared(true) && !isOpen(), "a locked crate stays shut");
			FindDoorInfoAtGridNo(crate)->fLocked = FALSE;
			CHECK(prepared(true) && applied() && isOpen(), "one with a trap and no lock opens, as in stock");
			TrashDoorTable();
		}

		// Locked, it brings up stock's menu for doors, and stock's own action opens it.
		{
			const auto lockIt = [&](UINT8 trap, UINT8 level) {
				TrashDoorTable();
				DOOR lock{}; lock.sGridNo = crate; lock.fLocked = TRUE; lock.ubTrapID = trap; lock.ubTrapLevel = level;
				AddDoorInfoToTable(&lock);
				actor.pendingAction().clearAction();
				actor.runtime().worldObject.reset();
				stand(south);
			};
			AuthoritativeDoorActionCommand action;
			const auto offered = [&](std::uint8_t code) { return PrepareAuthoritativeDoorActionCommand(id, thing(), code, action); };
			const auto begun = [&] {
				BeginSimulationCommandFrameBudget(++frame, 1);
				return TryDispatchSimulationCommandNow(SimulationCommand{action}).status == SimulationCommandDispatchStatus::Applied;
			};
			// The end of stock's animation (Soldier Ani.cpp, code 495).
			const auto atTheLock = [&](UINT8 code) {
				CHECK(StartInteractiveObject(crate, node.pStructureData->usStructureID, &actor, NORTH), "the merc is at the lock");
				actor.pendingAction().doorHandleCode() = code;
				const BOOLEAN changed = SoldierHandleInteractiveObject(&actor);
				actor.pendingAction().clearAction();
				return changed != FALSE;
			};
			// Stock asks which room the merc is in (the brothel's owner minds): none.
			std::vector<UINT16> rooms(WORLD_MAX, NO_ROOM);
			UINT16* const roomsBefore = gusWorldRoomInfo;
			gusWorldRoomInfo = rooms.data();
			build(Kind, true);
			stand(south);
			CHECK(!offered(HANDLE_DOOR_FORCE), "a crate without a lock has no menu");
			lockIt(NO_TRAP, 0);
			CHECK(!prepared(true) && offered(HANDLE_DOOR_FORCE) && offered(HANDLE_DOOR_EXAMINE) && offered(HANDLE_DOOR_UNTRAP) &&
				!offered(HANDLE_DOOR_LOCKPICK) && !offered(HANDLE_DOOR_UNLOCK), "a locked one has it, with what the merc can do");
			stand(south + 3 * WORLD_COLS);
			MoveToGridCommand walk{};
			CHECK(!offered(HANDLE_DOOR_FORCE) &&
				PrepareDedicatedCoopDoorApproach(id, thing(), true, walk) == DedicatedCoopApproach::Ready && walk.destinationGrid == south,
				"from afar the merc walks up to it first");
			stand(south);
			CHECK(offered(HANDLE_DOOR_FORCE) && begun() && actor.pendingAction().action() == MERC_OPENSTRUCT &&
				actor.pendingAction().secondaryData() == crate && actor.runtime().worldObject.active() &&
				actor.animationPlayback().state() == KICK_DOOR && !isOpen(), "forcing it is stock's kick");
			actor.animationPlayback().state() = STANDING;
			actor.animationIntent().clearPendingAnimations();
			ResetJa2TacticalCombatActions();	// stock's kick counts as an attack until its animation ends
			CHECK(TacticalActorRouteExecution::endInterruptedDoorAction(actor) && !actor.pendingAction().active() &&
				!actor.runtime().worldObject.active(), "a merc knocked down on the way is free for the next order");
			bool opened = false;
			for (unsigned attempt = 0; attempt < 200 && !opened; ++attempt)
			{
				stand(south);
				opened = atTheLock(HANDLE_DOOR_FORCE);
				CHECK(opened == isOpen(), "it opens when the lock gives, and not before");
			}
			CHECK(opened && node.usIndex == 41, "the lock gives in the end");

			// A trap the merc notices stops the hand; one that goes off stops the opening.
			build(Kind, true);
			lockIt(ELECTRIC, 0);
			CHECK(offered(HANDLE_DOOR_FORCE) && begun() && FindDoorInfoAtGridNo(crate)->bPerceivedTrapped == DOOR_PERCEIVED_TRAPPED &&
				actor.animationPlayback().state() != KICK_DOOR && !isOpen(), "a merc who notices a trap leaves the crate alone");
			(void)TacticalActorRouteExecution::endInterruptedDoorAction(actor);
			lockIt(ELECTRIC, 100);
			const INT8 healthBefore = actor.vitals().health();
			CHECK(!atTheLock(HANDLE_DOOR_FORCE) && !isOpen() && FindDoorInfoAtGridNo(crate)->fLocked &&
				actor.vitals().health() < healthBefore, "a trap nobody noticed hurts the merc, and the crate stays shut");
			ResetJa2TacticalCombatActions();
			TrashDoorTable();
			actor.pendingAction().clearAction();
			actor.runtime().worldObject.reset();
			gusWorldRoomInfo = roomsBefore;
		}

		// A few crates of stock's maps have the open flag on neither picture, among them
		// the one in O3 with the remote control of the statue: the second is the open one.
		{
			build(Kind, false);
			stand(south);
			const auto standsOpen = [&] { return node.pStructureData && StructureStandsOpen(node.pStructureData); };
			CHECK(IsWorkingContainer(node.pStructureData) && !standsOpen() && !prepared(false) && prepared(true) && applied() &&
				standsOpen() && !isOpen() && node.usIndex == 41 && IsJa2TacticalWorldIntegrityValid(),
				"a crate whose pictures lack the open flag opens");
			CHECK(!prepared(true) && prepared(false) && applied() && !standsOpen() && node.usIndex == 40 &&
				IsJa2TacticalWorldIntegrityValid(), "once, and closes like any other");
			build(Kind | STRUCTURE_OPEN, true);
			CHECK(!IsWorkingContainer(node.pStructureData), "furniture that stands open in both pictures is no crate");
		}

		// What only looks like one. Nothing changes.
		for (const auto& [kind, partnerOpens, reason] : {
				std::make_tuple(Kind | STRUCTURE_SWITCH, true, "a switch is no crate"),
				std::make_tuple(Kind | STRUCTURE_WALLNWINDOW, true, "nor is a window"),
				std::make_tuple(UINT32(STRUCTURE_GENERIC), true, "nor furniture that does not open")})
		{
			build(kind, partnerOpens);
			MoveToGridCommand walk{};
			stand(south);
			CHECK(!prepared(true) && !isOpen() && node.usIndex == 40, reason);
			stand(south + 3 * WORLD_COLS);
			CHECK(PrepareDedicatedCoopDoorApproach(id, thing(), true, walk) == DedicatedCoopApproach::Refused,
				"and nobody walks to it");
		}

		// From afar: the walk beside it, for the walk and the opening together.
		{
			build(Kind, true);
			const INT32 start = south + 3 * WORLD_COLS;
			stand(start);
			MoveToGridCommand walk{};
			CHECK(!prepared(true) && PrepareDedicatedCoopDoorApproach(id, thing(), true, walk) == DedicatedCoopApproach::Ready &&
				walk.destinationGrid == south && walk.authority == TacticalCommandAuthorityPolicy::DedicatedCoop,
				"a click from afar walks the merc beside the crate");
			UINT8 direction = 0;
			INT32 cost = 0;
			CHECK(FindDoorActionGrid(actor, crate, direction, cost) == south && cost > 0, "the walk has its price");
			actor.actionPoints().current() = static_cast<INT16>(cost + 2);
			CHECK(PrepareDedicatedCoopDoorApproach(id, thing(), true, walk) == DedicatedCoopApproach::TooFewPoints,
				"one point short of both is too few");
			actor.actionPoints().current() = static_cast<INT16>(cost + 3);
			CHECK(PrepareDedicatedCoopDoorApproach(id, thing(), true, walk) == DedicatedCoopApproach::Ready,
				"and exactly enough is enough");
			stand(south);
			actor.actionPoints().current() = 2;
			CHECK(!prepared(true) && PrepareDedicatedCoopDoorApproach(id, thing(), true, walk) ==
				DedicatedCoopApproach::TooFewPoints, "a merc beside it without the points hears just that");
		}

		// Under a roof nobody has looked under it is neither shown nor opened.
		{
			build(Kind, true);
			stand(south);
			STRUCTURE roof{};
			roof.fFlags = STRUCTURE_NORMAL_ROOF; roof.sGridNo = crate; roof.usStructureID = 900;
			STRUCTURE* const box = node.pStructureData;
			box->pNext = &roof;
			const auto projected = [&](TacticalDoorSnapshot& found) {
				TacticalWorldSnapshot world;
				if (GetJa2TacticalWorldAdapter().capture(world) != TacticalWorldCaptureResult::Success)
				{
					std::fprintf(stderr, "world capture failure %d\n", static_cast<int>(GetJa2TacticalWorldAdapter().lastCaptureFailure()));
					return -1;
				}
				const TacticalDoorSnapshot* const seen = world.findDoor(crate);
				if (seen) found = *seen;
				return seen ? 1 : 0;
			};
			const BOOLEAN blockerBefore = blocker.roster().active();
			blocker.roster().active() = FALSE;   // a bare fixture, nobody a player could be shown
			INT16 enemyX = 0, enemyY = 0;
			ConvertGridNoToCenterCellXY(enemy.position().gridNo(), &enemyX, &enemyY);
			enemy.position().setWorldCoordinates(enemyX, enemyY);
			const std::string asset(gzLastLoadedFile);
			std::snprintf(gzLastLoadedFile, sizeof(gzLastLoadedFile), "A9.DAT");
			TacticalDoorSnapshot found;
			MoveToGridCommand walk{};
			GetMapElement(crate).uiFlags &= ~MAPELEMENT_REVEALED;
			CHECK(!prepared(true) && projected(found) == 0, "a crate under a roof is hidden and stays shut");
			{
				DOOR lock{}; lock.sGridNo = crate; lock.fLocked = TRUE;
				AddDoorInfoToTable(&lock);
				AuthoritativeDoorActionCommand action;
				CHECK(!PrepareAuthoritativeDoorActionCommand(id, thing(), HANDLE_DOOR_FORCE, action), "and so does a locked one");
				TrashDoorTable();
			}
			stand(south + 3 * WORLD_COLS);
			CHECK(PrepareDedicatedCoopDoorApproach(id, thing(), true, walk) == DedicatedCoopApproach::Refused,
				"and a click does not find it");
			stand(south);
			GetMapElement(crate).uiFlags |= MAPELEMENT_REVEALED;
			CHECK(projected(found) == 1 && found == (TacticalDoorSnapshot{crate, box->usStructureID, false, true}) &&
				prepared(true), "once the room is seen it is both");
			box->pNext = nullptr;
			CHECK(applied() && projected(found) == 1 &&
				found == (TacticalDoorSnapshot{crate, node.pStructureData->usStructureID, true, true}),
				"the players see it open");
			GetMapElement(crate).uiFlags &= ~MAPELEMENT_REVEALED;

			// A switch hangs on the far side of its wall: the merc works it from the
			// tile in front, both ways, and each time all that listens to it goes off.
			constexpr UINT32 Switch = STRUCTURE_OPENABLE | STRUCTURE_SWITCH | STRUCTURE_TRANSPARENT | STRUCTURE_ON_LEFT_WALL;
			build(Switch, true, 1, INSIDE_TOP_LEFT);
			stand(south);
			STRUCTURE roofInFront{};
			roofInFront.fFlags = STRUCTURE_NORMAL_ROOF; roofInFront.sGridNo = south; roofInFront.usStructureID = 901;
			STRUCTURE* const frontBefore = GetMapElement(south).pStructureHead;
			GetMapElement(south).pStructureHead = &roofInFront;
			CHECK(!prepared(true) && projected(found) == 0, "a switch in a room nobody has looked into is hidden");
			GetMapElement(south).uiFlags |= MAPELEMENT_REVEALED;
			TacticalDoorSnapshot lever{crate, node.pStructureData->usStructureID};
			lever.wallSwitch = true;
			CHECK(prepared(true) && projected(found) == 1 && found == lever && lever.valid() && lever.furniture() && !lever.container,
				"once the room is seen the players see it, and that it is a switch");
			GetMapElement(south).pStructureHead = frontBefore;
			GetMapElement(south).uiFlags &= ~MAPELEMENT_REVEALED;
			stand(crate);
			CHECK(!prepared(true), "nobody works it from its own tile");
			stand(NewGridNo(crate, DirectionInc(NORTH)));
			CHECK(!prepared(true), "nor from behind the wall");
			stand(south + 3 * WORLD_COLS);
			CHECK(PrepareDedicatedCoopDoorApproach(id, thing(), true, walk) == DedicatedCoopApproach::Ready &&
				walk.destinationGrid == south, "a click from afar walks the merc in front of it");
			stand(south);
			{
				const auto itemsRead = gMAXITEMS_READ;
				gMAXITEMS_READ = ACTION_ITEM + 1;
				const auto flags = gTacticalStatus.uiFlags;
				const auto itemsBefore = gWorldItems;
				WORLDBOMB* const bombsBefore = gWorldBombs; const UINT32 bombCount = guiNumWorldBombs;
				gWorldItems.clear(); gWorldItems.resize(2);
				WORLDBOMB bombs[2]{};
				for (int index = 0; index < 2; ++index)
				{
					bombs[index].fExists = TRUE; bombs[index].iItemIndex = index;
					gWorldItems[index].fExists = TRUE; gWorldItems[index].sGridNo = index ? crate + 5 : crate;
					CHECK(CreateItem(index ? ACTION_ITEM : SWITCH, 100, &gWorldItems[index].object), "the switch and what listens to it");
					auto& misc = gWorldItems[index].object[0]->data.misc;
					misc.bDetonatorType = index ? BOMB_REMOTE : BOMB_SWITCH;
					misc.bFrequency = FIRST_MAP_PLACED_FREQUENCY + 1;
				}
				gWorldBombs = bombs; guiNumWorldBombs = 2;
				CHECK(!gfExplosionQueueActive && prepared(true) && command.expectedActionPointCost == 3 && applied() && isOpen() &&
					node.usIndex == 41 && actor.actionPoints().current() == 37 && gfExplosionQueueActive &&
					gubElementsOnExplosionQueue == 1, "the merc throws the switch, and what listens to it goes off");
				gubElementsOnExplosionQueue = 0; gfExplosionQueueActive = FALSE; gTacticalStatus.uiFlags = flags;
				CHECK(prepared(false) && applied() && !isOpen() && node.usIndex == 40 && gubElementsOnExplosionQueue == 1,
					"thrown back it does so again, as in stock");
				gubElementsOnExplosionQueue = 0; gfExplosionQueueActive = FALSE; gTacticalStatus.uiFlags = flags;
				gWorldItems = itemsBefore; gWorldBombs = bombsBefore; guiNumWorldBombs = bombCount;
				gMAXITEMS_READ = itemsRead;
				AuthoritativeDoorActionCommand action;
				DOOR lock{}; lock.sGridNo = crate; lock.fLocked = TRUE;
				AddDoorInfoToTable(&lock);
				CHECK(!PrepareAuthoritativeDoorActionCommand(id, thing(), HANDLE_DOOR_FORCE, action), "a switch has no door menu");
				TrashDoorTable();
			}
			std::snprintf(gzLastLoadedFile, sizeof(gzLastLoadedFile), "%s", asset.c_str());
			blocker.roster().active() = blockerBefore;
		}
		CHECK(DeleteStructureFromWorld(node.pStructureData), "crate fixture cleanup");
		GetMapElement(crate).pStructHead = nullptr;
		std::memset(gubWorldMovementCosts, TRAVELCOST_FLAT, static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2);
		EmptyDialogueQueue();
	}

	// The battle view's questions about the tile under the mouse: what a turn costs, and
	// nothing about what the side does not see.
	{
		using namespace CoopSession;
		RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
		actor.animationCache().reset(); actor = stopped;
		actor.movement().clearDelay();
		actor.pathing().pathIndex() = actor.pathing().pathSize() = 0;
		const INT32 mercGrid = 16255, hisGrid = mercGrid + WORLD_COLS;
		actor.position().gridNo() = actor.pathing().destinationGrid() = actor.pathing().finalDestinationGrid() = mercGrid;
		actor.animationPlayback().state() = STANDING;
		actor.position().direction() = actor.pathing().desiredDirection() = NORTH;
		actor.actionPoints().current() = 40;
		APBPConstants[AP_LOOK_STANDING] = 3; APBPConstants[AP_PICKUP_ITEM] = 4;
		const auto ask = [&](CoopPointerAsk what, INT32 grid) {
			CoopTacticalPreviewRequest question;
			question.requestId = 1; question.shooter = id; question.destination = grid;
			question.kind = CoopTacticalPreviewKind::Pointer; question.aim = static_cast<std::uint8_t>(what);
			CoopTacticalPreviewResult answer;
			const auto before = state();
			AnswerDedicatedCoopPointer(question, answer);
			CHECK(state() == before, "a question about the mouse changes nothing");
			return answer;
		};
		const auto south = ask(CoopPointerAsk::Look, hisGrid);
		CHECK(south.computed && south.actionPoints == 3 && south.outcome == CoopTacticalPreviewOutcome::Ready &&
			south.availablePoints == 40, "looking the other way costs stock's turn");
		const auto ahead = ask(CoopPointerAsk::Look, mercGrid - 3 * WORLD_COLS);
		CHECK(ahead.computed && ahead.actionPoints == 0 && ahead.outcome == CoopTacticalPreviewOutcome::Refused,
			"where the merc looks already there is only the weapon to raise, and the number flashes as in stock");
		actor.actionPoints().current() = 2;
		CHECK(ask(CoopPointerAsk::Look, hisGrid).outcome == CoopTacticalPreviewOutcome::Refused, "a turn has to be paid for");
		actor.actionPoints().current() = 40;

		ITEM_POOL pile{}; LEVELNODE lying{};
		lying.uiFlags = LEVELNODE_ITEM; lying.pItemPool = &pile;
		pile.sGridNo = mercGrid; pile.bVisible = HIDDEN_ITEM;
		LEVELNODE* const groundBefore = GetMapElement(mercGrid).pStructHead;
		GetMapElement(mercGrid).pStructHead = &lying;
		CHECK(!ask(CoopPointerAsk::Pickup, mercGrid).computed, "what lies hidden has no price that would give it away");
		pile.bVisible = VISIBLE;
		const auto taking = ask(CoopPointerAsk::Pickup, mercGrid);
		CHECK(taking.computed && taking.actionPoints >= 4, "what is seen has one");
		GetMapElement(mercGrid).pStructHead = groundBefore;

		const INT32 enemyGrid = enemy.position().gridNo();
		enemy.position().gridNo() = hisGrid;
		STRUCTURE body{}; body.usStructureID = enemy.identity().id(); body.fFlags = STRUCTURE_PERSON;
		STRUCTURE* const headBefore = GetMapElement(hisGrid).pStructureHead;
		STRUCTURE* const tailBefore = GetMapElement(hisGrid).pStructureTail;
		GetMapElement(hisGrid).pStructureHead = GetMapElement(hisGrid).pStructureTail = &body;
		auto& seenBySide = gbPublicOpplist[OUR_TEAM][enemy.identity().id()];
		const auto seenBefore = seenBySide;
		seenBySide = HEARD_THIS_TURN;
		CHECK(!ask(CoopPointerAsk::Strike, hisGrid).computed, "nobody learns by a blow's price where somebody hides");
		seenBySide = SEEN_CURRENTLY;
		CHECK(ask(CoopPointerAsk::Strike, hisGrid).computed, "a blow at somebody in sight has one");
		CHECK(!ask(CoopPointerAsk::Strike, mercGrid).computed, "a blow at nobody has none");
		{
			// A locked blow has its price from the preview of the shot.
			OBJECTTYPE& fist = actor.inventory()[HANDPOS];
			auto& hand = Item[fist.exists() ? fist.usItem : NOTHING];
			const auto handBefore = hand.usItemClass;
			const auto punchBefore = APBPConstants[AP_PUNCH];
			hand.usItemClass = IC_PUNCH;
			APBPConstants[AP_PUNCH] = 5;
			auto& seenByMerc = actor.awareness().opponentKnowledge()[enemy.identity().id()];
			const auto mercBefore = seenByMerc;
			AimedFirearmAttackPreview blow;
			seenByMerc = HEARD_THIS_TURN;
			CHECK(PreviewMeleeAttack(id, enemyId, false, AIM_SHOT_RANDOM, blow) && blow.computed, "a locked blow has a price");
			seenBySide = HEARD_THIS_TURN;
			CHECK(PreviewMeleeAttack(id, enemyId, false, AIM_SHOT_RANDOM, blow) && !blow.computed && blow.actionPointCost == 0,
				"and none any more once the side has lost them");
			seenByMerc = mercBefore;
			hand.usItemClass = handBefore;
			APBPConstants[AP_PUNCH] = punchBefore;
		}
		seenBySide = seenBefore;
		GetMapElement(hisGrid).pStructureHead = headBefore; GetMapElement(hisGrid).pStructureTail = tailBefore;
		enemy.position().gridNo() = enemyGrid;
		EmptyDialogueQueue();
	}

	// Slice 10: stock's first-aid cursor and click. The preview is stock's
	// cursor number where stock's action tile exists (DrawUIMovementPath for
	// MOVEUI_TARGET_MERCSFORAID: the begin, the walk, the turn to the patient),
	// the refusal the click meets first in stock's order
	// (UIMouseOnValidAttackLocation's medkit branch, then HandleItem), and it
	// changes nothing. The begin and the walk-up share stock's click rule (G5).
	{
		RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
		actor.animationCache().reset(); actor = stopped;
		actor.movement().clearDelay();
		actor.pathing().pathIndex() = actor.pathing().pathSize() = 0;
		const INT32 medicGrid = 16255;
		actor.position().gridNo() = actor.pathing().destinationGrid() = actor.pathing().finalDestinationGrid() = medicGrid;
		INT16 medicX = 0, medicY = 0;
		ConvertGridNoToCenterCellXY(medicGrid, &medicX, &medicY);
		actor.position().setWorldCoordinates(medicX, medicY);
		actor.pathing().destinationX() = medicX; actor.pathing().destinationY() = medicY;
		actor.animationPlayback().state() = STANDING;
		actor.statistics().medical() = 40;
		gMAXITEMS_READ = 8;
		Item[7].usItemClass = IC_MEDKIT;
		CHECK(CreateItem(7, 100, &actor.inventory()[HANDPOS]), "the medic holds a native first-aid kit");
		APBPConstants[AP_CROUCH] = 2; APBPConstants[AP_START_FIRST_AID] = 5;
		APBPConstants[AP_LOOK_STANDING] = 1; APBPConstants[AP_LOOK_CROUCHED] = 2;
		auto& patient = *repository.resolve(5);
		patient.identity().id() = SoldierID{5}; patient.identity().incarnation() = 3;
		patient.identity().profile() = NO_PROFILE; patient.identity().bodyType() = REGMALE;
		patient.roster().active() = patient.roster().inSector() = TRUE;
		patient.roster().team() = OUR_TEAM; patient.status().flags() = SOLDIER_PC;
		patient.assignment().current() = 0;
		patient.position().level() = FIRST_LEVEL;
		patient.animationPlayback().state() = STANDING;
		patient.vitals().maximumHealth() = 80;
		gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{5};
		patient.awareness().visibility() = TRUE;
		CHECK(AdoptJa2TacticalEntity(patient), "the patient is a native actor");
		const auto patientId = GetJa2TacticalEntityId(patient);
		// Stock's search finds the person on the tile through the active roster.
		CHECK(AddJa2ActiveTacticalActor(patientId) >= 0, "the patient is on the overhead roster");
		STRUCTURE body{}; body.usStructureID = 5; body.fFlags = STRUCTURE_PERSON;
		STRUCTURE medicBody{}; medicBody.usStructureID = 4; medicBody.fFlags = STRUCTURE_PERSON;
		GetMapElement(medicGrid).pStructureHead = GetMapElement(medicGrid).pStructureTail = &medicBody;
		auto place = [&](INT32 grid, INT8 life, INT8 bleeding) {
			GetMapElement(patient.position().gridNo()).pStructureHead =
				GetMapElement(patient.position().gridNo()).pStructureTail = nullptr;
			patient.position().gridNo() = grid;
			GetMapElement(grid).pStructureHead = GetMapElement(grid).pStructureTail = &body;
			patient.vitals().health() = life; patient.vitals().bleeding() = bleeding;
		};
		// Stock's formula run directly, under the path policy the probe scope
		// gives every search (no NPC limits, no estimate, around obstacles).
		auto stockCursor = [&](INT32 patientGrid, INT16& turn, INT32& tile) {
			const auto flags = gubGlobalPathFlags; const auto budget = gubNPCAPBudget;
			const auto distance = gubNPCDistLimit; const auto estimate = gfEstimatePath;
			const auto around = gfPathAroundObstacles; const auto exitGrid = gfPlotPathToExitGrid;
			const auto circular = gfNPCCircularDistLimit;
			gubGlobalPathFlags = 0; gubNPCAPBudget = 0; gubNPCDistLimit = 0; gfEstimatePath = FALSE;
			gfPathAroundObstacles = TRUE; gfPlotPathToExitGrid = FALSE; gfNPCCircularDistLimit = FALSE;
			UINT8 direction = 0;
			INT32 adjusted = NOWHERE, cost = -1;
			turn = 0;
			tile = FindAdjacentGridEx(&actor, patientGrid, &direction, &adjusted, TRUE, FALSE);
			if (tile != NOWHERE)
			{
				cost = TacticalActorMedicalSession::beginActionPointCost(actor) +
					PlotPath(&actor, tile, NO_COPYROUTE, NO_PLOT, TEMPORARY, actor.movement().mode(), NOT_STEALTH,
						FORWARD, actor.actionPoints().current());
				turn = static_cast<INT16>(CalculateActionTurningCost(&actor, tile, adjusted, gfPlotPathEndDirection));
				cost += turn;
			}
			gubGlobalPathFlags = flags; gubNPCAPBudget = budget; gubNPCDistLimit = distance;
			gfEstimatePath = estimate; gfPathAroundObstacles = around; gfPlotPathToExitGrid = exitGrid;
			gfNPCCircularDistLimit = circular;
			return cost;
		};
		auto preview = [&](TacticalEntityId who) {
			TacticalFirstAidPreview value;
			const auto patientState = [&] {
				return std::make_tuple(patient.vitals().health(), patient.vitals().bleeding(), patient.position().gridNo(),
					patient.position().direction(), patient.animationPlayback().state(), patient.service().hasProviders(),
					patient.pendingAction().action());
			};
			const auto before = state();
			const auto patientBefore = patientState();
			const bool answered = PreviewTacticalFirstAid(id, who, value);
			CHECK(answered && state() == before && patientState() == patientBefore,
				"a first-aid preview walks, turns, treats and spends nothing");
			return value;
		};
		using Refusal = TacticalFirstAidRefusal;
		const INT16 begin = TacticalActorMedicalSession::beginActionPointCost(actor);
		CHECK(begin == 7, "the begin is the crouch and the kit, as stock prices it");
		// Two tiles diagonally: every straight neighbour of the patient is
		// reached facing away from it, so stock's number includes a turn.
		const INT32 farGrid = medicGrid + 2 + 2 * WORLD_COLS;
		place(farGrid, 40, 12);
		INT16 farTurn = 0;
		INT32 farTile = NOWHERE;
		const INT32 farCost = stockCursor(farGrid, farTurn, farTile);
		const auto distant = preview(patientId);
		CHECK(distant.computed && distant.priced && distant.refusal == Refusal::None && farTile != NOWHERE &&
			distant.actionPointCost == farCost && farTurn > 0 && farCost > begin + farTurn &&
			distant.actionPointsAvailable == actor.actionPoints().current(),
			"the preview is stock's cursor number: the begin, the walk to stock's tile and the turn to the patient");
		MoveToGridCommand walk{};
		CHECK(PrepareDedicatedCoopFirstAidApproach(id, patientId, walk) && walk.destinationGrid == farTile,
			"the walk-up goes to the tile the number was priced at");
		// Beside the patient, facing away: no walk, the begin and the turn.
		place(medicGrid + 1, 40, 12);
		actor.position().direction() = actor.pathing().desiredDirection() = WEST;
		INT16 nearTurn = 0;
		INT32 nearTile = NOWHERE;
		const INT32 nearCost = stockCursor(medicGrid + 1, nearTurn, nearTile);
		const auto near_ = preview(patientId);
		CHECK(nearTile == medicGrid && near_.priced && near_.refusal == Refusal::None &&
			near_.actionPointCost == nearCost && nearCost == begin + nearTurn && nearTurn > 0,
			"beside the patient stock's number is the begin and the turn to it");
		// Self-aid: the medic's own tile and facing.
		actor.vitals().health() = 60; actor.vitals().bleeding() = 5;
		INT16 selfTurn = 0;
		INT32 selfTile = NOWHERE;
		const INT32 selfCost = stockCursor(medicGrid, selfTurn, selfTile);
		const auto self = preview(id);
		CHECK(selfTile == medicGrid && self.computed && self.priced && self.refusal == Refusal::None &&
			self.actionPointCost == selfCost, "self-aid is priced on the medic's own tile, as stock's cursor does");
		actor.vitals().health() = 80; actor.vitals().bleeding() = 0;
		const auto selfHealthy = preview(id);
		CHECK(selfHealthy.priced && selfHealthy.refusal == Refusal::NoNeed, "a healthy medic needs no first aid either");
		// Stock's order: the body, the medic's skill, then bleeding and life.
		patient.status().flags() |= SOLDIER_ROBOT;
		actor.statistics().medical() = 0;
		const auto robot = preview(patientId);
		CHECK(robot.priced && robot.actionPointCost == nearCost && robot.refusal == Refusal::CannotTreat,
			"the robot can't be treated, before anything about the medic, and stock's cursor still shows its number");
		patient.status().flags() &= ~SOLDIER_ROBOT;
		const auto unskilled = preview(patientId);
		place(medicGrid + 1, 40, 0);
		const auto unskilledResting = preview(patientId);
		CHECK(unskilled.refusal == Refusal::NoMedicalSkill && unskilledResting.refusal == Refusal::NoMedicalSkill,
			"a medic without medical skill can't treat, before anything about the patient");
		actor.statistics().medical() = 40;
		const auto resting = preview(patientId);
		place(medicGrid + 1, 80, 0);
		const auto healthy = preview(patientId);
		patient.vitals().maximumHealth() = 10;
		place(medicGrid + 1, 10, 0);
		const auto frail = preview(patientId);
		patient.vitals().maximumHealth() = 80;
		CHECK(resting.refusal == Refusal::NeedsRest && healthy.refusal == Refusal::NoNeed &&
			frail.priced && frail.refusal == Refusal::None,
			"no bleeding below full life needs rest, at full life no aid, and stock lets a frail full-life merc through");
		// G5: the walk-up and the begin refuse what stock's click refuses.
		place(farGrid, 40, 0);
		CHECK(!PrepareDedicatedCoopFirstAidApproach(id, patientId, walk), "no walk-up to a patient who needs rest");
		place(farGrid, 10, 0);
		CHECK(!PrepareDedicatedCoopFirstAidApproach(id, patientId, walk),
			"no walk-up to a patient below OKLIFE who doesn't bleed: stock says rest");
		place(farGrid, 80, 0);
		CHECK(!PrepareDedicatedCoopFirstAidApproach(id, patientId, walk), "no walk-up to a healthy patient");
		place(farGrid, 40, 12);
		patient.status().flags() |= SOLDIER_ROBOT;
		CHECK(!PrepareDedicatedCoopFirstAidApproach(id, patientId, walk), "no walk-up to the robot");
		patient.status().flags() &= ~SOLDIER_ROBOT;
		actor.statistics().medical() = 0;
		CHECK(!PrepareDedicatedCoopFirstAidApproach(id, patientId, walk), "no walk-up for a medic without skill");
		actor.statistics().medical() = 40;
		// HandleItem's points: the begin and the walk, without the turn.
		const INT16 initialPoints = actor.actionPoints().current();
		actor.actionPoints().current() = static_cast<INT16>(farCost - farTurn);
		const auto exact = preview(patientId);
		actor.actionPoints().current() = static_cast<INT16>(farCost - farTurn - 1);
		const auto short_ = preview(patientId);
		CHECK(exact.priced && exact.refusal == Refusal::None && exact.actionPointCost > exact.actionPointsAvailable &&
			short_.priced && short_.refusal == Refusal::TooFewPoints && short_.actionPointCost == farCost,
			"turn-based, the click needs the begin and the walk; the number also counts the turn");
		actor.actionPoints().current() = 0;
		SetJa2TacticalCombatMode(false); SetJa2TacticalTurnBasedMode(false);
		const auto realTime = preview(patientId);
		RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
		actor.actionPoints().current() = initialPoints;
		CHECK(realTime.priced && realTime.refusal == Refusal::None, "in real time points never refuse first aid");
		// No straight neighbour to treat from: no number, and stock's silence
		// unless a refusal stands first.
		const UINT8 straight[] = {NORTH, EAST, SOUTH, WEST};
		for (const UINT8 direction : straight)
			gubWorldMovementCosts[NewGridNo(farGrid, DirectionInc(direction))][direction][FIRST_LEVEL] = TRAVELCOST_OBSTACLE;
		const auto walled = preview(patientId);
		place(farGrid, 80, 0);
		const auto walledHealthy = preview(patientId);
		for (const UINT8 direction : straight)
			gubWorldMovementCosts[NewGridNo(farGrid, DirectionInc(direction))][direction][FIRST_LEVEL] = TRAVELCOST_FLAT;
		CHECK(walled.computed && !walled.priced && walled.refusal == Refusal::NoWay && walled.actionPointCost == 0 &&
			walledHealthy.computed && !walledHealthy.priced && walledHealthy.refusal == Refusal::NoNeed,
			"no tile beside the patient is no number and stock's silence, unless a refusal stands first");
		// What only the authority refuses is left to it, unless stock's line
		// stands first.
		place(farGrid, 40, 12);
		patient.assignment().current() = ON_DUTY;
		const auto onDuty = preview(patientId);
		place(farGrid, 80, 0);
		const auto onDutyHealthy = preview(patientId);
		patient.assignment().current() = 0;
		place(farGrid, 40, 12);
		patient.roster().team() = ENEMY_TEAM;
		const auto enemy = preview(patientId);
		patient.roster().team() = OUR_TEAM;
		patient.position().level() = SECOND_LEVEL;
		const auto upstairs = preview(patientId);
		patient.position().level() = FIRST_LEVEL;
		CHECK(!onDuty.computed && onDutyHealthy.computed && onDutyHealthy.refusal == Refusal::NoNeed &&
			!enemy.computed && !upstairs.computed,
			"a patient on duty, an enemy or one on another level is the authority's to refuse");
		// Stock asks before a surgery; co-op asks nothing, so the preview
		// leaves it to the authority, which keeps its earlier rule.
		const BOOLEAN traits = gGameOptions.fNewTraitSystem;
		const UINT8 surgeryTraits = gSkillTraitValues.ubDONumberTraitsNeededForSurgery;
		const auto itemFlags = Item[7].usItemFlag2;
		gGameOptions.fNewTraitSystem = TRUE;
		gSkillTraitValues.ubDONumberTraitsNeededForSurgery = 0;
		Item[7].usItemFlag2 |= ITEM_medicalkit;
		patient.vitals().healableInjury() = 4000;
		place(farGrid, 40, 0);
		const auto surgery = preview(patientId);
		const bool surgeryRefused = !PrepareDedicatedCoopFirstAidApproach(id, patientId, walk);
		place(farGrid, 10, 0);
		const bool surgeryPlainAid = PrepareDedicatedCoopFirstAidApproach(id, patientId, walk);
		patient.vitals().healableInjury() = 0;
		Item[7].usItemFlag2 = itemFlags;
		gSkillTraitValues.ubDONumberTraitsNeededForSurgery = surgeryTraits;
		gGameOptions.fNewTraitSystem = traits;
		CHECK(!surgery.computed && surgeryRefused && surgeryPlainAid,
			"a surgery stock would ask about is the authority's: plain aid below OKLIFE, nothing above it");
		place(farGrid, 40, 12);
		DeleteObj(&actor.inventory()[HANDPOS]);
		const auto noKit = preview(patientId);
		TacticalFirstAidPreview nobody;
		CHECK(!noKit.computed && !PreviewTacticalFirstAid(TacticalEntityId{}, patientId, nobody) &&
			!PreviewTacticalFirstAid(id, TacticalEntityId{}, nobody) && !nobody.computed,
			"no kit is the authority's to refuse, and no medic or patient is no preview");
		GetMapElement(patient.position().gridNo()).pStructureHead =
			GetMapElement(patient.position().gridNo()).pStructureTail = nullptr;
		GetMapElement(medicGrid).pStructureHead = GetMapElement(medicGrid).pStructureTail = nullptr;
		CHECK(RemoveJa2ActiveTacticalActor(patientId) && ReleaseJa2TacticalEntity(patient),
			"the patient leaves the overhead roster");
		gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{4};
	}

	// In real time a player sends a walking merc elsewhere with a new click, as in
	// stock: the new route goes on from the tile the merc is stepping onto, on
	// either half of the stride, and the merc never goes on to the first goal.
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED, OUR_TEAM, 0);
	for (const bool secondHalf : {false, true})
	for (const bool running : {false, true})
	{
		actor.animationCache().reset(); actor = stopped;
		actor.movement().clearDelay();
		actor.pathing().pathIndex() = actor.pathing().pathSize() = 0;
		const INT32 start = 16255, firstGoal = 15455, secondGoal = 15780;   // five tiles north; three tiles north and five east
		actor.position().gridNo() = actor.pathing().destinationGrid() = actor.pathing().finalDestinationGrid() = start;
		INT16 x = 0, y = 0;
		ConvertGridNoToCenterCellXY(start, &x, &y);
		actor.position().setWorldCoordinates(x, y);
		actor.pathing().destinationX() = x; actor.pathing().destinationY() = y;
		actor.renderBindings().faceIndex() = -1;
		actor.animationPlayback().state() = STANDING;
		const UINT16 mode = running ? RUNNING : WALKING;
		CHECK(!TacticalActorRouteExecution::redirectable(actor), "a merc who stands is not on the way");
		CHECK(dispatchTo(firstGoal, mode).status == SimulationCommandDispatchStatus::Applied &&
			actor.animationPlayback().state() == mode && actor.pathing().pathSize() == 5, "the walk to the first goal starts");
		const auto offCentre = [&] {
			INT16 cx = 0, cy = 0;
			ConvertGridNoToCenterCellXY(actor.position().gridNo(), &cx, &cy);
			return actor.position().worldX() != cx || actor.position().worldY() != cy;
		};
		for (unsigned tick = 0; tick < 256; ++tick)
		{
			raisedTick();
			if (actor.pathing().pathIndex() >= 1 && offCentre() &&
				(actor.position().gridNo() == actor.pathing().destinationGrid()) == secondHalf) break;
		}
		const INT32 steppingOnto = actor.pathing().destinationGrid();
		CHECK(TacticalActorRouteExecution::redirectable(actor) && offCentre() &&
			(actor.position().gridNo() == steppingOnto) == secondHalf, "the merc is on the way, between two tiles");
		const auto walking = state();
		CHECK(!live.canBeginMoveToGrid(id, steppingOnto, mode, false, false) && state() == walking,
			"the tile the merc steps onto is no new goal");
		CHECK(live.canBeginMoveToGrid(id, secondGoal, mode, false, false) && state() == walking,
			"a merc on the way takes a new goal, and asking changes nothing");
		actor.movement().pauseMovement();
		CHECK(live.canBeginMoveToGrid(id, secondGoal, mode, false, false), "nor does a frame of the stride that does not move matter");
		actor.movement().resumeMovement();
		RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
		CHECK(!live.canBeginMoveToGrid(id, secondGoal, mode, false, false), "in a battle's turn the walk is finished first, as in stock");
		RestoreJa2TacticalTurnState(ACTIVE | TURNBASED, OUR_TEAM, 0);
		const FLOAT beforeX = actor.position().worldX(), beforeY = actor.position().worldY();
		CHECK(dispatchTo(secondGoal, mode).status == SimulationCommandDispatchStatus::Applied &&
			actor.pathing().finalDestinationGrid() == secondGoal && actor.pathing().destinationGrid() == steppingOnto &&
			actor.animationPlayback().state() == mode && actor.position().worldX() == beforeX &&
			actor.position().worldY() == beforeY, "the new goal is taken in the middle of the stride, without a jump or a halt");
		bool sawFirstGoal = false, stepsTouch = true;
		INT32 last = actor.position().gridNo();
		for (unsigned tick = 0; tick < 1024 && actor.position().gridNo() != secondGoal; ++tick)
		{
			raisedTick();
			const INT32 now = actor.position().gridNo();
			stepsTouch = stepsTouch && PythSpacesAway(last, now) <= 1;
			sawFirstGoal = sawFirstGoal || now == firstGoal;
			last = now;
		}
		for (unsigned tick = 0; tick < 64 && actor.animationPlayback().state() != STANDING; ++tick) raisedTick();
		CHECK(actor.position().gridNo() == secondGoal && !offCentre() && !sawFirstGoal && stepsTouch &&
			!TacticalActorRouteExecution::redirectable(actor), "the merc walks tile by tile to the new goal and stops there");
		CHECK(TacticalActorWorldPlacement::removeFromGrid(actor), "the redirected walk releases its tile");
	}
	// Stock's stance keys in real time change how a merc on the way goes on.
	{
		for (UINT16 animation : {UINT16(SWATTING), UINT16(CROUCHING)})
		{
			gubAnimSurfaceIndex[REGMALE][animation] = 0;
			gubAnimSurfaceItemSubIndex[REGMALE][animation] = INVALID_ANIMATION;
			gusAnimInst[animation][0] = 1;
		}
		actor.animationCache().reset(); actor = stopped;
		actor.movement().clearDelay();
		actor.pathing().pathIndex() = actor.pathing().pathSize() = 0;
		const INT32 start = 16255, goal = 15455;
		actor.position().gridNo() = actor.pathing().destinationGrid() = actor.pathing().finalDestinationGrid() = start;
		INT16 x = 0, y = 0;
		ConvertGridNoToCenterCellXY(start, &x, &y);
		actor.position().setWorldCoordinates(x, y);
		actor.pathing().destinationX() = x; actor.pathing().destinationY() = y;
		actor.renderBindings().faceIndex() = -1;
		actor.animationPlayback().state() = STANDING;
		CHECK(dispatchTo(goal, WALKING).status == SimulationCommandDispatchStatus::Applied, "the walk starts upright");
		for (unsigned tick = 0; tick < 256 && actor.pathing().pathIndex() < 2; ++tick) raisedTick();
		const INT32 steppingOnto = actor.pathing().destinationGrid();
		const UINT16 steps = actor.pathing().pathSize(), taken = actor.pathing().pathIndex();
		CHECK(TacticalActorRouteExecution::redirectable(actor), "the merc is on the way");
		BeginSimulationCommandFrameBudget(++frame, 1);
		CHECK(TryDispatchSimulationCommandNow(SimulationCommand{ChangeStanceCommand{id, ANIM_CROUCH,
				SimulationCommandSource::NetworkPeer, TacticalEventPolicy::LocalOnly,
				TacticalCommandAuthorityPolicy::DedicatedCoop}}).status == SimulationCommandDispatchStatus::Applied &&
			actor.animationPlayback().state() == START_SWAT && actor.movement().mode() == SWATTING &&
			actor.pathing().finalDestinationGrid() == goal && actor.pathing().destinationGrid() == steppingOnto &&
			actor.pathing().pathSize() == steps && actor.pathing().pathIndex() == taken,
			"crouching on the way keeps the route and goes on crouched");
		for (unsigned tick = 0; tick < 1024 && actor.animationPlayback().state() != CROUCHING; ++tick) raisedTick();
		CHECK(actor.position().gridNo() == goal && actor.animationPlayback().state() == CROUCHING &&
			!TacticalActorRouteExecution::redirectable(actor), "the merc arrives crouched at the same goal");
		CHECK(TacticalActorWorldPlacement::removeFromGrid(actor), "the crouched walk releases its tile");
		// The same while the merc turns around on the spot for a new goal behind
		// them, and on a frame of the stride that does not move.
		for (const bool turning : {true, false})
		{
			actor.animationCache().reset(); actor = stopped;
			actor.movement().clearDelay();
			actor.pathing().pathIndex() = actor.pathing().pathSize() = 0;
			actor.position().gridNo() = actor.pathing().destinationGrid() = actor.pathing().finalDestinationGrid() = start;
			actor.position().setWorldCoordinates(x, y);
			actor.pathing().destinationX() = x; actor.pathing().destinationY() = y;
			actor.renderBindings().faceIndex() = -1;
			actor.animationPlayback().state() = STANDING;
			CHECK(dispatchTo(goal, WALKING).status == SimulationCommandDispatchStatus::Applied, "the walk starts upright again");
			for (unsigned tick = 0; tick < 256 && actor.pathing().pathIndex() < 3; ++tick) raisedTick();
			if (turning)
			{
				CHECK(dispatchTo(start, WALKING).status == SimulationCommandDispatchStatus::Applied &&
					actor.pathing().finalDestinationGrid() == start, "the merc is sent back");
				bool turns = false;
				for (unsigned tick = 0; tick < 64 && !turns; ++tick)
				{
					raisedTick();
					turns = actor.pathing().desiredDirection() != actor.position().direction() || actor.position().direction() == SOUTH;
				}
				CHECK(turns && actor.position().gridNo() != start, "and turns around at the end of the step");
			}
			else
				actor.movement().pauseMovement();
			const INT32 wayTo = actor.pathing().finalDestinationGrid();
			BeginSimulationCommandFrameBudget(++frame, 1);
			CHECK(TryDispatchSimulationCommandNow(SimulationCommand{ChangeStanceCommand{id, ANIM_CROUCH,
					SimulationCommandSource::NetworkPeer, TacticalEventPolicy::LocalOnly,
					TacticalCommandAuthorityPolicy::DedicatedCoop}}).status == SimulationCommandDispatchStatus::Applied &&
				actor.pathing().finalDestinationGrid() == wayTo && actor.movement().mode() == SWATTING,
				"crouching in a turn or between two steps keeps the way too");
			for (unsigned tick = 0; tick < 1024 && actor.animationPlayback().state() != CROUCHING; ++tick) raisedTick();
			CHECK(actor.position().gridNo() == wayTo && actor.animationPlayback().state() == CROUCHING, "and the merc gets there crouched");
			CHECK(TacticalActorWorldPlacement::removeFromGrid(actor), "this walk releases its tile too");
		}
	}
	// The talk panel holds the game for both players, so somebody must always be
	// able to close it: who may use it, and Done in the enemies' turn.
	{
		actor.animationCache().reset(); actor = stopped;
		actor.renderBindings().faceIndex() = -1;
		actor.identity().profile() = 0;   // Barry
		const auto world = GetJa2TacticalWorldAdapter().liveTurnIdentity().worldGeneration;
		CoopSession::PeerIdentity opener{}, other{};
		opener[0] = 1; other[0] = 2;
		DedicatedCoopConversationState panel;
		panel.conversation = 3; panel.initiator = opener; panel.merc = id; panel.npcProfile = 101; panel.mercProfile = 0;
		const auto may = [&](const CoopSession::PeerIdentity& peer, std::uint8_t approach) {
			SetDedicatedCoopConversationState(panel);
			AuthoritativeConverseCommand command;
			return live.prepareConverse(peer, id, 3, approach, world, command) && command.soldier == id &&
				command.npcProfile == 101 && command.sourceProfile == panel.mercProfile && command.approach == approach;
		};
		CHECK(may(opener, 1) && may(opener, 0) && !may(other, 1) && !may(other, 0),
			"Barry's player answers and leaves his talk, and nobody else does");
		panel.unanswered = true;
		CHECK(may(opener, 1) && !may(other, 1) && may(other, 0), "a panel left unanswered may only be closed by the other player");
		panel.unanswered = false; panel.initiator = {};
		CHECK(may(other, 1) && may(other, 0), "with its initiator offline the panel is for the player who has the merc");
		panel.initiator = opener; panel.merc = TacticalEntityId{9, 1}; panel.mercProfile = 5;
		CHECK(!may(opener, 1) && may(opener, 0) && !may(other, 0), "who opened it may leave it when its merc is out of reach");
		panel.unanswered = true;
		CHECK(!may(other, 1) && may(other, 0), "and the other player closes another merc's panel with one of their own");
		panel.mercProfile = NO_PROFILE;
		CHECK(!may(opener, 0), "no profile at all is still no party");
		SetDedicatedCoopConversationState({});

		// Stock's Done on the native panel. This one has no window to take down: a
		// line stock still counts as spoken keeps HandleTalkingMenuEscape from it.
		gfInTalkPanel = TRUE;
		gTalkPanel.iFaceIndex = 0; gTalkPanel.ubCharNum = 101; gubSrcSoldierProfile = 0;
		const auto answered = [&](std::uint8_t approach) {
			gTalkPanel.fHandled = TRUE; gTalkPanel.fHandledTalkingVal = TRUE;
			AuthoritativeConverseCommand command;
			command.soldier = id; command.expectedWorldGeneration = world;
			command.npcProfile = 101; command.sourceProfile = 0; command.approach = approach;
			BeginSimulationCommandFrameBudget(++frame, 1);
			const bool applied = TryDispatchSimulationCommandNow(SimulationCommand{command}).status ==
				SimulationCommandDispatchStatus::Applied;
			return applied && gTalkPanel.fHandled == FALSE;
		};
		for (const std::uint32_t attacks : {0u, 1u})
		{
			RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, ENEMY_TEAM, attacks);
			CHECK(answered(0) && !answered(1), "Done runs in the enemies' turn, also under fire; an answer does not");
		}
		RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
		actor.identity().profile() = 5;
		CHECK(answered(0) && !answered(1), "another merc closes Barry's panel but never speaks for him");
		gfInTalkPanel = FALSE;
		gTalkPanel.fHandled = FALSE; gTalkPanel.fHandledTalkingVal = FALSE;
		actor.animationCache().reset(); actor = stopped;
	}
	// A gift whose talk has to wait for somebody's line: stock leaves it in the one
	// temporary item, which whoever arms or drops something meanwhile overwrites.
	{
		FACETYPE speaking{};
		actor.renderBindings().faceIndex() = -1;
		gViewportRegion.uiFlags &= ~MSYS_MOUSE_IN_AREA;
		const auto give = [&](INT16 status) {
			CHECK(CreateItem(5, status, &gTempObject), "the gift is a native rifle");
			gpCurrentTalkingFace = &speaking;
			const BOOLEAN talking = InitiateConversation(&enemy, &actor, APPROACH_GIVINGITEM, reinterpret_cast<uintptr_t>(&gTempObject));
			gpCurrentTalkingFace = nullptr;
			const bool waits = !talking && gfConversationPending && DedicatedCoopConversationStarting() && !gTempObject.exists();
			CHECK(CreateItem(5, 11, &gTempObject), "somebody else uses the temporary item");
			return waits;
		};
		const auto inHand = [&] {
			OBJECTTYPE& hand = actor.inventory()[HANDPOS];
			const int status = hand.exists() ? hand[0]->data.objectStatus : 0;
			DeleteObj(&hand);
			return status;
		};
		CHECK(give(70) && !inHand(), "the gift waits with its talk");
		CHECK(give(60) && inHand() == 70, "a second gift takes the place of the first, which goes back to the giver");
		// No talk panel can open here: there is no picture for it.
		HandlePendingInitConv();
		CHECK(!gfConversationPending && (gTacticalStatus.uiFlags & ENGAGED_IN_CONV) == 0 && inHand() == 60,
			"a gift whose talk cannot open goes back to the giver");
		// The same without a wait: nobody speaks, so the panel is tried at once.
		CHECK(CreateItem(5, 45, &gTempObject), "the gift is a native rifle");
		CHECK(!InitiateConversation(&enemy, &actor, APPROACH_GIVINGITEM, reinterpret_cast<uintptr_t>(&gTempObject)) &&
			!gfConversationPending && !gTempObject.exists() && inHand() == 45,
			"a gift whose talk cannot open at once goes back as well");
		// Opening the panel names its person first, also where it fails.
		constexpr std::uint8_t untouched = 77;
		enemy.vitals().health() = OKLIFE - 1;
		CHECK(give(40), "a gift waits for somebody who goes down");
		gTalkPanel.ubCharNum = untouched;
		HandlePendingInitConv();
		CHECK(gTalkPanel.ubCharNum == untouched && !gfConversationPending &&
			(gTacticalStatus.uiFlags & ENGAGED_IN_CONV) == 0 && inHand() == 40,
			"nobody asks a person who is down, and the giver has the gift again");
		enemy.vitals().health() = 80;
		CHECK(give(30), "a gift waits while its giver leaves");
		actor.roster().inSector() = FALSE;
		gTalkPanel.ubCharNum = untouched;
		HandlePendingInitConv();
		CHECK(gTalkPanel.ubCharNum == untouched && !gfConversationPending && inHand() == 30,
			"a giver elsewhere takes the gift along, and no talk opens without them");
		actor.roster().inSector() = TRUE;
		CHECK(give(50), "another gift waits");
		ReleaseJa2TacticalEntity(enemy); actor.roster().inSector() = FALSE;
		HandlePendingInitConv();
		CHECK(!gfConversationPending && (gTacticalStatus.uiFlags & ENGAGED_IN_CONV) == 0 && inHand() == 50,
			"so does the gift for somebody who is gone by then, also when the giver has left the sector");
		actor.roster().inSector() = TRUE;
		HandlePendingInitConv();
		CHECK(!inHand(), "and only once");
		CHECK(AdoptJa2TacticalEntity(enemy), "the enemy is back");
		DeleteObj(&gTempObject);
		actor.animationCache().reset(); actor = stopped;
	}
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);

	CHECK(RemoveJa2ActiveTacticalActor(id), "arrival actor leaves overhead roster");
	MemFree(gubGridNoMarkers); gubGridNoMarkers = nullptr;
	actor.animationCache().reset(); gAnimSurfaceDatabase[0] = savedSurface;
	ShutDownPathAI(); MemFree(gubWorldMovementCosts); gubWorldMovementCosts = nullptr; ReleaseWorldTileMap();
	ShutdownFileManager(); vfs::CVirtualFileSystem::shutdownVFS();
	std::error_code ignored; std::filesystem::remove_all(fixtureRoot, ignored);
	std::printf("native co-op move preflight: %d failures\n", failures);
	return failures ? 1 : 0;
}
