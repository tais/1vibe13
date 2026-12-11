#include "DedicatedCoopExitGrids.h"
#include "TacticalWorldAdapter.h"
#include "Exit Grids.h"
#include "worlddef.h"
#include "Isometric Utils.h"
#include <algorithm>

const char* CaptureDedicatedCoopExitGrids(CoopSession::CoopExitGrids& output) noexcept
{
	CoopSession::ResetCoopExitGrids(output);
	if (!IsJa2TacticalWorldLoaded()) return nullptr;
	const auto& world = CaptureJa2TacticalWorld();
	if (!world.loaded || !world.worldGeneration) return nullptr;
	if (guiWorldCols <= 0 || guiWorldRows <= 0 || guiWorldCols > CoopSession::MaximumCoopExitGridsWorldSide ||
		guiWorldRows > CoopSession::MaximumCoopExitGridsWorldSide)
		return "the loaded world's size is outside the record's range";
	output.loaded = true;
	output.worldGeneration = world.worldGeneration;
	output.sectorX = world.sector.x; output.sectorY = world.sector.y; output.sectorZ = world.sector.z;
	output.columns = static_cast<std::uint16_t>(guiWorldCols);
	output.rows = static_cast<std::uint16_t>(guiWorldRows);
	const auto unavailable = [&](const char* reason) {
		output.unavailable = true;
		output.count = 0;
		output.entries.fill(CoopSession::CoopExitGrid{});
		return reason;
	};
	const std::int64_t tiles = static_cast<std::int64_t>(guiWorldCols) * guiWorldRows;
	const UINT16 size = GetExitGridTableSize();
	std::size_t count = 0;
	for (UINT16 index = 0; index < size; ++index)
	{
		const EXITGRID* entry = GetExitGridTableEntry(index);
		// RemoveExitGridFromWorld leaves a NOWHERE hole; GetExitGrid skips it.
		if (entry == nullptr || entry->iMapIndex == NOWHERE) continue;
		if (entry->iMapIndex < 0 || entry->iMapIndex >= tiles)
			return unavailable("an exit grid lies outside the world");
		if (count == CoopSession::MaximumCoopExitGrids)
			return unavailable("the world has more exit grids than the record carries");
		output.entries[count++] = {entry->iMapIndex, entry->usGridNo, entry->ubGotoSectorX, entry->ubGotoSectorY,
			entry->ubGotoSectorZ};
	}
	std::sort(output.entries.begin(), output.entries.begin() + static_cast<std::ptrdiff_t>(count),
		[](const CoopSession::CoopExitGrid& a, const CoopSession::CoopExitGrid& b) { return a.grid < b.grid; });
	// AddExitGridToWorld overwrites a tile's entry, so a tile holds one exit.
	for (std::size_t i = 1; i < count; ++i)
		if (output.entries[i].grid == output.entries[i - 1].grid)
			return unavailable("two exit grids share a tile");
	output.count = static_cast<std::uint16_t>(count);
	return nullptr;
}
