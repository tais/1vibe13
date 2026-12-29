#include "builddefines.h"
#include "CampaignApplicationPolicy.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "SoldierRepository.h"
	#include "TacticalActor.h"
	#include "TacticalActorStateFlags.h"
	#include "Soldier Profile Constants.h"

	#include "sgp.h"
	#include "Radar Screen.h"
	#include "sysutil.h"
	#include "line.h"
	#include "renderworld.h"
	#include "lighting.h"
	#include "WCheck.h"
	#include "Render Dirty.h"
	#include "overhead map.h"
	#include "Squads.h"
	#include "Text.h"
	#include "Utilities.h"
	#include "Interface Control.h"
	#include "Game Clock.h"
	#include "strategicmap.h"
	#include "Map Screen Interface Map Inventory.h"
	#include "Animation Data.h"

//forward declarations of common classes to eliminate includes
class OBJECTTYPE;
class TacticalActor;
extern std::vector<std::wstring> gSquadNameVector;
extern BOOLEAN AreInMeanwhile();
#include "connect.h"

extern BOOLEAN gfTacticalPlacementGUIActive;
extern INT32 iCurrentMapSectorZ;
extern UINT16 UI_BOTTOM_X;
extern UINT16 UI_BOTTOM_Y;
void AdjustWorldCenterFromRadarCoords( INT16 sRadarX, INT16 sRadarY );


// render the squad list
void RenderSquadList( void );

// squad list mvt + btn callback
void TacticalSquadListMvtCallback( MOUSE_REGION * pRegion, INT32 iReason );
void TacticalSquadListBtnCallBack(MOUSE_REGION * pRegion, INT32 iReason );

// the squad list font (COMPFONT, 8px tall -> 9px row pitch). The old overlap/
// misalignment came from the row pitch, not the font: the list now spaces rows
// by the font height and only lists squads present on the map, so COMPFONT fits.
#define SQUAD_FONT COMPFONT

// The squad-panel art (Squadpanel.sti) is a fixed 102x120 bitmap, blitted 1:1.
// RADAR_WINDOW_WIDTH/HEIGHT are fixed constants (88/44, see InitRadarScreenCoords)
// and do NOT vary by resolution -- only the panel's screen position (RADAR_WINDOW_
// TM_X/Y) does, which the layout already keys off. So this height is a plain pixel
// budget bounded by the 120px art (8px bottom border), independent of resolution.
// At COMPFONT's 9px row pitch this fits 10 rows per column = 20 squads, with
// room to spare inside the 120px panel art.
#define SQUAD_REGION_HEIGHT 90
#define SQUAD_WINDOW_TM_Y RADAR_WINDOW_TM_Y + GetFontHeight( SQUAD_FONT )

// subtractor for squad list from size of radar view region height
#define SUBTRACTOR_FOR_SQUAD_LIST 0


INT16			gsRadarX;
INT16			gsRadarY;
UINT32		gusRadarImage;
BOOLEAN		fImageLoaded = FALSE;
BOOLEAN	fRenderRadarScreen = TRUE;
INT16			sSelectedSquadLine = -1;

// CHRISL: Moved radar coords from header file
INT16	RADAR_WINDOW_TM_X;
INT16	RADAR_WINDOW_SM_X;
INT16	RADAR_WINDOW_TM_Y;
INT16	RADAR_WINDOW_SM_Y;
INT16	RADAR_WINDOW_WIDTH;
INT16	RADAR_WINDOW_HEIGHT;
INT16	RADAR_WINDOW_STRAT_X;
INT16	RADAR_WINDOW_STRAT_Y;

BOOLEAN		gfRadarCurrentGuyFlash = FALSE;

// WANNE: Are we allowed to scroll in radar map?
// (E.g: It is not allowed to scroll, if the whole tactical map fits in the radar map) [2007-05-14]
BOOLEAN		fAllowRadarMovementHor = TRUE;
BOOLEAN		fAllowRadarMovementVer = TRUE;


MOUSE_REGION gRadarRegionSquadList[ NUMBER_OF_SQUADS ];

// number of squad-list mouse regions currently defined (only squads present on
// the current tactical map get a row, so this is <= NUMBER_OF_SQUADS)
INT16			gsNumSquadListRegions = 0;

// Compact squad-list layout. The radar area can't fit NUMBER_OF_SQUADS rows at a
// readable size, so only squads on the current tactical map are listed; they are
// packed top-to-bottom one font-height per row, filling the left column then the
// right. Returns the pixel rect of the sVisibleIndex-th listed squad. Both the
// region-creation and the render loop use this, so the clickable bands always
// line up with the drawn names.
static void GetSquadListSlotRect( INT16 sVisibleIndex, INT16* psX0, INT16* psY0, INT16* psX1, INT16* psY1 )
{
	const INT16 sPitch      = (INT16)( GetFontHeight( SQUAD_FONT ) + 1 );
	const INT16 sRowsPerCol = (INT16)( ( SQUAD_REGION_HEIGHT / sPitch ) > 0 ? ( SQUAD_REGION_HEIGHT / sPitch ) : 1 );
	const INT16 sCol        = sVisibleIndex / sRowsPerCol;
	const INT16 sRow        = sVisibleIndex % sRowsPerCol;

	// nudge the whole list up a few pixels (the SQUAD_WINDOW_TM_Y base leaves a
	// full font-height of top padding, which sat a touch low)
	const INT16 sTopAdjust = 8;

	*psX0 = (INT16)( RADAR_WINDOW_TM_X + sCol * ( RADAR_WINDOW_WIDTH / 2 ) );
	*psX1 = (INT16)( *psX0 + RADAR_WINDOW_WIDTH / 2 - 1 );
	*psY0 = (INT16)( SQUAD_WINDOW_TM_Y - sTopAdjust + sRow * sPitch );
	*psY1 = (INT16)( *psY0 + sPitch );
}

void InitRadarScreenCoords( )
{
	if (isWidescreenUI())
	{
		RADAR_WINDOW_STRAT_X = UI_BOTTOM_X + 1182;
		RADAR_WINDOW_STRAT_Y = UI_BOTTOM_Y + 9;
		RADAR_WINDOW_TM_X = xResOffset + (xResSize - 97) + 223;
		RADAR_WINDOW_SM_X = xResOffset + (xResSize - 97);
	}
	else
	{
		RADAR_WINDOW_STRAT_X 	= xResOffset + (xResSize - 97);
		RADAR_WINDOW_STRAT_Y 	= (SCREEN_HEIGHT - 107);
		RADAR_WINDOW_TM_X 		= xResOffset + (xResSize - 97);
		RADAR_WINDOW_SM_X 		= xResOffset + (xResSize - 97);
	}

	RADAR_WINDOW_TM_Y = (INTERFACE_START_Y + 13);
	RADAR_WINDOW_SM_Y = ((UsingNewInventorySystem() == false)) ? (INV_INTERFACE_START_Y + 33) : (INV_INTERFACE_START_Y + 116);
	RADAR_WINDOW_WIDTH = 88;
	RADAR_WINDOW_HEIGHT = 44;
}

// WANNE.RADAR: This method is called in the main menu, so the mouse region is initialized too early. We should initialize the mouse region later, when reaching
// strategy screen. Take a look at the following methods: CreateMouseRegionForPauseOfClock, RemoveMouseRegionForPauseOfClock
// We should do something similiar for the radar screen mouse region creation/removal
BOOLEAN InitRadarScreen( )
{
		// CHRISL: Move screen coord setup to it's own function
		InitRadarScreenCoords();
		// Add region for radar
		MSYS_DefineRegion( &gRadarRegion, RADAR_WINDOW_TM_X, RADAR_WINDOW_TM_Y, 
											RADAR_WINDOW_TM_X + RADAR_WINDOW_WIDTH,
											RADAR_WINDOW_TM_Y + RADAR_WINDOW_HEIGHT,
											MSYS_PRIORITY_HIGHEST, 0,
											RadarRegionMoveCallback,
											RadarRegionButtonCallback );

		// Add region
		MSYS_AddRegion( &gRadarRegion );

		//disable the radar map
		MSYS_DisableRegion(&gRadarRegion);

		gsRadarX = RADAR_WINDOW_TM_X;
		gsRadarY = RADAR_WINDOW_TM_Y;

		return( TRUE );
}

BOOLEAN LoadRadarScreenBitmap(const CHAR8 *aFilename )
{
	VOBJECT_DESC	VObjectDesc;
	CHAR8			zFilename[ 260 ];
	INT32			cnt;
	HVOBJECT		hVObject;

	strcpy( zFilename, aFilename );

	// If we have loaded, remove old one
	if ( fImageLoaded )
	{
		DeleteVideoObjectFromIndex( gusRadarImage );

		fImageLoaded = FALSE;
	}

/* ARM - Restriction removed Nov.29/98.	Must be able to view different radar maps from map screen while underground!
	// If we are in a cave or basement..... dont get a new one...
	if( !gfBasement && !gfCaves )
*/
	{
		// Remove extension
		for ( cnt = strlen( zFilename )-1; cnt >=0; cnt-- )
		{
			if ( zFilename[ cnt ] == '.' )
			{
				zFilename[ cnt ] = '\0';
			}
		}

		// Grab the Map image
		VObjectDesc.fCreateFlags = VOBJECT_CREATE_FROMFILE;
		sprintf( VObjectDesc.ImageFile, "RADARMAPS\\%s.STI", zFilename );

		CHECKF(AddVideoObject(&VObjectDesc, &gusRadarImage));

		fImageLoaded = TRUE;

		if( GetVideoObject( &hVObject, gusRadarImage ) )
		{
			// ATE: Add a shade table!
			// anv: pShades[ 0 ] is a day radar map, pShades[ 1 ] is a night radar map
			switch( gGameExternalOptions.ubRadarMapModeDay )
			{
				case 0:
					hVObject->pShades[0] = Create16BPPPaletteShaded(hVObject->pPaletteEntry, 255, 255, 255, FALSE);
					break;
				case 1:
					hVObject->pShades[0] = Create16BPPPaletteShaded(hVObject->pPaletteEntry, 352, 352, 352, TRUE);
					break;
				case 2:
					hVObject->pShades[0] = Create16BPPPaletteShaded(hVObject->pPaletteEntry, 160, 255, 160, TRUE);
					break;
			}
			switch( gGameExternalOptions.ubRadarMapModeNight )
			{
				case 0:
					hVObject->pShades[1] = Create16BPPPaletteShaded(hVObject->pPaletteEntry, 255, 255, 255, FALSE);
					break;
				case 1:
					hVObject->pShades[1] = Create16BPPPaletteShaded(hVObject->pPaletteEntry, 352, 352, 352, TRUE);
					break;
				case 2:
					hVObject->pShades[1] = Create16BPPPaletteShaded(hVObject->pPaletteEntry, 160, 255, 160, TRUE);
					break;
				case 3:
					hVObject->pShades[1] = Create16BPPPaletteShaded(hVObject->pPaletteEntry, 100, 100, 100, FALSE);
					break;
			}	
		}
	}

	// Dirty interface
	fInterfacePanelDirty = TRUE;

	return( TRUE );
}

void ClearOutRadarMapImage( void )
{
	// If we have loaded, remove old one
	if ( fImageLoaded )
	{
	DeleteVideoObjectFromIndex( gusRadarImage );
	fImageLoaded = FALSE;
	}

}

void MoveRadarScreen()
{

	// check if we are allowed to do anything?
	if( fRenderRadarScreen == FALSE )
	{
		return;
	}

	// Remove old region
	MSYS_RemoveRegion( &gRadarRegion );

	// Add new one

	// CHRISL: Reset coords
	InitRadarScreenCoords();
	// Move based on inventory panel
	if( GetCurrentScreen() == MAP_SCREEN )
	{
		gsRadarX = RADAR_WINDOW_STRAT_X;
		gsRadarY = RADAR_WINDOW_STRAT_Y;
	}
	else if ( gsCurInterfacePanel == SM_PANEL )
	{
		gsRadarX = RADAR_WINDOW_SM_X;
		gsRadarY = RADAR_WINDOW_SM_Y;
	}
	else
	{
		gsRadarX = RADAR_WINDOW_TM_X;
		gsRadarY = RADAR_WINDOW_TM_Y;
	}

	// Add region for radar
	// CHRISL:
	MSYS_DefineRegion( &gRadarRegion, (UINT16) (gsRadarX), (UINT16)(gsRadarY), 
										 (UINT16) (gsRadarX + RADAR_WINDOW_WIDTH),
										 (UINT16)(gsRadarY + RADAR_WINDOW_HEIGHT),
										 MSYS_PRIORITY_HIGHEST, 0, 
										 RadarRegionMoveCallback,
										 RadarRegionButtonCallback );

	// Add region
	MSYS_AddRegion( &gRadarRegion );

}


void RadarRegionMoveCallback( MOUSE_REGION * pRegion, INT32 iReason )
{
	INT16 sRadarX, sRadarY;

	// check if we are allowed to do anything?
	if( fRenderRadarScreen == FALSE )
	{
		return;
	}

	if (iReason == MSYS_CALLBACK_REASON_MOVE )
	{
		if ( pRegion->ButtonState & MSYS_LEFT_BUTTON )
		{
			// WANNE: If the tactical map fits in the whole radar map, disable scrolling in radar map. [2007-05-14]
			if (fAllowRadarMovementHor)
				// Use relative coordinates to set center of viewport
				sRadarX = pRegion->RelativeXPos - ( RADAR_WINDOW_WIDTH / 2 );
			else
				sRadarX = 0;

			if (fAllowRadarMovementVer)
				sRadarY = pRegion->RelativeYPos - ( RADAR_WINDOW_HEIGHT / 2 );
			else
				sRadarY = 0;

			if (fAllowRadarMovementHor || fAllowRadarMovementVer)
			{
				AdjustWorldCenterFromRadarCoords( sRadarX, sRadarY );
				SetRenderFlags(RENDER_FLAG_FULL);
			}
		}
	}
}

void RadarRegionButtonCallback( MOUSE_REGION * pRegion, INT32 iReason )
{
	INT16 sRadarX, sRadarY;

	// check if we are allowed to do anything?
	if( fRenderRadarScreen == FALSE || gfTacticalPlacementGUIActive)
	{
		return;
	}

	if (iReason & MSYS_CALLBACK_REASON_LBUTTON_DWN)
	{
		if ( !InOverheadMap( ) )
		{
			// WANNE: If the tactical map fits in the whole radar map, disable scrolling in radar map. [2007-05-14]
			if (fAllowRadarMovementHor)
				// Use relative coordinates to set center of viewport
				sRadarX = pRegion->RelativeXPos - ( RADAR_WINDOW_WIDTH / 2 );
			else
				sRadarX = 0;

			if (fAllowRadarMovementVer)
				sRadarY = pRegion->RelativeYPos - ( RADAR_WINDOW_HEIGHT / 2 );
			else
				sRadarY = 0;

			if (fAllowRadarMovementHor || fAllowRadarMovementVer)
			{
				AdjustWorldCenterFromRadarCoords( sRadarX, sRadarY );

				SetRenderFlags(RENDER_FLAG_FULL);
			}
		}
		else
		{
			KillOverheadMap();
		}
	}
	else if (iReason & MSYS_CALLBACK_REASON_RBUTTON_DWN)
	{
		if ( !InOverheadMap( ) )
		{
			if (fDisplayOverheadMap == TRUE)
				GoIntoOverheadMap( );
		}
		else
		{
			if (fDisplayOverheadMap == TRUE)
				KillOverheadMap();
		}
	}
}



static void RenderRadarOverlay( BOOLEAN fStaticPresentation );

void RenderRadarScreen( )
{
	// create / destroy squad list regions as nessacary
	CreateDestroyMouseRegionsForSquadList( );

	// check if we are allowed to do anything?
	if( fRenderRadarScreen == FALSE )
	{
		RenderSquadList( );
		return;
	}
	const CampaignApplicationPolicy campaignPolicy(
		GetGameContext().capabilities());
	if( campaignPolicy.hasMeanwhileScenes() && AreInMeanwhile( ) == TRUE )
	{
		// in a meanwhile, don't render any map
		fImageLoaded = FALSE;
	}
	if ( fInterfacePanelDirty == DIRTYLEVEL2 && fImageLoaded )
	{
		// Set to default
		SetObjectHandleShade( gusRadarImage, 0 );

		//If night time and on surface, darken the radarmap.

		// WANNE - MP: Only darken the radarmap in single player mode
		if( NightTime() && !is_networked )//hayden
		{
			if( GetCurrentScreen() == MAP_SCREEN && !iCurrentMapSectorZ ||
					GetCurrentScreen() == GAME_SCREEN && !gbWorldSectorZ )
			{
				SetObjectHandleShade( gusRadarImage, 1 );
			}
		}

		// CHRISL:
		BltVideoObjectFromIndex(  guiSAVEBUFFER, gusRadarImage, 0, gsRadarX, gsRadarY, VO_BLT_SRCTRANSPARENCY, NULL );
	}

	// FIRST DELETE WHAT'S THERE
	// CHRISL:
	RestoreExternBackgroundRect( gsRadarX, gsRadarY, RADAR_WINDOW_WIDTH + 1 , RADAR_WINDOW_HEIGHT + 1 );

	// Cycle fFlash variable
	if ( COUNTERDONE( RADAR_MAP_BLINK ) )
	{
		RESETCOUNTER( RADAR_MAP_BLINK );

		gfRadarCurrentGuyFlash = !gfRadarCurrentGuyFlash;
	}

	RenderRadarOverlay( FALSE );
}

BOOLEAN RenderRadarScreenForStaticPresentation( INT16 sRadarX, INT16 sRadarY, BOOLEAN fNight, BOOLEAN fFlash )
{
	gsRadarX = sRadarX;
	gsRadarY = sRadarY;
	gfRadarCurrentGuyFlash = fFlash;

	if ( fImageLoaded )
	{
		SetObjectHandleShade( gusRadarImage, fNight ? 1 : 0 );
		BltVideoObjectFromIndex( FRAME_BUFFER, gusRadarImage, 0, gsRadarX, gsRadarY, VO_BLT_SRCTRANSPARENCY, NULL );
	}
	RenderRadarOverlay( TRUE );

	return( fImageLoaded );
}

void DrawRadarPersonForStaticPresentation( INT32 sGridNo, UINT8 ubTeam, BOOLEAN fHostile, BOOLEAN fHelpless )
{
	INT16 sXPos, sYPos, sXScreen, sYScreen;
	UINT32 uiDestPitchBYTES;
	PIXEL usLineColor;

	if ( TileIsOutOfBounds( sGridNo ) || ubTeam >= MAXTEAMS )
		return;

	ConvertGridNoToXY( sGridNo, &sXPos, &sYPos );
	GetWorldXYAbsoluteScreenXY( sXPos, sYPos, &sXScreen, &sYScreen );
	const INT16 sX = (INT16)( sXScreen * gdScaleX ) + gsRadarX;
	const INT16 sY = (INT16)( sYScreen * gdScaleY ) + gsRadarY;

	usLineColor = Get16BPPColor( gTacticalStatus.Team[ ubTeam ].RadarColor );
	if ( fHostile )
		usLineColor = Get16BPPColor( FROMRGB( 255, 0, 0 ) );
	if ( ubTeam == CREATURE_TEAM )
		usLineColor = Get16BPPColor( FROMRGB( 247, 0, 247 ) );
	if ( fHelpless )
		usLineColor = Get16BPPColor( FROMRGB( 128, 128, 128 ) );

	UINT8* pDestBuf = LockVideoSurface( FRAME_BUFFER, &uiDestPitchBYTES );
	if ( !pDestBuf )
		return;
	SetClippingRegionAndImageWidth( uiDestPitchBYTES, gsRadarX, gsRadarY, gsRadarX + RADAR_WINDOW_WIDTH, gsRadarY + RADAR_WINDOW_HEIGHT );
	RectangleDraw( TRUE, sX, sY, sX + 1, sY + 1, usLineColor, pDestBuf );
	UnLockVideoSurface( FRAME_BUFFER );
}

UINT32 GetRadarScreenBitmap( void )
{
	return( fImageLoaded ? gusRadarImage : 0 );
}

// The people the radar may show. The co-op client's copies of the server's
// people are in the soldier slots, but in no list of this process.
static UINT32 RadarSoldierCount( BOOLEAN fStaticPresentation )
{
	return( fStaticPresentation ? (UINT32)GetJa2SoldierRepository().capacity() : (UINT32)Ja2ActiveTacticalActorSlotCount() );
}

static TacticalActor* RadarSoldier( UINT32 uiSlot, BOOLEAN fStaticPresentation )
{
	if ( !fStaticPresentation )
	{
		return( ResolveJa2ActiveTacticalActorSlot( uiSlot ) );
	}

	TacticalActor *pSoldier = GetJa2SoldierRepository().resolve( uiSlot );
	return( pSoldier != NULL && pSoldier->roster().active() && pSoldier->roster().inSector() ? pSoldier : NULL );
}

// The rectangle of the view and the dots, over a radar picture that is drawn.
static void RenderRadarOverlay( BOOLEAN fStaticPresentation )
{
	INT16 sRadarTLX, sRadarTLY;
	INT16 sRadarBRX, sRadarBRY;
	INT16 sRadarCX, sRadarCY;
	INT32 iItemNumber = 0;

	INT16	sX_S, sY_S;
	INT16 sScreenCenterX, sScreenCenterY;
	INT16 sDistToCenterY, sDistToCenterX;
	INT16 sTopLeftWorldX, sTopLeftWorldY;
	INT16 sTopRightWorldX, sTopRightWorldY;
	INT16 sBottomLeftWorldX, sBottomLeftWorldY;
	INT16 sBottomRightWorldX, sBottomRightWorldY;


	TacticalActor						*pSoldier;

	INT16	sXSoldPos, sYSoldPos, sXSoldScreen, sYSoldScreen, sXSoldRadar, sYSoldRadar;

	UINT32										uiDestPitchBYTES;
	UINT8											*pDestBuf;
	PIXEL										usLineColor;
	UINT32											cnt;
	INT16											sHeight, sWidth, sX, sY;
	INT32											iCounter = 0;
	const BOOLEAN									fMapScreen = !fStaticPresentation && ( guiTacticalInterfaceFlags & INTERFACE_MAPSCREEN );

	// Determine scale factors

	// Find the diustance from render center to true world center
	sDistToCenterX = gsRenderCenterX - gCenterWorldX;
	sDistToCenterY = gsRenderCenterY - gCenterWorldY;

	// From render center in world coords, convert to render center in "screen" coords
	FromCellToScreenCoordinates( sDistToCenterX , sDistToCenterY, &sScreenCenterX, &sScreenCenterY );

	// Subtract screen center
	sScreenCenterX += gsCX;
	sScreenCenterY += gsCY;

	// Get corners in screen coords
	// TOP LEFT
	sX_S = ( ( gsVIEWPORT_END_X - gsVIEWPORT_START_X ) /2 );
	sY_S = ( ( gsVIEWPORT_END_Y - gsVIEWPORT_START_Y ) /2 );

	sTopLeftWorldX = sScreenCenterX	- sX_S;
	sTopLeftWorldY = sScreenCenterY	- sY_S;

	sTopRightWorldX = sScreenCenterX	+ sX_S;
	sTopRightWorldY = sScreenCenterY	- sY_S;

	sBottomLeftWorldX = sScreenCenterX	- sX_S;
	sBottomLeftWorldY = sScreenCenterY	+ sY_S;

	sBottomRightWorldX = sScreenCenterX	+ sX_S;
	sBottomRightWorldY = sScreenCenterY	+ sY_S;


	// Determine radar coordinates
	sRadarCX	= (INT16)( gsCX * gdScaleX );
	sRadarCY	= (INT16)( gsCY * gdScaleY );


	sWidth		= ( RADAR_WINDOW_WIDTH );
	sHeight		= ( RADAR_WINDOW_HEIGHT );
	sX			= gsRadarX;
	sY			= gsRadarY;


	sRadarTLX = (INT16)( ( sTopLeftWorldX * gdScaleX ) - sRadarCX	+ sX + ( sWidth /2 ) );
	sRadarTLY = (INT16)( ( sTopLeftWorldY * gdScaleY ) - sRadarCY + gsRadarY + ( sHeight /2 ) );
	sRadarBRX = (INT16)( ( sBottomRightWorldX * gdScaleX ) - sRadarCX + sX + ( sWidth /2 ) );
	sRadarBRY = (INT16)( ( sBottomRightWorldY * gdScaleY ) - sRadarCY + gsRadarY + ( sHeight /2 ) );

	// WANNE: Check if the tactical map fits in the whole radar map. If so, disable scrolling in radar map. [2007-05-14]
	fAllowRadarMovementHor = TRUE;
	fAllowRadarMovementVer = TRUE;
	if ((sRadarBRX - sRadarTLX) > RADAR_WINDOW_WIDTH)
	{
		fAllowRadarMovementHor = FALSE;
	}

	if ((sRadarBRY - sRadarTLY) > RADAR_WINDOW_HEIGHT)
	{
		fAllowRadarMovementVer = FALSE;
	}


	pDestBuf = LockVideoSurface( FRAME_BUFFER, &uiDestPitchBYTES );
	
	// CHRISL:
	SetClippingRegionAndImageWidth( uiDestPitchBYTES, gsRadarX, gsRadarY, ( gsRadarX + RADAR_WINDOW_WIDTH - 1 ), ( gsRadarY + RADAR_WINDOW_HEIGHT - 1 ) );

	if( !fMapScreen )
	{
		// WANNE: Correct radar rectangle size if it is too large to fit in radar screen [2007-05-14]
		if (fAllowRadarMovementHor == FALSE)
		{
			sRadarTLX = RADAR_WINDOW_TM_X;
			sRadarBRX = RADAR_WINDOW_TM_X + RADAR_WINDOW_WIDTH;
		}

		if (fAllowRadarMovementVer == FALSE)
		{
			sRadarTLY = RADAR_WINDOW_TM_Y;
			sRadarBRY = RADAR_WINDOW_TM_Y + RADAR_WINDOW_HEIGHT;
		}

		usLineColor = Get16BPPColor( FROMRGB( 0, 255, 0 ) );
		RectangleDraw( TRUE, sRadarTLX, sRadarTLY, sRadarBRX, sRadarBRY - 1, usLineColor, pDestBuf );
	}

	if( fMapScreen && ( fShowMapInventoryPool == TRUE ) )
	{
		INT32 iNumberOfItems = 0;

		iNumberOfItems = GetTotalNumberOfItems( );

		for( iCounter = 0; iCounter < MAP_INVENTORY_POOL_SLOT_COUNT; iCounter++ )
		{

			iItemNumber = iCounter + iCurrentInventoryPoolPage * MAP_INVENTORY_POOL_SLOT_COUNT;
			// stolen item
			if( ( pInventoryPoolList[ iItemNumber ].object.exists() == false )||( pInventoryPoolList[ iItemNumber ].sGridNo == 0 ) )
			{
				// yep, continue on
				continue;
			}

			ConvertGridNoToXY( pInventoryPoolList[ iItemNumber ].sGridNo, &sXSoldPos, &sYSoldPos );
			GetWorldXYAbsoluteScreenXY( sXSoldPos, sYSoldPos, &sXSoldScreen, &sYSoldScreen );

			// get radar x and y postion
			sXSoldRadar = (INT16)( sXSoldScreen * gdScaleX );
			sYSoldRadar = (INT16)( sYSoldScreen * gdScaleY );


			// Add starting relative to interface
			sXSoldRadar += RADAR_WINDOW_TM_X;
			sYSoldRadar += gsRadarY;

			if( ( fFlashHighLightInventoryItemOnradarMap ) )
			{
				usLineColor = Get16BPPColor( FROMRGB(	0,	255,	0 ) );

			}
			else
			{
				// DB Need to add a radar color for 8-bit
				usLineColor = Get16BPPColor( FROMRGB(	255,	255,	255 ) );
			}

			if( iCurrentlyHighLightedItem == iCounter )
			{
				RectangleDraw( TRUE, sXSoldRadar, sYSoldRadar, sXSoldRadar + 1, sYSoldRadar + 1, usLineColor, pDestBuf );
			}
		}
	}

	if( !fMapScreen )
	{
		// RE-RENDER RADAR
		for ( cnt = 0; cnt < RadarSoldierCount( fStaticPresentation ); cnt++ )
		{
			pSoldier = RadarSoldier( cnt, fStaticPresentation );

			if ( pSoldier != NULL )
			{
				// Don't place guys in radar until visible!
				if ( pSoldier->awareness().visibility() == -1 && !(gTacticalStatus.uiFlags&SHOW_ALL_MERCS) && !(pSoldier->featureFlags().eventFlags() & SOLDIER_MISC_XRAYED) )
				{
#ifdef ENABLE_MP_FRIENDLY_PLAYERS_SHARE_SAME_FOV
					continue;// ie dont render
#else
					if(is_networked && pSoldier->roster().side()==0)
					{
					}
					else
					{
						continue;// ie dont render
					}
#endif
				}

				// Don't render guys if they are dead!
				if ( ( pSoldier->status().flags() & SOLDIER_DEAD ) )
				{
					continue;
				}

				// Don't render crows
				if ( pSoldier->identity().bodyType() == CROW )
				{
					continue;
				}

				// Get FULL screen coordinate for guy's position
				// Getxy from gridno
				ConvertGridNoToXY( pSoldier->position().gridNo(), &sXSoldPos, &sYSoldPos );
				GetWorldXYAbsoluteScreenXY( sXSoldPos, sYSoldPos, &sXSoldScreen, &sYSoldScreen );

				sXSoldRadar = (INT16)( sXSoldScreen * gdScaleX );
				sYSoldRadar = (INT16)( sYSoldScreen * gdScaleY );

				if ( !SoldierOnVisibleWorldTile( pSoldier ) )
				{
					continue;
				}

				// Add starting relative to interface
				sXSoldRadar += gsRadarX;
				sYSoldRadar += gsRadarY;
				

				// Are we a selected guy?
				if ( pSoldier->identity().id() == gusSelectedSoldier )
				{
					if ( gfRadarCurrentGuyFlash )
					{
						usLineColor = 0;
					}
					else
					{
						// If on roof, make darker....
						if ( pSoldier->position().level() > 0 )
						{
							usLineColor = Get16BPPColor( FROMRGB( 150, 150, 0 ) );
						}
						else
						{
							usLineColor = Get16BPPColor( gTacticalStatus.Team[ pSoldier->roster().team() ].RadarColor );
						}
					}
				}
				else
				{
					usLineColor = Get16BPPColor( gTacticalStatus.Team[ pSoldier->roster().team() ].RadarColor );
						
					if ( pSoldier->roster().team() == CIV_TEAM )
					{
						// Override civ team with red if hostile...
						if ( pSoldier->roster().side() != gbPlayerNum && !pSoldier->aiBehavior().neutral() )
							usLineColor = Get16BPPColor( FROMRGB( 255, 0, 0 ) );
						// if uncovered, different colour (so the player doesn't have to search for us)
						else if ( gGameExternalOptions.fKnownNPCsUseDifferentColour && pSoldier->identity().profile() != NO_PROFILE && !zHiddenNames[pSoldier->identity().profile()].Hidden )
							usLineColor = Get16BPPColor( FROMRGB( 0, 0, 255 ) );
					}

					// Flugente 18-04-15: observed an odd bug: if we play with a release build and see a creature for the first time, their overhead/radar map pins do not have the correct colour.
					// Bizarrely enough, the issue seems dependent on the colour value (pink, RGB: 255/0/255) itself.
					// Saving and reloading solves the issue, but I am not sure why. As a fix we now use a slightly dampened pink.
					if ( pSoldier->roster().team() == CREATURE_TEAM )
					{
						usLineColor = Get16BPPColor( FROMRGB( 247, 0, 247 ) );
					}

					// Flugente: if we are a (still covert) enemy assassin, colour us like militia, so that the player wont notice us
					if ( pSoldier->featureFlags().primaryFlags() & SOLDIER_ASSASSIN && pSoldier->featureFlags().primaryFlags() & SOLDIER_COVERT_SOLDIER )
						usLineColor = Get16BPPColor( gTacticalStatus.Team[ MILITIA_TEAM ].RadarColor );

					// Render different color if an enemy and he's unconscious
					if ( pSoldier->roster().team() != gbPlayerNum && pSoldier->vitals().health() < OKLIFE )
					{
						usLineColor = Get16BPPColor( FROMRGB( 128, 128, 128 ) );
					}

					// If on roof, make darker....
					if ( pSoldier->roster().team() == gbPlayerNum && pSoldier->position().level() > 0 )
					{
						usLineColor = Get16BPPColor( FROMRGB( 150, 150, 0 ) );
					}
				}

				RectangleDraw( TRUE, sXSoldRadar, sYSoldRadar, sXSoldRadar+1, sYSoldRadar+1, usLineColor, pDestBuf );
			}
		}
	}

	UnLockVideoSurface( FRAME_BUFFER );
	
	if( fMapScreen && ( fShowMapInventoryPool == TRUE ) )
	{
		// CHRISL:
		InvalidateRegion( gsRadarX, gsRadarY,
										gsRadarX + RADAR_WINDOW_WIDTH,
										gsRadarY + RADAR_WINDOW_HEIGHT );
	}
}

static void WorldCenterFromRadarCoords( INT16 sRadarX, INT16 sRadarY, INT16 *psNewCenterWorldX, INT16 *psNewCenterWorldY );

void AdjustWorldCenterFromRadarCoords( INT16 sRadarX, INT16 sRadarY )
{
	INT16 sNewCenterWorldX, sNewCenterWorldY;

	WorldCenterFromRadarCoords( sRadarX, sRadarY, &sNewCenterWorldX, &sNewCenterWorldY );

	SetRenderCenter( sNewCenterWorldX, sNewCenterWorldY );
}

BOOLEAN WorldCenterFromRadarPointForStaticPresentation( INT16 sMouseX, INT16 sMouseY, INT16 *psWorldX, INT16 *psWorldY )
{
	// A map that fits in the radar does not move, as RadarRegionButtonCallback has it.
	if ( !fAllowRadarMovementHor && !fAllowRadarMovementVer )
	{
		return( FALSE );
	}

	WorldCenterFromRadarCoords(
		fAllowRadarMovementHor ? (INT16)( sMouseX - gsRadarX - ( RADAR_WINDOW_WIDTH / 2 ) ) : 0,
		fAllowRadarMovementVer ? (INT16)( sMouseY - gsRadarY - ( RADAR_WINDOW_HEIGHT / 2 ) ) : 0,
		psWorldX, psWorldY );
	return( TRUE );
}

static void WorldCenterFromRadarCoords( INT16 sRadarX, INT16 sRadarY, INT16 *psNewCenterWorldX, INT16 *psNewCenterWorldY )
{
	INT16 sScreenX, sScreenY;
	INT16	sTempX_W, sTempY_W;
	INT16 sNumXSteps, sNumYSteps;

	// Use radar scale values to get screen values, then convert ot map values, rounding to nearest middle tile
	sScreenX = (INT16) ( sRadarX / gdScaleX );
	sScreenY = (INT16) ( sRadarY / gdScaleY );

	// Adjust to viewport start!
	sScreenX -= ( ( gsVIEWPORT_END_X - gsVIEWPORT_START_X ) /2 );
	sScreenY -= ( ( gsVIEWPORT_END_Y - gsVIEWPORT_START_Y ) /2 );

	//Make sure these coordinates are multiples of scroll steps
	sNumXSteps = sScreenX	/ SCROLL_X_STEP;
	sNumYSteps = sScreenY / SCROLL_Y_STEP;

	sScreenX = ( sNumXSteps * SCROLL_X_STEP );
	sScreenY = ( sNumYSteps * SCROLL_Y_STEP );

	// Adjust back
	sScreenX += ( ( gsVIEWPORT_END_X - gsVIEWPORT_START_X	) /2 );
	sScreenY += ( ( gsVIEWPORT_END_Y - gsVIEWPORT_START_Y	) /2 );

	// Subtract world center
	//sScreenX += gsCX;
	//sScreenY += gsCY;

	// Convert these into world coordinates
	FromScreenToCellCoordinates( sScreenX, sScreenY, &sTempX_W, &sTempY_W );

	// Adjust these to world center
	*psNewCenterWorldX = (INT16)(gCenterWorldX + sTempX_W);
	*psNewCenterWorldY = (INT16)(gCenterWorldY + sTempY_W);
}

void DisableRadarScreenRender( void )
{
	fRenderRadarScreen = FALSE;
	return;
}

void EnableRadarScreenRender( void )
{
	fRenderRadarScreen = TRUE;
	return;
}

void ToggleRadarScreenRender( void )
{
	fRenderRadarScreen = ! fRenderRadarScreen;
	return;
}

// the picture behind the squad list, over the radar's end of the panel
BOOLEAN BlitSquadListPanel( void )
{
	VOBJECT_DESC	VObjectDesc;
	HVOBJECT hHandle;
	UINT32 uiHandle;

	VObjectDesc.fCreateFlags=VOBJECT_CREATE_FROMFILE;
	FilenameForBPP("INTERFACE\\squadpanel.sti", VObjectDesc.ImageFile);
	CHECKF(AddVideoObject(&VObjectDesc, &uiHandle));

	GetVideoObject(&hHandle, uiHandle);
	INT32 xCoord = (xResOffset + xResSize - 102 - 1);
	if (isWidescreenUI())
	{
		xCoord += 224;
	}
	BltVideoObject( guiSAVEBUFFER, hHandle, 0, xCoord, gsVIEWPORT_END_Y, VO_BLT_SRCTRANSPARENCY,NULL );
	RestoreExternBackgroundRect(xCoord, gsVIEWPORT_END_Y, 102,( INT16 ) ( SCREEN_HEIGHT - gsVIEWPORT_END_Y ) );

	DeleteVideoObjectFromIndex( uiHandle );
	return( TRUE );
}

BOOLEAN CreateDestroyMouseRegionsForSquadList( void )
{
	// will check the state of renderradarscreen flag and decide if we need to create mouse regions for
	static BOOLEAN fCreated = FALSE;
	INT16 sCounter = 0;

	if( ( fRenderRadarScreen == FALSE ) && ( fCreated == FALSE ) )
	{
		// create regions
		// load graphics
		CHECKF(BlitSquadListPanel());

		INT16 sVisible = 0;
		for( sCounter = 0; sCounter < NUMBER_OF_SQUADS; sCounter++ )
		{
			// only squads present on the current tactical map are listed and selectable
			if( IsSquadOnCurrentTacticalMap( sCounter ) == FALSE )
				continue;

			INT16 sX0, sY0, sX1, sY1;
			GetSquadListSlotRect( sVisible, &sX0, &sY0, &sX1, &sY1 );

			MSYS_DefineRegion( &gRadarRegionSquadList[ sVisible ], sX0, sY0, sX1, sY1, MSYS_PRIORITY_HIGHEST,
						0, TacticalSquadListMvtCallback, TacticalSquadListBtnCallBack );

			// store the real squad index, so the mvt/btn callbacks select correctly
			MSYS_SetRegionUserData( &gRadarRegionSquadList[ sVisible ], 0, sCounter );

			sVisible++;
		}
		gsNumSquadListRegions = sVisible;

		// reset the highlighted line
		sSelectedSquadLine = -1;

		// set fact regions are created
		fCreated = TRUE;
	}
	else if( ( fRenderRadarScreen == TRUE ) && ( fCreated == TRUE ) )
	{
		// destroy regions

		for( sCounter = 0; sCounter < gsNumSquadListRegions; sCounter++ )
		{
		MSYS_RemoveRegion( &gRadarRegionSquadList[ sCounter ] );
		}
		gsNumSquadListRegions = 0;

		// set fact regions are destroyed
		fCreated = FALSE;


		if ( GetCurrentScreen() == GAME_SCREEN )
		{
			// dirty region
			fInterfacePanelDirty = DIRTYLEVEL2;

			MarkButtonsDirty( );

			// re render region
			RenderTacticalInterface( );

			RenderButtons( );

			// if game is paused, then render paused game text
			RenderPausedGameBox( );
		}

	}

	return( TRUE );
}


// One squad's name in the sVisible-th place of the list.
static void RenderSquadListRow( INT16 sVisible, INT16 sSquad, BOOLEAN fHovered, BOOLEAN fCurrent )
{
	INT16 sX, sY;
	CHAR16 sString[40];

	// the name to display for this squad
	const STR16 pName = ( gGameExternalOptions.fUseXMLSquadNames && sSquad < (INT16)gSquadNameVector.size() )
							? ( swprintf( sString, L"%s", gSquadNameVector[sSquad].c_str() ), sString )
							: pSquadMenuStrings[ sSquad ];

	// position: same packed slot the mouse region uses, so text lines up with hover
	INT16 sX0, sY0, sX1, sY1;
	GetSquadListSlotRect( sVisible, &sX0, &sY0, &sX1, &sY1 );

	// vertically center within the row, then left-align with a small inset
	FindFontCenterCoordinates( sX0, sY0, RADAR_WINDOW_WIDTH / 2 - 1, (INT16)( sY1 - sY0 ), pName, SQUAD_FONT, &sX, &sY );
	sX = (INT16)( sX0 + 2 );

	// colour: hovered = white, current squad = light green, otherwise dark green
	if( fHovered )
		SetFontForeground( FONT_WHITE );
	else if( fCurrent )
		SetFontForeground( FONT_LTGREEN );
	else
		SetFontForeground( FONT_DKGREEN );

	SetFontBackground( FONT_BLACK );

	mprintf( sX, sY, pName );
}

void RenderSquadList( void )
{
	// show list of squads
	INT16 sCounter = 0;

	// clear region
	// CHRISL:
	RestoreExternBackgroundRect( gsRadarX, gsRadarY, RADAR_WINDOW_WIDTH , SQUAD_REGION_HEIGHT );

	// fill area
	// CHRISL:
	ColorFillVideoSurfaceArea( FRAME_BUFFER, RADAR_WINDOW_TM_X, RADAR_WINDOW_TM_Y, RADAR_WINDOW_TM_X + RADAR_WINDOW_WIDTH, RADAR_WINDOW_TM_Y + SQUAD_REGION_HEIGHT , Get16BPPColor( FROMRGB(0,0,0) ) );

	// set font
	SetFont( SQUAD_FONT );

	INT16 sVisible = 0;
	for( sCounter = 0; sCounter < NUMBER_OF_SQUADS; sCounter++ )
	{
		// only squads present on the current tactical map are listed (matches the
		// clickable regions built in CreateDestroyMouseRegionsForSquadList)
		if( IsSquadOnCurrentTacticalMap( sCounter ) == FALSE )
			continue;

		RenderSquadListRow( sVisible, sCounter, sSelectedSquadLine == sCounter, CurrentSquad( ) == ( INT32 ) sCounter );
		sVisible++;
	}
}

INT16 SquadListRowForStaticPresentation( INT16 sRows, INT16 sMouseX, INT16 sMouseY )
{
	for( INT16 sRow = 0; sRow < sRows; sRow++ )
	{
		INT16 sX0, sY0, sX1, sY1;
		GetSquadListSlotRect( sRow, &sX0, &sY0, &sX1, &sY1 );
		if( sMouseX >= sX0 && sMouseX <= sX1 && sMouseY >= sY0 && sMouseY < sY1 )
			return( sRow );
	}
	return( -1 );
}

void RenderSquadListForStaticPresentation( const INT16 *psSquads, INT16 sRows, INT16 sCurrentSquad, INT16 sHoveredRow )
{
	RestoreExternBackgroundRect( RADAR_WINDOW_TM_X, RADAR_WINDOW_TM_Y, RADAR_WINDOW_WIDTH, SQUAD_REGION_HEIGHT );
	ColorFillVideoSurfaceArea( FRAME_BUFFER, RADAR_WINDOW_TM_X, RADAR_WINDOW_TM_Y, RADAR_WINDOW_TM_X + RADAR_WINDOW_WIDTH, RADAR_WINDOW_TM_Y + SQUAD_REGION_HEIGHT, Get16BPPColor( FROMRGB(0,0,0) ) );
	SetFont( SQUAD_FONT );
	for( INT16 sRow = 0; sRow < sRows; sRow++ )
	{
		if( psSquads[ sRow ] >= 0 && psSquads[ sRow ] < NUMBER_OF_SQUADS )
			RenderSquadListRow( sRow, psSquads[ sRow ], sRow == sHoveredRow, psSquads[ sRow ] == sCurrentSquad );
	}
}

void TacticalSquadListMvtCallback( MOUSE_REGION * pRegion, INT32 iReason )
{
	INT32 iValue = -1;

	iValue = MSYS_GetRegionUserData( pRegion, 0 );

	if (iReason & MSYS_CALLBACK_REASON_GAIN_MOUSE )
	{
		if( IsSquadOnCurrentTacticalMap( iValue ) == TRUE )
		{
			sSelectedSquadLine = ( INT16 )iValue;
		}
	}
	if (iReason & MSYS_CALLBACK_REASON_LOST_MOUSE )
	{
		sSelectedSquadLine = -1;
	}

	return;

}


void TacticalSquadListBtnCallBack(MOUSE_REGION * pRegion, INT32 iReason )
{
	// btn callback handler for team list info region
	INT32 iValue = 0;

	iValue = MSYS_GetRegionUserData( pRegion, 0 );

	if (iReason & MSYS_CALLBACK_REASON_LBUTTON_UP)
	{
		// find out if this squad is valid and on this map..if so, set as selected
		if( IsSquadOnCurrentTacticalMap( iValue ) == TRUE )
		{
			// ok, squad is here, set as selected
			SetCurrentSquad( iValue, FALSE );

			// stop showing
			fRenderRadarScreen = TRUE;
		}
	}

	return;
}
