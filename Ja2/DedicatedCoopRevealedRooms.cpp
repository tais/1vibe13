#include "DedicatedCoopRevealedRooms.h"
#include "TacticalWorldAdapter.h"
#include "Render Fun.h"
#include <cstring>

const char* CaptureDedicatedCoopRevealedRooms(CoopSession::CoopRevealedRooms& output) noexcept
{
	output = {};
	if (!IsJa2TacticalWorldLoaded()) return nullptr;
	const auto& world = CaptureJa2TacticalWorld();
	if (!world.loaded || !world.worldGeneration) return nullptr;
	output.loaded = true;
	output.worldGeneration = world.worldGeneration;
	output.sectorX = world.sector.x; output.sectorY = world.sector.y; output.sectorZ = world.sector.z;
	// LoadWorld sets every flag and only a tile's own room is ever cleared, so
	// each cleared one is a room of this map. Entry 0 stands for "no room".
	std::size_t count = 0;
	const UINT8* const end = gubWorldRoomHidden + MAX_ROOMS;
	for (const UINT8* at = gubWorldRoomHidden + 1; at < end; ++at)
	{
		at = static_cast<const UINT8*>(std::memchr(at, FALSE, static_cast<std::size_t>(end - at)));
		if (at == nullptr) break;
		if (count == output.rooms.size())
		{
			output.unavailable = true;
			output.count = 0;
			output.rooms.fill(0);
			return "the team has seen more rooms than the record carries";
		}
		output.rooms[count++] = static_cast<std::uint16_t>(at - gubWorldRoomHidden);
	}
	output.count = static_cast<std::uint16_t>(count);
	return nullptr;
}
