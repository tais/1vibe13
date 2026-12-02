#ifndef JA2_DEDICATED_COOP_TACTICAL_PREVIEW_H
#define JA2_DEDICATED_COOP_TACTICAL_PREVIEW_H

#include <Multiplayer/CoopTacticalPreview.h>

// The dedicated server's answer to a shot preview (10.8): the numbers stock's
// targeting cursor shows, from the live world, with the shot's own checks and
// nothing changed (PreviewAimedFirearmAttack). `shooterOwned` is whether the
// asking player controls the shooter now; another player's merc gets no
// numbers. Main thread only.
CoopSession::CoopTacticalPreviewResult AnswerDedicatedCoopTacticalPreview(
	const CoopSession::CoopTacticalPreviewRequest& request, bool shooterOwned) noexcept;

#endif
