#ifndef JA2_DEDICATED_COOP_MAP_BOXES_H
#define JA2_DEDICATED_COOP_MAP_BOXES_H

#include <cstdint>

class TacticalActor;
struct DedicatedCoopQuestionSaveState;
namespace CoopSession
{
struct CoopBookView;
struct CoopBookOrder;
struct CoopBookAnswer;
class CoopBookPublisher;
}

// The co-op server's side of the chapter MapBoxes (Multiplayer/CoopMapBoxes.h): stock's
// boxes on the strategic map, as the players see and answer them. Stock's code calls the
// hooks below where it would open a box; outside a co-op server they do nothing. Nothing
// here holds time or a pause lock: an unanswered box is only a page in the book.

// An OK box with stock's words for every player; `x` and `y` name the sector it is about.
void TellDedicatedCoopMapBox(const wchar_t* text, std::int32_t x = 0, std::int32_t y = 0) noexcept;
// Somebody talks about this sector: it flashes red on the players' maps.
void PointDedicatedCoopMapAt(std::int32_t x, std::int32_t y) noexcept;
// Stock's words for a lost sector, for the campaign's own notice about it.
void NoteDedicatedCoopSectorLossWords(std::int32_t x, std::int32_t y, const wchar_t* text) noexcept;

// Stock's update box ("Mercs Completed Assignment:"), one merc after the other, then the
// whole of it. Called while stock still remembers how fast time ran.
void AddDedicatedCoopUpdateMerc(const TacticalActor& merc) noexcept;
void ShowDedicatedCoopUpdateBox(std::int32_t reason) noexcept;

// A merc goes home unasked. Their owner is asked where the gear goes, on the map or in the
// sector the players are in, and until the answer they stay on the team. `rehire`: stock
// would offer to keep them. False (somebody who was only escorted, no co-op server): stock
// goes on as ever.
bool AskDedicatedCoopLeavingGear(TacticalActor* merc, bool rehire) noexcept;
// Somebody unpaid goes with all they carry, and nobody is asked. True when they have to wait:
// as the last one in the loaded sector, which stock would unload under the players, until
// everybody is back on the map; and until a battle that stands (its panel, its autoresolve or
// placement window, its news) is over, as it counts them already.
bool HoldDedicatedCoopDeparture(TacticalActor* merc) noexcept;
// Whether the last merc in the loaded sector is leaving: that needs the map.
bool DedicatedCoopDepartureWaitsForMap() noexcept;
// Once a frame, when the players' orders have been carried out: whoever's gear is settled goes.
void SettleDedicatedCoopDepartures() noexcept;
// Stock has made the words and buttons for its box about a leaving merc's gear. True when
// they were wanted for a page and no box is to open. No drop-off: only OK; `rehire`: stock's
// Rehire button as well.
bool TakeDedicatedCoopLeavingGearWords(const wchar_t* text, const wchar_t* here, const wchar_t* dropOff, bool rehire) noexcept;

// Whoever leaves unasked and still waits for the answer, for a save and after it. A player
// asks for a dismissal again.
void CaptureDedicatedCoopLeavingGear(DedicatedCoopQuestionSaveState& output);
void RestoreDedicatedCoopLeavingGear(const DedicatedCoopQuestionSaveState& saved);

// The chapter's pages and orders (Ja2/DedicatedCoopBook.cpp).
void WriteDedicatedCoopMapBoxes(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);
CoopSession::CoopBookAnswer AnswerDedicatedCoopUpdateBox(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer AskDedicatedCoopDismissal(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer AnswerDedicatedCoopLeavingGear(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);

// A new campaign or another save: nothing told or asked before counts any more.
void ClearDedicatedCoopMapBoxes() noexcept;

#endif
