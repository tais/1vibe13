#ifndef MULTIPLAYER_COOP_SECTOR_PICTURE_H
#define MULTIPLAYER_COOP_SECTOR_PICTURE_H

#include "CoopSessionProtocol.h"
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
// A page is one kind of thing in one block of tiles, always complete: a changed
// page replaces the one before it, and an empty page says that nothing is left
// there. A page has its own revision and is sent again only when it changes; a
// player who joins late gets every page there is.
inline constexpr const char* CoopSectorPageMessageName = "coop.sector.page";

enum class CoopSectorPageKind : std::uint8_t
{
	Terrain = 1,	// tiles whose pictures are no longer the map's
	Clouds = 2,		// smoke, gas and fire
	Corpses = 3,
	Items = 4
};
inline constexpr std::size_t CoopSectorPageKinds = 4;

// The layers of a tile as the map file has them.
enum class CoopSectorLayer : std::uint8_t { Land, Objects, Structures, Shadows, Roof, OnRoof };
inline constexpr std::size_t CoopSectorLayers = 6;

inline constexpr std::uint16_t CoopSectorBlockSide = 32;
// The largest world the tactical snapshot accepts (columns and rows).
inline constexpr std::uint16_t MaximumCoopSectorWorldSide = 2000;
inline constexpr std::size_t CoopSectorPageHeaderWireSize = 48;
// Below what one message may be. A page with more to tell than this is cut off
// and says so: the clients then keep the map's own picture of the rest.
inline constexpr std::size_t MaximumCoopSectorPageWireSize = 48u * 1024u;
inline constexpr std::size_t MaximumCoopSectorLayerPictures = 32;
inline constexpr std::size_t MaximumCoopSectorItemsPerTile = 3; // stock draws no more
inline constexpr std::size_t CoopSectorCloudWireSize = 4;
inline constexpr std::size_t CoopSectorCorpseWireSize = 144;
inline constexpr std::size_t CoopSectorItemWireSize = 8;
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
};

struct CoopSectorPageKey
{
	CoopSectorPageKind kind = CoopSectorPageKind::Terrain;
	std::uint8_t blockColumn = 0, blockRow = 0;
};

inline bool operator<(const CoopSectorPageKey& a, const CoopSectorPageKey& b) noexcept
{
	return std::make_tuple(a.kind, a.blockRow, a.blockColumn) < std::make_tuple(b.kind, b.blockRow, b.blockColumn);
}
inline bool operator==(const CoopSectorPageKey& a, const CoopSectorPageKey& b) noexcept
{
	return a.kind == b.kind && a.blockRow == b.blockRow && a.blockColumn == b.blockColumn;
}

struct CoopSectorPage
{
	std::uint64_t sessionEpoch = 0;
	std::uint64_t revision = 0;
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

inline CoopSectorPageKey CoopSectorPageKeyOf(CoopSectorPageKind kind, std::uint16_t column, std::uint16_t row) noexcept
{
	return {kind, static_cast<std::uint8_t>(column / CoopSectorBlockSide), static_cast<std::uint8_t>(row / CoopSectorBlockSide)};
}

inline bool ValidCoopSectorWorld(const CoopSectorWorld& world) noexcept
{
	return world.generation && world.columns && world.rows && world.columns <= MaximumCoopSectorWorldSide &&
		world.rows <= MaximumCoopSectorWorldSide;
}

inline bool ValidCoopSectorPageKey(const CoopSectorPageKey& key, const CoopSectorWorld& world) noexcept
{
	return key.kind >= CoopSectorPageKind::Terrain && key.kind <= CoopSectorPageKind::Items &&
		key.blockColumn * CoopSectorBlockSide < world.columns && key.blockRow * CoopSectorBlockSide < world.rows;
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
	if (!page.sessionEpoch || !page.revision || !ValidCoopSectorWorld(page.world) ||
		!ValidCoopSectorPageKey(page.key, page.world)) return false;
	const CoopSectorPageKind kind = page.key.kind;
	if ((kind != CoopSectorPageKind::Terrain && !page.terrain.empty()) ||
		(kind != CoopSectorPageKind::Clouds && !page.clouds.empty()) ||
		(kind != CoopSectorPageKind::Corpses && !page.corpses.empty()) ||
		(kind != CoopSectorPageKind::Items && !page.items.empty())) return false;
	std::size_t size = CoopSectorPageHeaderWireSize;
	const auto inBlock = [&](const auto& entry) {
		return entry.column < page.world.columns && entry.row < page.world.rows &&
			entry.column / CoopSectorBlockSide == page.key.blockColumn && entry.row / CoopSectorBlockSide == page.key.blockRow;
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
		if (!inBlock(item) || !item.item || item.height > INT8_MAX ||
			(i && placeAndLevel(item) < placeAndLevel(page.items[i - 1])) ||
			(i >= MaximumCoopSectorItemsPerTile &&
				placeAndLevel(page.items[i - MaximumCoopSectorItemsPerTile]) == placeAndLevel(item))) return false;
	}
	size += page.clouds.size() * CoopSectorCloudWireSize + page.corpses.size() * CoopSectorCorpseWireSize +
		page.items.size() * CoopSectorItemWireSize;
	return size <= MaximumCoopSectorPageWireSize;
}

// The bytes of a page. False for an invalid one, or without memory.
inline bool EncodeCoopSectorPage(const CoopSectorPage& page, std::vector<std::uint8_t>& output) noexcept
{
	if (!ValidCoopSectorPage(page)) return false;
	try
	{
		std::vector<std::uint8_t> bytes;
		const auto put = [&](std::uint64_t number, unsigned count) {
			for (unsigned i = 0; i < count; ++i) bytes.push_back(static_cast<std::uint8_t>(number >> (8 * i)));
		};
		const auto side = [](std::uint16_t at) { return static_cast<std::uint8_t>(at % CoopSectorBlockSide); };
		for (const char at : {'J', '2', 'S', 'P'}) bytes.push_back(static_cast<std::uint8_t>(at));
		put(CurrentProtocolVersion, 2);
		put(1, 1); put(static_cast<std::uint8_t>(page.key.kind), 1);
		put(page.sessionEpoch, 8); put(page.revision, 8); put(page.world.generation, 8);
		put(static_cast<std::uint16_t>(page.world.x), 2); put(static_cast<std::uint16_t>(page.world.y), 2);
		put(static_cast<std::uint8_t>(page.world.z), 1); put(page.cutOff ? 1 : 0, 1);
		put(page.key.blockColumn, 1); put(page.key.blockRow, 1);
		put(page.count(), 2); put(page.world.columns, 2); put(page.world.rows, 2); put(0, 2);
		for (const CoopSectorTerrain& tile : page.terrain)
		{
			put(side(tile.column), 1); put(side(tile.row), 1); put(tile.layers, 1);
			for (std::size_t layer = 0; layer < CoopSectorLayers; ++layer)
			{
				if (!(tile.layers & (1u << layer))) continue;
				put(tile.pictures[layer].size(), 1);
				for (const std::uint16_t picture : tile.pictures[layer]) put(picture, 2);
			}
		}
		for (const CoopSectorCloud& cloud : page.clouds)
		{
			put(side(cloud.column), 1); put(side(cloud.row), 1); put(cloud.type, 1);
			put((cloud.onRoof ? 1u : 0u) | (cloud.thinning ? 2u : 0u), 1);
		}
		for (const CoopSectorCorpse& corpse : page.corpses)
		{
			put(side(corpse.column), 1); put(side(corpse.row), 1);
			put((corpse.onRoof ? 1u : 0u) | (corpse.wreck ? 2u : 0u) | (corpse.fourDirections ? 4u : 0u), 1);
			put(corpse.camouflage, 1); put(corpse.type, 1); put(corpse.body, 1); put(corpse.direction, 1); put(0, 1);
			put(corpse.x, 4); put(corpse.y, 4); put(static_cast<std::uint16_t>(corpse.height), 2); put(0, 6);
			for (const auto* name : {&corpse.head, &corpse.trousers, &corpse.vest, &corpse.skin})
				for (const char at : *name) put(static_cast<std::uint8_t>(at), 1);
		}
		for (const CoopSectorItem& item : page.items)
		{
			put(side(item.column), 1); put(side(item.row), 1); put(item.item, 2);
			put(item.height, 1); put(item.onRoof ? 1 : 0, 1); put(0, 2);
		}
		output = std::move(bytes);
		return true;
	}
	catch (...)
	{
		return false;
	}
}

// Leaves output alone when the bytes are not one whole valid page.
inline bool DecodeCoopSectorPage(const std::uint8_t* bytes, std::size_t size, CoopSectorPage& output) noexcept
{
	if (!bytes || size < CoopSectorPageHeaderWireSize || size > MaximumCoopSectorPageWireSize ||
		bytes[0] != 'J' || bytes[1] != '2' || bytes[2] != 'S' || bytes[3] != 'P') return false;
	try
	{
		std::size_t at = 4;
		bool whole = true;
		const auto get = [&](unsigned count) {
			if (size - at < count) { whole = false; at = size; return std::uint64_t{0}; }
			std::uint64_t number = 0;
			for (unsigned i = 0; i < count; ++i) number |= static_cast<std::uint64_t>(bytes[at + i]) << (8 * i);
			at += count;
			return number;
		};
		CoopSectorPage page;
		if (get(2) != CurrentProtocolVersion || get(1) != 1) return false;
		page.key.kind = static_cast<CoopSectorPageKind>(get(1));
		page.sessionEpoch = get(8); page.revision = get(8); page.world.generation = get(8);
		page.world.x = static_cast<std::int16_t>(static_cast<std::uint16_t>(get(2)));
		page.world.y = static_cast<std::int16_t>(static_cast<std::uint16_t>(get(2)));
		page.world.z = static_cast<std::int8_t>(static_cast<std::uint8_t>(get(1)));
		const std::uint64_t cutOff = get(1);
		page.cutOff = cutOff == 1;
		page.key.blockColumn = static_cast<std::uint8_t>(get(1)); page.key.blockRow = static_cast<std::uint8_t>(get(1));
		const std::size_t count = static_cast<std::size_t>(get(2));
		page.world.columns = static_cast<std::uint16_t>(get(2)); page.world.rows = static_cast<std::uint16_t>(get(2));
		if (cutOff > 1 || get(2) != 0 || !ValidCoopSectorWorld(page.world) ||
			!ValidCoopSectorPageKey(page.key, page.world)) return false;
		bool clean = true;
		const auto place = [&](std::uint16_t& column, std::uint16_t& row) {
			const std::uint64_t x = get(1), y = get(1);
			if (x >= CoopSectorBlockSide || y >= CoopSectorBlockSide) clean = false;
			column = static_cast<std::uint16_t>(page.key.blockColumn * CoopSectorBlockSide + x);
			row = static_cast<std::uint16_t>(page.key.blockRow * CoopSectorBlockSide + y);
		};
		for (std::size_t i = 0; i < count && whole && clean; ++i)
		{
			switch (page.key.kind)
			{
				case CoopSectorPageKind::Terrain:
				{
					CoopSectorTerrain tile;
					place(tile.column, tile.row);
					tile.layers = static_cast<std::uint8_t>(get(1));
					for (std::size_t layer = 0; layer < CoopSectorLayers; ++layer)
					{
						if (!(tile.layers & (1u << layer))) continue;
						const std::size_t pictures = static_cast<std::size_t>(get(1));
						if (pictures > MaximumCoopSectorLayerPictures) return false;
						for (std::size_t picture = 0; picture < pictures; ++picture)
							tile.pictures[layer].push_back(static_cast<std::uint16_t>(get(2)));
					}
					page.terrain.push_back(std::move(tile));
					break;
				}
				case CoopSectorPageKind::Clouds:
				{
					CoopSectorCloud cloud;
					place(cloud.column, cloud.row);
					cloud.type = static_cast<std::uint8_t>(get(1));
					const std::uint64_t flags = get(1);
					if (flags > 3) clean = false;
					cloud.onRoof = (flags & 1) != 0; cloud.thinning = (flags & 2) != 0;
					page.clouds.push_back(cloud);
					break;
				}
				case CoopSectorPageKind::Corpses:
				{
					CoopSectorCorpse corpse;
					place(corpse.column, corpse.row);
					const std::uint64_t flags = get(1);
					corpse.onRoof = (flags & 1) != 0; corpse.wreck = (flags & 2) != 0;
					corpse.fourDirections = (flags & 4) != 0;
					corpse.camouflage = static_cast<std::uint8_t>(get(1)); corpse.type = static_cast<std::uint8_t>(get(1));
					corpse.body = static_cast<std::uint8_t>(get(1)); corpse.direction = static_cast<std::uint8_t>(get(1));
					if (flags > 7 || get(1) != 0) clean = false;
					corpse.x = static_cast<std::uint32_t>(get(4)); corpse.y = static_cast<std::uint32_t>(get(4));
					corpse.height = static_cast<std::int16_t>(static_cast<std::uint16_t>(get(2)));
					if (get(6) != 0) clean = false;
					for (auto* name : {&corpse.head, &corpse.trousers, &corpse.vest, &corpse.skin})
						for (char& letter : *name) letter = static_cast<char>(static_cast<std::uint8_t>(get(1)));
					page.corpses.push_back(corpse);
					break;
				}
				case CoopSectorPageKind::Items:
				{
					CoopSectorItem item;
					place(item.column, item.row);
					item.item = static_cast<std::uint16_t>(get(2)); item.height = static_cast<std::uint8_t>(get(1));
					const std::uint64_t level = get(1);
					if (level > 1 || get(2) != 0) clean = false;
					item.onRoof = level == 1;
					page.items.push_back(item);
					break;
				}
			}
		}
		if (!whole || !clean || at != size || !ValidCoopSectorPage(page)) return false;
		output = std::move(page);
		return true;
	}
	catch (...)
	{
		return false;
	}
}

// Puts things found in the world into pages, in the order of the world's tiles.
// A page that is full takes no more and says that it is cut off.
class CoopSectorPageBuilder
{
public:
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
	std::map<CoopSectorPageKey, CoopSectorPage> finish()
	{
		std::map<CoopSectorPageKey, CoopSectorPage> pages;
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
		const CoopSectorPageKey key = CoopSectorPageKeyOf(kind, entry.column, entry.row);
		Room& room = rooms_[key];
		room.page.key = key;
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
	std::map<CoopSectorPageKey, Room> rooms_;
};

// Authority-side: every page of the loaded world with the revision at which it
// last changed. The revisions of all pages come from one counter, so a player
// has everything up to the highest one they were sent.
class CoopSectorPictureLedger
{
public:
	struct Entry
	{
		CoopSectorPage page;
		std::vector<std::uint8_t> bytes;
	};
	bool beginSession(std::uint64_t epoch) noexcept
	{
		if (!epoch || epoch_) return false;
		epoch_ = epoch;
		return true;
	}
	void clear() noexcept
	{
		epoch_ = revision_ = 0;
		world_ = {};
		entries_.clear();
	}
	const CoopSectorWorld& world() const noexcept { return world_; }
	std::uint64_t revision() const noexcept { return revision_; }
	std::size_t pages() const noexcept { return entries_.size(); }

	// captured is everything there is in this world now. False without memory or
	// with a page that cannot be sent; what was told before then stays.
	bool observe(const CoopSectorWorld& world, std::map<CoopSectorPageKey, CoopSectorPage>&& captured) noexcept
	{
		if (!epoch_ || !ValidCoopSectorWorld(world)) return false;
		try
		{
			// The pages of another world are of no use to anybody.
			const bool sameWorld = world == world_;
			std::map<CoopSectorPageKey, Entry> changed;
			std::uint64_t revision = revision_;
			const auto change = [&](CoopSectorPage&& page) {
				if (revision == UINT64_MAX) return false;
				page.sessionEpoch = epoch_; page.world = world; page.revision = ++revision;
				Entry entry;
				if (!EncodeCoopSectorPage(page, entry.bytes)) return false;
				const CoopSectorPageKey key = page.key;
				entry.page = std::move(page);
				changed.emplace(key, std::move(entry));
				return true;
			};
			for (auto& [key, page] : captured)
			{
				if (!(page.key == key)) return false;
				const auto known = sameWorld ? entries_.find(key) : entries_.end();
				if (known != entries_.end())
				{
					std::vector<std::uint8_t> bytes;
					page.sessionEpoch = epoch_; page.world = world; page.revision = known->second.page.revision;
					if (!EncodeCoopSectorPage(page, bytes)) return false;
					if (bytes == known->second.bytes) continue;
				}
				if (!change(std::move(page))) return false;
			}
			if (sameWorld)
				for (const auto& [key, entry] : entries_)
				{
					if ((!entry.page.count() && !entry.page.cutOff) || captured.find(key) != captured.end()) continue;
					CoopSectorPage nothingLeft;
					nothingLeft.key = key;
					if (!change(std::move(nothingLeft))) return false;
				}
			if (!sameWorld) entries_.clear();
			world_ = world;
			for (auto& [key, entry] : changed) entries_[key] = std::move(entry);
			revision_ = revision;
			return true;
		}
		catch (...)
		{
			return false;
		}
	}

	// The page to send to a player who has everything up to this revision.
	const Entry* next(std::uint64_t after) const noexcept
	{
		const Entry* found = nullptr;
		for (const auto& entry : entries_)
			if (entry.second.page.revision > after &&
				(!found || entry.second.page.revision < found->page.revision)) found = &entry.second;
		return found;
	}
private:
	std::uint64_t epoch_ = 0, revision_ = 0;
	CoopSectorWorld world_;
	std::map<CoopSectorPageKey, Entry> entries_;
};

// Client-side: the pages of the newest world the server told about. The world
// itself may still be on its way, so the presentation asks boundTo first.
class CoopSectorPictureStore
{
public:
	enum class Result : std::uint8_t { Accepted, Ignored, Invalid };
	void clear() noexcept
	{
		world_ = {}; epoch_ = 0;
		pages_.clear();
		++serial_;
	}
	Result accept(CoopSectorPage&& page) noexcept
	{
		if (!ValidCoopSectorPage(page) || (epoch_ && page.sessionEpoch != epoch_)) return Result::Invalid;
		if (page.world.generation < world_.generation) return Result::Ignored;
		const bool another = !(page.world == world_);
		try
		{
			if (!another)
			{
				// The server begins again with the first page for a player it had
				// taken off its list. It never goes back to an older page.
				const auto known = pages_.find(page.key);
				if (known != pages_.end() && page.revision == known->second.revision) return Result::Ignored;
				if (known != pages_.end() && page.revision < known->second.revision) return Result::Invalid;
			}
			else pages_.clear();
			epoch_ = page.sessionEpoch; world_ = page.world;
			++serial_;
			const CoopSectorPageKey key = page.key;
			pages_[key] = std::move(page);
			return Result::Accepted;
		}
		catch (...)
		{
			return Result::Invalid;
		}
	}
	bool boundTo(std::uint64_t epoch, const CoopSectorWorld& world) const noexcept
	{
		return epoch && epoch == epoch_ && world == world_ && ValidCoopSectorWorld(world_);
	}
	const CoopSectorWorld& world() const noexcept { return world_; }
	// Changes with every accepted page.
	std::uint64_t serial() const noexcept { return serial_; }
	const std::map<CoopSectorPageKey, CoopSectorPage>& pages() const noexcept { return pages_; }
private:
	CoopSectorWorld world_;
	std::uint64_t epoch_ = 0, serial_ = 0;
	std::map<CoopSectorPageKey, CoopSectorPage> pages_;
};
}
#endif
