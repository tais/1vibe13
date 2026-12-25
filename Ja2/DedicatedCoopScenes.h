#ifndef JA2_DEDICATED_COOP_SCENES_H
#define JA2_DEDICATED_COOP_SCENES_H

#include "types.h"
#include "Overhead Types.h"

#include <Multiplayer/CoopBookServer.h>

// The server's side of Multiplayer/CoopScenes.h: what stock shows on a screen of its own,
// told to the players. Nothing here waits for a screen, and nothing changes the campaign:
// a scene's effects come from stock's own code, as when it is skipped.
void WriteDedicatedCoopScenes(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);
CoopSession::CoopBookAnswer PlayDedicatedCoopScene(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer SeenDedicatedCoopScene(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer AnswerDedicatedCoopScene(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);

// Stock's helicopter puts these mercs down at once, for nobody watches here: the players
// see it come in. Outside a co-op server it does nothing.
void NoteDedicatedCoopLanding(INT32 grid, UINT8 direction, const SoldierID* mercs, INT32 count) noexcept;
// Stock's screen with the smile opened.
void NoteDedicatedCoopSmile() noexcept;

#endif
