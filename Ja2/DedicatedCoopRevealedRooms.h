#ifndef JA2_DEDICATED_COOP_REVEALED_ROOMS_H
#define JA2_DEDICATED_COOP_REVEALED_ROOMS_H

#include <Multiplayer/CoopRevealedRooms.h>

// Read-only observation of the rooms the team has looked into in the loaded
// world (stock's gubWorldRoomHidden, which RemoveRoomRoof clears and a sector
// loaded again restores from its map temp file). Fills `output` without
// session or revision. Returns null on success, or a diagnostic with the
// record marked unavailable (clients keep the roofs they have).
const char* CaptureDedicatedCoopRevealedRooms(CoopSession::CoopRevealedRooms& output) noexcept;

#endif
