#include "TacticalActorBattleSounds.h"
#include "TacticalActorAnimationSelection.h"
#include "TacticalActorAnimationState.h"
#include "TacticalActorDamageResolution.h"
#include "TacticalActorOrientation.h"
#include "TacticalActorRouteExecution.h"
#include "TacticalActorWorldPlacement.h"
#include "TacticalActorAiBehavior.h"
#include "TacticalActorMedicalSession.h"
#include "TacticalActorMedicalServices.h"
#include "TacticalActorLongActions.h"
#include "TacticalActorMobility.h"
#include "TacticalActorEquipment.h"
#include "TacticalActorRobotics.h"
#include "connect.h"
#include "TacticalActorConditions.h"
#include "TacticalActorDisease.h"
#include "TacticalActorModifiers.h"
#include "TacticalActorPredicates.h"
#include "TacticalActorSkills.h"
#include "TacticalActorStateFlags.h"
#include "TacticalWorldAdapter.h"
#include "Grid Direction.h"
#include "Soldier Profile Constants.h"
#include "TacticalActorEmploymentTypes.h"
#include <wchar.h>
#include <cmath>
#include <cstdio>
#include <vector>
#include "DEBUG.H"
#include "jascreens.h"
#include "PATHAI.H"
#include "TacticalActor.h"
#include "Animation Control.h"
#include "Animation Data.h"
#include "Timer Control.h"
#include "mousesystem.h"
#include "Cursors.h"
#include "Handle UI.h"
#include "Isometric Utils.h"
#include "input.h"
#include "Overhead.h"
#include "Sys Globals.h"
#include "screenids.h"
#include "Interface.h"
#include "Cursor Control.h"
#include "Points.h"
#include "Interactive Tiles.h"
#include "Interface Cursors.h"
#include "opplist.h"
#include "worldman.h"
#include "Weapons.h"
#include "renderworld.h"
#include "structure.h"
#include "Interface Panels.h"
#include "Handle Items.h"
#include "UI Cursors.h"
#include "Handle UI Plan.h"
#include "message.h"
#include "Render Fun.h"
#include "Interface Items.h"
#include "Soldier Profile.h"
#include "strategicmap.h"
#include "Soldier Create.h"
#include "Soldier Add.h"
#include <NPC.h>
#include "Soldier macros.h"
#include "Soldier Functions.h"
#include "Assignments.h"
#include "Squads.h"
#include "Strategic Movement.h"
#include "strategic.h"
#include "Exit Grids.h"
#include "Structure Wrap.h"
#include "random.h"
#include "english.h"
#include "Vehicles.h"
#include "MessageBoxScreen.h"
#include "Text.h"
#include "Dialogue Control.h"
#include "GameSettings.h"
#include "GameContext.h"
#include "CampaignMercenaryPolicy.h"
#include "LOS.h"
#include "Campaign Types.h"
#include "Queen Command.h"
#include "Options Screen.h"
#include "SaveLoadGame.h"
#include "DedicatedCampaignSaveBridge.h"
#include "Spread burst.h"
#include "ai.h"
#include "Game Clock.h"
#include "Civ Quotes.h"
#include "Militia Control.h"
#include "qarray.h"
#include "environment.h"
#include "Map Information.h"
#include "DisplayCover.h"

#include "TeamTurns.h"
#include "Simulation Commands.h"
#include "TacticalEntityHost.h"
#include "SoldierRepository.h"
#include <cstdint>
#include "Map Screen Interface.h"	// added by Flugente for SquadNames
#include "Keys.h"	// added by silversurfer for door handling from the side

#include "AIInternals.h"
extern BOOLEAN gubWorldTileInLight[MAX_ALLOWED_WORLD_MAX];
extern BOOLEAN gubIsCorpseThere[MAX_ALLOWED_WORLD_MAX];
extern INT32 gubMerkCanSeeThisTile[MAX_ALLOWED_WORLD_MAX];

//////////////////////////////////////////////////////////////////////////////
// SANDRO - In this file, all APBPConstants[AP_CROUCH] and APBPConstants[AP_PRONE] were changed to GetAPsCrouch() and GetAPsProne()
//			On the bottom here, there are these functions made
//////////////////////////////////////////////////////////////////////

//extern BOOLEAN gfDisplayFullCountRingBurst;
extern BOOLEAN gfAutofireInitBulletNum;
//#define AP_TO_AIM_TILE_IF_GETTING_READY 1
#define AP_TO_AIM_TILE_IF_ALREADY_READY ( Weapon[ Item[pSoldier->inventory()[HANDPOS].usItem].ubClassIndex ].ubReadyTime ? 2 : 1 )
#define AP_TO_AIM_TILE_IF_GETTING_READY AP_TO_AIM_TILE_IF_ALREADY_READY

#define MAX_ON_DUTY_SOLDIERS 6

/////////////////////////////////////////////////////////////////////////////////////
//											UI SYSTEM DESCRIPTION
//
//	The UI system here decouples event determination from event execution. IN other words,
//	first any user input is gathered and analysed for an event to happen. Once the event is determined,
//	it is then executed. For example, if the left mouse button is used to select a guy, it does not
//	execute the code to selected the guy, rather it sets a flag to a particular event, in this case
//	the I_SELECT_MERC event is set. The code then executes this event after all input is analysed. In
//	this way, more than one input method from the user will cause the came event to occur and hence no
//	duplication of code. Also, events have cetain charactoristics. The select merc event is executed just
//	once and then returns to the previous event. Most events are set to run continuously until new
//	input changes to another event. Other events have a 'SNAP-BACK' feature which snap the mouse back to
//	it's position before the event was executed.	Another issue is UI modes. In order to filter out input
//	depending on other flags, for example we do not want to cancel the confirm when a user moves to another
//	tile unless we are in the 'confirm' mode.	This could be done by flags ( and in effect it is ) where
//	if staements are used, but here at input collection time, we can switch on our current mode to handle
//	input differently based on the mode. Doing it this way also allows us to group certain commands togther
//	like menu commands which are initialized and deleted in the same manner.
//
//	UI_EVENTS
/////////////
//
//	UI_EVENTS have flags to itendtify themselves with special charactoristics, a UI_MODE catagory which
//	signifies the UI mode this event will cause the system to move to. Also, a pointer to a handle function is
//	used to actually handle the particular event. UI_EVENTS also have a couple of param variables and a number
//	of boolean flags used during run-time to determine states of events.
//
////////////////////////////////////////////////////////////////////////////////////////////////

// LOCAL DEFINES
#define GO_MOVE_ONE				40
#define GO_MOVE_TWO				80
#define GO_MOVE_THREE			100


// CALLBACKS FOR EVENTS
UINT32 UIHandleIDoNothing( UI_EVENT *pUIEvent );
UINT32 UIHandleExit( UI_EVENT *pUIEvent );
UINT32 UIHandleNewMerc( UI_EVENT *pUIEvent );
UINT32 UIHandleNewBadMerc( UI_EVENT *pUIEvent );
UINT32 UIHandleSelectMerc( UI_EVENT *pUIEvent );
UINT32 UIHandleEnterEditMode( UI_EVENT *pUIEvent );
UINT32 UIHandleEnterPalEditMode( UI_EVENT *pUIEvent );
UINT32 UIHandleEndTurn( UI_EVENT *pUIEvent );
UINT32 UIHandleTestHit( UI_EVENT *pUIEvent );
UINT32 UIHandleIOnTerrain( UI_EVENT *pUIEvent );
UINT32 UIHandleIChangeToIdle( UI_EVENT *pUIEvent );
UINT32 UIHandleILoadLevel( UI_EVENT *pUIEvent );
UINT32 UIHandleISoldierDebug( UI_EVENT *pUIEvent );
UINT32 UIHandleILOSDebug( UI_EVENT *pUIEvent );
UINT32 UIHandleILevelNodeDebug( UI_EVENT * pUIEvent );
UINT32 UIHandleIGotoDemoMode( UI_EVENT *pUIEvent );



UINT32 UIHandleILoadFirstLevel( UI_EVENT *pUIEvent );
UINT32 UIHandleILoadSecondLevel( UI_EVENT *pUIEvent );
UINT32 UIHandleILoadThirdLevel( UI_EVENT *pUIEvent );
UINT32 UIHandleILoadFourthLevel( UI_EVENT *pUIEvent );
UINT32 UIHandleILoadFifthLevel( UI_EVENT *pUIEvent );

UINT32 UIHandleIETOnTerrain( UI_EVENT *pUIEvent );
UINT32 UIHandleIETEndTurn( UI_EVENT *pUIEvent );

UINT32 UIHandleMOnTerrain( UI_EVENT *pUIEvent );
UINT32 UIHandleMChangeToAction( UI_EVENT *pUIEvent );
UINT32 UIHandleMCycleMovement( UI_EVENT *pUIEvent );
UINT32 UIHandleMCycleMoveAll( UI_EVENT *pUIEvent );
UINT32 UIHandleMAdjustStanceMode( UI_EVENT *pUIEvent );
UINT32 UIHandleMChangeToHandMode( UI_EVENT *pUIEvent );

UINT32 UIHandlePOPUPMSG( UI_EVENT *pUIEvent );

UINT32 UIHandleAOnTerrain( UI_EVENT *pUIEvent );
UINT32 UIHandleAChangeToMove( UI_EVENT *pUIEvent );
UINT32 UIHandleAChangeToConfirmAction( UI_EVENT *pUIEvent );
UINT32 UIHandleAEndAction( UI_EVENT *pUIEvent );

UINT32 UIHandleMovementMenu( UI_EVENT *pUIEvent );
UINT32 UIHandlePositionMenu( UI_EVENT *pUIEvent );

UINT32 UIHandleCWait( UI_EVENT *pUIEvent );
UINT32 UIHandleCMoveMerc( UI_EVENT *pUIEvent );
UINT32 UIHandleCOnTerrain( UI_EVENT *pUIEvent );

UINT32 UIHandlePADJAdjustStance( UI_EVENT *pUIEvent );

UINT32 UIHandleCAOnTerrain( UI_EVENT *pUIEvent );
UINT32 UIHandleCAMercShoot( UI_EVENT *pUIEvent );
UINT32 UIHandleCAEndConfirmAction( UI_EVENT *pUIEvent );

UINT32 UIHandleHCOnTerrain( UI_EVENT *pUIEvent );
UINT32 UIHandleHCGettingItem( UI_EVENT *pUIEvent );


UINT32 UIHandleLCOnTerrain( UI_EVENT *pUIEvent );
UINT32 UIHandleLCChangeToLook( UI_EVENT *pUIEvent );
UINT32 UIHandleLCLook( UI_EVENT *pUIEvent );

UINT32 UIHandleTATalkingMenu( UI_EVENT *pUIEvent );

UINT32 UIHandleTOnTerrain( UI_EVENT *pUIEvent );
UINT32 UIHandleTChangeToTalking( UI_EVENT *pUIEvent );

UINT32 UIHandleLUIOnTerrain( UI_EVENT *pUIEvent );
UINT32 UIHandleLUIBeginLock( UI_EVENT *pUIEvent );
UINT32 UIHandleLUIEndLock( UI_EVENT *pUIEvent );

UINT32 UIHandleLAOnTerrain( UI_EVENT *pUIEvent );
UINT32 UIHandleLABeginLockOurTurn( UI_EVENT *pUIEvent );
UINT32 UIHandleLAEndLockOurTurn( UI_EVENT *pUIEvent );

UINT32 UIHandleRubberBandOnTerrain( UI_EVENT *pUIEvent );
UINT32 UIHandleJumpOverOnTerrain( UI_EVENT *pUIEvent );
UINT32 UIHandleJumpOver( UI_EVENT *pUIEvent );

UINT32 UIHandleOpenDoorMenu( UI_EVENT *pUIEvent );

UINT32 UIHandleEXExitSectorMenu( UI_EVENT *pUIEvent );

// sevenfm:
UINT32 UIHandleChangeToRadio(UI_EVENT *pUIEvent);

BOOLEAN ValidQuickExchangePosition( );


extern void DebugLevelNodePage( void );

INT16		gsTreeRevealXPos;
INT16		gsTreeRevealYPos;

// taken out of header to remove multiple symbol definitions (jonathanl)
BOOLEAN		gfUICtHBar;
// HEADROCK HAM 4: A new Struct to contain all CTH display data
CTHDISPLAY gCTHDisplay;
// HEADROCK HAM B1/2: Created an array to hold CTH of different bullets for Burst/Auto CTH Bar.
UINT8		gbCtH[ CTH_BURST_SAMPLE_CAPACITY ];
UINT8		gbCtHBurstCount;
// HEADROCK HAM B2: This value tracks whether Autofire mode is selected. This value may be redundant... not sure.
BOOLEAN		gbCtHAutoFire;
UINT16		gsTotalBulletCount;
UINT16		gsBulletCount;
BOOLEAN		gTintBulletCounts;
BOOLEAN		gfUIAutofireBulletCount;
BOOLEAN		gfUIBodyHitLocation;

BOOLEAN HandleMultiSelectionMove( INT32 sDestGridNo );
void ResetMultiSelection( );



BOOLEAN SoldierCanAffordNewStance( TacticalActor *pSoldier, UINT8 ubDesiredStance );
void SetMovementModeCursor( TacticalActor *pSoldier );
void SetConfirmMovementModeCursor( TacticalActor *pSoldier, BOOLEAN fFromMove );
void SetUIbasedOnStance( TacticalActor *pSoldier, INT8 bNewStance );
INT8 DrawUIMovementPath( TacticalActor *pSoldier, INT32 usMapPos, UINT32 uiFlags );
INT8 UIHandleInteractiveTilesAndItemsOnTerrain( TacticalActor *pSoldier, INT32 usMapPos, BOOLEAN fUseOKCursor, BOOLEAN fItemsOnlyIfOnIntTiles );

extern BOOLEAN	gfExitDebugScreen;
extern INT8		gCurDebugPage;
extern BOOLEAN	gfIgnoreOnSelectedGuy;
extern BOOLEAN	gfInOpenDoorMenu;

BOOLEAN		gfUIFullTargetFound;
UINT32		guiUIFullTargetFlags;
SoldierID	gusUIFullTargetID;
BOOLEAN		gfUISelectiveTargetFound;
UINT32		guiUISelectiveTargetFlags;
SoldierID	gusUISelectiveTargetID;

namespace
{
struct TacticalRequesterCallbackContext
{
	Ja2TacticalEntityReference requester;
	Ja2TacticalEntityReference target;
	INT32 grid = NOWHERE;
	std::uint64_t worldGeneration = 0;

	bool capture(
		TacticalEntityId selectedRequester,
		TacticalEntityId selectedTarget,
		INT32 selectedGrid) noexcept
	{
		reset();
		const TacticalWorldSession::Snapshot& world =
			CaptureJa2TacticalWorld();
		if (!world.loaded || world.worldGeneration == 0 ||
			!requester.capture(selectedRequester) ||
			!target.capture(selectedTarget) ||
			requester.identity() == target.identity())
		{
			reset();
			return false;
		}
		grid = selectedGrid;
		worldGeneration = world.worldGeneration;
		return true;
	}

	bool resolve(
		TacticalActor*& resolvedRequester,
		TacticalActor*& resolvedTarget) const noexcept
	{
		resolvedRequester = nullptr;
		resolvedTarget = nullptr;
		const TacticalWorldSession::Snapshot& world =
			CaptureJa2TacticalWorld();
		if (!world.loaded ||
			world.worldGeneration != worldGeneration)
			return false;
		resolvedRequester = requester.resolve();
		resolvedTarget = target.resolve();
		return resolvedRequester && resolvedTarget;
	}

	void reset() noexcept
	{
		requester.reset();
		target.reset();
		grid = NOWHERE;
		worldGeneration = 0;
	}
};

TacticalRequesterCallbackContext gRequesterCallbackContext;
}

INT32						gsOverItemsGridNo = NOWHERE;
INT16						gsOverItemsLevel	= 0;
BOOLEAN					gfUIInterfaceSetBusy = FALSE;
UINT32					guiUIInterfaceBusyTime = 0;

UINT32	gfTacticalForceNoCursor = FALSE;
LEVELNODE				*gpInvTileThatCausedMoveConfirm = NULL;
BOOLEAN					gfResetUIMovementOptimization = FALSE;
BOOLEAN					gfResetUIItemCursorOptimization = FALSE;
BOOLEAN					gfBeginVehicleCursor = FALSE;
INT32					gsOutOfRangeGridNo = NOWHERE;
SoldierID				gubOutOfRangeMerc = NOBODY;
BOOLEAN					gfOKForExchangeCursor = FALSE;
UINT32					guiUIInterfaceSwapCursorsTime = 0;
INT32						gsJumpOverGridNo = 0;


UI_EVENT gEvents[ NUM_UI_EVENTS ] =
{
	0,						IDLE_MODE,				UIHandleIDoNothing, FALSE, FALSE, 0, 0, 0, 0,
	0,						IDLE_MODE,				UIHandleExit, FALSE, FALSE, 0,	0, 0,	0,
	UIEVENT_SINGLEEVENT,	DONT_CHANGEMODE,		UIHandleNewMerc, FALSE, FALSE, 0, 0, 0,	0,
	UIEVENT_SINGLEEVENT,	DONT_CHANGEMODE,		UIHandleNewBadMerc, FALSE, FALSE, 0, 0, 0,	0,
	UIEVENT_SINGLEEVENT,	MOVE_MODE,				UIHandleSelectMerc, FALSE, FALSE, 0, 0, 0,	0,
	UIEVENT_SINGLEEVENT,	MOVE_MODE,				UIHandleEnterEditMode, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	MOVE_MODE,				UIHandleEnterPalEditMode, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	DONT_CHANGEMODE,		UIHandleEndTurn, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	DONT_CHANGEMODE,		UIHandleTestHit, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	MOVE_MODE,				UIHandleChangeLevel, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	IDLE_MODE,				UIHandleIOnTerrain, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	IDLE_MODE,				UIHandleIChangeToIdle, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	IDLE_MODE,				UIHandleILoadLevel, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	DONT_CHANGEMODE,		UIHandleISoldierDebug, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	DONT_CHANGEMODE,		UIHandleILOSDebug, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	DONT_CHANGEMODE,		UIHandleILevelNodeDebug, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	DONT_CHANGEMODE,		UIHandleIGotoDemoMode, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	DONT_CHANGEMODE,		UIHandleILoadFirstLevel, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	DONT_CHANGEMODE,		UIHandleILoadSecondLevel, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	DONT_CHANGEMODE,		UIHandleILoadThirdLevel, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	DONT_CHANGEMODE,		UIHandleILoadFourthLevel, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	DONT_CHANGEMODE,		UIHandleILoadFifthLevel, FALSE, FALSE, 0, 0, 0, 0,

	0,						ENEMYS_TURN_MODE,		UIHandleIETOnTerrain, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	MOVE_MODE,				UIHandleIETEndTurn, FALSE, FALSE, 0, 0, 0, 0,


	0,						MOVE_MODE,				UIHandleMOnTerrain, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	ACTION_MODE,			UIHandleMChangeToAction, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	HANDCURSOR_MODE,		UIHandleMChangeToHandMode, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	MOVE_MODE,				UIHandleMCycleMovement, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	CONFIRM_MOVE_MODE,		UIHandleMCycleMoveAll, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SNAPMOUSE,		ADJUST_STANCE_MODE,		UIHandleMAdjustStanceMode, FALSE, FALSE, 0, 0, 0, 0,
	0,						POPUP_MODE,				UIHandlePOPUPMSG, FALSE, FALSE, 0, 0, 0, 0,
	0,						ACTION_MODE,			UIHandleAOnTerrain, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	MOVE_MODE,				UIHandleAChangeToMove, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	CONFIRM_ACTION_MODE,	UIHandleAChangeToConfirmAction, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	MOVE_MODE,				UIHandleAEndAction, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SNAPMOUSE,		MENU_MODE,				UIHandleMovementMenu, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SNAPMOUSE,		MENU_MODE,				UIHandlePositionMenu, FALSE, FALSE, 0, 0, 0, 0,
	0,						CONFIRM_MOVE_MODE,		UIHandleCWait, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	MOVE_MODE,				UIHandleCMoveMerc, FALSE, FALSE, 0, 0, 0, 0,
	0,						CONFIRM_MOVE_MODE,		UIHandleCOnTerrain, FALSE, FALSE, 0, 0, 0, 0,
	0,						MOVE_MODE,				UIHandlePADJAdjustStance, FALSE, FALSE, 0, 0, 0, 0,
	0,						CONFIRM_ACTION_MODE,	UIHandleCAOnTerrain, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	ACTION_MODE,			UIHandleCAMercShoot, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	ACTION_MODE,			UIHandleCAEndConfirmAction, FALSE, FALSE, 0, 0, 0, 0,
	0,						HANDCURSOR_MODE,		UIHandleHCOnTerrain, FALSE, FALSE, 0, 0, 0, 0,
	0,						GETTINGITEM_MODE,		UIHandleHCGettingItem, FALSE, FALSE, 0, 0, 0, 0,
	0,						LOOKCURSOR_MODE,		UIHandleLCOnTerrain, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	LOOKCURSOR_MODE,		UIHandleLCChangeToLook, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	MOVE_MODE,				UIHandleLCLook, FALSE, FALSE, 0, 0, 0, 0,
	0,						TALKINGMENU_MODE,		UIHandleTATalkingMenu, FALSE, FALSE, 0, 0, 0, 0,
	0,						TALKCURSOR_MODE,		UIHandleTOnTerrain, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	TALKCURSOR_MODE,		UIHandleTChangeToTalking, FALSE, FALSE, 0, 0, 0, 0,
	0,						LOCKUI_MODE,			UIHandleLUIOnTerrain, FALSE, FALSE, 0, 0, 0, 0,
	0,						LOCKUI_MODE,			UIHandleLUIBeginLock, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	MOVE_MODE,				UIHandleLUIEndLock, FALSE, FALSE, 0, 0, 0, 0,
	0,						OPENDOOR_MENU_MODE,		UIHandleOpenDoorMenu, FALSE, FALSE, 0, 0, 0, 0,
	0,						LOCKOURTURN_UI_MODE,	UIHandleLAOnTerrain, FALSE, FALSE, 0, 0, 0, 0,
	0,						LOCKOURTURN_UI_MODE,	UIHandleLABeginLockOurTurn, FALSE, FALSE, 0, 0, 0, 0,
	UIEVENT_SINGLEEVENT,	MOVE_MODE,				UIHandleLAEndLockOurTurn, FALSE, FALSE, 0, 0, 0, 0,
	0,						EXITSECTORMENU_MODE,	UIHandleEXExitSectorMenu, FALSE, FALSE, 0, 0, 0, 0,
	0,						RUBBERBAND_MODE,		UIHandleRubberBandOnTerrain, FALSE, FALSE, 0, 0, 0, 0,
	0,						JUMPOVER_MODE,			UIHandleJumpOverOnTerrain, FALSE, FALSE, 0, 0, 0, 0,
	0,						MOVE_MODE,				UIHandleJumpOver, FALSE, FALSE, 0, 0, 0, 0,
	0,						RADIOCURSOR_MODE,		UIHandleChangeToRadio, FALSE, FALSE, 0, 0, 0, 0,
};

UI_MODE									gCurrentUIMode					= IDLE_MODE;
UI_MODE									gOldUIMode							= IDLE_MODE;
UINT32									guiCurrentEvent					= I_DO_NOTHING;
UINT32									guiOldEvent							= I_DO_NOTHING;
UINT32									guiCurrentUICursor			= NO_UICURSOR;
UINT32									guiNewUICursor					= NORMAL_SNAPUICURSOR;
UINT32									guiPendingOverrideEvent	= I_DO_NOTHING;
UINT16									gusSavedMouseX;
UINT16									gusSavedMouseY;
UIKEYBOARD_HOOK					gUIKeyboardHook			= NULL;
BOOLEAN									gUIActionModeChangeDueToMouseOver = FALSE;

BOOLEAN									gfDisplayTimerCursor = FALSE;
UINT32									guiTimerCursorID = 0;
UINT32									guiTimerLastUpdate = 0;
UINT32									guiTimerCursorDelay = 0;


CHAR16			gzLocation[ 20 ];
BOOLEAN		gfLocation = FALSE;

CHAR16			gzIntTileLocation[ 20 ];
BOOLEAN		gfUIIntTileLocation;

CHAR16			gzIntTileLocation2[ 20 ];
BOOLEAN		gfUIIntTileLocation2;

MOUSE_REGION	gDisableRegion;
BOOLEAN				gfDisableRegionActive = FALSE;

MOUSE_REGION	gUserTurnRegion;
BOOLEAN				gfUserTurnRegionActive = FALSE;


// For use with mouse button query routines
BOOLEAN	fRightButtonDown = FALSE;
BOOLEAN	fLeftButtonDown = FALSE;
BOOLEAN fIgnoreLeftUp		= FALSE;
///*** dddd
BOOLEAN	fMiddleButtonDown = FALSE;
BOOLEAN	fX1ButtonDown = FALSE;
BOOLEAN	fX2ButtonDown = FALSE;

BOOLEAN	gUITargetReady = FALSE;
BOOLEAN	gUITargetShotWaiting = FALSE;
INT32	gsUITargetShotGridNo	= NOWHERE;
BOOLEAN	gUIUseReverse					= FALSE;

SGPRect	gRubberBandRect = { 0, 0, 0, 0 };
BOOLEAN	gRubberBandActive = FALSE;
BOOLEAN	gfIgnoreOnSelectedGuy = FALSE;
BOOLEAN gfViewPortAdjustedForSouth = FALSE;


// FLAGS
// These flags are set for a single frame execution and then are reset for the next iteration.
BOOLEAN		gfUIDisplayActionPoints			= FALSE;
BOOLEAN		gfUIDisplayActionPointsInvalid	= FALSE;
BOOLEAN		gfUIDisplayActionPointsBlack		= FALSE;
BOOLEAN		gfUIDisplayActionPointsCenter	= FALSE;

INT16		gUIDisplayActionPointsOffY		= 0;
INT16		gUIDisplayActionPointsOffX		= 0;
BOOLEAN		gfUIDoNotHighlightSelMerc		= FALSE;
BOOLEAN		gfUIHandleSelection				= FALSE;
BOOLEAN		gfUIHandleSelectionAboveGuy		= FALSE;
BOOLEAN		gfUIInDeadlock					= FALSE;
BOOLEAN		gfUIHandleShowMoveGrid			= FALSE;
INT32		gsUIHandleShowMoveGridLocation  = NOWHERE ;
BOOLEAN		gfUIOverItemPool					= FALSE;
INT32		gfUIOverItemPoolGridNo			= 0;
INT16		gsCurrentActionPoints			= 1;
BOOLEAN		gfUIHandlePhysicsTrajectory		= FALSE;
BOOLEAN		gfUIMouseOnValidCatcher			= FALSE;
SoldierID	gubUIValidCatcherID				= NOBODY;



BOOLEAN		gfUIConfirmExitArrows			= FALSE;

BOOLEAN		gfUIShowCurIntTile				= FALSE;

BOOLEAN		gfUIWaitingForUserSpeechAdvance	= FALSE;		// Waiting for key input/mouse click to advance speech
BOOLEAN		gfUIKeyCheatModeOn				= FALSE;		// Sets cool cheat keys on
BOOLEAN		gfUIAllMoveOn					= FALSE;		// Sets to all move
BOOLEAN		gfUICanBeginAllMoveCycle			= FALSE;		// GEts set so we know that the next right-click is a move-call inc\stead of a movement cycle through

INT32		gsSelectedGridNo					= 0;
INT16		gsSelectedLevel					= I_GROUND_LEVEL;
SoldierID	gsSelectedGuy					= NOBODY;

BOOLEAN		gfUIDisplayDamage				= FALSE;
INT8			gbDamage							= 0;
INT32		gsDamageGridNo					= 0;

BOOLEAN		gfUIRefreshArrows				= FALSE;


// Thse flags are not re-set after each frame
BOOLEAN		gfPlotNewMovement				= FALSE;
BOOLEAN		gfPlotNewMovementNOCOST			= FALSE;
UINT32		guiShowUPDownArrows				= ARROWS_HIDE_UP | ARROWS_HIDE_DOWN;
INT8			gbAdjustStanceDiff				= 0;
INT8			gbClimbID						= 0;

BOOLEAN		gfUIShowExitEast					= FALSE;
BOOLEAN		gfUIShowExitWest					= FALSE;
BOOLEAN		gfUIShowExitNorth				= FALSE;
BOOLEAN		gfUIShowExitSouth				= FALSE;
BOOLEAN		gfUIShowExitExitGrid				= FALSE;

BOOLEAN		gfUINewStateForIntTile			= FALSE;

BOOLEAN		gfUIForceReExamineCursorData		= FALSE;

void SetUIMouseCursor( );
void ClearEvent( UI_EVENT *pUIEvent );
UINT8 GetAdjustedAnimHeight( UINT8 ubAnimHeight, INT8 bChange );


//-------------------------Legion 2 okno-----------------------------------------------------------
void GetMercOknoDirection( SoldierID ubSoldierID, BOOLEAN *pfGoDown, BOOLEAN *pfGoUp )
{
	INT8							bNewDirection;
	TacticalActor				*pSoldier;

	*pfGoDown = FALSE;
	*pfGoUp   = FALSE;
	
	if ( !GetSoldier( &pSoldier, ubSoldierID ) )
	{
		return;
	}

	if ( pSoldier->position().level() == 0 && ( pSoldier->position().direction() == NORTH || pSoldier->position().direction() == EAST || pSoldier->position().direction() == SOUTH || pSoldier->position().direction() == WEST ))
	{
		if ( FindHeigherLevelOkno( pSoldier, pSoldier->position().gridNo(), pSoldier->position().direction(), &bNewDirection ) )
		{
			*pfGoUp = TRUE;
		}
	}
}
//----------------------------------------------------------------------------------


void PreventFromTheFreezingBug(TacticalActor* pSoldier)
{
	gfUIInterfaceSetBusy = FALSE;
	UnSetUIBusy( pSoldier->identity().id() );
	// ResetJa2TacticalCombatActions(); // Disabled: UI recovery must not discard live combat work.
	guiPendingOverrideEvent = LU_ENDUILOCK;
	UIHandleLUIEndLock( NULL );
}

INT32 gOldMapSpot = NOWHERE;
INT32 gOldMapTime = 0;

// MAIN TACTICAL UI HANDLER
UINT32	HandleTacticalUI( void )
{
	UINT32 ReturnVal	= GAME_SCREEN;
	UINT32 uiNewEvent;
	INT32 usMapPos;
	LEVELNODE					*pIntTile;
	static LEVELNODE *pOldIntTile = NULL;

	// RESET FLAGS
	gfUIDisplayActionPoints			= FALSE;
	gfUIDisplayActionPointsInvalid	= FALSE;
	gfUIDisplayActionPointsBlack		= FALSE;
	gfUIDisplayActionPointsCenter	= FALSE;
	gfUIDoNotHighlightSelMerc		= FALSE;
	gfUIHandleSelection				= NO_GUY_SELECTION;
	gfUIHandleSelectionAboveGuy		= FALSE;
	gfUIDisplayDamage				= FALSE;
	guiShowUPDownArrows				= ARROWS_HIDE_UP | ARROWS_HIDE_DOWN;
	gfUIBodyHitLocation				= FALSE;
	gfUIIntTileLocation				= FALSE;
	gfUIIntTileLocation2			= FALSE;
	//gfUIForceReExamineCursorData	= FALSE;
	gfUINewStateForIntTile			= FALSE;
	gfUIShowExitExitGrid			= FALSE;
	gfUIOverItemPool				= FALSE;
	gfUIHandlePhysicsTrajectory		= FALSE;
	gfUIMouseOnValidCatcher			= FALSE;
	gfIgnoreOnSelectedGuy			= FALSE;
	gTintBulletCounts				= FALSE;
	gfUIAutofireBulletCount			= FALSE;
	gfUICtHBar						= FALSE;
	// HEADROCK HAM B2: tells the cursor-drawing function to draw two CTH bars (for autofire).
	gbCtHAutoFire					= FALSE;

	// Set old event value
	guiOldEvent							= uiNewEvent = guiCurrentEvent;

	if ( gfUIInterfaceSetBusy )
	{
		if ( ( GetJA2Clock( ) - guiUIInterfaceBusyTime ) > 25000 )
		{
			gfUIInterfaceSetBusy = FALSE;

			//UNLOCK UI
			UnSetUIBusy( gusSelectedSoldier );

			// Decrease global busy	counter...
			ResetJa2TacticalCombatActions();
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("Setting attack busy count to 0 due to ending AI lock" ) );

			guiPendingOverrideEvent = LU_ENDUILOCK;
			UIHandleLUIEndLock( NULL );
		}
	}

	if ( !GetGameContext().settings().fOptions[TOPTION_DISABLE_CURSOR_SWAP] )
	{
		if ( ( GetJA2Clock( ) - guiUIInterfaceSwapCursorsTime ) > 1000 )
		{
			gfOKForExchangeCursor = !gfOKForExchangeCursor;
			guiUIInterfaceSwapCursorsTime = GetJA2Clock( );
		}
	}

	// OK, do a check for on an int tile...
	pIntTile = GetCurInteractiveTile( );

	if ( pIntTile != pOldIntTile )
	{
		gfUINewStateForIntTile = TRUE;

		pOldIntTile = pIntTile;
	}

	if ( guiPendingOverrideEvent == I_DO_NOTHING )
	{
		// When we are here, guiCurrentEvent is set to the last event
		// Within the input gathering phase, it may change

		// GATHER INPUT
		// Any new event will overwrite previous events. Therefore,
		// PRIOTITIES GO LIKE THIS:
		//						Mouse Movement
		//						Keyboard Polling
		//						Mouse Buttons
		//						Keyboard Queued Events ( will override always )

		// SWITCH ON INPUT GATHERING, DEPENDING ON MODE
		// IF WE ARE NOT IN COMBAT OR IN REALTIME COMBAT
		if ( ( gTacticalStatus.uiFlags & REALTIME ) || !( IsJa2TacticalCombatActive() ) )
		{
			// FROM MOUSE POSITION
			GetRTMousePositionInput( &uiNewEvent );
			// FROM KEYBOARD POLLING
			GetPolledKeyboardInput( &uiNewEvent );
			// FROM MOUSE CLICKS
			GetRTMouseButtonInput( &uiNewEvent );
			// FROM KEYBOARD
			GetKeyboardInput( &uiNewEvent );
		}
		else
		{
			// FROM MOUSE POSITION
			GetTBMousePositionInput( &uiNewEvent );
			// FROM KEYBOARD POLLING
			GetPolledKeyboardInput( &uiNewEvent );
			// FROM MOUSE CLICKS
			GetTBMouseButtonInput( &uiNewEvent );
			// FROM KEYBOARD
			GetKeyboardInput( &uiNewEvent );
		}
	}
	else
	{
		uiNewEvent = 	guiPendingOverrideEvent;
		guiPendingOverrideEvent = I_DO_NOTHING;
	}

	DisplayCover();

	if ( HandleItemPickupMenu( ) )
	{
		uiNewEvent = A_CHANGE_TO_MOVE;
	}

	// Set Current event to new one!
	guiCurrentEvent = uiNewEvent;

	//ATE: New! Get flags for over soldier or not...
	gfUIFullTargetFound				= FALSE;
	gfUISelectiveTargetFound		= FALSE;

	if ( GetMouseMapPos( &usMapPos ) )
	{
		// sevenfm: update trees
		if (usMapPos != gOldMapSpot)
		{
			gOldMapSpot = usMapPos;
			gOldMapTime = GetJA2Clock();
		}
		else if (GetJA2Clock() - gOldMapTime > 100 && gOldMapTime > 0)
		{
			gOldMapTime = 0;
			UpdateTreeVisibility();
		}

		// Look for soldier full
		if (FindSoldier(usMapPos, &gusUIFullTargetID, &guiUIFullTargetFlags, (FINDSOLDIERSAMELEVEL(gsInterfaceLevel))))
		{
			gfUIFullTargetFound = TRUE;
		}

		// Look for soldier selective
		if (FindSoldier(usMapPos, &gusUISelectiveTargetID, &guiUISelectiveTargetFlags, FINDSOLDIERSELECTIVESAMELEVEL(gsInterfaceLevel)))
		{
			gfUISelectiveTargetFound = TRUE;
		}
	}

	// Check if current event has changed and clear event if so, to prepare it for execution
	// Clearing it does things like set first time flag, param variables, etc
	if ( uiNewEvent != guiOldEvent )
	{
		// Snap mouse back if it's that type
		if ( gEvents[ guiOldEvent ].uiFlags & UIEVENT_SNAPMOUSE )
		{
			SimulateMouseMovement( (UINT32)gusSavedMouseX, (UINT32)gusSavedMouseY );
		}

		ClearEvent( &gEvents[ uiNewEvent ] );
	}

	// Restore not scrolling from stance adjust....
	if ( gOldUIMode == ADJUST_STANCE_MODE )
	{
		gfIgnoreScrolling = FALSE;
	}

	// IF this event is of type snap mouse, save position
	if ( gEvents[ uiNewEvent ].uiFlags & UIEVENT_SNAPMOUSE && gEvents[ uiNewEvent ].fFirstTime )
	{
		// Save mouse position
		gusSavedMouseX = gusMouseXPos;
		gusSavedMouseY = gusMouseYPos;
	}

	// HANDLE UI EVENT
	ReturnVal = gEvents[ uiNewEvent ].HandleEvent( &( gEvents[ uiNewEvent ] ) );

	if ( gfInOpenDoorMenu )
	{
		return( ReturnVal );
	}

	// Set first time flag to false, now that it has been executed
	gEvents[ uiNewEvent ].fFirstTime = FALSE;

	// Check if UI mode has changed from previous event
	if ( gEvents[ uiNewEvent ].ChangeToUIMode != gCurrentUIMode && ( gEvents[ uiNewEvent ].ChangeToUIMode != DONT_CHANGEMODE ) )
	{
		gEvents[ uiNewEvent ].uiMenuPreviousMode = gCurrentUIMode;

		gOldUIMode = gCurrentUIMode;

		gCurrentUIMode = gEvents[ uiNewEvent ].ChangeToUIMode;
		if (gOldUIMode == RADIOCURSOR_MODE &&
			gCurrentUIMode != RADIOCURSOR_MODE)
		{
			ClearMilitiaControlTarget();
		}

		// CHANGE MODE - DO SPECIAL THINGS IF WE ENTER THIS MODE
		switch( gCurrentUIMode )
		{
		case ACTION_MODE:
			ErasePath( TRUE );
			break;
		}
	}

	// Check if menu event is done and if so set to previous mode
	// This is needed to hook into the interface stuff which sets the fDoneMenu flag
	if ( gEvents[ uiNewEvent ].fDoneMenu == TRUE	)
	{
		if ( gCurrentUIMode == MENU_MODE || gCurrentUIMode == POPUP_MODE || gCurrentUIMode == LOOKCURSOR_MODE )
		{
			gCurrentUIMode = (UI_MODE) gEvents[ uiNewEvent ].uiMenuPreviousMode;
		}
	}
	// Check to return to previous mode
	// If the event is a single event, return to previous
	if ( gEvents[ uiNewEvent ].uiFlags & UIEVENT_SINGLEEVENT )
	{
		// ATE: OK - don't revert to single event if our mouse is not
		// in viewport - rather use m_on_t event
		if ( ( gViewportRegion.uiFlags & MSYS_MOUSE_IN_AREA )	)
		{
			guiCurrentEvent = guiOldEvent;
		}
		else
		{
			// ATE: Check first that some modes are met....
			if (gCurrentUIMode != HANDCURSOR_MODE && gCurrentUIMode != LOOKCURSOR_MODE && gCurrentUIMode != TALKCURSOR_MODE && gCurrentUIMode != RADIOCURSOR_MODE)
			{
				guiCurrentEvent = M_ON_TERRAIN;
			}
		}
	}

	// Donot display APs if not in combat
	if ( !(IsJa2TacticalCombatActive() ) || (gTacticalStatus.uiFlags & REALTIME ) )
	{
		gfUIDisplayActionPoints = FALSE;
	}

	// Will set the cursor but only if different
	SetUIMouseCursor( );

	// ATE: Check to reset selected guys....
	if ( gTacticalStatus.fAtLeastOneGuyOnMultiSelect )
	{
		// If not in MOVE_MODE, CONFIRM_MOVE_MODE, RUBBERBAND_MODE, stop....
		if ( gCurrentUIMode != MOVE_MODE && gCurrentUIMode != CONFIRM_MOVE_MODE && gCurrentUIMode != RUBBERBAND_MODE && gCurrentUIMode != ADJUST_STANCE_MODE && gCurrentUIMode != TALKCURSOR_MODE && gCurrentUIMode != LOOKCURSOR_MODE )
		{
			ResetMultiSelection( );
		}
	}

	return( ReturnVal );
}

bool bHideTopMessage = false;
extern INT32 HEIGHT_PROGRESSBAR;

void SetUIMouseCursor( )
{
	UINT32 uiCursorFlags;
	UINT32 uiTraverseTimeInMinutes;
	BOOLEAN	fForceUpdateNewCursor = FALSE;
	BOOLEAN	fUpdateNewCursor = TRUE;
	static INT32 sOldExitGridNo = NOWHERE;
	static BOOLEAN	fOkForExit = FALSE;
	INT32 usGridNo;

	// sevenfm: hide top bar
	if (gusMouseYPos <= HEIGHT_PROGRESSBAR &&
		GetMouseMapPos(&usGridNo) &&
		!TileIsOutOfBounds(usGridNo) &&
		NorthSpot(usGridNo, gsInterfaceLevel) &&
		!bHideTopMessage &&
		gTacticalStatus.combatUI.fInTopMessage)
	{
		bHideTopMessage = true;
		EndTopMessage();
	}

	// sevenfm: reveal top bar
	if (gusMouseYPos > HEIGHT_PROGRESSBAR &&
		!gfUIFullTargetFound &&
		bHideTopMessage)
	{
		gTacticalStatus.combatUI.fInTopMessage = TRUE;
		bHideTopMessage = false;
	}

	// Check if we moved from confirm mode on exit arrows
	// If not in move mode, return!
	if ( gCurrentUIMode == MOVE_MODE )
	{
		if ( gfUIConfirmExitArrows )
		{
			GetCursorMovementFlags( &uiCursorFlags );

			if ( uiCursorFlags & MOUSE_MOVING )
			{
				gfUIConfirmExitArrows = FALSE;
			}
		}

		if ( gfUIShowExitEast )
		{
			gfUIDisplayActionPoints = FALSE;
			ErasePath( TRUE );

			if ( OKForSectorExit( EAST_STRATEGIC_MOVE, 0, &uiTraverseTimeInMinutes ) )
			{
				if ( gfUIConfirmExitArrows )
				{
					guiNewUICursor = CONFIRM_EXIT_EAST_UICURSOR;
				}
				else
				{
					guiNewUICursor = EXIT_EAST_UICURSOR;
				}
			}
			else
			{
				guiNewUICursor = NOEXIT_EAST_UICURSOR;
			}

			if ( gusMouseXPos < SCREEN_WIDTH - 5 )
			{
				gfUIShowExitEast = FALSE;
			}
		}

		if ( gfUIShowExitWest )
		{
			gfUIDisplayActionPoints = FALSE;
			ErasePath( TRUE );

			if ( OKForSectorExit( WEST_STRATEGIC_MOVE, 0, &uiTraverseTimeInMinutes ) )
			{
				if ( gfUIConfirmExitArrows )
				{
					guiNewUICursor = CONFIRM_EXIT_WEST_UICURSOR;
				}
				else
				{
					guiNewUICursor = EXIT_WEST_UICURSOR;
				}
			}
			else
			{
				guiNewUICursor = NOEXIT_WEST_UICURSOR;
			}

			if ( gusMouseXPos > 5 )
			{
				gfUIShowExitWest = FALSE;
			}
		}

		if ( gfUIShowExitNorth )
		{
			gfUIDisplayActionPoints = FALSE;
			ErasePath( TRUE );

			if ( OKForSectorExit( NORTH_STRATEGIC_MOVE, 0, &uiTraverseTimeInMinutes ) )
			{
				if ( gfUIConfirmExitArrows )
				{
					guiNewUICursor = CONFIRM_EXIT_NORTH_UICURSOR;
				}
				else
				{
					guiNewUICursor = EXIT_NORTH_UICURSOR;
				}
			}
			else
			{
				guiNewUICursor = NOEXIT_NORTH_UICURSOR;
			}

			if ( gusMouseYPos > 5 )
			{
				gfUIShowExitNorth = FALSE;
			}
		}

		if ( gfUIShowExitSouth )
		{
			gfUIDisplayActionPoints = FALSE;
			ErasePath( TRUE );

			if ( OKForSectorExit( SOUTH_STRATEGIC_MOVE, 0, &uiTraverseTimeInMinutes ) )
			{
				if ( gfUIConfirmExitArrows )
				{
					guiNewUICursor = CONFIRM_EXIT_SOUTH_UICURSOR;
				}
				else
				{
					guiNewUICursor = EXIT_SOUTH_UICURSOR;
				}
			}
			else
			{
				guiNewUICursor = NOEXIT_SOUTH_UICURSOR;
			}

			if ( gusMouseYPos < SCREEN_HEIGHT - 2 )
			{
				gfUIShowExitSouth = FALSE;

				// Define region for viewport
				MSYS_RemoveRegion( &gViewportRegion );

				MSYS_DefineRegion( &gViewportRegion, 0, 0 ,gsVIEWPORT_END_X, gsVIEWPORT_WINDOW_END_Y, MSYS_PRIORITY_NORMAL,
					VIDEO_NO_CURSOR, MSYS_NO_CALLBACK, MSYS_NO_CALLBACK );
				
				// Adjust where we blit our cursor!
				gsGlobalCursorYOffset = 0;
				SetCurrentCursorFromDatabase( CURSOR_NORMAL );
			}
			else
			{
				if ( gfScrollPending || gfScrollInertia )
				{

				}
				else
				{
					// Adjust viewport to edge of screen!
					// Define region for viewport
					MSYS_RemoveRegion( &gViewportRegion );
					MSYS_DefineRegion( &gViewportRegion, 0, 0 ,gsVIEWPORT_END_X, SCREEN_HEIGHT, MSYS_PRIORITY_NORMAL,
						VIDEO_NO_CURSOR, MSYS_NO_CALLBACK, MSYS_NO_CALLBACK );

					gsGlobalCursorYOffset = ( SCREEN_HEIGHT - gsVIEWPORT_WINDOW_END_Y );
					SetCurrentCursorFromDatabase( gUICursors[ guiNewUICursor ].usFreeCursorName );

					gfViewPortAdjustedForSouth = TRUE;
				}
			}
		}
		else
		{
			if ( gfViewPortAdjustedForSouth )
			{
				// Define region for viewport
				MSYS_RemoveRegion( &gViewportRegion );

				MSYS_DefineRegion( &gViewportRegion, 0, 0 ,gsVIEWPORT_END_X, gsVIEWPORT_WINDOW_END_Y, MSYS_PRIORITY_NORMAL,
					VIDEO_NO_CURSOR, MSYS_NO_CALLBACK, MSYS_NO_CALLBACK );

				// Adjust where we blit our cursor!
				gsGlobalCursorYOffset = 0;
				SetCurrentCursorFromDatabase( CURSOR_NORMAL );

				gfViewPortAdjustedForSouth = FALSE;
			}
		}

		if ( gfUIShowExitExitGrid )
		{
			INT32 usMapPos;
			//DBrot: More Rooms
			//UINT8	ubRoomNum;
			UINT16 usRoomNum;

			gfUIDisplayActionPoints = FALSE;
			ErasePath( TRUE );

			if( GetMouseMapPos( &usMapPos) )
			{
				TacticalActor* selectedSoldier =
					GetJa2SoldierRepository().resolve(
						gusSelectedSoldier.i);
				if ( selectedSoldier &&
					selectedSoldier->position().level() == 0 )
				{
					// ATE: Is this place revealed?
					if ( !InARoom( usMapPos, &usRoomNum ) || ( InARoom( usMapPos, &usRoomNum ) && gpWorldLevelData[ usMapPos ].uiFlags & MAPELEMENT_REVEALED ) )
					{
						if ( sOldExitGridNo != usMapPos )
						{
							fOkForExit		 = OKForSectorExit( (INT8)-1, usMapPos, &uiTraverseTimeInMinutes );
							sOldExitGridNo = usMapPos;
						}

						if ( fOkForExit )
						{
							if ( gGameExternalOptions.fGridExitInTurnBased || ( gTacticalStatus.uiFlags & REALTIME ) || !( IsJa2TacticalCombatActive() ) )
							{
								if ( gfUIConfirmExitArrows )
								{
									guiNewUICursor = CONFIRM_EXIT_GRID_UICURSOR;
								}
								else
								{
									guiNewUICursor = EXIT_GRID_UICURSOR;
								}
							}
							else
							{
								guiNewUICursor = NOEXIT_GRID_UICURSOR;
							}
						}
						else
						{
							guiNewUICursor = NOEXIT_GRID_UICURSOR;
						}
					}
				}
			}
		}
		else
		{
			sOldExitGridNo = NOWHERE;
		}
	}
	else
	{
		gsGlobalCursorYOffset = 0;
	}

	if ( gfDisplayTimerCursor )
	{
		SetUICursor( guiTimerCursorID );

		fUpdateNewCursor = FALSE;

		if ( ( GetJA2Clock( ) - guiTimerLastUpdate ) > guiTimerCursorDelay )
		{
			gfDisplayTimerCursor = FALSE;

			// OK, timer may be different, update...
			fForceUpdateNewCursor = TRUE;
			fUpdateNewCursor = TRUE;
		}
	}

	if ( fUpdateNewCursor )
	{
		if ( !gfTacticalForceNoCursor )
		{
			if ( guiNewUICursor != guiCurrentUICursor || fForceUpdateNewCursor )
			{
				SetUICursor( guiNewUICursor );

				guiCurrentUICursor = guiNewUICursor;
			}
		}
	}
}

void SetUIKeyboardHook( UIKEYBOARD_HOOK KeyboardHookFnc )
{
	gUIKeyboardHook = KeyboardHookFnc;
}


void ClearEvent( UI_EVENT *pUIEvent )
{
	memset( pUIEvent->uiParams, 0, sizeof( pUIEvent->uiParams ) );
	pUIEvent->fDoneMenu					= FALSE;
	pUIEvent->fFirstTime					= TRUE;
	pUIEvent->uiMenuPreviousMode = 0;
}

void EndMenuEvent( UINT32	uiEvent )
{
	gEvents[ uiEvent ].fDoneMenu = TRUE;
}

// HANDLER FUCNTIONS

UINT32 UIHandleIDoNothing( UI_EVENT *pUIEvent )
{
	guiNewUICursor = NORMAL_SNAPUICURSOR;

	return( GAME_SCREEN );
}

UINT32 UIHandleExit( UI_EVENT *pUIEvent )
{
	gfProgramIsRunning = FALSE;
	return( GAME_SCREEN );
}

UINT32 UIHandleNewMerc( UI_EVENT *pUIEvent )
{
	static UINT8				ubTemp = 3;
	INT32							usMapPos;
	static INT32		iSoldierCount=0;
	MERC_HIRE_STRUCT HireMercStruct;
	INT8		bReturnCode;
	TacticalActor *pSoldier;

	// Get Grid Corrdinates of mouse
	if( GetMouseMapPos( &usMapPos) )
	{
		ubTemp+= 2;

		memset( &HireMercStruct, 0, sizeof(MERC_HIRE_STRUCT));

		HireMercStruct.ubProfileID = ubTemp;

		//DEF: temp
		HireMercStruct.sSectorX = gWorldSectorX;
		HireMercStruct.sSectorY = gWorldSectorY;
		HireMercStruct.bSectorZ = gbWorldSectorZ;
		HireMercStruct.ubInsertionCode	= INSERTION_CODE_GRIDNO;
		HireMercStruct.usInsertionData	= usMapPos;
		HireMercStruct.fCopyProfileItemsOver = TRUE;
		HireMercStruct.iTotalContractLength = 7;

		//specify when the merc should arrive
		HireMercStruct.uiTimeTillMercArrives = 0;

		//if we succesfully hired the merc
		bReturnCode = HireMerc( &HireMercStruct );

		if( bReturnCode == MERC_HIRE_FAILED )
		{
			ScreenMsg( FONT_ORANGE, MSG_BETAVERSION, L"Merc hire failed:	Either already hired or dislikes you." );
		}
		// WDS - make number of mercenaries, etc. be configurable
		else if( bReturnCode == MERC_HIRE_OVER_PLAYER_LIMIT )
		{
			ScreenMsg( FONT_ORANGE, MSG_BETAVERSION, L"Can't hire that many mercs." );
		}
		else
		{
			// Get soldier from profile
			pSoldier = FindSoldierByProfileID( ubTemp, FALSE );

			MercArrivesCallback( pSoldier->identity().id() );
			SelectSoldier( pSoldier->identity().id(), FALSE, TRUE );
		}

	}
	return( GAME_SCREEN );
}

UINT32 UIHandleNewBadMerc( UI_EVENT *pUIEvent )
{
	TacticalActor *pSoldier;
	INT32 usMapPos;
	UINT16 usRandom;

	//Get map postion and place the enemy there.
	if( GetMouseMapPos( &usMapPos) )
	{
		// Are we an OK dest?
		if ( !IsLocationSittable( usMapPos, 0 ) )
		{
			return( GAME_SCREEN );
		}
		
		usRandom = 1;// (UINT16)Random( 6 );
		switch (usRandom)
		{
		case 0: pSoldier = TacticalCreateAdministrator(); break;
		case 1: pSoldier = TacticalCreateArmyTroop(); break;
		case 2: pSoldier = TacticalCreateEliteEnemy(); break;
		case 3: pSoldier = TacticalCreateEnemyTank(); break;
		case 4: pSoldier = TacticalCreateEnemyJeep(); break;
		case 5: pSoldier = TacticalCreateEnemyRobot(); break;
		}

		//Add soldier strategic info, so it doesn't break the counters!
		if( pSoldier )
		{
			if( !gbWorldSectorZ )
			{
				SECTORINFO *pSector = &SectorInfo[ SECTOR( gWorldSectorX, gWorldSectorY ) ];
				switch( pSoldier->roster().soldierClass() )
				{
					case SOLDIER_CLASS_ADMINISTRATOR:			pSector->ubNumAdmins++; pSector->ubAdminsInBattle++; break;
					case SOLDIER_CLASS_ARMY:					pSector->ubNumTroops++; pSector->ubTroopsInBattle++; break;
					case SOLDIER_CLASS_ELITE:					pSector->ubNumElites++; pSector->ubElitesInBattle++; break;
					case SOLDIER_CLASS_ROBOT:					pSector->ubNumRobots++; pSector->ubRobotsInBattle++; break;
					case SOLDIER_CLASS_TANK:					pSector->ubNumTanks++;	pSector->ubTanksInBattle++;  break;
					case SOLDIER_CLASS_JEEP:					pSector->ubNumJeeps++;	pSector->ubJeepsInBattle++; break;
				}
			}
			else
			{
				UNDERGROUND_SECTORINFO *pSector = FindUnderGroundSector( gWorldSectorX, gWorldSectorY, gbWorldSectorZ );
				if( pSector )
				{
					switch( pSoldier->roster().soldierClass() )
					{
						case SOLDIER_CLASS_ADMINISTRATOR:			pSector->ubNumAdmins++; pSector->ubAdminsInBattle++; break;
						case SOLDIER_CLASS_ARMY:					pSector->ubNumTroops++; pSector->ubTroopsInBattle++; break;
						case SOLDIER_CLASS_ELITE:					pSector->ubNumElites++; pSector->ubElitesInBattle++; break;
						case SOLDIER_CLASS_ROBOT:					pSector->ubNumRobots++; pSector->ubRobotsInBattle++; break;
						case SOLDIER_CLASS_TANK:					pSector->ubNumTanks++;	pSector->ubTanksInBattle++; break;
						case SOLDIER_CLASS_JEEP:					pSector->ubNumJeeps++;	pSector->ubJeepsInBattle++; break;
					}
				}
			}

			// sevenfm
			if(IS_MERC_BODY_TYPE(pSoldier))
			{
				if (gsInterfaceLevel)
					(void)TacticalActorWorldPlacement::setHeight(*pSoldier,WALL_HEIGHT);
				else
					(void)TacticalActorWorldPlacement::setHeight(*pSoldier,0);
			}			

			pSoldier->deployment().strategicInsertionCode() = INSERTION_CODE_GRIDNO;
			pSoldier->deployment().strategicInsertionData() = usMapPos;
			UpdateMercInSector( pSoldier, gWorldSectorX, gWorldSectorY, gbWorldSectorZ );
			AllTeamsLookForAll( NO_INTERRUPTS );
		}
	}

	return( GAME_SCREEN );
}

/*void TankBattlefun()
{
	int teamsize = 1;

	for ( int i = 0; i < teamsize; ++i)
	{
		{
			TacticalActor *pSoldier = TacticalCreateTankFuntime(ENEMY_TEAM);

			if( pSoldier )
			{
				if( !gbWorldSectorZ )
				{
					SECTORINFO *pSector = &SectorInfo[ SECTOR( gWorldSectorX, gWorldSectorY ) ];
					switch( pSoldier->roster().soldierClass() )
					{
					case SOLDIER_CLASS_ADMINISTRATOR:	pSector->ubNumAdmins++; pSector->ubAdminsInBattle++; break;
					case SOLDIER_CLASS_ARMY:					pSector->ubNumTroops++; pSector->ubTroopsInBattle++; break;
					case SOLDIER_CLASS_ELITE:					pSector->ubNumElites++; pSector->ubElitesInBattle++; break;
					}
				}
				else
				{
					UNDERGROUND_SECTORINFO *pSector = FindUnderGroundSector( gWorldSectorX, gWorldSectorY, gbWorldSectorZ );
					if( pSector )
					{
						switch( pSoldier->roster().soldierClass() )
						{
							case SOLDIER_CLASS_ADMINISTRATOR:			pSector->ubNumAdmins++; pSector->ubAdminsInBattle++; break;
							case SOLDIER_CLASS_ARMY:					pSector->ubNumTroops++; pSector->ubTroopsInBattle++; break;
							case SOLDIER_CLASS_ELITE:					pSector->ubNumElites++; pSector->ubElitesInBattle++; break;
						}
					}
				}

				pSoldier->deployment().strategicInsertionCode() = INSERTION_CODE_NORTH;
				//pSoldier->deployment().strategicInsertionData() = gMapInformation.sSouthGridNo;
				UpdateMercInSector( pSoldier, gWorldSectorX, gWorldSectorY, gbWorldSectorZ );
				AllTeamsLookForAll( NO_INTERRUPTS );
			}
		}

		{
			TacticalActor *pSoldier = TacticalCreateTankFuntime(MILITIA_TEAM);

			if( pSoldier )
			{
				pSoldier->roster().soldierClass() = SOLDIER_CLASS_ELITE_MILITIA;
				
				if( !gbWorldSectorZ )
				{
					SECTORINFO *pSector = &SectorInfo[ SECTOR( gWorldSectorX, gWorldSectorY ) ];
					pSector->ubNumberOfCivsAtLevel[ELITE_MILITIA]++;
				}
				

				pSoldier->deployment().strategicInsertionCode() = INSERTION_CODE_SOUTH;
				//pSoldier->deployment().strategicInsertionData() = gMapInformation.sSouthGridNo;
				UpdateMercInSector( pSoldier, gWorldSectorX, gWorldSectorY, gbWorldSectorZ );
				AllTeamsLookForAll( NO_INTERRUPTS );
			}
		}
	}
}*/


UINT32 UIHandleEnterEditMode( UI_EVENT *pUIEvent )
{
	return( EDIT_SCREEN );
}

UINT32 UIHandleEnterPalEditMode( UI_EVENT *pUIEvent )
{
	return( PALEDIT_SCREEN );
}


UINT32 UIHandleEndTurn( UI_EVENT *pUIEvent )
{
	CHAR16	zString[128]; 
	bool completedTurnTransition = false;

	// CANCEL FROM PLANNING MODE!
	if ( InUIPlanMode( ) )
	{
		EndUIPlan( );
	}

	// ATE: If we have an item pointer end it!
	CancelItemPointer( );
	
	if ( CheckForEndOfCombatMode( FALSE ) )
	{
		completedTurnTransition = true;
	}
	else
	{
		// WANNE: Changed the auto save depending from AutoSave.pls
		// to an option setting.
		// So no more need to have a file AutoSave.pls in you ja2 root directory
		//if( FileExists( "..\\AutoSave.pls" ) && CanGameBeSaved() )
		if (!IsDedicatedCampaignPersistenceRequested() &&
			GetGameContext().settings().fOptions[TOPTION_USE_AUTO_SAVE] == TRUE &&
			CanGameBeSaved() )
		{
			SetOptionsPreviousScreen(GetCurrentScreen());

			//increment end turn number
			++guiLastSaveGameNum;
			if( guiLastSaveGameNum == 2 )
				guiLastSaveGameNum = 0;
			
			swprintf( zString, L"%s%d",pMessageStrings[ MSG_SAVE_END_TURN_SAVE_TEXT ], guiLastSaveGameNum + 1);
			SaveGame(SAVE__END_TURN_NUM, zString ); 
		}

		////ddd enemy turn optimization
		if (GetGameContext().settings().fOptions[TOPTION_ALT_PATHFINDING])
		{
			if ( IsJa2TacticalTurnBasedCombat() )
			{
				// Clear only the live map (WORLD_MAX), not the MAX_ALLOWED_WORLD_MAX (4M) array
				// ceiling -- this cleared 24MB every turn-end where ~0.9MB is touched.
				memset( gubWorldTileInLight, FALSE, WORLD_MAX * sizeof( gubWorldTileInLight[0] ) );
 				memset( gubIsCorpseThere, FALSE, WORLD_MAX * sizeof( gubIsCorpseThere[0] ) );
 				memset( gubMerkCanSeeThisTile, FALSE, WORLD_MAX * sizeof( gubMerkCanSeeThisTile[0] ) );
	 	 
				//sevenfm translated: unwinding of loop. When changing WORLD_MAX to another value will need some cleaning! dangerous code! ;)

				// WANNE: We had a custom user map (Tixa, J9), where the following loop caused an unhandled exception.
				// The crash occurd at ~index 16000 when calling the method IsCorpseAtGridNo() ...
				// I don't know what causes it ...
				// Just try/catch (ugly, but works).	 
#ifdef _MSC_VER
				__try
#else
				try
#endif
				{
					for(UINT32 i=0; i<(UINT32)WORLD_MAX; i+=4)
					{
						gubWorldTileInLight[i]		= InLightAtNight(i, gpWorldLevelData[ i ].sHeight);
						gubIsCorpseThere[i]			= IsCorpseAtGridNo( i, gpWorldLevelData[ i ].sHeight );
						gubWorldTileInLight[i+1]	= InLightAtNight(i+1, gpWorldLevelData[ i+1 ].sHeight);
						gubIsCorpseThere[i+1]		= IsCorpseAtGridNo( i+1, gpWorldLevelData[ i+1 ].sHeight );
						gubWorldTileInLight[i+2]	= InLightAtNight(i+2, gpWorldLevelData[ i+2 ].sHeight);
						gubIsCorpseThere[i+2]		= IsCorpseAtGridNo( i+2, gpWorldLevelData[ i+2 ].sHeight );
						gubWorldTileInLight[i+3]	= InLightAtNight(i+3, gpWorldLevelData[ i+3 ].sHeight);
						gubIsCorpseThere[i+3]		= IsCorpseAtGridNo( i+3, gpWorldLevelData[ i+3 ].sHeight );
					}
				}
#ifdef _MSC_VER
				__except( EXCEPTION_EXECUTE_HANDLER  )
#else
				catch (...)
#endif
				{
					// WANNE: Ignore, so the game can continue ...
				}

				SoldierID tcnt = gTacticalStatus.Team[ gbPlayerNum ].bFirstID;
				TacticalActor *tS;

				INT16	sXOffset, sYOffset;
				INT32	sGridNo;
				UINT16	usSightLimit=0;

				for ( ; tcnt <= gTacticalStatus.Team[ gbPlayerNum ].bLastID; ++tcnt )
				{
					tS =
						GetJa2SoldierRepository().resolve(tcnt.i);
					if (!tS)
					{
						continue;
					}
					if ( tS->vitals().health() >= OKLIFE && tS->position().gridNo() != NOWHERE && tS->roster().inSector() )
					{
						//loop through all the gridnos that we are interested in
						for (sYOffset = -30; sYOffset <= 30; ++sYOffset)
						{
							for (sXOffset = -30; sXOffset <= 30; ++sXOffset)
							{
								sGridNo = tS->position().gridNo() + sXOffset + (MAXCOL * sYOffset);

								if ( sGridNo <= 0 || sGridNo >= WORLD_MAX ) 
									continue;

								//usSightLimit = TacticalActorVisibility::maximumDistance(*tS, sGridNo, FALSE, CALC_FROM_WANTED_DIR);
								if(gubMerkCanSeeThisTile[sGridNo]==0)
								{
									gubMerkCanSeeThisTile[sGridNo]=//SoldierToVirtualSoldierLineOfSightTest( tS, sGridNo, FALSE, ANIM_STAND, TRUE, usSightLimit );
											SoldierToVirtualSoldierLineOfSightTest( tS, sGridNo, tS->position().level(), ANIM_STAND, TRUE, CALC_FROM_WANTED_DIR);
								}
							}//fo
						}
					}//if
				}
			}
		}
		//ddd enemy turn optimization**

		// End our turn!
		if (is_server || !is_client)
		{
			completedTurnTransition = static_cast<bool>(
				TryDispatchEndTurnCommandNow( gbPlayerNum + 1 ) );
		}
		if(!is_server && is_client)
		{
			if (INTERRUPT_QUEUED)
			{
				completedTurnTransition = static_cast<bool>(
					TryDispatchEndTurnCommandNow( gbPlayerNum + 1 ) );
			}
			else
			{
				send_EndTurn( netbTeam+1 );//for sending next netbteam rather than next local team
				completedTurnTransition = true;
			}
		}
	}

	// anv: automatically return to team panel on turn end (better situation overview during enemy turn)
	if( completedTurnTransition &&
		gGameExternalOptions.fAutoCollapseInventoryOnTurnEnd == TRUE )
		SetCurrentInterfacePanel( TEAM_PANEL );

	return( GAME_SCREEN );
}


UINT32 UIHandleTestHit( UI_EVENT *pUIEvent )
{
	TacticalActor				*pSoldier;
	INT8							bDamage;

	// CHECK IF WE'RE ON A GUY ( EITHER SELECTED, OURS, OR THEIRS
	if ( gfUIFullTargetFound )
	{
		// Get Soldier
		GetSoldier( &pSoldier, gusUIFullTargetID );

		if ( _KeyDown( SHIFT ) )
		{
			pSoldier->vitals().breath() -= 30;

			if ( pSoldier->vitals().breath() < 0 )
				pSoldier->vitals().breath() = 0;

			bDamage = 1;
		}
		else
		{
			if ( Random(2)	)
			{
				bDamage = 20;
			}
			else
			{
				bDamage = 25;
			}
		}

		// GetJa2PendingTacticalCombatActions()++;
		DebugAttackBusy( "Testing a hit.\n" );
		TacticalActorDamageResolution::applyHit(*pSoldier,  1, bDamage, 10, pSoldier->position().direction(), 320, NOBODY, FIRE_WEAPON_NO_SPECIAL, pSoldier->attackSelection().shotLocation(), 0, NOWHERE );
		// callahan update end - put everything as it was
	}
	return( GAME_SCREEN );
}

void ChangeInterfaceLevel( INT16 sLevel )
{
	// Only if different!
	if ( sLevel == gsInterfaceLevel )
	{
		return;
	}

	gsInterfaceLevel = sLevel;

	if ( gsInterfaceLevel == 1 )
	{
		gsRenderHeight += ROOF_LEVEL_HEIGHT;
		gTacticalStatus.uiFlags |= SHOW_ALL_ROOFS;
		InvalidateWorldRedundency( );
	}
	else if ( gsInterfaceLevel == 0 )
	{
		gsRenderHeight -= ROOF_LEVEL_HEIGHT;
		gTacticalStatus.uiFlags &= (~SHOW_ALL_ROOFS );
		InvalidateWorldRedundency( );
	}

	SetRenderFlags(RENDER_FLAG_FULL);
	// Remove any interactive tiles we could be over!
	BeginCurInteractiveTileCheck( INTILE_CHECK_SELECTIVE );
	gfPlotNewMovement = TRUE;
	ErasePath(FALSE);
}


UINT32 UIHandleChangeLevel( UI_EVENT *pUIEvent )
{
	if ( gsInterfaceLevel == 0 )
	{
		ChangeInterfaceLevel( 1 );
	}
	else if ( gsInterfaceLevel == 1 )
	{
		ChangeInterfaceLevel( 0 );
	}

	return( GAME_SCREEN );
}


extern void InternalSelectSoldier( SoldierID usSoldierID, BOOLEAN fAcknowledge, BOOLEAN fForceReselect, BOOLEAN fFromUI );

UINT32 UIHandleSelectMerc( UI_EVENT *pUIEvent )
{
	INT32	iCurrentSquad;

	// Get merc index at mouse and set current selection
	if ( gfUIFullTargetFound )
	{
		iCurrentSquad = CurrentSquad( );

		InternalSelectSoldier( gusUIFullTargetID, TRUE, FALSE, TRUE );

		// If different, display message
		if ( CurrentSquad( ) != iCurrentSquad )
		{
			if ( gGameExternalOptions.fUseXMLSquadNames && CurrentSquad( ) + 1 < min( ON_DUTY, gSquadNameVector.size() ) )
				ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, pMessageStrings[MSG_SQUAD_ACTIVE_STRING], gSquadNameVector[CurrentSquad()].c_str() );
			else
				ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, pMessageStrings[ MSG_SQUAD_ACTIVE ], ( CurrentSquad( ) + 1 ) );
		}
	}

	return( GAME_SCREEN );
}



UINT32 UIHandleMOnTerrain( UI_EVENT *pUIEvent )
{
	TacticalActor				*pSoldier;
	TacticalActor				*pVehicle;
	INT32 usMapPos;
	BOOLEAN						fSetCursor = FALSE;
	UINT32						uiCursorFlags;
	LEVELNODE					*pIntNode;
	EXITGRID					ExitGrid;
	INT32 sIntTileGridNo;
	ITEM_POOL					*pItemPool;
	BOOLEAN						fVehicleDriver = FALSE;

	static INT32 sGridNoForItemsOver;
	static INT8				bLevelForItemsOver;
	static UINT32			uiItemsOverTimer;
	static BOOLEAN		fOverItems;

	if(!GetMouseMapPos(&usMapPos))//dnl ch53 151009
		return(GAME_SCREEN);
	gUIActionModeChangeDueToMouseOver = FALSE;

	// If we are a vehicle..... just show an X
	if ( !gGameExternalOptions.fAllowDrivingVehiclesInTactical && GetSoldier( &pSoldier, gusSelectedSoldier ) )
	{
		if ( ( OK_ENTERABLE_VEHICLE( pSoldier ) ) )
		{
			if ( !UIHandleOnMerc( TRUE ) )
			{
				guiNewUICursor = FLOATING_X_UICURSOR;
				return( GAME_SCREEN );
			}
		}
	}

	// If we are a passenger or driver just show ?
	if ( GetSoldier( &pSoldier, gusSelectedSoldier ) )
	{
		if ( ( pSoldier->status().flags() & ( SOLDIER_PASSENGER )) )
		{
			if ( !UIHandleOnMerc( TRUE ) )
			{
				guiNewUICursor = INVALID_ACTION_UICURSOR;
				return( GAME_SCREEN );
			}
		}
		else if ( pSoldier->status().flags() & (SOLDIER_DRIVER ) )
		{
			pVehicle = GetSoldierStructureForVehicle( pSoldier->deployment().vehicleId() );
			fVehicleDriver = TRUE;
		}
	}

	// CHECK IF WE'RE ON A GUY ( EITHER SELECTED, OURS, OR THEIRS
	if ( !UIHandleOnMerc( TRUE ) )
	{
		// Are we over items...
		if ( GetItemPool( usMapPos, &pItemPool, (UINT8)gsInterfaceLevel ) && ITEMPOOL_VISIBLE( pItemPool ) )
		{
			// Are we already in...
			if ( fOverItems )
			{
				// Is this the same level & gridno...
				if ( gsInterfaceLevel == (INT16)bLevelForItemsOver && usMapPos == sGridNoForItemsOver )
				{
					// Check timer...
					if ( ( GetJA2Clock( ) - uiItemsOverTimer ) > 1500 )
					{
						// Change to hand curso mode
						guiPendingOverrideEvent = M_CHANGE_TO_HANDMODE;
						gsOverItemsGridNo				= usMapPos;
						gsOverItemsLevel				= gsInterfaceLevel;
						fOverItems = FALSE;
					}
				}
				else
				{
					uiItemsOverTimer = GetJA2Clock( );
					bLevelForItemsOver = (INT8)gsInterfaceLevel;
					sGridNoForItemsOver = usMapPos;
				}
			}
			else
			{
				fOverItems = TRUE;

				uiItemsOverTimer = GetJA2Clock( );
				bLevelForItemsOver = (INT8)gsInterfaceLevel;
				sGridNoForItemsOver = usMapPos;
			}
		}
		else
		{
			fOverItems = FALSE;
		}

		if ( GetSoldier( &pSoldier, gusSelectedSoldier ) )
		{
			if ( GetExitGrid( usMapPos, &ExitGrid ) && pSoldier->position().level() == 0 )
			{
				gfUIShowExitExitGrid = TRUE;
			}

			// ATE: Draw invalidc cursor if heights different
			// A just-killed selected merc still drives this handler before the bLife<OKLIFE
			// reselect below runs; its sGridNo is then NOWHERE -> gpWorldLevelData OOB. Guard it.
			if ( !TileIsOutOfBounds( pSoldier->position().gridNo() ) &&
			     gpWorldLevelData[ usMapPos ].sHeight != gpWorldLevelData[ pSoldier->position().gridNo() ].sHeight )
			{
				// ERASE PATH
				ErasePath( TRUE );

				guiNewUICursor = FLOATING_X_UICURSOR;

				return( GAME_SCREEN );
			}
		}

		// DO SOME CURSOR POSITION FLAGS SETTING
		GetCursorMovementFlags( &uiCursorFlags );

		if ( gusSelectedSoldier != NOBODY )
		{
			// Get Soldier Pointer
			GetSoldier( &pSoldier, gusSelectedSoldier );

			if( fVehicleDriver )
			{
				pSoldier = pVehicle;
			}

			// Get interactvie tile node
			pIntNode = GetCurInteractiveTileGridNo( &sIntTileGridNo );

			// Check were we are
			// CHECK IF WE CAN MOVE HERE
			// THIS IS JUST A CRUDE TEST FOR NOW
			if ( pSoldier->vitals().health() < OKLIFE )
			{
				// Show reg. cursor
				// GO INTO IDLE MODE
				// guiPendingOverrideEvent = I_CHANGE_TO_IDLE;
				// gusSelectedSoldier = NOBODY;
				 SoldierID ubID = FindNextActiveAndAliveMerc( pSoldier, FALSE, FALSE );

				if ( ubID != NOBODY )
				{
					SelectSoldier( ubID, FALSE, FALSE );
				}
				else
				{
					gusSelectedSoldier = NOBODY;
					// Change UI mode to reflact that we are selected
					guiPendingOverrideEvent = I_ON_TERRAIN;
				}
			}
			else if ( ( UIOKMoveDestination( pSoldier, usMapPos ) != 1 ) && pIntNode == NULL )
			{
				// ERASE PATH
				ErasePath( TRUE );

				guiNewUICursor = CANNOT_MOVE_UICURSOR;

			}
			else
			{
				if ( !UIHandleInteractiveTilesAndItemsOnTerrain( pSoldier, usMapPos, FALSE, TRUE ) )
				{
					fSetCursor =  HandleUIMovementCursor( pSoldier, uiCursorFlags, usMapPos, 0 );
				}
				else
				{
					fSetCursor = TRUE;
				}
			}
		}
		else
		{
			// IF GUSSELECTEDSOLDIER != NOSOLDIER
			guiNewUICursor = NORMAL_SNAPUICURSOR;
		}
	}
	else
	{
		if( ValidQuickExchangePosition( ) )
		{
			// Do new cursor!
			guiNewUICursor = EXCHANGE_PLACES_UICURSOR;
		}
	}

	{
		//if ( fSetCursor && guiNewUICursor != ENTER_VEHICLE_UICURSOR )
		if ( fSetCursor && !gfBeginVehicleCursor )
		{
			SetMovementModeCursor( pSoldier );
		}
	}

	return( GAME_SCREEN );
}

UINT32 UIHandleMovementMenu( UI_EVENT *pUIEvent )
{
	TacticalActor				*pSoldier;

	// Get soldier
	if ( !GetSoldier( &pSoldier, gusSelectedSoldier )	)
	{
		return( GAME_SCREEN );
	}

	// Popup Menu
	if ( pUIEvent->fFirstTime )
	{
		//Pop-up menu
		PopupMovementMenu( pUIEvent );

		// Change cusror to normal
		guiNewUICursor = NORMAL_FREEUICURSOR;
	}

	// Check for done flag
	if ( pUIEvent->fDoneMenu )
	{
		PopDownMovementMenu( );

		// Excecute command, if user hit a button
		if ( pUIEvent->uiParams[1] == TRUE )
		{
			if ( pUIEvent->uiParams[ 2 ] == MOVEMENT_MENU_LOOK )
			{
				guiPendingOverrideEvent = LC_CHANGE_TO_LOOK;
			}
			else if ( pUIEvent->uiParams[ 2 ] == MOVEMENT_MENU_HAND )
			{
				guiPendingOverrideEvent = HC_ON_TERRAIN;
			}
			else if ( pUIEvent->uiParams[ 2 ] == MOVEMENT_MENU_ACTIONC )
			{
				guiPendingOverrideEvent = M_CHANGE_TO_ACTION;
			}
			else if ( pUIEvent->uiParams[ 2 ] == MOVEMENT_MENU_TALK )
			{
				guiPendingOverrideEvent = T_CHANGE_TO_TALKING;
			}
			else
			{
				// Change stance based on params!
				switch( pUIEvent->uiParams[ 0 ] )
				{
				case MOVEMENT_MENU_RUN:

					if ( pSoldier->movement().mode() != WALKING && pSoldier->movement().mode() != RUNNING && pSoldier->movement().mode() != WALKING_WEAPON_RDY && pSoldier->movement().mode() != WALKING_DUAL_RDY && pSoldier->movement().mode() != WALKING_ALTERNATIVE_RDY )
					{
						UIHandleSoldierStanceChange( pSoldier->identity().id(), ANIM_STAND );
						pSoldier->movement().setUiMovementFast(1);
					}
					else
					{
						if (TacticalActorConditions::isCowering(*pSoldier))
						{
							TacticalActorAiBehavior::stopCowering(*pSoldier);
							UINT16 usNewState = TacticalActorMobility::transitionStateForStance(*pSoldier, ANIM_STAND);
							pSoldier->animationIntent().pendingAnimation() = usNewState;
						}

						pSoldier->movement().setUiMovementFast(1);
						pSoldier->movement().mode() = RUNNING;
						gfPlotNewMovement = TRUE;
					}
					break;

				case MOVEMENT_MENU_WALK:

					if ( pSoldier->movement().mode() != WALKING && pSoldier->movement().mode() != RUNNING && pSoldier->movement().mode() != WALKING_WEAPON_RDY && pSoldier->movement().mode() != WALKING_DUAL_RDY && pSoldier->movement().mode() != WALKING_ALTERNATIVE_RDY )
					{
						UIHandleSoldierStanceChange( pSoldier->identity().id(), ANIM_STAND );
						pSoldier->movement().setUiMovementFast(0);
					}
					else
					{
						if (TacticalActorConditions::isCowering(*pSoldier))
						{
							TacticalActorAiBehavior::stopCowering(*pSoldier);
							UINT16 usNewState = TacticalActorMobility::transitionStateForStance(*pSoldier, ANIM_STAND);
							pSoldier->animationIntent().pendingAnimation() = usNewState;
						}

						pSoldier->movement().setUiMovementFast(0);
						pSoldier->movement().mode() = WALKING;
						gfPlotNewMovement = TRUE;
					}
					break;

				case MOVEMENT_MENU_SWAT:
					if (TacticalActorConditions::isCowering(*pSoldier))
					{
						TacticalActorAiBehavior::stopCowering(*pSoldier);
						UINT16 usNewState = TacticalActorMobility::transitionStateForStance(*pSoldier, ANIM_CROUCH);
						if (gAnimControl[pSoldier->animationPlayback().state()].ubEndHeight != ANIM_CROUCH)
							pSoldier->animationIntent().pendingAnimation() = usNewState;
					}
					else
					{
						UIHandleSoldierStanceChange(pSoldier->identity().id(), ANIM_CROUCH);
					}					
					break;

				case MOVEMENT_MENU_PRONE:
					if (TacticalActorConditions::isCowering(*pSoldier))
					{
						TacticalActorAiBehavior::stopCowering(*pSoldier);
						UINT16 usNewState = TacticalActorMobility::transitionStateForStance(*pSoldier, ANIM_PRONE);
						if (gAnimControl[pSoldier->animationPlayback().state()].ubEndHeight != ANIM_PRONE)
							pSoldier->animationIntent().pendingAnimation() = usNewState;
					}
					else
					{
						UIHandleSoldierStanceChange(pSoldier->identity().id(), ANIM_PRONE);
					}					
					break;
				}

				guiPendingOverrideEvent = A_CHANGE_TO_MOVE;

				//pSoldier->movement().mode() = (INT8)pUIEvent->uiParams[ 0 ];
			}
		}
	}

	return( GAME_SCREEN );
}


UINT32 UIHandlePositionMenu( UI_EVENT *pUIEvent )
{
	return( GAME_SCREEN );
}


UINT32 UIHandleAOnTerrain( UI_EVENT *pUIEvent )
{
	INT32 usMapPos;
	TacticalActor				*pSoldier;
	//	INT16							sTargetXPos, sTargetYPos;
	DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("UIHandleAOnTerrain"));

	if( !GetMouseMapPos( &usMapPos) )
	{
		return( GAME_SCREEN );
	}

	if ( gpItemPointer != NULL )
	{
		return( GAME_SCREEN );
	}

	// Get soldier to determine range
	if ( GetSoldier( &pSoldier, gusSelectedSoldier ) )
	{
		// ATE: Add stuff here to display a system message if we are targeting something and
		//	are out of range.
		// Are we using a gun?
		if ( GetActionModeCursor( pSoldier ) == TARGETCURS )
		{
			SetActionModeDoorCursorText( );

			// Yep, she's a gun.
			// Are we in range?
			if ( !InRange( pSoldier, usMapPos ) )
			{
				// Are we over a guy?
				if ( gfUIFullTargetFound )
				{
					TacticalActor* target =
						GetJa2SoldierRepository().resolve(
							gusUIFullTargetID.i);
					// No, ok display message IF this is the first time at this gridno
					if ( target &&
						(gsOutOfRangeGridNo != target->position().gridNo() ||
						 gubOutOfRangeMerc != gusSelectedSoldier) )
					{
						// Display
						ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, TacticalStr[ OUT_OF_RANGE_STRING ] );

						//PlayJA2Sample( TARGET_OUT_OF_RANGE, RATE_11025, MIDVOLUME, 1, MIDDLEPAN );

						// Set
						gsOutOfRangeGridNo = target->position().gridNo();
						gubOutOfRangeMerc	= gusSelectedSoldier;
					}
				}
			}
		}

		guiNewUICursor = GetProperItemCursor( gusSelectedSoldier, pSoldier->inventory()[ HANDPOS ].usItem, usMapPos, FALSE );

		// Show UI ON GUY
		UIHandleOnMerc( FALSE );

		// If we are in realtime, and in a stationary animation, follow!
		if ( ( gTacticalStatus.uiFlags & REALTIME ) || !( IsJa2TacticalCombatActive() ) )
		{
			if ( gAnimControl[ pSoldier->animationPlayback().state() ].uiFlags & ANIM_STATIONARY && !pSoldier->pendingAction().active() )
			{
				// Check if we have a shot waiting!
				if ( gUITargetShotWaiting )
				{
					guiPendingOverrideEvent = CA_MERC_SHOOT;
				}

				if ( !gUITargetReady )
				{
					// Move to proper stance + direction!
					// Convert our grid-not into an XY
					//	ConvertGridNoToXY( sMapPos, &sTargetXPos, &sTargetYPos );

					gUITargetReady = TRUE;
				}
			}
			else
			{
				gUITargetReady = FALSE;
			}
		}
	}

	return( GAME_SCREEN );

}

UINT32 UIHandleMChangeToAction( UI_EVENT *pUIEvent )
{
	gUITargetShotWaiting = FALSE;

	EndPhysicsTrajectoryUI( );

	//guiNewUICursor = CONFIRM_MOVE_UICURSOR;

	// sevenfm: this flag means that we'll need to initialize number of bullets for autofire
	gfAutofireInitBulletNum = FALSE;

	return( GAME_SCREEN );
}

UINT32 UIHandleMChangeToHandMode( UI_EVENT *pUIEvent )
{
	ErasePath( FALSE );

	return( GAME_SCREEN );
}

UINT32 UIHandleAChangeToMove( UI_EVENT *pUIEvent )
{
	// Set merc glow back to normal
	// ( could have been set when in target cursor )
	SetMercGlowNormal( );

	// gsOutOfRangeGridNo = NOWHERE;

	gfPlotNewMovement = TRUE;

	return( GAME_SCREEN );
}

UINT32 UIHandleCWait( UI_EVENT *pUIEvent )
{
	INT32 usMapPos;
	TacticalActor				*pSoldier;
	BOOLEAN						fSetCursor;
	UINT32						uiCursorFlags;
	LEVELNODE					*pInvTile;

	if( !GetMouseMapPos( &usMapPos) )
	{
		return( GAME_SCREEN );
	}

	if ( GetSoldier( &pSoldier, gusSelectedSoldier )	)
	{
		if( pSoldier->status().flags() & SOLDIER_DRIVER )
		{
			pSoldier = GetSoldierStructureForVehicle( pSoldier->deployment().vehicleId() );
		}

		pInvTile = GetCurInteractiveTile( );

		if ( pInvTile && gpInvTileThatCausedMoveConfirm != pInvTile )
		{
			// Get out og this mode...
			guiPendingOverrideEvent = A_CHANGE_TO_MOVE;
			return( GAME_SCREEN );
		}

		GetCursorMovementFlags( &uiCursorFlags );

		if ( pInvTile != NULL )
		{
			fSetCursor =  HandleUIMovementCursor( pSoldier, uiCursorFlags, usMapPos, MOVEUI_TARGET_INTTILES );

			//Set UI CURSOR
			guiNewUICursor = GetInteractiveTileCursor( guiNewUICursor, TRUE	);

			// Make red tile under spot... if we've previously found one...
			if ( gfUIHandleShowMoveGrid )
			{
				gfUIHandleShowMoveGrid = 2;
			}

			return( GAME_SCREEN );
		}

		// Display action points
		gfUIDisplayActionPoints = TRUE;

		// Determine if we can afford!
		if ( !EnoughPoints( pSoldier, gsCurrentActionPoints, 0, FALSE ) )
		{
			gfUIDisplayActionPointsInvalid = TRUE;
		}

		SetConfirmMovementModeCursor( pSoldier, FALSE );

		// If we are not in combat, draw path here!
		if ( (gTacticalStatus.uiFlags & REALTIME ) || !(IsJa2TacticalCombatActive() ) )
		{
			//DrawUIMovementPath( pSoldier, sMapPos,	0 );
			fSetCursor =  HandleUIMovementCursor( pSoldier, uiCursorFlags, usMapPos, 0 );
		}
	}

	return( GAME_SCREEN );
}


// NOTE, ONCE AT THIS FUNCTION, WE HAVE ASSUMED TO HAVE CHECKED FOR ENOUGH APS THROUGH
// SelectedMercCanAffordMove
UINT32 UIHandleCMoveMerc( UI_EVENT *pUIEvent )
{
	INT32		usMapPos;
	TacticalActor	*pSoldier;
	INT32		sDestGridNo;
	INT32		sActionGridNo;
	STRUCTURE	*pStructure;
	UINT8		ubDirection = 0xff;
	BOOLEAN		fAllMove;
	SoldierID	bLoop;
	LEVELNODE	*pIntTile;
	INT32		sIntTileGridNo;
	BOOLEAN		fOldFastMove;

	if ( gusSelectedSoldier != NOBODY )
	{
		fAllMove = gfUIAllMoveOn;
		gfUIAllMoveOn = FALSE;

		if( !GetMouseMapPos( &usMapPos) )
		{
			return( GAME_SCREEN );
		}

		// ERASE PATH
		ErasePath( TRUE );

		if ( fAllMove )
		{
			gfGetNewPathThroughPeople = TRUE;

			// Loop through all mercs and make go!
			// TODO: Only our squad!
			for (bLoop=gTacticalStatus.Team[gbPlayerNum].bFirstID; bLoop <= gTacticalStatus.Team[gbPlayerNum].bLastID; ++bLoop )
			{
				pSoldier =
					GetJa2SoldierRepository().resolve(bLoop.i);
				if (!pSoldier)
				{
					continue;
				}
				if ( OK_CONTROLLABLE_MERC( pSoldier ) && pSoldier->assignment().current() == CurrentSquad( ) && !pSoldier->assignment().isAsleep() )
				{
					// If we can't be controlled, returninvalid...
					if ( pSoldier->status().flags() & SOLDIER_ROBOT )
					{
						if ( !TacticalActorRobotics::canBeControlled(*pSoldier) )
						{
							continue;
						}
					}

					(void)TacticalActorRouteExecution::setOutOfActionPoints(*pSoldier, false );

					fOldFastMove = pSoldier->movement().uiMovementFast();

					if ( fAllMove == 2 )
					{
						pSoldier->movement().setUiMovementFast(TRUE);
						pSoldier->movement().mode() = RUNNING;
					}
					else
					{
						pSoldier->movement().setUiMovementFast(FALSE);
						pSoldier->movement().mode() =	TacticalActorMobility::movementStateForCurrentStance(*pSoldier);
					}

					//if ( !( IsJa2TacticalCombatActive() ) && ( gAnimControl[ pSoldier->animationPlayback().state() ].uiFlags & ANIM_MOVING ) )
					//{
					//	pSoldier->sRTPendingMovementGridNo = sMapPos;
					//	pSoldier->usRTPendingMovementAnim	= pSoldier->movement().mode();
					//}
					//else
					const SimulationCommandDispatchResult movement =
						TryDispatchMoveToGridCommandNow(
							GetJa2TacticalEntityId(*pSoldier),
							usMapPos, pSoldier->movement().mode(),
							pSoldier->movement().reverse() != FALSE, false);
					if ( movement )
					{
						TacticalActorBattleSounds::playWithCode(*pSoldier,  BATTLE_SOUND_OK1, BATTLE_SND_LOWER_VOLUME );
					}
					else if (movement.status ==
						SimulationCommandDispatchStatus::Discarded)
					{
						ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, TacticalStr[ NO_PATH_FOR_MERC ], pSoldier->GetName() );
					}

					pSoldier->movement().setUiMovementFast(fOldFastMove);

				}
			}
			gfGetNewPathThroughPeople = FALSE;

			// RESET MOVE FAST FLAG
			SetConfirmMovementModeCursor( pSoldier, TRUE );

			gfUIAllMoveOn = 0;
		}
		else
		{
			// Get soldier
			if ( GetSoldier( &pSoldier, gusSelectedSoldier )	)
			{
				// anv: if we selected vehicle driver, move his vehicle
				if ( pSoldier->status().flags() & (SOLDIER_DRIVER ) )
				{
					pSoldier = GetSoldierStructureForVehicle( pSoldier->deployment().vehicleId() );
					// anv: if shift is pressed, treat is as ram + move - flag has to be set for later add structure checks
					if ( _KeyDown( SHIFT ) )
					{
						pSoldier->featureFlags().secondaryFlags() |= SOLDIER_RAM_THROUGH_OBSTACLES;
					}
					else
					{
						pSoldier->featureFlags().secondaryFlags() &= ~SOLDIER_RAM_THROUGH_OBSTACLES;
					}
				}

				// CHRISL: This block should only run if we're running in the new inventory system
				if((UsingNewInventorySystem() == true))
				{
					// CHRISL: If we're in combat and zipper is active, don't allow movement
					if((IsJa2TacticalCombatActive()) && pSoldier->inventory().zipperFlag())
					{
						ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, NewInvMessage[NIV_ZIPPER_NO_MOVE] );
						return( GAME_SCREEN );
					}
					// CHRISL: If we're not in combat but the zipper is active and we're moving, deactivate the zipper
					if(!(IsJa2TacticalCombatActive()) && pSoldier->inventory().zipperFlag())
					{
						pSoldier->inventory().zipperFlag()=FALSE;
						RenderBackpackButtons(ACTIVATE_BUTTON);
					}
				}
				// FOR REALTIME - DO MOVEMENT BASED ON STANCE!
				if ( ( gTacticalStatus.uiFlags & REALTIME ) || !( IsJa2TacticalCombatActive() ) )
				{
					pSoldier->movement().mode() =	TacticalActorMobility::movementStateForCurrentStance(*pSoldier);
				}
				
				sDestGridNo = usMapPos;

				// Get structure info for in tile!
				pIntTile = GetCurInteractiveTileGridNoAndStructure( &sIntTileGridNo, &pStructure );

				// We should not have null here if we are given this flag...
				if ( pIntTile != NULL )
				{
					sActionGridNo =	FindAdjacentGridEx( pSoldier, sIntTileGridNo, &ubDirection, NULL, FALSE, TRUE );
					if ( sActionGridNo != -1 )
					{
						// Set dest gridno
						sDestGridNo = sActionGridNo;

						// silversurfer: we allow opening unlocked doors from the side so our mercs are not turned into Swiss cheese, hopefully...
						bool bSideOpenDoor = false;

						// sliding doors have only one action tile so if we want to be able to open them from both ends we need to allow 2 tiles max distance
						if ( pStructure->fFlags & STRUCTURE_ANYDOOR && PythSpacesAway( pSoldier->position().gridNo(), sDestGridNo ) <= 2 )
						{
							DOOR *pDoor = FindDoorInfoAtGridNo( FindDoorAtGridNoOrAdjacent( sIntTileGridNo ) );

							// Simple doors without properties will not be found by FindDoorInfoAtGridNo. We only allow those and unlocked doors to be opened from the side.
							if ( !pDoor || (pDoor && !pDoor->fLocked) )
							{
								//make sure the merc is actually at the wall and next to the door
								switch( pStructure->ubWallOrientation )
								{
									// orientation NW - SE
									case INSIDE_TOP_LEFT:
									case OUTSIDE_TOP_LEFT:
										// standing south, left of door
										if ( ( (sDestGridNo - pSoldier->position().gridNo()) == 1 || (pStructure->fFlags & STRUCTURE_SLIDINGDOOR && (sDestGridNo - pSoldier->position().gridNo()) == 2) )&& ubDirection == NORTH )
										{
											ubDirection = NORTHEAST;
											bSideOpenDoor = true;
										} // standing south, right of door
										else if ( (pSoldier->position().gridNo() - sDestGridNo) == 1 && ubDirection == NORTH )
										{
											ubDirection = NORTHWEST;
											bSideOpenDoor = true;
										} // standing north, left of door
										else if ( (pSoldier->position().gridNo() - sDestGridNo) == 1 && ubDirection == SOUTH )
										{
											ubDirection = SOUTHWEST;
											bSideOpenDoor = true;
										} // standing north, right of door
										else if ( ( (sDestGridNo - pSoldier->position().gridNo()) == 1 || (pStructure->fFlags & STRUCTURE_SLIDINGDOOR && (sDestGridNo - pSoldier->position().gridNo()) == 2) ) && ubDirection == SOUTH )
										{
											ubDirection = SOUTHEAST;
											bSideOpenDoor = true;
										}
										break;
									// orientation SW - NE
									case INSIDE_TOP_RIGHT:
									case OUTSIDE_TOP_RIGHT:
										// standing east, left of door
										if ( (pSoldier->position().gridNo() - sDestGridNo) == WORLD_COLS && ubDirection == WEST )
										{
											ubDirection = NORTHWEST;
											bSideOpenDoor = true;
										} // standing east, right of door
										else if ( ( (sDestGridNo - pSoldier->position().gridNo()) == WORLD_COLS || (pStructure->fFlags & STRUCTURE_SLIDINGDOOR && (sDestGridNo - pSoldier->position().gridNo()) == (WORLD_COLS *2)) ) && ubDirection == WEST )
										{
											ubDirection = SOUTHWEST;
											bSideOpenDoor = true;
										} // standing west, left of door
										else if ( ( (sDestGridNo - pSoldier->position().gridNo()) == WORLD_COLS || (pStructure->fFlags & STRUCTURE_SLIDINGDOOR && (sDestGridNo - pSoldier->position().gridNo()) == (WORLD_COLS *2)) ) && ubDirection == EAST )
										{
											ubDirection = SOUTHEAST;
											bSideOpenDoor = true;
										} // standing west, right of door
										else if ( (pSoldier->position().gridNo() - sDestGridNo) == WORLD_COLS && ubDirection == EAST )
										{
											ubDirection = NORTHEAST;
											bSideOpenDoor = true;
										}
										break;
								}
							}
						}

						// check if we are at this location
						if ( pSoldier->position().gridNo() == sDestGridNo || bSideOpenDoor )
						{
							const SimulationCommandDispatchResult interaction =
								TryDispatchActivateWorldObjectCommandNow(
									GetJa2TacticalEntityId(*pSoldier),
									sIntTileGridNo,
									pStructure->usStructureID,
									ubDirection);
							if (!interaction) return GAME_SCREEN;
							SetUIBusy( pSoldier->identity().id() );
							return( GAME_SCREEN );
						}
					}
					else
					{
						ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, TacticalStr[ NO_PATH ] );
						return( GAME_SCREEN );
					}
				}

				if ( ( gTacticalStatus.uiFlags & REALTIME ) || !( IsJa2TacticalCombatActive() ) )
				{
					// RESET MOVE FAST FLAG
					SetConfirmMovementModeCursor( pSoldier, TRUE );

					if ( !gTacticalStatus.fAtLeastOneGuyOnMultiSelect )
					{
						pSoldier->movement().setUiMovementFast(FALSE);
					}

					//StartLooseCursor( sMapPos, 0 );
				}

				if ( gTacticalStatus.fAtLeastOneGuyOnMultiSelect && pIntTile == NULL && !( IsJa2TacticalCombatActive() ) )
				{
					if ( HandleMultiSelectionMove( sDestGridNo ) )
						SetUIBusy( pSoldier->identity().id() );
				}
				else
				{
					const SimulationCommandDispatchResult movement =
						pIntTile != NULL
							? TryDispatchApproachWorldObjectCommandNow(
								GetJa2TacticalEntityId(*pSoldier),
								sIntTileGridNo,
								pStructure->usStructureID,
								ubDirection,
								sDestGridNo,
								static_cast<std::uint16_t>(
									pSoldier->movement().mode()),
								gUIUseReverse != FALSE,
								pSoldier->movement().outOfActionPoints() != FALSE)
							: TryDispatchMoveToGridCommandNow(
								GetJa2TacticalEntityId(*pSoldier),
								sDestGridNo,
								static_cast<std::uint16_t>(
									pSoldier->movement().mode()),
								gUIUseReverse != FALSE,
								pSoldier->movement().outOfActionPoints() != FALSE);
					if (!movement) return GAME_SCREEN;
					SetUIBusy( pSoldier->identity().id() );

					if ( pSoldier->pathing().pathSize() > 5 )
					{
						TacticalActorBattleSounds::play(*pSoldier,  BATTLE_SOUND_OK1 );
					}
				}
			}
		}
	}
	return( GAME_SCREEN );
}

UINT32 UIHandleMCycleMoveAll( UI_EVENT *pUIEvent )
{
	TacticalActor *pSoldier;

	if ( !GetSoldier( &pSoldier, gusSelectedSoldier ) )
	{
		return( GAME_SCREEN );
	}

	if ( gfUICanBeginAllMoveCycle )
	{
		gfUIAllMoveOn							= TRUE;
		gfUICanBeginAllMoveCycle	= FALSE;
	}
	return( GAME_SCREEN );
}


UINT32 UIHandleMCycleMovement( UI_EVENT *pUIEvent )
{
	TacticalActor *pSoldier;
	BOOLEAN			fGoodMode = FALSE;

	if ( !GetSoldier( &pSoldier, gusSelectedSoldier ) )
	{
		return( GAME_SCREEN );
	}

	gfUIAllMoveOn							= FALSE;

	if ( pSoldier->identity().bodyType() == ROBOTNOWEAPON )
	{
		pSoldier->movement().mode() = WALKING;
		gfPlotNewMovement = TRUE;
		return( GAME_SCREEN );
	}

	do
	{
		// Cycle gmovement state
		if ( pSoldier->movement().mode() == RUNNING )
		{
			pSoldier->movement().mode() = WALKING;
			if ( TacticalActorMobility::isValidMovementMode(*pSoldier, WALKING ) )
			{
				fGoodMode = TRUE;
			}
		}
		else if ( pSoldier->movement().mode() == WALKING )
		{
			pSoldier->movement().mode() = SWATTING;
			if ( TacticalActorMobility::isValidMovementMode(*pSoldier, SWATTING ) )
			{
				fGoodMode = TRUE;
			}
		}
		else if ( pSoldier->movement().mode() == SWATTING )
		{
			pSoldier->movement().mode() = CRAWLING;
			if ( TacticalActorMobility::isValidMovementMode(*pSoldier, CRAWLING ) && TacticalActorMobility::isValidStance(*pSoldier, ANIM_PRONE) )
			{
				fGoodMode = TRUE;
			}
		}
		else if ( pSoldier->movement().mode() == CRAWLING )
		{
			pSoldier->movement().setUiMovementFast(1);
			pSoldier->movement().mode() = RUNNING;
			if ( TacticalActorMobility::isValidMovementMode(*pSoldier, RUNNING ) )
			{
				fGoodMode = TRUE;
			}
		}
	} while( fGoodMode != TRUE );

	gfPlotNewMovement = TRUE;

	return( GAME_SCREEN );
}

UINT32 UIHandleCOnTerrain( UI_EVENT *pUIEvent )
{
	return( GAME_SCREEN );
}


UINT32 UIHandleMAdjustStanceMode( UI_EVENT *pUIEvent )
{
	TacticalActor				*pSoldier;
	INT32					iPosDiff;
	static UINT16			gusAnchorMouseY;
	static UINT16			usOldMouseY;
	static BOOLEAN			ubNearHeigherLevel;
	static BOOLEAN			ubNearLowerLevel;
	static UINT8			ubUpHeight, ubDownDepth;
	static UINT32			uiOldShowUPDownArrows;
	INT8					bNewDirection;

	// Change cusror to normal
	guiNewUICursor = NO_UICURSOR;

	if ( pUIEvent->fFirstTime )
	{
		gusAnchorMouseY = gusMouseYPos;
		usOldMouseY = gusMouseYPos;
		ubNearHeigherLevel = FALSE;
		ubNearLowerLevel = FALSE;

		guiShowUPDownArrows = ARROWS_SHOW_DOWN_BESIDE | ARROWS_SHOW_UP_BESIDE;
		uiOldShowUPDownArrows = guiShowUPDownArrows;

		gbAdjustStanceDiff = 0;
		gbClimbID					= 0;

		gfIgnoreScrolling = TRUE;

		// Get soldier current height of animation
		if ( GetSoldier( &pSoldier, gusSelectedSoldier )	)
		{
			// IF we are on a basic level...(temp)
			if ( pSoldier->position().level() == 0 )
			{
				if ( FindHeigherLevel( pSoldier, pSoldier->position().gridNo(), pSoldier->position().direction(), &bNewDirection ) )
				{
					ubNearHeigherLevel = TRUE;
				}
			}

			// IF we are higher...
			if ( pSoldier->position().level() > 0 )
			{
				if ( FindLowerLevel( pSoldier, pSoldier->position().gridNo(), pSoldier->position().direction(), &bNewDirection ) )
				{
					ubNearLowerLevel = TRUE;
				}
			}

			switch( gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight )
			{
			case ANIM_STAND:
				if ( ubNearHeigherLevel )
				{
					ubUpHeight	= 1;
					ubDownDepth = 2;
				}
				else if ( ubNearLowerLevel )
				{
					ubUpHeight	= 0;
					ubDownDepth = 3;
				}
				else
				{
					ubUpHeight	= 0;
					ubDownDepth = 2;
				}
				break;

			case ANIM_CROUCH:
				if ( ubNearHeigherLevel )
				{
					ubUpHeight	= 2;
					ubDownDepth = 1;
				}
				else if ( ubNearLowerLevel )
				{
					ubUpHeight	= 1;
					ubDownDepth = 2;
				}
				else
				{
					ubUpHeight	= 1;
					ubDownDepth = 1;
				}
				break;

			case ANIM_PRONE:
				if ( ubNearHeigherLevel )
				{
					ubUpHeight	= 3;
					ubDownDepth = 0;
				}
				else if ( ubNearLowerLevel )
				{
					ubUpHeight	= 2;
					ubDownDepth = 1;
				}
				else
				{
					ubUpHeight	= 2;
					ubDownDepth = 0;
				}
				break;
			}
		}
	}

	// Check if delta X has changed alot since last time
	iPosDiff = abs( (INT32)( usOldMouseY - gusMouseYPos) );

	//guiShowUPDownArrows = ARROWS_SHOW_DOWN_BESIDE | ARROWS_SHOW_UP_BESIDE;
	guiShowUPDownArrows = uiOldShowUPDownArrows;

	{
		if ( gusAnchorMouseY > gusMouseYPos )
		{
			// Get soldier
			if ( GetSoldier( &pSoldier, gusSelectedSoldier )	)
			{
				if ( iPosDiff < GO_MOVE_ONE && ubUpHeight >= 1 )
				{
					// Change arrows to move down arrow + show
					//guiShowUPDownArrows = ARROWS_SHOW_UP_ABOVE_Y;
					guiShowUPDownArrows = ARROWS_SHOW_DOWN_BESIDE | ARROWS_SHOW_UP_BESIDE;
					gbAdjustStanceDiff = 0;
					gbClimbID					= 0;
				}
				else if ( iPosDiff > GO_MOVE_ONE && iPosDiff < GO_MOVE_TWO && ubUpHeight >= 1 )
				{
					//guiShowUPDownArrows = ARROWS_SHOW_UP_ABOVE_G;
					if ( ubUpHeight == 1 && ubNearHeigherLevel )
					{
						guiShowUPDownArrows = ARROWS_SHOW_UP_ABOVE_CLIMB;
						gbClimbID					= 1;
					}
					else
					{
						guiShowUPDownArrows = ARROWS_SHOW_UP_ABOVE_Y;
						gbClimbID					= 0;
					}
					gbAdjustStanceDiff = 1;
				}
				else if ( iPosDiff >= GO_MOVE_TWO && iPosDiff < GO_MOVE_THREE && ubUpHeight >= 2 )
				{
					if ( ubUpHeight == 2 && ubNearHeigherLevel )
					{
						guiShowUPDownArrows = ARROWS_SHOW_UP_ABOVE_CLIMB;
						gbClimbID					= 1;
					}
					else
					{
						guiShowUPDownArrows = ARROWS_SHOW_UP_ABOVE_YY;
						gbClimbID					= 0;
					}
					gbAdjustStanceDiff = 2;
				}
				else if ( iPosDiff >= GO_MOVE_THREE && ubUpHeight >= 3 )
				{
					if ( ubUpHeight == 3 && ubNearHeigherLevel )
					{
						guiShowUPDownArrows = ARROWS_SHOW_UP_ABOVE_CLIMB;
						gbClimbID					= 1;
					}
				}
			}
		}

		if ( gusAnchorMouseY < gusMouseYPos )
		{
			// Get soldier
			if ( GetSoldier( &pSoldier, gusSelectedSoldier )	)
			{
				if ( iPosDiff < GO_MOVE_ONE && ubDownDepth >= 1 )
				{
					// Change arrows to move down arrow + show
					//guiShowUPDownArrows = ARROWS_SHOW_DOWN_BELOW_Y;
					guiShowUPDownArrows = ARROWS_SHOW_DOWN_BESIDE | ARROWS_SHOW_UP_BESIDE;
					gbAdjustStanceDiff = 0;
					gbClimbID					= 0;

				}
				else if ( iPosDiff >= GO_MOVE_ONE && iPosDiff < GO_MOVE_TWO && ubDownDepth >= 1 )
				{
					//						guiShowUPDownArrows = ARROWS_SHOW_DOWN_BELOW_G;
					if ( ubDownDepth == 1 && ubNearLowerLevel )
					{
						guiShowUPDownArrows = ARROWS_SHOW_DOWN_CLIMB;
						gbClimbID					= -1;
					}
					else
					{
						guiShowUPDownArrows = ARROWS_SHOW_DOWN_BELOW_Y;
						gbClimbID					= 0;
					}
					gbAdjustStanceDiff = -1;
				}
				else if ( iPosDiff > GO_MOVE_TWO && iPosDiff < GO_MOVE_THREE && ubDownDepth >= 2 )
				{
					//guiShowUPDownArrows = ARROWS_SHOW_DOWN_BELOW_GG;
					if ( ubDownDepth == 2 && ubNearLowerLevel )
					{
						guiShowUPDownArrows = ARROWS_SHOW_DOWN_CLIMB;
						gbClimbID					= -1;
					}
					else
					{
						guiShowUPDownArrows = ARROWS_SHOW_DOWN_BELOW_YY;
						gbClimbID					= 0;
					}
					gbAdjustStanceDiff = -2;
				}
				else if ( iPosDiff > GO_MOVE_THREE && ubDownDepth >= 3 )
				{
					//guiShowUPDownArrows = ARROWS_SHOW_DOWN_BELOW_GG;
					if ( ubDownDepth == 3 && ubNearLowerLevel )
					{
						guiShowUPDownArrows = ARROWS_SHOW_DOWN_CLIMB;
						gbClimbID					= -1;
					}
				}
			}
		}
	}

	uiOldShowUPDownArrows = guiShowUPDownArrows;

	return( GAME_SCREEN );
}

UINT32 UIHandleAChangeToConfirmAction( UI_EVENT *pUIEvent )
{
	TacticalActor		*pSoldier;

	if ( GetSoldier( &pSoldier, gusSelectedSoldier ) )
	{
		HandleLeftClickCursor( pSoldier );
	}

	ResetBurstLocations( );

	return( GAME_SCREEN );
}


UINT32 UIHandleCAOnTerrain( UI_EVENT *pUIEvent )
{
	TacticalActor				*pSoldier;
	INT32 usMapPos;

	if( !GetMouseMapPos( &usMapPos) )
	{
		return( GAME_SCREEN );
	}

	if ( GetSoldier( &pSoldier, gusSelectedSoldier ) )
	{
		guiNewUICursor = GetProperItemCursor( gusSelectedSoldier, pSoldier->inventory()[ HANDPOS ].usItem, usMapPos, TRUE );

		UIHandleOnMerc( FALSE );
	}

	return( GAME_SCREEN );
}



void UIHandleMercAttack( TacticalActor *pSoldier , TacticalActor *pTargetSoldier, INT32 usMapPos )
{
	INT32							iHandleReturn;
	INT32							sTargetGridNo;
	INT8							bTargetLevel;
	UINT16							usItem;
	LEVELNODE*						pIntNode = NULL;
	STRUCTURE*						pStructure;
	INT32							sGridNo, sNewGridNo;
	UINT8							ubItemCursor;

	// get cursor
	ubItemCursor	=	GetActionModeCursor( pSoldier );

	OBJECTTYPE* pObj = TacticalActorEquipment::usedWeapon(*pSoldier, &pSoldier->inventory()[HANDPOS]);
	usItem  = TacticalActorEquipment::usedWeaponNumber(*pSoldier, &pSoldier->inventory()[HANDPOS]);

	if ( !(IsJa2TacticalCombatActive()) && pTargetSoldier && Item[ pSoldier->inventory()[ HANDPOS ].usItem ].usItemClass & IC_WEAPON )
	{
		if ( NPCFirstDraw( pSoldier, pTargetSoldier ) )
		{
			// go into turnbased for that person
			DebugAI(AI_MSG_INFO, pSoldier, String("CancelAIAction: UIHandleMercAttack"));
			CancelAIAction( pTargetSoldier, TRUE );
			AddToShouldBecomeHostileOrSayQuoteList( pTargetSoldier->identity().id() );
			//MakeCivHostile( pTargetSoldier, 2 );
			//TriggerNPCWithIHateYouQuote( pTargetSoldier->identity().profile() );
			return;
		}
	}

	if ( pTargetSoldier != NULL )
	{
		sTargetGridNo		= pTargetSoldier->position().gridNo();
		bTargetLevel	= pTargetSoldier->position().level();
		sGridNo = sTargetGridNo;
	}
	else
	{
		// ATE: Check if we are targeting an interactive tile, and adjust gridno accordingly...
		pIntNode = GetCurInteractiveTileGridNoAndStructure(&sGridNo, &pStructure);

		sTargetGridNo = usMapPos;
		bTargetLevel	= (INT8)gsInterfaceLevel;

		if ( pIntNode != NULL )
		{
			// Change gridno....
			sTargetGridNo = sGridNo;
		}
	}

	// In realtime mode we cannot aim. Assume that max allowed aiming levels will be used.
	if ( gTacticalStatus.uiFlags & REALTIME || !( IsJa2TacticalCombatActive() ) )
		pSoldier->aiPlanning().aimTime() = AllowedAimingLevels(pSoldier, sGridNo);
	else
		// Set aim time to one in UI
		pSoldier->aiPlanning().aimTime() = (pSoldier->aiPlanning().shownAimTime() );

	// here, change gridno if we're targeting ourselves....
	if ( pIntNode != NULL	)
	{
		// Are we in the same gridno?
		if ( sGridNo == pSoldier->position().gridNo() && ubItemCursor != AIDCURS && pStructure )
		{
			// Get orientation....
			switch( pStructure->ubWallOrientation )
			{
			case OUTSIDE_TOP_LEFT:
			case INSIDE_TOP_LEFT:

				sNewGridNo = NewGridNo( sGridNo, DirectionInc( SOUTH ) );
				break;

			case OUTSIDE_TOP_RIGHT:
			case INSIDE_TOP_RIGHT:

				sNewGridNo = NewGridNo( sGridNo, DirectionInc( EAST ) );
				break;

			default:
				sNewGridNo = sGridNo;
			}

			// Set target gridno to this one...
			sTargetGridNo = sNewGridNo;

			// now set target cube height
			// CJC says to hardcode this value :)
			pSoldier->targeting().cubeLevel() = 2;
		}
		else
		{
			// ATE: Refine this a bit - if we have nobody as a target...
			if ( pTargetSoldier == NULL )
			{
				sTargetGridNo = sGridNo;
			}
		}
	}

	// Cannot be fire if we are already in a fire animation....
	// this is to stop the shooting trigger/happy duded from contiously pressing fire...
	if ( !(IsJa2TacticalCombatActive()) )
	{
		if ( gAnimControl[ pSoldier->animationPlayback().state() ].uiFlags & ANIM_FIRE )
		{
			return;
		}
	}

	// If in turn-based mode - return to movement
	if ( ( IsJa2TacticalCombatActive() ) )
	{
		// Reset some flags for cont move...
		pSoldier->pathing().finalDestinationGrid() = pSoldier->position().gridNo();
		pSoldier->movement().clearContinuedPath();
		//	guiPendingOverrideEvent = A_CHANGE_TO_MOVE;
	}

	if (pSoldier->attackSelection().weaponMode() == WM_ATTACHED_GL || pSoldier->attackSelection().weaponMode() == WM_ATTACHED_GL_BURST || pSoldier->attackSelection().weaponMode() == WM_ATTACHED_GL_AUTO )
	{
		iHandleReturn = HandleItem( pSoldier, sTargetGridNo, bTargetLevel, GetAttachedGrenadeLauncher(pObj), TRUE );
	}
	else
	{
		iHandleReturn = HandleItem( pSoldier, sTargetGridNo, bTargetLevel, usItem, TRUE );
	}

	if ( iHandleReturn < 0 )
	{
		if ( iHandleReturn == ITEM_HANDLE_RELOADING )
		{
			guiNewUICursor = ACTION_TARGET_RELOADING;
			return;
		}

		if ( iHandleReturn == ITEM_HANDLE_NOROOM )
		{
			ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, pMessageStrings[ MSG_CANT_FIRE_HERE ] );
			return;
		}
	}

	if ( IsJa2TacticalTurnBased() && !( IsJa2TacticalCombatActive() ) )
	{
		HandleUICursorRTFeedback( pSoldier );
	}

	gfUIForceReExamineCursorData = TRUE;
}

void AttackRequesterCallback( UINT8 bExitValue )
{
	const TacticalRequesterCallbackContext callbackContext =
		gRequesterCallbackContext;
	gRequesterCallbackContext.reset();
	TacticalActor* pRequester = nullptr;
	TacticalActor* pTarget = nullptr;
	if( callbackContext.resolve( pRequester, pTarget ) &&
		bExitValue == MSG_BOX_RETURN_YES )
	{
		gTacticalStatus.ubLastRequesterTargetID =
			pTarget->identity().profile();

		UIHandleMercAttack(
			pRequester, pTarget, callbackContext.grid );
	}
}

// SANDRO - added function
void SurgeryRequesterCallback( UINT8 bExitValue )
{
	const TacticalRequesterCallbackContext callbackContext =
		gRequesterCallbackContext;
	gRequesterCallbackContext.reset();
	TacticalActor* pRequester = nullptr;
	TacticalActor* pTarget = nullptr;
	if ( !callbackContext.resolve( pRequester, pTarget ) )
	{
		return;
	}

	if ( bExitValue == 1 || bExitValue == MSG_BOX_RETURN_YES )
	{
		// Flugente: use up a blood bag if we've requested that and boost surgery
		if ( bExitValue == 1 )
		{
			OBJECTTYPE* pObj =
				TacticalActorEquipment::objectWithFlag(*pRequester, BLOOD_BAG );

			if ( pObj )
			{
				// if object is infected, infect the victim
				if ( ( *pObj )[0]->data.sObjectFlag & INFECTED && gGameExternalOptions.fDiseaseContaminatesItems )
					TacticalActorDisease::infect(*pTarget, 0 );
				
				pObj->RemoveObjectsFromStack( 1 );

				if ( pObj->ubNumberOfObjects <= 0 )
				{
					DeleteObj( pObj );
				}

				pRequester->featureFlags().secondaryFlags() |=
					SOLDIER_SURGERY_BOOSTED;
			}
		}

		gTacticalStatus.ubLastRequesterSurgeryTargetID =
			pTarget->identity().id();

		UIHandleMercAttack(
			pRequester, pTarget, callbackContext.grid );
	}
	else if( bExitValue == MSG_BOX_RETURN_NO || bExitValue == 4 )
	{
		gTacticalStatus.ubLastRequesterSurgeryTargetID = NOBODY;

		if (!pTarget->vitals().bleeding() &&
			pTarget->vitals().health() >= OKLIFE)
		{
			ScreenMsg(
				FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK,
				TacticalStr[ CANNOT_NO_NEED_FIRST_AID_STR ],
				pTarget->GetName() );
		}
		else
		{
			UIHandleMercAttack(
				pRequester, pTarget, callbackContext.grid );
		}
	}
}

UINT32 UIHandleCAMercShoot( UI_EVENT *pUIEvent )
{
	INT32 usMapPos;
	TacticalActor				*pSoldier, *pTSoldier = NULL;
	BOOLEAN					fDidRequester = FALSE;

	if ( gusSelectedSoldier != NOBODY )
	{
		if( !GetMouseMapPos( &usMapPos) )
		{
			return( GAME_SCREEN );
		}

		// Get soldier
		if ( GetSoldier( &pSoldier, gusSelectedSoldier )	)
		{
			// Get target guy...
			if ( gfUIFullTargetFound )
			{
				// Get target soldier, if one exists
				pTSoldier =
					GetJa2SoldierRepository().resolve(
						gusUIFullTargetID.i);
			}

			if ( pTSoldier != NULL )
			{
				// If this is one of our own guys.....pop up requiester...
				UINT16 usItem = pSoldier->inventory()[HANDPOS].usItem;
				if ( ( pTSoldier->roster().team() == gbPlayerNum || pTSoldier->roster().team() == MILITIA_TEAM )
					&& Item[ usItem ].usItemClass != IC_MEDKIT 
					&& !ItemIsGascan(usItem)
					&& !ItemIsToolkit(usItem)
					&& !ItemCanBeAppliedToOthers( usItem )
					&& gTacticalStatus.ubLastRequesterTargetID != pTSoldier->identity().profile()
					&& ( pTSoldier->identity().id() != pSoldier->identity().id() ) )
				{
					CHAR16	zStr[200];

					if ( !gRequesterCallbackContext.capture(
							GetJa2TacticalEntityId(*pSoldier),
							GetJa2TacticalEntityId(*pTSoldier),
							usMapPos ) )
					{
						return( GAME_SCREEN );
					}

					fDidRequester = TRUE;

					swprintf( zStr, TacticalStr[ ATTACK_OWN_GUY_PROMPT ], pTSoldier->GetName() );

					DoMessageBox( MSG_BOX_BASIC_STYLE, zStr, GAME_SCREEN, ( UINT8 )MSG_BOX_FLAG_YESNO, AttackRequesterCallback, NULL );
				}
				////////////////////////////////////////////////////////////////////////////////////////////////
				// SANDRO - Should we ask if we really want to do the surgery?
				else if (ItemIsMedicalKit(usItem) && (NUM_SKILL_TRAITS( pSoldier, DOCTOR_NT ) >= gSkillTraitValues.ubDONumberTraitsNeededForSurgery)
					&& (pTSoldier->roster().team() == OUR_TEAM || pTSoldier->roster().team() == MILITIA_TEAM)
					&& (IS_MERC_BODY_TYPE( pTSoldier ) || IS_CIV_BODY_TYPE( pTSoldier )) 
					&& GetGameContext().options().fNewTraitSystem && pTSoldier->vitals().healableInjury() >= 100
					&& pTSoldier->identity().id() != pSoldier->identity().id() && gTacticalStatus.ubLastRequesterSurgeryTargetID != pTSoldier->identity().id() )
				{
					CHAR16	zStr[200];

					if ( !gRequesterCallbackContext.capture(
							GetJa2TacticalEntityId(*pSoldier),
							GetJa2TacticalEntityId(*pTSoldier),
							usMapPos ) )
					{
						return( GAME_SCREEN );
					}
	
					fDidRequester = TRUE;

					INT32 healwithout_bloodbag = pTSoldier->vitals().healableInjury() * ( gSkillTraitValues.ubDOSurgeryHealPercentBase + gSkillTraitValues.ubDOSurgeryHealPercentOnTop * NUM_SKILL_TRAITS( pSoldier, DOCTOR_NT ) ) / 10000;
	
					// Flugente: if we wouldn't really heal anything due to the wound being too small, tell us so
					if ( !pTSoldier->vitals().bleeding() && healwithout_bloodbag <= 0 )
					{
						gRequesterCallbackContext.reset();
						ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, gzLateLocalizedString[19], pTSoldier->GetName( ) );
					}
					else 
					{
						// Flugente: check whether we have a bloodbag we can use
						INT32 healwith_bloodbag = -1;
						if ( gSkillTraitValues.ubDOSurgeryHealPercentBloodbag > 0 && TacticalActorEquipment::objectWithFlag(*pSoldier, BLOOD_BAG ) != NULL )
							healwith_bloodbag = pTSoldier->vitals().healableInjury() * ( gSkillTraitValues.ubDOSurgeryHealPercentBase + gSkillTraitValues.ubDOSurgeryHealPercentBloodbag + gSkillTraitValues.ubDOSurgeryHealPercentOnTop * NUM_SKILL_TRAITS( pSoldier, DOCTOR_NT ) ) / 10000;

						if ( healwith_bloodbag > healwithout_bloodbag )
						{
							if ( pTSoldier->vitals().bleeding() )
								swprintf( zStr, New113Message[MSG113_DO_WE_WANT_SURGERY_FIRST_BLOODBAG], pTSoldier->GetName(), healwithout_bloodbag, healwith_bloodbag );
							else
								swprintf( zStr, New113Message[MSG113_DO_WE_WANT_SURGERY_BLOODBAG], pTSoldier->GetName(), healwithout_bloodbag, healwith_bloodbag );

							wcscpy( gzUserDefinedButton[0], New113Message[MSG113_BLOODBAGOPTIONS_YESSTAR] );
							wcscpy( gzUserDefinedButton[1], New113Message[MSG113_BLOODBAGOPTIONS_YES] );
							wcscpy( gzUserDefinedButton[2], New113Message[MSG113_BLOODBAGOPTIONS_NO] );
							wcscpy( gzUserDefinedButton[3], New113Message[MSG113_BLOODBAGOPTIONS_NO] );
							DoMessageBox( MSG_BOX_BASIC_SMALL_BUTTONS, zStr, GAME_SCREEN, (MSG_BOX_FLAG_GENERIC_FOUR_BUTTONS| MSG_BOX_BUTTONS_HORIZONTAL_ORIENTATION), SurgeryRequesterCallback, NULL );
						}
						else
						{
							if ( pTSoldier->vitals().bleeding() )
								swprintf( zStr, New113Message[MSG113_DO_WE_WANT_SURGERY_FIRST], pTSoldier->GetName(), healwithout_bloodbag );
							else
								swprintf( zStr, New113Message[MSG113_DO_WE_WANT_SURGERY], pTSoldier->GetName(), healwithout_bloodbag );

							DoMessageBox( MSG_BOX_BASIC_STYLE, zStr, GAME_SCREEN, (UINT8)MSG_BOX_FLAG_YESNO, SurgeryRequesterCallback, NULL );
						}
					}
				}
				////////////////////////////////////////////////////////////////////////////////////////////////
			}

			if ( !fDidRequester )
			{
				UIHandleMercAttack( pSoldier, pTSoldier, usMapPos );
			}
		}
	}

	return( GAME_SCREEN );
}


UINT32 UIHandleAEndAction( UI_EVENT *pUIEvent )
{
	TacticalActor		*pSoldier;
	INT16 sTargetXPos, sTargetYPos;
	INT32 usMapPos;

	// Get gridno at this location
	if( !GetMouseMapPos( &usMapPos) )
	{
		return( GAME_SCREEN );
	}

	if ( GetSoldier( &pSoldier, gusSelectedSoldier ) )
	{
		if ( ( gTacticalStatus.uiFlags & REALTIME ) || !( IsJa2TacticalCombatActive() ) )
		{
			if ( gUITargetReady )
			{
				// Move to proper stance + direction!
				// Convert our grid-not into an XY
				ConvertGridNoToXY( usMapPos, &sTargetXPos, &sTargetYPos );

				// UNReady weapon
				if (TryDispatchSetWeaponReadyCommandNow(
						GetJa2TacticalEntityId(*pSoldier),
						static_cast<std::uint8_t>(
							GetDirectionFromXY(
								sTargetXPos, sTargetYPos, pSoldier)),
						false, false))
					gUITargetReady = FALSE;
			}
		}
	}

	return( GAME_SCREEN );
}


UINT32 UIHandleCAEndConfirmAction( UI_EVENT *pUIEvent )
{
	TacticalActor		*pSoldier;

	if ( GetSoldier( &pSoldier, gusSelectedSoldier ) )
	{
		HandleEndConfirmCursor( pSoldier );
	}

	return( GAME_SCREEN );
}


UINT32 UIHandleIOnTerrain( UI_EVENT *pUIEvent )
{
	INT32 usMapPos;

	// Get gridno at this location
	if( !GetMouseMapPos( &usMapPos) )
	{
		return( GAME_SCREEN );
	}

	if ( !UIHandleOnMerc( TRUE ) )
	{
		// Check if dest is OK
		//if ( !NewOKDestination( sMapPos, FALSE ) || IsRoofVisible( sMapPos ) )
		////{
		//	guiNewUICursor = CANNOT_MOVE_UICURSOR;
		//}
		//else
		{
			guiNewUICursor = NORMAL_SNAPUICURSOR;
		}
	}

	return( GAME_SCREEN );
}

UINT32 UIHandleIChangeToIdle( UI_EVENT *pUIEvent )
{
	return( GAME_SCREEN );
}

UINT32 UIHandlePADJAdjustStance( UI_EVENT *pUIEvent )
{
	TacticalActor				*pSoldier;
	UINT8					ubNewStance;

	guiShowUPDownArrows		= ARROWS_HIDE_UP | ARROWS_HIDE_DOWN;

	gfIgnoreScrolling = FALSE;

	if ( gusSelectedSoldier != NOBODY && gbAdjustStanceDiff != 0 )
	{
		// Get soldier
		if ( GetSoldier( &pSoldier, gusSelectedSoldier )	)
		{
			ubNewStance = GetAdjustedAnimHeight( gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight, gbAdjustStanceDiff );

			if ( gbClimbID	== 1 )
			{
				TryDispatchTraverseObstacleCommandNow(
					GetJa2TacticalEntityId(*pSoldier),
					TacticalTraversalKind::ClimbUpRoof );
			}
			else if ( gbClimbID == -1 )
			{
				TryDispatchTraverseObstacleCommandNow(
					GetJa2TacticalEntityId(*pSoldier),
					TacticalTraversalKind::ClimbDownRoof );
			}
			else
			{
				if (TacticalActorConditions::isCowering(*pSoldier))
				{
					TacticalActorAiBehavior::stopCowering(*pSoldier);
					UINT16 usNewState = TacticalActorMobility::transitionStateForStance(*pSoldier, ubNewStance);
					if (gAnimControl[pSoldier->animationPlayback().state()].ubEndHeight != ubNewStance)
						pSoldier->animationIntent().pendingAnimation() = usNewState;
				}
				else
				{
					// Set state to result
					UIHandleSoldierStanceChange(pSoldier->identity().id(), ubNewStance);
				}				
			}

			// Once we have APs, we can safely reset nomove flag!
			// TacticalActorRouteExecution::setOutOfActionPoints(*pSoldier, false);
		}
	}

	return( GAME_SCREEN );
}


UINT8 GetAdjustedAnimHeight( UINT8 ubAnimHeight, INT8 bChange )
{
	UINT8 ubNewAnimHeight = ubAnimHeight;

	if ( ubAnimHeight == ANIM_STAND )
	{
		if ( bChange == -1 )
		{
			ubNewAnimHeight = ANIM_CROUCH;
		}
		if ( bChange == -2 )
		{
			ubNewAnimHeight = ANIM_PRONE;
		}
		if ( bChange == 1 )
		{
			ubNewAnimHeight = 50;
		}
	}
	else if ( ubAnimHeight == ANIM_CROUCH )
	{
		if ( bChange == 1 )
		{
			ubNewAnimHeight = ANIM_STAND;
		}
		if ( bChange == -1 )
		{
			ubNewAnimHeight = ANIM_PRONE;
		}
		if ( bChange == -2 )
		{
			ubNewAnimHeight = 55;
		}
	}
	else if ( ubAnimHeight == ANIM_PRONE )
	{
		if ( bChange == -1 )
		{
			ubNewAnimHeight = 55;
		}
		if ( bChange == 1 )
		{
			ubNewAnimHeight = ANIM_CROUCH;
		}
		if ( bChange == 2 )
		{
			ubNewAnimHeight = ANIM_STAND;
		}
	}

	return( ubNewAnimHeight );
}

void HandleObjectHighlighting( )
{
	TacticalActor				*pSoldier;
	INT32 usMapPos;

	if( !GetMouseMapPos( &usMapPos) )
	{
		return;
	}

	// CHECK IF WE'RE ON A GUY ( EITHER SELECTED, OURS, OR THEIRS
	if ( gfUIFullTargetFound )
	{
		// Get Soldier
		GetSoldier( &pSoldier, gusUIFullTargetID );

		// If an enemy, and in a given mode, highlight
		if ( guiUIFullTargetFlags & ENEMY_MERC	)
		{
			switch( gCurrentUIMode )
			{

			case CONFIRM_MOVE_MODE:
			case MENU_MODE:

				break;

			case MOVE_MODE:
			case CONFIRM_ACTION_MODE:
				//case ACTION_MODE:
			case IDLE_MODE:

				// Set as selected
				//pSoldier->palette().setCurrentShade(
				//	pSoldier->palette().shade(1));
				break;
			}
		}
		else if ( guiUIFullTargetFlags & OWNED_MERC )
		{
			// Check for selected
			pSoldier->palette().setCurrentShade(
				pSoldier->palette().shade(0));
			gfUIDoNotHighlightSelMerc = TRUE;
		}
	}

}


BOOLEAN SelectedMercCanAffordAttack( )
{
	TacticalActor						*pSoldier;
	TacticalActor				*pTargetSoldier;
	INT32 usMapPos;
	INT32 sTargetGridNo;
	INT16							sAPCost;
	UINT8							ubItemCursor;
	UINT16						usInHand;

	if ( gusSelectedSoldier != NOBODY )
	{
		if( !GetMouseMapPos( &usMapPos) )
		{
			return( GAME_SCREEN );
		}

		// Get soldier
		if ( GetSoldier( &pSoldier, gusSelectedSoldier ) )
		{
			// LOOK IN GUY'S HAND TO CHECK LOCATION
			usInHand = pSoldier->inventory()[HANDPOS].usItem;

			// Get cursor value
			ubItemCursor	=	GetActionModeCursor( pSoldier );

			if ( ubItemCursor == INVALIDCURS )
			{
				return( FALSE );
			}

			if ( ubItemCursor == BOMBCURS )
			{
				// Check as...
				if ( EnoughPoints( pSoldier, GetTotalAPsToDropBomb( pSoldier, usMapPos ), 0, TRUE ) )
				{
					return( TRUE );
				}
			}
			else if ( ubItemCursor == REMOTECURS )
			{
				// Check as...
				if ( EnoughPoints( pSoldier, GetAPsToUseRemote( pSoldier ), 0, TRUE ) )
				{
					return( TRUE );
				}
			}
			else
			{
				// Look for a soldier at this position
				if ( gfUIFullTargetFound )
				{
					// GetSoldier
					GetSoldier( &pTargetSoldier, gusUIFullTargetID );
					sTargetGridNo	= pTargetSoldier->position().gridNo();
				}
				else
				{
					sTargetGridNo	= usMapPos;
				}

				sAPCost = CalcTotalAPsToAttack( pSoldier, sTargetGridNo, TRUE, (INT16)(pSoldier->aiPlanning().shownAimTime() ) );

				if ( EnoughPoints( pSoldier, sAPCost, 0, TRUE ) )
				{
					return( TRUE );
				}
				else
				{
					// Play curse....
					TacticalActorBattleSounds::play(*pSoldier,  BATTLE_SOUND_CURSE1 );
				}
			}
		}
	}

	return( FALSE );
}


BOOLEAN SelectedMercCanAffordMove(	)
{
	TacticalActor				*pSoldier;
	UINT16						sAPCost = 0;
	INT32 usMapPos;
	LEVELNODE					*pIntTile;

	// Get soldier
	if ( GetSoldier( &pSoldier, gusSelectedSoldier ) )
	{
		if( !GetMouseMapPos( &usMapPos) )
		{
			return( GAME_SCREEN );
		}

		// IF WE ARE OVER AN INTERACTIVE TILE, GIVE GRIDNO OF POSITION
		pIntTile = GetCurInteractiveTile( );

		if ( pIntTile != NULL )
		{
			// CHECK APS
			if ( EnoughPoints( pSoldier, gsCurrentActionPoints, 0 , TRUE ) )
			{
				return( TRUE );
			}
			else
			{
				return( FALSE );
			}
		}

		// Take the first direction!
		sAPCost = PtsToMoveDirection( pSoldier, (UINT8)guiPathingData[ 0 ] );

		sAPCost += GetAPsToChangeStance( pSoldier, gAnimControl[ pSoldier->movement().mode() ].ubHeight );

		if ( EnoughPoints( pSoldier, sAPCost, 0 , TRUE ) )
		{
			return( TRUE );
		}
		else
		{
			// OK, remember where we were trying to get to.....
			pSoldier->movement().setContinuedPath(usMapPos);
		}
	}

	return( FALSE );
}

void GetMercClimbDirection( SoldierID ubSoldierID, BOOLEAN *pfGoDown, BOOLEAN *pfGoUp )
{
	INT8							bNewDirection;
	TacticalActor				*pSoldier;

	*pfGoDown = FALSE;
	*pfGoUp	= FALSE;

	if ( !GetSoldier( &pSoldier, ubSoldierID ) )
	{
		return;
	}

	// Check if we are close / can climb
	if ( pSoldier->position().level() == 0 )
	{
		// See if we are not in a building!
		if ( FindHeigherLevel( pSoldier, pSoldier->position().gridNo(), pSoldier->position().direction(), &bNewDirection ) )
		{
			*pfGoUp = TRUE;
		}
	}
	// IF we are higher...
	else //if ( pSoldier->position().level() > 0 )
	{
		if ( FindLowerLevel( pSoldier, pSoldier->position().gridNo(), pSoldier->position().direction(), &bNewDirection ) )
		{
			*pfGoDown = TRUE;
		}
	}



}

void RemoveTacticalCursor( )
{
	guiNewUICursor = NO_UICURSOR;
	ErasePath( TRUE );
}

UINT32 UIHandlePOPUPMSG( UI_EVENT *pUIEvent )
{
	return( GAME_SCREEN );
}


UINT32 UIHandleHCOnTerrain( UI_EVENT *pUIEvent )
{
	INT32 usMapPos;
	TacticalActor				*pSoldier;

	if( !GetMouseMapPos( &usMapPos) )
	{
		return( GAME_SCREEN );
	}

	if ( !GetSoldier( &pSoldier, gusSelectedSoldier )	)
	{
		return( GAME_SCREEN );
	}

	// If we are out of breath, no cursor...
	if ( pSoldier->vitals().breath() < OKBREATH && pSoldier->collapseState().tactical() )
	{
		guiNewUICursor = INVALID_ACTION_UICURSOR;
	}
	else
	{		
		if (!TileIsOutOfBounds(gsOverItemsGridNo) && ( usMapPos != gsOverItemsGridNo || gsInterfaceLevel != gsOverItemsLevel ) )
		{
			gsOverItemsGridNo = NOWHERE;
			guiPendingOverrideEvent = A_CHANGE_TO_MOVE;
		}
		else
		{
			guiNewUICursor = NORMALHANDCURSOR_UICURSOR;

			UIHandleInteractiveTilesAndItemsOnTerrain( pSoldier, usMapPos, TRUE, FALSE );
		}
	}
	return( GAME_SCREEN );
}


UINT32 UIHandleHCGettingItem( UI_EVENT *pUIEvent )
{
	guiNewUICursor = NORMAL_FREEUICURSOR;

	return( GAME_SCREEN );
}


UINT32 UIHandleTATalkingMenu( UI_EVENT *pUIEvent )
{
	guiNewUICursor = NORMAL_FREEUICURSOR;

	return( GAME_SCREEN );
}


UINT32 UIHandleEXExitSectorMenu( UI_EVENT *pUIEvent )
{
	guiNewUICursor = NORMAL_FREEUICURSOR;

	return( GAME_SCREEN );
}


UINT32 UIHandleOpenDoorMenu( UI_EVENT *pUIEvent )
{
	guiNewUICursor = NORMAL_FREEUICURSOR;

	return( GAME_SCREEN );
}

void ToggleHandCursorMode( UINT32 *puiNewEvent	)
{
	// Toggle modes
	if ( gCurrentUIMode == HANDCURSOR_MODE )
	{
		*puiNewEvent = A_CHANGE_TO_MOVE;
	}
	else
	{

		*puiNewEvent = M_CHANGE_TO_HANDMODE;
	}
}

void ToggleTalkCursorMode( UINT32 *puiNewEvent	)
{
	// Toggle modes
	if ( gCurrentUIMode == TALKCURSOR_MODE )
	{
		*puiNewEvent	= A_CHANGE_TO_MOVE;
	}
	else
	{
		*puiNewEvent = T_CHANGE_TO_TALKING;
	}
}

void ToggleLookCursorMode( UINT32 *puiNewEvent	)
{
	// Toggle modes
	if ( gCurrentUIMode == LOOKCURSOR_MODE )
	{
		guiPendingOverrideEvent = A_CHANGE_TO_MOVE;
		HandleTacticalUI( );
	}
	else
	{
		guiPendingOverrideEvent = LC_CHANGE_TO_LOOK;
		HandleTacticalUI( );
	}
}


BOOLEAN UIHandleOnMerc( BOOLEAN fMovementMode )
{
	TacticalActor		*pSoldier;
	SoldierID		usSoldierIndex;
	UINT32			uiMercFlags;
	INT32			usMapPos;
	BOOLEAN			fFoundMerc = FALSE;

	if( !GetMouseMapPos( &usMapPos) )
	{
		return( GAME_SCREEN );
	}

	//if ( fMovementMode )
	//{
	//	fFoundMerc			= gfUISelectiveTargetFound;
	//	usSoldierIndex	= gusUISelectiveTargetID;
	//	uiMercFlags			= guiUISelectiveTargetFlags;
	//}
	//else
	{
		fFoundMerc			= gfUIFullTargetFound;
		usSoldierIndex	= gusUIFullTargetID;
		uiMercFlags			= guiUIFullTargetFlags;
	}

	// CHECK IF WE'RE ON A GUY ( EITHER SELECTED, OURS, OR THEIRS
	if ( fFoundMerc )
	{
		// Get Soldier
		GetSoldier( &pSoldier, usSoldierIndex );

		if ( uiMercFlags & OWNED_MERC )
		{
			// ATE: Check if this is an empty vehicle.....
			//if ( OK_ENTERABLE_VEHICLE( pSoldier ) && GetNumberInVehicle( pSoldier->vehicleState().tacticalVehicleId() ) == 0 )
			//{
			//	return( FALSE );
			//}

			// If not unconscious, select
			if ( !( uiMercFlags & UNCONSCIOUS_MERC ) )
			{
				if ( fMovementMode )
				{
					// ERASE PATH
					ErasePath( TRUE );

					// Show cursor with highlight on selected merc
					guiNewUICursor							= NO_UICURSOR;

					// IF selected, do selection one
					if ( ( uiMercFlags & SELECTED_MERC ) )
					{
						// Add highlight to guy in interface.c
						gfUIHandleSelection							= SELECTED_GUY_SELECTION;

						if ( gpItemPointer == NULL )
						{
							// Don't do this unless we want to

							// Check if buddy is stationary!
							if ( gAnimControl[ pSoldier->animationPlayback().state() ].uiFlags & ANIM_STATIONARY || pSoldier->movement().outOfActionPoints() )
							{
								guiShowUPDownArrows							= ARROWS_SHOW_DOWN_BESIDE | ARROWS_SHOW_UP_BESIDE;
							}
						}
					}
					else
					{
						//if ( ( uiMercFlags & ONDUTY_MERC ) && !( uiMercFlags & NOINTERRUPT_MERC ) )
						if ( !( uiMercFlags & NOINTERRUPT_MERC ) )
						{
							// Add highlight to guy in interface.c
							gfUIHandleSelection							= NONSELECTED_GUY_SELECTION;
						}
						else
						{
							gfUIHandleSelection							= ENEMY_GUY_SELECTION;
							gfUIHandleSelectionAboveGuy			= TRUE;
						}
					}
				}
			}

			// If not dead, show above guy!
			if ( !( uiMercFlags & DEAD_MERC ) )
			{
				if ( fMovementMode )
				{
					// ERASE PATH
					ErasePath( TRUE );

					// Show cursor with highlight on selected merc
					guiNewUICursor									= NO_UICURSOR;

					gsSelectedGridNo								= pSoldier->position().gridNo();
					gsSelectedLevel									= pSoldier->position().level();
				}

				gsSelectedGuy										= usSoldierIndex;
				gfUIHandleSelectionAboveGuy			= TRUE;
			}

		}
		else if ( ( ( uiMercFlags & ENEMY_MERC ) || ( uiMercFlags & NEUTRAL_MERC ) ) && ( uiMercFlags & VISIBLE_MERC ) )
		{
			// ATE: If we are a vehicle, let the mouse cursor be a wheel...
			if ( ( OK_ENTERABLE_VEHICLE( pSoldier ) ) )
			{
				return( FALSE );
			}
			else
			{
				if ( fMovementMode )
				{
					// Check if this guy is on the enemy team....
					if ( !pSoldier->aiBehavior().neutral() && (pSoldier->roster().side() != gbPlayerNum ) )
					{
						// anv: don't switch if passengers are blocked from attacking
						if( gusSelectedSoldier != NOBODY )
						{
							TacticalActor *pSelectedSoldier =
								GetJa2SoldierRepository().resolve(
									gusSelectedSoldier.i);
							if (!pSelectedSoldier)
							{
								return FALSE;
							}
							if( pSelectedSoldier->status().flags() & ( SOLDIER_DRIVER | SOLDIER_PASSENGER ) )
							{
								TacticalActor *pVehicle = GetSoldierStructureForVehicle( pSelectedSoldier->deployment().vehicleId() );
								INT8 bSeatIndex = GetSeatIndexFromSoldier( pSelectedSoldier );
								if( gNewVehicle[ pVehicleList[ pSelectedSoldier->deployment().vehicleId() ].ubVehicleType ].VehicleSeats[bSeatIndex].fBlockedShots == TRUE )
								{
									return( FALSE );
								}
							}
						}
						gUIActionModeChangeDueToMouseOver = TRUE;

						guiPendingOverrideEvent = M_CHANGE_TO_ACTION;
						// Return FALSE
						return( FALSE );
					}
					else
					{
						// ERASE PATH
						ErasePath( TRUE );

						// Show cursor with highlight on selected merc
						guiNewUICursor = NO_UICURSOR;
						// Show cursor with highlight
						gfUIHandleSelection = ENEMY_GUY_SELECTION;
						gsSelectedGridNo = pSoldier->position().gridNo();
						gsSelectedLevel = pSoldier->position().level();
					}
				}

				gfUIHandleSelectionAboveGuy = TRUE;
				gsSelectedGuy = usSoldierIndex;
			}
		}
		else
		{
			if ( pSoldier->status().flags() & SOLDIER_VEHICLE )
			{
				return( FALSE );
			}
		}
	}
	else
	{
		gfIgnoreOnSelectedGuy = FALSE;

		return( FALSE );
	}

	return( TRUE );
}

UINT32 UIHandleILoadLevel( UI_EVENT *pUIEvent )
{
	return( INIT_SCREEN );
}

UINT32 UIHandleISoldierDebug( UI_EVENT *pUIEvent )
{
	// Use soldier display pages
	SetDebugRenderHook( (RENDER_HOOK)DebugSoldierPage1, 0 );
	SetDebugRenderHook( (RENDER_HOOK)DebugSoldierPage2, 1 );
	SetDebugRenderHook( (RENDER_HOOK)DebugSoldierPage3, 2 );
	SetDebugRenderHook( (RENDER_HOOK)DebugSoldierPage4, 3 );
	gCurDebugPage = 1;

	return( DEBUG_SCREEN );
}

UINT32 UIHandleILOSDebug( UI_EVENT *pUIEvent )
{
	SetDebugRenderHook( (RENDER_HOOK)DebugStructurePage1, 0 );
	return( DEBUG_SCREEN );
}

UINT32 UIHandleILevelNodeDebug( UI_EVENT *pUIEvent )
{
	SetDebugRenderHook( (RENDER_HOOK)DebugLevelNodePage, 0 );
	return( DEBUG_SCREEN );
}

UINT32 UIHandleIETOnTerrain( UI_EVENT *pUIEvent )
{
	//guiNewUICursor = CANNOT_MOVE_UICURSOR;
	guiNewUICursor = NO_UICURSOR;

	SetCurrentCursorFromDatabase( VIDEO_NO_CURSOR );

	return( GAME_SCREEN );
}


void UIHandleSoldierStanceChange( SoldierID ubSoldierID, INT8	bNewStance )
{
	TacticalActor *pSoldier =
		GetJa2SoldierRepository().resolve(ubSoldierID.i);
	if (!pSoldier)
	{
		return;
	}

	if( pSoldier->status().flags() & ( SOLDIER_DRIVER | SOLDIER_PASSENGER ) )
	{
		pSoldier = GetSoldierStructureForVehicle( pSoldier->deployment().vehicleId() );
	}

	// Is this a valid stance for our position?
	if ( !TacticalActorMobility::isValidStance(*pSoldier, bNewStance ) )
	{
		if ( pSoldier->collapseState().tactical() && pSoldier->vitals().breath() < OKBREATH )
		{
			ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, gzLateLocalizedString[ 4 ], pSoldier->GetName() );
		}
		else if ( pSoldier->status().flags() & SOLDIER_VEHICLE )
		{
			ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, TacticalStr[ VEHICLES_NO_STANCE_CHANGE_STR ] );
		}
		else if ( pSoldier->status().flags() & SOLDIER_ROBOT )
		{
			ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, TacticalStr[ ROBOT_NO_STANCE_CHANGE_STR ] );
		}
		else if ( pSoldier->collapseState().tactical() )
		{
			ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, pMessageStrings[ MSG_CANT_CHANGE_STANCE ], pSoldier->GetName() );
		}
		else
		{
			ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, TacticalStr[ CANNOT_STANCE_CHANGE_STR ], pSoldier->GetName() );
		}

		return;
	}

	// IF turn-based - adjust stance now!
	if ( IsJa2TacticalTurnBasedCombat() )
	{
		pSoldier->animationActivity().turningFromProneMode() = TURNING_FROM_PRONE_OFF;

		// Check if we have enough APS
		if ( SoldierCanAffordNewStance( pSoldier, bNewStance ) )
		{
			// Adjust stance
			if (!TryDispatchChangeStanceCommandNow(
					GetJa2TacticalEntityId(*pSoldier), bNewStance ))
				return;

			pSoldier->pathing().finalDestinationGrid() = pSoldier->position().gridNo();
			pSoldier->movement().clearContinuedPath();

			//dnl ch71 180913 when we go to crouch or prone for now there is no alternative fire mode option
			if (pSoldier->attackSelection().scopeMode() == USE_ALT_WEAPON_HOLD && bNewStance != ANIM_STAND ||
				gGameExternalOptions.ubAllowAlternativeWeaponHolding &&
				pSoldier->inventory()[HANDPOS].exists() &&
				Weapon[pSoldier->inventory()[HANDPOS].usItem].HeavyGun &&
				ItemIsTwoHanded(pSoldier->inventory()[HANDPOS].usItem) &&
				bNewStance == ANIM_STAND)
			{
				(void)TryDispatchCycleScopeModeCommandNow(
					GetJa2TacticalEntityId(*pSoldier),
					TacticalNoTargetGrid);
			}
		}
		else
		{
			return;
		}
	}

	// If realtime- change walking animation!
	if ( ( gTacticalStatus.uiFlags & REALTIME ) || !( IsJa2TacticalCombatActive() ) )
	{
		if (!TryDispatchChangeStanceCommandNow(
				GetJa2TacticalEntityId(*pSoldier), bNewStance ))
			return;

		// sevenfm: switch from alt weapon holding when changing stance in realtime
		if (pSoldier->attackSelection().scopeMode() == USE_ALT_WEAPON_HOLD && bNewStance != ANIM_STAND ||
			gGameExternalOptions.ubAllowAlternativeWeaponHolding &&
			pSoldier->inventory()[HANDPOS].exists() &&
			Weapon[pSoldier->inventory()[HANDPOS].usItem].HeavyGun &&
			ItemIsTwoHanded(pSoldier->inventory()[HANDPOS].usItem) &&
			bNewStance == ANIM_STAND)
		{
			(void)TryDispatchCycleScopeModeCommandNow(
				GetJa2TacticalEntityId(*pSoldier),
				TacticalNoTargetGrid);
		}
	}

	// Set UI value for soldier
	SetUIbasedOnStance( pSoldier, bNewStance );

	gfUIStanceDifferent = TRUE;

	// ATE: If we are providing a service, stop it.
	TacticalActorMedicalServices::cancelProviding(
		*pSoldier,
		false);
	//gfPlotNewMovement	= TRUE;

}

UINT32 UIHandleIETEndTurn( UI_EVENT *pUIEvent )
{
	return( GAME_SCREEN );
}


UINT32 UIHandleIGotoDemoMode( UI_EVENT *pUIEvent )
{
	return( EnterTacticalDemoMode() );
}


UINT32 UIHandleILoadFirstLevel( UI_EVENT *pUIEvent )
{
	gubCurrentScene = 0;
	return( INIT_SCREEN );
}

UINT32 UIHandleILoadSecondLevel( UI_EVENT *pUIEvent )
{
	gubCurrentScene = 1;
	return( INIT_SCREEN );
}

UINT32 UIHandleILoadThirdLevel( UI_EVENT *pUIEvent )
{
	gubCurrentScene = 2;
	return( INIT_SCREEN );
}

UINT32 UIHandleILoadFourthLevel( UI_EVENT *pUIEvent )
{
	gubCurrentScene = 3;
	return( INIT_SCREEN );
}

UINT32 UIHandleILoadFifthLevel( UI_EVENT *pUIEvent )
{
	gubCurrentScene = 4;
	return( INIT_SCREEN );
}


void GetCursorMovementFlags( UINT32 *puiCursorFlags )
{
	INT32 usMapPos;
	INT16		sXPos, sYPos;

	static	BOOLEAN fStationary = FALSE;
	static	UINT16	usOldMouseXPos	= 32000;
	static	UINT16	usOldMouseYPos	= 32000;
	static	INT32  usOldMapPos		  = 32000;

	static	UINT32	uiSameFrameCursorFlags;
	static	UINT32	uiOldFrameNumber = 99999;

	// Check if this is the same frame as before, return already calculated value if so!
	if ( uiOldFrameNumber == guiGameCycleCounter )
	{
		( *puiCursorFlags ) = uiSameFrameCursorFlags;
		return;
	}

	GetMouseMapPos( &usMapPos );
	ConvertGridNoToXY( usMapPos, &sXPos, &sYPos );

	*puiCursorFlags = 0;

	if ( gusMouseXPos != usOldMouseXPos || gusMouseYPos != usOldMouseYPos )
	{
		(*puiCursorFlags ) |= MOUSE_MOVING;

		// IF CURSOR WAS PREVIOUSLY STATIONARY, MAKE THE ADDITIONAL CHECK OF GRID POS CHANGE
		if ( fStationary && usOldMapPos == usMapPos )
		{
			(*puiCursorFlags) |= MOUSE_MOVING_IN_TILE;
		}
		else
		{
			fStationary = FALSE;
			(*puiCursorFlags) |= MOUSE_MOVING_NEW_TILE;
		}

	}
	else
	{
		(*puiCursorFlags) |= MOUSE_STATIONARY;
		fStationary = TRUE;
	}

	usOldMapPos = usMapPos;
	usOldMouseXPos = gusMouseXPos;
	usOldMouseYPos = gusMouseYPos;

	uiOldFrameNumber				= guiGameCycleCounter;
	uiSameFrameCursorFlags	= (*puiCursorFlags);
}

BOOLEAN HandleUIMovementCursor( TacticalActor *pSoldier, UINT32 uiCursorFlags, INT32 usMapPos, UINT32 uiFlags )
{
	BOOLEAN						fSetCursor = FALSE;
	static						SoldierID usTargetID = NOBODY;
	static						BOOLEAN	fTargetFound = FALSE;
	BOOLEAN						fTargetFoundAndLookingForOne = FALSE;

	// Determine if we can afford!
	if ( !EnoughPoints( pSoldier, gsCurrentActionPoints, 0, FALSE ) )
	{
		gfUIDisplayActionPointsInvalid = TRUE;
	}

	// Check if we're stationary
	if ( ( ( gTacticalStatus.uiFlags & REALTIME ) || !( IsJa2TacticalCombatActive() ) ) || ( ( gAnimControl[ pSoldier->animationPlayback().state() ].uiFlags & ANIM_STATIONARY ) || pSoldier->movement().outOfActionPoints() ) || pSoldier->identity().id() >= MAX_NUM_SOLDIERS )
	{
		// If we are targeting a merc for some reason, don't go thorugh normal channels if we are on someone now
		if ( uiFlags == MOVEUI_TARGET_MERCS || uiFlags == MOVEUI_TARGET_MERCSFORAID )
		{
			if ( gfUIFullTargetFound != fTargetFound || usTargetID != gusUIFullTargetID || gfResetUIMovementOptimization )
			{
				gfResetUIMovementOptimization = FALSE;

				// ERASE PATH
				ErasePath( TRUE );

				// Try and get a path right away
				DrawUIMovementPath( pSoldier, usMapPos,  uiFlags );
			}

			// Save for next time...
			fTargetFound = gfUIFullTargetFound;
			usTargetID	= gusUIFullTargetID;

			if ( fTargetFound )
			{
				fTargetFoundAndLookingForOne = TRUE;
			}
		}

		if ( uiFlags == MOVEUI_TARGET_ITEMS )
		{
			gfUIOverItemPool = TRUE;
			gfUIOverItemPoolGridNo = usMapPos;
		}
		else if ( uiFlags == MOVEUI_TARGET_MERCSFORAID )
		{
			// Set values for AP display...
			gfUIDisplayActionPointsCenter = TRUE;
		}

		// IF CURSOR IS MOVING
		if ( ( uiCursorFlags & MOUSE_MOVING ) || gfUINewStateForIntTile )
		{
			// SHOW CURSOR
			fSetCursor = TRUE;

			// IF CURSOR WAS PREVIOUSLY STATIONARY, MAKE THE ADDITIONAL CHECK OF GRID POS CHANGE
			if (	( ( uiCursorFlags & MOUSE_MOVING_NEW_TILE ) && !fTargetFoundAndLookingForOne ) || gfUINewStateForIntTile )
			{
				// ERASE PATH
				ErasePath( TRUE );

				// Reset counter
				RESETCOUNTER( PATHFINDCOUNTER );

				gfPlotNewMovement = TRUE;

			}

			if ( uiCursorFlags & MOUSE_MOVING_IN_TILE )
			{
				gfUIDisplayActionPoints = TRUE;
			}

		}

		if ( uiCursorFlags & MOUSE_STATIONARY )
		{
			// CURSOR IS STATIONARY
			if ( _KeyDown( SHIFT ) && !gfPlotNewMovementNOCOST )
			{
				gfPlotNewMovementNOCOST = TRUE;
				gfPlotNewMovement = TRUE;
			}
			if ( !(_KeyDown( SHIFT ) ) && gfPlotNewMovementNOCOST )
			{
				gfPlotNewMovementNOCOST = FALSE;
				gfPlotNewMovement = TRUE;
			}


			// ONLY DIPSLAY PATH AFTER A DELAY
			if ( COUNTERDONE( PATHFINDCOUNTER ) )
			{
				// Reset counter
				RESETCOUNTER( PATHFINDCOUNTER );

				if ( gfPlotNewMovement	)
				{
					DrawUIMovementPath( pSoldier, usMapPos,  uiFlags );

					gfPlotNewMovement = FALSE;
				}
			}

			fSetCursor = TRUE;

			// DISPLAY POINTS EVEN WITHOUT DELAY
			// ONLY IF GFPLOT NEW MOVEMENT IS FALSE!
			if ( !gfPlotNewMovement )
			{
				if ( gsCurrentActionPoints < 0 || ( (gTacticalStatus.uiFlags & REALTIME) || !(IsJa2TacticalCombatActive() ) ) )
				{
					gfUIDisplayActionPoints = FALSE;
				}
				else
				{
					gfUIDisplayActionPoints = TRUE;

					if ( uiFlags == MOVEUI_TARGET_INTTILES )
					{
						// Set values for AP display...
						gUIDisplayActionPointsOffX = 22;
						gUIDisplayActionPointsOffY = 15;
					}
					if ( uiFlags == MOVEUI_TARGET_BOMB )
					{
						// Set values for AP display...
						gUIDisplayActionPointsOffX = 22;
						gUIDisplayActionPointsOffY = 15;
					}
					else if ( uiFlags == MOVEUI_TARGET_ITEMS )
					{
						// Set values for AP display...
						gUIDisplayActionPointsOffX = 22;
						gUIDisplayActionPointsOffY = 15;
					}
					else
					{
						switch ( pSoldier->movement().mode() )
						{
						case WALKING:
						case WALKING_WEAPON_RDY:
						case WALKING_DUAL_RDY:
						case WALKING_ALTERNATIVE_RDY:

							gUIDisplayActionPointsOffY = 10;
							gUIDisplayActionPointsOffX = 10;
							break;

						case RUNNING:
							gUIDisplayActionPointsOffY = 15;
							gUIDisplayActionPointsOffX = 21;
							break;
						}
					}
				}
			}
		}

	}
	else
	{
		// THE MERC IS MOVING
		// We're moving, erase path, change cursor
		ErasePath( TRUE );

		fSetCursor = TRUE;

	}

	if(pSoldier->fireControl().autofireShots()) //reset the autofire bullet count
	{
		pSoldier->fireControl().autofireLastStep() = FALSE;
		pSoldier->fireControl().autofireShots() = 1;
	}

	return( fSetCursor );
}



INT8 DrawUIMovementPath( TacticalActor *pSoldier, INT32 usMapPos, UINT32 uiFlags )
{
	INT16							sAPCost, sBPCost;
	INT32 sActionGridNo;
	STRUCTURE					*pStructure;
	UINT8							ubDirection;
	//	ITEM_POOL					*pItemPool;
	INT32 sAdjustedGridNo = -1;
	INT32 sIntTileGridNo;
	LEVELNODE					*pIntTile;
	INT8							bReturnCode = 0;
	BOOLEAN						fPlot;
	UINT16							ubMercID;

	if ( IsJa2TacticalTurnBasedCombat() || _KeyDown( SHIFT ) )
	{
		fPlot = PLOT;
	}
	else
	{
		fPlot = NO_PLOT;
	}

	sActionGridNo = usMapPos;
	sAPCost				= 0;

	ErasePath( FALSE );

	// IF WE ARE OVER AN INTERACTIVE TILE, GIVE GRIDNO OF POSITION
	if ( uiFlags == MOVEUI_TARGET_INTTILES )
	{
		// Get structure info for in tile!
		pIntTile = GetCurInteractiveTileGridNoAndStructure( &sIntTileGridNo, &pStructure );

		// We should not have null here if we are given this flag...
		if ( pIntTile != NULL )
		{
			sActionGridNo =	FindAdjacentGridEx( pSoldier, sIntTileGridNo, &ubDirection, NULL, FALSE, TRUE );
			if ( sActionGridNo == -1 )
			{
				sActionGridNo = sIntTileGridNo;
			}
			CalcInteractiveObjectAPs( pSoldier, sIntTileGridNo, pStructure, &sAPCost, &sBPCost ); // SANDRO - added argument
			//sAPCost += UIPlotPath( pSoldier, sActionGridNo, NO_COPYROUTE, PLOT, TEMPORARY, (UINT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current());
			sAPCost += UIPlotPath( pSoldier, sActionGridNo, NO_COPYROUTE, fPlot, TEMPORARY, (UINT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current());

			if ( sActionGridNo != pSoldier->position().gridNo() )
			{
				gfUIHandleShowMoveGrid = TRUE;
				gsUIHandleShowMoveGridLocation = sActionGridNo;
			}

			// Add cost for stance change....
			sAPCost += GetAPsToChangeStance( pSoldier, ANIM_STAND );
		}
		else
		{
			sAPCost += UIPlotPath( pSoldier, sActionGridNo, NO_COPYROUTE, fPlot, TEMPORARY, (UINT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current() );
		}

		//sAPCost += CalculateActionTurningCost(pSoldier, sActionGridNo, sAdjustedGridNo, gfPlotPathEndDirection);
	}
	else if ( uiFlags == MOVEUI_TARGET_WIREFENCE )
	{
		sActionGridNo = FindAdjacentGridEx( pSoldier, usMapPos, &ubDirection, &sAdjustedGridNo, TRUE, FALSE );
		if ( sActionGridNo == -1 )
		{
			sAPCost = 0;
		}
		else
		{
			sAPCost = GetAPsToCutFence( pSoldier );

			sAPCost += UIPlotPath( pSoldier, sActionGridNo, NO_COPYROUTE, fPlot, TEMPORARY, (UINT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current());

			if ( sActionGridNo != pSoldier->position().gridNo() )
			{
				gfUIHandleShowMoveGrid = TRUE;
				gsUIHandleShowMoveGridLocation = sActionGridNo;
			}

			sAPCost += CalculateActionTurningCost(pSoldier, sActionGridNo, sAdjustedGridNo, gfPlotPathEndDirection);
		}
	}
	else if ( uiFlags == MOVEUI_TARGET_JAR )
	{
		sActionGridNo = FindAdjacentGridEx( pSoldier, usMapPos, &ubDirection, &sAdjustedGridNo, TRUE, FALSE );
		if ( sActionGridNo == -1 )
		{
			sActionGridNo = usMapPos;
		}

		sAPCost = GetAPsToUseJar( pSoldier, sActionGridNo );

		sAPCost += UIPlotPath( pSoldier, sActionGridNo, NO_COPYROUTE, fPlot, TEMPORARY, (UINT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current());

		if ( sActionGridNo != pSoldier->position().gridNo() )
		{
			gfUIHandleShowMoveGrid = TRUE;
			gsUIHandleShowMoveGridLocation = sActionGridNo;
		}

		sAPCost += CalculateActionTurningCost(pSoldier, sActionGridNo, sAdjustedGridNo, gfPlotPathEndDirection);
	}
	else if ( uiFlags == MOVEUI_TARGET_CAN )
	{
		// Get structure info for in tile!
		pIntTile = GetCurInteractiveTileGridNoAndStructure( &sIntTileGridNo, &pStructure );

		// We should not have null here if we are given this flag...
		if ( pIntTile != NULL )
		{
			sActionGridNo =	FindAdjacentGridEx( pSoldier, sIntTileGridNo, &ubDirection, NULL, FALSE, TRUE );
			if ( sActionGridNo != -1 )
			{
				sAPCost = GetAPsToUseCan(pSoldier, sActionGridNo);

				sAPCost += UIPlotPath( pSoldier, sActionGridNo, NO_COPYROUTE, fPlot, TEMPORARY, (UINT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current());

				if ( sActionGridNo != pSoldier->position().gridNo() )
				{
					gfUIHandleShowMoveGrid = TRUE;
					gsUIHandleShowMoveGridLocation = sActionGridNo;
				}

				sAPCost += CalculateActionTurningCost(pSoldier, sActionGridNo, sAdjustedGridNo, gfPlotPathEndDirection);
			}
		}
		else
		{
			sAPCost += UIPlotPath( pSoldier, sActionGridNo, NO_COPYROUTE, fPlot, TEMPORARY, (UINT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current() );
		}

	}
	else if ( uiFlags == MOVEUI_TARGET_REPAIR )
	{
		// For repair, check if we are over a vehicle, then get gridnot to edge of that vehicle!
		if ( IsRepairableStructAtGridNo( usMapPos, &ubMercID ) == 2)
		{
			INT32 sNewGridNo;
			UINT8	ubDirection;
			TacticalActor* repairTarget =
				GetJa2SoldierRepository().resolve(ubMercID);
			if (repairTarget)
			{
				sNewGridNo = FindGridNoFromSweetSpotWithStructDataFromSoldier( pSoldier, pSoldier->movement().mode(), 5, &ubDirection, 0, repairTarget );

				if (!TileIsOutOfBounds(sNewGridNo))
				{
					usMapPos = sNewGridNo;
				}
			}
		}

		//shadooow: we need better function for this, it has odd results with vehicles as they occupy 6 tiles now
		sActionGridNo = FindAdjacentGridEx(pSoldier, usMapPos, &ubDirection, &sAdjustedGridNo, TRUE, FALSE);
		if ( sActionGridNo == -1 )
		{
			sActionGridNo = usMapPos;
		}

		sAPCost = GetAPsToBeginRepair( pSoldier );

		sAPCost += UIPlotPath( pSoldier, sActionGridNo, NO_COPYROUTE, fPlot, TEMPORARY, (UINT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current());

		if ( sActionGridNo != pSoldier->position().gridNo() )
		{
			gfUIHandleShowMoveGrid = TRUE;
			gsUIHandleShowMoveGridLocation = sActionGridNo;
		}

		//shadooow: this action is a total mess and needs to look at closely before adding turning cost into action cost prediction
		//sAPCost += CalculateActionTurningCost(pSoldier, sActionGridNo, sAdjustedGridNo, gfPlotPathEndDirection);
	}
	else if ( uiFlags == MOVEUI_TARGET_REFUEL )
	{
		// For repair, check if we are over a vehicle, then get gridnot to edge of that vehicle!
		if ( IsRefuelableStructAtGridNo( usMapPos, &ubMercID ) )
		{
			INT32 sNewGridNo;
			UINT8	ubDirection;
			TacticalActor* refuelTarget =
				GetJa2SoldierRepository().resolve(ubMercID);
			if (refuelTarget)
			{
				sNewGridNo = FindGridNoFromSweetSpotWithStructDataFromSoldier( pSoldier, pSoldier->movement().mode(), 5, &ubDirection, 0, refuelTarget );

				if (!TileIsOutOfBounds(sNewGridNo))
				{
					usMapPos = sNewGridNo;
				}
			}
		}

		//shadooow: we need better function for this, it has odd results with vehicles as they occupy 6 tiles now
		sActionGridNo = FindAdjacentGridEx( pSoldier, usMapPos, &ubDirection, &sAdjustedGridNo, TRUE, FALSE );
		if ( sActionGridNo == -1 )
		{
			sActionGridNo = usMapPos;
		}

		sAPCost = GetAPsToRefuelVehicle( pSoldier );

		sAPCost += UIPlotPath( pSoldier, sActionGridNo, NO_COPYROUTE, fPlot, TEMPORARY, (UINT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current());

		if ( sActionGridNo != pSoldier->position().gridNo() )
		{
			gfUIHandleShowMoveGrid = TRUE;
			gsUIHandleShowMoveGridLocation = sActionGridNo;
		}
		
		//shadooow: this action is a total mess and needs to look at closely before adding turning cost into action cost prediction
		//sAPCost += CalculateActionTurningCost(pSoldier, sActionGridNo, sAdjustedGridNo, gfPlotPathEndDirection);
	}
	else if ( uiFlags == MOVEUI_TARGET_FORTIFICATION )
	{
		sActionGridNo =  FindAdjacentGridEx( pSoldier, usMapPos, &ubDirection, &sAdjustedGridNo, FALSE, FALSE );
		if ( sActionGridNo == -1 )
		{
			sActionGridNo = usMapPos;
		}

		sAPCost = GetAPsForMultiTurnAction( pSoldier, MTA_FORTIFY );
		sAPCost += UIPlotPath( pSoldier, sActionGridNo, NO_COPYROUTE, fPlot, TEMPORARY, (UINT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current());

		if ( sActionGridNo != pSoldier->position().gridNo() )
		{
			gfUIHandleShowMoveGrid = TRUE;
			gsUIHandleShowMoveGridLocation = sActionGridNo;
		}

		sAPCost += CalculateActionTurningCost(pSoldier, sActionGridNo, sAdjustedGridNo, gfPlotPathEndDirection);
	}
	else if ( uiFlags == MOVEUI_TARGET_HANDCUFF )
	{
		sActionGridNo = FindAdjacentGridEx(pSoldier, usMapPos, &ubDirection, &sAdjustedGridNo, TRUE, FALSE);

		if (!TileIsOutOfBounds(sActionGridNo))
		{
			sAPCost = GetAPsToHandcuff(pSoldier, sAdjustedGridNo);

			if (sActionGridNo != pSoldier->position().gridNo())
			{
				sAPCost += UIPlotPath(pSoldier, sActionGridNo, NO_COPYROUTE, fPlot, TEMPORARY, (UINT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current());
				gfUIHandleShowMoveGrid = TRUE;
				gsUIHandleShowMoveGridLocation = sActionGridNo;
			}
			
			sAPCost += CalculateActionTurningCost(pSoldier, sActionGridNo, usMapPos, gfPlotPathEndDirection);
		}
	}
	else if (uiFlags == MOVEUI_TARGET_CAMERA)
	{
		sActionGridNo = FindAdjacentGridEx(pSoldier, usMapPos, &ubDirection, &sAdjustedGridNo, TRUE, FALSE);

		if (!TileIsOutOfBounds(sActionGridNo))
		{
			sAPCost = APBPConstants[AP_CAMERA];

			if (sActionGridNo != pSoldier->position().gridNo())
			{
				sAPCost += UIPlotPath(pSoldier, sActionGridNo, NO_COPYROUTE, fPlot, TEMPORARY, (UINT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current());
				gfUIHandleShowMoveGrid = TRUE;
				gsUIHandleShowMoveGridLocation = sActionGridNo;
			}

			sAPCost += CalculateActionTurningCost(pSoldier, sActionGridNo, sAdjustedGridNo, gfPlotPathEndDirection);
		}
	}
	else if ( uiFlags == MOVEUI_TARGET_APPLYITEM )
	{
		sActionGridNo = FindAdjacentGridEx(pSoldier, usMapPos, &ubDirection, &sAdjustedGridNo, TRUE, FALSE);

		if (!TileIsOutOfBounds(sActionGridNo))
		{
			sAPCost = GetAPsToApplyItem(pSoldier, sActionGridNo);

			sAPCost += UIPlotPath(pSoldier, sActionGridNo, NO_COPYROUTE, fPlot, TEMPORARY, (UINT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current());

			if (sActionGridNo != pSoldier->position().gridNo())
			{
				gfUIHandleShowMoveGrid = TRUE;
				gsUIHandleShowMoveGridLocation = sActionGridNo;
			}

			sAPCost += CalculateActionTurningCost(pSoldier, sActionGridNo, usMapPos, gfPlotPathEndDirection);
		}
	}
	else if ( uiFlags == MOVEUI_TARGET_INTERACTIVEACTION )
	{
		sActionGridNo = FindAdjacentGridEx( pSoldier, usMapPos, &ubDirection, &sAdjustedGridNo, FALSE, TRUE );
		if ( sActionGridNo == -1 )
		{
			sActionGridNo = usMapPos;
		}

		UINT16 structindex;
		UINT16 possibleaction = InteractiveActionPossibleAtGridNo( usMapPos, pSoldier->position().level(), structindex );
		
		sAPCost = GetAPsForInteractiveAction( pSoldier, possibleaction );
		sAPCost += UIPlotPath( pSoldier, sActionGridNo, NO_COPYROUTE, fPlot, TEMPORARY, (UINT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current() );

		if ( sActionGridNo != pSoldier->position().gridNo() )
		{
			gfUIHandleShowMoveGrid = TRUE;
			gsUIHandleShowMoveGridLocation = sActionGridNo;
		}

		//shadooow: merc doesn't turn during this action right now, but once that change uncomment line below
		//sAPCost += CalculateActionTurningCost(pSoldier, sActionGridNo, sAdjustedGridNo, gfPlotPathEndDirection);
	}
	else if ( uiFlags == MOVEUI_TARGET_MERCS )
	{
		// Check if we are on a target
		if ( gfUIFullTargetFound )
		{
			// See if we can get there to stab
			if (pSoldier->identity().bodyType() == BLOODCAT)
			{
				sActionGridNo = FindNextToAdjacentGridEx(pSoldier, usMapPos, &ubDirection, &sAdjustedGridNo, TRUE, FALSE);
			}
			else if (CREATURE_OR_BLOODCAT(pSoldier) && PythSpacesAway(pSoldier->position().gridNo(), usMapPos) > 1)
			{
				sActionGridNo = FindNextToAdjacentGridEx(pSoldier, usMapPos, &ubDirection, &sAdjustedGridNo, TRUE, FALSE);
				if (sActionGridNo == -1)
				{
					sActionGridNo = FindAdjacentGridEx(pSoldier, usMapPos, &ubDirection, &sAdjustedGridNo, TRUE, FALSE);
				}
			}
			else
			{
				// See if we can get there to stab
				sActionGridNo = FindAdjacentGridEx(pSoldier, usMapPos, &ubDirection, &sAdjustedGridNo, TRUE, FALSE, true);
			}
		}
		else
		{
			sAdjustedGridNo = usMapPos;
		}

		if (!TileIsOutOfBounds(sActionGridNo))
		{
			if (sActionGridNo != pSoldier->position().gridNo() )
			{
				sAPCost = UIPlotPath(pSoldier, sActionGridNo, NO_COPYROUTE, fPlot, TEMPORARY, (UINT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current());
				gfUIHandleShowMoveGrid = TRUE;
				gsUIHandleShowMoveGridLocation = sActionGridNo;
			}
			sAPCost += MinAPsToPunch(pSoldier, sAdjustedGridNo);

			sAPCost += CalculateActionTurningCost(pSoldier, sActionGridNo, sAdjustedGridNo, gfPlotPathEndDirection);
		}
	}
	else if ( uiFlags == MOVEUI_TARGET_STEAL )
	{
		// Check if we are on a target
		if ( gfUIFullTargetFound )
		{
			TacticalActor* target =
				GetJa2SoldierRepository().resolve(
					gusUIFullTargetID.i);
			if (!target)
			{
				return bReturnCode;
			}
			sActionGridNo =	FindAdjacentGridEx( pSoldier, target->position().gridNo(), &ubDirection, &sAdjustedGridNo, TRUE, FALSE );
			if ( sActionGridNo == -1 )
			{
				sActionGridNo = sAdjustedGridNo;
			}

			/////////////////////////////////////////////////////////////////////////////////////////
			// CHANGED BY SANDRO - REDUCE AP COST TO STEAL FOR MARTIAL ARTS AND HAND TO HAND NEW TRAITS
			if (target->collapseState().tactical() && gGameExternalOptions.fEnhancedCloseCombatSystem)
			{
				sAPCost += (GetBasicAPsToPickupItem( pSoldier )); // stealing from collapsed soldiers is treated differently
			}
			else if ((HAS_SKILL_TRAIT( pSoldier, MARTIAL_ARTS_NT )) && ( GetGameContext().options().fNewTraitSystem ))
			{
				sAPCost += max( 1, (INT16)(APBPConstants[AP_STEAL_ITEM] *  (100 - gSkillTraitValues.ubMAReducedAPsToSteal * NUM_SKILL_TRAITS( pSoldier, MARTIAL_ARTS_NT )) / 100.0f + 0.5f));
			}
			else
			{
				sAPCost += APBPConstants[AP_STEAL_ITEM];
			}
			/////////////////////////////////////////////////////////////////////////////////////////

			// CJC August 13 2002: take into account stance in AP prediction
			if (!(PTR_STANDING))
			{
				sAPCost += GetAPsToChangeStance( pSoldier, ANIM_STAND );
			}
			sAPCost += UIPlotPath( pSoldier, sActionGridNo, NO_COPYROUTE, fPlot, TEMPORARY, (UINT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current());

			if ( sActionGridNo != pSoldier->position().gridNo() )
			{
				gfUIHandleShowMoveGrid = TRUE;
				gsUIHandleShowMoveGridLocation = sActionGridNo;
			}

			sAPCost += CalculateActionTurningCost(pSoldier, sActionGridNo, sAdjustedGridNo, gfPlotPathEndDirection);
		}
	}
	else if ( uiFlags == MOVEUI_TARGET_BOMB )
	{
		if(ItemIsMine(pSoldier->inventory()[HANDPOS].usItem))
			sAPCost += GetAPsToPlantMine( pSoldier );
		else
			sAPCost += GetAPsToDropBomb( pSoldier );
		sAPCost += UIPlotPath( pSoldier, usMapPos, NO_COPYROUTE, fPlot, TEMPORARY, (UINT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current() );

		gfUIHandleShowMoveGrid = TRUE;
		gsUIHandleShowMoveGridLocation = usMapPos;
	}
	else if ( uiFlags == MOVEUI_TARGET_MERCSFORAID )
	{
		if ( gfUIFullTargetFound )
		{
			TacticalActor* target =
				GetJa2SoldierRepository().resolve(
					gusUIFullTargetID.i);
			if (!target)
			{
				return bReturnCode;
			}
			sActionGridNo =	FindAdjacentGridEx( pSoldier, target->position().gridNo(), &ubDirection, &sAdjustedGridNo, TRUE, FALSE );

			if (!TileIsOutOfBounds(sActionGridNo))
			{

				sAPCost +=
					TacticalActorMedicalSession::
						beginActionPointCost(*pSoldier);
				sAPCost += UIPlotPath(pSoldier, sActionGridNo, NO_COPYROUTE, fPlot, TEMPORARY, (UINT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current());
				if (sActionGridNo != pSoldier->position().gridNo())
				{
					gfUIHandleShowMoveGrid = TRUE;
					gsUIHandleShowMoveGridLocation = sActionGridNo;
				}

				sAPCost += CalculateActionTurningCost(pSoldier, sActionGridNo, sAdjustedGridNo, gfPlotPathEndDirection);
			}
		}
	}
	else if ( uiFlags == MOVEUI_TARGET_ITEMS )
	{
		//if ( GetItemPool( sMapPos, &pItemPool, pSoldier->position().level() ) )
		{
			//if ( ITEMPOOL_VISIBLE( pItemPool ) )
			{
				sActionGridNo = AdjustGridNoForItemPlacement( pSoldier, sActionGridNo );

				if ( pSoldier->position().gridNo() != sActionGridNo )
				{
					sAPCost += UIPlotPath( pSoldier, sActionGridNo, NO_COPYROUTE, fPlot, TEMPORARY, (UINT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current());
					if ( sAPCost != 0 )
					{
						sAPCost += GetBasicAPsToPickupItem( pSoldier ); // SANDRO
					}
				}
				else
				{
					sAPCost += GetBasicAPsToPickupItem( pSoldier ); // SANDRO
				}

				if ( sActionGridNo != pSoldier->position().gridNo() )
				{
					gfUIHandleShowMoveGrid = TRUE;
					gsUIHandleShowMoveGridLocation = sActionGridNo;
				}

			}
		}
	}
	else if ( uiFlags == MOVEUI_TARGET_BLOODBAG )
	{
		sActionGridNo = FindAdjacentGridEx( pSoldier, usMapPos, &ubDirection, &sAdjustedGridNo, FALSE, TRUE );
		if ( sActionGridNo == -1 )
		{
			sActionGridNo = usMapPos;
		}

		sAPCost = GetAPsToFillBloodbag( pSoldier, sActionGridNo );

		sAPCost += UIPlotPath( pSoldier, sActionGridNo, NO_COPYROUTE, fPlot, TEMPORARY, (UINT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current() );

		if ( sActionGridNo != pSoldier->position().gridNo() )
		{
			gfUIHandleShowMoveGrid = TRUE;
			gsUIHandleShowMoveGridLocation = sActionGridNo;
		}

		sAPCost += CalculateActionTurningCost(pSoldier, sActionGridNo, sAdjustedGridNo, gfPlotPathEndDirection);
	}
	else
	{
		sAPCost += UIPlotPath( pSoldier, sActionGridNo, NO_COPYROUTE, fPlot, TEMPORARY, (UINT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current() );
	}

	if ( gTacticalStatus.uiFlags & SHOW_AP_LEFT )
	{
		gsCurrentActionPoints = pSoldier->actionPoints().current() - sAPCost;
	}
	else
	{
		gsCurrentActionPoints = sAPCost;
	}

	return( bReturnCode );
}

// WANNE: Calculate the APs to turn around
INT16 APsToTurnAround(TacticalActor *pSoldier, INT16 sAdjustedGridNo)
{
	INT16 sAPCost = 0;
	BOOLEAN fInitalMove = FALSE;

	// Get the new direction
	UINT8 ubDirection = (UINT8)GetDirectionFromGridNo( sAdjustedGridNo, pSoldier );

	// If new direction is not the same than the old direction
	if ( pSoldier->pathing().desiredDirection() != ubDirection)
	{
		if ( gAnimControl[ pSoldier->animationPlayback().state() ].uiFlags & ( ANIM_BREATH | ANIM_OK_CHARGE_AP_FOR_TURN | ANIM_FIREREADY ) && !fInitalMove && !pSoldier->animationActivity().turningCostWaived() )
		{
			// SANDRO - hey, we have a function for this, why not to use it, huh?
			sAPCost += GetAPsToLook( pSoldier );
			//// Which position has the soldier?
			//switch( gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight )
			//{
			//case ANIM_STAND:
			//	sAPCost += APBPConstants[AP_LOOK_STANDING];
			//	break;
			//case ANIM_CROUCH:
			//	sAPCost += APBPConstants[AP_LOOK_CROUCHED];
			//	break;
			//case ANIM_PRONE:
			//	sAPCost += APBPConstants[AP_LOOK_PRONE];
			//	break;
			//}
		}
	}

	return sAPCost;
}


BOOLEAN UIMouseOnValidAttackLocation( TacticalActor *pSoldier )
{
	UINT16	usInHand;
	BOOLEAN	fGuyHere = FALSE;
	TacticalActor *pTSoldier;
	UINT8	ubItemCursor;
	INT32	usMapPos;

	if ( !GetMouseMapPos( &usMapPos ) )
	{
		return( FALSE );
	}
	TacticalActor* fullTarget = gfUIFullTargetFound
		? GetJa2SoldierRepository().resolve(
			gusUIFullTargetID.i)
		: NULL;

	// LOOK IN GUY'S HAND TO CHECK LOCATION
	usInHand = pSoldier->inventory()[HANDPOS].usItem;

	// Get cursor value
	ubItemCursor	=	GetActionModeCursor( pSoldier );

	if ( ubItemCursor == INVALIDCURS )
	{
		return( FALSE );
	}

	if ( ubItemCursor == WIRECUTCURS )
	{
		if ( IsCuttableWireFenceAtGridNo( usMapPos ) && pSoldier->position().level() == 0 )
		{
			return( TRUE );
		}
		else if (IsStructureDeconstructItem(pSoldier->inventory()[HANDPOS].usItem, usMapPos, pSoldier))
		{
			if (FindStructure(usMapPos, (STRUCTURE_GENERIC | STRUCTURE_WIREFENCE)))
			{
				return(TRUE);
			}
		}
		// Flugente: if there is tripwire here that we know of, allow handling
		else if ( FindWorldItemForTripwireInGridNo( usMapPos, pSoldier->position().level(), TRUE ) != -1 )
		{
			return( TRUE );
		}
		else
		{
			return( FALSE );
		}
	}

	if ( ubItemCursor == REPAIRCURS )
	{
		if ( gfUIFullTargetFound )
		{
			if (!fullTarget)
				return FALSE;
			usMapPos = fullTarget->position().gridNo();
		}

		if ( IsRepairableStructAtGridNo( usMapPos, NULL ) && pSoldier->position().level() == 0 )
		{
			return( TRUE );
		}
		else
		{
			return( FALSE );
		}
	}

	if ( ubItemCursor == REFUELCURS )
	{
		if ( gfUIFullTargetFound )
		{
			if (!fullTarget)
				return FALSE;
			usMapPos = fullTarget->position().gridNo();
		}

		if ( IsRefuelableStructAtGridNo( usMapPos, NULL ) && pSoldier->position().level() == 0 )
		{
			return( TRUE );
		}
		else
		{
			return( FALSE );
		}
	}

	if ( ubItemCursor == FORTICURS )
	{
		if ( gfUIFullTargetFound )
		{
			if (!fullTarget)
				return FALSE;
			usMapPos = fullTarget->position().gridNo();
		}

		if ( pSoldier->position().level() == 0 )
		{
			if ( IsFortificationPossibleAtGridNo( usMapPos ) && IsStructureConstructItem( pSoldier->inventory()[HANDPOS].usItem, usMapPos, pSoldier ) )
			{
				return(TRUE);
			}
			else if ( IsStructureDeconstructItem( pSoldier->inventory()[HANDPOS].usItem, usMapPos, pSoldier ) )
			{
				STRUCTURE* pStruct = FindStructure( usMapPos, (STRUCTURE_GENERIC | STRUCTURE_WIREFENCE) );

				if ( pStruct )
				{
					return(TRUE);
				}
			}
		}

		return( FALSE );
	}

	if ( ubItemCursor == INTERACTIVEACTIONCURS )
	{
		if ( gfUIFullTargetFound )
		{
			if (!fullTarget)
				return FALSE;
			usMapPos = fullTarget->position().gridNo();
		}

		UINT16 structindex;
		UINT16 possibleaction = InteractiveActionPossibleAtGridNo( usMapPos, pSoldier->position().level(), structindex );
		if ( possibleaction )
		{
			return TRUE;
		}

		return FALSE;
	}

	if ( ubItemCursor == HANDCUFFCURS )
	{
		if ( HasItemFlag( (&(pSoldier->inventory()[HANDPOS]))->usItem, HANDCUFFS ) )
		{
			if ( gfUIFullTargetFound )
			{
				if (!fullTarget)
					return FALSE;
				usMapPos = fullTarget->position().gridNo();

				return( TRUE );
			}
		}
				
		return( FALSE );
	}

	if ( ubItemCursor == CAMERACURS )
	{
		if ( HasItemFlag( ( &( pSoldier->inventory()[HANDPOS] ) )->usItem, CAMERA ) && SoldierTo3DLocationLineOfSightTest( pSoldier, usMapPos, gsInterfaceLevel, 0, TRUE, CALC_FROM_WANTED_DIR, TRUE ) )
			return TRUE;

		return FALSE;
	}

	if ( ubItemCursor == BLOODBAGCURS )
	{
		if ( HasItemFlag( ( &( pSoldier->inventory()[HANDPOS] ) )->usItem, EMPTY_BLOOD_BAG ) )
		{
			if ( gfUIFullTargetFound )
			{
				if ( pSoldier->identity().id() != gusUIFullTargetID &&
					fullTarget &&
					TacticalActorConditions::canDonateBlood(*fullTarget) )
					return( TRUE );
			}
		}

		return( FALSE );
	}

	if ( ubItemCursor == SPLINTCURS )
	{
		if ( HasItemFlag( ( &( pSoldier->inventory()[HANDPOS] ) )->usItem, MEDICAL_SPLINT ) )
		{
			if ( gfUIFullTargetFound )
			{
				if ( pSoldier->identity().id() != gusUIFullTargetID &&
					fullTarget && TacticalActorDisease::canReceiveSplint(*fullTarget) )
					return( TRUE );
			}
		}

		return( FALSE );
	}

	if ( ubItemCursor == APPLYITEMCURS )
	{
		if ( ItemCanBeAppliedToOthers( (&(pSoldier->inventory()[HANDPOS]))->usItem ) )
		{
			if ( gfUIFullTargetFound )
			{
				if (!fullTarget)
					return FALSE;
				usMapPos = fullTarget->position().gridNo();

				return( TRUE );
			}
		}
				
		return( FALSE );
	}

	if ( ubItemCursor == BOMBCURS )
	{
		if ( usMapPos == pSoldier->position().gridNo() )
		{
			return( TRUE );
		}

		if ( !NewOKDestination( pSoldier, usMapPos, TRUE, pSoldier->position().level() ) )
		{
			return( FALSE );
		}
	}

	// SEE IF THERE IS SOMEBODY HERE
	if ( fullTarget && ubItemCursor != KNIFECURS )
	{
		fGuyHere = TRUE;

		if ( guiUIFullTargetFlags & SELECTED_MERC && Item[ usInHand ].usItemClass != IC_MEDKIT )
		{
			return( FALSE );
		}
	}

	if ( !CanPlayerUseRocketRifle( pSoldier, TRUE ) )
	{
		return( FALSE );
	}

	if ( Item[ usInHand ].usItemClass == IC_PUNCH )
	{
		if ( !fGuyHere )
		{
			return( FALSE );
		}
	}

	if ( Item[ usInHand ].usItemClass == IC_MEDKIT )
	{
		if ( !fGuyHere )
		{
			return( FALSE );
		}

		// IF a guy's here, chack if they need medical help!
		pTSoldier = fullTarget;

		// If we are a vehicle...
		if ( ( pTSoldier->status().flags() & ( SOLDIER_VEHICLE | SOLDIER_ROBOT ) ) )
		{
			ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, TacticalStr[ CANNOT_DO_FIRST_AID_STR ], pTSoldier->GetName() );
			return( FALSE );
		}

		if ( pSoldier->statistics().medical() == 0 )
		{
			ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, pMessageStrings[ MSG_MERC_HAS_NO_MEDSKILL ], pSoldier->GetName() );
			return( FALSE );
		}

		// SANDRO - doctor with medical bag trying to do the surgery
		if ((NUM_SKILL_TRAITS( pSoldier, DOCTOR_NT ) >= gSkillTraitValues.ubDONumberTraitsNeededForSurgery) && ItemIsMedicalKit(pSoldier->inventory()[ HANDPOS ].usItem) && GetGameContext().options().fNewTraitSystem
			&& (pTSoldier->vitals().health() != pTSoldier->vitals().maximumHealth()) && (pTSoldier->vitals().healableInjury() >= 100))
		{
			// should come a question first if you really want to do the surgery
			return( TRUE );
		}
		else
		{
			if ( pTSoldier->vitals().bleeding() == 0 && pTSoldier->vitals().health() != pTSoldier->vitals().maximumHealth() )
			{
				ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, gzLateLocalizedString[ 19 ], pTSoldier->GetName() );
				return( FALSE );
			}

			if ( pTSoldier->vitals().bleeding() == 0 && pTSoldier->vitals().health() >= OKLIFE )
			{
				ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, TacticalStr[ CANNOT_NO_NEED_FIRST_AID_STR ], pTSoldier->GetName() );
				return( FALSE );
			}
		}
	}

	return( TRUE );
}


BOOLEAN UIOkForItemPickup( TacticalActor *pSoldier, INT32 sGridNo )
{
	INT16							sAPCost;
	ITEM_POOL					*pItemPool;

	sAPCost = GetAPsToPickupItem( pSoldier, sGridNo );

	if ( sAPCost == 0 )
	{
		ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, TacticalStr[ NO_PATH ] );
	}
	else
	{
		if ( GetItemPool( sGridNo, &pItemPool, pSoldier->position().level() ) )
		{
			//if ( !ITEMPOOL_VISIBLE( pItemPool ) )
			{
				//		return( FALSE );
			}
		}

		if ( EnoughPoints( pSoldier, sAPCost, 0, TRUE ) )
		{
			return( TRUE );
		}
	}

	return( FALSE );
}


BOOLEAN SoldierCanAffordNewStance( TacticalActor *pSoldier, UINT8 ubDesiredStance )
{
	INT8		bCurrentHeight;
	UINT8		bAP = 0, bBP = 0;

	bCurrentHeight = ( ubDesiredStance - gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight );

	// Now change to appropriate animation

	// CHRISL: Modify function to include extra cost if wearing a backpack but only while running new inventory system
	switch( bCurrentHeight )
	{
	case ANIM_STAND - ANIM_CROUCH:
		if((UsingNewInventorySystem() == true))
			if(pSoldier->inventory()[BPACKPOCKPOS].exists() == true && !pSoldier->inventory().zipperFlag())
				bAP = bBP = 1;
		bAP += GetAPsCrouch(pSoldier, FALSE);
		bBP += APBPConstants[BP_CROUCH];
		break;
	case ANIM_CROUCH - ANIM_STAND:
		if((UsingNewInventorySystem() == true))
			if(pSoldier->inventory()[BPACKPOCKPOS].exists() == true && !pSoldier->inventory().zipperFlag())
				bAP = bBP = 2;
		bAP += GetAPsCrouch(pSoldier, FALSE);
		bBP += APBPConstants[BP_CROUCH];
		break;
	case ANIM_STAND - ANIM_PRONE:
		if((UsingNewInventorySystem() == true))
			if(pSoldier->inventory()[BPACKPOCKPOS].exists() == true && !pSoldier->inventory().zipperFlag())
				bAP = bBP = 2;
		bAP += GetAPsCrouch(pSoldier, FALSE) + GetAPsProne(pSoldier, FALSE);
		bBP += APBPConstants[BP_CROUCH] + APBPConstants[BP_PRONE];
		break;
	case ANIM_PRONE - ANIM_STAND:
		if((UsingNewInventorySystem() == true))
			if(pSoldier->inventory()[BPACKPOCKPOS].exists() == true && !pSoldier->inventory().zipperFlag())
				bAP = bBP = 4;
		bAP += GetAPsCrouch(pSoldier, FALSE) + GetAPsProne(pSoldier, FALSE);
		bBP += APBPConstants[BP_CROUCH] + APBPConstants[BP_PRONE];
		break;
	case ANIM_CROUCH - ANIM_PRONE:
		if((UsingNewInventorySystem() == true))
			if(pSoldier->inventory()[BPACKPOCKPOS].exists() == true && !pSoldier->inventory().zipperFlag())
				bAP = bBP = 1;
		bAP += GetAPsProne(pSoldier, FALSE);
		bBP += APBPConstants[BP_PRONE];
		break;
	case ANIM_PRONE - ANIM_CROUCH:
		if((UsingNewInventorySystem() == true))
			if(pSoldier->inventory()[BPACKPOCKPOS].exists() == true && !pSoldier->inventory().zipperFlag())
				bAP = bBP = 2;
		bAP += GetAPsProne(pSoldier, FALSE);
		bBP += APBPConstants[BP_PRONE];
		break;

	}

	return ( EnoughPoints( pSoldier, bAP, bBP , TRUE ) );
}

void SetUIbasedOnStance( TacticalActor *pSoldier, INT8 bNewStance )
{
	// Set UI based on our stance!
	switch ( bNewStance )
	{
	case ANIM_STAND:
		pSoldier->movement().mode() = WALKING;
		break;

	case ANIM_CROUCH:
		pSoldier->movement().mode() = SWATTING;
		break;

	case ANIM_PRONE:
		pSoldier->movement().mode() = CRAWLING;
		break;
	}

	// Set UI cursor!

}


void SetMovementModeCursor( TacticalActor *pSoldier )
{
	if ( IsJa2TacticalTurnBasedCombat() )
	{
		if ( ( OK_ENTERABLE_VEHICLE( pSoldier ) ) )
		{
			guiNewUICursor = MOVE_VEHICLE_UICURSOR;
		}
		else
		{
			// Change mouse cursor based on type of movement we want to do
			switch ( pSoldier->movement().mode() )
			{
			case WALKING:
			case WALKING_WEAPON_RDY:
			case WALKING_DUAL_RDY:
			case WALKING_ALTERNATIVE_RDY:
				guiNewUICursor = MOVE_WALK_UICURSOR;
				break;

			case RUNNING:
				guiNewUICursor = gUIUseReverse ? MOVE_WALK_UICURSOR : MOVE_RUN_UICURSOR;
				break;

			case SWATTING:
				///ddd quick fix for losed cursor {
			case SWATTING_WK:
				///ddd quick fix for losed cursor }
			case CROUCHEDMOVE_RIFLE_READY:
			case CROUCHEDMOVE_PISTOL_READY:
			case CROUCHEDMOVE_DUAL_READY:
				guiNewUICursor = MOVE_SWAT_UICURSOR;
				break;

			case CRAWLING:
				guiNewUICursor = MOVE_PRONE_UICURSOR;
				break;
			}
		}
	}

	if ( ( gTacticalStatus.uiFlags & REALTIME ) || !( IsJa2TacticalCombatActive() ) )
	{
		if ( gfUIAllMoveOn )
		{
			guiNewUICursor = ALL_MOVE_REALTIME_UICURSOR;
		}
		else
		{
			//if ( pSoldier->movement().uiMovementFast() )
			//{
			//	BeginDisplayTimedCursor( MOVE_RUN_REALTIME_UICURSOR, 300 );
			//}

			guiNewUICursor = MOVE_REALTIME_UICURSOR;
		}
	}

	guiNewUICursor = GetInteractiveTileCursor( guiNewUICursor, FALSE );

}



void SetConfirmMovementModeCursor( TacticalActor *pSoldier, BOOLEAN fFromMove )
{
	if ( IsJa2TacticalTurnBasedCombat() )
	{
		if ( gfUIAllMoveOn )
		{
			if ( ( OK_ENTERABLE_VEHICLE( pSoldier ) ) )
			{
				guiNewUICursor = ALL_MOVE_VEHICLE_UICURSOR;
			}
			else
			{
				// Change mouse cursor based on type of movement we want to do
				switch ( pSoldier->movement().mode() )
				{
				case WALKING:
				case WALKING_WEAPON_RDY:
				case WALKING_DUAL_RDY:
				case WALKING_ALTERNATIVE_RDY:
					guiNewUICursor = ALL_MOVE_WALK_UICURSOR;
					break;

				case RUNNING:
					guiNewUICursor = ALL_MOVE_RUN_UICURSOR;
					break;

				case SWATTING:
				case SIDE_STEP_CROUCH_RIFLE:
				case SIDE_STEP_CROUCH_PISTOL:
				case SIDE_STEP_CROUCH_DUAL:
				case CROUCHEDMOVE_RIFLE_READY:
				case CROUCHEDMOVE_PISTOL_READY:
				case CROUCHEDMOVE_DUAL_READY:
					guiNewUICursor = ALL_MOVE_SWAT_UICURSOR;
					break;

				case CRAWLING:
					guiNewUICursor = ALL_MOVE_PRONE_UICURSOR;
					break;
				}
			}
		}
		else
		{
			if ( pSoldier->status().flags() & SOLDIER_VEHICLE )
			{
				guiNewUICursor = CONFIRM_MOVE_VEHICLE_UICURSOR;
			}
			else
			{
				// Change mouse cursor based on type of movement we want to do
				switch ( pSoldier->movement().mode() )
				{
				case WALKING:
				case WALKING_WEAPON_RDY:
				case WALKING_DUAL_RDY:
				case WALKING_ALTERNATIVE_RDY:
					guiNewUICursor = CONFIRM_MOVE_WALK_UICURSOR;
					break;

				case RUNNING:
					guiNewUICursor = gUIUseReverse ? CONFIRM_MOVE_WALK_UICURSOR : CONFIRM_MOVE_RUN_UICURSOR;
					break;

				case SWATTING:
					guiNewUICursor = CONFIRM_MOVE_SWAT_UICURSOR;
					break;

				case CRAWLING:
					guiNewUICursor = CONFIRM_MOVE_PRONE_UICURSOR;
					break;
				}
			}
		}
	}

	if ( ( gTacticalStatus.uiFlags & REALTIME ) || !( IsJa2TacticalCombatActive() ) )
	{
		if ( gfUIAllMoveOn )
		{
			if ( gfUIAllMoveOn == 2 )
			{
				BeginDisplayTimedCursor( MOVE_RUN_REALTIME_UICURSOR, 300 );
			}
			else
			{
				guiNewUICursor = ALL_MOVE_REALTIME_UICURSOR;
			}
		}
		else
		{
			if ( TacticalActorMobility::isFastMovement(*pSoldier) && pSoldier->animationPlayback().state() == RUNNING && fFromMove )
			{
				BeginDisplayTimedCursor( MOVE_RUN_REALTIME_UICURSOR, 300 );
			}

			guiNewUICursor = CONFIRM_MOVE_REALTIME_UICURSOR;
		}
	}

	guiNewUICursor = GetInteractiveTileCursor( guiNewUICursor, TRUE );

}

UINT8 gubShowActionPointsInRed = 0;

UINT32 UIHandleLCOnTerrain( UI_EVENT *pUIEvent )
{
	TacticalActor				*pSoldier;
	INT16							sFacingDir, sXPos, sYPos;
	UINT16					usAnimState;

	guiNewUICursor = LOOK_UICURSOR;

	// Get soldier
	if ( !GetSoldier( &pSoldier, gusSelectedSoldier )	)
	{
		return( GAME_SCREEN );
	}

	gfUIDisplayActionPoints = TRUE;

	gUIDisplayActionPointsOffX = 14;
	gUIDisplayActionPointsOffY = 7;


	// Get soldier
	if ( !GetSoldier( &pSoldier, gusSelectedSoldier )	)
	{
		return( GAME_SCREEN );
	}

	GetMouseXY( &sXPos, &sYPos );

	// Get direction from mouse pos
	sFacingDir = GetDirectionFromXY( sXPos, sYPos, pSoldier );

	// Set # of APs
	if ( sFacingDir != pSoldier->position().direction() )
	{
		gsCurrentActionPoints = GetAPsToLook( pSoldier );
		gfUIHandleShowMoveGrid = FALSE;
	}
	else
	{
		if ( pSoldier->attackSelection().scopeMode() == USE_ALT_WEAPON_HOLD && gGameExternalOptions.ubAllowAlternativeWeaponHolding == 3 )
			usAnimState =
				TacticalActorAnimationSelection::pickReady(
					*pSoldier, false, true);
		else
			usAnimState =
				TacticalActorAnimationSelection::pickReady(
					*pSoldier, false, false);

		gsCurrentActionPoints = 0;

		//CHRISL: Why are we doing this?  If we ready a weapon, we spend the AP_CHANGE_TARGET APs, but then if we actually shoot
		//	at someone in our current firing arc, we'll again pay the AP_CHANGE_TARGET cost because it's considered a new tartget.
		//	Should be simply pay the ready weapon cost and only pay the AP_CHANGE_TARGET when we actually aim at a target?
		// Lesh: raise weapon include APs to set weapon towards enemy and APs to aquire/change target
		//if( pSoldier->targeting().lastGridNo() != sXPos + (MAXCOL * sYPos ) )
		//	gsCurrentActionPoints = APBPConstants[AP_CHANGE_TARGET];

		if( usAnimState != INVALID_ANIMATION )
		{
			gsCurrentActionPoints += GetAPsToReadyWeapon( pSoldier, usAnimState );// Madd: removed the next part since it was deducting 2 extra aps that would not be deducted when readying the old way //+ AP_TO_AIM_TILE_IF_GETTING_READY;
		}

		gfUIHandleShowMoveGrid = TRUE;
		gsUIHandleShowMoveGridLocation = sXPos + (MAXCOL * sYPos );

		gubShowActionPointsInRed = 5;
		//gfDisplayFullCountRingBurst = FALSE;
	}

	// Determine if we can afford!
	if ( !EnoughPoints( pSoldier, gsCurrentActionPoints, 0, FALSE ) )
	{
		gfUIDisplayActionPointsInvalid = TRUE;
	}

	//HandleSight( pSoldier, SIGHT_LOOK );

	return( GAME_SCREEN );

}


UINT32 UIHandleLCChangeToLook( UI_EVENT *pUIEvent )
{
	ErasePath( TRUE );

	return( GAME_SCREEN );
}


BOOLEAN MakeSoldierTurn( TacticalActor *pSoldier, INT16 sXPos, INT16 sYPos )
{
	INT16							sFacingDir, sAPCost, sAPCostToReady;
	UINT16							usAnimState;
	INT32							iBPCpst = 0;

	// Make sure the merc is not collapsed!
	if (!(TacticalActorMobility::isValidStance(*pSoldier, ANIM_CROUCH) || TacticalActorMobility::isValidStance(*pSoldier, ANIM_STAND)) && !( pSoldier->status().flags() & ( SOLDIER_DRIVER | SOLDIER_PASSENGER )))
	{
		if ( pSoldier->collapseState().tactical() && pSoldier->vitals().breath() < OKBREATH )
		{
			ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, gzLateLocalizedString[ 4 ], pSoldier->GetName() );
		}

		return FALSE;
	}


	// Get direction from mouse pos
	sFacingDir = GetDirectionFromXY( sXPos, sYPos, pSoldier );

	if ( sFacingDir != pSoldier->position().direction() )
	{
		sAPCost = GetAPsToLook( pSoldier );

		// Check AP cost...
		if ( !EnoughPoints( pSoldier, sAPCost, 0, TRUE ) )
		{
			return( FALSE );
		}

		const SimulationCommandDispatchResult facing =
			TryDispatchSetFacingCommandNow(
				GetJa2TacticalEntityId(*pSoldier),
				static_cast<std::uint8_t>(sFacingDir));
		if (!facing) return FALSE;

		// ATE: make stationary if...
		if ( pSoldier->movement().outOfActionPoints() )
		{
			// arynn : fix lower ready weapons
			//previously "ready weapon" state was being dropped in a couple of cases
			//the fix involves bypassing the reset animation state for the various "ready weapon" types
			//since this is a reset animation function, we should be VERY specific about when and what we dont reset

			UINT16	test;
			test = pSoldier->animationPlayback().state();
			if (!( 	test == AIM_RIFLE_STAND ||	test == AIM_RIFLE_CROUCH ||
					test == AIM_RIFLE_PRONE ||	test == AIM_DUAL_STAND 	 ||
					test == AIM_DUAL_CROUCH ||	test == AIM_DUAL_PRONE
				)) 
			{
				(void)TacticalActorRouteExecution::settleIntoStationaryStance(*pSoldier);
			}// arynn : fix lower ready weapon end_if	
		}

		pSoldier->animationIntent().markTurningFromUi();

		// ATE: Hard-code here previous event to ui busy event...
		guiOldEvent = LA_BEGINUIOURTURNLOCK;

		return( TRUE );
	}
	else
	{
		if ( pSoldier->attackSelection().scopeMode() == USE_ALT_WEAPON_HOLD && gGameExternalOptions.ubAllowAlternativeWeaponHolding == 3 )
			usAnimState =
				TacticalActorAnimationSelection::pickReady(
					*pSoldier, false, true);
		else
			usAnimState =
				TacticalActorAnimationSelection::pickReady(
					*pSoldier, false, false);

		sAPCostToReady = sAPCost = 0;

		// silversurfer: We can't charge AP_CHANGE_TARGET here without also setting pSoldier->targeting().lastGridNo() to the new grid number.
		// Otherwise we'll be charging AP_CHANGE_TARGET over and over because pSoldier->targeting().lastGridNo() will always be -1. But
		// we can't set pSoldier->targeting().lastGridNo() without screwing up CtH calculation and creating an exploit for that.
		//CHRISL: We should only charge AP_CHANGE_TARGET if we're actually pointing at a new target.  Don't charge just
		//	to ready a weapon since we'll charge AP_CHANGE_TARGET when we actually fire.
		/*TacticalActor * pTarget = SimpleFindSoldier( sXPos + (MAXCOL * sYPos ), pSoldier->targeting().level() );

		// Lesh: raise weapon include APs to set weapon towards enemy and APs to aquire/change target
		if( pSoldier->targeting().lastGridNo() != sXPos + (MAXCOL * sYPos ) && pTarget != NULL )
			sAPCost = APBPConstants[AP_CHANGE_TARGET];

		if ( pSoldier->attackSelection().scopeMode() == USE_ALT_WEAPON_HOLD && gGameExternalOptions.ubAllowAlternativeWeaponHolding == 3 )
			sAPCost /= 2;*/

		if( usAnimState != INVALID_ANIMATION )
		{
			sAPCostToReady = GetAPsToReadyWeapon( pSoldier, usAnimState );
		}

		// Check AP cost...
		if ( !EnoughPoints( pSoldier, sAPCost + sAPCostToReady, 0, TRUE ) )
		{
			return( FALSE );
		}

		if( usAnimState != INVALID_ANIMATION )
		{
			const bool alternativeHold =
				pSoldier->attackSelection().scopeMode() == USE_ALT_WEAPON_HOLD &&
				gGameExternalOptions.ubAllowAlternativeWeaponHolding == 3;
			if (!TryDispatchSetWeaponReadyCommandNow(
					GetJa2TacticalEntityId(*pSoldier),
					static_cast<std::uint8_t>(
						GetDirectionFromXY(sXPos, sYPos, pSoldier)),
					true, alternativeHold))
				return( FALSE );
		}

		pSoldier->animationIntent().markTurningFromUi();
		guiOldEvent = LA_BEGINUIOURTURNLOCK;

		// Setting "Last Target"

		//pSoldier->targeting().lastGridNo() = sXPos + (MAXCOL * sYPos);//dnl ch70 160913 when you turn you will lost target, it was always been like that!

		// SANDRO - get BP cost for weapon manipulating
		if ( gGameExternalOptions.ubEnergyCostForWeaponWeight)
			iBPCpst = sAPCost * GetBPCostPer10APsForGunHolding( pSoldier ) / 10;
		else 
			iBPCpst = 0;

		DeductPoints( pSoldier, sAPCost, iBPCpst, AFTERACTION_INTERRUPT );

		return( TRUE );
	}
}


UINT32 UIHandleLCLook( UI_EVENT *pUIEvent )
{
	INT16		sXPos, sYPos;
	TacticalActor	*pSoldier;
	SoldierID	cnt;
	if ( !GetMouseXY( &sXPos, &sYPos ) )
	{
		return( GAME_SCREEN );
	}

	if ( gTacticalStatus.fAtLeastOneGuyOnMultiSelect && !( IsJa2TacticalCombatActive() ) )
	{
		// OK, loop through all guys who are 'multi-selected' and
		cnt = gTacticalStatus.Team[ gbPlayerNum ].bFirstID;
		for ( ; cnt <= gTacticalStatus.Team[ gbPlayerNum ].bLastID; ++cnt )
		{
			pSoldier = GetJa2SoldierRepository().resolve(cnt.i);
			if (!pSoldier)
			{
				continue;
			}
			if ( pSoldier->roster().active() && pSoldier->roster().inSector() )
			{
				if ( pSoldier->status().flags() & SOLDIER_MULTI_SELECTED )
				{
					MakeSoldierTurn( pSoldier, sXPos, sYPos );
				}
			}
		}
	}
	else
	{
		// Get soldier
		if ( !GetSoldier( &pSoldier, gusSelectedSoldier )	)
		{
			return( GAME_SCREEN );
		}

		if ( MakeSoldierTurn( pSoldier, sXPos, sYPos ) )
		{
			// 0verhaul:  Why do we set UI busy for a single soldier but not for a group of selected soldiers?
			//SetUIBusy( pSoldier->identity().id() );
		}
	}
	return( GAME_SCREEN );
}



UINT32 UIHandleTOnTerrain( UI_EVENT *pUIEvent )
{
	TacticalActor		*pSoldier;
	SoldierID		ubTargID;
	UINT32			uiRange;
	INT32			usMapPos;
	BOOLEAN			fValidTalkableGuy = FALSE;
	INT32			sTargetGridNo;

	// Get soldier
	if ( !GetSoldier( &pSoldier, gusSelectedSoldier )	)
	{
		return( GAME_SCREEN );
	}

	if (!GetMouseMapPos( &usMapPos ) )
	{
		return( GAME_SCREEN );
	}

	if( ValidQuickExchangePosition( ) )
	{
		// Do new cursor!
		guiPendingOverrideEvent = M_ON_TERRAIN;
		return( UIHandleMOnTerrain( pUIEvent ) );
	}

	sTargetGridNo = usMapPos;


	UIHandleOnMerc( FALSE );


	//CHECK FOR VALID TALKABLE GUY HERE
	fValidTalkableGuy = IsValidTalkableNPCFromMouse( &ubTargID, FALSE, TRUE, FALSE );

	// USe cursor based on distance
	// Get distance away
	if ( fValidTalkableGuy )
	{
		TacticalActor* target =
			GetJa2SoldierRepository().resolve(ubTargID.i);
		if (target)
		{
			sTargetGridNo = target->position().gridNo();
		}
		else
		{
			fValidTalkableGuy = FALSE;
		}
	}

	uiRange = PythSpacesAway( pSoldier->position().gridNo(), sTargetGridNo );


	if ( uiRange <= NPC_TALK_RADIUS )
	{
		if ( fValidTalkableGuy )
		{
			guiNewUICursor = TALK_A_UICURSOR;
		}
		else
		{
			guiNewUICursor = TALK_NA_UICURSOR;
		}
	}
	else
	{
		if ( fValidTalkableGuy )
		{
			//guiNewUICursor = TALK_OUT_RANGE_A_UICURSOR;
			guiNewUICursor = TALK_A_UICURSOR;
		}
		else
		{
			guiNewUICursor = TALK_OUT_RANGE_NA_UICURSOR;
		}
	}

	if ( fValidTalkableGuy )
	{
		if ( !SoldierTo3DLocationLineOfSightTest( pSoldier, sTargetGridNo,  pSoldier->position().level(), 3, TRUE, CALC_FROM_ALL_DIRS ) )
		{
			//. ATE: Make range far, so we alternate cursors...
			guiNewUICursor = TALK_OUT_RANGE_A_UICURSOR;
		}
	}

	gfUIDisplayActionPoints = TRUE;

	gUIDisplayActionPointsOffX = 8;
	gUIDisplayActionPointsOffY = 3;

	// Set # of APs
	gsCurrentActionPoints = APBPConstants[AP_TALK];

	// Determine if we can afford!
	if ( !EnoughPoints( pSoldier, gsCurrentActionPoints, 0, FALSE ) )
	{
		gfUIDisplayActionPointsInvalid = TRUE;
	}

	if ( !( IsJa2TacticalCombatActive() ) )
	{
		if ( gfUIFullTargetFound )
		{
			PauseRT( TRUE );
		}
		else
		{
			PauseRT( FALSE );
		}
	}

	return( GAME_SCREEN );

}


UINT32 UIHandleTChangeToTalking( UI_EVENT *pUIEvent )
{
	ErasePath( TRUE );

	return( GAME_SCREEN );
}


UINT32 UIHandleLUIOnTerrain( UI_EVENT *pUIEvent )
{
	//guiNewUICursor = NO_UICURSOR;
	//	SetCurrentCursorFromDatabase( VIDEO_NO_CURSOR );

	return( GAME_SCREEN );
}


UINT32 UIHandleLUIBeginLock( UI_EVENT *pUIEvent )
{
	// Don't let both versions of the locks to happen at the same time!
	// ( They are mutually exclusive )!
	UIHandleLAEndLockOurTurn( NULL );

	// The co-op server has no player's interface to lock, and the clock already
	// stands still in turn-based combat. Not every lock is released there (a
	// hidden interrupt leaves it), and a lock left behind holds every save.
	extern BOOLEAN gfDedicatedServer;
	if ( gfDedicatedServer && !is_networked && IsJa2TacticalTurnBasedCombat() )
		return( GAME_SCREEN );

	if ( !gfDisableRegionActive )
	{
		gfDisableRegionActive = TRUE;

		RemoveTacticalCursor( );
		//SetCurrentCursorFromDatabase( VIDEO_NO_CURSOR );

		MSYS_DefineRegion( &gDisableRegion, 0, 0 ,SCREEN_WIDTH, SCREEN_HEIGHT, MSYS_PRIORITY_HIGHEST,
			CURSOR_WAIT, MSYS_NO_CALLBACK, MSYS_NO_CALLBACK );
		// Add region
		MSYS_AddRegion( &gDisableRegion );

		//guiPendingOverrideEvent = LOCKUI_MODE;

		// UnPause time!
		PauseGame();
		LockPauseState( 16 );

	}

	return( GAME_SCREEN );
}

UINT32 UIHandleLUIEndLock( UI_EVENT *pUIEvent )
{
	if ( gfDisableRegionActive )
	{
		gfDisableRegionActive = FALSE;

		// Add region
		MSYS_RemoveRegion( &gDisableRegion );
		RefreshMouseRegions( );

		//SetCurrentCursorFromDatabase( guiCurrentUICursor );

		guiForceRefreshMousePositionCalculation = TRUE;
		UIHandleMOnTerrain( NULL );

		if ( gViewportRegion.uiFlags & MSYS_MOUSE_IN_AREA )
		{
			SetCurrentCursorFromDatabase( gUICursors[ guiNewUICursor ].usFreeCursorName );
		}

		guiPendingOverrideEvent = M_ON_TERRAIN;
		HandleTacticalUI( );

		// ATE: Only if NOT in conversation!
		if ( !( gTacticalStatus.uiFlags & ENGAGED_IN_CONV ) )
		{
			// UnPause time!
			UnLockPauseState();
			UnPauseGame();
		}
	}

	return( GAME_SCREEN );
}


void CheckForDisabledRegionRemove( )
{
	if ( gfDisableRegionActive )
	{
		gfDisableRegionActive = FALSE;

		// Remove region
		MSYS_RemoveRegion( &gDisableRegion );

		UnLockPauseState();
		UnPauseGame();

	}

	if ( gfUserTurnRegionActive )
	{
		gfUserTurnRegionActive = FALSE;

		gfUIInterfaceSetBusy = FALSE;

		// Remove region
		MSYS_RemoveRegion( &gUserTurnRegion );

		UnLockPauseState();
		UnPauseGame();
	}
}

UINT32 UIHandleLAOnTerrain( UI_EVENT *pUIEvent )
{
	//guiNewUICursor = NO_UICURSOR;
	//SetCurrentCursorFromDatabase( VIDEO_NO_CURSOR );

	return( GAME_SCREEN );
}

UINT32 UIHandleChangeToRadio(UI_EVENT *pUIEvent)
{
	ErasePath(TRUE);

	guiNewUICursor = PLACE_REMOTE_GREY_UICURSOR;

	return(GAME_SCREEN);
}

void GetGridNoScreenXY( INT32 sGridNo, INT16 *pScreenX, INT16 *pScreenY )
{
	INT16	sScreenX, sScreenY;
	INT16 sOffsetX, sOffsetY;
	INT16 sTempX_S, sTempY_S;
	INT16	sXPos, sYPos;

	ConvertGridNoToCellXY( sGridNo, &sXPos, &sYPos );

	// Get 'TRUE' merc position
	sOffsetX = sXPos - gsRenderCenterX;
	sOffsetY = sYPos - gsRenderCenterY;

	FromCellToScreenCoordinates( sOffsetX, sOffsetY, &sTempX_S, &sTempY_S );

	sScreenX = ( ( gsVIEWPORT_END_X - gsVIEWPORT_START_X ) /2 ) + (INT16)sTempX_S;
	sScreenY = ( ( gsVIEWPORT_END_Y - gsVIEWPORT_START_Y ) /2 ) + (INT16)sTempY_S;

	// Adjust for offset position on screen
	sScreenX -= gsRenderWorldOffsetX;
	sScreenY -= gsRenderWorldOffsetY;
	sScreenY -=	gpWorldLevelData[ sGridNo ].sHeight;

	// Adjust based on interface level

	// Adjust for render height
	sScreenY += gsRenderHeight;

	// Adjust y offset!
	sScreenY += ( WORLD_TILE_Y/2);

	(*pScreenX) = sScreenX;
	(*pScreenY) = sScreenY;
}


void EndMultiSoldierSelection( BOOLEAN fAcknowledge )
{
	TacticalActor *pSoldier;
	SoldierID	cnt;
	TacticalActor	*pFirstSoldier = NULL;
	BOOLEAN		fSelectedSoldierInBatch = FALSE;


	gTacticalStatus.fAtLeastOneGuyOnMultiSelect = FALSE;


	// OK, loop through all guys who are 'multi-selected' and
	// check if our currently selected guy is among the
	// lucky few.. if not, change to a guy who is...
	cnt = gTacticalStatus.Team[ gbPlayerNum ].bFirstID;
	for ( ; cnt <= gTacticalStatus.Team[ gbPlayerNum ].bLastID; ++cnt )
	{
		pSoldier = GetJa2SoldierRepository().resolve(cnt.i);
		if (!pSoldier)
		{
			continue;
		}
		if ( pSoldier->roster().active() && pSoldier->roster().inSector() )
		{
			if ( pSoldier->status().flags() & SOLDIER_MULTI_SELECTED )
			{
				gTacticalStatus.fAtLeastOneGuyOnMultiSelect = TRUE;

				if ( pSoldier->identity().id() != gusSelectedSoldier && pFirstSoldier == NULL )
				{
					pFirstSoldier = pSoldier;
				}

				if ( pSoldier->identity().id() == gusSelectedSoldier )
				{
					fSelectedSoldierInBatch = TRUE;
				}

				if( !GetGameContext().settings().fOptions[ TOPTION_MUTE_CONFIRMATIONS ] && fAcknowledge )
					TacticalActorBattleSounds::playWithCode(*pSoldier,  BATTLE_SOUND_ATTN1, BATTLE_SND_LOWER_VOLUME );

				if ( pSoldier->assignment().isAsleep() )
				{
					PutMercInAwakeState( pSoldier );
				}
			}
		}
	}

	// If here, select the first guy...
	if ( pFirstSoldier != NULL && !fSelectedSoldierInBatch )
	{
		SelectSoldier( pFirstSoldier->identity().id(), TRUE, TRUE );
	}

}


BOOLEAN StopRubberBandedMercFromMoving(void)
{
	if ( !gTacticalStatus.fAtLeastOneGuyOnMultiSelect || ( IsJa2TacticalCombatActive() ) )
	{
		return FALSE;
	}

	TacticalActor *pSoldier;
	SoldierID	cnt;
	BOOLEAN		fFound = FALSE;

	// OK, loop through all guys who are 'multi-selected' and
	// check if our currently selected guy is among the
	// lucky few.. if not, change to a guy who is...
	cnt = gTacticalStatus.Team[ gbPlayerNum ].bFirstID;
	for ( ; cnt <= gTacticalStatus.Team[ gbPlayerNum ].bLastID; ++cnt )
	{
		pSoldier = GetJa2SoldierRepository().resolve(cnt.i);
		if (!pSoldier)
		{
			continue;
		}
		if ( pSoldier->roster().active() && pSoldier->roster().inSector() )
		{
			if ( pSoldier->status().flags() & SOLDIER_MULTI_SELECTED )
			{
				if (!(gAnimControl[pSoldier->animationPlayback().state()].uiFlags & ANIM_STATIONARY))
				{
					fFound = TRUE;
				}
				TryDispatchStopMovementCommandNow(
					GetJa2TacticalEntityId(*pSoldier));
			}
		}
	}

	return fFound;
}


void EndRubberBanding( )
{
	if ( gRubberBandActive	)
	{
		FreeMouseCursor( TRUE );
		gfIgnoreScrolling = FALSE;

		EndMultiSoldierSelection( TRUE );

		gRubberBandActive = FALSE;
	}
}


BOOLEAN HandleMultiSelectionMove( INT32 sDestGridNo )
{
	TacticalActor *pSoldier;
	SoldierID	cnt;
	BOOLEAN		fAtLeastOneMultiSelect = FALSE;
	BOOLEAN		fMoveFast = FALSE;

	// OK, loop through all guys who are 'multi-selected' and
	// Make them move....

	// Do a loop first to see if the selected guy is told to go fast...
	gfGetNewPathThroughPeople = TRUE;

	cnt = gTacticalStatus.Team[ gbPlayerNum ].bFirstID;
	for ( ; cnt <= gTacticalStatus.Team[ gbPlayerNum ].bLastID; ++cnt )
	{
		pSoldier = GetJa2SoldierRepository().resolve(cnt.i);
		if (!pSoldier)
		{
			continue;
		}
		if ( pSoldier->roster().active() && pSoldier->roster().inSector() )
		{
			if ( pSoldier->status().flags() & SOLDIER_MULTI_SELECTED )
			{
				if ( pSoldier->identity().id() == gusSelectedSoldier )
				{
					fMoveFast = pSoldier->movement().uiMovementFast();
					break;
				}
			}
		}
	}

	// Flugente: we want to ove mercs in formation. In order to achieve this, we need to find their centre gridno.
	// We can then determine their range to this centre, an set as their new gridno the sDestGridNo + this difference
	INT32 lowestX  = 999999;
	INT32 highestX = 0;
	INT32 lowestY  = 999999;
	INT32 highestY = 0;

	cnt = gTacticalStatus.Team[ gbPlayerNum ].bFirstID;
	for ( ; cnt <= gTacticalStatus.Team[ gbPlayerNum ].bLastID; ++cnt )
	{
		pSoldier = GetJa2SoldierRepository().resolve(cnt.i);
		if (!pSoldier)
		{
			continue;
		}
		if ( pSoldier->roster().active() && pSoldier->roster().inSector() )
		{
			if ( pSoldier->status().flags() & SOLDIER_MULTI_SELECTED )
			{
				// update lowest and highest x and y values
				lowestX  = min(lowestX,  pSoldier->position().gridNo() % MAXCOL );
				highestX = max(highestX, pSoldier->position().gridNo() % MAXCOL );
				lowestY  = min(lowestY,  pSoldier->position().gridNo() / MAXCOL );
				highestY = max(highestY, pSoldier->position().gridNo() / MAXCOL );
			}
		}
	}

	// determine center gridno
	INT32 centerX = (highestX + lowestX)/2;
	INT32 centerY = (highestY + lowestY)/2;

	cnt = gTacticalStatus.Team[ gbPlayerNum ].bFirstID;
	for ( ; cnt <= gTacticalStatus.Team[ gbPlayerNum ].bLastID; ++cnt )
	{
		pSoldier = GetJa2SoldierRepository().resolve(cnt.i);
		if (!pSoldier)
		{
			continue;
		}
		if ( pSoldier->roster().active() && pSoldier->roster().inSector() )
		{
			if ( pSoldier->status().flags() & SOLDIER_MULTI_SELECTED )
			{
				// If we can't be controlled, returninvalid...
				if ( pSoldier->status().flags() & SOLDIER_ROBOT )
				{
					if ( !TacticalActorRobotics::canBeControlled(*pSoldier) )
					{
						continue;
					}
				}

				pSoldier->movement().setUiMovementFast(fMoveFast);
				pSoldier->movement().mode() =	TacticalActorMobility::movementStateForCurrentStance(*pSoldier);

				pSoldier->movement().setUiMovementFast(FALSE);

				INT32 sIndividualDestGridNo = sDestGridNo;
				// Flugente: determine offset to current center gridno
				// sevenfm: use SHIFT key to move in formation
				if (_KeyDown(SHIFT) || GetGameContext().settings().fOptions[TOPTION_MERCENARY_FORMATIONS])
				{
					INT32 currentX = pSoldier->position().gridNo() % MAXCOL;
					INT32 currentY = pSoldier->position().gridNo() / MAXCOL;

					INT32 diffX = currentX - centerX;
					INT32 diffY = currentY - centerY;

					sIndividualDestGridNo = sDestGridNo + diffX + MAXCOL * diffY;

					// if we cannot walk to this gridno, move to one nearby
					if ( !IsLocationSittableExcludingPeople( sIndividualDestGridNo, pSoldier->position().level() ) )
					{
						// try to find a fitting gridno nearby, otherwise go to target location
						BOOLEAN found = FALSE;
						for (UINT8 i = 0; i < 10; ++i)
						{
							INT32 rdX = Random(5) - 2;	// -2 : 2
							INT32 rdY = Random(5) - 2;	// -2 : 2

							if ( IsLocationSittableExcludingPeople( sIndividualDestGridNo + rdX + MAXCOL * rdY, pSoldier->position().level() ) )
							{
								found = TRUE;
								sIndividualDestGridNo = sIndividualDestGridNo + rdX + MAXCOL * rdY;
								break;
							}
						}
						if ( !found )
							sIndividualDestGridNo = sDestGridNo;
					}
				}

				const SimulationCommandDispatchResult movement =
					TryDispatchMoveToGridCommandNow(
						GetJa2TacticalEntityId(*pSoldier),
						sIndividualDestGridNo, pSoldier->movement().mode(),
						gUIUseReverse != FALSE,
						pSoldier->movement().outOfActionPoints() != FALSE);
				if ( movement )
				{
					TacticalActorBattleSounds::playWithCode(*pSoldier,  BATTLE_SOUND_OK1, BATTLE_SND_LOWER_VOLUME );
					fAtLeastOneMultiSelect = TRUE;
				}
				else if (movement.status ==
					SimulationCommandDispatchStatus::Discarded)
				{
					ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, TacticalStr[ NO_PATH_FOR_MERC ], pSoldier->GetName() );
				}
			}
		}
	}
	gfGetNewPathThroughPeople = FALSE;

	return( fAtLeastOneMultiSelect );
}


void ResetMultiSelection( )
{
	// OK, loop through all guys who are 'multi-selected' and
	// Make them move....
	SoldierID cnt = gTacticalStatus.Team[ gbPlayerNum ].bFirstID;
	for ( ; cnt <= gTacticalStatus.Team[ gbPlayerNum ].bLastID; ++cnt )
	{
		TacticalActor *pSoldier =
			GetJa2SoldierRepository().resolve(cnt.i);
		if ( pSoldier && pSoldier->roster().active() && pSoldier->roster().inSector() )
		{
			if ( pSoldier->status().flags() & SOLDIER_MULTI_SELECTED )
			{
				pSoldier->status().flags() &= (~SOLDIER_MULTI_SELECTED );
			}
		}
	}

	gTacticalStatus.fAtLeastOneGuyOnMultiSelect = FALSE;
}



UINT32 UIHandleRubberBandOnTerrain( UI_EVENT *pUIEvent )
{
	TacticalActor *pSoldier;
	SoldierID	cnt;
	INT16		sScreenX, sScreenY;
	INT32		iTemp;
	SGPRect		aRect;
	BOOLEAN		fAtLeastOne = FALSE;

	guiNewUICursor = NO_UICURSOR;
	//SetCurrentCursorFromDatabase( VIDEO_NO_CURSOR );

	gRubberBandRect.iRight	= gusMouseXPos;
	gRubberBandRect.iBottom	= gusMouseYPos;

	// Copy into temp rect
	memcpy( &aRect, &gRubberBandRect, sizeof( gRubberBandRect ) );

	if ( aRect.iRight < aRect.iLeft )
	{
		iTemp = aRect.iLeft;
		aRect.iLeft	= aRect.iRight;
		aRect.iRight = iTemp;
	}


	if ( aRect.iBottom < aRect.iTop )
	{
		iTemp = aRect.iTop;
		aRect.iTop		= aRect.iBottom;
		aRect.iBottom = iTemp;
	}

	// ATE:Check at least for one guy that's in point!
	cnt = gTacticalStatus.Team[ gbPlayerNum ].bFirstID;
	for ( ; cnt <= gTacticalStatus.Team[ gbPlayerNum ].bLastID; ++cnt )
	{
		pSoldier = GetJa2SoldierRepository().resolve(cnt.i);
		if (!pSoldier)
		{
			continue;
		}
		// Check if this guy is OK to control....
		if ( OK_CONTROLLABLE_MERC( pSoldier ) && !( pSoldier->status().flags() & ( SOLDIER_VEHICLE | SOLDIER_PASSENGER | SOLDIER_DRIVER ) ) )
		{
			// Get screen pos of gridno......
			GetGridNoScreenXY( pSoldier->position().gridNo(), &sScreenX, &sScreenY );

			// ATE: If we are in a hiehger interface level, subttrasct....
			if ( gsInterfaceLevel == 1 )
			{
				sScreenY -= 50;
			}

			if ( IsPointInScreenRect( sScreenX, sScreenY, &aRect ) )
			{
				fAtLeastOne = TRUE;
			}
		}
	}

	if ( !fAtLeastOne )
	{
		return( GAME_SCREEN );
	}

	// ATE: Now loop through our guys and see if any fit!
	cnt = gTacticalStatus.Team[ gbPlayerNum ].bFirstID;
	for ( ; cnt <= gTacticalStatus.Team[ gbPlayerNum ].bLastID; ++cnt )
	{
		pSoldier = GetJa2SoldierRepository().resolve(cnt.i);
		if (!pSoldier)
		{
			continue;
		}
		// Check if this guy is OK to control....
		if ( OK_CONTROLLABLE_MERC( pSoldier ) && !( pSoldier->status().flags() & ( SOLDIER_VEHICLE | SOLDIER_PASSENGER | SOLDIER_DRIVER ) ) )
		{
			if ( !_KeyDown( ALT ) )
			{
				pSoldier->status().flags() &= (~SOLDIER_MULTI_SELECTED );
			}

			// Get screen pos of gridno......
			GetGridNoScreenXY( pSoldier->position().gridNo(), &sScreenX, &sScreenY );

			// ATE: If we are in a hiehger interface level, subttrasct....
			if ( gsInterfaceLevel == 1 )
			{
				sScreenY -= 50;
			}

			if ( IsPointInScreenRect( sScreenX, sScreenY, &aRect ) )
			{
				// Adjust this guy's flag...
				pSoldier->status().flags() |= SOLDIER_MULTI_SELECTED;
			}
		}
	}

	return( GAME_SCREEN );
}


UINT32 UIHandleJumpOverOnTerrain( UI_EVENT *pUIEvent )
{
	TacticalActor *pSoldier;
	INT32 usMapPos;

	// Here, first get map screen
	if ( !GetSoldier( &pSoldier, gusSelectedSoldier )	)
	{
		return( GAME_SCREEN );
	}

	if (!GetMouseMapPos( &usMapPos ) )
	{
		return( GAME_SCREEN );
	}

	if ( !IsValidJumpLocation( pSoldier, usMapPos, FALSE ) )
	{
		guiPendingOverrideEvent = M_ON_TERRAIN;
		return( GAME_SCREEN );
	}

	// Display APs....
	gsCurrentActionPoints = GetAPsToJumpOver( pSoldier );

	gfUIDisplayActionPoints		= TRUE;
	gfUIDisplayActionPointsCenter = TRUE;

	guiNewUICursor = JUMP_OVER_UICURSOR;

	return( GAME_SCREEN );
}


UINT32 UIHandleJumpOver( UI_EVENT *pUIEvent )
{
	TacticalActor *pSoldier;
	INT32 usMapPos;

	// Here, first get map screen
	if ( !GetSoldier( &pSoldier, gusSelectedSoldier )	)
	{
		return( GAME_SCREEN );
	}

	if (!GetMouseMapPos( &usMapPos ) )
	{
		return( GAME_SCREEN );
	}

	if ( !IsValidJumpLocation( pSoldier, usMapPos, FALSE ) )
	{
		return( GAME_SCREEN );
	}

	SetUIBusy( pSoldier->identity().id() );
	BeginJumpTo( *pSoldier, usMapPos );

	return( GAME_SCREEN );
}

void BeginJumpTo( TacticalActor& soldier, INT32 usMapPos )
{
	TacticalActor *const pSoldier = &soldier;
	UINT8				ubDirection;

	// OK, Start jumping!
	// Remove any previous actions
	pSoldier->pendingAction().clearAction();

	// Get direction to goto....
	ubDirection = GetDirectionFromGridNo( usMapPos, pSoldier );

	pSoldier->animationActivity().turningCostWaived() = TRUE;
	// sevenfm: if soldier is prone, change to standing
	if (gAnimControl[pSoldier->animationPlayback().state()].ubEndHeight == ANIM_PRONE)
		UIHandleSoldierStanceChange(pSoldier->identity().id(), ANIM_CROUCH);
	// sevenfm: first change to stationary
	(void)TacticalActorRouteExecution::settleIntoStationaryStance(*pSoldier);
	(void)TacticalActorOrientation::setDesiredDirection(*pSoldier, ubDirection);
	pSoldier->animationActivity().turningUntilDone() = TRUE;
	// ATE: Reset flag to go back to prone...
	//pSoldier->flags.fTurningFromPronePosition = TURNING_FROM_PRONE_OFF;
	if (SpacesAway(pSoldier->position().gridNo(), usMapPos) == 3 )
		pSoldier->animationIntent().pendingAnimation() = LONG_JUMP;
	else
		pSoldier->animationIntent().pendingAnimation() = JUMP_OVER_BLOCKING_PERSON;
}

UINT32 UIHandleLABeginLockOurTurn( UI_EVENT *pUIEvent )
{
	// Don't let both versions of the locks to happen at the same time!
	// ( They are mutually exclusive )!
	UIHandleLUIEndLock( NULL );

	// The co-op server has no player's interface here either. An order makes its
	// merc the selected one for a moment (a theft, a search), and the lock taken
	// then would stay: whoever is selected later is not the one who releases it.
	extern BOOLEAN gfDedicatedServer;
	if ( gfDedicatedServer && !is_networked && IsJa2TacticalTurnBasedCombat() )
		return( GAME_SCREEN );

	if ( !gfUserTurnRegionActive )
	{
		gfUserTurnRegionActive = TRUE;

		gfUIInterfaceSetBusy = TRUE;
		guiUIInterfaceBusyTime = GetJA2Clock( );

		//guiNewUICursor = NO_UICURSOR;
		//SetCurrentCursorFromDatabase( VIDEO_NO_CURSOR );

		MSYS_DefineRegion( &gUserTurnRegion, 0, 0 ,SCREEN_WIDTH, SCREEN_HEIGHT, MSYS_PRIORITY_HIGHEST,
			CURSOR_WAIT, MSYS_NO_CALLBACK, MSYS_NO_CALLBACK );
		// Add region
		MSYS_AddRegion( &gUserTurnRegion );

		//guiPendingOverrideEvent = LOCKOURTURN_UI_MODE;

		ErasePath( TRUE );

		// Pause time!
		PauseGame();
		LockPauseState( 17 );
	}

	return( GAME_SCREEN );
}

UINT32 UIHandleLAEndLockOurTurn( UI_EVENT *pUIEvent )
{
	if ( gfUserTurnRegionActive )
	{
		gfUserTurnRegionActive = FALSE;

		gfUIInterfaceSetBusy = FALSE;

		// Add region
		MSYS_RemoveRegion( &gUserTurnRegion );
		RefreshMouseRegions( );
		//SetCurrentCursorFromDatabase( guiCurrentUICursor );

		gfPlotNewMovement = TRUE;

		guiForceRefreshMousePositionCalculation = TRUE;
		UIHandleMOnTerrain( NULL );

		if ( gViewportRegion.uiFlags & MSYS_MOUSE_IN_AREA )
		{
			SetCurrentCursorFromDatabase( gUICursors[ guiNewUICursor ].usFreeCursorName );
		}
		guiPendingOverrideEvent = M_ON_TERRAIN;
		HandleTacticalUI( );

		// sevenfm: stop muzzle flash in InternalReduceAttackBusyCount instead
		//TurnOffTeamsMuzzleFlashes( gbPlayerNum );

		// UnPause time!
		UnLockPauseState();
		UnPauseGame();
	}

	return( GAME_SCREEN );
}



BOOLEAN IsValidTalkableNPCFromMouse( SoldierID *pubSoldierID, BOOLEAN fGive, BOOLEAN fAllowMercs, BOOLEAN fCheckCollapsed )
{
	// Check if there is a guy here to talk to!
	if ( gfUIFullTargetFound )
	{
		*pubSoldierID = gusUIFullTargetID;
		return( IsValidTalkableNPC( gusUIFullTargetID, fGive, fAllowMercs, fCheckCollapsed ) );
	}

	return( FALSE );
}


BOOLEAN IsValidTalkableNPC( SoldierID ubSoldierID, BOOLEAN fGive, BOOLEAN fAllowMercs, BOOLEAN fCheckCollapsed )
{
	TacticalActor *pSoldier =
		GetJa2SoldierRepository().resolve(ubSoldierID.i);
	BOOLEAN			fValidGuy = FALSE;
	if (!pSoldier)
	{
		return FALSE;
	}

	if ( gusSelectedSoldier != NOBODY )
	{
		TacticalActor* selectedSoldier =
			GetJa2SoldierRepository().resolve(
				gusSelectedSoldier.i);
		if ( !selectedSoldier || AM_A_ROBOT( selectedSoldier ) )
		{
			return( FALSE );
		}
	}

	// CHECK IF ACTIVE!
	if ( !pSoldier->roster().active() )
	{
		return( FALSE );
	}

	// CHECK IF DEAD
	if( pSoldier->vitals().health() == 0 )
	{
		return( FALSE );
	}

	if ( pSoldier->collapseState().tactical() && fCheckCollapsed )
	{
		return( FALSE );
	}

	if ( pSoldier->status().flags() & SOLDIER_VEHICLE )
	{
		return( FALSE );
	}

	// IF BAD GUY - CHECK VISIVILITY
	if ( pSoldier->roster().team() != gbPlayerNum )
	{
		if ( pSoldier->awareness().visibility() == -1 && !(gTacticalStatus.uiFlags&SHOW_ALL_MERCS) )
		{
			return( FALSE	);
		}
	}

	if ( pSoldier->identity().profile() != NO_PROFILE && ( gMercProfiles[pSoldier->identity().profile()].Type == PROFILETYPE_RPC ||
		gMercProfiles[pSoldier->identity().profile()].Type == PROFILETYPE_NPC ) && !RPC_RECRUITED( pSoldier ) && !AM_AN_EPC( pSoldier ) )
	{
		fValidGuy = TRUE;
	}

	// Check for EPC...
	// A dedicated server has no cursor: an order to talk to them is what the talk
	// cursor asks for.
	extern BOOLEAN gfDedicatedServer;
	if ( pSoldier->identity().profile() != NO_PROFILE && ( gCurrentUIMode == TALKCURSOR_MODE || fGive || gfDedicatedServer ) && AM_AN_EPC( pSoldier ) )
	{
		fValidGuy = TRUE;
	}

	// ATE: We can talk to our own teammates....
	if ( pSoldier->roster().team() == gbPlayerNum && fAllowMercs	)
	{
		fValidGuy = TRUE;
	}

	if ( GetCivType( pSoldier ) != CIV_TYPE_NA && !fGive )
	{
		fValidGuy = TRUE;
	}

	// Alright, let's do something special here for robot...
	if ( pSoldier->status().flags() & SOLDIER_ROBOT )
	{
		if ( fValidGuy == TRUE && !fGive )
		{
			// Can't talk to robots!
			fValidGuy = FALSE;
		}
	}

	// OK, check if they are stationary or not....
	// Do some checks common to all..
	if ( fValidGuy )
	{
		if ( ( gAnimControl[ pSoldier->animationPlayback().state() ].uiFlags & ANIM_MOVING ) && !(IsJa2TacticalCombatActive() ) )
		{
			return( FALSE );
		}

		return( TRUE );
	}

	return( FALSE );
}


// What one of our own answers when somebody talks to them.
static void SayTeammatesQuote( TacticalActor *pTSoldier )
{
	UINT8							ubQuoteNum;
	UINT8							ubDiceRoll;

	const CampaignMercenaryPolicy mercenaryPolicy(
		GetGameContext().capabilities());
	if ( mercenaryPolicy.isProfile(
			pTSoldier->identity().profile(),
			CampaignProfileCode::Role::Dimitri) )
	{
		ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, gzLateLocalizedString[ 32 ], pTSoldier->GetName() );
		return;
	}

	// Randomize quote to use....

	// If buddy had a social trait...
	if ( gMercProfiles[ pTSoldier->identity().profile() ].bAttitude != ATT_NORMAL )
	{
		ubDiceRoll = (UINT8)Random( 3 );
	}
	else
	{
		ubDiceRoll = (UINT8)Random( 2 );
	}

	// If we are a PC, only use 0
	if ( pTSoldier->employment().mercenaryType() == MERC_TYPE__PLAYER_CHARACTER )
	{
		ubDiceRoll = 0;
	}

	switch( ubDiceRoll )
	{
	case 0:

		ubQuoteNum = QUOTE_NEGATIVE_COMPANY;
		break;

	case 1:

		if ( QuoteExp[ pTSoldier->identity().profile() ].QuoteExpPassingDislike )
		{
			ubQuoteNum = QUOTE_PASSING_DISLIKE;
		}
		else
		{
			ubQuoteNum = QUOTE_NEGATIVE_COMPANY;
		}
		break;

	case 2:

		ubQuoteNum = QUOTE_SOCIAL_TRAIT;
		break;

	default:

		ubQuoteNum = QUOTE_NEGATIVE_COMPANY;
		break;
	}
	if ( !mercenaryPolicy.usesUnfinishedBusinessRules() &&
		mercenaryPolicy.isProfile(
			pTSoldier->identity().profile(),
			CampaignProfileCode::Role::Ira) )
	{
		ubQuoteNum = QUOTE_PASSING_DISLIKE;
	}
	TacticalCharacterDialogue( pTSoldier, ubQuoteNum );
}

std::wstring TalkToTeammate( TacticalActor &merc, TacticalActor &teammate )
{
	CHAR16 words[ 256 ] = {};
	if ( &merc != &teammate && !SoldierToSoldierLineOfSightTest( &merc, &teammate, TRUE, CALC_FROM_ALL_DIRS ) )
		swprintf( words, TacticalStr[ NO_LOS_TO_TALK_TARGET ], merc.GetName(), teammate.GetName() );
	else if ( teammate.collapseState().tactical() )
		swprintf( words, gzLateLocalizedString[ 21 ], teammate.GetName() );
	else
		SayTeammatesQuote( &teammate );
	return words;
}

BOOLEAN HandleTalkInit(	)
{
	INT16						sAPCost;
	TacticalActor				*pSoldier, *pTSoldier;
	UINT32						uiRange;
	INT32 usMapPos;
	INT32							sGoodGridNo;
	UINT8							ubNewDirection;
	INT32 sActionGridNo;
	UINT8							ubDirection;
	UINT32							commandRange; //lal

	// Get soldier
	if ( !GetSoldier( &pSoldier, gusSelectedSoldier )	)
	{
		return( FALSE );
	}

	if (!GetMouseMapPos( &usMapPos ) )
	{
		return( FALSE );
	}

	// Check if there is a guy here to talk to!
	if ( gfUIFullTargetFound )
	{
		// Is he a valid NPC?
		if ( IsValidTalkableNPC( gusUIFullTargetID, FALSE, TRUE, FALSE ) )
		{
			GetSoldier( &pTSoldier, gusUIFullTargetID );

			if ( pTSoldier->identity().id() != pSoldier->identity().id() )
			{
				if ( !(( pTSoldier->roster().team() == MILITIA_TEAM ) && ( CheckIfRadioIsEquipped() )) ) //lal
				{
					// Check LOS!
					//if ( !SoldierTo3DLocationLineOfSightTest( pSoldier, pTSoldier->sGridNo,  pTSoldier->position().level(), 3, TRUE, CALC_FROM_ALL_DIRS ) )
					if (!SoldierToSoldierLineOfSightTest(pSoldier, pTSoldier, TRUE, CALC_FROM_ALL_DIRS))
					{
						if ( pTSoldier->identity().profile() != NO_PROFILE )
						{
							if (zHiddenNames[pTSoldier->identity().profile()].Hidden == TRUE)
								ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, gzLateLocalizedString[ 45 ], pSoldier->GetName() );
							else
								ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, TacticalStr[ NO_LOS_TO_TALK_TARGET ], pSoldier->GetName(), pTSoldier->GetName() );
						}
						else
						{
							ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, gzLateLocalizedString[ 45 ], pSoldier->GetName() );
						}
						return( FALSE );
					}
				}
			}

			if ( pTSoldier->collapseState().tactical() )
			{
				ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, gzLateLocalizedString[ 21 ], pTSoldier->GetName() );
				return( FALSE );
			}

			// If Q on, turn off.....
			if ( GetCurrentScreen() == DEBUG_SCREEN )
			{
				gfExitDebugScreen = TRUE;
			}

			// ATE: if our own guy...
			if ( pTSoldier->roster().team() == gbPlayerNum && !AM_AN_EPC( pTSoldier ) )
			{
				SayTeammatesQuote( pTSoldier );

				return( FALSE );
			}

			// Check distance
			uiRange = PythSpacesAway( pSoldier->position().gridNo(), usMapPos );

			// Double check path
			if ( GetCivType( pTSoldier ) != CIV_TYPE_NA )
			{
				// ATE: If one is already active, just remove it!
				if ( ShutDownQuoteBoxIfActive( ) )
				{
					return( FALSE );
				}
			}

			//lal
			if ( pTSoldier->roster().team() == MILITIA_TEAM )
				commandRange = TACTICAL_RANGE;
			else
				commandRange = NPC_TALK_RADIUS;

			if ( ( uiRange > commandRange ) && ( !CheckIfRadioIsEquipped() ) ) //lal
			{
				if( IsJa2TacticalTurnBasedCombat() )
				{
					return( FALSE );
				}
				else
				{
					// First get an adjacent gridno....
					sActionGridNo =	FindAdjacentGridEx( pSoldier, pTSoldier->position().gridNo(), &ubDirection, NULL, FALSE, TRUE );

					if ( sActionGridNo == -1 )
					{
						ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, TacticalStr[ NO_PATH ] );
						return( FALSE );
					}

					if ( UIPlotPath( pSoldier, sActionGridNo, NO_COPYROUTE, FALSE, TEMPORARY, (UINT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current() ) == 0 )
					{
						ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, TacticalStr[ NO_PATH ] );
						return( FALSE );
					}

					// Walk up and talk to buddy....
					gfNPCCircularDistLimit = TRUE;
					sGoodGridNo = FindGridNoFromSweetSpotWithStructData( pSoldier, pSoldier->movement().mode(), pTSoldier->position().gridNo(), (NPC_TALK_RADIUS-1), &ubNewDirection, TRUE );
					gfNPCCircularDistLimit = FALSE;

					// First calculate APs and validate...
					sAPCost = APBPConstants[AP_TALK];
					//sAPCost += UIPlotPath( pSoldier, sGoodGridNo, NO_COPYROUTE, FALSE, TEMPORARY, (UINT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current() );

					// Check AP cost...
					if ( !EnoughPoints( pSoldier, sAPCost, 0, TRUE ) )
					{
						return( FALSE );
					}

					(void)TryDispatchApproachConversationCommandNow(
						GetJa2TacticalEntityId(*pSoldier),
						GetJa2TacticalEntityId(*pTSoldier),
						sGoodGridNo,
						pSoldier->movement().mode(),
						pSoldier->movement().outOfActionPoints() != FALSE);

					return( FALSE );
				}
			}
			else
			{
				sAPCost = APBPConstants[AP_TALK];

				// Check AP cost...
				if ( !EnoughPoints( pSoldier, sAPCost, 0, TRUE ) )
				{
					return( FALSE );
				}

				if (!TryDispatchStartConversationCommandNow(
						GetJa2TacticalEntityId(*pSoldier),
						GetJa2TacticalEntityId(*pTSoldier)))
				{
					return( FALSE );
				}
			}

			if ( GetCivType( pTSoldier ) != CIV_TYPE_NA )
			{
				return( FALSE );
			}
			else
			{
				return( TRUE );
			}
		}
	}

	return( FALSE );
}



void SetUIBusy( SoldierID ubID )
{
	if ( IsJa2TacticalTurnBasedCombat() && ( GetJa2TacticalCurrentTeam() == gbPlayerNum ) )
	{
		if ( gusSelectedSoldier == ubID )
		{
			guiPendingOverrideEvent	= LA_BEGINUIOURTURNLOCK;
			HandleTacticalUI( );
		}
	}
}

void UnSetUIBusy( SoldierID ubID )
{
	if ( gfUserTurnRegionActive && IsJa2TacticalTurnBasedCombat() && ( GetJa2TacticalCurrentTeam() == gbPlayerNum ) )
	{
		{
			if ( !gTacticalStatus.fUnLockUIAfterHiddenInterrupt )
			{
				if ( gusSelectedSoldier == ubID && (GetJa2TacticalCurrentTeam() == OUR_TEAM || !is_networked))// now that mp
				{
					guiPendingOverrideEvent	= LA_ENDUIOUTURNLOCK;
					HandleTacticalUI( );

					// Set grace period...
					gTacticalStatus.uiTactialTurnLimitClock = GetJA2Clock( );
				}
			}
			// player getting control back so reset all muzzle flashes
		}
	}
}


void BeginDisplayTimedCursor( UINT32 uiCursorID, UINT32 uiDelay )
{
	gfDisplayTimerCursor = TRUE;
	guiTimerCursorID		= uiCursorID;
	guiTimerLastUpdate	= GetJA2Clock( );
	guiTimerCursorDelay	= uiDelay;
}



INT8 UIHandleInteractiveTilesAndItemsOnTerrain( TacticalActor *pSoldier, INT32 usMapPos, BOOLEAN fUseOKCursor, BOOLEAN fItemsOnlyIfOnIntTiles )
{
	ITEM_POOL					*pItemPool;
	BOOLEAN						fSetCursor;
	UINT32						uiCursorFlags;
	LEVELNODE					*pIntTile;
	static BOOLEAN		fOverPool = FALSE;
	static BOOLEAN		fOverEnemy = FALSE;
	INT32 sActionGridNo;
	INT32 sIntTileGridNo;
	BOOLEAN						fContinue = TRUE;
	STRUCTURE					*pStructure = NULL;
	BOOLEAN						fPoolContainsHiddenItems = FALSE;
	TacticalActor		*pTSoldier;
	
	if ( gfResetUIItemCursorOptimization )
	{
		gfResetUIItemCursorOptimization = FALSE;
		fOverPool = FALSE;
		fOverEnemy = FALSE;
	}

	GetCursorMovementFlags( &uiCursorFlags );

	// Default gridno to mouse pos
	sActionGridNo = usMapPos;

	// Look for being on a merc....
	// Steal.....
	UIHandleOnMerc( FALSE );

	gfBeginVehicleCursor = FALSE;

	// If we are a passenger or driver just show an ?
	if ( ( pSoldier->status().flags() & ( SOLDIER_VEHICLE | SOLDIER_DRIVER | SOLDIER_PASSENGER )) )
	{
		// unless we are over our own vehicle, then we can call vehicle menu
		if( gfUIFullTargetFound )
		{
			pTSoldier =
				GetJa2SoldierRepository().resolve(
					gusUIFullTargetID.i);
			if( pTSoldier &&
				pSoldier->deployment().vehicleId() == pTSoldier->vehicleState().tacticalVehicleId() )
			{
				guiNewUICursor = ENTER_VEHICLE_UICURSOR;
				return( 1 );
			}
		}
		guiNewUICursor = INVALID_ACTION_UICURSOR;
		return( 0 );
	}

	if ( gfUIFullTargetFound	)
	{
		pTSoldier =
			GetJa2SoldierRepository().resolve(
				gusUIFullTargetID.i);
		if (!pTSoldier)
		{
			return 0;
		}

		// anv: added condition - make sure we won't put vehicle in another vehicle
		if ( OK_ENTERABLE_VEHICLE( pTSoldier ) && pTSoldier->awareness().visibility() != -1 && !( pSoldier->status().flags() & ( SOLDIER_DRIVER | SOLDIER_PASSENGER | SOLDIER_VEHICLE ) ) )
		//if ( OK_ENTERABLE_VEHICLE( pTSoldier ) && pTSoldier->awareness().visibility() != -1 )
		{
			// grab number of occupants in vehicles
			if ( fItemsOnlyIfOnIntTiles )
			{
				if ( !OKUseVehicle( pTSoldier->identity().profile() ) )
				{
					// Set UI CURSOR....
					guiNewUICursor = CANNOT_MOVE_UICURSOR;

					gfBeginVehicleCursor = TRUE;
					return( 1 );
				}
				else
				{
					if ( GetNumberInVehicle( pTSoldier->vehicleState().tacticalVehicleId() ) == 0 )
					{
						// Set UI CURSOR....
						guiNewUICursor = ENTER_VEHICLE_UICURSOR;

						gfBeginVehicleCursor = TRUE;
						return( 1 );
					}
				}
			}
			else
			{
				// Set UI CURSOR....
				guiNewUICursor = ENTER_VEHICLE_UICURSOR;
				return( 1 );
			}
		}

		if ( !fItemsOnlyIfOnIntTiles )
		{
			if ( ( guiUIFullTargetFlags & ENEMY_MERC ) && !( guiUIFullTargetFlags & UNCONSCIOUS_MERC ) )
			{
				if ( !fOverEnemy )
				{
					fOverEnemy = TRUE;
					gfPlotNewMovement = TRUE;
				}

				//Set UI CURSOR
				if ( fUseOKCursor || ( IsJa2TacticalTurnBasedCombat() ) )
				{
					guiNewUICursor = OKHANDCURSOR_UICURSOR;
				}
				else
				{
					guiNewUICursor = NORMALHANDCURSOR_UICURSOR;
				}

				fSetCursor =	HandleUIMovementCursor( pSoldier, uiCursorFlags, sActionGridNo, MOVEUI_TARGET_STEAL );

				// Display action points
				gfUIDisplayActionPoints = TRUE;

				// Determine if we can afford!
				if ( !EnoughPoints( pSoldier, gsCurrentActionPoints, 0, FALSE ) )
				{
					gfUIDisplayActionPointsInvalid = TRUE;
				}

				return( 0 );
			}
		}
	}

	if ( fOverEnemy )
	{
		ErasePath( TRUE );
		fOverEnemy = FALSE;
		gfPlotNewMovement = TRUE;
	}

	// If we are over an interactive struct, adjust gridno to this....
	pIntTile											= ConditionalGetCurInteractiveTileGridNoAndStructure( &sIntTileGridNo , &pStructure, FALSE );
	gpInvTileThatCausedMoveConfirm = pIntTile;

	if ( pIntTile != NULL )
	{
		sActionGridNo = sIntTileGridNo;
	}

	// Check if we are over an item pool
	if ( GetItemPool( sActionGridNo, &pItemPool, pSoldier->position().level() ) )
	{
		// If we want only on int tiles, and we have no int tiles.. ignore items!
		if ( fItemsOnlyIfOnIntTiles && pIntTile == NULL	)
		{

		}
		else if ( fItemsOnlyIfOnIntTiles && pIntTile != NULL && ( pStructure->fFlags & STRUCTURE_HASITEMONTOP ) )
		{
			// if in this mode, we don't want to automatically show hand cursor over items on strucutres
		}
		//else if ( pIntTile != NULL && ( pStructure->fFlags & ( STRUCTURE_SWITCH | STRUCTURE_ANYDOOR ) ) )
		else if ( pIntTile != NULL && ( pStructure->fFlags & ( STRUCTURE_SWITCH ) ) )
		{
			// We don't want switches messing around with items ever!
		}
		else if ( ( pIntTile != NULL && ( pStructure->fFlags & ( STRUCTURE_ANYDOOR ) ) ) && ( sActionGridNo != usMapPos || fItemsOnlyIfOnIntTiles ) )
		{
			// Next we look for if we are over a door and if the mouse position is != base door position, ignore items!
		}
		else
		{
			fPoolContainsHiddenItems = DoesItemPoolContainAnyHiddenItems( pItemPool );

			// Adjust this if we have not visited this gridno yet...
			if ( fPoolContainsHiddenItems )
			{
				if ( !( gpWorldLevelData[ sActionGridNo ].uiFlags & MAPELEMENT_REVEALED ) )
				{
					fPoolContainsHiddenItems = FALSE;
				}
			}

			if ( ITEMPOOL_VISIBLE( pItemPool ) || fPoolContainsHiddenItems )
			{

				if ( !fOverPool )
				{
					fOverPool = TRUE;
					gfPlotNewMovement = TRUE;
				}

				//Set UI CURSOR
				if ( fUseOKCursor || ( IsJa2TacticalTurnBasedCombat() ) )
				{
					guiNewUICursor = OKHANDCURSOR_UICURSOR;
				}
				else
				{
					guiNewUICursor = NORMALHANDCURSOR_UICURSOR;
				}

				fSetCursor =	HandleUIMovementCursor( pSoldier, uiCursorFlags, sActionGridNo, MOVEUI_TARGET_ITEMS );

				// Display action points
				gfUIDisplayActionPoints = TRUE;

				if ( gsOverItemsGridNo == sActionGridNo )
				{
					gfPlotNewMovement = TRUE;
				}

				// Determine if we can afford!
				if ( !EnoughPoints( pSoldier, gsCurrentActionPoints, 0, FALSE ) )
				{
					gfUIDisplayActionPointsInvalid = TRUE;
				}

				fContinue = FALSE;
			}
		}
	}

	if ( fContinue )
	{
		// Try interactive tiles now....
		if ( pIntTile != NULL )
		{
			if ( fOverPool )
			{
				ErasePath( TRUE );
				fOverPool = FALSE;
				gfPlotNewMovement = TRUE;
			}

			HandleUIMovementCursor( pSoldier, uiCursorFlags, usMapPos, MOVEUI_TARGET_INTTILES );

			//Set UI CURSOR
			guiNewUICursor = GetInteractiveTileCursor( guiNewUICursor, fUseOKCursor	);
		}
		else
		{
			if ( !fItemsOnlyIfOnIntTiles )
			{
				// Let's at least show where the merc will walk to if they go here...
				if ( !fOverPool )
				{
					fOverPool = TRUE;
					gfPlotNewMovement = TRUE;
				}

				fSetCursor =	HandleUIMovementCursor( pSoldier, uiCursorFlags, sActionGridNo, MOVEUI_TARGET_ITEMS );

				// Display action points
				gfUIDisplayActionPoints = TRUE;

				// Determine if we can afford!
				if ( !EnoughPoints( pSoldier, gsCurrentActionPoints, 0, FALSE ) )
				{
					gfUIDisplayActionPointsInvalid = TRUE;
				}
			}
		}
	}
	
	if ( pIntTile == NULL )
	{
		return( 0 );
	}
	else
	{
		return( 1 );
	}
}


void	HandleTacticalUILoseCursorFromOtherScreen( )
{
	SetUICursor( 0 );

	gfTacticalForceNoCursor = TRUE;

	ErasePath( TRUE );

	HandleRegisteredScreen(GAME_SCREEN);

	gfTacticalForceNoCursor = FALSE;

	SetUICursor( guiCurrentUICursor );
}


BOOLEAN SelectedGuyInBusyAnimation( )
{
	TacticalActor *pSoldier;

	if ( gusSelectedSoldier != NOBODY )
	{
		pSoldier =
			GetJa2SoldierRepository().resolve(
				gusSelectedSoldier.i);
		if (!pSoldier)
		{
			return FALSE;
		}

		if ( pSoldier->animationPlayback().state() == LOB_ITEM ||
			pSoldier->animationPlayback().state() == THROW_ITEM ||
			//<SB> crouch throwing
			pSoldier->animationPlayback().state() == THROW_ITEM_CROUCHED ||
			//<SB> crouch throwing
			pSoldier->animationPlayback().state() == PICKUP_ITEM ||
			pSoldier->animationPlayback().state() == DROP_ITEM ||
			pSoldier->animationPlayback().state() == OPEN_DOOR ||
			pSoldier->animationPlayback().state() == OPEN_STRUCT ||
			pSoldier->animationPlayback().state() == OPEN_STRUCT ||
			pSoldier->animationPlayback().state() == END_OPEN_DOOR ||
			pSoldier->animationPlayback().state() == END_OPEN_LOCKED_DOOR ||
			pSoldier->animationPlayback().state() == ADJACENT_GET_ITEM ||
			pSoldier->animationPlayback().state() == ADJACENT_GET_ITEM_CROUCHED ||
			pSoldier->animationPlayback().state() == DROP_ADJACENT_OBJECT ||

			pSoldier->animationPlayback().state() == OPEN_DOOR_CROUCHED ||
			pSoldier->animationPlayback().state() == BEGIN_OPENSTRUCT_CROUCHED ||
			pSoldier->animationPlayback().state() == CLOSE_DOOR_CROUCHED ||
			pSoldier->animationPlayback().state() == OPEN_DOOR_CROUCHED ||
			pSoldier->animationPlayback().state() == OPEN_STRUCT_CROUCHED ||
			pSoldier->animationPlayback().state() == END_OPENSTRUCT_CROUCHED ||
			pSoldier->animationPlayback().state() == END_OPEN_DOOR_CROUCHED ||
			pSoldier->animationPlayback().state() == END_OPEN_LOCKED_DOOR_CROUCHED ||
			pSoldier->animationPlayback().state() == END_OPENSTRUCT_LOCKED_CROUCHED ||
			pSoldier->animationPlayback().state() == BEGIN_OPENSTRUCT )
		{
			return( TRUE );
		}
	}

	return( FALSE );
}

void GotoHeigherStance( TacticalActor *pSoldier )
{
	BOOLEAN						fNearHeigherLevel;
	BOOLEAN						fNearLowerLevel;

	switch( gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight )
	{
	case ANIM_STAND:

		// Nowhere
		// Try to climb
		GetMercClimbDirection( pSoldier->identity().id(), &fNearLowerLevel, &fNearHeigherLevel );

			if ( fNearHeigherLevel )
			{
				TryDispatchTraverseObstacleCommandNow(
					GetJa2TacticalEntityId(*pSoldier),
					TacticalTraversalKind::ClimbUpRoof );
			}
			break;

	case ANIM_CROUCH:

		HandleStanceChangeFromUIKeys( ANIM_STAND );
		break;

	case ANIM_PRONE:

		HandleStanceChangeFromUIKeys( ANIM_CROUCH );
		break;
	}
}


void GotoLowerStance( TacticalActor *pSoldier )
{
	BOOLEAN						fNearHeigherLevel;
	BOOLEAN						fNearLowerLevel;


	switch( gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight )
	{
	case ANIM_STAND:

		HandleStanceChangeFromUIKeys( ANIM_CROUCH );
		break;

	case ANIM_CROUCH:

		HandleStanceChangeFromUIKeys( ANIM_PRONE );
		break;

	case ANIM_PRONE:

		// Nowhere
		// Try to climb
		GetMercClimbDirection( pSoldier->identity().id(), &fNearLowerLevel, &fNearHeigherLevel );

			if ( fNearLowerLevel )
			{
				TryDispatchTraverseObstacleCommandNow(
					GetJa2TacticalEntityId(*pSoldier),
					TacticalTraversalKind::ClimbDownRoof );
			}
			break;
	}
}

void SetInterfaceHeightLevel( )
{
	INT16 sHeight;
	static INT16 sOldHeight = 0;

	if( gfBasement || gfCaves )
	{
		gsRenderHeight = 0;
		sOldHeight = 0;

		return;
	}

	// ATE: Use an entry point to determine what height to use....
	if( gMapInformation.sNorthGridNo != NOWHERE )
		sHeight = gpWorldLevelData[gMapInformation.sNorthGridNo].sHeight;
	else if( gMapInformation.sEastGridNo != NOWHERE )
		sHeight = gpWorldLevelData[gMapInformation.sEastGridNo].sHeight;
	else if( gMapInformation.sSouthGridNo != NOWHERE )
		sHeight = gpWorldLevelData[gMapInformation.sSouthGridNo].sHeight;
	else if( gMapInformation.sWestGridNo != NOWHERE )
		sHeight = gpWorldLevelData[gMapInformation.sWestGridNo].sHeight;
	else if ( gMapInformation.sCenterGridNo != NOWHERE )
		sHeight = gpWorldLevelData[gMapInformation.sCenterGridNo].sHeight;
	else
	{
		// we're merely interested in the terrain height. If the map has no entry points at all, we will have other problems than rooftops, so just use height of 0 and be done with it
		// however, print out a warning, so that a mapper can fix this!
		ScreenMsg( MSG_FONT_YELLOW, MSG_ERROR, L"Map has no entry points - please fix this!" );
		sHeight = 0;
	}

	if ( sHeight != sOldHeight )
	{
		gsRenderHeight = sHeight;

		if ( gsInterfaceLevel > 0 )
		{
			gsRenderHeight += ROOF_LEVEL_HEIGHT;
		}

		SetRenderFlags(RENDER_FLAG_FULL);
		ErasePath(FALSE);

		sOldHeight = sHeight;
	}
}

BOOLEAN ValidQuickExchangePosition( )
{
	TacticalActor				*pSoldier, *pOverSoldier;
	BOOLEAN						fOnValidGuy = FALSE;
	static BOOLEAN		fOldOnValidGuy = FALSE;

	// Check if we over a civ
	if ( gfUIFullTargetFound )
	{
		pOverSoldier =
			GetJa2SoldierRepository().resolve(
				gusUIFullTargetID.i);
		if (!pOverSoldier)
		{
			return FALSE;
		}

		//KM: Replaced this older if statement for the new one which allows exchanging with militia
		//if ( ( pOverSoldier->roster().side() != gbPlayerNum ) && pOverSoldier->aiBehavior().neutral()	)
		if ( ( pOverSoldier->roster().team() != gbPlayerNum && pOverSoldier->aiBehavior().neutral() ) || (pOverSoldier->roster().team() == MILITIA_TEAM && pOverSoldier->roster().side() == 0 ) )
		{
			// hehe - don't allow animals to exchange places
			if ( !( pOverSoldier->status().flags() & ( SOLDIER_ANIMAL ) ) )
			{
				// OK, we have a civ , now check if they are near selected guy.....
				if ( GetSoldier( &pSoldier, gusSelectedSoldier ) )
				{
					if ( PythSpacesAway( pSoldier->position().gridNo(), pOverSoldier->position().gridNo() ) == 1 )
					{
						// Check if we have LOS to them....
						if ( SoldierTo3DLocationLineOfSightTest( pSoldier, pOverSoldier->position().gridNo(),  pOverSoldier->position().level(), 3, TRUE, CALC_FROM_ALL_DIRS ) )
						{
							// ATE:
							// Check that the path is good!
							if ( FindBestPath( pSoldier, pOverSoldier->position().gridNo(), pSoldier->position().level(), pSoldier->movement().mode(), NO_COPYROUTE, PATH_IGNORE_PERSON_AT_DEST ) == 1 )
							{
								fOnValidGuy = TRUE;
							}
						}
					}
				}
			}
		}
	}

	if ( GetGameContext().settings().fOptions[TOPTION_DISABLE_CURSOR_SWAP] )
	{
		gfOKForExchangeCursor = FALSE;
		fOnValidGuy = FALSE;
	}
	else
	{
		if ( fOldOnValidGuy != fOnValidGuy )
		{
			// Update timer....
			// ATE: Adjust clock for automatic swapping so that the 'feel' is there....
			guiUIInterfaceSwapCursorsTime	= GetJA2Clock( );
			// Default it!
			gfOKForExchangeCursor = TRUE;
		}
	}

	// Update old value.....
	fOldOnValidGuy = fOnValidGuy;

	if ( !gfOKForExchangeCursor )
	{
		fOnValidGuy = FALSE;
	}

	return( fOnValidGuy );
}


// This function contains the logic for allowing the player
// to jump over people.
BOOLEAN IsValidJumpLocation( TacticalActor *pSoldier, INT32 sGridNo, BOOLEAN fCheckForPath )
{
	return MayJumpTo( pSoldier, sGridNo, (INT8)gsInterfaceLevel, gsCurrentActionPoints == 0 || !fCheckForPath,
		_KeyDown( SHIFT ) && _KeyDown( ALT ) );
}

// The same without this machine's screen and keys. fOverPerson: somebody lying in between
// is reason enough; fKeysHeld: the player holds the two keys that ask for a jump.
BOOLEAN MayJumpTo( TacticalActor *pSoldier, INT32 sGridNo, INT8 bLevel, BOOLEAN fOverPerson, BOOLEAN fKeysHeld )
{
	// SANDRO: been here, did mess
	INT32 sFourGrids[4], sDistance=0, sSpot, sInBetween, sInBetween2, iDoorGridNo;
	static const UINT8 sDirs[4] = { NORTH, EAST, SOUTH, WEST };
	//INT32 cnt;
	SoldierID	ubGuyThere;
	UINT8 ubMovementCost, ubDirection;
	INT8 bTileHeight = 0;

	// SANDRO: commented out to allow jumping even in cases we could get to the destination normally
	// First check that action point cost is zero so far
	// ie: NO PATH!
	/*if ( gsCurrentActionPoints != 0 && fCheckForPath )
	{
		return( FALSE );
	}*/
	
	// Loop through positions...
	for (INT8 cnt = 0; cnt < 4; ++cnt)
	{
		// MOVE OUT TWO DIRECTIONS
		sInBetween = NewGridNo( sGridNo, DirectionInc( sDirs[ cnt ] ) );

		// SANDRO: moved this someplace else and made it more fluid
		// ATE: Check our movement costs for going through walls!
		/*ubMovementCost = gubWorldMovementCosts[ sIntSpot ][ sDirs[ cnt ] ][ pSoldier->position().level() ];
		if ( IS_TRAVELCOST_DOOR( ubMovementCost ) )
		{
			ubMovementCost = DoorTravelCost( pSoldier, sIntSpot, ubMovementCost, (BOOLEAN) (pSoldier->roster().team() == gbPlayerNum), &iDoorGridNo );
		}*/

		// If we have hit an obstacle, STOP HERE
		//if ( ubMovementCost >= TRAVELCOST_BLOCKED )
		//{
		//	// no good, continue
		//	continue;
		//}


		// TWICE AS FAR!
		sFourGrids[cnt] = sSpot = NewGridNo( sInBetween, DirectionInc( sDirs[ cnt ] ) );

		// Is the soldier we're looking at here?
		ubGuyThere = WhoIsThere2( sSpot, pSoldier->position().level() );

		// Alright folks, here we are!
		if ( ubGuyThere == pSoldier->identity().id() )
		{
			// Double check OK destination......
			if ( NewOKDestination( pSoldier, sGridNo, TRUE, bLevel ) && IsLocationSittable( sGridNo, pSoldier->position().level() ) )
			{
				// If the soldier in the middle of doing stuff?
				if ( !pSoldier->animationActivity().turningUntilDone() )
				{
					// OK, NOW check if there is a guy in between us
					//
					// SANDRO: made this a bit different - if we hold down the shift key, and pointing at a spot 2 tiles away, we check if jumping 
					// there is possible for all cases, and if it is, then we juuuuumpppp!
					// So we don't care if there is a guy on the ground there, and the cursor wont appear atutomatically anymore
					//
					//ubGuyThere = WhoIsThere2( sIntSpot, pSoldier->position().level() );
					// Is there a guy and is he prone?
					//if ( ubGuyThere != NOBODY && ubGuyThere != pSoldier->identity().id() && the other soldier is prone )
					//{
					//	// It's a GO!
					//	return( TRUE );
					//}
					//else

					// Can't jump from a water tile (but we can jumpt TO a water tile)
					if ( TacticalActorMobility::inWater(*pSoldier) )
					{
						return( FALSE );
					}

					// check for cliffs and similar oddities
					if ( gpWorldLevelData[ sGridNo ].sHeight != gpWorldLevelData[ sSpot ].sHeight )
					{
						return( FALSE );
					}

					// Now check for walls between the tiles
					// Between our tile and the middle tile...
					ubDirection = GetDirectionToGridNoFromGridNo( sInBetween, pSoldier->position().gridNo() );
					ubMovementCost = gubWorldMovementCosts[pSoldier->position().gridNo()][ubDirection][pSoldier->position().level()];
					if ( IS_TRAVELCOST_DOOR( ubMovementCost ) )
					{
						ubMovementCost = DoorTravelCost( pSoldier, pSoldier->position().gridNo(), ubMovementCost, (BOOLEAN)(pSoldier->roster().team() == gbPlayerNum), &iDoorGridNo );
					}
					if ( ubMovementCost >= TRAVELCOST_BLOCKED )
					{
						return(FALSE);
					}

					// Between destination tile and the middle tile...
					ubDirection = GetDirectionToGridNoFromGridNo( sInBetween, sGridNo );
					ubMovementCost = gubWorldMovementCosts[sGridNo][ubDirection][pSoldier->position().level()];
					if ( IS_TRAVELCOST_DOOR( ubMovementCost ) )
					{
						ubMovementCost = DoorTravelCost( pSoldier, sGridNo, ubMovementCost, (BOOLEAN)(pSoldier->roster().team() == gbPlayerNum), &iDoorGridNo );
					}
					if ( ubMovementCost >= TRAVELCOST_BLOCKED )
					{
						return(FALSE);
					}

					// If there's a guy here, and he's not prone, we can't jump over him (maybe the way we hop over fence when he's crouched? lol)
					ubGuyThere = WhoIsThere2( sInBetween, pSoldier->position().level() );
					if ( ubGuyThere != NOBODY && ubGuyThere != pSoldier->identity().id() )
					{
						TacticalActor* blockingSoldier =
							GetJa2SoldierRepository().resolve(
								ubGuyThere.i);
						if ( !blockingSoldier ||
							gAnimControl[ blockingSoldier->animationPlayback().state() ].ubHeight != ANIM_PRONE )
						{
							return( FALSE );
						}
						else if ( fOverPerson )
						{
							return( TRUE );
						}
					}

					// Get the height of stuff on the tile, we can only jump over low obstacles like this
					bTileHeight = GetTallestStructureHeight( sInBetween, pSoldier->position().level() );
					if ( bTileHeight > 0 && !IsLocationSittableExcludingPeople( sInBetween, pSoldier->position().level() ) && !( pSoldier->position().level() && FlatRoofAboveGridNo( sInBetween ) ))
					{
						return( FALSE );
					}

					// Check again for these structures as they may have odd height preset
					if (( FindStructure( sInBetween, STRUCTURE_TREE ) != NULL || FindStructure( sInBetween, STRUCTURE_FENCE ) != NULL ||
						 FindStructure( sInBetween, STRUCTURE_WIREFENCE ) != NULL || FindStructure( sInBetween, STRUCTURE_VEHICLE ) != NULL ||
						 FindStructure( sInBetween, STRUCTURE_CAVEWALL ) != NULL ) && !IsLocationSittableExcludingPeople( sInBetween, pSoldier->position().level() ))
					{	
						return( FALSE );
					}
					
					if( !fKeysHeld )
					{
						return( FALSE );
					}

					// If we got here, we are good to go
					return ( TRUE );
				}
			}
		}
		// Attempt to long jump
		else
		{
			// 3 TILES FAR!
			sInBetween2 = sSpot; 
			sSpot = NewGridNo( sInBetween2, DirectionInc( sDirs[ cnt ] ) );

			// Is the soldier we're looking at here?
			ubGuyThere = WhoIsThere2( sSpot, pSoldier->position().level() );

			// Alright folks, here we are!
			if ( ubGuyThere == pSoldier->identity().id() )
			{
				// Double check OK destination......
				if ( NewOKDestination( pSoldier, sGridNo, TRUE, bLevel ) && IsLocationSittable( sGridNo, pSoldier->position().level() ) )
				{
					// If the soldier in the middle of doing stuff?
					if ( !pSoldier->animationActivity().turningUntilDone() )
					{			
						// Can't jump from a water tile (but we can jumpt TO a water tile)
						if ( TacticalActorMobility::inWater(*pSoldier) )
						{
							return( FALSE );
						}

						// This ain't gonna happen with backpack
						if (!TacticalActorMobility::canClimbWithCurrentBackpack(*pSoldier))
						{
							return( FALSE );
						}

						// check for cliffs and similar oddities
						if ( gpWorldLevelData[ sGridNo ].sHeight != gpWorldLevelData[ sSpot ].sHeight )
						{
							return( FALSE );
						}

						// If there's a guy on any of the two middle tiles, and he's not prone, we can't jump over him
						ubGuyThere = WhoIsThere2( sInBetween, pSoldier->position().level() );
						TacticalActor* firstBlockingSoldier =
							GetJa2SoldierRepository().resolve(
								ubGuyThere.i);
						if ( ubGuyThere != NOBODY &&
							ubGuyThere != pSoldier->identity().id() &&
							(!firstBlockingSoldier ||
							 gAnimControl[ firstBlockingSoldier->animationPlayback().state() ].ubHeight != ANIM_PRONE) )
						{
							return( FALSE );
						}
						ubGuyThere = WhoIsThere2( sInBetween2, pSoldier->position().level() );
						TacticalActor* secondBlockingSoldier =
							GetJa2SoldierRepository().resolve(
								ubGuyThere.i);
						if ( ubGuyThere != NOBODY &&
							ubGuyThere != pSoldier->identity().id() &&
							(!secondBlockingSoldier ||
							 gAnimControl[ secondBlockingSoldier->animationPlayback().state() ].ubHeight != ANIM_PRONE) )
						{
							return( FALSE );
						}

						// Get the height of stuff on both middle tiles, we can only jump over low obstacles
						bTileHeight = GetTallestStructureHeight( sInBetween, pSoldier->position().level() );
						if ( bTileHeight > 0 && !IsLocationSittableExcludingPeople( sInBetween, pSoldier->position().level() ) && !( pSoldier->position().level() && FlatRoofAboveGridNo( sInBetween ) ))
						{
							return( FALSE );
						}
						bTileHeight = GetTallestStructureHeight( sInBetween2, pSoldier->position().level() );
						if ( bTileHeight > 0 && !IsLocationSittableExcludingPeople( sInBetween2, pSoldier->position().level() ) && !( pSoldier->position().level() && FlatRoofAboveGridNo( sInBetween2 ) ))
						{
							return( FALSE );
						}

						// Check again for these structures as they may have odd height preset
						if (( FindStructure( sInBetween, STRUCTURE_TREE ) != NULL || FindStructure( sInBetween, STRUCTURE_FENCE ) != NULL ||
							 FindStructure( sInBetween, STRUCTURE_WIREFENCE ) != NULL || FindStructure( sInBetween, STRUCTURE_VEHICLE ) != NULL ||
							 FindStructure( sInBetween, STRUCTURE_CAVEWALL ) != NULL ) && !IsLocationSittableExcludingPeople( sInBetween, pSoldier->position().level() ))
						{	
							return( FALSE );
						}
						if (( FindStructure( sInBetween2, STRUCTURE_TREE ) != NULL || FindStructure( sInBetween2, STRUCTURE_FENCE ) != NULL ||
							 FindStructure( sInBetween2, STRUCTURE_WIREFENCE ) != NULL || FindStructure( sInBetween2, STRUCTURE_VEHICLE ) != NULL ||
							 FindStructure( sInBetween2, STRUCTURE_CAVEWALL ) != NULL ) && !IsLocationSittableExcludingPeople( sInBetween2, pSoldier->position().level() ))
						{	
							return( FALSE );
						}

						// Now check for walls between the tiles
						// Between our tile and the middle tile next to us...
						ubDirection = GetDirectionToGridNoFromGridNo( sInBetween2, pSoldier->position().gridNo() );
						ubMovementCost = gubWorldMovementCosts[ pSoldier->position().gridNo() ][ ubDirection ][ pSoldier->position().level() ];
						if ( IS_TRAVELCOST_DOOR( ubMovementCost ) )
						{
							ubMovementCost = DoorTravelCost( pSoldier, pSoldier->position().gridNo(), ubMovementCost, (BOOLEAN) (pSoldier->roster().team() == gbPlayerNum), &iDoorGridNo );
						}
						if ( ubMovementCost >= TRAVELCOST_BLOCKED )
						{
							return( FALSE );
						}
						// Between destination tile and the middle tile next to it...
						ubDirection = GetDirectionToGridNoFromGridNo( sInBetween, sGridNo );
						ubMovementCost = gubWorldMovementCosts[ sGridNo ][ ubDirection ][ pSoldier->position().level() ];
						if ( IS_TRAVELCOST_DOOR( ubMovementCost ) )
						{
							ubMovementCost = DoorTravelCost( pSoldier, sGridNo, ubMovementCost, (BOOLEAN) (pSoldier->roster().team() == gbPlayerNum), &iDoorGridNo );
						}
						if ( ubMovementCost >= TRAVELCOST_BLOCKED )
						{
							return( FALSE );
						}
						// Now we need to check if there is not a wall between the two middle tiles
						ubDirection = GetDirectionToGridNoFromGridNo( sInBetween2, sInBetween );
						switch (ubDirection)
						{
						case NORTH: 
							if ( WallOrClosedDoorExistsOfTopLeftOrientation( sInBetween ) )
								return( FALSE );
							break;
						case EAST: 
							if ( WallOrClosedDoorExistsOfTopRightOrientation( sInBetween2 ) )
								return( FALSE );
							break;
						case SOUTH:
							if ( WallOrClosedDoorExistsOfTopLeftOrientation( sInBetween2 ) )
								return( FALSE );
							break;
						case WEST:
							if ( WallOrClosedDoorExistsOfTopRightOrientation( sInBetween ) )
								return( FALSE );
							break;	
						default:
							return( FALSE );
							break;							
						}
						
						if( !fKeysHeld )
						{
							return( FALSE );
						}						

						// If we got here, we are good to go
						return ( TRUE );
					}
				}
			}
		}
	}

	return( FALSE );
}
