#ifndef _DOORS_H
#define _DOORS_H

#include <cstdint>

struct TAG_STRUCTURE;
typedef TAG_STRUCTURE STRUCTURE;

#define HANDLE_DOOR_OPEN				1
#define HANDLE_DOOR_EXAMINE			2
#define HANDLE_DOOR_LOCKPICK		3
#define HANDLE_DOOR_FORCE				4
#define HANDLE_DOOR_LOCK				5
#define HANDLE_DOOR_UNLOCK			6
#define HANDLE_DOOR_EXPLODE			7
#define HANDLE_DOOR_UNTRAP			8
#define HANDLE_DOOR_CROWBAR			9

extern BOOLEAN gfSetPerceivedDoorState;


BOOLEAN HandleOpenableStruct( TacticalActor *pSoldier, INT32 sGridNo, STRUCTURE *pStructure );

void InteractWithOpenableStruct( TacticalActor *pSoldier, STRUCTURE *pStructure, UINT8 ubDirection, BOOLEAN fDoor );

void InteractWithClosedDoor( TacticalActor *pSoldier, UINT8 ubHandleCode );
// Dedicated co-op door menu choice (no menu): Started plays the stock action,
// TrapNoticed is the stock trap notice that pre-empts the menu, Refused leaves
// everything untouched (unlocked/open/busy door, or the button unavailable).
enum class DedicatedCoopDoorActionStart : unsigned char { Started, TrapNoticed, Refused };
DedicatedCoopDoorActionStart BeginDedicatedCoopDoorAction( TacticalActor& soldier, STRUCTURE& structure,
	UINT8 ubDirection, UINT8 ubHandleCode );

void SetDoorString( INT32 sGridNo );

void HandleDoorChangeFromGridNo( TacticalActor *pSoldier, INT32 sGridNo, BOOLEAN fNoAnimations );

enum class ImmediateDoorOpenCloseResult
{
	Rejected,
	Applied,
	IntegrityFailure
};

// Synchronous no-animation door mutation used only after the authoritative
// command has validated actor policy, identity, adjacency, visibility, and
// point costs. Presentation audio and animation are suppressed; the caller
// emits gameplay noise only after this mutation and AP/BP deduction succeed.
// On success resultingBase names the newly installed partner.
ImmediateDoorOpenCloseResult TryHandleDoorOpenCloseImmediately(
	TacticalActor& actor,
	INT32 baseGrid,
	std::uint16_t expectedStructureId,
	bool desiredOpen,
	STRUCTURE*& resultingBase) noexcept;

// Stock's rule for the player's mouse on a container: no roof over it and no
// hidden tile still to be found. Where the mercs look doesn't matter. A switch
// hangs on the far side of a wall, so there the roof over the tile in front of it counts.
bool IsContainerVisibleToPlayerTeam(const STRUCTURE& container) noexcept;

// The same for a crate, locker or cupboard (IsWorkingContainer), whose change
// stock makes at once anyway: its sound, what lies in it, the map file and the
// movement costs. So it is for a switch or lever (IsWorkingSwitch), which then
// sets off all that listens to it. The caller has checked the merc and the points.
ImmediateDoorOpenCloseResult TryHandleContainerOpenCloseImmediately(
	TacticalActor& actor,
	INT32 baseGrid,
	std::uint16_t expectedStructureId,
	bool desiredOpen,
	STRUCTURE*& resultingBase) noexcept;



#endif
