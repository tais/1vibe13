#ifndef JA2_DEDICATED_COOP_NATIVE_PROMPT_H
#define JA2_DEDICATED_COOP_NATIVE_PROMPT_H

#include "types.h"
#include "MessageBoxScreen.h"

// Dedicated co-op: nobody can click a native message box on the server, and a
// box left open stops the campaign (the clock only runs on the game and map
// screens). DoMessageBox asks for the box's answer here, from an explicit
// table of stock callbacks, and sets it as the box's handled value, exactly
// as the stock buttons do; the next frame closes the box through ExitMsgBox,
// which runs the callback and restores the screen. What an NPC asked and the
// server answered for the players gives them one line in the message history.
//
// Returns MSG_BOX_RETURN_OK/YES/NO, or 0 when no answer is safe (a real player
// decision or an unknown box): the run then fails by name through
// DedicatedCoopNativePromptFailure.
INT8 AnswerDedicatedCoopNativePrompt(MSGBOX_CALLBACK callback, UINT32 flags, const CHAR16* text) noexcept;

// The first box without a safe answer, for the runtime to fail on; nullptr
// while every box was answered.
const char* DedicatedCoopNativePromptFailure() noexcept;

#endif
