#ifndef MULTIPLAYER_COOP_MAP_INVENTORY_H
#define MULTIPLAYER_COOP_MAP_INVENTORY_H

#include "CoopBook.h"
#include "CoopItemRecord.h"

#include <Engine/Adapters/JA2/ItemBoxOrder.h>
#include <Engine/Adapters/JA2/TacticalEntity.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

// The shared book's chapter MapInventory: what lies in the one sector a player looks into
// on the map, and every order stock's map screen gives about items there and on the mercs.
//
// Page 0 says which sector it is and what may be done with it. The pages after it hold the
// items, a fixed number of places each. An item keeps its place and its handle for as long
// as it lies there, so what one player takes changes one page of the other's.
//
// Nothing is sent until a player opens a sector, and only that sector's items are.
namespace CoopSession
{
namespace CoopMapInventoryOrder
{
inline constexpr std::uint16_t Open = CoopBookOrderKind(CoopBookChapter::MapInventory, 0);
inline constexpr std::uint16_t Move = CoopBookOrderKind(CoopBookChapter::MapInventory, 1);
inline constexpr std::uint16_t Discard = CoopBookOrderKind(CoopBookChapter::MapInventory, 2);
inline constexpr std::uint16_t Sell = CoopBookOrderKind(CoopBookChapter::MapInventory, 3);
inline constexpr std::uint16_t Convert = CoopBookOrderKind(CoopBookChapter::MapInventory, 4);
inline constexpr std::uint16_t Tidy = CoopBookOrderKind(CoopBookChapter::MapInventory, 5);
inline constexpr std::uint16_t Mark = CoopBookOrderKind(CoopBookChapter::MapInventory, 6);
inline constexpr std::uint16_t Hands = CoopBookOrderKind(CoopBookChapter::MapInventory, 7);
inline constexpr std::uint16_t Unload = CoopBookOrderKind(CoopBookChapter::MapInventory, 8);
inline constexpr std::uint16_t All = CoopBookOrderKind(CoopBookChapter::MapInventory, 9);
inline constexpr std::uint16_t Apply = CoopBookOrderKind(CoopBookChapter::MapInventory, 10);
inline constexpr std::uint16_t Box = CoopBookOrderKind(CoopBookChapter::MapInventory, 11);
inline constexpr std::uint16_t Money = CoopBookOrderKind(CoopBookChapter::MapInventory, 12);
inline constexpr std::uint16_t Gear = CoopBookOrderKind(CoopBookChapter::MapInventory, 13);
inline constexpr std::uint16_t Magazines = CoopBookOrderKind(CoopBookChapter::MapInventory, 14);
}

inline constexpr std::uint8_t CoopPoolHeadPage = 0;
inline constexpr std::uint8_t FirstCoopPoolItemPage = 1;
inline constexpr std::size_t CoopPoolPlacesPerPage = 16;
inline constexpr std::size_t MaximumCoopPoolItemPages = 255;
inline constexpr std::size_t MaximumCoopPoolPlaces = CoopPoolPlacesPerPage * MaximumCoopPoolItemPages;
// What a place is allowed to take when its page gets full: stock's picture and number.
inline constexpr std::size_t CoopPoolShortPlaceBytes = 16;

// A sector as the strategic map names it; 0, 0, 0 is none.
struct CoopPoolSector
{
	std::uint8_t x = 0, y = 0, z = 0;
	bool any() const noexcept { return x != 0; }
	friend bool operator==(const CoopPoolSector& left, const CoopPoolSector& right) noexcept
	{
		return left.x == right.x && left.y == right.y && left.z == right.z;
	}
	friend bool operator!=(const CoopPoolSector& left, const CoopPoolSector& right) noexcept { return !(left == right); }
};
constexpr bool ValidCoopPoolSector(const CoopPoolSector& sector) noexcept
{
	return sector.x >= 1 && sector.x <= 16 && sector.y >= 1 && sector.y <= 16 && sector.z <= 3;
}
inline void WriteCoopPoolSector(CoopBookWriter& to, const CoopPoolSector& sector)
{
	to.u8(sector.x);
	to.u8(sector.y);
	to.u8(sector.z);
}
inline CoopPoolSector ReadCoopPoolSector(CoopBookReader& from) noexcept
{
	CoopPoolSector sector;
	sector.x = from.u8();
	sector.y = from.u8();
	sector.z = from.u8();
	return sector;
}

// Page 0.
struct CoopSectorPool
{
	CoopPoolSector sector;
	// How many places the item pages have, the empty ones among them.
	std::uint16_t places = 0;
	// Items there is no page for any more.
	std::uint16_t more = 0;
	// Stock's "during combat" for this sector.
	bool battle = false;
	// Stock's price rule: what a sale is divided by, 0 when nothing can be sold here.
	std::uint16_t priceDivisor = 0;
	// Settings of the server's campaign that stock's sector inventory asks for.
	bool itemBox = false;            // a right click opens an item's box
	bool resources = false;          // gear can be made into militia resources
	bool militiaTakes = false;       // militia dresses from the sector's items
	bool militiaByClass = false;     // and each class may be kept from them on its own
	// When somebody last looked after what lies there, in the campaign's minutes; hot guns
	// and food have cooled since. 0: they are as they are.
	std::uint32_t lookedAfter = 0;
};
inline std::vector<std::uint8_t> WriteCoopSectorPool(const CoopSectorPool& pool)
{
	CoopBookWriter to;
	WriteCoopPoolSector(to, pool.sector);
	to.u16(pool.places);
	to.u16(pool.more);
	to.flag(pool.battle);
	to.u16(pool.priceDivisor);
	to.flag(pool.itemBox);
	to.flag(pool.resources);
	to.flag(pool.militiaTakes);
	to.flag(pool.militiaByClass);
	to.u32(pool.lookedAfter);
	return to.bytes();
}
inline bool ReadCoopSectorPool(const std::vector<std::uint8_t>& bytes, CoopSectorPool& output)
{
	CoopBookReader from(bytes);
	CoopSectorPool pool;
	pool.sector = ReadCoopPoolSector(from);
	pool.places = from.u16();
	pool.more = from.u16();
	pool.battle = from.flag();
	pool.priceDivisor = from.u16();
	pool.itemBox = from.flag();
	pool.resources = from.flag();
	pool.militiaTakes = from.flag();
	pool.militiaByClass = from.flag();
	pool.lookedAfter = from.u32();
	if (!from.done() || !ValidCoopPoolSector(pool.sector) || pool.places > MaximumCoopPoolPlaces) return false;
	output = pool;
	return true;
}

// One place of the item pages.
struct CoopPoolItem
{
	// 0: nothing lies here. Never given twice, also not to the same item brought back.
	std::uint32_t handle = 0;
	// Stock's WORLD_ITEM_... flags the map shows: whether a merc can get there, and who
	// is told to leave it alone.
	std::uint16_t flags = 0;
	// Its tile, for stock's dot on the sector's radar picture; 0 for none.
	std::uint32_t gridNo = 0;
	// Only the picture, the number and the state of the first one: the page had no room.
	bool brief = false;
	CoopItem item;
};

// The places of one page, at most CoopPoolPlacesPerPage. An item that would take the page
// over its size first loses what is in it, then all but its picture.
inline std::vector<std::uint8_t> WriteCoopPoolItems(const CoopPoolItem* places, std::size_t count)
{
	CoopBookWriter to;
	count = (std::min)(count, CoopPoolPlacesPerPage);
	to.u8(static_cast<std::uint8_t>(count));
	for (std::size_t i = 0; i < count; ++i)
	{
		const CoopPoolItem& place = places[i];
		const std::size_t kept = to.size() + (count - i - 1) * CoopPoolShortPlaceBytes + CoopPoolShortPlaceBytes;
		const std::size_t room = MaximumCoopBookPageBytes > kept ? MaximumCoopBookPageBytes - kept : 0;
		if (!place.handle || !place.item.exists()) { to.u32(0); continue; }
		CoopBookWriter whole;
		if (!place.brief) WriteCoopItem(whole, place.item);
		if (!place.brief && whole.size() > room)
		{
			CoopItem cut = place.item;
			cut.cut = true;
			whole.clear();
			WriteCoopItem(whole, cut);
		}
		const bool brief = place.brief || whole.size() > room;
		to.u32(place.handle);
		to.u16(place.flags);
		to.u32(place.gridNo);
		to.flag(brief);
		if (brief)
		{
			to.u16(place.item.item);
			to.u8(static_cast<std::uint8_t>((std::min)(place.item.count(), std::size_t{255})));
			to.i16(place.item.units.front().status);
		}
		else to.raw(whole.bytes().data(), whole.size());
	}
	return to.bytes();
}
inline bool ReadCoopPoolItems(const std::vector<std::uint8_t>& bytes, std::vector<CoopPoolItem>& output)
{
	CoopBookReader from(bytes);
	const std::size_t count = from.u8();
	if (count > CoopPoolPlacesPerPage) return false;
	std::vector<CoopPoolItem> places(count);
	for (CoopPoolItem& place : places)
	{
		place.handle = from.u32();
		if (!place.handle) continue;
		place.flags = from.u16();
		place.gridNo = from.u32();
		place.brief = from.flag();
		if (place.brief)
		{
			place.item.item = from.u16();
			const std::size_t units = from.u8();
			CoopItemUnit unit;
			unit.status = from.i16();
			place.item.cut = true;
			place.item.units.assign(units, unit);
		}
		else if (!ReadCoopItem(from, place.item)) return false;
		if (!from.ok() || !place.item.exists()) return false;
	}
	if (!from.done()) return false;
	output = std::move(places);
	return true;
}

// Where an item is or goes to.
enum class CoopItemPlaceKind : std::uint8_t
{
	Sector = 1,  // `handle` in the open sector; 0 as an aim: wherever there is room
	Slot = 2,    // `slot` of `merc`
	Merc = 3,    // as an aim: wherever stock finds room on `merc`
	Last = Merc
};
struct CoopItemPlace
{
	CoopItemPlaceKind kind = CoopItemPlaceKind::Sector;
	std::uint32_t handle = 0;
	TacticalEntityId merc;
	std::uint8_t slot = 0;
	// Of a stack there the one that is meant, out of stock's stack popup; more than one are
	// always the first ones. The place is the same whichever it is.
	std::uint8_t object = 0;

	static CoopItemPlace InSector(std::uint32_t handle = 0) noexcept
	{
		CoopItemPlace place;
		place.handle = handle;
		return place;
	}
	static CoopItemPlace InSlot(const TacticalEntityId& merc, std::uint8_t slot) noexcept
	{
		CoopItemPlace place;
		place.kind = CoopItemPlaceKind::Slot;
		place.merc = merc;
		place.slot = slot;
		return place;
	}
	static CoopItemPlace OnMerc(const TacticalEntityId& merc) noexcept
	{
		CoopItemPlace place;
		place.kind = CoopItemPlaceKind::Merc;
		place.merc = merc;
		return place;
	}
	friend bool operator==(const CoopItemPlace& left, const CoopItemPlace& right) noexcept
	{
		return left.kind == right.kind && left.handle == right.handle && left.merc == right.merc && left.slot == right.slot;
	}
	friend bool operator!=(const CoopItemPlace& left, const CoopItemPlace& right) noexcept { return !(left == right); }
};
inline void WriteCoopInventoryMerc(CoopBookWriter& to, const TacticalEntityId& merc)
{
	to.u16(merc.slot);
	to.u32(merc.incarnation);
}
inline TacticalEntityId ReadCoopInventoryMerc(CoopBookReader& from) noexcept
{
	TacticalEntityId merc;
	merc.slot = from.u16();
	merc.incarnation = from.u32();
	return merc;
}
inline void WriteCoopItemPlace(CoopBookWriter& to, const CoopItemPlace& place)
{
	to.u8(static_cast<std::uint8_t>(place.kind));
	if (place.kind == CoopItemPlaceKind::Sector) to.u32(place.handle);
	else WriteCoopInventoryMerc(to, place.merc);
	if (place.kind == CoopItemPlaceKind::Slot) to.u8(place.slot);
	if (place.kind != CoopItemPlaceKind::Merc) to.u8(place.object);
}
inline bool ReadCoopItemPlace(CoopBookReader& from, CoopItemPlace& output) noexcept
{
	CoopItemPlace place;
	const std::uint8_t kind = from.u8();
	if (!kind || kind > static_cast<std::uint8_t>(CoopItemPlaceKind::Last)) return false;
	place.kind = static_cast<CoopItemPlaceKind>(kind);
	if (place.kind == CoopItemPlaceKind::Sector) place.handle = from.u32();
	else
	{
		place.merc = ReadCoopInventoryMerc(from);
		if (place.kind == CoopItemPlaceKind::Slot) place.slot = from.u8();
		if (!place.merc.valid()) return false;
	}
	if (place.kind != CoopItemPlaceKind::Merc) place.object = from.u8();
	if (!from.ok()) return false;
	output = place;
	return true;
}

// The orders. Those about the sector's items name it, for the one the player looks into
// may have changed on the way. `merc` is whoever stock's map screen has selected: who
// must be in the sector, and beside whom things come to lie.

// Which sector to show; none closes it.
struct CoopPoolOpenOrder { CoopPoolSector sector; };

// From where to where, in one step. What the aim held comes back to where the item came
// from, or where there is room: the answer says where, and the client's cursor takes it.
struct CoopItemMoveOrder
{
	CoopPoolSector sector;
	TacticalEntityId merc;
	CoopItemPlace from;
	std::uint16_t item = 0;      // what the player saw there
	std::uint8_t count = 0;      // 0: all of them
	CoopItemPlace to;
	std::uint16_t onto = 0;      // what they saw at the aim, 0 for nothing
	// Stock's Ctrl: fill up what lies there, or fix it on it. Into the sector without a
	// handle: onto the first pile of the same kind.
	bool merge = false;
	// Stock's menu over an empty pocket: the least worn of the pile, and as many as it puts
	// into such a pocket.
	bool best = false;
};

// The same menu: magazines for a gun the merc has into the empty pocket, out of a box of
// rounds in the sector.
struct CoopMagazinesOrder
{
	CoopPoolSector sector;
	TacticalEntityId merc;
	std::uint32_t handle = 0;    // the box
	std::uint16_t box = 0;       // what the player saw there
	std::uint16_t magazine = 0;
	std::uint8_t slot = 0;
};

// Trash, sell or make into resources.
enum class CoopItemScope : std::uint8_t { Some = 0, Stack = 1, Kind = 2, Everything = 3, Last = Everything };
struct CoopItemScopeOrder
{
	CoopPoolSector sector;
	TacticalEntityId merc;       // none is needed to trash what lies in a sector
	CoopItemPlace from;          // not for Everything
	std::uint16_t item = 0;
	CoopItemScope scope = CoopItemScope::Some;
	std::uint8_t count = 1;      // for Some
	// Stock's IC_... classes the player has the sector's inventory show; Kind and
	// Everything reach no further than that.
	std::uint32_t filter = 0xFFFFFFFFu;
};

// The buttons of stock's sector inventory.
enum class CoopPoolTool : std::uint8_t
{
	AmmoToCrates = 0, AmmoToBoxes, StackAndMerge, SeparateAttachments, EmptyPacks, EjectAmmo, Last = EjectAmmo
};
struct CoopPoolToolOrder
{
	CoopPoolSector sector;
	TacticalEntityId merc;
	CoopPoolTool tool = CoopPoolTool::StackAndMerge;
	std::uint32_t filter = 0xFFFFFFFFu; // as in CoopItemScopeOrder
};

// Who leaves the item alone: stock's Tab (militia, class by class) and Ctrl+Tab.
struct CoopPoolMarkOrder
{
	CoopPoolSector sector;
	std::uint32_t handle = 0;
	std::uint16_t item = 0;
	bool movers = false;
};

// Stock's H, K (Alt, Ctrl) and N.
enum class CoopHandsKey : std::uint8_t { SwapHands = 0, Sling, Knife, Sidearm, Goggles, Last = Goggles };
struct CoopHandsOrder
{
	TacticalEntityId merc;
	CoopHandsKey key = CoopHandsKey::SwapHands;
};

// The magazine out of a gun, or a consumable on the merc.
struct CoopItemUseOrder
{
	CoopPoolSector sector;
	TacticalEntityId merc;
	CoopItemPlace from;
	std::uint16_t item = 0;
	std::uint8_t count = 0;      // of a consumable: how many the cursor holds
};

// What a player does in stock's item box or on the key ring (ItemBoxOrder.h), which may be
// open on something in the sector as well, with something from there on the cursor. The
// slots in `change` then only stand for it; the server lends it one of the merc's.
struct CoopItemBoxMapOrder
{
	CoopPoolSector sector;
	TacticalEntityId merc;       // whose skills count, and whose slots the places name
	CoopItemPlace from;          // the item in the box; the merc for the key ring
	CoopItemPlace held;          // the cursor's, when it goes in
	std::uint16_t heldItem = 0;  // 0: nothing is held
	ItemBoxOrder change;
};
constexpr std::uint8_t CoopBoxStandIn(std::uint8_t other) noexcept { return other == 0 ? std::uint8_t{1} : std::uint8_t{0}; }
// The slots as `change` has to name them.
constexpr void NameCoopBoxSlots(const CoopItemPlace& from, const CoopItemPlace& held, bool holds, ItemBoxOrder& change) noexcept
{
	const bool heldSlot = holds && held.kind == CoopItemPlaceKind::Slot;
	const std::uint8_t slot = from.kind == CoopItemPlaceKind::Slot ? from.slot : CoopBoxStandIn(heldSlot ? held.slot : NoItemBoxSlot);
	change.slot = IsItemBoxKeyAct(change.act) ? NoItemBoxSlot : slot;
	change.heldSlot = !holds ? NoItemBoxSlot : heldSlot ? held.slot : CoopBoxStandIn(slot);
}

// Some of the money in one place, by stock's money box.
struct CoopMoneyOrder
{
	CoopPoolSector sector;
	TacticalEntityId merc;
	CoopItemPlace from;
	std::uint32_t amount = 0;
};

// Stock's E, Alt+E, W and Ctrl+E.
enum class CoopAllItems : std::uint8_t { DropPockets = 0, DropPack, DropAll, TakeAll, Last = TakeAll };
struct CoopAllItemsOrder
{
	CoopPoolSector sector;
	TacticalEntityId merc;
	CoopAllItems what = CoopAllItems::DropPockets;
};

// Stock's gear templates are files on the player's own computer: one tells what goes into
// which slot of a merc, and the sector has it or not. An item 0 means whatever is there, and
// without any piece the merc's things are only filled up and changed for better ones.
struct CoopGearPiece
{
	std::uint8_t slot = 0;
	std::uint16_t item = 0;
	std::uint16_t ammunition = 0; // what a gun has loaded
	std::vector<std::uint16_t> attachments;
};
struct CoopGearOrder
{
	CoopPoolSector sector;
	TacticalEntityId merc;
	std::vector<CoopGearPiece> pieces;
};
inline constexpr std::size_t MaximumCoopGearPieces = 128;
inline constexpr std::size_t MaximumCoopGearAttachments = 32;

inline CoopBookWriter WriteCoopPoolOpenOrder(const CoopPoolOpenOrder& order)
{
	CoopBookWriter to;
	WriteCoopPoolSector(to, order.sector);
	return to;
}
inline bool ReadCoopPoolOpenOrder(const std::vector<std::uint8_t>& bytes, CoopPoolOpenOrder& output)
{
	CoopBookReader from(bytes);
	CoopPoolOpenOrder order;
	order.sector = ReadCoopPoolSector(from);
	if (!from.done() || (order.sector != CoopPoolSector{} && !ValidCoopPoolSector(order.sector))) return false;
	output = order;
	return true;
}

inline CoopBookWriter WriteCoopItemMoveOrder(const CoopItemMoveOrder& order)
{
	CoopBookWriter to;
	WriteCoopPoolSector(to, order.sector);
	WriteCoopInventoryMerc(to, order.merc);
	WriteCoopItemPlace(to, order.from);
	to.u16(order.item);
	to.u8(order.count);
	WriteCoopItemPlace(to, order.to);
	to.u16(order.onto);
	to.flag(order.merge);
	to.flag(order.best);
	return to;
}
inline bool ReadCoopItemMoveOrder(const std::vector<std::uint8_t>& bytes, CoopItemMoveOrder& output)
{
	CoopBookReader from(bytes);
	CoopItemMoveOrder order;
	order.sector = ReadCoopPoolSector(from);
	order.merc = ReadCoopInventoryMerc(from);
	if (!ReadCoopItemPlace(from, order.from)) return false;
	order.item = from.u16();
	order.count = from.u8();
	if (!ReadCoopItemPlace(from, order.to)) return false;
	order.onto = from.u16();
	order.merge = from.flag();
	order.best = from.flag();
	if (!from.done() || !order.item || !order.merc.valid() || order.from.kind == CoopItemPlaceKind::Merc ||
		(order.from.kind == CoopItemPlaceKind::Sector && !order.from.handle) || order.from == order.to ||
		(order.sector != CoopPoolSector{} && !ValidCoopPoolSector(order.sector)) ||
		// Filling up needs something to fill.
		(order.merge && (order.to.kind == CoopItemPlaceKind::Merc ||
			(!order.onto && (order.to.kind != CoopItemPlaceKind::Sector || order.to.handle)))) ||
		// The menu is there only for an empty pocket, and has its own number.
		(order.best && (order.from.kind != CoopItemPlaceKind::Sector || order.from.object || order.to.kind != CoopItemPlaceKind::Slot ||
			order.count || order.onto || order.merge))) return false;
	output = order;
	return true;
}

inline CoopBookWriter WriteCoopMagazinesOrder(const CoopMagazinesOrder& order)
{
	CoopBookWriter to;
	WriteCoopPoolSector(to, order.sector);
	WriteCoopInventoryMerc(to, order.merc);
	to.u32(order.handle);
	to.u16(order.box);
	to.u16(order.magazine);
	to.u8(order.slot);
	return to;
}
inline bool ReadCoopMagazinesOrder(const std::vector<std::uint8_t>& bytes, CoopMagazinesOrder& output)
{
	CoopBookReader from(bytes);
	CoopMagazinesOrder order;
	order.sector = ReadCoopPoolSector(from);
	order.merc = ReadCoopInventoryMerc(from);
	order.handle = from.u32();
	order.box = from.u16();
	order.magazine = from.u16();
	order.slot = from.u8();
	if (!from.done() || !ValidCoopPoolSector(order.sector) || !order.merc.valid() || !order.handle || !order.box || !order.magazine) return false;
	output = order;
	return true;
}

inline CoopBookWriter WriteCoopItemScopeOrder(const CoopItemScopeOrder& order)
{
	CoopBookWriter to;
	WriteCoopPoolSector(to, order.sector);
	WriteCoopInventoryMerc(to, order.merc);
	WriteCoopItemPlace(to, order.from);
	to.u16(order.item);
	to.u8(static_cast<std::uint8_t>(order.scope));
	to.u8(order.count);
	to.u32(order.filter);
	return to;
}
inline bool ReadCoopItemScopeOrder(const std::vector<std::uint8_t>& bytes, CoopItemScopeOrder& output)
{
	CoopBookReader from(bytes);
	CoopItemScopeOrder order;
	order.sector = ReadCoopPoolSector(from);
	order.merc = ReadCoopInventoryMerc(from);
	if (!ReadCoopItemPlace(from, order.from)) return false;
	order.item = from.u16();
	const std::uint8_t scope = from.u8();
	order.count = from.u8();
	order.filter = from.u32();
	if (!from.done() || scope > static_cast<std::uint8_t>(CoopItemScope::Last) || !order.count) return false;
	order.scope = static_cast<CoopItemScope>(scope);
	const bool one = order.scope != CoopItemScope::Everything;
	if ((order.sector != CoopPoolSector{} && !ValidCoopPoolSector(order.sector)) || order.from.kind == CoopItemPlaceKind::Merc ||
		one != (order.item != 0) || (one && order.from.kind == CoopItemPlaceKind::Sector && !order.from.handle)) return false;
	output = order;
	return true;
}

inline CoopBookWriter WriteCoopPoolToolOrder(const CoopPoolToolOrder& order)
{
	CoopBookWriter to;
	WriteCoopPoolSector(to, order.sector);
	WriteCoopInventoryMerc(to, order.merc);
	to.u8(static_cast<std::uint8_t>(order.tool));
	to.u32(order.filter);
	return to;
}
inline bool ReadCoopPoolToolOrder(const std::vector<std::uint8_t>& bytes, CoopPoolToolOrder& output)
{
	CoopBookReader from(bytes);
	CoopPoolToolOrder order;
	order.sector = ReadCoopPoolSector(from);
	order.merc = ReadCoopInventoryMerc(from);
	const std::uint8_t tool = from.u8();
	order.filter = from.u32();
	if (!from.done() || !ValidCoopPoolSector(order.sector) || !order.merc.valid() ||
		tool > static_cast<std::uint8_t>(CoopPoolTool::Last)) return false;
	order.tool = static_cast<CoopPoolTool>(tool);
	output = order;
	return true;
}

inline CoopBookWriter WriteCoopPoolMarkOrder(const CoopPoolMarkOrder& order)
{
	CoopBookWriter to;
	WriteCoopPoolSector(to, order.sector);
	to.u32(order.handle);
	to.u16(order.item);
	to.flag(order.movers);
	return to;
}
inline bool ReadCoopPoolMarkOrder(const std::vector<std::uint8_t>& bytes, CoopPoolMarkOrder& output)
{
	CoopBookReader from(bytes);
	CoopPoolMarkOrder order;
	order.sector = ReadCoopPoolSector(from);
	order.handle = from.u32();
	order.item = from.u16();
	order.movers = from.flag();
	if (!from.done() || !ValidCoopPoolSector(order.sector) || !order.handle || !order.item) return false;
	output = order;
	return true;
}

inline CoopBookWriter WriteCoopHandsOrder(const CoopHandsOrder& order)
{
	CoopBookWriter to;
	WriteCoopInventoryMerc(to, order.merc);
	to.u8(static_cast<std::uint8_t>(order.key));
	return to;
}
inline bool ReadCoopHandsOrder(const std::vector<std::uint8_t>& bytes, CoopHandsOrder& output)
{
	CoopBookReader from(bytes);
	CoopHandsOrder order;
	order.merc = ReadCoopInventoryMerc(from);
	const std::uint8_t key = from.u8();
	if (!from.done() || !order.merc.valid() || key > static_cast<std::uint8_t>(CoopHandsKey::Last)) return false;
	order.key = static_cast<CoopHandsKey>(key);
	output = order;
	return true;
}

inline CoopBookWriter WriteCoopItemUseOrder(const CoopItemUseOrder& order)
{
	CoopBookWriter to;
	WriteCoopPoolSector(to, order.sector);
	WriteCoopInventoryMerc(to, order.merc);
	WriteCoopItemPlace(to, order.from);
	to.u16(order.item);
	to.u8(order.count);
	return to;
}
inline bool ReadCoopItemUseOrder(const std::vector<std::uint8_t>& bytes, CoopItemUseOrder& output)
{
	CoopBookReader from(bytes);
	CoopItemUseOrder order;
	order.sector = ReadCoopPoolSector(from);
	order.merc = ReadCoopInventoryMerc(from);
	if (!ReadCoopItemPlace(from, order.from)) return false;
	order.item = from.u16();
	order.count = from.u8();
	if (!from.done() || !order.item || !order.merc.valid() || order.from.kind == CoopItemPlaceKind::Merc ||
		(order.from.kind == CoopItemPlaceKind::Sector && !order.from.handle) ||
		(order.sector != CoopPoolSector{} && !ValidCoopPoolSector(order.sector))) return false;
	output = order;
	return true;
}

inline CoopBookWriter WriteCoopItemBoxMapOrder(const CoopItemBoxMapOrder& order)
{
	CoopBookWriter to;
	WriteCoopPoolSector(to, order.sector);
	WriteCoopInventoryMerc(to, order.merc);
	WriteCoopItemPlace(to, order.from);
	to.u16(order.heldItem);
	if (order.heldItem) WriteCoopItemPlace(to, order.held);
	for (const std::uint8_t byte : EncodeItemBoxOrder(order.change)) to.u8(byte);
	return to;
}
inline bool ReadCoopItemBoxMapOrder(const std::vector<std::uint8_t>& bytes, CoopItemBoxMapOrder& output)
{
	CoopBookReader from(bytes);
	CoopItemBoxMapOrder order;
	order.sector = ReadCoopPoolSector(from);
	order.merc = ReadCoopInventoryMerc(from);
	if (!ReadCoopItemPlace(from, order.from)) return false;
	order.heldItem = from.u16();
	const bool holds = order.heldItem != 0;
	if (holds && !ReadCoopItemPlace(from, order.held)) return false;
	std::array<std::uint8_t, ItemBoxOrderBytes> change{};
	for (std::uint8_t& byte : change) byte = from.u8();
	if (!from.done() || !DecodeItemBoxOrder(change, order.change) || !order.merc.valid() ||
		(order.sector != CoopPoolSector{} && !ValidCoopPoolSector(order.sector))) return false;
	const auto placed = [&](const CoopItemPlace& place) {
		return place.kind == CoopItemPlaceKind::Sector ? place.handle != 0 && order.sector.any()
			: place.kind == CoopItemPlaceKind::Slot && place.merc == order.merc;
	};
	const bool ring = IsItemBoxKeyAct(order.change.act);
	if (ring ? order.from != CoopItemPlace::OnMerc(order.merc) : !placed(order.from)) return false;
	if (holds && (!placed(order.held) || order.held == order.from)) return false;
	ItemBoxOrder named = order.change;
	NameCoopBoxSlots(order.from, order.held, holds, named);
	if (named != order.change) return false;
	output = order;
	return true;
}

inline CoopBookWriter WriteCoopMoneyOrder(const CoopMoneyOrder& order)
{
	CoopBookWriter to;
	WriteCoopPoolSector(to, order.sector);
	WriteCoopInventoryMerc(to, order.merc);
	WriteCoopItemPlace(to, order.from);
	to.u32(order.amount);
	return to;
}
inline bool ReadCoopMoneyOrder(const std::vector<std::uint8_t>& bytes, CoopMoneyOrder& output)
{
	CoopBookReader from(bytes);
	CoopMoneyOrder order;
	order.sector = ReadCoopPoolSector(from);
	order.merc = ReadCoopInventoryMerc(from);
	if (!ReadCoopItemPlace(from, order.from)) return false;
	order.amount = from.u32();
	if (!from.done() || !order.merc.valid() || !order.amount || order.from.kind == CoopItemPlaceKind::Merc ||
		(order.from.kind == CoopItemPlaceKind::Slot && order.from.merc != order.merc) ||
		(order.from.kind == CoopItemPlaceKind::Sector && (!order.from.handle || !order.sector.any())) ||
		(order.sector != CoopPoolSector{} && !ValidCoopPoolSector(order.sector))) return false;
	output = order;
	return true;
}

inline CoopBookWriter WriteCoopAllItemsOrder(const CoopAllItemsOrder& order)
{
	CoopBookWriter to;
	WriteCoopPoolSector(to, order.sector);
	WriteCoopInventoryMerc(to, order.merc);
	to.u8(static_cast<std::uint8_t>(order.what));
	return to;
}
inline bool ReadCoopAllItemsOrder(const std::vector<std::uint8_t>& bytes, CoopAllItemsOrder& output)
{
	CoopBookReader from(bytes);
	CoopAllItemsOrder order;
	order.sector = ReadCoopPoolSector(from);
	order.merc = ReadCoopInventoryMerc(from);
	const std::uint8_t what = from.u8();
	if (!from.done() || !ValidCoopPoolSector(order.sector) || !order.merc.valid() ||
		what > static_cast<std::uint8_t>(CoopAllItems::Last)) return false;
	order.what = static_cast<CoopAllItems>(what);
	output = order;
	return true;
}

inline CoopBookWriter WriteCoopGearOrder(const CoopGearOrder& order)
{
	CoopBookWriter to;
	WriteCoopPoolSector(to, order.sector);
	WriteCoopInventoryMerc(to, order.merc);
	to.u8(static_cast<std::uint8_t>((std::min)(order.pieces.size(), MaximumCoopGearPieces)));
	for (std::size_t at = 0; at < order.pieces.size() && at < MaximumCoopGearPieces; ++at)
	{
		const CoopGearPiece& piece = order.pieces[at];
		const std::size_t attachments = (std::min)(piece.attachments.size(), MaximumCoopGearAttachments);
		to.u8(piece.slot);
		to.u16(piece.item);
		to.u16(piece.ammunition);
		to.u8(static_cast<std::uint8_t>(attachments));
		for (std::size_t each = 0; each < attachments; ++each) to.u16(piece.attachments[each]);
	}
	return to;
}
inline bool ReadCoopGearOrder(const std::vector<std::uint8_t>& bytes, CoopGearOrder& output)
{
	CoopBookReader from(bytes);
	CoopGearOrder order;
	order.sector = ReadCoopPoolSector(from);
	order.merc = ReadCoopInventoryMerc(from);
	const std::size_t pieces = from.u8();
	if (pieces > MaximumCoopGearPieces) return false;
	order.pieces.resize(pieces);
	for (CoopGearPiece& piece : order.pieces)
	{
		piece.slot = from.u8();
		piece.item = from.u16();
		piece.ammunition = from.u16();
		const std::size_t attachments = from.u8();
		if (attachments > MaximumCoopGearAttachments) return false;
		piece.attachments.resize(attachments);
		for (std::uint16_t& attachment : piece.attachments) attachment = from.u16();
	}
	if (!from.done() || !ValidCoopPoolSector(order.sector) || !order.merc.valid()) return false;
	output = std::move(order);
	return true;
}

// The detail of an answer: where the thing now lies that stock would leave on the cursor,
// and how many of it (0: all that lie there). Nothing: the hand is empty.
struct CoopMapHeldItem
{
	CoopItemPlace place;
	std::uint8_t count = 0;
};
// Bit 31: `where` is a handle of the open sector, and never more than that fits. Else it is
// 1 + the slot of the merc the order aimed at (`to.merc` of a move, `merc` of the others),
// or 257 + the slot of the other merc it was taken from.
inline constexpr std::uint32_t CoopHeldInSector = 0x80000000u;
inline constexpr std::uint32_t MaximumCoopPoolHandle = 0x7FFFFFu;
constexpr std::uint32_t CoopHeldAtHandle(std::uint32_t handle, std::uint8_t count = 0) noexcept
{
	return CoopHeldInSector | static_cast<std::uint32_t>(count) << 23 | (handle & MaximumCoopPoolHandle);
}
constexpr std::uint32_t CoopHeldAtSlot(std::uint8_t slot, std::uint8_t count = 0, bool giver = false) noexcept
{
	return static_cast<std::uint32_t>(count) << 23 | (giver ? 257u + slot : 1u + slot);
}
inline bool ReadCoopMapHeldItem(std::uint32_t detail, const TacticalEntityId& merc, const TacticalEntityId& giver, CoopMapHeldItem& output) noexcept
{
	const std::uint32_t where = detail & MaximumCoopPoolHandle;
	if (!where) return false;
	CoopMapHeldItem held;
	held.count = static_cast<std::uint8_t>(detail >> 23 & 0xFF);
	if (detail & CoopHeldInSector) held.place = CoopItemPlace::InSector(where);
	else
	{
		const bool other = where > 256;
		const TacticalEntityId& whose = other ? giver : merc;
		if (where > 512 || !whose.valid()) return false;
		held.place = CoopItemPlace::InSlot(whose, static_cast<std::uint8_t>(where - (other ? 257 : 1)));
	}
	output = held;
	return true;
}
}

#endif
