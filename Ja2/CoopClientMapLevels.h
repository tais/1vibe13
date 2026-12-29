#ifndef COOP_CLIENT_MAP_LEVELS_H
#define COOP_CLIENT_MAP_LEVELS_H

#include <Multiplayer/CoopUnderground.h>

#include <cstdint>
#include <vector>

// The levels below the ground on stock's strategic map (Map Screen Interface Map.cpp and
// Border.cpp): the picture of each level with only the sectors the team has been in, the
// white mark beside the filters, and its four places for the mouse. And what stock's bottom
// panel says of the selected sector: its name, and its radar picture once the team has been
// there. The strategic map and the panel call these in stock's order.

// The sectors the server's page has, or null while there is none. Holds until the next call.
const std::vector<CoopSession::CoopUndergroundSector>* CoopClientUnderground() noexcept;

struct CoopClientMapLevelsView
{
	std::uint8_t level = 0;              // 0: the surface, and only the mark is drawn
	const std::vector<CoopSession::CoopUndergroundSector>* known = nullptr;
	bool items = false;                  // the Items filter
	const wchar_t* word = nullptr;       // sMapLevelString[0]
};
void LoadCoopClientMapLevels() noexcept;
// Over the surface's picture, as HandleLowerLevelMapBlit.
void DrawCoopClientMapLevel(const CoopClientMapLevelsView& view) noexcept;
void DrawCoopClientMapLevelMark(std::uint8_t level) noexcept;
// The item counts and "Sublevel: 1", after the squads' boxes.
void DrawCoopClientMapLevelTexts(const CoopClientMapLevelsView& view) noexcept;

// The level whose place on the map's border is under a point, or -1; and that place.
std::int32_t CoopClientMapLevelAt(std::int32_t x, std::int32_t y) noexcept;
bool CoopClientMapLevelPlace(std::int32_t level, std::int32_t& left, std::int32_t& top) noexcept;

struct CoopClientMapPlace
{
	std::uint8_t x = 0, y = 0, z = 0;    // x 0: no sector is selected
	bool visited = false;
	bool lair = false;                   // CoopUndergroundSector
	bool samFound = false;               // a SAM site the team has found stands there
	bool otherMap = false;               // the campaign uses the sector's other map, and so its other picture
	bool night = false;
	bool same(const CoopClientMapPlace& other) const noexcept
	{
		return x == other.x && y == other.y && z == other.z && visited == other.visited && lair == other.lair &&
			samFound == other.samFound && otherMap == other.otherMap;
	}
};
void DrawCoopClientMapPlace(const CoopClientMapPlace& place) noexcept;
// The name as last drawn, for the probes and tests.
const wchar_t* CoopClientMapPlaceName() noexcept;

#endif
