#ifndef JA2_DEDICATED_COOP_CAMPAIGN_TEAM_H
#define JA2_DEDICATED_COOP_CAMPAIGN_TEAM_H
#include "CoopCampaignTeam.h"

// Main-thread, read-only capture of the player team for stock's strategic-map
// team list (S2): each active OUR_TEAM soldier with stock's own results for the
// list's columns (mapscreen.cpp GetMapscreenMercDestinationString,
// GetMapscreenMercDepartureString, DrawAssignment), its colours and its sort
// keys. Returns nullptr on success, a static diagnostic on failure. Output is
// transactional; the caller publishes unavailable on failure, never a partial team.
const char* CaptureDedicatedCoopCampaignTeam(CoopSession::CoopCampaignTeam& output) noexcept;
#endif
