#ifndef __OVERHEAD_H
#define __OVERHEAD_H

#include <string.h>
#include <stdio.h>
#include "types.h"
#include "Overhead Types.h"
#include "vobject.h"
#include <EditorMercs.h>
#include "Soldier Find.h"
#include "Campaign Types.h"		// added by Flugente for SECTORINFO and UNDERGROUND_SECTORINFO
#include "TacticalEntityHost.h"
#include <vector>

class TacticalActor;

#define             ADD_SOLDIER_NO_PROFILE_ID       200

#define MAX_REALTIME_SPEED_VAL                      10

// Enums for waiting for mercs to finish codes
enum
{   
    NO_WAIT_EVENT = 0,
    WAIT_FOR_MERCS_TO_WALKOFF_SCREEN,
    WAIT_FOR_MERCS_TO_WALKON_SCREEN,
    WAIT_FOR_MERCS_TO_WALK_TO_GRIDNO
};

// TACTICAL ENGINE STATUS FLAGS
typedef struct
{
    SoldierID   bFirstID;
    SoldierID   bLastID;
    COLORVAL    RadarColor;
    INT8        bSide;
    SoldierID   ubLastMercToRadio;
    INT8        bAwareOfOpposition;
    INT8        bHuman;
} TacticalTeamType;

// TacticalWorldSession owns the activity/count pair. The remaining team
// metadata stays in TacticalStatusType while legacy gameplay reads this
// narrow value API instead of writable duplicate fields.
INT16 GetTacticalTeamMenInSector( INT8 bTeam );
BOOLEAN IsTacticalTeamActive( INT8 bTeam );
BOOLEAN SetTacticalTeamPopulation(
    INT8 bTeam, INT16 menInSector, INT8 active );
void ResetTacticalTeamPopulations();

//for use with TacticalStatusType.ubEnemyIntention 
enum
{
    INTENTION_SCOUTING,
    INTENTION_PATROLLING,
    INTENTION_ATTACKING,
    INTENTION_DEFENDING,
    INTENTION_RETREATING
};

//for use with TacticalStatusType.ubEnemyIntendedRetreatDirection 
enum
{
    RETREAT_NORTH,
    RETREAT_EAST,
    RETREAT_SOUTH,
    RETREAT_WEST
};

#define PANIC_BOMBS_HERE        0x01
#define PANIC_TRIGGERS_HERE     0x02
#define NUM_PANIC_TRIGGERS      3
#define ENEMY_OFFERED_SURRENDER 0x01

// First slice of the gTacticalStatus decomposition (roadmap v2 #6): the
// "top message" banner state is a self-contained UI cluster, so it is grouped
// into its own named sub-struct. Access stays gTacticalStatus.combatUI.<field>.
struct CombatUIState
{
    BOOLEAN                 fInTopMessage;
    UINT8                   ubTopMessageType;
    CHAR16                  zTopMessageString[20];
};

struct TacticalStatusType
{
    UINT32                  uiFlags;
    TacticalTeamType        Team[ MAXTEAMS ];
    INT32                   sSlideTarget;
    INT16                   sSlideReason_UNUSED;
    UINT32                  uiTimeSinceMercAIStart;
    INT8                    fPanicFlags;
    INT32                   sPanicTriggerGridNoUnused;
    INT16                   sHandGrid;
    SoldierID               ubSpottersCalledForBy;
    SoldierID               ubTheChosenOne;
    UINT32                  uiTimeOfLastInput;
    UINT32                  uiTimeSinceDemoOn;
    UINT32                  uiCountdownToRestart;
    BOOLEAN                 fGoingToEnterDemo;
    BOOLEAN                 fNOTDOLASTDEMO;
    BOOLEAN                 fMultiplayer;
    BOOLEAN                 fCivGroupHostile[ NUM_CIV_GROUPS ];
    UINT8                   ubLastBattleSectorX;                    
    UINT8                   ubLastBattleSectorY;
    BOOLEAN                 fLastBattleWon;
    INT8                    bOriginalSizeOfEnemyForce;
    INT8                    bPanicTriggerIsAlarmUnused;
    BOOLEAN                 fVirginSector;
    BOOLEAN                 fEnemyInSector;
    BOOLEAN                 fInterruptOccurred;
    INT8                    bRealtimeSpeed;
    UINT8                   ubEnemyIntention;
    UINT8                   ubEnemyIntendedRetreatDirection;
    SoldierID               ubEnemySightingOnTheirTurnEnemyID;
    SoldierID               ubEnemySightingOnTheirTurnPlayerID;
    BOOLEAN                 fEnemySightingOnTheirTurn;
    BOOLEAN                 fAutoBandageMode;
    INT8                    bNumEnemiesFoughtInBattleUnused;
    UINT16                  ubEngagedInConvFromActionMercID;
    UINT16                  usTactialTurnLimitCounter;
    CombatUIState           combatUI;
    UINT16                  usTactialTurnLimitMax;
    UINT32                  uiTactialTurnLimitClock;
    BOOLEAN                 fTactialTurnLimitStartedBeep;
    INT8                    bBoxingState;
    INT8                    bConsNumTurnsNotSeen;
    UINT8                   ubArmyGuysKilled;

    INT32                   sPanicTriggerGridNo[ NUM_PANIC_TRIGGERS ];
    INT8                    bPanicTriggerIsAlarm[ NUM_PANIC_TRIGGERS ];
    UINT8                   ubPanicTolerance[ NUM_PANIC_TRIGGERS ];
    BOOLEAN                 fAtLeastOneGuyOnMultiSelect;
    BOOLEAN                 fKilledEnemyOnAttack;
    UINT16                  ubEnemyKilledOnAttack;
    INT8                    bEnemyKilledOnAttackLevel;
    UINT16                  ubEnemyKilledOnAttackLocation;
    BOOLEAN                 fItemsSeenOnAttack;
    BOOLEAN                 ubItemsSeenOnAttackSoldier;
    BOOLEAN                 fBeenInCombatOnce;
    UINT32                  usItemsSeenOnAttackGridNo;
    BOOLEAN                 fLockItemLocators;
    UINT8                   ubLastQuoteSaid;
    UINT8                   ubLastQuoteProfileNUm;
    BOOLEAN                 fCantGetThrough;
    INT32                   sCantGetThroughGridNo;
    INT32                   sCantGetThroughSoldierGridNo;
    SoldierID               ubCantGetThroughID;
    BOOLEAN                 fDidGameJustStart;
    BOOLEAN                 fStatChangeCheatOn;
    UINT8                   ubLastRequesterTargetID;
    BOOLEAN                 fGoodToAllowCrows;
    UINT8                   ubNumCrowsPossible;
    UINT32                  uiTimeCounterForGiveItemSrc;
    BOOLEAN                 fUnLockUIAfterHiddenInterrupt;
    INT8                    bNumFoughtInBattle[ MAXTEAMS ];
    UINT32                  uiDecayBloodLastUpdate;
    UINT32                  uiTimeSinceLastInTactical;
    BOOLEAN                 fHasAGameBeenStarted;
    INT8                    bConsNumTurnsWeHaventSeenButEnemyDoes;
    BOOLEAN                 fSomeoneHit;
    UINT32                  uiTimeSinceLastOpplistDecay;
    INT8                    bMercArrivingQuoteBeingUsed;
    UINT16                  ubEnemyKilledOnAttackKiller;
    BOOLEAN                 fCountingDownForGuideDescription;
    INT8                    bGuideDescriptionCountDown;
    UINT8                   ubGuideDescriptionToUse;
    INT8                    bGuideDescriptionSectorX;
    INT8                    bGuideDescriptionSectorY;
    INT8                    fEnemyFlags;
    BOOLEAN                 fAutoBandagePending;
    BOOLEAN                 fHasEnteredCombatModeSinceEntering;
    BOOLEAN                 fDontAddNewCrows;
    UINT8                   ubMorePadding;
    // SANDRO - added this
    SoldierID               ubLastRequesterSurgeryTargetID;
    // PADDING GONE!!!!!

};


extern UINT8    gbPlayerNum;
extern INT8     gbShowEnemies;

extern SoldierID    gusSelectedSoldier;

extern CHAR8    gzAlertStr[][ 30 ];
extern CHAR8    gzActionStr[][ 30 ];
extern CHAR8    gzDirectionStr[][ 30 ];

// TEMP FOR E3
extern UINT8    gubCurrentScene;
extern CHAR8    *GetSceneFilename(  );
extern INT8     ubLevelMoveLink[ 10 ];

extern BOOLEAN      gfMovingAnimation;


extern TacticalStatusType   gTacticalStatus;

#define OUR_TEAM_SIZE_NO_VEHICLE (gTacticalStatus.Team[ OUR_TEAM ].bLastID - gTacticalStatus.Team[ OUR_TEAM ].bFirstID + 1 - gGameExternalOptions.ubGameMaximumNumberOfPlayerVehicles)


BOOLEAN InitTacticalEngine( );
void ShutdownTacticalEngine( );


BOOLEAN InitOverhead( );
BOOLEAN ShutdownOverhead( );
BOOLEAN GetSoldier( TacticalActor **ppSoldier, SoldierID usSoldierIndex );

UINT32 CountNonVehiclesOnPlayerTeam( );

BOOLEAN NewOKDestination( TacticalActor * pCurrSoldier, INT32 sGridNo, BOOLEAN fPeopleToo, INT8 bLevel );

//Simple check to see if a (one-tiled) soldier can occupy a given location on the ground or roof.
extern BOOLEAN IsLocationSittable( INT32 iMapIndex, BOOLEAN fOnRoof );
extern BOOLEAN IsLocationSittableExcludingPeople( INT32 iMapIndex, BOOLEAN fOnRoof );
extern BOOLEAN FlatRoofAboveGridNo( INT32 iMapIndex );


BOOLEAN ExecuteOverhead( );
BOOLEAN ResetAllAnimationCache( );

void EndTurn( );
void EndTurn( UINT8 ubNextTeam );

void StartPlayerTeamTurn( BOOLEAN fDoBattleSnd, BOOLEAN fEnteringCombatMode );
void EndTacticalDemo( );

void SelectSoldier( SoldierID usSoldierID, BOOLEAN fAcknowledge, BOOLEAN fForceReselect    );

//Kaiden: Function declaration from UB to reveal all items after combat.
void RevealAllDroppedEnemyItems();

void LocateGridNo( INT32 sGridNo );
// Where a shot of this merc missed, for a player who wants to see that.
void LocateMiss( const TacticalActor& shooter, INT32 sGridNo );
void LocateSoldier( SoldierID usID, BOOLEAN fSetLocator);

void BeginTeamTurn( UINT8 ubTeam );
void SlideTo(SoldierID usSoldierID, BOOLEAN fSetLocator) ;
void SlideToLocation( INT32 sDestGridNo );

void RebuildAllSoldierShadeTables( );
void HandlePlayerTeamMemberDeath( TacticalActor *pSoldier );
SoldierID LastActiveTeamMember( UINT16 ubTeam );
BOOLEAN SoldierOnVisibleWorldTile( TacticalActor *pSoldier );

SoldierID FindNextActiveAndAliveMerc( TacticalActor *pSoldier, BOOLEAN fGoodForLessOKLife, BOOLEAN fOnlyRegularMercs );
SoldierID FindPrevActiveAndAliveMerc( TacticalActor *pSoldier, BOOLEAN fGoodForLessOKLife, BOOLEAN fOnlyRegularMercs );

BOOLEAN CheckForPlayerTeamInMissionExit( );
void HandleNPCTeamMemberDeath( TacticalActor *pSoldier );

void StopMercAnimation( BOOLEAN fStop );

UINT32 EnterTacticalDemoMode();

BOOLEAN UIOKMoveDestination( TacticalActor *pSoldier, INT32 usMapPos );

INT32 FindAdjacentGridEx( TacticalActor *pSoldier, INT32 sGridNo, UINT8 *pubDirection, INT32 *psAdjustedGridNo, BOOLEAN fForceToPerson, BOOLEAN fDoor , bool allow_diagonal = false);
INT32 FindNextToAdjacentGridEx( TacticalActor *pSoldier, INT32 sGridNo, UINT8 *pubDirection, INT32 *psAdjustedGridNo, BOOLEAN fForceToPerson, BOOLEAN fDoor );


void SelectNextAvailSoldier( TacticalActor *pSoldier );
BOOLEAN TeamMemberNear(INT8 bTeam, INT32 sGridNo, INT32 iRange);
BOOLEAN IsValidTargetMerc( SoldierID ubSoldierID );

// Moves preserve the established tactical/away scheduler behavior while
// accepting an exact actor identity rather than retaining a record pointer.
INT32 MoveSoldierFromMercToAwaySlot(TacticalEntityId actor);
INT32 MoveSoldierFromAwayToMercSlot(TacticalEntityId actor);

void EnterCombatMode( UINT8 ubStartingTeam );
void ExitCombatMode( );
void HandleTeamServices( UINT8 ubTeamNum );
void HandlePlayerServices( TacticalActor *pTeamSoldier );
void SetEnemyPresence( );
void CycleThroughKnownEnemies( BOOLEAN backward = FALSE );
BOOLEAN CheckForEndOfCombatMode( BOOLEAN fIncrementTurnsNotSeen );
TacticalActor * FreeUpAttacker( );
BOOLEAN PlayerTeamFull( );
void SetActionToDoOnceMercsGetToLocation( UINT8 ubActionCode, UINT8 uiNumMercsWaiting, UINT32 uiData1, UINT32 uiData2, UINT32 uiData3 );
void ResetAllMercSpeeds( );
BOOLEAN HandleGotoNewGridNo( TacticalActor *pSoldier, BOOLEAN *pfKeepMoving, BOOLEAN fInitialMove, UINT16 usAnimState );
void HaltGuyFromNewGridNoBecauseOfNoAPs(
	TacticalActor *pSoldier,
	BOOLEAN fReplicateStop = TRUE );
TacticalActor * ReduceAttackBusyCount( );

// HEADROCK HAM B2.6: Made this public so it can be used elsewhere.
INT8 CalcSuppressionTolerance( TacticalActor * pSoldier );
// HEADROCK HAM 3.2: A new function for checking the condition of nearby friendlies and returning a modifier.
INT8 CheckStatusNearbyFriendlies( TacticalActor *pSoldier );
// sevenfm: simplified version
INT8 CheckStatusNearbyFriendliesSimple(TacticalActor *pSoldier);

void CommonEnterCombatModeCode( );
void CheckForPotentialAddToBattleIncrement( TacticalActor *pSoldier );
void CencelAllActionsForTimeCompression( );
BOOLEAN CheckForEndOfBattle( BOOLEAN fAnEnemyRetreated );
// The players' own militia who lie unconscious once nobody can fight on.
BOOLEAN KillIncapacitatedMilitiaInSector( );
void AddManToTeam( INT8 bTeam );
void RemoveManFromTeam( INT8 bTeam );
void RemoveSoldierFromTacticalSector( TacticalActor *pSoldier, BOOLEAN fAdjustSelected );
void MakeCivHostile(TacticalActor *pSoldier);

#define REASON_NORMAL_ATTACK    1
#define REASON_EXPLOSION        2

BOOLEAN ProcessImplicationsOfPCAttack( TacticalActor * pSoldier, TacticalActor ** ppTarget, INT8 bReason );
INT32 FindAdjacentPunchTarget( TacticalActor * pSoldier, TacticalActor * pTargetSoldier, INT32 * psAdjustedTargetGridNo, UINT8 * pubDirection );
TacticalActor * CivilianGroupMemberChangesSides( TacticalActor * pAttacked );
void CivilianGroupChangesSides( UINT8 ubCivilianGroup );
void CycleVisibleEnemies( TacticalActor *pSrcSoldier );
void CycleVisibleEnemiesBackward( TacticalActor *pSrcSoldier );
UINT8 CivilianGroupMembersChangeSidesWithinProximity( TacticalActor * pAttacked );
void PauseAITemporarily( );
void PauseAIUntilManuallyUnpaused( );
void UnPauseAI( );
void DoPOWPathChecks( );
BOOLEAN HostileCiviliansWithGunsPresent( );
BOOLEAN HostileCiviliansPresent( );
BOOLEAN HostileBloodcatsPresent( );
BOOLEAN HostileZombiesPresent( );
BOOLEAN HostileCreaturesPresent();

UINT16 NumPCsInSector( );
void SetSoldierNonNeutral( TacticalActor * pSoldier );
void SetSoldierNeutral( TacticalActor * pSoldier );

void HandleThePlayerBeNotifiedOfSomeoneElseInSector();
void SetMsgBoxForPlayerBeNotifiedOfSomeoneElseInSector();
BOOLEAN CanMsgBoxForPlayerToBeNotifiedOfSomeoneElseInSector();

void HandleDisplayingOfPlayerLostDialogue( );

// UTILITY FUNCTIONS
UINT16    NumActiveAndConsciousTeamMembers( UINT8 ubTeam );
UINT16 NumEnemyInSector( );
UINT16 NumCapableEnemyInSector( );
UINT16    NumMercsOnPlayerTeam( );

extern BOOLEAN sniperwarning;
extern BOOLEAN biggunwarning;
extern BOOLEAN gogglewarning;
//extern BOOLEAN airstrikeavailable;

//void CheckForAndSetupAirRaid ();
//void EnemyCallInAirStrike (INT16 sSectorX, INT16 sSectorY);

// will a sam site under the players control shoot down an airraid?
BOOLEAN WillAirRaidBeStopped( INT16 sSectorX, INT16 sSectorY );
// HEADROCK HAM 3.5: Externalized for First Arrival enemy check
extern UINT16 NumEnemyInSector();

// Flugente
extern UINT16 NumZombiesInSector();

// Flugente: offer the enemy the chance to surrender
void HandleSurrenderOffer( TacticalActor* pSoldier );
// The same box answered on another machine: which of its four buttons do more than talk
// (a bit for each), and what comes of one of them. The merc who asks is the selected one.
UINT8 SurrenderOfferButtons( TacticalActor& target, SoldierID ubAsker );
void AnswerSurrenderOffer( TacticalActor& target, UINT8 ubAnswer );

// Flugente: attempt to convince a soldier to become a turncoat
void HandleTurncoatAttempt( TacticalActor* pSoldier );

// One way of stock's box to win an enemy soldier over: talk, charm, money or intel.
struct TURNCOAT_APPROACH
{
	INT16 sKey;
	INT32 iPrice;
	UINT8 ubChance;
};
std::vector<TURNCOAT_APPROACH> GetTurncoatApproaches( TacticalActor* selectedSoldier, SoldierID target );
void ResolveTurncoatAttempt( TacticalActor* selectedSoldier, TacticalActor* pSoldier, INT16 approachselected );

// Flugente: disguised mercs can distract enemies by talking to them. In order to display that, we sometimes display excerpts of their 'chats'
void CheckChatPartners();

// Flugente: order a team to drop gear, or pick it up
// setting fForce to TRUE allows dropping of gear in combat (used in auto-resolve instances)
void TeamDropAll(UINT8 bTeam, BOOLEAN fForce = FALSE);
void TeamRestock(UINT8 bTeam);

// are we allowed to steal access this guy's inventory?
BOOLEAN AllowedToStealFromTeamMate( SoldierID ubID, SoldierID ubTargetID );

// Flugente: is an soldier profile already used?
BOOLEAN IsProfileInUse(UINT8 usTeam, INT8 aType, UINT16 aNr);

// Flugente: functions altering a sector's prisoners
UINT16 GetNumberOfPrisoners( SECTORINFO *pSectorInfo, INT16 aPrisoners[] );
UINT16 GetNumberOfPrisoners( UNDERGROUND_SECTORINFO *pSectorInfo, INT16 aPrisoners[] );

void ChangeNumberOfPrisoners( SECTORINFO *pSectorInfo, INT16 aPrisoners[] );
void SendCapturedEnemies( INT16 sPlace, INT16 sMapX, INT16 sMapY, INT16 sPrisoners[] );
void ChangeNumberOfPrisoners( UNDERGROUND_SECTORINFO *pSectorInfo, INT16 aPrisoners[] );

void DeleteAllPrisoners( SECTORINFO *pSectorInfo );
void DeleteAllPrisoners( UNDERGROUND_SECTORINFO *pSectorInfo );

// used when the player kills a prisoner. We kill of high-value prisoners first, to punish this kind of behaviour
void KillOnePrisoner( SECTORINFO *pSectorInfo );

// sevenfm: calc shock level with modifiers (traits, backgrounds, ...)
INT8 CalcEffectiveShockLevel( TacticalActor * pSoldier );
BOOLEAN CoweringShockLevel( TacticalActor * pSoldier );
// Flugente: enemy officers
enum {
	OFFICER_NONE = 0,
	OFFICER_LIEUTNANT,
	OFFICER_CAPTAIN,

	OFFICER_MAX,
};

// Flugente: return number of enemy officers and highest rank found
UINT16 HighestEnemyOfficersInSector(UINT8& aType);

// count all soldiers in the current sector that have a specific flag set
UINT16 NumSoldiersWithFlagInSector(UINT8 aTeam, UINT32 aFlag);
UINT16 NumSoldiersofClassWithFlag2InSector( UINT8 aTeam, UINT8 aSoldierClass, UINT32 aFlag );

// Flugente: VIP targets
// can a new VIP be created?
BOOLEAN VIPSlotFree();

BOOLEAN SectorHasVIP( INT16 sMapX, INT16 sMapY );
BOOLEAN PlayerKnowsAboutVIP( INT16 sMapX, INT16 sMapY );

BOOLEAN TownHasVIP( INT8 bTownId );

BOOLEAN GetRandomEnemyTownSector( INT8 bTownId, UINT16& aSector );

// Get a possible sector for a VIP to spawn in. Note: we do not spawn new VIPs in Meduna - VIPs that escape move there instead
BOOLEAN GetPossibleVIPSector( UINT16& aSector );

// Get the location of a VIP we do not yet know about
BOOLEAN GetRandomUnknownVIPSector( UINT16& aSector );

void DeleteVIP( INT16 sMapX, INT16 sMapY );
void VIPFleesToMeduna();

// Flugente: is any member of a specific civilian faction still alive in the current sector?
BOOLEAN IsCivFactionMemberAliveInSector( UINT8 usCivilianGroup );

BOOLEAN IsFreeSlotAvailable( int aTeam );
void AttemptToCapturePlayerSoldiers();

#endif

