#ifndef __AUTO_RESOLVE_INTERNAL_H
#define __AUTO_RESOLVE_INTERNAL_H

// The autoresolve screen's own cells and state, for the files that make up autoresolve:
// "Auto Resolve.cpp" is stock's screen and battle, "Auto Resolve Coop.cpp" lets a
// dedicated server fight that battle step by step and a co-op client draw it.

#include "types.h"
#include "mousesystem.h"

class TacticalActor;
class OBJECTTYPE;

#define MAX_AR_TEAM_SIZE 255 // Must fit in 8 bits

//button images
enum
{
	PAUSE_BUTTON,
	PLAY_BUTTON,
	FAST_BUTTON,
	FINISH_BUTTON,
	YES_BUTTON,
	NO_BUTTON,
	BANDAGE_BUTTON,
	RETREAT_BUTTON,
	DONEWIN_BUTTON,
	DONELOSE_BUTTON,
	NUM_AR_BUTTONS
};


typedef struct SOLDIERCELL
{
	TacticalActor *pSoldier;
	MOUSE_REGION *pRegion; //only used for player mercs.
	UINT32 uiVObjectID;
	UINT16 usIndex;
	UINT32 uiFlags;
	UINT16 usFrame;
	INT16 xp, yp;
	UINT16 usAttack, usDefence;
	UINT32 usNextAttack;
	UINT16 usNextHit[3];
	UINT16 usHitDamage[3];
	struct SOLDIERCELL *pAttacker[3];
	UINT32 uiFlashTime;
	INT8 bWeaponSlot;
}SOLDIERCELL;

typedef struct AUTORESOLVE_STRUCT
{
	SOLDIERCELL *pRobotCell;

	//IDs into the graphic images
	INT32 iPanelImages;
	INT32 iButton[ NUM_AR_BUTTONS ];
	INT32 iButtonImage[ NUM_AR_BUTTONS ];
	INT32 iFaces; //for generic civs and enemies
    // WDS - make number of mercenaries, etc. be configurable
	//INT32 iMercFaces[CODE_MAXIMUM_NUMBER_OF_PLAYER_SLOTS]; //for each merc face
	INT32 iIndent;
	INT32 iInterfaceBuffer;
	INT32 iNumMercFaces;
	INT32 iActualMercFaces; //this represents the real number of merc faces.	Because
													//my debug mode allows to freely add and subtract mercs, we
													//can add/remove temp mercs, but we don't want to remove the
													//actual mercs.
	UINT32 uiTimeSlice;
	UINT32 uiTotalElapsedBattleTimeInMilliseconds;
	UINT32 uiPrevTime, uiCurrTime;
	UINT32 uiStartExpanding;
	UINT32 uiEndExpanding;
	UINT32 uiPreRandomIndex;

	SGPRect Rect, ExRect;

	UINT32 usPlayerAttack;
	UINT32 usPlayerDefence;
	UINT32 usEnemyAttack;
	UINT32 usEnemyDefence;
	INT16 sWidth, sHeight;
	INT16 sCenterStartX;

	UINT8 ubEnemyLeadership;
	UINT8 ubPlayerLeadership;
	UINT16 ubMercs, ubCivs, ubEnemies;
	UINT16 ubAdmins, ubTroops, ubElites, ubTanks, ubJeeps, ubRobots;
	UINT16 ubYMCreatures, ubYFCreatures, ubAMCreatures, ubAFCreatures;
	UINT16 ubBloodcats;
	UINT16 ubZombies;
	UINT16 ubBandits;
	UINT16 ubAliveMercs, ubAliveCivs, ubAliveEnemies;
	UINT8 ubMercCols, ubMercRows;
	UINT8 ubEnemyCols, ubEnemyRows;
	UINT8 ubCivCols, ubCivRows;
	UINT8 ubTimeModifierPercentage;
	UINT8 ubSectorX, ubSectorY;
	INT8 bVerticalOffset;

	BOOLEAN fRenderAutoResolve;
	BOOLEAN fExitAutoResolve;
	BOOLEAN fPaused;
	BOOLEAN fDebugInfo;
	BOOLEAN ubBattleStatus;
	BOOLEAN fUnlimitedAmmo;
	BOOLEAN fSound;
	BOOLEAN ubPlayerDefenceAdvantage;
	BOOLEAN ubEnemyDefenceAdvantage;
	BOOLEAN fInstantFinish;
	BOOLEAN fAllowCapture;
	BOOLEAN fPlayerRejectedSurrenderOffer;
	BOOLEAN fPendingSurrender;
	BOOLEAN fExpanding;
	BOOLEAN fShowInterface;
	BOOLEAN fEnteringAutoResolve;
	BOOLEAN fMoraleEventsHandled;
	BOOLEAN fCaptureNotPermittedDueToEPCs;

	MOUSE_REGION AutoResolveRegion;

}AUTORESOLVE_STRUCT;

//Classifies the type of soldier the soldier cell is
#define CELL_MERC							0x00000001
#define CELL_MILITIA					0x00000002
#define CELL_ELITE						0x00000004
#define CELL_TROOP						0x00000008
#define	CELL_ADMIN						0x00000010
#define CELL_AF_CREATURE			0x00000020
#define CELL_AM_CREATURE			0x00000040
#define CELL_YF_CREATURE			0x00000080
#define CELL_YM_CREATURE			0x00000100
//The team leader is the one with the highest leadership.
//There can only be one teamleader per side (mercs/civs and enemies)
#define CELL_TEAMLEADER				0x00000200
//Combat flags
#define CELL_FIREDATTARGET		0x00000400
#define CELL_DODGEDATTACK			0x00000800
#define CELL_HITBYATTACKER		0x00001000
#define CELL_HITLASTFRAME			0x00002000
//Cell statii
#define CELL_SHOWRETREATTEXT	0x00004000
#define CELL_RETREATING				0x00008000
#define CELL_RETREATED				0x00010000
#define CELL_DIRTY						0x00020000
#define CELL_PROCESSED				0x00040000
#define CELL_ASSIGNED					0x00080000
#define CELL_EPC							0x00100000
#define CELL_ROBOT						0x00200000
#define CELL_TANK						0x00400000
#define CELL_JEEP						0x00800000
#define CELL_BLOODCAT					0x01000000
#define CELL_ZOMBIE						0x02000000
#define CELL_BANDIT						0x04000000
#define CELL_ENEMYROBOT					0x08000000
//Co-op: this merc laid down their arms while others fight on. They are out of the battle
//like somebody who retreated, but cannot walk away if nobody is left to free them.
#define CELL_SURRENDERED				0x10000000

//Combined flags
#define CELL_PLAYER						( CELL_MERC | CELL_MILITIA )
#define CELL_ENEMY						( CELL_ELITE | CELL_TROOP | CELL_ADMIN | CELL_TANK | CELL_JEEP | CELL_BANDIT | CELL_ENEMYROBOT )
#define CELL_FEMALECREATURE				( CELL_AF_CREATURE | CELL_YF_CREATURE )
#define CELL_MALECREATURE				( CELL_AM_CREATURE | CELL_YM_CREATURE )
#define CELL_BUG						( CELL_FEMALECREATURE | CELL_MALECREATURE )
#define CELL_CREATURE					( CELL_BUG | CELL_BLOODCAT | CELL_ZOMBIE )

#define CELL_INVOLVEDINCOMBAT ( CELL_FIREDATTARGET | CELL_DODGEDATTACK | CELL_HITBYATTACKER )

enum
{
	BATTLE_IN_PROGRESS,
	BATTLE_VICTORY,
	BATTLE_DEFEAT,
	BATTLE_RETREAT,
	BATTLE_SURRENDERED,
	BATTLE_CAPTURED
};

//panel pieces
enum
{
	TL_BORDER,
	T_BORDER,
	TR_BORDER,
	L_BORDER,
	C_TEXTURE,
	R_BORDER,
	BL_BORDER,
	B_BORDER,
	BR_BORDER,
	TOP_MIDDLE,
	AUTO_MIDDLE,
	BOT_MIDDLE,
	MERC_PANEL,
	OTHER_PANEL,
};

//Dynamic globals -- to conserve memory, all global variables are allocated upon entry
//and deleted before we leave.
extern AUTORESOLVE_STRUCT *gpAR;
extern SOLDIERCELL *gpMercs;
extern SOLDIERCELL *gpCivs;
extern SOLDIERCELL *gpEnemies;
extern INT32 giMaxEnemiesToRender;
extern INT32 giMaxMilitiaToRender;

// Stock's steps, in the order the screen runs them.
void AllocateAutoResolveState( UINT8 ubSectorX, UINT8 ubSectorY );
void CalculateAutoResolveInfo();
void CalculateSoldierCells( BOOLEAN fReset );
void CalculateRowsAndColumns();
void CreateAutoResolveParticipants();
void DetermineTeamLeader( BOOLEAN fFriendlyTeam );
void CalculateAttackValues();
void ProcessBattleFrame();
void HandleAutoResolveBattleEnd();
void RemoveAutoResolveInterface( BOOLEAN fDeleteForGood );

// What the buttons do.
void RetreatFromAutoResolve( BOOLEAN (*fLeaves)( const SOLDIERCELL *pCell ), BOOLEAN fMilitia );
void RetreatMercFromAutoResolve( SOLDIERCELL *pCell );
OBJECTTYPE* FindMedicalKit();
// Whether everybody was bandaged.
BOOLEAN AutoBandageMercs();

// The window.
void LoadAutoResolvePictures();
void LoadAutoResolveMercFace( SOLDIERCELL *pCell, BOOLEAN fIMP, UINT8 ubFaceIndex );
void BuildInterfaceBuffer();
void RenderAutoResolve();
void RenderSoldierCell( SOLDIERCELL *pCell );
// Its words, for a co-op client, which draws the buttons itself.
enum AUTORESOLVE_WORD
{
	AR_WORD_NONE,
	AR_WORD_RETREAT,
	AR_WORD_DONE,
	AR_WORD_NOBODY_BLEEDS,
	AR_WORD_NO_DOCTOR,
	AR_WORD_NO_KIT,
	AR_WORD_BANDAGE,
	AR_WORD_ALL_BANDAGED,
	AR_WORD_SOME_STILL_BLEED,
	AR_WORD_OK,
};
STR16 AutoResolveWord( AUTORESOLVE_WORD word );

// The dedicated co-op server: stock's battle without the screen.
#define HEADLESS_AUTORESOLVE_MAX_MS ( 6u * 60u * 60u * 1000u )
extern bool gfHeadlessAutoResolve;
extern bool gfHeadlessAutoResolveStalled;
extern UINT32 guiHeadlessAutoResolveLimit;
// The caller's own clock while the game's stands still; 0 = the game's.
extern UINT32 guiAutoResolveClock;
// The window only shows a battle that is fought elsewhere.
extern bool gfAutoResolveWatched;
void SetUpHeadlessAutoResolve( UINT8 ubSectorX, UINT8 ubSectorY, BOOLEAN fWakeUp );
struct GROUP;
enum class NativeHeadlessAutoResolveResult : unsigned char;
NativeHeadlessAutoResolveResult CheckMilitiaAutoResolve( GROUP& attacker, bool& unconscious );
NativeHeadlessAutoResolveResult CheckCreatureAutoResolve( UINT8 x, UINT8 y, bool& unconscious );

// "Auto Resolve Coop.cpp": what a battle without a screen would let its players hear.
void RecordAutoResolveSample( UINT32 usNum, UINT32 ubVolume );
void RecordAutoResolveBattleSound( const SOLDIERCELL *pCell, UINT8 ubSound );
// Nobody fights on. TRUE: everybody left laid down their arms. FALSE: some got away, and
// whoever laid down their arms is the enemy's prisoner now.
bool SettleAutoResolvePrisoners();
// A squad that won and only passed through: it goes on after the battle is closed.
void PostponeAutoResolveArrival( UINT8 ubGroupID );

#endif
