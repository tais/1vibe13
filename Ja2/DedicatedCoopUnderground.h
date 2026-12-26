#ifndef JA2_DEDICATED_COOP_UNDERGROUND_H
#define JA2_DEDICATED_COOP_UNDERGROUND_H

#include <Multiplayer/CoopBookServer.h>
#include <Multiplayer/CoopUnderground.h>

#include <vector>

// The levels below the ground on the co-op server's strategic map (Multiplayer/CoopUnderground.h).

std::vector<CoopSession::CoopUndergroundSector> CaptureDedicatedCoopUnderground();

// The row in DedicatedCoopBook.cpp.
void WriteDedicatedCoopUnderground(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);

#endif
