#ifndef JA2_DEDICATED_COOP_POST_COMBAT_CHECKPOINT_POLICY_H
#define JA2_DEDICATED_COOP_POST_COMBAT_CHECKPOINT_POLICY_H

#include <Engine/Core/DedicatedCheckpointEligibility.h>

enum class DedicatedCoopPostCombatCheckpointStep : std::uint8_t
{
	WaitForNativeExit,
	Commit,
	Reject,
	TimedOut
};

// Native screen exit may leave a talking face, queued death dialogue or the
// pause lock of a conversation that is still unwinding after the world
// unloads. Let ordinary map frames finish that work, with admission still
// closed; a lock nobody releases (a panel the server cannot click) still ends
// in TimedOut. This never authorizes an ineligible checkpoint or drains the
// native dialogue itself. Every other hazard remains a required-save failure.
inline constexpr DedicatedCoopPostCombatCheckpointStep
EvaluateDedicatedCoopPostCombatCheckpointStep(
	bool mapReady,
	DedicatedCheckpointEligibilityReason eligibility,
	bool deadlineExpired) noexcept
{
	using Step = DedicatedCoopPostCombatCheckpointStep;
	if (deadlineExpired) return Step::TimedOut;
	if (!mapReady) return Step::WaitForNativeExit;
	switch (eligibility)
	{
		case DedicatedCheckpointEligibilityReason::None:
			return Step::Commit;
		case DedicatedCheckpointEligibilityReason::DialogueActive:
		case DedicatedCheckpointEligibilityReason::DialogueQueueNotDrained:
		case DedicatedCheckpointEligibilityReason::NativeModalOpen:
			return Step::WaitForNativeExit;
		default:
			return Step::Reject;
	}
}

// Saving while players are connected (the user's choice, 2026-12-08): the time
// leader's pause on the map asks for a save, as a map return saves. It waits
// while the pause's own result is still on its way to the leader, and keeps to
// at most one save per interval (--checkpoint-autosave-seconds, ten minutes by
// default); a pause sooner than that, or one that no longer holds (time running
// again, or no longer on the worldless map), drops the request. The save itself
// reconnects every client, as a map return does.
enum class DedicatedCoopPauseAutosaveStep : std::uint8_t
{
	Drop,
	NotDue,
	Wait,
	Save
};

inline constexpr DedicatedCoopPauseAutosaveStep
EvaluateDedicatedCoopPauseAutosave(
	bool onMap,
	bool paused,
	bool due,
	bool resultPending) noexcept
{
	using Step = DedicatedCoopPauseAutosaveStep;
	if (!onMap || !paused) return Step::Drop;
	if (!due) return Step::NotDue;
	return resultPending ? Step::Wait : Step::Save;
}

#endif
