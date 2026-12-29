#include "CoopLobby.h"
#include "DedicatedCampaignStore.h"

#include "CoopClientSettings.h"

#include "DedicatedServerOptions.h"
#include "FullEngineCoopClientOptions.h"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>
#include <vector>

namespace
{
int failures = 0;
void Check(int line, bool passed, const char* what)
{
	if (passed) return;
	++failures;
	std::printf("FAIL %d: %s\n", line, what);
}
#define CHECK(...) Check(__LINE__, __VA_ARGS__)

std::vector<const char*> Words(const std::vector<std::string>& arguments)
{
	std::vector<const char*> words{"ja2"};
	for (const std::string& argument : arguments) words.push_back(argument.c_str());
	return words;
}

#ifdef _WIN32
const std::string Folder = "C:\\Users\\player\\my co-op";
#else
const std::string Folder = "/home/player/my co-op";
#endif

void TestAddress()
{
	std::string host;
	std::uint16_t port = 0;
	CHECK(ParseCoopServerAddress(" 192.0.2.7 ", host, port) && host == "192.0.2.7" && port == 60005, "an address alone has the usual port");
	CHECK(ParseCoopServerAddress("game.example:61000", host, port) && host == "game.example" && port == 61000, "a name with a port");
	CHECK(ParseCoopServerAddress("[2001:db8::1]:61000", host, port) && host == "2001:db8::1" && port == 61000, "a long address with a port");
	CHECK(ParseCoopServerAddress("2001:db8::1", host, port) && host == "2001:db8::1" && port == 60005, "and without");
	for (const char* const wrong : {"", "   ", ":60005", "host:", "host:0", "host:70000", "host:6x", "two words", "-host", "[::1", "[::1]60005", "http://x"})
		CHECK(!ParseCoopServerAddress(wrong, host, port), wrong);
	CHECK(host == "2001:db8::1" && port == 60005, "a wrong one changes nothing");
}

void TestCommands()
{
	CoopLobbySettings settings;
	settings.name = "Anna de Vries";
	settings.campaign = "Our-campaign";
	const auto join = CoopJoinArguments(settings, "192.0.2.7", 61000, Folder);
	auto words = Words(join);
	const auto client = ParseFullEngineCoopClientOptions(static_cast<int>(words.size()), words.data());
	CHECK(client && client.options.enabled && client.options.fromMenu && client.options.serverHost == "192.0.2.7" &&
		client.options.serverPort == 61000 && client.options.stateDirectory == Folder && client.options.playerName == settings.name,
		"the game takes the lobby's command for a client");
	CHECK(ParseDedicatedServerOptions(static_cast<int>(words.size()), words.data()) &&
		!ParseDedicatedServerOptions(static_cast<int>(words.size()), words.data()).options.enabled, "which is no server");
	CHECK(!client.options.hosting, "nor the player who hosts one");
	const auto own = CoopJoinArguments(settings, "127.0.0.1", 60005, Folder, true);
	words = Words(own);
	const auto host = ParseFullEngineCoopClientOptions(static_cast<int>(words.size()), words.data());
	CHECK(host && host.options.hosting && host.options.fromMenu, "who hosts knows it");

	const auto fresh = CoopHostArguments(settings, Folder, false, 1234567890123u, 3);
	words = Words(fresh);
	const auto server = ParseDedicatedServerOptions(static_cast<int>(words.size()), words.data());
	CHECK(server && server.options.enabled && server.options.mode == DedicatedServerMode::Coop &&
		server.options.campaignAction == DedicatedCampaignAction::Create && server.options.campaignSeed == 1234567890123u &&
		server.options.coopBindAddress == "0.0.0.0" && server.options.coopPort == 60005 && server.options.stateDirectory == Folder &&
		server.options.campaignChoices.difficulty == 3, "and the one for a new campaign");
	const auto plain = CoopHostArguments(settings, Folder, false, 7);
	words = Words(plain);
	const auto unchosen = ParseDedicatedServerOptions(static_cast<int>(words.size()), words.data());
	CHECK(unchosen && !unchosen.options.campaignChoices.difficulty, "also without a choice");
	const auto older = CoopHostArguments(settings, Folder, true, 0, 3);
	words = Words(older);
	const auto resumed = ParseDedicatedServerOptions(static_cast<int>(words.size()), words.data());
	CHECK(resumed && resumed.options.campaignAction == DedicatedCampaignAction::Resume, "and for one that goes on");

	const auto again = CoopServerArgumentsAgain(fresh);
	words = Words(again);
	const auto next = ParseDedicatedServerOptions(static_cast<int>(words.size()), words.data());
	CHECK(next && next.options.campaignAction == DedicatedCampaignAction::Resume &&
		next.options.campaignId == server.options.campaignId && next.options.coopPort == 60005, "a new campaign's server starts again as one that goes on");
	CHECK(CoopServerArgumentsAgain(again) == again, "and again");
	const std::vector<std::string> typed{"--dedicated", "--Campaign-Action", "new", "--campaign", "x", "--campaign-seed", "5",
		"--campaign-start=laptop", "--dedicated-coop-port", "61000"};
	CHECK(CoopServerArgumentsAgain(typed) == std::vector<std::string>({"--dedicated", "--campaign", "x",
		"--dedicated-coop-port", "61000", "--campaign-action=resume"}), "however the command was typed");
}

void TestNames()
{
	CHECK(CoopCampaignId("  Our first campaign! ") == "Our-first-campaign" && CoopCampaignId("--x") == "x" &&
		CoopCampaignId("\xc3\xa9\xc3\xa9").empty() && CoopCampaignId(std::string(200, 'a')).size() == 40, "a name for the folder");
	std::error_code error;
	const std::filesystem::path root = std::filesystem::temp_directory_path() / ("coop-lobby-tests-" + std::to_string(
		static_cast<unsigned long long>(std::filesystem::file_time_type::clock::now().time_since_epoch().count())));
	std::filesystem::create_directories(root / "campaigns" / "campaign-our", error);
	CHECK(!CoopCampaignExists(root, "Our"), "a folder alone is no campaign");
	std::ofstream(root / "campaigns" / "campaign-our" / "manifest-b.bin") << "x";
	CHECK(CoopCampaignExists(root, "Our") && !CoopCampaignExists(root, "other"), "one that was saved is");

	CHECK(CoopHostedCampaigns(root).empty() && CoopHostedCampaigns(root / "nowhere").empty(), "what is no save is not listed");
	const auto save = [&](const char* folder, const char* name, std::uint64_t generation, std::uint64_t minutes, int age) {
		DedicatedCampaignManifest manifest;
		manifest.identity.campaignId = name;
		manifest.identity.runtimeFingerprint = {1, 2, 3};
		manifest.identity.contentManifestSha256.fill(4);
		manifest.identity.campaignSeed = 5;
		manifest.slot = generation % 2 ? DedicatedCampaignSlot::A : DedicatedCampaignSlot::B;
		manifest.generation = generation;
		manifest.checkpointSize = 6;
		manifest.checkpointSha256.fill(7);
		manifest.worldMinutes = minutes;
		DedicatedCampaignManifestBytes bytes{};
		CHECK(EncodeDedicatedCampaignManifest(manifest, bytes), "a save's manifest");
		const auto at = root / "campaigns" / folder;
		std::filesystem::create_directories(at, error);
		const auto to = at / (generation % 2 ? "manifest-a.bin" : "manifest-b.bin");
		std::ofstream(to, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
		std::filesystem::last_write_time(to, std::filesystem::file_time_type::clock::now() - std::chrono::hours(age), error);
	};
	save("campaign-summer-02", "Summer-02", 3, 5 * 24 * 60 + 12 * 60 + 34, 50);
	save("campaign-summer-02", "Summer-02", 4, 6 * 24 * 60 + 7 * 60 + 5, 30);
	save("campaign-our", "Our", 1, 24 * 60, 2);
	save("other", "Other", 1, 24 * 60, 1);
	const auto hosted = CoopHostedCampaigns(root);
	CHECK(hosted.size() == 2 && hosted[0].name == "Our" && hosted[1].name == "Summer-02", "the one played last comes first");
	CHECK(hosted.size() == 2 && hosted[1].day == 6 && hosted[1].hour == 7 && hosted[1].minute == 5, "with the time of its newest save");

	const auto file = root / "settings.txt";
	CoopLobbySettings settings, back;
	CHECK(!ReadCoopLobbySettings(file, back) && back.campaign == "coop" && back.hostPort == 60005, "no file, no settings");
	settings.name = "Anna = best";
	settings.server = "[::1]:61000";
	settings.campaign = "one";
	settings.hostPort = 61001;
	settings.playerFolder = Folder;
	CHECK(WriteCoopLobbySettings(file, settings) && ReadCoopLobbySettings(file, back) && back.name == settings.name &&
		back.server == settings.server && back.campaign == "one" && back.hostPort == 61001 && back.playerFolder == Folder &&
		back.serverFolder.empty(), "they are remembered");
	std::ofstream(file, std::ios::binary | std::ios::trunc) << "name=" << std::string(500, 'x') << "\r\nhost-port=99999\r\ncampaign=!!\r\nserver-folder=here\r\n"
		"rubbish\r\nserver=a\x01" "b\r\n";
	CoopLobbySettings spoiled;
	CHECK(ReadCoopLobbySettings(file, spoiled) && spoiled.name.empty() && spoiled.hostPort == 60005 && spoiled.campaign == "coop" &&
		spoiled.serverFolder.empty() && spoiled.server.empty(), "nonsense in the file is left out");

	CHECK(!CoopStopRequested(root) && AskCoopServerToStop(root) && CoopStopRequested(root), "the host asks the server to stop");
	ForgetCoopStopRequest(root);
	CHECK(!CoopStopRequested(root), "once");
	std::filesystem::remove_all(root, error);
}

void TestOwnSettings()
{
	std::error_code error;
	const std::filesystem::path root = std::filesystem::temp_directory_path() / ("coop-settings-tests-" + std::to_string(
		static_cast<unsigned long long>(std::filesystem::file_time_type::clock::now().time_since_epoch().count())));
	const std::filesystem::path first = root / "first", second = root / "second";
	std::filesystem::create_directories(first, error);
	std::filesystem::create_directories(second, error);
	CHECK(!RestoreCoopClientSettings(root, first) && !std::filesystem::exists(first / "Ja2_Settings.ini"),
		"a player's first evening has stock's own options");
	CHECK(!KeepCoopClientSettings(root, first) && !BeginCoopClientSettings(root, first), "and nothing to keep");
	const std::string options = "[JA2 Game Settings]\r\nMUSIC_VOLUME = 40\r\n";
	// The game's own file system may have written it in small letters.
	std::ofstream(first / "ja2_settings.INI", std::ios::binary) << options;
	CHECK(KeepCoopClientSettings(root, first) && RestoreCoopClientSettings(root, second), "the options go along to the next evening");
	{
		std::ifstream input(second / "Ja2_Settings.ini", std::ios::binary);
		CHECK(std::string(std::istreambuf_iterator<char>(input), {}) == options, "as they were");
	}
	std::ofstream(first / "ja2_settings.INI", std::ios::binary | std::ios::trunc) << "[JA2 Game Settings]\r\nMUSIC_VOLUME = 90\r\n";
	CHECK(!BeginCoopClientSettings(root, first) && RestoreCoopClientSettings(root, second), "the options of their own games come along once only");
	{
		std::ifstream input(second / "Ja2_Settings.ini", std::ios::binary);
		CHECK(std::string(std::istreambuf_iterator<char>(input), {}) == options, "and replace none a player chose in co-op");
	}
	std::filesystem::remove(root / "player-options.ini", error);
	CHECK(BeginCoopClientSettings(root, first) && std::filesystem::exists(root / "player-options.ini"), "the first evening begins with them");
	std::ofstream(first / "ja2_settings.INI", std::ios::binary | std::ios::trunc) << "";
	CHECK(!KeepCoopClientSettings(root, first) && RestoreCoopClientSettings(root, second), "an empty file does not replace them");
	std::filesystem::remove_all(root, error);
}

void TestServerLog()
{
	std::string words;
	const std::string ready = "[dedicated] co-op campaign created; admission listening on 0.0.0.0:60005\n";
	CHECK(ReadCoopServerLog("", true, words) == CoopHostState::Starting, "it starts");
	CHECK(ReadCoopServerLog(ready, true, words) == CoopHostState::Ready, "players can join");
	CHECK(ReadCoopServerLog(ready, false, words) == CoopHostState::Failed, "not when it is gone again");
	CHECK(ReadCoopServerLog("... stage=campaign.prepare; reason=x; detail=campaign lock held; y\n", false, words) == CoopHostState::CampaignInUse, "another one runs");
	CHECK(ReadCoopServerLog("... reason=listener transport start failed; x\n", false, words) == CoopHostState::PortInUse, "the port is taken");
	CHECK(ReadCoopServerLog("[dedicated] one\n[dedicated] There is no room.\r\n[dedicated] failed: x; stage=y; detail=z\nother", false, words) ==
		CoopHostState::Failed && words == "There is no room.", "or it says why it gave up");
	CHECK(ReadCoopServerLog("", false, words) == CoopHostState::Failed && words.empty(), "or nothing");
}
}

int main()
{
	TestAddress();
	TestCommands();
	TestNames();
	TestOwnSettings();
	TestServerLog();
	if (!failures) std::puts("coop_lobby_tests passed");
	return failures ? 1 : 0;
}
