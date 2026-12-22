#ifndef JA2_TACTICAL_INTERRUPT_HOST_H
#define JA2_TACTICAL_INTERRUPT_HOST_H

#include <cstdint>

#include <Engine/Adapters/JA2/TacticalEntity.h>

class TacticalActor;

// Private JA2-side lifecycle. The public tactical snapshot maps this state to
// its own value-only vocabulary; raw queue entries and interrupt kinds never
// cross the adapter boundary.
enum class Ja2TacticalInterruptPhase : std::uint8_t
{
	None,
	Resolving,
	Active
};

struct Ja2TacticalInterruptProjection
{
	Ja2TacticalInterruptPhase phase = Ja2TacticalInterruptPhase::None;
	// World-local grant generation. It advances on every successful
	// StartInterrupt, survives the following None phase, and resets only when a
	// new tactical world is committed.
	std::uint64_t serial = 0;
};

enum class Ja2TacticalInterruptPassResult : std::uint8_t
{
	Applied,
	AppliedAndReleased,
	InvalidWorld,
	NotActive,
	SerialMismatch,
	ActorUnavailable,
	ActorIneligible,
	AlreadyPassed
};

Ja2TacticalInterruptProjection CaptureJa2TacticalInterruptProjection() noexcept;

// Effective co-op authority predicate: exact live identity, active player-team
// interrupt, native !moved eligibility, established co-op actor role, and no
// prior pass vote in this grant.
bool IsJa2TacticalInterruptActorEligible(TacticalEntityId actor) noexcept;

// Records one exact actor vote without mutating JA2's native moved flag. The
// final vote performs the one native whole-interrupt release synchronously.
Ja2TacticalInterruptPassResult PassJa2TacticalInterruptActor(
	std::uint64_t expectedWorldGeneration,
	std::uint64_t expectedInterruptSerial,
	TacticalEntityId actor) noexcept;

// Main-thread frame boundary fails safe when death/removal leaves no actor able
// to submit the final vote. Returns true only when it released an interrupt.
bool PollJa2TacticalInterruptRelease() noexcept;

// The merc whose spent points raised the pending interrupt (Points.cpp). Stock
// resolves an action without its own resolve point (a turn, a stance change, a
// reload) for the merc the player has selected, who is the one acting. A
// dedicated server has no selection, so it asks for the player's merc who paid.
void NotifyJa2PendingInterruptRaised(TacticalEntityId actor) noexcept;
TacticalEntityId GetJa2PendingInterruptActor() noexcept;
TacticalActor* ResolveJa2PendingInterruptPlayerActor() noexcept;

// True while the merc who raised the pending interrupt is still about it: moved,
// turned or changed pose since the last call. A merc who collapses in mid-step
// never reaches the point where stock resolves the step's interrupt.
bool ObserveJa2PendingInterruptActorBusy() noexcept;

// True when that merc is down or gone and so cannot finish the action: there is
// nothing left to wait for.
bool IsJa2PendingInterruptActorOut() noexcept;

// A pending interrupt whose action never reached its resolve point blocks every
// player. Resolves it for the merc who paid, or drops it when nobody reacts.
void SettleJa2AbandonedInterrupt();

// Stock resolves a before-shot interrupt while the weapon comes up (animation
// code 498), but READY_RIFLE_PRONE has no 498: what a prone merc raises there
// stays, unless the shot raises its own. At the end of an attack this drops it
// when it is the attacker's, or that of a merc still in READY_RIFLE_PRONE. Stock
// grants nobody an interrupt there either, and what the enemy saw stays counted.
// One that a 498 still has to resolve is left alone.
void DropJa2StrandedBeforeShotInterrupt(const TacticalActor& attacker) noexcept;

// Native TeamTurns lifecycle hooks.
void NotifyJa2TacticalInterruptStarted() noexcept;
void NotifyJa2TacticalInterruptCleared() noexcept;
void ResetJa2TacticalInterruptForNewWorld() noexcept;

#endif
