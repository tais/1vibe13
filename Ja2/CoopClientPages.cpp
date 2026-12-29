#include "types.h"
#include "CoopClientPages.h"

#include "Button System.h"
#include "CoopClientBook.h"
#include "CoopClientStockPanels.h"
#include "CoopClientVehicles.h"
#include "CoopLobbyFolders.h"
#include "CoopProcessFlow.h"
#include "CoopSharedOptions.h"
#include "Cursor Control.h"
#include "Cursors.h"
#include "FullEngineCoopClientMapBattle.h"
#include "FullEngineCoopClientOptions.h"
#include "FullEngineCoopClientRuntime.h"
#include "gameloop.h"
#include "GameSettings.h"
#include "GameVersion.h"
#include "HelpScreen.h"
#include "input.h"
#include "Interface Control.h"
#include "Interface.h"
#include "message.h"
#include "MessageBoxScreen.h"
#include "mousesystem.h"
#include "MPChatScreen.h"
#include "Options Screen.h"
#include "ProcessRelaunch.h"
#include "Render Dirty.h"
#include "renderworld.h"
#include "SaveLoadScreen.h"
#include "SaveLoadScreenHost.h"
#include "screenids.h"
#include "Screens.h"
#include "sgp.h"
#include "sysutil.h"
#include "Timer Control.h"
#include "video.h"

#include <Multiplayer/CoopAutoResolve.h>
#include <Multiplayer/CoopPlacement.h>
#include <Multiplayer/CoopPlayers.h>
#include <Multiplayer/CoopSaves.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <cwchar>
#include <exception>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

extern BOOLEAN gfInMsgBox, gfGamePaused, gfExitOptionsDueToMessageBox;
// Stock's two screens set these once they have taken themselves down.
extern BOOLEAN gfOptionsScreenEntry, gfSaveLoadScreenEntry;
void PrepareToExitHelpScreen();
void SetSaveLoadExitScreen(UINT32 uiScreen);
void HandleNewScreenChange(UINT32 uiNewScreen, UINT32 uiOldScreen);

using CoopSession::CoopBookChapter;
using CoopSession::CoopBookWriter;
using CoopSession::CoopSavedGame;
using CoopSession::CoopSharedOption;

namespace
{
using Clock = std::chrono::steady_clock;
// So long an order waits for the one before it, or for a connection that is coming back.
constexpr std::chrono::seconds OrderPatience{10};

// One page of the book, read once for every change of its chapter.
template <class Value> struct Page
{
	Value value{};
	bool have = false;
	std::uint64_t changes = 0;

	// True when there is something new.
	template <class Read> bool refresh(CoopBookChapter chapter, std::uint8_t number, const Read& read)
	{
		const std::uint64_t now = CoopClientBookChanges(chapter);
		const CoopSession::CoopBookPage* const page = CoopClientBookPage(chapter, number);
		if (now == changes && have == (page != nullptr)) return false;
		changes = now;
		have = page && read(page->bytes, value);
		if (!have) value = Value{};
		return true;
	}
};

struct Order
{
	std::uint16_t kind = 0;
	CoopBookWriter bytes;
	Clock::time_point asked{};
};

// A page is one of stock's screens, or a box of its own over what was there before.
enum class Shown : std::uint8_t { None, Screen, Help, Chat, LoadQuestion, StopServer };

struct CoveredRegion
{
	MOUSE_REGION* region = nullptr;
	UINT16 number = 0;
};

struct Pages
{
	void (*tell)(const wchar_t* text) = nullptr;

	Shown shown = Shown::None;
	CoopClientPage wanted = CoopClientPage::Options;
	// Whether it was opened over the battle, and whether the campaign was in one.
	bool entered = false, battle = false, tactical = false;
	UINT32 screen = OPTIONS_SCREEN, pending = NO_PENDING_SCREEN;
	// The screen whose handler has begun and must be told to end.
	UINT32 running = NO_PENDING_SCREEN;
	// What the page's visit left to do once it is closed.
	bool leaves = false, stopAsked = false;
	// The window was closed; whoever hosts is asked about the server first.
	bool closing = false;
	Clock::time_point closedAt{};
	std::uint64_t question = 0;

	// As the rest of the client left them.
	std::vector<CoveredRegion> covered;
	BOOLEAN paused = FALSE;
	UINT32 interfaceFlags = 0;

	std::vector<Order> orders;
	Page<std::vector<CoopSavedGame>> games;
	Page<CoopSession::CoopLoadQuestion> load;
	Page<std::vector<CoopSession::CoopPlayerRow>> players;
	Page<std::vector<CoopSession::CoopChatLine>> chat;
	Page<CoopSession::CoopSharedOptions> options;
	// The list as the save screen shows it; the server's own may go on.
	std::vector<CoopSavedGame> listed;
	std::uint64_t lastChat = 0, answered = 0;
	bool nameTold = false, startsAgain = false, boxesStale = false;
	// The shared switch that was asked for last, until the server's page has it.
	UINT8 asked = NUM_GAME_OPTIONS;
	Clock::time_point askedAt{};
};

Pages& ThePages()
{
	static Pages pages;
	return pages;
}

void Tell(const wchar_t* text)
{
	if (ThePages().tell) ThePages().tell(text);
}

void Ask(std::uint16_t kind, CoopBookWriter bytes)
{
	std::vector<Order>& orders = ThePages().orders;
	// More than this nobody asks for in the time the server takes to answer.
	if (orders.size() >= 4)
	{
		Tell(L"The server has not answered yet. Try again in a moment.");
		return;
	}
	orders.push_back({kind, std::move(bytes), Clock::now()});
}

void SendOrders(Pages& pages)
{
	if (pages.orders.empty()) return;
	const Order& first = pages.orders.front();
	if (!CoopClientBookOrderPending() && SendCoopClientBookOrder(first.kind, first.bytes))
	{
		pages.orders.erase(pages.orders.begin());
		return;
	}
	if (Clock::now() - first.asked < OrderPatience) return;
	const bool own = first.kind != CoopSession::CoopPlayerNameOrder;
	pages.orders.clear();
	if (own) Tell(L"The server cannot be reached at the moment. That was not sent.");
}

bool CampaignNow(CoopSession::CoopCampaignStatus& status) noexcept
{
	bool leader = false;
	return GetFullEngineCoopClientRuntime().campaignStatus(status, leader);
}

// The server asks the players something: that box has the screen and the keys.
bool PlayerAsked(const CoopSession::CoopCampaignStatus& status) noexcept
{
	return status.meanwhile.id || status.battleNotice.id || status.surrenderOffer || status.npcQuestion;
}

// A battle on the map: stock's panel or question, or the window of its own that it has
// opened. A fight of the militia alone has only that window, and it opens by itself.
bool BattleWaits(const CoopSession::CoopCampaignStatus& status) noexcept
{
	return FullEngineCoopClientMapBattle::Shown(&status) || FullEngineCoopClientMapBattle::Asking(&status) ||
		CoopClientBookPage(CoopBookChapter::AutoResolve, CoopSession::CoopAutoResolveFightPage) ||
		CoopClientBookPage(CoopBookChapter::Placement, CoopSession::CoopPlacementSquadPage);
}

// What takes the screen from the options, the saves, the help and the laptop, but not from the
// chat. Stock's question about a vehicle too: unseen, it would become a "No".
bool MapWaits(const CoopSession::CoopCampaignStatus& status) noexcept
{
	return BattleWaits(status) || CoopClientVehicleAsks();
}

bool Playing() noexcept
{
	const FullEngineCoopClientRuntime& runtime = GetFullEngineCoopClientRuntime();
	return !runtime.failed() && !runtime.selfRetirementPending() && !runtime.retired();
}

// ---- The saved games -------------------------------------------------------------

const CoopSavedGame* Listed(INT32 slot) noexcept
{
	const auto& games = ThePages().listed;
	const auto found = std::find_if(games.begin(), games.end(), [&](const CoopSavedGame& game) { return game.slot == slot; });
	return found == games.end() ? nullptr : &*found;
}

template <std::size_t Size> void Copy(CHAR16 (&output)[Size], const std::wstring& text)
{
	const std::size_t length = (std::min)(text.size(), Size - 1);
	std::copy_n(text.begin(), length, output);
	std::fill(output + length, output + Size, L'\0');
}

BOOLEAN SavedHeader(INT32 slot, SAVED_GAME_HEADER* header)
{
	const CoopSavedGame* const game = Listed(slot);
	if (!game) return FALSE;
	*header = {};
	header->uiSavedGameVersion = SAVE_GAME_VERSION;
	Copy(header->sSavedGameDesc, game->name);
	header->uiDay = game->day;
	header->ubHour = game->hour;
	header->ubMin = game->minute;
	header->sSectorX = game->sectorX;
	header->sSectorY = game->sectorY;
	header->bSectorZ = game->sectorZ;
	header->ubNumOfMercsOnPlayersTeam = game->mercs;
	header->iCurrentBalance = game->balance;
	// One campaign has one set of these: the server's, which stock shows while Ctrl is held.
	header->sInitialGameOptions = gGameOptions;
	const Pages& pages = ThePages();
	const CoopSession::CoopSaveCampaignChoices& choices = pages.load.value.choices;
	// Stock has a word for no other level.
	if (!pages.load.have || choices.difficulty < 1 || choices.difficulty > 4) return TRUE;
	header->sInitialGameOptions.ubDifficultyLevel = choices.difficulty;
	header->sInitialGameOptions.ubBobbyRayQuality = choices.bobbyRayQuality;
	header->sInitialGameOptions.ubBobbyRayQuantity = choices.bobbyRayQuantity;
	header->sInitialGameOptions.ubGameStyle = choices.style;
	header->sInitialGameOptions.fGunNut = choices.allGuns ? TRUE : FALSE;
	return TRUE;
}

// The row the player is about to save: the campaign as the server last told it.
void CurrentHeader(SAVED_GAME_HEADER* header)
{
	const FullEngineCoopClientRuntime& runtime = GetFullEngineCoopClientRuntime();
	CoopSession::CoopCampaignStatus status;
	if (CampaignNow(status))
	{
		header->uiDay = status.worldSeconds / 86400;
		header->ubHour = static_cast<UINT8>(status.worldSeconds / 3600 % 24);
		header->ubMin = static_cast<UINT8>(status.worldSeconds / 60 % 60);
	}
	CoopSession::CoopCampaignEconomy economy;
	if (runtime.campaignEconomy(economy) && economy.available)
	{
		header->ubNumOfMercsOnPlayersTeam = economy.mercenaryCount;
		header->iCurrentBalance = economy.balance;
	}
	header->sSectorX = header->sSectorY = -1;
	header->bSectorZ = -1;
	FullEngineCoopClientPresentationView view;
	CoopSession::CoopCampaignGroups groups;
	if (runtime.presentationView(view) && view.snapshot && view.snapshot->sector().loaded)
	{
		header->sSectorX = view.snapshot->sector().x;
		header->sSectorY = view.snapshot->sector().y;
		header->bSectorZ = view.snapshot->sector().z;
	}
	else if (runtime.campaignGroups(groups) && groups.available && groups.groupCount)
	{
		header->sSectorX = groups.groups[0].x;
		header->sSectorY = groups.groups[0].y;
		header->bSectorZ = static_cast<INT8>(groups.groups[0].z);
	}
}

// Stock's note under the mouse: when the game was saved, by this computer's clock.
void SavedAt(INT32 slot, SYSTEMTIME* output)
{
	*output = {};
	const CoopSavedGame* const game = Listed(slot);
	if (!game || !game->savedAt) return;
	const std::time_t seconds = static_cast<std::time_t>(game->savedAt) * 60;
	std::tm local{};
#ifdef _WIN32
	if (localtime_s(&local, &seconds)) return;
#else
	if (!localtime_r(&seconds, &local)) return;
#endif
	output->wYear = static_cast<UINT16>(local.tm_year + 1900);
	output->wMonth = static_cast<UINT16>(local.tm_mon + 1);
	output->wDay = static_cast<UINT16>(local.tm_mday);
	output->wHour = static_cast<UINT16>(local.tm_hour);
	output->wMinute = static_cast<UINT16>(local.tm_min);
}

void AskToSave(INT32 slot, const CHAR16* name)
{
	// The mouse does not reach these on stock's screen, but the arrow keys do.
	if (slot < 0 || slot > CoopSession::CoopLastSaveSlot || !CoopSession::CoopSlotForPlayers(static_cast<std::uint8_t>(slot)))
	{
		Tell(L"The server keeps its own saves in that place. Choose another one.");
		return;
	}
	CoopBookWriter order;
	order.u8(static_cast<std::uint8_t>(slot));
	order.text(name, CoopSession::MaximumCoopSaveNameUnits);
	Ask(CoopSession::CoopSaveOrder, std::move(order));
	// Stock selects the last one when the screen opens again.
	gGameSettings.bLastSavedGameSlot = slot;
}

void AskToLoad(const CoopSavedGame& game)
{
	CoopBookWriter order;
	order.u8(game.slot);
	order.u64(game.stamp);
	Ask(CoopSession::CoopLoadOrder, std::move(order));
	gGameSettings.bLastSavedGameSlot = game.slot;
}

void LoadListed(INT32 slot)
{
	if (const CoopSavedGame* const game = Listed(slot)) AskToLoad(*game);
}

constexpr SaveLoadScreenHost SavesHost{&SavedHeader, &SavedAt, &CurrentHeader, &AskToSave, &LoadListed};

// ---- The options -----------------------------------------------------------------

BOOLEAN MaySave() { return ThePages().load.have && ThePages().load.value.maySave ? TRUE : FALSE; }

BOOLEAN MayToggle(UINT8 option, BOOLEAN on)
{
	Pages& pages = ThePages();
	CoopSharedOption shared{};
	const CoopOptionOwner owner = OwnerOfCoopOption(option, shared);
	if (owner == CoopOptionOwner::Player || (gGameSettings.fOptions[option] != FALSE) == (on != FALSE)) return TRUE;
	pages.boxesStale = true;
	if (gfInMsgBox) return FALSE;
	if (owner == CoopOptionOwner::Nobody)
	{
		(void)DoMessageBox(MSG_BOX_BASIC_STYLE, const_cast<STR16>(L"In co-op the server decides this for everybody."),
			OPTIONS_SCREEN, MSG_BOX_FLAG_OK, nullptr, nullptr);
		return FALSE;
	}
	// The press and the release of one click both ask.
	const Clock::time_point now = Clock::now();
	if (pages.asked == option && now - pages.askedAt < std::chrono::seconds(2)) return FALSE;
	pages.asked = option;
	pages.askedAt = now;
	CoopBookWriter order;
	order.u8(static_cast<std::uint8_t>(shared));
	order.flag(on != FALSE);
	Ask(CoopSession::CoopSharedOptionOrder, std::move(order));
	return FALSE;
}

void Quit() { ThePages().leaves = true; }

constexpr OptionsScreenHost OptionsHost{&MaySave, &MayToggle, &Quit};

// What the server has is what this player's screen shows, also after "reset all".
void TakeSharedOptions(Pages& pages)
{
	if (pages.options.refresh(CoopBookChapter::Options, 0, CoopSession::ReadCoopSharedOptions)) pages.asked = NUM_GAME_OPTIONS;
	if (!pages.options.have) return;
	for (std::size_t i = 0; i < CoopSharedOptionRows.size(); ++i)
	{
		BOOLEAN& here = gGameSettings.fOptions[CoopSharedOptionRows[i].option];
		const bool there = pages.options.value.on(static_cast<CoopSharedOption>(i));
		if ((here != FALSE) == there) continue;
		here = there ? TRUE : FALSE;
		pages.boxesStale = true;
	}
}

// ---- Names and chat --------------------------------------------------------------

void TakePlayers(Pages& pages)
{
	(void)pages.players.refresh(CoopBookChapter::Players, 0, CoopSession::ReadCoopPlayers);
	if (!pages.players.have)
	{
		// Another server may be behind the next page: it does not know the name yet.
		pages.nameTold = false;
		return;
	}
	if (pages.nameTold) return;
	pages.nameTold = true;
	const std::wstring name = CoopSession::CleanCoopLine(CoopTextFromUtf8(GetFullEngineCoopClientOptions().playerName),
		CoopSession::MaximumCoopPlayerNameUnits);
	// Also when the server knows them from before: they may go by another one today.
	if (name.empty()) return;
	CoopBookWriter order;
	order.text(name.c_str(), CoopSession::MaximumCoopPlayerNameUnits);
	Ask(CoopSession::CoopPlayerNameOrder, std::move(order));
}

void TakeChat(Pages& pages)
{
	if (!pages.chat.refresh(CoopBookChapter::Chat, 0, CoopSession::ReadCoopChat) || !pages.chat.have) return;
	const auto& lines = pages.chat.value;
	// A server that started again counts from one again.
	if (lines.empty() || lines.back().number < pages.lastChat) pages.lastChat = 0;
	for (const CoopSession::CoopChatLine& line : lines)
	{
		if (line.number <= pages.lastChat) continue;
		pages.lastChat = line.number;
		AddToChatLog(CHAT_FONT_COLOR, MSG_CHAT, (line.from + L": " + line.text).c_str());
	}
}

void ChatDone(UINT8 answer)
{
	if (answer != MSG_BOX_RETURN_OK) return;
	const std::wstring line = CoopSession::CleanCoopLine(gszChatBoxInputString, CoopSession::MaximumCoopChatUnits);
	if (line.empty()) return;
	CoopBookWriter order;
	order.text(line.c_str(), CoopSession::MaximumCoopChatUnits);
	Ask(CoopSession::CoopChatSayOrder, std::move(order));
}

// ---- Going back to an older save -------------------------------------------------

void LoadAnswered(UINT8 answer)
{
	Pages& pages = ThePages();
	CoopBookWriter order;
	order.u64(pages.question);
	order.flag(answer == MSG_BOX_RETURN_YES);
	Ask(CoopSession::CoopLoadAnswerOrder, std::move(order));
	pages.answered = pages.question;
}

std::wstring LoadQuestionText(const CoopSession::CoopLoadQuestion& question)
{
	wchar_t time[48]{};
	(void)(std::swprintf)(time, std::size(time), L"day %u, %02u:%02u", static_cast<unsigned>(question.game.day),
		static_cast<unsigned>(question.game.hour), static_cast<unsigned>(question.game.minute));
	return question.from + L" wants to go back to the saved game \"" + question.game.name + L"\" (" + time +
		L"). What happened since then is lost for everybody. Do you agree?";
}

void TakeLoadQuestion(Pages& pages)
{
	if (!pages.load.refresh(CoopBookChapter::Saves, 1, CoopSession::ReadCoopLoadQuestion)) return;
	if (pages.load.have) pages.startsAgain = pages.load.value.loading;
	ExpectCoopServerAgain(pages.startsAgain);
}

bool QuestionWaits(const Pages& pages) noexcept
{
	return pages.load.have && pages.load.value.question && pages.load.value.answer &&
		pages.load.value.question != pages.answered;
}

// ---- Stock's screens -------------------------------------------------------------

void StopServerAnswered(UINT8 answer)
{
	if (answer != MSG_BOX_RETURN_YES) return;
	CoopLobbyFolders folders;
	CoopLobbySettings settings;
	if (!OpenCoopLobbyFolders(folders, settings) || !AskCoopServerToStop(folders.server))
		std::fputs("[co-op client] the server could not be asked to stop\n", stderr);
}

bool Hosted(UINT32 screen) noexcept
{
	return screen == OPTIONS_SCREEN || screen == SAVE_LOAD_SCREEN || screen == MSG_BOX_SCREEN || screen == MP_CHAT_SCREEN;
}

// Nothing behind the page takes the mouse, and stock's button system draws none of the
// buttons there: it leaves out those whose region is off.
void CoverRegions(Pages& pages)
{
	pages.covered.clear();
	for (MOUSE_REGION* region = get_first_entry_in_MSYS_RegList(); region; region = get_next_entry_in_MSYS_RegList(region))
		if ((region->uiFlags & MSYS_REGION_ENABLED) && region->PriorityLevel != MSYS_PRIORITY_SYSTEM)
			pages.covered.push_back({region, region->IDNumber});
	for (const CoveredRegion& covered : pages.covered) MSYS_DisableRegion(covered.region);
}

void UncoverRegions(Pages& pages)
{
	// Only those that are still there, and still the same.
	for (MOUSE_REGION* region = get_first_entry_in_MSYS_RegList(); region; region = get_next_entry_in_MSYS_RegList(region))
		if (std::any_of(pages.covered.begin(), pages.covered.end(), [&](const CoveredRegion& covered) {
			return covered.region == region && covered.number == region->IDNumber; })) MSYS_EnableRegion(region);
	pages.covered.clear();
}

void BeginHelp(const Pages& pages)
{
	if (!ShouldTheHelpScreenComeUp(pages.battle ? HELP_SCREEN_TACTICAL : HELP_SCREEN_MAPSCREEN, TRUE)) return;
	if (pages.battle) return;
	// Stock looks at its own team for which of the map's pages it is; that team is the server's.
	const FullEngineCoopClientRuntime& runtime = GetFullEngineCoopClientRuntime();
	CoopSession::CoopCampaignEconomy economy;
	CoopSession::CoopCampaignGroups groups;
	const bool hired = !runtime.campaignEconomy(economy) || !economy.available || economy.mercenaryCount;
	const bool landed = !runtime.campaignGroups(groups) || !groups.available || groups.memberCount;
	gHelpScreen.bCurrentHelpScreen = !hired ? HELP_SCREEN_MAPSCREEN_NO_ONE_HIRED
		: !landed ? HELP_SCREEN_MAPSCREEN_NOT_IN_ARULCO : HELP_SCREEN_MAPSCREEN;
}

void Enter(Pages& pages)
{
	// Stock takes its team or merc panel down before another screen comes. The battle puts
	// it up again.
	CloseCoopClientStockPanels();
	pages.entered = true;
	pages.pending = pages.running = NO_PENDING_SCREEN;
	pages.screen = OPTIONS_SCREEN;
	pages.paused = gfGamePaused;
	pages.interfaceFlags = guiTacticalInterfaceFlags;
	CoverRegions(pages);
	EmptyBackgroundRects();
	(void)SetCurrentCursorFromDatabase(CURSOR_NORMAL);
	// The clock of stock's animations stood still until now.
	(void)ResetJA2ClockSchedule(GetJA2MonotonicMilliseconds() * 1000);
	PauseTime(FALSE);
	gOptionsScreenHost = &OptionsHost;
	gSaveLoadScreenHost = &SavesHost;
	// Back to a screen that is not stock's own: it then leaves its battle alone.
	SetOptionsPreviousScreen(MAP_SCREEN);
	const auto shown = OverrideCurrentScreen(OPTIONS_SCREEN);
	switch (pages.shown)
	{
		case Shown::Screen:
			(void)OptionsScreenInit();
			if (pages.wanted == CoopClientPage::Options) break;
			gfSaveGame = pages.wanted == CoopClientPage::SaveGame ? TRUE : FALSE;
			gfCameDirectlyFromGame = TRUE;
			pages.listed = pages.games.value;
			pages.screen = SAVE_LOAD_SCREEN;
			break;
		case Shown::Help: BeginHelp(pages); break;
		case Shown::Chat: (void)DoChatBoxWithLog(OPTIONS_SCREEN, &ChatDone); break;
		case Shown::LoadQuestion:
			pages.question = pages.load.value.question;
			(void)DoMessageBox(MSG_BOX_BASIC_STYLE, const_cast<STR16>(LoadQuestionText(pages.load.value).c_str()),
				OPTIONS_SCREEN, MSG_BOX_FLAG_YESNO, &LoadAnswered, nullptr);
			break;
		case Shown::StopServer:
			(void)DoMessageBox(MSG_BOX_BASIC_STYLE, const_cast<STR16>(
				L"This computer runs the server. Stop it too? The campaign is saved, but without it the others cannot play on."),
				OPTIONS_SCREEN, MSG_BOX_FLAG_YESNO, &StopServerAnswered, nullptr);
			break;
		case Shown::None: break;
	}
}

UINT32 RunScreen(Pages& pages)
{
	switch (pages.screen)
	{
		case OPTIONS_SCREEN:
			if (pages.shown != Shown::Screen) return MAP_SCREEN;
			pages.running = OPTIONS_SCREEN;
			if (pages.boxesStale) SetOptionsScreenToggleBoxes();
			pages.boxesStale = false;
			return OptionsScreenHandle();
		case SAVE_LOAD_SCREEN:
			// Out of the options: the list as it is now.
			if (pages.running != SAVE_LOAD_SCREEN) pages.listed = pages.games.value;
			pages.running = SAVE_LOAD_SCREEN;
			return SaveLoadScreenHandle();
		case MSG_BOX_SCREEN: return MessageBoxScreenHandle();
		case MP_CHAT_SCREEN: return MPChatScreenHandle();
		default: return MAP_SCREEN;
	}
}

// Everything of stock's is taken down, and the rest of the client finds what it left.
void Leave(Pages& pages)
{
	const bool entered = pages.entered;
	const Shown was = pages.shown;
	pages.entered = false;
	pages.shown = Shown::None;
	if (!entered) return;
	{
		const auto shown = OverrideCurrentScreen(OPTIONS_SCREEN);
		if (gHelpScreen.uiFlags & HELP_SCREEN_ACTIVE)
		{
			PrepareToExitHelpScreen();
			HelpScreenHandler();
		}
		// Nobody answered these.
		if (gfInMsgBox)
		{
			gMsgBox.ExitCallback = nullptr;
			gMsgBox.bHandled = MSG_BOX_RETURN_NO;
			for (int frame = 0; gfInMsgBox && frame < 3; ++frame) (void)MessageBoxScreenHandle();
		}
		if (gfInChatBox)
		{
			gChatBox.ExitCallback = nullptr;
			gChatBox.bHandled = MSG_BOX_RETURN_NO;
			for (int frame = 0; gfInChatBox && frame < 3; ++frame) (void)MPChatScreenHandle();
		}
		// A screen that the player left is down already: its handler would put it up again.
		gfExitOptionsDueToMessageBox = FALSE;
		if (pages.running == OPTIONS_SCREEN && !gfOptionsScreenEntry)
		{
			SetOptionsExitScreen(MAP_SCREEN);
			(void)OptionsScreenHandle();
		}
		else if (pages.running == SAVE_LOAD_SCREEN && !gfSaveLoadScreenEntry) SetSaveLoadExitScreen(MAP_SCREEN);
	}
	pages.running = NO_PENDING_SCREEN;
	SetPendingNewScreen(NO_PENDING_SCREEN);
	gOptionsScreenHost = nullptr;
	gSaveLoadScreenHost = nullptr;
	gfCameDirectlyFromGame = FALSE;
	if (was == Shown::Screen)
	{
		(void)SaveGameSettings();
		if (!GetFullEngineCoopClientRuntime().keepPlayerSettings())
			std::fputs("[co-op client] the options could not be kept for the next evening\n", stderr);
	}
	gfGamePaused = pages.paused;
	guiTacticalInterfaceFlags = pages.interfaceFlags;
	UncoverRegions(pages);
	EmptyBackgroundRects();
	EnableScrollMessages();
	SetRenderFlags(RENDER_FLAG_FULL);
	fInterfacePanelDirty = DIRTYLEVEL2;
	MarkButtonsDirty();
	InvalidateScreen();
}

void FeedMouse()
{
	const auto x = static_cast<UINT16>(gusMouseXPos), y = static_cast<UINT16>(gusMouseYPos);
	MouseSystemHook(MOUSE_POS, x, y, _LeftButtonDown, _RightButtonDown);
	InputAtom event;
	while (DequeueSpecificEvent(&event, LEFT_BUTTON_REPEAT | RIGHT_BUTTON_REPEAT | LEFT_BUTTON_DOWN | LEFT_BUTTON_UP |
		MIDDLE_BUTTON_UP | X1_BUTTON_UP | X2_BUTTON_UP | RIGHT_BUTTON_DOWN | RIGHT_BUTTON_UP | MIDDLE_BUTTON_DOWN |
		X1_BUTTON_DOWN | X2_BUTTON_DOWN | MOUSE_WHEEL_UP | MOUSE_WHEEL_DOWN) == TRUE)
		MouseSystemHook(event.usEvent, x, y, _LeftButtonDown, _RightButtonDown);
}

// GameLoop's steps for one of these screens, in its order. False when stock went back to
// the map: the visit is over.
bool Frame(Pages& pages)
{
	SetPendingNewScreen(pages.pending);
	pages.pending = NO_PENDING_SCREEN;
	{
		const auto shown = OverrideCurrentScreen(pages.screen);
		PumpJA2Clock();
		FeedMouse();
		if (pages.shown == Shown::Help)
		{
			if (gHelpScreen.uiFlags & HELP_SCREEN_ACTIVE) HelpScreenHandler();
			SetPendingNewScreen(NO_PENDING_SCREEN);
			return (gHelpScreen.uiFlags & HELP_SCREEN_ACTIVE) != 0;
		}
		const UINT32 wanted = gfInChatBox ? MP_CHAT_SCREEN : gfInMsgBox ? MSG_BOX_SCREEN : GetPendingNewScreen();
		SetPendingNewScreen(NO_PENDING_SCREEN);
		if (wanted != NO_PENDING_SCREEN && wanted != pages.screen)
		{
			HandleNewScreenChange(wanted, pages.screen);
			pages.screen = wanted;
		}
	}
	if (!Hosted(pages.screen)) return false;
	const auto shown = OverrideCurrentScreen(pages.screen);
	const UINT32 next = RunScreen(pages);
	pages.pending = GetPendingNewScreen();
	SetPendingNewScreen(NO_PENDING_SCREEN);
	if (next != pages.screen)
	{
		// A screen that hands over has taken itself down; a box leaves the one behind it.
		if (pages.screen == pages.running && next != MSG_BOX_SCREEN) pages.running = NO_PENDING_SCREEN;
		HandleNewScreenChange(next, pages.screen);
		pages.screen = next;
	}
	return Hosted(pages.screen);
}

void Show(Pages& pages, Shown what, bool battle)
{
	CoopSession::CoopCampaignStatus status;
	pages.shown = what;
	pages.battle = battle;
	pages.tactical = CampaignNow(status) && status.phase == CoopSession::CoopCampaignPhase::Tactical;
	pages.entered = false;
}

// The player said yes to stock's question whether to leave. Their place in the campaign
// stays theirs.
void LeaveGame(Pages& pages)
{
	if (!pages.stopAsked && GetFullEngineCoopClientOptions().hosting)
	{
		pages.stopAsked = true;
		Show(pages, Shown::StopServer, pages.battle);
		return;
	}
	pages.leaves = false;
	if (pages.closing) EndCoopProcessForGood();
	gfProgramIsRunning = FALSE;
}

// Whether what is shown still belongs there. A connection that is coming back closes
// nothing.
bool MayStay(const Pages& pages)
{
	if (!Playing()) return pages.shown == Shown::StopServer;
	CoopSession::CoopCampaignStatus status;
	const bool have = CampaignNow(status);
	switch (pages.shown)
	{
		case Shown::Chat:
		case Shown::StopServer: return true;
		case Shown::LoadQuestion: return QuestionWaits(pages) && pages.load.value.question == pages.question &&
			!(have && PlayerAsked(status));
		default: return !QuestionWaits(pages) && !(have && (PlayerAsked(status) ||
			(status.phase == CoopSession::CoopCampaignPhase::Tactical) != pages.tactical || MapWaits(status)));
	}
}

void ServeRecords(Pages& pages)
{
	(void)pages.games.refresh(CoopBookChapter::Saves, 0, CoopSession::ReadCoopSavedGames);
	TakeLoadQuestion(pages);
	TakePlayers(pages);
	TakeChat(pages);
	TakeSharedOptions(pages);
	// It said that it starts again, and now it is gone.
	if (pages.startsAgain && !pages.load.have && ProcessRelaunch::Possible()) ComeBackToCoopServer();
	SendOrders(pages);
}

bool Serve(Pages& pages, bool battle)
{
	ServeRecords(pages);
	if (pages.shown != Shown::None && pages.entered && !MayStay(pages)) Leave(pages);
	if (pages.closing && !pages.stopAsked)
	{
		Leave(pages);
		pages.leaves = pages.stopAsked = true;
		Show(pages, Shown::StopServer, battle);
		return false;
	}
	if (pages.shown == Shown::None && QuestionWaits(pages) && Playing())
	{
		CoopSession::CoopCampaignStatus status;
		if (!CampaignNow(status) || !PlayerAsked(status)) Show(pages, Shown::LoadQuestion, battle);
		// Its box lies over the picture of this frame, which is still to be drawn.
		return false;
	}
	if (pages.shown == Shown::None) return false;
	if (!pages.entered) Enter(pages);
	if (Frame(pages)) return true;
	Leave(pages);
	if (pages.leaves) LeaveGame(pages);
	// The rest of the client draws its picture again from the next frame on.
	return pages.shown != Shown::None;
}
}

bool ServeCoopClientPages(bool battle, void (*tell)(const wchar_t* text)) noexcept
{
	try
	{
		Pages& pages = ThePages();
		pages.tell = tell;
		return Serve(pages, battle);
	}
	catch (const std::exception& error)
	{
		std::fprintf(stderr, "[co-op client] a page was closed: %s\n", error.what());
	}
	catch (...) {}
	CloseCoopClientPages();
	return false;
}

bool CoopClientPageOpen() noexcept { return ThePages().shown != Shown::None; }

bool CoopClientPlayerWanted(const CoopSession::CoopCampaignStatus& status) noexcept
{
	return PlayerAsked(status) || MapWaits(status);
}

bool CoopClientPageAllowed(CoopClientPage page) noexcept
{
	CoopSession::CoopCampaignStatus status;
	if (CoopClientPageOpen() || !Playing() || !CampaignNow(status) || PlayerAsked(status)) return false;
	return page == CoopClientPage::Chat || !MapWaits(status);
}

bool OpenCoopClientPage(CoopClientPage page, bool battle) noexcept
{
	if (!CoopClientPageAllowed(page)) return false;
	Pages& pages = ThePages();
	if (page == CoopClientPage::SaveGame && !MaySave())
	{
		// Stock's options do not offer it then either.
		Tell(L"The campaign cannot be saved right now.");
		return false;
	}
	pages.wanted = page;
	pages.leaves = pages.stopAsked = false;
	Show(pages, page == CoopClientPage::Chat ? Shown::Chat : page == CoopClientPage::Help ? Shown::Help : Shown::Screen, battle);
	return true;
}

void ToggleCoopClientSharedOption(std::uint8_t option) noexcept
{
	if (option >= NUM_GAME_OPTIONS || !ThePages().options.have) return;
	try { (void)MayToggle(option, gGameSettings.fOptions[option] ? FALSE : TRUE); }
	catch (...) {}
}

bool TakeCoopClientPageKey(const InputAtom& event, bool battle) noexcept
{
	try
	{
		// The box opens as the key goes up: its field would take the letter else.
		static bool chatPressed = false;
		const bool alt = (event.usKeyState & ALT_DOWN) != 0, ctrl = (event.usKeyState & CTRL_DOWN) != 0;
		if (event.usEvent == KEY_UP && event.usParam == 'y')
		{
			const bool pressed = std::exchange(chatPressed, false);
			if (pressed) (void)OpenCoopClientPage(CoopClientPage::Chat, battle);
			return pressed;
		}
		if (event.usEvent != KEY_DOWN) return false;
		switch (event.usParam)
		{
			case 'y':
				if (alt || ctrl) return false;
				chatPressed = true;
				return true;
			case 'o':
				if (alt || ctrl) return false;
				(void)OpenCoopClientPage(CoopClientPage::Options, battle);
				return true;
			case 'h':
				if (alt || ctrl) return false;
				(void)OpenCoopClientPage(CoopClientPage::Help, battle);
				return true;
			case 's':
				if (alt == ctrl) return false;
				if (ctrl) (void)OpenCoopClientPage(CoopClientPage::SaveGame, battle);
				else if (!CoopClientPageAllowed(CoopClientPage::SaveGame)) return true;
				else if (!MaySave()) Tell(L"The campaign cannot be saved right now.");
				else AskToSave(CoopSession::CoopQuickSaveSlot, L"");
				return true;
			case 'l':
			{
				if (alt == ctrl) return false;
				if (ctrl)
				{
					(void)OpenCoopClientPage(CoopClientPage::LoadGame, battle);
					return true;
				}
				if (!CoopClientPageAllowed(CoopClientPage::LoadGame)) return true;
				const auto& games = ThePages().games.value;
				const auto quick = std::find_if(games.begin(), games.end(), [](const CoopSavedGame& game) {
					return game.slot == CoopSession::CoopQuickSaveSlot; });
				if (quick == games.end()) Tell(L"There is no quick save yet.");
				else AskToLoad(*quick);
				return true;
			}
			default: return false;
		}
	}
	catch (...)
	{
		return false;
	}
}

bool AskCoopHostBeforeClosing() noexcept
{
	Pages& pages = ThePages();
	const Clock::time_point now = Clock::now();
	// One click on the window's corner comes as two events.
	if (pages.closing) return now - pages.closedAt < std::chrono::seconds(1);
	CoopSession::CoopCampaignStatus status;
	if (!IsFullEngineCoopClientProcess() || !GetFullEngineCoopClientOptions().hosting || pages.stopAsked || !Playing() ||
		!CampaignNow(status)) return false;
	pages.closing = true;
	pages.closedAt = now;
	return true;
}

void CloseCoopClientPages() noexcept
{
	try { Leave(ThePages()); }
	catch (...) {}
}
