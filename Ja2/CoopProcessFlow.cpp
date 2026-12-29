#include "CoopProcessFlow.h"

#include "CoopLobby.h"
#include "CoopLobbyFolders.h"
#include "DedicatedCoopRuntime.h"
#include "DedicatedServerOptions.h"
#include "FullEngineCoopClientEndNotice.h"
#include "FullEngineCoopClientOptions.h"
#include "FullEngineCoopClientRuntime.h"
#include "ProcessRelaunch.h"
#include "sgp.h"

#include <SDL3/SDL.h>

#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

namespace
{
using Clock = std::chrono::steady_clock;

struct Next
{
	bool wanted = false;
	bool comesBack = false;
	bool expected = false;
	bool over = false;
	std::vector<std::string> arguments;
};
Next& Plan() noexcept
{
	static Next next;
	return next;
}
const Clock::time_point Started = Clock::now();

void LeaveLastWords(const std::string& words)
{
	CoopLobbyFolders folders;
	CoopLobbySettings settings;
	if (words.empty() || !OpenCoopLobbyFolders(folders, settings)) return;
	std::ofstream(folders.lastWords(), std::ios::binary | std::ios::trunc) << words;
}

std::string ClientLastWords()
{
	const FullEngineCoopClientRuntime& runtime = GetFullEngineCoopClientRuntime();
	const std::string words = FullEngineCoopClientEndNotice(
		runtime.error(), runtime.failureDiagnostic(), runtime.serverHost(), runtime.serverPort());
	// What follows is about the command line, which this player never saw.
	return words.substr(0, words.find("\n\n"));
}
}

void GoOnWithProcess(std::vector<std::string> arguments) noexcept
{
	Plan().arguments = std::move(arguments);
	Plan().wanted = true;
	gfProgramIsRunning = FALSE;
}

void ComeBackToCoopServer() noexcept
{
	Plan().comesBack = true;
	gfProgramIsRunning = FALSE;
}

void ExpectCoopServerAgain(bool expected) noexcept { Plan().expected = expected; }

void EndCoopProcessForGood() noexcept { Plan().over = true; }

bool ComingBackToCoopServer() noexcept
{
	if (Plan().comesBack || (Plan().expected && GetFullEngineCoopClientRuntime().failed())) return true;
	// The server was started again behind this client's back. One that has only just begun
	// does not try once more: it would never end.
	return IsFullEngineCoopClientProcess() && ProcessRelaunch::Possible() &&
		GetFullEngineCoopClientRuntime().error() == FullEngineCoopClientRuntimeError::LiveServerDescriptorMismatch &&
		Clock::now() - Started >= std::chrono::seconds(20);
}

bool GoOnInNewProcess(int exitStatus, const char* otherwise) noexcept
{
	try
	{
		if (Plan().over || !ProcessRelaunch::Possible()) return false;
		if (IsDedicatedCoopProcess())
			return !exitStatus && GetDedicatedCoopRuntime().startsAgainFromOlderSave() &&
				ProcessRelaunch::Run(CoopServerArgumentsAgain(ProcessRelaunch::Arguments()));
		if (IsFullEngineCoopClientProcess())
		{
			if (ComingBackToCoopServer()) return ProcessRelaunch::Run(ProcessRelaunch::Arguments());
			if (!GetFullEngineCoopClientOptions().fromMenu) return false;
			if (!exitStatus) return ProcessRelaunch::Run({});
			std::string words = ClientLastWords();
			if (words.empty() && otherwise) words = std::string("The game had to end. ") + otherwise;
			LeaveLastWords(words);
			return ProcessRelaunch::Run({"--coop-menu"});
		}
		return Plan().wanted && ProcessRelaunch::Run(Plan().arguments);
	}
	catch (...)
	{
		return false;
	}
}

bool CoopHostAsksToStop() noexcept
{
	static bool begun = false;
	static Clock::time_point next{};
	const Clock::time_point now = Clock::now();
	if (begun && now < next) return false;
	next = now + std::chrono::seconds(1);
	try
	{
		const std::string& folder = GetDedicatedServerOptions().stateDirectory;
		if (folder.empty()) return false;
		const std::filesystem::path state = std::filesystem::u8path(folder);
		const bool asked = begun && CoopStopRequested(state);
		// One left from an earlier evening asks nothing of this server.
		if (asked || !begun) ForgetCoopStopRequest(state);
		begun = true;
		return asked;
	}
	catch (...)
	{
		return false;
	}
}

std::wstring TakeCoopLastWords() noexcept
{
	try
	{
		CoopLobbyFolders folders;
		CoopLobbySettings settings;
		if (!OpenCoopLobbyFolders(folders, settings)) return {};
		std::string words;
		{
			std::ifstream input(folders.lastWords(), std::ios::binary);
			words.assign(std::istreambuf_iterator<char>(input), {});
		}
		std::error_code error;
		std::filesystem::remove(folders.lastWords(), error);
		return CoopTextFromUtf8(words.substr(0, 1024));
	}
	catch (...)
	{
		return {};
	}
}

bool OpenCoopLobbyFolders(CoopLobbyFolders& folders, CoopLobbySettings& settings) noexcept
{
	try
	{
		char* const own = SDL_GetPrefPath("JA2", "Co-op");
		if (!own) return false;
		folders.base = std::filesystem::u8path(std::string(own));
		SDL_free(own);
		(void)ReadCoopLobbySettings(folders.settings(), settings);
		folders.server = settings.serverFolder.empty() ? folders.base / "server" : std::filesystem::u8path(settings.serverFolder);
		folders.player = settings.playerFolder.empty() ? folders.base / "player" : std::filesystem::u8path(settings.playerFolder);
		std::error_code error;
		for (const auto& folder : {folders.server, folders.player})
		{
			(void)std::filesystem::create_directories(folder, error);
			if (!std::filesystem::is_directory(folder, error)) return false;
#ifndef _WIN32
			// The server and the client use none that others can look into.
			std::filesystem::permissions(folder, std::filesystem::perms::owner_all, error);
#endif
		}
		return true;
	}
	catch (...)
	{
		return false;
	}
}

std::wstring CoopTextFromUtf8(const std::string& text)
{
	char* const units = SDL_iconv_string(sizeof(wchar_t) == 2 ? "UTF-16LE" : "UTF-32LE", "UTF-8", text.c_str(), text.size() + 1);
	if (!units) return std::wstring(text.begin(), text.end());
	const std::wstring wide(reinterpret_cast<const wchar_t*>(units));
	SDL_free(units);
	return wide;
}

std::string CoopTextToUtf8(const std::wstring& text)
{
	char* const bytes = SDL_iconv_string("UTF-8", sizeof(wchar_t) == 2 ? "UTF-16LE" : "UTF-32LE",
		reinterpret_cast<const char*>(text.c_str()), (text.size() + 1) * sizeof(wchar_t));
	if (!bytes) return {};
	const std::string narrow(bytes);
	SDL_free(bytes);
	return narrow;
}
