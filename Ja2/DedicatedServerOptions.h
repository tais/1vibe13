#ifndef JA2_DEDICATED_SERVER_OPTIONS_H
#define JA2_DEDICATED_SERVER_OPTIONS_H

#include "DedicatedCoopCampaignChoices.h"

#include <cstdint>
#include <string>
#include <string_view>

enum class DedicatedServerMode : std::uint8_t
{
	Pvp,
	Coop
};

enum class DedicatedCampaignAction : std::uint8_t
{
	None,
	Create,
	Resume
};

struct DedicatedServerOptions
{
	bool enabled = false;
	DedicatedServerMode mode = DedicatedServerMode::Pvp;
	DedicatedCampaignAction campaignAction = DedicatedCampaignAction::None;
	std::string campaignId;
	std::uint64_t campaignSeed = 0;
	std::string stateDirectory;
	std::uint32_t checkpointSeconds = 300;
	// The co-op autosave on the time leader's pause on the map saves at most
	// once per this many seconds (any save counts); each such save reconnects
	// every client for about a second.
	std::uint32_t autosaveSeconds = 600;
	// Keep permissionless, plaintext first-join admission private unless the
	// operator explicitly opts into a LAN-facing interface.
	std::string coopBindAddress = "127.0.0.1";
	std::uint16_t coopPort = 60005;
	// How a new co-op campaign begins, and what stock would ask on its new-game screen.
	DedicatedCoopCampaignOpening campaignOpening = DedicatedCoopCampaignOpening::Laptop;
	DedicatedCoopCampaignChoices campaignChoices;
};

enum class DedicatedServerOptionError : std::uint8_t
{
	None,
	MissingValue,
	DuplicateOption,
	InvalidMode,
	InvalidCampaignAction,
	InvalidCampaignId,
	InvalidCampaignSeed,
	InvalidStateDirectory,
	InvalidCheckpointInterval,
	InvalidAutosaveInterval,
	UnknownDedicatedOption,
	DedicatedOptionWithoutDedicated,
	PvpCampaignOption,
	CoopCampaignRequired,
	CoopCampaignActionRequired,
	CoopStateDirectoryRequired,
	CoopCreateSeedRequired,
	CoopResumeSeedForbidden,
	InvalidCoopBindAddress,
	InvalidCoopPort,
	PvpCoopNetworkOption,
	InvalidCampaignOpening,
	InvalidCampaignChoice,
	CampaignChoicesDoNotFit,
	CoopResumeChoiceForbidden
};

struct DedicatedServerOptionParseResult
{
	DedicatedServerOptions options;
	DedicatedServerOptionError error = DedicatedServerOptionError::None;
	std::string argument;

	explicit operator bool() const noexcept
	{
		return error == DedicatedServerOptionError::None;
	}
};

struct DedicatedPvpHostSettings
{
	int serverPort = 60005;
	int maximumPlayers = 4;
	int maximumMercenaries = 6;
	int gameType = 0;
	int difficultyLevel = 3;
	int weaponDamage = 1;
	int timedTurns = 2;
	int startingCash = 1;
	int startingTime = 1;
	int inventoryAttachments = 0;
	int sameMercAllowed = 1;
	int civiliansEnabled = 0;
	int skillTraits = 0;
	int randomMercenaries = 0;
	int randomStartingEdge = 0;
	int maximumEnemiesEnabled = 0;
	int synchronizeGameDirectory = 1;
	int reportHiredMercenaryName = 1;
	int disableBobbyRay = 0;
};

DedicatedServerOptionParseResult ParseDedicatedServerOptions(
	int argc, const char* const* argv) noexcept;

void InstallDedicatedServerOptions(DedicatedServerOptions options) noexcept;
const DedicatedServerOptions& GetDedicatedServerOptions() noexcept;

// Only canonical numeric loopback spellings are trusted without an exposure
// warning. Hostnames are intentionally not assumed safe because resolution is
// external process state and can map to a non-loopback or wildcard address.
bool IsDedicatedCoopCanonicalLoopbackBindAddress(
	std::string_view address) noexcept;

bool IsSupportedDedicatedPvpGameType(int gameType) noexcept;
bool IsSupportedDedicatedPvpHostSettings(
	const DedicatedPvpHostSettings& settings) noexcept;
int NormalizeLegacyMultiplayerSettingForUi(
	int value, int minimum, int maximum, int fallback) noexcept;
int NormalizeLegacyMultiplayerGameTypeForUi(int gameType) noexcept;

const char* DedicatedServerOptionErrorName(
	DedicatedServerOptionError error) noexcept;

#endif
