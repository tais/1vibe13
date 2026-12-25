#ifndef JA2_COOP_CLIENT_OVERHEAD_MAP_H
#define JA2_COOP_CLIENT_OVERHEAD_MAP_H

#include <cstdint>

// Stock's overhead map (TileEngine/overhead map.cpp) in the co-op client's
// tactical view: the server's people, and the items the player's team knows of.

bool CoopClientOverheadMapOpen() noexcept;
// False while there is no tactical view to open it in.
bool OpenCoopClientOverheadMap() noexcept;
void CloseCoopClientOverheadMap() noexcept;
// The place under the mouse, for the middle of the view.
bool CoopClientOverheadMapPoint(std::int32_t& worldX, std::int32_t& worldY) noexcept;
// Draws the map in place of the world. False when it is not open, or just
// closed by itself: then the world is drawn as always.
bool RenderCoopClientOverheadMap() noexcept;
// The sector goes away, and with it the map and the small tiles made for it.
void ReleaseCoopClientOverheadMap() noexcept;

#endif
