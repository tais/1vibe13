#ifndef __RADAR_SCREEN_H
#define __RADAR_SCREEN_H


// RADAR MOUSE REGION STUFF
void RadarRegionMoveCallback( MOUSE_REGION * pRegion, INT32 iReason );
void RadarRegionButtonCallback( MOUSE_REGION * pRegion, INT32 iReason );

BOOLEAN LoadRadarScreenBitmap( const CHAR8 *aFilename );

// CHRISL: Changed radar coord defines to standard variables and moved definition to radar screen.cpp
// RADAR WINDOW DEFINES
extern INT16	RADAR_WINDOW_TM_X;
extern INT16	RADAR_WINDOW_SM_X;
extern INT16	RADAR_WINDOW_TM_Y;
extern INT16	RADAR_WINDOW_SM_Y;
extern INT16	RADAR_WINDOW_WIDTH;
extern INT16	RADAR_WINDOW_HEIGHT;
extern INT16	RADAR_WINDOW_STRAT_X;
extern INT16	RADAR_WINDOW_STRAT_Y;

BOOLEAN InitRadarScreen( );
void RenderRadarScreen( );
void MoveRadarScreen( );

// The co-op client draws the same radar over a panel of its own: at the place
// it says, with night and blink taken from the server's time and its own clock,
// and with every person in the soldier slots. FALSE when there is no picture;
// the view and the people are drawn all the same.
BOOLEAN RenderRadarScreenForStaticPresentation( INT16 sRadarX, INT16 sRadarY, BOOLEAN fNight, BOOLEAN fFlash );
// Somebody no soldier slot of this process has (the X-ray device's), on the radar as it was
// last drawn, in stock's colours; fHostile: a civilian against us.
void DrawRadarPersonForStaticPresentation( INT32 sGridNo, UINT8 ubTeam, BOOLEAN fHostile, BOOLEAN fHelpless );
// The picture LoadRadarScreenBitmap loaded last, or 0.
UINT32 GetRadarScreenBitmap( void );
// Where a press on the radar puts the middle of the view; FALSE when the whole
// map is in view. For the radar as it was last drawn.
BOOLEAN WorldCenterFromRadarPointForStaticPresentation( INT16 sMouseX, INT16 sMouseY, INT16 *psWorldX, INT16 *psWorldY );

// The squad list that stands in the radar's place, for squads the co-op client names: its
// picture (once, over a panel drawn anew), its rows, and the row at a point or -1.
BOOLEAN BlitSquadListPanel( void );
void RenderSquadListForStaticPresentation( const INT16 *psSquads, INT16 sRows, INT16 sCurrentSquad, INT16 sHoveredRow );
INT16 SquadListRowForStaticPresentation( INT16 sRows, INT16 sMouseX, INT16 sMouseY );

// disable rendering of radar screen
void DisableRadarScreenRender( void );

// enable rendering of radar screen
void EnableRadarScreenRender( void );

// toggle rendering flag of radar screen
void ToggleRadarScreenRender( void );

// create destroy squad list regions as needed
BOOLEAN CreateDestroyMouseRegionsForSquadList( void );

// clear out the video object for the radar map
void ClearOutRadarMapImage( void );

// do we render the radar screen?..or the squad list?
extern BOOLEAN	fRenderRadarScreen;

#endif
