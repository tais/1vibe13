#ifndef MULTIPLAYER_COOP_BATTLE_MENUS_H
#define MULTIPLAYER_COOP_BATTLE_MENUS_H

#include "CoopBook.h"

#include <Engine/Adapters/JA2/TacticalEntity.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// The chapter BattleMenus of the shared book (CoopBook.h): what stock's menus in a
// loaded sector need to know about the merc they open for.
//
// Page 0 holds one row per merc the player commands: which entries stock's
// right-button menu greys, whether the merc stands where they could climb, and what
// each choice of the door menu costs. Page 1 holds the words stock shows with Alt over
// a person, for the one the player last pointed at.
//
// The two orders are that look (CoopPersonLookOrder) and an assignment given in the
// sector (CoopSectorAssignOrder), which stock's right button on a merc opens.
namespace CoopSession
{
inline constexpr std::uint8_t CoopBattleMenuMercsPage = 0;
inline constexpr std::uint8_t CoopBattleMenuPersonPage = 1;
inline constexpr std::uint16_t CoopPersonLookOrder = CoopBookOrderKind(CoopBookChapter::BattleMenus, 0);
inline constexpr std::uint16_t CoopSectorAssignOrder = CoopBookOrderKind(CoopBookChapter::BattleMenus, 1);
inline constexpr std::size_t MaximumCoopBattleMenuMercs = 64;
// Stock's text has room for 4096 characters; a gun with every attachment needs a few hundred.
inline constexpr std::size_t MaximumCoopPersonText = 2048;

// The entries of stock's right-button menu, in stock's icon order (WALK_ICON .. HAND_ICON).
enum class CoopBattleMenuEntry : std::uint8_t { Walk = 0, Sneak, Run, Crawl, Look, Action, Talk, Hand, Count };
constexpr std::uint8_t CoopBattleMenuBit(CoopBattleMenuEntry entry) noexcept
{
	return static_cast<std::uint8_t>(1u << static_cast<unsigned>(entry));
}

// Stock's HANDLE_DOOR_* codes go from 1 (open) to 9 (crowbar); the cost of 5 (lock) is
// always 0, for stock never offers it.
inline constexpr std::size_t CoopDoorChoices = 9;

struct CoopBattleMenuMerc
{
	TacticalEntityId merc{};
	std::uint8_t greyed = 0; // CoopBattleMenuBit
	bool climbUp = false, climbDown = false;
	std::array<std::int16_t, CoopDoorChoices> doorPoints{};

	bool isGreyed(CoopBattleMenuEntry entry) const noexcept { return (greyed & CoopBattleMenuBit(entry)) != 0; }
	// 0 for a code the menu does not have.
	std::int16_t doorCost(std::uint8_t code) const noexcept
	{
		return code == 0 || code > CoopDoorChoices ? std::int16_t{0} : doorPoints[code - 1u];
	}
	bool operator==(const CoopBattleMenuMerc& other) const noexcept
	{
		return merc == other.merc && greyed == other.greyed && climbUp == other.climbUp && climbDown == other.climbDown &&
			doorPoints == other.doorPoints;
	}
};

struct CoopPersonLook
{
	TacticalEntityId merc{}, person{};
	// Empty: stock shows nothing about this person.
	std::wstring text;
};

struct CoopSectorAssign
{
	TacticalEntityId merc{};
	// The kinds and parameters of the map's assignment order (DedicatedCoopAssignmentKind).
	std::uint8_t kind = 0, parameter = 0;
};

inline void WriteCoopBattleMenuActor(CoopBookWriter& page, const TacticalEntityId& actor)
{
	page.u16(actor.slot);
	page.u32(actor.incarnation);
}
inline TacticalEntityId ReadCoopBattleMenuActor(CoopBookReader& read) noexcept
{
	TacticalEntityId actor;
	actor.slot = read.u16();
	actor.incarnation = read.u32();
	return actor;
}

inline void WriteCoopBattleMenuMercs(CoopBookWriter& page, const std::vector<CoopBattleMenuMerc>& mercs)
{
	const std::size_t count = (std::min)(mercs.size(), MaximumCoopBattleMenuMercs);
	page.u16(static_cast<std::uint16_t>(count));
	for (std::size_t index = 0; index < count; ++index)
	{
		const CoopBattleMenuMerc& row = mercs[index];
		WriteCoopBattleMenuActor(page, row.merc);
		page.u8(row.greyed);
		page.flag(row.climbUp);
		page.flag(row.climbDown);
		for (const std::int16_t points : row.doorPoints) page.i16(points);
	}
}

// False, and `output` as it was, when the bytes are not such a page.
inline bool ReadCoopBattleMenuMercs(const std::vector<std::uint8_t>& bytes, std::vector<CoopBattleMenuMerc>& output)
{
	CoopBookReader read(bytes);
	const std::size_t count = read.count(6u + 1u + 2u + 2u * CoopDoorChoices);
	if (!read.ok() || count > MaximumCoopBattleMenuMercs) return false;
	std::vector<CoopBattleMenuMerc> mercs(count);
	for (CoopBattleMenuMerc& row : mercs)
	{
		row.merc = ReadCoopBattleMenuActor(read);
		row.greyed = read.u8();
		row.climbUp = read.flag();
		row.climbDown = read.flag();
		for (std::int16_t& points : row.doorPoints)
		{
			points = read.i16();
			if (points < 0) return false;
		}
		if (!row.merc.valid()) return false;
	}
	if (!read.done()) return false;
	output = std::move(mercs);
	return true;
}

inline void WriteCoopPersonLook(CoopBookWriter& page, const CoopPersonLook& look)
{
	WriteCoopBattleMenuActor(page, look.merc);
	WriteCoopBattleMenuActor(page, look.person);
	page.text(look.text.c_str(), MaximumCoopPersonText);
}
inline bool ReadCoopPersonLook(const std::vector<std::uint8_t>& bytes, CoopPersonLook& output)
{
	CoopBookReader read(bytes);
	CoopPersonLook look;
	look.merc = ReadCoopBattleMenuActor(read);
	look.person = ReadCoopBattleMenuActor(read);
	look.text = read.text(MaximumCoopPersonText);
	if (!read.done() || !look.merc.valid() || !look.person.valid()) return false;
	output = std::move(look);
	return true;
}

// The look order: who looks, and at whom.
inline void WriteCoopPersonLookOrder(CoopBookWriter& order, const TacticalEntityId& merc, const TacticalEntityId& person)
{
	WriteCoopBattleMenuActor(order, merc);
	WriteCoopBattleMenuActor(order, person);
}
inline bool ReadCoopPersonLookOrder(const std::vector<std::uint8_t>& bytes, TacticalEntityId& merc, TacticalEntityId& person) noexcept
{
	CoopBookReader read(bytes);
	const TacticalEntityId looker = ReadCoopBattleMenuActor(read), seen = ReadCoopBattleMenuActor(read);
	if (!read.done() || !looker.valid() || !seen.valid()) return false;
	merc = looker;
	person = seen;
	return true;
}

inline void WriteCoopSectorAssign(CoopBookWriter& order, const CoopSectorAssign& assign)
{
	WriteCoopBattleMenuActor(order, assign.merc);
	order.u8(assign.kind);
	order.u8(assign.parameter);
}
inline bool ReadCoopSectorAssign(const std::vector<std::uint8_t>& bytes, CoopSectorAssign& output) noexcept
{
	CoopBookReader read(bytes);
	CoopSectorAssign assign;
	assign.merc = ReadCoopBattleMenuActor(read);
	assign.kind = read.u8();
	assign.parameter = read.u8();
	if (!read.done() || !assign.merc.valid()) return false;
	output = assign;
	return true;
}
}

#endif
