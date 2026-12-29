#ifndef JA2_DEDICATED_COOP_MAP_DETAILS_H
#define JA2_DEDICATED_COOP_MAP_DETAILS_H

#include <Multiplayer/CoopBookServer.h>
#include <Multiplayer/CoopMapDetails.h>

// Stock's own answers for what its map shows beside the country (Multiplayer/CoopMapDetails.h):
// the day's income and expenses, and where the campaign uses a sector's other map.
CoopSession::CoopMapDetails CaptureDedicatedCoopMapDetails();

// The row in DedicatedCoopBook.cpp.
void WriteDedicatedCoopMapDetails(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);

#endif
