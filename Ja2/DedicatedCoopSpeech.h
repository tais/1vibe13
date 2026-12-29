#ifndef JA2_DEDICATED_COOP_SPEECH_H
#define JA2_DEDICATED_COOP_SPEECH_H

#include <Multiplayer/CoopBookServer.h>
#include <Multiplayer/CoopSpeech.h>

// The server's side of the chapter Speech (Multiplayer/CoopSpeech.h). While bound, every
// line stock says on this server (Tactical/SpokenLineObserver.h) becomes a record for the
// players: merc quotes, the talk panel's lines, people who are not here, shouts in boxes.
void BindDedicatedCoopSpeech() noexcept;
// How somebody's face looks and moves now; `soldier` may be null.
CoopSession::CoopSpokenFace DedicatedCoopFaceOf(std::uint8_t profile, const class TacticalActor* soldier) noexcept;
void UnbindDedicatedCoopSpeech() noexcept;

// Somebody's face as their lines describe it, without what they wear on it now.
CoopSession::CoopSpokenFace DedicatedCoopFaceOf(std::uint8_t profile) noexcept;

void WriteDedicatedCoopSpeech(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);

// A player ended the line that runs. It stops here too when it is the talk panel's and
// they may use the panel, or when every player has ended it.
CoopSession::CoopBookAnswer RunDedicatedCoopEndLine(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
// Stock's mute button, for a merc this player controls.
CoopSession::CoopBookAnswer RunDedicatedCoopMuteMerc(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
// The Talk button's cursor on one of the team: they answer with stock's quote about it.
CoopSession::CoopBookAnswer RunDedicatedCoopTalkToTeammate(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);

#endif
