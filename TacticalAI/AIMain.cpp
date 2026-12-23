#include <cstdio>
#include "TacticalActorPendingActionTypes.h"
#include "TacticalActorBattleSounds.h"
#include "TacticalActorAnimationTransitions.h"
#include "TacticalActorRouteExecution.h"
#include "sgp.h"
#include "TacticalActorAiBehavior.h"
#include "TacticalActorMedicalServices.h"
#include "TacticalActorPrisonerOperations.h"
#include "TacticalActorCombatReactions.h"
#include "TacticalActorConditions.h"
#include "TacticalActorExplosives.h"
#include "TacticalActorInteractions.h"
#include "TacticalActorRangedActions.h"
#include "TacticalWorldAdapter.h"
#include "ai.h"
#include "Isometric Utils.h"
#include "Overhead.h"
#include "math.h"
#include "Event Pump.h"
	#include "TacticalActor.h"
	#include "TacticalActorAnimationState.h"
	#include "TacticalActorPredicates.h"
	#include "TacticalActorQuoteFlags.h"
	#include "TacticalActorStateFlags.h"
	#include "Soldier Profile Constants.h"
	#include "TacticalDestinationTypes.h"
	#include "Grid Direction.h"
#include "Overhead Types.h"
#include "opplist.h"
#include "Animation Control.h"
#include "Font Control.h"
#include "Interface.h"
#include "screenids.h"
#include "worldman.h"
#include "PATHAI.H"
#include "Points.h"
#include "Weapons.h"
#include "Items.h"
#include "Handle Items.h"
#include "AIInternals.h"
#include "Animation Data.h"
#include "LOS.h"
#include "message.h"
#include "TeamTurns.h"
#include "Simulation Commands.h"
#include "TacticalEntityHost.h"
#include "NPC.h"
#include "Dialogue Control.h"
#include "Soldier Profile.h"
#include "strategicmap.h"
#include "Tactical Save.h"
#include "Soldier Create.h"
#include "Explosion Control.h"
#include "Interactive Tiles.h"
#include "interface Dialogue.h"
#include "Vehicles.h"
#include "renderworld.h"
#include "AIList.h"
#include "Soldier macros.h"
#include "Bullets.h"
#include "physics.h"
#include "GameSettings.h"
#include "Debug Control.h"
#include "Interface Panels.h"
#include "Sound Control.h"
#include "Civ Quotes.h"
#include "Quests.h"
#include "Game Clock.h"
#include "Campaign Types.h"
#include "Queen Command.h"
#include "Points.h"
#include "Soldier Functions.h" // added by SANDRO
#include "Text.h"	// sevenfm
#include "english.h" // sevenfm: for ESC key
#include "SoldierRepository.h"
#include "TacticalActorRadio.h"
#include "TacticalActorSkills.h"

#include "connect.h"
// needed to use the modularized tactical AI:
#include "Plan.h"
#include "PlanFactoryLibrary.h"
#include "AbstractPlanFactory.h"
#include "CampaignMercenaryPolicy.h"
#include "CampaignNpcPolicy.h"
#include "GameContext.h"

#include "Ja25_Tactical.h"
#include "Ja25 Strategic Ai.h"

extern void PauseAITemporarily( void );
extern void UpdateEnemyUIBar( void );
extern void DisplayHiddenTurnbased( TacticalActor * pActingSoldier );
void TurnBasedHandleNPCAI(TacticalActor *pSoldier);
void HandleAITacticalTraversal( TacticalActor * pSoldier );

extern void UpdateFastForwardMode(TacticalActor* pSoldier, INT8 bAction);

extern UINT8 gubElementsOnExplosionQueue;

extern BOOLEAN gfWaitingForTriggerTimer;
extern BOOLEAN gfDedicatedServer;

UINT8 gubAICounter;

//
// Commented out/ to fix:
// lots of other stuff, I think
//

//extern UINT8 gubDeadLockDelay;

//#define DEADLOCK_DELAY							10000 //Madd - let's see what this does -- orig: 15000
//#define DEADLOCK_DELAY							( gGameExternalOptions.gubDeadLockDelay * 1000 )

// Very representing if this computer is the host, therefore controlling the ai
extern	BYTE			gfAmIHost;

//#define TESTAI

INT8 GameOption[MAXGAMEOPTIONS] = {0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0};

#define AI_LIMIT_PER_UPDATE		1

BOOLEAN gfTurnBasedAI;

INT8 gbDiff[MAX_DIFF_PARMS][5] =
{
	//       AI DIFFICULTY SETTING
	// WIMPY  EASY  NORMAL  TOUGH  ELITE
	{  -20,  -10,     0,    10,     20  },     // DIFF_ENEMY_EQUIP_MOD
	{  -10,   -5,     0,     5,     10  },     // DIFF_ENEMY_TO_HIT_MOD
	{   -2,   -1,     0,     1,      2  },     // DIFF_ENEMY_INTERRUPT_MOD
	{   50,   65,    80,    90,     95  },     // DIFF_RADIO_RED_ALERT
	{    4,    6,     8,    10,     13  }      // DIFF_MAX_COVER_RANGE
};

// sevenfm
extern time_t gtTimeSinceMercAIStart;

void EndAIGuysTurn(
	TacticalActor *pSoldier,
	BOOLEAN fReplicateInterrupt );

void DebugAI_( STR szOutput )
{
#ifdef DEBUGDECISIONS
	// Send regular debug msg AND AI debug message
	FILE *		DebugFile;

	DebugMsg( TOPIC_JA2, DBG_LEVEL_3, szOutput );
	if ((DebugFile = fopen( "aidebug.txt", "a+t" )) != NULL)
	{
		fputs( szOutput, DebugFile );
		fputs( "\n", DebugFile );
		fclose( DebugFile );
	}
#endif
}

STR szAction[] = {
	"AI_ACTION_NONE",

	"AI_ACTION_RANDOM_PATROL",
	"AI_ACTION_SEEK_FRIEND",
	"AI_ACTION_SEEK_OPPONENT",
	"AI_ACTION_TAKE_COVER",
	"AI_ACTION_GET_CLOSER",

	"AI_ACTION_POINT_PATROL",
	"AI_ACTION_LEAVE_WATER_GAS",
	"AI_ACTION_SEEK_NOISE",
	"AI_ACTION_ESCORTED_MOVE",
	"AI_ACTION_RUN_AWAY",

	"AI_ACTION_KNIFE_MOVE",
	"AI_ACTION_APPROACH_MERC",
	"AI_ACTION_TRACK",
	"AI_ACTION_EAT",
	"AI_ACTION_PICKUP_ITEM",

	"AI_ACTION_SCHEDULE_MOVE",
	"AI_ACTION_WALK",
	"AI_ACTION_RUN",
	"AI_ACTION_WITHDRAW",
	"AI_ACTION_FLANK_LEFT",
	"AI_ACTION_FLANK_RIGHT",
	"AI_ACTION_MOVE_TO_CLIMB",

	"AI_ACTION_CHANGE_FACING",

	"AI_ACTION_CHANGE_STANCE",

	"AI_ACTION_YELLOW_ALERT",
	"AI_ACTION_RED_ALERT",
	"AI_ACTION_CREATURE_CALL",
	"AI_ACTION_PULL_TRIGGER",

	"AI_ACTION_USE_DETONATOR",
	"AI_ACTION_FIRE_GUN",
	"AI_ACTION_TOSS_PROJECTILE",
	"AI_ACTION_KNIFE_STAB",
	"AI_ACTION_THROW_KNIFE",

	"AI_ACTION_GIVE_AID",
	"AI_ACTION_WAIT",
	"AI_ACTION_PENDING_ACTION",
	"AI_ACTION_DROP_ITEM",
	"AI_ACTION_COWER",

	"AI_ACTION_STOP_COWERING",
	"AI_ACTION_OPEN_OR_CLOSE_DOOR",
	"AI_ACTION_UNLOCK_DOOR",
	"AI_ACTION_LOCK_DOOR",
	"AI_ACTION_LOWER_GUN",

	"AI_ACTION_ABSOLUTELY_NONE",
	"AI_ACTION_CLIMB_ROOF",
	"AI_ACTION_END_TURN",
	"AI_ACTION_END_COWER_AND_MOVE",
	"AI_ACTION_TRAVERSE_DOWN",
	"AI_ACTION_OFFER_SURRENDER",
	"AI_ACTION_RAISE_GUN",
	"AI_ACTION_STEAL_MOVE",

	"AI_ACTION_RELOAD_GUN",

	"AI_ACTION_JUMP_WINDOW",
	"AI_ACTION_FREE_PRISONER",
	"AI_ACTION_USE_SKILL",
	"AI_ACTION_DOCTOR",
	"AI_ACTION_DOCTOR_SELF",
	"AI_ACTION_SELFDETONATE",
	"AI_ACTION_STOP_MEDIC"
};

// sevenfm
UINT32 guiAIStartCounter = 0, guiAILastCounter = 0;
//UINT8 gubAISelectedSoldier = NOBODY;
BOOLEAN gfLogsEnabled = TRUE;

void DebugAI_( INT8 bMsgType, TacticalActor *pSoldier, STR szOutput, INT8 bAction )
{
	FILE*	DebugFile;
	CHAR8	msg[1024];
	CHAR8	buf[1024];

	if (!gfLogsEnabled || pSoldier == nullptr)
		return;

	memset(buf, 0, 1024 * sizeof(char));

	/*if (bMsgType == AI_MSG_TOPIC && !gGameExternalOptions.fDecisionTopicInfo)
	{
		return;
	}*/

	if (bMsgType == AI_MSG_START)
	{
		guiAIStartCounter = GetJA2Clock();
		guiAILastCounter = GetJA2Clock();
	}

	sprintf(msg, "");

	sprintf(buf, "[%d] (%d)", pSoldier->identity().id().i, pSoldier->position().gridNo());
	strcat(msg, buf);

	if (pSoldier->identity().profile() != NO_PROFILE)
	{
		wcstombs(buf, pSoldier->GetName(), 1024 - 1);
		strcat(msg, " ");
		strcat(msg, buf);
	}

	strcat(msg, " ");

	if (bAction >= 0)
	{
		sprintf(buf, " (total %d ms)", GetJA2Clock() - guiAIStartCounter);
		strcat(msg, buf);
	}
	else
	{
		sprintf(buf, " (%d ms)", GetJA2Clock() - guiAILastCounter);
		strcat(msg, buf);
	}

	if (bAction >= AI_ACTION_NONE && bAction <= AI_ACTION_LAST)
	{
		strcat(msg, " ");
		strcat(msg, szAction[bAction]);

		sprintf(buf, " %d", pSoldier->aiPlanning().actionData());
		strcat(msg, buf);

		if (pSoldier->aiPlanning().nextAction() != AI_ACTION_NONE)
		{
			strcat(msg, " ");
			strcat(msg, szAction[pSoldier->aiPlanning().nextAction()]);

			sprintf(buf, " %d", pSoldier->aiPlanning().nextActionData());
			strcat(msg, buf);
		}
	}

	strcat(msg, " ");
	strcat(msg, szOutput);

	guiAILastCounter = GetJA2Clock();

	DebugMsg(TOPIC_DECISIONS, DBG_LEVEL_3, szOutput);

	// Use a forward slash, not a backslash: AI logging is opt-in by the
	// presence of a "Logs" folder -- if it doesn't exist the fopen fails and
	// gfLogsEnabled is cleared below. A backslash isn't a path separator on
	// macOS/Linux, so "Logs\\..." created a literal-named file in the cwd
	// instead of failing, defeating the auto-disable and spamming the game dir.
	if ((DebugFile = fopen("Logs/AI_Decisions.txt", "a+t")) != NULL)
	{
		if (bMsgType == AI_MSG_START)
		{
			fputs("\n", DebugFile);
		}
		fputs(msg, DebugFile);
		fputs("\n", DebugFile);
		fclose(DebugFile);
	}
	else
	{
		// cannot open file in Logs folder, stop logging
		gfLogsEnabled = FALSE;
		return;
	}

	// also log to individual file for selected soldier
	sprintf(buf, "Logs/AI_Decisions [%d].txt", pSoldier->identity().id().i);
	if ((DebugFile = fopen(buf, "a+t")) != NULL)
	{
		if (bMsgType == AI_MSG_START)
		{
			fputs("\n", DebugFile);
		}
		fputs(msg, DebugFile);
		fputs("\n", DebugFile);
		fclose(DebugFile);
	}
}

void DebugQuestInfo(STR szOutput)
{
	/*CHAR16 buf16[1024];
	memset(buf16, 0, 1024 * sizeof(wchar_t));

	if (strlen(szOutput) > 0)
	{
		mbstowcs(buf16, szOutput, 1024 - 1);
		AddTacticalDebugMessage(buf16);
	}*/
	CHAR8 buf[1024];

	if (!gfLogsEnabled)
		return;

	FILE*	DebugFile;

	DebugFile = fopen("Logs/QuestInfo.txt", "a+t");
	if (DebugFile != NULL)
	{
		// first write game clock and date/time
		sprintf(buf, "(%d) Day %d %d:%d ", GetJA2Clock(),
			GetWorldDay(), GetWorldHour(), GetWorldMinutes());
		fputs(buf, DebugFile);

		fputs(szOutput, DebugFile);
		fputs("\n", DebugFile);
		fclose(DebugFile);
	}
	else
	{
		// cannot open file in Logs folder, stop logging
		gfLogsEnabled = FALSE;
		return;
	}
}


BOOLEAN InitAI( void )
{
#ifdef JA2TESTVERSION
	FILE *		DebugFile;
#endif

#ifdef _DEBUG
	if (gfDisplayCoverValues)
	{
		//memset( gsCoverValue, 0x7F, sizeof( INT16 ) * WORLD_MAX );
	}
#endif

	//If we are not loading a saved game ( if we are, this has already been called )
	if( !( gTacticalStatus.uiFlags & LOADING_SAVED_GAME ) )
	{
		//init the panic system
		InitPanicSystem();
	}

#ifdef JA2TESTVERSION
	// Clear the AI debug txt file to prevent it from getting huge
	if ((DebugFile = fopen( "aidebug.txt", "w" )) != NULL)
	{
		fputs( "\n", DebugFile );
		fclose( DebugFile );
	}
#endif

	// sevenfm: Clear the AI debug txt file to prevent it from getting huge
	remove("Logs/AI_Decisions.txt");
	//remove("Logs/QuestInfo.txt");

	// remove all individual files
	CHAR8	buf[1024];
	for (UINT16 cnt = 0; cnt < TOTAL_SOLDIERS; cnt++)
	{
		sprintf(buf, "Logs/AI_Decisions [%d].txt", cnt);
		remove(buf);
	}

	return( TRUE );
}

BOOLEAN AimingGun(TacticalActor *pSoldier)
{
	return(FALSE);
}

// The watchdog is for someone whom nothing moves any more. A dedicated server can
// be slow and nobody is there to press ESC: whoever still walks, turns, pays or
// fires is not stuck, and cutting them off halfway leaves their last bullets to
// land in the players' turn. Four times the limit ends their turn all the same.
static void NoteDedicatedAiProgress( const TacticalActor& actor )
{
	struct Look
	{
		TacticalEntityId actor;
		FLOAT x = 0, y = 0;
		INT32 direction = 0, points = 0, rounds = 0;
	};
	static Look seen;
	static time_t began = 0, noted = 0;
	const OBJECTTYPE& hand = actor.inventory()[HANDPOS];
	Look look;
	look.actor = GetJa2TacticalEntityId( actor );
	look.x = actor.position().worldX();
	look.y = actor.position().worldY();
	look.direction = actor.position().direction();
	look.points = actor.actionPoints().current();
	look.rounds = hand.exists() && hand.usItem < MAXITEMS && Item[hand.usItem].usItemClass == IC_GUN ?
		hand[0]->data.gun.ubGunShotsLeft : 0;
	const bool sameTurn = look.actor == seen.actor && gtTimeSinceMercAIStart == noted;
	const bool moved = look.x != seen.x || look.y != seen.y || look.direction != seen.direction ||
		look.points != seen.points || look.rounds != seen.rounds;
	seen = look;
	if ( !sameTurn )
		began = noted = gtTimeSinceMercAIStart;
	else if ( moved && time(0) - began < 4 * (time_t)gGameExternalOptions.gubDeadLockDelay )
		gtTimeSinceMercAIStart = noted = time(0);
}

// One line about somebody the AI gives up on (stock's "Aborting AI deadlock"):
// everybody waited half a minute for them, and only their state says why.
static void NoteDedicatedAiDeadlock( const TacticalActor& actor )
{
	const TacticalActor* const target = actor.targeting().targetId() == NOBODY ? nullptr :
		GetJa2SoldierRepository().resolve( actor.targeting().targetId().i );
	std::printf( "[dedicated] ai gave up: actor=%u action=%d data=%d grid=%d final=%d next=%d path=%u/%u ap=%d breath=%d "
		"animation=%u pendingAnimation=%u direction=%d desired=%d noAP=%u reason=%u collapsed=%u pendingAction=%u "
		"flags=0x%x combatActions=%u bullets=%u item=%u target=%u targetGrid=%d targetAnimation=%u targetLife=%d\n",
		unsigned( actor.identity().id().i ), int( actor.aiPlanning().action() ), int( actor.aiPlanning().actionData() ),
		int( actor.position().gridNo() ), int( actor.pathing().finalDestinationGrid() ), int( actor.pathing().destinationGrid() ),
		unsigned( actor.pathing().pathIndex() ), unsigned( actor.pathing().pathSize() ),
		int( actor.actionPoints().current() ), int( actor.vitals().breath() ),
		unsigned( actor.animationPlayback().state() ), unsigned( actor.animationIntent().pendingAnimation() ),
		int( actor.position().direction() ), int( actor.pathing().desiredDirection() ),
		unsigned( actor.movement().outOfActionPoints() ), unsigned( actor.movement().stopReason() ),
		unsigned( actor.collapseState().collapsed() ), unsigned( actor.pendingAction().action() ),
		unsigned( actor.status().flags() ), unsigned( GetJa2PendingTacticalCombatActions() ), unsigned( guiNumBullets ),
		unsigned( actor.inventory()[HANDPOS].usItem ), unsigned( actor.targeting().targetId().i ),
		target ? int( target->position().gridNo() ) : -1, target ? unsigned( target->animationPlayback().state() ) : 0u,
		target ? int( target->vitals().health() ) : 0 );
	std::fflush( stdout );
}

// Stock lets go of an attack when it lands and of a pickup when its animation
// ends, but of a theft never: the thief stood there until the deadlock breaker
// ended their turn. It is over once they stand still again, whether it worked,
// the victim was gone when they arrived, or something stopped them on the way.
static bool StealIsOver( const TacticalActor& actor )
{
	const UINT16 state = actor.animationPlayback().state();
	return actor.aiPlanning().action() == AI_ACTION_STEAL_MOVE && actor.aiPlanning().actionInProgress() &&
		state != STEAL_ITEM && state != STEAL_ITEM_CROUCHED && (gAnimControl[state].uiFlags & ANIM_STATIONARY) &&
		actor.animationIntent().pendingAnimation() == NO_PENDING_ANIMATION &&
		!actor.animationIntent().continuationMode() && !actor.movement().delayed();
}

void HandleSoldierAI( TacticalActor *pSoldier ) // FIXME - this function is named inappropriately
{
	// ATE
	// Bail if we are engaged in a NPC conversation/ and/or sequence ... or we have a pause because 
	// we just saw someone... or if there are bombs on the bomb queue
	if ( pSoldier->status().flags() & SOLDIER_ENGAGEDINACTION || gTacticalStatus.fEnemySightingOnTheirTurn || (gubElementsOnExplosionQueue != 0) )
	{
		return;
	}

	if ( gfExplosionQueueActive )
	{
		return;
	}

	if (pSoldier->status().flags() & SOLDIER_PC)
	{
		// if we're in autobandage, or the AI control flag is set and the player has a quote record to perform, or is a boxer,
		// let AI process this merc; otherwise abort
		if ( !(gTacticalStatus.fAutoBandageMode) && !(pSoldier->status().flags() & SOLDIER_PCUNDERAICONTROL && (pSoldier->dialogue().hasQuoteRecord() || pSoldier->status().flags() & SOLDIER_BOXER) ) )
		{
			// patch...
			if ( pSoldier->aiBehavior().flags() & AI_HANDLE_EVERY_FRAME )
			{
				pSoldier->aiBehavior().flags() &= ~AI_HANDLE_EVERY_FRAME;
			}
			return;
		}

	}
	// determine what sort of AI to use
    //gfTurnBasedAI = (bool)( IsJa2TacticalTurnBasedCombat() );
    gfTurnBasedAI = ( IsJa2TacticalTurnBasedCombat() );

	// If TURN BASED and NOT NPC's turn, or realtime and not our chance to think, bail...
	if (gfTurnBasedAI)
	{
		if ( (pSoldier->roster().team() != OUR_TEAM) && GetJa2TacticalCurrentTeam() == gbPlayerNum )
		{
			return;
		}
		// why do we let the quote record thing be in here?  we're in turnbased the quote record doesn't matter,
		// we can't act out of turn!
		if ( !(pSoldier->status().flags() & SOLDIER_UNDERAICONTROL) )
			//if ( !(pSoldier->status().flags() & SOLDIER_UNDERAICONTROL) && !pSoldier->dialogue().hasQuoteRecord())
		{
			return;
		}

		if ( pSoldier->roster().team() != GetJa2TacticalCurrentTeam() )
		{
#ifdef JA2BETAVERSION
			ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_ERROR, L"Turning off AI flag for %d because trying to act out of turn", pSoldier->identity().id() );
#endif
			pSoldier->status().flags() &= ~SOLDIER_UNDERAICONTROL;
			return;
		}
		if ( pSoldier->turnState().moved() )
		{
#ifdef TESTAICONTROL
			if (gfTurnBasedAI)
			{
				DebugAI( String("Ending turn for %d because set to moved", pSoldier->identity().id() ) );
			}
#endif
			// this guy doesn't get to act!
			EndAIGuysTurn( pSoldier );
			return;
		}

	}
	else if ( !(pSoldier->aiBehavior().flags() & AI_HANDLE_EVERY_FRAME) ) // if set to handle every frame, ignore delay!
	{
		//#ifndef AI_PROFILING
		//Time to handle guys in realtime (either combat or not )
		if ( !pSoldier->timing().elapsed(SoldierTimingComponent::Timer::Ai) )
		{
			// CAMFIELD, LOOK HERE!
			return;
		}
		else
		{
			//Reset counter!
			pSoldier->timing().start(SoldierTimingComponent::Timer::Ai, pSoldier->timing().aiDelay());
		}
		//#endif
	}

	if ( pSoldier->aiBehavior().flags() & AI_HANDLE_EVERY_FRAME ) // if set to handle every frame, ignore delay!
	{
		if (pSoldier->dialogue().quoteActionId() != QUOTE_ACTION_ID_TURNTOWARDSPLAYER)
		{
			// turn off flag!
			pSoldier->aiBehavior().flags() &= (~AI_HANDLE_EVERY_FRAME);
		}
	}

	// if this NPC is getting hit, abort
	if (pSoldier->animationActivity().hitPhase())
	{
		return;
	}

	if ( gTacticalStatus.bBoxingState == PRE_BOXING || gTacticalStatus.bBoxingState == BOXING || gTacticalStatus.bBoxingState == WON_ROUND || gTacticalStatus.bBoxingState == LOST_ROUND )
	{
		if ( ! ( pSoldier->status().flags() & SOLDIER_BOXER ) )
		{
			// do nothing!
#ifdef TESTAICONTROL
			if (gfTurnBasedAI)
			{
				DebugAI( String("Ending turn for %d because not a boxer", pSoldier->identity().id() ) );
			}
#endif
			EndAIGuysTurn( pSoldier );
			return;
		}
	}

	// if this NPC is dying, bail
	if (pSoldier->vitals().health() < OKLIFE || !pSoldier->roster().active() )
	{
		if ( pSoldier->roster().active() && pSoldier->renderState().muzzleFlashVisible() )
		{
			EndMuzzleFlash( pSoldier );
		}
#ifdef TESTAICONTROL
		if (gfTurnBasedAI)
		{
			DebugAI( String("Ending turn for %d because bad life/inactive", pSoldier->identity().id() ) );
		}
#endif

		EndAIGuysTurn( pSoldier );
		return;
	}

	if ( pSoldier->aiBehavior().flags() & AI_ASLEEP )
	{
		if ( gfTurnBasedAI && pSoldier->awareness().visibility() == TRUE )
		{
			// turn off sleep flag, guy's got to be able to do stuff in turnbased
			// if he's visible
			pSoldier->aiBehavior().flags() &= ~AI_ASLEEP;
		}
		else if ( !(pSoldier->aiBehavior().flags() & AI_CHECK_SCHEDULE) )
		{
			// don't do anything!
#ifdef TESTAICONTROL
			if (gfTurnBasedAI)
			{
				DebugAI( String("Ending turn for %d because asleep and no scheduled action", pSoldier->identity().id() ) );
			}
#endif

			EndAIGuysTurn( pSoldier );
			return;
		}
	}

	if ( pSoldier->roster().inSector() == FALSE && !(pSoldier->aiBehavior().flags() & AI_CHECK_SCHEDULE) )
	{
		// don't do anything!
#ifdef TESTAICONTROL
		if (gfTurnBasedAI)
		{
			DebugAI( String("Ending turn for %d because out of sector and no scheduled action", pSoldier->identity().id() ) );
		}
#endif

		EndAIGuysTurn( pSoldier );
		return;
	}

	if ( (!gGameExternalOptions.fEnemyTanksCanMoveInTactical && ((pSoldier->status().flags() & SOLDIER_VEHICLE) && !ARMED_VEHICLE( pSoldier ))) || AM_A_ROBOT( pSoldier ) )
	{
		// bail out!
#ifdef TESTAICONTROL
		if (gfTurnBasedAI)
		{
			DebugAI( String("Ending turn for %d because is vehicle or robot", pSoldier->identity().id() ) );
		}
#endif

		EndAIGuysTurn( pSoldier );
		return;
	}

	if (pSoldier->collapseState().tactical())
	{
		// being handled so turn off muzzle flash
		if ( pSoldier->renderState().muzzleFlashVisible() )
		{
			EndMuzzleFlash( pSoldier );
		}

#ifdef TESTAICONTROL
		if (gfTurnBasedAI)
		{
			DebugAI( String("Ending turn for %d because unconscious", pSoldier->identity().id() ) );
		}
#endif

		// stunned/collapsed!
		DebugAI(AI_MSG_INFO, pSoldier, String("CancelAIAction: collapsed"));
		CancelAIAction( pSoldier, FORCE );
		EndAIGuysTurn( pSoldier );
		return;
	}

	// in the unlikely situation (Sgt Krott et al) that we have a quote trigger going on
	// during turnbased, don't do any AI
	if ( pSoldier->identity().profile() != NO_PROFILE && (pSoldier->identity().profile() == SERGEANT || pSoldier->identity().profile() == MIKE || pSoldier->identity().profile() == JOE) && (IsJa2TacticalCombatActive()) && (gfInTalkPanel || gfWaitingForTriggerTimer || !DialogueQueueIsEmpty() ) )
	{
		return;
	}

	// ATE: Did some changes here
	// DON'T rethink if we are determined to get somewhere....
	if ( pSoldier->aiBehavior().newSituation() == IS_NEW_SITUATION )
	{
		BOOLEAN fProcessNewSituation;

		// if this happens during an attack then do nothing... wait for the A.B.C.
		// to be reduced to 0 first -- CJC December 13th
		if ( GetJa2PendingTacticalCombatActions() > 0 )
		{
			fProcessNewSituation = FALSE;
		}
		else
		{
			fProcessNewSituation = TRUE;
		}

		if ( fProcessNewSituation )
		{
			if ( (pSoldier->status().flags() & SOLDIER_UNDERAICONTROL) && pSoldier->dialogue().quoteActionId() >= QUOTE_ACTION_ID_TRAVERSE_EAST &&
                    pSoldier->dialogue().quoteActionId() <= QUOTE_ACTION_ID_TRAVERSE_NORTH && !GridNoOnVisibleWorldTile( pSoldier->position().gridNo() ) )
			{
				// traversing offmap, ignore new situations
			}
			else if ( !pSoldier->dialogue().hasQuoteRecord() && !gTacticalStatus.fAutoBandageMode  )
			{
				// don't force, don't want escorted mercs reacting to new opponents, etc.
				// now we don't have AI controlled escorted mercs though - CJC
				DebugAI(AI_MSG_INFO, pSoldier, String("CancelAIAction: escorted merc"));
				CancelAIAction( pSoldier, FORCE );
				// zap any next action too
				if ( pSoldier->aiPlanning().action() != AI_ACTION_END_COWER_AND_MOVE )
				{
					pSoldier->aiPlanning().nextAction() = AI_ACTION_NONE;
				}
				DecideAlertStatus( pSoldier );
			}
			else
			{
				if ( pSoldier->dialogue().hasQuoteRecord() )
				{
					// make sure we're not using combat AI
					pSoldier->aiBehavior().alertStatus() = STATUS_GREEN;
				}
				pSoldier->aiBehavior().newSituation() = WAS_NEW_SITUATION;
			}
		}
	}
	else
	{
		// might have been in 'was' state; no longer so...
		pSoldier->aiBehavior().newSituation() = NOT_NEW_SITUATION;
	}

#ifdef TESTAI
	DebugMsg( TOPIC_JA2AI, DBG_LEVEL_3,String( ".... HANDLING AI FOR %d",pSoldier->identity().id()));
#endif

	/*********
	Start of new overall AI system
	********/

	if (gfTurnBasedAI)
	{
		if ( gfDedicatedServer )
			NoteDedicatedAiProgress( *pSoldier );
		time_t tCurrentTime = time(0);
		UINT32 uiShortDelay = 10;
		UINT32 uiDelay = (UINT32)gGameExternalOptions.gubDeadLockDelay;
		UINT32 uiTime = (UINT32)(tCurrentTime - gtTimeSinceMercAIStart);
		BOOLEAN fKeyPressed = _KeyDown(ESC);

		if ((uiTime > uiDelay || uiTime > uiShortDelay && fKeyPressed) && !gfUIInDeadlock)
		//if ( ( GetJA2Clock() - gTacticalStatus.uiTimeSinceMercAIStart	) > ( (UINT32)gGameExternalOptions.gubDeadLockDelay * 1000 ) && !gfUIInDeadlock )
		{
			// ATE: Display message that deadlock occured...
			LiveMessage( "Breaking Deadlock" );

			ScreenMsg(FONT_MCOLOR_LTRED, MSG_INTERFACE, L"Aborting AI deadlock for [%d] %s %s data %d", pSoldier->identity().id().i, pSoldier->GetName(), utf8_to_wstring(std::string(szAction[pSoldier->aiPlanning().action()])).c_str(), pSoldier->aiPlanning().actionData());
			DebugAI(String("Aborting AI deadlock for [%d] %s data %d", pSoldier->identity().id(), szAction[pSoldier->aiPlanning().action()], pSoldier->aiPlanning().actionData()));

#ifdef JA2TESTVERSION
			if (!gfDedicatedServer)
			{
				// Interactive Debug builds keep the actor available for inspection.
				gfUIInDeadlock = TRUE;
				DebugAI( String("DEADLOCK soldier %d action %s ABC %d", pSoldier->identity().id().i, gzActionStr[pSoldier->aiPlanning().action()], GetJa2PendingTacticalCombatActions() ) );
			}
			else
#endif
			{
				// A dedicated host has no local UI to release the Debug hold.
				// Use the normal native cancellation and next-actor handoff.
#ifdef JA2BETAVERSION
				ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_ERROR, L"Aborting AI deadlock for %d. Please sent DEBUG.TXT file and SAVE.", pSoldier->identity().id().i );
#endif
				if ( gfDedicatedServer )
					NoteDedicatedAiDeadlock( *pSoldier );
				EndAIDeadlock();
				if ( !(pSoldier->status().flags() & SOLDIER_UNDERAICONTROL) )
				{
					return;
				}
			}
		}
	}

	// We STILL do not want to issue new orders while an attack busy situation is going on.  This can happen, for example,
	// when a gun is fired in real-time and an enemy sees it.  Delay the AI until that action is done.
	if ( GetJa2PendingTacticalCombatActions() > 0 )
	{
		return;
	}

	if (pSoldier->aiPlanning().action() == AI_ACTION_NONE)
	{
		// being handled so turn off muzzle flash
		if ( pSoldier->renderState().muzzleFlashVisible() )
		{
			EndMuzzleFlash( pSoldier );
		}

		gubAICounter++;

        if(gfTurnBasedAI)
            TurnBasedHandleNPCAI(pSoldier);
        else
            RTHandleAI( pSoldier );
	}
	else
	{

		// an old action was in progress; continue it
		if (pSoldier->aiPlanning().action() >= FIRST_MOVEMENT_ACTION && pSoldier->aiPlanning().action() <= LAST_MOVEMENT_ACTION && !pSoldier->movement().delayed())
		{
			if (pSoldier->pathing().pathIndex() == pSoldier->pathing().pathSize())
			{
				INT8 bEscapeDirection = NOWHERE;

				if (!TileIsOutOfBounds(pSoldier->movement().absoluteDestination()))
				{
					if ( !ACTING_ON_SCHEDULE( pSoldier ) &&  SpacesAway( pSoldier->position().gridNo(), pSoldier->movement().absoluteDestination() ) < 4 )
					{
						// This is close enough... reached final destination for NPC system move
						if ( pSoldier->movement().absoluteDestination() != pSoldier->position().gridNo() )
						{
							// update NPC records to replace our final dest with this location
							ReplaceLocationInNPCDataFromProfileID( pSoldier->identity().profile(), pSoldier->movement().absoluteDestination(), pSoldier->position().gridNo() );
						}
						pSoldier->movement().absoluteDestination() = pSoldier->position().gridNo();
						// change action data so that we consider this our final destination below
						pSoldier->aiPlanning().actionData() = pSoldier->position().gridNo();
					}

					if ( pSoldier->movement().absoluteDestination() == pSoldier->position().gridNo() )
					{
						pSoldier->movement().absoluteDestination() = NOWHERE;

						if ( !ACTING_ON_SCHEDULE( pSoldier ) && pSoldier->dialogue().hasQuoteRecord() && pSoldier->dialogue().quoteActionId() == QUOTE_ACTION_ID_CHECKFORDEST )
						{
							NPCReachedDestination( pSoldier, FALSE );
							// wait just a little bit so the queue can be processed
							pSoldier->aiPlanning().nextAction() = AI_ACTION_WAIT;
							pSoldier->aiPlanning().nextActionData() = 500;

						}
						else if (pSoldier->dialogue().quoteActionId() >= QUOTE_ACTION_ID_TRAVERSE_EAST && pSoldier->dialogue().quoteActionId() <= QUOTE_ACTION_ID_TRAVERSE_NORTH)
						{
							HandleAITacticalTraversal( pSoldier );
							return;
						}
					}
					else
					{
						// make sure this guy is handled next frame!
						pSoldier->status().flags() |= AI_HANDLE_EVERY_FRAME;
					}
				}
				// for regular guys still have to check for leaving the map
				else if (pSoldier->dialogue().quoteActionId() >= QUOTE_ACTION_ID_TRAVERSE_EAST && pSoldier->dialogue().quoteActionId() <= QUOTE_ACTION_ID_TRAVERSE_NORTH &&
						GridNoOnEdgeOfMap(pSoldier->position().gridNo(), &bEscapeDirection) && EscapeDirectionIsValid(&bEscapeDirection))
				{
					HandleAITacticalTraversal( pSoldier );
					return;
				}

				// reached destination
#ifdef TESTAI
				DebugMsg( TOPIC_JA2AI, DBG_LEVEL_0, String("OPPONENT %d REACHES DEST - ACTION DONE",pSoldier->identity().id() ) );
#endif

				if ( pSoldier->position().gridNo() == pSoldier->pathing().finalDestinationGrid() )
				{
					if ( pSoldier->aiPlanning().action() == AI_ACTION_MOVE_TO_CLIMB )
					{
						// successfully moved to roof!

						if (IsActionAffordable(pSoldier, AI_ACTION_CLIMB_ROOF))
						{
							// set action to none and next action to climb roof so we do that next
							pSoldier->aiPlanning().action() = AI_ACTION_NONE;
							pSoldier->aiPlanning().nextAction() = AI_ACTION_CLIMB_ROOF;
						}

					}
				}

				ActionDone(pSoldier);
			}

			//*** TRICK- TAKE INTO ACCOUNT PAUSED FOR NO TIME ( FOR NOW )
			// sevenfm: check if we still have where to go and what to do
			if (pSoldier->aiPlanning().action() != AI_ACTION_NONE &&
				pSoldier->aiBehavior().newSituation() != IS_NEW_SITUATION &&
				!TileIsOutOfBounds(pSoldier->aiPlanning().actionData()) &&
				NewOKDestination(pSoldier, pSoldier->aiPlanning().actionData(), TRUE, pSoldier->position().level()))
			{
				if (pSoldier->movement().outOfActionPoints())
				{
					SoldierTriesToContinueAlongPath(pSoldier);
				}
				// ATE: Let's also test if we are in any stationary animation...
				else if ((gAnimControl[pSoldier->animationPlayback().state()].uiFlags & ANIM_STATIONARY))
				{
					// ATE: Put some ( MORE ) refinements on here....
					// If we are trying to open door, or jump fence  don't continue until done...
					if (!pSoldier->animationIntent().continuationMode() && !pSoldier->schedule().doorContinuationPending())
					{
						//ATE: just a few more.....
						// If we have ANY pending aninmation that is movement.....
						if (pSoldier->animationIntent().pendingAnimation() != NO_PENDING_ANIMATION && (gAnimControl[pSoldier->animationIntent().pendingAnimation()].uiFlags & ANIM_MOVING))
						{
							// Don't do anything, we're waiting on a pending animation....
						}
						else
						{
							// OK, we have a move to finish...
#ifdef TESTAI
							DebugMsg( TOPIC_JA2AI, DBG_LEVEL_0, String("GONNA TRY TO CONTINUE PATH FOR %d", pSoldier->identity().id() ) );
#endif
							SoldierTriesToContinueAlongPath(pSoldier);
						}
					}
				}
			}			
		}
		else if (pSoldier->aiPlanning().action() == AI_ACTION_CLIMB_ROOF && !pSoldier->aiPlanning().actionInProgress())
		{
			ActionDone(pSoldier);
		}
		else if (StealIsOver(*pSoldier))
		{
			if (pSoldier->pendingAction().action() == MERC_STEAL)
				pSoldier->pendingAction().clearAction();
			ActionDone(pSoldier);
		}
	}
	/*********
	End of new overall AI system
	********/
}

#define NOSCORE 99

void EndAIGuysTurn(
	TacticalActor *pSoldier,
	BOOLEAN fReplicateInterrupt )
{
	if (gfTurnBasedAI)
	{
		if (gTacticalStatus.uiFlags & PLAYER_TEAM_DEAD)
		{
			EndAITurn( fReplicateInterrupt );
			return;
		}

		// search for any player merc to say close call quote
		for ( SoldierID ubID = gTacticalStatus.Team[ gbPlayerNum ].bFirstID; ubID <= gTacticalStatus.Team[ gbPlayerNum ].bLastID; ++ubID )
		{
			TacticalActor *pMerc =
				GetJa2SoldierRepository().resolve(ubID.i);

			if ( OK_INSECTOR_MERC( pMerc ) )
			{
				if ( pMerc->suppression().closeCall() )
				{
					if ( !gTacticalStatus.fSomeoneHit && pMerc->combatResult().hitsThisTurn() == 0 && !pMerc->dialogue().hasSaidExtended(SOLDIER_QUOTE_SAID_EXT_CLOSE_CALL) && Random( 3 ) == 0 )
					{
						// say close call quote!
						TacticalCharacterDialogue( pMerc, QUOTE_CLOSE_CALL );
						pMerc->dialogue().markSaidExtended(SOLDIER_QUOTE_SAID_EXT_CLOSE_CALL);
					}
					pMerc->suppression().clearCloseCall();
				}
			}
		}
		gTacticalStatus.fSomeoneHit = FALSE;

		// if civ in civ group and hostile, try to change nearby guys to hostile
		if ( pSoldier->roster().civilianGroup() != NON_CIV_GROUP && !pSoldier->aiBehavior().neutral() )
		{

			if ( !(pSoldier->status().flags() & SOLDIER_BOXER)	|| !( gTacticalStatus.bBoxingState == PRE_BOXING || gTacticalStatus.bBoxingState == BOXING ) )
			{
				UINT8 ubFirstProfile;

				ubFirstProfile = CivilianGroupMembersChangeSidesWithinProximity( pSoldier );
				if ( ubFirstProfile != NO_PROFILE )
				{
					TriggerFriendWithHostileQuote( ubFirstProfile );
				}
			}
		}

		if ( gTacticalStatus.uiFlags & SHOW_ALL_ROOFS && ( IsJa2TacticalCombatActive() ) )
		{
			SetRenderFlags( RENDER_FLAG_FULL );
			gTacticalStatus.uiFlags &= (~SHOW_ALL_ROOFS );
			InvalidateWorldRedundency( );
		}

		// End this NPC's control, move to next dude
		EndRadioLocator( pSoldier->identity().id() );
		pSoldier->status().flags() &= ( ~SOLDIER_UNDERAICONTROL );
		pSoldier->movement().finishTurn();
		pSoldier->turnState().moved() = TRUE;
		pSoldier->aiBehavior().bypassToGreen() = FALSE;

#ifdef TESTAICONTROL
		if (!(gTacticalStatus.uiFlags & DEMOMODE))
			DebugAI( String("Ending control for %d", pSoldier->identity().id() ) );
#endif

		// find the next AI guy
		SoldierID ubID = RemoveFirstAIListEntry();
		if (ubID != NOBODY)
		{
			StartNPCAI(
				GetJa2SoldierRepository().resolve(ubID.i) );
			return;
		}

		// We are at the end, return control to next team
		DebugAI( String("Ending AI turn\n" ) );
		EndAITurn( fReplicateInterrupt );

	}
	else
	{
		// realtime
	}
}



void EndAIDeadlock(void)
{
	INT32 cnt;
	TacticalActor *pSoldier;
	INT8 bFound=FALSE;

	// ESCAPE ENEMY'S TURN

	// find enemy with problem and free him up...
	for (cnt = 0; cnt < MAXMERCS; cnt++)
	{
		pSoldier = GetJa2SoldierRepository().resolve(cnt);
		if ( pSoldier && pSoldier->roster().active() && pSoldier->roster().inSector() )
		{
			if (pSoldier->status().flags() & SOLDIER_UNDERAICONTROL)
			{
				CancelAIAction(pSoldier,FORCE);
#ifdef TESTAICONTROL
				if (gfTurnBasedAI)
				{
					DebugAI( String("Ending turn for %d because breaking deadlock", pSoldier->identity().id() ) );
				}
#endif
				// sevenfm: abort flanking
				if (TacticalActorAiBehavior::isFlanking(*pSoldier))
				{
					pSoldier->aiPlanning().finishFlank(MAX_FLANKS_RED + 1);
					DebugAI(AI_MSG_INFO, pSoldier, String("abort flanking, flank count = %d", pSoldier->aiPlanning().flankCount()));
				}

				DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String( "Number of bullets in the air is %ld", guiNumBullets ) );

				DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("Setting attack busy count to 0 from deadlock break" ) );
				ResetJa2TacticalCombatActions();

				EndAIGuysTurn(pSoldier);
				bFound = TRUE;
				break;
			}
		}
	}

	if (!bFound)
	{
		StartPlayerTeamTurn( TRUE, FALSE );
	}
}


void StartNPCAI(TacticalActor *pSoldier)
{

	BOOLEAN fInValidSoldier = FALSE;

	// Only the host should do this
#ifdef NETWORKED
	if(!gfAmIHost)
		return;
#endif
	////pSoldier->status().flags() |= SOLDIER_UNDERAICONTROL;
	//if (!(pSoldier->status().flags() & SOLDIER_PC))

	//{
	// The selected actor becomes the sole AI-controlled soldier.
	//}

	if (!is_networked || is_server)
		TacticalActorAiBehavior::setUnderControl(*pSoldier);


	pSoldier->movement().beginTurn();

	pSoldier->movementHistory().resetAiLoop();

	RefreshAI(pSoldier);

#ifdef TESTAICONTROL
	if (!(gTacticalStatus.uiFlags & DEMOMODE))
		DebugAI( String("Giving control to %d", pSoldier->identity().id() ) );
#endif

	gTacticalStatus.uiTimeSinceMercAIStart = GetJA2Clock();
	gtTimeSinceMercAIStart = time(0);

	DebugMsg( TOPIC_JA2AI, DBG_LEVEL_3 , "Clock set" );

	// important: if "fPausedAnimation" is TRUE, then we have to turn it off else
	// HandleSoldierAI() will not be called!

	if( pSoldier->status().flags() & SOLDIER_VEHICLE )
	{
		if ( GetNumberInVehicle(  pSoldier->vehicleState().tacticalVehicleId() ) == 0 )
		{
			fInValidSoldier = TRUE;
		}
	}

	// Locate to soldier
	// If we are not in an interrupt situation!
	if ( (IsJa2TacticalTurnBasedCombat()) && gubOutOfTurnPersons == 0 )
	{
		const CampaignNpcPolicy campaignNpcPolicy(
			GetGameContext().capabilities());
		if ( campaignNpcPolicy.runsMorrisHurtPlayerTurnHook() &&
			pSoldier->identity().profile() == MORRIS_UB &&
			gJa25SaveStruct.fMorrisToSayHurtPlayerQuoteNextTurn )
		{
			TriggerNPCRecord( MORRIS_UB, 6 );
		}

		if( ( ( pSoldier->awareness().visibility() != -1 && pSoldier->vitals().health()) || ( gTacticalStatus.uiFlags & SHOW_ALL_MERCS ) ) && ( fInValidSoldier == FALSE ) )
		{
			// If we are on a roof, set flag for rendering...
			if ( pSoldier->position().level() != 0 && ( IsJa2TacticalCombatActive() ) )
			{
				gTacticalStatus.uiFlags |= SHOW_ALL_ROOFS;
				SetRenderFlags( RENDER_FLAG_FULL );
				InvalidateWorldRedundency( );
			}


			//ATE: Changed to show locator

			// Skip locator for green friendly militia
			if ( !(pSoldier->roster().team() == MILITIA_TEAM && pSoldier->roster().side() == 0 && pSoldier->aiBehavior().alertStatus() == STATUS_GREEN) )
			{
				LocateSoldier( pSoldier->identity().id(), SETLOCATORFAST );
			}

			// try commenting this out altogether
			/*
			// so long as he's not a neutral civ or a militia friendly to the player
			if ( !(pSoldier->aiBehavior().neutral() || (pSoldier->roster().team() == MILITIA_TEAM && pSoldier->roster().side() == 0) ) )
			{
			PauseAITemporarily();
			}
			*/
		}

		UpdateEnemyUIBar( );

	}

	// Remove deadlock message
	DebugMsg( TOPIC_JA2AI, DBG_LEVEL_3 , "About to remove deadlock message" );
	EndDeadlockMsg( );
	DebugMsg( TOPIC_JA2AI, DBG_LEVEL_3 , "About to decide alert status" );
	DecideAlertStatus( pSoldier );
	DebugMsg( TOPIC_JA2AI, DBG_LEVEL_3 , "Alert status decided - startnpcai done" );
}



BOOLEAN DestNotSpokenFor(TacticalActor *pSoldier, INT32 sGridNo)
{
	TacticalActor *pOurTeam;
	SoldierID cnt = gTacticalStatus.Team[pSoldier->roster().team()].bFirstID;

	// make a list of all of our team's mercs
	for ( ; cnt <= gTacticalStatus.Team[pSoldier->roster().team()].bLastID; ++cnt )
	{
		pOurTeam = GetJa2SoldierRepository().resolve(cnt.i);
		if ( pOurTeam && pOurTeam->roster().active() )
		{
			if (pOurTeam->position().gridNo() == sGridNo || pOurTeam->aiPlanning().actionData() == sGridNo)
				return(FALSE);
		}
	}

	return(TRUE);	// dest is free to go to...
}


INT32 FindAdjacentSpotBeside(TacticalActor *pSoldier, INT32 sGridNo)
{
	INT32 cnt;
	INT16 mods[4] = {-1, (INT16)-WORLD_COLS, 1, (INT16)WORLD_COLS};
	INT32 sTempGridNo = NOWHERE, sCheapestDest = MAX_MAP_POS;
	INT16 sCheapestCost=500, sMovementCost;

	for (cnt=0; cnt < 4; cnt++)
	{
		sTempGridNo = sGridNo + mods[cnt];
		if (!OutOfBounds(sGridNo,sTempGridNo))
		{
			if (NewOKDestination(pSoldier,sTempGridNo,PEOPLETOO, pSoldier->position().level() ) && DestNotSpokenFor(pSoldier,sTempGridNo))
			{
				sMovementCost = PlotPath(pSoldier,sTempGridNo,FALSE,FALSE,FALSE,WALKING,FALSE,FALSE,0);
				if (sMovementCost < sCheapestCost)
				{
					sCheapestCost	= sMovementCost;
					sCheapestDest = sTempGridNo;
				}

			}
		}

	}

	return(sCheapestDest);
}

SoldierID GetMostThreateningOpponent( TacticalActor *pSoldier )
{
	UINT32			uiLoop;
	INT32			iThreatVal,iMinThreat = 30000;
	TacticalActor		*pTargetSoldier;
	SoldierID		ubTargetSoldier = NOBODY;

	// Loop through all mercs

	for (uiLoop = 0; uiLoop < Ja2ActiveTacticalActorSlotCount(); uiLoop++)
	{
		pTargetSoldier = ResolveJa2ActiveTacticalActorSlot(uiLoop);

		if (!pTargetSoldier)
		{
			continue;
		}

		// if this soldier is on same team as me, skip him
		if (pTargetSoldier->roster().team() == pSoldier->roster().team() || pTargetSoldier->roster().side() == pSoldier->roster().side())
		{
			continue;
		}

		// if potential opponent is dead, skip him
		if (!pTargetSoldier->vitals().health())
		{
			continue;
		}

		if (pSoldier->awareness().opponentKnowledge()[pTargetSoldier->identity().id()] != SEEN_CURRENTLY)
			continue;

		// Special stuff for Carmen the bounty hunter
		if (pSoldier->aiBehavior().attitude() == ATTACKSLAYONLY &&
			!CampaignMercenaryPolicy(GetGameContext().capabilities()).isProfile(
				pTargetSoldier->identity().profile(),
				CampaignProfileCode::Role::Slay))
		{
			continue;  // next opponent
		}

		iThreatVal = CalcManThreatValue(pTargetSoldier, pSoldier->position().gridNo(), TRUE, pSoldier);
		if (iThreatVal < iMinThreat)
		{
			iMinThreat			= iThreatVal;
			ubTargetSoldier	= pTargetSoldier->identity().id();
		}

	}

	return( ubTargetSoldier );
}



void FreeUpNPCFromPendingAction( 	TacticalActor *pSoldier )
{
	if ( pSoldier )
	{
		if ( pSoldier->aiPlanning().action() == AI_ACTION_PENDING_ACTION
			|| pSoldier->aiPlanning().action() == AI_ACTION_OPEN_OR_CLOSE_DOOR
			|| pSoldier->aiPlanning().action() == AI_ACTION_CREATURE_CALL
			|| pSoldier->aiPlanning().action() == AI_ACTION_YELLOW_ALERT
			|| pSoldier->aiPlanning().action() == AI_ACTION_RED_ALERT
			|| pSoldier->aiPlanning().action() == AI_ACTION_UNLOCK_DOOR
			|| pSoldier->aiPlanning().action() == AI_ACTION_PULL_TRIGGER
			|| pSoldier->aiPlanning().action() == AI_ACTION_LOCK_DOOR	)
		{
			if ( pSoldier->identity().profile() != NO_PROFILE )
			{
				if ( pSoldier->dialogue().quoteRecord() == NPC_ACTION_KYLE_GETS_MONEY )
				{
					// Kyle after getting money
					pSoldier->dialogue().quoteRecord() = 0;
					TriggerNPCRecord( KYLE, 11 );
				}
				else if (pSoldier->animationPlayback().state() == END_OPENSTRUCT)
				{
					TriggerNPCWithGivenApproach( pSoldier->identity().profile(), APPROACH_DONE_OPEN_STRUCTURE, TRUE );
					//TriggerNPCWithGivenApproach( pSoldier->identity().profile(), APPROACH_DONE_OPEN_STRUCTURE, FALSE );
				}
				else if (pSoldier->animationPlayback().state() == PICKUP_ITEM || pSoldier->animationPlayback().state() == ADJACENT_GET_ITEM || pSoldier->animationPlayback().state() == ADJACENT_GET_ITEM_CROUCHED )
				{
					TriggerNPCWithGivenApproach( pSoldier->identity().profile(), APPROACH_DONE_GET_ITEM, TRUE );
				}
			}
			ActionDone(pSoldier);
		}
	}
}

void FreeUpNPCFromAttacking(SoldierID ubID)
{
	TacticalActor* soldier =
		GetJa2SoldierRepository().resolve(ubID.i);
	if ( !soldier )
		return;
	ActionDone(soldier);
	soldier->pathing().needsLook() = TRUE;
}

void FreeUpNPCFromLoweringGun( TacticalActor *pSoldier )
{
	if ( pSoldier && pSoldier->aiPlanning().action() == AI_ACTION_LOWER_GUN )
	{
		ActionDone(pSoldier);
	}
}

void FreeUpNPCFromTurning(TacticalActor *pSoldier, INT8 bLook)
{

	// if NPC is in the process of changing facing, mark him as being done!
	if ((pSoldier->aiPlanning().action() == AI_ACTION_CHANGE_FACING) && pSoldier->aiPlanning().actionInProgress())
	{
#ifdef TESTAI
		DebugMsg( TOPIC_JA2AI, DBG_LEVEL_3,
			String("FREEUPNPCFROMTURNING: our action %d, desdir %d dir %d",pSoldier->aiPlanning().action(),pSoldier->pathing().desiredDirection(),pSoldier->position().direction()) );
#endif


		ActionDone(pSoldier);

		if ( bLook )
		{
			//HandleSight(pSoldier,SIGHT_LOOK | SIGHT_RADIO); // no interrupt possible
		}

	}
}


void FreeUpNPCFromStanceChange(TacticalActor *pSoldier )
{
	// are we/were we doing something?
	if (pSoldier->aiPlanning().actionInProgress())
	{
		// check and see if we were changing stance
		if (pSoldier->aiPlanning().action() == AI_ACTION_CHANGE_STANCE || pSoldier->aiPlanning().action() == AI_ACTION_COWER || pSoldier->aiPlanning().action() == AI_ACTION_STOP_COWERING)
		{
			// yes we were - are we finished?
			if ( gAnimControl[ pSoldier->animationPlayback().state() ].ubHeight == pSoldier->aiPlanning().actionData() )
			{
				// yes! Free us up to do other fun things
				ActionDone(pSoldier);
			}
		}
	}
}

void FreeUpNPCFromRoofClimb(TacticalActor *pSoldier )
{
	// are we/were we doing something?
	if (pSoldier->aiPlanning().actionInProgress())
	{
		// check and see if we were climbing
		if (pSoldier->aiPlanning().action() == AI_ACTION_CLIMB_ROOF)
		{
			// yes! Free us up to do other fun things
			ActionDone(
				pSoldier,
				pSoldier->runtime().traversal.
					consumeRoofCompletionReplication());
		}
	}
}




void ActionDone(TacticalActor *pSoldier, BOOLEAN fReplicateStop)
{
	if (pSoldier->runtime().worldObject.active())
		fReplicateStop = pSoldier->runtime().worldObject.
			consumeActorActionCompletionReplication(fReplicateStop);
	// if an action is currently selected
	if (pSoldier->aiPlanning().action() != AI_ACTION_NONE)
	{
		if (pSoldier->status().flags() & SOLDIER_MONSTER)
		{
#ifdef TESTAI
			DebugMsg( TOPIC_JA2AI, DBG_LEVEL_3,
				String("Cancelling actiondone: our action %d, desdir %d dir %d",pSoldier->aiPlanning().action(),pSoldier->pathing().desiredDirection(),pSoldier->position().direction()) );
#endif
		}

		// Historical recovery experiment: resetting pending combat work here
		// would hide a lifecycle bug, so the runtime owner is left untouched.
		//if ( GetJa2PendingTacticalCombatActions() )
		//{
		//	ResetJa2TacticalCombatActions();
		//	DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String( "Setting attack busy count to 0 due to Action Done" ) );
		//	pSoldier->fireControl().bulletsLeft() = 0;
		//}

		// cancel any turning & movement by making current settings desired ones
		pSoldier->pathing().finalDestinationGrid()	= pSoldier->position().gridNo();

		if ( !pSoldier->movement().outOfActionPoints() )
		{
			(void)TacticalActorRouteExecution::stopAt(*pSoldier, pSoldier->position().gridNo(), pSoldier->position().direction() );
			(void)TacticalActorRouteExecution::setOutOfActionPoints(
				*pSoldier, false, fReplicateStop != FALSE );
		}

		//Lalien: moved later in ExecuteAction() case AI_ACTION_RAISE_GUN:
		//AXP 23.03.2007: Sniper deadlock fix
		//if ( pSoldier->aiBehavior().orders() == SNIPER && pSoldier->aiPlanning().action() == AI_ACTION_RAISE_GUN && pSoldier->aiPlanning().lastAction() == AI_ACTION_RAISE_GUN)
		//{
		//	pSoldier->aiPlanning().nextAction() = AI_ACTION_END_TURN;
		//}

		// cancel current action
		pSoldier->aiPlanning().lastAction()		= pSoldier->aiPlanning().action();
		pSoldier->aiPlanning().action()			= AI_ACTION_NONE;
		pSoldier->aiPlanning().actionData()		= NOWHERE;
		pSoldier->aiPlanning().actionInProgress()	= FALSE;
		pSoldier->movement().clearDelay();

		/*
		if ( pSoldier->aiPlanning().lastAction() == AI_ACTION_CHANGE_STANCE || pSoldier->aiPlanning().lastAction() == AI_ACTION_COWER || pSoldier->aiPlanning().lastAction() == AI_ACTION_STOP_COWERING )
		{
		(void)TacticalActorRouteExecution::settleIntoStationaryStance(*pSoldier);
		}
		*/

		if ( pSoldier->aiPlanning().lastAction() == AI_ACTION_RAISE_GUN )
		{
			HandleSight( pSoldier, SIGHT_LOOK );
		}

		// make sure pathStored is not left TRUE by accident.
		// This is possible if we decide on an action that we have no points for
		// (but which set pathStored).  The action is retained until next turn,
		// although NewDest isn't called.  A newSit. could cancel it before then!
		pSoldier->pathing().stored() = FALSE;
	}

	if (pSoldier->status().flags() & SOLDIER_DEAD)
	{
		// The last action killed the soldier (stepped on a mine, detonated a LAW too close, etc)
		EndAIGuysTurn( pSoldier, fReplicateStop );
	}
}


// ////////////////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////////////////

//	O L D    D G    A I    C O D E

// ////////////////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////////////////
// ////////////////////////////////////////////////////////////////////////////////////


// GLOBALS:

UINT8 SkipCoverCheck = FALSE;
THREATTYPE Threat[MAXMERCS];

// threat percentage is based on the certainty of opponent knowledge:
// opplist value:        -4  -3  -2  -1 SEEN  1    2   3   4   5
int ThreatPercent[10] = { 20, 40, 60, 80, 25, 100, 90, 75, 60, 45 };



void NPCDoesAct(TacticalActor *pSoldier)
{
	DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"NPCDoesAct");

	// if the action is visible and we're in a hidden turnbased mode, go to turnbased
	if (IsJa2TacticalTurnBased() && !(IsJa2TacticalCombatActive()) && (pSoldier->aiPlanning().action() == AI_ACTION_FIRE_GUN || pSoldier->aiPlanning().action() == AI_ACTION_TOSS_PROJECTILE || pSoldier->aiPlanning().action() == AI_ACTION_KNIFE_MOVE || pSoldier->aiPlanning().action() == AI_ACTION_KNIFE_STAB || pSoldier->aiPlanning().action() == AI_ACTION_THROW_KNIFE) )
	{
		DisplayHiddenTurnbased( pSoldier );
	}

	if (gfHiddenInterrupt)
	{
		DisplayHiddenInterrupt( pSoldier );
	}
	//StartInterruptVisually(pSoldier->identity().id());
	// *** IAN deleted lots of interrupt related code here to simplify JA2	development

	// CJC Feb 18 99: make sure that soldier is not in the middle of a turn due to visual crap to make enemies
	// face and point their guns at us
	if ( pSoldier->pathing().desiredDirection() != pSoldier->position().direction() )
	{
		pSoldier->pathing().desiredDirection() = pSoldier->position().direction();
	}

	DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"NPCDoesAct done");
}



void NPCDoesNothing(TacticalActor *pSoldier)
{
	// NPC, for whatever reason, did/could not start an action, so end his turn
	//pSoldier->moved = TRUE;
#ifdef TESTAICONTROL
	if (gfTurnBasedAI)
	{
		DebugAI( String("Ending turn for %d because doing no-action", pSoldier->identity().id() ) );
	}
#endif
	EndAIGuysTurn(pSoldier);
	// *** IAN deleted lots of interrupt related code here to simplify JA2	development
}


extern BOOLEAN AreInMeanwhile();

void CancelAIAction(TacticalActor *pSoldier, UINT8 ubForce)
{
#ifdef DEBUGDECISIONS
	if (SkipCoverCheck)
	{
		STR tempstr;
		sprintf( tempstr, "CancelAIAction: SkipCoverCheck turned OFF\n",0 );
		DebugAI (tempstr);
	}
#endif

	DebugAI(AI_MSG_INFO, pSoldier, String("CancelAIAction"));

	// re-enable cover checking, something is new or something strange happened
	if (!TANK(pSoldier) || gGameExternalOptions.fEnemyTanksCanMoveInTactical)
		SkipCoverCheck = FALSE;

	// turn off new situation flag to stop this from repeating all the time!
	if (pSoldier->aiBehavior().newSituation() == IS_NEW_SITUATION)
	{
		pSoldier->aiBehavior().newSituation() = WAS_NEW_SITUATION;
	}

	// NPCs getting escorted do NOT react to new situations, unless forced!
	if (pSoldier->aiBehavior().underEscort() && !ubForce)
		return;

	// turn off RED/YELLOW status "bypass to Green", to re-check all actions
	pSoldier->aiBehavior().bypassToGreen() = FALSE;

	ActionDone(pSoldier);

	// sevenfm: reset next action
	/*if(!AreInMeanwhile())
	{
		pSoldier->aiPlanning().nextAction() = AI_ACTION_NONE;
		pSoldier->aiPlanning().nextActionData() = 0;
		pSoldier->aiPlanning().nextTargetLevel() = 0;
		pSoldier->pendingAction().nextSpecialData() = 0;
	}*/	
}


INT16 ActionInProgress(TacticalActor *pSoldier)
{
	// if NPC has a desired destination, but isn't currently going there	
	if ((!TileIsOutOfBounds(pSoldier->pathing().finalDestinationGrid())) && (pSoldier->pathing().destinationGrid() != pSoldier->pathing().finalDestinationGrid()))
	{
		// return success (TRUE) if we successfully resume the movement
		return(TryToResumeMovement(pSoldier,pSoldier->pathing().finalDestinationGrid()));
	}


	// this here should never happen, but it seems to (turns sometimes hang!)
	if ((pSoldier->aiPlanning().action() == AI_ACTION_CHANGE_FACING) && (pSoldier->pathing().desiredDirection() != pSoldier->aiPlanning().actionData()))
	{
#ifdef TESTVERSION
		PopMessage("ActionInProgress: WARNING - CONTINUING FACING CHANGE...");
#endif

		// don't try to pay any more APs for this, it was paid for once already!
		pSoldier->pathing().desiredDirection() = (INT8) pSoldier->aiPlanning().actionData();   // turn to face direction in actionData
		return(TRUE);
	}


	// needs more time to complete action
	return(TRUE);
}

void TurnBasedHandleNPCAI(TacticalActor *pSoldier)
{
	// added by Flugente: static pointers, used to break out of an endless circles (currently only used for zombie AI)
	static TacticalActor* pLastDecisionSoldier = NULL;
	static INT16	lastdecisioncount = 0;

	// simple solution to prevent an endless clock: remember the last soldier that decided an action. If its the same one, increase the counter.
	// if counter is high enough, end this guy's turn
	if ( pSoldier == pLastDecisionSoldier )
	{
		// we will only end our turn this way if this function was called over 100 times with same soldier without ending a turn.
		// so many actions in a single turn smell of an endless clock. 
		// If we end a turn normally, the counter will be set back to 0, so this wont be a problem if you have a single soldier left for multiple turns
		if ( lastdecisioncount >= 100 )
		{
			// zombie is done doing harm...
			EndAIGuysTurn( pSoldier);
			lastdecisioncount = 0;
			return ;
		}
		else
		++lastdecisioncount;
	}
	else
	{
		pLastDecisionSoldier = pSoldier;
		lastdecisioncount = 0;
	}

	// yikes, this shouldn't occur! we should be trying to finish our move!
	// pSoldier->movement().setOutOfActionPoints(false);

	// Flugente: pows don't do anything
	if ( pSoldier->featureFlags().primaryFlags() & SOLDIER_POW || pSoldier->skillState().cooldown(SOLDIER_COOLDOWN_CRYO) )
	{
		EndAIGuysTurn( pSoldier);
		return;
	}
	
	// Flugente: if we are distracted by chatting and not alert, do nothing
	if ( pSoldier->interaction().chatting() )
	{
		if ( pSoldier->aiBehavior().alertStatus() < STATUS_RED )
		{
			EndAIGuysTurn( pSoldier );
			return;
		}
		else
		{
			(void)TacticalActorInteractions::stopChatting(*pSoldier);
		}
	}

	if ((pSoldier->aiPlanning().action() != AI_ACTION_NONE) && pSoldier->aiPlanning().actionInProgress())
	{
		// if action should remain in progress
		if (ActionInProgress(pSoldier))
		{
#ifdef DEBUGBUSY
			AINumMessage("Busy with action, skipping guy#",pSoldier->identity().id());
#endif

			// let it continue
			return;
		}
	}


#ifdef DEBUGDECISIONS
	STR tempstr;
	sprintf( tempstr, "HandleManAI - DECIDING for guynum %d(%s) at gridno %d, APs %d\n",
		pSoldier->identity().id(),pSoldier->identity().name(),pSoldier->position().gridNo(),pSoldier->actionPoints().current() );
	DebugAI ( tempstr );
#endif


	// if man has nothing to do
	if (pSoldier->aiPlanning().action() == AI_ACTION_NONE)
	{
		// make sure this flag is turned off (it already should be!)
		pSoldier->aiPlanning().actionInProgress() = FALSE;

		// Since we're NEVER going to "continue" along an old path at this point,
		// then it would be nice place to reinitialize "pathStored" flag for
		// insurance purposes.
		//
		// The "pathStored" variable controls whether it's necessary to call
		// findNewPath() after you've called NewDest(). Since the AI calls
		// findNewPath() itself, a speed gain can be obtained by avoiding
		// redundancy.
		//
		// The "normal" way for pathStored to be reset is inside
		// SetNewCourse() [which gets called after NewDest()].
		//
		// The only reason we would NEED to reinitialize it here is if I've
		// incorrectly set pathStored to TRUE in a process that doesn't end up
		// calling NewDest()
		pSoldier->pathing().stored() = FALSE;

		// decide on the next action
		if (pSoldier->aiPlanning().nextAction() != AI_ACTION_NONE)
		{
			// do the next thing we have to do...
			if ( pSoldier->aiPlanning().nextAction() == AI_ACTION_END_COWER_AND_MOVE )
			{
				if ( pSoldier->status().flags() & SOLDIER_COWERING )
				{
					pSoldier->aiPlanning().action() = AI_ACTION_STOP_COWERING;
					pSoldier->aiPlanning().actionData() = ANIM_STAND;
				}
				else if ( gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight < ANIM_STAND )
				{
					// stand up!
					pSoldier->aiPlanning().action() = AI_ACTION_CHANGE_STANCE;
					pSoldier->aiPlanning().actionData() = ANIM_STAND;
				}
				else
				{
					pSoldier->aiPlanning().action() = AI_ACTION_NONE;
				}
				if ( pSoldier->position().gridNo() == pSoldier->aiPlanning().nextActionData() )
				{
					// no need to walk after this
					pSoldier->aiPlanning().nextAction() = AI_ACTION_NONE;
					pSoldier->aiPlanning().nextActionData() = NOWHERE;
				}
				else
				{
					pSoldier->aiPlanning().nextAction() = AI_ACTION_WALK;
					// leave next-action-data as is since that's where we want to go
				}
			}
			else
			{
				pSoldier->aiPlanning().action() = pSoldier->aiPlanning().nextAction();
				pSoldier->aiPlanning().actionData() = pSoldier->aiPlanning().nextActionData();
				pSoldier->targeting().level() = pSoldier->aiPlanning().nextTargetLevel();
				pSoldier->aiPlanning().nextAction() = AI_ACTION_NONE;
				pSoldier->aiPlanning().nextActionData() = 0;
				pSoldier->aiPlanning().nextTargetLevel() = 0;
			}
			if (pSoldier->aiPlanning().action() == AI_ACTION_PICKUP_ITEM)
			{
				// the item pool index was stored in the special data field
				pSoldier->pendingAction().primaryData() = pSoldier->pendingAction().nextSpecialData();
			}
		}		
		else if (!TileIsOutOfBounds(pSoldier->movement().absoluteDestination()))
		{
			if ( ACTING_ON_SCHEDULE( pSoldier ) )
			{
				pSoldier->aiPlanning().action() = AI_ACTION_SCHEDULE_MOVE;
			}
			else
			{
				pSoldier->aiPlanning().action() = AI_ACTION_WALK;
			}
			pSoldier->aiPlanning().actionData() = pSoldier->movement().absoluteDestination();
		}
		else
		{
			// sevenfm: clear next action data before making decisions
			pSoldier->aiPlanning().nextAction() = AI_ACTION_NONE;
			pSoldier->aiPlanning().nextActionData() = 0;
			pSoldier->aiPlanning().nextTargetLevel() = 0;
			pSoldier->pendingAction().nextSpecialData() = 0;

			if (!(gTacticalStatus.uiFlags & ENGAGED_IN_CONV))
			{
				if(!pSoldier->aiPlan().hasPlan()) // if the Soldier has no plan, create one
				{
					AI::tactical::AIInputData ai_input;
					AI::tactical::PlanFactoryLibrary* plan_lib(AI::tactical::PlanFactoryLibrary::instance());
					const INT16 planIndex =
						pSoldier->aiPlanning().ensurePlanIndex(pSoldier->roster().team() + 1);
					pSoldier->aiPlan().adopt(
						plan_lib->create_plan(planIndex, pSoldier, ai_input));
				}
				AI::tactical::PlanInputData plan_input(true, gTacticalStatus);
				pSoldier->aiPlan().execute(plan_input);
			}
		}

		if (pSoldier->aiPlanning().action() == AI_ACTION_ABSOLUTELY_NONE)
		{
			pSoldier->aiPlanning().action() = AI_ACTION_NONE;
		}

		// if he chose to continue doing nothing
		if (pSoldier->aiPlanning().action() == AI_ACTION_NONE)
		{
#ifdef RECORDNET
			fprintf(NetDebugFile,"\tMOVED BECOMING TRUE: Chose to do nothing, guynum %d\n",pSoldier->identity().id());
#endif

			DebugMsg (TOPIC_JA2AI,DBG_LEVEL_3,"NPC has no action assigned");
			NPCDoesNothing(pSoldier);  // sets pSoldier->moved to TRUE
			return;
		}
		// to get here, we MUST have an action selected, but not in progress...
		// see if we can afford to do this action
		if (IsActionAffordable(pSoldier))
		{
			NPCDoesAct(pSoldier);

			// perform the chosen action
			pSoldier->aiPlanning().actionInProgress() = ExecuteAction(pSoldier); // if started, mark us as busy
			
			if ( !pSoldier->aiPlanning().actionInProgress() && !TileIsOutOfBounds(pSoldier->movement().absoluteDestination()))
			{
				// turn based... abort this guy's turn
				EndAIGuysTurn( pSoldier );
				lastdecisioncount = 0;
			}
		}
		else
		{
#ifdef DEBUGDECISIONS
			AINumMessage("HandleManAI - Not enough APs, skipping guy#",pSoldier->identity().id());
#endif
			HaltMoveForSoldierOutOfPoints( pSoldier);
			return;
		}
	}
}


void RefreshAI(TacticalActor *pSoldier)
{
	// produce our own private "mine map" so we can avoid the ones we can detect
	// MarkDetectableMines(pSoldier);

	// whether last attack hit or not doesn't matter once control has been lost
	pSoldier->combatResult().lastAttackHit() = FALSE;

	// get an up-to-date alert status for this guy
	DecideAlertStatus(pSoldier);

	if (pSoldier->aiBehavior().alertStatus() == STATUS_YELLOW)
	{
		SkipCoverCheck = FALSE;
		DebugAI(AI_MSG_INFO, pSoldier, String("RefreshAI: disable SkipCoverCheck in yellow AI"));
	}
	if (!gGameExternalOptions.fEnemyTanksCanMoveInTactical && ARMED_VEHICLE(pSoldier))//dnl ch64 290813 tanks don't have move animations
	{
		SkipCoverCheck = TRUE;
		DebugAI(AI_MSG_INFO, pSoldier, String("RefreshAI: enable SkipCoverCheck for armed vehicle"));
	}

	// if he's in battle or knows opponents are here
	if (gfTurnBasedAI)
	{
		if ((pSoldier->aiBehavior().alertStatus() == STATUS_BLACK) || (pSoldier->aiBehavior().alertStatus() == STATUS_RED))
		{
			// always freshly rethink things at start of his turn
			pSoldier->aiBehavior().newSituation() = IS_NEW_SITUATION;
		}
		else
		{
			// make sure any paths stored during out last AI decision but not reacted
			// to (probably due to lack of APs) get re-tested by the ExecuteAction()
			// function in AI, since the destination may no longer be legal now!
			pSoldier->pathing().stored() = FALSE;

			// if not currently engaged, or even alerted
			// take a quick look around to see if any friends seem to be in trouble
			ManChecksOnFriends(pSoldier);

			// allow stationary GREEN Civilians to turn again at least 1/turn!
		}
		pSoldier->aiPlanning().lastAction() = AI_ACTION_NONE;

	}
}


void AIDecideRadioAnimation( TacticalActor *pSoldier )
{
	if ( pSoldier->identity().bodyType() != REGMALE && pSoldier->identity().bodyType() != BIGMALE )
	{
		// no animation available
		ActionDone( pSoldier );
		return;
	}

	if ( PTR_CIVILIAN && pSoldier->roster().civilianGroup() != KINGPIN_CIV_GROUP )
	{
		// don't play anim
		ActionDone( pSoldier );
		return;
	}

	// sevenfm: no radio animation for invisible soldiers
	if (pSoldier->awareness().visibility() == FALSE)
	{
		// don't play animation
		ActionDone(pSoldier);
		return;
	}

	// sevenfm: no radio animation in water
	if (Water(pSoldier->position().gridNo(), pSoldier->position().level()))
	{
		// don't play animation
		ActionDone(pSoldier);
		return;
	}

	// sevenfm: only allow radio animation on initial red alert
	if (gTacticalStatus.Team[pSoldier->roster().team()].bAwareOfOpposition ||
		TacticalActorRadio::sectorJammed())
	{
		// don't play animation
		ActionDone(pSoldier);
		return;
	}

	switch( gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight )
	{
	case ANIM_STAND:

		TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  AI_RADIO, 0 , FALSE );
		break;

	case ANIM_CROUCH:

		TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  AI_CR_RADIO, 0 , FALSE );
		break;

	case ANIM_PRONE:

		ActionDone( pSoldier );
		break;
	}
}

UINT32 GetTankCannonIndex()
{
	for ( UINT32 i = 0; i < gMAXITEMS_READ; ++i )
	{
		if (ItemIsCannon(i))
		{
			return Item[i].uiIndex;
		}
	}

	return 0;
}



INT8 ExecuteAction(TacticalActor *pSoldier)
{
	INT32 iRetCode;
	//NumMessage("ExecuteAction - Guy#",pSoldier->identity().id());
	//ScreenMsg(FONT_MCOLOR_LTRED, MSG_INTERFACE, L"Execute action: [%d] %s %s data %d", pSoldier->identity().id(), pSoldier->GetName(), utf8_to_wstring(std::string(szAction[pSoldier->aiPlanning().action()])), pSoldier->aiPlanning().actionData());

	// in most cases, merc will change location, or may cause damage to opponents,
	// so a new cover check will be necessary.  Exceptions handled individually.
	if ( gGameExternalOptions.fEnemyTanksCanMoveInTactical || !ARMED_VEHICLE( pSoldier ) || !ENEMYROBOT( pSoldier ) )//dnl ch64 290813
		SkipCoverCheck = FALSE;

	// reset this field, too
	pSoldier->combatResult().lastAttackHit() = FALSE;

	// WANNE.TANK: Choose cannon or rocket
	UINT16 usHandItem = pSoldier->inventory()[HANDPOS].usItem;

	INT8 bSlot;
	SoldierID usSoldierIndex; // added by SANDRO

#ifdef TESTAICONTROL
	if (gfTurnBasedAI || gTacticalStatus.fAutoBandageMode)
	{
		DebugAI( String( "%d does %s (a.d. %d) in %d with %d APs left", pSoldier->identity().id(), gzActionStr[pSoldier->aiPlanning().action()], pSoldier->aiPlanning().actionData(), pSoldier->position().gridNo(), pSoldier->actionPoints().current() ) );
	}
#endif

	DebugAI( String( "%d does %s (a.d. %d) at time %lu", pSoldier->identity().id(), gzActionStr[pSoldier->aiPlanning().action()], pSoldier->aiPlanning().actionData(), GetJA2Clock() ) );

	// 0verhaul:  The decideaction stage does so many path plots and overrides that
	// relying on a stored path from there is a bad idea.
	pSoldier->pathing().clearRoute();

	// sevenfm: update fast forward mode
	UpdateFastForwardMode(pSoldier, pSoldier->aiPlanning().action());

	switch (pSoldier->aiPlanning().action())
    {
        case AI_ACTION_NONE:                  // maintain current position & facing
            // do nothing
            break;

        case AI_ACTION_WAIT:									 // hold AI_ACTION_NONE for a specified time
            if (gfTurnBasedAI)
            {
                // probably an action set as a next-action in the realtime prior to combat
                // do nothing
            }
            else
            {
                pSoldier->timing().start(SoldierTimingComponent::Timer::Ai, pSoldier->aiPlanning().actionData());
                if (pSoldier->identity().profile() != NO_PROFILE)
                {
                    //DebugMsg( TOPIC_JA2, DBG_LEVEL_0, String( "%s waiting %d from %d", pSoldier->identity().name(), pSoldier->timing().counter(SoldierTimingComponent::Timer::Ai), GetJA2Clock() ) );
                }
            }
            ActionDone( pSoldier );
            break;

        case AI_ACTION_CHANGE_FACING:         // turn this way & that to look
            // as long as we don't see anyone new, cover won't have changed
            // if we see someone new, it will cause a new situation & remove this
            // 0verhaul:  If turning and not moving, set the final destination to the current position
            pSoldier->pathing().finalDestinationGrid() = pSoldier->position().gridNo();
            SkipCoverCheck = TRUE;

#ifdef DEBUGDECISIONS
            STR tempstr;
            sprintf( tempstr, "ExecuteAction: SkipCoverCheck ON\n" );
            DebugAI (tempstr);
#endif
			if (!TryDispatchSystemSetFacingCommand(
					GetJa2TacticalEntityId(*pSoldier),
					static_cast<UINT8>(
						pSoldier->aiPlanning().actionData())).accepted())
			{
				ActionDone(pSoldier);
				return FALSE;
			}
            // now we'll have to wait for the turning to finish; no need to call TurnSoldier here
            break;

        case AI_ACTION_PICKUP_ITEM:					 // grab something!
            SoldierPickupItem( pSoldier, pSoldier->pendingAction().primaryData(), pSoldier->aiPlanning().actionData(), 0 );
            break;

        case AI_ACTION_DROP_ITEM:					 // drop item in hand
            //CHRISL: If we have a weapon in both hands, we need to drop the weapon that isn't usable
            if(pSoldier->inventory()[HANDPOS].fFlags & OBJECT_AI_UNUSABLE)
            {
                SoldierDropItem( pSoldier, &(pSoldier->inventory()[HANDPOS]) );
                DeleteObj( &(pSoldier->inventory()[HANDPOS]) );
            }
            if(pSoldier->inventory()[SECONDHANDPOS].exists() == true && Item[pSoldier->inventory()[SECONDHANDPOS].usItem].usItemClass == IC_GUN && pSoldier->inventory()[SECONDHANDPOS].fFlags & OBJECT_AI_UNUSABLE)
            {
                SoldierDropItem( pSoldier, &(pSoldier->inventory()[SECONDHANDPOS]) );
                DeleteObj( &(pSoldier->inventory()[SECONDHANDPOS]) );
            }
            // 0verhaul:  Moved into PickDropAnimation because when something is dropped while crouched there's nothing to wait for
            // pSoldier->aiPlanning().action() = AI_ACTION_PENDING_ACTION;
            break;

            // fall through
        case AI_ACTION_RANDOM_PATROL:         // move towards a particular location
        case AI_ACTION_SEEK_FRIEND:           // move towards friend in trouble
        case AI_ACTION_SEEK_OPPONENT:         // move towards a reported opponent
        case AI_ACTION_TAKE_COVER:            // run for nearest cover from threat
        case AI_ACTION_GET_CLOSER:            // move closer to a strategic location

        case AI_ACTION_POINT_PATROL:          // move towards next patrol point
        case AI_ACTION_LEAVE_WATER_GAS:       // seek nearest spot of ungassed land
        case AI_ACTION_SEEK_NOISE:            // seek most important noise heard
        case AI_ACTION_RUN_AWAY:              // run away from nearby opponent(s)

			if (!is_networked)
			{
				// SANDRO - ENEMY TAUNTS
				if (gGameSettings.fOptions[TOPTION_ALLOW_TAUNTS] == TRUE && 
					( ( pSoldier->roster().team() == ENEMY_TEAM && SOLDIER_CLASS_ENEMY( pSoldier->roster().soldierClass() ) && pSoldier->awareness().visibility() != -1 ) ||
					( pSoldier->roster().team() == MILITIA_TEAM && SOLDIER_CLASS_MILITIA( pSoldier->roster().soldierClass() ) && pSoldier->awareness().visibility() != -1 ) ) )
				{
					if (pSoldier->aiPlanning().action() == AI_ACTION_SEEK_NOISE )
						PossiblyStartEnemyTaunt( pSoldier, TAUNT_SEEK_NOISE );
					else if (pSoldier->aiPlanning().action() == AI_ACTION_RUN_AWAY )
						PossiblyStartEnemyTaunt( pSoldier, TAUNT_RUN_AWAY );

					if ( !Random( 5 ) && TacticalActorConditions::isZombie(*pSoldier) )
					{
						// Madd:  Zombies randomly moan...
						TacticalActorBattleSounds::play(*pSoldier,  (INT8)( BATTLE_SOUND_LAUGH1 ) );
					}
				}
			}
        case AI_ACTION_APPROACH_MERC:				 // walk up to someone to talk
        case AI_ACTION_TRACK:								 // track by ground scent
        case AI_ACTION_EAT:									 // monster approaching corpse
        case AI_ACTION_SCHEDULE_MOVE:
        case AI_ACTION_WALK:
        case AI_ACTION_WITHDRAW:
        case AI_ACTION_FLANK_LEFT:
        case AI_ACTION_FLANK_RIGHT:
        case AI_ACTION_RUN:
        case AI_ACTION_MOVE_TO_CLIMB:
		{
            if ( pSoldier->aiPlanning().action() == AI_ACTION_MOVE_TO_CLIMB )
            {
                DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"Executing: AI_ACTION_MOVE_TO_CLIMB");
                DebugMsg (TOPIC_JA2,DBG_LEVEL_3,String("Soldier GridNo = %d, action data = %d ", pSoldier->position().gridNo() , pSoldier->aiPlanning().actionData()));
            }

            if ( gfTurnBasedAI && pSoldier->aiBehavior().alertStatus() <= STATUS_BLACK )
            {
                if (pSoldier->movementHistory().observeAiMovement(
                        pSoldier->position().gridNo(),
                        pSoldier->aiPlanning().actionData(),
                        MAX_MAP_POS))
                {
                    DebugAI( String( "%d in movement loop, aborting turn", pSoldier->identity().id() ) );

                    // loop found!
                    ActionDone( pSoldier );
                    EndAIGuysTurn( pSoldier );
                }
            }

            // Randomly do growl...
            if ( pSoldier->identity().bodyType() == BLOODCAT )
            {
                if ( ( IsJa2TacticalCombatActive() ) )
                {
                    if ( Random( 2 ) == 0 )
                    {
                        PlaySoldierJA2Sample( pSoldier->identity().id(), ( BLOODCAT_GROWL_1 + Random( 4 ) ), RATE_11025, SoundVolume( HIGHVOLUME, pSoldier->position().gridNo() ), 1, SoundDir( pSoldier->position().gridNo() ), TRUE );
                    }
                }
            }

            // on YELLOW/GREEN status, NPCs keep the actions from turn to turn
            // (newSituation is intentionally NOT set in NewSelectedNPC()), so the
            // possibility exists that NOW the actionData is no longer a valid
            // NPC destination (path got blocked, someone is now standing at that
            // gridno, etc.)  So we have to check again that the destination is legal.

            // optimization - Ian (if up-to-date path is known, do not check again)
            if (!pSoldier->pathing().stored())
            {			
                if ( (!TileIsOutOfBounds(pSoldier->movement().absoluteDestination()) || gTacticalStatus.fAutoBandageMode) && !(IsJa2TacticalCombatActive()) )
                {
                    // NPC system move, allow path through
                    if (LegalNPCDestination(pSoldier,pSoldier->aiPlanning().actionData(),ENSURE_PATH,WATEROK, PATH_THROUGH_PEOPLE ))
                    {
                        // optimization - Ian: prevent another path call in SetNewCourse()
                        pSoldier->pathing().stored() = TRUE;
                    }
                }
                else
                {
                    if (LegalNPCDestination(pSoldier,pSoldier->aiPlanning().actionData(),ENSURE_PATH,WATEROK, 0))
                    {
                        // optimization - Ian: prevent another path call in SetNewCourse()
                        pSoldier->pathing().stored() = TRUE;
                    }
                }

                // if we STILL don't have a path
                if ( !pSoldier->pathing().stored() )
                {
                    // Check if we were told to move by NPC stuff				
                    if ( !TileIsOutOfBounds(pSoldier->movement().absoluteDestination()) && !(IsJa2TacticalCombatActive()) )
                    {
                        //ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_ERROR, L"AI %s failed to get path for dialogue-related move!", pSoldier->identity().name() );

                        // Are we close enough?
                        if ( !ACTING_ON_SCHEDULE( pSoldier ) && SpacesAway( pSoldier->position().gridNo(), pSoldier->movement().absoluteDestination() ) < 4 )
                        {
                            // This is close enough...
                            ReplaceLocationInNPCDataFromProfileID( pSoldier->identity().profile(), pSoldier->movement().absoluteDestination(), pSoldier->position().gridNo() );
                            NPCGotoGridNo( pSoldier->identity().profile(), pSoldier->position().gridNo(), (UINT8) (pSoldier->dialogue().quoteRecord() - 1) );
                        }
                        else
                        {
                            // This is important, so try taking a path through people (and bumping them aside)
                            if (LegalNPCDestination(pSoldier,pSoldier->aiPlanning().actionData(),ENSURE_PATH,WATEROK, PATH_THROUGH_PEOPLE))
                            {
                                // optimization - Ian: prevent another path call in SetNewCourse()
                                pSoldier->pathing().stored() = TRUE;
                            }
                            else
                            {
                                // Have buddy wait a while...
                                pSoldier->aiPlanning().nextAction() = AI_ACTION_WAIT;
                                pSoldier->aiPlanning().nextActionData() = (UINT16)REALTIME_AI_DELAY;
                            }
                        }

                        if (!pSoldier->pathing().stored())
                        {
							DebugAI(AI_MSG_INFO, pSoldier, String("CancelAIAction: no path stored, could not find path"));
                            CancelAIAction(pSoldier,FORCE);
                            return(FALSE);         // nothing is in progress
                        }
                    }
                    else
                    {
						DebugAI(AI_MSG_INFO, pSoldier, String("CancelAIAction: no path stored"));
                        CancelAIAction(pSoldier,FORCE);
                        return(FALSE);         // nothing is in progress
                    }
                }
            }

            // add on anything necessary to traverse off map edge
            switch( pSoldier->dialogue().quoteActionId() )
            {
            case QUOTE_ACTION_ID_TRAVERSE_EAST:
                pSoldier->deployment().offWorldGrid() = pSoldier->aiPlanning().actionData();
                AdjustSoldierPathToGoOffEdge( pSoldier, pSoldier->aiPlanning().actionData(), EAST );
                break;
            case QUOTE_ACTION_ID_TRAVERSE_SOUTH:
                pSoldier->deployment().offWorldGrid() = pSoldier->aiPlanning().actionData();
                AdjustSoldierPathToGoOffEdge( pSoldier, pSoldier->aiPlanning().actionData(), SOUTH );
                break;
            case QUOTE_ACTION_ID_TRAVERSE_WEST:
                pSoldier->deployment().offWorldGrid() = pSoldier->aiPlanning().actionData();
                AdjustSoldierPathToGoOffEdge( pSoldier, pSoldier->aiPlanning().actionData(), WEST );
                break;
            case QUOTE_ACTION_ID_TRAVERSE_NORTH:
                pSoldier->deployment().offWorldGrid() = pSoldier->aiPlanning().actionData();
                AdjustSoldierPathToGoOffEdge( pSoldier, pSoldier->aiPlanning().actionData(), NORTH );
                break;
            default:
                break;
            }

			const SimulationCommandDispatchResult movement =
				NewDest(
					pSoldier,
					pSoldier->aiPlanning().actionData());
			if (movement.accepted() && !movement.processed())
				return TRUE;

            // make sure it worked (check that pSoldier->pathing().destinationGrid() == pSoldier->aiPlanning().actionData())
            if (!movement.accepted() ||
				pSoldier->pathing().finalDestinationGrid() !=
					pSoldier->aiPlanning().actionData())
            {
#ifdef BETAVERSION
                // this should NEVER happen, indicates AI picked an illegal spot!
                sprintf(tempstr,"ExecuteAction: ERROR - %s tried MOVE to gridno %d, NewDest failed, action %d CANCELED",
                    pSoldier->identity().name(),pSoldier->aiPlanning().actionData(),pSoldier->aiPlanning().action());

#ifdef RECORDNET
                fprintf(NetDebugFile,"\n%s\n\n",tempstr);
#endif

                PopMessage(tempstr);

                sprintf(tempstr,"BLACK-LISTING gridno %d for %s",pSoldier->aiPlanning().actionData(),pSoldier->identity().name());
                PopMessage(tempstr);

                SaveGame(ERROR_SAVE);
#endif
                // temporarily black list this gridno to stop enemy from going there
                pSoldier->pathing().blackListGrid() = (INT16) pSoldier->aiPlanning().actionData();

                DebugAI( String( "Setting blacklist for %d to %d", pSoldier->identity().id(), pSoldier->pathing().blackListGrid() ) );
				DebugAI(AI_MSG_INFO, pSoldier, String("CancelAIAction: sFinalDestination != usActionData"));

                CancelAIAction(pSoldier,FORCE);
                return(FALSE);         // nothing is in progress
            }

            // cancel any old black-listed gridno; we got a valid new destination
            pSoldier->pathing().blackListGrid() = NOWHERE;
            break;
		}

        case AI_ACTION_ESCORTED_MOVE:         // go where told to by escortPlayer
            // since this is a delayed move, gotta make sure that it hasn't become
            // illegal since escort orders were issued (destination/route blocked).
            // So treat it like a CONTINUE movement, and handle errors that way
            if (!TryToResumeMovement(pSoldier,pSoldier->aiPlanning().actionData()))
            {
                // don't black-list anything here, and action already got canceled
                return(FALSE);         // nothing is in progress
            }

            // cancel any old black-listed gridno; we got a valid new destination
            pSoldier->pathing().blackListGrid() = NOWHERE;
            break;

        case AI_ACTION_TOSS_PROJECTILE:       // throw grenade at/near opponent(s)
            LoadWeaponIfNeeded(pSoldier);
            // drop through here...
			PossiblyStartEnemyTaunt( pSoldier, TAUNT_THROW_GRENADE );


        case AI_ACTION_KNIFE_MOVE:            // preparing to stab opponent
            if (pSoldier->aiPlanning().action() == AI_ACTION_KNIFE_MOVE) // if statement because toss falls through
            {
                pSoldier->movement().mode() = DetermineMovementMode( pSoldier, AI_ACTION_KNIFE_MOVE );
            }

            // fall through
        case AI_ACTION_FIRE_GUN:              // shoot at nearby opponent
		case AI_ACTION_THROW_KNIFE:						// throw knife at nearby opponent
			// randomly decide whether to say civ quote
		{
			UINT16 usItem = pSoldier->inventory()[HANDPOS].usItem;
			if (Item[usItem].usItemClass == IC_GUN)
				PossiblyStartEnemyTaunt(pSoldier, TAUNT_FIRE_GUN, pSoldier->targeting().engagedOpponent());
			else if (ItemIsGrenadeLauncher(usItem) || ItemIsMortar(usItem) || ItemIsRocketLauncher(usItem))
				PossiblyStartEnemyTaunt(pSoldier, TAUNT_FIRE_LAUNCHER, pSoldier->targeting().engagedOpponent());
			else if (pSoldier->aiPlanning().action() == AI_ACTION_TOSS_PROJECTILE && Item[usItem].usItemClass == IC_THROWN && !ItemIsFlare(usItem))
				PossiblyStartEnemyTaunt(pSoldier, TAUNT_THROW_KNIFE, pSoldier->targeting().engagedOpponent());
			else if (pSoldier->aiPlanning().action() == AI_ACTION_KNIFE_MOVE)
			{
				if (Item[usItem].usItemClass == IC_BLADE)
					PossiblyStartEnemyTaunt(pSoldier, TAUNT_CHARGE_BLADE);
				else if (Item[usItem].usItemClass == IC_PUNCH)
					PossiblyStartEnemyTaunt(pSoldier, TAUNT_CHARGE_HTH);
			}
		}
            // CC, ATE here - I put in some TEMP randomness...
			if (!is_networked)
			{
				if ( Random( 50 ) == 0 && gGameSettings.fOptions[TOPTION_ALLOW_TAUNTS] == FALSE &&
						IS_MERC_BODY_TYPE( pSoldier ) && pSoldier->identity().profile() == NO_PROFILE && pSoldier->awareness().visibility() != -1)
				{
					StartCivQuote( pSoldier );
				}
			}
#ifdef RECORDNET
            fprintf(NetDebugFile,"\tExecuteAction: %d calling HandleItem(), inHand %d, actionData %d, anitype %d, oldani %d\n",
                pSoldier->identity().id(),pSoldier->inventory()[HANDPOS].item,pSoldier->aiPlanning().actionData(),pSoldier->anitype[pSoldier->anim],pSoldier->oldani);
#endif

#ifdef TESTVERSION
            if (pSoldier->aiPlanning().action() == AI_ACTION_KNIFE_MOVE)
            {
                sprintf(tempstr,"TEST MSG: %s is about to go stab %s. MAKE SURE HE DOES!",
                    pSoldier->identity().name(),
                    ExtMen[WhoIsThere(pSoldier->aiPlanning().actionData())].name);

                SimulMessage(tempstr,3000,NODECRYPT);
            }
#endif

            if ( pSoldier->aiPlanning().action() == AI_ACTION_TOSS_PROJECTILE && IsGrenadeLauncherAttached(&pSoldier->inventory()[HANDPOS]) )
                usHandItem = GetAttachedGrenadeLauncher(&pSoldier->inventory()[HANDPOS]);

            iRetCode = HandleItem( pSoldier, pSoldier->aiPlanning().actionData(), pSoldier->targeting().level(), usHandItem, FALSE );
            if ( iRetCode != ITEM_HANDLE_OK)
            {
                if ( iRetCode != ITEM_HANDLE_BROKEN ) // if the item broke, this is 'legal' and doesn't need reporting
                {
                    DebugAI( String( "AI %d got error code %ld from HandleItem, doing action %d, has %d APs... aborting deadlock!", pSoldier->identity().id(), iRetCode, pSoldier->aiPlanning().action(), pSoldier->actionPoints().current() ) );
                    ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_BETAVERSION, L"AI %d got error code %ld from HandleItem, doing action %d... aborting deadlock!", pSoldier->identity().id(), iRetCode, pSoldier->aiPlanning().action() );
                }
				DebugAI(AI_MSG_INFO, pSoldier, String("CancelAIAction: !ITEM_HANDLE_OK"));
                CancelAIAction( pSoldier, FORCE);
#ifdef TESTAICONTROL
                if (gfTurnBasedAI)
                {
                    DebugAI( String("Ending turn for %d because of error from HandleItem", pSoldier->identity().id() ) );
                }
#endif
                EndAIGuysTurn( pSoldier );
            }
            break;

        case AI_ACTION_PULL_TRIGGER:          // activate an adjacent panic trigger

            // turn to face trigger first
            if ( FindStructure( pSoldier->position().gridNo() + DirectionInc( NORTH ), STRUCTURE_SWITCH ) )
            {
				(void)TryDispatchSystemSetFacingCommand(
					GetJa2TacticalEntityId(*pSoldier), NORTH);
            }
            else
            {
				(void)TryDispatchSystemSetFacingCommand(
					GetJa2TacticalEntityId(*pSoldier), WEST);
            }

            TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  AI_PULL_SWITCH, 0 , FALSE );

            DeductPoints( pSoldier, APBPConstants[AP_PULL_TRIGGER], 0 );

            //gTacticalStatus.fPanicFlags					= 0; // turn all flags off
            gTacticalStatus.ubTheChosenOne			= NOBODY;
            break;

        case AI_ACTION_USE_DETONATOR:
            //gTacticalStatus.fPanicFlags					= 0; // turn all flags off
            gTacticalStatus.ubTheChosenOne			= NOBODY;
            //gTacticalStatus.sPanicTriggerGridno	= NOWHERE;

            // grab detonator and set off bomb(s)
            DeductPoints( pSoldier, APBPConstants[AP_USE_REMOTE], APBPConstants[BP_USE_DETONATOR]);// pay for it!
            //SetOffPanicBombs(1000,COMMUNICATE);    // BOOOOOOOOOOOOOOOOOOOOM!!!!!
            SetOffPanicBombs( pSoldier->identity().id(), 0 );

            // action completed immediately, cancel it right away
            pSoldier->aiPlanning().actionData() = NOWHERE;
            pSoldier->aiPlanning().lastAction() = pSoldier->aiPlanning().action();
            pSoldier->aiPlanning().action() = AI_ACTION_NONE;
            return(FALSE);           // no longer in progress

            break;

        case AI_ACTION_RED_ALERT:             // tell friends opponent(s) seen
            // if a computer merc, and up to now they didn't know you're here
            if (!(pSoldier->status().flags() & SOLDIER_PC) && ( !(gTacticalStatus.Team[pSoldier->roster().team()].bAwareOfOpposition) || ( ( gTacticalStatus.fPanicFlags & PANIC_TRIGGERS_HERE ) && gTacticalStatus.ubTheChosenOne == NOBODY ) ) )
            {
                HandleInitialRedAlert(pSoldier->roster().team(), TRUE);

				pSoldier->featureFlags().primaryFlags() |= SOLDIER_RAISED_REDALERT;

				// SANDRO - ENEMY TAUNTS
				PossiblyStartEnemyTaunt( pSoldier, TAUNT_ALERT );
            }
			else
			{
				// sevenfm: if it's not initial RED ALERT and we are informing others
				PossiblyStartEnemyTaunt( pSoldier, TAUNT_INFORM_ABOUT );
			}
            
            //ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_BETAVERSION, L"Debug: AI radios your position!" );
            // DROP THROUGH HERE!
        case AI_ACTION_YELLOW_ALERT:          // tell friends opponent(s) heard
            //ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_BETAVERSION, L"Debug: AI radios about a noise!" );
            /*
            NetSend.msgType = NET_RADIO_SIGHTINGS;
            NetSend.ubID  = pSoldier->identity().id();

            SendNetData(ALL_NODES);
            */
            DeductPoints(pSoldier,APBPConstants[AP_RADIO],APBPConstants[BP_RADIO], AFTERACTION_INTERRUPT); // pay for it!
            
            RadioSightings(pSoldier,EVERYBODY,pSoldier->roster().team());      // about everybody
            // action completed immediately, cancel it right away

            // ATE: Change to an animation!
            AIDecideRadioAnimation( pSoldier );

			// SANDRO - ENEMY TAUNTS
			if (pSoldier->aiPlanning().action() == AI_ACTION_YELLOW_ALERT )
				PossiblyStartEnemyTaunt( pSoldier, TAUNT_SUSPICIOUS );				

            break;

        case AI_ACTION_CREATURE_CALL:									// creature calling to others

            DeductPoints(pSoldier,APBPConstants[AP_RADIO],APBPConstants[BP_RADIO], AFTERACTION_INTERRUPT); // pay for it!
            CreatureCall( pSoldier );

            break;

        case AI_ACTION_CHANGE_STANCE:                // crouch
            if ( gAnimControl[ pSoldier->animationPlayback().state() ].ubHeight == pSoldier->aiPlanning().actionData() )
            {
                // abort!
                ActionDone( pSoldier );
                return( FALSE );
            }

            SkipCoverCheck = TRUE;

#ifdef DEBUGDECISIONS
            sprintf( tempstr, "ExecuteAction: SkipCoverCheck ON\n" );
            DebugAI (tempstr);
#endif
			if (!TryDispatchSystemChangeStanceCommand(
					GetJa2TacticalEntityId(*pSoldier),
					static_cast<UINT8>(
						pSoldier->aiPlanning().actionData())).accepted())
			{
				ActionDone(pSoldier);
				return FALSE;
			}
            break;

        case AI_ACTION_COWER:
            // make sure action data is set right
            if ( pSoldier->status().flags() & SOLDIER_COWERING )
            {
                // nothing to do!
                ActionDone( pSoldier );
                return( FALSE );
            }
            else
            {
                pSoldier->aiPlanning().actionData() = ANIM_CROUCH;
                (void)TacticalActorCombatReactions::setCowering(*pSoldier, true);
            }
            break;

        case AI_ACTION_STOP_COWERING:
			if (pSoldier->status().flags() & SOLDIER_COWERING)
			{
				// stop cowering for civilians
				pSoldier->aiPlanning().actionData() = ANIM_STAND;
				(void)TacticalActorCombatReactions::setCowering(*pSoldier, false);
			}
			else if (SoldierAI(pSoldier) && (pSoldier->animationPlayback().state() == COWERING || pSoldier->animationPlayback().state() == COWERING_PRONE))
			{
				// sevenfm: stop cowering for soldiers
				if (pSoldier->animationPlayback().state() == COWERING)
				{
					if (gAnimControl[pSoldier->animationPlayback().state()].ubEndHeight == ANIM_STAND)
					{
						pSoldier->animationIntent().desiredHeight() = ANIM_STAND;
						TacticalActorAnimationTransitions::initializeAnimation(*pSoldier, END_COWER, 0, FALSE);
					}
					else if (gAnimControl[pSoldier->animationPlayback().state()].ubEndHeight == ANIM_CROUCH)
					{
						pSoldier->animationIntent().desiredHeight() = ANIM_CROUCH;
						TacticalActorAnimationTransitions::initializeAnimation(*pSoldier, END_COWER_CROUCHED, 0, FALSE);
					}
				}
				else if (pSoldier->animationPlayback().state() == COWERING_PRONE)
				{
					if (gAnimControl[pSoldier->animationPlayback().state()].ubEndHeight == ANIM_PRONE)
					{
						pSoldier->animationIntent().desiredHeight() = ANIM_PRONE;
						TacticalActorAnimationTransitions::initializeAnimation(*pSoldier, END_COWER_PRONE, 0, FALSE);
					}
				}
				// clear cowering flag
				pSoldier->status().flags() &= (~SOLDIER_COWERING);
				ActionDone(pSoldier);
			}
			else
			{
				// nothing to do!
				ActionDone(pSoldier);
				return(FALSE);
			}
            break;

        case AI_ACTION_GIVE_AID:              // help injured/dying friend
            //pSoldier->movement().mode() = RUNNING;
            iRetCode = HandleItem( pSoldier, pSoldier->aiPlanning().actionData(), 0, pSoldier->inventory()[HANDPOS].usItem, FALSE );
            if ( iRetCode != ITEM_HANDLE_OK)
            {
				DebugAI(AI_MSG_INFO, pSoldier, String("CancelAIAction: AI_ACTION_GIVE_AID: !ITEM_HANDLE_OK"));
#ifdef JA2BETAVERSION
                ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_ERROR, L"AI %d got error code %ld from HandleItem, doing action %d... aborting deadlock!", pSoldier->identity().id(), iRetCode, pSoldier->aiPlanning().action() );
#endif
                CancelAIAction( pSoldier, FORCE);
#ifdef TESTAICONTROL
                if (gfTurnBasedAI)
                {
                    DebugAI( String("Ending turn for %d because of error from HandleItem", pSoldier->identity().id() ) );
                }
#endif
                EndAIGuysTurn( pSoldier );
            }
            break;

        case AI_ACTION_OPEN_OR_CLOSE_DOOR:
        case AI_ACTION_UNLOCK_DOOR:
        case AI_ACTION_LOCK_DOOR:
            {
                STRUCTURE *		pStructure;
                UINT8					ubDirection;
                    INT32					sDoorGridNo;

                ubDirection = GetDirectionFromGridNo( pSoldier->aiPlanning().actionData(), pSoldier );
                if (ubDirection == EAST || ubDirection == SOUTH)
                {
                    sDoorGridNo = pSoldier->position().gridNo();
                }
                else
                {
                    sDoorGridNo = pSoldier->position().gridNo() + DirectionInc( ubDirection );
                }

                pStructure = FindStructure( sDoorGridNo, STRUCTURE_ANYDOOR );
                if (pStructure == NULL)
                {
#ifdef JA2TESTVERSION
                    ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_ERROR, L"AI %d tried to open door it could not then find in %d", pSoldier->identity().id(), sDoorGridNo );
#endif
					DebugAI(AI_MSG_INFO, pSoldier, String("CancelAIAction: door: cannot find structure"));
                    CancelAIAction( pSoldier, FORCE);
#ifdef TESTAICONTROL
                    if (gfTurnBasedAI)
                    {
                        DebugAI( String("Ending turn for %d because of error opening door", pSoldier->identity().id() ) );
                    }
#endif
                    EndAIGuysTurn( pSoldier );
					return FALSE;
                }

				const TacticalEntityId actor =
					GetJa2TacticalEntityId( *pSoldier );
				if ( HasPendingReplayWorldObjectInteractionCommand(
						actor, TacticalWorldObjectOrigin::AiAction ) )
					break;
				TacticalWorldObjectOperation operation =
					(pStructure->fFlags & STRUCTURE_OPEN)
						? TacticalWorldObjectOperation::Close
						: TacticalWorldObjectOperation::Open;
				if ( pSoldier->aiPlanning().action() ==
					AI_ACTION_UNLOCK_DOOR )
					operation = TacticalWorldObjectOperation::Unlock;
				else if ( pSoldier->aiPlanning().action() ==
					AI_ACTION_LOCK_DOOR )
					operation =
						(pSoldier->aiBehavior().flags() &
						 AI_LOCK_DOOR_INCLUDES_CLOSE)
							? TacticalWorldObjectOperation::Close
							: TacticalWorldObjectOperation::Lock;
				const SimulationCommandDispatchResult interaction =
					TryDispatchSystemAiWorldObjectInteractionCommandNow(
						actor, sDoorGridNo, pStructure->usStructureID,
						ubDirection, operation );
				if ( !interaction.accepted() )
				{
					DebugAI(AI_MSG_INFO, pSoldier,
						String("CancelAIAction: door command rejected"));
					CancelAIAction( pSoldier, FORCE );
					EndAIGuysTurn( pSoldier );
					return FALSE;
				}
            }
            break;

        case AI_ACTION_LOWER_GUN:
            // for now, just do "action done"
            (void)TacticalActorRangedActions::readyFacing(
                *pSoldier,
                pSoldier->position().direction(),
                true,
                false);
            HandleSight(pSoldier, SIGHT_LOOK );
            ActionDone( pSoldier );
            break;

        case AI_ACTION_RAISE_GUN: //Madd: action added for snipers to ready weapon and use vision range bonuses
            (void)TacticalActorRangedActions::ready(*pSoldier);
            HandleSight(pSoldier, SIGHT_LOOK | SIGHT_RADIO);

            //AXP 23.03.2007: Sniper deadlock fix
            //if ( pSoldier->aiBehavior().orders() == SNIPER && pSoldier->aiPlanning().lastAction() == AI_ACTION_RAISE_GUN)
            if ( pSoldier->aiPlanning().lastAction() == AI_ACTION_RAISE_GUN)
            {
				DebugAI(AI_MSG_INFO, pSoldier, String("sniper deadlock fix !!! repeated AI_ACTION_RAISE_GUN, set next action to AI_ACTION_END_TURN"));
                pSoldier->aiPlanning().nextAction() = AI_ACTION_END_TURN;
            }

            ActionDone( pSoldier );
            break;

        case AI_ACTION_CLIMB_ROOF:
            DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"Executing: AI_ACTION_CLIMB_ROOF");

            {
                const SimulationCommandDispatchResult traversal =
                    TryDispatchSystemAiTraverseObstacleCommandNow(
                    GetJa2TacticalEntityId( *pSoldier ),
                    pSoldier->position().level() == 0
                        ? TacticalTraversalKind::ClimbUpRoof
                        : TacticalTraversalKind::ClimbDownRoof);
                // The legacy roof action ignored a failed begin attempt and
                // still reported that the AI action had been started. A
                // processed discard is that same attempted begin; only an
                // ingress failure needs the deadlock-safe fallback.
                if (!traversal.accepted() && !traversal.processed())
                {
                    ActionDone(pSoldier);
                    return FALSE;
                }
            }
            break;

        case AI_ACTION_END_TURN:
            ActionDone( pSoldier );
            if (gfTurnBasedAI)
            {
                EndAIGuysTurn( pSoldier );
            }
            return( FALSE );         // nothing is in progress

        case AI_ACTION_TRAVERSE_DOWN:
            if (gfTurnBasedAI)
            {
                EndAIGuysTurn( pSoldier );
            }
            if ( pSoldier->identity().profile() != NO_PROFILE )
            {
                gMercProfiles[ pSoldier->identity().profile() ].bSectorZ++;
                gMercProfiles[ pSoldier->identity().profile() ].fUseProfileInsertionInfo = FALSE;
            }
            TacticalRemoveSoldier( pSoldier->identity().id() );
            CheckForEndOfBattle( TRUE );

            return( FALSE );         // nothing is in progress

        case AI_ACTION_OFFER_SURRENDER:
            // start the offer of surrender!
            StartCivQuote( pSoldier );
            break;
        /////////////////////////////////////////////////////////////
        // SANDRO - added a possibility for enemies to try to steal your gun
        case AI_ACTION_STEAL_MOVE:            // preparing to steal opponents weapon
            
            pSoldier->pendingAction().clearAction();
            pSoldier->movement().mode() = DetermineMovementMode( pSoldier, AI_ACTION_KNIFE_MOVE );
            usSoldierIndex = WhoIsThere2( pSoldier->aiPlanning().actionData(), pSoldier->targeting().level());
            if ( usSoldierIndex == NOBODY ||
                !MercStealFromMerc(
					pSoldier,
					GetJa2SoldierRepository().resolve(
						usSoldierIndex.i) ) )
			{
				// Nobody there, no way to them or too few points: nothing began, so nothing will end it.
				DebugAI(AI_MSG_INFO, pSoldier, String("CancelAIAction: AI_ACTION_STEAL_MOVE: not begun"));
				CancelAIAction( pSoldier, FORCE );
				EndAIGuysTurn( pSoldier );
				return( FALSE );
			}
			PossiblyStartEnemyTaunt( pSoldier, TAUNT_STEAL, usSoldierIndex );

            break;
        /////////////////////////////////////////////////////////////

        case AI_ACTION_RELOAD_GUN:
            bSlot = FindAmmoToReload( pSoldier, pSoldier->aiPlanning().actionData(), NO_SLOT );
            if(bSlot != NO_SLOT)
            {
                ReloadGun( pSoldier, &(pSoldier->inventory()[pSoldier->aiPlanning().actionData()]), &(pSoldier->inventory()[bSlot]) );
				if (Chance(gGameExternalOptions.iChanceSayAnnoyingPhrase) || GetMagSize(&(pSoldier->inventory()[pSoldier->aiPlanning().actionData()])) > 4)
					PossiblyStartEnemyTaunt( pSoldier, TAUNT_RELOAD );
                ActionDone( pSoldier );
            }
            break;

        case AI_ACTION_JUMP_WINDOW:
            {
				if (!TryDispatchSystemAiTraverseObstacleCommandNow(
						GetJa2TacticalEntityId( *pSoldier ),
						TacticalTraversalKind::JumpWindow).accepted())
				{
					ActionDone(pSoldier);
					return FALSE;
				}
            }
            break;

		case AI_ACTION_FREE_PRISONER:
			{
				TacticalActorPrisonerOperations::freeAdjacent(*pSoldier);
				ActionDone( pSoldier );
			}
			break;

		case AI_ACTION_USE_SKILL:
			{
				SoldierID ubID = WhoIsThere2( pSoldier->aiPlanning().actionData(), 0 );

				BOOLEAN result = TacticalActorSkills::use(
					*pSoldier,
					pSoldier->skillState().selectedAiSkill(),
					pSoldier->aiPlanning().actionData(),
					ubID);

				// additional dialogue
				AdditionalTacticalCharacterDialogue_CallsLua( pSoldier, ADE_SKILL_RESULT, pSoldier->skillState().selectedAiSkill(), result );

				ActionDone( pSoldier );
			}
			break;

		case AI_ACTION_DOCTOR:
			{
				TacticalActorMedicalServices::
					treatAdjacentForAi(*pSoldier);
				ActionDone( pSoldier );
			}
			break;

		case AI_ACTION_DOCTOR_SELF:
			{
				TacticalActorMedicalServices::
					treatSelfForAi(*pSoldier);
				ActionDone( pSoldier );
			}
			break;

		case AI_ACTION_STOP_MEDIC:
			if (pSoldier->vitals().health() >= OKLIFE &&
				pSoldier->vitals().breath() > 0 &&
				!pSoldier->collapseState().tactical() &&
				TacticalActorConditions::isGivingAid(*pSoldier))
			{
				if (gAnimControl[pSoldier->animationPlayback().state()].ubEndHeight == ANIM_PRONE)
					TacticalActorAnimationTransitions::changeState(*pSoldier, END_AID_PRN, 0, 0);
				else
					TacticalActorAnimationTransitions::changeState(*pSoldier, END_AID, 0, 0);
			}
			pSoldier->service().clearProviders();
			pSoldier->service().finishProviding();
			pSoldier->vitals().finishSurgery();
			ActionDone(pSoldier);
			break;

		case AI_ACTION_SELFDETONATE:
			{
				(void)TacticalActorExplosives::selfDetonate(*pSoldier);
				ActionDone( pSoldier );
			}
			break;

        default:
#ifdef BETAVERSION
            NumMessage("ExecuteAction - Illegal action type = ",pSoldier->aiPlanning().action());
#endif
            return(FALSE);
    }

	// return status indicating execution of action was properly started
	return(TRUE);
}

void CheckForChangingOrders(TacticalActor *pSoldier)
{
	switch( pSoldier->aiBehavior().alertStatus() )
	{
	case STATUS_GREEN:
		if ( !CREATURE_OR_BLOODCAT( pSoldier ) )
		{			
			if ( pSoldier->roster().team() == CIV_TEAM && pSoldier->identity().profile() != NO_PROFILE && pSoldier->aiBehavior().neutral() && !TileIsOutOfBounds(gMercProfiles[ pSoldier->identity().profile() ].sPreCombatGridNo) && pSoldier->roster().civilianGroup() != QUEENS_CIV_GROUP )
			{
				// must make them uncower first, then return to start location
				pSoldier->aiPlanning().nextAction() = AI_ACTION_END_COWER_AND_MOVE;
				pSoldier->aiPlanning().nextActionData() = gMercProfiles[ pSoldier->identity().profile() ].sPreCombatGridNo;
				gMercProfiles[ pSoldier->identity().profile() ].sPreCombatGridNo = NOWHERE;
			}
			else if ( pSoldier->status().flags() & SOLDIER_COWERING )
			{
				pSoldier->aiPlanning().nextAction() = AI_ACTION_STOP_COWERING;
				pSoldier->aiPlanning().nextActionData() = ANIM_STAND;
			}
			else
			{
				pSoldier->aiPlanning().nextAction() = AI_ACTION_CHANGE_STANCE;
				pSoldier->aiPlanning().nextActionData() = ANIM_STAND;
			}
		}
		break;
	case STATUS_YELLOW:
		break;
	default:
		if ((pSoldier->aiBehavior().orders() == ONGUARD) || (pSoldier->aiBehavior().orders() == CLOSEPATROL))
		{
			// crank up ONGUARD to CLOSEPATROL, and CLOSEPATROL to FARPATROL
			pSoldier->aiBehavior().orders()++;       // increase roaming range by 1 category
		}
		else if ( pSoldier->roster().team() == MILITIA_TEAM && pSoldier->aiBehavior().orders() != STATIONARY )
		{
			// go on alert!
			pSoldier->aiBehavior().orders() = SEEKENEMY;
		}
		else if ( CREATURE_OR_BLOODCAT( pSoldier ) )
		{
			if (pSoldier->aiBehavior().orders() != STATIONARY && pSoldier->aiBehavior().orders() != ONCALL)
			{
				pSoldier->aiBehavior().orders() = SEEKENEMY;
			}
		}

		if ( pSoldier->identity().profile() == WARDEN )
		{
			// Tixa
			MakeClosestEnemyChosenOne();
		}
		break;
	}
}

void ATTACKTYPE::InitAttackType(ATTACKTYPE *pAttack)//dnl ch69 140913
{
	// initialize the given bestAttack structure fields to their default values
	memset(pAttack, 0, sizeof(ATTACKTYPE));
	pAttack->ubOpponent = NOBODY;
	pAttack->sTarget = NOWHERE;
	pAttack->bWeaponIn = NO_SLOT;
	pAttack->ubStance = STANDING;
}

void HandleInitialRedAlert( INT8 bTeam, UINT8 ubCommunicate)
{
	// Flugente radio operator: if the sector is jammed, no radio communication possible
	if (TacticalActorRadio::sectorJammed())
		return;

	/*
	if (ubCommunicate)
	{
	NetSend.msgType = NET_RED_ALERT;
	SendNetData(ALL_NODES);
	}*/

	if ( gTacticalStatus.Team[bTeam].bAwareOfOpposition == FALSE )
	{
#ifdef JA2TESTVERSION
		ScreenMsg( FONT_MCOLOR_RED, MSG_ERROR, L"Enemies on team %d prompted to go on RED ALERT!", bTeam );
#endif
	}

	// if there is a stealth mission in progress here, and a panic trigger exists
	if ( bTeam == ENEMY_TEAM && (gTacticalStatus.fPanicFlags & PANIC_TRIGGERS_HERE) )
	{
		// they're going to be aware of us now!
		MakeClosestEnemyChosenOne();
	}

	if ( bTeam == ENEMY_TEAM && gWorldSectorX == 3 && gWorldSectorY == MAP_ROW_P && gbWorldSectorZ == 0 )
	{
		// alert Queen and Joe if they are around
		TacticalActor *			pSoldier;

		pSoldier = FindSoldierByProfileID( QUEEN, FALSE );
		if ( pSoldier )
		{
			pSoldier->aiBehavior().alertStatus() = STATUS_RED;
		}

		pSoldier = FindSoldierByProfileID( JOE, FALSE );
		if ( pSoldier )
		{
			pSoldier->aiBehavior().alertStatus() = STATUS_RED;
		}
	}

	// open and close certain doors when this happens
	//AffectDoors(OPENDOORS, MapExt[Status.cur_sector].opendoors);
	//AffectDoors(CLOSEDOORS,MapExt[Status.cur_sector].closedoors);

	// remember enemies are alerted, prevent another red alert from happening
	gTacticalStatus.Team[ bTeam ].bAwareOfOpposition = TRUE;

}

void ManChecksOnFriends(TacticalActor *pSoldier)
{
	UINT32 uiLoop;
	TacticalActor *pFriend;

	// THIS ROUTINE SHOULD ONLY BE CALLED FOR SOLDIERS ON STATUS GREEN or YELLOW

	// go through each soldier, looking for "friends" (soldiers on same side)
	for (uiLoop = 0; uiLoop < Ja2ActiveTacticalActorSlotCount(); uiLoop++)
	{
		pFriend = ResolveJa2ActiveTacticalActorSlot(uiLoop);

		if (!pFriend)
		{
			continue;
		}

		// if this man is neutral / NOT on my side, he's not my friend
		if (pFriend->aiBehavior().neutral() || (pSoldier->roster().side() != pFriend->roster().side()))
			continue;  // next merc

		// if this merc is actually ME
		if (pFriend->identity().id() == pSoldier->identity().id())
			continue;  // next merc

		// if we can see far enough to see this friend
		// and can trace a line of sight to his x,y coordinates
		if (SoldierToSoldierLineOfSightTest(pSoldier, pFriend, TRUE, CALC_FROM_ALL_DIRS))
		{
			// if my friend is in battle or something is clearly happening there
			if ((pFriend->aiBehavior().alertStatus() >= STATUS_RED) || pFriend->suppression().underFire() || (pFriend->vitals().health() < OKLIFE))
			{
#ifdef DEBUGDECISIONS
				STR16 tempstr;
				sprintf(tempstr,"%s sees %s on alert, goes to RED ALERT!",pSoldier->identity().name(),pFriend->identity().name() );
				AIPopMessage(tempstr);
#endif

				pSoldier->aiBehavior().alertStatus() = STATUS_RED;
				CheckForChangingOrders(pSoldier);
				SetNewSituation( pSoldier );
				break;         // don't bother checking on any other friends
			}
			else
			{
				// if he seems suspicious or acts like he thought he heard something
				// and I'm still on status GREEN
				if ((pFriend->aiBehavior().alertStatus() == STATUS_YELLOW) &&
					(pSoldier->aiBehavior().alertStatus() < STATUS_YELLOW))
				{
#ifdef TESTVERSION
					sprintf(tempstr,"TEST MSG: %s sees %s listening, goes to YELLOW ALERT!",pSoldier->identity().name(),ExtMen[pFriend->identity().id()].name);
					PopMessage(tempstr);
#endif
					pSoldier->aiBehavior().alertStatus() = STATUS_YELLOW;    // also get suspicious
					SetNewSituation( pSoldier );
					pSoldier->perception().noiseGrid() = pFriend->position().gridNo();  // pretend FRIEND made noise
					pSoldier->perception().noiseVolume() = 3;                // remember this for 3 turns
					// keep check other friends, too, in case any are already on RED
				}
			}
		}
	}
}


void SetNewSituation( TacticalActor * pSoldier )
{
	if ( pSoldier->roster().team() != gbPlayerNum )
	{
		if ( !pSoldier->dialogue().hasQuoteRecord() && !gTacticalStatus.fAutoBandageMode && !(pSoldier->aiBehavior().neutral() && gTacticalStatus.uiFlags & ENGAGED_IN_CONV) )
		{
            // 0verhaul:  Let's see if we can do without this.
            pSoldier->aiBehavior().newSituation() = IS_NEW_SITUATION;

			if ( GetJa2PendingTacticalCombatActions() != 0 )
			{
				DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("BBBBBB bNewSituation is set for %d when ABC !=0.", pSoldier->identity().id() ) );
			}

			if ( !(IsJa2TacticalCombatActive()) || (gTacticalStatus.uiFlags & REALTIME) )
			{
				// reset delay if necessary!
				pSoldier->timing().start(SoldierTimingComponent::Timer::Ai, Random( 1000 ));
			}
		}
	}
}


void HandleAITacticalTraversal( TacticalActor * pSoldier )
{
	UINT8 ubQuoteActionID = pSoldier->dialogue().quoteActionId();

	HandleNPCChangesForTacticalTraversal( pSoldier );

	if ( pSoldier->identity().profile() != NO_PROFILE && NPCHasUnusedRecordWithGivenApproach( pSoldier->identity().profile(), APPROACH_DONE_TRAVERSAL ) )
	{
		gMercProfiles[ pSoldier->identity().profile() ].ubMiscFlags3 |= PROFILE_MISC_FLAG3_HANDLE_DONE_TRAVERSAL;
	}
	else
	{
		pSoldier->dialogue().quoteActionId() = 0;
	}

#ifdef TESTAICONTROL
	if (gfTurnBasedAI)
	{
		DebugAI( String("Ending turn for %d because traversing out", pSoldier->identity().id() ) );
	}
#endif

	// Flugente: VIPs: if a VIP flees, he flees to Meduna (in fact te sodleir doesn't, we simply move the flag to another sector)
	if ( pSoldier->featureFlags().primaryFlags() & SOLDIER_VIP )
	{
		VIPFleesToMeduna();
	}

	EndAIGuysTurn( pSoldier );
	RemoveManAsTarget( pSoldier );
	if (pSoldier->roster().team() == CIV_TEAM && pSoldier->aiBehavior().flags() & AI_CHECK_SCHEDULE)
	{
		MoveSoldierFromMercToAwaySlot(
			GetJa2TacticalEntityId(*pSoldier));
		pSoldier->roster().inSector() = FALSE;
	}
	else
	{
		int iMapX = gWorldSectorX;
		int iMapY = gWorldSectorY;

		switch( ubQuoteActionID )
		{
		case QUOTE_ACTION_ID_TRAVERSE_EAST:
			++iMapX;
			break;
		case QUOTE_ACTION_ID_TRAVERSE_WEST:
			--iMapX;
			break;
		case QUOTE_ACTION_ID_TRAVERSE_SOUTH:
			++iMapY;
			break;
		case QUOTE_ACTION_ID_TRAVERSE_NORTH:
			--iMapY;
			break;
		}

		SECTORINFO *pSectorInfo = &( SectorInfo[ SECTOR( iMapX, iMapY ) ] );

		switch( pSoldier->roster().soldierClass() )
		{
		case SOLDIER_CLASS_ELITE:
			++pSectorInfo->ubNumElites;
			break;

		case SOLDIER_CLASS_ARMY:
			++pSectorInfo->ubNumTroops;
			break;

		case SOLDIER_CLASS_ADMINISTRATOR:
			++pSectorInfo->ubNumAdmins;
			break;

		case SOLDIER_CLASS_ROBOT:
			if (ENEMYROBOT(pSoldier))
				++pSectorInfo->ubNumRobots;
			break;

		case SOLDIER_CLASS_TANK:
			if( TANK(pSoldier) )
				++pSectorInfo->ubNumTanks;
			break;

		case SOLDIER_CLASS_JEEP:
			if ( COMBAT_JEEP( pSoldier ) )
				++pSectorInfo->ubNumJeeps;
			break;
		}

		ProcessQueenCmdImplicationsOfDeath( pSoldier );
		TacticalRemoveSoldier( pSoldier->identity().id() );
	}
	CheckForEndOfBattle( TRUE );
}
