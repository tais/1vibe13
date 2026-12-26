#ifndef MULTIPLAYER_COOP_MAP_DETAILS_H
#define MULTIPLAYER_COOP_MAP_DETAILS_H

#include "CoopBook.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace CoopSession
{
// Page 1 of the shared book's chapter Country: what else stock's map shows beside the
// country itself. The money the day brings in and costs, under the map; the sectors below
// the ground the team has been in, and no other, for the map's three lower levels; and
// which of the sectors the team has been in use the campaign's other map, for the small
// picture of the selected sector.
inline constexpr std::uint8_t CoopMapDetailsPage = 1;
inline constexpr std::uint8_t CoopMapDeepestLevel = 3;         // stock's MAX_DEPTH_OF_MAP
inline constexpr std::size_t CoopMapDetailsSectors = 256;      // CoopCampaignMapSector's order

struct CoopUndergroundSector
{
	std::uint8_t level = 1, sector = 0;
	bool otherMap = false;
	bool creatures = false;   // stock names a sector without a name of its own by them
	std::uint16_t items = 0;
	friend bool operator<(const CoopUndergroundSector& left, const CoopUndergroundSector& right) noexcept
	{
		return left.level != right.level ? left.level < right.level : left.sector < right.sector;
	}
};
struct CoopMapDetails
{
	std::int32_t dailyIncome = 0, dailyExpenses = 0;
	std::array<bool, CoopMapDetailsSectors> otherMap{};
	std::vector<CoopUndergroundSector> below;   // in the order of operator<, each once
	// The sector, or null: the team has not been there.
	const CoopUndergroundSector* at(std::uint8_t level, std::size_t sector) const noexcept
	{
		for (const auto& one : below) if (one.level == level && one.sector == sector) return &one;
		return nullptr;
	}
};

inline bool ValidCoopMapDetails(const CoopMapDetails& value) noexcept
{
	for (std::size_t i = 0; i < value.below.size(); ++i)
		if (value.below[i].level < 1 || value.below[i].level > CoopMapDeepestLevel ||
			(i && !(value.below[i - 1] < value.below[i]))) return false;
	return true;
}

inline bool WriteCoopMapDetails(const CoopMapDetails& value, CoopBookWriter& page)
{
	if (!ValidCoopMapDetails(value)) return false;
	page.i32(value.dailyIncome); page.i32(value.dailyExpenses);
	for (std::size_t i = 0; i < CoopMapDetailsSectors; i += 8)
	{
		unsigned bits = 0;
		for (unsigned bit = 0; bit < 8; ++bit) bits |= (value.otherMap[i + bit] ? 1u : 0u) << bit;
		page.u8(static_cast<std::uint8_t>(bits));
	}
	page.u16(static_cast<std::uint16_t>(value.below.size()));
	for (const auto& one : value.below)
	{
		page.u8(one.level); page.u8(one.sector);
		page.u8(static_cast<std::uint8_t>((one.otherMap ? 1u : 0u) | (one.creatures ? 2u : 0u)));
		page.u16(one.items);
	}
	return true;
}

inline bool ReadCoopMapDetails(const std::vector<std::uint8_t>& bytes, CoopMapDetails& output)
{
	CoopBookReader page(bytes);
	CoopMapDetails value;
	value.dailyIncome = page.i32(); value.dailyExpenses = page.i32();
	for (std::size_t i = 0; i < CoopMapDetailsSectors; i += 8)
	{
		const unsigned bits = page.u8();
		for (unsigned bit = 0; bit < 8; ++bit) value.otherMap[i + bit] = (bits >> bit & 1u) != 0;
	}
	const std::size_t count = page.count(5);
	value.below.reserve(count);
	for (std::size_t i = 0; i < count; ++i)
	{
		CoopUndergroundSector one;
		one.level = page.u8(); one.sector = page.u8();
		const unsigned bits = page.u8();
		if (bits > 3) return false;
		one.otherMap = (bits & 1u) != 0; one.creatures = (bits & 2u) != 0;
		one.items = page.u16();
		value.below.push_back(one);
	}
	if (!page.done() || !ValidCoopMapDetails(value)) return false;
	output = std::move(value);
	return true;
}
}
#endif
