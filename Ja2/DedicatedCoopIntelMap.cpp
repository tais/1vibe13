#include "DedicatedCoopIntelMap.h"

#include "Campaign Types.h"
#include "GameSettings.h"
#include "Map Screen Interface Map.h"

#include <Multiplayer/CoopIntelMap.h>

#include <cstdio>
#include <cwchar>

// Stock works its intel map out each time it draws it (DrawMap); not in a header.
extern void DetermineMapIntelData(INT32 asSectorZ);

namespace
{
using namespace CoopSession;

template <std::size_t Size>
std::wstring TextOf(const CHAR16 (&text)[Size])
{
	return std::wstring(text, wcsnlen(text, Size));
}

// Every player can open the map over a loaded sector too; not while one loads.
bool SomeoneHasTheMap(const CoopBookView& view) { return view.strategic || view.tactical; }
}

void WriteDedicatedCoopIntelMap(const CoopBookView& view, CoopBookPublisher& book)
{
	if (!SomeoneHasTheMap(view)) return;
	// It ends in a script of the campaign. Where that fails, the team still sees what it found
	// out and bought.
	try { DetermineMapIntelData(0); }
	catch (...)
	{
		static bool said = false;
		if (!said) std::fputs("[dedicated] the campaign's script about the intel map failed\n", stderr);
		said = true;
	}
	CoopIntelMap map;
	map.available = true;
	for (std::size_t sector = 0; sector < CoopIntelSectors; ++sector)
	{
		const InqMapInfo& info = gMapIntelData[sector];
		CoopIntelSector known;
		known.sector = static_cast<std::uint8_t>(sector);
		known.colour = info.mapcolour < MAP_SHADE_MAX ? info.mapcolour : UINT8(MAP_SHADE_BLACK);
		for (const int symbol : info.symbols)
			if (symbol >= 0 && symbol < 256) known.symbols.push_back(static_cast<std::uint8_t>(symbol));
		known.lines = TextOf(info.text);
		known.word = TextOf(info.shorttext);
		if (!known.empty()) map.sectors.push_back(std::move(known));
	}
	CoopBookWriter page;
	WriteCoopIntelMap(map, page);
	(void)book.write(CoopBookChapter::Intel, CoopIntelPage, page.bytes());
}

void WriteDedicatedCoopWeatherMap(const CoopBookView& view, CoopBookPublisher& book)
{
	if (!SomeoneHasTheMap(view)) return;
	CoopWeatherMap map;
	map.changes = gGameExternalOptions.gfAllowRain || gGameExternalOptions.gfAllowSandStorms ||
		gGameExternalOptions.gfAllowSnow;
	for (std::size_t sector = 0; sector < CoopIntelSectors; ++sector)
		if (SectorInfo[sector].usWeather < CoopWeatherKinds)
			map.kinds[sector] = static_cast<std::uint8_t>(SectorInfo[sector].usWeather);
	CoopBookWriter page;
	WriteCoopWeatherMap(map, page);
	(void)book.write(CoopBookChapter::Intel, CoopWeatherPage, page.bytes());
}
