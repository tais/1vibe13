#include "TacticalActorMobility.h"
#include "TacticalActorTurnBudget.h"
#include "TacticalActorEquipment.h"
/*
	Filename		:		pathai.c
	Author			:		Ray E. Bornert II
	Date			:		1992-MAR-15

	Skip list additions
	Author			:		Chris Camfield
	Date			:		1997-NOV
*/
	#include <stdio.h>
#include "TacticalActorModifiers.h"
#include "TacticalWorldAdapter.h"
#include "SoldierRepository.h"
	#include "TacticalActor.h"
	#include "TacticalActorPredicates.h"
	#include "TacticalActorSkills.h"
	#include "TacticalActorStateFlags.h"
	#include "Soldier Profile Constants.h"
	#include "Grid Direction.h"
#include "TacticalActorDragging.h"
#include "TacticalEntityHost.h"
	#include "stdlib.h"
	#include "DEBUG.H"
	#include "MemMan.h"
	#include "Overhead Types.h"
	#include "Animation Data.h"
	#include "Animation Control.h"
	#include "Interface.h"
	#include "input.h"
	#include "english.h"
	#include "worlddef.h"
	#include "worldman.h"
	#include "PATHAI.H"
	#include "Points.h"
	#include "Handle Items.h"
	#include "ai.h"
	#include "random.h"
	#include "message.h"
	#include "Structure Wrap.h"
	#include "Keys.h"
	#include "GameSettings.h"
	#include "Buildings.h"
	#include "Soldier macros.h"
	#include "AIInternals.h"
	#include "Rotting Corpses.h"
	#include "connect.h"
#include "LOS.h"  //ddd
#include "BinaryHeap.hpp"
#include "opplist.h"
#include "Weapons.h"
#include <new>
#include <thread>
#include <vector>
#include <Engine/Core/SimulationRandom.h>
#include "Overhead.h"
#include "Soldier Add.h"

namespace
{
RandomSource* moveAdmissionRandom = nullptr;
std::thread::id pathAiOwnerThread;
}


//forward declarations of common classes to eliminate includes
class OBJECTTYPE;
class TacticalActor;

extern BOOLEAN gubWorldTileInLight[MAX_ALLOWED_WORLD_MAX];
extern BOOLEAN gubIsCorpseThere[MAX_ALLOWED_WORLD_MAX];
extern INT32 gubMerkCanSeeThisTile[MAX_ALLOWED_WORLD_MAX];
//#include "dnlprocesstalk.h"//dnl???

extern UINT16 gubAnimSurfaceIndex[ TOTALBODYTYPES ][ NUMANIMATIONSTATES ];

// sevenfm:
extern BOOLEAN InGas( TacticalActor *pSoldier, INT32 sGridNo );
extern BOOLEAN InGasSpot(TacticalActor *pSoldier, INT32 sGridNo, INT8 bLevel);

//extern UINT8 gubDiagCost[20];
// skiplist has extra level of pointers every 4 elements, so a level 5is optimized for
// 4 to the power of 5 elements, or 2 to the power of 10, 1024

//#define PATHAI_VISIBLE_DEBUG

//#define PATHAI_SKIPLIST_DEBUG

#ifdef PATHAI_VISIBLE_DEBUG
	#include "video.h"

//extern INT16 gsCoverValue[WORLD_MAX];
extern INT16 * gsCoverValue;
	BOOLEAN gfDisplayCoverValues = TRUE;
	BOOLEAN gfDrawPathPoints = TRUE;
#endif

BOOLEAN gfPlotPathToExitGrid = FALSE;
BOOLEAN gfRecalculatingExistingPathCost = FALSE;
UINT8 gubGlobalPathFlags = 0;
UINT8 gubBuildingInfoToSet;
INT32 iMaxSkipListLevel = MAX_SKIPLIST_LEVEL;
INT32 iMaxTrailTree = MAX_TRAIL_TREE;
INT32 iMaxPathQ = MAX_PATHQ;
UINT8 gfPlotPathEndDirection;

extern BOOLEAN gfGeneratingMapEdgepoints;

#define VEHICLE

//#define TRAILCELLTYPE UINT16 //Lalien: moved to pathai.h

// OLD PATHAI STUFF
/////////////////////////////////////////////////
//dnl ch50 071009
struct path_s
{
	INT32					iLocation;
	INT32					sPathNdx;
	struct path_s*			pNext[ABSMAX_SKIPLIST_LEVEL];
	TRAILCELLTYPE			usCostSoFar;
	TRAILCELLTYPE			usCostToGo;
	TRAILCELLTYPE			usTotalCost;
	INT16					ubTotalAPCost;
	INT8					bLevel;
	UINT8					ubLegDistance;
};

typedef struct path_s path_t;

struct trail_s
{
	INT32 nextLink;
	INT8	stepDir;
	INT8	fFlags;
	INT32 sGridNo;
};
typedef struct trail_s trail_t;

enum
{
	STEP_BACKWARDS = 0x01,
} TrailFlags;

#define EASYWATERCOST	TRAVELCOST_FLAT / 2
#define ISWATER(t)	(((t)==TRAVELCOST_KNEEDEEP) || ((t)==TRAVELCOST_DEEPWATER))
#define NOPASS (TRAVELCOST_BLOCKED)
//#define VEINCOST TRAVELCOST_FLAT	 //actual cost for bridges and doors and such
//#define ISVEIN(v) ((v==TRAVELCOST_VEINMID) || (v==TRAVELCOST_VEINEND))

static path_t * pathQ;
static UINT16	gusPathShown,gusAPtsToMove;
static INT32	queRequests;
static INT32	iSkipListSize;
static INT32	iClosedListSize;
static INT8		bSkipListLevel;
static INT32	iSkipListLevelLimit[ABSMAX_SKIPLIST_LEVEL] = { 0, 4, 16, 64, 256, 1024, 4192, 16384, 65536, 262144 };//dnl ch50 071009

#define ESTIMATE0	((dx>dy) ?		(dx)		:		(dy))
#define ESTIMATE1	((dx<dy) ? ((dx*14)/10+dy) : ((dy*14)/10+dx) )
#define ESTIMATE2	FLATCOST*( (dx<dy) ? ((dx*14)/10+dy) : ((dy*14)/10+dx) )
#define ESTIMATEn	((int)(FLATCOST*sqrt(dx*dx+dy*dy)))
#define ESTIMATEC ( ( (dx<dy) ? (TRAVELCOST_BUMPY * (dx * 14 + dy * 10) / 10) : ( TRAVELCOST_BUMPY * (dy * 14 + dx * 10) / 10 ) ) )
//#define ESTIMATEC (((dx<dy) ? ( (TRAVELCOST_FLAT * dx * 14) / 10 + dy) : (TRAVELCOST_FLAT * dy * 14 ) / 10 + dx) ) )
#define ESTIMATE ESTIMATEC

#define MAXCOST (16384)//(9990)
//#define MAXCOST (255)
//#define TOTALCOST( pCurrPtr ) (pCurrPtr->usCostSoFar + pCurrPtr->usCostToGo)
#define TOTALCOST( ptr ) (ptr->usTotalCost)
#define XLOC(a) (a%WORLD_COLS)
#define YLOC(a) (a/WORLD_COLS)
//#define LEGDISTANCE(a,b) ( abs( XLOC(b)-XLOC(a) ) + abs( YLOC(b)-YLOC(a) ) )
#define LEGDISTANCE( x1, y1, x2, y2 ) ( abs( x2 - x1 ) + abs( y2 - y1 ) )
//#define FARTHER(ndx,NDX) ( LEGDISTANCE( ndx->sLocation,sDestination) > LEGDISTANCE(NDX->sLocation,sDestination) )
#define FARTHER(ndx,NDX) ( ndx->ubLegDistance > NDX->ubLegDistance )

#define SETLOC( str, loc ) \
{\
	(str).iLocation = loc;\
}

static TRAILCELLTYPE * trailCost;
static UINT8 * trailCostUsed;
static UINT8 gubGlobalPathCount = 0;
static trail_t * trailTree;

static INT32 trailTreeNdx = 0;//dnl ch50 071009

#define QHEADNDX (0)
#define QPOOLNDX (iMaxPathQ-1)

static path_t * pQueueHead;
static path_t * pClosedHead;


#define pathQNotEmpty (pQueueHead->pNext[0] != NULL)
#define pathFound (pQueueHead->pNext[0]->iLocation == iDestination)
#define pathNotYetFound (!pathFound)

// Note, the closed list is maintained as a doubly-linked list;
// it's a regular queue, essentially, as we always add to the end
// and remove from the front

// pNext[0] is used for the next pointers
// and pNext[1] is used for prev pointers

/*
#define ClosedListAdd( pNew ) \
{\
	pNew->pNext[0] = pClosedHead;\
	pNew->pNext[1] = pClosedHead->pNext[1];\
	pClosedHead->pNext[1]->pNext[0] = pNew;\
	pClosedHead->pNext[1] = pNew;\
	pNew->iLocation = -1;\
	iClosedListSize++;\
}

#define ClosedListGet( pNew )\
{\
	if (queRequests<QPOOLNDX)\
	{\
		pNew = pathQ + (queRequests);\
		queRequests++;\
		memset( pNew->pNext, 0, sizeof( path_t *) * ABSMAX_SKIPLIST_LEVEL );\
		pNew->position().level() = RandomSkipListLevel();\
	}\
	else if (iClosedListSize > 0)\
	{\
		pNew = pClosedHead->pNext[0];\
		pNew->pNext[1]->pNext[0] = pNew->pNext[0];\
		pNew->pNext[0]->pNext[1] = pNew->pNext[1];\
		iClosedListSize--;\
		queRequests++;\
		memset( pNew->pNext, 0, sizeof( path_t *) * ABSMAX_SKIPLIST_LEVEL );\
		pNew->position().level() = RandomSkipListLevel();\
	}\
	else\
	{\
		pNew = NULL;\
	}\
}
*/

// experiment 1, seemed to fail
#define ClosedListAdd( pNew ) \
{\
	pNew->pNext[0] = pClosedHead->pNext[0];\
	pClosedHead->pNext[0] = pNew;\
	pNew->iLocation = -1;\
	iClosedListSize++;\
}

#define ClosedListGet( pNew )\
{\
	if (queRequests<QPOOLNDX)\
	{\
		pNew = pathQ + (queRequests);\
		queRequests++;\
		pNew->position().level() = RandomSkipListLevel();\
	}\
	else if (iClosedListSize > 0)\
	{\
		pNew = pClosedHead->pNext[0];\
		pClosedHead->pNext[0] = pNew->pNext[0];\
		iClosedListSize--;\
		queRequests++;\
		memset( pNew->pNext, 0, sizeof( path_t *) * ABSMAX_SKIPLIST_LEVEL );\
		pNew->position().level() = RandomSkipListLevel();\
	}\
	else\
	{\
		pNew = NULL;\
	}\
}

/*
#define ClosedListAdd( pNew ) \
{\
	pNew->pNext[0] = pClosedHead;\
	pNew->pNext[1] = pClosedHead->pNext[1];\
	pClosedHead->pNext[1]->pNext[0] = pNew;\
	pClosedHead->pNext[1] = pNew;\
	pNew->iLocation = -1;\
	iClosedListSize++;\
}

#define ClosedListGet( pNew )\
{\
	if (queRequests<QPOOLNDX)\
	{\
		pNew = pathQ + (queRequests);\
		queRequests++;\
		memset( pNew->pNext, 0, sizeof( path_t *) * ABSMAX_SKIPLIST_LEVEL );\
		pNew->position().level() = RandomSkipListLevel();\
	}\
	else if (iClosedListSize > 0)\
	{\
		pNew = pClosedHead->pNext[0];\
		pNew->pNext[1]->pNext[0] = pNew->pNext[0];\
		pNew->pNext[0]->pNext[1] = pNew->pNext[1];\
		iClosedListSize--;\
		queRequests++;\
		memset( pNew->pNext, 0, sizeof( path_t *) * ABSMAX_SKIPLIST_LEVEL );\
		pNew->position().level() = RandomSkipListLevel();\
	}\
	else\
	{\
		pNew = NULL;\
	}\
}
*/

#define SkipListRemoveHead()\
{\
	pDel = pQueueHead->pNext[0];\
	for (iLoop = 0; iLoop < __min( bSkipListLevel, pDel->bLevel ); iLoop++)\
	{\
		pQueueHead->pNext[iLoop] = pDel->pNext[iLoop];\
	}\
	iSkipListSize--;\
	ClosedListAdd( pDel );\
}

#define SkipListInsert( pNew )\
{\
	pCurr = pQueueHead;\
	uiCost = TOTALCOST( pNew );\
	memset( pUpdate, 0, MAX_SKIPLIST_LEVEL * sizeof( path_t *) );\
	for (iCurrLevel = bSkipListLevel - 1; iCurrLevel >= 0; iCurrLevel--)\
	{\
		pNext = pCurr->pNext[iCurrLevel];\
		while (pNext)\
		{\
			if ( uiCost > TOTALCOST( pNext ) || (uiCost == TOTALCOST( pNext ) && FARTHER( pNew, pNext ) ) )\
			{\
				pCurr = pNext;\
				pNext = pCurr->pNext[iCurrLevel];\
			}\
			else\
			{\
				break;\
			}\
		}\
		pUpdate[iCurrLevel] = pCurr;\
	}\
	pCurr = pCurr->pNext[0];\
	for (iCurrLevel = 0; iCurrLevel < pNew->position().level(); iCurrLevel++)\
	{\
		if (!(pUpdate[iCurrLevel]))\
		{\
			break;\
		}\
		pNew->pNext[iCurrLevel] = pUpdate[iCurrLevel]->pNext[iCurrLevel];\
		pUpdate[iCurrLevel]->pNext[iCurrLevel] = pNew;\
	}\
	iSkipListSize++;\
	if (iSkipListSize > iSkipListLevelLimit[bSkipListLevel])\
	{\
		pCurr = pQueueHead;\
		pNext = pQueueHead->pNext[bSkipListLevel - 1];\
		while( pNext )\
		{\
			if (pNext->position().level() > bSkipListLevel)\
			{\
				pCurr->pNext[bSkipListLevel] = pNext;\
				pCurr = pNext;\
			}\
			pNext = pNext->pNext[bSkipListLevel - 1];\
		}\
		pCurr->pNext[bSkipListLevel] = pNext;\
		bSkipListLevel++;\
	}\
}

#define REMQUEHEADNODE()							SkipListRemoveHead();

#define DELQUENODE(ndx) SkipListRemoveHead()

#define REMAININGCOST(ptr)					\
(								\
	(dy = abs(iDestY-iLocY)),					\
	(dx = abs(iDestX-iLocX)),					\
	ESTIMATE						\
)
/*
#define REMAININGCOST(ptr)					\
(								\
	(locY = (ptr)->iLocation/MAPWIDTH),			\
	(locX = (ptr)->iLocation%MAPWIDTH),			\
	(dy = abs(iDestY-locY)),					\
	(dx = abs(iDestX-locX)),					\
	ESTIMATE						\
)
*/

#define NEWQUENODE ClosedListGet( pNewPtr )

#define QUEINSERT(ndx) SkipListInsert( ndx )

#define GREENSTEPSTART		0
#define REDSTEPSTART			16
#define PURPLESTEPSTART		32
#define BLUESTEPSTART			48
#define ORANGESTEPSTART		64

INT16 gubNPCAPBudget = 0;
UINT16 gusNPCMovementMode;
UINT8 gubNPCDistLimit = 0;
BOOLEAN gfNPCCircularDistLimit = FALSE;
UINT8	gubNPCPathCount;

BOOLEAN gfPlotDirectPath = FALSE;
BOOLEAN gfEstimatePath = FALSE;
BOOLEAN	gfPathAroundObstacles = TRUE;

// Lesh: fix CTD in Tixa
// The game was trying to store very long path (270 cells) in 256-cell array and corrupted
// some data, not belonged to array. It was ordinary array boundary break.
UINT32* guiPlottedPath = NULL;
UINT32* guiPathingData = NULL;
static INT32 giPathDataSize;
static INT32 giPlotCnt;
static INT32 guiEndPlotGridNo;

//static INT32 dirDelta[8]=
//{
//	-MAPWIDTH,        //N
//	1-MAPWIDTH,       //NE
//	1,                //E
//	1+MAPWIDTH,       //SE
//	MAPWIDTH,         //S
//	MAPWIDTH-1,       //SW
//	-1,               //W
//	-MAPWIDTH-1       //NW
//};

///*static */INT32 dirDelta[8]=
//{
//		-OLD_WORLD_COLS,        //N
//		1-OLD_WORLD_COLS,       //NE
//		1,                //E
//		1+OLD_WORLD_COLS,       //SE
//		OLD_WORLD_COLS,         //S
//		OLD_WORLD_COLS-1,       //SW
//		-1,               //W
//		-OLD_WORLD_COLS-1       //NW
//};
INT32 dirDelta[8]=
{
		-WORLD_COLS,        //N
		1-WORLD_COLS,       //NE
		1,					//E
		1+WORLD_COLS,       //SE
		WORLD_COLS,         //S
		WORLD_COLS-1,       //SW
		-1,					//W
		-WORLD_COLS-1       //NW
};

#define LOOPING_CLOCKWISE 0
#define LOOPING_COUNTERCLOCKWISE 1
#define LOOPING_REVERSE 2

#ifdef COUNT_PATHS
UINT32 guiSuccessfulPathChecks = 0;
UINT32 guiTotalPathChecks = 0;
UINT32 guiFailedPathChecks = 0;
UINT32 guiUnsuccessfulPathChecks = 0;
#endif


static auto canJumpFences(TacticalActor* pSoldier) -> bool {
	return IS_MERC_BODY_TYPE(pSoldier) && TacticalActorMobility::canClimbWithCurrentBackpack(*pSoldier);
}

//ADB the extra cover feature is supposed to pick a path of the same distance as one calculated with the feature off,
//but a safer path, usually farther away from an enemy or following behind some cover.
//however it has not been tested and it may need some work, I haven't touched it in a while
#define ASTAR_USING_EXTRACOVER

using namespace std;
using namespace ASTAR;

AStarPathfinder::AStarPathfinder()
{
	AStarData = nullptr;
	// Generation 0 is reserved as "never touched": every AStar_Data starts at stamp 0,
	// and ResetAStarList() bumps to 1 before the first search, so no node reads as live
	// until it is actually written this search.
	currentSearchGeneration = 0;
	return;
}

// Allocate the closed-list buffer for the active world. Sized to WORLD_MAX
// (not the ~96MB MAX_ALLOWED_WORLD_MAX worst case). new[] runs the AStar_Data
// ctor for every entry, matching the old inline array's default-init semantics.
bool AStarPathfinder::AllocateAStarData()
{
	FreeAStarData();
	AStarData = new (std::nothrow) AStar_Data[WORLD_MAX];
	return AStarData != nullptr;
}

void AStarPathfinder::FreeAStarData()
{
	delete[] AStarData;
	AStarData = nullptr;
}

//init the pointer to the AStarPathfinder singleton instance
// And init a static class so that it will destroy itself on game exit
static AStarPathfinder AStarThis;
AStarPathfinder* AStarPathfinder::pThis = &AStarThis;

AStarPathfinder& AStarPathfinder::GetInstance()
{
	//if (pThis)
	//{
	//	return *pThis;
	//}
	//pThis = new AStarPathfinder;
	return *pThis;
}

void AStarPathfinder::ResetAStarList()
{
	//only the starting node's data needs to be init,
	//and all other data doesn't need to be at all
	//for ( GridNode_t::iterator node = ClosedList.begin();
	//	node != ClosedList.end(); 
	//	node++) 
	//{
	//	SetAStarStatus(*node, AStar_Init);
	//	SetAStarG(*node, 0);
	//}
	//for (int size = OpenHeap.size(); size > 0; --size) 
	//{
	//	GridNode node = OpenHeap.peekElement(size).data;
	//	SetAStarStatus(node, AStar_Init);
	//	SetAStarG(node, 0);
	//}
	//comm by ddd{
	//for (INT16 node = 0; node < WORLD_MAX; node++)
	//{
	//	SetAStarStatus(node, AStar_Init); //comm by ddd
	//	SetAStarG(node, 0); //comm by ddd
	//}
	//comm by ddd}

	// Generation-stamp reset: instead of writing status+cost on every one of the
	// ~WORLD_MAX nodes before each pathfind (the old unrolled loop below), just bump
	// the search generation. GetAStarStatus()/GetAStarG() treat any node whose stamp
	// doesn't match the current generation as fresh (AStar_Init / cost 0), and every
	// Set* stamps the node it touches. This is bit-identical to the full clear but
	// O(1) instead of O(WORLD_MAX) (~614KB written) per search.
	if (++currentSearchGeneration == 0)
	{
		// 2^32-search wraparound: stamp 0 means "never touched", so reclaim it by
		// clearing every node, then start the next generation at 1. Hit at most once
		// per ~4 billion pathfinds. Bound is WORLD_MAX (the AStarData heap buffer's
		// actual size after the right-size change) -- NOT MAX_ALLOWED_WORLD_MAX, which
		// would write ~96MB past the end of the now WORLD_MAX-sized allocation.
		for (INT32 node = 0; node < WORLD_MAX; node++)
		{
			AStarData[node].stamp = 0;
		}
		currentSearchGeneration = 1;
	}

	//ClosedList.clear();
	OpenHeap.clear();
	return;
}//end ResetAStarList

void AStarPathfinder::SetLoopState(const INT32 node,
								int const loopState)
{
	AStarData[node].stamp = currentSearchGeneration;
	if ( loopState == LOOPING_REVERSE )
	{
		AStarData[node].wasBackwards = STEP_BACKWARDS;
	}
	else
	{
		AStarData[node].wasBackwards = false;
	}
}

int AStarPathfinder::PythSpacesAway(const INT32 node1,
								    const INT32 node2)
{
	int sRows,sCols,sResult;
	GridNode *n1, *n2;

	n1 = GridNode::MapXY + node1;
	n2 = GridNode::MapXY + node2;

	sRows = n1->x - n2->x;
	sCols = n1->y - n2->y;
 
	// apply Pythagoras's theorem for right-handed triangle:
	// Except skip the square root.  No reason to care about actual distance since we only need it for comparison.
	// And conversion to double, then sqrt, then conversion back to int, is expensive.
	sResult = (sRows * sRows) + (sCols * sCols);

	return(sResult);
}

INT16 AStarPathfinder::SpacesAway(const INT32 node1,
								  const INT32 node2)
{
	//should be faster than its counterpart
	int sRows,sCols;
	GridNode *n1, *n2;

	n1 = GridNode::MapXY + node1;
	n2 = GridNode::MapXY + node2;

	sRows = abs(n1->x - n2->x);
	sCols = abs(n1->y - n2->y);
 
	return (INT16)(__max(sRows, sCols));
}

int AStarPathfinder::GetPath(TacticalActor *s ,
							INT32 dest,
							INT8 ubLevel,
							INT16 usMovementMode,
							INT8 bCopy,
							UINT8 fFlags )
{
	//copy over private data that makes code more readable
	this->pSoldier = s;
	this->mercsMaxAPs = this->pSoldier->actionPoints().current();
	this->onRooftop = ubLevel;
	this->movementMode = usMovementMode;
	this->maxAPBudget = gubNPCAPBudget;
	// Set the distance for this calc
	this->gubNPCDistLimitSq = (int) gubNPCDistLimit * (int) gubNPCDistLimit;

	StartNode = pSoldier->position().gridNo();
	DestNode = dest;
	fFlags |= gubGlobalPathFlags;	

	if (StartNode < 0 || StartNode >= WORLD_MAX)
	{
		#ifdef JA2BETAVERSION
			ScreenMsg( FONT_MCOLOR_RED, MSG_TESTVERSION, L"ERROR!  Trying to calculate path from off-world gridno %d to %d", StartNode, DestNode );
		#endif
		return( 0 );
	}
	else if (!GridNoOnVisibleWorldTile( StartNode ) ) 
	{
		#ifdef JA2BETAVERSION
			if(!is_networked)ScreenMsg( FONT_MCOLOR_RED, MSG_TESTVERSION, L"ERROR!  Trying to calculate path from non-visible gridno %d to %d", StartNode, DestNode );
		#endif
		return( 0 );
	}
	else if (pSoldier->position().level() != onRooftop)
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_0, String( "ASTAR: path failed, different level" ) );
		// pathing to a different level... bzzzt!
		return( 0 );
	}



#if defined( PATHAI_VISIBLE_DEBUG )
	if (gfDisplayCoverValues && gfDrawPathPoints)
	{
		memset( gsCoverValue, 0x7F, sizeof( INT16 ) * WORLD_MAX );
	}
	gsCoverValue[ StartNode ] = 0;
	PATHAI_VISIBLE_DEBUG_Counter = 1;
#endif

	//init other private data, mostly flags
	endDir = lastDir = direction = startDir = 0;
	pStructureFileRef = NULL;
	bLoopState = LOOPING_CLOCKWISE;
	fCheckedBehind = FALSE;
	fGoingThroughDoor = FALSE;

	fTurnBased = ( IsJa2TacticalTurnBasedCombat() );
	fPathingForPlayer = ( (pSoldier->roster().team() == gbPlayerNum) && (!gTacticalStatus.fAutoBandageMode) && !(pSoldier->status().flags() & SOLDIER_PCUNDERAICONTROL) );
	fNonSwimmer = !( IS_MERC_BODY_TYPE( pSoldier ) );
	fPathAroundPeople = ( (fFlags & PATH_THROUGH_PEOPLE) == 0 );
	fCloseGoodEnough = ( (fFlags & PATH_CLOSE_GOOD_ENOUGH) != 0);
	fConsiderPersonAtDestAsObstacle = (BOOLEAN)( fPathingForPlayer && fPathAroundPeople && !(fFlags & PATH_IGNORE_PERSON_AT_DEST) );

	if ( fNonSwimmer && Water( dest, 0 ) ) 
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_0, String( "ASTAR: path failed, water" ) );
		return( 0 );
	}
	if ( fCloseGoodEnough ) 
	{
		sClosePathLimitSq = __min( PythSpacesAway( StartNode, DestNode ) - 1,  PATH_CLOSE_RADIUS_SQ );
		if ( sClosePathLimitSq <= 0 ) 
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_0, String( "ASTAR: path failed, path limit" ) );
			return( 0 );
		}
	}

	if (bCopy >= COPYREACHABLE) 
	{
		fCopyReachable = TRUE;
		fCopyPathCosts = (bCopy == COPYREACHABLE_AND_APS);
		fVisitSpotsOnlyOnce = (bCopy == COPYREACHABLE || bCopy == FINDCLIMBPOINTS);
		fFindClimbPoints = (bCopy == FINDCLIMBPOINTS);
		// make sure we aren't trying to copy path costs for an area greater than the AI array...
		if (fCopyPathCosts && gubNPCDistLimitSq > AI_PATHCOST_RADIUS*AI_PATHCOST_RADIUS) 
		{
			// oy!!!! dis no supposed to happen!
			gubNPCDistLimitSq = AI_PATHCOST_RADIUS*AI_PATHCOST_RADIUS;
			gubNPCDistLimit = AI_PATHCOST_RADIUS;
		}
	}
	else 
	{
		fCopyReachable = FALSE;
		fCopyPathCosts = FALSE;
		fVisitSpotsOnlyOnce = FALSE;
	}

	gubNPCPathCount++;
	
	if (!TileIsOutOfBounds(DestNode))
	{
		if (DestNode == pSoldier->position().gridNo())
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_0, String( "ASTAR: path failed, dest is start" ) );
			return( 0 );
		}

		// the very first thing to do is make sure the destination tile is reachable
		if (!NewOKDestination( pSoldier, dest, fConsiderPersonAtDestAsObstacle, onRooftop )) 
		{
			maxAPBudget = 0;
			gubNPCDistLimitSq = 0;
			DebugMsg( TOPIC_JA2, DBG_LEVEL_0, String( "ASTAR: path failed, not ok dest" ) );
			return( 0 );
		}
	}


#ifdef COUNT_PATHS
	guiTotalPathChecks++;
#endif


	fMultiTile = ((pSoldier->status().flags() & SOLDIER_MULTITILE) != 0);
	if ( fMultiTile == false)
	{
		fContinuousTurnNeeded = FALSE;
	}
	else
	{
		// Get animation surface...
		// Chris_C... change this to use parameter.....
		UINT16 usAnimSurface = DetermineSoldierAnimationSurface( pSoldier, movementMode );
		// Get structure ref...
		pStructureFileRef = GetAnimationStructureRef( pSoldier->identity().id(), usAnimSurface, movementMode );

		if ( pStructureFileRef )
		{
			fContinuousTurnNeeded = ( ( pSoldier->status().flags() & (SOLDIER_MONSTER | SOLDIER_ANIMAL | SOLDIER_VEHICLE) ) != 0 );

			/*
			//bool fVehicle = ( (pSoldier->status().flags() & SOLDIER_VEHICLE) != 0 );
			if (fVehicle && pSoldier->movement().reverse())
			{
				fReverse = TRUE;
			}
			if (fVehicle || pSoldier->identity().bodyType() == COW || pSoldier->identity().bodyType() == BLOODCAT) // or a vehicle
			{
				fTurnSlow = TRUE;
			}
			*/
			if ( gfEstimatePath )
			{
				bOKToAddStructID = IGNORE_PEOPLE_STRUCTURE_ID;
			}
			else if ( pSoldier->renderBindings().levelNode() != NULL && pSoldier->renderBindings().levelNode()->pStructureData != NULL )
			{
				bOKToAddStructID = pSoldier->renderBindings().levelNode()->pStructureData->usStructureID;
			}
			else
			{
				bOKToAddStructID = INVALID_STRUCTURE_ID;
			}
		}
		else
		{
			// turn off multitile pathing
			fMultiTile = FALSE;
			fContinuousTurnNeeded = FALSE;
		}
	}

	if (fContinuousTurnNeeded == false)
	{
		bLoopState = LOOPING_CLOCKWISE;
	}

	// if origin and dest is water, then user wants to stay in water!
	// so, check and set waterToWater flag accordingly	
	if (TileIsOutOfBounds(dest))
	{
		bWaterToWater = false;
	}
	else
	{
		if (ISWATER(gubWorldMovementCosts[StartNode][0][onRooftop]) && ISWATER(gubWorldMovementCosts[DestNode][0][onRooftop])) 
		{
			bWaterToWater = true;
		}
		else
		{
			bWaterToWater = false;
		}
	}

	//make sure all data is init ok
	ResetAStarList();

	//Start the main loop and get a path
	// M-PF2: the AStar() neighbour loop calls EstimateActionPointCost on every
	// candidate tile, which recomputes FindBackpackOnSoldier (an inner inventory
	// double-loop) each time. The soldier's inventory is fixed for this search, so
	// cache that path-invariant result once and reuse it for every neighbour.
	BeginPathingBackpackCache(
		GetJa2TacticalEntityId(*pSoldier));
	int bestPath = AStar();
	EndPathingBackpackCache();

	gubNPCAPBudget = 0;
	gubNPCDistLimitSq = 0;
	if (bestPath == -222) 
	{
		//error, path not found
		DebugMsg( TOPIC_JA2, DBG_LEVEL_0, String( "ASTAR: path failed, path not found" ) );
		return 0;
	}

#if defined( PATHAI_VISIBLE_DEBUG )
	if (gfDisplayCoverValues && gfDrawPathPoints)
	{
		SetRenderFlags( RENDER_FLAG_FULL );
	}
#endif

	// Count the number of steps, but keep it less than the max path length.
	// Adjust the parent until it begins at the tail end of the max path length (or the dest if reachable)
	INT32 parent = DestNode;
	INT32 current = parent;
	unsigned int sizePath = 0;
	//CHRISL: If, for whatever reason, the pathfinding system gets the wrong Grid values, it's possible that an infinite
	//	loop can result.  This can often require a hard reboot to get around.  To try and force a CTD in this event, lets
	//	track all the grids and force a crash if we ever pull the same GridNo.
	std::vector<INT32>	trackNode;
	trackNode.resize(1,current);
	while (current != -1)
	{
		//sizePath += GetNumSteps( current); //comm by ddd
		sizePath +=AStarData[current].numSteps;
		while (sizePath > MAX_PATH_LIST_SIZE)
		{
			//sizePath -= GetNumSteps( parent);//comm by ddd
			sizePath -=AStarData[parent].numSteps;
			//parent = GetAStarParent( parent);//comm by ddd
			parent = AStarData[parent].parent;
		}
		//current = GetAStarParent( current);
		current = AStarData[current].parent ;
		for(unsigned int i = 0; i<trackNode.size(); i++)
		{
			if(trackNode.at(i) == current)
			{
				//CHAR8		str[128];
				//sprintf( str, "Duplicate GridNo found during pathfinding" );
				//AssertMsg( 0, str );
				//AssertMsg( FALSE, String( "Duplicate GridNo found during pathfinding at %d.  Related to soldier %d at GridNo %d.", current, s->ubID, s->sGridNo ) );
				
				// lalien: hack to avoid freezing, return 0 if the path is bad.
				// Probably it will make trouble, need to check this
				return 0;
			}
		}
		trackNode.push_back(current);
	}

	// if this function was called because a solider is about to embark on an actual route
	// (as opposed to "test" path finding (used by cursor, etc), then grab all pertinent
	// data and copy into soldier's database
	if (bCopy == COPYROUTE) 
	{
		pSoldier->pathing().pathSize()  = (UINT16) sizePath;
		pSoldier->pathing().pathIndex() = 0;
		while (sizePath > 0)
		{
			int numSteps = GetNumSteps(parent);
			while (numSteps > 0)
			{
				sizePath--;
				numSteps--;
				pSoldier->pathing().path()[sizePath] = GetDirection(parent);
			}
			parent = GetAStarParent( parent);
		}
		// Since the sizePath began as the total path size, it should be 0 when we finish copying it
		Assert( sizePath == 0);
		sizePath = pSoldier->pathing().pathSize();
	}
	else if (bCopy == NO_COPYROUTE) 
	{
		giPathDataSize = (UINT16) sizePath;
		while (sizePath > 0)
		{
			int numSteps = GetNumSteps(parent);
			while (numSteps > 0)
			{
				sizePath--;
				numSteps--;
				guiPathingData[sizePath] = GetDirection(parent);
			}
			parent = GetAStarParent( parent);
		}
		// Since the sizePath began as the total path size, it should be 0 when we finish copying it
		Assert( sizePath == 0);
		sizePath = giPathDataSize;
	}

#if defined( PATHAI_VISIBLE_DEBUG )
	if (gfDisplayCoverValues && gfDrawPathPoints)
	{
		SetRenderFlags( RENDER_FLAG_FULL );
	}
#endif

	#ifdef COUNT_PATHS
		guiSuccessfulPathChecks++;
	#endif

	//TEMP:	This is returning zero when I am generating edgepoints, so I am force returning 1 until
	//		this is fixed?
	if( gfGeneratingMapEdgepoints )
	{
		return 1;
	}


	DebugMsg( TOPIC_JA2, DBG_LEVEL_0, String( "ASTAR: path ok, path size %d", sizePath ) );
	// return path length : serves as a "successful" flag and a path length counter
	return sizePath;
}//end GetPath
#pragma optimize("gpt",on)
//__forceinline
INT16 AStarPathfinder::AStar()
{
	HEAP<int, INT32> TopHeap(StartNode, 0);
	ParentNode = StartNode;

	this->travelcostOrth = CalcAP( TRAVELCOST_FLAT, 0);
	this->travelcostDiag = CalcAP( TRAVELCOST_FLAT, 1);

	// Since the startup cost is always charged for the first node, why not make it the source node's cost?
	//init the starting node's data that hasn't been reset
	// Stamp the start node as AStar_Init for this generation. The old full-array clear
	// left every node (incl. the start) at AStar_Init; with the generation stamp the
	// following Set* calls would otherwise mark it live with a stale status field.
	SetAStarStatus(StartNode, AStar_Init);
	SetAStarParent(StartNode, -1);
	SetNumSteps(StartNode, 0);
	SetAStarG( StartNode, CalcStartingAP());

	for (;;) 
	{
		if ( fCloseGoodEnough ) 
		{
			if ( PythSpacesAway( CurrentNode, DestNode ) <= sClosePathLimitSq ) 
			{
				// stop the path here!
				DestNode = CurrentNode;
				fCloseGoodEnough = FALSE;
			}
		}

		if (ParentNode == DestNode) 
		{
			//the best path to date leads to the dest
			//this node is neither in the open heap or the closed list, make sure it gets reset ok.
			//ClosedList.push_back(ParentNode);
			//We just clear the entire array before starting, so no prob.
			break;
		}

		//this adds to the heap nodes that might be on a path
		ExecuteAStarLogic();

		if (OpenHeap.size() == 0)
		{
			return -222;//error code meaning no path at all!
		}

		//get the best point so far from the heap
		TopHeap = OpenHeap.popTopHeap();
		ParentNode = TopHeap.data;
		//ASSERT(GetAStarStatus(ParentNode) == AStar_Open);
	}
	return GetAStarG( TopHeap.data);
}//end AStar

void AStarPathfinder::IncrementLoop()
{
	startingLoop = false;
	if ( fContinuousTurnNeeded && direction == gOppositeDirection[ startDir ] )
	{
		fCheckedBehind = TRUE;
	}
	if (bLoopState == LOOPING_CLOCKWISE)
	{// backwards
		direction = gOneCCDirection[ direction ];
	}
	else
	{
		direction = gOneCDirection[ direction ];
	}
	return;
}

void AStarPathfinder::InitLoop()
{
	startingLoop = true;
	direction = startDir;
	return;
}

bool AStarPathfinder::ContinueLoop()
{
	if (direction == endDir && startingLoop == false)
	{
		return false;
	}
	return true;
}

void AStarPathfinder::ExecuteAStarLogic()
{
	//parent node set in AStar
	//this node is now closed
	SetAStarStatus(ParentNode, AStar_Closed);
	//ClosedList.push_back(ParentNode);

#if defined( PATHAI_VISIBLE_DEBUG )
	if (gfDisplayCoverValues && gfDrawPathPoints)
	{
		if (gsCoverValue[ ParentNode ] > 0)
		{
			gsCoverValue[ ParentNode ] *= -1;
		}
	}
#endif

	// Shouldn't G and AP be the same thing?
	INT16 baseGCost = GetAStarG(ParentNode);
	//int baseAP = GetActionPoints(ParentNode);

	if (fCopyReachable) 
	{
		//if (GetPrevCost(ParentNode) != TRAVELCOST_FENCE) 
		{
			gpWorldLevelData[ParentNode].uiFlags |= MAPELEMENT_REACHABLE;
			if (gubBuildingInfoToSet > 0) 
			{
				gubBuildingInfo[ ParentNode ] = gubBuildingInfoToSet;
			}
		}
	}

	if (fContinuousTurnNeeded)
	{
		INT32 parent = GetAStarParent(ParentNode);
		if (parent == -1) 
		{
			lastDir = pSoldier->position().direction();
		}
		else if ( GetLoopState(parent) == false )
		{
			lastDir = GetDirection(parent);
		}
		else
		{
			lastDir = gOppositeDirection[ GetDirection(parent) ];
		}
		startDir = lastDir;
		endDir = lastDir;
		bLoopState = LOOPING_CLOCKWISE;
		fCheckedBehind = FALSE;
	}
	else
	{
		//startDir and endDir are init to 0, and not reinit after a loop in the original code
	}

	//because startDir and endDir are set to the same thing, and to easily use
	//continue along with the loop increment at the end of the loop, use functions
	for (InitLoop(); ContinueLoop(); IncrementLoop()) 
	{
		int prevCost = 1;

		CurrentNode = ParentNode + dirDelta[direction];

		//if the node is not in the world, or it has already been searched, continue
		if (CurrentNode < 0 ||
			CurrentNode >= WORLD_MAX ||
			GetAStarStatus(CurrentNode) == AStar_Closed) 
		{
			continue;
		}

		//has side effects, including setting loop counters
		int retVal = VehicleObstacleCheck();
		if (retVal == 1)
		{
			continue;
		}
		else if (retVal == 2)
		{
			return;
		}

		//calc the cost to move from the current node to here
		INT16 terrainCost = EstimateActionPointCost( pSoldier, CurrentNode, direction, movementMode, 0, 3 );

		if (terrainCost == 100) {
			if (fFindClimbPoints)
			{
				if ((direction & 1) == 0 &&
					NewOKDestination( pSoldier, CurrentNode, FALSE, 0) &&
					FindStructure( CurrentNode, STRUCTURE_ROOF ) == NULL)
				{
					gpWorldLevelData[ CurrentNode ].ubExtFlags[0] |= MAPELEMENT_EXT_CLIMBPOINT;
					gpWorldLevelData[ ParentNode ].ubExtFlags[1] |= MAPELEMENT_EXT_CLIMBPOINT;
#ifdef ROOF_DEBUG
					gsCoverValue[CurrentNode] = 1;
#endif

				}
			}

			//an error code like diagonal door or obstruction was returned
			continue;
		}

		//ddd: window. we can forbid standing on tiles with windows
		//if (gubWorldMovementCosts[CurrentNode][direction][pSoldier->position().level()] == TRAVELCOST_JUMPABLEWINDOW)
		//	continue;


		if (gubWorldMovementCosts[CurrentNode][direction][pSoldier->position().level()] == TRAVELCOST_FENCE)
		{
			SetAStarStatus(CurrentNode, AStar_Closed);
			CurrentNode = CurrentNode + dirDelta[direction];
			if (!NewOKDestination( pSoldier, CurrentNode, fPathAroundPeople, pSoldier->position().level()))
			{
				continue;
			}
			prevCost = 2;
		}

		//if the node is not traversible, continue
		if (WantToTraverse() == false) 
		{
			continue;
		}

		// if contemplated tile is NOT final dest and someone there, disqualify route
		// when doing a reachable test, ignore all locations with people in them
		if (IsSomeoneInTheWay() == true) {
			continue;
		}

		//int movementG = TerrainCostToAStarG(terrainCost);
		//INT16 movementG = CalcAP( terrainCost, direction);
		INT16 movementG;
		//movementG = (INT16) CalcG( &prevCost);
		//movementG = CalcAP( movementG, direction);
		
		//movementG = terrainCost * 100;
		movementG = terrainCost;
		// Favor continuing in the same direction by increasing the cost for changing direction
		INT32 ParentParentNode = GetAStarParent( ParentNode);
		if ((ParentParentNode != -1 &&
			 ParentNode - ParentParentNode != CurrentNode - ParentNode) ||
			 (ParentParentNode == -1 && (direction & 1) ) )
		{
			movementG++;
		}

		INT16 AStarG = baseGCost + movementG;
		//if the node is more costly in this path than in another open path, continue
		if (GetAStarStatus(CurrentNode) == AStar_Open
			&& AStarG >= GetAStarG(CurrentNode))
		{
			continue;
		}

		if (maxAPBudget && AStarG > maxAPBudget * 100) 
		{
			continue;
		}

		int extraGCoverCost = 0;
#ifdef ASTAR_USING_EXTRACOVER
		//check if we will run out of AP while entering this node or before
		//if we run out, the merc will stop at the parent node for a turn and be vulnerable
		if (gfTurnBasedAI && mercsMaxAPs && AStarG > mercsMaxAPs)
		{

			extraGCoverCost = GetExtraGCover(ParentNode);
			//if the parent did not have the cost cached, then calc it
			if (extraGCoverCost == -1)
			{
				//use the stance and cover to see how much we really want to stop at the parent node
				//as opposed to an equal path with different cover
				//because other nodes further on the path will stop here too, add this value to the F cost
				extraGCoverCost = CalcGCover(ParentNode, AStarG);

				//remember, we have run out of points to *enter* this node, so we are stuck at the *parent* node
				//cache the cost to stay at the parent node
				SetExtraGCover(ParentNode, extraGCoverCost);
			}
			else
			{
				//the parent node is too long, all other nodes from start node
				//will be too long too, and have the extra cost already added
			}
		}
#endif
		int AStarH = CalcH();
		int AStarF = (AStarG + extraGCoverCost) + AStarH;

#if defined( PATHAI_VISIBLE_DEBUG )
		if (gfDisplayCoverValues && gfDrawPathPoints) 
		{
			if (gsCoverValue[CurrentNode] == 0x7F7F) 
			{
				//gsCoverValue[CurrentNode] = PATHAI_VISIBLE_DEBUG_Counter++;
				gsCoverValue[CurrentNode] = (INT16) AStarF;
			}
			/*
			else if (gsCoverValue[CurrentNodeIndex] >= 0) 
			{
				gsCoverValue[CurrentNodeIndex]++;
			}
			else 
			{
				gsCoverValue[CurrentNodeIndex]--;
			}
			*/
		}
#endif

		//insert this node onto the heap
		if (GetAStarStatus(CurrentNode) == AStar_Init)
		{
			OpenHeap.insertElement(CurrentNode, AStarF);
		}
		else
		{
			OpenHeap.editElement(CurrentNode, AStarF);
		}

		SetAStarStatus(CurrentNode, AStar_Open);
		//SetAStarF(CurrentNode, AStarF);
		SetAStarG(CurrentNode, AStarG);
		//SetActionPoints(CurrentNode, APCost);
		SetAStarParent(CurrentNode, ParentNode);
		SetLoopState(CurrentNode, bLoopState);
		SetDirection(CurrentNode, direction);
		//SetPrevCost(CurrentNode, prevCost);
		SetExtraGCover(CurrentNode, extraGCoverCost);
		// Set the number of steps for this tile.  It's 2 if we are hopping a fence
		SetNumSteps( CurrentNode, prevCost);

		if (maxAPBudget) 
		{
			if (fCopyPathCosts) 
			{
				//This is used by FindBestNearbyCover to look for something that can be reached this turn
				GridNode *n1, *n2;
				n1 = GridNode::MapXY + CurrentNode;
				n2 = GridNode::MapXY + StartNode;
				int iX = AI_PATHCOST_RADIUS + n1->x - n2->x;
				int iY = AI_PATHCOST_RADIUS + n1->y - n2->y;
				Assert( iX >= 0 && iX <= AI_PATHCOST_RADIUS*2 && iY >= 0 && iY <= AI_PATHCOST_RADIUS*2);
				gubAIPathCosts[iX][iY] = (INT8) AStarG;
			}
		}
	}

	return;
}//end ExecuteAStarLogic

INT16 AStarPathfinder::CalcStartingAP()
{
	// Add to points, those needed to start from different stance!
	INT16 startingAPCost = MinAPsToStartMovement( pSoldier, movementMode );

	// WANNE - BMP: We have to reset the CurrentNode.
	// This can happen, if the previous savegame was on a big map
	// and now we are on a "normal" map.
	if (CurrentNode < 0 || CurrentNode >= WORLD_MAX)
		CurrentNode = 0;

	// We should reduce points for starting to run if first tile is a fence...
	if ( gubWorldMovementCosts[ CurrentNode ][ direction ][ onRooftop ] == TRAVELCOST_FENCE )
	{
		if ( movementMode == RUNNING && pSoldier->animationPlayback().state() != RUNNING )
		{
			startingAPCost = startingAPCost - GetAPsStartRun( pSoldier ); // changed by SANDRO
		}
	}
	return startingAPCost;
}

int AStarPathfinder::TerrainCostToAStarG(int const terrainCost)
{
	int movementG;
	// NOTE: on September 24, 1997, Chris went back to a diagonal bias system
	if (IsDiagonal(direction) == true)
	{
		movementG = terrainCost * 14;
	}
	else
	{
		movementG = terrainCost * 10;
	}

	if ( bLoopState == LOOPING_REVERSE)
	{
		// penalize moving backwards to encourage turning sooner
		movementG += 500;
	}
	return movementG;
}

INT16 AStarPathfinder::CalcAP(int const terrainCost, UINT8 const direction)
{
	// NEW Apr 21 by Ian: abort if cost exceeds budget
	INT16 movementAPCost;
	switch(terrainCost)
	{
		case TRAVELCOST_NONE:		movementAPCost = 0; break;

		case TRAVELCOST_DIRTROAD:
		case TRAVELCOST_FLAT:		movementAPCost = APBPConstants[AP_MOVEMENT_FLAT]; break;

		//case TRAVELCOST_BUMPY:
		case TRAVELCOST_GRASS:		movementAPCost = APBPConstants[AP_MOVEMENT_GRASS]; break;

		case TRAVELCOST_THICK:		movementAPCost = APBPConstants[AP_MOVEMENT_BUSH]; break;

		case TRAVELCOST_DEBRIS:		movementAPCost = APBPConstants[AP_MOVEMENT_RUBBLE]; break;

		case TRAVELCOST_SHORE:		movementAPCost = APBPConstants[AP_MOVEMENT_SHORE]; break; // wading shallow water

		case TRAVELCOST_KNEEDEEP:	movementAPCost = APBPConstants[AP_MOVEMENT_LAKE]; break; // wading waist/chest deep - very slow


		case TRAVELCOST_DEEPWATER:	movementAPCost = APBPConstants[AP_MOVEMENT_OCEAN]; break; // can swim, so it's faster than wading

		//case TRAVELCOST_VEINEND:
		//case TRAVELCOST_VEINMID:	movementAPCost = APBPConstants[AP_MOVEMENT_FLAT]; break;

		//case TRAVELCOST_DOOR:		movementAPCost = APBPConstants[AP_MOVEMENT_FLAT]; break;

		case TRAVELCOST_FENCE:		movementAPCost = APBPConstants[AP_JUMPFENCE]; break;
			///dddokno{
		case TRAVELCOST_JUMPABLEWINDOW:
		case TRAVELCOST_JUMPABLEWINDOW_N:
		case TRAVELCOST_JUMPABLEWINDOW_W:
									movementAPCost = APBPConstants[AP_JUMPFENCE]; break;
			///dddokno}

		case TRAVELCOST_OBSTACLE:
		default:					return -1;	// Cost too much to be considered!
	}


	// don't make the mistake of adding directly to
	// ubCurAPCost, that must be preserved for remaining dirs!
	if (IsDiagonal(direction))
	{
		movementAPCost = (movementAPCost * 14) / 10;
	}

	int movementModeToUseForAPs = movementMode;

	// ATE: if water, force to be walking always!
	if ( terrainCost == TRAVELCOST_SHORE || terrainCost == TRAVELCOST_KNEEDEEP || terrainCost == TRAVELCOST_DEEPWATER )
	{
		movementModeToUseForAPs = WALKING;
	}

	// adjust AP cost for movement mode
	switch( movementModeToUseForAPs )
	{
		case RUNNING:
		case ADULTMONSTER_WALKING:
			// save on casting
			//movementAPCost = (INT16) (movementAPCost * 100 / ( (UINT8) (RUNDIVISOR * 100)));
			movementAPCost = (INT16) movementAPCost + APBPConstants[AP_MODIFIER_RUN];
			//movementAPCost = (INT16)(DOUBLE)( (sTileCost / RUNDIVISOR) );	break;
			break;
		case WALKING:
		case ROBOT_WALK:
			movementAPCost = (movementAPCost + APBPConstants[AP_MODIFIER_WALK]);	//WALKCOST);
			break;
		case SWATTING:
			movementAPCost = (movementAPCost + APBPConstants[AP_MODIFIER_SWAT]);	//SWATCOST);
			break;
		case CRAWLING:
			movementAPCost = (movementAPCost + APBPConstants[AP_MODIFIER_CRAWL]);	//CRAWLCOST);
			break;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////
	// SANDRO - STOMP traits - Athletics trait decreases movement cost
	if ( gGameOptions.fNewTraitSystem && HAS_SKILL_TRAIT( pSoldier, ATHLETICS_NT ))
	{
		movementAPCost = max(1, (INT16)((movementAPCost * (100 - gSkillTraitValues.ubATAPsMovementReduction) / 100) + 0.5));
	}
	///////////////////////////////////////////////////////////////////////////////////////////////

	// Flugente: riot shields lower movement speed
	if ( TacticalActorEquipment::hasEquippedRiotShield(*pSoldier) )
	{
		movementAPCost *= gItemSettings.fShieldMovementAPCostModifier;
	}

	// Flugente: dragging someone
	if (TacticalActorDragging::isDragging(*pSoldier))
	{
		movementAPCost *= gItemSettings.fDragAPCostModifier;
	}

	if (terrainCost == TRAVELCOST_FENCE)
	{
		switch( movementModeToUseForAPs )
		{
			case RUNNING:
			case WALKING :
				// Here pessimistically assume the path will continue after hopping the fence
				movementAPCost += GetAPsCrouch( pSoldier, TRUE ); // SANDRO - changed
				break;

			case SWATTING:
				// Add cost to stand once there BEFORE jumping....
				movementAPCost += GetAPsCrouch( pSoldier, TRUE ); // SANDRO - changed
				break;

			case CRAWLING:
				// Can't do it here.....
				return -1;
		}
	}
	//dddokno 
	else if ( terrainCost == TRAVELCOST_JUMPABLEWINDOW
		|| terrainCost == TRAVELCOST_JUMPABLEWINDOW_N
		|| terrainCost == TRAVELCOST_JUMPABLEWINDOW_W )
	{
		switch(movementModeToUseForAPs)
		{
			case RUNNING:
			case WALKING :
			case SWATTING:
				movementAPCost += APBPConstants[AP_CROUCH];
				break;

			default:
				break;
		}
	}
//dddokno 
	else if (terrainCost == TRAVELCOST_NOT_STANDING)
	{
		switch(movementModeToUseForAPs)
		{
			case RUNNING:
			case WALKING :
				// charge crouch APs for ducking head!
				movementAPCost += GetAPsCrouch( pSoldier, TRUE ); // SANDRO - changed
				break;

			default:
				break;
		}
	}
	else if (fGoingThroughDoor)
	{
		// Uh, there IS a cost to close the door too!
		// Then if the door has to be unlocked to open there's the cost of locking and unlocking.
		movementAPCost += GetAPsToOpenDoor( pSoldier ) + GetAPsToOpenDoor( pSoldier ); // changed by SANDRO
		fGoingThroughDoor = FALSE;
	}
	return movementAPCost;
}

int AStarPathfinder::CalcH()
{
	if ( fCopyReachable )
	{
		//if this is a reachability test, turn AStar into breadth first Dijkstra
		return 0; // Technically speaking, 0 makes it Dijkstra best-first search
	}

//	#define ESTIMATEC ( ( (dx<dy) ? (TRAVELCOST_BUMPY * (dx * 14 + dy * 10) / 10) : ( TRAVELCOST_BUMPY * (dy * 14 + dx * 10) / 10 ) ) )
	//the original calcH grossly overestimates,
	//one reason is it uses BUMPY not FLAT!
	//assuming x dist and y dist are the same, that it is totally diagonal
	//ESTIMATEC returns the diagonal dist plus an extra straight distance!!!

	//furthermore let's not lose precision by dividing by 10, as long as 10 is taken into account elsewhere
	//this also helps with cover cost precision where it is needed more

	//I changed the cost scale to APs, so TRAVELCOST * anything is a gross overestimate.  Let's do something
	//more on an AP scale.  The minimum between X and Y is calculated as a diagonal traversal and the remainder
	//is calculated as straight traversal.

	GridNode *n1, *n2;

	n1 = GridNode::MapXY + CurrentNode;
	n2 = GridNode::MapXY + DestNode;

	int x = abs(n1->x - n2->x);
	int y = abs(n1->y - n2->y);
	if (x >= y) 
	{
		return this->travelcostDiag * y + this->travelcostOrth * (x-y);
	}
	else
	{
		return this->travelcostDiag * x + this->travelcostOrth * (y-x);
	}
}

#ifdef ASTAR_USING_EXTRACOVER
int AStarPathfinder::CalcGCover(int const NodeIndex,
								int const APCost)
{
	// There's no cover when boxing!
	if (gTacticalStatus.bBoxingState == BOXING) {
		return 0;
	}

	THREATTYPE Threats[MAXMERCS];
	// all 32-bit integers for max. speed
	INT32	iCurrentCoverValue;
	INT32	iThreatCertainty;
	INT32	iThreatRange, iClosestThreatRange = 1500;
	INT32	iMyThreatValue;
	INT16	sThreatLoc;
	UINT32	uiThreatCnt = 0;
	INT32*	pusLastLoc;
	INT8 *	pbPersOL;
	INT8 *	pbPublOL;

	//although we have run out of APs to get here, it could just mean we have some APs but not enough to enter
	int APLeft = this->mercsMaxAPs - APCost;

	// BUILD A LIST OF THREATENING GRID #s FROM PERSONAL & PUBLIC opplists
	pusLastLoc = &(gsLastKnownOppLoc[pSoldier->identity().id()][0]);

	// hang a pointer into personal opplist
	pbPersOL = &(pSoldier->awareness().opponentKnowledge()[0]);
	// hang a pointer into public opplist
	pbPublOL = &(gbPublicOpplist[pSoldier->roster().team()][0]);

	// calculate OUR OWN general threat value (not from any specific location)
	iMyThreatValue = CalcManThreatValue(pSoldier, NOWHERE, FALSE, pSoldier);

	// look through all opponents for those we know of
	for (UINT32 uiLoop = 0; uiLoop < Ja2ActiveTacticalActorSlotCount(); uiLoop++) {
		TacticalActor* pOpponent = ResolveJa2ActiveTacticalActorSlot(uiLoop);

		// if this merc is inactive, at base, on assignment, dead, unconscious
		if (!pOpponent || pOpponent->vitals().health() < OKLIFE) {
			continue;			// next merc
		}

		// if this man is neutral / on the same side, he's not an opponent
		if ( CONSIDERED_NEUTRAL( pSoldier, pOpponent ) || (pSoldier->roster().side() == pOpponent->roster().side())) {
			continue;			// next merc
		}

		pbPersOL = pSoldier->awareness().opponentKnowledge() + pOpponent->identity().id();
		pbPublOL = gbPublicOpplist[pSoldier->roster().team()] + pOpponent->identity().id();
		pusLastLoc = gsLastKnownOppLoc[pSoldier->identity().id()] + pOpponent->identity().id();

		// if this opponent is unknown personally and publicly
		if ((*pbPersOL == NOT_HEARD_OR_SEEN) && (*pbPublOL == NOT_HEARD_OR_SEEN)) {
			continue;			// next merc
		}

		// Special stuff for Carmen the bounty hunter
		if (pSoldier->aiBehavior().attitude() == ATTACKSLAYONLY && pOpponent->identity().profile() != 64) {
			continue;	// next opponent
		}

		// if personal knowledge is more up to date or at least equal
		if ((gubKnowledgeValue[*pbPublOL - OLDEST_HEARD_VALUE][*pbPersOL - OLDEST_HEARD_VALUE] > 0) ||
			(*pbPersOL == *pbPublOL)) {

			// using personal knowledge, obtain opponent's "best guess" gridno
			sThreatLoc = *pusLastLoc;
			iThreatCertainty = ThreatPercent[*pbPersOL - OLDEST_HEARD_VALUE];
		}
		else {
			// using public knowledge, obtain opponent's "best guess" gridno
			sThreatLoc = gsPublicLastKnownOppLoc[pSoldier->roster().team()][pOpponent->identity().id()];
			iThreatCertainty = ThreatPercent[*pbPublOL - OLDEST_HEARD_VALUE];
		}

		// calculate how far away this threat is (in adjusted pixels)
		iThreatRange = GetRangeInCellCoordsFromGridNoDiff( NodeIndex, sThreatLoc );

#ifdef DEBUGCOVER
//		DebugAI( String( "FBNC: Opponent %d believed to be at gridno %d (mine %d, public %d)\n",iLoop,sThreatLoc,*pusLastLoc,PublicLastKnownOppLoc[pSoldier->roster().team()][iLoop] ) );
#endif

		// if this opponent is believed to be too far away to really be a threat
		if (iThreatRange > MAX_THREAT_RANGE) {
			continue;			// check next opponent
		}

		// remember this opponent as a current threat, but DON'T REDUCE FOR COVER!
		Threats[uiThreatCnt].iValue = CalcManThreatValue(pOpponent, NodeIndex, FALSE, pSoldier);

		// if the opponent is no threat at all for some reason
		if (Threats[uiThreatCnt].iValue == -999) {
			continue;			// check next opponent
		}

		Threats[uiThreatCnt].pOpponent		= pOpponent;
		Threats[uiThreatCnt].sGridNo		= sThreatLoc;
		Threats[uiThreatCnt].iCertainty		= iThreatCertainty;
		Threats[uiThreatCnt].iOrigRange		= iThreatRange;

		// calculate how many APs he will have at the start of the next turn
		Threats[uiThreatCnt].iAPs = TacticalActorTurnBudget::calculateTurnGrant(*pOpponent);

		if (iThreatRange < iClosestThreatRange) {
			iClosestThreatRange = iThreatRange;
		}

		uiThreatCnt++;
	}

	// if no known opponents were found to threaten us, can't worry about cover
	if (uiThreatCnt == 0) {
		return 0;
	}

	// calculate our current cover value in the place we are now
	iCurrentCoverValue = 0;

	// for every opponent that threatens, consider this spot's cover vs. him
	for (UINT32 uiLoop = 0; uiLoop < uiThreatCnt; uiLoop++) {

		// if this threat is CURRENTLY within 20 tiles
		if (Threats[uiLoop].iOrigRange <= MAX_THREAT_RANGE) {

			// add this opponent's cover value to our current total cover value
			iCurrentCoverValue += CalcCoverValue(NodeIndex, iMyThreatValue, APLeft,
				Threats[uiLoop].iOrigRange, Threats[uiLoop].sGridNo, Threats[uiLoop].pOpponent,
				Threats[uiLoop].iValue, Threats[uiLoop].iAPs, Threats[uiLoop].iCertainty);
		}
	}

	//body shield!
	iCurrentCoverValue -= ( ( iCurrentCoverValue * NumberOfTeamMatesAdjacent( pSoldier, NodeIndex ) ) / 10 );

	//make the cost less than one TRAVELCOST_FLAT's worth so that this cost doesn't alter the path's APs
	return (min (iCurrentCoverValue, (TRAVELCOST_FLAT * 10 - 1)));
}

int AStarPathfinder::CalcCoverValue(INT32 sMyGridNo, INT32 iMyThreat, INT32 iMyAPsLeft,
									INT32 myThreatsiOrigRange, INT32 myThreatssGridNo, TacticalActor* myThreatspOpponent,
									INT32 myThreatsiValue, INT32 myThreatsiAPs, INT32 myThreatsiCertainty)
{
	TacticalActor* pMe = this->pSoldier;
	INT32	morale = pSoldier->morale().aiMorale();

	INT32	iRange = myThreatsiOrigRange;
	// all 32-bit integers for max. speed
	INT32	sHisGridNo, sMyRealGridNo, sHisRealGridNo = NOWHERE;
	INT16 sTempX, sTempY;
	FLOAT dMyX, dMyY, dHisX, dHisY;
	INT8	bHisBestCTGT, bHisActualCTGT, bHisCTGT, bMyCTGT;
	TacticalActor *pHim;

	dMyX = dMyY = dHisX = dHisY = -1.0;

	pHim = myThreatspOpponent;
	sHisGridNo = myThreatssGridNo;

	// THE FOLLOWING STUFF IS *VEERRRY SCAARRRY*, BUT SHOULD WORK.	IF YOU REALLY
	// HATE IT, THEN CHANGE ChanceToGetThrough() TO WORK FROM A GRIDNO TO GRIDNO

	// this is theoretical, and I'm not actually at sMyGridNo right now
	sMyRealGridNo = pMe->position().gridNo();		// remember where I REALLY am
	dMyX = pMe->position().worldX();
	dMyY = pMe->position().worldY();

	pMe->position().gridNo() = sMyGridNo;				// but pretend I'm standing at sMyGridNo
	ConvertGridNoToCenterCellXY( sMyGridNo, &sTempX, &sTempY );
	pMe->position().worldX() = (FLOAT) sTempX;
	pMe->position().worldY() = (FLOAT) sTempY;

	// if this is theoretical, and he's not actually at hisGrid right now
	if (pHim->position().gridNo() != sHisGridNo)
	{
		sHisRealGridNo = pHim->position().gridNo();		// remember where he REALLY is
		dHisX = pHim->position().worldX();
		dHisY = pHim->position().worldY();

		pHim->position().gridNo() = sHisGridNo;			// but pretend he's standing at sHisGridNo
		ConvertGridNoToCenterCellXY( sHisGridNo, &sTempX, &sTempY );
		pHim->position().worldX() = (FLOAT) sTempX;
		pHim->position().worldY() = (FLOAT) sTempY;
	}


	if (InWaterOrGas(pHim,sHisGridNo))
	{
		bHisActualCTGT = 0;
	}
	else
	{
		// optimistically assume we'll be behind the best cover available at this spot
		bHisActualCTGT = CalcWorstCTGTForPosition( pHim, pMe->identity().id(), sMyGridNo, pMe->position().level(), iMyAPsLeft );
	}

	// normally, that will be the cover I'll use, unless worst case over-rides it
	bHisCTGT = bHisActualCTGT;

	// only calculate his best case CTGT if there is room for improvement!
	if (bHisActualCTGT < 100)
	{
		// if we didn't remember his real gridno earlier up above, we got to now,
		// because calculating worst case is about to play with it in a big way!
		if (TileIsOutOfBounds(sHisRealGridNo))
		{
			sHisRealGridNo = pHim->position().gridNo();		// remember where he REALLY is
			dHisX = pHim->position().worldX();
			dHisY = pHim->position().worldY();
		}

		// calculate where my cover is worst if opponent moves just 1 tile over
		bHisBestCTGT = CalcBestCTGT(pHim, pMe->identity().id(), sMyGridNo, pMe->position().level(), iMyAPsLeft);

		// if he can actually improve his CTGT by moving to a nearby gridno
		if (bHisBestCTGT > bHisActualCTGT)
		{
			// he may not take advantage of his best case, so take only 2/3 of best
			bHisCTGT = ((2 * bHisBestCTGT) + bHisActualCTGT) / 3;
		}
	}

	// if my intended gridno is in water or gas, I can't attack at all from there
	// here, for smoke, consider bad
	if (InWaterGasOrSmoke(pMe,sMyGridNo))
	{
		bMyCTGT = 0;
	}
	else
	{
		// put him at sHisGridNo if necessary!
		if (pHim->position().gridNo() != sHisGridNo )
		{
			pHim->position().gridNo() = sHisGridNo;
			ConvertGridNoToCenterCellXY( sHisGridNo, &sTempX, &sTempY );
			pHim->position().worldX() = (FLOAT) sTempX;
			pHim->position().worldY() = (FLOAT) sTempY;
		}

		// let's not assume anything about the stance the enemy might take, so take an average
		// value... no cover give a higher value than partial cover
		bMyCTGT = CalcAverageCTGTForPosition( pMe, pHim->identity().id(), sHisGridNo, pHim->position().level(), iMyAPsLeft );

		// since NPCs are too dumb to shoot "blind", ie. at opponents that they
		// themselves can't see (mercs can, using another as a spotter!), if the
		// cover is below the "see_thru" threshold, it's equivalent to perfect cover!
		if (bMyCTGT < SEE_THRU_COVER_THRESHOLD)
		{
			bMyCTGT = 0;
		}
	}

	// UNDO ANY TEMPORARY "DAMAGE" DONE ABOVE
	pMe->position().gridNo() = sMyRealGridNo;		// put me back where I belong!
	pMe->position().worldX() = dMyX;						// also change the 'x'
	pMe->position().worldY() = dMyY;						// and the 'y'

	if (!TileIsOutOfBounds(sHisRealGridNo))
	{
		pHim->position().gridNo() = sHisRealGridNo;		// put HIM back where HE belongs!
		pHim->position().worldX() = dHisX;					// also change the 'x'
		pHim->position().worldY() = dHisY;					// and the 'y'
	}


	// these value should be < 1 million each
	float HisPosValue = (float) (bHisCTGT * myThreatsiValue * myThreatsiAPs);
	float MyPosValue =	(float) (bMyCTGT *	iMyThreat * iMyAPsLeft);

	// try to account for who outnumbers who: the side with the advantage thus
	// (hopefully) values offense more, while those in trouble will play defense
	if (pHim->awareness().opponentCount() > 1)
	{
		HisPosValue /= pHim->awareness().opponentCount();
	}

	if (pMe->awareness().opponentCount() > 1)
	{
		MyPosValue /= pMe->awareness().opponentCount();
	}


 // if my positional value is worth something at all here
 if (MyPosValue > 0.0)
	{
	// if I CAN'T crouch when I get there, that makes it significantly less
	// appealing a spot (how much depends on range), so that's a penalty to me
	//ADB and if I'm not already crouching
	if (iMyAPsLeft < AP_CROUCH && movementMode != SWATTING)
	 // subtract another 1 % penalty for NOT being able to crouch per tile
	 // the farther away we are, the bigger a difference crouching will make!
	 MyPosValue -= ((MyPosValue * (AIM_PENALTY_TARGET_CROUCHED + (iRange / CELL_X_SIZE))) / 100);
	}

	// the farther apart we are, the less important the cover differences are
	// the less certain his position, the less important cover differences are
	float ReductionFactor = float (((MAX_THREAT_RANGE - iRange) * myThreatsiCertainty) /
		 (MAX_THREAT_RANGE * myThreatsiCertainty));

	int iCoverValue = (int) (((HisPosValue - MyPosValue) / HisPosValue) * ReductionFactor);

	return( max(iCoverValue, 0) );
}
#endif //#ifdef ASTAR_USING_EXTRACOVER

void AStarPathfinder::InitVehicle()
{
	fMultiTile = ((pSoldier->status().flags() & SOLDIER_MULTITILE) != 0);
	if (fMultiTile)
	{
		// Get animation surface...
		// Chris_C... change this to use parameter.....
		UINT16 usAnimSurface = DetermineSoldierAnimationSurface( pSoldier, movementMode );
		// Get structure ref...
		pStructureFileRef = GetAnimationStructureRef( pSoldier->identity().id(), usAnimSurface, movementMode );

		if ( pStructureFileRef )
		{
			fContinuousTurnNeeded = ( ( pSoldier->status().flags() & (SOLDIER_MONSTER | SOLDIER_ANIMAL | SOLDIER_VEHICLE) ) != 0 );

			/*
			//bool fVehicle = ( (pSoldier->status().flags() & SOLDIER_VEHICLE) != 0 );
			if (fVehicle && pSoldier->movement().reverse())
			{
				fReverse = TRUE;
			}
			if (fVehicle || pSoldier->identity().bodyType() == COW || pSoldier->identity().bodyType() == BLOODCAT) // or a vehicle
			{
				fTurnSlow = TRUE;
			}
			*/
			if ( gfEstimatePath )
			{
				bOKToAddStructID = IGNORE_PEOPLE_STRUCTURE_ID;
			}
			else if ( pSoldier->renderBindings().levelNode() != NULL && pSoldier->renderBindings().levelNode()->pStructureData != NULL )
			{
				bOKToAddStructID = pSoldier->renderBindings().levelNode()->pStructureData->usStructureID;
			}
			else
			{
				bOKToAddStructID = INVALID_STRUCTURE_ID;
			}

		}
		else
		{
			// turn off multitile pathing
			fMultiTile = FALSE;
			fContinuousTurnNeeded = FALSE;
		}
	}
	else
	{
		fContinuousTurnNeeded = FALSE;
	}
	return;
}

int AStarPathfinder::VehicleObstacleCheck()
{
	/*
	if (fTurnSlow) {
		if (iLastDir == iPrevToLastDir) {
			if ( iCnt != iLastDir && iCnt != gOneCDirection[ iLastDir ] && iCnt != gOneCCDirection[ iLastDir ]) {
				goto NEXTDIR;
			}
		}
		else {
			if ( iCnt != iLastDir ) {
				goto NEXTDIR;
			}
		}
	}
	*/

	int iStructIndex;
	if ( bLoopState == LOOPING_REVERSE )
	{
		iStructIndex = gOppositeDirection[ gOneCDirection[ direction ] ];
	}
	else {
		iStructIndex = gOneCDirection[ direction ];
	}

	if (fMultiTile)
	{
		if ( fContinuousTurnNeeded )
		{
			if ( direction != lastDir )
			{
				if ( !OkayToAddStructureToWorld( CurrentNode, onRooftop, &(pStructureFileRef->pDBStructureRef[ iStructIndex ]), bOKToAddStructID ) ) 
				{
					// we have to abort this loop and possibly reset the loop conditions to
					// search in the other direction (if we haven't already done the other dir)
					if (bLoopState == LOOPING_CLOCKWISE)
					{
						startDir = lastDir;
						endDir = direction;
						bLoopState = LOOPING_COUNTERCLOCKWISE; // backwards
						// when we go to the bottom of the loop, iLoopIncrement will be added to iCnt
						// which is good since it avoids duplication of effort
						direction = startDir;
						return 1;
						//goto NEXTDIR;
					}
					else if ( bLoopState == LOOPING_COUNTERCLOCKWISE && !fCheckedBehind )
					{
						// check rear dir
						bLoopState = LOOPING_REVERSE;

						// NB we're stuck with adding 1 to the loop counter down below so configure to accomodate...
						//iLoopStart = (iLastDir + (MAXDIR / 2) - 1) % MAXDIR;
						startDir = gOppositeDirection[ gOneCCDirection[ lastDir ] ];
						endDir = (startDir + 2) % MAXDIR;
						direction = startDir;
						fCheckedBehind = TRUE;
						return 1;
						//goto NEXTDIR;
					}
					else
					{
						// done
						//goto ENDOFLOOP;
						return 2;
					}

				}
			}
		}//end fContinuousTurnNeeded

		// check to make sure it's okay for us to turn to the new direction in our current tile

		// vehicle test for obstacles: prevent movement to next tile if
		// a tile covered by the vehicle in that position & direction
		// has an obstacle in it

		// because of the order in which animations are stored (dir 7 first,
		// then 0 1 2 3 4 5 6), we must subtract 1 from the direction
		// ATE: Send in our existing structure ID so it's ignored!
		// 0verhaul:  The turn happens before the move, and the check for change dir happens on the turn.  So
		// we have to check whether the struct can be added at the PARENT node, as well as the intended new node.
		if (!OkayToAddStructureToWorld( ParentNode, onRooftop, &(pStructureFileRef->pDBStructureRef[ iStructIndex ]), bOKToAddStructID ) ||
			!OkayToAddStructureToWorld( CurrentNode, onRooftop, &(pStructureFileRef->pDBStructureRef[ iStructIndex ]), bOKToAddStructID )) 
		{
			return 1;
			//goto NEXTDIR;
		}
	}
	return 0;
}

bool AStarPathfinder::WantToTraverse()
{

	// 0verhaul:	Cannot change direction over a fence!
	// Decided on a different way to handle this
	//if (GetPrevCost(ParentNode) == TRAVELCOST_FENCE && GetDirection(ParentNode) != direction)
	//{
	//	return false;
	//}

	if ( fVisitSpotsOnlyOnce && GetAStarStatus(CurrentNode) != AStar_Init ) 
	{
		// on a "reachable" test, never revisit locations, even if open!
		return false;
	}

	//checks distance, mines, cliffs
	if (gubNPCDistLimitSq) 
	{
		if ( gfNPCCircularDistLimit )
		{
			if (PythSpacesAway( StartNode, CurrentNode) > gubNPCDistLimitSq) 
			{
				return false;
			}
		}
		else
		{
			if (SpacesAway( StartNode, CurrentNode) > gubNPCDistLimit)
			{
				return false;
			}
		}
	}

	// AI check for mines
	if ( gpWorldLevelData[CurrentNode].uiFlags & MAPELEMENT_ENEMY_MINE_PRESENT && pSoldier->roster().side() != 0)
	{
		return false;
	}

	// WANNE: Know mines (for enemy or player) do not explode - BEGIN
	if ( gpWorldLevelData[CurrentNode].uiFlags & (MAPELEMENT_ENEMY_MINE_PRESENT | MAPELEMENT_PLAYER_MINE_PRESENT) ) 
	{
		if (pSoldier->roster().side() == 0)
		{
			// For our team, skip a location with a known mines unless it is the end of our
			// path; for others on our side, skip such locations completely;
			if (pSoldier->roster().team() != gbPlayerNum || CurrentNode != DestNode)
			{
				if (gpWorldLevelData[CurrentNode].uiFlags & MAPELEMENT_PLAYER_MINE_PRESENT) 
				{
					return false;
				}
			}
		}
		else
		{
			// For the enemy, always skip known mines
			if (gpWorldLevelData[CurrentNode].uiFlags & MAPELEMENT_ENEMY_MINE_PRESENT) 
			{
				return false;
			}
		}
	}
	// WANNE: - END

	//ATE: Movement onto cliffs? Check vs the soldier's gridno height
	// CJC: PREVIOUS LOCATION's height
	if ( gpWorldLevelData[ CurrentNode ].sHeight != gpWorldLevelData[ ParentNode ].sHeight ) 
	{
		return false;
	}
	
	///ddd{ 
	if(gGameExternalOptions.bNewTacticalAIBehavior)
	{
		// don't walk over corpses. TODO: only avoid in 80% ?
		if ( ( IsJa2TacticalTurnBasedCombat() )
				&& pSoldier->roster().team() == ENEMY_TEAM
				//&& IsCorpseAtGridNo( CurrentNode, pSoldier->position().level() )
				&& gubIsCorpseThere[CurrentNode]
				)
			return false;

		//from NightOps // elite AI will not walk on illuminated tiles, which are seen by the enemy
		if( ( IsJa2TacticalTurnBasedCombat() )
			&& pSoldier->roster().team() == ENEMY_TEAM && pSoldier->identity().profile() == NO_PROFILE
			&& pSoldier->aiPlanning().action() != AI_ACTION_LEAVE_WATER_GAS
			//&& (pSoldier->roster().soldierClass() == SOLDIER_CLASS_ELITE
			//|| ( (pSoldier->roster().soldierClass() == SOLDIER_CLASS_ARMY
			//		|| pSoldier->roster().soldierClass() == SOLDIER_CLASS_ADMINISTRATOR)
			//		&& (BOOLEAN)(Random( 100 ) < 50)  ))
			//&& InLightAtNight((INT16)CurrentNode, gpWorldLevelData[ CurrentNode ].sHeight)
			&& gubWorldTileInLight[CurrentNode]
			&& gubMerkCanSeeThisTile[CurrentNode]
			)
		{
			return false;
			//ScreenMsg( MSG_FONT_YELLOW, MSG_INTERFACE, L"svet!" );
		}
	}
	///ddd}

	return true;
}//end CanTraverse

bool AStarPathfinder::IsSomeoneInTheWay()
{
	// if contemplated tile is NOT final dest and someone there, disqualify route
	// when doing a reachable test, ignore all locations with people in them
	if (fPathAroundPeople && ( (CurrentNode != DestNode) || fCopyReachable) )
	{
		// ATE: ONLY cancel if they are moving.....
		UINT16 ubMerc = WhoIsThere2( CurrentNode, pSoldier->position().level());
		if ( ubMerc < NOBODY && ubMerc != pSoldier->identity().id() )
		{
			return true;
		}
	}
	return false;
}


INT8 RandomSkipListLevel( void )
{
	INT8 bLevel = 1;

	while( (moveAdmissionRandom ? moveAdmissionRandom->next(4) : Random(4)) == 0 &&
		bLevel < iMaxSkipListLevel - 1)
	{
		bLevel++;
	}
	return( bLevel );
}

void ReconfigurePathAI( INT32 iNewMaxSkipListLevel, INT32 iNewMaxTrailTree, INT32 iNewMaxPathQ )
{
	// make sure the specified parameters are reasonable
	iNewMaxSkipListLevel = __max( iNewMaxSkipListLevel, ABSMAX_SKIPLIST_LEVEL );
	iNewMaxTrailTree = __max( iNewMaxTrailTree, ABSMAX_TRAIL_TREE );
	iNewMaxPathQ = __max( iNewMaxPathQ, ABSMAX_PATHQ );
	// assign them
	iMaxSkipListLevel = iNewMaxSkipListLevel;
	iMaxTrailTree = iNewMaxTrailTree;
	iMaxPathQ = iNewMaxPathQ;
	// relocate the head of the closed list to the end of the array portion being used
	pClosedHead = &(pathQ[QPOOLNDX]);
	memset( pClosedHead, 0, sizeof( path_t ) );
}

void RestorePathAIToDefaults( void )
{
	iMaxSkipListLevel = MAX_SKIPLIST_LEVEL;
	iMaxTrailTree = MAX_TRAIL_TREE;
	iMaxPathQ = MAX_PATHQ;
	// relocate the head of the closed list to the end of the array portion being used
	pClosedHead = &(pathQ[QPOOLNDX]);
	memset( pClosedHead, 0, sizeof( path_t ) );
}

//dnl ch50 071009
static void FreePathAIBuffers()
{
	pathAiOwnerThread = {};
	if (guiPathingData) { MemFree(guiPathingData); guiPathingData = nullptr; }
	if (guiPlottedPath) { MemFree(guiPlottedPath); guiPlottedPath = nullptr; }
	if (pathQ) { MemFree(pathQ); pathQ = nullptr; }
	if (trailCostUsed) { MemFree(trailCostUsed); trailCostUsed = nullptr; }
	if (trailCost) { MemFree(trailCost); trailCost = nullptr; }
	if (trailTree) { MemFree(trailTree); trailTree = nullptr; }
	pQueueHead = nullptr;
	pClosedHead = nullptr;
	ASTAR::AStarPathfinder::GetInstance().FreeAStarData();
}

BOOLEAN InitPathAI(void)
{
	// Make reinitialization deterministic and ensure a prior partial setup cannot
	// leak into the new world-sized allocation set.
	FreePathAIBuffers();
	guiPathingData = (UINT32*)MemAlloc(MAX_PATH_DATA_LENGTH * sizeof(UINT32));
	guiPlottedPath = (UINT32*)MemAlloc(MAX_PATH_DATA_LENGTH * sizeof(UINT32));
	pathQ = (path_t*)MemAlloc(ABSMAX_PATHQ * sizeof(path_t));
	trailCost = (UINT16*)MemAlloc(WORLD_MAX * sizeof(TRAILCELLTYPE));
	trailCostUsed = (UINT8*)MemAlloc(WORLD_MAX);
	trailTree = (trail_t*)MemAlloc(ABSMAX_TRAIL_TREE * sizeof(trail_t));
	if(!guiPlottedPath || !guiPathingData || !pathQ || !trailCost || !trailCostUsed || !trailTree)
	{
		FreePathAIBuffers();
		return(FALSE);
	}
	pQueueHead = &pathQ[QHEADNDX];
	pClosedHead = &pathQ[QPOOLNDX];
	memset(trailCostUsed, 0, WORLD_MAX);
	// Size the A* closed-list buffer to the just-loaded world (mirrors the
	// gpWorldLevelData / trailCost WORLD_MAX allocations done for this sector).
	if (!ASTAR::AStarPathfinder::GetInstance().AllocateAStarData())
	{
		FreePathAIBuffers();
		return(FALSE);
	}
	RestorePathAIToDefaults();
	pathAiOwnerThread = std::this_thread::get_id();
	return(TRUE);
}

void ShutDownPathAI(void)
{
	FreePathAIBuffers();
}

///////////////////////////////////////////////////////////////////////
//	FINDBESTPATH													/
////////////////////////////////////////////////////////////////////////
INT32 FindBestPath(TacticalActor *s , INT32 sDestination, INT8 bLevel, INT16 usMovementMode, INT8 bCopy, UINT8 fFlags )
{
	s->runtime().pendingAction.pathSearchSourceGrid = s->position().gridNo();
	Ja2SoldierRepository& soldiers = GetJa2SoldierRepository();

	if (gGameSettings.fOptions[TOPTION_ALT_PATHFINDING])
	{
		int retVal = ASTAR::AStarPathfinder::GetInstance().GetPath(s, sDestination, bLevel, usMovementMode, bCopy, fFlags);

		if (retVal || TileIsOutOfBounds(sDestination)) {
			return retVal;
		}
		else {
			DebugMsg( TOPIC_JA2, DBG_LEVEL_0, String( "ASTAR path failed!" ) );
		}

		//	if (TileIsOutOfBounds(sDestination))
		{
			return 0;
		}
	}
	else
	{
	//__try
	//{
	INT32 iDestination = sDestination, iOrigination;
	INT32 iCnt=-1, iStructIndex;
	INT32 iLoopStart = 0, iLoopEnd = 0;
	INT8	bLoopState = LOOPING_CLOCKWISE;
	//BOOLEAN fLoopForwards = FALSE;
	BOOLEAN	fCheckedBehind = FALSE;
	SoldierID	ubMerc;
	INT32 iDestX,iDestY, iLocX, iLocY, dx, dy;
	INT32	newLoc,curLoc;
	//INT32 curY;
	INT32 curCost,newTotCost,nextCost;
	INT32	sCurPathNdx;
	INT32 prevCost;
	INT32 iWaterToWater;
	INT16 ubCurAPCost,ubAPCost;
	INT16 ubNewAPCost=0;
		//BOOLEAN fTurnSlow = FALSE;
		//BOOLEAN fReverse = FALSE; // stuff for vehicles turning
		BOOLEAN fMultiTile, fVehicle;
		//INT32 iLastDir, iPrevToLastDir;
		//INT8 bVehicleCheckDir;
		//UINT16 adjLoc;
		STRUCTURE_FILE_REF * pStructureFileRef=NULL;
		UINT16							usAnimSurface;
		//INT32 iCnt2, iCnt3;
		BOOLEAN fVehicleIgnoreObstacles = FALSE;

	INT32			iLastDir = 0;

	path_t *	pNewPtr;
	path_t *	pCurrPtr;

	path_t *	pUpdate[ABSMAX_SKIPLIST_LEVEL];
	path_t *	pCurr;
	path_t *	pNext;
	path_t *	pDel;
	UINT32		uiCost;
	INT32			iCurrLevel, iLoop;

	BOOLEAN		fHiddenStructVisible;				// Used for hidden struct visiblity
	UINT16		usOKToAddStructID=0;

	BOOLEAN		fCopyReachable;
	BOOLEAN		fCopyPathCosts;
	BOOLEAN		fVisitSpotsOnlyOnce;
	INT32			iOriginationX, iOriginationY, iX, iY;

	BOOLEAN		fTurnBased;
	BOOLEAN		fPathingForPlayer;
	INT32			iDoorGridNo=-1;
	BOOLEAN		fDoorIsObstacleIfClosed= 0; // if false, door is obstacle if it is open
	DOOR_STATUS *	pDoorStatus;
	DOOR *				pDoor;
	STRUCTURE *		pDoorStructure;
	BOOLEAN		fDoorIsOpen = FALSE;
	BOOLEAN		fNonSwimmer;
	BOOLEAN		fPathAroundPeople;
	BOOLEAN		fConsiderPersonAtDestAsObstacle;
	BOOLEAN		fGoingThroughDoor = FALSE; // for one tile
	BOOLEAN		fContinuousTurnNeeded;
	BOOLEAN		fCloseGoodEnough;
	UINT16	usMovementModeToUseForAPs;
	INT16			sClosePathLimit = 0;

#ifdef PATHAI_SKIPLIST_DEBUG
	CHAR8				zTempString[1000], zTS[50];
#endif

#ifdef PATHAI_VISIBLE_DEBUG
	UINT16		usCounter = 0;
#endif

	fVehicle = FALSE;
	iOriginationX = iOriginationY = 0;
	iOrigination = s->position().gridNo();
/*
//dnl??? ch53 111009
if(!GridNoOnVisibleWorldTile(iOrigination))
{
	SendFmtMsg("shuuu=%d,%d", s->identity().id(), iOrigination);//dnl???
//bad!!!	return(0);
}
if(!GridNoOnVisibleWorldTile(iDestination))
{
//iDestination != (guiWorldCols*guiWorldRows)
	SendFmtMsg("blaaa=%d,%d", s->identity().id(), iDestination);//dnl???
//bad!!!	return(0);
}
*/
	if(TileIsOutOfBounds(sDestination) && sDestination != GRIDSIZE)//dnl ch50 071009 GRIDSIZE is use when want to travel all over the map, one of useage is when seeking suitable place for edge points
	{
		return(0); // There is no path to nowhere, because everywhere you can go is somewhere!
	}
	else if(sDestination < GRIDSIZE && !GridNoOnVisibleWorldTile(iDestination))//dnl ch53 111009
	{
		return(0);
	}

	if ( TileIsOutOfBounds( iOrigination ) )
	{
		#ifdef JA2BETAVERSION
			ScreenMsg( FONT_MCOLOR_RED, MSG_TESTVERSION, L"ERROR!	Trying to calculate path from off-world gridno %d to %d", iOrigination, sDestination );
		#endif
		return( 0 );
	}
	else if (!GridNoOnVisibleWorldTile( iOrigination ))
	{
		#ifdef JA2BETAVERSION
			if(!is_networked)ScreenMsg( FONT_MCOLOR_RED, MSG_TESTVERSION, L"ERROR!	Trying to calculate path from non-visible gridno %d to %d", iOrigination, sDestination );
		#endif
		return( 0 );
	}
	else if (s->position().level() != bLevel)
	{
		// pathing to a different level... bzzzt!
		return( 0 );
	}

	if ( gubGlobalPathFlags )
	{
		fFlags |= gubGlobalPathFlags;
	}

	fTurnBased = ( IsJa2TacticalTurnBasedCombat() );

	fPathingForPlayer = ( (s->roster().team() == gbPlayerNum) && (!gTacticalStatus.fAutoBandageMode) && !(s->status().flags() & SOLDIER_PCUNDERAICONTROL) );

	// Flugente: nonswimmers are those who are not mercs and not boats
	fNonSwimmer = !(IS_MERC_BODY_TYPE( s ) );

	if ( fNonSwimmer )
	{
		if ( Water( sDestination, bLevel ) )
		{
			return( 0 );
		}
	}
	fPathAroundPeople = ( (fFlags & PATH_THROUGH_PEOPLE) == 0 );

	// anv: vehicles can drive through people and structures if shift is pressed 
	// (or rather route through can be planned, actual driving through is dependent on SOLDIER_RAM_THROUGH_OBSTACLES flag set in Handle UI)
	if ( _KeyDown( SHIFT ) && fPathingForPlayer && ( s->status().flags() & SOLDIER_VEHICLE ) )
	{
		fVehicleIgnoreObstacles = TRUE;
	}
	// AI can't press shift, let's assume only tanks ram through (we wouldn't want AI cars to get destroyed kamikazing through walls, no matter how funny that would be)
	else if ( !fPathingForPlayer && ARMED_VEHICLE( s ) )
	{
		fVehicleIgnoreObstacles = TRUE;
	}
	if( fVehicleIgnoreObstacles && 
		((gGameExternalOptions.fAllowCarsDrivingOverPeople && !ARMED_VEHICLE( s )) ||
		(gGameExternalOptions.fAllowTanksDrivingOverPeople && ARMED_VEHICLE( s ))) )
	{
		fPathAroundPeople = FALSE;
	}

	fCloseGoodEnough = ( (fFlags & PATH_CLOSE_GOOD_ENOUGH) != 0);
	if ( fCloseGoodEnough )
	{
		sClosePathLimit = __min( PythSpacesAway( s->position().gridNo(), sDestination ) - 1,  PATH_CLOSE_RADIUS );
		if ( sClosePathLimit <= 0 )
		{
			return( 0 );
		}
	}

	fConsiderPersonAtDestAsObstacle = (BOOLEAN)( fPathingForPlayer && fPathAroundPeople && !(fFlags & PATH_IGNORE_PERSON_AT_DEST) );

	if (bCopy >= COPYREACHABLE)
	{
		fCopyReachable = TRUE;
		fCopyPathCosts = (bCopy == COPYREACHABLE_AND_APS);
		fVisitSpotsOnlyOnce = (bCopy == COPYREACHABLE);
		// make sure we aren't trying to copy path costs for an area greater than the AI array...
		if (fCopyPathCosts && gubNPCDistLimit > AI_PATHCOST_RADIUS)
		{
			// oy!!!! dis no supposed to happen!
			gubNPCDistLimit = AI_PATHCOST_RADIUS;
		}
	}
	else
	{
		fCopyReachable = FALSE;
		fCopyPathCosts = FALSE;
		fVisitSpotsOnlyOnce = FALSE;
	}

	gubNPCPathCount++;

	if (gubGlobalPathCount == 255)
	{
		// reset arrays!
		memset( trailCostUsed, 0, WORLD_MAX );
		gubGlobalPathCount = 1;
	}
	else
	{
		gubGlobalPathCount++;
	}

	// only allow nowhere destination if distance limit set	
	if (TileIsOutOfBounds(sDestination))
	{
		/*
		if (gubNPCDistLimit == 0)
		{
			return( FALSE );
		}
		*/
	}
	else
	{
		// the very first thing to do is make sure the destination tile is reachable
		if (!NewOKDestination( s, sDestination, fConsiderPersonAtDestAsObstacle, bLevel ))
		{
			gubNPCAPBudget = 0;
			gubNPCDistLimit = 0;
			return( FALSE );
		}

		if (sDestination == s->position().gridNo())
		{
			return( FALSE );
		}
	}

	if (gubNPCAPBudget)
	{
		ubAPCost = MinAPsToStartMovement( s, usMovementMode );
		if (ubAPCost > gubNPCAPBudget)
		{
			gubNPCAPBudget = 0;
			gubNPCDistLimit = 0;
			return( 0 );
		}
		else
		{
			gubNPCAPBudget = gubNPCAPBudget - ubAPCost;
		}
	}

#ifdef COUNT_PATHS
	guiTotalPathChecks++;
#endif


	fMultiTile = ((s->status().flags() & SOLDIER_MULTITILE) != 0);
	if (fMultiTile)
	{
		// Get animation surface...
		// Chris_C... change this to use parameter.....
		usAnimSurface = DetermineSoldierAnimationSurface( s, usMovementMode );
		// Get structure ref...
		pStructureFileRef = GetAnimationStructureRef( s->identity().id(), usAnimSurface, usMovementMode );

		if ( pStructureFileRef )
		{
			fVehicle = ( (s->status().flags() & SOLDIER_VEHICLE) != 0 );

			fContinuousTurnNeeded = ( ( s->status().flags() & (SOLDIER_MONSTER | SOLDIER_ANIMAL | SOLDIER_VEHICLE) ) != 0 );

			/*
			if (fVehicle && s->movement().reverse())
			{
				fReverse = TRUE;
			}
			*/
			/*
			if (fVehicle || s->ubBodyType == COW || s->ubBodyType == BLOODCAT) // or a vehicle
			{
				fTurnSlow = TRUE;
			}
			*/
			if ( gfEstimatePath )
			{
				usOKToAddStructID = IGNORE_PEOPLE_STRUCTURE_ID;
			}
			else if ( s->renderBindings().levelNode() != NULL && s->renderBindings().levelNode()->pStructureData != NULL )
			{
				usOKToAddStructID = s->renderBindings().levelNode()->pStructureData->usStructureID;
			}
			else
			{
				usOKToAddStructID = INVALID_STRUCTURE_ID;
			}
			if( fVehicleIgnoreObstacles )
			{
				usOKToAddStructID = VEHICLE_IGNORE_OBSTACLES_STRUCTURE_ID;
			}

		}
		else
		{
			// turn off multitile pathing
			fMultiTile = FALSE;
			fContinuousTurnNeeded = FALSE;
		}

	}
	else
	{
		fContinuousTurnNeeded = FALSE;
	}


	if (!fContinuousTurnNeeded)
	{
		iLoopStart = 0;
		iLoopEnd = 0;
		bLoopState = LOOPING_CLOCKWISE;
	}

	ubCurAPCost = 0;
	queRequests = 2;

	//initialize the path data structures
	memset( pathQ, 0, iMaxPathQ * sizeof( path_t ) );
	memset( trailTree, 0, iMaxTrailTree * sizeof( trail_t ) );

#if defined( PATHAI_VISIBLE_DEBUG )
	if (gfDisplayCoverValues && gfDrawPathPoints)
	{
		memset( gsCoverValue, 0x7F, sizeof( INT16 ) * WORLD_MAX );
	}
#endif

	bSkipListLevel = 1;
	iSkipListSize = 0;
	iClosedListSize = 0;

	trailTreeNdx=0;

	//set up common info
	if (fCopyPathCosts)
	{
		iOriginationY = (iOrigination / WORLD_COLS);
		iOriginationX = (iOrigination % WORLD_COLS);
	}

	iDestY = (iDestination / WORLD_COLS);
	iDestX = (iDestination % WORLD_COLS);

	// if origin and dest is water, then user wants to stay in water!
	// so, check and set waterToWater flag accordingly	
	if (TileIsOutOfBounds(iDestination))
	{
		iWaterToWater = 0;
	}
	else
	{
		if (ISWATER(gubWorldMovementCosts[iOrigination][0][bLevel]) && ISWATER(gubWorldMovementCosts[iDestination][0][bLevel]))
			iWaterToWater = 1;
		else
			iWaterToWater = 0;
	}

	//setup Q and first path record

	SETLOC( *pQueueHead, iOrigination );
	pQueueHead->usCostSoFar	= MAXCOST;
	pQueueHead->bLevel			= (INT8) (iMaxSkipListLevel - 1);

	pClosedHead->pNext[0] = pClosedHead;
	pClosedHead->pNext[1] = pClosedHead;

	//setup first path record
	iLocY = iOrigination / WORLD_COLS;
	iLocX = iOrigination % WORLD_COLS;

	SETLOC( pathQ[1], iOrigination );
	pathQ[1].sPathNdx						= 0;
	pathQ[1].usCostSoFar				= 0;
	if ( fCopyReachable )
	{
		pathQ[1].usCostToGo					= 100;
	}
	else
	{
		pathQ[1].usCostToGo					= REMAININGCOST( &(pathQ[1]) );
	}
	pathQ[1].usTotalCost				= pathQ[1].usCostSoFar + pathQ[1].usCostToGo;
	pathQ[1].ubLegDistance			= LEGDISTANCE( iLocX, iLocY, iDestX, iDestY );
	pathQ[1].bLevel							= 1;
	pQueueHead->pNext[0] = &( pathQ[1] );
	iSkipListSize++;

	trailTreeNdx						=	0;
	trailCost[iOrigination]	=	0;
	pCurrPtr											= pQueueHead->pNext[0];
	pCurrPtr->sPathNdx						= trailTreeNdx;
	trailTreeNdx++;

	// sevenfm: moved calculations out of loop
	UINT16 usBackpackPenalty = 0;

	if (UsingNewInventorySystem() && gGameExternalOptions.fBackPackWeightLowersAP)
	{
		INT8 bSlot = FindBackpackOnSoldier(s);
		if (bSlot != ITEM_NOT_FOUND)
		{
			UINT16 usBPPenalty = APBPConstants[AP_MODIFIER_PACK];
			if (bSlot == BPACKPOCKPOS) //Backpack carried on back
			{
				OBJECTTYPE * pObj = &(s->inventory()[BPACKPOCKPOS]);
				UINT16 usBackPackWeight = CalculateObjectWeight(pObj);
				// CalculateObjectWeight checks for active LBE gear. Unfortunately our backpack is not active since we are carrying it.
				// Sounds not intuitive at all, active means the LBE caries items (marked with blue *), but when put on the LBE adittional slots of our soldier
				// are activated where something can be carried. So we have to add the weights of those slots as well.
				std::vector<INT8> vbLBESlots;
				GetLBESlots(BPACKPOCKPOS, vbLBESlots);
				for (UINT8 i = 0; i < vbLBESlots.size(); i++)
				{
					pObj = &(s->inventory()[vbLBESlots[i]]);
					usBackPackWeight += CalculateObjectWeight(pObj);
				}
				usBPPenalty = min((usBackPackWeight / 50), usBPPenalty); //1 AP penalty for each 5kg of weight up to the penalty defined by AP_MODIFIER_PACK (default = 4)
			}
			else //Backpack carried not on back (maybe somewhere inside another LBE or in Hand?)
			{
				//apply full penalty
			}
			usBackpackPenalty = usBPPenalty;
		}
	}

	// sevenfm: moved calculations out of loop
	// these soldier-invariant trait/equipment checks don't depend on the candidate tile/direction
	const bool fAthleticsReduce = ( gGameOptions.fNewTraitSystem && HAS_SKILL_TRAIT( s, ATHLETICS_NT ) );
	const bool fHasScubaFins = ( s->inventory()[LEGPOS].exists() && HasItemFlag( s->inventory()[LEGPOS].usItem, SCUBA_FINS ) );
	const bool fRiotShield = TacticalActorEquipment::hasEquippedRiotShield(*s);
	const bool fDragging = TacticalActorDragging::isDragging(*s);

	do
	{
		//remove the first and best path so far from the que
		pCurrPtr				= pQueueHead->pNext[0];
		curLoc		= pCurrPtr->iLocation;
		curCost		= pCurrPtr->usCostSoFar;
		sCurPathNdx = pCurrPtr->sPathNdx;

		// remember the cost used to get here...
		prevCost = gubWorldMovementCosts[ trailTree[ sCurPathNdx ].sGridNo ][ trailTree[ sCurPathNdx ].stepDir ][ bLevel ];

#if defined( PATHAI_VISIBLE_DEBUG )
		if (gfDisplayCoverValues && gfDrawPathPoints)
		{
			if (gsCoverValue[ curLoc ] > 0)
			{
				gsCoverValue[ curLoc ] *= -1;
			}
		}
#endif

		/*
		if (fTurnSlow)
		{
			if (pCurrPtr->pNext[0] == 0)
			{
				if (fReverse)
				{
					iLastDir = gOppositeDirection[s->ubDirection];
				}
				else
				{
					iLastDir = s->ubDirection;
				}
				// start prev-to-last dir at same as current (could cause a problem)
				iPrevToLastDir = iLastDir;
			}
			else
			{
				iPrevToLastDir = trailTree[trailTree[pCurrPtr->sPathNdx].nextLink].dirDelta;
				iLastDir = trailTree[pCurrPtr->sPathNdx].dirDelta;
			}

		}
		*/

		if (gubNPCAPBudget)
		{
			ubCurAPCost = pCurrPtr->ubTotalAPCost;
		}
		if (fCopyReachable && prevCost != TRAVELCOST_FENCE)
		{
			gpWorldLevelData[curLoc].uiFlags |= MAPELEMENT_REACHABLE;
			if (gubBuildingInfoToSet > 0)
			{
				gubBuildingInfo[ curLoc ] = gubBuildingInfoToSet;
			}
		}

		DELQUENODE( pCurrPtr );

		if ( trailCostUsed[curLoc] == gubGlobalPathCount && trailCost[curLoc] < curCost)
			goto NEXTDIR;

		//DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String( "PATHAI %d", curLoc ) );

		// 0verhaul:	Cannot change direction over a fence!
		if (prevCost == TRAVELCOST_FENCE)
		{
			iLoopStart = trailTree[pCurrPtr->sPathNdx].stepDir;
			if (bLoopState == LOOPING_CLOCKWISE) {
				iLoopEnd = gOneCCDirection[ iLoopStart];
			} else {
				iLoopEnd = gOneCDirection[ iLoopStart];
			}
		}
		else
		{
			iLoopStart = iLoopEnd = 0;
		}

		if (fContinuousTurnNeeded)
		{
			if (trailTreeNdx < 2)
			{
				iLastDir = s->position().direction();
			}
			else if ( trailTree[pCurrPtr->sPathNdx].fFlags & STEP_BACKWARDS )
			{
				iLastDir = gOppositeDirection[ trailTree[pCurrPtr->sPathNdx].stepDir ];
			}
			else
			{
				iLastDir = trailTree[pCurrPtr->sPathNdx].stepDir;
			}
			iLoopStart = iLastDir;
			iLoopEnd = iLastDir;
			bLoopState = LOOPING_CLOCKWISE;
			fCheckedBehind = FALSE;
		}

		//contemplate a new path in each direction
		//for ( iCnt = iLoopStart; iCnt != iLoopEnd; iCnt = (iCnt + iLoopIncrement) % MAXDIR )
		for ( iCnt = iLoopStart; ; )
		{
			/*
			if (fTurnSlow)
			{
				if (iLastDir == iPrevToLastDir)
				{
					if ( iCnt != iLastDir && iCnt != gOneCDirection[ iLastDir ] && iCnt != gOneCCDirection[ iLastDir ])
					{
						goto NEXTDIR;
					}
				}
				else
				{
					if ( iCnt != iLastDir )
					{
						goto NEXTDIR;
					}
				}
			}
			*/

			if ( bLoopState == LOOPING_REVERSE )
			{
				iStructIndex = gOppositeDirection[ gOneCDirection[ iCnt ] ];
			}
			else
			{
				iStructIndex = gOneCDirection[ iCnt ];
			}

			if (fMultiTile)
			{
				if ( fContinuousTurnNeeded )
				{
					if ( iCnt != iLastDir )
					{
						if ( !OkayToAddStructureToWorld( curLoc, bLevel, &(pStructureFileRef->pDBStructureRef[ iStructIndex ]), usOKToAddStructID, FALSE, s->identity().id() ) )
						{
							// we have to abort this loop and possibly reset the loop conditions to
							// search in the other direction (if we haven't already done the other dir)
							if (bLoopState == LOOPING_CLOCKWISE)
							{
								iLoopStart = iLastDir;
								iLoopEnd = iCnt;
								bLoopState = LOOPING_COUNTERCLOCKWISE; // backwards
								// when we go to the bottom of the loop, iLoopIncrement will be added to iCnt
								// which is good since it avoids duplication of effort
								iCnt = iLoopStart;
								goto NEXTDIR;
							}
							else if ( bLoopState == LOOPING_COUNTERCLOCKWISE && !fCheckedBehind )
							{
								// check rear dir
								bLoopState = LOOPING_REVERSE;

								// NB we're stuck with adding 1 to the loop counter down below so configure to accomodate...
								//iLoopStart = (iLastDir + (MAXDIR / 2) - 1) % MAXDIR;
								iLoopStart = gOppositeDirection[ gOneCCDirection[ iLastDir ] ];
								iLoopEnd = (iLoopStart + 2) % MAXDIR;
								iCnt = iLoopStart;
								fCheckedBehind = TRUE;
								goto NEXTDIR;
							}
							else
							{
								// done
								goto ENDOFLOOP;
							}

						}
					}
				}
				else if ( pStructureFileRef )
				{
					// check to make sure it's okay for us to turn to the new direction in our current tile
					if (!OkayToAddStructureToWorld( curLoc, bLevel, &(pStructureFileRef->pDBStructureRef[ iStructIndex ]), usOKToAddStructID ) )
					{
						goto NEXTDIR;
					}
				}
			}


			newLoc = curLoc + dirDelta[iCnt];

			if (newLoc < 0 || newLoc >= WORLD_MAX)
			{
				goto NEXTDIR;
			}

			if ( fVisitSpotsOnlyOnce && trailCostUsed[newLoc] == gubGlobalPathCount )
			{
				// on a "reachable" test, never revisit locations!
				goto NEXTDIR;
			}


			//if (gpWorldLevelData[newLoc].sHeight != ubLevel)
			//ATE: Movement onto cliffs? Check vs the soldier's gridno height
			// CJC: PREVIOUS LOCATION's height
			if ( gpWorldLevelData[ newLoc ].sHeight != gpWorldLevelData[ curLoc ].sHeight )
			{
				goto NEXTDIR;
			}

			if (gubNPCDistLimit)
			{
				if ( gfNPCCircularDistLimit )
				{
					if (PythSpacesAway( iOrigination, newLoc) > gubNPCDistLimit)
					{
						goto NEXTDIR;
					}
				}
				else
				{
					if (SpacesAway( iOrigination, newLoc) > gubNPCDistLimit)
					{
						goto NEXTDIR;
					}
				}
			}

			// AI check for mines
			if ( gpWorldLevelData[newLoc].uiFlags & MAPELEMENT_ENEMY_MINE_PRESENT && s->roster().side() != 0)
			{
				goto NEXTDIR;
			}

			// sevenfm: skip deep water if not in deep water already
			if (!(s->status().flags() & SOLDIER_PC) &&
				s->identity().profile() == NO_PROFILE &&
				s->aiBehavior().orders() != SEEKENEMY &&
				DeepWater(newLoc, bLevel) &&
				!DeepWater(s->position().gridNo(), bLevel) &&
				!FindNotDeepWaterNearby(newLoc, bLevel))
			{
				goto NEXTDIR;
			}

			// sevenfm: skip gas if not in gas already
			if ((!(s->status().flags() & SOLDIER_PC) || gTacticalStatus.fAutoBandageMode || s->status().flags() & SOLDIER_PCUNDERAICONTROL) &&
				InGasSpot(s, newLoc, bLevel) &&
				!InGasSpot(s, s->position().gridNo(), bLevel))
			{
				goto NEXTDIR;
			}

			// WANNE: Known mines (for enemy or player) do not explode - BEGIN
			if ( gpWorldLevelData[newLoc].uiFlags & (MAPELEMENT_ENEMY_MINE_PRESENT | MAPELEMENT_PLAYER_MINE_PRESENT) )
			{
				if (s->roster().side() == 0)
				{
					// For our team, skip a location with a known mines unless it is the end of our
					// path; for others on our side, skip such locations completely;
					if (s->roster().team() != gbPlayerNum || newLoc != iDestination)
					{
						if (gpWorldLevelData[newLoc].uiFlags & MAPELEMENT_PLAYER_MINE_PRESENT)
						{
							goto NEXTDIR;
						}
					}
				}
				else
				{
					// For the enemy, always skip known mines
					if (gpWorldLevelData[newLoc].uiFlags & MAPELEMENT_ENEMY_MINE_PRESENT)
					{
						goto NEXTDIR;
					}
				}
			}

			//how much is admission to the next tile
			if ( gfPathAroundObstacles && !fVehicleIgnoreObstacles )
			{
				nextCost = gubWorldMovementCosts[ newLoc ][ iCnt ][ bLevel ];

				//ATE:	Check for differences from reality
				// Is next cost an obstcale
				if ( nextCost == TRAVELCOST_HIDDENOBSTACLE )
				{
					if ( fPathingForPlayer )
					{
						// Is this obstcale a hidden tile that has not been revealed yet?
						if( DoesGridNoContainHiddenStruct( newLoc, &fHiddenStructVisible ) )
						{
							// Are we not visible, if so use terrain costs!
							if ( !fHiddenStructVisible )
							{
								// Set cost of terrain!
								nextCost = gTileTypeMovementCost[ gpWorldLevelData[ newLoc ].ubTerrainID ];
							}
						}
					}
				}
				else if ( nextCost == TRAVELCOST_NOT_STANDING )
				{
					// for path plotting purposes, use the terrain value
					nextCost = gTileTypeMovementCost[ gpWorldLevelData[ newLoc ].ubTerrainID ];
				}
				else if ( nextCost == TRAVELCOST_EXITGRID )
				{
					if (gfPlotPathToExitGrid)
					{
						// replace with terrain cost so that we can plot path, otherwise is obstacle
						nextCost = gTileTypeMovementCost[ gpWorldLevelData[ newLoc ].ubTerrainID ];
					}
				}
				else if ( nextCost == TRAVELCOST_FENCE && !canJumpFences(s))
				{
					goto NEXTDIR;
				}
				else if ( IS_TRAVELCOST_DOOR( nextCost ) )
				{

					// don't let anyone path diagonally through doors!
					if (iCnt & 1)
					{
						goto NEXTDIR;
					}

					switch( nextCost )
					{
						case TRAVELCOST_DOOR_CLOSED_HERE:
							fDoorIsObstacleIfClosed = TRUE;
							iDoorGridNo = newLoc;
							break;
						case TRAVELCOST_DOOR_CLOSED_N:
							fDoorIsObstacleIfClosed = TRUE;
							iDoorGridNo = newLoc + dirDelta[ NORTH ];
							break;
						case TRAVELCOST_DOOR_CLOSED_W:
							fDoorIsObstacleIfClosed = TRUE;
							iDoorGridNo = newLoc + dirDelta[ WEST ];
							break;
						case TRAVELCOST_DOOR_OPEN_HERE:
							fDoorIsObstacleIfClosed = FALSE;
							iDoorGridNo = newLoc;
							break;
						case TRAVELCOST_DOOR_OPEN_N:
							fDoorIsObstacleIfClosed = FALSE;
							iDoorGridNo = newLoc + dirDelta[ NORTH ];
							break;
						case TRAVELCOST_DOOR_OPEN_NE:
							fDoorIsObstacleIfClosed = FALSE;
							iDoorGridNo = newLoc + dirDelta[ NORTHEAST ];
							break;
						case TRAVELCOST_DOOR_OPEN_E:
							fDoorIsObstacleIfClosed = FALSE;
							iDoorGridNo = newLoc + dirDelta[ EAST ];
							break;
						case TRAVELCOST_DOOR_OPEN_SE:
							fDoorIsObstacleIfClosed = FALSE;
							iDoorGridNo = newLoc + dirDelta[ SOUTHEAST ];
							break;
						case TRAVELCOST_DOOR_OPEN_S:
							fDoorIsObstacleIfClosed = FALSE;
							iDoorGridNo = newLoc + dirDelta[ SOUTH ];
							break;
						case TRAVELCOST_DOOR_OPEN_SW:
							fDoorIsObstacleIfClosed = FALSE;
							iDoorGridNo = newLoc + dirDelta[ SOUTHWEST ];
							break;
						case TRAVELCOST_DOOR_OPEN_W:
							fDoorIsObstacleIfClosed = FALSE;
							iDoorGridNo = newLoc + dirDelta[ WEST ];
							break;
						case TRAVELCOST_DOOR_OPEN_NW:
							fDoorIsObstacleIfClosed = FALSE;
							iDoorGridNo = newLoc + dirDelta[ NORTHWEST ];
							break;
						case TRAVELCOST_DOOR_OPEN_N_N:
							fDoorIsObstacleIfClosed = FALSE;
							iDoorGridNo = newLoc + dirDelta[ NORTH ] + dirDelta[ NORTH ];
							break;
						case TRAVELCOST_DOOR_OPEN_NW_N:
							fDoorIsObstacleIfClosed = FALSE;
							iDoorGridNo = newLoc + dirDelta[ NORTHWEST ] + dirDelta[ NORTH ];
							break;
						case TRAVELCOST_DOOR_OPEN_NE_N:
							fDoorIsObstacleIfClosed = FALSE;
							iDoorGridNo = newLoc + dirDelta[ NORTHEAST ] + dirDelta[ NORTH ];
							break;
						case TRAVELCOST_DOOR_OPEN_W_W:
							fDoorIsObstacleIfClosed = FALSE;
							iDoorGridNo = newLoc + dirDelta[ WEST ] + dirDelta[ WEST ];
							break;
						case TRAVELCOST_DOOR_OPEN_SW_W:
							fDoorIsObstacleIfClosed = FALSE;
							iDoorGridNo = newLoc + dirDelta[ SOUTHWEST ] + dirDelta[ WEST ];
							break;
						case TRAVELCOST_DOOR_OPEN_NW_W:
							fDoorIsObstacleIfClosed = FALSE;
							iDoorGridNo = newLoc + dirDelta[ NORTHWEST ] + dirDelta[ WEST ];
							break;
						default:
							break;
					}

					if ( fPathingForPlayer && gpWorldLevelData[ iDoorGridNo ].ubExtFlags[0] & MAPELEMENT_EXT_DOOR_STATUS_PRESENT )
					{
						// check door status
						pDoorStatus = GetDoorStatus( iDoorGridNo );
						if (pDoorStatus)
						{
							fDoorIsOpen = (pDoorStatus->ubFlags & DOOR_PERCEIVED_OPEN) != 0;
						}
						else
						{
							// door destroyed?
							nextCost = gTileTypeMovementCost[ gpWorldLevelData[ newLoc ].ubTerrainID ];
						}
					}
					else
					{
						// check door structure
						pDoorStructure = FindStructure( iDoorGridNo, STRUCTURE_ANYDOOR );
						if (pDoorStructure)
						{
							fDoorIsOpen = (pDoorStructure->fFlags & STRUCTURE_OPEN) != 0;
						}
						else
						{
							// door destroyed?
							nextCost = gTileTypeMovementCost[ gpWorldLevelData[ newLoc ].ubTerrainID ];
						}
					}

					// now determine movement cost... if it hasn't been changed already
					if ( IS_TRAVELCOST_DOOR( nextCost ) )
					{

						if (fDoorIsOpen)
						{
							if (fDoorIsObstacleIfClosed)
							{
								nextCost = gTileTypeMovementCost[ gpWorldLevelData[ newLoc ].ubTerrainID ];
							}
							else
							{
								nextCost = TRAVELCOST_OBSTACLE;
							}
						}
						else
						{
							if (fDoorIsObstacleIfClosed)
							{
								// door is closed and this should be an obstacle, EXCEPT if we are calculating
								// a path for an enemy or NPC with keys
								if ( fPathingForPlayer || ( s && (s->status().flags() & SOLDIER_MONSTER || s->status().flags() & SOLDIER_ANIMAL) ) )
								{
									nextCost = TRAVELCOST_OBSTACLE;
								}
								else
								{
									// have to check if door is locked and NPC does not have keys!
									pDoor = FindDoorInfoAtGridNo( iDoorGridNo );
									if (pDoor)
									{
										if (!pDoor->fLocked || s->inventory().keyAccess())
										{
											// add to AP cost
											if (gubNPCAPBudget)
											{
												fGoingThroughDoor = TRUE;
											}
											nextCost = gTileTypeMovementCost[ gpWorldLevelData[ newLoc ].ubTerrainID ];
										}
										else
										{
											nextCost = TRAVELCOST_OBSTACLE;
										}
									}
									else
									{
										nextCost = gTileTypeMovementCost[ gpWorldLevelData[ newLoc ].ubTerrainID ];
									}
								}
							}
							else
							{
								nextCost = gTileTypeMovementCost[ gpWorldLevelData[ newLoc ].ubTerrainID ];
							}
						}
					}
				}
				else if ( (nextCost == TRAVELCOST_SHORE || nextCost == TRAVELCOST_KNEEDEEP || nextCost == TRAVELCOST_DEEPWATER ) && fNonSwimmer )
				{
					// creatures and animals can't go in water
					nextCost = TRAVELCOST_OBSTACLE;
				}


				// Apr. '96 - moved up be ahead of AP_Budget stuff
				if ( ( nextCost >= NOPASS) ) // || ( nextCost == TRAVELCOST_DOOR ) )
						goto NEXTDIR;

			}
			else if( fVehicleIgnoreObstacles )
			{
				nextCost = TRAVELCOST_FLAT;
			}
			else
			{
				nextCost = TRAVELCOST_FLAT;
			}

			if ( newLoc > GRIDSIZE )
			{
				// WHAT THE??? hack.
				goto NEXTDIR;
			}

			// if contemplated tile is NOT final dest and someone there, disqualify route
			// when doing a reachable test, ignore all locations with people in them
			if (fPathAroundPeople && ( (newLoc != iDestination) || fCopyReachable) )
			{
				// ATE: ONLY cancel if they are moving.....
				ubMerc = WhoIsThere2( newLoc, s->position().level());
				TacticalActor* blockingSoldier =
					soldiers.resolve(ubMerc.i);

				// sevenfm: for player mercs, ignore invisible opponents
				if (ubMerc < TOTAL_SOLDIERS && ubMerc != s->identity().id() &&
					(!(s->status().flags() & SOLDIER_PC) ||
						blockingSoldier->roster().side() == s->roster().side() ||
						blockingSoldier->aiBehavior().neutral() ||
						blockingSoldier->awareness().visibility() >= 0 ||
						SoldierToSoldierLineOfSightTest(
							s, blockingSoldier, TRUE,
							CALC_FROM_ALL_DIRS)))
				//if ( ubMerc < TOTAL_SOLDIERS && ubMerc != s->identity().id() )
				{
					goto NEXTDIR;
				}
			}

			if (fMultiTile)
			{
				// vehicle test for obstacles: prevent movement to next tile if
				// a tile covered by the vehicle in that position & direction
				// has an obstacle in it

				// because of the order in which animations are stored (dir 7 first,
				// then 0 1 2 3 4 5 6), we must subtract 1 from the direction
				// ATE: Send in our existing structure ID so it's ignored!

				if (!OkayToAddStructureToWorld( newLoc, bLevel, &(pStructureFileRef->pDBStructureRef[ iStructIndex ]), usOKToAddStructID, FALSE, s->identity().id() ) )
				{
					goto NEXTDIR;
				}

				/*
				// vehicles aren't moving any more....
				if (fVehicle)
				{
					// transmogrify pathing costs for vehicles!
					switch(nextCost)
					{
						case TRAVELCOST_THICK		:	nextCost = TRAVELCOST_GRASS;
																			break;
						case TRAVELCOST_SHORE		:
						case TRAVELCOST_KNEEDEEP:
						case TRAVELCOST_DEEPWATER:
//						case TRAVELCOST_VEINEND	:
//						case TRAVELCOST_VEINMID	:
						//case TRAVELCOST_DOOR		:
						case TRAVELCOST_FENCE		:	nextCost = TRAVELCOST_OBSTACLE;
																			break;

						default									:	break;
					}
				}
				*/
			}

			// NEW Apr 21 by Ian: abort if cost exceeds budget
			if (gubNPCAPBudget)
			{
				switch(nextCost)
				{
					case TRAVELCOST_NONE		: ubAPCost = 0;
																		break;

					case TRAVELCOST_DIRTROAD:
					case TRAVELCOST_FLAT		: ubAPCost = APBPConstants[AP_MOVEMENT_FLAT];
																		break;
					//case TRAVELCOST_BUMPY	:
					case TRAVELCOST_GRASS		: ubAPCost = APBPConstants[AP_MOVEMENT_GRASS];
																		break;
					case TRAVELCOST_THICK		:	ubAPCost = APBPConstants[AP_MOVEMENT_BUSH];
																		break;
					case TRAVELCOST_DEBRIS	: ubAPCost = APBPConstants[AP_MOVEMENT_RUBBLE];
																		break;
					case TRAVELCOST_SHORE		: ubAPCost = APBPConstants[AP_MOVEMENT_SHORE]; // wading shallow water
																		break;
					case TRAVELCOST_KNEEDEEP:	ubAPCost = APBPConstants[AP_MOVEMENT_LAKE]; // wading waist/chest deep - very slow
																		break;

					case TRAVELCOST_DEEPWATER:ubAPCost = APBPConstants[AP_MOVEMENT_OCEAN]; // can swim, so it's faster than wading
																		break;
					//case TRAVELCOST_VEINEND	:
					//case TRAVELCOST_VEINMID	: ubAPCost = APBPConstants[AP_MOVEMENT_FLAT];
					//													break;

					//case TRAVELCOST_DOOR		:	ubAPCost = APBPConstants[AP_MOVEMENT_FLAT];
					//													break;

					case TRAVELCOST_FENCE		: 
						// SANDRO - slightly changed
						if((UsingNewInventorySystem() == true) && FindBackpackOnSoldier( s ) != ITEM_NOT_FOUND )
							ubAPCost = GetAPsToJumpFence( s, TRUE ); 
						else
							ubAPCost = GetAPsToJumpFence( s, FALSE );
			
/*
			if ( sSwitchValue == TRAVELCOST_FENCE )
			{
				sPoints += sTileCost;

				// If we are changeing stance ( either before or after getting there....
				// We need to reflect that...
				switch(usMovementMode)
				{
					case RUNNING:
					case WALKING :

						// Add here cost to go from crouch to stand AFTER fence hop....
						// Since it's AFTER.. make sure we will be moving after jump...
						if ( ( iCnt + 2 ) < iLastGrid )
						{
							sPoints += APBPConstants[AP_CROUCH];
						}
						break;

					case SWATTING:

						// Add cost to stand once there BEFORE....
						sPoints += AP_CROUCH;
						break;

					case CRAWLING:

						// Can't do it here.....
						break;

				}
			}

*/

																		break;

					case TRAVELCOST_OBSTACLE:
					default									:	goto NEXTDIR;	// Cost too much to be considered!
																		break;
				}


			// don't make the mistake of adding directly to
			// ubCurAPCost, that must be preserved for remaining dirs!
				if (iCnt & 1)
				{
					//ubAPCost++;
					//ubAPCost = gubDiagCost[ubAPCost];
					ubAPCost = (ubAPCost * 14) / 10;
				}

		usMovementModeToUseForAPs = usMovementMode;

		// ATE: if water, force to be walking always!
		if ( nextCost == TRAVELCOST_SHORE || nextCost == TRAVELCOST_KNEEDEEP || nextCost == TRAVELCOST_DEEPWATER )
		{
			usMovementModeToUseForAPs = WALKING;
		}

				// adjust AP cost for movement mode
		// CHRISL: Adjusted system to use different move costs while wearing a backpack
			// SANDRO - slightly changed this to add backpack modifier after Athletics trait check
				switch( usMovementModeToUseForAPs )
				{
					case RUNNING:
					case ADULTMONSTER_WALKING:
						// save on casting
						//ubAPCost = (UINT8)(ubAPCost * 10 / ( (UINT8) (RUNDIVISOR * 10)));
						ubAPCost += APBPConstants[AP_MODIFIER_RUN];
						//ubAPCost = (INT16)(DOUBLE)( (sTileCost / RUNDIVISOR) );	break;
						break;
					case WALKING_WEAPON_RDY:
					case WALKING_DUAL_RDY:
						ubAPCost += APBPConstants[AP_MODIFIER_WALK] + APBPConstants[AP_MODIFIER_READY];	//WALKCOST);
						break;
					case WALKING_ALTERNATIVE_RDY:
						ubAPCost += APBPConstants[AP_MODIFIER_WALK];	//WALKCOST);
						break;
					case WALKING:
						ubAPCost += APBPConstants[AP_MODIFIER_WALK];	//WALKCOST);
						if (!(TacticalActorMobility::inWater(*s)) && ( (gAnimControl[ s->animationPlayback().state() ].uiFlags & ANIM_FIREREADY ) || (gAnimControl[ s->animationPlayback().state() ].uiFlags & ANIM_FIRE ) ))
						{
							ubAPCost += APBPConstants[AP_MODIFIER_READY];	//WALKCOST);
						}
						break;
					case ROBOT_WALK:
						ubAPCost += APBPConstants[AP_MODIFIER_WALK];	//WALKCOST);
						break;
					case SWATTING:
					case SIDE_STEP_CROUCH_RIFLE:
					case SIDE_STEP_CROUCH_PISTOL:
					case SIDE_STEP_CROUCH_DUAL:
					case CROUCHEDMOVE_RIFLE_READY:
					case CROUCHEDMOVE_PISTOL_READY:
					case CROUCHEDMOVE_DUAL_READY:
						ubAPCost += APBPConstants[AP_MODIFIER_SWAT];	//SWATCOST);
						break;
					case CRAWLING:
						ubAPCost += APBPConstants[AP_MODIFIER_CRAWL];	//CRAWLCOST);
						break;
					default:
						ubAPCost += APBPConstants[AP_MODIFIER_WALK];
						break;
				}

				///////////////////////////////////////////////////////////////////////////////////////////////
				// SANDRO - STOMP traits - Athletics trait decreases movement cost
				if ( fAthleticsReduce )
				{
					ubAPCost = max(1, (INT16)(ubAPCost * (100 - gSkillTraitValues.ubATAPsMovementReduction) / 100.0f + 0.5f));
				}

				// Moa: scuba fins and swimming background
				if ( fHasScubaFins )
				{
					if ( TERRAIN_IS_HIGH_WATER( gpWorldLevelData[ newLoc ].ubTerrainID) )
					{
						ubAPCost /= 2;
					}
					else
					{
						ubAPCost *= 2;
					}
				}
				if ( TERRAIN_IS_HIGH_WATER( gpWorldLevelData[ newLoc ].ubTerrainID ) )
					ubAPCost = (ubAPCost * (100 + TacticalActorModifiers::backgroundValue(*s, BG_SWIMMING))) / 100;

				// Flugente: riot shields lower movement speed
				if ( fRiotShield )
				{
					ubAPCost *= gItemSettings.fShieldMovementAPCostModifier;
				}

				// Flugente: dragging someone
				if ( fDragging )
				{
					ubAPCost *= gItemSettings.fDragAPCostModifier;
				}

				// SANDRO - moved backpack check to here
				// Moa: backpack penalty
				ubAPCost += usBackpackPenalty;

				if (nextCost == TRAVELCOST_FENCE)
				{
					switch( usMovementModeToUseForAPs )
					{
						case RUNNING:
						case WALKING :
						case WALKING_WEAPON_RDY:
						case WALKING_DUAL_RDY:
						case WALKING_ALTERNATIVE_RDY :
							// Here pessimistically assume the path will continue after hopping the fence
							ubAPCost += GetAPsCrouch( s, TRUE );
							break;

						case SWATTING:
						case CROUCHEDMOVE_RIFLE_READY:
						case CROUCHEDMOVE_PISTOL_READY:
						case CROUCHEDMOVE_DUAL_READY:

							// Add cost to stand once there BEFORE jumping....
							ubAPCost += GetAPsCrouch( s, TRUE );
							break;

						case CRAWLING:

							// Add cost to stand up before jump and go prone after jump
							ubAPCost += GetAPsCrouch(s, TRUE) + ( 2 * GetAPsProne(s, TRUE) );
							// Can't do it here.....
							//goto NEXTDIR;
							break;
					}
				}
				else if (nextCost == TRAVELCOST_NOT_STANDING)
				{
					switch(usMovementModeToUseForAPs)
					{
						case RUNNING:
						case WALKING :
						case WALKING_WEAPON_RDY:
						case WALKING_DUAL_RDY:
						case WALKING_ALTERNATIVE_RDY :
							// charge crouch APs for ducking head!
							ubAPCost += GetAPsCrouch( s, TRUE );
							break;

						default:
							break;
					}
				}
				else if (fGoingThroughDoor)
				{
					ubAPCost += GetAPsToOpenDoor( s );
					fGoingThroughDoor = FALSE;
				}


			ubNewAPCost = ubCurAPCost + ubAPCost;


			if (ubNewAPCost > gubNPCAPBudget)
			 goto NEXTDIR;

			}

			//ATE: Uncommented out for doors, if we are at a door but not dest, continue!
		//	if ( nextCost == TRAVELCOST_DOOR	) //&& newLoc != iDestination)
		//		goto NEXTDIR;
/*
			// FOLLOWING SECTION COMMENTED OUT ON MARCH 7/97 BY IC

			if (nextCost == SECRETCOST && !s->human)
				goto NEXTDIR;

			if (prevCost==VEINMIDCOST)
				if (!ISVEIN(nextCost))
					goto NEXTDIR;
			//veining check
			if (nextCost==VEINMIDCOST)
				if (!ISVEIN(prevCost))
					goto NEXTDIR;

			if (nextCost==VEINMIDCOST)
			//if (ISVEIN(nextCost))
				nextCost=VEINCOST;
			else
			if (nextCost==VEINENDCOST)
				if (Grid[newLoc].land < LAKE1)
				 nextCost = VEINCOST;
				else
				 nextCost = OCEANCOST+(10*PATHFACTOR);

	*/

			if ( fCloseGoodEnough )
			{
				if ( PythSpacesAway( newLoc, sDestination ) <= sClosePathLimit )
				{
					// stop the path here!
					iDestination = newLoc;
					sDestination = newLoc;
					fCloseGoodEnough = FALSE;
				}
			}
			//make the destination look very attractive
			if (newLoc == iDestination)
					nextCost = 0;
			else
				//if (_KeyDown(CTRL_DOWN) && nextCost < TRAVELCOST_VEINEND)
				if (gfPlotDirectPath && nextCost < NOPASS)
						nextCost = TRAVELCOST_FLAT;



			//if (ISVEIN(prevCost))
			//		prevCost=VEINCOST;


			// make water cost attractive for water to water paths
			if (iWaterToWater)
			{
				if (ISWATER(prevCost))
					prevCost = EASYWATERCOST;
				if (ISWATER(nextCost))
					nextCost = EASYWATERCOST;
			}

			// NOTE: on September 24, 1997, Chris went back to a diagonal bias system
			// SANDRO - you know this is here twice if gubNPCAPBudget is set
			if (iCnt & 1 && !gubNPCAPBudget)
			{
				// moving on a diagonal
				//nextCost = gubDiagCost[nextCost];
				nextCost = nextCost * 14 / 10;
				//nextCost++;
			}			

			if ( bLoopState == LOOPING_REVERSE)
			{
				// penalize moving backwards to encourage turning sooner
				nextCost += 50;
			}			

			if (gGameExternalOptions.fAIPathTweaks && s->roster().team() != gbPlayerNum)
			{
				// tanks prefer moving in straight directions to avoid sliding effect
				if (TANK(s) && (iCnt & 1))
				{
					nextCost += 50;
				}

				// combat jeeps prefer moving on roads
				UINT8 ubTerrainType = GetTerrainTypeForGrid(newLoc, bLevel);				
				if (COMBAT_JEEP(s) && ubTerrainType != PAVED_ROAD && ubTerrainType != DIRT_ROAD)
				{
					nextCost += 20;
				}

				// armed vehicles avoid moving into buildings
				if (ARMED_VEHICLE(s) && ubTerrainType == FLAT_FLOOR)
				{
					nextCost += 20;
				}

				// experimental path tweaks for AI
				if (IS_MERC_BODY_TYPE(s))
				{
					if (InGasSpot(s, newLoc, bLevel))
					{
						nextCost += 40;
					}
					else if (DeepWater(newLoc, bLevel) && (s->aiPlanning().flankCount() == 0 || s->aiPlanning().flankCount() >= MAX_FLANKS_RED))
					{
						nextCost += 20;
					}
					else if (s->roster().team() == ENEMY_TEAM &&
						s->aiBehavior().alertStatus() >= STATUS_RED &&
						(InLightAtNight(newLoc, bLevel) || GetNearestRottingCorpseAIWarning(newLoc) > 0))
					{
						nextCost += 20;
					}
				}
			}

			newTotCost = curCost + nextCost;

			// have we found a path to the current location that
			// costs less than the best so far to the same location?
			if (trailCostUsed[newLoc] != gubGlobalPathCount || newTotCost < trailCost[newLoc])
			{

				#if defined( PATHAI_VISIBLE_DEBUG )

					if (gfDisplayCoverValues && gfDrawPathPoints)
					{
						if (gsCoverValue[newLoc] == 0x7F7F)
						{
							gsCoverValue[newLoc] = usCounter++;
						}
						/*
						else if (gsCoverValue[newLoc] >= 0)
						{
							gsCoverValue[newLoc]++;
						}
						else
						{
							gsCoverValue[newLoc]--;
						}
						*/
					}
				#endif

				//NEWQUENODE;
				{
					if (queRequests<QPOOLNDX)
					{
						pNewPtr = pathQ + (queRequests);
						queRequests++;
						memset( pNewPtr->pNext, 0, sizeof( path_t *) * ABSMAX_SKIPLIST_LEVEL );
						pNewPtr->bLevel = RandomSkipListLevel();
					}
					else if (iClosedListSize > 0)
					{
						pNewPtr = pClosedHead->pNext[0];
						pClosedHead->pNext[0] = pNewPtr->pNext[0];
						iClosedListSize--;
						queRequests++;
						memset( pNewPtr->pNext, 0, sizeof( path_t *) * ABSMAX_SKIPLIST_LEVEL );
						pNewPtr->bLevel = RandomSkipListLevel();
					}
					else
					{
						pNewPtr = NULL;
					}
				}

				if (pNewPtr == NULL)
				{
					#ifdef COUNT_PATHS
						guiFailedPathChecks++;
					#endif
					gubNPCAPBudget = 0;
					gubNPCDistLimit = 0;
					return(0);
				}

				//make new path to current location
				trailTree[trailTreeNdx].nextLink	= sCurPathNdx;
				trailTree[trailTreeNdx].stepDir	= (INT8) iCnt;
				if ( bLoopState == LOOPING_REVERSE )
				{
					trailTree[trailTreeNdx].fFlags = STEP_BACKWARDS;
				}
				else
				{
					trailTree[trailTreeNdx].fFlags = 0;
				}
				trailTree[trailTreeNdx].sGridNo		= newLoc;
				pNewPtr->sPathNdx						= trailTreeNdx;
				trailTreeNdx++;

				if (trailTreeNdx >= iMaxTrailTree)
				{
					#ifdef COUNT_PATHS
						guiFailedPathChecks++;
					#endif
					gubNPCAPBudget = 0;
					gubNPCDistLimit = 0;
					return(0);
				}

				iLocY = newLoc / WORLD_COLS;
				iLocX = newLoc % WORLD_COLS;
				SETLOC( *pNewPtr, newLoc );
				pNewPtr->usCostSoFar		= (UINT16) newTotCost;
				pNewPtr->usCostToGo			= (UINT16) REMAININGCOST(pNewPtr);
				if ( fCopyReachable )
				{
					pNewPtr->usCostToGo			= 100;
				}
				else
				{
					pNewPtr->usCostToGo			= (UINT16) REMAININGCOST(pNewPtr);
				}

				pNewPtr->usTotalCost		= newTotCost + pNewPtr->usCostToGo;
				pNewPtr->ubLegDistance	= (UINT8) LEGDISTANCE( iLocX, iLocY, iDestX, iDestY );

				if (gubNPCAPBudget)
				{
				//save the AP cost so far along this path
				pNewPtr->ubTotalAPCost = ubNewAPCost;
					// update the AP costs in the AI array of path costs if necessary...
					if (fCopyPathCosts)
					{
						iX = AI_PATHCOST_RADIUS + iLocX - iOriginationX;
						iY = AI_PATHCOST_RADIUS + iLocY - iOriginationY;
						gubAIPathCosts[iX][iY] = ubNewAPCost;
					}
				}

				//update the trail map to reflect the newer shorter path
				trailCost[newLoc] = (UINT16) newTotCost;
				trailCostUsed[newLoc] = gubGlobalPathCount;

				//do a sorted que insert of the new path
				// COMMENTED OUT TO DO BOUNDS CHECKER CC JAN 18 99
				//QUEINSERT(pNewPtr);
				//#define SkipListInsert( pNewPtr )
				{
					pCurr = pQueueHead;
					uiCost = TOTALCOST( pNewPtr );
					memset( pUpdate, 0, MAX_SKIPLIST_LEVEL * sizeof( path_t *) );
					AssertMsg((bSkipListLevel <= MAX_SKIPLIST_LEVEL), String("bSkipListLevel=%d but must be less then %d", bSkipListLevel, MAX_SKIPLIST_LEVEL));//dnl ch50 071009
					for (iCurrLevel = bSkipListLevel - 1; iCurrLevel >= 0; iCurrLevel--)
					{
						pNext = pCurr->pNext[iCurrLevel];
						while (pNext)
						{
							if ( uiCost > TOTALCOST( pNext ) || (uiCost == TOTALCOST( pNext ) && FARTHER( pNewPtr, pNext ) ) )
							{
								pCurr = pNext;
								pNext = pCurr->pNext[iCurrLevel];
							}
							else
							{
								break;
							}
						}
						pUpdate[iCurrLevel] = pCurr;
					}
					pCurr = pCurr->pNext[0];
					for (iCurrLevel = 0; iCurrLevel < pNewPtr->bLevel; iCurrLevel++)
					{
						if (!(pUpdate[iCurrLevel]))
						{
							break;
						}
						pNewPtr->pNext[iCurrLevel] = pUpdate[iCurrLevel]->pNext[iCurrLevel];
						pUpdate[iCurrLevel]->pNext[iCurrLevel] = pNewPtr;
					}
					iSkipListSize++;
					if (iSkipListSize > iSkipListLevelLimit[bSkipListLevel])
					{
						pCurr = pQueueHead;
						pNext = pQueueHead->pNext[bSkipListLevel - 1];
						while( pNext )
						{
							if (pNext->bLevel > bSkipListLevel)
							{
								pCurr->pNext[bSkipListLevel] = pNext;
								pCurr = pNext;
							}
							pNext = pNext->pNext[bSkipListLevel - 1];
						}
						pCurr->pNext[bSkipListLevel] = pNext;
						bSkipListLevel++;
					}
				}

#ifdef PATHAI_SKIPLIST_DEBUG
					// print out contents of queue
					{
						INT32				iLoop;
						INT8				bTemp;

						zTempString[0] = '\0';
						pCurr = pQueueHead;
						iLoop = 0;
						while( pCurr )
						{
							sprintf( zTS, "\t%ld", pCurr->sPathNdx );
							if (pCurr == pNewPtr)
							{
								strcat( zTS, "*" );
							}
							strcat( zTempString, zTS );
							pCurr = pCurr->pNext[0];
							iLoop++;
							if (iLoop > 50)
							{
								break;
							}
						}
						DebugMsg( TOPIC_JA2, DBG_LEVEL_3, zTempString );


						zTempString[0] = '\0';
						pCurr = pQueueHead;
						iLoop = 0;
						while( pCurr )
						{
							sprintf( zTS, "\t%d", pCurr->bLevel );
							strcat( zTempString, zTS );
							pCurr = pCurr->pNext[0];
							iLoop++;
							if (iLoop > 50)
							{
								break;
							}
						}
						DebugMsg( TOPIC_JA2, DBG_LEVEL_3, zTempString );

						zTempString[0] = '\0';
						bTemp = pQueueHead->bLevel;
						pCurr = pQueueHead;
						iLoop = 0;
						while( pCurr )
						{
							bTemp = pQueueHead->bLevel;
							while ( pCurr->pNext[ bTemp - 1 ] == NULL )
							{
								bTemp--;
							}
							sprintf( zTS, "\t%d", bTemp );
							strcat( zTempString, zTS );
							pCurr = pCurr->pNext[0];
							iLoop++;
							if (iLoop > 50)
							{
								break;
							}
						}
						DebugMsg( TOPIC_JA2, DBG_LEVEL_3, zTempString );
						DebugMsg( TOPIC_JA2, DBG_LEVEL_3, "------" );
					}
#endif

			}

NEXTDIR:
			if (bLoopState == LOOPING_CLOCKWISE) // backwards
			{
				iCnt = gOneCCDirection[ iCnt ];
			}
			else
			{
				iCnt = gOneCDirection[ iCnt ];
			}
			if ( iCnt == iLoopEnd )
			{
ENDOFLOOP:
				break;
			}
			else if ( fContinuousTurnNeeded && iCnt == gOppositeDirection[ iLoopStart ] )
			{
				fCheckedBehind = TRUE;
			}
		}
	}
	while (pathQNotEmpty && pathNotYetFound);


	#if defined( PATHAI_VISIBLE_DEBUG )
		if (gfDisplayCoverValues && gfDrawPathPoints)
		{
			SetRenderFlags( RENDER_FLAG_FULL );
			if ( GetCurrentScreen() == GAME_SCREEN )
			{
				RenderWorld();
				RenderCoverDebug( );
				InvalidateScreen( );
				EndFrameBufferRender();
				RefreshScreen( NULL );
			}
		}
	#endif


	// work finished. Did we find a path?
	if (pathQNotEmpty && pathFound)
	{
		//dnl ch53 121009
		INT32 _nextLink;
		INT32 z, _z;

		_z = 0;
		z = pQueueHead->pNext[0]->sPathNdx;

		while(z)
		{
			_nextLink = trailTree[z].nextLink;
			trailTree[z].nextLink = _z;
			_z = z;
			z = _nextLink;
		}

		// if this function was called because a solider is about to embark on an actual route
		// (as opposed to "test" path finding (used by cursor, etc), then grab all pertinent
		// data and copy into soldier's database
		if (bCopy == COPYROUTE)
		{
		z=_z;

			for (iCnt=0; z && (iCnt < MAX_PATH_LIST_SIZE); iCnt++)
		{
			s->pathing().path()[iCnt] = (INT16) trailTree[z].stepDir;

			z = trailTree[z].nextLink;
		}

			s->pathing().pathIndex() = 0;
		s->pathing().pathSize()	= (UINT16) iCnt;

		}
		else if (bCopy == NO_COPYROUTE)
		{

		z=_z;

			for (iCnt=0; z != 0; iCnt++)
		{
			guiPathingData[ iCnt ] = trailTree[z].stepDir;

			z = trailTree[z].nextLink;
		}

		  giPathDataSize = iCnt;

		}

		#if defined( PATHAI_VISIBLE_DEBUG )
			if (gfDisplayCoverValues && gfDrawPathPoints)
			{
				SetRenderFlags( RENDER_FLAG_FULL );
				RenderWorld();
				RenderCoverDebug( );
				InvalidateScreen( );
				EndFrameBufferRender();
				RefreshScreen( NULL );
			}
		#endif


		// return path length : serves as a "successful" flag and a path length counter
		#ifdef COUNT_PATHS
			guiSuccessfulPathChecks++;
		#endif
		gubNPCAPBudget = 0;
		gubNPCDistLimit = 0;

		//TEMP:	This is returning zero when I am generating edgepoints, so I am force returning 1 until
		//		this is fixed?
		if( gfGeneratingMapEdgepoints )
		{
			return TRUE;
		}


		//Assert(!iCnt);
		return(iCnt);
	}

	#ifdef COUNT_PATHS
		if (fCopyReachable)
		{
			// actually this is a success
			guiSuccessfulPathChecks++;
		}
		else
		{
			guiUnsuccessfulPathChecks++;
		}
	#endif

	// failed miserably, report...
	gubNPCAPBudget = 0;
	gubNPCDistLimit = 0;
	return(0);
	//}
	//__except(filter(GetExceptionCode(), GetExceptionInformation()))
	//{
	//	return (0);
	//}
	}
}

// The five colours of stock's footprints: crawl, swat, walk, run, too far.
static const UINT16 gusFootstepColours[5] = { GREENSTEPSTART, PURPLESTEPSTART, BLUESTEPSTART, ORANGESTEPSTART, REDSTEPSTART };
// While a preview plots, PlotPath's footprints go here instead of into the world.
static std::vector<PlottedFootstep>* gpRecordedFootsteps = nullptr;

void DrawPlottedFootstep( const PlottedFootstep& step, INT8 bLevel )
{
	if ( step.colour >= 5 || TileIsOutOfBounds( step.grid ) )
		return;
	for ( const UINT8 ubPicture : { step.entering, step.leaving } )
	{
		UINT16 usTileIndex = 0;
		GetTileIndexFromTypeSubIndex( FOOTPRINTS, ubPicture, &usTileIndex );
		usTileIndex = usTileIndex + gusFootstepColours[ step.colour ];
		LEVELNODE* const pNode = bLevel == 0 ? AddObjectToTail( step.grid, usTileIndex ) : AddOnRoofToTail( step.grid, usTileIndex );
		if ( !pNode )
			return;
		pNode->ubShadeLevel=DEFAULT_SHADE_LEVEL;
		pNode->ubNaturalShadeLevel=DEFAULT_SHADE_LEVEL;
	}
}

void ErasePlottedFootsteps( INT32 sGridNo )
{
	RemoveAllObjectsOfTypeRange( sGridNo, FOOTPRINTS, FOOTPRINTS );
	RemoveAllOnRoofsOfTypeRange( sGridNo, FOOTPRINTS, FOOTPRINTS );
}

// The path globals a probe borrows (scratch route storage, search limits, the
// plotted end direction and AP count, the private random source), restored on
// every exit: a probe changes nothing a later search or the UI reads.
struct PathProbeScope
{
	TacticalActor& actor;
	INT32 source, dataSize;
	UINT32* data;
	INT16 apBudget;
	UINT16 apsToMove;
	UINT8 distance, flags, endDirection, building;
	BOOLEAN circular, direct, estimate, around, exitGrid, edgepoints;
	PathProbeScope(TacticalActor& value, UINT32* output, RandomSource& random)
		: actor(value), source(value.runtime().pendingAction.pathSearchSourceGrid),
		  dataSize(giPathDataSize), data(guiPathingData), apBudget(gubNPCAPBudget), apsToMove(gusAPtsToMove),
		  distance(gubNPCDistLimit), flags(gubGlobalPathFlags), endDirection(gfPlotPathEndDirection),
		  building(gubBuildingInfoToSet), circular(gfNPCCircularDistLimit), direct(gfPlotDirectPath),
		  estimate(gfEstimatePath), around(gfPathAroundObstacles), exitGrid(gfPlotPathToExitGrid),
		  edgepoints(gfGeneratingMapEdgepoints)
	{
		guiPathingData = output; giPathDataSize = 0;
		gubNPCAPBudget = 0; gubNPCDistLimit = 0; gubGlobalPathFlags = 0;
		gubBuildingInfoToSet = 0; gfNPCCircularDistLimit = FALSE;
		gfPlotDirectPath = FALSE; gfEstimatePath = FALSE; gfPathAroundObstacles = TRUE;
		gfPlotPathToExitGrid = FALSE; gfGeneratingMapEdgepoints = FALSE;
		moveAdmissionRandom = &random;
	}
	~PathProbeScope()
	{
		moveAdmissionRandom = nullptr;
		actor.runtime().pendingAction.pathSearchSourceGrid = source;
		guiPathingData = data; giPathDataSize = dataSize; gusAPtsToMove = apsToMove;
		gubNPCAPBudget = apBudget; gubNPCDistLimit = distance; gubGlobalPathFlags = flags;
		gfPlotPathEndDirection = endDirection; gubBuildingInfoToSet = building;
		gfNPCCircularDistLimit = circular; gfPlotDirectPath = direct; gfEstimatePath = estimate;
		gfPathAroundObstacles = around; gfPlotPathToExitGrid = exitGrid; gfGeneratingMapEdgepoints = edgepoints;
	}
	PathProbeScope(const PathProbeScope&) = delete;
	PathProbeScope& operator=(const PathProbeScope&) = delete;
};

// Stock's move cursor cost (PlotPath without copying the route or plotting
// it): the action points this merc's move to `destination` in `movementMode`
// would cost, inside a probe scope. False when there is no path.
bool PreviewPlotPathCost(TacticalActor& actor, INT32 destination, UINT16 movementMode, INT16& apCost) noexcept
{
	if (pathAiOwnerThread != std::this_thread::get_id() || moveAdmissionRandom ||
		!guiPathingData || !pathQ || !trailTree)
		return false;
	try
	{
		std::vector<UINT32> scratch(MAX_PATH_DATA_LENGTH);
		SimulationRandom probeRandom(0);
		const PathProbeScope scope(actor, scratch.data(), probeRandom);
		const INT32 points = PlotPath(&actor, destination, NO_COPYROUTE, NO_PLOT, TEMPORARY, movementMode,
			NOT_STEALTH, FORWARD, actor.actionPoints().current());
		if (giPathDataSize <= 0 || points <= 0 || points > INT16_MAX || !probeRandom.healthy()) return false;
		apCost = static_cast<INT16>(points);
		return true;
	}
	catch (...) { return false; }
}

// Stock's talk walk-up spot (HandleTalkInit in Handle UI.cpp): the NPC's
// adjacent tile must be reachable, then the sweet spot within `radius` of him,
// nearest the merc, searched with the circular distance limit. Inside a probe
// scope: no campaign random, and every borrowed path global comes back.
// NOWHERE when the merc can't get there.
INT32 FindTalkApproachGrid(TacticalActor& merc, INT32 npcGrid, UINT16 movementMode, INT8 radius) noexcept
{
	if (pathAiOwnerThread != std::this_thread::get_id() || moveAdmissionRandom ||
		!guiPathingData || !pathQ || !trailTree)
		return NOWHERE;
	try
	{
		std::vector<UINT32> scratch(MAX_PATH_DATA_LENGTH);
		SimulationRandom probeRandom(0);
		const PathProbeScope scope(merc, scratch.data(), probeRandom);
		UINT8 direction = 0;
		const INT32 adjacent = FindAdjacentGridEx(&merc, npcGrid, &direction, nullptr, FALSE, TRUE);
		if (adjacent == -1 || PlotPath(&merc, adjacent, NO_COPYROUTE, NO_PLOT, TEMPORARY, movementMode,
				NOT_STEALTH, FORWARD, merc.actionPoints().current()) == 0)
			return NOWHERE;
		gfNPCCircularDistLimit = TRUE;
		const INT32 spot = FindGridNoFromSweetSpotWithStructData(&merc, movementMode, npcGrid, radius, &direction, TRUE);
		return probeRandom.healthy() ? spot : NOWHERE;
	}
	catch (...) { return NOWHERE; }
}

// Stock's tile for using a door (FindAdjacentGridEx with the door flag, as
// Handle UI.cpp walks a merc there before opening it), found inside a probe
// scope: no campaign random, and every borrowed path global comes back.
// NOWHERE when the merc can't get there.
INT32 FindDoorActionGrid(TacticalActor& merc, INT32 doorGrid, UINT8& direction, INT32& walkCost) noexcept
{
	walkCost = 0;
	if (pathAiOwnerThread != std::this_thread::get_id() || moveAdmissionRandom ||
		!guiPathingData || !pathQ || !trailTree)
		return NOWHERE;
	try
	{
		std::vector<UINT32> scratch(MAX_PATH_DATA_LENGTH);
		SimulationRandom probeRandom(0);
		const PathProbeScope scope(merc, scratch.data(), probeRandom);
		const INT32 grid = FindAdjacentGridEx(&merc, doorGrid, &direction, nullptr, FALSE, TRUE);
		if (!TileIsOutOfBounds(grid) && grid != merc.position().gridNo())
			walkCost = PlotPath(&merc, grid, NO_COPYROUTE, NO_PLOT, TEMPORARY, merc.movement().mode(),
				NOT_STEALTH, FORWARD, merc.actionPoints().current());
		return probeRandom.healthy() ? grid : NOWHERE;
	}
	catch (...) { return NOWHERE; }
}

// Stock's pickup of what lies on `poolGrid` (SoldierGetItemFromWorld's walk):
// the tile the merc takes it from and the points for the walk and the pickup,
// inside a probe scope. False when the merc can't get there.
bool FindItemPickupAction(TacticalActor& merc, INT32 poolGrid, INT32& actionGrid, UINT16& cost) noexcept
{
	actionGrid = NOWHERE;
	cost = 0;
	if (pathAiOwnerThread != std::this_thread::get_id() || moveAdmissionRandom ||
		!guiPathingData || !pathQ || !trailTree)
		return false;
	try
	{
		std::vector<UINT32> scratch(MAX_PATH_DATA_LENGTH);
		SimulationRandom probeRandom(0);
		INT32 grid = NOWHERE;
		UINT16 points = 0;
		{
			const PathProbeScope scope(merc, scratch.data(), probeRandom);
			grid = AdjustGridNoForItemPlacement(&merc, poolGrid);
			points = GetAPsToPickupItem(&merc, poolGrid);
		}
		if (!probeRandom.healthy() || TileIsOutOfBounds(grid) || points == 0) return false;
		actionGrid = grid;
		cost = points;
		return true;
	}
	catch (...) { return false; }
}

// Stock's melee walk-up tile (HandleItem: a punch searches the four straight
// neighbours, a blade all eight) and its cursor cost (CalcTotalAPsToAttack,
// which plots the walk), inside a probe scope: no campaign random, every
// borrowed path global and the merc's melee path cache come back. NOWHERE
// when there is no tile or no path to it.
INT32 FindMeleeActionGrid(TacticalActor& merc, INT32 targetGrid, bool blade, UINT8& direction,
	INT32& strikeGrid, INT16& apCost, INT16 aimTime) noexcept
{
	strikeGrid = NOWHERE;
	apCost = 0;
	if (pathAiOwnerThread != std::this_thread::get_id() || moveAdmissionRandom ||
		!guiPathingData || !pathQ || !trailTree)
		return NOWHERE;
	try
	{
		std::vector<UINT32> scratch(MAX_PATH_DATA_LENGTH);
		SimulationRandom probeRandom(0);
		const SoldierMeleeApproachComponent cache = merc.meleeApproach();
		INT32 grid = NOWHERE;
		{
			const PathProbeScope scope(merc, scratch.data(), probeRandom);
			grid = blade ? FindAdjacentGridEx(&merc, targetGrid, &direction, &strikeGrid, TRUE, FALSE, true)
				: FindAdjacentGridEx(&merc, targetGrid, &direction, &strikeGrid, TRUE, FALSE);
			if (grid != NOWHERE && grid != merc.position().gridNo() &&
				PlotPath(&merc, grid, NO_COPYROUTE, NO_PLOT, TEMPORARY, merc.movement().mode(), NOT_STEALTH, FORWARD,
					merc.actionPoints().current()) <= 0)
				grid = NOWHERE;
			if (grid != NOWHERE) apCost = CalcTotalAPsToAttack(&merc, targetGrid, TRUE, aimTime);
		}
		merc.meleeApproach() = cache;
		return probeRandom.healthy() ? grid : NOWHERE;
	}
	catch (...) { return NOWHERE; }
}

// Stock's first-aid walk-up tile (HandleItem's medkit branch: FindAdjacentGridEx
// forced to the person, then PlotPath to it, whose cost stock adds to the
// begin cost), inside a probe scope: no campaign random, and every borrowed
// path global comes back. NOWHERE when there is no tile or no path to it.
// The cursor's turn (slice 10) needs the plotted end direction, which the
// scope restores, so it is taken inside the scope.
INT32 FindFirstAidActionGrid(TacticalActor& medic, INT32 patientGrid, UINT8& direction, INT32& treatedGrid,
	INT16& walkCost, INT16* turnCost) noexcept
{
	treatedGrid = NOWHERE;
	walkCost = 0;
	if (turnCost) *turnCost = 0;
	if (pathAiOwnerThread != std::this_thread::get_id() || moveAdmissionRandom ||
		!guiPathingData || !pathQ || !trailTree)
		return NOWHERE;
	try
	{
		std::vector<UINT32> scratch(MAX_PATH_DATA_LENGTH);
		SimulationRandom probeRandom(0);
		INT32 grid = NOWHERE;
		{
			const PathProbeScope scope(medic, scratch.data(), probeRandom);
			grid = FindAdjacentGridEx(&medic, patientGrid, &direction, &treatedGrid, TRUE, FALSE);
			if (grid != NOWHERE && grid != medic.position().gridNo())
			{
				const INT32 walk = PlotPath(&medic, grid, NO_COPYROUTE, NO_PLOT, TEMPORARY, medic.movement().mode(),
					NOT_STEALTH, FORWARD, medic.actionPoints().current());
				if (walk <= 0 || walk > INT16_MAX) grid = NOWHERE;
				else walkCost = static_cast<INT16>(walk);
			}
			// Stock's cursor turn (DrawUIMovementPath): from the walk's last
			// step, or from the medic's own facing on its own tile.
			if (grid != NOWHERE && turnCost)
				*turnCost = static_cast<INT16>(CalculateActionTurningCost(&medic, grid, treatedGrid,
					gfPlotPathEndDirection));
		}
		return probeRandom.healthy() ? grid : NOWHERE;
	}
	catch (...) { return NOWHERE; }
}

// The tile stock uses the item in hand from (HandleItem's branches), inside a
// probe scope: no campaign random, and every borrowed path global comes back.
INT32 FindHandItemActionGrid(TacticalActor& merc, INT32 targetGrid, HandItemReach reach, TacticalActor* vehicle,
	UINT8& direction, INT32& usedGrid, INT16& walkCost) noexcept
{
	usedGrid = targetGrid;
	walkCost = 0;
	direction = merc.position().direction();
	if (pathAiOwnerThread != std::this_thread::get_id() || moveAdmissionRandom ||
		!guiPathingData || !pathQ || !trailTree)
		return NOWHERE;
	try
	{
		std::vector<UINT32> scratch(MAX_PATH_DATA_LENGTH);
		SimulationRandom probeRandom(0);
		INT32 grid = targetGrid;
		{
			const PathProbeScope scope(merc, scratch.data(), probeRandom);
			if (vehicle)
			{
				// Stock searches once, before the walk. Here the merc who arrived is
				// looked at again, so whoever touches the vehicle stays put.
				usedGrid = vehicle->position().gridNo();
				direction = static_cast<UINT8>(GetDirectionFromGridNo(usedGrid, &merc));
				grid = NOWHERE;
				for (UINT8 side = 0; side < NUM_WORLD_DIRECTIONS; ++side)
					if (WhoIsThere2(NewGridNo(merc.position().gridNo(), DirectionInc(side)), vehicle->position().level()) ==
						vehicle->identity().id()) grid = merc.position().gridNo();
				UINT8 side = 0;
				if (grid == NOWHERE)
					grid = FindGridNoFromSweetSpotWithStructDataFromSoldier(&merc, merc.movement().mode(), 5,
						&side, FALSE, vehicle, TRUE);
			}
			else if (reach == HandItemReach::Beside)
			{
				grid = FindAdjacentGridEx(&merc, targetGrid, &direction, &usedGrid, FALSE, FALSE);
				// Stock's search may end on the tile itself; nobody builds where
				// they stand, so the nearest free tile beside it then.
				if (grid == targetGrid)
				{
					grid = NOWHERE;
					INT32 shortest = INT32_MAX;
					for (const UINT8 side : {NORTH, EAST, SOUTH, WEST})
					{
						const INT32 spot = NewGridNo(targetGrid, DirectionInc(side));
						// As in stock's search: not from behind a wall.
						if (spot == targetGrid || DoorTravelCost(&merc, spot,
							gubWorldMovementCosts[spot][side][merc.position().level()], FALSE, NULL) >= TRAVELCOST_BLOCKED ||
							!NewOKDestination(&merc, spot, TRUE, merc.position().level())) continue;
						const INT32 walk = PlotPath(&merc, spot, NO_COPYROUTE, NO_PLOT, TEMPORARY, merc.movement().mode(),
							NOT_STEALTH, FORWARD, merc.actionPoints().current());
						if (walk <= 0 || walk >= shortest) continue;
						shortest = walk;
						grid = spot;
					}
				}
			}
			else if (reach == HandItemReach::BesidePerson)
				grid = FindAdjacentGridEx(&merc, targetGrid, &direction, &usedGrid, TRUE, FALSE);
			else if (reach == HandItemReach::Door)
				grid = FindAdjacentGridEx(&merc, targetGrid, &direction, &usedGrid, FALSE, TRUE);
			else if (targetGrid != merc.position().gridNo() &&
				!NewOKDestination(&merc, targetGrid, TRUE, merc.position().level()))
				grid = NOWHERE;
			if (!TileIsOutOfBounds(grid) && grid != merc.position().gridNo())
			{
				const INT32 walk = PlotPath(&merc, grid, NO_COPYROUTE, NO_PLOT, TEMPORARY, merc.movement().mode(),
					NOT_STEALTH, FORWARD, merc.actionPoints().current());
				if (walk <= 0 || walk > INT16_MAX) grid = NOWHERE;
				else walkCost = static_cast<INT16>(walk);
			}
		}
		return probeRandom.healthy() && !TileIsOutOfBounds(grid) ? grid : NOWHERE;
	}
	catch (...) { return NOWHERE; }
}

bool FindBestPathForMoveAdmission(TacticalActor& actor, INT32 destination,
	INT8 level, INT16 movementMode, UINT8& firstDirection, TacticalMoveFailure* failure,
	bool exitGridPath) noexcept
{
	if (failure) *failure = TacticalMoveFailure::None;
	const auto reject = [&](TacticalMoveFailure reason) noexcept {
		if (failure) *failure = reason;
		return false;
	};
	if (pathAiOwnerThread != std::this_thread::get_id()) return reject(TacticalMoveFailure::ProbeWrongThread);
	if (moveAdmissionRandom) return reject(TacticalMoveFailure::ProbeReentry);
	if (!guiPathingData || !pathQ || !trailTree) return reject(TacticalMoveFailure::ProbeStorage);
	try
	{
		std::vector<UINT32> scratch(MAX_PATH_DATA_LENGTH);
		SimulationRandom probeRandom(0);
		const PathProbeScope scope(actor, scratch.data(), probeRandom);
		// The scope cleared the policy flags and restores them on exit.
		if (exitGridPath) gfPlotPathToExitGrid = TRUE;
		const INT32 length = FindBestPath(&actor, destination, level, movementMode, NO_COPYROUTE, 0);
		if (length <= 0) return reject(TacticalMoveFailure::NoPath);
		if (scratch[0] >= NUM_WORLD_DIRECTIONS) return reject(TacticalMoveFailure::ProbeDirection);
		if (!probeRandom.healthy()) return reject(TacticalMoveFailure::ProbeRandom);
		firstDirection = static_cast<UINT8>(scratch[0]);
		return true;
	}
	catch (...) { return reject(TacticalMoveFailure::ProbeException); }
}

// PreviewPlotPathCost's search with stock's footprints on the way (PlotPath with PLOT), written
// to `steps` instead of into the world. False, and no steps, when there is no path.
bool PreviewPlotPathSteps(TacticalActor& actor, INT32 destination, UINT16 movementMode,
	std::vector<PlottedFootstep>& steps) noexcept
{
	steps.clear();
	if (pathAiOwnerThread != std::this_thread::get_id() || moveAdmissionRandom || gpRecordedFootsteps ||
		!guiPathingData || !pathQ || !trailTree)
		return false;
	struct Recording
	{
		explicit Recording(std::vector<PlottedFootstep>& output) noexcept { gpRecordedFootsteps = &output; }
		~Recording() { gpRecordedFootsteps = nullptr; }
	};
	try
	{
		// One more than a route: the last step looks at the one after it.
		std::vector<UINT32> scratch(MAX_PATH_DATA_LENGTH + 1);
		std::vector<PlottedFootstep> plotted;
		SimulationRandom probeRandom(0);
		{
			const PathProbeScope scope(actor, scratch.data(), probeRandom);
			const Recording recording(plotted);
			if (PlotPath(&actor, destination, NO_COPYROUTE, PLOT, TEMPORARY, movementMode, NOT_STEALTH, FORWARD,
					actor.actionPoints().current()) <= 0 || giPathDataSize <= 0)
				return false;
		}
		if (!probeRandom.healthy()) return false;
		steps.swap(plotted);
		return true;
	}
	catch (...) { return false; }
}

void GlobalReachableTest( INT32 sStartGridNo )
{
	TacticalActor s;
	INT32 iCurrentGridNo =0;

	// WDS - Clean up inventory handling
	//memset( &s, 0, SIZEOF_SOLDIERTYPE );
	s.initialize();
	s.position().gridNo() = sStartGridNo;
	s.position().level() = 0;
	s.roster().team() = 1;

	//reset the flag for gridno's
	for( iCurrentGridNo =0; iCurrentGridNo < WORLD_MAX; iCurrentGridNo++ )
	{
		gpWorldLevelData[ iCurrentGridNo ].uiFlags &= ~( MAPELEMENT_REACHABLE );
	}

	ReconfigurePathAI( ABSMAX_SKIPLIST_LEVEL, ABSMAX_TRAIL_TREE, ABSMAX_PATHQ );
	gubNPCDistLimit = 0;//dnl without this each save will not calculate properly map edgepoints
	FindBestPath( &s, GRIDSIZE, 0, WALKING, COPYREACHABLE, PATH_THROUGH_PEOPLE );//dnl ch50 071009
	RestorePathAIToDefaults();
}

void LocalReachableTest( INT32 sStartGridNo, INT8 bRadius )
{
	TacticalActor s;
	INT32 iCurrentGridNo = 0;
	INT32	iX, iY;

	// WDS - Clean up inventory handling
	//memset( &s, 0, SIZEOF_SOLDIERTYPE );
	s.initialize();
	s.position().gridNo() = sStartGridNo;

	//if we are moving on the gorund level
	if( gsInterfaceLevel == I_ROOF_LEVEL )
	{
		s.position().level() = 1;
	}
	else
	{
		s.position().level() = 0;
	}

	s.roster().team() = OUR_TEAM;

	//reset the flag for gridno's
	for ( iY = -bRadius; iY <= bRadius; iY++ )
	{
		for ( iX = -bRadius; iX <= bRadius; iX++ )
		{
			iCurrentGridNo = sStartGridNo + iX + iY * MAXCOL;
			if ( iCurrentGridNo >= 0 && iCurrentGridNo < WORLD_MAX )
			{
				gpWorldLevelData[ iCurrentGridNo ].uiFlags &= ~( MAPELEMENT_REACHABLE );
			}
		}
	}

	// set the dist limit
	gubNPCDistLimit = bRadius;
	// make the function call
	FindBestPath( &s, GRIDSIZE, s.position().level(), WALKING, COPYREACHABLE, PATH_THROUGH_PEOPLE );//dnl ch50 071009
	// reset dist limit
	gubNPCDistLimit = 0;
}

// Reachability marking must not consume the simulation RNG: the skip-list
// levels its searches draw only shape the open list, never which tiles are
// reached. It runs inside every save of a loaded sector, where an advancing
// campaign stream refuses the save; like the move-admission probe it draws
// from a private stream instead.
struct PrivatePathSearchRandomScope
{
	SimulationRandom random{0};
	const bool installed = moveAdmissionRandom == nullptr;
	PrivatePathSearchRandomScope() noexcept { if (installed) moveAdmissionRandom = &random; }
	~PrivatePathSearchRandomScope() { if (installed) moveAdmissionRandom = nullptr; }
	PrivatePathSearchRandomScope(const PrivatePathSearchRandomScope&) = delete;
	PrivatePathSearchRandomScope& operator=(const PrivatePathSearchRandomScope&) = delete;
};

void GlobalItemsReachableTest( INT32 sStartGridNo1, INT32 sStartGridNo2 )
{
	const PrivatePathSearchRandomScope privateRandom;
	TacticalActor s;
	INT32 iCurrentGridNo =0;

	// WDS - Clean up inventory handling
	//memset( &s, 0, SIZEOF_SOLDIERTYPE );
	s.initialize();
	s.position().gridNo() = sStartGridNo1;
	s.position().level() = 0;
	s.roster().team() = 1;

	//reset the flag for gridno's
	for( iCurrentGridNo =0; iCurrentGridNo < WORLD_MAX; iCurrentGridNo++ )
	{
		gpWorldLevelData[ iCurrentGridNo ].uiFlags &= ~( MAPELEMENT_REACHABLE );
	}

	ReconfigurePathAI( ABSMAX_SKIPLIST_LEVEL, ABSMAX_TRAIL_TREE, ABSMAX_PATHQ );
	FindBestPath( &s, GRIDSIZE, 0, WALKING, COPYREACHABLE, PATH_THROUGH_PEOPLE );//dnl ch50 071009
	
	if (!TileIsOutOfBounds(sStartGridNo2))
	{
		s.position().gridNo() = sStartGridNo2;
		FindBestPath( &s, GRIDSIZE, 0, WALKING, COPYREACHABLE, PATH_THROUGH_PEOPLE );//dnl ch50 071009
	}
	RestorePathAIToDefaults();
}

// Whether the soldier can walk to an isolated part of the map, asked before the
// marking above on maps that have one, so inside the same saves.
BOOLEAN SoldierReachesIsolatedGridNo( TacticalActor *pSoldier, INT32 sGridNo )
{
	const PrivatePathSearchRandomScope privateRandom;
	return FindBestPath( pSoldier, sGridNo, pSoldier->position().level(), WALKING, NO_COPYROUTE, 0 ) != 0;
}

void RoofReachableTest( INT32 sStartGridNo, UINT8 ubBuildingID )
{
	TacticalActor s;
	INT32 sGridNo;

	// WDS - Clean up inventory handling
	//memset( &s, 0, SIZEOF_SOLDIERTYPE );
	s.initialize();
	s.position().gridNo() = sStartGridNo;
	s.position().level() = 1;
	s.roster().team() = 1;

	// clearing flags

	//for( sGridNo = 0 ; sGridNo < NOWHERE ; ++sGridNo )
	//for( sGridNo = 0 ; sGridNo < MAX_MAP_POS; ++sGridNo )
	for( sGridNo = 0 ; sGridNo < WORLD_MAX ; ++sGridNo )
	{
		gpWorldLevelData[ sGridNo ].uiFlags &= (~MAPELEMENT_REACHABLE);
	}

	gubBuildingInfoToSet = ubBuildingID;

	ReconfigurePathAI( ABSMAX_SKIPLIST_LEVEL, ABSMAX_TRAIL_TREE, ABSMAX_PATHQ );
	FindBestPath( &s, GRIDSIZE, 1, WALKING, FINDCLIMBPOINTS, 0 );//dnl ch50 071009
	RestorePathAIToDefaults();

	// set start position to reachable since path code sets it unreachable
	gpWorldLevelData[ sStartGridNo ].uiFlags |= MAPELEMENT_REACHABLE;

	// reset building variable
	gubBuildingInfoToSet = 0;
}

void ErasePath(char bEraseOldOne)
{
	INT32 iCnt;

 // NOTE: This routine must be called BEFORE anything happens that changes
 //		a merc's gridno, else the....

 //EraseAPCursor();

	if ( gfUIHandleShowMoveGrid )
	{
			gfUIHandleShowMoveGrid					= FALSE;

		RemoveTopmost( gsUIHandleShowMoveGridLocation, FIRSTPOINTERS4	);
		RemoveTopmost( gsUIHandleShowMoveGridLocation, FIRSTPOINTERS9	);
		RemoveTopmost( gsUIHandleShowMoveGridLocation, FIRSTPOINTERS2 );
		RemoveTopmost( gsUIHandleShowMoveGridLocation, FIRSTPOINTERS13 );
		RemoveTopmost( gsUIHandleShowMoveGridLocation, FIRSTPOINTERS15 );
		RemoveTopmost( gsUIHandleShowMoveGridLocation, FIRSTPOINTERS19 );
		RemoveTopmost( gsUIHandleShowMoveGridLocation, FIRSTPOINTERS20 );
	}

	if (!gusPathShown)
	{
	//OldPath = FALSE;
	return;
	}


 //if (OldPath > 0 && !eraseOldOne)
 //	return;

 //OldPath = FALSE;



	gusPathShown = FALSE;


	for (iCnt=0; iCnt < giPlotCnt; iCnt++)
	{
		//Grid[PlottedPath[cnt]].fstep = 0;

		RemoveAllObjectsOfTypeRange( guiPlottedPath[iCnt], FOOTPRINTS, FOOTPRINTS );

		RemoveAllOnRoofsOfTypeRange( guiPlottedPath[iCnt], FOOTPRINTS, FOOTPRINTS );

		//RemoveAllObjectsOfTypeRange( guiPlottedPath[iCnt], FIRSTPOINTERS, FIRSTPOINTERS );
	}

 //for (cnt=0; cnt < GRIDSIZE; cnt++)
 //	Grid[cnt].fstep = 0;
 //RemoveAllStructsOfTypeRange( gusEndPlotGridNo, GOODRING, GOODRING );

 giPlotCnt = 0;
 memset(guiPlottedPath,0,256*sizeof(UINT32));


}




INT32 PlotPath( TacticalActor *pSold, INT32 sDestGridNo, INT8 bCopyRoute, INT8 bPlot, INT8 bStayOn, UINT16 usMovementMode, INT8 bStealth, INT8 bReverse , INT16 sAPBudget)
{
	INT16 sTileCost,sPoints=0,sAnimCost=0;
	INT16 sPointsWalk=0,sPointsCrawl=0,sPointsRun=0,sPointsSwat=0;
	INT16 sExtraCostStand,sExtraCostSwat,sExtraCostCrawl;
	FLOAT sMovementAPsCost = 0; // added by SANDRO
	INT32 iLastGrid, sTempGrid;
	INT32 iCnt;
	INT32 sOldGrid=0;
	INT16 sFootOrderIndex;
	INT16 sSwitchValue;
	UINT16 usTileNum;
	UINT16 usMovementModeToUseForAPs;
	BOOLEAN	bIgnoreNextCost = FALSE;
	INT32 sTestGridNo;

	if ( bPlot && gusPathShown && !gpRecordedFootsteps )
	{
		ErasePath(FALSE);
	}

	gusAPtsToMove = 0;
	sTempGrid = pSold->position().gridNo();

	sFootOrderIndex = 0;

	// check for active reverse mode ( ALT key pressed )
	if ( gUIUseReverse )
		bReverse = gUIUseReverse;

	//gubNPCMovementMode = (UINT8) usMovementMode;
	// distance limit to reduce the cost of plotting a path to a location we can't reach

	// For now, use known hight adjustment
	// sevenfm: ignore person at destination if we are estimating path cost
	if ( gfRecalculatingExistingPathCost || FindBestPath( pSold, sDestGridNo, pSold->position().level(), usMovementMode, bCopyRoute, gfEstimatePath ? PATH_IGNORE_PERSON_AT_DEST : 0 ) )
	{
		// if soldier would be STARTING to run then he pays a penalty since it takes time to
		// run full speed
		if (pSold->animationPlayback().state() != RUNNING)
		{
			// for estimation purposes, always pay penalty
			sPointsRun = GetAPsStartRun( pSold ); // changed by SANDRO
		}

		//shadooow: a little hack to calculate correct AP cost because game doesn't allow to run in reverse and forces walk mode
		if (usMovementMode && (pSold->movement().reverse() || bReverse))
		{
			usMovementMode = WALKING;
		}

		// Add to points, those needed to start from different stance!
		sPoints = sPoints + MinAPsToStartMovement( pSold, usMovementMode );

		// We should reduce points for starting to run if first tile is a fence...
		sTestGridNo  = NewGridNo(pSold->position().gridNo(), DirectionInc( (UINT8)guiPathingData[0]));

		// WANNE: Quickfix for wrong pathing data (direction). This fixes crash that could rarly occur
		if ((UINT8)guiPathingData[0] > 7)
		{
			guiPathingData[0] = 0;
		}

		if ( gubWorldMovementCosts[ sTestGridNo ][ guiPathingData[0] ][ pSold->position().level()] == TRAVELCOST_FENCE )
		{
			if ( usMovementMode == RUNNING && pSold->animationPlayback().state() != RUNNING )
			{
				sPoints -= GetAPsStartRun( pSold ); // changed by SANDRO
			}
		}

		if (bStayOn)
		{
			iLastGrid = giPathDataSize+1;
		}
		else
		{
			iLastGrid = giPathDataSize;
		}

		INT16 usMovementModeBefore = pSold->animationPlayback().state();

		// sevenfm: moved calculations out of loop
		UINT16 usBackpackPenalty = 0;

		// Check for backpack
		if (UsingNewInventorySystem() && gGameExternalOptions.fBackPackWeightLowersAP)
		{
			INT8 bSlot = FindBackpackOnSoldier(pSold);
			if (bSlot != ITEM_NOT_FOUND)
			{
				UINT16 usBPPenalty = APBPConstants[AP_MODIFIER_PACK];
				if (bSlot == BPACKPOCKPOS) //Backpack carried on back
				{
					OBJECTTYPE * pObj = &(pSold->inventory()[BPACKPOCKPOS]);
					UINT16 usBackPackWeight = CalculateObjectWeight(pObj);
					// CalculateObjectWeight checks for active LBE gear. Unfortunately our backpack is not active since we are carrying it.
					// Sounds not intuitive at all, active means the LBE caries items (marked with blue *), but when put on the LBE adittional slots of our soldier
					// are activated where something can be carried. So we have to add the weights of those slots as well.
					std::vector<INT8> vbLBESlots;
					GetLBESlots(BPACKPOCKPOS, vbLBESlots);
					for (UINT8 i = 0; i < vbLBESlots.size(); i++)
					{
						pObj = &(pSold->inventory()[vbLBESlots[i]]);
						usBackPackWeight += CalculateObjectWeight(pObj);
					}
					usBPPenalty = min((usBackPackWeight / 50), usBPPenalty); //1 AP penalty for each 5kg of weight up to the penalty defined by AP_MODIFIER_PACK (default = 4)
				}
				else //Backpack carried not on back (maybe somewhere inside another LBE or in Hand?)
				{
					//apply full penalty
				}
				usBackpackPenalty = usBPPenalty;
			}
		}

		for ( iCnt=0; iCnt < iLastGrid; iCnt++ )
		{
			sExtraCostStand = 0;
			sExtraCostSwat = 0;
			sExtraCostCrawl = 0;
			// what is the next gridno in the path?
			sOldGrid	= sTempGrid;

			sTempGrid  = NewGridNo(sTempGrid, DirectionInc( (UINT8)guiPathingData[iCnt]));
			gfPlotPathEndDirection = GetDirectionToGridNoFromGridNo(sOldGrid, sTempGrid);
			// Get switch value...
			sSwitchValue = gubWorldMovementCosts[ sTempGrid ][ (INT8)guiPathingData[iCnt] ][ pSold->position().level()];

			usMovementModeToUseForAPs = usMovementMode;

			// WANNE.WATER: If our soldier is not on the ground level and the tile is a "water" tile, then simply set the tile to "FLAT_GROUND"
			// This should fix "problems" for special modified maps
			UINT8 ubTerrainID = gpWorldLevelData[ sTempGrid ].ubTerrainID;

			if ( TERRAIN_IS_WATER( ubTerrainID) && pSold->position().level() > 0 )
				ubTerrainID = FLAT_GROUND;

			// ATE - MAKE MOVEMENT ALWAYS WALK IF IN WATER
			if ( TERRAIN_IS_WATER( ubTerrainID) )
			{
				usMovementModeToUseForAPs = WALKING;
			}

			//shadooow: moved inside loop because it can happen we (re)start running after we walked in water
			if (sSwitchValue != TRAVELCOST_FENCE && usMovementModeToUseForAPs == RUNNING && usMovementModeBefore != RUNNING)
			{
				sPoints += GetAPsStartRun(pSold);
			}
			usMovementModeBefore = usMovementModeToUseForAPs;
			
			// get the tile cost for that tile based on WALKING
			sTileCost = TerrainActionPoints( pSold, sTempGrid, (INT8)guiPathingData[iCnt], pSold->position().level() );

			if ( bIgnoreNextCost )
			{
				bIgnoreNextCost = FALSE;
			}
			else
			{
				// ATE: If we have a 'special cost, like jump fence...
				if ( sSwitchValue == TRAVELCOST_FENCE )
				{
					sPoints = sPoints + sTileCost;

					bIgnoreNextCost = TRUE;

					// If we are changing stance ( either before or after getting there....
					// We need to reflect that...
					switch( usMovementModeToUseForAPs )
					{
						case RUNNING:
						case WALKING :
						case WALKING_WEAPON_RDY:
						case WALKING_DUAL_RDY:
						case WALKING_ALTERNATIVE_RDY :

							// silversurfer: It doesn't matter if we continue moving after the jump. If we were standing before we will stand up again.
/*							// Add here cost to go from crouch to stand AFTER fence hop....
							// Since it's AFTER.. make sure we will be moving after jump...
							if ( ( iCnt + 2 ) < iLastGrid )
							{
								sExtraCostStand += GetAPsCrouch(pSold, TRUE);

								// ATE: if running, charge extra point to start again
								if ( usMovementModeToUseForAPs == RUNNING )
								{
									sExtraCostStand += GetAPsStartRun(pSold);
								}

								sPoints = sPoints + sExtraCostStand;              
							}*/
							// Add cost to stand up after jump
							sExtraCostStand += GetAPsCrouch(pSold, TRUE);
							if ( ( iCnt + 2 ) < iLastGrid && usMovementModeToUseForAPs == RUNNING )
							{
								sExtraCostStand += GetAPsStartRun(pSold);
							}
							sPoints = sPoints + sExtraCostStand;              
							break;

						case SWATTING:
						case CROUCHEDMOVE_RIFLE_READY:
						case CROUCHEDMOVE_PISTOL_READY:
						case CROUCHEDMOVE_DUAL_READY:

							// Add cost to stand up once BEFORE....
							sExtraCostSwat += GetAPsCrouch(pSold, TRUE);
							sPoints = sPoints + sExtraCostSwat;              
							break;

						case CRAWLING:

							// Add cost to stand up before and go prone again after jumping
							sExtraCostCrawl += GetAPsCrouch(pSold, TRUE) + ( 2 * GetAPsProne(pSold, TRUE) );
							sPoints = sPoints + sExtraCostCrawl;              

							// Can't do it here.....
							break;

					}
				}
				else if (sTileCost > 0)
				{
					// else, movement is adjusted based on mode...

					if (sSwitchValue == TRAVELCOST_NOT_STANDING)
					{
						switch( usMovementModeToUseForAPs )
						{
							case RUNNING:
							case WALKING :
							case WALKING_WEAPON_RDY:
							case WALKING_DUAL_RDY:
							case WALKING_ALTERNATIVE_RDY :
								// charge crouch APs for ducking head!
								sExtraCostStand += GetAPsCrouch(pSold, TRUE);
								break;

							default:
								break;
						}
					}

					// so, then we must modify it for other movement styles and accumulate
					// CHRISL: Force display path to calculate AP cost differently if we're wearing a backpack
					///////////////////////////////////////////////////////////////////////////////////////////////////////////
					// SANDRO - This part have been modified "a bit" (see also "TerrainActionPoints" in "points.cpp")
					// Check movement modifiers
					switch( usMovementModeToUseForAPs )
					{
						case RUNNING:
							sMovementAPsCost = sTileCost + APBPConstants[AP_MODIFIER_RUN];
							break;
						case WALKING:
							if ( 0 && !(TacticalActorMobility::inWater(*pSold)) && ( (gAnimControl[ pSold->animationPlayback().state() ].uiFlags & ANIM_FIREREADY ) || (gAnimControl[ pSold->animationPlayback().state() ].uiFlags & ANIM_FIRE ) ))
							{
								sMovementAPsCost = sTileCost + APBPConstants[AP_MODIFIER_WALK] + APBPConstants[AP_MODIFIER_READY];	
							}
							else
							{
								sMovementAPsCost = sTileCost + APBPConstants[AP_MODIFIER_WALK];						
							}
							break;
						case WALKING_ALTERNATIVE_RDY :
							sMovementAPsCost = sTileCost + APBPConstants[AP_MODIFIER_WALK];
							break;
						case WALKING_WEAPON_RDY:
						case WALKING_DUAL_RDY:
							sMovementAPsCost = sTileCost + APBPConstants[AP_MODIFIER_WALK] + APBPConstants[AP_MODIFIER_READY];
							break;
						case SWATTING:
						case SIDE_STEP_CROUCH_RIFLE:
						case SIDE_STEP_CROUCH_PISTOL:
						case SIDE_STEP_CROUCH_DUAL:
						case CROUCHEDMOVE_RIFLE_READY:
						case CROUCHEDMOVE_PISTOL_READY:
						case CROUCHEDMOVE_DUAL_READY:
							sMovementAPsCost = sTileCost + APBPConstants[AP_MODIFIER_SWAT];
							break;
						case CRAWLING:
							sMovementAPsCost = sTileCost + APBPConstants[AP_MODIFIER_CRAWL];
							break;
						default:
							sMovementAPsCost = sTileCost;
							break;
					}
				
					// Check for reverse mode
					if ( pSold->movement().reverse() || bReverse )
						sMovementAPsCost += APBPConstants[AP_REVERSE_MODIFIER];

					// STOMP traits - Athletics trait decreases movement cost
					if ( gGameOptions.fNewTraitSystem && HAS_SKILL_TRAIT( pSold, ATHLETICS_NT ))
					{
						sMovementAPsCost = max(1, (sMovementAPsCost * (100 - gSkillTraitValues.ubATAPsMovementReduction) / 100.0f) );
					}

					// Moa: scuba fins and swimming background
					if ( pSold->inventory()[LEGPOS].exists() && HasItemFlag( pSold->inventory()[LEGPOS].usItem, SCUBA_FINS ) )
					{
						if ( TERRAIN_IS_HIGH_WATER( ubTerrainID) )
							sMovementAPsCost /= 2;
						else
							sMovementAPsCost *= 2;
					}
					if ( TERRAIN_IS_HIGH_WATER( ubTerrainID) )
						sMovementAPsCost = sMovementAPsCost * (100 + TacticalActorModifiers::backgroundValue(*pSold, BG_SWIMMING)) / 100.0f;

					// Check if doors if not player's merc (they have to open them manually)
					if ( sSwitchValue == TRAVELCOST_DOOR && pSold->roster().team() != gbPlayerNum )
					{
						sMovementAPsCost += GetAPsToOpenDoor( pSold ) + GetAPsToOpenDoor( pSold ); // Include open and close costs!
					}
					// Check for stealth mode
					if (pSold->movement().stealthMode() || bStealth)
					{
						// STOMP traits - Stealthy trait decreases stealth AP modifier
						if (gGameOptions.fNewTraitSystem && HAS_SKILL_TRAIT(pSold, STEALTHY_NT))
						{
							sMovementAPsCost += max(0.0f, (APBPConstants[AP_STEALTH_MODIFIER] * (100.0f - gSkillTraitValues.ubSTStealthModeSpeedBonus) / 100.0f));
						}
						else
						{
							sMovementAPsCost += APBPConstants[AP_STEALTH_MODIFIER];
						}
					}

					// Flugente: riot shields lower movement speed
					if ( TacticalActorEquipment::hasEquippedRiotShield(*pSold) )
					{
						sMovementAPsCost *= gItemSettings.fShieldMovementAPCostModifier;
					}
				
					// Flugente: dragging someone
					if (TacticalActorDragging::isDragging(*pSold))
					{
						sMovementAPsCost *= gItemSettings.fDragAPCostModifier;
					}

					// Check for backpack
					sMovementAPsCost += usBackpackPenalty;

					// moving diagonally
					if (guiPathingData[iCnt] & 1)
						sMovementAPsCost *= 1.4f;

					sPoints += (INT16)(sMovementAPsCost + 0.5f) + sExtraCostStand;
					///////////////////////////////////////////////////////////////////////////////////////////////////////////
				}		
			}

			// THIS NEXT SECTION ONLY NEEDS TO HAPPEN FOR CURSOR UI FEEDBACK, NOT ACTUAL COSTING

			if (bPlot && ( IsJa2TacticalTurnBasedCombat() ) ) // OR USER OPTION ON... ***)
			{
				// ATE; TODO: Put stuff in here to allow for fact of costs other than movement ( jump fence, open door )

				// CHRISL: Adjusted system to use different move costs while wearing a backpack
				////////////////////////////////////////////////////////////////////////////////////////////////////////////
				// SANDRO - This part was modified "a bit"
				sMovementAPsCost = sTileCost;

				// Check for reverse mode
				if ( pSold->movement().reverse() || bReverse )
				{
					sMovementAPsCost += APBPConstants[AP_REVERSE_MODIFIER];
				}

				// STOMP traits - Athletics trait decreases movement cost
				if ( gGameOptions.fNewTraitSystem && HAS_SKILL_TRAIT( pSold, ATHLETICS_NT ))
				{
					sPointsWalk += max(1, (INT16)((sMovementAPsCost + APBPConstants[AP_MODIFIER_WALK]) * (100 - gSkillTraitValues.ubATAPsMovementReduction) / 100.0f + 0.5f));
					sPointsCrawl += max(1, (INT16)((sMovementAPsCost + APBPConstants[AP_MODIFIER_CRAWL]) * (100 - gSkillTraitValues.ubATAPsMovementReduction) / 100.0f + 0.5f));
					sPointsSwat += max(1, (INT16)((sMovementAPsCost + APBPConstants[AP_MODIFIER_SWAT]) * (100 - gSkillTraitValues.ubATAPsMovementReduction) / 100.0f + 0.5f));
					sPointsRun += max(1, (INT16)((sMovementAPsCost + APBPConstants[AP_MODIFIER_RUN]) * (100 - gSkillTraitValues.ubATAPsMovementReduction) / 100.0f + 0.5f));
				}
				// Specify movement modes
				else
				{
					sPointsWalk += sMovementAPsCost + APBPConstants[AP_MODIFIER_WALK];
					sPointsCrawl += sMovementAPsCost + APBPConstants[AP_MODIFIER_CRAWL];
					sPointsSwat += sMovementAPsCost + APBPConstants[AP_MODIFIER_SWAT];
					sPointsRun += sMovementAPsCost + APBPConstants[AP_MODIFIER_RUN];
				}

				// Moa: scuba fins and swimming background
				if ( pSold->inventory()[LEGPOS].exists() && HasItemFlag( pSold->inventory()[LEGPOS].usItem, SCUBA_FINS ) )
				{
					if ( TERRAIN_IS_HIGH_WATER( ubTerrainID) )
					{
						sPointsWalk /= 2;
						sPointsCrawl /= 2;
						sPointsSwat /= 2;
						sPointsRun /= 2;
					}
					else
					{
						sPointsWalk *= 2;
						sPointsCrawl *= 2;
						sPointsSwat *= 2;
						sPointsRun *= 2;
					}
				}
				if ( TERRAIN_IS_HIGH_WATER( ubTerrainID) )
				{
					sPointsWalk = (sPointsWalk * (100 + TacticalActorModifiers::backgroundValue(*pSold, BG_SWIMMING))) / 100;
					sPointsCrawl = (sPointsCrawl * (100 + TacticalActorModifiers::backgroundValue(*pSold, BG_SWIMMING))) / 100;
					sPointsSwat = (sPointsSwat * (100 + TacticalActorModifiers::backgroundValue(*pSold, BG_SWIMMING))) / 100;
					sPointsRun = (sPointsRun * (100 + TacticalActorModifiers::backgroundValue(*pSold, BG_SWIMMING))) / 100;
				}
				// walking with weapon raised?
				if (!(TacticalActorMobility::inWater(*pSold)) && ( (gAnimControl[ pSold->animationPlayback().state() ].uiFlags & ANIM_FIREREADY ) || (gAnimControl[ pSold->animationPlayback().state() ].uiFlags & ANIM_FIRE ) ))
				{
					sPointsWalk += APBPConstants[AP_MODIFIER_READY];
				}
				// Check for stealth mode
				if ( pSold->movement().stealthMode() || bStealth )
				{
					 // STOMP traits - Stealthy trait decreases stealth AP modifier
					if ( gGameOptions.fNewTraitSystem && HAS_SKILL_TRAIT( pSold, STEALTHY_NT ))
					{
						 sPointsWalk += (max(0, (INT16)(APBPConstants[AP_STEALTH_MODIFIER] * (100 - gSkillTraitValues.ubSTStealthModeSpeedBonus) / 100.0f + 0.5f))); 
						 sPointsCrawl += (max(0, (INT16)(APBPConstants[AP_STEALTH_MODIFIER] * (100 - gSkillTraitValues.ubSTStealthModeSpeedBonus) / 100.0f + 0.5f)));
						 sPointsSwat += (max(0, (INT16)(APBPConstants[AP_STEALTH_MODIFIER] * (100 - gSkillTraitValues.ubSTStealthModeSpeedBonus) / 100.0f + 0.5f)));
						 sPointsRun += (max(0, (INT16)(APBPConstants[AP_STEALTH_MODIFIER] * (100 - gSkillTraitValues.ubSTStealthModeSpeedBonus) / 100.0f + 0.5f)));
					}
					else
					{
						sPointsWalk += APBPConstants[AP_STEALTH_MODIFIER];
						sPointsCrawl += APBPConstants[AP_STEALTH_MODIFIER];
						sPointsSwat += APBPConstants[AP_STEALTH_MODIFIER];
						sPointsRun += APBPConstants[AP_STEALTH_MODIFIER];
					}
				}

				// Flugente: riot shields lower movement speed
				if ( TacticalActorEquipment::hasEquippedRiotShield(*pSold) )
				{
					sPointsWalk *= gItemSettings.fShieldMovementAPCostModifier;
					sPointsCrawl *= gItemSettings.fShieldMovementAPCostModifier;
					sPointsSwat *= gItemSettings.fShieldMovementAPCostModifier;
					sPointsRun *= gItemSettings.fShieldMovementAPCostModifier;
				}

				// Flugente: dragging someone
				if (TacticalActorDragging::isDragging(*pSold))
				{
					sPointsWalk *= gItemSettings.fDragAPCostModifier;
					sPointsCrawl *= gItemSettings.fDragAPCostModifier;
					sPointsSwat *= gItemSettings.fDragAPCostModifier;
					sPointsRun *= gItemSettings.fDragAPCostModifier;
				}

				// Check for backpack
				// Moa: apply penalty for heavily packed backpack (wobble penalty)				
				sPointsWalk += usBackpackPenalty;
				sPointsCrawl += usBackpackPenalty;
				sPointsSwat += usBackpackPenalty;
				sPointsRun += usBackpackPenalty;

				if ( sExtraCostStand )
				{
					sPointsWalk += sExtraCostStand;
					sPointsCrawl += sExtraCostStand;
					sPointsSwat += sExtraCostStand;
					sPointsRun += sExtraCostStand;
				}
				////////////////////////////////////////////////////////////////////////////////////////////////////////////
			}

			if ( iCnt == 0 && bPlot )
			{
				gusAPtsToMove = sPoints;

				if ( !gpRecordedFootsteps )
					giPlotCnt = 0;

			}

			//if ( IsJa2TacticalTurnBasedCombat() ) // OR USER OPTION "show paths" ON... ***
			{
				if (bPlot && ((iCnt < (iLastGrid-1)) || (iCnt < iLastGrid && bStayOn)))
				{
					if ( !gpRecordedFootsteps )
						guiPlottedPath[giPlotCnt++] = sTempGrid;

					PlottedFootstep step;
					step.grid = sTempGrid;

					// we need a footstep graphic ENTERING the next tile

					// get the direction
					usTileNum = (UINT16) guiPathingData[iCnt] + 2;
					if (usTileNum > 8)
					{
						usTileNum = 1;
					}
					step.entering = (UINT8)usTileNum;

					// Are we a vehicle?
					//if ( pSold->status().flags() & SOLDIER_VEHICLE )
					//{
					//	// did we exceed WALK cost?
					//	if ( sPointsSwat > sAPBudget)
					//	{
					//		sFootOrderIndex = 4;
					//	}
					//	else
					//	{
					//		sFootOrderIndex = 3;
					//	}
					//}
					//else
					{
						// did we exceed CRAWL cost?
						if (sFootOrderIndex == 0 && sPointsCrawl > sAPBudget)
						{
							sFootOrderIndex++;
						}

						// did we exceed WALK cost?
						if (sFootOrderIndex == 1 && sPointsSwat > sAPBudget)
						{
							sFootOrderIndex++;
						}

						// did we exceed SWAT cost?
						if (sFootOrderIndex == 2 && sPointsWalk > sAPBudget)
						{
							sFootOrderIndex++;
						}

						// did we exceed RUN cost?
						if (sFootOrderIndex == 3 && sPointsRun > sAPBudget)
						{
							sFootOrderIndex++;
						}
					}

					// Adjust based on what mode we are in: red outside a turn
					step.colour = ( (gTacticalStatus.uiFlags & REALTIME ) || !(IsJa2TacticalCombatActive() ) ) ? 4 : (UINT8)sFootOrderIndex;

					// we need a footstep graphic LEAVING this tile

					// get the direction using the NEXT tile (thus iCnt+1 as index)
					usTileNum = (UINT16) guiPathingData[iCnt + 1] + 2;
					if (usTileNum > 8)
					{
						usTileNum = 1;
					}


					// this is a LEAVING footstep which is always the second set of 8
					step.leaving = (UINT8)( usTileNum + 8 );

					if ( gpRecordedFootsteps )
						gpRecordedFootsteps->push_back( step );
					else
						DrawPlottedFootstep( step, pSold->position().level() );
				}

			}		// end of if turn based or real-time user option "show paths" on...
		}

		if ( bPlot && !gpRecordedFootsteps )
		{
			gusPathShown = TRUE;
		}

 } 	// end of found a path

 // reset distance limit
 gubNPCDistLimit = 0;

 return(sPoints);

}

INT32 UIPlotPath( TacticalActor *pSold, INT32 sDestGridNo, INT8 bCopyRoute, INT8 bPlot, INT8 bStayOn, UINT16 usMovementMode, INT8 bStealth, INT8 bReverse , INT16 sAPBudget)
{
	// This function is specifically for UI calls to the pathing routine, to
	// check whether the shift key is pressed, etc.
	INT32	 sRet;

	if ( _KeyDown( SHIFT ) )
	{
		gfPlotDirectPath = TRUE;
	}

	// If we are on the same level as the interface level, continue, else return
	if ( pSold->position().level() != gsInterfaceLevel )
	{
		return( 0 );
	}

	if ( gGameSettings.fOptions[ TOPTION_ALWAYS_SHOW_MOVEMENT_PATH ] )
	{
		bPlot = TRUE;
	}

	sRet = PlotPath( pSold, sDestGridNo, bCopyRoute, bPlot, bStayOn, usMovementMode, bStealth, bReverse, sAPBudget);
	gfPlotDirectPath = FALSE;
	return( sRet );
}

INT16 RecalculatePathCost( TacticalActor *pSoldier, UINT16 usMovementMode )
{
	// AI function for a soldier already with a path; this will return the cost of that path using the given movement mode
	INT16	sRet;

	if ( !pSoldier->pathing().stored() || pSoldier->pathing().pathSize() == 0 )
	{
		return( 0 );
	}

	gfRecalculatingExistingPathCost = TRUE;
	sRet = PlotPath( pSoldier, pSoldier->pathing().finalDestinationGrid(), NO_COPYROUTE, FALSE, FALSE, usMovementMode, FALSE, FALSE, 0 );
	gfRecalculatingExistingPathCost = FALSE;
	return( sRet );
}

INT32 EstimatePlotPath( TacticalActor *pSold, INT32 sDestGridNo, INT8 bCopyRoute, INT8 bPlot, INT8 bStayOn, UINT16 usMovementMode, INT8 bStealth, INT8 bReverse , INT16 sAPBudget)
{
	// This function is specifically for AI calls to estimate path cost to a location
	// It sets stuff up to ignore all people
	INT32			sRet;

	gfEstimatePath = TRUE;

	sRet = PlotPath( pSold, sDestGridNo, bCopyRoute, bPlot, bStayOn, usMovementMode, bStealth, bReverse, sAPBudget);

	gfEstimatePath = FALSE;

	return( sRet );
}


UINT8 InternalDoorTravelCost( TacticalActor * pSoldier, INT32 iGridNo, UINT8 ubMovementCost, BOOLEAN fReturnPerceivedValue, INT32 * piDoorGridNo, BOOLEAN fReturnDoorCost )
{
	// This function will return either TRAVELCOST_DOOR (in place of closed door cost),
	// TRAVELCOST_OBSTACLE, or the base ground terrain
	// travel cost, depending on whether or not the door is open or closed etc.
	BOOLEAN				fDoorIsObstacleIfClosed=FALSE;
	INT32					iDoorGridNo=-1;
	DOOR_STATUS *	pDoorStatus;
	DOOR *				pDoor;
	STRUCTURE *		pDoorStructure;
	BOOLEAN				fDoorIsOpen;
	UINT8					ubReplacementCost;

	if ( IS_TRAVELCOST_DOOR( ubMovementCost ) )
	{
		ubReplacementCost = TRAVELCOST_OBSTACLE;

		switch( ubMovementCost )
		{
			case TRAVELCOST_DOOR_CLOSED_HERE:
				fDoorIsObstacleIfClosed = TRUE;
				iDoorGridNo = iGridNo;
				ubReplacementCost = TRAVELCOST_DOOR;
				break;
			case TRAVELCOST_DOOR_CLOSED_N:
				fDoorIsObstacleIfClosed = TRUE;
				iDoorGridNo = iGridNo + dirDelta[ NORTH ];
				ubReplacementCost = TRAVELCOST_DOOR;
				break;
			case TRAVELCOST_DOOR_CLOSED_W:
				fDoorIsObstacleIfClosed = TRUE;
				iDoorGridNo = iGridNo + dirDelta[ WEST ];
				ubReplacementCost = TRAVELCOST_DOOR;
				break;
			case TRAVELCOST_DOOR_OPEN_HERE:
				fDoorIsObstacleIfClosed = FALSE;
				iDoorGridNo = iGridNo;
				break;
			case TRAVELCOST_DOOR_OPEN_N:
				fDoorIsObstacleIfClosed = FALSE;
				iDoorGridNo = iGridNo + dirDelta[ NORTH ];
				break;
			case TRAVELCOST_DOOR_OPEN_NE:
				fDoorIsObstacleIfClosed = FALSE;
				iDoorGridNo = iGridNo + dirDelta[ NORTHEAST ];
				break;
			case TRAVELCOST_DOOR_OPEN_E:
				fDoorIsObstacleIfClosed = FALSE;
				iDoorGridNo = iGridNo + dirDelta[ EAST ];
				break;
			case TRAVELCOST_DOOR_OPEN_SE:
				fDoorIsObstacleIfClosed = FALSE;
				iDoorGridNo = iGridNo + dirDelta[ SOUTHEAST ];
				break;
			case TRAVELCOST_DOOR_OPEN_S:
				fDoorIsObstacleIfClosed = FALSE;
				iDoorGridNo = iGridNo + dirDelta[ SOUTH ];
				break;
			case TRAVELCOST_DOOR_OPEN_SW:
				fDoorIsObstacleIfClosed = FALSE;
				iDoorGridNo = iGridNo + dirDelta[ SOUTHWEST ];
				break;
			case TRAVELCOST_DOOR_OPEN_W:
				fDoorIsObstacleIfClosed = FALSE;
				iDoorGridNo = iGridNo + dirDelta[ WEST ];
				break;
			case TRAVELCOST_DOOR_OPEN_NW:
				fDoorIsObstacleIfClosed = FALSE;
				iDoorGridNo = iGridNo + dirDelta[ NORTHWEST ];
				break;
			case TRAVELCOST_DOOR_OPEN_N_N:
				fDoorIsObstacleIfClosed = FALSE;
				iDoorGridNo = iGridNo + dirDelta[ NORTH ] + dirDelta[ NORTH ];
				break;
			case TRAVELCOST_DOOR_OPEN_NW_N:
				fDoorIsObstacleIfClosed = FALSE;
				iDoorGridNo = iGridNo + dirDelta[ NORTHWEST ] + dirDelta[ NORTH ];
				break;
			case TRAVELCOST_DOOR_OPEN_NE_N:
				fDoorIsObstacleIfClosed = FALSE;
				iDoorGridNo = iGridNo + dirDelta[ NORTHEAST ] + dirDelta[ NORTH ];
				break;
			case TRAVELCOST_DOOR_OPEN_W_W:
				fDoorIsObstacleIfClosed = FALSE;
				iDoorGridNo = iGridNo + dirDelta[ WEST ] + dirDelta[ WEST ];
				break;
			case TRAVELCOST_DOOR_OPEN_SW_W:
				fDoorIsObstacleIfClosed = FALSE;
				iDoorGridNo = iGridNo + dirDelta[ SOUTHWEST ] + dirDelta[ WEST ];
				break;
			case TRAVELCOST_DOOR_OPEN_NW_W:
				fDoorIsObstacleIfClosed = FALSE;
				iDoorGridNo = iGridNo + dirDelta[ NORTHWEST ] + dirDelta[ WEST ];
				break;
			default:
				break;
		}

		if ( pSoldier && (pSoldier->status().flags() & SOLDIER_MONSTER || pSoldier->status().flags() & SOLDIER_ANIMAL) )
		{
			// can't open doors!
			ubReplacementCost = TRAVELCOST_OBSTACLE;
		}

		if (piDoorGridNo)
		{
			// return gridno of door through pointer
			*piDoorGridNo = iDoorGridNo;
		}

		if ( fReturnPerceivedValue && gpWorldLevelData[ iDoorGridNo ].ubExtFlags[0] & MAPELEMENT_EXT_DOOR_STATUS_PRESENT )
		{
			// check door status
			pDoorStatus = GetDoorStatus( iDoorGridNo );
			if (pDoorStatus)
			{
				fDoorIsOpen = (pDoorStatus->ubFlags & DOOR_PERCEIVED_OPEN) != 0;
			}
			else
			{
				// abort!
				return( ubMovementCost );
			}
		}
		else
		{
			// check door structure
			pDoorStructure = FindStructure( iDoorGridNo, STRUCTURE_ANYDOOR );
			if (pDoorStructure)
			{
				fDoorIsOpen = (pDoorStructure->fFlags & STRUCTURE_OPEN) != 0;
			}
			else
			{
				// abort!
				return( ubMovementCost );
			}
		}
		// now determine movement cost
		if (fDoorIsOpen)
		{
			if (fDoorIsObstacleIfClosed)
			{
				ubMovementCost = gTileTypeMovementCost[ gpWorldLevelData[ iGridNo ].ubTerrainID ];
			}
			else
			{
				ubMovementCost = ubReplacementCost;
			}
		}
		else
		{
			if (fDoorIsObstacleIfClosed)
			{
				// door is closed and this should be an obstacle, EXCEPT if we are calculating
				// a path for an enemy or NPC with keys

				// creatures and animals can't open doors!
				if ( fReturnPerceivedValue || ( pSoldier && (pSoldier->status().flags() & SOLDIER_MONSTER || pSoldier->status().flags() & SOLDIER_ANIMAL ) ) )
				{
					ubMovementCost = ubReplacementCost;
				}
				else
				{
					// have to check if door is locked and NPC does not have keys!
					pDoor = FindDoorInfoAtGridNo( iDoorGridNo );
					if ( pDoor )
					{
						if ( ( !pDoor->fLocked || (pSoldier && pSoldier->inventory().keyAccess()) ) && !fReturnDoorCost )
						{
							ubMovementCost = gTileTypeMovementCost[ gpWorldLevelData[ iGridNo ].ubTerrainID ];
						}
						else
						{
							ubMovementCost = ubReplacementCost;
						}
					}
					else
					{
						ubMovementCost = ubReplacementCost;
					}
				}
			}
			else
			{
				ubMovementCost = gTileTypeMovementCost[ gpWorldLevelData[ iGridNo ].ubTerrainID ];
			}
		}

	}
	return( ubMovementCost );

}

UINT8 DoorTravelCost( TacticalActor * pSoldier, INT32 iGridNo, UINT8 ubMovementCost, BOOLEAN fReturnPerceivedValue, INT32 * piDoorGridNo )
{
	return( InternalDoorTravelCost( pSoldier, iGridNo, ubMovementCost, fReturnPerceivedValue, piDoorGridNo, FALSE ) );
}
