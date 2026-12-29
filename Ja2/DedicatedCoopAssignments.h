#ifndef JA2_DEDICATED_COOP_ASSIGNMENTS_H
#define JA2_DEDICATED_COOP_ASSIGNMENTS_H

#include "types.h"

#include <Multiplayer/CoopBookServer.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

struct DedicatedCoopQuestionSaveState;

// Stock's assignment menu on the co-op server (Multiplayer/CoopAssignments.h): every
// line stock would show for a merc, with stock's own checks behind it, and the order of
// a player who clicked one, checked again and carried out as stock's menu does it. On the
// map, also when it shows over a loaded sector, and in a sector that is won over the mercs
// who stand in it.

// The chapter's pages and its two orders (rows in DedicatedCoopBook.cpp).
void WriteDedicatedCoopAssignments(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);
CoopSession::CoopBookAnswer RunDedicatedCoopAssignOrder(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer RunDedicatedCoopAssignReply(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);

// While one lives, DoMessageBox opens nothing and leaves its words here: stock's checks
// tell their reasons in boxes, and those are for the player whose order is under way.
class DedicatedCoopBoxCapture
{
public:
	DedicatedCoopBoxCapture() noexcept;
	~DedicatedCoopBoxCapture();
	DedicatedCoopBoxCapture(const DedicatedCoopBoxCapture&) = delete;
	DedicatedCoopBoxCapture& operator=(const DedicatedCoopBoxCapture&) = delete;

	bool asked() const noexcept { return asked_; }
	UINT32 flags() const noexcept { return flags_; }
	const std::wstring& text() const noexcept { return text_; }
	void clear() { asked_ = false; flags_ = 0; text_.clear(); }

private:
	friend bool CaptureDedicatedCoopBox(const CHAR16* text, UINT32 flags);
	DedicatedCoopBoxCapture* outer_ = nullptr;
	bool asked_ = false;
	UINT32 flags_ = 0;
	std::wstring text_;
};
// DoMessageBox: true when the box was somebody's to take.
bool CaptureDedicatedCoopBox(const CHAR16* text, UINT32 flags);

// Facilities, propaganda, administration and more go through stock's list of the map
// screen's mercs, which nobody at the server refreshes when somebody joins.
void KeepDedicatedCoopCharactersList();

// Stock's question after a battle where the prisoners go, with the entries of its list
// (a prison's sector, or -1 for questioning them on the spot). They wait in the first
// prison until a player answers, so no save and no broken line can lose them. False when
// this is not a co-op server: stock asks itself.
bool AskDedicatedCoopPrisonersWhereTo(const CHAR16* text, const std::vector<std::pair<INT16, STR16>>& places,
	const INT16 prisoners[], INT16 sectorX, INT16 sectorY);

// Militia training that finished in a sector, before its trainers stand down: stock asks
// whether to pay for the next one. A YES puts the same trainers back to it.
void AskDedicatedCoopNextMilitiaTraining(INT16 sectorX, INT16 sectorY);

// The open questions, for a save and after it.
void CaptureDedicatedCoopAssignQuestions(DedicatedCoopQuestionSaveState& output);
void RestoreDedicatedCoopAssignQuestions(const DedicatedCoopQuestionSaveState& saved);
// Another campaign, or the same one loaded again: no question is open.
void ForgetDedicatedCoopAssignQuestions() noexcept;

#endif
