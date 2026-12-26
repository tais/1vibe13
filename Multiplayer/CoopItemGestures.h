#ifndef MULTIPLAYER_COOP_ITEM_GESTURES_H
#define MULTIPLAYER_COOP_ITEM_GESTURES_H

#include "CoopItemRecord.h"

#include <Engine/Adapters/JA2/TacticalEntity.h>

#include <cstddef>
#include <cstdint>
#include <vector>

// The orders of the shared book's chapter MercItems: what a player does with the things
// their mercs carry, beyond the plain moves the tactical intents know.
//
// The item on a player's cursor is a picture. It stays in its pocket until the click that
// puts it down, and that click is one order for the whole gesture: which part of which
// pocket, and where to. The server lifts it, does what stock's item cursor does, and puts
// what is left back, so nothing is ever between two orders and nothing can be lost there.
//
// An order says what the player saw in both pockets (CoopItemMark). When that is no longer
// so, nothing happens and the player is told to look again.
//
// The numbers 8 to 15 of this chapter are left for the item box.
namespace CoopSession
{
namespace CoopItemOrder
{
inline constexpr std::uint16_t Put = CoopBookOrderKind(CoopBookChapter::MercItems, 0);    // onto a pocket
inline constexpr std::uint16_t Tidy = CoopBookOrderKind(CoopBookChapter::MercItems, 1);   // Ctrl on a pocket, empty cursor
inline constexpr std::uint16_t Hand = CoopBookOrderKind(CoopBookChapter::MercItems, 2);   // into the world
inline constexpr std::uint16_t Use = CoopBookOrderKind(CoopBookChapter::MercItems, 3);    // on the merc of the panel
inline constexpr std::uint16_t Key = CoopBookOrderKind(CoopBookChapter::MercItems, 4);    // stock's item keys
inline constexpr std::uint16_t Pack = CoopBookOrderKind(CoopBookChapter::MercItems, 5);   // the backpack's two buttons
inline constexpr std::uint16_t Sector = CoopBookOrderKind(CoopBookChapter::MercItems, 6); // everything that lies about
}

// Any of the stack: the ones stock's cursor takes.
inline constexpr std::uint8_t AnyCoopItemOfStack = 255;
inline constexpr std::uint8_t MaximumCoopItemPlaces = 55; // stock's NUM_INV_SLOTS

// ---- what the player saw ----

namespace CoopItemMarkDetail
{
struct Sum
{
	std::uint32_t value = 2166136261u;
	void add(std::uint32_t part) noexcept
	{
		for (int byte = 0; byte < 4; ++byte)
		{
			value ^= (part >> (byte * 8)) & 0xffu;
			value *= 16777619u;
		}
	}
};
}
// Set when the record had no room for what is attached: the server then leaves it out too.
inline constexpr std::uint32_t CoopItemMarkShallow = 0x80000000u;

// A number for what lies in a pocket: 0 for nothing, and another one as soon as the item,
// how many, the state, the load, the money or what is attached changes. Warmth, dirt and
// what is in the pockets of a pack do not count: they change by themselves.
inline std::uint32_t CoopItemMark(const CoopItem& item, bool shallow) noexcept
{
	if (!item.exists()) return 0;
	CoopItemMarkDetail::Sum sum;
	sum.add(item.item);
	sum.add(static_cast<std::uint32_t>(item.units.size()));
	for (const CoopItemUnit& unit : item.units)
	{
		sum.add(static_cast<std::uint32_t>(static_cast<std::uint16_t>(unit.status)));
		sum.add(unit.rounds | (std::uint32_t{unit.ammoItem} << 16));
		sum.add(unit.ammoType | (std::uint32_t{unit.key} << 8));
		sum.add(unit.amount);
		if (shallow) continue;
		for (const CoopItem& attached : unit.attachments)
			if (attached.exists()) sum.add(attached.item);
	}
	const std::uint32_t mark = sum.value & ~CoopItemMarkShallow;
	return (mark ? mark : 1u) | (shallow ? CoopItemMarkShallow : 0u);
}
inline std::uint32_t CoopItemMark(const CoopItem& item) noexcept { return CoopItemMark(item, item.cut); }

// ---- the orders ----

inline void WriteCoopItemMerc(CoopBookWriter& to, const TacticalEntityId& merc)
{
	to.u16(merc.slot);
	to.u32(merc.incarnation);
}
inline TacticalEntityId ReadCoopItemMerc(CoopBookReader& from) noexcept
{
	TacticalEntityId merc;
	merc.slot = from.u16();
	merc.incarnation = from.u32();
	return merc;
}

// What hangs on the player's cursor: so many out of a pocket. One of them may be a certain
// one of the stack, as chosen in stock's stack box.
struct CoopHeldItem
{
	TacticalEntityId merc;
	std::uint8_t place = 0;
	std::uint32_t mark = 0;
	std::uint8_t count = 0;
	std::uint8_t object = AnyCoopItemOfStack;
};
inline bool operator==(const CoopHeldItem& left, const CoopHeldItem& right) noexcept
{
	return left.merc == right.merc && left.place == right.place && left.mark == right.mark &&
		left.count == right.count && left.object == right.object;
}
inline void WriteCoopHeldItem(CoopBookWriter& to, const CoopHeldItem& held)
{
	WriteCoopItemMerc(to, held.merc);
	to.u8(held.place);
	to.u32(held.mark);
	to.u8(held.count);
	to.u8(held.object);
}
inline bool ReadCoopHeldItem(CoopBookReader& from, CoopHeldItem& held) noexcept
{
	held.merc = ReadCoopItemMerc(from);
	held.place = from.u8();
	held.mark = from.u32();
	held.count = from.u8();
	held.object = from.u8();
	return from.ok() && held.merc.valid() && held.place < MaximumCoopItemPlaces && held.mark && held.count &&
		(held.object == AnyCoopItemOfStack || held.count == 1);
}

enum class CoopItemPutMode : std::uint8_t
{
	Place = 0,  // down, onto the same item or in exchange; with Alt also where it could be attached
	Join = 1,   // Ctrl on the same item: the fuller ones first (CleanUpStack)
	Attach = 2, // Ctrl on another item: to each of the stack
	Merge = 3,  // YES to stock's question whether to merge the two
	Count
};
// A held item onto a pocket of the merc whose panel is up: the same merc, or a teammate.
struct CoopItemPut
{
	CoopHeldItem held;
	TacticalEntityId merc;
	std::uint8_t place = 0;
	std::uint32_t mark = 0;
	CoopItemPutMode mode = CoopItemPutMode::Place;
};
inline void WriteCoopItemPut(CoopBookWriter& to, const CoopItemPut& put)
{
	WriteCoopHeldItem(to, put.held);
	WriteCoopItemMerc(to, put.merc);
	to.u8(put.place);
	to.u32(put.mark);
	to.u8(static_cast<std::uint8_t>(put.mode));
}
inline bool ReadCoopItemPut(const std::vector<std::uint8_t>& bytes, CoopItemPut& output) noexcept
{
	CoopBookReader from(bytes);
	CoopItemPut put;
	if (!ReadCoopHeldItem(from, put.held)) return false;
	put.merc = ReadCoopItemMerc(from);
	put.place = from.u8();
	put.mark = from.u32();
	const std::uint8_t mode = from.u8();
	if (!from.done() || !put.merc.valid() || put.place >= MaximumCoopItemPlaces ||
		mode >= static_cast<std::uint8_t>(CoopItemPutMode::Count) ||
		(put.merc == put.held.merc && put.place == put.held.place)) return false;
	put.mode = static_cast<CoopItemPutMode>(mode);
	// To join, attach and merge takes something to do it with.
	if (put.mode != CoopItemPutMode::Place && !put.mark) return false;
	output = put;
	return true;
}

struct CoopItemTidy
{
	TacticalEntityId merc;
	std::uint8_t place = 0;
	std::uint32_t mark = 0;
};
inline void WriteCoopItemTidy(CoopBookWriter& to, const CoopItemTidy& tidy)
{
	WriteCoopItemMerc(to, tidy.merc);
	to.u8(tidy.place);
	to.u32(tidy.mark);
}
inline bool ReadCoopItemTidy(const std::vector<std::uint8_t>& bytes, CoopItemTidy& output) noexcept
{
	CoopBookReader from(bytes);
	CoopItemTidy tidy;
	tidy.merc = ReadCoopItemMerc(from);
	tidy.place = from.u8();
	tidy.mark = from.u32();
	if (!from.done() || !tidy.merc.valid() || tidy.place >= MaximumCoopItemPlaces || !tidy.mark) return false;
	output = tidy;
	return true;
}

// A held item to somebody, or to a tile: given, passed, laid down or thrown, whichever
// stock's item cursor does there.
struct CoopItemHand
{
	CoopHeldItem held;
	TacticalEntityId person; // invalid: the tile
	std::int32_t tile = -1;
	std::uint8_t level = 0;
};
inline void WriteCoopItemHand(CoopBookWriter& to, const CoopItemHand& hand)
{
	WriteCoopHeldItem(to, hand.held);
	WriteCoopItemMerc(to, hand.person);
	to.i32(hand.tile);
	to.u8(hand.level);
}
inline bool ReadCoopItemHand(const std::vector<std::uint8_t>& bytes, CoopItemHand& output) noexcept
{
	CoopBookReader from(bytes);
	CoopItemHand hand;
	if (!ReadCoopHeldItem(from, hand.held)) return false;
	hand.person = ReadCoopItemMerc(from);
	hand.tile = from.i32();
	hand.level = from.u8();
	if (!from.done() || hand.level > 1 || hand.tile < 0) return false;
	output = hand;
	return true;
}

// Stock's click on the figure of the panel with something in hand.
struct CoopItemUse
{
	CoopHeldItem held;
	TacticalEntityId on;
};
inline void WriteCoopItemUse(CoopBookWriter& to, const CoopItemUse& use)
{
	WriteCoopHeldItem(to, use.held);
	WriteCoopItemMerc(to, use.on);
}
inline bool ReadCoopItemUse(const std::vector<std::uint8_t>& bytes, CoopItemUse& output) noexcept
{
	CoopBookReader from(bytes);
	CoopItemUse use;
	if (!ReadCoopHeldItem(from, use.held)) return false;
	use.on = ReadCoopItemMerc(from);
	if (!from.done() || !use.on.valid()) return false;
	output = use;
	return true;
}

enum class CoopItemKey : std::uint8_t
{
	DropHand = 0, // Q
	Stow = 1,     // Alt+`
	Draw = 2,     // Alt+1 to Alt+0, with what the player's own options say for it
	Hands = 3,    // H
	Sling = 4,    // K, and a click on the second hand of the team panel
	Knife = 5,    // Alt+K
	Sidearm = 6,  // Ctrl+K
	DropAll = 7,  // E
	Goggles = 8,  // N, for the squad
	DayNight = 9, // Ctrl+N, the squad all the same way
	GasMasks = 10, // Alt+N, for everybody in the sector
	Count
};
struct CoopItemKeyOrder
{
	TacticalEntityId merc;
	CoopItemKey key = CoopItemKey::DropHand;
	// Of Draw: an item, or below 0 one of stock's kinds (InvItemType); 0: not set.
	std::int32_t what = 0;
};
inline void WriteCoopItemKey(CoopBookWriter& to, const CoopItemKeyOrder& order)
{
	WriteCoopItemMerc(to, order.merc);
	to.u8(static_cast<std::uint8_t>(order.key));
	to.i32(order.what);
}
inline bool ReadCoopItemKey(const std::vector<std::uint8_t>& bytes, CoopItemKeyOrder& output) noexcept
{
	CoopBookReader from(bytes);
	CoopItemKeyOrder order;
	order.merc = ReadCoopItemMerc(from);
	const std::uint8_t key = from.u8();
	order.what = from.i32();
	if (!from.done() || !order.merc.valid() || key >= static_cast<std::uint8_t>(CoopItemKey::Count) ||
		order.what < -100 || order.what > 65535) return false;
	order.key = static_cast<CoopItemKey>(key);
	if (order.key != CoopItemKey::Draw && order.what) return false;
	output = order;
	return true;
}

enum class CoopPackAct : std::uint8_t
{
	Button = 0,  // drop it, or take the dropped one back
	Zipper = 1,
	Everyone = 2, // B: all put theirs down, or whoever did takes it back
	AllDrop = 3,  // the last two lines of stock's inventory menu
	AllTake = 4,
	Count
};
struct CoopPackOrder
{
	TacticalEntityId merc;
	CoopPackAct act = CoopPackAct::Button;
	bool squad = false; // Shift on the button: the merc's whole squad
};
inline void WriteCoopPackOrder(CoopBookWriter& to, const CoopPackOrder& order)
{
	WriteCoopItemMerc(to, order.merc);
	to.u8(static_cast<std::uint8_t>(order.act));
	to.flag(order.squad);
}
inline bool ReadCoopPackOrder(const std::vector<std::uint8_t>& bytes, CoopPackOrder& output) noexcept
{
	CoopBookReader from(bytes);
	CoopPackOrder order;
	order.merc = ReadCoopItemMerc(from);
	const std::uint8_t act = from.u8();
	order.squad = from.flag();
	if (!from.done() || !order.merc.valid() || act >= static_cast<std::uint8_t>(CoopPackAct::Count)) return false;
	order.act = static_cast<CoopPackAct>(act);
	output = order;
	return true;
}

// What stock does with everything in the sector that somebody could walk to, while no
// enemy is there.
enum class CoopSectorItemsAct : std::uint8_t
{
	Gather = 0,       // M: to the merc's feet
	SortAmmo = 1,     // S
	Merge = 2,        // Ctrl+M
	Separate = 3,     // F: weapons unloaded, attachments off
	SeparateSort = 4, // Ctrl+F: the packs taken back first, and the ammunition sorted after
	Organize = 5,     // the menu's: separated and merged
	Crates = 6,       // Ctrl+A
	Boxes = 7,        // A
	Count
};
struct CoopSectorItemsOrder
{
	TacticalEntityId merc;
	CoopSectorItemsAct act = CoopSectorItemsAct::Gather;
};
inline void WriteCoopSectorItemsOrder(CoopBookWriter& to, const CoopSectorItemsOrder& order)
{
	WriteCoopItemMerc(to, order.merc);
	to.u8(static_cast<std::uint8_t>(order.act));
}
inline bool ReadCoopSectorItemsOrder(const std::vector<std::uint8_t>& bytes, CoopSectorItemsOrder& output) noexcept
{
	CoopBookReader from(bytes);
	CoopSectorItemsOrder order;
	order.merc = ReadCoopItemMerc(from);
	const std::uint8_t act = from.u8();
	if (!from.done() || !order.merc.valid() || act >= static_cast<std::uint8_t>(CoopSectorItemsAct::Count)) return false;
	order.act = static_cast<CoopSectorItemsAct>(act);
	output = order;
	return true;
}

// ---- the answer's detail ----

// Stock wrote its line in the message lists already.
inline constexpr std::uint32_t CoopItemSaidIt = 1;
// Something found no place and lies at the merc's feet.
inline constexpr std::uint32_t CoopItemOnGround = 2;

// What stock's cursor would hold after the gesture: the rest of what was put down, or the
// thing it was exchanged for. It lies in this pocket now, the front ones of the stack.
struct CoopItemNextHeld
{
	bool holds = false;
	bool other = false;      // with the merc it was put on, not the one it came from
	std::uint8_t place = 0;
	std::uint8_t count = 0;
};
constexpr std::uint32_t CoopItemHolds(const CoopItemNextHeld& next) noexcept
{
	return next.holds ? 4u | (next.other ? 8u : 0u) | (std::uint32_t{next.place} << 8) | (std::uint32_t{next.count} << 16) : 0u;
}
constexpr CoopItemNextHeld ReadCoopItemHolds(std::uint32_t detail) noexcept
{
	CoopItemNextHeld next;
	next.place = static_cast<std::uint8_t>(detail >> 8);
	next.count = static_cast<std::uint8_t>(detail >> 16);
	next.holds = (detail & 4u) != 0 && next.count != 0 && next.place < MaximumCoopItemPlaces;
	next.other = next.holds && (detail & 8u) != 0;
	return next;
}
}

#endif
