#include "CoopShop.h"

#include <cstdio>
#include <vector>

using namespace CoopSession;
namespace
{
int failures = 0;
void Check(int line, bool passed, const char* what)
{
	if (passed) return;
	++failures;
	std::printf("FAIL %d: %s\n", line, what);
}
#define CHECK(...) Check(__LINE__, __VA_ARGS__)

using Bytes = std::vector<std::uint8_t>;

CoopItemUnit Gun(std::int16_t status)
{
	CoopItemUnit unit;
	unit.kind = CoopItemKind::Gun;
	unit.status = status;
	unit.rounds = 15;
	unit.ammoItem = 71;
	unit.attachments.resize(2);
	unit.attachments[1].item = 208;
	unit.attachments[1].units.resize(1);
	unit.attachments[1].units[0].status = 90;
	return unit;
}

CoopShopSlot Slot(std::uint8_t place, std::uint16_t item, std::size_t count, bool alike = true)
{
	CoopShopSlot slot;
	slot.place = place;
	slot.item = item;
	slot.flags = 0x85;
	slot.price = 1200u + place;
	slot.owner = 34;
	slot.pocket = 5;
	slot.repairDone = 98765;
	slot.count = static_cast<std::uint8_t>(count);
	if (!count) return slot;
	slot.object.item = item;
	slot.object.units.assign(count, Gun(77));
	if (!alike) slot.object.units.back().status = 3;
	return slot;
}

Bytes Page(const std::vector<CoopShopSlot>& slots, std::uint32_t shop = 9)
{
	CoopBookWriter page;
	WriteCoopShopPage(page, shop, slots);
	return page.bytes();
}

bool Same(const CoopShopSlot& left, const CoopShopSlot& right)
{
	return left.place == right.place && left.item == right.item && left.flags == right.flags && left.price == right.price &&
		left.owner == right.owner && left.pocket == right.pocket && left.repairDone == right.repairDone && left.count == right.count &&
		SameCoopItem(WholeCoopShopItem(left), WholeCoopShopItem(right));
}

// Whatever a page is cut off at, or has behind it, is no page and changes nothing.
template <class Value, class Read>
bool OnlyWhole(const Bytes& bytes, const Value& before, const Read& read)
{
	Value kept = before;
	for (std::size_t length = 0; length < bytes.size(); ++length)
		if (read({bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(length)}, kept)) return false;
	Bytes longer = bytes;
	longer.push_back(0);
	return !read(longer, kept);
}

void State()
{
	CoopShopState state;
	state.shop = 7; state.dealer = 12; state.trader = {40, 3}; state.customer = {2, 11};
	state.mine = true; state.table = 41; state.leaving = true; state.handFromDealer = true; state.inReach = true;
	state.face.family = 1; state.face.index = 91; state.face.blinkEvery = 3000; state.face.expressionEvery = 2500;
	state.face.bigSpots = {31, 22, 33, 44};
	state.name = L"Tony";
	state.dealersCash = 15000; state.money = -250; state.intel = 12; state.deals = 3; state.noRoom = 4;
	state.question = 5; state.asks = 8; state.amount = 900; state.goods = 77; state.dealersBoxes = 12; state.playersBoxes = 120;
	CoopBookWriter page;
	WriteCoopShopState(page, state);
	CoopShopState read;
	CHECK(ReadCoopShopState(page.bytes(), read) && read.shop == 7 && read.dealer == 12 && read.trader == state.trader &&
		read.customer == state.customer && read.mine && read.table == 41 && read.leaving && read.handFromDealer && read.inReach && read.dealersCash == 15000 &&
		read.money == -250 && read.intel == 12 && read.deals == 3 && read.noRoom == 4 && read.question == 5 && read.asks == 8 &&
		read.amount == 900 && read.goods == 77 && read.dealersBoxes == 12 && read.playersBoxes == 120,
		"the state of a shop comes out as it went in");
	CHECK(read.face == state.face && read.name == L"Tony", "and so do the dealer's face and name");
	CHECK(OnlyWhole(page.bytes(), state, ReadCoopShopState), "a state that breaks off is none");

	CoopShopState faceless = state;
	faceless.face = {};
	faceless.name.clear();
	CoopBookWriter nameless;
	WriteCoopShopState(nameless, faceless);
	CHECK(ReadCoopShopState(nameless.bytes(), read) && !read.face.family && read.name.empty() && read.playersBoxes == 120,
		"a trader without a face has a shop all the same");

	state.mine = false;
	CoopBookWriter other;
	WriteCoopShopState(other, state);
	CHECK(ReadCoopShopState(other.bytes(), read) && !read.mine && read.customer == state.customer && !read.dealersCash && read.name.empty() &&
		!read.money && !read.question && !read.goods, "the other player only learns who trades with whom");
	CoopBookWriter closed;
	WriteCoopShopState(closed, {});
	CHECK(closed.size() == 4 && ReadCoopShopState(closed.bytes(), read) && !read.shop, "no shop is a page too");

	state.mine = true;
	state.playersBoxes = 121;
	CoopBookWriter large;
	WriteCoopShopState(large, state);
	CHECK(!ReadCoopShopState(large.bytes(), read), "no offer has more boxes than stock can count");
	state.playersBoxes = 1;
	state.customer = {};
	CoopBookWriter nobody;
	WriteCoopShopState(nobody, state);
	CHECK(!ReadCoopShopState(nobody.bytes(), read), "somebody trades");
}

void Slots()
{
	const std::vector<CoopShopSlot> slots{Slot(0, 5, 1), Slot(3, 6, 200), Slot(4, 7, 3, false), Slot(31, 8, 0)};
	const Bytes bytes = Page(slots);
	CoopShopPage page;
	CHECK(ReadCoopShopPage(bytes, page) && page.shop == 9 && page.slots.size() == 4, "a page of slots comes out");
	bool same = page.slots.size() == slots.size();
	for (std::size_t index = 0; same && index < slots.size(); ++index) same = Same(slots[index], page.slots[index]);
	CHECK(same, "every slot comes out as it went in");
	CHECK(page.slots.size() == 4 && page.slots[1].object.units.size() == 1 && page.slots[2].object.units.size() == 3,
		"a stack of the same thing is told once, a mixed one is told in full");
	CHECK(page.slots.size() == 4 && WholeCoopShopItem(page.slots[1]).units.size() == 200, "and is the whole stack again");
	CHECK(OnlyWhole(bytes, page, ReadCoopShopPage), "a page that breaks off is none");

	// The fullest page there can be: every slot with a stack of 255 different things.
	std::vector<CoopShopSlot> full;
	for (std::uint8_t place = 0; place < CoopShopSlotsPerPage; ++place) full.push_back(Slot(place, 9, 255, false));
	const Bytes fullest = Page(full);
	CHECK(fullest.size() <= MaximumCoopBookPageBytes, "a page always fits into the book");
	CHECK(ReadCoopShopPage(fullest, page) && page.slots.size() == CoopShopSlotsPerPage && page.slots[31].object.cut &&
		page.slots[31].count == 255 && WholeCoopShopItem(page.slots[31]).units.size() == 255,
		"too much for a slot is cut short, and the number stays right");

	CHECK(!ReadCoopShopPage(Page({Slot(3, 5, 1), Slot(3, 6, 1)}), page), "no slot comes twice");
	CHECK(!ReadCoopShopPage(Page({Slot(32, 5, 1)}), page), "no slot lies outside its page");
	CHECK(!ReadCoopShopPage(Page({Slot(0, 0, 0)}), page), "a slot holds something");
	CHECK(!ReadCoopShopPage(Page({Slot(0, 5, 1)}, 0), page), "a page belongs to a shop");
	CoopShopSlot wrong = Slot(0, 5, 1);
	wrong.object.item = 6;
	CHECK(!ReadCoopShopPage(Page({wrong}), page), "the thing is the one the slot says");
	// One wrong byte anywhere must not make it do anything but refuse or read a valid page.
	for (std::size_t at = 0; at < bytes.size(); ++at)
		for (const std::uint8_t value : {std::uint8_t{0}, std::uint8_t{127}, std::uint8_t{255}})
		{
			Bytes broken = bytes;
			broken[at] = value;
			CoopShopPage read;
			if (ReadCoopShopPage(broken, read))
				for (const CoopShopSlot& slot : read.slots)
					if (slot.place >= CoopShopSlotsPerPage || (slot.count && !slot.object.exists())) { CHECK(false, "a broken page was believed"); return; }
		}
}

void Orders()
{
	CoopShopClick click;
	click.shop = 4; click.place = CoopShopPlace::PlayersOffer; click.slot = 77; click.right = true; click.all = true; click.item = 300;
	CoopBookWriter order;
	WriteCoopShopClick(order, click);
	CoopShopClick read;
	CHECK(ReadCoopShopClick(order.bytes(), read) && read.shop == 4 && read.place == CoopShopPlace::PlayersOffer &&
		read.slot == 77 && read.right && read.all && read.item == 300, "a click comes out as it went in");
	CHECK(OnlyWhole(order.bytes(), click, ReadCoopShopClick), "half a click is none");
	Bytes elsewhere = order.bytes();
	elsewhere[4] = 3;
	CHECK(!ReadCoopShopClick(elsewhere, read), "a click is in one of the three places");

	CoopShopPocket pocket;
	pocket.shop = 4; pocket.pocket = 12; pocket.all = true; pocket.offer = true; pocket.item = 301;
	CoopBookWriter other;
	WriteCoopShopPocket(other, pocket);
	CoopShopPocket taken;
	CHECK(ReadCoopShopPocket(other.bytes(), taken) && taken.shop == 4 && taken.pocket == 12 && taken.all && taken.offer &&
		taken.item == 301, "a pocket comes out as it went in");
	CHECK(OnlyWhole(other.bytes(), pocket, ReadCoopShopPocket), "half a pocket is none");
	CHECK(taken.object == AnyItemBoxObject, "and without a word about one of the stack");
	pocket.object = 3;
	CoopBookWriter one;
	WriteCoopShopPocket(one, pocket);
	CHECK(ReadCoopShopPocket(one.bytes(), taken) && taken.object == 3, "or with one");

	// What is in a shop's hand lies in no slot of the merc, and an order may name none for it.
	CoopShopThing thing;
	thing.shop = 4;
	thing.hand = true;
	thing.order.act = ItemBoxAct::Attach;
	thing.order.slot = 0;
	thing.order.place = 2;
	thing.order.item = 77;
	thing.order.there = 78;
	CoopBookWriter change;
	WriteCoopShopThing(change, thing);
	CoopShopThing changed;
	CHECK(change.bytes().size() == 4 + ItemBoxOrderBytes && change.bytes()[4 + 5] == CoopShopHandSlot, "the order says that it is in the hand");
	CHECK(ReadCoopShopThing(change.bytes(), changed) && changed.shop == 4 && changed.hand && changed.order.slot == 0 &&
		changed.order.heldSlot < MaximumItemBoxSlots && changed.order.heldSlot != 0 && changed.order.place == 2 &&
		changed.order.item == 77 && changed.order.there == 78, "and is a proper one when it is read");
	CHECK(OnlyWhole(change.bytes(), thing, ReadCoopShopThing), "half a change is none");
	thing.hand = false;
	thing.order.act = ItemBoxAct::Detach;
	CoopBookWriter off;
	WriteCoopShopThing(off, thing);
	CHECK(ReadCoopShopThing(off.bytes(), changed) && !changed.hand && changed.order == thing.order, "one without anything in hand, too");
	thing.order.item = 0;
	CoopBookWriter nothing;
	WriteCoopShopThing(nothing, thing);
	CHECK(!ReadCoopShopThing(nothing.bytes(), changed), "and one about nothing is none");

	const CoopShopMoney money{4, 12, 350};
	CoopBookWriter coins;
	WriteCoopShopMoney(coins, money);
	CoopShopMoney got;
	CHECK(ReadCoopShopMoney(coins.bytes(), got) && got.shop == 4 && got.pocket == 12 && got.amount == 350, "money comes out as it went in");
	CHECK(OnlyWhole(coins.bytes(), money, ReadCoopShopMoney), "half of it is none");
	CoopBookWriter none;
	WriteCoopShopMoney(none, {4, 12, 0});
	CHECK(!ReadCoopShopMoney(none.bytes(), got), "nor is no money at all");
	CHECK(CoopBookOrderChapter(CoopShopOrderKind(CoopShopOrder::Deposit)) == CoopBookChapter::Shop,
		"every order is one of this chapter");
}

void Keepers()
{
	const std::vector<CoopShopKeeper> keepers{{{200, 5}, 0}, {{231, 9}, 3}};
	CoopBookWriter page;
	WriteCoopShopKeepers(page, keepers);
	std::vector<CoopShopKeeper> read;
	CHECK(ReadCoopShopKeepers(page.bytes(), read) && read.size() == 2 && read[0].person == keepers[0].person && !read[0].kind &&
		read[1].person == keepers[1].person && read[1].kind == 3, "the dealers in the sector come out as they went in");
	CHECK(OnlyWhole(page.bytes(), keepers, ReadCoopShopKeepers), "half a list is none");
	CoopBookWriter crowd;
	WriteCoopShopKeepers(crowd, std::vector<CoopShopKeeper>(MaximumCoopShopKeepers + 9, keepers[0]));
	CHECK(ReadCoopShopKeepers(crowd.bytes(), read) && read.size() == MaximumCoopShopKeepers, "a crowd of them is cut, not refused");
}

// A page number says what is on it: no two kinds of slots may share one.
void Numbers()
{
	CHECK(CoopShopStatePage < CoopShopKeepersPage && CoopShopKeepersPage < CoopShopHandPage && CoopShopHandPage < CoopShopDealersOfferPages,
		"what both players see comes before what only the customer's player does");
	const auto pages = [](std::size_t slots) { return (slots + CoopShopSlotsPerPage - 1) / CoopShopSlotsPerPage; };
	CHECK(CoopShopDealersOfferPages + pages(MaximumCoopShopBoxes) <= CoopShopPlayersOfferPages &&
		CoopShopPlayersOfferPages + pages(MaximumCoopShopBoxes) <= CoopShopGoodsPages &&
		CoopShopGoodsPages + pages(MaximumCoopShopGoods) <= 256, "the pages of the offers and the goods do not overlap");
}
}

int main()
{
	State();
	Slots();
	Orders();
	Keepers();
	Numbers();
	if (!failures) std::printf("co-op shop pages: ok\n");
	return failures ? 1 : 0;
}
