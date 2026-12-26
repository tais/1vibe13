// The sector inventory of the strategic map in the shared book: its pages and orders there
// and back, bytes that are none, and a page that holds more than fits.
#include "CoopMapInventory.h"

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

// No shorter bytes and none with one more are taken for these.
template <class Value, class Read>
bool OnlyWhole(const Bytes& bytes, Read read)
{
	Value value;
	for (std::size_t size = 0; size < bytes.size(); ++size)
		if (read(Bytes(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size)), value)) return false;
	Bytes longer = bytes;
	longer.push_back(0);
	return !read(longer, value) && read(bytes, value);
}

CoopItem Item(std::uint16_t number, std::size_t count, std::size_t attachments = 0)
{
	CoopItem item;
	item.item = number;
	item.units.resize(count);
	for (CoopItemUnit& unit : item.units)
	{
		unit.status = 80;
		for (std::size_t i = 0; i < attachments; ++i)
		{
			CoopItem fixed;
			fixed.item = static_cast<std::uint16_t>(500 + i);
			fixed.units.resize(1);
			fixed.units[0].status = 70;
			unit.attachments.push_back(fixed);
		}
	}
	return item;
}

void Pages()
{
	CoopSectorPool pool;
	pool.sector = {9, 1, 0};
	pool.places = 33;
	pool.more = 2;
	pool.battle = true;
	pool.priceDivisor = 5;
	pool.itemBox = pool.militiaTakes = pool.militiaByClass = true;
	pool.lookedAfter = 123456;
	const Bytes head = WriteCoopSectorPool(pool);
	CoopSectorPool read;
	CHECK(ReadCoopSectorPool(head, read) && read.sector == pool.sector && read.places == 33 && read.more == 2 && read.battle &&
		read.priceDivisor == 5 && read.itemBox && !read.resources && read.militiaTakes && read.militiaByClass && read.lookedAfter == 123456,
		"the first page there and back");
	CHECK(OnlyWhole<CoopSectorPool>(head, ReadCoopSectorPool), "and nothing else for it");
	pool.sector = {17, 1, 0};
	CHECK(!ReadCoopSectorPool(WriteCoopSectorPool(pool), read), "no sector beside the map");
	pool.sector = {9, 1, 0};
	pool.places = static_cast<std::uint16_t>(MaximumCoopPoolPlaces + 1);
	CHECK(!ReadCoopSectorPool(WriteCoopSectorPool(pool), read), "nor more places than there are pages for");

	std::vector<CoopPoolItem> places(5);
	places[0].handle = 7;
	places[0].flags = 0x0200;
	places[0].item = Item(11, 1, 3);
	places[2].handle = 9;
	places[2].item = Item(12, 200);
	places[4].handle = 12;
	places[4].item = Item(13, 2);
	const Bytes page = WriteCoopPoolItems(places.data(), places.size());
	std::vector<CoopPoolItem> back;
	CHECK(ReadCoopPoolItems(page, back) && back.size() == 5 && !back[1].handle && !back[3].handle && back[0].handle == 7 && back[0].flags == 0x0200 &&
		SameCoopItem(back[0].item, places[0].item) && SameCoopItem(back[2].item, places[2].item) && SameCoopItem(back[4].item, places[4].item) &&
		!back[0].brief, "the items there and back, each in its place");
	CHECK(OnlyWhole<std::vector<CoopPoolItem>>(page, ReadCoopPoolItems), "and nothing else for them");
	Bytes hostile = page;
	hostile[0] = 17;
	CHECK(!ReadCoopPoolItems(hostile, back) && back.size() == 5, "no more places than a page has");

	// Sixteen stacks of guns with everything on them are more than one page.
	places.assign(CoopPoolPlacesPerPage, {});
	for (std::size_t i = 0; i < places.size(); ++i)
	{
		places[i].handle = static_cast<std::uint32_t>(i + 1);
		places[i].item = Item(static_cast<std::uint16_t>(20 + i), i == 3 ? 1 : 150, 30);
	}
	const Bytes full = WriteCoopPoolItems(places.data(), places.size());
	CHECK(full.size() <= MaximumCoopBookPageBytes && ReadCoopPoolItems(full, back) && back.size() == CoopPoolPlacesPerPage, "a page never grows too big");
	bool all = true, shortened = false;
	for (std::size_t i = 0; i < back.size(); ++i)
	{
		all = all && back[i].handle == i + 1 && back[i].item.item == 20 + i && back[i].item.count() == places[i].item.count() &&
			back[i].item.units.front().status == 80;
		shortened = shortened || back[i].item.cut;
		if (back[i].brief) all = all && back[i].item.cut;
	}
	CHECK(all && shortened, "what does not fit loses its insides, never its number");
}

void Orders()
{
	const TacticalEntityId fox{3, 41}, wolf{5, 42};
	CoopPoolOpenOrder open;
	CHECK(ReadCoopPoolOpenOrder(WriteCoopPoolOpenOrder({CoopPoolSector{16, 16, 3}}).bytes(), open) && open.sector == CoopPoolSector{16, 16, 3},
		"look into a sector");
	CHECK(ReadCoopPoolOpenOrder(WriteCoopPoolOpenOrder({}).bytes(), open) && !open.sector.any(), "and into none");
	CHECK(!ReadCoopPoolOpenOrder(WriteCoopPoolOpenOrder({CoopPoolSector{0, 4, 0}}).bytes(), open), "half a sector is none");

	CoopItemMoveOrder move;
	move.sector = {9, 1, 0};
	move.merc = fox;
	move.from = CoopItemPlace::InSector(77);
	move.item = 31;
	move.count = 2;
	move.to = CoopItemPlace::InSlot(wolf, 54);
	move.onto = 12;
	move.merge = true;
	CoopItemMoveOrder read;
	const Bytes bytes = WriteCoopItemMoveOrder(move).bytes();
	CHECK(ReadCoopItemMoveOrder(bytes, read) && read.sector == move.sector && read.merc == fox && read.from == move.from && read.item == 31 &&
		read.count == 2 && read.to == move.to && read.onto == 12 && read.merge, "a move there and back");
	CHECK(OnlyWhole<CoopItemMoveOrder>(bytes, ReadCoopItemMoveOrder), "and nothing else for it");
	const auto taken = [&](CoopItemMoveOrder order) { return ReadCoopItemMoveOrder(WriteCoopItemMoveOrder(order).bytes(), read); };
	CoopItemMoveOrder wrong = move;
	wrong.onto = 0;
	CHECK(!taken(wrong), "nothing to fill up");
	wrong.to = CoopItemPlace::InSector();
	CHECK(taken(wrong), "but the sector finds a pile itself");
	wrong.to = CoopItemPlace::InSector(5);
	CHECK(!taken(wrong), "not one that is named and empty");
	wrong = move;
	wrong.to = wrong.from;
	CHECK(!taken(wrong), "nothing goes where it is");
	wrong = move;
	wrong.from = CoopItemPlace::InSector();
	CHECK(!taken(wrong), "nothing comes from nowhere");
	wrong.from = CoopItemPlace::OnMerc(wolf);
	CHECK(!taken(wrong), "nor from somewhere on a merc");
	wrong = move;
	wrong.item = 0;
	CHECK(!taken(wrong), "no order without an item");

	CoopItemScopeOrder scope, scopeRead;
	scope.sector = {9, 1, 0};
	scope.from = CoopItemPlace::InSector(3);
	scope.item = 8;
	scope.scope = CoopItemScope::Kind;
	scope.filter = 0x40;
	const auto scoped = [&] { return ReadCoopItemScopeOrder(WriteCoopItemScopeOrder(scope).bytes(), scopeRead); };
	CHECK(scoped() && scopeRead.scope == CoopItemScope::Kind && scopeRead.filter == 0x40 && scopeRead.from.handle == 3 && !scopeRead.merc.valid(),
		"trash all of a kind, with nobody there");
	CHECK(OnlyWhole<CoopItemScopeOrder>(WriteCoopItemScopeOrder(scope).bytes(), ReadCoopItemScopeOrder), "and nothing else for it");
	scope.count = 0;
	CHECK(!scoped(), "none of them is no order");
	scope.count = 1;
	scope.scope = CoopItemScope::Everything;
	CHECK(!scoped(), "everything is not one item");
	scope.item = 0;
	scope.from = CoopItemPlace::InSector();
	CHECK(scoped() && scopeRead.scope == CoopItemScope::Everything, "everything the player sees");

	CoopPoolToolOrder tool, toolRead;
	tool.sector = {9, 1, 0};
	tool.merc = fox;
	tool.tool = CoopPoolTool::EjectAmmo;
	CHECK(ReadCoopPoolToolOrder(WriteCoopPoolToolOrder(tool).bytes(), toolRead) && toolRead.tool == CoopPoolTool::EjectAmmo && toolRead.merc == fox &&
		OnlyWhole<CoopPoolToolOrder>(WriteCoopPoolToolOrder(tool).bytes(), ReadCoopPoolToolOrder), "a button of the sector inventory");
	tool.tool = static_cast<CoopPoolTool>(6);
	CHECK(!ReadCoopPoolToolOrder(WriteCoopPoolToolOrder(tool).bytes(), toolRead), "no button stock does not have");

	CoopPoolMarkOrder mark, markRead;
	mark.sector = {9, 1, 0};
	mark.handle = 4;
	mark.item = 9;
	mark.movers = true;
	CHECK(ReadCoopPoolMarkOrder(WriteCoopPoolMarkOrder(mark).bytes(), markRead) && markRead.handle == 4 && markRead.movers &&
		OnlyWhole<CoopPoolMarkOrder>(WriteCoopPoolMarkOrder(mark).bytes(), ReadCoopPoolMarkOrder), "a mark on an item");

	CoopHandsOrder hands, handsRead;
	hands.merc = wolf;
	hands.key = CoopHandsKey::Goggles;
	CHECK(ReadCoopHandsOrder(WriteCoopHandsOrder(hands).bytes(), handsRead) && handsRead.merc == wolf && handsRead.key == CoopHandsKey::Goggles &&
		OnlyWhole<CoopHandsOrder>(WriteCoopHandsOrder(hands).bytes(), ReadCoopHandsOrder), "one of the keys for the hands");

	CoopItemUseOrder use, useRead;
	use.merc = wolf;
	use.from = CoopItemPlace::InSlot(wolf, 5);
	use.item = 90;
	use.count = 1;
	CHECK(ReadCoopItemUseOrder(WriteCoopItemUseOrder(use).bytes(), useRead) && useRead.from == use.from && useRead.item == 90 &&
		OnlyWhole<CoopItemUseOrder>(WriteCoopItemUseOrder(use).bytes(), ReadCoopItemUseOrder), "unload or apply");

	CoopItemBoxMapOrder box, boxRead;
	box.sector = {9, 1, 0};
	box.merc = wolf;
	box.from = CoopItemPlace::InSector(71);
	box.held = CoopItemPlace::InSlot(wolf, 0);
	box.heldItem = 33;
	box.change.act = ItemBoxAct::Attach;
	box.change.place = 2;
	box.change.item = 90;
	const auto named = [&](CoopItemBoxMapOrder order) {
		NameCoopBoxSlots(order.from, order.held, order.heldItem != 0, order.change);
		return WriteCoopItemBoxMapOrder(order).bytes();
	};
	CHECK(ReadCoopItemBoxMapOrder(named(box), boxRead) && boxRead.from == box.from && boxRead.held == box.held && boxRead.heldItem == 33 &&
		boxRead.change.slot == 1 && boxRead.change.heldSlot == 0 && boxRead.change.place == 2 &&
		OnlyWhole<CoopItemBoxMapOrder>(named(box), ReadCoopItemBoxMapOrder), "the item box on something in the sector");
	{
		CoopItemBoxMapOrder other = box;
		other.held = CoopItemPlace::InSector(72);
		CHECK(ReadCoopItemBoxMapOrder(named(other), boxRead) && boxRead.change.slot == 0 && boxRead.change.heldSlot == 1, "with something from there");
		other.held = other.from;
		CHECK(!ReadCoopItemBoxMapOrder(named(other), boxRead), "nothing goes into itself");
		other = box;
		other.held = CoopItemPlace::InSlot(fox, 0);
		CHECK(!ReadCoopItemBoxMapOrder(named(other), boxRead), "another merc's pocket is not on this cursor");
		other = box;
		other.sector = {};
		CHECK(!ReadCoopItemBoxMapOrder(named(other), boxRead), "a pile lies in a sector");
		other = box;
		NameCoopBoxSlots(other.from, other.held, true, other.change);
		other.change.slot = 5;
		CHECK(!ReadCoopItemBoxMapOrder(WriteCoopItemBoxMapOrder(other).bytes(), boxRead), "no slot that is not meant");
		other = {};
		other.merc = wolf;
		other.from = CoopItemPlace::OnMerc(wolf);
		other.change.act = ItemBoxAct::KeysOff;
		other.change.place = 3;
		other.change.item = 8;
		other.change.choice = 1;
		CHECK(ReadCoopItemBoxMapOrder(named(other), boxRead) && boxRead.change.slot == NoItemBoxSlot, "a key off the ring");
		other.from = CoopItemPlace::InSlot(wolf, 2);
		CHECK(!ReadCoopItemBoxMapOrder(named(other), boxRead), "which is in no pocket");
	}

	CoopMoneyOrder money, moneyRead;
	money.merc = wolf;
	money.from = CoopItemPlace::InSlot(wolf, 12);
	money.amount = 1500;
	CHECK(ReadCoopMoneyOrder(WriteCoopMoneyOrder(money).bytes(), moneyRead) && moneyRead.from == money.from && moneyRead.amount == 1500 &&
		OnlyWhole<CoopMoneyOrder>(WriteCoopMoneyOrder(money).bytes(), ReadCoopMoneyOrder), "some of the money");
	money.amount = 0;
	CHECK(!ReadCoopMoneyOrder(WriteCoopMoneyOrder(money).bytes(), moneyRead), "nothing is no amount");
	money.amount = 5;
	money.from = CoopItemPlace::InSector(8);
	CHECK(!ReadCoopMoneyOrder(WriteCoopMoneyOrder(money).bytes(), moneyRead), "a pile lies in a sector here, too");

	CoopAllItemsOrder many, manyRead;
	many.sector = {9, 1, 0};
	many.merc = fox;
	many.what = CoopAllItems::TakeAll;
	CHECK(ReadCoopAllItemsOrder(WriteCoopAllItemsOrder(many).bytes(), manyRead) && manyRead.what == CoopAllItems::TakeAll &&
		OnlyWhole<CoopAllItemsOrder>(WriteCoopAllItemsOrder(many).bytes(), ReadCoopAllItemsOrder), "all of them at once");
}

void Held()
{
	const TacticalEntityId fox{3, 41}, wolf{5, 42};
	CoopHeldItem held;
	CHECK(!ReadCoopHeldItem(0, fox, wolf, held), "an empty hand");
	CHECK(ReadCoopHeldItem(CoopHeldAtHandle(MaximumCoopPoolHandle, 255), fox, wolf, held) &&
		held.place == CoopItemPlace::InSector(MaximumCoopPoolHandle) && held.count == 255, "in the sector");
	CHECK(ReadCoopHeldItem(CoopHeldAtSlot(0), fox, wolf, held) && held.place == CoopItemPlace::InSlot(fox, 0) && !held.count, "on the merc");
	CHECK(ReadCoopHeldItem(CoopHeldAtSlot(54, 3, true), fox, wolf, held) && held.place == CoopItemPlace::InSlot(wolf, 54) && held.count == 3,
		"back on the other one");
	CHECK(!ReadCoopHeldItem(CoopHeldAtSlot(2, 0, true), fox, {}, held) && !ReadCoopHeldItem(CoopHeldInSector, fox, wolf, held) &&
		!ReadCoopHeldItem(513, fox, wolf, held), "nothing that says nothing");
}
}

int main()
{
	Pages();
	Orders();
	Held();
	if (failures) return 1;
	std::printf("coop map inventory: passed\n");
	return 0;
}
