// The server's side of the saved games, the names and the shared options, with the real
// game settings: what a player may ask, what is refused, and whose each option is.
#include "CoopSharedOptions.h"
#include "DedicatedCoopOptions.h"
#include "DedicatedCoopPlayers.h"
#include "DedicatedCoopSaves.h"

#include "Game Clock.h"
#include "GameContext.h"
#include "GameSettings.h"

#include <Multiplayer/CoopPlayers.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <system_error>
#include <vector>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{
	std::fprintf(stderr, "ShutdownWithErrorBox: %s\n", message ? message : "");
	std::exit(1);
}

using namespace CoopSession;
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)

using Write = void (*)(const CoopBookView&, CoopBookPublisher&);
// One player's pages of one chapter as they went out.
std::map<std::uint8_t, std::vector<std::uint8_t>> Pages(Write write, const CoopBookView& view)
{
	std::map<std::uint8_t, std::vector<std::uint8_t>> pages;
	CoopBookPublisher book;
	write(view, book);
	book.flush(TransportPeer{}, 1, [&](const std::uint8_t* bytes, std::size_t size) {
		CoopBookPage page;
		if (DecodeCoopBookPage(bytes, size, page)) pages[page.number] = page.bytes;
		return true;
	});
	return pages;
}

CoopBookOrder Order(std::uint16_t kind, const CoopBookWriter& writer)
{
	CoopBookOrder order;
	order.kind = kind;
	order.bytes = writer.bytes();
	return order;
}

CoopBookOrder Save(std::uint8_t slot, const wchar_t* name)
{
	CoopBookWriter writer;
	writer.u8(slot);
	writer.text(name, MaximumCoopSaveNameUnits);
	return Order(CoopSaveOrder, writer);
}

void TestOptions(const CoopBookView& view)
{
	std::set<unsigned> shared;
	for (unsigned option = 0; option < NUM_GAME_OPTIONS; ++option)
	{
		CoopSharedOption which{};
		if (OwnerOfCoopOption(static_cast<UINT8>(option), which) != CoopOptionOwner::Campaign) continue;
		shared.insert(static_cast<unsigned>(which));
		CHECK(CoopSharedOptionRows[static_cast<std::size_t>(which)].option == option, "a shared option is the switch it says");
	}
	CHECK(shared.size() == CoopSharedOptionCount, "every shared option is one switch of stock's screen");
	CoopSharedOption none{};
	for (const UINT8 option : {TOPTION_SPEECH, TOPTION_SUBTITLES, TOPTION_TOGGLE_TREE_TOPS})
		CHECK(OwnerOfCoopOption(option, none) == CoopOptionOwner::Player, "sound and pictures are each player's own");
	for (const UINT8 option : {TOPTION_TRACERS_FOR_SINGLE_FIRE, TOPTION_SLEEPWAKE_NOTIFICATION, TOPTION_GL_HIGH_ANGLE})
		CHECK(OwnerOfCoopOption(option, none) == CoopOptionOwner::Campaign, "what only the server reads is not a player's own");
	for (const UINT8 option : {TOPTION_ALLOW_REAL_TIME_SNEAK, TOPTION_TOGGLE_TURN_MODE})
		CHECK(OwnerOfCoopOption(option, none) == CoopOptionOwner::Campaign, "what any player's key switches the options screen switches too");
	for (const UINT8 option : {TOPTION_USE_AUTO_SAVE, TOPTION_AUTO_FAST_FORWARD_MODE, TOPTION_FORCE_BOBBY_RAY_SHIPMENTS})
		CHECK(OwnerOfCoopOption(option, none) == CoopOptionOwner::Nobody, "what the server decides nobody switches");

	gGameSettings.fOptions[TOPTION_ZOMBIES] = TRUE;
	gGameSettings.fOptions[TOPTION_ALLOW_CROWS] = FALSE;
	const auto pages = Pages(&WriteDedicatedCoopOptions, view);
	CoopSharedOptions options;
	CHECK(pages.count(0) && ReadCoopSharedOptions(pages.at(0), options) && options.on(CoopSharedOption::Zombies) &&
		!options.on(CoopSharedOption::Crows), "the page has what the server has");

	CoopBookWriter same;
	same.u8(static_cast<std::uint8_t>(CoopSharedOption::Zombies));
	same.flag(true);
	CHECK(RunDedicatedCoopSharedOption(view, Order(CoopSharedOptionOrder, same)).outcome == CoopBookOutcome::Applied &&
		gGameSettings.fOptions[TOPTION_ZOMBIES], "what is so already stays so");
	// As stock's Ctrl+T does, which the server carries out for the players.
	const bool forced = !options.on(CoopSharedOption::ForcedTurnMode);
	gGameSettings.fOptions[TOPTION_TOGGLE_TURN_MODE] = forced ? TRUE : FALSE;
	const auto later = Pages(&WriteDedicatedCoopOptions, view);
	CHECK(later.count(0) && ReadCoopSharedOptions(later.at(0), options) && options.on(CoopSharedOption::ForcedTurnMode) == forced &&
		options.on(CoopSharedOption::Zombies), "a switch that a player's key turned shows in everybody's options");
	CoopBookWriter wrong;
	wrong.u8(CoopSharedOptionCount);
	wrong.flag(true);
	CHECK(RunDedicatedCoopSharedOption(view, Order(CoopSharedOptionOrder, wrong)).outcome == CoopBookOutcome::Invalid,
		"an option that is not shared is refused");
}

void TestNames(const CoopBookView& anna, const CoopBookView& other)
{
	CoopBookWriter name;
	name.text(L" Anna\n", MaximumCoopPlayerNameUnits);
	CHECK(RunDedicatedCoopPlayerName(anna, Order(CoopPlayerNameOrder, name)).outcome == CoopBookOutcome::Applied &&
		DedicatedCoopPlayerName(anna.player) == L"Anna", "a player says their name");
	CHECK(RunDedicatedCoopPlayerName(other, Order(CoopPlayerNameOrder, name)).outcome == CoopBookOutcome::Applied &&
		DedicatedCoopPlayerName(other.player) == L"Anna (2)", "another one of that name has a number");
	CoopBookWriter empty;
	empty.text(L"  ", MaximumCoopPlayerNameUnits);
	CHECK(RunDedicatedCoopPlayerName(anna, Order(CoopPlayerNameOrder, empty)).outcome == CoopBookOutcome::Invalid &&
		DedicatedCoopPlayerName(anna.player) == L"Anna", "no name changes nothing");
	CHECK(RunDedicatedCoopChatSay(anna, Order(CoopChatSayOrder, empty)).outcome == CoopBookOutcome::Invalid, "nothing said is no line");
}

void TestSaves(const CoopBookView& anna)
{
	CHECK(RunDedicatedCoopSave(anna, Save(20, L"Early")).outcome == CoopBookOutcome::Refused && !DedicatedCoopSaveWaits(0),
		"without a folder nothing is saved");
	std::error_code error;
	const std::filesystem::path root = std::filesystem::temp_directory_path() / ("native-coop-saves-" + std::to_string(
		static_cast<unsigned long long>(std::filesystem::file_time_type::clock::now().time_since_epoch().count())));
	std::filesystem::create_directories(root, error);
	DedicatedCampaignIdentity identity;
	identity.campaignId = "our-campaign";
	CHECK(OpenDedicatedCoopSaves(root, identity), "the campaign has a folder for them");
	ObserveDedicatedCoopSaves({anna.player}, 1000);
	gGameOptions.ubDifficultyLevel = DIF_LEVEL_HARD;

	const auto pages = Pages(&WriteDedicatedCoopSaves, anna);
	std::vector<CoopSavedGame> games;
	CoopLoadQuestion question;
	CHECK(pages.count(0) && ReadCoopSavedGames(pages.at(0), games) && games.empty(), "no game is kept yet");
	CHECK(pages.count(1) && ReadCoopLoadQuestion(pages.at(1), question) && question.maySave && !question.loading &&
		!question.question, "nobody asks, and saving is allowed");
	CHECK(question.choices.difficulty == DIF_LEVEL_HARD, "the players' list shows the campaign's own difficulty");

	const CoopBookAnswer taken = RunDedicatedCoopSave(anna, Save(CoopFirstAutoSaveSlot, L"Mine"));
	CHECK(taken.outcome == CoopBookOutcome::Refused && !taken.text.empty() && !DedicatedCoopSaveWaits(1000),
		"the server's own places are not for the players, and they are told so");
	CHECK(RunDedicatedCoopSave(anna, Save(20, L"Before\nDrassen")).outcome == CoopBookOutcome::Applied, "a player saves");
	CHECK(DedicatedCoopSaveWaits(1000), "and it waits for a moment that allows it");
	CHECK(RunDedicatedCoopSave(anna, Save(21, L"Again")).outcome == CoopBookOutcome::Applied, "it holds up no other one");
	FinishDedicatedCoopSaves(nullptr);
	CHECK(!DedicatedCoopSaveWaits(9000), "one checkpoint is for everything that waits, also when it cannot be made");
	CHECK(RunDedicatedCoopSave(anna, Save(20, L"Once more")).outcome == CoopBookOutcome::Applied && DedicatedCoopSaveWaits(9000),
		"it can be asked again");
	DropDedicatedCoopSaves(L"no");
	CHECK(!DedicatedCoopSaveWaits(9000), "and forgotten");

	CoopBookWriter load;
	load.u8(20);
	load.u64(1);
	CHECK(RunDedicatedCoopLoad(anna, Order(CoopLoadOrder, load)).outcome == CoopBookOutcome::Stale, "a game that is not there cannot be loaded");
	CoopBookWriter answer;
	answer.u64(1);
	answer.flag(true);
	CHECK(RunDedicatedCoopLoadAnswer(anna, Order(CoopLoadAnswerOrder, answer)).outcome == CoopBookOutcome::Stale, "no question, no answer");
	CHECK(!AgreedDedicatedCoopLoad(100000), "and nothing is loaded");

	CHECK(RunDedicatedCoopSave(anna, Save(20, L"Old")).outcome == CoopBookOutcome::Applied, "a save of the old campaign");
	CHECK(OpenDedicatedCoopSaves(root, identity) && !DedicatedCoopSaveWaits(9000), "another campaign begins without a wish");
	ObserveDedicatedCoopSaves({anna.player}, 2000);
	CHECK(RunDedicatedCoopSave(anna, Save(CoopQuickSaveSlot, L"x")).outcome == CoopBookOutcome::Applied &&
		DedicatedCoopSaveWaits(2000), "there is a quick save");
	// Extreme iron man: only in one minute of the day, and this is another hour.
	const GAME_OPTIONS options = gGameOptions;
	const UINT8 hour = gGameExternalOptions.ubExtremeIronManSavingHour;
	gGameOptions.fIronManMode = TRUE;
	gGameOptions.ubIronManMode = 3;
	gGameExternalOptions.ubExtremeIronManSavingHour = static_cast<UINT8>((GetWorldHour() + 5) % 24);
	CHECK(!DedicatedCoopSaveWaits(2000), "iron man forbids what waits too");
	CHECK(RunDedicatedCoopSave(anna, Save(20, L"x")).outcome == CoopBookOutcome::Refused, "and what is asked now");
	gGameOptions = options;
	gGameExternalOptions.ubExtremeIronManSavingHour = hour;
	CHECK(!DedicatedCoopSaveWaits(2000), "what it forbade is forgotten");
	std::filesystem::remove_all(root, error);
}
}

int main()
{
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	GameContext& game = GetGameContext();
	if (!game.beginInitialization() || !game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) || !game.markRunning())
	{
		std::puts("FAIL the runtime starts");
		return 1;
	}
	CoopBookView anna, other;
	anna.player[0] = 1;
	other.player[0] = 2;
	TestOptions(anna);
	TestNames(anna, other);
	TestSaves(anna);
	if (failures) return 1;
	std::puts("native coop saves tests passed");
	return 0;
}
