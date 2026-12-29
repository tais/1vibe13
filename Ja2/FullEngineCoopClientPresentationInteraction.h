#ifndef JA2_FULL_ENGINE_COOP_CLIENT_PRESENTATION_INTERACTION_H
#define JA2_FULL_ENGINE_COOP_CLIENT_PRESENTATION_INTERACTION_H

#include "FullEngineCoopClientController.h"
#include "FullEngineCoopClientPresentationInput.h"

#include <cstdint>

enum class FullEngineCoopClientPresentationInteractionKind : std::uint8_t
{
	Ignored,
	ActorSelected,
	IntentReady,
	// Stock's turn-based confirm mode: the first move click only arms (11.20).
	MoveArmed,
	// The view shows another level than the merc stands on: no way there.
	OtherLevel
};

struct FullEngineCoopClientPresentationInteractionResult
{
	FullEngineCoopClientPresentationInteractionKind kind =
		FullEngineCoopClientPresentationInteractionKind::Ignored;
	FullEngineCoopClientIntentRequest intent;
};

// What a click on a tile means in stock's move mode: the merc who stands there, or a walk
// there. The Screen has already looked at faces, doors, loot, targets and stock's other
// cursors. The borrowed controller view is the sole snapshot/assignment source.
// IntentReady returns a typed request for the caller to submit; this seam never
// performs network I/O or predicts any result into the committed replica.
FullEngineCoopClientPresentationInteractionResult
DispatchFullEngineCoopClientPresentationClick(
	FullEngineCoopClientController& controller,
	const FullEngineCoopClientControllerView& view,
	const FullEngineCoopClientPresentationClick& click) noexcept;

#endif
