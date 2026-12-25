#ifndef JA2_DEDICATED_COOP_LANDING_ZONE_H
#define JA2_DEDICATED_COOP_LANDING_ZONE_H
#include "CoopCampaignKnowledge.h"
#include <Multiplayer/CoopBookServer.h>

// Moves the landing zone of hired mercs, by the rules of stock's click on the
// airspace map (MAP_EVENT_CLICK_SECTOR, CanMoveBullseyeAndClickedOnIt), and
// takes everyone already on their way there along. Nothing changes on a refusal.
CoopSession::CoopCampaignLandingRefusal MoveDedicatedCoopLandingZone(const CoopSession::CoopCampaignLandingMove& move) noexcept;

// The shared book's order CoopCampaignLandingOrder: any player may give it.
CoopSession::CoopBookAnswer RunDedicatedCoopLandingZoneOrder(const CoopSession::CoopBookView& view,
	const CoopSession::CoopBookOrder& order);
#endif
