#ifndef JA2_DEDICATED_COOP_MERC_RECORDS_H
#define JA2_DEDICATED_COOP_MERC_RECORDS_H

#include <Multiplayer/CoopBookServer.h>
#include <Multiplayer/CoopCampaignRules.h>
#include <Multiplayer/CoopMercSheet.h>

class TacticalActor;

// The team's mercs in the shared book (Multiplayer/CoopMercSheet.h) and how the campaign
// is played (Multiplayer/CoopCampaignRules.h), read from the running game. Nothing here
// changes anything.

// The chapters (rows in DedicatedCoopBook.cpp).
void WriteDedicatedCoopCampaignRules(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);
void WriteDedicatedCoopMercSheets(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);
void WriteDedicatedCoopMercItems(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);
// How far the others are with their turn (Multiplayer/CoopTurnProgress.h).
void WriteDedicatedCoopTurnBar(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);

CoopSession::CoopCampaignRules CaptureCoopCampaignRules() noexcept;
// `full`: the player's own merc. `here`: in the loaded sector, so the map around the merc
// says what the climb and stance buttons may do.
CoopSession::CoopMercSheet CaptureCoopMercSheet(TacticalActor& merc, bool full, bool here);
CoopSession::CoopMercItems CaptureCoopMercItems(const TacticalActor& merc, bool full);

#endif
