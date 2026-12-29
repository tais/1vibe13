#include "DedicatedCoopAttack.h"
#include "DedicatedCoopAutoResolve.h"
#include "DedicatedCoopPlacement.h"
#include "DedicatedCoopRuntime.h"
#include "CoopAdmissionFingerprint.h"
#include "types.h"
#include "GameVersion.h"
#include "DedicatedCoopArrival.h"
#include "DedicatedCoopMercOwners.h"
#include "DedicatedCoopTravel.h"
#include "DedicatedCoopMapBoxes.h"
#include "DedicatedCoopMapOrders.h"
#include "DedicatedCoopTimeRefusal.h"
#include "DedicatedCoopAimHire.h"
#include "DedicatedCoopCampaignEconomy.h"
#include "DedicatedCoopCampaignAimQuotes.h"
#include "DedicatedCoopCampaignGroups.h"
#include "CoopCampaignStatus.h"
#include "CoopCampaignTimeAuthority.h"
#include "CoopCampaignActionAuthority.h"
#include "CoopCampaignHireAuthority.h"
#include "DedicatedCoopSurrender.h"
#include "DedicatedCoopBattleNotice.h"
#include "TacticalInterruptHost.h"
#include "Quests.h"
#include "CoopIdleWatch.h"
#include "CoopOfflineInterruptGuard.h"
#include "CoopStallWatch.h"
#include "DedicatedCoopNativePrompt.h"
#include "CoopCampaignTravelRefusal.h"
#include "CoopSecuredSectorStop.h"
#include "TacticalBattleCheckpointPolicy.h"
#include "DedicatedCoopMeanwhile.h"
#include "DedicatedCheckpointRuntimeEvidence.h"

#include "DedicatedContentManifest.h"
#include "DedicatedCampaignSaveBridge.h"
#include "DedicatedCoopMissionBootstrap.h"
#include "DedicatedCoopExitGrid.h"
#include "DedicatedCoopSectorExit.h"
#include "DedicatedCoopSkills.h"
#include "DedicatedCoopAssignment.h"
#include "DedicatedCoopAssignments.h"
#include "DedicatedCoopContract.h"
#include "DedicatedCoopConversation.h"
#include "DedicatedCoopExitGrids.h"
#include "DedicatedCoopRevealedRooms.h"
#include "DedicatedCoopBattleView.h"
#include "DedicatedCoopBook.h"
#include "DedicatedCoopPlayerPause.h"
#include "DedicatedCoopSquadOrders.h"
#include "DedicatedCoopCampaignStart.h"
#include "DedicatedCoopRoutes.h"
#include "DedicatedCoopLamps.h"
#include "DedicatedCoopPlayers.h"
#include "DedicatedCoopSaves.h"
#include "DedicatedCoopScenes.h"
#include "DedicatedCoopSectorPicture.h"
#include "DedicatedCoopMessageLog.h"
#include "DedicatedCoopBattleEvents.h"
#include "DedicatedCoopShop.h"
#include "DedicatedCoopSpeech.h"
#include "DedicatedCoopCampaignTeam.h"
#include "DedicatedCoopCampaignMap.h"
#include "DedicatedCoopTacticalPreview.h"
#include "DedicatedCoopTravelPreview.h"
#include "DedicatedCoopVehicles.h"
#include "DedicatedCoopPostCombatCheckpointPolicy.h"
#include "DedicatedCoopTacticalHost.h"
#include "DedicatedCoopInventoryPublication.h"
#include "CampaignPackage.h"
#include "GameContext.h"
#include "SaveLoadGame.h"
#include "SoldierRepository.h"
#include "TacticalActor.h"
#include "TacticalActorRouteExecution.h"
#include "TacticalCommandHost.h"
#include "TacticalWorldAdapter.h"
#include "TacticalWorldObserverHost.h"
#include "gameloop.h"

#include "Auto Resolve.h"
#include "Boxing.h"
#include "Bullets.h"
#include "Dialogue Control.h"
#include "Explosion Control.h"
#include "Font Control.h"
#include "Game Clock.h"
#include "Auto Bandage.h"
#include "Handle UI.h"
#include "Meanwhile.h"
#include "Campaign Types.h"
#include "Overhead.h"
#include "PreBattle Interface.h"
#include "Queen Command.h"
#include "Reinforcement.h"
#include "Scheduling.h"
#include "Timer Control.h"
#include "World Items.h"
#include "message.h"
#include "gamescreen.h"
#include "random.h"
#include "screenids.h"
#include "strategicmap.h"

#include "FullEngineCoopAdmissionListener.h"
#include "CoopActorAssignmentPolicy.h"
#include "CoopCampaignStatus.h"
#include "DedicatedCoopCampaignGroups.h"
#include "CoopCampaignTimeAuthority.h"
#include "CoopCampaignActionAuthority.h"
#include "DedicatedCoopSurrender.h"
#include "DedicatedCoopBattleNotice.h"
#include "DedicatedCoopMeanwhile.h"
#include "CoopCampaignHireAuthority.h"
#include "FullEngineCoopCampaignSyncServer.h"
#include "FullEngineCoopTacticalServer.h"
#include "OsAdmissionTokenSource.h"

#include <Engine/Core/DedicatedCheckpointEligibility.h>
#include <Engine/Core/RuntimeFingerprint.h>

#include <vfs/Core/vfs.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <memory>
#include <new>
#include <string>
#include <utility>

#include "gameplay_lua_policy.h"
#include "GameSettings.h"
#include "Map Screen Interface.h"
#include "Soldier Profile Constants.h"
#include "Soldier Profile.h"
#include "interface Dialogue.h"
#include "Handle Items.h"

extern BOOLEAN gfDedicatedServerProcessFailed;
extern BOOLEAN gfProgramIsRunning;
extern BOOLEAN gfWaitingForTriggerTimer;
extern UINT32 guiArrived;
extern UINT32 guiMilitiaArrived;
extern BOOLEAN gfInMsgBox;
extern BOOLEAN fShowUpdateBox;

namespace
{
// The time this server measures its deadlines and its patience on: it stands still
// while a player has paused the game, so nobody runs out of it meanwhile.
struct Clock
{
	using duration = std::chrono::steady_clock::duration;
	using time_point = std::chrono::steady_clock::time_point;
	static time_point now() noexcept { return DedicatedCoopGameNow(); }
};

constexpr auto IneligibleRetryDelay = std::chrono::seconds(5);
constexpr auto StarterPeerGatherGrace = std::chrono::seconds(10);
// How long an interrupt waits for a disconnected owner's eligible mercs before
// the server passes for them (they cannot be commanded by anyone else).
constexpr auto OfflineInterruptGrace = std::chrono::seconds(30);
// After this long offline, a player's mercs are lent to the players who are
// here (a client relaunch or a short drop stays within it).
constexpr auto OfflineLendGrace = std::chrono::seconds(45);
// A client sends something every five seconds. After this long without a word the
// player counts as gone; the client gives up on such a line sooner and comes back.
constexpr unsigned SilentPlayerMilliseconds = 45000;
// Sooner than that the player still has their seat, but not the campaign's clock:
// nobody else could stop it. Longer than a bad line's pauses with what they hold up.
constexpr std::uint64_t SilentTimeLeaderMilliseconds = 12000;
// What the players agreed on goes ahead without the answer to somebody's last
// order when that answer cannot leave: their line is dead, or they are not back.
constexpr auto CampaignAnswerGrace = std::chrono::seconds(5);
constexpr auto DialogueStallLimit = std::chrono::seconds(60);
constexpr auto PauseLockStallLimit = std::chrono::seconds(60);
// Interrupts resolve within the action that raised them; a merc who has been
// still this long is not going to get there any more.
constexpr auto InterruptStallLimit = std::chrono::seconds(3);
constexpr auto AttackStallLimit = std::chrono::seconds(3);
// Long enough for the players to see whose turn it is before the server ends it.
constexpr auto NobodyTurnLimit = std::chrono::seconds(2);
// Stock auto-bandage finishes once no medic can treat anyone (its "complete");
// a session that never gets there is ended rather than holding the clock.
constexpr auto AutoBandageStallLimit = std::chrono::seconds(120);
// A script's scene in which nobody has moved, spoken or given for so long ends.
constexpr auto SceneStallLimit = std::chrono::seconds(15);
// A return to the map waits so long for somebody of a script with a gift.
constexpr auto NpcGiftPatience = std::chrono::seconds(20);
// How long somebody who leaves a sector the others stay in waits for quiet.
constexpr auto SectorLeavePatience = std::chrono::seconds(20);

// The stock tactical clock: compression is forced to 1x on the game screen; a
// pause lock (a native modal sequence) is never overridden.
void RunDedicatedCoopTacticalClock() noexcept
{
	if (PauseStateLocked()) return;
	if (giTimeCompressMode != TIME_COMPRESS_X1) SetGameTimeCompressionLevel(TIME_COMPRESS_X1);
	if (GamePaused()) UnPauseGame();
}
constexpr auto StarterActorArrivalTimeout = std::chrono::minutes(2);
constexpr auto PostCombatCheckpointTimeout = std::chrono::minutes(2);
constexpr auto SecuredSectorStopReturnTimeout = std::chrono::seconds(90);
// How long a stop on the map waits for what a merc is saying.
constexpr auto StopLineTimeout = std::chrono::seconds(60);
constexpr auto HidingTimeout = std::chrono::seconds(60);
constexpr auto BattleStopTimeout = std::chrono::seconds(120);
// How long a sector plays on without any connection. A lost line is back sooner.
constexpr auto NobodyPlaysGrace = std::chrono::seconds(10);

static_assert(CoopSession::MaximumAuthorityPeers ==
	DedicatedCoopStarterRosterSize,
	"starter launch capacity must match the deterministic roster");

const char* RandomInstallResultName(
	GameSimulationRandomInstallError result) noexcept
{
	switch (result)
	{
		case GameSimulationRandomInstallError::None: return "success";
		case GameSimulationRandomInstallError::SourceAlreadyObserved:
			return "random source was already observed";
		case GameSimulationRandomInstallError::AlreadyInstalled:
			return "simulation random source was already installed";
	}
	return "unknown random installation result";
}

const char* CampaignStoreErrorName(DedicatedCampaignStoreError error) noexcept
{
	switch (error)
	{
		case DedicatedCampaignStoreError::None: return "none";
		case DedicatedCampaignStoreError::InvalidIdentity: return "invalid campaign identity";
		case DedicatedCampaignStoreError::BackendIdentityMismatch: return "backend identity mismatch";
		case DedicatedCampaignStoreError::MissingContentManifestSha256: return "missing content manifest SHA-256";
		case DedicatedCampaignStoreError::AlreadyOpen: return "campaign store already open";
		case DedicatedCampaignStoreError::AlreadyExists: return "campaign already exists";
		case DedicatedCampaignStoreError::NotFound: return "campaign not found";
		case DedicatedCampaignStoreError::NoValidCheckpoint: return "no valid checkpoint";
		case DedicatedCampaignStoreError::IncompatibleManifest: return "incompatible campaign manifest";
		case DedicatedCampaignStoreError::UnsupportedManifestFormat: return "unsupported campaign manifest";
		case DedicatedCampaignStoreError::SplitBrain: return "conflicting checkpoint generations";
		case DedicatedCampaignStoreError::NotOpen: return "campaign store not open";
		case DedicatedCampaignStoreError::GenerationExhausted: return "checkpoint generation exhausted";
		case DedicatedCampaignStoreError::PublicationDurabilityUnknown: return "manifest durability unknown";
		case DedicatedCampaignStoreError::PublicationStateUnknown: return "manifest publication state unknown";
		case DedicatedCampaignStoreError::BackendFailure: return "campaign storage backend failure";
	}
	return "unknown campaign store error";
}

const char* CampaignBootDetail(
	const DedicatedCampaignBootResult& result) noexcept
{
	if (result.filesystemError != DedicatedCampaignFilesystemError::None)
		return DedicatedCampaignFilesystemErrorName(result.filesystemError);
	if (result.storeError != DedicatedCampaignStoreError::None)
		return CampaignStoreErrorName(result.storeError);
	return "none";
}

const char* CampaignSyncServerResultName(
	CoopSession::FullEngineCoopCampaignSyncServerResult result) noexcept
{
	using Result = CoopSession::FullEngineCoopCampaignSyncServerResult;
	switch (result)
	{
		case Result::Success: return "success";
		case Result::InvalidConfiguration: return "invalid configuration";
		case Result::AlreadyActive: return "already active";
		case Result::NotActive: return "not active";
		case Result::InvalidSessionEpoch: return "invalid session epoch";
		case Result::InvalidCheckpoint: return "invalid checkpoint";
		case Result::CheckpointNotNewer: return "checkpoint is not newer";
		case Result::SourceUnavailable: return "checkpoint source unavailable";
		case Result::SourceDescriptorMismatch: return "checkpoint source descriptor mismatch";
		case Result::InvalidPeerSet: return "invalid peer set";
		case Result::PeerCapacityReached: return "peer capacity reached";
		case Result::InvalidPeer: return "invalid peer";
		case Result::StaleTransport: return "stale transport";
		case Result::MalformedFrame: return "malformed campaign frame";
		case Result::ClaimedIdentityMismatch: return "claimed identity mismatch";
		case Result::StaleTransfer: return "stale campaign transfer";
		case Result::UnexpectedFrame: return "unexpected campaign frame";
		case Result::SequenceMismatch: return "campaign sequence mismatch";
		case Result::IntegrityMismatch: return "campaign integrity mismatch";
		case Result::ClientRejected: return "client rejected campaign transfer";
		case Result::TransferExhausted: return "campaign transfer sequence exhausted";
		case Result::CodecFailure: return "campaign codec failure";
		case Result::AllocationFailure: return "campaign allocation failure";
		case Result::TransportBackpressured: return "campaign transport backpressured";
		case Result::Busy: return "campaign synchronizer busy";
		case Result::TerminalFailure: return "campaign synchronizer terminal failure";
	}
	return "unknown campaign synchronization result";
}

const char* TacticalServerResultName(
	CoopSession::FullEngineCoopTacticalServerResult result) noexcept
{
	using Result = CoopSession::FullEngineCoopTacticalServerResult;
	switch (result)
	{
		case Result::Success: return "success";
		case Result::InvalidConfiguration: return "invalid configuration";
		case Result::NotActive: return "not active";
		case Result::AlreadyActive: return "already active";
		case Result::AdmissionInactive: return "admission inactive";
		case Result::SessionEpochMismatch: return "session epoch mismatch";
		case Result::NoWorld: return "no tactical world";
		case Result::InvalidContext: return "invalid tactical context";
		case Result::InvalidAssignment: return "invalid actor assignment";
		case Result::InvalidPeerSet: return "invalid tactical peer set";
		case Result::PeerCapacityReached: return "tactical peer capacity reached";
		case Result::PeerReconciliationFailed: return "peer reconciliation failed";
		case Result::BaselineUnavailable: return "tactical baseline unavailable";
		case Result::ReplicationFailure: return "tactical replication failure";
		case Result::ActorBindingFailure: return "actor binding failure";
		case Result::ReceiptCapacityReached: return "receipt capacity reached";
		case Result::ReceiptRejected: return "receipt rejected";
		case Result::SequenceDiverged: return "command sequence diverged";
		case Result::ExecutionBackpressured: return "tactical execution backpressured";
		case Result::CommandCompletionDeadlineExceeded:
			return "tactical command completion deadline exceeded";
		case Result::TransportBackpressured: return "tactical transport backpressured";
		case Result::PendingReceipts: return "pending tactical receipts";
		case Result::PendingInput: return "pending tactical input";
		case Result::InputRejected: return "tactical input rejected";
		case Result::Busy: return "tactical server busy";
		case Result::InternalFailure: return "tactical server internal failure";
	}
	return "unknown tactical server result";
}

const char* ReplicationResultName(
	CoopSession::FullEngineCoopServerSessionResult result) noexcept
{
	using Result = CoopSession::FullEngineCoopServerSessionResult;
	switch (result)
	{
		case Result::Success: return "success";
		case Result::InvalidConfiguration: return "invalid configuration";
		case Result::NotActive: return "not active";
		case Result::NoWorld: return "no tactical world";
		case Result::InvalidPeer: return "invalid peer";
		case Result::PeerCapacityReached: return "peer capacity reached";
		case Result::InvalidContext: return "invalid replication context";
		case Result::StaleContext: return "stale replication context";
		case Result::InvalidAssignment: return "invalid actor assignment";
		case Result::AssignmentCapacityReached: return "assignment capacity reached";
		case Result::SequenceExhausted: return "replication sequence exhausted";
		case Result::DeltaPayloadTooLarge: return "delta payload too large";
		case Result::CodecFailure: return "replication codec failure";
		case Result::ReceiptCapacityReached: return "receipt capacity reached";
		case Result::ConflictingReceipt: return "conflicting receipt";
		case Result::UnexpectedAcknowledgement: return "unexpected acknowledgement";
		case Result::IntegrityMismatch: return "replication integrity mismatch";
		case Result::ResyncRequired: return "replication resynchronization required";
		case Result::NotFound: return "replication record not found";
		case Result::AllocationFailure: return "replication allocation failure";
		case Result::Busy: return "replication session busy";
	}
	return "unknown replication result";
}

const char* AuthorizationReasonName(
	CoopSession::TacticalIntentAuthorizationReason reason) noexcept
{
	using Reason = CoopSession::TacticalIntentAuthorizationReason;
	switch (reason)
	{
		case Reason::None: return "none";
		case Reason::NotConfigured: return "authority not configured";
		case Reason::NotAdmitted: return "peer not admitted";
		case Reason::WrongSessionEpoch: return "wrong session epoch";
		case Reason::ClaimedIdentityMismatch: return "claimed identity mismatch";
		case Reason::InvalidIntent: return "invalid tactical intent";
		case Reason::WrongGeneration: return "wrong world generation";
		case Reason::StaleRevision: return "stale world revision";
		case Reason::FutureRevision: return "future world revision";
		case Reason::StaleTurn: return "stale turn";
		case Reason::FutureTurn: return "future turn";
		case Reason::InvalidCommandId: return "invalid command id";
		case Reason::DuplicateCommand: return "duplicate command";
		case Reason::OutOfOrderCommand: return "out-of-order command";
		case Reason::SequenceExhausted: return "command sequence exhausted";
		case Reason::ActorNotOwned: return "actor not owned";
		case Reason::PeerCapacityReached: return "authority peer capacity reached";
	}
	return "unknown tactical authorization reason";
}

const char* TacticalPumpDetail(
	const CoopSession::FullEngineCoopTacticalServerPumpResult& result) noexcept
{
	if (result.replicationResult !=
		CoopSession::FullEngineCoopServerSessionResult::Success)
		return ReplicationResultName(result.replicationResult);
	if (result.authorizationReason !=
		CoopSession::TacticalIntentAuthorizationReason::None)
		return AuthorizationReasonName(result.authorizationReason);
	return "none";
}

const char* ObserverUpdateResultName(
	TacticalWorldObserverUpdateResult result) noexcept
{
	switch (result)
	{
		case TacticalWorldObserverUpdateResult::PublishedBaseline: return "baseline published";
		case TacticalWorldObserverUpdateResult::PublishedDelta: return "delta published";
		case TacticalWorldObserverUpdateResult::SourceUnavailable: return "source unavailable";
		case TacticalWorldObserverUpdateResult::SourceCapacityReached: return "source capacity reached";
		case TacticalWorldObserverUpdateResult::SourceAllocationFailure: return "source allocation failure";
		case TacticalWorldObserverUpdateResult::SourceAdapterFailure: return "source adapter failure";
		case TacticalWorldObserverUpdateResult::InvalidSnapshot: return "invalid tactical snapshot";
		case TacticalWorldObserverUpdateResult::ActorCapacityReached: return "actor capacity reached";
		case TacticalWorldObserverUpdateResult::EventCapacityReached: return "event capacity reached";
		case TacticalWorldObserverUpdateResult::AllocationFailure: return "observer allocation failure";
		case TacticalWorldObserverUpdateResult::SerialExhausted: return "observer serial exhausted";
		case TacticalWorldObserverUpdateResult::Unchanged: return "unchanged";
		case TacticalWorldObserverUpdateResult::DoorCapacityReached: return "door capacity reached";
	}
	return "unknown tactical observer result";
}

const char* AdmissionStartResultName(
	CoopSession::FullEngineCoopStartResult result) noexcept
{
	using Result = CoopSession::FullEngineCoopStartResult;
	switch (result)
	{
		case Result::Success: return "success";
		case Result::AuthorityDisabled: return "authority disabled";
		case Result::ConfigurationIncomplete: return "configuration incomplete";
		case Result::InvalidTacticalContext: return "invalid tactical context";
		case Result::SessionEpochMismatch: return "session epoch mismatch";
		case Result::AdmissionSessionInactive: return "admission session inactive";
	}
	return "unknown admission start result";
}

const char* ListenerStartResultName(
	CoopSession::FullEngineCoopAdmissionListenerStartResult result) noexcept
{
	using Result = CoopSession::FullEngineCoopAdmissionListenerStartResult;
	switch (result)
	{
		case Result::Success: return "success";
		case Result::AdmissionSessionInactive: return "admission session inactive";
		case Result::InvalidConfiguration: return "invalid listener configuration";
		case Result::TransportUnavailable: return "listener transport unavailable";
		case Result::TransportStartFailed: return "listener transport start failed";
		case Result::LifecycleBusy: return "listener lifecycle busy";
	}
	return "unknown listener start result";
}

const char* WorldParticipantResultName(
	CoopSession::CoopWorldParticipantPolicyResult result) noexcept
{
	using Result = CoopSession::CoopWorldParticipantPolicyResult;
	switch (result)
	{
		case Result::Unchanged: return "unchanged";
		case Result::Published: return "published";
		case Result::DeferredUntilFreshBaseline: return "deferred until fresh baseline";
		case Result::InvalidCurrentSet: return "invalid current participant set";
		case Result::InvalidReadySet: return "invalid ready participant set";
		case Result::CapacityReached: return "participant capacity reached";
	}
	return "unknown world participant result";
}

const char* ActorAssignmentResultName(
	CoopSession::CoopActorAssignmentPolicyResult result) noexcept
{
	using Result = CoopSession::CoopActorAssignmentPolicyResult;
	switch (result)
	{
		case Result::Success: return "success";
		case Result::InvalidPeerSet: return "invalid assignment peer set";
		case Result::InvalidActorSet: return "invalid controllable actor set";
		case Result::CapacityReached: return "actor assignment capacity reached";
	}
	return "unknown actor assignment result";
}

enum class StarterMissionState : std::uint8_t
{
	Unprepared,
	WaitingForCampaignReadyPeer,
	WaitingForEstablishedCampaignReadyPeer,
	// A resumed checkpoint holds a battle: the loaded world is adopted as is
	// once a peer is campaign-ready (no sector entry, arrival or turn start).
	WaitingForRestoredBattlePeer,
	WaitingForControllableActor,
	Playable,
	// The encounter is won and the sector stays loaded for peaceful play
	// (movement, loot, first aid) until a player explicitly returns to the map.
	PeacefulTactical,
	ReturningToStrategic,
	WaitingForStrategicCheckpoint,
	StrategicIdle
};

bool HasTemporarySchedules() noexcept
{
	for (const SCHEDULENODE* schedule = gpScheduleList;
		schedule != nullptr; schedule = schedule->next)
	{
		if ((schedule->usFlags & SCHEDULE_FLAGS_TEMPORARY) != 0) return true;
	}
	return false;
}

DedicatedCoopPostCombatReturnEvidence CapturePostCombatReturnEvidence(
	bool missionPlayable,
	bool hostileWorldArmed) noexcept
{
	DedicatedCoopPostCombatReturnEvidence evidence;
	evidence.missionPlayable = missionPlayable;
	evidence.hostileWorldArmed = hostileWorldArmed;
	evidence.worldLoaded = IsJa2TacticalWorldLoaded();
	evidence.gameScreen = GetCurrentScreen() == GAME_SCREEN;
	evidence.validWorldSector = gWorldSectorX >= 1 && gWorldSectorX <= 16 &&
		gWorldSectorY >= 1 && gWorldSectorY <= 16 && gbWorldSectorZ >= 0 &&
		gbWorldSectorZ <= 3;
	evidence.lastBattleWon = gTacticalStatus.fLastBattleWon != FALSE;
	evidence.enemyInSector = gTacticalStatus.fEnemyInSector != FALSE;
	evidence.enemiesRemaining = NumEnemyInSector() != 0;
	evidence.combatActive = IsJa2TacticalCombatActive();
	evidence.tacticalActionsPending =
		GetJa2PendingTacticalCombatActions() != 0;
	evidence.interruptPending =
		CaptureJa2TacticalInterruptState().pending != 0;
	evidence.bulletsPending = guiNumBullets != 0;
	evidence.explosionsPending = gfExplosionQueueActive != FALSE ||
		gubElementsOnExplosionQueue != 0;
	evidence.dialogueActive = DialogueActive() != FALSE;
	evidence.dialogueQueued = !DialogueQueueIsEmpty();
	evidence.triggerTimerPending = gfWaitingForTriggerTimer != FALSE;
	evidence.autoResolveActive = IsAutoResolveActive() != FALSE;
	evidence.autoResolvePending = gfAutomaticallyStartAutoResolve != FALSE;
	evidence.meanwhileActive = gfInMeanwhile != FALSE;
	evidence.meanwhilePending = gfMeanwhileTryingToStart != FALSE;
	evidence.tacticalTraversal = gfTacticalTraversal != FALSE;
	evidence.autoBandageActive =
		gTacticalStatus.fAutoBandageMode != FALSE ||
		gTacticalStatus.fAutoBandagePending != FALSE;
	evidence.boxingActive = gTacticalStatus.bBoxingState != NOT_BOXING;
	evidence.saveLoadActive =
		(gTacticalStatus.uiFlags & LOADING_SAVED_GAME) != 0;
	evidence.uiTransitionPending = guiPendingOverrideEvent != I_DO_NOTHING ||
		gfEnteringMapScreen != FALSE;
	evidence.customTimerPending = gpCustomizableTimerCallback != nullptr;
	evidence.temporarySchedulePending = HasTemporarySchedules();
	return evidence;
}

// A battle against nothing but bloodcats, such as an ambush on the road. They count
// as neutral until one of them sees somebody (MakeBloodcatsHostile), so the
// enemies' count misses them. The tame ones of a civilian faction never attack.
bool OnlyBloodcatsToBeat() noexcept
{
	return NumEnemyInSector() == 0 && HostileBloodcatsPresent() != FALSE && (gbWorldSectorZ > 0 ||
		gBloodcatPlacements[SECTOR(gWorldSectorX, gWorldSectorY)][0].PlacementType != BLOODCAT_PLACEMENT_STATIC);
}

DedicatedCheckpointEligibilitySnapshot CollectCheckpointEligibility(
	GameContext& context,
	bool networkDrained,
	bool tacticalCommandsDrained,
	bool tacticalNetworkDrained,
	bool savesArrivals = false) noexcept
{
	DedicatedCheckpointEligibilitySnapshot snapshot;
	const bool arrivalHolds = DedicatedCoopArrivalDecisionPending() && !(savesArrivals && DedicatedCoopArrivalsSavable());
	snapshot.resumeMode = DedicatedCheckpointResumeMode::Cold;
	const TacticalCommandInboxSummary commandSummary =
		GetJa2TacticalCommandService().summary();
	const Ja2TacticalCommandHostDiagnostics commandDiagnostics =
		GetJa2TacticalCommandHostDiagnostics();
	snapshot.commandQueue = tacticalCommandsDrained &&
		commandSummary.pending == 0 &&
		commandDiagnostics.pendingReceipts == 0 &&
		commandDiagnostics.pendingDeferredCancellations == 0 &&
		commandDiagnostics.trackedCommands == 0
		? DedicatedCheckpointDrainState::Drained
		: DedicatedCheckpointDrainState::Pending;
	snapshot.networkQueue = networkDrained && tacticalNetworkDrained
		? DedicatedCheckpointDrainState::Drained
		: DedicatedCheckpointDrainState::Pending;
	snapshot.packageQueue = context.runtimeMessages().queued() == 0
		? DedicatedCheckpointDrainState::Drained
		: DedicatedCheckpointDrainState::Pending;
	snapshot.dialogueQueue =
		DialogueQueueIsEmpty() && !gfWaitingForTriggerTimer && !arrivalHolds && !DedicatedCoopSurrenderPending() && !DedicatedCoopBattleNoticePending() && !DedicatedCoopMeanwhilePending() && !DedicatedCoopAttackPending() &&
		!DedicatedCoopNpcQuestionPending() && !DedicatedCoopVehicleQuestion().number
		? DedicatedCheckpointDrainState::Drained
		: DedicatedCheckpointDrainState::Pending;

	const FrameDriverBoundaryStateCaptureResult frame =
		context.frameDriver().captureBoundaryState();
	snapshot.simulation = frame
		? DedicatedCheckpointRunState::Paused
		: DedicatedCheckpointRunState::Running;
	snapshot.frameBoundary = frame
		? DedicatedCheckpointFrameBoundary::Committed
		: DedicatedCheckpointFrameBoundary::InProgress;

	snapshot.tacticalWorldLoaded = IsJa2TacticalWorldLoaded();
	// The vector/counter retain allocation capacity after sector unload.  Only
	// fExists entries are live serializer state; counting backing storage would
	// permanently disable checkpoints after the first tactical sector.
	snapshot.worldItemsLoaded = GetNumUsedWorldItems() != 0;
	snapshot.combatActive = IsJa2TacticalCombatActive();
	snapshot.autoResolveActive = IsAutoResolveActive() != FALSE;
	snapshot.meanwhileActive = gfInMeanwhile != FALSE ||
		gfMeanwhileTryingToStart != FALSE;
	snapshot.projectileActive = guiNumBullets != 0;
	snapshot.explosionActive = gfExplosionQueueActive != FALSE;
	snapshot.dialogueActive = DialogueActive() != FALSE;
	snapshot.realtimeAiActive = IsJa2TacticalWorldLoaded() &&
		!IsJa2TacticalTurnBased();
	snapshot.customizableCallbackPending =
		gpCustomizableTimerCallback != nullptr;
	snapshot.reinforcementTurnCounter = guiTurnCnt;
	snapshot.enemyReinforcementTurn = guiReinforceTurn;
	snapshot.enemyReinforcementsArrived = guiArrived;
	snapshot.militiaReinforcementTurn = guiMilitiaReinforceTurn;
	snapshot.militiaReinforcementsArrived = guiMilitiaArrived;
	snapshot.temporarySchedulesPresent = HasTemporarySchedules();
	snapshot.miniEventsEnabled =
		gGameExternalOptions.fMiniEventsEnabled != FALSE;
	snapshot.unrestrictedLuaRandomnessEnabled =
		!DedicatedCoopLuaRandomPolicyActive();
	snapshot.nativeModalOpen = PauseStateLocked() != FALSE ||
		gfInMsgBox != FALSE || fShowUpdateBox != FALSE;
	return snapshot;
}

DedicatedCampaignRuntimeFingerprint CampaignFingerprint(
	const RuntimeCompatibilityFingerprint& fingerprint) noexcept
{
	return DedicatedCampaignRuntimeFingerprint{
		fingerprint.schema, fingerprint.high, fingerprint.low};
}

CoopSession::RuntimeCompatibilityFingerprint AdmissionFingerprint(
	const RuntimeCompatibilityFingerprint& fingerprint) noexcept
{
	return CoopAdmissionFingerprint(fingerprint, czVersionString, sizeof(czVersionString));
}

class DedicatedCampaignSyncCheckpointSource final :
	public CoopSession::FullEngineCoopCampaignCheckpointSource
{
public:
	DedicatedCampaignSyncCheckpointSource(
		DedicatedCampaignCheckpointReader&& reader,
		std::uint64_t campaignSeed,
		const CoopSession::CoopCampaignIdentitySha256& campaignIdentity) noexcept
		: reader_(std::move(reader)),
		  campaignSeed_(campaignSeed),
		  campaignIdentity_(campaignIdentity)
	{
	}

	bool metadata(
		CoopSession::FullEngineCoopCampaignCheckpointMetadata& output) const
		noexcept override
	{
		if (!reader_.isOpen()) return false;
		CoopSession::FullEngineCoopCampaignCheckpointMetadata captured;
		captured.campaignSeed = campaignSeed_;
		captured.campaignIdentitySha256 = campaignIdentity_;
		captured.checkpointGeneration = reader_.generation();
		captured.totalSize = reader_.size();
		captured.checkpointSha256 = reader_.checkpointSha256();
		captured.worldMinutes = reader_.worldMinutes();
		output = captured;
		return true;
	}

	CoopSession::FullEngineCoopCampaignCheckpointReadResult readExact(
		const CoopSession::CoopCampaignCheckpointSha256& expectedCheckpointSha256,
		std::uint64_t offset,
		std::uint8_t* output,
		std::size_t size) noexcept override
	{
		if (!reader_.isOpen() ||
			expectedCheckpointSha256 != reader_.checkpointSha256())
			return CoopSession::
				FullEngineCoopCampaignCheckpointReadResult::DescriptorMismatch;
		return reader_.readExact(offset, output, size)
			? CoopSession::FullEngineCoopCampaignCheckpointReadResult::Success
			: CoopSession::FullEngineCoopCampaignCheckpointReadResult::Unavailable;
	}

private:
	// The native reader pins one already-hashed immutable file identity. A new
	// checkpoint is represented by a new wrapper instance, never by mutation.
	DedicatedCampaignCheckpointReader reader_;
	std::uint64_t campaignSeed_ = 0;
	CoopSession::CoopCampaignIdentitySha256 campaignIdentity_{};
};

class CampaignSyncListenerWireSink final :
	public CoopSession::FullEngineCoopCampaignSyncWireSink
{
public:
	explicit CampaignSyncListenerWireSink(
		CoopSession::FullEngineCoopAdmissionListener& listener) noexcept
		: listener_(listener)
	{
	}

	bool send(const CoopSession::PeerIdentity& peer,
		const CoopSession::TransportPeer& transport,
		CoopSession::FullEngineCoopCampaignSyncOutboundKind,
		const char* messageName,
		const std::uint8_t* bytes,
		std::size_t size) noexcept override
	{
		CoopSession::TransportPeer current;
		return listener_.authenticatedTransportForPeer(peer, current) &&
			current == transport &&
			listener_.sendToPeer(peer, messageName, bytes, size);
	}

private:
	CoopSession::FullEngineCoopAdmissionListener& listener_;
};

class TacticalReceiptRouter final : public DedicatedCoopTacticalReceiptSink
{
public:
	bool publish(const CoopSession::CoopTacticalIntentReceipt& receipt)
		noexcept override
	{
		return server_ != nullptr && server_->recordReceipt(receipt) ==
			CoopSession::FullEngineCoopTacticalServerResult::Success;
	}

	void bind(CoopSession::FullEngineCoopTacticalServer& server) noexcept
	{
		server_ = &server;
	}
	void unbind() noexcept { server_ = nullptr; }

private:
	CoopSession::FullEngineCoopTacticalServer* server_ = nullptr;
};

// Declaration order is the lifetime contract: both servers are destroyed
// before their source/sink/listener dependencies, while the tactical host and
// its receipt router outlive every possible terminal result publication.
struct TacticalComposition
{
	TacticalComposition(GameContext& context,
		CoopSession::OsAdmissionTokenSource& tokens,
		std::string campaignPackageId)
		: live(context),
		  host(live, GetJa2TacticalCommandService(), router,
			  std::move(campaignPackageId)),
		  ingress(tokens, host),
		  listener(ingress),
		  campaignWire(listener),
		  server(ingress, listener)
	{
		router.bind(server);
	}

	TacticalReceiptRouter router;
	DedicatedCoopTacticalJa2LiveState live;
	DedicatedCoopTacticalHost host;
	CoopSession::FullEngineCoopIngress ingress;
	CoopSession::FullEngineCoopAdmissionListener listener;
	CampaignSyncListenerWireSink campaignWire;
	std::unique_ptr<DedicatedCampaignSyncCheckpointSource> campaignSource;
	std::unique_ptr<CoopSession::FullEngineCoopCampaignSyncServer> campaignSync;
	CoopSession::FullEngineCoopTacticalServer server;
};
}

struct DedicatedCoopRuntime::Impl
{
	bool captureCampaignSource(
		std::unique_ptr<DedicatedCampaignSyncCheckpointSource>& output) noexcept
	{
		DedicatedCampaignCheckpointReader reader;
		if (!boot.openActiveCheckpointReader(reader)) return false;
		std::unique_ptr<DedicatedCampaignSyncCheckpointSource> captured(
			new (std::nothrow) DedicatedCampaignSyncCheckpointSource(
				std::move(reader), boot.campaignSeed(), campaignIdentity));
		if (!captured) return false;
		output = std::move(captured);
		return true;
	}

	bool startCampaignSync() noexcept
	{
		if (tactical == nullptr || !admissionConfigured || sessionEpoch == 0 ||
			tactical->campaignSync != nullptr)
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed,
				"campaign-sync.start", "runtime prerequisites are invalid");
			return false;
		}
		std::unique_ptr<DedicatedCampaignSyncCheckpointSource> source;
		if (!captureCampaignSource(source))
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed,
				"campaign-sync.source", "active checkpoint reader unavailable");
			return false;
		}
		std::unique_ptr<CoopSession::FullEngineCoopCampaignSyncServer> server(
			new (std::nothrow) CoopSession::FullEngineCoopCampaignSyncServer(
				*source, tactical->campaignWire));
		if (!server)
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed,
				"campaign-sync.allocate", "campaign synchronizer allocation failed");
			return false;
		}
		const CoopSession::FullEngineCoopCampaignSyncServerResult begun =
			server->beginSession(sessionEpoch);
		if (begun !=
			CoopSession::FullEngineCoopCampaignSyncServerResult::Success)
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed,
				"campaign-sync.begin", CampaignSyncServerResultName(begun));
			return false;
		}
		tactical->campaignSource = std::move(source);
		tactical->campaignSync = std::move(server);
		return true;
	}

	bool endCampaignSync() noexcept
	{
		if (tactical == nullptr) return true;
		bool ended = true;
		if (tactical->campaignSync != nullptr &&
			tactical->campaignSync->active())
		{
			lastCampaignSyncResult = tactical->campaignSync->endSession();
			ended = lastCampaignSyncResult == CoopSession::
				FullEngineCoopCampaignSyncServerResult::Success;
		}
		tactical->campaignSync.reset();
		tactical->campaignSource.reset();
		return ended;
	}

	bool supersedeCampaignCheckpoint() noexcept
	{
		if (tactical == nullptr || tactical->campaignSync == nullptr) return true;
		std::unique_ptr<DedicatedCampaignSyncCheckpointSource> source;
		if (!captureCampaignSource(source))
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed,
				"campaign-sync.supersede-source",
				"new checkpoint reader unavailable");
			return false;
		}
		const CoopSession::FullEngineCoopCampaignSyncServerResult superseded =
			tactical->campaignSync->supersedeCheckpoint(*source);
		if (superseded !=
			CoopSession::FullEngineCoopCampaignSyncServerResult::Success)
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed,
				"campaign-sync.supersede",
				CampaignSyncServerResultName(superseded));
			return false;
		}
		// supersedeCheckpoint has atomically redirected the server before the old
		// immutable reader is released.
		tactical->campaignSource = std::move(source);
		return true;
	}

	bool reconcileCampaignPeersAndGateTactical() noexcept
	{
		if (tactical == nullptr || tactical->campaignSync == nullptr ||
			!tactical->campaignSync->active())
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed,
				"campaign-sync.reconcile", "campaign synchronizer is not active");
			return false;
		}
		std::array<CoopSession::FullEngineCoopAuthenticatedPeer,
			CoopSession::MaximumAuthorityPeers> authenticated{};
		const std::size_t count =
			tactical->listener.authenticatedPeers(authenticated);
		std::array<CoopSession::FullEngineCoopCampaignSyncAuthenticatedPeer,
			CoopSession::MaximumFullEngineCoopCampaignSyncPeers> campaignPeers{};
		for (std::size_t index = 0; index < count; ++index)
		{
			campaignPeers[index].peerIdentity =
				authenticated[index].peerIdentity;
			campaignPeers[index].transport = authenticated[index].transport;
		}
		const CoopSession::FullEngineCoopCampaignSyncServerResult reconciled =
			tactical->campaignSync->reconcilePeers(
				count == 0 ? nullptr : campaignPeers.data(), count);
		if (reconciled !=
			CoopSession::FullEngineCoopCampaignSyncServerResult::Success)
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed,
				"campaign-sync.reconcile",
				CampaignSyncServerResultName(reconciled));
			return false;
		}

		// Capture readiness before consuming this poll's campaign FIFO. A client
		// cannot make a previously queued tactical frame eligible merely by placing
		// Result::Committed later in the same transport poll; promotion occurs on
		// the next committed-frame pump.
		std::array<CoopSession::PeerIdentity,
			CoopSession::MaximumFullEngineCoopCampaignSyncPeers> ready{};
		std::size_t readyCount =
			tactical->campaignSync->readyPeers(ready);
		if (tactical->server.drainState().inboundMessages != 0)
		{
			// Preserve removals immediately, but do not promote a newly committed
			// peer across tactical bytes queued before that commit. This remains
			// fail-closed even when the execution sink is backpressured and cannot
			// yet let the tactical coordinator retire an ineligible head intent.
			std::array<CoopSession::PeerIdentity,
				CoopSession::MaximumCoopTacticalSessionPeers> previouslyReady{};
			const std::size_t previousCount =
				tactical->server.campaignReadyPeers(previouslyReady);
			std::size_t retainedCount = 0;
			for (std::size_t index = 0; index < readyCount; ++index)
			{
				if (std::find(previouslyReady.begin(),
						previouslyReady.begin() + previousCount, ready[index]) ==
					previouslyReady.begin() + previousCount)
					continue;
				ready[retainedCount++] = ready[index];
			}
			for (std::size_t index = retainedCount; index < ready.size(); ++index)
				ready[index] = CoopSession::PeerIdentity{};
			readyCount = retainedCount;
		}
		const CoopSession::FullEngineCoopTacticalServerResult gated =
			tactical->server.setCampaignReadyPeers(
				readyCount == 0 ? nullptr : ready.data(), readyCount);
		if (gated != CoopSession::FullEngineCoopTacticalServerResult::Success)
		{
			fail(DedicatedCoopRuntimeError::TacticalSessionFailed,
				"tactical.campaign-ready", TacticalServerResultName(gated));
			return false;
		}
		return true;
	}

	bool publishCampaignStatus() noexcept
	{
		static_assert(CoopSession::MaximumCampaignStatusReadyPeers == CoopSession::MaximumAuthorityPeers);
		// Read only at this committed main-thread boundary. No clock/event/GUI
		// mutation and no tactical ownership is inferred from time leadership.
		std::array<CoopSession::PeerIdentity, CoopSession::MaximumAuthorityPeers> ready{};
		const std::size_t count = tactical->server.campaignReadyPeers(ready);
		CoopSession::CoopCampaignStatus captured;
		captured.worldSeconds = GetWorldTotalSeconds();
		if (giTimeCompressMode < -1 || giTimeCompressMode > 5)
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed,
				"campaign.status", "invalid native compression mode");
			return false;
		}
		captured.compressionMode = static_cast<std::int8_t>(giTimeCompressMode);
		captured.gamePaused = GamePaused() != FALSE;
		captured.pauseLocked = PauseStateLocked() != FALSE;
		captured.compressionActive = IsTimeBeingCompressed() != FALSE;
		captured.timeInterrupted = gfTimeInterrupt != FALSE;
		captured.phase = starterMission == StarterMissionState::StrategicIdle
			? CoopSession::CoopCampaignPhase::Strategic
			: (starterMission == StarterMissionState::Playable ||
			   starterMission == StarterMissionState::PeacefulTactical)
				? CoopSession::CoopCampaignPhase::Tactical
				: (worldDraining || starterMission == StarterMissionState::ReturningToStrategic ||
				   starterMission == StarterMissionState::WaitingForStrategicCheckpoint)
					? CoopSession::CoopCampaignPhase::Transition : CoopSession::CoopCampaignPhase::Starting;
		if (captured.phase == CoopSession::CoopCampaignPhase::Strategic)
			captured.contractsDue = CountDedicatedCoopExpiredContracts();
		// Stock's facts and quests survive saves and restarts.
		captured.campaignComplete = DedicatedCoopCampaignWon();
		if (const auto* offer = surrenderDecision.pending()) captured.surrenderOffer = offer->id;
		const bool sceneFirst = DedicatedCoopMeanwhileComesFirst();
		if (const auto* notice = battleNotice.pending(); notice && !(meanwhile.pending() && IsDedicatedCoopMapNotice(notice->kind)))
		{
			if (battleNotice.acknowledged()) captured.phase = CoopSession::CoopCampaignPhase::Transition;
			else captured.battleNotice = {notice->id, static_cast<CoopSession::CoopCampaignBattleNoticeKind>(notice->kind),
				static_cast<std::uint8_t>(notice->sector.x), static_cast<std::uint8_t>(notice->sector.y), static_cast<std::uint8_t>(notice->sector.z), notice->sectorControlLost,
				notice->militiaLost, notice->enemiesKilled};
		}
		if (const auto* notice = meanwhile.pending())
		{
			static_assert(NUM_MEANWHILES == 17 && END_OF_PLAYERS_FIRST_BATTLE == 0 && BALIME_LIBERATED == 16,
				"review the native Meanwhile to co-op scene mapping");
			if (meanwhile.acknowledged()) captured.phase = CoopSession::CoopCampaignPhase::Transition;
			else captured.meanwhile = {notice->id, static_cast<CoopSession::CoopCampaignMeanwhileScene>(notice->scene + 1)};
		}
		// A secured sector is a decision of the Tactical phase only. A skipped
		// scene or a closed battle notice turns the phase to Transition above
		// while the won sector is still loaded; the token comes back with the
		// Tactical phase once the skip is done.
		if (starterMission == StarterMissionState::PeacefulTactical &&
			captured.phase == CoopSession::CoopCampaignPhase::Tactical)
			captured.securedSector = securedSector;
		captured.autoBandage = captured.securedSector != 0 && autoBandageRunning && gTacticalStatus.fAutoBandageMode;
		// The player's pause (S5c) belongs to the paused map: leaving the map
		// or any resume ends it.
		if (captured.phase != CoopSession::CoopCampaignPhase::Strategic || !captured.gamePaused || captured.compressionActive)
			playerPaused = false;
		captured.playerPaused = playerPaused;
		// A leader who has sent nothing for a minute on the map may lose the time
		// controls to another ready player.
		const auto& led = campaignStatusLedger.value();
		const bool leads = captured.phase == CoopSession::CoopCampaignPhase::Strategic && count >= 2 &&
			std::find(ready.begin(), ready.begin() + count, led.timeLeader) != ready.begin() + count;
		timeLeaderWatch.observe(leads ? led.leadershipRevision : 0, timeLeaderRequests, Clock::now());
		captured.timeLeaderIdle = timeLeaderWatch.idle(Clock::now());
		captured.interruptUnanswered = captured.phase == CoopSession::CoopCampaignPhase::Tactical &&
			interruptWatch.idle(Clock::now());
		captured.npcQuestion = captured.phase == CoopSession::CoopCampaignPhase::Tactical && DedicatedCoopNpcQuestionPending();
		const bool arrivalCaptured = sceneFirst || arrivalDecisions.captureObservation(captured.arrival);
		if (!arrivalCaptured || !campaignStatusLedger.observe(captured, ready.data(), count))
		{
			// Which rule the observation broke is only seen in its fields.
			const auto& last = campaignStatusLedger.value();
			std::printf("[dedicated] campaign observation refused: arrival-capture=%d phase=%u paused=%d locked=%d "
				"compression=%d/%d interrupted=%d player-paused=%d surrender=%llu notice=%llu/%u/%u,%u,%u/%d "
				"meanwhile=%llu/%u arrival=%llu secured=%u bandage=%d seconds=%u last-seconds=%u last-notice=%llu "
				"last-phase=%u\n",
				int(arrivalCaptured), unsigned(captured.phase), int(captured.gamePaused), int(captured.pauseLocked),
				int(captured.compressionActive), int(captured.compressionMode), int(captured.timeInterrupted),
				int(captured.playerPaused), static_cast<unsigned long long>(captured.surrenderOffer),
				static_cast<unsigned long long>(captured.battleNotice.id), unsigned(captured.battleNotice.kind),
				unsigned(captured.battleNotice.x), unsigned(captured.battleNotice.y), unsigned(captured.battleNotice.z),
				int(captured.battleNotice.sectorControlLost), static_cast<unsigned long long>(captured.meanwhile.id),
				unsigned(captured.meanwhile.scene), static_cast<unsigned long long>(captured.arrival.decision),
				unsigned(captured.securedSector), int(captured.autoBandage), unsigned(captured.worldSeconds),
				unsigned(last.worldSeconds), static_cast<unsigned long long>(last.battleNotice.id), unsigned(last.phase));
			std::fflush(stdout);
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed,
				"campaign.status", "invalid or regressing campaign observation",
				arrivalCaptured ? "the status broke a rule; see the refused observation" : "arrival decision capture");
			return false;
		}
		CoopSession::CoopCampaignStatusBytes bytes;
		if (!CoopSession::EncodeCoopCampaignStatus(campaignStatusLedger.value(), bytes))
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed,
				"campaign.status", "campaign observation encoding failed");
			return false;
		}
		for (auto& delivery : campaignStatusDeliveries)
			if (std::find(ready.begin(), ready.begin() + count, delivery.peer) == ready.begin() + count)
				delivery = {};
		for (std::size_t index = 0; index < count; ++index)
		{
			CoopSession::TransportPeer transport;
			if (!tactical->listener.authenticatedTransportForPeer(ready[index], transport)) continue;
			auto found = std::find_if(campaignStatusDeliveries.begin(), campaignStatusDeliveries.end(),
				[&](const CampaignStatusDelivery& delivery) { return delivery.peer == ready[index]; });
			if (found == campaignStatusDeliveries.end())
				found = std::find_if(campaignStatusDeliveries.begin(), campaignStatusDeliveries.end(),
					[](const CampaignStatusDelivery& delivery) { return CoopSession::IsZero(delivery.peer); });
			if (found == campaignStatusDeliveries.end())
			{
				fail(DedicatedCoopRuntimeError::CampaignSyncFailed,
					"campaign.status", "campaign delivery capacity exhausted");
				return false;
			}
			if (found->peer == ready[index] && found->transport == transport &&
				found->revision == campaignStatusLedger.value().revision) continue;
			// The tiny full replacement coalesces under backpressure. Failed sends
			// never advance a delivery cursor; a new transport must receive it anew.
			if (tactical->listener.sendToPeer(ready[index], CoopSession::CoopCampaignStatusMessageName,
				bytes.data(), bytes.size()))
				*found = {ready[index], transport, campaignStatusLedger.value().revision};
		}
		return true;
	}

	bool publishCampaignGroups() noexcept
	{
		CoopSession::CoopCampaignGroups captured;
		const char* diagnostic = nullptr;
		if (!worldDraining && (starterMission == StarterMissionState::Playable ||
			starterMission == StarterMissionState::PeacefulTactical || starterMission == StarterMissionState::StrategicIdle))
			diagnostic = CaptureDedicatedCoopCampaignGroups(captured);
		if (diagnostic)
		{
			// Read-only group observation must not crash the campaign or show a
			// truncated roster. Log once per changed fault and publish unavailable.
			captured = {};
			if (!lastCampaignGroupsDiagnostic || std::strcmp(lastCampaignGroupsDiagnostic, diagnostic) != 0)
				std::fprintf(stderr, "[dedicated] campaign groups unavailable: %s\n", diagnostic);
		}
		lastCampaignGroupsDiagnostic = diagnostic;
		if (!campaignGroupsLedger.observe(captured))
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "campaign.groups", "invalid campaign group observation");
			return false;
		}
		std::array<CoopSession::PeerIdentity, CoopSession::MaximumAuthorityPeers> ready{};
		const std::size_t count = tactical->server.campaignReadyPeers(ready);
		for (auto& delivery : campaignGroupsDeliveries)
			if (std::find(ready.begin(), ready.begin() + count, delivery.peer) == ready.begin() + count) delivery = {};
		CoopSession::CoopCampaignGroupsBytes bytes;
		std::size_t size = 0;
		if (!CoopSession::EncodeCoopCampaignGroups(campaignGroupsLedger.value(), bytes, size))
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "campaign.groups", "group observation encoding failed");
			return false;
		}
		for (std::size_t index = 0; index < count; ++index)
		{
			CoopSession::TransportPeer transport;
			if (!tactical->listener.authenticatedTransportForPeer(ready[index], transport)) continue;
			auto found = std::find_if(campaignGroupsDeliveries.begin(), campaignGroupsDeliveries.end(),
				[&](const CampaignStatusDelivery& delivery) { return delivery.peer == ready[index]; });
			if (found == campaignGroupsDeliveries.end())
				found = std::find_if(campaignGroupsDeliveries.begin(), campaignGroupsDeliveries.end(),
					[](const CampaignStatusDelivery& delivery) { return CoopSession::IsZero(delivery.peer); });
			if (found == campaignGroupsDeliveries.end())
			{
				fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "campaign.groups", "group delivery capacity exhausted");
				return false;
			}
			if (found->peer == ready[index] && found->transport == transport && found->revision == campaignGroupsLedger.value().revision) continue;
			// Latest full replacement coalesces under backpressure. A reconnect
			// gets a fresh copy even if no group moved since its previous transport.
			if (tactical->listener.sendToPeer(ready[index], CoopSession::CoopCampaignGroupsMessageName, bytes.data(), size))
				*found = {ready[index], transport, campaignGroupsLedger.value().revision};
		}
		return true;
	}

	template<class DeliveryList>
	bool queueCampaignEconomicObservation(const char* message, const std::uint8_t* bytes,
		std::size_t size, std::uint64_t revision, DeliveryList& deliveries,
		const DeliveryList* prerequisite = nullptr, std::uint64_t prerequisiteRevision = 0) noexcept
	{
		std::array<CoopSession::PeerIdentity, CoopSession::MaximumAuthorityPeers> ready{};
		const auto count = tactical->server.campaignReadyPeers(ready);
		for (auto& delivery : deliveries)
			if (std::find(ready.begin(), ready.begin() + count, delivery.peer) == ready.begin() + count) delivery = {};
		for (std::size_t i = 0; i < count; ++i)
		{
			CoopSession::TransportPeer transport;
			if (!tactical->listener.authenticatedTransportForPeer(ready[i], transport)) continue;
			if (prerequisite && !std::any_of(prerequisite->begin(), prerequisite->end(), [&](const auto& sent) {
				return sent.peer == ready[i] && sent.transport == transport && sent.revision == prerequisiteRevision;
			})) continue;
			auto found = std::find_if(deliveries.begin(), deliveries.end(), [&](const auto& sent) { return sent.peer == ready[i]; });
			if (found == deliveries.end()) found = std::find_if(deliveries.begin(), deliveries.end(),
				[](const auto& sent) { return CoopSession::IsZero(sent.peer); });
			if (found == deliveries.end())
			{
				fail(DedicatedCoopRuntimeError::CampaignSyncFailed, message, "economic delivery capacity exhausted");
				return false;
			}
			if (found->peer == ready[i] && found->transport == transport && found->revision == revision) continue;
			if (tactical->listener.sendToPeer(ready[i], message, bytes, size)) *found = {ready[i], transport, revision};
		}
		return true;
	}

	bool publishCampaignEconomyAndQuotes() noexcept
	{
		CoopSession::CoopCampaignEconomy economy;
		const char* diagnostic = nullptr;
		if (!worldDraining && (starterMission == StarterMissionState::Playable ||
			starterMission == StarterMissionState::PeacefulTactical || starterMission == StarterMissionState::StrategicIdle))
			diagnostic = CaptureDedicatedCoopCampaignEconomy(economy);
		if (diagnostic)
		{
			economy = {};
			if (!lastCampaignEconomyDiagnostic || std::strcmp(lastCampaignEconomyDiagnostic, diagnostic) != 0)
				std::fprintf(stderr, "[dedicated] campaign economy unavailable: %s\n", diagnostic);
		}
		lastCampaignEconomyDiagnostic = diagnostic;
		if (!campaignEconomyLedger.observe(economy))
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "campaign.economy", "invalid native economy observation");
			return false;
		}
		CoopSession::CoopCampaignAimQuotes quotes;
		diagnostic = nullptr;
		if (campaignEconomyLedger.value().available && worldlessStrategicTimeControl() && !campaignStatusLedger.value().arrival.decision)
			diagnostic = CaptureDedicatedCoopCampaignAimQuotes(campaignEconomyLedger.value(), quotes);
		if (diagnostic)
		{
			quotes = {};
			if (!lastCampaignQuotesDiagnostic || std::strcmp(lastCampaignQuotesDiagnostic, diagnostic) != 0)
				std::fprintf(stderr, "[dedicated] AIM quotes unavailable: %s\n", diagnostic);
		}
		lastCampaignQuotesDiagnostic = diagnostic;
		quotes.economyRevision = campaignEconomyLedger.value().revision;
		if (!campaignQuotesLedger.observe(quotes))
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "campaign.aim.quotes", "invalid native AIM quote observation");
			return false;
		}
		CoopSession::CoopCampaignEconomyBytes economyBytes;
		CoopSession::CoopCampaignAimQuotesBytes quoteBytes;
		std::size_t economySize = 0, quoteSize = 0;
		if (!CoopSession::EncodeCoopCampaignEconomy(campaignEconomyLedger.value(), economyBytes, economySize) ||
			!CoopSession::EncodeCoopCampaignAimQuotes(campaignQuotesLedger.value(), quoteBytes, quoteSize))
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "campaign.economy", "economic observation encoding failed");
			return false;
		}
		// Quotes bind to an exact economy. Backpressure must never queue them
		// ahead of the balance/roster replacement they reference.
		return queueCampaignEconomicObservation(CoopSession::CoopCampaignEconomyMessageName,
			economyBytes.data(), economySize, campaignEconomyLedger.value().revision, campaignEconomyDeliveries) &&
			queueCampaignEconomicObservation(CoopSession::CoopCampaignAimQuotesMessageName,
				quoteBytes.data(), quoteSize, campaignQuotesLedger.value().revision, campaignQuotesDeliveries,
				&campaignEconomyDeliveries, campaignEconomyLedger.value().revision);
	}

	// The native talk panel, replicated read-only to every campaign-ready peer.
	// A runtime-scoped id is assigned each time the panel opens.
	bool publishConversation() noexcept
	{
		const bool open = DedicatedCoopTalkPanelOpen();
		// The panel of another pair in the same place is a panel of its own.
		const std::uint32_t parties = open ? DedicatedCoopTalkPanelParties() : 0;
		const bool opened = open && (!talkPanelWasOpen || parties != talkPanelParties);
		if (opened)
		{
			if (lastConversation == UINT32_MAX)
			{
				fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "conversation", "conversation identities exhausted");
				return false;
			}
			conversation = ++lastConversation;
			conversationInitiator = {};
		}
		talkPanelParties = parties;
		if (!open) { conversation = 0; conversationInitiator = {}; }
		// The initiator left: the panel is for whoever commands its merc, who
		// is lent out after OfflineLendGrace.
		if (!CoopSession::IsZero(conversationInitiator))
		{
			CoopSession::FullEngineCoopTacticalPeerCommandState state;
			if (tactical == nullptr || !tactical->server.peerCommandState(conversationInitiator, state) || !state.connected)
				conversationInitiator = {};
		}
		talkPanelWasOpen = open;
		CoopSession::CoopConversation captured;
		if (!open || !CaptureDedicatedCoopConversation(conversation, conversationInitiator, captured)) captured = {};
		// Stock closes the panel before the person's question opens.
		if (const auto* question = DedicatedCoopNpcQuestion()) captured = *question;
		// Nobody sees a panel whose person has left or speaks to themselves, so
		// nobody would ever close it. Once the last line is out it goes.
		if (open && !captured.conversation && CloseDedicatedCoopUnansweredPanel())
		{
			std::printf("[dedicated] talk panel closed: no two parties; panel=%u\n", static_cast<unsigned>(conversation));
			std::fflush(stdout);
		}
		// A panel opened by an accepted Talk intent for exactly this pair belongs
		// to that player; one opened by native gameplay has no initiator.
		if (opened && captured.conversation)
			captured.initiator = conversationInitiator =
				TakeDedicatedCoopConversationRequest(captured.merc, captured.npc);
		if (!conversationLedger.observe(captured))
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "conversation", "invalid native conversation observation");
			return false;
		}
		const auto now = Clock::now();
		conversationWatch.observe(conversationLedger.value(), now);
		SetDedicatedCoopConversationState(captured.conversation
			? DedicatedCoopConversationState{captured.conversation, captured.initiator, captured.merc, captured.npcProfile,
				captured.mercProfile, captured.npcSource, conversationWatch.unanswered(conversationLedger.value(), now)}
			: DedicatedCoopConversationState{});
		CoopSession::CoopConversationBytes bytes;
		if (!CoopSession::EncodeCoopConversation(conversationLedger.value(), bytes))
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "conversation", "conversation encoding failed");
			return false;
		}
		return queueCampaignEconomicObservation(CoopSession::CoopConversationMessageName, bytes.data(), bytes.size(),
			conversationLedger.value().revision, conversationDeliveries);
	}

	// The player team for stock's strategic-map team list (S2), replicated to
	// every campaign-ready peer as a full replacement. Display only: no
	// receipt or campaign request waits for it.
	bool publishCampaignTeam() noexcept
	{
		CoopSession::CoopCampaignTeam captured;
		const char* diagnostic = nullptr;
		if (!worldDraining && (starterMission == StarterMissionState::Playable ||
			starterMission == StarterMissionState::PeacefulTactical || starterMission == StarterMissionState::StrategicIdle))
			diagnostic = CaptureDedicatedCoopCampaignTeam(captured);
		if (diagnostic)
		{
			// Read-only observation must not crash the campaign or show a
			// partial team. Log once per changed fault and publish unavailable.
			captured = {};
			if (!lastCampaignTeamDiagnostic || std::strcmp(lastCampaignTeamDiagnostic, diagnostic) != 0)
				std::fprintf(stderr, "[dedicated] campaign team unavailable: %s\n", diagnostic);
		}
		lastCampaignTeamDiagnostic = diagnostic;
		if (!campaignTeamLedger.observe(captured))
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "campaign.team", "invalid campaign team observation");
			return false;
		}
		const auto& team = campaignTeamLedger.value();
		if (campaignTeamEncodedRevision != team.revision)
		{
			if (!CoopSession::EncodeCoopCampaignTeam(team, campaignTeamBytes, campaignTeamSize))
			{
				fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "campaign.team", "team encoding failed");
				return false;
			}
			campaignTeamEncodedRevision = team.revision;
		}
		return queueCampaignEconomicObservation(CoopSession::CoopCampaignTeamMessageName, campaignTeamBytes.data(),
			campaignTeamSize, team.revision, campaignTeamDeliveries);
	}

	// What stock's strategic map shows from the campaign (M1b: the militia
	// boxes and the two answers behind Militia's note), replicated to every
	// campaign-ready peer as a full replacement. Display only: no receipt or
	// campaign request waits for it.
	bool publishCampaignMap() noexcept
	{
		CoopSession::CoopCampaignMap captured;
		const char* diagnostic = nullptr;
		if (!worldDraining && (starterMission == StarterMissionState::Playable ||
			starterMission == StarterMissionState::PeacefulTactical || starterMission == StarterMissionState::StrategicIdle))
			diagnostic = CaptureDedicatedCoopCampaignMap(captured);
		if (diagnostic)
		{
			// Read-only observation must not crash the campaign or show a
			// partial map. Log once per changed fault and publish unavailable.
			captured = {};
			if (!lastCampaignMapDiagnostic || std::strcmp(lastCampaignMapDiagnostic, diagnostic) != 0)
				std::fprintf(stderr, "[dedicated] campaign map unavailable: %s\n", diagnostic);
		}
		lastCampaignMapDiagnostic = diagnostic;
		if (!campaignMapLedger.observe(captured))
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "campaign.map", "invalid campaign map observation");
			return false;
		}
		const auto& map = campaignMapLedger.value();
		if (campaignMapEncodedRevision != map.revision)
		{
			if (!CoopSession::EncodeCoopCampaignMap(map, campaignMapBytes, campaignMapSize))
			{
				fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "campaign.map", "map encoding failed");
				return false;
			}
			campaignMapEncodedRevision = map.revision;
			// One line per revision: the totals per rank, the sectors holding
			// any militia and stock's two flags (the probes read them).
			unsigned long long totals[CoopSession::CoopCampaignMilitiaRanks] = {};
			unsigned sectors = 0;
			for (const auto& ranks : map.militia)
			{
				for (std::size_t rank = 0; rank < ranks.size(); ++rank) totals[rank] += ranks[rank];
				if (ranks[0] || ranks[1] || ranks[2]) ++sectors;
			}
			std::printf("[dedicated] campaign map r%llu militia=%llu,%llu,%llu sectors=%u any=%u training=%u%s\n",
				static_cast<unsigned long long>(map.revision), totals[0], totals[1], totals[2], sectors,
				map.anyMilitia ? 1u : 0u, map.militiaTraining ? 1u : 0u, map.available ? "" : " unavailable");
			std::fflush(stdout);
		}
		return queueCampaignEconomicObservation(CoopSession::CoopCampaignMapMessageName, campaignMapBytes.data(),
			campaignMapSize, map.revision, campaignMapDeliveries);
	}

	// The loaded world's live exit-grid table, replicated to every
	// campaign-ready peer as a full replacement. Clients read exits from their
	// untouched map file, which never holds the ones added or removed in play
	// (the hideout trapdoor). Display only: the server checks every exit it
	// plans or routes to.
	bool publishExitGrids() noexcept
	{
		const char* diagnostic = CaptureDedicatedCoopExitGrids(exitGridsCapture);
		if (diagnostic && (!lastExitGridsDiagnostic || std::strcmp(lastExitGridsDiagnostic, diagnostic) != 0))
			std::fprintf(stderr, "[dedicated] exit grids unavailable: %s\n", diagnostic);
		lastExitGridsDiagnostic = diagnostic;
		if (!exitGridsLedger.observe(exitGridsCapture))
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "exit-grids", "invalid exit-grid observation");
			return false;
		}
		const auto& exits = exitGridsLedger.value();
		if (exitGridsEncodedRevision != exits.revision)
		{
			if (!CoopSession::EncodeCoopExitGrids(exits, exitGridsBytes, exitGridsSize))
			{
				fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "exit-grids", "exit-grid encoding failed");
				return false;
			}
			exitGridsEncodedRevision = exits.revision;
			std::printf("[dedicated] exit grids r%llu world=%llu sector=%d,%d,%d exits=%u%s\n",
				static_cast<unsigned long long>(exits.revision), static_cast<unsigned long long>(exits.worldGeneration),
				exits.sectorX, exits.sectorY, exits.sectorZ, static_cast<unsigned>(exits.count),
				exits.unavailable ? " unavailable" : "");
			std::fflush(stdout);
		}
		return queueCampaignEconomicObservation(CoopSession::CoopExitGridsMessageName, exitGridsBytes.data(),
			exitGridsSize, exits.revision, exitGridsDeliveries);
	}

	// The rooms the team has looked into, replicated to every campaign-ready
	// peer as a full replacement: clients take the roofs off those rooms.
	bool publishRevealedRooms() noexcept
	{
		const char* diagnostic = CaptureDedicatedCoopRevealedRooms(revealedRoomsCapture);
		if (diagnostic && !lastRevealedRoomsDiagnostic)
			std::fprintf(stderr, "[dedicated] revealed rooms unavailable: %s\n", diagnostic);
		lastRevealedRoomsDiagnostic = diagnostic;
		if (!revealedRoomsLedger.observe(revealedRoomsCapture))
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "revealed-rooms", "invalid room observation");
			return false;
		}
		const auto& seen = revealedRoomsLedger.value();
		if (revealedRoomsEncodedRevision != seen.revision)
		{
			if (!CoopSession::EncodeCoopRevealedRooms(seen, revealedRoomsBytes, revealedRoomsSize))
			{
				fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "revealed-rooms", "room encoding failed");
				return false;
			}
			revealedRoomsEncodedRevision = seen.revision;
		}
		return queueCampaignEconomicObservation(CoopSession::CoopRevealedRoomsMessageName, revealedRoomsBytes.data(),
			revealedRoomsSize, seen.revision, revealedRoomsDeliveries);
	}

	// The lamps that burn, replicated to every campaign-ready peer as a full
	// replacement: clients light their drawn world with them.
	bool publishLamps() noexcept
	{
		const char* diagnostic = CaptureDedicatedCoopLamps(lampsCapture);
		if (diagnostic && !lastLampsDiagnostic)
			std::fprintf(stderr, "[dedicated] lamps unavailable: %s\n", diagnostic);
		lastLampsDiagnostic = diagnostic;
		if (!lampsLedger.observe(lampsCapture))
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "lamps", "invalid lamp observation");
			return false;
		}
		const auto& burning = lampsLedger.value();
		if (lampsEncodedRevision != burning.revision)
		{
			if (!CoopSession::EncodeCoopLamps(burning, lampsBytes, lampsSize))
			{
				fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "lamps", "lamp encoding failed");
				return false;
			}
			lampsEncodedRevision = burning.revision;
		}
		return queueCampaignEconomicObservation(CoopSession::CoopLampsMessageName, lampsBytes.data(),
			lampsSize, burning.revision, lampsDeliveries);
	}

	CoopSession::CoopBookView bookView(const CoopSession::PeerIdentity& player) const
	{
		CoopSession::CoopBookView view;
		view.player = player;
		view.timeLeader = player == campaignStatusLedger.value().timeLeader;
		view.strategic = worldlessStrategicTimeControl();
		view.tactical = !worldDraining && tactical->server.worldActive() &&
			(starterMission == StarterMissionState::Playable || starterMission == StarterMissionState::PeacefulTactical);
		view.playerPaused = playerPaused;
		if (view.map())
		{
			std::array<CoopSession::PeerIdentity, CoopSession::MaximumAuthorityPeers> ready{};
			const auto last = ready.begin() + tactical->server.campaignReadyPeers(ready);
			const auto& team = campaignTeamLedger.value();
			for (std::size_t i = 0; i < team.memberCount; ++i)
				if (const auto* owner = actorOwnership.ownerOf(team.members[i].actor); owner && std::find(ready.begin(), last, *owner) != last)
					view.owners.push_back({team.members[i].actor, *owner});
		}
		if (!view.tactical) return view;
		view.securedSector = starterMission == StarterMissionState::PeacefulTactical ? securedSector : 0;
		const TacticalWorldPublicationView world = GetJa2TacticalWorldObserverService().latest();
		view.worldGeneration = world ? world.snapshot->epoch() : 0;
		const auto& replication = tactical->server.replication();
		for (std::size_t i = 0; i < replication.assignmentCount(); ++i)
			if (const auto* assignment = replication.assignment(i); assignment && assignment->peerIdentity == player)
				view.mercs.push_back(assignment->actor);
		return view;
	}

	// The shared book (Multiplayer/CoopBook.h): every ready player's pages as they may
	// see them now. A full line keeps the rest for the next frame. Full is well before the
	// connection's own limit: the whole state of a battle is one message of up to 64 KB
	// and needs its room at once, which a stream of pages would take away every time.
	bool publishBook() noexcept
	{
		constexpr std::size_t MostWaitingBytes = 160u * 1024u;
		std::array<CoopSession::PeerIdentity, CoopSession::MaximumAuthorityPeers> ready{};
		const std::size_t count = tactical->server.campaignReadyPeers(ready);
		const auto now = static_cast<std::uint64_t>(
			std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
		const DedicatedCoopSquadHostLease lease(tactical->host);
		try
		{
			const std::vector<CoopSession::PeerIdentity> players(ready.begin(), ready.begin() + count);
			ObserveDedicatedCoopPlayers(players, campaignStatusLedger.value().timeLeader, now);
			ObserveDedicatedCoopSaves(players, now);
			for (std::size_t i = 0; i < count; ++i)
			{
				CoopSession::TransportPeer transport;
				if (!tactical->listener.authenticatedTransportForPeer(ready[i], transport)) continue;
				book.publish(bookView(ready[i]), transport, sessionEpoch, now, DedicatedCoopBookChapters(),
					[&](const std::uint8_t* bytes, std::size_t size) {
						std::size_t waiting = 0;
						if (!tactical->listener.pendingBytesToPeer(ready[i], waiting) || waiting + size > MostWaitingBytes) return false;
						return tactical->listener.sendToPeer(ready[i], CoopSession::CoopBookPageMessageName, bytes, size);
					});
			}
			return true;
		}
		catch (...)
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "book", "a page could not be written");
			return false;
		}
	}

	// The dealer talks, and the shop closes when its customer, their player or the sector goes.
	bool serveShop() noexcept
	{
		if (nativeFramesHeld() || tactical == nullptr) return true;
		try
		{
			const DedicatedCoopSquadHostLease lease(tactical->host);
			std::vector<CoopSession::CoopBookView> players;
			if (DedicatedCoopShopOpen())
			{
				std::array<CoopSession::PeerIdentity, CoopSession::MaximumAuthorityPeers> ready{};
				const std::size_t count = tactical->server.campaignReadyPeers(ready);
				for (std::size_t i = 0; i < count; ++i) players.push_back(bookView(ready[i]));
			}
			ServeDedicatedCoopShop(players, IsJa2TacticalWorldLoaded() && !returnToMapRequested);
			return true;
		}
		catch (...)
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "shop", "the open shop could not go on");
			return false;
		}
	}

	// One way out of the sector at a time (DedicatedCoopSectorExit.h): looked at again before
	// every order.
	void noteSectorExits() const noexcept
	{
		SetDedicatedCoopSectorExitBusy(returnToMapRequested || retreatPending || hidingPending || sectorLeavePending ||
			autoBandageRunning || DedicatedCoopHidingAccepted() || DedicatedCoopMapDepartureWaits());
	}

	bool handleBookOrder(const CoopSession::FullEngineCoopCampaignInboundMessage& message) noexcept
	{
		std::array<CoopSession::PeerIdentity, CoopSession::MaximumAuthorityPeers> ready{};
		const std::size_t count = tactical->server.campaignReadyPeers(ready);
		noteSectorExits();
		// Answered even when nothing may run now: the player's next order waits for it.
		const auto kind = message.size >= 8 ? static_cast<std::uint16_t>(message.bytes[6] | message.bytes[7] << 8) : std::uint16_t(0);
		using Chapter = CoopSession::CoopBookChapter;
		const bool mayRun = !selfRetirementActive &&
			std::find(ready.begin(), ready.begin() + count, message.peerIdentity) != ready.begin() + count &&
			(!DedicatedCoopAutoResolveActive() || DedicatedCoopOrderGoesWith(Chapter::AutoResolve, kind)) &&
			(!DedicatedCoopPlacementActive() || DedicatedCoopOrderGoesWith(Chapter::Placement, kind));
		const DedicatedCoopSquadHostLease lease(tactical->host);
		try
		{
			if (!book.receive(bookView(message.peerIdentity), message.bytes.data(), message.size, sessionEpoch,
				DedicatedCoopBookChapters(), DedicatedCoopBookOrders(), mayRun) && ++strangeBookOrders <= 5)
				std::fprintf(stderr, "[dedicated] an order that is none of this session was left out\n");
			return true;
		}
		catch (...)
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "book", "an order could not be carried out");
			return false;
		}
	}

	// The stock message history (10.6), replicated to every campaign-ready peer
	// as its newest lines. The bound observer fills the ledger as stock prints;
	// the window is encoded once per revision.
	bool publishMessageLog() noexcept
	{
		const auto& log = messageLogLedger.value();
		if (messageLogEncodedRevision != log.revision)
		{
			if (!CoopSession::EncodeCoopMessageLog(log, messageLogBytes, messageLogSize))
			{
				fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "message.log", "message log encoding failed");
				return false;
			}
			messageLogEncodedRevision = log.revision;
		}
		return queueCampaignEconomicObservation(CoopSession::CoopMessageLogMessageName, messageLogBytes.data(),
			messageLogSize, log.revision, messageLogDeliveries);
	}

	bool campaignEconomicObservationsDelivered(const CoopSession::PeerIdentity& peer,
		CoopSession::TransportPeer transport) const noexcept
	{
		const auto sent = [&](const auto& deliveries, std::uint64_t revision) {
			return std::any_of(deliveries.begin(), deliveries.end(), [&](const auto& delivery) {
				return delivery.peer == peer && delivery.transport == transport && delivery.revision == revision;
			});
		};
		return sent(campaignEconomyDeliveries, campaignEconomyLedger.value().revision) &&
			sent(campaignQuotesDeliveries, campaignQuotesLedger.value().revision);
	}

	bool worldlessStrategicTimeControl() const noexcept
	{
		return starterMission == StarterMissionState::StrategicIdle && !worldDraining &&
			!tactical->server.worldActive() && IsDedicatedCoopStarterMissionMapReady();
	}

	bool campaignTimePeerReady(const CoopSession::PeerIdentity& peer) const noexcept
	{
		std::array<CoopSession::PeerIdentity, CoopSession::MaximumAuthorityPeers> gated{}, current{};
		const auto gatedCount = tactical->server.campaignReadyPeers(gated);
		const auto currentCount = tactical->campaignSync->readyPeers(current);
		return std::find(gated.begin(), gated.begin() + gatedCount, peer) != gated.begin() + gatedCount &&
			std::find(current.begin(), current.begin() + currentCount, peer) != current.begin() + currentCount;
	}

	// Who chooses the first team together: also a teammate whose game is still loading the
	// campaign, or the other player would land without them. A game that cannot join this
	// campaign is not waited for.
	std::vector<CoopSession::PeerIdentity> playersAtTheTable() const
	{
		using Phase = CoopSession::FullEngineCoopCampaignSyncPeerPhase;
		std::array<CoopSession::FullEngineCoopAuthenticatedPeer, CoopSession::MaximumAuthorityPeers> here{};
		const std::size_t count = tactical->listener.authenticatedPeers(here);
		std::vector<CoopSession::PeerIdentity> players;
		for (std::size_t i = 0; i < count; ++i)
		{
			CoopSession::FullEngineCoopCampaignSyncPeerDiagnostics sync;
			if (tactical->campaignSync && tactical->campaignSync->peerDiagnostics(here[i].peerIdentity, sync) &&
				(sync.phase == Phase::RejectPending || sync.phase == Phase::Rejected || sync.phase == Phase::Failed)) continue;
			players.push_back(here[i].peerIdentity);
		}
		return players;
	}

	// The first team is still being chosen. True once everybody who is here wants
	// to land; the launch itself is the one the four starters always had.
	bool firstTeamLands(Clock::time_point now)
	{
		if (starterMission != StarterMissionState::StrategicIdle || !DedicatedCoopChoosesFirstTeam())
		{
			EndDedicatedCoopCampaignStart();
			return false;
		}
		ObserveDedicatedCoopCampaignStart(playersAtTheTable(), CountDedicatedCoopFirstTeam(),
			static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count()));
		return campaignReadyPeerCount() != 0 && worldlessStrategicTimeControl() && !selfRetirementActive &&
			DedicatedCoopFirstTeamLands();
	}

	void pauseStrategicTimeWithoutLeader() noexcept
	{
		if (!worldlessStrategicTimeControl()) return;
		// An ended contract waits for the players: stop the clock at the end.
		if (CountDedicatedCoopExpiredContracts() != 0 || DedicatedCoopCampaignWon())
		{
			(void)TrySetWorldlessStrategicTimeCompression(TIME_COMPRESS_X0);
			return;
		}
		const auto& leader = campaignStatusLedger.value().timeLeader;
		if (CoopSession::IsZero(leader) || !campaignTimePeerReady(leader))
		{
			(void)TrySetWorldlessStrategicTimeCompression(TIME_COMPRESS_X0);
			return;
		}
		std::uint64_t silent = 0;
		if (!IsTimeBeingCompressed() || !tactical->listener.silentMilliseconds(leader, silent) ||
			silent < SilentTimeLeaderMilliseconds) return;
		if (TrySetWorldlessStrategicTimeCompression(TIME_COMPRESS_X0) == FALSE) return;
		std::printf("[dedicated] time stops: no word from the time leader for %llu ms\n",
			static_cast<unsigned long long>(silent));
		std::fflush(stdout);
	}

	bool reconcileCampaignTimePeers() noexcept
	{
		std::array<CoopSession::FullEngineCoopAuthenticatedPeer, CoopSession::MaximumAuthorityPeers> authenticated{};
		std::array<CoopSession::CoopCampaignTimeAuthority::Peer, CoopSession::MaximumAuthorityPeers> peers{};
		const auto count = tactical->listener.authenticatedPeers(authenticated);
		for (std::size_t i = 0; i < count; ++i)
			peers[i] = {authenticated[i].peerIdentity, authenticated[i].transport};
		if (!campaignTimeAuthority.reconcile(peers.data(), count))
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "campaign.time.reconcile", "invalid authenticated time-control peers");
			return false;
		}
		return true;
	}

	void handleCampaignTimeRequest(const CoopSession::FullEngineCoopCampaignInboundMessage& message) noexcept
	{
		CoopSession::TransportPeer current;
		CoopSession::CoopCampaignTimeRequest request;
		if (!tactical->listener.authenticatedTransportForPeer(message.peerIdentity, current) || current != message.transport ||
			!CoopSession::DecodeCoopCampaignTimeRequest(message.bytes.data(), message.size, request)) return;
		(void)campaignTimeAuthority.submit(request, {message.peerIdentity, current},
			campaignTimePeerReady(message.peerIdentity), worldlessStrategicTimeControl(), campaignStatusLedger,
			[this](CoopSession::CoopCampaignTimeAction action) {
				static_assert(static_cast<UINT32>(CoopSession::CoopCampaignTimeAction::FiveMinutes) == TIME_COMPRESS_5MINS &&
					static_cast<UINT32>(CoopSession::CoopCampaignTimeAction::ThirtyMinutes) == TIME_COMPRESS_30MINS &&
					static_cast<UINT32>(CoopSession::CoopCampaignTimeAction::SixtyMinutes) == TIME_COMPRESS_60MINS);
				using Action = CoopSession::CoopCampaignTimeAction;
				using Outcome = CoopSession::CoopCampaignTimeOutcome;
				// Stock's Pause key (S5c): its pause keeps the compression under
				// it, so its unpause puts time back as it was. Here the pause
				// stops the clock as Pause does and remembers whether it ran.
				if (action == Action::PlayerUnpause)
				{
					if (!playerPaused) return Outcome::NativeBlocked;
					const bool resumed = playerPauseResume != TIME_COMPRESS_X0 &&
						TrySetWorldlessStrategicTimeCompression(playerPauseResume) != FALSE;
					// A refused resume still ends the pause, stopped, as stock's
					// UnPauseGame under a lock leaves the game paused without the box.
					if (!resumed && TrySetWorldlessStrategicTimeCompression(TIME_COMPRESS_X0) == FALSE) return Outcome::NativeBlocked;
					playerPaused = false;
					return resumed || playerPauseResume == TIME_COMPRESS_X0 ? Outcome::Applied : DedicatedCoopTimeRefusal();
				}
				const UINT32 resume = IsTimeBeingCompressed() ? static_cast<UINT32>(giTimeCompressMode) : TIME_COMPRESS_X0;
				const UINT32 mode = action == Action::Pause || action == Action::PlayerPause ? TIME_COMPRESS_X0
					: static_cast<UINT32>(action);
				const bool applied = TrySetWorldlessStrategicTimeCompression(mode) != FALSE;
				if (applied && action == Action::PlayerPause && !playerPaused)
				{
					playerPaused = true;
					playerPauseResume = resume;
				}
				else if (applied && action != Action::PlayerPause) playerPaused = false;
				// A refusal says why where stock's box does.
				return applied ? Outcome::Applied : DedicatedCoopTimeRefusal();
			});
	}

	bool flushCampaignTimeResults() noexcept
	{
		const auto& deliveries = campaignTimeAuthority.deliveries();
		for (std::size_t i = 0; i < deliveries.size(); ++i)
		{
			const auto& delivery = deliveries[i];
			if (!delivery.pending) continue;
			CoopSession::TransportPeer current;
			if (!tactical->listener.authenticatedTransportForPeer(delivery.peer.identity, current) || current != delivery.peer.transport) continue;
			// Publish the post-command clock before its terminal result. A queued
			// status send is sufficient on this ordered reliable transport.
			const auto status = std::find_if(campaignStatusDeliveries.begin(), campaignStatusDeliveries.end(),
				[&](const CampaignStatusDelivery& sent) { return sent.peer == delivery.peer.identity &&
					sent.transport == current && sent.revision == campaignStatusLedger.value().revision; });
			if (status == campaignStatusDeliveries.end() || !campaignEconomicObservationsDelivered(delivery.peer.identity, current)) continue;
			CoopSession::CoopCampaignTimeResultBytes bytes;
			if (!CoopSession::EncodeCoopCampaignTimeResult(delivery.result, bytes))
			{
				fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "campaign.time.result", "invalid time-control outcome");
				return false;
			}
			if (tactical->listener.sendToPeer(delivery.peer.identity, CoopSession::CoopCampaignTimeResultMessageName, bytes.data(), bytes.size()))
				campaignTimeAuthority.delivered(i);
		}
		return true;
	}

	bool reconcileCampaignActionPeers() noexcept
	{
		std::array<CoopSession::FullEngineCoopAuthenticatedPeer, CoopSession::MaximumAuthorityPeers> authenticated{};
		std::array<CoopSession::CoopCampaignActionAuthority::Peer, CoopSession::MaximumAuthorityPeers> peers{};
		const auto count = tactical->listener.authenticatedPeers(authenticated);
		for (std::size_t i = 0; i < count; ++i) peers[i] = {authenticated[i].peerIdentity, authenticated[i].transport};
		if (campaignActionAuthority.reconcile(peers.data(), count)) return true;
		fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "campaign.action.reconcile", "invalid authenticated campaign-action peers");
		return false;
	}

	CoopSession::CoopCampaignActionNativeResult applyCampaignAction(
		const CoopSession::CoopCampaignActionRequest& request, DedicatedCoopRuntime& runtime) noexcept
	{
		using Action = CoopSession::CoopCampaignAction;
		using Outcome = CoopSession::CoopCampaignActionOutcome;
		if (request.action == Action::SkipMeanwhile)
		{
			if (selfRetirementActive) return {Outcome::NativeRejected, 0};
			const auto result = AcknowledgeDedicatedCoopMeanwhile(request.decision);
			using Code = DedicatedCoopMeanwhileResult;
			return {result == Code::Applied ? Outcome::Applied : result == Code::Failed ? Outcome::Failed : Outcome::NativeRejected,
				static_cast<std::uint16_t>(result)};
		}
		if (request.action == Action::ReturnToMap)
		{
			// Accept now; the frame loop unloads only after this result and every
			// other campaign receipt has been delivered to its peer.
			if (selfRetirementActive || starterMission != StarterMissionState::PeacefulTactical ||
				!securedSector || request.decision != securedSector || returnToMapRequested)
				return {Outcome::NativeRejected, 0};
			// Stock refuses the travel order itself; here the sector, and with it
			// the room a merc stands in, is gone by then.
			if (RefuseToLeaveMuseumWithChalice()) return {Outcome::NativeRejected, 0};
			returnToMapRequested = true; returnWaitLogged = false;
			return {Outcome::Applied, 0};
		}
		if (request.action == Action::TakeExitGrid)
		{
			if (selfRetirementActive || starterMission != StarterMissionState::PeacefulTactical ||
				!securedSector || request.decision != securedSector || returnToMapRequested)
				return {Outcome::NativeRejected, 0};
			DedicatedCoopExitGridPlan plan;
			const auto code = PlanDedicatedCoopExitGridTraversal(request.group, plan);
			using Code = DedicatedCoopExitGridCode;
			if (code != Code::Planned)
				return {code == Code::UnsupportedGroup ? Outcome::Unsupported : Outcome::NativeRejected,
					static_cast<std::uint16_t>(code)};
			exitGrid = plan; exitGridPending = true; returnToMapRequested = true; returnWaitLogged = false;
			std::printf("[dedicated] exit-grid traversal accepted to (%u,%u,%u) grid %d with %zu mercs\n",
				unsigned(plan.x), unsigned(plan.y), unsigned(plan.z), plan.destinationGrid, plan.memberCount);
			std::fflush(stdout);
			return {Outcome::Applied, static_cast<std::uint16_t>(code)};
		}
		// Stock auto-bandage (Alt+A; 5.6): stock BeginAutoBandage's own checks
		// answer instead of its boxes (detail: AUTOBANDAGE_REFUSED_*), then stock's
		// simulation runs headless on the game screen with the clock held.
		if (request.action == Action::AutoBandage)
		{
			if (selfRetirementActive || starterMission != StarterMissionState::PeacefulTactical ||
				!securedSector || request.decision != securedSector || returnToMapRequested ||
				autoBandageRunning || gTacticalStatus.fAutoBandageMode)
				return {Outcome::NativeRejected, 0};
			const UINT8 refusal = AutoBandageStartRefusal();
			if (refusal != AUTOBANDAGE_MAY_START) return {Outcome::NativeRejected, refusal};
			BeginHeadlessAutoBandage();
			autoBandageRunning = true;
			autoBandageStopRequested = false;
			autoBandageStarted = Clock::now();
			std::printf("[dedicated] auto-bandage started at %u seconds\n", unsigned(GetWorldTotalSeconds()));
			std::fflush(stdout);
			return {Outcome::Applied, 0};
		}
		// Stock's Esc while auto-bandage runs: the frame loop ends it.
		if (request.action == Action::StopAutoBandage)
		{
			if (selfRetirementActive || starterMission != StarterMissionState::PeacefulTactical ||
				!securedSector || request.decision != securedSector || !autoBandageRunning)
				return {Outcome::NativeRejected, 0};
			autoBandageStopRequested = true;
			return {Outcome::Applied, 0};
		}
		// Stock's map-edge exit (exit arrows): the whole squad at one edge of the
		// secured sector leaves through the same shared return as an exit grid.
		if (request.action == Action::ExitSector)
		{
			if (selfRetirementActive || starterMission != StarterMissionState::PeacefulTactical ||
				!securedSector || request.decision != securedSector || returnToMapRequested)
				return {Outcome::NativeRejected, 0};
			DedicatedCoopExitGridPlan plan;
			const auto code = PlanDedicatedCoopEdgeTraversal(request.group, request.destinationX, request.destinationY, plan);
			using Code = DedicatedCoopExitGridCode;
			if (code != Code::Planned)
				return {code == Code::UnsupportedGroup ? Outcome::Unsupported : Outcome::NativeRejected,
					static_cast<std::uint16_t>(code)};
			exitGrid = plan; exitGridPending = true; returnToMapRequested = true; returnWaitLogged = false;
			std::printf("[dedicated] map-edge exit accepted to (%u,%u) across edge %u, %u minute(s), %zu mercs, %s\n",
				unsigned(plan.x), unsigned(plan.y), unsigned(plan.edge), unsigned(plan.edgeMinutes), plan.memberCount,
				plan.edgeTravel ? "travel" : "enter");
			std::fflush(stdout);
			return {Outcome::Applied, static_cast<std::uint16_t>(code)};
		}
		// The same exit arrows with enemies in the sector: the squad's conscious
		// mercs walk out of the battle. Accept now; the frame loop takes them out
		// once the field is quiet and this result has been delivered.
		if (request.action == Action::RetreatFromSector)
		{
			if (selfRetirementActive || starterMission != StarterMissionState::Playable || retreatPending || hidingPending ||
				worldDraining || tactical == nullptr || !tactical->server.worldActive() ||
				request.decision != observedWorldGeneration)
				return {Outcome::NativeRejected, 0};
			DedicatedCoopExitGridPlan plan;
			const auto code = PlanDedicatedCoopBattleRetreat(request.group, request.destinationX, request.destinationY, plan);
			using Code = DedicatedCoopExitGridCode;
			if (code != Code::Planned)
				return {code == Code::UnsupportedGroup ? Outcome::Unsupported : Outcome::NativeRejected,
					static_cast<std::uint16_t>(code)};
			retreat = plan; retreatPending = true; retreatWaitLogged = false;
			std::printf("[dedicated] retreat accepted to (%u,%u) across edge %u, %u minute(s), %zu mercs, %zu down\n",
				unsigned(plan.x), unsigned(plan.y), unsigned(plan.edge), unsigned(plan.edgeMinutes), plan.memberCount,
				plan.downCount);
			std::fflush(stdout);
			return {Outcome::Applied, static_cast<std::uint16_t>(code)};
		}
		if (request.action == Action::AcknowledgeBattleNotice)
		{
			if (selfRetirementActive) return {Outcome::NativeRejected, 0};
			const auto result = AcknowledgeDedicatedCoopBattleNotice(request.decision);
			using Code = DedicatedCoopBattleNoticeResult;
			return {result == Code::Applied ? Outcome::Applied : result == Code::Failed ? Outcome::Failed : Outcome::NativeRejected,
				static_cast<std::uint16_t>(result)};
		}
		if (request.action == Action::DeclineSurrender || request.action == Action::AcceptSurrender)
		{
			if (selfRetirementActive) return {Outcome::NativeRejected, 0};
			const auto result = ReplyToDedicatedCoopSurrender(request.decision,
				request.action == Action::AcceptSurrender ? DedicatedCoopSurrenderReply::Surrender : DedicatedCoopSurrenderReply::ContinueFighting);
			using Code = DedicatedCoopSurrenderResult;
			return {result == Code::Applied ? Outcome::Applied : result == Code::Failed ? Outcome::Failed : Outcome::NativeRejected,
				static_cast<std::uint16_t>(result)};
		}
		// Stock's YES/NO box about pay, an escort or treatment: either player's
		// answer is the click, and stock's callback runs in the next native frame.
		if (request.action == Action::AnswerNpcYes || request.action == Action::AnswerNpcNo)
		{
			if (selfRetirementActive || request.decision > UINT32_MAX) return {Outcome::NativeRejected, 0};
			const bool yes = request.action == Action::AnswerNpcYes;
			const auto result = AnswerDedicatedCoopNpcQuestion(static_cast<std::uint32_t>(request.decision), yes);
			std::printf("[dedicated] npc question %u answered %s by a player: result=%u\n", unsigned(request.decision),
				yes ? "YES" : "NO", unsigned(result));
			std::fflush(stdout);
			return {result == DedicatedCoopNpcAnswerResult::Applied ? Outcome::Applied : Outcome::NativeRejected,
				static_cast<std::uint16_t>(result)};
		}
		if (!worldlessStrategicTimeControl() || selfRetirementActive) return {Outcome::NativeRejected, 0};
		// Stock's autoresolve window covers the map: nothing else is ordered there.
		if (DedicatedCoopAutoResolveActive()) return {Outcome::NativeRejected, 0};
		// So does its placement screen, which only ends in the sector.
		if (DedicatedCoopPlacementActive() && request.action != Action::EnterArrivalSpread) return {Outcome::NativeRejected, 0};
		switch (request.action)
		{
			case Action::ExtendContract:
			case Action::DismissMerc:
			{
				const TacticalEntityId merc{static_cast<std::uint16_t>(request.decision & 0xFFFFu),
					static_cast<std::uint32_t>(request.decision >> 16)};
				const auto result = request.action == Action::ExtendContract
					? ExtendDedicatedCoopContract(merc, request.destinationX) : DismissDedicatedCoopMerc(merc);
				using Code = DedicatedCoopContractCode;
				return {result == Code::Applied ? Outcome::Applied : result == Code::Failed ? Outcome::Failed :
					result == Code::NotAimMerc ? Outcome::Unsupported : Outcome::NativeRejected,
					static_cast<std::uint16_t>(result)};
			}
			case Action::SetAssignment:
			{
				const TacticalEntityId merc{static_cast<std::uint16_t>(request.decision & 0xFFFFu),
					static_cast<std::uint32_t>(request.decision >> 16)};
				const auto result = ApplyDedicatedCoopAssignment(merc, request.destinationX, request.destinationY);
				using Code = DedicatedCoopAssignmentCode;
				return {result == Code::Applied ? Outcome::Applied :
					result == Code::UnsupportedKind ? Outcome::Unsupported : Outcome::NativeRejected,
					static_cast<std::uint16_t>(result)};
			}
			case Action::Travel:
			{
				const auto result = StartDedicatedCoopTravel(request.group, request.destinationX, request.destinationY);
				using Code = DedicatedCoopTravelStartCode;
				// Stock's map tells the player who holds the squad up, and why.
				std::uint16_t detail = 0;
				if (result.code == Code::PreflightRejected && result.preflight.code == DedicatedCoopTravelPlanCode::NativeRejected &&
					result.preflight.nativeSentence >= 0)
					detail = CoopSession::EncodeCoopCampaignTravelRefusal(
						{static_cast<std::uint8_t>(result.preflight.nativeSentence), result.preflight.blockedMember});
				if (result.code != Code::Started)
				{
					std::printf("[dedicated] travel refused: group=%u:%u; to=%u,%u; start=%u; preflight=%u; native=%d\n",
						unsigned(request.group.slot), unsigned(request.group.incarnation), unsigned(request.destinationX),
						unsigned(request.destinationY), unsigned(result.code), unsigned(result.preflight.code),
						int(result.preflight.nativeError));
					std::fflush(stdout);
				}
				return {result.code == Code::Started ? Outcome::Applied :
					result.code == Code::AdjacentSectorRequired ? Outcome::Unsupported : Outcome::NativeRejected,
					detail != 0 ? detail : static_cast<std::uint16_t>(result.code)};
			}
			case Action::AcknowledgeArrival:
			case Action::StopArrival:
			{
				const auto result = ReplyToDedicatedCoopArrival(request.decision,
					request.action == Action::AcknowledgeArrival ? DedicatedCoopArrivalReply::Acknowledge : DedicatedCoopArrivalReply::Stop);
				using Code = DedicatedCoopArrivalReplyResult;
				return {result == Code::Applied ? Outcome::Applied :
					result == Code::UnsupportedDecision ? Outcome::Unsupported : Outcome::NativeRejected,
					static_cast<std::uint16_t>(result)};
			}
			case Action::EnterArrivalForced:
			case Action::EnterArrivalSpread:
			{
				const auto result = runtime.enterArrivalBattle(request.decision,
					request.action == Action::EnterArrivalForced ? NativePreBattleDeployment::Forced : NativePreBattleDeployment::Spread);
				using Code = DedicatedCoopArrivalEnterResult;
				return {result == Code::Entered ? Outcome::Applied : result == Code::Failed ? Outcome::Failed :
					result == Code::UnsupportedDecision ? Outcome::Unsupported : Outcome::NativeRejected,
					static_cast<std::uint16_t>(result)};
			}
			case Action::EnterSector:
			{
				const auto result = runtime.enterSector(request.group);
				using Code = DedicatedCoopSectorEntryCode;
				return {result == Code::Entered || result == Code::EnteredBattle ? Outcome::Applied : result == Code::EntryFailed ? Outcome::Failed :
					result == Code::UnsupportedGroup ? Outcome::Unsupported : Outcome::NativeRejected,
					static_cast<std::uint16_t>(result)};
			}
			case Action::AcceptReinforcements:
			case Action::DeclineReinforcements:
			{
				NativePreBattlePreparation preparation;
				const auto result = AnswerDedicatedCoopArrivalReinforcements(request.decision,
					request.action == Action::AcceptReinforcements, preparation);
				using Code = DedicatedCoopArrivalPrepareResult;
				if (result == Code::Prepared)
				{
					std::printf("[dedicated] native pre-battle prepared: id=%llu; encounter=%u; involved=%u; auto=%u; enter=%u; retreat=%u; placement=%u; awaiting decision\n",
						static_cast<unsigned long long>(request.decision), preparation.encounterCode, preparation.involvedMercs,
						preparation.actions.autoResolve, preparation.actions.enterSector, preparation.actions.retreat, preparation.actions.tacticalPlacement);
					std::fflush(stdout);
				}
				return {result == Code::Prepared ? Outcome::Applied : result == Code::Failed ? Outcome::Failed :
					result == Code::UnsupportedDecision ? Outcome::Unsupported : Outcome::NativeRejected,
					static_cast<std::uint16_t>(result)};
			}
			case Action::AcceptCoordination:
			case Action::DeclineCoordination:
			{
				const auto result = AnswerDedicatedCoopArrivalCoordination(request.decision,
					request.action == Action::AcceptCoordination);
				using Code = DedicatedCoopArrivalCoordinationResult;
				return {result == Code::Applied ? Outcome::Applied : result == Code::Failed ? Outcome::Failed :
					result == Code::UnsupportedDecision ? Outcome::Unsupported : Outcome::NativeRejected,
					static_cast<std::uint16_t>(result)};
			}
			case Action::RetreatArrival:
			{
				const auto result = runtime.retreatArrivalBattle(request.decision);
				using Code = DedicatedCoopArrivalRetreatResult;
				return {result == Code::Retreated ? Outcome::Applied : result == Code::Failed ? Outcome::Failed :
					(result == Code::UnsupportedDecision || result == Code::AutoResolveRequired) ? Outcome::Unsupported : Outcome::NativeRejected,
					static_cast<std::uint16_t>(result)};
			}
		}
		return {Outcome::Failed, 0};
	}

	// An interrupt ends only when every eligible player merc has passed. A
	// disconnected owner's mercs cannot be commanded by anyone, so after a grace
	// the server passes for them (source System, journaled like any command);
	// the owner keeps the mercs and commands them again on reconnect.
	void passInterruptsForOfflineOwners() noexcept
	{
		const auto interrupt = CaptureJa2TacticalInterruptProjection();
		const std::uint64_t active = interrupt.phase == Ja2TacticalInterruptPhase::Active ? interrupt.serial : 0;
		std::array<TacticalEntityId, CoopSession::MaximumCoopTacticalAssignments> stalled{};
		std::size_t count = 0;
		for (std::size_t i = 0; active && i < publishedAssignmentCount && count < stalled.size(); ++i)
		{
			const auto& assignment = publishedAssignments[i];
			CoopSession::FullEngineCoopTacticalPeerCommandState state;
			const bool online = tactical->server.peerCommandState(assignment.peerIdentity, state) && state.connected;
			if (!online && IsJa2TacticalInterruptActorEligible(assignment.actor)) stalled[count++] = assignment.actor;
		}
		using Step = CoopSession::CoopOfflineInterruptGuard::Step;
		const Step step = offlineInterrupt.observe(active, count, Clock::now());
		if (step == Step::StartedWaiting)
		{
			std::printf("[dedicated] interrupt waits for an offline player: serial=%llu; mercs=%zu; grace=%llds\n",
				static_cast<unsigned long long>(active), count,
				static_cast<long long>(std::chrono::duration_cast<std::chrono::seconds>(OfflineInterruptGrace).count()));
			std::fflush(stdout);
		}
		if (step != Step::PassNow) return;
		for (std::size_t i = 0; i < count; ++i)
		{
			const bool submitted = tactical->host.passInterruptForAbsentOwner(stalled[i]);
			std::printf("[dedicated] interrupt passed for an offline player: serial=%llu; actor=%u:%u; submitted=%u\n",
				static_cast<unsigned long long>(interrupt.serial), unsigned(stalled[i].slot), unsigned(stalled[i].incarnation),
				unsigned(submitted));
		}
		std::fflush(stdout);
	}

	// An interrupt that waits for one player alone, who is here: how long they
	// have sent nothing. The status then lets the other player end the wait.
	void watchInterruptPlayer() noexcept
	{
		const auto interrupt = CaptureJa2TacticalInterruptProjection();
		const std::uint64_t active = interrupt.phase == Ja2TacticalInterruptPhase::Active ? interrupt.serial : 0;
		CoopSession::PeerIdentity player{};
		std::uint64_t sent = 0;
		bool several = false;
		for (std::size_t i = 0; active && i < publishedAssignmentCount; ++i)
		{
			const auto& assignment = publishedAssignments[i];
			CoopSession::FullEngineCoopTacticalPeerCommandState state;
			if (!tactical->server.peerCommandState(assignment.peerIdentity, state) || !state.connected ||
				!IsJa2TacticalInterruptActorEligible(assignment.actor)) continue;
			several = several || (!CoopSession::IsZero(player) && player != assignment.peerIdentity);
			player = assignment.peerIdentity;
			sent = state.nextExpectedCommandId;
		}
		interruptWatch.observe(CoopSession::IsZero(player) || several ? 0 : active, sent, Clock::now());
	}

	// The other player lets such an interrupt pass: the pass the server gives an
	// offline player's mercs, for every merc it still waits for.
	CoopSession::CoopCampaignActionNativeResult passIdleInterrupt(const CoopSession::PeerIdentity& requester,
		std::uint64_t serial) noexcept
	{
		using Outcome = CoopSession::CoopCampaignActionOutcome;
		const auto interrupt = CaptureJa2TacticalInterruptProjection();
		if (interrupt.phase != Ja2TacticalInterruptPhase::Active || interrupt.serial != serial ||
			!interruptWatch.idle(Clock::now())) return {Outcome::NativeRejected, 1};
		std::size_t passed = 0;
		for (std::size_t i = 0; i < publishedAssignmentCount; ++i)
		{
			const auto& assignment = publishedAssignments[i];
			if (assignment.peerIdentity == requester || !IsJa2TacticalInterruptActorEligible(assignment.actor)) continue;
			if (!tactical->host.passInterruptForAbsentOwner(assignment.actor)) return {Outcome::NativeRejected, 2};
			++passed;
		}
		if (!passed) return {Outcome::NativeRejected, 3};
		std::printf("[dedicated] interrupt passed for an idle player: serial=%llu; mercs=%zu\n",
			static_cast<unsigned long long>(serial), passed);
		std::fflush(stdout);
		return {Outcome::Applied, 0};
	}

	// A stop while a box with a single button is open: a battle's outcome, a lost
	// sector, or a scene to skip. Such a box holds every save and leaves nothing to
	// decide, so the server presses its button as a player would. True until the
	// box and its consequences are gone. An open question gets stock's "No", and so does
	// an enemy who asks them to surrender.
	bool answerSingleButtonBoxes() noexcept
	{
		const auto* notice = battleNotice.pending();
		const auto* scene = meanwhile.pending();
		if (const auto* const offer = surrenderDecision.pending(); offer != nullptr &&
			ReplyToDedicatedCoopSurrender(offer->id, DedicatedCoopSurrenderReply::ContinueFighting) == DedicatedCoopSurrenderResult::Applied)
		{
			std::printf("[dedicated] stop: the server fights on for the players\n");
			std::fflush(stdout);
		}
		declineNpcQuestion("the server stops");
		DeclineDedicatedCoopVehicleQuestion("the server stops");
		if (notice && !battleNotice.acknowledged() &&
			AcknowledgeDedicatedCoopBattleNotice(notice->id) == DedicatedCoopBattleNoticeResult::Applied)
		{
			std::printf("[dedicated] stop: the server closes the open battle notice %llu\n",
				static_cast<unsigned long long>(notice->id));
			std::fflush(stdout);
		}
		if (scene && !meanwhile.acknowledged() &&
			AcknowledgeDedicatedCoopMeanwhile(scene->id) == DedicatedCoopMeanwhileResult::Applied)
		{
			std::printf("[dedicated] stop: the server skips the open scene %llu\n",
				static_cast<unsigned long long>(scene->id));
			std::fflush(stdout);
		}
		return notice != nullptr || scene != nullptr;
	}

	// Stock's autoresolve, one step a frame, for the players who are here. Whoever is on
	// no player's list yet is dealt as at the start of a battle in a sector, and the mercs
	// of somebody who is away too long are lent for this battle.
	bool updateAutoResolve(bool sceneFirst) noexcept
	{
		if (!tactical || !tactical->server.active()) return true;
		DedicatedCoopAutoResolveFrame frame;
		std::array<CoopSession::PeerIdentity, CoopSession::MaximumAuthorityPeers> ready{};
		const std::size_t count = tactical->server.campaignReadyPeers(ready);
		const char* failure = nullptr;
		bool fine = false;
		try
		{
			frame.players.assign(ready.begin(), ready.begin() + count);
			frame.nowMilliseconds = static_cast<std::uint64_t>(
				std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count());
			const auto* const front = arrivalDecisions.front();
			frame.militiaBattle = front && front->kind == DedicatedCoopArrivalKind::MilitiaBattle ? front->id : 0;
			frame.mayBegin = !sceneFirst && worldlessStrategicTimeControl() && !selfRetirementActive && !DedicatedCoopBattleNoticePending();
			frame.leaders = [&](const std::vector<TacticalEntityId>& mercs) { return battleLeaders(mercs, frame.players); };
			fine = UpdateDedicatedCoopAutoResolve(frame, failure);
		}
		catch (...) { failure = "autoresolve threw"; }
		if (!fine) fail(DedicatedCoopRuntimeError::InvalidState, "campaign.autoresolve", failure ? failure : "autoresolve failed");
		else if (!DedicatedCoopAutoResolveActive() && !DedicatedCoopPlacementActive()) endBattleDeal();
		return fine;
	}

	void endBattleDeal() noexcept
	{
		if (!battleDealt) return;
		battleDealt = false;
		battlePlayers.clear();
		actorOwnership.beginWorld(); // what was lent goes back
	}

	// Stock's placement screen before the sector is entered. The battle to enter now, or 0.
	std::uint64_t updatePlacement(bool sceneFirst) noexcept
	{
		if (!tactical || !tactical->server.active()) return 0;
		DedicatedCoopPlacementFrame frame;
		std::array<CoopSession::PeerIdentity, CoopSession::MaximumAuthorityPeers> ready{};
		const std::size_t count = tactical->server.campaignReadyPeers(ready);
		try
		{
			frame.players.assign(ready.begin(), ready.begin() + count);
			frame.nowMilliseconds = static_cast<std::uint64_t>(
				std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count());
			const auto* const front = arrivalDecisions.front();
			const auto* const prepared = arrivalDecisions.preparedBattle();
			if (front && front->kind == DedicatedCoopArrivalKind::Battle && prepared && prepared->actions.enterSector &&
				prepared->actions.tacticalPlacement && arrivalDecisions.size() == 1 && !DedicatedCoopAutoResolveActive())
				frame.battle = front->id;
			frame.mayEnter = !sceneFirst && worldlessStrategicTimeControl() && !selfRetirementActive && !DedicatedCoopBattleNoticePending();
			frame.leaders = [&](const std::vector<TacticalEntityId>& mercs) { return battleLeaders(mercs, frame.players); };
			return UpdateDedicatedCoopPlacement(frame);
		}
		catch (...) { ResetDedicatedCoopPlacement(); }
		return 0;
	}

	std::vector<CoopSession::PeerIdentity> battleLeaders(const std::vector<TacticalEntityId>& mercs,
		const std::vector<CoopSession::PeerIdentity>& here)
	{
		std::vector<CoopSession::PeerIdentity> leaders(mercs.size());
		if (!battleDealt)
		{
			actorOwnership.beginWorld();
			offlineInBattle.clear();
			battlePlayers.clear();
			battleDealt = true;
		}
		for (const auto& player : here)
			if (std::find(battlePlayers.begin(), battlePlayers.end(), player) == battlePlayers.end() &&
				battlePlayers.size() < CoopSession::MaximumCoopTacticalSessionPeers)
				battlePlayers.push_back(player);
		std::sort(battlePlayers.begin(), battlePlayers.end());
		std::array<bool, CoopSession::MaximumCoopTacticalSessionPeers> online{};
		for (std::size_t i = 0; i < battlePlayers.size(); ++i)
			online[i] = std::find(here.begin(), here.end(), battlePlayers[i]) != here.end();
		std::array<CoopSession::PeerIdentity, CoopSession::MaximumCoopTacticalSessionPeers> dealt{};
		const std::size_t dealtCount = offlineInBattle.select(battlePlayers.data(), battlePlayers.size(),
			online.data(), Clock::now(), OfflineLendGrace, dealt);
		std::vector<TacticalEntityId> sorted = mercs;
		std::sort(sorted.begin(), sorted.end(), [](const TacticalEntityId& a, const TacticalEntityId& b) {
			return a.slot != b.slot ? a.slot < b.slot : a.incarnation < b.incarnation;
		});
		std::array<CoopSession::CoopTacticalActorAssignment, CoopSession::MaximumCoopTacticalAssignments> assignments{};
		std::size_t assignmentCount = 0;
		if (sorted.empty() || actorOwnership.assign(dealt.data(), dealtCount, sorted.data(), sorted.size(), assignments, assignmentCount) !=
			CoopSession::CoopActorAssignmentPolicyResult::Success) return leaders;
		for (std::size_t i = 0; i < mercs.size(); ++i)
			for (std::size_t j = 0; j < assignmentCount; ++j)
				if (assignments[j].actor == mercs[i]) leaders[i] = assignments[j].peerIdentity;
		return leaders;
	}

	// Nobody can answer the open question any more: stock's "No".
	void declineNpcQuestion(const char* reason) noexcept
	{
		const auto* question = DedicatedCoopNpcQuestion();
		if (!question) return;
		const auto id = question->question;
		const auto result = AnswerDedicatedCoopNpcQuestion(id, false);
		std::printf("[dedicated] npc question %u answered NO: %s; result=%u\n", unsigned(id), reason, unsigned(result));
		std::fflush(stdout);
	}

	// Every merc of both players is down while militia fight on: nobody can give
	// an order, so the server ends the players' turns until the fight is over.
	void endTurnWhenNobodyCanAct() noexcept
	{
		bool nobody = IsJa2TacticalWorldLoaded() && IsJa2TacticalTurnBasedCombat() &&
			GetJa2TacticalCurrentTeam() == gbPlayerNum && GetJa2PendingTacticalCombatActions() == 0;
		DedicatedCoopTacticalActorList actors{};
		std::size_t count = 0;
		nobody = nobody && tactical->host.collectControllableActors(actors, count) && count == 0;
		if (!nobodyTurn.observe(nobody, Clock::now(), NobodyTurnLimit)) return;
		const bool submitted = tactical->host.endTurnForNobody();
		std::printf("[dedicated] no merc can act; the server ends the players' turn: submitted=%u\n", unsigned(submitted));
		std::fflush(stdout);
		if (!submitted) nobodyTurn = {}; // something is still being settled: look again
	}

	// The accepted OK of a player's exit menu (DedicatedCoopSectorExit.h): out of a
	// battle, out of a quiet sector the others stay in, or everybody's way out.
	void adoptSectorLeave() noexcept
	{
		DedicatedCoopExitGridPlan plan;
		if (!TakeDedicatedCoopSectorLeave(plan)) return;
		if (returnToMapRequested || retreatPending || sectorLeavePending || DedicatedCoopMapDepartureWaits() ||
			plan.retreat != (starterMission == StarterMissionState::Playable))
		{
			ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"%s", L"Nobody left the sector: something changed first.");
			return;
		}
		const bool edge = plan.edge != NoDedicatedCoopEdge;
		if (plan.retreat)
		{
			retreat = plan; retreatPending = true; retreatWaitLogged = false;
			std::printf("[dedicated] retreat accepted to (%u,%u) across edge %u, %u minute(s), %zu mercs, %zu down\n",
				unsigned(plan.x), unsigned(plan.y), unsigned(plan.edge), unsigned(plan.edgeMinutes), plan.memberCount,
				plan.downCount);
		}
		else if (plan.keepWorld)
		{
			sectorLeave = plan; sectorLeavePending = true; sectorLeaveSince = Clock::now();
			std::printf("[dedicated] sector exit accepted to (%u,%u,%u), %zu mercs, alone=%u; the sector stays loaded\n",
				unsigned(plan.x), unsigned(plan.y), unsigned(plan.z), plan.memberCount, unsigned(plan.alone));
		}
		else
		{
			exitGrid = plan; exitGridPending = true; returnToMapRequested = true; returnWaitLogged = false;
			if (edge)
				std::printf("[dedicated] map-edge exit accepted to (%u,%u) across edge %u, %u minute(s), %zu mercs, %s\n",
					unsigned(plan.x), unsigned(plan.y), unsigned(plan.edge), unsigned(plan.edgeMinutes), plan.memberCount,
					plan.edgeTravel ? "travel" : "enter");
			else
				std::printf("[dedicated] exit-grid traversal accepted to (%u,%u,%u) grid %d with %zu mercs\n",
					unsigned(plan.x), unsigned(plan.y), unsigned(plan.z), plan.destinationGrid, plan.memberCount);
		}
		std::fflush(stdout);
	}

	// Nothing in the won sector is half done: somebody may leave it now.
	bool sectorIsQuiet(const DedicatedCoopPostCombatReturnEvidence& field) noexcept
	{
		return !(field.tacticalActionsPending || field.interruptPending || field.bulletsPending || field.explosionsPending ||
			field.dialogueActive || field.dialogueQueued || field.autoBandageActive || field.boxingActive ||
			field.meanwhileActive || field.meanwhilePending || field.uiTransitionPending) && campaignAnswersSent() && ordersSettled();
	}

	// Whoever the map sends out of the loaded sector (DedicatedCoopMapOrders.h): a squad on
	// its way, or a merc who leaves the team. Like runSectorLeave; when nobody would stay,
	// everybody goes back to the map first and it happens there.
	void runMapDeparture() noexcept
	{
		if (!DedicatedCoopMapDepartureWaits())
		{
			mapDepartureSince = {};
			return;
		}
		const auto told = [this](const char* reason, const CHAR16* words) noexcept {
			mapDepartureSince = {};
			std::printf("[dedicated] map departure abandoned: %s\n", reason);
			std::fflush(stdout);
			ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"%s", words);
		};
		if (starterMission == StarterMissionState::PeacefulTactical)
		{
			if (returnToMapRequested) return;
			const auto now = Clock::now();
			if (mapDepartureSince == Clock::time_point{}) mapDepartureSince = now;
			if (DedicatedCoopMapDepartureNeedsMap())
			{
				if (RefuseToLeaveMuseumWithChalice()) return DropDedicatedCoopMapDeparture();
				returnToMapRequested = true;
				returnWaitLogged = false;
				std::printf("[dedicated] map departure: nobody stays in the sector; everybody goes back to the map\n");
				std::fflush(stdout);
				return;
			}
			if (!sectorIsQuiet(captureSecuredSectorEvidence()))
			{
				if (now - mapDepartureSince < SectorLeavePatience) return;
				DropDedicatedCoopMapDeparture();
				return told("somebody was busy for too long", L"Nobody left the sector: somebody is still busy. Try again.");
			}
		}
		if (const char* const reason = RunDedicatedCoopMapDeparture())
			return told(reason, L"Nobody left the sector: something changed first.");
		mapDepartureSince = {};
	}

	// Somebody leaves a quiet sector the others stay in. The sector and its clock go on;
	// only no order may be half done when they go.
	void runSectorLeave() noexcept
	{
		const auto drop = [this](const char* reason, const CHAR16* told) noexcept {
			sectorLeavePending = false;
			std::printf("[dedicated] sector exit abandoned: %s\n", reason);
			std::fflush(stdout);
			ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"%s", told);
		};
		if (returnToMapRequested)
			return drop("everybody goes back to the map", L"Nobody left alone: everybody goes back to the map.");
		const auto field = captureSecuredSectorEvidence();
		if (field.combatActive || field.enemyInSector || field.enemiesRemaining)
			return drop("enemies are here", L"Nobody left the sector: enemies are here.");
		if (!sectorIsQuiet(field))
		{
			if (Clock::now() - sectorLeaveSince >= SectorLeavePatience)
				drop("somebody was busy for too long", L"Nobody left the sector: somebody is still busy. Try again.");
			return;
		}
		const auto code = ApplyDedicatedCoopSectorLeave(sectorLeave);
		if (code != DedicatedCoopExitGridCode::Planned)
			return drop("the squad moved before leaving", L"Nobody left the sector: somebody in the squad moved first.");
		sectorLeavePending = false;
		std::printf("[dedicated] left for (%u,%u,%u), %s; the sector stays loaded for the others\n",
			unsigned(sectorLeave.x), unsigned(sectorLeave.y), unsigned(sectorLeave.z),
			sectorLeave.edgeTravel ? "on the road" : "already there");
		std::fflush(stdout);
	}

	// An accepted retreat (RetreatFromSector). Waits, within the players' turn
	// it was ordered in, until nothing moves and every result is delivered; then
	// stock takes the squad off the field. Others fight on. When nobody is left
	// who can, stock's lost battle ends it, and when nobody is left at all the
	// enemies keep the sector and everyone goes back to the map. True when this
	// frame has nothing more to do in the battle.
	bool runBattleRetreat() noexcept
	{
		// Both players read why nobody left: the menu's OK had been accepted.
		const auto drop = [this](const char* reason, const CHAR16* told) noexcept {
			retreatPending = false;
			std::printf("[dedicated] retreat abandoned: %s\n", reason);
			std::fflush(stdout);
			ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"%s", told);
			return false;
		};
		if (!IsJa2TacticalWorldLoaded() || tactical == nullptr || !tactical->server.worldActive())
			return drop("the battle is over", L"Nobody retreated: the battle is over.");
		if (IsJa2TacticalTurnBasedCombat() && GetJa2TacticalCurrentTeam() != gbPlayerNum)
			return drop("the players' turn ended first", L"Nobody retreated: your turn ended first.");
		const auto field = captureSecuredSectorEvidence();
		const bool delivered = campaignAnswersSent();
		if (field.tacticalActionsPending || field.interruptPending || field.bulletsPending || field.explosionsPending ||
			field.dialogueActive || field.dialogueQueued || field.triggerTimerPending || field.autoResolveActive ||
			field.autoResolvePending || field.meanwhileActive || field.meanwhilePending || field.tacticalTraversal ||
			field.autoBandageActive || field.boxingActive || field.saveLoadActive || field.uiTransitionPending ||
			field.customTimerPending || !delivered || !ordersSettled())
		{
			if (!retreatWaitLogged)
			{
				retreatWaitLogged = true;
				std::printf("[dedicated] retreat waiting: actions=%u interrupt=%u bullets=%u explosions=%u dialogue=%u/%u "
					"trigger=%u ui=%u timer=%u delivered=%u\n", field.tacticalActionsPending, field.interruptPending,
					field.bulletsPending, field.explosionsPending, field.dialogueActive, field.dialogueQueued,
					field.triggerTimerPending, field.uiTransitionPending, field.customTimerPending, delivered);
				std::fflush(stdout);
			}
			return false;
		}
		DedicatedCoopExitGridPlan fresh;
		if (ReplanDedicatedCoopTraversal(retreat, fresh) != DedicatedCoopExitGridCode::Planned ||
			!SameDedicatedCoopExitGridPlan(fresh, retreat))
			return drop("the squad moved before leaving", L"Nobody retreated: somebody in the squad moved first.");
		retreatPending = false;
		rememberHideoutSurface();
		const auto left = ObserveDedicatedCoopRetreatRemainder(retreat);
		// The last ones out take the sector with them: close the connection's
		// ingress at this boundary first, as every return to the map does.
		if (left.nobody() && !stopAdmissionForPostCombatReturn()) return true;
		const auto code = ApplyDedicatedCoopBattleRetreat(retreat);
		std::printf("[dedicated] retreat to (%u,%u): result=%u; mercs=%zu; stay standing=%zu down=%zu militia=%zu\n",
			unsigned(retreat.x), unsigned(retreat.y), unsigned(code), retreat.memberCount, left.standing, left.down, left.militia);
		std::fflush(stdout);
		if (left.nobody())
		{
			if (code != DedicatedCoopExitGridCode::Planned || !UnloadCurrentWorldForDedicatedCoopRetreat())
			{
				fail(DedicatedCoopRuntimeError::MissionReturnFailed, "mission.retreat-unload",
					code != DedicatedCoopExitGridCode::Planned ? "the squad could not leave" : "tactical world unload failed");
				return true;
			}
			settleHideoutSurface();
			// Not over the map: they stand in the next sector already, and it opens as
			// soon as this one is put away, as stock walks on into it.
			if (!retreat.edgeTravel) { exitGrid = retreat; exitGridPending = true; exitGridArrived = true; }
			holdAdmissionAfterWorldDrain = true;
			(void)beginWorldDrain();
			return true;
		}
		if (code == DedicatedCoopExitGridCode::Planned && left.lost()) (void)CheckForEndOfBattle(FALSE);
		return true;
	}

	// "Hide" or "Get intel" out of the skills menu (DedicatedCoopSkills.h). Like the last
	// ones out of a battle, only that the merc stays behind among the enemies: everybody
	// goes back to the map. True when this frame has nothing more to do in the sector.
	bool runHiding() noexcept
	{
		if (TakeDedicatedCoopHiding(hiding))
		{
			hidingPending = true;
			hidingDeadline = Clock::now() + HidingTimeout;
		}
		if (!hidingPending) return false;
		const auto drop = [this](const char* reason) noexcept {
			hidingPending = false;
			std::printf("[dedicated] hiding abandoned: %s\n", reason);
			std::fflush(stdout);
			ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"%s", L"Nobody went into hiding: something changed first.");
			return false;
		};
		if (!IsJa2TacticalWorldLoaded() || tactical == nullptr || !tactical->server.worldActive())
			return drop("the sector is gone");
		if (returnToMapRequested || retreatPending) return drop("somebody leaves the sector");
		if (!DedicatedCoopMayHide(hiding)) return drop("the merc is not alone and unseen any more");
		const auto field = captureSecuredSectorEvidence();
		if (field.tacticalActionsPending || field.interruptPending || field.bulletsPending || field.explosionsPending ||
			field.dialogueActive || field.dialogueQueued || field.triggerTimerPending || field.autoResolveActive ||
			field.autoResolvePending || field.meanwhileActive || field.meanwhilePending || field.tacticalTraversal ||
			field.autoBandageActive || field.boxingActive || field.saveLoadActive || field.uiTransitionPending ||
			field.customTimerPending || !campaignAnswersSent() || !ordersSettled())
			// Every other way out of the sector is closed as long as this one is open.
			return Clock::now() < hidingDeadline ? false : drop("the sector did not come to rest");
		hidingPending = false;
		rememberHideoutSurface();
		if (!stopAdmissionForPostCombatReturn()) return true;
		const bool hidden = HideDedicatedCoopMerc(hiding);
		std::printf("[dedicated] merc %u:%u went into hiding (%s): %s\n", unsigned(hiding.merc.slot),
			unsigned(hiding.merc.incarnation), hiding.skill == CoopSession::CoopSkill::Hide ? "hide" : "intel", hidden ? "done" : "failed");
		std::fflush(stdout);
		if (!hidden)
		{
			fail(DedicatedCoopRuntimeError::MissionReturnFailed, "mission.hiding", "the merc could not leave the sector");
			return true;
		}
		settleHideoutSurface();
		holdAdmissionAfterWorldDrain = true;
		(void)beginWorldDrain();
		return true;
	}

	// The leader hands the time controls to the other ready player; a claimer
	// takes them while the leader is offline or idle (the policy already decided which).
	CoopSession::CoopCampaignActionNativeResult transferTimeLead(const CoopSession::PeerIdentity& requester) noexcept
	{
		using Outcome = CoopSession::CoopCampaignActionOutcome;
		std::array<CoopSession::PeerIdentity, CoopSession::MaximumAuthorityPeers> ready{};
		const std::size_t count = tactical->server.campaignReadyPeers(ready);
		CoopSession::PeerIdentity target = requester;
		if (requester == campaignStatusLedger.value().timeLeader)
		{
			target = {};
			for (std::size_t i = 0; i < count; ++i)
				if (ready[i] != requester) { target = ready[i]; break; }
		}
		if (CoopSession::IsZero(target) || !campaignStatusLedger.transferTimeLeadership(target))
			return {Outcome::NativeRejected, 0};
		// The new leader starts from a paused clock, as after any leadership change.
		(void)TrySetWorldlessStrategicTimeCompression(TIME_COMPRESS_X0);
		std::printf("[dedicated] time controls passed to a new leader (revision %llu)\n",
			static_cast<unsigned long long>(campaignStatusLedger.value().leadershipRevision));
		std::fflush(stdout);
		return {Outcome::Applied, 0};
	}

	// The player controlling a merc in this world gives it to the next world
	// participant (identity order, wrapping). The ledger change is dealt at the
	// next assignment publish, behind the same retained-command gate.
	CoopSession::CoopCampaignActionNativeResult handOverMerc(const CoopSession::PeerIdentity& requester,
		std::uint64_t decision) noexcept
	{
		using Outcome = CoopSession::CoopCampaignActionOutcome;
		const TacticalEntityId actor{static_cast<std::uint16_t>(decision & 0xFFFFu),
			static_cast<std::uint32_t>(decision >> 16)};
		if (selfRetirementActive || tactical == nullptr || !tactical->server.worldActive() || !assignmentsPublished)
			return {Outcome::NativeRejected, 1};
		// An iterator, not a pointer: std::array iterators are class types on MSVC.
		const auto controlled = std::find_if(publishedAssignments.begin(), publishedAssignments.begin() + publishedAssignmentCount,
			[&](const CoopSession::CoopTacticalActorAssignment& row) { return row.actor == actor; });
		if (controlled == publishedAssignments.begin() + publishedAssignmentCount) return {Outcome::NativeRejected, 1};
		if (controlled->peerIdentity != requester) return {Outcome::NativeRejected, 2};
		std::size_t self = worldParticipantCount;
		for (std::size_t i = 0; i < worldParticipantCount; ++i)
			if (worldParticipants[i] == requester) self = i;
		if (self == worldParticipantCount || worldParticipantCount < 2) return {Outcome::NativeRejected, 3};
		const auto& recipient = worldParticipants[(self + 1) % worldParticipantCount];
		if (!actorOwnership.handOver(actor, requester, recipient)) return {Outcome::NativeRejected, 2};
		std::printf("[dedicated] merc %u:%u handed to another player\n", unsigned(actor.slot), unsigned(actor.incarnation));
		std::fflush(stdout);
		return {Outcome::Applied, 0};
	}

	// A squad of another player's mercs alone waits for that player.
	bool squadObeys(const CoopSession::PeerIdentity& player, StrategicGroupId squad) const
	{
		return DedicatedCoopSquadObeys(bookView(player), DedicatedCoopSquadMembers(campaignGroupsLedger.value(), squad));
	}

	bool handleCampaignActionRequest(const CoopSession::FullEngineCoopCampaignInboundMessage& message,
		DedicatedCoopRuntime& runtime) noexcept
	{
		CoopSession::TransportPeer current;
		CoopSession::CoopCampaignActionRequest request;
		if (!tactical->listener.authenticatedTransportForPeer(message.peerIdentity, current) || current != message.transport ||
			!CoopSession::DecodeCoopCampaignActionRequest(message.bytes.data(), message.size, request)) return true;
		// Either admitted player may request a shared campaign action. Readiness,
		// exact observed state and native legality remain independent requirements.
		(void)campaignActionAuthority.submit(request, {message.peerIdentity, current},
			campaignTimePeerReady(message.peerIdentity), true, worldlessStrategicTimeControl(),
			campaignStatusLedger, campaignGroupsLedger.value(),
			[&](const CoopSession::CoopCampaignActionRequest& accepted) {
				if (accepted.action == CoopSession::CoopCampaignAction::TransferTimeLead)
					return transferTimeLead(message.peerIdentity);
				if (accepted.action == CoopSession::CoopCampaignAction::HandOverMerc)
					return handOverMerc(message.peerIdentity, accepted.decision);
				if (accepted.action == CoopSession::CoopCampaignAction::PassIdleInterrupt)
					return passIdleInterrupt(message.peerIdentity, accepted.decision);
				if (accepted.action == CoopSession::CoopCampaignAction::Travel && !squadObeys(message.peerIdentity, accepted.group))
					return CoopSession::CoopCampaignActionNativeResult{CoopSession::CoopCampaignActionOutcome::NativeRejected, 0};
				if (CoopSession::CoopCampaignActionWorksOverASector(accepted.action) && !worldlessStrategicTimeControl())
				{
					const CoopSession::CoopBookView view = bookView(message.peerIdentity);
					if (!view.tactical || selfRetirementActive)
						return CoopSession::CoopCampaignActionNativeResult{CoopSession::CoopCampaignActionOutcome::NativeRejected, 0};
					noteSectorExits();
					return RunDedicatedCoopMapActionOverSector(view, accepted);
				}
				return applyCampaignAction(accepted, runtime);
			});
		if (fatal) return false;
		if (campaignActionAuthority.failed())
		{
			fail(DedicatedCoopRuntimeError::InvalidState, "campaign.action", "native campaign action failed");
			return false;
		}
		// Recapture before another peer's queued request can validate against the
		// old group/arrival state, and before the receipt can release client input.
		return publishCampaignStatus() && publishCampaignGroups() && publishCampaignTeam() && publishCampaignEconomyAndQuotes() && publishCampaignMap() && publishConversation();
	}

	bool flushCampaignActionResults() noexcept
	{
		const auto& deliveries = campaignActionAuthority.deliveries();
		for (std::size_t i = 0; i < deliveries.size(); ++i)
		{
			const auto& delivery = deliveries[i];
			if (!delivery.pending) continue;
			CoopSession::TransportPeer current;
			if (!tactical->listener.authenticatedTransportForPeer(delivery.peer.identity, current) || current != delivery.peer.transport ||
				!campaignTimePeerReady(delivery.peer.identity)) continue;
			const auto sent = [&](const auto& observations, std::uint64_t revision) {
				return std::any_of(observations.begin(), observations.end(), [&](const CampaignStatusDelivery& value) {
					return value.peer == delivery.peer.identity && value.transport == current && value.revision == revision;
				});
			};
			if (!sent(campaignStatusDeliveries, campaignStatusLedger.value().revision) ||
				!sent(campaignGroupsDeliveries, campaignGroupsLedger.value().revision) ||
				!campaignEconomicObservationsDelivered(delivery.peer.identity, current)) continue;
			CoopSession::CoopCampaignActionResultBytes bytes;
			if (!CoopSession::EncodeCoopCampaignActionResult(delivery.result, bytes))
			{
				fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "campaign.action.result", "invalid campaign-action outcome");
				return false;
			}
			if (tactical->listener.sendToPeer(delivery.peer.identity, CoopSession::CoopCampaignActionResultMessageName, bytes.data(), bytes.size()))
				campaignActionAuthority.delivered(i);
		}
		// Whatever waited for these answers waits anew next time.
		const auto& left = campaignActionAuthority.deliveries();
		if (std::none_of(left.begin(), left.end(), [](const auto& delivery) noexcept { return delivery.pending; }))
			campaignAnswerHeldSince = {};
		return true;
	}

	bool reconcileCampaignHirePeers() noexcept
	{
		std::array<CoopSession::FullEngineCoopAuthenticatedPeer, CoopSession::MaximumAuthorityPeers> authenticated{};
		std::array<CoopSession::CoopCampaignHireAuthority::Peer, CoopSession::MaximumAuthorityPeers> peers{};
		const auto count = tactical->listener.authenticatedPeers(authenticated);
		for (std::size_t i = 0; i < count; ++i) peers[i] = {authenticated[i].peerIdentity, authenticated[i].transport};
		if (campaignHireAuthority.reconcile(peers.data(), count)) return true;
		fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "campaign.hire.reconcile", "invalid authenticated hiring peers");
		return false;
	}

	bool handleCampaignHireRequest(const CoopSession::FullEngineCoopCampaignInboundMessage& message) noexcept
	{
		CoopSession::TransportPeer current;
		CoopSession::CoopCampaignHireRequest request;
		if (!tactical->listener.authenticatedTransportForPeer(message.peerIdentity, current) || current != message.transport ||
			!CoopSession::DecodeCoopCampaignHireRequest(message.bytes.data(), message.size, request)) return true;
		(void)campaignHireAuthority.submit(request, {message.peerIdentity, current}, campaignTimePeerReady(message.peerIdentity),
			true, worldlessStrategicTimeControl() && !selfRetirementActive, campaignStatusLedger,
			campaignEconomyLedger.value(), campaignQuotesLedger.value(), [&](const auto& accepted) {
				using Outcome = CoopSession::CoopCampaignHireOutcome;
				const auto hired = HireDedicatedCoopAimMerc(accepted, campaignEconomyLedger.value(), campaignQuotesLedger.value());
				CoopSession::CoopCampaignHireNativeResult result;
				result.nativeDetail = static_cast<std::uint16_t>((static_cast<unsigned>(hired.code) << 8) | hired.nativeDetail);
				if (hired.code == DedicatedCoopAimHireCode::Applied)
				{
					result.outcome = Outcome::Applied; result.actor = hired.actor; result.chargedTotal = hired.chargedTotal;
					// Your own hire is your merc, and whoever still hires is not ready to land.
					(void)actorOwnership.claim(hired.actor, message.peerIdentity);
					DedicatedCoopFirstTeamHired(message.peerIdentity);
				}
				else
				{
					result.outcome = hired.mutationMayHaveStarted || hired.code == DedicatedCoopAimHireCode::NativeFailure
						? Outcome::Failed : Outcome::NativeRejected;
					std::fprintf(stderr, "[dedicated] AIM hire rejected: stage=%u detail=%u mutation=%u\n",
						static_cast<unsigned>(hired.code), hired.nativeDetail, hired.mutationMayHaveStarted ? 1 : 0);
				}
				return result;
			});
		if (campaignHireAuthority.failed())
		{
			fail(DedicatedCoopRuntimeError::InvalidState, "campaign.hire", "native hiring operation failed");
			return false;
		}
		// A second queued player request sees the new roster, balance, offers and
		// shared control barrier. Every receipt waits for those observations.
		return publishCampaignStatus() && publishCampaignGroups() && publishCampaignTeam() && publishCampaignEconomyAndQuotes() && publishCampaignMap() && publishConversation();
	}

	bool flushCampaignHireResults() noexcept
	{
		const auto& deliveries = campaignHireAuthority.deliveries();
		for (std::size_t i = 0; i < deliveries.size(); ++i)
		{
			const auto& delivery = deliveries[i];
			if (!delivery.pending) continue;
			CoopSession::TransportPeer current;
			if (!tactical->listener.authenticatedTransportForPeer(delivery.peer.identity, current) || current != delivery.peer.transport ||
				!campaignTimePeerReady(delivery.peer.identity) || !campaignEconomicObservationsDelivered(delivery.peer.identity, current)) continue;
			const auto sent = [&](const auto& observations, std::uint64_t revision) {
				return std::any_of(observations.begin(), observations.end(), [&](const auto& value) {
					return value.peer == delivery.peer.identity && value.transport == current && value.revision == revision;
				});
			};
			if (!sent(campaignStatusDeliveries, campaignStatusLedger.value().revision) ||
				!sent(campaignGroupsDeliveries, campaignGroupsLedger.value().revision)) continue;
			CoopSession::CoopCampaignHireResultBytes bytes;
			if (!CoopSession::EncodeCoopCampaignHireResult(delivery.result, bytes))
			{
				fail(DedicatedCoopRuntimeError::CampaignSyncFailed, "campaign.hire.result", "invalid hiring receipt");
				return false;
			}
			if (tactical->listener.sendToPeer(delivery.peer.identity, CoopSession::CoopCampaignHireResultMessageName, bytes.data(), bytes.size()))
				campaignHireAuthority.delivered(i);
		}
		return true;
	}

	// A shot preview (10.8): answered at once to the asking peer only, from the
	// live world, changing nothing. A malformed request, a second one from the
	// same peer in one frame (the listener keeps only the newest of a burst) and
	// an answer the transport cannot take now are dropped; the client asks again.
	void answerTacticalPreview(const CoopSession::FullEngineCoopCampaignInboundMessage& message,
		std::array<CoopSession::PeerIdentity, CoopSession::MaximumAuthorityPeers>& answered,
		std::size_t& answeredCount) noexcept
	{
		CoopSession::CoopTacticalPreviewRequest request;
		if (!CoopSession::DecodeCoopTacticalPreviewRequest(message.bytes.data(), message.size, request) ||
			request.sessionEpoch != sessionEpoch ||
			std::find(answered.begin(), answered.begin() + answeredCount, message.peerIdentity) !=
				answered.begin() + answeredCount ||
			answeredCount == answered.size())
			return;
		answered[answeredCount++] = message.peerIdentity;
		// Only the player the shooter is assigned to now gets numbers.
		bool shooterOwned = false;
		const auto& replication = tactical->server.replication();
		for (std::size_t index = 0; index < replication.assignmentCount(); ++index)
			if (const auto* assignment = replication.assignment(index); assignment && assignment->actor == request.shooter)
			{
				shooterOwned = assignment->peerIdentity == message.peerIdentity;
				break;
			}
		const CoopSession::CoopTacticalPreviewResult result =
			AnswerDedicatedCoopTacticalPreview(request, shooterOwned);
		RememberDedicatedCoopPointer(message.peerIdentity, result);
		CoopSession::CoopTacticalPreviewResultBytes bytes;
		if (CoopSession::EncodeCoopTacticalPreviewResult(result, bytes))
			(void)tactical->listener.sendToPeer(message.peerIdentity,
				CoopSession::CoopTacticalPreviewResultMessageName, bytes.data(), bytes.size());
	}

	// A travel preview (map E1): the minutes and route stock's ETA box shows
	// while a squad is plotted, answered the same way as a shot preview, from
	// the live campaign and against the groups record the players were last
	// sent, changing nothing.
	void answerTravelPreview(const CoopSession::FullEngineCoopCampaignInboundMessage& message,
		std::array<CoopSession::PeerIdentity, CoopSession::MaximumAuthorityPeers>& answered,
		std::size_t& answeredCount) noexcept
	{
		CoopSession::CoopCampaignTravelPreviewRequest request;
		if (!CoopSession::DecodeCoopCampaignTravelPreviewRequest(message.bytes.data(), message.size, request) ||
			request.sessionEpoch != sessionEpoch ||
			std::find(answered.begin(), answered.begin() + answeredCount, message.peerIdentity) !=
				answered.begin() + answeredCount ||
			answeredCount == answered.size())
			return;
		answered[answeredCount++] = message.peerIdentity;
		const CoopSession::CoopCampaignGroups& groups = campaignGroupsLedger.value();
		const CoopSession::CoopCampaignTravelPreviewResult result = AnswerDedicatedCoopTravelPreview(request,
			groups.sessionEpoch == sessionEpoch && groups.available ? groups.revision : 0);
		CoopSession::CoopCampaignTravelPreviewResultBytes bytes;
		if (CoopSession::EncodeCoopCampaignTravelPreviewResult(result, bytes))
			(void)tactical->listener.sendToPeer(message.peerIdentity,
				CoopSession::CoopCampaignTravelPreviewResultMessageName, bytes.data(), bytes.size());
	}

	bool pumpCampaignInboundAndOutbound(DedicatedCoopRuntime& runtime) noexcept
	{
		if (tactical == nullptr || tactical->campaignSync == nullptr)
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed,
				"campaign-sync.pump", "campaign synchronizer is unavailable");
			return false;
		}
		std::array<CoopSession::PeerIdentity, CoopSession::MaximumAuthorityPeers> previewed{}, travelPreviewed{};
		std::size_t previewedCount = 0, travelPreviewedCount = 0;
		CoopSession::FullEngineCoopCampaignInboundMessage message;
		while (tactical->listener.popCampaignInbound(message))
		{
			using Inbound = CoopSession::FullEngineCoopCampaignInboundKind;
			if (message.peerIdentity == campaignStatusLedger.value().timeLeader &&
				(message.kind == Inbound::TravelPreviewRequest || message.kind == Inbound::HireRequest ||
				 message.kind == Inbound::ActionRequest || message.kind == Inbound::TimeRequest ||
				 message.kind == Inbound::BookOrder)) ++timeLeaderRequests;
			if (message.kind == CoopSession::FullEngineCoopCampaignInboundKind::PreviewRequest)
			{
				answerTacticalPreview(message, previewed, previewedCount);
				continue;
			}
			if (message.kind == CoopSession::FullEngineCoopCampaignInboundKind::TravelPreviewRequest)
			{
				answerTravelPreview(message, travelPreviewed, travelPreviewedCount);
				continue;
			}
			if (message.kind == CoopSession::FullEngineCoopCampaignInboundKind::BookOrder)
			{
				if (!handleBookOrder(message)) return false;
				continue;
			}
			if (message.kind == CoopSession::FullEngineCoopCampaignInboundKind::HireRequest)
			{
				if (!handleCampaignHireRequest(message)) return false;
				continue;
			}
			if (message.kind == CoopSession::FullEngineCoopCampaignInboundKind::ActionRequest)
			{
				if (!handleCampaignActionRequest(message, runtime)) return false;
				continue;
			}
			if (message.kind == CoopSession::FullEngineCoopCampaignInboundKind::TimeRequest)
			{
				handleCampaignTimeRequest(message);
				if (!publishCampaignStatus() || !publishCampaignGroups() || !publishCampaignTeam() || !publishCampaignEconomyAndQuotes() || !publishCampaignMap() || !publishConversation()) return false;
				continue;
			}
			CoopSession::FullEngineCoopCampaignSyncInboundKind kind;
			switch (message.kind)
			{
				case CoopSession::FullEngineCoopCampaignInboundKind::Ack:
					kind = CoopSession::
						FullEngineCoopCampaignSyncInboundKind::Ack;
					break;
				case CoopSession::FullEngineCoopCampaignInboundKind::Result:
					kind = CoopSession::
						FullEngineCoopCampaignSyncInboundKind::Result;
					break;
				case CoopSession::FullEngineCoopCampaignInboundKind::Resync:
					kind = CoopSession::
						FullEngineCoopCampaignSyncInboundKind::Resync;
					break;
				default:
					fail(DedicatedCoopRuntimeError::CampaignSyncFailed,
						"campaign-sync.inbound", "unknown inbound message kind");
					return false;
			}
			const CoopSession::FullEngineCoopCampaignSyncServerResult handled =
				tactical->campaignSync->handleInbound(message.peerIdentity,
					message.transport, kind, message.bytes.data(), message.size);
			if (CoopSession::IsFatalCoopCampaignSyncInboundResult(handled))
			{
				fail(DedicatedCoopRuntimeError::CampaignSyncFailed,
					"campaign-sync.inbound",
					CampaignSyncServerResultName(handled));
				return false;
			}
		}

		const CoopSession::FullEngineCoopCampaignSyncFlushResult flushed =
			tactical->campaignSync->flushOutbound();
		if (flushed.result ==
				CoopSession::FullEngineCoopCampaignSyncServerResult::Success ||
			flushed.result == CoopSession::
				FullEngineCoopCampaignSyncServerResult::TransportBackpressured)
			return true;
		fail(DedicatedCoopRuntimeError::CampaignSyncFailed,
			"campaign-sync.flush",
			CampaignSyncServerResultName(flushed.result));
		return false;
	}

	void fail(DedicatedCoopRuntimeError incoming,
		const char* stage = "server.runtime", const char* reason = nullptr,
		const char* detail = "none") noexcept
	{
		if (incoming == DedicatedCoopRuntimeError::None) return;
		if (!fatal)
		{
			error = incoming;
			failureDiagnostic.capture(stage,
				reason != nullptr ? reason :
					DedicatedCoopRuntimeErrorName(incoming), detail);
		}
		fatal = true;
		if (tactical != nullptr)
		{
			tactical->listener.stop(0);
			(void)endCampaignSync();
			if (tactical->server.active() &&
				!tactical->server.worldActive())
				(void)tactical->server.endEpoch();
		}
		gfDedicatedServerProcessFailed = TRUE;
		gfProgramIsRunning = FALSE;
	}

	bool tacticalCommandsDrained() const noexcept
	{
		if (tactical == nullptr) return true;
		const TacticalCommandInboxSummary commandSummary =
			GetJa2TacticalCommandService().summary();
		const Ja2TacticalCommandHostDiagnostics diagnostics =
			GetJa2TacticalCommandHostDiagnostics();
		return DedicatedCoopRetirementLocalDrainState{
			tactical->host.correlationCount(),
			tactical->host.pendingImmediateReceiptCount(),
			commandSummary.pending,
			diagnostics.pendingReceipts,
			diagnostics.pendingDeferredCancellations,
			diagnostics.trackedCommands}.drained();
	}

	bool captureSelfRetirementRequest() noexcept
	{
		if (tactical == nullptr || selfRetirementActive) return true;
		CoopSession::FullEngineCoopSelfRetirementInbound captured;
		if (!tactical->listener.popSelfRetirement(captured)) return true;
		const CoopSession::FullEngineCoopTacticalServerResult discarded =
			tactical->server.discardInboundAfterSelfRetirementGate();
		if (discarded !=
			CoopSession::FullEngineCoopTacticalServerResult::Success)
		{
			fail(DedicatedCoopRuntimeError::TacticalSessionFailed,
				"tactical.retirement-gate", TacticalServerResultName(discarded));
			return false;
		}
		selfRetirement = captured;
		selfRetirementActive = true;
		if (captured.peerIdentity == campaignStatusLedger.value().timeLeader && worldlessStrategicTimeControl())
			(void)TrySetWorldlessStrategicTimeCompression(TIME_COMPRESS_X0);
		return true;
	}

	void removeRetiredWorldParticipant(
		const CoopSession::PeerIdentity& identity) noexcept
	{
		std::size_t output = 0;
		for (std::size_t index = 0; index < worldParticipantCount; ++index)
		{
			if (worldParticipants[index] == identity) continue;
			if (output != index)
				worldParticipants[output] = worldParticipants[index];
			++output;
		}
		for (std::size_t index = output; index < worldParticipantCount; ++index)
			worldParticipants[index] = CoopSession::PeerIdentity{};
		worldParticipantCount = output;
		worldParticipantsSelected = output != 0;
		// They left for good, so their mercs wait for nobody: not in this world,
		// and not in the next save.
		actorOwnership.forget(identity);

		// The replication layer has already removed the retired peer's assignments.
		// Force the next committed publication to deterministically redistribute the
		// actors and make every reconnected survivor enter through a fresh baseline.
		publishedAssignments = {};
		publishedAssignmentCount = 0;
		assignmentsPublished = false;
	}

	bool finishSelfRetirementAtBoundary() noexcept
	{
		if (!selfRetirementActive || tactical == nullptr) return true;
		if (!tacticalCommandsDrained())
			return true;

		CoopSession::FullEngineCoopTacticalPeerCommandState commandState;
		if (tactical->server.peerCommandState(
				selfRetirement.peerIdentity, commandState) &&
			commandState.pendingCommands != 0)
		{
			fail(DedicatedCoopRuntimeError::TacticalSessionFailed,
				"tactical.retirement-drain",
				"retiring peer still has pending commands");
			return false;
		}

		// Encode the truthful result before the irreversible transition. begin()
		// already reserved tombstone capacity, so completion has no allocation or
		// capacity failure after this point.
		CoopSession::AdmissionSelfRetirementResult result;
		result.sessionEpoch = selfRetirement.request.sessionEpoch;
		result.requestId = selfRetirement.request.requestId;
		result.peerIdentity = selfRetirement.peerIdentity;
		result.result = CoopSession::AdmissionSelfRetirementResultCode::
			CredentialRetired;
		CoopSession::AdmissionSelfRetirementResultBytes encoded{};
		if (!CoopSession::EncodeAdmissionSelfRetirementResult(result, encoded))
		{
			fail(DedicatedCoopRuntimeError::TacticalSessionFailed,
				"tactical.retirement-result", "result encoding failed");
			return false;
		}
		const CoopSession::AdmissionSelfRetirementRegistryResult completed =
			tactical->ingress.completeSelfRetirement(
				selfRetirement.peerIdentity, selfRetirement.request.requestId);
		if (completed !=
				CoopSession::AdmissionSelfRetirementRegistryResult::Success &&
			completed != CoopSession::AdmissionSelfRetirementRegistryResult::
				AlreadyCompleted)
		{
			fail(DedicatedCoopRuntimeError::TacticalSessionFailed,
				"tactical.retirement-commit",
				"admission tombstone completion failed");
			return false;
		}

		// Completion is post-tombstone and best-effort on the exact transport ticket.
		// If it is lost, the same bearer deterministically learns CredentialRetired
		// from admission. No campaign/delta ACK is a prerequisite for this boundary.
		(void)tactical->listener.sendCommittedSelfRetirementResult(
			selfRetirement, encoded);
		if (!stopAdmissionAndReconcile(100)) return false;
		const CoopSession::FullEngineCoopTacticalServerResult retired =
			tactical->server.retirePeer(selfRetirement.peerIdentity);
		if (retired != CoopSession::FullEngineCoopTacticalServerResult::Success)
		{
			fail(DedicatedCoopRuntimeError::TacticalSessionFailed,
				"tactical.retirement-finalize", TacticalServerResultName(retired));
			return false;
		}
		removeRetiredWorldParticipant(selfRetirement.peerIdentity);
		book.forget(selfRetirement.peerIdentity);
		selfRetirement = {};
		selfRetirementActive = false;
		return startAdmission();
	}

	std::size_t campaignReadyPeerCount() const noexcept
	{
		if (tactical == nullptr || !tactical->server.active()) return 0;
		std::array<CoopSession::PeerIdentity,
			CoopSession::MaximumCoopTacticalSessionPeers> ready{};
		return tactical->server.campaignReadyPeers(ready);
	}

	bool tacticalNetworkDrained() const noexcept
	{
		return tactical == nullptr || tactical->server.drained();
	}

	bool stopAdmissionAndReconcile(unsigned drainMilliseconds) noexcept
	{
		if (tactical == nullptr) return true;
		tactical->listener.stop(drainMilliseconds);
		if (tactical->campaignSync != nullptr)
		{
			const CoopSession::FullEngineCoopCampaignSyncServerResult
				campaignReconciled = tactical->campaignSync->reconcilePeers(nullptr, 0);
			if (campaignReconciled !=
				CoopSession::FullEngineCoopCampaignSyncServerResult::Success)
			{
				fail(DedicatedCoopRuntimeError::CampaignSyncFailed,
					"campaign-sync.disconnect",
					CampaignSyncServerResultName(campaignReconciled));
				return false;
			}
		}
		if (!tactical->server.active()) return true;
		const CoopSession::FullEngineCoopTacticalServerResult gated =
			tactical->server.setCampaignReadyPeers(nullptr, 0);
		if (gated != CoopSession::FullEngineCoopTacticalServerResult::Success)
		{
			fail(DedicatedCoopRuntimeError::TacticalSessionFailed,
				"tactical.disconnect-gate", TacticalServerResultName(gated));
			return false;
		}
		const CoopSession::FullEngineCoopTacticalServerResult reconciled =
			tactical->server.reconcilePeers();
		if (reconciled ==
			CoopSession::FullEngineCoopTacticalServerResult::Success)
			return true;
		fail(DedicatedCoopRuntimeError::TacticalSessionFailed,
			"tactical.disconnect-reconcile",
			TacticalServerResultName(reconciled));
		return false;
	}

	bool startAdmission() noexcept
	{
		if (GetGameContext().campaignSimulation().failed())
		{
			fail(DedicatedCoopRuntimeError::InvalidState, "campaign.simulation",
				GetGameContext().campaignSimulation().failureReason());
			return false;
		}
		if (tactical == nullptr)
		{
			fail(DedicatedCoopRuntimeError::TacticalCompositionFailed,
				"admission.listener", "tactical composition is unavailable");
			return false;
		}
		if (tactical->listener.running()) return true;
		if (!admissionConfigured)
		{
			std::uint64_t epoch = 0;
			if (!tokens.issueSessionEpoch(epoch))
			{
				fail(DedicatedCoopRuntimeError::SessionEpochFailed,
					"admission.epoch", "OS random source could not issue an epoch");
				return false;
			}
			CoopSession::AuthorityConfiguration configuration;
			configuration.enabled = true;
			configuration.sessionEpoch = epoch;
			configuration.runtimeFingerprintSupplied = true;
			configuration.runtimeFingerprint = admissionFingerprint;
			configuration.contentManifestSupplied = true;
			configuration.contentManifestSha256 = contentManifest;
			configuration.maximumPeers = CoopSession::MaximumAuthorityPeers;
			const CoopSession::FullEngineCoopStartResult admissionStarted =
				tactical->ingress.beginAdmissionSession(configuration);
			if (admissionStarted != CoopSession::FullEngineCoopStartResult::Success)
			{
				fail(DedicatedCoopRuntimeError::AdmissionStartFailed,
					"admission.session", AdmissionStartResultName(admissionStarted));
				return false;
			}
			const CoopSession::FullEngineCoopTacticalServerResult epochStarted =
				tactical->server.beginEpoch(epoch);
			if (epochStarted !=
				CoopSession::FullEngineCoopTacticalServerResult::Success)
			{
				tactical->ingress.endSession();
				fail(DedicatedCoopRuntimeError::TacticalSessionFailed,
					"tactical.epoch", TacticalServerResultName(epochStarted));
				return false;
			}
			sessionEpoch = epoch;
			campaignStatusLedger.clear();
			campaignStatusDeliveries = {};
			campaignGroupsLedger.clear();
			campaignGroupsDeliveries = {};
			lastCampaignGroupsDiagnostic = nullptr;
			campaignTeamLedger.clear(); campaignTeamDeliveries = {}; campaignTeamEncodedRevision = 0; campaignTeamSize = 0;
			lastCampaignTeamDiagnostic = nullptr;
			campaignMapLedger.clear(); campaignMapDeliveries = {}; campaignMapEncodedRevision = 0; campaignMapSize = 0;
			lastCampaignMapDiagnostic = nullptr;
			campaignTimeAuthority.clear();
			campaignActionAuthority.clear();
			campaignHireAuthority.clear();
			campaignEconomyLedger.clear(); campaignQuotesLedger.clear(); conversationLedger.clear();
			campaignEconomyDeliveries = {}; campaignQuotesDeliveries = {}; conversationDeliveries = {};
			messageLogLedger.clear(); messageLogDeliveries = {}; messageLogEncodedRevision = 0;
			exitGridsLedger.clear(); exitGridsDeliveries = {}; exitGridsEncodedRevision = 0; exitGridsSize = 0;
			lastExitGridsDiagnostic = nullptr;
			revealedRoomsLedger.clear(); revealedRoomsDeliveries = {}; revealedRoomsEncodedRevision = 0; revealedRoomsSize = 0;
			lastRevealedRoomsDiagnostic = nullptr;
			lampsLedger.clear(); lampsDeliveries = {}; lampsEncodedRevision = 0; lampsSize = 0;
			lastLampsDiagnostic = nullptr;
			book.clear();
			ClearDedicatedCoopMapBoxes();
			ForgetDedicatedCoopAssignQuestions();
			DropDedicatedCoopMapDeparture();
			lastCampaignEconomyDiagnostic = lastCampaignQuotesDiagnostic = nullptr;
			if (!campaignStatusLedger.beginSession(epoch)) return false;
			if (!campaignGroupsLedger.beginSession(epoch) || !campaignTeamLedger.beginSession(epoch)) return false;
			if (!campaignEconomyLedger.beginSession(epoch) || !campaignQuotesLedger.beginSession(epoch) ||
				!conversationLedger.beginSession(epoch) || !messageLogLedger.beginSession(epoch)) return false;
			if (!exitGridsLedger.beginSession(epoch)) return false;
			if (!revealedRoomsLedger.beginSession(epoch) || !lampsLedger.beginSession(epoch)) return false;
			if (!campaignMapLedger.beginSession(epoch)) return false;
			BindDedicatedCoopMessageLog(messageLogLedger);
			AppendDedicatedCoopSavedMessages();
			if (std::exchange(contentChanged, false))
				ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"%s",
					L"The game's files have changed since this campaign was saved. It goes on with them as they are now.");
			BindDedicatedCoopBattleEvents();
			BindDedicatedCoopSpeech();
			HostDedicatedCoopShops();
			admissionConfigured = true;
		}

		CoopSession::FullEngineCoopAdmissionListenerConfiguration configuration;
		configuration.enableCampaignRequests = true;
		configuration.endpoint = ja2::mp::net::SdlNetEndpoint(
			options.coopPort, options.coopBindAddress.c_str());
		configuration.timeoutMilliseconds = SilentPlayerMilliseconds;
		configuration.maximumConnections =
			static_cast<std::uint16_t>(CoopSession::MaximumAuthorityPeers * 2);
		configuration.campaignBootstrap.protocolVersion =
			CoopSession::CurrentProtocolVersion;
		configuration.campaignBootstrap.sessionEpoch = sessionEpoch;
		configuration.campaignBootstrap.campaignSeed = boot.campaignSeed();
		configuration.campaignBootstrap.campaignIdentitySha256 =
			campaignIdentity;
		configuration.campaignBootstrap.runtimeFingerprint =
			admissionFingerprint;
		configuration.campaignBootstrap.contentManifestSha256 =
			contentManifest;
		if (!nonLoopbackBindWarningEmitted &&
			!IsDedicatedCoopCanonicalLoopbackBindAddress(
				options.coopBindAddress))
		{
			std::fprintf(stderr,
				"[dedicated] WARNING: co-op admission bind %s:%u is not a canonical "
				"loopback address; first join is permissionless and transport is plaintext; "
				"restrict this endpoint to a trusted LAN/VPN or bind loopback\n",
				options.coopBindAddress.c_str(),
				static_cast<unsigned>(options.coopPort));
			nonLoopbackBindWarningEmitted = true;
		}
		const CoopSession::FullEngineCoopAdmissionListenerStartResult
			listenerStarted = tactical->listener.start(configuration);
		if (listenerStarted !=
			CoopSession::FullEngineCoopAdmissionListenerStartResult::Success)
		{
			fail(DedicatedCoopRuntimeError::AdmissionStartFailed,
				"admission.listener", ListenerStartResultName(listenerStarted));
			return false;
		}
		// It counts its connections from 1 again.
		book.linesGone();
		return true;
	}

	// The battle class (Phase 8.5): the loaded world, its items and turn-based
	// combat are the state being saved, at a quiet player turn by the native
	// policy; every other hazard stays exactly as strict as for the map.
	static DedicatedCheckpointEligibilityReason BattleCheckpointEligibility(
		DedicatedCheckpointEligibilitySnapshot snapshot) noexcept
	{
		if (EvaluateJa2TacticalBattleCheckpoint(CaptureJa2TacticalCheckpointReadiness()) !=
			Ja2TacticalBattleCheckpointReason::None)
			return DedicatedCheckpointEligibilityReason::CombatActive;
		return LoadedCheckpointEligibility(snapshot);
	}

	// A sector in the middle of its real time.
	static DedicatedCheckpointEligibilityReason RealTimeCheckpointEligibility(
		DedicatedCheckpointEligibilitySnapshot snapshot) noexcept
	{
		if (EvaluateJa2TacticalRealTimeCheckpoint(CaptureJa2TacticalCheckpointReadiness()) !=
			Ja2TacticalBattleCheckpointReason::None)
			return DedicatedCheckpointEligibilityReason::RealtimeAiActive;
		snapshot.realtimeAiActive = false;
		return LoadedCheckpointEligibility(snapshot);
	}

	static DedicatedCheckpointEligibilityReason LoadedCheckpointEligibility(
		DedicatedCheckpointEligibilitySnapshot snapshot) noexcept
	{
		snapshot.tacticalWorldLoaded = false;
		snapshot.worldItemsLoaded = false;
		snapshot.combatActive = false;
		// A battle's reinforcement counters and temporary schedules are saved
		// exactly by the RINF and SCHD runtime sections (a failed capture fails
		// the save), so within this class they are state, not a hazard.
		snapshot.reinforcementTurnCounter = snapshot.enemyReinforcementTurn = 0;
		snapshot.enemyReinforcementsArrived = 0;
		snapshot.militiaReinforcementTurn = snapshot.militiaReinforcementsArrived = 0;
		snapshot.temporarySchedulesPresent = false;
		return EvaluateDedicatedCheckpointEligibility(snapshot);
	}

	bool checkpointNow(GameContext& context, bool required, bool battle = false) noexcept
	{
		if (context.campaignSimulation().failed())
		{
			fail(DedicatedCoopRuntimeError::InvalidState, "campaign.simulation",
				context.campaignSimulation().failureReason());
			return false;
		}
		// Cold checkpoint supersession currently requires disconnecting every
		// client and reloading its campaign. An optional timer must not interrupt
		// admission, campaign input or an outstanding receipt. Defer it while any
		// transport is attached, including peers still joining or syncing.
		// Required shutdown/victory checkpoints retain their explicit drain path.
		if (!required && tactical != nullptr && tactical->listener.hasConnections())
		{
			lastEligibility = DedicatedCheckpointEligibilityReason::NetworkQueueNotDrained;
			return false;
		}
		const bool restartListener = tactical != nullptr &&
			tactical->listener.running();
		// First evaluate every non-network hazard while admission remains live.
		// NetworkQueue is projected as drained solely for this preflight; only a
		// campaign that is otherwise checkpointable pays the disconnect/drain
		// cost.  In particular, a tactical battle no longer disconnects every
		// client on each periodic retry.
		const auto evaluate = [&](const DedicatedCheckpointEligibilitySnapshot& snapshot) noexcept {
			return battle ? BattleCheckpointEligibility(snapshot) : EvaluateDedicatedCheckpointEligibility(snapshot);
		};
		// The last save of a stopping server takes along what the players still
		// have to decide on the map (6.5). Any other save waits for their answer.
		const bool savesArrivals = required && !battle;
		const DedicatedCheckpointEligibilityReason preflight =
			evaluate(CollectCheckpointEligibility(context, true,
				tacticalCommandsDrained(), true, savesArrivals));
		if (preflight != DedicatedCheckpointEligibilityReason::None)
		{
			lastEligibility = preflight;
			if (required)
				fail(DedicatedCoopRuntimeError::CheckpointNotEligible,
					"checkpoint.preflight",
					DedicatedCheckpointEligibilityReasonName(preflight));
			return false;
		}

		if (restartListener && !stopAdmissionAndReconcile(100)) return false;
		const DedicatedCheckpointEligibilityReason eligibility =
			evaluate(CollectCheckpointEligibility(context, true,
				tacticalCommandsDrained(), tacticalNetworkDrained(), savesArrivals));
		if (eligibility != DedicatedCheckpointEligibilityReason::None)
		{
			lastEligibility = eligibility;
			if (restartListener && !fatal) (void)startAdmission();
			if (required)
				fail(DedicatedCoopRuntimeError::CheckpointNotEligible,
					"checkpoint.drained-eligibility",
					DedicatedCheckpointEligibilityReasonName(eligibility));
			return false;
		}

		// What lies on a dealer's table is in nobody's pocket and in no save.
		EndDedicatedCoopShop("the campaign is saved");
		const auto saved = boot.checkpoint(GetWorldTotalMin(), !required);
		if (!saved && !required && boot.state() != DedicatedCampaignBootState::Poisoned)
		{
			// A full disk, say. The committed save still stands and the game goes on;
			// the players must know, for a stop now loses what they did since.
			std::fprintf(stderr, "[dedicated] optional save failed: %s: %s\n",
				DedicatedCampaignBootErrorName(saved.error), CampaignBootDetail(saved));
			ScreenMsg(FONT_MCOLOR_LTRED, MSG_INTERFACE,
				L"%s", L"The server could not save the campaign (is its disk full?). The last save is still good.");
			lastEligibility = DedicatedCheckpointEligibilityReason::None;
			nextCheckpointAttempt = Clock::now() + checkpointInterval;
			if (restartListener) (void)startAdmission();
			return false;
		}
		campaignResult = saved;
		if (!campaignResult)
		{
			fail(DedicatedCoopRuntimeError::CheckpointFailed,
				"checkpoint.commit",
				DedicatedCampaignBootErrorName(campaignResult.error),
				CampaignBootDetail(campaignResult));
			return false;
		}
		// Pin and validate the newly committed immutable file, then supersede
		// every campaign transfer before any admission transport can restart.
		if (!supersedeCampaignCheckpoint())
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed,
				"campaign-sync.supersede", "checkpoint supersession failed");
			return false;
		}
		lastEligibility = DedicatedCheckpointEligibilityReason::None;
		lastCheckpoint = Clock::now();
		nextCheckpointAttempt = lastCheckpoint + checkpointInterval;
		keepAutoSave();
		if (restartListener && !startAdmission()) return false;
		return true;
	}

	// Every checkpoint is also kept in the places of the server's own saves, for the
	// players to go back to. The campaign does not need it, so nothing hangs on it. Stock
	// makes no such save when iron man forbids the players one.
	void keepAutoSave() noexcept
	{
		if (!CanGameBeSaved()) return;
		try
		{
			DedicatedCampaignCheckpointReader checkpoint;
			if (boot.openActiveCheckpointReader(checkpoint)) (void)KeepDedicatedCoopAutoSave(checkpoint);
		}
		catch (...) {}
	}

	// A sector plays in real time, won or peaceful or before its fight, and nobody is leaving
	// it. Whoever leaves, a scene and a gift on its way go on from what no save holds.
	bool sectorPlaysInRealTime() const noexcept
	{
		return (starterMission == StarterMissionState::Playable ||
				(starterMission == StarterMissionState::PeacefulTactical && securedSector != 0)) &&
			!worldDraining && IsJa2TacticalWorldLoaded() && !IsJa2TacticalCombatActive() &&
			!returnToMapRequested && !retreatPending && !exitGridPending &&
			!sectorLeavePending && !autoBandageRunning && !DedicatedCoopMapDepartureWaits() &&
			!DedicatedCoopSceneHoldsClock() && !DedicatedCoopNpcGiftUnderWay();
	}

	// A save while everybody plays on. Nobody is reconnected for it: their screens show
	// already what it holds, and who joins later still gets the last checkpoint that all
	// were given (supersedeCampaignCheckpoint). By the same rules as any other save.
	enum class InPlace : std::uint8_t { Saved, NotNow, Failed };
	InPlace checkpointInPlace(GameContext& context) noexcept
	{
		const bool map = tactical != nullptr && worldlessStrategicTimeControl();
		const bool battle = tactical != nullptr && !map && !worldDraining && IsJa2TacticalWorldLoaded() &&
			starterMission == StarterMissionState::Playable && IsJa2TacticalCombatActive();
		const bool realTime = tactical != nullptr && !map && sectorPlaysInRealTime();
		if ((!map && !battle && !realTime) || context.campaignSimulation().failed() || !ordersSettled()) return InPlace::NotNow;
		const auto snapshot = CollectCheckpointEligibility(context, true, tacticalCommandsDrained(), true);
		if ((battle ? BattleCheckpointEligibility(snapshot) : realTime ? RealTimeCheckpointEligibility(snapshot)
				: EvaluateDedicatedCheckpointEligibility(snapshot)) !=
			DedicatedCheckpointEligibilityReason::None) return InPlace::NotNow;
		// What only lies on a dealer's table is in no save.
		if (!DedicatedCoopShopLetsSave()) return InPlace::NotNow;
		const auto saved = boot.checkpoint(GetWorldTotalMin(), true);
		if (saved)
		{
			lastCheckpoint = Clock::now();
			return InPlace::Saved;
		}
		std::fprintf(stderr, "[dedicated] a save in play failed: %s: %s\n",
			DedicatedCampaignBootErrorName(saved.error), CampaignBootDetail(saved));
		if (boot.state() == DedicatedCampaignBootState::Poisoned)
			fail(DedicatedCoopRuntimeError::CheckpointFailed, "checkpoint.in-play",
				DedicatedCampaignBootErrorName(saved.error), CampaignBootDetail(saved));
		return InPlace::Failed;
	}

	// What the players asked of the saved games (DedicatedCoopSaves), at the end of a frame.
	void serveSavedGames(GameContext& context)
	{
		// The real time, as publishBook gives it to the wishes and the votes: Clock lags
		// behind it by every pause of the evening, and so long the older game would wait.
		const auto now = static_cast<std::uint64_t>(
			std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
		const CoopKeptGame* const agreed = AgreedDedicatedCoopLoad(now);
		if (DedicatedCoopSaveWaits(now))
		{
			const InPlace saved = checkpointInPlace(context);
			if (fatal) return;
			if (saved != InPlace::NotNow)
			{
				DedicatedCampaignCheckpointReader checkpoint;
				const bool open = saved == InPlace::Saved && boot.openActiveCheckpointReader(checkpoint);
				FinishDedicatedCoopSaves(open ? &checkpoint : nullptr);
				return;
			}
			// Everybody wants the older game: it does not wait for a save of this one.
			if (!agreed) return;
			DropDedicatedCoopSaves(L"The game could not be saved before the older one is loaded.");
		}
		if (!agreed)
		{
			autosaveWhenDue(context);
			return;
		}
		// Where they are now stays in the list, when it can be saved at this moment.
		const CoopKeptGame game = *agreed;
		const std::filesystem::path file = DedicatedCoopSaveFile(game);
		EndDedicatedCoopShop("an older game is loaded");
		if (checkpointInPlace(context) == InPlace::Saved) keepAutoSave();
		if (fatal) return;
		const auto published = boot.publishOlderSave(file, game.size, game.sha256, game.worldMinutes);
		if (!published)
		{
			std::fprintf(stderr, "[dedicated] the older save was not taken: %s: %s\n",
				DedicatedCampaignBootErrorName(published.error), CampaignBootDetail(published));
			if (boot.state() == DedicatedCampaignBootState::Poisoned)
				fail(DedicatedCoopRuntimeError::CheckpointFailed, "checkpoint.older-save",
					DedicatedCampaignBootErrorName(published.error), CampaignBootDetail(published));
			else CancelDedicatedCoopLoad(L"The older game could not be loaded: you play on.");
			return;
		}
		// The campaign's newest save is the older game now. This process holds the other
		// one: it ends without saving and starts again from there (sgp.cpp).
		std::printf("[dedicated] older save taken from place %u at world minute %llu; the server starts again\n",
			static_cast<unsigned>(game.shown.slot), static_cast<unsigned long long>(game.worldMinutes));
		std::fflush(stdout);
		startsAgain = true;
		gfProgramIsRunning = FALSE;
	}
	bool startsAgain = false;

	// The server's own save, as stock saves by itself every few hours: once per
	// --checkpoint-autosave-seconds (ten minutes by default), wherever the players are, and
	// they play on. A moment that allows none is tried again a second later.
	// Once more when nobody is left in a sector: what they did there is safe then.
	Clock::time_point nextAutosaveTry{};
	bool triedAlone = true;
	void autosaveWhenDue(GameContext& context) noexcept
	{
		const auto now = Clock::now();
		const bool alone = leftAlone() && !std::exchange(triedAlone, true);
		if (!alone && (now - lastCheckpoint < autosaveInterval || now < nextAutosaveTry)) return;
		nextAutosaveTry = now + std::chrono::seconds(1);
		const InPlace saved = checkpointInPlace(context);
		if (fatal || saved == InPlace::NotNow) return;
		if (saved == InPlace::Failed)
		{
			nextAutosaveTry = now + autosaveInterval;
			ScreenMsg(FONT_MCOLOR_LTRED, MSG_INTERFACE,
				L"%s", L"The server could not save the campaign (is its disk full?). The last save is still good.");
			return;
		}
		keepAutoSave();
		std::printf("[dedicated] autosave committed at world minute %u; everybody plays on\n",
			static_cast<unsigned>(GetWorldTotalMin()));
		std::fflush(stdout);
	}

	// Stock's pause by the player (S5c): set by the time leader's PlayerPause,
	// with the compression mode time ran at (X0: it was stopped).
	bool playerPaused = false;
	UINT32 playerPauseResume = TIME_COMPRESS_X0;

	// Every order is carried out and no message of a player waits here. What is
	// still on its way to them is no obstacle: over a slow line something always
	// is while anybody walks, and over a dead one for two minutes. A fresh
	// baseline replaces it, and a connection that closes takes nothing along that
	// the next one does not bring again.
	bool ordersSettled() const noexcept
	{
		return tactical != nullptr && tacticalCommandsDrained() &&
			(tacticalContext == nullptr || tacticalContext->runtimeMessages().queued() == 0) &&
			tactical->server.drainState().ordersSettled();
	}

	// The answers to the players' last campaign orders are on their way.
	bool campaignAnswersSent() noexcept
	{
		const auto& deliveries = campaignActionAuthority.deliveries();
		if (std::none_of(deliveries.begin(), deliveries.end(),
			[](const auto& delivery) noexcept { return delivery.pending; }))
		{
			campaignAnswerHeldSince = {};
			return true;
		}
		const auto now = Clock::now();
		if (campaignAnswerHeldSince == Clock::time_point{}) campaignAnswerHeldSince = now;
		return now - campaignAnswerHeldSince >= CampaignAnswerGrace;
	}

	bool reconcileWorldParticipants() noexcept
	{
		if (tactical == nullptr) return true;
		std::array<CoopSession::FullEngineCoopAuthenticatedPeer,
			CoopSession::MaximumAuthorityPeers> peers{};
		const std::size_t authenticatedCount =
			tactical->listener.authenticatedPeers(peers);
		std::array<CoopSession::PeerIdentity,
			CoopSession::MaximumCoopTacticalSessionPeers> ready{};
		const std::size_t readyCount =
			tactical->server.campaignReadyPeers(ready);
		std::array<CoopSession::PeerIdentity,
			CoopSession::MaximumCoopTacticalSessionPeers> eligible{};
		std::size_t eligibleCount = 0;
		for (std::size_t index = 0; index < authenticatedCount; ++index)
		{
			if (std::find(ready.begin(), ready.begin() + readyCount,
					peers[index].peerIdentity) == ready.begin() + readyCount)
				continue;
			eligible[eligibleCount++] = peers[index].peerIdentity;
		}

		std::array<CoopSession::PeerIdentity,
			CoopSession::MaximumCoopTacticalSessionPeers> staged{};
		std::size_t stagedCount = 0;
		const CoopSession::CoopWorldParticipantPolicyResult result =
			CoopSession::GrowCoopWorldParticipants(
				worldParticipantCount == 0 ? nullptr : worldParticipants.data(),
				worldParticipantCount,
				eligibleCount == 0 ? nullptr : eligible.data(), eligibleCount,
				!assignmentsPublished || ordersSettled(),
				staged, stagedCount);
		switch (result)
		{
			case CoopSession::CoopWorldParticipantPolicyResult::Unchanged:
			case CoopSession::CoopWorldParticipantPolicyResult::
				DeferredUntilFreshBaseline:
				return true;
			case CoopSession::CoopWorldParticipantPolicyResult::Published:
				worldParticipants = staged;
				worldParticipantCount = stagedCount;
				worldParticipantsSelected = stagedCount != 0;
				return true;
			case CoopSession::CoopWorldParticipantPolicyResult::InvalidCurrentSet:
			case CoopSession::CoopWorldParticipantPolicyResult::InvalidReadySet:
			case CoopSession::CoopWorldParticipantPolicyResult::CapacityReached:
				fail(DedicatedCoopRuntimeError::TacticalSessionFailed,
					"tactical.participants", WorldParticipantResultName(result));
				return false;
		}
		fail(DedicatedCoopRuntimeError::TacticalSessionFailed,
			"tactical.participants", WorldParticipantResultName(result));
		return false;
	}

	bool stageCurrentWorld(const TacticalWorldSnapshot& snapshot, bool& assignmentsDeferred) noexcept
	{
		assignmentsDeferred = false;
		if (tactical == nullptr || !tactical->server.worldActive()) return true;
		if (!reconcileWorldParticipants()) return false;

		std::array<CoopSession::CoopTacticalActorAssignment,
			CoopSession::MaximumCoopTacticalAssignments> assignments{};
		std::size_t assignmentCount = 0;
		if (worldParticipantsSelected)
		{
			DedicatedCoopTacticalActorList actors{};
			std::size_t actorCount = 0;
			if (!tactical->host.collectControllableActors(actors, actorCount) ||
				actorCount > assignments.size())
			{
				fail(DedicatedCoopRuntimeError::TacticalSessionFailed,
					"tactical.actor-capture",
					actorCount > assignments.size()
						? "controllable actor capacity reached"
						: "controllable actor capture failed");
				return false;
			}
			// A player offline past the grace is left out of the deal, so the
			// ledger lends their mercs to the players who are here; they get them
			// back when they return.
			std::array<bool, CoopSession::MaximumCoopTacticalSessionPeers> online{};
			for (std::size_t index = 0; index < worldParticipantCount; ++index)
			{
				CoopSession::FullEngineCoopTacticalPeerCommandState state;
				online[index] = tactical->server.peerCommandState(worldParticipants[index], state) && state.connected;
			}
			std::array<CoopSession::PeerIdentity, CoopSession::MaximumCoopTacticalSessionPeers> dealtPeers{};
			const std::size_t dealtCount = offlineParticipants.select(worldParticipants.data(),
				worldParticipantCount, online.data(), Clock::now(), OfflineLendGrace, dealtPeers);
			if (worldParticipantCount - dealtCount != reportedLeftOut)
			{
				std::printf(worldParticipantCount - dealtCount > reportedLeftOut
					? "[dedicated] an offline player's mercs are lent to the players here (%zu left out)\n"
					: "[dedicated] a returning player takes back their mercs (%zu left out)\n",
					worldParticipantCount - dealtCount);
				std::fflush(stdout);
				reportedLeftOut = worldParticipantCount - dealtCount;
			}
			// Stable owners: a merc going down, getting up, arriving or leaving
			// never re-deals anyone else's mercs.
			const CoopSession::CoopActorAssignmentPolicyResult built =
				actorOwnership.assign(
				dealtPeers.data(), dealtCount,
				actors.data(), actorCount, assignments, assignmentCount);
			if (built != CoopSession::CoopActorAssignmentPolicyResult::Success)
			{
				fail(DedicatedCoopRuntimeError::TacticalSessionFailed,
					"tactical.actor-assignments",
					ActorAssignmentResultName(built));
				return false;
			}
			if (actorOwnership.joinShares() != reportedJoinShares)
			{
				std::printf("[dedicated] a joining player took over %zu merc(s)\n",
					actorOwnership.joinShares() - reportedJoinShares);
				std::fflush(stdout);
				reportedJoinShares = actorOwnership.joinShares();
			}
		}

		bool assignmentsChanged = !assignmentsPublished ||
			assignmentCount != publishedAssignmentCount;
		for (std::size_t index = 0;
			!assignmentsChanged && index < assignmentCount; ++index)
		{
			assignmentsChanged =
				publishedAssignments[index].actor != assignments[index].actor ||
				publishedAssignments[index].peerIdentity !=
					assignments[index].peerIdentity;
		}
		if (assignmentsChanged)
		{
			const CoopSession::FullEngineCoopTacticalServerResult assigned =
				tactical->server.replaceAssignments(
					assignmentCount == 0 ? nullptr : assignments.data(),
					assignmentCount);
			// Retained commands keep the ownership under which they were
			// admitted until their terminal outcome. Retry the new assignment
			// set on the next observation; do not publish a replacement baseline
			// or advance the local assignment bookkeeping while it is deferred.
			if (assigned == CoopSession::FullEngineCoopTacticalServerResult::Busy)
			{
				assignmentsDeferred = true;
				return true;
			}
			if (assigned !=
				CoopSession::FullEngineCoopTacticalServerResult::Success)
			{
				fail(DedicatedCoopRuntimeError::TacticalSessionFailed,
					"tactical.assignment-publish",
					TacticalServerResultName(assigned));
				return false;
			}
			publishedAssignments = assignments;
			publishedAssignmentCount = assignmentCount;
			assignmentsPublished = true;
		}

		std::array<CoopSession::PeerIdentity,
			CoopSession::MaximumCoopTacticalSessionPeers> peersNeedingBaseline{};
		if (tactical->server.peersNeedingBaseline(peersNeedingBaseline) == 0)
			return true;
		const CoopSession::FullEngineCoopTacticalServerResult staged =
			tactical->server.stageBaselines(snapshot);
		if (staged !=
			CoopSession::FullEngineCoopTacticalServerResult::Success)
		{
			fail(DedicatedCoopRuntimeError::TacticalReplicationFailed,
				"tactical.baseline-stage", TacticalServerResultName(staged));
			return false;
		}
		return true;
	}

	bool beginWorldDrain() noexcept
	{
		EndDedicatedCoopShop("the sector is left");
		if (tactical == nullptr || !tactical->server.worldActive()) return true;
		if (worldDraining) return true;
		const bool tacticalMissionActive =
			starterMission == StarterMissionState::WaitingForControllableActor ||
			starterMission == StarterMissionState::Playable ||
			starterMission == StarterMissionState::PeacefulTactical ||
			starterMission == StarterMissionState::ReturningToStrategic;
		if (DedicatedCoopWorldDrainRequiresStrategicCheckpoint(
				postCombatReturnArmed, tacticalMissionActive))
		{
			// Victory normally reaches the explicit return path below. Defeat is
			// different: native JA2 unloads the world asynchronously, so the
			// vanished observer publication is the first committed boundary the
			// runtime can use. Preserve the strategic mutations with the same
			// drain/checkpoint barrier used by victory.
			holdAdmissionAfterWorldDrain = true;
		}
		worldDraining = true;
		if (!stopAdmissionAndReconcile(100)) return false;
		const CoopSession::FullEngineCoopTacticalServerResult retired =
			tactical->server.discardInboundAfterTransportStop();
		if (retired ==
			CoopSession::FullEngineCoopTacticalServerResult::Success)
			return true;
		fail(DedicatedCoopRuntimeError::TacticalSessionFailed,
			"tactical.world-drain-input", TacticalServerResultName(retired));
		return false;
	}

	bool stopAdmissionForPostCombatReturn() noexcept
	{
		EndDedicatedCoopShop("the sector is left");
		if (tactical == nullptr || !tactical->server.worldActive())
		{
			fail(DedicatedCoopRuntimeError::MissionReturnFailed,
				"mission.return-freeze", "tactical world is not active");
			return false;
		}
		if (!stopAdmissionAndReconcile(100)) return false;
		const CoopSession::FullEngineCoopTacticalServerResult retired =
			tactical->server.discardInboundAfterTransportStop();
		if (retired ==
			CoopSession::FullEngineCoopTacticalServerResult::Success)
		{
			return true;
		}
		fail(DedicatedCoopRuntimeError::TacticalSessionFailed,
			"tactical.return-input", TacticalServerResultName(retired));
		return false;
	}

	bool tryFinishWorldDrain(GameContext& context) noexcept
	{
		if (!worldDraining || tactical == nullptr) return true;
		(void)tactical->host.flushPendingReceipts();
		const TacticalCommandInboxSummary commandSummary =
			GetJa2TacticalCommandService().summary();
		const Ja2TacticalCommandHostDiagnostics diagnostics =
			GetJa2TacticalCommandHostDiagnostics();
		// The ordinary inbound path is skipped while the world drains. Keep its
		// deterministic pending-command frame bound advancing here so a lost
		// engine result cannot hold teardown (and the next admission epoch) forever.
		const CoopSession::FullEngineCoopTacticalServerPumpResult recoveryPump =
			tactical->server.pumpInbound(diagnostics.simulationTick);
		if (recoveryPump.result !=
				CoopSession::FullEngineCoopTacticalServerResult::Success &&
			recoveryPump.result !=
				CoopSession::FullEngineCoopTacticalServerResult::NoWorld &&
			recoveryPump.result !=
				CoopSession::FullEngineCoopTacticalServerResult::InputRejected &&
			recoveryPump.result !=
				CoopSession::FullEngineCoopTacticalServerResult::TransportBackpressured)
		{
			fail(DedicatedCoopRuntimeError::TacticalSessionFailed,
				"tactical.world-drain-command",
				TacticalServerResultName(recoveryPump.result),
				TacticalPumpDetail(recoveryPump));
			return false;
		}
		if (commandSummary.pending != 0 || diagnostics.pendingReceipts != 0 ||
			diagnostics.pendingDeferredCancellations != 0 ||
			diagnostics.trackedCommands != 0 ||
			context.runtimeMessages().queued() != 0)
			return true;
		if (!tactical->host.endWorld()) return true;
		(void)tactical->host.flushPendingReceipts();

		const CoopSession::FullEngineCoopTacticalServerPumpResult flushed =
			tactical->server.flushOutbound();
		if (flushed.backpressured || flushed.result ==
			CoopSession::FullEngineCoopTacticalServerResult::TransportBackpressured)
			return true;
		if (flushed.result !=
			CoopSession::FullEngineCoopTacticalServerResult::Success)
		{
			fail(DedicatedCoopRuntimeError::TacticalReplicationFailed,
				"tactical.world-drain-flush",
				TacticalServerResultName(flushed.result),
				TacticalPumpDetail(flushed));
			return false;
		}
		const CoopSession::FullEngineCoopTacticalServerDrainState drain =
			tactical->server.drainState();
		if (drain.inboundMessages != 0 || !drain.receiptObligationsCleared())
			return true;
		const CoopSession::FullEngineCoopTacticalServerResult ended =
			tactical->server.endWorld();
		if (ended == CoopSession::FullEngineCoopTacticalServerResult::PendingInput ||
			ended == CoopSession::FullEngineCoopTacticalServerResult::PendingReceipts ||
			ended ==
				CoopSession::FullEngineCoopTacticalServerResult::TransportBackpressured)
			return true;
		if (ended != CoopSession::FullEngineCoopTacticalServerResult::Success)
		{
			fail(DedicatedCoopRuntimeError::TacticalSessionFailed,
				"tactical.world-end", TacticalServerResultName(ended));
			return false;
		}
		(void)tactical->server.takeTransportRestartRequired();
		observedWorldGeneration = 0;
		observedRevision = 0;
		publishedAssignments = {};
		publishedAssignmentCount = 0;
		assignmentsPublished = false;
		worldParticipants = {};
		worldParticipantCount = 0;
		worldParticipantsSelected = false;
		actorOwnership.beginWorld();
		worldDraining = false;
		postCombatReturnArmed = false;
		retreatPending = hidingPending = false;
		DropDedicatedCoopHiding();
		if (holdAdmissionAfterWorldDrain)
		{
			holdAdmissionAfterWorldDrain = false;
			postCombatCheckpointDeadline = Clock::now() + PostCombatCheckpointTimeout;
			starterMission = StarterMissionState::WaitingForStrategicCheckpoint;
			return true;
		}
		return startAdmission();
	}

	bool updateObservedWorld(
		const TacticalWorldPublicationView& publication) noexcept
	{
		if (tactical == nullptr || !publication || publication.snapshot == nullptr)
			return true;
		const std::uint64_t generation = publication.snapshot->epoch();
		const std::uint64_t turnSerial = publication.snapshot->turn().serial;
		if (!tactical->server.worldActive())
		{
			const CoopSession::FullEngineCoopTacticalServerResult begun =
				tactical->server.beginWorld(
					generation, publication.serial, turnSerial);
			if (begun !=
				CoopSession::FullEngineCoopTacticalServerResult::Success)
			{
				fail(DedicatedCoopRuntimeError::TacticalSessionFailed,
					"tactical.world-begin", TacticalServerResultName(begun));
				return false;
			}
			observedWorldGeneration = generation;
			observedRevision = publication.serial;
			publishedAssignments = {};
			publishedAssignmentCount = 0;
			assignmentsPublished = false;
			worldParticipants = {};
			worldParticipantCount = 0;
			worldParticipantsSelected = false;
			actorOwnership.beginWorld();
			return true;
		}
		if (generation != observedWorldGeneration)
			return beginWorldDrain();
		if (publication.serial < observedRevision)
		{
			fail(DedicatedCoopRuntimeError::TacticalReplicationFailed,
				"tactical.observer-order", "observer revision moved backwards");
			return false;
		}
		if (publication.serial == observedRevision) return true;
		if (publication.status != TacticalWorldPublicationStatus::Delta ||
			publication.delta == nullptr || publication.snapshot == nullptr)
		{
			fail(DedicatedCoopRuntimeError::TacticalReplicationFailed,
				"tactical.observer-delta",
				"new observer revision has no delta or resulting snapshot payload");
			return false;
		}
		bool baselineFallbackPublished = false;
		const CoopSession::FullEngineCoopTacticalServerResult published =
			tactical->server.publishDeltaWithBaselineFallback(
				*publication.delta, *publication.snapshot,
				publication.serial, turnSerial,
				&baselineFallbackPublished);
		if (published !=
			CoopSession::FullEngineCoopTacticalServerResult::Success)
		{
			fail(DedicatedCoopRuntimeError::TacticalReplicationFailed,
				"tactical.delta-publish", TacticalServerResultName(published));
			return false;
		}
		if (baselineFallbackPublished)
		{
			std::printf(
				"[dedicated] oversized tactical delta replaced with revision %llu baseline\n",
				static_cast<unsigned long long>(publication.serial));
		}
		observedRevision = publication.serial;
		return true;
	}

	bool stageOwnerInventories(const TacticalWorldSnapshot& snapshot) noexcept
	{
		// One staging implementation (unit-tested in isolation); this wrapper
		// only translates its failure step into the runtime's diagnostics.
		DedicatedCoopOwnerInventoryStageFailure failure =
			DedicatedCoopOwnerInventoryStageFailure::None;
		CoopSession::FullEngineCoopTacticalServerResult stageResult =
			CoopSession::FullEngineCoopTacticalServerResult::Success;
		if (StageDedicatedCoopOwnerInventories(tactical->live, tactical->server,
			snapshot.epoch(), &failure, &stageResult))
			return true;
		const char* detail = "owner inventory staging failed";
		switch (failure)
		{
			case DedicatedCoopOwnerInventoryStageFailure::Context:
				detail = "owner inventory context unavailable"; break;
			case DedicatedCoopOwnerInventoryStageFailure::Assignment:
				detail = "owner inventory assignment missing"; break;
			case DedicatedCoopOwnerInventoryStageFailure::Capture:
			{
				detail = "native inventory capture failed";
				const auto& inventory = tactical->live.inventoryAuthority();
				std::printf("[dedicated] inventory capture refused: step=%s; actor=%u:%u; grid=%d\n",
					inventory.refusedStep(), static_cast<unsigned>(inventory.refusedActor().slot),
					static_cast<unsigned>(inventory.refusedActor().incarnation),
					static_cast<int>(inventory.refusedGrid()));
				std::fflush(stdout);
				break;
			}
			case DedicatedCoopOwnerInventoryStageFailure::Stage:
				detail = TacticalServerResultName(stageResult); break;
			case DedicatedCoopOwnerInventoryStageFailure::None: break;
		}
		fail(DedicatedCoopRuntimeError::TacticalReplicationFailed,
			"tactical.owner-inventory", detail);
		return false;
	}

	// As in PrepareGameFrame: native frames stand still until a player answers.
	static bool nativeFramesHeld() noexcept
	{
		return DedicatedCoopSurrenderPending() || DedicatedCoopBattleNoticePending() || DedicatedCoopMeanwhilePending() ||
			DedicatedCoopNpcQuestionPending() || DedicatedCoopPlayersPaused();
	}

	// A player's pause ends with whoever goes on, and by itself with the sector it
	// was in, or when only the running game can bring somebody back or let them go.
	bool pauseKeepsSomebodyOut = false;
	// Others than the campaign was saved with. The players are told once.
	bool contentChanged = false;
	// The server's own pause, as stock's game stands still while nobody plays it. It ends as
	// soon as somebody connects, so that the running game can hand them their mercs.
	std::chrono::steady_clock::time_point nobodySince{};
	bool stopAsked = false;
	bool leftAlone() const noexcept
	{
		return DedicatedCoopPlayersPaused() && CoopSession::IsZero(DedicatedCoopPlayerPause().by());
	}
	void pauseWithoutPlayers() noexcept
	{
		const bool sector = IsJa2TacticalWorldLoaded() && !worldDraining && !returnToMapRequested &&
			(starterMission == StarterMissionState::Playable || starterMission == StarterMissionState::PeacefulTactical);
		if (!sector || stopAsked || tactical == nullptr || tactical->listener.hasConnections() || nativeFramesHeld())
		{
			nobodySince = {};
			return;
		}
		const auto now = std::chrono::steady_clock::now();
		if (nobodySince == std::chrono::steady_clock::time_point{}) nobodySince = now;
		if (now - nobodySince < NobodyPlaysGrace) return;
		nobodySince = {};
		try { triedAlone = !BeginDedicatedCoopPlayerPause({}, {}); }
		catch (...) {}
	}
	void servePlayerPause() noexcept
	{
		if (!DedicatedCoopPlayersPaused()) return;
		if (leftAlone() && tactical != nullptr && tactical->listener.hasConnections())
			return EndDedicatedCoopPlayerPause("somebody is back");
		if (worldDraining || !IsJa2TacticalWorldLoaded() || (starterMission != StarterMissionState::Playable &&
			starterMission != StarterMissionState::PeacefulTactical)) EndDedicatedCoopPlayerPause("the sector is left");
		else DedicatedCoopPlayerPauseHoldsUp(pauseKeepsSomebodyOut || (selfRetirementActive && !tacticalCommandsDrained()));
	}

	// Then, and while a player thinks about an interrupt, what an order started
	// earlier cannot end.
	static bool gameWaitsForPlayers() noexcept
	{
		return nativeFramesHeld() || (IsJa2TacticalWorldLoaded() &&
			CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::Active);
	}

	bool pumpTactical(GameContext& context, DedicatedCoopRuntime& runtime) noexcept
	{
		if (tactical == nullptr || !admissionConfigured) return true;
		tactical->server.holdPendingCommandDeadlines(gameWaitsForPlayers());
		const Ja2TacticalWorldObserverDiagnostics observerDiagnostics =
			GetJa2TacticalWorldObserverDiagnostics();
		switch (observerDiagnostics.lastUpdate)
		{
			case TacticalWorldObserverUpdateResult::PublishedBaseline:
			case TacticalWorldObserverUpdateResult::PublishedDelta:
			case TacticalWorldObserverUpdateResult::Unchanged:
			case TacticalWorldObserverUpdateResult::SourceUnavailable:
				break;
			case TacticalWorldObserverUpdateResult::SourceCapacityReached:
			case TacticalWorldObserverUpdateResult::SourceAllocationFailure:
			case TacticalWorldObserverUpdateResult::SourceAdapterFailure:
			case TacticalWorldObserverUpdateResult::InvalidSnapshot:
			case TacticalWorldObserverUpdateResult::ActorCapacityReached:
			case TacticalWorldObserverUpdateResult::DoorCapacityReached:
			case TacticalWorldObserverUpdateResult::EventCapacityReached:
			case TacticalWorldObserverUpdateResult::AllocationFailure:
			case TacticalWorldObserverUpdateResult::SerialExhausted:
			{
				// latest() deliberately retains its last good value on capture/diff
				// failure. Never pair a newly completed command with that stale
				// publication: stop the session before any receipt can cross the wire.
				const char* const detail = observerDiagnostics.lastUpdate ==
					TacticalWorldObserverUpdateResult::SourceAdapterFailure
					? Ja2TacticalWorldCaptureFailureName(
						GetJa2TacticalWorldAdapter().lastCaptureFailure())
					: "none";
				fail(DedicatedCoopRuntimeError::TacticalReplicationFailed,
					"tactical.observer",
					ObserverUpdateResultName(observerDiagnostics.lastUpdate),
					detail);
				return false;
			}
		}
		const TacticalWorldPublicationView publication =
			GetJa2TacticalWorldObserverService().latest();
		if (!publication && tactical->server.worldActive() &&
			!beginWorldDrain())
			return false;
		if (worldDraining) return tryFinishWorldDrain(context);
		if (!updateObservedWorld(publication)) return false;
		if (worldDraining) return tryFinishWorldDrain(context);
		// The observer's new revision must be published before a terminal command
		// receipt is recorded. The server then sends that delta before the receipt,
		// so a client never unlocks input against state it has not yet applied.
		(void)tactical->host.flushPendingReceipts();
		if (selfRetirementActive)
			return finishSelfRetirementAtBoundary();

		tactical->listener.poll();
		if (!captureSelfRetirementRequest()) return false;
		if (selfRetirementActive)
			return finishSelfRetirementAtBoundary();
		if (!reconcileCampaignPeersAndGateTactical()) return false;
		pauseStrategicTimeWithoutLeader();
		if (!publishCampaignStatus() || !publishCampaignGroups() || !publishCampaignTeam() || !publishRevealedRooms() || !publishLamps() || !publishCampaignEconomyAndQuotes() || !publishCampaignMap() || !publishConversation() ||
			!publishExitGrids() ||
			!publishMessageLog() || !reconcileCampaignTimePeers() ||
			!reconcileCampaignActionPeers() || !reconcileCampaignHirePeers() || !pumpCampaignInboundAndOutbound(runtime))
			return false;
		// A resync in this FIFO can remove readiness too. Never auto-resume on
		// reconnect or overwrite a native event pause on a later frame.
		pauseStrategicTimeWithoutLeader();
		if (!publishCampaignStatus() || !publishCampaignGroups() || !publishCampaignTeam() || !publishRevealedRooms() || !publishLamps() || !publishCampaignEconomyAndQuotes() || !publishCampaignMap() || !publishConversation() ||
			!publishExitGrids() ||
			!publishMessageLog() || !flushCampaignTimeResults() || !flushCampaignActionResults() || !flushCampaignHireResults() ||
			!publishBook())
			return false;
		const CoopSession::FullEngineCoopTacticalServerResult reconciled =
			tactical->server.reconcilePeers();
		if (reconciled !=
			CoopSession::FullEngineCoopTacticalServerResult::Success)
		{
			fail(DedicatedCoopRuntimeError::TacticalSessionFailed,
				"tactical.peer-reconcile", TacticalServerResultName(reconciled));
			return false;
		}
		bool assignmentsDeferred = false;
		if (publication && tactical->server.worldActive() &&
			!stageCurrentWorld(*publication.snapshot, assignmentsDeferred))
			return false;
		pauseKeepsSomebodyOut = assignmentsDeferred;
		const bool played = tactical->server.worldActive() && !DedicatedCoopPlayersPaused();
		if (played && !assignmentsDeferred) passInterruptsForOfflineOwners();
		if (played && !assignmentsDeferred) watchInterruptPlayer();
		if (played) endTurnWhenNobodyCanAct();
		if (assignmentsDeferred)
		{
			// An old assignment may name an actor that has just left the world.
			// Do not capture that actor's inventory or flush staged terminal
			// receipts against old inventories. Native work progresses outside
			// this network pump; retain its bounded watchdog while waiting for
			// the next observation to publish the new ownership/baseline set.
			const auto deferred = tactical->server.pumpPendingCommandDeadlines();
			if (deferred.result != CoopSession::FullEngineCoopTacticalServerResult::Success)
			{
				fail(DedicatedCoopRuntimeError::TacticalSessionFailed,
					"tactical.assignment-wait", TacticalServerResultName(deferred.result),
					TacticalPumpDetail(deferred));
				return false;
			}
			return true;
		}
		// Inventory can change without a public actor delta (reserve slots).
		// Stage its own revision every committed boundary, before inbound stale
		// checks and before any resulting terminal receipt can cross the wire.
		// Native work has committed and its public revision is staged. Capture
		// carried contents even when that public revision was unchanged: private
		// resources/metadata can change independently. pumpInbound also flushes,
		// so this barrier must precede it as well as the explicit outbound flush.
		if (publication && tactical->server.worldActive() &&
			!stageOwnerInventories(*publication.snapshot))
			return false;

		const Ja2TacticalCommandHostDiagnostics diagnostics =
			GetJa2TacticalCommandHostDiagnostics();
		const CoopSession::FullEngineCoopTacticalServerPumpResult pumped =
			tactical->server.pumpInbound(diagnostics.simulationTick);
		if (pumped.result !=
				CoopSession::FullEngineCoopTacticalServerResult::Success &&
			pumped.result !=
				CoopSession::FullEngineCoopTacticalServerResult::NoWorld &&
			pumped.result !=
				CoopSession::FullEngineCoopTacticalServerResult::InputRejected &&
			pumped.result !=
				CoopSession::FullEngineCoopTacticalServerResult::ExecutionBackpressured &&
			pumped.result !=
				CoopSession::FullEngineCoopTacticalServerResult::TransportBackpressured)
		{
			fail(DedicatedCoopRuntimeError::TacticalSessionFailed,
				"tactical.inbound", TacticalServerResultName(pumped.result),
				TacticalPumpDetail(pumped));
			return false;
		}
		(void)tactical->host.flushPendingReceipts();
		if (tactical->server.worldActive())
		{
			const CoopSession::FullEngineCoopTacticalServerPumpResult flushed =
				tactical->server.flushOutbound();
			if (flushed.result !=
					CoopSession::FullEngineCoopTacticalServerResult::Success &&
				flushed.result !=
					CoopSession::FullEngineCoopTacticalServerResult::TransportBackpressured)
			{
				fail(DedicatedCoopRuntimeError::TacticalReplicationFailed,
					"tactical.outbound", TacticalServerResultName(flushed.result),
					TacticalPumpDetail(flushed));
				return false;
			}
		}
		return true;
	}

	bool destroyTacticalComposition() noexcept
	{
		if (tactical == nullptr) return true;
		tactical->listener.stop(0);
		const bool campaignEnded = endCampaignSync();
		if (tactical->server.active() && !tactical->server.worldActive())
			(void)tactical->server.endEpoch();
		if (!campaignEnded)
		{
			fail(DedicatedCoopRuntimeError::CampaignSyncFailed,
				"tactical-composition.campaign-sync",
				CampaignSyncServerResultName(lastCampaignSyncResult));
			return false;
		}
		if (tacticalSinkRegistered && tacticalContext != nullptr)
		{
			const RuntimeMessageSinkRegistrationError removed =
				tacticalContext->runtimeMessages().removeSink(tactical->host);
			if (removed ==
				RuntimeMessageSinkRegistrationError::DispatchInProgress)
			{
				fail(DedicatedCoopRuntimeError::TacticalCompositionFailed,
					"tactical-composition.sink-remove",
					"runtime message sink is still dispatching");
				return false;
			}
			if (removed != RuntimeMessageSinkRegistrationError::None &&
				removed != RuntimeMessageSinkRegistrationError::NotFound)
			{
				fail(DedicatedCoopRuntimeError::TacticalCompositionFailed,
					"tactical-composition.sink-remove",
					"runtime message sink removal failed");
				return false;
			}
			tacticalSinkRegistered = false;
		}
		tactical->router.unbind();
		delete tactical;
		tactical = nullptr;
		tacticalContext = nullptr;
		return true;
	}

	bool detachTacticalComposition() noexcept
	{
		UnbindDedicatedCoopArrivalState(arrivalDecisions);
		if (destroyTacticalComposition()) return true;
		// A sink that is still inside RuntimeMessageBus dispatch cannot be
		// destroyed safely.  This is an exceptional process-exit path: stop its
		// transport, deliberately abandon the composition, and sever every
		// pointer the later campaign-lease boundary could otherwise dereference
		// after GameContext has gone away.
		if (tactical != nullptr) tactical->listener.stop(0);
		tactical = nullptr;
		tacticalContext = nullptr;
		tacticalSinkRegistered = false;
		if (!fatal)
			fail(DedicatedCoopRuntimeError::TacticalCompositionFailed,
				"tactical-composition.detach",
				"tactical composition teardown failed");
		else
		{
			gfDedicatedServerProcessFailed = TRUE;
			gfProgramIsRunning = FALSE;
		}
		return false;
	}

	DedicatedCampaignBoot boot;
	DedicatedCoopArrivalState arrivalDecisions;
	DedicatedCoopSurrenderState surrenderDecision;
	DedicatedCoopBattleNoticeState battleNotice;
	DedicatedCoopMeanwhileState meanwhile;
	DedicatedCoopAttackState nativeAttack;
	std::uint64_t lastArrivalDecisionLogged = 0;
	// Same value type the checkpoint-evidence capture consumes.
	using CampaignStatusDelivery = DedicatedCampaignObservationDelivery;
	CoopSession::CoopCampaignStatusLedger campaignStatusLedger;
	CoopSession::CoopCampaignGroupsLedger campaignGroupsLedger;
	const char* lastCampaignGroupsDiagnostic = nullptr;
	std::array<CampaignStatusDelivery, CoopSession::MaximumAuthorityPeers> campaignGroupsDeliveries{};
	CoopSession::CoopCampaignTeamLedger campaignTeamLedger;
	const char* lastCampaignTeamDiagnostic = nullptr;
	std::array<CampaignStatusDelivery, CoopSession::MaximumAuthorityPeers> campaignTeamDeliveries{};
	CoopSession::CoopCampaignTeamBytes campaignTeamBytes{};
	std::size_t campaignTeamSize = 0;
	std::uint64_t campaignTeamEncodedRevision = 0;
	CoopSession::CoopCampaignMapLedger campaignMapLedger;
	const char* lastCampaignMapDiagnostic = nullptr;
	std::array<CampaignStatusDelivery, CoopSession::MaximumAuthorityPeers> campaignMapDeliveries{};
	CoopSession::CoopCampaignMapBytes campaignMapBytes{};
	std::size_t campaignMapSize = 0;
	std::uint64_t campaignMapEncodedRevision = 0;
	CoopSession::CoopCampaignTimeAuthority campaignTimeAuthority;
	CoopSession::CoopCampaignActionAuthority campaignActionAuthority;
	CoopSession::CoopCampaignHireAuthority campaignHireAuthority;
	CoopSession::CoopCampaignEconomyLedger campaignEconomyLedger;
	CoopSession::CoopCampaignAimQuotesLedger campaignQuotesLedger;
	CoopSession::CoopConversationLedger conversationLedger;
	CoopSession::CoopConversationWatch conversationWatch;
	std::array<CampaignStatusDelivery, CoopSession::MaximumAuthorityPeers> conversationDeliveries{};
	CoopSession::CoopMessageLogLedger messageLogLedger;
	std::array<CampaignStatusDelivery, CoopSession::MaximumAuthorityPeers> messageLogDeliveries{};
	CoopSession::CoopMessageLogBytes messageLogBytes{};
	std::size_t messageLogSize = 0;
	std::uint64_t messageLogEncodedRevision = 0;
	// The live exit-grid table (about 48 KB each: members, never stack locals).
	CoopSession::CoopExitGridsLedger exitGridsLedger;
	CoopSession::CoopExitGrids exitGridsCapture;
	std::array<CampaignStatusDelivery, CoopSession::MaximumAuthorityPeers> exitGridsDeliveries{};
	CoopSession::CoopExitGridsBytes exitGridsBytes{};
	std::size_t exitGridsSize = 0;
	std::uint64_t exitGridsEncodedRevision = 0;
	const char* lastExitGridsDiagnostic = nullptr;
	CoopSession::CoopRevealedRoomsLedger revealedRoomsLedger;
	CoopSession::CoopRevealedRooms revealedRoomsCapture;
	std::array<CampaignStatusDelivery, CoopSession::MaximumAuthorityPeers> revealedRoomsDeliveries{};
	CoopSession::CoopRevealedRoomsBytes revealedRoomsBytes{};
	std::size_t revealedRoomsSize = 0;
	std::uint64_t revealedRoomsEncodedRevision = 0;
	const char* lastRevealedRoomsDiagnostic = nullptr;
	CoopSession::CoopBookServer book;
	unsigned strangeBookOrders = 0;
	CoopSession::CoopLampsLedger lampsLedger;
	CoopSession::CoopLamps lampsCapture;
	std::array<CampaignStatusDelivery, CoopSession::MaximumAuthorityPeers> lampsDeliveries{};
	CoopSession::CoopLampsBytes lampsBytes{};
	std::size_t lampsSize = 0;
	std::uint64_t lampsEncodedRevision = 0;
	const char* lastLampsDiagnostic = nullptr;
	std::uint32_t conversation = 0, lastConversation = 0;
	CoopSession::PeerIdentity conversationInitiator{};
	bool talkPanelWasOpen = false;
	std::uint32_t talkPanelParties = 0;
	const char* lastCampaignEconomyDiagnostic = nullptr;
	const char* lastCampaignQuotesDiagnostic = nullptr;
	std::array<CampaignStatusDelivery, CoopSession::MaximumAuthorityPeers> campaignEconomyDeliveries{}, campaignQuotesDeliveries{};
	std::array<CampaignStatusDelivery, CoopSession::MaximumAuthorityPeers> campaignStatusDeliveries{};
	CoopSession::OsAdmissionTokenSource tokens;
	TacticalComposition* tactical = nullptr;
	GameContext* tacticalContext = nullptr;
	DedicatedServerOptions options;
	DedicatedCampaignBootResult campaignResult;
	DedicatedCoopRuntimeError error = DedicatedCoopRuntimeError::None;
	CoopRuntimeFailureDiagnostic failureDiagnostic;
	DedicatedCoopCampaignEntry entry = DedicatedCoopCampaignEntry::None;
	DedicatedCheckpointEligibilityReason lastEligibility =
		DedicatedCheckpointEligibilityReason::None;
	CoopSession::FullEngineCoopCampaignSyncServerResult
		lastCampaignSyncResult =
			CoopSession::FullEngineCoopCampaignSyncServerResult::Success;
	CoopSession::RuntimeCompatibilityFingerprint admissionFingerprint;
	CoopSession::ContentManifestSha256 contentManifest{};
	// What builds up to alpha5 made of the same files; only a campaign started
	// with it is compared with it, and no client hears of it.
	CoopSession::CoopCampaignIdentitySha256 campaignIdentity{};
	std::array<CoopSession::PeerIdentity,
		CoopSession::MaximumCoopTacticalSessionPeers> worldParticipants{};
	std::array<CoopSession::CoopTacticalActorAssignment,
		CoopSession::MaximumCoopTacticalAssignments> publishedAssignments{};
	CoopSession::CoopOfflineInterruptGuard offlineInterrupt{OfflineInterruptGrace};
	// A player who is here but does nothing (CoopIdleWatch.h).
	CoopSession::CoopIdleWatch interruptWatch, timeLeaderWatch;
	std::uint64_t timeLeaderRequests = 0;
	std::chrono::seconds checkpointInterval{300};
	std::chrono::seconds autosaveInterval{600};
	Clock::time_point lastCheckpoint{};
	Clock::time_point nextCheckpointAttempt{};
	Clock::time_point starterPeerGatherDeadline{};
	Clock::time_point starterActorArrivalDeadline{};
	Clock::time_point postCombatCheckpointDeadline{};
	// A stop signal in a secured sector: the server returns to the map first.
	Clock::time_point stopReturnDeadline{};
	bool stopReturnActive = false;
	Clock::time_point stopLineDeadline{};
	bool stopLineActive = false;
	// A stop signal in a battle: wait for a quiet player turn, then save it.
	Clock::time_point battleStopDeadline{};
	bool battleStopActive = false;
	bool battleStopReady = false;
	Ja2TacticalBattleCheckpointReason battleStopPolicy = Ja2TacticalBattleCheckpointReason::None;
	DedicatedCheckpointEligibilityReason battleStopEligibility = DedicatedCheckpointEligibilityReason::None;
	std::uint64_t sessionEpoch = 0;
	std::uint64_t observedWorldGeneration = 0;
	std::uint64_t observedRevision = 0;
	std::size_t publishedAssignmentCount = 0;
	std::size_t worldParticipantCount = 0;
	// Each merc's owner for this server run (see CoopActorOwnershipLedger).
	CoopSession::CoopActorOwnershipLedger actorOwnership;
	std::size_t reportedJoinShares = 0;
	CoopSession::CoopOfflineParticipantFilter offlineParticipants;
	// The players of the battle that is autoresolved or placed now, whoever is away included.
	CoopSession::CoopOfflineParticipantFilter offlineInBattle;
	std::vector<CoopSession::PeerIdentity> battlePlayers;
	bool battleDealt = false;
	// Names native dialogue left queued with nobody talking (a stock prompt the
	// server never answers), which would otherwise block every later checkpoint.
	CoopSession::CoopStallWatch dialogueStall;
	// Names a native pause lock (a panel or box the server cannot click) that
	// holds time and every checkpoint.
	CoopSession::CoopStallWatch pauseLockStall;
	// Names and settles an interrupt left pending on the players' turn, which
	// refuses every order they give.
	CoopSession::CoopStallWatch interruptStall;
	// The same for a player's attack that never comes.
	CoopSession::CoopStallWatch attackStall;
	// The players' turn has come with nobody who can act in it.
	CoopSession::CoopStallWatch nobodyTurn;
	std::size_t reportedLeftOut = 0;
	std::size_t minimumControllableActors = 0;
	bool prepared = false;
	bool campaignOpen = false;
	bool entryRequested = false;
	bool campaignEntered = false;
	bool admissionConfigured = false;
	bool tacticalSinkRegistered = false;
	bool contentManifestCaptured = false;
	bool worldParticipantsSelected = false;
	bool assignmentsPublished = false;
	bool worldDraining = false;
	bool postCombatReturnArmed = false;
	bool holdAdmissionAfterWorldDrain = false;
	bool nonLoopbackBindWarningEmitted = false;
	CoopSession::FullEngineCoopSelfRetirementInbound selfRetirement;
	bool selfRetirementActive = false;
	bool fatal = false;
	StarterMissionState starterMission = StarterMissionState::Unprepared;
	// Runtime-scoped identity of the secured sector in PeacefulTactical, and
	// an accepted shared request to return to the strategic map.
	std::uint32_t securedSector = 0;
	std::uint32_t lastSecuredSector = 0;
	bool returnToMapRequested = false;
	Clock::time_point campaignAnswerHeldSince{};
	bool returnWaitLogged = false;
	// The loaded sector was entered peacefully (no battle was won in it).
	bool sectorSecuredByEntry = false;
	bool wasBoxing = false, wonBeforeBoxing = false;
	// The loaded battle is against bloodcats only: it lasts while one is alive, seen or not.
	bool bloodcatBattle = false;
	// An accepted exit-grid traversal: leave through the ordinary return, then
	// relocate the group worldless and enter its destination peacefully.
	bool exitGridPending = false;
	// The pending traversal is the deferred Omerta hideout cutscene; once
	// relocated it owes the stock surface edits and Carlos's welcome.
	bool hideoutTraversal = false;
	// Fatima has opened the trapdoor in A10: stock's edits of that map are owed
	// once it is unloaded, whether or not the squad went down with them.
	bool hideoutSurfaceOwed = false;
	// The sector was secured and an enemy turned up in it: until a fight begins
	// nothing else can prove that it is won again.
	bool reopenedWithoutCombat = false;
	// A script's scene that holds the clock while nobody moves in it.
	std::uint32_t sceneMovement = 0;
	Clock::time_point sceneStillSince{};
	// Somebody of a script on the way with a gift holds a return for so long.
	Clock::time_point giftSince{};
	DedicatedCoopExitGridPlan exitGrid{};
	// An accepted retreat out of the loaded battle (runBattleRetreat).
	DedicatedCoopExitGridPlan retreat{};
	bool retreatPending = false, retreatWaitLogged = false;
	// Somebody who goes into hiding among the enemies (runHiding).
	DedicatedCoopHiding hiding{};
	bool hidingPending = false;
	Clock::time_point hidingDeadline{};
	// `exitGrid` is there already: the last ones out of a battle, next door at once.
	bool exitGridArrived = false;
	// Somebody on the way out of a quiet sector that stays loaded (runSectorLeave).
	DedicatedCoopExitGridPlan sectorLeave{};
	bool sectorLeavePending = false;
	Clock::time_point sectorLeaveSince{};
	// Since when a departure over the map waits for a quiet sector (runMapDeparture).
	Clock::time_point mapDepartureSince{};
	// Stock auto-bandage (5.6) started by a player's AutoBandage action: ended
	// at stock's completion, by StopAutoBandage, or after AutoBandageStallLimit.
	bool autoBandageRunning = false;
	bool autoBandageStopRequested = false;
	Clock::time_point autoBandageStarted{};

	// A stopped server forgets the debt; the map itself still shows it.
	void rememberHideoutSurface() noexcept
	{
		if (hideoutSurfaceOwed || !DedicatedCoopHideoutSurfaceUnfinished()) return;
		hideoutSurfaceOwed = true;
		std::printf("[dedicated] the way down to the hideout is still covered; it opens when the sector is left\n");
		std::fflush(stdout);
		tellHideoutOpen();
	}

	// Stock's fade-out down to the hideout edits A10 once it is unloaded.
	void settleHideoutSurface() noexcept
	{
		if (TakeDedicatedCoopHideoutRequest()) hideoutSurfaceOwed = true;
		if (!hideoutSurfaceOwed || IsJa2TacticalWorldLoaded()) return;
		hideoutSurfaceOwed = false;
		ApplyDedicatedCoopHideoutSurfaceChanges();
	}

	void tellHideoutOpen() noexcept
	{
		ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE,
			L"The way down is open now. Leave the sector and come back to use it.");
	}

	// A scene ends for good when somebody in it is killed or cannot get there.
	// Stock's player loads a game then; here the clock would stand still for good.
	void releaseStalledScene() noexcept
	{
		std::uint32_t movement = 0;
		const auto now = Clock::now();
		if (!DedicatedCoopSceneHoldsClock(movement)) { sceneStillSince = {}; return; }
		if (sceneStillSince == Clock::time_point{} || movement != sceneMovement)
		{
			sceneMovement = movement;
			sceneStillSince = now;
			return;
		}
		if (now - sceneStillSince < SceneStallLimit) return;
		ReleaseDedicatedCoopScene();
		sceneStillSince = {};
		std::printf("[dedicated] a scene nobody can finish was ended\n");
		std::fflush(stdout);
	}

	// Entering combat mode forgets the victory that secured the sector, and a boxing
	// match gives none back. What held before the match holds after it; a match that
	// became a real fight is an encounter of its own.
	void keepVictoryThroughBoxing() noexcept
	{
		const bool boxing = gTacticalStatus.bBoxingState != NOT_BOXING;
		if (!boxing && !wasBoxing) wonBeforeBoxing = gTacticalStatus.fLastBattleWon != FALSE;
		else if (!boxing && !IsJa2TacticalCombatActive()) gTacticalStatus.fLastBattleWon = wonBeforeBoxing ? TRUE : FALSE;
		wasBoxing = boxing;
	}

	DedicatedCoopPostCombatReturnEvidence captureSecuredSectorEvidence() noexcept
	{
		DedicatedCoopPostCombatReturnEvidence evidence =
			CapturePostCombatReturnEvidence(true, postCombatReturnArmed);
		// A peacefully entered sector has no won battle: its hostile-free state,
		// checked by the same evidence, is the proof instead. So it is after an
		// enemy who was gone again before any fight.
		if (IsJa2TacticalCombatActive() || gTacticalStatus.fEnemyInSector) reopenedWithoutCombat = false;
		if (sectorSecuredByEntry || reopenedWithoutCombat) evidence.lastBattleWon = true;
		// A gift on its way is part of a scene that leaving would cut short.
		if (!DedicatedCoopNpcGiftUnderWay()) giftSince = {};
		else
		{
			if (giftSince == Clock::time_point{}) giftSince = Clock::now();
			if (Clock::now() - giftSince < NpcGiftPatience) evidence.tacticalActionsPending = true;
		}
		// Stock's "won" is still the last battle's until this one begins.
		if (bloodcatBattle && HostileBloodcatsPresent() != FALSE) evidence.enemiesRemaining = true;
		return evidence;
	}
};

DedicatedCheckpointRuntimeEvidence
DedicatedCoopRuntime::captureCheckpointRuntimeEvidence(
	const GameContext& context) const noexcept
{
	DedicatedCheckpointRuntimeEvidence result;
	result.frame.observed = true;
	result.frame.frame = context.frameDriver().captureBoundaryState();
	result.frame.tick = context.runtime().simulationTicks().captureBoundaryState();
	result.frame.campaignSimulationFailed = context.campaignSimulation().failed();
	result.packages.observed = true;
	result.packages.messages = context.runtimeMessages().observation();
	const TacticalCommandInboxSummary inbox = GetJa2TacticalCommandService().summary();
	const Ja2TacticalCommandHostDiagnostics commands = GetJa2TacticalCommandHostDiagnostics();
	result.localCommands.nativeObserved = true;
	result.localCommands.commandInbox = inbox.pending;
	result.localCommands.pendingHostReceipts = commands.pendingReceipts;
	result.localCommands.pendingDeferredCancellations = commands.pendingDeferredCancellations;
	result.localCommands.trackedCommands = commands.trackedCommands;
	if (impl_ == nullptr) return result;
	result.campaign.runtimeObserved = true;
	result.campaign.selfRetirementActive = impl_->selfRetirementActive;
	result.campaign.worldDraining = impl_->worldDraining;
	result.campaign.postCombatReturnArmed = impl_->postCombatReturnArmed;
	result.campaign.holdAdmissionAfterWorldDrain = impl_->holdAdmissionAfterWorldDrain;
	result.campaign.runtimeFailed = impl_->fatal;
	CaptureDedicatedCampaignResultEvidence(impl_->campaignTimeAuthority,
		impl_->campaignActionAuthority, impl_->campaignHireAuthority, result.campaign);
	if (impl_->tactical == nullptr) return result;
	const TacticalComposition& tactical = *impl_->tactical;
	result.localCommands.hostObserved = true;
	result.localCommands.hostCorrelations = tactical.host.correlationCount();
	result.localCommands.pendingImmediateReceipts = tactical.host.pendingImmediateReceiptCount();
	result.tactical.observed = true;
	result.tactical.contextMatchesComposition = impl_->tacticalContext == &context;
	result.tactical.state = tactical.server.observation();
	result.transport.observed = true;
	result.transport.listener = tactical.listener.observation();
	if (tactical.campaignSync != nullptr)
	{
		result.campaign.syncObserved = true;
		result.campaign.sync = tactical.campaignSync->diagnostics();
	}
	CaptureDedicatedCampaignObservationEvidence(tactical.server, tactical.listener,
		impl_->campaignStatusDeliveries, impl_->campaignStatusLedger.value().revision,
		impl_->campaignGroupsDeliveries, impl_->campaignGroupsLedger.value().revision,
		impl_->campaignEconomyDeliveries, impl_->campaignEconomyLedger.value().revision,
		impl_->campaignQuotesDeliveries, impl_->campaignQuotesLedger.value().revision,
		result.campaign);
	return result;
}

DedicatedCoopRuntime::DedicatedCoopRuntime() noexcept
	: impl_(new (std::nothrow) Impl())
{
}

DedicatedCoopRuntime::~DedicatedCoopRuntime() noexcept
{
	close();
	delete impl_;
	impl_ = nullptr;
}

bool DedicatedCoopRuntime::prepareEarly() noexcept
{
	if (!impl_ || impl_->prepared || impl_->fatal) return false;
	impl_->options = GetDedicatedServerOptions();
	if (!impl_->options.enabled ||
		impl_->options.mode != DedicatedServerMode::Coop)
	{
		impl_->error = DedicatedCoopRuntimeError::NotDedicatedCoop;
		return false;
	}
	impl_->campaignResult = impl_->boot.prepare(impl_->options);
	if (!impl_->campaignResult)
	{
		impl_->fail(DedicatedCoopRuntimeError::CampaignPrepareFailed,
			"campaign.prepare",
			DedicatedCampaignBootErrorName(impl_->campaignResult.error),
			CampaignBootDetail(impl_->campaignResult));
		try
		{
			const std::string advice = DedicatedCampaignBootAdvice(
				impl_->campaignResult, impl_->options);
			if (!advice.empty())
				std::fprintf(stderr, "[dedicated] %s\n", advice.c_str());
		}
		catch (...) {}
		return false;
	}
	const GameSimulationRandomInstallError randomInstalled =
		InstallGameSimulationRandom(impl_->boot.campaignSeed());
	if (randomInstalled != GameSimulationRandomInstallError::None)
	{
		impl_->fail(DedicatedCoopRuntimeError::SimulationRandomInstallFailed,
			"simulation-random.install",
			RandomInstallResultName(randomInstalled));
		return false;
	}
	// The boot object deliberately does not expose an entry until the second
	// (identity-checked) phase opens the store.  Screen routing happens before
	// that phase completes, so preserve the already validated CLI intent here
	// instead of treating the boot object's temporary None value as Resume.
	impl_->entry = impl_->options.campaignAction ==
		DedicatedCampaignAction::Create
		? DedicatedCoopCampaignEntry::Create
		: DedicatedCoopCampaignEntry::Resume;
	impl_->checkpointInterval =
		std::chrono::seconds(impl_->options.checkpointSeconds);
	impl_->autosaveInterval =
		std::chrono::seconds(impl_->options.autosaveSeconds);
	impl_->prepared = true;
	return true;
}

bool DedicatedCoopRuntime::captureContentManifestAfterPackageMount() noexcept
{
	if (!impl_ || !impl_->prepared || impl_->campaignOpen || impl_->fatal ||
		impl_->contentManifestCaptured)
	{
		if (impl_)
			impl_->fail(DedicatedCoopRuntimeError::InvalidState,
				"content-manifest.capture",
				"runtime is not ready for manifest capture");
		return false;
	}
	vfs::CVirtualFileSystem* const fileSystem = getVFS();
	DedicatedContentManifestSha256 content{};
	std::vector<DedicatedContentManifestFolder> folders;
	const DedicatedContentManifestError manifestResult = fileSystem
		? ComputeDedicatedContentManifestFromVfs(
			*fileSystem, content, &folders)
		: DedicatedContentManifestError::SourceFailure;
	if (manifestResult != DedicatedContentManifestError::None)
	{
		std::fprintf(stderr,
			"[dedicated] installed content manifest capture failed: %s\n",
			DedicatedContentManifestErrorName(manifestResult));
		impl_->fail(DedicatedCoopRuntimeError::ContentManifestFailed,
			"content-manifest.capture",
			DedicatedContentManifestErrorName(manifestResult));
		return false;
	}
	// A client with other game files refuses by itself, and the server never
	// hears why. So the list to compare with is written here, once.
	std::printf("%s", DescribeDedicatedContentManifest(
		"[dedicated]", content, folders).c_str());
	std::fflush(stdout);
	std::copy(content.begin(), content.end(), impl_->contentManifest.begin());
	impl_->contentManifestCaptured = true;
	return true;
}

bool DedicatedCoopRuntime::openCampaignAfterBootstrap(
	GameContext& context) noexcept
{
	if (!impl_ || !impl_->prepared || !impl_->contentManifestCaptured ||
		impl_->campaignOpen || impl_->fatal)
		return false;
	if (!context.campaignSimulationEnabled())
	{
		impl_->fail(DedicatedCoopRuntimeError::CampaignSimulationUnavailable,
			"campaign.open", "campaign simulation is disabled");
		return false;
	}
	// Before the first sector of the campaign is loaded.
	WatchDedicatedCoopSectorMaps();
	const RuntimeCompatibilityFingerprint fingerprint =
		context.runtime().compatibilityFingerprint();
	impl_->campaignResult = impl_->boot.openCampaign(
		CampaignFingerprint(fingerprint), impl_->contentManifest);
	if (!impl_->campaignResult)
	{
		impl_->fail(DedicatedCoopRuntimeError::CampaignOpenFailed,
			"campaign.open",
			DedicatedCampaignBootErrorName(impl_->campaignResult.error),
			CampaignBootDetail(impl_->campaignResult));
		return false;
	}
	const DedicatedCampaignBootEntry openedEntry = impl_->boot.entry();
	if ((impl_->entry == DedicatedCoopCampaignEntry::Create &&
			openedEntry != DedicatedCampaignBootEntry::CreateNewCampaign) ||
		(impl_->entry == DedicatedCoopCampaignEntry::Resume &&
			openedEntry != DedicatedCampaignBootEntry::ResumeCheckpoint))
	{
		impl_->fail(DedicatedCoopRuntimeError::CampaignOpenFailed,
			"campaign.open-entry",
			"opened campaign does not match requested create/resume action");
		return false;
	}
	const DedicatedCampaignStoreState* const openedCampaign =
		impl_->boot.campaignState();
	impl_->contentChanged = openedCampaign && openedCampaign->contentChanged;
	if (impl_->contentChanged)
	{
		std::printf("[dedicated] the game files have changed since this campaign was saved: it goes on with them as they are now\n");
		std::fflush(stdout);
	}
	impl_->admissionFingerprint = AdmissionFingerprint(fingerprint);
	if (!CoopSession::ComputeCoopCampaignIdentitySha256(
		impl_->options.campaignId, impl_->boot.campaignSeed(),
		impl_->campaignIdentity))
	{
		impl_->fail(DedicatedCoopRuntimeError::CampaignOpenFailed,
			"campaign.identity", "campaign identity digest failed");
		return false;
	}
	TacticalComposition* composition = nullptr;
	try
	{
		const std::string packageId = context.packages().activeCampaign();
		if (packageId.empty())
		{
			impl_->fail(DedicatedCoopRuntimeError::TacticalCompositionFailed,
				"tactical-composition.package", "active campaign package is empty");
			return false;
		}
		composition = new TacticalComposition(
			context, impl_->tokens, packageId);
		if (context.runtimeMessages().addSink(composition->host) !=
			RuntimeMessageSinkRegistrationError::None)
		{
			composition->router.unbind();
			delete composition;
			impl_->fail(DedicatedCoopRuntimeError::TacticalCompositionFailed,
				"tactical-composition.message-sink",
				"runtime message sink registration failed");
			return false;
		}
	}
	catch (...)
	{
		if (composition != nullptr)
		{
			composition->router.unbind();
			delete composition;
		}
		impl_->fail(DedicatedCoopRuntimeError::TacticalCompositionFailed,
			"tactical-composition.allocate",
			"composition construction threw an exception");
		return false;
	}
	impl_->tactical = composition;
	impl_->tacticalContext = &context;
	impl_->tacticalSinkRegistered = true;
	impl_->campaignOpen = true;
	if (openedCampaign)
		(void)OpenDedicatedCoopSaves(impl_->boot.profileDirectory().parent_path(), openedCampaign->identity);
	return true;
}

bool DedicatedCoopRuntime::requestCampaignEntry() noexcept
{
	if (!impl_ || !impl_->campaignOpen || impl_->campaignEntered || impl_->fatal)
		return false;
	impl_->entryRequested = true;
	return true;
}

void DedicatedCoopRuntime::pumpAfterCommittedFrame(GameContext& context) noexcept
{
	if (impl_ && context.campaignSimulation().failed())
	{
		impl_->fail(DedicatedCoopRuntimeError::InvalidState, "campaign.simulation",
			context.campaignSimulation().failureReason());
		return;
	}
	if (!impl_ || impl_->fatal || !impl_->campaignOpen) return;
	// A shared box raised during this frame keeps the pause the rest of the
	// frame may have given up (see HoldDedicatedCoopBattleNoticePause).
	if (HoldDedicatedCoopBattleNoticePause() || HoldDedicatedCoopSurrenderPause() || HoldDedicatedCoopNpcQuestionPause())
	{
		std::printf("[dedicated] a shared box takes back the pause given up during its frame\n");
		std::fflush(stdout);
	}
	if (impl_->entryRequested && !impl_->campaignEntered)
	{
		bool restoredBattle = false;
		if (impl_->entry == DedicatedCoopCampaignEntry::Resume)
		{
			const DedicatedCampaignStoreState* const state =
				impl_->boot.campaignState();
			if (!state || !state->hasCheckpoint ||
				!LoadDedicatedCampaignGame(state->activeSlot))
			{
				impl_->fail(DedicatedCoopRuntimeError::CampaignEntryFailed,
					"campaign.resume-load",
					!state ? "campaign store state unavailable" :
						!state->hasCheckpoint ? "campaign has no checkpoint" :
							"checkpoint validation or load failed");
				return;
			}
			if (IsJa2TacticalWorldLoaded())
			{
				// A battle checkpoint (Phase 8.6): the loaded world is the battle,
				// saved at a quiet player turn, or a sector saved in its real time.
				// It must still be one by the same native policy, and it is adopted
				// as is: no sector entry, arrival or turn start runs.
				auto loadedReadiness = CaptureJa2TacticalCheckpointReadiness();
				// The load itself queues the stock reset of the tactical interface
				// to idle (consumed by the next tactical frame); it is not work.
				if (guiPendingOverrideEvent == I_CHANGE_TO_IDLE && gfEnteringMapScreen == FALSE)
					loadedReadiness.continuations.uiTransition = false;
				const auto battle = IsJa2TacticalCombatActive() ? EvaluateJa2TacticalBattleCheckpoint(loadedReadiness)
					: EvaluateJa2TacticalRealTimeCheckpoint(loadedReadiness);
				if (battle != Ja2TacticalBattleCheckpointReason::None)
				{
					const auto& c = loadedReadiness.continuations;
					std::printf("[dedicated] restored battle refused: traversal=%d bandage=%d boxing=%d loading=%d ui=%d (override=%u map=%d)\n",
						int(c.traversal), int(c.autoBandage), int(c.boxing), int(c.loading), int(c.uiTransition),
						unsigned(guiPendingOverrideEvent), int(gfEnteringMapScreen));
					std::fflush(stdout);
					impl_->fail(DedicatedCoopRuntimeError::CampaignEntryFailed,
						"campaign.resume-battle", Ja2TacticalBattleCheckpointReasonName(battle));
					return;
				}
				restoredBattle = true;
				// Without an enemy it is a won or peaceful sector again as soon as somebody
				// is there, whatever stock remembers of the last battle.
				impl_->reopenedWithoutCombat = !IsJa2TacticalCombatActive();
				SetPendingNewScreen(GAME_SCREEN);
				std::printf(IsJa2TacticalCombatActive() ? "[dedicated] resumed a saved battle in sector (%d,%d,%d)\n"
					: "[dedicated] resumed a sector saved in real time (%d,%d,%d)\n", int(gWorldSectorX),
					int(gWorldSectorY), int(gbWorldSectorZ));
				std::fflush(stdout);
			}
			else
			{
				if (guiScreenToGotoAfterLoadingSavedGame != MAP_SCREEN)
				{
					impl_->fail(DedicatedCoopRuntimeError::CampaignEntryFailed,
						"campaign.resume-route",
						"loaded checkpoint did not route to strategic map");
					return;
				}
				SetPendingNewScreen(MAP_SCREEN);
			}
		}
		// Every save from here on, also the one just below, knows whose merc is
		// whose; a resumed campaign's save gives them back first (7.3).
		impl_->actorOwnership.clear();
		BindDedicatedCoopMercOwners(&impl_->actorOwnership);
		// A battle checkpoint is an established campaign by construction (it was
		// saved from a running co-op battle); the classifier's worldless rule is
		// the strategic resume's.
		DedicatedCoopStarterCampaignEvidence starterEvidence;
		const DedicatedCoopStarterCampaignState starterState = restoredBattle
			? DedicatedCoopStarterCampaignState::EstablishedCold
			: InspectDedicatedCoopStarterCampaign(&starterEvidence);
		bool rosterCheckpointRequired = false;
		// As stock starts: nobody is hired and nobody has landed. The players choose
		// their first team at the laptop, on the paused map (DedicatedCoopCampaignStart).
		// The test programs' campaign hires its four mercs by itself and lands.
		const bool starters = impl_->options.campaignOpening == DedicatedCoopCampaignOpening::Starters;
		const bool choosesFirstTeam = !starters &&
			(starterState == DedicatedCoopStarterCampaignState::UntouchedInitial ||
			 starterState == DedicatedCoopStarterCampaignState::PreparedInitial);
		if (starterState ==
			DedicatedCoopStarterCampaignState::UntouchedInitial)
		{
			const DedicatedCoopMissionPreparationResult mission = starters ?
				PrepareDedicatedCoopStarterMission() : DedicatedCoopMissionPreparationResult{};
			if (starters && !mission)
			{
				std::fprintf(stderr,
					"[dedicated] starter mission preparation failed: %s\n",
					DedicatedCoopMissionBootstrapErrorName(mission.error));
				impl_->fail(DedicatedCoopRuntimeError::MissionPrepareFailed,
					"mission.prepare",
					DedicatedCoopMissionBootstrapErrorName(mission.error));
				return;
			}
			rosterCheckpointRequired = true;
		}
		else if ((starterState !=
					DedicatedCoopStarterCampaignState::PreparedInitial &&
				starterState !=
					DedicatedCoopStarterCampaignState::EstablishedCold &&
				!DedicatedCoopResumesPausedOnMap(starterState)) ||
			impl_->entry != DedicatedCoopCampaignEntry::Resume)
		{
			std::fprintf(stderr,
				"[dedicated] starter campaign state rejected: %s\n",
				DedicatedCoopStarterCampaignStateName(starterState));
			impl_->fail(DedicatedCoopRuntimeError::MissionPrepareFailed,
				"mission.inspect",
				DedicatedCoopStarterCampaignStateName(starterState));
			return;
		}
		// Established ownership must not depend on DidGameJustStart,
		// which can change while the initial helicopter's events are still pending.
		if (starterState == DedicatedCoopStarterCampaignState::EstablishedCold ||
			DedicatedCoopResumesPausedOnMap(starterState))
			impl_->arrivalDecisions.enableEstablishedAimArrivals();
		if (starterState == DedicatedCoopStarterCampaignState::EstablishedUnprovenCold)
		{
			std::printf("[dedicated] resumed paused on the map: mercs=%zu; in a squad=%zu; ready=%zu; travelling=%zu; "
				"on the way in=%zu; dead=%zu; captured=%zu; other=%zu\n", starterEvidence.activePlayerMercs,
				starterEvidence.validEstablishedRosterMercs, starterEvidence.validEstablishedMercs,
				starterEvidence.travelingEstablishedMercs, starterEvidence.observedPendingHireActors,
				starterEvidence.validCompletedDeadMercs, starterEvidence.observedPrisonerActors,
				starterEvidence.unexpectedActivePlayerActors);
			std::fflush(stdout);
		}
		// A restored battle keeps its world loaded, which passive preparation
		// rightly refuses on the host; its view (world kind Tactical) was
		// captured by the same saver, and every client validates it itself.
		if (!rosterCheckpointRequired && !restoredBattle)
		{
			const auto* stored = impl_->boot.campaignState();
			PassiveCampaignView view;
			const auto prepared = stored && stored->hasCheckpoint
				? PreparePassiveDedicatedCampaignCheckpoint(stored->activeSlot, GetWorldTotalMin(), view)
				: PassiveCampaignPreparationResult::InvalidCheckpoint;
			if (prepared == PassiveCampaignPreparationResult::MissingView)
				rosterCheckpointRequired = true;
			else if (prepared != PassiveCampaignPreparationResult::Ready)
			{
				impl_->fail(DedicatedCoopRuntimeError::CampaignEntryFailed,
					"campaign.resume-projection", "passive checkpoint preflight failed");
				return;
			}
		}
		// Publish prepared roster changes or a missing passive projection before
		// admission. checkpointNow rechecks the unchanged strategic eligibility
		// policy and atomically publishes a new generation; failure retains the
		// previous committed file. Exact resumes already containing PCVW stay intact.
		if (rosterCheckpointRequired && !impl_->checkpointNow(context, true))
		{
			return;
		}
		if (DedicatedCoopResumesPausedOnMap(starterState) || choosesFirstTeam)
		{
			// A loaded checkpoint can retain an active compression rate. A
			// traveling or wounded roster awaits an explicit time-leader request;
			// reconnecting must not advance arrivals or other campaign events.
			StopTimeCompression();
			PauseGame();
		}
		impl_->starterMission = restoredBattle ? StarterMissionState::WaitingForRestoredBattlePeer :
			DedicatedCoopResumesPausedOnMap(starterState) || choosesFirstTeam
			? StarterMissionState::StrategicIdle
			: (starterState == DedicatedCoopStarterCampaignState::EstablishedCold
				? StarterMissionState::WaitingForEstablishedCampaignReadyPeer
				: StarterMissionState::WaitingForCampaignReadyPeer);
		impl_->minimumControllableActors = 0;
		impl_->starterPeerGatherDeadline = {};
		if (!BindDedicatedCoopArrivalState(impl_->arrivalDecisions) || !BindDedicatedCoopSurrenderState(impl_->surrenderDecision) || !BindDedicatedCoopAttackState(impl_->nativeAttack) || !BindDedicatedCoopBattleNoticeState(impl_->battleNotice) || !BindDedicatedCoopMeanwhileState(impl_->meanwhile))
		{
			impl_->fail(DedicatedCoopRuntimeError::InvalidState,
				"campaign.arrival.bind", "another arrival decision host is bound");
			return;
		}
		if (const auto* restored = impl_->arrivalDecisions.front())
		{
			// What the players still had to decide when the server stopped (6.5).
			// The campaign waits for them on the map: no sector is entered by itself.
			StopTimeCompression();
			PauseGame();
			impl_->starterMission = StarterMissionState::StrategicIdle;
			std::printf("[dedicated] resumed with %zu arrival decision(s) the players still owe: kind=%u; sector=%u,%u,%u; prepared=%u\n",
				impl_->arrivalDecisions.size(), static_cast<unsigned>(restored->kind), unsigned(restored->x),
				unsigned(restored->y), unsigned(restored->z), impl_->arrivalDecisions.preparedBattle() ? 1u : 0u);
			std::fflush(stdout);
		}
		impl_->campaignEntered = true;
		impl_->entryRequested = false;
		impl_->lastCheckpoint = Clock::now();
		impl_->nextCheckpointAttempt =
			impl_->lastCheckpoint + impl_->checkpointInterval;
		if (!impl_->startAdmission()) return;
		if (!impl_->startCampaignSync())
		{
			impl_->fail(DedicatedCoopRuntimeError::CampaignSyncFailed,
				"campaign-sync.start", "campaign synchronizer start failed");
			return;
		}
		if (!impl_->reconcileCampaignPeersAndGateTactical()) return;
		std::printf("[dedicated] co-op campaign %s; admission listening on %s:%u\n",
			impl_->entry == DedicatedCoopCampaignEntry::Create
				? "created" : "resumed",
			impl_->options.coopBindAddress.c_str(),
			static_cast<unsigned>(impl_->options.coopPort));
		std::fflush(stdout);
		return;
	}

	if (!impl_->campaignEntered) return;
	// While a player has paused the game only the network goes on: nothing below is
	// stuck, it stands still.
	if (DedicatedCoopPlayersPaused())
	{
		impl_->pauseKeepsSomebodyOut = false;
		if (impl_->pumpTactical(context, *this)) impl_->servePlayerPause();
		return;
	}
	// A postponed arrival or AIM landing (10.7, wall 4) wants the map only until
	// the map is up. Settle it here every frame, whatever the state: the return
	// passes states that never ask, and a flag left set would send the players
	// back to the map from the next sector they enter.
	SettleDedicatedCoopArrivalMapWait();
	{
		DialogueQueueSummary dialogue{};
		const bool stuck = SummarizeDialogueQueue(&dialogue) != FALSE && DialogueActive() == FALSE;
		if (impl_->dialogueStall.observe(stuck, Clock::now(), DialogueStallLimit))
		{
			std::printf("[dedicated] native dialogue queued with nobody talking for 60 s (blocks checkpoints): "
				"items=%u; front special=0x%08x data=%u; character=%u; quote=%u; ui=%d; queue-paused=%u; "
				"game-paused=%u\n", static_cast<unsigned>(dialogue.items),
				static_cast<unsigned>(dialogue.specialFlags), static_cast<unsigned>(dialogue.specialData),
				static_cast<unsigned>(dialogue.character), static_cast<unsigned>(dialogue.quote),
				static_cast<int>(dialogue.ui), static_cast<unsigned>(dialogue.queuePaused != FALSE),
				static_cast<unsigned>(GamePaused() != FALSE));
			std::fflush(stdout);
		}
		if (impl_->pauseLockStall.observe(PauseStateLocked() != FALSE, Clock::now(), PauseLockStallLimit))
		{
			std::printf("[dedicated] native pause lock held for 60 s (blocks time and checkpoints): reason=%u; "
				"update-box=%u; message-box=%u; screen=%u\n",
				static_cast<unsigned>(guiLockPauseStateLastReasonId),
				static_cast<unsigned>(fShowUpdateBox != FALSE), static_cast<unsigned>(gfInMsgBox != FALSE),
				static_cast<unsigned>(GetCurrentScreen()));
			std::fflush(stdout);
		}
	}
	{
		const bool pending = IsJa2TacticalWorldLoaded() && GetJa2TacticalCurrentTeam() == gbPlayerNum &&
			GetJa2PendingTacticalCombatActions() == 0 &&
			CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::Resolving;
		const bool busy = pending && ObserveJa2PendingInterruptActorBusy();
		// A merc who went down in the middle of a step will not finish it.
		const bool out = pending && IsJa2PendingInterruptActorOut();
		if (impl_->interruptStall.observe(pending && !busy, Clock::now(), InterruptStallLimit) || out)
		{
			const TacticalEntityId actor = GetJa2PendingInterruptActor();
			const TacticalActor* const merc = ResolveJa2PendingInterruptPlayerActor();
			std::printf("[dedicated] interrupt left pending %s on the players' turn; settled: kind=%u actor=%u:%u "
				"animation=%d pending-animation=%d ap=%d\n", out ? "by a merc who is down" : "for 3 s",
				static_cast<unsigned>(GetJa2PendingInterrupt()), static_cast<unsigned>(actor.slot),
				static_cast<unsigned>(actor.incarnation),
				merc ? static_cast<int>(merc->animationPlayback().state()) : -1,
				merc ? static_cast<int>(merc->animationIntent().pendingAnimation()) : -1,
				merc ? static_cast<int>(merc->actionPoints().current()) : -1);
			std::fflush(stdout);
			SettleJa2AbandonedInterrupt();
		}
	}
	{
		// During an enemy's interrupt the shot may still be waiting for its turn.
		const bool stalled = IsJa2TacticalWorldLoaded() && GetJa2TacticalCurrentTeam() == gbPlayerNum &&
			CaptureJa2TacticalInterruptProjection().phase != Ja2TacticalInterruptPhase::Resolving &&
			ObserveDedicatedCoopAttackAtRest();
		if (impl_->attackStall.observe(stalled, Clock::now(), AttackStallLimit))
		{
			const TacticalEntityId actor = SettleDedicatedCoopStalledAttack();
			std::printf("[dedicated] attack left pending for 3 s with the attacker at rest; ended: actor=%u:%u\n",
				static_cast<unsigned>(actor.slot), static_cast<unsigned>(actor.incarnation));
			std::fflush(stdout);
		}
	}
	if (const char* failure = impl_->meanwhile.failure())
	{
		impl_->fail(DedicatedCoopRuntimeError::InvalidState, "campaign.meanwhile", failure);
		return;
	}
	// A stab or punch that walks up first (4.4b) and stopped short ends as
	// interrupted; stock's leftover pending strike goes with it.
	if (const char* const why = impl_->nativeFramesHeld() ? nullptr : UpdateDedicatedCoopMeleeApproach())
	{
		std::printf("[dedicated] melee walk-up ended (%s)\n", why);
		std::fflush(stdout);
	}
	// A merc knocked down or interrupted in the middle of kicking a door takes
	// orders again once at rest. Auto-bandage opens its doors by itself.
	if (IsJa2TacticalWorldLoaded() && !gTacticalStatus.fAutoBandageMode)
		for (SoldierID id = gTacticalStatus.Team[gbPlayerNum].bFirstID; id <= gTacticalStatus.Team[gbPlayerNum].bLastID; ++id)
			if (TacticalActor* const merc = GetJa2SoldierRepository().resolve(id); merc != nullptr && merc->roster().active() &&
				merc->roster().inSector() && TacticalActorRouteExecution::endInterruptedDoorAction(*merc))
			{
				std::printf("[dedicated] door action ended halfway: merc=%u\n", unsigned(id.i));
				std::fflush(stdout);
			}
	if (IsJa2TacticalWorldLoaded() && EndInterruptedDedicatedCoopGifts())
	{
		std::printf("[dedicated] a gift ended halfway\n");
		std::fflush(stdout);
	}
	if (!impl_->serveShop()) return;
	if (const char* failure = impl_->nativeAttack.failure())
	{
		impl_->fail(DedicatedCoopRuntimeError::InvalidState, "tactical.attack", failure);
		return;
	}
	if (const char* failure = impl_->battleNotice.failure())
	{
		impl_->fail(DedicatedCoopRuntimeError::InvalidState, "campaign.battle-notice", failure);
		return;
	}
	if (const char* failure = DedicatedCoopNativePromptFailure())
	{
		impl_->fail(DedicatedCoopRuntimeError::InvalidState, "campaign.native-prompt", failure);
		return;
	}
	if (const char* failure = impl_->surrenderDecision.failure())
	{
		impl_->fail(DedicatedCoopRuntimeError::InvalidState, "campaign.surrender", failure);
		return;
	}
	if (const char* failure = impl_->arrivalDecisions.failure())
	{
		impl_->fail(DedicatedCoopRuntimeError::InvalidState, "campaign.arrival.capture", failure);
		return;
	}
	const bool sceneFirst = DedicatedCoopMeanwhileComesFirst();
	if (!impl_->updateAutoResolve(sceneFirst)) return;
	if (const std::uint64_t placed = impl_->updatePlacement(sceneFirst))
	{
		const bool entered = enterArrivalBattle(placed, NativePreBattleDeployment::Spread) == DedicatedCoopArrivalEnterResult::Entered;
		EndDedicatedCoopPlacement(entered);
		impl_->endBattleDeal(); // the sector deals them again
		if (entered || impl_->error != DedicatedCoopRuntimeError::None) return;
		ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"The squad could not enter the sector. The battle still waits for you.");
	}
	if (const auto* decision = sceneFirst ? nullptr : impl_->arrivalDecisions.front();
		decision && decision->kind == DedicatedCoopArrivalKind::MilitiaBattle && !DedicatedCoopBattleNoticePending())
	{
		// The stock autoresolve-only battle: run it here, then hold the
		// campaign on its shared notice until a player acknowledges it.
		StopTimeCompression(); PauseGame();
		DedicatedCoopMilitiaBattleOutcome outcome;
		const auto result = ResolveDedicatedCoopMilitiaBattle(decision->id, outcome);
		if (result == DedicatedCoopMilitiaBattleResult::Failed)
		{
			impl_->fail(DedicatedCoopRuntimeError::InvalidState, "campaign.arrival.militia", impl_->arrivalDecisions.failure());
			return;
		}
		if (result == DedicatedCoopMilitiaBattleResult::Resolved)
		{
			std::printf("[dedicated] militia battle autoresolved: sector=%u,%u; outcome=%s; militia=%u; militia_lost=%u; enemies=%u; enemies_killed=%u; battle_seconds=%u; sector_lost=%u; mercs=%u; mercs_killed=%u\n",
				unsigned(outcome.x), unsigned(outcome.y), outcome.held ? "held" : outcome.captured ? "captured" : "defeated",
				unsigned(outcome.militia), unsigned(outcome.militiaLost), unsigned(outcome.enemies), unsigned(outcome.enemiesKilled),
				outcome.battleSeconds, unsigned(outcome.sectorLost), unsigned(outcome.mercs), unsigned(outcome.mercsKilled));
			std::fflush(stdout);
			using Kind = DedicatedCoopBattleNoticeKind;
			const Kind kind = outcome.held ? Kind::MilitiaHeld : outcome.captured ? Kind::MercsCaptured :
				outcome.mercs ? Kind::MercsKilled : Kind::MilitiaDefeated;
			if (!PublishDedicatedCoopMilitiaBattleNotice(outcome.x, outcome.y, kind, outcome.militiaLost, outcome.enemiesKilled))
			{
				impl_->fail(DedicatedCoopRuntimeError::InvalidState, "campaign.battle-notice", impl_->battleNotice.failure());
				return;
			}
			// The stock map screen's follow-up: the enemy takes the sector; its
			// "enemy has taken" box joins the notice just published.
			if (outcome.sectorLost)
			{
				try { ApplyHeadlessAutoResolveSectorLoss(); }
				catch (...) { impl_->fail(DedicatedCoopRuntimeError::InvalidState, "campaign.arrival.militia", "headless sector loss threw"); return; }
				if (const char* failure = impl_->battleNotice.failure())
				{ impl_->fail(DedicatedCoopRuntimeError::InvalidState, "campaign.battle-notice", failure); return; }
			}
		}
	}
	else if (const auto* decision = sceneFirst ? nullptr : impl_->arrivalDecisions.front();
		decision && decision->kind != DedicatedCoopArrivalKind::MilitiaBattle)
	{
		StopTimeCompression(); PauseGame();
		// A notice of the same minute can still stand in the way for a few frames.
		if (decision->id != impl_->lastArrivalDecisionLogged &&
			(decision->kind != DedicatedCoopArrivalKind::Battle || !DedicatedCoopArrivalBattleMustWait()))
		{
			if (decision->kind == DedicatedCoopArrivalKind::Battle)
			{
				NativePreBattlePreparation preparation;
				const auto result = PrepareDedicatedCoopArrivalBattle(decision->id, preparation);
				if (result == DedicatedCoopArrivalPrepareResult::Failed)
				{
					impl_->fail(DedicatedCoopRuntimeError::InvalidState, "campaign.arrival.prepare", impl_->arrivalDecisions.failure());
					return;
				}
				if (result == DedicatedCoopArrivalPrepareResult::Prepared)
					std::printf("[dedicated] native pre-battle prepared: id=%llu; encounter=%u; involved=%u; auto=%u; enter=%u; retreat=%u; placement=%u; awaiting decision\n",
						static_cast<unsigned long long>(decision->id), preparation.encounterCode, preparation.involvedMercs,
						preparation.actions.autoResolve, preparation.actions.enterSector, preparation.actions.retreat, preparation.actions.tacticalPlacement);
				else
					std::printf("[dedicated] native pre-battle remains pending: id=%llu; reason=%s\n", static_cast<unsigned long long>(decision->id),
						result == DedicatedCoopArrivalPrepareResult::ReinforcementDecisionRequired ? "militia reinforcement decision required" : "native context not supported or changed");
			}
			const char* kind = decision->kind == DedicatedCoopArrivalKind::WildernessNpc ? "wilderness-npc" :
				decision->kind == DedicatedCoopArrivalKind::CoordinateAttack ? "coordinate-attack" : "battle";
			std::printf("[dedicated] campaign arrival decision pending: id=%llu; kind=%s; group=%u:%u; sector=%u,%u,%u; time=%u; campaign paused; awaiting an explicit player decision\n",
				static_cast<unsigned long long>(decision->id), kind, decision->group.slot, decision->group.incarnation,
				decision->x, decision->y, decision->z, decision->worldSeconds);
			std::fflush(stdout);
			impl_->lastArrivalDecisionLogged = decision->id;
		}
	}
	if (!impl_->pumpTactical(context, *this)) return;
	impl_->pauseWithoutPlayers();
	if (impl_->meanwhile.acknowledged())
	{
		if (!impl_->campaignAnswersSent()) return;
		if (!impl_->ordersSettled()) return;
		const auto* notice = impl_->meanwhile.pending();
		if (!notice || CompleteDedicatedCoopMeanwhile(notice->id) != DedicatedCoopMeanwhileResult::Applied)
			impl_->fail(DedicatedCoopRuntimeError::InvalidState, "campaign.meanwhile.skip", impl_->meanwhile.failure());
		return;
	}
	// Keep transport/observations alive, but an arrival hold must also stop the
	// bootstrap's automatic established-sector launch and checkpoint transitions.
	if (impl_->battleNotice.acknowledged())
	{
		// Queue every retained campaign receipt before closing transport. Native
		// unloading must not invalidate the publication captured by pumpTactical.
		if (!impl_->campaignAnswersSent()) return;
		if (!impl_->ordersSettled()) return;
		const auto* notice = impl_->battleNotice.pending();
		if (!notice || !impl_->stopAdmissionForPostCombatReturn()) return;
		if (CompleteDedicatedCoopBattleNotice(notice->id) != DedicatedCoopBattleNoticeResult::Applied)
		{
			impl_->fail(DedicatedCoopRuntimeError::MissionReturnFailed, "campaign.battle-notice.unload", impl_->battleNotice.failure());
			return;
		}
		if (!impl_->beginWorldDrain()) return;
		(void)impl_->tryFinishWorldDrain(context);
		return;
	}
	ServeDedicatedCoopVehicles();
	// A scene to skip keeps the world it began over: nobody leaves the sector first.
	if (impl_->meanwhile.pending()) return;
	// Nor while somebody waits for an answer: a "yes" may bring them along.
	if (DedicatedCoopNpcQuestionPending())
	{
		if (impl_->campaignStatusLedger.value().phase == CoopSession::CoopCampaignPhase::Tactical) return;
		impl_->declineNpcQuestion("no sector is played");
	}
	// Somebody goes home, as their owner has said what becomes of the gear.
	if (impl_->worldlessStrategicTimeControl() || (!impl_->worldDraining && (impl_->starterMission == StarterMissionState::Playable ||
		impl_->starterMission == StarterMissionState::PeacefulTactical)))
		SettleDedicatedCoopDepartures();
	// A won sector runs the campaign clock, so a campaign decision that only the
	// map can make (an arrival or an attack elsewhere, an ended contract) can
	// come due while it is loaded. It holds the clock and takes everyone back to
	// the map through the shared return, where the existing decision flow runs.
	// A battle arriving elsewhere is postponed until then (it waits for the map).
	if (impl_->starterMission == StarterMissionState::PeacefulTactical &&
		(DedicatedCoopArrivalDecisionPending() || CountDedicatedCoopExpiredContracts() != 0 ||
		 DedicatedCoopDepartureWaitsForMap() || DedicatedCoopArrivalWaitsForMap()))
	{
		StopTimeCompression();
		PauseGame();
		if (!impl_->returnToMapRequested)
		{
			impl_->returnToMapRequested = true;
			impl_->returnWaitLogged = false;
			std::printf("[dedicated] a campaign decision needs the map; returning to the strategic map\n");
			std::fflush(stdout);
		}
	}
	// Other pending decisions hold here; a won sector's accepted return still
	// proceeds (it is how a map-only decision is reached).
	if ((DedicatedCoopArrivalDecisionPending() || DedicatedCoopSurrenderPending() || DedicatedCoopBattleNoticePending() ||
			DedicatedCoopMeanwhilePending()) &&
		!(impl_->starterMission == StarterMissionState::PeacefulTactical && impl_->returnToMapRequested))
		return;
	const Clock::time_point now = Clock::now();
	const bool firstTeamLands = impl_->firstTeamLands(now);
	if (firstTeamLands || impl_->starterMission ==
		StarterMissionState::WaitingForCampaignReadyPeer)
	{
		const std::size_t readyPeers = impl_->campaignReadyPeerCount();
		if (readyPeers == 0)
		{
			// A disconnect before launch starts a fresh grace for the next cohort.
			impl_->starterPeerGatherDeadline = {};
			return;
		}
		if (impl_->starterPeerGatherDeadline == Clock::time_point{})
			impl_->starterPeerGatherDeadline = now + StarterPeerGatherGrace;
		// The players themselves said when, so nobody is waited for.
		const bool graceElapsed = firstTeamLands ||
			now >= impl_->starterPeerGatherDeadline;
		if (DedicatedCoopStarterLaunchReady(readyPeers, graceElapsed,
				IsDedicatedCoopStarterMissionMapReady()))
		{
			const DedicatedCoopActorArrivalDiagnostics beforeLaunch =
				CaptureDedicatedCoopActorArrivalDiagnostics();
			std::printf(
				"[dedicated] starter actor-arrival launch-before: clock=%u; "
				"world-time=%u; "
				"interrupted=%u; events=%zu; delayed-hires=%zu; "
				"head-present=%u; head-callback=%u; head-time=%u; "
				"first-delayed-hire-time=%u; transit=%zu; seats=%d\n",
				beforeLaunch.clock, beforeLaunch.worldTime,
				beforeLaunch.timeInterrupted ? 1u : 0u,
				beforeLaunch.strategicEvents,
				beforeLaunch.delayedHiringEvents,
				beforeLaunch.queueHeadPresent ? 1u : 0u,
				beforeLaunch.queueHeadCallback,
				beforeLaunch.queueHeadTimestamp,
				beforeLaunch.firstDelayedHiringTimestamp,
				beforeLaunch.inTransitActors,
				beforeLaunch.queuedHelicopterActors);
			std::fflush(stdout);
			const std::size_t firstTeam = CountDedicatedCoopFirstTeam();
			if (firstTeamLands) LeaveDedicatedCoopFirstLaptop();
			const DedicatedCoopMissionBootstrapError launched =
				LaunchDedicatedCoopStarterMission();
			if (launched != DedicatedCoopMissionBootstrapError::None)
			{
				std::fprintf(stderr,
					"[dedicated] starter mission launch failed: %s\n",
					DedicatedCoopMissionBootstrapErrorName(launched));
				impl_->fail(DedicatedCoopRuntimeError::MissionLaunchFailed,
					"mission.launch",
					DedicatedCoopMissionBootstrapErrorName(launched));
				return;
			}
			const DedicatedCoopActorArrivalDiagnostics afterLaunch =
				CaptureDedicatedCoopActorArrivalDiagnostics();
			std::printf(
				"[dedicated] starter actor-arrival launch-after: clock=%u; "
				"world-time=%u; "
				"interrupted=%u; events=%zu; delayed-hires=%zu; "
				"head-present=%u; head-callback=%u; head-time=%u; "
				"first-delayed-hire-time=%u; active=%zu; in-sector=%zu; "
				"transit=%zu; chopper=%zu; seats=%d\n",
				afterLaunch.clock, afterLaunch.worldTime,
				afterLaunch.timeInterrupted ? 1u : 0u,
				afterLaunch.strategicEvents,
				afterLaunch.delayedHiringEvents,
				afterLaunch.queueHeadPresent ? 1u : 0u,
				afterLaunch.queueHeadCallback,
				afterLaunch.queueHeadTimestamp,
				afterLaunch.firstDelayedHiringTimestamp,
				afterLaunch.activePlayerActors,
				afterLaunch.inSectorActors,
				afterLaunch.inTransitActors,
				afterLaunch.chopperActors,
				afterLaunch.queuedHelicopterActors);
			std::fflush(stdout);
			impl_->starterMission =
				StarterMissionState::WaitingForControllableActor;
			EndDedicatedCoopCampaignStart();
			impl_->minimumControllableActors = firstTeam;
			impl_->postCombatReturnArmed = true;
			impl_->starterActorArrivalDeadline =
				now + StarterActorArrivalTimeout;
		}
		return;
	}
	if (impl_->starterMission == StarterMissionState::WaitingForRestoredBattlePeer)
	{
		if (impl_->campaignReadyPeerCount() == 0) return;
		impl_->starterMission = StarterMissionState::WaitingForControllableActor;
		// Everyone is there already. With every merc down (the militia fights on)
		// there is nobody to control yet, and nobody to wait for either.
		impl_->minimumControllableActors = CountDedicatedCoopControllableActors() != 0 ? 1 : 0;
		impl_->postCombatReturnArmed = true;
		impl_->starterActorArrivalDeadline = now + StarterActorArrivalTimeout;
		std::printf("[dedicated] restored battle adopted; waiting for its controllable actors\n");
		std::fflush(stdout);
		return;
	}
	if (impl_->starterMission ==
		StarterMissionState::WaitingForEstablishedCampaignReadyPeer)
	{
		if (impl_->campaignReadyPeerCount() == 0 ||
			!IsDedicatedCoopStarterMissionMapReady())
		{
			return;
		}
		const DedicatedCoopMissionBootstrapError launched =
			LaunchDedicatedCoopEstablishedMission();
		if (launched == DedicatedCoopMissionBootstrapError::NoHostileEncounter)
		{
			// Keep a peaceful established campaign cold and connected so shared
			// travel actions can select the next encounter.
			impl_->starterMission = StarterMissionState::StrategicIdle;
			std::printf(
				"[dedicated] established campaign remains worldless; no hostile occupied sector\n");
			std::fflush(stdout);
			return;
		}
		if (launched != DedicatedCoopMissionBootstrapError::None)
		{
			std::fprintf(stderr,
				"[dedicated] established campaign tactical entry failed: %s\n",
				DedicatedCoopMissionBootstrapErrorName(launched));
			impl_->fail(DedicatedCoopRuntimeError::MissionLaunchFailed,
				"mission.resume-launch",
				DedicatedCoopMissionBootstrapErrorName(launched));
			return;
		}
		impl_->starterMission =
			StarterMissionState::WaitingForControllableActor;
		impl_->minimumControllableActors = 1;
		impl_->postCombatReturnArmed = true;
		impl_->starterActorArrivalDeadline =
			now + StarterActorArrivalTimeout;
		return;
	}
	if (impl_->starterMission ==
		StarterMissionState::WaitingForControllableActor)
	{
		const std::size_t actors = CountDedicatedCoopControllableActors();
		if (actors >= impl_->minimumControllableActors)
		{
			impl_->starterMission = StarterMissionState::Playable;
			impl_->bloodcatBattle = !impl_->sectorSecuredByEntry && OnlyBloodcatsToBeat();
			impl_->arrivalDecisions.enableEstablishedAimArrivals();
			std::printf(
				"[dedicated] co-op tactical encounter playable with %zu actors\n",
				actors);
			std::fflush(stdout);
		}
		else if (now >= impl_->starterActorArrivalDeadline)
		{
			const DedicatedCoopActorArrivalDiagnostics diagnostics =
				CaptureDedicatedCoopActorArrivalDiagnostics();
			char detail[96]{};
			std::snprintf(detail, sizeof(detail),
				"active=%zu,in-sector=%zu,transit=%zu,chopper=%zu,arriving=%zu",
				diagnostics.activePlayerActors, diagnostics.inSectorActors,
				diagnostics.inTransitActors, diagnostics.chopperActors,
				diagnostics.arrivingGameActors);
			std::fprintf(stderr,
				"[dedicated] starter actor-arrival state: active=%zu; "
				"in-sector=%zu; controllable=%zu; in-transit=%zu; "
				"chopper=%zu; arriving-game=%zu; heli-requested=%u; "
				"heli-active=%u; seats=%d; dropped=%d; script=%d; "
				"heli-state=%u; drop-engaged=%u; clock=%u; world-time=%u; "
				"clock-paused=%u; game-paused=%u; screen=%u; "
				"interrupted=%u; events=%zu; delayed-hires=%zu; "
				"head-present=%u; head-callback=%u; head-time=%u; "
				"first-delayed-hire-time=%u\n",
				diagnostics.activePlayerActors, diagnostics.inSectorActors,
				diagnostics.controllableActors,
				diagnostics.inTransitActors, diagnostics.chopperActors,
				diagnostics.arrivingGameActors,
				diagnostics.helicopterRequested ? 1u : 0u,
				diagnostics.helicopterActive ? 1u : 0u,
				diagnostics.queuedHelicopterActors,
				diagnostics.droppedHelicopterActors,
				diagnostics.helicopterScript,
				diagnostics.helicopterState,
				diagnostics.helicopterDropEngaged ? 1u : 0u,
				diagnostics.clock,
				diagnostics.worldTime,
				diagnostics.clockPaused ? 1u : 0u,
				diagnostics.gamePaused ? 1u : 0u,
				diagnostics.screen,
				diagnostics.timeInterrupted ? 1u : 0u,
				diagnostics.strategicEvents,
				diagnostics.delayedHiringEvents,
				diagnostics.queueHeadPresent ? 1u : 0u,
				diagnostics.queueHeadCallback,
				diagnostics.queueHeadTimestamp,
				diagnostics.firstDelayedHiringTimestamp);
			impl_->fail(DedicatedCoopRuntimeError::MissionActorUnavailable,
				"mission.actor-arrival",
				"controllable actors did not arrive before timeout", detail);
		}
		return;
	}
	if (impl_->starterMission == StarterMissionState::Playable)
	{
		impl_->adoptSectorLeave();
		if (impl_->retreatPending && impl_->runBattleRetreat()) return;
		if (impl_->runHiding()) return;
		const DedicatedCoopPostCombatReturnEvidence evidence =
			impl_->captureSecuredSectorEvidence();
		if (DedicatedCoopPostCombatReturnReady(evidence))
		{
			// Won before the squad got away: they leave the peaceful way now.
			impl_->retreatPending = false;
			// Victory secures the sector. Keep it loaded for peaceful play, as the
			// stock game does, with the campaign clock running at the tactical rate
			// (see PeacefulTactical below). Returning to the map is an explicit
			// shared action that reuses the post-combat unload below.
			if (impl_->lastSecuredSector == UINT32_MAX)
			{
				impl_->fail(DedicatedCoopRuntimeError::InvalidState,
					"mission.secured-sector", "secured-sector identities exhausted");
				return;
			}
			impl_->securedSector = ++impl_->lastSecuredSector;
			impl_->returnToMapRequested = false;
			if (impl_->reopenedWithoutCombat) impl_->sectorSecuredByEntry = true;
			impl_->reopenedWithoutCombat = false;
			impl_->wasBoxing = false;
			impl_->starterMission = StarterMissionState::PeacefulTactical;
			std::printf("[dedicated] co-op sector secured; peaceful tactical play (%u)\n",
				impl_->securedSector);
			std::fflush(stdout);
			impl_->rememberHideoutSurface();
			if (const char* const scene = StartDedicatedCoopHideoutScene())
			{
				std::printf("[dedicated] hideout scene started: %s\n", scene);
				std::fflush(stdout);
			}
		}
		return;
	}
	// Stock auto-bandage (5.6) ends when stock reports it complete (its Done),
	// when a player stops it (its Esc), after a bounded stall, or when the
	// sector stops being secured; stock's exit stands everyone up, returns the
	// borrowed kits and warps the time it took.
	if (impl_->autoBandageRunning)
	{
		const bool secured = impl_->starterMission == StarterMissionState::PeacefulTactical;
		const bool stalled = Clock::now() - impl_->autoBandageStarted > AutoBandageStallLimit;
		if (!gTacticalStatus.fAutoBandageMode || AutoBandageComplete() || impl_->autoBandageStopRequested ||
			stalled || !secured)
		{
			const char* const why = !gTacticalStatus.fAutoBandageMode ? "gone" : !secured ? "unsecured" :
				impl_->autoBandageStopRequested ? "stopped" : stalled ? "stalled" : "complete";
			EndHeadlessAutoBandage();
			impl_->autoBandageRunning = false;
			impl_->autoBandageStopRequested = false;
			std::printf("[dedicated] auto-bandage ended (%s) at %u seconds\n", why, unsigned(GetWorldTotalSeconds()));
			std::fflush(stdout);
		}
	}
	if (impl_->starterMission == StarterMissionState::PeacefulTactical)
	{
		impl_->releaseStalledScene();
		impl_->keepVictoryThroughBoxing();
		// The campaign clock runs at the tactical rate, as in stock, so wounds
		// bleed, bandages take, breath returns and schedules move. It holds for
		// any pending campaign decision or notice, an ended contract, the end of
		// the campaign, while an accepted return to the map waits for quiet, while
		// nobody plays, and during stock auto-bandage (stock pauses it and warps at
		// the end).
		const bool holdClock = impl_->returnToMapRequested || DedicatedCoopArrivalDecisionPending() ||
			impl_->campaignReadyPeerCount() == 0 ||
			DedicatedCoopDepartureWaitsForMap() || DedicatedCoopArrivalWaitsForMap() ||
			DedicatedCoopSurrenderPending() || DedicatedCoopBattleNoticePending() || DedicatedCoopMeanwhilePending() ||
			CountDedicatedCoopExpiredContracts() != 0 || DedicatedCoopCampaignWon() || DedicatedCoopSceneHoldsClock() ||
			gTacticalStatus.fAutoBandageMode;
		if (holdClock)
		{
			StopTimeCompression();
			PauseGame();
		}
		else
			RunDedicatedCoopTacticalClock();
		// The stock hideout cutscene fired: take the squad that followed Fatima
		// down through the checkpointed traversal instead of the native fade.
		const bool hideoutRequested = TakeDedicatedCoopHideoutRequest();
		if (hideoutRequested) impl_->hideoutSurfaceOwed = true;
		if (hideoutRequested && !impl_->returnToMapRequested)
		{
			DedicatedCoopExitGridPlan plan;
			const auto code = PlanDedicatedCoopScriptedTraversal(DedicatedCoopGroupNearestToProfile(FATIMA),
				gModSettings.ubHideoutSectorX, gModSettings.ubHideoutSectorY, gModSettings.ubHideoutSectorZ,
				gModSettings.iBasementEntry, std::size(gModSettings.iBasementEntry), plan);
			if (code == DedicatedCoopExitGridCode::Planned)
			{
				impl_->exitGrid = plan;
				impl_->exitGridPending = true;
				impl_->hideoutTraversal = true;
				impl_->returnToMapRequested = true;
				impl_->returnWaitLogged = false;
				std::printf("[dedicated] hideout traversal accepted to (%u,%u,%u) with %zu mercs\n",
					unsigned(plan.x), unsigned(plan.y), unsigned(plan.z), plan.memberCount);
			}
			else
			{
				std::printf("[dedicated] hideout traversal refused (%u); the exit grid stays for the players\n",
					static_cast<unsigned>(code));
				impl_->tellHideoutOpen();
			}
			std::fflush(stdout);
		}
		// Miguel's "leave the hideout" action: the squad goes back up to A10 the
		// same way, with the stock basement-exit insertion grids.
		if (!impl_->returnToMapRequested && TakeDedicatedCoopLeaveHideoutRequest())
		{
			DedicatedCoopExitGridPlan plan;
			const auto code = PlanDedicatedCoopScriptedTraversal(DedicatedCoopLargestInSectorGroup(),
				gModSettings.ubHideoutSurfaceX, gModSettings.ubHideoutSurfaceY, gModSettings.ubHideoutSurfaceZ,
				gModSettings.iBasementExit, std::size(gModSettings.iBasementExit), plan);
			if (code == DedicatedCoopExitGridCode::Planned)
			{
				impl_->exitGrid = plan;
				impl_->exitGridPending = true;
				impl_->hideoutTraversal = false;
				impl_->returnToMapRequested = true;
				impl_->returnWaitLogged = false;
				std::printf("[dedicated] leave-hideout traversal accepted to (%u,%u,%u) with %zu mercs\n",
					unsigned(plan.x), unsigned(plan.y), unsigned(plan.z), plan.memberCount);
			}
			else
				std::printf("[dedicated] leave-hideout traversal refused (%u); the exit grid stays for the players\n",
					static_cast<unsigned>(code));
			std::fflush(stdout);
		}
		impl_->adoptSectorLeave();
		if (impl_->sectorLeavePending) impl_->runSectorLeave();
		impl_->runMapDeparture();
		const DedicatedCoopPostCombatReturnEvidence evidence =
			impl_->captureSecuredSectorEvidence();
		const DedicatedCoopPeacefulTacticalStep step =
			EvaluateDedicatedCoopPeacefulTacticalStep(evidence,
				impl_->returnToMapRequested);
		if (step == DedicatedCoopPeacefulTacticalStep::ResumeEncounter)
		{
			// Hostiles are back (reinforcements or a revealed enemy): the sector is
			// no longer secured and the ordinary encounter rules apply again.
			impl_->securedSector = 0;
			impl_->returnToMapRequested = false;
			impl_->sectorSecuredByEntry = false;
			impl_->reopenedWithoutCombat = true;
			DropDedicatedCoopMapDeparture();
			if (impl_->hideoutTraversal) impl_->tellHideoutOpen();
			impl_->exitGridPending = false;
			impl_->hideoutTraversal = false;
			impl_->starterMission = StarterMissionState::Playable;
			std::printf("[dedicated] secured sector contested; encounter resumed\n");
			std::fflush(stdout);
			return;
		}
		if (step != DedicatedCoopPeacefulTacticalStep::ReturnToMap)
		{
			// Explain, once per request, what keeps an accepted return waiting.
			if (impl_->returnToMapRequested && !impl_->returnWaitLogged)
			{
				impl_->returnWaitLogged = true;
				const auto& e = evidence;
				std::printf("[dedicated] secured-sector return waiting: playable=%u armed=%u world=%u game-screen=%u "
					"sector=%u won=%u actions=%u interrupt=%u bullets=%u explosions=%u dialogue=%u/%u trigger=%u "
					"autoresolve=%u/%u meanwhile=%u/%u traversal=%u bandage=%u boxing=%u save=%u ui=%u timer=%u\n",
					e.missionPlayable, e.hostileWorldArmed, e.worldLoaded, e.gameScreen, e.validWorldSector, e.lastBattleWon,
					e.tacticalActionsPending, e.interruptPending, e.bulletsPending, e.explosionsPending, e.dialogueActive,
					e.dialogueQueued, e.triggerTimerPending, e.autoResolveActive, e.autoResolvePending, e.meanwhileActive,
					e.meanwhilePending, e.tacticalTraversal, e.autoBandageActive, e.boxingActive, e.saveLoadActive,
					e.uiTransitionPending, e.customTimerPending);
				std::fflush(stdout);
			}
			return;
		}
		impl_->returnWaitLogged = false;
		// Queue every retained campaign receipt before closing transport, then
		// freeze ingress at a fresh-baseline boundary like a battle notice.
		if (!impl_->campaignAnswersSent()) return;
		if (!impl_->ordersSettled()) return;
		if (impl_->exitGridPending)
		{
			// The accepted plan must still describe this exact world: otherwise
			// abandon the traversal and keep playing in the secured sector.
			DedicatedCoopExitGridPlan fresh;
			if (ReplanDedicatedCoopTraversal(impl_->exitGrid, fresh) != DedicatedCoopExitGridCode::Planned ||
				!SameDedicatedCoopExitGridPlan(fresh, impl_->exitGrid))
			{
				if (impl_->hideoutTraversal) impl_->tellHideoutOpen();
				impl_->exitGridPending = false;
				impl_->hideoutTraversal = false;
				impl_->returnToMapRequested = false;
				std::printf("[dedicated] exit-grid traversal abandoned; the group moved before leaving\n");
				std::fflush(stdout);
				return;
			}
		}
		impl_->securedSector = 0;
		impl_->returnToMapRequested = false;
		impl_->starterMission = StarterMissionState::ReturningToStrategic;
		std::printf("[dedicated] secured sector returning to the strategic map\n");
		std::fflush(stdout);
		if (!impl_->stopAdmissionForPostCombatReturn()) return;
		return;
	}
	if (impl_->starterMission == StarterMissionState::ReturningToStrategic)
	{
		const DedicatedCoopPostCombatReturnEvidence rechecked =
			impl_->captureSecuredSectorEvidence();
		const DedicatedCoopPostCombatReturnStep next =
			EvaluateDedicatedCoopPostCombatReturnStep(
				DedicatedCoopPostCombatReturnReady(rechecked),
				impl_->ordersSettled());
		if (next == DedicatedCoopPostCombatReturnStep::ResumePlayable)
		{
			// The unload proof regressed after ingress was frozen. Restore the
			// live world and its same-epoch admission session instead of leaving
			// every client disconnected forever.
			impl_->starterMission = StarterMissionState::Playable;
			if (!impl_->startAdmission()) return;
			return;
		}
		if (next ==
			DedicatedCoopPostCombatReturnStep::WaitForFreshBoundary)
		{
			return;
		}
		if (!(impl_->sectorSecuredByEntry ? UnloadCurrentWorldForDedicatedCoopPeacefulReturn()
				: UnloadCurrentWorldForDedicatedCoopPostCombatReturn()))
		{
			impl_->fail(DedicatedCoopRuntimeError::MissionReturnFailed,
				"mission.return-unload", "tactical world unload failed");
			return;
		}
		// Stock's fade-out down to the hideout (DoneFadeOutActionBasement) edits
		// A10 once it is unloaded: the crate moves off the trapdoor tile and the
		// trapdoor shows. Here, before the checkpoint, so a resume from it (a
		// crash in the basement) keeps them; the unload happens once.
		// The way down stays open for whoever did not go along with Fatima, too.
		impl_->settleHideoutSurface();
		impl_->holdAdmissionAfterWorldDrain = true;
		if (!impl_->beginWorldDrain()) return;
		return;
	}
	if (impl_->starterMission ==
		StarterMissionState::WaitingForStrategicCheckpoint)
	{
		// Native dialogue completion may undo its own temporary pause. Campaign
		// time remains stopped until a ready time leader explicitly resumes it.
		StopTimeCompression();
		PauseGame();
		const bool mapReady = IsDedicatedCoopStarterMissionMapReady();
		const auto eligibility = EvaluateDedicatedCheckpointEligibility(
			CollectCheckpointEligibility(context, true,
				impl_->tacticalCommandsDrained(), impl_->tacticalNetworkDrained()));
		const auto step = EvaluateDedicatedCoopPostCombatCheckpointStep(
			mapReady, eligibility, now >= impl_->postCombatCheckpointDeadline);
		if (step == DedicatedCoopPostCombatCheckpointStep::WaitForNativeExit)
		{
			if (mapReady && impl_->lastEligibility != eligibility)
			{
				std::printf("[dedicated] post-combat checkpoint waiting for native exit: %s\n",
					DedicatedCheckpointEligibilityReasonName(eligibility));
				std::fflush(stdout);
			}
			impl_->lastEligibility = eligibility;
			return;
		}
		if (step != DedicatedCoopPostCombatCheckpointStep::Commit)
		{
			impl_->lastEligibility = eligibility;
			impl_->fail(DedicatedCoopRuntimeError::CheckpointNotEligible,
				step == DedicatedCoopPostCombatCheckpointStep::TimedOut
					? "mission.return-checkpoint-timeout" : "mission.return-checkpoint",
				mapReady ? DedicatedCheckpointEligibilityReasonName(eligibility)
					: "native strategic screen exit did not complete");
			return;
		}
		if (!impl_->checkpointNow(context, true)) return;
		if (!impl_->startAdmission()) return;
		impl_->postCombatCheckpointDeadline = {};
		impl_->sectorSecuredByEntry = false;
		impl_->starterMission = StarterMissionState::StrategicIdle;
		std::printf(
			"[dedicated] post-combat strategic checkpoint committed; admission reopened\n");
		std::fflush(stdout);
		if (impl_->exitGridPending)
		{
			impl_->exitGridPending = false;
			impl_->hideoutTraversal = false;
			// The story's way out came first; an order given on the map before it is over.
			DropDedicatedCoopMapDeparture();
			if (std::exchange(impl_->exitGridArrived, false))
			{
				// The last ones out of a battle, through an exit grid or right next door.
				const auto entered = enterSector(DedicatedCoopTravellersGroup(impl_->exitGrid));
				std::printf("[dedicated] the last ones out of the battle walk on: result=%u\n", unsigned(entered));
				std::fflush(stdout);
				return;
			}
			// Whoever leaves alone, or without the unconscious, is a squad of their own.
			if (!SeparateDedicatedCoopTravellers(impl_->exitGrid))
				std::printf("[dedicated] no free squad for whoever leaves\n");
			const DedicatedCoopExitGridPlan& plan = impl_->exitGrid;
			const bool edge = plan.edge != NoDedicatedCoopEdge;
			if (edge && plan.edgeTravel)
			{
				// A long or hostile crossing: the squad travels there on the map,
				// as stock's AllMercsHaveWalkedOffSector sends it to the map
				// screen; the time leader runs the time and a hostile arrival
				// asks the usual battle decision.
				const auto travel = StartDedicatedCoopTravel(plan.group, plan.x, plan.y);
				if (travel.code != DedicatedCoopTravelStartCode::Started)
					std::printf("[dedicated] map-edge travel refused (%u); the group waits on the map\n",
						static_cast<unsigned>(travel.code));
				else
					std::printf("[dedicated] map-edge travel to (%u,%u) started, arriving in %u minute(s)\n",
						unsigned(plan.x), unsigned(plan.y), unsigned(travel.arrivalMinutes));
				std::fflush(stdout);
				return;
			}
			StrategicGroupId moved{};
			const auto relocated = ApplyDedicatedCoopExitGridRelocation(impl_->exitGrid, moved);
			if (relocated != DedicatedCoopExitGridCode::Planned)
			{
				std::printf("[dedicated] exit-grid relocation refused (%u); the group stays on the map\n",
					static_cast<unsigned>(relocated));
				std::fflush(stdout);
				return;
			}
			std::printf(edge ? "[dedicated] map-edge group relocated to (%u,%u,%u)\n"
				: "[dedicated] exit-grid group relocated to (%u,%u,%u)\n", unsigned(impl_->exitGrid.x),
				unsigned(impl_->exitGrid.y), unsigned(impl_->exitGrid.z));
			std::fflush(stdout);
			// Stock's tactical traversal takes five minutes before the adjacent
			// sector loads (AllMercsHaveWalkedOffSector, surface).
			if (edge && impl_->exitGrid.z == 0)
				WarpGameTime((GetWorldTotalMin() + 5) * 60 - GetWorldTotalSeconds(), WARPTIME_PROCESS_TARGET_TIME_FIRST);
			const auto entered = enterSector(moved);
			if (entered != DedicatedCoopSectorEntryCode::Entered &&
				entered != DedicatedCoopSectorEntryCode::EnteredBattle && !impl_->fatal)
			{
				std::printf("[dedicated] exit-grid destination entry refused (%u); the group waits on the map\n",
					static_cast<unsigned>(entered));
				std::fflush(stdout);
			}
		}
		else impl_->runMapDeparture();
		return;
	}
	if (now < impl_->nextCheckpointAttempt) return;
	if (!impl_->checkpointNow(context, false) && !impl_->fatal)
		impl_->nextCheckpointAttempt = now + IneligibleRetryDelay;
}

void DedicatedCoopRuntime::serveSavedGames(GameContext& context) noexcept
{
	if (!impl_ || impl_->fatal || impl_->error != DedicatedCoopRuntimeError::None || !impl_->campaignEntered ||
		impl_->startsAgain || impl_->selfRetirementActive || !gfProgramIsRunning) return;
	try
	{
		impl_->serveSavedGames(context);
	}
	catch (...)
	{
		impl_->fail(DedicatedCoopRuntimeError::CheckpointFailed, "saved-games", "a saved game could not be handled");
	}
}

bool DedicatedCoopRuntime::startsAgainFromOlderSave() const noexcept
{
	return impl_ && impl_->startsAgain && !impl_->fatal;
}

DedicatedCoopArrivalEnterResult DedicatedCoopRuntime::enterArrivalBattle(std::uint64_t decision,
	NativePreBattleDeployment deployment) noexcept
{
	using Result = DedicatedCoopArrivalEnterResult;
	if (!impl_ || impl_->error != DedicatedCoopRuntimeError::None || !impl_->campaignEntered ||
		impl_->starterMission != StarterMissionState::StrategicIdle || impl_->worldDraining ||
		!impl_->tactical || impl_->tactical->server.worldActive() || impl_->selfRetirementActive)
		return Result::NativeContextUnavailable;
	const auto result = EnterDedicatedCoopArrivalBattle(decision, deployment);
	if (result == Result::Failed)
		impl_->fail(DedicatedCoopRuntimeError::MissionLaunchFailed, "campaign.arrival.enter", impl_->arrivalDecisions.failure());
	if (result != Result::Entered) return result;
	// Reuse fresh world observation, assignment/baseline admission and native
	// victory/drain handling. Do not leave a loaded encounter marked strategic.
	impl_->starterMission = StarterMissionState::WaitingForControllableActor;
	impl_->sectorSecuredByEntry = false;
	// Wounded/unconscious native participants remain present but need not all
	// become controllable before their healthy squadmates can play.
	impl_->minimumControllableActors = 1;
	impl_->postCombatReturnArmed = true;
	impl_->starterActorArrivalDeadline = Clock::now() + StarterActorArrivalTimeout;
	return Result::Entered;
}

DedicatedCoopArrivalRetreatResult DedicatedCoopRuntime::retreatArrivalBattle(std::uint64_t decision) noexcept
{
	using Result = DedicatedCoopArrivalRetreatResult;
	if (!impl_ || impl_->error != DedicatedCoopRuntimeError::None || !impl_->campaignEntered ||
		impl_->starterMission != StarterMissionState::StrategicIdle || impl_->worldDraining ||
		!impl_->tactical || impl_->tactical->server.worldActive() || impl_->selfRetirementActive)
		return Result::NativeContextUnavailable;
	const auto result = RetreatFromDedicatedCoopArrivalBattle(decision);
	if (result == Result::Failed)
		impl_->fail(DedicatedCoopRuntimeError::InvalidState, "campaign.arrival.retreat", impl_->arrivalDecisions.failure());
	// Remain strategic and paused. Native movement events own the return trip;
	// only a later explicit time request may advance it.
	return result;
}

DedicatedCoopSectorEntryCode DedicatedCoopRuntime::enterSector(StrategicGroupId group) noexcept
{
	using Code = DedicatedCoopSectorEntryCode;
	if (!impl_ || impl_->error != DedicatedCoopRuntimeError::None || !impl_->campaignEntered ||
		impl_->starterMission != StarterMissionState::StrategicIdle || impl_->worldDraining ||
		!impl_->tactical || impl_->tactical->server.worldActive() || impl_->selfRetirementActive ||
		impl_->arrivalDecisions.front() ||
		// The minutes a crossing takes can bring a lost sector or a scene, which
		// both players read on the map first.
		DedicatedCoopBattleNoticePending() || DedicatedCoopMeanwhilePending())
		return Code::HostUnavailable;
	const Code result = EnterDedicatedCoopSector(group);
	if (result == Code::EntryFailed)
	{
		impl_->fail(DedicatedCoopRuntimeError::MissionLaunchFailed, "campaign.enter-sector",
			"sector entry failed after native validation");
		return result;
	}
	if (result != Code::Entered && result != Code::EnteredBattle) return result;
	// Reuse fresh world observation and assignment/baseline admission. Without
	// enemies the sector is secured on entry; with enemies it takes a won battle
	// first. The ordinary victory/return path applies.
	impl_->starterMission = StarterMissionState::WaitingForControllableActor;
	impl_->minimumControllableActors = 1;
	impl_->postCombatReturnArmed = true;
	impl_->sectorSecuredByEntry = result == Code::Entered;
	impl_->reopenedWithoutCombat = false;
	impl_->starterActorArrivalDeadline = Clock::now() + StarterActorArrivalTimeout;
	std::printf(result == Code::Entered ? "[dedicated] peaceful sector entered (%d,%d,%d)\n" :
		"[dedicated] hostile sector entered (%d,%d,%d)\n", gWorldSectorX, gWorldSectorY, gbWorldSectorZ);
	std::fflush(stdout);
	return result;
}

bool DedicatedCoopRuntime::shutdownAtCommittedBoundary(
	GameContext& context) noexcept
{
	if (impl_ && context.campaignSimulation().failed())
	{
		impl_->fail(DedicatedCoopRuntimeError::InvalidState, "campaign.simulation",
			context.campaignSimulation().failureReason());
		return false;
	}
	if (!impl_ || !impl_->campaignEntered || impl_->fatal) return !failed();
	// What lies on a dealer's table is in nobody's pocket and in no save.
	EndDedicatedCoopShop("the server stops");
	if (impl_->startsAgain)
	{
		// The older game the players chose is the campaign's newest save. This one is over
		// where it stands: nothing of it is saved or sent any more, and what a player sent
		// last goes with their connection.
		if (impl_->tactical != nullptr) impl_->tactical->listener.stop(100);
		return impl_->detachTacticalComposition();
	}
	if (!impl_->stopAdmissionAndReconcile(100)) return false;
	// Stock cannot save in the middle of an autoresolved battle: it is fought to its end.
	if (const char* failure = nullptr; !FinishDedicatedCoopAutoResolve(failure))
	{
		impl_->fail(DedicatedCoopRuntimeError::InvalidState, "shutdown.autoresolve", failure ? failure : "autoresolve failed");
		return false;
	}
	const bool battle = impl_->battleStopReady && IsJa2TacticalWorldLoaded();
	// Nobody has come since this save was loaded: there is nothing new to save.
	const bool untouched = impl_->starterMission == StarterMissionState::WaitingForRestoredBattlePeer;
	if (impl_->tactical != nullptr && impl_->tactical->server.active())
	{
		if (impl_->tactical->server.worldActive())
		{
			if (!battle && !untouched)
			{
				impl_->fail(DedicatedCoopRuntimeError::CheckpointNotEligible,
					"shutdown.checkpoint", "tactical world is still active");
				return false;
			}
			// The battle stays loaded natively; only its replication to the
			// already disconnected peers ends, so the drain can complete.
			const CoopSession::FullEngineCoopTacticalServerResult ended = impl_->tactical->server.endWorld();
			if (ended != CoopSession::FullEngineCoopTacticalServerResult::Success)
			{
				impl_->fail(DedicatedCoopRuntimeError::TacticalSessionFailed,
					"shutdown.battle-world-end", TacticalServerResultName(ended));
				return false;
			}
			(void)impl_->tactical->server.takeTransportRestartRequired();
		}
	}
	if (!untouched && !impl_->checkpointNow(context, true, battle)) return false;
	if (battle)
	{
		std::printf("[dedicated] battle checkpoint committed in sector (%d,%d,%d)\n", int(gWorldSectorX),
			int(gWorldSectorY), int(gbWorldSectorZ));
		std::fflush(stdout);
	}
	// Campaign replication owns the admission epoch too, so end it before the
	// tactical coordinator tears down ingress/admission state.
	if (!impl_->endCampaignSync())
	{
		impl_->fail(DedicatedCoopRuntimeError::CampaignSyncFailed,
			"shutdown.campaign-sync",
			CampaignSyncServerResultName(impl_->lastCampaignSyncResult));
		return false;
	}
	if (impl_->tactical != nullptr && impl_->tactical->server.active())
	{
		const CoopSession::FullEngineCoopTacticalServerResult ended =
			impl_->tactical->server.endEpoch();
		if (ended != CoopSession::FullEngineCoopTacticalServerResult::Success)
		{
			impl_->fail(DedicatedCoopRuntimeError::TacticalSessionFailed,
				"shutdown.tactical-epoch", TacticalServerResultName(ended));
			return false;
		}
		(void)impl_->tactical->server.takeTransportRestartRequired();
	}
	impl_->admissionConfigured = false;
	impl_->contentManifest = {};
	impl_->contentManifestCaptured = false;
	impl_->sessionEpoch = 0;
	return impl_->detachTacticalComposition();
}

bool DedicatedCoopRuntime::detachTacticalComposition() noexcept
{
	return !impl_ || impl_->detachTacticalComposition();
}

void DedicatedCoopRuntime::stopAdmissionTransport() noexcept
{
	if (!impl_) return;
	if (impl_->tactical != nullptr) impl_->tactical->listener.stop(100);
}

void DedicatedCoopRuntime::close() noexcept
{
	if (!impl_) return;
	UnbindDedicatedCoopMessageLog(impl_->messageLogLedger);
	BindDedicatedCoopMercOwners(nullptr);
	UnbindDedicatedCoopBattleEvents();
	UnbindDedicatedCoopSpeech();
	UnhostDedicatedCoopShops();
	UnbindDedicatedCoopArrivalState(impl_->arrivalDecisions);
	UnbindDedicatedCoopSurrenderState(impl_->surrenderDecision);
	UnbindDedicatedCoopBattleNoticeState(impl_->battleNotice);
	UnbindDedicatedCoopMeanwhileState(impl_->meanwhile);
	impl_->arrivalDecisions.reset();
	impl_->surrenderDecision.reset();
	impl_->battleNotice.reset();
	impl_->meanwhile.reset();
	ResetDedicatedCoopAutoResolve();
	ResetDedicatedCoopPlacement();
	impl_->lastArrivalDecisionLogged = 0;
	(void)impl_->detachTacticalComposition();
	impl_->arrivalDecisions.reset();
	UnbindDedicatedCoopAttackState(impl_->nativeAttack);
	impl_->nativeAttack.reset();
	UnbindDedicatedCoopBattleNoticeState(impl_->battleNotice);
	impl_->battleNotice.reset();
	UnbindDedicatedCoopMeanwhileState(impl_->meanwhile);
	impl_->meanwhile.reset();
	UnbindDedicatedCoopSurrenderState(impl_->surrenderDecision);
	impl_->surrenderDecision.reset();
	impl_->lastArrivalDecisionLogged = 0;
	impl_->boot.close();
	impl_->prepared = false;
	impl_->campaignOpen = false;
	impl_->entryRequested = false;
	impl_->campaignEntered = false;
	impl_->admissionConfigured = false;
	impl_->sessionEpoch = 0;
	impl_->observedWorldGeneration = 0;
	impl_->observedRevision = 0;
	impl_->worldParticipantsSelected = false;
	impl_->worldParticipants = {};
	impl_->worldParticipantCount = 0;
	impl_->campaignIdentity = {};
	impl_->publishedAssignments = {};
	impl_->publishedAssignmentCount = 0;
	impl_->assignmentsPublished = false;
	impl_->worldDraining = false;
	impl_->postCombatReturnArmed = false;
	impl_->holdAdmissionAfterWorldDrain = false;
	impl_->retreatPending = impl_->hidingPending = false;
	DropDedicatedCoopHiding();
	impl_->minimumControllableActors = 0;
	impl_->starterMission = StarterMissionState::Unprepared;
}

bool DedicatedCoopRuntime::prepared() const noexcept
{
	return impl_ && impl_->prepared;
}

bool DedicatedCoopRuntime::campaignOpen() const noexcept
{
	return impl_ && impl_->campaignOpen;
}

bool DedicatedCoopRuntime::campaignEntered() const noexcept
{
	return impl_ && impl_->campaignEntered;
}

bool DedicatedCoopRuntime::deferStopForSecuredSectorReturn(bool forced) noexcept
{
	if (!impl_) return false;
	EndDedicatedCoopPlayerPause("the server stops");
	impl_->stopAsked = true;
	// Somebody is just landing, or a sector has just loaded. It has its own deadline, and
	// what follows it can be saved.
	if (!forced && impl_->campaignEntered && !impl_->fatal && IsJa2TacticalWorldLoaded() &&
		impl_->starterMission == StarterMissionState::WaitingForControllableActor) return true;
	const bool answering = !forced && impl_->campaignEntered && !impl_->fatal && impl_->answerSingleButtonBoxes();
	// A battle (Phase 8.5): keep playing until the native policy reports a quiet
	// player turn and every retained command has its receipt, then stop; the
	// shutdown saves the loaded battle. One that stock dropped back to real time,
	// or that has not begun, first starts its turns. A second signal, a failure or
	// the deadline stops at once with the last checkpoint, as before.
	CoopSession::CoopBattleStopInput battle;
	battle.forced = forced;
	battle.campaignEntered = impl_->campaignEntered;
	battle.failed = impl_->fatal;
	battle.unsecuredSector = impl_->starterMission == StarterMissionState::Playable && IsJa2TacticalWorldLoaded() &&
		!answering; // a battle whose outcome is told is over: the players go back to the map
	battle.active = impl_->battleStopActive;
	auto battleStep = CoopSession::EvaluateCoopBattleStop(battle);
	if (battleStep != CoopSession::CoopBattleStopStep::NotABattle)
	{
		const auto now = Clock::now();
		if (battleStep == CoopSession::CoopBattleStopStep::Begin)
		{
			impl_->battleStopActive = true;
			impl_->battleStopDeadline = now + BattleStopTimeout;
			std::printf("[dedicated] stop requested in a battle; waiting for a quiet player turn to save it\n");
			std::fflush(stdout);
			return true;
		}
		// The checkpoint's whole preflight (native policy, commands, packages,
		// dialogue, frame boundary...), with the network projected as drained:
		// the checkpoint itself stops admission and drains it.
		const auto readiness = CaptureJa2TacticalCheckpointReadiness();
		// In real time: what still holds up the start of the turns.
		const auto policy = IsJa2TacticalCombatActive() ? EvaluateJa2TacticalBattleCheckpoint(readiness)
			: EvaluateJa2TacticalCombatStartForSave(readiness);
		// The players' turn with nothing pending, and someone is still busy. Whoever
		// stopped with steps left stays there until their next turn or order: end
		// their way, as an order does, and look again after the next frame.
		if (IsJa2TacticalCombatActive() && policy == Ja2TacticalBattleCheckpointReason::ActorBusy && now < impl_->battleStopDeadline &&
			EndJa2HaltedRoutes() != 0)
			return true;
		const auto eligibility = impl_->BattleCheckpointEligibility(CollectCheckpointEligibility(GetGameContext(), true,
			impl_->tacticalCommandsDrained(), true));
		// Name what the save waits for, once per change, so a stop that never
		// reaches a quiet turn says why.
		if (policy != impl_->battleStopPolicy || eligibility != impl_->battleStopEligibility)
		{
			impl_->battleStopPolicy = policy;
			impl_->battleStopEligibility = eligibility;
			if (eligibility != DedicatedCheckpointEligibilityReason::None)
			{
				std::printf("[dedicated] battle stop waiting: %s; battle=%s; checkpoint=%s; busy actors=%u (first slot %u, hazards 0x%x)\n",
					IsJa2TacticalCombatActive() ? "turns" : "real time", Ja2TacticalBattleCheckpointReasonName(policy), DedicatedCheckpointEligibilityReasonName(eligibility),
					unsigned(readiness.actors.busyActors), unsigned(readiness.actors.firstBusySlot),
					unsigned(readiness.actors.hazards));

				std::fflush(stdout);
			}
		}
		battle.turnBased = IsJa2TacticalCombatActive();
		battle.enemiesLeft = NumCapableEnemyInSector() != 0;
		battle.quiet = !battle.turnBased && policy == Ja2TacticalBattleCheckpointReason::None;
		battle.savable = eligibility == DedicatedCheckpointEligibilityReason::None;
		battle.deadlinePassed = now >= impl_->battleStopDeadline;
		battleStep = CoopSession::EvaluateCoopBattleStop(battle);
		if (battleStep == CoopSession::CoopBattleStopStep::Save)
		{
			impl_->battleStopReady = true;
			std::printf("[dedicated] battle stop: quiet player turn reached; saving the battle\n");
			std::fflush(stdout);
			return false;
		}
		if (battleStep == CoopSession::CoopBattleStopStep::EnterCombat)
		{
			std::printf("[dedicated] battle stop: the battle is in real time; starting the players' turn to save it\n");
			std::fflush(stdout);
			EnterCombatMode(gbPlayerNum);
			return true;
		}
		if (battleStep != CoopSession::CoopBattleStopStep::GiveUp) return true;
		std::printf("[dedicated] battle stop: no quiet player turn in time; stopping with the last checkpoint "
			"(%s; battle=%s; busy actors=%u, first slot %u, hazards 0x%x)\n",
			battle.turnBased ? "turns" : "real time", Ja2TacticalBattleCheckpointReasonName(policy),
			unsigned(readiness.actors.busyActors), unsigned(readiness.actors.firstBusySlot), unsigned(readiness.actors.hazards));
		std::fflush(stdout);
		return false;
	}
	const auto mission = impl_->starterMission;
	CoopSession::CoopSecuredSectorStopInput input;
	input.forced = forced;
	input.campaignEntered = impl_->campaignEntered;
	input.failed = impl_->fatal;
	input.returnActive = impl_->stopReturnActive;
	input.securedSector = mission == StarterMissionState::PeacefulTactical && impl_->securedSector != 0;
	input.returning = impl_->worldDraining || mission == StarterMissionState::ReturningToStrategic ||
		mission == StarterMissionState::WaitingForStrategicCheckpoint;
	input.strategicIdle = mission == StarterMissionState::StrategicIdle && !impl_->worldDraining;
	input.deadlinePassed = impl_->stopReturnActive && Clock::now() >= impl_->stopReturnDeadline;
	input.talking = (DialogueActive() || !DialogueQueueIsEmpty() || gfWaitingForTriggerTimer) &&
		(!DedicatedCoopArrivalDecisionPending() || DedicatedCoopArrivalsSavable()) && !DedicatedCoopSurrenderPending() &&
		!DedicatedCoopBattleNoticePending() && !DedicatedCoopMeanwhilePending() && !DedicatedCoopNpcQuestionPending();
	input.answering = answering;
	input.lineDeadlinePassed = impl_->stopLineActive && Clock::now() >= impl_->stopLineDeadline;
	switch (CoopSession::EvaluateCoopSecuredSectorStop(input))
	{
	case CoopSession::CoopSecuredSectorStopStep::BeginReturn:
		impl_->stopReturnActive = true;
		impl_->stopReturnDeadline = Clock::now() + SecuredSectorStopReturnTimeout;
		if (input.securedSector && !impl_->returnToMapRequested)
		{
			impl_->returnToMapRequested = true;
			impl_->returnWaitLogged = false;
		}
		std::printf("[dedicated] stop requested in a secured sector; returning to the strategic map first\n");
		std::fflush(stdout);
		return true;
	case CoopSession::CoopSecuredSectorStopStep::KeepReturning:
		return true;
	case CoopSession::CoopSecuredSectorStopStep::WaitForLine:
		if (!impl_->stopLineActive)
		{
			impl_->stopLineActive = true;
			impl_->stopLineDeadline = Clock::now() + StopLineTimeout;
			std::printf(answering ? "[dedicated] stop requested with a box open; waiting until it is closed\n"
				: "[dedicated] stop requested while a merc talks; waiting for the line to end\n");
			std::fflush(stdout);
		}
		// No time passes meanwhile, so nothing new happens that could bring another line.
		StopTimeCompression();
		return true;
	case CoopSession::CoopSecuredSectorStopStep::StopNow:
		break;
	}
	if (impl_->stopLineActive)
	{
		std::printf(input.talking || input.answering ? "[dedicated] stop: a line or a box did not end in time; stopping\n"
			: "[dedicated] stop: nobody talks any more; stopping\n");
		std::fflush(stdout);
		impl_->stopLineActive = false;
	}
	if (impl_->stopReturnActive)
	{
		std::printf(input.strategicIdle
			? "[dedicated] secured-sector stop: back on the strategic map; stopping\n"
			: "[dedicated] secured-sector stop: the return did not complete; stopping with the last checkpoint\n");
		std::fflush(stdout);
		impl_->stopReturnActive = false;
	}
	return false;
}

bool DedicatedCoopRuntime::admissionRunning() const noexcept
{
	return impl_ && impl_->tactical != nullptr &&
		impl_->tactical->listener.running();
}

bool DedicatedCoopRuntime::failed() const noexcept
{
	return !impl_ || impl_->fatal;
}

DedicatedCoopRuntimeError DedicatedCoopRuntime::error() const noexcept
{
	return impl_ ? impl_->error : DedicatedCoopRuntimeError::InvalidState;
}

const CoopRuntimeFailureDiagnostic&
DedicatedCoopRuntime::failureDiagnostic() const noexcept
{
	static const CoopRuntimeFailureDiagnostic unavailable;
	return impl_ ? impl_->failureDiagnostic : unavailable;
}

DedicatedCoopCampaignEntry DedicatedCoopRuntime::entry() const noexcept
{
	return impl_ ? impl_->entry : DedicatedCoopCampaignEntry::None;
}

const std::filesystem::path& DedicatedCoopRuntime::profileDirectory() const noexcept
{
	static const std::filesystem::path empty;
	return impl_ ? impl_->boot.profileDirectory() : empty;
}

const DedicatedCampaignBootResult&
DedicatedCoopRuntime::campaignResult() const noexcept
{
	static const DedicatedCampaignBootResult unavailable{
		DedicatedCampaignBootError::InvalidState};
	return impl_ ? impl_->campaignResult : unavailable;
}

DedicatedCoopRuntime& GetDedicatedCoopRuntime() noexcept
{
	static DedicatedCoopRuntime runtime;
	return runtime;
}

bool IsDedicatedCoopProcess() noexcept
{
	const DedicatedServerOptions& options = GetDedicatedServerOptions();
	return options.enabled && options.mode == DedicatedServerMode::Coop;
}

const char* DedicatedCoopRuntimeErrorName(
	DedicatedCoopRuntimeError error) noexcept
{
	switch (error)
	{
		case DedicatedCoopRuntimeError::None: return "none";
		case DedicatedCoopRuntimeError::NotDedicatedCoop:
			return "not a dedicated co-op process";
		case DedicatedCoopRuntimeError::InvalidState: return "invalid state";
		case DedicatedCoopRuntimeError::CampaignPrepareFailed:
			return "campaign preparation failed";
		case DedicatedCoopRuntimeError::SimulationRandomInstallFailed:
			return "simulation random installation failed";
		case DedicatedCoopRuntimeError::CampaignSimulationUnavailable:
			return "campaign simulation unavailable";
		case DedicatedCoopRuntimeError::ContentManifestFailed:
			return "content manifest failed";
		case DedicatedCoopRuntimeError::CampaignOpenFailed:
			return "campaign open failed";
		case DedicatedCoopRuntimeError::CampaignEntryFailed:
			return "campaign entry failed";
		case DedicatedCoopRuntimeError::CheckpointNotEligible:
			return "checkpoint not eligible";
		case DedicatedCoopRuntimeError::CheckpointFailed:
			return "checkpoint failed";
		case DedicatedCoopRuntimeError::SessionEpochFailed:
			return "session epoch generation failed";
		case DedicatedCoopRuntimeError::AdmissionStartFailed:
			return "admission listener start failed";
		case DedicatedCoopRuntimeError::CampaignSyncFailed:
			return "campaign synchronization failed";
		case DedicatedCoopRuntimeError::MissionPrepareFailed:
			return "starter mission preparation failed";
		case DedicatedCoopRuntimeError::MissionLaunchFailed:
			return "starter mission launch failed";
		case DedicatedCoopRuntimeError::MissionReturnFailed:
			return "post-combat strategic return failed";
		case DedicatedCoopRuntimeError::MissionActorUnavailable:
			return "starter mission produced no controllable actor";
		case DedicatedCoopRuntimeError::TacticalCompositionFailed:
			return "tactical composition failed";
		case DedicatedCoopRuntimeError::TacticalSessionFailed:
			return "tactical session failed";
		case DedicatedCoopRuntimeError::TacticalReplicationFailed:
			return "tactical replication failed";
	}
	return "unknown dedicated co-op runtime error";
}
