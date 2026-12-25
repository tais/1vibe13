#ifndef COOP_ITEM_RECORDS_H
#define COOP_ITEM_RECORDS_H

#include <Multiplayer/CoopItemRecord.h>

class OBJECTTYPE;
struct SoldierID;

// Between a real object of the game and its record in the shared book
// (Multiplayer/CoopItemRecord.h). The server captures, the client builds; every screen
// that shows items (a merc's pockets, a sector's pile, a shop) uses the same two.

// The object as a player who holds it may see it: no trap the merc has not found.
CoopSession::CoopItem CaptureCoopItem(const OBJECTTYPE& object);

// Makes `object` that item, contents and attachments included. What it was before is
// released first. False, and the object is empty, when this installation has no such item.
bool BuildCoopItem(const CoopSession::CoopItem& record, OBJECTTYPE& object, SoldierID owner);

// Empties an object made by BuildCoopItem, together with the pockets of its packs: stock
// keeps those in a list of its own (LBEArray), where they would stay for ever.
void ReleaseCoopItem(OBJECTTYPE& object) noexcept;

#endif
