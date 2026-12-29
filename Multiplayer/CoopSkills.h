#ifndef MULTIPLAYER_COOP_SKILLS_H
#define MULTIPLAYER_COOP_SKILLS_H

#include "CoopBook.h"

#include <Engine/Adapters/JA2/TacticalEntity.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// The shared book's chapter Skills: stock's skills menu, the coloured tiles of its cover
// menu, the plan of what is to be built, the key for what is just ahead of a merc, and
// what goes into the robot.
//
// Page 0: what the menu this player opened last may offer. Page 1: the tiles of the
// display they switched on.
//
// Orders: open the menu for a merc and a tile, use a skill, switch a display, change the
// plan, act on what is ahead, and give or take something of the robot's.
namespace CoopSession
{
namespace CoopSkillPage
{
inline constexpr std::uint8_t Menu = 0;
inline constexpr std::uint8_t Display = 1;
}
namespace CoopSkillOrder
{
inline constexpr std::uint16_t Look = CoopBookOrderKind(CoopBookChapter::Skills, 0);
inline constexpr std::uint16_t Use = CoopBookOrderKind(CoopBookChapter::Skills, 1);
inline constexpr std::uint16_t Display = CoopBookOrderKind(CoopBookChapter::Skills, 2);
inline constexpr std::uint16_t Plan = CoopBookOrderKind(CoopBookChapter::Skills, 3);
inline constexpr std::uint16_t Ahead = CoopBookOrderKind(CoopBookChapter::Skills, 4);
inline constexpr std::uint16_t Robot = CoopBookOrderKind(CoopBookChapter::Skills, 5);
}

// In the detail of a refusal: stock wrote its reason in the message lines already, which
// both players have.
inline constexpr std::uint32_t CoopSkillSaidIt = 1;
// The robot takes no such thing: stock then says which ammunition its gun needs
// (IsValidAmmoToReloadRobot), which the client knows itself.
inline constexpr std::uint32_t CoopSkillRobotNeedsAmmunition = 2;

inline constexpr std::size_t MaximumCoopSkillSectors = 4;    // the neighbours of a sector
inline constexpr std::size_t MaximumCoopSkillDrags = 40;
inline constexpr std::size_t MaximumCoopSkillApproaches = 4;
inline constexpr std::size_t MaximumCoopSkillName = 64;
inline constexpr std::size_t MaximumCoopDisplayRows = 5000;
inline constexpr std::uint8_t CoopDisplayColours = 5;        // SPECIALTILE_COVER_1 to _5
inline constexpr std::uint8_t MaximumCoopDisplayAim = 8;     // the most any shot is aimed

// Stock's skills, by its own numbers (SKILLS_* in TacticalActorSkills.h).
enum class CoopSkill : std::uint8_t
{
	Artillery = 0, Jam, ScanForJam, Listen, Reinforcements, RadioOff, RadioTurncoats,
	Hide, GatherIntel, Recruit, ActivateTurncoat, ActivateTurncoats,
	Disguise, RemoveDisguise, TestDisguise, RemoveClothes,
	Spotter, Focus, Drag, FillCanteens,
	Count
};
constexpr std::uint32_t CoopSkillBit(CoopSkill skill) noexcept
{
	return std::uint32_t{1} << static_cast<unsigned>(skill);
}

// The menu's first box, in its order.
enum class CoopSkillList : std::uint8_t { Radio = 0, Spy, Disguise, Various, Bandage, Count };
constexpr CoopSkill FirstOfCoopSkillList(CoopSkillList list) noexcept
{
	return list == CoopSkillList::Radio ? CoopSkill::Artillery : list == CoopSkillList::Spy ? CoopSkill::Hide :
		list == CoopSkillList::Disguise ? CoopSkill::Disguise : list == CoopSkillList::Various ? CoopSkill::Spotter :
		CoopSkill::Count;
}
constexpr CoopSkill EndOfCoopSkillList(CoopSkillList list) noexcept
{
	return list == CoopSkillList::Radio ? CoopSkill::Hide : list == CoopSkillList::Spy ? CoopSkill::Disguise :
		list == CoopSkillList::Disguise ? CoopSkill::Spotter : CoopSkill::Count;
}

inline void WriteCoopSkillMerc(CoopBookWriter& to, const TacticalEntityId& merc)
{
	to.u16(merc.slot);
	to.u32(merc.incarnation);
}
inline TacticalEntityId ReadCoopSkillMerc(CoopBookReader& from) noexcept
{
	TacticalEntityId merc;
	merc.slot = from.u16();
	merc.incarnation = from.u32();
	return merc;
}

// Who opens the menu, and over which tile: the skills that aim at something aim there.
struct CoopSkillLook
{
	TacticalEntityId merc;
	std::int32_t tile = -1;
	std::uint8_t level = 0;
};
inline void WriteCoopSkillLook(CoopBookWriter& to, const CoopSkillLook& look)
{
	WriteCoopSkillMerc(to, look.merc);
	to.i32(look.tile);
	to.u8(look.level);
}
inline bool ReadCoopSkillLookFields(CoopBookReader& from, CoopSkillLook& look) noexcept
{
	look.merc = ReadCoopSkillMerc(from);
	look.tile = from.i32();
	look.level = from.u8();
	return from.ok() && look.merc.valid() && look.tile >= 0 && look.level <= 1;
}
inline bool ReadCoopSkillLook(const std::vector<std::uint8_t>& bytes, CoopSkillLook& output)
{
	CoopBookReader from(bytes);
	CoopSkillLook look;
	if (!ReadCoopSkillLookFields(from, look) || !from.done()) return false;
	output = look;
	return true;
}

struct CoopSkillArtillery
{
	std::uint8_t x = 0, y = 0;
	bool militia = false, mercs = false; // who there has mortars and shells
};
struct CoopSkillReinforcement
{
	std::uint8_t x = 0, y = 0;
	bool may = false;
	std::uint8_t militia = 0;
};
enum class CoopDragKind : std::uint8_t { None = 0, Person = 1, Corpse = 2, Structure = 3 };
struct CoopSkillDrag
{
	CoopDragKind kind = CoopDragKind::Person;
	std::int32_t what = 0;       // the person's place in the roster, the corpse's number, the tile
	std::uint8_t direction = 0;  // of a structure
	std::wstring name;           // of a person or a corpse; a structure has one in each language
	std::uint16_t structure = 0; // its line in stock's table of what can be moved
};
struct CoopSkillApproach
{
	std::uint8_t approach = 0; // 1 talk, 2 charm, 3 money, 4 intel
	std::uint16_t price = 0;
	std::uint8_t chance = 0;
};

constexpr bool ValidCoopSkillSector(std::uint8_t x, std::uint8_t y) noexcept
{
	return x >= 1 && x <= 16 && y >= 1 && y <= 16;
}

// Page 0. The number goes up with every look, so an answer finds its own menu.
struct CoopSkillMenu
{
	std::uint32_t number = 0;
	CoopSkillLook look;
	std::uint8_t lists = 0;   // a bit for each line of the first box that is not grey
	std::uint32_t skills = 0; // a bit for each skill the merc may use there now
	std::vector<CoopSkillArtillery> artillery;
	std::vector<CoopSkillReinforcement> reinforcements;
	std::vector<CoopSkillDrag> drags;
	std::vector<CoopSkillApproach> approaches;

	bool may(CoopSkill skill) const noexcept { return skill < CoopSkill::Count && (skills & CoopSkillBit(skill)) != 0; }
	bool may(CoopSkillList list) const noexcept
	{
		return list < CoopSkillList::Count && ((lists >> static_cast<unsigned>(list)) & 1u) != 0;
	}
};
inline void WriteCoopSkillMenu(CoopBookWriter& to, const CoopSkillMenu& menu)
{
	const auto count = [&](std::size_t rows, std::size_t most) {
		rows = (std::min)(rows, most);
		to.u16(static_cast<std::uint16_t>(rows));
		return rows;
	};
	to.u32(menu.number);
	WriteCoopSkillLook(to, menu.look);
	to.u8(menu.lists);
	to.u32(menu.skills);
	std::size_t rows = count(menu.artillery.size(), MaximumCoopSkillSectors);
	for (std::size_t i = 0; i < rows; ++i)
	{
		const CoopSkillArtillery& row = menu.artillery[i];
		to.u8(row.x); to.u8(row.y); to.flag(row.militia); to.flag(row.mercs);
	}
	rows = count(menu.reinforcements.size(), MaximumCoopSkillSectors);
	for (std::size_t i = 0; i < rows; ++i)
	{
		const CoopSkillReinforcement& row = menu.reinforcements[i];
		to.u8(row.x); to.u8(row.y); to.flag(row.may); to.u8(row.militia);
	}
	rows = count(menu.drags.size(), MaximumCoopSkillDrags);
	for (std::size_t i = 0; i < rows; ++i)
	{
		const CoopSkillDrag& row = menu.drags[i];
		to.u8(static_cast<std::uint8_t>(row.kind));
		to.i32(row.what);
		to.u8(row.direction);
		to.u16(row.structure);
		to.text(row.name.c_str(), MaximumCoopSkillName);
	}
	rows = count(menu.approaches.size(), MaximumCoopSkillApproaches);
	for (std::size_t i = 0; i < rows; ++i)
	{
		const CoopSkillApproach& row = menu.approaches[i];
		to.u8(row.approach); to.u16(row.price); to.u8(row.chance);
	}
}
inline bool ReadCoopSkillMenu(const std::vector<std::uint8_t>& bytes, CoopSkillMenu& output)
{
	CoopBookReader from(bytes);
	CoopSkillMenu menu;
	menu.number = from.u32();
	if (!ReadCoopSkillLookFields(from, menu.look) || !menu.number) return false;
	menu.lists = from.u8();
	menu.skills = from.u32();
	if (menu.lists >> static_cast<unsigned>(CoopSkillList::Count) || menu.skills >> static_cast<unsigned>(CoopSkill::Count))
		return false;
	std::size_t rows = from.count(4);
	if (rows > MaximumCoopSkillSectors) return false;
	for (std::size_t i = 0; i < rows; ++i)
	{
		CoopSkillArtillery row;
		row.x = from.u8(); row.y = from.u8(); row.militia = from.flag(); row.mercs = from.flag();
		if (!ValidCoopSkillSector(row.x, row.y)) return false;
		menu.artillery.push_back(row);
	}
	rows = from.count(4);
	if (rows > MaximumCoopSkillSectors) return false;
	for (std::size_t i = 0; i < rows; ++i)
	{
		CoopSkillReinforcement row;
		row.x = from.u8(); row.y = from.u8(); row.may = from.flag(); row.militia = from.u8();
		if (!ValidCoopSkillSector(row.x, row.y)) return false;
		menu.reinforcements.push_back(row);
	}
	rows = from.count(10);
	if (rows > MaximumCoopSkillDrags) return false;
	for (std::size_t i = 0; i < rows; ++i)
	{
		CoopSkillDrag row;
		const std::uint8_t kind = from.u8();
		row.kind = static_cast<CoopDragKind>(kind);
		row.what = from.i32();
		row.direction = from.u8();
		row.structure = from.u16();
		row.name = from.text(MaximumCoopSkillName);
		if (!kind || kind > static_cast<std::uint8_t>(CoopDragKind::Structure) || row.what < 0 || row.direction > 7) return false;
		menu.drags.push_back(std::move(row));
	}
	rows = from.count(4);
	if (rows > MaximumCoopSkillApproaches) return false;
	for (std::size_t i = 0; i < rows; ++i)
	{
		CoopSkillApproach row;
		row.approach = from.u8(); row.price = from.u16(); row.chance = from.u8();
		if (row.approach < 1 || row.approach > MaximumCoopSkillApproaches || row.chance > 100) return false;
		menu.approaches.push_back(row);
	}
	if (!from.done()) return false;
	output = std::move(menu);
	return true;
}

// One skill, with what the menu's last boxes asked: nothing is asked again later.
struct CoopSkillUse
{
	CoopSkillLook look;
	CoopSkill skill = CoopSkill::Count;
	// Artillery and reinforcements: where from. Else 0.
	std::uint8_t x = 0, y = 0;
	// Artillery: 1 = the militia there, 0 = the mercs. Reinforcements: how many come.
	// Recruit: the approach. Else 0.
	std::uint8_t number = 0;
	// Drag only.
	CoopDragKind drag = CoopDragKind::None;
	std::int32_t what = 0;
};
inline bool ValidCoopSkillUse(const CoopSkillUse& use) noexcept
{
	if (!use.look.merc.valid() || use.look.tile < 0 || use.look.level > 1 || use.skill >= CoopSkill::Count) return false;
	const bool sector = use.skill == CoopSkill::Artillery || use.skill == CoopSkill::Reinforcements;
	if (sector ? !ValidCoopSkillSector(use.x, use.y) : (use.x || use.y)) return false;
	const bool numberFits = use.skill == CoopSkill::Artillery ? use.number <= 1 :
		use.skill == CoopSkill::Reinforcements ? use.number >= 1 :
		use.skill == CoopSkill::Recruit ? use.number >= 1 && use.number <= MaximumCoopSkillApproaches : use.number == 0;
	if (!numberFits) return false;
	return use.skill == CoopSkill::Drag
		? use.drag > CoopDragKind::None && use.drag <= CoopDragKind::Structure && use.what >= 0
		: use.drag == CoopDragKind::None && use.what == 0;
}
inline void WriteCoopSkillUse(CoopBookWriter& to, const CoopSkillUse& use)
{
	WriteCoopSkillLook(to, use.look);
	to.u8(static_cast<std::uint8_t>(use.skill));
	to.u8(use.x); to.u8(use.y); to.u8(use.number);
	to.u8(static_cast<std::uint8_t>(use.drag));
	to.i32(use.what);
}
inline bool ReadCoopSkillUse(const std::vector<std::uint8_t>& bytes, CoopSkillUse& output)
{
	CoopBookReader from(bytes);
	CoopSkillUse use;
	if (!ReadCoopSkillLookFields(from, use.look)) return false;
	use.skill = static_cast<CoopSkill>(from.u8());
	use.x = from.u8(); use.y = from.u8(); use.number = from.u8();
	use.drag = static_cast<CoopDragKind>(from.u8());
	use.what = from.i32();
	if (!from.done() || !ValidCoopSkillUse(use)) return false;
	output = use;
	return true;
}

// The displays of stock's cover menu that the server can answer.
enum class CoopDisplay : std::uint8_t
{
	Off = 0, EnemyView, MercView, Detector, Network, Colouring, NetA, NetB, NetC, NetD, Tracker, Plan, Shots,
	Count
};
struct CoopDisplayOrder
{
	CoopDisplay display = CoopDisplay::Off;
	TacticalEntityId merc; // whose eyes, nose, detector or gun; none for Off
	std::uint8_t aim = 0;  // Shots: how long the player lets them aim
};
inline void WriteCoopDisplayOrder(CoopBookWriter& to, const CoopDisplayOrder& order)
{
	to.u8(static_cast<std::uint8_t>(order.display));
	WriteCoopSkillMerc(to, order.merc);
	to.u8(order.aim);
}
inline bool ReadCoopDisplayFields(CoopBookReader& from, CoopDisplayOrder& order) noexcept
{
	order.display = static_cast<CoopDisplay>(from.u8());
	order.merc = ReadCoopSkillMerc(from);
	order.aim = from.u8();
	return from.ok() && order.display < CoopDisplay::Count && (order.display == CoopDisplay::Off || order.merc.valid()) &&
		order.aim <= (order.display == CoopDisplay::Shots ? MaximumCoopDisplayAim : 0);
}
inline bool ReadCoopDisplayOrder(const std::vector<std::uint8_t>& bytes, CoopDisplayOrder& output)
{
	CoopBookReader from(bytes);
	CoopDisplayOrder order;
	if (!ReadCoopDisplayFields(from, order) || !from.done()) return false;
	output = order;
	return true;
}

struct CoopDisplayTile
{
	std::int32_t tile = 0;
	std::uint8_t colour = 0; // 1 to CoopDisplayColours
	bool roof = false;

	friend bool operator==(const CoopDisplayTile& a, const CoopDisplayTile& b) noexcept
	{
		return a.tile == b.tile && a.colour == b.colour && a.roof == b.roof;
	}
};
// Page 1. Neighbours of one colour go together in one row, so a whole screen stays small.
struct CoopDisplayPage
{
	CoopDisplayOrder shown;
	std::vector<CoopDisplayTile> tiles; // by tile, the ground before the roof
};
inline void WriteCoopDisplayPage(CoopBookWriter& to, const CoopDisplayPage& page)
{
	std::vector<CoopDisplayTile> tiles = page.tiles;
	std::sort(tiles.begin(), tiles.end(), [](const CoopDisplayTile& a, const CoopDisplayTile& b) {
		return a.roof != b.roof ? b.roof : a.tile < b.tile;
	});
	struct Row { CoopDisplayTile first; std::uint8_t more = 0; };
	std::vector<Row> rows;
	for (const CoopDisplayTile& tile : tiles)
	{
		if (!rows.empty())
		{
			Row& last = rows.back();
			if (last.first.roof == tile.roof && last.first.colour == tile.colour && last.more < 255 &&
				last.first.tile + last.more + 1 == tile.tile) { ++last.more; continue; }
		}
		if (rows.size() == MaximumCoopDisplayRows) break;
		rows.push_back({tile, 0});
	}
	WriteCoopDisplayOrder(to, page.shown);
	to.u16(static_cast<std::uint16_t>(rows.size()));
	for (const Row& row : rows)
	{
		to.i32(row.first.tile);
		to.u8(static_cast<std::uint8_t>(row.first.colour | (row.first.roof ? 0x80u : 0u)));
		to.u8(row.more);
	}
}
inline bool ReadCoopDisplayPage(const std::vector<std::uint8_t>& bytes, CoopDisplayPage& output)
{
	CoopBookReader from(bytes);
	CoopDisplayPage page;
	if (!ReadCoopDisplayFields(from, page.shown)) return false;
	const std::size_t rows = from.count(6);
	if (rows > MaximumCoopDisplayRows) return false;
	for (std::size_t i = 0; i < rows; ++i)
	{
		CoopDisplayTile tile;
		tile.tile = from.i32();
		const std::uint8_t look = from.u8(), more = from.u8();
		tile.colour = look & 0x7Fu;
		tile.roof = (look & 0x80u) != 0;
		if (tile.tile < 0 || tile.tile > 0x7FFFFF00 || !tile.colour || tile.colour > CoopDisplayColours) return false;
		for (unsigned next = 0; next <= more; ++next, ++tile.tile) page.tiles.push_back(tile);
	}
	if (!from.done()) return false;
	output = std::move(page);
	return true;
}

// One tile of the sector's building plan. Pressed again on the same tile it is taken out.
struct CoopPlanOrder
{
	TacticalEntityId merc;
	std::int32_t tile = -1;
	std::uint8_t level = 0;
	bool build = false;          // or tear down what stands there
	std::uint16_t structure = 0; // the line in stock's table of what can be built
	std::uint8_t index = 0;      // and which picture of it
};
inline void WriteCoopPlanOrder(CoopBookWriter& to, const CoopPlanOrder& order)
{
	WriteCoopSkillLook(to, {order.merc, order.tile, order.level});
	to.flag(order.build);
	to.u16(order.structure);
	to.u8(order.index);
}
inline bool ReadCoopPlanOrder(const std::vector<std::uint8_t>& bytes, CoopPlanOrder& output)
{
	CoopBookReader from(bytes);
	CoopSkillLook look;
	CoopPlanOrder order;
	if (!ReadCoopSkillLookFields(from, look)) return false;
	order.merc = look.merc;
	order.tile = look.tile;
	order.level = look.level;
	order.build = from.flag();
	order.structure = from.u16();
	order.index = from.u8();
	if (!from.done() || (!order.build && (order.structure || order.index))) return false;
	output = order;
	return true;
}

inline void WriteCoopAheadOrder(CoopBookWriter& to, const TacticalEntityId& merc) { WriteCoopSkillMerc(to, merc); }
inline bool ReadCoopAheadOrder(const std::vector<std::uint8_t>& bytes, TacticalEntityId& output)
{
	CoopBookReader from(bytes);
	const TacticalEntityId merc = ReadCoopSkillMerc(from);
	if (!from.done() || !merc.valid()) return false;
	output = merc;
	return true;
}

// Something from a merc's own pocket for the robot beside them: it goes into the slot of
// the robot it is made for. Ammunition for its gun has an order of its own (ReloadRobot).
struct CoopRobotOrder
{
	TacticalEntityId merc, robot;
	std::uint8_t pocket = 0;
	std::uint16_t item = 0; // what the player saw in it
};
inline void WriteCoopRobotOrder(CoopBookWriter& to, const CoopRobotOrder& order)
{
	WriteCoopSkillMerc(to, order.merc);
	WriteCoopSkillMerc(to, order.robot);
	to.u8(order.pocket);
	to.u16(order.item);
}
inline bool ReadCoopRobotOrder(const std::vector<std::uint8_t>& bytes, CoopRobotOrder& output)
{
	CoopBookReader from(bytes);
	CoopRobotOrder order;
	order.merc = ReadCoopSkillMerc(from);
	order.robot = ReadCoopSkillMerc(from);
	order.pocket = from.u8();
	order.item = from.u16();
	if (!from.done() || !order.merc.valid() || !order.robot.valid() || order.merc == order.robot || !order.item) return false;
	output = order;
	return true;
}
}

#endif
