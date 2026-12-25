#ifndef DEDICATED_COOP_ATMOSPHERE_H
#define DEDICATED_COOP_ATMOSPHERE_H

#include <Multiplayer/CoopBookServer.h>

// The chapter Atmosphere (Multiplayer/CoopAtmosphere.h): the song stock would play on
// this server if it had a sound card, the loaded sector, its weather and its lightning.
void WriteDedicatedCoopAtmosphere(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);

#endif
