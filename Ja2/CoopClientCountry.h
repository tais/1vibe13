#ifndef COOP_CLIENT_COUNTRY_H
#define COOP_CLIENT_COUNTRY_H

#include <Multiplayer/CoopCampaignKnowledge.h>

// The client's side of the shared book's chapter Country (Ja2/CoopClientBook.h):
// what the team knows of the country, for the strategic map, and the order that
// moves the landing zone of hired mercs.

// The record as the server last sent it, or null: nothing is known. The pointer
// holds until the next call.
const CoopSession::CoopCampaignKnowledge* CoopClientCountry() noexcept;

// False when another order is still under way or there is no session.
bool OrderCoopClientLandingZone(const CoopSession::CoopCampaignLandingMove& move) noexcept;

// The row in CoopClientBookAnswers(): keeps a refusal the map's own note has
// stock's words for. The map takes it once.
bool TakeCoopClientCountryAnswer(const CoopSession::CoopBookAnswer& answer);
bool CoopClientCountryAnswer(CoopSession::CoopBookAnswer& answer);

#endif
