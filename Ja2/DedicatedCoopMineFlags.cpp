#include "DedicatedCoopMineFlags.h"
#include "TacticalWorldAdapter.h"
#include "Handle Items.h"
#include "World Items.h"
#include "worlddef.h"
#include <algorithm>

bool CaptureDedicatedCoopMineFlags(CoopSession::CoopMineFlags& output) noexcept
{
	output = {};
	if (!IsJa2TacticalWorldLoaded()) return false;
	const auto& world = CaptureJa2TacticalWorld();
	if (!world.loaded || !world.worldGeneration) return false;
	output.worldGeneration = world.worldGeneration;
	output.sectorX = world.sector.x; output.sectorY = world.sector.y; output.sectorZ = world.sector.z;

	// Stock's own list of bombs is short; the map is not.
	std::size_t count = 0;
	for (UINT32 bomb = 0; bomb < guiNumWorldBombs; ++bomb)
	{
		if (!gWorldBombs[bomb].fExists || gWorldBombs[bomb].iItemIndex < 0 ||
			static_cast<UINT32>(gWorldBombs[bomb].iItemIndex) >= guiNumWorldItems) continue;
		const WORLDITEM& item = gWorldItems[gWorldBombs[bomb].iItemIndex];
		// Stock draws the flag of a mine on a roof on the ground below it.
		if (!item.fExists || item.ubLevel != 0 || !BlueFlagStandsOn(item.sGridNo)) continue;
		// No sector has nearly as many; the rest would miss their picture only.
		if (count == output.flags.size()) break;
		output.flags[count++] = {static_cast<std::uint16_t>(item.sGridNo % WORLD_COLS),
			static_cast<std::uint16_t>(item.sGridNo / WORLD_COLS)};
	}
	// Two bombs on one tile share its flag.
	const auto first = output.flags.begin(), last = first + static_cast<std::ptrdiff_t>(count);
	std::sort(first, last);
	const auto end = std::unique(first, last);
	std::fill(end, last, CoopSession::CoopMineFlag{});
	output.count = static_cast<std::uint16_t>(end - first);
	return true;
}

void WriteDedicatedCoopMineFlags(const CoopSession::CoopBookView&, CoopSession::CoopBookPublisher& book)
{
	// Pages are written on the game's own thread only.
	static CoopSession::CoopMineFlags flags;
	CoopSession::CoopBookWriter page;
	if (CaptureDedicatedCoopMineFlags(flags)) CoopSession::WriteCoopMineFlags(flags, page);
	(void)book.write(CoopSession::CoopBookChapter::MineFlags, 0, page.bytes());
}
