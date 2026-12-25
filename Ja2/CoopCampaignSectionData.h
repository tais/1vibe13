#ifndef COOP_CAMPAIGN_SECTION_DATA_H
#define COOP_CAMPAIGN_SECTION_DATA_H

#include <Multiplayer/CoopCampaignSections.h>

#include <cstdint>
#include <vector>

// What each section of the campaign stream (Multiplayer/CoopCampaignSections.h) holds: read
// from stock's own data on the server, and put into stock's own data on a client. Both
// directions stand side by side so that they cannot drift apart.

// Reads only. False when it cannot be read now; the old section then stays.
bool CaptureCoopCampaignSection(CoopSession::CoopCampaignSection section, std::vector<std::uint8_t>& bytes);
// Replaces stock's data, all of the section or nothing. Only for a client, whose campaign
// is a copy: never on the server or in single player.
bool LoadCoopCampaignSection(CoopSession::CoopCampaignSection section, const std::vector<std::uint8_t>& bytes);
// Takes the mercs of the section Mercs out of the soldier table they were put into. Another
// table that is bound by now, as in a battle's view, stays as it is.
void UnloadCoopCampaignMercs();

#endif
