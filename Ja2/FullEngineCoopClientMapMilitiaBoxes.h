#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_MILITIA_BOXES_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_MILITIA_BOXES_H

#include <Multiplayer/CoopCampaignMap.h>

#include <array>
#include <cstddef>
#include <cstdint>

// Stock's militia boxes on the strategic map (DrawTownMilitiaForcesOnMap, Map
// Screen Interface Map.cpp) from the server's map record (M1b), and the note
// ToggleShowMilitiaMode puts up when Militia turns on. Per sector stock draws
// the elites' blue boxes, then the regulars' cyan ones, then the greens' green
// ones; each rank draws a 10x box per ten, then a box per one, and the places
// run on across the ranks; DrawMapBoxIcon draws nothing from place 30 on.
// Stock counts places in a UINT8, which wraps only past 255 boxes in a sector
// (more than 2,550 militia there); this model does not copy that wrap. Pure,
// so stock's rules are unit-tested without the renderer.
class FullEngineCoopClientMapMilitiaBoxes
{
public:
	// The record's rank order: stock's GREEN_MILITIA, REGULAR_MILITIA, ELITE_MILITIA.
	enum class Rank : std::uint8_t { Green, Regular, Elite };
	// MERC_ICONS_PER_LINE * ROWS_PER_SECTOR.
	static constexpr std::size_t Places = 30;
	using Counts = std::array<std::uint16_t, CoopSession::CoopCampaignMilitiaRanks>;
	using Frames = std::array<std::uint16_t, Places>;

	// The frames in stock's militia sheet (guiMilitia; the defines in Map
	// Screen Interface Map.cpp): SMALL_BLUE_BOX, SMALL_CYAN_BOX,
	// SMALL_GREEN_BOX and their 10x boxes.
	static constexpr std::uint16_t frame(Rank rank, bool ten) noexcept
	{
		return rank == Rank::Elite ? (ten ? 16 : 7) : rank == Rank::Regular ? (ten ? 15 : 6) : (ten ? 14 : 5);
	}
	// The rank a frame draws.
	static constexpr Rank rankOf(std::uint16_t frame) noexcept
	{
		return frame == 7 || frame == 16 ? Rank::Elite : frame == 6 || frame == 15 ? Rank::Regular : Rank::Green;
	}

	// The frames stock draws for one sector, in its order, up to place 30.
	// Returns how many.
	static std::size_t frames(const Counts& counts, Frames& out) noexcept
	{
		constexpr Rank order[] = {Rank::Elite, Rank::Regular, Rank::Green};
		std::size_t used = 0;
		for (const Rank rank : order)
		{
			const unsigned count = counts[static_cast<std::size_t>(rank)];
			for (unsigned ten = 0; ten < count / 10 && used < Places; ++ten) out[used++] = frame(rank, true);
			for (unsigned one = 0; one < count % 10 && used < Places; ++one) out[used++] = frame(rank, false);
		}
		return used;
	}

	// The note when Militia turns on: none without the record or when stock's
	// DoesPlayerHaveAnyMilitia holds; pMapErrorString[28] while someone trains
	// town militia; zMarksMapScreenText[1] otherwise.
	enum class Note : std::uint8_t { None, Training, NoMilitia };
	static Note note(const CoopSession::CoopCampaignMap* map) noexcept
	{
		if (map == nullptr || !map->available || map->anyMilitia) return Note::None;
		return map->militiaTraining ? Note::Training : Note::NoMilitia;
	}
};

#endif
