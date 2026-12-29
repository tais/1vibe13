#include "DedicatedCoopMapInventory.h"

#include "CoopItemRecords.h"
#include "DedicatedCoopAssignments.h"

#include "Animation Data.h"
#include "Assignments.h"
#include "Auto Resolve.h"
#include "Campaign.h"
#include "Font Control.h"
#include "Game Clock.h"
#include "GameSettings.h"
#include "GearTemplates.h"
#include "Handle Items.h"
#include "Interface Panels.h"
#include "Isometric Utils.h"
#include "ItemBoxActions.h"
#include "Item Types.h"
#include "Items.h"
#include "Map Information.h"
#include "Map Screen Interface.h"
#include "Map Screen Interface Map.h"
#include "Map Screen Interface Map Inventory.h"
#include "mapscreen.h"
#include "message.h"
#include "Morale.h"
#include "Overhead.h"
#include "SectorInventoryHost.h"
#include "SoldierRepository.h"
#include "Soldier macros.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "strategicmap.h"
#include "Tactical Save.h"
#include "TacticalActor.h"
#include "TacticalActorConsumables.h"
#include "TacticalActorEmploymentTypes.h"
#include "TacticalActorEquipment.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "TacticalWorldItemHost.h"
#include "Town Militia.h"
#include "Weapons.h"
#include "World Items.h"
#include "World Tile Map.h"
#include "finances.h"
#include "tiledef.h"
#include "worlddef.h"
#include "worldman.h"

#include <Multiplayer/CoopMapInventory.h>

#include <algorithm>
#include <cstdio>
#include <cwchar>
#include <deque>
#include <list>
#include <map>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace CoopSession;

// Stock's words (see DedicatedCoopPoolWords).
extern CHAR16 TacticalStr[][80];
extern CHAR16 ShortItemNames[MAXITEMS][80];
extern STR16 pMessageStrings[];
extern STR16 New113Message[];
extern STR16 gzLateLocalizedString[];
extern STR16 pMapInventoryErrorString[];
extern STR16 szRobotText[];
extern STR16 szSMilitiaResourceText[];

// Stock's own, without a header.
extern UINT32 guiMapInventoryFilter;
extern WorldItems gAllWorldItems;
BOOLEAN CanPlayerUseSectorInventory(TacticalActor* merc);
INT16 pocketTypeInSlot(TacticalActor* merc, INT16 slot);
INT32 SellItem(OBJECTTYPE& object, BOOLEAN all, BOOLEAN useModifier = TRUE);
BOOLEAN HandleNailsVestFetish(TacticalActor* merc, UINT32 slot, UINT16 replacement);
BOOLEAN ChangeZipperStatus(TacticalActor* merc, BOOLEAN closed);
void SwapGoggles(TacticalActor* merc);
void moveSectorInventoryToVehicle(TacticalActor* vehicle);
void SortSectorInventoryAmmo(bool useBoxes);
void SortSectorInventoryEjectAmmo();
void SortSectorInventoryEmptyLBE();
void SortSectorInventorySeparateAttachments();
void SortSectorInventoryStackAndMerge(bool ammoOnly);
UINT32 GetLastTimePlayerWasInSector(INT16 x, INT16 y, INT8 z);
void SetLastTimePlayerWasInSector(INT16 x, INT16 y, INT8 z);

namespace Words = DedicatedCoopPoolWords;

namespace
{
constexpr CoopBookChapter Chapter = CoopBookChapter::MapInventory;
// What of an item's flags a player may see; where a bomb is armed is not among it.
constexpr UINT16 ShownFlags = WORLD_ITEM_REACHABLE | WORLD_ITEM_TABOO_FOR_MILITIA_EQ_ALL | WORLD_ITEM_MOVE_ASSIGNMENT_IGNORE;

// The items of one sector somebody looks into: which place and handle each has.
struct Place
{
	std::uint32_t handle = 0; // 0: free
	std::uint64_t print = 0;
	INT32 grid = 0;
	UINT8 level = 0;
	CoopPoolItem shown;
};
struct Pool
{
	std::vector<Place> places;
	std::size_t more = 0;
};
using SectorKey = std::uint32_t;
constexpr SectorKey KeyOf(const CoopPoolSector& sector) noexcept
{
	return sector.x | static_cast<SectorKey>(sector.y) << 8 | static_cast<SectorKey>(sector.z) << 16;
}
std::map<SectorKey, Pool> pools;
std::map<PeerIdentity, CoopPoolSector> openFor;
std::uint32_t lastHandle = 0;

// Who took what lately: the words for the player who came too late.
struct Taken
{
	std::uint32_t handle = 0;
	std::wstring merc;
};
std::deque<Taken> takenLately;
constexpr std::size_t RememberedTakings = 64;

bool Loaded(const CoopPoolSector& sector) noexcept
{
	return IsJa2TacticalWorldLoaded() && gWorldSectorX == sector.x && gWorldSectorY == sector.y && gbWorldSectorZ == sector.z;
}
bool SeenByPlayers(const WORLDITEM& item) noexcept
{
	return IsMapScreenWorldItemVisibleInMapInventory(const_cast<WORLDITEM*>(&item)) != FALSE;
}
bool InWorld(INT32 grid) noexcept
{
	return !TileIsOutOfBounds(grid) && static_cast<std::size_t>(grid) < GetWorldTileMapSize();
}
constexpr INT32 MAPCREATE_STRUCT::* EntryPoints[] = {&MAPCREATE_STRUCT::sCenterGridNo, &MAPCREATE_STRUCT::sNorthGridNo,
	&MAPCREATE_STRUCT::sEastGridNo, &MAPCREATE_STRUCT::sSouthGridNo, &MAPCREATE_STRUCT::sWestGridNo};

// Stock's filter hides items from its own functions; nothing of that may outlast one of ours.
class Filter
{
public:
	explicit Filter(UINT32 classes) noexcept : before_(guiMapInventoryFilter) { guiMapInventoryFilter = classes; }
	~Filter() { guiMapInventoryFilter = before_; }
	Filter(const Filter&) = delete;
	Filter& operator=(const Filter&) = delete;
private:
	UINT32 before_;
};

const std::vector<WORLDITEM>* ItemsOf(const CoopPoolSector& sector, std::size_t& count) noexcept
{
	count = 0;
	if (Loaded(sector))
	{
		count = (std::min)(static_cast<std::size_t>(guiNumWorldItems), gWorldItems.size());
		return &gWorldItems;
	}
	const INT32 row = FindWorldItemSector(sector.x, sector.y, sector.z);
	if (row < 0) return nullptr;
	const std::vector<WORLDITEM>& items = gAllWorldItems.Items[row];
	count = (std::min)(static_cast<std::size_t>(gAllWorldItems.NumItems[row]), items.size());
	return &items;
}

std::uint64_t Print(const std::vector<std::uint8_t>& bytes) noexcept
{
	std::uint64_t value = 14695981039346656037ull;
	for (const std::uint8_t byte : bytes) value = (value ^ byte) * 1099511628211ull;
	return value;
}
std::uint32_t NewHandle() noexcept
{
	lastHandle = lastHandle >= MaximumCoopPoolHandle ? 1 : lastHandle + 1;
	return lastHandle;
}

// Gives the items their places. An item stock knows nothing new about keeps its own; one
// that changed (a gun cooled, a pile shrank) is still the same when it lies where it lay.
// `known` holds the handles an order has already settled. The handles, one for each item;
// 0 for those there is no place for.
std::vector<std::uint32_t> Settle(Pool& pool, const std::vector<const WORLDITEM*>& items, const std::vector<std::uint32_t>& known)
{
	struct Fresh { Place place; bool settled = false; };
	std::vector<Fresh> fresh(items.size());
	for (std::size_t i = 0; i < items.size(); ++i)
	{
		Place& place = fresh[i].place;
		place.grid = items[i]->sGridNo;
		place.level = items[i]->ubLevel;
		place.shown.flags = items[i]->usFlags & ShownFlags;
		place.shown.gridNo = place.grid > 0 ? static_cast<std::uint32_t>(place.grid) : 0;
		place.shown.item = CaptureCoopItem(items[i]->object);
		CoopBookWriter bytes;
		WriteCoopItem(bytes, place.shown.item);
		place.print = Print(bytes.bytes());
	}
	std::vector<std::uint32_t> handles(items.size(), 0);
	std::vector<std::uint8_t> claimed(pool.places.size(), 0);
	const auto settle = [&](std::size_t item, std::size_t place) {
		handles[item] = fresh[item].place.handle = fresh[item].place.shown.handle = pool.places[place].handle;
		pool.places[place] = std::move(fresh[item].place);
		fresh[item].settled = true;
		claimed[place] = 1;
	};
	std::unordered_map<std::uint32_t, std::size_t> byHandle;
	for (std::size_t i = 0; i < pool.places.size(); ++i)
		if (pool.places[i].handle) byHandle.emplace(pool.places[i].handle, i);
	for (std::size_t i = 0; i < items.size() && i < known.size(); ++i)
	{
		const auto found = known[i] ? byHandle.find(known[i]) : byHandle.end();
		if (found != byHandle.end() && !claimed[found->second]) settle(i, found->second);
	}
	// First by what the item is, then by where it lies.
	for (const bool same : {true, false})
	{
		std::unordered_multimap<std::uint64_t, std::size_t> left;
		// The last one put in is found first here and there; from the back they stay in order.
		for (std::size_t i = pool.places.size(); i-- > 0;)
			if (pool.places[i].handle && !claimed[i])
				left.emplace(same ? pool.places[i].print : pool.places[i].shown.item.item, i);
		for (std::size_t i = 0; i < items.size() && !left.empty(); ++i)
		{
			if (fresh[i].settled) continue;
			const Place& place = fresh[i].place;
			const auto range = left.equal_range(same ? place.print : place.shown.item.item);
			auto best = range.second;
			for (auto it = range.first; it != range.second; ++it)
			{
				const Place& old = pool.places[it->second];
				if (old.grid == place.grid && old.level == place.level && (best == range.second || it->second < best->second)) best = it;
			}
			if (best == range.second) continue;
			const std::size_t at = best->second;
			left.erase(best);
			settle(i, at);
		}
	}
	for (std::size_t i = 0; i < pool.places.size(); ++i)
		if (!claimed[i]) pool.places[i] = Place{};
	pool.more = 0;
	std::size_t room = 0;
	for (std::size_t i = 0; i < items.size(); ++i)
	{
		if (fresh[i].settled) continue;
		while (room < pool.places.size() && pool.places[room].handle) ++room;
		if (room == pool.places.size())
		{
			if (room == MaximumCoopPoolPlaces) { ++pool.more; continue; }
			pool.places.emplace_back();
		}
		Place& place = fresh[i].place;
		handles[i] = place.handle = place.shown.handle = NewHandle();
		pool.places[room] = std::move(place);
	}
	while (!pool.places.empty() && !pool.places.back().handle) pool.places.pop_back();
	return handles;
}

// Stock works out the way to every item of the loaded sector when its map screen opens it
// (HandleAllReachAbleItemsInTheSector): what a fight has left there counts as out of reach
// until then. The inventory of a player who has it open already gets things as well, so
// this is done again for each that was never looked at: the search goes over the whole map
// and is not one for every page.
std::vector<TacticalWorldItemId> outOfReach; // in stock's order, those found to be so

void FindTheWay(const CoopPoolSector& sector, bool anew)
{
	if (!Loaded(sector)) return;
	std::vector<TacticalWorldItemId> left;
	const std::size_t count = (std::min)(static_cast<std::size_t>(guiNumWorldItems), gWorldItems.size());
	const auto list = [&] {
		left.clear();
		for (std::size_t i = 0; i < count; ++i)
			if (gWorldItems[i].fExists && !(gWorldItems[i].usFlags & WORLD_ITEM_REACHABLE) && SeenByPlayers(gWorldItems[i]))
				left.push_back(GetJa2TacticalWorldItemDirectory().identity(static_cast<std::uint32_t>(i)));
	};
	const Filter all(IC_MAPFILTER_ALL);
	list();
	const auto before = [](const TacticalWorldItemId& one, const TacticalWorldItemId& other) {
		return one.slot != other.slot ? one.slot < other.slot : one.incarnation < other.incarnation;
	};
	if (!anew && (IsJa2TacticalCombatActive() || std::includes(outOfReach.begin(), outOfReach.end(), left.begin(), left.end(), before))) return;
	// Stock's search starts at the first of these a map has, and looks at the tile of each item.
	const auto start = std::find_if(std::begin(EntryPoints), std::end(EntryPoints), [](const auto point) { return gMapInformation.*point != -1; });
	const bool sound = gubWorldMovementCosts && start != std::end(EntryPoints) && gMapInformation.**start > 0 && InWorld(gMapInformation.**start) &&
		std::all_of(gWorldItems.begin(), gWorldItems.begin() + static_cast<std::ptrdiff_t>(count),
			[](const WORLDITEM& item) { return !item.fExists || InWorld(item.sGridNo); });
	if (sound)
	{
		HandleAllReachAbleItemsInTheSector(sector.x, sector.y, static_cast<INT8>(sector.z));
		list();
	}
	outOfReach = std::move(left);
}

Pool& Refresh(const CoopPoolSector& sector)
{
	FindTheWay(sector, false);
	const Filter all(IC_MAPFILTER_ALL);
	std::size_t count = 0;
	const std::vector<WORLDITEM>* const items = ItemsOf(sector, count);
	std::vector<const WORLDITEM*> seen;
	for (std::size_t i = 0; items && i < count; ++i)
		if (SeenByPlayers((*items)[i])) seen.push_back(&(*items)[i]);
	Pool& pool = pools[KeyOf(sector)];
	(void)Settle(pool, seen, {});
	return pool;
}

bool BattleIn(const CoopPoolSector& sector)
{
	INT16 x = 0, y = 0, z = 0;
	return GetCurrentBattleSectorXYZAndReturnTRUEIfThereIsABattle(&x, &y, &z) && x == sector.x && y == sector.y && z == sector.z;
}

// As SellItem works it out.
std::uint16_t PriceDivisor() noexcept
{
	if (!gGameExternalOptions.fSellAll) return 0;
	const int modifier = gGameExternalOptions.iPriceModifier;
	int divisor = modifier;
	if (modifier == 0 || modifier == -1)
	{
		const float progress = static_cast<float>(CurrentPlayerProgressPercentage());
		divisor = static_cast<int>((modifier == 0 ? progress : 100.0f - progress) / 5.0f + 0.5f);
	}
	return static_cast<std::uint16_t>((std::max)(1, divisor));
}

// The sector's items while an order works on them, laid out for stock's own functions as
// its map screen has them: the ones the player looks at in its list, the rest beside it.
// Nothing of the sector changes before keep().
class Bench
{
public:
	Bench(const CoopPoolSector& sector, TacticalActor* selected, UINT32 filter = IC_MAPFILTER_ALL) :
		sector_(sector), filter_(filter & IC_MAPFILTER_ALL)
	{
		if (sector.any())
		{
			loaded_ = Loaded(sector);
			FindTheWay(sector, false);
			std::size_t count = 0;
			const std::vector<WORLDITEM>* const items = ItemsOf(sector, count);
			std::vector<const WORLDITEM*> seen;
			for (std::size_t i = 0; items && i < count; ++i)
				if (SeenByPlayers((*items)[i])) seen.push_back(&(*items)[i]);
			const std::vector<std::uint32_t> all = Settle(pools[KeyOf(sector)], seen, {});
			const Filter shown(filter_);
			std::size_t next = 0;
			if (loaded_) there_.resize(count);
			for (std::size_t i = 0; items && i < count; ++i)
			{
				const WORLDITEM& item = (*items)[i];
				if (!item.fExists || !item.object.exists()) continue;
				const bool visible = next < seen.size() && seen[next] == &item;
				const std::uint32_t handle = visible ? all[next++] : 0;
				const bool worked = visible && SeenByPlayers(item);
				if (loaded_) there_[i] = {handle, worked};
				if (worked)
				{
					list_.push_back(item);
					handles.push_back(handle);
					lies_.push_back(loaded_ ? static_cast<INT32>(i) : -1);
				}
				else if (!loaded_) { aside_.push_back(item); asideHandles_.push_back(handle); }
			}
			// What the player is shown has cooled since anybody was there.
			if (!loaded_)
			{
				HandleSectorCooldownFunctions(sector.x, sector.y, sector.z, list_, static_cast<UINT32>(list_.size()), TRUE);
				HandleSectorCooldownFunctions(sector.x, sector.y, sector.z, aside_, static_cast<UINT32>(aside_.size()), TRUE);
			}
		}
		// Stock's tools hold on to an item while they put others down, and its list moves in
		// memory when it grows: enough empty places keep that from happening.
		std::size_t room = 64;
		for (WORLDITEM& item : list_) room += RoomFor(item.object, 0);
		if (selected)
			for (std::size_t slot = 0; slot < selected->inventory().size(); ++slot) room += RoomFor(selected->inventory()[slot], 0);
		list_.resize(list_.size() + room);
		handles.resize(list_.size(), 0);
		lies_.resize(list_.size(), -1);

		outer_ = current_;
		current_ = this;
		std::swap(list_, pInventoryPoolList);
		character_ = gCharactersList[0];
		info_ = bSelectedInfoChar;
		mapX_ = sSelMapX;
		mapY_ = sSelMapY;
		mapZ_ = iCurrentMapSectorZ;
		slots_ = MAP_INVENTORY_POOL_SLOT_COUNT;
		if (selected)
		{
			gCharactersList[0].usSolID = selected->identity().id();
			gCharactersList[0].fValid = TRUE;
			bSelectedInfoChar = 0;
		}
		if (sector.any())
		{
			sSelMapX = sector.x;
			sSelMapY = sector.y;
			iCurrentMapSectorZ = sector.z;
		}
		if (MAP_INVENTORY_POOL_SLOT_COUNT <= 0) MAP_INVENTORY_POOL_SLOT_COUNT = 45;
		if (loaded_) findGround(selected);
		host_ = gSectorInventoryHost;
		gSectorInventoryHost = &Take;
	}
	~Bench() { leave(); }
	Bench(const Bench&) = delete;
	Bench& operator=(const Bench&) = delete;

	std::vector<WORLDITEM>& list() noexcept { return pInventoryPoolList; }
	// One for each place of the list, 0 for what is new there.
	std::vector<std::uint32_t> handles;
	static constexpr std::size_t Nowhere = static_cast<std::size_t>(-1);

	std::size_t find(std::uint32_t handle) const noexcept
	{
		for (std::size_t i = 0; handle && i < handles.size(); ++i) if (handles[i] == handle) return i;
		return Nowhere;
	}
	// Something had nowhere to go: the order cannot stand.
	bool overflowed() const noexcept { return overflowed_; }
	bool any() const noexcept { return sector_.any(); }

	// Whatever lies in this place next is something else.
	void empty(std::size_t at) noexcept
	{
		handles[at] = 0;
		lies_[at] = -1;
	}
	// No, it is that one again.
	void refill(std::size_t at, std::uint32_t handle) noexcept
	{
		handles[at] = handle;
		lies_[at] = whereabouts(handle);
	}

	// Onto the first pile of its kind, else a place of its own, as stock's Ctrl does it.
	void putAway(OBJECTTYPE& object)
	{
		if (!any() || !ground_) { overflowed_ = true; return; }
		(void)AutoPlaceObjectInInventoryStash(&object, grid_, level_);
	}
	// A place of its own, `wish` when that is free. A backpack somebody has laid off stays
	// theirs wherever it is put.
	std::size_t putDown(OBJECTTYPE& object, std::size_t wish = Nowhere, SoldierID owner = NOBODY)
	{
		if (!any() || !ground_) { overflowed_ = true; return Nowhere; }
		std::vector<WORLDITEM>& items = list();
		std::size_t at = wish < items.size() && !items[wish].object.exists() ? wish : 0;
		while (at < items.size() && items[at].object.exists()) ++at;
		if (at == items.size()) items.emplace_back();
		fit();
		empty(at);
		WORLDITEM& item = items[at];
		item.initialize();
		item.object = object;
		object.initialize();
		item.fExists = TRUE;
		item.bVisible = 1;
		item.sGridNo = grid_;
		item.ubLevel = static_cast<UINT8>(level_);
		item.soldierID = owner;
		item.usFlags = WORLD_ITEM_REACHABLE;
		if (grid_ == -1) item.usFlags |= WORLD_ITEM_GRIDNO_NOT_SET_USE_ENTRY_POINT;
		return at;
	}
	std::vector<UINT16> kinds()
	{
		std::vector<UINT16> kinds;
		for (const WORLDITEM& item : list()) kinds.push_back(item.object.usItem);
		return kinds;
	}
	// One of stock's own functions worked on the list: where something else lies now, that is
	// new there, and lies where the merc is.
	void renew(const std::vector<UINT16>& before)
	{
		std::vector<WORLDITEM>& items = list();
		fit();
		for (std::size_t i = 0; i < items.size(); ++i)
		{
			if (i < before.size() && before[i] == items[i].object.usItem) continue;
			empty(i);
			if (!items[i].object.exists()) continue;
			if (!ground_) { overflowed_ = true; return; }
			items[i].sGridNo = grid_;
			items[i].ubLevel = static_cast<UINT8>(level_);
			items[i].soldierID = NOBODY;
			if (grid_ == -1) items[i].usFlags |= WORLD_ITEM_GRIDNO_NOT_SET_USE_ENTRY_POINT;
		}
	}
	// The sector is now as the list says, and `handles` tells what each place of it is
	// called. Without `sameItems` stock carried the items to other places meanwhile.
	void keep(bool sameItems = true)
	{
		if (!any()) { leave(); return; }
		fit();
		if (loaded_)
		{
			// From here on stock puts things into the world itself again.
			leave();
			layOut(sameItems);
			return;
		}
		std::vector<WORLDITEM> all;
		std::vector<std::uint32_t> known;
		std::vector<std::size_t> from;
		std::vector<WORLDITEM>& items = list();
		for (std::size_t i = 0; i < items.size(); ++i)
		{
			if (!items[i].object.exists()) { handles[i] = 0; continue; }
			items[i].fExists = TRUE;
			items[i].bVisible = 1;
			all.push_back(items[i]);
			known.push_back(sameItems ? handles[i] : 0);
			from.push_back(i);
		}
		for (std::size_t i = 0; i < aside_.size(); ++i)
		{
			all.push_back(aside_[i]);
			known.push_back(asideHandles_[i]);
		}
		leave();
		UpdateWorldItems(sector_.x, sector_.y, sector_.z, static_cast<UINT32>(all.size()), all);
		if (all.empty())
			SetNumberOfVisibleWorldItemsInSectorStructureForSector(sector_.x, sector_.y, static_cast<INT8>(sector_.z), 0);
		SetLastTimePlayerWasInSector(sector_.x, sector_.y, static_cast<INT8>(sector_.z));
		const Filter everything(IC_MAPFILTER_ALL);
		std::vector<const WORLDITEM*> seen;
		std::vector<std::uint32_t> seenKnown;
		std::vector<std::size_t> seenFrom;
		for (std::size_t i = 0; i < all.size(); ++i)
			if (SeenByPlayers(all[i]))
			{
				seen.push_back(&all[i]);
				seenKnown.push_back(known[i]);
				seenFrom.push_back(i < from.size() ? from[i] : Nowhere);
			}
		const std::vector<std::uint32_t> settled = Settle(pools[KeyOf(sector_)], seen, seenKnown);
		for (std::size_t i = 0; i < settled.size(); ++i)
			if (seenFrom[i] != Nowhere) handles[seenFrom[i]] = settled[i];
	}

private:
	static std::size_t RoomFor(OBJECTTYPE& object, unsigned depth)
	{
		if (!object.exists()) return 0;
		std::size_t room = 1;
		for (int i = 0; i < object.ubNumberOfObjects; ++i)
		{
			room += 1 + object[i]->attachments.size();
			if (depth > 2 || !object.IsActiveLBE(i)) continue;
			if (LBENODE* const pack = object.GetLBEPointer(i))
				for (OBJECTTYPE& pocket : pack->inv) room += RoomFor(pocket, depth + 1);
		}
		return room;
	}
	void fit()
	{
		handles.resize(pInventoryPoolList.size(), 0);
		lies_.resize(pInventoryPoolList.size(), -1);
	}
	INT32 whereabouts(std::uint32_t handle) const noexcept
	{
		for (std::size_t i = 0; handle && i < there_.size(); ++i)
			if (there_[i].handle == handle && there_[i].worked) return static_cast<INT32>(i);
		return -1;
	}
	// Nothing is lost there: in the water most things would be.
	static bool Firm(INT32 grid, INT8 level) noexcept
	{
		return grid > 0 && InWorld(grid) && (level > 0 || !TERRAIN_IS_WATER(GetTerrainType(grid)));
	}
	// Where in the loaded sector things are put: at the merc's feet; when nothing stays
	// there, or the merc came while another map was loaded and still has a place of that
	// one, then beside somebody else, else where one gets into the map.
	void findGround(TacticalActor* selected)
	{
		ground_ = true;
		const auto beside = [&](TacticalActor* merc) {
			if (!merc || !merc->roster().active() || !merc->roster().inSector() || !Firm(merc->position().gridNo(), merc->position().level())) return false;
			grid_ = merc->position().gridNo();
			level_ = merc->position().level();
			return true;
		};
		if (beside(selected)) return;
		for (SoldierID id = gTacticalStatus.Team[gbPlayerNum].bFirstID; id <= gTacticalStatus.Team[gbPlayerNum].bLastID; ++id)
			if (beside(GetJa2SoldierRepository().resolve(id.i))) return;
		level_ = 0;
		for (const auto point : EntryPoints)
		{
			grid_ = gMapInformation.*point;
			if (Firm(grid_, 0)) return;
		}
		ground_ = false;
	}

	// AddItemToWorld arms these by themselves.
	static bool Armed(const WORLDITEM& item)
	{
		if (item.usFlags & WORLD_ITEM_ARMED_BOMB) return true;
		OBJECTTYPE& object = const_cast<OBJECTTYPE&>(item.object);
		const INT8 detonator = object[0]->data.misc.bDetonatorType;
		return (Item[object.usItem].usItemClass & IC_BOMB) && (detonator == BOMB_TIMED || detonator == BOMB_REMOTE);
	}
	static bool SameThere(const WORLDITEM& before, const WORLDITEM& now)
	{
		return before.fExists && before.object.usItem == now.object.usItem && before.sGridNo == now.sGridNo && before.ubLevel == now.ubLevel &&
			Armed(before) == Armed(now);
	}
	INT32 lay(const WORLDITEM& item, INT32 grid, INT8 level)
	{
		OBJECTTYPE object = item.object;
		INT32 at = -1;
		(void)AddItemToPoolAndGetIndex(grid, &object, 1, static_cast<UINT8>(level), item.usFlags, item.bRenderZHeightAboveLevel, item.soldierID, &at);
		return at;
	}
	// The loaded sector itself is changed only where the list is different: what still lies
	// there stays the very same thing in stock's world. A teammate's merc may be on the way
	// to it, it may hang on a trigger, or lie in a box somebody has shut meanwhile.
	void layOut(bool sameItems)
	{
		const Filter everything(IC_MAPFILTER_ALL);
		Pool& pool = pools[KeyOf(sector_)];
		if (!sameItems)
		{
			std::vector<const WORLDITEM*> seen;
			std::vector<std::uint32_t> known;
			std::vector<std::size_t> from;
			for (std::size_t i = 0; i < list_.size(); ++i)
			{
				empty(i);
				if (!list_[i].object.exists()) continue;
				seen.push_back(&list_[i]);
				from.push_back(i);
			}
			known.resize(seen.size(), 0);
			for (std::size_t i = 0; i < there_.size(); ++i)
				if (there_[i].handle && !there_[i].worked)
				{
					seen.push_back(&gWorldItems[i]);
					known.push_back(there_[i].handle);
				}
			const std::vector<std::uint32_t> settled = Settle(pool, seen, known);
			std::unordered_map<std::uint32_t, INT32> places;
			for (std::size_t i = 0; i < there_.size(); ++i)
				if (there_[i].handle && there_[i].worked) places.emplace(there_[i].handle, static_cast<INT32>(i));
			for (std::size_t i = 0; i < from.size(); ++i)
			{
				handles[from[i]] = settled[i];
				const auto found = places.find(settled[i]);
				if (settled[i] && found != places.end()) lies_[from[i]] = found->second;
			}
		}

		std::vector<std::uint8_t> stays(there_.size(), 0);
		for (std::size_t i = 0; i < list_.size(); ++i)
		{
			INT32& at = lies_[i];
			if (at < 0) continue;
			if (list_[i].object.exists() && !stays[at] && SameThere(gWorldItems[at], list_[i])) stays[at] = 1;
			else at = -1;
		}
		for (std::size_t i = 0; i < there_.size(); ++i)
			if (there_[i].worked && !stays[i] && gWorldItems[i].fExists &&
				!RemoveItemFromPool(gWorldItems[i].sGridNo, static_cast<INT32>(i), gWorldItems[i].ubLevel))
				RemoveItemFromWorld(static_cast<INT32>(i));
		for (std::size_t i = 0; i < list_.size(); ++i)
		{
			WORLDITEM& item = list_[i];
			if (!item.object.exists()) continue;
			if (lies_[i] >= 0)
			{
				WORLDITEM& there = gWorldItems[lies_[i]];
				there.usFlags = item.usFlags;
				there.soldierID = item.soldierID;
				// Stock's piles on the ground are no larger than this; the rest is another one.
				const UINT8 most = ItemSlotLimit(&item.object, STACK_SIZE_LIMIT);
				if (item.object.ubNumberOfObjects <= most) { there.object = item.object; continue; }
				OBJECTTYPE pile;
				(void)item.object.MoveThisObjectTo(pile, most);
				there.object = pile;
				if (item.object.exists()) (void)lay(item, there.sGridNo, static_cast<INT8>(there.ubLevel));
				continue;
			}
			// Carried off by stock's tools to where nothing stays: beside the merc then.
			const bool firm = Firm(item.sGridNo, static_cast<INT8>(item.ubLevel));
			lies_[i] = lay(item, firm || !ground_ ? item.sGridNo : grid_, firm || !ground_ ? static_cast<INT8>(item.ubLevel) : level_);
		}

		std::unordered_map<INT32, std::uint32_t> names;
		for (std::size_t i = 0; i < there_.size(); ++i)
			if (there_[i].handle && !there_[i].worked) names.emplace(static_cast<INT32>(i), there_[i].handle);
		for (std::size_t i = 0; i < list_.size(); ++i)
			if (lies_[i] >= 0 && handles[i]) names.emplace(lies_[i], handles[i]);
		std::vector<const WORLDITEM*> seen;
		std::vector<std::uint32_t> known;
		std::vector<INT32> at;
		UINT32 visible = 0;
		const std::size_t count = (std::min)(static_cast<std::size_t>(guiNumWorldItems), gWorldItems.size());
		for (std::size_t i = 0; i < count; ++i)
		{
			if (!SeenByPlayers(gWorldItems[i])) continue;
			visible += gWorldItems[i].object.ubNumberOfObjects;
			seen.push_back(&gWorldItems[i]);
			at.push_back(static_cast<INT32>(i));
			const auto found = names.find(static_cast<INT32>(i));
			known.push_back(found == names.end() ? 0 : found->second);
		}
		SetNumberOfVisibleWorldItemsInSectorStructureForSector(sector_.x, sector_.y, static_cast<INT8>(sector_.z), visible);
		const std::vector<std::uint32_t> settled = Settle(pool, seen, known);
		names.clear();
		for (std::size_t i = 0; i < settled.size(); ++i) names.emplace(at[i], settled[i]);
		for (std::size_t i = 0; i < list_.size(); ++i)
		{
			const auto found = lies_[i] >= 0 ? names.find(lies_[i]) : names.end();
			handles[i] = found == names.end() ? 0 : found->second;
		}
	}
	static bool Take(OBJECTTYPE& object)
	{
		if (!current_) return false;
		current_->putAway(object);
		return true;
	}
	void leave() noexcept
	{
		if (!bound_) return;
		bound_ = false;
		gSectorInventoryHost = host_;
		std::swap(list_, pInventoryPoolList);
		gCharactersList[0] = character_;
		bSelectedInfoChar = info_;
		sSelMapX = mapX_;
		sSelMapY = mapY_;
		iCurrentMapSectorZ = mapZ_;
		MAP_INVENTORY_POOL_SLOT_COUNT = slots_;
		current_ = outer_;
	}

	inline static Bench* current_ = nullptr;
	CoopPoolSector sector_;
	UINT32 filter_;
	// `ground_`: there is somewhere to put things. In a sector that is not loaded stock finds
	// the place when it is.
	bool loaded_ = false, bound_ = true, overflowed_ = false, ground_ = true;
	std::vector<WORLDITEM> list_, aside_;
	std::vector<std::uint32_t> asideHandles_;
	// The loaded sector: what each of stock's world items is called and whether it is in the
	// list, and which of them each place of the list is; -1 for something new.
	struct There { std::uint32_t handle = 0; bool worked = false; };
	std::vector<There> there_;
	std::vector<INT32> lies_;
	Bench* outer_ = nullptr;
	SectorInventoryHost host_ = nullptr;
	MapScreenCharacterSt character_{};
	INT16 info_ = -1;
	UINT16 mapX_ = 0, mapY_ = 0;
	INT32 mapZ_ = 0, slots_ = 0, grid_ = -1;
	INT8 level_ = 0;
};

// The mercs' side of an order that may still fail: unless kept, they have everything back.
class Pockets
{
public:
	Pockets() : packs_(LBEArray) {}
	~Pockets()
	{
		if (kept_) return;
		for (auto& [merc, before] : mercs_) merc->inventory() = before;
		LBEArray = packs_;
	}
	Pockets(const Pockets&) = delete;
	Pockets& operator=(const Pockets&) = delete;
	void remember(TacticalActor& merc)
	{
		for (const auto& [known, before] : mercs_) if (known == &merc) return;
		mercs_.emplace_back(&merc, merc.inventory());
	}
	void keep() noexcept
	{
		kept_ = true;
		for (auto& [merc, before] : mercs_)
		{
			// What the map screen does after each such click.
			for (const std::size_t slot : {std::size_t{HANDPOS}, std::size_t{SECONDHANDPOS}, std::size_t{HEAD1POS}, std::size_t{HEAD2POS}})
				if (slot < before.size() && merc->inventory()[slot].usItem != before[slot].usItem)
					HandleTacticalEffectsOfEquipmentChange(merc, static_cast<UINT32>(slot), before[slot].usItem, merc->inventory()[slot].usItem);
			if (AM_A_ROBOT(merc))
				for (std::size_t slot = HANDPOS + 1; slot < before.size(); ++slot)
					if (slot != SECONDHANDPOS && merc->inventory()[slot].usItem != before[slot].usItem)
						HandleTacticalEffectsOfEquipmentChange(merc, static_cast<UINT32>(slot), before[slot].usItem, merc->inventory()[slot].usItem);
			if (merc->status().flags() & SOLDIER_VEHICLE) continue;
			TacticalActorEquipment::refreshFlashlights(*merc);
			RefreshSoldierMorale(merc);
		}
		if (!mercs_.empty()) ReEvaluateEveryonesNothingToDo();
	}

private:
	std::list<LBENODE> packs_;
	std::vector<std::pair<TacticalActor*, SoldierInventory>> mercs_;
	bool kept_ = false;
};

CoopBookAnswer Say(CoopBookOutcome outcome, const wchar_t* words = nullptr) { return MakeCoopBookAnswer(outcome, words); }
CoopBookAnswer No(const wchar_t* words = nullptr) { return Say(CoopBookOutcome::Refused, words); }
CoopBookAnswer Done(std::uint32_t held = 0) { return MakeCoopBookAnswer(CoopBookOutcome::Applied, nullptr, held); }
template <class... Names>
CoopBookAnswer Said(CoopBookOutcome outcome, const wchar_t* words, const Names*... names)
{
	wchar_t text[256] = {};
	(void)sgp_swprintf(text, std::size(text), words, names...);
	return Say(outcome, text);
}
CoopBookAnswer NoRoom(UINT16 item, TacticalActor& merc)
{
	return Said(CoopBookOutcome::Refused, pMessageStrings[Words::MessageNoRoom],
		static_cast<const wchar_t*>(ShortItemNames[item]), static_cast<const wchar_t*>(merc.identity().name()));
}
// What stock put into a box while it carried out the order, else `otherwise`.
CoopBookAnswer Told(const DedicatedCoopBoxCapture& box, CoopBookAnswer otherwise)
{
	return box.asked() && !box.text().empty() ? No(box.text().c_str()) : otherwise;
}

// The map, or a won sector with nothing going on; else other orders move the items.
bool MayWork(const CoopBookView& view) noexcept
{
	if (view.strategic) return !IsJa2TacticalWorldLoaded();
	return view.tactical && view.securedSector && IsJa2TacticalWorldLoaded() && !IsJa2TacticalCombatActive();
}
bool Obeys(const CoopBookView& view, const TacticalEntityId& merc) noexcept
{
	if (view.strategic) return !view.ownedByOther(merc);
	if (view.controls(merc)) return true;
	// The map over a loaded sector: somebody elsewhere, at work, or a car. Those nobody leads there.
	TacticalActor* const person = ResolveJa2TacticalEntity(merc);
	return person && !view.ownedByOther(merc) && (!person->roster().inSector() ||
		(person->status().flags() & SOLDIER_VEHICLE) != 0 || !OK_CONTROLLABLE_MERC(person));
}
bool Away(TacticalActor& merc) noexcept
{
	const int work = merc.assignment().current();
	return work == IN_TRANSIT || work == ASSIGNMENT_POW || work == ASSIGNMENT_MINIEVENT || work == ASSIGNMENT_REBELCOMMAND;
}
// MapCharacterHasAccessibleInventory.
bool Accessible(TacticalActor& merc)
{
	const bool vehicle = (merc.status().flags() & SOLDIER_VEHICLE) != 0, robot = AM_A_ROBOT((&merc));
	return !Away(merc) && (!vehicle || gGameExternalOptions.fVehicleInventory) && (!robot || gGameExternalOptions.fRobotUpgradeable) &&
		(merc.employment().mercenaryType() != MERC_TYPE__EPC || robot) && merc.vitals().health() >= OKLIFE;
}
TacticalActor* Merc(const TacticalEntityId& id)
{
	TacticalActor* const merc = ResolveJa2TacticalEntity(id);
	return merc && merc->roster().active() && merc->roster().team() == gbPlayerNum ? merc : nullptr;
}
CoopPoolSector SectorOf(TacticalActor& merc) noexcept
{
	CoopPoolSector sector;
	if (merc.deployment().isBetweenSectors()) return sector;
	const int x = merc.deployment().sectorX(), y = merc.deployment().sectorY(), z = merc.deployment().sectorZ();
	if (x < 1 || x > 16 || y < 1 || y > 16 || z < 0 || z > 3) return sector;
	sector.x = static_cast<std::uint8_t>(x);
	sector.y = static_cast<std::uint8_t>(y);
	sector.z = static_cast<std::uint8_t>(z);
	return sector;
}
bool IsPackSlot(TacticalActor& merc, std::size_t slot) noexcept
{
	return UsingNewInventorySystem() && !(merc.status().flags() & SOLDIER_VEHICLE) && !AM_A_ROBOT((&merc)) &&
		(slot == VESTPOCKPOS || slot == LTHIGHPOCKPOS || slot == RTHIGHPOCKPOS || slot == CPACKPOCKPOS || slot == BPACKPOCKPOS);
}

// MapscreenCanPassItemToCharNum, for one merc's item going to another.
bool MayPass(TacticalActor& from, TacticalActor& to) noexcept
{
	if (&from == &to) return true;
	const auto& left = from.deployment();
	const auto& right = to.deployment();
	if (left.sectorX() != right.sectorX() || left.sectorY() != right.sectorY() || left.sectorZ() != right.sectorZ() ||
		left.isBetweenSectors() != right.isBetweenSectors()) return false;
	if (!left.isBetweenSectors()) return true;
	return from.assignment().current() == to.assignment().current() &&
		(from.assignment().current() != VEHICLE || left.vehicleId() == right.vehicleId());
}

// Too late: in stock's words when it was a merc who took it.
CoopBookAnswer Gone(std::uint32_t handle, std::uint16_t item)
{
	const auto found = std::find_if(takenLately.rbegin(), takenLately.rend(), [&](const Taken& one) { return one.handle == handle; });
	if (found == takenLately.rend() || item >= MAXITEMS) return Say(CoopBookOutcome::Stale);
	return Said(CoopBookOutcome::Stale, TacticalStr[Words::TacticalPickedUp], found->merc.c_str(),
		static_cast<const wchar_t*>(ShortItemNames[item]));
}
void RememberTaker(std::uint32_t handle, TacticalActor& merc)
{
	if (takenLately.size() >= RememberedTakings) takenLately.pop_front();
	takenLately.push_back({handle, merc.identity().name()});
}

bool LooksInto(const CoopBookView& view, const CoopPoolSector& sector)
{
	const auto found = openFor.find(view.player);
	return sector.any() && found != openFor.end() && found->second == sector;
}

// Stock's checks before it lets the selected merc touch what lies in the sector.
bool MayReach(const CoopBookView& view, const TacticalEntityId& id, const CoopPoolSector& sector, bool dropping, TacticalActor*& merc,
	CoopBookAnswer& answer)
{
	merc = Merc(id);
	if (!merc || !Obeys(view, id)) { answer = No(pMapInventoryErrorString[Words::PoolNotThatMerc]); return false; }
	if (SectorOf(*merc) != sector || Away(*merc))
	{
		answer = Said(CoopBookOutcome::Refused,
			pMapInventoryErrorString[dropping ? Words::PoolNotThereToDrop : Words::PoolNotThereToTake],
			static_cast<const wchar_t*>(merc->identity().name()));
		return false;
	}
	if (!CanPlayerUseSectorInventory(merc))
	{
		answer = No(pMapInventoryErrorString[dropping ? Words::PoolBattleDrop : Words::PoolBattleTake]);
		return false;
	}
	return true;
}

// The pile a player means; else what they hear.
std::size_t PileOf(Bench& bench, std::uint32_t handle, std::uint16_t item, bool reach, CoopBookAnswer& answer)
{
	const std::size_t at = bench.find(handle);
	if (at == Bench::Nowhere || bench.list()[at].object.usItem != item)
	{
		answer = Gone(handle, item);
		return Bench::Nowhere;
	}
	if (reach && !(bench.list()[at].usFlags & WORLD_ITEM_REACHABLE))
	{
		answer = No(gzLateLocalizedString[Words::LateNotReachable]);
		return Bench::Nowhere;
	}
	return at;
}
// The one of a stack the player pointed at comes first, and stock takes it from there.
bool Foremost(OBJECTTYPE& stack, std::uint8_t which)
{
	if (!which) return true;
	if (which >= stack.objectStack.size()) return false;
	stack.objectStack.splice(stack.objectStack.begin(), stack.objectStack, std::next(stack.objectStack.begin(), which));
	return true;
}
// How many of an item stock's menu over an empty pocket puts into it
// (popupCallbackPlaceLeastDamagedFromStack). It knows nothing of pockets that are sewn onto
// a vest; one goes in there if any.
unsigned MenuPutsIn(TacticalActor& merc, std::size_t slot, UINT16 item)
{
	const INT16 pocket = pocketTypeInSlot(&merc, static_cast<INT16>(slot));
	if (pocket < 0 || static_cast<std::size_t>(pocket) >= LBEPocketType.size()) return 1;
	const std::vector<UINT8>& sizes = LBEPocketType[static_cast<std::size_t>(pocket)].ItemCapacityPerSize;
	const auto size = static_cast<std::size_t>(Item[item].ItemSize);
	return size < sizes.size() ? (std::max)(1u, static_cast<unsigned>(sizes[size])) : 1;
}
// The least worn come first, so many of them.
void BestFirst(OBJECTTYPE& stack, unsigned count)
{
	auto place = stack.objectStack.begin();
	for (; count && place != stack.objectStack.end(); --count)
	{
		const auto best = std::max_element(place, stack.objectStack.end(),
			[](const StackedObjectData& a, const StackedObjectData& b) { return a.data.objectStatus < b.data.objectStatus; });
		if (best == place) ++place;
		else stack.objectStack.splice(place, stack.objectStack, best);
	}
}
void TakeFromPile(Bench& bench, std::size_t at, std::uint8_t which, unsigned count, OBJECTTYPE& held)
{
	OBJECTTYPE& pile = bench.list()[at].object;
	if (!Foremost(pile, which)) return;
	const bool all = !count || count >= pile.ubNumberOfObjects;
	(void)pile.MoveThisObjectTo(held, all ? ALL_OBJECTS : static_cast<int>(count), nullptr, NUM_INV_SLOTS, MAX_OBJECTS_PER_SLOT);
	if (!pile.exists()) pile.initialize();
}

// Off the merc, as MAPInvClickCallback picks it up.
bool TakeFromSlot(TacticalActor& merc, const CoopItemPlace& from, unsigned count, OBJECTTYPE& held, CoopBookAnswer& answer)
{
	const std::size_t slot = from.slot;
	OBJECTTYPE& object = merc.inventory()[slot];
	if (!Foremost(object, from.object)) { answer = Say(CoopBookOutcome::Stale); return false; }
	if (HandleNailsVestFetish(&merc, static_cast<UINT32>(slot), NOTHING)) { answer = No(); return false; }
	if (AM_A_ROBOT((&merc)) && slot == HANDPOS) { answer = No(szRobotText[Words::RobotWeaponStays]); return false; }
	if (IsPackSlot(merc, slot) && slot == BPACKPOCKPOS)
	{
		if (merc.inventory().zipperFlag() && !ChangeZipperStatus(&merc, FALSE)) { answer = No(); return false; }
		for (UINT32 i = 0; i < guiNumWorldItems && i < gWorldItems.size(); ++i)
			if (gWorldItems[i].soldierID == merc.identity().id() && gWorldItems[i].object.exists()) merc.inventory().dropPackFlag() = TRUE;
	}
	const int some = !count || count >= object.ubNumberOfObjects ? ALL_OBJECTS : static_cast<int>(count);
	(void)object.MoveThisObjectTo(held, some, &merc, static_cast<int>(slot));
	// Put there by force, where stock's own limit is nothing (InternalMAPBeginItemPointer).
	if (!held.exists()) (void)object.MoveThisObjectTo(held, some);
	if (!held.exists()) { answer = No(); return false; }
	return true;
}

// Stock's PlaceObject, with what its map screen does around it.
bool PutInSlot(TacticalActor& merc, std::size_t slot, OBJECTTYPE& held)
{
	if (IsPackSlot(merc, slot) && slot == BPACKPOCKPOS && CanItemFitInPosition(&merc, &held, static_cast<INT8>(slot), FALSE))
	{
		if (merc.inventory().zipperFlag() && !ChangeZipperStatus(&merc, FALSE)) return false;
		merc.inventory().dropPackFlag() = FALSE;
	}
	return PlaceObject(&merc, static_cast<INT8>(slot), &held) != FALSE;
}

// Wherever stock finds room on the merc (a click with Ctrl in its sector inventory). True
// when at least one of them went there.
bool PutOnMerc(TacticalActor& merc, OBJECTTYPE& held)
{
	const UINT8 before = held.ubNumberOfObjects;
	if (merc.status().flags() & SOLDIER_VEHICLE)
	{
		// The old inventory shows fewer places.
		const auto shown = [](std::size_t slot) { return vehicleInv[slot] && (UsingNewInventorySystem() || oldInv[slot]); };
		for (std::size_t slot = 0; slot < merc.inventory().size() && held.exists(); ++slot)
			if (shown(slot) && merc.inventory()[slot].usItem == held.usItem) (void)TryToStackInSlot(&merc, &held, static_cast<int>(slot));
		for (std::size_t slot = 0; slot < merc.inventory().size() && held.exists(); ++slot)
			if (shown(slot) && !merc.inventory()[slot].exists())
				(void)held.MoveThisObjectTo(merc.inventory()[slot], held.ubNumberOfObjects, &merc, static_cast<int>(slot));
	}
	else if (!AM_A_ROBOT((&merc))) (void)AutoPlaceObject(&merc, &held, FALSE, NO_SLOT, TRUE);
	return !held.exists() || held.ubNumberOfObjects < before;
}

// A pocket for something stock would leave on the cursor; no pack goes on, no helmet.
int PocketFor(TacticalActor& merc, OBJECTTYPE& held)
{
	const auto fits = [&](int slot) {
		return static_cast<std::size_t>(slot) < merc.inventory().size() && !merc.inventory()[slot].exists() &&
			CanItemFitInPosition(&merc, &held, static_cast<INT8>(slot), FALSE);
	};
	for (int slot = BODYPOSFINAL; slot < NUM_INV_SLOTS; ++slot)
		if (!IsPackSlot(merc, slot) && fits(slot)) return slot;
	for (const int slot : {static_cast<int>(HANDPOS), static_cast<int>(SECONDHANDPOS)}) if (fits(slot)) return slot;
	return -1;
}

// Where the item an order works on came from, and where what is left of it goes.
struct Origin
{
	TacticalActor* merc = nullptr;   // from a slot, else from the sector
	std::size_t slot = 0, pile = Bench::Nowhere;
	std::uint32_t handle = 0;
};

// Stock keeps this one on the cursor. Here it goes where it is in nobody's way, and the
// answer says where. False: there is no room for it anywhere.
bool LayAside(Bench& bench, const Origin& origin, TacticalActor* target, OBJECTTYPE& held, UINT16 item, bool looking,
	std::size_t& pile, std::uint32_t& detail)
{
	pile = Bench::Nowhere;
	detail = 0;
	if (!held.exists()) return true;
	const std::uint8_t count = held.ubNumberOfObjects;
	// What is left of the item itself goes back to it.
	if (held.usItem == item)
	{
		if (origin.pile != Bench::Nowhere)
		{
			OBJECTTYPE& old = bench.list()[origin.pile].object;
			if (old.exists() && old.usItem == held.usItem) (void)old.AddObjectsToStack(held, ALL_OBJECTS, nullptr, NUM_INV_SLOTS, MAX_OBJECTS_PER_SLOT);
			else if (!old.exists()) { old = held; held.initialize(); }
			if (!held.exists())
			{
				bench.refill(origin.pile, origin.handle);
				pile = origin.pile;
				detail = CoopHeldAtHandle(origin.handle, count);
				return true;
			}
		}
		else if (origin.merc && (!origin.merc->inventory()[origin.slot].exists() || origin.merc->inventory()[origin.slot].usItem == held.usItem) &&
			PutInSlot(*origin.merc, origin.slot, held) && !held.exists())
		{
			detail = CoopHeldAtSlot(static_cast<std::uint8_t>(origin.slot), count, target && target != origin.merc);
			return true;
		}
	}
	// Something else, which lay where the item went.
	if (origin.pile != Bench::Nowhere || !target)
	{
		if (!bench.any()) return false;
		pile = bench.putDown(held, origin.pile);
		return true;
	}
	if (origin.merc == target && !target->inventory()[origin.slot].exists() &&
		CanItemFitInPosition(target, &held, static_cast<INT8>(origin.slot), FALSE) && PutInSlot(*target, origin.slot, held) && !held.exists())
	{
		detail = CoopHeldAtSlot(static_cast<std::uint8_t>(origin.slot));
		return true;
	}
	if (held.exists())
	{
		const int slot = PocketFor(*target, held);
		if (slot >= 0 && PutInSlot(*target, static_cast<std::size_t>(slot), held) && !held.exists())
		{
			detail = CoopHeldAtSlot(static_cast<std::uint8_t>(slot));
			return true;
		}
	}
	if (!held.exists()) return true;
	if (!bench.any() || !looking) return false;
	pile = bench.putDown(held);
	return true;
}

template <class Order>
CoopBookAnswer Guarded(const char* what, Order&& order)
{
	try { return order(); }
	catch (...)
	{
		std::fprintf(stderr, "[dedicated] an order about the sector inventory failed (%s); nothing was changed\n", what);
		return No();
	}
}
}

void WriteDedicatedCoopMapInventory(const CoopBookView& view, CoopBookPublisher& book)
{
	// While a sector loads there is nothing to read; the pages stay as they were.
	if (!view.strategic && !view.tactical) return;
	const auto open = openFor.find(view.player);
	if (open == openFor.end())
	{
		book.truncate(Chapter, 0);
		return;
	}
	const CoopPoolSector sector = open->second;
	const Pool& pool = Refresh(sector);
	CoopSectorPool head;
	head.sector = sector;
	head.places = static_cast<std::uint16_t>(pool.places.size());
	head.more = static_cast<std::uint16_t>((std::min)(pool.more, std::size_t{0xFFFF}));
	head.battle = BattleIn(sector);
	head.priceDivisor = PriceDivisor();
	head.itemBox = gGameExternalOptions.fSectorDesc != FALSE;
	head.resources = gGameExternalOptions.fMilitiaResources && !gGameExternalOptions.fMilitiaUseSectorInventory;
	head.militiaTakes = gGameExternalOptions.fMilitiaUseSectorInventory != FALSE;
	head.militiaByClass = gGameExternalOptions.fMilitiaUseSectorClassSpecificTaboos != FALSE;
	head.lookedAfter = Loaded(sector) ? 0 : GetLastTimePlayerWasInSector(sector.x, sector.y, static_cast<INT8>(sector.z));
	(void)book.write(Chapter, CoopPoolHeadPage, WriteCoopSectorPool(head));
	std::vector<CoopPoolItem> places;
	places.reserve(pool.places.size());
	for (const Place& place : pool.places) places.push_back(place.shown);
	unsigned page = FirstCoopPoolItemPage;
	for (std::size_t i = 0; i < places.size(); i += CoopPoolPlacesPerPage, ++page)
		(void)book.write(Chapter, static_cast<std::uint8_t>(page),
			WriteCoopPoolItems(places.data() + i, (std::min)(CoopPoolPlacesPerPage, places.size() - i)));
	if (page <= 0xFF) book.truncate(Chapter, page);
}

CoopBookAnswer OpenDedicatedCoopSectorPool(const CoopBookView& view, const CoopBookOrder& order)
{
	CoopPoolOpenOrder wanted;
	if (!ReadCoopPoolOpenOrder(order.bytes, wanted)) return Say(CoopBookOutcome::Invalid);
	if (!view.strategic && !view.tactical) return Say(CoopBookOutcome::NotNow);
	if (wanted.sector.any())
	{
		openFor[view.player] = wanted.sector;
		FindTheWay(wanted.sector, true);
	}
	else openFor.erase(view.player);
	// The places of a sector nobody looks into any more are not kept.
	for (auto pool = pools.begin(); pool != pools.end();)
	{
		const bool open = std::any_of(openFor.begin(), openFor.end(), [&](const auto& entry) { return KeyOf(entry.second) == pool->first; });
		pool = open ? std::next(pool) : pools.erase(pool);
	}
	return Done();
}

CoopBookAnswer MoveDedicatedCoopMapItem(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded("move", [&]() -> CoopBookAnswer {
		CoopItemMoveOrder wanted;
		if (!ReadCoopItemMoveOrder(order.bytes, wanted) || wanted.item >= MAXITEMS) return Say(CoopBookOutcome::Invalid);
		if (!MayWork(view)) return Say(CoopBookOutcome::NotNow);
		const bool fromSector = wanted.from.kind == CoopItemPlaceKind::Sector, toSector = wanted.to.kind == CoopItemPlaceKind::Sector;
		const bool looking = LooksInto(view, wanted.sector);
		if ((fromSector || toSector) && !looking) return Say(CoopBookOutcome::Stale);

		CoopBookAnswer answer;
		TacticalActor* selected = nullptr;
		// The merc whose item it is, and the one who gets it.
		TacticalActor* const giver = fromSector ? nullptr : Merc(wanted.from.merc);
		TacticalActor* const taker = toSector ? nullptr : Merc(wanted.to.merc);
		if (fromSector || toSector)
		{
			if (!MayReach(view, wanted.merc, wanted.sector, !fromSector, selected, answer)) return answer;
		}
		else selected = giver;
		if (!fromSector)
		{
			if (!giver || !Obeys(view, wanted.from.merc) || !Accessible(*giver)) return No(pMapInventoryErrorString[Words::PoolNotThatMerc]);
			if (wanted.from.slot >= giver->inventory().size() || giver->inventory()[wanted.from.slot].usItem != wanted.item ||
				!giver->inventory()[wanted.from.slot].exists()) return Say(CoopBookOutcome::Stale);
			if (toSector && SectorOf(*giver) != wanted.sector)
				return Said(CoopBookOutcome::Refused, pMapInventoryErrorString[Words::PoolNotThereToDrop],
					static_cast<const wchar_t*>(giver->identity().name()));
		}
		if (!toSector)
		{
			if (!taker || !Accessible(*taker)) return No(pMapInventoryErrorString[Words::PoolNotThatMerc]);
			if (fromSector && SectorOf(*taker) != wanted.sector)
				return Said(CoopBookOutcome::Refused, pMapInventoryErrorString[Words::PoolNotThereToTake],
					static_cast<const wchar_t*>(taker->identity().name()));
			if (giver && !MayPass(*giver, *taker)) return No(pMapInventoryErrorString[Words::PoolNotThatMerc]);
			if (!CanPlayerUseSectorInventory(taker)) return No(pMapInventoryErrorString[Words::PoolBattleTake]);
			if (wanted.to.kind == CoopItemPlaceKind::Slot)
			{
				if (wanted.to.slot >= taker->inventory().size()) return Say(CoopBookOutcome::Invalid);
				const OBJECTTYPE& there = taker->inventory()[wanted.to.slot];
				if ((there.exists() ? there.usItem : 0) != wanted.onto) return Say(CoopBookOutcome::Stale);
				// A team mate's merc may be given something, not made to hand something over.
				if (!Obeys(view, wanted.to.merc) && there.exists() && (wanted.merge || there.usItem != wanted.item))
					return No(pMapInventoryErrorString[Words::PoolNotThatMerc]);
			}
		}

		const DedicatedCoopBoxCapture box;
		TacticalActor* const beside = toSector ? giver ? giver : selected : taker;
		// Whatever falls out of a pocket on the way falls where the merc is.
		const CoopPoolSector place = fromSector || toSector ? wanted.sector : SectorOf(*beside);
		const bool visible = LooksInto(view, place);
		Pockets pockets;
		Bench bench(place, beside);
		if (giver) pockets.remember(*giver);
		if (taker) pockets.remember(*taker);

		Origin origin;
		OBJECTTYPE held;
		SoldierID owner = NOBODY;
		if (fromSector)
		{
			const std::size_t at = PileOf(bench, wanted.from.handle, wanted.item, true, answer);
			if (at == Bench::Nowhere) return answer;
			origin.pile = at;
			origin.handle = wanted.from.handle;
			unsigned count = wanted.count;
			if (wanted.best)
			{
				count = MenuPutsIn(*taker, wanted.to.slot, wanted.item);
				BestFirst(bench.list()[at].object, count);
			}
			TakeFromPile(bench, at, wanted.from.object, count, held);
			if (!held.exists()) return No();
			owner = bench.list()[at].soldierID;
			if (!bench.list()[at].object.exists()) bench.empty(at);
		}
		else
		{
			origin.merc = giver;
			origin.slot = wanted.from.slot;
			if (!TakeFromSlot(*giver, wanted.from, wanted.count, held, answer)) return answer;
		}
		const std::uint16_t item = held.usItem;
		std::size_t pile = Bench::Nowhere;
		std::uint32_t detail = 0;

		if (toSector)
		{
			std::size_t at = Bench::Nowhere;
			if (wanted.to.handle)
			{
				at = PileOf(bench, wanted.to.handle, wanted.onto, true, answer);
				if (at == Bench::Nowhere) return answer;
			}
			if (at == Bench::Nowhere)
			{
				if (wanted.merge) bench.putAway(held);
				else (void)bench.putDown(held, origin.pile, owner);
			}
			else
			{
				WORLDITEM& there = bench.list()[at];
				if (wanted.merge)
				{
					CleanUpStack(&there.object, &held);
					if (!LayAside(bench, origin, nullptr, held, item, looking, pile, detail)) return NoRoom(item, *beside);
				}
				else if (there.object.usItem == held.usItem && ItemSlotLimit(&held, STACK_SIZE_LIMIT) >= 2)
				{
					// Stacked packs would share their owner.
					there.soldierID = NOBODY;
					(void)there.object.AddObjectsToStack(held);
					if (!LayAside(bench, origin, nullptr, held, item, looking, pile, detail)) return NoRoom(item, *beside);
				}
				else
				{
					// Stock's swap: this one lies there now, and that one is on the cursor.
					(void)bench.putDown(held, origin.pile, owner);
					detail = CoopHeldAtHandle(wanted.to.handle);
				}
			}
		}
		else if (wanted.to.kind == CoopItemPlaceKind::Merc)
		{
			if (!PutOnMerc(*taker, held)) return Told(box, NoRoom(item, *taker));
			// Stock puts what is left back where it was, not on the cursor.
			if (!LayAside(bench, origin, taker, held, item, visible, pile, detail)) return NoRoom(item, *taker);
			pile = Bench::Nowhere;
			detail = 0;
		}
		else
		{
			const std::size_t slot = wanted.to.slot;
			// A trap stock would ask about, or set off: neither is an order's to decide.
			if (held[0]->data.bTrap > 0 && !ContinuePastBoobyTrapInMapScreen(&held, taker)) return Told(box, No());
			if (HandleNailsVestFetish(taker, static_cast<UINT32>(slot), item)) return No();
			OBJECTTYPE& there = taker->inventory()[slot];
			if (wanted.merge)
			{
				if (there.usItem == item) CleanUpStack(&there, &held);
				else
				{
					if (AM_A_ROBOT(taker) && slot == HANDPOS) return No(szRobotText[Words::RobotWeaponStays + 1]);
					bool fixed = false;
					const UINT8 count = (std::min)(there.ubNumberOfObjects, held.ubNumberOfObjects);
					for (UINT8 i = 0; i < count; ++i) fixed = there.AttachObject(taker, &held, TRUE, i) != FALSE || fixed;
					if (!fixed) return Told(box, No());
				}
			}
			else if (!PutInSlot(*taker, slot, held)) return Told(box, NoRoom(item, *taker));
			if (!LayAside(bench, origin, taker, held, item, visible, pile, detail)) return NoRoom(held.exists() ? held.usItem : item, *taker);
		}
		if (bench.overflowed()) return NoRoom(item, *beside);

		const bool emptied = fromSector && bench.handles[origin.pile] != wanted.from.handle;
		bench.keep();
		if (pile != Bench::Nowhere && !detail && bench.handles[pile]) detail = CoopHeldAtHandle(bench.handles[pile]);
		pockets.keep();
		if (taker)
		{
			if (emptied) RememberTaker(wanted.from.handle, *taker);
			if (taker != giver) ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, pMessageStrings[Words::MessagePassed],
				ShortItemNames[item], taker->identity().name());
		}
		return Done(detail);
	});
}

namespace
{
enum class Fate { Trash, Money, Resources };

struct Proceeds
{
	INT32 price = 0;
	FLOAT guns = 0, armour = 0, misc = 0;
};
// False: stock keeps it.
bool Spend(Fate fate, OBJECTTYPE& object, Proceeds& gain)
{
	if (fate == Fate::Money) gain.price += SellItem(object, TRUE);
	else if (fate == Fate::Resources && !ConvertItemToResources(object, TRUE, gain.guns, gain.armour, gain.misc)) return false;
	// The pockets of a pack go with it.
	ReleaseCoopItem(object);
	return true;
}

CoopBookAnswer DoAway(Fate fate, const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded("trash, sell or convert", [&]() -> CoopBookAnswer {
		CoopItemScopeOrder wanted;
		if (!ReadCoopItemScopeOrder(order.bytes, wanted) || wanted.item >= MAXITEMS) return Say(CoopBookOutcome::Invalid);
		if (!MayWork(view)) return Say(CoopBookOutcome::NotNow);
		const bool fromSector = wanted.from.kind == CoopItemPlaceKind::Sector;
		const bool money = fate == Fate::Money, resources = fate == Fate::Resources;
		if ((money && !gGameExternalOptions.fSellAll) ||
			(resources && (!gGameExternalOptions.fMilitiaResources || gGameExternalOptions.fMilitiaUseSectorInventory))) return No();
		CoopBookAnswer answer;
		OBJECTTYPE held;
		Proceeds gain;
		if (!fromSector)
		{
			// Stock's trash can takes what the cursor holds, and that may be a merc's.
			TacticalActor* const merc = Merc(wanted.from.merc);
			if (fate != Fate::Trash || wanted.scope > CoopItemScope::Stack) return Say(CoopBookOutcome::Invalid);
			if (!merc || !Obeys(view, wanted.from.merc) || !Accessible(*merc)) return No(pMapInventoryErrorString[Words::PoolNotThatMerc]);
			if (wanted.from.slot >= merc->inventory().size() || !merc->inventory()[wanted.from.slot].exists() ||
				merc->inventory()[wanted.from.slot].usItem != wanted.item) return Say(CoopBookOutcome::Stale);
			const DedicatedCoopBoxCapture box;
			Pockets pockets;
			Bench bench(SectorOf(*merc), merc);
			pockets.remember(*merc);
			if (!TakeFromSlot(*merc, wanted.from, wanted.scope == CoopItemScope::Stack ? 0 : wanted.count, held, answer)) return answer;
			if (bench.overflowed()) return NoRoom(wanted.item, *merc);
			(void)Spend(fate, held, gain);
			bench.keep();
			pockets.keep();
			return Done();
		}

		if (!LooksInto(view, wanted.sector)) return Say(CoopBookOutcome::Stale);
		TacticalActor* merc = nullptr;
		// Trashing asks for nobody in the sector, and for no way to the item.
		if (fate != Fate::Trash && !MayReach(view, wanted.merc, wanted.sector, false, merc, answer)) return answer;
		const DedicatedCoopBoxCapture box;
		Pockets pockets;
		Bench bench(wanted.sector, merc, wanted.filter);
		std::vector<WORLDITEM>& items = bench.list();
		unsigned gone = 0;
		if (wanted.scope != CoopItemScope::Everything)
		{
			const std::size_t at = PileOf(bench, wanted.from.handle, wanted.item, fate != Fate::Trash, answer);
			if (at == Bench::Nowhere) return answer;
			TakeFromPile(bench, at, wanted.from.object, wanted.scope == CoopItemScope::Some ? wanted.count : 0, held);
			if (!held.exists() || !Spend(fate, held, gain)) return No();
			++gone;
		}
		if (wanted.scope >= CoopItemScope::Kind)
			for (WORLDITEM& item : items)
			{
				if (!item.object.exists() || (wanted.scope == CoopItemScope::Kind && item.object.usItem != wanted.item)) continue;
				// Stock trashes all of a kind wherever they lie.
				if (!(item.usFlags & WORLD_ITEM_REACHABLE) && (fate != Fate::Trash || wanted.scope == CoopItemScope::Everything)) continue;
				if (Spend(fate, item.object, gain)) ++gone;
			}
		if (!gone) return Done();
		bench.keep();
		pockets.keep();
		const bool all = wanted.scope >= CoopItemScope::Kind;
		if (money)
		{
			if (gain.price > 0) AddTransactionToPlayersBook(SOLD_ITEMS, 0, GetWorldTotalMin(), gain.price);
			if (wanted.scope != CoopItemScope::Everything)
				ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, New113Message[all ? Words::MessageSoldAll : Words::MessageSold]);
		}
		else if (resources)
		{
			AddResources(gain.guns, gain.armour, gain.misc);
			ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, szSMilitiaResourceText[Words::ResourcesGained], Item[wanted.item].szItemName);
		}
		else if (wanted.scope != CoopItemScope::Everything)
			ScreenMsg(FONT_MCOLOR_LTRED, MSG_INTERFACE, New113Message[all ? Words::MessageDeletedAll : Words::MessageDeleted]);
		return Done();
	});
}
}

CoopBookAnswer DiscardDedicatedCoopMapItem(const CoopBookView& view, const CoopBookOrder& order) { return DoAway(Fate::Trash, view, order); }
CoopBookAnswer SellDedicatedCoopMapItem(const CoopBookView& view, const CoopBookOrder& order) { return DoAway(Fate::Money, view, order); }
CoopBookAnswer ConvertDedicatedCoopMapItem(const CoopBookView& view, const CoopBookOrder& order) { return DoAway(Fate::Resources, view, order); }

CoopBookAnswer TidyDedicatedCoopSectorPool(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded("sort", [&]() -> CoopBookAnswer {
		CoopPoolToolOrder wanted;
		if (!ReadCoopPoolToolOrder(order.bytes, wanted)) return Say(CoopBookOutcome::Invalid);
		if (!MayWork(view)) return Say(CoopBookOutcome::NotNow);
		if (!LooksInto(view, wanted.sector)) return Say(CoopBookOutcome::Stale);
		CoopBookAnswer answer;
		TacticalActor* merc = nullptr;
		if (!MayReach(view, wanted.merc, wanted.sector, false, merc, answer)) return answer;
		const DedicatedCoopBoxCapture box;
		Pockets pockets;
		Bench bench(wanted.sector, merc, wanted.filter);
		switch (wanted.tool)
		{
		case CoopPoolTool::AmmoToCrates: SortSectorInventoryAmmo(false); break;
		case CoopPoolTool::AmmoToBoxes: SortSectorInventoryAmmo(true); break;
		case CoopPoolTool::StackAndMerge: SortSectorInventoryStackAndMerge(false); break;
		case CoopPoolTool::SeparateAttachments: SortSectorInventorySeparateAttachments(); break;
		case CoopPoolTool::EmptyPacks: SortSectorInventoryEmptyLBE(); break;
		case CoopPoolTool::EjectAmmo: SortSectorInventoryEjectAmmo(); break;
		}
		// Stock's tools carry the items to other places: only what they are tells them apart.
		bench.keep(false);
		pockets.keep();
		return Done();
	});
}

CoopBookAnswer MarkDedicatedCoopPoolItem(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded("mark", [&]() -> CoopBookAnswer {
		CoopPoolMarkOrder wanted;
		if (!ReadCoopPoolMarkOrder(order.bytes, wanted)) return Say(CoopBookOutcome::Invalid);
		if (!MayWork(view)) return Say(CoopBookOutcome::NotNow);
		if (!LooksInto(view, wanted.sector)) return Say(CoopBookOutcome::Stale);
		if (!wanted.movers && !gGameExternalOptions.fMilitiaUseSectorInventory) return No();
		if (BattleIn(wanted.sector)) return No(pMapInventoryErrorString[Words::PoolBattleTake]);
		Pockets pockets;
		Bench bench(wanted.sector, nullptr);
		CoopBookAnswer answer;
		const std::size_t at = PileOf(bench, wanted.handle, wanted.item, true, answer);
		if (at == Bench::Nowhere) return answer;
		WORLDITEM& item = bench.list()[at];
		if (wanted.movers) item.usFlags ^= WORLD_ITEM_MOVE_ASSIGNMENT_IGNORE;
		else
		{
			// Stock's Tab: green, blue, elite, nobody.
			item.object[0]->data.sObjectFlag &= ~(TAKEN_BY_MILITIA_TABOO_GREEN | TAKEN_BY_MILITIA_TABOO_BLUE);
			if (item.usFlags & WORLD_ITEM_TABOO_FOR_MILITIA_EQ_ELITE) item.usFlags &= ~WORLD_ITEM_TABOO_FOR_MILITIA_EQ_ALL;
			else if (item.usFlags & WORLD_ITEM_TABOO_FOR_MILITIA_EQ_BLUE) item.usFlags |= WORLD_ITEM_TABOO_FOR_MILITIA_EQ_ELITE;
			else if (item.usFlags & WORLD_ITEM_TABOO_FOR_MILITIA_EQ_GREEN) item.usFlags |= WORLD_ITEM_TABOO_FOR_MILITIA_EQ_BLUE;
			else item.usFlags |= gGameExternalOptions.fMilitiaUseSectorClassSpecificTaboos ?
				WORLD_ITEM_TABOO_FOR_MILITIA_EQ_GREEN : WORLD_ITEM_TABOO_FOR_MILITIA_EQ_ALL;
		}
		bench.keep();
		pockets.keep();
		return Done();
	});
}

CoopBookAnswer UseDedicatedCoopHandsKey(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded("hands", [&]() -> CoopBookAnswer {
		CoopHandsOrder wanted;
		if (!ReadCoopHandsOrder(order.bytes, wanted)) return Say(CoopBookOutcome::Invalid);
		if (!MayWork(view)) return Say(CoopBookOutcome::NotNow);
		TacticalActor* const merc = Merc(wanted.merc);
		if (!merc || !Obeys(view, wanted.merc) || !Accessible(*merc)) return No(pMapInventoryErrorString[Words::PoolNotThatMerc]);
		const bool body = !(merc->status().flags() & SOLDIER_VEHICLE) && !AM_A_ROBOT(merc);
		if (!body || (wanted.key != CoopHandsKey::SwapHands && wanted.key != CoopHandsKey::Goggles && !UsingNewInventorySystem())) return No();
		const DedicatedCoopBoxCapture box;
		Pockets pockets;
		Bench bench(SectorOf(*merc), merc);
		pockets.remember(*merc);
		switch (wanted.key)
		{
		case CoopHandsKey::SwapHands: SwapHandItems(merc); break;
		case CoopHandsKey::Sling: (void)TacticalActorEquipment::switchWeapon(*merc); break;
		case CoopHandsKey::Knife: (void)TacticalActorEquipment::switchWeapon(*merc, true); break;
		case CoopHandsKey::Sidearm: (void)TacticalActorEquipment::switchWeapon(*merc, false, true); break;
		case CoopHandsKey::Goggles: SwapGoggles(merc); break;
		}
		if (bench.overflowed()) return No();
		bench.keep();
		pockets.keep();
		return Done();
	});
}

CoopBookAnswer UnloadDedicatedCoopMapItem(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded("unload", [&]() -> CoopBookAnswer {
		CoopItemUseOrder wanted;
		if (!ReadCoopItemUseOrder(order.bytes, wanted) || wanted.item >= MAXITEMS) return Say(CoopBookOutcome::Invalid);
		if (!MayWork(view)) return Say(CoopBookOutcome::NotNow);
		const bool fromSector = wanted.from.kind == CoopItemPlaceKind::Sector;
		if (!fromSector && wanted.from.merc != wanted.merc) return Say(CoopBookOutcome::Invalid);
		CoopBookAnswer answer;
		TacticalActor* merc = nullptr;
		if (fromSector)
		{
			if (!LooksInto(view, wanted.sector)) return Say(CoopBookOutcome::Stale);
			if (!MayReach(view, wanted.merc, wanted.sector, false, merc, answer)) return answer;
		}
		else
		{
			merc = Merc(wanted.merc);
			if (!merc || !Obeys(view, wanted.merc) || !Accessible(*merc)) return No(pMapInventoryErrorString[Words::PoolNotThatMerc]);
			if (wanted.from.slot >= merc->inventory().size() || merc->inventory()[wanted.from.slot].usItem != wanted.item) return Say(CoopBookOutcome::Stale);
		}
		const DedicatedCoopBoxCapture box;
		const CoopPoolSector place = SectorOf(*merc);
		Pockets pockets;
		Bench bench(place, merc);
		pockets.remember(*merc);
		OBJECTTYPE* gun = nullptr;
		if (fromSector)
		{
			const std::size_t at = PileOf(bench, wanted.from.handle, wanted.item, true, answer);
			if (at == Bench::Nowhere) return answer;
			gun = &bench.list()[at].object;
		}
		else gun = &merc->inventory()[wanted.from.slot];
		if (!gun->exists() || Item[gun->usItem].usItemClass != IC_GUN || !(*gun)[0]->data.gun.ubGunShotsLeft ||
			ItemIsSingleShotRocketLauncher(gun->usItem)) return No();
		OBJECTTYPE magazine;
		if (!EmptyWeaponMagazine(gun, &magazine) || !magazine.exists()) return No();
		const std::uint16_t rounds = magazine.usItem;
		std::size_t pile = Bench::Nowhere;
		std::uint32_t detail = 0;
		if (fromSector) pile = bench.putDown(magazine);
		else
		{
			Origin nowhere;
			nowhere.merc = merc;
			nowhere.slot = wanted.from.slot;
			if (!LayAside(bench, nowhere, merc, magazine, 0, LooksInto(view, place), pile, detail)) return NoRoom(rounds, *merc);
		}
		if (bench.overflowed()) return NoRoom(rounds, *merc);
		bench.keep();
		if (pile != Bench::Nowhere && bench.handles[pile]) detail = CoopHeldAtHandle(bench.handles[pile]);
		pockets.keep();
		return Done(detail);
	});
}

CoopBookAnswer MoveAllDedicatedCoopMapItems(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded("all items", [&]() -> CoopBookAnswer {
		CoopAllItemsOrder wanted;
		if (!ReadCoopAllItemsOrder(order.bytes, wanted)) return Say(CoopBookOutcome::Invalid);
		if (!MayWork(view)) return Say(CoopBookOutcome::NotNow);
		if (!LooksInto(view, wanted.sector)) return Say(CoopBookOutcome::Stale);
		CoopBookAnswer answer;
		TacticalActor* merc = nullptr;
		if (!MayReach(view, wanted.merc, wanted.sector, wanted.what != CoopAllItems::TakeAll, merc, answer)) return answer;
		const DedicatedCoopBoxCapture box;
		Pockets pockets;
		Bench bench(wanted.sector, merc);
		pockets.remember(*merc);
		SoldierInventory& slots = merc->inventory();
		const auto drop = [&](int first, int last) {
			for (int slot = first; slot <= last && static_cast<std::size_t>(slot) < slots.size(); ++slot)
			{
				if (!slots[slot].exists() || HandleNailsVestFetish(merc, static_cast<UINT32>(slot), NOTHING)) continue;
				if (AM_A_ROBOT(merc) && slot == HANDPOS) continue;
				bench.putAway(slots[slot]);
				slots[slot].initialize();
			}
		};
		switch (wanted.what)
		{
		case CoopAllItems::DropPockets: drop(BODYPOSFINAL, NUM_INV_SLOTS - 1); break;
		case CoopAllItems::DropPack:
			drop(BIGPOCK4POS, BIGPOCK7POS);
			drop(SMALLPOCK23POS, NUM_INV_SLOTS - 1);
			break;
		case CoopAllItems::DropAll: drop(HELMETPOS, NUM_INV_SLOTS - 1); break;
		case CoopAllItems::TakeAll:
			if (!UsingNewInventorySystem() || AM_AN_EPC(merc)) return No();
			if (merc->status().flags() & SOLDIER_VEHICLE)
			{
				if (!gGameExternalOptions.fVehicleInventory) return No();
				moveSectorInventoryToVehicle(merc);
				break;
			}
			for (WORLDITEM& pile : bench.list())
			{
				if (!pile.fExists || !(pile.usFlags & WORLD_ITEM_REACHABLE)) continue;
				for (std::size_t slot = 0; slot < slots.size() && pile.object.exists(); ++slot)
				{
					if (!CanItemFitInPosition(merc, &pile.object, static_cast<INT8>(slot), FALSE)) continue;
					if (!slots[slot].exists()) (void)pile.object.MoveThisObjectTo(slots[slot], ALL_OBJECTS, merc, static_cast<int>(slot));
					else if (slots[slot].usItem == pile.object.usItem)
						(void)slots[slot].AddObjectsToStack(pile.object, ALL_OBJECTS, merc, static_cast<int>(slot), 0, false);
				}
			}
			break;
		}
		if (bench.overflowed()) return No();
		bench.keep(wanted.what != CoopAllItems::TakeAll);
		pockets.keep();
		return Done();
	});
}

CoopBookAnswer ApplyDedicatedCoopMapItem(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded("apply", [&]() -> CoopBookAnswer {
		CoopItemUseOrder wanted;
		if (!ReadCoopItemUseOrder(order.bytes, wanted) || wanted.item >= MAXITEMS) return Say(CoopBookOutcome::Invalid);
		if (!MayWork(view)) return Say(CoopBookOutcome::NotNow);
		const bool fromSector = wanted.from.kind == CoopItemPlaceKind::Sector;
		CoopBookAnswer answer;
		TacticalActor* merc = Merc(wanted.merc);
		TacticalActor* const giver = fromSector ? nullptr : Merc(wanted.from.merc);
		if (fromSector)
		{
			if (!LooksInto(view, wanted.sector)) return Say(CoopBookOutcome::Stale);
			if (!MayReach(view, wanted.merc, wanted.sector, false, merc, answer)) return answer;
		}
		else
		{
			if (!merc || !giver || !Obeys(view, wanted.merc) || !Obeys(view, wanted.from.merc) || !Accessible(*merc) || !Accessible(*giver) ||
				!MayPass(*giver, *merc)) return No(pMapInventoryErrorString[Words::PoolNotThatMerc]);
			if (wanted.from.slot >= giver->inventory().size() || giver->inventory()[wanted.from.slot].usItem != wanted.item) return Say(CoopBookOutcome::Stale);
		}
		const DedicatedCoopBoxCapture box;
		const CoopPoolSector place = SectorOf(*merc);
		Pockets pockets;
		Bench bench(place, merc);
		pockets.remember(*merc);
		if (giver) pockets.remember(*giver);
		Origin origin;
		OBJECTTYPE held;
		if (fromSector)
		{
			const std::size_t at = PileOf(bench, wanted.from.handle, wanted.item, true, answer);
			if (at == Bench::Nowhere) return answer;
			origin.pile = at;
			origin.handle = wanted.from.handle;
			TakeFromPile(bench, at, wanted.from.object, wanted.count, held);
			if (!bench.list()[at].object.exists()) bench.empty(at);
		}
		else
		{
			origin.merc = giver;
			origin.slot = wanted.from.slot;
			if (!TakeFromSlot(*giver, wanted.from, wanted.count, held, answer)) return answer;
		}
		if (!held.exists() || merc->vitals().health() < CONSCIOUSNESS || !ApplyConsumable(merc, &held, FALSE, TRUE))
			return No(TacticalStr[Words::TacticalNotPossible]);
		// The merc has had the good of it: from here on nothing may refuse the order. What is
		// left is the same item still, and goes back to where it was, whatever stock would say
		// to it there now.
		std::size_t pile = Bench::Nowhere;
		std::uint32_t detail = 0;
		const std::uint8_t left = held.exists() ? held.ubNumberOfObjects : 0;
		if (!LayAside(bench, origin, merc, held, wanted.item, LooksInto(view, place), pile, detail) && origin.merc)
		{
			OBJECTTYPE& there = origin.merc->inventory()[origin.slot];
			if (there.exists()) (void)there.AddObjectsToStack(held, ALL_OBJECTS, nullptr, NUM_INV_SLOTS, MAX_OBJECTS_PER_SLOT);
			else std::swap(there, held);
			detail = CoopHeldAtSlot(static_cast<std::uint8_t>(origin.slot), left, merc != origin.merc);
		}
		bench.keep();
		if (pile != Bench::Nowhere && !detail && bench.handles[pile]) detail = CoopHeldAtHandle(bench.handles[pile]);
		pockets.keep();
		return Done(detail);
	});
}

CoopBookAnswer ChangeDedicatedCoopMapItem(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded("item box", [&]() -> CoopBookAnswer {
		CoopItemBoxMapOrder wanted;
		if (!ReadCoopItemBoxMapOrder(order.bytes, wanted) || wanted.heldItem >= MAXITEMS || wanted.change.item >= MAXITEMS)
			return Say(CoopBookOutcome::Invalid);
		if (!MayWork(view)) return Say(CoopBookOutcome::NotNow);
		const bool holds = wanted.heldItem != 0;
		const bool boxedThere = wanted.from.kind == CoopItemPlaceKind::Sector, heldThere = holds && wanted.held.kind == CoopItemPlaceKind::Sector;
		CoopBookAnswer answer;
		TacticalActor* merc = Merc(wanted.merc);
		if (boxedThere || heldThere)
		{
			if (!LooksInto(view, wanted.sector)) return Say(CoopBookOutcome::Stale);
			if (!MayReach(view, wanted.merc, wanted.sector, false, merc, answer)) return answer;
		}
		else if (!merc || !Obeys(view, wanted.merc)) return No(pMapInventoryErrorString[Words::PoolNotThatMerc]);
		if (!Accessible(*merc)) return No(pMapInventoryErrorString[Words::PoolNotThatMerc]);
		if (!CanPlayerUseSectorInventory(merc)) return No(pMapInventoryErrorString[Words::PoolBattleTake]);
		SoldierInventory& slots = merc->inventory();
		if (slots.size() != NUM_INV_SLOTS) return Say(CoopBookOutcome::NotNow);
		if (holds && !heldThere && (!slots[wanted.held.slot].exists() || slots[wanted.held.slot].usItem != wanted.heldItem))
			return Say(CoopBookOutcome::Stale);

		const DedicatedCoopBoxCapture box;
		const CoopPoolSector place = boxedThere || heldThere ? wanted.sector : SectorOf(*merc);
		Pockets pockets;
		Bench bench(place, merc);
		pockets.remember(*merc);

		// Stock's functions work on what a merc carries. What lies in the sector is in one of
		// the merc's hands meanwhile, and what they had there lies in its place.
		ItemBoxOrder change = wanted.change;
		std::size_t boxedPile = Bench::Nowhere, heldPile = Bench::Nowhere;
		const auto lend = [&](const CoopItemPlace& there, std::size_t& pile, std::uint8_t& slot) {
			pile = bench.find(there.handle);
			const std::uint16_t item = pile == Bench::Nowhere ? wanted.change.item : bench.list()[pile].object.usItem;
			pile = PileOf(bench, there.handle, item, true, answer);
			if (pile == Bench::Nowhere) return false;
			for (const int hand : {static_cast<int>(HANDPOS), static_cast<int>(SECONDHANDPOS), static_cast<int>(HEAD1POS)})
				if (hand != change.slot && hand != change.heldSlot) { slot = static_cast<std::uint8_t>(hand); break; }
			std::swap(slots[slot], bench.list()[pile].object);
			return true;
		};
		if (boxedThere) change.slot = NoItemBoxSlot;
		if (heldThere) change.heldSlot = NoItemBoxSlot;
		if (boxedThere && !lend(wanted.from, boxedPile, change.slot)) return answer;
		if (heldThere)
		{
			if (!lend(wanted.held, heldPile, change.heldSlot)) return answer;
			if (slots[change.heldSlot].usItem != wanted.heldItem) return Say(CoopBookOutcome::Stale);
		}

		const SoldierInventory before = slots;
		switch (DoItemBoxOrderOnMap(*merc, change))
		{
		case DedicatedCoopItemAnswer::Ready: break;
		case DedicatedCoopItemAnswer::NotNow: return Told(box, Say(CoopBookOutcome::Stale));
		case DedicatedCoopItemAnswer::NoRoom: return Told(box, NoRoom(holds ? wanted.heldItem : wanted.change.item, *merc));
		default: return Told(box, No(TacticalStr[Words::TacticalNotPossible]));
		}

		// What hangs on stock's cursor now: what is left of the held things or came off for
		// them, else what the merc has in a pocket since.
		std::uint32_t detail = 0;
		bool heldStays = false;
		if (holds)
		{
			const OBJECTTYPE& rest = slots[change.heldSlot];
			heldStays = rest.exists() && (change.heldObject == AnyItemBoxObject || rest.usItem != wanted.heldItem);
			if (heldStays && !heldThere) detail = CoopHeldAtSlot(change.heldSlot);
		}
		if (!heldStays && (change.act == ItemBoxAct::Attach || change.act == ItemBoxAct::Detach ||
			change.act == ItemBoxAct::Ammunition || change.act == ItemBoxAct::KeysOff))
			for (std::size_t slot = 0; slot < slots.size() && !detail; ++slot)
				if (slot != change.slot && slot != change.heldSlot && slots[slot].exists() && !before[slot].exists())
					detail = CoopHeldAtSlot(static_cast<std::uint8_t>(slot));
		const bool sameHeld = heldThere && slots[change.heldSlot].usItem == wanted.heldItem;
		if (heldThere) std::swap(slots[change.heldSlot], bench.list()[heldPile].object);
		if (boxedThere) std::swap(slots[change.slot], bench.list()[boxedPile].object);
		if (heldThere && !sameHeld) bench.empty(heldPile);
		if (boxedThere || heldThere) ApplyEquipmentBonuses(merc);
		if (bench.overflowed()) return NoRoom(holds ? wanted.heldItem : wanted.change.item, *merc);
		bench.keep();
		if (heldThere && heldStays && bench.handles[heldPile]) detail = CoopHeldAtHandle(bench.handles[heldPile]);
		pockets.keep();
		return Done(detail);
	});
}

CoopBookAnswer SplitDedicatedCoopMapMoney(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded("money", [&]() -> CoopBookAnswer {
		CoopMoneyOrder wanted;
		if (!ReadCoopMoneyOrder(order.bytes, wanted)) return Say(CoopBookOutcome::Invalid);
		if (!MayWork(view)) return Say(CoopBookOutcome::NotNow);
		const bool fromSector = wanted.from.kind == CoopItemPlaceKind::Sector;
		CoopBookAnswer answer;
		TacticalActor* merc = Merc(wanted.merc);
		if (fromSector)
		{
			if (!LooksInto(view, wanted.sector)) return Say(CoopBookOutcome::Stale);
			if (!MayReach(view, wanted.merc, wanted.sector, false, merc, answer)) return answer;
		}
		else if (!merc || !Obeys(view, wanted.merc) || !Accessible(*merc)) return No(pMapInventoryErrorString[Words::PoolNotThatMerc]);
		if (!fromSector && wanted.from.slot >= merc->inventory().size()) return Say(CoopBookOutcome::Invalid);
		const CoopPoolSector place = fromSector ? wanted.sector : SectorOf(*merc);
		Pockets pockets;
		Bench bench(place, merc);
		pockets.remember(*merc);
		const std::size_t at = fromSector ? PileOf(bench, wanted.from.handle, MONEY, true, answer) : Bench::Nowhere;
		if (fromSector && at == Bench::Nowhere) return answer;
		OBJECTTYPE& money = fromSector ? bench.list()[at].object : merc->inventory()[wanted.from.slot];
		// All of it is an ordinary click.
		if (!money.exists() || money.usItem != MONEY || money.ubNumberOfObjects != 1 ||
			money[0]->data.money.uiMoneyAmount <= wanted.amount) return Say(CoopBookOutcome::Stale);
		OBJECTTYPE some;
		if (!CreateMoney(wanted.amount, &some)) return No();
		money[0]->data.money.uiMoneyAmount -= wanted.amount;
		std::size_t pile = Bench::Nowhere;
		std::uint32_t detail = 0;
		const int slot = fromSector ? -1 : PocketFor(*merc, some);
		if (slot >= 0)
		{
			std::swap(merc->inventory()[slot], some);
			detail = CoopHeldAtSlot(static_cast<std::uint8_t>(slot));
		}
		else if (bench.any() && LooksInto(view, place)) pile = bench.putDown(some);
		else return NoRoom(MONEY, *merc);
		bench.keep();
		if (pile != Bench::Nowhere && bench.handles[pile]) detail = CoopHeldAtHandle(bench.handles[pile]);
		pockets.keep();
		return Done(detail);
	});
}

CoopBookAnswer EquipDedicatedCoopMapMerc(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded("equip", [&]() -> CoopBookAnswer {
		CoopGearOrder wanted;
		if (!ReadCoopGearOrder(order.bytes, wanted)) return Say(CoopBookOutcome::Invalid);
		if (!MayWork(view)) return Say(CoopBookOutcome::NotNow);
		if (!LooksInto(view, wanted.sector)) return Say(CoopBookOutcome::Stale);
		CoopBookAnswer answer;
		TacticalActor* merc = nullptr;
		if (!MayReach(view, wanted.merc, wanted.sector, false, merc, answer)) return answer;
		// Stock's templates are for people: a car and the robot have other places.
		if (!Accessible(*merc) || (merc->status().flags() & SOLDIER_VEHICLE) || AM_A_ROBOT(merc))
			return No(pMapInventoryErrorString[Words::PoolNotThatMerc]);
		// The file may be anybody's, and made for another inventory or other items.
		const auto real = [](std::uint16_t item) { return item < gMAXITEMS_READ && item < MAXITEMS; };
		std::vector<GEAR_NODE> gear;
		for (const CoopGearPiece& piece : wanted.pieces)
		{
			if (piece.slot >= NUM_INV_SLOTS || (!UsingNewInventorySystem() && !oldInv[piece.slot]) || !real(piece.item)) continue;
			const bool loads = real(piece.ammunition) && (Item[piece.ammunition].usItemClass & IC_AMMO) != 0;
			GEAR_NODE node(static_cast<INT8>(piece.slot), piece.item, loads ? piece.ammunition : static_cast<UINT16>(NOTHING));
			for (const std::uint16_t attachment : piece.attachments)
				if (attachment != NOTHING && real(attachment)) node.attachments.push_back(attachment);
			gear.push_back(std::move(node));
		}
		const DedicatedCoopBoxCapture box;
		Pockets pockets;
		Bench bench(wanted.sector, merc);
		pockets.remember(*merc);
		const std::vector<UINT16> before = bench.kinds();
		std::vector<std::wstring> notes;
		const UINT32 sound = EquipFromTemplate(merc, std::move(gear), &notes);
		bench.renew(before);
		if (bench.overflowed()) return No();
		bench.keep();
		pockets.keep();
		std::wstring said;
		for (const std::wstring& note : notes) said += (said.empty() ? L"" : L" ") + note;
		return MakeCoopBookAnswer(CoopBookOutcome::Applied, said.empty() ? nullptr : said.c_str(), sound);
	});
}

namespace
{
bool IsBoxOfRounds(UINT16 item) noexcept
{
	return Item[item].usItemClass == IC_AMMO && Magazine[Item[item].ubClassIndex].ubMagType >= AMMO_BOX;
}
// Stock offers the magazines for the guns the merc has (addAmmoToPocketPopup).
bool ForAGunOf(TacticalActor& merc, UINT16 magazine)
{
	const MAGTYPE& kind = Magazine[Item[magazine].ubClassIndex];
	for (std::size_t slot = 0; slot < merc.inventory().size(); ++slot)
	{
		OBJECTTYPE& gun = merc.inventory()[slot];
		if (gun.exists() && ((Item[gun.usItem].usItemClass & IC_GUN) || Item[gun.usItem].usItemClass == IC_LAUNCHER) &&
			Weapon[gun.usItem].ubCalibre == kind.ubCalibre && GetMagSize(&gun) == kind.ubMagSize) return true;
	}
	return false;
}
}

// popupCallbackAmmo, but the rounds that find no room stay in the box, and never lie about.
CoopBookAnswer FillDedicatedCoopMagazines(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded("magazines", [&]() -> CoopBookAnswer {
		CoopMagazinesOrder wanted;
		if (!ReadCoopMagazinesOrder(order.bytes, wanted) || wanted.magazine >= MAXITEMS || wanted.box >= MAXITEMS ||
			Item[wanted.magazine].usItemClass != IC_AMMO || IsBoxOfRounds(wanted.magazine) || !IsBoxOfRounds(wanted.box))
			return Say(CoopBookOutcome::Invalid);
		const MAGTYPE& kind = Magazine[Item[wanted.magazine].ubClassIndex];
		const MAGTYPE& rounds = Magazine[Item[wanted.box].ubClassIndex];
		if (!kind.ubMagSize || kind.ubAmmoType != rounds.ubAmmoType || kind.ubCalibre != rounds.ubCalibre) return Say(CoopBookOutcome::Invalid);
		if (!MayWork(view)) return Say(CoopBookOutcome::NotNow);
		if (!LooksInto(view, wanted.sector)) return Say(CoopBookOutcome::Stale);
		CoopBookAnswer answer;
		TacticalActor* merc = nullptr;
		if (!MayReach(view, wanted.merc, wanted.sector, false, merc, answer)) return answer;
		// The menu is only for people.
		if (!Accessible(*merc) || (merc->status().flags() & SOLDIER_VEHICLE) || AM_A_ROBOT(merc))
			return No(pMapInventoryErrorString[Words::PoolNotThatMerc]);
		if (wanted.slot >= merc->inventory().size()) return Say(CoopBookOutcome::Invalid);
		if (merc->inventory()[wanted.slot].exists() || !ForAGunOf(*merc, wanted.magazine)) return Say(CoopBookOutcome::Stale);

		const DedicatedCoopBoxCapture box;
		Pockets pockets;
		Bench bench(wanted.sector, merc);
		pockets.remember(*merc);
		const std::size_t at = PileOf(bench, wanted.handle, wanted.box, true, answer);
		if (at == Bench::Nowhere) return answer;
		OBJECTTYPE& from = bench.list()[at].object;
		unsigned left = from[0]->data.ubShotsLeft;
		OBJECTTYPE made;
		for (unsigned count = MenuPutsIn(*merc, wanted.slot, wanted.magazine); count && left; --count)
		{
			OBJECTTYPE magazine;
			const unsigned filled = (std::min)(left, static_cast<unsigned>(kind.ubMagSize));
			if (!CreateAmmo(wanted.magazine, &magazine, static_cast<UINT16>(filled))) break;
			if (!made.exists()) made = magazine;
			else
			{
				(void)made.AddObjectsToStack(magazine, ALL_OBJECTS, nullptr, NUM_INV_SLOTS, MAX_OBJECTS_PER_SLOT);
				if (magazine.exists()) break;
			}
			left -= filled;
		}
		if (!made.exists() || !PutInSlot(*merc, wanted.slot, made)) return Told(box, NoRoom(wanted.magazine, *merc));
		for (UINT8 i = 0; made.exists() && i < made.ubNumberOfObjects; ++i) left += made[i]->data.ubShotsLeft;
		from[0]->data.ubShotsLeft = static_cast<UINT16>(left);
		bool emptied = false;
		if (!left)
		{
			from.RemoveObjectsFromStack(1);
			if (!from.exists())
			{
				bench.empty(at);
				emptied = true;
			}
		}
		if (bench.overflowed()) return NoRoom(wanted.magazine, *merc);
		bench.keep();
		pockets.keep();
		if (emptied) RememberTaker(wanted.handle, *merc);
		return Done();
	});
}

void ForgetDedicatedCoopSectorPools() noexcept
{
	pools.clear();
	openFor.clear();
	takenLately.clear();
	outOfReach.clear();
}
