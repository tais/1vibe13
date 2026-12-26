#ifndef JA2_DEDICATED_COOP_MAP_DETAILS_H
#define JA2_DEDICATED_COOP_MAP_DETAILS_H

#include <Multiplayer/CoopBookServer.h>
#include <Multiplayer/CoopMapDetails.h>

// Stock's own answers for what its map shows beside the country (Multiplayer/CoopMapDetails.h):
// the day's income and expenses, and the sectors below the ground the team has been in.
CoopSession::CoopMapDetails CaptureDedicatedCoopMapDetails();

// Page 1 of the shared book's chapter Country.
void WriteDedicatedCoopMapDetails(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);

#endif
