#pragma once

#include "World Tile Map.h"
#include "lighting.h"
#include "worlddef.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

// How bright the drawn world is, for the lamp probe: one digit per tile for its
// land and one for its roof (0 the brightest, F black, '-' nothing there). The
// test host and the test client write the same, so the probe can compare them.
inline bool WriteInstalledShades(const char* name, unsigned lamps)
{
	if (gpWorldLevelData == nullptr) return false;
	const auto line = [](auto head) {
		std::string digits;
		digits.reserve(static_cast<std::size_t>(WORLD_MAX));
		for (INT32 grid = 0; grid < WORLD_MAX; ++grid)
		{
			const LEVELNODE* const node = head(grid);
			digits.push_back(node == nullptr ? '-' : "0123456789ABCDEF"[node->ubShadeLevel & 15]);
		}
		return digits;
	};
	const std::string temporary = std::string(name) + ".tmp";
	std::ofstream output(temporary, std::ios::trunc);
	output << "{\"columns\":" << WORLD_COLS << ",\"ambient\":" << unsigned(ubAmbientLightLevel) << ",\"lamps\":" << lamps
		<< ",\"land\":\"" << line([](INT32 grid) { return GetMapElement(grid).pLandHead; })
		<< "\",\"roof\":\"" << line([](INT32 grid) { return GetMapElement(grid).pRoofHead; }) << "\"}\n";
	output.close();
	if (!output) return false;
	std::error_code error;
	std::filesystem::rename(temporary, name, error);
	return !error;
}
