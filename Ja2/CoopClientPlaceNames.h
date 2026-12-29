#ifndef COOP_CLIENT_PLACE_NAMES_H
#define COOP_CLIENT_PLACE_NAMES_H

#include <Multiplayer/CoopCampaignKnowledge.h>
#include <Multiplayer/CoopMapDetails.h>
#include <Multiplayer/CoopUnderground.h>

#include <vector>

// Stock names a sector by what the team knows of it (GetSectorIDString): where it
// has been, the towns and the SAM sites it has found. Its own tables hold that, and a
// client has none of its own to put there: this fills them from the server's record.
void TellStockWhatTheTeamKnows(const CoopSession::CoopCampaignKnowledge& record) noexcept;

// The sectors below the ground the team has been in, as stock's own list of them, and
// where the campaign uses a sector's other map: for their names and small pictures.
void TellStockWhatLiesBelow(const std::vector<CoopSession::CoopUndergroundSector>& below,
	const CoopSession::CoopMapDetails& details) noexcept;

#endif
