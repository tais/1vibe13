#ifndef MULTIPLAYER_COOP_CAMPAIGN_KNOWLEDGE_H
#define MULTIPLAYER_COOP_CAMPAIGN_KNOWLEDGE_H

#include "CoopCampaignMap.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>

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
// Full replacement. The sector and town tables have a fixed size; the short
// lists after them carry their own length.
inline constexpr const char* CoopCampaignKnowledgeMessageName = "coop.campaign.knowledge";
inline constexpr std::size_t CoopCampaignKnowledgeTowns = 50;         // stock's MAX_TOWNS
inline constexpr std::size_t CoopCampaignKnowledgeMines = 64;
inline constexpr std::size_t CoopCampaignKnowledgeSamSites = 50;      // stock's MAX_NUMBER_OF_SAMS
inline constexpr std::size_t CoopCampaignKnowledgeRefuelSites = 30;   // stock's MAX_NUMBER_OF_REFUEL_SITES
inline constexpr std::size_t CoopCampaignKnowledgePrisons = 32;
inline constexpr std::size_t CoopCampaignKnowledgePrisonerKinds = 8;  // stock's PRISONER_MAX
inline constexpr std::uint8_t CoopCampaignHelicopterSteps = 16;       // parts of a flight between two sectors

inline constexpr std::size_t CoopCampaignKnowledgeHeaderSize = 32;
inline constexpr std::size_t CoopCampaignKnowledgeSectorWireSize = 10;
inline constexpr std::size_t CoopCampaignKnowledgeTownWireSize = 4;
inline constexpr std::size_t CoopCampaignKnowledgeMineWireSize = 16;
inline constexpr std::size_t CoopCampaignKnowledgeSamWireSize = 3;
inline constexpr std::size_t CoopCampaignKnowledgeRefuelWireSize = 2;
inline constexpr std::size_t CoopCampaignKnowledgePrisonWireSize = 1 + 2 * CoopCampaignKnowledgePrisonerKinds;
// Landing zone and helicopter, then the four lists' lengths.
inline constexpr std::size_t CoopCampaignKnowledgeSingleWireSize = 8 + 4;
inline constexpr std::size_t MinimumAvailableCoopCampaignKnowledgeWireSize = CoopCampaignKnowledgeHeaderSize +
	CoopCampaignMapSectors * CoopCampaignKnowledgeSectorWireSize +
	CoopCampaignKnowledgeTowns * CoopCampaignKnowledgeTownWireSize + CoopCampaignKnowledgeSingleWireSize;
inline constexpr std::size_t MaximumCoopCampaignKnowledgeWireSize = MinimumAvailableCoopCampaignKnowledgeWireSize +
	CoopCampaignKnowledgeMines * CoopCampaignKnowledgeMineWireSize +
	CoopCampaignKnowledgeSamSites * CoopCampaignKnowledgeSamWireSize +
	CoopCampaignKnowledgeRefuelSites * CoopCampaignKnowledgeRefuelWireSize +
	CoopCampaignKnowledgePrisons * CoopCampaignKnowledgePrisonWireSize;
static_assert(MinimumAvailableCoopCampaignKnowledgeWireSize == 2804 && MaximumCoopCampaignKnowledgeWireSize == 4582,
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
	std::uint64_t sessionEpoch = 0, revision = 0;
	// Unavailable is an explicit replacement: nothing is known.
	bool available = false;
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
using CoopCampaignKnowledgeBytes = std::array<std::uint8_t, MaximumCoopCampaignKnowledgeWireSize>;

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
	if (!value.sessionEpoch || !value.revision) return false;
	if (!CoopCampaignKnowledgeListEnds(value.mines, value.mineCount) ||
		!CoopCampaignKnowledgeListEnds(value.sams, value.samCount) ||
		!CoopCampaignKnowledgeListEnds(value.refuels, value.refuelCount) ||
		!CoopCampaignKnowledgeListEnds(value.prisons, value.prisonCount)) return false;
	const auto position = [](std::uint8_t x, std::uint8_t y) { return x >= 1 && x <= 16 && y >= 1 && y <= 16; };
	if (!value.available)
	{
		if (value.mineCount || value.samCount || value.refuelCount || value.prisonCount || value.landingX ||
			value.landingY || value.justStarted) return false;
		if (!std::all_of(value.sectors.begin(), value.sectors.end(),
				[](const auto& sector) { return sector == CoopCampaignKnowledgeSector{}; }) ||
			!std::all_of(value.towns.begin(), value.towns.end(),
				[](const auto& town) { return town == CoopCampaignKnowledgeTown{}; })) return false;
	}
	else if (!position(value.landingX, value.landingY)) return false;
	if (value.helicopter)
	{
		if (!value.available || !position(value.helicopterX, value.helicopterY) ||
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

// Everything but the epoch and the revision.
inline bool SameCoopCampaignKnowledgeContent(const CoopCampaignKnowledge& a, const CoopCampaignKnowledge& b) noexcept
{
	return a.available == b.available && a.sectors == b.sectors && a.towns == b.towns && a.landingX == b.landingX &&
		a.landingY == b.landingY && a.justStarted == b.justStarted && a.helicopter == b.helicopter &&
		a.helicopterX == b.helicopterX && a.helicopterY == b.helicopterY && a.helicopterNextX == b.helicopterNextX &&
		a.helicopterNextY == b.helicopterNextY && a.helicopterStep == b.helicopterStep &&
		a.helicopterPassengers == b.helicopterPassengers && a.mineCount == b.mineCount && a.samCount == b.samCount &&
		a.refuelCount == b.refuelCount && a.prisonCount == b.prisonCount && a.mines == b.mines && a.sams == b.sams &&
		a.refuels == b.refuels && a.prisons == b.prisons;
}

inline bool SameCoopCampaignKnowledge(const CoopCampaignKnowledge& a, const CoopCampaignKnowledge& b) noexcept
{
	return a.sessionEpoch == b.sessionEpoch && a.revision == b.revision && SameCoopCampaignKnowledgeContent(a, b);
}

// 32 bytes unavailable, 2,804 to 4,582 available. No native pointers, padding
// or gameplay authority cross this channel.
inline bool EncodeCoopCampaignKnowledge(const CoopCampaignKnowledge& value, CoopCampaignKnowledgeBytes& output,
	std::size_t& size) noexcept
{
	if (!ValidCoopCampaignKnowledge(value)) return false;
	output.fill(0);
	std::size_t at = 0;
	const auto put = [&](std::uint64_t number, unsigned count) {
		for (unsigned i = 0; i < count; ++i) output[at++] = static_cast<std::uint8_t>(number >> (8 * i));
	};
	const auto bits = [](std::initializer_list<bool> values) {
		unsigned byte = 0, bit = 0;
		for (const bool one : values) byte |= (one ? 1u : 0u) << bit++;
		return byte;
	};
	put('J', 1); put('2', 1); put('M', 1); put('K', 1);
	put(CurrentProtocolVersion, 2); put(1, 1); put(value.available ? 1 : 0, 1);
	put(value.sessionEpoch, 8); put(value.revision, 8);
	at = CoopCampaignKnowledgeHeaderSize;
	if (value.available)
	{
		for (const auto& sector : value.sectors)
		{
			put(bits({sector.visited, sector.airOurs, sector.airTheirs, sector.controlShown, sector.enemyControlled,
				sector.onceOurs, sector.enemyHelicopter}), 1);
			put(static_cast<unsigned>(sector.enemies) | static_cast<unsigned>(sector.enemyHeading) << 2 |
				static_cast<unsigned>(sector.highlight) << 6, 1);
			put(static_cast<unsigned>(sector.militiaHeading) | static_cast<unsigned>(sector.samCoverage) << 4, 1);
			put(sector.landform, 1); put(sector.enemyCount, 2); put(sector.enemyVehicles, 1);
			put(sector.militiaTraining, 1); put(sector.items, 2);
		}
		for (const auto& town : value.towns)
		{
			put(bits({town.known, town.icon, town.loyaltyShown, town.loyaltyTooLow}), 1);
			put(town.loyalty, 1); put(town.control, 1); put(town.sectors, 1);
		}
		put(value.landingX, 1); put(value.landingY, 1);
		put(bits({value.justStarted, value.helicopter}), 1);
		// Two positions of 1..16 fit in a byte each.
		put(value.helicopter ? CoopCampaignMapSector(value.helicopterX, value.helicopterY) : 0, 1);
		put(value.helicopter ? CoopCampaignMapSector(value.helicopterNextX, value.helicopterNextY) : 0, 1);
		put(value.helicopterStep, 1); put(value.helicopterPassengers, 1); put(0, 1);
		put(value.mineCount, 1); put(value.samCount, 1); put(value.refuelCount, 1); put(value.prisonCount, 1);
		for (std::size_t i = 0; i < value.mineCount; ++i)
		{
			const auto& mine = value.mines[i];
			put(mine.sector, 1); put(mine.type, 1); put(mine.town, 1);
			put(bits({mine.empty, mine.shutDown, mine.runningOut, mine.ours, mine.productive}), 1);
			put(mine.income, 4); put(mine.potential, 4); put(mine.workers, 2); put(mine.mostWorkers, 2);
		}
		for (std::size_t i = 0; i < value.samCount; ++i)
		{
			put(value.sams[i].sector, 1); put(static_cast<std::uint8_t>(value.sams[i].condition), 1);
			put(static_cast<std::uint8_t>(value.sams[i].hackStatus), 1);
		}
		for (std::size_t i = 0; i < value.refuelCount; ++i)
		{
			put(value.refuels[i].sector, 1); put(value.refuels[i].available ? 1 : 0, 1);
		}
		for (std::size_t i = 0; i < value.prisonCount; ++i)
		{
			put(value.prisons[i].sector, 1);
			for (const std::uint16_t count : value.prisons[i].prisoners) put(count, 2);
		}
	}
	size = at;
	return true;
}

// Transactional: the output changes only for a whole valid record in its one form.
inline bool DecodeCoopCampaignKnowledge(const std::uint8_t* bytes, std::size_t size, CoopCampaignKnowledge& output) noexcept
{
	if (!bytes || size < CoopCampaignKnowledgeHeaderSize || size > MaximumCoopCampaignKnowledgeWireSize ||
		bytes[0] != 'J' || bytes[1] != '2' || bytes[2] != 'M' || bytes[3] != 'K' || bytes[6] != 1 || bytes[7] > 1)
		return false;
	for (std::size_t i = 24; i < CoopCampaignKnowledgeHeaderSize; ++i) if (bytes[i]) return false;
	// The length is checked for each part before it is read.
	std::size_t at = 4;
	const auto get = [&](unsigned count) {
		std::uint64_t number = 0;
		for (unsigned i = 0; i < count; ++i) number |= static_cast<std::uint64_t>(bytes[at++]) << (8 * i);
		return number;
	};
	const auto byte = [&]() { return static_cast<std::uint8_t>(get(1)); };
	if (get(2) != CurrentProtocolVersion) return false;
	const bool available = bytes[7] != 0;
	if (available ? size < MinimumAvailableCoopCampaignKnowledgeWireSize : size != CoopCampaignKnowledgeHeaderSize) return false;
	CoopCampaignKnowledge value;
	value.available = available;
	at = 8; value.sessionEpoch = get(8); value.revision = get(8);
	at = CoopCampaignKnowledgeHeaderSize;
	if (available)
	{
		for (auto& sector : value.sectors)
		{
			const std::uint8_t flags = byte(), enemies = byte(), headings = byte();
			if (flags & 0x80) return false;
			sector.visited = flags & 1; sector.airOurs = flags & 2; sector.airTheirs = flags & 4;
			sector.controlShown = flags & 8; sector.enemyControlled = flags & 16; sector.onceOurs = flags & 32;
			sector.enemyHelicopter = flags & 64;
			sector.enemies = static_cast<CoopCampaignEnemyKnowledge>(enemies & 3);
			sector.enemyHeading = static_cast<std::uint8_t>((enemies >> 2) & 15);
			sector.highlight = static_cast<CoopCampaignSectorHighlight>(enemies >> 6);
			sector.militiaHeading = headings & 15; sector.samCoverage = static_cast<std::uint8_t>(headings >> 4);
			sector.landform = byte(); sector.enemyCount = static_cast<std::uint16_t>(get(2)); sector.enemyVehicles = byte();
			sector.militiaTraining = byte(); sector.items = static_cast<std::uint16_t>(get(2));
		}
		for (auto& town : value.towns)
		{
			const std::uint8_t flags = byte();
			if (flags & ~15u) return false;
			town.known = flags & 1; town.icon = flags & 2; town.loyaltyShown = flags & 4; town.loyaltyTooLow = flags & 8;
			town.loyalty = byte(); town.control = byte(); town.sectors = byte();
		}
		value.landingX = byte(); value.landingY = byte();
		const std::uint8_t flags = byte(), from = byte(), next = byte();
		if (flags & ~3u) return false;
		value.justStarted = flags & 1; value.helicopter = flags & 2;
		value.helicopterStep = byte(); value.helicopterPassengers = byte();
		if (byte()) return false;
		if (value.helicopter)
		{
			value.helicopterX = static_cast<std::uint8_t>(from % 16 + 1); value.helicopterY = static_cast<std::uint8_t>(from / 16 + 1);
			value.helicopterNextX = static_cast<std::uint8_t>(next % 16 + 1);
			value.helicopterNextY = static_cast<std::uint8_t>(next / 16 + 1);
		}
		else if (from || next) return false;
		value.mineCount = byte(); value.samCount = byte(); value.refuelCount = byte(); value.prisonCount = byte();
		if (value.mineCount > value.mines.size() || value.samCount > value.sams.size() ||
			value.refuelCount > value.refuels.size() || value.prisonCount > value.prisons.size() ||
			size != at + value.mineCount * CoopCampaignKnowledgeMineWireSize +
				value.samCount * CoopCampaignKnowledgeSamWireSize + value.refuelCount * CoopCampaignKnowledgeRefuelWireSize +
				value.prisonCount * CoopCampaignKnowledgePrisonWireSize) return false;
		for (std::size_t i = 0; i < value.mineCount; ++i)
		{
			auto& mine = value.mines[i];
			mine.sector = byte(); mine.type = byte(); mine.town = byte();
			const std::uint8_t state = byte();
			if (state & ~31u) return false;
			mine.empty = state & 1; mine.shutDown = state & 2; mine.runningOut = state & 4; mine.ours = state & 8;
			mine.productive = state & 16;
			mine.income = static_cast<std::uint32_t>(get(4)); mine.potential = static_cast<std::uint32_t>(get(4));
			mine.workers = static_cast<std::uint16_t>(get(2)); mine.mostWorkers = static_cast<std::uint16_t>(get(2));
		}
		for (std::size_t i = 0; i < value.samCount; ++i)
		{
			value.sams[i].sector = byte(); value.sams[i].condition = static_cast<std::int8_t>(byte());
			value.sams[i].hackStatus = static_cast<std::int8_t>(byte());
		}
		for (std::size_t i = 0; i < value.refuelCount; ++i)
		{
			value.refuels[i].sector = byte();
			const std::uint8_t open = byte();
			if (open > 1) return false;
			value.refuels[i].available = open != 0;
		}
		for (std::size_t i = 0; i < value.prisonCount; ++i)
		{
			value.prisons[i].sector = byte();
			for (std::uint16_t& count : value.prisons[i].prisoners) count = static_cast<std::uint16_t>(get(2));
		}
	}
	if (!ValidCoopCampaignKnowledge(value)) return false;
	output = value;
	return true;
}

class CoopCampaignKnowledgeLedger
{
public:
	bool beginSession(std::uint64_t epoch) noexcept
	{
		if (!epoch || value_.sessionEpoch) return false;
		value_ = {}; value_.sessionEpoch = epoch; return true;
	}
	void clear() noexcept { value_ = {}; }
	const CoopCampaignKnowledge& value() const noexcept { return value_; }
	// A captured record (any stamps) becomes the session's next revision when
	// its content changed.
	bool observe(CoopCampaignKnowledge captured) noexcept
	{
		if (!value_.sessionEpoch) return false;
		captured.sessionEpoch = value_.sessionEpoch; captured.revision = value_.revision ? value_.revision : 1;
		if (!ValidCoopCampaignKnowledge(captured)) return false;
		if (value_.revision && !SameCoopCampaignKnowledgeContent(value_, captured))
		{
			if (captured.revision == UINT64_MAX) return false;
			++captured.revision;
		}
		value_ = captured; return true;
	}
private:
	CoopCampaignKnowledge value_;
};
}
#endif
