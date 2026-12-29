#include "CoopLobby.h"
#include "DedicatedCampaignStore.h"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

namespace
{
constexpr const char* StopFile = "stop-request";
constexpr std::size_t LargestSettings = 16384;

bool PlainText(const std::string& text, std::size_t maximum) noexcept
{
	return text.size() <= maximum && std::none_of(text.begin(), text.end(),
		[](char letter) { return static_cast<unsigned char>(letter) < 0x20u || letter == 0x7f; });
}

bool ReadPort(const std::string& text, std::uint16_t& port) noexcept
{
	unsigned value = 0;
	const char* const last = text.data() + text.size();
	const auto parsed = std::from_chars(text.data(), last, value);
	if (parsed.ec != std::errc{} || parsed.ptr != last || !value || value > 65535u) return false;
	port = static_cast<std::uint16_t>(value);
	return true;
}

std::string Trimmed(const std::string& text)
{
	const auto first = text.find_first_not_of(" \t\r\n");
	return first == std::string::npos ? std::string() : text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

bool Starts(const std::string& text, const char* with) { return text.rfind(with, 0) == 0; }

// A full path outside this user's reach is refused by the programs themselves.
bool FullPath(const std::string& text)
{
	try { return !text.empty() && std::filesystem::u8path(text).is_absolute(); }
	catch (...) { return false; }
}
}

bool ReadCoopLobbySettings(const std::filesystem::path& file, CoopLobbySettings& settings) noexcept
{
	try
	{
		std::ifstream input(file, std::ios::binary);
		if (!input) return false;
		std::size_t read = 0;
		for (std::string line; read < LargestSettings && std::getline(input, line);)
		{
			read += line.size() + 1;
			if (!line.empty() && line.back() == '\r') line.pop_back();
			const auto equals = line.find('=');
			if (equals == std::string::npos) continue;
			const std::string key = line.substr(0, equals), value = line.substr(equals + 1);
			if (!PlainText(value, 4096)) continue;
			if (key == "name" && value.size() <= 80) settings.name = value;
			else if (key == "server" && value.size() <= 260) settings.server = value;
			else if (key == "campaign" && !CoopCampaignId(value).empty()) settings.campaign = CoopCampaignId(value);
			else if (key == "host-port") (void)ReadPort(value, settings.hostPort);
			else if (key == "server-folder" && FullPath(value)) settings.serverFolder = value;
			else if (key == "player-folder" && FullPath(value)) settings.playerFolder = value;
		}
		return true;
	}
	catch (...)
	{
		return false;
	}
}

bool WriteCoopLobbySettings(const std::filesystem::path& file, const CoopLobbySettings& settings) noexcept
{
	try
	{
		std::filesystem::path fresh = file;
		fresh += ".new";
		{
			std::ofstream output(fresh, std::ios::binary | std::ios::trunc);
			output << "name=" << settings.name << "\nserver=" << settings.server << "\ncampaign=" << settings.campaign <<
				"\nhost-port=" << settings.hostPort << '\n';
			if (!settings.serverFolder.empty()) output << "server-folder=" << settings.serverFolder << '\n';
			if (!settings.playerFolder.empty()) output << "player-folder=" << settings.playerFolder << '\n';
			output.close();
			if (output.fail()) return false;
		}
		std::error_code error;
		std::filesystem::rename(fresh, file, error);
		return !error;
	}
	catch (...)
	{
		return false;
	}
}

bool ParseCoopServerAddress(const std::string& typed, std::string& host, std::uint16_t& port)
{
	const std::string text = Trimmed(typed);
	std::string name = text, number;
	if (!text.empty() && text.front() == '[')
	{
		const auto close = text.find(']');
		if (close == std::string::npos) return false;
		name = text.substr(1, close - 1);
		if (close + 1 < text.size())
		{
			if (text[close + 1] != ':') return false;
			number = text.substr(close + 2);
			if (number.empty()) return false;
		}
	}
	else if (std::count(text.begin(), text.end(), ':') == 1)
	{
		const auto colon = text.find(':');
		name = text.substr(0, colon);
		number = text.substr(colon + 1);
		if (number.empty()) return false;
	}
	std::uint16_t chosen = 60005;
	if (!number.empty() && !ReadPort(number, chosen)) return false;
	// The same letters the command line takes (FullEngineCoopClientOptions.cpp).
	if (name.empty() || name.size() > 253 || name.front() == '-' || std::any_of(name.begin(), name.end(), [](char letter) {
		const auto code = static_cast<unsigned char>(letter);
		return code <= 0x20u || code >= 0x7fu || code == '/' || code == '\\' || code == '?' || code == '#' || code == '@' ||
			code == '[' || code == ']';
	})) return false;
	host = name;
	port = chosen;
	return true;
}

std::string CoopCampaignId(const std::string& typed)
{
	std::string id;
	for (const char letter : Trimmed(typed))
	{
		const bool plain = (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') ||
			(letter >= '0' && letter <= '9') || letter == '-' || letter == '_';
		if (plain) id.push_back(letter);
		else if (letter == ' ' && !id.empty() && id.back() != '-') id.push_back('-');
		if (id.size() >= 40) break;
	}
	while (!id.empty() && id.back() == '-') id.pop_back();
	// Never one that reads as an option.
	while (!id.empty() && id.front() == '-') id.erase(id.begin());
	return id;
}

std::vector<std::string> CoopJoinArguments(const CoopLobbySettings& settings, const std::string& host,
	std::uint16_t port, const std::string& playerFolder, bool hosting)
{
	std::vector<std::string> arguments{"--coop-client", "--coop-server=" + host, "--coop-port=" + std::to_string(port),
		"--coop-state-dir=" + playerFolder, "--coop-from-menu"};
	if (hosting) arguments.push_back("--coop-hosting");
	if (!settings.name.empty()) arguments.push_back("--coop-name=" + settings.name);
	return arguments;
}

std::vector<std::string> CoopHostArguments(const CoopLobbySettings& settings, const std::string& serverFolder,
	bool resume, std::uint64_t seed, unsigned difficulty)
{
	std::vector<std::string> arguments{"--dedicated", "--dedicated-mode=coop", "--campaign=" + settings.campaign,
		std::string("--campaign-action=") + (resume ? "resume" : "new"), "--dedicated-state-dir=" + serverFolder,
		// Everybody who has the address can reach it, not this computer alone.
		"--dedicated-coop-bind=0.0.0.0", "--dedicated-coop-port=" + std::to_string(settings.hostPort)};
	if (!resume) arguments.push_back("--campaign-seed=" + std::to_string(seed));
	if (!resume && difficulty) arguments.push_back("--campaign-difficulty=" + std::to_string(difficulty));
	return arguments;
}

std::vector<std::string> CoopServerArgumentsAgain(const std::vector<std::string>& arguments)
{
	std::vector<std::string> again;
	for (std::size_t i = 0; i < arguments.size(); ++i)
	{
		std::string option = arguments[i].substr(0, arguments[i].find('='));
		std::transform(option.begin(), option.end(), option.begin(), [](char letter) {
			return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter; });
		// How a new campaign begins counts only for a new one; which campaign it is stays.
		if (!Starts(option, "--campaign-"))
		{
			again.push_back(arguments[i]);
			continue;
		}
		if (arguments[i].find('=') == std::string::npos && i + 1 < arguments.size() && !Starts(arguments[i + 1], "-")) ++i;
	}
	again.push_back("--campaign-action=resume");
	return again;
}

std::vector<CoopHostedCampaign> CoopHostedCampaigns(const std::filesystem::path& serverFolder) noexcept
{
	struct Found
	{
		CoopHostedCampaign campaign;
		std::filesystem::file_time_type saved;
	};
	std::vector<CoopHostedCampaign> campaigns;
	try
	{
		std::vector<Found> found;
		std::error_code error;
		std::filesystem::directory_iterator folder(serverFolder / "campaigns", error);
		for (; !error && folder != std::filesystem::directory_iterator{}; folder.increment(error))
		{
			const std::string name = folder->path().filename().u8string();
			if (!Starts(name, "campaign-")) continue;
			DedicatedCampaignManifest newest;
			Found one;
			for (const char* const file : {"manifest-a.bin", "manifest-b.bin"})
			{
				DedicatedCampaignManifestBytes bytes{};
				std::ifstream input(folder->path() / file, std::ios::binary);
				input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
				DedicatedCampaignManifest manifest;
				if (!input || DecodeDedicatedCampaignManifest(bytes.data(), bytes.size(), manifest) !=
					DedicatedCampaignManifestDecodeError::None || manifest.generation <= newest.generation) continue;
				std::error_code unknown;
				one.saved = std::filesystem::last_write_time(folder->path() / file, unknown);
				newest = std::move(manifest);
			}
			if (!newest.generation) continue;
			one.campaign.name = newest.identity.campaignId;
			one.campaign.day = static_cast<std::uint32_t>(newest.worldMinutes / (24 * 60));
			one.campaign.hour = static_cast<std::uint8_t>(newest.worldMinutes / 60 % 24);
			one.campaign.minute = static_cast<std::uint8_t>(newest.worldMinutes % 60);
			found.push_back(std::move(one));
		}
		std::sort(found.begin(), found.end(), [](const Found& left, const Found& right) {
			return left.saved != right.saved ? left.saved > right.saved : left.campaign.name < right.campaign.name; });
		for (Found& one : found) campaigns.push_back(std::move(one.campaign));
	}
	catch (...) {}
	return campaigns;
}

bool CoopCampaignExists(const std::filesystem::path& serverFolder, const std::string& campaign) noexcept
{
	try
	{
		std::error_code error;
		std::string id = campaign;
		std::transform(id.begin(), id.end(), id.begin(), [](char letter) {
			return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter; });
		const auto folder = serverFolder / "campaigns" / ("campaign-" + id);
		// A folder without a manifest is one whose first start did not get that far.
		for (const char* const manifest : {"manifest-a.bin", "manifest-b.bin"})
			if (std::filesystem::is_regular_file(folder / manifest, error)) return true;
		return false;
	}
	catch (...)
	{
		return false;
	}
}

CoopHostState ReadCoopServerLog(const std::string& log, bool running, std::string& words)
{
	words.clear();
	if (log.find("admission listening") != std::string::npos && running) return CoopHostState::Ready;
	if (running) return CoopHostState::Starting;
	if (log.find("campaign lock held") != std::string::npos) return CoopHostState::CampaignInUse;
	if (log.find("listener transport start failed") != std::string::npos) return CoopHostState::PortInUse;
	// The last line of its own that is a sentence, not one of the exact ones for the log.
	std::size_t at = 0;
	while (at < log.size())
	{
		const std::size_t end = (std::min)(log.find('\n', at), log.size());
		const std::string line = Trimmed(log.substr(at, end - at));
		at = end + 1;
		if (Starts(line, "[dedicated] ") && line.find("stage=") == std::string::npos && line.find("detail=") == std::string::npos)
			words = line.substr(12);
	}
	return CoopHostState::Failed;
}

bool AskCoopServerToStop(const std::filesystem::path& serverFolder) noexcept
{
	try
	{
		std::ofstream request(serverFolder / StopFile, std::ios::binary | std::ios::trunc);
		request << "stop\n";
		request.close();
		return !request.fail();
	}
	catch (...)
	{
		return false;
	}
}

void ForgetCoopStopRequest(const std::filesystem::path& serverFolder) noexcept
{
	try
	{
		std::error_code error;
		std::filesystem::remove(serverFolder / StopFile, error);
	}
	catch (...) {}
}

bool CoopStopRequested(const std::filesystem::path& serverFolder) noexcept
{
	try
	{
		std::error_code error;
		return std::filesystem::exists(serverFolder / StopFile, error) && !error;
	}
	catch (...)
	{
		return false;
	}
}
