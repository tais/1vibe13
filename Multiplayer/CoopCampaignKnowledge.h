#ifndef MULTIPLAYER_COOP_CAMPAIGN_KNOWLEDGE_H
#define MULTIPLAYER_COOP_CAMPAIGN_KNOWLEDGE_H

#include "CoopBook.h"
#include "CoopCampaignMap.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <vector>

namespace CoopSession
{
// What the team knows about the country: the parts of stock's strategic map
// that need the campaign itself, next to the squads (coop.campaign.groups),
// the team (coop.campaign.team) and the militia (coop.campaign.map). The map's
// shading, enemy markers, town, mine and SAM site layers, the item counts, the
// helicopter, the landing zone, and the lines of stock's sector information box.
//
// Every value is stock's own answer on the server, and only where stock's map
// or box shows it: a sector the team knows nothing about says no more than
// that. So nothing here tells a player something single player would hide.
//
// It is page 0 of the shared book's chapter Country, the same for every player,
// because stock keeps one map for the whole team. The sector and town tables
// have a fixed size; the short lists after them carry their own length.
inline constexpr std::size_t CoopCampaignKnowledgeTowns = 50;         // stock's MAX_TOWNS
inline constexpr std::size_t CoopCampaignKnowledgeMines = 64;
inline constexpr std::size_t CoopCampaignKnowledgeSamSites = 50;      // stock's MAX_NUMBER_OF_SAMS
inline constexpr std::size_t CoopCampaignKnowledgeRefuelSites = 30;   // stock's MAX_NUMBER_OF_REFUEL_SITES
inline constexpr std::size_t CoopCampaignKnowledgePrisons = 32;
inline constexpr std::size_t CoopCampaignKnowledgePrisonerKinds = 8;  // stock's PRISONER_MAX
inline constexpr std::uint8_t CoopCampaignHelicopterSteps = 16;       // parts of a flight between two sectors

inline constexpr std::size_t CoopCampaignKnowledgeSectorWireSize = 10;
inline constexpr std::size_t CoopCampaignKnowledgeTownWireSize = 4;
inline constexpr std::size_t CoopCampaignKnowledgeMineWireSize = 16;
inline constexpr std::size_t CoopCampaignKnowledgeSamWireSize = 3;
inline constexpr std::size_t CoopCampaignKnowledgeRefuelWireSize = 2;
inline constexpr std::size_t CoopCampaignKnowledgePrisonWireSize = 1 + 2 * CoopCampaignKnowledgePrisonerKinds;
// Landing zone and helicopter, then the four lists' lengths.
inline constexpr std::size_t CoopCampaignKnowledgeSingleWireSize = 7 + 4;
inline constexpr std::size_t MinimumCoopCampaignKnowledgeWireSize =
	CoopCampaignMapSectors * CoopCampaignKnowledgeSectorWireSize +
	CoopCampaignKnowledgeTowns * CoopCampaignKnowledgeTownWireSize + CoopCampaignKnowledgeSingleWireSize;
inline constexpr std::size_t MaximumCoopCampaignKnowledgeWireSize = MinimumCoopCampaignKnowledgeWireSize +
	CoopCampaignKnowledgeMines * CoopCampaignKnowledgeMineWireSize +
	CoopCampaignKnowledgeSamSites * CoopCampaignKnowledgeSamWireSize +
	CoopCampaignKnowledgeRefuelSites * CoopCampaignKnowledgeRefuelWireSize +
	CoopCampaignKnowledgePrisons * CoopCampaignKnowledgePrisonWireSize;
static_assert(MinimumCoopCampaignKnowledgeWireSize == 2771 && MaximumCoopCampaignKnowledgeWireSize == 4549,
	"the campaign knowledge record");

// What the team knows of the enemies in a sector (WhatPlayerKnowsAboutEnemiesInSector).
enum class CoopCampaignEnemyKnowledge : std::uint8_t
{
	Unknown,   // nothing: no marker, the box says so
	Nobody,    // watched, and nobody is there
	Somebody,  // stock's question mark
	Counted    // stock's boxes, one for each enemy
};

// Stock's coloured sectors on the normal map: a transport group (yellow) and an
// enemy target (red); blue is stock's own debugging colour for transports.
enum class CoopCampaignSectorHighlight : std::uint8_t { None, Blue, Yellow, Red };

// Where a group in a sector is heading, one bit for each of stock's four arrows.
inline constexpr std::uint8_t CoopCampaignHeadingNorth = 1;
inline constexpr std::uint8_t CoopCampaignHeadingEast = 2;
inline constexpr std::uint8_t CoopCampaignHeadingSouth = 4;
inline constexpr std::uint8_t CoopCampaignHeadingWest = 8;
inline constexpr std::uint8_t CoopCampaignHeadingAll = 15;

struct CoopCampaignKnowledgeSector
{
	bool visited = false;
	bool airOurs = false, airTheirs = false;   // AIRSPACE_PLAYER_ACTIVE, AIRSPACE_ENEMY_ACTIVE
	bool controlShown = false;                 // stock's box tells who holds the sector
	bool enemyControlled = false;              // only with controlShown
	bool onceOurs = false;                     // fSurfaceWasEverPlayerControlled: its hidden facilities show
	bool enemyHelicopter = false;              // one the player knows of
	CoopCampaignEnemyKnowledge enemies = CoopCampaignEnemyKnowledge::Unknown;
	CoopCampaignSectorHighlight highlight = CoopCampaignSectorHighlight::None;
	std::uint8_t enemyHeading = 0;             // only with somebody or a count
	std::uint8_t militiaHeading = 0;
	std::uint8_t samCoverage = 0;              // bit i: working SAM site i covers it, i below 4
	std::uint8_t landform = 0;                 // SectorInfo's ubTraversability[THROUGH_STRATEGIC_MOVE]
	std::uint16_t enemyCount = 0;              // only with a count
	std::uint8_t enemyVehicles = 0;            // of them, those stock draws as one tank
	std::uint8_t militiaTraining = 0;          // percent, only with controlShown
	std::uint16_t items = 0;                   // those the player can see
};

struct CoopCampaignKnowledgeTown
{
	bool known = false;             // its name is on the map
	bool icon = false;              // drawn as a picture instead of a name (stock's Tixa and Orta)
	bool loyaltyShown = false;
	bool loyaltyTooLow = false;     // stock's red: too low to train militia there
	std::uint8_t loyalty = 0;       // percent, only with loyaltyShown
	std::uint8_t control = 0;       // percent of its sectors in our hands
	std::uint8_t sectors = 0;
};

struct CoopCampaignKnowledgeMine
{
	std::uint8_t sector = 0;        // CoopCampaignMapSector
	std::uint8_t type = 0;          // of the ore, in stock's MineralsName
	std::uint8_t town = 0;
	bool empty = false, shutDown = false, runningOut = false;
	bool ours = false;              // PlayerControlsMine
	bool productive = false;        // it has something left to give
	std::uint32_t income = 0;       // a day, in dollars
	std::uint32_t potential = 0;
	std::uint16_t workers = 0, mostWorkers = 0;   // zero when mines need no workers
};

struct CoopCampaignKnowledgeSam
{
	std::uint8_t sector = 0;
	std::int8_t condition = 0, hackStatus = 0;
};

struct CoopCampaignKnowledgeRefuel
{
	std::uint8_t sector = 0;
	bool available = false;
};

struct CoopCampaignKnowledgePrison
{
	std::uint8_t sector = 0;
	std::array<std::uint16_t, CoopCampaignKnowledgePrisonerKinds> prisoners{};
};

struct CoopCampaignKnowledge
{
	// Not on the page: whether there is a record at all, and on the client the
	// session it came from.
	bool available = false;
	std::uint64_t sessionEpoch = 0;
	std::array<CoopCampaignKnowledgeSector, CoopCampaignMapSectors> sectors{};
	std::array<CoopCampaignKnowledgeTown, CoopCampaignKnowledgeTowns> towns{};
	// Stock's fDidGameJustStart, until the first mercs land: the map shows no
	// forces yet, and the landing zone stays where it is.
	bool justStarted = false;
	// Where hired mercs land (gsMercArriveSectorX, gsMercArriveSectorY).
	std::uint8_t landingX = 0, landingY = 0;
	// Skyrider's helicopter, once the team has it.
	bool helicopter = false;
	std::uint8_t helicopterX = 0, helicopterY = 0;
	std::uint8_t helicopterNextX = 0, helicopterNextY = 0;
	std::uint8_t helicopterStep = 0;            // of CoopCampaignHelicopterSteps towards the next sector
	std::uint8_t helicopterPassengers = 0;
	std::uint8_t mineCount = 0, samCount = 0, refuelCount = 0, prisonCount = 0;
	std::array<CoopCampaignKnowledgeMine, CoopCampaignKnowledgeMines> mines{};
	std::array<CoopCampaignKnowledgeSam, CoopCampaignKnowledgeSamSites> sams{};
	std::array<CoopCampaignKnowledgeRefuel, CoopCampaignKnowledgeRefuelSites> refuels{};
	std::array<CoopCampaignKnowledgePrison, CoopCampaignKnowledgePrisons> prisons{};
};

inline bool operator==(const CoopCampaignKnowledgeSector& a, const CoopCampaignKnowledgeSector& b) noexcept
{
	return a.visited == b.visited && a.airOurs == b.airOurs && a.airTheirs == b.airTheirs &&
		a.controlShown == b.controlShown && a.enemyControlled == b.enemyControlled && a.onceOurs == b.onceOurs &&
		a.enemyHelicopter == b.enemyHelicopter && a.enemies == b.enemies && a.highlight == b.highlight &&
		a.enemyHeading == b.enemyHeading && a.militiaHeading == b.militiaHeading && a.samCoverage == b.samCoverage &&
		a.landform == b.landform && a.enemyCount == b.enemyCount && a.enemyVehicles == b.enemyVehicles &&
		a.militiaTraining == b.militiaTraining && a.items == b.items;
}

inline bool operator==(const CoopCampaignKnowledgeTown& a, const CoopCampaignKnowledgeTown& b) noexcept
{
	return a.known == b.known && a.icon == b.icon && a.loyaltyShown == b.loyaltyShown &&
		a.loyaltyTooLow == b.loyaltyTooLow && a.loyalty == b.loyalty && a.control == b.control && a.sectors == b.sectors;
}

inline bool operator==(const CoopCampaignKnowledgeMine& a, const CoopCampaignKnowledgeMine& b) noexcept
{
	return a.sector == b.sector && a.type == b.type && a.town == b.town && a.empty == b.empty &&
		a.shutDown == b.shutDown && a.runningOut == b.runningOut && a.ours == b.ours && a.productive == b.productive &&
		a.income == b.income && a.potential == b.potential && a.workers == b.workers && a.mostWorkers == b.mostWorkers;
}

inline bool operator==(const CoopCampaignKnowledgeSam& a, const CoopCampaignKnowledgeSam& b) noexcept
{
	return a.sector == b.sector && a.condition == b.condition && a.hackStatus == b.hackStatus;
}

inline bool operator==(const CoopCampaignKnowledgeRefuel& a, const CoopCampaignKnowledgeRefuel& b) noexcept
{
	return a.sector == b.sector && a.available == b.available;
}

inline bool operator==(const CoopCampaignKnowledgePrison& a, const CoopCampaignKnowledgePrison& b) noexcept
{
	return a.sector == b.sector && a.prisoners == b.prisoners;
}

inline bool ValidCoopCampaignKnowledgeSector(const CoopCampaignKnowledgeSector& value) noexcept
{
	using Enemies = CoopCampaignEnemyKnowledge;
	if (value.enemies > Enemies::Counted || value.highlight > CoopCampaignSectorHighlight::Red ||
		((value.enemyHeading | value.militiaHeading | value.samCoverage) & ~CoopCampaignHeadingAll) != 0) return false;
	// What stock does not show may not travel.
	if (value.enemies == Enemies::Counted ? value.enemyCount == 0 : value.enemyCount || value.enemyVehicles) return false;
	if (value.enemyVehicles > value.enemyCount) return false;
	if (value.enemyHeading && value.enemies != Enemies::Somebody && value.enemies != Enemies::Counted) return false;
	if (!value.controlShown && (value.enemyControlled || value.militiaTraining)) return false;
	return value.militiaTraining <= 100;
}

inline bool ValidCoopCampaignKnowledgeTown(const CoopCampaignKnowledgeTown& value) noexcept
{
	if (!value.loyaltyShown && (value.loyaltyTooLow || value.loyalty)) return false;
	return value.loyalty <= 100 && value.control <= 100;
}

inline bool ValidCoopCampaignKnowledgeMine(const CoopCampaignKnowledgeMine& value) noexcept
{
	return value.town < CoopCampaignKnowledgeTowns && value.workers <= value.mostWorkers &&
		(!value.productive || value.potential != 0);
}

// Every entry beyond a list's length is empty, so equal records have equal bytes.
template <class List, class Entry = typename List::value_type>
inline bool CoopCampaignKnowledgeListEnds(const List& list, std::size_t count) noexcept
{
	if (count > list.size()) return false;
	return std::all_of(list.begin() + static_cast<std::ptrdiff_t>(count), list.end(),
		[](const Entry& entry) { return entry == Entry{}; });
}

inline bool ValidCoopCampaignKnowledge(const CoopCampaignKnowledge& value) noexcept
{
	if (!value.available) return false;
	if (!CoopCampaignKnowledgeListEnds(value.mines, value.mineCount) ||
		!CoopCampaignKnowledgeListEnds(value.sams, value.samCount) ||
		!CoopCampaignKnowledgeListEnds(value.refuels, value.refuelCount) ||
		!CoopCampaignKnowledgeListEnds(value.prisons, value.prisonCount)) return false;
	const auto position = [](std::uint8_t x, std::uint8_t y) { return x >= 1 && x <= 16 && y >= 1 && y <= 16; };
	if (!position(value.landingX, value.landingY)) return false;
	if (value.helicopter)
	{
		if (!position(value.helicopterX, value.helicopterY) ||
			!position(value.helicopterNextX, value.helicopterNextY) ||
			value.helicopterStep > CoopCampaignHelicopterSteps) return false;
	}
	else if (value.helicopterX || value.helicopterY || value.helicopterNextX || value.helicopterNextY ||
		value.helicopterStep || value.helicopterPassengers) return false;
	for (const auto& sector : value.sectors) if (!ValidCoopCampaignKnowledgeSector(sector)) return false;
	for (const auto& town : value.towns) if (!ValidCoopCampaignKnowledgeTown(town)) return false;
	for (std::size_t i = 0; i < value.mineCount; ++i) if (!ValidCoopCampaignKnowledgeMine(value.mines[i])) return false;
	return true;
}

// Everything that is on the page.
inline bool SameCoopCampaignKnowledge(const CoopCampaignKnowledge& a, const CoopCampaignKnowledge& b) noexcept
{
	return a.available == b.available && a.sectors == b.sectors && a.towns == b.towns && a.landingX == b.landingX &&
		a.landingY == b.landingY && a.justStarted == b.justStarted && a.helicopter == b.helicopter &&
		a.helicopterX == b.helicopterX && a.helicopterY == b.helicopterY && a.helicopterNextX == b.helicopterNextX &&
		a.helicopterNextY == b.helicopterNextY && a.helicopterStep == b.helicopterStep &&
		a.helicopterPassengers == b.helicopterPassengers && a.mineCount == b.mineCount && a.samCount == b.samCount &&
		a.refuelCount == b.refuelCount && a.prisonCount == b.prisonCount && a.mines == b.mines && a.sams == b.sams &&
		a.refuels == b.refuels && a.prisons == b.prisons;
}

// The record as page 0 of the chapter Country: 2,771 to 4,549 bytes. No native
// pointers, padding or gameplay authority on it.
inline bool WriteCoopCampaignKnowledge(const CoopCampaignKnowledge& value, CoopBookWriter& page)
{
	if (!ValidCoopCampaignKnowledge(value)) return false;
	const auto bits = [](std::initializer_list<bool> values) {
		unsigned byte = 0, bit = 0;
		for (const bool one : values) byte |= (one ? 1u : 0u) << bit++;
		return static_cast<std::uint8_t>(byte);
	};
	for (const auto& sector : value.sectors)
	{
		page.u8(bits({sector.visited, sector.airOurs, sector.airTheirs, sector.controlShown, sector.enemyControlled,
			sector.onceOurs, sector.enemyHelicopter}));
		page.u8(static_cast<std::uint8_t>(static_cast<unsigned>(sector.enemies) | unsigned{sector.enemyHeading} << 2 |
			static_cast<unsigned>(sector.highlight) << 6));
		page.u8(static_cast<std::uint8_t>(unsigned{sector.militiaHeading} | unsigned{sector.samCoverage} << 4));
		page.u8(sector.landform); page.u16(sector.enemyCount); page.u8(sector.enemyVehicles);
		page.u8(sector.militiaTraining); page.u16(sector.items);
	}
	for (const auto& town : value.towns)
	{
		page.u8(bits({town.known, town.icon, town.loyaltyShown, town.loyaltyTooLow}));
		page.u8(town.loyalty); page.u8(town.control); page.u8(town.sectors);
	}
	page.u8(value.landingX); page.u8(value.landingY);
	page.u8(bits({value.justStarted, value.helicopter}));
	// A position of 1..16 by 1..16 fits in a byte.
	page.u8(value.helicopter ? static_cast<std::uint8_t>(CoopCampaignMapSector(value.helicopterX, value.helicopterY)) : 0);
	page.u8(value.helicopter ? static_cast<std::uint8_t>(CoopCampaignMapSector(value.helicopterNextX, value.helicopterNextY)) : 0);
	page.u8(value.helicopterStep); page.u8(value.helicopterPassengers);
	page.u8(value.mineCount); page.u8(value.samCount); page.u8(value.refuelCount); page.u8(value.prisonCount);
	for (std::size_t i = 0; i < value.mineCount; ++i)
	{
		const auto& mine = value.mines[i];
		page.u8(mine.sector); page.u8(mine.type); page.u8(mine.town);
		page.u8(bits({mine.empty, mine.shutDown, mine.runningOut, mine.ours, mine.productive}));
		page.u32(mine.income); page.u32(mine.potential); page.u16(mine.workers); page.u16(mine.mostWorkers);
	}
	for (std::size_t i = 0; i < value.samCount; ++i)
	{
		page.u8(value.sams[i].sector); page.i8(value.sams[i].condition); page.i8(value.sams[i].hackStatus);
	}
	for (std::size_t i = 0; i < value.refuelCount; ++i)
	{
		page.u8(value.refuels[i].sector); page.flag(value.refuels[i].available);
	}
	for (std::size_t i = 0; i < value.prisonCount; ++i)
	{
		page.u8(value.prisons[i].sector);
		for (const std::uint16_t count : value.prisons[i].prisoners) page.u16(count);
	}
	return true;
}

// Transactional: the output changes only for a whole valid record in its one form.
inline bool ReadCoopCampaignKnowledge(const std::vector<std::uint8_t>& bytes, CoopCampaignKnowledge& output)
{
	CoopBookReader read(bytes);
	CoopCampaignKnowledge value;
	bool sound = true;
	for (auto& sector : value.sectors)
	{
		const std::uint8_t flags = read.u8(), enemies = read.u8(), headings = read.u8();
		if (flags & 0x80) sound = false;
		sector.visited = flags & 1; sector.airOurs = flags & 2; sector.airTheirs = flags & 4;
		sector.controlShown = flags & 8; sector.enemyControlled = flags & 16; sector.onceOurs = flags & 32;
		sector.enemyHelicopter = flags & 64;
		sector.enemies = static_cast<CoopCampaignEnemyKnowledge>(enemies & 3);
		sector.enemyHeading = static_cast<std::uint8_t>((enemies >> 2) & 15);
		sector.highlight = static_cast<CoopCampaignSectorHighlight>(enemies >> 6);
		sector.militiaHeading = headings & 15; sector.samCoverage = static_cast<std::uint8_t>(headings >> 4);
		sector.landform = read.u8(); sector.enemyCount = read.u16(); sector.enemyVehicles = read.u8();
		sector.militiaTraining = read.u8(); sector.items = read.u16();
	}
	for (auto& town : value.towns)
	{
		const std::uint8_t flags = read.u8();
		if (flags & ~15u) sound = false;
		town.known = flags & 1; town.icon = flags & 2; town.loyaltyShown = flags & 4; town.loyaltyTooLow = flags & 8;
		town.loyalty = read.u8(); town.control = read.u8(); town.sectors = read.u8();
	}
	value.landingX = read.u8(); value.landingY = read.u8();
	const std::uint8_t flags = read.u8(), from = read.u8(), next = read.u8();
	if (flags & ~3u) sound = false;
	value.justStarted = flags & 1; value.helicopter = flags & 2;
	value.helicopterStep = read.u8(); value.helicopterPassengers = read.u8();
	if (value.helicopter)
	{
		value.helicopterX = static_cast<std::uint8_t>(from % 16 + 1); value.helicopterY = static_cast<std::uint8_t>(from / 16 + 1);
		value.helicopterNextX = static_cast<std::uint8_t>(next % 16 + 1);
		value.helicopterNextY = static_cast<std::uint8_t>(next / 16 + 1);
	}
	else if (from || next) sound = false;
	value.mineCount = read.u8(); value.samCount = read.u8(); value.refuelCount = read.u8(); value.prisonCount = read.u8();
	if (!sound || !read.ok() || value.mineCount > value.mines.size() || value.samCount > value.sams.size() ||
		value.refuelCount > value.refuels.size() || value.prisonCount > value.prisons.size()) return false;
	for (std::size_t i = 0; i < value.mineCount; ++i)
	{
		auto& mine = value.mines[i];
		mine.sector = read.u8(); mine.type = read.u8(); mine.town = read.u8();
		const std::uint8_t state = read.u8();
		if (state & ~31u) return false;
		mine.empty = state & 1; mine.shutDown = state & 2; mine.runningOut = state & 4; mine.ours = state & 8;
		mine.productive = state & 16;
		mine.income = read.u32(); mine.potential = read.u32(); mine.workers = read.u16(); mine.mostWorkers = read.u16();
	}
	for (std::size_t i = 0; i < value.samCount; ++i)
	{
		value.sams[i].sector = read.u8(); value.sams[i].condition = read.i8(); value.sams[i].hackStatus = read.i8();
	}
	for (std::size_t i = 0; i < value.refuelCount; ++i)
	{
		value.refuels[i].sector = read.u8(); value.refuels[i].available = read.flag();
	}
	for (std::size_t i = 0; i < value.prisonCount; ++i)
	{
		value.prisons[i].sector = read.u8();
		for (std::uint16_t& count : value.prisons[i].prisoners) count = read.u16();
	}
	value.available = true;
	if (!read.done() || !ValidCoopCampaignKnowledge(value)) return false;
	output = value;
	return true;
}

// The order that moves the landing zone of hired mercs, by stock's two clicks on
// the airspace map: the zone the player saw and the sector they put it down in.
inline constexpr std::uint16_t CoopCampaignLandingOrder = CoopBookOrderKind(CoopBookChapter::Country, 0);

struct CoopCampaignLandingMove
{
	std::uint8_t seenX = 0, seenY = 0;
	std::uint8_t x = 0, y = 0;
};

// Why it stays where it is: the detail of the order's answer.
enum class CoopCampaignLandingRefusal : std::uint8_t
{
	None,
	JustStarted,    // nobody has landed yet: the first mercs go where the campaign starts
	MovedAlready,   // somebody else, or the enemy's airspace, moved it first
	ClosedSector,   // nobody can stand there
	EnemyAirspace   // they cannot be flown there
};

inline bool ValidCoopCampaignLandingMove(const CoopCampaignLandingMove& move) noexcept
{
	const auto inside = [](std::uint8_t value) { return value >= 1 && value <= 16; };
	return inside(move.seenX) && inside(move.seenY) && inside(move.x) && inside(move.y);
}

inline bool WriteCoopCampaignLandingMove(const CoopCampaignLandingMove& move, CoopBookWriter& order)
{
	if (!ValidCoopCampaignLandingMove(move)) return false;
	order.u8(move.seenX); order.u8(move.seenY); order.u8(move.x); order.u8(move.y);
	return true;
}

inline bool ReadCoopCampaignLandingMove(const std::vector<std::uint8_t>& bytes, CoopCampaignLandingMove& output)
{
	CoopBookReader read(bytes);
	CoopCampaignLandingMove move;
	move.seenX = read.u8(); move.seenY = read.u8(); move.x = read.u8(); move.y = read.u8();
	if (!read.done() || !ValidCoopCampaignLandingMove(move)) return false;
	output = move;
	return true;
}
}
#endif
