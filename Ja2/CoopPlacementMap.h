#ifndef COOP_PLACEMENT_MAP_H
#define COOP_PLACEMENT_MAP_H

#include "FullEngineCoopClientPresentationMapPlan.h"

#include <cstdint>
#include <string>

// The map of a sector nobody has entered yet, for the placement screen before its battle
// (Multiplayer/CoopPlacement.h): the server reads the entry points from it, a client draws
// it. Only the file is read; no world is loaded. False: there is no such map, or it cannot
// be read here.
bool ReadCoopPlacementMap(std::uint8_t x, std::uint8_t y, const std::string& map, FullEngineCoopClientPresentationMapPlan& plan) noexcept;

#endif
