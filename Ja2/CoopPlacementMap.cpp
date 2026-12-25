#include "CoopPlacementMap.h"

#include "FileMan.h"
#include "types.h"

#include <Multiplayer/CoopPlacement.h>

#include <algorithm>
#include <array>
#include <cstdio>

bool ReadCoopPlacementMap(std::uint8_t x, std::uint8_t y, const std::string& map, FullEngineCoopClientPresentationMapPlan& plan) noexcept
{
	try
	{
		TacticalSectorSnapshot sector;
		sector.x = x; sector.y = y; sector.z = 0;
		sector.loaded = true;
		if (!CoopSession::ValidCoopPlacementMap(map) ||
			!AssignTacticalMapAssetKey(sector.mapAssetKey, map.c_str(), map.size() + 1)) return false;
		// The size stands in the file's first bytes; nobody else can say it yet.
		std::string path = "MAPS\\" + map;
		const HWFILE file = FileOpen(path.data(), FILE_ACCESS_READ);
		if (!file) return false;
		std::array<std::uint8_t, FullEngineCoopClientSizedMapHeaderBytes> bytes{};
		const UINT32 wanted = static_cast<UINT32>((std::min)(static_cast<std::size_t>(FileGetSize(file)), bytes.size()));
		UINT32 received = 0;
		const bool read = wanted && FileRead(file, bytes.data(), wanted, &received) && received == wanted;
		FileClose(file);
		FullEngineCoopClientPresentationMapHeader header;
		if (!read || InspectFullEngineCoopClientPresentationMapHeader(bytes.data(), received, header) !=
				FullEngineCoopClientPresentationMapResult::Success) return false;
		const auto result = ReadFullEngineCoopClientPresentationMapAsset(sector, header.dimensions, plan);
		if (result == FullEngineCoopClientPresentationMapPlanResult::Success) return true;
		std::fprintf(stderr, "[co-op] the map %s could not be read for the placement: %s\n", map.c_str(),
			FullEngineCoopClientPresentationMapPlanResultName(result));
	}
	catch (...) {}
	return false;
}
