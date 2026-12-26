#ifndef JA2_DEDICATED_COOP_MINE_FLAGS_H
#define JA2_DEDICATED_COOP_MINE_FLAGS_H

#include <Multiplayer/CoopBookServer.h>
#include <Multiplayer/CoopMineFlags.h>

// Read-only observation of the tiles where stock's blue flag stands beside a
// mine the team has found. A mine without a flag is never named: nobody has
// found it, or the players took its flag away. False when no sector is loaded.
bool CaptureDedicatedCoopMineFlags(CoopSession::CoopMineFlags& output) noexcept;

// The book's chapter MineFlags; every player knows what the team has found.
void WriteDedicatedCoopMineFlags(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);

#endif
