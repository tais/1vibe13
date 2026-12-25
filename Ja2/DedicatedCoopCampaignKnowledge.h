#ifndef JA2_DEDICATED_COOP_CAMPAIGN_KNOWLEDGE_H
#define JA2_DEDICATED_COOP_CAMPAIGN_KNOWLEDGE_H
#include "CoopCampaignKnowledge.h"

// Main-thread capture of what the team knows of the country: stock's own
// answers for its strategic map's shading, enemy markers, town, mine, SAM site,
// item, helicopter and landing zone layers and its sector information box,
// each only where stock shows it. It changes no campaign state and opens
// nothing. Returns nullptr on success, a static diagnostic on failure. Output
// is transactional; the caller publishes unavailable on failure, never a
// partial record.
const char* CaptureDedicatedCoopCampaignKnowledge(CoopSession::CoopCampaignKnowledge& output) noexcept;
#endif
