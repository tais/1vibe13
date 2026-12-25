#include "CoopSectorPicture.h"
#include <cstdio>
#include <cstring>
#include <string>

using namespace CoopSession;
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)

using Kind = CoopSectorPageKind;
using Pages = std::map<CoopSectorPageKey, CoopSectorPage>;

CoopSectorWorld Drassen(std::uint64_t generation = 4)
{
	CoopSectorWorld world;
	world.generation = generation; world.x = 13; world.y = 4; world.z = 0; world.columns = 160; world.rows = 150;
	return world;
}

CoopSectorPage Page(Kind kind, std::uint8_t blockColumn, std::uint8_t blockRow)
{
	CoopSectorPage page;
	page.sessionEpoch = 7; page.revision = 3; page.world = Drassen();
	page.key = {kind, blockColumn, blockRow};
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

bool Refused(CoopSectorPage page)
{
	std::vector<std::uint8_t> bytes;
	return !EncodeCoopSectorPage(page, bytes) && bytes.empty();
}

CoopSectorPage RoundTrip(const CoopSectorPage& page, std::size_t size)
{
	std::vector<std::uint8_t> bytes, again;
	CoopSectorPage decoded;
	CHECK(EncodeCoopSectorPage(page, bytes) && bytes.size() == size, "a page has the size of its entries");
	CHECK(DecodeCoopSectorPage(bytes.data(), bytes.size(), decoded) && EncodeCoopSectorPage(decoded, again) && again == bytes,
		"a page comes back as it was");
	return decoded;
}

void Codec()
{
	CoopSectorPage terrain = Page(Kind::Terrain, 4, 1);
	terrain.terrain = {BlownWall(128, 32), BlownWall(159, 63)};
	CoopSectorPage back = RoundTrip(terrain, 48 + 2 * (3 + 1 + 4 + 1 + 1));
	CHECK(back.terrain.size() == 2 && back.terrain[1].column == 159 && back.terrain[1].row == 63 &&
		back.terrain[1].layers == 14 && back.terrain[1].pictures[1] == std::vector<std::uint16_t>({0x0123, 600}) &&
		back.terrain[1].pictures[2].empty() && back.world == terrain.world && back.revision == 3, "changed tiles");
	std::vector<std::uint8_t> bytes;
	CHECK(EncodeCoopSectorPage(terrain, bytes) && bytes[0] == 'J' && bytes[1] == '2' && bytes[2] == 'S' && bytes[3] == 'P' &&
		bytes[4] + bytes[5] * 256 == CurrentProtocolVersion && bytes[6] == 1 && bytes[7] == 1 && bytes[8] == 7 &&
		bytes[16] == 3 && bytes[24] == 4 && bytes[32] == 13 && bytes[34] == 4 && bytes[36] == 0 && bytes[37] == 0 &&
		bytes[38] == 4 && bytes[39] == 1 && bytes[40] == 2 && bytes[42] == 160 && bytes[44] == 150 &&
		bytes[48] == 0 && bytes[49] == 0 && bytes[50] == 14 && bytes[51] == 2 && bytes[52] == 0x23 && bytes[53] == 0x01,
		"the header and the first tile, low byte first");

	CoopSectorPage clouds = Page(Kind::Clouds, 0, 0);
	clouds.clouds = {{3, 2, 5, false, true}, {3, 2, 1, true, false}, {4, 2, 8, false, false}};
	back = RoundTrip(clouds, 48 + 3 * 4);
	CHECK(back.clouds.size() == 3 && back.clouds[0].thinning && !back.clouds[0].onRoof && back.clouds[1].onRoof &&
		back.clouds[2].type == 8, "clouds, on the ground before the roof");

	CoopSectorPage corpses = Page(Kind::Corpses, 1, 0);
	corpses.corpses = {Body(40, 3), Body(40, 3)};
	back = RoundTrip(corpses, 48 + 2 * 144);
	CHECK(back.corpses.size() == 2 && back.corpses[1].x == 40 * 160 + 80 && back.corpses[1].height == -3 &&
		back.corpses[1].fourDirections && !back.corpses[1].wreck && std::strcmp(back.corpses[1].head.data(), "BROWNHEAD") == 0 &&
		back.corpses[1].skin[0] == 0, "two people who fell on one tile");

	CoopSectorPage items = Page(Kind::Items, 0, 0);
	items.items = {{1, 1, 1100, 0, false}, {1, 1, 1100, 12, false}, {1, 1, 5, 0, false}, {1, 1, 70, 0, true}};
	back = RoundTrip(items, 48 + 4 * 8);
	CHECK(back.items.size() == 4 && back.items[1].item == 1100 && back.items[1].height == 12 && back.items[3].onRoof,
		"a pile, and something on the roof above it");

	CoopSectorPage empty = Page(Kind::Clouds, 0, 0);
	CHECK(RoundTrip(empty, 48).count() == 0, "an empty page says that nothing is left");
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
	CHECK(wrong([](CoopSectorPage& p) { p.revision = 0; }) && wrong([](CoopSectorPage& p) { p.sessionEpoch = 0; }) &&
		wrong([](CoopSectorPage& p) { p.world.generation = 0; }) && wrong([](CoopSectorPage& p) { p.world.columns = 2001; }) &&
		wrong([](CoopSectorPage& p) { p.key.blockColumn = 5; }), "no session, revision, world, or a block outside it");
	CHECK(wrong([](CoopSectorPage& p) { std::swap(p.terrain[0], p.terrain[1]); }) &&
		wrong([](CoopSectorPage& p) { p.terrain[1] = p.terrain[0]; }), "tiles in order, each once");
	CHECK(wrong([](CoopSectorPage& p) { p.terrain[1].column = 32; }), "a tile of another block");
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

	// Every cut, and every byte too many.
	CoopSectorPage good = Page(Kind::Terrain, 0, 0), decoded;
	good.terrain = {BlownWall(1, 1), BlownWall(2, 1)};
	std::vector<std::uint8_t> bytes;
	CHECK(EncodeCoopSectorPage(good, bytes), "a good page");
	bool cut = false;
	for (std::size_t size = 0; size < bytes.size(); ++size) cut = cut || DecodeCoopSectorPage(bytes.data(), size, decoded);
	bytes.push_back(0);
	CHECK(!cut && !DecodeCoopSectorPage(bytes.data(), bytes.size(), decoded) &&
		!DecodeCoopSectorPage(nullptr, bytes.size(), decoded), "only the whole page, and nothing behind it");
	bytes.pop_back();
	for (const std::size_t at : {std::size_t{0}, std::size_t{4}, std::size_t{6}, std::size_t{7}, std::size_t{37}, std::size_t{46}})
	{
		std::vector<std::uint8_t> spoilt = bytes;
		spoilt[at] ^= 0x40;
		CHECK(!DecodeCoopSectorPage(spoilt.data(), spoilt.size(), decoded), "a spoilt header");
	}
	bytes[48] = 32;
	CHECK(!DecodeCoopSectorPage(bytes.data(), bytes.size(), decoded) && !decoded.count(), "a place past the block");
}

void Builder()
{
	CoopSectorPageBuilder builder;
	builder.add(BlownWall(31, 31)); builder.add(BlownWall(32, 31));
	builder.add(CoopSectorCloud{31, 31, 1, false, false});
	Pages pages = builder.finish();
	CHECK(pages.size() == 3 && pages.count({Kind::Terrain, 0, 0}) && pages.count({Kind::Terrain, 1, 0}) &&
		pages.count({Kind::Clouds, 0, 0}) && builder.finish().empty(), "a page for each kind and block");

	// A block where every picture of every tile changed is more than a page.
	for (std::uint16_t row = 0; row < 32; ++row)
		for (std::uint16_t column = 0; column < 32; ++column)
		{
			CoopSectorTerrain tile;
			tile.column = column; tile.row = row; tile.layers = 63;
			for (auto& layer : tile.pictures) layer.assign(8, 1);
			builder.add(tile);
		}
	pages = builder.finish();
	CoopSectorPage& page = pages.begin()->second;
	page.sessionEpoch = 1; page.revision = 1; page.world = Drassen();
	std::vector<std::uint8_t> bytes;
	CHECK(pages.size() == 1 && page.cutOff && page.count() > 400 && EncodeCoopSectorPage(page, bytes) &&
		bytes.size() <= MaximumCoopSectorPageWireSize && bytes.size() > MaximumCoopSectorPageWireSize - 200 && bytes[37] == 1,
		"a full page is cut off, says so, and can still be sent");
}

Pages Captured(std::initializer_list<CoopSectorTerrain> tiles, std::initializer_list<CoopSectorCloud> clouds)
{
	CoopSectorPageBuilder builder;
	for (const auto& tile : tiles) builder.add(tile);
	for (const auto& cloud : clouds) builder.add(cloud);
	return builder.finish();
}

// What a player with this connection is sent, one page after the other.
std::vector<CoopSectorPage> Sent(const CoopSectorPictureLedger& ledger, std::uint64_t& have)
{
	std::vector<CoopSectorPage> pages;
	while (const auto* next = ledger.next(have))
	{
		CoopSectorPage page;
		CHECK(DecodeCoopSectorPage(next->bytes.data(), next->bytes.size(), page) && page.revision > have,
			"every page is sendable, and newer than the one before");
		have = next->page.revision;
		pages.push_back(std::move(page));
	}
	return pages;
}

void LedgerAndStore()
{
	CoopSectorPictureLedger ledger;
	CoopSectorPictureStore store, late;
	CHECK(!ledger.observe(Drassen(), {}) && ledger.beginSession(7) && !ledger.beginSession(8), "one session");
	const auto take = [](CoopSectorPictureStore& to, std::vector<CoopSectorPage> pages) {
		bool all = true;
		for (CoopSectorPage& page : pages) all = all && to.accept(std::move(page)) == CoopSectorPictureStore::Result::Accepted;
		return all;
	};
	std::uint64_t have = 0;
	CHECK(ledger.observe(Drassen(), {}) && !ledger.next(0) && ledger.revision() == 0,
		"nothing changed since the map file: nothing to send");
	CHECK(ledger.observe(Drassen(), Captured({BlownWall(1, 1), BlownWall(100, 1)}, {{1, 1, 1, false, false}})) &&
		ledger.revision() == 3, "three pages");
	CHECK(take(store, Sent(ledger, have)) && store.pages().size() == 3 && store.boundTo(7, Drassen()) &&
		!store.boundTo(8, Drassen()) && !store.boundTo(7, Drassen(5)) && !store.boundTo(7, {}), "the pages of this world");
	const std::uint64_t serial = store.serial();
	CHECK(ledger.observe(Drassen(), Captured({BlownWall(1, 1), BlownWall(100, 1)}, {{1, 1, 1, false, false}})) &&
		ledger.revision() == 3 && !ledger.next(have), "the same again is not sent again");

	// The cloud is gone, and a second wall fell in the first block.
	CHECK(ledger.observe(Drassen(), Captured({BlownWall(1, 1), BlownWall(2, 1), BlownWall(100, 1)}, {})) &&
		ledger.revision() == 5, "two pages changed");
	std::vector<CoopSectorPage> news = Sent(ledger, have);
	CHECK(news.size() == 2 && news[0].terrain.size() == 2 && news[1].key.kind == Kind::Clouds && !news[1].count(),
		"only what changed, and an empty page for what is gone");
	CHECK(take(store, news) && store.pages().size() == 3 && store.serial() == serial + 2 &&
		store.pages().at({Kind::Clouds, 0, 0}).clouds.empty() && store.pages().at({Kind::Terrain, 0, 0}).terrain.size() == 2 &&
		store.pages().at({Kind::Terrain, 3, 0}).revision == 2, "the page that did not change stays");
	CHECK(ledger.observe(Drassen(), Captured({BlownWall(1, 1), BlownWall(2, 1), BlownWall(100, 1)}, {})) && ledger.revision() == 5,
		"an empty page is told once");

	// Somebody who comes late gets the same picture.
	std::uint64_t nothing = 0;
	CHECK(take(late, Sent(ledger, nothing)) && late.pages().size() == store.pages().size() && nothing == have,
		"a player who joins late has every page");
	bool same = true;
	for (const auto& [key, page] : store.pages())
	{
		std::vector<std::uint8_t> mine, theirs;
		same = same && EncodeCoopSectorPage(page, mine) && EncodeCoopSectorPage(late.pages().at(key), theirs) && mine == theirs;
	}
	CHECK(same, "and sees the same sector");
	// The server took the player off its list and begins again.
	nothing = 0;
	bool ignored = true;
	for (CoopSectorPage& page : Sent(ledger, nothing))
		ignored = ignored && store.accept(std::move(page)) == CoopSectorPictureStore::Result::Ignored;
	CHECK(ignored && store.serial() == serial + 2, "pages a client has already change nothing");

	CoopSectorPage old = store.pages().at({Kind::Terrain, 0, 0});
	old.revision = 1;
	CHECK(store.accept(CoopSectorPage(old)) == CoopSectorPictureStore::Result::Invalid, "a page never goes back");
	old.sessionEpoch = 8; old.revision = 99;
	CHECK(store.accept(CoopSectorPage(old)) == CoopSectorPictureStore::Result::Invalid, "a page of another session");

	// Another sector: the pages of the first are of no use to anybody.
	CHECK(ledger.observe(Drassen(5), Captured({}, {{9, 9, 2, false, false}})) && ledger.pages() == 1 && ledger.revision() == 6,
		"a new world starts with its own pages");
	CHECK(take(store, Sent(ledger, have)) && store.pages().size() == 1 && store.boundTo(7, Drassen(5)) && have == 6,
		"and so does the client");
	old = Page(Kind::Terrain, 0, 0); old.revision = 7;
	CHECK(store.accept(CoopSectorPage(old)) == CoopSectorPictureStore::Result::Ignored && store.pages().size() == 1,
		"a page of the sector before");
	CHECK(ledger.observe(Drassen(6), {}) && !ledger.next(0), "a sector as its map file says needs no page");
	store.clear();
	CHECK(store.pages().empty() && !store.boundTo(7, Drassen(5)), "a client that starts again has nothing");
	ledger.clear();
	CHECK(!ledger.next(0) && ledger.beginSession(9), "the next session");
}
}

int main()
{
	Codec();
	Validation();
	Builder();
	LedgerAndStore();
	if (failures) return 1;
	std::printf("co-op sector picture tests passed\n");
	return 0;
}
