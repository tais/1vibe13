#include "types.h"
#include "CoopClientStockScreens.h"

#include "aim.h"
#include "BobbyRGuns.h"
#include "BobbyRShipments.h"
#include "files.h"
#include "CampaignClockAdapter.h"
#include "CoopClientLaptopOrders.h"
#include "CoopClientMapPeople.h"
#include "CoopClientMirror.h"
#include "CoopClientStockPanels.h"
#include "FullEngineCoopClientRuntime.h"
#include "Game Clock.h"
#include "gameloop.h"
#include "GameSettings.h"
#include "HelpScreen.h"
#include "input.h"
#include "Interface.h"
#include "Interface Control.h"
#include "Interface Panels.h"
#include "jascreens.h"
#include "laptop.h"
#include "LaptopGate.h"
#include "LaptopSave.h"
#include "message.h"
#include "MessageBoxScreen.h"
#include "mousesystem.h"
#include "Render Dirty.h"
#include "screenids.h"
#include "Screens.h"
#include "sysutil.h"
#include "TextCatalog.h"
#include "Timer Control.h"
#include "video.h"
#include "vsurface.h"
#include "XML.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cwchar>
#include <exception>
#include <iterator>
#include <type_traits>

extern BOOLEAN gfEnterLapTop, fExitDueToMessageBox, gfInMsgBox, gfGamePaused, gfAtLeastOneMercWasHired;
extern BOOLEAN gfStartMapScreenToLaptopTransition;
extern BOOLEAN fDisplayMessageFlag, fDeleteMailFlag;
extern UINT8 gubCheatLevel;
void PrepareToExitHelpScreen();
void HandleNewScreenChange(UINT32 uiNewScreen, UINT32 uiOldScreen);

using CoopSession::CoopCampaignSection;

namespace
{
struct StockScreens
{
	bool open = false, entered = false, prepared = false;
	UINT32 screen = LAPTOP_SCREEN;
	// What stock asked for in the last frame. The client's game loop drops every request.
	UINT32 pending = NO_PENDING_SCREEN;
	// As the rest of the client left them.
	BOOLEAN paused = FALSE, radar = FALSE;
	UINT32 interfaceFlags = 0;
	CampaignClockSession::Snapshot clock{};
	UINT32 shownMinute = 0;
	// The page at the start of the last frame.
	UINT32 page = 0;
};

StockScreens& TheScreens()
{
	static StockScreens screens;
	return screens;
}

bool Hosted(UINT32 screen) noexcept { return screen == LAPTOP_SCREEN || screen == MSG_BOX_SCREEN; }

// Not through the registry of screens: the client's own screen is being handled there while
// it shows the laptop, and the registry takes one at a time.
UINT32 HandleHosted(UINT32 screen)
{
	return screen == LAPTOP_SCREEN ? LaptopScreenHandle() : MessageBoxScreenHandle();
}

// What a new game sets up (InitNewGame) and no record of the server brings.
void Prepare(StockScreens& screens)
{
	if (screens.prepared) return;
	screens.prepared = true;
	InitLaptopAndLaptopScreens();
	for (std::size_t i = 0; i < std::size(gAimAvailability); ++i)
	{
		gAimAvailability[i].uiIndex = gAimAvailabilityTemp[i].uiIndex;
		gAimAvailability[i].ProfilId = gAimAvailabilityTemp[i].ProfilId;
		gAimAvailability[i].ubAimArrayID = gAimAvailabilityTemp[i].ubAimArrayID;
		gAimAvailability[i].AimBio = gAimAvailabilityTemp[i].AimBio;
	}
	if (gGameExternalOptions.fIndividualHiddenPersonNames) LoadHiddenNames();
	else for (HIDDEN_NAMES_VALUES& name : zHiddenNames) name.Hidden = FALSE;
}

// The date under the laptop, and what the pages work out from the time: the server's
// clock. It only shows; nothing happens because of it.
void ShowServerClock(StockScreens& screens)
{
	CoopSession::CoopCampaignStatus status;
	bool leader = false;
	if (!GetFullEngineCoopClientRuntime().campaignStatus(status, leader)) return;
	const UINT32 minute = static_cast<UINT32>(status.worldSeconds / 60);
	if (minute == screens.shownMinute) return;
	screens.shownMinute = minute;
	InitializeJa2CampaignClock(static_cast<UINT32>(status.worldSeconds));
	const CampaignClockSession::Snapshot& clock = CaptureJa2CampaignClock();
	(void)(std::swprintf)(WORLDTIMESTR, std::size(WORLDTIMESTR), L"%ls %u, %02u:%02u",
		i18n::GetCompiledTextPack().text(i18n::TextKey::GameClockDay).data(),
		static_cast<unsigned>(clock.day), static_cast<unsigned>(clock.hour), static_cast<unsigned>(clock.minute));
}

// What the page on the screen is in the middle of stays as it is until the player is done.
bool HoldMail(CoopCampaignSection section)
{
	// The page reads the mail itself, or asks whether to throw this one away.
	return section == CoopCampaignSection::Mail && (fDisplayMessageFlag || fDeleteMailFlag);
}
bool HoldPage(CoopCampaignSection section)
{
	switch (section)
	{
		// The kit a player looks at is tried on in the merc's profile.
		case CoopCampaignSection::Profiles:
			return guiCurrentLaptopMode == LAPTOP_MODE_AIM_MEMBERS || guiCurrentLaptopMode == LAPTOP_MODE_MERC_FILES;
		default: return HoldMail(section);
	}
}

// Where this player is in the pages, and whom they just hired, is not the campaign's.
struct Visit
{
	std::array<BOOLEAN, std::extent_v<decltype(LaptopSaveInfo.fVisitedBookmarkAlready)>> visited{};
	INT32 history = LaptopSaveInfo.iCurrentHistoryPage, finances = LaptopSaveInfo.iCurrentFinancesPage,
		mail = LaptopSaveInfo.iCurrentEmailPage;
	LAST_HIRED_MERC_STRUCT hired = LaptopSaveInfo.sLastHiredMerc;
	Visit()
	{
		std::copy(std::begin(LaptopSaveInfo.fVisitedBookmarkAlready), std::end(LaptopSaveInfo.fVisitedBookmarkAlready),
			visited.begin());
	}
	void bringBack() const
	{
		std::copy(visited.begin(), visited.end(), std::begin(LaptopSaveInfo.fVisitedBookmarkAlready));
		LaptopSaveInfo.iCurrentHistoryPage = history;
		LaptopSaveInfo.iCurrentFinancesPage = finances;
		LaptopSaveInfo.iCurrentEmailPage = mail;
		LaptopSaveInfo.sLastHiredMerc = hired;
	}
};

void TakeRecords(StockScreens& screens)
{
	const Visit visit;
	const bool turned = guiCurrentLaptopMode != screens.page;
	screens.page = guiCurrentLaptopMode;
	// With an answer everything is as the server has it, and nothing a page tried out
	// outlives the page.
	const bool replaced = CoopClientLaptopAnswered() ? ReloadCoopClientMirror(HoldMail)
		: turned ? ReloadCoopClientMirror(HoldPage) : LoadCoopClientMirror(HoldPage);
	if (!replaced) return;
	visit.bringBack();
	LookForUnreadFiles();
	CoopClientLaptopLoaded();
	++gLaptopGate.records;
	RecountBobbyRayShelf();
	RefreshBobbyRShipments();
	fPausedReDrawScreenFlag = TRUE;
}

void Enter(StockScreens& screens)
{
	screens.entered = true;
	screens.screen = LAPTOP_SCREEN;
	screens.pending = NO_PENDING_SCREEN;
	// The map's people give back the clock they found, before the laptop keeps it for the end.
	CloseCoopClientMapPeople();
	screens.paused = gfGamePaused;
	screens.interfaceFlags = guiTacticalInterfaceFlags;
	screens.radar = (gRadarRegion.uiFlags & MSYS_REGION_ENABLED) ? TRUE : FALSE;
	screens.clock = CaptureJa2CampaignClock();
	screens.shownMinute = 0;
	// A cheat would only change the copy.
	gubCheatLevel = 0;
	// The copy takes stock's soldiers, options and the contents of all packs for itself.
	ReleaseCoopClientStockPanels();
	Prepare(screens);
	(void)ReloadCoopClientMirror();
	// Only who hires someone here hears where they land.
	LaptopSaveInfo.sLastHiredMerc.iIdOfMerc = -1;
	LookForUnreadFiles();
	CoopClientLaptopLoaded();
	OpenCoopClientLaptopOrders();
	screens.page = guiCurrentLaptopMode;
	if (UsingNewInventorySystem()) InitNewInventorySystem();
	else InitOldInventorySystem();
	SetLaptopExitScreen(MAP_SCREEN);
	// The clock of stock's animations stood still until now.
	(void)ResetJA2ClockSchedule(GetJA2MonotonicMilliseconds() * 1000);
	PauseTime(FALSE);
	// As stock leaves its map: the laptop grows out of the picture that is there now.
	if (gfExtraBuffer)
	{
		BlitBufferToBuffer(FRAME_BUFFER, guiEXTRABUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
		gfStartMapScreenToLaptopTransition = TRUE;
	}
}

// Everything of stock's is taken down, and the rest of the client finds what it left.
void Leave(StockScreens& screens)
{
	screens.open = false;
	if (!screens.entered) return;
	screens.entered = false;
	{
		const auto shown = OverrideCurrentScreen(LAPTOP_SCREEN);
		if (gHelpScreen.uiFlags & HELP_SCREEN_ACTIVE)
		{
			PrepareToExitHelpScreen();
			HelpScreenHandler();
		}
		// Nobody answered this box.
		if (gfInMsgBox)
		{
			gMsgBox.ExitCallback = nullptr;
			gMsgBox.bHandled = MSG_BOX_RETURN_NO;
			for (int frame = 0; gfInMsgBox && frame < 3; ++frame) (void)HandleHosted(MSG_BOX_SCREEN);
		}
		fExitDueToMessageBox = FALSE;
		if (!gfEnterLapTop) ExitLaptop();
	}
	SetPendingNewScreen(NO_PENDING_SCREEN);
	gfStartMapScreenToLaptopTransition = FALSE;
	CloseCoopClientLaptopOrders();
	gfGamePaused = screens.paused;
	guiTacticalInterfaceFlags = screens.interfaceFlags;
	if (screens.radar) MSYS_EnableRegion(&gRadarRegion);
	EnableScrollMessages();
	RestoreJa2CampaignClockSession(screens.clock);
	ReleaseCoopClientMirror();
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

// GameLoop's steps for one of these screens, in its order.
void Frame(StockScreens& screens)
{
	SetPendingNewScreen(screens.pending);
	screens.pending = NO_PENDING_SCREEN;
	{
		const auto shown = OverrideCurrentScreen(screens.screen);
		PumpJA2Clock();
		FeedMouse();
		const UINT32 wanted = gfInMsgBox ? MSG_BOX_SCREEN : GetPendingNewScreen();
		SetPendingNewScreen(NO_PENDING_SCREEN);
		if (wanted != NO_PENDING_SCREEN && wanted != screens.screen)
		{
			if (screens.screen == LAPTOP_SCREEN) ExitLaptop();
			HandleNewScreenChange(wanted, screens.screen);
			screens.screen = wanted;
		}
	}
	if (!Hosted(screens.screen)) return;
	const auto shown = OverrideCurrentScreen(screens.screen);
	const UINT32 next = HandleHosted(screens.screen);
	screens.pending = GetPendingNewScreen();
	SetPendingNewScreen(NO_PENDING_SCREEN);
	if (next != screens.screen)
	{
		HandleNewScreenChange(next, screens.screen);
		screens.screen = next;
	}
	LookAtCoopClientLaptop();
}
}

bool OpenCoopClientLaptop() noexcept
{
	StockScreens& screens = TheScreens();
	if (screens.open) return true;
	if (!CoopClientMirrorComplete()) return false;
	screens.open = true;
	return true;
}

bool CoopClientStockScreenOpen() noexcept { return TheScreens().open; }

bool RunCoopClientStockScreen() noexcept
{
	StockScreens& screens = TheScreens();
	if (!screens.open) return false;
	try
	{
		if (!screens.entered) Enter(screens);
		ShowServerClock(screens);
		// Not under a box: the page behind it waits with what it had. Nor while the player holds
		// the button down: many pages make their buttons anew when they are drawn again, and the
		// click would be lost.
		if (screens.screen == LAPTOP_SCREEN && !gfInMsgBox && !_LeftButtonDown)
		{
			TakeRecords(screens);
			const auto shown = OverrideCurrentScreen(LAPTOP_SCREEN);
			TellCoopClientLaptopAnswer();
		}
		Frame(screens);
		if (Hosted(screens.screen)) return true;
	}
	catch (const std::exception& error)
	{
		std::fprintf(stderr, "[co-op client] the laptop was closed: %s\n", error.what());
	}
	catch (...) {}
	CloseCoopClientStockScreen();
	return false;
}

void CloseCoopClientStockScreen() noexcept
{
	try { Leave(TheScreens()); }
	catch (...) {}
}
