#ifndef JA2_TACTICAL_BATTLE_CHECKPOINT_POLICY_H
#define JA2_TACTICAL_BATTLE_CHECKPOINT_POLICY_H

#include "TacticalCheckpointReadiness.h"
#include <cstdint>

// Phase 8.3: may a loaded battle be checkpointed at this instant? Pure: it
// reads only the native readiness evidence (CaptureJa2TacticalCheckpointReadiness)
// and authorizes nothing by itself. A battle checkpoint is supported only at
// an ordinary player turn of turn-based combat with nothing in flight: no
// pending combat action, event or interrupt, every actor settled, no bullet,
// physics object, explosion, timed effect or transient tile, and no dialogue,
// timer, decision or interface transition. The runtime's own drains (frame,
// commands, receipts, packages, transport) are the stop path's responsibility.
// Restrictions are observed, never manufactured by cancelling gameplay.
enum class Ja2TacticalBattleCheckpointReason : std::uint8_t
{
	None,
	NotObserved,
	WorldNotLoaded,
	WorldIntegrityInvalid,
	SectorInvalid,
	NotTurnBasedCombat,
	NotPlayerTurn,
	CombatActionsPending,
	EventsPending,
	InterruptPending,
	ActorScanIncomplete,
	ActorBusy,
	EffectScanIncomplete,
	ProjectileActive,
	ExplosionActive,
	AnimationTileActive,
	DialogueOrTimerPending,
	DecisionPending,
	TransitionPending,
	SightPending,
	NotRealTime
};

inline Ja2TacticalBattleCheckpointReason EvaluateJa2TacticalBattleCheckpoint(
	const Ja2TacticalCheckpointReadiness& readiness) noexcept
{
	using Reason = Ja2TacticalBattleCheckpointReason;
	if (!readiness.observed) return Reason::NotObserved;
	const auto& turn = readiness.turn;
	if (!turn.worldLoaded) return Reason::WorldNotLoaded;
	if (!turn.worldIntegrityValid) return Reason::WorldIntegrityInvalid;
	if (!turn.sectorValid) return Reason::SectorInvalid;
	if (!turn.turnBased || !turn.inCombat) return Reason::NotTurnBasedCombat;
	if (turn.playerTeam == UINT8_MAX || turn.currentTeam != turn.playerTeam) return Reason::NotPlayerTurn;
	if (turn.pendingCombatActions != 0) return Reason::CombatActionsPending;
	const auto& events = readiness.events;
	if (events.primary != 0 || events.delayed != 0 || events.demand != 0) return Reason::EventsPending;
	if (turn.pendingInterrupt != 0 || turn.queuedInterrupters != 0 || turn.interruptResolving ||
		turn.interruptActive || turn.hiddenInterrupt)
		return Reason::InterruptPending;
	const auto& actors = readiness.actors;
	if (!actors.complete) return Reason::ActorScanIncomplete;
	if (actors.busyActors != 0 || (actors.hazards & Ja2TacticalCheckpointBlockingActorHazards) != 0)
		return Reason::ActorBusy;
	const auto& effects = readiness.effects;
	if (!effects.complete) return Reason::EffectScanIncomplete;
	if (effects.bullets != 0 || effects.physicsObjects != 0) return Reason::ProjectileActive;
	if (effects.explosions != 0 || effects.queuedExplosions != 0 || effects.explosionQueueActive ||
		effects.explosionSightUpdatePending)
		return Reason::ExplosionActive;
	// Smoke, gas, fire and flares are no reason to wait: they burn down turn by
	// turn, and stock's save holds both tables and draws them again on load. Nor is a
	// bomb that ticks: its item holds the time that is left, and it is armed on load.
	if (effects.animationTilesPresent) return Reason::AnimationTileActive;
	const auto& pending = readiness.continuations;
	if (pending.dialogueActive || pending.dialogueQueued || pending.triggerTimer || pending.customTimer ||
		pending.conversation)
		return Reason::DialogueOrTimerPending;
	if (pending.arrivalDecision || pending.surrenderDecision || pending.battleNotice || pending.npcQuestion || pending.meanwhileDecision ||
		pending.meanwhile || pending.autoResolve)
		return Reason::DecisionPending;
	if (pending.traversal || pending.autoBandage || pending.boxing || pending.loading || pending.uiTransition)
		return Reason::TransitionPending;
	if (pending.sightSuppressed || pending.enemySighting) return Reason::SightPending;
	return Reason::None;
}

// May turn-based combat start now in a sector that plays in real time, so that
// the turn it begins can be saved? None if so, else what it waits for. People who
// walk or change pose do not count: stock halts everyone at that moment, and
// patrols would never stop by themselves.
// A turn on the spot ends a moment later. All else must be as quiet as for the
// save, throws included.
inline Ja2TacticalBattleCheckpointReason EvaluateJa2TacticalCombatStartForSave(
	Ja2TacticalCheckpointReadiness readiness) noexcept
{
	using Hazard = Ja2TacticalCheckpointActorHazard;
	constexpr auto halted = static_cast<std::uint32_t>(Hazard::NonIdleAnimation) |
		static_cast<std::uint32_t>(Hazard::RouteContinuation) | static_cast<std::uint32_t>(Hazard::Turning) |
		static_cast<std::uint32_t>(Hazard::AnimationContinuation) | static_cast<std::uint32_t>(Hazard::PendingAction) |
		static_cast<std::uint32_t>(Hazard::AiContinuation) | static_cast<std::uint32_t>(Hazard::ScheduleContinuation);
	readiness.turn.turnBased = readiness.turn.inCombat = true;
	readiness.turn.currentTeam = readiness.turn.playerTeam;
	readiness.actors.hazards &= ~halted;
	if ((readiness.actors.hazards & Ja2TacticalCheckpointBlockingActorHazards) == 0) readiness.actors.busyActors = 0;
	return EvaluateJa2TacticalBattleCheckpoint(readiness);
}

// May a sector be saved while it plays on in real time, as stock saves it at any moment?
// People who walk, turn or change pose go on from there after a load: the save carries
// their way and their pose. A shot, a blast, a talk or a question it does not carry, and
// those are over in a moment.
inline Ja2TacticalBattleCheckpointReason EvaluateJa2TacticalRealTimeCheckpoint(
	const Ja2TacticalCheckpointReadiness& readiness) noexcept
{
	if (readiness.turn.inCombat) return Ja2TacticalBattleCheckpointReason::NotRealTime;
	return EvaluateJa2TacticalCombatStartForSave(readiness);
}

inline bool Ja2TacticalCombatMayStartForSave(const Ja2TacticalCheckpointReadiness& readiness) noexcept
{
	return EvaluateJa2TacticalCombatStartForSave(readiness) == Ja2TacticalBattleCheckpointReason::None;
}

inline const char* Ja2TacticalBattleCheckpointReasonName(Ja2TacticalBattleCheckpointReason reason) noexcept
{
	using Reason = Ja2TacticalBattleCheckpointReason;
	switch (reason)
	{
		case Reason::None: return "none";
		case Reason::NotObserved: return "not observed";
		case Reason::WorldNotLoaded: return "world not loaded";
		case Reason::WorldIntegrityInvalid: return "world integrity invalid";
		case Reason::SectorInvalid: return "sector invalid";
		case Reason::NotTurnBasedCombat: return "not turn-based combat";
		case Reason::NotPlayerTurn: return "not the player turn";
		case Reason::CombatActionsPending: return "combat actions pending";
		case Reason::EventsPending: return "events pending";
		case Reason::InterruptPending: return "interrupt pending";
		case Reason::ActorScanIncomplete: return "actor scan incomplete";
		case Reason::ActorBusy: return "actor busy";
		case Reason::EffectScanIncomplete: return "effect scan incomplete";
		case Reason::ProjectileActive: return "projectile active";
		case Reason::ExplosionActive: return "explosion active";
		case Reason::AnimationTileActive: return "animation tile active";
		case Reason::DialogueOrTimerPending: return "dialogue or timer pending";
		case Reason::DecisionPending: return "decision pending";
		case Reason::TransitionPending: return "transition pending";
		case Reason::SightPending: return "sight pending";
		case Reason::NotRealTime: return "not real time";
	}
	return "unknown";
}

#endif
