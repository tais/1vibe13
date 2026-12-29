#ifndef JA2_ENGINE_ADAPTER_ITEM_BOX_ORDER_H
#define JA2_ENGINE_ADAPTER_ITEM_BOX_ORDER_H

#include <array>
#include <cstddef>
#include <cstdint>

// What a player does in stock's item description box, or on the key ring, as one order
// (Interface Items.cpp). It names what the player saw, never what comes out: the server
// looks again, does it with stock's own functions, and the box follows the next record.
//
// The same order goes in a battle as a tactical intent, and from the map or a shop in a
// page of the book: EncodeItemBoxOrder and DecodeItemBoxOrder are its bytes in both.
// What stock asks first (a permanent attachment, a whole stack to change, the timer of a
// bomb) the client asks, and the order is the answer.
enum class ItemBoxAct : std::uint8_t
{
	None = 0,
	Attach = 1,        // one held object into the place `place` of the item, or the two become one
	Detach = 2,        // what is in `place` comes off
	Ammunition = 3,    // the ammunition button: the magazine out, a fitting held one in
	Transform = 4,     // entry `choice` of the changes this item can make
	SplitCrate = 5,    // an ammunition crate into magazines for the merc's pockets
	Arm = 6,           // a bomb with the button `choice` of stock's timer or frequency box
	Disarm = 7,
	SetOff = 8,        // a grenade, in the merc's own pocket
	GrenadeMode = 9,   // `choice` 1: it waits before it goes off, 0: on impact
	KeysOff = 10,      // off the place `place` of the ring: `choice` 1 one key, 2 all there
	KeysOn = 11,       // the held keys onto that place
	Merge = 12         // stock's question over a body slot: the held object and the item in it
};

inline constexpr std::uint8_t NoItemBoxSlot = 255;
inline constexpr std::uint8_t NoItemBoxPlace = 255;
inline constexpr std::uint8_t AnyItemBoxObject = 255;
inline constexpr std::uint8_t MaximumItemBoxSlots = 55;       // NUM_INV_SLOTS
inline constexpr std::uint8_t MaximumItemBoxPlaces = 32;      // MAX_ATTACHMENTS
inline constexpr std::uint8_t MaximumItemBoxKeyPlaces = 64;   // what a merc's sheet shows
inline constexpr std::uint8_t MaximumItemBoxAnswer = 16;      // stock's box of sixteen buttons

struct ItemBoxOrder
{
	ItemBoxAct act = ItemBoxAct::None;
	// The merc's slot with the item, and which object of the stack there.
	std::uint8_t slot = NoItemBoxSlot;
	std::uint8_t object = 0;
	// The attachment whose own box is open (a right-click on it), by its place.
	std::uint8_t inside = NoItemBoxPlace;
	std::uint8_t place = NoItemBoxPlace;
	// What hangs on the cursor: a slot of the same merc, and which object of its stack.
	std::uint8_t heldSlot = NoItemBoxSlot;
	std::uint8_t heldObject = AnyItemBoxObject;
	std::uint8_t choice = 0;
	// The item in the box. For the key ring: the key (its ID and one, so never 0).
	std::uint16_t item = 0;
	// Attach and Detach: what was in the place, 0 nothing. Transform: what comes out first.
	// Ammunition: the rounds that were in. KeysOn: the key that was in the place, as `item`.
	std::uint16_t there = 0;
};

constexpr bool operator==(const ItemBoxOrder& left, const ItemBoxOrder& right) noexcept
{
	return left.act == right.act && left.slot == right.slot && left.object == right.object &&
		left.inside == right.inside && left.place == right.place && left.heldSlot == right.heldSlot &&
		left.heldObject == right.heldObject && left.choice == right.choice && left.item == right.item &&
		left.there == right.there;
}
constexpr bool operator!=(const ItemBoxOrder& left, const ItemBoxOrder& right) noexcept { return !(left == right); }

constexpr bool IsItemBoxKeyAct(ItemBoxAct act) noexcept { return act == ItemBoxAct::KeysOff || act == ItemBoxAct::KeysOn; }

constexpr bool IsStructurallyValidItemBoxOrder(const ItemBoxOrder& order) noexcept
{
	const bool held = order.heldSlot != NoItemBoxSlot;
	if (order.item == 0 || (held && order.heldSlot >= MaximumItemBoxSlots) ||
		(!held && order.heldObject != AnyItemBoxObject)) return false;
	if (IsItemBoxKeyAct(order.act))
		return order.slot == NoItemBoxSlot && order.object == 0 && order.inside == NoItemBoxPlace &&
			order.place < MaximumItemBoxKeyPlaces && order.item <= 255 && order.there <= 255 &&
			(order.act == ItemBoxAct::KeysOn ? held && order.choice == 0
				: !held && order.there == 0 && (order.choice == 1 || order.choice == 2));
	if (order.slot >= MaximumItemBoxSlots || order.object == AnyItemBoxObject || (held && order.heldSlot == order.slot) ||
		// An attachment's own box shows the first object of the stack only.
		(order.inside != NoItemBoxPlace && (order.inside >= MaximumItemBoxPlaces || order.object != 0))) return false;
	const bool whole = order.inside == NoItemBoxPlace, placeless = order.place == NoItemBoxPlace;
	switch (order.act)
	{
		// Stock takes no click on the places of an attachment's own box.
		case ItemBoxAct::Attach: return whole && order.place < MaximumItemBoxPlaces && held && order.choice <= 1;
		case ItemBoxAct::Merge: return whole && placeless && held && order.choice == 0 && order.there == 0;
		case ItemBoxAct::Detach: return whole && order.place < MaximumItemBoxPlaces && !held && order.choice == 0 && order.there != 0;
		case ItemBoxAct::Ammunition: return placeless && order.choice == 0;
		case ItemBoxAct::Transform: return placeless && !held && order.there != 0;
		case ItemBoxAct::SplitCrate: return whole && placeless && !held && order.choice == 0 && order.there == 0;
		case ItemBoxAct::Disarm:
		case ItemBoxAct::SetOff: return placeless && !held && order.choice == 0 && order.there == 0;
		case ItemBoxAct::Arm:
			return placeless && !held && order.choice != 0 && order.choice <= MaximumItemBoxAnswer && order.there == 0;
		case ItemBoxAct::GrenadeMode: return placeless && !held && order.choice <= 1 && order.there == 0;
		default: return false;
	}
}

inline constexpr std::size_t ItemBoxOrderBytes = 12;

constexpr std::array<std::uint8_t, ItemBoxOrderBytes> EncodeItemBoxOrder(const ItemBoxOrder& order) noexcept
{
	return {static_cast<std::uint8_t>(order.act), order.slot, order.object, order.inside, order.place, order.heldSlot,
		order.heldObject, order.choice, static_cast<std::uint8_t>(order.item & 0xff),
		static_cast<std::uint8_t>(order.item >> 8), static_cast<std::uint8_t>(order.there & 0xff),
		static_cast<std::uint8_t>(order.there >> 8)};
}

// False, and the order is as it was, for bytes no client writes.
constexpr bool DecodeItemBoxOrder(const std::array<std::uint8_t, ItemBoxOrderBytes>& bytes, ItemBoxOrder& order) noexcept
{
	ItemBoxOrder read;
	read.act = static_cast<ItemBoxAct>(bytes[0]);
	read.slot = bytes[1];
	read.object = bytes[2];
	read.inside = bytes[3];
	read.place = bytes[4];
	read.heldSlot = bytes[5];
	read.heldObject = bytes[6];
	read.choice = bytes[7];
	read.item = static_cast<std::uint16_t>(bytes[8] | bytes[9] << 8);
	read.there = static_cast<std::uint16_t>(bytes[10] | bytes[11] << 8);
	if (!IsStructurallyValidItemBoxOrder(read)) return false;
	order = read;
	return true;
}

#endif
