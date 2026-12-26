#include "CoopPlacement.h"
#include "Ja2/CoopClientPlacementHand.h"

#include <cstdio>
#include <memory>
#include <random>

using namespace CoopSession;
using namespace CoopPlacementWindow;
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

using Side = CoopPlacementSide;
using Order = CoopPlacementOrder;

CoopPlacementSquad Squad(int mercs = 4)
{
	CoopPlacementSquad squad;
	squad.battle = 0x100000009ull; squad.x = 9; squad.y = 1; squad.map = "A9.dat"; squad.light = 12; squad.night = true;
	squad.deeper = {0, 50, 0, 25};
	for (int i = 0; i < mercs; ++i)
	{
		CoopPlacementMerc merc;
		merc.slot = static_cast<std::uint16_t>(i); merc.incarnation = 70u + static_cast<std::uint32_t>(i);
		merc.side = i == 3 ? Side::West : Side::South; merc.group = i < 2 ? 5 : 6;
		merc.face = static_cast<std::uint8_t>(200 + i % 50); merc.imp = i == 1; merc.mine = i != 2;
		merc.life = 80; merc.lifeMax = 90; merc.bleeding = 4; merc.breathMax = 95; merc.morale = 60; merc.name = L"\u0418\u0432\u0430\u043D";
		squad.mercs.push_back(merc);
	}
	return squad;
}
CoopPlacementPlaces Places(std::size_t mercs = 4)
{
	CoopPlacementPlaces places;
	places.battle = 0x100000009ull; places.done = true; places.waiting = true; places.seconds = 119;
	places.tiles.assign(mercs, 12345);
	places.tiles.front() = NoCoopPlacement;
	return places;
}
template <class Page, class WritePage>
std::vector<std::uint8_t> Bytes(const Page& page, WritePage write)
{
	CoopBookWriter to;
	write(to, page);
	return to.bytes();
}
template <class Page, class ReadPage>
void Hostile(const std::vector<std::uint8_t>& whole, ReadPage read, const char* what)
{
	auto page = std::make_unique<Page>();
	for (std::size_t length = 0; length < whole.size(); ++length)
	{
		const std::vector<std::uint8_t> cut(whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(length));
		CoopBookReader from(cut);
		CHECK(!read(from, *page), what);
	}
	std::vector<std::uint8_t> longer = whole;
	longer.push_back(0);
	CoopBookReader after(longer);
	CHECK(!read(after, *page), what);
	std::mt19937 random(11);
	for (int round = 0; round < 4000; ++round)
	{
		std::vector<std::uint8_t> broken = whole;
		for (int change = 0; change <= round % 4; ++change) broken[random() % broken.size()] = static_cast<std::uint8_t>(random());
		CoopBookReader from(broken);
		(void)read(from, *page);
	}
}
bool Reads(const CoopPlacementSquad& squad)
{
	const auto bytes = Bytes(squad, WriteCoopPlacementSquad);
	CoopBookReader from(bytes);
	CoopPlacementSquad read;
	return ReadCoopPlacementSquad(from, read);
}

void Pages()
{
	const auto squadBytes = Bytes(Squad(), WriteCoopPlacementSquad);
	CoopPlacementSquad squad;
	CoopBookReader fromSquad(squadBytes);
	CHECK(ReadCoopPlacementSquad(fromSquad, squad) && squad == Squad(), "the squad page comes over whole");
	Hostile<CoopPlacementSquad>(squadBytes, ReadCoopPlacementSquad, "a cut squad page is no page");
	const auto placeBytes = Bytes(Places(), WriteCoopPlacementPlaces);
	CoopPlacementPlaces places;
	CoopBookReader fromPlaces(placeBytes);
	CHECK(ReadCoopPlacementPlaces(fromPlaces, places) && places == Places(), "the places come over whole");
	Hostile<CoopPlacementPlaces>(placeBytes, ReadCoopPlacementPlaces, "a cut page of places is no page");
	CHECK(CoopPlacementPlacesFit(squad, places), "the places of this squad fit");
	places.tiles.pop_back();
	CHECK(!CoopPlacementPlacesFit(squad, places), "a place for each merc");
	places = Places(); ++places.battle;
	CHECK(!CoopPlacementPlacesFit(squad, places), "the places of another battle do not fit");

	CoopPlacementSquad full = Squad(static_cast<int>(MaximumCoopPlacementMercs));
	for (auto& merc : full.mercs) merc.name = L"0123456789ABCDEF";
	CHECK(Reads(full) && Bytes(full, WriteCoopPlacementSquad).size() < 32 * 1024, "every merc there can be fits one page");
	full.mercs.push_back(full.mercs.front());
	CHECK(!Reads(full), "but no more");

	for (const char* const bad : {"", "..\\A9.dat", "../A9.dat", "maps/A9.dat", ".A9.dat", "A9..dat", "A9 .dat"})
	{
		squad = Squad(); squad.map = bad;
		CHECK(!Reads(squad), "only a map's own name is opened");
	}
	squad = Squad(); squad.center = 12000;
	CHECK(!Reads(squad), "in an ambush everybody is in the middle");
	for (auto& merc : squad.mercs) merc.side = Side::Center;
	CHECK(Reads(squad), "an ambush comes over");
	squad.center = NoCoopPlacement;
	CHECK(!Reads(squad), "nobody is in the middle otherwise");
	squad = Squad(); squad.light = 0;
	CHECK(!Reads(squad), "light 0 is none");
	squad = Squad(); squad.y = 17;
	CHECK(!Reads(squad), "a sector off the map");
}

void Orders()
{
	const CoopPlacementRequest placed{0x100000009ull, 3, 73, 4711};
	for (const Order order : {Order::Begin, Order::Place, Order::PlaceGroup, Order::Spread, Order::Clear, Order::Done})
	{
		CHECK(CoopBookOrderChapter(CoopPlacementOrderKind(order)) == CoopBookChapter::Placement, "an order of this chapter");
		CoopBookWriter to;
		WriteCoopPlacementRequest(to, order, placed);
		CoopBookReader from(to.bytes());
		CoopPlacementRequest read;
		CHECK(ReadCoopPlacementRequest(from, order, read) && read.battle == placed.battle &&
			(CoopPlacementOrderNamesTile(order) ? read == placed : read == CoopPlacementRequest{placed.battle}), "an order comes over");
		auto cut = to.bytes();
		cut.pop_back();
		CoopBookReader fromCut(cut);
		CHECK(!ReadCoopPlacementRequest(fromCut, order, read), "a cut order is none");
	}
	CoopBookWriter to;
	WriteCoopPlacementRequest(to, Order::Place, {5, 3, 73, NoCoopPlacement});
	CoopBookReader from(to.bytes());
	CoopPlacementRequest read;
	CHECK(!ReadCoopPlacementRequest(from, Order::Place, read), "a click has a tile");
}

// Stock's own numbers for a map of the usual size (NORMAL_MAP_SCREEN_..., overhead map.h).
void Geometry()
{
	const CoopPlacementWorld usual{160, 160}, large{360, 360};
	CHECK(usual.width() == 3160 && usual.height() == 1540 && usual.left() == -1580 && usual.top() == 860, "stock's screen of the map");
	CHECK(large.width() == 7160 && large.height() == 3540, "and of a large one");
	for (const CoopPlacementWorld& world : {usual, large})
		for (std::int32_t row = 0; row < world.rows; row += 7)
			for (std::int32_t column = 0; column < world.columns; column += 7)
			{
				const auto point = world.pointOf(column, row);
				if (point.x < 0 || point.y < 0 || point.x > world.width() || point.y > world.height()) continue;
				CHECK(world.tileAt(point) == CoopPlacementPoint{column, row}, "there and back");
			}
	const auto tile = [&](std::int32_t column, std::int32_t row) { return row * usual.columns + column; };
	// The corners of the picture are the middles of the world's sides.
	CHECK(usual.inStrip(Side::North, 0, tile(41, 41)) && !usual.inStrip(Side::North, 0, tile(60, 60)), "north");
	CHECK(usual.inStrip(Side::South, 0, tile(118, 118)) && !usual.inStrip(Side::South, 0, tile(100, 100)), "south");
	CHECK(usual.inStrip(Side::West, 0, tile(41, 118)) && !usual.inStrip(Side::West, 0, tile(60, 100)), "west");
	CHECK(usual.inStrip(Side::East, 0, tile(118, 41)) && !usual.inStrip(Side::East, 0, tile(100, 60)), "east");
	CHECK(usual.inStrip(Side::North, 400, tile(60, 60)), "deeper with the rebels' help");
	CHECK(!usual.inStrip(Side::North, 0, -1) && !usual.inStrip(Side::North, 0, 160 * 160) && !usual.inStrip(Side::Center, 0, tile(80, 80)), "beside the map");

	CoopPlacementSquad squad = Squad();
	squad.center = tile(80, 80); squad.radius = 10;
	CHECK(CoopPlacementAllowed(usual, squad, Side::Center, tile(86, 86)) && !CoopPlacementAllowed(usual, squad, Side::Center, tile(88, 87)) &&
		!CoopPlacementAllowed(usual, squad, Side::Center, tile(80, 90)), "an ambush is a circle");
	CHECK(!CoopPlacementAllowed(usual, squad, Side::North, tile(50, 50)) && CoopPlacementAllowed(usual, squad, Side::North, tile(50, 50), CoopPlacementHill),
		"a click on a hill names a tile further in");

	const std::vector<std::int32_t> points{tile(10, 10), tile(14, 10), tile(10, 14), 160 * 160 + 5};
	CHECK(NearestCoopPlacement(usual, points, {}, tile(11, 10)) == points[0], "the nearest way in");
	CHECK(NearestCoopPlacement(usual, points, {points[0]}, tile(11, 10)) == points[1], "nobody stands there yet");
	CHECK(NearestCoopPlacement(usual, points, {}, tile(12, 12)) == points[2], "the last of equals, as stock's search");
	CHECK(NearestCoopPlacement(usual, points, {points[0], points[1], points[2]}, 0) == NoCoopPlacement, "no way in left");
}

void Hands()
{
	Mercs mercs = Squad().mercs; // 0 and 1 travel together; 2 is the other player's, 3 is mine
	Tiles tiles(4, NoCoopPlacement);
	Hand hand;
	CHECK(!Open(hand, mercs, tiles) && hand.selected == 0, "stock begins with the first merc");
	tiles[0] = 5;
	Placed(hand, mercs, tiles);
	CHECK(hand.selected == 1 && !OwnPlaced(mercs, tiles), "then the next");
	tiles[1] = 6;
	Placed(hand, mercs, tiles);
	CHECK(hand.selected == 3, "never the other player's merc");
	tiles[3] = 7;
	Placed(hand, mercs, tiles);
	CHECK(hand.selected == -1 && OwnPlaced(mercs, tiles), "everybody of mine stands: nobody in hand");
	hand.selected = 1;
	Placed(hand, mercs, tiles);
	CHECK(hand.selected == 1, "a merc moved again stays in hand");
	PressClear(hand, mercs);
	CHECK(hand.selected == 0 && hand.mode == Hand::Mode::Clear, "Clear begins again");

	PressGroup(hand, mercs);
	CHECK(hand.group() && hand.selected == 0 && GoesWith(hand, mercs, 1, 0) && !GoesWith(hand, mercs, 2, 0) && !GoesWith(hand, mercs, 3, 0), "Group takes the squad");
	hand.selected = 3;
	CHECK(!GoesWith(hand, mercs, 2, 3) && GoesWith(hand, mercs, 2, 2), "but only my part of it");
	PressGroup(hand, mercs);
	CHECK(!hand.group() && hand.selected == 3 && !GoesWith(hand, mercs, 1, 0), "and off again");

	tiles.assign(4, NoCoopPlacement);
	PressSpread(hand);
	CHECK(hand.selected == -1 && Open(hand, mercs, tiles), "the next battle spreads at once, as the last");
	tiles[3] = 9;
	CHECK(!Open(hand, mercs, tiles) && hand.selected == 0, "not over what was placed before a lost connection");
	for (auto& merc : mercs) merc.mine = false;
	CHECK(!Open(hand, mercs, tiles) && hand.selected == -1 && !OwnPlaced(mercs, tiles) && FirstOwn(mercs) == -1, "nobody of mine: only watching");
	PressGroup(hand, mercs);
	PressClear(hand, mercs);
	CHECK(hand.selected == -1 && hand.cursor() == -1, "and nothing to take in hand");
	CHECK(NextUnplaced({}, {}, 3) == -1 && !Mine(mercs, 9), "no squad at all");

	CHECK(ScrollFaces(0, 30, 20, true) == 2 && ScrollFaces(9, 30, 20, true) == 10 && ScrollFaces(10, 30, 20, true) == 10, "on by a column");
	CHECK(ScrollFaces(10, 30, 20, false) == 8 && ScrollFaces(1, 30, 20, false) == 0 && ScrollFaces(0, 30, 20, false) == 0, "and back");
	CHECK(FaceAtSlider(0, 500, 11, 30, 20) == 0 && FaceAtSlider(499, 500, 11, 30, 20) == 10 && FaceAtSlider(250, 500, 11, 30, 20) == 5 &&
		FaceAtSlider(250, 500, 11, 5, 20) == 0, "the slider");
}

void Picture()
{
	const CoopPlacementWorld usual{160, 160}, large{360, 360};
	View view;
	view.x = 80; view.y = 60;
	const std::int32_t tile = 60 * 160 + 70;
	CoopPlacementPoint at;
	CHECK(PointOfTile(usual, view, tile, at) && view.over(at.x, at.y), "a tile in the middle is in the picture");
	CHECK(TileUnder(usual, view, at.x - 5, at.y - 5) == tile, "and is found under its point");
	CHECK(TileUnder(usual, view, view.x - 300, view.y - 300) == NoCoopPlacement, "beside the picture is no tile");
	Hatch hatch = HatchFor(usual, view, Side::Center, 0);
	CHECK(hatch.left == 81 && hatch.top == 61 && hatch.right == 714 && hatch.bottom == 378, "nobody in hand: all of it");
	hatch = HatchFor(usual, view, Side::North, 0);
	CHECK(hatch.top == 91 && hatch.left == 81, "stock's 30 lines are free in the north");
	hatch = HatchFor(usual, view, Side::East, 50);
	CHECK(hatch.right == 674 && hatch.bottom == 378, "and ten more with the rebels' help in the east");
	hatch = HatchFor(usual, view, Side::South, 0);
	CHECK(hatch.bottom == 348, "the south");
	hatch = HatchFor(usual, view, Side::West, 0);
	CHECK(hatch.left == 111, "the west");
	// Of a large map only the part at the edge has a strip.
	view.column = 100; view.row = 0;
	hatch = HatchFor(large, view, Side::West, 0);
	CHECK(hatch.left == 81, "the west edge is not in the picture");
	const std::int32_t far_ = 180 * 360 + 200;
	CHECK(PointOfTile(large, view, far_, at) && TileUnder(large, view, at.x - 5, at.y - 5) == far_, "a scrolled map");
}
}

int main()
{
	Pages();
	Orders();
	Geometry();
	Hands();
	Picture();
	std::printf("co-op placement: %d failures\n", failures);
	return failures ? 1 : 0;
}
