#ifndef MULTIPLAYER_COOP_BATTLE_VIEW_H
#define MULTIPLAYER_COOP_BATTLE_VIEW_H

#include "CoopBook.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// The chapter BattleView of the shared book: what stock draws around people and under the
// mouse, and the tactical snapshot does not carry.
//
// Pages 0 to 3: the people the player's side sees, for the label over a head, the colour
// of an enemy, and the clothes and gear on a body. They change rarely.
// Page 8: the path and the refusals behind this player's last answered preview, so that
// the cursor and the footprints always belong to the price beside them.
namespace CoopSession
{
inline constexpr unsigned CoopBattlePeoplePages = 4;
inline constexpr std::size_t MaximumCoopBattlePeoplePerPage = 128;
inline constexpr std::uint8_t CoopBattlePointerPage = 8;
inline constexpr std::size_t MaximumCoopBattleRoles = 8;
inline constexpr std::size_t MaximumCoopBattleGear = 28;
inline constexpr std::size_t MaximumCoopBattleSteps = 256;
// Own people whose sight a page can name: stock's whole player team and its vehicles.
inline constexpr unsigned CoopBattleWatchers = 256;

enum CoopBattlePersonFlag : std::uint16_t
{
	// Stock's bNeutral: no enemy of the player.
	CoopBattleNeutral = 1u << 0,
	// Frozen by a cryo grenade: stock draws them white.
	CoopBattleFrozen = 1u << 1,
	// The one enemy the computer moves now (SOLDIER_UNDERAICONTROL).
	CoopBattleUnderAi = 1u << 2,
	// A disguise, for the colour of an own merc's name.
	CoopBattleCovertCivilian = 1u << 3,
	CoopBattleCovertSoldier = 1u << 4,
	// PROFILE_MISC_FLAG_RECRUITED and _EPCACTIVE: bars instead of a health word.
	CoopBattleRecruited = 1u << 5,
	CoopBattleEscorted = 1u << 6,
	CoopBattleEveryPersonFlag = (1u << 7) - 1u
};

// An item on the body that shows. A place below 64 is stock's inventory slot; 64 and
// more is an attachment: 64 + 4 times 0 (helmet), 1 (vest) or 2 (trousers) + its index.
struct CoopBattleGear
{
	std::uint8_t place = 0;
	std::uint16_t item = 0;
};
inline constexpr std::uint8_t CoopBattleGearAttachments = 64;
inline constexpr std::uint8_t CoopBattleGearPlaces = CoopBattleGearAttachments + 12;

struct CoopBattlePerson
{
	std::uint16_t slot = 0;
	std::uint32_t incarnation = 0;
	std::uint16_t flags = 0;
	std::uint8_t side = 0;
	// Stock's bAssignment: a squad, or what the merc does instead. Own people only.
	std::int8_t assignment = -1;
	std::uint8_t civilianGroup = 0;
	std::uint8_t soldierClass = 0;
	std::int8_t experience = 0;
	std::uint16_t dataProfile = 0;
	// Stock's drunk level, 0 (sober) to 4 (hung over).
	std::uint8_t drunk = 0;
	// Face paint: woodland, urban, desert, snow.
	std::int8_t camouflage[4] = {};
	// The pictures beside an enemy's head, top to bottom (guiENEMYROLES).
	std::vector<std::uint8_t> roles;
	std::vector<CoopBattleGear> gear;
	// Which own people see this one right now: a bit for each slot. The player's team
	// has the first slots.
	std::uint64_t seenBy[CoopBattleWatchers / 64] = {};

	bool has(std::uint16_t flag) const noexcept { return (flags & flag) != 0; }
	bool seenByWatcher(unsigned watcher) const noexcept
	{
		return watcher < CoopBattleWatchers && ((seenBy[watcher / 64] >> (watcher % 64)) & 1u) != 0;
	}
	void setSeenByWatcher(unsigned watcher) noexcept
	{
		if (watcher < CoopBattleWatchers) seenBy[watcher / 64] |= std::uint64_t{1} << (watcher % 64);
	}
};

struct CoopBattlePeople
{
	std::uint64_t worldGeneration = 0;
	std::vector<CoopBattlePerson> people;
};

inline void WriteCoopBattlePerson(CoopBookWriter& page, const CoopBattlePerson& person)
{
	page.u16(person.slot);
	page.u32(person.incarnation);
	page.u16(person.flags);
	page.u8(person.side);
	page.i8(person.assignment);
	page.u8(person.civilianGroup);
	page.u8(person.soldierClass);
	page.i8(person.experience);
	page.u16(person.dataProfile);
	page.u8(person.drunk);
	for (const std::int8_t paint : person.camouflage) page.i8(paint);
	const std::size_t roles = (std::min)(person.roles.size(), MaximumCoopBattleRoles);
	page.u8(static_cast<std::uint8_t>(roles));
	for (std::size_t i = 0; i < roles; ++i) page.u8(person.roles[i]);
	const std::size_t gear = (std::min)(person.gear.size(), MaximumCoopBattleGear);
	page.u8(static_cast<std::uint8_t>(gear));
	for (std::size_t i = 0; i < gear; ++i) { page.u8(person.gear[i].place); page.u16(person.gear[i].item); }
	// Most rows have few watchers: only the words that are not empty.
	std::uint8_t words = 0;
	for (unsigned i = 0; i < CoopBattleWatchers / 64; ++i) if (person.seenBy[i]) words = static_cast<std::uint8_t>(words | (1u << i));
	page.u8(words);
	for (unsigned i = 0; i < CoopBattleWatchers / 64; ++i) if (person.seenBy[i]) page.u64(person.seenBy[i]);
}
// The least a row takes, and the most.
inline constexpr std::size_t MinimumCoopBattlePersonBytes = 23;
inline constexpr std::size_t MaximumCoopBattlePersonBytes = MinimumCoopBattlePersonBytes + MaximumCoopBattleRoles +
	3 * MaximumCoopBattleGear + 8 * (CoopBattleWatchers / 64);
static_assert(16 + MaximumCoopBattlePeoplePerPage * MaximumCoopBattlePersonBytes <= MaximumCoopBookPageBytes,
	"a full page of people must fit in the book");

inline bool ReadCoopBattlePerson(CoopBookReader& read, CoopBattlePerson& output)
{
	CoopBattlePerson person;
	person.slot = read.u16();
	person.incarnation = read.u32();
	person.flags = read.u16();
	person.side = read.u8();
	person.assignment = read.i8();
	person.civilianGroup = read.u8();
	person.soldierClass = read.u8();
	person.experience = read.i8();
	person.dataProfile = read.u16();
	person.drunk = read.u8();
	for (std::int8_t& paint : person.camouflage) paint = read.i8();
	const std::size_t roles = read.u8();
	if (roles > MaximumCoopBattleRoles) return false;
	for (std::size_t i = 0; i < roles; ++i) person.roles.push_back(read.u8());
	const std::size_t gear = read.u8();
	if (gear > MaximumCoopBattleGear) return false;
	for (std::size_t i = 0; i < gear; ++i)
	{
		CoopBattleGear item;
		item.place = read.u8();
		item.item = read.u16();
		if (item.place >= CoopBattleGearPlaces || !item.item) return false;
		person.gear.push_back(item);
	}
	const std::uint8_t words = read.u8();
	if (words >> (CoopBattleWatchers / 64)) return false;
	for (unsigned i = 0; i < CoopBattleWatchers / 64; ++i) if ((words >> i) & 1u) person.seenBy[i] = read.u64();
	if (!read.ok() || !person.incarnation || (person.flags & ~static_cast<unsigned>(CoopBattleEveryPersonFlag)) ||
		person.drunk > 4) return false;
	output = std::move(person);
	return true;
}

inline void WriteCoopBattlePeople(CoopBookWriter& page, const CoopBattlePeople& value)
{
	page.u64(value.worldGeneration);
	const std::size_t count = (std::min)(value.people.size(), MaximumCoopBattlePeoplePerPage);
	page.u16(static_cast<std::uint16_t>(count));
	for (std::size_t i = 0; i < count; ++i) WriteCoopBattlePerson(page, value.people[i]);
}

inline bool ReadCoopBattlePeople(const std::vector<std::uint8_t>& bytes, CoopBattlePeople& output)
{
	CoopBookReader read(bytes);
	CoopBattlePeople value;
	value.worldGeneration = read.u64();
	const std::size_t count = read.count(MinimumCoopBattlePersonBytes);
	if (count > MaximumCoopBattlePeoplePerPage) return false;
	value.people.resize(count);
	for (CoopBattlePerson& person : value.people) if (!ReadCoopBattlePerson(read, person)) return false;
	if (!read.done() || !value.worldGeneration) return false;
	output = std::move(value);
	return true;
}

// One tile of stock's path: the picture of the foot that enters it (1 to 8), the one that
// leaves it (9 to 16), and the colour: 0 green (crawl), 1 purple (swat), 2 blue (walk),
// 3 orange (run), 4 red (too far, and always outside a turn).
struct CoopBattleStep
{
	std::int32_t grid = -1;
	std::uint8_t entering = 1;
	std::uint8_t leaving = 9;
	std::uint8_t colour = 0;
};
inline bool operator==(const CoopBattleStep& a, const CoopBattleStep& b) noexcept
{
	return a.grid == b.grid && a.entering == b.entering && a.leaving == b.leaving && a.colour == b.colour;
}

enum CoopBattlePointerFlag : std::uint8_t
{
	// Stock's tile cursor with a cross: nobody can stand there (UIOKMoveDestination).
	CoopPointerCannotMove = 1u << 0,
	// The shot does not get there (SoldierToSoldierBodyPartChanceToGetThrough is zero).
	CoopPointerBlocked = 1u << 1,
	// Beyond the range of the weapon in hand.
	CoopPointerOutOfRange = 1u << 2,
	// The next click of aim costs more than the merc has.
	CoopPointerNextAimTooDear = 1u << 3,
	// Too few points even for a shot without aiming.
	CoopPointerTooDear = 1u << 4,
	// The gun is empty; with the second one the merc has something to load it with, and
	// the preview's price is that reload.
	CoopPointerEmpty = 1u << 5,
	CoopPointerReload = 1u << 6,
	// No clear line to the person to talk to.
	CoopPointerUnheard = 1u << 7
};

struct CoopBattlePointer
{
	// The preview this belongs to. Another number: not about what is under the mouse.
	std::uint64_t requestId = 0;
	std::uint8_t flags = 0;
	// The merc's level, where the path lies.
	std::uint8_t level = 0;
	// Where the merc acts from, when that is not where they stand; -1 = nowhere else.
	std::int32_t actionGrid = -1;
	std::vector<CoopBattleStep> steps;

	bool has(std::uint8_t flag) const noexcept { return (flags & flag) != 0; }
};

inline void WriteCoopBattlePointer(CoopBookWriter& page, const CoopBattlePointer& value)
{
	page.u64(value.requestId);
	page.u8(value.flags);
	page.u8(value.level);
	page.i32(value.actionGrid);
	const std::size_t count = (std::min)(value.steps.size(), MaximumCoopBattleSteps);
	page.u16(static_cast<std::uint16_t>(count));
	for (std::size_t i = 0; i < count; ++i)
	{
		page.i32(value.steps[i].grid);
		page.u8(static_cast<std::uint8_t>((value.steps[i].entering - 1) | ((value.steps[i].leaving - 9) << 3)));
		page.u8(value.steps[i].colour);
	}
}

inline bool ReadCoopBattlePointer(const std::vector<std::uint8_t>& bytes, CoopBattlePointer& output)
{
	CoopBookReader read(bytes);
	CoopBattlePointer value;
	value.requestId = read.u64();
	value.flags = read.u8();
	value.level = read.u8();
	value.actionGrid = read.i32();
	const std::size_t count = read.count(6);
	if (count > MaximumCoopBattleSteps) return false;
	value.steps.resize(count);
	for (CoopBattleStep& step : value.steps)
	{
		step.grid = read.i32();
		const std::uint8_t feet = read.u8();
		step.entering = static_cast<std::uint8_t>((feet & 7u) + 1u);
		step.leaving = static_cast<std::uint8_t>(((feet >> 3) & 7u) + 9u);
		step.colour = read.u8();
		if (step.grid < 0 || (feet >> 6) || step.colour > 4) return false;
	}
	if (!read.done() || !value.requestId || value.level > 1 || value.actionGrid < -1) return false;
	output = std::move(value);
	return true;
}
}

#endif
