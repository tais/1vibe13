#ifndef JA2_DEDICATED_COOP_ITEM_GESTURES_H
#define JA2_DEDICATED_COOP_ITEM_GESTURES_H

#include <Multiplayer/CoopBookServer.h>
#include <Multiplayer/CoopItemGestures.h>

// The orders about what mercs carry (Multiplayer/CoopItemGestures.h), on the server. Each
// is one whole gesture of stock's item cursor, done with stock's own functions: lifted,
// put down, and what is left or was exchanged put in a pocket again, before the answer goes.

CoopSession::CoopBookAnswer PutDedicatedCoopItem(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer TidyDedicatedCoopItem(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer HandDedicatedCoopItem(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer UseDedicatedCoopItem(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer PressDedicatedCoopItemKey(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer HandleDedicatedCoopPacks(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer ArrangeDedicatedCoopSectorItems(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);

#endif
