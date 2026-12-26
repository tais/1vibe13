#ifndef JA2_DEDICATED_COOP_MISSION_BOOTSTRAP_H
#define JA2_DEDICATED_COOP_MISSION_BOOTSTRAP_H

#include "DedicatedCoopMissionPolicy.h"
#include "StrategicGroupHost.h"

#include <array>
#include <cstddef>
#include <cstdint>

enum class DedicatedCoopMissionBootstrapError : std::uint8_t
{
	None,
	InvalidInitialCampaign,
	TacticalWorldAlreadyLoaded,
	InvalidArrivalSector,
	NoHostileEncounter,
	TeamCapacityTooSmall,
	InsufficientStarterCandidates,
	InsufficientFunds,
	StarterChargeInvalid,
	HireFailed,
	MapScreenNotReady,
	NoEligibleEstablishedSector,
	TacticalEntryFailed,
	TacticalPostconditionFailed
};

struct DedicatedCoopMissionPreparationResult
{
	DedicatedCoopMissionBootstrapError error =
		DedicatedCoopMissionBootstrapError::InvalidInitialCampaign;
	std::array<std::uint8_t, DedicatedCoopStarterRosterSize> profiles{};
	std::uint64_t totalCharge = 0;

	explicit operator bool() const noexcept
	{
		return error == DedicatedCoopMissionBootstrapError::None;
	}
};

// Observational classification used when opening a cold checkpoint. Prepared
// means the complete first team (the four starters, or whom the players hired at
// the laptop) is still in transit and every actor has exactly one matching
// normal delayed-hiring event; established
// means a non-initial, world-free campaign retains its existing launchable
// stationary merc. Mixed stationary rosters keep that historical support.
// EstablishedStrategicCold separately permits a completely validated living
// on-foot squad roster without automatic tactical launch while any member is
// traveling or none is tactically eligible (for example, all are wounded below
// OKLIFE). It also accepts that complete ordinary roster alongside established
// pending A.I.M. hires, only with exact actor identities, canonical employment
// and insertion state, unique active profiles and one exact delayed event per
// pending actor. Exact completed native deaths can replace ordinary roster
// members, including the last living squad member. Orphan events activate the
// same strict validation. The completed first native capture may also retain
// prisoners in the configured Alma prison with exact quest/count/position
// evidence, no live membership and confiscated inventory. A prisoner-only
// surviving roster can resume paused without an unrelated pending hire.
// Every other running campaign (pending hires only, nobody hired, vehicles,
// mercs on an assignment beside a traveling squad, later captures, or a group or
// hire whose records disagree) is EstablishedUnprovenCold: it resumes paused on
// the map as well. Ineligible is left for a contradictory initial campaign and
// for a damaged actor repository or event queue.
// No state, group, event, or clock is changed while classifying. `observed`
// receives the counts the answer rests on, for the server's log.
DedicatedCoopStarterCampaignState
InspectDedicatedCoopStarterCampaign(
	DedicatedCoopStarterCampaignEvidence* observed = nullptr) noexcept;

const char* DedicatedCoopStarterCampaignStateName(
	DedicatedCoopStarterCampaignState state) noexcept;

// Installs a complete starter roster only into the exact untouched initial
// strategic state. All validation and roster selection precede the first hire.
// A legacy failure after that point is terminal to the caller and is never
// advertised as rollback-safe.
DedicatedCoopMissionPreparationResult
PrepareDedicatedCoopStarterMission() noexcept;

// True only after the normal map screen has completed its initialization and
// the cold campaign still has no tactical world.
bool IsDedicatedCoopStarterMissionMapReady() noexcept;

// The campaign has begun, but nobody has landed yet (stock's fDidGameJustStart).
bool DedicatedCoopChoosesFirstTeam() noexcept;
// How many are hired for that landing, from any source the players hire from.
std::size_t CountDedicatedCoopFirstTeam() noexcept;

// Uses the ordinary first-arrival strategic/tactical path. The hired actors
// arrive through the existing strategic-event and helicopter machinery.
DedicatedCoopMissionBootstrapError
LaunchDedicatedCoopStarterMission() noexcept;

// Selects only from hostile save-owned sectors containing an eligible on-foot
// player actor, in deterministic coordinate order. Peaceful campaigns remain
// cold; no client-selected map coordinate participates in this command.
DedicatedCoopMissionBootstrapError
LaunchDedicatedCoopEstablishedMission() noexcept;

enum class DedicatedCoopSectorEntryCode : std::uint8_t
{
	Entered = 1,
	HostUnavailable,
	GroupUnavailable,
	UnsupportedGroup,
	Busy,
	NobodyAble,
	NativeRejected,
	EntryFailed,
	EnteredBattle
};

// Loads one player group's own sector (surface or underground) through the
// ordinary strategic gate and native world loader: by the map's Tactical button
// or because the group took stairs or a tunnel. As in stock the sector loads at
// once, enemies or not, without the pre-battle panel; EnteredBattle says that
// enemies stand there. NobodyAble: no squad merc there can act.
DedicatedCoopSectorEntryCode
EnterDedicatedCoopSector(StrategicGroupId group) noexcept;

// Bounded, non-sensitive state captured only to explain a failed initial actor
// arrival. It deliberately contains no peer identity, token, filesystem path,
// or campaign identifier.
struct DedicatedCoopActorArrivalDiagnostics
{
	std::size_t activePlayerActors = 0;
	std::size_t inSectorActors = 0;
	std::size_t inTransitActors = 0;
	std::size_t chopperActors = 0;
	std::size_t arrivingGameActors = 0;
	std::size_t controllableActors = 0;
	std::size_t strategicEvents = 0;
	std::size_t delayedHiringEvents = 0;
	int queuedHelicopterActors = 0;
	int droppedHelicopterActors = 0;
	int helicopterScript = 0;
	unsigned helicopterState = 0;
	unsigned screen = 0;
	std::uint32_t clock = 0;
	std::uint32_t worldTime = 0;
	std::uint32_t queueHeadTimestamp = 0;
	std::uint32_t firstDelayedHiringTimestamp = 0;
	unsigned queueHeadCallback = 0;
	bool queueHeadPresent = false;
	bool timeInterrupted = false;
	bool helicopterRequested = false;
	bool helicopterActive = false;
	bool helicopterDropEngaged = false;
	bool clockPaused = false;
	bool gamePaused = false;
};

DedicatedCoopActorArrivalDiagnostics
CaptureDedicatedCoopActorArrivalDiagnostics() noexcept;

// Counts the same live player actors used by dedicated co-op assignment.
std::size_t CountDedicatedCoopControllableActors() noexcept;

const char* DedicatedCoopMissionBootstrapErrorName(
	DedicatedCoopMissionBootstrapError error) noexcept;

#endif
