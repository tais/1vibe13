#include "DedicatedCoopShop.h"

#include "CoopItemRecords.h"
#include "DedicatedCoopConversation.h"
#include "DedicatedCoopSpeech.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"

#include "ai.h"
#include "Arms Dealer Init.h"
#include "Dialogue Control.h"
#include "Font Control.h"
#include "Isometric Utils.h"
#include "LaptopSave.h"
#include "message.h"
#include "Overhead.h"
#include "ShopKeeper Interface.h"
#include "ShopTable.h"
#include "Soldier macros.h"
#include "Soldier Profile Constants.h"
#include "Soldier Profile.h"
#include "SoldierRepository.h"
#include "Town Militia.h"
#include "TacticalActor.h"
#include "TacticalActorStateFlags.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <utility>

using namespace CoopSession;

static_assert(static_cast<int>(CoopShopPlace::Goods) == static_cast<int>(ShopTablePlace::Goods) &&
	static_cast<int>(CoopShopPlace::DealersOffer) == static_cast<int>(ShopTablePlace::DealersOffer) &&
	static_cast<int>(CoopShopPlace::PlayersOffer) == static_cast<int>(ShopTablePlace::PlayersOffer) &&
	MaximumCoopShopBoxes == static_cast<std::size_t>(MAXIMUM_SHOP_TABLE_BOXES) && CoopShopNobody == NO_PROFILE &&
	ARMS_INV_PLAYERS_ITEM_HAS_BEEN_EVALUATED <= 0xFF, "the pages must say what stock's table means");

namespace
{
using Clock = std::chrono::steady_clock;

// How often it is asked whether the customer still stands at the counter, and the pages
// are written although nothing on the table moved: loyalty and opinions change prices too.
constexpr auto LookAgain = std::chrono::milliseconds(250);
constexpr auto WriteAgain = std::chrono::milliseconds(1000);
// Somebody who only just spoke to the dealer is who trades.
constexpr auto TalkCounts = std::chrono::seconds(60);
// A goodbye takes its turn behind whatever else is being said. The player does not wait longer.
constexpr auto GoodbyeTakes = std::chrono::seconds(12);
// So long a save waits for what lies on the table, and so long after its last try it counts
// as another one.
constexpr auto SaveWaits = std::chrono::seconds(60), SaveForgotten = std::chrono::seconds(10);

struct Shop
{
	std::uint32_t number = 0; // 0: closed
	INT8 dealer = -1;
	SoldierID trader = NOBODY; // a merchant without a profile
	TacticalEntityId traderId{}, customer{};
	PeerIdentity player{};
	bool inReach = false, friendly = false;
	INT32 grid = NOWHERE;
	INT8 level = 0;
	Clock::time_point looked{}, goodbye{};
	Clock::time_point saveWaits{}, saveAsked{}; // since when a save waits for this table, and its last try
	std::uint32_t deals = 0, noRoom = 0;
	std::uint32_t question = 0;
	std::uint8_t asks = 0;
	std::uint32_t amount = 0;
	UINT32 asked = 0; // the table's revision when the question came up
	// What the pages were last written from.
	UINT32 written = 0;
	TacticalEntityId writtenFor{};
	Clock::time_point writtenAt{};
	std::uint16_t goods = 0;
};
Shop shop;
std::uint32_t lastShop = 0, lastQuestion = 0;

// Who spoke to whom last: the talk panel is closed before its shop opens.
struct Talk
{
	TacticalEntityId merc{};
	std::uint8_t person = NO_PROFILE;
	Clock::time_point at{};
};
Talk talk;

TacticalActor* InSector(const TacticalEntityId& id) noexcept
{
	TacticalActor* const actor = ResolveJa2TacticalEntity(id);
	return actor && actor->roster().active() && actor->roster().inSector() && actor->vitals().health() >= OKLIFE &&
		!TileIsOutOfBounds(actor->position().gridNo()) ? actor : nullptr;
}

bool Friendly(const TacticalActor& trader) noexcept
{
	return trader.aiBehavior().neutral() || trader.roster().side() == gbPlayerNum;
}

const wchar_t* NameOf(TacticalActor& trader)
{
	return trader.identity().profile() != NO_PROFILE ? gMercProfiles[trader.identity().profile()].zNickname : trader.GetName();
}

// Stock has one table, so another dealer in the sector has to wait for it as well.
void SayBusy(TacticalActor* trader)
{
	const wchar_t* const name = trader ? NameOf(*trader) : nullptr;
	const bool theirs = trader && GetJa2TacticalEntityId(*trader) == shop.traderId;
	ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"%s %s", name && *name ? name : L"The dealer",
		theirs ? L"is busy with another customer." : L"trades with you when the other trade in this sector is over.");
}

// Stock keeps the whole sector waiting while somebody trades. Here only the dealer waits.
void HoldStill(TacticalActor& trader)
{
	if (trader.roster().team() == OUR_TEAM) return;
	trader.aiPlanning().nextAction() = AI_ACTION_WAIT;
	trader.aiPlanning().nextActionData() = 2000;
	if (trader.aiPlanning().action() != AI_ACTION_PENDING_ACTION) CancelAIAction(&trader, TRUE);
}

// Who is meant: whoever spoke to this dealer, else the nearest merc who can trade there.
TacticalActor* CustomerFor(INT8 dealer, SoldierID traderId, TacticalActor& trader)
{
	const auto suits = [&](TacticalActor* merc) {
		return merc && merc->roster().team() == OUR_TEAM && CanTradeAtShopTable(*merc, dealer, traderId);
	};
	const auto current = CurrentDedicatedCoopConversation();
	const bool talking = current.conversation && !current.npcSource && current.npcProfile == trader.identity().profile();
	for (const TacticalEntityId& id : {talking ? current.merc : TacticalEntityId{},
		DedicatedCoopTalkRequester(GetJa2TacticalEntityId(trader)),
		talk.person != NO_PROFILE && talk.person == trader.identity().profile() && Clock::now() - talk.at < TalkCounts
			? talk.merc : TacticalEntityId{}})
		if (TacticalActor* const merc = id.valid() ? InSector(id) : nullptr; suits(merc)) return merc;
	TacticalActor* nearest = nullptr;
	INT32 distance = 0;
	for (SoldierID id = gTacticalStatus.Team[OUR_TEAM].bFirstID; id <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++id)
	{
		TacticalActor* const merc = GetJa2SoldierRepository().resolve(id.i);
		if (!suits(merc)) continue;
		const INT32 away = PythSpacesAway(merc->position().gridNo(), trader.position().gridNo());
		if (!nearest || away < distance) { nearest = merc; distance = away; }
	}
	return nearest;
}

bool Open(INT8 dealer, SoldierID traderId, TacticalActor* customer)
{
	TacticalActor* const trader = FindShopTableTrader(dealer, traderId);
	if (!trader)
	{
		std::printf("[dedicated] shop %d not opened: the dealer is not here\n", int(dealer));
		return false;
	}
	if (IsJa2TacticalCombatActive()) { SayShopTableRefusal(ShopTableRefusal::Combat); return false; }
	if (trader->vitals().health() < OKLIFE || trader->collapseState().tactical())
	{
		SayShopTableRefusal(ShopTableRefusal::NoState);
		return false;
	}
	if (!customer) customer = CustomerFor(dealer, traderId, *trader);
	if (!customer) { SayShopTableRefusal(ShopTableRefusal::Unwilling); return false; }
	if (!OpenShopTable(dealer, traderId, *customer)) return false;

	shop = {};
	shop.number = ++lastShop ? lastShop : ++lastShop;
	shop.dealer = dealer;
	shop.trader = traderId;
	shop.traderId = GetJa2TacticalEntityId(*trader);
	shop.customer = GetJa2TacticalEntityId(*customer);
	shop.inReach = CanTradeAtShopTable(*customer, dealer, traderId);
	shop.friendly = Friendly(*trader);
	shop.grid = customer->position().gridNo();
	shop.level = customer->position().level();
	HoldStill(*trader);
	// What a merc says to somebody without a name (EnterShopKeeperInterfaceScreen_NonNPC).
	if (traderId != NOBODY) AdditionalTacticalCharacterDialogue_CallsLua(customer, ADE_MERCHANT_CHAT, UINT32(dealer));
	std::printf("[dedicated] shop %u opened: dealer=%d customer=%u\n", unsigned(shop.number), int(dealer),
		unsigned(customer->identity().id().i));
	std::fflush(stdout);
	return true;
}

void Opens(INT8 dealer, UINT16 traderId)
{
	if (shop.number)
	{
		// Stock's own scripts may ask twice for the shop that is open.
		if (shop.dealer != dealer || shop.trader.i != traderId) SayBusy(FindShopTableTrader(dealer, traderId));
		return;
	}
	(void)Open(dealer, traderId, nullptr);
}

void Asks(ShopTableQuestion question, UINT32 amount)
{
	shop.question = ++lastQuestion ? lastQuestion : ++lastQuestion;
	shop.asks = static_cast<std::uint8_t>(question);
	shop.amount = amount;
}

void Gets(TacticalActor& giver, TacticalActor& trader, OBJECTTYPE& gift)
{
	const INT8 dealer = GetArmsDealerIDFromMercID(trader.identity().profile());
	if (!shop.number) { if (!Open(dealer, NOBODY, &giver)) return; }
	else if (shop.dealer != dealer || shop.customer != GetJa2TacticalEntityId(giver)) { SayBusy(&trader); return; }
	(void)OfferToShopTable(giver, gift);
}

const ShopTableHost Host{&Opens, &Asks, &Gets};

// Why the shop cannot stay open, for the log and, where they cannot see it, for the players.
struct End
{
	const char* why = nullptr;
	const wchar_t* words = nullptr;
};
End Ends(const std::vector<CoopBookView>& players, bool sectorStays)
{
	if (!sectorStays) return {"the sector is left"};
	const TacticalActor* const trader = InSector(shop.traderId);
	if (!trader) return {"the dealer is gone", L"The dealer cannot trade any more. Everything on the table is back with your mercs."};
	if (shop.friendly && !Friendly(*trader))
		return {"the dealer has turned against the players", L"The dealer does not trade with you any more. Everything on the table is back with your mercs."};
	if (IsJa2TacticalCombatActive()) return {"a fight began", L"A fight ends the trade. Everything on the table is back with your mercs."};
	TacticalActor* const customer = InSector(shop.customer);
	if (!customer) return {"the customer is gone", L"The customer is down, and the trade is over."};
	const auto player = std::find_if(players.begin(), players.end(), [](const CoopBookView& view) {
		return view.tactical && view.controls(shop.customer) && (IsZero(shop.player) || view.player == shop.player);
	});
	if (player == players.end()) return {"the customer's player is gone"};
	shop.player = player->player;
	if (ShopTableLeaving())
	{
		if (shop.goodbye == Clock::time_point{}) shop.goodbye = Clock::now();
		else if (Clock::now() - shop.goodbye > GoodbyeTakes) return {"a long goodbye"};
	}
	if (Clock::now() - shop.looked < LookAgain) return {};
	shop.looked = Clock::now();
	shop.grid = customer->position().gridNo();
	shop.level = customer->position().level();
	const bool inReach = CanTradeAtShopTable(*customer, shop.dealer, shop.trader);
	// A player may look at another merc of theirs, who stands too far away to trade.
	if (shop.inReach && !inReach)
		return {"the customer walked away", L"The customer walked away from the dealer. Everything on the table is back with your mercs."};
	shop.inReach = inReach;
	return {};
}

CoopShopSlot SlotOf(std::size_t place, const INVENTORY_IN_SLOT& from, std::uint32_t price)
{
	CoopShopSlot slot;
	slot.place = static_cast<std::uint8_t>(place % CoopShopSlotsPerPage);
	slot.item = static_cast<std::uint16_t>(from.sItemIndex);
	slot.flags = static_cast<std::uint8_t>(from.uiFlags);
	slot.price = price;
	slot.owner = from.ubIdOfMercWhoOwnsTheItem;
	slot.pocket = from.bSlotIdInOtherLocation;
	slot.repairDone = from.uiRepairDoneTime;
	if (from.ItemObject.exists()) slot.object = CaptureCoopItem(from.ItemObject);
	return slot;
}

// `lies(slot)` null: an empty box.
template <class Lies, class Price>
void WriteSlots(CoopBookPublisher& book, std::uint8_t first, std::size_t slots, std::size_t pages, Lies&& lies, Price&& price)
{
	std::vector<CoopShopSlot> page;
	for (std::size_t number = 0; number < pages; ++number)
	{
		page.clear();
		const std::size_t from = number * CoopShopSlotsPerPage;
		for (std::size_t slot = from; slot < slots && slot < from + CoopShopSlotsPerPage; ++slot)
			if (const INVENTORY_IN_SLOT* const lying = lies(slot)) page.push_back(SlotOf(slot, *lying, price(slot)));
		CoopBookWriter bytes;
		if (!page.empty()) WriteCoopShopPage(bytes, shop.number, page);
		(void)book.write(CoopBookChapter::Shop, static_cast<std::uint8_t>(first + number), bytes.bytes());
	}
}

constexpr std::size_t PagesFor(std::size_t slots) { return (slots + CoopShopSlotsPerPage - 1) / CoopShopSlotsPerPage; }

void WriteTable(TacticalActor& customer, CoopBookPublisher& book)
{
	const UINT32 revision = ShopTableRevision();
	if (shop.written == revision && shop.writtenFor == shop.customer && Clock::now() - shop.writtenAt < WriteAgain &&
		book.revision(CoopBookChapter::Shop, CoopShopStatePage)) return;
	std::vector<UINT32> goodsPrices, offerPrices;
	PriceShopTable(customer, goodsPrices, offerPrices);
	const auto& goods = ShopTableGoods();
	const std::size_t count = (std::min)(goods.size(), MaximumCoopShopGoods);
	int dealersBoxes = 0, playersBoxes = 0;
	const INVENTORY_IN_SLOT* const dealers = ShopTableDealersOffer(dealersBoxes);
	const INVENTORY_IN_SLOT* const players = ShopTablePlayersOffer(playersBoxes);
	const auto active = [](const INVENTORY_IN_SLOT& slot) { return slot.fActive && slot.sItemIndex > 0 ? &slot : nullptr; };

	const INVENTORY_IN_SLOT* const held = ShopTableHand();
	WriteSlots(book, CoopShopHandPage, held ? 1 : 0, 1, [&](std::size_t) { return held; },
		[&](std::size_t) { return held->uiItemPrice; });
	WriteSlots(book, CoopShopDealersOfferPages, dealersBoxes, PagesFor(MaximumCoopShopBoxes),
		[&](std::size_t slot) { return active(dealers[slot]); }, [&](std::size_t slot) { return offerPrices[slot]; });
	WriteSlots(book, CoopShopPlayersOfferPages, playersBoxes, PagesFor(MaximumCoopShopBoxes),
		[&](std::size_t slot) { return active(players[slot]); }, [&](std::size_t slot) { return players[slot].uiItemPrice; });
	WriteSlots(book, CoopShopGoodsPages, count, PagesFor(count),
		[&](std::size_t slot) { return goods[slot].sItemIndex > 0 ? &goods[slot] : nullptr; },
		[&](std::size_t slot) { return goodsPrices[slot]; });
	book.truncate(CoopBookChapter::Shop, static_cast<unsigned>(CoopShopGoodsPages + PagesFor(count)));
	shop.goods = static_cast<std::uint16_t>(count);
	shop.written = revision;
	shop.writtenFor = shop.customer;
	shop.writtenAt = Clock::now();
}

// Everybody the players see whose row in the talk panel is stock's word for a shop.
std::vector<CoopShopKeeper> KeepersHere()
{
	std::vector<CoopShopKeeper> keepers;
	const auto& team = gTacticalStatus.Team[CIV_TEAM];
	for (SoldierID id = team.bFirstID; id <= team.bLastID && keepers.size() < MaximumCoopShopKeepers; ++id)
	{
		const TacticalActor* const person = GetJa2SoldierRepository().resolve(id.i);
		if (!person || !person->roster().active() || !person->roster().inSector() || person->awareness().visibility() < 0) continue;
		const UINT8 profile = person->identity().profile();
		if (profile != NO_PROFILE && IsMercADealer(profile))
			keepers.push_back({GetJa2TacticalEntityId(*person), GetTypeOfArmsDealer(static_cast<UINT8>(GetArmsDealerIDFromMercID(profile)))});
	}
	return keepers;
}

CoopBookAnswer Said(bool worked) { return MakeCoopBookAnswer(worked ? CoopBookOutcome::Applied : CoopBookOutcome::Refused); }

// The merc who trades, when the order is for the shop that is open and comes from its
// player. Else null, and what the player hears.
TacticalActor* Customer(const CoopBookView& view, std::uint32_t number, CoopBookAnswer& answer)
{
	if (!shop.number || shop.number != number || shop.player != view.player)
	{
		answer = MakeCoopBookAnswer(CoopBookOutcome::Stale);
		return nullptr;
	}
	TacticalActor* const customer = view.tactical && view.controls(shop.customer) ? InSector(shop.customer) : nullptr;
	if (!customer) answer = MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	return customer;
}

// What lies in a slot now, 0 for nothing.
std::uint16_t ItemAt(CoopShopPlace place, std::uint16_t slot)
{
	int boxes = 0;
	const INVENTORY_IN_SLOT* area = nullptr;
	if (place == CoopShopPlace::Goods) { area = ShopTableGoods().data(); boxes = static_cast<int>(ShopTableGoods().size()); }
	else area = place == CoopShopPlace::DealersOffer ? ShopTableDealersOffer(boxes) : ShopTablePlayersOffer(boxes);
	if (slot >= boxes || area[slot].sItemIndex <= 0 || (place != CoopShopPlace::Goods && !area[slot].fActive)) return 0;
	return static_cast<std::uint16_t>(area[slot].sItemIndex);
}

// An order that names nothing but its shop.
template <class Run>
CoopBookAnswer ForShop(const CoopBookView& view, const CoopBookOrder& order, Run&& run)
{
	CoopBookReader read(order.bytes);
	const std::uint32_t number = read.u32();
	if (!read.done()) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	CoopBookAnswer answer;
	TacticalActor* const customer = Customer(view, number, answer);
	return customer ? run(*customer) : answer;
}

// A deal clears or changes what lies there; a question, or a dealer who wants more, does not.
std::vector<std::pair<std::uint32_t, std::uint16_t>> OnTheTable()
{
	std::vector<std::pair<std::uint32_t, std::uint16_t>> things;
	for (const CoopShopPlace place : {CoopShopPlace::DealersOffer, CoopShopPlace::PlayersOffer})
		for (std::uint16_t slot = 0; slot < MaximumCoopShopBoxes; ++slot)
			if (const std::uint16_t item = ItemAt(place, slot))
			{
				int boxes = 0;
				const INVENTORY_IN_SLOT* const area =
					place == CoopShopPlace::DealersOffer ? ShopTableDealersOffer(boxes) : ShopTablePlayersOffer(boxes);
				things.emplace_back((static_cast<std::uint32_t>(place) << 24) | (slot << 8) |
					(area[slot].uiFlags & ARMS_INV_JUST_PURCHASED), item);
			}
	return things;
}
}

void HostDedicatedCoopShops() noexcept
{
	BindShopTableHost(&Host);
}

void UnhostDedicatedCoopShops() noexcept
{
	EndDedicatedCoopShop("the server stops");
	if (gpShopTableHost == &Host) BindShopTableHost(nullptr);
	talk = {};
}

bool DedicatedCoopShopOpen() noexcept { return shop.number != 0; }

bool DedicatedCoopShopIsFor(const PeerIdentity& player) noexcept
{
	return shop.number && !IsZero(player) && shop.player == player;
}

bool DedicatedCoopShopKeeps(const TacticalEntityId& person) noexcept
{
	return shop.number && person.valid() && shop.traderId == person;
}

void EndDedicatedCoopShop(const char* why) noexcept
{
	if (!shop.number) return;
	const std::uint32_t number = shop.number;
	TacticalActor* const customer = ResolveJa2TacticalEntity(shop.customer);
	const INT32 grid = shop.grid;
	const INT8 level = shop.level;
	shop = {};
	CloseShopTable(customer, grid, level);
	std::printf("[dedicated] shop %u closed: %s\n", unsigned(number), why ? why : "over");
	std::fflush(stdout);
}

void ServeDedicatedCoopShop(const std::vector<CoopBookView>& players, bool sectorStays)
{
	const auto current = CurrentDedicatedCoopConversation();
	if (current.conversation && !current.npcSource) talk = {current.merc, current.npcProfile, Clock::now()};
	if (!shop.number) return;
	const auto looked = shop.looked;
	if (const End end = Ends(players, sectorStays); end.why)
	{
		EndDedicatedCoopShop(end.why);
		if (end.words) ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"%s", end.words);
		return;
	}
	TacticalActor* const customer = InSector(shop.customer);
	if (TacticalActor* const trader = InSector(shop.traderId); trader && shop.looked != looked) HoldStill(*trader);
	if (!customer || !ServeShopTable(*customer)) { EndDedicatedCoopShop("goodbye"); return; }
	if (TakeShopTableNoRoom()) ++shop.noRoom;
	if (!ShopTableWaitsForAnswer()) shop.question = 0;
}

bool DedicatedCoopShopLetsSave(Clock::time_point now) noexcept
{
	if (!shop.number || !ShopTableHoldsThings()) return true;
	// A save tries at least once a second as long as it waits: before that it was another one.
	if (shop.saveWaits == Clock::time_point{} || now - shop.saveAsked > SaveForgotten) shop.saveWaits = now;
	shop.saveAsked = now;
	if (now - shop.saveWaits < SaveWaits) return false;
	EndDedicatedCoopShop("the campaign is saved");
	ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE,
		L"The game has to be saved, and the trade ends for it. Everything on the table is back with your mercs.");
	return false;
}

void WriteDedicatedCoopShop(const CoopBookView& view, CoopBookPublisher& book)
{
	CoopShopState state;
	TacticalActor* const customer = shop.number && view.tactical ? InSector(shop.customer) : nullptr;
	if (customer && !IsZero(shop.player))
	{
		state.shop = shop.number;
		state.dealer = static_cast<std::uint8_t>(shop.dealer);
		state.trader = shop.traderId;
		state.customer = shop.customer;
		state.mine = shop.player == view.player;
	}
	if (state.mine)
	{
		WriteTable(*customer, book);
		state.table = shop.written;
		state.leaving = ShopTableLeaving();
		state.handFromDealer = ShopTableHandFromDealer();
		state.inReach = shop.inReach;
		const UINT8 keeper = armsDealerInfo[shop.dealer].ubShopKeeperID;
		if (keeper != NO_PROFILE)
		{
			state.face = DedicatedCoopFaceOf(keeper);
			state.name = gMercProfiles[keeper].zNickname;
		}
		state.dealersCash = gArmsDealerStatus[shop.dealer].uiArmsDealersCash;
		state.money = LaptopSaveInfo.iCurrentBalance;
		state.intel = static_cast<std::int32_t>(GetIntel());
		state.deals = shop.deals;
		state.noRoom = shop.noRoom;
		state.question = shop.question;
		state.asks = shop.asks;
		state.amount = shop.amount;
		state.goods = shop.goods;
		int dealersBoxes = 0, playersBoxes = 0;
		(void)ShopTableDealersOffer(dealersBoxes);
		(void)ShopTablePlayersOffer(playersBoxes);
		state.dealersBoxes = static_cast<std::uint8_t>(dealersBoxes);
		state.playersBoxes = static_cast<std::uint8_t>(playersBoxes);
	}
	else
	{
		book.truncate(CoopBookChapter::Shop, CoopShopHandPage);
		// Their player may be back in the next moment, and the table did not change for that.
		if (shop.player == view.player) shop.written = 0;
	}
	CoopBookWriter dealers;
	if (view.tactical)
		if (const std::vector<CoopShopKeeper> keepers = KeepersHere(); !keepers.empty()) WriteCoopShopKeepers(dealers, keepers);
	(void)book.write(CoopBookChapter::Shop, CoopShopKeepersPage, dealers.bytes());
	CoopBookWriter page;
	WriteCoopShopState(page, state);
	(void)book.write(CoopBookChapter::Shop, CoopShopStatePage, page.bytes());
}

CoopBookAnswer SizeDedicatedCoopShop(const CoopBookView& view, const CoopBookOrder& order)
{
	CoopBookReader read(order.bytes);
	const std::uint32_t number = read.u32();
	const std::uint8_t dealers = read.u8(), players = read.u8();
	if (!read.done() || !dealers || !players) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	CoopBookAnswer answer;
	if (!Customer(view, number, answer)) return answer;
	SetShopTableBoxes(dealers, players);
	return Said(true);
}

CoopBookAnswer ClickDedicatedCoopShop(const CoopBookView& view, const CoopBookOrder& order)
{
	CoopShopClick click;
	if (!ReadCoopShopClick(order.bytes, click)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	CoopBookAnswer answer;
	TacticalActor* const customer = Customer(view, click.shop, answer);
	if (!customer) return answer;
	if (ItemAt(click.place, click.slot) != click.item) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
	return Said(ClickShopTable(*customer, static_cast<ShopTablePlace>(click.place), click.slot, click.right, click.all));
}

CoopBookAnswer TakeForDedicatedCoopShop(const CoopBookView& view, const CoopBookOrder& order)
{
	CoopShopPocket pocket;
	if (!ReadCoopShopPocket(order.bytes, pocket)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	CoopBookAnswer answer;
	TacticalActor* const customer = Customer(view, pocket.shop, answer);
	if (!customer) return answer;
	if (pocket.pocket >= customer->inventory().size() || !customer->inventory()[pocket.pocket].exists() ||
		customer->inventory()[pocket.pocket].usItem != pocket.item) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
	return Said(TakeFromShopPocket(*customer, pocket.pocket, pocket.all, pocket.offer, pocket.object));
}

CoopBookAnswer PutFromDedicatedCoopShop(const CoopBookView& view, const CoopBookOrder& order)
{
	CoopShopPocket pocket;
	if (!ReadCoopShopPocket(order.bytes, pocket)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	CoopBookAnswer answer;
	TacticalActor* const customer = Customer(view, pocket.shop, answer);
	if (!customer) return answer;
	const INVENTORY_IN_SLOT* const held = ShopTableHand();
	if (!held || held->sItemIndex != pocket.item) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
	return Said(PutIntoShopPocket(*customer, pocket.pocket));
}

CoopBookAnswer DealAtDedicatedCoopShop(const CoopBookView& view, const CoopBookOrder& order)
{
	CoopBookReader read(order.bytes);
	const std::uint32_t number = read.u32(), table = read.u32();
	if (!read.done()) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	CoopBookAnswer answer;
	TacticalActor* const customer = Customer(view, number, answer);
	if (!customer) return answer;
	// The offers are what the player agreed to: not when something came or went since.
	LookAtShopTable(*customer);
	if (table != ShopTableRevision()) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
	const auto before = OnTheTable();
	const bool worked = DealAtShopTable(*customer);
	shop.asked = ShopTableRevision();
	if (worked && OnTheTable() != before) ++shop.deals;
	return Said(worked);
}

CoopBookAnswer AnswerDedicatedCoopShop(const CoopBookView& view, const CoopBookOrder& order)
{
	CoopBookReader read(order.bytes);
	const std::uint32_t number = read.u32(), question = read.u32();
	const bool yes = read.flag();
	if (!read.done()) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	CoopBookAnswer answer;
	TacticalActor* const customer = Customer(view, number, answer);
	if (!customer) return answer;
	if (!question || question != shop.question || !ShopTableWaitsForAnswer()) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
	shop.question = 0;
	const auto asks = static_cast<ShopTableQuestion>(shop.asks);
	LookAtShopTable(*customer);
	// The amount was for what lay there then.
	if (yes && shop.asked != ShopTableRevision() && asks != ShopTableQuestion::TooPoor)
	{
		(void)AnswerShopTable(*customer, asks, false, shop.amount);
		return MakeCoopBookAnswer(CoopBookOutcome::Stale);
	}
	const auto before = OnTheTable();
	const bool worked = AnswerShopTable(*customer, asks, yes, shop.amount);
	shop.asked = ShopTableRevision();
	if (OnTheTable() != before) ++shop.deals;
	return worked ? Said(true) : MakeCoopBookAnswer(CoopBookOutcome::Stale);
}

CoopBookAnswer QuietDedicatedCoopShop(const CoopBookView& view, const CoopBookOrder& order)
{
	return ForShop(view, order, [](TacticalActor&) { QuietShopTable(); return Said(true); });
}

CoopBookAnswer LeaveDedicatedCoopShop(const CoopBookView& view, const CoopBookOrder& order)
{
	return ForShop(view, order, [](TacticalActor& customer) { LeaveShopTable(customer); return Said(true); });
}

CoopBookAnswer ChangeDedicatedCoopShopCustomer(const CoopBookView& view, const CoopBookOrder& order)
{
	CoopBookReader read(order.bytes);
	const std::uint32_t number = read.u32();
	TacticalEntityId id;
	id.slot = read.u16();
	id.incarnation = read.u32();
	if (!read.done()) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	CoopBookAnswer answer;
	if (!Customer(view, number, answer)) return answer;
	TacticalActor* const next = view.controls(id) ? InSector(id) : nullptr;
	// Stock's keys pass over whoever has no merc panel to trade out of.
	if (!next || (next->status().flags() & SOLDIER_VEHICLE) || AM_AN_EPC(next) || AM_A_ROBOT(next)) return Said(false);
	shop.customer = id;
	shop.inReach = false;
	shop.looked = {};
	return Said(true);
}

CoopBookAnswer DepositAtDedicatedCoopShop(const CoopBookView& view, const CoopBookOrder& order)
{
	return ForShop(view, order, [](TacticalActor& customer) { return Said(DepositShopMoney(customer)); });
}

CoopBookAnswer ChangeAtDedicatedCoopShop(const CoopBookView& view, const CoopBookOrder& order)
{
	CoopShopThing thing;
	if (!ReadCoopShopThing(order.bytes, thing)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	CoopBookAnswer answer;
	TacticalActor* const customer = Customer(view, thing.shop, answer);
	if (!customer) return answer;
	// Stock keeps silent about most of these; the box stays as it is, and the player is told why.
	switch (ChangeShopPocket(*customer, thing.order, thing.hand))
	{
		case DedicatedCoopItemAnswer::Ready: return Said(true);
		case DedicatedCoopItemAnswer::NotNow: return MakeCoopBookAnswer(CoopBookOutcome::Stale);
		case DedicatedCoopItemAnswer::NoRoom:
			return MakeCoopBookAnswer(CoopBookOutcome::Refused, L"There is no pocket left to do that with.");
		case DedicatedCoopItemAnswer::TooFewPoints: return MakeCoopBookAnswer(CoopBookOutcome::Refused, L"The merc is too tired for that.");
		default: break;
	}
	return MakeCoopBookAnswer(CoopBookOutcome::Refused, thing.order.act == ItemBoxAct::Detach
		? L"Nobody takes the detonator off a set bomb in a shop." : L"These two do not go together.");
}

CoopBookAnswer TakeMoneyAtDedicatedCoopShop(const CoopBookView& view, const CoopBookOrder& order)
{
	CoopShopMoney money;
	if (!ReadCoopShopMoney(order.bytes, money)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	CoopBookAnswer answer;
	TacticalActor* const customer = Customer(view, money.shop, answer);
	if (!customer) return answer;
	const bool account = money.pocket == CoopShopAccount;
	if (TakeShopMoney(*customer, account ? NoItemBoxSlot : money.pocket, money.amount)) return Said(true);
	// The other player may have spent it while the box was open.
	return account && LaptopSaveInfo.iCurrentBalance < static_cast<std::int64_t>(money.amount)
		? MakeCoopBookAnswer(CoopBookOutcome::Refused, L"There is not so much money in the account any more.")
		: MakeCoopBookAnswer(CoopBookOutcome::Refused, L"So much money cannot be held at once.");
}

CoopBookAnswer TidyAtDedicatedCoopShop(const CoopBookView& view, const CoopBookOrder& order)
{
	CoopShopPocket pocket;
	if (!ReadCoopShopPocket(order.bytes, pocket)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	CoopBookAnswer answer;
	TacticalActor* const customer = Customer(view, pocket.shop, answer);
	if (!customer) return answer;
	if (pocket.pocket >= customer->inventory().size() || !customer->inventory()[pocket.pocket].exists() ||
		customer->inventory()[pocket.pocket].usItem != pocket.item) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
	return Said(TidyShopPocket(*customer, pocket.pocket));
}
