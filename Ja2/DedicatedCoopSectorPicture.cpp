#include "DedicatedCoopSectorPicture.h"
#include "CoopSectorTiles.h"
#include "TacticalWorldAdapter.h"
#include "Handle Items.h"
#include "Item Types.h"
#include "Isometric Utils.h"
#include "Render Fun.h"
#include "Rotting Corpses.h"
#include "SmokeEffects.h"
#include "Tile Animation.h"
#include "World Items.h"
#include "worlddef.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <iterator>
#include <tuple>
#include <vector>

namespace
{
using namespace CoopSession;

// One number for each layer of each tile, as the map file had it.
std::vector<std::uint64_t> mapFileTiles;
INT32 mapFileRows = 0, mapFileColumns = 0;

std::uint64_t LayerNumber(const CoopSectorLayerPictures& pictures, std::size_t count) noexcept
{
	std::uint64_t number = 14695981039346656037ull;
	const auto mix = [&](std::uint16_t value) {
		number = (number ^ (value & 0xffu)) * 1099511628211ull;
		number = (number ^ (value >> 8)) * 1099511628211ull;
	};
	mix(static_cast<std::uint16_t>(count));
	for (std::size_t index = 0; index < count; ++index) mix(pictures[index]);
	return number;
}

template <typename Entry>
Entry At(INT32 grid) noexcept
{
	Entry entry;
	entry.column = static_cast<std::uint16_t>(grid % WORLD_COLS);
	entry.row = static_cast<std::uint16_t>(grid / WORLD_COLS);
	return entry;
}

// Inside a room nobody has looked into, with its roof still on.
bool OutOfSight(INT32 grid) noexcept
{
	UINT16 room = NO_ROOM;
	if (!InAHiddenRoom(grid, &room)) return false;
	std::uint16_t picture = 0;
	for (const LEVELNODE* roof = GetMapElement(grid).pRoofHead; roof != nullptr; roof = roof->pNext)
		if (CoopSectorTilePicture(grid, CoopSectorLayer::Roof, *roof, picture)) return true;
	return false;
}

void CaptureTerrain(CoopSectorPageBuilder& pages)
{
	constexpr std::uint8_t Inside = (1u << static_cast<unsigned>(CoopSectorLayer::Land)) |
		(1u << static_cast<unsigned>(CoopSectorLayer::Objects));
	constexpr std::uint8_t Structures = 1u << static_cast<unsigned>(CoopSectorLayer::Structures);
	constexpr std::uint8_t Shadows = 1u << static_cast<unsigned>(CoopSectorLayer::Shadows);
	CoopSectorLayerPictures pictures{};
	const std::uint64_t* known = mapFileTiles.data();
	for (INT32 grid = 0; grid < WORLD_MAX; ++grid)
	{
		std::uint8_t changed = 0;
		for (std::size_t layer = 0; layer < CoopSectorLayers; ++layer, ++known)
			if (*known != LayerNumber(pictures,
				ReadCoopSectorTileLayer(grid, static_cast<CoopSectorLayer>(layer), pictures)))
				changed = static_cast<std::uint8_t>(changed | (1u << layer));
		if (!changed) continue;
		if ((changed & Inside) && OutOfSight(grid)) changed = static_cast<std::uint8_t>(changed & ~Inside);
		// A thing and its shadow are told together.
		if (changed & (Structures | Shadows)) changed = static_cast<std::uint8_t>(changed | Structures | Shadows);
		if (!changed) continue;
		CoopSectorTerrain tile = At<CoopSectorTerrain>(grid);
		tile.layers = changed;
		for (std::size_t layer = 0; layer < CoopSectorLayers; ++layer)
		{
			if (!(changed & (1u << layer))) continue;
			const std::size_t count = ReadCoopSectorTileLayer(grid, static_cast<CoopSectorLayer>(layer), pictures);
			tile.pictures[layer].assign(pictures.begin(), pictures.begin() + static_cast<std::ptrdiff_t>(count));
		}
		pages.add(tile);
	}
}

void CaptureClouds(CoopSectorPageBuilder& pages)
{
	for (INT32 grid = 0; grid < WORLD_MAX; ++grid)
		for (INT8 level = 0; level < 2; ++level)
		{
			if (!(GetMapElement(grid).ubExtFlags[level] & ANY_SMOKE_EFFECT) || (level == 0 && OutOfSight(grid))) continue;
			// Two kinds of gas can hang over one tile. Stock draws the first.
			const ANITILE* const drawn = GetCachedAniTileOfType(grid,
				level == 0 ? ANI_STRUCT_LEVEL : ANI_ONROOF_LEVEL, ANITILE_SMOKE_EFFECT);
			const UINT32 type = drawn != nullptr && drawn->uiUserData != NO_SMOKE_EFFECT ? drawn->uiUserData :
				static_cast<UINT32>(GetSmokeEffectOnTile(grid, level));
			if (type == NO_SMOKE_EFFECT || type > CoopSectorCloudTypes) continue;
			CoopSectorCloud cloud = At<CoopSectorCloud>(grid);
			cloud.type = static_cast<std::uint8_t>(type);
			cloud.onRoof = level != 0;
			cloud.thinning = drawn != nullptr && drawn->uiUserData3 != 0;
			pages.add(cloud);
		}
}

CoopSectorPaletteName PaletteName(const PaletteRepID& name) noexcept
{
	CoopSectorPaletteName output{};
	for (std::size_t index = 0; index + 1 < output.size() && index + 1 < std::size(name) && name[index]; ++index)
		output[index] = static_cast<char>(name[index]);
	// A name stock could never have made says nothing about the colour.
	return ValidCoopSectorPaletteName(output) ? output : CoopSectorPaletteName{};
}

std::uint8_t Camouflage(UINT32 flags) noexcept
{
	return flags & ROTTING_CORPSE_USE_CAMO_PALETTE ? 1 : flags & ROTTING_CORPSE_USE_STEALTH_PALETTE ? 2 :
		flags & ROTTING_CORPSE_USE_URBAN_CAMO_PALETTE ? 3 : flags & ROTTING_CORPSE_USE_DESERT_CAMO_PALETTE ? 4 :
		flags & ROTTING_CORPSE_USE_SNOW_CAMO_PALETTE ? 5 : 0;
}

void CaptureCorpses(CoopSectorPageBuilder& pages)
{
	std::vector<CoopSectorCorpse> corpses;
	for (INT32 index = 0; index < giNumRottingCorpse; ++index)
	{
		const ROTTING_CORPSE& body = gRottingCorpse[static_cast<std::size_t>(index)];
		const ROTTING_CORPSE_DEFINITION& def = body.def;
		// Stock draws a corpse once somebody of the team has seen it.
		if (!body.fActivated || def.bVisible != 1 || TileIsOutOfBounds(def.sGridNo) || def.bLevel < 0 || def.bLevel > 1 ||
			!(def.dXPos >= 0.0f && def.dXPos < static_cast<FLOAT>(WORLD_COLS * CELL_X_SIZE)) ||
			!(def.dYPos >= 0.0f && def.dYPos < static_cast<FLOAT>(WORLD_ROWS * CELL_Y_SIZE))) continue;
		CoopSectorCorpse corpse = At<CoopSectorCorpse>(def.sGridNo);
		corpse.x = static_cast<std::uint32_t>(def.dXPos * 16.0f);
		corpse.y = static_cast<std::uint32_t>(def.dYPos * 16.0f);
		corpse.type = def.ubType; corpse.body = def.ubBodyType; corpse.direction = def.ubDirection;
		corpse.camouflage = Camouflage(def.usFlags);
		corpse.height = def.sHeightAdjustment;
		corpse.onRoof = def.bLevel != 0;
		corpse.wreck = (def.usFlags & ROTTING_CORPSE_VEHICLE) != 0;
		corpse.fourDirections = body.pAniTile != nullptr &&
			(body.pAniTile->uiFlags & ANITILE_USE_4DIRECTION_FOR_START_FRAME) != 0;
		corpse.head = PaletteName(def.HeadPal); corpse.trousers = PaletteName(def.PantsPal);
		corpse.vest = PaletteName(def.VestPal); corpse.skin = PaletteName(def.SkinPal);
		CoopSectorWorld world;
		world.columns = static_cast<std::uint16_t>(WORLD_COLS); world.rows = static_cast<std::uint16_t>(WORLD_ROWS);
		if (ValidCoopSectorCorpse(corpse, world)) corpses.push_back(corpse);
	}
	std::stable_sort(corpses.begin(), corpses.end(), [](const CoopSectorCorpse& a, const CoopSectorCorpse& b) {
		return std::make_tuple(a.row, a.column) < std::make_tuple(b.row, b.column); });
	for (const CoopSectorCorpse& corpse : corpses) pages.add(corpse);
}

bool InSight(const WORLDITEM& item) noexcept
{
	return item.fExists && item.bVisible == VISIBLE && !(item.usFlags & WORLD_ITEM_DONTRENDER) &&
		item.object.usItem != NOTHING && item.ubLevel < 2 && !TileIsOutOfBounds(item.sGridNo);
}

void CaptureItems(CoopSectorPageBuilder& pages)
{
	std::vector<std::pair<INT32, UINT8>> piles;
	const std::size_t count = (std::min)(gWorldItems.size(), static_cast<std::size_t>(guiNumWorldItems));
	for (std::size_t index = 0; index < count; ++index)
		if (InSight(gWorldItems[index])) piles.emplace_back(gWorldItems[index].sGridNo, gWorldItems[index].ubLevel);
	std::sort(piles.begin(), piles.end());
	piles.erase(std::unique(piles.begin(), piles.end()), piles.end());
	for (const auto& [grid, level] : piles)
	{
		// Stock draws the first few of a pile, in the pile's own order.
		ITEM_POOL* pool = nullptr;
		if (!GetItemPool(grid, &pool, level)) continue;
		std::size_t drawn = 0;
		for (std::size_t steps = 0; pool != nullptr && steps < count && drawn < MaximumCoopSectorItemsPerTile;
			pool = pool->pNext, ++steps)
		{
			if (pool->iItemIndex < 0 || static_cast<std::size_t>(pool->iItemIndex) >= count) break;
			const WORLDITEM& item = gWorldItems[static_cast<std::size_t>(pool->iItemIndex)];
			if (!InSight(item) || (pool->usFlags & WORLD_ITEM_DONTRENDER) || item.sGridNo != grid || item.ubLevel != level) continue;
			CoopSectorItem lying = At<CoopSectorItem>(grid);
			lying.item = item.object.usItem;
			lying.height = static_cast<std::uint8_t>((std::max)(pool->bRenderZHeightAboveLevel, INT8{0}));
			lying.onRoof = level != 0;
			lying.count = (std::max)(item.object.ubNumberOfObjects, UINT8{1});
			pages.add(lying);
			++drawn;
		}
	}
}
}

void RememberDedicatedCoopSectorMap() noexcept
{
	mapFileTiles.clear();
	mapFileRows = mapFileColumns = 0;
	try
	{
		CoopSectorLayerPictures pictures{};
		std::vector<std::uint64_t> tiles;
		tiles.reserve(static_cast<std::size_t>(WORLD_MAX) * CoopSectorLayers);
		for (INT32 grid = 0; grid < WORLD_MAX; ++grid)
			for (std::size_t layer = 0; layer < CoopSectorLayers; ++layer)
				tiles.push_back(LayerNumber(pictures,
					ReadCoopSectorTileLayer(grid, static_cast<CoopSectorLayer>(layer), pictures)));
		mapFileTiles = std::move(tiles);
		mapFileRows = WORLD_ROWS; mapFileColumns = WORLD_COLS;
	}
	catch (...)
	{
		// The capture says that it cannot tell this sector's changes.
	}
}

void WatchDedicatedCoopSectorMaps() noexcept
{
	SetWorldMapReadObserver(&RememberDedicatedCoopSectorMap);
}

const char* CaptureDedicatedCoopSectorPicture(CoopSectorWorld& output, CoopSectorPages& pages) noexcept
{
	output = {};
	pages.clear();
	if (!IsJa2TacticalWorldLoaded() || gpWorldLevelData == nullptr) return nullptr;
	const auto& loaded = CaptureJa2TacticalWorld();
	if (!loaded.loaded || !loaded.worldGeneration) return nullptr;
	if (WORLD_COLS < 1 || WORLD_ROWS < 1 || WORLD_COLS > MaximumCoopSectorWorldSide || WORLD_ROWS > MaximumCoopSectorWorldSide)
		return "the loaded world is larger than the record carries";
	CoopSectorWorld world;
	world.generation = loaded.worldGeneration;
	world.x = loaded.sector.x; world.y = loaded.sector.y; world.z = loaded.sector.z;
	world.columns = static_cast<std::uint16_t>(WORLD_COLS); world.rows = static_cast<std::uint16_t>(WORLD_ROWS);
	const char* diagnostic = nullptr;
	try
	{
		CoopSectorPageBuilder builder(world);
		if (mapFileRows == WORLD_ROWS && mapFileColumns == WORLD_COLS &&
			mapFileTiles.size() == static_cast<std::size_t>(WORLD_MAX) * CoopSectorLayers) CaptureTerrain(builder);
		else diagnostic = "what the map file says was not remembered";
		CaptureClouds(builder);
		CaptureCorpses(builder);
		CaptureItems(builder);
		pages = builder.finish();
	}
	catch (...)
	{
		return "no memory for the sector's picture";
	}
	output = world;
	return diagnostic;
}

void WriteDedicatedCoopSectorPicture(const CoopBookView&, CoopBookPublisher& book)
{
	using Clock = std::chrono::steady_clock;
	// Everybody sees the same sector, so one look at it serves all books for a while.
	constexpr auto LookAgain = std::chrono::milliseconds(400);
	static CoopSectorPictureBytes picture;
	static Clock::time_point looked;
	static const char* said = nullptr;
	const std::uint64_t generation = IsJa2TacticalWorldLoaded() ? CaptureJa2TacticalWorld().worldGeneration : 0;
	if (!generation) { CoopSectorPictureBytes::takeAway(book); return; }
	const char* diagnostic = said;
	try
	{
		if (picture.world().generation != generation || Clock::now() - looked >= LookAgain)
		{
			looked = Clock::now();
			CoopSectorWorld world;
			CoopSectorPages pages;
			diagnostic = CaptureDedicatedCoopSectorPicture(world, pages);
			if (world.generation && !picture.set(world, pages)) diagnostic = "a page that cannot be told";
		}
		if (picture.world().generation == generation) picture.write(book);
	}
	catch (...)
	{
		// The players keep the picture they have. That is no reason to stop a campaign.
		diagnostic = "no memory for the sector's pages";
	}
	if (diagnostic && !said) std::fprintf(stderr, "[dedicated] the sector's picture is not complete: %s\n", diagnostic);
	said = diagnostic;
}
