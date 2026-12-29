#ifndef MULTIPLAYER_COOP_MAP_DETAILS_H
#define MULTIPLAYER_COOP_MAP_DETAILS_H

#include "CoopBook.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace CoopSession
{
// Page 3 of the shared book's chapter Country (0 the country itself, 1 the sectors below
// the ground, 2 the map's colours): what else stock's map shows. The money the day brings
// in and costs, under the map; and which of the sectors the team has been in use the
// campaign's other map, for their small pictures.
inline constexpr std::uint8_t CoopMapDetailsPage = 3;
inline constexpr std::size_t CoopMapDetailsLevels = 4;         // the surface and stock's three below it
inline constexpr std::size_t CoopMapDetailsSectors = 256;      // CoopCampaignMapSector's order

struct CoopMapDetails
{
	std::int32_t dailyIncome = 0, dailyExpenses = 0;
	std::array<std::array<bool, CoopMapDetailsSectors>, CoopMapDetailsLevels> otherMap{};
	bool operator==(const CoopMapDetails& other) const noexcept
	{
		return dailyIncome == other.dailyIncome && dailyExpenses == other.dailyExpenses && otherMap == other.otherMap;
	}
};

inline void WriteCoopMapDetails(const CoopMapDetails& value, CoopBookWriter& page)
{
	page.i32(value.dailyIncome); page.i32(value.dailyExpenses);
	for (const auto& level : value.otherMap)
		for (std::size_t i = 0; i < level.size(); i += 8)
		{
			unsigned bits = 0;
			for (unsigned bit = 0; bit < 8; ++bit) bits |= (level[i + bit] ? 1u : 0u) << bit;
			page.u8(static_cast<std::uint8_t>(bits));
		}
}

inline bool ReadCoopMapDetails(const std::vector<std::uint8_t>& bytes, CoopMapDetails& output)
{
	CoopBookReader page(bytes);
	CoopMapDetails value;
	value.dailyIncome = page.i32(); value.dailyExpenses = page.i32();
	for (auto& level : value.otherMap)
		for (std::size_t i = 0; i < level.size(); i += 8)
		{
			const unsigned bits = page.u8();
			for (unsigned bit = 0; bit < 8; ++bit) level[i + bit] = (bits >> bit & 1u) != 0;
		}
	if (!page.done()) return false;
	output = value;
	return true;
}
}
#endif
