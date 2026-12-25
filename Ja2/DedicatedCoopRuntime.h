#ifndef JA2_DEDICATED_COOP_RUNTIME_H
#define JA2_DEDICATED_COOP_RUNTIME_H

#include "CoopRuntimeFailureDiagnostic.h"
#include "DedicatedCampaignBoot.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>

class GameContext;
struct DedicatedCheckpointRuntimeEvidence;
enum class NativePreBattleDeployment : std::uint8_t;
enum class DedicatedCoopArrivalEnterResult : std::uint8_t;
enum class DedicatedCoopArrivalRetreatResult : std::uint8_t;
enum class DedicatedCoopSectorEntryCode : std::uint8_t;
struct StrategicGroupId;

enum class DedicatedCoopRuntimeError : std::uint8_t
{
	None,
	NotDedicatedCoop,
	InvalidState,
	CampaignPrepareFailed,
	SimulationRandomInstallFailed,
	CampaignSimulationUnavailable,
	ContentManifestFailed,
	CampaignOpenFailed,
	CampaignEntryFailed,
	CheckpointNotEligible,
	CheckpointFailed,
	SessionEpochFailed,
	AdmissionStartFailed,
	CampaignSyncFailed,
	MissionPrepareFailed,
	MissionLaunchFailed,
	MissionReturnFailed,
	MissionActorUnavailable,
	TacticalCompositionFailed,
	TacticalSessionFailed,
	TacticalReplicationFailed
};

enum class DedicatedCoopCampaignEntry : std::uint8_t
{
	None,
	Create,
	Resume
};

// Only already-authorized local command work can delay a committed voluntary
// retirement. General RuntimeMessageBus traffic belongs to unrelated packages
// and is intentionally absent: a package may publish every frame forever.
struct DedicatedCoopRetirementLocalDrainState
{
	std::size_t hostCorrelations = 0;
	std::size_t pendingImmediateReceipts = 0;
	std::size_t commandInbox = 0;
	std::size_t pendingHostReceipts = 0;
	std::size_t pendingDeferredCancellations = 0;
	std::size_t trackedCommands = 0;

	bool drained() const noexcept
	{
		return hostCorrelations == 0 && pendingImmediateReceipts == 0 &&
			commandInbox == 0 && pendingHostReceipts == 0 &&
			pendingDeferredCancellations == 0 && trackedCommands == 0;
	}
};

// Process-lifetime composition root for the persistent full-engine co-op host.
// The campaign lease is acquired before VFS/RNG startup and released only after
// the writable VFS profile has shut down. The isolated listener may buffer
// tactical wire messages only from ACK-confirmed transports. Tactical
// authority, bounded execution, baselines/deltas, and terminal receipts are
// composed only after package activation; admission is not human-user
// authentication and the normal legacy PvP path remains isolated.
class DedicatedCoopRuntime final
{
public:
	DedicatedCoopRuntime() noexcept;
	~DedicatedCoopRuntime() noexcept;

	DedicatedCoopRuntime(const DedicatedCoopRuntime&) = delete;
	DedicatedCoopRuntime& operator=(const DedicatedCoopRuntime&) = delete;

	bool prepareEarly() noexcept;
	// Called once after package profiles are mounted and before legacy game
	// initialization may publish derived files into the writable profile.
	bool captureContentManifestAfterPackageMount() noexcept;
	bool openCampaignAfterBootstrap(GameContext& context) noexcept;
	bool requestCampaignEntry() noexcept;
	void pumpAfterCommittedFrame(GameContext& context) noexcept;
	// After it, in the same frame: the saves the players ask for, and loading an older
	// one. That ends the frame loop; startsAgainFromOlderSave() then says that this
	// server is to be started again and resumes the older game.
	void serveSavedGames(GameContext& context) noexcept;
	bool startsAgainFromOlderSave() const noexcept;
	// Internal committed-frame actions. The caller validates the shared player's
	// explicit decision separately; time leadership grants no entry right.
	DedicatedCoopArrivalEnterResult enterArrivalBattle(std::uint64_t decision,
		NativePreBattleDeployment deployment) noexcept;
	DedicatedCoopArrivalRetreatResult retreatArrivalBattle(std::uint64_t decision) noexcept;
	// Loads a group's own hostile-free sector for peaceful play (secured on entry).
	DedicatedCoopSectorEntryCode enterSector(StrategicGroupId group) noexcept;
	bool shutdownAtCommittedBoundary(GameContext& context) noexcept;
	bool detachTacticalComposition() noexcept;
	void stopAdmissionTransport() noexcept;
	void close() noexcept;

	// Read-only, main-thread diagnostic. Call synchronously with the supplied
	// context; success does not pause producers or authorize a checkpoint.
	DedicatedCheckpointRuntimeEvidence captureCheckpointRuntimeEvidence(
		const GameContext& context) const noexcept;

	bool prepared() const noexcept;
	bool campaignOpen() const noexcept;
	bool campaignEntered() const noexcept;
	// Main thread, once per frame after a stop signal: true while the server
	// first takes a secured sector's shared return to the map (see
	// CoopSecuredSectorStop.h); false when the frame loop should end now.
	bool deferStopForSecuredSectorReturn(bool forced) noexcept;
	bool admissionRunning() const noexcept;
	bool failed() const noexcept;
	DedicatedCoopRuntimeError error() const noexcept;
	const CoopRuntimeFailureDiagnostic& failureDiagnostic() const noexcept;
	const char* bindAddress() const noexcept;
	std::uint16_t bindPort() const noexcept;
	DedicatedCoopCampaignEntry entry() const noexcept;
	const std::filesystem::path& profileDirectory() const noexcept;
	const DedicatedCampaignBootResult& campaignResult() const noexcept;

private:
	struct Impl;
	Impl* impl_ = nullptr;
};

DedicatedCoopRuntime& GetDedicatedCoopRuntime() noexcept;
bool IsDedicatedCoopProcess() noexcept;

const char* DedicatedCoopRuntimeErrorName(
	DedicatedCoopRuntimeError error) noexcept;

#endif
