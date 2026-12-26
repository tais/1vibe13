#ifndef JA2_FULL_ENGINE_COOP_CLIENT_OPTIONS_H
#define JA2_FULL_ENGINE_COOP_CLIENT_OPTIONS_H

#include <cstdint>
#include <string>

struct FullEngineCoopClientOptions
{
	bool enabled = false;
	std::string serverHost;
	std::uint16_t serverPort = 60005;
	std::string stateDirectory;
	// What the others see (UTF-8); empty: the server makes a name up.
	std::string playerName;
	// The lobby in the main menu started this client: it ends there again.
	bool fromMenu = false;
	// The server it joins was started by this player's lobby (--coop-hosting).
	bool hosting = false;
	// Not a client yet: the game opens its lobby at once (--coop-menu).
	bool lobby = false;
};

enum class FullEngineCoopClientOptionError : std::uint8_t
{
	None,
	MissingValue,
	DuplicateOption,
	InvalidServerHost,
	InvalidServerPort,
	InvalidStateDirectory,
	InvalidPlayerName,
	UnknownCoopOption,
	CoopOptionWithoutClient,
	DedicatedConflict,
	ServerRequired,
	StateDirectoryRequired
};

struct FullEngineCoopClientOptionParseResult
{
	FullEngineCoopClientOptions options;
	FullEngineCoopClientOptionError error =
		FullEngineCoopClientOptionError::None;
	std::string argument;

	explicit operator bool() const noexcept
	{
		return error == FullEngineCoopClientOptionError::None;
	}
};

FullEngineCoopClientOptionParseResult ParseFullEngineCoopClientOptions(
	int argc, const char* const* argv) noexcept;

void InstallFullEngineCoopClientOptions(
	FullEngineCoopClientOptions options) noexcept;
const FullEngineCoopClientOptions& GetFullEngineCoopClientOptions() noexcept;
bool IsFullEngineCoopClientProcess() noexcept;

const char* FullEngineCoopClientOptionErrorName(
	FullEngineCoopClientOptionError error) noexcept;

#endif
