#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_SECTOR_BOX_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_SECTOR_BOX_H

#include "FullEngineCoopClientMapPlot.h"
#include "FullEngineCoopClientMapSectorLines.h"

#include <cstdint>
#include <string>
#include <vector>

// Stock's sector information box (DisplayTownInfo, Map Screen Interface
// TownMine Info.cpp): a right click on a sector opens it at that sector, over
// the map, with the lines of FullEngineCoopClientMapSectorLines and stock's
// two buttons. Exit closes it. Inventory is drawn but greyed: the co-op client
// has no sector inventory screen yet.
struct FullEngineCoopClientMapSectorBoxView
{
	FullEngineCoopClientMapPlot::Sector sector;   // none: no box
	std::uint8_t level = 0;     // below the ground, and the seen items lying there
	std::uint16_t items = 0;
	std::vector<std::wstring> intel;   // what the team was told of the sector, line by line
	const CoopSession::CoopCampaignKnowledge* knowledge = nullptr;
	const CoopSession::CoopCampaignMap* campaignMap = nullptr;
	bool mines = false;         // the Mines filter: a mine's box in place of its town's
	bool exitPressed = false;
	FullEngineCoopClientMapSectorTexts texts;
};

// Where the last frame drew the box and its Exit button.
struct FullEngineCoopClientMapSectorBoxDrawn
{
	bool shown = false;
	std::uint8_t sectorX = 0, sectorY = 0;
	std::int32_t x = 0, y = 0, width = 0, height = 0;
	std::int32_t exitX = 0, exitY = 0, exitWidth = 0, exitHeight = 0;
	bool contains(std::int32_t atX, std::int32_t atY) const noexcept
	{
		return shown && atX >= x && atX < x + width && atY >= y && atY < y + height;
	}
	bool onExit(std::int32_t atX, std::int32_t atY) const noexcept
	{
		return shown && atX >= exitX && atX < exitX + exitWidth && atY >= exitY && atY < exitY + exitHeight;
	}
};

// Draws the box every frame; a view without a sector or a record removes it.
void RenderFullEngineCoopClientMapSectorBox(const FullEngineCoopClientMapSectorBoxView& view) noexcept;
const FullEngineCoopClientMapSectorBoxDrawn& GetFullEngineCoopClientMapSectorBoxDrawn() noexcept;
// The box's lines as last built, for the probes.
const FullEngineCoopClientMapSectorLines::Lines& GetFullEngineCoopClientMapSectorBoxLines() noexcept;

#endif
