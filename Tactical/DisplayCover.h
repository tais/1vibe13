#ifndef _DISPLAY_COVER__H_
#define _DISPLAY_COVER__H_

#include "types.h"
#include <string>
#include <vector>

void DisplayRangeToTarget( TacticalActor *pSoldier, INT32 sTargetGridNo );
// The same lines, about this person or the tile, for whoever asks.
void DescribeRangeToTarget( TacticalActor *pSoldier, INT32 sTargetGridNo, TacticalActor *pFullTarget, std::vector<std::wstring>& lines );
void DisplayCover( BOOLEAN forceUpdate = FALSE);

void SwitchToMercView();
void SwitchToEnemyView();
void SwitchViewOff();

void ToggleMercView();
void ToggleEnemyView();

void	CalculateCoverFromSoldier( TacticalActor* pFromSoldier, const INT32& sTargetGridNo, const BOOLEAN& fRoof, INT8& bCover, TacticalActor* pToSoldier = NULL );
BOOLEAN CanSoldierSeeFloor( TacticalActor* pSoldier, INT32 sGridNo, INT8 bLevel );

// Flugente: all different overlays in one enum
enum OVERLAY_VALUES
{
	INVALID_COVER = -1,
	NO_COVER,
	MIN_COVER,
	MED_COVER,
	MAX_COVER,

	NO_SEE,
	MIN_SEE,
	MED_SEE,
	MAX_SEE,

	MINES_ALL,
	MINE_BOMB,
	MINE_WIRE,
	MINE_BOMB_AND_WIRE,
	MINES_NET_1,
	MINES_NET_2,
	MINES_NET_3,
	MINES_NET_4,
	MINES_LVL_1,
	MINES_LVL_2,
	MINES_LVL_3,
	MINES_LVL_4,
	MAX_MINES,

	TRAIT_ALL,
	TRAIT_1,
	TRAIT_2,
	MAX_TRAIT,

	TRACKS_VERYOLD,
	TRACKS_OLD,
	TRACKS_RECENT,
	TRACKS_BLOOD,
	MAX_TRACKS,

	FORTIFICATIONNODE_REMOVE,
	FORTIFICATIONNODE_ADJACENTADJUSTMENT,
	FORTIFICATIONNODE_NORMAL,
	MAX_FORTIFICATION,
};

enum COVER_DRAW_MODE {
	DRAW_MODE_OFF,

	COVER_DRAW_MERC_VIEW,
	COVER_DRAW_ENEMY_VIEW,

	MINES_DRAW_DETECT_ENEMY,
	MINES_DRAW_PLAYERTEAM_NETWORKS,
	MINES_DRAW_NETWORKCOLOURING,
	MINES_DRAW_NET_A,
	MINES_DRAW_NET_B,
	MINES_DRAW_NET_C,
	MINES_DRAW_NET_D,

	DRAW_MODE_TRAIT_RANGE,

	DRAW_MODE_TRACKER_SMELL,

	DRAW_MODE_FORTIFY,

	DRAW_MODE_WEAPONDATA,
};


// ----------------------------- Mines display after this ----------------------------------------
// added by Flugente: display of mine, bombs and tripwire

void SwitchToTrapNetworkView();
void SwitchToHostileTrapsView();
void SwitchMineViewOff();

void ToggleTrapNetworkView();
void ToggleHostileTrapsView();

// ----------------------------- trait range display after this ----------------------------------------
// added by Flugente: display of ranges and areas of effects for traits

void ToggleTraitRangeView(BOOLEAN fOn = TRUE);
void SetTraitToDisplay( UINT32 aTrait );
void SetGridNoForTraitDisplay( INT32 sGridNo );

// ----------------------------- the same for somebody else's screen ----------------------------------------
// A co-op server has no screen: it finds out what these displays show for a merc, and the
// player's client puts the colours on its own map.

struct OVERLAY_TILE
{
	INT32	sGridNo;
	BOOLEAN	fRoof;
	INT8	bOverlayType;
};

// 1 to 5 for SPECIALTILE_COVER_1 to SPECIALTILE_COVER_5.
UINT8 OverlayColour( INT8 bOverlayType );

// Traps, tracks and the building plan, on the ground and on the roofs.
void CollectOverlayTiles( TacticalActor* pSoldier, COVER_DRAW_MODE ubMode, std::vector<OVERLAY_TILE>& tiles );
// Every tile and roof within sRange of the merc, for the two views of cover, and their cover:
// from uiFirst on, for as long as fGoOn says. Returns the first one that is not done.
void CollectCoverTiles( TacticalActor* pSoldier, INT16 sRange, std::vector<OVERLAY_TILE>& tiles );
size_t CalculateCoverOfTiles( TacticalActor* pSoldier, COVER_DRAW_MODE ubMode, std::vector<OVERLAY_TILE>& tiles, size_t uiFirst, BOOLEAN ( *fGoOn )() );
// The tiles and roofs the weapon in the merc's hand reaches in the direction they look, no
// farther than sRange, and the chance to hit there with this much aiming (DRAW_MODE_WEAPONDATA).
void CollectShotTiles( TacticalActor* pSoldier, INT16 sRange, std::vector<OVERLAY_TILE>& tiles );
// The tile whose chance is shown at a tile: another one where somebody unseen stands, as
// the chance would differ there and give them away.
INT32 ShotTileToAsk( TacticalActor* pSoldier, INT32 sGridNo, BOOLEAN fRoof );
size_t CalculateShotsAtTiles( TacticalActor* pSoldier, INT16 sAimTime, std::vector<OVERLAY_TILE>& tiles, size_t uiFirst, BOOLEAN ( *fGoOn )() );

// One coloured tile on this machine's own map, and off again.
void PutOverlayTile( INT32 sGridNo, UINT8 ubColour, BOOLEAN fRoof );
void TakeOverlayTile( INT32 sGridNo, UINT8 ubColour, BOOLEAN fRoof );
// Whether it is still there: a map that was loaded again has none of them.
BOOLEAN OverlayTileLies( INT32 sGridNo, UINT8 ubColour, BOOLEAN fRoof );
// Whether the player looks at the roof of this tile rather than at its floor.
BOOLEAN IsTheRoofVisible( const INT32& sGridNo );

#endif
