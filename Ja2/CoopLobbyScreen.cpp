#include "CoopLobbyScreen.h"

#include "CoopClientSettings.h"
#include "CoopLobbyFolders.h"
#include "CoopProcessFlow.h"
#include "FullEngineCoopClientOptions.h"
#include "ProcessRelaunch.h"

#include "Button System.h"
#include "Cursor Control.h"
#include "Cursors.h"
#include "Font Control.h"
#include "GameSettings.h"
#include "input.h"
#include "english.h"
#include "local.h"
#include "MessageBoxScreen.h"
#include "Options Screen.h"
#include "Render Dirty.h"
#include "screenids.h"
#include "Screens.h"
#include "sysutil.h"
#include "Text Input.h"
#include "Utilities.h"
#include "video.h"
#include "vobject.h"
#include "vsurface.h"
#include "WordWrap.h"

#include <Multiplayer/CoopPlayers.h>

#include <SDL3/SDL.h>

#include <vfs/Core/vfs.h>
#include <vfs/Core/vfs_file_raii.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cwchar>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace
{
using Clock = std::chrono::steady_clock;

enum Field : UINT8 { NameField, CampaignField, PortField, AddressField, FieldCount };
struct FieldPlace
{
	const wchar_t* label;
	INT16 labelX, x, y, width;
	UINT8 most;
};
// On stock's 640 by 480 page.
constexpr std::array<FieldPlace, FieldCount> Fields{{
	{L"Your name", 50, 180, 88, 180, CoopSession::MaximumCoopPlayerNameUnits},
	{L"Campaign", 50, 180, 200, 180, 24},
	{L"Port", 400, 450, 200, 60, 5},
	{L"Address", 50, 180, 350, 330, 60},
}};
constexpr INT16 FieldHeight = 17, ButtonY = 435;
// The campaigns hosted before, under the field that takes their name.
constexpr std::size_t MostHosted = 4;
constexpr INT16 HostedY = 222, HostedHeight = 15, HostedWidth = 330;

enum ButtonOf : std::size_t { CancelButton, HostButton, JoinButton, ButtonCount };
constexpr std::array<INT16, ButtonCount> ButtonX{102, 265, 425};
constexpr std::array<const wchar_t*, ButtonCount> ButtonText{L"Cancel", L"Host", L"Join"};

// A server that says nothing for so long has a problem that its log explains.
constexpr std::chrono::minutes StartPatience{5};

struct Lobby
{
	bool entered = false;
	UINT32 next = COOP_LOBBY_SCREEN;
	bool redraw = false;
	// A box puts back the picture from before it: draw it again once it is gone.
	bool behindBox = false;
	int pressed = -1;
	// Chosen for a new campaign, which now starts.
	unsigned difficulty = 0;

	bool opened = false;
	CoopLobbyFolders folders;
	CoopLobbySettings settings;

	UINT32 background = 0;
	std::array<INT32, ButtonCount> images{}, buttons{};
	std::vector<CoopHostedCampaign> hosted;
	std::array<MOUSE_REGION, MostHosted> hostedPlaces{};

	// The server this lobby started, while it is not ready yet.
	SDL_Process* server = nullptr;
	Clock::time_point begun{}, looked{};
	std::filesystem::path log;
	std::uint16_t runningPort = 0;
	std::wstring status;
};

Lobby& TheLobby()
{
	static Lobby lobby;
	return lobby;
}

void Say(std::wstring text, UINT32 buttons = MSG_BOX_FLAG_OK, MSGBOX_CALLBACK done = nullptr)
{
	// The box breaks its lines at spaces only; the server's words may have a long path.
	for (std::size_t i = 0, word = 0; i < text.size(); ++i)
	{
		word = text[i] == L' ' ? 0 : word + 1;
		if (word <= 30) continue;
		text.insert(i, 1, L' ');
		word = 0;
	}
	SGPRect whole{0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};
	(void)DoMessageBox(MSG_BOX_BASIC_STYLE, text.c_str(), COOP_LOBBY_SCREEN,
		buttons | MSG_BOX_FLAG_USE_CENTERING_RECT, done, &whole);
	TheLobby().behindBox = true;
}

std::wstring Typed(Field field)
{
	std::array<CHAR16, 128> text{};
	Get16BitStringFromField(field, text.data(), static_cast<UINT32>(text.size()));
	return CoopSession::CleanCoopLine(text.data(), Fields[field].most);
}

// What the player typed that both ways need. False after a box that says what is wrong.
bool TakeName(Lobby& lobby)
{
	const std::wstring name = Typed(NameField);
	if (name.empty())
	{
		Say(L"Type the name the others will see first.");
		return false;
	}
	lobby.settings.name = CoopTextToUtf8(name);
	return true;
}

void KeepSettings(const Lobby& lobby)
{
	if (!WriteCoopLobbySettings(lobby.folders.settings(), lobby.settings))
		std::fputs("[co-op lobby] the answers could not be kept for next time\n", stderr);
}

// The player's game goes on as another program, whose folder begins without any options.
void PlayOn(const Lobby& lobby, const std::string& host, std::uint16_t port, bool hosting)
{
	try
	{
		vfs::Path settings;
		bool found = false;
		{
			vfs::COpenReadFile file("Ja2_Settings.ini");
			found = file->_getRealPath(settings);
		}
		if (found)
			(void)BeginCoopClientSettings(lobby.folders.player, std::filesystem::u8path(settings.to_string()).parent_path());
	}
	catch (...) {}
	GoOnWithProcess(CoopJoinArguments(lobby.settings, host, port, lobby.folders.player.u8string(), hosting));
}

void Join(Lobby& lobby)
{
	if (lobby.server || !TakeName(lobby)) return;
	std::string host;
	std::uint16_t port = 0;
	const std::string address = CoopTextToUtf8(Typed(AddressField));
	if (!ParseCoopServerAddress(address, host, port))
	{
		Say(L"Type the address of the host's computer, such as 192.0.2.7, or with its port as in 192.0.2.7:60005.");
		return;
	}
	lobby.settings.server = address;
	KeepSettings(lobby);
	PlayOn(lobby, host, port, false);
}

// The log of the server that is started now. Where an open file cannot be moved away
// (Windows), a server of last time that still runs has the usual one: then another.
SDL_IOStream* NewServerLog(Lobby& lobby)
{
	std::error_code error;
	std::filesystem::rename(lobby.folders.serverLog(), lobby.folders.olderServerLog(), error);
	for (const std::filesystem::path& log : {lobby.folders.serverLog(), lobby.folders.base / "coop-server-2.log"})
	{
		SDL_IOStream* const output = SDL_IOFromFile(log.u8string().c_str(), "w");
		if (!output) continue;
		lobby.log = log;
		return output;
	}
	return nullptr;
}

SDL_Process* StartServer(Lobby& lobby, const std::vector<std::string>& arguments)
{
	SDL_IOStream* const output = NewServerLog(lobby);
	if (!output) return nullptr;
	std::vector<const char*> words{ProcessRelaunch::Program().c_str()};
	for (const std::string& argument : arguments) words.push_back(argument.c_str());
	words.push_back(nullptr);
	const SDL_PropertiesID wanted = SDL_CreateProperties();
	SDL_SetPointerProperty(wanted, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, words.data());
	SDL_SetNumberProperty(wanted, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_NULL);
	SDL_SetNumberProperty(wanted, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_REDIRECT);
	SDL_SetPointerProperty(wanted, SDL_PROP_PROCESS_CREATE_STDOUT_POINTER, output);
	SDL_SetBooleanProperty(wanted, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
	// Not as a "background" process: SDL never learns the number of one on macOS, and
	// stopping number 0 would stop this game and whatever it was started from. The server
	// goes on without its parent as it is.
	SDL_Process* const process = SDL_CreateProcessWithProperties(wanted);
	SDL_DestroyProperties(wanted);
	(void)SDL_CloseIO(output);
	return process;
}

void Start(Lobby& lobby, bool resume, unsigned difficulty)
{
	std::random_device random;
	const std::uint64_t seed = (static_cast<std::uint64_t>(random()) << 32 | random()) | 1u;
	lobby.server = StartServer(lobby, CoopHostArguments(lobby.settings, lobby.folders.server.u8string(), resume, seed, difficulty));
	if (!lobby.server)
	{
		std::fprintf(stderr, "[co-op lobby] the server could not be started: %s\n", SDL_GetError());
		Say(L"The server could not be started.");
		return;
	}
	lobby.begun = lobby.looked = Clock::now();
	lobby.status = L"The server is starting. That may take a minute.";
	lobby.redraw = true;
	for (const ButtonOf button : {HostButton, JoinButton}) DisableButton(lobby.buttons[button]);
}

void Host(Lobby& lobby)
{
	if (lobby.server || !TakeName(lobby)) return;
	const std::string campaign = CoopCampaignId(CoopTextToUtf8(Typed(CampaignField)));
	if (campaign.empty())
	{
		Say(L"Give the campaign a name of letters and digits.");
		return;
	}
	const std::wstring typedPort = Typed(PortField);
	unsigned port = 0;
	for (const wchar_t digit : typedPort) port = digit >= L'0' && digit <= L'9' && port < 65536u ? port * 10u + (digit - L'0') : 65536u;
	if (!port || port > 65535u)
	{
		Say(L"The port is a number from 1 to 65535. 60005 is the usual one.");
		return;
	}
	// Should this campaign's server of last time still run, it is on last time's port.
	lobby.runningPort = campaign == lobby.settings.campaign ? lobby.settings.hostPort : static_cast<std::uint16_t>(port);
	lobby.settings.campaign = campaign;
	lobby.settings.hostPort = static_cast<std::uint16_t>(port);
	KeepSettings(lobby);

	if (CoopCampaignExists(lobby.folders.server, campaign))
	{
		Start(lobby, true, 0);
		return;
	}
	// Stock's own levels, by the names its new game screen has.
	constexpr std::array<const wchar_t*, 4> Levels{L"Novice", L"Experienced", L"Expert", L"INSANE"};
	for (std::size_t i = 0; i < Levels.size(); ++i)
		std::wcsncpy(gzUserDefinedButton[i], Levels[i], std::size(gzUserDefinedButton[i]) - 1);
	Say(L"This is a new campaign. How difficult shall it be? For everything else it takes the settings of your last new game.",
		MSG_BOX_FLAG_GENERIC_FOUR_BUTTONS, [](UINT8 answer) {
			if (answer >= 1 && answer <= 4) TheLobby().difficulty = answer; });
}

void NoServer(Lobby& lobby, std::wstring status)
{
	if (lobby.server) SDL_DestroyProcess(lobby.server);
	lobby.server = nullptr;
	lobby.status = std::move(status);
	lobby.redraw = true;
	for (const ButtonOf button : {HostButton, JoinButton}) EnableButton(lobby.buttons[button]);
}

void StopStartingServer(Lobby& lobby)
{
	if (!lobby.server) return;
	(void)SDL_KillProcess(lobby.server, false);
	NoServer(lobby, L"The server was stopped.");
}

void WatchServer(Lobby& lobby)
{
	const Clock::time_point now = Clock::now();
	if (!lobby.server || now - lobby.looked < std::chrono::milliseconds(500)) return;
	lobby.looked = now;
	int status = 0;
	const bool running = !SDL_WaitProcess(lobby.server, false, &status);
	std::string log, words;
	{
		std::ifstream input(lobby.log, std::ios::binary);
		log.assign(std::istreambuf_iterator<char>(input), {});
	}
	const CoopHostState state = ReadCoopServerLog(log, running, words);
	switch (state)
	{
		case CoopHostState::Starting:
			if (now - lobby.begun < StartPatience) return;
			(void)SDL_KillProcess(lobby.server, false);
			NoServer(lobby, {});
			Say(L"The server did not get ready. Its log, " + lobby.log.filename().wstring() + L", says more.");
			return;
		case CoopHostState::Ready:
		// The server of last time still runs: that is the one to play on.
		case CoopHostState::CampaignInUse:
			NoServer(lobby, {});
			PlayOn(lobby, "127.0.0.1", state == CoopHostState::Ready ? lobby.settings.hostPort : lobby.runningPort, true);
			return;
		case CoopHostState::PortInUse:
			NoServer(lobby, {});
			Say(L"The server could not start: another program has port " + std::to_wstring(lobby.settings.hostPort) +
				L". Choose another one, and tell the others.");
			return;
		case CoopHostState::Failed:
			NoServer(lobby, {});
			Say(L"The server stopped" + (words.empty() ? std::wstring(L".") : L": " + CoopTextFromUtf8(words)) +
				L" Its log, " + lobby.log.filename().wstring() + L", says more.");
			return;
	}
}

// ---- The picture -----------------------------------------------------------------

void Press(int button)
{
	Lobby& lobby = TheLobby();
	if (button == CancelButton)
	{
		if (lobby.server) StopStartingServer(lobby);
		else lobby.next = MAINMENU_SCREEN;
	}
	else if (!lobby.opened) Say(L"This user has no folder where the game could keep its things.");
	else if (button == HostButton) Host(lobby);
	else Join(lobby);
}

void ButtonCallback(GUI_BUTTON* button, INT32 reason)
{
	if (!(button->uiFlags & BUTTON_ENABLED)) return;
	if (reason & MSYS_CALLBACK_REASON_LBUTTON_DWN) button->uiFlags |= BUTTON_CLICKED_ON;
	if (reason & MSYS_CALLBACK_REASON_LBUTTON_UP)
	{
		button->uiFlags &= ~BUTTON_CLICKED_ON;
		// Carried out in the screen's own frame.
		TheLobby().pressed = MSYS_GetBtnUserData(button, 0);
	}
	if (reason & (MSYS_CALLBACK_REASON_LBUTTON_DWN | MSYS_CALLBACK_REASON_LBUTTON_UP))
		InvalidateRegion(button->Area.RegionTopLeftX, button->Area.RegionTopLeftY, button->Area.RegionBottomRightX,
			button->Area.RegionBottomRightY);
}

void Line(INT16 y, UINT32 font, const wchar_t* text)
{
	(void)DisplayWrappedString(static_cast<UINT16>(iScreenWidthOffset + 50), static_cast<UINT16>(iScreenHeightOffset + y), 540, 2,
		font, FONT_MCOLOR_WHITE, text, FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED);
}

// A click on a campaign hosted before is as good as typing its name.
void HostedCallback(MOUSE_REGION* region, INT32 reason)
{
	Lobby& lobby = TheLobby();
	const auto which = static_cast<std::size_t>(MSYS_GetRegionUserData(region, 0));
	if (!(reason & MSYS_CALLBACK_REASON_LBUTTON_UP) || lobby.server || which >= lobby.hosted.size()) return;
	std::wstring name = CoopTextFromUtf8(lobby.hosted[which].name);
	SetInputFieldStringWith16BitString(CampaignField, name.data());
	SetActiveField(CampaignField);
}

void RenderHosted(const Lobby& lobby)
{
	if (lobby.hosted.empty()) return;
	const auto draw = [](INT16 x, INT16 y, const std::wstring& text, UINT8 color) {
		(void)DisplayWrappedString(static_cast<UINT16>(iScreenWidthOffset + x), static_cast<UINT16>(iScreenHeightOffset + y),
			HostedWidth, 2, FONT10ARIAL, color, text.c_str(), FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED); };
	const std::size_t rows = (std::min)(lobby.hosted.size(), MostHosted);
	draw(Fields[CampaignField].labelX, HostedY, L"Hosted before", FONT_MCOLOR_WHITE);
	for (std::size_t i = 0; i < rows; ++i)
	{
		const CoopHostedCampaign& one = lobby.hosted[i];
		std::wstring line = CoopTextFromUtf8(one.name) + L"   Day " + std::to_wstring(one.day) + L", " +
			(one.hour < 10 ? L"0" : L"") + std::to_wstring(one.hour) + (one.minute < 10 ? L":0" : L":") + std::to_wstring(one.minute);
		if (i + 1 == rows && lobby.hosted.size() > rows)
			line += L"   (and " + std::to_wstring(lobby.hosted.size() - rows) + L" more: type the name)";
		draw(Fields[CampaignField].x, static_cast<INT16>(HostedY + static_cast<INT16>(i) * HostedHeight), line, FONT_MCOLOR_LTYELLOW);
	}
}

void Render(const Lobby& lobby)
{
	HVOBJECT picture = nullptr;
	if (GetVideoObject(&picture, lobby.background))
		BltVideoObject(FRAME_BUFFER, picture, 0, (SCREEN_WIDTH - xResSize) / 2, (SCREEN_HEIGHT - yResSize) / 2,
			VO_BLT_SRCTRANSPARENCY, nullptr);
	ShadowVideoSurfaceRect(FRAME_BUFFER, iScreenWidthOffset, iScreenHeightOffset, iScreenWidthOffset + 640,
		iScreenHeightOffset + 480);
	DrawTextToScreen(L"CO-OP CAMPAIGN", 0, iScreenHeightOffset + 10, SCREEN_WIDTH, FONT14ARIAL,
		FONT_MCOLOR_WHITE, FONT_MCOLOR_BLACK, FALSE, CENTER_JUSTIFIED);
	Line(48, FONT10ARIAL, L"Play the campaign together, each with their own mercs. One of you hosts, the others join.");
	Line(140, FONT12ARIAL, L"Host");
	Line(158, FONT10ARIAL, L"Your computer runs the campaign and keeps it. Give the others its address and this port. "
		L"A name that you hosted before goes on where it was saved; a new one begins a new campaign.");
	Line(290, FONT12ARIAL, L"Join");
	Line(308, FONT10ARIAL, L"Type the address that the host gave you, such as 192.0.2.7, or with a port as in 192.0.2.7:60005.");
	for (const FieldPlace& field : Fields)
		(void)DisplayWrappedString(static_cast<UINT16>(iScreenWidthOffset + field.labelX),
			static_cast<UINT16>(iScreenHeightOffset + field.y + 3), 120, 2, FONT12ARIAL, FONT_MCOLOR_WHITE,
			field.label, FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED);
	RenderHosted(lobby);
	if (!lobby.status.empty())
		DrawTextToScreen(lobby.status.c_str(), 0, iScreenHeightOffset + 405, SCREEN_WIDTH, FONT12ARIAL,
			FONT_MCOLOR_LTYELLOW, FONT_MCOLOR_BLACK, FALSE, CENTER_JUSTIFIED);
	InvalidateRegion(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
}

void Enter(Lobby& lobby)
{
	lobby.entered = true;
	lobby.next = COOP_LOBBY_SCREEN;
	lobby.pressed = -1;
	lobby.status.clear();
	lobby.opened = OpenCoopLobbyFolders(lobby.folders, lobby.settings);
	SetCurrentCursorFromDatabase(CURSOR_NORMAL);

	ColorFillVideoSurfaceArea(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0);
	VOBJECT_DESC picture{};
	picture.fCreateFlags = VOBJECT_CREATE_FROMFILE;
	FilenameForBPP(iResolution < _800x600 ? "INTERFACE\\OptionsScreenBackGround.sti"
		: iResolution < _1024x768 ? "INTERFACE\\OptionsScreenBackGround_800x600.sti"
		: "INTERFACE\\OptionsScreenBackGround_1024x768.sti", picture.ImageFile);
	(void)AddVideoObject(&picture, &lobby.background);

	lobby.images[JoinButton] = LoadButtonImage("INTERFACE\\PreferencesButtons.sti", -1, 0, -1, 2, -1);
	lobby.images[HostButton] = UseLoadedButtonImage(lobby.images[JoinButton], -1, 1, -1, 3, -1);
	lobby.images[CancelButton] = UseLoadedButtonImage(lobby.images[JoinButton], -1, 1, -1, 3, -1);
	for (std::size_t i = 0; i < ButtonCount; ++i)
	{
		lobby.buttons[i] = CreateIconAndTextButton(lobby.images[i], ButtonText[i], OPT_BUTTON_FONT,
			OPT_BUTTON_ON_COLOR, DEFAULT_SHADOW, OPT_BUTTON_OFF_COLOR, DEFAULT_SHADOW, TEXT_CJUSTIFIED,
			iScreenWidthOffset + ButtonX[i], iScreenHeightOffset + ButtonY, BUTTON_TOGGLE, MSYS_PRIORITY_HIGH,
			DEFAULT_MOVE_CALLBACK, ButtonCallback);
		MSYS_SetBtnUserData(lobby.buttons[i], 0, static_cast<INT32>(i));
		SpecifyButtonSoundScheme(lobby.buttons[i], BUTTON_SOUND_SCHEME_BIGSWITCH3);
	}

	InitTextInputMode();
	SetTextInputCursor(CUROSR_IBEAM_WHITE);
	SetTextInputFont(static_cast<UINT16>(FONT12ARIALFIXEDWIDTH));
	Set16BPPTextFieldColor(Get16BPPColor(FROMRGB(0, 0, 0)));
	SetBevelColors(Get16BPPColor(FROMRGB(136, 138, 135)), Get16BPPColor(FROMRGB(24, 61, 81)));
	SetTextInputRegularColors(FONT_WHITE, 2);
	SetTextInputHilitedColors(2, FONT_WHITE, FONT_WHITE);
	SetCursorColor(Get16BPPColor(FROMRGB(255, 255, 255)));
	const std::array<std::wstring, FieldCount> kept{CoopTextFromUtf8(lobby.settings.name),
		CoopTextFromUtf8(lobby.settings.campaign), std::to_wstring(lobby.settings.hostPort),
		CoopTextFromUtf8(lobby.settings.server)};
	for (std::size_t i = 0; i < FieldCount; ++i)
	{
		const FieldPlace& field = Fields[i];
		const std::wstring text = kept[i].substr(0, field.most);
		AddTextInputField(iScreenWidthOffset + field.x, iScreenHeightOffset + field.y, field.width, FieldHeight,
			MSYS_PRIORITY_HIGH + 2, text.c_str(), field.most,
			i == PortField ? INPUTTYPE_NUMERICSTRICT : INPUTTYPE_ASCII);
	}
	SetActiveField(NameField);

	lobby.hosted = lobby.opened ? CoopHostedCampaigns(lobby.folders.server) : std::vector<CoopHostedCampaign>{};
	for (std::size_t i = 0; i < MostHosted; ++i)
	{
		const auto left = static_cast<UINT16>(iScreenWidthOffset + Fields[CampaignField].x);
		const auto top = static_cast<UINT16>(iScreenHeightOffset + HostedY + static_cast<INT16>(i) * HostedHeight);
		MSYS_DefineRegion(&lobby.hostedPlaces[i], left, top, static_cast<UINT16>(left + HostedWidth),
			static_cast<UINT16>(top + HostedHeight - 1), MSYS_PRIORITY_HIGH, i < lobby.hosted.size() ? CURSOR_WWW : CURSOR_NORMAL,
			MSYS_NO_CALLBACK, HostedCallback);
		MSYS_AddRegion(&lobby.hostedPlaces[i]);
		MSYS_SetRegionUserData(&lobby.hostedPlaces[i], 0, static_cast<INT32>(i));
	}

	Render(lobby);
	BlitBufferToBuffer(guiRENDERBUFFER, guiSAVEBUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
	if (const std::wstring words = TakeCoopLastWords(); !words.empty()) Say(words);
}

void Leave(Lobby& lobby)
{
	if (!lobby.entered) return;
	lobby.entered = false;
	DeleteVideoObjectFromIndex(lobby.background);
	for (MOUSE_REGION& place : lobby.hostedPlaces) MSYS_RemoveRegion(&place);
	for (const INT32 button : lobby.buttons) RemoveButton(button);
	for (const INT32 image : lobby.images) UnloadButtonImage(image);
	KillAllTextInputModes();
	SetTextInputCursor(CURSOR_IBEAM);
}

void ReadKeys(Lobby& lobby)
{
	InputAtom event;
	while (DequeueSpecificEvent(&event, KEY_DOWN | KEY_UP | KEY_REPEAT))
	{
		if (HandleTextInput(&event) || event.usEvent != KEY_DOWN) continue;
		if (event.usParam == ESC) lobby.pressed = CancelButton;
		else if (event.usParam == ENTER)
		{
			// The half of the page in which the player types.
			const INT16 field = GetActiveFieldID();
			lobby.pressed = field == CampaignField || field == PortField ? HostButton : JoinButton;
		}
	}
}
}

UINT32 CoopLobbyScreenInit( void )
{
	return TRUE;
}

UINT32 CoopLobbyScreenHandle( void )
{
	Lobby& lobby = TheLobby();
	StartFrameBufferRender();
	if (lobby.behindBox) lobby.redraw = true;
	lobby.behindBox = false;
	if (!lobby.entered) Enter(lobby);
	else ReadKeys(lobby);
	const int pressed = lobby.pressed;
	lobby.pressed = -1;
	if (pressed >= 0) Press(pressed);
	if (const unsigned difficulty = std::exchange(lobby.difficulty, 0u)) Start(lobby, false, difficulty);
	WatchServer(lobby);
	if (lobby.redraw) Render(lobby);
	lobby.redraw = false;

	MarkButtonsDirty();
	RenderButtons();
	RenderAllTextFields();
	ExecuteBaseDirtyRectQueue();
	EndFrameBufferRender();

	if (lobby.next != COOP_LOBBY_SCREEN) Leave(lobby);
	return lobby.next;
}

UINT32 CoopLobbyScreenShutdown( void )
{
	Lobby& lobby = TheLobby();
	// The window was closed while the server was still starting: nobody waits for it.
	if (lobby.server)
	{
		(void)SDL_KillProcess(lobby.server, false);
		SDL_DestroyProcess(lobby.server);
		lobby.server = nullptr;
	}
	return TRUE;
}

BOOLEAN CoopLobbyPossible( void )
{
	return ProcessRelaunch::Possible() ? TRUE : FALSE;
}

BOOLEAN CoopLobbyWantedAtOnce( void )
{
	static bool shown = false;
	if (shown || !GetFullEngineCoopClientOptions().lobby || !CoopLobbyPossible()) return FALSE;
	shown = true;
	return TRUE;
}
