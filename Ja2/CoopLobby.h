#ifndef JA2_COOP_LOBBY_H
#define JA2_COOP_LOBBY_H

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

// Hosting and joining a co-op campaign from the main menu, without a command line: what
// the lobby screen remembers, and the commands it starts the programs with. The commands
// are the ones docs/COOP_PLAYING.md gives; nothing here needs the game or its data.

// The player's own answers of last time. UTF-8.
struct CoopLobbySettings
{
	std::string name;
	// Where they joined last, as typed.
	std::string server;
	std::string campaign = "coop";
	std::uint16_t hostPort = 60005;
	// The folders of what is kept, for who wants them elsewhere. Empty: beside this file.
	std::string serverFolder;
	std::string playerFolder;
};

// What is missing or makes no sense in the file is left as it was. False: no file.
bool ReadCoopLobbySettings(const std::filesystem::path& file, CoopLobbySettings& settings) noexcept;
bool WriteCoopLobbySettings(const std::filesystem::path& file, const CoopLobbySettings& settings) noexcept;

// "address", "address:port" or "[v6 address]:port". False when it is none.
bool ParseCoopServerAddress(const std::string& typed, std::string& host, std::uint16_t& port);
// The campaign's name as its folder can have it: letters, digits, - and _. Empty when
// nothing of it can be used.
std::string CoopCampaignId(const std::string& typed);

// hosting: it is the server this player started.
std::vector<std::string> CoopJoinArguments(const CoopLobbySettings& settings, const std::string& host,
	std::uint16_t port, const std::string& playerFolder, bool hosting = false);
// seed and difficulty (stock's levels, from 1; 0 leaves it to the game's own settings)
// count for a new campaign only.
std::vector<std::string> CoopHostArguments(const CoopLobbySettings& settings, const std::string& serverFolder,
	bool resume, std::uint64_t seed, unsigned difficulty = 0);
// The same server once more, going on from its campaign's newest save.
std::vector<std::string> CoopServerArgumentsAgain(const std::vector<std::string>& arguments);
// Whether this campaign was started before in that folder.
bool CoopCampaignExists(const std::filesystem::path& serverFolder, const std::string& campaign) noexcept;
// A campaign that was hosted before, and the time in it when it was saved last.
struct CoopHostedCampaign
{
	std::string name;
	std::uint32_t day = 0;
	std::uint8_t hour = 0, minute = 0;
};
// Those in that folder, the one played last first.
std::vector<CoopHostedCampaign> CoopHostedCampaigns(const std::filesystem::path& serverFolder) noexcept;

// What the log of a server that is starting says.
enum class CoopHostState : std::uint8_t
{
	Starting,
	// Players can join.
	Ready,
	// Another server has this campaign open: most likely the one of last time.
	CampaignInUse,
	PortInUse,
	// It gave up; the words are its own.
	Failed
};
CoopHostState ReadCoopServerLog(const std::string& log, bool running, std::string& words);

// How the host's game asks the server it started to stop, as Ctrl+C does for one in a
// terminal: a file in the server's own folder, which only this user can write.
bool AskCoopServerToStop(const std::filesystem::path& serverFolder) noexcept;
// Server: forgets an older request. Then, about once a second, whether there is a new one.
void ForgetCoopStopRequest(const std::filesystem::path& serverFolder) noexcept;
bool CoopStopRequested(const std::filesystem::path& serverFolder) noexcept;

#endif
