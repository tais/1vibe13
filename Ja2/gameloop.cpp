#include "CampaignApplicationPolicy.h"
#include "TacticalActorVisibility.h"
	#include <cstdio>
	#include "sgp.h"
	#include "gameloop.h"
	#include "Screens.h"
	#include "Cursors.h"
	#include "Cursor Control.h"
	#include "Init.h"
	#include "Music Control.h"
	#include "Sys Globals.h"
	#include "laptop.h"
	#include "mapscreen.h"
	#include "Game Clock.h"
	#include "Timer Control.h"
	#include "Overhead.h"
	#include "LibraryDataBase.h"
	#include "Map Screen Interface.h"
	#include "Tactical Save.h"
	#include "Interface.h"
	#include "GameSettings.h"
	#include "CampaignFeatures.h"
	#include "GameContext.h"
	#include "DedicatedCoopRuntime.h"
	#include "DedicatedCoopSurrender.h"
#include "DedicatedCoopBattleNotice.h"
#include "DedicatedCoopMeanwhile.h"
#include "DedicatedCoopNativePrompt.h"
	#include "CoopClientScenes.h"
#include "DedicatedCoopPlayerPause.h"
	#include "CoopClientAtmosphere.h"
	#include "FullEngineCoopClientPresentationRuntime.h"
	#include "FullEngineCoopClientRuntime.h"
	#include "FullEngineCoopClientScreen.h"
#include "TacticalCommandHost.h"
#include "TacticalInterruptHost.h"
	#include "TacticalWorldObserverHost.h"
	#include <Engine/Core/StateTransition.h>
	#include "Interface Control.h"
	#include "Text.h"
	#include "HelpScreen.h"
	#include "PreBattle Interface.h"
	#include "Map Screen Interface Map Inventory.h"//dnl ch51 081009
	#include "World Items.h"//dnl ch77 191113
	#include "Ambient Control.h"	// sevenfm

#include "SaveLoadScreen.h"

//**ddd direct link libraries (MSVC-only; ignored by clang/gcc and the CMake build)
#ifdef _MSC_VER
#pragma comment (lib, "user32.lib")
#pragma comment (lib, "gdi32.lib")
#pragma comment (lib, "advapi32.lib")
#pragma comment (lib, "shell32.lib")
#endif

#include "ub_config.h"

// rain
#include "Rain.h"
// end rain

// arynn : render mouse regions
#include "line.h"

//network headers
#include "connect.h"

static bool IsOverlayScreen(UINT32 screen)
{
	return screen == MSG_BOX_SCREEN || screen == MP_CHAT_SCREEN;
}

static StateTransitionResult RecordScreenTransition(UINT32 screen)
{
	return GetGameContext().screenController().transitionTo(
		screen,
		[](UINT32 candidate) { return IsOverlayScreen(candidate); });
}

static void RequestScreenTransition(UINT32 screen)
{
	StateController<UINT32>& controller =
		GetGameContext().screenController();
	if (screen == NO_PENDING_SCREEN)
		controller.cancelPending();
	else
		controller.request(screen);
}

static StateTransitionResult CommitPendingScreenTransition()
{
	return GetGameContext().screenController().commitPending(
		[](UINT32 candidate) { return IsOverlayScreen(candidate); });
}

UINT32 GetPendingNewScreen()
{
	const UINT32* pending =
		GetGameContext().screenController().pending();
	return pending ? *pending : NO_PENDING_SCREEN;
}

UINT32 GetCurrentScreen()
{
	const UINT32* current =
		GetGameContext().screenController().current();
	return current ? *current : EDIT_SCREEN;
}

UINT32 GetPreviousScreen()
{
	const UINT32* previous =
		GetGameContext().screenController().previous();
	return previous ? *previous : NO_PENDING_SCREEN;
}

ScopedCurrentScreenOverride OverrideCurrentScreen(UINT32 screen)
{
	return GetGameContext().screenController().scopedCurrentOverride(screen);
}

INT32	giStartingMemValue = 0;

#define	DONT_CHECK_FOR_FREE_SPACE		255
UINT8		gubCheckForFreeSpaceOnHardDriveCount=DONT_CHECK_FOR_FREE_SPACE;

extern	BOOLEAN	DoSkiMessageBox( UINT8 ubStyle, STR16 zString, UINT32 uiExitScreen, UINT8 ubFlags, MSGBOX_CALLBACK ReturnCallback );

extern void NotEnoughHardDriveSpaceForQuickSaveMessageBoxCallBack( UINT8 bExitValue );
extern BOOLEAN gfTacticalPlacementGUIActive;
extern BOOLEAN gfTacticalPlacementGUIDirty;
extern BOOLEAN gfValidLocationsChanged;
extern BOOLEAN	gfInMsgBox;
extern BOOLEAN gfInChatBox; // OJW - 20090314 - new chatbox

namespace
{
class GameStartupGuard
{
public:
	~GameStartupGuard() noexcept
	{
		if (committed_) return;
		try { (void)GetGameContext().packageLifecycle().rollback(); }
		catch (...) {}
		while (initializedScreens_ > 0)
		{
			--initializedScreens_;
			try { (void)ShutdownRegisteredScreen(initializedScreens_); }
			catch (...) {}
		}
		if (tacticalSave_)
		{
			try { InitTacticalSave(FALSE); }
			catch (...) {}
		}
		if (fonts_)
		{
			try { ShutdownFonts(); }
			catch (...) {}
		}
		if (cursors_)
		{
			try { CursorDatabaseClear(); }
			catch (...) {}
		}
		if (buttons_)
		{
			try { ShutdownButtonSystem(); }
			catch (...) {}
		}
		if (mouse_)
		{
			try { MSYS_Shutdown(); }
			catch (...) {}
		}
		if (externalOptions_)
		{
			try { FreeGameExternalOptions(); }
			catch (...) {}
		}
	}

	void loadedExternalOptions() { externalOptions_ = true; }
	void attemptingMouse() { mouse_ = true; }
	void attemptingButtons() { buttons_ = true; }
	void initializedCursors() { cursors_ = true; }
	void initializedFonts() { fonts_ = true; }
	void initializedTacticalSave() { tacticalSave_ = true; }
	void initializedScreen() { ++initializedScreens_; }
	void commit() { committed_ = true; }

private:
	std::size_t initializedScreens_ = 0;
	bool externalOptions_ = false;
	bool mouse_ = false;
	bool buttons_ = false;
	bool cursors_ = false;
	bool fonts_ = false;
	bool tacticalSave_ = false;
	bool committed_ = false;
};

bool gGameManagerInitialized = false;
}


// callback to confirm game is over
void EndGameMessageBoxCallBack( UINT8 bExitValue );
void HandleNewScreenChange( UINT32 uiNewScreen, UINT32 uiOldScreen );

// The InitializeGame function is responsible for setting up all data and Gaming Engine
// tasks which will run the game

#ifdef JA2BETAVERSION
BOOLEAN gubReportMapscreenLock = 0;
static void ReportMapscreenErrorLock()
{
	switch( gubReportMapscreenLock )
	{
		case 1:
			DoScreenIndependantMessageBox( L"You have just loaded the game which is in a state that you shouldn't be able to.	You can still play, but there should be a sector with enemies co-existing with mercs.	Please don't report that.", MSG_BOX_FLAG_OK, NULL );
			fDisableDueToBattleRoster = FALSE;
			fDisableMapInterfaceDueToBattle = FALSE;
			gubReportMapscreenLock = 0;
			break;
		case 2:
			DoScreenIndependantMessageBox( L"You have just saved the game which is in a state that you shouldn't be able to.	Please report circumstances (ex:	merc in other sector pipes up about enemies), etc.	Autocorrected, but if you reload the save, don't report the error appearing in load.", MSG_BOX_FLAG_OK, NULL );
			fDisableDueToBattleRoster = FALSE;
			fDisableMapInterfaceDueToBattle = FALSE;
			gubReportMapscreenLock = 0;
			break;
	}
}
#endif

BOOLEAN InitializeGame(void)
{
	UINT32				uiIndex;
	if (gGameManagerInitialized) return TRUE;
	GameStartupGuard startup;

	giStartingMemValue = MemGetFree( );

	//InitializeLua();
	is_networked = FALSE;
	is_client = FALSE;
	is_server = FALSE;

	// Set up the debugging topics
	//
	// Turn off all the flags
	ClearAllDebugTopics();
	//
	// Now turn on the ones we are interested in watching
	RegisterJA2DebugTopic( TOPIC_JA2OPPLIST, "Reg" );
	RegisterJA2DebugTopic( TOPIC_JA2INTERRUPT, "Reg" );

	// Snap: Read options from an INI file in the default of custom Data directory
	// Moved this up because some settings are used during other inits
	LoadGameAPBPConstants();
	startup.loadedExternalOptions();
	LoadGameExternalOptions();
	// Load new ini - SANDRO
	LoadSkillTraitsExternalSettings();

	// HEADROCK HAM 4: Read CTH values
	LoadCTHConstants();
	//DBrot: load mod settings
	LoadModSettings();
	// silversurfer: load item settings modifiers
	LoadItemSettings();
	// Load externalised taunts settings
	LoadTauntsSettings();
	// Load helicopter repair settings
	LoadHelicopterRepairRefuelSettings();
	// Load externalised morale settings
	LoadMoraleSettings();
	// Load externalised reputation settings
	LoadReputationSettings();
	// Load creatures settings
	LoadCreaturesSettings();
	// Load rebel command settings
	LoadRebelCommandSettings();

	if (CampaignApplicationPolicy(GetGameContext().capabilities())
			.shouldLoadUnfinishedBusinessOptions())
		LoadGameUBOptions();

	TacticalActorVisibility::initializeRanges(); //lal

	// Initlaize mouse subsystems
	startup.attemptingMouse();
	if (!MSYS_Init()) return FALSE;
	startup.attemptingButtons();
	if (!InitButtonSystem()) return FALSE;
	startup.initializedCursors();
	InitCursors( );

	SetFastForwardPeriod(gGameExternalOptions.iFastForwardPeriod);
	SetFastForwardKey(gGameExternalOptions.iFastForwardKey);
	SetNotifyFrequencyKey(gGameExternalOptions.iNotifyFrequency);
	SetClockSpeedPercent(gGameExternalOptions.fClockSpeedPercent);

	// Init Fonts
	if ( !InitializeFonts( ) )
	{
		// Send debug message and quit
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, "COULD NOT INIT FONT SYSTEM...");
		return FALSE;
	}
	startup.initializedFonts();

	//Deletes all the Temp files in the Maps\Temp directory
	startup.initializedTacticalSave();
	InitTacticalSave( TRUE );

	// Initialize Game Screens.
	for (uiIndex = 0; uiIndex < MAX_SCREENS; uiIndex++)
	{
		if (InitializeRegisteredScreen(uiIndex) == FALSE)
		{ // Failed to initialize one of the screens.
			return FALSE;
		}
		startup.initializedScreen();
	}

	//Init the help screen system
	InitHelpScreenSystem();
	
	//LoadSavegame Slot 
	LoadSaveGameOldOrNew();

	//Loads the saved (if any) general JA2 game settings
	LoadGameSettings();
	LoadFeatureFlags();
	if (!GetGameContext().advancePackagesTo(PackageBootstrapPhase::Configure))
	{
		return FALSE;
	}

	GetGameContext().screenController().reset(INIT_SCREEN);

	gGameManagerInitialized = true;
	startup.commit();
	return TRUE;
}

// The ShutdownGame function will free up/undo all things that were started in InitializeGame()
// It will also be responsible to making sure that all Gaming Engine tasks exit properly

void ShutdownGame(void)
{
	if (!gGameManagerInitialized) return;
	gGameManagerInitialized = false;
	GameContext& game = GetGameContext();
	if (game.lifecycle() == EngineLifecycle::Stopped)
	{
		// The shell can be closed before InitScreen starts the full JA2 runtime
		// (window close during splash, startup rejection, automated hosts). Do
		// not run the tactical/strategic teardown against objects that were
		// never initialized; unwind only the Configure package phase and the
		// resources acquired by InitializeGame.
		const PackageLifecycleRollbackResult rollback =
			game.packageLifecycle().rollback();
		if (!rollback)
			game.log().write(LogRecord{
				LogSeverity::Error, "lifecycle",
				"Pre-runtime game-shell package rollback was incomplete"});
		for (UINT32 screen = MAX_SCREENS; screen > 0; --screen)
			(void)ShutdownRegisteredScreen(screen - 1);
		CursorDatabaseClear();
		ShutdownFonts();
	}
	else
	{
		// handle shutdown of game with respect to preloaded mapscreen graphics
		HandleRemovalOfPreLoadedMapGraphics( );
		ShutdownJA2( );
	}

	//Save the general save game settings to disk
	ReturnPlayersOwnFeatures();	// a co-op campaign's zombies are not the player's
	SaveGameSettings();
	SaveFeatureFlags();

	//shutdown the file database manager
	ShutDownFileDatabase( );

	if(gGameExternalOptions.fEnableInventoryPoolQ)//dnl ch51 081009
		MemFreeInventoryPoolQ();

	//Deletes all the Temp files in the Maps\Temp directory
	InitTacticalSave( FALSE );

	//ShutdownLua( );

	FreeGameExternalOptions();
	ShutdownButtonSystem();
	MSYS_Shutdown();
}


// This is the main Gameloop. This should eventually be one big switch statement which represents
// the state of the game (i.e. Main Menu, PC Generation, Combat loop, etc....)
// This function exits constantly and reenters constantly

// rain
static BOOLEAN gfSkipFrame = FALSE;

extern void RefreshBoxes( );

static FramePlan PrepareGameFrame()
{
	// Tick sinks isolate exceptions. Abort this frame before screen, command or
	// observer work if the authoritative native clock failed inside one.
	GetGameContext().campaignSimulation().throwIfFailed();
	// Native gameplay waits for the explicit shared answer. The completed-frame
	// observer and dedicated transport pump still run, including reconnects.
	if (DedicatedCoopSurrenderPending() || DedicatedCoopBattleNoticePending() || DedicatedCoopMeanwhilePending() ||
		DedicatedCoopNpcQuestionPending()) return FramePlan{};
	// Nor while a player has paused the game: any player's key goes on.
	if (DedicatedCoopPlayersPaused()) return FramePlan{};
	//	DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"GameLoop");

	InputAtom	InputEvent;
	POINT		MousePos;
	UINT32		uiOldScreen=GetCurrentScreen();

	if(_LeftButtonDown | _RightButtonDown)//dnl ch77 191113 to prevent memory corruption during resize
		ResizeWorldItems();

	//DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"GameLoop: get mouse position");
	MousePos.x = gusMouseXPos;
	MousePos.y = gusMouseYPos;

	// Hook into mouse stuff for MOVEMENT MESSAGES
	//DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"GameLoop: get mouse hook");
	MouseSystemHook(MOUSE_POS, (UINT16)MousePos.x ,(UINT16)MousePos.y ,_LeftButtonDown, _RightButtonDown);
	//DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"GameLoop: get music");
	MusicPoll( FALSE );

	//DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"GameLoop: check for mouse events");
	//*** dddd
	//while (DequeueSpecificEvent(&InputEvent, LEFT_BUTTON_REPEAT|RIGHT_BUTTON_REPEAT|LEFT_BUTTON_DOWN|LEFT_BUTTON_UP|RIGHT_BUTTON_DOWN|RIGHT_BUTTON_UP ) == TRUE )
	while (DequeueSpecificEvent(&InputEvent, 
		LEFT_BUTTON_REPEAT|RIGHT_BUTTON_REPEAT|
		LEFT_BUTTON_DOWN|LEFT_BUTTON_UP|MIDDLE_BUTTON_UP|X1_BUTTON_UP|X2_BUTTON_UP|
		RIGHT_BUTTON_DOWN|RIGHT_BUTTON_UP|MIDDLE_BUTTON_DOWN|X1_BUTTON_DOWN|X2_BUTTON_DOWN|
		MOUSE_WHEEL_UP|MOUSE_WHEEL_DOWN) == TRUE )
	{
		// HOOK INTO MOUSE HOOKS
	//DebugMsg (TOPIC_JA2,DBG_LEVEL_3,String("GameLoop: mouse event %d", InputEvent.usEvent ));
		MouseSystemHook(InputEvent.usEvent, (UINT16)MousePos.x ,(UINT16)MousePos.y ,_LeftButtonDown, _RightButtonDown);
		

	/*	switch(InputEvent.usEvent)
	{
			case LEFT_BUTTON_DOWN:
				MouseSystemHook(LEFT_BUTTON_DOWN, (INT16)MousePos.x, (INT16)MousePos.y,_LeftButtonDown, _RightButtonDown);
				break;
			case LEFT_BUTTON_UP:
				MouseSystemHook(LEFT_BUTTON_UP, (INT16)MousePos.x, (INT16)MousePos.y ,_LeftButtonDown, _RightButtonDown);
				break;
			case RIGHT_BUTTON_DOWN:
				MouseSystemHook(RIGHT_BUTTON_DOWN, (INT16)MousePos.x, (INT16)MousePos.y,_LeftButtonDown, _RightButtonDown);
				break;
			case RIGHT_BUTTON_UP:
				MouseSystemHook(RIGHT_BUTTON_UP, (INT16)MousePos.x, (INT16)MousePos.y,_LeftButtonDown, _RightButtonDown);
				break;
			case LEFT_BUTTON_REPEAT:
				MouseSystemHook(LEFT_BUTTON_REPEAT, (INT16)MousePos.x, (INT16)MousePos.y,_LeftButtonDown, _RightButtonDown);
				break;
			case RIGHT_BUTTON_REPEAT:
				MouseSystemHook(RIGHT_BUTTON_REPEAT, (INT16)MousePos.x, (INT16)MousePos.y,_LeftButtonDown, _RightButtonDown);
				break;
	}*/

	}



	//DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"GameLoop: check for errors");
	if ( gfGlobalError )
	{
		//DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"GameLoop: global error");

		RecordScreenTransition(ERROR_SCREEN);
	}

/*
	// Madd: removed check because it kept coming up for me, even on new games, even though I have 12GB free!!	I think the "DoesUserHaveEnoughHardDriveSpace" function is busted.
	//if we are to check for free space on the hard drive
	//DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"GameLoop: check hard drive");
	if( gubCheckForFreeSpaceOnHardDriveCount < DONT_CHECK_FOR_FREE_SPACE )
	{
		//only if we are in a screen that can get this check
		if( GetCurrentScreen() == MAP_SCREEN || GetCurrentScreen() == GAME_SCREEN || GetCurrentScreen() == SAVE_LOAD_SCREEN )
		{
			//DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"GameLoop: check for free hard drive space");
			if( gubCheckForFreeSpaceOnHardDriveCount < 1 )
			{
				gubCheckForFreeSpaceOnHardDriveCount++;
			}
			else
			{
				// Make sure the user has enough hard drive space
				if( !DoesUserHaveEnoughHardDriveSpace() )
				{
					CHAR16	zText[512];
					CHAR16	zSpaceOnDrive[512];
					UINT32	uiSpaceOnDrive;
					CHAR16	zSizeNeeded[512];

					swprintf( zSizeNeeded, L"%d", REQUIRED_FREE_SPACE / BYTESINMEGABYTE );
					InsertCommasForDollarFigure( zSizeNeeded );

					uiSpaceOnDrive = GetFreeSpaceOnHardDriveWhereGameIsRunningFrom( );

					swprintf( zSpaceOnDrive, L"%.2f", uiSpaceOnDrive / (FLOAT)BYTESINMEGABYTE );

					swprintf( zText, pMessageStrings[ MSG_LOWDISKSPACE_WARNING ], zSpaceOnDrive, zSizeNeeded );

					if( guiPreviousOptionScreen == MAP_SCREEN )
						DoMapMessageBox( MSG_BOX_BASIC_STYLE, zText, MAP_SCREEN, MSG_BOX_FLAG_OK, NULL );
					else
						DoMessageBox( MSG_BOX_BASIC_STYLE, zText, GAME_SCREEN, MSG_BOX_FLAG_OK, NULL, NULL );
				}
				gubCheckForFreeSpaceOnHardDriveCount = DONT_CHECK_FOR_FREE_SPACE;
			}
		}
	}
*/
	// ATE: Force to be in message box screen!
	if ( gfInMsgBox )
	{
		//DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"GameLoop: message box");
		RequestScreenTransition(MSG_BOX_SCREEN);
	}

	// OJW - 20090314 - new chatbox
	if (gfInChatBox)
	{
		RequestScreenTransition(MP_CHAT_SCREEN);
	}
	const UINT32 pendingScreen = GetPendingNewScreen();
	if ( pendingScreen != NO_PENDING_SCREEN )
	{
		const UINT32 currentScreen = GetCurrentScreen();
		// Based on active screen, deinit!
		if( pendingScreen != currentScreen )
		{
			switch( currentScreen )
			{
			case MAP_SCREEN:
				if( pendingScreen != MSG_BOX_SCREEN && pendingScreen != MP_CHAT_SCREEN )
				{
					EndMapScreen( FALSE );
				}
				break;
			case LAPTOP_SCREEN:
				ExitLaptop();
				break;
			}
		}

		// if the screen has chnaged
		if( uiOldScreen != pendingScreen )
		{
			// Set the fact that the screen has changed
			uiOldScreen = pendingScreen;

			HandleNewScreenChange( pendingScreen, currentScreen );
		}
		CommitPendingScreenTransition();

	}

	//DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"GameLoop: screen changed");
	const UINT32 handledScreen = GetCurrentScreen();
	uiOldScreen = HandleRegisteredScreen(handledScreen);

	// if the screen has changed
	if( uiOldScreen != handledScreen )
	{
		HandleNewScreenChange( uiOldScreen, handledScreen );
		RecordScreenTransition(uiOldScreen);

	{	// dedicated server console: announce screen transitions
		extern BOOLEAN gfDedicatedServer;
		static UINT32 uiLastLoggedScreen = 0xFFFFFFFF;
		if ( gfDedicatedServer && uiOldScreen != uiLastLoggedScreen )
		{
			uiLastLoggedScreen = uiOldScreen;
			printf( "[dedicated] screen -> %u\n", (unsigned)uiOldScreen );
			fflush( stdout );
		}
	}
	}

	// rain
	RenderRain();

	// sevenfm: update tactical ambients
	if (GetCurrentScreen() == GAME_SCREEN)
	{
		UpdateFireAmbient();
	}

	// Flugente: dynamic opinions: Dialogue Boxes need to be refreshed
	if (gGameExternalOptions.fDynamicOpinions)
	{
		RefreshBoxes();
	}
	
	// Flugente:disguised mercs can distract enemies by talking to them. In order to display that, we sometimes display excerpts of their 'chats'
	CheckChatPartners();

	//DEBUG MODE : DEBUG RENDER ENTRY : point to drop in debugging render code
	if( (gGameSettings.fOptions[TOPTION_RETAIN_DEBUG_OPTIONS_IN_RELEASE]) || (JA2BETAVERSION_FLAG))
	{
		// arynn : render mouse regions
		if(gGameSettings.fOptions[TOPTION_RENDER_MOUSE_REGIONS])
		{
			MOUSE_REGION *curr;
			UINT32 uiDestPitchBYTES;
			UINT8 *pDestBuf;

			curr = get_first_entry_in_MSYS_RegList();

			while((curr != NULL) )
			{
				pDestBuf = LockVideoSurface( FRAME_BUFFER, &uiDestPitchBYTES );
				SetClippingRegionAndImageWidth( uiDestPitchBYTES, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT );
				LineDraw(		TRUE,	curr->RegionTopLeftX,		curr->RegionTopLeftY, 
										curr->RegionBottomRightX,	curr->RegionBottomRightY, 
										Get16BPPColor( FROMRGB( 200, 200, 200 )), pDestBuf);
				RectangleDraw(	TRUE,	curr->RegionTopLeftX,		curr->RegionTopLeftY, 
										curr->RegionBottomRightX,	curr->RegionBottomRightY,
										Get16BPPColor( FROMRGB( 200, 200, 200 )), pDestBuf);
				curr = get_next_entry_in_MSYS_RegList(curr);
				UnLockVideoSurface( FRAME_BUFFER );
			}
		}
	}
	else
	{
		//when coming from a recent debug.exe to a rel.exe, and option to carry over debug functions is off, disable debug mode options
		gGameSettings.fOptions[TOPTION_RENDER_MOUSE_REGIONS] = FALSE;
	}



	FramePlan plan;
	if( gfSkipFrame )
	{
		gfSkipFrame = FALSE;
		plan.present = false;
	}
	return plan;
}

static void CompleteGameFrame()
{
	guiGameCycleCounter++;

	// Campaign time advances before package simulation callbacks on the fixed
	// tick stream. The render-paced portion only maintains the clock UI.
	UpdateClockPresentation();

#ifdef JA2BETAVERSION
	if( gubReportMapscreenLock )
	{
		ReportMapscreenErrorLock();
	}
#endif

	// WANNE: Removed Low CPU option
	/*
	if( gGameSettings.fOptions[ TOPTION_LOW_CPU_USAGE ] == TRUE )
	{
		// decrease CPU load patch from MTX (http://www.ja-galaxy-forum.com/board/ubbthreads.php/ubb/showflat/Number/102405/page/1#Post102405)
		//OK! 12% CPU:
		//Sleep(10);

		// decrease CPU load patch from defrog
		clock_t endTime = clock();

		//long sleeptime = 33 - (endTime-startTime)/(CLK_TCK/1000);
		long sleeptime = 33 - (endTime-startTime);

		if( sleeptime > 0 )
			Sleep(sleeptime);
	}
	*/

	if ( is_networked )
	{
		client_packet();
		server_packet();
	}

	DrainJa2TacticalCommandsAtSafeFrame(GetGameContext());
	if (IsDedicatedCoopProcess())
		(void)PollJa2TacticalInterruptRelease();
	UpdateJa2TacticalWorldObserverAtSafeFrame(GetGameContext().runtimeMessages());
	//DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"GameLoop done");
}

static FramePlan PrepareFullEngineCoopClientFrame()
{
	// Campaign load is an identity/compatibility input for this process, not a
	// local authority transition. Discard its restored screen request without
	// running legacy screen teardown or any generic frame hook which can mutate
	// that cold campaign (world-item resizing is one such hook).
	RequestScreenTransition(NO_PENDING_SCREEN);
	// A Meanwhile, the ending or the brothel's smile has the screen to itself; the
	// tactical view was shut down for it and is built again afterwards.
	if (CoopClientSceneFrame())
	{
		if (GetCurrentScreen() != INIT_SCREEN) (void)RecordScreenTransition(INIT_SCREEN);
		return FramePlan{};
	}
	const bool presentationReady =
		SynchronizeFullEngineCoopClientPresentation();

	// A ready presentation may remain in GAME_SCREEN, but this branch invokes
	// only MainGameScreenHandle's explicitly gated renderer subset. Input is
	// consumed by the isolated co-op controller and sent as intents before the
	// frame; legacy tactical UI input and simulation never run.
	if (presentationReady && GetCurrentScreen() == GAME_SCREEN)
	{
		HandleFullEngineCoopClientInput();
		RefreshFullEngineCoopClientPresentationFocus();
		const UINT32 requested = HandleRegisteredScreen(GAME_SCREEN);
		if (requested != GAME_SCREEN)
		{
			ShutdownFullEngineCoopClientPresentation();
			(void)RecordScreenTransition(INIT_SCREEN);
		}
		return FramePlan{};
	}

	// Initialization and every fail-closed/resynchronizing interval retain the
	// diagnostic INIT child. Let that state machine finish all engine startup
	// phases before it is allowed to request the first presentation transition.
	if (GetCurrentScreen() != INIT_SCREEN)
		(void)RecordScreenTransition(INIT_SCREEN);
	const UINT32 requested = HandleRegisteredScreen(INIT_SCREEN);
	if (requested == GAME_SCREEN && presentationReady)
		(void)RecordScreenTransition(GAME_SCREEN);
	else if (requested != INIT_SCREEN)
	{
		RequestScreenTransition(NO_PENDING_SCREEN);
		(void)RecordScreenTransition(INIT_SCREEN);
	}
	return FramePlan{};
}

void GameLoop(void)
{
	if (IsFullEngineCoopClientProcess())
	{
		// The cold checkpoint is compatibility/load input only. A passive client
		// must not run PumpJA2Clock, package messages, runtime updates, fixed
		// simulation ticks, or any tactical command/observer host against it.
		// Keep the fail-closed INIT shell or renderer-only GAME screen responsive,
		// present it directly, then advance only the isolated client transport at
		// this completed UI boundary.
		const FramePlan plan = PrepareFullEngineCoopClientFrame();
		// SDL hides the system pointer because JA2 composites its own. The
		// passive INIT/GAME paths bypass normal tactical cursor selection, and
		// INIT/loading can erase it, so restore the presentation-only pointer
		// after screen rendering on every frame (including reconnect waits).
		if (!RefreshFullEngineCoopClientCursor())
		{
			gfProgramIsRunning = FALSE;
			return;
		}
		// Songs, sounds and stock's fades, once a frame on every screen.
		ServiceCoopClientAtmosphere();
		if (plan.present)
			GetGameContext().services().frames.present(
				plan.presentationMode);
		++guiGameCycleCounter;

		FullEngineCoopClientRuntime& runtime =
			GetFullEngineCoopClientRuntime();
		runtime.pumpAfterCommittedFrame();
		if (runtime.failed())
		{
			const CoopRuntimeFailureDiagnostic& diagnostic =
				runtime.failureDiagnostic();
			std::fprintf(stderr,
				"[co-op client] runtime failed: %s; stage=%s; reason=%s; "
				"detail=%s; endpoint=%s:%u\n",
				FullEngineCoopClientRuntimeErrorName(runtime.error()),
				diagnostic.stage(), diagnostic.reason(), diagnostic.detail(),
				runtime.serverHost()[0] != '\0' ? runtime.serverHost() :
					"<unavailable>",
				static_cast<unsigned>(runtime.serverPort()));
			gfProgramIsRunning = FALSE;
		}
		return;
	}

	// A later/manual loop attempt must not drain messages or native commands
	// after a failed campaign tick, even if frame pacing was reset.
	GetGameContext().campaignSimulation().throwIfFailed();
	BeginJa2TacticalCommandFrame(GetGameContext());
	// Co-op intents are admitted only after the previous committed frame. Drain
	// that bounded prefix before any legacy timer, AI, or UI work can invalidate
	// the live policy which authorized it. The completed-frame drain remains the
	// normal package path and should find this co-op prefix empty.
	if (IsDedicatedCoopProcess())
		DrainJa2TacticalCommandsAtSafeFrame(GetGameContext());
	// The legacy timer counters and soldier animation timers share game state
	// with this frame. Advance them here so no worker can mutate those objects
	// while tactical/UI code is consuming them.
	PumpJA2Clock();
	GetGameContext().frameDriver().runFrame(PrepareGameFrame, CompleteGameFrame);
	if (IsDedicatedCoopProcess())
	{
		DedicatedCoopRuntime& runtime = GetDedicatedCoopRuntime();
		runtime.pumpAfterCommittedFrame(GetGameContext());
		if (runtime.failed())
		{
			const CoopRuntimeFailureDiagnostic& diagnostic =
				runtime.failureDiagnostic();
			std::fprintf(stderr,
				"[dedicated] co-op runtime failed: %s; stage=%s; reason=%s; "
				"detail=%s; endpoint=%s:%u\n",
				DedicatedCoopRuntimeErrorName(runtime.error()),
				diagnostic.stage(), diagnostic.reason(), diagnostic.detail(),
				runtime.bindAddress()[0] != '\0' ? runtime.bindAddress() :
					"<unavailable>",
				static_cast<unsigned>(runtime.bindPort()));
		}
	}
}

void SetCurrentScreen( UINT32 uiNewScreen )
{
	RecordScreenTransition(uiNewScreen);
	HandleRegisteredScreen(GetCurrentScreen());

}

void SetPendingNewScreen( UINT32 uiNewScreen )
{
	if ( RefuseDedicatedCoopScreen( uiNewScreen ) ) return;
	RequestScreenTransition(uiNewScreen);
}

// rain
extern UINT32 guiRainLoop;
// end rain

// sevenfm
extern UINT32 guiCurrentSteadyStateSoundHandle;

// Gets called when the screen changes, place any needed in code in here
void HandleNewScreenChange( UINT32 uiNewScreen, UINT32 uiOldScreen )
{
	//if we are not going into the message box screen, and we didnt just come from it
	if( ( uiNewScreen != MSG_BOX_SCREEN && uiOldScreen != MSG_BOX_SCREEN && uiNewScreen != MP_CHAT_SCREEN && uiOldScreen != MP_CHAT_SCREEN ) )
	{
		//reset the help screen
		NewScreenSoResetHelpScreen( );
	}

	//rain
	if( uiNewScreen == MAP_SCREEN )
	{
		if ( guiRainLoop != NO_SAMPLE )
		{
			SoundStop( guiRainLoop );
			guiRainLoop = NO_SAMPLE;
		}
	}
	// end rain

	// sevenfm: start/stop SSA
	if (uiNewScreen == GAME_SCREEN)
	{
		// check that no sound is playing currently
		if (guiCurrentSteadyStateSoundHandle == NO_SAMPLE)
		{
			SetSSA();
		}
	}
	else if (uiNewScreen != MSG_BOX_SCREEN)
	{
		// Stop SSA
		if (guiCurrentSteadyStateSoundHandle != NO_SAMPLE)
		{
			SoundStop(guiCurrentSteadyStateSoundHandle);
			guiCurrentSteadyStateSoundHandle = NO_SAMPLE;
		}
		// stop ambients
		StopFireAmbient();
	}
}

void HandleShortCutExitState( void )
{
	// look at the state of fGameIsRunning, if set false, then prompt user for confirmation

	// use YES/NO Pop up box, settup for particular screen
	SGPRect pCenteringRect= {0 + xResOffset, 0, SCREEN_WIDTH - xResOffset, INV_INTERFACE_START_Y };

	if( GetCurrentScreen() == ERROR_SCREEN )
	{ //an assert failure, don't bring up the box!
		gfProgramIsRunning = FALSE;
		return;
	}

	if( GetCurrentScreen() == AUTORESOLVE_SCREEN )
	{
		DoMessageBox(	MSG_BOX_BASIC_STYLE, pMessageStrings[ MSG_EXITGAME ],	GetCurrentScreen(), ( MSG_BOX_FLAG_YESNO | MSG_BOX_FLAG_USE_CENTERING_RECT ),	EndGameMessageBoxCallBack,	&pCenteringRect );
		return;
	}

	/// which screen are we in?
	if ( (guiTacticalInterfaceFlags & INTERFACE_MAPSCREEN ) )
	{
		// set up for mapscreen
		DoMapMessageBox( MSG_BOX_BASIC_STYLE, pMessageStrings[ MSG_EXITGAME ], MAP_SCREEN, MSG_BOX_FLAG_YESNO, EndGameMessageBoxCallBack );

	}
	else if( GetCurrentScreen() == LAPTOP_SCREEN )
	{
		// set up for laptop
		DoLapTopSystemMessageBox( MSG_BOX_LAPTOP_DEFAULT,	pMessageStrings[ MSG_EXITGAME ], LAPTOP_SCREEN, MSG_BOX_FLAG_YESNO, EndGameMessageBoxCallBack );
	}
	else if( GetCurrentScreen() == SHOPKEEPER_SCREEN )
	{
		DoSkiMessageBox( MSG_BOX_BASIC_STYLE, pMessageStrings[ MSG_EXITGAME ], SHOPKEEPER_SCREEN, MSG_BOX_FLAG_YESNO, EndGameMessageBoxCallBack );
	}
	else
	{

		// check if error or editor
#ifdef JA2BETAVERSION
		if ( GetCurrentScreen() == AIVIEWER_SCREEN || GetCurrentScreen() == QUEST_DEBUG_SCREEN )
		{
			// then don't prompt
			gfProgramIsRunning = FALSE;
			return;
		}
#endif

		if( ( GetCurrentScreen() == ERROR_SCREEN ) || ( GetCurrentScreen() == EDIT_SCREEN ) || ( GetCurrentScreen() == DEBUG_SCREEN ) )
		{
			// then don't prompt
			gfProgramIsRunning = FALSE;
			return;
		}

		// set up for all otherscreens
		DoMessageBox(	MSG_BOX_BASIC_STYLE, pMessageStrings[ MSG_EXITGAME ],	GetCurrentScreen(), ( UINT8 ) ( MSG_BOX_FLAG_YESNO | MSG_BOX_FLAG_USE_CENTERING_RECT ),	EndGameMessageBoxCallBack,	&pCenteringRect );
	}
}


void EndGameMessageBoxCallBack( UINT8 bExitValue )
{
	// yes, so start over, else stay here and do nothing for now
	if( bExitValue == MSG_BOX_RETURN_YES )
	{
		gfProgramIsRunning = FALSE;
	}

	//If we are in the tactical placement gui, we need this flag set so the interface is updated.
	if( gfTacticalPlacementGUIActive )
	{
		gfTacticalPlacementGUIDirty = TRUE;
		gfValidLocationsChanged = TRUE;
	}

	return;
}


void NextLoopCheckForEnoughFreeHardDriveSpace()
{
	gubCheckForFreeSpaceOnHardDriveCount = 0;
}

// Called by any game loop after all known events were handled
void HandleDefaultEvent(InputAtom *Event)
{
	const int MouseButtonEvents = LEFT_BUTTON_REPEAT|RIGHT_BUTTON_REPEAT|
		LEFT_BUTTON_DOWN|LEFT_BUTTON_UP|MIDDLE_BUTTON_UP|X1_BUTTON_UP|X2_BUTTON_UP|
		RIGHT_BUTTON_DOWN|RIGHT_BUTTON_UP|MIDDLE_BUTTON_DOWN|X1_BUTTON_DOWN|X2_BUTTON_DOWN|
		MOUSE_WHEEL_UP|MOUSE_WHEEL_DOWN;

	if (Event != NULL && Event->usEvent & MouseButtonEvents)
	{
		POINT		MousePos;
		MousePos.x = gusMouseXPos;
		MousePos.y = gusMouseYPos;
		MouseSystemHook(Event->usEvent, (UINT16)MousePos.x ,(UINT16)MousePos.y ,_LeftButtonDown, _RightButtonDown);
	}
}
