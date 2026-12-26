#include "CoopSectorPicture.h"
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

using namespace CoopSession;
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)

using Kind = CoopSectorPageKind;
using Pages = CoopSectorPages;
constexpr std::uint64_t Epoch = 7;

CoopSectorWorld Drassen(std::uint64_t generation = 4)
{
	CoopSectorWorld world;
	world.generation = generation; world.x = 13; world.y = 4; world.z = 0; world.columns = 160; world.rows = 150;
	return world;
}

CoopSectorPageKey Key(Kind kind, unsigned blockColumn, unsigned blockRow)
{
	return {kind, static_cast<std::uint8_t>(blockRow * CoopSectorBlocksPerSide + blockColumn)};
}

CoopSectorPage Page(Kind kind, unsigned blockColumn, unsigned blockRow)
{
	CoopSectorPage page;
	page.world = Drassen();
	page.key = Key(kind, blockColumn, blockRow);
	return page;
}

CoopSectorTerrain BlownWall(std::uint16_t column, std::uint16_t row)
{
	CoopSectorTerrain tile;
	tile.column = column; tile.row = row;
	tile.layers = 1u << 1 | 1u << 2 | 1u << 3; // debris on the ground, no wall and no shadow left
	tile.pictures[1] = {0x0123, 600};
	return tile;
}

CoopSectorCorpse Body(std::uint16_t column, std::uint16_t row)
{
	CoopSectorCorpse corpse;
	corpse.column = column; corpse.row = row;
	corpse.x = column * CoopSectorCellUnits + 80; corpse.y = row * CoopSectorCellUnits + 81;
	corpse.type = 9; corpse.body = 1; corpse.direction = 7; corpse.camouflage = 2; corpse.height = -3;
	corpse.fourDirections = true;
	std::memcpy(corpse.head.data(), "BROWNHEAD", 9); std::memcpy(corpse.vest.data(), "REDVEST", 7);
	return corpse;
}

std::vector<std::uint8_t> Written(const CoopSectorPage& page)
{
	CoopBookWriter output;
	const bool done = WriteCoopSectorPage(page, output);
	CHECK(done || output.size() == 0, "of a refused page nothing is written");
	return output.bytes();
}
bool Refused(const CoopSectorPage& page) { return Written(page).empty(); }

CoopSectorPage RoundTrip(const CoopSectorPage& page, std::size_t size)
{
	const std::vector<std::uint8_t> bytes = Written(page);
	CoopSectorPage back;
	CHECK(bytes.size() == size, "a page has the size of its entries");
	CHECK(ReadCoopSectorPage(page.key, bytes, back) && back.key == page.key && Written(back) == bytes,
		"a page comes back as it was");
	return back;
}

void Codec()
{
	CoopSectorPage terrain = Page(Kind::Terrain, 4, 1);
	terrain.terrain = {BlownWall(64, 16), BlownWall(79, 31)};
	CoopSectorPage back = RoundTrip(terrain, 20 + 2 * (3 + 1 + 4 + 1 + 1));
	CHECK(back.terrain.size() == 2 && back.terrain[1].column == 79 && back.terrain[1].row == 31 &&
		back.terrain[1].layers == 14 && back.terrain[1].pictures[1] == std::vector<std::uint16_t>({0x0123, 600}) &&
		back.terrain[1].pictures[2].empty() && back.world == terrain.world, "changed tiles");
	const std::vector<std::uint8_t> bytes = Written(terrain);
	CHECK(bytes.size() > 26 && bytes[0] == 4 && bytes[8] == 13 && bytes[10] == 4 && bytes[12] == 0 && bytes[13] == 160 &&
		bytes[15] == 150 && bytes[17] == 0 && bytes[18] == 2 && bytes[19] == 0 && bytes[20] == 0 && bytes[21] == 0 &&
		bytes[22] == 14 && bytes[23] == 2 && bytes[24] == 0x23 && bytes[25] == 0x01,
		"the world, the count and the first tile, low byte first");

	CoopSectorPage clouds = Page(Kind::Clouds, 0, 0);
	clouds.clouds = {{3, 2, 5, false, true}, {3, 2, 1, true, false}, {4, 2, 8, false, false}};
	back = RoundTrip(clouds, 20 + 3 * 4);
	CHECK(back.clouds.size() == 3 && back.clouds[0].thinning && !back.clouds[0].onRoof && back.clouds[1].onRoof &&
		back.clouds[2].type == 8, "clouds, on the ground before the roof");

	CoopSectorPage corpses = Page(Kind::Corpses, 2, 0);
	corpses.corpses = {Body(40, 3), Body(40, 3)};
	back = RoundTrip(corpses, 20 + 2 * 137);
	CHECK(back.corpses.size() == 2 && back.corpses[1].x == 40 * 160 + 80 && back.corpses[1].height == -3 &&
		back.corpses[1].fourDirections && !back.corpses[1].wreck && std::strcmp(back.corpses[1].head.data(), "BROWNHEAD") == 0 &&
		back.corpses[1].skin[0] == 0, "two people who fell on one tile");

	CoopSectorPage items = Page(Kind::Items, 0, 0);
	items.items = {{1, 1, 1100, 0, false}, {1, 1, 1100, 12, false}, {1, 1, 5, 0, false, 12}, {1, 1, 70, 0, true}};
	back = RoundTrip(items, 20 + 4 * 7);
	CHECK(back.items.size() == 4 && back.items[1].item == 1100 && back.items[1].height == 12 && back.items[3].onRoof &&
		back.items[1].count == 1 && back.items[2].count == 12,
		"a pile, and something on the roof above it");

	// The largest world there can be still fits into the numbers a chapter has.
	CoopSectorWorld large = Drassen();
	large.columns = large.rows = MaximumCoopSectorWorldSide;
	CHECK(CoopSectorBlockSide(Drassen()) == 16 && CoopSectorBlockSide(large) == 134 && CoopSectorBlockOf(large, 0, 0) == 0 &&
		CoopSectorBlockOf(large, 1999, 1999) == CoopSectorBlockPages - 1 && CoopSectorBlockPages <= CoopSectorWholePage,
		"blocks grow with the world");
	CoopSectorPage corner;
	corner.world = large; corner.key = {Kind::Clouds, static_cast<std::uint8_t>(CoopSectorBlockPages - 1)};
	corner.clouds = {{1999, 1999, 1, false, false}};
	back = RoundTrip(corner, 24);
	CHECK(back.clouds.size() == 1 && back.clouds[0].column == 1999 && back.clouds[0].row == 1999, "its last tile");
}

void Validation()
{
	const auto wrong = [](void (*change)(CoopSectorPage&)) {
		CoopSectorPage page = Page(Kind::Terrain, 0, 0);
		page.terrain = {BlownWall(1, 1), BlownWall(2, 1)};
		change(page);
		return Refused(page);
	};
	CHECK(!wrong([](CoopSectorPage&) {}), "the page itself is good");
	CHECK(wrong([](CoopSectorPage& p) { p.world.generation = 0; }) && wrong([](CoopSectorPage& p) { p.world.columns = 2001; }) &&
		wrong([](CoopSectorPage& p) { p.key.number = CoopSectorBlockPages; }) &&
		wrong([](CoopSectorPage& p) { p.key.kind = static_cast<Kind>(5); }) && wrong([](CoopSectorPage& p) { p.terrain.clear(); }),
		"no world, no such page, or nothing on it");
	CHECK(wrong([](CoopSectorPage& p) { std::swap(p.terrain[0], p.terrain[1]); }) &&
		wrong([](CoopSectorPage& p) { p.terrain[1] = p.terrain[0]; }), "tiles in order, each once");
	CHECK(wrong([](CoopSectorPage& p) { p.terrain[1].column = 16; }), "a tile of another block");
	CHECK(wrong([](CoopSectorPage& p) { p.terrain[1].layers = 4; p.terrain[1].pictures = {}; }),
		"a thing without its shadow");
	CHECK(wrong([](CoopSectorPage& p) { p.terrain[1].pictures[4] = {7}; }) &&
		wrong([](CoopSectorPage& p) { p.terrain[1].layers = 0; p.terrain[1].pictures = {}; }) &&
		wrong([](CoopSectorPage& p) { p.terrain[1].layers |= 64; }) &&
		wrong([](CoopSectorPage& p) { p.terrain[1].pictures[1].assign(33, 1); }), "layers that are not told, or not there");
	CHECK(wrong([](CoopSectorPage& p) { p.clouds.push_back({1, 1, 1, false, false}); }), "one kind of thing in a page");

	CoopSectorPage clouds = Page(Kind::Clouds, 0, 0);
	clouds.clouds = {{1, 1, 9, false, false}};
	CHECK(Refused(clouds), "a cloud stock does not have");
	CoopSectorPage corpses = Page(Kind::Corpses, 0, 0);
	corpses.corpses = {Body(1, 1)};
	corpses.corpses[0].x = 160 * CoopSectorCellUnits;
	CHECK(Refused(corpses), "a corpse outside the world");
	corpses.corpses[0] = Body(1, 1); corpses.corpses[0].head.fill('A');
	CHECK(Refused(corpses), "a name without an end");
	corpses.corpses[0] = Body(1, 1); corpses.corpses[0].head[20] = 'A';
	CHECK(Refused(corpses), "something behind the end of a name");
	corpses.corpses[0] = Body(1, 1); corpses.corpses[0].direction = 8;
	CHECK(Refused(corpses), "a ninth direction");
	CoopSectorPage items = Page(Kind::Items, 0, 0);
	items.items.assign(4, {1, 1, 5, 0, false});
	CHECK(Refused(items), "more items on a tile than stock draws");
	items.items = {{1, 1, 5, 0, false, 0}};
	CHECK(Refused(items), "a heap of nothing");

	// Every cut, and every byte too many.
	CoopSectorPage good = Page(Kind::Terrain, 0, 0), read;
	good.terrain = {BlownWall(1, 1), BlownWall(2, 1)};
	const std::vector<std::uint8_t> bytes = Written(good);
	const auto reads = [&](std::vector<std::uint8_t> told) { return ReadCoopSectorPage(good.key, told, read); };
	bool cut = false;
	for (std::size_t size = 0; size < bytes.size(); ++size)
		cut = cut || reads(std::vector<std::uint8_t>(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size)));
	std::vector<std::uint8_t> spoilt = bytes;
	spoilt.push_back(0);
	CHECK(!cut && !reads(spoilt), "only the whole page, and nothing behind it");
	// The number of columns, whether it is cut off, the count, a place past the block,
	// layers there are not, and more pictures than there are bytes.
	for (const auto& [at, value] : std::vector<std::pair<std::size_t, std::uint8_t>>{
			{14, 0xff}, {17, 2}, {18, 0}, {18, 3}, {19, 0xff}, {20, 16}, {22, 0}, {22, 0xff}, {23, 0xff}})
	{
		spoilt = bytes;
		spoilt[at] = value;
		CHECK(!reads(spoilt), "a spoilt page");
	}
	CHECK(!ReadCoopSectorPage(Key(Kind::Terrain, 14, 0), bytes, read) &&
		!ReadCoopSectorPage({Kind::Terrain, CoopSectorBlockPages}, bytes, read) &&
		!ReadCoopSectorPage(Key(Kind::Corpses, 0, 0), bytes, read) && !ReadCoopSectorPage({static_cast<Kind>(9), 0}, bytes, read) &&
		!read.count(), "bytes under a number that is not theirs");
	// Whatever the bytes are, nothing but a good page comes out.
	std::uint32_t dice = 12345;
	for (unsigned round = 0; round < 20000; ++round)
	{
		spoilt = bytes;
		for (unsigned changes = 0; changes < 3; ++changes)
		{
			dice = dice * 1664525u + 1013904223u;
			spoilt[(dice >> 8) % spoilt.size()] = static_cast<std::uint8_t>(dice >> 24);
		}
		CoopSectorPage any;
		for (const Kind kind : CoopSectorPageKinds)
			if (ReadCoopSectorPage(Key(kind, 0, 0), spoilt, any)) CHECK(ValidCoopSectorPage(any), "a page that makes sense");
	}
}

void Builder()
{
	CoopSectorPageBuilder builder(Drassen());
	builder.add(BlownWall(15, 15)); builder.add(BlownWall(16, 15));
	builder.add(CoopSectorCloud{15, 15, 1, false, false});
	Pages pages = builder.finish();
	CHECK(pages.size() == 3 && pages.count(Key(Kind::Terrain, 0, 0)) && pages.count(Key(Kind::Terrain, 1, 0)) &&
		pages.count(Key(Kind::Clouds, 0, 0)) && builder.finish().empty(), "a page for each kind and block");

	// A block where every tile changed, with so many pictures on each of its layers.
	const auto everyTile = [&](std::size_t pictures) {
		for (std::uint16_t row = 0; row < 16; ++row)
			for (std::uint16_t column = 0; column < 16; ++column)
			{
				CoopSectorTerrain tile;
				tile.column = column; tile.row = row; tile.layers = 63;
				for (auto& layer : tile.pictures) layer.assign(pictures, 1);
				builder.add(tile);
			}
		return builder.finish();
	};
	pages = everyTile(8);
	CHECK(pages.size() == 1 && !pages.begin()->second.cutOff && pages.begin()->second.count() == 256 &&
		!Refused(pages.begin()->second), "a block that is blown to pieces fits on its page");
	pages = everyTile(12);
	const std::vector<std::uint8_t> bytes = Written(pages.begin()->second);
	CHECK(pages.size() == 1 && pages.begin()->second.cutOff && pages.begin()->second.count() > 200 &&
		bytes.size() <= MaximumCoopSectorPageWireSize && bytes.size() > MaximumCoopSectorPageWireSize - 200 && bytes[17] == 1,
		"a full page is cut off, says so, and can still be told");
}

Pages Captured(const CoopSectorWorld& world, std::initializer_list<CoopSectorTerrain> tiles,
	std::initializer_list<CoopSectorCloud> clouds)
{
	CoopSectorPageBuilder builder(world);
	for (const auto& tile : tiles) builder.add(tile);
	for (const auto& cloud : clouds) builder.add(cloud);
	return builder.finish();
}

// One player: the server's book for them, their own copy, and what they draw.
struct Reader
{
	CoopBookPublisher book;
	CoopBookStore copy;
	CoopSectorPicture picture;
	TransportPeer line;

	explicit Reader(std::uint64_t connection) { line.value = connection; }
	// Sends up to so many pages and says how many went.
	unsigned take(const CoopSectorPictureBytes& told, unsigned most = 1000)
	{
		unsigned pages = 0;
		told.write(book);
		for (unsigned frame = 0; frame < 100; ++frame)
			book.flush(line, Epoch, [&](const std::uint8_t* bytes, std::size_t size) {
				if (pages == most) return false;
				++pages;
				CHECK(copy.receive(bytes, size, Epoch), "the client takes every page");
				return true;
			});
		return pages;
	}
	bool same(const Reader& other) const
	{
		if (picture.pages().size() != other.picture.pages().size()) return false;
		for (const auto& [key, page] : picture.pages())
		{
			const auto theirs = other.picture.pages().find(key);
			if (theirs == other.picture.pages().end() || Written(page) != Written(theirs->second)) return false;
		}
		return true;
	}
};

void Book()
{
	const auto told = std::make_unique<CoopSectorPictureBytes>();
	const auto ann = std::make_unique<Reader>(1), bob = std::make_unique<Reader>(2);
	CHECK(!told->set({}, {}) && !told->world().generation && ann->take(*told) == 0 && !ann->picture.read(ann->copy, Drassen()),
		"no world, no page");
	CHECK(told->set(Drassen(), {}) && ann->take(*told) == 1 && ann->picture.read(ann->copy, Drassen()) &&
		ann->picture.pages().empty() && ann->picture.serial() == 1,
		"of a sector that is as its map file says only the world is told");
	CHECK(told->set(Drassen(), Captured(Drassen(), {BlownWall(1, 1), BlownWall(100, 1)}, {{1, 1, 1, false, false}})) &&
		ann->take(*told) == 3 && ann->picture.read(ann->copy, Drassen()) && ann->picture.pages().size() == 3 &&
		ann->picture.serial() == 2 && !ann->picture.leftOut(), "three pages");
	CHECK(ann->picture.read(ann->copy, Drassen()) && ann->picture.serial() == 2 && ann->take(*told) == 0,
		"the same again is neither sent nor drawn again");
	CHECK(!ann->picture.read(ann->copy, Drassen(5)) && ann->picture.serial() == 2, "it is no picture of another world");

	// The cloud is gone, and a second wall fell in the first block.
	CHECK(told->set(Drassen(), Captured(Drassen(), {BlownWall(1, 1), BlownWall(2, 1), BlownWall(100, 1)}, {})) &&
		ann->take(*told) == 2 && ann->picture.read(ann->copy, Drassen()) && ann->picture.pages().size() == 2 &&
		ann->picture.pages().at(Key(Kind::Terrain, 0, 0)).terrain.size() == 2 &&
		ann->picture.pages().at(Key(Kind::Terrain, 6, 0)).terrain.size() == 1, "only what changed is sent");

	// Somebody who comes late gets the same picture, and draws nothing before it is whole.
	CHECK(bob->take(*told, 2) == 2 && !bob->picture.read(bob->copy, Drassen()), "two pages of three are no picture");
	CHECK(bob->take(*told) == 1 && bob->picture.read(bob->copy, Drassen()) && bob->same(*ann),
		"a player who joins late sees the same sector");
	// The connection breaks and comes back.
	bob->copy.disconnected();
	CHECK(!bob->picture.read(bob->copy, Drassen()) && bob->picture.pages().size() == 2, "without a line the old picture stays");
	bob->line.value = 3;
	CHECK(bob->take(*told) == 3 && bob->picture.read(bob->copy, Drassen()) && bob->same(*ann) && bob->picture.serial() == 2,
		"and all of it comes again");

	// A page the client cannot read is left out, and the rest is drawn.
	CHECK(ann->book.write(CoopBookChapter::SectorCorpses, 0, {1, 2, 3}), "nonsense");
	ann->book.flush(ann->line, Epoch, [&](const std::uint8_t* bytes, std::size_t size) {
		return ann->copy.receive(bytes, size, Epoch); });
	CHECK(ann->picture.read(ann->copy, Drassen()) && ann->picture.leftOut() == 1 && ann->picture.pages().size() == 2,
		"a page that makes no sense is left out");

	// Another sector: the pages of the first are of no use to anybody.
	CHECK(told->set(Drassen(5), Captured(Drassen(5), {}, {{9, 9, 2, false, false}})) && ann->take(*told, 3) == 3 &&
		!ann->picture.read(ann->copy, Drassen(5)), "a new world is told as a whole");
	CHECK(ann->take(*told) == 2 && ann->picture.read(ann->copy, Drassen(5)) && ann->picture.pages().size() == 1 &&
		ann->picture.world() == Drassen(5) && !ann->picture.leftOut(), "and drawn as one");
	const Pages foreign = Captured(Drassen(4), {}, {{9, 9, 2, false, false}});
	CHECK(!told->set(Drassen(5), foreign) && told->world() == Drassen(5) && ann->take(*told) == 0,
		"a page of the sector before is not told, and what was told stays");

	CoopSectorPictureBytes::takeAway(ann->book);
	ann->book.flush(ann->line, Epoch, [&](const std::uint8_t* bytes, std::size_t size) {
		return ann->copy.receive(bytes, size, Epoch); });
	CHECK(!ann->picture.read(ann->copy, Drassen(5)), "on the map there is no sector to look at");

	// The next campaign of the evening: a world of the same number, with as many pages.
	CoopSectorPicture shown;
	for (std::uint8_t campaign = 1; campaign <= 2; ++campaign)
	{
		CoopBookPublisher book;
		CoopBookStore copy;
		CHECK(told->set(Drassen(), Captured(Drassen(), {}, {{9, 9, campaign, false, false}})), "a cloud");
		told->write(book);
		book.flush(ann->line, Epoch + campaign, [&](const std::uint8_t* bytes, std::size_t size) {
			return copy.receive(bytes, size, Epoch + campaign); });
		CHECK(shown.read(copy, Drassen()) && shown.serial() == campaign && shown.pages().size() == 1 &&
			shown.pages().begin()->second.clouds[0].type == campaign, "another session shows its own picture");
	}
}
}

int main()
{
	Codec();
	Validation();
	Builder();
	Book();
	if (failures) return 1;
	std::printf("co-op sector picture tests passed\n");
	return 0;
}
