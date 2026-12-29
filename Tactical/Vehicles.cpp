#include "TacticalActorDamageResolution.h"
#include "TacticalActorAnimationTransitions.h"
#include "Soldier Profile Constants.h"
#include "TacticalActorEmploymentTypes.h"
#include "TacticalActorEvents.h"
#include "TacticalActorStateFlags.h"
#include "TacticalActorOrientation.h"
#include "TacticalActorRouteExecution.h"
#include "TacticalActorWorldPlacement.h"
	#include "Vehicles.h"
#include <array>
#include "TacticalActorRobotics.h"
#include "TacticalActorDamageFeedback.h"
#include "BattleEventObserver.h"
#include "TacticalWorldAdapter.h"
	#include "SaveLoadGame.h"
	#include "SaveSerializer.h"
	#include "Strategic Pathing.h"
	#include "Assignments.h"
	#include "Strategic Movement.h"
	#include "Squads.h"
	#include "Map Screen Helicopter.h"
	#include "Game Clock.h"
	#include "Overhead.h"
#include "SoldierRepository.h"
#include "TacticalEntityHost.h"
#include "VehiclePassengerHost.h"
	#include "Soldier Profile.h"
	#include "Sound Control.h"
	#include "Soldier Add.h"
	#include "Interface Panels.h"
	#include "strategic.h"
	#include "worlddef.h"
	#include "Isometric Utils.h"
	#include "message.h"
	#include "Interface.h"
	#include "random.h"
	#include "Text.h"
	#include "Explosion Control.h"
	#include "Animation Control.h"
	#include "strategicmap.h"
	#include "Interface Control.h"
	#include "Campaign Types.h"
	#include "Map Screen Interface.h"
	#include "jascreens.h"
	#include "screenids.h"
	#include "Quests.h"
	#include "Tactical Save.h"
	#include "Soldier macros.h"
	#include "opplist.h"
	#include "Soldier Ani.h"
	#include "GameSettings.h"
	#include "Queen Command.h"
#include "Points.h"
#include "Init.h"

//INT8 gubVehicleMovementGroups[ MAX_VEHICLES ];
std::vector<INT8>	gubVehicleMovementGroups (MAX_VEHICLES, 0);

// the list of vehicles
VEHICLETYPE *pVehicleList = NULL;

// number of vehicle slots on the list
UINT8 ubNumberOfVehicles = 0;

static_assert(
	MAX_VEHICLES == kJa2VehicleSlotCount,
	"JA2 vehicle count must match its pointer-free occupant host");
static_assert(
	MAXPASSENGERS == kJa2VehiclePassengerCapacity,
	"JA2 vehicle capacity must match its pointer-free occupant host");

// the squad mvt groups
extern INT8 SquadMovementGroups[ ];


NEW_CAR gNewVehicle[NUM_PROFILES];

TacticalActor* ResolveVehiclePassenger(
	INT32 iVehicleId, INT32 iSeatIndex )
{
	if( pVehicleList == NULL ||
		iVehicleId < 0 || iVehicleId >= ubNumberOfVehicles ||
		iSeatIndex < 0 || iSeatIndex >= MAXPASSENGERS ||
		pVehicleList[ iVehicleId ].fValid == FALSE )
	{
		return nullptr;
	}
	return ResolveJa2VehiclePassengerActor(
		static_cast<std::size_t>( iVehicleId ),
		static_cast<std::size_t>( iSeatIndex ) );
}

INT32 GetVehicleSeatingCapacity( INT32 iId )
{
	if ( pVehicleList == NULL || iId < 0 || iId >= ubNumberOfVehicles ||
		pVehicleList[ iId ].fValid == FALSE )
	{
		return( 0 );
	}

	const UINT8 vehicleType = pVehicleList[ iId ].ubVehicleType;
	if ( vehicleType >= NUM_PROFILES )
	{
		return( 0 );
	}

	const INT32 capacity =
		gNewVehicle[ vehicleType ].iNewSeatingCapacities;
	return capacity > 0 && capacity <= MAXPASSENGERS ? capacity : 0;
}

// Flugente 2013-05-12: saving and loading an array that is read from xml is utterly pointless. The loading function has to remain for compatibility reasons - please remove the next time savegame compatibility is broken
BOOLEAN LoadNewVehiclesToSaveGameFile( HWFILE hFile );

//ATE: These arrays below should all be in a large LUT which contains
// static info for each vehicle....

// the mvt groups associated with vehcile types
/*
INT32 iMvtTypes[]={
	CAR,	// eldorado
	CAR,	// hummer
	CAR,	// ice cream truck
	CAR,	// jeep
	CAR,	// tank

	AIR,	// helicopter

};

INT32 iSeatingCapacities[]={
	6, // eldorado
	6, // hummer
	6, // ice cream truck
	6, // jeep
	6, // tank
	6, // helicopter
};


INT32	iEnterVehicleSndID[] = {

	S_VECH1_INTO,
	S_VECH1_INTO,
	S_VECH1_INTO,
	S_VECH1_INTO,
	S_VECH1_INTO,
	S_VECH1_INTO,

};

INT32	iMoveVehicleSndID[] = {

	S_VECH1_MOVE,
	S_VECH1_MOVE,
	S_VECH1_MOVE,
	S_VECH1_MOVE,
	S_VECH1_MOVE,
	S_VECH1_MOVE,
};

UINT8 ubVehicleTypeProfileID[ ] = {

	PROF_ELDERODO,
	PROF_HUMMER,
	PROF_ICECREAM,
	NPC164,
	NPC164,
	PROF_HELICOPTER
};

*/

/*
// location of crits based on facing
INT8 bInternalCritHitsByLocation[ NUMBER_OF_EXTERNAL_HIT_LOCATIONS_ON_VEHICLE ][ NUMBER_OF_INTERNAL_HIT_LOCATIONS_IN_VEHICLE ]={
	{ ENGINE_HIT_LOCATION, ENGINE_HIT_LOCATION, CREW_COMPARTMENT_HIT_LOCATION,CREW_COMPARTMENT_HIT_LOCATION, RF_TIRE_HIT_LOCATION, LF_TIRE_HIT_LOCATION }, // front
	{ ENGINE_HIT_LOCATION, LF_TIRE_HIT_LOCATION, CREW_COMPARTMENT_HIT_LOCATION, CREW_COMPARTMENT_HIT_LOCATION, LR_TIRE_HIT_LOCATION, GAS_TANK_HIT_LOCATION}, // left side
	{ ENGINE_HIT_LOCATION, RF_TIRE_HIT_LOCATION, CREW_COMPARTMENT_HIT_LOCATION, CREW_COMPARTMENT_HIT_LOCATION, RR_TIRE_HIT_LOCATION, GAS_TANK_HIT_LOCATION}, // right side
	{ CREW_COMPARTMENT_HIT_LOCATION, CREW_COMPARTMENT_HIT_LOCATION, CREW_COMPARTMENT_HIT_LOCATION, RR_TIRE_HIT_LOCATION, LR_TIRE_HIT_LOCATION, GAS_TANK_HIT_LOCATION }, // rear
	{ ENGINE_HIT_LOCATION, RF_TIRE_HIT_LOCATION, LF_TIRE_HIT_LOCATION, RR_TIRE_HIT_LOCATION,LR_TIRE_HIT_LOCATION, GAS_TANK_HIT_LOCATION,}, // bottom side
	{ ENGINE_HIT_LOCATION, ENGINE_HIT_LOCATION, ENGINE_HIT_LOCATION, CREW_COMPARTMENT_HIT_LOCATION, CREW_COMPARTMENT_HIT_LOCATION, GAS_TANK_HIT_LOCATION }, // top
};
*/

// original armor values for vehicles
/*
	ELDORADO_CAR = 0,
	HUMMER,
	ICE_CREAM_TRUCK,
	JEEP_CAR,
	TANK_CAR,
	HELICOPTER,
*/
/*
INT16 sVehicleArmourType[ NUMBER_OF_TYPES_OF_VEHICLES ] =
{
	KEVLAR_VEST,			// El Dorado
	SPECTRA_VEST,			// Hummer
	KEVLAR_VEST,			// Ice cream truck
	KEVLAR_VEST,			// Jeep
	SPECTRA_VEST,			// Tank - do we want this?
	KEVLAR_VEST,			// Helicopter
};
*/

/*
INT16 sVehicleExternalOrigArmorValues[ NUMBER_OF_TYPES_OF_VEHICLES ][ NUMBER_OF_INTERNAL_HIT_LOCATIONS_IN_VEHICLE ]={
	{ 100,100,100,100,100,100 }, // helicopter
	{ 500,500,500,500,500,500 }, // hummer
};
*/

/*
// external armor values
INT16 sVehicleInternalOrigArmorValues[ NUMBER_OF_TYPES_OF_VEHICLES ][ NUMBER_OF_INTERNAL_HIT_LOCATIONS_IN_VEHICLE ]={
	{ 250,250,250,250,250,250 }, // eldorado
	{ 250,250,250,250,250,250 }, // hummer
	{ 250,250,250,250,250,250 }, // ice cream
	{ 250,250,250,250,250,250 }, // feep
	{ 850,850,850,850,850,850 }, // tank
	{ 50,50,50,50,50,50 }, // helicopter
};
*/

// ap cost per crit
#define COST_PER_ENGINE_CRIT 15
#define COST_PER_TIRE_HIT 5
//#define VEHICLE_MAX_INTERNAL 250


// set the driver of the vehicle
void SetDriver( INT32 iID, SoldierID ubID );

//void RemoveSoldierFromVehicleBetweenSectors( pSoldier, iId );

void TeleportVehicleToItsClosestSector( INT32 iVehicleId, UINT8 ubGroupID );

// Flugente 2013-05-12: saving and loading an array that is read from xml is utterly pointless. The loading function has to remain for compatibility reasons - please remove the next time savegame compatibility is broken
BOOLEAN LoadNewVehiclesToSaveGameFile( HWFILE hFile )
{
	UINT32	uiNumBytesRead;

	NEW_CAR tmp[NUM_PROFILES];

	FileRead( hFile, &tmp, sizeof( tmp), &uiNumBytesRead );
	if( uiNumBytesRead != sizeof( tmp ) )
	{
		return( FALSE );
	}
	return( TRUE );
}

void InitAVehicle(int index, int x, int y)
{
	gubVehicleMovementGroups[ index ] = CreateNewVehicleGroupDepartingFromSector( x, y, index );

	// Set persistent....
	GROUP *pGroup = GetGroup( gubVehicleMovementGroups[ index ] );
	AssertNotNIL(pGroup);
	pGroup->fPersistant = TRUE;
}


// Loop through and create a few soldier squad ID's for vehicles
void InitAllVehicles( )
{
	for( int cnt = 0; cnt <	MAX_VEHICLES; ++cnt )
		InitAVehicle(cnt, 1, 1);
}


void SetVehicleValuesIntoSoldierType( TacticalActor *pVehicle )
{
	//wcscpy( pVehicle->identity().name(), zVehicleName[ pVehicleList[ pVehicle->vehicleState().tacticalVehicleId() ].ubVehicleType ] );
	//wcscpy( pVehicle->identity().name(), gNewVehicle[ pVehicleList[ pVehicle->vehicleState().tacticalVehicleId() ].ubVehicleType ].NewVehicleName );
	wcsncpy( pVehicle->identity().name(), gNewVehicle[pVehicleList[pVehicle->vehicleState().tacticalVehicleId()].ubVehicleType].NewVehicleName, (sizeof(pVehicle->identity().name()) / sizeof(pVehicle->identity().name()[0]) - 1) );

	pVehicle->identity().profile() = pVehicleList[ pVehicle->vehicleState().tacticalVehicleId() ].ubProfileID;

	// Init fuel!
	pVehicle->vitals().breathReduction() = 10000;
	pVehicle->vitals().breath()	= 100;

	pVehicle->employment().mercenaryType() = MERC_TYPE__VEHICLE;
}

INT32 AddVehicleToList( INT16 sMapX, INT16 sMapY, INT32 sGridNo, UINT8 ubType )
{
	// insert this vehicle into the list
	// how many vehicles are there?
	INT32 iVehicleIdValue = -1;
	INT32 iCounter = 0, iCount = 0;
	VEHICLETYPE *pTempList = NULL;
	BOOLEAN fFoundEmpty = FALSE;
	GROUP *pGroup;

	if( pVehicleList != NULL )
	{
		// not the first, add to list
		for( iCounter = 0; iCounter < ubNumberOfVehicles ; ++iCounter )
		{
			// might have an empty slot
			if( pVehicleList[ iCounter ].fValid == FALSE )
			{
				iCount = iCounter;
				iCounter = ubNumberOfVehicles;
				fFoundEmpty = TRUE;
				iVehicleIdValue = iCount;
			}
		}
	}

	if( fFoundEmpty == FALSE )
	{
		iCount = ubNumberOfVehicles;
	}

	if( iCount >= MAX_VEHICLES )
	{
		return( -1 );
	}

	if( iCount == 0 )
	{
		pVehicleList = (VEHICLETYPE *) MemAlloc( sizeof( VEHICLETYPE ) );

		// Set!
		memset( pVehicleList, 0, sizeof( VEHICLETYPE ) );

		ubNumberOfVehicles = 1;
		iVehicleIdValue		= 0;
	}
	
	if( ( iVehicleIdValue == -1 ) && ( iCount != 0 ) && ( fFoundEmpty == FALSE ) )
	{

		// no empty slot found, need to realloc
		pTempList = (VEHICLETYPE *) MemAlloc( sizeof( VEHICLETYPE ) * ubNumberOfVehicles );

		// copy to temp
		memcpy( pTempList, pVehicleList, sizeof( VEHICLETYPE ) * ubNumberOfVehicles );

		// now realloc
		pVehicleList = (VEHICLETYPE *) MemRealloc( pVehicleList, ( sizeof( VEHICLETYPE ) * ( ubNumberOfVehicles + 1 ) ) );

		// memset the stuff
		memset( pVehicleList, 0, ( sizeof( VEHICLETYPE ) * ( ubNumberOfVehicles + 1 ) ) );

		// now copy the stuff back
		memcpy( pVehicleList, pTempList, sizeof( VEHICLETYPE ) * ( ubNumberOfVehicles ) );

		// now get rid of crap
		MemFree( pTempList );

		// now get the index value
		iVehicleIdValue = ubNumberOfVehicles;

		++ubNumberOfVehicles;
	}

	// found a slot
	pVehicleList[ iCount ].ubMovementGroup = 0;
	pVehicleList[ iCount ].sSectorX = sMapX;
	pVehicleList[ iCount ].sSectorY = sMapY;
	pVehicleList[ iCount ].sSectorZ = 0;
	pVehicleList[ iCount ].sGridNo = sGridNo;
	(void)ResetJa2VehicleOccupants(
		static_cast<std::size_t>( iCount ) );
	pVehicleList[ iCount ].fValid = TRUE;
	pVehicleList[ iCount ].ubVehicleType = ubType;
	pVehicleList[ iCount ].pMercPath = NULL;
	pVehicleList[ iCount ].fFunctional = TRUE;
	pVehicleList[ iCount ].fDestroyed = FALSE;
	pVehicleList[ iCount ].iMoveSound			= gNewVehicle[ ubType ].iNewMoveVehicleSndID;
	pVehicleList[ iCount ].iOutOfSound			= gNewVehicle[ ubType ].iNewEnterVehicleSndID;
	pVehicleList[ iCount ].ubProfileID			= ubType; //gNewVehicle[ ubType ].ubNewVehicleTypeProfileID;//gNewVehicle[ ubType ].uiIndex;  //gNewVehicle[ ubType ].ubNewVehicleTypeProfileID;  //
	pVehicleList[ iCount ].ubMovementGroup	= gubVehicleMovementGroups[ iCount ];

	// ATE: Add movement mask to group...
	pGroup = GetGroup( pVehicleList[ iCount ].ubMovementGroup );

	if( !pGroup )
	{
		// WANNE: Commented the following line, because we got a CTD when skyrider sees his heli in drassen!
		//if( gfEditMode )
		{
			//This is okay, no groups exist, so simply return.
			return iVehicleIdValue;
		}
		Assert( 0 );
	}

	// HEADROCK HAM 3.1: An INI setting allows us to turn the Hummer into a true offroad vehicle. It will use the
	// "TRUCK" type movement, which allows it to go into mild non-road terrain. I wish I could come with a more
	// subtle method than this crude override, but this is what I've got at the moment.
	if (gGameExternalOptions.fHumveeOffroad && ubType == HUMMER)
	{
		pGroup->ubTransportationMask = TRUCK;
	}
	else
	{	
		// WANNE: This FIXES the bug (== instead of =), that the heli could only fly on roads!!
		if ( gNewVehicle[ ubType ].iNewMvtTypes == 0 )
			pGroup->ubTransportationMask = FOOT;
		else if ( gNewVehicle[ ubType ].iNewMvtTypes == 1 )
			pGroup->ubTransportationMask = CAR;	
		else if ( gNewVehicle[ ubType ].iNewMvtTypes == 2 )
			pGroup->ubTransportationMask = TRUCK;	
		else if ( gNewVehicle[ ubType ].iNewMvtTypes == 3 )
			pGroup->ubTransportationMask = TRACKED;			
		else if ( gNewVehicle[ ubType ].iNewMvtTypes == 4 )
			pGroup->ubTransportationMask = AIR;				
		else 
			pGroup->ubTransportationMask = CAR;
	}

	// ARM: setup group movement defaults
	pGroup->ubSectorX = ( UINT8 ) sMapX;
	pGroup->ubNextX	= ( UINT8 ) sMapX;
	pGroup->ubSectorY = ( UINT8 ) sMapY;
	pGroup->ubNextY	= ( UINT8 ) sMapY;
	pGroup->uiTraverseTime = 0;
	pGroup->uiArrivalTime	= 0;

	SetUpArmorForVehicle( ( UINT8 )iCount );

	return( iVehicleIdValue );
}


BOOLEAN RemoveVehicleFromList( INT32 iId )
{
	// remove this vehicle from the list

	// error check
	if( ( iId >= ubNumberOfVehicles ) || ( iId < 0 ) )
	{
		return ( FALSE );
	}

	// clear remaining path nodes
	if( pVehicleList[ iId ].pMercPath != NULL )
	{
		pVehicleList[ iId ].pMercPath = ClearStrategicPathList( pVehicleList[ iId ].pMercPath, 0 );
	}

	// zero out mem
	memset( &( pVehicleList[ iId ] ), 0, sizeof( VEHICLETYPE ) );
	(void)ResetJa2VehicleOccupants(
		static_cast<std::size_t>( iId ) );

	return( TRUE );
}

void ClearOutVehicleList( void )
{
	INT32	iCounter;

	// empty out the vehicle list
	if( pVehicleList )
	{
		for( iCounter = 0; iCounter < ubNumberOfVehicles ; iCounter++ )
		{
			// if there is a valid vehicle
			if( pVehicleList[ iCounter ].fValid )
			{
				//if the vehicle has a valid path
				if( pVehicleList[ iCounter ].pMercPath )
				{
					//toast the vehicle path
					pVehicleList[ iCounter ].pMercPath = ClearStrategicPathList( pVehicleList[ iCounter ].pMercPath, 0 );
				}
			}
		}

		MemFree( pVehicleList );
		pVehicleList = NULL;
		ubNumberOfVehicles = 0;
	}
	ResetJa2VehicleOccupants();

/*
	// empty out the vehicle list
	if( pVehicleList )
	{
		MemFree( pVehicleList );
		pVehicleList = NULL;
		ubNumberOfVehicles = 0;
	}
*/
}

BOOLEAN IsThisVehicleAccessibleToSoldier( TacticalActor *pSoldier, INT32 iId )
{
	if( pSoldier == NULL )
	{
		return( FALSE );
	}

	if( ( iId >= ubNumberOfVehicles ) || ( iId < 0 ) )
	{
		return ( FALSE );
	}

	// now check if vehicle is valid
	if( pVehicleList[ iId ].fValid == FALSE || pVehicleList[iId].fDestroyed == TRUE)
	{
		return( FALSE );
	}

	// if the soldier or the vehicle is between sectors
	if( pSoldier->deployment().isBetweenSectors() || pVehicleList[ iId ].fBetweenSectors )
	{
		return( FALSE );
	}

	// any sector values off?
	if( ( pSoldier->deployment().sectorX() != pVehicleList[ iId ].sSectorX ) ||
			( pSoldier->deployment().sectorY() != pVehicleList[ iId ].sSectorY ) ||
			( pSoldier->deployment().sectorZ() != pVehicleList[ iId ].sSectorZ ) )
	{
		return( FALSE );
	}

	// if vehicle is not ok to use then return false
	if ( !OKUseVehicle( pVehicleList[ iId ].ubProfileID ) )
	{
		return( FALSE );
	}

	return( TRUE );
}


BOOLEAN AddSoldierToVehicle( TacticalActor *pSoldier, INT32 iId, UINT8 ubSeatIndex )
{
	INT32 iCounter = 0;
	UINT32 vCount = 0;
	UINT8 ubFinalSeatIndex = 0;
	BOOLEAN fFoundPlace = FALSE;
	TacticalActor *pVehicleSoldier = NULL;
	const TacticalEntityId passengerActor =
		pSoldier ? GetJa2TacticalEntityId( *pSoldier ) :
			TacticalEntityId{};

	if( !passengerActor.valid() )
	{
		return( FALSE );
	}

	// Add Soldierto Vehicle
	if( ( iId >= ubNumberOfVehicles ) || ( iId < 0 ) )
	{
		return ( FALSE );
	}

	// ok now check if any free slots in the vehicle

	// now check if vehicle is valid
	if( pVehicleList[ iId ].fValid == FALSE )
	{
		return( FALSE );
	}

	const INT32 seatingCapacity = GetVehicleSeatingCapacity( iId );
	if ( seatingCapacity == 0 || ubSeatIndex >= seatingCapacity )
	{
		return( FALSE );
	}

	// get the vehicle soldiertype
	pVehicleSoldier = GetSoldierStructureForVehicle( iId );

	//CHRISL: Get number of vehicles currently in player team
	for(int x = 0; x < giMAXIMUM_NUMBER_OF_PLAYER_SLOTS; x++)
	{
		TacticalActor* teamSoldier =
			GetJa2SoldierRepository().resolve(x);
		if(teamSoldier->roster().team() == OUR_TEAM && (teamSoldier->status().flags() & SOLDIER_VEHICLE) && teamSoldier->roster().active() == TRUE)
			vCount ++;
	}

	if( pVehicleSoldier )
	{
		if ( pVehicleSoldier->roster().team() != pSoldier->roster().team() )
		{
			// Can we add a new vehicle
			if( vCount >= gGameExternalOptions.ubGameMaximumNumberOfPlayerVehicles && pSoldier->roster().team() == gbPlayerNum )
			{
				ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, TacticalStr[VEHICLE_CAN_NOT_BE_ADDED] );
				return( FALSE );
			}

			// Change sides...
			pVehicleSoldier = ChangeSoldierTeam( pVehicleSoldier, pSoldier->roster().team() );
			// add it to mapscreen list
			fReBuildCharacterList = TRUE;
		}
	}

	// If vehicle is empty, add to unique squad now that it has somebody in it!
	if ( GetNumberInVehicle( iId ) == 0 && pVehicleSoldier && pSoldier->roster().team() == gbPlayerNum )
	{
		// 2 ) Add to unique squad...
		AddCharacterToUniqueSquad( pVehicleSoldier );

		// ATE: OK funcky stuff here!
		// We have now a guy on a squad group, remove him!
		RemovePlayerFromGroup( SquadMovementGroups[ pVehicleSoldier->assignment().current() ], pVehicleSoldier	);

		// I really have vehicles.\
		// ONLY add to vehicle group once!
		if ( !DoesPlayerExistInPGroup( pVehicleList[ iId ].ubMovementGroup, pVehicleSoldier ) )
		{
			//NOW.. add guy to vehicle group....
			AddPlayerToGroup( pVehicleList[ iId ].ubMovementGroup, pVehicleSoldier	);
		}
		else
		{
			pVehicleSoldier->deployment().groupId() = pVehicleList[ iId ].ubMovementGroup;
		}
	}

	// check if the grunt is already here
	for( iCounter = 0; iCounter < gNewVehicle[ pVehicleList[ iId ].ubVehicleType ].iNewSeatingCapacities; iCounter++ )
	{
		if( GetJa2VehiclePassengerActor(
				static_cast<std::size_t>( iId ),
				static_cast<std::size_t>( iCounter ) ) ==
			passengerActor )
		{
			// guy found, no need to add
			return( TRUE );
		}
	}

	if ( pVehicleSoldier )
	{
		// anv: when we enter vehicle in battle, we need to unbusy soldier BEFORE we change selected soldier or else we'll get lock
		UnSetUIBusy( pSoldier->identity().id() );

		// can't call SelectSoldier in mapscreen, that will initialize interface panels!!!
		if ( GetCurrentScreen() == GAME_SCREEN && pSoldier->roster().team() == gbPlayerNum )
		{
			SelectSoldier( pVehicleSoldier->identity().id(), FALSE, TRUE );
		}

		PlayJA2Sample( pVehicleList[ pVehicleSoldier->vehicleState().tacticalVehicleId() ].iOutOfSound, RATE_11025, SoundVolume( HIGHVOLUME, pVehicleSoldier->position().gridNo() ), 1, SoundDir( pVehicleSoldier->position().gridNo() ) );
	}


	if( !GetJa2VehiclePassengerActor(
			static_cast<std::size_t>( iId ),
			static_cast<std::size_t>( ubSeatIndex ) ).valid() )
	{
		ubFinalSeatIndex = ubSeatIndex;
		fFoundPlace = TRUE;
	}
	else
	{
		for( iCounter = 0; !fFoundPlace && iCounter < gNewVehicle[ pVehicleList[ iId ].ubVehicleType ].iNewSeatingCapacities; iCounter++ )
		{
			if( !GetJa2VehiclePassengerActor(
					static_cast<std::size_t>( iId ),
					static_cast<std::size_t>( iCounter ) ).valid() )
			{
				ubFinalSeatIndex = iCounter;
				fFoundPlace = TRUE;
			}
		}

	}

	if( fFoundPlace )
	{
		// check if slot free
		if( !GetJa2VehiclePassengerActor(
				static_cast<std::size_t>( iId ),
				static_cast<std::size_t>( ubFinalSeatIndex ) ).valid() )
		{
			if( pSoldier->assignment().current() == VEHICLE )
			{
				if( !TakeSoldierOutOfVehicle( pSoldier ) )
				{
					return( FALSE );
				}
				// NOTE: This will leave the soldier on a squad.	Must be done PRIOR TO and in AS WELL AS the call
				// to RemoveCharacterFromSquads() that's coming up, to permit direct vehicle->vehicle reassignment!
			}

			if( !AssignJa2VehiclePassengerActor(
					static_cast<std::size_t>( iId ),
					static_cast<std::size_t>( ubFinalSeatIndex ),
					passengerActor ) )
			{
				return( FALSE );
			}

			// anv: since now they can shoot it's important to set passenger to
			// the proper stance after any direct vehicle-to-vehicle exit.
			SendChangeSoldierStanceEvent( pSoldier, ANIM_CROUCH );

			// if in a squad, remove from squad, if not, check if in vehicle, if so remove, if not, then check if in mvt group..if so, move and destroy group
			if( pSoldier->roster().team() == gbPlayerNum && pSoldier->assignment().current() < ON_DUTY )
			{
				RemoveCharacterFromSquads( pSoldier );
			}
			else if( pSoldier->roster().team() == gbPlayerNum && pSoldier->deployment().groupId() != 0 )
			{
				// Flugente 2012-08-15: had very weird behaviour here. The outcommented code below failed, because the group size wasn't 0, which then threw an Assert()-error.
				// This happened in r5468 when assinging a merc on repair duty to the truck, switching back and forth between the two
				// I'm fixing it by using RemovePlayerFromGroup(), which seems to be intended just for that. 
				// However, I am at a complete loss as to why this piece of code only throws errors now, seems to me it hasn't changed in ages. Please correct if the error is actually somewhere else
				RemovePlayerFromGroup( pSoldier->deployment().groupId(), pSoldier );

				// destroy group and set to zero
				//RemoveGroup( pSoldier->deployment().groupId() );
				//pSoldier->deployment().groupId() = 0;
			}

			// set vehicle id
			pSoldier->deployment().vehicleId() = iId;

			if( pSoldier->roster().team() == gbPlayerNum )
			{

				if( ( pSoldier->assignment().current() != VEHICLE ) || ( pSoldier->deployment().vehicleId() != iId ) )
				{
					SetTimeOfAssignmentChangeForMerc( pSoldier );
				}

				// set thier assignment
				ChangeSoldiersAssignment( pSoldier, VEHICLE );

				// if vehicle is part of mvt group, then add character to mvt group
				if( pVehicleList[ iId ].ubMovementGroup != 0 )
				{
					// add character
					AddPlayerToGroup( pVehicleList[ iId ].ubMovementGroup, pSoldier );
				}

			}

			// Are we the first?
			//if ( GetNumberInVehicle( iId ) == 1 )
			//{
			//	// Set as driver...
			//	pSoldier->status().flags() |= SOLDIER_DRIVER;

			//	SetDriver( iId , pSoldier->identity().id() );

			//}
			//else
			//{
			//	// Set as driver...
			//	pSoldier->status().flags() |= SOLDIER_PASSENGER;
			//}

			// anv: are we taking driver's seat
			if( gNewVehicle[ pVehicleList[ iId ].ubVehicleType ].VehicleSeats[ubFinalSeatIndex].fDriver )
			{
				SetDriver( iId, pSoldier->identity().id() );
			}
			else
			{
				pSoldier->status().flags() |= SOLDIER_PASSENGER;
			}

			// Remove soldier's graphic
			(void)TacticalActorWorldPlacement::removeFromGrid(*pSoldier );

			// anyone entering a vehicle will be reset to ground level
			(void)TacticalActorWorldPlacement::setHeight(*pSoldier,FIRST_LEVEL);

			if ( pVehicleSoldier )
			{
				// bInitialActionPoints - point in time where soldier and vehicle start sharing timeline
				pSoldier->actionPoints().snapshotTurnStart();
				// set proper initial rotation
				UINT8 ubRotation = gNewVehicle[ pVehicleList[ pVehicleSoldier->vehicleState().tacticalVehicleId() ].ubVehicleType ].VehicleSeats[ ubFinalSeatIndex ].ubRotation;
				pSoldier->animationActivity().turningCostWaived() = TRUE;
				(void)TacticalActorOrientation::setDesiredDirection(*pSoldier, ( pVehicleSoldier->pathing().desiredDirection() + ubRotation ) % NUM_WORLD_DIRECTIONS );

				// Set gridno for vehicle.....
				UpdateAllVehiclePassengersGridNo( pVehicleSoldier );

				// Stop from any movement.....
				(void)TacticalActorRouteExecution::stopAt(*pSoldier, pSoldier->position().gridNo(), pSoldier->position().direction() );

				// can't call SetCurrentSquad OR SelectSoldier in mapscreen, that will initialize interface panels!!!
				if ( pSoldier->roster().team() == gbPlayerNum && GetCurrentScreen() == GAME_SCREEN )
				{
					SetCurrentSquad( pVehicleSoldier->assignment().current(), TRUE );
				}
			}

			return( TRUE );
		}
	}

		// no slots, leave
	return( FALSE );
}


void SetSoldierExitVehicleInsertionData( TacticalActor *pSoldier, INT32 iId, UINT8 iOldGroupID )
{
	GROUP *pGroup;

	if ( iId == iHelicopterVehicleId && !pSoldier->roster().inSector() )
	{
	if( pSoldier->deployment().sectorX()	!= AIRPORT_X || pSoldier->deployment().sectorY() != AIRPORT_Y || pSoldier->deployment().sectorZ() != 0 )
	{
		if( NumHostilesInSector( pSoldier->deployment().sectorX(), pSoldier->deployment().sectorY(), pSoldier->deployment().sectorZ() ) > 0 && iOldGroupID != 0 && gGameExternalOptions.ubSkyriderHotLZ == 2 )
		{
			pGroup = GetGroup( iOldGroupID );
			if( pGroup->ubSectorX < pGroup->ubPrevX )
			{
				pSoldier->deployment().strategicInsertionCode() = INSERTION_CODE_EAST;
			}
			else if( pGroup->ubSectorX > pGroup->ubPrevX )
			{
				pSoldier->deployment().strategicInsertionCode() = INSERTION_CODE_WEST;
			}
			else if( pGroup->ubSectorY < pGroup->ubPrevY )
			{
				pSoldier->deployment().strategicInsertionCode() = INSERTION_CODE_SOUTH;
			}
			else if( pGroup->ubSectorY > pGroup->ubPrevY )
			{
				pSoldier->deployment().strategicInsertionCode() = INSERTION_CODE_NORTH;
			}
			else
			{
				Assert(0);
				return;
			}
		}
		else
		{
			// Not anything different here - just use center gridno......
			pSoldier->deployment().strategicInsertionCode() = INSERTION_CODE_CENTER;
		}
	}
	else
	{
		// This is drassen, make insertion gridno specific...
		pSoldier->deployment().strategicInsertionCode() = INSERTION_CODE_GRIDNO;
		pSoldier->deployment().strategicInsertionData() = gModSettings.iHeliSquadDropOff; //10125
	}
	}
}

BOOLEAN RemoveSoldierFromVehicle( TacticalActor *pSoldier, INT32 iId )
{
	// remove soldier from vehicle
	INT32 iCounter = 0;
	BOOLEAN fSoldierLeft = FALSE;
	BOOLEAN	fSoldierFound = FALSE;
	TacticalActor *pVehicleSoldier;
	UINT8	iOldGroupID=0;
	const TacticalEntityId passengerActor =
		pSoldier ? GetJa2TacticalEntityId( *pSoldier ) :
			TacticalEntityId{};

	if( !passengerActor.valid() ||
		( iId >= ubNumberOfVehicles ) || ( iId < 0 ) )
	{
		return( FALSE );
	}

	// now check if vehicle is valid
	if( pVehicleList[ iId ].fValid == FALSE )
	{
		return( FALSE );
	}

	// now look for the grunt
	for( iCounter = 0; iCounter < gNewVehicle[ pVehicleList[ iId ].ubVehicleType ].iNewSeatingCapacities; iCounter++ )
	{
		if( GetJa2VehiclePassengerActor(
				static_cast<std::size_t>( iId ),
				static_cast<std::size_t>( iCounter ) ) ==
			passengerActor )
		{
			fSoldierFound = TRUE;

			iOldGroupID = pSoldier->deployment().groupId();
			pSoldier->deployment().groupId() = 0;
			pSoldier->deployment().sectorY() = pVehicleList[ iId ].sSectorY;
			pSoldier->deployment().sectorX() = pVehicleList[ iId ].sSectorX;
			pSoldier->deployment().sectorZ() = ( INT8 )pVehicleList[ iId ].sSectorZ;
			(void)RemoveJa2VehiclePassengerSeat(
				static_cast<std::size_t>( iId ),
				static_cast<std::size_t>( iCounter ) );


			// anv: make sure someone else becomes driver if he was the previous one
			if( pSoldier->status().flags() & SOLDIER_DRIVER )
			{
				(void)SetJa2VehicleDriverActor(
					static_cast<std::size_t>( iId ),
					TacticalEntityId{} );
			}

			pSoldier->status().flags() &= ( ~( SOLDIER_DRIVER | SOLDIER_PASSENGER ) );

			// check if anyone left in vehicle
			fSoldierLeft = FALSE;
			for( iCounter = 0; iCounter < gNewVehicle[ pVehicleList[ iId ].ubVehicleType ].iNewSeatingCapacities; iCounter++ )
			{
				if( ResolveVehiclePassenger( iId, iCounter ) != NULL )
				{
					fSoldierLeft = TRUE;
					//if( fNewDriverNeeded )
					//{
					//	TacticalActor* pNewDriver =
					//		ResolveVehiclePassenger( iId, iCounter );
					//	pNewDriver->status().flags() |= SOLDIER_DRIVER;
					//	pNewDriver->status().flags() &= ~(SOLDIER_PASSENGER);
					//	SetDriver( iId, pNewDriver->identity().id() );
					//	fNewDriverNeeded = FALSE;
					//}
				}
			}


			if( pVehicleList[ iId ].ubMovementGroup != 0 )
			{
				RemovePlayerFromGroup( pVehicleList[ iId ].ubMovementGroup, pSoldier );

/* ARM 20-01-99, now gonna disallow exiting vehicles between sectors except if merc is leaving (fired, dies, contract runs out)
									in which case we don't need to give them up for anything movement related since they're gone.

				// check if vehicle was between sectors, if so, grunt must go it on foot
				if( pVehicleList[ iId ].fBetweenSectors == TRUE )
				{
					RemoveSoldierFromVehicleBetweenSectors( pSoldier, iId );
				}
*/
			}

			break;
		}
	}


	if ( !fSoldierFound )
	{
		return( FALSE );
	}


	// Are we the last?
	//if ( GetNumberInVehicle( iId ) == 0 )
	if( fSoldierLeft == FALSE )
	{
		// is the vehicle the helicopter?..it can continue moving when no soldiers aboard (Skyrider remains)
		if( iId != iHelicopterVehicleId )
		{
			pVehicleSoldier = GetSoldierStructureForVehicle( iId );
			Assert ( pVehicleSoldier );

			if ( pVehicleSoldier )
			{
				// and he has a route set
				if ( GetLengthOfMercPath( pVehicleSoldier ) > 0 )
				{
					// cancel the entire path (also handles reversing directions)
					CancelPathForVehicle( &( pVehicleList[ iId ] ), FALSE );
				}

				(void)TacticalActorRouteExecution::stopAt(*pVehicleSoldier, pVehicleSoldier->position().gridNo(), pVehicleSoldier->position().direction() );

				// if the vehicle was abandoned between sectors
				if ( pVehicleList[ iId ].fBetweenSectors )
				{
					// teleport it to the closer of its current and next sectors (it beats having it arrive empty later)
					TeleportVehicleToItsClosestSector( iId, pVehicleSoldier->deployment().groupId() );
				}

				// Remove vehicle from squad.....
				RemoveCharacterFromSquads( pVehicleSoldier );
				// ATE: Add him back to vehicle group!
				if ( !DoesPlayerExistInPGroup( pVehicleList[ iId ].ubMovementGroup, pVehicleSoldier ) )
				{
					AddPlayerToGroup( pVehicleList[ iId ].ubMovementGroup, pVehicleSoldier	);
				}
				else
				{
					// Still a member of it, as in AddSoldierToVehicle: leaving the squad took only the number away.
					pVehicleSoldier->deployment().groupId() = pVehicleList[ iId ].ubMovementGroup;
				}
				ChangeSoldiersAssignment( pVehicleSoldier, ASSIGNMENT_EMPTY );


/* ARM Removed Feb. 17, 99 - causes pVehicleSoldier->deployment().groupId() to become 0, which will cause assert later on
				RemovePlayerFromGroup( pVehicleSoldier->deployment().groupId(), pVehicleSoldier );
*/

/*
				// Change sides...
				pVehicleSoldier = ChangeSoldierTeam( pVehicleSoldier, CIV_TEAM );
				// subtract it from mapscreen list
				fReBuildCharacterList = TRUE;

				RemoveCharacterFromSquads( pVehicleSoldier );
*/
			}
		}
	}


	// if he got out of the chopper
	if ( iId == iHelicopterVehicleId )
	{
		// and he's alive
		if ( pSoldier->vitals().health() >= OKLIFE )
		{
			// mark the sector as visited (flying around in the chopper doesn't, so this does it as soon as we get off it)
			SetSectorFlag( pSoldier->deployment().sectorX(), pSoldier->deployment().sectorY(), pSoldier->deployment().sectorZ(), SF_ALREADY_VISITED );
		}

	SetSoldierExitVehicleInsertionData( pSoldier, iId, iOldGroupID );

	// Update in sector if this is the current sector.....
		if ( pSoldier->deployment().sectorX() == gWorldSectorX && pSoldier->deployment().sectorY() == gWorldSectorY && pSoldier->deployment().sectorZ() == gbWorldSectorZ )
		{
			UpdateMercInSector( pSoldier, gWorldSectorX, gWorldSectorY, gbWorldSectorZ );
		}

	}

	// soldier successfully removed
	return( TRUE );
}


/*
void RemoveSoldierFromVehicleBetweenSectors( pSoldier, iId )
{
	GROUP *pGroup;
	INT32 iCurrentCostInTime = 0;
	INT8 bDelta = 0;
	UINT8 ubCurrent, ubNext, ubDirection, ubSector;
	UINT8 ubNextX, ubNextY, ubPrevX, ubPrevY;
	UINT32 uiTraverseTime, uiArriveTime;
	UINT8 ubGroupId;
	float flTripFractionCovered;


	// set up a mvt group for the grunt
	pSoldier->deployment().beginStrategicTransit();

	// ok, the guy wasn't in a squad
	// get his mvt groups position and set the squads to this
	GetGroupPosition(&ubNextX, &ubNextY, &ubPrevX, &ubPrevY, &uiTraverseTime, &uiArriveTime, pVehicleList[ iId ].ubMovementGroup );

	ubGroupId = CreateNewPlayerGroupDepartingFromSector( ( INT8 ) ( pSoldier->deployment().sectorX() ) , ( INT8 ) ( pSoldier->deployment().sectorY() ) );

	// assign to a group
	AddPlayerToGroup( ubGroupId, pSoldier );

	// get the group
	pGroup = GetGroup( ubGroupId );


	// find total time for traversal between sectors for foot mvt type

	// get current and next sector values (DON'T use prevX, prevY, that's the sector BEFORE the current one!!!)
	ubCurrent = CALCULATE_STRATEGIC_INDEX( pGroup->ubSectorX, pGroup->ubSectorY );
	ubNext = CALCULATE_STRATEGIC_INDEX( ubNextX, ubNextY );

	// handle errors
	Assert( ubCurrent != ubNext );
	if ( ubCurrent == ubNext )
		continue;

	// which direction are we moving in?
	bDelta = (INT8) ubNext - ubCurrent;
	if( bDelta > 0 )
	{
		if( bDelta % SOUTH_MOVE == 0 )
		{
			ubDirection = SOUTH_STRATEGIC_MOVE;
		}
		else
		{
			ubDirection = EAST_STRATEGIC_MOVE;
		}
	}
	else
	{
		if( bDelta % NORTH_MOVE == 0 )
		{
			ubDirection = NORTH_STRATEGIC_MOVE;
		}
		else
		{
			ubDirection = WEST_STRATEGIC_MOVE;
		}
	}


	// calculate how long the entire trip would have taken on foot
	ubSector = ( UINT8 ) SECTOR( pGroup->ubSectorX, pGroup->ubSectorY );
	iCurrentCostInTime = GetSectorMvtTimeForGroup( ubSector, ubDirection, pGroup );

	if( iCurrentCostInTime == 0xffffffff )
	{
		AssertMsg( 0, String("Group %d (%s) attempting illegal move from sector %d, dir %d (%s).",
				pGroup->ubGroupID, ( pGroup->fPlayer ) ? "Player" : "AI",
				ubSector, ubDirection,
				gszTerrain[SectorInfo[ubSector].ubTraversability[ubDirection]] ) );
	}

	// figure out what how far along ( percentage ) the vehicle's trip duration we bailed out at
	flTripFractionCovered = ( uiTraverseTime - uiArriveTime + GetWorldTotalMin( ) ) / (float)uiTraverseTime;

	// calculate how much longer we have to go on foot to get there
	uiArriveTime = ( UINT32 )( ( ( 1.0 - flTripFractionCovered ) * ( float )iCurrentCostInTime ) + GetWorldTotalMin( ) );

	SetGroupPosition( ubNextX, ubNextY, ubPrevX, ubPrevY, iCurrentCostInTime, uiArriveTime, pSoldier->deployment().groupId() );

// ARM: if this is ever reactivated, there seem to be the following additional problems:
	1) The soldier removed isn't showing any DEST.	Must set up his strategic path/destination.
	2) The arrive time seems to be much later than it should have been, suggesting the math above is wrong somehow
	3) Reassigning multiple mercs at once out of a vehicle onroute doesn't work 'cause the group is between sectors so only
			the first merc gets added successfully, the others all fail.
}
*/



BOOLEAN MoveCharactersPathToVehicle( TacticalActor *pSoldier )
{
	INT32 iId;
	// valid soldier?
	if( pSoldier == NULL )
	{
		return ( FALSE );
	}

	// check if character is in fact in a vehicle
	if( ( pSoldier->assignment().current() != VEHICLE ) && ( ! ( pSoldier->status().flags() & SOLDIER_VEHICLE ) ) )
	{
		// now clear soldier's path
		pSoldier->strategicPath().reset();
		return( FALSE );
	}

	if( pSoldier->status().flags() & SOLDIER_VEHICLE )
	{
		// grab the id the character is
		iId = pSoldier->vehicleState().tacticalVehicleId();
	}
	else
	{
		// grab the id the character is
		iId = pSoldier->deployment().vehicleId();
	}

	// check if vehicle is valid
	if( iId != -1 )
	{
		// check if vehicle has mvt group, if not, get one for it
		if( ( iId >= ubNumberOfVehicles ) || ( iId < 0 ) )
		{
			// now clear soldier's path
			pSoldier->strategicPath().reset();
			return ( FALSE );
		}

		// now check if vehicle is valid
		if( pVehicleList[ iId ].fValid == FALSE )
		{
			// now clear soldier's path
			pSoldier->strategicPath().reset();
			return( FALSE );
		}
	}


	// valid vehicle

	// now clear soldier's path
	pVehicleList[ iId ].pMercPath = ClearStrategicPathList( pVehicleList[ iId ].pMercPath, pVehicleList[ iId ].ubMovementGroup );

	// now copy over
	pVehicleList[ iId ].pMercPath = CopyPaths(
		pSoldier->strategicPath().head(), pVehicleList[ iId ].pMercPath );

	// move to beginning
	pVehicleList[ iId ].pMercPath = MoveToBeginningOfPathList( pVehicleList[ iId ].pMercPath );

	// now clear soldier's path
	pSoldier->strategicPath().reset();

	return( TRUE );
}

BOOLEAN CopyVehiclePathToSoldier( TacticalActor *pSoldier )
{
	INT32 iId;

	// valid soldier?
	if( pSoldier == NULL )
	{
		return ( FALSE );
	}

	// check if character is in fact in a vehicle
	if( ( pSoldier->assignment().current() != VEHICLE ) && ( ! ( pSoldier->status().flags() & SOLDIER_VEHICLE ) ) )
	{
		return( FALSE );
	}

	if( pSoldier->status().flags() & SOLDIER_VEHICLE )
	{
		// grab the id the character is
		iId = pSoldier->vehicleState().tacticalVehicleId();
	}
	else
	{
		// grab the id the character is
		iId = pSoldier->deployment().vehicleId();
	}

	// check if vehicle is valid
	if( iId != -1 )
	{
		// check if vehicle has mvt group, if not, get one for it
		if( ( iId >= ubNumberOfVehicles ) || ( iId < 0 ) )
		{
			return ( FALSE );
		}

		// now check if vehicle is valid
		if( pVehicleList[ iId ].fValid == FALSE )
		{
			return( FALSE );
		}
	}
	
	// reset mvt group for the grunt
	// ATE: NOT if we are the vehicle
	if ( !( pSoldier->status().flags() & SOLDIER_VEHICLE ) )
	{
		pSoldier->deployment().groupId() = pVehicleList[ iId ].ubMovementGroup;
	}

	// valid vehicle

	// clear grunt path
	// now copy over
	pSoldier->strategicPath().copyFrom(pVehicleList[ iId ].pMercPath);

	return( TRUE );
}

BOOLEAN IsVehicle(TacticalActor *pSoldier)
{
	return ( gMercProfiles[pSoldier->identity().profile()].Type == PROFILETYPE_VEHICLE );
}

BOOLEAN SetUpMvtGroupForVehicle( TacticalActor *pSoldier )
{
	// given this grunt, find out if asscoiated vehicle has a mvt group, if so, set this grunts mvt group tho the vehicle
	// for pathing purposes, will be reset to zero in copying of path
	INT32 iId = 0;
#ifndef RELEASE_WITH_DEBUG_INFO
	//INT32 iCounter = 0;
#endif // RELEASE_WITH_DEBUG_INFO

		// check if character is in fact in a vehicle
	if( ( pSoldier->assignment().current() != VEHICLE ) && ( ! ( pSoldier->status().flags() & SOLDIER_VEHICLE ) ) )
	{
		return( FALSE );
	}

	if( pSoldier->status().flags() & SOLDIER_VEHICLE )
	{
		// grab the id the character is
		iId = pSoldier->vehicleState().tacticalVehicleId();
	}
	else
	{
		// grab the id the character is
		iId = pSoldier->deployment().vehicleId();
	}

	if( !pSoldier->strategicPath().empty() )
	{
		// clear soldier's path
		pSoldier->strategicPath().rebind(ClearStrategicPathList(
			pSoldier->strategicPath().head(),
			pSoldier->deployment().groupId()));
	}

	// if no group, create one for vehicle
	//if( pVehicleList[ iId ].ubMovementGroup == 0 )
	//{
		// get the vehicle a mvt group
		//pVehicleList[ iId ].ubMovementGroup = CreateNewVehicleGroupDepartingFromSector( ( UINT8 )( pVehicleList[ iId ].sSectorX ), ( UINT8 )( pVehicleList[ iId ].sSectorY ), iId );
		//pVehicleList[ iId ].ubMovementGroup = CreateNewVehicleGroupDepartingFromSector( ( UINT8 )( pVehicleList[ iId ].sSectorX ), ( UINT8 )( pVehicleList[ iId ].sSectorY ), iId );


		// add everyone in vehicle to this mvt group
		//for( iCounter = 0; iCounter < gNewVehicle.iNewSeatingCapacities[ pVehicleList[ iId ].ubVehicleType ]; iCounter++ )
		//{
		//	if( ResolveVehiclePassenger( iId, iCounter ) != NULL )
		//	{
		//			// add character
		//		AddPlayerToGroup(
		//			pVehicleList[ iId ].ubMovementGroup,
		//			ResolveVehiclePassenger( iId, iCounter ) );
		//	}
		//}
	//}

	CopyVehiclePathToSoldier( pSoldier );

	// set up mvt group
	pSoldier->deployment().groupId() = pVehicleList[ iId ].ubMovementGroup;


	return ( TRUE );
}
BOOLEAN VehicleIdIsValid( INT32 iId )
{
	// check if vehicle has mvt group, if not, get one for it
	if( ( iId >= ubNumberOfVehicles ) || ( iId < 0 ) )
	{
		return ( FALSE );
	}
		// now check if vehicle is valid
	if( pVehicleList[ iId ].fValid == FALSE )
	{
		return( FALSE );
	}

	return( TRUE );
}

// get travel time of vehicle
INT32 GetTravelTimeOfVehicle( INT32 iId )
{
	GROUP *pGroup;


	// valid vehicle?
	if( VehicleIdIsValid( iId ) == FALSE )
	{
		return( 0 );
	}

	// no mvt group?
	if( pVehicleList[ iId ].ubMovementGroup == 0 )
	{
		return ( 0 );
	}

	pGroup = GetGroup( pVehicleList[ iId ].ubMovementGroup );

	if( pGroup == NULL )
	{
		pVehicleList[ iId ].ubMovementGroup = 0;
		return( 0 );
	}

	return( CalculateTravelTimeOfGroupId( pVehicleList[ iId ].ubMovementGroup ) );
}



void UpdatePositionOfMercsInVehicle( INT32 iId )
{
	INT32 iCounter = 0;

	// update the position of all the grunts in the vehicle
	if( VehicleIdIsValid( iId ) == FALSE )
	{
		return;
	}

	// go through list of mercs in vehicle and set all thier states as arrived
	for( iCounter = 0; iCounter < gNewVehicle[ pVehicleList[ iId ].ubVehicleType ].iNewSeatingCapacities; iCounter++ )
	{
		TacticalActor* passenger =
			ResolveVehiclePassenger( iId, iCounter );
		if( passenger != NULL )
		{
			passenger->deployment().sectorY() = pVehicleList[ iId ].sSectorY;
			passenger->deployment().sectorX() = pVehicleList[ iId ].sSectorX;
			passenger->deployment().completeStrategicTransit();
		}
	}

	return;
}



INT32 GivenMvtGroupIdFindVehicleId( UINT8 ubGroupId )
{
	INT32 iCounter = 0;

	// given the id of a mvt group, find a vehicle in this group
	if( ubGroupId == 0 )
	{
		return ( -1 );
	}

	for( iCounter = 0; iCounter < ubNumberOfVehicles ; iCounter++ )
	{
		// might have an empty slot
		if( pVehicleList[ iCounter ].fValid == TRUE )
		{
			if( pVehicleList[ iCounter ].ubMovementGroup == ubGroupId )
			{
				return( iCounter );
			}
		}
	}

	return( -1 );
}

// add all people in this vehicle to the mvt group for benifit of prebattle interface
BOOLEAN AddVehicleMembersToMvtGroup( INT32 iId )
{
	INT32 iCounter = 0;

	if( VehicleIdIsValid( iId ) == FALSE )
	{
		return( FALSE );
	}

	// clear the vehicle people list out
	// RemoveAllPlayersFromGroup( pVehicleList[ iId ].ubMovementGroup );

	// go through list of mercs in vehicle and set all thier states as arrived
	for( iCounter = 0; iCounter < gNewVehicle[ pVehicleList[ iId ].ubVehicleType ].iNewSeatingCapacities; iCounter++ )
	{
		TacticalActor* passenger =
			ResolveVehiclePassenger( iId, iCounter );
		if( passenger != NULL )
		{
			AddPlayerToGroup(
				pVehicleList[ iId ].ubMovementGroup, passenger );
		}
	}

	return( TRUE );
}


BOOLEAN InjurePersonInVehicle( INT32 iId, TacticalActor *pSoldier, UINT8 ubPointsOfDmg )
{
	// find this person, see if they have this many pts left, if not, kill them


	// find if vehicle is valid
	if( VehicleIdIsValid( iId ) == FALSE )
	{
		return ( FALSE );
	}

	// check if soldier is valid
	if( pSoldier == NULL )
	{
		return ( FALSE );
	}

	// now check hpts of merc
	if( pSoldier->vitals().health() == 0 )
	{
		// guy is dead, leave
		return( FALSE );
	}

	// see if we will infact kill them
	if( ubPointsOfDmg >= pSoldier->vitals().health() )
	{
		return( KillPersonInVehicle( iId, pSoldier ) );
	}

	// otherwise hurt them
	TacticalActorDamageResolution::takeDamage(*pSoldier,  0, ubPointsOfDmg, ubPointsOfDmg, TAKE_DAMAGE_GUNFIRE, NOBODY, NOWHERE, 0, TRUE );

	(void)TacticalActorDamageFeedback::presentHit(*pSoldier);

	return( TRUE );
}

BOOLEAN KillPersonInVehicle( INT32 iId, TacticalActor *pSoldier )
{
	// find if vehicle is valid
	if( VehicleIdIsValid( iId ) == FALSE )
	{
		return ( FALSE );
	}

	// check if soldier is valid
	if( pSoldier == NULL )
	{
		return ( FALSE );
	}

	// now check hpts of merc
	if( pSoldier->vitals().health() == 0 )
	{
		// guy is dead, leave
		return( FALSE );
	}

	// otherwise hurt them
	TacticalActorDamageResolution::takeDamage(*pSoldier,  0, 100, 100, TAKE_DAMAGE_BLOODLOSS, NOBODY, NOWHERE, 0, TRUE );

	return( TRUE );
}

BOOLEAN KillAllInVehicle( INT32 iId )
{
	INT32 iCounter = 0;

	// find if vehicle is valid
	if( VehicleIdIsValid( iId ) == FALSE )
	{
		return ( FALSE );
	}

	// go through list of occupants and kill them
	for( iCounter = 0; iCounter < gNewVehicle[ pVehicleList[ iId ].ubVehicleType ].iNewSeatingCapacities; iCounter++ )
	{
		TacticalActor* passenger =
			ResolveVehiclePassenger( iId, iCounter );
		if( passenger != NULL )
		{
			// somebody who is dead already does not save those behind them
			(void)KillPersonInVehicle( iId, passenger );
		}
	}
	return ( TRUE );
}

// anv: for hurting heli passengers on SAM attack
BOOLEAN HurtPassengersInHelicopter( INT32 iId )
{
	INT32 iCounter = 0;
	// find if vehicle is valid
	if( VehicleIdIsValid( iId ) == FALSE )
	{
		return ( FALSE );
	}

	// go through list of occupants and hurt them
	for( iCounter = 0; iCounter < gNewVehicle[ pVehicleList[ iId ].ubVehicleType ].iNewSeatingCapacities; iCounter++ )
	{
		TacticalActor* passenger =
			ResolveVehiclePassenger( iId, iCounter );
		if( passenger != NULL )
		{
			if( PreRandom(100) < gHelicopterSettings.ubHelicopterPassengerHitChance )
			{
				if( InjurePersonInVehicle( iId, passenger,
					gHelicopterSettings.ubHelicopterPassengerHitMinDamage + PreRandom( gHelicopterSettings.ubHelicopterPassengerHitMaxDamage - gHelicopterSettings.ubHelicopterPassengerHitMinDamage ) ) == FALSE )
				{
					return( FALSE );
				}
			}
		}
	}
	return ( TRUE );
}

INT32 GetNumberInVehicle( INT32 iId )
{
	// find if vehicle is valid
	if( VehicleIdIsValid( iId ) == FALSE )
	{
		return ( 0 );
	}

	INT32 count = 0;
	const INT32 seatingCapacity = GetVehicleSeatingCapacity( iId );
	for( INT32 seat = 0; seat < seatingCapacity; ++seat )
	{
		if( GetJa2VehiclePassengerActor(
				static_cast<std::size_t>( iId ),
				static_cast<std::size_t>( seat ) ).valid() )
		{
			++count;
		}
	}
	return count;
}

INT32 GetNumberOfNonEPCsInVehicle( INT32 iId )
{
	// go through list of occupants in vehicles and count them
	INT32 iCounter = 0;
	INT32 iCount = 0;

	// find if vehicle is valid
	if( VehicleIdIsValid( iId ) == FALSE )
	{
		return ( 0 );
	}

	for( iCounter = 0; iCounter < gNewVehicle[ pVehicleList[ iId ].ubVehicleType ].iNewSeatingCapacities; iCounter++ )
	{
		TacticalActor* passenger =
			ResolveVehiclePassenger( iId, iCounter );
		if( passenger != NULL && !AM_AN_EPC( passenger ) )
		{
			iCount++;
		}
	}

	return( iCount );
}

BOOLEAN IsRobotControllerInVehicle( INT32 iId )
{
	// go through list of occupants in vehicles and count them
	INT32 iCounter = 0;
	TacticalActor * pSoldier;

	// find if vehicle is valid
	if( VehicleIdIsValid( iId ) == FALSE )
	{
		return ( 0 );
	}

	for( iCounter = 0; iCounter < gNewVehicle[ pVehicleList[ iId ].ubVehicleType ].iNewSeatingCapacities; iCounter++ )
	{
		pSoldier = ResolveVehiclePassenger( iId, iCounter );
		if ( pSoldier != NULL && TacticalActorRobotics::isControlling(*pSoldier) )
		{
			return( TRUE );
		}
	}

	return( FALSE );
}



BOOLEAN AnyAccessibleVehiclesInSoldiersSector( TacticalActor *pSoldier )
{
	INT32 iCounter = 0;

	for( iCounter = 0; iCounter < ubNumberOfVehicles ; iCounter++ )
	{
		if ( pVehicleList[ iCounter ].fValid == TRUE )
		{
			if ( IsThisVehicleAccessibleToSoldier( pSoldier, iCounter ) )
			{
				return( TRUE );
			}
		}
	}

	return( FALSE );
}

TacticalActor *GetDriver( INT32 iID )
{
	INT32 iCounter;
	if( VehicleIdIsValid( iID ) == FALSE )
	{
		return( NULL );
	}
	TacticalActor* driver = ResolveJa2VehicleDriverActor(
		static_cast<std::size_t>( iID ) );
	if( driver != NULL )
	{
		return driver;
	}
	else
	{
		// anv: if vehicle has no driver, return any passenger
		for( iCounter = 0; iCounter < gNewVehicle[ pVehicleList[ iID ].ubVehicleType ].iNewSeatingCapacities; iCounter++ )
		{
			TacticalActor* passenger =
				ResolveVehiclePassenger( iID, iCounter );
			if( passenger != NULL )
			{
				return( passenger );
			}
		}
	}
	return( NULL );
}


void SetDriver( INT32 iID, SoldierID ubID )
{
	if( VehicleIdIsValid( iID ) == FALSE )
	{
		return;
	}
	// anv: first make sure previous driver won't be driver anymore
	TacticalActor* prevDriver =
		ResolveJa2VehicleDriverActor(
			static_cast<std::size_t>( iID ) );

	if( prevDriver && prevDriver->deployment().vehicleId() == iID )
	{
		if( prevDriver )
		{
			prevDriver->status().flags() &= ~(SOLDIER_DRIVER);
			if( GetSeatIndexFromSoldier( prevDriver ) != (-1) )
			{
				prevDriver->status().flags() |= SOLDIER_PASSENGER;
			}
		}
	}
	(void)SetJa2VehicleDriverActor(
		static_cast<std::size_t>( iID ),
		TacticalEntityId{} );
	// set proper flags
	if( ubID != NOBODY )
	{
		TacticalActor* driver =
			GetJa2SoldierRepository().resolve(ubID.i);
		if( !driver ) return;
		const TacticalEntityId driverActor =
			GetJa2TacticalEntityId( *driver );
		if( !SetJa2VehicleDriverActor(
				static_cast<std::size_t>( iID ),
				driverActor ) )
		{
			return;
		}
		driver->status().flags() |= SOLDIER_DRIVER;
		driver->status().flags() &= ~(SOLDIER_PASSENGER);
	}
}


#ifdef JA2TESTVERSION
void VehicleTest( void )
{
	SetUpHelicopterForPlayer( 9,1, gNewVehicle[ HELICOPTER ].NewPilot, HELICOPTER );
}
#endif


BOOLEAN IsEnoughSpaceInVehicle( INT32 iID )
{
	// find if vehicle is valid
	if( VehicleIdIsValid( iID ) == FALSE )
	{
		return ( FALSE );
	}

	const INT32 seatingCapacity = GetVehicleSeatingCapacity( iID );
	if ( seatingCapacity == 0 ||
		GetNumberInVehicle( iID ) >= seatingCapacity )
	{
		return( FALSE );
	}

	return( TRUE );
}

BOOLEAN PutSoldierInVehicle( TacticalActor *pSoldier, INT8 bVehicleId )
{

	TacticalActor *pVehicleSoldier = NULL;

	if( ( pSoldier->deployment().sectorX() != gWorldSectorX ) || ( pSoldier->deployment().sectorY() != gWorldSectorY ) || ( pSoldier->deployment().sectorZ() != 0 ) || ( bVehicleId	== iHelicopterVehicleId ) )
	{
		// add the soldier
		return( AddSoldierToVehicle( pSoldier, bVehicleId ) );
	}
	else
	{
		// grab the soldier struct for the vehicle
		pVehicleSoldier = GetSoldierStructureForVehicle( bVehicleId );

		// enter the vehicle
		return( EnterVehicle( pVehicleSoldier, pSoldier ) );
	}
}


BOOLEAN TakeSoldierOutOfVehicle( TacticalActor *pSoldier )
{
	// if not in vehicle, don't take out, not much point, now is there?
	if( pSoldier->assignment().current() != VEHICLE )
	{
		return( FALSE );
	}

	if( ( pSoldier->deployment().sectorX() != gWorldSectorX ) || ( pSoldier->deployment().sectorY() != gWorldSectorY ) || ( pSoldier->deployment().sectorZ() != 0 ) || !pSoldier->roster().inSector() )
	{
		// add the soldier
		return( RemoveSoldierFromVehicle( pSoldier, pSoldier->deployment().vehicleId() ) );
	}
	else
	{
		// helicopter isn't a soldiertype instance
		if( pSoldier->deployment().vehicleId() == iHelicopterVehicleId )
		{
			return( RemoveSoldierFromVehicle( pSoldier, pSoldier->deployment().vehicleId() ) );
		}
		else
		{
			// exit the vehicle
			return( ExitVehicle( pSoldier ) );
		}
	}
}



BOOLEAN EnterVehicle( TacticalActor *pVehicle, TacticalActor *pSoldier, UINT8 ubSeatIndex )
{
	if ( pVehicle == NULL || pSoldier == NULL ||
		!( pVehicle->status().flags() & SOLDIER_VEHICLE ) ||
		!VehicleIdIsValid( pVehicle->vehicleState().tacticalVehicleId() ) )
	{
		return( FALSE );
	}

	const INT32 seatingCapacity =
		GetVehicleSeatingCapacity( pVehicle->vehicleState().tacticalVehicleId() );
	if ( seatingCapacity == 0 || ubSeatIndex >= seatingCapacity )
	{
		return( FALSE );
	}

	// TEST IF IT'S VALID...
	if ( pVehicle->status().flags() & SOLDIER_VEHICLE )
	{
		// Is there room...
		if ( IsEnoughSpaceInVehicle( pVehicle->vehicleState().tacticalVehicleId() ) )
		{
			// anv: check if preferred seat is already taken, if so automatically choose another
			if ( ResolveVehiclePassenger(
					pVehicle->vehicleState().tacticalVehicleId(),
					ubSeatIndex ) != NULL )
			{
				ubSeatIndex = 0;
			}

			INT16	sAPCost = APBPConstants[AP_ENTER_VEHICLE];
			//Are we currently in combat?
			if(IsJa2TacticalCombatActive())
			{
				if(EnoughPoints(pSoldier, sAPCost, 0, TRUE))
					DeductPoints(pSoldier, sAPCost, 0);
				else
					return( FALSE );
			}

			// OK, add....
			if ( !AddSoldierToVehicle( pSoldier, pVehicle->vehicleState().tacticalVehicleId(), ubSeatIndex) )
				return( FALSE);

			if ( !(guiTacticalInterfaceFlags & INTERFACE_MAPSCREEN ) )
			{
				// Change to team panel if we are not already...
				SetCurrentInterfacePanel( TEAM_PANEL );
			}

			return( TRUE );
		}
	}

	return( FALSE );
}

TacticalActor *GetVehicleSoldierPointerFromPassenger( TacticalActor *pSrcSoldier )
{
	TacticalActor *pSoldier;

	// End the turn of player charactors
	SoldierID cnt = gTacticalStatus.Team[ gbPlayerNum ].bFirstID;

	// look for all mercs on the same team,
	for ( ; cnt <= gTacticalStatus.Team[ gbPlayerNum ].bLastID; ++cnt )
	{
		pSoldier = GetJa2SoldierRepository().resolve(cnt.i);
		if ( pSoldier->roster().active() && pSoldier->status().flags() & SOLDIER_VEHICLE )
		{
			// Check ubID....
			if ( pSoldier->vehicleState().tacticalVehicleId() == pSrcSoldier->deployment().vehicleId() )
			{
				return( pSoldier );
			}
		}
	}

	return( NULL );
}


BOOLEAN ExitVehicle( TacticalActor *pSoldier )
{
	TacticalActor		*pVehicle;
	UINT8					ubDirection;
	INT32 sGridNo;

	// Get vehicle from soldier...
	pVehicle = GetVehicleSoldierPointerFromPassenger( pSoldier );

	if ( pVehicle == NULL )
	{
		return( FALSE );
	}

	INT16	sAPCost = APBPConstants[AP_EXIT_VEHICLE];
	//Are we currently in combat?
	if(IsJa2TacticalCombatActive())
	{
		if(EnoughPoints(pSoldier, sAPCost, 0, TRUE))
			DeductPoints(pSoldier, sAPCost, 0);
		else
			return( FALSE );
	}

	// TEST IF IT'S VALID...
	if ( pVehicle->status().flags() & SOLDIER_VEHICLE )
	{
		sGridNo = FindGridNoFromSweetSpotWithStructDataFromSoldier( pSoldier, pSoldier->movement().mode(), 5, &ubDirection, 3, pVehicle );
		
		if (TileIsOutOfBounds(sGridNo))
		{
			// ATE: BUT we need a place, widen the search
			sGridNo = FindGridNoFromSweetSpotWithStructDataFromSoldier( pSoldier, pSoldier->movement().mode(), 20, &ubDirection, 3, pVehicle );
		}

		// OK, remove....
		RemoveSoldierFromVehicle( pSoldier, pVehicle->vehicleState().tacticalVehicleId() );

		// Were we the driver, and if so, pick another....
		pSoldier->deployment().insertionGrid() = sGridNo;
		pSoldier->deployment().strategicInsertionCode() = INSERTION_CODE_GRIDNO;
		pSoldier->deployment().strategicInsertionData() = pSoldier->deployment().insertionGrid();
		pSoldier->deployment().vehicleId() = -1;

		//AllTeamsLookForAll( FALSE );
		pSoldier->awareness().opponentKnowledge()[ pVehicle->identity().id() ] = 1;

		// Add to sector....
		// On the free tile found above: their old place is the seat inside.
		INT16 sX, sY;
		ConvertGridNoToCenterCellXY(TileIsOutOfBounds(sGridNo) ? pSoldier->position().gridNo() : sGridNo, &sX, &sY);
		(void)TacticalActorWorldPlacement::setPosition(*pSoldier, sX, sY );

		// anv: since now they can shoot it's important to set passenger to proper stance
		// namely, back to standing, because we set them to crouching when entering
		SendChangeSoldierStanceEvent( pSoldier, ANIM_STAND );
		(void)TacticalActorOrientation::setDesiredDirection(*pSoldier, pSoldier->position().direction() );

		// Update visiblity.....
		HandleSight(pSoldier,SIGHT_LOOK | SIGHT_RADIO );
	
		if( !gGameExternalOptions.fAddPassengerToAnySquad )
		{
			// Add to unique squad....
			AddCharacterToUniqueSquad( pSoldier );
		}
		else
		{
			// anv: optionally add to any squad
			AddCharacterToAnySquad( pSoldier );
		}

		// can't call SetCurrentSquad OR SelectSoldier in mapscreen, that will initialize interface panels!!!
		if ( GetCurrentScreen() == GAME_SCREEN )
		{
			if( gGameExternalOptions.fPassengerLeavingSwitchToNewSquad )
			{
				SetCurrentSquad( pSoldier->assignment().current(), TRUE );

				SelectSoldier( pSoldier->identity().id(), FALSE, TRUE );
			}
			else
			{
				SoldierID usTempSelectedSoldier = gusSelectedSoldier;

				SetCurrentSquad( CurrentSquad(), TRUE );

				SelectSoldier( usTempSelectedSoldier, FALSE, FALSE );
			}

		}

		PlayJA2Sample( pVehicleList[ pVehicle->vehicleState().tacticalVehicleId() ].iOutOfSound, RATE_11025, SoundVolume( HIGHVOLUME, pVehicle->position().gridNo() ), 1, SoundDir( pVehicle->position().gridNo() ) );		return( TRUE );
	}

	return( FALSE );
}

BOOLEAN ChangeVehicleSeat( TacticalActor *pVehicle, TacticalActor *pSoldier, UINT8 ubSeatIndex )
{
	if ( pVehicle == NULL || pSoldier == NULL ||
		ubSeatIndex >= GetVehicleSeatingCapacity( pVehicle->vehicleState().tacticalVehicleId() ) )
	{
		return( FALSE );
	}

	// TEST IF IT'S VALID...
	if ( pVehicle->status().flags() & SOLDIER_VEHICLE )
	{
		// anv: check if preferred seat is available
		const INT32 vehicleId =
			pVehicle->vehicleState().tacticalVehicleId();
		if ( ResolveVehiclePassenger(
				vehicleId, ubSeatIndex ) == NULL )
		{

			INT8 bCurrentSeatIndex = GetSeatIndexFromSoldier( pSoldier );
			if( bCurrentSeatIndex == (-1) )
			{
				return( FALSE );
			}

			INT16	sAPCost = APBPConstants[AP_CHANGE_SEAT_VEHICLE];

			//Are we currently in combat?
			if(IsJa2TacticalCombatActive())
			{
				if( gNewVehicle[pVehicleList[ pVehicle->vehicleState().tacticalVehicleId() ].ubVehicleType].VehicleSeats[bCurrentSeatIndex].ubCompartment !=
					gNewVehicle[pVehicleList[ pVehicle->vehicleState().tacticalVehicleId() ].ubVehicleType].VehicleSeats[ubSeatIndex].ubCompartment )
				{
					// different compartment!
					ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, pVehicleSeatsStrings[1] );
					return( FALSE );
				}

				if(EnoughPoints(pSoldier, sAPCost, 0, TRUE))
					DeductPoints(pSoldier, sAPCost, 0);
				else
					return( FALSE );
			}

			if( !MoveJa2VehiclePassengerActor(
					static_cast<std::size_t>( vehicleId ),
					static_cast<std::size_t>( bCurrentSeatIndex ),
					static_cast<std::size_t>( ubSeatIndex ) ) )
			{
				return( FALSE );
			}

			if( gNewVehicle[pVehicleList[ pVehicle->vehicleState().tacticalVehicleId() ].ubVehicleType].VehicleSeats[bCurrentSeatIndex].fDriver )
			{
				SetDriver( pVehicle->vehicleState().tacticalVehicleId(), NOBODY );
			}

			if( gNewVehicle[pVehicleList[ pVehicle->vehicleState().tacticalVehicleId() ].ubVehicleType].VehicleSeats[ubSeatIndex].fDriver )
			{
				SetDriver( pVehicle->vehicleState().tacticalVehicleId(), pSoldier->identity().id() );
			}

			// set proper initial rotation
			UINT8 ubRotation = gNewVehicle[ pVehicleList[ pVehicle->vehicleState().tacticalVehicleId() ].ubVehicleType ].VehicleSeats[ ubSeatIndex ].ubRotation;
			pSoldier->animationActivity().turningCostWaived() = TRUE;
			(void)TacticalActorOrientation::setDesiredDirection(*pSoldier, ( pVehicle->pathing().desiredDirection() + ubRotation ) % NUM_WORLD_DIRECTIONS );

			UpdateAllVehiclePassengersGridNo( pVehicle );
			
			return( TRUE );
		}
	}

	return( FALSE );
}

BOOLEAN SwapVehicleSeat( TacticalActor *pVehicle, TacticalActor *pSoldier, UINT8 ubSeatIndex )
{
	if ( pVehicle == NULL || pSoldier == NULL ||
		ubSeatIndex >= GetVehicleSeatingCapacity( pVehicle->vehicleState().tacticalVehicleId() ) )
	{
		return( FALSE );
	}

	// TEST IF IT'S VALID...
	if ( pVehicle->status().flags() & SOLDIER_VEHICLE )
	{
		const INT32 vehicleId =
			pVehicle->vehicleState().tacticalVehicleId();
		TacticalActor *pSoldier2 =
			ResolveVehiclePassenger( vehicleId, ubSeatIndex );

		if ( pSoldier2 != NULL )
		{
			INT8 bCurrentSeatIndex = GetSeatIndexFromSoldier( pSoldier );
			if( bCurrentSeatIndex == (-1) )
			{
				return( FALSE );
			}

			INT16	sAPCost = APBPConstants[AP_CHANGE_SEAT_VEHICLE];

			//Are we currently in combat?
			if(IsJa2TacticalCombatActive())
			{
				if( gNewVehicle[pVehicleList[ pVehicle->vehicleState().tacticalVehicleId() ].ubVehicleType].VehicleSeats[bCurrentSeatIndex].ubCompartment !=
					gNewVehicle[pVehicleList[ pVehicle->vehicleState().tacticalVehicleId() ].ubVehicleType].VehicleSeats[ubSeatIndex].ubCompartment )
				{
					// different compartment!
					ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, pVehicleSeatsStrings[1] );		
					return( FALSE );
				}

				if( EnoughPoints(pSoldier, sAPCost, 0, TRUE) && EnoughPoints(pSoldier2, sAPCost, 0, TRUE) )
				{
					DeductPoints(pSoldier, sAPCost, 0);
					DeductPoints(pSoldier2, sAPCost, 0);
				}
				else
					return( FALSE );
			}

			if( !SwapJa2VehiclePassengerActors(
					static_cast<std::size_t>( vehicleId ),
					static_cast<std::size_t>( bCurrentSeatIndex ),
					static_cast<std::size_t>( ubSeatIndex ) ) )
			{
				return( FALSE );
			}

			if( gNewVehicle[pVehicleList[ pVehicle->vehicleState().tacticalVehicleId() ].ubVehicleType].VehicleSeats[bCurrentSeatIndex].fDriver )
			{
				SetDriver( pVehicle->vehicleState().tacticalVehicleId(), pSoldier2->identity().id() );
			}

			if( gNewVehicle[pVehicleList[ pVehicle->vehicleState().tacticalVehicleId() ].ubVehicleType].VehicleSeats[ubSeatIndex].fDriver )
			{
				SetDriver( pVehicle->vehicleState().tacticalVehicleId(), pSoldier->identity().id() );
			}

			// set proper initial rotations
			UINT8 ubRotation = gNewVehicle[ pVehicleList[ pVehicle->vehicleState().tacticalVehicleId() ].ubVehicleType ].VehicleSeats[ ubSeatIndex ].ubRotation;
			pSoldier->animationActivity().turningCostWaived() = TRUE;
			(void)TacticalActorOrientation::setDesiredDirection(*pSoldier, ( pVehicle->pathing().desiredDirection() + ubRotation ) % NUM_WORLD_DIRECTIONS );

			ubRotation = gNewVehicle[ pVehicleList[ pVehicle->vehicleState().tacticalVehicleId() ].ubVehicleType ].VehicleSeats[ bCurrentSeatIndex ].ubRotation;
			pSoldier2->animationActivity().turningCostWaived() = TRUE;
			(void)TacticalActorOrientation::setDesiredDirection(*pSoldier2, ( pVehicle->pathing().desiredDirection() + ubRotation ) % NUM_WORLD_DIRECTIONS );

			UpdateAllVehiclePassengersGridNo( pVehicle );
			
			return( TRUE );
		}
		else
		{
			return( ChangeVehicleSeat( pVehicle, pSoldier, ubSeatIndex ) );
		}
	}

	return( FALSE );
}

void AddPassangersToTeamPanel( INT32 iId )
{
	INT32 cnt;

	for( cnt = 0; cnt < gNewVehicle[ pVehicleList[ iId ].ubVehicleType ].iNewSeatingCapacities; cnt++ )
	{
		TacticalActor* passenger =
			ResolveVehiclePassenger( iId, cnt );
		if( passenger != NULL )
		{
			// add character
			AddPlayerToInterfaceTeamSlot(
				passenger->identity().id() );
		}
	}
}


void VehicleTakeDamage( UINT8 ubID, UINT8 ubReason, INT16 sDamage, INT32 sGridNo, SoldierID ubAttackerID )
{
	if ( ubReason != TAKE_DAMAGE_GAS_FIRE && ubReason != TAKE_DAMAGE_GAS_NOTFIRE )
	{
		PlayJA2Sample( (UINT32)( S_METAL_IMPACT3 ), RATE_11025, SoundVolume( MIDVOLUME, sGridNo ), 1, SoundDir( sGridNo ) );
	}

	// check if there was in fact damage done to the vehicle
	if( ( ubReason == TAKE_DAMAGE_HANDTOHAND ) || ( ubReason == TAKE_DAMAGE_GAS_FIRE ) || ( ubReason == TAKE_DAMAGE_GAS_NOTFIRE ) )
	{
		// nope
		return;
	}

	if( pVehicleList[ ubID ].fDestroyed == FALSE )
	{
		switch( ubReason )
		{
			case( TAKE_DAMAGE_GUNFIRE ):
			case( TAKE_DAMAGE_EXPLOSION):
			case( TAKE_DAMAGE_STRUCTURE_EXPLOSION):

			HandleCriticalHitForVehicleInLocation( ubID, sDamage, sGridNo, ubAttackerID );
			break;
		}
	}
}


void HandleCriticalHitForVehicleInLocation( UINT8 ubID, INT16 sDmg, INT32 sGridNo, SoldierID ubAttackerID )
{
	// check state the armor was s'posed to be in vs. the current state..the difference / orig state is % chance
	// that a critical hit will occur
	TacticalActor *pSoldier;
	BOOLEAN	fMadeCorpse = FALSE;


	pSoldier = GetSoldierStructureForVehicle( ubID );
    Assert(pSoldier);

	if ( sDmg > pSoldier->vitals().health() )
	{
		pSoldier->vitals().health() = 0;
	}
	else
	{
		// Decrease Health
		pSoldier->vitals().health() -= sDmg;
	}

	if ( pSoldier->vitals().health() < OKLIFE )
	{
		pSoldier->vitals().health() = 0;
	}

	//Show damage
	pSoldier->combatResult().accumulatedDamage() += sDmg;
	if ( gpBattleEventObserver != NULL )
	{
		gpBattleEventObserver->lifeShown( *pSoldier, sDmg );
	}

	if ( pSoldier->roster().inSector() && pSoldier->awareness().visibility() != -1 )
	{
		// If we are already dead, don't show damage!
		if ( sDmg != 0 )
		{
			// Display damage
			INT16 sMercScreenX, sMercScreenY, sOffsetX, sOffsetY;

			// Set Damage display counter
			pSoldier->damageDisplay().displayFlag() = TRUE;
			pSoldier->damageDisplay().counter() = 0;

			GetSoldierScreenPos( pSoldier, &sMercScreenX, &sMercScreenY );
			GetSoldierAnimOffsets( pSoldier, &sOffsetX, &sOffsetY );
			pSoldier->damageDisplay().offsetX() = sOffsetX;
			pSoldier->damageDisplay().offsetY() = sOffsetY;
		}
	}

	if ( pSoldier->vitals().health() == 0 && !pVehicleList[ ubID ].fDestroyed )
	{
		pVehicleList[ ubID ].fDestroyed	= TRUE;

		// Explode vehicle...
		INT16 sX, sY;
		ConvertGridNoToCenterCellXY(sGridNo, &sX, &sY);
		IgniteExplosion( ubAttackerID, sX, sY, 0, sGridNo, GREAT_BIG_EXPLOSION, 0 );

		if ( pSoldier != NULL )
		{
			// Tacticlly remove soldier....
			// TacticalActorAnimationTransitions::initializeAnimation(*pSoldier,  VEHICLE_DIE, 0, FALSE );
			//TacticalRemoveSoldier( pSoldier->identity().id() );

			CheckForAndHandleSoldierDeath( pSoldier, &fMadeCorpse );
		}

	// Kill all in vehicle...
	KillAllInVehicle( ubID );

	}

	return;
}



BOOLEAN DoesVehicleNeedAnyRepairs( INT32 iVehicleId )
{
	TacticalActor		*pVehicleSoldier = NULL;


	// is the vehicle in fact a valid vehicle
	if( VehicleIdIsValid( iVehicleId ) == FALSE )
	{
		// nope
		return( FALSE );
	}

	// Skyrider isn't damagable/repairable
	if ( iVehicleId == iHelicopterVehicleId )
	{
		return( FALSE );
	}

	// get the vehicle soldiertype
	pVehicleSoldier = GetSoldierStructureForVehicle( iVehicleId );

	if ( pVehicleSoldier->vitals().health() != pVehicleSoldier->vitals().maximumHealth() )
	{
		return( TRUE );
	}

	// everything is in perfect condition
	return( FALSE);
}


INT8 RepairVehicle( INT32 iVehicleId, UINT8 ubRepairPtsLeft, BOOLEAN *pfNothingToRepair )
{
	TacticalActor		*pVehicleSoldier = NULL;
	INT8					bRepairPtsUsed = 0;
	INT8					bOldLife;

	// is the vehicle in fact a valid vehicle
	if( VehicleIdIsValid( iVehicleId ) == FALSE )
	{
		// nope
		return( bRepairPtsUsed );
	}

	// Skyrider isn't damagable/repairable
	if ( iVehicleId == iHelicopterVehicleId )
	{
		return( bRepairPtsUsed );
	}

	// get the vehicle soldiertype
	pVehicleSoldier = GetSoldierStructureForVehicle( iVehicleId );

	if ( !DoesVehicleNeedAnyRepairs( iVehicleId ) )
	{
		return( bRepairPtsUsed );
	}

	bOldLife = pVehicleSoldier->vitals().health();

	// Repair
	pVehicleSoldier->vitals().health() += ( ubRepairPtsLeft / VEHICLE_REPAIR_POINTS_DIVISOR );

	// Check
	if ( pVehicleSoldier->vitals().health() > pVehicleSoldier->vitals().maximumHealth() )
	{
		pVehicleSoldier->vitals().health() = pVehicleSoldier->vitals().maximumHealth();
	}

	// Calculate pts used;
	bRepairPtsUsed = ( pVehicleSoldier->vitals().health() - bOldLife ) * VEHICLE_REPAIR_POINTS_DIVISOR;

	// ARM: personally, I'd love to know where in Arulco the mechanic gets the PARTS to do this stuff, but hey, it's a game!
	(*pfNothingToRepair) = !DoesVehicleNeedAnyRepairs( iVehicleId );

	return( bRepairPtsUsed );
}


/*
INT16 GetOrigInternalArmorValueForVehicleInLocation( UINT8 ubID, UINT8 ubLocation )
{
	INT16 sArmorValue = 0;

	sArmorValue = sVehicleInternalOrigArmorValues[ pVehicleList[ ubID ].ubVehicleType ][ ubLocation ];

	// return the armor value
	return( sArmorValue );
}
*/

TacticalActor * GetSoldierStructureForVehicle( INT32 iId )
{
	if( iId == (-1) )
	{
		return( 0 );
	}

	for( INT32 iCounter = 0; iCounter < TOTAL_SOLDIERS; iCounter++ )
	{
		TacticalActor *pSoldier =
			GetJa2SoldierRepository().resolve(iCounter);

		if( pSoldier->status().flags() & SOLDIER_VEHICLE )
		{
			if ( pSoldier->roster().active() )
			{
				if( pSoldier->vehicleState().tacticalVehicleId() == iId )
				{
					return( pSoldier );
				}
			}
		}
	}

	// Didn't find the vehicle
	return( 0 );
}


void SetUpArmorForVehicle( UINT8 ubID )
{
/*
	// set up the internal and external armor for vehicles
	for( iCounter = 0; iCounter < NUMBER_OF_INTERNAL_HIT_LOCATIONS_IN_VEHICLE; iCounter++ )
	{
		pVehicleList[ ubID ].sInternalHitLocations[ iCounter ] = sVehicleInternalOrigArmorValues[ pVehicleList[ ubID ].ubVehicleType ][ iCounter ];
	}


	for( iCounter = 0; iCounter < NUMBER_OF_EXTERNAL_HIT_LOCATIONS_ON_VEHICLE; iCounter++ )
	{
		pVehicleList[ ubID ].sExternalArmorLocationsStatus[ iCounter ] = 100;
	}
	*/

	// for armour type, store the index into the armour table itself
	pVehicleList[ ubID ].sArmourType = Item[ gNewVehicle[ pVehicleList[ ubID ].ubVehicleType ].sNewVehicleArmourType ].ubClassIndex;

	return;
}

void AdjustVehicleAPs( TacticalActor *pSoldier, INT16 *pubPoints )
{
	INT16 pubDeducations = 0;
	INT32 iCounter = 0;

	// Flugente: this is stupid. Why is the AP calculation for vehicles based on stats? Those are machines, dammit.
	// and why a hardcoded bonus of 35?
	// I've changed this - now a car always gets max AP, which can then be reduced by damage it received.
	//(*pubPoints) += 35;
	(*pubPoints) = gubMaxActionPoints[pSoldier->identity().bodyType()];

	// check for state of critcals


	// handle for each engine crit
	pubDeducations += pVehicleList[ pSoldier->vehicleState().tacticalVehicleId() ].sCriticalHits[ ENGINE_HIT_LOCATION ] * COST_PER_ENGINE_CRIT;

	// handle each tire
	for( iCounter = RF_TIRE_HIT_LOCATION; iCounter < LR_TIRE_HIT_LOCATION; iCounter++ )
	{
		if( pVehicleList[ pSoldier->vehicleState().tacticalVehicleId() ].sCriticalHits[ iCounter ] )
		{
			pubDeducations += COST_PER_TIRE_HIT;
		}
	}

	// make sure we don't go too far
	if( pubDeducations > (*pubPoints) )
	{
		pubDeducations = (*pubPoints);
	}

	// now deduct pts
	(*pubPoints) -= pubDeducations;
}



BOOLEAN SaveVehicleInformationToSaveGameFile( HWFILE hFile )
{
	UINT32	uiNumBytesWritten;
	PathStPtr	pTempPathPtr;
	UINT32		uiNodeCount=0;
	UINT8		cnt;
	UINT8			ubPassengerCnt=0;

	//Save the number of elements
	FileWrite( hFile, &ubNumberOfVehicles, sizeof( UINT8 ), &uiNumBytesWritten );
	if( uiNumBytesWritten != sizeof( UINT8 ) )
	{
		return( FALSE );
	}

	//loop through all the vehicles and save each one
	for( cnt=0; cnt< ubNumberOfVehicles; cnt++ )
	{
		//save if the vehicle spot is valid
		FileWrite( hFile, &pVehicleList[cnt].fValid, sizeof( BOOLEAN ), &uiNumBytesWritten );
		if( uiNumBytesWritten != sizeof( BOOLEAN ) )
		{
			return( FALSE );
		}

		if( pVehicleList[cnt].fValid )
		{
			// Portable save-format v2: write the vehicle field-by-field. pMercPath
			// is a runtime pointer (path saved separately below). Pointer-free
			// passenger identities retain the established profile-ID representation
			// (NO_PROFILE if empty) at its fixed 32-bit width.
			VEHICLETYPE& v = pVehicleList[cnt];
			SaveWriter w(hFile);
			w.u8 (v.ubMovementGroup);
			w.u8 (v.ubVehicleType);
			w.i16(v.sSectorX); w.i16(v.sSectorY); w.i16(v.sSectorZ);
			w.boolean(v.fBetweenSectors);
			w.i32(v.sGridNo);
			for( ubPassengerCnt = 0; ubPassengerCnt < MAXPASSENGERS; ++ubPassengerCnt )
			{
				TacticalActor* passenger =
					ResolveVehiclePassenger( cnt, ubPassengerCnt );
				UINT32 uiPassengerID = passenger
					? (UINT32)passenger->identity().profile()
					: (UINT32)NO_PROFILE;
				w.u32(uiPassengerID);
			}
			TacticalActor* driver =
				ResolveJa2VehicleDriverActor(
					static_cast<std::size_t>( cnt ) );
			w.u16(driver ? driver->identity().id().i : NOBODY.i);
			for( UINT8 i = 0; i < NUMBER_OF_EXTERNAL_HIT_LOCATIONS_ON_VEHICLE; ++i ) w.i16(v.sInternalHitLocations[i]);
			w.i16(v.sArmourType);
			for( UINT8 i = 0; i < NUMBER_OF_EXTERNAL_HIT_LOCATIONS_ON_VEHICLE; ++i ) w.i16(v.sExternalArmorLocationsStatus[i]);
			for( UINT8 i = 0; i < NUMBER_OF_INTERNAL_HIT_LOCATIONS_IN_VEHICLE; ++i ) w.i16(v.sCriticalHits[i]);
			w.i32(v.iOnSound); w.i32(v.iOffSound); w.i32(v.iMoveSound); w.i32(v.iOutOfSound);
			w.boolean(v.fFunctional); w.boolean(v.fDestroyed);
			w.i32(v.iMovementSoundID);
			w.u8 (v.ubProfileID);

			//count the number of nodes in the vehicles path
			uiNodeCount=0;
			pTempPathPtr = pVehicleList[cnt].pMercPath;
			while( pTempPathPtr )
			{
				uiNodeCount++;
				pTempPathPtr = pTempPathPtr->pNext;
			}

			//Save the number of nodes
			w.u32(uiNodeCount);
			if( !w.good() )
			{
				return( FALSE );
			}

			//save all the nodes (path data only; links rebuilt on load)
			pTempPathPtr = pVehicleList[cnt].pMercPath;
			while( pTempPathPtr )
			{
				if( !SavePathNodeToFile( hFile, pTempPathPtr ) )
				{
					return( FALSE );
				}
				pTempPathPtr = pTempPathPtr->pNext;
			}
		}
	}

	return( TRUE );
}


BOOLEAN LoadVehicleInformationFromSavedGameFile( HWFILE hFile, UINT32 uiSavedGameVersion )
{
	UINT32		uiNumBytesRead;
	UINT32		uiTotalNodeCount=0;
	UINT8			cnt;
	UINT32		uiNodeCount=0;
	PathSt		*pPath=NULL;
	UINT8			ubPassengerCnt=0;
	PathSt		*pTempPath;

	//Clear out th vehicle list
	ClearOutVehicleList( );

	//Load the number of elements
	FileRead( hFile, &ubNumberOfVehicles, sizeof( UINT8 ), &uiNumBytesRead );
	if( uiNumBytesRead != sizeof( UINT8 ) )
	{
		return( FALSE );
	}
	if( ubNumberOfVehicles > MAX_VEHICLES )
	{
		ubNumberOfVehicles = 0;
		return( FALSE );
	}

	if( ubNumberOfVehicles != 0 )
	{
		//allocate memory to hold the vehicle list
		pVehicleList = (VEHICLETYPE *)MemAlloc( sizeof( VEHICLETYPE ) * ubNumberOfVehicles );
		if( pVehicleList == NULL )
			return( FALSE );
		memset( pVehicleList, 0, sizeof( VEHICLETYPE ) * ubNumberOfVehicles );


		//loop through all the vehicles and load each one
		for( cnt=0; cnt< ubNumberOfVehicles; cnt++ )
		{
			//Load if the vehicle spot is valid
			FileRead( hFile, &pVehicleList[cnt].fValid, sizeof( BOOLEAN ), &uiNumBytesRead );
			if( uiNumBytesRead != sizeof( BOOLEAN ) )
			{
				return( FALSE );
			}

			if( pVehicleList[cnt].fValid )
			{
				std::array<UINT32, MAXPASSENGERS>
					savedPassengerProfiles{};
				UINT16 savedDriverSlot = NOBODY.i;
				//load the vehicle info (portable v2 -- matches SaveVehicleInformation...)
				{
					VEHICLETYPE& v = pVehicleList[cnt];
					SaveReader r(hFile);
					v.ubMovementGroup = r.u8();
					v.ubVehicleType   = r.u8();
					v.sSectorX = r.i16(); v.sSectorY = r.i16(); v.sSectorZ = r.i16();
					v.fBetweenSectors = r.boolean();
					v.sGridNo = r.i32();
					for( ubPassengerCnt = 0; ubPassengerCnt < MAXPASSENGERS; ++ubPassengerCnt )
						savedPassengerProfiles[ ubPassengerCnt ] = r.u32();
					savedDriverSlot = r.u16();
					for( UINT8 i = 0; i < NUMBER_OF_EXTERNAL_HIT_LOCATIONS_ON_VEHICLE; ++i ) v.sInternalHitLocations[i] = r.i16();
					v.sArmourType = r.i16();
					for( UINT8 i = 0; i < NUMBER_OF_EXTERNAL_HIT_LOCATIONS_ON_VEHICLE; ++i ) v.sExternalArmorLocationsStatus[i] = r.i16();
					for( UINT8 i = 0; i < NUMBER_OF_INTERNAL_HIT_LOCATIONS_IN_VEHICLE; ++i ) v.sCriticalHits[i] = r.i16();
					v.iOnSound = r.i32(); v.iOffSound = r.i32(); v.iMoveSound = r.i32(); v.iOutOfSound = r.i32();
					v.fFunctional = r.boolean(); v.fDestroyed = r.boolean();
					v.iMovementSoundID = r.i32();
					v.ubProfileID = r.u8();
					v.pMercPath = NULL; // rebuilt from the saved nodes below
					if( !r.good() )
					{
						return( FALSE );
					}
				}

				//
				// Build the passenger list
				//

				//loop through all the passengers
				for(ubPassengerCnt=0; ubPassengerCnt<10; ubPassengerCnt++)
				{
					const UINT32 savedProfile =
						savedPassengerProfiles[ ubPassengerCnt ];
					const bool occupied =
						uiSavedGameVersion < 86
							? savedProfile != 0
							: savedProfile != NO_PROFILE;
					if( occupied )
					{
						TacticalActor* passenger =
							FindSoldierByProfileID(
								static_cast<UINT8>( savedProfile ),
								FALSE );
						if( passenger )
						{
							(void)AssignJa2VehiclePassengerActor(
								static_cast<std::size_t>( cnt ),
								static_cast<std::size_t>(
									ubPassengerCnt ),
								GetJa2TacticalEntityId(
									*passenger ) );
						}
					}
				}
				(void)SetJa2VehicleDriverActor(
					static_cast<std::size_t>( cnt ),
					GetJa2TacticalEntityId( savedDriverSlot ) );


				//Load the number of nodes
				FileRead( hFile, &uiTotalNodeCount, sizeof( UINT32 ), &uiNumBytesRead );
				if( uiNumBytesRead != sizeof( UINT32 ) )
				{
					return( FALSE );
				}

				if( uiTotalNodeCount != 0 )
				{
					pPath = NULL;

					pVehicleList[cnt].pMercPath = NULL;

					//loop through each node
					for( uiNodeCount=0; uiNodeCount<uiTotalNodeCount; uiNodeCount++ )
					{
						//allocate memory to hold the vehicle path
						pTempPath = (PathSt *)MemAlloc( sizeof( PathSt ) );
						if( pTempPath == NULL )
							return( FALSE );
						memset( pTempPath, 0, sizeof( PathSt ) );

						//Load all the nodes (path data only; links rebuilt below)
						if( !LoadPathNodeFromFile( hFile, pTempPath ) )
						{
							return( FALSE );
						}


						//
						//Setup the pointer info
						//

						if( pVehicleList[cnt].pMercPath == NULL )
							pVehicleList[cnt].pMercPath = pTempPath;


						//if there is a previous node
						if( pPath != NULL )
						{
							pPath->pNext = pTempPath;

							pTempPath->pPrev = pPath;
						}
						else
							pTempPath->pPrev = NULL;


						pTempPath->pNext = NULL;

						pPath = pTempPath;
					}
				}
				else
				{
					pVehicleList[cnt].pMercPath = NULL;
				}
			}

			// WANNE: This should make savegames before the externalized vehicles compatible.
			if (pVehicleList[cnt].ubVehicleType != pVehicleList[cnt].ubProfileID)
				pVehicleList[cnt].ubVehicleType = pVehicleList[cnt].ubProfileID;
			
		}
	}
	return( TRUE );
}


void SetVehicleSectorValues( INT32 iVehId, UINT8 ubSectorX, UINT8 ubSectorY )
{
	pVehicleList[ iVehId ].sSectorX = ubSectorX;
	pVehicleList[ iVehId ].sSectorY = ubSectorY;

	gMercProfiles[ pVehicleList[ iVehId ].ubProfileID ].sSectorX = ubSectorX;
	gMercProfiles[ pVehicleList[ iVehId ].ubProfileID ].sSectorY = ubSectorY;

}

void UpdateAllVehiclePassengersGridNo( TacticalActor *pSoldier )
{
	INT32 iCounter, iId;
	TacticalActor *pPassenger;

	// If not a vehicle, ignore!
	if ( !( pSoldier->status().flags() & SOLDIER_VEHICLE ) )
	{
		return;
	}

	iId = pSoldier->vehicleState().tacticalVehicleId();

	// Loop through passengers and update each guy's position
	for( iCounter = 0; iCounter < gNewVehicle[ pVehicleList[ iId ].ubVehicleType ].iNewSeatingCapacities; iCounter++ )
	{
		pPassenger = ResolveVehiclePassenger( iId, iCounter );
		if( pPassenger != NULL )
		{
			INT8 bOffsetX = gNewVehicle[ pVehicleList[ iId ].ubVehicleType ].VehicleSeats[ iCounter ].bOffsetX;
			INT8 bOffsetY = gNewVehicle[ pVehicleList[ iId ].ubVehicleType ].VehicleSeats[ iCounter ].bOffsetY;

			FLOAT dXOffset = 0;
			FLOAT dYOffset = 0;
			INT8 dX, dY;
			INT8 bDiagonalX = 0;
			INT8 bDiagonalY = 0;

			switch( pSoldier->identity().bodyType() )
			{
				case ELDORADO:
				case HUMVEE:
				case JEEP:
					bDiagonalY = -1;
			}

			switch( pSoldier->position().direction() )
			{
				case 0:
					dYOffset = -10 * ( bOffsetY + bDiagonalY );
					dXOffset = 10 * bOffsetX;
					break;
				case 1:
					if( bOffsetX < 0 )
					{
						dXOffset = - 10 + 10 * bOffsetY;
						dYOffset = - 10 * bOffsetY;
					}
					else
					{
						dYOffset = 10 + - 10 * bOffsetY;
						dXOffset = 10 * bOffsetY;
					}
					break;
				case 2:
					dXOffset = 10 * ( bOffsetY + bDiagonalY);
					dYOffset = 10 * bOffsetX;
					break;
				case 3:
					dX = bOffsetY;
					dY = bOffsetY;
					if( bOffsetX > 0 )
						dX -= 1;
					else if( bOffsetX < 0 )
						dY -= 1;
					dXOffset = 10 * dX;
					dYOffset = 10 * dY;
					break;
				case 4:
					dYOffset = 10 * ( bOffsetY + bDiagonalY );
					dXOffset = -10 * bOffsetX;
					break;
				case 5:
					if( bOffsetX < 0 )
					{
						dXOffset = 10 + - 10 * bOffsetY;
						dYOffset = 10 * bOffsetY;
					}
					else
					{
						dYOffset = - 10 + 10 * bOffsetY;
						dXOffset = - 10 * bOffsetY;
					}
					break;
				case 6:
					dXOffset = -10 * ( bOffsetY + bDiagonalY );
					dYOffset = -10 * bOffsetX;
					break;
				case 7:				
					dX = bOffsetY;
					dY = bOffsetY;
					if( bOffsetX > 0 )
						dX -= 1;
					else if( bOffsetX < 0 )
						dY -= 1;
					dXOffset = - 10 * dX;
					dYOffset = - 10 * dY;
					break;
			}
			// Set gridno.....
			(void)TacticalActorWorldPlacement::setPosition(*pPassenger, pSoldier->position().worldX() + dXOffset, pSoldier->position().worldY() + dYOffset);
		}
	}
}


BOOLEAN SaveVehicleMovementInfoToSavedGameFile( HWFILE hFile )
{
	UINT32	uiNumBytesWritten = 0;
	//Save all the vehicle movement id's
//	FileWrite( hFile, gubVehicleMovementGroups, sizeof( INT8 ) * 5, &uiNumBytesWritten );
//	if( uiNumBytesWritten != sizeof( INT8 ) * 5 )
//	{
//		return(FALSE);
//	}
	for (int cnt=0; cnt<5; ++cnt) {
		FileWrite( hFile, &gubVehicleMovementGroups[cnt], sizeof( INT8 ), &uiNumBytesWritten );
		if( uiNumBytesWritten != sizeof( INT8 ) ) {
			return(FALSE);
		}
	}

	return( TRUE );
}


BOOLEAN LoadVehicleMovementInfoFromSavedGameFile( HWFILE hFile )
{
	GROUP		*pGroup	=	NULL;
	UINT32	uiNumBytesRead=0;
	//Load in the Squad movement id's
//	FileRead( hFile, gubVehicleMovementGroups, sizeof( INT8 ) * 5, &uiNumBytesRead );
//	if( uiNumBytesRead != sizeof( INT8 ) * 5 )
//	{
//		return(FALSE);
//	}
	for (int cnt=0; cnt<5; ++cnt) {
		FileRead( hFile, &gubVehicleMovementGroups[cnt], sizeof( INT8 ), &uiNumBytesRead );
		if( uiNumBytesRead != sizeof( INT8 ) ) {
			return(FALSE);
		}
	}

	for( int cnt = 5; cnt <	MAX_VEHICLES; cnt++ )
	{
		// create mvt groups
		gubVehicleMovementGroups[ cnt ] = CreateNewVehicleGroupDepartingFromSector( 1, 1, cnt );

		// Set persistent....
		pGroup = GetGroup( gubVehicleMovementGroups[ cnt ] );
		pGroup->fPersistant = TRUE;
	}

	return( TRUE );
}


BOOLEAN NewSaveVehicleMovementInfoToSavedGameFile( HWFILE hFile )
{
	UINT32	uiNumBytesWritten = 0;
	//Save all the vehicle movement id's
//	FileWrite( hFile, gubVehicleMovementGroups, sizeof( INT8 ) * MAX_VEHICLES, &uiNumBytesWritten );
//	if( uiNumBytesWritten != sizeof( INT8 ) * MAX_VEHICLES )
//	{
//		return(FALSE);
//	}
	for (int cnt=0; cnt<MAX_VEHICLES; ++cnt) {
		FileWrite( hFile, &gubVehicleMovementGroups[cnt], sizeof( INT8 ), &uiNumBytesWritten );
		if( uiNumBytesWritten != sizeof( INT8 ) ) {
			return(FALSE);
		}
	}

	return( TRUE );
}


BOOLEAN NewLoadVehicleMovementInfoFromSavedGameFile( HWFILE hFile )
{
	UINT32	uiNumBytesRead=0;
	//Load in the Squad movement id's
//	FileRead( hFile, gubVehicleMovementGroups, sizeof( INT8 ) * MAX_VEHICLES, &uiNumBytesRead );
//	if( uiNumBytesRead != sizeof( INT8 ) * MAX_VEHICLES )
//	{
//		return(FALSE);
//	}
	for (int cnt=0; cnt<MAX_VEHICLES; ++cnt) {
		FileRead( hFile, &gubVehicleMovementGroups[cnt], sizeof( INT8 ), &uiNumBytesRead );
		if( uiNumBytesRead != sizeof( INT8 ) ) {
			return(FALSE);
		}
	}

	return( TRUE );
}


BOOLEAN OKUseVehicle( UINT8 ubProfile )
{
	if ( ubProfile == PROF_HUMMER )
	{
		return( CheckFact( FACT_OK_USE_HUMMER, NO_PROFILE ) );
	}
	else if ( ubProfile == PROF_ICECREAM )
	{
		return( CheckFact( FACT_OK_USE_ICECREAM, NO_PROFILE ) );
	}
	else if ( ubProfile == PROF_HELICOPTER )
	{
		// don't allow mercs to get inside vehicle if it's grounded (enemy controlled, Skyrider owed money, etc.)
		return( CanHelicopterFly() );
	}
	else
	{
		return( TRUE );
	}
}



void TeleportVehicleToItsClosestSector( INT32 iVehicleId, UINT8 ubGroupID )
{
	GROUP *pGroup = NULL;
	UINT32 uiTimeToNextSector;
	UINT32 uiTimeToLastSector;
	INT16 sPrevX, sPrevY, sNextX, sNextY;


	pGroup = GetGroup( ubGroupID );
	Assert( pGroup );

	Assert( pGroup->uiTraverseTime != -1 );
	Assert( ( pGroup->uiTraverseTime > 0 ) && ( pGroup->uiTraverseTime != 0xffffffff ) );

	Assert( pGroup->uiArrivalTime >= GetWorldTotalMin() );
	uiTimeToNextSector = pGroup->uiArrivalTime - GetWorldTotalMin();

	Assert( pGroup->uiTraverseTime >= uiTimeToNextSector );
	uiTimeToLastSector = pGroup->uiTraverseTime - uiTimeToNextSector;

	if ( uiTimeToNextSector >= uiTimeToLastSector )
	{
		// go to the last sector
		sPrevX = pGroup->ubNextX;
		sPrevY = pGroup->ubNextY;

		sNextX = pGroup->ubSectorX;
		sNextY = pGroup->ubSectorY;
	}
	else
	{
		// go to the next sector
		sPrevX = pGroup->ubSectorX;
		sPrevY = pGroup->ubSectorY;

		sNextX = pGroup->ubNextX;
		sNextY = pGroup->ubNextY;
	}

	// make it arrive immediately, not eventually (it's driverless)
	SetGroupArrivalTime( pGroup, GetWorldTotalMin() );

	// change where it is and where it's going, then make it arrive there.	Don't check for battle
	PlaceGroupInSector( ubGroupID, sPrevX, sPrevY, sNextX, sNextY, 0, FALSE );
}


void AddVehicleFuelToSave( )
{
	INT32		 iCounter;
	TacticalActor	*pVehicleSoldier = NULL;

	for( iCounter = 0; iCounter < ubNumberOfVehicles ; iCounter++ )
	{
		// might have an empty slot
		if( pVehicleList[ iCounter ].fValid )
	{
	 // get the vehicle soldiertype
	 pVehicleSoldier = GetSoldierStructureForVehicle( iCounter );

	 if( pVehicleSoldier )
		{
		// Init fuel!
		pVehicleSoldier->vitals().breathReduction() = 10000;
		pVehicleSoldier->vitals().breath()	= 100;
		}
	}
	}
}


BOOLEAN CanSoldierDriveVehicle( TacticalActor *pSoldier, INT32 iVehicleId, BOOLEAN fIgnoreAsleep )
{
	Assert( pSoldier );

	if ( pSoldier->assignment().current() != VEHICLE )
	{
		// not in a vehicle!
		return( FALSE );
	}

	if ( pSoldier->deployment().vehicleId() != iVehicleId )
	{
		// not in THIS vehicle!
		return( FALSE );
	}

	if ( iVehicleId == iHelicopterVehicleId )
	{
		// only Skyrider can pilot the helicopter
		return( FALSE );
	}

	if( !fIgnoreAsleep && ( pSoldier->assignment().isAsleep() == TRUE ) )
	{
		// asleep!
		return( FALSE );
	}

	if( ( pSoldier->status().flags() & SOLDIER_VEHICLE ) || AM_A_ROBOT( pSoldier ) || AM_AN_EPC( pSoldier ) )
	{
		// vehicles, robot, and EPCs can't drive!
		return (FALSE);
	}

	// too wounded to drive
	if( pSoldier->vitals().health() < OKLIFE )
	{
		return (FALSE);
	}

	// too tired to drive
	if( pSoldier->vitals().maximumBreath() <= BREATHMAX_ABSOLUTE_MINIMUM )
	{
		return (FALSE);
	}

	// anv: only driver on driver's seat can drive
	INT8 bSeatIndex = GetSeatIndexFromSoldier( pSoldier );
	if( bSeatIndex == (-1) || gNewVehicle[ pVehicleList[ iVehicleId ].ubVehicleType ].VehicleSeats[bSeatIndex].fDriver == FALSE )
	{
		return (FALSE);
	}

	// yup, he could drive this vehicle
	return( TRUE );
}


BOOLEAN SoldierMustDriveVehicle( TacticalActor *pSoldier, INT32 iVehicleId, BOOLEAN fTryingToTravel )
{
	Assert( pSoldier );

	// error check
	if( ( iVehicleId >= ubNumberOfVehicles ) || ( iVehicleId < 0 ) )
	{
		return ( FALSE );
	}

	// if vehicle is not going anywhere, then nobody has to be driving it!
	// need the path length check in case we're doing a test while actually in a sector even though we're moving!
	if ( !fTryingToTravel && ( !pVehicleList[ iVehicleId ].fBetweenSectors ) && ( GetLengthOfPath( pVehicleList[ iVehicleId ].pMercPath ) == 0 ) )
	{
		return( FALSE );
	}

	// if he CAN drive it (don't care if he is currently asleep)
	if ( CanSoldierDriveVehicle( pSoldier, iVehicleId, TRUE ) )
	{
		// and he's the ONLY one aboard who can do so
		if ( OnlythisCanDriveVehicle( pSoldier, iVehicleId ) )
		{
			return( TRUE );
		}
		// (if there are multiple possible drivers, than the assumption is that this guy ISN'T driving, so he CAN sleep)
	}

	return( FALSE );
}



BOOLEAN OnlythisCanDriveVehicle( TacticalActor *pthis, INT32 iVehicleId )
{
	TacticalActor *pSoldier = NULL;

	for( SoldierID id = gTacticalStatus.Team[ OUR_TEAM ].bFirstID; id <= gTacticalStatus.Team[ OUR_TEAM ].bLastID; ++id )
	{
		// get the current soldier
		pSoldier = GetJa2SoldierRepository().resolve(id.i);

		// skip checking THIS soldier, we wanna know about everyone else
		if ( pSoldier == pthis )
		{
			continue;
		}

		if( pSoldier->roster().active() )
		{
			// don't count mercs who are asleep here
			if ( CanSoldierDriveVehicle( pSoldier, iVehicleId, FALSE ) )
			{
				// this guy can drive it, too
				return( FALSE );
			}
		}
	}

	// you're da man!
	return( TRUE );
}



BOOLEAN IsSoldierInThisVehicleSquad( TacticalActor *pSoldier, INT8 bSquadNumber )
{
	INT32 iVehicleId;
	TacticalActor *pVehicleSoldier;


	Assert( pSoldier );
	Assert( ( bSquadNumber >= 0 ) && ( bSquadNumber < NUMBER_OF_SQUADS ) );

	// not in a vehicle?
	if( pSoldier->assignment().current() != VEHICLE )
	{
		return( FALSE );
	}

	// get vehicle ID
	iVehicleId = pSoldier->deployment().vehicleId();

	// if in helicopter
	if ( iVehicleId == iHelicopterVehicleId )
	{
		// they don't get a squad #
		return( FALSE );
	}

	pVehicleSoldier = GetSoldierStructureForVehicle( iVehicleId );
	Assert( pVehicleSoldier );

	// check squad vehicle is on
	if ( pVehicleSoldier->assignment().current() != bSquadNumber )
	{
		return( FALSE );
	}


	// yes, he's in a vehicle assigned to this squad
	return( TRUE );
}


INT8 GetSeatIndexFromSoldier( TacticalActor *pSoldier )
{
	INT32 iVehicleId;
	TacticalActor *pVehicleSoldier;
	const TacticalEntityId passengerActor =
		pSoldier ? GetJa2TacticalEntityId( *pSoldier ) :
			TacticalEntityId{};

	if( !passengerActor.valid() )
	{
		return( -1 );
	}

	iVehicleId = pSoldier->deployment().vehicleId();

	if( iVehicleId == (-1) )
	{
		return( -1 );
	}

	pVehicleSoldier = GetSoldierStructureForVehicle( iVehicleId );

	if( pVehicleSoldier == NULL )
	{
		return( -1 );
	}

	const std::int32_t seat = FindJa2VehiclePassengerSeat(
		static_cast<std::size_t>( iVehicleId ),
		passengerActor );
	return seat >= 0
		? static_cast<INT8>( seat )
		: static_cast<INT8>( -1 );
}

TacticalActor*	PickRandomPassengerFromVehicle( TacticalActor *pSoldier )
{
// WDS - make number of mercenaries, etc. be configurable
	std::vector<UINT8>	ubMercsInSector (CODE_MAXIMUM_NUMBER_OF_PLAYER_SLOTS, 0);
//	UINT8	ubMercsInSector[ CODE_MAXIMUM_NUMBER_OF_PLAYER_SLOTS ] = { 0 };
	UINT8	ubNumMercs = 0;
	UINT8	ubChosenMerc;
	INT32 iCounter, iId;

	// If not a vehicle, ignore!
	if ( !( pSoldier->status().flags() & SOLDIER_VEHICLE ) )
	{
		return( NULL );
	}

	iId = pSoldier->vehicleState().tacticalVehicleId();

	// Loop through passengers and update each guy's position
	for( iCounter = 0; iCounter < gNewVehicle[ pVehicleList[ iId ].ubVehicleType ].iNewSeatingCapacities; iCounter++ )
	{
		if( ResolveVehiclePassenger( iId, iCounter ) != NULL )
		{
			ubMercsInSector[ ubNumMercs ] = (UINT8)iCounter;
			ubNumMercs++;
		}
	}

	if ( ubNumMercs > 0 )
	{
		ubChosenMerc = (UINT8)Random( ubNumMercs );

		// If we are air raid, AND red exists somewhere...
		return ResolveVehiclePassenger(
			iId, ubMercsInSector[ ubChosenMerc ] );
	}

	return( NULL );
}

BOOLEAN DoesVehicleHaveAnyPassengers( INT32 iVehicleID )
{
	if( !GetNumberInVehicle( iVehicleID ) )
	{
		return FALSE;
	}
	return TRUE;
}

BOOLEAN DoesVehicleGroupHaveAnyPassengers( GROUP *pGroup )
{
	INT32 iVehicleID;

	iVehicleID = GivenMvtGroupIdFindVehicleId( pGroup->ubGroupID );
	if( iVehicleID == -1 )
	{
		#ifdef JA2BETAVERSION
			AssertMsg( iVehicleID != -1, "DoesVehicleGroupHaveAnyPassengers() for vehicle group.	Invalid iVehicleID." );
		#endif
		return FALSE;
	}

	return DoesVehicleHaveAnyPassengers( iVehicleID );
}

BOOLEAN	IsHelicopterInSector(INT16 sX, INT16 sY)
{
	// no helicopter yet, or none any more
	if ( !VehicleIdIsValid( iHelicopterVehicleId ) )
	{
		return FALSE;
	}

	if ( pVehicleList[ iHelicopterVehicleId ].sSectorX == sX && pVehicleList[ iHelicopterVehicleId ].sSectorY == sY )
	{
		return TRUE;
	}

	return FALSE;
}
