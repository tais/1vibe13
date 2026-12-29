#ifndef JA2_DEDICATED_COOP_MISSION_POLICY_H
#define JA2_DEDICATED_COOP_MISSION_POLICY_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

inline constexpr std::size_t DedicatedCoopStarterRosterSize = 4;
inline constexpr std::size_t MaximumDedicatedCoopStarterCandidates = 256;
inline constexpr std::size_t MaximumDedicatedCoopEstablishedSectorCandidates =
	256;

enum class DedicatedCoopStarterCampaignState : std::uint8_t
{
	Ineligible,
	UntouchedInitial,
	PreparedInitial,
	EstablishedCold,
	EstablishedStrategicCold,
	// A running campaign that the strict proofs below do not cover. It resumes
	// like EstablishedStrategicCold: paused on the map, no sector entered.
	EstablishedUnprovenCold
};

inline constexpr bool DedicatedCoopResumesPausedOnMap(
	DedicatedCoopStarterCampaignState state) noexcept
{
	return state == DedicatedCoopStarterCampaignState::EstablishedStrategicCold ||
		state == DedicatedCoopStarterCampaignState::EstablishedUnprovenCold;
}

struct DedicatedCoopStarterCampaignEvidence
{
	bool gameJustStarted = false;
	bool initialWorldTime = false;
	bool noWorldSector = false;
	bool tacticalWorldUnloaded = false;
	bool starterEnvironmentValid = false;
	std::size_t activePlayerMercs = 0;
	std::size_t validEstablishedMercs = 0;
	std::size_t validEstablishedRosterMercs = 0;
	// Observed transit flags, including actors whose detailed validation fails.
	// A malformed traveler must not be hidden by a healthy stationary merc.
	std::size_t travelingEstablishedMercs = 0;
	std::size_t validPreparedMercs = 0;
	std::size_t unexpectedActivePlayerActors = 0;
	std::size_t delayedHiringEvents = 0;
	std::size_t matchedPreparedEvents = 0;
	// Either actor markers or an orphan delayed event must activate the strict
	// established pending-hire branch before the historical mixed-roster case.
	std::size_t observedPendingHireActors = 0;
	std::size_t validPendingAimHireActors = 0;
	// Completed native deaths remain active roster records until dismissed.
	std::size_t validCompletedDeadMercs = 0;
	std::size_t observedPrisonerActors = 0;
	std::size_t validCapturedPrisoners = 0;
	bool pendingHireCohortConsistent = false;
};

inline constexpr bool ComputeDedicatedCoopStarterArrivalMinute(
	std::uint32_t gameStartingSeconds,
	std::uint32_t firstArrivalDelaySeconds,
	std::uint32_t& minute) noexcept
{
	const std::uint64_t seconds =
		static_cast<std::uint64_t>(gameStartingSeconds) +
		static_cast<std::uint64_t>(firstArrivalDelaySeconds);
	if (seconds > std::numeric_limits<std::uint32_t>::max()) return false;
	const std::uint64_t computed = seconds / 60u;
	if (computed >
		static_cast<std::uint64_t>(
			std::numeric_limits<std::uint32_t>::max()) / 60u)
	{
		return false;
	}
	minute = static_cast<std::uint32_t>(computed);
	return true;
}

// Durable checkpoint classes are recognized only from save-owned gameplay
// facts. The classifier never repairs an ambiguous state: an empty initial
// campaign must have no delayed hires, a prepared one must have exactly one
// validated arrival event for every roster member (the four starters, or the first
// team the players hired at the laptop), and only an unambiguously
// non-initial cold campaign follows the established tactical-launch policy or
// the separately validated strategic-only roster policy below.
// A running campaign is never refused for its roster: the server saved it while
// it ran in that very state (everybody on an assignment, a doctor at home while
// the squad travels, all dead, nobody hired), and refusing it ends the campaign.
inline constexpr DedicatedCoopStarterCampaignState
ClassifyDedicatedCoopStarterCampaign(
	const DedicatedCoopStarterCampaignEvidence& evidence) noexcept
{
	if (!evidence.noWorldSector || !evidence.tacticalWorldUnloaded)
	{
		return DedicatedCoopStarterCampaignState::Ineligible;
	}
	// Either initial marker by itself is still an ambiguous initial campaign.
	// It may not fall through into the broader established-campaign branch.
	if (evidence.gameJustStarted || evidence.initialWorldTime)
	{
		if (!evidence.gameJustStarted || !evidence.initialWorldTime ||
			!evidence.starterEnvironmentValid ||
			evidence.unexpectedActivePlayerActors != 0)
		{
			return DedicatedCoopStarterCampaignState::Ineligible;
		}
		if (evidence.activePlayerMercs == 0 &&
			evidence.validPreparedMercs == 0 &&
			evidence.delayedHiringEvents == 0 &&
			evidence.matchedPreparedEvents == 0)
		{
			return DedicatedCoopStarterCampaignState::UntouchedInitial;
		}
		if (evidence.activePlayerMercs != 0 &&
			evidence.activePlayerMercs <= MaximumDedicatedCoopEstablishedSectorCandidates &&
			evidence.validPreparedMercs == evidence.activePlayerMercs &&
			evidence.delayedHiringEvents == evidence.activePlayerMercs &&
			evidence.matchedPreparedEvents == evidence.activePlayerMercs)
		{
			return DedicatedCoopStarterCampaignState::PreparedInitial;
		}
		return DedicatedCoopStarterCampaignState::Ineligible;
	}
	if (evidence.observedPendingHireActors != 0 ||
		evidence.delayedHiringEvents != 0 ||
		(evidence.observedPrisonerActors != 0 &&
		 (evidence.travelingEstablishedMercs != 0 || evidence.validEstablishedMercs == 0)))
	{
		if (!evidence.pendingHireCohortConsistent ||
			evidence.activePlayerMercs > MaximumDedicatedCoopEstablishedSectorCandidates ||
			evidence.unexpectedActivePlayerActors != 0 ||
			(evidence.observedPendingHireActors == 0 && evidence.observedPrisonerActors == 0) ||
			evidence.observedPrisonerActors != evidence.validCapturedPrisoners ||
			evidence.validPendingAimHireActors != evidence.observedPendingHireActors ||
			evidence.delayedHiringEvents != evidence.validPendingAimHireActors ||
			evidence.validPendingAimHireActors >= evidence.activePlayerMercs ||
			evidence.validCompletedDeadMercs >
				evidence.activePlayerMercs - evidence.validPendingAimHireActors ||
			evidence.validCapturedPrisoners > evidence.activePlayerMercs -
				evidence.validPendingAimHireActors - evidence.validCompletedDeadMercs ||
			evidence.validEstablishedRosterMercs !=
				evidence.activePlayerMercs - evidence.validPendingAimHireActors -
				evidence.validCompletedDeadMercs - evidence.validCapturedPrisoners ||
			evidence.travelingEstablishedMercs > evidence.validEstablishedRosterMercs ||
			evidence.validEstablishedMercs > evidence.validEstablishedRosterMercs -
				evidence.travelingEstablishedMercs)
			return DedicatedCoopStarterCampaignState::EstablishedUnprovenCold;
		return DedicatedCoopStarterCampaignState::EstablishedStrategicCold;
	}
	// Preserve established support for stationary mixed rosters (for example a
	// healthy squad merc alongside a dead, POW, vehicle, or duty-assigned actor).
	// Launch selection still considers only its existing eligible actors. Any
	// observed traveler instead requires the complete new cohort proof below.
	if (evidence.travelingEstablishedMercs == 0 &&
		evidence.activePlayerMercs != 0 && evidence.validEstablishedMercs != 0 &&
		evidence.validEstablishedMercs <= evidence.activePlayerMercs)
		return DedicatedCoopStarterCampaignState::EstablishedCold;
	// Strategic-only resume is a bounded extension, not general support for
	// every historical roster. A healthy merc elsewhere cannot hide malformed
	// or unsupported members of a still-traveling cohort.
	if (evidence.activePlayerMercs != 0 &&
		evidence.activePlayerMercs <=
			MaximumDedicatedCoopEstablishedSectorCandidates &&
		evidence.unexpectedActivePlayerActors == 0 &&
		evidence.validEstablishedRosterMercs == evidence.activePlayerMercs &&
		evidence.travelingEstablishedMercs <= evidence.activePlayerMercs &&
		evidence.validEstablishedMercs <= evidence.activePlayerMercs -
			evidence.travelingEstablishedMercs)
	{
		return DedicatedCoopStarterCampaignState::EstablishedStrategicCold;
	}
	return DedicatedCoopStarterCampaignState::EstablishedUnprovenCold;
}

struct DedicatedCoopPendingAimHireEvidence
{
	bool exactIdentity = false;
	bool activePlayer = false;
	bool aimProfile = false;
	bool profileAwaitingArrival = false;
	bool humanBody = false;
	bool inTransit = false;
	bool unsupportedRole = false;
	bool inSector = false;
	bool betweenSectors = false;
	bool usesLandingZone = false;
	bool arrivingGameInsertion = false;
	bool contractTypeMatches = false;
	bool medicalDepositMatches = false;
	bool insuranceReset = false;
	int life = 0;
	int maximumLife = 0;
	std::int32_t contractDays = 0;
	std::int32_t contractEndMinute = 0;
	std::int32_t timeCanSignElsewhere = 0;
	std::int16_t x = 0, y = 0, landingX = 0, landingY = 0;
	std::int8_t z = -1;
	std::uint16_t groupSlot = 0;
	std::uint32_t arrivalMinute = 0;
	std::uint32_t worldSeconds = 0;
	std::size_t arrivalEvents = 0;
	std::size_t matchingArrivalEvents = 0;
};

inline constexpr bool DedicatedCoopPendingAimHireEligible(
	const DedicatedCoopPendingAimHireEvidence& evidence) noexcept
{
	if (!evidence.exactIdentity || !evidence.activePlayer ||
		!evidence.aimProfile || !evidence.profileAwaitingArrival ||
		!evidence.humanBody || !evidence.inTransit || evidence.unsupportedRole ||
		evidence.inSector || evidence.betweenSectors || evidence.groupSlot != 0 ||
		!evidence.usesLandingZone || !evidence.arrivingGameInsertion ||
		!evidence.contractTypeMatches || !evidence.medicalDepositMatches ||
		!evidence.insuranceReset || evidence.life < 15 ||
		evidence.maximumLife < evidence.life || evidence.maximumLife > 100 ||
		(evidence.contractDays != 1 && evidence.contractDays != 7 && evidence.contractDays != 14) ||
		evidence.x < 1 || evidence.x > 16 || evidence.y < 1 || evidence.y > 16 ||
		evidence.z != 0 || evidence.x != evidence.landingX || evidence.y != evidence.landingY ||
		evidence.arrivalMinute == 0 ||
		evidence.arrivalMinute > std::numeric_limits<std::uint32_t>::max() / 60u ||
		evidence.arrivalEvents != 1 || evidence.matchingArrivalEvents != 1)
		return false;
	// A landing behind the clock is resumed as it was saved. A warp that skips
	// events (stock's auto-bandage, autoresolve) leaves it overdue, and a stop
	// right after saves it so; stock runs it at the next tick, where the server
	// books it again for the next minute (PostponeDedicatedCoopAimLanding).
	// Native pre-arrival contracts use the hire day's midnight plus days+1.
	// A normal flight is either later that day or on the following morning.
	const std::uint64_t arrival = evidence.arrivalMinute;
	const std::uint64_t end = arrival - arrival % 1440u +
		static_cast<std::uint64_t>(evidence.contractDays) * 1440u +
		((arrival % 1440u) / 60u) * 60u;
	if (evidence.contractEndMinute <= 0 ||
		(static_cast<std::uint64_t>(evidence.contractEndMinute) != end &&
		 static_cast<std::uint64_t>(evidence.contractEndMinute) != end + 1440u))
		return false;
	return evidence.contractDays == 14
		? evidence.timeCanSignElsewhere == evidence.contractEndMinute
		: evidence.timeCanSignElsewhere >= 0 &&
		  static_cast<std::uint32_t>(evidence.timeCanSignElsewhere) <= evidence.worldSeconds / 60u;
}

// A completed death is retained employment, not a living squad member or a
// pending arrival. Native cleanup must already have removed all live membership;
// read-only resume never finishes a death, retires an actor or edits its contract.
struct DedicatedCoopCompletedDeathEvidence
{
	bool exactIdentity = false, activePlayer = false, realProfile = false;
	bool profileDead = false, humanBody = false, deathAssignment = false;
	bool deathFlag = false, deathUiComplete = false, noLiveMembership = false;
	bool unsupportedRole = false, airborne = false, betweenSectors = false;
	bool visitedSector = false;
	int life = 0, maximumLife = 0, breath = 0, maximumBreath = 0;
	std::int32_t contractEndMinute = 0;
	std::int16_t x = 0, y = 0;
	std::int8_t z = -1;
	std::uint16_t groupSlot = 0;
};

inline constexpr bool DedicatedCoopCompletedDeathEligible(
	const DedicatedCoopCompletedDeathEvidence& evidence) noexcept
{
	return evidence.exactIdentity && evidence.activePlayer && evidence.realProfile &&
		evidence.profileDead && evidence.humanBody && evidence.deathAssignment &&
		evidence.deathFlag && evidence.deathUiComplete && evidence.noLiveMembership &&
		!evidence.unsupportedRole && !evidence.airborne && !evidence.betweenSectors &&
		evidence.visitedSector && evidence.life == 0 && evidence.maximumLife > 0 &&
		evidence.breath == 0 && evidence.maximumBreath == 0 &&
		evidence.contractEndMinute >= 0 && evidence.groupSlot == 0 &&
		evidence.x >= 1 && evidence.x <= 16 && evidence.y >= 1 && evidence.y <= 16 &&
		evidence.z >= 0 && evidence.z <= 3;
}

// Only the completed first native capture is recognized here. Prisoner rescue,
// later prisons and interrogation need their own lifecycle proof. Inspection
// does not capture, relocate, equip or heal anyone.
struct DedicatedCoopCapturedPrisonerEvidence
{
	bool exactIdentity = false, activePlayer = false, realProfile = false;
	bool profileHired = false, humanBody = false, prisonerAssignment = false;
	bool nativeCapture = false, exactInsertion = false, noLiveMembership = false;
	bool neutral = false, deathUiComplete = false;
	bool unsupportedRole = false, airborne = false, betweenSectors = false;
	bool inSector = false, deathFlag = false, inventoryEmpty = false;
	int life = 0, maximumLife = 0, bleeding = 0;
	std::int32_t contractEndMinute = 0;
	std::int16_t x = 0, y = 0, prisonX = 0, prisonY = 0;
	std::int8_t z = -1;
	std::uint16_t groupSlot = 0;
};

inline constexpr bool DedicatedCoopCapturedPrisonerEligible(
	const DedicatedCoopCapturedPrisonerEvidence& evidence) noexcept
{
	return evidence.exactIdentity && evidence.activePlayer && evidence.realProfile &&
		evidence.profileHired && evidence.humanBody && evidence.prisonerAssignment &&
		evidence.nativeCapture && evidence.exactInsertion && evidence.noLiveMembership &&
		evidence.neutral && evidence.deathUiComplete && evidence.inventoryEmpty &&
		!evidence.unsupportedRole && !evidence.airborne && !evidence.betweenSectors &&
		!evidence.inSector && !evidence.deathFlag && evidence.life > 0 &&
		evidence.life <= evidence.maximumLife && evidence.maximumLife <= 100 &&
		evidence.bleeding == 0 && evidence.contractEndMinute >= 0 && evidence.groupSlot == 0 &&
		evidence.x >= 1 && evidence.x <= 16 && evidence.y >= 1 && evidence.y <= 16 &&
		evidence.x == evidence.prisonX && evidence.y == evidence.prisonY && evidence.z == 0;
}

// Pointer-free evidence for one living on-foot squad member's native group.
// The adapter must prove exact, unique member identities and group/actor sector
// agreement. Initial delayed hires are a different lifecycle and never use this
// policy. A valid strategic resume does not authorize movement or advance time.
struct DedicatedCoopEstablishedGroupEvidence
{
	bool identityValid = false;
	bool playerFootGroup = false;
	bool membersConsistent = false;
	std::size_t declaredMembers = 0;
	std::size_t observedMembers = 0;
	std::size_t actorMatches = 0;
	std::int16_t x = 0;
	std::int16_t y = 0;
	std::int8_t z = -1;
	std::int16_t nextX = 0;
	std::int16_t nextY = 0;
	bool betweenSectors = false;
	bool actorBetweenSectors = false;
	std::uint32_t traverseMinutes = 0;
	std::uint32_t arrivalMinutes = 0;
	std::uint32_t worldSeconds = 0;
	std::size_t arrivalEvents = 0;
	std::size_t matchingArrivalEvents = 0;
	std::size_t delayedHiringEvents = 0;
};

inline constexpr bool DedicatedCoopEstablishedArrivalTargetsGroup(
	std::uint32_t eventParameter, std::uint16_t groupSlot) noexcept
{
	return groupSlot >= 1 && groupSlot <= 255 &&
		static_cast<std::uint8_t>(eventParameter) == groupSlot;
}

inline constexpr bool DedicatedCoopEstablishedArrivalMatches(
	std::uint32_t eventParameter, std::uint16_t groupSlot,
	std::uint32_t eventSeconds, std::uint32_t arrivalMinutes,
	bool oneTimeEvent, std::uint32_t timeOffset, std::uint8_t flags) noexcept
{
	return groupSlot >= 1 && groupSlot <= 255 && eventParameter == groupSlot &&
		arrivalMinutes != 0 &&
		arrivalMinutes <= std::numeric_limits<std::uint32_t>::max() / 60u &&
		eventSeconds == arrivalMinutes * 60u && oneTimeEvent &&
		timeOffset == 0 && flags == 0;
}

inline constexpr bool DedicatedCoopEstablishedGroupConsistent(
	const DedicatedCoopEstablishedGroupEvidence& evidence) noexcept
{
	if (!evidence.identityValid || !evidence.playerFootGroup ||
		!evidence.membersConsistent || evidence.declaredMembers == 0 ||
		evidence.declaredMembers > MaximumDedicatedCoopEstablishedSectorCandidates ||
		evidence.observedMembers != evidence.declaredMembers ||
		evidence.actorMatches != 1 || evidence.x < 1 || evidence.x > 16 ||
		evidence.y < 1 || evidence.y > 16 || evidence.z < 0 || evidence.z > 3 ||
		evidence.betweenSectors != evidence.actorBetweenSectors ||
		evidence.delayedHiringEvents != 0)
		return false;
	if (!evidence.betweenSectors)
		return evidence.arrivalEvents == 0 && evidence.matchingArrivalEvents == 0;
	// No travel time is stock's too: a squad that waits to arrive with others
	// (wall 2) stands between sectors with only its arrival to come.
	if (evidence.z != 0 || evidence.nextX < 1 || evidence.nextX > 16 ||
		evidence.nextY < 1 || evidence.nextY > 16 ||
		evidence.traverseMinutes == std::numeric_limits<std::uint32_t>::max() ||
		evidence.arrivalMinutes == 0 ||
		evidence.arrivalMinutes > std::numeric_limits<std::uint32_t>::max() / 60u ||
		evidence.arrivalEvents != 1 || evidence.matchingArrivalEvents != 1)
		return false;
	// An arrival behind the clock is resumed as it was saved: a warp that skips
	// events (stock's auto-bandage) leaves it so, and stock runs it at the next
	// tick, once the time leader runs the clock.
	const int dx = evidence.nextX - evidence.x;
	const int dy = evidence.nextY - evidence.y;
	return (dx == 0 && (dy == -1 || dy == 1)) ||
		(dy == 0 && (dx == -1 || dx == 1));
}

inline constexpr bool DedicatedCoopStarterLaunchReady(
	std::size_t campaignReadyPeers,
	bool gatherGraceElapsed,
	bool strategicMapReady) noexcept
{
	return strategicMapReady && campaignReadyPeers != 0 &&
		(campaignReadyPeers >= DedicatedCoopStarterRosterSize ||
			gatherGraceElapsed);
}

// Direct co-op control is deliberately narrower than the legacy
// OK_CONTROLLABLE_MERC predicate. Somebody in a vehicle takes orders like a merc
// on a squad: to drive, to change seats, to get out, to shoot. The vehicle itself
// never does; its driver drives it.
inline constexpr bool DedicatedCoopEstablishedActorRoleEligible(
	bool ordinarySquadAssignment,
	bool vehicleBody,
	bool driver,
	bool passenger) noexcept
{
	if (ordinarySquadAssignment) return !vehicleBody && !driver && !passenger;
	return !vehicleBody && (driver || passenger);
}

struct DedicatedCoopEstablishedActorEvidence
{
	bool exactIdentity = false;
	bool activePlayer = false;
	bool ordinarySquadAssignment = false;
	bool vehicleBody = false;
	bool driver = false;
	bool passenger = false;
	bool airborne = false;
	bool visitedSector = false;
	int life = 0;
	int maximumLife = 0;
	std::int16_t x = 0;
	std::int16_t y = 0;
	std::int8_t z = -1;
};

inline constexpr bool DedicatedCoopEstablishedRosterActorEligible(
	const DedicatedCoopEstablishedActorEvidence& evidence) noexcept
{
	return evidence.exactIdentity && evidence.activePlayer &&
		DedicatedCoopEstablishedActorRoleEligible(
			evidence.ordinarySquadAssignment, evidence.vehicleBody,
			evidence.driver, evidence.passenger) &&
		!evidence.airborne &&
		evidence.visitedSector && evidence.life > 0 &&
		evidence.maximumLife >= evidence.life &&
		evidence.x >= 1 && evidence.x <= 16 &&
		evidence.y >= 1 && evidence.y <= 16 &&
		evidence.z >= 0 && evidence.z <= 3;
}

struct DedicatedCoopPostCombatReturnEvidence
{
	bool missionPlayable = false;
	bool hostileWorldArmed = false;
	bool worldLoaded = false;
	bool gameScreen = false;
	bool validWorldSector = false;
	bool lastBattleWon = false;
	bool enemyInSector = true;
	bool enemiesRemaining = true;
	bool combatActive = true;
	bool tacticalActionsPending = true;
	bool interruptPending = true;
	bool bulletsPending = true;
	bool explosionsPending = true;
	bool dialogueActive = true;
	bool dialogueQueued = true;
	bool triggerTimerPending = true;
	bool autoResolveActive = true;
	bool autoResolvePending = true;
	bool meanwhileActive = true;
	bool meanwhilePending = true;
	bool tacticalTraversal = true;
	bool autoBandageActive = true;
	bool boxingActive = true;
	bool saveLoadActive = true;
	bool uiTransitionPending = true;
	bool customTimerPending = true;
	bool temporarySchedulePending = true;
};

// This is intentionally stricter than the victory flag alone.  The flag is
// serialized and can be stale on resume; the process-local hostile-world arm
// and the full quiescence proof make the return a one-world committed action.
// Temporary schedules are the one deliberate exception: the native strategic
// unload owns and destroys that tactical-only state, and checkpoint eligibility
// verifies that it is gone after the world has been torn down.
inline constexpr bool DedicatedCoopPostCombatReturnReady(
	const DedicatedCoopPostCombatReturnEvidence& evidence) noexcept
{
	return evidence.missionPlayable && evidence.hostileWorldArmed &&
		evidence.worldLoaded && evidence.gameScreen &&
		evidence.validWorldSector && evidence.lastBattleWon &&
		!evidence.enemyInSector && !evidence.enemiesRemaining &&
		!evidence.combatActive && !evidence.tacticalActionsPending &&
		!evidence.interruptPending && !evidence.bulletsPending &&
		!evidence.explosionsPending && !evidence.dialogueActive &&
		!evidence.dialogueQueued && !evidence.triggerTimerPending &&
		!evidence.autoResolveActive && !evidence.autoResolvePending &&
		!evidence.meanwhileActive && !evidence.meanwhilePending &&
		!evidence.tacticalTraversal && !evidence.autoBandageActive &&
		!evidence.boxingActive && !evidence.saveLoadActive &&
		!evidence.uiTransitionPending && !evidence.customTimerPending;
}

// A secured sector stays loaded for peaceful play. Hostiles reappearing reopen
// the encounter; otherwise an accepted shared return waits for the same full
// quiescence proof as the original post-combat return (no pending dialogue,
// effects, actions, timers or schedules beyond the native-owned exception).
// Darren's boxing match is a fight, but no battle: the sector stays secured, and
// nobody leaves before it is over, as in stock.
enum class DedicatedCoopPeacefulTacticalStep : std::uint8_t
{
	Stay,
	ResumeEncounter,
	ReturnToMap
};

inline constexpr DedicatedCoopPeacefulTacticalStep EvaluateDedicatedCoopPeacefulTacticalStep(
	const DedicatedCoopPostCombatReturnEvidence& evidence, bool returnRequested) noexcept
{
	if (evidence.boxingActive) return DedicatedCoopPeacefulTacticalStep::Stay;
	if (evidence.combatActive || evidence.enemyInSector || evidence.enemiesRemaining)
		return DedicatedCoopPeacefulTacticalStep::ResumeEncounter;
	return returnRequested && DedicatedCoopPostCombatReturnReady(evidence)
		? DedicatedCoopPeacefulTacticalStep::ReturnToMap
		: DedicatedCoopPeacefulTacticalStep::Stay;
}

enum class DedicatedCoopPostCombatReturnStep : std::uint8_t
{
	ResumePlayable,
	WaitForFreshBoundary,
	UnloadWorld
};

// Admission is already stopped when this decision is evaluated. Gameplay
// evidence is therefore qualitatively different from queue drainage: a
// regressed victory/world predicate must reopen the live session, while a
// still-valid victory may wait locally for the final authoritative queues to
// drain before mutation.
inline constexpr DedicatedCoopPostCombatReturnStep
EvaluateDedicatedCoopPostCombatReturnStep(
	bool gameplayEvidenceReady,
	bool freshLocalBoundary) noexcept
{
	if (!gameplayEvidenceReady)
		return DedicatedCoopPostCombatReturnStep::ResumePlayable;
	return freshLocalBoundary
		? DedicatedCoopPostCombatReturnStep::UnloadWorld
		: DedicatedCoopPostCombatReturnStep::WaitForFreshBoundary;
}

// Native JA2 owns the defeat teardown and can retire the tactical world before
// the dedicated runtime observes a stable defeat predicate.  Once a launched
// hostile mission loses that world, admission must remain closed until the
// resulting strategic state has been checkpointed.  Otherwise the runtime
// reopens a worldless tactical session while still considering it playable.
inline constexpr bool DedicatedCoopWorldDrainRequiresStrategicCheckpoint(
	bool hostileWorldArmed,
	bool tacticalMissionActive) noexcept
{
	return hostileWorldArmed && tacticalMissionActive;
}

struct DedicatedCoopEstablishedSectorCandidate
{
	std::int16_t x = 0;
	std::int16_t y = 0;
	std::int8_t z = -1;
	bool eligible = false;
	bool hostile = false;
};

enum class DedicatedCoopEstablishedSectorSelectionError : std::uint8_t
{
	None,
	InvalidInput,
	NoEligibleSector
};

struct DedicatedCoopEstablishedSectorSelection
{
	DedicatedCoopEstablishedSectorSelectionError error =
		DedicatedCoopEstablishedSectorSelectionError::InvalidInput;
	std::int16_t x = 0;
	std::int16_t y = 0;
	std::int8_t z = -1;
	bool hostile = false;

	explicit constexpr operator bool() const noexcept
	{
		return error == DedicatedCoopEstablishedSectorSelectionError::None;
	}
};

// Chooses one hostile save-owned sector that contains a tactically eligible
// player actor. Peaceful sectors stay worldless until a strategic intent/exit
// protocol exists; ties use canonical surface/depth, row, then column order and
// are independent of repository iteration order.
inline DedicatedCoopEstablishedSectorSelection
SelectDedicatedCoopEstablishedSector(
	const DedicatedCoopEstablishedSectorCandidate* candidates,
	std::size_t candidateCount) noexcept
{
	DedicatedCoopEstablishedSectorSelection selected;
	if ((candidateCount != 0 && candidates == nullptr) ||
		candidateCount > MaximumDedicatedCoopEstablishedSectorCandidates)
	{
		return selected;
	}

	bool found = false;
	for (std::size_t index = 0; index < candidateCount; ++index)
	{
		const DedicatedCoopEstablishedSectorCandidate& candidate =
			candidates[index];
		if (!candidate.eligible || !candidate.hostile ||
			candidate.x < 1 || candidate.x > 16 ||
			candidate.y < 1 || candidate.y > 16 ||
			candidate.z < 0 || candidate.z > 3)
		{
			continue;
		}
		const bool better = !found || candidate.z < selected.z ||
			(candidate.z == selected.z &&
				(candidate.y < selected.y ||
					(candidate.y == selected.y &&
						candidate.x < selected.x)));
		if (!better) continue;
		selected.x = candidate.x;
		selected.y = candidate.y;
		selected.z = candidate.z;
		selected.hostile = candidate.hostile;
		found = true;
	}
	selected.error = found
		? DedicatedCoopEstablishedSectorSelectionError::None
		: DedicatedCoopEstablishedSectorSelectionError::NoEligibleSector;
	return selected;
}

struct DedicatedCoopStarterCandidate
{
	std::uint8_t profileId = 0;
	std::uint32_t hireCharge = 0;
	bool aimProfile = false;
	bool hireable = false;
	bool healthy = false;
};

enum class DedicatedCoopStarterSelectionError : std::uint8_t
{
	None,
	InvalidInput,
	TeamCapacityTooSmall,
	InsufficientCandidates,
	InsufficientFunds
};

struct DedicatedCoopStarterSelection
{
	DedicatedCoopStarterSelectionError error =
		DedicatedCoopStarterSelectionError::InvalidInput;
	std::array<std::uint8_t, DedicatedCoopStarterRosterSize> profiles{};
	std::uint64_t totalCharge = 0;

	explicit constexpr operator bool() const noexcept
	{
		return error == DedicatedCoopStarterSelectionError::None;
	}
};

// Choose a complete starter roster before legacy hiring mutates any campaign
// state. Duplicate profile records collapse to their lowest declared charge;
// the canonical order is charge, then profile id. A caller either receives the
// entire fixed-size roster within budget or no profiles at all.
inline DedicatedCoopStarterSelection SelectDedicatedCoopStarterRoster(
	const DedicatedCoopStarterCandidate* candidates,
	std::size_t candidateCount,
	std::uint64_t availableFunds,
	std::size_t availableTeamSlots) noexcept
{
	DedicatedCoopStarterSelection result;
	if ((candidateCount != 0 && candidates == nullptr) ||
		candidateCount > MaximumDedicatedCoopStarterCandidates)
	{
		return result;
	}
	if (availableTeamSlots < DedicatedCoopStarterRosterSize)
	{
		result.error =
			DedicatedCoopStarterSelectionError::TeamCapacityTooSmall;
		return result;
	}

	struct EligibleCandidate
	{
		std::uint8_t profileId = 0;
		std::uint32_t hireCharge = 0;
	};
	std::array<EligibleCandidate, MaximumDedicatedCoopStarterCandidates>
		eligible{};
	std::size_t eligibleCount = 0;

	// Scan profile ids rather than trusting content order. This both deduplicates
	// malformed availability lists and makes selection independent of UI sort.
	for (std::uint16_t profile = 0;
		profile <= std::numeric_limits<std::uint8_t>::max(); ++profile)
	{
		bool found = false;
		std::uint32_t lowestCharge =
			std::numeric_limits<std::uint32_t>::max();
		for (std::size_t index = 0; index < candidateCount; ++index)
		{
			const DedicatedCoopStarterCandidate& candidate = candidates[index];
			if (candidate.profileId != profile || !candidate.aimProfile ||
				!candidate.hireable || !candidate.healthy ||
				candidate.hireCharge >
					static_cast<std::uint32_t>(
						std::numeric_limits<std::int32_t>::max()))
			{
				continue;
			}
			found = true;
			if (candidate.hireCharge < lowestCharge)
				lowestCharge = candidate.hireCharge;
		}
		if (found)
			eligible[eligibleCount++] = {
				static_cast<std::uint8_t>(profile), lowestCharge};
	}

	if (eligibleCount < DedicatedCoopStarterRosterSize)
	{
		result.error =
			DedicatedCoopStarterSelectionError::InsufficientCandidates;
		return result;
	}

	// The bounded list makes insertion sort simple, allocation-free, and stable.
	for (std::size_t index = 1; index < eligibleCount; ++index)
	{
		const EligibleCandidate value = eligible[index];
		std::size_t destination = index;
		while (destination != 0)
		{
			const EligibleCandidate& previous = eligible[destination - 1];
			if (previous.hireCharge < value.hireCharge ||
				(previous.hireCharge == value.hireCharge &&
					previous.profileId < value.profileId))
			{
				break;
			}
			eligible[destination] = previous;
			--destination;
		}
		eligible[destination] = value;
	}

	std::uint64_t total = 0;
	for (std::size_t index = 0;
		index < DedicatedCoopStarterRosterSize; ++index)
	{
		result.profiles[index] = eligible[index].profileId;
		total += eligible[index].hireCharge;
	}
	result.totalCharge = total;
	if (total > availableFunds)
	{
		result.profiles = {};
		result.error = DedicatedCoopStarterSelectionError::InsufficientFunds;
		return result;
	}

	result.error = DedicatedCoopStarterSelectionError::None;
	return result;
}

#endif
