#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_KNOWLEDGE_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_KNOWLEDGE_H

#include "FullEngineCoopClientMapFilters.h"

#include <Multiplayer/CoopCampaignKnowledge.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

// What stock's strategic map draws from the server's knowledge record: the
// colour of each sector, the enemies' boxes and the arrows of groups on the
// move (Map Screen Interface Map.cpp). Pure, so stock's rules are unit-tested
// without the renderer.
class FullEngineCoopClientMapKnowledge
{
public:
	using Record = CoopSession::CoopCampaignKnowledge;
	using Sector = CoopSession::CoopCampaignKnowledgeSector;
	using Colour = FullEngineCoopClientMapFilters::Colour;

	// The shades stock's three map colours use. None is the map's own picture.
	// The coloured SAM sites have one shade for each set of sites that cover a
	// sector: Sams and the record's coverage bits.
	static constexpr std::uint8_t None = 0, Unvisited = 1, Blue = 2, Yellow = 3, Red = 4;
	static constexpr std::uint8_t ContestedVisited = 5, Contested = 6, OursVisited = 7, Ours = 8, TheirsVisited = 9,
		Theirs = 10;
	static constexpr std::uint8_t Sams = 11;
	static constexpr std::size_t Shades = Sams + 16;

	static std::uint8_t shade(const Sector& sector, Colour colour) noexcept
	{
		// fillMapColoursForSamSiteAirSpace: the sites that cover the sector.
		if (colour == Colour::AirspaceSams)
			return static_cast<std::uint8_t>(Sams + (sector.samCoverage & 15));
		if (colour == Colour::Airspace)
		{
			// fillMapColoursForAirSpace.
			if (sector.airOurs && sector.airTheirs) return sector.visited ? ContestedVisited : Contested;
			if (sector.airOurs) return sector.visited ? OursVisited : Ours;
			if (sector.airTheirs) return sector.visited ? TheirsVisited : Theirs;
			return None;
		}
		// fillMapColoursForVisitedSectors: a highlight takes the shading's place.
		using Highlight = CoopSession::CoopCampaignSectorHighlight;
		if (sector.highlight == Highlight::Blue) return Blue;
		if (sector.highlight == Highlight::Yellow) return Yellow;
		if (sector.highlight == Highlight::Red) return Red;
		return sector.visited ? None : Unvisited;
	}

	// The frames of stock's box sheet (guiCHARICONS): SMALL_RED_BOX,
	// SMALL_RED_10X_BOX, ENEMY_TANK_BIG and SMALL_QUESTION_MARK.
	static constexpr std::uint16_t EnemyFrame = 6, EnemyTenFrame = 15, TankFrame = 11, UnknownFrame = 8;
	// MERC_ICONS_PER_LINE * ROWS_PER_SECTOR; DrawMapBoxIcon draws nothing beyond.
	static constexpr std::size_t PerLine = 6, Places = 30;
	struct Box
	{
		std::uint16_t frame = 0;
		std::uint8_t place = 0;
	};
	using Boxes = std::array<Box, Places>;

	// ShowEnemiesInSector: the boxes of the counted enemies behind the `used`
	// places of the team's or the militia's own; one tank picture, four places
	// wide and two rows high, stands for the armed vehicles. `tens` is false at
	// 640x480, whose sheet has no 10x boxes. Returns how many.
	static std::size_t enemies(const Sector& sector, std::size_t used, bool tens, Boxes& out) noexcept
	{
		if (sector.enemies != CoopSession::CoopCampaignEnemyKnowledge::Counted) return 0;
		const unsigned count = sector.enemyCount;
		unsigned vehicles = sector.enemyVehicles, ten = tens ? count / 10 : 0, one = tens ? count % 10 : count;
		std::size_t place = used, drawn = 0, secondRow = 0;
		const auto draw = [&](std::uint16_t frame) {
			if (place < Places && drawn < out.size()) out[drawn++] = {frame, static_cast<std::uint8_t>(place)};
		};
		for (unsigned step = 0; step < count && place < Places; ++step)
		{
			if (vehicles && !secondRow && place % PerLine < 3)
			{
				draw(TankFrame);
				secondRow = place + PerLine;
				place += 4;
			}
			else if (vehicles && secondRow && place == secondRow)
			{
				// The tank's second row.
				vehicles = 0;
				place += 4;
				if (one) --one;
			}
			else if (ten) { draw(EnemyTenFrame); --ten; ++place; }
			else if (one) { draw(EnemyFrame); --one; ++place; }
		}
		return drawn;
	}

	// ShowNonPlayerGroupsInMotion, ShowMilitiaInMotion: the arrow frames of a
	// heading, in stock's order north, east, south, west; the militia's four
	// stand behind the enemy's in the sheet. Returns how many.
	using Arrows = std::array<std::uint16_t, 4>;
	static std::size_t arrows(std::uint8_t heading, bool militia, Arrows& out) noexcept
	{
		std::size_t count = 0;
		for (std::uint16_t direction = 0; direction < 4; ++direction)
			if (heading & (1u << direction)) out[count++] = static_cast<std::uint16_t>(direction + (militia ? 4 : 0));
		return count;
	}
	// Whether stock draws forces on the map at all (HandleShowingOfEnemyForcesInSector):
	// with Teams or Militia on, and not before the first mercs land.
	static bool forcesShown(const Record& record, bool teams, bool militia) noexcept
	{
		return record.available && !record.justStarted && (teams || militia);
	}

	static const CoopSession::CoopCampaignKnowledgeMine* mineAt(const Record& record, std::size_t sector) noexcept
	{
		for (std::size_t mine = 0; mine < record.mineCount && mine < record.mines.size(); ++mine)
			if (record.mines[mine].sector == sector) return &record.mines[mine];
		return nullptr;
	}
	static const CoopSession::CoopCampaignKnowledgeSam* samAt(const Record& record, std::size_t sector) noexcept
	{
		for (std::size_t sam = 0; sam < record.samCount && sam < record.sams.size(); ++sam)
			if (record.sams[sam].sector == sector) return &record.sams[sam];
		return nullptr;
	}
	static const CoopSession::CoopCampaignKnowledgePrison* prisonAt(const Record& record, std::size_t sector) noexcept
	{
		for (std::size_t prison = 0; prison < record.prisonCount && prison < record.prisons.size(); ++prison)
			if (record.prisons[prison].sector == sector) return &record.prisons[prison];
		return nullptr;
	}

	// The percent a mine earns of what it could (BlitMineText, AddTextToMineBox).
	static unsigned rate(const CoopSession::CoopCampaignKnowledgeMine& mine) noexcept
	{
		return mine.potential ? static_cast<unsigned>(std::uint64_t{mine.income} * 100 / mine.potential) : 0;
	}
};

#endif
