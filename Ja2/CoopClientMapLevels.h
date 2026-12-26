#ifndef COOP_CLIENT_MAP_LEVELS_H
#define COOP_CLIENT_MAP_LEVELS_H

#include <cstdint>

namespace CoopSession { struct CoopMapDetails; }

// The three levels below the ground of stock's strategic map (Map Screen Interface
// Map.cpp, HandleLowerLevelMapBlit), drawn into the client's frame buffer, and the small
// level box on the map's border (Map Screen Interface Border.cpp). The strategic map calls
// the first three between its own layers, in DrawMap's order.

// The level's picture, black where the team has not been: `known` is what the server told,
// null while nothing is.
void DrawCoopClientMapLevel(std::uint8_t level, const CoopSession::CoopMapDetails* known) noexcept;
// ShowItemsOnMap below the ground.
void DrawCoopClientMapLevelItems(std::uint8_t level, const CoopSession::CoopMapDetails* known) noexcept;
// DisplayLevelString: "Sublevel: 1".
void DrawCoopClientMapLevelName(std::uint8_t level, const wchar_t* word) noexcept;

// The white frame around the shown level in the level box, over whatever the box is on,
// and stock's help text for the one under the mouse.
void RenderCoopClientMapLevelBox(std::uint8_t level, const wchar_t* help, std::int32_t mouseX, std::int32_t mouseY) noexcept;
// The level a point of the box stands for, or -1.
std::int32_t CoopClientMapLevelAt(std::int32_t x, std::int32_t y) noexcept;

// What the last frames drew, for the probes.
struct CoopClientMapLevelsDrawn
{
	std::uint8_t level = 0;          // the level of the last map drawn below the ground
	bool picture = false, box = false;
	std::uint32_t shown = 0, items = 0;   // sectors left visible, and item counts
};
const CoopClientMapLevelsDrawn& GetCoopClientMapLevelsDrawn() noexcept;

#endif
