#ifndef MULTIPLAYER_COOP_INTEL_MAP_H
#define MULTIPLAYER_COOP_INTEL_MAP_H

#include "CoopBook.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace CoopSession
{
// The book's chapter Intel: stock's two maps behind the buttons beside the filters.
// Page 0 is the map of what the team has learned (DetermineMapIntelData): people of
// note, raids, transports, turncoats and where the quests under way lead. Page 1 is the
// weather of every sector. Sectors are numbered as stock's SECTOR(x, y), 0 to 255.
inline constexpr std::uint8_t CoopIntelPage = 0, CoopWeatherPage = 1;
inline constexpr std::size_t CoopIntelSectors = 256;
// Stock's map shades end long before this one; the client asks its own table once more.
inline constexpr std::uint8_t CoopIntelColours = 64;
inline constexpr std::size_t MaximumCoopIntelSymbols = 24;
// InqMapInfo's two texts without their ends.
inline constexpr std::size_t MaximumCoopIntelLines = 1023, MaximumCoopIntelWord = 127;
inline constexpr std::uint8_t CoopWeatherKinds = 5;

struct CoopIntelSector
{
	std::uint8_t sector = 0;
	// The shade of the sector; 0 is stock's dark one, for a sector without a colour.
	std::uint8_t colour = 0;
	// Frames of stock's symbol sheet, the first at the bottom.
	std::vector<std::uint8_t> symbols;
	// For the sector's information box, every line with its end.
	std::wstring lines;
	// In the middle of the sector on the map itself.
	std::wstring word;
	bool empty() const noexcept { return colour == 0 && symbols.empty() && lines.empty() && word.empty(); }
};

struct CoopIntelMap
{
	bool available = false;
	// Only sectors with something in them, in order.
	std::vector<CoopIntelSector> sectors;
	const CoopIntelSector* at(std::size_t sector) const noexcept
	{
		for (const auto& known : sectors)
			if (known.sector == sector) return &known;
		return nullptr;
	}
};

struct CoopWeatherMap
{
	bool available = false;
	// Rain, sandstorms or snow can come: without them stock has no such button.
	bool changes = false;
	// SectorInfo's usWeather: nothing, rain, thunderstorm, sandstorm, snow.
	std::array<std::uint8_t, CoopIntelSectors> kinds{};
};

// The page is always written: a script may add more words than fit, and then they
// become shorter, and at last go.
inline void WriteCoopIntelMap(const CoopIntelMap& map, CoopBookWriter& output)
{
	constexpr std::array<std::pair<std::size_t, std::size_t>, 3> room{{
		{MaximumCoopIntelLines, MaximumCoopIntelWord}, {200, 40}, {0, 0}}};
	for (const auto& texts : room)
	{
		CoopBookWriter rows;
		std::uint16_t count = 0;
		int last = -1;
		for (const auto& known : map.sectors)
		{
			if (known.empty() || known.sector <= last) continue;
			last = known.sector;
			++count;
			rows.u8(known.sector);
			rows.u8(known.colour < CoopIntelColours ? known.colour : std::uint8_t(0));
			const std::size_t symbols = (std::min)(known.symbols.size(), MaximumCoopIntelSymbols);
			rows.u8(static_cast<std::uint8_t>(symbols));
			for (std::size_t symbol = 0; symbol < symbols; ++symbol) rows.u8(known.symbols[symbol]);
			rows.text(known.lines.c_str(), texts.first);
			rows.text(known.word.c_str(), texts.second);
		}
		if (rows.size() + 2 > MaximumCoopBookPageBytes) continue;
		output.u16(count);
		output.raw(rows.bytes().data(), rows.size());
		return;
	}
}

// False, and nothing in `output`, for bytes that are no such page.
inline bool ReadCoopIntelMap(const std::vector<std::uint8_t>& bytes, CoopIntelMap& output)
{
	output = {};
	CoopIntelMap map;
	CoopBookReader page(bytes);
	// A row without symbols and texts has seven bytes.
	const std::size_t count = page.count(7);
	if (!page.ok() || count > CoopIntelSectors) return false;
	int last = -1;
	for (std::size_t row = 0; row < count; ++row)
	{
		CoopIntelSector known;
		known.sector = page.u8();
		known.colour = page.u8();
		const std::size_t symbols = page.u8();
		if (!page.ok() || known.sector <= last || known.colour >= CoopIntelColours || symbols > MaximumCoopIntelSymbols)
			return false;
		last = known.sector;
		for (std::size_t symbol = 0; symbol < symbols; ++symbol) known.symbols.push_back(page.u8());
		known.lines = page.text(MaximumCoopIntelLines);
		known.word = page.text(MaximumCoopIntelWord);
		if (!page.ok()) return false;
		map.sectors.push_back(std::move(known));
	}
	if (!page.done()) return false;
	map.available = true;
	output = std::move(map);
	return true;
}

inline void WriteCoopWeatherMap(const CoopWeatherMap& map, CoopBookWriter& page)
{
	page.flag(map.changes);
	for (const std::uint8_t kind : map.kinds) page.u8(kind < CoopWeatherKinds ? kind : std::uint8_t(0));
}

inline bool ReadCoopWeatherMap(const std::vector<std::uint8_t>& bytes, CoopWeatherMap& output) noexcept
{
	output = {};
	CoopWeatherMap map;
	CoopBookReader page(bytes);
	map.changes = page.flag();
	for (std::uint8_t& kind : map.kinds)
	{
		kind = page.u8();
		if (kind >= CoopWeatherKinds) return false;
	}
	if (!page.done()) return false;
	map.available = true;
	output = map;
	return true;
}
}
#endif
