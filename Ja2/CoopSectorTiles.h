#ifndef JA2_COOP_SECTOR_TILES_H
#define JA2_COOP_SECTOR_TILES_H

#include <Multiplayer/CoopSectorPicture.h>

#include <array>
#include <cstddef>
#include <cstdint>

struct LEVELNODE;

// How the co-op server and its clients read the pictures of one map tile. Both
// use these calls, so a tile that looks the same here is the same there.

// Stock's own list of a layer of the map file (MAP_ELEMENT::pLevelNodes).
inline constexpr std::array<std::uint8_t, CoopSession::CoopSectorLayers> CoopSectorTileLists{{0, 2, 3, 4, 6, 7}};

// Stock keeps a door's two pictures in two lists. A picture that is in neither
// has no other.
std::uint16_t CoopSectorDoorPicture(std::uint16_t picture, bool open) noexcept;

// The picture of this node of the tile's layer. Doors, crates, lockers and wall
// switches count as shut: what stands open comes with the doors of the tactical
// snapshot. The blue flag of a found mine comes with the mines.
// False when the node is no part of the map: somebody who stands there, an item,
// a corpse, a cloud, a mark of the interface.
bool CoopSectorTilePicture(std::int32_t grid, CoopSession::CoopSectorLayer layer, const LEVELNODE& node,
	std::uint16_t& picture) noexcept;

using CoopSectorLayerPictures = std::array<std::uint16_t, CoopSession::MaximumCoopSectorLayerPictures>;
// The pictures of the whole layer from its first node to its last; how many.
std::size_t ReadCoopSectorTileLayer(std::int32_t grid, CoopSession::CoopSectorLayer layer,
	CoopSectorLayerPictures& output) noexcept;

#endif
