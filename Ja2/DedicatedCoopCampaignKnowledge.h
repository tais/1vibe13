#ifndef JA2_DEDICATED_COOP_CAMPAIGN_KNOWLEDGE_H
#define JA2_DEDICATED_COOP_CAMPAIGN_KNOWLEDGE_H
#include "CoopCampaignKnowledge.h"
#include <Multiplayer/CoopBookServer.h>

// Main-thread capture of what the team knows of the country: stock's own
// answers for its strategic map's shading, enemy markers, town, mine, SAM site,
// item, helicopter and landing zone layers and its sector information box,
// each only where stock shows it. It opens nothing and says nothing, and it
// changes no more than stock's map does whenever it is drawn: the loaded
// sector's count of seen items (UpdateLoadedSectorsItemInventory) and turncoats
// beyond their unit's size (CorrectTurncoatCount). Returns nullptr on success,
// a static diagnostic on failure, and changes the output only for a whole
// sound record.
const char* CaptureDedicatedCoopCampaignKnowledge(CoopSession::CoopCampaignKnowledge& output) noexcept;

// The shared book's chapter Country: the record is its page 0.
void WriteDedicatedCoopCountry(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);
#endif
