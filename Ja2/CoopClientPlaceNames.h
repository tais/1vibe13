#ifndef COOP_CLIENT_PLACE_NAMES_H
#define COOP_CLIENT_PLACE_NAMES_H

#include <Multiplayer/CoopCampaignKnowledge.h>

// Stock names a sector by what the team knows of it (GetSectorIDString): where it
// has been, the towns and the SAM sites it has found. Its own tables hold that, and a
// client has none of its own to put there: this fills them from the server's record.
void TellStockWhatTheTeamKnows(const CoopSession::CoopCampaignKnowledge& record) noexcept;

#endif
