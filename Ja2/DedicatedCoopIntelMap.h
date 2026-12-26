#ifndef DEDICATED_COOP_INTEL_MAP_H
#define DEDICATED_COOP_INTEL_MAP_H

#include <Multiplayer/CoopBookServer.h>

// The server's rows of the book's chapter Intel (Multiplayer/CoopIntelMap.h): what the
// team has learned about each sector, bought, seen or asked for by a quest, and the
// weather over the country. Written on the map only; in a sector nobody looks at them.
void WriteDedicatedCoopIntelMap(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);
void WriteDedicatedCoopWeatherMap(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);

#endif
