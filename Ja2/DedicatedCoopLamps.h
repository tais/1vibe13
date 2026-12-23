#ifndef JA2_DEDICATED_COOP_LAMPS_H
#define JA2_DEDICATED_COOP_LAMPS_H

#include <Multiplayer/CoopLamps.h>

// Read-only observation of the lights that burn in the loaded world: the map's
// lamps, flares, break lights and flashlights (stock's LightSprites). Left out
// are a merc's own light, which a player's own option shows and nobody else
// sees, and the flash of a shot or an explosion, which is gone at once. Fills
// `output` without session or revision. Returns null on success, or a
// diagnostic with the record marked unavailable (clients keep their light).
const char* CaptureDedicatedCoopLamps(CoopSession::CoopLamps& output) noexcept;

#endif
