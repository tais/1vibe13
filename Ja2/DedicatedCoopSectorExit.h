#ifndef JA2_DEDICATED_COOP_SECTOR_EXIT_H
#define JA2_DEDICATED_COOP_SECTOR_EXIT_H

#include "DedicatedCoopExitGrid.h"

#include <Multiplayer/CoopBookServer.h>
#include <Multiplayer/CoopSectorExit.h>

#include <string>

// Stock's Exiting Sector menu on the server (Strategic Exit GUI.cpp and
// JumpIntoAdjacentSector): one merc or the whole squad, with or without the next sector.
// The orders come through the shared book; an accepted OK is taken by the frame loop,
// which lets them go once nothing they do is still under way.

// The two orders of the chapter SectorExit.
CoopSession::CoopBookAnswer AskDedicatedCoopSectorExit(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer LeaveDedicatedCoopSector(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);

// Whether the merc may leave there now, by stock's own OKForSectorExit; what the menu
// shows, or why not. `escorted` names the one they cannot leave.
CoopSession::CoopSectorExitRefusal CaptureDedicatedCoopSectorExit(const CoopSession::CoopSectorExitOrder& wish, bool battle,
	CoopSession::CoopSectorExitFacts& facts, std::wstring& escorted);

// The frame loop says when somebody is on the way out already, and takes the accepted OK.
void SetDedicatedCoopSectorExitBusy(bool busy) noexcept;
// Also while an accepted OK waits for the frame loop: nobody else may leave then.
bool DedicatedCoopSectorExitBusy() noexcept;
bool TakeDedicatedCoopSectorLeave(DedicatedCoopExitGridPlan& plan) noexcept;

// Whoever goes alone gets a squad of their own, which remembers the old one; whoever lies
// unconscious stays in another. The plan then names the squad that goes. False, and
// nothing changed, when there is no free squad for them.
bool SeparateDedicatedCoopTravellers(DedicatedCoopExitGridPlan& plan) noexcept;

// Takes them out of the loaded sector with stock's own functions while it stays loaded:
// over an edge they travel, through an exit grid or underground they are in the next
// sector at once. Only for a plan that keeps the sector or ends a battle for the last ones.
DedicatedCoopExitGridCode ApplyDedicatedCoopSectorLeave(const DedicatedCoopExitGridPlan& plan) noexcept;

// The squad the first of them is in now.
StrategicGroupId DedicatedCoopTravellersGroup(const DedicatedCoopExitGridPlan& plan) noexcept;

#endif
