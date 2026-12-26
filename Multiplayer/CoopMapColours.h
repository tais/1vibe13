#ifndef MULTIPLAYER_COOP_MAP_COLOURS_H
#define MULTIPLAYER_COOP_MAP_COLOURS_H

#include "CoopBook.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// Page 2 of the shared book's chapter Country: stock's three other maps under the filter
// buttons. The weather of every sector, the disease the team knows of, and Intel: what the
// open quests and bought news say about places. A colour is stock's MAP_SHADE number; 0 is
// the darkened sector.
namespace CoopSession
{
inline constexpr std::uint8_t CoopMapColoursPage = 2;
inline constexpr std::size_t CoopMapColourSectors = 256;
inline constexpr std::uint8_t CoopMapColourEnd = 36;          // stock's MAP_SHADE_MAX
inline constexpr std::uint8_t CoopMapIntelSymbols = 23;       // the last picture of IntelMapSymbols.sti stock names
inline constexpr std::size_t MaximumCoopMapIntelSymbols = 12; // in one sector
inline constexpr std::size_t MaximumCoopMapIntelText = 400, MaximumCoopMapIntelShortText = 60;
inline constexpr std::size_t MaximumCoopMapColoursBytes = 30u * 1024u;

struct CoopMapIntel
{
	std::uint8_t sector = 0, colour = 0;    // CoopCampaignMapSector; the colour
	std::vector<std::uint8_t> symbols;
	std::wstring text;                      // lines of the sector's box, each with its end
	std::wstring shortText;                 // on the map itself
};
struct CoopMapDisease
{
	std::uint8_t sector = 0, colour = 0;
	std::uint16_t corpses = 0;
	std::uint32_t points = 0;               // a hundredth of stock's points
};
struct CoopMapColours
{
	bool weatherMap = false, diseaseMap = false;   // stock makes these buttons only for campaigns that have it
	std::array<std::uint8_t, CoopMapColourSectors> weather{};
	std::vector<CoopMapDisease> disease;           // both by sector, each sector once
	std::vector<CoopMapIntel> intel;
};

inline void WriteCoopMapColours(CoopBookWriter& page, const CoopMapColours& value)
{
	page.flag(value.weatherMap);
	page.flag(value.diseaseMap);
	if (value.weatherMap)
		for (const std::uint8_t colour : value.weather) page.u8(colour);
	page.u16(static_cast<std::uint16_t>(value.disease.size()));
	for (const CoopMapDisease& row : value.disease)
	{
		page.u8(row.sector);
		page.u8(row.colour);
		page.u16(row.corpses);
		page.u32(row.points);
	}
	// What would not fit any more is left out: a page too long would be no page at all.
	CoopBookWriter rows;
	std::uint16_t count = 0;
	for (const CoopMapIntel& row : value.intel)
	{
		CoopBookWriter one;
		one.u8(row.sector);
		one.u8(row.colour);
		const std::size_t symbols = (std::min)(row.symbols.size(), MaximumCoopMapIntelSymbols);
		one.u8(static_cast<std::uint8_t>(symbols));
		for (std::size_t i = 0; i < symbols; ++i) one.u8(row.symbols[i]);
		one.text(row.text.c_str(), MaximumCoopMapIntelText);
		one.text(row.shortText.c_str(), MaximumCoopMapIntelShortText);
		if (page.size() + rows.size() + one.size() > MaximumCoopMapColoursBytes) break;
		for (const std::uint8_t byte : one.bytes()) rows.u8(byte);
		++count;
	}
	page.u16(count);
	for (const std::uint8_t byte : rows.bytes()) page.u8(byte);
}

inline bool ReadCoopMapColours(const std::vector<std::uint8_t>& bytes, CoopMapColours& output)
{
	CoopBookReader read(bytes);
	CoopMapColours value;
	bool sound = true;
	value.weatherMap = read.flag();
	value.diseaseMap = read.flag();
	if (value.weatherMap)
		for (std::uint8_t& colour : value.weather)
		{
			colour = read.u8();
			sound = sound && colour < CoopMapColourEnd;
		}
	const std::size_t sick = read.count(8);
	if (sick > CoopMapColourSectors) return false;
	for (std::size_t i = 0; i < sick && sound; ++i)
	{
		CoopMapDisease row;
		row.sector = read.u8();
		row.colour = read.u8();
		row.corpses = read.u16();
		row.points = read.u32();
		sound = read.ok() && row.colour < CoopMapColourEnd &&
			(value.disease.empty() || value.disease.back().sector < row.sector);
		value.disease.push_back(row);
	}
	const std::size_t known = read.count(7);
	if (!sound || known > CoopMapColourSectors) return false;
	for (std::size_t i = 0; i < known && sound; ++i)
	{
		CoopMapIntel row;
		row.sector = read.u8();
		row.colour = read.u8();
		const std::size_t symbols = read.u8();
		sound = symbols <= MaximumCoopMapIntelSymbols;
		for (std::size_t symbol = 0; symbol < symbols && sound; ++symbol)
		{
			row.symbols.push_back(read.u8());
			sound = row.symbols.back() <= CoopMapIntelSymbols;
		}
		row.text = read.text(MaximumCoopMapIntelText);
		row.shortText = read.text(MaximumCoopMapIntelShortText);
		sound = sound && read.ok() && row.colour < CoopMapColourEnd &&
			(value.intel.empty() || value.intel.back().sector < row.sector);
		value.intel.push_back(std::move(row));
	}
	if (!sound || !read.done()) return false;
	output = std::move(value);
	return true;
}

inline const CoopMapIntel* FindCoopMapIntel(const CoopMapColours& value, std::size_t sector) noexcept
{
	for (const CoopMapIntel& row : value.intel)
		if (row.sector == sector) return &row;
	return nullptr;
}
}

#endif
