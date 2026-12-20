// A co-op exit walk's last step onto stairs: real native step, exit table and structure; animation pixels are inert.
// Stock's exit walk (JumpIntoAdjacentSector) reaches an exit tile a structure stands on through its wait
// (waitAction 1, HandleNextTileWaiting with gfPlotPathToExitGrid). The co-op server's exit walk has no wait, so
// HandleGotoNewGridNo costs and checks its last step with the flag set. Without that the merc stopped next to the
// palace's stairs (P3) and the squad could never follow the queen into the basement.
#include "Animation Control.h"
#include "Animation Data.h"
#include "DedicatedServerOptions.h"
#include "Exit Grids.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "Isometric Utils.h"
#include "MemMan.h"
#include "Overhead.h"
#include "PATHAI.H"
#include "Points.h"
#include "renderworld.h"
#include "Simulation Commands.h"
#include "SoldierRepository.h"
#include "Soldier Profile Constants.h"
#include "Structure Wrap.h"
#include "TacticalActor.h"
#include "TacticalActorRouteExecution.h"
#include "TacticalActorStateFlags.h"
#include "Soldier Ani.h"
#include "TacticalActorAnimationState.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "World Tile Map.h"
#include "connect.h"
#include "random.h"
#include "sgp.h"
#include "structure.h"
#include "soldier tile.h"
#include "worlddef.h"
#include <Engine/Core/SimulationRandom.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern UINT16 gubAnimSurfaceIndex[TOTALBODYTYPES][NUMANIMATIONSTATES];
extern UINT16 gubAnimSurfaceItemSubIndex[TOTALBODYTYPES][NUMANIMATIONSTATES];
extern EXITGRID* ExitGridTable;
extern UINT16 gusNumExitGrids;
extern BOOLEAN gfPlotPathToExitGrid;
int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{ std::fprintf(stderr, "%s\n", message ? message : ""); std::exit(1); }
namespace {
int failures = 0;
#define CHECK(condition, message) do { if (!(condition)) { \
    ++failures; std::printf("FAIL %d: %s\n", __LINE__, message); } } while (false)

void SetCoop(bool coop)
{
    DedicatedServerOptions options;
    options.enabled = coop;
    options.mode = DedicatedServerMode::Coop;
    InstallDedicatedServerOptions(options);
}
}
int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    CHECK(InstallGameSimulationRandom(20261220) == GameSimulationRandomInstallError::None, "RNG installed");
    GameContext& game = GetGameContext();
    CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(), "runtime started");
    CHECK(BindJa2SimulationCommandExecutor(game), "native executor bound");
    auto& repository = GetJa2SoldierRepository();
    repository.initializeSlots(); ResetJa2TacticalActorRosters();
    CHECK(AllocateWorldTileMap(static_cast<std::uint32_t>(WORLD_MAX)), "logical world allocated");
    gubWorldMovementCosts = static_cast<UINT8 (*)[MAXDIR][2]>(MemAlloc(static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2));
    if (failures || !gubWorldMovementCosts) return 1;
    std::memset(gubWorldMovementCosts, TRAVELCOST_FLAT, static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2);
    InitRenderParams(0); NotifyJa2TacticalWorldLoaded(1);
    RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
    gbPlayerNum = OUR_TEAM; is_networked = is_client = is_server = false;
    gGameOptions.fNewTraitSystem = FALSE;
    APBPConstants[AP_MAXIMUM] = 100; APBPConstants[AP_MIN_LIMIT] = -100;
    APBPConstants[BP_RATIO_RED_PTS_TO_NORMAL] = 100;
    APBPConstants[AP_MOVEMENT_FLAT] = 4;

    TacticalActor& actor = *repository.resolve(0);
    actor.identity().id() = SoldierID{0}; actor.identity().incarnation() = 1;
    actor.identity().profile() = NO_PROFILE; actor.identity().bodyType() = REGMALE;
    actor.roster().active() = actor.roster().inSector() = TRUE;
    actor.roster().team() = OUR_TEAM;
    actor.status().flags() |= SOLDIER_PC;
    const INT32 start = (WORLD_ROWS / 2) * WORLD_COLS + WORLD_COLS / 2;
    actor.position().level() = FIRST_LEVEL;
    actor.vitals().health() = actor.vitals().maximumHealth() = 100;
    actor.vitals().breath() = actor.vitals().maximumBreath() = 100;
    actor.movement().mode() = WALKING;
    CHECK(AdoptJa2TacticalEntity(actor), "native identity adopted");

    // Stairs east of the merc: an exit tile (TRAVELCOST_EXITGRID from every side) with a structure that blocks moves.
    const INT32 stairs = NewGridNo(start, DirectionInc(EAST));
    const INT32 beyond = NewGridNo(stairs, DirectionInc(EAST));
    for (int direction = 0; direction < MAXDIR; ++direction)
        gubWorldMovementCosts[stairs][direction][FIRST_LEVEL] = TRAVELCOST_EXITGRID;
    EXITGRID basement{};
    basement.iMapIndex = stairs; basement.usGridNo = 9999;
    basement.ubGotoSectorX = 3; basement.ubGotoSectorY = 16; basement.ubGotoSectorZ = 1;
    EXITGRID* const savedTable = ExitGridTable;
    const UINT16 savedCount = gusNumExitGrids;
    ExitGridTable = &basement; gusNumExitGrids = 1;

    ETRLEObject frames[8]{}; SGPVObject video{};
    video.usNumberOfObjects = 8; video.pETRLEObject = frames;
    const AnimationSurfaceType retainedSurface = gAnimSurfaceDatabase[0];
    gAnimSurfaceDatabase[0].hVideoObject = &video;
    gAnimSurfaceDatabase[0].uiNumDirections = 8; gAnimSurfaceDatabase[0].uiNumFramesPerDir = 1;
    gAnimSurfaceDatabase[0].bStructDataType = NO_STRUCT; gAnimSurfaceDatabase[0].bProfile = -1;
    gubAnimSurfaceIndex[REGMALE][STANDING] = 0;
    gubAnimSurfaceItemSubIndex[REGMALE][STANDING] = INVALID_ANIMATION;
    gubAnimSurfaceIndex[REGMALE][WALKING] = 0;
    gubAnimSurfaceItemSubIndex[REGMALE][WALKING] = INVALID_ANIMATION;
    DB_STRUCTURE definition{}; DB_STRUCTURE_REF reference{}; DB_STRUCTURE_TILE tile{};
    DB_STRUCTURE_TILE* tiles[] = {&tile}; LEVELNODE node{};
    definition.ubHitPoints = 100; definition.ubNumberOfTiles = 1;
    definition.fFlags = STRUCTURE_GENERIC;
    reference.pDBStructure = &definition; reference.ppTile = tiles;
    gpWorldLevelData[stairs].pStructHead = &node;
    CHECK(AddStructureToWorld(stairs, 0, &reference, &node), "the stairs' structure installed");
    CHECK(FindStructure(stairs, STRUCTURE_BLOCKSMOVES) != nullptr && !NewOKDestination(&actor, stairs, FALSE, FIRST_LEVEL),
        "the stairs block an ordinary step");

    // One step east toward `final`, with or without stock's wait marker.
    struct Step { BOOLEAN handled; BOOLEAN keepMoving; INT16 pointsLeft; INT32 final; bool flagAfter; };
    const auto step = [&](INT32 final, UINT8 path, UINT8 waitAction) {
        actor.position().gridNo() = start; actor.position().direction() = EAST;
        actor.pathing().desiredDirection() = EAST;
        actor.animationPlayback().state() = WALKING; actor.animationPlayback().surface() = 0;
        actor.animationIntent().clearPendingAnimations(); actor.animationIntent().clearContinuation();
        actor.pendingAction().clearAction();
        actor.pathing().pathIndex() = 0; actor.pathing().pathSize() = path;
        actor.pathing().path()[0] = EAST; actor.pathing().path()[1] = EAST;
        actor.pathing().finalDestinationGrid() = final;
        actor.movement().clearDelay(); actor.movement().setOutOfActionPoints(false);
        actor.movement().clearWaitAction();
        if (waitAction) actor.movement().requestWaitAction(waitAction);
        actor.actionPoints().current() = 100;
        gfPlotPathToExitGrid = FALSE;
        BOOLEAN keepMoving = FALSE;
        const BOOLEAN handled = HandleGotoNewGridNo(&actor, &keepMoving, FALSE, WALKING);
        const Step result{handled, keepMoving, actor.actionPoints().current(), actor.pathing().finalDestinationGrid(),
            gfPlotPathToExitGrid != FALSE};
        actor.movement().clearWaitAction();
        return result;
    };
    const INT16 flatStep = ActionPointCost(&actor, beyond, EAST, WALKING);
    CHECK(flatStep > 0, "a flat step costs points");

    SetCoop(true);
    const Step walk = step(stairs, 1, 0);
    std::printf("Co-op exit step: handled=%d keep=%d points=%d final=%d flag=%d\n", int(walk.handled), int(walk.keepMoving),
        int(walk.pointsLeft), int(walk.final), int(walk.flagAfter));
    CHECK(walk.handled && walk.keepMoving && walk.final == stairs, "a co-op exit walk steps onto the stairs at its end");
    CHECK(walk.pointsLeft == 100 - flatStep, "the step onto the stairs costs the tile's terrain, as in stock's exit walk");
    CHECK(!walk.flagAfter, "the exit-path flag is left as it was found");

    const Step past = step(beyond, 2, 0);
    CHECK(!past.handled && past.pointsLeft == 100, "a route that would only cross the stairs still stops in front of them");

    const Step stock = step(stairs, 1, 1);
    CHECK(stock.pointsLeft == 100 && actor.movement().delayed() && actor.movement().delayedCauseGrid() == stairs,
        "stock's own exit walk (waitAction 1) still waits at the stairs and looks again");
    actor.movement().clearDelay();

    gusNumExitGrids = 0;
    const Step noExit = step(stairs, 1, 0);
    CHECK(noExit.pointsLeft == 100 && noExit.final == start, "a structure without an exit still stops the merc in front of it");
    gusNumExitGrids = 1;

    SetCoop(false);
    const Step single = step(stairs, 1, 0);
    CHECK(single.pointsLeft == 100 && single.final == start, "single player is unchanged");

    actor.animationCache().reset(); gAnimSurfaceDatabase[0] = retainedSurface;
    CHECK(DeleteStructureFromWorld(node.pStructureData), "the stairs' structure removed");
    gpWorldLevelData[stairs].pStructHead = nullptr;
    ExitGridTable = savedTable; gusNumExitGrids = savedCount;
    MemFree(gubWorldMovementCosts); gubWorldMovementCosts = nullptr; ReleaseWorldTileMap();
    std::printf("Native exit step: %s\n", failures ? "FAIL" : "PASS");
    return failures ? 1 : 0;
}
