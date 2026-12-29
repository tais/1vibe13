#ifndef SECTOR_INVENTORY_HOST_H
#define SECTOR_INVENTORY_HOST_H

class OBJECTTYPE;

// What a merc cannot keep, stock puts beside them: on a tile of the loaded sector, or in
// the sector inventory its map screen has open. The co-op server changes mercs and sectors
// that are not loaded, and has no map screen: while it carries out such an order it takes
// these things itself. Nobody is asked otherwise, and never in the single-player game.
using SectorInventoryHost = bool (*)(OBJECTTYPE& object);
inline SectorInventoryHost gSectorInventoryHost = nullptr;

// True when the object is taken care of.
inline bool TakenForSectorInventory(OBJECTTYPE& object)
{
	return gSectorInventoryHost && gSectorInventoryHost(object);
}

#endif
