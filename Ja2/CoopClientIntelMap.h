#ifndef COOP_CLIENT_INTEL_MAP_H
#define COOP_CLIENT_INTEL_MAP_H

#include <Multiplayer/CoopIntelMap.h>

// The client's side of the shared book's chapter Intel (Ja2/CoopClientBook.h): stock's
// intel map and weather map as the server last sent them, or null: nothing is known.
// The pointers hold until the next call.
const CoopSession::CoopIntelMap* CoopClientIntelMap() noexcept;
const CoopSession::CoopWeatherMap* CoopClientWeatherMap() noexcept;

#endif
