// Blood dropped off the map is dropped nowhere. A merc who bleeds to death is
// taken off the map in the same turn-start pass that then drops their blood;
// the grid check must come before anything reads the tile (GetMapElement takes
// the grid as UINT32, so NOWHERE read billions of elements past the world).
#include "types.h"
#include "GameContext.h"
#include "MemMan.h"
#include "World Tile Map.h"
#include "worlddef.h"
#include "worldman.h"
#include "tiledef.h"
#include "Isometric Utils.h"
#include "Smell.h"
#include <cstdio>
#include <cstdlib>
#include <initializer_list>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = FALSE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{ std::fprintf(stderr, "%s\n", message ? message : ""); std::exit(1); }

namespace
{
int failures = 0;
// Smell.cpp keeps its bit layout private: floor strength in bits 2-4, roof in bits 5-7.
UINT8 FloorBlood(UINT8 info) { return static_cast<UINT8>((info & 0x1C) >> 2); }
UINT8 RoofBlood(UINT8 info) { return static_cast<UINT8>(info & 0xE0); }
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (false)
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    auto& game = GetGameContext();
    CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(),
        "native runtime starts");
    CHECK(InitializeMemoryManager() && AllocateWorldTileMap(WORLD_MAX), "native world allocates");
    if (failures) return 1;

    // Off the map, on either side and on either level: nothing is read or written.
    for (INT32 grid : {static_cast<INT32>(NOWHERE), static_cast<INT32>(WORLD_MAX), -2})
        for (INT8 level : {0, 1})
            InternalDropBlood(grid, level, HUMAN, 3, -1);

    // On the map, stock's blood still lands: on the ground, on a roof, and not in water.
    const INT32 ground = (WORLD_ROWS / 2) * WORLD_COLS + WORLD_COLS / 2;
    InternalDropBlood(ground, 0, HUMAN, 3, -1);
    CHECK(FloorBlood(gpWorldLevelData[ground].ubBloodInfo) == 3, "blood lands on the ground");
    CHECK((gpWorldLevelData[ground].uiFlags & MAPELEMENT_REEVALUATEBLOOD) != 0, "the ground's blood is redrawn");

    const INT32 roof = ground + 1;
    InternalDropBlood(roof, 1, HUMAN, 7, -1);   // stock keeps only the strength's upper bits on a roof
    CHECK(RoofBlood(gpWorldLevelData[roof].ubBloodInfo) != 0, "blood lands on a roof");
    CHECK(FloorBlood(gpWorldLevelData[roof].ubBloodInfo) == 0, "roof blood is not on the ground");
    CHECK((gpWorldLevelData[roof].uiFlags & MAPELEMENT_REEVALUATEBLOOD) != 0, "the roof's blood is redrawn");

    const INT32 water = ground + WORLD_COLS;
    gpWorldLevelData[water].ubTerrainID = DEEP_WATER;
    InternalDropBlood(water, 0, HUMAN, 3, -1);
    CHECK(gpWorldLevelData[water].ubBloodInfo == 0 &&
        (gpWorldLevelData[water].uiFlags & MAPELEMENT_REEVALUATEBLOOD) == 0, "water takes no blood");

    std::printf("native drop blood: %s\n", failures ? "FAILED" : "passed");
    return failures ? 1 : 0;
}
