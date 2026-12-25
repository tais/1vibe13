#include "CoopSectorTiles.h"

#include "types.h"
#include "TileDat.h"
#include "structure.h"
#include "tiledef.h"
#include "worlddef.h"
#include "Isometric Utils.h"

#include <iterator>

namespace
{
using CoopSession::CoopSectorLayer;

// The step of an open crate or a thrown wall switch back to its first picture, or 0.
// The thing is looked up on its tile: a node can still name a structure that stock has
// thrown away.
INT8 StepToShutPicture(std::int32_t grid, const LEVELNODE& node) noexcept
{
	if (node.pStructureData == nullptr) return 0;
	const STRUCTURE* const piece = FindStructure(grid, STRUCTURE_OPENABLE);
	return piece == node.pStructureData && (IsWorkingContainer(piece) || IsWorkingSwitch(piece)) && StructureStandsOpen(piece) ?
		piece->pDBStructureRef->pDBStructure->bPartnerDelta : INT8{0};
}
}

std::uint16_t CoopSectorDoorPicture(std::uint16_t picture, bool open) noexcept
{
	// gOpenDoorList has the closed doors, the ones to open, and gClosedDoorList the open ones.
	const auto& from = open ? gOpenDoorList : gClosedDoorList;
	const auto& to = open ? gClosedDoorList : gOpenDoorList;
	for (std::size_t index = 0; index < std::size(from) && from[index] != -1; ++index)
		if (picture == static_cast<UINT16>(from[index])) return static_cast<UINT16>(to[index]);
	return picture;
}

bool CoopSectorTilePicture(std::int32_t grid, CoopSectorLayer layer, const LEVELNODE& node, std::uint16_t& picture) noexcept
{
	constexpr UINT32 NotOfTheMap = LEVELNODE_SOLDIER | LEVELNODE_MERCPLACEHOLDER | LEVELNODE_MULTITILESOLDIER |
		LEVELNODE_CACHEDANITILE | LEVELNODE_ROTTINGCORPSE | LEVELNODE_ITEM | LEVELNODE_PHYSICSOBJECT |
		LEVELNODE_USERELPOS | LEVELNODE_USEABSOLUTEPOS | LEVELNODE_DISPLAY_AP | LEVELNODE_EXITGRID | LEVELNODE_WIREFRAME;
	if ((node.uiFlags & NotOfTheMap) != 0 || node.usIndex >= giNumberOfTiles) return false;
	// The map file can hold nothing past these types: what comes after them is
	// made for the screen of whoever looks. So is the ceiling of a slanted roof.
	const UINT32 type = gTileDatabase[node.usIndex].fType;
	if (type > FIRSTSWITCHES || type == SLANTROOFCEILING) return false;
	// The flag beside a found mine has a chapter of its own (MineFlags).
	if (node.usIndex == BLUEFLAG_GRAPHIC) return false;
	picture = node.usIndex;
	if (layer == CoopSectorLayer::Structures)
		picture = CoopSectorDoorPicture(static_cast<std::uint16_t>(picture + StepToShutPicture(grid, node)), false);
	else if (layer == CoopSectorLayer::Shadows)
		// A crate's shadow changes with it.
		for (const LEVELNODE* thing = GetMapElement(grid).pStructHead; thing != nullptr; thing = thing->pNext)
		{
			if ((thing->uiFlags & NotOfTheMap) != 0 || thing->usIndex >= giNumberOfTiles) continue;
			const INT8 step = StepToShutPicture(grid, *thing);
			if (step == 0 || gTileDatabase[thing->usIndex].sBuddyNum != static_cast<INT16>(node.usIndex)) continue;
			picture = static_cast<std::uint16_t>(node.usIndex + step);
			break;
		}
	return true;
}

std::size_t ReadCoopSectorTileLayer(std::int32_t grid, CoopSectorLayer layer, CoopSectorLayerPictures& output) noexcept
{
	std::size_t count = 0;
	if (gpWorldLevelData == nullptr || TileIsOutOfBounds(grid)) return count;
	const LEVELNODE* node = GetMapElement(grid).pLevelNodes[CoopSectorTileLists[static_cast<std::size_t>(layer)]];
	for (; node != nullptr && count < output.size(); node = node->pNext)
		if (CoopSectorTilePicture(grid, layer, *node, output[count])) ++count;
	return count;
}
