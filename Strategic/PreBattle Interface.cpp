	#include "builddefines.h"
#include "TacticalActorModifiers.h"
#include "TacticalActor.h"
#include "Soldier Profile Constants.h"
#include "TacticalActorBloodState.h"
#include "TacticalActorSkills.h"
#include "TacticalActorStateFlags.h"
#include "TacticalActorRobotics.h"
#include "SoldierRepository.h"
	#include <stdio.h>
	#include "PreBattle Interface.h"
#include "PreBattlePreparation.h"
#include "TacticalDeployment.h"
#include "Soldier Add.h"
#include "strategic.h"
#include "TacticalWorldAdapter.h"
#include "CampaignEventAdapter.h"
#include "Game Events.h"
#include <array>
#include <limits>
#include "Strategic AI.h"
	#include "Button System.h"
	#include "mousesystem.h"
	#include "Map Screen Interface.h"
	#include "jascreens.h"
	#include "gamescreen.h"
	#include "strategicmap.h"
	#include "Game Clock.h"
	#include "Timer Control.h"
	#include "Music Control.h"
	#include "sysutil.h"
	#include "Font Control.h"
	#include "Queen Command.h"
	#include "Strategic Movement.h"
	#include "Strategic Pathing.h"
	#include "Text.h"
	#include "PopUpBox.h"
	#include "Cursors.h"
	#include "Auto Resolve.h"
	#include "Sound Control.h"
	#include "english.h"
	#include "Map Screen Interface Bottom.h"
	#include "Overhead.h"
	#include "Tactical Placement GUI.h"
	#include "Campaign.h"
	#include "GameSettings.h"
	#include "random.h"
	#include "Creature Spreading.h"
	#include "Multi Language Graphic Utils.h"
	#include "Map Screen Helicopter.h"
	#include "Quests.h"
	#include "Map Screen Interface Border.h"
	#include "Strategic Status.h"
	#include "Interface Control.h"
	#include "Strategic Town Loyalty.h"
	#include "Squads.h"
	#include "Assignments.h"
	#include "Soldier macros.h"
	#include "history.h"
	#include "Cheats.h"
	#include "Tactical Save.h"
	#include "StrategicGroupHost.h"
	#include "TacticalEntityHost.h"
	#include "message.h"
	#include "CampaignStats.h"				// added by Flugente
	#include "MilitiaSquads.h"				// added by Flugente
	#include "SkillCheck.h"					// added by Flugente
	#include "Strategic Transport Groups.h"

#include "CampaignMapScreenPolicy.h"
#include "GameContext.h"
#include "ub_config.h"

#include "GameInitOptionsScreen.h"

extern void InitializeTacticalStatusAtBattleStart();
extern BOOLEAN gfDelayAutoResolveStart;
extern BOOLEAN gfTransitionMapscreenToAutoResolve;
extern UILayout_Map UI_MAP;

#ifdef JA2BETAVERSION
extern BOOLEAN gfExitViewer;
#endif

extern BOOLEAN fMapScreenBottomDirty;

#include "connect.h"

BOOLEAN gfTacticalTraversal = FALSE;

namespace
{
Ja2StrategicGroupReference gPreBattleGroup;
Ja2StrategicGroupReference gTacticalTraversalGroup;
Ja2TacticalEntityReference gTacticalTraversalChosenSoldier;
bool gHeadlessPreBattleActive = false;
NativePreBattleActions gHeadlessPreBattleActions{};
bool gHeadlessPreBattleEntering = false, gHeadlessPreBattleDeploymentApplied = false;
}

BOOLEAN SetPreBattleGroup( GROUP *pGroup )
{
	if (!pGroup)
	{
		gPreBattleGroup.reset();
		return TRUE;
	}
	return gPreBattleGroup.capture(pGroup) ? TRUE : FALSE;
}

GROUP *ResolvePreBattleGroup( void )
{
	return gPreBattleGroup.resolve();
}

BOOLEAN IsPreBattleGroup( const GROUP *pGroup )
{
	return pGroup && gPreBattleGroup.resolve() == pGroup
		? TRUE : FALSE;
}

void ResetPreBattleGroup( void )
{
	gPreBattleGroup.reset();
	// World entry clears the identity before native ambush placement. Leave the
	// encounter/locator flags intact here; those are still needed by the loader.
	gHeadlessPreBattleActive = false;
	gHeadlessPreBattleActions = {};
}

BOOLEAN CaptureTacticalTraversalGroup( GROUP *pGroup )
{
	return gTacticalTraversalGroup.capture(pGroup)
		? TRUE : FALSE;
}

GROUP *ResolveTacticalTraversalGroup( void )
{
	return gTacticalTraversalGroup.resolve();
}

BOOLEAN CaptureTacticalTraversalChosenSoldier( TacticalEntityId actor )
{
	return gTacticalTraversalChosenSoldier.capture(actor)
		? TRUE : FALSE;
}

TacticalActor *ResolveTacticalTraversalChosenSoldier( void )
{
	return gTacticalTraversalChosenSoldier.resolve();
}

void ResetTacticalTraversalContext( void )
{
	gTacticalTraversalGroup.reset();
	gTacticalTraversalChosenSoldier.reset();
}


BOOLEAN gfAutomaticallyStartAutoResolve = FALSE;
BOOLEAN gfAutoAmbush = FALSE;
BOOLEAN gfHighPotentialForAmbush = FALSE;
BOOLEAN gfGotoSectorTransition = FALSE;
BOOLEAN gfEnterAutoResolveMode = FALSE;
BOOLEAN gfEnteringMapScreenToEnterPreBattleInterface = FALSE;
BOOLEAN gfIgnoreAllInput = TRUE;

BOOLEAN gfZoomDone = FALSE;

enum //GraphicIDs for the panel
{
	MAINPANEL,
	TITLE_BAR_PIECE,
	TOP_COLUMN,
	BOTTOM_COLUMN,
	UNINVOLVED_HEADER,
	BOTTOM_LINE,
	BOTTOM_END
};

// WDS - make number of mercenaries, etc. be configurable
//The height of each row
#define ROW_HEIGHT				10
//The start of the black space
#define TOP_Y							113
#define TOP_Y_TEXT_BUFFER 1
//The end of the black space
#define BOTTOM_HEIGHT 8
//The internal height of the uninvolved panel
#define UNINVOLVED_RELEVANT_HEIGHT 28
#define UNINVOLVED_OFFSET_HEIGHT 7

#define PREBATTLE_INTERFACE_WIDTH	261
INT32 iPrebattleInterfaceHeight = 360;
UINT16 xOffset;
UINT16 yOffset;
UINT16 blanketStartX;
UINT16 blanketStartY;

INT16 bListOffset = 0;
UINT16 ubDesiredListHeight = 0;
UINT16 ubAllowedListHeight = 0;

BOOLEAN gfDisplayPotentialRetreatPaths = FALSE;
UINT16 gusRetreatButtonLeft, gusRetreatButtonTop, gusRetreatButtonRight, gusRetreatButtonBottom;

void AutoResolveBattleCallback( GUI_BUTTON *btn, INT32 reason );
void GoToSectorCallback( GUI_BUTTON *btn, INT32 reason );
void RetreatMercsCallback( GUI_BUTTON *btn, INT32 reason );

void GetSoldierConditionInfo( TacticalActor *pSoldier, CHAR16 *szCondition, UINT8 *pubHPPercent, UINT8 *pubBPPercent );

void CheckForRobotAndIfItsControlled( void );

void PutNonSquadMercsInBattleSectorOnSquads( BOOLEAN fExitVehicles );
void PutNonSquadMercsInPlayerGroupOnSquads( GROUP *pGroup, BOOLEAN fExitVehicles );

/*
void InvolvedMoveCallback( MOUSE_REGION *reg, INT32 reason );
void InvolvedClickCallback( MOUSE_REGION *reg, INT32 reason );
void UninvolvedMoveCallback( MOUSE_REGION *reg, INT32 reason );
void UninvolvedClickCallback( MOUSE_REGION *reg, INT32 reason );

TacticalActor* InvolvedSoldier( INT32 index );
TacticalActor* UninvolvedSoldier( INT32 index );
*/


MOUSE_REGION PBInterfaceBlanket;
BOOLEAN gfPreBattleInterfaceActive = FALSE;
UINT32 iPBButton[3] = {0,0,0};
UINT32 iPBButtonImage[3] = {0,0,0};
// WDS Graphics bug die to uninitialized variable
UINT32 uiInterfaceImages = 0;
BOOLEAN gfRenderPBInterface = FALSE;
BOOLEAN	gfPBButtonsHidden = FALSE;
BOOLEAN fDisableMapInterfaceDueToBattle = FALSE;

void DoTransitionFromMapscreenToPreBattleInterface();

BOOLEAN gfBlinkHeader = FALSE;

// mouse regions in mapscreen proper than must have thier help text disabled then re-enabled
extern MOUSE_REGION gMapStatusBarsRegion;
extern MOUSE_REGION gCharInfoFaceRegion;
extern MOUSE_REGION gCharInfoHandRegion;

extern INT32 giMapContractButton;
extern INT32 giCharInfoButton[ 2 ];
extern void CreateDestroyMapCharacterScrollButtons( void );
extern void UpdateTheStateOfTheNextPrevMapScreenCharacterButtons( void );

// were we showing the mapscreen inventory when the prebattle interface came up
extern BOOLEAN fShowInventoryFlag;

UINT32 guiNumInvolved = 0;
UINT32 guiNumUninvolved = 0;

//SAVE START

//Using the ESC key in the PBI will get rid of the PBI and go back to mapscreen, but
//only if the PBI isn't persistant (!gfPersistantPBI).
BOOLEAN gfPersistantPBI = FALSE;

//Contains general information about the type of encounter the player is faced with.	This
//determines whether or not you can autoresolve the battle or even retreat.	This code
//dictates the header that is used at the top of the PBI.
UINT8 gubEnemyEncounterCode = NO_ENCOUNTER_CODE;

UINT8 GetEnemyEncounterCode() {	return gubEnemyEncounterCode;}
void SetEnemyEncounterCode( UINT8 aCode ) { gubEnemyEncounterCode = aCode; }

//The autoresolve during tactical battle option needs more detailed information than the
//gubEnemyEncounterCode can provide.	The explicit version contains possibly unique codes
//for reasons not normally used in the PBI.	For example, if we were fighting the enemy
//in a normal situation, then shot at a civilian, the civilians associated with the victim
//would turn hostile, which would disable the ability to autoresolve the battle.
BOOLEAN gubExplicitEnemyEncounterCode = NO_ENCOUNTER_CODE;

UINT8 GetExplicitEnemyEncounterCode() { return gubExplicitEnemyEncounterCode; }
void SetExplicitEnemyEncounterCode( UINT8 aCode ) { gubExplicitEnemyEncounterCode = aCode; }

BOOLEAN gubSpecialEncounterCodeForEnemyHeli = FALSE;

//Location of the current battle (determines where the animated icon is blitted) and if the
//icon is to be blitted.
BOOLEAN gfBlitBattleSectorLocator = FALSE;

extern UINT8 gubPBSectorX = 0;
extern UINT8 gubPBSectorY = 0;
extern UINT8 gubPBSectorZ = 0;

BOOLEAN gfCantRetreatInPBI = FALSE;
//SAVE END

BOOLEAN gfUsePersistantPBI = FALSE;

INT32 giHilitedInvolved = 0;
INT32 giHilitedUninvolved = 0;

extern void CalculateGroupRetreatSector( GROUP *pGroup );
// Where CalculateGroupRetreatSector would send the group: north, east, west,
// then south. False when every side is closed.
extern bool FirstOpenRetreatSector( const GROUP& group, UINT8& x, UINT8& y );

extern void GetMapscreenMercAssignmentString( TacticalActor *pSoldier, CHAR16 sString[] );
extern void GetMapscreenMercLocationString( TacticalActor *pSoldier, CHAR16 sString[] );
extern void GetMapscreenMercDestinationString( TacticalActor *pSoldier, CHAR16 sString[] );
extern void GetMapscreenMercDepartureString( TacticalActor *pSoldier, CHAR16 sString[], UINT8 *pubFontColor );



#ifdef JA2BETAVERSION
//The group is passed so we can extract the sector location
void ValidateAndCorrectInBattleCounters( GROUP *pLocGroup )
{
	SECTORINFO *pSector;
	GROUP *pGroup;
	UINT8 ubSectorID;
	UINT8 ubInvalidGroups = 0;

	if( !pLocGroup->ubSectorZ )
	{
		pGroup = gpGroupList;
		while( pGroup )
		{
			if ( pGroup->usGroupTeam != OUR_TEAM )
			{
				if( pGroup->ubSectorX == pLocGroup->ubSectorX && pGroup->ubSectorY == pLocGroup->ubSectorY )
				{
					if ( pGroup->pEnemyGroup->ubAdminsInBattle || pGroup->pEnemyGroup->ubTroopsInBattle || pGroup->pEnemyGroup->ubElitesInBattle || pGroup->pEnemyGroup->ubTanksInBattle || pGroup->pEnemyGroup->ubJeepsInBattle || pGroup->pEnemyGroup->ubRobotsInBattle )
					{
						++ubInvalidGroups;
						pGroup->pEnemyGroup->ubAdminsInBattle = 0;
						pGroup->pEnemyGroup->ubTroopsInBattle = 0;
						pGroup->pEnemyGroup->ubElitesInBattle = 0;
						pGroup->pEnemyGroup->ubTanksInBattle = 0;
						pGroup->pEnemyGroup->ubJeepsInBattle = 0;
						pGroup->pEnemyGroup->ubRobotsInBattle = 0;
					}
				}
			}
			pGroup = pGroup->next;
		}
	}

	ubSectorID = (UINT8)SECTOR( pLocGroup->ubSectorX, pLocGroup->ubSectorY );
	pSector = &SectorInfo[ ubSectorID ];

	if( ubInvalidGroups || pSector->ubAdminsInBattle || pSector->ubTroopsInBattle || pSector->ubElitesInBattle || pSector->ubCreaturesInBattle )
	{
		CHAR16 str[ 512 ];
		swprintf( str, L"Strategic info warning: Sector 'in battle' counters are not clear when they should be.	"
									L"If you can provide information on how a previous battle was resolved here or nearby patrol "
									L"(auto resolve, tactical battle, cheat keys, or retreat),"
									L"please forward that info (no data files necessary) as well as the following code (very important):	"
									L"G(%02d:%c%d_b%d) A(%02d:%02d) T(%02d:%02d) E(%02d:%02d) C(%02d:%02d) Ta(%02d:%02d) J(%02d:%02d) R(%02d:%02d)",
									ubInvalidGroups, pLocGroup->ubSectorY + 'A' - 1, pLocGroup->ubSectorX, pLocGroup->ubSectorZ,
									pSector->ubNumAdmins, pSector->ubAdminsInBattle,
									pSector->ubNumTroops, pSector->ubTroopsInBattle,
									pSector->ubNumElites, pSector->ubElitesInBattle,
									pSector->ubNumCreatures, pSector->ubCreaturesInBattle,
									pSector->ubNumTanks, pSector->ubTanksInBattle,
									pSector->ubNumJeeps, pSector->ubJeepsInBattle,
									pSector->ubNumRobots, pSector->ubRobotsInBattle );
		DoScreenIndependantMessageBox( str, MSG_BOX_FLAG_OK, NULL );
		pSector->ubAdminsInBattle = 0;
		pSector->ubTroopsInBattle = 0;
		pSector->ubElitesInBattle = 0;
		pSector->ubCreaturesInBattle = 0;
		pSector->ubTanksInBattle = 0;
		pSector->ubJeepsInBattle = 0;
		pSector->ubRobotsInBattle = 0;
	}
}
#endif

FLOAT gAmbushRadiusModifier = 1.0f;

namespace
{
bool NativeSquadMeetsTransport(const GROUP& squad)
{
	for (const GROUP* group = gpGroupList; group; group = group->next)
		if (group->usGroupTeam == ENEMY_TEAM && group->pEnemyGroup->ubIntention == TRANSPORT && group->ubSectorX == squad.ubSectorX &&
			group->ubSectorY == squad.ubSectorY && group->ubSectorZ == squad.ubSectorZ) return true;
	return false;
}

// One native preparation path for both the local PBI and a worldless host.
// Call once per encounter: this wakes mercs, consumes native RNG and records
// ambush experience. Presentation must never replay it.
void PrepareNativePreBattleParticipants(GROUP*& pBattleGroup,
	BOOLEAN& fUsePluralVersion, BOOLEAN& fRetreatAnOption)
{
	UINT8 ubGroupID = 0;
	UINT16 ubNumStationaryEnemies = 0;
	UINT16 ubNumMobileEnemies = 0;
	UINT16 ubNumMercs;
	INT8	bBestExpLevel = 0;
	SECTORINFO *pSector = &SectorInfo[SECTOR(gubPBSectorX, gubPBSectorY)];
	BOOLEAN fScoutPresent = FALSE;	// Added by SANDRO
	BOOLEAN fAirDrop = FALSE;		// Added by Flugente
	UINT16  usDeploymentLeadership = 0;
	// Creatures come without a group, and so do soldiers from a helicopter. The first of our mercs found
	// below lends the battle his, which does not make it an attack of his.
	const bool fAttackWithoutGroup = pBattleGroup == NULL;

	CheckForRobotAndIfItsControlled();

	// wake everyone up
	WakeUpAllMercsInSectorUnderAttack( );

	//Count the number of players involved or not involved in this battle
	guiNumUninvolved = 0;
	guiNumInvolved = 0;
	for( SoldierID i = gTacticalStatus.Team[ OUR_TEAM ].bFirstID; i <= gTacticalStatus.Team[ OUR_TEAM ].bLastID; ++i )
	{
		TacticalActor *pSoldier = GetJa2SoldierRepository().resolve(i);
		if( pSoldier->roster().active() && pSoldier->vitals().health() && !(pSoldier->status().flags() & SOLDIER_VEHICLE) )
		{
			if ( PlayerMercInvolvedInThisCombat( pSoldier ) )
			{
				// involved
				if( !ubGroupID )
				{
					//Record the first groupID.	If there are more than one group in this battle, we
					//can detect it by comparing the first value with future values.	If we do, then
					//we set a flag which determines whether to use the singular help text or plural version
					//for the retreat button.
					ubGroupID = pSoldier->deployment().groupId();
					if( !pBattleGroup )
					{
						pBattleGroup = GetGroup( ubGroupID );
						(void)SetPreBattleGroup(pBattleGroup);
					}
					//if( bBestExpLevel > pSoldier->statistics().experienceLevel() ) // SANDRO - WTF!! This is a bug!
					if( bBestExpLevel < pSoldier->statistics().experienceLevel() ) // SANDRO - WTF!! This is a bug!
						bBestExpLevel = pSoldier->statistics().experienceLevel();
					if( pSoldier->deployment().previousSectorId() == 255 )
					{ //Not able to retreat (calculate it for group)
						GROUP *pTempGroup;
						pTempGroup = GetGroup( ubGroupID );
						// a groupless involved merc (doctor/repair/patient/train) has ubGroupID 0 -> GetGroup(0)==NULL;
						// Assert only shows the error screen and RETURNS, so the deref below segfaults on ubSectorX
						if ( pTempGroup )
							CalculateGroupRetreatSector( pTempGroup );
					}
				}
				else if( ubGroupID != pSoldier->deployment().groupId() )
				{
					fUsePluralVersion = TRUE;
				}

				++guiNumInvolved;

				// SANDRO - added check if we have a scout in group, needed later
				if( gGameOptions.fNewTraitSystem && HAS_SKILL_TRAIT( pSoldier, SCOUTING_NT ) && gSkillTraitValues.fSCPreventsTheEnemyToAmbushMercs )
				{
					fScoutPresent = TRUE;
				}

				if ( pSoldier->featureFlags().primaryFlags() & SOLDIER_AIRDROP )
				{
					fAirDrop = TRUE;
				}

				UINT16 deploymentleadership = EffectiveLeadership( pSoldier );
				FLOAT ambushradiusmodifier = 10 * EffectiveExpLevel( pSoldier ) + TacticalActorModifiers::backgroundValue(*pSoldier, BG_AMBUSH_RADIUS );
				if ( gGameOptions.fNewTraitSystem )
				{
					deploymentleadership += 50 * NUM_SKILL_TRAITS( pSoldier, SQUADLEADER_NT );

					ambushradiusmodifier += 50 * NUM_SKILL_TRAITS( pSoldier, SCOUTING_NT );
				}
				// bonus with old traits, so that the check can be won
				else
				{
					deploymentleadership += 30;
				}

				usDeploymentLeadership = max( usDeploymentLeadership, deploymentleadership );

				gAmbushRadiusModifier = max( gAmbushRadiusModifier, ambushradiusmodifier / 100 );

				// Flugente: if a merc is inserted from concealed state, retreat is forbidden, as at least this merc will have to extract manually
				if ( pSoldier->featureFlags().secondaryFlags() & SOLDIER_CONCEALINSERTION )
					fRetreatAnOption = FALSE;
			}
			else
			{
				++guiNumUninvolved;
			}
		}
	}

	ubNumStationaryEnemies = NumStationaryEnemiesInSector( gubPBSectorX, gubPBSectorY );
	ubNumMobileEnemies = NumMobileEnemiesInSector( gubPBSectorX, gubPBSectorY );
	ubNumMercs = PlayerMercsInSector( gubPBSectorX, gubPBSectorY, gubPBSectorZ );

	BOOLEAN fAmbushPrevented = FALSE;

	if( gfPersistantPBI )
	{
		if( fAttackWithoutGroup )
		{
			if ( gubSpecialEncounterCodeForEnemyHeli )
			{
				if ( GetEnemyEncounterCode() != ENEMY_INVASION_AIRDROP_CODE )
					SetEnemyEncounterCode( ENEMY_INVASION_CODE);
			}
			else
			{
				//creature's attacking!
				SetEnemyEncounterCode( CreatureAttackEncounterCode() );
			}
		}
		else if ( pBattleGroup->usGroupTeam == OUR_TEAM )
		{
			if( GetEnemyEncounterCode() != BLOODCAT_AMBUSH_CODE && GetEnemyEncounterCode() != ENTERING_BLOODCAT_LAIR_CODE )
			{
				// Flugente: if the group that causes a battle is a result of a merc no longer being concealed, special code
				TacticalActor* firstMember =
					ResolvePlayerGroupMember(
						pBattleGroup->pPlayerList );
				if ( firstMember &&
					( firstMember->featureFlags().secondaryFlags() &
						SOLDIER_CONCEALINSERTION ) )
				{
					SetEnemyEncounterCode( CONCEALINSERTION_CODE );
				}
				else if( ubNumStationaryEnemies )
				{
					SetEnemyEncounterCode( ENTERING_ENEMY_SECTOR_CODE);
				}
				else
				{
					SetEnemyEncounterCode( ENEMY_ENCOUNTER_CODE );

					if ( NativeSquadMeetsTransport( *pBattleGroup ) )
					{
						SetEnemyEncounterCode( TRANSPORT_INTERCEPT_CODE );
					}
					// Flugente: no ambushes on an airdrop
					else if ( !fAirDrop )
					{
						//Don't consider ambushes until the player has reached 25% (normal) progress
						if( gfHighPotentialForAmbush )
						{
							if( Chance( 90 ) )
							{
								// SANDRO - Scout prevents ambushes no matter what
								if ( !fScoutPresent )
								{
									SetEnemyEncounterCode( ENEMY_AMBUSH_CODE );
								}
								else
								{
									fAmbushPrevented = TRUE;
									if ( gSkillTraitValues.fSCThrowMessageIfAmbushPrevented )
										ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, New113Message[MSG113_ENEMY_AMBUSH_PREVENTED] );
								}
							}
						}
						else if( gfAutoAmbush && ubNumMobileEnemies > ubNumMercs )
						{
							// SANDRO - Scout prevents ambushes no matter what
							if ( !fScoutPresent )
							{
								SetEnemyEncounterCode( ENEMY_AMBUSH_CODE );
							}
							else
							{
								fAmbushPrevented = TRUE;
								if ( gSkillTraitValues.fSCThrowMessageIfAmbushPrevented )
									ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, New113Message[MSG113_ENEMY_AMBUSH_PREVENTED] );
							}
						}
						// Madd:
						// WANNE: Added an ja2_options.ini Property "ENABLE_CHANCE_OF_ENEMY_AMBUSHES_ON_INSANE_DIFFICULT"
						//////////////////////////////////////////////////////////////////////////////////////////////////////////////
						// SANDRO - changed this a lot, now on any difficulty, the enemy can ambush your squad
						// based on difficulty level, number of mercs/enemies and other aspects
						else if( gGameExternalOptions.fEnableChanceOfEnemyAmbushes )
						{
							INT32 iChance;
							// Basic chance - progress level/2 minus highest merc exp level*2, and 10% on top
							// no (UINT8) cast: this is intentionally allowed to go negative (floored to 1 below).
							// The cast wrapped a negative base chance (experienced merc, low progress) to ~251 -> guaranteed ambush.
							iChance = ((CurrentPlayerProgressPercentage() / 2 ) - bBestExpLevel*2 ) + 15;

							if( pSector->uiFlags & SF_ENEMY_AMBUSH_LOCATION )
								iChance += 20;

							if( gfCantRetreatInPBI )
								iChance += 20;

							// adjust the chance for size of our squad
							if( ubNumMercs == 1 ) // one person is almost invisible to an army group, so reduce the chance a lot
								iChance -= 40;
							else if ( ubNumMercs == 2 ) // 2 persons are still hardly detectable
								iChance -= 25;
							else if ( ubNumMercs <= 10 ) // 3 to 10 mercs
								iChance -= (5 * (5 - ubNumMercs)); // -5% adjustment per merc (-10% to +25%)
							else // more than 10 mercs
								iChance += 30; // maximum of +30% per squad size

							// the more enemies are there the lesser the chance to be ambushed
							// (large groups of enemies can be seen from afar, so the chance is lesser)
							if ((ubNumMobileEnemies + ubNumStationaryEnemies) <= 2 )
								iChance += 20; // can make hunting retreated enemies easier
							else if ((ubNumMobileEnemies + ubNumStationaryEnemies) <= 6 ) // smaller groups actually increase the chance
								iChance += (3 * (6 - (ubNumMobileEnemies + ubNumStationaryEnemies))); // +3% adjustment per enemy
							else
								iChance -= (2 * ((ubNumMobileEnemies + ubNumStationaryEnemies) - 6)); // -2% adjustment per enemy beyond 6

							// adjust the chance for difficulty setting
							iChance = iChance + (zDiffSetting[gGameOptions.ubDifficultyLevel].iChanceOfEnemyAmbushes);

							// adjust the chance for what we know about the sector
							if( WhatPlayerKnowsAboutEnemiesInSector( gubPBSectorX, gubPBSectorY ) == KNOWS_NOTHING )
								iChance += 20;
							// HEADROCK HAM 5: Added new possible value...
							else if( WhatPlayerKnowsAboutEnemiesInSector( gubPBSectorX, gubPBSectorY ) == KNOWS_THEYRE_THERE ||
								WhatPlayerKnowsAboutEnemiesInSector( gubPBSectorX, gubPBSectorY ) == KNOWS_THEYRE_THERE_AND_WHERE_GOING )
								iChance += 5;
							//if( GetSectorFlagStatus( gubPBSectorX, gubPBSectorY, 0, SF_ALREADY_VISITED ) == TRUE )
							//	iChance -= 10; // if we already visited this sector

							// there is always a little chance
							if( iChance <= 0 )
								iChance = 1;

							// externalized modifier
							if( gGameExternalOptions.bChanceModifierEnemyAmbushes != 0 )
								iChance = ((iChance * (100 + gGameExternalOptions.bChanceModifierEnemyAmbushes)) / 100);

							if( (INT32)PreRandom( 100 ) < iChance )
							{
								if ( !fScoutPresent )
								{
									SetEnemyEncounterCode( ENEMY_AMBUSH_CODE );
								}
								else
								{
									fAmbushPrevented = TRUE;
									if ( gSkillTraitValues.fSCThrowMessageIfAmbushPrevented )
										ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, New113Message[MSG113_ENEMY_AMBUSH_PREVENTED] );
								}
							}
						}
					}

					// Flugente: improved ambush: if a real squadleader is present, we may deploy our mercs instead of having them being dropped into combat randomly
					if ( GetEnemyEncounterCode() == ENEMY_AMBUSH_CODE && usDeploymentLeadership > 120 )
					{
						SetEnemyEncounterCode( ENEMY_AMBUSH_DEPLOYMENT_CODE );
					}
					//////////////////////////////////////////////////////////////////////////////////////////////////////////////
				}
			}
		}
		else
		{ //Are enemies invading a town, or just encountered the player.
			SetEnemyEncounterCode( NativeGroupAttackEncounterCode( *pBattleGroup ) );
		}

		// haxx
		if ( pBattleGroup &&
			pBattleGroup->usGroupTeam == OUR_TEAM )
		{
			TacticalActor* firstMember =
				ResolvePlayerGroupMember(
					pBattleGroup->pPlayerList );
			if( firstMember &&
				( firstMember->featureFlags().secondaryFlags() &
					SOLDIER_CONCEALINSERTION ) )
			{
				//SetEnemyEncounterCode( CONCEALINSERTION_CODE );
			}
		}
	}

	gfHighPotentialForAmbush = FALSE;

	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// SANDRO - merc records - ambush experienced
	if ( GetEnemyEncounterCode() == ENEMY_AMBUSH_CODE || GetEnemyEncounterCode() == BLOODCAT_AMBUSH_CODE || GetEnemyEncounterCode() == ENEMY_AMBUSH_DEPLOYMENT_CODE || fAmbushPrevented )
	{
		for( SoldierID i = gTacticalStatus.Team[ OUR_TEAM ].bFirstID; i <= gTacticalStatus.Team[ OUR_TEAM ].bLastID; ++i )
		{
			TacticalActor *pSoldier = GetJa2SoldierRepository().resolve(i);
			if( pSoldier->roster().active() && pSoldier->vitals().health() && !(pSoldier->status().flags() & SOLDIER_VEHICLE) )
			{
				if ( PlayerMercInvolvedInThisCombat( pSoldier ) && pSoldier->identity().profile() != NO_PROFILE )
				{
					if ( GetEnemyEncounterCode() == ENEMY_AMBUSH_CODE || GetEnemyEncounterCode() == BLOODCAT_AMBUSH_CODE || GetEnemyEncounterCode() == ENEMY_AMBUSH_DEPLOYMENT_CODE )
						gMercProfiles[ pSoldier->identity().profile() ].records.usAmbushesExperienced++;
					else if ( fAmbushPrevented && HAS_SKILL_TRAIT( pSoldier, SCOUTING_NT ) ) // Scouts actually get this as number of prevented ambushes
						gMercProfiles[ pSoldier->identity().profile() ].records.usAmbushesExperienced++;
				}
			}
		}
	}
	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

}

struct PreBattleActionPresentation
{
	NativePreBattleActions actions{true, true, true, false};
	STR16 help[3]{};
};

PreBattleActionPresentation PrepareNativePreBattleActions(const GROUP* battleGroup,
	BOOLEAN fUsePluralVersion, BOOLEAN fRetreatAnOption)
{
	PreBattleActionPresentation result;
	if (gfAutomaticallyStartAutoResolve)
	{
		result.actions.enterSector = false;
		result.actions.retreat = false;
	}
	//Set up fast help for buttons depending on the state of the button, and disable buttons
	//when necessary.
	if( gfPersistantPBI )
	{
		if( GetEnemyEncounterCode() == ENTERING_ENEMY_SECTOR_CODE ||
			GetEnemyEncounterCode() == ENTERING_BLOODCAT_LAIR_CODE )
		{ //Don't allow autoresolve for player initiated invasion battle types
			result.actions.autoResolve = false;
			result.help[0] = gpStrategicString[ STR_PB_DISABLED_AUTORESOLVE_FASTHELP ];
		}
		else if( GetEnemyEncounterCode() == ENEMY_AMBUSH_CODE ||
			GetEnemyEncounterCode() == BLOODCAT_AMBUSH_CODE ||
			GetEnemyEncounterCode() == ENEMY_AMBUSH_DEPLOYMENT_CODE )
		{
			//Don't allow autoresolve for ambushes
			result.actions.autoResolve = false;
			result.help[0] = gzNonPersistantPBIText[ 3 ];
		}
		else if ( GetEnemyEncounterCode() == CONCEALINSERTION_CODE )
		{
			// Don't allow autoresolve
			result.actions.autoResolve = false;
			result.help[0] = gpStrategicString[STR_PB_DISABLED_AUTORESOLVE_FASTHELP];

			// No retreat possible, we must go to tactical
			fRetreatAnOption = FALSE;
		}
		else
		{
			result.help[0] = gpStrategicString[ STR_PB_AUTORESOLVE_FASTHELP ];
		}
		result.help[1] = gpStrategicString[ STR_PB_GOTOSECTOR_FASTHELP ];

		if( gfAutomaticallyStartAutoResolve )
		{
			result.actions.enterSector = false;
		}

		if( gfCantRetreatInPBI )
		{
			gfCantRetreatInPBI = FALSE;
			fRetreatAnOption = FALSE;
		}

		if( gfAutomaticallyStartAutoResolve || !fRetreatAnOption ||
			GetEnemyEncounterCode() == ENEMY_AMBUSH_CODE ||
			GetEnemyEncounterCode() == BLOODCAT_AMBUSH_CODE ||
			GetEnemyEncounterCode() == ENEMY_AMBUSH_DEPLOYMENT_CODE ||
			GetEnemyEncounterCode() == CREATURE_ATTACK_CODE ||
			GetEnemyEncounterCode() == BLOODCAT_ATTACK_CODE ||
			GetEnemyEncounterCode() == ZOMBIE_ATTACK_CODE ||
			GetEnemyEncounterCode() == BANDIT_ATTACK_CODE ||
			is_client)
		{
			result.actions.retreat = false;
			result.help[2] = gzNonPersistantPBIText[ 9 ];
		}
		else
		{
			if( !fUsePluralVersion )
			{
				result.help[2] = gpStrategicString[ STR_BP_RETREATSINGLE_FASTHELP ];
			}
			else
			{
				result.help[2] = gpStrategicString[ STR_BP_RETREATPLURAL_FASTHELP ];
			}
		}
	}
	else
	{ //use the explicit encounter code to determine what get's disable and the associated help text that is used.

		//First of all, the retreat button is always disabled seeing a battle is in progress.
		result.actions.retreat = false;
		result.help[2] = gzNonPersistantPBIText[ 0 ];
		result.help[1] = gzNonPersistantPBIText[ 1 ];
		switch( GetExplicitEnemyEncounterCode() )
		{
			case CREATURE_ATTACK_CODE:
			case ENEMY_ENCOUNTER_CODE:
			case TRANSPORT_INTERCEPT_CODE:
			case ENEMY_INVASION_CODE:
			case ENEMY_INVASION_AIRDROP_CODE:
			case BLOODCAT_ATTACK_CODE:
			case ZOMBIE_ATTACK_CODE:
			case BANDIT_ATTACK_CODE:
				result.help[0] = gzNonPersistantPBIText[ 2 ];
				break;
			case ENTERING_ENEMY_SECTOR_CODE:
				result.actions.autoResolve = false;
				result.help[0] = gzNonPersistantPBIText[ 3 ];
				break;
			case ENEMY_AMBUSH_CODE:
			case ENEMY_AMBUSH_DEPLOYMENT_CODE:
				result.actions.autoResolve = false;
				result.help[0] = gzNonPersistantPBIText[ 4 ];
				break;
			case FIGHTING_CREATURES_CODE:
				result.actions.autoResolve = false;
				result.help[0] = gzNonPersistantPBIText[ 5 ];
				break;
			case HOSTILE_CIVILIANS_CODE:
				result.actions.autoResolve = false;
				result.help[0] = gzNonPersistantPBIText[ 6 ];
				break;
			case HOSTILE_BLOODCATS_CODE:
			case BLOODCAT_AMBUSH_CODE:
			case ENTERING_BLOODCAT_LAIR_CODE:
				result.actions.autoResolve = false;
				result.help[0] = gzNonPersistantPBIText[ 7 ];
				break;
			case CONCEALINSERTION_CODE:
				// Don't allow autoresolve
				result.actions.autoResolve = false;
				result.help[0] = gpStrategicString[STR_PB_DISABLED_AUTORESOLVE_FASTHELP];

				// No retreat possible, we must go to tactical
				result.actions.retreat = false;
				result.help[2] = gzNonPersistantPBIText[9];
				break;
		}
	}

	const CampaignMapScreenPolicy campaignPolicy(
		GetGameContext().capabilities());
	if ( campaignPolicy.usesUnfinishedBusinessMapRules() &&
		campaignPolicy.shouldDisableAutoResolve(
			gGameUBOptions.AutoResolve != FALSE) )
	{
		result.actions.autoResolve = false;
	}

	result.actions.tacticalPlacement = NativePreBattleUsesTacticalPlacement(battleGroup);
	return result;
}

void RecordNativePreBattleEnemyKnowledge()
{
	SECTORINFO* pSector = &SectorInfo[SECTOR(gubPBSectorX, gubPBSectorY)];
	if( GetEnemyEncounterCode() == ENEMY_ENCOUNTER_CODE || GetEnemyEncounterCode() == TRANSPORT_INTERCEPT_CODE )
	{ //we know how many enemies are here, so until we leave the sector, we will continue to display the value.
		//the flag will get cleared when time advances after the fEnemyInSector flag is clear.

		// ALWAYS use these 2 statements together, without setting the boolean, the flag will never be cleaned up!
		pSector->uiFlags |= SF_PLAYER_KNOWS_ENEMIES_ARE_HERE;
		gfResetAllPlayerKnowsEnemiesFlags = TRUE;
	}
}

// Gameplay shared with the ordinary retreat button; no widget access or
// synthetic battle outcome. True means militia still need native autoresolve.
bool ApplyNativePreBattleRetreatGameplay()
{
	for (SoldierID i = gTacticalStatus.Team[gbPlayerNum].bFirstID; i <= gTacticalStatus.Team[gbPlayerNum].bLastID; ++i)
	{
		auto* actor = GetJa2SoldierRepository().resolve(i);
		if (actor->roster().active() && actor->vitals().health() >= OKLIFE &&
			PlayerMercInvolvedInThisCombat(actor) && actor->identity().profile() != NO_PROFILE)
			++gMercProfiles[actor->identity().profile()].records.usBattlesRetreated;
	}
	RetreatAllInvolvedPlayerGroups();
	HandleLoyaltyImplicationsOfMercRetreat(RETREAT_PBI, gubPBSectorX, gubPBSectorY, 0);
	if (NumNonPlayerTeamMembersInSector(gubPBSectorX, gubPBSectorY, MILITIA_TEAM)) return true;
	ResetMovementForNonPlayerGroupsInLocation(gubPBSectorX, gubPBSectorY);
	return false;
}

// The assignments PlayerMercInvolvedInThisCombat leaves out of a battle, for
// the preparation, which asks before the battle's sector is set. Every other
// merc on assignment fights: stock puts them on a squad when the battle is
// entered or retreated from.
bool AssignmentStaysOutOfBattle(const TacticalActor& actor) noexcept
{
	const auto assignment = actor.assignment().current();
	return assignment == IN_TRANSIT || assignment == ASSIGNMENT_POW || assignment == ASSIGNMENT_DEAD ||
		assignment == ASSIGNMENT_MINIEVENT || assignment == ASSIGNMENT_REBELCOMMAND ||
		(assignment == VEHICLE && fHelicopterIsAirBorne && actor.deployment().vehicleId() == iHelicopterVehicleId);
}

// Stock itself cannot place a spy's group, and somebody in a vehicle that is
// not there has no group to fight with. Everybody else in a vehicle gets out
// when the battle is entered, and drives off in it when it is left.
bool AssignmentUnsupportedInBattle(const TacticalActor& actor) noexcept
{
	return SPY_LOCATION(actor.assignment().current()) ||
		(actor.assignment().current() == VEHICLE && !VehicleIdIsValid(actor.deployment().vehicleId()));
}

// On foot, or a real vehicle of the players.
bool BattleGroupHasKnownTransport(const GROUP& group) noexcept
{
	if (!group.fVehicle) return group.ubTransportationMask == FOOT;
	return group.usGroupTeam == OUR_TEAM && GivenMvtGroupIdFindVehicleId(group.ubGroupID) != -1;
}

// Where a native retreat sends the group and how long it walks there. (16,16)
// is stock's "came from nowhere" (a merc who landed here): it then takes the
// first open side.
struct RetreatWay { UINT32 minutes = 0; UINT8 x = 0, y = 0; };
bool FindRetreatWay(GROUP& group, RetreatWay& way)
{
	way.x = group.ubPrevX; way.y = group.ubPrevY;
	if (way.x == 16 && way.y == 16 && !FirstOpenRetreatSector(group, way.x, way.y)) return false;
	const int dx = static_cast<int>(way.x) - group.ubSectorX, dy = static_cast<int>(way.y) - group.ubSectorY;
	const unsigned direction = dx == 0 && dy == -1 ? NORTH_STRATEGIC_MOVE :
		dx == 1 && dy == 0 ? EAST_STRATEGIC_MOVE : dx == 0 && dy == 1 ? SOUTH_STRATEGIC_MOVE :
		dx == -1 && dy == 0 ? WEST_STRATEGIC_MOVE : 4;
	if (way.x < 1 || way.x > 16 || way.y < 1 || way.y > 16 || direction == 4) return false;
	const auto cost = GetSectorMvtTimeForGroupWithoutUiCache(SECTOR(group.ubSectorX, group.ubSectorY), direction, &group);
	if (cost < 0) return false;
	way.minutes = cost ? static_cast<UINT32>(cost) : 5u;
	return way.minutes <= std::numeric_limits<UINT32>::max() / 60u - GetWorldTotalMin();
}
}

std::uint8_t NativeGroupAttackEncounterCode(const GROUP& attacker)
{
	// Our own squad walked into them. Stock also rolls for an ambush here, which
	// only a squad that can fight has any use for.
	if (attacker.usGroupTeam == OUR_TEAM)
		return NumStationaryEnemiesInSector(attacker.ubSectorX, attacker.ubSectorY) ? ENTERING_ENEMY_SECTOR_CODE :
			NativeSquadMeetsTransport(attacker) ? TRANSPORT_INTERCEPT_CODE : ENEMY_ENCOUNTER_CODE;
	if (attacker.usGroupTeam == ENEMY_TEAM && attacker.pEnemyGroup->ubIntention == TRANSPORT) return TRANSPORT_INTERCEPT_CODE;
	// Out of the queen's helicopters, for which stock has a panel without a group.
	if (attacker.usGroupTeam == ENEMY_TEAM && (attacker.uiFlags & GROUPFLAG_LANDED_FROM_AIR)) return ENEMY_INVASION_AIRDROP_CODE;
	//SAM sites not in towns will also be considered to be important
	if (GetTownIdForSector(attacker.ubSectorX, attacker.ubSectorY) ||
		(SectorInfo[SECTOR(attacker.ubSectorX, attacker.ubSectorY)].uiFlags & SF_SAM_SITE)) return ENEMY_INVASION_CODE;
	return ENEMY_ENCOUNTER_CODE;
}

bool NativeOnlyUnconsciousMercsDefend(std::uint8_t x, std::uint8_t y)
{
	unsigned down = 0;
	bool robot = false;
	for (SoldierID i = gTacticalStatus.Team[OUR_TEAM].bFirstID; i <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++i)
	{
		auto* const actor = GetJa2SoldierRepository().resolve(i);
		if (!actor || !actor->roster().active() || !actor->vitals().health() || actor->deployment().isBetweenSectors() ||
			actor->deployment().sectorX() != x || actor->deployment().sectorY() != y || actor->deployment().sectorZ() ||
			(actor->status().flags() & SOLDIER_VEHICLE) || AssignmentStaysOutOfBattle(*actor)) continue;
		// The robot does nothing without somebody on their feet to control it. A
		// person the squad escorts never fights, and shares the squad's fate.
		if (AM_A_ROBOT(actor)) { robot = true; continue; }
		GROUP* const group = GetGroup(actor->deployment().groupId());
		if ((actor->vitals().health() >= OKLIFE && !AM_AN_EPC(actor)) ||
			AssignmentUnsupportedInBattle(*actor) || !group || GroupHasInTransitDeadOrPOWMercs(group)) return false;
		++down;
	}
	return down != 0 || robot; // left behind on its own it cannot decide anything either
}

// Somebody in the sector who can fight, in whichever squad.
static bool NativeMercCanFightIn(std::uint8_t x, std::uint8_t y)
{
	for (SoldierID i = gTacticalStatus.Team[OUR_TEAM].bFirstID; i <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++i)
	{
		auto* const actor = GetJa2SoldierRepository().resolve(i);
		if (actor && actor->roster().active() && actor->vitals().health() >= OKLIFE && !actor->deployment().isBetweenSectors() &&
			actor->deployment().sectorX() == x && actor->deployment().sectorY() == y && !actor->deployment().sectorZ() &&
			!(actor->status().flags() & SOLDIER_VEHICLE) && !AM_A_ROBOT(actor) && !AM_AN_EPC(actor) &&
			!AssignmentStaysOutOfBattle(*actor) && !AssignmentUnsupportedInBattle(*actor)) return true;
	}
	return false;
}

GROUP* FindNativePreBattleSquad(std::uint8_t x, std::uint8_t y)
{
	for (GROUP* group = gpGroupList; group; group = group->next)
	{
		if (group->usGroupTeam != OUR_TEAM || !group->pPlayerList || group->fBetweenSectors || !BattleGroupHasKnownTransport(*group) ||
			group->ubSectorX != x || group->ubSectorY != y || group->ubSectorZ || GroupHasInTransitDeadOrPOWMercs(group)) continue;
		bool fits = true, speaker = false;
		for (const PLAYERGROUP* member = group->pPlayerList; member; member = member->next)
		{
			const auto* actor = ResolvePlayerGroupMember(member);
			fits = fits && actor && !actor->deployment().isBetweenSectors() && actor->deployment().sectorX() == x &&
				actor->deployment().sectorY() == y && !actor->deployment().sectorZ();
			if (!fits || (actor->status().flags() & SOLDIER_VEHICLE)) continue; // the vehicle itself rides with its group
			fits = !AssignmentStaysOutOfBattle(*actor) && !AssignmentUnsupportedInBattle(*actor);
			speaker = speaker || (actor->vitals().health() >= OKLIFE && !AM_A_ROBOT(actor) && !AM_AN_EPC(actor));
		}
		if (fits && speaker) return group;
	}
	return nullptr;
}

bool NativePreBattleEnemyCountKnown()
{
	const auto code = GetEnemyEncounterCode();
	// HEADROCK HAM 5 added the raids to the encounters whose number is unknown.
	return code != CREATURE_ATTACK_CODE && code != BLOODCAT_AMBUSH_CODE && code != ENTERING_BLOODCAT_LAIR_CODE &&
		code != BLOODCAT_ATTACK_CODE && code != ZOMBIE_ATTACK_CODE && code != BANDIT_ATTACK_CODE &&
		WhatPlayerKnowsAboutEnemiesInSector( gubPBSectorX, gubPBSectorY ) >= KNOWS_THEYRE_THERE_AND_HOW_MANY;
}

bool NativePreBattleUsesTacticalPlacement(const GROUP* battleGroup)
{
	return gfPersistantPBI && battleGroup &&
		battleGroup->usGroupTeam == OUR_TEAM &&
		GetEnemyEncounterCode() != ENEMY_AMBUSH_CODE &&
		GetEnemyEncounterCode() != CREATURE_ATTACK_CODE &&
		GetEnemyEncounterCode() != BLOODCAT_AMBUSH_CODE &&
		GetEnemyEncounterCode() != ENEMY_INVASION_AIRDROP_CODE &&
		GetEnemyEncounterCode() != CONCEALINSERTION_CODE &&
		GetEnemyEncounterCode() != BLOODCAT_ATTACK_CODE &&
		GetEnemyEncounterCode() != ZOMBIE_ATTACK_CODE &&
		GetEnemyEncounterCode() != BANDIT_ATTACK_CODE;
}

bool IsHeadlessPreBattleActive() noexcept { return gHeadlessPreBattleActive; }
bool IsHeadlessPreBattleEntryInProgress() noexcept { return gHeadlessPreBattleEntering; }
bool HeadlessPreBattleOffersAutoResolve() noexcept { return gHeadlessPreBattleActive && gHeadlessPreBattleActions.autoResolve; }

bool NativeBattleMercsCanRetreat()
{
	for (GROUP* group = gpGroupList; group; group = group->next)
	{
		// Empty vehicles stay where they are.
		if (!PlayerGroupInvolvedInThisCombat(group) || (group->fVehicle && !DoesVehicleGroupHaveAnyPassengers(group))) continue;
		RetreatWay way;
		if (!FindRetreatWay(*group, way)) return false;
	}
	return true;
}

void ResetHeadlessPreBattle() noexcept
{
	if (!gHeadlessPreBattleActive) return;
	ResetPreBattleGroup();
	gfPersistantPBI = FALSE;
	gfBlitBattleSectorLocator = FALSE;
	gfCantRetreatInPBI = FALSE;
}

extern BOOLEAN gfProcessingGameEvents;
extern BOOLEAN IsThereMilitiaInAdjacentSector(INT16, INT16);
extern void DoMilitiaHelpFromAdjacentSectors(INT16, INT16);
extern GARRISON_GROUP* gGarrisonGroup;
extern INT32 giGarrisonArraySize;

NativePreBattlePrepareResult PrepareHeadlessPreBattle(GROUP& battleGroup,
	GROUP& dialogGroup, bool justRetreated, NativePreBattleReinforcement reinforcement,
	NativePreBattlePreparation& output)
{
	using Result = NativePreBattlePrepareResult;
	if (gHeadlessPreBattleActive || gfPreBattleInterfaceActive || IsAutoResolveActive() ||
		IsJa2TacticalWorldLoaded() || GetCurrentScreen() != MAP_SCREEN || GetPendingNewScreen() == MSG_BOX_SCREEN || gfProcessingGameEvents ||
		gfTacticalTraversal || fDisableMapInterfaceDueToBattle || gfEnteringMapScreenToEnterPreBattleInterface ||
		gfAutomaticallyStartAutoResolve || gfDelayAutoResolveStart || gfTransitionMapscreenToAutoResolve ||
		ResolvePreBattleGroup()) return Result::InvalidContext;
	const bool playerAttack = battleGroup.usGroupTeam == OUR_TEAM;
	const bool enemyAttack = battleGroup.usGroupTeam == ENEMY_TEAM;
	if (is_client || (!playerAttack && !enemyAttack) || dialogGroup.usGroupTeam != OUR_TEAM ||
		!BattleGroupHasKnownTransport(battleGroup) || !BattleGroupHasKnownTransport(dialogGroup) ||
		battleGroup.fBetweenSectors || dialogGroup.fBetweenSectors ||
		(playerAttack ? !battleGroup.pPlayerList : !battleGroup.pEnemyGroup) || !dialogGroup.pPlayerList ||
		battleGroup.ubSectorZ || dialogGroup.ubSectorZ ||
		battleGroup.ubSectorX < 1 || battleGroup.ubSectorX > 16 || battleGroup.ubSectorY < 1 || battleGroup.ubSectorY > 16 ||
		dialogGroup.ubSectorX != battleGroup.ubSectorX || dialogGroup.ubSectorY != battleGroup.ubSectorY)
		return Result::UnsupportedContext;
	if (enemyAttack)
	{
		const auto& enemy = *battleGroup.pEnemyGroup;
		const unsigned size = static_cast<unsigned>(enemy.ubNumAdmins) + enemy.ubNumTroops +
			enemy.ubNumElites + enemy.ubNumTanks + enemy.ubNumJeeps + enemy.ubNumRobots;
		if (!size || size != battleGroup.ubGroupSize) return Result::UnsupportedContext;
	}
	const bool bloodcats = GetEnemyEncounterCode() == BLOODCAT_AMBUSH_CODE || GetEnemyEncounterCode() == ENTERING_BLOODCAT_LAIR_CODE;
	if (enemyAttack && bloodcats) return Result::UnsupportedContext;
	// Creatures come without a group: the squad in the town stands for the battle.
	const bool creatures = playerAttack && CreaturesAreAttacking(battleGroup.ubSectorX, battleGroup.ubSectorY) &&
		GetEnemyEncounterCode() == CreatureAttackEncounterCode();
	unsigned speakers = 0;
	for (const PLAYERGROUP* member = dialogGroup.pPlayerList; member; member = member->next)
	{
		const auto* actor = ResolvePlayerGroupMember(member);
		if (!actor || actor->deployment().isBetweenSectors() || actor->deployment().sectorX() != battleGroup.ubSectorX ||
			actor->deployment().sectorY() != battleGroup.ubSectorY || actor->deployment().sectorZ())
			return Result::UnsupportedContext;
		if (actor->status().flags() & SOLDIER_VEHICLE) continue; // the vehicle itself rides with its group
		if (AssignmentStaysOutOfBattle(*actor) || AssignmentUnsupportedInBattle(*actor)) return Result::UnsupportedContext;
		if (actor->vitals().health() >= OKLIFE && !AM_A_ROBOT(actor) && !AM_AN_EPC(actor)) ++speakers;
	}
	// Unconscious/militia-only battles have their own native autoresolve branch.
	// A squad nobody can speak for fights beside one that can, as in stock.
	if (!speakers && !NativeMercCanFightIn(battleGroup.ubSectorX, battleGroup.ubSectorY)) return Result::UnsupportedContext;
	// No sector is loaded, so whoever still counts as in a battle here is left over
	// from one: a patrol, say, that moved on while its men fought on in the sector.
	auto& sector = SectorInfo[SECTOR(battleGroup.ubSectorX, battleGroup.ubSectorY)];
	sector.ubAdminsInBattle = sector.ubTroopsInBattle = sector.ubElitesInBattle = sector.ubCreaturesInBattle = 0;
	sector.ubTanksInBattle = sector.ubJeepsInBattle = sector.ubRobotsInBattle = 0;
	if (sector.ubGarrisonID != NO_GARRISON && (!gGarrisonGroup || sector.ubGarrisonID >= giGarrisonArraySize))
		return Result::InvalidContext;
	// The caller bounded the list. Validate AI unions before native ambush and
	// enemy-count routines inspect them (the friendly observation does not).
	for (const GROUP* group = gpGroupList; group; group = group->next)
	{
		if (group->usGroupTeam == OUR_TEAM) continue;
		if (!group->pEnemyGroup) return Result::InvalidContext;
		if (group->ubSectorX != battleGroup.ubSectorX || group->ubSectorY != battleGroup.ubSectorY) continue;
		auto& enemy = *group->pEnemyGroup;
		enemy.ubAdminsInBattle = enemy.ubTroopsInBattle = enemy.ubElitesInBattle = 0;
		enemy.ubTanksInBattle = enemy.ubJeepsInBattle = enemy.ubRobotsInBattle = 0;
	}
	// A new retreat sector can require a native assertion/dialog if isolated.
	// Refuse that context before waking anyone or consuming an ambush roll.
	bool retreatSectorExists = false;
	for (unsigned direction = 0; direction < 4; ++direction)
		if (sector.ubTraversability[direction] != GROUNDBARRIER && sector.ubTraversability[direction] != EDGEOFWORLD)
			retreatSectorExists = true;
	if (gTacticalStatus.Team[OUR_TEAM].bFirstID > gTacticalStatus.Team[OUR_TEAM].bLastID ||
		static_cast<UINT16>(gTacticalStatus.Team[OUR_TEAM].bLastID) >= GetJa2SoldierRepository().capacity()) return Result::InvalidContext;
	for (SoldierID i = gTacticalStatus.Team[OUR_TEAM].bFirstID; i <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++i)
	{
		const auto* actor = GetJa2SoldierRepository().resolve(i);
		if (!actor) return Result::InvalidContext;
		if (!retreatSectorExists && actor->roster().active() && actor->vitals().health() &&
			actor->deployment().sectorX() == battleGroup.ubSectorX && actor->deployment().sectorY() == battleGroup.ubSectorY &&
			!actor->deployment().sectorZ() && actor->deployment().previousSectorId() == 255)
			return Result::UnsupportedContext;
	}
	const bool reinforcementsOffered = !bloodcats && !creatures && gGameExternalOptions.gfAllowReinforcements &&
		IsThereMilitiaInAdjacentSector(battleGroup.ubSectorX, battleGroup.ubSectorY);
	if (reinforcementsOffered && reinforcement == NativePreBattleReinforcement::Unasked)
		return Result::ReinforcementDecisionRequired;
	if (!SetPreBattleGroup(&battleGroup)) return Result::InvalidContext;

	// From this point preparation is occupied even if a native operation throws.
	// The runtime latches that failure; no retry may replay partial side effects.
	gHeadlessPreBattleActive = true;
	gfPersistantPBI = TRUE;
	gfBlitBattleSectorLocator = TRUE;
	gubPBSectorX = battleGroup.ubSectorX; gubPBSectorY = battleGroup.ubSectorY; gubPBSectorZ = battleGroup.ubSectorZ;
	gAmbushRadiusModifier = 0.0f;
	if (creatures)
	{
		// Stock opens its panel at once: nobody speaks first, and no militia are sent for.
		if (!CheckFact(FACT_FIRST_BATTLE_FOUGHT, 0)) SetFactTrue(FACT_FIRST_BATTLE_BEING_FOUGHT);
	}
	else if (!bloodcats)
	{
		if (gGameExternalOptions.gfAllowReinforcements) gTacticalStatus.uiFlags &= ~WANT_MILITIA_REINFORCEMENTS;
		ApplyNativePreBattleMorale(dialogGroup);
		if (justRetreated) gfCantRetreatInPBI = TRUE;
		// Preserve the normal native speaker draw, without queuing a GUI quote or
		// taking its global pause lock. Bloodcat notification never takes this path.
		if (speakers) (void)Random(speakers);
		if (!CheckFact(FACT_FIRST_BATTLE_FOUGHT, 0)) SetFactTrue(FACT_FIRST_BATTLE_BEING_FOUGHT);
		// The stock Yes answer to the reinforcement box (MSCallBack): militia
		// from the neighbouring sectors move into the battle sector.
		if (reinforcementsOffered && reinforcement == NativePreBattleReinforcement::Accepted)
		{
			gTacticalStatus.uiFlags |= WANT_MILITIA_REINFORCEMENTS;
			DoMilitiaHelpFromAdjacentSectors(battleGroup.ubSectorX, battleGroup.ubSectorY);
		}
	}
	GROUP* preparedGroup = creatures ? nullptr : &battleGroup;
	BOOLEAN plural = FALSE, retreat = TRUE;
	PrepareNativePreBattleParticipants(preparedGroup, plural, retreat);
	preparedGroup = &battleGroup;
	if (creatures) (void)SetPreBattleGroup(preparedGroup); // it may have become another squad's in the town
	RecordNativePreBattleEnemyKnowledge();
	NativePreBattlePreparation prepared;
	prepared.actions = PrepareNativePreBattleActions(preparedGroup, plural, retreat).actions;
	prepared.encounterCode = GetEnemyEncounterCode();
	prepared.involvedMercs = guiNumInvolved; prepared.uninvolvedMercs = guiNumUninvolved;
	// The panel's counts, as RenderPreBattleInterface reads them.
	prepared.enemiesKnown = NativePreBattleEnemyCountKnown();
	if (prepared.enemiesKnown) prepared.enemies = NumNonPlayerTeamMembersInSector(gubPBSectorX, gubPBSectorY, ENEMY_TEAM);
	prepared.militia = NumNonPlayerTeamMembersInSector(gubPBSectorX, gubPBSectorY, MILITIA_TEAM);
	// A choice the server could not carry out is not offered.
	if (prepared.militia && !ResolveHeadlessPreBattleMilitiaFight()) prepared.actions.retreat = false;
	prepared.ambushRadiusModifier = gAmbushRadiusModifier;
	gHeadlessPreBattleActions = prepared.actions;
	gubSpecialEncounterCodeForEnemyHeli = FALSE;
	SetMusicMode(MUSIC_TACTICAL_ENEMYPRESENT); // the players hear the server's music
	InterruptTime(); StopTimeCompression(); PauseGame();
	output = prepared;
	return Result::Prepared;
}

bool RestoreHeadlessPreBattle(GROUP& battleGroup, const NativePreBattlePreparation& saved)
{
	if (gHeadlessPreBattleActive || gfPreBattleInterfaceActive || IsAutoResolveActive() || IsJa2TacticalWorldLoaded() ||
		battleGroup.fBetweenSectors || battleGroup.ubSectorZ || GetEnemyEncounterCode() != saved.encounterCode) return false;
	if (!gfPersistantPBI || gubPBSectorX != battleGroup.ubSectorX || gubPBSectorY != battleGroup.ubSectorY || gubPBSectorZ ||
		!SetPreBattleGroup(&battleGroup)) return false;
	// Stock names a battle's sector, and so its mercs, only while it is active.
	gHeadlessPreBattleActive = true;
	UINT32 involved = 0, uninvolved = 0;
	for (SoldierID i = gTacticalStatus.Team[OUR_TEAM].bFirstID; i <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++i)
	{
		auto* actor = GetJa2SoldierRepository().resolve(i);
		if (!actor || !actor->roster().active() || !actor->vitals().health() || (actor->status().flags() & SOLDIER_VEHICLE)) continue;
		++(PlayerMercInvolvedInThisCombat(actor) ? involved : uninvolved);
	}
	if (involved != saved.involvedMercs || uninvolved != saved.uninvolvedMercs)
	{
		ResetPreBattleGroup();
		return false;
	}
	gHeadlessPreBattleActions = saved.actions;
	gfBlitBattleSectorLocator = TRUE;
	gAmbushRadiusModifier = saved.ambushRadiusModifier;
	guiNumInvolved = involved; guiNumUninvolved = uninvolved;
	return true;
}

bool ApplyHeadlessPreBattleDeployment()
{
	if (!gHeadlessPreBattleEntering || !gHeadlessPreBattleActive || gHeadlessPreBattleDeploymentApplied)
		return false;
	if (gHeadlessPreBattleActions.tacticalPlacement && !SpreadHeadlessPreBattleMercs()) return false;
	gHeadlessPreBattleDeploymentApplied = true;
	return true;
}

NativePreBattleEnterResult EnterHeadlessPreBattle(NativePreBattleDeployment deployment)
{
	using Result = NativePreBattleEnterResult;
	if (!gHeadlessPreBattleActive || gHeadlessPreBattleEntering || !ResolvePreBattleGroup() ||
		!gHeadlessPreBattleActions.enterSector || !gfPersistantPBI || !gfBlitBattleSectorLocator ||
		gfPreBattleInterfaceActive || IsAutoResolveActive() || gfEnterTacticalPlacementGUI || gfTacticalPlacementGUIActive ||
		IsJa2TacticalWorldLoaded() || GetCurrentScreen() != MAP_SCREEN || GetPendingNewScreen() == MSG_BOX_SCREEN || gfProcessingGameEvents ||
		gfTacticalTraversal || (gTacticalStatus.uiFlags & LOADING_SAVED_GAME) || PauseStateLocked() ||
		fDisableMapInterfaceDueToBattle || gfEnteringMapScreenToEnterPreBattleInterface ||
		gfAutomaticallyStartAutoResolve || gfDelayAutoResolveStart || gfTransitionMapscreenToAutoResolve ||
		// The legacy loader treats matching coordinates as an already loaded map.
		(gWorldSectorX == gubPBSectorX && gWorldSectorY == gubPBSectorY && gbWorldSectorZ == gubPBSectorZ))
		return Result::InvalidContext;
	if (is_networked || gubPBSectorZ || gubPBSectorX < 1 || gubPBSectorX > 16 ||
		gubPBSectorY < 1 || gubPBSectorY > 16 || deployment > NativePreBattleDeployment::Spread) return Result::UnsupportedContext;
	if (gHeadlessPreBattleActions.tacticalPlacement && deployment != NativePreBattleDeployment::Spread)
		return Result::DeploymentRequired;
	if (!gHeadlessPreBattleActions.tacticalPlacement && deployment != NativePreBattleDeployment::Forced)
		return Result::UnsupportedContext;
	// Mercs on foot, on a squad, on assignment or in a vehicle (stock puts the
	// last two on squads below). POW releases need their own native decisions;
	// never silently exercise those UI-dependent branches.
	unsigned involved = 0;
	if (gTacticalStatus.Team[OUR_TEAM].bFirstID > gTacticalStatus.Team[OUR_TEAM].bLastID ||
		static_cast<UINT16>(gTacticalStatus.Team[OUR_TEAM].bLastID) >= GetJa2SoldierRepository().capacity()) return Result::InvalidContext;
	for (SoldierID i = gTacticalStatus.Team[OUR_TEAM].bFirstID; i <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++i)
	{
		auto* actor = GetJa2SoldierRepository().resolve(i);
		if (!actor) return Result::InvalidContext;
		// Pending hires already carry their landing coordinates and the dead keep
		// theirs, but native PlayerMercInvolvedInThisCombat excludes both. So it
		// does a robot nobody controls and the vehicles, which the sector's own
		// entry places; people the squad escorts come along.
		if (!actor->roster().active() || actor->deployment().isBetweenSectors() || AssignmentStaysOutOfBattle(*actor) ||
			(actor->status().flags() & SOLDIER_VEHICLE) ||
			!CurrentBattleSectorIs(actor->deployment().sectorX(), actor->deployment().sectorY(), actor->deployment().sectorZ()) ||
			(AM_A_ROBOT(actor) && !PlayerMercInvolvedInThisCombat(actor))) continue;
		if (!actor->vitals().health() || AssignmentUnsupportedInBattle(*actor) ||
			((actor->status().flags() & (SOLDIER_DRIVER | SOLDIER_PASSENGER)) && actor->assignment().current() != VEHICLE) ||
			(actor->featureFlags().primaryFlags() & SOLDIER_AIRDROP))
			return Result::UnsupportedContext;
		if (gHeadlessPreBattleActions.tacticalPlacement && GetEnemyEncounterCode() != ENEMY_AMBUSH_DEPLOYMENT_CODE &&
			!(actor->featureFlags().secondaryFlags() & SOLDIER_CONCEALINSERTION))
		{
			// From an edge, or from the air: a merc who landed here starts in the middle.
			const auto code = actor->deployment().strategicInsertionCode();
			if (code > INSERTION_CODE_WEST && code != INSERTION_CODE_CENTER &&
				!((code == INSERTION_CODE_PRIMARY_EDGEINDEX || code == INSERTION_CODE_SECONDARY_EDGEINDEX) &&
				 actor->deployment().strategicInsertionData() >= INSERTION_CODE_NORTH &&
				 actor->deployment().strategicInsertionData() <= INSERTION_CODE_WEST)) return Result::UnsupportedContext;
		}
		++involved;
	}
	if (!involved || involved != guiNumInvolved) return Result::InvalidContext;
	// Ask the native filename resolver without consuming its alternate-map flag
	// or allowing its placeholder fallback. A missing real map is a safe reject.
	CHAR8 filename[50];
	const BOOLEAN alternateMap = gfUseAlternateMap;
	GetMapFileName(gubPBSectorX, gubPBSectorY, gubPBSectorZ, filename, FALSE, TRUE);
	gfUseAlternateMap = alternateMap;
	if (!MapExists(reinterpret_cast<UINT8*>(filename))) return Result::MapUnavailable;
	struct EntryScope
	{
		EntryScope() { gHeadlessPreBattleEntering = true; gHeadlessPreBattleDeploymentApplied = false; }
		~EntryScope() { gHeadlessPreBattleEntering = false; }
	} entering;
	InterruptTime(); StopTimeCompression(); PauseGame();
	PutNonSquadMercsInBattleSectorOnSquads(TRUE);
	ClearMovementForAllInvolvedPlayerGroups();
	const auto x = gubPBSectorX, y = gubPBSectorY, z = gubPBSectorZ;
	if (!SetCurrentWorldSector(x, y, z) || !gHeadlessPreBattleDeploymentApplied ||
		!IsJa2TacticalWorldLoaded() || gWorldSectorX != x || gWorldSectorY != y || gbWorldSectorZ != z ||
		IsHeadlessPreBattleActive() || gfPreBattleInterfaceActive || gfTacticalPlacementGUIActive || gfEnterTacticalPlacementGUI ||
		GetPendingNewScreen() == MSG_BOX_SCREEN)
		return Result::Failed;
	for (SoldierID i = gTacticalStatus.Team[OUR_TEAM].bFirstID; i <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++i)
	{
		const auto* actor = GetJa2SoldierRepository().resolve(i);
		if (!actor || !actor->roster().active() || actor->deployment().isBetweenSectors() || AssignmentStaysOutOfBattle(*actor) ||
			(actor->status().flags() & SOLDIER_VEHICLE) ||
			actor->deployment().sectorX() != x || actor->deployment().sectorY() != y || actor->deployment().sectorZ() != z) continue;
		if (!actor->roster().inSector() || TileIsOutOfBounds(actor->position().gridNo())) return Result::Failed;
	}
	// PrepareLoadedSector owns population/AI/unpause and clears the native group.
	// Match the logical part of KillPreBattleInterface, without nonexistent UI.
	gfPersistantPBI = FALSE;
	SetTacticalInterfaceFlags(0);
	return Result::Entered;
}

GROUP* ResolveHeadlessPreBattleMilitiaFight()
{
	if (!NumNonPlayerTeamMembersInSector(gubPBSectorX, gubPBSectorY, MILITIA_TEAM)) return nullptr;
	const auto fights = [](const GROUP* group) {
		return group && group->usGroupTeam == ENEMY_TEAM && group->pEnemyGroup && !group->fBetweenSectors &&
			group->ubSectorX == gubPBSectorX && group->ubSectorY == gubPBSectorY && !group->ubSectorZ;
	};
	if (GROUP* const attacker = ResolvePreBattleGroup(); fights(attacker)) return attacker;
	for (GROUP* group = gpGroupList; group; group = group->next)
		if (fights(group)) return group;
	return nullptr;
}

NativePreBattleRetreatResult RetreatHeadlessPreBattle()
{
	using Result = NativePreBattleRetreatResult;
	if (!gHeadlessPreBattleActive || gHeadlessPreBattleEntering || !ResolvePreBattleGroup() ||
		!gfPersistantPBI || !gfBlitBattleSectorLocator || gfPreBattleInterfaceActive || IsAutoResolveActive() ||
		gfEnterTacticalPlacementGUI || gfTacticalPlacementGUIActive || IsJa2TacticalWorldLoaded() ||
		GetCurrentScreen() != MAP_SCREEN || GetPendingNewScreen() == MSG_BOX_SCREEN || gfProcessingGameEvents ||
		gfTacticalTraversal || (gTacticalStatus.uiFlags & LOADING_SAVED_GAME) || PauseStateLocked() || !GamePaused() ||
		fDisableMapInterfaceDueToBattle || gfEnteringMapScreenToEnterPreBattleInterface ||
		gfAutomaticallyStartAutoResolve || gfDelayAutoResolveStart || gfTransitionMapscreenToAutoResolve)
		return Result::InvalidContext;
	if (!gHeadlessPreBattleActions.retreat) return Result::NotPermitted;
	if (is_networked || gbPlayerNum != OUR_TEAM || gubPBSectorZ ||
		gubPBSectorX < 1 || gubPBSectorX > 16 || gubPBSectorY < 1 || gubPBSectorY > 16)
		return Result::UnsupportedContext;
	// Stock's button hands the battle to autoresolve when militia stay behind; the
	// caller does that with the army group they fight.
	const bool militiaStays = NumNonPlayerTeamMembersInSector(gubPBSectorX, gubPBSectorY, MILITIA_TEAM) != 0;
	if (militiaStays && !ResolveHeadlessPreBattleMilitiaFight()) return Result::AutoResolveRequired;
	if (gTacticalStatus.Team[OUR_TEAM].bFirstID > gTacticalStatus.Team[OUR_TEAM].bLastID ||
		static_cast<UINT16>(gTacticalStatus.Team[OUR_TEAM].bLastID) >= GetJa2SoldierRepository().capacity())
		return Result::InvalidContext;
	unsigned involved = 0;
	for (SoldierID i = gTacticalStatus.Team[OUR_TEAM].bFirstID; i <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++i)
	{
		auto* actor = GetJa2SoldierRepository().resolve(i);
		if (!actor) return Result::InvalidContext;
		if (!actor->roster().active() || actor->deployment().isBetweenSectors() || AssignmentStaysOutOfBattle(*actor) ||
			(actor->status().flags() & SOLDIER_VEHICLE) || // goes with its riders, or stays behind empty
			!CurrentBattleSectorIs(actor->deployment().sectorX(), actor->deployment().sectorY(), actor->deployment().sectorZ()) ||
			(AM_A_ROBOT(actor) && !PlayerMercInvolvedInThisCombat(actor))) continue;
		if (!actor->vitals().health() || actor->roster().inSector() || AssignmentUnsupportedInBattle(*actor) ||
			((actor->status().flags() & (SOLDIER_DRIVER | SOLDIER_PASSENGER)) && actor->assignment().current() != VEHICLE) ||
			(actor->featureFlags().primaryFlags() & SOLDIER_AIRDROP))
			return Result::UnsupportedContext;
		auto* group = GetGroup(actor->deployment().groupId());
		if (!group || !PlayerGroupInvolvedInThisCombat(group)) return Result::InvalidContext;
		++involved;
	}
	if (!involved || involved != guiNumInvolved) return Result::InvalidContext;
	struct Departure { GROUP* group = nullptr; RetreatWay way; };
	std::array<Departure, 256> departures{};
	std::size_t count = 0;
	const UINT32 seconds = GetWorldTotalSeconds(), now = GetWorldTotalMin();
	auto& queue = GetJa2CampaignEventQueue();
	if (!queue.validate()) return Result::InvalidContext;
	// The outer owner has bounded the complete native graph and checked route
	// ownership. Validate every retreat destination before any paths are freed
	// or any merc leaves an assignment.
	for (GROUP* group = gpGroupList; group; group = group->next)
	{
		// Stock leaves an empty vehicle behind (RetreatAllInvolvedPlayerGroups).
		if (!PlayerGroupInvolvedInThisCombat(group) || (group->fVehicle && !DoesVehicleGroupHaveAnyPassengers(group))) continue;
		RetreatWay way;
		if (count == departures.size() || !BattleGroupHasKnownTransport(*group) || !group->pPlayerList ||
			!FindRetreatWay(*group, way)) return Result::UnsupportedContext;
		for (const auto* event = queue.head(); event; event = event->next)
			if (event->parameter == group->ubGroupID &&
				(event->callbackId == EVENT_GROUP_ARRIVAL || event->callbackId == EVENT_GROUP_ABOUT_TO_ARRIVE))
				return Result::InvalidContext;
		++count;
	}
	if (!count) return Result::InvalidContext;

	// Native event allocation or enemy response can fail after movement starts.
	// Do not clear the prepared decision until all native postconditions hold.
	InterruptTime(); StopTimeCompression(); PauseGame();
	// Stock's retreat regroups first (RetreatAllInvolvedPlayerGroups) and then
	// finds nothing left to regroup. A merc's own group ends on joining a
	// squad, so the departures are listed after it.
	PutNonSquadMercsInBattleSectorOnSquads(FALSE);
	count = 0;
	for (GROUP* group = gpGroupList; group; group = group->next)
	{
		if (!PlayerGroupInvolvedInThisCombat(group) || (group->fVehicle && !DoesVehicleGroupHaveAnyPassengers(group))) continue;
		if (count == departures.size() || !FindRetreatWay(*group, departures[count].way)) return Result::Failed;
		departures[count++].group = group;
	}
	if (!count) return Result::Failed;
	if (ApplyNativePreBattleRetreatGameplay() != militiaStays || !queue.validate() || GetWorldTotalSeconds() != seconds ||
		IsJa2TacticalWorldLoaded() || GetPendingNewScreen() == MSG_BOX_SCREEN ||
		!gHeadlessPreBattleActive || GetCurrentScreen() != MAP_SCREEN) return Result::Failed;
	for (std::size_t i = 0; i < count; ++i)
	{
		const auto& departure = departures[i];
		const auto* group = departure.group;
		if (!group->fBetweenSectors || !(group->uiFlags & GROUPFLAG_JUST_RETREATED_FROM_BATTLE) || group->pWaypoints ||
			group->ubNextX != departure.way.x || group->ubNextY != departure.way.y || group->uiTraverseTime != departure.way.minutes ||
			group->uiArrivalTime != now + departure.way.minutes) return Result::Failed;
		unsigned arrivals = 0, warnings = 0;
		for (const auto* event = queue.head(); event; event = event->next)
		{
			if (event->parameter != group->ubGroupID) continue;
			if (event->callbackId == EVENT_GROUP_ARRIVAL)
			{
				if (event->scheduledSeconds != group->uiArrivalTime * 60u) return Result::Failed;
				++arrivals;
			}
			if (event->callbackId == EVENT_GROUP_ABOUT_TO_ARRIVE)
			{
				if (event->scheduledSeconds != (group->uiArrivalTime - 30u) * 60u) return Result::Failed;
				++warnings;
			}
		}
		if (arrivals != 1 || warnings != (departure.way.minutes > 30u ? 1u : 0u)) return Result::Failed;
		for (const auto* member = group->pPlayerList; member; member = member->next)
		{
			const auto* actor = ResolvePlayerGroupMember(member);
			if (!actor || !actor->deployment().isBetweenSectors() || actor->roster().inSector() || !actor->strategicPath().empty())
				return Result::Failed;
		}
	}
	ResetHeadlessPreBattle();
	StopTimeCompression(); PauseGame();
	if (militiaStays) return Result::RetreatedMilitiaFightsOn;
	SetMusicMode(MUSIC_TACTICAL_NOTHING);
	return Result::Retreated;
}

void InitPreBattleInterface( GROUP *pBattleGroup, BOOLEAN fPersistantPBI )
{
	if (IsHeadlessPreBattleActive()) return;
	VOBJECT_DESC	VObjectDesc;
	BOOLEAN fUsePluralVersion = FALSE;
	BOOLEAN fRetreatAnOption = TRUE;
	gAmbushRadiusModifier = 0.0f;

	bListOffset = 0;

	// ARM: Feb01/98 - Cancel out of mapscreen movement plotting if PBI subscreen is coming up
	if ( ( GetSelectedDestChar() != -1) || fPlotForHelicopter || fPlotForMilitia )
	{
		AbortMovementPlottingMode( );
	}

	if( gfPreBattleInterfaceActive )
		return;

	//CHRISL: If for some reason we're not looking at a valid sector, leave the preBattleInterface.
	if(	pBattleGroup != NULL && (pBattleGroup->ubSectorX < MINIMUM_VALID_X_COORDINATE ||
		pBattleGroup->ubSectorX > MAXIMUM_VALID_X_COORDINATE ||
		pBattleGroup->ubSectorY < MINIMUM_VALID_Y_COORDINATE ||
		pBattleGroup->ubSectorY > MAXIMUM_VALID_Y_COORDINATE ||
		pBattleGroup->ubSectorZ < MINIMUM_VALID_Z_COORDINATE ||
		pBattleGroup->ubSectorZ > MAXIMUM_VALID_Z_COORDINATE) )
	{
		return;
	}

	gfPersistantPBI = fPersistantPBI;

	if( gfPersistantPBI )
	{
		gfBlitBattleSectorLocator = TRUE;
		gfBlinkHeader = FALSE;

#ifdef JA2BETAVERSION
		if( pBattleGroup )
		{
			ValidateAndCorrectInBattleCounters( pBattleGroup );
		}
#endif

		//	InitializeTacticalStatusAtBattleStart();
		// CJC, Oct 5 98: this is all we should need from InitializeTacticalStatusAtBattleStart()
		if( GetEnemyEncounterCode() != BLOODCAT_AMBUSH_CODE && GetEnemyEncounterCode() != ENTERING_BLOODCAT_LAIR_CODE )
		{
			if ( !CheckFact( FACT_FIRST_BATTLE_FOUGHT, 0 ) )
			{
				SetFactTrue( FACT_FIRST_BATTLE_BEING_FOUGHT );
			}
		}

		//If we are currently in the AI Viewer development utility, then remove it first.	It automatically
		//returns to the mapscreen upon removal, which is where we want to go.
#ifdef JA2BETAVERSION
		if( GetCurrentScreen() == AIVIEWER_SCREEN )
		{
			gfExitViewer = TRUE;
			(void)SetPreBattleGroup(pBattleGroup);
			gfEnteringMapScreen = TRUE;
			gfEnteringMapScreenToEnterPreBattleInterface = TRUE;
			gfUsePersistantPBI = TRUE;
			return;
		}
#endif

		// ATE: Added check for fPersistantPBI = TRUE if pBattleGroup == NULL
		// Searched code and saw that this condition only happens for creatures
			// fixing a bug
		//if( GetCurrentScreen() == GAME_SCREEN && pBattleGroup )
		if( GetCurrentScreen() == GAME_SCREEN && ( pBattleGroup || fPersistantPBI ) )
		{
			(void)SetPreBattleGroup(pBattleGroup);
			gfEnteringMapScreen = TRUE;
			gfEnteringMapScreenToEnterPreBattleInterface = TRUE;
			gfUsePersistantPBI = TRUE;
			return;
		}

		if( gfTacticalTraversal &&
			(pBattleGroup == ResolveTacticalTraversalGroup() ||
				gbWorldSectorZ > 0) )
		{
			return;
		}

		// reset the help text for mouse regions
		SetRegionFastHelpText( &gCharInfoHandRegion, L"" );
		SetRegionFastHelpText( &gCharInfoFaceRegion, L"" );
		SetRegionFastHelpText( &gMapStatusBarsRegion, L"" );

		gfDisplayPotentialRetreatPaths = FALSE;

	}

	(void)SetPreBattleGroup(pBattleGroup);
	pBattleGroup = ResolvePreBattleGroup();

	//calc sector values
	if( pBattleGroup )
	{
		gubPBSectorX = pBattleGroup->ubSectorX;
		gubPBSectorY = pBattleGroup->ubSectorY;
		gubPBSectorZ = pBattleGroup->ubSectorZ;

		fMapPanelDirty = TRUE;
	}
	else if( gfPersistantPBI )
	{
		gubPBSectorX = (UINT8)SECTORX( gubSectorIDOfCreatureAttack );
		gubPBSectorY = (UINT8)SECTORY( gubSectorIDOfCreatureAttack );
		gubPBSectorZ = 0;
	}

	if( !gfPersistantPBI )
	{
		//calculate the non-persistant situation
		gfBlinkHeader = TRUE;

		if( HostileCiviliansPresent() )
		{
			//There are hostile civilians, so no autoresolve allowed.
			SetExplicitEnemyEncounterCode( HOSTILE_CIVILIANS_CODE );
		}
		else if ( GetEnemyEncounterCode() != BLOODCAT_ATTACK_CODE && HostileBloodcatsPresent() )
		{
			//There are bloodcats in the sector, so no autoresolve allowed
			SetExplicitEnemyEncounterCode( HOSTILE_BLOODCATS_CODE );
		}
		else if( gbWorldSectorZ > 0 )
		{
			UNDERGROUND_SECTORINFO *pUnderGroundSector = FindUnderGroundSector( gWorldSectorX, gWorldSectorY, gbWorldSectorZ );
			Assert( pUnderGroundSector );

			//We are underground, so no autoresolve allowed
			if( pUnderGroundSector && pUnderGroundSector->ubCreaturesInBattle )
			{
				SetExplicitEnemyEncounterCode( FIGHTING_CREATURES_CODE );
			}
			else if( pUnderGroundSector && ( pUnderGroundSector->ubAdminsInBattle || pUnderGroundSector->ubTroopsInBattle || pUnderGroundSector->ubElitesInBattle || pUnderGroundSector->ubTanksInBattle || pUnderGroundSector->ubJeepsInBattle ) )
			{
				SetExplicitEnemyEncounterCode( ENTERING_ENEMY_SECTOR_CODE );
			}
		}
		else if ( pBattleGroup && pBattleGroup->usGroupTeam != OUR_TEAM && NumNonPlayerTeamMembersInSector( pBattleGroup->ubSectorX, pBattleGroup->ubSectorY, MILITIA_TEAM ) > 0 )
		{
			SetEnemyEncounterCode( pBattleGroup->usGroupTeam == ENEMY_TEAM && pBattleGroup->pEnemyGroup->ubIntention == TRANSPORT ? TRANSPORT_INTERCEPT_CODE : ENEMY_ENCOUNTER_CODE );
		}
		else if( GetEnemyEncounterCode() == ENTERING_ENEMY_SECTOR_CODE ||
			GetEnemyEncounterCode() == ENEMY_ENCOUNTER_CODE ||
			GetEnemyEncounterCode() == ENEMY_AMBUSH_CODE ||
			GetEnemyEncounterCode() == ENEMY_INVASION_CODE ||
			GetEnemyEncounterCode() == BLOODCAT_AMBUSH_CODE ||
			GetEnemyEncounterCode() == ENTERING_BLOODCAT_LAIR_CODE ||
			GetEnemyEncounterCode() == CREATURE_ATTACK_CODE ||
			GetEnemyEncounterCode() == ENEMY_AMBUSH_DEPLOYMENT_CODE ||
			GetEnemyEncounterCode() == ENEMY_INVASION_AIRDROP_CODE ||
			GetEnemyEncounterCode() == CONCEALINSERTION_CODE ||
			GetEnemyEncounterCode() == BLOODCAT_ATTACK_CODE ||
			GetEnemyEncounterCode() == ZOMBIE_ATTACK_CODE ||
			GetEnemyEncounterCode() == BANDIT_ATTACK_CODE ||
			GetEnemyEncounterCode() == TRANSPORT_INTERCEPT_CODE )
		{
			//use same code
			SetExplicitEnemyEncounterCode( GetEnemyEncounterCode() );
		}
		else
		{
			#ifdef JA2BETAVERSION
				DoScreenIndependantMessageBox( L"Can't determine valid reason for battle indicator.	Please try to provide information as to when and why this indicator first appeared and send whatever files that may help.", MSG_BOX_FLAG_OK, NULL );
			#endif
			gfBlitBattleSectorLocator = FALSE;
			return;
		}
	}

	// silversurfer: moved this up here because this check needs to be done before we draw anything on the map screen - otherwise CTD.
	// Also the necessary variables have to be set.
	//If we are currently in tactical, then set the flag to automatically bring up the mapscreen.
	if( GetCurrentScreen() == GAME_SCREEN )
	{
		gfEnteringMapScreen = TRUE;
		gfEnteringMapScreenToEnterPreBattleInterface = TRUE;
		return;
	}

	fMapScreenBottomDirty = TRUE;
	ChangeSelectedMapSector( gubPBSectorX, gubPBSectorY, gubPBSectorZ );

	if( !fShowTeamFlag )
	{
		ToggleShowTeamsMode();
	}

	//Create the panel
	VObjectDesc.fCreateFlags = VOBJECT_CREATE_FROMFILE;

	// anv: prebattle interface per vertical resolution
	if (isWidescreenUI())
	{
		GetMLGFilename(VObjectDesc.ImageFile, MLG_PREBATTLEPANEL_1280x720);
		iPrebattleInterfaceHeight = 600;
		xOffset = xResOffset + 15;
		yOffset = 0;
		blanketStartX = 0;
		blanketStartY = 0;
	}
	else if (iResolution >= _640x480 && iResolution < _800x600)
	{
		GetMLGFilename(VObjectDesc.ImageFile, MLG_PREBATTLEPANEL);
		iPrebattleInterfaceHeight = 360;
		xOffset = xResOffset;
		yOffset = yResOffset;
		blanketStartX = yOffset;
		blanketStartY = yOffset;
	}
	else if (iResolution < _1024x768)
	{
		GetMLGFilename(VObjectDesc.ImageFile, MLG_PREBATTLEPANEL_800x600);
		iPrebattleInterfaceHeight = 478;
		xOffset = xResOffset;
		yOffset = yResOffset;
		blanketStartX = yOffset;
		blanketStartY = yOffset;
	}
	else
	{
		GetMLGFilename(VObjectDesc.ImageFile, MLG_PREBATTLEPANEL_1024x768);
		iPrebattleInterfaceHeight = 647;
		xOffset = xResOffset;
		yOffset = yResOffset;
		blanketStartX = yOffset;
		blanketStartY = yOffset;
	}
	ubAllowedListHeight = iPrebattleInterfaceHeight - TOP_Y - BOTTOM_HEIGHT;

	if( !AddVideoObject( &VObjectDesc, &uiInterfaceImages ) )
		AssertMsg( 0, "Failed to load interface\\PreBattlePanel.sti" );

	//Define the blanket region to cover all of the other regions used underneath the panel.
	MSYS_DefineRegion( &PBInterfaceBlanket, blanketStartX, blanketStartY, PREBATTLE_INTERFACE_WIDTH + xOffset, iPrebattleInterfaceHeight + yOffset, MSYS_PRIORITY_HIGHEST, 0, 0, 0 );

	//Create the 3 buttons
	iPBButtonImage[0] = LoadButtonImage( "INTERFACE\\PreBattleButton.sti", -1, 0, -1, 1, -1 );
	if( iPBButtonImage[ 0 ] == -1 )
		AssertMsg( 0, "Failed to load interface\\PreBattleButton.sti" );
	iPBButtonImage[1] = UseLoadedButtonImage( iPBButtonImage[ 0 ], -1, 0, -1, 1, -1 );
	iPBButtonImage[2] = UseLoadedButtonImage( iPBButtonImage[ 0 ], -1, 0, -1, 1, -1 );
	iPBButton[0] = QuickCreateButton( iPBButtonImage[0], 27 + xOffset, 54 + yOffset, BUTTON_NO_TOGGLE, MSYS_PRIORITY_HIGHEST, DEFAULT_MOVE_CALLBACK, AutoResolveBattleCallback );
	iPBButton[1] = QuickCreateButton( iPBButtonImage[1], 98 + xOffset, 54 + yOffset, BUTTON_NO_TOGGLE, MSYS_PRIORITY_HIGHEST, DEFAULT_MOVE_CALLBACK, GoToSectorCallback );
	iPBButton[2] = QuickCreateButton( iPBButtonImage[2], 169 + xOffset, 54 + yOffset, BUTTON_NO_TOGGLE, MSYS_PRIORITY_HIGHEST, DEFAULT_MOVE_CALLBACK, RetreatMercsCallback );

	SpecifyGeneralButtonTextAttributes( iPBButton[0], gpStrategicString[ STR_PB_AUTORESOLVE_BTN ], BLOCKFONT, FONT_BEIGE, 141 );
	SpecifyGeneralButtonTextAttributes( iPBButton[1], gpStrategicString[ STR_PB_GOTOSECTOR_BTN ], BLOCKFONT, FONT_BEIGE, 141 );
	SpecifyGeneralButtonTextAttributes( iPBButton[2], gpStrategicString[ STR_PB_RETREATMERCS_BTN ], BLOCKFONT, FONT_BEIGE, 141 );
	SpecifyButtonHilitedTextColors( iPBButton[0], FONT_WHITE, FONT_NEARBLACK );
	SpecifyButtonHilitedTextColors( iPBButton[1], FONT_WHITE, FONT_NEARBLACK );
	SpecifyButtonHilitedTextColors( iPBButton[2], FONT_WHITE, FONT_NEARBLACK );
	SpecifyButtonTextOffsets( iPBButton[0], 8, 7, TRUE );
	SpecifyButtonTextOffsets( iPBButton[1], 8, 7, TRUE );
	SpecifyButtonTextOffsets( iPBButton[2], 8, 7, TRUE );
	SpecifyButtonTextWrappedWidth( iPBButton[0], 51 );
	SpecifyButtonTextWrappedWidth( iPBButton[1], 51 );
	SpecifyButtonTextWrappedWidth( iPBButton[2], 51 );
	SpecifyButtonTextJustification( iPBButton[0], BUTTON_TEXT_CENTER );
	SpecifyButtonTextJustification( iPBButton[1], BUTTON_TEXT_CENTER );
	SpecifyButtonTextJustification( iPBButton[2], BUTTON_TEXT_CENTER );
	AllowDisabledButtonFastHelp( iPBButton[0], TRUE );
	AllowDisabledButtonFastHelp( iPBButton[1], TRUE );
	AllowDisabledButtonFastHelp( iPBButton[2], TRUE );

	gusRetreatButtonLeft		= ButtonList[ iPBButton[2] ]->Area.RegionTopLeftX;
	gusRetreatButtonTop			= ButtonList[ iPBButton[2] ]->Area.RegionTopLeftY;
	gusRetreatButtonRight		= ButtonList[ iPBButton[2] ]->Area.RegionBottomRightX;
	gusRetreatButtonBottom	= ButtonList[ iPBButton[2] ]->Area.RegionBottomRightY;

	SetButtonCursor(iPBButtonImage[ 0 ], MSYS_NO_CURSOR );
	SetButtonCursor(iPBButtonImage[ 1 ], MSYS_NO_CURSOR );
	SetButtonCursor(iPBButtonImage[ 2 ], MSYS_NO_CURSOR );

	HideButton( iPBButton[0] );
	HideButton( iPBButton[1] );
	HideButton( iPBButton[2] );
	gfPBButtonsHidden = TRUE;

	// ARM: this must now be set before any calls utilizing the GetCurrentBattleSectorXYZ() function
	gfPreBattleInterfaceActive = TRUE;

	PrepareNativePreBattleParticipants(pBattleGroup, fUsePluralVersion, fRetreatAnOption);

	if( gfAutomaticallyStartAutoResolve )
	{
		DisableButton( iPBButton[1] );
		DisableButton( iPBButton[2] );
	}

	gfRenderPBInterface = TRUE;
	giHilitedInvolved = giHilitedUninvolved = -1;
	MSYS_SetCurrentCursor( CURSOR_NORMAL );
	StopTimeCompression();

	// hide all visible boxes
	HideAllBoxes( );
	fShowAssignmentMenu = FALSE;
	fShowContractMenu = FALSE;
	DisableTeamInfoPanels();
	if( ButtonList[ giMapContractButton ] )
	{
		HideButton( giMapContractButton );
	}
	if( ButtonList[ giCharInfoButton[ 0 ] ] )
	{
		HideButton( giCharInfoButton[ 0 ] );
	}
	if( ButtonList[ giCharInfoButton[ 1 ] ] )
	{
		HideButton( giCharInfoButton[ 1 ] );
	}
	HideButton( giMapContractButton );

	RecordNativePreBattleEnemyKnowledge();

	const auto actionPresentation = PrepareNativePreBattleActions(pBattleGroup, fUsePluralVersion, fRetreatAnOption);
	if (!actionPresentation.actions.autoResolve) DisableButton(iPBButton[0]);
	if (!actionPresentation.actions.enterSector) DisableButton(iPBButton[1]);
	if (!actionPresentation.actions.retreat) DisableButton(iPBButton[2]);
	for (unsigned i = 0; i < 3; ++i)
		if (actionPresentation.help[i]) SetButtonFastHelpText(iPBButton[i], actionPresentation.help[i]);
	//Disable the options button when the auto resolve	screen comes up
	EnableDisAbleMapScreenOptionsButton( FALSE );

	CheckForZombieMusic();

#ifdef NEWMUSIC
	GlobalSoundID  = MusicSoundValues[ SECTOR( gubPBSectorX, gubPBSectorY ) ].SoundTacticalTensor[gubPBSectorZ];
	if ( MusicSoundValues[ SECTOR( gubPBSectorX, gubPBSectorY ) ].SoundTacticalTensor[gubPBSectorZ] != -1 )
		SetMusicModeID( MUSIC_TACTICAL_ENEMYPRESENT, MusicSoundValues[ SECTOR( gubPBSectorX, gubPBSectorY ) ].SoundTacticalTensor[gubPBSectorZ] );
	else
#endif
	SetMusicMode( MUSIC_TACTICAL_ENEMYPRESENT );


	DoTransitionFromMapscreenToPreBattleInterface();

	// clean up
	gubSpecialEncounterCodeForEnemyHeli = FALSE;
}

void DoTransitionFromMapscreenToPreBattleInterface()
{
	gfZoomDone = FALSE;

	SGPRect DstRect, PBIRect;
	UINT64 uiStartTime, uiCurrTime;
	INT32 iPercentage, iFactor;
	UINT32 uiTimeRange;
	INT16 sStartLeft, sEndLeft, sStartTop, sEndTop;
	INT32 iLeft, iTop, iWidth;
	BOOLEAN fEnterAutoResolveMode = FALSE;

	if( !gfExtraBuffer )
		return;

	PauseTime( FALSE );

	PBIRect.iLeft = 0 + xOffset;
	PBIRect.iTop = 0 + yOffset;
	PBIRect.iRight = PREBATTLE_INTERFACE_WIDTH + xOffset;
	PBIRect.iBottom = iPrebattleInterfaceHeight + yOffset;
	iWidth = PREBATTLE_INTERFACE_WIDTH;

	uiTimeRange = 1000;
	iPercentage = 0;
	uiStartTime = GetJA2MonotonicMilliseconds();

	GetScreenXYFromMapXY( gubPBSectorX, gubPBSectorY, &sStartLeft, &sStartTop );
	sStartLeft += UI_MAP.GridSize.iX / 2;
	sStartTop += UI_MAP.GridSize.iY / 2;
	sEndLeft = PBIRect.iLeft;
	sEndTop = PBIRect.iTop;

	//save the mapscreen buffer
	BlitBufferToBuffer( FRAME_BUFFER, guiEXTRABUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT );

	if( gfEnterAutoResolveMode )
	{ //If we are intending on immediately entering autoresolve, change the global flag so that it will actually
		//render the interface once.	If gfEnterAutoResolveMode is clear, then RenderPreBattleInterface() won't do
		//anything.
		fEnterAutoResolveMode = TRUE;
		gfEnterAutoResolveMode = FALSE;
	}
	//render the prebattle interface
	RenderPreBattleInterface();

	gfIgnoreAllInput = TRUE;

	if( fEnterAutoResolveMode )
	{ //Change it back
		gfEnterAutoResolveMode = TRUE;
	}

	BlitBufferToBuffer( guiSAVEBUFFER, FRAME_BUFFER, 27 + xOffset, 54 + yOffset, 209, 32 );
	RenderButtons();
	BlitBufferToBuffer( FRAME_BUFFER, guiSAVEBUFFER, 27 + xOffset, 54 + yOffset, 209, 32 );
	gfRenderPBInterface = TRUE;

	//hide the prebattle interface
	BlitBufferToBuffer( guiEXTRABUFFER, FRAME_BUFFER, 0 + xOffset, 0 + yOffset, PREBATTLE_INTERFACE_WIDTH, iPrebattleInterfaceHeight );
	PlayJA2SampleFromFile( "SOUNDS\\Laptop power up (8-11).wav", RATE_11025, HIGHVOLUME, 1, MIDDLEPAN );
	InvalidateScreen();
	RefreshScreen( NULL );

	SGPRect PrevRect;
	PrevRect.iLeft = sStartLeft;
	PrevRect.iRight = sStartLeft + 1;
	PrevRect.iTop = sStartTop;
	PrevRect.iBottom = sStartTop + 1;

	while( iPercentage < 100	)
	{
		uiCurrTime = GetJA2MonotonicMilliseconds();
		iPercentage = (uiCurrTime-uiStartTime) * 100 / uiTimeRange;
		iPercentage = min( iPercentage, 100 );

		//Factor the percentage so that it is modified by a gravity falling acceleration effect.
		iFactor = (iPercentage - 50) * 2;
		if( iPercentage < 50 )
			iPercentage = (UINT32)(iPercentage + iPercentage * iFactor * 0.01 + 0.5);
		else
			iPercentage = (UINT32)(iPercentage + (100 - iPercentage) * iFactor * 0.01 + 0.05);

		DstRect.iLeft = sStartLeft + (sEndLeft - sStartLeft) * iPercentage / 100;
		DstRect.iRight = DstRect.iLeft + max( iWidth * iPercentage / 100, 1 );
		DstRect.iTop = sStartTop + (sEndTop - sStartTop) * iPercentage / 100;
		DstRect.iBottom = DstRect.iTop + max(iPrebattleInterfaceHeight * iPercentage / 100, 1);

		BltStretchVideoSurface( FRAME_BUFFER, guiSAVEBUFFER, 0, 0, 0, &PBIRect, &DstRect );

		InvalidateScreen();
		RefreshScreen( NULL );

		//Restore the previous rect -- but NOT on the final (full-size) frame. There is no
		//next frame to clean up for, and restoring here erases part of the completed
		//interface in FRAME_BUFFER, which the full-screen save below then copies into
		//guiSAVEBUFFER -> a corrupt frame flashes during the handoff to the static interface.
		if ( iPercentage < 100 )
		{
			BlitBufferToBuffer(guiEXTRABUFFER, FRAME_BUFFER, (UINT16)PrevRect.iLeft, (UINT16)PrevRect.iTop,
				(UINT16)(PrevRect.iRight - PrevRect.iLeft), (UINT16)(PrevRect.iBottom - PrevRect.iTop));
		}

		PrevRect.iLeft = DstRect.iLeft;
		PrevRect.iRight = DstRect.iRight;
		PrevRect.iTop = DstRect.iTop;
		PrevRect.iBottom = DstRect.iBottom;
	}
	BlitBufferToBuffer( FRAME_BUFFER, guiSAVEBUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT );

	gfZoomDone = TRUE;
}

void ScrollPreBattleInterface( BOOLEAN fUp )
{
	if ( ubDesiredListHeight <= ubAllowedListHeight )
		return;

	if ( fUp )
	{
		bListOffset = max( 0, bListOffset - ubAllowedListHeight );
	}
	else
	{
		bListOffset = min( bListOffset + ubAllowedListHeight, ubDesiredListHeight - ubAllowedListHeight );
	}
	gfRenderPBInterface = TRUE;
}

void KillPreBattleInterface()
{
	if( !gfPreBattleInterfaceActive )
		return;

	fDisableMapInterfaceDueToBattle = FALSE;
	MSYS_RemoveRegion( &PBInterfaceBlanket );

	//The panel
	DeleteVideoObjectFromIndex( uiInterfaceImages );

	//The 3 buttons
	RemoveButton( iPBButton[0] );
	RemoveButton( iPBButton[1] );
	RemoveButton( iPBButton[2] );
	UnloadButtonImage( iPBButtonImage[0] );
	UnloadButtonImage( iPBButtonImage[1] );
	UnloadButtonImage( iPBButtonImage[2] );

	/*
	MSYS_RemoveRegion( &InvolvedRegion );
	if( guiNumUninvolved )
		MSYS_RemoveRegion( &UninvolvedRegion );
	*/

	gfPreBattleInterfaceActive = FALSE;

	//UpdateCharRegionHelpText( );

	// re draw affected regions
	fMapPanelDirty = TRUE;
	fTeamPanelDirty = TRUE;
	fMapScreenBottomDirty = TRUE;
	fCharacterInfoPanelDirty = TRUE;
	gfDisplayPotentialRetreatPaths = FALSE;

	//Enable the options button when the auto resolve	screen comes up
	EnableDisAbleMapScreenOptionsButton( TRUE );

	ColorFillVideoSurfaceArea( guiSAVEBUFFER, 0, 0, PREBATTLE_INTERFACE_WIDTH + xOffset, iPrebattleInterfaceHeight + yOffset, 0 );

	EnableTeamInfoPanels();
	if( ButtonList[ giMapContractButton ] )
	{
		ShowButton( giMapContractButton );
	}
	if( ButtonList[ giCharInfoButton[ 0 ] ] )
	{
		ShowButton( giCharInfoButton[ 0 ] );
	}
	if( ButtonList[ giCharInfoButton[ 1 ] ] )
	{
		ShowButton( giCharInfoButton[ 1 ] );
	}
	gfPersistantPBI = FALSE; // If killing the PBI, it must not be persistant anymore!
}


void RenderPBHeader( INT32 *piX, INT32 *piWidth)
{
	CHAR16 str[100];
	INT32 x, width;
	SetFont( FONT10ARIALBOLD );
	if( gfBlinkHeader )
	{
		if( GetJA2Clock() % 1000 < 667 )
		{
			SetFontForeground( FONT_WHITE );
		}
		else
		{
			SetFontForeground( FONT_LTRED );
		}
	}
	else
	{
		SetFontForeground( FONT_BEIGE );
	}
	SetFontShadow( FONT_NEARBLACK );
	if( !gfPersistantPBI )
	{
		swprintf( str, gzNonPersistantPBIText[8] );
	}
	else switch( GetEnemyEncounterCode() )
	{
		case ENEMY_INVASION_CODE:
			swprintf( str, gpStrategicString[ STR_PB_ENEMYINVASION_HEADER ] );
			break;
		case ENEMY_ENCOUNTER_CODE:
		case TRANSPORT_INTERCEPT_CODE:
			swprintf( str, gpStrategicString[ STR_PB_ENEMYENCOUNTER_HEADER ] );
			break;
		case ENEMY_AMBUSH_CODE:
		case ENEMY_AMBUSH_DEPLOYMENT_CODE:
			swprintf( str, gpStrategicString[ STR_PB_ENEMYAMBUSH_HEADER ] );
			gfBlinkHeader = TRUE;
			break;
		case ENTERING_ENEMY_SECTOR_CODE:
			swprintf( str, gpStrategicString[ STR_PB_ENTERINGENEMYSECTOR_HEADER ] );
			break;
		case CREATURE_ATTACK_CODE:
			swprintf( str, gpStrategicString[ STR_PB_CREATUREATTACK_HEADER ] );
			gfBlinkHeader = TRUE;
			break;
		case BLOODCAT_AMBUSH_CODE:
			swprintf( str, gpStrategicString[ STR_PB_BLOODCATAMBUSH_HEADER ] );
			gfBlinkHeader = TRUE;
			break;
		case ENTERING_BLOODCAT_LAIR_CODE:
			swprintf( str, gpStrategicString[ STR_PB_ENTERINGBLOODCATLAIR_HEADER ] );
			break;
		case ENEMY_INVASION_AIRDROP_CODE:
			swprintf( str, gpStrategicString[STR_PB_ENEMYINVASION_AIRDROP_HEADER] );
			break;
		case CONCEALINSERTION_CODE:
			swprintf( str, gpStrategicString[STR_PB_ENEMYENCOUNTER_HEADER] );
			break;
		case BLOODCAT_ATTACK_CODE:
			swprintf( str, gpStrategicString[STR_PB_BLOODCATRAID_HEADER] );
			gfBlinkHeader = TRUE;
			break;
		case ZOMBIE_ATTACK_CODE:
			swprintf( str, gpStrategicString[STR_PB_ZOMBIERAID_HEADER] );
			gfBlinkHeader = TRUE;
			break;
		case BANDIT_ATTACK_CODE:
			swprintf( str, gpStrategicString[STR_PB_BANDITRAID_HEADER] );
			gfBlinkHeader = TRUE;
			break;
	}
	width = StringPixLength( str, FONT10ARIALBOLD );
	x = 130 - width / 2;
	mprintf( x + xOffset, 4 + yOffset, str );
	InvalidateRegion( 0, 0, 231 + xOffset, 12 + yOffset );
	*piX = x;
	*piWidth = width;
}

void RenderPreBattleInterface()
{
	GROUP *pGroup;
	HVOBJECT hVObject;
	INT32 i, x, y, line, width;
	CHAR16 str[100];
	CHAR16 pSectorName[ 128 ];
	UINT8 ubHPPercent, ubBPPercent;
	BOOLEAN fMouseInRetreatButtonArea;
	UINT8 ubJunk;
	SGPRect ClipRect;
	UINT16 ubDesiredParticipantsListHeight = 0;
	UINT16 ubDesiredUninvolvedListHeight = 0;
	UINT16 ubUninvolvedStartY = 0;

	//PLAYERGROUP *pPlayer;

	// Make the background black!
	//ColorFillVideoSurfaceArea( guiSAVEBUFFER, 0, 0, 261 + xOffset, SCREEN_HEIGHT - 120, 0 );

	//This code determines if the cursor is inside the rectangle consisting of the
	//retreat button.	If it is inside, then we set up the variables so that the retreat
	//arrows get drawn in the mapscreen.
	if( ButtonList[ iPBButton[ 2 ] ]->uiFlags & BUTTON_ENABLED )
	{
		if( gusMouseXPos < gusRetreatButtonLeft || gusMouseXPos > gusRetreatButtonRight ||
				gusMouseYPos < gusRetreatButtonTop || gusMouseYPos > gusRetreatButtonBottom )
			fMouseInRetreatButtonArea = FALSE;
 		else
			fMouseInRetreatButtonArea = TRUE;
		if( fMouseInRetreatButtonArea != gfDisplayPotentialRetreatPaths )
		{
			gfDisplayPotentialRetreatPaths = fMouseInRetreatButtonArea;
			fMapPanelDirty = TRUE;
		}
	}

	if( gfRenderPBInterface )
	{
		// set font destinanation buffer to the save buffer
		SetFontDestBuffer( guiSAVEBUFFER , 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE );

		if( gfPBButtonsHidden )
		{
			ShowButton( iPBButton[0] );
			ShowButton( iPBButton[1] );
			ShowButton( iPBButton[2] );
			gfPBButtonsHidden = FALSE;
		}
		else
		{
			MarkAButtonDirty( iPBButton[ 0 ] );
			MarkAButtonDirty( iPBButton[ 1 ] );
			MarkAButtonDirty( iPBButton[ 2 ] );
		}

		gfRenderPBInterface = FALSE;
		GetVideoObject( &hVObject, uiInterfaceImages );
		//main panel
		BltVideoObject( guiSAVEBUFFER, hVObject, MAINPANEL, xOffset, yOffset, VO_BLT_SRCTRANSPARENCY, NULL );
		//main title

		RenderPBHeader( &x, &width );
		//now draw the title bars up to the text.
		for( i = x - 12; i > 20; i -= 10 )
		{
			BltVideoObject( guiSAVEBUFFER, hVObject, TITLE_BAR_PIECE, i + xOffset, 6 + yOffset, VO_BLT_SRCTRANSPARENCY, NULL );
		}
		for( i = x + width + 2; i < 231; i += 10 )
		{
			BltVideoObject( guiSAVEBUFFER, hVObject, TITLE_BAR_PIECE, i + xOffset, 6 + yOffset, VO_BLT_SRCTRANSPARENCY, NULL );
		}

		// header
		SetFont( BLOCKFONT );
		SetFontForeground( FONT_BEIGE );
		swprintf( str, gpStrategicString[ STR_PB_LOCATION ] );
		width = StringPixLength( str, BLOCKFONT );
		if( width > 64 )
		{
			SetFont( BLOCKFONTNARROW );
			width = StringPixLength( str, BLOCKFONTNARROW );
		}
		mprintf( 65 - width + xOffset , 17 + yOffset, str );

		SetFont( BLOCKFONT );
		if( GetEnemyEncounterCode() == CREATURE_ATTACK_CODE )
		{
			swprintf( str, gpStrategicString[STR_PB_CREATURES ] );
		}
		else if( GetEnemyEncounterCode() == BLOODCAT_AMBUSH_CODE || 
			GetEnemyEncounterCode() == ENTERING_BLOODCAT_LAIR_CODE || 
			GetEnemyEncounterCode() == BLOODCAT_ATTACK_CODE )
		{
			swprintf( str, gpStrategicString[ STR_PB_BLOODCATS ] );
		}
		else if ( GetEnemyEncounterCode() == ZOMBIE_ATTACK_CODE )
		{
			swprintf( str, gpStrategicString[STR_PB_ZOMBIES] );
		}
		else if ( GetEnemyEncounterCode() == BANDIT_ATTACK_CODE )
		{
			swprintf( str, gpStrategicString[STR_PB_BANDITS] );
		}
		else
		{
			swprintf( str, gpStrategicString[ STR_PB_ENEMIES ] );
		}
		
		width = StringPixLength( str, BLOCKFONT );
		if( width > 52 )
		{
			SetFont( BLOCKFONTNARROW );
			width = StringPixLength( str, BLOCKFONTNARROW );
		}
		mprintf( 54 + xOffset - width , 38 + yOffset, str );

		SetFont( BLOCKFONT );
		swprintf( str, gpStrategicString[ STR_PB_MERCS ] );
		width = StringPixLength( str, BLOCKFONT );
		if( width > 52 )
		{
			SetFont( BLOCKFONTNARROW );
			width = StringPixLength( str, BLOCKFONTNARROW );
		}
		mprintf( 139 + xOffset - width , 38 + yOffset, str );

		SetFont( BLOCKFONT );
		swprintf( str, gpStrategicString[ STR_PB_MILITIA ] );
		width = StringPixLength( str, BLOCKFONT );
		if( width > 52 )
		{
			SetFont( BLOCKFONTNARROW );
			width = StringPixLength( str, BLOCKFONTNARROW );
		}
		mprintf( 224 + xOffset - width , 38 + yOffset, str );

		ubDesiredParticipantsListHeight = guiNumInvolved * ROW_HEIGHT;
		ubDesiredUninvolvedListHeight = UNINVOLVED_RELEVANT_HEIGHT + max(guiNumUninvolved, 1) * ROW_HEIGHT;

		ubDesiredListHeight = ubDesiredParticipantsListHeight + ubDesiredUninvolvedListHeight;

		if (ubDesiredListHeight >= ubAllowedListHeight)
		{
			ubUninvolvedStartY = ubDesiredParticipantsListHeight;
		}
		else
		{
			ubUninvolvedStartY = ubAllowedListHeight - ubDesiredUninvolvedListHeight;
		}

		ClipRect.iLeft = xOffset;
		ClipRect.iTop = yOffset + TOP_Y;
		ClipRect.iRight = xOffset + PREBATTLE_INTERFACE_WIDTH;
		ClipRect.iBottom = yOffset + TOP_Y + ubAllowedListHeight;// + TOP_Y_BUFFER;
		SetClippingRect(&ClipRect);

		// Draw the top columns
		// Draw from the top to uninvolved header
		for ( y = TOP_Y - bListOffset; y < TOP_Y - bListOffset + ubUninvolvedStartY; y += ROW_HEIGHT )
		{
			BltVideoObject(guiSAVEBUFFER, hVObject, TOP_COLUMN, 186 + xOffset, y + yOffset, VO_BLT_CLIP | VO_BLT_SRCTRANSPARENCY, NULL);
		}

		// Draw extra empty participants rows to close off bottom of the content area
		for ( y = TOP_Y - bListOffset + ubUninvolvedStartY + ROW_HEIGHT; y < TOP_Y - bListOffset + ubUninvolvedStartY + ubDesiredUninvolvedListHeight; y += ROW_HEIGHT )
		{
			BltVideoObject(guiSAVEBUFFER, hVObject, BOTTOM_COLUMN, 161 + xOffset, y + yOffset, VO_BLT_CLIP | VO_BLT_SRCTRANSPARENCY, NULL);
		}

		// Draw uninvolved header
		BltVideoObject( guiSAVEBUFFER, hVObject, UNINVOLVED_HEADER, 8 + xOffset, yOffset + TOP_Y + ubUninvolvedStartY - UNINVOLVED_OFFSET_HEIGHT - bListOffset, VO_BLT_CLIP | VO_BLT_SRCTRANSPARENCY, NULL );

		RestoreClipRegionToFullScreen();

		//location
		SetFont( FONT10ARIAL );
		SetFontForeground( FONT_YELLOW );
		SetFontShadow( FONT_NEARBLACK );

		GetSectorIDString( gubPBSectorX, gubPBSectorY, gubPBSectorZ, pSectorName, TRUE );
		mprintf( 70 + xOffset, 17 + yOffset, L"%s %s", gpStrategicString[STR_PB_SECTOR], pSectorName );

		//enemy
		SetFont( FONT14ARIAL );
		if( !NativePreBattleEnemyCountKnown() )
		{
			// don't know how many
			swprintf( str, L"?" );
		}
		else
		{
			// know exactly how many
			i = NumNonPlayerTeamMembersInSector( gubPBSectorX, gubPBSectorY, ENEMY_TEAM );
			swprintf( str, L"%d", i );
		}
		x = 57 + (27 - StringPixLength( str, FONT14ARIAL )) / 2;
		y = 36;
		mprintf( x + xOffset, y + yOffset, str );
		//player
		swprintf( str, L"%d", guiNumInvolved );
		x = 142 + (27 - StringPixLength( str, FONT14ARIAL )) / 2;
		mprintf( x + xOffset, y + yOffset, str );
		//militia
		swprintf( str, L"%d", NumNonPlayerTeamMembersInSector( gubPBSectorX, gubPBSectorY, MILITIA_TEAM ) );
		x = 227 + (27 - StringPixLength( str, FONT14ARIAL )) / 2;
		mprintf( x + xOffset, y + yOffset, str );
		SetFontShadow( FONT_NEARBLACK );

		SetFont( BLOCKFONT2 );
		SetFontForeground( FONT_YELLOW );

		SetFontDestBuffer( guiSAVEBUFFER, xOffset, yOffset + TOP_Y,
			xOffset + PREBATTLE_INTERFACE_WIDTH, yOffset + TOP_Y + ubAllowedListHeight, FALSE );

		//print out the participants of the battle.
		// |	NAME	| ASSIGN |	COND	|	HP	|	BP	|
		line = 0;
		y = TOP_Y + TOP_Y_TEXT_BUFFER - bListOffset;
		for( SoldierID id = gTacticalStatus.Team[OUR_TEAM].bFirstID; id <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++id)
		{
			TacticalActor *pSoldier = GetJa2SoldierRepository().resolve(id);
			if( pSoldier->roster().active() && pSoldier->vitals().health() && !(pSoldier->status().flags() & SOLDIER_VEHICLE) )
			{
				if( PlayerMercInvolvedInThisCombat( pSoldier ) )
				{
					//NAME
					wcscpy( str, pSoldier->identity().name() );
					x = 17 + (52 - StringPixLength(str, BLOCKFONT2)) / 2;
					mprintf( x + xOffset, y + yOffset, str );
					//ASSIGN
					GetMapscreenMercAssignmentString( pSoldier, str );
					x = 72 + (54 - StringPixLength(str, BLOCKFONT2)) / 2;
					mprintf( x + xOffset, y + yOffset, str );
					//COND
					GetSoldierConditionInfo( pSoldier, str, &ubHPPercent, &ubBPPercent );
					x = 129 + (58 - StringPixLength(str, BLOCKFONT2)) / 2;
					mprintf( x + xOffset, y + yOffset, str );
					//HP
					swprintf( str, L"%d%%", ubHPPercent );
					x = 189 + (25 - StringPixLength(str, BLOCKFONT2)) / 2;
					wcscat( str, sSpecialCharacters[0] );
					mprintf( x + xOffset, y + yOffset, str );
					//BP
					swprintf( str, L"%d%%", ubBPPercent );
					x = 217 + (25-StringPixLength( str, BLOCKFONT2)) / 2;
					wcscat( str, sSpecialCharacters[0] );
					mprintf( x + xOffset, y + yOffset, str );
					y += ROW_HEIGHT;
				}
			}
		}

		//print out the uninvolved members of the battle
		// |	NAME	| ASSIGN |	LOC	|	DEST	|	DEP	|
		if( !guiNumUninvolved )
		{
			wcscpy( str, gpStrategicString[ STR_PB_NONE ] );
			x = 17 + (52 - StringPixLength( str, BLOCKFONT2)) / 2;
			mprintf( x + xOffset, yOffset + TOP_Y + TOP_Y_TEXT_BUFFER + ubUninvolvedStartY + UNINVOLVED_RELEVANT_HEIGHT - bListOffset, str );
		}
		else
		{			
			pGroup = gpGroupList;
			y = TOP_Y + TOP_Y_TEXT_BUFFER + ubUninvolvedStartY + UNINVOLVED_RELEVANT_HEIGHT - bListOffset;
			for( SoldierID id = gTacticalStatus.Team[OUR_TEAM].bFirstID; id <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++id )
			{
				TacticalActor *pSoldier = GetJa2SoldierRepository().resolve(id);
				if( pSoldier->roster().active() && pSoldier->vitals().health() && !(pSoldier->status().flags() & SOLDIER_VEHICLE) )
				{
					if( !PlayerMercInvolvedInThisCombat(pSoldier) )
					{
						//NAME
						wcscpy( str, pSoldier->identity().name() );
						x = 17 + (52 - StringPixLength(str, BLOCKFONT2)) / 2;
						mprintf( x + xOffset, y + yOffset, str );
						//ASSIGN
						GetMapscreenMercAssignmentString( pSoldier, str );
						x = 72 + (54 - StringPixLength(str, BLOCKFONT2)) / 2;
						mprintf( x + xOffset, y + yOffset, str );
						//LOC
						GetMapscreenMercLocationString( pSoldier, str );
						x = 128 + (33 - StringPixLength(str, BLOCKFONT2)) / 2;
						mprintf( x + xOffset, y + yOffset, str );
						//DEST
						GetMapscreenMercDestinationString( pSoldier, str );
						if (wcslen(str) > 0)
						{
							x = 164 + (41 - StringPixLength(str, BLOCKFONT2)) / 2;
							mprintf( x + xOffset, y + yOffset, str );
						}
						//DEP
						GetMapscreenMercDepartureString( pSoldier, str, &ubJunk );
						x = 208 + (34 - StringPixLength(str, BLOCKFONT2)) / 2;
						mprintf(x + xOffset, y + yOffset, str);

						y += ROW_HEIGHT;
					}
				}
			}
		}

		// mark any and ALL pop up boxes as altered
		MarkAllBoxesAsAltered( );

		RestoreExternBackgroundRect( 0 + xOffset, 0 + yOffset, PREBATTLE_INTERFACE_WIDTH, iPrebattleInterfaceHeight );

		// restore font destinanation buffer to the frame buffer
		SetFontDestBuffer( FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE );
	}
	else if( gfBlinkHeader )
	{
		RenderPBHeader( &x, &width ); //the text is important enough to blink.
	}

	InvalidateRegion( 0, 0, PREBATTLE_INTERFACE_WIDTH, iPrebattleInterfaceHeight );
	if( gfEnterAutoResolveMode )
	{
		gfEnterAutoResolveMode = FALSE;
		EnterAutoResolveMode( gubPBSectorX, gubPBSectorY );
		//return;
	}

	gfIgnoreAllInput = FALSE;
}

void AutoResolveBattleCallback( GUI_BUTTON *btn, INT32 reason )
{
	if( !gfIgnoreAllInput )
	{
		if( reason & MSYS_CALLBACK_REASON_LBUTTON_UP )
		{
			#ifdef JA2TESTVERSION
				if( _KeyDown( ALT ) )
			#else
				if( _KeyDown( ALT ) && CHEATER_CHEAT_LEVEL() )
			#endif
				{
					if( !gfPersistantPBI )
					{
						return;
					}
					PlayJA2Sample( EXPLOSION_1, RATE_11025, HIGHVOLUME, 1, MIDDLEPAN );
					gStrategicStatus.usPlayerKills += NumNonPlayerTeamMembersInSector( gubPBSectorX, gubPBSectorY, ENEMY_TEAM );
					EliminateAllEnemies( gubPBSectorX, gubPBSectorY );
					SetMusicMode( MUSIC_TACTICAL_VICTORY );
					btn->uiFlags &= ~BUTTON_CLICKED_ON;
					DrawButton( btn->IDNum );
					InvalidateRegion( btn->Area.RegionTopLeftX, btn->Area.RegionTopLeftY, btn->Area.RegionBottomRightX, btn->Area.RegionBottomRightY );
					ExecuteBaseDirtyRectQueue();
					EndFrameBufferRender( );
					RefreshScreen( NULL );
					KillPreBattleInterface();
					StopTimeCompression();
					SetMusicMode( MUSIC_TACTICAL_NOTHING );

					// Flugente: in any case, reset creature attack variables
					ResetCreatureAttackVariables();

					return;
				}
			gfEnterAutoResolveMode = TRUE;
		}
	}
}

void GoToSectorCallback( GUI_BUTTON *btn, INT32 reason )
{
	if( !gfIgnoreAllInput )
	{
		if( reason & MSYS_CALLBACK_REASON_LBUTTON_UP )
		{
#ifdef JA2TESTVERSION
			if( _KeyDown( ALT ) )
#else
			if( _KeyDown( ALT ) && CHEATER_CHEAT_LEVEL() )
#endif
			{
				if( !gfPersistantPBI )
				{
					return;
				}

				PlayJA2Sample( EXPLOSION_1, RATE_11025, HIGHVOLUME, 1, MIDDLEPAN );
				gStrategicStatus.usPlayerKills += NumNonPlayerTeamMembersInSector( gubPBSectorX, gubPBSectorY, ENEMY_TEAM );
				EliminateAllEnemies( gubPBSectorX, gubPBSectorY );
				SetMusicMode( MUSIC_TACTICAL_VICTORY );
				btn->uiFlags &= ~BUTTON_CLICKED_ON;
				DrawButton( btn->IDNum );
				InvalidateRegion( btn->Area.RegionTopLeftX, btn->Area.RegionTopLeftY, btn->Area.RegionBottomRightX, btn->Area.RegionBottomRightY );
				ExecuteBaseDirtyRectQueue();
				EndFrameBufferRender( );
				RefreshScreen( NULL );
				KillPreBattleInterface();
				StopTimeCompression();
				SetMusicMode( MUSIC_TACTICAL_NOTHING );

				// Flugente: in any case, reset creature attack variables
				ResetCreatureAttackVariables();

				return;
			}

			GROUP* battleGroup = ResolvePreBattleGroup();
			if ( NativePreBattleUsesTacticalPlacement(battleGroup) )
			{
				gfEnterTacticalPlacementGUI = TRUE;
			}

			btn->uiFlags &= ~BUTTON_CLICKED_ON;
			DrawButton( btn->IDNum );
			InvalidateRegion( btn->Area.RegionTopLeftX, btn->Area.RegionTopLeftY, btn->Area.RegionBottomRightX, btn->Area.RegionBottomRightY );
			ExecuteBaseDirtyRectQueue();
			EndFrameBufferRender( );
			RefreshScreen( NULL );
			if( gubPBSectorX == gWorldSectorX && gubPBSectorY == gWorldSectorY && !gbWorldSectorZ )
			{
				gfGotoSectorTransition = TRUE;
			}

			// first time going to the sector?
			if( gfPersistantPBI )
			{
				// put everyone on duty, and remove mercs from vehicles, too
				PutNonSquadMercsInBattleSectorOnSquads( TRUE );

				// we nuke the groups existing route & destination in advance
				ClearMovementForAllInvolvedPlayerGroups( );
			}
			else
			{ //Clear the battlegroup identity.
				ResetPreBattleGroup();
			}

			// Must come after anything that needs the battle-group identity.
			SetCurrentWorldSector( gubPBSectorX, gubPBSectorY, gubPBSectorZ );

			KillPreBattleInterface();
			SetTacticalInterfaceFlags( 0 );
		}
	}
}

void RetreatMercsCallback( GUI_BUTTON *btn, INT32 reason )
{
	if( !gfIgnoreAllInput )
	{
		if( reason & MSYS_CALLBACK_REASON_LBUTTON_UP )
		{
			if ( ApplyNativePreBattleRetreatGameplay() )
			{
				//Mercs retreat, but enemies still need to fight the militia
				gfEnterAutoResolveMode = TRUE;
				return;
			}

			btn->uiFlags &= ~BUTTON_CLICKED_ON;
			DrawButton( btn->IDNum );
			InvalidateRegion( btn->Area.RegionTopLeftX, btn->Area.RegionTopLeftY, btn->Area.RegionBottomRightX, btn->Area.RegionBottomRightY );
			ExecuteBaseDirtyRectQueue();
			EndFrameBufferRender( );
			RefreshScreen( NULL );
			KillPreBattleInterface();
			StopTimeCompression();
			ResetPreBattleGroup();
			gfBlitBattleSectorLocator = FALSE;

			SetMusicMode( MUSIC_TACTICAL_NOTHING );
		}
	}
}

enum
{
	COND_EXCELLENT,
	COND_GOOD,
	COND_FAIR,
	COND_WOUNDED,
	COND_FATIGUED,
	COND_BLEEDING,
	COND_UNCONCIOUS,
	COND_DYING,
	COND_DEAD
};

std::uint8_t NativeSoldierConditionIndex( TacticalActor& soldier )
{
	TacticalActor *pSoldier = &soldier;
	//Go from the worst condition to the best.
	if( !pSoldier->vitals().health() )
	{ //0 life
		return COND_DEAD;
	}
	else if( pSoldier->vitals().health() < OKLIFE && pSoldier->vitals().bleeding() )
	{ //life less than OKLIFE and bleeding
		return COND_DYING;
	}
	else if( pSoldier->vitals().breath() < OKBREATH && pSoldier->collapseState().tactical() )
	{ //breath less than OKBREATH
		return COND_UNCONCIOUS;
	}
	else if( pSoldier->vitals().bleeding() > MIN_BLEEDING_THRESHOLD)
	{ //bleeding
		return COND_BLEEDING;
	}
	else if( pSoldier->vitals().health()*100 < pSoldier->vitals().maximumHealth()*50 )
	{ //less than 50% life
		return COND_WOUNDED;
	}
	else if( pSoldier->vitals().breath() < 50 )
	{ //breath less than half
		return COND_FATIGUED;
	}
	else if( pSoldier->vitals().health()*100 < pSoldier->vitals().maximumHealth()*67 )
	{ //less than 67% life
		return COND_FAIR;
	}
	else if( pSoldier->vitals().health()*100 < pSoldier->vitals().maximumHealth()*86 )
	{ //less than 86% life
		return COND_GOOD;
	}
	else
	{ //86%+ life
		return COND_EXCELLENT;
	}
}

void GetSoldierConditionInfo( TacticalActor *pSoldier, CHAR16 *szCondition, UINT8 *pubHPPercent, UINT8 *pubBPPercent )
{
	Assert( pSoldier );
	*pubHPPercent = (UINT8)(pSoldier->vitals().health() * 100 / pSoldier->vitals().maximumHealth());
	*pubBPPercent = pSoldier->vitals().breath();
	sgp_swprintf( szCondition, 64,pConditionStrings[ NativeSoldierConditionIndex( *pSoldier ) ] );
}

/*
void InvolvedMoveCallback( MOUSE_REGION *reg, INT32 reason )
{
	gfRenderPBInterface = TRUE;
	if( reason & MSYS_CALLBACK_REASON_LOST_MOUSE )
	{
		giHilitedInvolved = giHilitedUninvolved = -1;
		return;
	}
	giHilitedInvolved = reg->RelativeYPos / 10;
	giHilitedUninvolved = -1;
}

void InvolvedClickCallback( MOUSE_REGION *reg, INT32 reason )
{
	if( reason & MSYS_CALLBACK_REASON_LBUTTON_DWN )
	{
		TacticalActor *pSoldier;
		INT16 y;
		pSoldier = InvolvedSoldier( giHilitedInvolved );
		if( !pSoldier )
			return;
		y = (INT16)(reg->RegionTopLeftY + giHilitedUninvolved * ROW_HEIGHT + 5);
		if( y + 102 >= 360 )
			y -= 102;
		if( gusMouseXPos >= 76 && gusMouseXPos <= 129 )
			ActivateSoldierPopup( pSoldier, ASSIGNMENT_POPUP, 102, y );
		gfRenderPBInterface = TRUE;
	}
}

void UninvolvedMoveCallback( MOUSE_REGION *reg, INT32 reason )
{
	gfRenderPBInterface = TRUE;
	if( reason & MSYS_CALLBACK_REASON_LOST_MOUSE )
	{
		giHilitedInvolved = giHilitedUninvolved = -1;
		return;
	}
	giHilitedUninvolved = reg->RelativeYPos / 10;
	giHilitedInvolved = -1;
}

void UninvolvedClickCallback( MOUSE_REGION *reg, INT32 reason )
{
	if( reason & MSYS_CALLBACK_REASON_LBUTTON_DWN )
	{
		TacticalActor *pSoldier;
		INT16 y;
		pSoldier = UninvolvedSoldier( giHilitedUninvolved );
		if( !pSoldier )
			return;
		y = (INT16)(reg->RegionTopLeftY + giHilitedUninvolved * ROW_HEIGHT + 5);
		if( y + 102 >= 360 )
			y -= 102;
		if( gusMouseXPos >= 76 && gusMouseXPos <= 129 )
		{
			ActivateSoldierPopup( pSoldier, ASSIGNMENT_POPUP, 102, y );
		}
		else if( gusMouseXPos >= 169 && gusMouseXPos <= 204 )
		{
			ActivateSoldierPopup( pSoldier, DESTINATION_POPUP, 186, y );
		}
		else if( gusMouseXPos >= 208 && gusMouseXPos <= 236 )
		{
			ActivateSoldierPopup( pSoldier, CONTRACT_POPUP, 172, y );
		}
		gfRenderPBInterface = TRUE;
	}
}

TacticalActor* InvolvedSoldier( INT32 index )
{
	GROUP *pGroup;
	PLAYERGROUP *pPlayer=NULL;
	BOOLEAN fFound = FALSE;
	if( index < 0 || index > 19 )
		return NULL;
	pGroup = gpGroupList;
	while( pGroup && !fFound )
	{
		if ( PlayerGroupInvolvedInThisCombat( pGroup ) )
		{
			pPlayer = pGroup->pPlayerList;
			while( pPlayer )
			{
				index--;
				if( index <= 0 )
				{
					fFound = TRUE;
					break;
				}
				pPlayer = pPlayer->next;
			}
		}
		pGroup = pGroup->next;
	}
	if( !fFound )
		return NULL;
	return pPlayer->pSoldier;
}

TacticalActor* UninvolvedSoldier( INT32 index )
{
	GROUP *pGroup;
	PLAYERGROUP *pPlayer=NULL;
	BOOLEAN fFound = FALSE;
	if( index < 0 || index > 19 )
		return NULL;
	pGroup = gpGroupList;
	while( pGroup && !fFound )
	{
		if ( pGroup->usGroupTeam == OUR_TEAM && !PlayerGroupInvolvedInThisCombat( pGroup ) )
		{
			pPlayer = pGroup->pPlayerList;
			while( pPlayer )
			{
				index--;
				if( index <= 0 )
				{
					fFound = TRUE;
					break;
				}
				pPlayer = pPlayer->next;
			}
		}
		pGroup = pGroup->next;
	}
	if( !fFound )
		return NULL;
	return pPlayer->pSoldier;
}
*/



void ActivatePreBattleAutoresolveAction()
{
	if( ButtonList[ iPBButton[ 0 ] ]->uiFlags & BUTTON_ENABLED )
	{ //Feign call the autoresolve button using the callback
		AutoResolveBattleCallback( ButtonList[ iPBButton[0] ], MSYS_CALLBACK_REASON_LBUTTON_UP );
	}
}

void ActivatePreBattleEnterSectorAction()
{
	if( ButtonList[ iPBButton[ 1 ] ]->uiFlags & BUTTON_ENABLED )
	{ //Feign call the enter sector button using the callback
		GoToSectorCallback( ButtonList[ iPBButton[1] ], MSYS_CALLBACK_REASON_LBUTTON_UP );
	}
}

void ActivatePreBattleRetreatAction()
{
	if( ButtonList[ iPBButton[ 2 ] ]->uiFlags & BUTTON_ENABLED )
	{ //Feign call the retreat button using the callback
		RetreatMercsCallback( ButtonList[ iPBButton[2] ], MSYS_CALLBACK_REASON_LBUTTON_UP );
	}
}

void ActivateAutomaticAutoResolveStart()
{
	ButtonList[ iPBButton[0] ]->uiFlags |= BUTTON_CLICKED_ON;
	gfIgnoreAllInput = FALSE;
	AutoResolveBattleCallback( ButtonList[ iPBButton[0] ], MSYS_CALLBACK_REASON_LBUTTON_UP );
}

void CalculateNonPersistantPBIInfo()
{
	//We need to set up the non-persistant PBI
	if( !gfBlitBattleSectorLocator ||
			gubPBSectorX != gWorldSectorX || gubPBSectorY != gWorldSectorY || gubPBSectorZ != gbWorldSectorZ )
	{ //Either the locator isn't on or the locator info is in a different sector

		//Calculated the encounter type
		SetEnemyEncounterCode( NO_ENCOUNTER_CODE );
		SetExplicitEnemyEncounterCode( NO_ENCOUNTER_CODE );

		if( HostileCiviliansPresent() )
		{
			//There are hostile civilians, so no autoresolve allowed.
			SetExplicitEnemyEncounterCode( HOSTILE_CIVILIANS_CODE );
		}
		else if( HostileBloodcatsPresent() )
		{
			//There are bloodcats in the sector, so no autoresolve allowed
			SetExplicitEnemyEncounterCode( HOSTILE_BLOODCATS_CODE );
		}
		else if( gbWorldSectorZ > 0 )
		{
			UNDERGROUND_SECTORINFO *pSector = FindUnderGroundSector( gWorldSectorX, gWorldSectorY, gbWorldSectorZ );
			Assert( pSector );

			if( pSector && pSector->ubCreaturesInBattle )
			{
				SetExplicitEnemyEncounterCode( FIGHTING_CREATURES_CODE );
			}
			else if( pSector && ( pSector->ubAdminsInBattle || pSector->ubTroopsInBattle || pSector->ubElitesInBattle || pSector->ubTanksInBattle || pSector->ubJeepsInBattle || pSector->ubRobotsInBattle ) )
			{
				SetExplicitEnemyEncounterCode( ENTERING_ENEMY_SECTOR_CODE );
				SetEnemyEncounterCode( ENTERING_ENEMY_SECTOR_CODE );
			}
		}
		else
		{
			SECTORINFO *pSector = &SectorInfo[ SECTOR( gWorldSectorX, gWorldSectorY ) ];
			Assert( pSector );

			if( pSector->ubCreaturesInBattle )
			{
				SetExplicitEnemyEncounterCode( FIGHTING_CREATURES_CODE );
			}
			else if( pSector->ubAdminsInBattle || pSector->ubTroopsInBattle || pSector->ubElitesInBattle || pSector->ubTanksInBattle || pSector->ubJeepsInBattle || pSector->ubRobotsInBattle )
			{
				SetExplicitEnemyEncounterCode( ENTERING_ENEMY_SECTOR_CODE );
				SetEnemyEncounterCode( ENTERING_ENEMY_SECTOR_CODE );
			}
		}

		if ( GetExplicitEnemyEncounterCode() != NO_ENCOUNTER_CODE )
		{
			//Set up the location as well as turning on the blit flag.
			gubPBSectorX = (UINT8)gWorldSectorX;
			gubPBSectorY = (UINT8)gWorldSectorY;
			gubPBSectorZ = (UINT8)gbWorldSectorZ;
			gfBlitBattleSectorLocator = TRUE;
		}
	}
}

void ClearNonPersistantPBIInfo()
{
	gfBlitBattleSectorLocator = FALSE;
}



void PutNonSquadMercsInBattleSectorOnSquads( BOOLEAN fExitVehicles )
{
	GROUP *pGroup, *pNextGroup;

	// IMPORTANT: Have to do this by group, so everyone inside vehicles gets assigned to the same squad.	Needed for
	// the tactical placement interface to work in case of simultaneous multi-vehicle arrivals!

	pGroup = gpGroupList;
	while( pGroup )
	{
		// store ptr to next group in list, temporary groups will get deallocated as soon as the merc in it is put on a squad!
		pNextGroup = pGroup->next;

		if ( PlayerGroupInvolvedInThisCombat( pGroup ) )
		{
			// the helicopter group CAN be involved, if it's on the ground, in which case everybody must get out of it
			if ( IsGroupTheHelicopterGroup( pGroup ) )
			{
				// only happens if chopper is on the ground...
				Assert( !fHelicopterIsAirBorne );

				// put anyone in it into movement group
				MoveAllInHelicopterToFootMovementGroup( );
			}
			else
			{
				PutNonSquadMercsInPlayerGroupOnSquads( pGroup, fExitVehicles );
			}
		}

		pGroup = pNextGroup;
	}
}


void PutNonSquadMercsInPlayerGroupOnSquads( GROUP *pGroup, BOOLEAN fExitVehicles )
{
	PLAYERGROUP *pPlayer, *pNextPlayer;
	TacticalActor *pSoldier;
	INT8 bUniqueVehicleSquad = -1;
	BOOLEAN fSuccess = FALSE;


	if ( pGroup->fVehicle )
	{
		// put these guys on their own squad (we need to return their group ID, and can only return one, so they need a unique one
		bUniqueVehicleSquad = GetFirstEmptySquad();
		if ( bUniqueVehicleSquad == -1 )
		{
			return;
		}
	}


	pPlayer = pGroup->pPlayerList;

	while( pPlayer )
	{
		// store ptr to next soldier in group, once removed from group, his info will get memfree'd!
		pNextPlayer = pPlayer->next;
		pSoldier = ResolvePlayerGroupMember( pPlayer );
		Assert( pSoldier );
		if( !pSoldier )
		{
			pPlayer = pNextPlayer;
			continue;
		}

		if ( pSoldier->roster().active() && pSoldier->vitals().health() && !( pSoldier->status().flags() & SOLDIER_VEHICLE ) )
		{
			// if involved, but off-duty (includes mercs inside vehicles!)
			if ( PlayerMercInvolvedInThisCombat( pSoldier ) && ( pSoldier->assignment().current() >= ON_DUTY ) )
			{
				// if in a vehicle, pull him out
				if( pSoldier->assignment().current() == VEHICLE )
				{
					if ( fExitVehicles )
					{
						TakeSoldierOutOfVehicle( pSoldier );

						// put them on the unique squad assigned to people leaving this vehicle.	Can't add them to existing squads,
						// because if this is a simultaneous group attack, the mercs could be coming from different sides, and the
						// placement screen can't handle mercs on the same squad arriving from difference edges!
						fSuccess = AddCharacterToSquad( pSoldier, bUniqueVehicleSquad );
						// if we failed, create another squad
						if (!fSuccess)
						{
							bUniqueVehicleSquad = GetFirstEmptySquad();
							if (bUniqueVehicleSquad != -1)
							{
								fSuccess = AddCharacterToSquad(pSoldier, bUniqueVehicleSquad);
							}
						}
					}
					//CHRISL: So what's supposed to happen in the merc is assigned to a vehicle but fExitVehicles is FALSE?
					else
						fSuccess = TRUE;
				}
				else
				{
					// add him to ANY on duty foot squad
					fSuccess = AddCharacterToAnySquad( pSoldier );
				}

				// it better work...
				Assert( fSuccess );

				// clear any desired squad assignments
				pSoldier->assignment().mergeTraversalAllowance() = 0;
				pSoldier->assignment().desiredSquad() = NO_ASSIGNMENT;

				// stand him up
				MakeSoldiersTacticalAnimationReflectAssignment( pSoldier );
			}
		}

		pPlayer = pNextPlayer;
	}
}


void WakeUpAllMercsInSectorUnderAttack( void )
{
	INT32 iCounter = 0, iNumberOfMercsOnTeam = 0;
	TacticalActor *pSoldier = NULL;


	// get number of possible grunts on team
	iNumberOfMercsOnTeam = gTacticalStatus.Team[ OUR_TEAM ].bLastID;

	// any mercs not on duty should be added to the first avail squad
	for( iCounter = 0; iCounter < iNumberOfMercsOnTeam; iCounter++ )
	{
		pSoldier = &( GetJa2SoldierRepository().record(iCounter) );

		if ( pSoldier->roster().active() && pSoldier->vitals().health() && !( pSoldier->status().flags() & SOLDIER_VEHICLE ) )
		{
			// if involved, but asleep
			if ( PlayerMercInvolvedInThisCombat( pSoldier ) && ( pSoldier->assignment().isAsleep() == TRUE ) )
			{
				// FORCE him wake him up
				SetMercAwake( pSoldier, FALSE, TRUE );
			}
		}
	}
}


// we are entering the sector, clear out all mvt orders for grunts
void ClearMovementForAllInvolvedPlayerGroups( void )
{
	GROUP *pGroup;

	pGroup = gpGroupList;
	while( pGroup )
	{
		if ( PlayerGroupInvolvedInThisCombat( pGroup ) )
		{
			// clear their strategic movement (mercpaths and waypoints)
			ClearMercPathsAndWaypointsForAllInGroup( pGroup );
		}
		pGroup = pGroup->next;
	}
}

void RetreatAllInvolvedPlayerGroups( void )
{
	GROUP *pGroup;

	// make sure guys stop their off duty assignments, like militia training!
	// but don't exit vehicles - drive off in them!
	PutNonSquadMercsInBattleSectorOnSquads( FALSE );

	pGroup = gpGroupList;
	while( pGroup )
	{
		if ( PlayerGroupInvolvedInThisCombat( pGroup ) )
		{
			// don't retreat empty vehicle groups!
			if( !pGroup->fVehicle || ( pGroup->fVehicle && DoesVehicleGroupHaveAnyPassengers( pGroup ) ) )
			{
				ClearMercPathsAndWaypointsForAllInGroup( pGroup );
				RetreatGroupToPreviousSector( pGroup );
			}
		}
		pGroup = pGroup->next;
	}
}

void RetreatAllInvolvedMilitiaGroups()
{
	// first, determine in which sector we are
	// pick the non-hostile-occupied, reachable adjacent sector with the shortest travel time
	INT16 sBattleSectorX, sBattleSectorY, sBattleSectorZ;
	if ( !GetCurrentBattleSectorXYZ( &sBattleSectorX, &sBattleSectorY, &sBattleSectorZ ) )
	{
		// well... this sucks. We are in retreat code, but no battle is on... abort this
		return;
	}

	// as we move the militia to another sector, anything that modifies them has to be done now - RemoveAutoResolveInterface is too late
	// as we don't want to make the location of that dependend on some state, we use a trick:
	// we drop their gear here, and promote them right now. They can then be properly deleted later on.
	AutoResolveMilitiaDropAndPromote();
	
	// dissolve all militia groups here
	INT16 newX = 0;
	INT16 newY = 0;
	BOOLEAN found = FALSE;
	GROUP* pGroup = gpGroupList;
	while ( pGroup )
	{
		if ( MilitiaGroupInvolvedInThisCombat( pGroup ) )
		{
			// if a group's previous sector was different, pick it
			if ( pGroup->ubPrevX != 0 && pGroup->ubPrevY != 0 && ( pGroup->ubPrevX != pGroup->ubSectorX || pGroup->ubPrevY != pGroup->ubSectorY ) )
			{
				newX = pGroup->ubPrevX;
				newY = pGroup->ubPrevY;
				found = TRUE;
			}

			GROUP* pDeleteGroup = pGroup;
			pGroup = pGroup->next;

			DissolveMilitiaGroup( pDeleteGroup->ubGroupID );
		}
		else
			pGroup = pGroup->next;
	}

	// create new group and instantly place it in new sector
	SECTORINFO *pSector = &SectorInfo[SECTOR( sBattleSectorX, sBattleSectorY )];

	if ( !pSector )
		return;

	// as group size will be cut to MAX_STRATEGIC_ENEMY_GROUP_SIZE, see how many troops are allowed and reduce sector count accordingly
	UINT16 greens	= pSector->ubNumberOfCivsAtLevel[0];
	UINT16 regulars  = pSector->ubNumberOfCivsAtLevel[1];
	UINT16 elites	= pSector->ubNumberOfCivsAtLevel[2];

	pGroup = CreateNewMilitiaGroupDepartingFromSector( SECTOR( sBattleSectorX, sBattleSectorY ), greens, regulars, elites );

	pSector->ubNumberOfCivsAtLevel[0] -= greens;
	pSector->ubNumberOfCivsAtLevel[1] -= regulars;
	pSector->ubNumberOfCivsAtLevel[2] -= elites;

	// if we haven't found a good direction yet, we have to pick the best adjacent sector we can find
	if ( !found )
	{
		INT32 besttime = 0xffffffff;
		UINT8 usDirection = NORTH_STRATEGIC_MOVE;
		for ( UINT8 i = 0; i < 4; ++i )
		{
			INT16 loopX = sBattleSectorX;
			INT16 loopY = sBattleSectorY;

			if ( i == 0 )
			{
				++loopY;
				usDirection = SOUTH_STRATEGIC_MOVE;
			}
			else if ( i == 1 )
			{
				++loopX;
				usDirection = EAST_STRATEGIC_MOVE;
			}
			else if ( i == 2 )
			{
				--loopY;
				usDirection = NORTH_STRATEGIC_MOVE;
			}
			else if ( i == 3 )
			{
				--loopX;
				usDirection = WEST_STRATEGIC_MOVE;
			}

			if ( loopX < 1 || loopX >= MAP_WORLD_X - 1 || loopY < 1 || loopY >= MAP_WORLD_Y - 1 )
				continue;

			if ( SectorIsImpassable( SECTOR( pGroup->ubSectorX, pGroup->ubSectorY ), usDirection ) )
				continue;

			// don't retreat into an occupied sector!
			if ( NumNonPlayerTeamMembersInSector( loopX, loopY, ENEMY_TEAM ) > 0 )
				continue;

			INT32 uiTraverseTime = GetSectorMvtTimeForGroup( (UINT8)SECTOR( pGroup->ubSectorX, pGroup->ubSectorY ), usDirection, pGroup );
			if ( uiTraverseTime < besttime )
			{
				besttime = uiTraverseTime;
				newX = loopX;
				newY = loopY;
				found = TRUE;
			}
		}
	}

	// if we found a good direction, move the group
	if ( found )
	{
		// while militia groups travel, they are not between sectors. As a result, when we retreat a militia group, we have to move them to the next sector immediately
		// do NOT check for a new battle - when calling this function, we are likely still in autoresolve, so this would cause hiccups
		PlaceGroupInSector( pGroup->ubGroupID, pGroup->ubSectorX, pGroup->ubSectorY, newX, newY, 0, FALSE );
	}

	// delete group afterwards, if it hasn't been deleted already - the militia will become static
	if ( pGroup )
		DissolveMilitiaGroup( pGroup->ubGroupID );
}


BOOLEAN PlayerMercInvolvedInThisCombat( TacticalActor *pSoldier )
{
	Assert( pSoldier );
	Assert( pSoldier->roster().active() );

	if( !pSoldier->deployment().isBetweenSectors() &&
			pSoldier->assignment().current() != IN_TRANSIT &&
			pSoldier->assignment().current() != ASSIGNMENT_POW &&
			pSoldier->assignment().current() != ASSIGNMENT_DEAD &&
			pSoldier->assignment().current() != ASSIGNMENT_MINIEVENT &&
			pSoldier->assignment().current() != ASSIGNMENT_REBELCOMMAND &&
			!(pSoldier->status().flags() & SOLDIER_VEHICLE) &&
			// Robot is involved if it has a valid controller with it, uninvolved otherwise
			( !AM_A_ROBOT( pSoldier ) ||
			  TacticalActorRobotics::canBeControlled(*pSoldier) ) &&
			!SoldierAboardAirborneHeli( pSoldier ) )
	{
		if ( CurrentBattleSectorIs( pSoldier->deployment().sectorX(), pSoldier->deployment().sectorY(), pSoldier->deployment().sectorZ() ) )
		{
			// involved
			return( TRUE );
		}
	}

	// not involved
	return( FALSE );
}


BOOLEAN PlayerGroupInvolvedInThisCombat( GROUP *pGroup )
{
	Assert( pGroup );

	// player group, non-empty, not between sectors, in the right sector, isn't a group of in transit, dead, or POW mercs,
	// and either not the helicopter group, or the heli is on the ground
	if ( pGroup->usGroupTeam == OUR_TEAM && pGroup->ubGroupSize &&
			!pGroup->fBetweenSectors &&
			!GroupHasInTransitDeadOrPOWMercs( pGroup ) &&
			( !IsGroupTheHelicopterGroup( pGroup ) ||	!fHelicopterIsAirBorne ) )
	{
		if ( CurrentBattleSectorIs( pGroup->ubSectorX, pGroup->ubSectorY, pGroup->ubSectorZ ) )
		{
			// involved
			return( TRUE );
		}
	}

	// not involved
	return( FALSE );
}

BOOLEAN MilitiaGroupInvolvedInThisCombat( GROUP *pGroup )
{
	Assert( pGroup );

	// player group, non-empty, not between sectors, in the right sector, isn't a group of in transit, dead, or POW mercs,
	// and either not the helicopter group, or the heli is on the ground
	if ( pGroup->usGroupTeam == MILITIA_TEAM && pGroup->ubGroupSize )
	{
		if ( CurrentBattleSectorIs( pGroup->ubSectorX, pGroup->ubSectorY, pGroup->ubSectorZ ) )
		{
			// involved
			return(TRUE);
		}
	}

	// not involved
	return(FALSE);
}


BOOLEAN CurrentBattleSectorIs( INT16 sSectorX, INT16 sSectorY, INT16 sSectorZ )
{
	INT16 sBattleSectorX, sBattleSectorY, sBattleSectorZ;
	BOOLEAN fSuccess;

	fSuccess = GetCurrentBattleSectorXYZ( &sBattleSectorX, &sBattleSectorY, &sBattleSectorZ );
	Assert( fSuccess );

	if ( ( sSectorX == sBattleSectorX ) && ( sSectorY == sBattleSectorY ) && ( sSectorZ == sBattleSectorZ ) )
	{
		// yup!
		return( TRUE );
	}
	else
	{
		// wrong sector, no battle here
		return( FALSE );
	}
}



void CheckForRobotAndIfItsControlled( void )
{
	// search for the robot on player's team
	for( SoldierID i = gTacticalStatus.Team[ OUR_TEAM ].bFirstID; i <= gTacticalStatus.Team[ OUR_TEAM ].bLastID; ++i )
	{
		TacticalActor *pSoldier = GetJa2SoldierRepository().resolve(i);
		if( pSoldier->roster().active() && pSoldier->vitals().health() && AM_A_ROBOT( pSoldier ))
		{
			// check whether it has a valid controller with it. This sets its ubRobotRemoteHolderID field.
			TacticalActorRobotics::refreshControllerForRobot(*pSoldier);

			// if he has a controller, set controllers
			TacticalActor* controller =
				TacticalActorRobotics::controller(*pSoldier);
			if ( controller != nullptr )
			{
				TacticalActorRobotics::refreshRobotsForController(
					*controller);
			}

			break;
		}
	}
}

void LogBattleResults( UINT8 ubVictoryCode)
{
	INT16 sSectorX, sSectorY, sSectorZ;
	GetCurrentBattleSectorXYZ( &sSectorX, &sSectorY, &sSectorZ );
	if( ubVictoryCode == LOG_VICTORY )
	{
		switch( GetEnemyEncounterCode() )
		{
			case ENEMY_INVASION_CODE:
			case BANDIT_ATTACK_CODE:
				AddHistoryToPlayersLog( HISTORY_DEFENDEDTOWNSECTOR, 0, GetWorldTotalMin(), sSectorX, sSectorY );
				break;
			case ENEMY_ENCOUNTER_CODE:
				AddHistoryToPlayersLog( HISTORY_WONBATTLE, 0, GetWorldTotalMin(), sSectorX, sSectorY );
				break;
			case ENEMY_AMBUSH_CODE:
			case ENEMY_AMBUSH_DEPLOYMENT_CODE:
			case ENEMY_INVASION_AIRDROP_CODE:
				AddHistoryToPlayersLog( HISTORY_WIPEDOUTENEMYAMBUSH, 0, GetWorldTotalMin(), sSectorX, sSectorY );
				break;
			case ENTERING_ENEMY_SECTOR_CODE:
				AddHistoryToPlayersLog( HISTORY_SUCCESSFULATTACK, 0, GetWorldTotalMin(), sSectorX, sSectorY );
				break;
			case CREATURE_ATTACK_CODE:
			case ZOMBIE_ATTACK_CODE:
				AddHistoryToPlayersLog( HISTORY_CREATURESATTACKED, 0, GetWorldTotalMin(), sSectorX, sSectorY );
				break;
			case BLOODCAT_AMBUSH_CODE:
			case ENTERING_BLOODCAT_LAIR_CODE:
			case BLOODCAT_ATTACK_CODE:
				AddHistoryToPlayersLog( HISTORY_SLAUGHTEREDBLOODCATS, 0, GetWorldTotalMin(), sSectorX, sSectorY );
				break;
			case CONCEALINSERTION_CODE:
				break;
			case TRANSPORT_INTERCEPT_CODE:
				AddHistoryToPlayersLog( HISTORY_INTERCEPTED_TRANSPORT_GROUP, 0, GetWorldTotalMin(), sSectorX, sSectorY );
				NotifyTransportGroupDefeated();
				break;
		}

		// Flugente: campaign stats
		gCurrentIncident.usIncidentFlags |= INCIDENT_WIN;
	}
	else
	{
		switch( GetEnemyEncounterCode() )
		{
			case ENEMY_INVASION_CODE:
			case BANDIT_ATTACK_CODE:
				AddHistoryToPlayersLog( HISTORY_LOSTTOWNSECTOR, 0, GetWorldTotalMin(), sSectorX, sSectorY );
				break;
			case ENEMY_ENCOUNTER_CODE:
			case TRANSPORT_INTERCEPT_CODE:
				AddHistoryToPlayersLog( HISTORY_LOSTBATTLE, 0, GetWorldTotalMin(), sSectorX, sSectorY );
				break;
			case ENEMY_AMBUSH_CODE:
			case ENEMY_AMBUSH_DEPLOYMENT_CODE:
			case ENEMY_INVASION_AIRDROP_CODE:
				AddHistoryToPlayersLog( HISTORY_FATALAMBUSH, 0, GetWorldTotalMin(), sSectorX, sSectorY );
				break;
			case ENTERING_ENEMY_SECTOR_CODE:
				AddHistoryToPlayersLog( HISTORY_UNSUCCESSFULATTACK, 0, GetWorldTotalMin(), sSectorX, sSectorY );
				break;
			case CREATURE_ATTACK_CODE:
			case ZOMBIE_ATTACK_CODE:
				AddHistoryToPlayersLog( HISTORY_CREATURESATTACKED, 0, GetWorldTotalMin(), sSectorX, sSectorY );
				break;
			case BLOODCAT_AMBUSH_CODE:
			case ENTERING_BLOODCAT_LAIR_CODE:
			case BLOODCAT_ATTACK_CODE:
				AddHistoryToPlayersLog( HISTORY_KILLEDBYBLOODCATS, 0, GetWorldTotalMin(), sSectorX, sSectorY );
				break;
			case CONCEALINSERTION_CODE:
				break;
		}
	}

	switch( GetEnemyEncounterCode() )
	{
		case ENEMY_INVASION_CODE:
		case BLOODCAT_ATTACK_CODE:
		case ZOMBIE_ATTACK_CODE:
		case BANDIT_ATTACK_CODE:
			gCurrentIncident.usIncidentFlags |= INCIDENT_ATTACK_ENEMY;
			break;
		case ENEMY_ENCOUNTER_CODE:
		case TRANSPORT_INTERCEPT_CODE:
		case ENTERING_ENEMY_SECTOR_CODE:
		case CREATURE_ATTACK_CODE:
		case ENTERING_BLOODCAT_LAIR_CODE:
		case FIGHTING_CREATURES_CODE:
		case HOSTILE_CIVILIANS_CODE:
		case HOSTILE_BLOODCATS_CODE:
			gCurrentIncident.usIncidentFlags |= INCIDENT_ATTACK_PLAYERSIDE;
			break;
		case ENEMY_AMBUSH_CODE:
		case BLOODCAT_AMBUSH_CODE:
		case ENEMY_AMBUSH_DEPLOYMENT_CODE:
		case ENEMY_INVASION_AIRDROP_CODE:
			gCurrentIncident.usIncidentFlags |= (INCIDENT_ATTACK_ENEMY|INCIDENT_AMBUSH);
			break;
	}

	// Flugente: if battle has ended, close this incident, add it to the global incidents, and clear it
	FinishIncident(sSectorX, sSectorY, (INT8)sSectorZ);
}

void HandlePreBattleInterfaceStates()
{
	if (IsHeadlessPreBattleActive()) return;
	if( gfEnteringMapScreenToEnterPreBattleInterface && !gfEnteringMapScreen )
	{
		gfEnteringMapScreenToEnterPreBattleInterface = FALSE;
		if( !gfUsePersistantPBI )
		{
			InitPreBattleInterface( NULL, FALSE );
			gfUsePersistantPBI = TRUE;
		}
		else
		{
			InitPreBattleInterface( ResolvePreBattleGroup(), TRUE );
		}
	}
	else if( gfDelayAutoResolveStart && gfPreBattleInterfaceActive )
	{
		gfDelayAutoResolveStart = FALSE;
		gfAutomaticallyStartAutoResolve = TRUE;
	}
	else if( gfAutomaticallyStartAutoResolve )
	{
		gfAutomaticallyStartAutoResolve = FALSE;
		ActivateAutomaticAutoResolveStart();
	}
	else if( gfTransitionMapscreenToAutoResolve )
	{
		gfTransitionMapscreenToAutoResolve = FALSE;
	}
}
