#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MILITIA_BOX_PANEL_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MILITIA_BOX_PANEL_H

#include "FullEngineCoopClientMilitiaBox.h"

#include <cstdint>

// Stock's militia box on the co-op client's map: its pictures, places, words and help
// texts (Map Screen Interface Map.cpp), drawn into the frame buffer every frame.

struct FullEngineCoopClientMilitiaBoxHit
{
	enum class Part : std::uint8_t { Outside, Panel, Region, Rank, UnassignAll, Auto, Done };
	Part part = Part::Outside;
	std::int32_t index = -1; // the region, or the rank of a small button
	friend bool operator==(FullEngineCoopClientMilitiaBoxHit a, FullEngineCoopClientMilitiaBoxHit b) noexcept
	{
		return a.part == b.part && a.index == b.index;
	}
};

// Loads the pictures once; false (logged once): the box cannot open on this client.
bool FullEngineCoopClientMilitiaBoxReady() noexcept;
void RenderFullEngineCoopClientMilitiaBox(const FullEngineCoopClientMilitiaBox& box, FullEngineCoopClientMilitiaBoxHit pressed,
	std::int32_t mouseX, std::int32_t mouseY, std::uint64_t nowMs) noexcept;
FullEngineCoopClientMilitiaBoxHit FullEngineCoopClientMilitiaBoxAt(const FullEngineCoopClientMilitiaBox& box, std::int32_t x,
	std::int32_t y) noexcept;
// The middle of a part, for the test client; false when it is not on the box now.
bool FullEngineCoopClientMilitiaBoxPlace(const FullEngineCoopClientMilitiaBox& box, FullEngineCoopClientMilitiaBoxHit part,
	std::int32_t& x, std::int32_t& y) noexcept;

#endif
