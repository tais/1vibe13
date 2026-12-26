#include "TacticalActorAnimationTransitions.h"
#include "TacticalActorOrientation.h"
#include "TacticalActorRouteExecution.h"
#include "TacticalActorWorldPlacement.h"
#include "TacticalActorMobility.h"
	#include "sgp.h"
	#include "SoldierRepository.h"
	#include "BattleEventObserver.h"
	#include "TacticalActor.h"
	#include "TacticalActorQuoteFlags.h"
	#include "TacticalActorStateFlags.h"
	#include "Grid Direction.h"
	#include "Soldier Profile Constants.h"
#include "TacticalWorldAdapter.h"

	#include "Overhead.h"
	#include "Overhead Types.h"
	#include "Isometric Utils.h"
	#include "Interface Panels.h"
	#include "Soldier macros.h"
	#include "strategic.h"
	#include "Animation Control.h"
	#include "Soldier Add.h"
	#include "Map Information.h"
	#include "fov.h"
	#include "PATHAI.H"
	#include "random.h"
	#include "Render Fun.h"
	#include "Exit Grids.h"
	#include "renderworld.h"		// added by Flugente
	#include "CampaignStats.h"		// added by Flugente
	#include "worldman.h"			// added by Flugente for Water(...)
#include "GameSettings.h"	// ary-05/05/2009 : add forced turn mode
#include "Text.h"			//	: add forced turn mode
#include "Font Control.h"	//	: add forced turn mode
#include "message.h"		//  : add forced turn mode
#include "connect.h"


#ifdef JA2UB
#include "Ja25_Tactical.h"
#include "ub_config.h"
#else
#include "Meanwhile.h"
#endif

//forward declarations of common classes to eliminate includes
class OBJECTTYPE;
class TacticalActor;
extern BOOLEAN gfHandleHeli;
// Adds a soldier to a world gridno and set's direction
void AddSoldierToSectorGridNo( TacticalActor *pSoldier, INT32 sGridNo, UINT8 ubDirection, BOOLEAN fUseAnimation, UINT16 usAnimState, UINT16 usAnimCode );

INT32 FindGridNoFromSweetSpotWithStructData( TacticalActor *pSoldier, UINT16 usAnimState, INT32 sSweetGridNo, INT8 ubRadius, UINT8 *pubDirection, BOOLEAN fClosestToMerc );


// SO, STEPS IN CREATING A MERC!

// 1 ) Setup the SOLDIERCREATE_STRUCT
//			Among other things, this struct needs a sSectorX, sSectorY, and a valid InsertionDirection
//			and InsertionGridNo.
//			This GridNo will be determined by a prevouis function that will examine the sector
//			Infomration regarding placement positions and pick one
// 2 ) Call TacticalCreateSoldier() which will create our soldier
//			What it does is:	Creates a soldier through the soldier repository.
//												Allocates the Animation cache for this merc
//												Loads up the intial aniamtion file
//												Creates initial palettes, etc
//												And other cool things.
//			Now we have an allocated soldier, we just need to set him in the world!
// 3) When we want them in the world, call AddSoldierToSector().
//			This function sets the graphic in the world, lighting effects, etc
//			It also formally adds it to the TacticalSoldier slot and interface panel slot.



//Kris:	modified to actually path from sweetspot to gridno.	Previously, it only checked if the
//destination was sittable (though it was possible that that location would be trapped.
INT32 FindGridNoFromSweetSpot( TacticalActor *pSoldier, INT32 sSweetGridNo, INT8 ubRadius, UINT8 *pubDirection )
{
	INT32		sTop, sBottom;
	INT32		sLeft, sRight;
	INT32		cnt1, cnt2;
	INT32		sGridNo = NOWHERE;
	INT32		uiRange, uiLowestRange = 999999;
	INT32		sLowestGridNo = NOWHERE;
	INT32					leftmost;
	BOOLEAN	fFound = FALSE;
	TacticalActor soldier;
	INT16 ubSaveNPCAPBudget;
	UINT8 ubSaveNPCDistLimit;

	//Save AI pathing vars.	changing the distlimit restricts how
	//far away the pathing will consider.
	ubSaveNPCAPBudget = gubNPCAPBudget;
	ubSaveNPCDistLimit = gubNPCDistLimit;
	gubNPCAPBudget = 0;
	gubNPCDistLimit = ubRadius;

	//create dummy soldier, and use the pathing to determine which nearby slots are
	//reachable.
	soldier.position().level() = 0;
	soldier.roster().team() = 1;
	soldier.position().gridNo() = sSweetGridNo;
	soldier.interaction().copyDragFrom( pSoldier->interaction() );

	sTop		= ubRadius;
	sBottom = -ubRadius;
	sLeft	= - ubRadius;
	sRight	= ubRadius;

	//clear the mapelements of potential residue MAPELEMENT_REACHABLE flags
	//in the square region.
	// ATE: CHECK FOR BOUNDARIES!!!!!!
	for( cnt1 = sBottom; cnt1 <= sTop; cnt1++ )
	{
		leftmost = ( ( sSweetGridNo + ( WORLD_COLS * cnt1 ) )/ WORLD_COLS ) * WORLD_COLS;

		for( cnt2 = sLeft; cnt2 <= sRight; cnt2++ )
		{
			sGridNo = sSweetGridNo + ( WORLD_COLS * cnt1 ) + cnt2;
			if( sGridNo >=0 && sGridNo < WORLD_MAX && sGridNo >= leftmost && sGridNo < ( leftmost + WORLD_COLS ) )
			{
				gpWorldLevelData[ sGridNo ].uiFlags &= (~MAPELEMENT_REACHABLE);
			}
		}
	}

	//Now, find out which of these gridnos are reachable
	//(use the fake soldier and the pathing settings)
	FindBestPath( &soldier, GRIDSIZE, 0, WALKING, COPYREACHABLE, ( PATH_IGNORE_PERSON_AT_DEST | PATH_THROUGH_PEOPLE ) );//dnl ch50 071009

	uiLowestRange = 999999;

	for( cnt1 = sBottom; cnt1 <= sTop; cnt1++ )
	{
		leftmost = ( ( sSweetGridNo + ( WORLD_COLS * cnt1 ) )/ WORLD_COLS ) * WORLD_COLS;

		for( cnt2 = sLeft; cnt2 <= sRight; cnt2++ )
		{
			sGridNo = sSweetGridNo + ( WORLD_COLS * cnt1 ) + cnt2;
			if( sGridNo >=0 && sGridNo < WORLD_MAX && sGridNo >= leftmost && sGridNo < ( leftmost + WORLD_COLS )
				&& gpWorldLevelData[ sGridNo ].uiFlags & MAPELEMENT_REACHABLE )
			{
				// Go on sweet stop
				if ( NewOKDestination( pSoldier, sGridNo, TRUE, pSoldier->position().level() ) )
				{
					// ATE: INstead of using absolute range, use the path cost!
				//uiRange = PlotPath( &soldier, sGridNo, NO_COPYROUTE, NO_PLOT, TEMPORARY, WALKING, NOT_STEALTH, FORWARD, 50 );
					uiRange = CardinalSpacesAway( sSweetGridNo, sGridNo );

				//	if ( uiRange == 0 )
				//	{
				//		uiRange = 999999;
				//	}

					if ( uiRange < uiLowestRange )
					{
						sLowestGridNo = sGridNo;
						uiLowestRange = uiRange;
						fFound = TRUE;
					}
				}
			}
		}
	}
	gubNPCAPBudget = ubSaveNPCAPBudget;
	gubNPCDistLimit = ubSaveNPCDistLimit;
	if ( fFound )
	{
		// Set direction to center of map!
		*pubDirection =	(UINT8)GetDirectionToGridNoFromGridNo( sLowestGridNo, ( ( ( WORLD_ROWS / 2 ) * WORLD_COLS ) + ( WORLD_COLS / 2 ) ) );
		return( sLowestGridNo );
	}
	else
	{
		return( NOWHERE );
	}
}

INT32 FindGridNoFromSweetSpotThroughPeople( TacticalActor *pSoldier, INT32 sSweetGridNo, INT8 ubRadius, UINT8 *pubDirection )
{
	INT32		sTop, sBottom;
	INT32		sLeft, sRight;
	INT32		cnt1, cnt2;
	INT32		sGridNo = NOWHERE;
	INT32		uiRange, uiLowestRange = 999999;
	INT32		sLowestGridNo = NOWHERE;
	INT32					leftmost;
	BOOLEAN	fFound = FALSE;
	TacticalActor soldier;
	INT16 ubSaveNPCAPBudget;
	UINT8 ubSaveNPCDistLimit;

	//Save AI pathing vars.	changing the distlimit restricts how
	//far away the pathing will consider.
	ubSaveNPCAPBudget = gubNPCAPBudget;
	ubSaveNPCDistLimit = gubNPCDistLimit;
	gubNPCAPBudget = 0;
	gubNPCDistLimit = ubRadius;

	//create dummy soldier, and use the pathing to determine which nearby slots are
	//reachable.
	soldier.position().level() = 0;
	soldier.roster().team() = pSoldier->roster().team();
	soldier.position().gridNo() = sSweetGridNo;

	sTop		= ubRadius;
	sBottom = -ubRadius;
	sLeft	= - ubRadius;
	sRight	= ubRadius;

	//clear the mapelements of potential residue MAPELEMENT_REACHABLE flags
	//in the square region.
	// ATE: CHECK FOR BOUNDARIES!!!!!!
	for( cnt1 = sBottom; cnt1 <= sTop; cnt1++ )
	{
		leftmost = ( ( sSweetGridNo + ( WORLD_COLS * cnt1 ) )/ WORLD_COLS ) * WORLD_COLS;

		for( cnt2 = sLeft; cnt2 <= sRight; cnt2++ )
		{
			sGridNo = sSweetGridNo + ( WORLD_COLS * cnt1 ) + cnt2;
			if( sGridNo >=0 && sGridNo < WORLD_MAX && sGridNo >= leftmost && sGridNo < ( leftmost + WORLD_COLS ) )
			{
				gpWorldLevelData[ sGridNo ].uiFlags &= (~MAPELEMENT_REACHABLE);
			}
		}
	}

	//Now, find out which of these gridnos are reachable
	//(use the fake soldier and the pathing settings)
	FindBestPath( &soldier, GRIDSIZE, 0, WALKING, COPYREACHABLE, ( PATH_IGNORE_PERSON_AT_DEST | PATH_THROUGH_PEOPLE ) );//dnl ch50 071009

	uiLowestRange = 999999;

	for( cnt1 = sBottom; cnt1 <= sTop; cnt1++ )
	{
		leftmost = ( ( sSweetGridNo + ( WORLD_COLS * cnt1 ) )/ WORLD_COLS ) * WORLD_COLS;

		for( cnt2 = sLeft; cnt2 <= sRight; cnt2++ )
		{
			sGridNo = sSweetGridNo + ( WORLD_COLS * cnt1 ) + cnt2;
			if( sGridNo >=0 && sGridNo < WORLD_MAX && sGridNo >= leftmost && sGridNo < ( leftmost + WORLD_COLS )
				&& gpWorldLevelData[ sGridNo ].uiFlags & MAPELEMENT_REACHABLE )
			{
				// Go on sweet stop
				if ( NewOKDestination( pSoldier, sGridNo, TRUE, pSoldier->position().level() ) )
				{
					uiRange = GetRangeInCellCoordsFromGridNoDiff( sSweetGridNo, sGridNo );

					{
						if ( uiRange < uiLowestRange )
						{
							sLowestGridNo = sGridNo;
							uiLowestRange = uiRange;
							fFound = TRUE;
						}
					}
				}
			}
		}
	}
	gubNPCAPBudget = ubSaveNPCAPBudget;
	gubNPCDistLimit = ubSaveNPCDistLimit;
	if ( fFound )
	{
		// Set direction to center of map!
		*pubDirection =	(UINT8)GetDirectionToGridNoFromGridNo( sLowestGridNo, ( ( ( WORLD_ROWS / 2 ) * WORLD_COLS ) + ( WORLD_COLS / 2 ) ) );
		return( sLowestGridNo );
	}
	else
	{
		return( NOWHERE );
	}
}


//Kris:	modified to actually path from sweetspot to gridno.	Previously, it only checked if the
//destination was sittable (though it was possible that that location would be trapped.
INT32 FindGridNoFromSweetSpotWithStructData( TacticalActor *pSoldier, UINT16 usAnimState, INT32 sSweetGridNo, INT8 ubRadius, UINT8 *pubDirection, BOOLEAN fClosestToMerc )
{
	INT32		sTop, sBottom;
	INT32		sLeft, sRight;
	INT32		cnt1, cnt2, cnt3;
	INT32		sGridNo = NOWHERE;
	INT32		uiRange, uiLowestRange = 999999;
	INT32		sLowestGridNo = NOWHERE;
	INT32					leftmost;
	BOOLEAN	fFound = FALSE;
	TacticalActor soldier;
	INT16 ubSaveNPCAPBudget;
	UINT8 ubSaveNPCDistLimit;
	UINT8	ubBestDirection=0;

	//Save AI pathing vars.	changing the distlimit restricts how
	//far away the pathing will consider.
	ubSaveNPCAPBudget = gubNPCAPBudget;
	ubSaveNPCDistLimit = gubNPCDistLimit;
	gubNPCAPBudget = 0;
	gubNPCDistLimit = ubRadius;

	//create dummy soldier, and use the pathing to determine which nearby slots are
	//reachable.
	soldier.position().level() = 0;
	soldier.roster().team() = 1;
	soldier.position().gridNo() = sSweetGridNo;

	sTop		= ubRadius;
	sBottom = -ubRadius;
	sLeft	= - ubRadius;
	sRight	= ubRadius;

	// If we are already at this gridno....
	if ( pSoldier->position().gridNo() == sSweetGridNo && !( pSoldier->status().flags() & SOLDIER_VEHICLE ) )
	{
	*pubDirection = pSoldier->position().direction();
	return( sSweetGridNo );
	}

	//clear the mapelements of potential residue MAPELEMENT_REACHABLE flags
	//in the square region.
	// ATE: CHECK FOR BOUNDARIES!!!!!!
	for( cnt1 = sBottom; cnt1 <= sTop; cnt1++ )
	{
		leftmost = ( ( sSweetGridNo + ( WORLD_COLS * cnt1 ) )/ WORLD_COLS ) * WORLD_COLS;

		for( cnt2 = sLeft; cnt2 <= sRight; cnt2++ )
		{
			sGridNo = sSweetGridNo + ( WORLD_COLS * cnt1 ) + cnt2;
			if( sGridNo >=0 && sGridNo < WORLD_MAX && sGridNo >= leftmost && sGridNo < ( leftmost + WORLD_COLS ) )
			{
				gpWorldLevelData[ sGridNo ].uiFlags &= (~MAPELEMENT_REACHABLE);
			}
		}
	}

	//Now, find out which of these gridnos are reachable
	//(use the fake soldier and the pathing settings)
	FindBestPath( &soldier, GRIDSIZE, 0, WALKING, COPYREACHABLE, ( PATH_IGNORE_PERSON_AT_DEST | PATH_THROUGH_PEOPLE ) );//dnl ch50 071009

	uiLowestRange = 999999;

	for( cnt1 = sBottom; cnt1 <= sTop; cnt1++ )
	{
		leftmost = ( ( sSweetGridNo + ( WORLD_COLS * cnt1 ) )/ WORLD_COLS ) * WORLD_COLS;

		for( cnt2 = sLeft; cnt2 <= sRight; cnt2++ )
		{
			sGridNo = sSweetGridNo + ( WORLD_COLS * cnt1 ) + cnt2;
			if( sGridNo >=0 && sGridNo < WORLD_MAX && sGridNo >= leftmost && sGridNo < ( leftmost + WORLD_COLS )
				&& gpWorldLevelData[ sGridNo ].uiFlags & MAPELEMENT_REACHABLE )
			{
				// Go on sweet stop
				if ( NewOKDestination( pSoldier, sGridNo, TRUE, pSoldier->position().level() ) )
				{
					BOOLEAN fDirectionFound = FALSE;
					UINT16	usOKToAddStructID;
					STRUCTURE_FILE_REF * pStructureFileRef;
					UINT16							usAnimSurface;

					if ( pSoldier->renderBindings().levelNode() != NULL )
					{
						if ( pSoldier->renderBindings().levelNode()->pStructureData != NULL )
						{
							usOKToAddStructID = pSoldier->renderBindings().levelNode()->pStructureData->usStructureID;
						}
						else
						{
							usOKToAddStructID = INVALID_STRUCTURE_ID;
						}
					}
					else
					{
						usOKToAddStructID = INVALID_STRUCTURE_ID;
					}

					// Get animation surface...
					usAnimSurface = DetermineSoldierAnimationSurface( pSoldier, usAnimState );
					// Get structure ref...
					pStructureFileRef = GetAnimationStructureRef( pSoldier->identity().id(), usAnimSurface, usAnimState );

					if( !pStructureFileRef )
					{
						Assert( 0 );
					}

					// Check each struct in each direction
					for ( cnt3 = 0; cnt3 < NUM_WORLD_DIRECTIONS; ++cnt3 )
					{
						if (OkayToAddStructureToWorld( sGridNo, pSoldier->position().level(), &(pStructureFileRef->pDBStructureRef[gOneCDirection[ cnt3 ]]), usOKToAddStructID ) )
						{
							fDirectionFound = TRUE;
							break;
						}

					}

					if ( fDirectionFound )
					{
						if ( fClosestToMerc )
						{
						uiRange = FindBestPath( pSoldier, sGridNo, pSoldier->position().level(), pSoldier->movement().mode(), NO_COPYROUTE, 0 );

				if (uiRange == 0 )
				{
				uiRange = 999;
				}
						}
						else
						{
							uiRange = GetRangeInCellCoordsFromGridNoDiff( sSweetGridNo, sGridNo );
						}

						if ( uiRange < uiLowestRange )
						{
							ubBestDirection = (UINT8)cnt3;
							sLowestGridNo = sGridNo;
							uiLowestRange = uiRange;
							fFound = TRUE;
						}
					}
				}
			}
		}
	}
	gubNPCAPBudget = ubSaveNPCAPBudget;
	gubNPCDistLimit = ubSaveNPCDistLimit;
	if ( fFound )
	{
		// Set direction we chose...
		*pubDirection = ubBestDirection;

		return( sLowestGridNo );
	}
	else
	{
		return( NOWHERE );
	}
}


INT32 FindGridNoFromSweetSpotWithStructDataUsingGivenDirectionFirst( TacticalActor *pSoldier, UINT16 usAnimState, INT32 sSweetGridNo, INT8 ubRadius, UINT8 *pubDirection, BOOLEAN fClosestToMerc, INT8 bGivenDirection )
{
	INT32		sTop, sBottom;
	INT32		sLeft, sRight;
	INT32		cnt1, cnt2, cnt3;
	INT32		sGridNo = NOWHERE;
	INT32		uiRange, uiLowestRange = 999999;
	INT32		sLowestGridNo = NOWHERE;
	INT32					leftmost;
	BOOLEAN	fFound = FALSE;
	TacticalActor soldier;
	INT16 ubSaveNPCAPBudget;
	UINT8 ubSaveNPCDistLimit;
	UINT8	ubBestDirection=0;

	//Save AI pathing vars.	changing the distlimit restricts how
	//far away the pathing will consider.
	ubSaveNPCAPBudget = gubNPCAPBudget;
	ubSaveNPCDistLimit = gubNPCDistLimit;
	gubNPCAPBudget = 0;
	gubNPCDistLimit = ubRadius;

	//create dummy soldier, and use the pathing to determine which nearby slots are
	//reachable.
	soldier.position().level() = 0;
	soldier.roster().team() = 1;
	soldier.position().gridNo() = sSweetGridNo;

	sTop		= ubRadius;
	sBottom = -ubRadius;
	sLeft	= - ubRadius;
	sRight	= ubRadius;

	// If we are already at this gridno....
	if ( pSoldier->position().gridNo() == sSweetGridNo && !( pSoldier->status().flags() & SOLDIER_VEHICLE ) )
	{
	*pubDirection = pSoldier->position().direction();
	return( sSweetGridNo );
	}


	//clear the mapelements of potential residue MAPELEMENT_REACHABLE flags
	//in the square region.
	// ATE: CHECK FOR BOUNDARIES!!!!!!
	for( cnt1 = sBottom; cnt1 <= sTop; cnt1++ )
	{
		leftmost = ( ( sSweetGridNo + ( WORLD_COLS * cnt1 ) )/ WORLD_COLS ) * WORLD_COLS;

		for( cnt2 = sLeft; cnt2 <= sRight; cnt2++ )
		{
			sGridNo = sSweetGridNo + ( WORLD_COLS * cnt1 ) + cnt2;
			if( sGridNo >=0 && sGridNo < WORLD_MAX && sGridNo >= leftmost && sGridNo < ( leftmost + WORLD_COLS ) )
			{
				gpWorldLevelData[ sGridNo ].uiFlags &= (~MAPELEMENT_REACHABLE);
			}
		}
	}

	//Now, find out which of these gridnos are reachable
	//(use the fake soldier and the pathing settings)
	FindBestPath( &soldier, GRIDSIZE, 0, WALKING, COPYREACHABLE, ( PATH_IGNORE_PERSON_AT_DEST | PATH_THROUGH_PEOPLE ) );//dnl ch50 071009

	uiLowestRange = 999999;

	for( cnt1 = sBottom; cnt1 <= sTop; cnt1++ )
	{
		leftmost = ( ( sSweetGridNo + ( WORLD_COLS * cnt1 ) )/ WORLD_COLS ) * WORLD_COLS;

		for( cnt2 = sLeft; cnt2 <= sRight; ++cnt2 )
		{
			sGridNo = sSweetGridNo + ( WORLD_COLS * cnt1 ) + cnt2;
			if( sGridNo >=0 && sGridNo < WORLD_MAX && sGridNo >= leftmost && sGridNo < ( leftmost + WORLD_COLS )
				&& gpWorldLevelData[ sGridNo ].uiFlags & MAPELEMENT_REACHABLE )
			{
				// Go on sweet stop
				if ( NewOKDestination( pSoldier, sGridNo, TRUE, pSoldier->position().level() ) )
				{
					BOOLEAN fDirectionFound = FALSE;
					UINT16	usOKToAddStructID;
					STRUCTURE_FILE_REF * pStructureFileRef;
					UINT16							usAnimSurface;

					if ( pSoldier->renderBindings().levelNode() != NULL )
					{
						if ( pSoldier->renderBindings().levelNode()->pStructureData != NULL )
						{
							usOKToAddStructID = pSoldier->renderBindings().levelNode()->pStructureData->usStructureID;
						}
						else
						{
							usOKToAddStructID = INVALID_STRUCTURE_ID;
						}
					}
					else
					{
						usOKToAddStructID = INVALID_STRUCTURE_ID;
					}

					// Get animation surface...
					usAnimSurface = DetermineSoldierAnimationSurface( pSoldier, usAnimState );
					// Get structure ref...
					pStructureFileRef = GetAnimationStructureRef( pSoldier->identity().id(), usAnimSurface, usAnimState );

					if( !pStructureFileRef )
					{
						Assert( 0 );
					}

			// OK, check the perfered given direction first
					if (OkayToAddStructureToWorld( sGridNo, pSoldier->position().level(), &(pStructureFileRef->pDBStructureRef[gOneCDirection[ bGivenDirection ]]), usOKToAddStructID ) )
					{
						fDirectionFound = TRUE;
						cnt3 = bGivenDirection;
					}
					else
					{
						// Check each struct in each direction
						for( cnt3 = 0; cnt3 <NUM_WORLD_DIRECTIONS; ++cnt3 )
						{
							if ( cnt3 != bGivenDirection )
							{
								 if (OkayToAddStructureToWorld( sGridNo, pSoldier->position().level(), &(pStructureFileRef->pDBStructureRef[gOneCDirection[ cnt3 ]]), usOKToAddStructID ) )
								 {
									 fDirectionFound = TRUE;
									 break;
								 }
							}
						}
					}

					if ( fDirectionFound )
					{
						if ( fClosestToMerc )
						{
							uiRange = FindBestPath( pSoldier, sGridNo, pSoldier->position().level(), pSoldier->movement().mode(), NO_COPYROUTE, 0 );

							if (uiRange == 0 )
							{
								uiRange = 999;
							}
						}
						else
						{
							uiRange = GetRangeInCellCoordsFromGridNoDiff( sSweetGridNo, sGridNo );
						}

						if ( uiRange < uiLowestRange )
						{
							ubBestDirection = (UINT8)cnt3;
							sLowestGridNo = sGridNo;
							uiLowestRange = uiRange;
							fFound = TRUE;
						}
					}
				}
			}
		}
	}
	gubNPCAPBudget = ubSaveNPCAPBudget;
	gubNPCDistLimit = ubSaveNPCDistLimit;
	if ( fFound )
	{
		// Set direction we chose...
		*pubDirection = ubBestDirection;

		return( sLowestGridNo );
	}
	else
	{
		return( NOWHERE );
	}
}


INT32 FindGridNoFromSweetSpotWithStructDataFromSoldier( TacticalActor *pSoldier, UINT16 usAnimState, INT8 ubRadius, UINT8 *pubDirection, BOOLEAN fClosestToMerc, TacticalActor *pSrcSoldier, BOOLEAN fAllowSoldierCurrentGrid )
{
	INT16	sTop, sBottom;
	INT16	sLeft, sRight;
	INT16	cnt1, cnt2, cnt3;
	INT32		sGridNo = NOWHERE;
	INT32		uiRange, uiLowestRange = 999999;
	INT32		sLowestGridNo = NOWHERE;
	INT32					leftmost;
	BOOLEAN	fFound = FALSE;
	INT16 ubSaveNPCAPBudget;
	UINT8 ubSaveNPCDistLimit;
	UINT8	ubBestDirection=0;
	INT32		sSweetGridNo = NOWHERE;
	TacticalActor soldier;

	sSweetGridNo = pSrcSoldier->position().gridNo();


	//Save AI pathing vars.	changing the distlimit restricts how
	//far away the pathing will consider.
	ubSaveNPCAPBudget = gubNPCAPBudget;
	ubSaveNPCDistLimit = gubNPCDistLimit;
	gubNPCAPBudget = 0;
	gubNPCDistLimit = ubRadius;

	//create dummy soldier, and use the pathing to determine which nearby slots are
	//reachable.
	soldier.position().level() = 0;
	soldier.roster().team() = 1;
	soldier.position().gridNo() = sSweetGridNo;

	sTop		= ubRadius;
	sBottom = -ubRadius;
	sLeft	= - ubRadius;
	sRight	= ubRadius;

	//clear the mapelements of potential residue MAPELEMENT_REACHABLE flags
	//in the square region.
	// ATE: CHECK FOR BOUNDARIES!!!!!!
	for( cnt1 = sBottom; cnt1 <= sTop; cnt1++ )
	{
		leftmost = ( ( sSweetGridNo + ( WORLD_COLS * cnt1 ) )/ WORLD_COLS ) * WORLD_COLS;

		for( cnt2 = sLeft; cnt2 <= sRight; cnt2++ )
		{
			sGridNo = sSweetGridNo + ( WORLD_COLS * cnt1 ) + cnt2;
			if( sGridNo >=0 && sGridNo < WORLD_MAX && sGridNo >= leftmost && sGridNo < ( leftmost + WORLD_COLS ) )
			{
				gpWorldLevelData[ sGridNo ].uiFlags &= (~MAPELEMENT_REACHABLE);
			}
		}
	}

	//Now, find out which of these gridnos are reachable
	FindBestPath( &soldier, GRIDSIZE, 0, WALKING, COPYREACHABLE, ( PATH_IGNORE_PERSON_AT_DEST | PATH_THROUGH_PEOPLE ) );//dnl ch50 071009

	uiLowestRange = 999999;

	for( cnt1 = sBottom; cnt1 <= sTop; cnt1++ )
	{
		leftmost = ( ( sSweetGridNo + ( WORLD_COLS * cnt1 ) )/ WORLD_COLS ) * WORLD_COLS;

		for( cnt2 = sLeft; cnt2 <= sRight; cnt2++ )
		{
			sGridNo = sSweetGridNo + ( WORLD_COLS * cnt1 ) + cnt2;
			if( sGridNo >=0 && sGridNo < WORLD_MAX && sGridNo >= leftmost && sGridNo < ( leftmost + WORLD_COLS )
				&& gpWorldLevelData[ sGridNo ].uiFlags & MAPELEMENT_REACHABLE )
			{
				// Go on sweet stop
				// anv: sometimes it's possible soldier already is on the best grid, NewOKDestination alone would skip it
				if ( NewOKDestination( pSoldier, sGridNo, TRUE, pSoldier->position().level() ) || ( fAllowSoldierCurrentGrid && pSoldier->position().gridNo() == sGridNo ) )
				{
					BOOLEAN fDirectionFound = FALSE;
					UINT16	usOKToAddStructID;
					STRUCTURE_FILE_REF * pStructureFileRef;
					UINT16							usAnimSurface;

					if ( fClosestToMerc != 3 )
					{
						if ( pSoldier->renderBindings().levelNode() != NULL && pSoldier->renderBindings().levelNode()->pStructureData != NULL )
						{
							usOKToAddStructID = pSoldier->renderBindings().levelNode()->pStructureData->usStructureID;
						}
						else
						{
							usOKToAddStructID = INVALID_STRUCTURE_ID;
						}

						// Get animation surface...
						usAnimSurface = DetermineSoldierAnimationSurface( pSoldier, usAnimState );
						// Get structure ref...
						pStructureFileRef = GetAnimationStructureRef( pSoldier->identity().id(), usAnimSurface, usAnimState );

						// Check each struct in each direction
						for ( cnt3 = 0; cnt3 < NUM_WORLD_DIRECTIONS; ++cnt3 )
						{
							if (OkayToAddStructureToWorld( sGridNo, pSoldier->position().level(), &(pStructureFileRef->pDBStructureRef[gOneCDirection[ cnt3 ]]), usOKToAddStructID ) )
							{
								fDirectionFound = TRUE;
								break;
							}
						}
					}
					else
					{
						fDirectionFound = TRUE;
						cnt3 = (UINT8)Random( 8 );
					}

					if ( fDirectionFound )
					{
						if ( fClosestToMerc == 1 )
						{
							uiRange = GetRangeInCellCoordsFromGridNoDiff( pSoldier->position().gridNo(), sGridNo );
						}
						else if ( fClosestToMerc == 2 )
						{
							uiRange = GetRangeInCellCoordsFromGridNoDiff( pSoldier->position().gridNo(), sGridNo ) + GetRangeInCellCoordsFromGridNoDiff( sSweetGridNo, sGridNo );
						}
						else
						{
							//uiRange = GetRangeInCellCoordsFromGridNoDiff( sSweetGridNo, sGridNo );
							uiRange = abs((sSweetGridNo / MAXCOL) - (sGridNo / MAXCOL)) +
								abs((sSweetGridNo % MAXROW) - (sGridNo % MAXROW));
						}

						if ( uiRange < uiLowestRange || (uiRange == uiLowestRange && PythSpacesAway( pSoldier->position().gridNo(), sGridNo ) < PythSpacesAway( pSoldier->position().gridNo(), sLowestGridNo ) ) )
						{
							ubBestDirection = (UINT8)cnt3;
							sLowestGridNo		= sGridNo;
							uiLowestRange		= uiRange;
							fFound = TRUE;
						}
					}
				}
			}
		}
	}
	gubNPCAPBudget = ubSaveNPCAPBudget;
	gubNPCDistLimit = ubSaveNPCDistLimit;
	if ( fFound )
	{
		// Set direction we chose...
		*pubDirection = ubBestDirection;

		return( sLowestGridNo );
	}
	else
	{
		return( NOWHERE );
	}
}


INT32 FindGridNoFromSweetSpotExcludingSweetSpot( TacticalActor *pSoldier, INT32 sSweetGridNo, INT8 ubRadius, UINT8 *pubDirection )
{
	INT16	sTop, sBottom;
	INT16	sLeft, sRight;
	INT16	cnt1, cnt2;
	INT32		sGridNo = NOWHERE;
	INT32		uiRange, uiLowestRange = 999999;
	INT32		sLowestGridNo = NOWHERE;
	INT32					leftmost;
	BOOLEAN	fFound = FALSE;


	sTop		= ubRadius;
	sBottom = -ubRadius;
	sLeft	= - ubRadius;
	sRight	= ubRadius;

	uiLowestRange = 999999;

	for( cnt1 = sBottom; cnt1 <= sTop; cnt1++ )
	{
		leftmost = ( ( sSweetGridNo + ( WORLD_COLS * cnt1 ) )/ WORLD_COLS ) * WORLD_COLS;

		for( cnt2 = sLeft; cnt2 <= sRight; cnt2++ )
		{
			sGridNo = sSweetGridNo + ( WORLD_COLS * cnt1 ) + cnt2;

			if ( sSweetGridNo == sGridNo )
			{
				continue;
			}

			if ( sGridNo >=0 && sGridNo < WORLD_MAX &&
					sGridNo >= leftmost && sGridNo < ( leftmost + WORLD_COLS ) )
			{

					// Go on sweet stop
					if ( NewOKDestination( pSoldier, sGridNo, TRUE, pSoldier->position().level() ) )
					{
						uiRange = GetRangeInCellCoordsFromGridNoDiff( sSweetGridNo, sGridNo );

						if ( uiRange < uiLowestRange )
						{
							sLowestGridNo = sGridNo;
							uiLowestRange = uiRange;

							fFound = TRUE;
						}
					}
			}
		}

	}

	if ( fFound )
	{
		// Set direction to center of map!
		*pubDirection =	(UINT8)GetDirectionToGridNoFromGridNo( sLowestGridNo, ( ( ( WORLD_ROWS / 2 ) * WORLD_COLS ) + ( WORLD_COLS / 2 ) ) );

		return( sLowestGridNo );
	}
	else
	{
		return( NOWHERE );
	}
}


INT32 FindGridNoFromSweetSpotExcludingSweetSpotInQuardent( TacticalActor *pSoldier, INT32 sSweetGridNo, INT8 ubRadius, UINT8 *pubDirection, INT8 ubQuardentDir )
{
	INT16	sTop, sBottom;
	INT16	sLeft, sRight;
	INT16	cnt1, cnt2;
	INT32		sGridNo = NOWHERE;
	INT32		uiRange, uiLowestRange = 999999;
	INT32		sLowestGridNo = NOWHERE;
	INT32					leftmost;
	BOOLEAN	fFound = FALSE;


	sTop		= ubRadius;
	sBottom = -ubRadius;
	sLeft	= - ubRadius;
	sRight	= ubRadius;

	// Switch on quadrent
	if ( ubQuardentDir == SOUTHEAST )
	{
		sBottom = 0;
		sLeft = 0;
	}

	uiLowestRange = 999999;

	for( cnt1 = sBottom; cnt1 <= sTop; cnt1++ )
	{
		leftmost = ( ( sSweetGridNo + ( WORLD_COLS * cnt1 ) )/ WORLD_COLS ) * WORLD_COLS;

		for( cnt2 = sLeft; cnt2 <= sRight; cnt2++ )
		{
			sGridNo = sSweetGridNo + ( WORLD_COLS * cnt1 ) + cnt2;

			if ( sSweetGridNo == sGridNo )
			{
				continue;
			}

			if ( sGridNo >=0 && sGridNo < WORLD_MAX &&
					sGridNo >= leftmost && sGridNo < ( leftmost + WORLD_COLS ) )
			{

					// Go on sweet stop
					if ( NewOKDestination( pSoldier, sGridNo, TRUE, pSoldier->position().level() ) )
					{
						uiRange = GetRangeInCellCoordsFromGridNoDiff( sSweetGridNo, sGridNo );

						if ( uiRange < uiLowestRange )
						{
							sLowestGridNo = sGridNo;
							uiLowestRange = uiRange;
							fFound = TRUE;
						}
					}
			}
		}

	}

	if ( fFound )
	{
		// Set direction to center of map!
		*pubDirection =	(UINT8)GetDirectionToGridNoFromGridNo( sLowestGridNo, ( ( ( WORLD_ROWS / 2 ) * WORLD_COLS ) + ( WORLD_COLS / 2 ) ) );

		return( sLowestGridNo );
	}
	else
	{
		return( NOWHERE );
	}
}


BOOLEAN CanSoldierReachGridNoInGivenTileLimit( TacticalActor *pSoldier, INT32 sGridNo, INT16 sMaxTiles, INT8 bLevel )
{
	INT32 iNumTiles;
	INT32 sActionGridNo = NOWHERE;
	UINT8	ubDirection;

	if ( pSoldier->position().level() != bLevel )
	{
		return( FALSE );
	}

	sActionGridNo =	FindAdjacentGridEx( pSoldier, sGridNo, &ubDirection, NULL, FALSE, FALSE );

	if ( sActionGridNo == -1 )
	{
		sActionGridNo = sGridNo;
	}

	if ( sActionGridNo == pSoldier->position().gridNo() )
	{
		return( TRUE );
	}

	iNumTiles = FindBestPath( pSoldier, sActionGridNo, pSoldier->position().level(), WALKING, NO_COPYROUTE, PATH_IGNORE_PERSON_AT_DEST );

	if ( iNumTiles <= sMaxTiles && iNumTiles != 0 )
	{
		return( TRUE );
	}
	else
	{
		return( FALSE );
	}
}


INT32 FindRandomGridNoFromSweetSpot( TacticalActor *pSoldier, INT32 sSweetGridNo, INT8 ubRadius, UINT8 *pubDirection )
{
	INT16		sX, sY;
	INT32		sGridNo = NOWHERE;
	INT32					leftmost;
	BOOLEAN	fFound = FALSE;
	UINT32		cnt = 0;
	TacticalActor soldier;
	INT16 ubSaveNPCAPBudget;
	UINT8 ubSaveNPCDistLimit;
	INT32		sTop, sBottom;
	INT32		sLeft, sRight;
	INT32		cnt1, cnt2;
	//DBrot: More Rooms
	//UINT8	ubRoomNum;
	UINT16 usRoomNum;

	//Save AI pathing vars.	changing the distlimit restricts how
	//far away the pathing will consider.
	ubSaveNPCAPBudget = gubNPCAPBudget;
	ubSaveNPCDistLimit = gubNPCDistLimit;
	gubNPCAPBudget = 0;
	gubNPCDistLimit = ubRadius;

	//create dummy soldier, and use the pathing to determine which nearby slots are
	//reachable.
	soldier.position().level() = 0;
	soldier.roster().team() = 1;
	soldier.position().gridNo() = sSweetGridNo;

	sTop		= ubRadius;
	sBottom = -ubRadius;
	sLeft	= - ubRadius;
	sRight	= ubRadius;

	// ATE: CHECK FOR BOUNDARIES!!!!!!
	for( cnt1 = sBottom; cnt1 <= sTop; cnt1++ )
	{
		leftmost = ( ( sSweetGridNo + ( WORLD_COLS * cnt1 ) )/ WORLD_COLS ) * WORLD_COLS;

		for( cnt2 = sLeft; cnt2 <= sRight; cnt2++ )
		{
			sGridNo = sSweetGridNo + ( WORLD_COLS * cnt1 ) + cnt2;
			if( sGridNo >=0 && sGridNo < WORLD_MAX && sGridNo >= leftmost && sGridNo < ( leftmost + WORLD_COLS ) )
			{
				gpWorldLevelData[ sGridNo ].uiFlags &= (~MAPELEMENT_REACHABLE);
			}
		}
	}

	//Now, find out which of these gridnos are reachable
	//(use the fake soldier and the pathing settings)
	FindBestPath( &soldier, GRIDSIZE, 0, WALKING, COPYREACHABLE, ( PATH_IGNORE_PERSON_AT_DEST | PATH_THROUGH_PEOPLE ) );//dnl ch50 071009

	do
	{
		sX = (UINT16)Random( ubRadius );
		sY = (UINT16)Random( ubRadius );

		leftmost = ( ( sSweetGridNo + ( WORLD_COLS * sY ) )/ WORLD_COLS ) * WORLD_COLS;

		sGridNo = sSweetGridNo + ( WORLD_COLS * sY ) + sX;

		if ( sGridNo >=0 && sGridNo < WORLD_MAX &&
				sGridNo >= leftmost && sGridNo < ( leftmost + WORLD_COLS )
				&& gpWorldLevelData[ sGridNo ].uiFlags & MAPELEMENT_REACHABLE )
		{
			// Go on sweet stop
			if ( NewOKDestination( pSoldier, sGridNo, TRUE , pSoldier->position().level()) )
			{
				// If we are a crow, we need this additional check
				if ( pSoldier->identity().bodyType() == CROW )
				{
					if ( !InARoom( sGridNo, &usRoomNum ) )
					{
						fFound = TRUE;
					}
				}
				else
				{
					fFound = TRUE;
				}
			}
		}

		cnt++;

		if ( cnt > 2000 )
		{
			return( NOWHERE );
		}

	} while( !fFound );

	// Set direction to center of map!
	*pubDirection =	(UINT8)GetDirectionToGridNoFromGridNo( sGridNo, ( ( ( WORLD_ROWS / 2 ) * WORLD_COLS ) + ( WORLD_COLS / 2 ) ) );

	gubNPCAPBudget = ubSaveNPCAPBudget;
	gubNPCDistLimit = ubSaveNPCDistLimit;

	return( sGridNo );

}

// Flugente: I've altered this function in two ways:
// 1. The gridno is now drawn from the entirety of the circle - not just for sX and sY being positive
// 2. The direction now points to sSweetGridNo, center of the circle, instead of the map center
INT32 FindRandomGridNoFromSweetSpotExcludingSweetSpot( TacticalActor *pSoldier, INT32 sSweetGridNo, INT8 ubRadius, UINT8 *pubDirection )
{
	INT16	sX, sY;
	INT32	sGridNo = NOWHERE;
	BOOLEAN	fFound = FALSE;
	UINT32	cnt = 0;

	do
	{
		sX = (UINT16)Random( 2 * ubRadius ) - ubRadius;
		sY = (UINT16)Random( 2 * ubRadius ) - ubRadius;
		
		sGridNo = sSweetGridNo + (WORLD_COLS * sY ) + sX;
		
		if ( sGridNo == sSweetGridNo || TileIsOutOfBounds( sGridNo ) || PythSpacesAway( sGridNo, sSweetGridNo ) >= ubRadius || !IsLocationSittable( sGridNo, 0 ) )
			sGridNo = NOWHERE;
		else
		{
			// Go on sweet stop
			if ( NewOKDestination( pSoldier, sGridNo, TRUE, pSoldier->position().level() ) )
			{
				fFound = TRUE;
			}
		}

		++cnt;

		if ( cnt > 2000 )
		{
			return( NOWHERE );
		}
	} while( !fFound );

	// Set direction to center of map!
	*pubDirection = (UINT8)GetDirectionToGridNoFromGridNo( sGridNo, sSweetGridNo );

	return( sGridNo );
}

// Flugente: returns random gridno in a circle around sCenterGridNo with radius uOuterRadius that is not inside the circle with radius uInnerRadius
INT32 FindRandomGridNoBetweenCircles( INT32 sCenterGridNo, UINT8 uInnerRadius, UINT8 uOuterRadius, UINT8& urDirection )
{
	INT16	sX, sY;
	INT32	sGridNo = NOWHERE;
	BOOLEAN	fFound = FALSE;
	UINT32	cnt = 0;

	if ( uInnerRadius >= uOuterRadius )
		return NOWHERE;

	do
	{
		/*sX = (UINT16)Random( 2 * (uOuterRadius - uInnerRadius) ) - (uOuterRadius - uInnerRadius);
		sY = (UINT16)Random( 2 * (uOuterRadius - uInnerRadius) ) - (uOuterRadius - uInnerRadius);

		if ( sX > 0 )
			sX += uInnerRadius;
		else
			sX -= uInnerRadius;

		if ( sY > 0 )
			sY += uInnerRadius;
		else
			sY -= uInnerRadius;*/

		sX = (UINT16)Random( 2 * uOuterRadius ) - uOuterRadius;
		sY = (UINT16)Random( 2 * uOuterRadius ) - uOuterRadius;
		
		sGridNo = sCenterGridNo + (WORLD_COLS * sY) + sX;

		if ( TileIsOutOfBounds( sGridNo ) || Water( sGridNo, 0 ) || !IsLocationSittable( sGridNo, 0 ) || PythSpacesAway( sGridNo, sCenterGridNo ) <= uInnerRadius || PythSpacesAway( sGridNo, sCenterGridNo ) > uOuterRadius )
			sGridNo = NOWHERE;
		else
			fFound = TRUE;

		++cnt;

		if ( cnt > 2000 )
		{
			return(NOWHERE);
		}
	} while ( !fFound );

	// Set direction to center of map!
	urDirection = (UINT8)GetDirectionToGridNoFromGridNo( sGridNo, sCenterGridNo );

	return(sGridNo);
}

BOOLEAN InternalAddSoldierToSector(SoldierID ubID, BOOLEAN fCalculateDirection, BOOLEAN fUseAnimation, UINT16 usAnimState, UINT16 usAnimCode )
{
	UINT8	ubDirection = 0;
	UINT8	ubCalculatedDirection = 0;
	INT32	sGridNo = NOWHERE;
	INT32	sExitGridNo = NOWHERE;

	DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("InternalAddSoldierToSector"));

	TacticalActor *pSoldier =
		GetJa2SoldierRepository().resolve(ubID.i);

	if ( pSoldier->roster().active()	)
	{
#ifdef JA2UB
//Ja25 No meanwhiles in exp
#else
		// ATE: Make sure life of elliot is OK if from a meanwhile
		if ( AreInMeanwhile() && pSoldier->identity().profile() == ELLIOT )
		{
			if ( pSoldier->vitals().health() < OKLIFE )
			{
				pSoldier->vitals().health() = 25;
			}
		}
#endif
		// ADD SOLDIER TO SLOT!
		const TacticalEntityId actor =
			GetJa2TacticalEntityId(*pSoldier);
		if (pSoldier->status().flags() & SOLDIER_OFF_MAP)
		{
			AddJa2AwayTacticalActor(actor);

			// Guy is NOT "in sector"
			pSoldier->roster().inSector() = FALSE;

		}
		else
		{
			AddJa2ActiveTacticalActor(actor);

			// Add guy to sector flag
			pSoldier->roster().inSector() = TRUE;

		}

		// If a driver or passenger - stop here!
		if ( pSoldier->status().flags() & SOLDIER_DRIVER || pSoldier->status().flags() & SOLDIER_PASSENGER )
		{
			return( FALSE );
		}

		// Add to panel
		CheckForAndAddMercToTeamPanel( pSoldier );

		pSoldier->dialogue().clearSaid(SOLDIER_QUOTE_SAID_SPOTTING_CREATURE_ATTACK);
		pSoldier->dialogue().clearSaid(SOLDIER_QUOTE_SAID_SMELLED_CREATURE);
		pSoldier->dialogue().clearSaid(SOLDIER_QUOTE_SAID_WORRIED_ABOUT_CREATURES);

		BOOLEAN gfEnteredFromTacticalPlacement = FALSE;
		// Add to interface if the are ours
		if ( pSoldier->roster().team() == CREATURE_TEAM )
		{
			sGridNo = FindGridNoFromSweetSpotWithStructData( pSoldier, STANDING, pSoldier->deployment().insertionGrid(), 7, &ubCalculatedDirection, FALSE );
			if( fCalculateDirection )
				ubDirection = ubCalculatedDirection;
			else
			{
				// Override calculated direction if we were told to....
				if ( pSoldier->deployment().insertionDirection() >= 100 )
				{
					pSoldier->deployment().insertionDirection() -= 100;
				}
				ubDirection = pSoldier->deployment().insertionDirection();
			}
		}
		else
		{			
			if(TileIsOutOfBounds(pSoldier->deployment().insertionGrid()))
			{ //Add the soldier to the respective entrypoint.	This is an error condition.
				// So treat it like an error already then
				
				// WANNE: ASSERTION: Removed the assertion until we find the bug!
				//Assert(0);
				// An off-world insertion gridno places a COUNTED enemy off the map:
				// NumCapableEnemyInSector still counts it (so the battle never ends) but it
				// has no render node -> invisible & unkillable (ghost enemy). Re-point so the
				// soldier always materializes: prefer the soldier's INTENDED entry edge (so a
				// south-inserting enemy still shows at the south edge, not teleported to the
				// middle of the map), and fall back to map center only if that edge's
				// entrypoint is itself unset.
				INT16 sRecover;
				switch( pSoldier->deployment().strategicInsertionCode() )
				{
					case INSERTION_CODE_NORTH: sRecover = gMapInformation.sNorthGridNo; break;
					case INSERTION_CODE_SOUTH: sRecover = gMapInformation.sSouthGridNo; break;
					case INSERTION_CODE_EAST:  sRecover = gMapInformation.sEastGridNo;  break;
					case INSERTION_CODE_WEST:  sRecover = gMapInformation.sWestGridNo;  break;
					default:                   sRecover = gMapInformation.sCenterGridNo; break;
				}
				if( TileIsOutOfBounds( sRecover ) ) sRecover = gMapInformation.sCenterGridNo;
				if( TileIsOutOfBounds( sRecover ) ) sRecover = (WORLD_ROWS * WORLD_COLS + WORLD_COLS) / 2;
				pSoldier->deployment().insertionGrid() = sRecover;
			}
			if( pSoldier->status().flags() & SOLDIER_VEHICLE )
			{
				sGridNo = FindGridNoFromSweetSpotWithStructDataUsingGivenDirectionFirst( pSoldier, STANDING, pSoldier->deployment().insertionGrid(), 12, &ubCalculatedDirection, FALSE, pSoldier->deployment().insertionDirection() );
				// ATE: Override insertion direction				
				if (TileIsOutOfBounds(sGridNo))
				{
					// Well, we gotta place this soldier/vehicle somewhere.	Just use the first position for now
					sGridNo = pSoldier->position().gridNo() = pSoldier->deployment().insertionGrid();
				}
				else
				{
					pSoldier->deployment().insertionDirection() = ubCalculatedDirection;
				}
			}
			else
			{
				if ( ( is_client && (pSoldier->deployment().strategicInsertionCode() == INSERTION_CODE_GRIDNO) ) || ( pSoldier->featureFlags().secondaryFlags() & SOLDIER_CONCEALINSERTION ) )
				{
					sGridNo = pSoldier->deployment().insertionGrid();
					ubCalculatedDirection = pSoldier->position().direction();
				}
				else 
					sGridNo = FindGridNoFromSweetSpot( pSoldier, pSoldier->deployment().insertionGrid(), 7, &ubCalculatedDirection );
				//hayden
				// ATE: Error condition - if nowhere use insertion gridno!				
				if (TileIsOutOfBounds(sGridNo))
				{
					sGridNo = pSoldier->deployment().insertionGrid();
				}
			}

			// Flugente: campaign stats
			if ( pSoldier->featureFlags().primaryFlags() & SOLDIER_AIRDROP )
				gCurrentIncident.usIncidentFlags |= INCIDENT_AIRDROP;

			// problem: soldiers already present in a sector have ubStrategicInsertionCode = 0, which is INSERTION_CODE_NORTH - but they don't actually come from north, as they are already present
			// we thus count them as coming from north if they have valid usStrategicInsertionData
			if ( pSoldier->deployment().strategicInsertionCode() == INSERTION_CODE_NORTH && pSoldier->deployment().strategicInsertionData() )//|| pSoldier->sGridNo != NOWHERE )
			{
				if ( pSoldier->roster().side() == gbPlayerNum )
					gCurrentIncident.usIncidentFlags |= INCIDENT_ATTACKDIR_NORTH;
				else if ( !pSoldier->aiBehavior().neutral() )
					gCurrentIncident.usIncidentFlags |= INCIDENT_ATTACKDIR_NORTH_ENEMY;
			}
			else if ( pSoldier->deployment().strategicInsertionCode() == INSERTION_CODE_SOUTH )
			{
				if ( pSoldier->roster().side() == gbPlayerNum )
					gCurrentIncident.usIncidentFlags |= INCIDENT_ATTACKDIR_SOUTH;
				else if ( !pSoldier->aiBehavior().neutral() )
					gCurrentIncident.usIncidentFlags |= INCIDENT_ATTACKDIR_SOUTH_ENEMY;
			}
			else if ( pSoldier->deployment().strategicInsertionCode() == INSERTION_CODE_EAST )
			{
				if ( pSoldier->roster().side() == gbPlayerNum )
					gCurrentIncident.usIncidentFlags |= INCIDENT_ATTACKDIR_EAST;
				else if ( !pSoldier->aiBehavior().neutral() )
					gCurrentIncident.usIncidentFlags |= INCIDENT_ATTACKDIR_EAST_ENEMY;
			}
			else if ( pSoldier->deployment().strategicInsertionCode() == INSERTION_CODE_WEST )
			{
				if ( pSoldier->roster().side() == gbPlayerNum )
					gCurrentIncident.usIncidentFlags |= INCIDENT_ATTACKDIR_WEST;
				else if ( !pSoldier->aiBehavior().neutral() )
					gCurrentIncident.usIncidentFlags |= INCIDENT_ATTACKDIR_WEST_ENEMY;
			}

			// add this flag whenever we enter strategically enter a sector (= we attack a sector)
			pSoldier->featureFlags().primaryFlags() |= SOLDIER_ASSAULT_BONUS;
			
			// Override calculated direction if we were told to....
			if ( pSoldier->deployment().insertionDirection() >= 100 )
			{
				pSoldier->deployment().insertionDirection() = pSoldier->deployment().insertionDirection() - 100;
				fCalculateDirection = FALSE;
				gfEnteredFromTacticalPlacement = TRUE;
			}

			if ( fCalculateDirection )
			{
				ubDirection = ubCalculatedDirection;

				// Check if we need to get direction from exit grid...
				if ( pSoldier->deployment().useExitGridForReentryDirection() )
				{
					pSoldier->deployment().useExitGridForReentryDirection() = FALSE;

					// OK, we know there must be an exit gridno SOMEWHERE close...
					sExitGridNo = FindClosestExitGrid( pSoldier, sGridNo, 10 );
					
					if (!TileIsOutOfBounds(sExitGridNo))
					{
						// We found one
						// Calculate direction...
						ubDirection = (UINT8)GetDirectionToGridNoFromGridNo( sExitGridNo, sGridNo );
					}
				}
			}
			else
			{
				ubDirection = pSoldier->deployment().insertionDirection();
			}
		}

		//Add
		if(gTacticalStatus.uiFlags & LOADING_SAVED_GAME || (pSoldier->deployment().strategicInsertionCode() == INSERTION_CODE_GRIDNO && !gfHandleHeli && !gfEnteredFromTacticalPlacement))
			AddSoldierToSectorGridNo( pSoldier, sGridNo, pSoldier->position().direction(), TRUE, -1, 0);//shadooow: hack to make sure animations aren't changed
		else
			AddSoldierToSectorGridNo( pSoldier, sGridNo, ubDirection, fUseAnimation, usAnimState, usAnimCode );

		// SANDRO - only do this if we are not loading the game (we keep this value saved)
		if( !(gTacticalStatus.uiFlags & LOADING_SAVED_GAME ) )
		{
			CheckForPotentialAddToBattleIncrement( pSoldier );
		}

		return( TRUE );
	}

	return( FALSE );
}

BOOLEAN AddSoldierToSector( SoldierID ubID )
{
	DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("AddSoldierToSector"));
	return( InternalAddSoldierToSector( ubID, TRUE, FALSE, 0 , 0) );
}

BOOLEAN AddSoldierToSectorNoCalculateDirection( UINT16 ubID )
{
	DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("AddSoldierToSectorNoCalculateDirection"));
	return( InternalAddSoldierToSector( ubID, FALSE, FALSE, 0, 0 ) );
}

BOOLEAN AddSoldierToSectorNoCalculateDirectionUseAnimation( UINT16 ubID, UINT16 usAnimState, UINT16 usAnimCode )
{
	DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("AddSoldierToSectorNoCalculateDirectionUseAnimation"));
	return( InternalAddSoldierToSector( ubID, FALSE, TRUE, usAnimState, usAnimCode ) );
}


void InternalSoldierInSectorSleep( TacticalActor *pSoldier, INT32 sGridNo, BOOLEAN fDoTransition )
{
	INT16 sWorldX, sWorldY;
	UINT8	ubNewDirection;
	INT32	sGoodGridNo = NOWHERE;
	UINT16	usAnim = SLEEPING;

	if ( !pSoldier->roster().inSector() )
	{
		return;
	}

	if ( AM_AN_EPC( pSoldier ) )
	{
	usAnim = STANDING;
	}

	// OK, look for suitable placement....
	sGoodGridNo = FindGridNoFromSweetSpotWithStructData( pSoldier, usAnim, sGridNo, 5, &ubNewDirection, FALSE );
	ConvertGridNoToCenterCellXY(sGoodGridNo, &sWorldX, &sWorldY);

	(void)TacticalActorWorldPlacement::setPosition(*pSoldier, sWorldX, sWorldY );

	(void)TacticalActorOrientation::setDirection(*pSoldier, ubNewDirection );
	(void)TacticalActorOrientation::setDesiredDirection(*pSoldier, ubNewDirection );

	//pSoldier->pathing().desiredDirection() = pSoldier->ubDirection;

	if ( AM_AN_EPC( pSoldier ) )
	{
		TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  STANDING, 1, TRUE );
	}
	else
	{
		if ( fDoTransition )
		{
			TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  GOTO_SLEEP, 1, TRUE );
		}
		else
		{
			TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  SLEEPING, 1, TRUE );
		}
	}
}

void SoldierInSectorIncompaciated( TacticalActor *pSoldier, INT32 sGridNo )
{
	INT16 sWorldX, sWorldY;
	UINT8	ubNewDirection;
	INT32 sGoodGridNo = NOWHERE;

	if ( !pSoldier->roster().inSector() )
	{
		return;
	}

	// OK, look for suitable placement....
	sGoodGridNo = FindGridNoFromSweetSpotWithStructData( pSoldier, STAND_FALLFORWARD_STOP, sGridNo, 5, &ubNewDirection, FALSE );
	ConvertGridNoToCenterCellXY(sGoodGridNo, &sWorldX, &sWorldY);

	(void)TacticalActorWorldPlacement::setPosition(*pSoldier, sWorldX, sWorldY );

	(void)TacticalActorOrientation::setDirection(*pSoldier, ubNewDirection );
	(void)TacticalActorOrientation::setDesiredDirection(*pSoldier, ubNewDirection );

	//pSoldier->pathing().desiredDirection() = pSoldier->ubDirection;

	TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  STAND_FALLFORWARD_STOP, 1, TRUE );
}


/*
void SoldierInSectorSleep( TacticalActor *pSoldier, INT16 sGridNo )
{
	InternalSoldierInSectorSleep( pSoldier, sGridNo, TRUE );
}
*/


void SoldierInSectorPatient( TacticalActor *pSoldier, INT32 sGridNo )
{
	INT16 sWorldX, sWorldY;
	UINT8	ubNewDirection;
	INT32 sGoodGridNo = NOWHERE;

	if ( !pSoldier->roster().inSector() )
	{
		return;
	}

	// OK, look for suitable placement....
	sGoodGridNo = FindGridNoFromSweetSpotWithStructData( pSoldier, BEING_PATIENT, sGridNo, 5, &ubNewDirection, FALSE );
	ConvertGridNoToCenterCellXY(sGoodGridNo, &sWorldX, &sWorldY);

	(void)TacticalActorWorldPlacement::setPosition(*pSoldier, sWorldX, sWorldY );

	(void)TacticalActorOrientation::setDirection(*pSoldier, ubNewDirection );
	(void)TacticalActorOrientation::setDesiredDirection(*pSoldier, ubNewDirection );

	//pSoldier->pathing().desiredDirection() = pSoldier->ubDirection;

	if ( !IS_MERC_BODY_TYPE( pSoldier ) )
	{
		TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  STANDING, 1, TRUE );
	}
	else
	{
		TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  BEING_PATIENT, 1, TRUE );
	}
}


void SoldierInSectorDoctor( TacticalActor *pSoldier, INT32 sGridNo )
{
	INT16 sWorldX, sWorldY;
	UINT8	ubNewDirection;
	INT32 sGoodGridNo = NOWHERE;

	if ( !pSoldier->roster().inSector() )
	{
		return;
	}

	// OK, look for suitable placement....
	sGoodGridNo = FindGridNoFromSweetSpotWithStructData( pSoldier, BEING_DOCTOR, sGridNo, 5, &ubNewDirection, FALSE );
	ConvertGridNoToCenterCellXY(sGoodGridNo, &sWorldX, &sWorldY);

	(void)TacticalActorWorldPlacement::setPosition(*pSoldier, sWorldX, sWorldY );

	(void)TacticalActorOrientation::setDirection(*pSoldier, ubNewDirection );
	(void)TacticalActorOrientation::setDesiredDirection(*pSoldier, ubNewDirection );

	//pSoldier->pathing().desiredDirection() = pSoldier->ubDirection;

	if ( !IS_MERC_BODY_TYPE( pSoldier ) )
	{
		TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  STANDING, 1, TRUE );
	}
	else
	{
		TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  BEING_DOCTOR, 1, TRUE );
	}
}


void SoldierInSectorRepair( TacticalActor *pSoldier, INT32 sGridNo )
{
	INT16 sWorldX, sWorldY;
	UINT8	ubNewDirection;
	INT32 sGoodGridNo = NOWHERE;

	if ( !pSoldier->roster().inSector() )
	{
		return;
	}

	// OK, look for suitable placement....
	sGoodGridNo = FindGridNoFromSweetSpotWithStructData( pSoldier, BEING_REPAIRMAN, sGridNo, 5, &ubNewDirection, FALSE );
	ConvertGridNoToCenterCellXY(sGoodGridNo, &sWorldX, &sWorldY);

	(void)TacticalActorWorldPlacement::setPosition(*pSoldier, sWorldX, sWorldY );

	(void)TacticalActorOrientation::setDirection(*pSoldier, ubNewDirection );
	(void)TacticalActorOrientation::setDesiredDirection(*pSoldier, ubNewDirection );

	//pSoldier->pathing().desiredDirection() = pSoldier->ubDirection;

	if ( !IS_MERC_BODY_TYPE( pSoldier ) )
	{
		TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  STANDING, 1, TRUE );
	}
	else
	{
		TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  BEING_REPAIRMAN, 1, TRUE );
	}
}


void AddSoldierToSectorGridNo( TacticalActor *pSoldier, INT32 sGridNo, UINT8 ubDirection, BOOLEAN fUseAnimation, UINT16 usAnimState, UINT16 usAnimCode )
{
	INT16 sWorldX, sWorldY;
	INT32	sNewGridNo = NOWHERE;
	UINT8	ubNewDirection;
	UINT8	ubInsertionCode;
	BOOLEAN fUpdateFinalPosition = TRUE;

	DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("AddSoldierToSectorGridNo"));

	// Add merc to gridno
	ConvertGridNoToCenterCellXY(sGridNo, &sWorldX, &sWorldY);

	// Set reserved location!
	pSoldier->movement().reservedGrid() = NOWHERE;

	// Save OLD insertion code.. as this can change...
	ubInsertionCode = pSoldier->deployment().strategicInsertionCode();

	// Remove any pending animations
	pSoldier->animationIntent().clearPendingAnimations();
	pSoldier->animationIntent().clearPendingDirection();
	pSoldier->pendingAction().clearAction();

	//If we are not loading a saved game
	if( (gTacticalStatus.uiFlags & LOADING_SAVED_GAME ) )
	{
		// Set final dest to be the same...
		fUpdateFinalPosition = FALSE;
	}

	// Flugente: if we are airdropping, center screen on the action and remove soldier initially. He will be dropped into the sector by the helicopter
	if ( pSoldier->featureFlags().primaryFlags() & SOLDIER_AIRDROP )
	{
		pSoldier->featureFlags().primaryFlags() &= ~SOLDIER_AIRDROP;

		if ((gGameExternalOptions.ubSkyriderHotLZ == 1 || gGameExternalOptions.ubSkyriderHotLZ == 3))
		{
			gfIgnoreScrolling = FALSE;
			INT16 sNewCenterWorldX, sNewCenterWorldY;
			ConvertGridNoToCenterCellXY( sGridNo, &sNewCenterWorldX, &sNewCenterWorldY );

			if ( gpBattleEventObserver != NULL )
			{
				gpBattleEventObserver->cameraToPlace( sGridNo, FALSE );
			}
			SetRenderCenter( sNewCenterWorldX, sNewCenterWorldY );
			gfIgnoreScrolling = TRUE;
			
			(void)TacticalActorWorldPlacement::removeFromGrid(*pSoldier );
			pSoldier->roster().inSector() = FALSE;

			return;
		}
	}

	// If this is a special insertion location, get path!
	if ( ubInsertionCode == INSERTION_CODE_ARRIVING_GAME )
	{
		(void)TacticalActorWorldPlacement::setPosition(*pSoldier, sWorldX, sWorldY, fUpdateFinalPosition, fUpdateFinalPosition );
		(void)TacticalActorOrientation::setDirection(*pSoldier, ubDirection );
		(void)TacticalActorOrientation::setDesiredDirection(*pSoldier, ubDirection );
	}
	else if ( ubInsertionCode == INSERTION_CODE_CHOPPER )
	{

	}
	else
	{
		(void)TacticalActorWorldPlacement::setPosition(*pSoldier, sWorldX, sWorldY, fUpdateFinalPosition, fUpdateFinalPosition );

		//if we are loading, dont set the direction ( they are already set )
		if( !(gTacticalStatus.uiFlags & LOADING_SAVED_GAME ) )
		{
			(void)TacticalActorOrientation::setDirection(*pSoldier, ubDirection );

			(void)TacticalActorOrientation::setDesiredDirection(*pSoldier, ubDirection );
		}
	}

	if( !(gTacticalStatus.uiFlags & LOADING_SAVED_GAME ) )
	{
		if ( !( pSoldier->status().flags() & SOLDIER_DEAD ) )
		{
			if ( pSoldier->roster().team() == gbPlayerNum )
			{
				if ( !( pSoldier->featureFlags().secondaryFlags() & SOLDIER_CONCEALINSERTION ) )
					RevealRoofsAndItems( pSoldier, TRUE, FALSE, pSoldier->position().level(), TRUE );

				// ATE: Patch fix: If we are in an non-interruptable animation, stop!
				if ( pSoldier->animationPlayback().state() == HOPFENCE )
				{
					pSoldier->animationActivity().nonInterruptible() = FALSE;
					(void)TacticalActorRouteExecution::settleIntoStationaryStance(*pSoldier);
				}

				(void)TacticalActorRouteExecution::stopAt(*pSoldier, sGridNo, ubDirection );
			}
		}

		// If just arriving, set a destination to walk into from!
		if ( ubInsertionCode == INSERTION_CODE_ARRIVING_GAME )
		{
			// Find a sweetspot near...
			sNewGridNo = FindGridNoFromSweetSpot( pSoldier, gMapInformation.sNorthGridNo, 4, &ubNewDirection );
			(void)TacticalActorRouteExecution::requestPath(*pSoldier, sNewGridNo, WALKING );
		}

		// If he's an enemy... set presence
		if ( !pSoldier->aiBehavior().neutral() && (pSoldier->roster().side() != gbPlayerNum ) )
		{
			// ATE: Added if not bloodcats
			// only do this once they are seen.....
			if ( pSoldier->identity().bodyType() != BLOODCAT )
			{
				SetEnemyPresence( );
				// ary-05/05/2009 : add forced turn mode : note : not for bloodcats..
				//  : note : no forced turn mode option for Multi Player
				if ( is_networked ) gGameSettings.fOptions[ TOPTION_TOGGLE_TURN_MODE ] = FALSE;
				if ( gGameSettings.fOptions[ TOPTION_TOGGLE_TURN_MODE ])
				{
					ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, pMessageStrings[ MSG_FTM_ENTER_COMBAT ] );

					// Flugente 2018-03-11: this part is problematic. If the enemy enters combat first, it is possible for enemie groups that are already present to be counted as pending
					// reinfocements, causing them to spawn at the edges of a sector instead.
					// I am thus changing this so that the player team always gets the first turn if combat has not yet been started
					if ( !(IsJa2TacticalCombatActive()) || Random( 100 ) >= Random( 100 ) )
						EnterCombatMode( OUR_TEAM );
					else
						EnterCombatMode( ENEMY_TEAM );
				}
			}
		}
	}

	if ( !( pSoldier->status().flags() & SOLDIER_DEAD ) )
	{
		//if we are loading a 'pristine' map ( ie, not loading a saved game )
		if( !(gTacticalStatus.uiFlags & LOADING_SAVED_GAME ) )
		{
			// ATE: Double check if we are on the roof that there is a roof there!
			if ( pSoldier->position().level() == 1 )
			{
				if ( !FindStructure( pSoldier->position().gridNo(), STRUCTURE_ROOF ) )
				{
					(void)TacticalActorWorldPlacement::setHeight(*pSoldier, (FLOAT)( 0 )	);
				}
			}

			if ( ubInsertionCode != INSERTION_CODE_ARRIVING_GAME )
			{
				// default to standing on arrival
				if ( pSoldier->animationPlayback().state() != HELIDROP )
				{
#ifdef JA2UB				
					// DAVE!!!!
					if ( gfFirstTimeInGameHeliCrash && gGameUBOptions.InGameHeli == FALSE )
					{
						//should we be on our back or tummy
						if( Random( 100 ) < 50 )
							TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  STAND_FALLFORWARD_STOP, 1, TRUE );
						else
							 TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  FALLBACKHIT_STOP, 1, TRUE );

						pSoldier->collapseState().collapse();

					}					
					else if ( fUseAnimation )
					{
						TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  usAnimState, usAnimCode, TRUE );
					}
					else if ( pSoldier->identity().bodyType() != CROW && ubInsertionCode != INSERTION_CODE_GRIDNO)
					{
						TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  STANDING, 1, TRUE );
					}
#else
					if ( fUseAnimation )
					{
						TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  usAnimState, usAnimCode, TRUE );
					}
					else if ( pSoldier->identity().bodyType() != CROW)
					{
						TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  STANDING, 1, TRUE );
					}
#endif
				}

				// ATE: if we are below OK life, make them lie down!
				if ( pSoldier->vitals().health() < OKLIFE )
				{
					SoldierInSectorIncompaciated( pSoldier, pSoldier->deployment().insertionGrid() );
				}
				else if ( pSoldier->assignment().isAsleep() == TRUE )
				{
					InternalSoldierInSectorSleep( pSoldier, pSoldier->deployment().insertionGrid(), FALSE );
				}
				else if ( IS_DOCTOR(pSoldier->assignment().current()) || pSoldier->assignment().current() == DOCTOR_MILITIA )
				{
					SoldierInSectorDoctor( pSoldier, pSoldier->deployment().insertionGrid() );
				}
				else if ( IS_PATIENT(pSoldier->assignment().current()) )
				{
					SoldierInSectorPatient( pSoldier, pSoldier->deployment().insertionGrid() );
				}
				else if ( IS_REPAIR(pSoldier->assignment().current()) )
				{
					SoldierInSectorRepair( pSoldier, pSoldier->deployment().insertionGrid() );
				}

		// ATE: Make sure movement mode is up to date!
				pSoldier->movement().mode() =	TacticalActorMobility::movementStateForCurrentStance(*pSoldier);

			}
		}
		else
		{
			// THIS ALL SHOULD HAVE BEEN HANDLED BY THE FACT THAT A GAME WAS LOADED

			//TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  pSoldier->animationPlayback().state(), pSoldier->animationPlayback().code(), TRUE );

			// if the merc had a final destination, get the merc walking there
			//if( pSoldier->pathing().finalDestinationGrid() != pSoldier->sGridNo )
			//{
			// Request the final insertion path here if this recovery is restored.
			//}
		}
	}
}




// IsMercOnTeam() checks to see if the passed in Merc Profile ID is currently on the player's team
BOOLEAN IsMercOnTeam(UINT8 ubMercID, BOOLEAN aAlreadyInCountry, BOOLEAN aAlive)
{
	TacticalActor *pTeamSoldier;
	SoldierID cnt = gTacticalStatus.Team[ OUR_TEAM ].bFirstID;
	SoldierID ubLastTeamID = gTacticalStatus.Team[ OUR_TEAM ].bLastID;

	// look for all mercs on the same team,
	for ( ; cnt <= ubLastTeamID; ++cnt )
	{
		pTeamSoldier = GetJa2SoldierRepository().resolve(cnt.i);
		if ( pTeamSoldier->identity().profile() == ubMercID && pTeamSoldier->roster().active() )
		{
			if ( aAlreadyInCountry && pTeamSoldier->assignment().current() == IN_TRANSIT )
				continue;

			if ( aAlive && pTeamSoldier->vitals().health() <= 0 )
				continue;

			return( TRUE );
		}
	}

	return(FALSE);
}


// GetSoldierIDFromMercID() Gets the Soldier ID from the Merc Profile ID, else returns NOBODY
SoldierID GetSoldierIDFromMercID(UINT8 ubMercID)
{
	TacticalActor		*pTeamSoldier = NULL;
	SoldierID cnt = gTacticalStatus.Team[OUR_TEAM].bFirstID;

	// look for all mercs on the same team,
	for ( ; cnt <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++cnt )
	{
		pTeamSoldier = GetJa2SoldierRepository().resolve(cnt.i);
		if ( pTeamSoldier->identity().profile() == ubMercID )
		{
			if( pTeamSoldier->roster().active() )
				return( cnt );
		}
	}

	return NOBODY;
}



