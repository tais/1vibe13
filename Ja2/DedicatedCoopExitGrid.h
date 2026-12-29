#ifndef JA2_DEDICATED_COOP_EXIT_GRID_H
#define JA2_DEDICATED_COOP_EXIT_GRID_H

#include "Engine/Adapters/JA2/StrategicGroup.h"
#include "Engine/Adapters/JA2/TacticalEntity.h"
#include <array>
#include <cstddef>
#include <cstdint>

struct GROUP;

// A whole on-foot player group leaving a secured, loaded sector through a
// native exit grid (stairs, trapdoor, tunnel): the stock exit-grid insertion and
// strategic group relocation without the walk-off animation or exit dialog.
// Also across a map edge (stock's exit arrows): a crossing of at most five
// minutes into a hostile-free sector enters it as stock's tactical traversal
// does, any other one travels on the map.
inline constexpr std::size_t MaximumDedicatedCoopExitGridMembers = 32;
inline constexpr std::uint8_t NoDedicatedCoopEdge = 0xff;

enum class DedicatedCoopExitGridCode : std::uint8_t
{
	Planned = 1,
	WorldUnavailable,
	GroupUnavailable,
	UnsupportedGroup,
	MemberNotReady,
	NotOnExitGrid,
	AmbiguousExitGrid,
	InvalidDestination,
	HostileDestination,
	Changed,
	// A map edge: a member does not stand near it (stock's band), or the edge
	// cannot be crossed on foot (the edge of the world, a barrier).
	NotAtEdge,
	ImpassableEdge,
	// Out of stock's exit menu: no free squad for whoever leaves alone or stays
	// behind unconscious, or nobody but militia would be left fighting here.
	NoFreeSquad,
	MilitiaFightOn
};

struct DedicatedCoopExitGridPlan
{
	StrategicGroupId group{};
	std::int32_t sourceGrid = -1;       // exit-grid tile a member stands on
	std::int32_t destinationGrid = -1;  // native insertion grid in the new sector
	std::uint8_t x = 0, y = 0, z = 0;   // destination sector
	std::uint8_t originX = 0, originY = 0, originZ = 0; // the loaded sector it leaves
	std::array<TacticalEntityId, MaximumDedicatedCoopExitGridMembers> members{};
	std::size_t memberCount = 0;
	// A scripted traversal (an NPC cutscene such as the Omerta hideout) has no
	// exit-grid tile: each member gets its own native insertion grid instead.
	bool scripted = false;
	std::array<std::int32_t, MaximumDedicatedCoopExitGridMembers> insertionGrids{};
	// A map-edge exit: stock's tactical direction (NORTH, EAST, SOUTH, WEST;
	// NoDedicatedCoopEdge otherwise), the native crossing minutes, and whether
	// the squad travels there on the map instead of entering it at once.
	std::uint8_t edge = NoDedicatedCoopEdge;
	std::uint32_t edgeMinutes = 0;
	bool edgeTravel = false;
	// A retreat over that edge in the middle of a battle: `members` walk off and
	// travel, and the squad's own unconscious mercs stay where they lie.
	bool retreat = false;
	std::array<TacticalEntityId, MaximumDedicatedCoopExitGridMembers> down{};
	std::size_t downCount = 0;
	// The OK of stock's exit menu (DedicatedCoopSectorExit.h), for `leader`: `alone`
	// = the rest of the squad stays; `load` = straight into the next sector. With
	// `keepWorld` others stay and play on, so the loaded sector stays as well.
	bool menu = false, alone = false, load = false, keepWorld = false;
	TacticalEntityId leader{};
};

// One OK of stock's exit menu. `way` is NORTH_, EAST_, SOUTH_ or WEST_STRATEGIC_MOVE,
// or -1 for the exit grid the merc stands on.
struct DedicatedCoopSectorLeave
{
	TacticalEntityId merc{};
	std::int8_t way = -1;
	bool whole = true;
	bool load = true;
	bool battle = false; // with enemies in the sector, on the players' own turn
};

// Who of the players' side is still in the loaded sector once a retreat's
// members have gone.
struct DedicatedCoopRetreatRemainder
{
	std::size_t standing = 0; // conscious mercs of other squads
	std::size_t down = 0;     // unconscious mercs
	std::size_t militia = 0;  // militia still able to fight
	bool nobody() const noexcept { return !standing && !down && !militia; }
	bool lost() const noexcept { return !standing && !militia; }
};

// Whether a merc who does not leave holds the loaded sector, as stock counts them before
// it unloads one (CheckAndHandleUnloadingOfCurrentWorld).
bool DedicatedCoopLoadedSectorHeldWithout(const TacticalEntityId* leaving, std::size_t count);

bool SameDedicatedCoopExitGridPlan(const DedicatedCoopExitGridPlan& a, const DedicatedCoopExitGridPlan& b) noexcept;

// Read-only: the group must be in the loaded sector, every member conscious,
// controllable and on foot, at least one member on an exit grid, and every
// occupied exit grid must lead to the same destination. Enemies there are no
// obstacle: the squad walks into their battle, as in stock.
DedicatedCoopExitGridCode PlanDedicatedCoopExitGridTraversal(StrategicGroupId group,
	DedicatedCoopExitGridPlan& output) noexcept;

// Read-only, for a scripted traversal: the same whole-group readiness as an
// exit grid, to an explicit hostile-free destination with stock per-member
// insertion grids (members past `gridCount` reuse the last grid).
DedicatedCoopExitGridCode PlanDedicatedCoopScriptedTraversal(StrategicGroupId group,
	std::uint8_t x, std::uint8_t y, std::uint8_t z, const std::int32_t* grids, std::size_t gridCount,
	DedicatedCoopExitGridPlan& output) noexcept;

// Read-only, for stock's map-edge exit to the surface sector (x,y) across one
// edge of the loaded one: the same whole-group readiness, every member near
// that edge (stock's SoldierOKForSectorExit for an all-squad move) and a native
// crossing (GetSectorMvtTimeForGroup). Five minutes or less into a hostile-free
// sector enters it at once; otherwise `edgeTravel` sends the squad on the map, as it
// always does a vehicle, which leaves with everybody in it.
DedicatedCoopExitGridCode PlanDedicatedCoopEdgeTraversal(StrategicGroupId group,
	std::uint8_t x, std::uint8_t y, DedicatedCoopExitGridPlan& output) noexcept;

// Read-only, for stock's exit arrows with enemies in the loaded sector: the
// group's conscious mercs, all near that edge, leave on the players' own turn
// (or in real time); its unconscious ones stay. Always by travel, so the arrival
// asks its own decision, also for the five-minute crossing of a town.
DedicatedCoopExitGridCode PlanDedicatedCoopBattleRetreat(StrategicGroupId group,
	std::uint8_t x, std::uint8_t y, DedicatedCoopExitGridPlan& output) noexcept;
DedicatedCoopRetreatRemainder ObserveDedicatedCoopRetreatRemainder(const DedicatedCoopExitGridPlan& plan) noexcept;

// Takes the planned members out of the loaded battle with stock's own
// functions (AllMercsHaveWalkedOffSector's penalties and record, then
// RetreatGroupToPreviousSector with the sector across the edge). The world
// stays loaded: the caller ends the battle or unloads it for those who are
// left. Returns Changed (no mutation) when the squad no longer matches.
DedicatedCoopExitGridCode ApplyDedicatedCoopBattleRetreat(const DedicatedCoopExitGridPlan& plan) noexcept;
// Stock takes the riders of a group that drives off out of the loaded sector
// (RetreatGroupToPreviousSector); what they sit in goes with them. Nothing for one on foot.
void TakeDedicatedCoopVehicleOffTheField(const GROUP& group);

// Read-only, for the menu's OK: the merc, alone or with everybody of their squad who
// can walk, over an edge or through the exit grid under their feet. Whoever lies
// unconscious stays. Decides as stock does whether the sector stays loaded for the
// others, and whether the way is walked at once or takes its time on the map.
DedicatedCoopExitGridCode PlanDedicatedCoopSectorLeave(const DedicatedCoopSectorLeave& wish,
	DedicatedCoopExitGridPlan& output) noexcept;

// Re-plans an accepted traversal of any kind against the current world.
DedicatedCoopExitGridCode ReplanDedicatedCoopTraversal(const DedicatedCoopExitGridPlan& accepted,
	DedicatedCoopExitGridPlan& fresh) noexcept;

// The player group of the conscious merc nearest the in-sector NPC `profile`
// (the squad that followed a scripted NPC), or an invalid id.
StrategicGroupId DedicatedCoopGroupNearestToProfile(std::uint8_t profile) noexcept;

// The in-sector player group with the most conscious controllable members (ties:
// the lowest group id), or an invalid id.
StrategicGroupId DedicatedCoopLargestInSectorGroup() noexcept;

// Applies the stock exit-grid insertion values (INSERTION_CODE_GRIDNO at the
// destination grid, exit-grid re-entry direction), or for a map edge the
// opposite edge's insertion code (SetInsertionDataFromAdjacentMoveDirection),
// and relocates the group. Runs
// only after the origin world was unloaded through the co-op return path, so
// SetGroupSectorValue's native unload check cannot tear down a live world.
// Returns Changed (no mutation) when the group no longer matches the plan, and
// HostileDestination for a script or a map edge into a sector with enemies.
// `resultGroup` names the group holding the first member afterwards (a native
// merge may replace the original group).
DedicatedCoopExitGridCode ApplyDedicatedCoopExitGridRelocation(const DedicatedCoopExitGridPlan& plan,
	StrategicGroupId& resultGroup) noexcept;

#endif
