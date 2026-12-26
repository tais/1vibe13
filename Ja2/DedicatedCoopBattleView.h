#ifndef DEDICATED_COOP_BATTLE_VIEW_H
#define DEDICATED_COOP_BATTLE_VIEW_H

#include <Multiplayer/CoopBookServer.h>
#include <Multiplayer/CoopTacticalPreview.h>

// The chapter BattleView of the shared book (Multiplayer/CoopBattleView.h): what stock
// draws around people and under the mouse. Main thread only.

// Pages 0 to 3: everybody the players' side sees.
void WriteDedicatedCoopBattlePeople(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);
// Page 8: the path and the refusals behind this player's last answered preview.
void WriteDedicatedCoopBattlePointer(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);

// The price of an action stock's cursor shows on a tile (kind Pointer): the live rules
// answer and nothing changes. The merc is the asking player's.
void AnswerDedicatedCoopPointer(const CoopSession::CoopTacticalPreviewRequest& request,
	CoopSession::CoopTacticalPreviewResult& result) noexcept;
// Works out page 8 for a preview that was just answered.
void RememberDedicatedCoopPointer(const CoopSession::PeerIdentity& player,
	const CoopSession::CoopTacticalPreviewResult& answered) noexcept;

#endif
