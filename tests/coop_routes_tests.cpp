#include "CoopRoutes.h"

#include <cstdio>
#include <memory>
#include <string>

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

// Whatever a line does to a message, reading it ends well: cut short, longer, or with
// any byte turned over. `read` says whether it was taken.
template <class Read>
void Hostile(const Bytes& good, const char* what, Read&& read)
{
	for (std::size_t size = 0; size < good.size(); ++size)
		CHECK(!read(Bytes(good.begin(), good.begin() + size)), what);
	Bytes longer = good;
	longer.push_back(0);
	CHECK(!read(longer), what);
	for (std::size_t i = 0; i < good.size(); ++i)
		for (const std::uint8_t change : {std::uint8_t(0x01), std::uint8_t(0x80), std::uint8_t(0xFF)})
		{
			Bytes broken = good;
			broken[i] ^= change;
			(void)read(broken);
		}
}

void Sectors()
{
	for (unsigned i = 0; i < 256; ++i)
	{
		const auto sector = CoopRouteSector::Unpacked(static_cast<std::uint8_t>(i));
		CHECK(sector.valid() && sector.packed() == i, "a sector byte goes there and back");
	}
	CHECK(CoopRouteSector{9, 1}.packed() == 8 && CoopRouteSector{1, 2}.packed() == 16, "a sector byte is stock's SECTOR");
	CHECK(CoopRouteSector{9, 1}.beside({10, 1}) && CoopRouteSector{9, 1}.beside({9, 2}), "neighbours touch");
	CHECK(!CoopRouteSector{9, 1}.beside({10, 2}) && !CoopRouteSector{9, 1}.beside({9, 1}) && !CoopRouteSector{16, 1}.beside({1, 2}),
		"corners, the same sector and the map's two edges do not touch");
	CHECK(!CoopRouteSector{}.valid() && !CoopRouteSector{17, 1}.valid(), "outside the map");
}

CoopRoutesOnMap SomeRoutes()
{
	CoopRoutesOnMap value;
	CoopRouteSquad squad;
	squad.group = {20, 3}; squad.mayOrder = true; squad.onTheRoad = true;
	squad.way = {{{9, 1}, 0}, {{10, 1}, 89}, {{10, 2}, 120}};
	value.squads.push_back(squad);
	squad.group = {21, 4}; squad.mayOrder = false; squad.onTheRoad = false;
	squad.way = {{{4, 4}, 0}};
	value.squads.push_back(squad);
	value.mercs = {{{1, 11}, true, CoopRouteMayTravel}, {{2, 12}, false, 43}, {{3, 13}, true, CoopRouteNoReason}};
	return value;
}

void Routes()
{
	const CoopRoutesOnMap value = SomeRoutes();
	CoopBookWriter out;
	WriteCoopRoutes(value, out);
	CoopRoutesOnMap read;
	CHECK(ReadCoopRoutes(out.bytes(), read), "the routes are read");
	const auto* squad = read.squad({20, 3});
	CHECK(squad && squad->mayOrder && squad->onTheRoad && squad->way.size() == 3 && squad->way[1].minutes == 89 &&
		squad->way[2].sector == CoopRouteSector{10, 2}, "a whole route goes there and back");
	const auto* other = read.squad({21, 4});
	CHECK(other && !other->mayOrder && !other->onTheRoad && other->way.size() == 1, "a squad that stands");
	CHECK(!read.squad({20, 4}), "another squad in the same place is not this one");
	const auto* tired = read.merc({2, 12});
	CHECK(tired && !tired->mayTake && tired->reason == 43 && !read.merc({2, 13}), "why somebody stays");
	Hostile(out.bytes(), "broken routes", [](const Bytes& bytes) { CoopRoutesOnMap ignored; return ReadCoopRoutes(bytes, ignored); });
	{
		CoopRoutesOnMap jump = value;
		jump.squads[0].way[2].sector = {12, 2};
		CoopBookWriter bytes;
		WriteCoopRoutes(jump, bytes);
		CHECK(!ReadCoopRoutes(bytes.bytes(), read) && read.squads.size() == 2, "a route that jumps is refused and changes nothing");
	}
	{
		CoopRoutesOnMap empty;
		CoopBookWriter bytes;
		WriteCoopRoutes(empty, bytes);
		CHECK(ReadCoopRoutes(bytes.bytes(), read) && read.squads.empty() && read.mercs.empty(), "nobody at all");
	}
	CHECK(!ReadCoopRoutes({}, read), "an empty page is no page");
	// The most there can ever be still goes into one page.
	const auto most = std::make_unique<CoopRoutesOnMap>();
	for (unsigned i = 0; i < 300; ++i)
	{
		CoopRouteSquad full;
		full.group = {static_cast<std::uint8_t>(i % 255 + 1), i + 1};
		for (unsigned j = 0; j < 100; ++j) full.way.push_back({{static_cast<std::uint8_t>(1 + j % 2), 1}, 500});
		most->squads.push_back(full);
		most->mercs.push_back({{static_cast<std::uint16_t>(i), i + 1}, true, CoopRouteMayTravel});
	}
	CoopBookWriter large;
	WriteCoopRoutes(*most, large);
	CHECK(large.size() < 32u * 1024u && ReadCoopRoutes(large.bytes(), read) && read.squads.size() == MaximumCoopRouteSquads &&
		read.squads.front().way.size() == MaximumCoopRouteSectors && read.squads.back().way.size() == 2, "the largest page fits");
}

void Militia()
{
	CoopTownsMilitia value;
	value.mostPerSector = 32;
	CoopTownMilitia town;
	town.town = 2; town.base = 11;
	town.sectors.push_back({{13, 2}, true, true, true, 4, {1, 2, 3}});
	town.sectors.push_back({{14, 2}, true, false, false, 0, {0, 0, 20}});
	value.towns.push_back(town);
	town = {};
	town.town = 5; town.base = 100; town.fighting = true;
	value.towns.push_back(town);
	value.samSites = {{2, 4}, {15, 4}};
	CoopBookWriter out;
	WriteCoopTownsMilitia(value, out);
	CoopTownsMilitia read;
	CHECK(ReadCoopTownsMilitia(out.bytes(), read) && read.mostPerSector == 32 && read.towns.size() == 2, "the towns are read");
	const auto& first = read.towns[0].sectors[0];
	CHECK(first.sector == CoopRouteSector{13, 2} && first.training && first.peaceful && first.controlled && first.onTheMove == 4 &&
		first.count[1] == 2 && first.total() == 6, "one sector's militia");
	CHECK(!read.towns[0].sectors[1].peaceful && !read.towns[0].fighting && read.towns[1].fighting && read.towns[1].base == 100,
		"where nobody may be moved");
	CHECK(read.samSites.size() == 2 && read.samSites[1] == CoopRouteSector{15, 4}, "the SAM sites the team knows");
	Hostile(out.bytes(), "broken militia", [](const Bytes& bytes) { CoopTownsMilitia ignored; return ReadCoopTownsMilitia(bytes, ignored); });
	value.towns[1].sectors.push_back({{13, 2}, true, true, true, 0, {}});
	CoopBookWriter twice;
	WriteCoopTownsMilitia(value, twice);
	CHECK(!ReadCoopTownsMilitia(twice.bytes(), read), "no sector lies in two towns");
}

void Orders()
{
	CoopRouteOrder route;
	route.groups = {{20, 3}, {21, 4}};
	route.from = {9, 1};
	route.stops = {{10, 1}, {12, 4}};
	CoopBookWriter out;
	WriteCoopRouteOrder(route, out);
	CoopRouteOrder readRoute;
	CHECK(ReadCoopRouteOrder(out.bytes(), readRoute) && readRoute.groups == route.groups && readRoute.from == route.from &&
		!readRoute.onTheRoad && readRoute.stops == route.stops, "a route order goes there and back");
	Hostile(out.bytes(), "broken route order", [](const Bytes& bytes) { CoopRouteOrder ignored; return ReadCoopRouteOrder(bytes, ignored); });
	const auto takes = [](const CoopRouteOrder& order) {
		CoopBookWriter bytes;
		WriteCoopRouteOrder(order, bytes);
		CoopRouteOrder ignored;
		return ReadCoopRouteOrder(bytes.bytes(), ignored);
	};
	CoopRouteOrder changed = route;
	changed.stops.clear();
	CHECK(takes(changed), "an empty route ends the way");
	changed.stops.assign(MaximumCoopRouteSectors - 1, {1, 1});
	CHECK(takes(changed), "the longest route");
	changed.stops.push_back({1, 2});
	CHECK(!takes(changed), "a longer one");
	changed = route; changed.groups.clear();
	CHECK(!takes(changed), "a route for nobody");
	changed.groups = {{20, 3}, {20, 3}};
	CHECK(!takes(changed), "a squad named twice");
	changed.groups = {{0, 3}};
	CHECK(!takes(changed), "no squad");

	CoopSquadSplitOrder split;
	split.sector = {9, 1};
	split.squads = {0, 3};
	split.vehicles = {2};
	split.going = {{1, 11}, {2, 12}};
	CoopBookWriter splitOut;
	WriteCoopSquadSplitOrder(split, splitOut);
	CoopSquadSplitOrder readSplit;
	CHECK(ReadCoopSquadSplitOrder(splitOut.bytes(), readSplit) && readSplit.sector == split.sector && readSplit.squads == split.squads &&
		readSplit.going == split.going && readSplit.vehicles == split.vehicles, "a split goes there and back");
	Hostile(splitOut.bytes(), "broken split", [](const Bytes& bytes) { CoopSquadSplitOrder ignored; return ReadCoopSquadSplitOrder(bytes, ignored); });
	split.going = {{1, 11}, {1, 11}};
	CoopBookWriter twice;
	WriteCoopSquadSplitOrder(split, twice);
	CHECK(!ReadCoopSquadSplitOrder(twice.bytes(), readSplit), "nobody goes twice");

	CoopTownMilitiaOrder militia;
	militia.town = 2; militia.disband = true;
	militia.rows = {{{13, 2}, {4, 0, 0}, {1, 0, 0}}, {{14, 2}, {0, 1, 2}, {3, 1, 2}}};
	CoopBookWriter militiaOut;
	WriteCoopTownMilitiaOrder(militia, militiaOut);
	CoopTownMilitiaOrder readMilitia;
	CHECK(ReadCoopTownMilitiaOrder(militiaOut.bytes(), readMilitia) && readMilitia.town == 2 && readMilitia.disband &&
		readMilitia.rows.size() == 2 && readMilitia.rows[0].before[0] == 4 && readMilitia.rows[1].count[0] == 3 &&
		readMilitia.rows[1].sector == CoopRouteSector{14, 2}, "a militia order goes there and back");
	Hostile(militiaOut.bytes(), "broken militia order", [](const Bytes& bytes) { CoopTownMilitiaOrder ignored; return ReadCoopTownMilitiaOrder(bytes, ignored); });
	militia.rows[1].sector = {13, 2};
	CoopBookWriter same;
	WriteCoopTownMilitiaOrder(militia, same);
	CHECK(!ReadCoopTownMilitiaOrder(same.bytes(), readMilitia), "a sector named twice");
	// The largest orders of each kind go into one message.
	CoopRouteOrder largeRoute;
	for (unsigned i = 0; i < MaximumCoopRouteOrderSquads; ++i) largeRoute.groups.push_back({static_cast<std::uint8_t>(i + 1), 1});
	largeRoute.stops.assign(MaximumCoopRouteSectors - 1, {1, 1});
	CoopBookWriter sized;
	WriteCoopRouteOrder(largeRoute, sized);
	CHECK(sized.size() <= MaximumCoopBookOrderBytes, "the largest route order fits");
	sized.clear();
	split.going.clear();
	for (unsigned i = 0; i < MaximumCoopSplitMercs; ++i) split.going.push_back({static_cast<std::uint16_t>(i), 1});
	split.squads.assign(MaximumCoopRouteOrderSquads, 1);
	split.vehicles.assign(MaximumCoopSplitVehicles, 1);
	WriteCoopSquadSplitOrder(split, sized);
	CHECK(sized.size() <= MaximumCoopBookOrderBytes, "the largest split fits");
	sized.clear();
	militia.rows.assign(MaximumCoopTownSectors, {});
	WriteCoopTownMilitiaOrder(militia, sized);
	CHECK(sized.size() <= MaximumCoopBookOrderBytes, "the largest militia order fits");
}

void Refusals()
{
	CoopRouteRefusalSaid said;
	CHECK(ReadCoopRouteRefusal(CoopRouteRefusal(43, 17), said) && said.sentence == 43 && said.slot == 17, "who is too tired");
	CHECK(ReadCoopRouteRefusal(CoopRouteRefusal(0, 65535), said) && said.sentence == 0 && said.slot == 65535, "the first sentence");
	CHECK(CoopRouteRefusal(CoopRouteNoReason, 17) == 0 && !ReadCoopRouteRefusal(0, said), "stock says nothing");
	CHECK(!ReadCoopRouteRefusal(MaximumCoopRouteReason + 2u, said) && !ReadCoopRouteRefusal(0x01000001u, said), "no such sentence");
}
}

int main()
{
	Sectors();
	Routes();
	Militia();
	Orders();
	Refusals();
	if (failures) return 1;
	std::printf("coop routes: ok\n");
	return 0;
}
