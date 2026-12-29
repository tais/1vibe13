#ifndef JA2_DEDICATED_COOP_PLAYER_PAUSE_H
#define JA2_DEDICATED_COOP_PLAYER_PAUSE_H

#include <Multiplayer/CoopPlayerPause.h>

#include <chrono>
#include <string>

// Stock's Pause key in a loaded sector, on the server: native frames stop as they do for a
// box both players share, JA2's own clock stands still, and so does the time the server
// measures its deadlines on. The network goes on, so a player can come back meanwhile and
// either of them can go on.
bool DedicatedCoopPlayersPaused() noexcept;
const CoopSession::CoopPlayerPause& DedicatedCoopPlayerPause() noexcept;
// False when the game is paused already. Without a player it is the server's own pause,
// for as long as nobody is connected.
bool BeginDedicatedCoopPlayerPause(const CoopSession::PeerIdentity& player, std::wstring name);
void EndDedicatedCoopPlayerPause(const char* why) noexcept;
// Whether something only the running game can finish is waited for now. After a few seconds
// of it the game goes on by itself: a pause must not keep a returning player out.
void DedicatedCoopPlayerPauseHoldsUp(bool somebody) noexcept;
// The steady clock without the time the game was paused.
std::chrono::steady_clock::time_point DedicatedCoopGameNow() noexcept;

#endif
