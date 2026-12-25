#ifndef JA2_DEDICATED_COOP_LANDING_ZONE_H
#define JA2_DEDICATED_COOP_LANDING_ZONE_H
#include "CoopCampaignAction.h"

// Moves the landing zone of hired mercs, by the rules of stock's click on the
// airspace map (MAP_EVENT_CLICK_SECTOR, CanMoveBullseyeAndClickedOnIt), and
// takes everyone already on their way there along. `seen` is the zone the
// player saw (PackCoopCampaignLandingZone). Nothing changes on a refusal.
CoopSession::CoopCampaignLandingRefusal MoveDedicatedCoopLandingZone(std::uint64_t seen, std::uint8_t x,
	std::uint8_t y) noexcept;
#endif
