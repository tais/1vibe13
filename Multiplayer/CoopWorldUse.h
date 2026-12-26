#ifndef MULTIPLAYER_COOP_WORLD_USE_H
#define MULTIPLAYER_COOP_WORLD_USE_H

#include "CoopBook.h"

#include <Engine/Adapters/JA2/TacticalEntity.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

// The shared book's chapter WorldUse: what a merc does with the world around them that
// has no order of its own elsewhere. Computers, taps and machines; the empty hand that
// steals or feels for something hidden; the jump over what lies in the way; the talk with
// somebody of the enemy's; surgery; what the X-ray device shows; the function menu; the
// range key.
//
// Page 0: the places in this sector that can be used, and what each merc knows of them.
// Page 1: the questions open for this player's mercs. Page 2: the people the X-ray shows.
//
// No question ever holds the server up. It stays on page 1 until its answer comes, or
// until what it is about has changed; whoever commands the merc then may answer it.
namespace CoopSession
{
namespace CoopWorldUsePage
{
inline constexpr std::uint8_t Places = 0;
inline constexpr std::uint8_t Questions = 1;
inline constexpr std::uint8_t XRay = 2;
}
namespace CoopWorldUseOrder
{
inline constexpr std::uint16_t Place = CoopBookOrderKind(CoopBookChapter::WorldUse, 0);
inline constexpr std::uint16_t Steal = CoopBookOrderKind(CoopBookChapter::WorldUse, 1);
inline constexpr std::uint16_t TakeStolen = CoopBookOrderKind(CoopBookChapter::WorldUse, 2);
inline constexpr std::uint16_t Search = CoopBookOrderKind(CoopBookChapter::WorldUse, 3);
inline constexpr std::uint16_t Jump = CoopBookOrderKind(CoopBookChapter::WorldUse, 4);
inline constexpr std::uint16_t Function = CoopBookOrderKind(CoopBookChapter::WorldUse, 5);
inline constexpr std::uint16_t Parley = CoopBookOrderKind(CoopBookChapter::WorldUse, 6);
inline constexpr std::uint16_t Aid = CoopBookOrderKind(CoopBookChapter::WorldUse, 7);
inline constexpr std::uint16_t PutAway = CoopBookOrderKind(CoopBookChapter::WorldUse, 8);
inline constexpr std::uint16_t Range = CoopBookOrderKind(CoopBookChapter::WorldUse, 9);
}

inline constexpr std::size_t MaximumCoopUsePlaces = 2000;
inline constexpr std::size_t MaximumCoopUseMercs = 40;
inline constexpr std::size_t MaximumCoopStolenItems = 80;
inline constexpr std::size_t MaximumCoopQuestions = 20;
inline constexpr std::size_t MaximumCoopXRayPeople = 200;
// Stock's INTERACTIVE_STRUCTURE_HACKABLE to _VARIOUS.
inline constexpr std::uint8_t CoopUseActions = 6;

inline void WriteCoopUseMerc(CoopBookWriter& to, const TacticalEntityId& merc)
{
	to.u16(merc.slot);
	to.u32(merc.incarnation);
}
inline TacticalEntityId ReadCoopUseMerc(CoopBookReader& from) noexcept
{
	TacticalEntityId merc;
	merc.slot = from.u16();
	merc.incarnation = from.u32();
	return merc;
}

// ---- page 0 ----

struct CoopUsePlace
{
	std::int32_t tile = -1;
	std::uint8_t action = 0; // 1 to CoopUseActions
	bool operator==(const CoopUsePlace& other) const noexcept { return tile == other.tile && action == other.action; }
};
struct CoopUseSkill
{
	TacticalEntityId merc;
	std::uint8_t actions = 0; // bit 0 is action 1: the merc knows how
	bool disguised = false;   // the function menu can take it off and test it
};
struct CoopUsePlaces
{
	std::vector<CoopUsePlace> places; // by tile
	std::vector<CoopUseSkill> mercs;

	// What can be done on a tile, 0: nothing.
	std::uint8_t actionAt(std::int32_t tile) const noexcept
	{
		const auto found = std::lower_bound(places.begin(), places.end(), tile,
			[](const CoopUsePlace& place, std::int32_t wanted) { return place.tile < wanted; });
		return found != places.end() && found->tile == tile ? found->action : std::uint8_t(0);
	}
	bool knows(const TacticalEntityId& merc, std::uint8_t action) const noexcept
	{
		for (const CoopUseSkill& row : mercs)
			if (row.merc == merc) return action >= 1 && action <= CoopUseActions && ((row.actions >> (action - 1)) & 1u) != 0;
		return false;
	}
	bool disguised(const TacticalEntityId& merc) const noexcept
	{
		for (const CoopUseSkill& row : mercs) if (row.merc == merc) return row.disguised;
		return false;
	}
};
inline void WriteCoopUsePlaces(CoopBookWriter& to, const CoopUsePlaces& page)
{
	const std::size_t places = (std::min)(page.places.size(), MaximumCoopUsePlaces);
	to.u16(static_cast<std::uint16_t>(places));
	for (std::size_t i = 0; i < places; ++i)
	{
		to.i32(page.places[i].tile);
		to.u8(page.places[i].action);
	}
	const std::size_t mercs = (std::min)(page.mercs.size(), MaximumCoopUseMercs);
	to.u16(static_cast<std::uint16_t>(mercs));
	for (std::size_t i = 0; i < mercs; ++i)
	{
		WriteCoopUseMerc(to, page.mercs[i].merc);
		to.u8(page.mercs[i].actions);
		to.flag(page.mercs[i].disguised);
	}
}
inline bool ReadCoopUsePlaces(const std::vector<std::uint8_t>& bytes, CoopUsePlaces& output)
{
	CoopBookReader from(bytes);
	CoopUsePlaces page;
	const std::size_t places = from.count(5);
	if (places > MaximumCoopUsePlaces) return false;
	std::int32_t before = -1;
	for (std::size_t i = 0; i < places; ++i)
	{
		CoopUsePlace row;
		row.tile = from.i32();
		row.action = from.u8();
		if (!from.ok() || row.tile <= before || row.action < 1 || row.action > CoopUseActions) return false;
		before = row.tile;
		page.places.push_back(row);
	}
	const std::size_t mercs = from.count(8);
	if (mercs > MaximumCoopUseMercs) return false;
	for (std::size_t i = 0; i < mercs; ++i)
	{
		CoopUseSkill row;
		row.merc = ReadCoopUseMerc(from);
		row.actions = from.u8();
		row.disguised = from.flag();
		if (!from.ok() || !row.merc.valid() || row.actions >= (1u << CoopUseActions)) return false;
		page.mercs.push_back(row);
	}
	if (!from.done()) return false;
	output = std::move(page);
	return true;
}

// ---- page 1 ----

struct CoopStolenItem
{
	std::uint8_t slot = 0; // the pocket of whoever is robbed
	std::uint16_t item = 0;
	std::uint8_t count = 0;
	std::uint8_t status = 0;
	std::uint32_t money = 0; // the amount, for money
};
// The thief has their hands on somebody with more than one thing to take.
struct CoopStealQuestion
{
	std::uint32_t number = 0;
	TacticalEntityId thief, victim;
	std::vector<CoopStolenItem> items;
};
enum class CoopParley : std::uint8_t { Surrender = 0, AbandonFight = 1 };
// Buttons that do more than talk (PrisonerSurrenderMessageBoxCallBack).
inline constexpr std::uint8_t CoopParleyDemand = 1, CoopParleyGiveUp = 2, CoopParleyDistract = 4, CoopParleyRecruit = 8;
struct CoopParleyQuestion
{
	std::uint32_t number = 0;
	CoopParley about = CoopParley::Surrender;
	TacticalEntityId merc, target;
	std::uint8_t buttons = 0;
};
struct CoopUseQuestions
{
	std::vector<CoopStealQuestion> steals;
	std::vector<CoopParleyQuestion> parleys;
};
inline void WriteCoopUseQuestions(CoopBookWriter& to, const CoopUseQuestions& page)
{
	const std::size_t steals = (std::min)(page.steals.size(), MaximumCoopQuestions);
	to.u16(static_cast<std::uint16_t>(steals));
	for (std::size_t i = 0; i < steals; ++i)
	{
		const CoopStealQuestion& steal = page.steals[i];
		to.u32(steal.number);
		WriteCoopUseMerc(to, steal.thief);
		WriteCoopUseMerc(to, steal.victim);
		const std::size_t items = (std::min)(steal.items.size(), MaximumCoopStolenItems);
		to.u16(static_cast<std::uint16_t>(items));
		for (std::size_t j = 0; j < items; ++j)
		{
			to.u8(steal.items[j].slot);
			to.u16(steal.items[j].item);
			to.u8(steal.items[j].count);
			to.u8(steal.items[j].status);
			to.u32(steal.items[j].money);
		}
	}
	const std::size_t parleys = (std::min)(page.parleys.size(), MaximumCoopQuestions);
	to.u16(static_cast<std::uint16_t>(parleys));
	for (std::size_t i = 0; i < parleys; ++i)
	{
		const CoopParleyQuestion& parley = page.parleys[i];
		to.u32(parley.number);
		to.u8(static_cast<std::uint8_t>(parley.about));
		WriteCoopUseMerc(to, parley.merc);
		WriteCoopUseMerc(to, parley.target);
		to.u8(parley.buttons);
	}
}
inline bool ReadCoopUseQuestions(const std::vector<std::uint8_t>& bytes, CoopUseQuestions& output)
{
	CoopBookReader from(bytes);
	CoopUseQuestions page;
	const std::size_t steals = from.count(18);
	if (steals > MaximumCoopQuestions) return false;
	for (std::size_t i = 0; i < steals; ++i)
	{
		CoopStealQuestion steal;
		steal.number = from.u32();
		steal.thief = ReadCoopUseMerc(from);
		steal.victim = ReadCoopUseMerc(from);
		const std::size_t items = from.count(9);
		if (!from.ok() || !steal.number || !steal.thief.valid() || !steal.victim.valid() || !items ||
			items > MaximumCoopStolenItems) return false;
		for (std::size_t j = 0; j < items; ++j)
		{
			CoopStolenItem item;
			item.slot = from.u8();
			item.item = from.u16();
			item.count = from.u8();
			item.status = from.u8();
			item.money = from.u32();
			if (!from.ok() || !item.item || !item.count || item.status > 100) return false;
			steal.items.push_back(item);
		}
		page.steals.push_back(std::move(steal));
	}
	const std::size_t parleys = from.count(18);
	if (parleys > MaximumCoopQuestions) return false;
	for (std::size_t i = 0; i < parleys; ++i)
	{
		CoopParleyQuestion parley;
		parley.number = from.u32();
		const std::uint8_t about = from.u8();
		parley.merc = ReadCoopUseMerc(from);
		parley.target = ReadCoopUseMerc(from);
		parley.buttons = from.u8();
		if (!from.ok() || !parley.number || about > 1 || !parley.merc.valid() || !parley.target.valid() ||
			parley.buttons > 15) return false;
		parley.about = static_cast<CoopParley>(about);
		page.parleys.push_back(parley);
	}
	if (!from.done()) return false;
	output = std::move(page);
	return true;
}

// ---- page 2 ----

struct CoopXRayPerson
{
	std::int32_t tile = -1;
	std::uint8_t team = 0;
	bool hostile = false; // a civilian against us, whom stock paints red
	bool helpless = false;
};
inline void WriteCoopXRay(CoopBookWriter& to, const std::vector<CoopXRayPerson>& people)
{
	const std::size_t count = (std::min)(people.size(), MaximumCoopXRayPeople);
	to.u16(static_cast<std::uint16_t>(count));
	for (std::size_t i = 0; i < count; ++i)
	{
		to.i32(people[i].tile);
		to.u8(people[i].team);
		to.flag(people[i].hostile);
		to.flag(people[i].helpless);
	}
}
inline bool ReadCoopXRay(const std::vector<std::uint8_t>& bytes, std::vector<CoopXRayPerson>& output)
{
	CoopBookReader from(bytes);
	std::vector<CoopXRayPerson> people;
	const std::size_t count = from.count(7);
	if (count > MaximumCoopXRayPeople) return false;
	for (std::size_t i = 0; i < count; ++i)
	{
		CoopXRayPerson row;
		row.tile = from.i32();
		row.team = from.u8();
		row.hostile = from.flag();
		row.helpless = from.flag();
		if (!from.ok() || row.tile < 0) return false;
		people.push_back(row);
	}
	if (!from.done()) return false;
	output = std::move(people);
	return true;
}

// ---- orders ----

// Place, Search and Jump: a merc and a tile. `held`: stock's two keys for a jump over what
// is no person (Shift and Alt).
struct CoopUseTile
{
	TacticalEntityId merc;
	std::int32_t tile = -1;
	std::uint8_t level = 0;
	bool held = false;
};
inline void WriteCoopUseTile(CoopBookWriter& to, const CoopUseTile& order)
{
	WriteCoopUseMerc(to, order.merc);
	to.i32(order.tile);
	to.u8(order.level);
	to.flag(order.held);
}
inline bool ReadCoopUseTile(const std::vector<std::uint8_t>& bytes, CoopUseTile& output) noexcept
{
	CoopBookReader from(bytes);
	CoopUseTile order;
	order.merc = ReadCoopUseMerc(from);
	order.tile = from.i32();
	order.level = from.u8();
	order.held = from.flag();
	if (!from.done() || !order.merc.valid() || order.tile < 0 || order.level > 1) return false;
	output = order;
	return true;
}

// Steal and Aid: a merc and somebody else. Aid is the click with first aid in hand that has
// no answer yet: 0 treats whoever needs no question, and says which question there is about
// a surgery. The choice then is stock's own: 1 yes with the blood bag, 2 yes, 3 no.
struct CoopUsePerson
{
	TacticalEntityId merc, person;
	std::uint8_t choice = 0;
};
inline constexpr std::uint8_t CoopSurgeryAsk = 0, CoopSurgeryWithBlood = 1, CoopSurgeryYes = 2, CoopSurgeryNo = 3;
inline void WriteCoopUsePerson(CoopBookWriter& to, const CoopUsePerson& order)
{
	WriteCoopUseMerc(to, order.merc);
	WriteCoopUseMerc(to, order.person);
	to.u8(order.choice);
}
inline bool ReadCoopUsePerson(const std::vector<std::uint8_t>& bytes, CoopUsePerson& output) noexcept
{
	CoopBookReader from(bytes);
	CoopUsePerson order;
	order.merc = ReadCoopUseMerc(from);
	order.person = ReadCoopUseMerc(from);
	order.choice = from.u8();
	if (!from.done() || !order.merc.valid() || !order.person.valid() || order.merc == order.person || order.choice > 3)
		return false;
	output = order;
	return true;
}
// The detail of the answer to CoopSurgeryAsk when it was applied: which question there is,
// and its numbers. None: the merc is on the way already.
enum class CoopSurgeryQuestion : std::uint8_t { None = 0, YesNo = 1, WithBlood = 2, TooSmall = 3 };
constexpr std::uint32_t PackCoopSurgery(CoopSurgeryQuestion question, bool bleeding, unsigned plain, unsigned blood) noexcept
{
	return static_cast<std::uint32_t>(question) | (bleeding ? 4u : 0u) | ((plain > 255 ? 255u : plain) << 8) |
		((blood > 255 ? 255u : blood) << 16);
}
constexpr CoopSurgeryQuestion CoopSurgeryQuestionOf(std::uint32_t detail) noexcept
{
	return static_cast<CoopSurgeryQuestion>(detail & 3u);
}
constexpr bool CoopSurgeryBleeds(std::uint32_t detail) noexcept { return (detail & 4u) != 0; }
constexpr unsigned CoopSurgeryHeals(std::uint32_t detail) noexcept { return (detail >> 8) & 255u; }
constexpr unsigned CoopSurgeryHealsWithBlood(std::uint32_t detail) noexcept { return (detail >> 16) & 255u; }

// TakeStolen: the pockets chosen in the list, none: the thief lets go.
struct CoopTakeStolen
{
	TacticalEntityId merc;
	std::uint32_t number = 0;
	std::vector<std::uint8_t> slots;
};
inline void WriteCoopTakeStolen(CoopBookWriter& to, const CoopTakeStolen& order)
{
	WriteCoopUseMerc(to, order.merc);
	to.u32(order.number);
	const std::size_t slots = (std::min)(order.slots.size(), MaximumCoopStolenItems);
	to.u16(static_cast<std::uint16_t>(slots));
	for (std::size_t i = 0; i < slots; ++i) to.u8(order.slots[i]);
}
inline bool ReadCoopTakeStolen(const std::vector<std::uint8_t>& bytes, CoopTakeStolen& output)
{
	CoopBookReader from(bytes);
	CoopTakeStolen order;
	order.merc = ReadCoopUseMerc(from);
	order.number = from.u32();
	const std::size_t slots = from.count(1);
	if (slots > MaximumCoopStolenItems) return false;
	for (std::size_t i = 0; i < slots; ++i) order.slots.push_back(from.u8());
	if (!from.done() || !order.merc.valid() || !order.number) return false;
	std::vector<std::uint8_t> once = order.slots;
	std::sort(once.begin(), once.end());
	if (std::adjacent_find(once.begin(), once.end()) != once.end()) return false;
	output = std::move(order);
	return true;
}

// Parley: the button of stock's box, 0: the box was closed.
struct CoopParleyAnswer
{
	TacticalEntityId merc;
	std::uint32_t number = 0;
	std::uint8_t button = 0;
};
inline void WriteCoopParleyAnswer(CoopBookWriter& to, const CoopParleyAnswer& order)
{
	WriteCoopUseMerc(to, order.merc);
	to.u32(order.number);
	to.u8(order.button);
}
inline bool ReadCoopParleyAnswer(const std::vector<std::uint8_t>& bytes, CoopParleyAnswer& output) noexcept
{
	CoopBookReader from(bytes);
	CoopParleyAnswer order;
	order.merc = ReadCoopUseMerc(from);
	order.number = from.u32();
	order.button = from.u8();
	if (!from.done() || !order.merc.valid() || !order.number || order.button > 4) return false;
	output = order;
	return true;
}

// Function: a merc and the button of stock's menu. PutAway names no button.
enum class CoopUseFunction : std::uint8_t
{
	Canteens = 1, TakeOff = 2, ImproveGear = 4, MilitiaDrop = 5, MilitiaPickUp = 6, TestDisguise = 7
};
struct CoopUseChoice
{
	TacticalEntityId merc;
	std::uint8_t which = 0;
};
inline void WriteCoopUseChoice(CoopBookWriter& to, const CoopUseChoice& order)
{
	WriteCoopUseMerc(to, order.merc);
	to.u8(order.which);
}
inline bool ReadCoopUseChoice(const std::vector<std::uint8_t>& bytes, CoopUseChoice& output) noexcept
{
	CoopBookReader from(bytes);
	CoopUseChoice order;
	order.merc = ReadCoopUseMerc(from);
	order.which = from.u8();
	if (!from.done() || !order.merc.valid()) return false;
	output = order;
	return true;
}

// Range (stock's F): how far it is to the tile under the mouse, and the chance to hit what
// is there. The answer's text has stock's lines, one below the other.
struct CoopUseRange
{
	CoopUseTile place;
	TacticalEntityId person; // invalid: nobody under the mouse
};
inline void WriteCoopUseRange(CoopBookWriter& to, const CoopUseRange& order)
{
	WriteCoopUseMerc(to, order.place.merc);
	to.i32(order.place.tile);
	to.u8(order.place.level);
	WriteCoopUseMerc(to, order.person);
}
inline bool ReadCoopUseRange(const std::vector<std::uint8_t>& bytes, CoopUseRange& output) noexcept
{
	CoopBookReader from(bytes);
	CoopUseRange order;
	order.place.merc = ReadCoopUseMerc(from);
	order.place.tile = from.i32();
	order.place.level = from.u8();
	order.person = ReadCoopUseMerc(from);
	if (!from.done() || !order.place.merc.valid() || order.place.tile < 0 || order.place.level > 1) return false;
	output = order;
	return true;
}

// The detail of a refusal: why, for the client to say in stock's words.
enum class CoopUseReason : std::uint32_t
{
	None = 0,
	SaidIt,       // stock wrote it in the message lines already, which both players have
	TooFewPoints,
	NoPath,
	NothingThere,
	Unavailable,  // whom it is about: gone, down or out of sight
	EnemyNear,    // not in a battle, or not while there are enemies in the sector
	Theirs,       // somebody of the other player's
	Escorted,     // the escorted do nothing of the kind
	NoNeed,       // the patient does not bleed: no first aid needed,
	NeedsRest,    // or rest
	CannotTreat,
	NoMedicalSkill,
	NotPossible
};
}

#endif
