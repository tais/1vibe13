#ifndef MULTIPLAYER_COOP_UNDERGROUND_H
#define MULTIPLAYER_COOP_UNDERGROUND_H

#include "CoopBook.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

// Page 1 of the shared book's chapter Country (CoopCampaignKnowledge.h is page 0): the
// sectors below the ground the team has been in, for the three lower levels of stock's
// strategic map. A mine or a cellar nobody has entered is not on the page: stock blackens
// it, and so does a client that is not told about it.
namespace CoopSession
{
inline constexpr std::uint8_t CoopUndergroundPage = 1;
inline constexpr std::uint8_t CoopUndergroundLevels = 3;   // stock's MAX_DEPTH_OF_MAP
inline constexpr std::size_t MaximumCoopUndergroundSectors = 256 * CoopUndergroundLevels;
inline constexpr std::size_t CoopUndergroundRowBytes = 5;

struct CoopUndergroundSector
{
	std::uint8_t level = 1;    // 1 to 3
	std::uint8_t sector = 0;   // CoopCampaignMapSector
	std::uint16_t items = 0;   // the seen items lying there
	bool lair = false;         // creatures live there: stock's name of the place says so
};

// Rows in the order of level and sector, each once.
inline void WriteCoopUnderground(CoopBookWriter& page, std::vector<CoopUndergroundSector> sectors)
{
	const auto key = [](const CoopUndergroundSector& row) { return row.level * 256 + row.sector; };
	std::sort(sectors.begin(), sectors.end(), [&](const auto& a, const auto& b) { return key(a) < key(b); });
	sectors.erase(std::unique(sectors.begin(), sectors.end(), [&](const auto& a, const auto& b) { return key(a) == key(b); }),
		sectors.end());
	page.u16(static_cast<std::uint16_t>((std::min)(sectors.size(), MaximumCoopUndergroundSectors)));
	for (std::size_t i = 0; i < sectors.size() && i < MaximumCoopUndergroundSectors; ++i)
	{
		page.u8(sectors[i].level);
		page.u8(sectors[i].sector);
		page.u16(sectors[i].items);
		page.flag(sectors[i].lair);
	}
}

inline bool ReadCoopUnderground(const std::vector<std::uint8_t>& bytes, std::vector<CoopUndergroundSector>& output)
{
	CoopBookReader read(bytes);
	std::vector<CoopUndergroundSector> sectors;
	const std::size_t count = read.count(CoopUndergroundRowBytes);
	if (count > MaximumCoopUndergroundSectors) return false;
	sectors.reserve(count);
	int last = 0;
	for (std::size_t i = 0; i < count; ++i)
	{
		CoopUndergroundSector row;
		row.level = read.u8();
		row.sector = read.u8();
		row.items = read.u16();
		row.lair = read.flag();
		const int key = row.level * 256 + row.sector;
		if (!read.ok() || row.level < 1 || row.level > CoopUndergroundLevels || (i && key <= last)) return false;
		last = key;
		sectors.push_back(row);
	}
	if (!read.done()) return false;
	output = std::move(sectors);
	return true;
}

// The sector as the team knows it, or null: never been there.
inline const CoopUndergroundSector* FindCoopUnderground(const std::vector<CoopUndergroundSector>& sectors,
	std::uint8_t level, std::size_t sector) noexcept
{
	for (const CoopUndergroundSector& row : sectors)
		if (row.level == level && row.sector == sector) return &row;
	return nullptr;
}
}

#endif
