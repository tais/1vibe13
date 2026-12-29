// The sector inventory of the strategic map in the shared book: its pages and orders there
// and back, bytes that are none, and a page that holds more than fits. And what a click in
// stock's two inventories there means.
#include "CoopMapInventory.h"
#include "../Ja2/CoopClientMapInventoryPlan.h"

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
	CoopItemMoveOrder third = move;
	third.from.object = 2;
	CHECK(ReadCoopItemMoveOrder(WriteCoopItemMoveOrder(third).bytes(), read) && read.from == move.from && read.from.object == 2,
		"the third of a stack, in the same place");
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
	CoopItemMoveOrder best = move;
	best.count = 0;
	best.onto = 0;
	best.merge = false;
	best.best = true;
	CHECK(taken(best) && read.best && OnlyWhole<CoopItemMoveOrder>(WriteCoopItemMoveOrder(best).bytes(), ReadCoopItemMoveOrder), "the best of a pile");
	wrong = best;
	wrong.onto = 12;
	CHECK(!taken(wrong), "only into an empty pocket");
	wrong = best;
	wrong.count = 1;
	CHECK(!taken(wrong), "as many as go in, not so many");
	wrong = best;
	wrong.to = CoopItemPlace::InSector();
	CHECK(!taken(wrong), "not into the sector");
	wrong = best;
	wrong.from = CoopItemPlace::InSlot(fox, 3);
	CHECK(!taken(wrong), "nor out of a pocket");

	CoopMagazinesOrder magazines, magazinesRead;
	magazines.sector = {9, 1, 0};
	magazines.merc = fox;
	magazines.handle = 70000;
	magazines.box = 300;
	magazines.magazine = 71;
	magazines.slot = 54;
	const auto filled = [&] { return ReadCoopMagazinesOrder(WriteCoopMagazinesOrder(magazines).bytes(), magazinesRead); };
	CHECK(filled() && magazinesRead.sector == magazines.sector && magazinesRead.merc == fox && magazinesRead.handle == 70000 &&
		magazinesRead.box == 300 && magazinesRead.magazine == 71 && magazinesRead.slot == 54 &&
		OnlyWhole<CoopMagazinesOrder>(WriteCoopMagazinesOrder(magazines).bytes(), ReadCoopMagazinesOrder), "magazines out of a box");
	magazines.handle = 0;
	CHECK(!filled(), "out of none");
	magazines.handle = 1;
	magazines.sector = {};
	CHECK(!filled(), "a box lies in a sector");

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

	CoopGearOrder gear, gearRead;
	gear.sector = {9, 1, 0};
	gear.merc = fox;
	CHECK(ReadCoopGearOrder(WriteCoopGearOrder(gear).bytes(), gearRead) && gearRead.pieces.empty() && gearRead.merc == fox, "a gear template without a line");
	gear.pieces = {{0, 7, 90, {33, 34}}, {17, 0, 0, {}}};
	CHECK(ReadCoopGearOrder(WriteCoopGearOrder(gear).bytes(), gearRead) && gearRead.pieces.size() == 2 && gearRead.pieces[0].ammunition == 90 &&
		gearRead.pieces[0].attachments == std::vector<std::uint16_t>{33, 34} && gearRead.pieces[1].slot == 17 && !gearRead.pieces[1].item &&
		OnlyWhole<CoopGearOrder>(WriteCoopGearOrder(gear).bytes(), ReadCoopGearOrder), "and one with a gun and a pocket");
	gear.pieces.assign(200, {1, 2, 0, {}});
	CHECK(ReadCoopGearOrder(WriteCoopGearOrder(gear).bytes(), gearRead) && gearRead.pieces.size() == MaximumCoopGearPieces, "never more than so many");
	gear.pieces.assign(1, {0, 7, 0, std::vector<std::uint16_t>(50, 3)});
	CHECK(ReadCoopGearOrder(WriteCoopGearOrder(gear).bytes(), gearRead) && gearRead.pieces[0].attachments.size() == MaximumCoopGearAttachments,
		"nor more on one of them");
	gear.sector = {};
	CHECK(!ReadCoopGearOrder(WriteCoopGearOrder(gear).bytes(), gearRead), "and always out of a sector");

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
	CoopMapHeldItem held;
	CHECK(!ReadCoopMapHeldItem(0, fox, wolf, held), "an empty hand");
	CHECK(ReadCoopMapHeldItem(CoopHeldAtHandle(MaximumCoopPoolHandle, 255), fox, wolf, held) &&
		held.place == CoopItemPlace::InSector(MaximumCoopPoolHandle) && held.count == 255, "in the sector");
	CHECK(ReadCoopMapHeldItem(CoopHeldAtSlot(0), fox, wolf, held) && held.place == CoopItemPlace::InSlot(fox, 0) && !held.count, "on the merc");
	CHECK(ReadCoopMapHeldItem(CoopHeldAtSlot(54, 3, true), fox, wolf, held) && held.place == CoopItemPlace::InSlot(wolf, 54) && held.count == 3,
		"back on the other one");
	CHECK(!ReadCoopMapHeldItem(CoopHeldAtSlot(2, 0, true), fox, {}, held) && !ReadCoopMapHeldItem(CoopHeldInSector, fox, wolf, held) &&
		!ReadCoopMapHeldItem(513, fox, wolf, held), "nothing that says nothing");
}

using Act = CoopClientMapAct;
using Say = CoopClientMapWords;

// Where this player sees the piles: every one keeps its place, whatever the server adds.
void Places()
{
	CoopClientPoolPlaces places;
	places.open({5, 3, 8});
	CHECK(places.at(0) == 5 && places.at(2) == 8 && places.at(3) == 0 && places.placeOf(3) == 1 &&
		places.placeOf(0) == CoopClientPoolPlaces::Nowhere, "as stock sorted them");
	CHECK(places.follow({5, 8, 9}) && places.at(1) == 9 && places.at(2) == 8, "a new one in the first hole");
	CHECK(!places.follow({5, 8, 9}), "nothing new");
	places.wish(2);
	CHECK(places.follow({5, 8, 9, 11}) && places.at(2) == 11 && places.at(3) == 8, "where it was put, and what lay there goes on");
	places.move(5, 6);
	CHECK(places.at(6) == 5 && places.at(0) == 0 && places.size() == 7, "a place far behind");
	places.move(5, 1);
	CHECK(places.at(1) == 5 && places.at(6) == 9, "two change places");
	places.move(9, 0);
	CHECK(places.at(0) == 9 && places.size() == 4, "no empty end is kept");
	CHECK(places.follow({}) && places.size() == 0, "all gone");
}

void PoolClicks()
{
	CoopClientPoolClick click;
	click.there = 4;
	click.reachable = click.merc = click.here = click.itemBox = click.sells = true;
	const auto act = [&] { return PlanCoopClientPoolClick(click).act; };
	const auto says = [&] { const auto deed = PlanCoopClientPoolClick(click); return deed.act == Act::Tell ? deed.words : Say::None; };
	const CoopClientPoolClick plain = click;
	CHECK(act() == Act::Lift && PlanCoopClientPoolClick(click).count == 1, "one of them onto the cursor");
	click.keys.shift = true;
	CHECK(act() == Act::Lift && PlanCoopClientPoolClick(click).count == 0, "all of them with Shift");
	click.keys.alt = true;
	CHECK(act() == Act::Sell && PlanCoopClientPoolClick(click).scope == CoopItemScope::Stack, "Alt sells, with Shift the pile");
	click.keys.y = true;
	CHECK(PlanCoopClientPoolClick(click).scope == CoopItemScope::Kind, "with Y all of the kind");
	click.sells = false;
	CHECK(act() == Act::Lift, "nothing is sold in a campaign that has it off");
	click = plain;
	click.keys.del = true;
	click.merc = click.here = click.reachable = false;
	CHECK(act() == Act::Discard, "Delete asks for nobody");
	click.keys = {};
	CHECK(says() == Say::NotReachable, "no way to it");
	click.reachable = true;
	CHECK(says() == Say::NotThatMerc, "nobody selected");
	click.merc = true;
	CHECK(says() == Say::NotThereToTake, "somebody who is not there");
	click.here = click.battle = true;
	CHECK(says() == Say::BattleTake, "not in a battle");
	click = plain;
	click.keys.ctrl = true;
	CHECK(act() == Act::Across, "Ctrl sends it to the merc");
	click = plain;
	click.right = true;
	CHECK(act() == Act::Box, "a right click opens its box");
	click.itemBox = false;
	CHECK(act() == Act::Close, "or closes the inventory, where the campaign says so");
	click.zooms = true;
	CHECK(act() == Act::EndZoom, "or no zoom after all");
	click.right = false;
	CHECK(act() == Act::Zoom, "the place to zoom in on");

	click = plain;
	click.held = 1;
	CHECK(act() == Act::Place, "a swap or the same kind");
	click.ownPlace = true;
	CHECK(act() == Act::PutBack, "where it came from");
	click.ownPlace = false;
	click.wholePile = true;
	CHECK(act() == Act::Exchange, "two piles of the sector only change places for this player");
	click.there = 0;
	CHECK(act() == Act::Shift, "and one lies elsewhere");
	click.here = false;
	CHECK(says() == Say::NotThereToDrop, "nobody drops into another sector");
	click = plain;
	click.held = 1;
	click.right = true;
	CHECK(act() == Act::None, "no box of something the cursor's item does not fit");
	click.fits = true;
	CHECK(act() == Act::Box, "but of something it goes on");
}

void SlotClicks()
{
	CoopClientSlotClick click;
	click.there = 2;
	click.mine = true;
	const auto act = [&] { return PlanCoopClientSlotClick(click).act; };
	const auto says = [&] { const auto deed = PlanCoopClientSlotClick(click); return deed.act == Act::Tell ? deed.words : Say::None; };
	const CoopClientSlotClick plain = click;
	CHECK(act() == Act::Lift && PlanCoopClientSlotClick(click).count == 1, "one out of a pocket");
	click.keys.ctrl = true;
	CHECK(act() == Act::Across, "Ctrl drops it into the sector");
	click.battle = true;
	CHECK(says() == Say::BattleDrop, "but in no battle");
	click = plain;
	click.mine = false;
	CHECK(says() == Say::NotThatMerc, "not out of the other player's pockets");
	click.held = 1;
	CHECK(act() == Act::Place, "but into them");
	click = plain;
	click.robotWeapon = true;
	CHECK(says() == Say::RobotWeaponStays, "the robot keeps its gun");
	click.right = true;
	CHECK(says() == Say::RobotAttachments, "and nothing is fixed on it, in stock's other words");
	click = plain;
	click.there = 0;
	CHECK(act() == Act::None, "an empty pocket");
	click.menu = true;
	CHECK(act() == Act::Menu, "has stock's menu while the sector is open");
	click.right = true;
	CHECK(act() == Act::None, "for the left button");
	click.right = false;
	click.mine = false;
	CHECK(says() == Say::NotThatMerc, "and for one's own mercs");
	click.held = 1;
	CHECK(act() == Act::Place, "with an item on the cursor it goes in there");
	click = plain;
	click.right = click.gunLoaded = click.keys.shift = true;
	CHECK(act() == Act::Unload, "Shift and the right button empty a gun");
	click = plain;
	click.held = 1;
	click.attaches = true;
	CHECK(act() == Act::Fit, "an attachment opens what it goes on");
	click.keys.alt = true;
	CHECK(act() == Act::Place, "unless Alt swaps them");
	click.keys = {};
	click.keys.ctrl = true;
	CHECK(act() == Act::Merge, "Ctrl fixes it on at once");
	click.there = 0;
	CHECK(act() == Act::None, "on nothing it does nothing");
}

void Rules()
{
	CoopClientMapWhereabouts from, to;
	from.sector = to.sector = {9, 1, 0};
	to.accessible = true;
	CHECK(CoopClientMapMayPass(from, to), "two in one sector");
	to.between = true;
	CHECK(!CoopClientMapMayPass(from, to), "one on the road");
	from.between = true;
	from.assignment = to.assignment = 3;
	CHECK(CoopClientMapMayPass(from, to), "one squad on the road");
	from.inVehicle = to.inVehicle = true;
	from.vehicle = 1;
	CHECK(!CoopClientMapMayPass(from, to), "not from car to car");
	to.sector.z = 1;
	CHECK(!CoopClientMapMayPass(from, to), "nor through the ground");
	CHECK(CoopClientPoolCooledSeconds(7200, 100) == 1200 && CoopClientPoolCooledSeconds(7200, 0) == 0 &&
		CoopClientPoolCooledSeconds(7200, 120) == 0 && CoopClientPoolCooledSeconds(60, 100) == 0, "guns cool from the last visit on");
	CoopClientTipClock tip;
	CHECK(!tip.over(4, 1000, 300) && !tip.over(4, 1200, 300) && tip.over(4, 1300, 300) && !tip.over(5, 1301, 300) &&
		!tip.over(-1, 5000, 300), "a tooltip waits for each thing anew");
}
}

int main()
{
	Pages();
	Orders();
	Held();
	Places();
	PoolClicks();
	SlotClicks();
	Rules();
	if (failures) return 1;
	std::printf("coop map inventory: passed\n");
	return 0;
}
