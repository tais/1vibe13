#include <Engine/Adapters/JA2/TacticalMoveDiagnostic.h>
/*
	Filename		:		pathai.h
	Author			:		Ray E. Bornert II
	Date			:		1992-MAR-15

	Copyright (C) 1993 HixoxiH Software
*/

#ifndef _PATHAI_H
#define _PATHAI_H
#include "Isometric Utils.h"

namespace ASTAR {
#include "BinaryHeap.hpp"
#include <vector>

enum eAStar
{
	AStar_Init,
	AStar_Open,
	AStar_Closed
};

class AStar_Data
{
public:
	AStar_Data()
	{
		cost = directionFromPrev = 0;
		extraGCoverCost = -1;//-1 means we have not stopped at this node
		wasBackwards = false;
		status = AStar_Init;
		parent = -1;
		stamp = 0;//generation stamp: 0 != any live generation (which starts at 1)
	};
	// Generation stamp for lazy reset: a node's status/cost are only "live" when
	// stamp == AStarPathfinder::currentSearchGeneration. This replaces the per-search
	// full-array clear of ResetAStarList(). See SetAStarStatus/GetAStarStatus.
	UINT32		stamp;
	// h is calculated on the fly
	INT16		cost;//G
	//int			f;//F is also calculated on the fly
	//int			APCost;//the APs spent to get here // Isn't this the same as "cost"?
	int			extraGCoverCost;//an extra cost that makes stopping in midpath at a node with little cover worse
	INT32		parent;
	eAStar		status;
	//int			prevCost;
	bool		wasBackwards;
	UINT8		directionFromPrev;
	int			numSteps;
};

class AStarPathfinder
{
public:
	AStarPathfinder			();
	~AStarPathfinder		()	{ delete[] AStarData; AStarData = nullptr; }
	static AStarPathfinder&	GetInstance();
	int				GetPath	(TacticalActor *s ,
							INT32 dest,
							INT8 ubLevel,
							INT16 usMovementMode,
							INT8 bCopy,
							UINT8 fFlags );

	// The AStarData closed-list buffer is sized to the active world (WORLD_MAX),
	// allocated/freed alongside the world by InitPathAI()/ShutDownPathAI().
	bool			AllocateAStarData	();
	void			FreeAStarData		();

private:
	static	AStarPathfinder* pThis;
	// TrackIndex=true: maintain a gridno->heap-index map so the A* decrease-key
	// (editElement) does O(1) findData instead of an O(n) linear scan.
	CBinaryHeap<int, INT32, true>	OpenHeap;

	// The "closed list" is the AStarData array below which is also the path backtrace when a path is found.

	// For PythSpacesAway, we do not really need the distance, but rather something to compare against.
	// So I will eliminate the sqrt function from the result for the sake of speed.  This means that when comparing against
	// input distances, we should square them.  This is one of the variables that needs to hold the squared value.
	int		gubNPCDistLimitSq;

	UINT8	direction;//current direction
	UINT8	startDir;
	UINT8	endDir;
	UINT8	lastDir;
	bool	startingLoop;

	TacticalActor*	pSoldier;
	INT8	onRooftop;//aka ubLevel, not sure if this bool is logically reversed yet
	bool	fNonSwimmer;
	bool	fPathingForPlayer;
	bool	fPathAroundPeople;
	bool	fGoingThroughDoor;
	INT16	bOKToAddStructID;
	int		bLoopState;
	bool	bWaterToWater;
	bool	fVisitSpotsOnlyOnce;
	bool	fCheckedBehind;
	bool	fTurnBased;
	bool	fCloseGoodEnough;
	bool	fContinuousTurnNeeded;
	bool	fConsiderPersonAtDestAsObstacle;
	bool	fCopyReachable;
	bool	fCopyPathCosts;
	bool	fFindClimbPoints;

	int		maxAPBudget;//the gubNPCAPBudget
	int		mercsMaxAPs;//the merc only has so many points to move with
	UINT16	movementMode;
	int		sClosePathLimitSq;

	int		travelcostDiag;
	int		travelcostOrth;
	INT16	PATHAI_VISIBLE_DEBUG_Counter;

	//vehicle defined in cpp
	//#ifdef VEHICLE
		BOOLEAN fMultiTile;
		STRUCTURE_FILE_REF * pStructureFileRef;
	//#endif

	// member variables to prevent passing them around
	INT32		StartNode;
	INT32		DestNode;
	INT32		CurrentNode;
	INT32		ParentNode;

	// WANNE - BMP: DONE!
	//AStar_Data	AStarData[WORLD_MAX];
	// Right-sized: heap buffer of WORLD_MAX entries instead of a ~96MB inline
	// MAX_ALLOWED_WORLD_MAX array. new[]/delete[] so the AStar_Data ctor still
	// runs (preserves the extraGCoverCost == -1 "not visited" default).
	AStar_Data*	AStarData;

	// Monotonically increasing per-search id. Bumped once at the start of every
	// pathfind (in ResetAStarList) instead of clearing the whole AStarData array.
	// A node whose stamp != this value reads as fresh (status AStar_Init, cost 0).
	UINT32		currentSearchGeneration;





	INT16	AStar	();

	void	ExecuteAStarLogic();

	void	ResetAStarList	();

	int		TerrainCostToAStarG(int const terrainCost);
	int		CalcG			(int* pPrevCost);
	INT16	CalcAP			(int const terrainCost, UINT8 const direction);
	int		CalcH			();
	int		CalcGCover		(int const NodeIndex,
							int const APCost);
	INT16	CalcStartingAP	();

			//including THREATTYPE was a pain, so pass by value
	int		CalcCoverValue	(INT32 sMyGridNo, INT32 iMyThreat, INT32 iMyAPsLeft,
							INT32 myThreatsiOrigRange, INT32 myThreatssGridNo, TacticalActor* myThreatspOpponent,
							INT32 myThreatsiValue, INT32 myThreatsiAPs, INT32 myThreatsiCertainty);

	// status/cost are virtualized by the generation stamp: a node not touched in the
	// current search reads as AStar_Init / cost 0 (exactly what the old per-search
	// full-array clear produced) without writing to it.
	eAStar	GetAStarStatus	(const INT32 node) const {return AStarData[node].stamp == currentSearchGeneration ? AStarData[node].status : AStar_Init;};
	INT32	GetAStarParent	(const INT32 node) const {return AStarData[node].parent;};
	INT16	GetAStarG		(INT32 node) const {return AStarData[node].stamp == currentSearchGeneration ? AStarData[node].cost : (INT16)0;};
	int		GetExtraGCover	(const INT32 node) const {return AStarData[node].extraGCoverCost;};
	//int		GetAStarF		(const INT16 node) const {return AStarData[node].f;};
	//int		GetActionPoints	(const INT16 node) const {return AStarData[node].APCost;};
	bool	GetLoopState	(const INT32 node) const {return AStarData[node].wasBackwards;};
	//int		GetPrevCost		(const INT16 node) const {return AStarData[node].prevCost;};
	UINT8	GetDirection	(const INT32 node) const {return AStarData[node].directionFromPrev;};
	int		GetNumSteps		(const INT32 node) const {return AStarData[node].numSteps;};

	// Every Set* marks the node live for the current search. SetAStarStatus is always
	// part of the write batch when a node first becomes Open/Closed, so the stamp and
	// the status field are written together and status virtualization stays exact.
	void	SetAStarStatus	(const INT32 node, const eAStar status) {AStarData[node].stamp = currentSearchGeneration; AStarData[node].status = status;};
	void	SetAStarParent	(const INT32 node, const INT32 parent) {AStarData[node].stamp = currentSearchGeneration; AStarData[node].parent = parent;};
	void	SetAStarG		(const INT32 node, const INT16 cost) {AStarData[node].stamp = currentSearchGeneration; AStarData[node].cost = cost;};
	void	SetExtraGCover	(const INT32 node, const int extraGCoverCost) {AStarData[node].stamp = currentSearchGeneration; AStarData[node].extraGCoverCost = extraGCoverCost;};
	//void	SetAStarF		(const INT16 node, const int f) {AStarData[node].f = f;};
	//void	SetActionPoints	(const INT16 node, const int APCost) {AStarData[node].APCost = APCost;};
	void	SetLoopState	(const INT32 node, const int loopState);
	//void	SetPrevCost		(const INT16 node, const int prevCost) {AStarData[node].prevCost = prevCost;};
	void	SetDirection	(const INT32 node, const UINT8 direction) {AStarData[node].stamp = currentSearchGeneration; AStarData[node].directionFromPrev = direction;};
	void	SetNumSteps		(const INT32 node, const int steps) {AStarData[node].stamp = currentSearchGeneration; AStarData[node].numSteps = steps;};

	int		PythSpacesAway	(const INT32 node1,
							const INT32 node2);
	INT16	SpacesAway		(const INT32 node1,
							const INT32 node2);
	//bool	IsDiagonal		(const INT16 node1,
	//						const INT16 node2) {return (abs(node1.x - node2.x) && abs(node1.y - node2.y));};
	bool	IsDiagonal		(int const direction) {return (direction & 1);};
	void	InitVehicle		();
	int		VehicleObstacleCheck();
	bool	WantToTraverse	(); // Renamed this because it doesn't mean "can we traverse" but rather, if it is profitable to.
	bool	IsSomeoneInTheWay();
	void	IncrementLoop	();
	void	InitLoop		();
	bool	ContinueLoop	();
};

};//end namespace ASTAR


BOOLEAN InitPathAI( void );
void ShutDownPathAI( void );
INT32 PlotPath( TacticalActor *pSold, INT32 sDestGridNo, INT8 bCopyRoute, INT8 bPlot, INT8 bStayOn, UINT16 usMovementMode, INT8 bStealth, INT8 bReverse , INT16 sAPBudget);
// Stock's move cursor cost for a preview: PlotPath inside a probe scope that
// restores every path global it borrows. False when there is no path.
bool PreviewPlotPathCost(TacticalActor& actor, INT32 destination, UINT16 movementMode, INT16& apCost) noexcept;
// One tile of the path stock's move cursor plots: the FOOTPRINTS pictures of the foot
// that enters it (1 to 8) and the one that leaves it (9 to 16), and which of the five
// colours: 0 crawl, 1 swat, 2 walk, 3 run, 4 too far, and always 4 outside a turn.
struct PlottedFootstep
{
	INT32 grid = -1;
	UINT8 entering = 1;
	UINT8 leaving = 9;
	UINT8 colour = 0;
};
// Puts one plotted step into the world, and takes all steps of a tile out again.
void DrawPlottedFootstep(const PlottedFootstep& step, INT8 bLevel);
void ErasePlottedFootsteps(INT32 sGridNo);
// Those footprints for a preview: the world and the path the UI shows stay as they are.
bool PreviewPlotPathSteps(TacticalActor& actor, INT32 destination, UINT16 movementMode,
	std::vector<PlottedFootstep>& steps) noexcept;
// Stock's talk walk-up spot (HandleTalkInit): the sweet spot within `radius` of
// the NPC the merc walks to before talking, found inside a probe scope (no
// campaign random, every path global restored). NOWHERE when he can't get there.
INT32 FindTalkApproachGrid(TacticalActor& merc, INT32 npcGrid, UINT16 movementMode, INT8 radius) noexcept;
// Stock's tile for using a door or a crate (FindAdjacentGridEx with the door
// flag) and the points for the walk there, found inside a probe scope. NOWHERE
// when the merc can't get there.
INT32 FindDoorActionGrid(TacticalActor& merc, INT32 doorGrid, UINT8& direction, INT32& walkCost) noexcept;
// Stock's pickup of what lies on `poolGrid`: the tile the merc takes it from
// (beside a table or crate) and the points for the walk and the pickup, found
// inside a probe scope. False when the merc can't get there.
bool FindItemPickupAction(TacticalActor& merc, INT32 poolGrid, INT32& actionGrid, UINT16& cost) noexcept;
// Stock's melee walk-up (HandleItem's punch and blade searches) and the cost
// stock's melee cursor shows (CalcTotalAPsToAttack, the walk included), found
// inside a probe scope: the tile the merc strikes from, the tile and direction
// it strikes. NOWHERE when there is no such tile or no path to it.
INT32 FindMeleeActionGrid(TacticalActor& merc, INT32 targetGrid, bool blade, UINT8& direction,
	INT32& strikeGrid, INT16& apCost, INT16 aimTime = 0) noexcept;
// Stock's first-aid walk-up (HandleItem's medkit branch): the tile the medic
// treats from (FindAdjacentGridEx forced to the person: the four straight
// neighbours), the direction it then faces and the tile it treats, and the
// walk's cost (stock adds it to the begin cost), found inside a probe scope.
// NOWHERE when there is no such tile or no path to it. With `turnCost`, also
// the turn stock's first-aid cursor adds there (CalculateActionTurningCost).
INT32 FindFirstAidActionGrid(TacticalActor& medic, INT32 patientGrid, UINT8& direction, INT32& treatedGrid,
	INT16& walkCost, INT16* turnCost = nullptr) noexcept;
// How stock's HandleItem looks for the tile an item in hand is used from: on
// the tile itself (a bomb), beside it (building), beside the person or the thing
// there (most items), or at a door. A blade has FindMeleeActionGrid.
enum class HandItemReach : UINT8 { OntoTile, Beside, BesidePerson, Door };
// That tile, the direction the merc then faces, the tile the item is used on
// (the person's own) and the walk's cost, found inside a probe scope. A vehicle
// is served from any tile that touches it, else from stock's sweet spot beside
// it. NOWHERE when there is no such tile or no path to it.
INT32 FindHandItemActionGrid(TacticalActor& merc, INT32 targetGrid, HandItemReach reach, TacticalActor* vehicle,
	UINT8& direction, INT32& usedGrid, INT16& walkCost) noexcept;
INT32 UIPlotPath( TacticalActor *pSold, INT32 sDestGridNo, INT8 bCopyRoute, INT8 bPlot, INT8 bStayOn, UINT16 usMovementMode, INT8 bStealth, INT8 bReverse , INT16 sAPBudget);
INT32 EstimatePlotPath( TacticalActor *pSold, INT32 sDestGridNo, INT8 bCopyRoute, INT8 bPlot, INT8 bStayOn, UINT16 usMovementMode, INT8 bStealth, INT8 bReverse , INT16 sAPBudget);

void ErasePath(char bEraseOldOne);
INT32 FindBestPath(TacticalActor *s , INT32 sDestination, INT8 ubLevel, INT16 usMovementMode, INT8 bCopy, UINT8 fFlags );
// Main-thread admission probe: uses ordinary path policy (stock's exit-walk
// policy, gfPlotPathToExitGrid, with exitGridPath; 11.26b), a private skip-list RNG,
// and isolated output scratch. Restores actor/path policy on every exit; leaves
// the native pathfinder's internal search generations free to advance normally.
bool FindBestPathForMoveAdmission(TacticalActor& actor, INT32 destination,
    INT8 level, INT16 movementMode, UINT8& firstDirection,
	TacticalMoveFailure* failure = nullptr, bool exitGridPath = false) noexcept;
void GlobalReachableTest( INT32 sStartGridNo );
void GlobalItemsReachableTest( INT32 sStartGridNo1, INT32 sStartGridNo2 );
BOOLEAN SoldierReachesIsolatedGridNo( TacticalActor *pSoldier, INT32 sGridNo );
void RoofReachableTest( INT32 sStartGridNo, UINT8 ubBuildingID );
void LocalReachableTest( INT32 sStartGridNo, INT8 bRadius );

UINT8 DoorTravelCost( TacticalActor * pSoldier, INT32 iGridNo, UINT8 ubMovementCost, BOOLEAN fReturnPerceivedValue, INT32 * piDoorGridNo );
UINT8 InternalDoorTravelCost( TacticalActor * pSoldier, INT32 iGridNo, UINT8 ubMovementCost, BOOLEAN fReturnPerceivedValue, INT32 * piDoorGridNo, BOOLEAN fReturnDoorCost );

INT16 RecalculatePathCost( TacticalActor *pSoldier, UINT16 usMovementMode );

//dnl ch50 071009
// ABSOLUTE maximums
#define ABSMAX_SKIPLIST_LEVEL 10				// was 5
#define ABSMAX_TRAIL_TREE (WORLD_MAX)			// was 16384
#define ABSMAX_PATHQ (ABSMAX_TRAIL_TREE/16)		// was 512
// STANDARD maximums... configurable!
#define MAX_SKIPLIST_LEVEL ABSMAX_SKIPLIST_LEVEL// was 5
#define MAX_TRAIL_TREE ABSMAX_TRAIL_TREE		// was 16384
#define MAX_PATHQ ABSMAX_PATHQ					// was 512
// Lesh: setup max length of path
#define MAX_PATH_DATA_LENGTH MAX_PATHQ			// was 512

#define TRAILCELLTYPE UINT16 //Lalien: moved form pathai.cpp
// Exporting these global variables
extern UINT32* guiPathingData;
extern INT16 gubNPCAPBudget;
extern UINT16 gusNPCMovementMode;
extern UINT8 gubNPCDistLimit;
extern UINT8 gubNPCPathCount;
extern BOOLEAN gfPlotPathToExitGrid;
extern BOOLEAN gfNPCCircularDistLimit;
extern BOOLEAN gfEstimatePath;
extern BOOLEAN	gfPathAroundObstacles;
extern UINT8 gubGlobalPathFlags;
extern UINT8 gfPlotPathEndDirection;

// Ian's terrain values for travelling speed/pathing purposes
// Fixed by CJC March 4, 1998.	Please do not change these unless familiar
// with how this will affect the path code!

#define TRAVELCOST_NONE						0
#define TRAVELCOST_FLAT						10
#define TRAVELCOST_BUMPY					12
#define TRAVELCOST_GRASS					12
#define TRAVELCOST_THICK					16
#define TRAVELCOST_DEBRIS					20
#define TRAVELCOST_SHORE					30
#define TRAVELCOST_KNEEDEEP				36
#define TRAVELCOST_DEEPWATER			50
#define TRAVELCOST_FENCE					40

// these values are used to indicate "this is an obstacle
// if there is a door (perceived) open/closed in this tile
#define TRAVELCOST_DOOR_CLOSED_HERE	220
#define TRAVELCOST_DOOR_CLOSED_N		221
#define TRAVELCOST_DOOR_CLOSED_W		222
#define TRAVELCOST_DOOR_OPEN_HERE		223
#define TRAVELCOST_DOOR_OPEN_N			224
#define TRAVELCOST_DOOR_OPEN_NE			225
#define TRAVELCOST_DOOR_OPEN_E			226
#define TRAVELCOST_DOOR_OPEN_SE			227
#define TRAVELCOST_DOOR_OPEN_S			228
#define TRAVELCOST_DOOR_OPEN_SW			229
#define TRAVELCOST_DOOR_OPEN_W			230
#define TRAVELCOST_DOOR_OPEN_NW			231
#define TRAVELCOST_DOOR_OPEN_N_N		232
#define TRAVELCOST_DOOR_OPEN_NW_N		233
#define TRAVELCOST_DOOR_OPEN_NE_N		234
#define TRAVELCOST_DOOR_OPEN_W_W		235
#define TRAVELCOST_DOOR_OPEN_SW_W		236
#define TRAVELCOST_DOOR_OPEN_NW_W		237
#define TRAVELCOST_NOT_STANDING		248
#define TRAVELCOST_OFF_MAP				249
#define TRAVELCOST_CAVEWALL				250
#define TRAVELCOST_HIDDENOBSTACLE 251
#define TRAVELCOST_DOOR						252
#define TRAVELCOST_OBSTACLE				253
#define TRAVELCOST_WALL						254
#define TRAVELCOST_EXITGRID				255

///ddd { window
#define TRAVELCOST_JUMPABLEWINDOW		46
#define TRAVELCOST_JUMPABLEWINDOW_N		47
#define TRAVELCOST_JUMPABLEWINDOW_W		48
///ddd window }

#define TRAVELCOST_TRAINTRACKS		30
#define TRAVELCOST_DIRTROAD				9
#define TRAVELCOST_PAVEDROAD			9
#define TRAVELCOST_FLATFLOOR			10

#define TRAVELCOST_BLOCKED (TRAVELCOST_OFF_MAP)
#define IS_TRAVELCOST_DOOR( x ) (x >= TRAVELCOST_DOOR_CLOSED_HERE && x <= TRAVELCOST_DOOR_OPEN_NW_W)
#define IS_TRAVELCOST_CLOSED_DOOR( x ) (x >= TRAVELCOST_DOOR_CLOSED_HERE && x << TRAVELCOST_DOOR_CLOSED_W)

// ------------------------------------------
// PLOT PATH defines
#define NOT_STEALTH							0
#define	STEALTH									1

#define NO_PLOT									0
#define PLOT										1

#define TEMPORARY								0
#define PERMANENT								1

#define FORWARD									0
#define REVERSE									1

#define NO_COPYROUTE						0
#define COPYROUTE								1
#define COPYREACHABLE			2
#define COPYREACHABLE_AND_APS		3
#define FINDCLIMBPOINTS				4

#define PATH_THROUGH_PEOPLE					0x01
#define PATH_IGNORE_PERSON_AT_DEST	0x02
#define PATH_CLOSE_GOOD_ENOUGH			0x04


#define PATH_CLOSE_RADIUS 5
#define PATH_CLOSE_RADIUS_SQ 25

// ------------------------------------------

#endif
