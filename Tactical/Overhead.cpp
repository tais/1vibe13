#include "DedicatedCoopAttack.h"
#include "DedicatedCoopBattleNotice.h"
#include "DedicatedCoopAssignments.h"
#include "TacticalActorLocomotion.h"
#include "TacticalActorCrowBehavior.h"
#include "TacticalActorBattleSounds.h"
#include "TacticalActorDamageResolution.h"
#include "TacticalActorAnimationSelection.h"
#include "TacticalActorAnimationTiming.h"
#include "TacticalActorAnimationTransitions.h"
#include "TacticalActorLifecycle.h"
#include "TacticalActorAppearance.h"
#include "TacticalActorOrientation.h"
#include "TacticalActorVisibility.h"
#include "TacticalActorRouteExecution.h"
#include "TacticalActorWorldPlacement.h"
#include "TacticalActorCombatActions.h"
#include "TacticalActorExplosives.h"
#include "TacticalActorLongActions.h"
#include "TacticalActorFieldOperations.h"
#include "TacticalActorInteractions.h"
#include "TacticalActorMedicalSession.h"
#include "TacticalActorMedicalServices.h"
#include "TacticalActorTurnBudget.h"
#include "TacticalActorMedicalTreatment.h"
#include "TacticalActorMobility.h"
#include "TacticalActorEquipment.h"
#include "TacticalActorRobotics.h"
#include "TacticalActorRangedActions.h"
#include "TacticalActorRecovery.h"
#include <cstdio>
#include "TacticalActorModifiers.h"
#include "TacticalActorConditions.h"
#include "TacticalActorCovertOps.h"
#include "TacticalActorDisease.h"
#include "TacticalActorDragging.h"
#include "TacticalActorSkills.h"
#include "TacticalActorTurncoats.h"
#include "TacticalWorldAdapter.h"
#include "DedicatedServerOptions.h"
#include <string.h>
#include <random>
#include <array>
#include "WCheck.h"
#include <cstdlib>
#include "DEBUG.H"
#include "worlddef.h"
#include "worldman.h"
#include "renderworld.h"
#include "Assignments.h"
#include "Animation Control.h"
#include "Animation Data.h"
#include "MovementDestinationPolicy.h"
#include "Isometric Utils.h"
#include "Event Pump.h"
#include "Timer Control.h"
#include "Render Dirty.h"
#include "mousesystem.h"
#include "Interface.h"
#include "sysutil.h"
#include "FileMan.h"
#include "Points.h"
#include "random.h"
#include "ai.h"
#include "Interactive Tiles.h"
#include "Soldier Ani.h"
#include "english.h"
#include "Overhead.h"
#include "opplist.h"
#include "Sound Control.h"
#include "Font Control.h"
#include "lighting.h"
#include "PATHAI.H"
#include "screenids.h"
#include "Weapons.h"
#include "Rotting Corpses.h"
#include "Handle UI Plan.h"
#include "structure.h"
#include "Interface Panels.h"
#include "message.h"
#include "Items.h"
#include "Soldier Profile.h"
#include "fov.h"
#include "Soldier macros.h"
#include "soldier tile.h"
#ifdef  NETWORKED
#include "Networking.h"
#include "NetworkEvent.h"
#endif
#include "Structure Wrap.h"
#include "Tile Animation.h"
#include "Strategic Merc Handler.h"
#include "Strategic Turns.h"
#include "Squads.h"
#include "Morale.h"
#include "Campaign.h"
#include "Music Control.h"
#include "faces.h"
#include "Dialogue Control.h"
#include "Queen Command.h"
#include "Quests.h"
#include "NPC.h"
#include "strategicmap.h"
#include "Soldier Functions.h"
#include "Auto Bandage.h"
#include "Game Event Hook.h"
#include "Explosion Control.h"
#include "SkillCheck.h"
#include "World Items.h"
#include "Smell.h"
#include "Player Command.h"
#include "GameSettings.h"
#include "MessageBoxScreen.h"
#include "Game Clock.h"
#include "Strategic Town Loyalty.h"
#include "Strategic Mines.h"
#include "Interface Items.h"
#include "Text.h"
#include "Keys.h"
#include "Boxing.h"
#include "Town Militia.h"
#include "Interface Control.h"
#include "Exit Grids.h"
#include "jascreens.h"
#include "strategic.h"
#include "Arms Dealer Init.h"
#include "Interface Utils.h"
#include "Air Raid.h"
#include "CampaignProfileCodes.h"
#include "GameContext.h"
#include "Civ Quotes.h"
#include "Drugs And Alcohol.h"
#include "history.h"
#include "LOS.h"
#include "Strategic Status.h"
#include "PreBattle Interface.h"
#include "Militia Control.h"
#include "Lua Interpreter.h"
#include "Inventory Choosing.h"			// added by Flugente for TakeMilitiaEquipmentfromSector()
#include "CampaignStats.h"				// added by Flugente
#include "DynamicDialogue.h"			// added by Flugente for HandleDynamicOpinions()
#include "DropDown.h"					// added by Flugente
#include "Creature Spreading.h"			// added by Flugente forResetCreatureAttackVariables()
#include "finances.h"					// added by Flugente
#include "MilitiaIndividual.h"			// added by Flugente
#include "Rebel Command.h"
#include "MilitiaSquads.h"
#include "connect.h"
#include "Luaglobal.h"
#include "LuaInitNPCs.h"
#include "Vehicles.h"
#include "SoldierRepository.h"
#include "TacticalEntityHost.h"
#include "Simulation Command Legacy.h"
#include "Simulation Commands.h"
#include "XML.h"
#include "GameInitOptionsScreen.h"


#include "Ja25 Strategic Ai.h"
#include "Ja25_Tactical.h"
#include "TacticalActor.h"
#include "TacticalActorAnimationState.h"
#include "TacticalActorBloodState.h"
#include "TacticalActorDamageFeedback.h"
#include "TacticalActorEmploymentTypes.h"
#include "TacticalActorInterrupts.h"
#include "TacticalInterruptHost.h"
#include "TacticalActorPendingActionTypes.h"
#include "TacticalActorPredicates.h"
#include "TacticalActorQuoteFlags.h"
#include "TacticalActorStateFlags.h"

#include "Grid Direction.h"
#include "Soldier Background Types.h"
#include "Soldier Profile Constants.h"
#include "Disease.h"
#include "Soldier Palette.h"
#include "ub_config.h"
#include "interface Dialogue.h"
#include "Meanwhile.h"
#include "Strategic AI.h"
#include "Map Screen Helicopter.h"
#include "BattleEventObserver.h"
#include "End Game.h"
// anv: for playable Speck
	#include "mercs.h"


namespace
{
bool DedicatedCoopProcessConfigured() noexcept
{
	const DedicatedServerOptions& options = GetDedicatedServerOptions();
	return options.enabled && options.mode == DedicatedServerMode::Coop;
}
}


// OJW - 20090419
UINT16   giMAXIMUM_NUMBER_OF_PLAYER_MERCS = CODE_MAXIMUM_NUMBER_OF_PLAYER_MERCS;
UINT16   giMAXIMUM_NUMBER_OF_PLAYER_VEHICLES = CODE_MAXIMUM_NUMBER_OF_PLAYER_VEHICLES;
UINT16   giMAXIMUM_NUMBER_OF_PLAYER_SLOTS = CODE_MAXIMUM_NUMBER_OF_PLAYER_SLOTS;
UINT16   giMAXIMUM_NUMBER_OF_ENEMIES = CODE_MAXIMUM_NUMBER_OF_ENEMIES;
UINT16   giMAXIMUM_NUMBER_OF_CREATURES = CODE_MAXIMUM_NUMBER_OF_CREATURES;
UINT16   giMAXIMUM_NUMBER_OF_REBELS = CODE_MAXIMUM_NUMBER_OF_REBELS;
UINT16   giMAXIMUM_NUMBER_OF_CIVS = CODE_MAXIMUM_NUMBER_OF_CIVS;


//forward declarations of common classes to eliminate includes
class OBJECTTYPE;
class TacticalActor;
extern void HandleTBPickUpBackpacks(BOOLEAN fAll);
extern void HandleBestSightingPositionInRealtime();
extern INT32 GetCurrentBalance( void );

extern CHAR16		gzUserDefinedButton1[128];
extern CHAR16		gzUserDefinedButton2[128];

void UpdateFastForwardMode(TacticalActor* pSoldier, INT8 bAction); // sevenfm: to call in HandleAtNewGridNo

extern UINT8    gubAICounter;

#include "fresh_header.h"
#define RT_DELAY_BETWEEN_AI_HANDLING 50
#define RT_AI_TIMESLICE 10

INT32 giRTAILastUpdateTime = 0;
UINT32 guiAISlotToHandle = 0;
#define HANDLE_OFF_MAP_MERC 0xFFFF
#define RESET_HANDLE_OF_OFF_MAP_MERCS 0xFFFF
UINT32 guiAIAwaySlotToHandle = RESET_HANDLE_OF_OFF_MAP_MERCS;

#define PAUSE_ALL_AI_DELAY 1500

BOOLEAN     gfPauseAllAI = FALSE;
INT32       giPauseAllAITimer = 0;

BOOLEAN sniperwarning;
BOOLEAN biggunwarning;
BOOLEAN gogglewarning;
BOOLEAN checkBonusMilitia;
//BOOLEAN airstrikeavailable;

TacticalStatusType  gTacticalStatus;

extern void RecalculateOppCntsDueToNoLongerNeutral( TacticalActor * pSoldier );
extern void HandleExplosionQueue( );
extern void UpdateForContOverPortrait( TacticalActor *pSoldier, BOOLEAN fOn );
extern void HandleSystemNewAISituation( TacticalActor *pSoldier, BOOLEAN fResetABC );
extern BOOLEAN NPCInRoom( UINT8 ubProfileID, UINT16 usRoomID );

extern  INT8 gbInvalidPlacementSlot[ NUM_INV_SLOTS ];

void ResetAllMercSpeeds( );
void HandleBloodForNewGridNo( TacticalActor *pSoldier );
BOOLEAN HandleAtNewGridNo( TacticalActor *pSoldier, BOOLEAN *pfKeepMoving );
void DoCreatureTensionQuote( TacticalActor *pSoldier );
void HandleCreatureTenseQuote( );


void RemoveSoldierFromTacticalSector( TacticalActor *pSoldier, BOOLEAN fAdjustSelected );
void HandleEndDemoInCreatureLevel( );
void DeathTimerCallback( );
void CaptureTimerCallback( );

// HEADROCK HAM 3.6: Define now.
void MilitiaChangesSides( );

extern void CheckForAlertWhenEnemyDies( TacticalActor * pDyingSoldier );
extern void PlaySoldierFootstepSound( TacticalActor *pSoldier );
extern void HandleKilledQuote( TacticalActor *pKilledSoldier, TacticalActor *pKillerSoldier, INT32 sGridNo, INT8 bLevel );
extern void PlayStealthySoldierFootstepSound( TacticalActor *pSoldier );

BOOLEAN CanMsgBoxForPlayerToBeNotifiedOfSomeoneElseInSector();

extern BOOLEAN gfSurrendered;

// GLOBALS
#define START_DEMO_SCENE    3
#define NUM_RANDOM_SCENES   4

CHAR8 gDebugStr[128];

#ifdef NETWORKED
extern  BYTE                    gfAmIHost;
extern BOOLEAN                  gfAmINetworked;
#endif

#define NEW_FADE_DELAY                  60

// ATE: GLOBALS FOR E3
UINT8                           gubCurrentScene = 0;
CHAR8 gzLevelFilenames[ ][ 50 ] =
{
    "A9.dat",
    "ScotTBMines.dat",
    "LindaTBCaves.dat",
    "LindaRTDesert.dat",
    "IanRTNight.dat",
    "LindaRTCave1.dat",
    "LindaRTCave2.dat"

};


INT8 ubLevelMoveLink[ 10 ] =
{
    1,
    2,
    3,
    4,
    0,
    0,
    0,
    0,
    0,
    0
};


// DEF: changed to have client wait for gPlayerNum assigned from host
UINT8           gbPlayerNum = 0;

// Global for current selected soldier
SoldierID       gusSelectedSoldier = NOBODY;
INT8            gbShowEnemies = FALSE;
BOOLEAN         gfMovingAnimation = FALSE;

CHAR8 gzAlertStr[][ 30 ] =
{
    "GREEN",
    "YELLOW",
    "RED",
    "BLACK"
};

CHAR8 gzActionStr[][ 30 ] =
{
    "NONE",
    "RANDOM PATROL",
    "SEEK FRIEND",
    "SEEK OPPONENT",
    "TAKE COVER",
    "GET CLOSER",
    "POINT PATROL",
    "LEAVE WATER GAS",
    "SEEK NOISE",
    "ESCORTED MOVE",
    "RUN AWAY",
    "KNIFE MOVE",
    "APPROACH MERC",
    "TRACK",
    "EAT",
    "PICK UP ITEM",
    "SCHEDULE MOVE",
    "WALK",
    "RUN",
    "WITHDRAW",
    "FLANK LEFT",
    "FLANK RIGHT",
    "MOVE TO CLIMB",
    "CHG FACING",
    "CHG STANCE",
    "YELLOW ALERT",
    "RED ALERT",
    "CREATURE CALL",
    "PULL TRIGGER",
    "USE DETONATOR",
    "FIRE GUN",
    "TOSS PROJECTILE",
    "KNIFE STAB",
    "THROW KNIFE",
    "GIVE AID",
    "WAIT",
    "PENDING ACTION",
    "DROP ITEM",
    "COWER",
    "STOP COWERING",
    "OPEN/CLOSE DOOR",
    "UNLOCK DOOR",
    "LOCK DOOR",
    "LOWER GUN",
    "ABSOLUTELY NONE",
    "CLIMB ROOF",
    "END TURN",
    "EC&M",
    "TRAVERSE DOWN",
    "OFFER SURRENDER",
    "RAISE GUN",
	"STEAL MOVE",
	"RELOAD GUN"
	"JUMP WINDOW",
	"FREE PRISONER",
	"USE SKILL",
	"DOCTOR",
	"DOCTOR SELF",
	"SELFDETONATE",
	"STOP MEDIC",
};

CHAR8 gzDirectionStr[][ 30 ] =
{
    "NORTHEAST",
    "EAST",
    "SOUTHEAST",
    "SOUTH",
    "SOUTHWEST",
    "WEST",
    "NORTHWEST",
    "NORTH"
};

// TEMP VALUES FOR TEAM DEFAULT POSITIONS
UINT16 bDefaultTeamRangesMP[ MAXTEAMS ][ 2 ] = 

{
    0,              19,      //20  US
    20,             51,      //32  ENEMY
    52,             52,      //kulled off to make room      ;) //32    CREATURE
    53,             84,      //32    REBELS ( OUR GUYS )
    85,             116,     //32  CIVILIANS
    117,             119,    // PLANNING SOLDIERS (reduced)
    120,             126,    //1 //new sides //hayden // 7 each
    127,             133,    //2
    134,             140,    //3
    141,             MAX_NUM_SOLDIERS - 1,     //4
    MAX_NUM_SOLDIERS, TOTAL_SOLDIERS - 1       // PLANNING SOLDIERS
};

UINT16 bDefaultTeamRanges[ MAXTEAMS_SP ][ 2 ] = 
{
    0,
    CODE_MAXIMUM_NUMBER_OF_PLAYER_MERCS+CODE_MAXIMUM_NUMBER_OF_PLAYER_VEHICLES-1,
    CODE_MAXIMUM_NUMBER_OF_PLAYER_MERCS+CODE_MAXIMUM_NUMBER_OF_PLAYER_VEHICLES,
    CODE_MAXIMUM_NUMBER_OF_PLAYER_MERCS+CODE_MAXIMUM_NUMBER_OF_PLAYER_VEHICLES+CODE_MAXIMUM_NUMBER_OF_ENEMIES-1,
    CODE_MAXIMUM_NUMBER_OF_PLAYER_MERCS+CODE_MAXIMUM_NUMBER_OF_PLAYER_VEHICLES+CODE_MAXIMUM_NUMBER_OF_ENEMIES,
    CODE_MAXIMUM_NUMBER_OF_PLAYER_MERCS+CODE_MAXIMUM_NUMBER_OF_PLAYER_VEHICLES+CODE_MAXIMUM_NUMBER_OF_ENEMIES+CODE_MAXIMUM_NUMBER_OF_CREATURES-1,
    CODE_MAXIMUM_NUMBER_OF_PLAYER_MERCS+CODE_MAXIMUM_NUMBER_OF_PLAYER_VEHICLES+CODE_MAXIMUM_NUMBER_OF_ENEMIES+CODE_MAXIMUM_NUMBER_OF_CREATURES,
    CODE_MAXIMUM_NUMBER_OF_PLAYER_MERCS+CODE_MAXIMUM_NUMBER_OF_PLAYER_VEHICLES+CODE_MAXIMUM_NUMBER_OF_ENEMIES+CODE_MAXIMUM_NUMBER_OF_CREATURES+CODE_MAXIMUM_NUMBER_OF_REBELS-1,
    CODE_MAXIMUM_NUMBER_OF_PLAYER_MERCS+CODE_MAXIMUM_NUMBER_OF_PLAYER_VEHICLES+CODE_MAXIMUM_NUMBER_OF_ENEMIES+CODE_MAXIMUM_NUMBER_OF_CREATURES+CODE_MAXIMUM_NUMBER_OF_REBELS,   
    MAX_NUM_SOLDIERS -1,
    MAX_NUM_SOLDIERS, 
    TOTAL_SOLDIERS - 1          // PLANNING SOLDIERS
};

COLORVAL bDefaultTeamColors[ MAXTEAMS ] = 
{
    FROMRGB( 255, 255, 0 ),
    FROMRGB( 255, 0, 0 ),
    FROMRGB( 255, 0, 255 ),
    FROMRGB( 0, 255, 0 ),
    FROMRGB( 255, 255, 255 ),
    FROMRGB( 0, 0, 255 ),
    FROMRGB( 255, 120, 0 ),         //hayden //team 1 (radar colours)   // orange
    FROMRGB( 62, 140, 240 ),        //2                                 // light blue                           
    FROMRGB( 180, 50, 255 ),        //3                                 // violett
    FROMRGB( 0, 180, 20 )           //4                                 // green

};

// UTILITY FUNCTIONS
UINT16    NumActiveAndConsciousTeamMembers( UINT8 ubTeam );
UINT16   NumEnemyInSector( );
UINT16   NumEnemyInSectorExceptCreatures();
UINT16   NumCapableEnemyInSector( );

BOOLEAN KillIncompacitatedEnemyInSector( );
BOOLEAN KillIncapacitatedMilitiaInSector( );
BOOLEAN CheckForLosingEndOfBattle( );
void    EndBattleWithUnconsciousGuysCallback( UINT8 bExitValue );
UINT16   NumEnemyInSectorNotDeadOrDying( );
UINT16   NumBloodcatsInSectorNotDeadOrDying( );

UINT8   gubWaitingForAllMercsToExitCode = 0;
UINT8   gusNumMercsUntilWaitingOver = 0;
UINT32  guiWaitingForAllMercsToExitData[3];
UINT32  guiWaitingForAllMercsToExitTimer = 0;
BOOLEAN gfKillingGuysForLosingBattle = FALSE;

INT32 MoveSoldierFromMercToAwaySlot(TacticalEntityId actor)
{
    TacticalActor* pSoldier = ResolveJa2TacticalEntity(actor);
    if (!pSoldier || !RemoveJa2ActiveTacticalActor(actor))
    {
        return( -1 );
    }

    if ( !(pSoldier->status().flags() & SOLDIER_OFF_MAP) )
    {
        RemoveManFromTeam( pSoldier->roster().team() );
    }

    pSoldier->roster().inSector() = FALSE;
    pSoldier->status().flags() |= SOLDIER_OFF_MAP;
    return AddJa2AwayTacticalActor(actor);
}

INT32 MoveSoldierFromAwayToMercSlot(TacticalEntityId actor)
{
    TacticalActor* pSoldier = ResolveJa2TacticalEntity(actor);
    if (!pSoldier || !RemoveJa2AwayTacticalActor(actor))
    {
        return( -1 );
    }

    AddManToTeam( pSoldier->roster().team() );

    pSoldier->roster().inSector() = TRUE;
    pSoldier->status().flags() &= (~SOLDIER_OFF_MAP);
    return AddJa2ActiveTacticalActor(actor);
}

BOOLEAN InitTacticalEngine( )
{
    InitRenderParams( 0 );              // Init renderer
    InitializeBaseDirtyRectQueue( );    // Init dirty queue system
    InitializeTacticalInterface( );     // Init Interface stuff
    InitializeGameVideoObjects( );      // Init system objects
    LoadPaletteData( );                 // Init palette system
    //if( !LoadLockTable() )
    //    return(FALSE);

	// anv: externalised locks and keys
	//WriteLocks("WriteLocks.xml");
	char fileName[MAX_PATH];
	strcpy(fileName, TABLEDATA_DIRECTORY);
	strcat(fileName, LOCKSFILENAME);
	if ( FileExists(fileName) )
	{
		DebugMsg (TOPIC_JA2,DBG_LEVEL_3,String("LoadExternalGameplayData, fileName = %s", fileName));
		SGP_THROW_IFFALSE(ReadInLocks(fileName), LOCKSFILENAME);
	}
	else 
	{
		DebugMsg (TOPIC_JA2,DBG_LEVEL_3,String("FileName = %s not found, trying to load LOCKS.BIN instead", fileName));
		if( !LoadLockTable() )
			return(FALSE);
	}

	strcpy(fileName, TABLEDATA_DIRECTORY);
	strcat(fileName, KEYSFILENAME);
	if ( FileExists(fileName) )
	{
		DebugMsg (TOPIC_JA2,DBG_LEVEL_3,String("LoadExternalGameplayData, fileName = %s", fileName));
		SGP_THROW_IFFALSE(ReadInKeys(fileName), KEYSFILENAME);
	}
	else
	{
		DebugMsg (TOPIC_JA2,DBG_LEVEL_3,String("FileName = %s not found, hardcoded values will be used", fileName));
	}



    InitInteractiveTileManagement( );
    if (!InitPathAI())                  // init path code
        return( FALSE );
    if (!InitAI())                      // init AI
        return( FALSE );
    if ( !InitOverhead( ) )             // Init Overhead
        return( FALSE );

#ifdef NETWORKED
    if ( !gfAmINetworked )
        gfAmIHost = TRUE;
#endif
    return( TRUE );
}

void ShutdownTacticalEngine( )
{
    ResetTacticalInventoryUiActorContexts();
    DeletePaletteData( );
    ShutdownStaticExternalNPCFaces( );
    ShutDownPathAI();
    ShutdownInteractiveTileManagement( );
    UnLoadCarPortraits( );
    ShutdownNPCQuotes();
}

BOOLEAN InitOverhead( )
{
    UINT32  cnt;

    ResetJa2TacticalEntityDirectory();
    ResetJa2TacticalActorRosters();
    ResetTacticalInventoryUiActorContexts();
    Ja2SoldierRepository& soldiers = GetJa2SoldierRepository();
    soldiers.initializeSlots();
    memset( &gTacticalStatus, 0, sizeof( TacticalStatusType ) );
    ResetTacticalTeamPopulations();
    ResetJa2TacticalCreatureQuoteState();
    ResetJa2TacticalInterruptState();
    UINT8 maxteams;
    if (!is_networked)
        maxteams = MAXTEAMS_SP;
    else
        maxteams = MAXTEAMS;

    // Set team values
    for( cnt = 0; cnt < maxteams; cnt++ )
    {
        // For now, set hard-coded values
        if (!is_networked)
        {
            gTacticalStatus.Team[ cnt ].bFirstID = bDefaultTeamRanges[ cnt ][0];
            gTacticalStatus.Team[ cnt ].bLastID =   bDefaultTeamRanges[ cnt ][1];
        }
        else
        {
            gTacticalStatus.Team[ cnt ].bFirstID = bDefaultTeamRangesMP[ cnt ][0];
            gTacticalStatus.Team[ cnt ].bLastID =   bDefaultTeamRangesMP[ cnt ][1];
        }
        // WDS - make number of mercenaries, etc. be configurable
        unsigned max = 0;
        switch (cnt)
        {
            case OUR_TEAM:
                max = gGameExternalOptions.ubGameMaximumNumberOfPlayerMercs + gGameExternalOptions.ubGameMaximumNumberOfPlayerVehicles;
                break;
            case ENEMY_TEAM:
                max = gGameExternalOptions.ubGameMaximumNumberOfEnemies;
                break;
            case CREATURE_TEAM:
                max = gGameExternalOptions.ubGameMaximumNumberOfCreatures;
                break;
            case MILITIA_TEAM:
                max = gGameExternalOptions.ubGameMaximumNumberOfRebels;
                break;
            case CIV_TEAM:
                max = gGameExternalOptions.ubGameMaximumNumberOfCivilians;
                break;
                // Don't worry about the others
            case PLAYER_PLAN:
            case LAN_TEAM_ONE:
            case LAN_TEAM_TWO:
            case LAN_TEAM_THREE:
            case LAN_TEAM_FOUR:
                max = 9999;
                break;
        }
        if (max < (unsigned)(gTacticalStatus.Team[ cnt ].bLastID - gTacticalStatus.Team[ cnt ].bFirstID + 1))
        {
            gTacticalStatus.Team[ cnt ].bLastID = gTacticalStatus.Team[ cnt ].bFirstID + max - 1;
        }

        gTacticalStatus.Team[ cnt ].RadarColor = bDefaultTeamColors[ cnt ];

        if ( cnt == gbPlayerNum || cnt == PLAYER_PLAN )
        {
            gTacticalStatus.Team[ cnt ].bSide = 0;
            gTacticalStatus.Team[ cnt ].bHuman = TRUE;
        }
        else
        {
            if (cnt == MILITIA_TEAM )
            {
                // militia guys on our side!
                gTacticalStatus.Team[ cnt ].bSide = 0;
            }
            else if ( cnt == CREATURE_TEAM )
            {
                // creatures are on no one's side but their own
                // NB side 2 is used for hostile rebels....
                gTacticalStatus.Team[ cnt ].bSide = 3;
            }
            else
            {
                // hostile (enemies, or civilians; civs are potentially hostile but neutral)
                gTacticalStatus.Team[ cnt ].bSide = 1;
            }
            gTacticalStatus.Team[ cnt ].bHuman = FALSE;
        }
        gTacticalStatus.Team[ cnt ].ubLastMercToRadio = NOBODY;
        gTacticalStatus.Team[ cnt ].bAwareOfOpposition = FALSE;

        // set team values in soldier structures for all who are on this team
        for (SoldierID cnt2 = gTacticalStatus.Team[ cnt ].bFirstID; cnt2 <= gTacticalStatus.Team[ cnt ].bLastID; ++cnt2 )
        {
            soldiers.resolve(cnt2.i)->roster().team() = (INT8) cnt;
        }
    }


    // Set other tactical flags
    RestoreJa2TacticalTurnState(
        TURNBASED | TRANSLUCENCY_TYPE, OUR_TEAM, 0);
    gTacticalStatus.sSlideTarget = NOWHERE;
    gTacticalStatus.uiTimeOfLastInput = GetJA2Clock();
    gTacticalStatus.uiTimeSinceDemoOn = GetJA2Clock();
    gTacticalStatus.uiCountdownToRestart = GetJA2Clock();
    gTacticalStatus.fGoingToEnterDemo = FALSE;
    gTacticalStatus.fNOTDOLASTDEMO = FALSE;

    if (is_networked)
        gTacticalStatus.fDidGameJustStart = FALSE;
    else
        gTacticalStatus.fDidGameJustStart = TRUE;

    gTacticalStatus.ubLastRequesterTargetID = NO_PROFILE;
    gTacticalStatus.ubLastRequesterSurgeryTargetID = NOBODY; // SANDRO - reset surgery requester too

    for ( cnt = 0; cnt < NUM_PANIC_TRIGGERS; cnt++ )
    {
        gTacticalStatus.sPanicTriggerGridNo[ cnt ] = NOWHERE;
    }

    gTacticalStatus.bRealtimeSpeed = MAX_REALTIME_SPEED_VAL / 2;
    gfInAirRaid = FALSE;
    gpCustomizableTimerCallback = NULL;

    // Reset cursor
    gpItemPointer = NULL;
    ClearItemPointerSoldier();
    memset( gbInvalidPlacementSlot, 0, sizeof( gbInvalidPlacementSlot ) );

    InitCivQuoteSystem( );
    ZeroAnimSurfaceCounts( );
    InitializeLua();
    return( TRUE );
}

BOOLEAN ShutdownOverhead( )
{
    UINT32 cnt;
    ShutdownLua( );
    Ja2SoldierRepository& soldiers = GetJa2SoldierRepository();
    // Delete any soldiers which have been created!
    for( cnt = 0; cnt < soldiers.capacity(); cnt++ )
    {
        TacticalActor* soldier = soldiers.resolve(cnt);
        if( soldier != NULL )
        {
            if ( soldier->roster().active() )
            {
                (void)TacticalActorLifecycle::destroy(*soldier);
            }
        }
    }
    return( TRUE );
}

BOOLEAN GetSoldier( TacticalActor **ppSoldier, SoldierID usSoldierIndex )
{
    // Check range of index given
    *ppSoldier = NULL;
    if ( usSoldierIndex >= NOBODY )
    {
        // Set debug message
        return( FALSE );
    }
    TacticalActor* soldier =
        GetJa2SoldierRepository().resolve(
            static_cast<UINT16>(usSoldierIndex));
    // Check if a guy exists here
    // Does another soldier exist here?
    if ( soldier && soldier->roster().active() )
    {
        // Set Existing guy
        *ppSoldier = soldier;
        return( TRUE);
    }
    else
    {
        return( FALSE );
    }

}

static BOOLEAN NextAIToHandle( UINT32 uiCurrAISlot )
{
    UINT32  cnt;

    if (uiCurrAISlot >= Ja2ActiveTacticalActorSlotCount())
    {
        // last person to handle was an off-map merc, so now we start looping at the beginning again
        cnt = 0;
    }
    else
    {
        // continue on from the last person we handled
        cnt = uiCurrAISlot + 1;
    }

    for ( ; cnt < Ja2ActiveTacticalActorSlotCount(); cnt++ )
    {
        TacticalActor* soldier =
            ResolveJa2ActiveTacticalActorSlot(cnt);
        if ( soldier &&
            (soldier->roster().team() != gbPlayerNum ||
             soldier->status().flags() & SOLDIER_PCUNDERAICONTROL) )
        {
            // aha! found an AI guy!
            guiAISlotToHandle = cnt;
            return( TRUE );
        }
    }
    // set so that even if there are no off-screen mercs to handle, we will loop back to
    // the start of the array
    guiAISlotToHandle = HANDLE_OFF_MAP_MERC;

    // didn't find an AI guy to handle after the last one handled and the # of slots
    // it's time to check for an off-map merc... maybe
    if (Ja2AwayTacticalActorSlotCount() > 0)
    {
        if ( (guiAIAwaySlotToHandle + 1) >= Ja2AwayTacticalActorSlotCount())
        {
            // start looping from the beginning
            cnt = 0;
        }
        else
        {
            // continue on from the last person we handled
            cnt = guiAIAwaySlotToHandle + 1;
        }
        for ( ; cnt < Ja2AwayTacticalActorSlotCount(); cnt++ )
        {
            TacticalActor* soldier =
                ResolveJa2AwayTacticalActorSlot(cnt);
            if (soldier && soldier->roster().team() != gbPlayerNum)
            {
                // aha! found an AI guy!
                guiAIAwaySlotToHandle = cnt;
                return( FALSE );
            }
        }
        // reset awayAISlotToHandle, but DON'T loop again, away slots not that important
        guiAIAwaySlotToHandle = RESET_HANDLE_OF_OFF_MAP_MERCS;
    }
    return( FALSE );
}

void PauseAITemporarily( )
{
    gfPauseAllAI = TRUE;
    giPauseAllAITimer = GetJA2Clock();
}

void PauseAIUntilManuallyUnpaused( )
{
    gfPauseAllAI = TRUE;
    giPauseAllAITimer = 0;
}

void UnPauseAI( )
{
    // overrides any timer too
    gfPauseAllAI = FALSE;
    giPauseAllAITimer = 0;
}

FLOAT gdRadiansForAngle[ ] =
{
    (FLOAT)PI,
    (FLOAT)( 3 * PI / 4 ),
    (FLOAT)( PI / 2 ),
    (FLOAT)( ( PI ) / 4 ),

    (FLOAT)0,
    (FLOAT)( ( -PI ) / 4 ),
    (FLOAT)( -PI / 2 ),
    (FLOAT)( -3 * PI / 4 ),

};

BOOLEAN ExecuteOverhead( )
{
    if( !COUNTERDONE( TOVERHEAD ) )
        return TRUE; // FIXME: return value is ignored and should be void
    RESETCOUNTER( TOVERHEAD );

    UINT32                          cnt;
    TacticalActor*                    pSoldier;
    INT16                           sAPCost;
    INT16                           sBPCost;
    FLOAT                           dXPos , dYPos;
    FLOAT                           dAngle;
    BOOLEAN                         fKeepMoving;
    INT8                            bShadeLevel;
    BOOLEAN                         fNoAPsForPendingAction;
    INT32                           sGridNo;
    STRUCTURE                       *pStructure;
    BOOLEAN                         fHandleAI = FALSE;
    // Diagnostic Stuff
    static INT32                    iTimerTest = 0;
    static INT32                    iTimerVal = 0;
    gfMovingAnimation = FALSE;

    if(GetSoldier(&pSoldier, gusSelectedSoldier))
    {
        if(pSoldier->roster().active())
        {
            if(pSoldier->status().flags()&SOLDIER_GREEN_RAY)
                LightShowRays((INT16)(pSoldier->position().worldX()/CELL_X_SIZE), (INT16)(pSoldier->position().worldY()/CELL_Y_SIZE), FALSE);
        }
    }
    // Diagnostic Stuff
    iTimerVal = GetJA2Clock();
    giTimerDiag = iTimerVal - iTimerTest;
    iTimerTest = iTimerVal;

    UpdateAniTiles( ); // ANIMATED TILE STUFF
    HandleExplosionQueue(); // BOMBS!!!
    HandleCreatureTenseQuote( );
    CheckHostileOrSayQuoteList();

    if ( gfPauseAllAI && giPauseAllAITimer && ( iTimerVal - giPauseAllAITimer > PAUSE_ALL_AI_DELAY ) )
    {
        // ok, stop pausing the AI!
        gfPauseAllAI = FALSE;
    }

    if (!gfPauseAllAI)
    {
        // AI limiting crap
        gubAICounter = 0;
        if (!(IsJa2TacticalTurnBasedCombat()))
        {
            if ((iTimerVal - giRTAILastUpdateTime ) > RT_DELAY_BETWEEN_AI_HANDLING)
            {
                giRTAILastUpdateTime = iTimerVal;
                // figure out which AI guy to handle this time around, starting with the slot AFTER the current AI guy
                fHandleAI = NextAIToHandle( guiAISlotToHandle );
            }
        }
    }

	// check if bonus militia join us
	if (checkBonusMilitia == TRUE && gGameExternalOptions.fRebelCommandEnabled && gubPBSectorZ == 0)
	{
		UINT16 bonusGreenMilitia = 0, bonusRegularMilitia = 0, bonusEliteMilitia = 0;
		RebelCommand::GetBonusMilitia(gubPBSectorX, gubPBSectorY, bonusGreenMilitia, bonusRegularMilitia, bonusEliteMilitia, TRUE);
		checkBonusMilitia = FALSE;
	}

    for ( cnt = 0; cnt < Ja2ActiveTacticalActorSlotCount(); cnt++ )
    {
        pSoldier = ResolveJa2ActiveTacticalActorSlot(cnt);
        if ( pSoldier && pSoldier->roster().active() && (pSoldier->roster().team() == OUR_TEAM) ) {
            if (!gogglewarning && BadGoggles(pSoldier)) {
                gogglewarning = TRUE;
                ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, New113Message[MSG113_CHECK_GOGGLES] );
            }
        }
        // Syncronize for upcoming soldier counters
        SYNCTIMECOUNTER( );
        if ( pSoldier != NULL )
        {
            HandlePanelFaceAnimations( pSoldier );

            // Handle damage counters
            if ( pSoldier->damageDisplay().displaying() )
            {
                if ( pSoldier->timing().elapsed(SoldierTimingComponent::Timer::DamageDisplay) )
                {
                    pSoldier->damageDisplay().advance();

                    pSoldier->timing().start(SoldierTimingComponent::Timer::DamageDisplay, DAMAGE_DISPLAY_DELAY);
                }

                if ( pSoldier->damageDisplay().expired() )
                {
                    pSoldier->damageDisplay().clear();
                    pSoldier->combatResult().accumulatedDamage() = 0;
					// sevenfm: also zero damage info from this attack
					pSoldier->runtime().combatFeedback.lastBulletImpact = 0;
					pSoldier->runtime().combatFeedback.lastArmourProtection = 0;
                }

            }

            // Handle reload counters
            if ( pSoldier->fireControl().reloading() )
            {
                if ( pSoldier->timing().elapsed(SoldierTimingComponent::Timer::Reload) )
                {
                    pSoldier->fireControl().reloading() = FALSE;
                    pSoldier->fireControl().aimPaused()   = FALSE;
                }
            }
            // ATE: JA25 additon - poll for getting up from start of game...
            if( GetGameContext().capabilities().isUnfinishedBusiness() &&
                pSoldier->deployment().arrivalGetupPending() )
            {
                if( !DialogueActive( ) )
                {
                    ///if the timer is done, AND no one is talking
                    if( TIMECOUNTERDONE( pSoldier->deployment().arrivalGetupCounter(), 0 ) )
                    {
                        //make sure they wont say this again
                        pSoldier->deployment().completeArrivalGetup();

                        //
                        //Get the soldier that should say the quote
                        //

                        //if the merc is one of the mercs who has Quote 80, say that
                        if( pSoldier->identity().profile() == GASTON_UB ||//GASTON
                                pSoldier->identity().profile() == STOGIE_UB ||//STOGIE
                                pSoldier->employment().mercenaryType() == MERC_TYPE__PLAYER_CHARACTER )
                        {
                            TacticalCharacterDialogue( pSoldier, QUOTE_REPUTATION_REFUSAL );
                        }
                        else
                        {
                            // Now make them say their curse sound
                            TacticalActorBattleSounds::play(*pSoldier,  BATTLE_SOUND_CURSE1 );
                        }

                        SpecialCharacterDialogueEvent( DIALOGUE_SPECIAL_EVENT_MULTIPURPOSE, JA25_MULTIPURPOSE_EVENT_GETUP_AFTER_HELI_CRASH, pSoldier->identity().profile(), 0, pSoldier->renderBindings().faceIndex(), 0 );
                    }
                }
                else
                {
                    pSoldier->deployment().arrivalGetupCounter() += giTimerDiag;
                }
            }               

            // Checkout fading
            if ( pSoldier->renderState().fadeMode() )
            {
                if ( pSoldier->timing().elapsed(SoldierTimingComponent::Timer::Fade) )
                {
                    pSoldier->timing().start(SoldierTimingComponent::Timer::Fade, NEW_FADE_DELAY);

                    // Fade out....
                    if ( pSoldier->renderState().fadeMode() == 1 )
                    {
                        bShadeLevel = (pSoldier->renderState().fadeLevel()&0x0f);
                        bShadeLevel=__min(bShadeLevel+1, SHADE_MIN);
                        if ( bShadeLevel >= ( SHADE_MIN - 3 ) )
                        {
                            pSoldier->renderState().finishFade();
                            pSoldier->awareness().markHidden();
                            // Set levelnode shade level....
                            if ( pSoldier->renderBindings().levelNode() )
                            {
                                pSoldier->renderBindings().levelNode()->ubShadeLevel = bShadeLevel;
                            }
                            // Set Anim speed accordingly!
                            (void)TacticalActorAnimationTiming::refresh(*pSoldier);
                        }
                        bShadeLevel|=(pSoldier->renderState().fadeLevel()&0x30);
                        pSoldier->renderState().fadeLevel() = bShadeLevel;
                    }
                    else if ( pSoldier->renderState().fadeMode() == 2 )
                    {
                        bShadeLevel = (pSoldier->renderState().fadeLevel()&0x0f);
                        bShadeLevel = bShadeLevel-1;
                        if ( bShadeLevel <= 0 )
                        {
                            bShadeLevel = 0;
                        }
                        if ( bShadeLevel <= (gpWorldLevelData[ pSoldier->position().gridNo() ].pLandHead->ubShadeLevel ) )
                        {
                            bShadeLevel = (gpWorldLevelData[ pSoldier->position().gridNo() ].pLandHead->ubShadeLevel );
                            pSoldier->renderState().finishFade();
                            // Set levelnode shade level....
                            if ( pSoldier->renderBindings().levelNode() )
                            {
                                pSoldier->renderBindings().levelNode()->ubShadeLevel = bShadeLevel;
                            }
                            // Set Anim speed accordingly!
                            (void)TacticalActorAnimationTiming::refresh(*pSoldier);
                        }
                        bShadeLevel|=(pSoldier->renderState().fadeLevel()&0x30);
                        pSoldier->renderState().fadeLevel() = bShadeLevel;
                    }
                }
            }

            // Check if we have a new visiblity and shade accordingly down
            if ( pSoldier->awareness().renderVisibilityChanged() )
            {
                HandleCrowShadowVisibility( pSoldier );
                // Check for fade out....
                if ( pSoldier->awareness().fullyHidden() && pSoldier->awareness().lastRenderedVisibility() >= 0 )
                {                       
                    if (!TileIsOutOfBounds(pSoldier->position().gridNo()))
                    {
                        pSoldier->renderState().fadeLevel() =
                            gpWorldLevelData[ pSoldier->position().gridNo() ].pLandHead->ubShadeLevel;
                    }
                    pSoldier->renderState().beginFade(
                        TRUE, pSoldier->renderState().fadeLevel(),
                        pSoldier->position().gridNo());
                    // OK, re-evaluate guy's roof marker
                    HandlePlacingRoofMarker( pSoldier, pSoldier->position().gridNo(), FALSE, FALSE );
                    pSoldier->awareness().beginFadeOut();
                }
                // Check for fade in.....
                if ( !pSoldier->awareness().fullyHidden() && pSoldier->awareness().lastRenderedVisibility() == -1 && pSoldier->roster().team() != gbPlayerNum )
                {
                    pSoldier->renderState().beginFade(
                        2, ( SHADE_MIN - 3 ), pSoldier->position().gridNo());

                    // OK, re-evaluate guy's roof marker
                    HandlePlacingRoofMarker( pSoldier, pSoldier->position().gridNo(), TRUE, FALSE );
                }
            }
            pSoldier->awareness().syncRenderedVisibility();

            // Handle stationary polling...
            if ( ( gAnimControl[ pSoldier->animationPlayback().state() ].uiFlags & ANIM_STATIONARY ) || pSoldier->movement().outOfActionPoints() )
            {
                // Are are stationary....
                // Were we once moving...?
                if ( pSoldier->awareness().locationKnown() &&
                     pSoldier->movement().syncPresentationMotion(false) )
                {
                    HandlePlacingRoofMarker( pSoldier, pSoldier->position().gridNo(), TRUE, FALSE );
                }
            }
            else
            {
                // We are moving....
                // Were we once stationary?
                if ( pSoldier->movement().syncPresentationMotion(true) )
                {
                    HandlePlacingRoofMarker( pSoldier, pSoldier->position().gridNo(), FALSE, FALSE );
                }
            }

            // Handle animation update counters
            // ATE: Added additional check here for special value of anispeed that pauses all updates
#ifndef BOUNDS_CHECKER
            if ( pSoldier->timing().elapsed(SoldierTimingComponent::Timer::AnimationUpdate) && pSoldier->animationPlayback().delay() != 10000 )
#endif
            {
#ifdef NETWORKED
                // DEF:
                // Check for TIMING delay here only if in Realtime
                if( gTacticalStatus.uiFlags & REALTIME)
                    if ( pSoldier->movement().recordingMovement() )
                        CheckForSlowSoldier( pSoldier );
#endif

                // Check if we need to look for items
                if ( pSoldier->status().flags() & SOLDIER_LOOKFOR_ITEMS )
                {
                    RevealRoofsAndItems(pSoldier, TRUE, FALSE, pSoldier->position().level(), FALSE );
                    pSoldier->status().flags() &= (~SOLDIER_LOOKFOR_ITEMS);
                }


                pSoldier->timing().start(SoldierTimingComponent::Timer::AnimationUpdate, pSoldier->animationPlayback().delay());

                fNoAPsForPendingAction = FALSE;

#ifdef NETWORKED
                // Get the path update, if there is 1
                if (pSoldier->replication().updatedFromNetwork())
                    UpdateSoldierFromNetwork(pSoldier);

                // Endless-footstep guard. A remote LAN-team copy has no locomotion
                // driver of its own -- it "walks" via streamed position updates from
                // the owner. If the owner's final stop never arrives/sticks, the copy
                // cycles its walk anim (re-triggering footstep sounds) in place
                // forever -- only a hard state change (e.g. getting shot) clears it.
                // A genuine walk advances a tile every few frames, so a copy stuck in
                // a MOVING anim with an UNCHANGED gridno across many frames is wedged:
                // stop it explicitly. (The route-execution stop on LAN copies is used the same
                // way at combat entry / sighting halt / the per-turn sweep.)
                if ( is_networked && pSoldier->roster().team() >= LAN_TEAM_ONE
                    && pSoldier->roster().active() && pSoldier->roster().inSector()
                    && pSoldier->position().gridNo() >= 0 && pSoldier->position().gridNo() < WORLD_MAX
                    && !( pSoldier->status().flags() & SOLDIER_PAUSEANIMOVE )
                    && !pSoldier->animationActivity().paused()
                    && ( gAnimControl[ pSoldier->animationPlayback().state() ].uiFlags & ANIM_MOVING ) )
                {
                    static INT16  s_lanLastGrid[ TOTAL_SOLDIERS ];
                    static UINT16 s_lanStuckFrames[ TOTAL_SOLDIERS ];
                    UINT8 ubLanId = pSoldier->identity().id();
                    if ( ubLanId < TOTAL_SOLDIERS )
                    {
                        if ( s_lanLastGrid[ ubLanId ] == pSoldier->position().gridNo() )
                        {
                            if ( ++s_lanStuckFrames[ ubLanId ] > 30 )   // ~stuck (a real walk changes tiles)
                            {
                                s_lanStuckFrames[ ubLanId ] = 0;
                                (void)TacticalActorRouteExecution::stopAt(*pSoldier, pSoldier->position().gridNo(), pSoldier->position().direction() );
                            }
                        }
                        else
                        {
                            s_lanLastGrid[ ubLanId ] = pSoldier->position().gridNo();
                            s_lanStuckFrames[ ubLanId ] = 0;
                        }
                    }
                }
#endif

                // Check if we are moving and we deduct points and we have no points
                if ( !( ( gAnimControl[ pSoldier->animationPlayback().state() ].uiFlags & ( ANIM_MOVING | ANIM_SPECIALMOVE ) ) && pSoldier->movement().outOfActionPoints() ) && !pSoldier->animationActivity().paused()    )
                {
                    if ( !AdjustToNextAnimationFrame( pSoldier ) )
                    {
                        continue;
                    }
                    if ( !( gAnimControl[ pSoldier->animationPlayback().state() ].uiFlags & ANIM_SPECIALMOVE ) )
                    {
                        HandleNextTileWaiting( pSoldier ); // Check if we are waiting for an opened path
                    }

                    // Update world data with new position, etc
                    // Determine gameworld cells corrds of guy
                    if ( gAnimControl[ pSoldier->animationPlayback().state() ].uiFlags & ( ANIM_MOVING | ANIM_SPECIALMOVE ) && !( pSoldier->status().flags() & SOLDIER_PAUSEANIMOVE ) )
                    {
                        fKeepMoving = TRUE;

                        pSoldier->movement().resumeMovement();

                        // CHECK TO SEE IF WE'RE ON A MIDDLE TILE
                        if ( pSoldier->movement().crossedDestinationCenter() )
                        {
                            pSoldier->movement().clearPastDestination();
                            // assign X/Y values back to make sure we are at the center of the tile
                            // (to prevent mercs from going through corners of tiles and producing
                            // structure data complaints)

                            //pSoldier->position().worldX() = pSoldier->pathing().destinationX();
                            //pSoldier->position().worldY() = pSoldier->pathing().destinationY();
                            HandleBloodForNewGridNo( pSoldier );
                            if ( !( ( gAnimControl[ pSoldier->animationPlayback().state() ].uiFlags & ANIM_SPECIALMOVE ) && pSoldier->position().gridNo() != pSoldier->pathing().finalDestinationGrid()) )
                            {
                                //OK, we're at the MIDDLE of a new tile...
                                HandleAtNewGridNo( pSoldier, &fKeepMoving );
                            }
                            if ( gTacticalStatus.bBoxingState != NOT_BOXING && (gTacticalStatus.bBoxingState == BOXING_WAITING_FOR_PLAYER ||
                                        gTacticalStatus.bBoxingState == PRE_BOXING || gTacticalStatus.bBoxingState == BOXING) )
                            {
                                BoxingMovementCheck( pSoldier );
                            }

                            // Are we at our final destination?
                            if ( pSoldier->pathing().finalDestinationGrid() == pSoldier->position().gridNo() )
                            {
                                // Cancel path....
                                pSoldier->pathing().pathIndex() = pSoldier->pathing().pathSize() = 0;
                                // Cancel reverse
                                pSoldier->movement().setReverse(false);
                                BOOLEAN fAimAfterMove = FALSE;
                                if ( pSoldier->animationPlayback().state() == WALKING_ALTERNATIVE_RDY || pSoldier->animationPlayback().state() == SIDE_STEP_ALTERNATIVE_RDY )
                                {
                                    fAimAfterMove = TRUE;
                                    pSoldier->animationIntent().queueFacingAnimation(
                                        AIM_ALTERNATIVE_STAND, pSoldier->position().direction() );
                                }
                                else if ( pSoldier->animationPlayback().state() == SIDE_STEP_WEAPON_RDY || pSoldier->animationPlayback().state() == WALKING_WEAPON_RDY )
                                {
                                    fAimAfterMove = TRUE;
                                    pSoldier->animationIntent().queueFacingAnimation(
                                        AIM_RIFLE_STAND, pSoldier->position().direction() );
                                }
                                else if ( pSoldier->animationPlayback().state() == SIDE_STEP_DUAL_RDY || pSoldier->animationPlayback().state() == WALKING_DUAL_RDY )
                                {
                                    fAimAfterMove = TRUE;
                                    pSoldier->animationIntent().queueFacingAnimation(
                                        AIM_DUAL_STAND, pSoldier->position().direction() );
                                }
								else if ( pSoldier->animationPlayback().state() == CROUCHEDMOVE_RIFLE_READY )
								{
									fAimAfterMove = TRUE;
									pSoldier->animationIntent().queueFacingAnimation(
										AIM_RIFLE_CROUCH, pSoldier->position().direction() );
								}
								else if ( pSoldier->animationPlayback().state() == CROUCHEDMOVE_PISTOL_READY )
								{
									fAimAfterMove = TRUE;
									pSoldier->animationIntent().queueFacingAnimation(
										AIM_RIFLE_CROUCH, pSoldier->position().direction() );
								}
								else if ( pSoldier->animationPlayback().state() == CROUCHEDMOVE_DUAL_READY )
								{
									fAimAfterMove = TRUE;
									pSoldier->animationIntent().queueFacingAnimation(
										AIM_DUAL_CROUCH, pSoldier->position().direction() );
								}

                                // OK, if we are the selected soldier, refresh some UI stuff
                                if ( pSoldier->identity().id() == gusSelectedSoldier )
                                {
                                    gfUIRefreshArrows = TRUE;
                                }
                                // ATE: Play landing sound.....
                                if ( pSoldier->animationPlayback().state() == JUMP_OVER_BLOCKING_PERSON || pSoldier->animationPlayback().state() == LONG_JUMP )
                                {
                                    PlaySoldierFootstepSound( pSoldier );
                                }
                                // If we are a robot, play stop sound...
                                if ( pSoldier->status().flags() & SOLDIER_ROBOT )
                                {
                                    PlaySoldierJA2Sample( pSoldier->identity().id(), ROBOT_STOP, RATE_11025, SoundVolume( HIGHVOLUME, pSoldier->position().gridNo() ), 1, SoundDir( pSoldier->position().gridNo() ), TRUE );
                                }

                                // Update to middle if we're on destination
                                dXPos = pSoldier->pathing().destinationX();
                                dYPos = pSoldier->pathing().destinationY();
                                (void)TacticalActorWorldPlacement::setPosition(*pSoldier, dXPos, dYPos );
#ifdef NETWORKED
                                // DEF: Test Code
                                StopSoldierMovementTime(pSoldier);
#endif
                                // CHECK IF WE HAVE A PENDING ANIMATION
                                if ( pSoldier->animationIntent().pendingAnimation() != NO_PENDING_ANIMATION )
                                {
                                    TacticalActorAnimationTransitions::changeState(*pSoldier,  pSoldier->animationIntent().pendingAnimation(), 0 , FALSE );
                                    pSoldier->animationIntent().clearPendingAnimation();

                                    if ( pSoldier->animationIntent().pendingDirection() != NO_PENDING_DIRECTION )
                                    {
                                        (void)TacticalActorOrientation::setDesiredDirection(*pSoldier, pSoldier->animationIntent().pendingDirection() );
                                        pSoldier->animationIntent().clearPendingDirection();
                                    }

                                }

                                // CHECK IF WE HAVE A PENDING ACTION
                                if ( pSoldier->movement().waitingForAction() )
                                {
                                    if ( pSoldier->movement().waitAction() == 2 )
                                    {
                                        pSoldier->movement().requestWaitAction( 1 );

                                        if ( gubWaitingForAllMercsToExitCode == WAIT_FOR_MERCS_TO_WALKOFF_SCREEN )
                                        {
                                            pSoldier->pathing().pathIndex()--; // ATE wanted this line here...
                                            AdjustSoldierPathToGoOffEdge( pSoldier, pSoldier->position().gridNo(), (UINT8)pSoldier->pendingAction().primaryData() );
                                            continue;
                                        }
                                    }
                                    else if ( pSoldier->movement().waitAction() == 1 )
                                    {
                                        pSoldier->movement().clearWaitAction();
										gusNumMercsUntilWaitingOver = max(0, gusNumMercsUntilWaitingOver - 1);
                                        (void)TacticalActorRouteExecution::settleIntoStationaryStance(*pSoldier);
                                        // If we are at an exit-grid, make disappear.....
                                        if ( gubWaitingForAllMercsToExitCode == WAIT_FOR_MERCS_TO_WALK_TO_GRIDNO )
                                        {
                                            RemoveSoldierFromTacticalSector( pSoldier, TRUE ); // Remove!
                                        }
                                    }
                                }
                                else if ( pSoldier->pendingAction().active() )
                                {
                                    DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("We are inside the IF PENDING Animation with soldier #%d", pSoldier->identity().id()) );

                                    if ( pSoldier->pendingAction().action() == MERC_OPENDOOR ||   pSoldier->pendingAction().action() == MERC_OPENSTRUCT )
                                    {
                                        const TacticalEntityId actor =
                                            GetJa2TacticalEntityId( *pSoldier );
                                        if ( HasPendingReplayWorldObjectInteractionCommand(
                                                actor,
                                                TacticalWorldObjectOrigin::PendingAction ) )
                                        {
											continue;
                                        }
                                        sGridNo =
                                            pSoldier->pendingAction().secondaryData();
                                        const UINT32 rawStructureId =
                                            pSoldier->pendingAction().primaryData();
                                        if ( rawStructureId > UINT16_MAX ||
                                            FindStructureByID(
                                                sGridNo,
                                                static_cast<UINT16>( rawStructureId ) ) == NULL )
                                        {
#ifdef JA2BETAVERSION
                                            ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_BETAVERSION, L"Told to open struct at %d and none was found", sGridNo );
#endif
											(void)TacticalActorRouteExecution::stopAt(*pSoldier, pSoldier->position().gridNo(), pSoldier->position().direction() );
											pSoldier->runtime().worldObject.reset();
											pSoldier->pendingAction().clearAction();
                                            fKeepMoving = FALSE;
                                        }
                                        else
                                        {
                                        const SimulationCommandDispatchResult interaction =
                                            TryDispatchSystemPendingWorldObjectInteractionCommandNow(
                                                actor );
                                        if ( interaction.accepted() )
                                        {
											if ( !interaction.processed() ) continue;
                                        }
                                        else
                                        {
                                            fNoAPsForPendingAction = TRUE;
                                        }
										}
                                    }

									// Flugente: we are doing something here - stop multi-turn-action
									TacticalActorLongActions::cancel(*pSoldier, FALSE );

                                    if ( pSoldier->pendingAction().action() == MERC_PICKUPITEM    )
                                    {
                                        if ( !TryValidatePendingWorldItemPickup( *pSoldier ) )
                                        {
                                            continue;
                                        }
                                        sGridNo = pSoldier->pendingAction().secondaryData();

                                        if ( sGridNo == pSoldier->position().gridNo() )
                                        {
                                            // OK, now, if in realtime
                                            if ( !( IsJa2TacticalCombatActive() ) )
                                            {
                                                // If the two gridnos are not the same, check to see if we can
                                                // now go into it
                                                if ( sGridNo != (pSoldier->pendingAction().quaternaryData() ))
                                                {
                                                    if ( NewOKDestination( pSoldier, pSoldier->pendingAction().quaternaryData(), TRUE, pSoldier->position().level() ) )
                                                    {
                                                        // GOTO NEW TILE!
                                                        SoldierPickupItem( pSoldier, pSoldier->pendingAction().primaryData(), pSoldier->pendingAction().quaternaryData(), pSoldier->pendingAction().tertiaryData(), pSoldier->runtime().pendingAction.targetIncarnation );
                                                        continue;
                                                    }
                                                }
                                            }

                                            // OK MORON, DOUBLE CHECK THAT THE ITEM EXISTS HERE...
                                            if ( pSoldier->pendingAction().primaryData() != ITEM_PICKUP_ACTION_ALL )
                                            {
                                                PickPickupAnimation( pSoldier, pSoldier->pendingAction().primaryData(), pSoldier->pendingAction().quaternaryData(), pSoldier->pendingAction().tertiaryData() );
                                            }
                                            else
                                            {
                                                PickPickupAnimation( pSoldier, pSoldier->pendingAction().primaryData(), pSoldier->pendingAction().quaternaryData(), pSoldier->pendingAction().tertiaryData() );
                                            }
                                        }
                                        else
                                        {
                                            (void)TacticalActorRouteExecution::settleIntoStationaryStance(*pSoldier);
                                        }
                                    }
                                    else if ( pSoldier->pendingAction().action() == MERC_PUNCH    )
                                    {
                                        // for the benefit of the AI
                                        pSoldier->aiPlanning().action() = AI_ACTION_KNIFE_STAB;

                                        const bool began = TacticalActorCombatActions::beginPunchAttack(
                                            *pSoldier,
                                            pSoldier->pendingAction().secondaryData(),
                                            pSoldier->pendingAction().tertiaryData() );
                                        // A co-op walk-up's attack takes its native chain from here.
                                        NoteDedicatedCoopMeleeArrival( *pSoldier, began );
                                        pSoldier->pendingAction().clearAction();
                                    }
                                    else if ( pSoldier->pendingAction().action() == MERC_TALK )
                                    {
                                        (void)TryCompletePendingConversationCommand( *pSoldier );
                                    }
                                    else if ( pSoldier->pendingAction().action() == MERC_DROPBOMB )
                                    {
                                        (void)TacticalActorExplosives::
                                            beginBombPlacement(*pSoldier);
                                        pSoldier->pendingAction().clearAction();
                                    }
                                    else if ( pSoldier->pendingAction().action() == MERC_STEAL    )
                                    {
                                        (void)TryCompletePendingStealCommand( *pSoldier );
                                    }
                                    else if ( pSoldier->pendingAction().action() == MERC_KNIFEATTACK)
                                    {
                                        // for the benefit of the AI
                                        pSoldier->aiPlanning().action() = AI_ACTION_KNIFE_STAB;

                                        const bool began = TacticalActorCombatActions::beginBladeAttack(
                                            *pSoldier,
                                            pSoldier->pendingAction().secondaryData(),
                                            pSoldier->pendingAction().tertiaryData() );
                                        // A co-op walk-up's attack takes its native chain from here.
                                        NoteDedicatedCoopMeleeArrival( *pSoldier, began );
                                        pSoldier->pendingAction().clearAction();
                                    }
                                    else if ( pSoldier->pendingAction().action() == MERC_GIVEAID  )
                                    {
                                        (void)TacticalActorMedicalSession::beginFirstAid(
                                            *pSoldier,
                                            pSoldier->pendingAction().secondaryData(),
                                            pSoldier->pendingAction().tertiaryData() );
                                        pSoldier->pendingAction().clearAction();
                                    }
                                    else if ( pSoldier->pendingAction().action() == MERC_REPAIR   )
                                    {
                                        (void)TacticalActorFieldOperations::beginRepair(
                                            *pSoldier,
                                            pSoldier->pendingAction().secondaryData(),
                                            pSoldier->pendingAction().tertiaryData() );
                                        pSoldier->pendingAction().clearAction();
                                    }
                                    else if ( pSoldier->pendingAction().action() == MERC_FUEL_VEHICLE )
                                    {
                                        (void)TacticalActorFieldOperations::beginRefuel(
                                            *pSoldier,
                                            pSoldier->pendingAction().secondaryData(),
                                            pSoldier->pendingAction().tertiaryData() );
                                        pSoldier->pendingAction().clearAction();
                                    }
                                    else if ( pSoldier->pendingAction().action() == MERC_RELOADROBOT  )
                                    {
                                        (void)TacticalActorFieldOperations::beginRobotReload(
                                            *pSoldier,
                                            pSoldier->pendingAction().secondaryData(),
                                            pSoldier->pendingAction().tertiaryData() );
                                        pSoldier->pendingAction().clearAction();
                                    }
                                    else if ( pSoldier->pendingAction().action() == MERC_TAKEBLOOD    )
                                    {
                                        (void)TacticalActorFieldOperations::beginCorpseBloodCollection(
                                            *pSoldier,
                                            pSoldier->pendingAction().secondaryData(),
                                            pSoldier->pendingAction().tertiaryData() );
                                        pSoldier->pendingAction().clearAction();
                                    }
                                    else if ( pSoldier->pendingAction().action() == MERC_ATTACH_CAN )
                                    {
                                        (void)TacticalActorFieldOperations::attachDoorAlarm(
                                            *pSoldier,
                                            pSoldier->pendingAction().secondaryData(),
                                            pSoldier->pendingAction().tertiaryData() );
                                        pSoldier->pendingAction().clearAction();
                                    }
                                    else if ( pSoldier->pendingAction().action() == MERC_ENTER_VEHICLE    )
                                    {
                                        (void)TryCompletePendingVehicleCommand( *pSoldier );
                                        continue;
                                    }
                                    else if ( pSoldier->pendingAction().action() == MERC_CUTFFENCE )
                                    {
                                        (void)TacticalActorFieldOperations::beginFenceCutting(
                                            *pSoldier,
                                            pSoldier->pendingAction().secondaryData(),
                                            pSoldier->pendingAction().tertiaryData() );
                                        pSoldier->pendingAction().clearAction();
                                    }
                                    else if ( pSoldier->pendingAction().action() == MERC_BUILD_FORTIFICATION )
                                    {
                                        (void)TacticalActorFieldOperations::beginFortification(
                                            *pSoldier,
                                            pSoldier->pendingAction().secondaryData(),
                                            pSoldier->pendingAction().tertiaryData() );
                                        pSoldier->pendingAction().clearAction();
                                    }
                                    else if ( pSoldier->pendingAction().action() == MERC_HANDCUFF_PERSON )
                                    {
                                        (void)TacticalActorInteractions::handcuffPerson(
                                            *pSoldier,
                                            pSoldier->pendingAction().secondaryData(),
                                            pSoldier->pendingAction().tertiaryData() );
                                        pSoldier->pendingAction().clearAction();
                                    }
                                    else if ( pSoldier->pendingAction().action() == MERC_APPLYITEM )
                                    {
                                        (void)TacticalActorInteractions::applyItemToPerson(
                                            *pSoldier,
                                            pSoldier->pendingAction().secondaryData(),
                                            pSoldier->pendingAction().tertiaryData() );
                                        pSoldier->pendingAction().clearAction();
                                    }
                                    else if ( pSoldier->pendingAction().action() == MERC_GIVEITEM )
                                    {
                                        (void)TacticalActorInteractions::beginGivingItem(
                                            *pSoldier);
                                        pSoldier->pendingAction().clearAction();
                                    }
									else if ( pSoldier->pendingAction().action() == MERC_INTERACTIVEACTION )
									{
										(void)TacticalActorFieldOperations::performInteractiveAction(
											*pSoldier,
											pSoldier->pendingAction().secondaryData(),
											pSoldier->pendingAction().tertiaryData() );
										pSoldier->pendingAction().clearAction();
									}
									else if ( pSoldier->pendingAction().action() == MERC_FILLBLOODBAG )
									{
										(void)TacticalActorInteractions::collectBloodFromPerson(
											*pSoldier,
											pSoldier->pendingAction().secondaryData(),
											pSoldier->pendingAction().tertiaryData() );
										pSoldier->pendingAction().clearAction();
									}
									else if ( pSoldier->pendingAction().action() == MERC_MEDICALSPLINT )
									{
										(void)TacticalActorInteractions::applySplintToPerson(
											*pSoldier,
											pSoldier->pendingAction().secondaryData(),
											pSoldier->pendingAction().tertiaryData() );
										pSoldier->pendingAction().clearAction();
									}
									
                                    if ( fNoAPsForPendingAction )
                                    {
                                        // Change status of guy to waiting
                                        HaltMoveForSoldierOutOfPoints( pSoldier );
                                        fKeepMoving = FALSE;
                                        pSoldier->animationIntent().clearFacingAnimation();
                                    }
								}
                                else
                                {
                                    // OK, ADJUST TO STANDING, WE ARE DONE
                                    // DO NOTHING IF WE ARE UNCONSCIOUS
                                    if ( pSoldier->vitals().health() >= OKLIFE )
                                    {
                                        if ( pSoldier->identity().bodyType() == CROW )
                                        {
                                            // If we are flying, don't stop!
                                            if ( pSoldier->position().heightAdjustment() == 0 )
                                            {
                                                (void)TacticalActorRouteExecution::settleIntoStationaryStance(*pSoldier);
                                            }
                                        }
                                        else
                                        {
                                            UnSetUIBusy( pSoldier->identity().id() );

                                            if ( !fAimAfterMove ) // SANDRO - don't do this after movement with weapon raised
                                            {
                                                // Retaining eligible locomotion avoids the AP cost of
                                                // starting another run. Crouched locomotion is excluded
                                                // by the policy because it has no restart surcharge and
                                                // otherwise freezes on its final stride frame.
                                                const BOOLEAN fRetainMovementAnimation =
                                                    ShouldRetainMovementAnimationAtDestination(
                                                        IsJa2TacticalTurnBasedCombat() &&
                                                        ( pSoldier->status().flags() & SOLDIER_PC ) &&
                                                        gGameExternalOptions.fNoStandingAnimAdjustInCombat &&
                                                        !pSoldier->collapseState().tactical() &&
                                                        !pSoldier->collapseState().breathTriggered(),
                                                        pSoldier->animationPlayback().state(),
                                                        gAnimControl[ pSoldier->animationPlayback().state() ] );

                                                if ( fRetainMovementAnimation )
                                                {
                                                    (void)TacticalActorRouteExecution::setOutOfActionPoints(*pSoldier, true );

                                                    pSoldier->animationIntent().clearFacingAnimation();
                                                    pSoldier->pendingAction().clearAction();
                                                }
                                                else
                                                {
                                                    (void)TacticalActorRouteExecution::settleIntoStationaryStance(*pSoldier);
                                                }
                                            }
                                        }
                                    }
                                }

                                // RESET MOVE FAST FLAG
                                if ( (pSoldier->identity().profile() == NO_PROFILE)    )
                                {
                                    pSoldier->movement().clearUiMovementFast();
                                }

                                // if AI moving and waiting to process something at end of
                                // move, have them handled the very next frame
                                if (pSoldier->dialogue().quoteActionId() == QUOTE_ACTION_ID_CHECKFORDEST)
                                {
                                    pSoldier->aiBehavior().flags() |= AI_HANDLE_EVERY_FRAME;
                                }

                                fKeepMoving = FALSE;
                            }
                            else if ( !pSoldier->movement().outOfActionPoints() )
                            {
                                // Increment path....
                                pSoldier->pathing().pathIndex()++;

                                if ( pSoldier->pathing().pathIndex() > pSoldier->pathing().pathSize() )
                                {
                                    pSoldier->pathing().pathIndex() = pSoldier->pathing().pathSize();
                                }

                                // Are we at the end?
                                if ( pSoldier->pathing().pathIndex() == pSoldier->pathing().pathSize() )
                                {
                                    // ATE: Pop up warning....
                                    if ( pSoldier->pathing().pathSize() != MAX_PATH_LIST_SIZE )
                                    {
#ifdef JA2BETAVERSION
                                        ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_TESTVERSION, L"Path for %s ( %d ) did not make merc get to dest (%d spaces away).",
                                                pSoldier->GetName(), pSoldier->identity().id(), PythSpacesAway( pSoldier->pathing().finalDestinationGrid(), pSoldier->position().gridNo()) );
#endif
                                    }

                                    // In case this is an AI person with the path-stored flag set,
                                    // turn it OFF since we have exhausted our stored path
                                    pSoldier->pathing().stored() = FALSE;
                                    if (!TileIsOutOfBounds(pSoldier->movement().absoluteDestination()))
                                    {
                                        // We have not made it to our dest... but it's better to let the AI handle this itself,
                                        // on the very next fram
                                        pSoldier->aiBehavior().flags() |= AI_HANDLE_EVERY_FRAME;
                                    }
                                    else
                                    {
                                        // ATE: Added this to fcalilitate the fact
                                        // that our final dest may now have people on it....
                                        // 0verhaul:    But what if this is turn-based? The soldier may be waiting forever for
                                        // the other one to leave the position, but since it's turn-based he never will.
                                        // Is that an issue here?
                                        // Yes, I think it is.  I found a situation where the soldier's path led through another
                                        // soldier. The other soldier wasn't even at the destination but his path invariably
                                        // led through that soldier.    Since this was set up to allow that, he ended up deadlocked
                                        // in "take cover" mode waiting for the soldier right next to him to leave.
                                        // So in turn-based mode, we will just allow the soldier to re-think his next move.
                                        if ( IsJa2TacticalTurnBasedCombat())
                                        {
                                            ActionDone( pSoldier);
                                            (void)TacticalActorRouteExecution::settleIntoStationaryStance(*pSoldier);
                                            continue;
                                        }
                                        else
                                        {
                                            if ( FindBestPath( pSoldier, pSoldier->pathing().finalDestinationGrid(), pSoldier->position().level(), pSoldier->movement().mode(),
                                                        NO_COPYROUTE, PATH_THROUGH_PEOPLE ) != 0 )
                                            {
                                                INT32 sNewGridNo;
                                                sNewGridNo = NewGridNo( pSoldier->position().gridNo(), DirectionInc( (UINT8)guiPathingData[ 0 ] ) );
                                                SetDelayedTileWaiting( pSoldier, sNewGridNo, 1 );
                                            }

                                            // We have not made it to our dest... set flag that we are waiting....
                                            if ( !TacticalActorRouteExecution::requestPath(*pSoldier, pSoldier->pathing().finalDestinationGrid(), pSoldier->movement().mode(), TacticalActorRouteExecution::PathOrigin::ContinueMovement, false) )
                                            {
                                                // ATE: To do here.... we could not get path, so we have to stop
                                                // 0verhaul:    May also need to clear the action type so that the soldier will know
                                                // to re-think another move instead of waiting for nothing to finish happening.
                                                (void)TacticalActorRouteExecution::settleIntoStationaryStance(*pSoldier);
                                                continue;
                                            }
                                        }
                                    }
                                }
                                else
                                {
                                    // OK, Now find another dest grindo....
                                    if ( !( gAnimControl[ pSoldier->animationPlayback().state() ].uiFlags & ANIM_SPECIALMOVE ) )
                                    {
                                        // OK, now we want to see if we can continue to another tile...
                                        if ( !HandleGotoNewGridNo( pSoldier, &fKeepMoving, FALSE, pSoldier->animationPlayback().state() ) )
                                        {
                                            continue;
                                        }
                                    }
                                    else
                                    {
                                        // Change desired direction
                                        // Just change direction
                                        (void)TacticalActorOrientation::setMovementDestination(*pSoldier, (UINT8) pSoldier->pathing().path()[ pSoldier->pathing().pathIndex() ], FALSE, pSoldier->animationPlayback().state() );
                                    }

                                    if ( gTacticalStatus.bBoxingState != NOT_BOXING && (gTacticalStatus.bBoxingState == BOXING_WAITING_FOR_PLAYER ||
                                                gTacticalStatus.bBoxingState == PRE_BOXING || gTacticalStatus.bBoxingState == BOXING) )
                                    {
                                        BoxingMovementCheck( pSoldier );
                                    }
                                }
                            }
                        }

                        if ( ( pSoldier->status().flags() & SOLDIER_PAUSEANIMOVE ) )
                        {
                            fKeepMoving = FALSE;
                        }

                        BOOLEAN executeCondition = FALSE;

                        if (is_networked)
                        {
                            if ( !pSoldier->movement().movementPaused() && fKeepMoving && !pSoldier->movement().outOfActionPoints() )
                                executeCondition = TRUE;
                        }   
                        else
                        {
                            if ( !pSoldier->movement().movementPaused() && fKeepMoving )
                                executeCondition = TRUE;
                        }

                        // DO WALKING
                        if ( executeCondition )
                        {
                            // Determine deltas
                            //  dDeltaX = pSoldier->pathing().destinationX() - pSoldier->position().worldX();
                            //dDeltaY = pSoldier->pathing().destinationY() - pSoldier->position().worldY();

                            // Determine angle
                            //  dAngle = (FLOAT)atan2( dDeltaX, dDeltaY );
                            dAngle = gdRadiansForAngle[ pSoldier->movement().animationDirection() ];

							FLOAT movementchange = gAnimControl[pSoldier->animationPlayback().state()].dMovementChange;

                            // For walking, base it on body type!
                            if ( pSoldier->animationPlayback().state() == WALKING ||
                                    pSoldier->animationPlayback().state() == WALKING_WEAPON_RDY ||
                                    pSoldier->animationPlayback().state() == WALKING_DUAL_RDY ||
                                    pSoldier->animationPlayback().state() == WALKING_ALTERNATIVE_RDY )
                            {
								movementchange = gubAnimWalkSpeeds[pSoldier->identity().bodyType()].dMovementChange;
                            }

							TacticalActorLocomotion::move(*pSoldier,  movementchange, dAngle, TRUE );
						}
                    }
                    // Check for direction change
                    if ( gAnimControl[ pSoldier->animationPlayback().state() ].uiFlags & ANIM_TURNING )
                    {
                        (void)TacticalActorOrientation::advanceTurn(*pSoldier);
                    }
                }

#ifdef NETWORKED
                if(!pSoldier->movement().outOfActionPoints() )
                    pSoldier->replication().recordUpdate( GetJA2Clock() );
                if (pSoldier->replication().updatedFromNetwork())
                    UpdateSoldierFromNetwork(pSoldier);
#endif
                //haydens network soldier update ->>
                if(is_client)
                    UpdateSoldierToNetwork ( pSoldier );
            }

            if ( !gfPauseAllAI &&
                    ( (IsJa2TacticalTurnBasedCombat()) ||
                       (fHandleAI && guiAISlotToHandle == cnt) || (pSoldier->aiBehavior().flags() & AI_HANDLE_EVERY_FRAME) || gTacticalStatus.fAutoBandageMode ) )
            {
                HandleSoldierAI( pSoldier );
                if ( !(IsJa2TacticalTurnBasedCombat()) )
                {
                    if (GetJA2Clock() - iTimerVal > RT_AI_TIMESLICE)
                    {
                        // don't do any more AI this time!
                        fHandleAI = FALSE;
                    }
                    else
                    {
                        // we still have time to handle AI; skip to the next person
                        fHandleAI = NextAIToHandle( guiAISlotToHandle );
                    }
                }
            }
        }
    }

    if ( Ja2AwayTacticalActorSlotCount() > 0 && !gfPauseAllAI && !(IsJa2TacticalCombatActive()) && guiAISlotToHandle == HANDLE_OFF_MAP_MERC && guiAIAwaySlotToHandle != RESET_HANDLE_OF_OFF_MAP_MERCS )
    {
        pSoldier = ResolveJa2AwayTacticalActorSlot(guiAIAwaySlotToHandle);

        // Syncronize for upcoming soldier counters
        SYNCTIMECOUNTER( );

        if ( pSoldier != NULL )
        {
            // the ONLY thing to do with away soldiers is process their schedule if they have one
            // and there is an action for them to do (like go on-sector)
            if (pSoldier->aiBehavior().flags() & AI_CHECK_SCHEDULE)
            {
                HandleSoldierAI( pSoldier );
            }
        }
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // SANDRO - hack! - resolve possible pending interrupt
    // A dedicated server has no selected merc: the one who paid stands for it.
    extern BOOLEAN gfDedicatedServer;
    if ( ( gfDedicatedServer ? ( pSoldier = ResolveJa2PendingInterruptPlayerActor() ) != NULL :
        GetSoldier(&pSoldier, gusSelectedSoldier) ) && UsingImprovedInterruptSystem() )
    {
        if ( pSoldier->roster().active() )
        {
            // Stock forgets an attack that still waits for its stance when its merc is
            // interrupted (the pending animation below, the rise from prone in
            // StartInterrupt). Then it is over for both players too.
            const bool fDropsAttack = DedicatedCoopAttackAwaitsStance( *pSoldier );
            if ( ResolvePendingInterrupt( pSoldier, UNDEFINED_INTERRUPT ) )
            {
                if ( fDropsAttack )
                    DropDedicatedCoopAttack( *pSoldier );
                fKeepMoving = FALSE;
                (void)TacticalActorRouteExecution::setOutOfActionPoints(*pSoldier, true );
                (void)TacticalActorRouteExecution::returnInterruptedThrow( *pSoldier );
                pSoldier->animationIntent().clearFacingAnimation();

                // "artificially" set lock ui flag in this case
                if (pSoldier->roster().team() == gbPlayerNum)
                {
                    //AddTopMessage( COMPUTER_INTERRUPT_MESSAGE, Message[STR_INTERRUPT] );
                    guiPendingOverrideEvent = LU_BEGINUILOCK;   
                    HandleTacticalUI( );
                }

                // return early
                gubNPCAPBudget = 0;
                gubNPCDistLimit = 0;

                return( TRUE );
            }
        }
    }
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // Turn off auto bandage if we need to...
    if ( gTacticalStatus.fAutoBandageMode )
    {
        if ( !CanAutoBandage( TRUE) )
        {
            SetAutoBandageComplete( );
        }
    }

    // Check if we should be doing a special event once guys get to a location...
    if ( gubWaitingForAllMercsToExitCode != 0 )
    {
        // Check if we have gone past our time...
        if ( ( GetJA2Clock( ) - guiWaitingForAllMercsToExitTimer ) > 2500 )
        {
            // OK, set num waiting to 0
#ifdef JA2BETAVERSION
            ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_DEBUG, L"Waiting too long for Mercs to exit...forcing entry." );
#endif
			gusNumMercsUntilWaitingOver = 0;

            // Reset all waitng codes
            for ( cnt = 0; cnt < Ja2ActiveTacticalActorSlotCount(); cnt++ )
            {
                pSoldier = ResolveJa2ActiveTacticalActorSlot(cnt);
                if ( pSoldier != NULL )
                {
                    pSoldier->movement().clearWaitAction();
                }
            }
        }
    }

    if ( gusNumMercsUntilWaitingOver == 0 )
    {
        // ATE: Unset flag to ignore sight...
        gTacticalStatus.uiFlags &= ( ~DISALLOW_SIGHT );

        // OK cheif, do something here....
        switch( gubWaitingForAllMercsToExitCode )
        {
            case WAIT_FOR_MERCS_TO_WALKOFF_SCREEN:

                if ( ( GetJa2TacticalCurrentTeam() == gbPlayerNum ) )
                {
                    guiPendingOverrideEvent = LU_ENDUILOCK;
                    HandleTacticalUI( );
                }
                AllMercsHaveWalkedOffSector( );
                break;

            case WAIT_FOR_MERCS_TO_WALKON_SCREEN:

                // OK, unset UI
                if ( ( GetJa2TacticalCurrentTeam() == gbPlayerNum ) )
                {
                    guiPendingOverrideEvent = LU_ENDUILOCK;
                    HandleTacticalUI( );
                }
                break;

            case WAIT_FOR_MERCS_TO_WALK_TO_GRIDNO:

                // OK, unset UI
                if ( ( GetJa2TacticalCurrentTeam() == gbPlayerNum ) )
                {
                    guiPendingOverrideEvent = LU_ENDUILOCK;
                    HandleTacticalUI( );
                }
                AllMercsWalkedToExitGrid( );
                break;

        }

        // ATE; Turn off tactical status flag...
        gTacticalStatus.uiFlags &= ( ~IGNORE_ALL_OBSTACLES );

        gubWaitingForAllMercsToExitCode = 0;
    }

    // reset these AI-related global variables to 0 to ensure they don't interfere with the UI
    gubNPCAPBudget = 0;
    gubNPCDistLimit = 0;
    return( TRUE );
}

void HaltGuyFromNewGridNoBecauseOfNoAPs(
	TacticalActor *pSoldier,
	BOOLEAN fReplicateStop )
{
    HaltMoveForSoldierOutOfPoints( pSoldier, fReplicateStop );
    pSoldier->animationIntent().clearFacingAnimation();
    pSoldier->pendingAction().clearAction();
    UnMarkMovementReserved( pSoldier );
    // Display message if our merc...
    if ( pSoldier->roster().team() == gbPlayerNum && ( IsJa2TacticalCombatActive() ) )
    {
        ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, TacticalStr[ GUY_HAS_RUN_OUT_OF_APS_STR ], pSoldier->GetName() );
    }
    UnSetUIBusy( pSoldier->identity().id() );
    // OK, Unset engaged in CONV, something changed...
    UnSetEngagedInConvFromPCAction( pSoldier );
}

static void HandleLocateToGuyAsHeWalks( TacticalActor *pSoldier )
{
    // Our guys if option set,
    if ( pSoldier->roster().team() == gbPlayerNum )
    {
        // IF tracking on, center on guy....
        if ( gGameSettings.fOptions[ TOPTION_TRACKING_MODE ] )
        {
            LocateSoldier( pSoldier->identity().id(), FALSE );
        }
    }
    else
    {
        // Others if visible...
        if ( pSoldier->awareness().visibility() != -1 )
        {
            // ATE: If we are visible, and have not already removed roofs, goforit
            if ( pSoldier->position().level() > 0 )
            {
                if ( !( gTacticalStatus.uiFlags & SHOW_ALL_ROOFS ) )
                {
                    gTacticalStatus.uiFlags |= SHOW_ALL_ROOFS;
                    SetRenderFlags( RENDER_FLAG_FULL );
                }
            }

            LocateSoldier( pSoldier->identity().id(), FALSE );
        }
    }
}

//#pragma optimize("gpt",on)
  //  __forceinline
BOOLEAN HandleGotoNewGridNo( TacticalActor *pSoldier, BOOLEAN *pfKeepMoving, BOOLEAN fInitialMove, UINT16 usAnimState )
{
    INT16                           sAPCost;
    INT16                           sBPCost;
    INT32                          usNewGridNo, sMineGridNo;

    if (IsJa2TacticalCombatActive() && fInitialMove )
    {
        HandleLocateToGuyAsHeWalks( pSoldier );
    }

    // Default to TRUE
    (*pfKeepMoving ) = TRUE;

    // Check for good breath....
    // if ( pSoldier->vitals().breath() < OKBREATH && !fInitialMove )
    if ( pSoldier->vitals().breath() < OKBREATH )
    {
        // OK, first check for b== 0
        // If our currentd state is moving already....( this misses the first tile, so the user
        // Sees some change in their click, but just one tile
        if ( pSoldier->vitals().breath() == 0 )
        {
            // Collapse!
            pSoldier->collapseState().markBreathCollapse();
            pSoldier->schedule().cancelDoorContinuation();

            if ( fInitialMove )
            {
                UnSetUIBusy( pSoldier->identity().id() );
            }

            DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("HandleGotoNewGridNo() Failed: Out of Breath") );
            return( FALSE );
        }

        // OK, if we are collapsed now, check for OK breath instead...
        if ( pSoldier->collapseState().tactical() )
        {
            // Collapse!
            DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("HandleGotoNewGridNo() Failed: Has Collapsed") );
            pSoldier->collapseState().markBreathCollapse();
            pSoldier->schedule().cancelDoorContinuation();
            return( FALSE );
        }

    }

    usNewGridNo = NewGridNo( pSoldier->position().gridNo(), DirectionInc( (UINT8)pSoldier->pathing().path()[ pSoldier->pathing().pathIndex() ] ) );

    // OK, check if this is a fence cost....
    if ( gubWorldMovementCosts[ usNewGridNo ][ (UINT8)pSoldier->pathing().path()[ pSoldier->pathing().pathIndex() ] ][ pSoldier->position().level() ] == TRAVELCOST_FENCE )
    {
        // We have been told to jump fence....

        // Playback already contains the exact recorded traversal command.
        // This guard must precede both AP branches: the queued Replay command
        // owns either the jump or the local no-AP halt and will validate the
        // captured route before mutating it.
        if ( IsReplaySimulationCommandExecutionActive() ||
             HasPendingReplayPathTraversalCommand(
                 GetJa2TacticalEntityId( *pSoldier ) ) )
        {
            return( FALSE );
        }

        // Do we have APs?
        // CHRISL: Added penalty for jumping a fence while wearing a backpack
        // Do we have APs?
        // SANDRO - changed the static values to precise calculation here
/*		if ((UsingNewInventorySystem() == true) && pSoldier->inventory()[BPACKPOCKPOS].exists() == true
			//JMich.BackpackClimb
			&& ((gGameExternalOptions.sBackpackWeightToClimb == -1) || (INT16)pSoldier->inventory()[BPACKPOCKPOS].GetWeightOfObjectInStack() + Item[pSoldier->inventory()[BPACKPOCKPOS].usItem].sBackpackWeightModifier > gGameExternalOptions.sBackpackWeightToClimb)
			&& ((gGameExternalOptions.fUseGlobalBackpackSettings == TRUE) || (Item[pSoldier->inventory()[BPACKPOCKPOS].usItem].fAllowClimbing == FALSE)))

        {
            sAPCost = GetAPsToJumpFence( pSoldier, TRUE );
            sBPCost = GetBPsToJumpFence( pSoldier, TRUE );
        }
        else
        {
            sAPCost = GetAPsToJumpFence( pSoldier, FALSE );
            sBPCost = GetBPsToJumpFence( pSoldier, FALSE );
        }*/

		sAPCost = ActionPointCost( pSoldier, usNewGridNo, (INT8)pSoldier->pathing().path()[ pSoldier->pathing().pathIndex() ], usAnimState );
		sBPCost = TerrainBreathPoints( pSoldier, usNewGridNo, (INT8)pSoldier->pathing().path()[ pSoldier->pathing().pathIndex() ], usAnimState );

        if ( EnoughPoints( pSoldier, sAPCost, sBPCost, FALSE )  )
        {
            const SimulationCommandDispatchResult traversal =
                TryDispatchSystemPathTraverseObstacleCommandNow(
                    GetJa2TacticalEntityId( *pSoldier ), usAnimState );
            if ( !traversal.accepted() )
                (*pfKeepMoving ) = FALSE;

        }
        else
        {
            HaltGuyFromNewGridNoBecauseOfNoAPs( pSoldier );
            (*pfKeepMoving ) = FALSE;
        }

        return( FALSE );
    }
    else if ( InternalDoorTravelCost( pSoldier, usNewGridNo, gubWorldMovementCosts[ usNewGridNo ][ (UINT8)pSoldier->pathing().path()[ pSoldier->pathing().pathIndex() ] ][ pSoldier->position().level() ], (BOOLEAN) (pSoldier->roster().team() == gbPlayerNum), NULL, TRUE ) == TRAVELCOST_DOOR )
    {
        STRUCTURE * pStructure;
        INT8                bDirection;
        INT32               sDoorGridNo;

        // OK, if we are here, we have been told to get a pth through a door.
		const TacticalEntityId actor = GetJa2TacticalEntityId( *pSoldier );
        if ( HasPendingReplayWorldObjectInteractionCommand(
                actor, TacticalWorldObjectOrigin::PathTraversal ) )
		{
			(*pfKeepMoving ) = FALSE;
			return( FALSE );
		}

        // No need to check if for AI

        // No need to check for right key ( since the path checks for that? )

        // Just for now play the $&&% animation
        bDirection = (UINT8)pSoldier->pathing().path()[ pSoldier->pathing().pathIndex() ];

        // OK, based on the direction, get door gridno
        if ( bDirection == NORTH || bDirection == WEST )
        {
            sDoorGridNo = NewGridNo( pSoldier->position().gridNo(), DirectionInc( (UINT8)pSoldier->pathing().path()[ pSoldier->pathing().pathIndex() ] ) );
        }
        else if ( bDirection == SOUTH || bDirection == EAST )
        {
            sDoorGridNo = pSoldier->position().gridNo();
        }
        else
        {
#ifdef JA2TESTVERSION
            ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_BETAVERSION, L"ERROR: Invalid Direction to approach door. (Soldier loc: %d, dir: %d).", pSoldier->position().gridNo(), bDirection );
#endif
            DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("HandleGotoNewGridNo() Failed: Open door - invalid approach direction") );

            HaltGuyFromNewGridNoBecauseOfNoAPs( pSoldier );
            pSoldier->schedule().cancelDoorContinuation();
            (*pfKeepMoving ) = FALSE;
            return( FALSE );
        }

        // Get door
        pStructure = FindStructure( sDoorGridNo, STRUCTURE_ANYDOOR );

        if ( pStructure == NULL )
        {
#ifdef JA2TESTVERSION
            ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_BETAVERSION, L"ERROR: Told to open door that does not exist at %d.", sDoorGridNo );
#endif
            DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("HandleGotoNewGridNo() Failed: Door does not exist") );
            HaltGuyFromNewGridNoBecauseOfNoAPs( pSoldier );
            pSoldier->schedule().cancelDoorContinuation();
            (*pfKeepMoving ) = FALSE;
            return( FALSE );
        }

        const SimulationCommandDispatchResult interaction =
            TryDispatchSystemPathWorldObjectInteractionCommandNow(
                actor, sDoorGridNo, pStructure->usStructureID,
                static_cast<UINT8>( bDirection ) );
        if ( !interaction.accepted() )
        {
			HaltGuyFromNewGridNoBecauseOfNoAPs( pSoldier );
			pSoldier->schedule().cancelDoorContinuation();
        }
        (*pfKeepMoving ) = FALSE;
        return( FALSE );
    }


    // Dedicated co-op's exit walk (11.26b) is planned as stock's: JumpIntoAdjacentSector plans with
    // gfPlotPathToExitGrid, so the route ends on the exit tile, which no other route can. Stock's walk takes that
    // last step through its wait (waitAction 1): the blocked step waits, and HandleNextTileWaiting looks again with
    // gfPlotPathToExitGrid set, which lets the merc onto an exit tile a structure stands on, such as the palace's
    // stairs (P3), at the tile's terrain cost. The co-op walk has no such wait, so its last step is costed and
    // checked with the flag set, as stock's is after that wait. Without it the merc stopped next to the stairs.
    EXITGRID exitGrid;
    const bool fExitStep = DedicatedCoopProcessConfigured() && pSoldier->roster().team() == gbPlayerNum &&
        pSoldier->movement().waitAction() == 0 && usNewGridNo == pSoldier->pathing().finalDestinationGrid() &&
        GetExitGrid( usNewGridNo, &exitGrid );
    BOOLEAN fTileClear;
    {
        const TacticalActorRouteExecution::ExitGridPathScope exitStep( fExitStep || gfPlotPathToExitGrid );
        // Find out how much it takes to move here!
        sAPCost = ActionPointCost( pSoldier, usNewGridNo, (INT8)pSoldier->pathing().path()[ pSoldier->pathing().pathIndex() ], usAnimState );
        sBPCost = TerrainBreathPoints( pSoldier, usNewGridNo, (INT8)pSoldier->pathing().path()[ pSoldier->pathing().pathIndex() ], usAnimState );
        // SANDRO: add BP cost for weapon holding (additional for APBPConstants[BP_MOVEMENT_READY]), this one is specifically based on the weapon itself
        if ( gGameExternalOptions.ubEnergyCostForWeaponWeight )
            sBPCost += sAPCost * GetBPCostPer10APsForGunHolding( pSoldier ) / 10;

        // CHECK IF THIS TILE IS A GOOD ONE!
        fTileClear = HandleNextTile( pSoldier, (INT8)pSoldier->pathing().path()[ pSoldier->pathing().pathIndex() ], usNewGridNo, pSoldier->pathing().finalDestinationGrid() );
    }
    if ( !fTileClear )
    {
        DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String( "HandleGotoNewGridNo() Failed: Tile %d Was blocked", usNewGridNo ) );

        // ATE: If our own guy and an initial move.. display message
        //if ( fInitialMove && pSoldier->roster().team() == gbPlayerNum   )
        //{
        //  ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, TacticalStr[ NO_PATH_FOR_MERC ], pSoldier->GetName() );
        //}

        pSoldier->schedule().cancelDoorContinuation();
        // GO on to next guy!
        return( FALSE );
    }


    // just check the tile we're going to walk into
    if ( NearbyGroundSeemsWrong( pSoldier, usNewGridNo, FALSE, &sMineGridNo ) )
    {
        if ( pSoldier->status().flags() & SOLDIER_PC )
        {
            // NearbyGroundSeemsWrong returns true with gridno NOWHERE if
            // we find something by metal detector... we should definitely stop
            // but we won't place a locator or say anything

            // IF not in combat, stop them all
            if ( !( IsJa2TacticalCombatActive() ) )
            {
                TacticalActor *pSoldier2;
                SoldierID id = gTacticalStatus.Team[gbPlayerNum].bFirstID;

                // look for all mercs on the same team,
                for ( ; id < gTacticalStatus.Team[gbPlayerNum].bLastID; ++id )
                {
                    pSoldier2 =
                        GetJa2SoldierRepository().resolve(id.i);
                    if ( pSoldier2->roster().active() )
                    {
                        (void)TacticalActorRouteExecution::stopAt(*pSoldier2, pSoldier2->position().gridNo(), pSoldier2->position().direction());
                    }
                }
            }
            else
            {
                (void)TacticalActorRouteExecution::stopAt(*pSoldier, pSoldier->position().gridNo(), pSoldier->position().direction() );
            }

            (*pfKeepMoving) = FALSE;

            if (!TileIsOutOfBounds(sMineGridNo))
            {
                LocateGridNo( sMineGridNo );
                BeginMineSpottedDialogue( pSoldier, sMineGridNo );
            }
        }
        else
        {           
            if (!TileIsOutOfBounds(sMineGridNo))
            {
                (void)TacticalActorRouteExecution::stopAt(*pSoldier, pSoldier->position().gridNo(), pSoldier->position().direction() );
                (*pfKeepMoving) = FALSE;

                if (pSoldier->roster().side() != 0)
                {
                    gpWorldLevelData[ sMineGridNo ].uiFlags |= MAPELEMENT_ENEMY_MINE_PRESENT;
                }
                else
                {
                    gpWorldLevelData[ sMineGridNo ].uiFlags |= MAPELEMENT_PLAYER_MINE_PRESENT;
                }

                // better stop and reconsider what to do...
                SetNewSituation( pSoldier );
                ActionDone( pSoldier );
                // HEADROCK HAM 3.6: Militia can now place flags when they spot landmines.
                if (gGameExternalOptions.fMilitiaPlaceBlueFlags &&
                        pSoldier->roster().team() == MILITIA_TEAM)
                {
                    // This line causes the screen to focus on the gridno if it is not currently visible. 
                    // Is it desirable when militia spot mines? Probably not. Turned off for now.
                    //LocateGridNo( sMineGridNo );

                    // Flash gridno
                    ITEM_POOL *pItemPool = NULL;
                    GetItemPool( sMineGridNo, &pItemPool, 0 );
                    SetItemPoolLocator( pItemPool );
                    // Add flag
                    AddBlueFlag(sMineGridNo,1);
                }
            }
        }
    }


    // ATE: Check if we have sighted anyone, if so, don't do anything else...
    // IN other words, we have stopped from sighting...
    if ( pSoldier->movement().outOfActionPoints() && !fInitialMove )
    {
        DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("HandleGotoNewGridNo() Failed: No APs to finish move set") );
        pSoldier->schedule().cancelDoorContinuation();
        (*pfKeepMoving ) = FALSE;
    }
    else if ( pSoldier->pathing().pathIndex() == pSoldier->pathing().pathSize() && pSoldier->pathing().pathSize() == 0 )
    {
        DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("HandleGotoNewGridNo() Failed: No Path") );
        pSoldier->schedule().cancelDoorContinuation();
        (*pfKeepMoving ) = FALSE;
    }
    //else if ( gTacticalStatus.fEnemySightingOnTheirTurn )
    //{
    // Hault guy!
    // Pause this actor here if interrupt movement handling is restored.
    //  (*pfKeepMoving ) = FALSE;
    //}
    else if ( EnoughPoints( pSoldier, sAPCost, 0, FALSE )   )
    {
        BOOLEAN fDontContinue = FALSE;

		// silversurfer: Moved this further down. We will now check for gas at the starting point. 
		// Otherwise the soldier might just run out of the gas and take no damage when next tile has no gas.
		// This change was necessary because we don't apply gas damage directly anymore when a gas grenade is tossed.
//        if ( pSoldier->pathing().pathIndex() > 0 )
//        {
            // check for running into gas

            // note: this will have to use the minimum types of structures for tear/creature gas
            // since there isn't a way to retrieve the smoke effect structure
			// silversurfer: removed the randomness. Character is running through a gas cloud so make him suffer without a gas mask!
            if ( (gpWorldLevelData[ pSoldier->position().gridNo() ].ubExtFlags[pSoldier->position().level()] & ANY_SMOKE_EFFECT /* && PreRandom( 4 ) == 0*/ ) || gpWorldLevelData[ pSoldier->position().gridNo() ].ubExtFlags[pSoldier->position().level()] & MAPELEMENT_EXT_BURNABLEGAS )
            {
                EXPLOSIVETYPE *     pExplosive = NULL;
				BOOLEAN				fWearsGasMask = DoesSoldierWearGasMask( pSoldier );

                // WANNE: Only apply the following code for soldiers and not the ROBOT!!
                // TODO: Madd: This next section is pretty lame because it can't figure out which explosive was used to actually cause a gas effect
                // so for now, the first explosive to use a gas effect decides the health and breath damage for all of the gasses of that type
                // (this was hard coded before by the developers - i guess they figured they didn't need to look for the actual explosion item,
                // since they only had one of each gas item?!?)
                // anyway, it means that we can only have one set of health/breath damage values for each gas type, until someone has time
                // to dig into this further and actually make it find the original item that caused the gas
				//
				// silversurfer: Changed the way the HitByGasFlags are handled. The old way allowed to run through a gas cloud and be immune to gas
				// as long as you have been affected once. This is now handled by function DishOutGasDamage() that is used below.
                if ( !AM_A_ROBOT( pSoldier ) )
                {
                    if ( gpWorldLevelData[ pSoldier->position().gridNo() ].ubExtFlags[pSoldier->position().level()] & MAPELEMENT_EXT_SMOKE )
                    {
						if ( !fWearsGasMask ) //&& !(pSoldier->condition().gasHitFlags() & HIT_BY_SMOKEGAS) )//dnl ch40 200909
                        {
                            pExplosive = &( Explosive[ Item[ GetFirstExplosiveOfType(EXPLOSV_SMOKE) ].ubClassIndex ]);
                        }
                    }

                    //ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"Overhead pExplosive: %d", pExplosive->ubType );
                    if ( gpWorldLevelData[ pSoldier->position().gridNo() ].ubExtFlags[pSoldier->position().level()] & MAPELEMENT_EXT_TEARGAS )
                    {
						if ( !fWearsGasMask ) //&& !(pSoldier->condition().gasHitFlags() & HIT_BY_TEARGAS) )
                        {
                            pExplosive = &( Explosive[ Item[ GetFirstExplosiveOfType(EXPLOSV_TEARGAS) ].ubClassIndex ]);
                        }
                    }

                    //ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"Overhead pExplosive: %d", pExplosive->ubType );
                    if ( gpWorldLevelData[ pSoldier->position().gridNo() ].ubExtFlags[pSoldier->position().level()] & MAPELEMENT_EXT_MUSTARDGAS )
                    {
						if ( !fWearsGasMask ) //&& !(pSoldier->condition().gasHitFlags() & HIT_BY_MUSTARDGAS) )
                        {
                            pExplosive = &(Explosive[ Item[ GetFirstExplosiveOfType(EXPLOSV_MUSTGAS) ].ubClassIndex ]);
                        }
                    }

                    //ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"Overhead pExplosive: %d", pExplosive->ubType );
                    if ( gpWorldLevelData[ pSoldier->position().gridNo() ].ubExtFlags[pSoldier->position().level()] & MAPELEMENT_EXT_CREATUREGAS )
                    {
                        //if ( !(pSoldier->condition().gasHitFlags() & HIT_BY_CREATUREGAS) ) // gas mask doesn't help vs creaturegas
                        {
							pExplosive = &(Explosive[ Item[ GetFirstExplosiveOfType(EXPLOSV_CREATUREGAS) ].ubClassIndex ]);
                        }
                    }

                    //ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"Overhead pExplosive: %d", pExplosive->ubType );
                    if ( gpWorldLevelData[ pSoldier->position().gridNo() ].ubExtFlags[pSoldier->position().level()] & MAPELEMENT_EXT_BURNABLEGAS )
                    {
                        //if ( !(pSoldier->condition().gasHitFlags() & HIT_BY_BURNABLEGAS) )	// gas mask doesn't help vs fire damage
                        {
							pExplosive = &(Explosive[ Item[ GetFirstExplosiveOfType(EXPLOSV_BURNABLEGAS) ].ubClassIndex ]);
                        }
                    }

					if ( gpWorldLevelData[pSoldier->position().gridNo()].ubExtFlags[pSoldier->position().level()] & MAPELEMENT_EXT_DEBRIS_SMOKE )
					{
						//if ( !(pSoldier->condition().gasHitFlags() & HIT_BY_BURNABLEGAS) )	// gas mask doesn't help vs fire damage
						{
							pExplosive = &(Explosive[Item[GetFirstExplosiveOfType( EXPLOSV_SMOKE_DEBRIS )].ubClassIndex]);
						}
					}

					if ( gpWorldLevelData[pSoldier->position().gridNo()].ubExtFlags[pSoldier->position().level()] & MAPELEMENT_EXT_FIRERETARDANT_SMOKE )
					{
						{
							pExplosive = &( Explosive[Item[GetFirstExplosiveOfType( EXPLOSV_SMOKE_FIRERETARDANT )].ubClassIndex] );
						}
					}

                    //ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"Overhead pSoldier->condition().gasHitFlags(): %d", pSoldier->condition().gasHitFlags() );
                    //ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"Overhead pExplosive: %d", pExplosive->ubType );

					// silversurfer: Why this? Smoke on a tile makes us immune to other damage types? I don't think so...
                    //if ( !(gpWorldLevelData[ pSoldier->sGridNo ].ubExtFlags[pSoldier->position().level()] & MAPELEMENT_EXT_SMOKE ))
                    {
                        if ( pExplosive )
                        {
							// silversurfer: Don't stop the merc anymore. Let him run and suffer!
							// Stop the actor here if gas movement interruption is restored.
                            //fDontContinue = TRUE;
							INT16 iGasHealthDamage = GetModifiedExplosiveDamage( pExplosive->ubDamage, 0 ) + (INT16)PreRandom( GetModifiedExplosiveDamage( pExplosive->ubDamage, 0 ));
							INT16 iGasBreathDamage = ( 100 * ( GetModifiedExplosiveDamage( pExplosive->ubStunDamage, 1 ) + (INT16)PreRandom( ( GetModifiedExplosiveDamage( pExplosive->ubStunDamage, 1 ) / 2 ) ) ) );

                            DishOutGasDamage( pSoldier, pExplosive, TRUE, FALSE, iGasHealthDamage, iGasBreathDamage, NOBODY );
                        }
                    }
                }
            }

        if ( pSoldier->pathing().pathIndex() > 0 )
        {
            if ( !fDontContinue )
            {

                if ( (pSoldier->perception().isBlinded()) && (pSoldier->animationPlayback().state() == RUNNING) && (Random( 5 ) == 0) &&
                        OKFallDirection( pSoldier, (pSoldier->position().gridNo() + DirectionInc( pSoldier->position().direction() ) ), pSoldier->position().level(), pSoldier->position().direction(), pSoldier->animationPlayback().state() ) )
                {
                    // 20% chance of falling over!
                    TacticalActorBattleSounds::play(*pSoldier,  BATTLE_SOUND_CURSE1 );
                    ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, gzLateLocalizedString[ 37 ], pSoldier->GetName() );
					(void)TacticalActorRecovery::collapse(*pSoldier);
                    if (pSoldier->actionPoints().current() > 0)
                    {
                        pSoldier->actionPoints().current() -= (INT8) (Random( pSoldier->actionPoints().current() ) + 1);
                    }
                    return( FALSE );
                }
                else if ( ( GetDrunkLevel( pSoldier ) == DRUNK ) && (Random( 5 ) == 0) &&
                        OKFallDirection( pSoldier, (pSoldier->position().gridNo() + DirectionInc( pSoldier->position().direction() ) ), pSoldier->position().level(), pSoldier->position().direction(), pSoldier->animationPlayback().state() ) )
                {
                    // 20% chance of falling over!
                    TacticalActorBattleSounds::play(*pSoldier,  BATTLE_SOUND_CURSE1 );
                    ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, gzLateLocalizedString[ 37 ], pSoldier->GetName() );
					(void)TacticalActorRecovery::collapse(*pSoldier);
                    if (pSoldier->actionPoints().current() > 0)
                    {
                        pSoldier->actionPoints().current() -= (INT8) (Random( pSoldier->actionPoints().current() ) + 1);
                    }
                    return( FALSE );
                }
                else
                    // ATE; First check for profile
                    // Forgetful guy might forget his path
					if ( (pSoldier->roster().team() == gbPlayerNum) && DoesMercHaveDisability( pSoldier, FORGETFUL ) )
                    {
                        pSoldier->awareness().recordTileForMemory();

                        if ( pSoldier->pathing().pathIndex() > 2 && (Random( 100 ) == 0) && pSoldier->awareness().tilesSinceForget() > 200 )
                        {
                            pSoldier->awareness().resetForgetDistance();

                            TacticalCharacterDialogue( pSoldier, QUOTE_PERSONALITY_TRAIT );
                            (void)TacticalActorRouteExecution::stopAt(*pSoldier, pSoldier->position().gridNo(), pSoldier->position().direction() );
                            if (pSoldier->actionPoints().current() > 0)
                            {
                                pSoldier->actionPoints().current() -= (INT8) (Random( pSoldier->actionPoints().current() ) + 1);
                            }

                            fDontContinue = TRUE;

                            UnSetUIBusy( pSoldier->identity().id() );

							// Flugente: dynamic opinions
							if (gGameExternalOptions.fDynamicOpinions)
							{
								HandleDynamicOpinionChange(pSoldier, OPINIONEVENT_ANNOYINGDISABILITY, TRUE, TRUE);
							}
                        }
                    }

            }
        }

        if ( !fDontContinue )
        {
            // Don't apply the first deduction in points...
            if ( usAnimState == CRAWLING && pSoldier->animationActivity().turningFromProneMode() > TURNING_FROM_PRONE_ON )
            {
            }
            else
            {
                // Adjust AP/Breathing points to move               
                DeductPoints( pSoldier, sAPCost, sBPCost, MOVEMENT_INTERRUPT );

				// anv: deduct points from vehicle passengers to prevent time travel paradoxes... yeah yeah, you get the idea
				if ( IsJa2TacticalTurnBased() && pSoldier->status().flags() & SOLDIER_VEHICLE && gGameExternalOptions.ubAPSharedAmongPassengersAndVehicleMode )
				{
					INT32 iId = pSoldier->vehicleState().tacticalVehicleId();
					// Loop through passengers and update each guy's AP
					for( INT32 iCounter = 0; iCounter < gNewVehicle[ pVehicleList[ iId ].ubVehicleType ].iNewSeatingCapacities; iCounter++ )
					{
						TacticalActor *pPassenger =
							ResolveVehiclePassenger( iId, iCounter );
						if( pPassenger != NULL )
						{
							//INT16 sPassengerAPCost = pPassenger->actionPoints().initial() * sAPCost / max(1, pSoldier->actionPoints().initial()) * gGameExternalOptions.ubAPSharedAmongPassengersAndVehicleScale / 100;
							INT16 sPassengerAPCost = 0;
							switch( gGameExternalOptions.ubAPSharedAmongPassengersAndVehicleMode )
							{
								case 1:
									sPassengerAPCost = sAPCost;
									break;
								case 2:
									sPassengerAPCost = pPassenger->actionPoints().initial() * sAPCost / max(1, pSoldier->actionPoints().initial());
									break;
								case 3:
									INT16 sPassengerAPTreshold = pPassenger->actionPoints().initial() * ( pSoldier->actionPoints().current() - sAPCost ) / max(1, pSoldier->actionPoints().initial());
									sPassengerAPCost = pPassenger->actionPoints().initial() * sAPCost / max(1, pSoldier->actionPoints().initial()) ;
									if( pPassenger->actionPoints().current() - sPassengerAPCost > sPassengerAPTreshold )
										sPassengerAPCost = max( sPassengerAPCost, ( pPassenger->actionPoints().current() - sPassengerAPCost ) - sPassengerAPTreshold );
									else
										sPassengerAPCost = 0;
									break;
							}
							sPassengerAPCost = sPassengerAPCost * gGameExternalOptions.ubAPSharedAmongPassengersAndVehicleScale / 100;
							DeductPoints( pPassenger, sPassengerAPCost, 0, MOVEMENT_INTERRUPT );
						}
					}
				}
            }

            // OK, let's check for monsters....
            if (pSoldier->status().flags() & SOLDIER_MONSTER)
            {
                if ( !ValidCreatureTurn( pSoldier, ( INT8 ) ( pSoldier->pathing().path()[ pSoldier->pathing().pathIndex() ] ) ) )
                {
                    if ( !pSoldier->movement().reverse() )
                    {
                        pSoldier->movement().setReverse(true);

                        if ( pSoldier->identity().bodyType() == INFANT_MONSTER )
                        {
                            TacticalActorAnimationTransitions::changeState(*pSoldier,  WALK_BACKWARDS, 1, TRUE );
                        }
                        else
                        {
                            TacticalActorAnimationTransitions::changeState(*pSoldier,  MONSTER_WALK_BACKWARDS, 1, TRUE );
                        }
                    }
                }
                else
                {
                    pSoldier->movement().setReverse(false);
                }
            }

            // OK, let's check for monsters....
            if (pSoldier->identity().bodyType() == BLOODCAT )
            {
                if ( !ValidCreatureTurn( pSoldier, ( INT8 ) ( pSoldier->pathing().path()[ pSoldier->pathing().pathIndex() ] ) ) )
                {
                    if ( !pSoldier->movement().reverse() )
                    {
                        pSoldier->movement().setReverse(true);
                        TacticalActorAnimationTransitions::changeState(*pSoldier,  BLOODCAT_WALK_BACKWARDS, 1, TRUE );
                    }
                }
                else
                {
                    pSoldier->movement().setReverse(false);
                }
            }

			//shadooow: fix for charging AP for turning at the end of the movement
			pSoldier->animationActivity().turningCostWaived() = TRUE;
            // Change desired direction
            (void)TacticalActorOrientation::setMovementDestination(*pSoldier, (UINT8) pSoldier->pathing().path()[ pSoldier->pathing().pathIndex() ], fInitialMove, usAnimState );

            // CONTINUE
            // IT'S SAVE TO GO AGAIN, REFRESH flag
            (void)TacticalActorRouteExecution::setOutOfActionPoints(*pSoldier, false );
        }
    }
    else
    {
        // HALT GUY HERE
        DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("HandleGotoNewGridNo() Failed: No APs %d %d", sAPCost, pSoldier->actionPoints().current() ) );
        HaltGuyFromNewGridNoBecauseOfNoAPs( pSoldier );
        pSoldier->schedule().cancelDoorContinuation();
        (*pfKeepMoving ) = FALSE;
    }

    return( TRUE );
}

static void HandleMaryArrival( TacticalActor * pSoldier )
{
    INT32 sDist;

    if ( !pSoldier )
    {
        pSoldier = FindSoldierByProfileID( MARY, TRUE );
        if ( !pSoldier )
        {
            return;
        }
    }

    if ( CheckFact( FACT_JOHN_ALIVE, 0 ) )
    {
        return;
    }
    // new requirements: player close by

    // TODO.WANNE: Hardcoded grid number
    else if (PythSpacesAway( pSoldier->position().gridNo(), 8228 ) < 40)
    {       
        if ( !TileIsOutOfBounds(ClosestPC( pSoldier, &sDist )) && sDist > NPC_TALK_RADIUS * 2 )
        {
            // too far away
            return;
        }

        // Mary has arrived
        SetFactTrue( FACT_MARY_OR_JOHN_ARRIVED );

        (void)TacticalActorRouteExecution::stopAt(*pSoldier, pSoldier->position().gridNo(), pSoldier->position().direction() );

        TriggerNPCRecord( MARY, 13 );
    }

}

static void HandleJohnArrival( TacticalActor * pSoldier )
{
    TacticalActor * pSoldier2 = NULL;
    INT32 sDist;

    if ( !pSoldier )
    {
        pSoldier = FindSoldierByProfileID( JOHN, TRUE );
        if ( !pSoldier )
        {
            return;
        }
    }

    // TODO.WANNE: Hardcoded grid number
    if (PythSpacesAway( pSoldier->position().gridNo(), 8228 ) < 40)
    {       
        if (!TileIsOutOfBounds(ClosestPC( pSoldier, &sDist )) && sDist > NPC_TALK_RADIUS * 2 )
        {
            // too far away
            return;
        }

        if ( CheckFact( FACT_MARY_ALIVE, 0 ) )
        {
            pSoldier2 = FindSoldierByProfileID( MARY, FALSE );
            if ( pSoldier2 )
            {
                if ( PythSpacesAway( pSoldier->position().gridNo(), pSoldier2->position().gridNo() ) > 8 )
                {
                    // too far away!
                    return;
                }
            }
        }

        SetFactTrue( FACT_MARY_OR_JOHN_ARRIVED );

        (void)TacticalActorRouteExecution::stopAt(*pSoldier, pSoldier->position().gridNo(), pSoldier->position().direction() );

        // if Mary is alive/dead
        if ( pSoldier2 )
        {
            (void)TacticalActorRouteExecution::stopAt(*pSoldier2, pSoldier2->position().gridNo(), pSoldier2->position().direction() );
            TriggerNPCRecord( JOHN, 13 );
        }
        else
        {
            TriggerNPCRecord( JOHN, 12 );
        }
    }
}

extern void DisplayCover( BOOLEAN forceUpdate );

BOOLEAN HandleAtNewGridNo( TacticalActor *pSoldier, BOOLEAN *pfKeepMoving )
{
    INT32                               sMineGridNo;
    UINT8                            ubVolume;

    //uses Lua
    PROFILLUA_sSectorX = pSoldier->deployment().sectorX();
    PROFILLUA_sSectorY = pSoldier->deployment().sectorY();
    PROFILLUA_bSectorZ = pSoldier->deployment().sectorZ();
    PROFILLUA_Level = pSoldier->position().level();
    PROFILLUA_ubID = pSoldier->identity().id();
    PROFILLUA_sGridNo = pSoldier->position().gridNo();
    PROFILLUA_ubDirectiono = pSoldier->position().direction();
    PROFILLUA_bTeam = pSoldier->roster().team();

	// sevenfm: reached new spot, enabled dragging sound
	pSoldier->featureFlags().secondaryFlags() &= ~SOLDIER_DRAG_SOUND;

    // ATE; Handle bad guys, as they fade, to cancel it if
    // too long...
    // ONLY if fading IN!
    if ( pSoldier->renderState().fadeMode() == 1 )
    {
        if ( pSoldier->renderState().fadeOriginGrid() != pSoldier->position().gridNo() )
        {
            // Turn off
            pSoldier->renderState().finishFade();

            if ( pSoldier->position().level() > 0 && gpWorldLevelData[pSoldier->position().gridNo()].pRoofHead != NULL )
            {
                pSoldier->renderState().fadeLevel() = gpWorldLevelData[ pSoldier->position().gridNo() ].pRoofHead->ubShadeLevel;
            }
            else
            {
                pSoldier->renderState().fadeLevel() = gpWorldLevelData[ pSoldier->position().gridNo() ].pLandHead->ubShadeLevel;
            }

            // Set levelnode shade level....
            if ( pSoldier->renderBindings().levelNode() )
            {
                pSoldier->renderBindings().levelNode()->ubShadeLevel = pSoldier->renderState().fadeLevel();
            }
            pSoldier->awareness().markHidden();

        }
    }

    if (IsJa2TacticalCombatActive() )
    {
        HandleLocateToGuyAsHeWalks( pSoldier );
    }

    // Default to TRUE
    (*pfKeepMoving ) = TRUE;

    pSoldier->movementMetrics().recordTileMovement(
        pSoldier->animationPlayback().state() == RUNNING,
        (gTacticalStatus.uiFlags & REALTIME) || !(IsJa2TacticalCombatActive()),
        pSoldier->animationPlayback().state());

    // Update path if showing path in RT
    if ( gGameSettings.fOptions[ TOPTION_ALWAYS_SHOW_MOVEMENT_PATH ] )
    {
        if ( !(IsJa2TacticalCombatActive() ) )
        {
            gfPlotNewMovement   = TRUE;
        }
    }

	// sevenfm: additional check for auto fast forwarding
	UpdateFastForwardMode(pSoldier, AI_ACTION_NONE);

    // ATE: Put some stuff in here to not handle certain things if we are
    // trversing...
    if ( gubWaitingForAllMercsToExitCode == WAIT_FOR_MERCS_TO_WALKOFF_SCREEN || gubWaitingForAllMercsToExitCode == WAIT_FOR_MERCS_TO_WALK_TO_GRIDNO )
    {
		// sevenfm: update tree visibility
		UpdateTreeVisibility();

        return( TRUE );
    }

    // Check if they are out of breath
    if (TacticalActorRecovery::checkBreathCollapse(*pSoldier))
    {
		// sevenfm: update tree visibility
		UpdateTreeVisibility();

        (*pfKeepMoving ) = TRUE;
        return( FALSE );
    }

    // see if a mine gets set off...
    if (SetOffBombsInGridNo( pSoldier->identity().id(), pSoldier->position().gridNo(), FALSE, pSoldier->position().level() ) )
    {
		// sevenfm: update tree visibility
		UpdateTreeVisibility();

        (*pfKeepMoving) = FALSE;
        (void)TacticalActorRouteExecution::stopAt(*pSoldier, pSoldier->position().gridNo(), pSoldier->position().direction() );
        return( FALSE );
    }

	if (pSoldier->position().level() == 0 && pSoldier->pendingAction().action() != MERC_PICKUPITEM && (pSoldier->position().terrainType() == FLAT_FLOOR || pSoldier->position().terrainType() == PAVED_ROAD))
	{
		INT32 iMarblesIndex;
		if (MarblesExistAtLocation(pSoldier->position().gridNo(), 0, &iMarblesIndex))
		{
			// Slip on marbles!
			TacticalActorBattleSounds::play(*pSoldier, BATTLE_SOUND_CURSE1);
			if (pSoldier->roster().team() == gbPlayerNum)
			{
				ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, Message[STR_SLIPPED_MARBLES], pSoldier->identity().name());
			}
			RemoveItemFromPool(pSoldier->position().gridNo(), iMarblesIndex, 0);
			(void)TacticalActorRecovery::collapse(*pSoldier);
			if (pSoldier->actionPoints().current() > 0)
			{
				pSoldier->actionPoints().current() -= (INT8)(Random(pSoldier->actionPoints().current()) + 1);
			}
			return(FALSE);
		}
	}

    // Set "interrupt occurred" flag to false so that we will know whether *this
    // particular call* to HandleSight caused an interrupt
    gTacticalStatus.fInterruptOccurred = FALSE; 

    if ( !(gTacticalStatus.uiFlags & LOADING_SAVED_GAME ) )
    {
        ubVolume = MovementNoise( pSoldier );
        if (ubVolume > 0)
        {
            MakeNoise( pSoldier->identity().id(), pSoldier->position().gridNo(), pSoldier->position().level(), pSoldier->position().terrainType(), ubVolume, NOISE_MOVEMENT );
            if ( (pSoldier->status().flags() & SOLDIER_PC) && (pSoldier->movement().stealthMode()) )
            {
                PlayStealthySoldierFootstepSound( pSoldier );
            }
        }
    }

    // ATE: Make sure we don't make another interrupt...
    if ( !gTacticalStatus.fInterruptOccurred )
    {
        // Handle New sight
        HandleSight(pSoldier,SIGHT_LOOK | SIGHT_RADIO | SIGHT_INTERRUPT);
    }

	// sevenfm: update tree visibility
	UpdateTreeVisibility();

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // SANDRO - if pending interrupt flag was set for movement type of interupt, resolve it here
    if ( UsingImprovedInterruptSystem() )
    {
        if ( ResolvePendingInterrupt( pSoldier, MOVEMENT_INTERRUPT ) )
        {
            //AddTopMessage( COMPUTER_INTERRUPT_MESSAGE, Message[STR_INTERRUPT] );      
        }
    }
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // ATE: Check if we have sighted anyone, if so, don't do anything else...
    // IN other words, we have stopped from sighting...
    if (gTacticalStatus.fInterruptOccurred)
    {
        // Unset no APs value
        (void)TacticalActorRouteExecution::setOutOfActionPoints(*pSoldier, true );

        (*pfKeepMoving ) = FALSE;
        pSoldier->animationIntent().clearFacingAnimation();

        // ATE: Cancel only if our final destination
        if ( pSoldier->position().gridNo() == pSoldier->pathing().finalDestinationGrid() )
        {
            pSoldier->pendingAction().clearAction();
        }

        // this flag is set only to halt the currently moving guy; reset it now
        gTacticalStatus.fInterruptOccurred = FALSE;

        // ATE: Remove this if we were stopped....
        if ( gTacticalStatus.fEnemySightingOnTheirTurn )
        {
            if ( gTacticalStatus.ubEnemySightingOnTheirTurnEnemyID == pSoldier->identity().id() )
            {
                pSoldier->animationActivity().resume();
                gTacticalStatus.fEnemySightingOnTheirTurn = FALSE;
            }
        }
    }
    else if ( pSoldier->movement().outOfActionPoints() )
    {
        (*pfKeepMoving ) = FALSE;
    }
    else if ( pSoldier->pathing().pathIndex() == pSoldier->pathing().pathSize() && pSoldier->pathing().pathSize() == 0 )
    {
        (*pfKeepMoving ) = FALSE;
    }
    else if ( gTacticalStatus.fEnemySightingOnTheirTurn )
    {
        // Hault guy!
        (void)TacticalActorRouteExecution::setOutOfActionPoints(*pSoldier, true );
        (*pfKeepMoving ) = FALSE;
    }

    // OK, check for other stuff like mines...
    if (NearbyGroundSeemsWrong( pSoldier, pSoldier->position().gridNo(), TRUE, &sMineGridNo ))
    {
        if (pSoldier->status().flags() & SOLDIER_PC)
        {
            // NearbyGroundSeemsWrong returns true with gridno NOWHERE if
            // we find something by metal detector... we should definitely stop
            // but we won't place a locator or say anything

            // IF not in combat, stop them all
            if ( !( IsJa2TacticalCombatActive() ) )
            {
                TacticalActor *pSoldier2;
                SoldierID cnt2 = gTacticalStatus.Team[ gbPlayerNum ].bFirstID;

                // look for all mercs on the same team,
                for ( ; cnt2 < gTacticalStatus.Team[gbPlayerNum].bLastID; ++cnt2 )
                {
                    pSoldier2 =
                        GetJa2SoldierRepository().resolve(cnt2.i);
                    if ( pSoldier2->roster().active() )
                    {
                        (void)TacticalActorRouteExecution::stopAt(*pSoldier2, pSoldier2->position().gridNo(), pSoldier2->position().direction());
                    }
                }
            }
            else
            {
                (void)TacticalActorRouteExecution::stopAt(*pSoldier, pSoldier->position().gridNo(), pSoldier->position().direction() );
            }

            (*pfKeepMoving) = FALSE;

            if (!TileIsOutOfBounds(sMineGridNo))
            {
                LocateGridNo( sMineGridNo );
                BeginMineSpottedDialogue( pSoldier, sMineGridNo );
            }
        }
        else
        {           
            if (!TileIsOutOfBounds(sMineGridNo))
            {

                (void)TacticalActorRouteExecution::stopAt(*pSoldier, pSoldier->position().gridNo(), pSoldier->position().direction() );
                (*pfKeepMoving) = FALSE;

                gpWorldLevelData[ sMineGridNo ].uiFlags |= MAPELEMENT_ENEMY_MINE_PRESENT;

                // better stop and reconsider what to do...
                SetNewSituation( pSoldier );
                ActionDone( pSoldier );
            }
        }
    }

	// sevenfm: check all nearby enemy boxers for opportunity attack
	if (IS_MERC_BODY_TYPE(pSoldier) &&
		(pSoldier->status().flags() & SOLDIER_BOXER) &&
		gTacticalStatus.bBoxingState == BOXING &&
		pSoldier->aiBehavior().alertStatus() >= STATUS_RED)
	{
		UINT32 uiLoop;
		UINT8 ubChance;
		TacticalActor *pOpponent;
		UINT8 ubDirection;

		//loop through all the enemies
		for (uiLoop = 0; uiLoop < Ja2ActiveTacticalActorSlotCount(); ++uiLoop)
		{
			pOpponent = ResolveJa2ActiveTacticalActorSlot(uiLoop);

			if (!pOpponent ||
				SpacesAway(pSoldier->position().gridNo(), pOpponent->position().gridNo()) > 1 ||
				pOpponent->vitals().health() < OKLIFE ||
				!ValidOpponent(pSoldier, pOpponent) ||
				pOpponent->collapseState().tactical() ||
				pOpponent->collapseState().breathTriggered() ||
				!IS_MERC_BODY_TYPE(pOpponent) ||
				!(pOpponent->status().flags() & SOLDIER_BOXER) ||
				gAnimControl[pOpponent->animationPlayback().state()].ubEndHeight < ANIM_STAND ||
				pOpponent->position().level() != pSoldier->position().level() ||
				!SoldierToSoldierLineOfSightTest(pOpponent, pSoldier, TRUE, CALC_FROM_WANTED_DIR) ||
				pOpponent->actionPoints().current() <= 0 ||
				pOpponent->inventory()[HANDPOS].exists() && pOpponent->inventory()[SECONDHANDPOS].exists() && !(Item[pOpponent->inventory()[HANDPOS].usItem].usItemClass & (IC_BLADE | IC_THROWING_KNIFE | IC_PUNCH)))
			{
				continue;			// next merc
			}

			ubChance = EffectiveAgility(pSoldier, FALSE) * (100 + pSoldier->vitals().breath()) / 200;
			ubDirection = AIDirection(pOpponent->position().gridNo(), pSoldier->position().gridNo());
			if (pOpponent->position().direction() == ubDirection)
				ubChance = ubChance * 3 / 4;
			else if (pOpponent->position().direction() == gOneCDirection[ubDirection] || pOpponent->position().direction() == gOneCCDirection[ubDirection])
				ubChance = ubChance / 2;
			else if (pOpponent->position().direction() == gTwoCDirection[ubDirection] || pOpponent->position().direction() == gTwoCCDirection[ubDirection])
				ubChance = ubChance / 4;
			else
				ubChance = 0;

			if (!Chance(ubChance))
			{
				continue;
			}

			if (!(Item[pOpponent->inventory()[HANDPOS].usItem].usItemClass & (IC_BLADE | IC_THROWING_KNIFE | IC_PUNCH)) &&
				!pOpponent->inventory()[SECONDHANDPOS].exists())
			{
				UINT16 usOldHandItem = pOpponent->inventory()[HANDPOS].usItem;
				SwapHandItems(pOpponent);
				(void)TacticalActorRangedActions::refreshAfterHandItemChange(
					*pOpponent,
					usOldHandItem,
					pOpponent->inventory()[HANDPOS].usItem);
				HandleSight(pOpponent, SIGHT_LOOK);

				if (pOpponent->roster().team() == gbPlayerNum)
				{
					fCharacterInfoPanelDirty = TRUE;
					fInterfacePanelDirty = DIRTYLEVEL2;
				}
			}

			// stop soldier
			(*pfKeepMoving) = FALSE;
			(void)TacticalActorRouteExecution::stopAt(*pSoldier, pSoldier->position().gridNo(), pSoldier->position().direction());
			SetNewSituation(pSoldier);
			ActionDone(pSoldier);

			// prepare attack
			pOpponent->aiPlanning().aimTime() = 0;
			if (pOpponent->actionPoints().current() >= MinAPsToAttack(pOpponent, pSoldier->position().gridNo(), TRUE, 1, 0) && Chance(pOpponent->vitals().health()))
				pOpponent->aiPlanning().aimTime() = 1;

			pOpponent->attackSelection().shotLocation() = AIM_SHOT_RANDOM;
			if (gAnimControl[pSoldier->animationPlayback().state()].ubEndHeight > ANIM_PRONE)
			{
				if (Chance((6 + EffectiveDexterity(pOpponent, FALSE) / 10 + 5 * NUM_SKILL_TRAITS(pOpponent, MARTIAL_ARTS_NT)) * 100 / (100 + pSoldier->vitals().breath())))
					pOpponent->attackSelection().shotLocation() = AIM_SHOT_HEAD;
				else if (Chance(pSoldier->vitals().breath() * EffectiveWisdom(pOpponent) / (100 + EffectiveDexterity(pOpponent, FALSE))))
					pOpponent->attackSelection().shotLocation() = AIM_SHOT_LEGS;
				else
					pOpponent->attackSelection().shotLocation() = AIM_SHOT_TORSO;
			}

			HandleItem(pOpponent, pSoldier->position().gridNo(), pOpponent->position().level(), pOpponent->inventory()[HANDPOS].usItem, FALSE);
		}
	}

    HandleSystemNewAISituation( pSoldier, FALSE );

	// Flugente: tracker...
	if ( pSoldier->roster().inSector() && gusSelectedSoldier == pSoldier->identity().id() && !pSoldier->collapseState().tactical() )
	{
		DisplayCover( TRUE );
	}

#ifdef LUA_OVERHEAD
    LetLuaMyCustomHandleAtNewGridNo(0,pSoldier->identity().profile(), 0);
#else
    //----------------Lua------------------------


    if ( pSoldier->roster().team() == gbPlayerNum )
    {
        if ( pSoldier->employment().mercenaryType() == MERC_TYPE__EPC)
        {
            // are we there yet?
            if ( pSoldier->deployment().isInSector( 13, MAP_ROW_B, 0 ) )
            {
                switch( pSoldier->identity().profile() )
                {
                    case SKYRIDER:
                        if (PythSpacesAway( pSoldier->position().gridNo(), 8842 ) < 11)
                        {
                            // Skyrider has arrived!
                            (void)TacticalActorRouteExecution::stopAt(*pSoldier, pSoldier->position().gridNo(), pSoldier->position().direction() );
                            SetFactTrue( FACT_SKYRIDER_CLOSE_TO_CHOPPER );
                            TriggerNPCRecord( SKYRIDER, 15 );
                            SetUpHelicopterForPlayer( 13, MAP_ROW_B, gNewVehicle[ HELICOPTER ].NewPilot, HELICOPTER );
                        }
                        break;

                    case MARY:
                        HandleMaryArrival( pSoldier );
                        break;

                    case JOHN:
                        HandleJohnArrival( pSoldier );
                        break;
                }
            }
            else if ( pSoldier->identity().profile() == MARIA && pSoldier->deployment().isInSector( 6, MAP_ROW_C, 0 ) && CheckFact( FACT_MARIA_ESCORTED_AT_LEATHER_SHOP, MARIA ) == TRUE )
            {
                // check that Angel is there!
                if ( NPCInRoom( ANGEL, 2 ) ) // room 2 is leather shop
                {
                    //  UnRecruitEPC( MARIA );
                    TriggerNPCRecord( ANGEL, 12 );
                }
            }
            else if ( ( pSoldier->identity().profile() == JOEY ) && pSoldier->deployment().isInSector( 8, MAP_ROW_G, 0 ) )
            {
                // if Joey walks near Martha then trigger Martha record 7
                if ( CheckFact( FACT_JOEY_NEAR_MARTHA, 0 ) )
                {
                    (void)TacticalActorRouteExecution::stopAt(*pSoldier, pSoldier->position().gridNo(), pSoldier->position().direction() );
                    TriggerNPCRecord( JOEY, 9 );
                }
            }

        }
        // Drassen stuff for John & Mary
        else if ( gubQuest[ QUEST_ESCORT_TOURISTS ] == QUESTINPROGRESS && pSoldier->deployment().isInSector( 13, MAP_ROW_B, 0 ) )
        {
            if ( CheckFact( FACT_JOHN_ALIVE, 0 ) )
            {
                HandleJohnArrival( NULL );
            }
            else
            {
                HandleMaryArrival( NULL );
            }
        }

    }
    else if ( pSoldier->roster().team() == CIV_TEAM && TacticalActorConditions::isAssassin(*pSoldier) && pSoldier->aiBehavior().neutral() )
    {
        INT32 sDesiredMercDist;

        if (!TileIsOutOfBounds(ClosestPC( pSoldier, &sDesiredMercDist )))
        {
            if ( sDesiredMercDist <= NPC_TALK_RADIUS * 2 )
            {
                // stop
                CancelAIAction( pSoldier, TRUE );
                // aaaaaaaaaaaaaaaaaaaaatttaaaack!!!!
                AddToShouldBecomeHostileOrSayQuoteList( pSoldier->identity().id() );
                //MakeCivHostile(pSoldier);
                //TriggerNPCWithIHateYouQuote( pSoldier->identity().profile() );
            }
        }
    }

#endif

    return( TRUE );
}


void SelectNextAvailSoldier( TacticalActor *pSoldier )
{
    TacticalActor          *pTeamSoldier;
    BOOLEAN              fSoldierFound = FALSE;
    DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("SelectNextAvailSoldier"));

    // IF IT'S THE SELECTED GUY, MAKE ANOTHER SELECTED!
    SoldierID id = gTacticalStatus.Team[ pSoldier->roster().team() ].bFirstID;

    // look for all mercs on the same team,
    for ( ; id <= gTacticalStatus.Team[ pSoldier->roster().team() ].bLastID; ++id )
    {
        pTeamSoldier = GetJa2SoldierRepository().resolve(id.i);
        if ( OK_CONTROLLABLE_MERC( pTeamSoldier )   )
        {
            fSoldierFound = TRUE;
            break;
        }
    }

    if ( fSoldierFound )
    {
        DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("SelectNextAvailSoldier: selectsoldier"));
        SelectSoldier( id, FALSE, FALSE );
    }
    else
    {
        gusSelectedSoldier = NOBODY;
        // Change UI mode to reflact that we are selected
        guiPendingOverrideEvent = I_ON_TERRAIN;
    }

    DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("SelectNextAvailSoldier: done"));
}




void InternalSelectSoldier( SoldierID usSoldierID, BOOLEAN fAcknowledge, BOOLEAN fForceReselect, BOOLEAN fFromUI )
{
    TacticalActor *pSoldier, *pOldSoldier;

    // ARM: can't call SelectSoldier() in mapscreen, that will initialize interface panels!!!
    // ATE: Adjusted conditions a bit ( sometimes were not getting selected )
    if ( GetCurrentScreen() == LAPTOP_SCREEN || GetCurrentScreen() == MAP_SCREEN )
    {
        return;
    }

    if ( usSoldierID == NOBODY )
    {
        return;
    }

    //if we are in the shop keeper interface
    if( guiTacticalInterfaceFlags & INTERFACE_SHOPKEEP_INTERFACE )
    {
        //dont allow the player to change the selected merc
        return;
    }


    // Get guy
    pSoldier = GetJa2SoldierRepository().resolve(usSoldierID.i);
    if ( !pSoldier )
    {
        return;
    }

	if( ( pSoldier->status().flags() & SOLDIER_VEHICLE ) )
	{
		pSoldier = GetDriver( pSoldier->vehicleState().tacticalVehicleId() );
		if( pSoldier == NULL )
		{
			return;
		}
		else
		{
			usSoldierID = pSoldier->identity().id();
		}
	}

    // If we are dead, ignore
    if ( !OK_CONTROLLABLE_MERC( pSoldier) )
    {
        return;
    }

    // Don't do it if we don't have an interrupt
    if ( !OK_INTERRUPT_MERC( pSoldier ) )
    {
        // OK, we want to display message that we can't....
        if ( fFromUI )
        {
            ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, TacticalStr[ MERC_IS_UNAVAILABLE_STR ], pSoldier->GetName() );
        }
        return;
    }

    if ( pSoldier->identity().id() == gusSelectedSoldier )
    {
        if ( !fForceReselect )
        {
            return;
        }
    }

    // CANCEL FROM PLANNING MODE!
    if ( InUIPlanMode( ) )
    {
        EndUIPlan( );
    }

    // Unselect old selected guy
    if ( gusSelectedSoldier != NOBODY )
    {
        // Get guy
        pOldSoldier =
            GetJa2SoldierRepository().resolve(gusSelectedSoldier.i);
        pOldSoldier->uiPresentation().stopLocator();

        // DB This used to say pSoldier... I fixed it
        if ( pOldSoldier->position().level() == 0 )
        {
            //ConcealWalls((INT16)(pSoldier->position().worldX()/CELL_X_SIZE), (INT16)(pSoldier->position().worldY()/CELL_Y_SIZE), REVEAL_WALLS_RADIUS);
            //  ApplyTranslucencyToWalls((INT16)(pOldSoldier->position().worldX()/CELL_X_SIZE), (INT16)(pOldSoldier->position().worldY()/CELL_Y_SIZE));
            //LightHideTrees((INT16)(pOldSoldier->position().worldX()/CELL_X_SIZE), (INT16)(pOldSoldier->position().worldY()/CELL_Y_SIZE));
        }

        if(pOldSoldier->status().flags()&SOLDIER_GREEN_RAY)
        {
            LightHideRays((INT16)(pOldSoldier->position().worldX()/CELL_X_SIZE), (INT16)(pOldSoldier->position().worldY()/CELL_Y_SIZE));
            pOldSoldier->status().flags() &= (~SOLDIER_GREEN_RAY);
        }

        UpdateForContOverPortrait( pOldSoldier, FALSE );
    }

    gusSelectedSoldier = usSoldierID;

    // find which squad this guy is, then set selected squad to this guy
	if( pSoldier->assignment().current() == VEHICLE )
	{
		TacticalActor* pVehicle = GetSoldierStructureForVehicle( pSoldier->deployment().vehicleId() );

		if ( pVehicle )
			SetCurrentSquad( pVehicle->assignment().current(), FALSE );
		else
			SetCurrentSquad( pSoldier->assignment().current(), FALSE );
	}
	else
	{
		SetCurrentSquad( pSoldier->assignment().current(), FALSE );
	}

    if ( pSoldier->position().level() == 0 )
    {
        //RevealWalls((INT16)(pSoldier->position().worldX()/CELL_X_SIZE), (INT16)(pSoldier->position().worldY()/CELL_Y_SIZE), REVEAL_WALLS_RADIUS);
        //  CalcTranslucentWalls((INT16)(pSoldier->position().worldX()/CELL_X_SIZE), (INT16)(pSoldier->position().worldY()/CELL_Y_SIZE));
        //LightTranslucentTrees((INT16)(pSoldier->position().worldX()/CELL_X_SIZE), (INT16)(pSoldier->position().worldY()/CELL_Y_SIZE));
    }


    // Set interface to reflect new selection!
    SetCurrentTacticalPanelCurrentMerc( usSoldierID );

    // PLay ATTN SOUND
    if ( fAcknowledge )
    {
        if( !gGameSettings.fOptions[ TOPTION_MUTE_CONFIRMATIONS ] )
            TacticalActorBattleSounds::play(*pSoldier,  BATTLE_SOUND_ATTN1 );
    }

    // Change UI mode to reflact that we are selected
    // NOT if we are locked inthe UI
    if ( GetJa2TacticalCurrentTeam() == OUR_TEAM && gCurrentUIMode != LOCKUI_MODE && gCurrentUIMode != LOCKOURTURN_UI_MODE )
    {
        guiPendingOverrideEvent = M_ON_TERRAIN;
    }

    ChangeInterfaceLevel( pSoldier->position().level() );

    if( pSoldier->assignment().isAsleep() )
    {
        PutMercInAwakeState( pSoldier );
    }

    // possibly say personality quote
    if ( (pSoldier->roster().team() == gbPlayerNum) && (pSoldier->identity().profile() != NO_PROFILE && pSoldier->employment().mercenaryType() != MERC_TYPE__PLAYER_CHARACTER) && !pSoldier->dialogue().hasSaid(SOLDIER_QUOTE_SAID_PERSONALITY) )
    {
		if ( DoesMercHaveDisability( pSoldier, PSYCHO ) )
		{
			if ( Random( 50 ) == 0 )
			{
				TacticalCharacterDialogue( pSoldier, QUOTE_PERSONALITY_TRAIT );
				pSoldier->dialogue().markSaid(SOLDIER_QUOTE_SAID_PERSONALITY);

				// Flugente: dynamic opinions
				if (gGameExternalOptions.fDynamicOpinions)
				{
					HandleDynamicOpinionChange(pSoldier, OPINIONEVENT_ANNOYINGDISABILITY, TRUE, TRUE);
				}
			}
		}
    }

    UpdateForContOverPortrait( pSoldier, TRUE );

    // Remove any interactive tiles we could be over!
    BeginCurInteractiveTileCheck( INTILE_CHECK_SELECTIVE );

}

void SelectSoldier( SoldierID usSoldierID, BOOLEAN fAcknowledge, BOOLEAN fForceReselect )
{
    InternalSelectSoldier( usSoldierID, fAcknowledge, fForceReselect, FALSE );
}


BOOLEAN ResetAllAnimationCache( )
{
    UINT16 cnt;
    Ja2SoldierRepository& soldiers = GetJa2SoldierRepository();

    // Loop through all mercs and make go
    for ( cnt = 0; cnt < soldiers.capacity(); ++cnt )
    {
        TacticalActor& soldier = soldiers.record(cnt);
        soldier.animationCache().initialize( soldier.identity().id() );
    }

    return( TRUE );
}




void LocateSoldier( SoldierID usID, BOOLEAN fSetLocator)
{
    TacticalActor *pSoldier;
    INT16 sNewCenterWorldX, sNewCenterWorldY;

    //if (!bCenter && SoldierOnScreen(usID))
    //return;

    // Whoever listens sees for themselves whether this is in view.
    if ( gpBattleEventObserver != NULL )
    {
        if ( const TacticalActor *pLocated = GetJa2SoldierRepository().resolve(usID.i) )
        {
            gpBattleEventObserver->cameraToPerson( *pLocated, FALSE );
        }
    }

    // do we need to move the screen?
    //ATE: Force this baby to locate if told to
    if (!SoldierOnScreen(usID) || fSetLocator == 10 )
    {
        // Get pointer of soldier
        pSoldier = GetJa2SoldierRepository().resolve(usID.i);
        if ( !pSoldier )
        {
            return;
        }

        // Center on guy
        sNewCenterWorldX = (INT16)pSoldier->position().worldX();
        sNewCenterWorldY = (INT16)pSoldier->position().worldY();

        SetRenderCenter( sNewCenterWorldX, sNewCenterWorldY );

        // Plot new path!
        gfPlotNewMovement = TRUE;
    }


    // do we flash the name & health bars/health string above?
    if (fSetLocator)
    {
        if ( fSetLocator == SETLOCATOR || fSetLocator == 10 )
        {
            ShowRadioLocator(usID, SHOW_LOCATOR_NORMAL );
        }
        else
        {
            ShowRadioLocator(usID, SHOW_LOCATOR_FAST );
        }
    }
}


void InternalLocateGridNo( INT32 sGridNo, BOOLEAN fForce )
{
    INT16 sNewCenterWorldX, sNewCenterWorldY;

    if ( gpBattleEventObserver != NULL )
    {
        gpBattleEventObserver->cameraToPlace( sGridNo, FALSE );
    }

    ConvertGridNoToCenterCellXY( sGridNo, &sNewCenterWorldX, &sNewCenterWorldY );

    // FIRST CHECK IF WE ARE ON SCREEN
    if ( GridNoOnScreen( sGridNo ) && !fForce )
    {
        return;
    }

    SetRenderCenter( sNewCenterWorldX, sNewCenterWorldY );
}

void LocateGridNo( INT32 sGridNo )
{
    InternalLocateGridNo( sGridNo, FALSE );
}

void LocateMiss( const TacticalActor& shooter, INT32 sGridNo )
{
    // Whoever listens asks the setting of the one player whose merc it is.
    if ( gpBattleEventObserver != NULL )
    {
        gpBattleEventObserver->cameraToMiss( shooter, sGridNo );
    }
    else if ( gGameSettings.fOptions[ TOPTION_SHOW_MISSES ] )
    {
        LocateGridNo( sGridNo );
    }
}



void SlideTo(SoldierID usSoldierID, BOOLEAN fSetLocator)
{
    if ( usSoldierID == NOBODY )
    {
        return;
    }
    TacticalActor* soldier =
        GetJa2SoldierRepository().resolve(usSoldierID.i);
    if ( !soldier )
    {
        return;
    }

    if ( fSetLocator == SETANDREMOVEPREVIOUSLOCATOR )
    {
        for (INT32 cnt = 0; cnt < TOTAL_SOLDIERS; cnt++ )
        {
            TacticalActor* other =
                GetJa2SoldierRepository().resolve(cnt);
            if ( other->roster().active() && other->roster().inSector() )
            {
                // Remove all existing locators...
                other->uiPresentation().stopLocatorFlash();
            }
        }
    }

    // Locate even if on screen
    if (fSetLocator)
        ShowRadioLocator( usSoldierID, SHOW_LOCATOR_NORMAL );

    if ( gpBattleEventObserver != NULL )
    {
        gpBattleEventObserver->cameraToPerson( *soldier, TRUE );
    }

    // FIRST CHECK IF WE ARE ON SCREEN
    if ( GridNoOnScreen( soldier->position().gridNo() ) )
    {
        return;
    }

    // sGridNo here for DG compatibility
    gTacticalStatus.sSlideTarget = soldier->position().gridNo();

    // Plot new path!
    gfPlotNewMovement = TRUE;
}


void SlideToLocation( INT32 sDestGridNo )
{   
    if (TileIsOutOfBounds(sDestGridNo))
    {
        return;
    }

    if ( gpBattleEventObserver != NULL )
    {
        gpBattleEventObserver->cameraToPlace( sDestGridNo, TRUE );
    }

    // FIRST CHECK IF WE ARE ON SCREEN
    if ( GridNoOnScreen( sDestGridNo ) )
    {
        return;
    }

    // sGridNo here for DG compatibility
    gTacticalStatus.sSlideTarget = sDestGridNo;

    // Plot new path!
    gfPlotNewMovement = TRUE;
}


void RebuildAllSoldierShadeTables( )
{
    UINT32 cnt;
    Ja2SoldierRepository& soldiers = GetJa2SoldierRepository();

    // Loop through all mercs and make go
    for ( cnt = 0; cnt < soldiers.capacity(); ++cnt )
    {
        TacticalActor& soldier = soldiers.record(cnt);
        if ( soldier.roster().active() )
        {
            (void)TacticalActorAppearance::rebuildPalettes(soldier);
        }
    }

}

void HandlePlayerTeamMemberDeath( TacticalActor *pSoldier )
{
    SoldierID   cnt;
    SoldierID   iNewSelectedSoldier;
    TacticalActor *pTeamSoldier;
    BOOLEAN     fMissionFailed = TRUE;
    INT8        bBuddyIndex;

    VerifyPublicOpplistDueToDeath( pSoldier );

    TacticalActorMedicalServices::cancelReceiving(*pSoldier);


    // IF IT'S THE SELECTED GUY, MAKE ANOTHER SELECTED!
    cnt = gTacticalStatus.Team[ pSoldier->roster().team() ].bFirstID;

    // look for all mercs on the same team,
    for ( ; cnt <= gTacticalStatus.Team[ pSoldier->roster().team() ].bLastID; ++cnt )
    {
        pTeamSoldier = GetJa2SoldierRepository().resolve(cnt.i);
        if ( pTeamSoldier->vitals().health() >= OKLIFE && pTeamSoldier->roster().active() && pTeamSoldier->roster().inSector() )
        {
            iNewSelectedSoldier = cnt;
            fMissionFailed = FALSE;
            break;
        }
    }


    if ( !fMissionFailed )
    {
        if (gTacticalStatus.fAutoBandageMode)
        {
            if ( pSoldier->service().hasAutoBandagingMedic() )
            {
                TacticalActor* medic = GetJa2SoldierRepository().resolve(
                    pSoldier->service().autoBandagingMedic().i);
				DebugAI(AI_MSG_INFO, medic, String("CancelAIAction: stop autobandaging in HandlePlayerTeamMemberDeath"));
                CancelAIAction( medic, TRUE );
            }
        }

        // see if this was the friend of a living merc
        cnt = gTacticalStatus.Team[ pSoldier->roster().team() ].bFirstID;
        for ( ; cnt <= gTacticalStatus.Team[ pSoldier->roster().team() ].bLastID; ++cnt )
        {
            pTeamSoldier = GetJa2SoldierRepository().resolve(cnt.i);
            if ( pTeamSoldier->roster().active() && pTeamSoldier->roster().inSector() && pTeamSoldier->vitals().health() >= OKLIFE )
            {
                bBuddyIndex = WhichBuddy( pTeamSoldier->identity().profile(), pSoldier->identity().profile() );
                switch( bBuddyIndex )
                {
                    case 0:
                        // buddy #1 died!
                        TacticalCharacterDialogue( pTeamSoldier, QUOTE_BUDDY_1_KILLED );
                        break;
                    case 1:
                        // buddy #2 died!
                        TacticalCharacterDialogue( pTeamSoldier, QUOTE_BUDDY_2_KILLED );
                        break;
					case 2:
						// buddy #3 died!
						if( pTeamSoldier->employment().mercenaryType() == MERC_TYPE__AIM_MERC )
							TacticalCharacterDialogue( pTeamSoldier, QUOTE_AIM_BUDDY_3_KILLED );
						else
							TacticalCharacterDialogue( pTeamSoldier, QUOTE_NON_AIM_BUDDY_3_KILLED );
						break;
					case 3:
						// buddy #4 died!
						if( pTeamSoldier->employment().mercenaryType() == MERC_TYPE__AIM_MERC )
							TacticalCharacterDialogue( pTeamSoldier, QUOTE_AIM_BUDDY_4_KILLED );
						else
							TacticalCharacterDialogue( pTeamSoldier, QUOTE_NON_AIM_BUDDY_4_KILLED );
						break;
					case 4:
						// buddy #5 died!
						if( pTeamSoldier->employment().mercenaryType() == MERC_TYPE__AIM_MERC )
							TacticalCharacterDialogue( pTeamSoldier, QUOTE_AIM_BUDDY_5_KILLED );
						else
							TacticalCharacterDialogue( pTeamSoldier, QUOTE_NON_AIM_BUDDY_5_KILLED );
						break;
					case 5:
						// learn to like buddy died!
						TacticalCharacterDialogue( pTeamSoldier, QUOTE_LEARNED_TO_LIKE_MERC_KILLED );
						break;
					default:
						break;
				}
				// anv: handle Speck witnessing his employee death
				if( !GetGameContext().capabilities().isUnfinishedBusiness() &&
					pTeamSoldier->identity().profile() == SPECK_PLAYABLE &&
					pSoldier->employment().mercenaryType() == MERC_TYPE__MERC )
					HandleSpeckWitnessingEmployeeDeath( pSoldier );
            }
        }

        // handle stuff for Carmen if Slay is killed
        const GameCampaign campaign =
            GetGameContext().capabilities().campaign;
        if ( campaign == GameCampaign::Arulco &&
             CampaignProfileCode::matches(
                 campaign, CampaignProfileCode::Role::Slay,
                 pSoldier->identity().profile() ) )
        {
            pTeamSoldier = FindSoldierByProfileID( CARMEN, FALSE );
            if (pTeamSoldier && pTeamSoldier->aiBehavior().attitude() == ATTACKSLAYONLY && !TileIsOutOfBounds(ClosestPC( pTeamSoldier, NULL )) )
            {
                // Carmen now becomes friendly again
                TriggerNPCRecord( CARMEN, 29 );
            }
        }
        else if ( CampaignProfileCode::matches(
                      campaign, CampaignProfileCode::Role::Robot,
                      pSoldier->identity().profile() ) )
        {
            if (CheckFact( FACT_FIRST_ROBOT_DESTROYED, 0 ) == FALSE )
            {
                SetFactTrue( FACT_FIRST_ROBOT_DESTROYED );
                SetFactFalse( FACT_ROBOT_READY );
            }
            else
            {
                SetFactTrue( FACT_SECOND_ROBOT_DESTROYED );
            }
        }
    }
		
    //Make a call to handle the strategic things, such as Life Insurance, record it in history file etc.
    StrategicHandlePlayerTeamMercDeath( pSoldier );

    CheckForEndOfBattle( FALSE );


    if ( gusSelectedSoldier == pSoldier->identity().id() )
    {
        if ( !fMissionFailed )
        {
            SelectSoldier( iNewSelectedSoldier, FALSE, FALSE );
        }
        else
        {
            gusSelectedSoldier = NOBODY;
            // Change UI mode to reflact that we are selected
            guiPendingOverrideEvent = I_ON_TERRAIN;
        }

    }
}


void HandleNPCTeamMemberDeath( TacticalActor *pSoldierOld )
{
    TacticalActor *pKiller = NULL;
    TacticalActor *pAttacker = GetJa2SoldierRepository().resolve(
        pSoldierOld->combatResult().currentAttacker().i);
    pSoldierOld->status().flags() |= SOLDIER_DEAD;
    const INT8 bVisibility = pSoldierOld->awareness().visibility();

    VerifyPublicOpplistDueToDeath( pSoldierOld );

    if ( pSoldierOld->identity().profile() != NO_PROFILE )
    {
        // mark as dead!
        gMercProfiles[ pSoldierOld->identity().profile() ].bMercStatus = MERC_IS_DEAD;
        //
        gMercProfiles[ pSoldierOld->identity().profile() ].bLife               = 0;

		if ( !(pSoldierOld->status().flags() & SOLDIER_VEHICLE) && !ARMED_VEHICLE( pSoldierOld ) )
        {
            if ( pSoldierOld->combatResult().currentAttacker() != NOBODY )
            {
                pKiller = pAttacker;
            }
            if( pKiller && pKiller->roster().team() == OUR_TEAM )
            {
                AddHistoryToPlayersLog( HISTORY_MERC_KILLED_CHARACTER, pSoldierOld->identity().profile(), GetWorldTotalMin(), gWorldSectorX, gWorldSectorY );
            }
            else
            {
                AddHistoryToPlayersLog( HISTORY_NPC_KILLED, pSoldierOld->identity().profile(), GetWorldTotalMin(), gWorldSectorX, gWorldSectorY );
            }
        }
    }

    if (pSoldierOld->roster().team() == CIV_TEAM )
    {
        TacticalActor * pOther;
        // ATE: Added string to player
        if ( bVisibility != -1 && pSoldierOld->identity().profile() != NO_PROFILE )
        {
            ScreenMsg( FONT_RED, MSG_INTERFACE, pMercDeadString[ 0 ], pSoldierOld->GetName() );
        }

        if ( !GetGameContext().capabilities().isUnfinishedBusiness() )
        {
        switch( pSoldierOld->identity().profile() )
        {

            case BRENDA:
                SetFactTrue( FACT_BRENDA_DEAD );
                {
                    pOther = FindSoldierByProfileID( HANS, FALSE );
                    if (pOther && pOther->vitals().health() >= OKLIFE && pOther->aiBehavior().neutral() && (SpacesAway( pSoldierOld->position().gridNo(), pOther->position().gridNo() ) <= 12) )
                    {

                        TriggerNPCRecord( HANS, 10 );
                    }
                }
                break;
            case PABLO:
                AddFutureDayStrategicEvent( EVENT_SECOND_AIRPORT_ATTENDANT_ARRIVED, 480 + Random( 60 ), 0, 1 );
                break;
            case CampaignProfileCode::profile(
                GameCampaign::Arulco, CampaignProfileCode::Role::Robot):
                if (CheckFact( FACT_FIRST_ROBOT_DESTROYED, 0 ) == FALSE )
                {
                    SetFactTrue( FACT_FIRST_ROBOT_DESTROYED );
                }
                else
                {
                    SetFactTrue( FACT_SECOND_ROBOT_DESTROYED );
                }
                break;
            case DRUGGIST:
            case CampaignProfileCode::profile(
                GameCampaign::Arulco, CampaignProfileCode::Role::Slay):
            case ANNIE:
            case CHRIS:
            case TIFFANY:
            case T_REX:
                MakeRemainingTerroristsTougher();
                if ( pSoldierOld->identity().profile() == DRUGGIST )
                {
                    pOther = FindSoldierByProfileID( MANNY, 0 );
                    if (pOther && pOther->roster().active() && pOther->roster().inSector() && pOther->vitals().health() >= OKLIFE )
                    {
                        // try to make sure he isn't cowering etc
                        pOther->perception().noiseGrid() = NOWHERE;
                        pOther->aiBehavior().alertStatus() = STATUS_GREEN;
                        TriggerNPCRecord( MANNY, 10 );
                    }
                }
                break;
            case JIM:
            case JACK:
            case OLAF:
            case RAY:
            case OLGA:
            case TYRONE:
                MakeRemainingAssassinsTougher();
                break;

            case ELDIN:
                // the security guard...    Results in an extra loyalty penalty for Balime (in addition to civilian murder)

                /* Delayed loyalty effects elimininated.    Sep.12/98.  ARM
                // create the event value, for town BALIME
                uiLoyaltyValue = BuildLoyaltyEventValue( BALIME, LOYALTY_PENALTY_ELDIN_KILLED, FALSE );
                // post the event, 30 minute delay
                AddStrategicEvent( EVENT_TOWN_LOYALTY_UPDATE, GetWorldTotalMin() + 30, uiLoyaltyValue );
                 */
                DecrementTownLoyalty( BALIME, LOYALTY_PENALTY_ELDIN_KILLED );
                break;
            case JOEY:
                // check to see if Martha can see this
                pOther = FindSoldierByProfileID( MARTHA, FALSE );
                if ( pOther && (PythSpacesAway( pOther->position().gridNo(), pSoldierOld->position().gridNo() ) < 10 || SoldierToSoldierLineOfSightTest( pOther, pSoldierOld, TRUE ) != 0 ) )
                {
                    // Martha has a heart attack and croaks
                    TriggerNPCRecord( MARTHA, 17 );

                    /* Delayed loyalty effects elimininated.    Sep.12/98.  ARM
                    // create the event value, for town CAMBRIA
                    uiLoyaltyValue = BuildLoyaltyEventValue( CAMBRIA, LOYALTY_PENALTY_MARTHA_HEART_ATTACK, FALSE );
                    // post the event, 30 minute delay
                    AddStrategicEvent( EVENT_TOWN_LOYALTY_UPDATE, GetWorldTotalMin() + 30, uiLoyaltyValue );
                     */
                    DecrementTownLoyalty( CAMBRIA, LOYALTY_PENALTY_MARTHA_HEART_ATTACK );
                }
                else    // Martha doesn't see it.   She lives, but Joey is found a day or so later anyways
                {
                    /*
                    // create the event value, for town CAMBRIA
                    uiLoyaltyValue = BuildLoyaltyEventValue( CAMBRIA, LOYALTY_PENALTY_JOEY_KILLED, FALSE );
                    // post the event, 30 minute delay
                    AddStrategicEvent( EVENT_TOWN_LOYALTY_UPDATE, GetWorldTotalMin() + ( ( 12 + Random(13)) * 60 ), uiLoyaltyValue );
                     */
                    DecrementTownLoyalty( CAMBRIA, LOYALTY_PENALTY_JOEY_KILLED );
                }
                break;
            case DYNAMO:
                // check to see if dynamo quest is on
                if ( gubQuest[ QUEST_FREE_DYNAMO ] == QUESTINPROGRESS)
                {
                    // SANDRO - quest failed if Dynamo is killed
                    InternalEndQuest( QUEST_FREE_DYNAMO, pSoldierOld->deployment().sectorX(), pSoldierOld->deployment().sectorY(), FALSE );
                }
                break;
                // SANDRO - if we kill Carmen with Slay in our team, end the terrorists quest
            case CARMEN :
                // Carmen must have seen Slay, to finish the quest properly, he must know we betrayd him
                if ( pSoldierOld->aiBehavior().attitude() == ATTACKSLAYONLY )
                {
                    pOther = FindSoldierByProfileID(
                        CampaignProfileCode::profile(
                            GameCampaign::Arulco,
                            CampaignProfileCode::Role::Slay),
                        FALSE );
                    if (pOther && pOther->vitals().health() && pOther->roster().team() == gbPlayerNum &&
                            pSoldierOld->deployment().sectorX() == pOther->deployment().sectorX() && pSoldierOld->deployment().sectorY() == pOther->deployment().sectorY())
                    {
                        // Slay is in sector and alive, Carmen dead, end quest, award some exp
                        EndQuest( QUEST_KILL_TERRORISTS, pSoldierOld->deployment().sectorX(), pSoldierOld->deployment().sectorY() );
                    }
                }
                break;
            case KINGPIN:
                // check to see if Kingpin money quest is on
                if ( gubQuest[ QUEST_KINGPIN_MONEY ] == QUESTINPROGRESS)
                {
                    EndQuest( QUEST_KINGPIN_MONEY, pSoldierOld->deployment().sectorX(), pSoldierOld->deployment().sectorY() );
                    HandleNPCDoAction( KINGPIN, NPC_ACTION_GRANT_EXPERIENCE_3, 0 );
                }
                SetFactTrue( FACT_KINGPIN_DEAD );
                ExecuteStrategicAIAction( STRATEGIC_AI_ACTION_KINGPIN_DEAD, 0, 0 );
                break;
            case DOREEN:
                // Doreen's dead
                if ( CheckFact( FACT_DOREEN_HAD_CHANGE_OF_HEART, 0 ) )
                {
					// Flugente: if we want to remove the previous bonus, we have to take the town sentiment into account, which is accounted differently when decrementing or incrementing
					UINT32 loyaltychange = LOYALTY_BONUS_CHILDREN_FREED_DOREEN_SPARED;
					loyaltychange *= ( 5 * gubTownRebelSentiment[DRASSEN] ) * ( 5 * gubTownRebelSentiment[DRASSEN] );
					loyaltychange /= 100 * 100;

                    // tsk tsk, player killed her after getting her to reconsider, lose the bonus for sparing her
                    DecrementTownLoyalty( DRASSEN, loyaltychange );
                }
				
				// then get the points for freeing the kids though killing her
                IncrementTownLoyalty( DRASSEN, LOYALTY_BONUS_CHILDREN_FREED_DOREEN_KILLED );
                // set the fact true so we have a universal check for whether the kids can go
                SetFactTrue( FACT_DOREEN_HAD_CHANGE_OF_HEART );
                EndQuest( QUEST_FREE_CHILDREN, gWorldSectorX, gWorldSectorY );
                if ( CheckFact( FACT_KIDS_ARE_FREE , 0 ) == FALSE )
                {
                    HandleNPCDoAction( DOREEN, NPC_ACTION_FREE_KIDS, 0 );
                }
                break;

                // SANDRO - Check if queen bitch is dead 
            case QUEEN:
                // Muhahahahaaa, QUEST COMPLETED! Give us everything!! Exp, glory, fame!
                EndQuest( QUEST_KILL_DEIDRANNA, pSoldierOld->deployment().sectorX(), pSoldierOld->deployment().sectorY() );
                break;

			case SKYRIDER:
				//shadooow: disables helicopter use if skyrider dies
				fSkyRiderAvailable = FALSE;
				break;
        }
        }

		if ( GetGameContext().capabilities().isUnfinishedBusiness() )
		{
			if ( pSoldierOld->identity().profile() == MORRIS_UB )
			{
				SoldierID bSoldierID;
				TacticalActor* pOther = FindSoldierByProfileID( MORRIS_UB, FALSE );
				if ( pOther )
				{
					OBJECTTYPE	Object;
					CreateItem( MORRIS_INSTRUCTION_NOTE, 100, &Object );
					AutoPlaceObject( pOther, &Object, TRUE );
				}

				//Geta a random soldier ID
				bSoldierID = RandomSoldierIdFromNewMercsOnPlayerTeam();

				//if there is any
					if( bSoldierID != NOBODY )
					{
						//say the MORRIS dead quote
						TacticalCharacterDialogue(
                            GetJa2SoldierRepository().resolve(bSoldierID.i),
                            QUOTE_LEARNED_TO_HATE_ON_TEAM_WONT_RENEW );
					}
			}
		}
		// Are we looking at the queen?
		else if ( pSoldierOld->identity().profile() == QUEEN )
		{
				if ( pSoldierOld->combatResult().currentAttacker() != NOBODY )
				{
					pKiller = pAttacker;
			}

			BeginHandleDeidrannaDeath( pKiller, pSoldierOld->position().gridNo(), pSoldierOld->position().level() );
		}
        // crows/cows are on the civilian team, but none of the following applies to them
        if ( ( pSoldierOld->identity().bodyType() != CROW ) && ( pSoldierOld->identity().bodyType() != COW ) )
        {
            // If the civilian's killer is known
            if ( pSoldierOld->combatResult().currentAttacker() != NOBODY )
            {
                // handle death of civilian..and if it was intentional
                HandleMurderOfCivilian( pSoldierOld, pSoldierOld->targeting().intendedTarget() );
            }
        }

        // Flugente: if this was a prisoner of war, reduce their sector count by 1
        if ( pSoldierOld->featureFlags().primaryFlags() & SOLDIER_POW_PRISON )
			KillOnePrisoner( &SectorInfo[ SECTOR( gWorldSectorX, gWorldSectorY ) ] );

		// If this was a volunteer, then we definetly reduce our volunteer pool
		if ( pSoldierOld->roster().team() == CIV_TEAM && pSoldierOld->roster().civilianGroup() == VOLUNTEER_CIV_GROUP )
			AddVolunteers( -1 );

		// if this was a bounty hunter, and no other bounty hunters exist in this sector, we must have wiped out a bounty hunter group
		if ( pSoldierOld->roster().team() == CIV_TEAM && pSoldierOld->roster().civilianGroup() == BOUNTYHUNTER_CIV_GROUP )
		{
			if ( !IsCivFactionMemberAliveInSector( BOUNTYHUNTER_CIV_GROUP ) )
			{
				if ( SECTOR( pSoldierOld->deployment().sectorX(), pSoldierOld->deployment().sectorY() ) == GetFact( FACT_BOUNTYHUNTER_SECTOR_1 ) )
					SetFactTrue( FACT_BOUNTYHUNTER_KILLED_1 );
				
				if ( SECTOR( pSoldierOld->deployment().sectorX(), pSoldierOld->deployment().sectorY() ) == GetFact( FACT_BOUNTYHUNTER_SECTOR_2 ) )
					SetFactTrue( FACT_BOUNTYHUNTER_KILLED_2 );
			}
		}

		// if Angel an Maria are dead and the bounty hunter quest is still ongoing, then finish it
		if ( !GetGameContext().capabilities().isUnfinishedBusiness() &&
		     gubQuest[QUEST_KINGPIN_ANGEL_MARIA] == QUESTINPROGRESS )
		{
			if ( pSoldierOld->identity().profile() == ANGEL && gMercProfiles[MARIA].bMercStatus == MERC_IS_DEAD ||
					pSoldierOld->identity().profile() == MARIA && gMercProfiles[ANGEL].bMercStatus == MERC_IS_DEAD )
			{
				// send Email from kingpin with a delay
				AddStrategicEvent( EVENT_KINGPIN_BOUNTY_END_KILLEDTHEM, GetWorldTotalMin( ) + 60 * (1 + Random( 6 )), 0 );

				// remove 'other
				DeleteStrategicEvent( EVENT_KINGPIN_BOUNTY_END_TIME_PASSED, 0 );
			}
		}

    }
    else if ( pSoldierOld->roster().team() == MILITIA_TEAM )
    {
        INT8 bMilitiaRank;

        bMilitiaRank = SoldierClassToMilitiaRank( pSoldierOld->roster().soldierClass() );

        if (bMilitiaRank != -1)
        {
            BOOLEAN NeedReset = gfStrategicMilitiaChangesMade;
            // remove this militia from the strategic records
            StrategicRemoveMilitiaFromSector( gWorldSectorX, gWorldSectorY, bMilitiaRank, 1 );
            gfStrategicMilitiaChangesMade = NeedReset;
        }

        // If the militia's killer is known
        // silversurfer: did the player team kill the militia? If not, militia shouldn't become hostile towards the player.
        if ( pAttacker && pAttacker->roster().team() == OUR_TEAM )
        {
            // also treat this as murder - but player will never be blamed for militia death he didn't cause
            // HEADROCK HAM 3.6: Actually this function never runs for militia (see function for details)
            //HandleMurderOfCivilian( pSoldierOld, pSoldierOld->targeting().intendedTarget() );

            // HEADROCK HAM 3.6: INI setting can cause militia to turn ONLY of they are killed intentionally
            if (pSoldierOld->targeting().intendedTarget() // Must be intentional
                    && gGameExternalOptions.ubCanMilitiaBecomeHostile > 0 // INI setting
                    && pSoldierOld->roster().side() == gbPlayerNum // Must not be hostile by now
               )
            {
                MilitiaChangesSides(); // Militia turn on you.
            }
        }

        HandleGlobalLoyaltyEvent( GLOBAL_LOYALTY_NATIVE_KILLED, gWorldSectorX, gWorldSectorY, gbWorldSectorZ );
    }
    else    // enemies and creatures... should any of this stuff not be called if a creature dies?
    {

        if ( !GetGameContext().capabilities().isUnfinishedBusiness() &&
             pSoldierOld->identity().bodyType() == QUEENMONSTER )
        {
            TacticalActor *pKiller = NULL;

            if ( pSoldierOld->combatResult().currentAttacker() != NOBODY )
            {
                pKiller = pAttacker;

                BeginHandleQueenBitchDeath( pKiller, pSoldierOld->position().gridNo(), pSoldierOld->position().level() );
            }
        }
        if ( pSoldierOld->roster().team() == ENEMY_TEAM )
        {
            gTacticalStatus.ubArmyGuysKilled++;
            TrackEnemiesKilled( ENEMY_KILLED_IN_TACTICAL, pSoldierOld->roster().soldierClass() );
        }
        // If enemy guy was killed by the player, give morale boost to player's team!
        if (pAttacker && pAttacker->roster().team() == gbPlayerNum )
        {
            HandleMoraleEvent( pAttacker, MORALE_KILLED_ENEMY, gWorldSectorX, gWorldSectorY, gbWorldSectorZ );
        }

        HandleGlobalLoyaltyEvent( GLOBAL_LOYALTY_ENEMY_KILLED, gWorldSectorX, gWorldSectorY, gbWorldSectorZ );

        CheckForAlertWhenEnemyDies( pSoldierOld );

        if ( gTacticalStatus.ubTheChosenOne == pSoldierOld->identity().id() )
        {
            // reset the chosen one!
            gTacticalStatus.ubTheChosenOne = NOBODY;
        }
        if ( !GetGameContext().capabilities().isUnfinishedBusiness() &&
             pSoldierOld->identity().profile() == QUEEN )
        {
            HandleMoraleEvent( NULL, MORALE_DEIDRANNA_KILLED, gWorldSectorX, gWorldSectorY, gbWorldSectorZ  );
            MaximizeLoyaltyForDeidrannaKilled( );
        }
        else if ( !GetGameContext().capabilities().isUnfinishedBusiness() &&
                  pSoldierOld->identity().bodyType() == QUEENMONSTER )
        {
            HandleMoraleEvent( NULL, MORALE_MONSTER_QUEEN_KILLED, gWorldSectorX, gWorldSectorY, gbWorldSectorZ  );
            IncrementTownLoyaltyEverywhere( LOYALTY_BONUS_KILL_QUEEN_MONSTER );

            // Grant experience gain.....
            HandleNPCDoAction( 0, NPC_ACTION_GRANT_EXPERIENCE_5, 0 );

        }
    }

	// Flugente: backgrounds
	if ( TacticalActorModifiers::hasBackgroundFlag(*pSoldierOld, BACKGROUND_GLOBALOYALITYLOSSONDEATH ) )
	{
		DecrementTownLoyaltyEverywhere( 20000 );
	}

    // killing crows/cows is not worth any experience!
    if ( ( pSoldierOld->identity().bodyType() != CROW ) && ( pSoldierOld->identity().bodyType() != COW ) ) //&& pSoldierOld->combatResult().lastDamageReason() != TAKE_DAMAGE_BLOODLOSS ) // SANDRO - why not give exp for bleeding out?
    {
        SoldierID ubAssister = NOBODY;

        // if it was a kill by a player's merc
        if (pAttacker && pAttacker->roster().team() == gbPlayerNum )
        {
            // SANDRO - for special NPCs, you gain more experiences
            UINT16 usNumExpChances = ( 10 * pSoldierOld->statistics().experienceLevel() ); // basic value
            switch( pSoldierOld->identity().profile() )
            {
                case CARMEN:
                case QUEEN:
                case JOE:
                case ANNIE:
                case CHRIS:
                case KINGPIN:
                case TIFFANY:
                case T_REX:
                case DRUGGIST:
                case GENERAL:
                case JIM:
                case JACK:
                case OLAF:
                case RAY:
                case OLGA:
                case TYRONE:
                case MIKE:
                    usNumExpChances *= 2; // make it double for special guys
                    if( gGameExternalOptions.usSpecialNPCStronger > 0 ) // if set stronger, adjust the value
                    {
                        usNumExpChances += (usNumExpChances * gGameExternalOptions.usSpecialNPCStronger / 100);
                    }
                    break;
            }
            // EXPERIENCE CLASS GAIN:   Earned a kill
            StatChange( pAttacker, EXPERAMT, usNumExpChances, FALSE );
        }

        // JA2 Gold: if previous and current attackers are the same, the next-to-previous attacker gets the assist
        if (pSoldierOld->combatResult().previousAttacker() == pSoldierOld->combatResult().currentAttacker())
        {
            if (pSoldierOld->combatResult().earlierAttacker() != pSoldierOld->combatResult().currentAttacker() ) // SANDRO - carefully with this, if we are still one person don't do this
                ubAssister = pSoldierOld->combatResult().earlierAttacker();
        }
        else
        {
            ubAssister = pSoldierOld->combatResult().previousAttacker();
        }

        // if it was assisted by a player's merc
        TacticalActor* assister =
            GetJa2SoldierRepository().resolve(ubAssister.i);
        if (assister && assister->roster().team() == gbPlayerNum )
        {
            // EXPERIENCE CLASS GAIN:   Earned an assist
            StatChange( assister, EXPERAMT, (UINT16)( 5 * pSoldierOld->statistics().experienceLevel() ), FALSE );
        }
    }

    if (pAttacker && pAttacker->roster().team() == MILITIA_TEAM )
    {
		pAttacker->combatContribution().recordMilitiaAssist();
    }

    //if the NPC is a dealer, add the dealers items to the ground
	AddDeadArmsDealerItemsToWorld( pSoldierOld->identity().profile(), pSoldierOld->identity().id() );

    if ( GetGameContext().capabilities().isUnfinishedBusiness() )
    {
        HandleDeathInPowerGenSector( pSoldierOld );
        HandleWhenCertainPercentageOfEnemiesDie();
    }

    //The queen AI layer must process the event by subtracting forces, etc.
    ProcessQueenCmdImplicationsOfDeath( pSoldierOld );
    //if the person was Raul, and we are to say the blown up quotes
    if( GetGameContext().capabilities().isUnfinishedBusiness() &&
        pSoldierOld->identity().profile() == RAUL_UB &&
        IsJa25GeneralFlagSet( JA_GF__RAUL_BLOW_HIMSELF_UP ) )
    {
        SoldierID SoldierId1;
        SoldierID SoldierId2;

        //Get some random Soldier ID's of the valid mercs
        if( Get3RandomQualifiedMercs( &SoldierId1, &SoldierId2, NULL ) != 0 )
        {       
            //Say the "he blew himself up quote"
            TacticalCharacterDialogue(
                GetJa2SoldierRepository().resolve(SoldierId1.i),
                QUOTE_GREETING );

            //if there isnt a second soldier
            if( SoldierId2 == NOBODY )
            {
                SoldierId2 = SoldierId1;
            }

            //say the "darn he took the inventoruy with him"
            TacticalCharacterDialogue(
                GetJa2SoldierRepository().resolve(SoldierId2.i),
                QUOTE_SMALL_TALK );
        }
    }
    // OK, check for existence of any more badguys!
    CheckForEndOfBattle( FALSE );
}

SoldierID LastActiveTeamMember( UINT16 ubTeam )
{
    TacticalActor *pSoldier;
    SoldierID cnt = gTacticalStatus.Team[ ubTeam ].bLastID;

    // look for all mercs on the same team,
    for ( ; cnt >= gTacticalStatus.Team[ ubTeam ].bFirstID; --cnt)
    {
        pSoldier = GetJa2SoldierRepository().resolve(cnt.i);
        if ( pSoldier->roster().active() )
        {
            return( cnt );
        }
    }

    return( gTacticalStatus.Team[ ubTeam ].bLastID );
}

void CheckForPotentialAddToBattleIncrement( TacticalActor *pSoldier )
{
    //UINT16 iCounter2;
    // Check if we are a threat!
    if ( !pSoldier->aiBehavior().neutral() && (pSoldier->roster().side() != gbPlayerNum ) )
    {
        //if ( FindObjClass( pSoldier, IC_WEAPON ) != NO_SLOT )
        // We need to exclude cases where a kid is not neutral anymore, but is defenceless!
        if ( pSoldier->roster().team() == CIV_TEAM )
        {
            /*  // maybe increment num enemy attacked
                switch ( pSoldier->roster().civilianGroup() )
                {
                case REBEL_CIV_GROUP:
                case KINGPIN_CIV_GROUP:
                case HICKS_CIV_GROUP:
                if ( FindObjClass( pSoldier, IC_WEAPON ) != NO_SLOT )
                {
                gTacticalStatus.bNumFoughtInBattle[ pSoldier->roster().team() ]++;
                }
                break;
                default:
            // nope!
            break;
            }

            //New Group by Jazz
            for( iCounter2 = UNNAMED_CIV_GROUP_15; iCounter2 < NUM_CIV_GROUPS; iCounter2++ )
            {   
            if (pSoldier->roster().civilianGroup() == iCounter2)
            {
            if ( FindObjClass( pSoldier, IC_WEAPON ) != NO_SLOT )
            {
            gTacticalStatus.bNumFoughtInBattle[ pSoldier->roster().team() ]++;
            }

            }   
            }
             */

            //New Group by Jazz
            if ( FindObjClass( pSoldier, IC_WEAPON ) != NO_SLOT && pSoldier->roster().civilianGroup() >= REBEL_CIV_GROUP && pSoldier->roster().civilianGroup() < NUM_CIV_GROUPS )
            {   
                if ( zCivGroupName[pSoldier->roster().civilianGroup()].AddToBattle == TRUE )
                {
                    gTacticalStatus.bNumFoughtInBattle[ pSoldier->roster().team() ]++;
                }
            }
        }
        else
        {
            // Increment num enemy attacked
            gTacticalStatus.bNumFoughtInBattle[ pSoldier->roster().team() ]++;
        }
    }
}

// internal function for turning neutral to FALSE
void SetSoldierNonNeutral( TacticalActor * pSoldier )
{
    pSoldier->aiBehavior().neutral() = FALSE;

    if ( gTacticalStatus.bBoxingState == NOT_BOXING )
    {
        // Special code for strategic implications
        CalculateNonPersistantPBIInfo();
    }
}

// internal function for turning neutral to TRUE
void SetSoldierNeutral( TacticalActor * pSoldier )
{
    pSoldier->aiBehavior().neutral() = TRUE;

    if ( gTacticalStatus.bBoxingState == NOT_BOXING )
    {
        // Special code for strategic implications
        // search through civ team looking for non-neutral civilian!
        if ( !HostileCiviliansPresent() )
        {
            CalculateNonPersistantPBIInfo();
        }
    }
}
void MakeCivHostile(TacticalActor *pSoldier)
{
    if ( pSoldier->identity().bodyType() == COW )
    {
        return;
    }

	// default is hostile to player, allied to army
	INT8 bNewSide = 1;

    const GameCampaign campaign =
        GetGameContext().capabilities().campaign;
    if ( campaign == GameCampaign::Arulco &&
         ( CampaignProfileCode::matches(
               campaign, CampaignProfileCode::Role::Ira,
               pSoldier->identity().profile() ) ||
           CampaignProfileCode::matches(
               campaign, CampaignProfileCode::Role::Dimitri,
               pSoldier->identity().profile() ) ||
           CampaignProfileCode::matches(
               campaign, CampaignProfileCode::Role::Miguel,
               pSoldier->identity().profile() ) ||
           CampaignProfileCode::matches(
               campaign, CampaignProfileCode::Role::Carlos,
               pSoldier->identity().profile() ) ) )
    {
        bNewSide = 2;
    }
    else switch( pSoldier->identity().profile() )
    {
        case MADLAB:
        case DYNAMO:
        case SHANK:
            // rebels and rebel sympathizers become hostile to player and enemy
            bNewSide = 2;
            break;
        case MARIA:
        case ANGEL:
            if ( gubQuest[ QUEST_RESCUE_MARIA ] == QUESTINPROGRESS || gubQuest[ QUEST_RESCUE_MARIA ] == QUESTDONE )
            {
                bNewSide = 2;
            }
            break;
        default:
            switch( pSoldier->roster().civilianGroup() )
            {
                case REBEL_CIV_GROUP:
                    bNewSide = 2;
                    break;
                default:
                    break;
            }
            break;
    }

	// sevenfm: if side is set in CivGroupNames.xml, use it instead of default value
	if (pSoldier->roster().team() == CIV_TEAM &&
		pSoldier->roster().civilianGroup() != NON_CIV_GROUP &&
		zCivGroupName[pSoldier->roster().civilianGroup()].fCustomSide &&
		zCivGroupName[pSoldier->roster().civilianGroup()].bSide >= 0)
	{
		bNewSide = zCivGroupName[pSoldier->roster().civilianGroup()].bSide;
	}
	// Flugente: enemies are already hostile, let's assume we want to make them friendly instead
	else if ( pSoldier->roster().team() == ENEMY_TEAM )
	{
		bNewSide = 0;
	}

    if ( !pSoldier->aiBehavior().neutral() && bNewSide == pSoldier->roster().side() )
    {
        // already hostile!
        return;
    }

    if (pSoldier->identity().profile() == CONRAD || pSoldier->identity().profile() == GENERAL)
    {
        // change to enemy team
        SetSoldierNonNeutral( pSoldier );
        pSoldier->roster().side() = bNewSide;
        pSoldier = ChangeSoldierTeam( pSoldier, ENEMY_TEAM );
    }
    else
    {
        if ( pSoldier->roster().civilianGroup() == KINGPIN_CIV_GROUP )
        {
            // if Maria is in the sector and escorted, set fact that the escape has
            // been noticed
            if ( gubQuest[ QUEST_RESCUE_MARIA ] == QUESTINPROGRESS && gTacticalStatus.bBoxingState == NOT_BOXING )
            {
                TacticalActor * pMaria = FindSoldierByProfileID( MARIA, FALSE );
                if ( pMaria && pMaria->roster().active() && pMaria->roster().inSector() )
                {
                    SetFactTrue( FACT_MARIA_ESCAPE_NOTICED );
                }
            }
        }
        if (pSoldier->identity().profile() == BILLY)
        {
            // change orders
            pSoldier->aiBehavior().orders() = FARPATROL;
        }

		// Flugente: turncoats
		if ( pSoldier->roster().team() == ENEMY_TEAM )
		{
			// change to enemy team
			SetSoldierNonNeutral( pSoldier );
			pSoldier->roster().side() = bNewSide;

			// remember old class and switch to its equivalent
			UINT8 oldclass = pSoldier->roster().soldierClass();
			UINT16 sector = SECTOR( pSoldier->deployment().sectorX(), pSoldier->deployment().sectorY() );

			// extract militia profile from pSoldier, so that a fitting profile is ready to be taken during creation
			CreateNewIndividualMilitiaFromSoldier( pSoldier, MO_DEFECTOR );

			pSoldier = ChangeSoldierTeam( pSoldier, MILITIA_TEAM );

			// it doesn't make sense to force a militia reset when all changes are in the sector, so set this back to original value afterwards
			//BOOLEAN tmp = gfStrategicMilitiaChangesMade;
						
			//gfStrategicMilitiaChangesMade = tmp;
			
			if ( oldclass == SOLDIER_CLASS_ARMY )
			{
				pSoldier->roster().soldierClass() = SOLDIER_CLASS_REG_MILITIA;
			}
			else if ( oldclass == SOLDIER_CLASS_ELITE )
			{
				pSoldier->roster().soldierClass() = SOLDIER_CLASS_ELITE_MILITIA;
			}
			else
			{
				pSoldier->roster().soldierClass() = SOLDIER_CLASS_GREEN_MILITIA;
			}

			StrategicAddMilitiaToSector( pSoldier->deployment().sectorX(), pSoldier->deployment().sectorY(), pSoldier->roster().soldierClass() - 4, 1 );

			// rehandle sight for everybody
			TacticalActor*		pTeamSoldier;
            SoldierID iLoop = gTacticalStatus.Team[OUR_TEAM].bFirstID;
			for ( ; iLoop <= gTacticalStatus.Team[CIV_TEAM].bLastID; ++iLoop )
			{
	                pTeamSoldier =
                        GetJa2SoldierRepository().resolve(iLoop.i);
				if ( pTeamSoldier->roster().active() && pTeamSoldier->roster().inSector() && pTeamSoldier->vitals().health() > 0 )
				{
					RecalculateOppCntsDueToNoLongerNeutral( pTeamSoldier );
				}
			}
		}

		pSoldier->roster().side() = bNewSide;

        if ( pSoldier->aiBehavior().neutral() )
        {
            // HEADROCK HAM 3.6: INI Setting decides whether non-combat civs can become hostile
            if (gGameExternalOptions.fCanTrueCiviliansBecomeHostile || !IS_CIV_BODY_TYPE(pSoldier))
            {
                SetSoldierNonNeutral( pSoldier );
            }
            RecalculateOppCntsDueToNoLongerNeutral( pSoldier );
        }
    }

    // If we are already in combat...
    if ( ( IsJa2TacticalCombatActive() ) )
    {
        CheckForPotentialAddToBattleIncrement( pSoldier );
    }

    //uses Lua
    PROFILLUA2_ubProfile = pSoldier->identity().profile();
    PROFILLUA2_sSectorX = pSoldier->deployment().sectorX();
    PROFILLUA2_sSectorY = pSoldier->deployment().sectorY();
    PROFILLUA2_bSectorZ = pSoldier->deployment().sectorZ();
    PROFILLUA2_sGridNo = pSoldier->position().gridNo();

    //LetLuaMyCustomHandleAtNewGridNo(bNewSide,NULL, 1);    
}

UINT8 CivilianGroupMembersChangeSidesWithinProximity( TacticalActor * pAttacked )
{
    TacticalActor * pSoldier;
    TacticalActor * pAttacker = GetJa2SoldierRepository().resolve(
        pAttacked->combatResult().currentAttacker().i);
    UINT8 ubFirstProfile = NO_PROFILE;

    if ( pAttacked->roster().civilianGroup() == NON_CIV_GROUP )
    {
        return( pAttacked->identity().profile() );
    }

    SoldierID cnt = gTacticalStatus.Team[ CIV_TEAM ].bFirstID;
    for ( ; cnt <= gTacticalStatus.Team[ CIV_TEAM ].bLastID; ++cnt )
    {
        pSoldier = GetJa2SoldierRepository().resolve(cnt.i);
        if ( pSoldier->roster().active() && pSoldier->roster().inSector() && pSoldier->vitals().health() && pSoldier->aiBehavior().neutral() )
        {
            if ( pSoldier->roster().civilianGroup() == pAttacked->roster().civilianGroup() && pSoldier->identity().bodyType() != COW )
            {
                // if in LOS of this guy's attacker
                if ( (pAttacker && pSoldier->awareness().opponentKnowledge()[pAttacked->combatResult().currentAttacker().i] == SEEN_CURRENTLY)
                        || ( PythSpacesAway( pSoldier->position().gridNo(), pAttacked->position().gridNo() ) < TacticalActorVisibility::maximumDistance(*pAttacked, pSoldier->position().gridNo(), pSoldier->position().level()) )
                        || ( pAttacker && PythSpacesAway( pSoldier->position().gridNo(), pAttacker->position().gridNo() ) < TacticalActorVisibility::maximumDistance(*pAttacked, pAttacker->position().gridNo(), pAttacker->position().level()) ) )
                {
                    MakeCivHostile(pSoldier);
                    if ( pSoldier->awareness().opponentCount() > 0 )
                    {
                        AddToShouldBecomeHostileOrSayQuoteList( pSoldier->identity().id() );
                    }

                    if ( pSoldier->identity().profile() != NO_PROFILE && pSoldier->awareness().opponentCount() > 0 && ( ubFirstProfile == NO_PROFILE || Random( 2 ) ) )
                    {
                        ubFirstProfile = pSoldier->identity().profile();
                    }
                }

            }
        }
    }

    return( ubFirstProfile );
}

TacticalActor * CivilianGroupMemberChangesSides( TacticalActor * pAttacked )
{
    TacticalActor * pNew;
    TacticalActor * pNewAttacked = pAttacked;
    TacticalActor * pSoldier;
    UINT8 ubFirstProfile = NO_PROFILE;

    if ( pAttacked->roster().civilianGroup() == NON_CIV_GROUP )
    {
        // abort
        return( pNewAttacked );
    }

    // remove anyone (rebels) on our team and put them back in the civ team
    SoldierID cnt = gTacticalStatus.Team[ OUR_TEAM ].bFirstID;
    for ( ; cnt <= gTacticalStatus.Team[ OUR_TEAM ].bLastID; ++cnt )
    {
        pSoldier = GetJa2SoldierRepository().resolve(cnt.i);
        if (pSoldier->roster().active() && pSoldier->roster().inSector() && pSoldier->vitals().health())
        {
            if (pSoldier->roster().civilianGroup() == pAttacked->roster().civilianGroup())
            {
                // should become hostile
                if ( pSoldier->identity().profile() != NO_PROFILE && ( ubFirstProfile == NO_PROFILE || Random( 2 ) ) )
                {
                    ubFirstProfile = pSoldier->identity().profile();
                }

                pNew = ChangeSoldierTeam( pSoldier, CIV_TEAM );
                if ( pSoldier == pAttacked )
                {
                    pNewAttacked = pNew;
                }

            }
        }
    }

    // now change sides for anyone on the civ team within proximity
    if ( ubFirstProfile == NO_PROFILE )
    {
        // get first profile value
        ubFirstProfile = CivilianGroupMembersChangeSidesWithinProximity( pNewAttacked );
    }
    else
    {
        // just call
        CivilianGroupMembersChangeSidesWithinProximity( pNewAttacked );
    }

    /*
       if ( ubFirstProfile != NO_PROFILE )
       {
       TriggerFriendWithHostileQuote( ubFirstProfile );
       }
     */

    if ( gTacticalStatus.fCivGroupHostile[ pNewAttacked->roster().civilianGroup() ] == CIV_GROUP_NEUTRAL )
    {
        // if the civilian group turning hostile is the Rebels
        if (pAttacked->roster().civilianGroup() == REBEL_CIV_GROUP)
        {
            // we haven't already reduced the loyalty back when we first set the flag to BECOME hostile
            ReduceLoyaltyForRebelsBetrayed();
        }

        AddStrategicEvent( EVENT_MAKE_CIV_GROUP_HOSTILE_ON_NEXT_SECTOR_ENTRANCE, GetWorldTotalMin() + 300, pNewAttacked->roster().civilianGroup() );
        gTacticalStatus.fCivGroupHostile[ pNewAttacked->roster().civilianGroup() ] = CIV_GROUP_WILL_EVENTUALLY_BECOME_HOSTILE;
    }

    // HEADROCK HAM 3.6: If this sector has affiliated bloodcats, make them all hostile.
		UINT8 DiffLevel;
			if( gGameOptions.ubDifficultyLevel == DIF_LEVEL_EASY )
				DiffLevel = 1;
			else if( gGameOptions.ubDifficultyLevel == DIF_LEVEL_MEDIUM )
				DiffLevel = 2;
			else if( gGameOptions.ubDifficultyLevel == DIF_LEVEL_HARD )
				DiffLevel = 3;
			else if( gGameOptions.ubDifficultyLevel == DIF_LEVEL_INSANE )
				DiffLevel = 4;	
			else
				DiffLevel = 1;
    if ( gBloodcatPlacements[SECTOR(pNewAttacked->deployment().sectorX(),pNewAttacked->deployment().sectorY())][0].PlacementType == BLOODCAT_PLACEMENT_STATIC &&
            gBloodcatPlacements[SECTOR(pNewAttacked->deployment().sectorX(),pNewAttacked->deployment().sectorY())][ DiffLevel-1 ].ubFactionAffiliation == pNewAttacked->roster().civilianGroup() )
	/*
    if ( gBloodcatPlacements[SECTOR(pNewAttacked->deployment().sectorX(),pNewAttacked->deployment().sectorY())][0].PlacementType == BLOODCAT_PLACEMENT_STATIC &&
            gBloodcatPlacements[SECTOR(pNewAttacked->deployment().sectorX(),pNewAttacked->deployment().sectorY())][ gGameOptions.ubDifficultyLevel-1 ].ubFactionAffiliation == pNewAttacked->roster().civilianGroup() )
   */
	{
        MakeBloodcatsHostile();
    }

    return( pNewAttacked );
}

void CivilianGroupChangesSides( UINT8 ubCivilianGroup )
{
    // change civ group side due to external event (wall blowing up)
    TacticalActor *pSoldier;

    gTacticalStatus.fCivGroupHostile[ ubCivilianGroup ] = CIV_GROUP_HOSTILE;

    // now change sides for anyone on the civ team
    SoldierID cnt = gTacticalStatus.Team[ CIV_TEAM ].bFirstID;
    for ( ; cnt <= gTacticalStatus.Team[ CIV_TEAM ].bLastID; ++cnt )
    {
        pSoldier = GetJa2SoldierRepository().resolve(cnt.i);
        if (pSoldier->roster().active() && pSoldier->roster().inSector() && pSoldier->vitals().health() && pSoldier->aiBehavior().neutral())
        {
            if ( pSoldier->roster().civilianGroup() == ubCivilianGroup && pSoldier->identity().bodyType() != COW )
            {
                MakeCivHostile(pSoldier);
                if ( pSoldier->awareness().opponentCount() > 0 )
                {
                    AddToShouldBecomeHostileOrSayQuoteList( pSoldier->identity().id() );
                }
                /*
                   if ( (pSoldier->identity().profile() != NO_PROFILE) && (pSoldier->awareness().opponentCount() > 0) && ( ubFirstProfile == NO_PROFILE || Random( 2 ) ) )
                   {
                   ubFirstProfile = pSoldier->identity().profile();
                   }
                 */
            }
        }
    }

    /*
       if ( ubFirstProfile != NO_PROFILE )
       {
       TriggerFriendWithHostileQuote( ubFirstProfile );
       }
     */
}

static void HickCowAttacked( TacticalActor * pNastyGuy, TacticalActor * pTarget )
{
    TacticalActor *pSoldier;

    // now change sides for anyone on the civ team
    SoldierID cnt = gTacticalStatus.Team[ CIV_TEAM ].bFirstID;
    for ( ; cnt <= gTacticalStatus.Team[ CIV_TEAM ].bLastID; ++cnt )
    {
        pSoldier = GetJa2SoldierRepository().resolve(cnt.i);
        if ( pSoldier->roster().active() && pSoldier->roster().inSector() && pSoldier->vitals().health() && pSoldier->aiBehavior().neutral() && pSoldier->roster().civilianGroup() == HICKS_CIV_GROUP )
        {
            if ( SoldierToSoldierLineOfSightTest( pSoldier, pNastyGuy, TRUE ) )
            {
                CivilianGroupMemberChangesSides( pSoldier );
                break;
            }
        }
    }
}

void MilitiaChangesSides( )
{
    // make all the militia change sides
    TacticalActor *pSoldier;

    if ( GetTacticalTeamMenInSector( MILITIA_TEAM ) == 0 )
    {
        return;
    }

    // remove anyone (rebels) on our team and put them back in the civ team
    SoldierID cnt = gTacticalStatus.Team[ MILITIA_TEAM ].bFirstID;
    for ( ; cnt <= gTacticalStatus.Team[ MILITIA_TEAM ].bLastID; ++cnt )
    {
        pSoldier = GetJa2SoldierRepository().resolve(cnt.i);
        if (pSoldier->roster().active() && pSoldier->roster().inSector() && pSoldier->vitals().health())
        {
			if ( (gWorldSectorX == 0 && gWorldSectorY == 0) || !NumNonPlayerTeamMembersInSector( gWorldSectorX, gWorldSectorY, ENEMY_TEAM ) )
                MakeCivHostile(pSoldier);
            RecalculateOppCntsDueToNoLongerNeutral( pSoldier );
        }
    }
}

/*
   void MakePotentiallyHostileCivGroupsHostile( )
   {
   UINT8 ubLoop;

// loop through all civ groups that might become hostile and set them
// to hostile
for ( ubLoop = REBEL_CIV_GROUP; ubLoop < NUM_CIV_GROUPS; ubLoop++ )
{
if (gTacticalStatus.fCivGroupHostile[ ubLoop ] == CIV_GROUP_WILL_BECOME_HOSTILE)
{
gTacticalStatus.fCivGroupHostile[ ubLoop ] = CIV_GROUP_HOSTILE;
}
}
}
 */

UINT16 NumActiveAndConsciousTeamMembers( UINT8 ubTeam )
{
    TacticalActor *pSoldier;
    UINT16 ubCount = 0;
    SoldierID cnt = gTacticalStatus.Team[ ubTeam ].bFirstID;

    // look for all mercs on the same team,
    for ( ; cnt <= gTacticalStatus.Team[ ubTeam ].bLastID; ++cnt )
    {
        pSoldier = GetJa2SoldierRepository().resolve(cnt.i);
        if ( OK_CONTROLLABLE_MERC( pSoldier) )
        {
            ubCount++;
        }
    }

    return( ubCount );
}


SoldierID FindNextActiveAndAliveMerc( TacticalActor *pSoldier, BOOLEAN fGoodForLessOKLife, BOOLEAN fOnlyRegularMercs )
{
    TacticalActor *pTeamSoldier;
    SoldierID cnt = pSoldier->identity().id() + 1;
    SoldierID bLastTeamID = gTacticalStatus.Team[ pSoldier->roster().team() ].bLastID;

    // look for all mercs on the same team,
    for ( ; cnt <= bLastTeamID; ++cnt )
    {
        pTeamSoldier = GetJa2SoldierRepository().resolve(cnt.i);
        if ( fOnlyRegularMercs )
        {
            if ( pTeamSoldier->roster().active() && ( AM_AN_EPC( pTeamSoldier ) || AM_A_ROBOT( pTeamSoldier ) ) )
            {
                continue;
            }
        }

        if ( fGoodForLessOKLife )
        {
            if ( pTeamSoldier->vitals().health() > 0 && pTeamSoldier->roster().active() && pTeamSoldier->roster().inSector() && pTeamSoldier->roster().team() == gbPlayerNum && ( pTeamSoldier->assignment().current() < ON_DUTY || pTeamSoldier->assignment().current() == VEHICLE ) && OK_INTERRUPT_MERC( pTeamSoldier ) && pSoldier->assignment().current() == pTeamSoldier->assignment().current() )
            {
                return( cnt );
            }
        }
        else
        {
            if ( OK_CONTROLLABLE_MERC( pTeamSoldier) && OK_INTERRUPT_MERC( pTeamSoldier ) && pSoldier->assignment().current() == pTeamSoldier->assignment().current() )
            {
                return( cnt );
            }
        }
    }

    // none found,
    // Now loop back
    cnt = gTacticalStatus.Team[ pSoldier->roster().team() ].bFirstID;
    bLastTeamID = pSoldier->identity().id();

    for ( ; cnt <= bLastTeamID; ++cnt )
    {
        pTeamSoldier = GetJa2SoldierRepository().resolve(cnt.i);
        if ( fOnlyRegularMercs )
        {
            if ( pTeamSoldier->roster().active() && ( AM_AN_EPC( pTeamSoldier ) || AM_A_ROBOT( pTeamSoldier ) ) )
            {
                continue;
            }
        }

        if ( fGoodForLessOKLife )
        {
            if ( pTeamSoldier->vitals().health() > 0 && pTeamSoldier->roster().active() && pTeamSoldier->roster().inSector() && pTeamSoldier->roster().team() == gbPlayerNum && ( pTeamSoldier->assignment().current() < ON_DUTY || pTeamSoldier->assignment().current() == VEHICLE ) && OK_INTERRUPT_MERC( pTeamSoldier ) && pSoldier->assignment().current() == pTeamSoldier->assignment().current() )
            {
                return( cnt );
            }
        }
        else
        {
            if ( OK_CONTROLLABLE_MERC( pTeamSoldier) && OK_INTERRUPT_MERC( pTeamSoldier ) && pSoldier->assignment().current() == pTeamSoldier->assignment().current() )
            {
                return( cnt );
            }
        }
    }

    // IF we are here, keep as we always were!
    return( pSoldier->identity().id() );

}


TacticalActor *FindNextActiveSquad( TacticalActor *pSoldier )
{
    INT32 cnt, cnt2;
	
	// anv: soldier's "assignment" can be a vehicle, not a proper squad, causing out-of-range in second loop
	INT8 bMaxSquad = pSoldier->assignment().current();
	if( bMaxSquad >= NUMBER_OF_SQUADS )
	{
		bMaxSquad = NUMBER_OF_SQUADS - 1;
	}

    for( cnt = bMaxSquad + 1 ; cnt <    NUMBER_OF_SQUADS; cnt++ )
    {
        for( cnt2 =0; cnt2 < NUMBER_OF_SOLDIERS_PER_SQUAD; cnt2++ )
        {
            TacticalActor* squadMember =
                ResolveSquadMember( cnt, cnt2 );
            if ( squadMember != NULL &&
                squadMember->roster().inSector() &&
                OK_INTERRUPT_MERC( squadMember ) &&
                OK_CONTROLLABLE_MERC( squadMember ) )
            {
                return( squadMember );
            }
        }
    }

    // none found,
    // Now loop back
    for( cnt = 0; cnt <= bMaxSquad; cnt++ )
    {
        for( cnt2 =0; cnt2 < NUMBER_OF_SOLDIERS_PER_SQUAD; cnt2++ )
        {
            TacticalActor* squadMember =
                ResolveSquadMember( cnt, cnt2 );
            if ( squadMember != NULL &&
                squadMember->roster().inSector() &&
                OK_INTERRUPT_MERC( squadMember ) &&
                OK_CONTROLLABLE_MERC( squadMember ) )
            {
                return( squadMember );
            }
        }
    }

    // IF we are here, keep as we always were!
    return( pSoldier );

}


SoldierID FindPrevActiveAndAliveMerc( TacticalActor *pSoldier, BOOLEAN fGoodForLessOKLife, BOOLEAN fOnlyRegularMercs )
{
    SoldierID bLastTeamID = gTacticalStatus.Team[ pSoldier->roster().team() ].bFirstID;
    SoldierID cnt = pSoldier->identity().id() - 1;


    for ( ; cnt >= bLastTeamID; --cnt )
    {
        // Guard against ubID underflow. We'll start searching for previous merc from the lastID in that case
        if ( cnt >= NOBODY )
        {
            cnt = gTacticalStatus.Team[pSoldier->roster().team()].bLastID + 1;
            continue;
        }

        TacticalActor* pTeamSoldier =
            GetJa2SoldierRepository().resolve(cnt.i);
        if ( fOnlyRegularMercs )
        {
            if ( AM_AN_EPC( pTeamSoldier ) || AM_A_ROBOT( pTeamSoldier ) )
            {
                continue;
            }
        }

        if ( fGoodForLessOKLife )
        {
            // Check for bLife > 0
            if ( pTeamSoldier->vitals().health() > 0 && pTeamSoldier->roster().active() && pTeamSoldier->roster().inSector() && pTeamSoldier->roster().team() == gbPlayerNum && ( pTeamSoldier->assignment().current() < ON_DUTY || pTeamSoldier->assignment().current() == VEHICLE ) && OK_INTERRUPT_MERC( pTeamSoldier ) && pSoldier->assignment().current() == pTeamSoldier->assignment().current() )
            {
                return( cnt );
            }
        }
        else
        {
            if ( OK_CONTROLLABLE_MERC( pTeamSoldier ) && OK_INTERRUPT_MERC( pTeamSoldier ) && pSoldier->assignment().current() == pTeamSoldier->assignment().current() )
            {
                return( cnt );
            }
        }
    }


    // none found,
    // IF we are here, keep as we always were!
    return( pSoldier->identity().id() );

}

BOOLEAN CheckForPlayerTeamInMissionExit( )
{
    TacticalActor *pSoldier;
    UINT16 bGuysIn = 0;

    // End the turn of player charactors
    SoldierID cnt = gTacticalStatus.Team[ gbPlayerNum ].bFirstID;

    // look for all mercs on the same team,
    for ( ; cnt <= gTacticalStatus.Team[ gbPlayerNum ].bLastID; ++cnt )
    {
        pSoldier = GetJa2SoldierRepository().resolve(cnt.i);
        if ( pSoldier->roster().active() && pSoldier->vitals().health() >= OKLIFE )
        {
            if ( pSoldier->deployment().insideMissionExitNode() )
            {
                bGuysIn++;
            }
        }
    }

    if ( bGuysIn == 0 )
    {
        return( FALSE );
    }

    if ( NumActiveAndConsciousTeamMembers( gbPlayerNum ) == 0 )
    {
        return( FALSE );
    }

    if ( bGuysIn == NumActiveAndConsciousTeamMembers( gbPlayerNum ) )
    {
        return( TRUE );
    }

    return( FALSE );
}

void EndTacticalDemo( )
{
    gTacticalStatus.uiFlags &= (~DEMOMODE );
    gTacticalStatus.fGoingToEnterDemo = FALSE;
}

UINT32 EnterTacticalDemoMode()
{
    UINT8 ubNewScene = gubCurrentScene;
    UINT8   ubNumScenes = NUM_RANDOM_SCENES;

    gTacticalStatus.uiTimeOfLastInput = GetJA2Clock();

    // REMOVE ALL EVENTS!
    DequeAllGameEvents( FALSE );

    // Switch into realtime/demo
    gTacticalStatus.uiFlags |= ( REALTIME | DEMOMODE );
    SetJa2TacticalTurnBasedMode( false );
    gTacticalStatus.uiFlags &= (~NPC_TEAM_DEAD);
    gTacticalStatus.uiFlags &= (~PLAYER_TEAM_DEAD);

    // Force load of guys
    SetLoadOverrideParams( TRUE, FALSE, NULL );

    // Load random level
    // Dont't do first three levels
    if ( gTacticalStatus.fNOTDOLASTDEMO )
    {
        ubNumScenes--;
    }

    do
    {
        ubNewScene = START_DEMO_SCENE + (UINT8)Random( ubNumScenes );

    } while( ubNewScene == gubCurrentScene );

    gubCurrentScene = ubNewScene;

    // Set demo timer
    gTacticalStatus.uiTimeSinceDemoOn = GetJA2Clock();

    gfSGPInputReceived = FALSE;

    gTacticalStatus.fGoingToEnterDemo = FALSE;

    return( INIT_SCREEN );

}

CHAR8 *GetSceneFilename(    )
{
    return( gzLevelFilenames[ gubCurrentScene ] );
}

extern BOOLEAN InternalOkayToAddStructureToWorld( INT32 sBaseGridNo, INT8 bLevel, DB_STRUCTURE_REF * pDBStructureRef, INT16 sExclusionID, BOOLEAN fAddingForReal, SoldierID sSoldierID );

// NB if making changes don't forget to update NewOKDestinationAndDirection
BOOLEAN NewOKDestination( TacticalActor * pCurrSoldier, INT32 sGridNo, BOOLEAN fPeopleToo, INT8 bLevel )
{
    SoldierID bPerson;
    STRUCTURE *pStructure;
    INT16 sDesiredLevel;
    BOOLEAN fOKCheckStruct;

    // Allow civilians and NPCs with profile to go off screen, and also enemies if tactical retreat is enabled
    auto destinationOffscreen = !(GridNoOnVisibleWorldTile(sGridNo));
    auto hasProfile = pCurrSoldier->identity().profile() != NO_PROFILE;
    auto isCivilian = pCurrSoldier->roster().team() == CIV_TEAM;
    auto isEnemy = pCurrSoldier->roster().team() == ENEMY_TEAM;
    auto retreatAllowed = gGameExternalOptions.fAITacticalRetreat == true;

    if (destinationOffscreen && !(isCivilian || hasProfile || (isEnemy && retreatAllowed)))
    {
        return(FALSE);
    }

    if (fPeopleToo && ( bPerson = WhoIsThere2( sGridNo, bLevel ) ) != NOBODY )
    {
        // we could be multitiled... if the person there is us, and the gridno is not
        // our base gridno, skip past these checks
        if ( ! (bPerson == pCurrSoldier->identity().id() && sGridNo != pCurrSoldier->position().gridNo()) )
        {
            if ( pCurrSoldier->roster().team() == gbPlayerNum )
            {
                TacticalActor* person =
                    GetJa2SoldierRepository().resolve(bPerson.i);
                if ( ( person->awareness().visibility() >= 0) || ( gTacticalStatus.uiFlags & SHOW_ALL_MERCS ) )
                    return( FALSE );                 // if someone there it's NOT OK
            }
            else
            {
                return( FALSE );                 // if someone there it's NOT OK
            }
        }
    }

    // Check structure database
    if ( (pCurrSoldier->status().flags() & SOLDIER_MULTITILE) && !(gfEstimatePath) )
    {
        UINT16                                  usAnimSurface;
        STRUCTURE_FILE_REF *        pStructureFileRef;
        BOOLEAN                                 fOk;
        INT8                                        bLoop;
        UINT16                                  usStructureID = INVALID_STRUCTURE_ID;

        // this could be kinda slow...

        // Get animation surface...
        usAnimSurface = DetermineSoldierAnimationSurface( pCurrSoldier, pCurrSoldier->movement().mode() );
        // Get structure ref...
        pStructureFileRef = GetAnimationStructureRef( pCurrSoldier->identity().id(), usAnimSurface, pCurrSoldier->movement().mode() );

        // opposite directions should be mirrors, so only check 4
        if ( pStructureFileRef )
        {
            // if ANY direction is valid, consider moving here valid
            for (bLoop = 0; bLoop < NUM_WORLD_DIRECTIONS; ++bLoop)
            {
                // ATE: Only if we have a levelnode...
                if ( pCurrSoldier->renderBindings().levelNode() != NULL && pCurrSoldier->renderBindings().levelNode()->pStructureData != NULL )
                {
                    usStructureID = pCurrSoldier->renderBindings().levelNode()->pStructureData->usStructureID;
                }
                else
                {
                    usStructureID = INVALID_STRUCTURE_ID;
                }

				// anv: allow ramming as a mean of getting to destination
				if( _KeyDown( SHIFT ) && ( pCurrSoldier->status().flags() & SOLDIER_VEHICLE ) && pCurrSoldier->roster().team() == gbPlayerNum )
				{
					fOk = InternalOkayToAddStructureToWorld( sGridNo, bLevel, &(pStructureFileRef->pDBStructureRef[bLoop]), VEHICLE_IGNORE_OBSTACLES_STRUCTURE_ID, FALSE, pCurrSoldier->identity().id() );
				}
				else
				{
					fOk = InternalOkayToAddStructureToWorld( sGridNo, bLevel, &(pStructureFileRef->pDBStructureRef[bLoop]), usStructureID, FALSE, pCurrSoldier->identity().id() );
				}

                if (fOk)
                {
                    return( TRUE );
                }
            }
        }

        return( FALSE );
    }
    else
    {
        // quick test
        if ( gpWorldLevelData[ sGridNo ].pStructureHead != NULL )
        {
            // Something is here, check obstruction in future
            if ( bLevel == 0)
            {
                sDesiredLevel = STRUCTURE_ON_GROUND;
            }
            else
            {
                sDesiredLevel = STRUCTURE_ON_ROOF;
            }

            pStructure = FindStructure( sGridNo, STRUCTURE_BLOCKSMOVES );

            // ATE: If we are trying to get a path to an exit grid AND
            // we are a cave....still allow this..
            //if ( pStructure && gfPlotPathToExitGrid && pStructure->fFlags & STRUCTURE_CAVEWALL )
            if ( pStructure && gfPlotPathToExitGrid )
            {
                pStructure = NULL;
            }

            while (pStructure != NULL)
            {
                if (!(pStructure->fFlags & STRUCTURE_PASSABLE) )
                {
                    fOKCheckStruct = TRUE;

                    // Check if this is a multi-tile
                    if ( ( pStructure->fFlags & STRUCTURE_MOBILE ) && ( pCurrSoldier->status().flags() & SOLDIER_MULTITILE ) )
                    {
                        // Check IDs with soldier's ID
                        if ( pCurrSoldier->renderBindings().levelNode() != NULL && pCurrSoldier->renderBindings().levelNode()->pStructureData != NULL && pCurrSoldier->renderBindings().levelNode()->pStructureData->usStructureID == pStructure->usStructureID )
                        {
                            fOKCheckStruct = FALSE;
                        }
                    }

                    if ( fOKCheckStruct )
                    {
                        if (pStructure->sCubeOffset == sDesiredLevel)
                        {
                            return( FALSE );
                        }
                    }
                }

                pStructure = FindNextStructure( pStructure, STRUCTURE_BLOCKSMOVES );
            }
        }
    }

    return( TRUE );
}

// NB if making changes don't forget to update NewOKDestination
static INT16 NewOKDestinationAndDirection( TacticalActor * pCurrSoldier, INT32 sGridNo, INT8 bDirection, BOOLEAN fPeopleToo, INT8 bLevel )
{
    SoldierID bPerson;
    STRUCTURE *pStructure;
    INT16 sDesiredLevel;
    BOOLEAN fOKCheckStruct;

    if (fPeopleToo && ( bPerson = WhoIsThere2( sGridNo, bLevel ) ) != NOBODY )
    {
        // we could be multitiled... if the person there is us, and the gridno is not
        // our base gridno, skip past these checks
        if ( ! (bPerson == pCurrSoldier->identity().id() && sGridNo != pCurrSoldier->position().gridNo()) )
        {
            if ( pCurrSoldier->roster().team() == gbPlayerNum )
            {
                TacticalActor* person =
                    GetJa2SoldierRepository().resolve(bPerson.i);
                if ( ( person->awareness().visibility() >= 0) || ( gTacticalStatus.uiFlags & SHOW_ALL_MERCS ) )
                    return( FALSE );                 // if someone there it's NOT OK
            }
            else
            {
                return( FALSE );                 // if someone there it's NOT OK
            }
        }
    }

    // Check structure database
    if ( ( pCurrSoldier->status().flags() & SOLDIER_MULTITILE ) && !(gfEstimatePath) )
    {
        UINT16                                  usAnimSurface;
        STRUCTURE_FILE_REF *        pStructureFileRef;
        BOOLEAN                                 fOk;
        INT8                                        bLoop;
        UINT16                                  usStructureID = INVALID_STRUCTURE_ID;

        // this could be kinda slow...

        // Get animation surface...
        usAnimSurface = DetermineSoldierAnimationSurface( pCurrSoldier, pCurrSoldier->movement().mode() );
        // Get structure ref...
        pStructureFileRef = GetAnimationStructureRef( pCurrSoldier->identity().id(), usAnimSurface, pCurrSoldier->movement().mode() );

        if ( pStructureFileRef )
        {

            // use the specified direction for checks
            bLoop = bDirection;

            {
                // ATE: Only if we have a levelnode...
                if ( pCurrSoldier->renderBindings().levelNode() != NULL && pCurrSoldier->renderBindings().levelNode()->pStructureData != NULL )
                {
                    usStructureID = pCurrSoldier->renderBindings().levelNode()->pStructureData->usStructureID;
                }

                fOk = InternalOkayToAddStructureToWorld( sGridNo, pCurrSoldier->position().level(), &(pStructureFileRef->pDBStructureRef[ gOneCDirection[ bLoop ] ]), usStructureID, FALSE, pCurrSoldier->identity().id() );
                if (fOk)
                {
                    return( TRUE );
                }
            }

        }
        return( FALSE );
    }
    else
    {
        // quick test
        if ( gpWorldLevelData[ sGridNo ].pStructureHead != NULL )
        {
            // Something is here, check obstruction in future
            if ( bLevel == 0)
            {
                sDesiredLevel = STRUCTURE_ON_GROUND;
            }
            else
            {
                sDesiredLevel = STRUCTURE_ON_ROOF;
            }

            pStructure = FindStructure( sGridNo, STRUCTURE_BLOCKSMOVES );

            // ATE: If we are trying to get a path to an exit grid AND
            // we are a cave....still allow this..
            //if ( pStructure && gfPlotPathToExitGrid && pStructure->fFlags & STRUCTURE_CAVEWALL )
            if ( pStructure && gfPlotPathToExitGrid )
            {
                pStructure = NULL;
            }

            while (pStructure != NULL)
            {
                if (!(pStructure->fFlags & STRUCTURE_PASSABLE) )
                {
                    fOKCheckStruct = TRUE;

                    // Check if this is a multi-tile
                    if ( ( pStructure->fFlags & STRUCTURE_MOBILE ) && ( pCurrSoldier->status().flags() & SOLDIER_MULTITILE ) )
                    {
                        // Check IDs with soldier's ID
                        if ( pCurrSoldier->renderBindings().levelNode() != NULL && pCurrSoldier->renderBindings().levelNode()->pStructureData != NULL && pCurrSoldier->renderBindings().levelNode()->pStructureData->usStructureID == pStructure->usStructureID )
                        {
                            fOKCheckStruct = FALSE;
                        }
                    }

                    if ( fOKCheckStruct )
                    {
                        if (pStructure->sCubeOffset == sDesiredLevel)
                        {
                            return( FALSE );
                        }
                    }
                }

                pStructure = FindNextStructure( pStructure, STRUCTURE_BLOCKSMOVES );
            }
        }
    }
    return( TRUE );
}



//Kris:
BOOLEAN FlatRoofAboveGridNo( INT32 iMapIndex )
{
    LEVELNODE *pRoof;
    UINT32 uiTileType;
    pRoof = gpWorldLevelData[ iMapIndex ].pRoofHead;
    while( pRoof )
    {
        if( pRoof->usIndex != NO_TILE )
        {
            GetTileType( pRoof->usIndex, &uiTileType );
            if( uiTileType >= FIRSTROOF && uiTileType <= LASTROOF )
                return TRUE;
        }
        pRoof = pRoof->pNext;
    }
    return FALSE;
}


//Kris:
//ASSUMPTION:   This function assumes that we are checking on behalf of a single tiled merc.    This function
//                      should not be used for checking on behalf of multi-tiled "things".
//I wrote this function for editor use. I don't personally care about multi-tiled stuff.    All I want
//to know is whether or not I can put a merc here.  In most cases, I won't be dealing with multi-tiled
//mercs, and the rarity doesn't justify the needs.  I just wrote this to be quick and dirty, and I don't
//expect it to perform perfectly in all situations.
BOOLEAN IsLocationSittable( INT32 iMapIndex, BOOLEAN fOnRoof )
{
    STRUCTURE *pStructure;
    INT16 sDesiredLevel;

    if( WhoIsThere2( iMapIndex, 0 ) != NOBODY )
        return FALSE;

    //Locations on roofs without a roof is not possible, so
    //we convert the onroof intention to ground.
	// sevenfm: return FALSE if location on roof does not exist
	if (fOnRoof && !FlatRoofAboveGridNo(iMapIndex))
		return FALSE;
        //fOnRoof = FALSE;

    // Check structure database
    if( gpWorldLevelData[ iMapIndex ].pStructureHead )
    {
        // Something is here, check obstruction in future
        sDesiredLevel = fOnRoof ? STRUCTURE_ON_ROOF : STRUCTURE_ON_GROUND;
        pStructure = FindStructure( iMapIndex, STRUCTURE_BLOCKSMOVES );
        while( pStructure )
        {
            if( !(pStructure->fFlags & STRUCTURE_PASSABLE) && pStructure->sCubeOffset == sDesiredLevel )
                return FALSE;
            pStructure = FindNextStructure( pStructure, STRUCTURE_BLOCKSMOVES );
        }
    }
    return TRUE;
}


BOOLEAN IsLocationSittableExcludingPeople( INT32 iMapIndex, BOOLEAN fOnRoof )
{
    STRUCTURE *pStructure;
    INT16 sDesiredLevel;

    //Locations on roofs without a roof is not possible, so
    //we convert the onroof intention to ground.
	// sevenfm: return FALSE if location on roof does not exist
	if (fOnRoof && !FlatRoofAboveGridNo(iMapIndex))
		return FALSE;
        //fOnRoof = FALSE;

    // Check structure database
    if( gpWorldLevelData[ iMapIndex ].pStructureHead )
    {
        // Something is here, check obstruction in future
        sDesiredLevel = fOnRoof ? STRUCTURE_ON_ROOF : STRUCTURE_ON_GROUND;
        pStructure = FindStructure( iMapIndex, STRUCTURE_BLOCKSMOVES );
        while( pStructure )
        {
            if( !(pStructure->fFlags & STRUCTURE_PASSABLE) && pStructure->sCubeOffset == sDesiredLevel )
                return FALSE;
            pStructure = FindNextStructure( pStructure, STRUCTURE_BLOCKSMOVES );
        }
    }
    return TRUE;
}


BOOLEAN TeamMemberNear( INT8 bTeam, INT32 sGridNo, INT32 iRange )
{
	TacticalActor *pSoldier;

		for ( SoldierID bLoop = gTacticalStatus.Team[bTeam].bFirstID; bLoop <= gTacticalStatus.Team[bTeam].bLastID; ++bLoop )
		{
			pSoldier = GetJa2SoldierRepository().resolve(bLoop.i);
		if ( pSoldier->roster().active() && pSoldier->roster().inSector() && (pSoldier->vitals().health() >= OKLIFE) && !(pSoldier->status().flags() & SOLDIER_GASSED) )
		{
			if ( PythSpacesAway( pSoldier->position().gridNo(), sGridNo ) <= iRange )
			{
				return(TRUE);
			}
		}
	}

	return(FALSE);
}

INT32 FindAdjacentGridEx( TacticalActor *pSoldier, INT32 sGridNo, UINT8 *pubDirection, INT32 *psAdjustedGridNo, BOOLEAN fForceToPerson, BOOLEAN fDoor, bool allow_diagonal )
{
    // psAdjustedGridNo gets the original gridno or the new one if updated
    // It will ONLY be updated IF we were over a merc, ( it's updated to their gridno )
    // pubDirection gets the direction to the final gridno
    // fForceToPerson: forces the grid under consideration to be the one occupied by any target
    // in that location, because we could be passed a gridno based on the overlap of soldier's graphic
    // fDoor determines whether special door-handling code should be used (for interacting with doors)
	INT32		sGridNoProne = -1;
    INT32		sDistance=0;
    static const UINT8 sDirs[4] = { NORTH, EAST, SOUTH, WEST };
    INT32		sClosest = -1, sSpot;
    INT32		sCloseGridNo = NOWHERE;
    UINT32		uiMercFlags;
    SoldierID	usSoldierIndex;
    UINT8		ubDir;
    STRUCTURE	*pDoor;
    UINT8		ubWallOrientation;
    BOOLEAN		fCheckGivenGridNo = TRUE;
    UINT8		ubTestDirection;
    EXITGRID    	ExitGrid;

    // Set default direction
    if (pubDirection)
    {
        *pubDirection = pSoldier->position().direction();
    }

    // CHECK IF WE WANT TO FORCE GRIDNO TO PERSON
    if ( psAdjustedGridNo != NULL )
    {
        *psAdjustedGridNo = sGridNo;
    }

    // CHECK IF IT'S THE SAME ONE AS WE'RE ON, IF SO, RETURN THAT!
    if ( pSoldier->position().gridNo() == sGridNo && !FindStructure( sGridNo, ( STRUCTURE_SWITCH ) ) )
    {
        // OK, if we are looking for a door, it may be in the same tile as us, so find the direction we
        // have to face to get to the door, not just our initial direction...
        // If we are in the same tile as a switch, we can NEVER pull it....
        if( fDoor && pubDirection )
        {
            // This can only happen if a door was to the south to east of us!

            // Do south!
            //sSpot = NewGridNo( sGridNo, DirectionInc( SOUTH ) );

            // ATE: Added: Switch behave EXACTLY like doors
            pDoor = FindStructure( sGridNo, ( STRUCTURE_ANYDOOR ) );

            if ( pDoor != NULL )
            {
                // Get orinetation
                ubWallOrientation = pDoor->ubWallOrientation;

                if ( ubWallOrientation == OUTSIDE_TOP_LEFT || ubWallOrientation == INSIDE_TOP_LEFT )
                {
                    // To the south!
                    sSpot = NewGridNo( sGridNo, DirectionInc( SOUTH ) );
                    (*pubDirection) = (UINT8)GetDirectionFromGridNo( sSpot, pSoldier );
                }

                if ( ubWallOrientation == OUTSIDE_TOP_RIGHT || ubWallOrientation == INSIDE_TOP_RIGHT )
                {
                    // TO the east!
                    sSpot = NewGridNo( sGridNo, DirectionInc( EAST ) );
                    (*pubDirection) = (UINT8)GetDirectionFromGridNo( sSpot, pSoldier );
                }
            }
        }

        // Use soldier's direction
        return( sGridNo );
    }

    // Look for a door!
    if (fDoor)
    {
        pDoor = FindStructure( sGridNo, ( STRUCTURE_ANYDOOR | STRUCTURE_SWITCH ) );
    }
    else
    {
        pDoor = NULL;
    }

    if ( fForceToPerson )
    {
        if ( FindSoldier( sGridNo, &usSoldierIndex, &uiMercFlags, FIND_SOLDIER_GRIDNO ) )
        {
				TacticalActor *pTargetSoldier =
                    GetJa2SoldierRepository().resolve(usSoldierIndex.i);
            sGridNo = pTargetSoldier->position().gridNo();
			if (CREATURE_OR_BLOODCAT(pTargetSoldier) || gAnimControl[pTargetSoldier->animationPlayback().state()].ubEndHeight == ANIM_PRONE)
			{
				// prone; could be the base tile is inaccessible but the rest isn't...
				for (INT8 cnt = 0; cnt < NUM_WORLD_DIRECTIONS; cnt++)
				{					
					if (WhoIsThere2(sGridNo + DirectionInc(cnt), pTargetSoldier->position().level()) == usSoldierIndex)
					{
						sGridNoProne = sGridNo + DirectionInc(cnt);
						break;
					}
				}
			}
            if ( psAdjustedGridNo != NULL )
            {
                *psAdjustedGridNo = sGridNo;

                // Use direction to this guy!
                if (pubDirection)
                {
                    (*pubDirection) = (UINT8)GetDirectionFromGridNo( sGridNo, pSoldier );
                }
            }
        }
    }

    if ( NewOKDestination( pSoldier, sGridNo, TRUE, pSoldier->position().level() ) )   // no problem going there! nobody on it!
    {
        // OK, if we are looking to goto a switch, ignore this....
        if ( pDoor )
        {
            if ( pDoor->fFlags & STRUCTURE_SWITCH )
            {
                // Don't continuel
                fCheckGivenGridNo = FALSE;
            }
        }

        // If there is an exit grid....
        if ( GetExitGrid( sGridNo, &ExitGrid ) )
        {
            // Don't continuel
            fCheckGivenGridNo = FALSE;
        }

        if ( fCheckGivenGridNo )
        {
            sDistance = PlotPath( pSoldier, sGridNo,    NO_COPYROUTE, NO_PLOT, TEMPORARY, (INT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current() );

            if ( sDistance > 0 )
            {
                if (sDistance < sClosest || sClosest == -1)
                {
                    sClosest = sDistance;
                    sCloseGridNo = sGridNo;
                }
            }
        }
    }
	
    for (INT8 cnt = 0; cnt < (allow_diagonal ? NUM_WORLD_DIRECTIONS : 4); ++cnt)
    {
		ubTestDirection = (allow_diagonal ? cnt : sDirs[cnt]);
		// MOVE OUT TWO DIRECTIONS
        sSpot = NewGridNo( sGridNo, DirectionInc(ubTestDirection) );     

        // For switches, ALLOW them to walk through walls to reach it....
        if ( pDoor && pDoor->fFlags & STRUCTURE_SWITCH )
        {
            ubTestDirection = gOppositeDirection[ ubTestDirection ];
        }

        if( fDoor )
        {
            if ( gubWorldMovementCosts[ sSpot ][ ubTestDirection ][ pSoldier->position().level() ] >= TRAVELCOST_BLOCKED )
            {
                // obstacle or wall there!
                continue;
            }
        }
        else
        {
            // this function returns original MP cost if not a door cost
            if ( DoorTravelCost( pSoldier, sSpot, gubWorldMovementCosts[ sSpot ][ ubTestDirection ][ pSoldier->position().level() ], FALSE, NULL ) >= TRAVELCOST_BLOCKED )
            {
                // obstacle or wall there!
                continue;
            }
        }

        // Eliminate some directions if we are looking at doors!
        if ( pDoor != NULL )
        {
            // Get orinetation
            ubWallOrientation = pDoor->ubWallOrientation;

            // Refuse the south and north and west  directions if our orientation is top-right
            if ( ubWallOrientation == OUTSIDE_TOP_RIGHT || ubWallOrientation == INSIDE_TOP_RIGHT )
            {
                if ( sDirs[ cnt ] == NORTH || sDirs[ cnt ] == WEST || sDirs[ cnt ] == SOUTH )
                    continue;
            }

            // Refuse the north and west and east directions if our orientation is top-right
            if ( ubWallOrientation == OUTSIDE_TOP_LEFT || ubWallOrientation == INSIDE_TOP_LEFT )
            {
                if ( sDirs[ cnt ] == NORTH || sDirs[ cnt ] == WEST || sDirs[ cnt ] == EAST )
                    continue;
            }
        }

        // If this spot is our soldier's gridno use that!
        if ( sSpot == pSoldier->position().gridNo() )
        {
            // Use default diurection ) soldier's direction )

            // OK, at least get direction to face......
            // Defaults to soldier's facing dir unless we change it!
            // Use direction to the door!
            if (pubDirection)
                (*pubDirection) = (UINT8)GetDirectionFromGridNo( sGridNo, pSoldier );

            return( sSpot );
        }

        // don't store path, just measure it
        ubDir = (UINT8)GetDirectionToGridNoFromGridNo( sSpot, sGridNo );

        if ( ( NewOKDestinationAndDirection( pSoldier, sSpot, ubDir, TRUE, pSoldier->position().level() ) > 0 ) &&
                ( ( sDistance = PlotPath( pSoldier, sSpot,  NO_COPYROUTE, NO_PLOT, TEMPORARY, (INT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current() ) ) > 0 ) )
        {
			if (ubDir != gfPlotPathEndDirection) sDistance += 4;//shadooow: small hack to return adjacent GridNo with lowest AP cost
            if (sDistance < sClosest || sClosest == -1)
            {
                sClosest = sDistance;
                sCloseGridNo = sSpot;
            }
        }
    }
	if (sGridNoProne != -1)
	{
		for (INT8 cnt = 0; cnt < (allow_diagonal ? NUM_WORLD_DIRECTIONS : 4); ++cnt)
		{
			ubTestDirection = (allow_diagonal ? cnt : sDirs[cnt]);
			// MOVE OUT TWO DIRECTIONS
			sSpot = NewGridNo(sGridNoProne, DirectionInc(ubTestDirection));

			// For switches, ALLOW them to walk through walls to reach it....
			if (pDoor && pDoor->fFlags & STRUCTURE_SWITCH)
			{
				ubTestDirection = gOppositeDirection[ubTestDirection];
			}

			if (fDoor)
			{
				if (gubWorldMovementCosts[sSpot][ubTestDirection][pSoldier->position().level()] >= TRAVELCOST_BLOCKED)
				{
					// obstacle or wall there!
					continue;
				}
			}
			else
			{
				// this function returns original MP cost if not a door cost
				if (DoorTravelCost(pSoldier, sSpot, gubWorldMovementCosts[sSpot][ubTestDirection][pSoldier->position().level()], FALSE, NULL) >= TRAVELCOST_BLOCKED)
				{
					// obstacle or wall there!
					continue;
				}
			}

			// Eliminate some directions if we are looking at doors!
			if (pDoor != NULL)
			{
				// Get orinetation
				ubWallOrientation = pDoor->ubWallOrientation;

				// Refuse the south and north and west  directions if our orientation is top-right
				if (ubWallOrientation == OUTSIDE_TOP_RIGHT || ubWallOrientation == INSIDE_TOP_RIGHT)
				{
					if (sDirs[cnt] == NORTH || sDirs[cnt] == WEST || sDirs[cnt] == SOUTH)
						continue;
				}

				// Refuse the north and west and east directions if our orientation is top-right
				if (ubWallOrientation == OUTSIDE_TOP_LEFT || ubWallOrientation == INSIDE_TOP_LEFT)
				{
					if (sDirs[cnt] == NORTH || sDirs[cnt] == WEST || sDirs[cnt] == EAST)
						continue;
				}
			}

			// If this spot is our soldier's gridno use that!
			if (sSpot == pSoldier->position().gridNo())
			{
				// Use default diurection ) soldier's direction )

				// OK, at least get direction to face......
				// Defaults to soldier's facing dir unless we change it!
				// Use direction to the door!
				if (pubDirection)
					(*pubDirection) = (UINT8)GetDirectionFromGridNo(sGridNoProne, pSoldier);
				if (psAdjustedGridNo) *psAdjustedGridNo = sGridNoProne;
				return(sSpot);
			}

			// don't store path, just measure it
			ubDir = (UINT8)GetDirectionToGridNoFromGridNo(sSpot, sGridNoProne);

			if ((NewOKDestinationAndDirection(pSoldier, sSpot, ubDir, TRUE, pSoldier->position().level()) > 0) &&
				((sDistance = PlotPath(pSoldier, sSpot, NO_COPYROUTE, NO_PLOT, TEMPORARY, (INT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current())) > 0))
			{
				if (ubDir != gfPlotPathEndDirection) sDistance += 4;//shadooow: small hack to return adjacent GridNo with lowest AP cost
				if (sDistance < sClosest || sClosest == -1)
				{
					sClosest = sDistance;
					sCloseGridNo = sSpot;
					sGridNo = sGridNoProne;//this will ensure correct direction calculation
					if (psAdjustedGridNo) *psAdjustedGridNo = sGridNoProne;
				}
			}
		}
	}

	if (sClosest != -1 && !TileIsOutOfBounds(sCloseGridNo))
    {
        // Take last direction and use opposite!
        // This will be useful for ours and AI mercs

        // If our gridno is the same ( which can be if we are look at doors )
        if ( sGridNo == sCloseGridNo )
        {
            if (pubDirection)
            {
                // ATE: Only if we have a valid door!
                if ( pDoor )
                {
                    switch( pDoor->pDBStructureRef->pDBStructure->ubWallOrientation )
                    {
                        case OUTSIDE_TOP_LEFT:
                        case INSIDE_TOP_LEFT:

                            *pubDirection = SOUTH;
                            break;

                        case OUTSIDE_TOP_RIGHT:
                        case INSIDE_TOP_RIGHT:

                            *pubDirection = EAST;
                            break;
                    }
                }
            }
        }
        else
        {
            // Calculate direction if our gridno is different....
            ubDir = (UINT8)GetDirectionToGridNoFromGridNo( sCloseGridNo, sGridNo );
            if (pubDirection)
            {
                *pubDirection = ubDir;
            }
        }

        return( sCloseGridNo );
    }
    
	return( NOWHERE );
}


INT32 FindNextToAdjacentGridEx( TacticalActor *pSoldier, INT32 sGridNo, UINT8 *pubDirection, INT32 *psAdjustedGridNo, BOOLEAN fForceToPerson, BOOLEAN fDoor )
{
    // This function works in a similar way as FindAdjacentGridEx, but looks for a location 2 tiles away

    // psAdjustedGridNo gets the original gridno or the new one if updated
    // pubDirection gets the direction to the final gridno
    // fForceToPerson: forces the grid under consideration to be the one occupiedby any target
    // in that location, because we could be passed a gridno based on the overlap of soldier's graphic
    // fDoor determines whether special door-handling code should be used (for interacting with doors)
	INT32 sGridNoProne = -1;
    INT32 sDistance=0;
    static const UINT8 sDirs[4] = { NORTH, EAST, SOUTH, WEST };
    //INT32 cnt;
    INT32 sClosest = -1, sSpot, sSpot2;
    INT32 sCloseGridNo = NOWHERE;
    UINT32 uiMercFlags;
    SoldierID usSoldierIndex;
    UINT8 ubDir;
    STRUCTURE *pDoor;
    UINT8 ubWallOrientation;
    BOOLEAN fCheckGivenGridNo = TRUE;
    UINT8 ubTestDirection;
    SoldierID ubWhoIsThere;

    // CHECK IF WE WANT TO FORCE GRIDNO TO PERSON
    if ( psAdjustedGridNo != NULL )
    {
        *psAdjustedGridNo = sGridNo;
    }

    // CHECK IF IT'S THE SAME ONE AS WE'RE ON, IF SO, RETURN THAT!
    if ( pSoldier->position().gridNo() == sGridNo )
    {
        *pubDirection = pSoldier->position().direction();
        return( sGridNo );
    }

    // Look for a door!
    if (fDoor)
    {
        pDoor = FindStructure( sGridNo, ( STRUCTURE_ANYDOOR | STRUCTURE_SWITCH ) );
    }
    else
    {
        pDoor = NULL;
    }

    if ( fForceToPerson )
    {
        if ( FindSoldier( sGridNo, &usSoldierIndex, &uiMercFlags, FIND_SOLDIER_GRIDNO ) )
        {
				TacticalActor *pTargetSoldier =
                    GetJa2SoldierRepository().resolve(usSoldierIndex.i);
			sGridNo = pTargetSoldier->position().gridNo();
			if (CREATURE_OR_BLOODCAT(pTargetSoldier) || gAnimControl[pTargetSoldier->animationPlayback().state()].ubEndHeight == ANIM_PRONE)
			{
				// prone; could be the base tile is inaccessible but the rest isn't...
				for (INT8 cnt = 0; cnt < NUM_WORLD_DIRECTIONS; cnt++)
				{
					if (WhoIsThere2(sGridNo + DirectionInc(cnt), pTargetSoldier->position().level()) == usSoldierIndex)
					{
						sGridNoProne = sGridNo + DirectionInc(cnt);
						break;
					}
				}
			}
			if (psAdjustedGridNo != NULL)
			{
				*psAdjustedGridNo = sGridNo;
			}
        }
    }

    if ( NewOKDestination( pSoldier, sGridNo, TRUE, pSoldier->position().level() ) )   // no problem going there! nobody on it!
    {
        // OK, if we are looking to goto a switch, ignore this....
        if ( pDoor )
        {
            if ( pDoor->fFlags & STRUCTURE_SWITCH )
            {
                // Don't continuel
                fCheckGivenGridNo = FALSE;
            }
        }

        if ( fCheckGivenGridNo )
        {
            sDistance = PlotPath( pSoldier, sGridNo,    NO_COPYROUTE, NO_PLOT, TEMPORARY, (INT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current() );

            if ( sDistance > 0 )
            {
				if (sDistance < sClosest || sClosest == -1)
                {
                    sClosest            = sDistance;
                    sCloseGridNo  = sGridNo;
                }
            }
        }
    }

    for (INT8 cnt = 0; cnt < 4; ++cnt)
    {
        // MOVE OUT TWO DIRECTIONS
        sSpot = NewGridNo( sGridNo, DirectionInc( sDirs[ cnt ] ) );

        ubTestDirection = sDirs[ cnt ];

        if ( pDoor && pDoor->fFlags & STRUCTURE_SWITCH )
        {
            ubTestDirection = gOppositeDirection[ ubTestDirection ];
        }

        if ( gubWorldMovementCosts[ sSpot ][ ubTestDirection ][ pSoldier->position().level() ] >= TRAVELCOST_BLOCKED )
        {
            // obstacle or wall there!
            continue;
        }

        ubWhoIsThere = WhoIsThere2( sSpot, pSoldier->position().level() );
        if ( ubWhoIsThere != NOBODY && ubWhoIsThere != pSoldier->identity().id() )
        {
            // skip this direction b/c it's blocked by another merc!
            continue;
        }

        // Eliminate some directions if we are looking at doors!
        if ( pDoor != NULL )
        {
            // Get orinetation
            ubWallOrientation = pDoor->ubWallOrientation;

            // Refuse the south and north and west  directions if our orientation is top-right
            if ( ubWallOrientation == OUTSIDE_TOP_RIGHT || ubWallOrientation == INSIDE_TOP_RIGHT )
            {
                if ( sDirs[ cnt ] == NORTH || sDirs[ cnt ] == WEST || sDirs[ cnt ] == SOUTH )
                    continue;
            }

            // Refuse the north and west and east directions if our orientation is top-right
            if ( ubWallOrientation == OUTSIDE_TOP_LEFT || ubWallOrientation == INSIDE_TOP_LEFT )
            {
                if ( sDirs[ cnt ] == NORTH || sDirs[ cnt ] == WEST || sDirs[ cnt ] == EAST )
                    continue;
            }
        }

        // first tile is okay, how about the second?
        sSpot2 = NewGridNo( sSpot, DirectionInc( sDirs[ cnt ] ) );
        if ( gubWorldMovementCosts[ sSpot2 ][ sDirs[cnt] ][ pSoldier->position().level() ] >= TRAVELCOST_BLOCKED ||
                DoorTravelCost( pSoldier, sSpot2, gubWorldMovementCosts[ sSpot2 ][ sDirs[cnt] ][ pSoldier->position().level() ], (BOOLEAN) (pSoldier->roster().team() == gbPlayerNum), NULL ) == TRAVELCOST_DOOR ) // closed door blocks!
        {
            // obstacle or wall there!
            continue;
        }

        ubWhoIsThere = WhoIsThere2( sSpot2, pSoldier->position().level() );
        if ( ubWhoIsThere != NOBODY && ubWhoIsThere != pSoldier->identity().id() )
        {
            // skip this direction b/c it's blocked by another merc!
            continue;
        }

        sSpot = sSpot2;

        // If this spot is our soldier's gridno use that!
        if ( sSpot == pSoldier->position().gridNo() )
        {
            if (pubDirection)
                (*pubDirection) = (UINT8)GetDirectionFromGridNo( sGridNo, pSoldier );

            //*pubDirection = pSoldier->ubDirection;
            return( sSpot );
        }

        ubDir = (UINT8)GetDirectionToGridNoFromGridNo( sSpot, sGridNo );

        // don't store path, just measure it
        if ( ( NewOKDestinationAndDirection( pSoldier, sSpot, ubDir, TRUE , pSoldier->position().level() ) > 0 ) &&
                ( ( sDistance = PlotPath( pSoldier, sSpot,  NO_COPYROUTE, NO_PLOT, TEMPORARY, (INT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current() ) ) > 0 ) )
        {
            if ( sDistance < sClosest || sClosest == -1)
            {
                sClosest            = sDistance;
                sCloseGridNo = sSpot;
            }
        }
    }

	if (sGridNoProne != -1)
	{
		for (INT8 cnt = 0; cnt < 4; ++cnt)
		{
			// MOVE OUT TWO DIRECTIONS
			sSpot = NewGridNo(sGridNoProne, DirectionInc(sDirs[cnt]));

			ubTestDirection = sDirs[cnt];

			if (pDoor && pDoor->fFlags & STRUCTURE_SWITCH)
			{
				ubTestDirection = gOppositeDirection[ubTestDirection];
			}

			if (gubWorldMovementCosts[sSpot][ubTestDirection][pSoldier->position().level()] >= TRAVELCOST_BLOCKED)
			{
				// obstacle or wall there!
				continue;
			}

			ubWhoIsThere = WhoIsThere2(sSpot, pSoldier->position().level());
			if (ubWhoIsThere != NOBODY && ubWhoIsThere != pSoldier->identity().id())
			{
				// skip this direction b/c it's blocked by another merc!
				continue;
			}

			// Eliminate some directions if we are looking at doors!
			if (pDoor != NULL)
			{
				// Get orinetation
				ubWallOrientation = pDoor->ubWallOrientation;

				// Refuse the south and north and west  directions if our orientation is top-right
				if (ubWallOrientation == OUTSIDE_TOP_RIGHT || ubWallOrientation == INSIDE_TOP_RIGHT)
				{
					if (sDirs[cnt] == NORTH || sDirs[cnt] == WEST || sDirs[cnt] == SOUTH)
						continue;
				}

				// Refuse the north and west and east directions if our orientation is top-right
				if (ubWallOrientation == OUTSIDE_TOP_LEFT || ubWallOrientation == INSIDE_TOP_LEFT)
				{
					if (sDirs[cnt] == NORTH || sDirs[cnt] == WEST || sDirs[cnt] == EAST)
						continue;
				}
			}

			// first tile is okay, how about the second?
			sSpot2 = NewGridNo(sSpot, DirectionInc(sDirs[cnt]));
			if (gubWorldMovementCosts[sSpot2][sDirs[cnt]][pSoldier->position().level()] >= TRAVELCOST_BLOCKED ||
				DoorTravelCost(pSoldier, sSpot2, gubWorldMovementCosts[sSpot2][sDirs[cnt]][pSoldier->position().level()], (BOOLEAN)(pSoldier->roster().team() == gbPlayerNum), NULL) == TRAVELCOST_DOOR) // closed door blocks!
			{
				// obstacle or wall there!
				continue;
			}

			ubWhoIsThere = WhoIsThere2(sSpot2, pSoldier->position().level());
			if (ubWhoIsThere != NOBODY && ubWhoIsThere != pSoldier->identity().id())
			{
				// skip this direction b/c it's blocked by another merc!
				continue;
			}

			sSpot = sSpot2;

			// If this spot is our soldier's gridno use that!
			if (sSpot == pSoldier->position().gridNo())
			{
				if (pubDirection)
					(*pubDirection) = (UINT8)GetDirectionFromGridNo(sGridNoProne, pSoldier);
				if (psAdjustedGridNo) *psAdjustedGridNo = sGridNoProne;
				return(sSpot);
			}

			ubDir = (UINT8)GetDirectionToGridNoFromGridNo(sSpot, sGridNoProne);

			// don't store path, just measure it
			if ((NewOKDestinationAndDirection(pSoldier, sSpot, ubDir, TRUE, pSoldier->position().level()) > 0) &&
				((sDistance = PlotPath(pSoldier, sSpot, NO_COPYROUTE, NO_PLOT, TEMPORARY, (INT16)pSoldier->movement().mode(), NOT_STEALTH, FORWARD, pSoldier->actionPoints().current())) > 0))
			{
				if (sDistance < sClosest || sClosest == -1)
				{
					sClosest = sDistance;
					sCloseGridNo = sSpot;
					sGridNo = sGridNoProne;//this will ensure correct direction calculation
					if (psAdjustedGridNo) *psAdjustedGridNo = sGridNoProne;
				}
			}
		}
	}

	if (sClosest != -1 && !TileIsOutOfBounds(sCloseGridNo))
    {
        // Take last direction and use opposite!
        // This will be useful for ours and AI mercs

        // If our gridno is the same ( which can be if we are look at doors )
        if ( sGridNo == sCloseGridNo )
        {
            if (pubDirection)
            {
                // ATE: Only if we have a valid door!
                if ( pDoor )
                {
                    switch( pDoor->pDBStructureRef->pDBStructure->ubWallOrientation )
                    {
                        case OUTSIDE_TOP_LEFT:
                        case INSIDE_TOP_LEFT:

                            *pubDirection = SOUTH;
                            break;

                        case OUTSIDE_TOP_RIGHT:
                        case INSIDE_TOP_RIGHT:

                            *pubDirection = EAST;
                            break;
                    }
                }
            }
        }
        else
        {
            // Calculate direction if our gridno is different....
            ubDir = (UINT8)GetDirectionToGridNoFromGridNo( sCloseGridNo, sGridNo );
            if (pubDirection)
            {
                *pubDirection = ubDir;
            }
        }

        return( sCloseGridNo );
    }

	return( NOWHERE );
}

INT32 FindAdjacentPunchTarget( TacticalActor * pSoldier, TacticalActor * pTargetSoldier, INT32 * psAdjustedTargetGridNo, UINT8 * pubDirection )
{
    INT32   sSpot;  
    SoldierID   ubGuyThere;

    for ( UINT8 cnt = 0; cnt < NUM_WORLD_DIRECTIONS; ++cnt )
    {
        sSpot = NewGridNo( pSoldier->position().gridNo(), DirectionInc( cnt ) );

        if ( DoorTravelCost( pSoldier, sSpot, gubWorldMovementCosts[ sSpot ][ cnt ][ pSoldier->position().level() ], FALSE, NULL ) >= TRAVELCOST_BLOCKED )
        {
            // blocked!
            continue;
        }

        // Check for who is there...
        ubGuyThere = WhoIsThere2( sSpot, pSoldier->position().level() );

        if ( pTargetSoldier != NULL && ubGuyThere == pTargetSoldier->identity().id() )
        {
            // We've got a guy here....
            // Who is the one we want......
            *psAdjustedTargetGridNo = pTargetSoldier->position().gridNo();
            *pubDirection       = cnt;
            return( sSpot );
        }
    }

    return( NOWHERE );
}


BOOLEAN UIOKMoveDestination( TacticalActor *pSoldier, INT32 usMapPos )
{
    BOOLEAN fVisible;

    // Check if a hidden tile exists but is not revealed
    if ( DoesGridNoContainHiddenStruct( usMapPos, &fVisible ) )
    {
        if ( !fVisible )
        {
            // The player thinks this is OK!
            return( TRUE );
        }
    }

    if ( !NewOKDestination( pSoldier, usMapPos, FALSE, (INT8) gsInterfaceLevel ) )
    {
        return( FALSE );
    }

    // ATE: If we are a robot, see if we are being validly controlled...
    if ( pSoldier->status().flags() & SOLDIER_ROBOT )
    {
        if ( ! TacticalActorRobotics::canBeControlled(*pSoldier) )
        {
            // Display message that robot cannot be controlled....
            return( 2 );
        }
    }

    // ATE: Experiment.. take out
    //else if ( IsRoofVisible( sMapPos ) && gsInterfaceLevel == 0 )
    //{
    //  return( FALSE );
    //}
	
    return( TRUE);
}


void HandleTeamServices( UINT8 ubTeamNum )
{
    TacticalActor  *pTeamSoldier, *pTargetSoldier;
    UINT32       uiPointsUsed;
    SoldierID    usSoldierIndex;
    UINT16       usKitPts;
    INT8         bSlot;
    BOOLEAN      fDone;

    // IF IT'S THE SELECTED GUY, MAKE ANOTHER SELECTED!
    SoldierID cnt = gTacticalStatus.Team[ ubTeamNum ].bFirstID;

    // look for all mercs on the same team,
    for ( ; cnt <= gTacticalStatus.Team[ ubTeamNum ].bLastID; ++cnt )
    {
        pTeamSoldier = GetJa2SoldierRepository().resolve(cnt.i);
        if ( pTeamSoldier->vitals().health() >= OKLIFE && pTeamSoldier->roster().active() && pTeamSoldier->roster().inSector() )
        {
            fDone = FALSE;
            // Check for different events!
            // FOR DOING AID
            if ( pTeamSoldier->animationPlayback().state() == GIVING_AID || pTeamSoldier->animationPlayback().state() == GIVING_AID_PRN )
            { 
                // Get victim pointer
                usSoldierIndex = WhoIsThere2( pTeamSoldier->targeting().gridNo(), pTeamSoldier->position().level() );
                if ( usSoldierIndex != NOBODY )
                {
                    pTargetSoldier =
                        GetJa2SoldierRepository().resolve(usSoldierIndex.i);

                    if ( pTargetSoldier->service().hasProviders() )
                    {
                        BOOLEAN fThrowMessage = (pTargetSoldier->vitals().bleeding() ? TRUE : FALSE); // added by SANDRO

                        usKitPts = TotalPoints( &(pTeamSoldier->inventory()[ HANDPOS ] ) );

                        uiPointsUsed =
                            TacticalActorMedicalTreatment::
                                treatInSector(
                                    *pTeamSoldier,
                                    *pTargetSoldier,
                                    usKitPts,
                                    usKitPts);

                        // Determine if they are all banagded
                        if ( !pTargetSoldier->vitals().bleeding() && pTargetSoldier->vitals().health() >= OKLIFE && !(pTargetSoldier->vitals().healableInjury() >= 100 && pTeamSoldier->vitals().undergoingSurgery())) // check for surgery added by SANDRO
                        {
                            if ( fThrowMessage ) // throw message "all bandaged" only if there was something to bandage - SANDRO
                                ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, TacticalStr[ MERC_IS_ALL_BANDAGED_STR ], pTargetSoldier->GetName() );

                            // Cancel all services for this guy!
                            TacticalActorMedicalServices::cancelReceiving(*pTargetSoldier);
                            fDone = TRUE;
                        }

                        UseKitPoints( &(pTeamSoldier->inventory()[ HANDPOS ] ), (UINT16)uiPointsUsed, pTeamSoldier );

                        // Get new total
                        usKitPts = TotalPoints( &(pTeamSoldier->inventory()[ HANDPOS ] ) );

                        // WHETHER OR NOT recipient is all bandaged, check if we've used them up!
                        if ( usKitPts <= 0)  // no more bandages
                        {
                            if ( fDone )
                            {
                                // don't swap if we're done
                                bSlot = NO_SLOT;
                            }
                            else
                            {
                                bSlot = FindFirstAidKit ( pTeamSoldier );
                                if ( bSlot == NO_SLOT )
                                {
                                    bSlot = FindMedKit( pTeamSoldier );
                                }
                            }
                            if ( bSlot != NO_SLOT )
                            {
                                SwapObjs( pTeamSoldier, HANDPOS, bSlot, TRUE );
                            }
                            else
                            {
                                ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, TacticalStr[ MERC_IS_OUT_OF_BANDAGES_STR ], pTeamSoldier->GetName() );
                                TacticalActorMedicalServices::cancelProviding(*pTeamSoldier);

                                if ( !gTacticalStatus.fAutoBandageMode )
                                {
                                    TacticalActorBattleSounds::play(*pTeamSoldier,  (INT8)( BATTLE_SOUND_CURSE1 ) );
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

void HandlePlayerServices( TacticalActor *pTeamSoldier )
{
    TacticalActor  *pTargetSoldier;
    UINT32       uiPointsUsed;
    SoldierID    usSoldierIndex;
    UINT16       usKitPts;
    INT8         bSlot;
    BOOLEAN      fDone = FALSE;

    if ( pTeamSoldier->vitals().health() >= OKLIFE && pTeamSoldier->roster().active() )
    {
        // Check for different events!
        // FOR DOING AID
        if ( pTeamSoldier->animationPlayback().state() == GIVING_AID || pTeamSoldier->animationPlayback().state() == GIVING_AID_PRN )
        {
            // Get victim pointer
            usSoldierIndex = WhoIsThere2( pTeamSoldier->targeting().gridNo(), pTeamSoldier->position().level() );

            if ( usSoldierIndex != NOBODY )
            {
                pTargetSoldier =
                    GetJa2SoldierRepository().resolve(usSoldierIndex.i);

                if ( pTargetSoldier->service().hasProviders() )
                {
                    BOOLEAN fThrowMessage = (pTargetSoldier->vitals().bleeding() ? TRUE : FALSE); // added by SANDRO

                    usKitPts = TotalPoints( &(pTeamSoldier->inventory()[ HANDPOS ] ) );

                    uiPointsUsed =
                        TacticalActorMedicalTreatment::
                            treatInSector(
                                *pTeamSoldier,
                                *pTargetSoldier,
                                usKitPts,
                                usKitPts);

                    // Determine if they are all banagded
                    if ( !pTargetSoldier->vitals().bleeding() && pTargetSoldier->vitals().health() >= OKLIFE && !(pTargetSoldier->vitals().healableInjury() >= 100 && pTeamSoldier->vitals().undergoingSurgery())) // check for surgery added by SANDRO
                    {
                        if ( fThrowMessage ) // throw message "all bandaged" only if there was something to bandage - SANDRO
                            ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, TacticalStr[ MERC_IS_ALL_BANDAGED_STR ], pTargetSoldier->GetName() );

                        // Cancel all services for this guy!
                        TacticalActorMedicalServices::cancelReceiving(*pTargetSoldier);
                        fDone = TRUE;
                    }

                    UseKitPoints( &(pTeamSoldier->inventory()[ HANDPOS ] ), (UINT16)uiPointsUsed, pTeamSoldier );

                    // Get new total
                    usKitPts = TotalPoints( &(pTeamSoldier->inventory()[ HANDPOS ] ) );

                    // WHETHER OR NOT recipient is all bandaged, check if we've used them up!
                    if ( usKitPts <= 0)  // no more bandages
                    {
                        if ( fDone )
                        {
                            // don't swap if we're done
                            bSlot = NO_SLOT;
                        }
                        else
                        {
                            // SANDRO - on surgery, only search for medic bags
                            if (pTeamSoldier->vitals().undergoingSurgery())
                            {
                                bSlot = FindMedKit ( pTeamSoldier );
                            }
                            else
                            {
                                bSlot = FindFirstAidKit ( pTeamSoldier);
                                if ( bSlot == NO_SLOT )
                                {
                                    bSlot = FindMedKit ( pTeamSoldier );
                                }
                            }
                        }

                        if ( bSlot != NO_SLOT )
                        {
                            SwapObjs( pTeamSoldier, HANDPOS, bSlot, FALSE ); // SANDRO - changed to FALSE, so we can continue in the service (???)
                        }
                        else
                        {
                            ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, TacticalStr[ MERC_IS_OUT_OF_BANDAGES_STR ], pTeamSoldier->GetName() );
                            TacticalActorMedicalServices::cancelProviding(*pTeamSoldier);

                            if ( !gTacticalStatus.fAutoBandageMode )
                            {
                                TacticalActorBattleSounds::play(*pTeamSoldier,  (INT8)( BATTLE_SOUND_CURSE1 ) );
                            }
                        }
                    }
                }
            }
        }
    }
}

void CommonEnterCombatModeCode( )
{
    DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"CommonEnterCombatMode");
    UINT32                  cnt;
    TacticalActor          *pSoldier;
    Ja2SoldierRepository& soldiers = GetJa2SoldierRepository();

    SetJa2TacticalCombatMode( true );

    // ResetJa2TacticalCombatActions(); // Do not hide unmatched combat work.

    // Reset num enemies fought flag...
    // SANDRO - removed from here
    //memset( &(gTacticalStatus.bNumFoughtInBattle), 0, MAXTEAMS );
    gTacticalStatus.ubLastBattleSectorX = (UINT8) gWorldSectorX;
    gTacticalStatus.ubLastBattleSectorY = (UINT8) gWorldSectorY;
    gTacticalStatus.fLastBattleWon      = FALSE;
    gTacticalStatus.fItemsSeenOnAttack  = FALSE;

	SetJa2PendingInterrupt(DISABLED_INTERRUPT);

	SetJa2PlayerInterruptsDisabled(false);

    // ATE: If we have an item pointer end it!
    CancelItemPointer( );

    ResetInterfaceAndUI( );
    ResetMultiSelection( );

    // OK, loop thorugh all guys and stop them!
    // Loop through all mercs and make go
    for ( cnt = 0; cnt < soldiers.capacity(); ++cnt )
    {
        pSoldier = &soldiers.record(cnt);
        if ( pSoldier->roster().active() && pSoldier->roster().inSector() )
        {
            if ( pSoldier->identity().bodyType() != CROW )
            {
                // Set some flags for quotes
                pSoldier->dialogue().clearSaid(SOLDIER_QUOTE_SAID_IN_SHIT);
                pSoldier->dialogue().clearSaid(SOLDIER_QUOTE_SAID_MULTIPLE_CREATURES);

                // Whoever of the script was on the way to hand something over stops
                // for the fight, and so does the one who was to get it: else neither
                // would ever act again. They still have it, only a copy was in hand.
                if ( pSoldier->pendingAction().action() == MERC_GIVEITEM && pSoldier->roster().team() != gbPlayerNum &&
                     pSoldier->animationPlayback().state() != GIVE_ITEM )
                {
                    pSoldier->status().flags() &= ~SOLDIER_ENGAGEDINACTION;
                    if ( pSoldier->pendingAction().quaternaryData() < TOTAL_SOLDIERS )
                    {
                        TacticalActor* const taker =
                            soldiers.resolve(SoldierID{pSoldier->pendingAction().quaternaryData()});
                        if ( taker ) taker->status().flags() &= ~SOLDIER_ENGAGEDINACTION;
                    }
                    pSoldier->pendingItem().clearObject();
                    pSoldier->pendingAction().clearAction();
                }

                // Hault!
                (void)TacticalActorRouteExecution::stopAt(*pSoldier, pSoldier->position().gridNo(), pSoldier->position().direction() );

                // END AI actions
				DebugAI(AI_MSG_INFO, pSoldier, String("CancelAIAction: enter combat mode"));
                CancelAIAction( pSoldier, TRUE );

                // turn off AI controlled flag
                pSoldier->status().flags() &= ~SOLDIER_UNDERAICONTROL;

                // Check if this guy is an enemy....
                // SANDRO - don't check this here, we've already checked that once
                //CheckForPotentialAddToBattleIncrement( pSoldier );

                // If guy is sleeping, wake him up!
                if ( pSoldier->assignment().isAsleep() == TRUE )
                {
                    TacticalActorAnimationTransitions::changeState(*pSoldier,  WKAEUP_FROM_SLEEP, 1, TRUE );
                    // Stock ends the sleep itself as the player selects the merc. The co-op
                    // server selects nobody, and who sleeps sees no enemy.
                    extern BOOLEAN gfDedicatedServer;
                    if ( gfDedicatedServer && pSoldier->roster().team() == gbPlayerNum ) WakeMercForOrders( *pSoldier );
                }

                // ATE: Refresh APs
                (void)TacticalActorTurnBudget::refreshForTurn(*pSoldier);
                // Either I just noticed this, or it just hasn't been a problem before. But
                // if the last battle left a soldier at 0 points, he will not gain full points with
                // carryover for this battle.   So we'll hit it again.
                (void)TacticalActorTurnBudget::refreshForTurn(*pSoldier);

                // SANDRO - Improved Interrupt System - reset interrupt counter
                memset(pSoldier->turnState().interruptCounters(),0,sizeof(pSoldier->turnState().interruptCounters()));

                if ( pSoldier->identity().profile() != NO_PROFILE )
                {
                    if ( pSoldier->roster().team() == CIV_TEAM && pSoldier->aiBehavior().neutral() )
                    {
                        // only set precombat gridno if unset                       
                        if ( gMercProfiles[ pSoldier->identity().profile() ].sPreCombatGridNo == 0 || TileIsOutOfBounds(gMercProfiles[ pSoldier->identity().profile() ].sPreCombatGridNo))
                        {
                            gMercProfiles[ pSoldier->identity().profile() ].sPreCombatGridNo = pSoldier->position().gridNo();
                        }
                    }
                    else
                    {
                        gMercProfiles[ pSoldier->identity().profile() ].sPreCombatGridNo = NOWHERE;
                    }
                }

                /*if ( !gTacticalStatus.fHasEnteredCombatModeSinceEntering )
                {
                    // ATE: reset player's movement mode at the very start of
                    // combat
                    //if ( pSoldier->roster().team() == gbPlayerNum )
                    //{
                    //pSoldier->movement().mode() = RUNNING;
                    //}
                }*/
            }
        }
    }

    gTacticalStatus.fHasEnteredCombatModeSinceEntering = TRUE;

    SyncStrategicTurnTimes( );

    // Play tune..
    PlayJA2Sample( ENDTURN_1, RATE_11025, MIDVOLUME, 1, MIDDLEPAN );

    // Say quote.....

    // Change music modes
	#ifdef NEWMUSIC
	GlobalSoundID  = MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalBattle[gbWorldSectorZ];
	if ( MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalBattle[gbWorldSectorZ] != -1 )
		SetMusicModeID( MUSIC_TACTICAL_BATTLE, MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalBattle[gbWorldSectorZ]);
	else
	#endif
    SetMusicMode( MUSIC_TACTICAL_BATTLE );

    DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"CommonEnterCombatMode done");
}


void EnterCombatMode( UINT8 ubStartingTeam )
{
    TacticalActor     *pTeamSoldier;
    DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"EnterCombatMode");

    // MP: remote players' copies have no locomotion driver -- a copy mid-walk when
    // combat engages keeps cycling its walk anim in place forever (endless footstep
    // sounds). Stop any moving LAN-team copy explicitly; the owner re-syncs real
    // positions/states through the normal event stream.
    if ( is_networked )
    {
        for ( SoldierID id = 0; id < TOTAL_SOLDIERS; ++id )
        {
            TacticalActor* pStop =
                GetJa2SoldierRepository().resolve(id.i);
            if ( pStop == NULL || !pStop->roster().active() || !pStop->roster().inSector()
                || pStop->position().gridNo() < 0 || pStop->position().gridNo() >= WORLD_MAX
                || !( gAnimControl[ pStop->animationPlayback().state() ].uiFlags & ANIM_MOVING ) )
            {
                continue;
            }
            if ( pStop->roster().team() == gbPlayerNum )
            {
                // our own movers: stop like single-player does on sighting -- a
                // realtime path must not keep executing into turn-based and burn
                // the whole turn's APs. This also broadcasts the stop, so the
                // other instances halt our copies in sync.
                (void)TacticalActorRouteExecution::haltForSighting(*pStop, false );
            }
            else if ( pStop->roster().team() >= LAN_TEAM_ONE )
            {
                (void)TacticalActorRouteExecution::stopAt(*pStop, pStop->position().gridNo(), pStop->position().direction() );
            }
        }
    }

    if ( IsJa2TacticalCombatActive() )
    {
        DebugMsg( TOPIC_JA2, DBG_LEVEL_3, "Can't enter combat when already in combat" );
        // we're already in combat!
        return;
    }

    // Alrighty, don't do this if no enemies in sector
    if ( NumCapableEnemyInSector( ) == 0 )
    {
        DebugMsg( TOPIC_JA2, DBG_LEVEL_3, "Can't enter combat when no capable enemies" );
        //ScreenMsg( MSG_FONT_RED, MSG_DEBUG, L"Trying to init combat when no enemies around!." );
        return;
    }

    DebugMsg( TOPIC_JA2, DBG_LEVEL_3, "Entering combat mode" );

    // ATE: Added here to guarentee we have fEnemyInSector
    // Mostly this was not getting set if:
    // 1 ) we see bloodcats ( which makes them hostile )
    // 2 ) we make civs hostile
    // only do this once they are seen.....
    if ( !gTacticalStatus.fEnemyInSector )
    {
        SetEnemyPresence( );
    }

    CommonEnterCombatModeCode( );

    DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"EnterCombatMode continuing...");

    if (ubStartingTeam == gbPlayerNum)
    {
        TacticalActor* selectedSoldier =
            GetJa2SoldierRepository().resolve(gusSelectedSoldier.i);
        DebugMsg (TOPIC_JA2,DBG_LEVEL_3,String("EnterCombatMode continuing... start player turn, selected soldier = %d",gusSelectedSoldier));
        // OK, make sure we have a selected guy
        // Madd: this was causing a weird crash becuase gusSelectedSoldier was 156 (out of the array bounds) for some reason
        //if ( gusSelectedSoldier->awareness().opponentCount() == 0 )
        if ( selectedSoldier && selectedSoldier->awareness().opponentCount() == 0 )
        {
            DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"EnterCombatMode continuing... nobody selected");
            // OK, look through and find one....
            for ( SoldierID cnt = gTacticalStatus.Team[ gbPlayerNum ].bFirstID; cnt <= gTacticalStatus.Team[ gbPlayerNum ].bLastID; ++cnt )
            {
                pTeamSoldier =
                    GetJa2SoldierRepository().resolve(cnt.i);
                if ( OK_CONTROLLABLE_MERC( pTeamSoldier ) && pTeamSoldier->awareness().opponentCount() > 0 )
                {
                    DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"EnterCombatMode continuing... select soldier");
                    SelectSoldier( pTeamSoldier->identity().id(), FALSE, TRUE );
                }
            }
        }
        DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"EnterCombatMode continuing... calling startplayerteamturn");

        if (!is_client || is_server) //hayden
        {
            StartPlayerTeamTurn( FALSE, TRUE );
            if(is_client)send_EndTurn( ubStartingTeam ); //hayden
        }
        else
        {
            //ScreenMsg( FONT_YELLOW, MSG_CHAT, L"client skipped EnterCombatMode"); 
            if(is_client)startCombat(ubStartingTeam);//clients other than server meet and send request for combat for server
        }
    }
    else
    {
        DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"EnterCombatMode continuing... end turn");
        // have to call EndTurn so that we freeze the interface etc
        EndTurn( ubStartingTeam );
    }

    DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"EnterCombatMode done");
}



void ExitCombatMode( )
{
    UINT32                          cnt;
    TacticalActor          *pSoldier;
    Ja2SoldierRepository& soldiers = GetJa2SoldierRepository();

    DebugMsg( TOPIC_JA2, DBG_LEVEL_3, "Exiting combat mode" );

    // Leave combat mode
    SetJa2TacticalCombatMode( false );

    EndTopMessage( );

    ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, pMessageStrings[ MSG_FTM_EXIT_COMBAT ] );// ary-05/05/2009 : add forced turn mode

	SetJa2PlayerInterruptsDisabled(false);

    // OK, we have exited combat mode.....
    // Reset some flags for no aps to move, etc

    // Set virgin sector to true....
    gTacticalStatus.fVirginSector = TRUE;

    // Loop through all mercs and make go
    for ( cnt = 0; cnt < soldiers.capacity(); ++cnt )
    {
        pSoldier = &soldiers.record(cnt);
        if ( pSoldier->roster().active() && pSoldier->roster().inSector() )
        {
            // Reset some flags
            if ( pSoldier->movement().outOfActionPoints() && pSoldier->vitals().health() >= OKLIFE )
            {
                (void)TacticalActorRouteExecution::setOutOfActionPoints(*pSoldier, false );

                // ary-05/05/2009 : fix lower ready weapons
                //previously "ready weapon" state was being dropped in a couple of cases
                //the fix involves bypassing the reset animation state for the various "ready weapon" types
                //since this is a reset animation function, we should be VERY specific about when and what we dont reset

                UINT16  test;
                test = pSoldier->animationPlayback().state();
                if (!(  test == AIM_RIFLE_STAND ||  test == AIM_RIFLE_CROUCH ||
                            test == AIM_RIFLE_PRONE ||  test == AIM_DUAL_STAND   ||
                            test == AIM_DUAL_CROUCH ||  test == AIM_DUAL_PRONE
                        )) 
                {
                    (void)TacticalActorRouteExecution::settleIntoStationaryStance(*pSoldier);
                }               
            }

            //Cancel pending events
            pSoldier->animationIntent().clearFacingAnimation();
            pSoldier->pendingAction().clearAction();

            // Reset moved flag
            pSoldier->turnState().moved() = FALSE;

            // Set final destination
            pSoldier->pathing().finalDestinationGrid() = pSoldier->position().gridNo();

            // remove AI controlled flag
            pSoldier->status().flags() &= ~SOLDIER_UNDERAICONTROL;
        }
    }

    // Change music modes
    // unused
    //gfForceMusicToTense = TRUE;

    CheckForZombieMusic();

#ifdef NEWMUSIC
	GlobalSoundID  = MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalTensor[gbWorldSectorZ];
	if ( MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalTensor[gbWorldSectorZ] != -1 )
		SetMusicModeID( MUSIC_TACTICAL_ENEMYPRESENT, MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalTensor[gbWorldSectorZ] );
	else
#endif
    SetMusicMode( MUSIC_TACTICAL_ENEMYPRESENT );

    BetweenTurnsVisibilityAdjustments();

    // pause the AI for a bit
    PauseAITemporarily();

    // reset muzzle flashes
    TurnOffEveryonesMuzzleFlashes();

    // zap interrupt list
    ClearIntList();

    // dirty interface
    DirtyMercPanelInterface( soldiers.resolve(0), DIRTYLEVEL2 );

    // ATE: If we are IN_CONV - DONT'T DO THIS!
    if ( !( gTacticalStatus.uiFlags & ENGAGED_IN_CONV ) )
    {
        HandleStrategicTurnImplicationsOfExitingCombatMode();
    }

    // Make sure next opplist decay DOES happen right after we go to RT
    // since this would be the same as what would happen at the end of the turn
    gTacticalStatus.uiTimeSinceLastOpplistDecay = __max( 0, GetWorldTotalSeconds() - TIME_BETWEEN_RT_OPPLIST_DECAYS );
    NonCombatDecayPublicOpplist( GetWorldTotalSeconds() );

    if ( GetGameContext().capabilities().isUnfinishedBusiness() )
    {
        //if we are in J13 and the fan is stopped, handle it
        HandleFanStartingAtEndOfCombat();
    }
}


void SetEnemyPresence()
{
	// We have an ememy present....
	DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String( "SetEnemyPresence" ) );

	// Check if we previously had no enemys present and we are in a virgin secotr ( no enemys spotted yet )
	if ( !gTacticalStatus.fEnemyInSector && gTacticalStatus.fVirginSector )
	{
		// If we have a guy selected, say quote!
		// For now, display ono status message
		ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, TacticalStr[ENEMY_IN_SECTOR_STR] );

		// Change music modes..

		// If we are just starting game, don't do this!

		if ( !DidGameJustStart() &&
		     ( GetGameContext().capabilities().isUnfinishedBusiness() ||
		       !AreInMeanwhile() ) )
		{

            CheckForZombieMusic();

#ifdef NEWMUSIC
			GlobalSoundID = MusicSoundValues[SECTOR( gWorldSectorX, gWorldSectorY )].SoundTacticalTensor[gbWorldSectorZ];
			if ( MusicSoundValues[SECTOR( gWorldSectorX, gWorldSectorY )].SoundTacticalTensor[gbWorldSectorZ] != -1 )
				SetMusicModeID( MUSIC_TACTICAL_ENEMYPRESENT, MusicSoundValues[SECTOR( gWorldSectorX, gWorldSectorY )].SoundTacticalTensor[gbWorldSectorZ] );
			else
#endif
			SetMusicMode( MUSIC_TACTICAL_ENEMYPRESENT );

			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String( "SetEnemyPresence: warnings = false" ) );
			sniperwarning = FALSE;
			biggunwarning = FALSE;
			gogglewarning = FALSE;
			checkBonusMilitia = TRUE;
			//          airstrikeavailable = TRUE;
		}
		else
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String( "SetEnemyPresence: warnings = true" ) );
			sniperwarning = TRUE;
			biggunwarning = TRUE;
			//gogglewarning = TRUE;
			//          airstrikeavailable = FALSE;
		}

		// Say quote...
		//SayQuoteFromAnyBodyInSector( QUOTE_ENEMY_PRESENCE );

		gTacticalStatus.fEnemyInSector = TRUE;

	}
}


extern SoldierID gfLastMercTalkedAboutKillingID;

static BOOLEAN SoldierHasSeenEnemiesLastFewTurns( TacticalActor *pTeamSoldier )
{
    TacticalActor *pSoldier;
    INT32       cnt;

    for ( cnt = 0; cnt < MAXTEAMS; cnt++ )
    {

        if ( gTacticalStatus.Team[ cnt ].bSide != pTeamSoldier->roster().side() )
        {

            // check this team for possible enemies
            SoldierID cnt2 = gTacticalStatus.Team[ cnt ].bFirstID;
            for ( ; cnt2 <= gTacticalStatus.Team[ cnt ].bLastID; ++cnt2 )
            {
                pSoldier =
                    GetJa2SoldierRepository().resolve(cnt2.i);
                if ( pSoldier->roster().active() && pSoldier->roster().inSector() && ( pSoldier->roster().team() == gbPlayerNum || pSoldier->vitals().health() >= OKLIFE ) )
                {
                    if ( !CONSIDERED_NEUTRAL( pTeamSoldier, pSoldier ) && ( pTeamSoldier->roster().side() != pSoldier->roster().side() ) )
                    {
                        // Have we not seen this guy.....
                        if ( ( pTeamSoldier->awareness().opponentKnowledge()[ cnt2 ] >= SEEN_CURRENTLY ) &&
                                ( pTeamSoldier->awareness().opponentKnowledge()[ cnt2 ] <= SEEN_THIS_TURN ) )
                        {
                            gTacticalStatus.bConsNumTurnsNotSeen = 0;
                            return( TRUE );
                        }
                    }
                }
            }
        }
    }

    return( FALSE );
}

BOOLEAN WeSeeNoOne( )
{
    UINT32      uiLoop;
    TacticalActor * pSoldier;

    for ( uiLoop = 0; uiLoop < Ja2ActiveTacticalActorSlotCount(); uiLoop++ )
    {
        pSoldier = ResolveJa2ActiveTacticalActorSlot(uiLoop);
        if ( pSoldier != NULL )
        {
            if ( pSoldier->roster().team() == gbPlayerNum )
            {
                if ( pSoldier->awareness().opponentCount() > 0 )
                {
                    return( FALSE );
                }
            }
        }
    }

    return( TRUE );
}

BOOLEAN NobodyAlerted( )
{
    UINT32      uiLoop;
    TacticalActor * pSoldier;

    for ( uiLoop = 0; uiLoop < Ja2ActiveTacticalActorSlotCount(); uiLoop++ )
    {
        pSoldier = ResolveJa2ActiveTacticalActorSlot(uiLoop);
        if ( pSoldier != NULL )
        {
            if ( ( pSoldier->roster().team() != gbPlayerNum ) && ( ! pSoldier->aiBehavior().neutral() ) && (pSoldier->vitals().health() >= OKLIFE) && (pSoldier->aiBehavior().alertStatus() >= STATUS_RED) )
            {
                return( FALSE );
            }
        }
    }

    return( TRUE );
}


static BOOLEAN WeSawSomeoneThisTurn( )
{
    UINT32      uiLoop, uiLoop2;
    TacticalActor * pSoldier;

    for ( uiLoop = 0; uiLoop < Ja2ActiveTacticalActorSlotCount(); uiLoop++ )
    {
        pSoldier = ResolveJa2ActiveTacticalActorSlot(uiLoop);
        if ( pSoldier != NULL )
        {
            if ( pSoldier->roster().team() == gbPlayerNum )
            {
                for ( uiLoop2 = gTacticalStatus.Team[ ENEMY_TEAM ].bFirstID; uiLoop2 < TOTAL_SOLDIERS; uiLoop2++ )
                {
                    if ( pSoldier->awareness().opponentKnowledge()[ uiLoop2 ] == SEEN_THIS_TURN )
                    {
                        return( TRUE );
                    }
                }
            }
        }
    }
    return( FALSE );
}


static void SayBattleSoundFromAnyBodyInSector( INT32 iBattleSnd )
{
    // WDS - make number of mercenaries, etc. be configurable
    SoldierID ubMercsInSector[ CODE_MAXIMUM_NUMBER_OF_PLAYER_SLOTS ] = {};
    UINT16   ubNumMercs = 0;
    TacticalActor *pTeamSoldier;

    // Loop through all our guys and randomly say one from someone in our sector

    // set up soldier ptr as first element in mercptrs list
    SoldierID cnt = gTacticalStatus.Team[ gbPlayerNum ].bFirstID;

    // run through list
    for ( ; cnt <= gTacticalStatus.Team[ gbPlayerNum ].bLastID; ++cnt )
    {
        pTeamSoldier = GetJa2SoldierRepository().resolve(cnt.i);
        // Add guy if he's a candidate...
        if ( OK_INSECTOR_MERC( pTeamSoldier ) && !AM_AN_EPC( pTeamSoldier ) && !( pTeamSoldier->status().flags() & SOLDIER_GASSED ) && !(AM_A_ROBOT( pTeamSoldier )) && !pTeamSoldier->assignment().isAsleep() )
        {
            ubMercsInSector[ ubNumMercs ] = cnt;
            ubNumMercs++;
        }
    }

    // If we are > 0
    if ( ubNumMercs > 0 )
    {
        SoldierID ubChosenMerc = ubMercsInSector[ (UINT16)Random( ubNumMercs ) ];

        TacticalActorBattleSounds::play(
            *GetJa2SoldierRepository().resolve(ubChosenMerc.i),
            (UINT8)iBattleSnd);
    }
}


BOOLEAN CheckForEndOfCombatMode( BOOLEAN fIncrementTurnsNotSeen )
{
    TacticalActor *pTeamSoldier;
    UINT32 cnt = 0;
    BOOLEAN fWeSeeNoOne, fNobodyAlerted;
    BOOLEAN fSayQuote = FALSE;
    BOOLEAN fWeSawSomeoneRecently = FALSE, fSomeoneSawSomeoneRecently = FALSE;




    //if(is_server && check_status())
    //{
    //  return(FALSE);
    //}

    // First check for end of battle....
    // If there are no enemies at all in the sector
    // Battle end should take precedence!
    if ( CheckForEndOfBattle( FALSE ) )
    {
        return( TRUE );
    }

    // We can only check for end of combat if in combat mode
    if ( ! ( IsJa2TacticalCombatActive() ) )
    {
        return( FALSE );
    }
    //if (is_server || is_client)
    //{
    //  return(FALSE); // cheap band-aid to prevent return from turn based action in multiplayer, atleast until further dev... : hayden.
    //}

    // if we're boxing NEVER end combat mode
    if ( gTacticalStatus.bBoxingState == BOXING )
    {
        return( FALSE );
    }


    fWeSeeNoOne = WeSeeNoOne();
    fNobodyAlerted = NobodyAlerted();
    if ( fWeSeeNoOne && fNobodyAlerted )
    {
        // hack!!!
        gTacticalStatus.bConsNumTurnsNotSeen = 5;
    }
    else
    {

        // we have to loop through EVERYONE to see if anyone sees a hostile... if so, stay in turnbased...

        for ( cnt = 0; cnt < Ja2ActiveTacticalActorSlotCount(); cnt++ )
        {
            pTeamSoldier = ResolveJa2ActiveTacticalActorSlot(cnt);
            if ( pTeamSoldier && pTeamSoldier->vitals().health() >= OKLIFE && !pTeamSoldier->aiBehavior().neutral() )
            {
                if ( SoldierHasSeenEnemiesLastFewTurns( pTeamSoldier ) )
                {
                    gTacticalStatus.bConsNumTurnsNotSeen = 0;
                    fSomeoneSawSomeoneRecently = TRUE;
                    if ( pTeamSoldier->roster().team() == gbPlayerNum || (pTeamSoldier->roster().team() == MILITIA_TEAM && pTeamSoldier->roster().side() == 0 ) ) // or friendly militia
                    {
                        fWeSawSomeoneRecently = TRUE;
                        break;
                    }
                }
            }
        }

        if ( fSomeoneSawSomeoneRecently )
        {
            if ( fWeSawSomeoneRecently )
            {
                gTacticalStatus.bConsNumTurnsWeHaventSeenButEnemyDoes = 0;
            }
            else
            {
                // start tracking this
                gTacticalStatus.bConsNumTurnsWeHaventSeenButEnemyDoes++;
            }
            return( FALSE );
        }

        // IF here, we don;t see anybody.... increment count for end check
        if( fIncrementTurnsNotSeen )
        {
            gTacticalStatus.bConsNumTurnsNotSeen++;
        }
    }

    gTacticalStatus.bConsNumTurnsWeHaventSeenButEnemyDoes = 0;

    // If we have reach a point where a cons. number of turns gone by....
    //if ( gTacticalStatus.bConsNumTurnsNotSeen > 1 )
    // ary-05/05/2009 : add forced turn mode : note : no forced turn mode option for Multi Player
    if ( is_networked ) gGameSettings.fOptions[ TOPTION_TOGGLE_TURN_MODE ] = FALSE;
    if ( gTacticalStatus.bConsNumTurnsNotSeen > 1 && !gGameSettings.fOptions[ TOPTION_TOGGLE_TURN_MODE ])
    {

        if(is_networked && !getReal)//hayden
        {
            //ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, MPClientMessage[32] );

            sendRT();

            return(FALSE);
        }
        gTacticalStatus.bConsNumTurnsNotSeen = 0;

        // Exit mode!
        ExitCombatMode();


        if ( fNobodyAlerted )
        {
            // if we don't see anyone currently BUT we did see someone this turn, THEN don't
            // say quote
            if ( fWeSeeNoOne && WeSawSomeoneThisTurn() )
            {
                // don't say quote
            }
            else
            {
                fSayQuote = TRUE;
            }
        }
        else
        {
            fSayQuote = TRUE;
        }

        // ATE: Are there creatures here? If so, say another quote...
        if ( fSayQuote && ( gTacticalStatus.uiFlags & IN_CREATURE_LAIR ) )
        {
            SayQuoteFromAnyBodyInSector( QUOTE_WORRIED_ABOUT_CREATURE_PRESENCE );
        }
        // Are we fighting bloodcats?
        else if ( NumBloodcatsInSectorNotDeadOrDying( ) > 0 )
        {

        }
        else
        {
            if ( fSayQuote )
            {
                // Double check by seeing if we have any active enemies in sector!
                if ( NumEnemyInSectorNotDeadOrDying( ) > 0 )
                {
                    //comm by ddd SayQuoteFromAnyBodyInSector( QUOTE_WARNING_OUTSTANDING_ENEMY_AFTER_RT );
                    if(Chance(gGameExternalOptions.iChanceSayAnnoyingPhrase) )
                        SayQuoteFromAnyBodyInSector( QUOTE_WARNING_OUTSTANDING_ENEMY_AFTER_RT );
                }
            }
        }
        /*
           if ( (!fWeSeeNoOne || !fNobodyAlerted) && WeSawSomeoneThisTurn() )
           {
        // Say quote to the effect that the battle has lulled
        SayQuoteFromAnyBodyInSector( QUOTE_WARNING_OUTSTANDING_ENEMY_AFTER_RT );
        }
         */

        // Begin tense music....
        // unused
        //gfForceMusicToTense = TRUE;
        CheckForZombieMusic();

#ifdef NEWMUSIC
		GlobalSoundID  = MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalTensor[gbWorldSectorZ];
		if ( MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalTensor[gbWorldSectorZ] != -1 )
			SetMusicModeID( MUSIC_TACTICAL_ENEMYPRESENT, MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalTensor[gbWorldSectorZ] );
		else
#endif
        SetMusicMode( MUSIC_TACTICAL_ENEMYPRESENT );

        return( TRUE );
    }

    return( FALSE );
}


static void DeathNoMessageTimerCallback( )
{
    //CheckAndHandleUnloadingOfCurrentWorld();
    if(!is_client)
        CheckAndHandleUnloadingOfCurrentWorld();
    else    
    {
        if (!isOwnTeamWipedOut)
        {
            ScreenMsg( FONT_LTGREEN, MSG_CHAT, MPClientMessage[40] );
            if(!cDisableSpectatorMode)
            {
                gTacticalStatus.uiFlags |= SHOW_ALL_MERCS;//hayden
                ScreenMsg( FONT_YELLOW, MSG_CHAT, MPClientMessage[41] );
            }
            else 
				ScreenMsg( FONT_LTBLUE, MSG_CHAT, MPClientMessage[74] );

            teamwiped();
        }
    }
}

// get a vector of all player-controlled sectors with prison facilities. It is assumed that a sector has max. one of these
static BOOLEAN GetPlayerControlledPrisonList( std::vector<UINT8>& arSectorIDVector )
{
    arSectorIDVector.clear();

    for(INT16 sX = 1; sX < MAP_WORLD_X - 1; ++sX )
    {
        for(INT16 sY = 1; sY < MAP_WORLD_Y - 1; ++sY )
        {
			// if sector is controlled by enemies, it's not ours (duh!)
			if ( StrategicMap[CALCULATE_STRATEGIC_INDEX(sX, sY)].fEnemyControlled )
				continue;

			// only sectors where there are no ongoing battles or even enemy garrisons are valid for our cause
			// the current sector is ok though - if we call this function, we are currently deciding where to move the current prisoners
			if ( NumHostilesInSector( sX, sY, 0 ) && ((sX != gWorldSectorX) || (sY != gWorldSectorY)) )
				continue;

			// only allow sectors which we have controlled at least once - otherwise prisoners might get sent to San Mona prison, even though the player was never there
			if ( !SectorInfo[(UINT8)SECTOR( sX, sY )].fSurfaceWasEverPlayerControlled )
				continue;

            // Is there a prison in this sector?
            for (UINT16 cnt = 0; cnt < NUM_FACILITY_TYPES; ++cnt)
            {
                // Is this facility here?
                if (gFacilityLocations[SECTOR(sX, sY)][cnt].fFacilityHere)
                {
                    // we determine wether this is a prison by checking for usPrisonBaseLimit
                    if ( gFacilityTypes[cnt].AssignmentData[FAC_INTERROGATE_PRISONERS].usPrisonBaseLimit > 0 )
                    {
                        arSectorIDVector.push_back( SECTOR(sX, sY) );
                        break;
                    }
                }
            }
        }
    }

    return ( !arSectorIDVector.empty() );
}

extern void DoInterrogation( INT16 sMapX, INT16 sMapY, FLOAT aChanceModifier, INT16 aPrisoners[] );

// we cannot simply move all prisoners of a sector. It might be a prison we are already using, so we would move all inmates, not just the new ones
INT16 gsNumPrisoner[PRISONER_MAX] = {0};

// The prisoners of a battle go to the prison in this sector, or are questioned on the spot (below 0)
void SendCapturedEnemies( INT16 sPlace, INT16 sMapX, INT16 sMapY, INT16 sPrisoners[] )
{
	if ( sPlace < 0 )
	{
		ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, TacticalStr[PRISONER_FIELDINTERROGATION_STR] );

		DoInterrogation( sMapX, sMapY, 0.5f, sPrisoners );
	}
	else
	{
		UINT8 usSectorID = (UINT8)( sPlace );

		// if sector is still not set, then we did not select one - release prisoners
		if ( usSectorID == 0 )
		{
			ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, szPrisonerTextStr[STR_PRISONER_RELEASED] );
		}

		BOOLEAN success = FALSE;
		INT16 prisonerstobemoved = 0;
		for ( int i = PRISONER_ADMIN; i < PRISONER_MAX; ++i )
			prisonerstobemoved += sPrisoners[i];

		if ( usSectorID > 0 )
		{
			SECTORINFO *pPrisonSectorInfo = &( SectorInfo[usSectorID] );

			if ( pPrisonSectorInfo )
			{
				success = TRUE;

				ChangeNumberOfPrisoners( pPrisonSectorInfo, sPrisoners );

				CHAR16 wString[128];
				GetSectorIDString( SECTORX( usSectorID ), SECTORY( usSectorID ), 0, wString, TRUE );
				ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, szPrisonerTextStr[STR_PRISONER_SENTTOSECTOR], prisonerstobemoved, wString );
			}
		}
	}
}

static void PrisonerMessageBoxCallBack( UINT8 ubExitValue )
{
	SendCapturedEnemies( DropDownTemplate<DROPDOWNNR_MSGBOX_1>::getInstance().GetSelectedEntryKey(), gWorldSectorX, gWorldSectorY, gsNumPrisoner );

	for ( int i = PRISONER_ADMIN; i < PRISONER_MAX; ++i )
		gsNumPrisoner[i] = 0;
}


CHAR16 gPrisonSectorNamesStr[256][128];

static void RemoveCapturedEnemiesFromSectorInfo( INT16 sMapX, INT16 sMapY, INT8 bMapZ )
{
	TacticalActor*	pTeamSoldier;
	INT32           cnt = 0;
	UINT16          ubNumPrisoners = 0;
	INT16			sNumPrisoner[PRISONER_MAX] = {0};
    Ja2SoldierRepository& soldiers = GetJa2SoldierRepository();

	// Check if the battle is won!
	// Loop through all mercs and make go
	for ( cnt = 0; cnt < soldiers.capacity(); ++cnt )
	{
        pTeamSoldier = &soldiers.record(cnt);
		// Kill those not already dead.,...
		if ( pTeamSoldier->roster().active() && pTeamSoldier->roster().inSector() )
		{
			// Only pows that are not dead yet
			if ( (pTeamSoldier->featureFlags().primaryFlags() & SOLDIER_POW) && !(pTeamSoldier->status().flags() & SOLDIER_DEAD) )
			{
				// if we arrive here and the guy has lifepoints < OKLIFE, something is very odd... better take him prisoner and remove him anyway
				//if ( pTeamSoldier->vitals().health() >= OKLIFE && pTeamSoldier->vitals().health() != 0 )
				{
					// officers and generals are 'special' prisoners...
					if ( pTeamSoldier->featureFlags().primaryFlags() & SOLDIER_VIP )
						++sNumPrisoner[PRISONER_GENERAL];
					// downed pilots count as officers too, even though they are civilians. This makes capturing them more rewarding
					else if ( (pTeamSoldier->featureFlags().primaryFlags() & SOLDIER_ENEMY_OFFICER) || pTeamSoldier->roster().civilianGroup() == DOWNEDPILOT_CIV_GROUP )
						++sNumPrisoner[PRISONER_OFFICER];
					else if ( pTeamSoldier->roster().team() == ENEMY_TEAM )
					{
						switch ( pTeamSoldier->roster().soldierClass() )
						{
						case SOLDIER_CLASS_ADMINISTRATOR:
						case SOLDIER_CLASS_BANDIT:			++sNumPrisoner[PRISONER_ADMIN]; break;
						case SOLDIER_CLASS_ARMY:            ++sNumPrisoner[PRISONER_REGULAR]; break;
						case SOLDIER_CLASS_ELITE:           ++sNumPrisoner[PRISONER_ELITE]; break;
						default:
							// if none of the above classes, ignore this one
							continue;
							break;
						}
					}
					else if ( pTeamSoldier->roster().team() == CREATURE_TEAM && pTeamSoldier->roster().soldierClass() == SOLDIER_CLASS_BANDIT )
					{
						++sNumPrisoner[PRISONER_ADMIN];
					}
					else
					{
						++sNumPrisoner[PRISONER_CIVILIAN];
					}

					// Flugente: VIPs
					if ( pTeamSoldier->featureFlags().primaryFlags() & SOLDIER_VIP )
						DeleteVIP( pTeamSoldier->deployment().sectorX(), pTeamSoldier->deployment().sectorY() );

					// Flugente: turncoats
					if ( pTeamSoldier->featureFlags().secondaryFlags() & SOLDIER_TURNCOAT )
						RemoveOneTurncoat( sMapX, sMapY, pTeamSoldier->roster().soldierClass(), FALSE );

					// Flugente: campaign stats
					gCurrentIncident.AddStat( pTeamSoldier, CAMPAIGNHISTORY_TYPE_PRISONER );

					++ubNumPrisoners;

						// place items on the floor
						INT8 bVisible = 0;
						UINT16 usItemFlags = 0;
                        TacticalActor* attacker =
                            GetJa2SoldierRepository().resolve(
                                pTeamSoldier->combatResult().currentAttacker().i);
						UINT8 size = pTeamSoldier->inventory().size( );
					for ( UINT8 cnt = 0; cnt < size; ++cnt )
					{
						OBJECTTYPE* pObj = &(pTeamSoldier->inventory()[cnt]);

						if ( pObj->exists( ) == true )
						{
							// Check if it's supposed to be dropped
							if ( !((*pObj).fFlags & OBJECT_UNDROPPABLE) || pTeamSoldier->roster().team() == gbPlayerNum )
							{
								if ( !ItemIsUndroppableByDefault(pObj->usItem) )
								{
									//ReduceAmmoDroppedByNonPlayerSoldiers( pTeamSoldier, cnt );

									//if this soldier was an enemy
									// Kaiden: Added from UB's reveal all items after combat feature!
									// HEADROCK HAM B2.8: Now also reveals equipment dropped by militia, if requirement is met.
										if ( pTeamSoldier->roster().team() == ENEMY_TEAM ||
											(gGameExternalOptions.ubMilitiaDropEquipment == 2 && pTeamSoldier->roster().team() == MILITIA_TEAM) ||
											(gGameExternalOptions.ubMilitiaDropEquipment == 1 && pTeamSoldier->roster().team() == MILITIA_TEAM && (!attacker || attacker->roster().team() != OUR_TEAM)) )
									{
										//add a flag to the item so when all enemies are killed, we can run through and reveal all the enemies items
										usItemFlags |= WORLD_ITEM_DROPPED_FROM_ENEMY;

										if (ItemIsDamageable(pObj->usItem) && Item[pObj->usItem].usItemClass != IC_THROWING_KNIFE ) // Madd: drop crappier items from enemies on higher difficulty levels - note the quick fix for throwing knives
										{
											// silversurfer: externalized this
											//(*pObj)[0]->data.objectStatus -= (gGameOptions.ubDifficultyLevel - 1) * Random( 20 );
											(*pObj)[0]->data.objectStatus -= Random( zDiffSetting[gGameOptions.ubDifficultyLevel].usLootStatusModifier );
											(*pObj)[0]->data.objectStatus = min( max( (*pObj)[0]->data.objectStatus, 1 ), 100 ); // never below 1% or above 100%

											(*pObj)[0]->data.sRepairThreshold = max( 1, min( 100, ((*pObj)[0]->data.objectStatus + 200) / 3 ) );
										}
									}

									//if(UsingNewAttachmentSystem()==true)
									//ReduceAttachmentsOnGunForNonPlayerChars(pTeamSoldier, pObj);

									// HEADROCK HAM B2.8: Militia will drop items only if allowed.
										if ( !(gGameExternalOptions.ubMilitiaDropEquipment == 0 && pTeamSoldier->roster().team() == MILITIA_TEAM) &&
											!(gGameExternalOptions.ubMilitiaDropEquipment == 1 && pTeamSoldier->roster().team() == MILITIA_TEAM && attacker && attacker->roster().team() == OUR_TEAM) )
									{
										AddItemToPool( pTeamSoldier->position().gridNo(), pObj, bVisible, pTeamSoldier->position().level(), usItemFlags, -1 );
									}
								}
							}
						}
					}

					DropKeysInKeyRing( pTeamSoldier, pTeamSoldier->position().gridNo(), pTeamSoldier->position().level(), bVisible, FALSE, 0, FALSE );

					if ( pTeamSoldier->roster().team() != gbPlayerNum )
						// Remove merc!
						// ATE: Remove merc slot first - will disappear if no corpse data found!
						TacticalRemoveSoldier( pTeamSoldier->identity().id() );
					else
						(void)TacticalActorWorldPlacement::removeFromGrid(*pTeamSoldier );

					// this function updates number of enemies, and also updates groups
					ProcessQueenCmdImplicationsOfDeath( pTeamSoldier );

					// Remove as target
					RemoveManAsTarget( pTeamSoldier );
				}
			}
		}
	}

	if ( ubNumPrisoners )
	{
		// Make team look for items
		AllSoldiersLookforItems( TRUE );

		// Get a list of all available prisons, and create a fitting messagebox
		std::vector<UINT8> prisonsectorvector;
		if ( GetPlayerControlledPrisonList( prisonsectorvector ) )
		{
			// remember all prisoners...
			for ( int i = PRISONER_ADMIN; i < PRISONER_MAX; ++i )
				gsNumPrisoner[i] = sNumPrisoner[i];

			std::vector<std::pair<INT16, STR16> > dropdownvector_1;
			
			std::vector<UINT8>::iterator itend = prisonsectorvector.end( );
			for ( std::vector<UINT8>::iterator it = prisonsectorvector.begin( ); it != itend; ++it )
			{
				UINT8 usSectorID = (*it);

				GetSectorIDString( SECTORX( usSectorID ), SECTORY( usSectorID ), 0, gPrisonSectorNamesStr[usSectorID], FALSE );

				dropdownvector_1.push_back( std::make_pair( (INT16)(usSectorID), gPrisonSectorNamesStr[usSectorID] ) );
			}

			// field interogation is always possible
			dropdownvector_1.push_back( std::make_pair( -1, TacticalStr[PRISONER_FIELDINTERROGATION_SHORT_STR] ) );
			
			DropDownTemplate<DROPDOWNNR_MSGBOX_1>::getInstance( ).SetEntries( dropdownvector_1 );
			
			CHAR16 sString[256];
			swprintf( sString, TacticalStr[PRISONER_DECIDE_STR], ubNumPrisoners );

			// Co-op server: the players get the box
			if ( !AskDedicatedCoopPrisonersWhereTo( sString, dropdownvector_1, sNumPrisoner, sMapX, sMapY ) )
				DoMessageBox( MSG_BOX_BASIC_MEDIUM_BUTTONS, sString, GAME_SCREEN, (MSG_BOX_FLAG_OK | MSG_BOX_FLAG_DROPDOWN_1), PrisonerMessageBoxCallBack, NULL );
		}
		// if we control no prison, do a field interrogation
		else
		{
			ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, TacticalStr[PRISONER_FIELDINTERROGATION_STR] );

			DoInterrogation( sMapX, sMapY, 0.5f, sNumPrisoner );
		}
	}
}

// Flugente: for campaign stats, we want to know how many people were wounded.
// Each time we are wounded, we set a 'wounded'-flag
// Once combat ends, we count all these flags and remove them
static void UpdateWoundedFromSectorInfo( INT16 sMapX, INT16 sMapY, INT8 bMapZ )
{
	TacticalActor			*pSoldier;
	INT32               cnt = 0;
    Ja2SoldierRepository& soldiers = GetJa2SoldierRepository();

	// Check if the battle is won!
	// Loop through all mercs and make go
	for ( cnt = 0; cnt < soldiers.capacity(); ++cnt )
	{
        pSoldier = &soldiers.record(cnt);
		// Kill those not already dead.,...
		if ( pSoldier->roster().active() && pSoldier->roster().inSector() && pSoldier->featureFlags().primaryFlags() & SOLDIER_FRESHWOUND )
		{
			// remove flag, so we are not counted again
			pSoldier->featureFlags().primaryFlags() &= ~SOLDIER_FRESHWOUND;

			// the dead count as dead, not as wounded
			if ( pSoldier->vitals().health() <= 0 )
				continue;

			// Flugente: campaign stats
			gCurrentIncident.AddStat( pSoldier, CAMPAIGNHISTORY_TYPE_WOUND );
		}
	}
}

static void RemoveStaticEnemiesFromSectorInfo( INT16 sMapX, INT16 sMapY, INT8 bMapZ )
{
	if ( !bMapZ ) // Battle ended Above-ground
	{
		SECTORINFO *pSectorInfo = &(SectorInfo[SECTOR( sMapX, sMapY )]);

		pSectorInfo->ubNumAdmins = pSectorInfo->ubNumTroops = pSectorInfo->ubNumElites = pSectorInfo->ubNumTanks = pSectorInfo->ubNumJeeps = pSectorInfo->ubNumRobots = 0;
		pSectorInfo->ubAdminsInBattle = pSectorInfo->ubTroopsInBattle = pSectorInfo->ubElitesInBattle = pSectorInfo->ubTanksInBattle = pSectorInfo->ubJeepsInBattle = pSectorInfo->ubRobotsInBattle = 0;
	}
	else
	{
		UNDERGROUND_SECTORINFO *pSectorInfo;

		pSectorInfo = FindUnderGroundSector( sMapX, sMapY, bMapZ );
		if( pSectorInfo )
		{
			pSectorInfo->ubNumAdmins = pSectorInfo->ubNumTroops = pSectorInfo->ubNumElites = pSectorInfo->ubNumTanks = pSectorInfo->ubNumJeeps = pSectorInfo->ubNumRobots = 0;
			pSectorInfo->ubAdminsInBattle = pSectorInfo->ubTroopsInBattle = pSectorInfo->ubElitesInBattle = pSectorInfo->ubTanksInBattle = pSectorInfo->ubJeepsInBattle = pSectorInfo->ubRobotsInBattle = 0;
		}
	}
}

//!!!!
//IMPORTANT NEW NOTE:
//Whenever returning TRUE, make sure you clear gfBlitBattleSectorLocator;
BOOLEAN CheckForEndOfBattle( BOOLEAN fAnEnemyRetreated )
{
    // Finishing incapacitated enemies invokes their native death callbacks,
    // which check the battle again before this invocation has left combat.
    // Only the outer call may apply victory/loss history, morale and control.
    static bool resolvingBattle = false;
    if (resolvingBattle)
        return FALSE;
    struct ResolutionScope
    {
        bool& active;
        explicit ResolutionScope(bool& value) : active(value) { active = true; }
        ~ResolutionScope() { active = false; }
    } resolutionScope(resolvingBattle);

    TacticalActor *pTeamSoldier;
    BOOLEAN		fBattleWon = TRUE;
    BOOLEAN		fBattleLost = FALSE;
    INT32		cnt = 0;
    UINT16		usAnimState;
	UINT16		usMapSector = gWorldSectorX + (gWorldSectorY * MAP_WORLD_X);

    if ( gTacticalStatus.bBoxingState == BOXING )
    {
        // no way are we going to exit boxing prematurely, thank you! :-)
        return( FALSE );
    }

    // OJW - 090212 - Fix end conditions for multiplayer - TeamDM
    if(is_server)
    {
        // check the server's conditions for continuing the game, if the server wants to continue the game it returns true
        // hence we return false that the battle has ended. If not, when this function returns below we will force the game to end.
        if ( check_status() )
            return(FALSE);
        // the block of code below would always cause this function to exit before checking the servers desires
        // in cases of team deathmatch where there were no more enemies
    }
    else
    {
        // We can only check for end of battle if in combat mode or there are enemies
        // present (they might bleed to death or run off the map!)
        if ( ! ( IsJa2TacticalCombatActive() ) )
        {
            if ( ! (gTacticalStatus.fEnemyInSector) )
            {
                return( FALSE );
            }
        }
    }

    // ATE: If attack busy count.. get out...
    if ( (GetJa2PendingTacticalCombatActions() > 0 ) )
    {
        return( FALSE );
    }

    if ( HostileZombiesPresent() ) //Madd: got tired of the victory music playing right after the zombies arose
        return FALSE;

    // OK, this is to releave infinate looping...becasue we can kill guys in this function
    if ( gfKillingGuysForLosingBattle )
    {
        return( FALSE );
    }

    // Check if the battle is won!
    if ( NumCapableEnemyInSector( ) > 0 )
    {
        fBattleWon = FALSE;
    }

    if ( CheckForLosingEndOfBattle( ) == TRUE )
    {
        fBattleLost = TRUE;
    }

    //NEW (Nov 24, 98)  by Kris
    if( !gbWorldSectorZ && fBattleWon )
    {
		//Check to see if more enemy soldiers exist in the strategic layer
        //It is possible to have more than 20 enemies in a sector.  By failing here,
        //it gives the engine a chance to add these soldiers as reinforcements. This
        //is naturally handled.
        AddPossiblePendingEnemiesToBattle();
		if ( gfPendingNonPlayerTeam[ENEMY_TEAM] )
        {
            fBattleWon = FALSE;
        }
    }

    if ( fBattleLost || fBattleWon )
    {
		// Flugente: note number of wounded for campaign stats
		UpdateWoundedFromSectorInfo( gWorldSectorX, gWorldSectorY, gbWorldSectorZ );
    }

    // We should NEVER have a battle lost and won at the same time...

	if (fBattleLost)
	{
		// sevenfm: count alive/dead/not covert mercs in sector/retreating from sector
        SoldierID ubLoop = gTacticalStatus.Team[gbPlayerNum].bFirstID;
		BOOLEAN fFoundNotCovertMerc = FALSE;
		BOOLEAN fFoundAliveMerc = FALSE;
		BOOLEAN fFoundDeadMerc = FALSE;
			for (; ubLoop <= gTacticalStatus.Team[gbPlayerNum].bLastID; ++ubLoop )
			{
	            pTeamSoldier =
                    GetJa2SoldierRepository().resolve(ubLoop.i);
			if (pTeamSoldier->roster().active())
			{
				if (pTeamSoldier->roster().inSector() ||
					//pTeamSoldier->deployment().isBetweenSectors() && SECTORX(pTeamSoldier->deployment().previousSectorId()) == gWorldSectorX && SECTORY(pTeamSoldier->deployment().previousSectorId()) == gWorldSectorY && (pTeamSoldier->deployment().sectorZ() == gbWorldSectorZ) ||
					pTeamSoldier->deployment().isBetweenSectors() && pTeamSoldier->deployment().sectorX() == gWorldSectorX && pTeamSoldier->deployment().sectorY() == gWorldSectorY && pTeamSoldier->deployment().sectorZ() == gbWorldSectorZ)
				{
					if (pTeamSoldier->vitals().health() >= OKLIFE)
					{
						fFoundAliveMerc = TRUE;
						if (!gGameOptions.fNewTraitSystem || !(pTeamSoldier->featureFlags().primaryFlags() & (SOLDIER_COVERT_SOLDIER | SOLDIER_COVERT_CIV)))
						{
							fFoundNotCovertMerc = TRUE;
						}
					}
					else
					{
						fFoundDeadMerc = TRUE;
					}
				}
			}
		}

		if (DedicatedCoopProcessConfigured()) (void)KillIncapacitatedMilitiaInSector();

		BOOLEAN fDefeat = FALSE;

		// sevenfm: determine if we should consider this as defeat
		if (gGameExternalOptions.ubDefeatMode == 0 ||
			gGameExternalOptions.ubDefeatMode == 1 && gTacticalStatus.Team[ENEMY_TEAM].bAwareOfOpposition ||
			gGameExternalOptions.ubDefeatMode == 2 && fFoundNotCovertMerc ||
			gGameExternalOptions.ubDefeatMode == 3 && fFoundDeadMerc ||
			gGameExternalOptions.ubDefeatMode == 4 && !fFoundAliveMerc)
			fDefeat = TRUE;

		// CJC: End AI's turn here.... first... so that UnSetUIBusy will succeed if militia win
		// battle for us
		EndAllAITurns();

		// Set enemy presence to false
		// This is safe 'cause we're about to unload the friggen sector anyway....
		gTacticalStatus.fEnemyInSector = FALSE;
		// Only entering combat mode clears this. Mercs who all die before that (a mine, gas,
		// blood loss) left the last battle's victory standing.
		gTacticalStatus.fLastBattleWon = FALSE;
		// SANDRO - reset number of enemies here
		memset(&(gTacticalStatus.bNumFoughtInBattle), 0, MAXTEAMS);

		// If here, the battle has been lost!
		UnSetUIBusy(gusSelectedSoldier);

		if (IsJa2TacticalCombatActive())
		{
			// Exit mode!
			ExitCombatMode();
		}

		// sevenfm: only apply morale and loyalty penalty if player was defeated
		if (fDefeat)
		{
			HandleMoraleEvent(NULL, MORALE_HEARD_BATTLE_LOST, gWorldSectorX, gWorldSectorY, gbWorldSectorZ);
			HandleGlobalLoyaltyEvent(GLOBAL_LOYALTY_BATTLE_LOST, gWorldSectorX, gWorldSectorY, gbWorldSectorZ);
		}

		if ( !GetGameContext().capabilities().isUnfinishedBusiness() )
		{
			HandlePOWQuestState(Q_FAIL, QUEST_INTERROGATION, gWorldSectorX, gWorldSectorY, gbWorldSectorZ);
			HandlePOWQuestState(Q_FAIL, QUEST_HELD_IN_ALMA, gWorldSectorX, gWorldSectorY, gbWorldSectorZ);
			HandlePOWQuestState(Q_FAIL, QUEST_HELD_IN_TIXA, gWorldSectorX, gWorldSectorY, gbWorldSectorZ);
		}

        // Play death music
		#ifdef NEWMUSIC
		GlobalSoundID  = MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalDeath[gbWorldSectorZ];
		if ( MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalDeath[gbWorldSectorZ] != -1 )
			SetMusicModeID( MUSIC_TACTICAL_DEATH, MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalDeath[gbWorldSectorZ] );
		else
		#endif

		// sevenfm: only play death music if player is defeated
		if (fDefeat)
			SetMusicMode(MUSIC_TACTICAL_DEATH);
		else
			SetMusicMode(MUSIC_TACTICAL_NOTHING);

        SetCustomizableTimerCallbackAndDelay( 10000, DeathNoMessageTimerCallback, FALSE );

        if (is_networked)
            ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, MPClientMessage[42] );

        if ( CheckFact( FACT_FIRST_BATTLE_BEING_FOUGHT, 0 ) )
        {
            // this is our first battle... and we lost it!
            SetFactTrue( FACT_FIRST_BATTLE_FOUGHT );
            SetFactFalse( FACT_FIRST_BATTLE_BEING_FOUGHT );
            SetTheFirstBattleSector( (INT16) (gWorldSectorX + gWorldSectorY * MAP_WORLD_X) );
            if ( !GetGameContext().capabilities().isUnfinishedBusiness() )
            {
                HandleFirstBattleEndingWhileInTown( gWorldSectorX, gWorldSectorY, gbWorldSectorZ, FALSE );
            }
        }

        if( NumEnemyInSectorExceptCreatures() )
        {
            SetThisSectorAsEnemyControlled( gWorldSectorX, gWorldSectorY, gbWorldSectorZ, TRUE );
        }

        // ATE: Important! This is delayed until music ends so we can have proper effect!
        // CheckAndHandleUnloadingOfCurrentWorld();

		// sevenfm: log defeat only when player was defeated
		if (fDefeat)
			LogBattleResults(LOG_DEFEAT);

        //Whenever returning TRUE, make sure you clear gfBlitBattleSectorLocator;
        gfBlitBattleSectorLocator = FALSE;

		// Flugente: in any case, reset creature attack variables
		ResetCreatureAttackVariables();

		// If we are the server, we escape this function at the top if we think the game should still be running
        // hence if we get here the game is over for all clients and we should report it
        if (is_networked && is_server)
            game_over();
        return( TRUE );
    }
	
    // If battle won, do stuff right away!
    if ( fBattleWon )
    {
        if ( gTacticalStatus.bBoxingState == NOT_BOXING ) // if boxing don't do any of this stuff
        {
            gTacticalStatus.fLastBattleWon = TRUE;

            // OK, KILL any enemies that are incompacitated
            if ( KillIncompacitatedEnemyInSector( ) )
            {
				// silversurfer: Why this? The rest of our enemies just bled to death so go on with the code!
                //return( FALSE );
            }
        }

        // Flugente: remove those enemies that are captured and add them to the prisoner pool
        RemoveCapturedEnemiesFromSectorInfo( gWorldSectorX, gWorldSectorY, gbWorldSectorZ );

        // Kill all enemies. Sometime even after killing all the enemies, there appeares "in battle" enemies in sector info
        RemoveStaticEnemiesFromSectorInfo( gWorldSectorX, gWorldSectorY, gbWorldSectorZ );
		
        // If here, the battle has been won!
        // hurray! a glorious victory!

        // Set enemy presence to false
        gTacticalStatus.fEnemyInSector = FALSE;

        // CJC: End AI's turn here.... first... so that UnSetUIBusy will succeed if militia win
        // battle for us
        EndAllAITurns( );

        UnSetUIBusy( gusSelectedSoldier );

        // ATE:
        // If we ended battle in any team other than the player's
        // we need to end the UI lock using this method....
        guiPendingOverrideEvent = LU_ENDUILOCK;
        HandleTacticalUI( );

        if ( IsJa2TacticalCombatActive() )
        {
            // Exit mode!
            ExitCombatMode();
        }

        if ( gTacticalStatus.bBoxingState == NOT_BOXING ) // if boxing don't do any of this stuff
        {
            // Only do some stuff if we actually fought a battle
            if ( gTacticalStatus.bNumFoughtInBattle[ ENEMY_TEAM ] + gTacticalStatus.bNumFoughtInBattle[ CREATURE_TEAM ] + gTacticalStatus.bNumFoughtInBattle[ CIV_TEAM ] > 0 )
                //if ( gTacticalStatus.bNumEnemiesFoughtInBattle > 0 )
            {
                // Loop through all mercs and make go
                for ( cnt = gTacticalStatus.Team[ gbPlayerNum ].bFirstID;
                    cnt <= gTacticalStatus.Team[ gbPlayerNum ].bLastID;
                    ++cnt )
                {
                    pTeamSoldier =
                        GetJa2SoldierRepository().resolve(cnt);
                    if ( pTeamSoldier->roster().active() )
                    {
                        if ( pTeamSoldier->roster().inSector() )
                        {
                            if( pTeamSoldier->roster().team() == gbPlayerNum )
                            {
								if (pTeamSoldier->assignment().current() != ASSIGNMENT_POW)
								{
									// SANDRO - records - num tactical battles
									gMercProfiles[pTeamSoldier->identity().profile()].records.usBattlesTactical++;
									// largest battle experienced
									if (gMercProfiles[pTeamSoldier->identity().profile()].records.usLargestBattleFought < (gTacticalStatus.bNumFoughtInBattle[ENEMY_TEAM] + gTacticalStatus.bNumFoughtInBattle[CREATURE_TEAM] + gTacticalStatus.bNumFoughtInBattle[CIV_TEAM]))
									{
										gMercProfiles[pTeamSoldier->identity().profile()].records.usLargestBattleFought = (gTacticalStatus.bNumFoughtInBattle[ENEMY_TEAM] + gTacticalStatus.bNumFoughtInBattle[CREATURE_TEAM] + gTacticalStatus.bNumFoughtInBattle[CIV_TEAM]);
									}
								}

                                // If this guy is OKLIFE & not standing, make stand....
                                if ( pTeamSoldier->vitals().health() >= OKLIFE && !pTeamSoldier->collapseState().tactical() )
                                {
                                    if ( pTeamSoldier->assignment().current() < ON_DUTY )
                                    {
                                        // Reset some quote flags....
                                        pTeamSoldier->dialogue().clearSaidExtended(SOLDIER_QUOTE_SAID_BUDDY_1_WITNESSED);
                                        pTeamSoldier->dialogue().clearSaidExtended(SOLDIER_QUOTE_SAID_BUDDY_2_WITNESSED);
                                        pTeamSoldier->dialogue().clearSaidExtended(SOLDIER_QUOTE_SAID_BUDDY_3_WITNESSED);
                                        pTeamSoldier->dialogue().clearSaidExtended(SOLDIER_QUOTE_SAID_BUDDY_4_WITNESSED);
                                        pTeamSoldier->dialogue().clearSaidExtended(SOLDIER_QUOTE_SAID_BUDDY_5_WITNESSED);
                                        pTeamSoldier->dialogue().clearSaidExtended(SOLDIER_QUOTE_SAID_BUDDY_6_WITNESSED);

                                        // toggle stealth mode....
                                        gfUIStanceDifferent = TRUE;
                                        pTeamSoldier->movement().setStealth(false);
                                        fInterfacePanelDirty = DIRTYLEVEL2;
                                        //DBrot: Stance change
                                        if (gGameExternalOptions.fStandUpAfterBattle)
										{
                                            if ( gAnimControl[ pTeamSoldier->animationPlayback().state() ].ubHeight != ANIM_STAND )
                                            {
                                                (void)TacticalActorOrientation::changeStance(*pTeamSoldier, ANIM_STAND );
                                            }
                                            else
                                            {
                                                // If they are aiming, end aim!
												usAnimState =
													TacticalActorAnimationSelection::pickReady(
														*pTeamSoldier, true, false);

                                                if ( usAnimState != INVALID_ANIMATION )
                                                {
                                                    TacticalActorAnimationTransitions::initializeAnimation(*pTeamSoldier,  usAnimState, 0, FALSE );
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                HandleMoraleEvent( NULL, MORALE_BATTLE_WON, gWorldSectorX, gWorldSectorY, gbWorldSectorZ );
                HandleGlobalLoyaltyEvent( GLOBAL_LOYALTY_BATTLE_WON, gWorldSectorX, gWorldSectorY, gbWorldSectorZ );

                TacticalActor* lastMercTalkedAboutKilling =
                    GetJa2SoldierRepository().resolve(
                        gfLastMercTalkedAboutKillingID.i);
                // Change music modes
                if ( !lastMercTalkedAboutKilling || !( lastMercTalkedAboutKilling->status().flags() & SOLDIER_MONSTER ) )
                {
					#ifdef NEWMUSIC
					GlobalSoundID  = MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalVictory[gbWorldSectorZ];
					if ( MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalVictory[gbWorldSectorZ] != -1 )
						SetMusicModeID( MUSIC_TACTICAL_VICTORY, MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalVictory[gbWorldSectorZ] );
					else
					#endif
                    SetMusicMode( MUSIC_TACTICAL_VICTORY );

                    // OJW - 20081222 - dont auto-bandage if networked
                    if (!is_networked && !DedicatedCoopProcessConfigured())
                        ShouldBeginAutoBandage( );
                }
                else if ( lastMercTalkedAboutKilling->status().flags() & SOLDIER_MONSTER )
                {
                    // OJW - 20081222 - dont auto-bandage if networked
                    if (!is_networked && !DedicatedCoopProcessConfigured())
                        ShouldBeginAutoBandage( );
                }

                if ( !GetGameContext().capabilities().isUnfinishedBusiness() )
                {
                    HandlePOWQuestState(Q_SUCCESS, QUEST_INTERROGATION, gWorldSectorX, gWorldSectorY, gbWorldSectorZ);
                    HandlePOWQuestState(Q_SUCCESS, QUEST_HELD_IN_ALMA, gWorldSectorX, gWorldSectorY, gbWorldSectorZ);
                    HandlePOWQuestState(Q_SUCCESS, QUEST_HELD_IN_TIXA, gWorldSectorX, gWorldSectorY, gbWorldSectorZ);
                }
                // Say battle end quote....

                if (fAnEnemyRetreated)
                {
                    SayQuoteFromAnyBodyInSector( QUOTE_ENEMY_RETREATED );
                }
                else
                {
                    // OK, If we have just finished a battle with creatures........ play killed creature quote...
                    //
                    if ( lastMercTalkedAboutKilling && ( lastMercTalkedAboutKilling->status().flags() & SOLDIER_MONSTER ) )
                    {

                    }
                    else if ( lastMercTalkedAboutKilling && ( lastMercTalkedAboutKilling->identity().bodyType() == BLOODCAT ) )
                    {
                        SayBattleSoundFromAnyBodyInSector( BATTLE_SOUND_COOL1 );
                    }
                    else
                    {
                        SayQuoteFromAnyBodyInSector( QUOTE_SECTOR_SAFE );
                    }
                }

                // SANDRO - reset number of enemies here
                memset( &(gTacticalStatus.bNumFoughtInBattle), 0, MAXTEAMS );
            }
            else
            {
                // Change to nothing music...
				#ifdef NEWMUSIC
				GlobalSoundID  = MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalNothing[gbWorldSectorZ];
				if ( MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalNothing[gbWorldSectorZ] != -1 )
					SetMusicModeID( MUSIC_TACTICAL_NOTHING, MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalNothing[gbWorldSectorZ] );
				else
				#endif
                SetMusicMode( MUSIC_TACTICAL_NOTHING );
                // OJW - 20081222 - dont auto bandage if networked
                if (!is_networked && !DedicatedCoopProcessConfigured())
                    ShouldBeginAutoBandage();
            }

            HandleMilitiaStatusInCurrentMapBeforeLoadingNewMap();
            // rftr: dissolve any militia groups in the sector
            DissolveAllMilitiaGroupsInSector( gWorldSectorX, gWorldSectorY );
            //gfStrategicMilitiaChangesMade = TRUE;


            // Loop through all militia and restore them to peaceful status
            SoldierID cnt = gTacticalStatus.Team[ MILITIA_TEAM ].bFirstID;
            for ( ; cnt <= gTacticalStatus.Team[ MILITIA_TEAM ].bLastID; ++cnt )
            {
                pTeamSoldier =
                    GetJa2SoldierRepository().resolve(cnt.i);
                if ( pTeamSoldier->roster().active() && pTeamSoldier->roster().inSector() )
                {
                    pTeamSoldier->aiBehavior().alertStatus() = STATUS_GREEN;
                    CheckForChangingOrders( pTeamSoldier );
                    pTeamSoldier->perception().noiseGrid() = NOWHERE;
                    pTeamSoldier->perception().noiseVolume() = 0;
                    pTeamSoldier->aiBehavior().newSituation() = FALSE;
                    pTeamSoldier->aiBehavior().orders() = STATIONARY;
                    if ( pTeamSoldier->vitals().health() < OKLIFE )
                    {
                        // SANDRO - the insta-healable value for doctor trait check
                        pTeamSoldier->vitals().healableInjury() -= ((OKLIFE - pTeamSoldier->vitals().health()) * 100);
                        if (pTeamSoldier->vitals().healableInjury() < 0)
                            pTeamSoldier->vitals().healableInjury() = 0;

                        pTeamSoldier->vitals().health() = OKLIFE;
                    }

                    pTeamSoldier->vitals().bleeding() = 0; // let's think, the autobandage was done for the militia too
                }
            }
            gTacticalStatus.Team[ MILITIA_TEAM ].bAwareOfOpposition = FALSE;
			// sevenfm: clear aware status for enemy team
			gTacticalStatus.Team[ENEMY_TEAM].bAwareOfOpposition = FALSE;
			// sevenfm: also clear enemy kill counter
			gTacticalStatus.ubArmyGuysKilled = 0;

            // Loop through all civs and restore them to peaceful status
            cnt = gTacticalStatus.Team[ CIV_TEAM ].bFirstID;
            for ( ; cnt <= gTacticalStatus.Team[ CIV_TEAM ].bLastID; ++cnt )
            {
                pTeamSoldier =
                    GetJa2SoldierRepository().resolve(cnt.i);
                if ( pTeamSoldier->roster().active() && pTeamSoldier->roster().inSector() )
                {
                    pTeamSoldier->aiBehavior().alertStatus() = STATUS_GREEN;
                    pTeamSoldier->perception().noiseGrid() = NOWHERE;
                    pTeamSoldier->perception().noiseVolume() = 0;
                    pTeamSoldier->aiBehavior().newSituation() = FALSE;
                    CheckForChangingOrders( pTeamSoldier );
                }
            }
            gTacticalStatus.Team[ CIV_TEAM ].bAwareOfOpposition = FALSE;

        }

        fInterfacePanelDirty = DIRTYLEVEL2;

        if ( gTacticalStatus.bBoxingState == NOT_BOXING ) // if boxing don't do any of this stuff
        {
            SetThisSectorAsPlayerControlled( gWorldSectorX, gWorldSectorY, gbWorldSectorZ, TRUE );
            HandleVictoryInNPCSector( gWorldSectorX, gWorldSectorY,( INT16 ) gbWorldSectorZ );

			LogBattleResults( LOG_VICTORY );

            if ( CheckFact( FACT_FIRST_BATTLE_BEING_FOUGHT, 0 ) )
            {
                // ATE: Need to trigger record for this event .... for NPC scripting
                TriggerNPCRecord( PACOS, 20 );

                // this is our first battle... and we won!
                SetFactTrue( FACT_FIRST_BATTLE_FOUGHT );
                SetFactTrue( FACT_FIRST_BATTLE_WON );
                SetFactFalse( FACT_FIRST_BATTLE_BEING_FOUGHT );
                SetTheFirstBattleSector( (INT16) (gWorldSectorX + gWorldSectorY * MAP_WORLD_X) );
                if ( !GetGameContext().capabilities().isUnfinishedBusiness() )
                {
                    HandleFirstBattleEndingWhileInTown( gWorldSectorX, gWorldSectorY, gbWorldSectorZ, FALSE );
                }
            }
        }

        //Whenever returning TRUE, make sure you clear gfBlitBattleSectorLocator;
        gfBlitBattleSectorLocator = FALSE;
		
        // Kaiden: More UB Reveal All Items after combat code.
        //When all the enemy gets killed, reveal the items they dropped
        //But only if the option is turned ON.
        if(gGameExternalOptions.gfRevealItems)
            RevealAllDroppedEnemyItems();

		// Flugente: in any case, reset creature attack variables
		ResetCreatureAttackVariables();

        // sevenfm: pick up dropped backpacks
        HandleTBPickUpBackpacks(TRUE);

        // sevenfm: switch off radio
		//SwitchOffAllRadio();
		
        // If we are the server, we escape this function at the top if we think the game should still be running
        // hence if we get here the game is over for all clients and we should report it
        if (is_networked && is_server)
            game_over();

        return( TRUE );
    }

    // If we are the server, we escape this function at the top if we think the game should still be running
    // hence if we get here the game is over for all clients and we should report it
    if (is_networked && is_server)
        game_over();

    return( FALSE );
}


void CycleThroughKnownEnemies( BOOLEAN backward )
{
    // static to indicate last position we were at:
    static BOOLEAN      fFirstTime = TRUE;
    static SoldierID    usStartToLook;
    SoldierID           enemy;
    BOOLEAN             fEnemyBehindStartLook = FALSE;
    BOOLEAN             fEnemiesFound = FALSE;

    if ( fFirstTime )
    {
        fFirstTime = FALSE;

		if(backward)
			usStartToLook = TOTAL_SOLDIERS;
		else
            usStartToLook = gTacticalStatus.Team[ gbPlayerNum ].bLastID;

    }

    if (backward)
    {
			for ( enemy = TOTAL_SOLDIERS-1; enemy >= gTacticalStatus.Team[ gbPlayerNum ].bLastID; --enemy )
			{
                TacticalActor* enemySoldier =
                    GetJa2SoldierRepository().resolve(enemy.i);
				// try to find first active, OK enemy
				if ( enemySoldier->roster().active() && enemySoldier->roster().inSector() && !enemySoldier->aiBehavior().neutral() && (enemySoldier->roster().side() != gbPlayerNum) && (enemySoldier->vitals().health() > 0) )
				{
					if ( enemySoldier->awareness().visibility() != -1 )
				{
					fEnemiesFound = TRUE;

					// If we are < ok start, this is the one!
					if ( enemy < usStartToLook )
					{
						usStartToLook = enemy;

						// Locate to!
						//LocateSoldier( pSoldier->identity().id(), 1 );

						//ATE: Change to Slide To...
						SlideTo( enemy, SETANDREMOVEPREVIOUSLOCATOR );
						return;
					}
					else
					{
	                    fEnemyBehindStartLook = TRUE;
					}
				}
			}
		}
    }
	else
    {
        for ( enemy = gTacticalStatus.Team[gbPlayerNum].bLastID; enemy < TOTAL_SOLDIERS; ++enemy )
        {
            TacticalActor* enemySoldier =
                GetJa2SoldierRepository().resolve(enemy.i);
            // try to find first active, OK enemy
            if ( enemySoldier->roster().active() && enemySoldier->roster().inSector() && !enemySoldier->aiBehavior().neutral() && (enemySoldier->roster().side() != gbPlayerNum) && (enemySoldier->vitals().health() > 0) )
            {
                if (enemySoldier->awareness().visibility() != -1)
                {
                    fEnemiesFound = TRUE;

                    // If we are > ok start, this is the one!
                    if (enemy > usStartToLook)
                    {
                        usStartToLook = enemy;

                        // Locate to!
                        //LocateSoldier( pSoldier->identity().id(), 1 );

                        //ATE: Change to Slide To...
                        SlideTo(enemy, SETANDREMOVEPREVIOUSLOCATOR);
                        return;
                    }
                    else
                    {
                        fEnemyBehindStartLook = TRUE;
                    }
                }
            }
        }
    }

    if ( !fEnemiesFound )
    {
        ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, TacticalStr[ NO_ENEMIES_IN_SIGHT_STR ] );
    }

    // If here, we found nobody, but there may be someone behind
    // If to, recurse!
    if ( fEnemyBehindStartLook )
    {
		if( backward )
		{
			usStartToLook = TOTAL_SOLDIERS ;
			CycleThroughKnownEnemies( TRUE );
		}
		else
		{
            usStartToLook = gTacticalStatus.Team[ gbPlayerNum ].bLastID;
            CycleThroughKnownEnemies( );
        }
    }
}


void CycleVisibleEnemies( TacticalActor *pSrcSoldier )
{
    SoldierID       enemy;
    SoldierID       usStartToLook = gTacticalStatus.Team[ gbPlayerNum ].bLastID;

    for ( enemy = gTacticalStatus.Team[ gbPlayerNum ].bLastID; enemy < TOTAL_SOLDIERS; ++enemy )
    {
        TacticalActor* enemySoldier =
            GetJa2SoldierRepository().resolve(enemy.i);
        // try to find first active, OK enemy
        if ( enemySoldier->roster().active() && enemySoldier->roster().inSector() && !enemySoldier->aiBehavior().neutral() && (enemySoldier->roster().side() != gbPlayerNum) && (enemySoldier->vitals().health() > 0) )
        {
            if ( pSrcSoldier->awareness().opponentKnowledge()[ enemy ] == SEEN_CURRENTLY   )
            {
                // If we are > ok start, this is the one!
                if ( enemy > pSrcSoldier->uiPresentation().lastEnemyCycled() )
                {
                    pSrcSoldier->uiPresentation().lastEnemyCycled() = enemy;

                    //ATE: Change to Slide To...
                    SlideTo( enemy, SETANDREMOVEPREVIOUSLOCATOR );

                    ChangeInterfaceLevel( enemySoldier->position().level() );
                    return;
                }
            }
        }
    }

    // If here.. reset to zero...
    pSrcSoldier->uiPresentation().lastEnemyCycled() = 0;


    usStartToLook = gTacticalStatus.Team[ gbPlayerNum ].bLastID;
    for ( enemy = gTacticalStatus.Team[ gbPlayerNum ].bLastID; enemy < TOTAL_SOLDIERS; ++enemy )
    {
        TacticalActor* enemySoldier =
            GetJa2SoldierRepository().resolve(enemy.i);
        // try to find first active, OK enemy
        if (enemySoldier->roster().active() && enemySoldier->roster().inSector() && !enemySoldier->aiBehavior().neutral() && (enemySoldier->roster().side() != gbPlayerNum) && (enemySoldier->vitals().health() > 0) )
        {
            if ( pSrcSoldier->awareness().opponentKnowledge()[ enemy ] == SEEN_CURRENTLY   )
            {

                // If we are > ok start, this is the one!
                if ( enemy > pSrcSoldier->uiPresentation().lastEnemyCycled() )
                {
                    pSrcSoldier->uiPresentation().lastEnemyCycled() = enemy;

                    //ATE: Change to Slide To...
                    SlideTo(enemy, SETANDREMOVEPREVIOUSLOCATOR );

                    ChangeInterfaceLevel( enemySoldier->position().level() );
                    return;
                }
            }
        }
    }
}

void CycleVisibleEnemiesBackward( TacticalActor *pSrcSoldier )
{
    SoldierID   enemy;
    SoldierID   usStartToLook = gTacticalStatus.Team[ gbPlayerNum ].bLastID;

	for ( enemy = TOTAL_SOLDIERS-1; enemy >= gTacticalStatus.Team[ gbPlayerNum ].bLastID ; --enemy )
    {
        TacticalActor* enemySoldier =
            GetJa2SoldierRepository().resolve(enemy.i);
        // try to find first active, OK enemy
        if ( enemySoldier->roster().active() && enemySoldier->roster().inSector() && !enemySoldier->aiBehavior().neutral() && (enemySoldier->roster().side() != gbPlayerNum) && (enemySoldier->vitals().health() > 0) )
        {
            if ( pSrcSoldier->awareness().opponentKnowledge()[ enemy ] == SEEN_CURRENTLY   )
            {
                // If we are > ok start, this is the one!
                if ( enemy < pSrcSoldier->uiPresentation().lastEnemyCycled() )
                {
                    pSrcSoldier->uiPresentation().lastEnemyCycled() = enemy;

                    //ATE: Change to Slide To...
                    SlideTo( enemy, SETANDREMOVEPREVIOUSLOCATOR );

                    ChangeInterfaceLevel( enemySoldier->position().level() );
                    return;
                }
            }
        }
    }

    // If here.. reset to max
    pSrcSoldier->uiPresentation().lastEnemyCycled() = TOTAL_SOLDIERS;


    usStartToLook = gTacticalStatus.Team[ gbPlayerNum ].bLastID;
	for ( enemy = TOTAL_SOLDIERS-1; enemy >= gTacticalStatus.Team[ gbPlayerNum ].bLastID; --enemy )
    {
        TacticalActor* enemySoldier =
            GetJa2SoldierRepository().resolve(enemy.i);
        // try to find first active, OK enemy
        if ( enemySoldier->roster().active() && enemySoldier->roster().inSector() && !enemySoldier->aiBehavior().neutral() && (enemySoldier->roster().side() != gbPlayerNum) && (enemySoldier->vitals().health() > 0) )
        {
            if ( pSrcSoldier->awareness().opponentKnowledge()[ enemy ] == SEEN_CURRENTLY   )
            {

                // If we are > ok start, this is the one!
                if ( enemy < pSrcSoldier->uiPresentation().lastEnemyCycled() )
                {
                    pSrcSoldier->uiPresentation().lastEnemyCycled() = enemy;

                    //ATE: Change to Slide To...
                    SlideTo( enemy, SETANDREMOVEPREVIOUSLOCATOR );

                    ChangeInterfaceLevel( enemySoldier->position().level() );
                    return;
                }
            }
        }
    }
}

UINT32 CountNonVehiclesOnPlayerTeam( )
{
    TacticalActor *pSoldier;
    UINT32      bNumber = 0;

    for ( SoldierID cnt = gTacticalStatus.Team[ gbPlayerNum ].bFirstID; cnt <= gTacticalStatus.Team[ gbPlayerNum ].bLastID; ++cnt )
    {
        pSoldier = GetJa2SoldierRepository().resolve(cnt.i);
        if ( pSoldier->roster().active() && !(pSoldier->status().flags() & SOLDIER_VEHICLE ) )
        {
            bNumber++;
        }
    }

    return( bNumber );
}


BOOLEAN PlayerTeamFull( )
{
    // last ID for the player team is 19, so long as we have at most 17 non-vehicles...
    if ( CountNonVehiclesOnPlayerTeam() < OUR_TEAM_SIZE_NO_VEHICLE /*gTacticalStatus.Team[ gbPlayerNum ].bLastID - 2*/ )
    {
        return( FALSE );
    }

    return( TRUE );
}

UINT16 NumPCsInSector( )
{
    TacticalActor *pTeamSoldier;
    UINT32              cnt = 0;
    UINT16               ubNumPlayers = 0;

    // Check if the battle is won!
    // Loop through all mercs and make go
    for ( cnt = 0; cnt < Ja2ActiveTacticalActorSlotCount(); cnt++ )
    {
        pTeamSoldier =
            ResolveJa2ActiveTacticalActorSlot(cnt);
        if ( pTeamSoldier )
        {
            if ( pTeamSoldier->roster().team() == gbPlayerNum && pTeamSoldier->vitals().health() > 0 )
            {
                ubNumPlayers++;
            }
        }
    }

    return( ubNumPlayers );

}


UINT16 NumEnemyInSector( )
{
    TacticalActor *pTeamSoldier;
    INT32               cnt = 0;
    UINT16               ubNumEnemies = 0;
    Ja2SoldierRepository& soldiers = GetJa2SoldierRepository();

    // Check if the battle is won!
    // Loop through all mercs and make go
    for ( cnt = 0; cnt < soldiers.capacity(); ++cnt )
    {
        pTeamSoldier = &soldiers.record(cnt);
        if ( pTeamSoldier->roster().active() && pTeamSoldier->roster().inSector() && pTeamSoldier->vitals().health() > 0 )
        {
            // Checkf for any more bacguys
            if ( !pTeamSoldier->aiBehavior().neutral() && (pTeamSoldier->roster().side() != 0 ) )
            {
                ubNumEnemies++;
            }
        }
    }

    return( ubNumEnemies );

}

UINT16 NumZombiesInSector( )
{
    TacticalActor *pTeamSoldier;
    INT32 cnt = 0;
    UINT16 ubNumZombies = 0;
    Ja2SoldierRepository& soldiers = GetJa2SoldierRepository();

    for ( cnt = 0; cnt < soldiers.capacity(); ++cnt )
    {
        pTeamSoldier = &soldiers.record(cnt);
        if ( pTeamSoldier->roster().active() && pTeamSoldier->roster().inSector() && pTeamSoldier->vitals().health() > 0 )
        {
            if ( TacticalActorConditions::isZombie(*pTeamSoldier) )
            {
                ++ubNumZombies;
            }
        }
    }

    return( ubNumZombies );
}

UINT16 NumEnemyInSectorExceptCreatures()
{
    TacticalActor *pTeamSoldier;
    INT32 cnt = 0;
    UINT16 ubNumEnemies = 0;
    Ja2SoldierRepository& soldiers = GetJa2SoldierRepository();

    // Check if the battle is won!
    // Loop through all mercs and make go
    for ( cnt = 0; cnt < soldiers.capacity(); ++cnt )
    {
        pTeamSoldier = &soldiers.record(cnt);
        if ( pTeamSoldier->roster().active() && pTeamSoldier->roster().inSector() && pTeamSoldier->vitals().health() > 0 && pTeamSoldier->roster().team() != CREATURE_TEAM )
        {
            // Checkf for any more bacguys
            if ( !pTeamSoldier->aiBehavior().neutral() && (pTeamSoldier->roster().side() != 0 ) )
            {
                ubNumEnemies++;
            }
        }
    }

    return( ubNumEnemies );

}


UINT16 NumEnemyInSectorNotDeadOrDying( )
{
    TacticalActor *pTeamSoldier;
    INT32 cnt = 0;
    UINT16 ubNumEnemies = 0;
    Ja2SoldierRepository& soldiers = GetJa2SoldierRepository();

    // Check if the battle is won!
    // Loop through all mercs and make go
    for ( cnt = 0; cnt < soldiers.capacity(); ++cnt )
    {
        pTeamSoldier = &soldiers.record(cnt);
        // Kill those not already dead.,...
        if ( pTeamSoldier->roster().active() && pTeamSoldier->roster().inSector() )
        {
            // For sure for flag thet they are dead is not set
            if ( !( pTeamSoldier->status().flags() & SOLDIER_DEAD ) )
            {
                // Also, we want to pick up unconcious guys as NOT being capable,
                // but we want to make sure we don't get those ones that are in the
                // process of dying
                if ( pTeamSoldier->vitals().health() >= OKLIFE )
                {
                    // Check for any more badguys
                    if ( !pTeamSoldier->aiBehavior().neutral() && (pTeamSoldier->roster().side() != 0 ) )
                    {
                        ubNumEnemies++;
                    }
                }
            }
        }
    }

    return( ubNumEnemies );

}

UINT16 NumBloodcatsInSectorNotDeadOrDying( )
{
    TacticalActor *pTeamSoldier;
    INT32 cnt = 0;
    UINT16 ubNumEnemies = 0;
    Ja2SoldierRepository& soldiers = GetJa2SoldierRepository();

    // Check if the battle is won!
    // Loop through all mercs and make go
    for ( cnt = 0; cnt < soldiers.capacity(); ++cnt )
    {
        pTeamSoldier = &soldiers.record(cnt);
        // Kill those not already dead.,...
        if ( pTeamSoldier->roster().active() && pTeamSoldier->roster().inSector() )
        {
            if ( pTeamSoldier->identity().bodyType() == BLOODCAT )
            {
                // For sure for flag thet they are dead is not set
                if ( !( pTeamSoldier->status().flags() & SOLDIER_DEAD ) )
                {
                    // Also, we want to pick up unconcious guys as NOT being capable,
                    // but we want to make sure we don't get those ones that are in the
                    // process of dying
                    if ( pTeamSoldier->vitals().health() >= OKLIFE )
                    {
                        // Check for any more badguys
                        if ( !pTeamSoldier->aiBehavior().neutral() && (pTeamSoldier->roster().side() != 0 ) )
                        {
                            ubNumEnemies++;
                        }
                    }
                }
            }
        }
    }

    return( ubNumEnemies );

}


UINT16 NumCapableEnemyInSector( )
{
    TacticalActor *pTeamSoldier;
    INT32 cnt = 0;
    UINT16 ubNumEnemies = 0;
    Ja2SoldierRepository& soldiers = GetJa2SoldierRepository();

    // Check if the battle is won!
    // Loop through all mercs and make go
    for ( cnt = 0; cnt < soldiers.capacity(); ++cnt )
    {
        pTeamSoldier = &soldiers.record(cnt);
        // Kill those not already dead.,...
        if ( pTeamSoldier->roster().active() && pTeamSoldier->roster().inSector() )
        {
            // For sure for flag thet they are dead is not set
            if ( !( pTeamSoldier->status().flags() & SOLDIER_DEAD ) )
            {
                // Also, we want to pick up unconcious guys as NOT being capable,
                // but we want to make sure we don't get those ones that are in the
                // process of dying
                if ( pTeamSoldier->vitals().health() < OKLIFE && pTeamSoldier->vitals().health() != 0 )
                {

                }
                else
                {
                    // Flugente: captured soldiers also do not count
                    if ( pTeamSoldier->featureFlags().primaryFlags() & SOLDIER_POW )
                        continue;

                    // Check for any more badguys
                    if ( !pTeamSoldier->aiBehavior().neutral() && (pTeamSoldier->roster().side() != 0 ) )
                    {
                        ubNumEnemies++;
                    }
                }
            }
        }
    }

    return( ubNumEnemies );

}


BOOLEAN CheckForLosingEndOfBattle( )
{
    TacticalActor *pTeamSoldier;
    UINT16      bNumDead = 0, bNumNotOK = 0, bNumInBattle = 0, bNumNotOKRealMercs = 0;
    BOOLEAN     fMadeCorpse;
    BOOLEAN     fDoCapture = FALSE;
    BOOLEAN     fOnlyEPCsLeft = TRUE;
    BOOLEAN     fMilitiaInSector = FALSE;


    // ATE: Check for MILITIA - we won't lose if we have some.....
    SoldierID cnt = gTacticalStatus.Team[ MILITIA_TEAM ].bFirstID;
    for ( ; cnt <= gTacticalStatus.Team[ MILITIA_TEAM ].bLastID; ++cnt )
    {
        pTeamSoldier = GetJa2SoldierRepository().resolve(cnt.i);
        if ( pTeamSoldier->roster().active() && pTeamSoldier->roster().inSector() && pTeamSoldier->roster().side() == gbPlayerNum )
        {
            if ( pTeamSoldier->vitals().health() >= OKLIFE )
            {
                // We have at least one poor guy who will still fight....
                // we have not lost ( yet )!
                fMilitiaInSector = TRUE;
            }
        }
    }


    // IF IT'S THE SELECTED GUY, MAKE ANOTHER SELECTED!
    cnt = gTacticalStatus.Team[ gbPlayerNum ].bFirstID;

    // look for all mercs on the same team,
    for ( ; cnt <= gTacticalStatus.Team[ gbPlayerNum ].bLastID; ++cnt )
    {
        pTeamSoldier = GetJa2SoldierRepository().resolve(cnt.i);
        // Are we active and in sector.....
        // Prisoners who wait here for their rescue do not fight: a rescue that fails
        // is lost with them still standing in their cells.
        if ( pTeamSoldier->roster().active() && pTeamSoldier->roster().inSector() && !( pTeamSoldier->status().flags() & SOLDIER_VEHICLE ) &&
             pTeamSoldier->assignment().current() != ASSIGNMENT_POW )
        {
            bNumInBattle++;

            if ( pTeamSoldier->vitals().health() == 0 )
            {
                bNumDead++;
            }
            else if ( pTeamSoldier->vitals().health() < OKLIFE )
            {
                bNumNotOK++;

                if ( !AM_AN_EPC( pTeamSoldier ) && !AM_A_ROBOT( pTeamSoldier ) )
                {
                    bNumNotOKRealMercs++;
                }
            }
            else
            {
                if ( !AM_A_ROBOT( pTeamSoldier ) || !AM_AN_EPC( pTeamSoldier ) )
                {
                    fOnlyEPCsLeft = FALSE;
                }
            }
        }
    }


    // OK< check ALL in battle, if that matches SUM of dead, incompacitated, we're done!
    if ( ( bNumDead + bNumNotOK ) == bNumInBattle || fOnlyEPCsLeft )
    {
        // Are there militia in sector?
        if ( fMilitiaInSector )
        {
            if( GetCurrentScreen() != AUTORESOLVE_SCREEN )
            {
                // A dedicated co-op server has nobody to click through the autoresolve
                // screen: the militia fight on here, and the server passes the players'
                // turns until they win or fall.
                // When they win, nobody is lost: the mercs only lie there.
                if ( DedicatedCoopProcessConfigured() )
                    return( FALSE );

                // if here, check if we should autoresolve.
                // if we have at least one guy unconscious, call below function...
                if ( HandlePotentialBringUpAutoresolveToFinishBattle(  gWorldSectorX, gWorldSectorY, gbWorldSectorZ  ) )
                {
                    // return false here as we are autoresolving...
                    return( FALSE );
                }
            }
            else
            {
                return( FALSE );
            }
        }


        // Bring up box if we have ANY guy incompaciteded.....
        if ( bNumDead != bNumInBattle )
        {
            // If we get captured...
            // Your unconscious mercs are captured!

            // Check if we should get captured....
            if ( bNumNotOKRealMercs < 4 && bNumNotOKRealMercs > 1 )
            {
                // Check if any enemies exist....
                if ( GetTacticalTeamMenInSector( ENEMY_TEAM ) > 0 )
                {
                    //if( GetWorldDay() > STARTDAY_ALLOW_PLAYER_CAPTURE_FOR_RESCUE && !( gStrategicStatus.uiFlags & STRATEGIC_PLAYER_CAPTURED_FOR_RESCUE ))
                    {
						if ( !GetGameContext().capabilities().isUnfinishedBusiness() &&
						     ( gubQuest[ QUEST_HELD_IN_ALMA ] == QUESTNOTSTARTED ||
						       gubQuest[QUEST_HELD_IN_TIXA] == QUESTNOTSTARTED ||
						       gubQuest[ QUEST_INTERROGATION ] == QUESTNOTSTARTED ) )
                        {
                            fDoCapture = TRUE;
                            // CJC Dec 1 2002: fix capture sequences
                            BeginCaptureSquence();
                        }
                    }
                }
            }

            gfKillingGuysForLosingBattle = TRUE;

            // KIll them now...
            // IF IT'S THE SELECTED GUY, MAKE ANOTHER SELECTED!
            cnt = gTacticalStatus.Team[ gbPlayerNum ].bFirstID;

            for ( ; cnt <= gTacticalStatus.Team[ gbPlayerNum ].bLastID; ++cnt )
            {
                pTeamSoldier =
                    GetJa2SoldierRepository().resolve(cnt.i);
                // Are we active and in sector.....
                if ( pTeamSoldier->roster().active() && pTeamSoldier->roster().inSector() &&
                     pTeamSoldier->assignment().current() != ASSIGNMENT_POW )
                {
                    if ( pTeamSoldier->vitals().health() != 0 && pTeamSoldier->vitals().health() < OKLIFE || AM_AN_EPC( pTeamSoldier ) || AM_A_ROBOT( pTeamSoldier ) )
                    {
                        // Captured EPCs or ROBOTS will be kiiled in capture routine....
                        if ( !fDoCapture )
                        {
                            // Kill!
                            pTeamSoldier->vitals().health() = 0;

                            HandleSoldierDeath( pTeamSoldier, &fMadeCorpse );

                            //HandlePlayerTeamMemberDeath( pTeamSoldier );
                            // Make corpse..
                            //TurnSoldierIntoCorpse( pTeamSoldier, TRUE, TRUE );
                        }
                    }

                    // ATE: if we are told to do capture....
                    if ( pTeamSoldier->vitals().health() != 0 && fDoCapture )
                    {
                        EnemyCapturesPlayerSoldier( pTeamSoldier );
                    }

                }
            }

            gfKillingGuysForLosingBattle = FALSE;

            // WANNE - MP: Only do special scenes (capture, ...) in a single player game
            if (!is_networked)
            {
                if ( fDoCapture )
                {
                    EndCaptureSequence( );
                    SetCustomizableTimerCallbackAndDelay( 3000, CaptureTimerCallback, FALSE );
                }
                else
                {
                    SetCustomizableTimerCallbackAndDelay( 10000, DeathTimerCallback, FALSE );
                }
            }
        }
        return( TRUE );
    }

    return( FALSE );
}


BOOLEAN KillIncompacitatedEnemyInSector( )
{
    TacticalActor *pTeamSoldier;
    INT32               cnt = 0;
    BOOLEAN         fReturnVal = FALSE;
    Ja2SoldierRepository& soldiers = GetJa2SoldierRepository();

    // Check if the battle is won!
    // Loop through all mercs and make go
    for ( cnt = 0; cnt < soldiers.capacity(); ++cnt )
    {
        pTeamSoldier = &soldiers.record(cnt);
        if ( pTeamSoldier->roster().active() && pTeamSoldier->roster().inSector() && pTeamSoldier->vitals().health() < OKLIFE && !( pTeamSoldier->status().flags() & SOLDIER_DEAD ) )
        {
            // Checkf for any more bacguys
            if ( !pTeamSoldier->aiBehavior().neutral() && (pTeamSoldier->roster().side() != gbPlayerNum ) )
            {
                // KIll......
                // SANDRO - if the soldier is bleeding out, consider this damage as done by the last attacker
                SoldierID usAttacker = NOBODY;
                if ( pTeamSoldier->combatResult().currentAttacker() != NOBODY )
                    usAttacker = pTeamSoldier->combatResult().currentAttacker();
                else if ( pTeamSoldier->combatResult().previousAttacker() != NOBODY )
                    usAttacker = pTeamSoldier->combatResult().previousAttacker();
                else if ( pTeamSoldier->combatResult().earlierAttacker() != NOBODY )
                    usAttacker = pTeamSoldier->combatResult().earlierAttacker();

                TacticalActorDamageResolution::takeDamage(*pTeamSoldier,  ANIM_CROUCH, pTeamSoldier->vitals().health(), 100, TAKE_DAMAGE_BLOODLOSS, usAttacker, NOWHERE, 0, TRUE );

                fReturnVal = TRUE;
            }
        }
    }
    return( fReturnVal );
}


// The same for the players' own militia once a battle is lost. Stock hands the
// fallen to its autoresolve screen, which a dedicated server cannot show: the
// sector was then never left and the server stopped.
BOOLEAN KillIncapacitatedMilitiaInSector( )
{
    BOOLEAN fReturnVal = FALSE;
    const BOOLEAN fKilling = gfKillingGuysForLosingBattle;
    gfKillingGuysForLosingBattle = TRUE; // their deaths do not end the battle again
    for ( SoldierID cnt = gTacticalStatus.Team[ MILITIA_TEAM ].bFirstID; cnt <= gTacticalStatus.Team[ MILITIA_TEAM ].bLastID; ++cnt )
    {
        TacticalActor* const pMilitia = GetJa2SoldierRepository().resolve(cnt);
        if ( pMilitia && pMilitia->roster().active() && pMilitia->roster().inSector() && pMilitia->roster().side() == gbPlayerNum &&
             pMilitia->vitals().health() > 0 && pMilitia->vitals().health() < OKLIFE )
        {
            TacticalActorDamageResolution::takeDamage(*pMilitia, ANIM_CROUCH, pMilitia->vitals().health(), 100, TAKE_DAMAGE_BLOODLOSS, NOBODY, NOWHERE, 0, TRUE );
            fReturnVal = TRUE;
        }
    }
    gfKillingGuysForLosingBattle = fKilling;
    return( fReturnVal );
}


static BOOLEAN AttackOnGroupWitnessed( TacticalActor * pSoldier, TacticalActor * pTarget )
{
    UINT32                  uiSlot;
    TacticalActor *       pGroupMember;

    // look for all group members... rebels could be on the civ team or ours!
    for ( uiSlot = 0; uiSlot < Ja2ActiveTacticalActorSlotCount(); uiSlot++ )
    {
        pGroupMember = ResolveJa2ActiveTacticalActorSlot(uiSlot);
        if (pGroupMember && (pGroupMember->roster().civilianGroup() == pTarget->roster().civilianGroup()) && pGroupMember != pTarget)
        {
            if (pGroupMember->awareness().opponentKnowledge()[pSoldier->identity().id()] == SEEN_CURRENTLY || pGroupMember->awareness().opponentKnowledge()[pTarget->identity().id()] == SEEN_CURRENTLY)
            {
                return( TRUE );
            }
            if ( SpacesAway( pGroupMember->position().gridNo(), pSoldier->position().gridNo() ) < 12 || SpacesAway( pGroupMember->position().gridNo(), pTarget->position().gridNo() ) < 12 )
            {
                return( TRUE );
            }
        }
    }

    return( FALSE );
}

INT8 CalcSuppressionTolerance( TacticalActor * pSoldier )
{
    INT8 bTolerance;

    // Calculate basic tolerance value
	if (gGameExternalOptions.fNewSuppressionCode)
	{
		// limit base tolerance to 75% when having max morale and experience level
		// calculate tolerance as percent of max tolerance from INI
		bTolerance = gGameExternalOptions.ubSuppressionToleranceMax * (100 + pSoldier->morale().morale() + 10 * EffectiveExpLevel(pSoldier, TRUE)) / 400;
	}
	else
	{
		bTolerance = pSoldier->statistics().experienceLevel() * 2;
		if (pSoldier->status().flags() & SOLDIER_PC)
		{
			// give +1 for every 10% morale from 50, for a maximum bonus/penalty of 5.
			bTolerance += (pSoldier->morale().morale() - 50) / 10;
		}
		else
		{
			// give +2 for every morale category from normal, for a max change of 4
			bTolerance += (pSoldier->morale().aiMorale() - MORALE_NORMAL) * 2;
		}
	}    

    if ( pSoldier->identity().profile() != NO_PROFILE )
    {
        // SANDRO - check for character traits
        if ( gGameOptions.fNewTraitSystem )
        {
			if ( DoesMercHavePersonality( pSoldier, CHAR_TRAIT_INTELLECTUAL ) )
                bTolerance += -2;
			else if ( DoesMercHavePersonality( pSoldier, CHAR_TRAIT_DAUNTLESS ) )
                bTolerance += 2;
        }
        else
        {
            // change tolerance based on attitude
            switch ( gMercProfiles[ pSoldier->identity().profile() ].bAttitude )
            {
                case ATT_AGGRESSIVE:
                    bTolerance += 2;
                    break;
                case ATT_COWARD:
                    bTolerance += -2;
                    break;
                default:
                    break;
            }
        }
    }
    else
    {
        // generic NPC/civvie; change tolerance based on attitude
        switch ( pSoldier->aiBehavior().attitude() )
        {
            case BRAVESOLO:
            case BRAVEAID:
                bTolerance +=   2;
                break;
            case AGGRESSIVE:
                bTolerance +=   1;
                break;
            case DEFENSIVE:
                bTolerance += -1;
                break;
            default:
                break;
        }
    }

    // HEADROCK HAM 3.2: This is actually a feature from HAM 2.9. It adds bonuses/penalties for nearby friends.
	// sevenfm: disabled with new code as nearby friends should help morale which affects base tolerance
	if (gGameExternalOptions.fFriendliesAffectTolerance)
    {
		if (gGameExternalOptions.fNewSuppressionCode)
			bTolerance += CheckStatusNearbyFriendliesSimple(pSoldier);
		else
			bTolerance += CheckStatusNearbyFriendlies( pSoldier );
    }

    // HEADROCK HAM 3.3: Moving rapidly makes one less prone to suppression.
    if (gGameExternalOptions.ubTilesMovedPerBonusTolerancePoint > 0)
    {
        bTolerance += pSoldier->movementMetrics().tilesMoved() /
            gGameExternalOptions.ubTilesMovedPerBonusTolerancePoint;
    }

    // HEADROCK HAM 3.6: This value has moved here. It reduces tolerance if the character is massively shocked.
    if (gGameExternalOptions.ubCowerEffectOnSuppression != 0)
    {
        if (CalcEffectiveShockLevel( pSoldier ) > bTolerance)
        {
            bTolerance -= gGameExternalOptions.ubCowerEffectOnSuppression;
        }
    }

    // SANDRO - STOMP traits - squadleader's bonus to suppression tolerance
	// sevenfm: disabled as EffectiveExpLevel and morale bonus also affect tolerance
	if (!gGameExternalOptions.fNewSuppressionCode &&
		gGameOptions.fNewTraitSystem && 
		IS_MERC_BODY_TYPE(pSoldier) && 
		(pSoldier->roster().team() == ENEMY_TEAM || pSoldier->roster().team() == MILITIA_TEAM || pSoldier->roster().team() == gbPlayerNum) )
    {
        UINT8 ubNumberOfSL = GetSquadleadersCountInVicinity( pSoldier, FALSE, FALSE );
        // Also take ourselves into account
        if ((ubNumberOfSL < gSkillTraitValues.ubSLMaxBonuses) && HAS_SKILL_TRAIT( pSoldier, SQUADLEADER_NT ))
        {
            // Flugente: This seems wrong. gSkillTraitValues.ubSLMaxBonuses should be the upper, not lower bound of squadleasders...
            //ubNumberOfSL = max( gSkillTraitValues.ubSLMaxBonuses, (ubNumberOfSL + NUM_SKILL_TRAITS( pSoldier, SQUADLEADER_NT )) );
            ubNumberOfSL = min( gSkillTraitValues.ubSLMaxBonuses, (ubNumberOfSL + NUM_SKILL_TRAITS( pSoldier, SQUADLEADER_NT )) );
        }
        bTolerance += (bTolerance * gSkillTraitValues.ubSLOverallSuppresionBonusPercent * ubNumberOfSL / 100);
    }

	// sevenfm: make sure bTolerance is not negative before next calculation
	bTolerance = max(bTolerance, 0);

	// Flugente: add personal bonus to suppression tolerance
	// sevenfm: apply in HandleSuppressionFire to AP loss instead
	if (!gGameExternalOptions.fNewSuppressionCode)
		bTolerance = (bTolerance * (100 + TacticalActorModifiers::suppressionResistanceBonus(*pSoldier) ) / 100);

    bTolerance = max(bTolerance, gGameExternalOptions.ubSuppressionToleranceMin);
    bTolerance = min(bTolerance, gGameExternalOptions.ubSuppressionToleranceMax);

    return( bTolerance );
}

extern void IncrementWatchedLoc(UINT16 ubID, INT32 sGridNo, INT8 bLevel);

static void HandleSuppressionFire( SoldierID ubTargetedMerc, SoldierID ubCausedAttacker )
{
    ///////////////////////////////////////////////////////////////////////////////
    // 
    // HEADROCK HAM B2: This entire function has been completely revamped.
    // HEADROCK HAM 3.5: Revamped again.
    //
    ///////////////////////////////////////////////////////////////////////////////

    // This function runs after very attack is completed. It calculates the number
    // of "Suppression Points" any character has received during the attack, and
    // inflicts various penalties accordingly.
    // The most important result of this function is AP loss.

    //INT8 SUPPRESSION_AP_LIMIT = gGameExternalOptions.iMinAPLimitFromSuppression;
    INT8		bTolerance;
    INT32		sClosestOpponent, sClosestOppLoc;
	INT16 		sPointsLost;
	UINT8		ubNewStance;
    UINT32		uiLoop;
    UINT8		ubLoop2;
    BOOLEAN		fCower=FALSE;
    TacticalActor *pSoldier;
	TacticalActor *pAttacker = NULL;

    // APBPConstants.INI
    UINT16 usLimitSuppressionAPsLostPerAttack = APBPConstants[AP_MAX_SUPPRESSED];
    UINT16 usLimitSuppressionAPsLostPerTurn = APBPConstants[AP_MAX_TURN_SUPPRESSED];

    ////////////////////////////////////////////////////////////////////////////////////////////////////
    // SANDRO - modify suppression effectiveness based on weapon caliber (i.e. damage)
    INT16 sFinalSuppressionEffectiveness = gGameExternalOptions.sSuppressionEffectiveness;
	pAttacker = GetJa2SoldierRepository().resolve(ubCausedAttacker.i);
	if (pAttacker && pAttacker->inventory()[pAttacker->attackSelection().hand()].exists() && Item[pAttacker->inventory()[pAttacker->attackSelection().hand()].usItem].usItemClass == IC_GUN)
    {
		OBJECTTYPE *pWeapon = &pAttacker->inventory()[pAttacker->attackSelection().hand()];
		UINT8 ubDamage = GetBasicDamage(pWeapon);
		UINT8 ubAmmoType = (*pWeapon)[0]->data.gun.ubGunAmmoType;
		UINT8 ubBullets = AmmoTypes[ubAmmoType].numberOfBullets;

		// sevenfm: for shotgun, modify damage for pellets
		if (ubBullets > 1)
		{
			ubDamage = ubDamage * AmmoTypes[ubAmmoType].multipleBulletDamageMultiplier / max(1, AmmoTypes[ubAmmoType].multipleBulletDamageDivisor);
		}

        // +1% per point above 20 impact
        if ( ubDamage > 20 )
        {
            sFinalSuppressionEffectiveness += (ubDamage - 20);

            // +2% per point above 30 impact
            if ( ubDamage > 30 )
            {
                sFinalSuppressionEffectiveness += (ubDamage - 30);

                // +3% per point above 40 impact
                if ( ubDamage > 40 )
                {
                    sFinalSuppressionEffectiveness += (ubDamage - 40);

                    // +4% per point above 50 impact, some crazy gun here
                    if ( ubDamage > 50 )
                    {
                        sFinalSuppressionEffectiveness += (ubDamage - 50);
                    }
                }
            }
        }

        // add a small bonus to effectiveness based on weapon loudness
		UINT8 ubGunVolume = Weapon[pAttacker->inventory()[pAttacker->attackSelection().hand()].usItem].ubAttackVolume;
		ubGunVolume = __max(1, (ubGunVolume * GetPercentNoiseVolume(TacticalActorEquipment::usedWeapon(*pAttacker, &pAttacker->inventory()[pAttacker->attackSelection().hand()]))) / 100);
        if ( ubGunVolume >= 50 )
        {
            if ( ubGunVolume < 70 ) // up to 5%
                sFinalSuppressionEffectiveness += ((ubGunVolume - 50)/4);
            else if ( ubGunVolume < 85 ) // 5% to 10%
                sFinalSuppressionEffectiveness += (5 + (ubGunVolume - 70)/3);
            else // 10% to 25% (extremely noisy weaponry)
                sFinalSuppressionEffectiveness += (10 + (ubGunVolume - 85));
        }
    }

	// remember effectiveness at this point before modifying it depending on target's team
	INT16 sFinalShooterDependentEffectiveness = sFinalSuppressionEffectiveness;

    ////////////////////////////////////////////////////////////////////////////////////////////////////

    // Loop through every character.
    for (uiLoop = 0; uiLoop < Ja2ActiveTacticalActorSlotCount(); ++uiLoop )
    {
        DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String(
            "HandleSuppressionFire: loop = %u, numslots = %u ",
            static_cast<unsigned>(uiLoop),
            static_cast<unsigned>(
                Ja2ActiveTacticalActorSlotCount())));
        pSoldier = ResolveJa2ActiveTacticalActorSlot(uiLoop);

        // Flugente: zombies do not receive any suppression at all!
        if ( pSoldier != NULL && TacticalActorConditions::isZombie(*pSoldier) )
            continue;

        // Has this character received any Suppression Points since the last attack?
        // HEADROCK: Suppression Points accumulate by bullets flying near the character. It includes
        // friendly fire at a certain distance. As of HAM 3.2, it also happens with nearby explosions.
        // The number of points accumulated resets to 0 at the end of this function.

        if (pSoldier && IS_MERC_BODY_TYPE( pSoldier) && pSoldier->vitals().health() >= OKLIFE && pSoldier->suppression().points() > 0)
        {
            DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("HandleSuppressionFire: soldier id = %d, life = %d, suppression points = %d",pSoldier->identity().id(),pSoldier->vitals().health(), pSoldier->suppression().points()));
            DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("HandleSuppressionFire: calc suppression tolerance"));

			// sevenfm: set attack spot as watched location
			if (pAttacker && pSoldier->roster().team() == ENEMY_TEAM && !TileIsOutOfBounds(pAttacker->position().gridNo()))
			{
				IncrementWatchedLoc(pSoldier->identity().id(), pAttacker->position().gridNo(), pAttacker->position().level());
			}

			// sevenfm: alert enemy team
			if (pSoldier->roster().team() == ENEMY_TEAM)
			{
				pSoldier->aiBehavior().alertStatus() = max(pSoldier->aiBehavior().alertStatus(), STATUS_RED);
				//CheckForChangingOrders(pSoldier);
			}

            // Calculate the character's tolerance to suppression. Helps reduce the severity of the penalties inflicted
            // during this function.
            bTolerance = CalcSuppressionTolerance( pSoldier );

            // This formula gives a linear increase in AP loss relative to Suppression Points. The most Suppression
            // Points we have, the most APs we're going to lose. Tolerance mitigates this by making the graph angle
            // more shallow. 
            // The relation between AP Loss and Suppression Points is LINEAR.
            sPointsLost = ( ( (pSoldier->suppression().points() * APBPConstants[AP_SUPPRESSION_MOD]) / (bTolerance + 6) ) * 2 + 1 ) / 2;

            // Flugente: added ini options for suppression effectiveness for player team and everybody else
            if ( pSoldier->roster().team() == gbPlayerNum )
                sFinalSuppressionEffectiveness = sFinalShooterDependentEffectiveness * gGameExternalOptions.usSuppressionEffectivenessPlayer / 100;
            else 
                sFinalSuppressionEffectiveness = sFinalShooterDependentEffectiveness * gGameExternalOptions.usSuppressionEffectivenessAI / 100;

            // INI-Controlled intensity. SuppressionEffectiveness acts as a percentage applied to the number of lost APs. 
            // To turn off the entire Suppression system, simply set the INI value to 0. (0% AP Loss)
            // The default is obviously 100%. You can increase or decrease it, at will.
            // PLEASE NOTE that AP loss governs ALL OTHER SUPPRESSION EFFECTS.
            sPointsLost = ( sPointsLost * sFinalSuppressionEffectiveness ) / 100;

            // This is an upper cap for the number of APs we can lose per attack.
            if (usLimitSuppressionAPsLostPerAttack > 0)
            {
                if (sPointsLost > usLimitSuppressionAPsLostPerAttack)
                {
                    // Flugente: eh.. wouldn't this _always_ be 255? I suspect this should be __min
                    //ubPointsLost = __max(255,(UINT8)usLimitSuppressionAPsLostPerAttack);
                    sPointsLost = __min(255,(UINT8)usLimitSuppressionAPsLostPerAttack);
                }
            }

            // This makes sure that we never lose more APs than we're allowed per turn.
            if (usLimitSuppressionAPsLostPerTurn > 0)
            {
                // Flugente: apply a bit of safety here (beware of underflow)
                if (pSoldier->suppression().actionPointsLost() + sPointsLost > usLimitSuppressionAPsLostPerTurn)
                {
                    sPointsLost = __max(0, usLimitSuppressionAPsLostPerTurn - pSoldier->suppression().actionPointsLost());
                }
            }

            // This nifty little bit gives suppression an "extra kick". Soldiers affected by suppression (I.E. lost APs) 
            // will also suffer from SHOCK. As shock accumulates, the soldier becomes less accurate and may find it 
            // difficult to perform certain manual tasks. Additionally, he also becomes harder to hit, because the fear 
            // causes him to hide as best as he can from incoming fire.
            // Shock is sliced in half at the start of every turn. Also note that shock may cause "cowering" (see below).

			pSoldier->runtime().combatFeedback.lastShock = 0;
			if (gGameExternalOptions.ubMaxSuppressionShock > 0 && gGameExternalOptions.usSuppressionShockEffect > 0)
            {
                // Can't get shock if we haven't lost APs.
                if (sPointsLost > 0)
                {
                    INT8 bShockValue;

                    // The amount of shock received depends on how many APs we've lost - Every AP lost will cause one 
                    // point of shock. This is then divided by 4 if using the 100AP system.
					bShockValue = min(gGameExternalOptions.ubMaxSuppressionShock, sPointsLost * gGameExternalOptions.usSuppressionShockEffect * 25 / (100 * APBPConstants[AP_MAXIMUM]));

                    // Make sure total shock doesn't go TOO high. Maximum is around 30, including previous shock 
                    // from suppression and/or wounds. It is possible to breach the maximum after a good suppressive attack.
					if (pSoldier->suppression().shock() < gGameExternalOptions.ubMaxSuppressionShock)
					{
						pSoldier->suppression().shock() = min(127, pSoldier->suppression().shock() + bShockValue);
					}
					// Else, original shock was already over the limit. No more shock is added.

					// sevenfm: update ubLastShock
					pSoldier->runtime().combatFeedback.lastShock = bShockValue;
                }
                // HEADROCK: Cowering is the panic that grips a character due to suffering too much suppression shock. If
                // enough shock has been accumulated, the soldier goes into this panic. Generally, cowering will cause
                // the character to drop a stance if he can, overriding other conditions for a stance-change (see below).
                // Cowering characters may become considerably easier to suppress with additional firepower. In other
                // words, if you're cowering, you've effectively turned from a bad-ass to a wimp.

                fCower = false;
                // SANDRO - STOMP traits
                if ( CoweringShockLevel(pSoldier) )
                { 
                    fCower = true; 

                    // If soldier is visible on-screen, report to player that they are cowering.
                    if ( pSoldier->awareness().visibility() != -1 )
                        ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, New113HAMMessage[0], pSoldier->GetName() );             

					// Flugente: if we are Buns, and we have PTSD, this shock causes us to switch to a different personality
					if ( pSoldier->identity().profile() == BUNS && TacticalActorDisease::hasOutbreakProperty(*pSoldier, DISEASE_PROPERTY_PTSD_BUNS ) )
					{
						SwapToProfile( pSoldier, BUNS_CHAOTIC );

						gMercProfiles[BUNS].bNPCData += 3 + Random( 3 );

						extern void SpecialDialogue( TacticalActor* pSoldier, STR8 azSoundString, STR16 azTextString );

						SpecialDialogue( pSoldier, "Speech\\Special\\buns_ptsd_activation.MP3", L"Mustn't... get... angry... HOW COULD YOU LET THAT HAPPEN TO ME???" );
					}
                }
            }

			pSoldier->runtime().combatFeedback.lastMorale = 0;
            // Suppression reduces morale. For every X APs lost, morale goes down by a point. X is defined by INI.
            DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("HandleSuppressionFire: check for morale effects"));
            if (APBPConstants[AP_LOST_PER_MORALE_DROP] > 0 && sPointsLost > 0)
            {
                for ( ubLoop2 = 0; ubLoop2 < (sPointsLost / APBPConstants[AP_LOST_PER_MORALE_DROP]); ubLoop2++ )
                {
					// sevenfm: morale loss for AI soldiers
					if (pSoldier->identity().profile() == NO_PROFILE)
					{
						if (IS_MERC_BODY_TYPE(pSoldier))
						{
							pSoldier->morale().morale() = max(20 + 2 * pSoldier->statistics().experienceLevel(), pSoldier->morale().morale() - 4);
						}
					}
					else
					{
						HandleMoraleEvent(pSoldier, MORALE_SUPPRESSED, pSoldier->deployment().sectorX(), pSoldier->deployment().sectorY(), pSoldier->deployment().sectorZ());
					}
					// sevenfm: update ubLastMorale
					pSoldier->runtime().combatFeedback.lastMorale++;
                }
            }

            ubNewStance = 0;

            DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("HandleSuppressionFire: check for reaction"));

            // HEADROCK HAM 3.5: Characters who have enough APs to drop WILL DROP. This is strictly for survival reasons,
            // because upright characters can easily get themselves killed. Soldiers drop stance for "free", using up
            // the APs that they've just lost to do so.

            switch (gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight)
            {
                case ANIM_PRONE:
                    // can't change stance below prone!
                    // SANDRO - added cower animation when prone (made by Pashancock)
                    if ( fCower )
                    {
                        if ( pSoldier->animationPlayback().state() == COWERING_PRONE ) // if cowering alread, do nothing
                        {
                            ubNewStance = 0;
                        }
                        else
                        {
                            TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  START_COWER_PRONE, 0 , FALSE );
                            ubNewStance = 0;
                        }
                    }
                    break;
                case ANIM_CROUCH:
                    if (sPointsLost >= GetAPsProne(pSoldier, TRUE) && TacticalActorMobility::isValidStance(*pSoldier, ANIM_PRONE ) )
                    {
                        sClosestOpponent = ClosestKnownOpponent( pSoldier, &sClosestOppLoc, NULL );
                        // HEADROCK: Added cowering.                        
                        if (TileIsOutOfBounds(sClosestOpponent) || SpacesAway( pSoldier->position().gridNo(), sClosestOppLoc ) > 8 || fCower)
                        {                           
                            if ( fCower )
                            {
                                // SANDRO - added cowering animation
                                //if ( Random(4) == 0 )
                                //{
                                //  pSoldier->animationIntent().pendingAnimation() = START_COWER_PRONE;
                                //  pSoldier->animationIntent().desiredHeight() = ANIM_PRONE;
                                //  TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  PRONE_DOWN, 0 , FALSE );
                                //  ubNewStance = 0;
                                //}
                                //else
                                if ( pSoldier->animationPlayback().state() == COWERING ) // if cowering alread, do nothing
                                {
                                    ubNewStance = 0;
                                }
                                else
                                {
                                    TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  START_COWER_CROUCHED, 0 , FALSE );
                                    ubNewStance = 0;
                                }
                            }
                            else
                            {
                                sPointsLost -= GetAPsProne(pSoldier, TRUE);
                                ubNewStance = ANIM_PRONE;
                            }
                        }
                    }
                    break;
                default: // standing!
                    if ( TacticalActorMobility::inWater(*pSoldier))
                    {
                        // can't change stance here!
                        break;
                    }
                    else if (sPointsLost >= (GetAPsCrouch(pSoldier, TRUE) + GetAPsProne(pSoldier, TRUE)) && TacticalActorMobility::isValidStance(*pSoldier, ANIM_PRONE ) )
                    {
                        sClosestOpponent = ClosestKnownOpponent( pSoldier, &sClosestOppLoc, NULL );
                        // HEADROCK: Added cowering.
                        if (TileIsOutOfBounds(sClosestOpponent) || SpacesAway( pSoldier->position().gridNo(), sClosestOppLoc ) > 8 || fCower )
                        {
                            if ( fCower )
                            {
                                // SANDRO - added cowering animation
                                DeductPoints( pSoldier, GetAPsCrouch(pSoldier, TRUE), APBPConstants[BP_CROUCH], DISABLED_INTERRUPT );
                                TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  START_COWER, 0 , FALSE );
                                ubNewStance = 0;
                            }
                            else
                            {
                                // can only crouch for now
                                sPointsLost -= GetAPsCrouch(pSoldier, TRUE);
                                ubNewStance = ANIM_CROUCH;
                            }
                        }
                        else if ( TacticalActorMobility::isValidStance(*pSoldier, ANIM_CROUCH ) )
                        {
                            // crouch!
                            sPointsLost -= GetAPsCrouch(pSoldier, TRUE);
                            ubNewStance = ANIM_CROUCH;
                        }
                    }
                    else if ( sPointsLost >= GetAPsCrouch(pSoldier, TRUE) && ( gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight != ANIM_CROUCH ) && TacticalActorMobility::isValidStance(*pSoldier, ANIM_CROUCH ) )
                    {
                        if ( fCower )
                        {
                            DeductPoints( pSoldier, GetAPsCrouch(pSoldier, TRUE), APBPConstants[BP_CROUCH], DISABLED_INTERRUPT );
                            TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  START_COWER, 0 , FALSE );
                            ubNewStance = 0;
                        }
                        else
                        {
                            // crouch!
                            sPointsLost -= GetAPsCrouch(pSoldier, TRUE);
                            ubNewStance = ANIM_CROUCH;
                        }
                    }
                    break;
            }


            DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("HandleSuppressionFire: reduce action points"));

            // HEADROCK HAM 3.1: If this setting is enabled, it will show an on-screen message that tells us the
            // character has lost his entire next turn. This only fires once per turn, the moment a character drops
            // to the minimum AP limit.

            if (gGameExternalOptions.fShowSuppressionShutdown)
            {
                // If we're about the hit the lower limit
                if (pSoldier->actionPoints().current() > APBPConstants[AP_MIN_LIMIT] && pSoldier->actionPoints().current() - sPointsLost <= APBPConstants[AP_MIN_LIMIT])
                {
                    // And soldier is visible
                    if ( pSoldier->awareness().visibility() != -1 )
                    {
                        // "Soldier is pinned down!"
                        ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, New113HAMMessage[1], pSoldier->GetName() );
                        // HEADROCK HAM 3.2: Added a radio locator!
                        ShowRadioLocator( pSoldier->identity().id(), SHOW_LOCATOR_NORMAL );
                    }
                }
            }

			// sevenfm: reduce AP loss because of suppression resistance
			if (sPointsLost > 0 && gGameExternalOptions.fNewSuppressionCode)
			{
				sPointsLost -= sPointsLost * TacticalActorModifiers::suppressionResistanceBonus(*pSoldier) / 200;
			}

            // Reduce action points!
            // HEADROCK HAM Beta 2.2: Enforce a minimum limit via INI.
            if (pSoldier->actionPoints().current() - sPointsLost <= APBPConstants[AP_MIN_LIMIT] )
            {
                pSoldier->actionPoints().current() = APBPConstants[AP_MIN_LIMIT];
            }
            else
            {
                pSoldier->actionPoints().current() -= sPointsLost;
            }
            // Remember how many APs were lost. This prevents us from losing more and more APs without receiving
            // extra suppression. Note that a specific HAM setting will reset this value after every attack,
            // but also resets ubSuppressionPoints.
            pSoldier->suppression().addActionPointLoss(sPointsLost);

            DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("HandleSuppressionFire: check for quote"));
            if ( (pSoldier->status().flags() & SOLDIER_PC) && (pSoldier->suppression().points() > 8) && (pSoldier->identity().id() == ubTargetedMerc) )
            {
                if ( !pSoldier->dialogue().hasSaid(SOLDIER_QUOTE_SAID_BEING_PUMMELED) )
                {
                    DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("HandleSuppressionFire: say quote"));
                    pSoldier->dialogue().markSaid(SOLDIER_QUOTE_SAID_BEING_PUMMELED);
                    // say we're under heavy fire!

                    // ATE: For some reason, we forgot #53!
                    if ( pSoldier->identity().profile() != 53 )
                    {
                        TacticalCharacterDialogue( pSoldier, QUOTE_UNDER_HEAVY_FIRE );
                    }
                }
            }

            if ( ubNewStance != 0 )
            {
                DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("HandleSuppressionFire: setup change stance"));
                // This person is going to change stance

                // This person will be busy while they crouch or go prone
                if (IsJa2TacticalTurnBasedCombat())
                {
                    DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("!!!!!!! Starting suppression, on %d", pSoldier->identity().id() ) );
                    DebugAttackBusy( String("!!!!!!! Starting suppression, on %d\n", pSoldier->identity().id() ) );
                    //GetJa2PendingTacticalCombatActions()++;

                    // make sure suppressor ID is the same!
                    pSoldier->suppression().suppressor() = ubCausedAttacker;
                }

                // AI people will have to have their actions canceled
                if (!(pSoldier->status().flags() & SOLDIER_PC))
                {
					DebugAI(AI_MSG_INFO, pSoldier, String("CancelAIAction: suppression: change stance/cower"));
                    CancelAIAction( pSoldier, TRUE );
                }

                // go for it!
                // ATE: Cancel any PENDING ANIMATIONS...
                pSoldier->animationIntent().clearPendingAnimation();
                // ATE: Turn off non-interrupt flag ( this NEEDS to be done! )
                pSoldier->animationActivity().clearInterruptibility();
                BeginJa2TacticalCombatAction();
                DebugAttackBusy( String( "Attack busy %d due to suppression fire on %d\n", GetJa2PendingTacticalCombatActions(), pSoldier->identity().id() ));

				// sevenfm: switch scope mode as alt holding can only be used in standing stance
				if (pSoldier->attackSelection().scopeMode() == USE_ALT_WEAPON_HOLD)
				{
					pSoldier->attackSelection().scopeMode() = USE_BEST_SCOPE;
				}

				// sevenfm: stop dragging when changing stance/cowering under suppression
				TacticalActorDragging::cancel(*pSoldier);

                DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("HandleSuppressionFire: change stance"));
                (void)TacticalActorOrientation::changeStance(*pSoldier, ubNewStance );

                pSoldier->animationActivity().suppressionStanceChange() = TRUE;
                // The synchronous transition already charged the stance cost
                // removed from sPointsLost above. A waiver here would leak
                // into the next unrelated player or AI stance change.
            }

			// sevenfm: update suppression, AP values for displaying above soldier
			pSoldier->runtime().combatFeedback.lastSuppression = pSoldier->suppression().points();
			pSoldier->runtime().combatFeedback.lastActionPoints = sPointsLost;

			// add suppression values from hit to shock values calculated in this function
			pSoldier->runtime().combatFeedback.lastShock += pSoldier->runtime().combatFeedback.lastShockFromHit;
			pSoldier->runtime().combatFeedback.lastShockFromHit = 0;
			pSoldier->runtime().combatFeedback.lastActionPoints += pSoldier->runtime().combatFeedback.lastActionPointsFromHit;
			pSoldier->runtime().combatFeedback.lastActionPointsFromHit = 0;
			pSoldier->runtime().combatFeedback.lastMorale += pSoldier->runtime().combatFeedback.lastMoraleFromHit;
			pSoldier->runtime().combatFeedback.lastMoraleFromHit = 0;

			// determine if any suppression value will be shown
			BOOLEAN showSuppression = FALSE;
			if( gGameExternalOptions.ubShowSuppressionCount ||
				gGameExternalOptions.ubShowShockCount ||
				gGameExternalOptions.ubShowAPCount ||
				gGameExternalOptions.ubShowMoraleCount )
				showSuppression = TRUE;

			// show suppression counters - use original damage counter timer for this
			if( showSuppression && sPointsLost > 0 )
					TacticalActorDamageFeedback::
						setDamageDisplayCounter(*pSoldier);

            // HEADROCK HAM 3.5: After sufficient testing, suppression clearing now works immediately at the end of
            // the attack. ubAPsLostToSuppression is only cleared at the end of the turn, but no longer plays a role
            // in affecting the number of APs lost, so it is largely irrelevant now.

            pSoldier->suppression().clearAttackPoints();

        } // end of examining one soldier
    } // end of loop

    DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("HandleSuppressionFire done"));
}

BOOLEAN ProcessImplicationsOfPCAttack( TacticalActor * pSoldier, TacticalActor ** ppTarget, INT8 bReason )
{
    INT16       sTargetXPos, sTargetYPos;
    BOOLEAN fEnterCombat = TRUE;
    TacticalActor * pTarget = *ppTarget;

    if ( pTarget->aiBehavior().flags() & AI_ASLEEP )
    {
        // waaaaaaaaaaaaake up!
        pTarget->aiBehavior().flags() &= (~AI_ASLEEP);
    }

    if (pTarget->identity().profile() == PABLO && CheckFact( FACT_PLAYER_FOUND_ITEMS_MISSING, 0 ) )
    {
        SetFactTrue( FACT_PABLO_PUNISHED_BY_PLAYER );
    }

    if ( gTacticalStatus.bBoxingState == BOXING )
    {
        // should have a check for "in boxing ring", no?
        if ( ( pSoldier->attackSelection().weapon() != NOTHING && !ItemIsBrassKnuckles(pSoldier->attackSelection().weapon())) || !( pSoldier->status().flags() & SOLDIER_BOXER ) || TacticalActorEquipment::hasEquippedRiotShield(*pSoldier) )
        {
            // someone's cheating!
            if ( (Item[ pSoldier->attackSelection().weapon() ].usItemClass == IC_BLADE || Item[ pSoldier->attackSelection().weapon() ].usItemClass == IC_PUNCH) && (pTarget->status().flags() & SOLDIER_BOXER) )
            {
                // knife or brass knuckles disqualify the player!
                BoxingPlayerDisqualified( pSoldier, BAD_ATTACK );
            }
            else
            {
                // anything else is open war!
                //gTacticalStatus.bBoxingState = NOT_BOXING;
                SetBoxingState( NOT_BOXING );
                // if we are attacking a boxer we should set them to neutral (temporarily) so that the rest of the civgroup code works...
                if ( (pTarget->roster().team() == CIV_TEAM) && (pTarget->status().flags() & SOLDIER_BOXER) )
                {
                    SetSoldierNeutral( pTarget );
                }
            }
        }
    }

    // silversurfer: if militia was attacked and not already hostile make them hostile towards the player
    // but only IF the player was the attacker!
    if ( (pTarget->roster().team() == MILITIA_TEAM) && (pSoldier->roster().team() == OUR_TEAM) )
    {
        // HEADROCK HAM 3.6: INI setting controls their response
        {
            if (pTarget->targeting().intendedTarget() // Must be intentional
                    && gGameExternalOptions.ubCanMilitiaBecomeHostile == 2 // INI setting
                    && pTarget->roster().side() == gbPlayerNum // Must not be hostile by now
               )
            {
                // rebel militia attacked by the player!
                MilitiaChangesSides();
            }
        }
    }
    // JA2 Gold: fix Slay
    else if ( !GetGameContext().capabilities().isUnfinishedBusiness() &&
              (pTarget->roster().team() == CIV_TEAM && pTarget->aiBehavior().neutral()) &&
              CampaignProfileCode::matches(
                  GameCampaign::Arulco,
                  CampaignProfileCode::Role::Slay,
                  pTarget->identity().profile() ) &&
              pTarget->vitals().health() >= OKLIFE &&
              CheckFact( 155, 0 ) == FALSE )
    {
        TriggerNPCRecord( pTarget->identity().profile(), 1 );
    }
    else if ( (pTarget->roster().team() == CIV_TEAM) && (pTarget->roster().civilianGroup() == 0) && (pTarget->aiBehavior().neutral()) && !( pTarget->status().flags() & SOLDIER_VEHICLE ) )
    {
        if ( pTarget->identity().bodyType() == COW && gWorldSectorX == 10 && gWorldSectorY == MAP_ROW_F )
        {
            // hicks could get mad!!!
            HickCowAttacked( pSoldier, pTarget );
        }
        else if (pTarget->identity().profile() == PABLO && pTarget->vitals().health() >= OKLIFE && CheckFact( FACT_PABLO_PUNISHED_BY_PLAYER, 0 ) && !CheckFact( 38, 0 ) )
        {
            TriggerNPCRecord( PABLO, 3 );
            // Nailed Pablo.    So reset the fact that he stole from the last shipment since he's supposed to be returning
            // the goods now.
            SetFactFalse( FACT_PABLOS_STOLE_FROM_LATEST_SHIPMENT);
            SetFactFalse( FACT_PLAYER_FOUND_ITEMS_MISSING);
        }
        else
        {
            // regular civ attacked, turn non-neutral
            AddToShouldBecomeHostileOrSayQuoteList( pTarget->identity().id() );

            if ( pTarget->identity().profile() == NO_PROFILE || !(gMercProfiles[ pTarget->identity().profile() ].ubMiscFlags3 & PROFILE_MISC_FLAG3_TOWN_DOESNT_CARE_ABOUT_DEATH) )
            {
                //Kaiden: Added to keep Militia from going Hostile if you attack a Crow or Cow with an explosive.
                if ( (pTarget->identity().bodyType() != CROW) && (pTarget->identity().bodyType() != COW) )
                    // militia, if any, turn hostile
                    MilitiaChangesSides();
            }
        }
    }
    // Flugente: if we attack prisoners, the local support might wane, as we turned out to be cruel oppressors, not liberators
    else if ( (pTarget->roster().team() == CIV_TEAM) && (pTarget->roster().civilianGroup() == POW_PRISON_CIV_GROUP) )
    {
        HandleGlobalLoyaltyEvent( GLOBAL_LOYALTY_PRISONERS_TORTURED, gWorldSectorX, gWorldSectorY, gbWorldSectorZ );
    }
    else if (pTarget->roster().team() == CREATURE_TEAM && pTarget->identity().bodyType() == BLOODCAT && pTarget->aiBehavior().neutral())
    {
        // Attacked a bloodcat.
        MakeBloodcatsHostile();
        // Are bloodcats in this sector affiliated with a faction?
		UINT8 DiffLevel;
			if( gGameOptions.ubDifficultyLevel == DIF_LEVEL_EASY )
				DiffLevel = 1;
			else if( gGameOptions.ubDifficultyLevel == DIF_LEVEL_MEDIUM )
				DiffLevel = 2;
			else if( gGameOptions.ubDifficultyLevel == DIF_LEVEL_HARD )
				DiffLevel = 3;
			else if( gGameOptions.ubDifficultyLevel == DIF_LEVEL_INSANE )
				DiffLevel = 4;	
			else
				DiffLevel = 1;
		
        if ( gBloodcatPlacements[SECTOR(pTarget->deployment().sectorX(),pTarget->deployment().sectorY())][0].PlacementType == BLOODCAT_PLACEMENT_STATIC &&
                gBloodcatPlacements[SECTOR(pTarget->deployment().sectorX(),pTarget->deployment().sectorY())][ DiffLevel-1 ].ubFactionAffiliation > NON_CIV_GROUP )
		/*
        if ( gBloodcatPlacements[SECTOR(pTarget->deployment().sectorX(),pTarget->deployment().sectorY())][0].PlacementType == BLOODCAT_PLACEMENT_STATIC &&
                gBloodcatPlacements[SECTOR(pTarget->deployment().sectorX(),pTarget->deployment().sectorY())][ gGameOptions.ubDifficultyLevel-1 ].ubFactionAffiliation > NON_CIV_GROUP )
       */
		{
            // Temporarily change bloodcat's civilian group
            UINT8 ubFaction = pTarget->roster().civilianGroup();
			
			UINT8 DiffLevel2;
			if( gGameOptions.ubDifficultyLevel == DIF_LEVEL_EASY )
				DiffLevel2 = 1;
			else if( gGameOptions.ubDifficultyLevel == DIF_LEVEL_MEDIUM )
				DiffLevel2 = 2;
			else if( gGameOptions.ubDifficultyLevel == DIF_LEVEL_HARD )
				DiffLevel2 = 3;
			else if( gGameOptions.ubDifficultyLevel == DIF_LEVEL_INSANE )
				DiffLevel2 = 4;	
			else
				DiffLevel2 = 1;
			
            pTarget->roster().civilianGroup() = gBloodcatPlacements[SECTOR(pTarget->deployment().sectorX(),pTarget->deployment().sectorY())][ DiffLevel2-1 ].ubFactionAffiliation;
           // pTarget->roster().civilianGroup() = gBloodcatPlacements[SECTOR(pTarget->deployment().sectorX(),pTarget->deployment().sectorY())][ gGameOptions.ubDifficultyLevel-1 ].ubFactionAffiliation;
			// Make entire faction hostile
            CivilianGroupMembersChangeSidesWithinProximity( pTarget );
            // Change back
            pTarget->roster().civilianGroup() = ubFaction;
        }
    }
    else
    {

        if ( !GetGameContext().capabilities().isUnfinishedBusiness() &&
             pTarget->identity().profile() == CARMEN )
        {
            // Special stuff for Carmen the bounty hunter
            if ( !CampaignProfileCode::matches(
                     GameCampaign::Arulco,
                     CampaignProfileCode::Role::Slay,
                     pSoldier->identity().profile() ) )
            {
                // change attitude
                pTarget->aiBehavior().attitude() = AGGRESSIVE;
            }
        }
        if ( pTarget->roster().civilianGroup() && ( (pTarget->roster().team() == gbPlayerNum) || pTarget->aiBehavior().neutral() ) )
        {
#ifdef JA2TESTVERSION
            if (pTarget->status().flags() & SOLDIER_PC)
            {
                ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_BETAVERSION, L"%s is changing teams", pTarget->GetName() );
            }
#endif
            // member of a civ group, either recruited or neutral, so should
            // change sides individually or all together

            CivilianGroupMemberChangesSides( pTarget );

            if (pTarget->identity().profile() != NO_PROFILE && pTarget->vitals().health() >= OKLIFE && pTarget->awareness().visibility() == TRUE)
            {
                // trigger quote!
                PauseAITemporarily();
                AddToShouldBecomeHostileOrSayQuoteList( pTarget->identity().id() );
                //TriggerNPCWithIHateYouQuote( pTarget->identity().profile() );
            }
        }
        else if ( pTarget->roster().civilianGroup() != NON_CIV_GROUP && !( pTarget->status().flags() & SOLDIER_BOXER ) )
        {
            // Firing at a civ in a civ group who isn't hostile... if anyone in that civ group can see this
            // going on they should become hostile.
            CivilianGroupMembersChangeSidesWithinProximity( pTarget );

            // HEADROCK HAM 3.6: If there are bloodcats affiliated with his group...
			UINT8 DiffLevel;
			if( gGameOptions.ubDifficultyLevel == DIF_LEVEL_EASY )
				DiffLevel = 1;
			else if( gGameOptions.ubDifficultyLevel == DIF_LEVEL_MEDIUM )
				DiffLevel = 2;
			else if( gGameOptions.ubDifficultyLevel == DIF_LEVEL_HARD )
				DiffLevel = 3;
			else if( gGameOptions.ubDifficultyLevel == DIF_LEVEL_INSANE )
				DiffLevel = 4;	
			else
				DiffLevel = 1;
			
            if ( gBloodcatPlacements[SECTOR(pTarget->deployment().sectorX(),pTarget->deployment().sectorY())][0].PlacementType == BLOODCAT_PLACEMENT_STATIC &&
                    gBloodcatPlacements[SECTOR(pTarget->deployment().sectorX(),pTarget->deployment().sectorY())][ DiffLevel-1 ].ubFactionAffiliation == pTarget->roster().civilianGroup() )
           /*
		   if ( gBloodcatPlacements[SECTOR(pTarget->deployment().sectorX(),pTarget->deployment().sectorY())][0].PlacementType == BLOODCAT_PLACEMENT_STATIC &&
                    gBloodcatPlacements[SECTOR(pTarget->deployment().sectorX(),pTarget->deployment().sectorY())][ gGameOptions.ubDifficultyLevel-1 ].ubFactionAffiliation == pTarget->roster().civilianGroup() )
           */
			{
                // Make them hostile.
                MakeBloodcatsHostile();
            }
        }
        else if ( pTarget->roster().team() == gbPlayerNum && !(IsJa2TacticalCombatActive()) )
        {
			// Flugente: if we are on the same team adn are currently stealing (accessing inventory) from a teammember, do NOT retaliate
			if ( AllowedToStealFromTeamMate(pSoldier->identity().id(), pTarget->identity().id()) && pSoldier->featureFlags().primaryFlags() & SOLDIER_ACCESSTEAMMEMBER )
			{
				
			}
            // firing at one of our own guys who is not a rebel etc
			else if (pTarget->vitals().health() >= OKLIFE && !(pTarget->collapseState().tactical()) && !AM_A_ROBOT(pTarget) && !(pTarget->status().flags() & SOLDIER_VEHICLE) && (bReason == REASON_NORMAL_ATTACK))
            {
                // ATE: Depending on personality, fire back.....
                const bool hasGun =
                    Item[pTarget->inventory()[HANDPOS].usItem].usItemClass ==
                    IC_GUN;
                bool retaliationCommandAccepted = false;
                bool retaliationConfigurationRequired = false;
                if (hasGun && !pTarget->fireControl().burstCounter() &&
                    IsGunBurstCapable(
                        &pTarget->inventory()[HANDPOS], FALSE, pTarget))
                {
                    TacticalWeaponConfigurationResult configuration{};
                    if (ResolveNextTacticalWeaponConfiguration(
                            *pTarget, configuration))
                    {
                        retaliationConfigurationRequired = true;
                        retaliationCommandAccepted =
                            TryDispatchSystemApplyWeaponConfigurationCommand(
                                GetJa2TacticalEntityId(*pTarget),
                                configuration,
                                TacticalWeaponConfigurationCause::
                                    FriendlyRetaliation,
                                TacticalWeaponConfigurationPostApplyPolicy::
                                    DirtyMercPanelAndCursor,
                                TacticalWeaponConfigurationContinuation::
                                    BeginFriendlyRetaliation,
                                GetJa2TacticalEntityId(*pSoldier),
                                pSoldier->position().gridNo(),
                                pSoldier->position().level(),
                                pTarget->inventory()[HANDPOS].usItem,
                                0, 0,
                                TacticalNoInventoryPosition,
                                TacticalEventPolicy::Replicated)
                                .accepted();
                    }
                }

                if (!retaliationCommandAccepted &&
                    !retaliationConfigurationRequired)
                {
                    // Preserve the legacy ready-before-fire path only when
                    // ChangeWeaponMode would have been a no-op. If a resolved
                    // configuration cannot enter the authoritative stream,
                    // fail closed rather than firing with the wrong mode.
                    ConvertGridNoToXY(
                        pSoldier->position().gridNo(),
                        &sTargetXPos, &sTargetYPos);
                    pTarget->animationActivity().readyCostWaived() = TRUE;
                    (void)TacticalActorRangedActions::readyToward(
                        *pTarget,
                        sTargetXPos,
                        sTargetYPos,
                        false,
                        AIDecideHipOrShoulderStance(
                            pTarget,
                            pSoldier->position().gridNo()));

                    if (hasGun)
                    {
                        HandleItem(
                            pTarget,
                            pSoldier->position().gridNo(),
                            pSoldier->position().level(),
                            pTarget->inventory()[HANDPOS].usItem,
                            FALSE);
                    }
                }
            }

            // don't enter combat on attack on one of our own mercs
            fEnterCombat = FALSE;
        }

        // if we've attacked a miner
        if ( IsProfileAHeadMiner( pTarget->identity().profile() ) )
        {
            PlayerAttackedHeadMiner( pTarget->identity().profile() );
        }
    }

    *ppTarget = pTarget;
    return( fEnterCombat );
}

static TacticalActor *InternalReduceAttackBusyCount( )
{
    // Whole-process teardown discards combat resources; it must not finish
    // attacks against actors and world systems that are already dismantled.
    // Ordinary sector unload and runtime underflow diagnostics stay unchanged.
    if (GetGameContext().lifecycle() == GameLifecycle::ShuttingDown)
        return nullptr;

    // Strange as this may seem, this function returns a pointer to
    // the *target* in case the target has changed sides as a result
    // of being attacked
    TacticalActor *pSoldier;
    TacticalActor *pTarget;
    BOOLEAN     fEnterCombat = FALSE;
    SoldierID   ubID;


    //  if (IsJa2TacticalTurnBasedCombat())
    //  {

    if ( !CompleteJa2TacticalCombatAction() )
    {
        // ATE: We have a problem here... if testversion, report error......
        // But for all means.... DON'T wrap!
        if ( (IsJa2TacticalCombatActive()) )
        {
            DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("!!!!!!! &&&&&&& Problem with attacker busy count decrementing past 0.... preventing wrap-around." ) );
#ifdef JA2BETAVERSION
            if(!is_networked)ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_BETAVERSION, L"Attack busy problem. Save, exit and send debug.txt + save file to Sir-Tech." );
            DebugAttackBusy( "Attack Busy Problem\n");
            //cheap hack to suppress message in MP - hayden.
#endif
        }
    }
    DebugAttackBusy( String( "New attack busy %d\n", GetJa2PendingTacticalCombatActions()));

    DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("!!!!!!! Ending attack, attack count now %d", GetJa2PendingTacticalCombatActions()) );
    //  }

    if (GetJa2PendingTacticalCombatActions() > 0)
    {
        return( NULL );
    }

    // I'm going to go out on   limb here and decide that from this point on we really care about the current soldier who
    // started this chain of events.    So we'll grab that one instead of relying on the correct one passed in.
    // This should help with collapses and other 'attacks' with
    // no attackers that happened due to actions from other soldiers or turns, shots against dead bodies, etc.

    pSoldier = NULL;
    const bool exactCoopOwner = ResolveDedicatedCoopAttackChainOwner(pSoldier);

    // A dedicated server has no selected merc: whoever began this stands for them.
    extern BOOLEAN gfDedicatedServer;
    if (!exactCoopOwner && gfDedicatedServer && GetJa2TacticalCurrentTeam() == gbPlayerNum)
        pSoldier = ResolveDedicatedCoopChainStarter();

    if (!exactCoopOwner && !pSoldier && GetJa2TacticalCurrentTeam() == gbPlayerNum && gusSelectedSoldier < TOTAL_SOLDIERS)
    {
        pSoldier =
            GetJa2SoldierRepository().resolve(gusSelectedSoldier.i);
    }
    else if (!exactCoopOwner && !pSoldier)
    {
        for ( SoldierID id = gTacticalStatus.Team[ GetJa2TacticalCurrentTeam() ].bFirstID;
                id <= gTacticalStatus.Team[ GetJa2TacticalCurrentTeam() ].bLastID;
                ++id)
        {
            TacticalActor* candidate =
                GetJa2SoldierRepository().resolve(id.i);
            if (candidate && candidate->status().flags() & SOLDIER_UNDERAICONTROL)
            {
                pSoldier = candidate;
                break;
            }
        }
    }
    // If we still haven't figured out who last acted, it could be that the team number changed during the attack.  Unfortunately this
    // can happen during a switch from real-time.   For now we will assume the last actor was a PC, but a real "Who started this?" pointer
    // would work quite well.   If only I could close all the holes that the UI opens so that one routine could handle everything.
    if (!exactCoopOwner && !pSoldier && gusSelectedSoldier < TOTAL_SOLDIERS)
    {
        if (is_networked)
        {
            if(gusSelectedSoldier==156)
                return( NULL );
        }

        pSoldier =
            GetJa2SoldierRepository().resolve(gusSelectedSoldier.i);
    }

    if (!pSoldier)
        return (NULL);

    //if(!pSoldier && AreInMeanwhile())//dnl fix for preventing game crash in meanwhile after Queen slap Elliot
    //  return(NULL);

    //if (!pSoldier)

    ubID = pSoldier->identity().id();
    TacticalActor* const completedAttacker = pSoldier;

    DebugAttackBusy( String( "Ending action for %d\n", ubID ) );
    // Get the intended target info
    pTarget = NULL;
    if (pSoldier->targeting().targetId() != NOBODY)
    {
        pTarget =
            GetJa2SoldierRepository().resolve(pSoldier->targeting().targetId().i);
    }

	// Flugente 18-07-22: commenting this out - it doesn't do harm in realtime, and is more realistic
    //if (IsJa2TacticalTurnBasedCombat())
    {
        // Check to see if anyone was suppressed
        if (pTarget)
        {
            HandleSuppressionFire( pTarget->identity().id(), ubID );
        }
        else
        {
            HandleSuppressionFire( NOBODY, ubID );
        }
		
        //HandleAfterShootingGuy( pSoldier, pTarget );

        // suppression fire might cause the count to be increased, so check it again
        if (GetJa2PendingTacticalCombatActions() > 0)
        {
            DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("!!!!!!! Starting suppression, attack count now %d", GetJa2PendingTacticalCombatActions()) );
            return( NULL );
        }
    }
    // ATE: IN MEANWHILES, we have 'combat' in realtime....
    // this is so we DON'T call freeupattacker() which will cancel
    // the AI guy's meanwhile NPC stuff.
    // OK< let's NOT do this if it was the queen attacking....
    if ( !GetGameContext().capabilities().isUnfinishedBusiness() &&
         AreInMeanwhile( ) && pSoldier != NULL &&
         pSoldier->identity().profile() != QUEEN )
    {
        return( NULL );
    }

    if (pSoldier)
    {
        // reset attacking hand
        pSoldier->attackSelection().hand() = HANDPOS;

        // if there is a valid target, and our attack was noticed
        if ( pTarget && (pSoldier->status().flags() & SOLDIER_ATTACK_NOTICED) )
        {
            // stuff that only applies to when we attack
            if ( pTarget->identity().bodyType() != CROW )
            {
                if ( pSoldier->roster().team() == gbPlayerNum )
                {
                    fEnterCombat = ProcessImplicationsOfPCAttack( pSoldier, &pTarget, REASON_NORMAL_ATTACK );
                    if ( !fEnterCombat )
                    {
                        DebugMsg( TOPIC_JA2, DBG_LEVEL_3, ">>Not entering combat as a result of PC attack" );
                    }
                }
            }

            // global

            // ATE: If we are an animal, etc, don't change to hostile...
            // ( and don't go into combat )
            if ( pTarget->identity().bodyType() == CROW )
            {
                // Loop through our team, make guys who can see this fly away....
                {
                    TacticalActor *pTeamSoldier;
                    UINT8 ubTeam = pTarget->roster().team();

                    for ( SoldierID cnt = gTacticalStatus.Team[ ubTeam ].bFirstID; cnt <= gTacticalStatus.Team[ ubTeam ].bLastID; ++cnt )
                    {
                        pTeamSoldier =
                            GetJa2SoldierRepository().resolve(cnt.i);
                        if ( pTeamSoldier->roster().active() && pTeamSoldier->roster().inSector() )
                        {
                            if ( pTeamSoldier->identity().bodyType() == CROW )
                            {
                                if ( pTeamSoldier->awareness().opponentKnowledge()[ pSoldier->identity().id() ] == SEEN_CURRENTLY )
                                {
                                    //pTeamSoldier->timing().clear(SoldierTimingComponent::Timer::Ai);

                                    //MakeCivHostile(pTeamSoldier);

                                    HandleCrowFlyAway( pTeamSoldier );

                                }
                            }
                        }
                    }
                }

                // Don't enter combat...
                fEnterCombat = FALSE;
            }

            if ( gTacticalStatus.bBoxingState == BOXING )
            {
                if ( pTarget && pTarget->vitals().health() <= 0 )
                {
                    // someone has won!
                    EndBoxingMatch( pTarget );
                }
            }


            // if soldier and target were not both players and target was not under fire before...
            if ( ( pSoldier->roster().team() != gbPlayerNum || pTarget->roster().team() != gbPlayerNum ) )
            {
                if (pTarget->awareness().opponentKnowledge()[ pSoldier->identity().id() ] != SEEN_CURRENTLY )
                {
                    NoticeUnseenAttacker( pSoldier, pTarget, 0 );
                }
                // "under fire" lasts for 2 turns
                pTarget->suppression().underFire() = 2;
            }

        }
        else if ( pTarget )
        {
            // something is wrong here!
            if ( !pTarget->roster().active() || !pTarget->roster().inSector() )
            {
                DebugMsg( TOPIC_JA2, DBG_LEVEL_3, ">>Invalid target attacked!" );
            }
            else if ( ! (pSoldier->status().flags() & SOLDIER_ATTACK_NOTICED) )
            {
                DebugMsg( TOPIC_JA2, DBG_LEVEL_3, ">>Attack not noticed" );
            }
        }
        else
        {
            // no target, don't enter combat
            fEnterCombat = FALSE;
        }

		if (pSoldier->dialogue().ammoQuotePending())
        {
            pSoldier->dialogue().consumeAmmoQuote();
            TacticalCharacterDialogue( pSoldier, QUOTE_OUT_OF_AMMO );
        }

        if (pSoldier->status().flags() & SOLDIER_PC)
        {
            UnSetUIBusy( ubID );
        }
        else
        {
            FreeUpNPCFromAttacking( ubID );
        }

        if ( !fEnterCombat )
        {
            // It's still possible that something happened
            if (!(IsJa2TacticalCombatActive()) )
            {
                HandleBestSightingPositionInRealtime();
            }
            DebugMsg( TOPIC_JA2, DBG_LEVEL_3, ">>Not to enter combat from this attack" );
        }


        if ( fEnterCombat && !( IsJa2TacticalCombatActive() ) )
        {
            // Go into combat!

            // If we are in a meanwhile... don't enter combat here...
            if ( GetGameContext().capabilities().isUnfinishedBusiness() ||
                 !AreInMeanwhile( ) )
            {
                EnterCombatMode( pSoldier->roster().team() );
            }
        }

        pSoldier->status().flags() &= (~SOLDIER_ATTACK_NOTICED);
    }

    if ( gTacticalStatus.fKilledEnemyOnAttack )
    {
        // Check for death quote...
        HandleKilledQuote(
            GetJa2SoldierRepository().resolve(
                gTacticalStatus.ubEnemyKilledOnAttack),
            GetJa2SoldierRepository().resolve(
                gTacticalStatus.ubEnemyKilledOnAttackKiller),
            gTacticalStatus.ubEnemyKilledOnAttackLocation,
            gTacticalStatus.bEnemyKilledOnAttackLevel );
        gTacticalStatus.fKilledEnemyOnAttack = FALSE;
    }

    // ATE: Check for stat changes....
    HandleAnyStatChangesAfterAttack( );


    if ( gTacticalStatus.fItemsSeenOnAttack && GetJa2TacticalCurrentTeam() == gbPlayerNum )
    {
        gTacticalStatus.fItemsSeenOnAttack = FALSE;
        TacticalActor* spotter =
            GetJa2SoldierRepository().resolve(
                gTacticalStatus.ubItemsSeenOnAttackSoldier);
        if ( !spotter )
        {
            gTacticalStatus.fLockItemLocators = FALSE;
        }
        // Display quote!
        else if ( !AM_AN_EPC( spotter ) )
        {
            //ddd TacticalCharacterDialogueWithSpecialEvent( spotter, (UINT16)( QUOTE_SPOTTED_SOMETHING_ONE + Random( 2 ) ), DIALOGUE_SPECIAL_EVENT_SIGNAL_ITEM_LOCATOR_START, gTacticalStatus.sItemsSeenOnAttackGridNo, 0 );
            if(Chance(gGameExternalOptions.iChanceSayAnnoyingPhrase) )
                TacticalCharacterDialogueWithSpecialEvent( spotter, (UINT16)( QUOTE_SPOTTED_SOMETHING_ONE + Random( 2 ) ), DIALOGUE_SPECIAL_EVENT_SIGNAL_ITEM_LOCATOR_START, gTacticalStatus.usItemsSeenOnAttackGridNo, 0 );
        }
        else
        {
            // Turn off item lock for locators...
            gTacticalStatus.fLockItemLocators = FALSE;
            // Slide to location!
            SlideToLocation( gTacticalStatus.usItemsSeenOnAttackGridNo );
        }
    }

    if ( gTacticalStatus.uiFlags & CHECK_SIGHT_AT_END_OF_ATTACK )
    {
        SoldierID ubLoop;
        TacticalActor * pSightSoldier;

        AllTeamsLookForAll( FALSE );

        // call fov code
        ubLoop = gTacticalStatus.Team[ gbPlayerNum ].bFirstID;
        for ( ; ubLoop <= gTacticalStatus.Team[ gbPlayerNum ].bLastID; ++ubLoop )
        {
            pSightSoldier =
                GetJa2SoldierRepository().resolve(ubLoop.i);
            if ( pSightSoldier->roster().active() && pSightSoldier->roster().inSector() )
            {
                RevealRoofsAndItems( pSightSoldier, TRUE, FALSE, pSightSoldier->position().level(), FALSE );
            }
        }
        gTacticalStatus.uiFlags &= ~CHECK_SIGHT_AT_END_OF_ATTACK;
    }

    DequeueAllDemandGameEvents( TRUE );

    // if we're in realtime, turn off the attacker's muzzle flash at this point
	// sevenfm: always stop muzzle flash at the end of attack
	if (pSoldier) // &&!(IsJa2TacticalCombatActive())
    {
        EndMuzzleFlash( pSoldier );
    }

    if ( pSoldier && (pSoldier->attackSelection().weaponMode() == WM_ATTACHED_GL || pSoldier->attackSelection().weaponMode() == WM_ATTACHED_GL_BURST || pSoldier->attackSelection().weaponMode() == WM_ATTACHED_GL_AUTO ))
    {
        const UINT16 handItem = pSoldier->inventory()[HANDPOS].usItem;
        (void)TryDispatchSystemApplyWeaponConfigurationCommand(
            GetJa2TacticalEntityId(*pSoldier),
            ResolveDefaultTacticalWeaponConfiguration(*pSoldier, handItem),
            TacticalWeaponConfigurationCause::AttachedLauncherShotCompleted,
            TacticalWeaponConfigurationPostApplyPolicy::DirtyMercPanel,
            TacticalWeaponConfigurationContinuation::None,
            {}, TacticalNoTargetGrid, 0, handItem);
    }

    // record last target
    // Check for valid target!
    if ( pSoldier )
    {
        pSoldier->targeting().lastGridNo() = pSoldier->targeting().gridNo();
    }

    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // SANDRO - if pending interrupt flag was set for after-shot type of interupt, try to resolve it now
    if ( UsingImprovedInterruptSystem() )
    {
        // What a prone merc raised with the weapon has no resolve point. Stock lets it lie; here every
        // order of both players would wait for it.
        if ( gfDedicatedServer && GetJa2TacticalCurrentTeam() == gbPlayerNum )
            DropJa2StrandedBeforeShotInterrupt( *pSoldier );
        if ( ResolvePendingInterrupt( pSoldier, AFTERSHOT_INTERRUPT ) )
        {
            pSoldier->animationIntent().clearFacingAnimation();
            // "artificially" set lock ui flag
            if (pSoldier->roster().team() == gbPlayerNum)
            {
                //AddTopMessage( COMPUTER_INTERRUPT_MESSAGE, Message[STR_INTERRUPT] );
                guiPendingOverrideEvent = LU_BEGINUILOCK;           
                HandleTacticalUI( );
            }
        }
    }
    ////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    // Reset various flags and values that should be 0 once the action is overwith
    for (UINT32 cnt = 0; cnt < Ja2ActiveTacticalActorSlotCount(); cnt++)
    {
        pSoldier = ResolveJa2ActiveTacticalActorSlot(cnt);
        if ( pSoldier )
        {
            pSoldier->combatResult().pelletsHitBy() = 0;
            if ( !( pSoldier->status().flags() & SOLDIER_TURNINGFROMHIT ) )
            {
                // 0verhaul:  This is an ugly hack.  I don't like it, but until I figure out a better solution
                // for turning from a hit, it's the only way to not stop a soldier in mid-turn.
                pSoldier->animationActivity().clearHit();
            }

            // Keep the attacker for a dead soldier or queen monster so death
            // handling can still identify the killer.
            const bool retainCurrent =
                pSoldier->vitals().health() == 0 ||
                pSoldier->identity().bodyType() == QUEENMONSTER;
            pSoldier->combatResult().advanceAttackerHistory(retainCurrent);
        }
    }

    if (exactCoopOwner) CompleteDedicatedCoopAttack(*completedAttacker);
    ForgetDedicatedCoopChainStarter();

    CheckForEndOfBattle( FALSE );

    return( pTarget );
}

TacticalActor * ReduceAttackBusyCount( )
{
    // 0verhaul:    This is now a simple subroutine.
    return InternalReduceAttackBusyCount( );
}

TacticalActor * FreeUpAttacker( )
{
    // Do not synthesize combat work during resource-only process teardown.
    if (GetGameContext().lifecycle() == GameLifecycle::ShuttingDown)
        return nullptr;

    // Okay, so the objective here is not to simply decrease the ABC, but to twiddle it and see what
    // falls out.   So there's an increase followed immediately by a decrease.
    // If the ABC is 0 at this point, such as an aborted action might give, this will finalize the
    // action and allow the soldier to try something else.
    DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("FreeUpAttacker") );
    DebugAttackBusy( "Freeing up attacker\n");
    if ( !BeginJa2TacticalCombatAction() )
    {
        DebugMsg( TOPIC_JA2, DBG_LEVEL_3,
            String("FreeUpAttacker could not reserve a combat-action slot") );
        return( NULL );
    }
    return( ReduceAttackBusyCount( ) );
}

INT16 GetTacticalTeamMenInSector( INT8 bTeam )
{
    if ( bTeam < 0 ) return 0;
    return static_cast<INT16>(
        GetJa2TacticalTeamMenInSector( static_cast<std::size_t>( bTeam ) ) );
}

BOOLEAN IsTacticalTeamActive( INT8 bTeam )
{
    if ( bTeam < 0 ) return FALSE;
    return IsJa2TacticalTeamActive( static_cast<std::size_t>( bTeam ) )
        ? TRUE : FALSE;
}

BOOLEAN SetTacticalTeamPopulation(
    INT8 bTeam, INT16 menInSector, INT8 active )
{
    if ( bTeam < 0 ) return FALSE;
    return SetJa2TacticalTeamPopulation(
        static_cast<std::size_t>( bTeam ),
        static_cast<std::int16_t>( menInSector ),
        active ) ? TRUE : FALSE;
}

void ResetTacticalTeamPopulations()
{
    ResetJa2TacticalTeamPopulations();
}



void StopMercAnimation( BOOLEAN fStop )
{
    static INT8 bOldRealtimeSpeed;

    if ( fStop )
    {
        if ( !(gTacticalStatus.uiFlags & SLOW_ANIMATION ) )
        {
            bOldRealtimeSpeed = gTacticalStatus.bRealtimeSpeed;
            gTacticalStatus.bRealtimeSpeed = -1;

            gTacticalStatus.uiFlags |=(SLOW_ANIMATION );

            ResetAllMercSpeeds( );

        }
    }
    else
    {
        if ( gTacticalStatus.uiFlags & SLOW_ANIMATION )
        {
            gTacticalStatus.bRealtimeSpeed = bOldRealtimeSpeed;

            gTacticalStatus.uiFlags &=(~SLOW_ANIMATION );

            ResetAllMercSpeeds( );
        }

    }


}

void ResetAllMercSpeeds( )
{
    TacticalActor *pSoldier;
    UINT32          cnt;

    for ( cnt = 0; cnt < TOTAL_SOLDIERS; cnt++ )
    {
        pSoldier = GetJa2SoldierRepository().resolve(cnt);

        if ( pSoldier->roster().active() && pSoldier->roster().inSector() )
        {
            (void)TacticalActorAnimationTiming::refresh(*pSoldier);
        }

    }

}

void SetActionToDoOnceMercsGetToLocation( UINT8 ubActionCode, UINT8 uiNumMercsWaiting, UINT32 uiData1, UINT32 uiData2, UINT32 uiData3 )
{
    gubWaitingForAllMercsToExitCode         = ubActionCode;
	gusNumMercsUntilWaitingOver				= uiNumMercsWaiting;
    guiWaitingForAllMercsToExitData[ 0 ]    = uiData1;
    guiWaitingForAllMercsToExitData[ 1 ]    = uiData2;
    guiWaitingForAllMercsToExitData[ 2 ]    = uiData3;

    // Setup timer counter and report back if too long....
    guiWaitingForAllMercsToExitTimer            = GetJA2Clock( );

    // ATE: Set flag to ignore sight...
    gTacticalStatus.uiFlags |= ( DISALLOW_SIGHT );
}

void HandleBloodForNewGridNo( TacticalActor *pSoldier )
{
    // Handle bleeding...
    if ( ( pSoldier->vitals().bleeding() > MIN_BLEEDING_THRESHOLD ) )
    {
        INT8 bBlood;

        bBlood = ( ( pSoldier->vitals().bleeding()-MIN_BLEEDING_THRESHOLD ) / BLOODDIVISOR);

        if ( bBlood > MAXBLOODQUANTITY )
        {
            bBlood = MAXBLOODQUANTITY;
        }

        // now, he shouldn't ALWAYS bleed the same amount; LOWER it perhaps. If it
        // goes less than zero, then no blood!
        bBlood -= (INT8)Random(7);

        if ( bBlood >= 0 )
        {
            // this handles all soldiers' dropping blood during movement
            DropBlood( pSoldier, bBlood, pSoldier->awareness().visibility() );
        }
    }
}

void CencelAllActionsForTimeCompression( )
{
    TacticalActor *pSoldier;
    INT32 cnt;
    Ja2SoldierRepository& soldiers = GetJa2SoldierRepository();

    for ( cnt = 0; cnt < soldiers.capacity(); ++cnt )
    {
        pSoldier = &soldiers.record(cnt);
        if ( pSoldier->roster().active() )
        {
            if ( pSoldier->roster().inSector() )
            {
                // Hault!
				DebugAI(AI_MSG_INFO, pSoldier, String("CancelAIAction: time compression"));
                (void)TacticalActorRouteExecution::stopAt(*pSoldier, pSoldier->position().gridNo(), pSoldier->position().direction() );

                // END AI actions
                CancelAIAction( pSoldier, TRUE );
            }
        }
    }
}

void AddManToTeam( INT8 bTeam )
{
    // ATE: If not loading game!
    if( !( gTacticalStatus.uiFlags & LOADING_SAVED_GAME ) )
    {
        // Increment men in sector number and publish activity atomically.
        (void)AddJa2TacticalTeamMember(
            static_cast<std::size_t>( bTeam ) );
        if ( bTeam == ENEMY_TEAM )
        {
            gTacticalStatus.bOriginalSizeOfEnemyForce++;
        }
    }
}

void RemoveManFromTeam( INT8 bTeam )
{
    // ATE; if not loading game!
    if( !( gTacticalStatus.uiFlags & LOADING_SAVED_GAME ) )
    {
        bool underflow = false;
		std::int16_t observedCount = 0;
        (void)RemoveJa2TacticalTeamMember(
            static_cast<std::size_t>( bTeam ), underflow, observedCount );
        if (underflow)
        {
#ifdef JA2BETAVERSION
            ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_BETAVERSION, L"Number of people on team %d dropped to %d", bTeam, observedCount );
#endif
        }
    }
}

void RemoveSoldierFromTacticalSector( TacticalActor *pSoldier, BOOLEAN fAdjustSelected )
{
    SoldierID   ubID;
    TacticalActor *pNewSoldier;

    // reset merc's opplist
    InitSoldierOppList( pSoldier );

    // Remove!
    (void)TacticalActorWorldPlacement::removeFromGrid(*pSoldier );

    RemoveJa2ActiveTacticalActor(
        GetJa2TacticalEntityId(*pSoldier));

    pSoldier->roster().inSector() = FALSE;

    // Select next avialiable guy....
    if ( fAdjustSelected )
    {
        if ( GetCurrentScreen() == GAME_SCREEN )
        {
            if ( gusSelectedSoldier == pSoldier->identity().id()   )
            {
                ubID = FindNextActiveAndAliveMerc( pSoldier, FALSE, FALSE );

                if ( ubID != NOBODY && ubID != gusSelectedSoldier )
                {
                    SelectSoldier( ubID, FALSE, FALSE );
                }
                else
                {
                    // OK - let's look for another squad...
                    pNewSoldier = FindNextActiveSquad( pSoldier );

                    if ( pNewSoldier != pSoldier )
                    {
                        // Good squad found!
                        SelectSoldier( pNewSoldier->identity().id(), FALSE, FALSE );
                    }
                    else
                    {
                        // if here, make nobody
                        gusSelectedSoldier = NOBODY;
                    }
                }
            }
            UpdateTeamPanelAssignments( );
        }
        else
        {
            gusSelectedSoldier = NOBODY;

            if ( GetCurrentScreen() == GAME_SCREEN )
            {
                // otherwise, make sure interface is team panel...
                UpdateTeamPanelAssignments( );
                SetCurrentInterfacePanel( (UINT8)TEAM_PANEL );
            }
        }
    }

}


static void    DoneFadeOutDueToDeath( )
{
    // Quit game....
    InternalLeaveTacticalScreen( MAINMENU_SCREEN );
    //SetPendingNewScreen( MAINMENU_SCREEN );
}

void EndBattleWithUnconsciousGuysCallback( UINT8 bExitValue )
{
    // Enter mapscreen.....
    if (!is_client)
    {
        CheckAndHandleUnloadingOfCurrentWorld();
    }
    else    
    {
        ScreenMsg( FONT_LTGREEN, MSG_CHAT, MPClientMessage[40] );
        if(!cDisableSpectatorMode)
        {
            gTacticalStatus.uiFlags |= SHOW_ALL_MERCS;//hayden
            ScreenMsg( FONT_YELLOW, MSG_CHAT, MPClientMessage[41] );
        }
        else 
			ScreenMsg( FONT_LTBLUE, MSG_CHAT, MPClientMessage[74] );

        teamwiped();
    }
}


void InitializeTacticalStatusAtBattleStart( )
{
    INT8        bLoop;
    SoldierID   cnt;
    TacticalActor *pSoldier;

    gTacticalStatus.ubArmyGuysKilled = 0;
    gTacticalStatus.bOriginalSizeOfEnemyForce = 0;

    gTacticalStatus.fPanicFlags = 0;
    gTacticalStatus.fEnemyFlags = 0;
    for ( bLoop = 0; bLoop < NUM_PANIC_TRIGGERS; bLoop++ )
    {
        gTacticalStatus.sPanicTriggerGridNo[ bLoop ] = NOWHERE;
        gTacticalStatus.bPanicTriggerIsAlarm[ bLoop ] = FALSE;
        gTacticalStatus.ubPanicTolerance[ bLoop ] = 0;
    }

    for( bLoop = 0; bLoop < MAXTEAMS; bLoop++ )
    {
        gTacticalStatus.Team[ bLoop ].ubLastMercToRadio = NOBODY;
        gTacticalStatus.Team[ bLoop ].bAwareOfOpposition = FALSE;
    }

    gTacticalStatus.ubTheChosenOne  = NOBODY;

    ClearIntList();

    // make sure none of our guys have leftover shock values etc
    for ( cnt = gTacticalStatus.Team[ 0 ].bFirstID; cnt <= gTacticalStatus.Team[ 0 ].bLastID; ++cnt )
    {
        pSoldier = GetJa2SoldierRepository().resolve(cnt.i);
        pSoldier->suppression().shock() = 0;
        pSoldier->movementMetrics().clearTurnDistance();
    }

    // loop through everyone; clear misc flags
    for ( cnt = 0; cnt <= gTacticalStatus.Team[ CIV_TEAM ].bLastID; ++cnt )
    {
        GetJa2SoldierRepository()
            .resolve(cnt.i)
            ->featureFlags().eventFlags() = 0;
    }
}


static void    DoneFadeOutDemoCreatureLevel( )
{
    // OK, insertion data found, enter sector!
    SetCurrentWorldSector( 1, 16, 0 );

    FadeInGameScreen( );
}


static void DemoEndOKCallback( INT8 bExitCode )
{
}

void HandleEndDemoInCreatureLevel( )
{
}


void DeathTimerCallback( )
{
    const bool creatures = GetTacticalTeamMenInSector(CREATURE_TEAM) > GetTacticalTeamMenInSector(ENEMY_TEAM);
    if (DeferDedicatedCoopBattleNotice(creatures ? DedicatedCoopBattleNoticeKind::DefeatedByCreatures :
            DedicatedCoopBattleNoticeKind::Defeated)) return;
    if (GetTacticalTeamMenInSector( CREATURE_TEAM ) > GetTacticalTeamMenInSector( ENEMY_TEAM ) )
    {
        DoMessageBox( MSG_BOX_BASIC_STYLE, LargeTacticalStr[ LARGESTR_NOONE_LEFT_CAPABLE_OF_BATTLE_AGAINST_CREATURES_STR ], GAME_SCREEN, ( UINT8 )MSG_BOX_FLAG_OK, EndBattleWithUnconsciousGuysCallback, NULL );
    }
    else
    {
        DoMessageBox( MSG_BOX_BASIC_STYLE, LargeTacticalStr[ LARGESTR_NOONE_LEFT_CAPABLE_OF_BATTLE_STR ], GAME_SCREEN, ( UINT8 )MSG_BOX_FLAG_OK, EndBattleWithUnconsciousGuysCallback, NULL );
    }
}

// The enemy takes three prisoners at most, and the way out may be closed: whoever is left fights on.
// Stock's box closes over them again. A dedicated server's notice would end a battle that is not over.
static bool DedicatedCoopFightGoesOnAfterCapture()
{
    if (!DedicatedCoopProcessConfigured()) return false;
    if (IsJa2TacticalCombatActive()) return true;
    for (SoldierID id = gTacticalStatus.Team[gbPlayerNum].bFirstID; id <= gTacticalStatus.Team[gbPlayerNum].bLastID; ++id)
    {
        const TacticalActor* const merc = GetJa2SoldierRepository().resolve(id.i);
        if (merc && merc->roster().active() && merc->roster().inSector() && merc->vitals().health() > 0 &&
            !merc->deployment().isBetweenSectors() && !(merc->status().flags() & SOLDIER_VEHICLE) &&
            merc->assignment().current() != ASSIGNMENT_POW) return true;
    }
    return false;
}

void CaptureTimerCallback( )
{
    if (DedicatedCoopFightGoesOnAfterCapture())
    {
        ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, LargeTacticalStr[gfSurrendered ? 3 : LARGESTR_HAVE_BEEN_CAPTURED]);
        gfSurrendered = FALSE;
        return;
    }
    if (DeferDedicatedCoopBattleNotice(gfSurrendered ? DedicatedCoopBattleNoticeKind::Surrendered :
            DedicatedCoopBattleNoticeKind::Captured))
    {
        gfSurrendered = FALSE;
        return;
    }
    if( gfSurrendered )
    {
        DoMessageBox( MSG_BOX_BASIC_STYLE, LargeTacticalStr[ 3 ], GAME_SCREEN, ( UINT8 )MSG_BOX_FLAG_OK, EndBattleWithUnconsciousGuysCallback, NULL );
    }
    else
    {
        DoMessageBox( MSG_BOX_BASIC_STYLE, LargeTacticalStr[ LARGESTR_HAVE_BEEN_CAPTURED ], GAME_SCREEN, ( UINT8 )MSG_BOX_FLAG_OK, EndBattleWithUnconsciousGuysCallback, NULL );
    }
    gfSurrendered = FALSE;
}

void DoPOWPathChecks( )
{
    TacticalActor *pSoldier;

	BOOLEAN is_this_tixa = (gWorldSectorX == gModSettings.ubTixaPrisonSectorX && gWorldSectorY == gModSettings.ubTixaPrisonSectorY);

    // loop through all mercs on our team and if they are POWs in sector, do POW path check and
    // put on a squad if available
    for ( SoldierID iLoop = gTacticalStatus.Team[ gbPlayerNum ].bFirstID; iLoop <= gTacticalStatus.Team[ gbPlayerNum ].bLastID; ++iLoop )
    {
        pSoldier = GetJa2SoldierRepository().resolve(iLoop.i);

        if ( pSoldier->roster().active() && pSoldier->roster().inSector() && pSoldier->assignment().current() == ASSIGNMENT_POW )
        {
            // check to see if POW has been freed!
            // this will be true if a path can be made from the POW to either of 3 gridnos
            // 10492 (hallway) or 10482 (outside), or 9381 (outside)
            if (FindBestPath( pSoldier, is_this_tixa ? gModSettings.iTixaPrisonPOWGetFreeGridNo[0] : gModSettings.iInitialPOWGetFreeGridNo[0], 0, WALKING, NO_COPYROUTE, PATH_THROUGH_PEOPLE))
            {
                // drop out of if
            }
            else if (FindBestPath( pSoldier, is_this_tixa ? gModSettings.iTixaPrisonPOWGetFreeGridNo[1] : gModSettings.iInitialPOWGetFreeGridNo[1], 0, WALKING, NO_COPYROUTE, PATH_THROUGH_PEOPLE))
            {
                // drop out of if
            }
            else if (FindBestPath( pSoldier, is_this_tixa ? gModSettings.iTixaPrisonPOWGetFreeGridNo[2] : gModSettings.iInitialPOWGetFreeGridNo[2], 0, WALKING, NO_COPYROUTE, PATH_THROUGH_PEOPLE))
            {
                // drop out of if
            }
            else
            {
                continue;
            }
            // free! free!
            // put them on any available squad
            pSoldier->aiBehavior().neutral() = FALSE;
            AddCharacterToAnySquad( pSoldier );
            TacticalActorBattleSounds::play(*pSoldier,  BATTLE_SOUND_COOL1 );

            // Decrement amount of prisoners
            if (gStrategicStatus.ubNumCapturedForRescue > 0)
            {
                gStrategicStatus.ubNumCapturedForRescue--;
            }
        }
    }
}

BOOLEAN HostileCiviliansPresent( )
{
    TacticalActor *       pSoldier;

    if ( IsTacticalTeamActive( CIV_TEAM ) == FALSE )
    {
        return( FALSE );
    }

    for ( SoldierID iLoop = gTacticalStatus.Team[ CIV_TEAM ].bFirstID; iLoop <= gTacticalStatus.Team[ CIV_TEAM ].bLastID; ++iLoop )
    {
        pSoldier = GetJa2SoldierRepository().resolve(iLoop.i);

        if ( pSoldier->roster().active() && pSoldier->roster().inSector() && pSoldier->vitals().health() > 0 && !pSoldier->aiBehavior().neutral() )
        {
            return( TRUE );
        }
    }

    return( FALSE );
}

BOOLEAN HostileCiviliansWithGunsPresent( )
{
    TacticalActor *pSoldier;

    if ( IsTacticalTeamActive( CIV_TEAM ) == FALSE )
    {
        return( FALSE );
    }

    for ( SoldierID iLoop = gTacticalStatus.Team[ CIV_TEAM ].bFirstID; iLoop <= gTacticalStatus.Team[ CIV_TEAM ].bLastID; ++iLoop )
    {
        pSoldier = GetJa2SoldierRepository().resolve(iLoop.i);

        if ( pSoldier->roster().active() && pSoldier->roster().inSector() && pSoldier->vitals().health() > 0 && !pSoldier->aiBehavior().neutral() )
        {
            if ( FindAIUsableObjClass( pSoldier, IC_WEAPON ) == -1 )
            {
                return( TRUE );
            }

        }
    }

    return( FALSE );
}

BOOLEAN HostileBloodcatsPresent( )
{
    TacticalActor *pSoldier;

    if ( IsTacticalTeamActive( CREATURE_TEAM ) == FALSE )
    {
        return( FALSE );
    }

    for ( SoldierID iLoop = gTacticalStatus.Team[ CREATURE_TEAM ].bFirstID; iLoop <= gTacticalStatus.Team[ CREATURE_TEAM ].bLastID; ++iLoop )
    {
        pSoldier = GetJa2SoldierRepository().resolve(iLoop.i);

        //KM : Aug 11, 1999 -- Patch fix:   Removed the check for bNeutral. Bloodcats automatically become hostile
        //      on site.    Because the check used to be there, it was possible to get into a 2nd battle elsewhere
        //   which is BAD BAD BAD!
        if ( pSoldier->roster().active() && pSoldier->roster().inSector() && pSoldier->vitals().health() > 0 && pSoldier->identity().bodyType() == BLOODCAT )
        {
            return( TRUE );
        }
    }

    return( FALSE );
}

BOOLEAN HostileZombiesPresent( )
{
    TacticalActor *pSoldier;

    if ( IsTacticalTeamActive( CREATURE_TEAM ) == FALSE )
    {
        return( FALSE );
    }

    for ( SoldierID iLoop = gTacticalStatus.Team[ CREATURE_TEAM ].bFirstID; iLoop <= gTacticalStatus.Team[ CREATURE_TEAM ].bLastID; ++iLoop )
    {
        pSoldier = GetJa2SoldierRepository().resolve(iLoop.i);

		if ( pSoldier && pSoldier->roster().active() && pSoldier->roster().inSector() && pSoldier->vitals().health() > 0 && TacticalActorConditions::isZombie(*pSoldier) )
        {
            return( TRUE );
        }
    }

    return( FALSE );
}

BOOLEAN HostileCreaturesPresent()
{
	TacticalActor* pSoldier;

	if ( IsTacticalTeamActive( CREATURE_TEAM ) == FALSE )
	{
		return( FALSE );
	}

		for ( SoldierID iLoop = gTacticalStatus.Team[CREATURE_TEAM].bFirstID; iLoop <= gTacticalStatus.Team[CREATURE_TEAM].bLastID; ++iLoop )
		{
			pSoldier = GetJa2SoldierRepository().resolve(iLoop.i);

		if ( pSoldier && pSoldier->roster().active() && pSoldier->roster().inSector() && pSoldier->vitals().health() > 0 )
		{
			return( TRUE );
		}
	}

	return( FALSE );
}

void HandleCreatureTenseQuote( )
{
    // WDS - make number of mercenaries, etc. be configurable
    SoldierID   ubMercsInSector[ CODE_MAXIMUM_NUMBER_OF_PLAYER_SLOTS ] = {};
    UINT16   ubNumMercs = 0;
    UINT16   ubChosenMerc;
    TacticalActor *pTeamSoldier;
    INT32 uiTime;


    // Check for quote seeing creature attacks....
    if ( gubQuest[ QUEST_CREATURES ] != QUESTDONE )
    {
        if ( gTacticalStatus.uiFlags & IN_CREATURE_LAIR )
        {
            if( !(IsJa2TacticalCombatActive() ) )
            {
                uiTime = GetJA2Clock( );

                if ( IsJa2TacticalCreatureTenseQuoteDue(
                        static_cast<UINT32>(uiTime)) )
                {
                    RecordJa2TacticalCreatureTenseQuoteTime(
                        static_cast<UINT32>(uiTime));

                    // set up soldier ptr as first element in mercptrs list
                    SoldierID cnt = gTacticalStatus.Team[ gbPlayerNum ].bFirstID;

                    // run through list
                    for ( ; cnt <= gTacticalStatus.Team[ gbPlayerNum ].bLastID; ++cnt )
                    {
                        pTeamSoldier =
                            GetJa2SoldierRepository().resolve(cnt.i);
                        // Add guy if he's a candidate...
                        if ( OK_INSECTOR_MERC( pTeamSoldier ) && !AM_AN_EPC( pTeamSoldier ) && !( pTeamSoldier->status().flags() & SOLDIER_GASSED ) && !(AM_A_ROBOT( pTeamSoldier )) && !pTeamSoldier->assignment().isAsleep() )
                        {
                            ubMercsInSector[ ubNumMercs ] = cnt;
                            ubNumMercs++;
                        }
                    }

                    // If we are > 0
                    if ( ubNumMercs > 0 )
                    {
                        ubChosenMerc = (UINT16)Random( ubNumMercs );

                        DoCreatureTensionQuote(
                            GetJa2SoldierRepository().resolve(
                                ubMercsInSector[ ubChosenMerc ].i) );
                    }

                    // Adjust delay....
                    SetJa2TacticalCreatureTenseQuoteDelay(
                        static_cast<UINT16>(60 + Random(60)));

                }
            }
        }
    }
}


void DoCreatureTensionQuote( TacticalActor *pSoldier )
{
    INT32   iRandomQuote;
    BOOLEAN fCanDoQuote = TRUE;
    INT32   iQuoteToUse;

    // Check for playing smell quote....
    iRandomQuote = Random( 3 );

    switch( iRandomQuote )
    {
        case 0:

            iQuoteToUse = QUOTE_SMELLED_CREATURE;
            if ( !pSoldier->dialogue().hasSaid(SOLDIER_QUOTE_SAID_SMELLED_CREATURE) )
            {
                // set flag
                pSoldier->dialogue().markSaid(SOLDIER_QUOTE_SAID_SMELLED_CREATURE);
            }
            else
            {
                fCanDoQuote = FALSE;
            }
            break;

        case 1:

            iQuoteToUse = QUOTE_TRACES_OF_CREATURE_ATTACK;
            if ( !pSoldier->dialogue().hasSaid(SOLDIER_QUOTE_SAID_SPOTTING_CREATURE_ATTACK) )
            {
                // set flag
                pSoldier->dialogue().markSaid(SOLDIER_QUOTE_SAID_SPOTTING_CREATURE_ATTACK);
            }
            else
            {
                fCanDoQuote = FALSE;
            }
            break;

        case 2:

            iQuoteToUse = QUOTE_WORRIED_ABOUT_CREATURE_PRESENCE;
            if ( !pSoldier->dialogue().hasSaid(SOLDIER_QUOTE_SAID_WORRIED_ABOUT_CREATURES) )
            {
                // set flag
                pSoldier->dialogue().markSaid(SOLDIER_QUOTE_SAID_WORRIED_ABOUT_CREATURES);
            }
            else
            {
                fCanDoQuote = FALSE;
            }
            break;
        default:
            AssertMsg(0, "Invalid quote");
            return;
    }

    if ( fCanDoQuote )
    {
        TacticalCharacterDialogue( pSoldier, (INT16)iQuoteToUse );
    }
}

// Kaiden: Taken from UB to reveal all items after combat.
void RevealAllDroppedEnemyItems()
{
    UINT32 uiCnt=0;

    //loop through all the items
    for(uiCnt=0; uiCnt<guiNumWorldItems; uiCnt++ )
    {
        //if the item exists AND the item was droppped from an enemy
        if( gWorldItems[ uiCnt ].fExists && gWorldItems[ uiCnt ].usFlags & WORLD_ITEM_DROPPED_FROM_ENEMY )
        {
            gWorldItems[ uiCnt ].bVisible = VISIBLE;
        }
    }

    // Make team look for items
    AllSoldiersLookforItems( TRUE );

}


// HEADROCK HAM 3.2: This function from HAM 2.9 makes a character look around himself and try to find friends. Dead
// friends lower the result, while more friends (ESP good leaders) will raise the result. The result can then be used
// for any purpose, although this was written specifically to alter a character's suppression tolerance.

INT8 CheckStatusNearbyFriendlies( TacticalActor *pSoldier )
{
    TacticalActor * pLeader;
    INT16 sEffectiveLeadership = 0;
    INT16 sEffectiveRangeToLeader = 0;
    INT16 sBestLeader = 0;
    INT16 sFriendBonus = 0;
    INT8 bLevelDifference = 0;

    // Run through each friendly.
    for ( SoldierID iCounter = gTacticalStatus.Team[ pSoldier->roster().team() ].bFirstID ; iCounter <= gTacticalStatus.Team[ pSoldier->roster().team() ].bLastID ; ++iCounter )
    {
        pLeader = GetJa2SoldierRepository().resolve(iCounter.i);
        // Make sure that character is alive, not too shocked, and conscious, and of higher experience level
        // than the character being suppressed.
        if (pLeader != pSoldier && pLeader->roster().active() && pLeader->suppression().shock() < pLeader->statistics().leadership()/5 &&
                pLeader->vitals().health() >= OKLIFE )
        {
            bLevelDifference = pLeader->statistics().experienceLevel() - pSoldier->statistics().experienceLevel();
            // Calculate character's leadership and range/3
            sEffectiveLeadership = (EffectiveLeadership( pLeader ) - 25) / 15;
            sEffectiveRangeToLeader = PythSpacesAway( pSoldier->position().gridNo(), pLeader->position().gridNo() ) / 3;

            // SANDRO - add effective leadership and level to determine if we can help our friend to feel better :)
            if ( gGameOptions.fNewTraitSystem && HAS_SKILL_TRAIT( pLeader, SQUADLEADER_NT ) ) 
            {
                bLevelDifference += (gSkillTraitValues.ubSLEffectiveLevelAsStandby * NUM_SKILL_TRAITS( pLeader, SQUADLEADER_NT ));
                sEffectiveLeadership += (gSkillTraitValues.ubSLEffectiveLevelAsStandby * NUM_SKILL_TRAITS( pLeader, SQUADLEADER_NT ));
            }

            if ( bLevelDifference >= 0 )
            {
                // If leader is within range of his leadership stat
                if (sEffectiveRangeToLeader <= sEffectiveLeadership+1)
                {
                    // The difference in experience level is important!
                    sEffectiveLeadership += bLevelDifference;
                    // Reduce effective leadership with every 3 tiles of distance
                    sEffectiveLeadership -= sEffectiveRangeToLeader-1;

                    // If this is the best leader we've seen so far,
                    if (sEffectiveLeadership > sBestLeader)
                    {
                        // Set this as the best leader
                        sBestLeader = sEffectiveLeadership;
                    }
                    // Friends within range always give at least one tolerance bonus point.
                    sFriendBonus += 1;
                }
            }
        }
        // Incapacitated or heavily suppressed friends will not be good for our tolerance!
        else if ( (pLeader->suppression().shock() > pSoldier->suppression().shock() || pLeader->vitals().health() < OKLIFE) )
        {
            sEffectiveRangeToLeader = PythSpacesAway( pSoldier->position().gridNo(), pLeader->position().gridNo() );
            // If they are no more than 5 tiles away,
            if (sEffectiveRangeToLeader <= 5)
            {   
                // Penalty is based on the difference between experience levels, and the range between them,
                // and is never less than 1 point.
                sEffectiveLeadership = (pLeader->statistics().experienceLevel() - pSoldier->statistics().experienceLevel()) / __max(1,(sEffectiveRangeToLeader/2));
                sFriendBonus -= __max(1, sEffectiveLeadership);
            }
            // SANDRO - however, dead squadleader is very bad for our psychics
            if ( gGameOptions.fNewTraitSystem && HAS_SKILL_TRAIT( pLeader, SQUADLEADER_NT ) && 
                    ( pLeader->status().flags() & SOLDIER_DEAD ) && sEffectiveRangeToLeader <= 10 )
            {
                sFriendBonus -= ( gSkillTraitValues.ubSLDeathMoralelossMultiplier * NUM_SKILL_TRAITS( pLeader, SQUADLEADER_NT ));
            }
        }
    }

    // If we did find someone who's a good enough leader to help us out,
    if (sBestLeader > 0)
    {
        // Add his leadership bonus, minus the point we got for him before. He'll give at least one
        // point, like anybody else.
        sFriendBonus += max(sBestLeader-1, 1);
    }

    // Add no more than five points for nearby friends.
    sFriendBonus = min(sFriendBonus, 5);
    sFriendBonus = max(sFriendBonus, -5);

	return sFriendBonus;
}

// sevenfm: simplified version
INT8 CheckStatusNearbyFriendliesSimple(TacticalActor *pSoldier)
{
	TacticalActor * pFriend;
	FLOAT iFriendBonus = 0.0f;
	FLOAT iModifier;
	INT16 sDistance;
	INT16 sMinDistance = TACTICAL_RANGE / 4;

	if (!pSoldier || !pSoldier->roster().active() || TileIsOutOfBounds(pSoldier->position().gridNo()) || !IS_MERC_BODY_TYPE(pSoldier) || pSoldier->vitals().health() < OKLIFE || TacticalActorConditions::isCowering(*pSoldier) || TacticalActorConditions::isUnconscious(*pSoldier))
	{
		return 0;
	}

	// Run through each friendly.
	for ( SoldierID ubFriend = gTacticalStatus.Team[ pSoldier->roster().team() ].bFirstID ; ubFriend <= gTacticalStatus.Team[ pSoldier->roster().team() ].bLastID ; ++ubFriend)
	{
		pFriend = GetJa2SoldierRepository().resolve(ubFriend.i);

		// Make sure that character is alive and active
		if (pFriend && 
			pFriend != pSoldier && 
			pFriend->roster().active() &&
			IS_MERC_BODY_TYPE(pFriend) &&
			!TileIsOutOfBounds(pFriend->position().gridNo()) &&
			//LocationToLocationLineOfSightTest(pSoldier->sGridNo, pSoldier->position().level(), pFriend->sGridNo, pFriend->position().level(), TRUE, CALC_FROM_ALL_DIRS))
			SoldierToSoldierLineOfSightTest(pSoldier, pFriend, TRUE, CALC_FROM_ALL_DIRS))
		{
			sDistance = PythSpacesAway(pSoldier->position().gridNo(), pFriend->position().gridNo());

			iModifier = 1.0f;

			if (pFriend->vitals().health() < OKLIFE)
			{
				// dying, negative effect
				iModifier = -1.0f;
			}
			else if (TacticalActorConditions::isCowering(*pFriend) || TacticalActorConditions::isUnconscious(*pFriend))
			{
				// suppressed, negative modifier
				iModifier = -0.5f;
			}

			// modifier depends on distance
			iModifier = iModifier * (FLOAT)sMinDistance / (FLOAT)max(sMinDistance, sDistance);

			iFriendBonus += iModifier;
		}
	}

	// Add no more than five points for nearby friends.
	iFriendBonus = min(iFriendBonus, 5.0f);
	iFriendBonus = max(iFriendBonus, -5.0f);

	return (INT8)iFriendBonus;
}

void SetMsgBoxForPlayerBeNotifiedOfSomeoneElseInSector()
{
    //if the player in the same sector as MANUEL
    if( !CanMsgBoxForPlayerToBeNotifiedOfSomeoneElseInSector() )
    {
        return;
    }

    gJa25SaveStruct.fShouldMsgBoxComeUpSayingSomeoneImportantIsInSector = TRUE;
}

void HandleThePlayerBeNotifiedOfSomeoneElseInSector()
{
    //if we shouldnt be here, get out
    if( !gJa25SaveStruct.fShouldMsgBoxComeUpSayingSomeoneImportantIsInSector )
    {
        return;
    }

    //if somehting else is going on, leave
    if( gTacticalStatus.fAutoBandageMode ||
            DialogueActive( ) ||
            gTacticalStatus.fAutoBandagePending ||
            GetPendingNewScreen() == MSG_BOX_SCREEN ||
            GetCurrentScreen() == MSG_BOX_SCREEN ||
            AreWeInAUIMenu( )
      )
    {
        return;
    }

    gJa25SaveStruct.fShouldMsgBoxComeUpSayingSomeoneImportantIsInSector = FALSE;

    //if the player in the same sector as MANUEL
    if( !CanMsgBoxForPlayerToBeNotifiedOfSomeoneElseInSector() )
    {
        return;
    }

    DoMessageBox( MSG_BOX_BASIC_STYLE, zNewTacticalMessages[ TACT_MSG__SOMEONE_ELSE_IN_SECTOR ], GAME_SCREEN, ( UINT8 )MSG_BOX_FLAG_OK, NULL, NULL );

}

BOOLEAN CanMsgBoxForPlayerToBeNotifiedOfSomeoneElseInSector()
{
    // ATE: if this is a custom map, return
    /*  if ( gbWorldSectorZ == 0 )
        {
        if ( SectorInfo[ SECTOR( gWorldSectorY, gWorldSectorX ) ].fCustomSector )
        {
        return( FALSE );
        }
        }
     */
    if( ( gWorldSectorX == gMercProfiles[ MANUEL_UB ].sSectorX && gWorldSectorY == gMercProfiles[ MANUEL_UB ].sSectorY && gbWorldSectorZ == gMercProfiles[ MANUEL_UB ].bSectorZ ) )
    {
        //IF MANUEL is already hired
        if( gMercProfiles[ MANUEL_UB ].ubMiscFlags & PROFILE_MISC_FLAG_RECRUITED )
        {
            //then we shouldnt display the message
            return( FALSE );
        }

        return( TRUE );
    }

    return( FALSE );
}


UINT16 NumMercsOnPlayerTeam( )
{
    INT32 cnt;
    TacticalActor   *pSoldier;
    UINT16 ubCount = 0;

    cnt = gTacticalStatus.Team[ OUR_TEAM ].bFirstID;

    // look for all mercs on the same team,
    for ( ; cnt <= gTacticalStatus.Team[ OUR_TEAM ].bLastID; ++cnt )
    {
        pSoldier = GetJa2SoldierRepository().resolve(cnt);
        if( pSoldier->roster().active() && pSoldier->vitals().health() > 0 )
        {
            ubCount++;
        }
    }

    return( ubCount );
}

void HandleDisplayingOfPlayerLostDialogue( )
{
    //if the laptop transmitter is broken, and the player doesnt have any other team members
    if( gubQuest[ QUEST_FIX_LAPTOP ] != QUESTDONE &&  NumMercsOnPlayerTeam( ) == 0 && gGameUBOptions.LaptopQuestEnabled == TRUE )
    {
        gJa25SaveStruct.ubDisplayPlayerLostMsgBox   = 1;    
    }
}

static SoldierID prisonerdialoguetargetID = NOBODY;

static void TurnCoatAttemptMessageBoxCallBack( UINT8 ubExitValue )
{
	// check ubExitValue to see whether we actually want to go through (2)
	if ( ubExitValue != 2
		|| prisonerdialoguetargetID == NOBODY 
		|| gusSelectedSoldier == NOBODY )
		return;

	TacticalActor* pSoldier =
        GetJa2SoldierRepository().resolve(prisonerdialoguetargetID.i);
    TacticalActor* selectedSoldier =
        GetJa2SoldierRepository().resolve(gusSelectedSoldier.i);

	if ( !pSoldier || !selectedSoldier )
		return;

	ResolveTurncoatAttempt( selectedSoldier, pSoldier, DropDownTemplate<DROPDOWNNR_MSGBOX_1>::getInstance().GetSelectedEntryKey() );
}

// What the box above ends in: the co-op server asks the player on their own screen first.
void ResolveTurncoatAttempt( TacticalActor* selectedSoldier, TacticalActor* pSoldier, INT16 approachselected )
{
	UINT8 approachchance =
		TacticalActorTurncoats::convictionChance(
			*selectedSoldier,
			pSoldier->identity().id(),
			approachselected);

	// you can never turn a VIP (though we don't tell the player if someone is a VIP, lest they have an exploit to find out)
	if ( pSoldier->featureFlags().primaryFlags() & SOLDIER_VIP )
		approachchance = 0;

	// as using random numbers to pass the check would result in players savescumming, use a number based on the soldier's stats
	UINT32 soldierconsistentnumber = ( 23 * EffectiveAgility( pSoldier, FALSE ) + 83 * EffectiveExplosive( pSoldier ) + 19 * EffectiveMarksmanship( pSoldier ) + 92 * pSoldier->vitals().maximumHealth() ) % 100;

	if ( soldierconsistentnumber < approachchance )
	{
		pSoldier->featureFlags().secondaryFlags() |= SOLDIER_TURNCOAT;

		AddOneTurncoat( pSoldier->deployment().sectorX(), pSoldier->deployment().sectorY(), pSoldier->roster().soldierClass() );

		ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, szTurncoatText[0], pSoldier->GetName() );

		// increase intel penalty. We can only try to convert enemies if the penalty is low, and having a high penalty means we can't mine intel for a few hours but have to hide
		selectedSoldier->skillState().cooldown(SOLDIER_COOLDOWN_INTEL_PENALTY) += 1;

		StatChange( selectedSoldier, EXPERAMT, 2, FROM_SUCCESS );
		StatChange( selectedSoldier, LDRAMT, 4, FROM_SUCCESS );
	}
	else
	{
		ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, szTurncoatText[1], pSoldier->GetName() );

		// increase intel penalty. We can only try to convert enemies if the penalty is low, and having a high penalty means we can't mine intel for a few hours but have to hide
		selectedSoldier->skillState().cooldown(SOLDIER_COOLDOWN_INTEL_PENALTY) += 4;

		StatChange( selectedSoldier, EXPERAMT, 1, FROM_FAILURE );
		StatChange( selectedSoldier, LDRAMT, 1, FROM_FAILURE );
	}

	// explain that suspicion is so high that we have to stop
	if ( selectedSoldier->skillState().cooldown(SOLDIER_COOLDOWN_INTEL_PENALTY) >= 20 )
		ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, szTurncoatText[2] );

	// use up resources spent, regardless of whether or not we were successful
	if ( approachselected == 3 )
	{
		INT32 bribeamount = 10 * min( 10, CurrentPlayerProgressPercentage() );

		// substract money spent
		AddTransactionToPlayersBook ( TRANSFER_FUNDS_TO_MERC, selectedSoldier->identity().profile(), GetWorldTotalMin(), -bribeamount );
	}
	else if ( approachselected == 4 )
	{
		int intelbribeneeded = max( 2, ( CurrentPlayerProgressPercentage() + 5 ) / 10 );

		AddIntel( -intelbribeneeded, TRUE );
	}
	
	// spend AP
	DeductPoints( selectedSoldier, APBPConstants[AP_TALK], 0, UNTRIGGERED_INTERRUPT );

	//ReduceAttackBusyCount();
}

CHAR16 gTurncoatDropdownText[4][256];

// The ways there are to talk to this soldier: a bribe only while there is money or intel for it.
std::vector<TURNCOAT_APPROACH> GetTurncoatApproaches( TacticalActor* selectedSoldier, SoldierID target )
{
	std::vector<TURNCOAT_APPROACH> approaches;
	const INT32 progress = CurrentPlayerProgressPercentage();
	for ( INT16 cnt = 1; cnt <= 4; ++cnt )
	{
		INT32 price = 0;
		if ( cnt == 3 )
		{
			price = 10 * min( 10, progress );
			if ( price > GetCurrentBalance() ) continue;
		}
		else if ( cnt == 4 )
		{
			price = max( 2, ( progress + 5 ) / 10 );
			if ( price > GetIntel() ) continue;
		}
		approaches.push_back( { cnt, price, TacticalActorTurncoats::convictionChance( *selectedSoldier, target, cnt ) } );
	}
	return approaches;
}

void HandleTurncoatAttempt( TacticalActor* pSoldier )
{
    TacticalActor* selectedSoldier =
        GetJa2SoldierRepository().resolve(gusSelectedSoldier.i);
	// abort if bad pointer, or not an enemy and not a capturable civilian
	if ( pSoldier
        && selectedSoldier
		&& pSoldier->roster().team() == ENEMY_TEAM
		&& pSoldier->identity().profile() == NO_PROFILE
		&& !( pSoldier->featureFlags().secondaryFlags() & SOLDIER_TURNCOAT )
		&& !gTacticalStatus.Team[ENEMY_TEAM].bAwareOfOpposition
		&& !TacticalActorCovertOps::recognizesCombatant(*pSoldier, gusSelectedSoldier) )
	{
		// remember the target's ID
		prisonerdialoguetargetID = pSoldier->identity().id();

		std::vector<std::pair<INT16, STR16> > dropdownvector_1;
		for ( const TURNCOAT_APPROACH& approach : GetTurncoatApproaches( selectedSoldier, prisonerdialoguetargetID ) )
		{
			if ( approach.sKey <= 2 )
				swprintf( gTurncoatDropdownText[approach.sKey - 1], szTurncoatText[approach.sKey + 2], approach.ubChance );
			else
				swprintf( gTurncoatDropdownText[approach.sKey - 1], szTurncoatText[approach.sKey + 2], approach.iPrice, approach.ubChance );
			dropdownvector_1.push_back( std::make_pair( approach.sKey, gTurncoatDropdownText[approach.sKey - 1] ) );
		}

		DropDownTemplate<DROPDOWNNR_MSGBOX_1>::getInstance().SetEntries( dropdownvector_1 );

		wcscpy( gzUserDefinedButton1, szTurncoatText[8] );
		wcscpy( gzUserDefinedButton2, pEpcMenuStrings[4] );

		DoMessageBox( MSG_BOX_BASIC_STYLE, szTurncoatText[7], GAME_SCREEN, ( MSG_BOX_FLAG_GENERIC_TWO_BUTTONS | MSG_BOX_FLAG_DROPDOWN_1 ),
			TurnCoatAttemptMessageBoxCallBack, NULL );
	}
}

static void EscapeTimerCallback()
{
    const bool chanceToEscape = Chance(75);
    bool escaped = false;
    // Look for an escape direction for remaining mercs
    std::array<WorldDirections, 4> possibleEscapeDirections{ NORTH, EAST, SOUTH, WEST };
    if (GetGameSimulationRandomSource() != nullptr)
    {
        for (std::size_t remaining = possibleEscapeDirections.size();
             remaining > 1; --remaining)
        {
            std::swap(possibleEscapeDirections[remaining - 1],
                      possibleEscapeDirections[Random(
                          static_cast<UINT32>(remaining))]);
        }
    }
    else
    {
        std::random_device rd;
        std::mt19937 g(rd());
        std::shuffle(possibleEscapeDirections.begin(),
                     possibleEscapeDirections.end(), g);
    }

    for (const auto direction : possibleEscapeDirections)
    {
        if (IsEscapeDirectionValid(direction) && chanceToEscape && gbWorldSectorZ == 0) // There is no escaping underground! For now..
        {
            escaped = true;
            ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, szPrisonerTextStr[STR_PRISONER_ESCAPE]);

            JumpIntoEscapedSector(direction);
            break;
        }
    }

    if (!escaped)
    {
        ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, szPrisonerTextStr[STR_PRISONER_NO_ESCAPE]);
    }
}

void AttemptToCapturePlayerSoldiers()
{
    if ( GetGameContext().capabilities().isUnfinishedBusiness() )
    {
        ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, szPrisonerTextStr[STR_PRISONER_REFUSE_TAKE_PRISONERS]);
        return;
    }

    // in order for this to work, there must be no militia present, the enemy must not already have offered asked you to surrender, and certain quests may not be active
    if (!(gTacticalStatus.fEnemyFlags & ENEMY_OFFERED_SURRENDER) && GetTacticalTeamMenInSector( MILITIA_TEAM ) == 0)
    {
        gTacticalStatus.fEnemyFlags |= ENEMY_OFFERED_SURRENDER;

        if (gubQuest[QUEST_HELD_IN_ALMA] == QUESTNOTSTARTED || gubQuest[QUEST_HELD_IN_TIXA] == QUESTNOTSTARTED || gubQuest[QUEST_INTERROGATION] == QUESTNOTSTARTED)
        {
            BeginCaptureSquence();
            const UINT8 currentPOWs = gStrategicStatus.ubNumCapturedForRescue;
            // Do capture
            SoldierID i = gTacticalStatus.Team[gbPlayerNum].bFirstID;
            SoldierID const lastID = gTacticalStatus.Team[gbPlayerNum].bLastID;
            for ( ; i <= lastID; ++i )
            {
                TacticalActor *pSoldier =
                    GetJa2SoldierRepository().resolve(i.i);
                // Are we active and in sector
                if (pSoldier->roster().active() && pSoldier->roster().inSector() && pSoldier->assignment().current() != ASSIGNMENT_POW)
                {
                    if (pSoldier->vitals().health() != 0)
                    {
                        EnemyCapturesPlayerSoldier(pSoldier);
                    }
                }
            }
            EndCaptureSequence();

            if (currentPOWs < gStrategicStatus.ubNumCapturedForRescue)
            {
                gfSurrendered = TRUE;
            }
            else
            {
                ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, szPrisonerTextStr[STR_PRISONER_REFUSE_TAKE_PRISONERS]);
            }
        }
    }
    else
    {
        ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, szPrisonerTextStr[STR_PRISONER_REFUSE_TAKE_PRISONERS]);
    }

    if (gfSurrendered == TRUE)
    {
        // If we have any remaining active mercs in sector after capture, give them a chance to escape from the clutches of Deidranna's soldiers!
        bool activeMercs = false;

        SoldierID i = gTacticalStatus.Team[gbPlayerNum].bFirstID;
        SoldierID lastId = gTacticalStatus.Team[gbPlayerNum].bLastID;
        for ( ; i <= lastId; ++i )
        {
            TacticalActor *pSoldier =
                GetJa2SoldierRepository().resolve(i.i);
            // Are we active and in sector
            const bool inSector = (pSoldier->deployment().sectorX() == gWorldSectorX && pSoldier->deployment().sectorY() == gWorldSectorY && pSoldier->deployment().sectorZ() == gbWorldSectorZ);
            if (pSoldier->roster().active() && inSector && pSoldier->vitals().health() >= OKLIFE && pSoldier->assignment().current() != ASSIGNMENT_POW)
            {
                activeMercs = true;
                break;
            }
        }

        if (activeMercs)
        {
            SetCustomizableTimerCallbackAndDelay(500, EscapeTimerCallback, FALSE);
        }
        SetCustomizableTimerCallbackAndDelay(500, CaptureTimerCallback, FALSE);
        CheckForEndOfBattle(FALSE);
    }
}

// What comes of a button of the box below. fFromBox: the box is only closing now.
static void AnswerPrisonerTalk( UINT8 ubExitValue, BOOLEAN fFromBox )
{
    TacticalActor *pSoldier = NULL;
    TacticalActor *pSoldierToSurrender =
        GetJa2SoldierRepository().resolve(prisonerdialoguetargetID.i);
    TacticalActor *selectedSoldier =
        GetJa2SoldierRepository().resolve(gusSelectedSoldier.i);
    BOOLEAN success = FALSE;

    if ( !pSoldierToSurrender || !selectedSoldier )
    {
        ReduceAttackBusyCount();
        return;
    }

    if ( ubExitValue == 1 )
    {
        DeductPoints( selectedSoldier, APBPConstants[AP_TALK], 0, UNTRIGGERED_INTERRUPT );

        if ( !gGameExternalOptions.fEnemyCanSurrender )
        {
            StartCivQuote(pSoldierToSurrender);
            return;
        }

        // we have to remove the region, as we are calling a message from within a messagebox
        if ( fFromBox ) MSYS_RemoveRegion(&(gMsgBox.BackRegion) );

        // we determine the chance that enemy will surrender. This depends on the strength of our and their side
        UINT32 playersidestrength   = 0;
        UINT32 enemysidestrength    = 0;

        // player team
        SoldierID id = gTacticalStatus.Team[ gbPlayerNum ].bFirstID;
        SoldierID lastid  = gTacticalStatus.Team[ gbPlayerNum ].bLastID;
        for ( ; id <= lastid; ++id )
        {
            pSoldier = GetJa2SoldierRepository().resolve(id.i);
            if( pSoldier->roster().active() && ( pSoldier->deployment().sectorX() == gWorldSectorX ) && ( pSoldier->deployment().sectorY() == gWorldSectorY ) && ( pSoldier->deployment().sectorZ() == gbWorldSectorZ) )
            {
                // if we are disguised as a civilian, the enemy does not take us into the equation - he does not consider us
                if ( pSoldier->featureFlags().primaryFlags() & SOLDIER_COVERT_CIV )
                    ;
                // if we are disguised as a soldier, the enemy counts us on HIS team
                else if ( pSoldier->featureFlags().primaryFlags() & SOLDIER_COVERT_SOLDIER )
                    enemysidestrength +=
						TacticalActorModifiers::surrenderStrength(*pSoldier);
                else
                    // player side counts double, to put more emphasize on overwhelming the enemy with mercs and not just spamming militia
                    playersidestrength +=
						2 * TacticalActorModifiers::surrenderStrength(*pSoldier);
            }
        }

        // militia team
        id = gTacticalStatus.Team[ MILITIA_TEAM ].bFirstID;
        lastid  = gTacticalStatus.Team[ MILITIA_TEAM ].bLastID;
        for ( ; id <= lastid; ++id )
        {
            pSoldier = GetJa2SoldierRepository().resolve(id.i);
            if( pSoldier->roster().active() && ( pSoldier->deployment().sectorX() == gWorldSectorX ) && ( pSoldier->deployment().sectorY() == gWorldSectorY ) && ( pSoldier->deployment().sectorZ() == gbWorldSectorZ) )
            {
                playersidestrength +=
					TacticalActorModifiers::surrenderStrength(*pSoldier);
            }
        }

		GetSoldier( &pSoldier, gusSelectedSoldier );

		// if the merc asking for surrender is experienced in capitulation negotiations, we get a bonus to our strength
		if ( pSoldier )
			playersidestrength = (playersidestrength * (100 + TacticalActorModifiers::backgroundValue(*pSoldier, BG_PERC_CAPITULATION))) / 100;

		// Capturing profile-based NPCs would be desirable, but is a good way to break quests. Due to this, we don't allow capturing them.
		// As it would be odd if the entire enemy team surrenders apart from one guy, we don't allow surrender, no matter the surrender strength, if a hostile profile-based NPC is around.
		// We also don't allow surrender if the enemy has a tank.
		// We justify this storywise by these soldiers being very determined leaders who don't allow surrender categorically.
		BOOLEAN fNoSurrender = FALSE;
		
        // shadooow: rewritten to only check soldiers from the same team
        SoldierID firstid = gTacticalStatus.Team[pSoldierToSurrender->roster().team()].bFirstID;
		lastid = gTacticalStatus.Team[pSoldierToSurrender->roster().team()].bLastID;
        
		for (SoldierID id = firstid; id <= lastid; ++id )
		{
			pSoldier = GetJa2SoldierRepository().resolve(id.i);
			if (pSoldier->roster().active() && (pSoldier->deployment().sectorX() == gWorldSectorX) && (pSoldier->deployment().sectorY() == gWorldSectorY) && (pSoldier->deployment().sectorZ() == gbWorldSectorZ))
			{
				if (pSoldierToSurrender->roster().team() == CIV_TEAM)
				{
					// hostile civs with a profile cannot be captured, as stated above, the entire team cannot surrender
					if (!pSoldier->aiBehavior().neutral() && pSoldier->roster().side() == 1 && zCivGroupName[pSoldier->roster().civilianGroup()].fCanBeCaptured && pSoldier->identity().profile() != NO_PROFILE)
						fNoSurrender = TRUE;

					// a civilian can only be captured if his faction is allowed to. This should prevent the player from exploiting a huge numerical superiority against small enemy groups, like lone assassins.
					if (!TacticalActorConditions::canBeCaptured(*pSoldier))
						continue;

					// if a civilian is not neutral and on the enemy side, add his strength to the team
					enemysidestrength +=
						TacticalActorModifiers::surrenderStrength(*pSoldier);
				}
				else
				{
					enemysidestrength +=
						TacticalActorModifiers::surrenderStrength(*pSoldier);
					if (pSoldier->identity().profile() != NO_PROFILE || ARMED_VEHICLE(pSoldier) || ENEMYROBOT(pSoldier))
						fNoSurrender = TRUE;
				}
			}
		}

		// enemy team gets a bonus if it has officers around
		UINT8 officertype = OFFICER_NONE;
		if ( HighestEnemyOfficersInSector( officertype ) )
		{
			enemysidestrength = enemysidestrength * (1.0f + gGameExternalOptions.dEnemyOfficerSurrenderStrengthBonus * officertype);
		}

        // print out values
        if ( gGameExternalOptions.fDisplaySurrenderSValues )
            ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, New113Message[MSG113_SURRENDER_VALUES], playersidestrength, gGameExternalOptions.fSurrenderMultiplier * enemysidestrength );

        // perhaps this can be fleshed out more, for now, let's see if this is acceptable behaviour
		if ( !fNoSurrender && playersidestrength >= gGameExternalOptions.fSurrenderMultiplier * enemysidestrength )
        {
            // it is enough to simply set all soldiers to captured
            for ( SoldierID id = firstid; id <= lastid; ++id )
            {
                pSoldier = GetJa2SoldierRepository().resolve(id.i);
                if( pSoldier->roster().active() && ( pSoldier->deployment().sectorX() == gWorldSectorX ) && ( pSoldier->deployment().sectorY() == gWorldSectorY ) && ( pSoldier->deployment().sectorZ() == gbWorldSectorZ) )
                {
					// can this guy be captured?
					if ( !TacticalActorConditions::canBeCaptured(*pSoldier) )
						continue;

                    // only if not dying
                    if( pSoldier->vitals().health() >= OKLIFE )
                    {
                        pSoldier->featureFlags().primaryFlags() |= SOLDIER_POW;

                        // Remove as target
                        RemoveManAsTarget( pSoldier );
                    }
                }
            }
			
			// dynamic opinion: a merc caused the remaining enemies to give up
			if (gGameExternalOptions.fDynamicOpinions)
				HandleDynamicOpinionChange( selectedSoldier, OPINIONEVENT_BATTLE_TOOK_PRISONER, TRUE, TRUE );
        }
        else
        {
			if ( fNoSurrender )
				ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, szPrisonerTextStr[STR_PRISONER_REFUSE_SURRENDER_LEADER] );
			else
				ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, szPrisonerTextStr[STR_PRISONER_REFUSE_SURRENDER] );

            // if asking for surrender while undercover and the enemy refuses, he learns who you are, so he uncovers you
            if ( selectedSoldier->featureFlags().primaryFlags() & (SOLDIER_COVERT_CIV|SOLDIER_COVERT_SOLDIER) )
            {
                TacticalActorCovertOps::loseDisguise(*selectedSoldier);

				if ( gSkillTraitValues.fCOStripIfUncovered )
					TacticalActorCovertOps::strip(*selectedSoldier);

                ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, szCovertTextStr[STR_COVERT_SURRENDER_FAILED]  );
                ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, szCovertTextStr[STR_COVERT_UNCOVER_SINGLE], selectedSoldier->GetName()  );
            }
        }
    }
    // we offered to surrender OURSELVES TO the enemy
    else if ( ubExitValue == 2 )
    {
        DeductPoints( selectedSoldier, APBPConstants[AP_TALK], 0, UNTRIGGERED_INTERRUPT );

        if ( !gGameExternalOptions.fPlayerCanAsktoSurrender || pSoldierToSurrender->roster().team() == CREATURE_TEAM )
        {
            StartCivQuote( pSoldierToSurrender );
            return;
        }

        SetCustomizableTimerCallbackAndDelay(500, AttemptToCapturePlayerSoldiers, FALSE);
    }
	// we distract the enemy by essentially talking them to death
	else if ( ubExitValue == 3 )
	{
		DeductPoints( selectedSoldier, APBPConstants[AP_TALK], 0, UNTRIGGERED_INTERRUPT );

		// Flugente: if we are disguised and talk to a non-profile NPC, we will continue to 'chat' with the enemy as long as we aren't ordered to do something else.
		// This way we can easily order our spies to 'distract' enemies
		if ( GetSoldier( &pSoldier, gusSelectedSoldier ) &&
			pSoldier->roster().team() == gbPlayerNum &&
			pSoldierToSurrender->roster().team() == ENEMY_TEAM &&
			pSoldierToSurrender->identity().profile() == NO_PROFILE &&
			pSoldierToSurrender->aiBehavior().alertStatus() < STATUS_RED &&
			!TacticalActorCovertOps::recognizesCombatant(*pSoldierToSurrender, gusSelectedSoldier) )
		{
			// both soldiers face each other
			(void)TacticalActorOrientation::setDesiredDirection(*pSoldier, GetDirectionToGridNoFromGridNo( pSoldier->position().gridNo(), pSoldierToSurrender->position().gridNo() ) );
			(void)TacticalActorOrientation::setDesiredDirection(*pSoldierToSurrender, GetDirectionToGridNoFromGridNo( pSoldierToSurrender->position().gridNo(), pSoldier->position().gridNo() ) );

			pSoldierToSurrender->interaction().beginChatWith( gusSelectedSoldier );
			pSoldier->interaction().beginChatWith( prisonerdialoguetargetID );
		}
		else
		{
			// normal dialog
			StartCivQuote( pSoldierToSurrender );
		}
	}
	else
	{
		// rftr: try to recruit a turncoat
		if (gSkillTraitValues.fCOTurncoats == TRUE &&
			GetSoldier( &pSoldier, gusSelectedSoldier ) &&
			pSoldier->roster().team() == gbPlayerNum &&
			pSoldierToSurrender->roster().team() == ENEMY_TEAM &&
			pSoldierToSurrender->identity().profile() == NO_PROFILE &&
			pSoldierToSurrender->aiBehavior().alertStatus() < STATUS_RED &&
			!TacticalActorCovertOps::recognizesCombatant(*pSoldierToSurrender, gusSelectedSoldier) )
		{
			if ( fFromBox ) MSYS_RemoveRegion(&(gMsgBox.BackRegion));
			TacticalActorSkills::use(
				*pSoldier,
				SKILLS_CREATE_TURNCOAT,
				pSoldierToSurrender->position().gridNo(),
				pSoldierToSurrender->identity().id());
			// AP reduction is handled inside the turncoat attempt flow (TurnCoatAttemptMessageBoxCallBack)
		}
		else
		{
			// normal dialog
			DeductPoints( selectedSoldier, APBPConstants[AP_TALK], 0, UNTRIGGERED_INTERRUPT );
			StartCivQuote(pSoldierToSurrender);
		}
    }

    ReduceAttackBusyCount( );
}

static void PrisonerSurrenderMessageBoxCallBack( UINT8 ubExitValue )
{
    AnswerPrisonerTalk( ubExitValue, TRUE );
}

// The same for a player who answered on another machine; the merc who asks is the
// selected one.
void AnswerSurrenderOffer( TacticalActor& target, UINT8 ubAnswer )
{
    prisonerdialoguetargetID = target.identity().id();
    AnswerPrisonerTalk( ubAnswer, FALSE );
}

// Which buttons of that box do more than talk, a bit for each from the first.
UINT8 SurrenderOfferButtons( TacticalActor& target, SoldierID ubAsker )
{
    UINT8 ubButtons = 0;
    if ( gGameExternalOptions.fEnemyCanSurrender && TacticalActorConditions::canBeCaptured( target ) )
        ubButtons |= 1;
    if ( gGameExternalOptions.fPlayerCanAsktoSurrender && target.roster().team() != CREATURE_TEAM )
        ubButtons |= 2;
    if ( target.roster().team() == ENEMY_TEAM &&
        target.identity().profile() == NO_PROFILE &&
        target.aiBehavior().alertStatus() < STATUS_RED &&
        !TacticalActorCovertOps::recognizesCombatant( target, ubAsker ) )
        ubButtons |= gSkillTraitValues.fCOTurncoats == TRUE ? 4 | 8 : 4;
    return ubButtons;
}

// Flugente: disguised mercs can distract enemies by talking to them. In order to display that, we sometimes display excerpts of their 'chats'
void CheckChatPartners()
{
	if ( GetCurrentScreen() == GAME_SCREEN )
	{
		if ( !CivQuoteActive() )
		{
			static BOOLEAN fMercQuoteThisTime = TRUE;

			TacticalActor* pSoldier = NULL;

			for ( SoldierID ubLoop = gTacticalStatus.Team[gbPlayerNum].bFirstID; ubLoop <= gTacticalStatus.Team[gbPlayerNum].bLastID; ++ubLoop )
			{
				pSoldier =
					GetJa2SoldierRepository().resolve(ubLoop.i);
				TacticalActor* chatPartner = pSoldier
					? GetJa2SoldierRepository().resolve(
						pSoldier->interaction().chatPartner().i)
					: nullptr;

				if ( pSoldier && pSoldier->awareness().visibility() && chatPartner && chatPartner->awareness().visibility() )
				{
					INT16 sScreenX, sScreenY;

					if ( fMercQuoteThisTime )
						GetSoldierScreenPos( pSoldier, &sScreenX, &sScreenY );
					else
						GetSoldierScreenPos( chatPartner, &sScreenX, &sScreenY );

					// A co-op server looks at nothing itself: its players see the box over
					// whoever talks, each in their own view.
					if ( DedicatedCoopProcessConfigured() ||
						( gsVIEWPORT_START_X <= sScreenX &&
						gsVIEWPORT_END_X >= sScreenX &&
						gsVIEWPORT_WINDOW_START_Y <= sScreenY &&
						gsVIEWPORT_WINDOW_END_Y >= sScreenY ) )
					{
						if ( fMercQuoteThisTime )
							BeginChatQuote( pSoldier, sScreenX, sScreenY );
						else
							BeginChatQuote( chatPartner, sScreenX, sScreenY );

						fMercQuoteThisTime = !fMercQuoteThisTime;

						break;
					}
				}
			}
		}
	}
}

// Flugente: offer the enemy the chance to surrender
void HandleSurrenderOffer( TacticalActor* pSoldier )
{
    // abort if bad pointer, or not an enemy and not a capturable civilian
	if ( !pSoldier || !TacticalActorConditions::canBeCaptured(*pSoldier) )
        return;

    // remember the target's ID
    prisonerdialoguetargetID = pSoldier->identity().id();

	// open a dialogue box and see whether we really want to offer this, or just talk
	const UINT8 ubButtons = SurrenderOfferButtons( *pSoldier, gusSelectedSoldier );
	wcscpy( gzUserDefinedButton[0], TacticalStr[ubButtons & 1 ? PRISONER_DEMAND_SURRENDER_STR : PRISONER_TALK_STR] );
	wcscpy( gzUserDefinedButton[1], TacticalStr[ubButtons & 2 ? PRISONER_OFFER_SURRENDER_STR : PRISONER_TALK_STR] );
	wcscpy( gzUserDefinedButton[2], TacticalStr[ubButtons & 4 ? PRISONER_DISTRACT_STR : PRISONER_TALK_STR] );
	wcscpy( gzUserDefinedButton[3], TacticalStr[ubButtons & 8 ? PRISONER_RECRUIT_TURNCOAT_STR : PRISONER_TALK_STR] );

    DoMessageBox( MSG_BOX_BASIC_MEDIUM_BUTTONS, TacticalStr[ PRISONER_OFFER_SURRENDER ], GetCurrentScreen(), MSG_BOX_FLAG_GENERIC_FOUR_BUTTONS, PrisonerSurrenderMessageBoxCallBack, NULL );
}

void TeamDropAll(UINT8 bTeam, BOOLEAN fForce)
{
    if ( bTeam > PLAYER_PLAN )
        return;

    // not if there is a battle going on
    if ( (IsJa2TacticalCombatActive() ) && !fForce )
        return;

    // not if this team is hostile to us
    if ( gTacticalStatus.Team[ gbPlayerNum ].bSide != gTacticalStatus.Team[ bTeam ].bSide )
        return;
	
#ifdef JA2BETAVERSION
    ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_TESTVERSION, L"Team %d drops all items for inspection!", bTeam );
#endif

	TacticalActor *pSoldier;
    SoldierID id = gTacticalStatus.Team[ bTeam ].bFirstID;
    SoldierID lastid  = gTacticalStatus.Team[ bTeam ].bLastID;
    for ( ; id <= lastid; ++id )
    {
        pSoldier = GetJa2SoldierRepository().resolve(id.i);
        // if soldier is in the current sector, drop all equipment (that has the TAKEN_BY_MILITIA-flag set)
        if( pSoldier->roster().active() && ( pSoldier->deployment().sectorX() == gWorldSectorX ) && ( pSoldier->deployment().sectorY() == gWorldSectorY ) && ( pSoldier->deployment().sectorZ() == gbWorldSectorZ) )
        {
            TacticalActorEquipment::dropSectorEquipment(*pSoldier);
        }
    }
}

void TeamRestock(UINT8 bTeam)
{
	if ( bTeam > PLAYER_PLAN )
        return;

    // not if there is a battle going on
    if ( (IsJa2TacticalCombatActive() ) )
        return;

    // not if this team is hostile to us
    if ( gTacticalStatus.Team[ gbPlayerNum ].bSide != gTacticalStatus.Team[ bTeam ].bSide )
        return;
	    
#ifdef JA2BETAVERSION
    ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_TESTVERSION, L"Team %d restocks gear from sector inventory!", bTeam );
#endif

	TacticalActor *pSoldier;
    SoldierID id = gTacticalStatus.Team[ bTeam ].bFirstID;
    SoldierID lastid  = gTacticalStatus.Team[ bTeam ].bLastID;
    for ( ; id <= lastid; ++id )
    {
        pSoldier = GetJa2SoldierRepository().resolve(id.i);
        if( pSoldier->roster().active() && ( pSoldier->deployment().sectorX() == gWorldSectorX ) && ( pSoldier->deployment().sectorY() == gWorldSectorY ) && ( pSoldier->deployment().sectorZ() == gbWorldSectorZ) )
        {
			// the function fills a createstruct, so create one
			SOLDIERCREATE_STRUCT createstruct;
						
			// we first have to copy over all our currently equipped items, otherwise we might overwrite them later
			createstruct.Inv = pSoldier->inventory();

            TakeMilitiaEquipmentfromSector(pSoldier->deployment().sectorX(), pSoldier->deployment().sectorY(), pSoldier->deployment().sectorZ(), &createstruct, pSoldier->roster().soldierClass());

			// replace our inventory with the new one
			pSoldier->inventory() = createstruct.Inv;

			// we took new gear, so we can drop it again
			pSoldier->featureFlags().primaryFlags() &= ~SOLDIER_EQUIPMENT_DROPPED;
        }
    }
}

// are we allowed to steal access this guy's inventory?
BOOLEAN AllowedToStealFromTeamMate( SoldierID ubID, SoldierID ubTargetID )
{
    TacticalActor* soldier =
        GetJa2SoldierRepository().resolve(ubID.i);
    TacticalActor* target =
        GetJa2SoldierRepository().resolve(ubTargetID.i);
	if ( gGameExternalOptions.fAccessOtherMercInventories &&
        soldier && target && ubID != ubTargetID &&
        soldier->roster().team() == target->roster().team() &&
        !AM_AN_EPC(target) && !IsVehicle(target) )
		return TRUE;

	return FALSE;
}

// Flugente: is a soldier profile already used?
BOOLEAN IsProfileInUse(UINT8 usTeam, INT8 aType, UINT16 aNr)
{
	if ( aType < 0 || aType > 5 )
		return FALSE;

	UINT8 searchedclass = SOLDIER_CLASS_ADMINISTRATOR;
	switch( aType )
	{
	case 1:
		searchedclass = SOLDIER_CLASS_ARMY;
		break;
	case 2:
		searchedclass = SOLDIER_CLASS_ELITE;
		break;
	case 3:
		searchedclass = SOLDIER_CLASS_GREEN_MILITIA;
		break;
	case 4:
		searchedclass = SOLDIER_CLASS_REG_MILITIA;
		break;
	case 5:
		searchedclass = SOLDIER_CLASS_ELITE_MILITIA;
		break;
	}

	TacticalActor* pSoldier = NULL;
	for( SoldierID i = gTacticalStatus.Team[ usTeam ].bFirstID; i <= gTacticalStatus.Team[ usTeam ].bLastID; ++i )
	{
		pSoldier = GetJa2SoldierRepository().resolve(i.i);

		if ( pSoldier && pSoldier->roster().soldierClass() == searchedclass && pSoldier->identity().dataProfile() == aNr )
			return TRUE;
	}

	return FALSE;
}

UINT16 GetNumberOfPrisoners( SECTORINFO *pSectorInfo, INT16 aPrisoners[] )
{
	if ( !pSectorInfo )
		return 0;

	UINT16 sum = 0;
	for ( int i = PRISONER_ADMIN; i < PRISONER_MAX; ++i )
	{
		aPrisoners[i] = pSectorInfo->uiNumberOfPrisonersOfWar[i];

		sum += pSectorInfo->uiNumberOfPrisonersOfWar[i];
	}

	return sum;
}

UINT16 GetNumberOfPrisoners( UNDERGROUND_SECTORINFO *pSectorInfo, INT16 aPrisoners[] )
{
	if ( !pSectorInfo )
		return 0;

	UINT16 sum = 0;
	for ( int i = PRISONER_ADMIN; i < PRISONER_MAX; ++i )
	{
		aPrisoners[i] = pSectorInfo->uiNumberOfPrisonersOfWar[i];

		sum += pSectorInfo->uiNumberOfPrisonersOfWar[i];
	}

	return sum;
}

void ChangeNumberOfPrisoners( SECTORINFO *pSectorInfo, INT16 aPrisoners[] )
{
	if ( !pSectorInfo )
		return;

	for ( int i = PRISONER_ADMIN; i < PRISONER_MAX; ++i )
		pSectorInfo->uiNumberOfPrisonersOfWar[i] = max( 0, min( 255, pSectorInfo->uiNumberOfPrisonersOfWar[i] + aPrisoners[i] ) );
}

void ChangeNumberOfPrisoners( UNDERGROUND_SECTORINFO *pSectorInfo, INT16 aPrisoners[] )
{
	if ( !pSectorInfo )
		return;

	for ( int i = PRISONER_ADMIN; i < PRISONER_MAX; ++i )
		pSectorInfo->uiNumberOfPrisonersOfWar[i] = max( 0, min( 255, pSectorInfo->uiNumberOfPrisonersOfWar[i] + aPrisoners[i] ) );
}

void DeleteAllPrisoners( SECTORINFO *pSectorInfo )
{
	if ( !pSectorInfo )
		return;

	for (int i = PRISONER_ADMIN; i < PRISONER_MAX; ++i)
		pSectorInfo->uiNumberOfPrisonersOfWar[i] = 0;
}

void DeleteAllPrisoners( UNDERGROUND_SECTORINFO *pSectorInfo )
{
	if ( !pSectorInfo )
		return;

	for (int i = PRISONER_ADMIN; i < PRISONER_MAX; ++i)
		pSectorInfo->uiNumberOfPrisonersOfWar[i] = 0;
}

// used when the player kills a prisoner. We kill off high-value prisoners first, to punish this kind of behaviour
void KillOnePrisoner( SECTORINFO *pSectorInfo )
{
	if ( !pSectorInfo )
		return;

	for ( int i = PRISONER_OFFICER; i >= PRISONER_ADMIN; --i )
	{
		if ( pSectorInfo->uiNumberOfPrisonersOfWar[i] )
		{
			pSectorInfo->uiNumberOfPrisonersOfWar[i] -= 1;
			break;
		}
	}
}

INT8 CalcEffectiveShockLevel( TacticalActor * pSoldier )
{
	INT8 bShockForCower = pSoldier->suppression().shock();
	if ( gGameOptions.fNewTraitSystem )
	{
		// Squadleader's resistance to cowering
		if ( HAS_SKILL_TRAIT( pSoldier, SQUADLEADER_NT ))
		{
			bShockForCower = (INT8)(bShockForCower * (100 - gSkillTraitValues.ubSLFearResistance * NUM_SKILL_TRAITS( pSoldier, SQUADLEADER_NT )) / 100.0f + 0.5f);
		}

		// Check for character traits
		if ( DoesMercHavePersonality( pSoldier, CHAR_TRAIT_INTELLECTUAL ) )
		{
			bShockForCower = (INT8)(bShockForCower * 23.0f / 20.0f + 0.5f); // +15% as shock
		}
		else if ( DoesMercHavePersonality( pSoldier, CHAR_TRAIT_DAUNTLESS ) )
		{
			bShockForCower = (INT8)(bShockForCower * 17.0f / 20.0f + 0.5f); // -15% as shock                
		}

		// Flugente: personal fear resistance
		bShockForCower = (INT8)(bShockForCower * (100 - TacticalActorModifiers::fearResistanceBonus(*pSoldier)) / 100.0f + 0.5f);
	}

	return bShockForCower;
}

// Flugente: count number of enemy officers
UINT16 HighestEnemyOfficersInSector( UINT8& aType )
{
    TacticalActor *pSoldier;
	UINT16		num = 0;
    UINT8       type = OFFICER_NONE;

    for ( SoldierID cnt = gTacticalStatus.Team[ ENEMY_TEAM ].bFirstID; cnt <= gTacticalStatus.Team[ ENEMY_TEAM ].bLastID; ++cnt )
    {
        pSoldier = GetJa2SoldierRepository().resolve(cnt.i);
        if ( pSoldier->roster().active() && pSoldier->roster().inSector() && pSoldier->vitals().health() > 0 )
        {
			// count officers, but do not count those that we have already captured
			if ( (pSoldier->featureFlags().primaryFlags() & SOLDIER_ENEMY_OFFICER) && !(pSoldier->featureFlags().primaryFlags() & SOLDIER_POW) )
            {
				// officers with double squadleader trait are captains, otherwise lieutnant
                aType = max( aType, NUM_SKILL_TRAITS( pSoldier, SQUADLEADER_NT) );

				++num;
			}
        }
    }

    return num;
}

// count all soldiers in the current sector that have a specific flag set
UINT16 NumSoldiersWithFlagInSector( UINT8 aTeam, UINT32 aFlag )
{
	TacticalActor *pSoldier;
	UINT16		num = 0;

	for ( SoldierID cnt = gTacticalStatus.Team[aTeam].bFirstID; cnt <= gTacticalStatus.Team[aTeam].bLastID; ++cnt )
	{
        pSoldier = GetJa2SoldierRepository().resolve(cnt.i);
		if ( pSoldier->roster().active() && pSoldier->roster().inSector() && pSoldier->vitals().health() > 0 )
		{
			if ( pSoldier->featureFlags().primaryFlags() & aFlag )
			{
				++num;
			}
		}
	}

	return num;
}

UINT16 NumSoldiersofClassWithFlag2InSector( UINT8 aTeam, UINT8 aSoldierClass, UINT32 aFlag )
{
	TacticalActor *pSoldier;
	UINT16		num = 0;

	for ( SoldierID cnt = gTacticalStatus.Team[aTeam].bFirstID; cnt <= gTacticalStatus.Team[aTeam].bLastID; ++cnt )
	{
        pSoldier = GetJa2SoldierRepository().resolve(cnt.i);
		if ( pSoldier->roster().active() && pSoldier->roster().inSector() && pSoldier->vitals().health() > 0 )
		{
			if ( (pSoldier->featureFlags().secondaryFlags() & aFlag)
				&& pSoldier->roster().soldierClass() == aSoldierClass )
			{
				++num;
			}
		}
	}

	return num;
}


// Flugente: VIP targets
// can a new VIP be created?
BOOLEAN VIPSlotFree()
{
	// TODO: somehow keep track of all VIPs so far, including the dead ones

	return TRUE;
}

BOOLEAN SectorHasVIP( INT16 sMapX, INT16 sMapY )
{
	return (StrategicMap[SECTOR(sMapX, sMapY)].usFlags & ENEMY_VIP_PRESENT);
}

BOOLEAN PlayerKnowsAboutVIP( INT16 sMapX, INT16 sMapY )
{
	return (StrategicMap[SECTOR( sMapX, sMapY )].usFlags & ENEMY_VIP_PRESENT_KNOWN);
}

BOOLEAN TownHasVIP( INT8 bTownId )
{
	for ( INT32 iCounterA = 1; iCounterA < (INT32)(MAP_WORLD_X - 1); ++iCounterA )
	{
		for ( INT32 iCounterB = 1; iCounterB < (INT32)(MAP_WORLD_Y - 1); ++iCounterB )
		{
			if ( StrategicMap[CALCULATE_STRATEGIC_INDEX( iCounterA, iCounterB )].bNameId == bTownId && SectorHasVIP( iCounterA, iCounterB ) )
			{
				return TRUE;
			}
		}
	}

	return FALSE;
}

BOOLEAN GetRandomEnemyTownSector(INT8 bTownId, UINT16& aSector)
{
	UINT16 usSector = 0;
	std::vector<UINT16> possiblesectors;

	for ( INT16 iCounterA = 1; iCounterA < (INT32)(MAP_WORLD_X - 1); ++iCounterA )
	{
		for ( INT16 iCounterB = 1; iCounterB < (INT32)(MAP_WORLD_Y - 1); ++iCounterB )
		{
			usSector = CALCULATE_STRATEGIC_INDEX( iCounterA, iCounterB );

			if ( StrategicMap[usSector].bNameId == bTownId && NumNonPlayerTeamMembersInSector( iCounterA, iCounterB, ENEMY_TEAM ) > 0 && !SectorHasVIP( iCounterA, iCounterB ) )
			{
				possiblesectors.push_back( usSector );
			}
		}
	}

	if ( !possiblesectors.empty( ) )
	{
		// select a random town
		UINT16 tmpSector = possiblesectors[Random( possiblesectors.size( ) )];

		// as the game decides to be a dick, CALCULATE_STRATEGIC_INDEX(x, y) and SECTOR(x, y) are INCOMPATIBLE. Which is obscene, considering their liberate use throughout the code
		aSector = STRATEGIC_INDEX_TO_SECTOR_INFO( tmpSector );

		return TRUE;
	}

	return false;
}

// Get a possible sector for a VIP to spawn in. Note: we do not spawn new VIPs in Meduna - VIPs that escape move there instead
BOOLEAN GetPossibleVIPSector( UINT16& aSector)
{
	std::vector<INT8> possibletowns;

	for ( INT8 town = FIRST_TOWN; town <= NUM_TOWNS; ++town )
	{
		// VIPs don't spawn in Meduna on first try
		if ( town == MEDUNA )
			continue;

		// San Mona is also out, as the army has no permanent presence there
		if ( town == SAN_MONA )
			continue;

		// no tiny towns
		if ( GetTownSectorSize( town ) < 2 )
			continue;

		// if this town already has a VIP, skip it
		if ( TownHasVIP( town ) )
			continue;

		// VIPs only spawn in sectors that are completely under enemy control. This makes hunting them down much more challenging ;-)
		if ( GetTownSectorsUnderControl( town ) == 0 )
			possibletowns.push_back(town);
	}

	if ( !possibletowns.empty() )
	{
		// select a random town
		INT8 spawntown = possibletowns[Random( possibletowns.size() )];

		if ( GetRandomEnemyTownSector( spawntown, aSector ) )
			return TRUE;
	}

	return FALSE;
}

// Get the location of a VIP we do not yet know about
BOOLEAN GetRandomUnknownVIPSector( UINT16& aSector )
{
	UINT16 usSector = 0;
	std::vector<UINT16> possiblesectors;

	for ( INT32 iCounterA = 1; iCounterA < (INT32)(MAP_WORLD_X - 1); ++iCounterA )
	{
		for ( INT32 iCounterB = 1; iCounterB < (INT32)(MAP_WORLD_Y - 1); ++iCounterB )
		{
			usSector = CALCULATE_STRATEGIC_INDEX( iCounterA, iCounterB );

			if ( SectorHasVIP( iCounterA, iCounterB ) && !PlayerKnowsAboutVIP( iCounterA, iCounterB ) )
			{
				usSector = CALCULATE_STRATEGIC_INDEX( iCounterA, iCounterB );

				possiblesectors.push_back( usSector );
			}
		}
	}

	if ( !possiblesectors.empty( ) )
	{
		// select a random sector
		UINT16 tmpSector = possiblesectors[Random( possiblesectors.size( ) )];

		// as the game decides to be a dick, CALCULATE_STRATEGIC_INDEX(x, y) and SECTOR(x, y) are INCOMPATIBLE. Which is obscene, considering their liberate use throughout the code
		aSector = STRATEGIC_INDEX_TO_SECTOR_INFO( tmpSector );

		return TRUE;
	}

	return FALSE;
}

extern FACETYPE	*gpCurrentTalkingFace;

void UpdateFastForwardMode(TacticalActor* pSoldier, INT8 bAction)
{
	BOOLEAN fAction = FALSE;

	// check if fast forward mode disabled - do nothing
	if (!gGameSettings.fOptions[TOPTION_AUTO_FAST_FORWARD_MODE] || is_networked)
	{
		return;
	}

	// check if improved auto fast forwarding enabled
	if (!gGameExternalOptions.fImprovedAutoFastForward)
	{
		return;
	}

	// if [-] key is pressed - do nothing
	if (IsFastForwardKeyPressed())
	{
		return;
	}

	switch (bAction)
	{
	case AI_ACTION_TOSS_PROJECTILE:
	case AI_ACTION_KNIFE_MOVE:
	case AI_ACTION_FIRE_GUN:
	case AI_ACTION_THROW_KNIFE:
	case AI_ACTION_STEAL_MOVE:
		fAction = TRUE;
		break;
	}

	// fast forward mode is only possible in turnbased combat only for invisible opponents
	if (!(IsJa2TacticalTurnBasedCombat()) ||
		pSoldier->status().flags() & SOLDIER_PC ||
		pSoldier->awareness().visibility() == TRUE ||
		GetJa2TacticalCurrentTeam() == gbPlayerNum ||
		gTacticalStatus.bBoxingState != NOT_BOXING ||
		gTacticalStatus.uiFlags & ENGAGED_IN_CONV ||
		gpCurrentTalkingFace != NULL && gpCurrentTalkingFace->fTalking ||
		fAction)
	{
		if (IsFastForwardMode())
		{
			SetFastForwardMode(FALSE);
		}

		return;
	}

	// invisible opponent in turnbased combat - enable fast forward mode
	SetFastForwardMode(TRUE);
}

void DeleteVIP( INT16 sMapX, INT16 sMapY )
{
	if ( StrategicMap[SECTOR( sMapX, sMapY )].usFlags & ENEMY_VIP_PRESENT_KNOWN )
	{
		ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"An important enemy VIP has been removed!" );
	}

	// if no other VIPs are here, delete flags
	if ( NumSoldiersWithFlagInSector( ENEMY_TEAM, SOLDIER_VIP ) + NumSoldiersWithFlagInSector( CIV_TEAM, SOLDIER_VIP ) < 2 )
	{
		StrategicMap[SECTOR( sMapX, sMapY )].usFlags &= ~(ENEMY_VIP_PRESENT | ENEMY_VIP_PRESENT_KNOWN);
	}

	gStrategicStatus.usVIPsLeft = max( 0, gStrategicStatus.usVIPsLeft - 1 );
}

void VIPFleesToMeduna()
{
	// not if we are already in Meduna
	if ( StrategicMap[CALCULATE_STRATEGIC_INDEX( gWorldSectorX, gWorldSectorY )].bNameId != MEDUNA )
	{
		if ( StrategicMap[SECTOR( gWorldSectorX, gWorldSectorY )].usFlags & ENEMY_VIP_PRESENT_KNOWN )
		{
			ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"An enemy VIP has evaded your forces. You have no clue about his whereabouts" );
		}

		// if no other VIPs are here, delete flags
		if ( NumSoldiersWithFlagInSector( ENEMY_TEAM, SOLDIER_VIP ) + NumSoldiersWithFlagInSector( CIV_TEAM, SOLDIER_VIP ) == 1 )
		{
			StrategicMap[SECTOR( gWorldSectorX, gWorldSectorY )].usFlags &= ~(ENEMY_VIP_PRESENT | ENEMY_VIP_PRESENT_KNOWN);
		}

		UINT16 usSector = 0;
		if ( GetRandomEnemyTownSector( MEDUNA, usSector ) )
		{
			// place new VIP in sector
			StrategicMap[usSector].usFlags |= ENEMY_VIP_PRESENT;

			// increase troop count - VIP plus bodyguards
			SectorInfo[usSector].ubNumElites += 5;
		}
	}
}

BOOLEAN CoweringShockLevel( TacticalActor * pSoldier )
{
	INT8 bTolerance = CalcSuppressionTolerance( pSoldier );
	INT8 bShock = CalcEffectiveShockLevel( pSoldier );

	// check that character is cowering
	if (bShock >= bTolerance )
	{
		return TRUE;
	}

	return FALSE;
}

// Flugente: is any member of a specific civilian faction still alive in the current sector?
BOOLEAN IsCivFactionMemberAliveInSector( UINT8 usCivilianGroup )
{
	TacticalActor *pSoldier = NULL;

	// IF IT'S THE SELECTED GUY, MAKE ANOTHER SELECTED!
	SoldierID cnt = gTacticalStatus.Team[CIV_TEAM].bFirstID;

	// look for all mercs on the same team,
	for ( ; cnt <= gTacticalStatus.Team[CIV_TEAM].bLastID; ++cnt )
	{
        pSoldier = GetJa2SoldierRepository().resolve(cnt.i);
		if ( pSoldier->roster().active() && (pSoldier->deployment().sectorX() == gWorldSectorX) && (pSoldier->deployment().sectorY() == gWorldSectorY) && (pSoldier->deployment().sectorZ() == gbWorldSectorZ) )
		{
			if ( pSoldier->roster().civilianGroup() == usCivilianGroup && pSoldier->vitals().health() > 0 )
				return TRUE;
		}
	}

	return FALSE;
}

BOOLEAN IsFreeSlotAvailable( int aTeam )
{
    SoldierID cnt = gTacticalStatus.Team[aTeam].bFirstID;

	// run through list
	for ( ; cnt <= gTacticalStatus.Team[aTeam].bLastID; ++cnt )
	{
		if ( !GetJa2SoldierRepository().resolve(cnt.i)->roster().active() )
		{
			return TRUE;
		}
	}

	return FALSE;
}

