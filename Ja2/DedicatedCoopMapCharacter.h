#ifndef JA2_DEDICATED_COOP_MAP_CHARACTER_H
#define JA2_DEDICATED_COOP_MAP_CHARACTER_H

#include <Multiplayer/CoopBookServer.h>
#include <Multiplayer/CoopMapCharacter.h>

class TacticalActor;

// The chapter MapCharacter on the co-op server (Multiplayer/CoopMapCharacter.h): the rest
// of what stock's character panel shows, and a choice for several mercs at once.

CoopSession::CoopMapCharacter CaptureCoopMapCharacter(TacticalActor& merc);

// The rows in DedicatedCoopBook.cpp.
void WriteDedicatedCoopMapCharacter(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);
CoopSession::CoopBookAnswer RunDedicatedCoopMapGroup(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);

#endif
