#ifndef COOP_CLIENT_MAP_COLOURS_H
#define COOP_CLIENT_MAP_COLOURS_H

#include <Multiplayer/CoopMapColours.h>

#include "FullEngineCoopClientMapFilters.h"

#include <cstdint>
#include <vector>

// Stock's Disease, Weather and Intel buttons under the strategic map, and what they show
// (Map Screen Interface Map.cpp): a colour over every sector, the corpses and points of a
// sick sector, and the marks and words of places the team was told of.

// The page, or null while there is none. Holds until the next call.
const CoopSession::CoopMapColours* CoopClientMapColours() noexcept;

// Whether stock has this button in this campaign; the first six always.
bool CoopClientMapFilterOffered(FullEngineCoopClientMapFilter filter) noexcept;
// The places from left to right that the offered ones of the three take: 0, 1, 2.
std::int32_t CoopClientMapFilterPlace(FullEngineCoopClientMapFilter filter) noexcept;

// Stock's shade (MAP_SHADE) of a sector on one of the three maps; without the page the
// darkened one, as stock has where nothing is known.
std::int32_t CoopClientMapColourOf(FullEngineCoopClientMapFilters::Colour colour, std::size_t sector) noexcept;

void LoadCoopClientMapColours() noexcept;
// ShowDiseaseOnMap: over the shades, under the map's icons.
void DrawCoopClientMapDisease() noexcept;
// ShowIntelOnMap: over everything on the map.
void DrawCoopClientMapIntel() noexcept;
// How many marks the Intel map had when it was last drawn, for the probes.
std::uint32_t CoopClientMapIntelMarks() noexcept;
// AddIntelAndQuestTextToBox: the lines for a sector's box.
std::vector<std::wstring> CoopClientMapIntelLines(std::size_t sector);

#endif
