#ifndef COOP_CLIENT_LANDING_H
#define COOP_CLIENT_LANDING_H

#include <cstdint>

class FullEngineCoopClientPresentationActorProxyBank;
class TacticalWorldSnapshot;

// Stock's helicopter for mercs who come by air: its shadow and noise over the landing
// spot, and everybody down the rope and a few steps aside. The server has them on the
// ground already, so a merc who gets an order, a fight or Esc ends it at once.

// Before the world is drawn: dresses the proxies of the mercs still in the air. True
// while the whole view must be drawn again.
bool DressCoopClientLanding(FullEngineCoopClientPresentationActorProxyBank& actors, const TacticalWorldSnapshot& snapshot,
	std::uint64_t worldGeneration) noexcept;
// After the world, before the panels.
void DrawCoopClientLanding() noexcept;
// The tactical view goes away.
void EndCoopClientLanding() noexcept;

#endif
