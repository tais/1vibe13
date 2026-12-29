#ifndef COOP_CLIENT_SHOP_H
#define COOP_CLIENT_SHOP_H

#include <Engine/Adapters/JA2/TacticalEntity.h>
#include <Multiplayer/CoopBook.h>

#include <cstdint>

struct CoopClientStockPanelsView;

// The client's side of the chapter Shop (Multiplayer/CoopShop.h): while a merc of this
// player trades, stock's own screen (Tactical/ShopKeeper Interface.cpp, hosted through
// Tactical/ShopHost.h) stands over the battle, with stock's merc panel under it. What lies
// there is a copy of the server's table; every click that would move something, and every
// answer to a question, is an order, and the pages that come back change the picture.
//
// A page over the battle, a shared question or a lost connection takes the screen down and
// not the shop: it comes back as long as the server keeps the shop open.

// One of these at the start of the battle's input: a frame that did not serve the shop,
// whatever was in the way, takes its screen down at the end.
class CoopClientShopTurn
{
public:
	CoopClientShopTurn() noexcept;
	~CoopClientShopTurn();
	CoopClientShopTurn(const CoopClientShopTurn&) = delete;
	CoopClientShopTurn& operator=(const CoopClientShopTurn&) = delete;
};

// True: the shop drew this frame and has had the input. `clear`: nothing of the battle's own
// boxes is on the picture, which stock keeps behind its screen. `tell` shows one line the way
// stock does; `leave` takes this player out of the game, as stock's Alt+X.
bool ServeCoopClientShop(bool clear, void (*tell)(const wchar_t* text), void (*leave)()) noexcept;
// The shop drew the last frame: nothing else draws or picks a cursor.
bool CoopClientShopOpen() noexcept;
// One of stock's message boxes stands over it, which is a screen of its own there.
bool CoopClientShopBoxUp() noexcept;
// Whose panel stands under it; invalid while the shop is not on the screen.
TacticalEntityId CoopClientShopCustomer() noexcept;
bool RefreshCoopClientShopCursor() noexcept;
// Takes the screen down at once, before the soldiers under it go. The shop stays open.
void SuspendCoopClientShop() noexcept;

// A merc of this player trades, on the screen or about to be: their dealer is heard.
bool CoopClientTrades() noexcept;
// Stock's word for the talk panel's row of this person: Buy/Sell, Buy, Sell or Repair. Null
// for somebody who is no dealer now.
const wchar_t* CoopClientShopWord(TacticalEntityId person) noexcept;
// The other player's merc trades with this one.
bool CoopClientDealerBusy(TacticalEntityId person) noexcept;

// CoopClientBook.cpp: what becomes of the shop's own orders.
bool TakeCoopClientShopAnswer(const CoopSession::CoopBookAnswer& answer);

// Where the pages come from, where the orders go, and what stock's panels show: the client's
// own, unless a test puts others there. Null puts the client's own back.
struct CoopClientShopSource
{
	const CoopSession::CoopBookPage* (*page)(CoopSession::CoopBookChapter chapter, std::uint8_t number) = nullptr;
	std::uint64_t (*changes)(CoopSession::CoopBookChapter chapter) = nullptr;
	bool (*pending)() = nullptr;
	bool (*send)(std::uint16_t kind, const CoopSession::CoopBookWriter& order, std::uint64_t seen) = nullptr;
	bool (*panels)(CoopClientStockPanelsView& output) = nullptr;
};
void UseCoopClientShopSource(const CoopClientShopSource* source) noexcept;

// For read-only diagnostics.
struct CoopClientShopView
{
	std::uint32_t shop = 0;
	bool shown = false, box = false, words = false, talks = false;
	std::size_t goods = 0, dealersOffer = 0, playersOffer = 0;
	std::uint16_t held = 0;
	std::size_t waiting = 0; // orders not sent yet
};
CoopClientShopView CaptureCoopClientShop() noexcept;

#endif
