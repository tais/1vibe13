#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_KNOWLEDGE_LAYERS_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_KNOWLEDGE_LAYERS_H

#include "FullEngineCoopClientMapKnowledge.h"

#include <Multiplayer/CoopIntelMap.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

// The layers of stock's strategic map that need the campaign's knowledge
// (CoopCampaignKnowledge.h), drawn as DrawMap draws them, into the frame buffer
// and with stock's own pictures, fonts and colours. The strategic map calls
// them between its own layers, in DrawMap's order.

// Stock's words for these layers; the Screen gives them.
struct FullEngineCoopClientMapKnowledgeTexts
{
	const wchar_t* const* towns = nullptr;   // pTownNames, by town id
	std::size_t townCount = 0;
	const wchar_t* loyalty = nullptr;        // gsLoyalString[0]
	const wchar_t* samSite = nullptr;        // pLandTypeStrings[SAM_SITE], [REFUEL_SITE]
	const wchar_t* refuelSite = nullptr;
	const wchar_t* mineEmpty = nullptr;      // pwMineStrings[5], [6], [7]
	const wchar_t* mineShutDown = nullptr;
	const wchar_t* mineRunningOut = nullptr;
	std::wstring (*money)(std::int32_t) = nullptr;   // FormatMoney
};

// What the filters let through, and the record they show; a null or
// unavailable record draws nothing.
struct FullEngineCoopClientMapKnowledgeView
{
	const CoopSession::CoopCampaignKnowledge* knowledge = nullptr;
	FullEngineCoopClientMapFilters::Colour colour = FullEngineCoopClientMapFilters::Colour::Normal;
	bool teams = false, militia = false, mines = false, items = false;
	// The two maps that take the shading's place; null: nothing is known yet.
	const CoopSession::CoopIntelMap* intel = nullptr;
	const CoopSession::CoopWeatherMap* weather = nullptr;
	bool movingLanding = false;   // the landing zone is on the cursor (gfInChangeArrivalSectorMode)
	FullEngineCoopClientMapKnowledgeTexts texts;
	bool known() const noexcept { return knowledge != nullptr && knowledge->available; }
	bool airspace() const noexcept
	{
		return colour == FullEngineCoopClientMapFilters::Colour::Airspace ||
			colour == FullEngineCoopClientMapFilters::Colour::AirspaceSams;
	}
};

// What the last frame drew, for the probes.
struct FullEngineCoopClientMapKnowledgeDrawn
{
	std::array<std::uint16_t, FullEngineCoopClientMapKnowledge::Shades> shades{};
	std::uint32_t townIcons = 0, samIcons = 0, siteNames = 0, mineIcons = 0, mineTexts = 0, mineBorders = 0;
	std::uint32_t enemyBoxes = 0, enemyTanks = 0, unknownEnemies = 0, arrows = 0, items = 0;
	std::uint32_t enemyHelicopters = 0;
	// Sectors with the colour of their weather or their intel, and the intel's symbols and words.
	std::uint32_t weather = 0, intelColours = 0, intelSymbols = 0, intelWords = 0;
	bool landing = false, helicopter = false;
	std::uint8_t landingX = 0, landingY = 0;
};
const FullEngineCoopClientMapKnowledgeDrawn& GetFullEngineCoopClientMapKnowledgeDrawn() noexcept;

// Loads the pictures and the map's shaded palettes once, after the map's own
// (LoadMap). A missing one leaves only its layer out, with a line on stderr.
void LoadFullEngineCoopClientMapKnowledgePictures(bool large, bool medium) noexcept;

// The places the team's or the militia's boxes took in each sector
// (CoopCampaignMapSector order): the enemies' boxes follow them.
using FullEngineCoopClientMapPlaces = std::array<std::uint8_t, CoopSession::CoopCampaignMapSectors>;

// ShadeMapElements: directly over the map's picture, under everything else.
void DrawFullEngineCoopClientMapShades(const FullEngineCoopClientMapKnowledgeView& view) noexcept;
// The found prison and hidden towns' pictures, the SAM and refuel sites, the
// mines and their figures: before the towns.
void DrawFullEngineCoopClientMapSites(const FullEngineCoopClientMapKnowledgeView& view) noexcept;
// The bullseye and the mines' grey borders: after the militia's boxes.
void DrawFullEngineCoopClientMapLanding(const FullEngineCoopClientMapKnowledgeView& view) noexcept;
// The enemies and the arrows of groups on the move, then the item counts:
// after the team's boxes.
void DrawFullEngineCoopClientMapForces(const FullEngineCoopClientMapKnowledgeView& view,
	const FullEngineCoopClientMapPlaces& places) noexcept;
// The enemy's helicopters in airspace, and Skyrider's: over everything.
void DrawFullEngineCoopClientMapHelicopters(const FullEngineCoopClientMapKnowledgeView& view) noexcept;
// ShowIntelOnMap: the symbols and words of the intel map, over the helicopters.
void DrawFullEngineCoopClientMapIntel(const FullEngineCoopClientMapKnowledgeView& view) noexcept;

#endif
