#ifndef JA2_TACTICAL_ITEM_BOX_ACTIONS_H
#define JA2_TACTICAL_ITEM_BOX_ACTIONS_H

#include <cstdint>

#include <Engine/Adapters/JA2/ItemBoxOrder.h>
#include <Engine/Adapters/JA2/SimulationCommand.h>

#include "types.h"

class OBJECTTYPE;
class TacticalActor;

// What stock's item description box and its key ring do with a merc's things
// (Interface Items.cpp), for a server that has neither on a screen. Whether this
// player may order this merc about now is the caller's question.
//
// `inSector`: the merc stands on the loaded battle map. Otherwise the player looks at
// the strategic map or a shop, where stock's rules differ in a few places: a bomb that
// goes off hurts the merc and their things, and no more.

// Whether stock fits the attachment onto that object of the item, at that place of its
// box. `aloud`: stock says why not, in its message lines (MSG_UI_FEEDBACK).
BOOLEAN ItemBoxPlaceTakes(OBJECTTYPE& object, UINT8 unit, UINT16 attachment, std::uint8_t place, BOOLEAN aloud);

// Whether the order can be done as the things lie now, and the action points it takes.
DedicatedCoopItemAnswer PlanItemBoxOrder(TacticalActor& merc, const ItemBoxOrder& order, bool inSector, INT16& cost);

// Does a planned order with stock's own functions. False when stock left everything as
// it was. What stock would hang on its cursor goes to a free pocket or hand of the
// merc, else to the ground; the rest of what was held goes back to its slot.
bool CarryOutItemBoxOrder(TacticalActor& merc, const ItemBoxOrder& order, bool inSector);

// Both together for a merc who is not on a loaded battle map, with the bonuses of what
// they wear counted again: for the inventory on the map and the shop.
DedicatedCoopItemAnswer DoItemBoxOrderOnMap(TacticalActor& merc, const ItemBoxOrder& order);

// Where a co-op merc has room for an object that stock would hang on its cursor: a free
// pocket, else a hand; 255 for nowhere. With the other rules about slots, in
// Simulation Commands.cpp.
std::uint8_t FreeCoopPlaceFor(TacticalActor& merc, OBJECTTYPE& object);

// Everything the merc carries, the key ring too, as one number: an order is for the
// things as they were when it was made. Never 0.
std::uint64_t CaptureItemBoxCarriedState(const TacticalActor& merc) noexcept;

#endif
