#ifndef MULTIPLAYER_COOP_SECTOR_PICTURE_H
#define MULTIPLAYER_COOP_SECTOR_PICTURE_H

#include "CoopBook.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <tuple>
#include <utility>
#include <vector>

namespace CoopSession
{
// What a sector looks like now, where that is not what its map file says: walls
// blown away and everything else that changed, clouds, corpses, and the items
// that lie in sight. Without it a client goes on drawing the untouched map.
//
// It lies in the shared book (CoopBook.h), one chapter for each kind of thing. A
// page is one block of tiles, always complete, so a changed page replaces the one
// before it. The last page of the last chapter only names the world: whoever has it
// has all the others, because pages go out by number.
enum class CoopSectorPageKind : std::uint8_t
{
	Terrain = 1,	// tiles whose pictures are no longer the map's
	Clouds = 2,		// smoke, gas and fire
	Corpses = 3,
	Items = 4
};
inline constexpr std::array<CoopSectorPageKind, 4> CoopSectorPageKinds{{CoopSectorPageKind::Terrain,
	CoopSectorPageKind::Clouds, CoopSectorPageKind::Corpses, CoopSectorPageKind::Items}};

constexpr CoopBookChapter CoopSectorChapter(CoopSectorPageKind kind) noexcept
{
	switch (kind)
	{
		case CoopSectorPageKind::Terrain: return CoopBookChapter::SectorTerrain;
		case CoopSectorPageKind::Clouds: return CoopBookChapter::SectorClouds;
		case CoopSectorPageKind::Corpses: return CoopBookChapter::SectorCorpses;
		case CoopSectorPageKind::Items: return CoopBookChapter::SectorItems;
	}
	return CoopBookChapter::None;
}

// The layers of a tile as the map file has them.
enum class CoopSectorLayer : std::uint8_t { Land, Objects, Structures, Shadows, Roof, OnRoof };
inline constexpr std::size_t CoopSectorLayers = 6;

// A world is cut into at most this many blocks a side. On maps of stock's size a
// block is 16 tiles a side: there a page has room for every tile of it, and one
// changed tile sends little else again.
inline constexpr std::uint16_t CoopSectorBlocksPerSide = 15;
inline constexpr unsigned LeastCoopSectorBlockSide = 16;
inline constexpr unsigned CoopSectorBlockPages = CoopSectorBlocksPerSide * CoopSectorBlocksPerSide;
inline constexpr std::uint8_t CoopSectorWholePage = 255;
// The largest world the tactical snapshot accepts (columns and rows).
inline constexpr std::uint16_t MaximumCoopSectorWorldSide = 2000;
inline constexpr std::size_t CoopSectorWorldWireSize = 17;
inline constexpr std::size_t CoopSectorPageHeaderWireSize = CoopSectorWorldWireSize + 3;
// A page with more to tell than the book's pages hold is cut off and says so: the
// clients then keep the map's own picture of the rest.
inline constexpr std::size_t MaximumCoopSectorPageWireSize = MaximumCoopBookPageBytes;
inline constexpr std::size_t MaximumCoopSectorLayerPictures = 32;
inline constexpr std::size_t MaximumCoopSectorItemsPerTile = 3; // stock draws no more
inline constexpr std::size_t CoopSectorCloudWireSize = 4;
inline constexpr std::size_t CoopSectorCorpseWireSize = 137;
inline constexpr std::size_t CoopSectorItemWireSize = 7;
inline constexpr std::uint8_t CoopSectorCloudTypes = 8; // stock's own numbers, from 1
inline constexpr std::size_t CoopSectorPaletteNameSize = 30;
inline constexpr std::uint32_t CoopSectorCellUnits = 160; // a tile is 10 cells of 16 parts

struct CoopSectorWorld
{
	std::uint64_t generation = 0;
	std::int16_t x = 0, y = 0;
	std::int8_t z = 0;
	std::uint16_t columns = 0, rows = 0;
};

inline bool operator==(const CoopSectorWorld& a, const CoopSectorWorld& b) noexcept
{
	return a.generation == b.generation && a.x == b.x && a.y == b.y && a.z == b.z &&
		a.columns == b.columns && a.rows == b.rows;
}

// Every picture on this tile's changed layers. An empty layer has none left.
struct CoopSectorTerrain
{
	std::uint16_t column = 0, row = 0;
	std::uint8_t layers = 0; // one bit for each CoopSectorLayer told here
	std::array<std::vector<std::uint16_t>, CoopSectorLayers> pictures;
};

struct CoopSectorCloud
{
	std::uint16_t column = 0, row = 0;
	std::uint8_t type = 0;
	bool onRoof = false;
	bool thinning = false; // stock's smaller picture of a cloud's last turn
};

using CoopSectorPaletteName = std::array<char, CoopSectorPaletteNameSize>;
struct CoopSectorCorpse
{
	std::uint16_t column = 0, row = 0;
	std::uint32_t x = 0, y = 0; // where it lies, in sixteenths of a cell
	std::uint8_t type = 0, body = 0, direction = 0; // stock's own numbers
	std::uint8_t camouflage = 0; // none, jungle, stealth, urban, desert, snow
	std::int16_t height = 0;
	bool onRoof = false, wreck = false, fourDirections = false;
	CoopSectorPaletteName head{}, trousers{}, vest{}, skin{};
};
inline constexpr std::uint8_t LastCoopSectorCamouflage = 5;

struct CoopSectorItem
{
	std::uint16_t column = 0, row = 0;
	std::uint16_t item = 0;
	std::uint8_t height = 0;
	bool onRoof = false;
	// How many of them lie in one heap: stock's overhead map says so.
	std::uint8_t count = 1;
};

struct CoopSectorPageKey
{
	CoopSectorPageKind kind = CoopSectorPageKind::Terrain;
	std::uint8_t number = 0; // of the block, row by row
};

inline bool operator<(const CoopSectorPageKey& a, const CoopSectorPageKey& b) noexcept
{
	return std::make_tuple(a.kind, a.number) < std::make_tuple(b.kind, b.number);
}
inline bool operator==(const CoopSectorPageKey& a, const CoopSectorPageKey& b) noexcept
{
	return a.kind == b.kind && a.number == b.number;
}

struct CoopSectorPage
{
	CoopSectorWorld world;
	CoopSectorPageKey key;
	bool cutOff = false;
	// Only the list of the page's kind is used. Terrain, clouds and corpses are
	// by row and column (corpses of one tile in stock's own order); items too, in
	// the order of the pile.
	std::vector<CoopSectorTerrain> terrain;
	std::vector<CoopSectorCloud> clouds;
	std::vector<CoopSectorCorpse> corpses;
	std::vector<CoopSectorItem> items;

	std::size_t count() const noexcept
	{
		return terrain.size() + clouds.size() + corpses.size() + items.size();
	}
};
using CoopSectorPages = std::map<CoopSectorPageKey, CoopSectorPage>;

inline bool ValidCoopSectorWorld(const CoopSectorWorld& world) noexcept
{
	return world.generation && world.columns && world.rows && world.columns <= MaximumCoopSectorWorldSide &&
		world.rows <= MaximumCoopSectorWorldSide;
}

inline std::uint16_t CoopSectorBlockSide(const CoopSectorWorld& world) noexcept
{
	const unsigned longer = (std::max)(world.columns, world.rows);
	return static_cast<std::uint16_t>((std::max)(LeastCoopSectorBlockSide, (longer + CoopSectorBlocksPerSide - 1) / CoopSectorBlocksPerSide));
}

inline std::uint8_t CoopSectorBlockOf(const CoopSectorWorld& world, std::uint16_t column, std::uint16_t row) noexcept
{
	const std::uint16_t side = CoopSectorBlockSide(world);
	return static_cast<std::uint8_t>(row / side * CoopSectorBlocksPerSide + column / side);
}

inline bool ValidCoopSectorPaletteName(const CoopSectorPaletteName& name) noexcept
{
	std::size_t length = 0;
	for (; length < name.size() && name[length]; ++length)
		if (name[length] < 0x20 || name[length] > 0x7e) return false;
	if (length == name.size()) return false;
	return std::all_of(name.begin() + static_cast<std::ptrdiff_t>(length), name.end(), [](char at) { return at == 0; });
}

inline std::size_t CoopSectorTerrainWireSize(const CoopSectorTerrain& tile) noexcept
{
	std::size_t size = 3;
	for (std::size_t layer = 0; layer < CoopSectorLayers; ++layer)
		if (tile.layers & (1u << layer)) size += 1 + tile.pictures[layer].size() * 2;
	return size;
}

inline bool ValidCoopSectorTerrain(const CoopSectorTerrain& tile) noexcept
{
	constexpr std::uint8_t Structures = 1u << static_cast<unsigned>(CoopSectorLayer::Structures);
	constexpr std::uint8_t Shadows = 1u << static_cast<unsigned>(CoopSectorLayer::Shadows);
	if (!tile.layers || tile.layers >= (1u << CoopSectorLayers) ||
		// Stock's calls add and take away a thing's shadow with it.
		((tile.layers & Structures) != 0) != ((tile.layers & Shadows) != 0)) return false;
	for (std::size_t layer = 0; layer < CoopSectorLayers; ++layer)
		if (tile.pictures[layer].size() > MaximumCoopSectorLayerPictures ||
			(!(tile.layers & (1u << layer)) && !tile.pictures[layer].empty())) return false;
	return true;
}

inline bool ValidCoopSectorCorpse(const CoopSectorCorpse& corpse, const CoopSectorWorld& world) noexcept
{
	return corpse.type && corpse.direction < 8 && corpse.camouflage <= LastCoopSectorCamouflage &&
		corpse.x < world.columns * CoopSectorCellUnits && corpse.y < world.rows * CoopSectorCellUnits &&
		ValidCoopSectorPaletteName(corpse.head) && ValidCoopSectorPaletteName(corpse.trousers) &&
		ValidCoopSectorPaletteName(corpse.vest) && ValidCoopSectorPaletteName(corpse.skin);
}

inline bool ValidCoopSectorPage(const CoopSectorPage& page) noexcept
{
	const CoopSectorPageKind kind = page.key.kind;
	if (!ValidCoopSectorWorld(page.world) || kind < CoopSectorPageKind::Terrain || kind > CoopSectorPageKind::Items ||
		page.key.number >= CoopSectorBlockPages || !page.count() ||
		(kind != CoopSectorPageKind::Terrain && !page.terrain.empty()) ||
		(kind != CoopSectorPageKind::Clouds && !page.clouds.empty()) ||
		(kind != CoopSectorPageKind::Corpses && !page.corpses.empty()) ||
		(kind != CoopSectorPageKind::Items && !page.items.empty())) return false;
	std::size_t size = CoopSectorPageHeaderWireSize;
	const auto inBlock = [&](const auto& entry) {
		return entry.column < page.world.columns && entry.row < page.world.rows &&
			CoopSectorBlockOf(page.world, entry.column, entry.row) == page.key.number;
	};
	const auto place = [](const auto& entry) { return std::make_tuple(entry.row, entry.column); };
	const auto placeAndLevel = [](const auto& entry) { return std::make_tuple(entry.row, entry.column, entry.onRoof); };
	for (std::size_t i = 0; i < page.terrain.size(); ++i)
	{
		const CoopSectorTerrain& tile = page.terrain[i];
		if (!inBlock(tile) || !ValidCoopSectorTerrain(tile) || (i && !(place(page.terrain[i - 1]) < place(tile)))) return false;
		size += CoopSectorTerrainWireSize(tile);
	}
	for (std::size_t i = 0; i < page.clouds.size(); ++i)
	{
		const CoopSectorCloud& cloud = page.clouds[i];
		if (!inBlock(cloud) || !cloud.type || cloud.type > CoopSectorCloudTypes ||
			(i && !(placeAndLevel(page.clouds[i - 1]) < placeAndLevel(cloud)))) return false;
	}
	for (std::size_t i = 0; i < page.corpses.size(); ++i)
	{
		const CoopSectorCorpse& corpse = page.corpses[i];
		if (!inBlock(corpse) || !ValidCoopSectorCorpse(corpse, page.world) ||
			(i && place(corpse) < place(page.corpses[i - 1]))) return false;
	}
	for (std::size_t i = 0; i < page.items.size(); ++i)
	{
		const CoopSectorItem& item = page.items[i];
		if (!inBlock(item) || !item.item || !item.count || item.height > INT8_MAX ||
			(i && placeAndLevel(item) < placeAndLevel(page.items[i - 1])) ||
			(i >= MaximumCoopSectorItemsPerTile &&
				placeAndLevel(page.items[i - MaximumCoopSectorItemsPerTile]) == placeAndLevel(item))) return false;
	}
	size += page.clouds.size() * CoopSectorCloudWireSize + page.corpses.size() * CoopSectorCorpseWireSize +
		page.items.size() * CoopSectorItemWireSize;
	return size <= MaximumCoopSectorPageWireSize;
}

inline void WriteCoopSectorWorld(const CoopSectorWorld& world, CoopBookWriter& output)
{
	output.u64(world.generation); output.i16(world.x); output.i16(world.y); output.i8(world.z);
	output.u16(world.columns); output.u16(world.rows);
}

inline bool ReadCoopSectorWorld(CoopBookReader& input, CoopSectorWorld& output) noexcept
{
	CoopSectorWorld world;
	world.generation = input.u64(); world.x = input.i16(); world.y = input.i16(); world.z = input.i8();
	world.columns = input.u16(); world.rows = input.u16();
	if (!input.ok() || !ValidCoopSectorWorld(world)) return false;
	output = world;
	return true;
}

// The bytes of a page for the book. False, and nothing written, for an invalid one.
inline bool WriteCoopSectorPage(const CoopSectorPage& page, CoopBookWriter& output)
{
	if (!ValidCoopSectorPage(page)) return false;
	const std::uint16_t side = CoopSectorBlockSide(page.world);
	const auto place = [&](const auto& entry) {
		output.u8(static_cast<std::uint8_t>(entry.column % side)); output.u8(static_cast<std::uint8_t>(entry.row % side));
	};
	WriteCoopSectorWorld(page.world, output);
	output.flag(page.cutOff);
	output.u16(static_cast<std::uint16_t>(page.count()));
	for (const CoopSectorTerrain& tile : page.terrain)
	{
		place(tile);
		output.u8(tile.layers);
		for (std::size_t layer = 0; layer < CoopSectorLayers; ++layer)
		{
			if (!(tile.layers & (1u << layer))) continue;
			output.u8(static_cast<std::uint8_t>(tile.pictures[layer].size()));
			for (const std::uint16_t picture : tile.pictures[layer]) output.u16(picture);
		}
	}
	for (const CoopSectorCloud& cloud : page.clouds)
	{
		place(cloud);
		output.u8(cloud.type);
		output.u8(static_cast<std::uint8_t>((cloud.onRoof ? 1u : 0u) | (cloud.thinning ? 2u : 0u)));
	}
	for (const CoopSectorCorpse& corpse : page.corpses)
	{
		place(corpse);
		output.u8(static_cast<std::uint8_t>((corpse.onRoof ? 1u : 0u) | (corpse.wreck ? 2u : 0u) | (corpse.fourDirections ? 4u : 0u)));
		output.u8(corpse.camouflage); output.u8(corpse.type); output.u8(corpse.body); output.u8(corpse.direction);
		output.u32(corpse.x); output.u32(corpse.y); output.i16(corpse.height);
		for (const auto* name : {&corpse.head, &corpse.trousers, &corpse.vest, &corpse.skin})
			for (const char letter : *name) output.u8(static_cast<std::uint8_t>(letter));
	}
	for (const CoopSectorItem& item : page.items)
	{
		place(item);
		output.u16(item.item); output.u8(item.height); output.flag(item.onRoof); output.u8(item.count);
	}
	return true;
}

// Leaves output alone when the bytes are not one whole valid page of this kind and number.
inline bool ReadCoopSectorPage(CoopSectorPageKey key, const std::vector<std::uint8_t>& bytes, CoopSectorPage& output)
{
	if (key.number >= CoopSectorBlockPages) return false;
	CoopBookReader input(bytes);
	CoopSectorPage page;
	page.key = key;
	if (!ReadCoopSectorWorld(input, page.world)) return false;
	page.cutOff = input.flag();
	const std::size_t count = input.count(4);
	const std::uint16_t side = CoopSectorBlockSide(page.world);
	const auto place = [&](auto& entry) {
		const std::uint8_t column = input.u8(), row = input.u8();
		if (column >= side || row >= side) return false;
		entry.column = static_cast<std::uint16_t>(key.number % CoopSectorBlocksPerSide * side + column);
		entry.row = static_cast<std::uint16_t>(key.number / CoopSectorBlocksPerSide * side + row);
		return true;
	};
	for (std::size_t i = 0; i < count && input.ok(); ++i)
	{
		switch (key.kind)
		{
			case CoopSectorPageKind::Terrain:
			{
				CoopSectorTerrain tile;
				if (!place(tile)) return false;
				tile.layers = input.u8();
				for (std::size_t layer = 0; layer < CoopSectorLayers; ++layer)
				{
					if (!(tile.layers & (1u << layer))) continue;
					const std::size_t pictures = input.u8();
					if (pictures > MaximumCoopSectorLayerPictures) return false;
					for (std::size_t picture = 0; picture < pictures; ++picture) tile.pictures[layer].push_back(input.u16());
				}
				page.terrain.push_back(std::move(tile));
				break;
			}
			case CoopSectorPageKind::Clouds:
			{
				CoopSectorCloud cloud;
				if (!place(cloud)) return false;
				cloud.type = input.u8();
				const std::uint8_t flags = input.u8();
				if (flags > 3) return false;
				cloud.onRoof = (flags & 1) != 0; cloud.thinning = (flags & 2) != 0;
				page.clouds.push_back(cloud);
				break;
			}
			case CoopSectorPageKind::Corpses:
			{
				CoopSectorCorpse corpse;
				if (!place(corpse)) return false;
				const std::uint8_t flags = input.u8();
				if (flags > 7) return false;
				corpse.onRoof = (flags & 1) != 0; corpse.wreck = (flags & 2) != 0; corpse.fourDirections = (flags & 4) != 0;
				corpse.camouflage = input.u8(); corpse.type = input.u8(); corpse.body = input.u8(); corpse.direction = input.u8();
				corpse.x = input.u32(); corpse.y = input.u32(); corpse.height = input.i16();
				for (auto* name : {&corpse.head, &corpse.trousers, &corpse.vest, &corpse.skin})
					for (char& letter : *name) letter = static_cast<char>(input.u8());
				page.corpses.push_back(corpse);
				break;
			}
			case CoopSectorPageKind::Items:
			{
				CoopSectorItem item;
				if (!place(item)) return false;
				item.item = input.u16(); item.height = input.u8(); item.onRoof = input.flag(); item.count = input.u8();
				page.items.push_back(item);
				break;
			}
			default: return false;
		}
	}
	if (!input.done() || !ValidCoopSectorPage(page)) return false;
	output = std::move(page);
	return true;
}

// Puts things found in the world into pages, in the order of the world's tiles.
// A page that is full takes no more and says that it is cut off.
class CoopSectorPageBuilder
{
public:
	explicit CoopSectorPageBuilder(const CoopSectorWorld& world) noexcept : world_(world) {}
	void add(const CoopSectorTerrain& tile)
	{
		if (Room* room = roomFor(CoopSectorPageKind::Terrain, tile, CoopSectorTerrainWireSize(tile)))
			room->page.terrain.push_back(tile);
	}
	void add(const CoopSectorCloud& cloud)
	{
		if (Room* room = roomFor(CoopSectorPageKind::Clouds, cloud, CoopSectorCloudWireSize)) room->page.clouds.push_back(cloud);
	}
	void add(const CoopSectorCorpse& corpse)
	{
		if (Room* room = roomFor(CoopSectorPageKind::Corpses, corpse, CoopSectorCorpseWireSize))
			room->page.corpses.push_back(corpse);
	}
	void add(const CoopSectorItem& item)
	{
		if (Room* room = roomFor(CoopSectorPageKind::Items, item, CoopSectorItemWireSize)) room->page.items.push_back(item);
	}
	CoopSectorPages finish()
	{
		CoopSectorPages pages;
		for (auto& entry : rooms_) pages.emplace(entry.first, std::move(entry.second.page));
		rooms_.clear();
		return pages;
	}
private:
	struct Room
	{
		CoopSectorPage page;
		std::size_t size = CoopSectorPageHeaderWireSize;
	};
	template <typename Entry>
	Room* roomFor(CoopSectorPageKind kind, const Entry& entry, std::size_t size)
	{
		const CoopSectorPageKey key{kind, CoopSectorBlockOf(world_, entry.column, entry.row)};
		Room& room = rooms_[key];
		room.page.key = key; room.page.world = world_;
		// Once one thing did not fit nothing more goes in: what is missing is one
		// piece of the block, not holes all over it.
		if (room.page.cutOff || room.size + size > MaximumCoopSectorPageWireSize)
		{
			room.page.cutOff = true;
			return nullptr;
		}
		room.size += size;
		return &room;
	}
	const CoopSectorWorld world_;
	std::map<CoopSectorPageKey, Room> rooms_;
};

// Authority-side: the bytes of every page of a world, the same for every player.
class CoopSectorPictureBytes
{
public:
	const CoopSectorWorld& world() const noexcept { return world_; }
	// pages is everything there is in this world now. False when one of them cannot
	// be told; what was told before then stays.
	bool set(const CoopSectorWorld& world, const CoopSectorPages& pages)
	{
		if (!ValidCoopSectorWorld(world)) return false;
		std::map<CoopSectorPageKey, std::vector<std::uint8_t>> bytes;
		for (const auto& [key, page] : pages)
		{
			CoopBookWriter written;
			if (!(page.key == key) || !(page.world == world) || !WriteCoopSectorPage(page, written)) return false;
			bytes.emplace(key, written.bytes());
		}
		pages_ = std::move(bytes);
		world_ = world;
		return true;
	}
	// Into one player's book, which sends what is new to them.
	void write(CoopBookPublisher& book) const
	{
		const std::vector<std::uint8_t> nothing;
		for (const CoopSectorPageKind kind : CoopSectorPageKinds)
			for (unsigned number = 0; number < CoopSectorBlockPages; ++number)
			{
				const auto page = pages_.find({kind, static_cast<std::uint8_t>(number)});
				(void)book.write(CoopSectorChapter(kind), static_cast<std::uint8_t>(number),
					page == pages_.end() ? nothing : page->second);
			}
		CoopBookWriter whole;
		if (ValidCoopSectorWorld(world_)) WriteCoopSectorWorld(world_, whole);
		(void)book.write(CoopBookChapter::SectorItems, CoopSectorWholePage, whole.bytes());
	}
	static void takeAway(CoopBookPublisher& book)
	{
		for (const CoopSectorPageKind kind : CoopSectorPageKinds) book.truncate(CoopSectorChapter(kind), 0);
	}
private:
	CoopSectorWorld world_;
	std::map<CoopSectorPageKey, std::vector<std::uint8_t>> pages_;
};

// Client-side: the picture of one world out of the book.
class CoopSectorPicture
{
public:
	// False while the book does not have the whole of this world yet: what is drawn
	// then stays. A page that makes no sense is left out.
	bool read(const CoopBookStore& book, const CoopSectorWorld& world)
	{
		const CoopBookPage* const last = book.page(CoopBookChapter::SectorItems, CoopSectorWholePage);
		CoopSectorWorld told;
		if (last == nullptr) return false;
		CoopBookReader whole(last->bytes);
		if (!ReadCoopSectorWorld(whole, told) || !whole.done() || !(told == world)) return false;
		std::array<std::uint64_t, CoopSectorPageKinds.size()> changes{};
		for (std::size_t i = 0; i < changes.size(); ++i) changes[i] = book.changes(CoopSectorChapter(CoopSectorPageKinds[i]));
		// Two sessions can have a world of the same number, and as many pages.
		if (serial_ && session_ == last->sessionEpoch && world_ == world && changes == changes_) return true;

		CoopSectorPages pages;
		unsigned leftOut = 0;
		for (const CoopSectorPageKind kind : CoopSectorPageKinds)
			for (unsigned number = 0; number < CoopSectorBlockPages; ++number)
			{
				const CoopSectorPageKey key{kind, static_cast<std::uint8_t>(number)};
				const CoopBookPage* const written = book.page(CoopSectorChapter(kind), key.number);
				if (written == nullptr) continue;
				CoopSectorPage page;
				// A page of the sector before is of no use to anybody.
				if (!ReadCoopSectorPage(key, written->bytes, page)) ++leftOut;
				else if (page.world == world) pages.emplace(key, std::move(page));
			}
		pages_ = std::move(pages);
		leftOut_ = leftOut;
		session_ = last->sessionEpoch; world_ = world; changes_ = changes;
		++serial_;
		return true;
	}
	const CoopSectorWorld& world() const noexcept { return world_; }
	// Goes up whenever there is something new to draw; 0 = nothing was read yet.
	std::uint64_t serial() const noexcept { return serial_; }
	const CoopSectorPages& pages() const noexcept { return pages_; }
	unsigned leftOut() const noexcept { return leftOut_; }
private:
	CoopSectorWorld world_;
	CoopSectorPages pages_;
	std::array<std::uint64_t, CoopSectorPageKinds.size()> changes_{};
	std::uint64_t serial_ = 0, session_ = 0;
	unsigned leftOut_ = 0;
};
}
#endif
