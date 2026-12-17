#ifndef JA2_DEDICATED_COOP_CAMPAIGN_MAP_H
#define JA2_DEDICATED_COOP_CAMPAIGN_MAP_H
#include "CoopCampaignMap.h"

// Main-thread, read-only capture of what stock's strategic map shows from the
// campaign (M1b): per surface sector stock's MilitiaInSectorOfRank for the
// three ranks DrawTownMilitiaForcesOnMap draws, and the two answers
// ToggleShowMilitiaMode asks (DoesPlayerHaveAnyMilitia,
// IsAnyOneOnPlayersTeamOnThisAssignment(TRAIN_TOWN)). Returns nullptr on
// success, a static diagnostic on failure. Output is transactional; the caller
// publishes unavailable on failure, never a partial map.
const char* CaptureDedicatedCoopCampaignMap(CoopSession::CoopCampaignMap& output) noexcept;
#endif
