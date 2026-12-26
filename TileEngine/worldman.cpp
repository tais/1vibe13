	#include "TacticalActor.h"
	#include "TacticalActorStateFlags.h"
	#include "worlddef.h"
	#include "worldman.h"
	#include "WCheck.h"
	#include "DEBUG.H"
	#include "lighting.h"
	#include "renderworld.h"
	#include "ai.h"
	#include "Animation Control.h"
	#include "message.h"
	#include "Tile Cache.h"
	#include "SaveLoadMap.h"
	#include "random.h"
	// sevenfm
	#include "PATHAI.H"
#include "SoldierRepository.h"

extern BOOLEAN	gfBasement;

UINT32 guiLNCount[9];
static CHAR16 gzLevelString[9][15] =
{
	L"",
	L"Land		%d",
	L"Object	%d",
	L"Struct	%d",
	L"Shadow	%d",
	L"Merc		%d",
	L"Roof		%d",
	L"Onroof	%d",
	L"Topmost	%d",
};

// World management routines ( specific Double Linked list functions
void SetIndexLevelNodeFlags( LEVELNODE *pStartNode, UINT32 uiFlags, UINT16 usIndex );
void RemoveIndexLevelNodeFlags( LEVELNODE *pStartNode, UINT32 uiFlags, UINT16 usIndex );

void SetWorldFlagsFromNewNode( INT32 sGridNo, UINT16 usIndex );
void RemoveWorldFlagsFromNewNode( INT32 sGridNo, UINT16 usIndex );

BOOLEAN RemoveLandEx( INT32 iMapIndex, UINT16 usIndex );

UINT32 guiLevelNodes = 0;

// LEVELNODE free-list pool (perf v3 #10, first slice). CreateLevelNode used to
// MemAlloc+memset a node on every call (~tens of thousands per sector). Nodes are
// freed mid-game (sector churn, structure removal, UI elems), so this is a free-list,
// NOT a bump arena: pop on create, push on free. Parked nodes re-use their own pNext
// field for the chain; the LEVELNODE layout is unchanged and every issued node is
// fully memset by CreateLevelNode before use.
static LEVELNODE *	gpLevelNodeFreeList = NULL;
UINT32				guiLevelNodePoolHits = 0;	// served from the free-list
UINT32				guiLevelNodePoolMisses = 0;	// fell back to MemAlloc

// LEVEL NODE MANIPLULATION FUNCTIONS
BOOLEAN	CreateLevelNode( LEVELNODE **ppNode )
{
	if ( gpLevelNodeFreeList != NULL )
	{
		// Recycle a parked node from the pool
		*ppNode = gpLevelNodeFreeList;
		gpLevelNodeFreeList = gpLevelNodeFreeList->pNext;
		guiLevelNodePoolHits++;
	}
	else
	{
		*ppNode = (LEVELNODE *)MemAlloc( sizeof( LEVELNODE ) );
		CHECKF( *ppNode != NULL );
		guiLevelNodePoolMisses++;
	}

	// Clear all values
	memset( *ppNode, 0, sizeof( LEVELNODE ) );

	// Set default values
	(*ppNode)->ubShadeLevel = LightGetAmbient();
	(*ppNode)->ubNaturalShadeLevel = LightGetAmbient();
	(*ppNode)->pSoldier			= NULL;
	(*ppNode)->pNext				= NULL;
	(*ppNode)->sRelativeX		= 0;
	(*ppNode)->sRelativeY		= 0;

	guiLevelNodes++;

	return( TRUE );
}

// Return a node to the free-list pool instead of MemFree()ing it. Its storage is
// retained and re-issued by the next CreateLevelNode(); the caller still decrements
// guiLevelNodes (the in-use count) exactly as it did around the old MemFree(). NULL
// is tolerated to mirror MemFree().
static void FreeLevelNode( LEVELNODE *pNode )
{
	if ( pNode == NULL )
		return;

	pNode->pNext = gpLevelNodeFreeList;
	gpLevelNodeFreeList = pNode;
}

void CountLevelNodes( void )
{
	INT32 uiLoop, uiLoop2;
	LEVELNODE * pLN;
	MAP_ELEMENT * pME;

	for (uiLoop2 = 0; uiLoop2 < 9; uiLoop2++)
	{
		guiLNCount[uiLoop2] = 0;
	}

	for (uiLoop = 0; uiLoop < WORLD_MAX; uiLoop++)
	{
		pME = &(GetMapElement( uiLoop ));
		// start at 1 to skip land head ptr; 0 stores total
		for (uiLoop2 = 1; uiLoop2 < 9; uiLoop2++)
		{
			pLN = pME->pLevelNodes[uiLoop2];
			while( pLN != NULL )
			{
				guiLNCount[uiLoop2]++;
				guiLNCount[0]++;
				pLN = pLN->pNext;
			}
		}
	}
}

#define LINE_HEIGHT 20
void DebugLevelNodePage( void )
{
	UINT32 uiLoop;

	SetFont( LARGEFONT1 );
	gprintf( 0, 0, L"DEBUG LEVELNODES PAGE 1 OF 1" );

	for (uiLoop = 1; uiLoop < 9; uiLoop++)
	{
		gprintf( 0, LINE_HEIGHT * (uiLoop + 1), gzLevelString[uiLoop], guiLNCount[uiLoop] );
	}
	gprintf( 0, LINE_HEIGHT * 12, L"%d land nodes in excess of world max", guiLNCount[1] - WORLD_MAX);
	gprintf( 0, LINE_HEIGHT * 13, L"Total # levelnodes %d, %d bytes each", guiLNCount[0], sizeof( LEVELNODE ) );
	gprintf( 0, LINE_HEIGHT * 14, L"Total memory for levelnodes %d", guiLNCount[0] * sizeof( LEVELNODE ) );
}

BOOLEAN TypeExistsInLevel( LEVELNODE *pStartNode, UINT32 fType, UINT16 *pusIndex )
{
	UINT32				fTileType;

	// Look through all objects and Search for type
	while( pStartNode != NULL )
	{

		if ( pStartNode->usIndex != NO_TILE && pStartNode->usIndex < giNumberOfTiles )
		{
			GetTileType( pStartNode->usIndex, &fTileType );

			if ( fTileType == fType )
			{
				*pusIndex = pStartNode->usIndex;
				return( TRUE );
			}

		}

		pStartNode = pStartNode->pNext;
	}

	// Could not find it, return FALSE
	return( FALSE );
}


// SHADE LEVEL MANIPULATION FOR NODES
void SetLevelShadeLevel( LEVELNODE *pStartNode, UINT8 ubShadeLevel )
{
	// Look through all objects and Search for type
	while( pStartNode != NULL )
	{
		pStartNode->ubShadeLevel = ubShadeLevel;

		// Advance to next
		pStartNode = pStartNode->pNext;

	}

}

void AdjustLevelShadeLevel( LEVELNODE *pStartNode, INT8 bShadeDiff )
{
	// Look through all objects and Search for type
	while( pStartNode != NULL )
	{
		pStartNode->ubShadeLevel += bShadeDiff;

		if ( pStartNode->ubShadeLevel > MAX_SHADE_LEVEL )
		{
			pStartNode->ubShadeLevel = MAX_SHADE_LEVEL;
		}

		if ( pStartNode->ubShadeLevel < MIN_SHADE_LEVEL )
		{
			pStartNode->ubShadeLevel = MIN_SHADE_LEVEL;
		}

		// Advance to next
		pStartNode = pStartNode->pNext;

	}
}

void SetIndexLevelNodeFlags( LEVELNODE *pStartNode, UINT32 uiFlags, UINT16 usIndex )
{
	// Look through all objects and Search for type
	while( pStartNode != NULL )
	{
		if ( pStartNode->usIndex == usIndex )
		{
			pStartNode->uiFlags |= uiFlags;
			break;
		}

		// Advance to next
		pStartNode = pStartNode->pNext;

	}

}


void RemoveIndexLevelNodeFlags( LEVELNODE *pStartNode, UINT32 uiFlags, UINT16 usIndex )
{
	// Look through all objects and Search for type
	while( pStartNode != NULL )
	{
		if ( pStartNode->usIndex == usIndex )
		{
			pStartNode->uiFlags &= (~uiFlags);
			break;
		}

		// Advance to next
		pStartNode = pStartNode->pNext;

	}

}




// First for object layer
// #################################################################

LEVELNODE *AddObjectToTail( INT32 iMapIndex, UINT16 usIndex )
{
	LEVELNODE			*pObject				= NULL;
	LEVELNODE			*pNextObject		= NULL;

	pObject = GetMapElement( iMapIndex ).pObjectHead;

	// If we're at the head, set here
	if ( pObject == NULL )
	{
		CHECKF( CreateLevelNode( &pNextObject ) != FALSE );
		pNextObject->usIndex = usIndex;

		GetMapElement( iMapIndex ).pObjectHead = pNextObject;
	}
	else
	{
		while( pObject != NULL )
		{

			if ( pObject->pNext == NULL )
			{
				CHECKF( CreateLevelNode( &pNextObject ) != FALSE );
				pObject->pNext = pNextObject;

				pNextObject->pNext = NULL;
				pNextObject->usIndex = usIndex;

				break;
			}

			pObject = pObject->pNext;

		}

	}

	//CheckForAndAddTileCacheStructInfo( pNextObject, (INT16)iMapIndex, usIndex );

	ResetSpecificLayerOptimizing( TILES_DYNAMIC_OBJECTS );
	return( pNextObject );

}


BOOLEAN AddObjectToHead( INT32 iMapIndex, UINT16 usIndex )
{
	LEVELNODE							*pObject					= NULL;
	LEVELNODE							*pNextObject		= NULL;

	pObject = GetMapElement( iMapIndex ).pObjectHead;

	CHECKF( CreateLevelNode( &pNextObject ) != FALSE );

	pNextObject->pNext = pObject;
	pNextObject->usIndex = usIndex;

	// Set head
	GetMapElement( iMapIndex ).pObjectHead = pNextObject;

	//CheckForAndAddTileCacheStructInfo( pNextObject, (INT16)iMapIndex, usIndex );

	// If it's NOT the first head
	ResetSpecificLayerOptimizing( TILES_DYNAMIC_OBJECTS );

	//Add the object to the map temp file, if we have to
	AddObjectToMapTempFile( iMapIndex, usIndex );

	return( TRUE );

}


BOOLEAN RemoveObject( INT32 iMapIndex, UINT16 usIndex )
{
	LEVELNODE	*pObject		= NULL;
	LEVELNODE	*pOldObject = NULL;

	pObject = GetMapElement( iMapIndex ).pObjectHead;

	// Look through all objects and remove index if found

	while( pObject != NULL )
	{
		if ( pObject->usIndex == usIndex )
		{
			// OK, set links
			// Check for head or tail
			if ( pOldObject == NULL )
			{
				// It's the head
				GetMapElement( iMapIndex ).pObjectHead = pObject->pNext;
			}
			else
			{
				pOldObject->pNext = pObject->pNext;
			}

			CheckForAndDeleteTileCacheStructInfo( pObject, usIndex );

			// Delete memory assosiated with item
			FreeLevelNode( pObject );
			guiLevelNodes--;

			//Add the index to the maps temp file so we can remove it after reloading the map
			AddRemoveObjectToMapTempFile( iMapIndex, usIndex );

			return( TRUE );
		}

		pOldObject = pObject;
		pObject = pObject->pNext;

	}

	// Could not find it, return FALSE

	return( FALSE );

}


BOOLEAN RemoveObjectFromLevelNode( INT32 iMapIndex, LEVELNODE *pNode )
{
	if ( pNode == NULL )
		return( FALSE );

	LEVELNODE *pObject = GetMapElement( iMapIndex ).pObjectHead;
	LEVELNODE *pOldObject = NULL;
	while ( pObject != NULL )
	{
		if ( pObject == pNode )
		{
			if ( pOldObject == NULL )
				GetMapElement( iMapIndex ).pObjectHead = pObject->pNext;
			else
				pOldObject->pNext = pObject->pNext;

			const UINT16 usIndex = pObject->usIndex;
			CheckForAndDeleteTileCacheStructInfo( pObject, usIndex );
			FreeLevelNode( pObject );
			guiLevelNodes--;
			AddRemoveObjectToMapTempFile( iMapIndex, usIndex );
			return( TRUE );
		}

		pOldObject = pObject;
		pObject = pObject->pNext;
	}

	return( FALSE );
}


BOOLEAN TypeRangeExistsInObjectLayer( INT32 iMapIndex, UINT32 fStartType, UINT32 fEndType, UINT16 *pusObjectIndex )
{
	LEVELNODE	*pObject		= NULL;
	LEVELNODE	*pOldObject		= NULL;
	UINT32			fTileType;

	pObject = GetMapElement( iMapIndex ).pObjectHead;

	// Look through all objects and Search for type

	while( pObject != NULL )
	{
		// Advance to next
		pOldObject = pObject;
		pObject = pObject->pNext;

		if ( pOldObject->usIndex != NO_TILE && pOldObject->usIndex < giNumberOfTiles )
		{
			GetTileType( pOldObject->usIndex, &fTileType );

			if ( fTileType >= fStartType && fTileType <= fEndType )
			{
				*pusObjectIndex = pOldObject->usIndex;
				return( TRUE );
			}

		}

	}

	// Could not find it, return FALSE

	return( FALSE );

}


BOOLEAN TypeExistsInObjectLayer( INT32 iMapIndex, UINT32 fType, UINT16 *pusObjectIndex )
{
	LEVELNODE			*pObject		= NULL;

	pObject = GetMapElement( iMapIndex ).pObjectHead;

	return( TypeExistsInLevel( pObject, fType, pusObjectIndex ) );
}


void SetAllObjectShadeLevels( INT32 iMapIndex, UINT8 ubShadeLevel )
{
	LEVELNODE	*pObject		= NULL;

	pObject = GetMapElement( iMapIndex ).pObjectHead;

	SetLevelShadeLevel( pObject, ubShadeLevel );

}


void AdjustAllObjectShadeLevels( INT32 iMapIndex, INT8 bShadeDiff )
{
	LEVELNODE	*pObject		= NULL;

	pObject = GetMapElement( iMapIndex ).pObjectHead;

	AdjustLevelShadeLevel( pObject, bShadeDiff );

}




BOOLEAN RemoveAllObjectsOfTypeRange( INT32 iMapIndex, UINT32 fStartType, UINT32 fEndType )
{

	LEVELNODE	*pObject		= NULL;
	LEVELNODE	*pOldObject		= NULL;
	UINT32				fTileType;
	BOOLEAN fRetVal = FALSE;

	if( iMapIndex < 0 )
		return fRetVal;

	pObject = GetMapElement( iMapIndex ).pObjectHead;

	// Look through all objects and Search for type

	while( pObject != NULL )
	{
		// Advance to next
		pOldObject = pObject;
		pObject = pObject->pNext;

		if ( pOldObject->usIndex != NO_TILE && pOldObject->usIndex < giNumberOfTiles )
		{

			GetTileType( pOldObject->usIndex, &fTileType );

			if ( fTileType >= fStartType && fTileType <= fEndType )
			{
				// Remove Item
				RemoveObject( iMapIndex, pOldObject->usIndex );
				fRetVal = TRUE;
			}

		}

	}
	return fRetVal;
}

// #######################################################
// Land Peice Layer
// #######################################################

LEVELNODE *AddLandToTail( INT32 iMapIndex, UINT16 usIndex )
{
	LEVELNODE	*pLand		= NULL;
	LEVELNODE	*pNextLand		= NULL;

	pLand = GetMapElement( iMapIndex ).pLandHead;

	// If we're at the head, set here
	if ( pLand == NULL )
	{
		CHECKF( CreateLevelNode( &pNextLand ) != FALSE );
		pNextLand->usIndex = usIndex;

		GetMapElement( iMapIndex ).pLandHead = pNextLand;

	}
	else
	{
		while( pLand != NULL )
		{

			if ( pLand->pNext == NULL )
			{
				CHECKF( CreateLevelNode( &pNextLand ) != FALSE );
				pLand->pNext = pNextLand;

				pNextLand->pNext			= NULL;
				pNextLand->pPrevNode		= pLand;
				pNextLand->usIndex			= usIndex;

				break;
			}

			pLand = pLand->pNext;

		}

	}

	ResetSpecificLayerOptimizing( TILES_DYNAMIC_LAND );
	return( pNextLand );

}


BOOLEAN AddLandToHead( INT32 iMapIndex, UINT16 usIndex )
{
	LEVELNODE	*pLand		= NULL;
	LEVELNODE	*pNextLand		= NULL;

	pLand = GetMapElement( iMapIndex ).pLandHead;

	// Allocate head
	CHECKF( CreateLevelNode( &pNextLand ) != FALSE );

	pNextLand->pNext			= pLand;
	pNextLand->pPrevNode		= NULL;
	pNextLand->usIndex			= usIndex;
	pNextLand->ubShadeLevel		= LightGetAmbient();

	if ( usIndex < giNumberOfTiles )
	{
		// Check for full tile
		if ( gTileDatabase[ usIndex ].ubFullTile )
		{
			GetMapElement( iMapIndex ).pLandStart = pNextLand;
		}
	}

	// Set head
	GetMapElement( iMapIndex ).pLandHead = pNextLand;

	// If it's NOT the first head
	if ( pLand != NULL )
	{
		pLand->pPrevNode = pNextLand;
	}

	ResetSpecificLayerOptimizing( TILES_DYNAMIC_LAND );
	return( TRUE );

}


BOOLEAN RemoveLand( INT32 iMapIndex, UINT16 usIndex )
{

	RemoveLandEx( iMapIndex, usIndex );

	AdjustForFullTile( iMapIndex );

	return( FALSE );

}


BOOLEAN RemoveLandEx( INT32 iMapIndex, UINT16 usIndex )
{
	LEVELNODE	*pLand		= NULL;

	pLand = GetMapElement( iMapIndex ).pLandHead;

	// Look through all Lands and remove index if found

	while( pLand != NULL )
	{
		if ( pLand->usIndex == usIndex )
		{
			// OK, set links
			// Check for head or tail
			if ( pLand->pPrevNode == NULL )
			{
				// It's the head
				GetMapElement( iMapIndex ).pLandHead = pLand->pNext;
			}
			else
			{
				pLand->pPrevNode->pNext = pLand->pNext;
			}

			// Check for tail
			if ( pLand->pNext == NULL )
			{
			}
			else
			{
				pLand->pNext->pPrevNode = pLand->pPrevNode;
			}

			// Delete memory assosiated with item
			FreeLevelNode( pLand );
			guiLevelNodes--;

			break;

		}
		pLand = pLand->pNext;

	}

	// Could not find it, return FALSE

	return( FALSE );

}


BOOLEAN AdjustForFullTile( INT32 iMapIndex )
{
	LEVELNODE			*pLand		 = NULL;
	LEVELNODE			*pOldLand	 = NULL;
//	UINT32 iType;
//	UINT16 iNewIndex;

	pLand = GetMapElement( iMapIndex ).pLandHead;

	// Look through all Lands and remove index if found

	while( pLand != NULL )
	{
		if ( pLand->usIndex < giNumberOfTiles )
		{
			// If this is a full tile, set new full tile
			// Check for full tile
			if ( gTileDatabase[ pLand->usIndex ].ubFullTile )
			{
				GetMapElement( iMapIndex ).pLandStart = pLand;
				return( TRUE );
			}
		}
		pOldLand = pLand;
		pLand = pLand->pNext;

	}

	// Could not find a full tile
	// Set to tail, and convert it to a full tile!
	// Add a land peice to tail from basic land
	{
		UINT16				NewIndex;
		LEVELNODE			*pNewNode;

		NewIndex = (UINT16)(Random( 10 ) );

		// Adjust for type
		NewIndex += gTileTypeStartIndex[ gCurrentBackground ];

		pNewNode = AddLandToTail( iMapIndex, NewIndex );

		GetMapElement( iMapIndex ).pLandStart = pNewNode;

	}

	return( FALSE );

}


BOOLEAN ReplaceLandIndex( INT32 iMapIndex, UINT16 usOldIndex, UINT16 usNewIndex )
{
	LEVELNODE	*pLand				= NULL;

	pLand = GetMapElement( iMapIndex ).pLandHead;

	// Look through all Lands and remove index if found

	while( pLand != NULL )
	{

		if ( pLand->usIndex == usOldIndex )
		{
			// OK, set new index value
			pLand->usIndex = usNewIndex;

			AdjustForFullTile( iMapIndex );

			return( TRUE );
		}

		// Advance
		pLand = pLand->pNext;

	}

	// Could not find it, return FALSE

	return( FALSE );

}


BOOLEAN TypeExistsInLandLayer( INT32 iMapIndex, UINT32 fType, UINT16 *pusLandIndex )
{
	LEVELNODE	*pLand		= NULL;

	pLand = GetMapElement( iMapIndex ).pLandHead;

	return( TypeExistsInLevel( pLand, fType, pusLandIndex ) );

}


BOOLEAN TypeRangeExistsInLandLayer( INT32 iMapIndex, UINT32 fStartType, UINT32 fEndType, UINT16 *pusLandIndex )
{
	LEVELNODE	*pLand		= NULL;
	LEVELNODE	*pOldLand		= NULL;
	UINT32			fTileType;

	pLand = GetMapElement( iMapIndex ).pLandHead;

	// Look through all objects and Search for type

	while( pLand != NULL )
	{

		if ( pLand->usIndex != NO_TILE )
		{
			GetTileType( pLand->usIndex, &fTileType );

			// Advance to next
			pOldLand = pLand;
			pLand = pLand->pNext;

			if ( fTileType >= fStartType && fTileType <= fEndType )
			{
				*pusLandIndex = pOldLand->usIndex;
				return( TRUE );
			}

		}

	}

	// Could not find it, return FALSE

	return( FALSE );

}


BOOLEAN TypeRangeExistsInLandHead( INT32 iMapIndex, UINT32 fStartType, UINT32 fEndType, UINT16 *pusLandIndex )
{
	LEVELNODE	*pLand		= NULL;
	LEVELNODE	*pOldLand		= NULL;
	UINT32			fTileType;

	pLand = GetMapElement( iMapIndex ).pLandHead;

	// Look through all objects and Search for type

	if ( pLand->usIndex != NO_TILE )
	{
		GetTileType( pLand->usIndex, &fTileType );

		// Advance to next
		pOldLand = pLand;
		pLand = pLand->pNext;

		if ( fTileType >= fStartType && fTileType <= fEndType )
		{
			*pusLandIndex = pOldLand->usIndex;
			return( TRUE );
		}

	}

	// Could not find it, return FALSE

	return( FALSE );

}

BOOLEAN TypeRangeExistsInStructLayer( INT32 iMapIndex, UINT32 fStartType, UINT32 fEndType, UINT16 *pusStructIndex )
{
	LEVELNODE	*pStruct		= NULL;
	LEVELNODE	*pOldStruct	= NULL;
	UINT32		fTileType;

	pStruct = GetMapElement( iMapIndex ).pStructHead;

	// Look through all objects and Search for type

	while( pStruct != NULL )
	{
		if ( pStruct->usIndex != NO_TILE )
		{
			GetTileType( pStruct->usIndex, &fTileType );

			// Advance to next
			pOldStruct = pStruct;
			pStruct = pStruct->pNext;

			if ( fTileType >= fStartType && fTileType <= fEndType )
			{
				*pusStructIndex = pOldStruct->usIndex;
				return( TRUE );
			}
		}
	}

	// Could not find it, return FALSE

	return( FALSE );

}


BOOLEAN RemoveAllLandsOfTypeRange( INT32 iMapIndex, UINT32 fStartType, UINT32 fEndType )
{
	LEVELNODE	*pLand		= NULL;
	LEVELNODE	*pOldLand		= NULL;
	UINT32			fTileType;
	BOOLEAN fRetVal = FALSE;

	pLand = GetMapElement( iMapIndex ).pLandHead;

	// Look through all objects and Search for type

	while( pLand != NULL )
	{

		if ( pLand->usIndex != NO_TILE )
		{
			GetTileType( pLand->usIndex, &fTileType );

			// Advance to next
			pOldLand = pLand;
			pLand = pLand->pNext;

			if ( fTileType >= fStartType && fTileType <= fEndType )
			{
				// Remove Item
				RemoveLand( iMapIndex, pOldLand->usIndex );
				fRetVal = TRUE;
			}

		}

	}
	return fRetVal;
}



void SetAllLandShadeLevels( INT32 iMapIndex, UINT8 ubShadeLevel )
{
	LEVELNODE	*pLand		= NULL;

	pLand = GetMapElement( iMapIndex ).pLandHead;

	SetLevelShadeLevel( pLand, ubShadeLevel );

}


void AdjustAllLandShadeLevels( INT32 iMapIndex, INT8 bShadeDiff )
{
	LEVELNODE	*pLand		= NULL;

	pLand = GetMapElement( iMapIndex ).pLandHead;

	// Look through all objects and Search for type
	AdjustLevelShadeLevel( pLand, bShadeDiff );

}


BOOLEAN DeleteAllLandLayers( INT32 iMapIndex )
{
	LEVELNODE	*pLand		= NULL;
	LEVELNODE	*pOldLand		= NULL;

	pLand = GetMapElement( iMapIndex ).pLandHead;

	// Look through all objects and Search for type

	while( pLand != NULL )
	{

		// Advance to next
		pOldLand = pLand;
		pLand = pLand->pNext;

		// Remove Item
		RemoveLandEx( iMapIndex, pOldLand->usIndex );

	}

	// Set world data values
	GetMapElement( iMapIndex ).pLandHead = NULL;
	GetMapElement( iMapIndex ).pLandStart = NULL;

	return( TRUE );
}

BOOLEAN InsertLandIndexAtLevel( INT32 iMapIndex, UINT16 usIndex, UINT8 ubLevel )
{
	LEVELNODE			*pLand		= NULL;
	LEVELNODE			*pNextLand		= NULL;
	UINT8					level = 0;
	BOOLEAN					CanInsert = FALSE;

	pLand = GetMapElement( iMapIndex ).pLandHead;


	// If we want to insert at head;
	if ( ubLevel == 0 )
	{
		AddLandToHead( iMapIndex, usIndex );
		return( TRUE );
	}


	// Allocate memory for new item
	CHECKF( CreateLevelNode( &pNextLand ) != FALSE );
	pNextLand->usIndex = usIndex;

	// Move to index before insertion
	while( pLand != NULL )
	{
		if ( level == (ubLevel-1) )
		{
			CanInsert = TRUE;
			break;
		}

		pLand = pLand->pNext;
		level++;

	}

	// Check if level has been macthed
	if ( !CanInsert )
	{
		return( FALSE );
	}

	// Set links, according to position!
	pNextLand->pPrevNode = pLand;
	pNextLand->pNext = pLand->pNext;
	pLand->pNext = pNextLand;

	// Check for tail
	if ( pNextLand->pNext == NULL )
	{
	}
	else
	{
		pNextLand->pNext->pPrevNode = pNextLand;
	}

	AdjustForFullTile( iMapIndex );

	ResetSpecificLayerOptimizing( TILES_DYNAMIC_LAND );
	return( TRUE );

}

BOOLEAN RemoveHigherLandLevels( INT32 iMapIndex, UINT32 fSrcType, UINT32 **puiHigherTypes, UINT8 *pubNumHigherTypes )
{
	LEVELNODE	*pLand		= NULL;
	LEVELNODE	*pOldLand		= NULL;
	UINT32			fTileType;
	UINT8					ubSrcLogHeight;

	*pubNumHigherTypes = 0;
	*puiHigherTypes = NULL;

	// Start at tail and up
	pLand = GetMapElement( iMapIndex ).pLandHead;

	//GEt tail
	while( pLand != NULL )
	{
		pOldLand = pLand;
		pLand = pLand->pNext;
	}

	pLand = pOldLand;

	// Get src height
	GetTileTypeLogicalHeight( fSrcType, &ubSrcLogHeight );

	// Look through all objects and Search for height
	while( pLand != NULL )
	{

			GetTileType( pLand->usIndex, &fTileType );

			// Advance to next
			pOldLand = pLand;
			pLand = pLand->pPrevNode;

			if ( gTileTypeLogicalHeight[ fTileType ] > ubSrcLogHeight )
			{
				// Remove Item
				SetLandIndex( iMapIndex, pOldLand->usIndex, fTileType, TRUE );

				(*pubNumHigherTypes)++;

				*puiHigherTypes = (UINT32 *) MemRealloc( *puiHigherTypes, (*pubNumHigherTypes) * sizeof( UINT32 ) );

				(*puiHigherTypes)[ (*pubNumHigherTypes)-1 ] = fTileType;

			}

	}

	// Adjust full tile sets
	AdjustForFullTile( iMapIndex );

	return( TRUE );

}


BOOLEAN SetLowerLandLevels( INT32 iMapIndex, UINT32 fSrcType, UINT16 usIndex  )
{
	LEVELNODE	*pLand		= NULL;
	LEVELNODE	*pOldLand		= NULL;
	UINT32			fTileType;
	UINT8					ubSrcLogHeight;
	UINT16			NewTile;

	pLand = GetMapElement( iMapIndex ).pLandHead;

	// Get src height
	GetTileTypeLogicalHeight( fSrcType, &ubSrcLogHeight );

	// Look through all objects and Search for height
	while( pLand != NULL )
	{

			GetTileType( pLand->usIndex, &fTileType );

			// Advance to next
			pOldLand = pLand;
			pLand = pLand->pNext;

			if ( gTileTypeLogicalHeight[ fTileType ] < ubSrcLogHeight )
			{
				// Set item
				GetTileIndexFromTypeSubIndex( fTileType, usIndex, &NewTile );

				// Set as normal
				SetLandIndex( iMapIndex, NewTile, fTileType, FALSE );

			}

	}


	// Adjust full tile sets
	AdjustForFullTile( iMapIndex );

	ResetSpecificLayerOptimizing( TILES_DYNAMIC_LAND );
	return( TRUE );

}


// Struct layer
// #################################################################

LEVELNODE *AddStructToTail( INT32 iMapIndex, UINT16 usIndex )
{
	return(AddStructToTailCommon( iMapIndex, usIndex, TRUE ));
}

static LEVELNODE *InternalAddStructToTailCommon( INT32 iMapIndex,
	UINT16 usIndex, BOOLEAN fAddStructDBInfo, BOOLEAN fStoreInMapTempFile );

LEVELNODE *AddStructToTailForStaticPresentation(
	INT32 iMapIndex, UINT16 usIndex )
{
	return InternalAddStructToTailCommon(
		iMapIndex, usIndex, TRUE, FALSE );
}

LEVELNODE *ForceStructToTail( INT32 iMapIndex, UINT16 usIndex )
{
	return(AddStructToTailCommon( iMapIndex, usIndex, FALSE ));
}

LEVELNODE *AddStructToTailCommon( INT32 iMapIndex, UINT16 usIndex, BOOLEAN fAddStructDBInfo )
{
	return InternalAddStructToTailCommon(
		iMapIndex, usIndex, fAddStructDBInfo, TRUE );
}

static LEVELNODE *InternalAddStructToTailCommon( INT32 iMapIndex,
	UINT16 usIndex, BOOLEAN fAddStructDBInfo, BOOLEAN fStoreInMapTempFile )
{
	LEVELNODE	*pStruct		= NULL;
	LEVELNODE	*pTailStruct = NULL;
	LEVELNODE	*pNextStruct = NULL;
	DB_STRUCTURE *				pDBStructure;

	pStruct = GetMapElement( iMapIndex ).pStructHead;

	// Do we have an empty list?
	if ( pStruct == NULL )
	{
		CHECKF( CreateLevelNode( &pNextStruct ) != FALSE );

		if ( fAddStructDBInfo )
		{
			if ( usIndex < giNumberOfTiles )
			{
				if (gTileDatabase[usIndex].pDBStructureRef != NULL)
				{
					if (AddStructureToWorld( iMapIndex, 0, gTileDatabase[usIndex].pDBStructureRef, pNextStruct ) == FALSE)
					{
						FreeLevelNode( pNextStruct );
						guiLevelNodes--;
						return( NULL );
					}
				}
				else
				{
	//				pNextStruct->pStructureData = NULL;
				}
			}
		}

		pNextStruct->usIndex = usIndex;

		pNextStruct->pNext = NULL;

		GetMapElement( iMapIndex ).pStructHead = pNextStruct;
	}
	else
	{
		// MOVE TO TAIL
		while ( pStruct != NULL )
		{
			pTailStruct = pStruct;
			pStruct = pStruct->pNext;
		}

		CHECKN( CreateLevelNode( &pNextStruct ) != FALSE );

		if ( fAddStructDBInfo )
		{
			if ( usIndex < giNumberOfTiles )
			{

				if (gTileDatabase[usIndex].pDBStructureRef != NULL)
				{
					if (AddStructureToWorld( iMapIndex, 0, gTileDatabase[usIndex].pDBStructureRef, pNextStruct ) == FALSE)
					{
						FreeLevelNode( pNextStruct );
						guiLevelNodes--;
						return( NULL );
					}
					else
					{
	//					pNextStruct->pStructureData = NULL;
					}
				}
			}
		}
		pNextStruct->usIndex = usIndex;

		pNextStruct->pNext = NULL;
		pTailStruct->pNext = pNextStruct;
	}

	// Check flags for tiledat and set a shadow if we have a buddy
	if ( usIndex < giNumberOfTiles )
	{
		if ( !GridNoIndoors( iMapIndex ) && gTileDatabase[ usIndex ].uiFlags & HAS_SHADOW_BUDDY && gTileDatabase[ usIndex ].sBuddyNum != -1 )
		{
			AddShadowToHead( iMapIndex, gTileDatabase[ usIndex ].sBuddyNum );
			GetMapElement( iMapIndex ).pShadowHead->uiFlags |= LEVELNODE_BUDDYSHADOW;
		}

		//Check for special flag to stop burn-through on same-tile structs...
		if ( gTileDatabase[ usIndex ].pDBStructureRef != NULL )
		{
			pDBStructure = gTileDatabase[ usIndex ].pDBStructureRef->pDBStructure;

			// Default to off....
			GetMapElement( iMapIndex ).ubExtFlags[0] &= (~MAPELEMENT_EXT_NOBURN_STRUCT);

			// If we are NOT a wall and NOT multi-tiles, set mapelement flag...
			if ( !FindStructure( iMapIndex, STRUCTURE_WALLSTUFF ) && pDBStructure->ubNumberOfTiles == 1 )
			{
				// Set flag...
				GetMapElement( iMapIndex ).ubExtFlags[0] |= MAPELEMENT_EXT_NOBURN_STRUCT;
			}
		}
	}

	// A passive presentation owns only transient renderer nodes. Ordinary
	// gameplay/editor insertions retain the established persistence behavior.
	if ( fStoreInMapTempFile )
	{
		AddStructToMapTempFile( iMapIndex, usIndex );
	}

	//CheckForAndAddTileCacheStructInfo( pNextStruct, (INT16)iMapIndex, usIndex );

	ResetSpecificLayerOptimizing( TILES_DYNAMIC_STRUCTURES );

	return( pNextStruct );
}



BOOLEAN AddStructToHead( INT32 iMapIndex, UINT16 usIndex )
{
	LEVELNODE							*pStruct		= NULL;
	LEVELNODE							*pNextStruct		= NULL;
	DB_STRUCTURE *				pDBStructure;

	pStruct = GetMapElement( iMapIndex ).pStructHead;

	CHECKF( CreateLevelNode( &pNextStruct ) != FALSE );

	if ( usIndex < giNumberOfTiles )
	{
		if (gTileDatabase[usIndex].pDBStructureRef != NULL)
		{
			if (AddStructureToWorld( iMapIndex, 0, gTileDatabase[usIndex].pDBStructureRef, pNextStruct ) == FALSE)
			{
				FreeLevelNode( pNextStruct );
				guiLevelNodes--;
				return( FALSE );
			}
		}
	}

	pNextStruct->pNext = pStruct;
	pNextStruct->usIndex = usIndex;

	// Set head
	GetMapElement( iMapIndex ).pStructHead = pNextStruct;

	SetWorldFlagsFromNewNode( iMapIndex, pNextStruct->usIndex );

	if ( usIndex < giNumberOfTiles )
	{
		// Check flags for tiledat and set a shadow if we have a buddy
		if ( !GridNoIndoors( iMapIndex ) && gTileDatabase[ usIndex ].uiFlags & HAS_SHADOW_BUDDY && gTileDatabase[ usIndex ].sBuddyNum != -1 )
		{
			AddShadowToHead( iMapIndex, gTileDatabase[ usIndex ].sBuddyNum );
			GetMapElement( iMapIndex ).pShadowHead->uiFlags |= LEVELNODE_BUDDYSHADOW;
		}

		//Check for special flag to stop burn-through on same-tile structs...
		if ( gTileDatabase[ usIndex ].pDBStructureRef != NULL )
		{
			pDBStructure = gTileDatabase[ usIndex ].pDBStructureRef->pDBStructure;

			// Default to off....
			GetMapElement( iMapIndex ).ubExtFlags[0] &= (~MAPELEMENT_EXT_NOBURN_STRUCT);

			// If we are NOT a wall and NOT multi-tiles, set mapelement flag...
			if ( !!FindStructure( iMapIndex, STRUCTURE_WALLSTUFF ) && pDBStructure->ubNumberOfTiles == 1 )
			{
				// Set flag...
				GetMapElement( iMapIndex ).ubExtFlags[0] |= MAPELEMENT_EXT_NOBURN_STRUCT;
			}
		}

	}

	//Add the structure the maps temp file
	AddStructToMapTempFile( iMapIndex, usIndex );

	//CheckForAndAddTileCacheStructInfo( pNextStruct, (INT16)iMapIndex, usIndex );

	ResetSpecificLayerOptimizing( TILES_DYNAMIC_STRUCTURES );
	return( TRUE );

}

BOOLEAN InsertStructIndex( INT32 iMapIndex, UINT16 usIndex, UINT8 ubLevel )
{
	LEVELNODE		*pStruct		= NULL;
	LEVELNODE		*pNextStruct		= NULL;
	UINT8					level = 0;
	BOOLEAN					CanInsert = FALSE;

	pStruct = GetMapElement( iMapIndex ).pStructHead;

	// If we want to insert at head;
	if ( ubLevel == 0 )
	{
		return( AddStructToHead( iMapIndex, usIndex ) );
	}


	// Allocate memory for new item
	CHECKF( CreateLevelNode( &pNextStruct ) != FALSE );

	pNextStruct->usIndex = usIndex;

	// Move to index before insertion
	while( pStruct != NULL )
	{
		if ( level == (ubLevel-1) )
		{
			CanInsert = TRUE;
			break;
		}

		pStruct = pStruct->pNext;
		level++;

	}

	// Check if level has been macthed
	if ( !CanInsert )
	{
		FreeLevelNode( pNextStruct );
		guiLevelNodes--;
		return( FALSE );
	}

	if ( usIndex < giNumberOfTiles )
	{
		if (gTileDatabase[usIndex].pDBStructureRef != NULL)
		{
			if (AddStructureToWorld( iMapIndex, 0, gTileDatabase[usIndex].pDBStructureRef, pNextStruct ) == FALSE)
			{
				FreeLevelNode( pNextStruct );
				guiLevelNodes--;
				return( FALSE );
			}
		}
	}

	// Set links, according to position!
	pNextStruct->pNext = pStruct->pNext;
	pStruct->pNext = pNextStruct;

	//CheckForAndAddTileCacheStructInfo( pNextStruct, (INT16)iMapIndex, usIndex );

	ResetSpecificLayerOptimizing( TILES_DYNAMIC_STRUCTURES );
	return( TRUE );

}

BOOLEAN RemoveStructFromTail( INT32 iMapIndex )
{
	return(RemoveStructFromTailCommon( iMapIndex, TRUE ));
}

BOOLEAN ForceRemoveStructFromTail( INT32 iMapIndex )
{
	return(RemoveStructFromTailCommon( iMapIndex, FALSE ));
}

BOOLEAN RemoveStructFromTailCommon( INT32 iMapIndex, BOOLEAN fRemoveStructDBInfo )
{
	LEVELNODE	*pStruct		= NULL;
	LEVELNODE	*pPrevStruct	= NULL;
	UINT16		usIndex;

	pStruct = GetMapElement( iMapIndex ).pStructHead;

	// GOTO TAIL
	while( pStruct != NULL )
	{
		// AT THE TAIL
		if ( pStruct->pNext == NULL )
		{
			if ( pPrevStruct != NULL )
			{
				pPrevStruct->pNext = pStruct->pNext;
			}
			else
				GetMapElement( iMapIndex ).pStructHead = pPrevStruct;

			if ( fRemoveStructDBInfo )
			{
				//Check for special flag to stop burn-through on same-tile structs...
				if ( pStruct->pStructureData != NULL )
				{
					// If we are NOT a wall and NOT multi-tiles, set mapelement flag...
					//if ( !( pStruct->pStructureData->fFlags & STRUCTURE_WALLSTUFF ) && pStruct->pStructureData->pDBStructureRef->pDBStructure->ubNumberOfTiles == 1 )
					//{
						// UNSet flag...
					//	GetMapElement( iMapIndex ).ubExtFlags[0] &= ( ~MAPELEMENT_EXT_NOBURN_STRUCT );
					//}
				}

				DeleteStructureFromWorld( pStruct->pStructureData );
			}

			usIndex = pStruct->usIndex;

			//If we have to, make sure to remove this node when we reload the map from a saved game
			RemoveStructFromMapTempFile( iMapIndex, usIndex );


			FreeLevelNode( pStruct );
			guiLevelNodes--;

			if ( usIndex < giNumberOfTiles )
			{
				// Check flags for tiledat and set a shadow if we have a buddy
				if ( !GridNoIndoors( iMapIndex ) && gTileDatabase[ usIndex ].uiFlags & HAS_SHADOW_BUDDY && gTileDatabase[ usIndex ].sBuddyNum != -1 )
				{
					RemoveShadow( iMapIndex, gTileDatabase[ usIndex ].sBuddyNum );
				}

			}
			return( TRUE );
		}

		pPrevStruct = pStruct;
		pStruct = pStruct->pNext;
	}

	return( TRUE );
}



static BOOLEAN InternalRemoveStruct( INT32 iMapIndex, UINT16 usIndex, BOOLEAN fForPresentation );

BOOLEAN RemoveStruct( INT32 iMapIndex, UINT16 usIndex )
{
	return( InternalRemoveStruct( iMapIndex, usIndex, FALSE ) );
}

BOOLEAN RemoveStructForStaticPresentation( INT32 iMapIndex, UINT16 usIndex )
{
	return( InternalRemoveStruct( iMapIndex, usIndex, TRUE ) );
}

static BOOLEAN InternalRemoveStruct( INT32 iMapIndex, UINT16 usIndex, BOOLEAN fForPresentation )
{
	LEVELNODE	*pStruct		= NULL;
	LEVELNODE	*pOldStruct	= NULL;

	pStruct = GetMapElement( iMapIndex ).pStructHead;

	// Look through all structs and remove index if found

	while( pStruct != NULL )
	{
		if ( pStruct->usIndex == usIndex )
		{
			// OK, set links
			// Check for head or tail
			if ( pOldStruct == NULL )
			{
				// It's the head
				GetMapElement( iMapIndex ).pStructHead = pStruct->pNext;
			}
			else
			{
				pOldStruct->pNext = pStruct->pNext;
			}

			//Check for special flag to stop burn-through on same-tile structs...
			if ( pStruct->pStructureData != NULL )
			{
				// If we are NOT a wall and NOT multi-tiles, set mapelement flag...
				//if ( !( pStruct->pStructureData->fFlags & STRUCTURE_WALLSTUFF ) && pStruct->pStructureData->pDBStructureRef->pDBStructure->ubNumberOfTiles == 1 )
				//{
					// UNSet flag...
				//	GetMapElement( iMapIndex ).ubExtFlags[0] &= ( ~MAPELEMENT_EXT_NOBURN_STRUCT );
				//}
			}

			// Delete memory assosiated with item
			if ( fForPresentation )
			{
				// A passive presentation owns only transient renderer nodes.
				DeleteStructureFromWorldForStaticPresentation( pStruct->pStructureData );
			}
			else
			{
				DeleteStructureFromWorld( pStruct->pStructureData );

				//If we have to, make sure to remove this node when we reload the map from a saved game
				RemoveStructFromMapTempFile( iMapIndex, usIndex );
			}

			if ( usIndex < giNumberOfTiles )
			{
				// Check flags for tiledat and set a shadow if we have a buddy
				if ( !GridNoIndoors( iMapIndex ) && gTileDatabase[ usIndex ].uiFlags & HAS_SHADOW_BUDDY && gTileDatabase[ usIndex ].sBuddyNum != -1 )
				{
					RemoveShadow( iMapIndex, gTileDatabase[ usIndex ].sBuddyNum );
				}
			}
			FreeLevelNode( pStruct );
			--guiLevelNodes;

			return( TRUE );
		}

		pOldStruct = pStruct;
		pStruct = pStruct->pNext;

	}

	// Could not find it, return FALSE
	RemoveWorldFlagsFromNewNode( iMapIndex, usIndex );

	return( FALSE );
}

BOOLEAN FindStruct(INT32 sSpot, INT8 bLevel, UINT16 usIndex)
{
	if (TileIsOutOfBounds(sSpot))
		return FALSE;

	LEVELNODE	*pStruct = NULL;
	LEVELNODE	*pOldStruct = NULL;

	if (bLevel == 0)
	{
		pStruct = GetMapElement( sSpot ).pStructHead;
	}
	else
	{
		pStruct = GetMapElement( sSpot ).pOnRoofHead;
	}

	// Look through all structs
	while (pStruct != NULL)
	{
		if (pStruct->usIndex == usIndex)
		{
			return(TRUE);
		}

		pOldStruct = pStruct;
		pStruct = pStruct->pNext;
	}

	return FALSE;
}

BOOLEAN FindStructFlag(INT32 sSpot, INT8 bLevel, UINT32 uiFlag)
{
	if (bLevel > 0)
		return FALSE;

	if (TileIsOutOfBounds(sSpot))
		return FALSE;

	STRUCTURE * pStructure;

	pStructure = FindStructure(sSpot, uiFlag);

	if (pStructure)
	{
		return TRUE;
	}


	return FALSE;
}

// same as RemoveStruct(...), except that this focuses on .pOnRoofHead instead of .pStructHead
BOOLEAN RemoveOnRoofStruct( INT32 iMapIndex, UINT16 usIndex )
{
	LEVELNODE	*pStruct	= NULL;
	LEVELNODE	*pOldStruct = NULL;

	pStruct = GetMapElement( iMapIndex ).pOnRoofHead;

	// Look through all structs and remove index if found
	while ( pStruct != NULL )
	{
		if ( pStruct->usIndex == usIndex )
		{
			// OK, set links
			// Check for head or tail
			if ( pOldStruct == NULL )
			{
				// It's the head
				GetMapElement( iMapIndex ).pOnRoofHead = pStruct->pNext;
			}
			else
			{
				pOldStruct->pNext = pStruct->pNext;
			}

			//Check for special flag to stop burn-through on same-tile structs...
			if ( pStruct->pStructureData != NULL )
			{
				// If we are NOT a wall and NOT multi-tiles, set mapelement flag...
				//if ( !( pStruct->pStructureData->fFlags & STRUCTURE_WALLSTUFF ) && pStruct->pStructureData->pDBStructureRef->pDBStructure->ubNumberOfTiles == 1 )
				//{
				// UNSet flag...
				//	GetMapElement( iMapIndex ).ubExtFlags[0] &= ( ~MAPELEMENT_EXT_NOBURN_STRUCT );
				//}
			}

			// Delete memory assosiated with item
			DeleteStructureFromWorld( pStruct->pStructureData );

			//If we have to, make sure to remove this node when we reload the map from a saved game
			RemoveOnRoofFromMapTempFile( iMapIndex, usIndex );

			if ( usIndex < giNumberOfTiles )
			{
				// Check flags for tiledat and set a shadow if we have a buddy
				if ( !GridNoIndoors( iMapIndex ) && gTileDatabase[usIndex].uiFlags & HAS_SHADOW_BUDDY && gTileDatabase[usIndex].sBuddyNum != -1 )
				{
					RemoveShadow( iMapIndex, gTileDatabase[usIndex].sBuddyNum );
				}
			}
			FreeLevelNode( pStruct );
			--guiLevelNodes;

			return(TRUE);
		}

		pOldStruct = pStruct;
		pStruct = pStruct->pNext;
	}

	// Could not find it, return FALSE
	RemoveWorldFlagsFromNewNode( iMapIndex, usIndex );

	return(FALSE);
}

// Flugente: permanently remove structures
BOOLEAN RemoveRoofAdjustSavefile( INT32 iMapIndex, UINT16 usIndex )
{
	LEVELNODE	*pStruct = NULL;
	LEVELNODE	*pOldStruct = NULL;

	pStruct = GetMapElement( iMapIndex ).pRoofHead;

	// Look through all structs and remove index if found

	while ( pStruct != NULL )
	{
		if ( pStruct->usIndex == usIndex )
		{
			// OK, set links
			// Check for head or tail
			if ( pOldStruct == NULL )
			{
				// It's the head
				GetMapElement( iMapIndex ).pRoofHead = pStruct->pNext;
			}
			else
			{
				pOldStruct->pNext = pStruct->pNext;
			}
						
			// Delete memory assosiated with item
			DeleteStructureFromWorld( pStruct->pStructureData );

			//If we have to, make sure to remove this node when we reload the map from a saved game
			RemoveRoofFromMapTempFile( iMapIndex, usIndex );

			FreeLevelNode( pStruct );
			--guiLevelNodes;

			return(TRUE);
		}

		pOldStruct = pStruct;
		pStruct = pStruct->pNext;
	}

	// Could not find it, return FALSE
	RemoveWorldFlagsFromNewNode( iMapIndex, usIndex );

	return(FALSE);
}

BOOLEAN RemoveOnRoofAdjustSavefile( INT32 iMapIndex, UINT16 usIndex )
{
	LEVELNODE	*pStruct = NULL;
	LEVELNODE	*pOldStruct = NULL;

	pStruct = GetMapElement( iMapIndex ).pOnRoofHead;

	// Look through all structs and remove index if found

	while ( pStruct != NULL )
	{
		if ( pStruct->usIndex == usIndex )
		{
			// OK, set links
			// Check for head or tail
			if ( pOldStruct == NULL )
			{
				// It's the head
				GetMapElement( iMapIndex ).pOnRoofHead = pStruct->pNext;
			}
			else
			{
				pOldStruct->pNext = pStruct->pNext;
			}

			// Delete memory assosiated with item
			DeleteStructureFromWorld( pStruct->pStructureData );

			//If we have to, make sure to remove this node when we reload the map from a saved game
			RemoveOnRoofFromMapTempFile( iMapIndex, usIndex );

			FreeLevelNode( pStruct );
			--guiLevelNodes;

			return(TRUE);
		}

		pOldStruct = pStruct;
		pStruct = pStruct->pNext;
	}

	// Could not find it, return FALSE
	RemoveWorldFlagsFromNewNode( iMapIndex, usIndex );

	return(FALSE);
}


BOOLEAN RemoveStructFromLevelNode( INT32 iMapIndex, LEVELNODE *pNode )
{
	LEVELNODE	*pStruct		= NULL;
	LEVELNODE	*pOldStruct	= NULL;
	UINT16		usIndex;

	usIndex = pNode->usIndex;

	pStruct = GetMapElement( iMapIndex ).pStructHead;

	// Look through all structs and remove index if found

	while( pStruct != NULL )
	{
		if ( pStruct == pNode )
		{
			// OK, set links
			// Check for head or tail
			if ( pOldStruct == NULL )
			{
				// It's the head
				GetMapElement( iMapIndex ).pStructHead = pStruct->pNext;
			}
			else
			{
				pOldStruct->pNext = pStruct->pNext;
			}

			// Delete memory assosiated with item
			DeleteStructureFromWorld( pStruct->pStructureData );

			//If we have to, make sure to remove this node when we reload the map from a saved game
			RemoveStructFromMapTempFile( iMapIndex, usIndex );

			if ( pNode->usIndex < giNumberOfTiles )
			{
				// Check flags for tiledat and set a shadow if we have a buddy
				if ( !GridNoIndoors( iMapIndex ) && gTileDatabase[ usIndex ].uiFlags & HAS_SHADOW_BUDDY && gTileDatabase[ usIndex ].sBuddyNum != -1 )
				{
					RemoveShadow( iMapIndex, gTileDatabase[ usIndex ].sBuddyNum );
				}
			}
			FreeLevelNode( pStruct );
			guiLevelNodes--;

			return( TRUE );
		}

		pOldStruct = pStruct;
		pStruct = pStruct->pNext;

	}

	// Could not find it, return FALSE
	RemoveWorldFlagsFromNewNode( iMapIndex, usIndex );

	return( FALSE );

}


BOOLEAN RemoveLevelNodeForStaticPresentation( INT32 iMapIndex, UINT8 ubLayer, LEVELNODE *pNode )
{
	// 0 and 1 are the land list and its start, which is linked both ways.
	if ( pNode == NULL || ubLayer < 2 || ubLayer > 8 || TileIsOutOfBounds( iMapIndex ) ||
		!IsWorldPreparedForStaticPresentation() )
	{
		return( FALSE );
	}

	LEVELNODE **ppLink = &GetMapElement( iMapIndex ).pLevelNodes[ ubLayer ];
	while ( *ppLink != NULL && *ppLink != pNode )
	{
		ppLink = &( *ppLink )->pNext;
	}
	if ( *ppLink == NULL )
	{
		return( FALSE );
	}

	// Only these three layers can have one; the field is shared in the others.
	if ( ( ubLayer == 3 || ubLayer == 6 || ubLayer == 7 ) && pNode->pStructureData != NULL &&
		!DeleteStructureFromWorldForStaticPresentation( pNode->pStructureData ) )
	{
		return( FALSE );
	}

	*ppLink = pNode->pNext;
	FreeLevelNode( pNode );
	guiLevelNodes--;

	return( TRUE );
}


BOOLEAN RemoveAllStructsOfTypeRange( INT32 iMapIndex, UINT32 fStartType, UINT32 fEndType )
{
	LEVELNODE	*pStruct		= NULL;
	LEVELNODE	*pOldStruct		= NULL;
	UINT32				fTileType;
	UINT16				usIndex;
	BOOLEAN fRetVal = FALSE;

	pStruct = GetMapElement( iMapIndex ).pStructHead;

	// Look through all structs and Search for type

	while( pStruct != NULL )
	{
		if ( pStruct->usIndex != NO_TILE )
		{
			GetTileType( pStruct->usIndex, &fTileType );

			// Advance to next
			pOldStruct = pStruct;
			pStruct = pStruct->pNext;

			if ( fTileType >= fStartType && fTileType <= fEndType )
			{
				usIndex = pOldStruct->usIndex;

				// Remove Item
				if ( usIndex < giNumberOfTiles )
				{
					RemoveStruct( iMapIndex, pOldStruct->usIndex );
					fRetVal = TRUE;
					if ( !GridNoIndoors( iMapIndex ) && gTileDatabase[ usIndex ].uiFlags & HAS_SHADOW_BUDDY && gTileDatabase[ usIndex ].sBuddyNum != -1 )
					{
						RemoveShadow( iMapIndex, gTileDatabase[ usIndex ].sBuddyNum );
					}
				}
			}
		}
	}

	return fRetVal;
}

STRUCTURE* GetStructForLevelNodeOfTypeRange( INT32 iMapIndex, UINT32 fStartType, UINT32 fEndType )
{
	if ( TileIsOutOfBounds( iMapIndex ) )
		return NULL;

	UINT32 fTileType;

	LEVELNODE* pLevelNode = GetMapElement( iMapIndex ).pStructHead;

	// Look through all structs and Search for type
	while ( pLevelNode != NULL )
	{
		if ( pLevelNode->usIndex != NO_TILE )
		{
			GetTileType( pLevelNode->usIndex, &fTileType );
			
			if ( fTileType >= fStartType && fTileType <= fEndType )
			{
				return pLevelNode->pStructureData;
			}
		}

		pLevelNode = pLevelNode->pNext;
	}

	return NULL;
}

bool GetTypeRegionIndexForLevelNodeOfTypeRange( INT32 iMapIndex, UINT32 fStartType, UINT32 fEndType, UINT32& arTileType, UINT16& arRegionIndex )
{
	if ( TileIsOutOfBounds( iMapIndex ) )
		return false;
	
	LEVELNODE* pLevelNode = GetMapElement( iMapIndex ).pStructHead;

	// Look through all structs and Search for type
	while ( pLevelNode != NULL )
	{
		if ( pLevelNode->usIndex != NO_TILE )
		{
			GetTileType( pLevelNode->usIndex, &arTileType );

			if ( arTileType >= fStartType && arTileType <= fEndType
				&& GetTileRegionIndex( pLevelNode->usIndex, arRegionIndex ) )
			{
				return true;
			}
		}

		pLevelNode = pLevelNode->pNext;
	}

	return false;
}

// Flugente: permanently remove structures
BOOLEAN RemoveAllRoofsOfTypeRangeAdjustSaveFile( INT32 iMapIndex, UINT32 fStartType, UINT32 fEndType )
{
	LEVELNODE	*pStruct = NULL;
	LEVELNODE	*pOldStruct = NULL;
	UINT32		fTileType;
	BOOLEAN		fRetVal = FALSE;

	LEVELNODE	*pRoof = NULL;
	LEVELNODE	*pOldRoof = NULL;
		
	pRoof = GetMapElement( iMapIndex ).pRoofHead;

	// Look through all Roofs and Search for type

	if ( pRoof != NULL )
	{
		if ( pRoof->usIndex != NO_TILE )
		{
			GetTileType( pRoof->usIndex, &fTileType );

			// Advance to next
			pOldRoof = pRoof;
			pRoof = pRoof->pNext;

			if ( fTileType >= fStartType && fTileType <= fEndType )
			{				
				// Remove Item
				if ( pOldRoof->usIndex < giNumberOfTiles )
				{
					RemoveRoofAdjustSavefile( iMapIndex, pOldRoof->usIndex );
					fRetVal = TRUE;
				}
			}
		}
	}

	return fRetVal;
}

BOOLEAN RemoveAllOnRoofsOfTypeRangeAdjustSaveFile( INT32 iMapIndex, UINT32 fStartType, UINT32 fEndType )
{
	LEVELNODE	*pStruct = NULL;
	LEVELNODE	*pOldStruct = NULL;
	UINT32		fTileType;
	BOOLEAN		fRetVal = FALSE;

	LEVELNODE	*pRoof = NULL;
	LEVELNODE	*pOldRoof = NULL;

	pRoof = GetMapElement( iMapIndex ).pOnRoofHead;

	// Look through all Roofs and Search for type

	if ( pRoof != NULL )
	{
		if ( pRoof->usIndex != NO_TILE )
		{
			GetTileType( pRoof->usIndex, &fTileType );

			// Advance to next
			pOldRoof = pRoof;
			pRoof = pRoof->pNext;

			if ( fTileType >= fStartType && fTileType <= fEndType )
			{
				// Remove Item
				if ( pOldRoof->usIndex < giNumberOfTiles )
				{
					RemoveOnRoofAdjustSavefile( iMapIndex, pOldRoof->usIndex );
					fRetVal = TRUE;
				}
			}
		}
	}

	return fRetVal;
}

//Kris:	This was a serious problem.	When saving the map and then reloading it, the structure
//	information was invalid if you changed the types, etc.	This is the bulletproof way.
BOOLEAN ReplaceStructIndex( INT32 iMapIndex, UINT16 usOldIndex, UINT16 usNewIndex )
{
	RemoveStruct( iMapIndex, usOldIndex );
	AddWallToStructLayer( iMapIndex, usNewIndex, FALSE );
	return TRUE;
//	LEVELNODE	*pStruct				= NULL;
//	pStruct = GetMapElement( iMapIndex ).pStructHead;
// Look through all Structs and remove index if found
//	while( pStruct != NULL )
//	{
//		if ( pStruct->usIndex == usOldIndex )
//		{
//			// OK, set new index value
//			pStruct->usIndex = usNewIndex;
//			AdjustForFullTile( iMapIndex );
//			return( TRUE );
//		}
//		// Advance
//		pStruct = pStruct->pNext;
//	}
//	// Could not find it, return FALSE
//	return( FALSE );
}

// When adding, put in order such that it's drawn before any walls of a
// lesser orientation value
BOOLEAN AddWallToStructLayer( INT32 iMapIndex, UINT16 usIndex, BOOLEAN fReplace )
{
	LEVELNODE	*pStruct = NULL;
	UINT16				usCheckWallOrient;
	UINT16				usWallOrientation;
	BOOLEAN				fInsertFound = FALSE;
	BOOLEAN				fRoofFound = FALSE;
	UINT8					ubRoofLevel=0;
	UINT32				uiCheckType;
	UINT8					ubLevel = 0;

	pStruct = GetMapElement( iMapIndex ).pStructHead;


	// Get orientation of peice we want to add
	GetWallOrientation( usIndex, &usWallOrientation );

	// Look through all objects and Search for orientation
	while( pStruct != NULL )
	{

		GetWallOrientation( pStruct->usIndex, &usCheckWallOrient );
		//OLD CASE
		//if ( usCheckWallOrient > usWallOrientation )
		//Kris:
		//New case -- If placing a new wall which is at right angles to the current wall, then
		//we insert it.
		if( usCheckWallOrient > usWallOrientation )
		{
			if( (usWallOrientation == INSIDE_TOP_RIGHT || usWallOrientation == OUTSIDE_TOP_RIGHT) &&
				(usCheckWallOrient == INSIDE_TOP_LEFT || usCheckWallOrient == OUTSIDE_TOP_LEFT ) ||
					(usWallOrientation == INSIDE_TOP_LEFT || usWallOrientation == OUTSIDE_TOP_LEFT) &&
					(usCheckWallOrient == INSIDE_TOP_RIGHT || usCheckWallOrient == OUTSIDE_TOP_RIGHT ) )
			{
				fInsertFound = TRUE;
			}
		}

		GetTileType( pStruct->usIndex, &uiCheckType );

//		if ( uiCheckType >= FIRSTFLOOR && uiCheckType <= LASTFLOOR )
		if ( uiCheckType >= FIRSTROOF && uiCheckType <= LASTROOF )
		{
			fRoofFound = TRUE;
			ubRoofLevel = ubLevel;
		}

		//OLD CHECK
		// Check if it's the same orientation
		//if ( usCheckWallOrient == usWallOrientation )
		//Kris:
		//New check -- we want to check for walls being parallel to each other.	If so, then
		//we we want to replace it.	This is because of an existing problem with say, INSIDE_TOP_LEFT
		//and OUTSIDE_TOP_LEFT walls coexisting.
		if( (usWallOrientation == INSIDE_TOP_RIGHT || usWallOrientation == OUTSIDE_TOP_RIGHT) &&
			(usCheckWallOrient == INSIDE_TOP_RIGHT || usCheckWallOrient == OUTSIDE_TOP_RIGHT ) ||
				(usWallOrientation == INSIDE_TOP_LEFT || usWallOrientation == OUTSIDE_TOP_LEFT) &&
			(usCheckWallOrient == INSIDE_TOP_LEFT || usCheckWallOrient == OUTSIDE_TOP_LEFT ) )
		{
			// Same, if replace, replace here
			if ( fReplace )
			{
					return( ReplaceStructIndex( iMapIndex, pStruct->usIndex, usIndex ) );
			}
			else
			{
					return( FALSE );
			}
		}

		// Advance to next
		pStruct = pStruct->pNext;

		ubLevel++;

	}

	// Check if we found an insert position, otherwise set to head
	if ( fInsertFound )
	{
		// Insert struct at head
		AddStructToHead( iMapIndex, usIndex );
	}
	else
	{
		// Make sure it's ALWAYS after the roof ( if any )
		if ( fRoofFound )
		{
				InsertStructIndex( iMapIndex, usIndex, ubRoofLevel );
		}
		else
		{
				AddStructToTail( iMapIndex, usIndex );
		}
	}

	ResetSpecificLayerOptimizing( TILES_DYNAMIC_STRUCTURES );
	// Could not find it, return FALSE
	return( TRUE );

}

BOOLEAN TypeExistsInStructLayer( INT32 iMapIndex, UINT32 fType, UINT16 *pusStructIndex )
{
	LEVELNODE			*pStruct		= NULL;

	pStruct = GetMapElement( iMapIndex ).pStructHead;

	return( TypeExistsInLevel( pStruct, fType, pusStructIndex ) );
}


void SetAllStructShadeLevels( INT32 iMapIndex, UINT8 ubShadeLevel )
{
	LEVELNODE	*pStruct		= NULL;

	pStruct = GetMapElement( iMapIndex ).pStructHead;

	SetLevelShadeLevel( pStruct, ubShadeLevel );

}


void AdjustAllStructShadeLevels( INT32 iMapIndex, INT8 bShadeDiff )
{
	LEVELNODE	*pStruct		= NULL;

	pStruct = GetMapElement( iMapIndex ).pStructHead;

	AdjustLevelShadeLevel( pStruct, bShadeDiff );

}


void SetStructIndexFlagsFromTypeRange( INT32 iMapIndex, UINT32 fStartType, UINT32 fEndType, UINT32 uiFlags  )
{
	LEVELNODE	*pStruct		= NULL;
	LEVELNODE	*pOldStruct		= NULL;
	UINT32				fTileType;

	pStruct = GetMapElement( iMapIndex ).pStructHead;

	// Look through all structs and Search for type

	while( pStruct != NULL )
	{

		if ( pStruct->usIndex != NO_TILE )
		{

			GetTileType( pStruct->usIndex, &fTileType );

			// Advance to next
			pOldStruct = pStruct;
			pStruct = pStruct->pNext;

			if ( fTileType >= fStartType && fTileType <= fEndType )
			{
				pOldStruct->uiFlags |= uiFlags;
			}

		}

	}

}

BOOLEAN HideStructOfGivenType(INT32 iMapIndex, UINT32 fType, BOOLEAN fHide)//dnl ch80 011213
{
	if(fHide)
	{
		/*
		if(fType >= FIRSTONROOF && fType <= LASTONROOF)
			SetOnRoofIndexFlagsFromTypeRange(iMapIndex, fType, fType, LEVELNODE_HIDDEN);
		else
			SetRoofIndexFlagsFromTypeRange(iMapIndex, fType, fType, LEVELNODE_HIDDEN);
		*/

		// Buggler: set all tiles to their proper roof index flags
		if(fType >= FIRSTROOF && fType <= SECONDSLANTROOF)
			SetRoofIndexFlagsFromTypeRange(iMapIndex, fType, fType, LEVELNODE_HIDDEN);
		else
			SetOnRoofIndexFlagsFromTypeRange(iMapIndex, fType, fType, LEVELNODE_HIDDEN);
	}
	else
	{
		// ONLY UNHIDE IF NOT REVEALED ALREADY
		if(!(GetMapElement( iMapIndex ).uiFlags & MAPELEMENT_REVEALED))
		{
			/*
			if(fType >= FIRSTONROOF && fType <= LASTONROOF)
				RemoveOnRoofIndexFlagsFromTypeRange(iMapIndex, fType, fType, LEVELNODE_HIDDEN);
			else
				RemoveRoofIndexFlagsFromTypeRange(iMapIndex, fType, fType, LEVELNODE_HIDDEN);
			*/

			if(fType >= FIRSTROOF && fType <= SECONDSLANTROOF)
				RemoveRoofIndexFlagsFromTypeRange(iMapIndex, fType, fType, LEVELNODE_HIDDEN);
			else
				RemoveOnRoofIndexFlagsFromTypeRange(iMapIndex, fType, fType, LEVELNODE_HIDDEN);
		}
	}
	return(TRUE);
}

void RemoveStructIndexFlagsFromTypeRange( INT32 iMapIndex, UINT32 fStartType, UINT32 fEndType, UINT32 uiFlags  )
{
	LEVELNODE	*pStruct		= NULL;
	LEVELNODE	*pOldStruct		= NULL;
	UINT32				fTileType;

	pStruct = GetMapElement( iMapIndex ).pStructHead;

	// Look through all structs and Search for type

	while( pStruct != NULL )
	{

		if ( pStruct->usIndex != NO_TILE )
		{

			GetTileType( pStruct->usIndex, &fTileType );

			// Advance to next
			pOldStruct = pStruct;
			pStruct = pStruct->pNext;

			if ( fTileType >= fStartType && fTileType <= fEndType )
			{
				pOldStruct->uiFlags &= ( ~uiFlags );
			}

		}

	}

}


// Shadow layer
// #################################################################

BOOLEAN AddShadowToTail( INT32 iMapIndex, UINT16 usIndex )
{
	LEVELNODE	*pShadow		= NULL;
	LEVELNODE	*pNextShadow		= NULL;

	pShadow = GetMapElement( iMapIndex ).pShadowHead;

	// If we're at the head, set here
	if ( pShadow == NULL )
	{
		CHECKF( CreateLevelNode( &pShadow ) != FALSE );
		pShadow->usIndex = usIndex;

		GetMapElement( iMapIndex ).pShadowHead = pShadow;

	}
	else
	{
		while( pShadow != NULL )
		{

			if ( pShadow->pNext == NULL )
			{
				CHECKF( CreateLevelNode( &pNextShadow ) != FALSE );
				pShadow->pNext = pNextShadow;
				pNextShadow->pNext = NULL;
				pNextShadow->usIndex = usIndex;
				break;
			}

			pShadow = pShadow->pNext;

		}

	}

	ResetSpecificLayerOptimizing( TILES_DYNAMIC_SHADOWS );
	return( TRUE );

}

//Kris:  identical shadows can exist in the same gridno, though it makes no sense
//		because it actually renders the shadows darker than the others.  This is an
//	  undesirable effect with walls and buildings so I added this function to make
//		sure there isn't already a shadow before placing it.
void AddExclusiveShadow( INT32 iMapIndex, UINT16 usIndex )
{
	LEVELNODE	*pShadow;

	pShadow = GetMapElement( iMapIndex ).pShadowHead;
	while( pShadow )
	{
		if( pShadow->usIndex == usIndex )
			return;
		pShadow = pShadow->pNext;
	}
	AddShadowToHead( iMapIndex, usIndex );
}

BOOLEAN AddShadowToHead( INT32 iMapIndex, UINT16 usIndex )
{
	LEVELNODE	*pShadow;
	LEVELNODE	*pNextShadow = NULL;

	pShadow = GetMapElement( iMapIndex ).pShadowHead;

	// Allocate head
	CHECKF( CreateLevelNode( &pNextShadow ) != FALSE );
	pNextShadow->pNext = pShadow;
	pNextShadow->usIndex = usIndex;

	// Set head
	GetMapElement( iMapIndex ).pShadowHead = pNextShadow;

	ResetSpecificLayerOptimizing( TILES_DYNAMIC_SHADOWS );
	return( TRUE );
}


BOOLEAN RemoveShadow( INT32 iMapIndex, UINT16 usIndex )
{
	LEVELNODE	*pShadow		= NULL;
	LEVELNODE	*pOldShadow	= NULL;

	pShadow = GetMapElement( iMapIndex ).pShadowHead;

	// Look through all shadows and remove index if found

	while( pShadow != NULL )
	{
		if ( pShadow->usIndex == usIndex )
		{
			// OK, set links
			// Check for head or tail
			if ( pOldShadow == NULL )
			{
				// It's the head
				GetMapElement( iMapIndex ).pShadowHead = pShadow->pNext;
			}
			else
			{
				pOldShadow->pNext = pShadow->pNext;
			}
			// Delete memory assosiated with item
			FreeLevelNode( pShadow );
			guiLevelNodes--;

			return( TRUE );
		}

		pOldShadow = pShadow;
		pShadow = pShadow->pNext;

	}

	// Could not find it, return FALSE

	return( FALSE );

}


BOOLEAN RemoveShadowFromLevelNode( INT32 iMapIndex, LEVELNODE *pNode )
{
	LEVELNODE	*pShadow		= NULL;
	LEVELNODE	*pOldShadow	= NULL;

	pShadow = GetMapElement( iMapIndex ).pShadowHead;

	// Look through all shadows and remove index if found

	while( pShadow != NULL )
	{
		if ( pShadow == pNode )
		{
			// OK, set links
			// Check for head or tail
			if ( pOldShadow == NULL )
			{
				// It's the head
				GetMapElement( iMapIndex ).pShadowHead = pShadow->pNext;
			}
			else
			{
				pOldShadow->pNext = pShadow->pNext;
			}

			// Delete memory assosiated with item
			FreeLevelNode( pShadow );
			guiLevelNodes--;

			return( TRUE );
		}

		pOldShadow = pShadow;
		pShadow = pShadow->pNext;

	}

	// Could not find it, return FALSE

	return( FALSE );

}


BOOLEAN RemoveStructShadowPartner( INT32 iMapIndex, UINT16 usIndex )
{
	LEVELNODE	*pShadow		= NULL;
	LEVELNODE	*pOldShadow	= NULL;

	pShadow = GetMapElement( iMapIndex ).pShadowHead;

	// Look through all shadows and remove index if found

	while( pShadow != NULL )
	{
		if ( pShadow->usIndex == usIndex )
		{
			// OK, set links
			// Check for head or tail
			if ( pOldShadow == NULL )
			{
				// It's the head
				GetMapElement( iMapIndex ).pShadowHead = pShadow->pNext;
			}
			else
			{
				pOldShadow->pNext = pShadow->pNext;
			}

			// Delete memory assosiated with item
			FreeLevelNode( pShadow );
			guiLevelNodes--;

			return( TRUE );
		}

		pOldShadow = pShadow;
		pShadow = pShadow->pNext;

	}

	// Could not find it, return FALSE

	return( FALSE );

}


BOOLEAN RemoveAllShadowsOfTypeRange( INT32 iMapIndex, UINT32 fStartType, UINT32 fEndType )
{
	LEVELNODE	*pShadow		= NULL;
	LEVELNODE	*pOldShadow		= NULL;
	UINT32				fTileType;
	BOOLEAN fRetVal = FALSE;

	pShadow = GetMapElement( iMapIndex ).pShadowHead;

	// Look through all shadows and Search for type

	while( pShadow != NULL )
	{

		if ( pShadow->usIndex != NO_TILE )
		{

			GetTileType( pShadow->usIndex, &fTileType );

			// Advance to next
			pOldShadow = pShadow;
			pShadow = pShadow->pNext;

			if ( fTileType >= fStartType && fTileType <= fEndType )
			{
				// Remove Item
				RemoveShadow( iMapIndex, pOldShadow->usIndex );
				fRetVal = TRUE;
			}

		}

	}
	return fRetVal;
}

BOOLEAN RemoveAllShadows( INT32 iMapIndex )
{
	LEVELNODE	*pShadow		= NULL;
	LEVELNODE	*pOldShadow		= NULL;
	BOOLEAN fRetVal = FALSE;

	pShadow = GetMapElement( iMapIndex ).pShadowHead;

	// Look through all shadows and Search for type

	while( pShadow != NULL )
	{

		if ( pShadow->usIndex != NO_TILE )
		{

			// Advance to next
			pOldShadow = pShadow;
			pShadow = pShadow->pNext;

			// Remove Item
			RemoveShadow( iMapIndex, pOldShadow->usIndex );
			fRetVal = TRUE;
		}

	}
	return fRetVal;
}

BOOLEAN TypeExistsInShadowLayer( INT32 iMapIndex, UINT32 fType, UINT16 *pusShadowIndex )
{
	LEVELNODE			*pShadow		= NULL;

	pShadow = GetMapElement( iMapIndex ).pShadowHead;

	return( TypeExistsInLevel( pShadow, fType, pusShadowIndex ) );
}


// Merc layer
// #################################################################


BOOLEAN AddMercToHead( INT32 iMapIndex, TacticalActor *pSoldier, BOOLEAN fAddStructInfo )
{
	LEVELNODE							*pMerc		= NULL;
	LEVELNODE							*pNextMerc		= NULL;

	pMerc = GetMapElement( iMapIndex ).pMercHead;

	// Allocate head
	CHECKF( CreateLevelNode( &pNextMerc ) != FALSE );
	pNextMerc->pNext = pMerc;
	pNextMerc->pSoldier				= pSoldier;
	pNextMerc->uiFlags				|= LEVELNODE_SOLDIER;

	// Add structure info if we want
	if ( fAddStructInfo )
	{
		// Set soldier's levelnode
		pSoldier->renderBindings().levelNode()	= pNextMerc;

		AddMercStructureInfo( iMapIndex, pSoldier );
	}

	// Set head
	GetMapElement( iMapIndex ).pMercHead = pNextMerc;


	ResetSpecificLayerOptimizing( TILES_DYNAMIC_MERCS | TILES_DYNAMIC_STRUCT_MERCS | TILES_DYNAMIC_HIGHMERCS );
	return( TRUE );

}


BOOLEAN AddMercStructureInfo( INT32 sGridNo, TacticalActor *pSoldier )
{
	UINT16 usAnimSurface;

	// Get surface data
	usAnimSurface = GetSoldierAnimationSurface( pSoldier, pSoldier->animationPlayback().state() );

	AddMercStructureInfoFromAnimSurface( sGridNo, pSoldier, usAnimSurface, pSoldier->animationPlayback().state() );

	return( TRUE );
}


BOOLEAN AddMercStructureInfoFromAnimSurface( INT32 sGridNo, TacticalActor *pSoldier, UINT16 usAnimSurface, UINT16 usAnimState )
{
	STRUCTURE_FILE_REF		*pStructureFileRef;
	BOOLEAN								fReturn;

	// Direction values are live octants, never the deployment-only +100
	// forced-facing marker. Reject invalid state before touching a footprint
	// or indexing gOneCDirection (including on the failure-reporting path).
	if ( pSoldier == NULL || static_cast<UINT8>(pSoldier->position().direction()) >= NUM_WORLD_DIRECTIONS )
	{
		return FALSE;
	}

	if ( pSoldier->renderBindings().levelNode() == NULL )
	{
		return( FALSE );
	}

	if ( usAnimSurface == INVALID_ANIMATION_SURFACE )
	{
		return( FALSE );
	}

	pStructureFileRef = GetAnimationStructureRef( pSoldier->identity().id(), usAnimSurface, usAnimState );
	UINT16 structureIndex = 0;
	if ( pStructureFileRef != NULL )
	{
		structureIndex = pSoldier->identity().bodyType() == QUEENMONSTER
			? 0 : gOneCDirection[pSoldier->position().direction()];
		if ( pStructureFileRef->pDBStructureRef == NULL || structureIndex >= pStructureFileRef->usNumberOfStructures )
		{
			return FALSE;
		}
	}

	// Remove existing structs only after validating the direction/table access.
	pSoldier->status().flags() &= ( ~SOLDIER_MULTITILE );
	DeleteStructureFromWorld( pSoldier->renderBindings().levelNode()->pStructureData );
	pSoldier->renderBindings().levelNode()->pStructureData = NULL;

	// Now check if we are multi-tiled!
	if ( pStructureFileRef != NULL )
	{
		fReturn = AddStructureToWorld( sGridNo, pSoldier->position().level(), &pStructureFileRef->pDBStructureRef[structureIndex], pSoldier->renderBindings().levelNode() );
/*
		if ( fReturn == FALSE )
		{
			// try to add default
			ScreenMsg( MSG_FONT_YELLOW, MSG_DEBUG, L"FAILED: add struct info for merc: %d, at %d direction %d, trying default instead", pSoldier->identity().id(), sGridNo, pSoldier->ubDirection );

			pStructureFileRef = GetDefaultStructureRef( pSoldier->identity().id() );
			if ( pStructureFileRef )
			{
				fReturn = AddStructureToWorld( sGridNo, pSoldier->bLevel, &( pStructureFileRef->pDBStructureRef[ gOneCDirection[ pSoldier->ubDirection ] ] ), pSoldier->renderBindings().levelNode() );
			}
		}
		*/

		if ( fReturn == FALSE )
		{

			// Debug msg
			ScreenMsg( MSG_FONT_RED, MSG_DEBUG, L"FAILED: add struct info for merc %d (%s), at %d direction %d", pSoldier->identity().id(), pSoldier->identity().name(), sGridNo, pSoldier->position().direction() );

			// pDBStructure can be NULL here (and ubDirection may index a direction the
			// structure file has no variant for) -- this failure path crashed when a
			// remote placement collided with an occupied tile.
			if ( pStructureFileRef->pDBStructureRef[structureIndex].pDBStructure != NULL
				&& pStructureFileRef->pDBStructureRef[structureIndex].pDBStructure->ubNumberOfTiles > 1 )
			{
				// If we have more than one tile
				pSoldier->status().flags() |= SOLDIER_MULTITILE_Z;
			}


			return( FALSE );
		}
		else
		{
			// Turn on if we are multi-tiled
			if ( pSoldier->renderBindings().levelNode()->pStructureData->pDBStructureRef->pDBStructure->ubNumberOfTiles > 1 )
			{
				// If we have more than one tile
				pSoldier->status().flags() |= SOLDIER_MULTITILE_Z;
			}
			else
			{
				//pSoldier->status().flags() |= SOLDIER_MULTITILE_NZ;
			}
		}
	}

	return( TRUE );
}

BOOLEAN OKToAddMercToWorld( TacticalActor *pSoldier, INT8 bDirection )
{
	UINT16 usAnimSurface;
	STRUCTURE_FILE_REF			*pStructFileRef;
	UINT16 usOKToAddStructID;

	// 0verhaul:  Reinserting this check.  If a soldier is sitting or standing on a grid and another soldier is lying prone
	// across that grid but has the structure, this call will not allow the current soldier to turn.  Since we are talking
	// about the soldier whose turn it is, this is not a good thing because it will lead to deadlock.
	if ( pSoldier->status().flags() & SOLDIER_MULTITILE ||
		pSoldier->animationPlayback().state() == CRAWLING)
	{
		// Get surface data
		usAnimSurface = GetSoldierAnimationSurface( pSoldier, pSoldier->animationPlayback().state() );
		if ( usAnimSurface == INVALID_ANIMATION_SURFACE )
		{
			return( FALSE );
		}

		pStructFileRef = GetAnimationStructureRef( pSoldier->identity().id(), usAnimSurface, pSoldier->animationPlayback().state() );

		// Now check if we have multi-tile info!
		if ( pStructFileRef != NULL )
		{
			//Try adding struct to this location, if we can it's good!
			if ( pSoldier->renderBindings().levelNode() && pSoldier->renderBindings().levelNode()->pStructureData != NULL )
			{
				usOKToAddStructID = pSoldier->renderBindings().levelNode()->pStructureData->usStructureID;
			}
			else
			{
				usOKToAddStructID = INVALID_STRUCTURE_ID;
			}

			if ( !OkayToAddStructureToWorld( pSoldier->position().gridNo(), pSoldier->position().level(), &(pStructFileRef->pDBStructureRef[gOneCDirection[ bDirection ]]), usOKToAddStructID ))
			{
				return( FALSE );
			}
		}
	}

	return( TRUE );
}


BOOLEAN UpdateMercStructureInfo( TacticalActor *pSoldier )
{
	// Remove strucute info!
	if ( pSoldier->renderBindings().levelNode() == NULL )
	{
		return( FALSE );
	}

	//DeleteStructureFromWorld( pSoldier->renderBindings().levelNode()->pStructureData );

	// Add new one!
	return( AddMercStructureInfo( pSoldier->position().gridNo(), pSoldier ) );
}


BOOLEAN RemoveMerc( INT32 iMapIndex, TacticalActor *pSoldier, BOOLEAN fPlaceHolder )
{
	LEVELNODE	*pMerc		= NULL;
	LEVELNODE	*pOldMerc	= NULL;
	BOOLEAN		fMercFound;

	if ( TileIsOutOfBounds( iMapIndex ) )
	{
		return( FALSE );
	}

	pMerc = GetMapElement( iMapIndex ).pMercHead;

	// Look through all mercs and remove index if found

	while( pMerc != NULL )
	{
		fMercFound = FALSE;

		if ( pMerc->pSoldier == pSoldier )
		{
			// If it's a placeholder, check!
			if ( fPlaceHolder )
			{
				if ( ( pMerc->uiFlags & LEVELNODE_MERCPLACEHOLDER ) )
				{
					fMercFound = TRUE;
				}
			}
			else
			{
				if ( !( pMerc->uiFlags & LEVELNODE_MERCPLACEHOLDER ) )
				{
					fMercFound = TRUE;
				}
			}

			if ( fMercFound )
			{
				// OK, set links
				// Check for head or tail
				if ( pOldMerc == NULL )
				{
					// It's the head
					GetMapElement( iMapIndex ).pMercHead = pMerc->pNext;
				}
				else
				{
					pOldMerc->pNext = pMerc->pNext;
				}

				if ( !fPlaceHolder )
				{
					// Set level node to NULL
					pSoldier->renderBindings().levelNode() = NULL;

					// Remove strucute info!
					DeleteStructureFromWorld( pMerc->pStructureData );
				}

				// Delete memory assosiated with item
				FreeLevelNode( pMerc );
				guiLevelNodes--;

				return( TRUE );
			}
		}

		pOldMerc = pMerc;
		pMerc = pMerc->pNext;

	}

	// Could not find it, return FALSE

	return( FALSE );

}

// Roof layer
// #################################################################

LEVELNODE *AddRoofToTail( INT32 iMapIndex, UINT16 usIndex )
{
	LEVELNODE			*pRoof				= NULL;
	LEVELNODE			*pNextRoof		= NULL;

	pRoof = GetMapElement( iMapIndex ).pRoofHead;

	// If we're at the head, set here
	if ( pRoof == NULL )
	{
		CHECKF( CreateLevelNode( &pRoof ) != FALSE );

		if ( usIndex < giNumberOfTiles )
		{
			if (gTileDatabase[usIndex].pDBStructureRef != NULL)
			{
				if (AddStructureToWorld( iMapIndex, 1, gTileDatabase[usIndex].pDBStructureRef, pRoof ) == FALSE)
				{
					FreeLevelNode( pRoof );
					guiLevelNodes--;
					return( FALSE );
				}
			}
		}
		pRoof->usIndex = usIndex;

		GetMapElement( iMapIndex ).pRoofHead = pRoof;

		pNextRoof = pRoof;
	}
	else
	{
		while( pRoof != NULL )
		{

			if ( pRoof->pNext == NULL )
			{
				CHECKF( CreateLevelNode( &pNextRoof ) != FALSE );

				if ( usIndex < giNumberOfTiles )
				{
					if (gTileDatabase[usIndex].pDBStructureRef != NULL)
					{
						if (AddStructureToWorld( iMapIndex, 1, gTileDatabase[usIndex].pDBStructureRef, pNextRoof ) == FALSE)
						{
							FreeLevelNode( pNextRoof );
							guiLevelNodes--;
							return( FALSE );
						}
					}
				}
				pRoof->pNext = pNextRoof;

				pNextRoof->pNext = NULL;
				pNextRoof->usIndex = usIndex;

				break;
			}

			pRoof = pRoof->pNext;

		}

	}


	ResetSpecificLayerOptimizing( TILES_DYNAMIC_ROOF );

	return( pNextRoof );

}


BOOLEAN AddRoofToHead( INT32 iMapIndex, UINT16 usIndex )
{
	LEVELNODE							*pRoof					= NULL;
	LEVELNODE							*pNextRoof		= NULL;

	pRoof = GetMapElement( iMapIndex ).pRoofHead;

	CHECKF( CreateLevelNode( &pNextRoof ) != FALSE );

	if ( usIndex < giNumberOfTiles )
	{
		if (gTileDatabase[usIndex].pDBStructureRef != NULL)
		{
			if (AddStructureToWorld( iMapIndex, 1, gTileDatabase[usIndex].pDBStructureRef, pNextRoof ) == FALSE)
			{
				FreeLevelNode( pNextRoof );
				guiLevelNodes--;
				return( FALSE );
			}
		}
	}

	pNextRoof->pNext = pRoof;
	pNextRoof->usIndex = usIndex;


	// Set head
	GetMapElement( iMapIndex ).pRoofHead = pNextRoof;

	ResetSpecificLayerOptimizing( TILES_DYNAMIC_ROOF );
	return( TRUE );

}


BOOLEAN RemoveRoof( INT32 iMapIndex, UINT16 usIndex )
{
	LEVELNODE	*pRoof		= NULL;
	LEVELNODE	*pOldRoof	= NULL;

	pRoof = GetMapElement( iMapIndex ).pRoofHead;

	// Look through all Roofs and remove index if found

	while( pRoof != NULL )
	{
		if ( pRoof->usIndex == usIndex )
		{
			// OK, set links
			// Check for head or tail
			if ( pOldRoof == NULL )
			{
				// It's the head
				GetMapElement( iMapIndex ).pRoofHead = pRoof->pNext;
			}
			else
			{
				pOldRoof->pNext = pRoof->pNext;
			}
			// Delete memory assosiated with item
			DeleteStructureFromWorld( pRoof->pStructureData );
			FreeLevelNode( pRoof );
			guiLevelNodes--;

			return( TRUE );
		}

		pOldRoof = pRoof;
		pRoof = pRoof->pNext;

	}

	// Could not find it, return FALSE

	return( FALSE );

}


BOOLEAN RemoveRoofFromLevelNode( INT32 iMapIndex, LEVELNODE *pNode )
{
	if ( pNode == NULL )
		return( FALSE );

	LEVELNODE *pRoof = GetMapElement( iMapIndex ).pRoofHead;
	LEVELNODE *pOldRoof = NULL;
	while ( pRoof != NULL )
	{
		if ( pRoof == pNode )
		{
			if ( pOldRoof == NULL )
				GetMapElement( iMapIndex ).pRoofHead = pRoof->pNext;
			else
				pOldRoof->pNext = pRoof->pNext;

			DeleteStructureFromWorld( pRoof->pStructureData );
			FreeLevelNode( pRoof );
			guiLevelNodes--;
			return( TRUE );
		}

		pOldRoof = pRoof;
		pRoof = pRoof->pNext;
	}

	return( FALSE );
}


BOOLEAN TypeExistsInRoofLayer( INT32 iMapIndex, UINT32 fType, UINT16 *pusRoofIndex )
{
	LEVELNODE			*pRoof		= NULL;

	pRoof = GetMapElement( iMapIndex ).pRoofHead;

	return( TypeExistsInLevel( pRoof, fType, pusRoofIndex ) );
}


BOOLEAN TypeRangeExistsInRoofLayer( INT32 iMapIndex, UINT32 fStartType, UINT32 fEndType, UINT16 *pusRoofIndex )
{
	LEVELNODE	*pRoof		= NULL;
	LEVELNODE	*pOldRoof	= NULL;
	UINT32		fTileType;

	pRoof = GetMapElement( iMapIndex ).pRoofHead;

	// Look through all objects and Search for type

	while( pRoof != NULL )
	{
		if ( pRoof->usIndex != NO_TILE )
		{
			GetTileType( pRoof->usIndex, &fTileType );

			// Advance to next
			pOldRoof = pRoof;
			pRoof = pRoof->pNext;

			if ( fTileType >= fStartType && fTileType <= fEndType )
			{
				*pusRoofIndex = pOldRoof->usIndex;
				return( TRUE );
			}
		}
	}

	// Could not find it, return FALSE

	return( FALSE );

}


BOOLEAN IndexExistsInRoofLayer( INT32 sGridNo, UINT16 usIndex )
{
	LEVELNODE	*pRoof		= NULL;
	LEVELNODE	*pOldRoof	 = NULL;

	pRoof = GetMapElement( sGridNo ).pRoofHead;

	// Look through all objects and Search for type

	while( pRoof != NULL )
	{
		if ( pRoof->usIndex == usIndex )
		{
			return( TRUE );
		}

		pRoof = pRoof->pNext;
	}

	// Could not find it, return FALSE
	return( FALSE );
}





void SetAllRoofShadeLevels( INT32 iMapIndex, UINT8 ubShadeLevel )
{
	LEVELNODE	*pRoof		= NULL;

	pRoof = GetMapElement( iMapIndex ).pRoofHead;

	SetLevelShadeLevel( pRoof, ubShadeLevel );

}


void AdjustAllRoofShadeLevels( INT32 iMapIndex, INT8 bShadeDiff )
{
	LEVELNODE	*pRoof		= NULL;

	pRoof = GetMapElement( iMapIndex ).pRoofHead;

	AdjustLevelShadeLevel( pRoof, bShadeDiff );

}




BOOLEAN RemoveAllRoofsOfTypeRange( INT32 iMapIndex, UINT32 fStartType, UINT32 fEndType )
{
	LEVELNODE	*pRoof		= NULL;
	LEVELNODE	*pOldRoof	= NULL;
	UINT32		fTileType;
	BOOLEAN		fRetVal		= FALSE;

	pRoof = GetMapElement( iMapIndex ).pRoofHead;

	// Look through all Roofs and Search for type

	while( pRoof != NULL )
	{
		if ( pRoof->usIndex != NO_TILE )
		{
			GetTileType( pRoof->usIndex, &fTileType );

			// Advance to next
			pOldRoof = pRoof;
			pRoof = pRoof->pNext;

			if ( fTileType >= fStartType && fTileType <= fEndType )
			{
				// Remove Item
				RemoveRoof( iMapIndex, pOldRoof->usIndex );
				fRetVal = TRUE;
			}
		}
	}

	// Could not find it, return FALSE

	return fRetVal;
}

void RemoveRoofIndexFlagsFromTypeRange( INT32 iMapIndex, UINT32 fStartType, UINT32 fEndType, UINT32 uiFlags  )
{
	LEVELNODE	*pRoof		= NULL;
	LEVELNODE	*pOldRoof		= NULL;
	UINT32				fTileType;

	pRoof = GetMapElement( iMapIndex ).pRoofHead;

	// Look through all Roofs and Search for type

	while( pRoof != NULL )
	{

		if ( pRoof->usIndex != NO_TILE )
		{

			GetTileType( pRoof->usIndex, &fTileType );

			// Advance to next
			pOldRoof = pRoof;
			pRoof = pRoof->pNext;

			if ( fTileType >= fStartType && fTileType <= fEndType )
			{
				pOldRoof->uiFlags &= ( ~uiFlags );
			}

		}

	}

}

void SetRoofIndexFlagsFromTypeRange( INT32 iMapIndex, UINT32 fStartType, UINT32 fEndType, UINT32 uiFlags  )
{
	LEVELNODE	*pRoof		= NULL;
	LEVELNODE	*pOldRoof		= NULL;
	UINT32				fTileType;

	pRoof = GetMapElement( iMapIndex ).pRoofHead;

	// Look through all Roofs and Search for type

	while( pRoof != NULL )
	{

		if ( pRoof->usIndex != NO_TILE )
		{

			GetTileType( pRoof->usIndex, &fTileType );

			// Advance to next
			pOldRoof = pRoof;
			pRoof = pRoof->pNext;

			if ( fTileType >= fStartType && fTileType <= fEndType )
			{
				pOldRoof->uiFlags |= uiFlags;
			}

		}

	}

}


// OnRoof layer
// #################################################################

LEVELNODE *AddOnRoofToTail( INT32 iMapIndex, UINT16 usIndex )
{
	LEVELNODE			*pOnRoof				= NULL;
	LEVELNODE			*pNextOnRoof		= NULL;

	pOnRoof = GetMapElement( iMapIndex ).pOnRoofHead;

	// If we're at the head, set here
	if ( pOnRoof == NULL )
	{
		CHECKF( CreateLevelNode( &pOnRoof ) != FALSE );

		if ( usIndex < giNumberOfTiles )
		{
			if (gTileDatabase[usIndex].pDBStructureRef != NULL)
			{
				if (AddStructureToWorld( iMapIndex, 1, gTileDatabase[usIndex].pDBStructureRef, pOnRoof ) == FALSE)
				{
					FreeLevelNode( pOnRoof );
					guiLevelNodes--;
					return( FALSE );
				}
			}
		}
		pOnRoof->usIndex = usIndex;

		GetMapElement( iMapIndex ).pOnRoofHead = pOnRoof;

		ResetSpecificLayerOptimizing( TILES_DYNAMIC_ONROOF );
		return( pOnRoof );

	}
	else
	{
		while( pOnRoof != NULL )
		{

			if ( pOnRoof->pNext == NULL )
			{
				CHECKF( CreateLevelNode( &pNextOnRoof ) != FALSE );

				if ( usIndex < giNumberOfTiles )
				{
					if (gTileDatabase[usIndex].pDBStructureRef != NULL)
					{
						if (AddStructureToWorld( iMapIndex, 1, gTileDatabase[usIndex].pDBStructureRef, pNextOnRoof ) == FALSE)
						{
							FreeLevelNode( pNextOnRoof );
							guiLevelNodes--;
							return( NULL );
						}
					}
				}

				pOnRoof->pNext = pNextOnRoof;

				pNextOnRoof->pNext = NULL;
				pNextOnRoof->usIndex = usIndex;
				break;
			}

			pOnRoof = pOnRoof->pNext;

		}

	}

	ResetSpecificLayerOptimizing( TILES_DYNAMIC_ONROOF );
	return( pNextOnRoof );

}


BOOLEAN AddOnRoofToHead( INT32 iMapIndex, UINT16 usIndex )
{
	LEVELNODE							*pOnRoof					= NULL;
	LEVELNODE							*pNextOnRoof		= NULL;

	pOnRoof = GetMapElement( iMapIndex ).pOnRoofHead;

	CHECKF( CreateLevelNode( &pNextOnRoof ) != FALSE );
	if ( usIndex < giNumberOfTiles )
	{
		if (gTileDatabase[usIndex].pDBStructureRef != NULL)
		{
			if (AddStructureToWorld( iMapIndex, 1, gTileDatabase[usIndex].pDBStructureRef, pNextOnRoof ) == FALSE)
			{
				FreeLevelNode( pNextOnRoof );
				guiLevelNodes--;
				return( FALSE );
			}
		}
	}

	pNextOnRoof->pNext = pOnRoof;
	pNextOnRoof->usIndex = usIndex;


	// Set head
	GetMapElement( iMapIndex ).pOnRoofHead = pNextOnRoof;

	ResetSpecificLayerOptimizing( TILES_DYNAMIC_ONROOF );
	return( TRUE );

}


BOOLEAN RemoveOnRoof( INT32 iMapIndex, UINT16 usIndex )
{
	LEVELNODE	*pOnRoof		= NULL;
	LEVELNODE	*pOldOnRoof	= NULL;

	pOnRoof = GetMapElement( iMapIndex ).pOnRoofHead;

	// Look through all OnRoofs and remove index if found

	while( pOnRoof != NULL )
	{
		if ( pOnRoof->usIndex == usIndex )
		{
			// OK, set links
			// Check for head or tail
			if ( pOldOnRoof == NULL )
			{
				// It's the head
				GetMapElement( iMapIndex ).pOnRoofHead = pOnRoof->pNext;
			}
			else
			{
				pOldOnRoof->pNext = pOnRoof->pNext;
			}

			// REMOVE ONROOF!
			FreeLevelNode( pOnRoof );
			guiLevelNodes--;

			return( TRUE );
		}

		pOldOnRoof = pOnRoof;
		pOnRoof = pOnRoof->pNext;

	}

	// Could not find it, return FALSE

	return( FALSE );

}


BOOLEAN RemoveOnRoofFromLevelNode( INT32 iMapIndex, LEVELNODE *pNode )
{
	LEVELNODE	*pOnRoof		= NULL;
	LEVELNODE	*pOldOnRoof	= NULL;

	pOnRoof = GetMapElement( iMapIndex ).pOnRoofHead;

	// Look through all OnRoofs and remove index if found

	while( pOnRoof != NULL )
	{
		if ( pOnRoof == pNode )
		{
			// OK, set links
			// Check for head or tail
			if ( pOldOnRoof == NULL )
			{
				// It's the head
				GetMapElement( iMapIndex ).pOnRoofHead = pOnRoof->pNext;
			}
			else
			{
				pOldOnRoof->pNext = pOnRoof->pNext;
			}

			// REMOVE ONROOF!
			FreeLevelNode( pOnRoof );
			guiLevelNodes--;

			return( TRUE );
		}

		pOldOnRoof = pOnRoof;
		pOnRoof = pOnRoof->pNext;

	}

	// Could not find it, return FALSE

	return( FALSE );

}


BOOLEAN TypeExistsInOnRoofLayer( INT32 iMapIndex, UINT32 fType, UINT16 *pusOnRoofIndex )
{
	LEVELNODE			*pOnRoof		= NULL;

	pOnRoof = GetMapElement( iMapIndex ).pOnRoofHead;

	return( TypeExistsInLevel( pOnRoof, fType, pusOnRoofIndex ) );
}


void SetAllOnRoofShadeLevels( INT32 iMapIndex, UINT8 ubShadeLevel )
{
	LEVELNODE	*pOnRoof		= NULL;

	pOnRoof = GetMapElement( iMapIndex ).pOnRoofHead;

	SetLevelShadeLevel( pOnRoof, ubShadeLevel );

}


void AdjustAllOnRoofShadeLevels( INT32 iMapIndex, INT8 bShadeDiff )
{
	LEVELNODE	*pOnRoof		= NULL;

	pOnRoof = GetMapElement( iMapIndex ).pOnRoofHead;

	AdjustLevelShadeLevel( pOnRoof, bShadeDiff );

}




BOOLEAN RemoveAllOnRoofsOfTypeRange( INT32 iMapIndex, UINT32 fStartType, UINT32 fEndType )
{
	LEVELNODE	*pOnRoof		= NULL;
	LEVELNODE	*pOldOnRoof		= NULL;
	UINT32				fTileType;
	BOOLEAN fRetVal = FALSE;

	if( iMapIndex < 0 )
		return fRetVal;

	pOnRoof = GetMapElement( iMapIndex ).pOnRoofHead;

	// Look through all OnRoofs and Search for type

	while( pOnRoof != NULL )
	{

		if ( pOnRoof->usIndex != NO_TILE )
		{

			GetTileType( pOnRoof->usIndex, &fTileType );

			// Advance to next
			pOldOnRoof = pOnRoof;
			pOnRoof = pOnRoof->pNext;

			if ( fTileType >= fStartType && fTileType <= fEndType )
			{
				// Remove Item
				RemoveOnRoof( iMapIndex, pOldOnRoof->usIndex );
				fRetVal = TRUE;
			}

		}

	}
	return fRetVal;
}

void RemoveOnRoofIndexFlagsFromTypeRange(INT32 iMapIndex, UINT32 fStartType, UINT32 fEndType, UINT32 uiFlags)//dnl ch80 011213
{
	LEVELNODE *pOnRoof, *pOldOnRoof;
	UINT32 fTileType;

	pOnRoof = GetMapElement( iMapIndex ).pOnRoofHead;
	while(pOnRoof && pOnRoof->usIndex != NO_TILE)
	{
		GetTileType(pOnRoof->usIndex, &fTileType);
		pOldOnRoof = pOnRoof;
		pOnRoof = pOnRoof->pNext;
		if(fTileType >= fStartType && fTileType <= fEndType)
			pOldOnRoof->uiFlags &= (~uiFlags);
	}
}

void SetOnRoofIndexFlagsFromTypeRange(INT32 iMapIndex, UINT32 fStartType, UINT32 fEndType, UINT32 uiFlags)//dnl ch80 011213
{
	LEVELNODE *pOnRoof, *pOldOnRoof;
	UINT32 fTileType;

	pOnRoof = GetMapElement( iMapIndex ).pOnRoofHead;
	while(pOnRoof && pOnRoof->usIndex != NO_TILE)
	{
		GetTileType(pOnRoof->usIndex, &fTileType);
		pOldOnRoof = pOnRoof;
		pOnRoof = pOnRoof->pNext;
		if(fTileType >= fStartType && fTileType <= fEndType)
			pOldOnRoof->uiFlags |= uiFlags;
	}
}

// Topmost layer
// #################################################################

LEVELNODE  *AddTopmostToTail( INT32 iMapIndex, UINT16 usIndex )
{
	LEVELNODE	*pTopmost		= NULL;
	LEVELNODE	*pNextTopmost		= NULL;

	pTopmost = GetMapElement( iMapIndex ).pTopmostHead;

	// If we're at the head, set here
	if ( pTopmost == NULL )
	{
		CHECKN( CreateLevelNode( &pNextTopmost ) != FALSE );
		pNextTopmost->usIndex = usIndex;

		GetMapElement( iMapIndex ).pTopmostHead = pNextTopmost;

	}
	else
	{
		while( pTopmost != NULL )
		{

			if ( pTopmost->pNext == NULL )
			{
				CHECKN( CreateLevelNode( &pNextTopmost ) != FALSE );
				pTopmost->pNext = pNextTopmost;
				pNextTopmost->pNext = NULL;
				pNextTopmost->usIndex = usIndex;

				break;
			}

			pTopmost = pTopmost->pNext;

		}

	}

	ResetSpecificLayerOptimizing( TILES_DYNAMIC_TOPMOST );
	return( pNextTopmost );

}

BOOLEAN AddUIElem( INT32 iMapIndex, UINT16 usIndex, INT8	sRelativeX, INT8 sRelativeY, LEVELNODE **ppNewNode )
{
	LEVELNODE							*pTopmost		= NULL;

	pTopmost = AddTopmostToTail( iMapIndex, usIndex );

	CHECKF( pTopmost != NULL );

	// Set flags
	pTopmost->uiFlags		|= LEVELNODE_USERELPOS;
	pTopmost->sRelativeX = sRelativeX;
	pTopmost->sRelativeY = sRelativeY;

	if ( ppNewNode != NULL )
	{
		*ppNewNode = pTopmost;
	}

	ResetSpecificLayerOptimizing( TILES_DYNAMIC_TOPMOST );
	return( TRUE );
}


void RemoveUIElem( INT32 iMapIndex, UINT16 usIndex )
{
	RemoveTopmost( iMapIndex, usIndex );
}


BOOLEAN AddTopmostToHead( INT32 iMapIndex, UINT16 usIndex )
{
	LEVELNODE							*pTopmost		= NULL;
	LEVELNODE							*pNextTopmost		= NULL;

	pTopmost = GetMapElement( iMapIndex ).pTopmostHead;

	// Allocate head
	CHECKF( CreateLevelNode( &pNextTopmost ) != FALSE );
	pNextTopmost->pNext = pTopmost;
	pNextTopmost->usIndex = usIndex;

	// Set head
	GetMapElement( iMapIndex ).pTopmostHead = pNextTopmost;

	ResetSpecificLayerOptimizing( TILES_DYNAMIC_TOPMOST );
	return( TRUE );

}


BOOLEAN RemoveTopmost( INT32 iMapIndex, UINT16 usIndex )
{
	LEVELNODE	*pTopmost		= NULL;
	LEVELNODE *pOldTopmost		= NULL;

	pTopmost = GetMapElement( iMapIndex ).pTopmostHead;

	// Look through all topmosts and remove index if found

	while( pTopmost != NULL )
	{
		if ( pTopmost->usIndex == usIndex )
		{
			// OK, set links
			// Check for head or tail
			if ( pOldTopmost == NULL )
			{
				// It's the head
				GetMapElement( iMapIndex ).pTopmostHead = pTopmost->pNext;
			}
			else
			{
				pOldTopmost->pNext = pTopmost->pNext;
			}

			// Delete memory assosiated with item
			FreeLevelNode( pTopmost );
			guiLevelNodes--;

			return( TRUE );
		}

		pOldTopmost = pTopmost;
		pTopmost = pTopmost->pNext;

	}

	// Could not find it, return FALSE

	return( FALSE );

}


BOOLEAN RemoveTopmostFromLevelNode( INT32 iMapIndex, LEVELNODE *pNode )
{
	LEVELNODE	*pTopmost		= NULL;
	LEVELNODE *pOldTopmost		= NULL;
	UINT16		usIndex;

	usIndex = pNode->usIndex;

	pTopmost = GetMapElement( iMapIndex ).pTopmostHead;

	// Look through all topmosts and remove index if found

	while( pTopmost != NULL )
	{
		if ( pTopmost == pNode )
		{
			// OK, set links
			// Check for head or tail
			if ( pOldTopmost == NULL )
			{
				// It's the head
				GetMapElement( iMapIndex ).pTopmostHead = pTopmost->pNext;
			}
			else
			{
				pOldTopmost->pNext = pTopmost->pNext;
			}

			// Delete memory assosiated with item
			FreeLevelNode( pTopmost );
			guiLevelNodes--;

			return( TRUE );
		}

		pOldTopmost = pTopmost;
		pTopmost = pTopmost->pNext;

	}

	// Could not find it, return FALSE

	return( FALSE );

}


BOOLEAN RemoveAllTopmostsOfTypeRange( INT32 iMapIndex, UINT32 fStartType, UINT32 fEndType )
{
	LEVELNODE	*pTopmost		= NULL;
	LEVELNODE	*pOldTopmost		= NULL;
	UINT32				fTileType;
	BOOLEAN fRetVal = FALSE;

	pTopmost = GetMapElement( iMapIndex ).pTopmostHead;

	// Look through all topmosts and Search for type

	while( pTopmost != NULL )
	{
		// Advance to next
		pOldTopmost = pTopmost;
		pTopmost = pTopmost->pNext;

		if ( pOldTopmost->usIndex != NO_TILE && pOldTopmost->usIndex < giNumberOfTiles )
		{
			GetTileType( pOldTopmost->usIndex, &fTileType );

			if ( fTileType >= fStartType && fTileType <= fEndType )
			{
				// Remove Item
				RemoveTopmost( iMapIndex, pOldTopmost->usIndex );
				fRetVal = TRUE;
			}

		}

	}
	return fRetVal;
}

BOOLEAN TypeExistsInTopmostLayer( INT32 iMapIndex, UINT32 fType, UINT16 *pusTopmostIndex )
{
	LEVELNODE			*pTopmost		= NULL;

	pTopmost = GetMapElement( iMapIndex ).pTopmostHead;

	return( TypeExistsInLevel( pTopmost, fType, pusTopmostIndex ) );
}


void SetTopmostFlags( INT32 iMapIndex, UINT32 uiFlags, UINT16 usIndex )
{
	LEVELNODE			*pTopmost		= NULL;

	pTopmost = GetMapElement( iMapIndex ).pTopmostHead;

	SetIndexLevelNodeFlags( pTopmost, uiFlags, usIndex );
}

void RemoveTopmostFlags( INT32 iMapIndex, UINT32 uiFlags, UINT16 usIndex )
{
	LEVELNODE			*pTopmost		= NULL;

	pTopmost = GetMapElement( iMapIndex ).pTopmostHead;

	RemoveIndexLevelNodeFlags( pTopmost, uiFlags, usIndex );
}


BOOLEAN SetMapElementShadeLevel( INT32 uiMapIndex, UINT8 ubShadeLevel )
{
	SetAllLandShadeLevels( uiMapIndex, ubShadeLevel );
	SetAllObjectShadeLevels( uiMapIndex, ubShadeLevel );
	SetAllStructShadeLevels( uiMapIndex, ubShadeLevel );

	return( TRUE );
}


BOOLEAN IsHeigherLevel( INT32 sGridNo )
{
	STRUCTURE * pStructure;

	pStructure = FindStructure( sGridNo, STRUCTURE_NORMAL_ROOF );

	if ( pStructure != NULL )
	{
		return( TRUE );
	}

	return( FALSE );
}

BOOLEAN IsLowerLevel( INT32 sGridNo )
{
	STRUCTURE * pStructure;

	pStructure = FindStructure( sGridNo, STRUCTURE_NORMAL_ROOF );

	if ( pStructure == NULL )
	{
		return( TRUE );
	}

	return( FALSE );
}

BOOLEAN IsRoofVisible( INT32 sMapPos )
{
	STRUCTURE * pStructure;

	if ( !gfBasement )
	{
		pStructure = FindStructure( sMapPos, STRUCTURE_ROOF );

		if ( pStructure != NULL )
		{
			if ( !( GetMapElement( sMapPos ).uiFlags & MAPELEMENT_REVEALED ) )
			{
				return( TRUE );
			}
		}
	}
	else
	{
		//if ( InARoom( sMapPos, &ubRoom ) )
		{
			//if ( !( GetMapElement( sMapPos ).uiFlags & MAPELEMENT_REVEALED ) )
			{
				return( TRUE );
			}
		}
	}

	return( FALSE );
}

BOOLEAN IsRoofVisible2( INT32 sMapPos )
{
	STRUCTURE * pStructure;

	if ( !gfBasement )
	{
		pStructure = FindStructure( sMapPos, STRUCTURE_ROOF );

		if ( pStructure != NULL )
		{
			if ( !( GetMapElement( sMapPos ).uiFlags & MAPELEMENT_REVEALED ) )
			{
				return( TRUE );
			}
		}
	}
	else
	{
		//if ( InARoom( sMapPos, &ubRoom ) )
		{
			if ( !( GetMapElement( sMapPos ).uiFlags & MAPELEMENT_REVEALED ) )
			{
				return( TRUE );
			}
		}
	}

	return( FALSE );
}


SoldierID WhoIsThere2( INT32 sGridNo, INT8 bLevel )
{
	STRUCTURE * pStructure;

	if ( !GridNoOnVisibleWorldTile( sGridNo ) )
	{
		return( NOBODY );
	}


	if ( GetMapElement( sGridNo ).pStructureHead != NULL )
	{

		pStructure = GetMapElement( sGridNo ).pStructureHead;

		while ( pStructure )
		{
			TacticalActor* soldier =
				GetJa2SoldierRepository().resolve(
					pStructure->usStructureID);
			// person must either have their pSoldier->sGridNo here or be non-passable
			if ( (pStructure->fFlags & STRUCTURE_PERSON) &&
				soldier &&
				( !(pStructure->fFlags & STRUCTURE_PASSABLE) ||
					soldier->position().gridNo() == sGridNo) )
			{
				if ( ( bLevel == 0 && pStructure->sCubeOffset == 0 ) || (bLevel > 0 && pStructure->sCubeOffset > 0) )
				{
					// found a person, on the right level!
					// structure ID and merc ID are identical for merc structures
					return( pStructure->usStructureID );
				}
			}
			pStructure = pStructure->pNext;
		}

	}

	return( NOBODY );
}

UINT8	GetTerrainType( INT32 sGridNo )
{
	return( GetMapElement( sGridNo ).ubTerrainID );
/*
	LEVELNODE	*pNode;


	// Check if we have anything in object layer which has a terrain modifier
	pNode = GetMapElement( sGridNo ).pObjectHead;

	if ( pNode != NULL )
	{
		if ( gTileDatabase[ pNode->usIndex ].ubTerrainID != NO_TERRAIN )
		{
			return( gTileDatabase[ pNode->usIndex ].ubTerrainID );
		}
	}

	// Now try terrain!
	pNode = GetMapElement( sGridNo ).pLandHead;

	return( gTileDatabase[ pNode->usIndex ].ubTerrainID );
*/
}

BOOLEAN Water( INT32 sGridNo, BOOLEAN bLevel )
{
	MAP_ELEMENT *			pMapElement;

	if( TileIsOutOfBounds( sGridNo ) )
	{
		return( FALSE );
	}

	// sevenfm: check bridge
	if( bLevel )
	{
		return FALSE;
	}

	pMapElement = &(GetMapElement( sGridNo ));
	if ( TERRAIN_IS_WATER( pMapElement->ubTerrainID) )
	{
		// check for a bridge!  otherwise...
		return( TRUE );
	}
	else
	{
		return( FALSE );
	}
}

BOOLEAN DeepWater( INT32 sGridNo, BOOLEAN bLevel )
{
	MAP_ELEMENT *			pMapElement;

	if( TileIsOutOfBounds( sGridNo ) )
	{
		return( FALSE );
	}

	// sevenfm: check bridge
	if( bLevel )
	{
		return FALSE;
	}

	pMapElement = &(GetMapElement( sGridNo ));

	if (TERRAIN_IS_DEEP_WATER( pMapElement->ubTerrainID) )
	{
		// check for a bridge!  otherwise...
		return( TRUE );
	}
	else
	{
		return( FALSE );
	}
}

BOOLEAN WaterTooDeepForAttacks( INT32 sGridNo, BOOLEAN bLevel ) 
{
	return( DeepWater( sGridNo, bLevel ) );
}

void SetStructAframeFlags( INT32 iMapIndex, UINT32 uiFlags  )
{
	LEVELNODE	*pStruct		= NULL;
	LEVELNODE	*pOldStruct		= NULL;
	UINT32				uiTileFlags;

	pStruct = GetMapElement( iMapIndex ).pRoofHead;

	// Look through all Roofs and Search for type
	while( pStruct != NULL )
	{

		if ( pStruct->usIndex != NO_TILE )
		{

			GetTileFlags( pStruct->usIndex, &uiTileFlags );

			// Advance to next
			pOldStruct = pStruct;
			pStruct = pStruct->pNext;

			if ( uiTileFlags & AFRAME_TILE )
			{
				pOldStruct->uiFlags |= uiFlags;
			}

		}

	}

}

void RemoveStructAframeFlags( INT32 iMapIndex, UINT32 uiFlags  )
{
	LEVELNODE	*pStruct		= NULL;
	LEVELNODE	*pOldStruct		= NULL;
	UINT32				uiTileFlags;

	pStruct = GetMapElement( iMapIndex ).pRoofHead;

	// Look through all Roofs and Search for type
	while( pStruct != NULL )
	{

		if ( pStruct->usIndex != NO_TILE )
		{

			GetTileFlags( pStruct->usIndex, &uiTileFlags );

			// Advance to next
			pOldStruct = pStruct;
			pStruct = pStruct->pNext;

			if ( uiTileFlags & AFRAME_TILE )
			{
				pOldStruct->uiFlags &= ( ~uiFlags );
			}

		}

	}

}

LEVELNODE * FindLevelNodeBasedOnStructure( INT32 sGridNo, STRUCTURE * pStructure )
{
	LEVELNODE *				pLevelNode;

	//ATE: First look on the struct layer.....
	pLevelNode = GetMapElement( sGridNo ).pStructHead;
	while( pLevelNode != NULL )
	{
		if (pLevelNode->pStructureData == pStructure)
		{
			return( pLevelNode );
		}
		pLevelNode = pLevelNode->pNext;
	}

	// Next the roof layer....
	pLevelNode = GetMapElement( sGridNo ).pRoofHead;
	while( pLevelNode != NULL )
	{
		if (pLevelNode->pStructureData == pStructure)
		{
			return( pLevelNode );
		}
		pLevelNode = pLevelNode->pNext;
	}

	// Then the object layer....
	pLevelNode = GetMapElement( sGridNo ).pObjectHead;
	while( pLevelNode != NULL )
	{
		if (pLevelNode->pStructureData == pStructure)
		{
			return( pLevelNode );
		}
		pLevelNode = pLevelNode->pNext;
	}

	// Finally the onroof layer....
	pLevelNode = GetMapElement( sGridNo ).pOnRoofHead;
	while( pLevelNode != NULL )
	{
		if (pLevelNode->pStructureData == pStructure)
		{
			return( pLevelNode );
		}
		pLevelNode = pLevelNode->pNext;
	}

	// WANNE: Removed the assertion, because it can happen on custom maps.
	// It is not a big deal, if the node cannot be found.
	// Assert here if it cannot be found....
	//AssertMsg( 0, "FindLevelNodeBasedOnStruct failed.");

	return( NULL );
}

// WANNE: Old JA2 vanilla version to find the shadow tile
/*
LEVELNODE * FindShadow( INT32 sGridNo, UINT16 usStructIndex )
{
	LEVELNODE *				pLevelNode;
	UINT16						usShadowIndex;

	if (usStructIndex < FIRSTOSTRUCT1 || usStructIndex >= FIRSTSHADOW1)
	{
		return( NULL );
	}

	usShadowIndex = usStructIndex - FIRSTOSTRUCT1 + FIRSTSHADOW1;

	pLevelNode = GetMapElement( sGridNo ).pShadowHead;
	while( pLevelNode != NULL )
	{
		if (pLevelNode->usIndex == usShadowIndex)
		{
			break;
		}
		pLevelNode = pLevelNode->pNext;
	}
	return( pLevelNode );
}
*/

// WANNE: Improved v1.13 version to find the shadow tile. (by Realist)
// This should fix the bug, finding and swapping shadows when swapping structures
// e.g: When curring a fence tile, the shadow tile was not swapped. Now it should be fixed.
LEVELNODE* FindShadow(INT32 sGridNo, UINT16 usStructIndex)
{
	TILE_ELEMENT const * const te = &gTileDatabase[usStructIndex];
	if (te->uiFlags & HAS_SHADOW_BUDDY && te->sBuddyNum != -1)
	{
		LEVELNODE* pLevelNode;
		for (pLevelNode = GetMapElement( sGridNo ).pShadowHead; pLevelNode != NULL; pLevelNode = pLevelNode->pNext)
		{
			if (pLevelNode->usIndex == te->sBuddyNum)
			{
				return pLevelNode;
			}
		}
	}
	return NULL;
}


void WorldHideTrees()
{
	LEVELNODE *pNode;
	BOOLEAN fRerender = FALSE;
	UINT32	fTileFlags;
	INT32 cnt;

	for (cnt = 0; cnt < WORLD_MAX; cnt++)
	{
		pNode = GetMapElement( cnt ).pStructHead;
		while (pNode != NULL)
		{
			GetTileFlags(pNode->usIndex, &fTileFlags);

			if (fTileFlags & FULL3D_TILE)
			{
				if (!(pNode->uiFlags & LEVELNODE_REVEALTREES))
				{
					pNode->uiFlags |= (LEVELNODE_REVEALTREES);
				}

				fRerender = TRUE;
			}
			pNode = pNode->pNext;
		}
	}

	SetRenderFlags(RENDER_FLAG_FULL);
}


void WorldShowTrees()
{
	LEVELNODE *pNode;
	BOOLEAN fRerender = FALSE;
	UINT32	fTileFlags;
	INT32 cnt;

	for (cnt = 0; cnt < WORLD_MAX; cnt++)
	{
		pNode = GetMapElement( cnt ).pStructHead;
		while (pNode != NULL)
		{
			GetTileFlags(pNode->usIndex, &fTileFlags);

			if (fTileFlags & FULL3D_TILE)
			{

				if ((pNode->uiFlags & LEVELNODE_REVEALTREES))
				{
					pNode->uiFlags &= (~(LEVELNODE_REVEALTREES));
				}

				fRerender = TRUE;
			}
			pNode = pNode->pNext;
		}
	}

	// sevenfm: also update smart tree tops
	if (gGameSettings.fOptions[TOPTION_SMART_TREE_TOPS])
		UpdateTreeVisibility();

	SetRenderFlags(RENDER_FLAG_FULL);
}

void UpdateTreeVisibility()
{
	if (!gGameSettings.fOptions[TOPTION_SMART_TREE_TOPS] || !gGameSettings.fOptions[TOPTION_TOGGLE_TREE_TOPS])
		return;

	LEVELNODE *pNode;
	BOOLEAN fRerender = FALSE;
	BOOLEAN fHidden = FALSE;
	UINT32	fTileFlags;
	INT32 cnt;

	TacticalActor *pOpponent;
	STRUCTURE *pStructureData;
	INT32 sSpot;
	BOOLEAN fHideTree;
	INT32 usMouseSpot;

	//Get the gridno the cursor is at
	GetMouseMapPos(&usMouseSpot);

	// show all trees except trees near visible soldiers
	for (cnt = 0; cnt < WORLD_MAX; cnt++)
	{
		pNode = GetMapElement( cnt ).pStructHead;

		while (pNode != NULL)
		{
			GetTileFlags(pNode->usIndex, &fTileFlags);

			if (fTileFlags & FULL3D_TILE)
			{
				pStructureData = pNode->pStructureData;

				if (pStructureData)
					sSpot = pNode->pStructureData->sGridNo;
					//sSpot = pNode->pStructureData->sBaseGridNo;
				else
					sSpot = NOWHERE;

				if (!TileIsOutOfBounds(sSpot))
				{
					fHideTree = FALSE;

					// check trees near cursor position
					if (!TileIsOutOfBounds(usMouseSpot) &&
						(PythSpacesAway(sSpot, usMouseSpot) <= 2 && AIDirection(sSpot, usMouseSpot) == 0 ||
						PythSpacesAway(sSpot, usMouseSpot) <= 6 && AIDirection(sSpot, usMouseSpot) == 7 ||
						PythSpacesAway(sSpot, usMouseSpot) <= 2 && AIDirection(sSpot, usMouseSpot) == 6))
					{
						fHideTree = TRUE;
					}

					// find visible soldier near spot
					if (!TileIsOutOfBounds(sSpot) && !fHideTree)
					{
						for (UINT16 uiLoop = 0; uiLoop < Ja2ActiveTacticalActorSlotCount(); uiLoop++)
						{
							pOpponent = ResolveJa2ActiveTacticalActorSlot(uiLoop);

							if (pOpponent &&
								pOpponent->awareness().visibility() != -1 &&
								!TileIsOutOfBounds(pOpponent->position().gridNo()) &&
								(PythSpacesAway(sSpot, pOpponent->position().gridNo()) <= 2 && AIDirection(sSpot, pOpponent->position().gridNo()) == 0 ||
								PythSpacesAway(sSpot, pOpponent->position().gridNo()) <= 6 && AIDirection(sSpot, pOpponent->position().gridNo()) == 7 ||
								PythSpacesAway(sSpot, pOpponent->position().gridNo()) <= 2 && AIDirection(sSpot, pOpponent->position().gridNo()) == 6))
							{
								fHideTree = TRUE;
								break;
							}
						}
					}

					if (fHideTree)
					{
						if (!(pNode->uiFlags & LEVELNODE_REVEALTREES))
						{
							pNode->uiFlags |= (LEVELNODE_REVEALTREES);
							fRerender = TRUE;
							fHidden = TRUE;
						}
					}
					else
					{
						if ((pNode->uiFlags & LEVELNODE_REVEALTREES))
						{
							pNode->uiFlags &= ~(LEVELNODE_REVEALTREES);
							fRerender = TRUE;
						}
					}
				}
			}

			pNode = pNode->pNext;
		}
	}

	if (fRerender)
	{
		SetRenderFlags(RENDER_FLAG_FULL);
		if (fHidden)
		{
			gTacticalStatus.uiFlags |= NOHIDE_REDUNDENCY;
			//gTacticalStatus.uiFlags &= (~NOHIDE_REDUNDENCY);
			InvalidateWorldRedundency();
		}
	}
}


void SetWorldFlagsFromNewNode( INT32 sGridNo, UINT16 usIndex )
{

}

void RemoveWorldFlagsFromNewNode( INT32 sGridNo, UINT16 usIndex )
{

}


void SetWallLevelnodeFlags( INT32 sGridNo, UINT32 uiFlags )
{
	LEVELNODE	*pStruct		= NULL;

	pStruct = GetMapElement( sGridNo ).pStructHead;

	// Look through all objects and Search for type

	while( pStruct != NULL )
	{

		if ( pStruct->pStructureData != NULL )
		{
			// See if we are a wall!
			if ( pStruct->pStructureData->fFlags & STRUCTURE_WALLSTUFF )
			{
				pStruct->uiFlags |= uiFlags;
			}
		}
		// Advance to next
		pStruct = pStruct->pNext;

	}
}

void RemoveWallLevelnodeFlags( INT32 sGridNo, UINT32 uiFlags )
{
	LEVELNODE	*pStruct		= NULL;

	pStruct = GetMapElement( sGridNo ).pStructHead;

	// Look through all objects and Search for type

	while( pStruct != NULL )
	{
		if ( pStruct->pStructureData != NULL )
		{
			// See if we are a wall!
			if ( pStruct->pStructureData->fFlags & STRUCTURE_WALLSTUFF )
			{
				pStruct->uiFlags &= (~uiFlags);
			}
		}
		// Advance to next
		pStruct = pStruct->pNext;

	}
}



void SetTreeTopStateForMap()
{
	if ( !gGameSettings.fOptions[ TOPTION_TOGGLE_TREE_TOPS ] )
	{
		WorldHideTrees( );
		gTacticalStatus.uiFlags |= NOHIDE_REDUNDENCY;
	}
	else
	{
		WorldShowTrees( );
		gTacticalStatus.uiFlags &= (~NOHIDE_REDUNDENCY);
	}

	// FOR THE NEXT RENDER LOOP, RE-EVALUATE REDUNDENT TILES
	InvalidateWorldRedundency( );
}



//--------------------legion 2 Jazz---------------------------------------------------------------
BOOLEAN IsOknoLevel( INT32 sGridNo )
{
	STRUCTURE * pStructure;

	pStructure = FindStructure( sGridNo, STRUCTURE_WALLNWINDOW );

	if ( pStructure != NULL && !( pStructure->fFlags & STRUCTURE_OPEN ))
	{
		return( TRUE );
	}

	return( FALSE );

}

BOOLEAN IsLegionLevel( INT32 sGridNo )
{
	STRUCTURE * pStructure;

	pStructure = FindStructure( sGridNo, STRUCTURE_FENCE );

	if ( pStructure != NULL )//&& !( pStructure->fFlags & STRUCTURE_OPEN ))
	{
		return( TRUE );
	}

	return( FALSE );

}
//-------------------------------------------------------------------

// sevenfm: check adjacent tiles
BOOLEAN FindNotDeepWaterNearby(INT32 sSpot, BOOLEAN bLevel)
{
	UINT8	ubMovementCost;
	INT32	sTempGridNo;
	UINT8	ubDirection;

	// check adjacent reachable tiles
	for (ubDirection = 0; ubDirection < NUM_WORLD_DIRECTIONS; ubDirection++)
	{
		sTempGridNo = NewGridNo(sSpot, DirectionInc(ubDirection));
		ubMovementCost = gubWorldMovementCosts[sTempGridNo][ubDirection][bLevel];

		if (ubMovementCost < TRAVELCOST_BLOCKED &&
			!DeepWater(sTempGridNo, bLevel))
		{
			return(TRUE);
		}
	}

	return FALSE;
}

BOOLEAN FindNotWaterNearby(INT32 sSpot, BOOLEAN bLevel)
{
	UINT8	ubMovementCost;
	INT32	sTempGridNo;
	UINT8	ubDirection;

	// check adjacent reachable tiles
	for (ubDirection = 0; ubDirection < NUM_WORLD_DIRECTIONS; ubDirection++)
	{
		sTempGridNo = NewGridNo(sSpot, DirectionInc(ubDirection));
		ubMovementCost = gubWorldMovementCosts[sTempGridNo][ubDirection][bLevel];

		if (ubMovementCost < TRAVELCOST_BLOCKED &&
			!Water(sTempGridNo, bLevel))
		{
			return(TRUE);
		}
	}

	return FALSE;
}
