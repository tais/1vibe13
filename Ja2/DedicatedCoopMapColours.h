#ifndef JA2_DEDICATED_COOP_MAP_COLOURS_H
#define JA2_DEDICATED_COOP_MAP_COLOURS_H

#include <Multiplayer/CoopBookServer.h>
#include <Multiplayer/CoopMapColours.h>

// Stock's maps of the weather, the disease and what is known of places, on the co-op server
// (Multiplayer/CoopMapColours.h).

CoopSession::CoopMapColours CaptureDedicatedCoopMapColours();

// The row in DedicatedCoopBook.cpp.
void WriteDedicatedCoopMapColours(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);

#endif
