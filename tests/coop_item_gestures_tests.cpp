// The orders about carried items: there and back, and nothing at all from broken bytes.
// And what a click, a key or the item cursor asks for (CoopClientItemGesturePlan.h).
#include "CoopItemGestures.h"

#include <Ja2/CoopClientItemGesturePlan.h>

#include <cstdio>
#include <random>
#include <set>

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
template <class Order>
Bytes Written(void (*write)(CoopBookWriter&, const Order&), const Order& order)
{
	CoopBookWriter writer;
	write(writer, order);
	return writer.bytes();
}
// Every shorter and every longer one is refused, and what was there before stays.
template <class Order>
bool OnlyWhole(bool (*read)(const Bytes&, Order&) noexcept, const Bytes& bytes)
{
	Order order;
	if (!read(bytes, order)) return false;
	for (std::size_t size = 0; size < bytes.size(); ++size)
		if (read(Bytes(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size)), order)) return false;
	Bytes longer = bytes;
	longer.push_back(0);
	return !read(longer, order);
}
template <class Order>
void Hostile(bool (*read)(const Bytes&, Order&) noexcept, const Bytes& bytes, std::mt19937& random, bool (*sound)(const Order&))
{
	bool good = true;
	for (int round = 0; round < 4000; ++round)
	{
		Bytes broken = bytes;
		for (int change = 0; change < 3; ++change) broken[random() % broken.size()] = static_cast<std::uint8_t>(random());
		Order order;
		if (read(broken, order) && !sound(order)) good = false;
	}
	CHECK(good, "whatever is accepted is within bounds");
}

const TacticalEntityId Ivan{3, 71}, Fox{4, 90};
CoopHeldItem Held() { return {Ivan, 25, 0x1234u, 2, AnyCoopItemOfStack}; }
bool Sound(const CoopHeldItem& held)
{
	return held.merc.valid() && held.place < MaximumCoopItemPlaces && held.mark && held.count &&
		(held.object == AnyCoopItemOfStack || held.count == 1);
}

void Orders()
{
	std::mt19937 random(20261226);
	const CoopItemPut put{Held(), Fox, 5, 0x77u, CoopItemPutMode::Join};
	Bytes bytes = Written(&WriteCoopItemPut, put);
	CoopItemPut again;
	CHECK(ReadCoopItemPut(bytes, again) && again.held == put.held && again.merc == Fox && again.place == 5 && again.mark == 0x77u &&
		again.mode == CoopItemPutMode::Join && OnlyWhole(&ReadCoopItemPut, bytes), "onto a pocket");
	Hostile<CoopItemPut>(&ReadCoopItemPut, bytes, random, [](const CoopItemPut& order) {
		return Sound(order.held) && order.merc.valid() && order.place < MaximumCoopItemPlaces && order.mode < CoopItemPutMode::Count;
	});
	const auto refused = [](CoopItemPut order) {
		CoopItemPut read;
		return !ReadCoopItemPut(Written(&WriteCoopItemPut, order), read);
	};
	CoopItemPut wrong = put;
	wrong.merc = Ivan;
	wrong.place = 25;
	CHECK(refused(wrong), "not onto its own pocket");
	wrong = put;
	wrong.mark = 0;
	CHECK(refused(wrong), "nothing to join it with");
	wrong.mode = CoopItemPutMode::Place;
	CHECK(!refused(wrong), "but an empty pocket takes it");
	wrong.held.count = 0;
	CHECK(refused(wrong), "none of them");
	wrong = put;
	wrong.held.object = 1;
	CHECK(refused(wrong), "a certain one is one");
	wrong = put;
	wrong.held.mark = 0;
	CHECK(refused(wrong), "out of an empty pocket");

	bytes = Written(&WriteCoopItemTidy, CoopItemTidy{Ivan, 30, 9});
	CoopItemTidy tidy;
	CHECK(ReadCoopItemTidy(bytes, tidy) && tidy.merc == Ivan && tidy.place == 30 && tidy.mark == 9 && OnlyWhole(&ReadCoopItemTidy, bytes), "a stack in order");

	bytes = Written(&WriteCoopItemHand, CoopItemHand{Held(), {}, 14020, 1});
	CoopItemHand hand;
	CHECK(ReadCoopItemHand(bytes, hand) && hand.held == Held() && !hand.person.valid() && hand.tile == 14020 && hand.level == 1 &&
		OnlyWhole(&ReadCoopItemHand, bytes), "to a tile");
	bytes = Written(&WriteCoopItemHand, CoopItemHand{Held(), Fox, 14020, 0});
	CHECK(ReadCoopItemHand(bytes, hand) && hand.person == Fox, "to somebody");
	Hostile<CoopItemHand>(&ReadCoopItemHand, bytes, random, [](const CoopItemHand& order) {
		return Sound(order.held) && order.tile >= 0 && order.level <= 1;
	});
	CHECK(!ReadCoopItemHand(Written(&WriteCoopItemHand, CoopItemHand{Held(), Fox, -1, 0}), hand), "never off the map");

	bytes = Written(&WriteCoopItemUse, CoopItemUse{Held(), Fox});
	CoopItemUse use;
	CHECK(ReadCoopItemUse(bytes, use) && use.held == Held() && use.on == Fox && OnlyWhole(&ReadCoopItemUse, bytes), "on somebody");

	bytes = Written(&WriteCoopItemKey, CoopItemKeyOrder{Ivan, CoopItemKey::Draw, -3});
	CoopItemKeyOrder key;
	CHECK(ReadCoopItemKey(bytes, key) && key.merc == Ivan && key.key == CoopItemKey::Draw && key.what == -3 && OnlyWhole(&ReadCoopItemKey, bytes), "a key");
	CHECK(!ReadCoopItemKey(Written(&WriteCoopItemKey, CoopItemKeyOrder{Ivan, CoopItemKey::Sling, 5}), key) &&
		!ReadCoopItemKey(Written(&WriteCoopItemKey, CoopItemKeyOrder{Ivan, CoopItemKey::Draw, 70000}), key), "with what belongs to it");
	Hostile<CoopItemKeyOrder>(&ReadCoopItemKey, bytes, random, [](const CoopItemKeyOrder& order) {
		return order.merc.valid() && order.key < CoopItemKey::Count && order.what >= -100 && order.what <= 65535;
	});

	bytes = Written(&WriteCoopPackOrder, CoopPackOrder{Ivan, CoopPackAct::Everyone, true});
	CoopPackOrder pack;
	CHECK(ReadCoopPackOrder(bytes, pack) && pack.merc == Ivan && pack.act == CoopPackAct::Everyone && pack.squad && OnlyWhole(&ReadCoopPackOrder, bytes), "the backpack");

	bytes = Written(&WriteCoopSectorItemsOrder, CoopSectorItemsOrder{Ivan, CoopSectorItemsAct::Crates});
	CoopSectorItemsOrder sector;
	CHECK(ReadCoopSectorItemsOrder(bytes, sector) && sector.merc == Ivan && sector.act == CoopSectorItemsAct::Crates &&
		OnlyWhole(&ReadCoopSectorItemsOrder, bytes), "everything in the sector");
	std::set<std::uint16_t> kinds{CoopItemOrder::Put, CoopItemOrder::Tidy, CoopItemOrder::Hand, CoopItemOrder::Use, CoopItemOrder::Key,
		CoopItemOrder::Pack, CoopItemOrder::Sector};
	CHECK(kinds.size() == 7, "each has a number of its own");
}

void Marks()
{
	CoopItem gun;
	gun.item = 30;
	gun.units.resize(1);
	gun.units[0].kind = CoopItemKind::Gun;
	gun.units[0].status = 80;
	gun.units[0].rounds = 12;
	const std::uint32_t mark = CoopItemMark(gun);
	CHECK(mark && CoopItemMark(CoopItem{}) == 0 && !(mark & CoopItemMarkShallow), "something has a number, nothing has none");
	CoopItem other = gun;
	other.units[0].temperature = 40.0f;
	CHECK(CoopItemMark(other) == mark, "a warm barrel is the same picture");
	other.units[0].rounds = 11;
	CHECK(CoopItemMark(other) != mark, "a shot is not");
	other = gun;
	other.units.push_back(other.units[0]);
	CHECK(CoopItemMark(other) != mark, "nor two of them");
	other = gun;
	CoopItem scope;
	scope.item = 207;
	scope.units.resize(1);
	other.units[0].attachments.resize(4);
	CHECK(CoopItemMark(other) == mark, "empty places for attachments do not count");
	other.units[0].attachments[3] = scope;
	CHECK(CoopItemMark(other) != mark, "an attachment does");
	CoopItem cut = other;
	cut.cut = true;
	cut.units[0].attachments.clear();
	CHECK((CoopItemMark(cut) & CoopItemMarkShallow) && CoopItemMark(cut) == CoopItemMark(other, true),
		"what found no room in a page is left out on both sides");
}

void Answers()
{
	CHECK(!ReadCoopItemHolds(0).holds && !ReadCoopItemHolds(CoopItemSaidIt | CoopItemOnGround).holds && CoopItemHolds({}) == 0, "an empty cursor");
	const CoopItemNextHeld next = ReadCoopItemHolds(CoopItemHolds({true, true, 54, 9}) | CoopItemOnGround);
	CHECK(next.holds && next.other && next.place == 54 && next.count == 9, "what the cursor holds next");
	CHECK(!ReadCoopItemHolds(CoopItemHolds({true, false, 200, 1})).holds && !ReadCoopItemHolds(CoopItemHolds({true, false, 5, 0})).holds,
		"never something that cannot be");
}

using namespace CoopClientItemPlan;

void ClicksWithNothingHeld()
{
	PocketClick click;
	click.slot = 12;
	CHECK(ChoosePocketAct(click) == PocketAct::Nothing, "an empty pocket gives nothing");
	click.there = 45;
	CHECK(ChoosePocketAct(click) == PocketAct::TakeOne, "a click takes one of the stack");
	click.shift = true;
	CHECK(ChoosePocketAct(click) == PocketAct::TakeAll, "Shift all of it");
	click.ctrl = true;
	CHECK(ChoosePocketAct(click) == PocketAct::Tidy, "Ctrl cleans up");
	click = {};
	click.slot = 12;
	click.there = 45;
	click.reach = false;
	CHECK(ChoosePocketAct(click) == PocketAct::TakeOne, "reach is about giving, not about taking");
	click.closed = true;
	CHECK(ChoosePocketAct(click) == PocketAct::Nothing, "nothing comes out of a pack whose zipper is shut");
}

void ClicksWithSomethingHeld()
{
	PocketClick click;
	click.holding = true;
	click.heldSlot = 14;
	click.held = 45;
	click.slot = 14;
	click.there = 45;
	CHECK(ChoosePocketAct(click) == PocketAct::LetGo, "the pocket it came from takes it back");
	click.ctrl = true;
	CHECK(ChoosePocketAct(click) == PocketAct::LetGo, "with Ctrl as well");
	click.own = false;
	click.ctrl = false;
	CHECK(ChoosePocketAct(click) == PocketAct::Place, "the same pocket of somebody else is another pocket");
	click.reach = false;
	CHECK(ChoosePocketAct(click) == PocketAct::Nothing, "a panel that is hatched all over takes nothing");
	click = {};
	click.holding = true;
	click.heldSlot = 14;
	click.held = 45;
	click.slot = 20;
	CHECK(ChoosePocketAct(click) == PocketAct::Place, "into an empty pocket");
	click.ctrl = true;
	CHECK(ChoosePocketAct(click) == PocketAct::Nothing, "Ctrl needs something to work on");
	click.there = 45;
	CHECK(ChoosePocketAct(click) == PocketAct::Join, "Ctrl on the same item puts the two together");
	click.there = 46;
	CHECK(ChoosePocketAct(click) == PocketAct::AttachEach, "Ctrl on another puts one on each");
	click.ctrl = false;
	CHECK(ChoosePocketAct(click) == PocketAct::Place, "two strangers change places");
	click.fits = true;
	CHECK(ChoosePocketAct(click) == PocketAct::FitOnto, "a scope goes onto the gun");
	click.alt = true;
	CHECK(ChoosePocketAct(click) == PocketAct::Place, "with Alt they change places all the same");
	click.alt = false;
	click.ammunition = true;
	CHECK(ChoosePocketAct(click) == PocketAct::Place, "a magazine loads the gun by being put down on it");
	click.ammunition = click.fits = false;
	click.merges = true;
	CHECK(ChoosePocketAct(click) == PocketAct::Place, "in a pocket stock asks nothing about a merge");
	for (const std::uint8_t slot : {0, 1, 2, 5, 6})
	{
		click.slot = slot;
		CHECK(ChoosePocketAct(click) == PocketAct::AskMerge, "in the hands and on the body it asks");
	}
	for (const std::uint8_t slot : {3, 4, 7, 11, 54}) CHECK(!AsksAboutMerges(slot), "and nowhere else");
	click.slot = 5;
	click.closed = true;
	CHECK(ChoosePocketAct(click) == PocketAct::Nothing, "a shut pocket takes nothing");
}

void OverTheWorld()
{
	Aim aim;
	CHECK(ChooseAimAct(aim) == AimAct::Drop, "on the own tile it is put down");
	aim.away = 1;
	CHECK(ChooseAimAct(aim) == AimAct::Drop && OfferOf(AimAct::Drop, aim) == Offer::None, "beside the merc as well");
	aim.away = 2;
	CHECK(ChooseAimAct(aim) == AimAct::Throw && OfferOf(AimAct::Throw, aim) == Offer::None, "farther away it is thrown");
	aim.person = aim.ours = true;
	aim.away = 3;
	CHECK(ChooseAimAct(aim) == AimAct::Pass && OfferOf(AimAct::Pass, aim) == Offer::Pass, "a teammate within three tiles is handed it");
	aim.away = 4;
	CHECK(ChooseAimAct(aim) == AimAct::Throw && OfferOf(AimAct::Throw, aim) == Offer::Catch, "one farther away catches it");
	aim.ours = false;
	aim.away = 1;
	CHECK(ChooseAimAct(aim) == AimAct::Throw && OfferOf(AimAct::Throw, aim) == Offer::None, "an enemy gets it thrown at");
	aim.talkable = true;
	aim.away = 30;
	CHECK(ChooseAimAct(aim) == AimAct::Give && OfferOf(AimAct::Give, aim) == Offer::Give, "the merc walks to somebody to talk to");
	aim.robot = true;
	CHECK(ChooseAimAct(aim) == AimAct::Reload && OfferOf(AimAct::Reload, aim) == Offer::Reload, "the robot is loaded");
	aim = {};
	aim.person = aim.self = aim.ours = true;
	CHECK(ChooseAimAct(aim) == AimAct::Drop, "nobody hands himself something");
	CHECK(TilesAway(1000, 1000, 160) == 0 && TilesAway(1000, 1161, 160) == 1 && TilesAway(1000, 1003 + 4 * 160, 160) == 5 &&
		TilesAway(1003 + 4 * 160, 1000, 160) == 5 && TilesAway(5, 9, 0) == 0, "tiles as stock counts them");
}

void Keys()
{
	const auto item = [](std::uint32_t key, bool ctrl, bool alt, CoopItemKey what) {
		const KeyChoice choice = ChooseKey(key, ctrl, alt);
		return choice.does == KeyDoes::Item && choice.key == what;
	};
	const auto sector = [](std::uint32_t key, bool ctrl, CoopSectorItemsAct what) {
		const KeyChoice choice = ChooseKey(key, ctrl, false);
		return choice.does == KeyDoes::Sector && choice.sector == what;
	};
	const auto nothing = [](std::uint32_t key, bool ctrl, bool alt) { return ChooseKey(key, ctrl, alt).does == KeyDoes::Nothing; };
	CHECK(item('H', false, false, CoopItemKey::Hands) && item('Q', false, false, CoopItemKey::DropHand) &&
		item('E', false, false, CoopItemKey::DropAll), "the hands");
	CHECK(item('K', false, false, CoopItemKey::Sling) && item('K', true, false, CoopItemKey::Sidearm) &&
		item('K', false, true, CoopItemKey::Knife) && item('q', false, true, CoopItemKey::Sling), "the other weapon");
	CHECK(item('N', false, false, CoopItemKey::Goggles) && item('N', true, false, CoopItemKey::DayNight) &&
		item('N', false, true, CoopItemKey::GasMasks), "what is on the face");
	CHECK(item('`', false, true, CoopItemKey::Stow) && nothing('`', false, false), "Alt+` empties the hand");
	for (std::uint32_t digit = 0; digit < 10; ++digit)
	{
		const KeyChoice choice = ChooseKey('0' + digit, false, true);
		CHECK(choice.does == KeyDoes::Item && choice.key == CoopItemKey::Draw && choice.quick == digit, "Alt and a digit draws");
		CHECK(nothing('0' + digit, false, false) && nothing('0' + digit, true, true), "a digit alone picks a merc, and cheats stay out");
	}
	CHECK(sector('A', false, CoopSectorItemsAct::Boxes) && sector('A', true, CoopSectorItemsAct::Crates) && nothing('A', false, true) &&
		sector('M', false, CoopSectorItemsAct::Gather) && sector('M', true, CoopSectorItemsAct::Merge) &&
		sector('F', false, CoopSectorItemsAct::Separate) && sector('F', true, CoopSectorItemsAct::SeparateSort) &&
		sector('S', false, CoopSectorItemsAct::SortAmmo), "what lies about, and Alt+A stays first aid");
	CHECK(ChooseKey('B', false, false).does == KeyDoes::Pack && ChooseKey('B', false, false).pack == CoopPackAct::Everyone, "everybody's pack");
	CHECK(ChooseKey('v', true, false).does == KeyDoes::Menu && nothing('v', false, false), "Ctrl+v is the menu");
	CHECK(ChooseKey('B', false, false).newInventory && ChooseKey('q', false, true).newInventory && !ChooseKey('K', false, false).newInventory &&
		!ChooseKey('Q', false, false).newInventory && !ChooseKey('M', false, false).newInventory,
		"packs and the second set need stock's new inventory; Shift+K looks through the old one as well");
	CHECK(ChooseKey('n', false, false).does == KeyDoes::NextUnderMouse && nothing('n', true, false), "n goes through who stands there");
	CHECK(nothing('s', false, false) && nothing('b', false, false) && nothing('k', false, false) && nothing('a', false, true),
		"small letters belong to others");
	CHECK(ChooseMenuButton(0).key == CoopItemKey::Goggles && ChooseMenuButton(1).does == KeyDoes::ReloadSquad &&
		ChooseMenuButton(3).does == KeyDoes::Nothing && ChooseMenuButton(7).sector == CoopSectorItemsAct::Organize &&
		ChooseMenuButton(10).pack == CoopPackAct::AllDrop && ChooseMenuButton(11).pack == CoopPackAct::AllTake &&
		ChooseMenuButton(MenuButtons).does == KeyDoes::Nothing, "the menu's buttons");
}
}

int main()
{
	Orders();
	Marks();
	Answers();
	ClicksWithNothingHeld();
	ClicksWithSomethingHeld();
	OverTheWorld();
	Keys();
	if (failures) return 1;
	std::puts("coop item gestures: all good");
	return 0;
}
