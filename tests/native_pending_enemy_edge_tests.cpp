// The map edge an army group's late soldiers join a battle from. Stock asserted
// "Where did it come from?" for a group with no movement orders at all, such as
// one the strategic AI keeps waiting in the palace (P3); on the co-op server an
// assertion ends the run, so the battle there could not start. Such a group now
// comes in from a random edge, as stock's other two no-edge cases already did.
#include "types.h"
#include "DedicatedServerOptions.h"
#include "GameContext.h"
#include "random.h"
#include "strategic.h"
#include "Strategic Movement.h"
#include "Queen Command.h"
#include "TacticalWorldAdapter.h"
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <set>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{ std::fprintf(stderr, "%s\n", message ? message : ""); std::exit(1); }

namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (false)

GROUP At(UINT8 x, UINT8 y, UINT8 prevX, UINT8 prevY, UINT8 nextX, UINT8 nextY)
{
    GROUP group{};
    group.ubSectorX = x; group.ubSectorY = y;
    group.ubPrevX = prevX; group.ubPrevY = prevY;
    group.ubNextX = nextX; group.ubNextY = nextY;
    group.usGroupTeam = ENEMY_TEAM;
    return group;
}

// The edge, or 255 when the call did not return (on the co-op server an assertion throws).
int Edge(const GROUP& group)
{
    try { return PendingEnemyGroupInsertionCode(group); }
    catch (const std::exception& error) { std::printf("threw: %s\n", error.what()); return 255; }
}

bool IsEdge(int code)
{
    return code == INSERTION_CODE_NORTH || code == INSERTION_CODE_SOUTH || code == INSERTION_CODE_EAST ||
        code == INSERTION_CODE_WEST;
}
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    DedicatedServerOptions options; options.enabled = true; options.mode = DedicatedServerMode::Coop;
    InstallDedicatedServerOptions(options);
    CHECK(InstallGameSimulationRandom(20261220) == GameSimulationRandomInstallError::None, "native random installed");
    auto& game = GetGameContext();
    CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(),
        "native runtime starts");
    if (failures) return 1;

    // The side the group came from, as stock has it.
    CHECK(Edge(At(3, 16, 2, 16, 0, 0)) == INSERTION_CODE_WEST, "from the west, the west edge");
    CHECK(Edge(At(3, 16, 4, 16, 0, 0)) == INSERTION_CODE_EAST, "from the east, the east edge");
    CHECK(Edge(At(3, 16, 3, 15, 0, 0)) == INSERTION_CODE_NORTH, "from the north, the north edge");
    CHECK(Edge(At(3, 15, 3, 16, 0, 0)) == INSERTION_CODE_SOUTH, "from the south, the south edge");
    // With no move yet, the side it heads for.
    CHECK(Edge(At(3, 16, 0, 0, 3, 15)) == INSERTION_CODE_NORTH, "heading north, the north edge");
    CHECK(Edge(At(3, 16, 0, 0, 4, 16)) == INSERTION_CODE_EAST, "heading east, the east edge");

    // No edge to go by: a move within the sector, a stop on the way, and no orders at all (the
    // palace's waiting group). Always one of the four edges, and not always the same one.
    for (const GROUP& group : {At(3, 16, 3, 16, 0, 0), At(3, 16, 0, 0, 3, 16), At(3, 16, 0, 0, 0, 0)})
    {
        std::set<int> seen;
        for (int draw = 0; draw < 64; ++draw)
        {
            const int code = Edge(group);
            CHECK(IsEdge(code), "a group with no edge to go by comes in from one of the four");
            seen.insert(code);
            if (!IsEdge(code)) break;
        }
        CHECK(seen.size() > 1, "the edge is random");
    }

    // Whoever waits for a place in a battle waits no more once its sector is gone: a
    // flag that stayed set began the next sector's battle with nobody in it.
    NotifyJa2TacticalWorldLoaded(1); SetJa2TacticalWorldSector(10, 1, 0);
    gfPendingNonPlayerTeam[ENEMY_TEAM] = gfPendingNonPlayerTeam[MILITIA_TEAM] = TRUE;
    NotifyJa2TacticalWorldUnloaded();
    CHECK(!gfPendingNonPlayerTeam[ENEMY_TEAM] && !gfPendingNonPlayerTeam[MILITIA_TEAM], "nobody waits for a sector that is gone");

    std::printf("Pending enemy edge tests: %d failure(s)\n", failures);
    return failures ? 1 : 0;
}
