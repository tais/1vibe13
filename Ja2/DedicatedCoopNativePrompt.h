#ifndef JA2_DEDICATED_COOP_NATIVE_PROMPT_H
#define JA2_DEDICATED_COOP_NATIVE_PROMPT_H

#include "types.h"
#include "MessageBoxScreen.h"
#include <Multiplayer/CoopConversation.h>
#include <cstdint>

// Dedicated co-op: nobody can click a native message box on the server, and a
// box left open stops the campaign (the clock only runs on the game and map
// screens). DoMessageBox asks for the box's answer here, from an explicit
// table of stock callbacks, and sets it as the box's handled value, exactly
// as the stock buttons do; the next frame closes the box through ExitMsgBox,
// which runs the callback and restores the screen. What an NPC asked and the
// server answered for the players gives them one line in the message history.
//
// Returns the box's handled value, or 0 to leave the box open for the players
// (DedicatedCoopNpcQuestionPending). A box the table does not know gets the answer
// that agrees to nothing, a line for both players and one in the server's log; only
// one that keeps coming back fails the run by name (DedicatedCoopNativePromptFailure).
INT8 AnswerDedicatedCoopNativePrompt(MSGBOX_CALLBACK callback, UINT32 flags, const CHAR16* text) noexcept;

// What somebody in the sector asks the squad, while its box stands open on the
// server: the question's identity, the asking person and the box's words, for the
// shared talk record. Nullptr when none does. Native frames, orders and saves wait.
const CoopSession::CoopConversation* DedicatedCoopNpcQuestion() noexcept;
bool DedicatedCoopNpcQuestionPending() noexcept;

// As HoldDedicatedCoopBattleNoticePause, for a question nobody has answered.
bool HoldDedicatedCoopNpcQuestionPause() noexcept;

// A player's answer: stock's own button value goes into the open box, and the
// next native frame closes it as a click would. The caller has authenticated the
// player and checked the phase.
enum class DedicatedCoopNpcAnswerResult : std::uint8_t { Applied, NotPending, StaleQuestion, BoxGone };
DedicatedCoopNpcAnswerResult AnswerDedicatedCoopNpcQuestion(std::uint32_t question, bool yes) noexcept;

// The box that kept coming back whatever the answer, for the runtime to fail on;
// nullptr while every answer closed its box.
const char* DedicatedCoopNativePromptFailure() noexcept;

// Stock screens only a person at the server could leave: a dealer's shop, the
// brothel's scene, a script's picture, the options. True when the co-op server stays
// where it is instead; the players read why where they would notice.
bool RefuseDedicatedCoopScreen(UINT32 screen) noexcept;

#endif
