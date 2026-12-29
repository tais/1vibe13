#ifndef MULTIPLAYER_COOP_SHOP_H
#define MULTIPLAYER_COOP_SHOP_H

#include "CoopBook.h"
#include "CoopItemRecord.h"
#include "CoopSpeech.h"

#include <Engine/Adapters/JA2/ItemBoxOrder.h>
#include <Engine/Adapters/JA2/TacticalEntity.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// The chapter Shop of the shared book (CoopBook.h): a dealer, their goods and what lies
// on the table between them and one player's merc.
//
// Page 0 says whether a shop is open, whose it is, and what the money and the deal are.
// Both players have it: the other one sees that the dealer is busy, and nothing else.
// Page 1 tells both who of the people in the sector is a dealer now, for the talk panel.
// The pages after it are for the customer's player only. Page 2 is what is in hand; the
// others hold 32 slots each at fixed numbers, so that a click sends again only what it
// changed. A slot left out is empty.
//
// Every order begins with the number of the shop it was given in (u32), and names what the
// player saw: a click on something that is gone by now does nothing. After it come
//   Boxes: the boxes of the dealer's and of the player's offer (u8, u8);
//   Click: CoopShopClick;  Take, Put: CoopShopPocket;
//   Deal: CoopShopState::table (u32);  Answer: the question (u32) and yes or no (flag);
//   Customer: the merc (u16, u32);  Quiet, Leave, Deposit: nothing;
//   Thing: what stock's item box does with something in the merc's pockets, in the bytes of
//     ItemBoxOrder.h;  Money: CoopShopMoney;  Tidy: CoopShopPocket.
namespace CoopSession
{
inline constexpr std::uint8_t CoopShopStatePage = 0;
inline constexpr std::uint8_t CoopShopKeepersPage = 1;
inline constexpr std::uint8_t CoopShopHandPage = 2;
inline constexpr std::uint8_t CoopShopDealersOfferPages = 16;
inline constexpr std::uint8_t CoopShopPlayersOfferPages = 24;
inline constexpr std::uint8_t CoopShopGoodsPages = 32;
inline constexpr std::size_t CoopShopSlotsPerPage = 32;
// The two offers: as many boxes as the largest screen shows, and as stock can count.
inline constexpr std::size_t MaximumCoopShopBoxes = 120;
inline constexpr std::size_t MaximumCoopShopGoods = 2048;
inline constexpr std::size_t MaximumCoopShopKeepers = 64;
// What one slot may take of its page; more, and only the thing itself is told.
inline constexpr std::size_t MaximumCoopShopSlotBytes = 1000;
inline constexpr std::uint8_t CoopShopNobody = 200; // stock's NO_PROFILE
// In an ItemBoxOrder what is held lies in a slot of the merc. In a shop it is in none: this
// number stands there for the hand, and only between here and the server's shop.
inline constexpr std::uint8_t CoopShopHandSlot = 254;
// The money box of the players' account instead of a pocket's.
inline constexpr std::uint8_t CoopShopAccount = 255;
static_assert(CoopShopHandSlot >= MaximumItemBoxSlots && CoopShopHandSlot != NoItemBoxSlot, "the hand is no slot of a merc");

enum class CoopShopOrder : std::uint8_t
{
	Boxes = 0,     // how many the customer's screen has
	Click = 1,
	Take = 2,      // out of a pocket
	Put = 3,       // into one
	Deal = 4,
	Answer = 5,
	Quiet = 6,     // the dealer may stop talking
	Leave = 7,
	Customer = 8,  // another of the player's mercs trades
	Deposit = 9,   // money in hand to the account
	Thing = 10,    // a change in the item box of one of the merc's things
	Money = 11,    // out of stock's money box into the hand
	Tidy = 12,     // stock's Ctrl and a click on a pocket
};
constexpr std::uint16_t CoopShopOrderKind(CoopShopOrder order) noexcept
{
	return CoopBookOrderKind(CoopBookChapter::Shop, static_cast<unsigned>(order));
}

enum class CoopShopPlace : std::uint8_t { Goods = 0, DealersOffer = 1, PlayersOffer = 2 };

struct CoopShopState
{
	// 0: no shop is open.
	std::uint32_t shop = 0;
	std::uint8_t dealer = 0; // stock's number in Arms Dealer Init.h
	TacticalEntityId trader{}, customer{};
	// This player's own shop. Else only the fields above are filled.
	bool mine = false;
	std::uint32_t table = 0; // goes up with every change of what lies there; a deal names it
	bool leaving = false;    // the dealer says goodbye
	bool handFromDealer = false;
	bool inReach = false;    // the merc stands where stock lets them trade
	// The dealer's big picture and name, for a client that has met nobody yet; family 0 for
	// a trader without a face.
	CoopSpokenFace face;
	std::wstring name;
	std::uint32_t dealersCash = 0;
	std::int32_t money = 0, intel = 0;
	std::uint32_t deals = 0;    // goes up with every deal done
	std::uint32_t noRoom = 0;   // goes up when stock has no box left for something
	std::uint32_t question = 0; // goes up with every question; 0: none stands
	std::uint8_t asks = 0;      // ShopTableQuestion (Tactical/ShopHost.h)
	std::uint32_t amount = 0;
	std::uint16_t goods = 0;
	std::uint8_t dealersBoxes = 0, playersBoxes = 0;
};

struct CoopShopKeeper
{
	TacticalEntityId person{};
	std::uint8_t kind = 0; // stock's ubTypeOfArmsDealer
};

struct CoopShopSlot
{
	std::uint8_t place = 0;       // in its page
	std::uint16_t item = 0;       // also when all of it lies in the dealer's offer
	std::uint8_t flags = 0;       // stock's ARMS_INV_...
	std::uint32_t price = 0;
	std::uint8_t owner = CoopShopNobody;
	std::int16_t pocket = -1;     // where it still lies until the deal is done
	std::uint32_t repairDone = 0; // in the campaign's minutes
	std::uint8_t count = 0;
	CoopItem object;              // units: one for each, or a single one they all are like
};

struct CoopShopPage
{
	std::uint32_t shop = 0;
	std::vector<CoopShopSlot> slots;
};

struct CoopShopClick
{
	std::uint32_t shop = 0;
	CoopShopPlace place = CoopShopPlace::Goods;
	std::uint16_t slot = 0;
	bool right = false, all = false;
	std::uint16_t item = 0;  // what lay there, 0 for an empty box
};

struct CoopShopPocket
{
	std::uint32_t shop = 0;
	std::uint8_t pocket = 0;
	bool all = false, offer = false;
	std::uint16_t item = 0;
	std::uint8_t object = AnyItemBoxObject; // Take: this one of the stack, out of its popup
};

struct CoopShopThing
{
	std::uint32_t shop = 0;
	bool hand = false;  // what is in hand is what the order holds
	ItemBoxOrder order; // then with a slot in it that says nothing
};

struct CoopShopMoney
{
	std::uint32_t shop = 0;
	std::uint8_t pocket = CoopShopAccount;
	std::uint32_t amount = 0;
};

inline void WriteCoopShopState(CoopBookWriter& page, const CoopShopState& state)
{
	page.u32(state.shop);
	if (!state.shop) return;
	page.u8(state.dealer);
	page.u16(state.trader.slot); page.u32(state.trader.incarnation);
	page.u16(state.customer.slot); page.u32(state.customer.incarnation);
	page.flag(state.mine);
	if (!state.mine) return;
	page.u32(state.table);
	page.flag(state.leaving);
	page.flag(state.handFromDealer);
	page.flag(state.inReach);
	page.u8(state.face.family); page.u8(state.face.index);
	if (state.face.family)
	{
		page.u16(state.face.blinkEvery); page.u16(state.face.expressionEvery);
		page.u16(state.face.bigSpots.eyesX); page.u16(state.face.bigSpots.eyesY);
		page.u16(state.face.bigSpots.mouthX); page.u16(state.face.bigSpots.mouthY);
	}
	page.text(state.name.c_str(), MaximumCoopSpokenName);
	page.u32(state.dealersCash);
	page.i32(state.money);
	page.i32(state.intel);
	page.u32(state.deals);
	page.u32(state.noRoom);
	page.u32(state.question);
	page.u8(state.asks);
	page.u32(state.amount);
	page.u16(state.goods);
	page.u8(state.dealersBoxes);
	page.u8(state.playersBoxes);
}

// False, and `output` as it was, when the bytes are not such a page.
inline bool ReadCoopShopState(const std::vector<std::uint8_t>& bytes, CoopShopState& output)
{
	CoopBookReader read(bytes);
	CoopShopState state;
	state.shop = read.u32();
	if (state.shop)
	{
		state.dealer = read.u8();
		state.trader.slot = read.u16(); state.trader.incarnation = read.u32();
		state.customer.slot = read.u16(); state.customer.incarnation = read.u32();
		state.mine = read.flag();
		if (state.dealer > 127 || !state.customer.valid()) return false;
	}
	if (state.mine)
	{
		state.table = read.u32();
		state.leaving = read.flag();
		state.handFromDealer = read.flag();
		state.inReach = read.flag();
		state.face.family = read.u8(); state.face.index = read.u8();
		if (state.face.family > 2) return false;
		if (state.face.family)
		{
			state.face.blinkEvery = read.u16(); state.face.expressionEvery = read.u16();
			state.face.bigSpots.eyesX = read.u16(); state.face.bigSpots.eyesY = read.u16();
			state.face.bigSpots.mouthX = read.u16(); state.face.bigSpots.mouthY = read.u16();
		}
		state.name = read.text(MaximumCoopSpokenName);
		state.dealersCash = read.u32();
		state.money = read.i32();
		state.intel = read.i32();
		state.deals = read.u32();
		state.noRoom = read.u32();
		state.question = read.u32();
		state.asks = read.u8();
		state.amount = read.u32();
		state.goods = read.u16();
		state.dealersBoxes = read.u8();
		state.playersBoxes = read.u8();
		if (state.goods > MaximumCoopShopGoods || state.dealersBoxes > MaximumCoopShopBoxes ||
			state.playersBoxes > MaximumCoopShopBoxes) return false;
	}
	if (!read.done()) return false;
	output = state;
	return true;
}

inline void WriteCoopShopKeepers(CoopBookWriter& page, const std::vector<CoopShopKeeper>& keepers)
{
	const std::size_t count = (std::min)(keepers.size(), MaximumCoopShopKeepers);
	page.u16(static_cast<std::uint16_t>(count));
	for (std::size_t index = 0; index < count; ++index)
	{
		page.u16(keepers[index].person.slot); page.u32(keepers[index].person.incarnation);
		page.u8(keepers[index].kind);
	}
}

inline bool ReadCoopShopKeepers(const std::vector<std::uint8_t>& bytes, std::vector<CoopShopKeeper>& output)
{
	CoopBookReader read(bytes);
	std::vector<CoopShopKeeper> keepers;
	const std::size_t count = read.count(7);
	if (!read.ok() || count > MaximumCoopShopKeepers) return false;
	for (std::size_t index = 0; index < count; ++index)
	{
		CoopShopKeeper keeper;
		keeper.person.slot = read.u16(); keeper.person.incarnation = read.u32();
		keeper.kind = read.u8();
		if (!keeper.person.valid()) return false;
		keepers.push_back(keeper);
	}
	if (!read.done()) return false;
	output = std::move(keepers);
	return true;
}

// Whether every one in the stack looks the same: then one is enough.
inline bool AlikeCoopItems(const CoopItem& object)
{
	if (object.units.size() < 2) return false;
	CoopBookWriter first;
	CoopItemDetail::WriteUnit(first, object.units[0], object.cut, 0);
	for (std::size_t index = 1; index < object.units.size(); ++index)
	{
		CoopBookWriter other;
		CoopItemDetail::WriteUnit(other, object.units[index], object.cut, 0);
		if (other.bytes() != first.bytes()) return false;
	}
	return true;
}

inline void WriteCoopShopSlot(CoopBookWriter& page, const CoopShopSlot& slot, std::size_t maximum = MaximumCoopShopSlotBytes)
{
	const auto write = [&slot](CoopBookWriter& row, bool alike, bool cut) {
		const std::size_t count = slot.object.exists() ? (std::min)(slot.object.units.size(), std::size_t{255}) : 0;
		row.u8(slot.place);
		row.u16(slot.item);
		row.u8(slot.flags);
		row.u32(slot.price);
		row.u8(slot.owner);
		row.i16(slot.pocket);
		row.u32(slot.repairDone);
		row.u8(static_cast<std::uint8_t>(count));
		if (!count) return;
		row.flag(alike);
		CoopItem object;
		object.item = slot.object.item;
		object.flags = slot.object.flags;
		object.mission = slot.object.mission;
		object.cut = cut || slot.object.cut;
		object.units.assign(slot.object.units.begin(), slot.object.units.begin() + static_cast<std::ptrdiff_t>(alike ? 1 : count));
		WriteCoopItem(row, object);
	};
	CoopBookWriter row;
	write(row, AlikeCoopItems(slot.object), false);
	if (row.size() > maximum)
	{
		row.clear();
		write(row, slot.object.units.size() > 1, true);
	}
	page.raw(row.bytes().data(), row.size());
}

// Reads one slot; ask `read` afterwards whether the bytes were enough.
inline bool ReadCoopShopSlot(CoopBookReader& read, CoopShopSlot& slot)
{
	slot = {};
	slot.place = read.u8();
	slot.item = read.u16();
	slot.flags = read.u8();
	slot.price = read.u32();
	slot.owner = read.u8();
	slot.pocket = read.i16();
	slot.repairDone = read.u32();
	slot.count = read.u8();
	if (!read.ok() || !slot.item) return false;
	if (!slot.count) return true;
	const bool alike = read.flag();
	return ReadCoopItem(read, slot.object) && slot.object.item == slot.item &&
		slot.object.units.size() == (alike ? std::size_t{1} : std::size_t{slot.count});
}

inline void WriteCoopShopPage(CoopBookWriter& page, std::uint32_t shop, const std::vector<CoopShopSlot>& slots)
{
	page.u32(shop);
	const std::size_t count = (std::min)(slots.size(), CoopShopSlotsPerPage);
	page.u16(static_cast<std::uint16_t>(count));
	for (std::size_t index = 0; index < count; ++index) WriteCoopShopSlot(page, slots[index]);
}

inline bool ReadCoopShopPage(const std::vector<std::uint8_t>& bytes, CoopShopPage& output)
{
	CoopBookReader read(bytes);
	CoopShopPage page;
	page.shop = read.u32();
	const std::size_t count = read.count(16);
	if (!read.ok() || !page.shop || count > CoopShopSlotsPerPage) return false;
	for (std::size_t index = 0; index < count; ++index)
	{
		CoopShopSlot slot;
		if (!ReadCoopShopSlot(read, slot) || slot.place >= CoopShopSlotsPerPage ||
			(index && slot.place <= page.slots.back().place)) return false;
		page.slots.push_back(std::move(slot));
	}
	if (!read.done()) return false;
	output = std::move(page);
	return true;
}

// The whole stack again out of a slot that told only one of them.
inline CoopItem WholeCoopShopItem(const CoopShopSlot& slot)
{
	CoopItem object = slot.object;
	if (object.units.size() == 1) object.units.resize(slot.count, CoopItemUnit(object.units[0]));
	return object;
}

inline void WriteCoopShopClick(CoopBookWriter& order, const CoopShopClick& click)
{
	order.u32(click.shop);
	order.u8(static_cast<std::uint8_t>(click.place));
	order.u16(click.slot);
	order.flag(click.right);
	order.flag(click.all);
	order.u16(click.item);
}
inline bool ReadCoopShopClick(const std::vector<std::uint8_t>& bytes, CoopShopClick& output)
{
	CoopBookReader read(bytes);
	CoopShopClick click;
	click.shop = read.u32();
	const std::uint8_t place = read.u8();
	click.slot = read.u16();
	click.right = read.flag();
	click.all = read.flag();
	click.item = read.u16();
	if (!read.done() || place > static_cast<std::uint8_t>(CoopShopPlace::PlayersOffer)) return false;
	click.place = static_cast<CoopShopPlace>(place);
	output = click;
	return true;
}

inline void WriteCoopShopPocket(CoopBookWriter& order, const CoopShopPocket& pocket)
{
	order.u32(pocket.shop);
	order.u8(pocket.pocket);
	order.flag(pocket.all);
	order.flag(pocket.offer);
	order.u16(pocket.item);
	order.u8(pocket.object);
}
inline bool ReadCoopShopPocket(const std::vector<std::uint8_t>& bytes, CoopShopPocket& output)
{
	CoopBookReader read(bytes);
	CoopShopPocket pocket;
	pocket.shop = read.u32();
	pocket.pocket = read.u8();
	pocket.all = read.flag();
	pocket.offer = read.flag();
	pocket.item = read.u16();
	pocket.object = read.u8();
	if (!read.done()) return false;
	output = pocket;
	return true;
}

inline void WriteCoopShopThing(CoopBookWriter& order, const CoopShopThing& thing)
{
	order.u32(thing.shop);
	ItemBoxOrder named = thing.order;
	if (thing.hand) named.heldSlot = CoopShopHandSlot;
	for (const std::uint8_t byte : EncodeItemBoxOrder(named)) order.u8(byte);
}
inline bool ReadCoopShopThing(const std::vector<std::uint8_t>& bytes, CoopShopThing& output)
{
	CoopBookReader read(bytes);
	CoopShopThing thing;
	thing.shop = read.u32();
	std::array<std::uint8_t, ItemBoxOrderBytes> order{};
	for (std::uint8_t& byte : order) byte = read.u8();
	if (!read.done()) return false;
	constexpr std::size_t Slot = 1, HeldSlot = 5;
	thing.hand = order[HeldSlot] == CoopShopHandSlot;
	if (thing.hand) order[HeldSlot] = order[Slot] == 0 ? 1 : 0;
	if (!DecodeItemBoxOrder(order, thing.order)) return false;
	output = thing;
	return true;
}

inline void WriteCoopShopMoney(CoopBookWriter& order, const CoopShopMoney& money)
{
	order.u32(money.shop);
	order.u8(money.pocket);
	order.u32(money.amount);
}
inline bool ReadCoopShopMoney(const std::vector<std::uint8_t>& bytes, CoopShopMoney& output)
{
	CoopBookReader read(bytes);
	CoopShopMoney money;
	money.shop = read.u32();
	money.pocket = read.u8();
	money.amount = read.u32();
	if (!read.done() || !money.amount) return false;
	output = money;
	return true;
}
}

#endif
