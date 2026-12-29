#ifndef JA2_DEDICATED_COOP_SHOP_H
#define JA2_DEDICATED_COOP_SHOP_H

#include <Multiplayer/CoopBookServer.h>
#include <Multiplayer/CoopShop.h>

#include <chrono>
#include <vector>

// The chapter Shop of the shared book on the server (Multiplayer/CoopShop.h): one shop at
// a time, with one player's merc as the customer. The shop itself is stock's, without its
// screen (Tactical/ShopTable.h); here is who may trade there, what their player is shown,
// what their orders do, and when it closes by itself.

// From here on stock opens no shop screen of its own but tells this chapter.
void HostDedicatedCoopShops() noexcept;
void UnhostDedicatedCoopShops() noexcept;

// Once a frame, with every player who is here. `sectorStays` false: it is about to be left.
void ServeDedicatedCoopShop(const std::vector<CoopSession::CoopBookView>& players, bool sectorStays);
bool DedicatedCoopShopOpen() noexcept;
bool DedicatedCoopShopIsFor(const CoopSession::PeerIdentity& player) noexcept;
// Closes it at once: everything of the players' on the table goes back to them. Before the
// sector is unloaded, before the server stops and before a save that waits for nobody.
void EndDedicatedCoopShop(const char* why) noexcept;
// Whether a save may be made this moment while everybody plays on. What lies on the table and
// in no pocket is in no save: the save waits for it, but not for ever. After a minute the
// trade ends, and the save can be made at the next try.
bool DedicatedCoopShopLetsSave(std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now()) noexcept;
// The dealer trades with somebody and hears nobody else.
bool DedicatedCoopShopKeeps(const TacticalEntityId& person) noexcept;

void WriteDedicatedCoopShop(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);

CoopSession::CoopBookAnswer SizeDedicatedCoopShop(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer ClickDedicatedCoopShop(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer TakeForDedicatedCoopShop(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer PutFromDedicatedCoopShop(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer DealAtDedicatedCoopShop(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer AnswerDedicatedCoopShop(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer QuietDedicatedCoopShop(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer LeaveDedicatedCoopShop(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer ChangeDedicatedCoopShopCustomer(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer DepositAtDedicatedCoopShop(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer ChangeAtDedicatedCoopShop(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer TakeMoneyAtDedicatedCoopShop(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer TidyAtDedicatedCoopShop(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);

#endif
