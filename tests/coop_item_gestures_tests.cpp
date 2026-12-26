// The orders about carried items: there and back, and nothing at all from broken bytes.
#include "CoopItemGestures.h"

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
}

int main()
{
	Orders();
	Marks();
	Answers();
	if (failures) return 1;
	std::puts("coop item gestures: all good");
	return 0;
}
