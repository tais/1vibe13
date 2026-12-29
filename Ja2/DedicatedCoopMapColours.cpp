#include "DedicatedCoopMapColours.h"

#include "Campaign Types.h"
#include "Disease.h"
#include "Game Clock.h"
#include "GameSettings.h"
#include "Map Screen Interface Map.h"
#include "Quests.h"
#include "Town Militia.h"

#include <Multiplayer/CoopCampaignMap.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

// Stock's own, not in a header (Map Screen Interface Map.cpp).
INT32 GetMapColourForWeather(const INT16 sX, const INT16 sY);
INT32 GetMapColourForDisease(const INT16 sX, const INT16 sY);
void DetermineMapIntelData(INT32 asSectorZ);

using namespace CoopSession;

static_assert(CoopMapColourEnd == MAP_SHADE_MAX, "the page's colours are stock's");

namespace
{
std::uint8_t Colour(INT32 colour) noexcept
{
	return static_cast<std::uint8_t>(colour >= 0 && colour < MAP_SHADE_MAX ? colour : MAP_SHADE_BLACK);
}

void CaptureIntel(CoopMapColours& output)
{
	// It works out again what a player would see on opening the map. Its last part is a
	// script; without that the rest still counts.
	try { DetermineMapIntelData(0); }
	catch (...)
	{
		static bool said = false;
		if (!said) std::fputs("[dedicated co-op] stock's script about the quests' places failed; the Intel map lacks them\n", stderr);
		said = true;
	}
	for (std::size_t sector = 0; sector < CoopMapColourSectors; ++sector)
	{
		const InqMapInfo& known = gMapIntelData[SECTOR(sector % 16 + 1, sector / 16 + 1)];
		CoopMapIntel row;
		row.sector = static_cast<std::uint8_t>(sector);
		row.colour = Colour(known.mapcolour);
		for (const int symbol : known.symbols)
			if (symbol >= 0 && symbol <= CoopMapIntelSymbols && row.symbols.size() < MaximumCoopMapIntelSymbols)
				row.symbols.push_back(static_cast<std::uint8_t>(symbol));
		row.text = known.text;
		row.shortText = known.shorttext;
		if (row.colour || !row.symbols.empty() || !row.text.empty() || !row.shortText.empty())
			output.intel.push_back(std::move(row));
	}
}
}

CoopMapColours CaptureDedicatedCoopMapColours()
{
	CoopMapColours value;
	// CreateButtonsForMapBorder.
	value.weatherMap = gGameExternalOptions.gfAllowRain || gGameExternalOptions.gfAllowSandStorms || gGameExternalOptions.gfAllowSnow;
	value.diseaseMap = gGameExternalOptions.fDisease && gGameExternalOptions.fDiseaseStrategic;
	for (std::size_t sector = 0; sector < CoopMapColourSectors; ++sector)
	{
		const INT16 x = static_cast<INT16>(sector % 16 + 1), y = static_cast<INT16>(sector / 16 + 1);
		const SECTORINFO& info = SectorInfo[SECTOR(x, y)];
		// Stock looks the weather up in a table of five.
		if (value.weatherMap && info.usWeather < 5) value.weather[sector] = Colour(GetMapColourForWeather(x, y));
		if (!value.diseaseMap || !((info.usInfectionFlag & SECTORDISEASE_DIAGNOSED_PLAYER) || gubFact[FACT_DISEASE_WHODATA_ACCESS])) continue;
		CoopMapDisease row;
		row.sector = static_cast<std::uint8_t>(sector);
		row.colour = Colour(GetMapColourForDisease(x, y));
		row.corpses = static_cast<std::uint16_t>((std::min<UINT32>)(info.usNumCorpses, UINT16_MAX));
		row.points = static_cast<std::uint32_t>(std::lround((std::max)(info.fDiseasePoints, 0.0f) * 100.0f));
		if (row.colour || row.corpses || row.points) value.disease.push_back(row);
	}
	CaptureIntel(value);
	return value;
}

void WriteDedicatedCoopMapColours(const CoopBookView& view, CoopBookPublisher& book)
{
	if (!view.map()) return;
	// Stock works them out when a player opens one of these maps. Over a loaded sector few do,
	// so there the script runs once for everybody, and again when the campaign's minute has changed
	// or the team's intel: what somebody just bought on the laptop shows at once.
	static std::vector<std::uint8_t> last;
	static std::uint64_t world = 0;
	static UINT32 minute = 0;
	static FLOAT intel = 0.0f;
	if (view.strategic || last.empty() || world != view.worldGeneration || minute != GetWorldTotalMin() || intel != GetIntel())
	{
		CoopBookWriter page;
		WriteCoopMapColours(page, CaptureDedicatedCoopMapColours());
		last = page.bytes();
		world = view.worldGeneration;
		minute = GetWorldTotalMin();
		intel = GetIntel();
	}
	(void)book.write(CoopBookChapter::Country, CoopMapColoursPage, last);
}
