#ifndef JA2_TACTICAL_CHECKPOINT_READINESS_H
#define JA2_TACTICAL_CHECKPOINT_READINESS_H

#include <cstddef>
#include <cstdint>

// Diagnostic evidence only. This does not authorize a checkpoint or certify
// native save/load fidelity. Capture on the simulation thread at a stopped
// boundary; it never ticks, drains, cancels, or reconciles native state.
// Only EndJa2HaltedRoutes, at the end, changes anything.
enum class Ja2TacticalCheckpointActorHazard : std::uint32_t
{
	InvalidBinding = 1u << 0,
	InvalidAnimation = 1u << 1,
	NonIdleAnimation = 1u << 2,
	// About to collapse, or down but not lying still yet. A merc who cowers or
	// lies where they fell is at rest: the save restores the pose exactly.
	CoweringOrCollapsed = 1u << 3,
	InvalidRoute = 1u << 4,
	RouteContinuation = 1u << 5,
	Turning = 1u << 6,
	AnimationContinuation = 1u << 7,
	PendingAction = 1u << 8,
	PendingItem = 1u << 9,
	// First aid that begins or ends, or that auto-bandage hands out. The save carries
	// a medic at work and their patient, and the work goes on after a load.
	MedicalService = 1u << 10,
	DamageRecovery = 1u << 11,
	AiContinuation = 1u << 12,
	ScheduleContinuation = 1u << 13,
	DeferredCallback = 1u << 14,
	// Evidence only: the save carries who drags or keeps whom, as stock's does.
	Interaction = 1u << 15,
	FireContinuation = 1u << 16,
	WorldObjectContinuation = 1u << 17,
	// Evidence only, never busy: AI planning the save carries exactly on an
	// actor that is not executing (a team that is not acting, or a player
	// merc's leftover planning without an action in progress).
	DormantAiState = 1u << 18
};
// The hazards that make an actor busy (everything but evidence-only bits).
constexpr std::uint32_t Ja2TacticalCheckpointBlockingActorHazards =
	~(static_cast<std::uint32_t>(Ja2TacticalCheckpointActorHazard::DormantAiState) |
		static_cast<std::uint32_t>(Ja2TacticalCheckpointActorHazard::Interaction));

struct Ja2TacticalCheckpointActorEvidence
{
	// Validity of this bounded actor scan, not completeness of checkpoint safety.
	bool complete = false;
	std::uint32_t scannedSlots = 0;
	std::uint32_t activeActors = 0;
	std::uint32_t inSectorActors = 0;
	std::uint32_t awayActors = 0;
	std::uint32_t busyActors = 0;
	std::uint32_t hazards = 0;
	std::uint16_t firstBusySlot = UINT16_MAX;
	std::uint32_t firstBusyIncarnation = 0;
};

struct Ja2TacticalCheckpointTurnEvidence
{
	bool worldLoaded = false;
	bool worldIntegrityValid = false;
	bool sectorValid = false;
	bool turnBased = false;
	bool inCombat = false;
	std::uint8_t currentTeam = UINT8_MAX;
	std::uint8_t playerTeam = UINT8_MAX;
	std::uint32_t pendingCombatActions = 0;
	std::uint8_t pendingInterrupt = 0;
	std::uint16_t queuedInterrupters = 0;
	bool interruptResolving = false;
	bool interruptActive = false;
	bool hiddenInterrupt = false;
	bool playerInterruptsDisabled = false;
};

struct Ja2TacticalCheckpointEventEvidence
{
	std::uint32_t primary = 0;
	std::uint32_t delayed = 0;
	std::uint32_t demand = 0;
	std::uint32_t payloadBytes = 0;
};

struct Ja2TacticalCheckpointEffectEvidence
{
	// Validity of the advertised effect scans, not all tactical continuations.
	bool complete = false;
	std::uint32_t bullets = 0;
	std::uint32_t physicsObjects = 0;
	std::uint32_t explosions = 0;
	std::uint32_t smokeEffects = 0;
	std::uint32_t lightEffects = 0;
	std::uint32_t timedWorldBombs = 0;
	std::uint8_t queuedExplosions = 0;
	bool explosionQueueActive = false;
	bool explosionSightUpdatePending = false;
	// Any live transient tile is conservative evidence, including paused tiles
	// whose completion may release an attacker or run a damage/door callback.
	bool animationTilesPresent = false;
};

struct Ja2TacticalCheckpointContinuationEvidence
{
	bool dialogueActive = false;
	bool dialogueQueued = false;
	bool triggerTimer = false;
	bool customTimer = false;
	bool arrivalDecision = false;
	bool surrenderDecision = false;
	bool battleNotice = false;
	bool npcQuestion = false;
	bool meanwhileDecision = false;
	bool meanwhile = false;
	bool autoResolve = false;
	bool traversal = false;
	bool autoBandage = false;
	bool boxing = false;
	bool loading = false;
	bool uiTransition = false;
	bool conversation = false;
	bool sightSuppressed = false;
	bool enemySighting = false;
};

struct Ja2TacticalCheckpointReadiness
{
	bool observed = false;
	Ja2TacticalCheckpointTurnEvidence turn;
	Ja2TacticalCheckpointActorEvidence actors;
	Ja2TacticalCheckpointEventEvidence events;
	Ja2TacticalCheckpointEffectEvidence effects;
	Ja2TacticalCheckpointContinuationEvidence continuations;
};

// Scans every active repository actor, including active away actors serialized
// in the save, and fixed native effect pools. No native pointers escape.
// Separate responsibilities remain: committed frame and package/transport/
// receipt drains; reinforcement/schedule association and extension validation;
// inventory-contained timed effects and callback registries other than the
// observed custom/trigger timers and actor delayed-damage callbacks; and a real
// full save/load roundtrip. None of the evidence enables tactical saving.
Ja2TacticalCheckpointReadiness CaptureJa2TacticalCheckpointReadiness() noexcept;

// On the players' turn of a battle with nothing pending: ends the way of
// everyone in the sector who stopped with steps left (out of action points, or
// at a sighting) and is otherwise at rest. They would not go on before their
// next turn or order, but count as moving until then. Returns how many.
std::size_t EndJa2HaltedRoutes();

#endif
