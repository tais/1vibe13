#include "FullEngineCoopClientPresentationSectorPicture.h"

#include "CoopSectorTiles.h"
#include "GameSettings.h"
#include "Handle Items.h"
#include "Isometric Utils.h"
#include "Render Fun.h"
#include "Rotting Corpses.h"
#include "SmokeEffects.h"
#include "Tile Animation.h"
#include "TileDat.h"
#include "fov.h"
#include "renderworld.h"
#include "structure.h"
#include "tiledef.h"
#include "worlddef.h"
#include "worldman.h"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <tuple>
#include <utility>

namespace
{
using namespace CoopSession;
using Targets = std::vector<std::uint16_t>;

constexpr std::uint8_t Bit(CoopSectorLayer layer) noexcept
{
	return static_cast<std::uint8_t>(1u << static_cast<unsigned>(layer));
}
constexpr std::array<CoopSectorLayer, 5> LayersAboveLand{{CoopSectorLayer::Objects, CoopSectorLayer::Structures,
	CoopSectorLayer::Shadows, CoopSectorLayer::Roof, CoopSectorLayer::OnRoof}};

INT32 GridOf(std::uint16_t column, std::uint16_t row) noexcept
{
	return static_cast<INT32>(row) * WORLD_COLS + column;
}

UINT8 ListOf(CoopSectorLayer layer) noexcept
{
	return CoopSectorTileLists[static_cast<std::size_t>(layer)];
}

LEVELNODE*& Head(INT32 grid, CoopSectorLayer layer) noexcept
{
	return GetMapElement(grid).pLevelNodes[ListOf(layer)];
}

// New nodes get the light of the ground they stand on, until the lamps are
// drawn again.
struct Light
{
	UINT8 shade = 0, natural = 0, sum = 0, highest = 0;
};

bool LightOf(INT32 grid, Light& light) noexcept
{
	const LEVELNODE* const land = GetMapElement(grid).pLandHead;
	if (land == nullptr) return false;
	light = {land->ubShadeLevel, land->ubNaturalShadeLevel, land->ubSumLights, land->ubMaxLights};
	return true;
}

void Shine(LEVELNODE& node, const Light& light) noexcept
{
	node.ubShadeLevel = light.shade; node.ubNaturalShadeLevel = light.natural;
	node.ubSumLights = light.sum; node.ubMaxLights = light.highest;
}

bool SlantedCeiling(const LEVELNODE& node) noexcept
{
	return node.usIndex < giNumberOfTiles && gTileDatabase[node.usIndex].fType == SLANTROOFCEILING;
}

// Takes away every picture of the layer that is not wanted.
bool TakeAway(INT32 grid, CoopSectorLayer layer, const Targets& wanted)
{
	Targets left = wanted;
	std::vector<LEVELNODE*> gone;
	for (LEVELNODE* node = Head(grid, layer); node != nullptr; node = node->pNext)
	{
		std::uint16_t picture = 0;
		if (!CoopSectorTilePicture(grid, layer, *node, picture))
		{
			// The ceiling stock draws below a slanted roof goes with the roof.
			if (layer == CoopSectorLayer::Roof && wanted.empty() && !(node->uiFlags & LEVELNODE_CACHEDANITILE) &&
				SlantedCeiling(*node)) gone.push_back(node);
			continue;
		}
		const auto found = std::find(left.begin(), left.end(), picture);
		if (found != left.end()) left.erase(found);
		else gone.push_back(node);
	}
	for (LEVELNODE* const node : gone) (void)RemoveLevelNodeForStaticPresentation(grid, ListOf(layer), node);
	return !gone.empty();
}

LEVELNODE* Add(INT32 grid, CoopSectorLayer layer, std::uint16_t picture) noexcept
{
	switch (layer)
	{
		case CoopSectorLayer::Objects: return AddObjectToTail(grid, picture);
		case CoopSectorLayer::Structures:
		{
			LEVELNODE* const node = AddStructToTailForStaticPresentation(grid, picture);
			// A thing that finds no room here, because somebody is drawn in its
			// place, is still to be seen.
			return node != nullptr ? node : ForceStructToTail(grid, picture);
		}
		case CoopSectorLayer::Shadows:
		{
			if (!AddShadowToTail(grid, picture)) return nullptr;
			LEVELNODE* node = Head(grid, layer);
			while (node != nullptr && node->pNext != nullptr) node = node->pNext;
			return node;
		}
		case CoopSectorLayer::Roof: return AddRoofToTail(grid, picture);
		case CoopSectorLayer::OnRoof: return AddOnRoofToTail(grid, picture);
		case CoopSectorLayer::Land: break;
	}
	return nullptr;
}

// Puts in what is missing and gives the layer the server's order. Returns how
// many pictures could not be drawn.
std::uint32_t PutIn(INT32 grid, CoopSectorLayer layer, const Targets& wanted)
{
	Targets missing = wanted;
	for (const LEVELNODE* node = Head(grid, layer); node != nullptr; node = node->pNext)
	{
		std::uint16_t picture = 0;
		if (!CoopSectorTilePicture(grid, layer, *node, picture)) continue;
		const auto found = std::find(missing.begin(), missing.end(), picture);
		if (found != missing.end()) missing.erase(found);
	}
	Light light;
	const bool lit = LightOf(grid, light);
	std::uint32_t leftOut = 0;
	for (const std::uint16_t picture : missing)
	{
		LEVELNODE* const node = Add(grid, layer, picture);
		if (node == nullptr) ++leftOut;
		else if (lit) Shine(*node, light);
	}

	std::vector<LEVELNODE*> ordered(wanted.size(), nullptr), others;
	for (LEVELNODE* node = Head(grid, layer); node != nullptr; node = node->pNext)
	{
		std::uint16_t picture = 0;
		std::size_t place = wanted.size();
		if (CoopSectorTilePicture(grid, layer, *node, picture))
			for (place = 0; place < wanted.size() && (wanted[place] != picture || ordered[place] != nullptr);) ++place;
		if (place < wanted.size()) ordered[place] = node;
		else others.push_back(node);
	}
	// Stock puts items, smoke and the dead behind the things on the ground, and
	// before everything on a roof.
	ordered.erase(std::remove(ordered.begin(), ordered.end(), nullptr), ordered.end());
	ordered.insert(layer == CoopSectorLayer::Structures ? ordered.end() : ordered.begin(), others.begin(), others.end());
	LEVELNODE** link = &Head(grid, layer);
	for (LEVELNODE* const node : ordered)
	{
		*link = node;
		link = &node->pNext;
	}
	*link = nullptr;
	return leftOut;
}

// The land is one list, linked both ways, that is built from its lowest layer.
bool ReplaceLand(INT32 grid, const Targets& wanted)
{
	CoopSectorLayerPictures now{};
	const std::size_t count = ReadCoopSectorTileLayer(grid, CoopSectorLayer::Land, now);
	if (wanted.empty() || (count == wanted.size() && std::equal(wanted.begin(), wanted.end(), now.begin()))) return false;
	Light light;
	const bool lit = LightOf(grid, light);
	(void)DeleteAllLandLayers(grid);
	for (auto picture = wanted.rbegin(); picture != wanted.rend(); ++picture)
		if (AddLandToHead(grid, *picture) && lit) Shine(*GetMapElement(grid).pLandHead, light);
	return true;
}

bool Same(const CoopSectorCorpse& a, const CoopSectorCorpse& b) noexcept
{
	const auto all = [](const CoopSectorCorpse& corpse) {
		return std::tie(corpse.column, corpse.row, corpse.x, corpse.y, corpse.type, corpse.body, corpse.direction,
			corpse.camouflage, corpse.height, corpse.onRoof, corpse.wreck, corpse.fourDirections,
			corpse.head, corpse.trousers, corpse.vest, corpse.skin);
	};
	return all(a) == all(b);
}

bool Same(const CoopSectorItem& a, const CoopSectorItem& b) noexcept
{
	return a.column == b.column && a.row == b.row && a.item == b.item && a.height == b.height && a.onRoof == b.onRoof;
}

void CopyName(const CoopSectorPaletteName& name, PaletteRepID& output) noexcept
{
	static_assert(sizeof(PaletteRepID) == std::tuple_size<CoopSectorPaletteName>::value,
		"a palette name must fit both ways");
	std::memcpy(output, name.data(), name.size());
}

INT32 AddCorpse(const CoopSectorCorpse& corpse) noexcept
{
	constexpr UINT32 Camouflage[LastCoopSectorCamouflage + 1] = {0, ROTTING_CORPSE_USE_CAMO_PALETTE,
		ROTTING_CORPSE_USE_STEALTH_PALETTE, ROTTING_CORPSE_USE_URBAN_CAMO_PALETTE,
		ROTTING_CORPSE_USE_DESERT_CAMO_PALETTE, ROTTING_CORPSE_USE_SNOW_CAMO_PALETTE};
	ROTTING_CORPSE_DEFINITION def{};
	def.ubType = corpse.type; def.ubBodyType = corpse.body; def.ubDirection = corpse.direction;
	def.sGridNo = GridOf(corpse.column, corpse.row);
	def.dXPos = static_cast<FLOAT>(corpse.x) / 16.0f; def.dYPos = static_cast<FLOAT>(corpse.y) / 16.0f;
	def.sHeightAdjustment = corpse.height;
	def.bLevel = corpse.onRoof ? 1 : 0;
	def.bVisible = 1;
	def.usFlags = ROTTING_CORPSE_USE_XY_PROVIDED | Camouflage[corpse.camouflage] | (corpse.wreck ? ROTTING_CORPSE_VEHICLE : 0u);
	CopyName(corpse.head, def.HeadPal); CopyName(corpse.trousers, def.PantsPal);
	CopyName(corpse.vest, def.VestPal); CopyName(corpse.skin, def.SkinPal);
	return AddRottingCorpseForStaticPresentation(def, corpse.fourDirections ? TRUE : FALSE);
}

void RemoveCloud(INT32 grid, bool onRoof) noexcept
{
	while (ANITILE* const cloud = GetCachedAniTileOfType(grid, onRoof ? ANI_ONROOF_LEVEL : ANI_STRUCT_LEVEL,
		ANITILE_SMOKE_EFFECT)) DeleteAniTile(cloud);
}
}

FullEngineCoopClientPresentationSectorPicture::Options
FullEngineCoopClientPresentationSectorPicture::options() noexcept
{
	return {gGameSettings.fOptions[TOPTION_BLOOD_N_GORE] != FALSE, gGameSettings.fOptions[TOPTION_ANIMATE_SMOKE] != FALSE,
		gGameSettings.fOptions[TOPTION_GLOW_ITEMS] != FALSE};
}

bool FullEngineCoopClientPresentationSectorPicture::optionsChanged() const noexcept
{
	const Options now = options();
	return drawn_ && (now.blood != drawnWith_.blood || now.movingSmoke != drawnWith_.movingSmoke ||
		now.glowingItems != drawnWith_.glowingItems);
}

void FullEngineCoopClientPresentationSectorPicture::forget() noexcept
{
	tiles_.clear(); mapFile_.clear(); clouds_.clear(); corpses_.clear(); items_.clear();
	drawnWith_ = {};
	drawn_ = false;
	leftOut_ = 0;
}

void FullEngineCoopClientPresentationSectorPicture::animate() noexcept
{
	if (drawn_) (void)UpdateAniTilesForStaticPresentation();
}

FullEngineCoopClientPresentationSectorPicture::Changed
FullEngineCoopClientPresentationSectorPicture::draw(const CoopSectorPictureStore& picture) noexcept
{
	if (!IsWorldPreparedForStaticPresentation() || gpWorldLevelData == nullptr ||
		picture.world().columns != WORLD_COLS || picture.world().rows != WORLD_ROWS) return Changed::Nothing;
	Changed changed = Changed::Nothing;
	leftOut_ = 0;
	try
	{
		const Options now = options();
		if (drawn_ && now.blood != drawnWith_.blood)
		{
			for (const Corpse& corpse : corpses_) RemoveCorpse(corpse.slot);
			corpses_.clear();
			changed = Changed::Things;
		}
		if (drawn_ && now.movingSmoke != drawnWith_.movingSmoke)
		{
			for (const auto& cloud : clouds_) RemoveCloud(cloud.first.first, cloud.first.second);
			clouds_.clear();
			changed = Changed::Things;
		}
		if (drawn_ && now.glowingItems != drawnWith_.glowingItems)
		{
			RemoveItemPicturesForStaticPresentation();
			items_.clear();
			changed = Changed::Things;
		}
		drawnWith_ = now;
		drawn_ = true;

		const Changed terrain = drawTerrain(picture);
		if (terrain != Changed::Nothing) changed = terrain;
		const bool corpses = drawCorpses(picture), items = drawItems(picture), clouds = drawClouds(picture);
		if (changed == Changed::Nothing && (corpses || items || clouds)) changed = Changed::Things;
	}
	catch (...)
	{
		// Without memory the picture stays unfinished. The next change completes it.
		++leftOut_;
		changed = Changed::Walls;
	}
	if (changed != Changed::Nothing)
	{
		InvalidateWorldRedundency();
		SetRenderFlags(RENDER_FLAG_FULL);
	}
	return changed;
}

FullEngineCoopClientPresentationSectorPicture::Changed
FullEngineCoopClientPresentationSectorPicture::drawTerrain(const CoopSectorPictureStore& picture)
{
	std::map<std::int32_t, Tile> wanted;
	for (const auto& [key, page] : picture.pages())
		for (const CoopSectorTerrain& tile : page.terrain)
		{
			Tile& target = wanted[GridOf(tile.column, tile.row)];
			target.layers = tile.layers;
			for (std::size_t layer = 0; layer < CoopSectorLayers; ++layer)
				for (const std::uint16_t is : tile.pictures[layer])
				{
					if (is >= giNumberOfTiles) { ++leftOut_; continue; }
					const UINT32 type = gTileDatabase[is].fType;
					// Blood is only for those who want to see it.
					if (!drawnWith_.blood && layer == static_cast<std::size_t>(CoopSectorLayer::Objects) &&
						(type == HUMANBLOOD || type == CREATUREBLOOD)) continue;
					target.pictures[layer].push_back(is);
				}
		}

	// The tiles to do. One that is no longer told looks like the map file again.
	std::map<std::int32_t, Tile> todo;
	for (const auto& [grid, tile] : wanted)
	{
		const auto drawn = tiles_.find(grid);
		if (drawn != tiles_.end() && drawn->second.layers == tile.layers && drawn->second.pictures == tile.pictures) continue;
		todo[grid] = tile;
	}
	for (const auto& [grid, map] : mapFile_)
	{
		const auto told = wanted.find(grid);
		const std::uint8_t over = told == wanted.end() ? map.layers :
			static_cast<std::uint8_t>(map.layers & ~told->second.layers);
		if (!over) continue;
		Tile& back = todo[grid];
		for (std::size_t layer = 0; layer < CoopSectorLayers; ++layer)
			if (over & (1u << layer))
			{
				back.layers = static_cast<std::uint8_t>(back.layers | (1u << layer));
				back.pictures[layer] = map.pictures[layer];
			}
	}
	if (todo.empty()) return Changed::Nothing;

	// Remember the map's own picture before the first change of a layer.
	for (const auto& [grid, tile] : todo)
	{
		Tile& map = mapFile_[grid];
		CoopSectorLayerPictures pictures{};
		for (std::size_t layer = 0; layer < CoopSectorLayers; ++layer)
		{
			if (!(tile.layers & (1u << layer)) || (map.layers & (1u << layer))) continue;
			const std::size_t count = ReadCoopSectorTileLayer(grid, static_cast<CoopSectorLayer>(layer), pictures);
			map.pictures[layer].assign(pictures.begin(), pictures.begin() + static_cast<std::ptrdiff_t>(count));
			map.layers = static_cast<std::uint8_t>(map.layers | (1u << layer));
		}
	}

	// First everything that goes, on all tiles: a thing can stand on several.
	bool walls = false;
	std::map<std::int32_t, bool> unfinished;
	for (const auto& [grid, tile] : todo)
		for (const CoopSectorLayer layer : LayersAboveLand)
		{
			if (!(tile.layers & Bit(layer))) continue;
			const bool gone = TakeAway(grid, layer, tile.pictures[static_cast<std::size_t>(layer)]);
			walls = walls || (gone && layer != CoopSectorLayer::Objects);
		}
	for (const auto& [grid, tile] : todo)
	{
		if (tile.layers & Bit(CoopSectorLayer::Land))
			(void)ReplaceLand(grid, tile.pictures[static_cast<std::size_t>(CoopSectorLayer::Land)]);
		for (const CoopSectorLayer layer : LayersAboveLand)
		{
			if (!(tile.layers & Bit(layer))) continue;
			const Targets& pictures = tile.pictures[static_cast<std::size_t>(layer)];
			const std::uint32_t leftOut = PutIn(grid, layer, pictures);
			// A thing brings its own shadow, which may be told already.
			if (layer == CoopSectorLayer::Shadows) (void)TakeAway(grid, layer, pictures);
			if (leftOut) unfinished[grid] = true;
			leftOut_ += leftOut;
			walls = walls || layer != CoopSectorLayer::Objects;
		}
	}

	// A room that was looked into keeps its roof off, whatever came down there.
	for (const auto& [grid, tile] : todo)
	{
		if (!(tile.layers & (Bit(CoopSectorLayer::Structures) | Bit(CoopSectorLayer::Roof) | Bit(CoopSectorLayer::OnRoof))))
			continue;
		// The end of a roof hides with the room behind it (SetGridNoRevealedFlag).
		for (const INT32 room : {grid, grid % WORLD_COLS ? grid - 1 : -1, grid - WORLD_COLS})
			if (room >= 0 && (GetMapElement(room).uiFlags & MAPELEMENT_REVEALED)) SetGridNoRevealedFlag(room);
		INT16 column = 0, row = 0;
		ConvertGridNoToXY(grid, &column, &row);
		SetRecalculateWireFrameFlagRadius(column, row, 2);
	}
	ExamineSlantRoofFOVSlots();
	if (walls) CalculateWorldWireFrameTiles(FALSE);

	for (const auto& [grid, tile] : todo)
	{
		const auto told = wanted.find(grid);
		if (told == wanted.end()) { tiles_.erase(grid); mapFile_.erase(grid); continue; }
		Tile& map = mapFile_[grid];
		map.layers = static_cast<std::uint8_t>(map.layers & told->second.layers);
		if (unfinished.count(grid)) tiles_.erase(grid);
		else tiles_[grid] = told->second;
	}
	return walls ? Changed::Walls : Changed::Things;
}

bool FullEngineCoopClientPresentationSectorPicture::drawClouds(const CoopSectorPictureStore& picture)
{
	std::map<std::pair<std::int32_t, bool>, Cloud> wanted;
	for (const auto& [key, page] : picture.pages())
		for (const CoopSectorCloud& cloud : page.clouds)
			wanted[{GridOf(cloud.column, cloud.row), cloud.onRoof}] = {cloud.type, cloud.thinning};
	const auto same = [](const auto& cloud, const auto& clouds) {
		const auto found = clouds.find(cloud.first);
		return found != clouds.end() && found->second.type == cloud.second.type &&
			found->second.thinning == cloud.second.thinning;
	};
	bool changed = false;
	for (auto cloud = clouds_.begin(); cloud != clouds_.end();)
	{
		if (same(*cloud, wanted)) { ++cloud; continue; }
		RemoveCloud(cloud->first.first, cloud->first.second);
		cloud = clouds_.erase(cloud);
		changed = true;
	}
	for (const auto& cloud : wanted)
	{
		if (same(cloud, clouds_)) continue;
		const INT32 grid = cloud.first.first;
		const bool onRoof = cloud.first.second;
		if (!AddSmokeTileForStaticPresentation(static_cast<INT8>(cloud.second.type), grid, onRoof ? 1 : 0,
			cloud.second.thinning ? TRUE : FALSE))
		{
			++leftOut_;
			continue;
		}
		Light light;
		const ANITILE* const drawn = GetCachedAniTileOfType(grid, onRoof ? ANI_ONROOF_LEVEL : ANI_STRUCT_LEVEL,
			ANITILE_SMOKE_EFFECT);
		if (drawn != nullptr && drawn->pLevelNode != nullptr && LightOf(grid, light)) Shine(*drawn->pLevelNode, light);
		clouds_.insert(cloud);
		changed = true;
	}
	return changed;
}

bool FullEngineCoopClientPresentationSectorPicture::drawCorpses(const CoopSectorPictureStore& picture)
{
	std::vector<Corpse> drawn;
	std::vector<const CoopSectorCorpse*> missing;
	for (const auto& [key, page] : picture.pages())
		for (const CoopSectorCorpse& corpse : page.corpses)
		{
			const auto known = std::find_if(corpses_.begin(), corpses_.end(),
				[&](const Corpse& is) { return Same(is.is, corpse); });
			if (known == corpses_.end()) { missing.push_back(&corpse); continue; }
			drawn.push_back(*known);
			corpses_.erase(known);
		}
	const bool changed = !corpses_.empty() || !missing.empty();
	drawn.reserve(drawn.size() + missing.size());
	for (const Corpse& gone : corpses_) RemoveCorpse(gone.slot);
	corpses_.clear();
	for (const CoopSectorCorpse* const corpse : missing)
	{
		const INT32 slot = AddCorpse(*corpse);
		if (slot < 0) ++leftOut_;
		else drawn.push_back({*corpse, slot});
	}
	corpses_ = std::move(drawn);
	return changed;
}

bool FullEngineCoopClientPresentationSectorPicture::drawItems(const CoopSectorPictureStore& picture)
{
	std::vector<CoopSectorItem> wanted;
	for (const auto& [key, page] : picture.pages()) wanted.insert(wanted.end(), page.items.begin(), page.items.end());
	if (wanted.size() == items_.size() && std::equal(wanted.begin(), wanted.end(), items_.begin(),
		[](const CoopSectorItem& a, const CoopSectorItem& b) { return Same(a, b); })) return false;
	RemoveItemPicturesForStaticPresentation();
	items_.clear();
	const auto add = [&](const CoopSectorItem& item) {
		const INT32 grid = GridOf(item.column, item.row);
		if (!AddItemPictureForStaticPresentation(grid, item.onRoof ? 1 : 0, item.item, static_cast<INT8>(item.height)))
		{
			++leftOut_;
			return;
		}
		Light light;
		if (!LightOf(grid, light)) return;
		for (LEVELNODE* node = Head(grid, item.onRoof ? CoopSectorLayer::OnRoof : CoopSectorLayer::Structures);
			node != nullptr; node = node->pNext)
			if (node->uiFlags & LEVELNODE_ITEM) Shine(*node, light);
	};
	// Stock puts a new item last on the ground and first on a roof.
	for (const CoopSectorItem& item : wanted) if (!item.onRoof) add(item);
	for (auto item = wanted.rbegin(); item != wanted.rend(); ++item) if (item->onRoof) add(*item);
	items_ = std::move(wanted);
	return true;
}
