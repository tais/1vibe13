#ifndef COOP_CLIENT_ASSIGNMENTS_H
#define COOP_CLIENT_ASSIGNMENTS_H

#include "FullEngineCoopClientMapAssignPanel.h"

#include <Multiplayer/CoopBook.h>

#include <cstdint>

struct InputAtom;
struct CoopClientAskDrawn;

// Every assignment of stock's menu on the co-op client: the lines and boxes the server
// writes (Multiplayer/CoopAssignments.h) added to the team list's assignment menu, stock's
// questions about them, and the questions stock asks later on (where the prisoners go,
// whether to train more militia).

// Once a frame, before the menu is drawn or clicked: reads what changed, and closes the
// menu when an order it sent was carried out.
void FollowCoopClientAssignments(FullEngineCoopClientMapAssign& assign) noexcept;
// The menu's boxes were closed.
void CloseCoopClientAssignments() noexcept;
// Adds this chapter's lines and boxes to what the menu is about to draw.
void ShowCoopClientAssignments(const FullEngineCoopClientMapAssign& assign, const FullEngineCoopClientMapAssignHit& mouse,
	FullEngineCoopClientMapAssignView& view) noexcept;
// Stock's explanation of the facility work under the mouse, over the drawn boxes.
void ShowCoopClientAssignmentTip(const FullEngineCoopClientMapAssignHit& mouse) noexcept;
// A released button on the menu's lines. True when the line was this chapter's; `choice`
// then holds an order that still goes out as the plain campaign action, if any.
bool ClickCoopClientAssignments(const FullEngineCoopClientMapAssign& assign, const FullEngineCoopClientMapAssignHit& hit, bool right,
	FullEngineCoopClientMapAssign::Choice& choice) noexcept;

// A box of this chapter is up and takes all input, as stock's message box screen does.
bool CoopClientAssignmentAsks() noexcept;
// The three words are stock's for its buttons; only the Screen has them.
void RenderCoopClientAssignmentAsk(bool wholeScreen, const wchar_t* ok, const wchar_t* yes, const wchar_t* no) noexcept;
void AnswerCoopClientAssignmentAsk(const InputAtom& event) noexcept;
// Where it was drawn last, for the probes.
const CoopClientAskDrawn& GetCoopClientAssignmentAskDrawn() noexcept;

// The row in CoopClientBook.cpp: false leaves the usual words to it.
bool TakeCoopClientAssignmentAnswer(const CoopSession::CoopBookAnswer& answer);

#endif
