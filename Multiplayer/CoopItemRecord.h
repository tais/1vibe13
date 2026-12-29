#ifndef MULTIPLAYER_COOP_ITEM_RECORD_H
#define MULTIPLAYER_COOP_ITEM_RECORD_H

#include "CoopBook.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

// One complete object of the game as it travels in the shared book: how many are in the
// stack, and for each of them its state, rounds, attachments and, for a pack, what is in
// its pockets. Any page that has to show an item uses it; it knows no game itself.
//
//   server:  CoopItem record = CaptureCoopItem(object);          (Ja2/CoopItemRecords.h)
//            WriteCoopItem(writer, record);
//   client:  CoopItem record; ReadCoopItem(reader, record);      (then ask reader.done())
//            BuildCoopItem(record, object, merc);                 a real OBJECTTYPE again
//
// Left out on purpose: whose bomb it is and a trap the merc has not found.
namespace CoopSession
{
struct CoopItem;

// How deep one thing lies in another: a pack, a gun in it, a launcher on that, its grenade.
inline constexpr unsigned MaximumCoopItemDepth = 5;
// Stock's MAX_ATTACHMENTS; empty places count, for their order says where each one sits.
inline constexpr std::size_t MaximumCoopItemAttachments = 32;
inline constexpr std::size_t MaximumCoopItemPockets = 32;
// Everything one object may carry, together: hostile bytes cannot make the client grow.
inline constexpr std::size_t MaximumCoopItemParts = 4096;

enum class CoopItemKind : std::uint8_t
{
	Plain = 0,  // status alone
	Gun = 1, Ammo = 2, Money = 3, Key = 4, Bomb = 5, Owner = 6, Pack = 7,
	Last = Pack
};

struct CoopItemPocket;

// One of the stack.
struct CoopItemUnit
{
	CoopItemKind kind = CoopItemKind::Plain;
	std::int16_t status = 0;                 // in per cent; for Ammo the rounds left
	// Gun
	std::uint8_t ammoType = 0, gunState = 0; // gunState: a round is in the chamber, and so on
	std::uint16_t rounds = 0, ammoItem = 0;
	std::int16_t ammoStatus = 0;
	// Money
	std::uint32_t amount = 0;
	// Key
	std::uint8_t key = 0;
	// Bomb
	std::int8_t detonator = 0, delay = 0;
	std::uint16_t bombItem = 0;
	std::uint8_t action = 0, tolerance = 0;
	// Owner
	std::uint16_t ownerProfile = 0;
	std::uint8_t ownerGroup = 0;
	// Pack: `active` when it is a pack with pockets of its own that are not on the merc.
	bool active = false, zipped = false;
	std::uint32_t packClass = 0;             // stock's lbeClass: vest, combat pack, backpack...
	std::vector<CoopItemPocket> pockets;     // only the filled ones
	std::uint8_t pocketCount = 0;            // and how many it has
	// Anything
	std::int8_t trap = 0;                    // only once the merc knows of it
	std::uint8_t used = 0, imprint = 0;
	float temperature = 0.0f;
	std::uint8_t direction = 0;
	std::uint32_t wires = 0;
	std::int8_t defuse = 0;
	std::int16_t repairThreshold = 0;
	std::uint64_t objectFlags = 0;
	std::vector<CoopItem> attachments;       // by place; an empty place has item 0
};

struct CoopItem
{
	std::uint16_t item = 0;                  // stock's item number; 0: nothing
	std::uint8_t flags = 0;                  // stock's OBJECT_... flags
	std::uint8_t mission = 0;
	// Too much for a page: the contents were left out, not lost.
	bool cut = false;
	std::vector<CoopItemUnit> units;         // one for each in the stack

	bool exists() const noexcept { return item != 0 && !units.empty(); }
	std::size_t count() const noexcept { return units.size(); }
};

struct CoopItemPocket
{
	std::uint8_t place = 0;
	CoopItem item;
};

namespace CoopItemDetail
{
enum : std::uint8_t
{
	Trap = 1, Wear = 2, Temperature = 4, Bomb = 8, Repair = 16, Flags = 32, Attachments = 64
};

inline std::uint32_t FloatBits(float value) noexcept
{
	std::uint32_t bits = 0;
	static_assert(sizeof(bits) == sizeof(value), "a float has 32 bits");
	std::memcpy(&bits, &value, sizeof(bits));
	return bits;
}
inline float BitsFloat(std::uint32_t bits) noexcept
{
	float value = 0;
	std::memcpy(&value, &bits, sizeof(value));
	// Not a number, or beyond anything the game counts.
	return value > -1.0e9f && value < 1.0e9f ? value : 0.0f;
}

inline void Write(CoopBookWriter& page, const CoopItem& item, unsigned depth);

inline void WriteUnit(CoopBookWriter& page, const CoopItemUnit& unit, bool cut, unsigned depth)
{
	const bool attached = !cut && depth + 1 < MaximumCoopItemDepth && !unit.attachments.empty();
	std::uint8_t extra = 0;
	if (unit.trap) extra |= Trap;
	if (unit.used || unit.imprint) extra |= Wear;
	if (FloatBits(unit.temperature)) extra |= Temperature;
	if (unit.direction || unit.wires || unit.defuse) extra |= Bomb;
	if (unit.repairThreshold) extra |= Repair;
	if (unit.objectFlags) extra |= Flags;
	if (attached) extra |= Attachments;
	page.u8(static_cast<std::uint8_t>(unit.kind));
	page.u8(extra);
	page.i16(unit.status);
	switch (unit.kind)
	{
		case CoopItemKind::Gun:
			page.u8(unit.ammoType); page.u8(unit.gunState); page.u16(unit.rounds); page.u16(unit.ammoItem); page.i16(unit.ammoStatus);
			break;
		case CoopItemKind::Money: page.u32(unit.amount); break;
		case CoopItemKind::Key: page.u8(unit.key); break;
		case CoopItemKind::Bomb:
			page.i8(unit.detonator); page.i8(unit.delay); page.u16(unit.bombItem); page.u8(unit.action); page.u8(unit.tolerance);
			break;
		case CoopItemKind::Owner: page.u16(unit.ownerProfile); page.u8(unit.ownerGroup); break;
		case CoopItemKind::Pack:
		{
			page.flag(unit.active); page.flag(unit.zipped); page.u32(unit.packClass);
			page.u8(unit.pocketCount);
			const std::size_t pockets = cut || depth + 1 >= MaximumCoopItemDepth ? 0 :
				(std::min)(unit.pockets.size(), MaximumCoopItemPockets);
			page.u8(static_cast<std::uint8_t>(pockets));
			for (std::size_t i = 0; i < pockets; ++i)
			{
				page.u8(unit.pockets[i].place);
				Write(page, unit.pockets[i].item, depth + 1);
			}
			break;
		}
		case CoopItemKind::Plain:
		case CoopItemKind::Ammo: break;
	}
	if (extra & Trap) page.i8(unit.trap);
	if (extra & Wear) { page.u8(unit.used); page.u8(unit.imprint); }
	if (extra & Temperature) page.u32(FloatBits(unit.temperature));
	if (extra & Bomb) { page.u8(unit.direction); page.u32(unit.wires); page.i8(unit.defuse); }
	if (extra & Repair) page.i16(unit.repairThreshold);
	if (extra & Flags) page.u64(unit.objectFlags);
	if (extra & Attachments)
	{
		const std::size_t attachments = (std::min)(unit.attachments.size(), MaximumCoopItemAttachments);
		page.u8(static_cast<std::uint8_t>(attachments));
		for (std::size_t i = 0; i < attachments; ++i) Write(page, unit.attachments[i], depth + 1);
	}
}

inline void Write(CoopBookWriter& page, const CoopItem& item, unsigned depth)
{
	if (!item.exists() || item.units.size() > 255) { page.u16(0); return; }
	page.u16(item.item);
	page.u8(item.flags);
	page.u8(item.mission);
	page.flag(item.cut);
	page.u8(static_cast<std::uint8_t>(item.units.size()));
	for (const CoopItemUnit& unit : item.units) WriteUnit(page, unit, item.cut, depth);
}

inline bool Read(CoopBookReader& page, CoopItem& item, unsigned depth, std::size_t& parts);

inline bool ReadUnit(CoopBookReader& page, CoopItemUnit& unit, unsigned depth, std::size_t& parts)
{
	const std::uint8_t kind = page.u8(), extra = page.u8();
	if (kind > static_cast<std::uint8_t>(CoopItemKind::Last) || (extra & 128)) return false;
	unit.kind = static_cast<CoopItemKind>(kind);
	unit.status = page.i16();
	switch (unit.kind)
	{
		case CoopItemKind::Gun:
			unit.ammoType = page.u8(); unit.gunState = page.u8(); unit.rounds = page.u16(); unit.ammoItem = page.u16();
			unit.ammoStatus = page.i16();
			break;
		case CoopItemKind::Money: unit.amount = page.u32(); break;
		case CoopItemKind::Key: unit.key = page.u8(); break;
		case CoopItemKind::Bomb:
			unit.detonator = page.i8(); unit.delay = page.i8(); unit.bombItem = page.u16(); unit.action = page.u8();
			unit.tolerance = page.u8();
			break;
		case CoopItemKind::Owner: unit.ownerProfile = page.u16(); unit.ownerGroup = page.u8(); break;
		case CoopItemKind::Pack:
		{
			unit.active = page.flag(); unit.zipped = page.flag(); unit.packClass = page.u32();
			unit.pocketCount = page.u8();
			const std::size_t pockets = page.u8();
			if (unit.pocketCount > MaximumCoopItemPockets || pockets > unit.pocketCount ||
				(pockets && depth + 1 >= MaximumCoopItemDepth)) return false;
			for (std::size_t i = 0; i < pockets; ++i)
			{
				CoopItemPocket pocket;
				pocket.place = page.u8();
				if (pocket.place >= unit.pocketCount || (i && pocket.place <= unit.pockets.back().place) ||
					!Read(page, pocket.item, depth + 1, parts) || !pocket.item.exists()) return false;
				unit.pockets.push_back(std::move(pocket));
			}
			break;
		}
		case CoopItemKind::Plain:
		case CoopItemKind::Ammo: break;
	}
	if (extra & Trap) unit.trap = page.i8();
	if (extra & Wear) { unit.used = page.u8(); unit.imprint = page.u8(); }
	if (extra & Temperature) unit.temperature = BitsFloat(page.u32());
	if (extra & Bomb) { unit.direction = page.u8(); unit.wires = page.u32(); unit.defuse = page.i8(); }
	if (extra & Repair) unit.repairThreshold = page.i16();
	if (extra & Flags) unit.objectFlags = page.u64();
	if (extra & Attachments)
	{
		const std::size_t attachments = page.u8();
		if (!attachments || attachments > MaximumCoopItemAttachments || depth + 1 >= MaximumCoopItemDepth) return false;
		unit.attachments.resize(attachments);
		for (CoopItem& attachment : unit.attachments)
			if (!Read(page, attachment, depth + 1, parts)) return false;
	}
	return page.ok();
}

inline bool Read(CoopBookReader& page, CoopItem& item, unsigned depth, std::size_t& parts)
{
	item = {};
	item.item = page.u16();
	if (!item.item) return page.ok();
	item.flags = page.u8();
	item.mission = page.u8();
	item.cut = page.flag();
	const std::size_t units = page.u8();
	if (!page.ok() || !units || (parts += units) > MaximumCoopItemParts) return false;
	for (std::size_t i = 0; i < units; ++i)
	{
		CoopItemUnit unit;
		if (!ReadUnit(page, unit, depth, parts)) return false;
		item.units.push_back(std::move(unit));
	}
	return page.ok();
}
}

inline void WriteCoopItem(CoopBookWriter& page, const CoopItem& item) { CoopItemDetail::Write(page, item, 0); }

// False: these bytes are no item, and the whole page is worth nothing.
inline bool ReadCoopItem(CoopBookReader& page, CoopItem& item)
{
	std::size_t parts = 0;
	return CoopItemDetail::Read(page, item, 0, parts);
}

// Nothing a player could see differs.
inline bool SameCoopItem(const CoopItem& left, const CoopItem& right)
{
	CoopBookWriter first, second;
	WriteCoopItem(first, left);
	WriteCoopItem(second, right);
	return first.bytes() == second.bytes();
}
}

#endif
