#include "DedicatedCoopExitGrid.h"
#include "DedicatedCoopSectorExit.h"
#include "DedicatedCoopTravel.h"
#include "StrategicGroupHost.h"
#include "TacticalEntityHost.h"
#include "TacticalActor.h"
#include "TacticalActorStateFlags.h"
#include "Exit Grids.h"
#include "TacticalWorldAdapter.h"
#include "PreBattle Interface.h"
#include "Isometric Utils.h"
#include "strategic.h"
#include "Strategic Movement.h"
#include "Queen Command.h"
#include "strategicmap.h"
#include "Soldier macros.h"
#include "Overhead.h"
#include "Assignments.h"
#include "screenids.h"
#include "sgp.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "SoldierRepository.h"
#include "Squads.h"
#include "Quests.h"
#include "Strategic Pathing.h"
#include "Strategic Town Loyalty.h"
#include "Vehicles.h"

extern UINT32 UndergroundTacticalTraversalTime(INT8 bExitDirection); // strategicmap.cpp

bool SameDedicatedCoopExitGridPlan(const DedicatedCoopExitGridPlan& a, const DedicatedCoopExitGridPlan& b) noexcept
{
	if (a.group != b.group || a.sourceGrid != b.sourceGrid || a.destinationGrid != b.destinationGrid ||
		a.x != b.x || a.y != b.y || a.z != b.z || a.originX != b.originX || a.originY != b.originY ||
		a.originZ != b.originZ || a.memberCount != b.memberCount || a.scripted != b.scripted ||
		a.edge != b.edge || a.edgeMinutes != b.edgeMinutes || a.edgeTravel != b.edgeTravel ||
		a.retreat != b.retreat || a.downCount != b.downCount || a.menu != b.menu || a.alone != b.alone ||
		a.load != b.load || a.keepWorld != b.keepWorld || a.leader != b.leader) return false;
	for (std::size_t i = 0; i < a.memberCount; ++i)
		if (a.members[i] != b.members[i] || a.insertionGrids[i] != b.insertionGrids[i]) return false;
	for (std::size_t i = 0; i < a.downCount; ++i)
		if (a.down[i] != b.down[i]) return false;
	return true;
}

namespace
{
// Enemies in the sector, and nobody else's turn or interrupt.
bool PlayersMayRetreatNow() noexcept
{
	// Hostile townspeople nobody has met yet do not set the flag, but they keep the
	// sector from being won, so walking out is the only way to leave it.
	if (!gTacticalStatus.fEnemyInSector && !IsJa2TacticalCombatActive() && NumEnemyInSector() == 0) return false;
	return !IsJa2TacticalTurnBasedCombat() ||
		(GetJa2TacticalCurrentTeam() == gbPlayerNum && CaptureJa2TacticalInterruptState().pending == 0);
}

// Whole-group readiness shared by exit-grid and scripted traversals: the group
// is in the loaded sector and every member is conscious, controllable, on foot
// and in it. Fills origin and members only. A retreat (plan.retreat) is the
// one that leaves a battle, on the players' own turn. It and a scene's own way
// (plan.scripted) go without the unconscious, as stock's do. With `vehicles` it may
// also be a road vehicle with somebody awake in it: everybody aboard leaves with it.
DedicatedCoopExitGridCode CaptureTraversalGroup(StrategicGroupId identity, DedicatedCoopExitGridPlan& plan, bool vehicles = false)
{
	using Code = DedicatedCoopExitGridCode;
	if (!IsJa2TacticalWorldLoaded() || GetCurrentScreen() != GAME_SCREEN || gfTacticalTraversal ||
		(plan.retreat ? !PlayersMayRetreatNow() : IsJa2TacticalCombatActive()) || gWorldSectorX < 1 || gWorldSectorX > 16 ||
		gWorldSectorY < 1 || gWorldSectorY > 16 || gbWorldSectorZ < 0 || gbWorldSectorZ > 3)
		return Code::WorldUnavailable;
	GROUP* const group = identity.valid() ? ResolveJa2StrategicGroup(identity) : nullptr;
	if (!group || group->usGroupTeam != OUR_TEAM) return Code::GroupUnavailable;
	const bool vehicle = vehicles && DedicatedCoopRoadVehicleOf(*group) >= 0;
	if ((!vehicle && (group->fVehicle || group->ubTransportationMask != FOOT)) || group->fBetweenSectors || group->pWaypoints)
		return Code::UnsupportedGroup;
	bool awake = !vehicle;
	if (group->ubSectorX != gWorldSectorX || group->ubSectorY != gWorldSectorY ||
		group->ubSectorZ != static_cast<UINT8>(gbWorldSectorZ)) return Code::GroupUnavailable;
	plan.group = identity;
	plan.originX = group->ubSectorX; plan.originY = group->ubSectorY; plan.originZ = group->ubSectorZ;
	for (PLAYERGROUP* entry = group->pPlayerList; entry; entry = entry->next)
	{
		TacticalActor* const member = ResolvePlayerGroupMember(entry);
		if (!member) return Code::GroupUnavailable;
		if (vehicle)
		{
			if (member->status().flags() & SOLDIER_VEHICLE) continue; // the vehicle itself
			if (plan.memberCount == plan.members.size()) return Code::UnsupportedGroup;
			if (!member->roster().active() || !member->roster().inSector() || !member->vitals().health() ||
				member->assignment().current() != VEHICLE || member->deployment().groupId() != group->ubGroupID) return Code::MemberNotReady;
			awake = awake || (OK_CONTROLLABLE_MERC(member) && member->vitals().health() >= OKLIFE);
			plan.members[plan.memberCount++] = GetJa2TacticalEntityId(*member);
			continue;
		}
		if (plan.memberCount == plan.members.size() || plan.downCount == plan.down.size()) return Code::UnsupportedGroup;
		if (plan.alone && GetJa2TacticalEntityId(*member) != plan.leader) continue;
		if ((plan.retreat || plan.scripted || (plan.menu && !plan.alone)) && member->roster().active() && member->roster().inSector() && member->vitals().health() < OKLIFE)
		{
			plan.down[plan.downCount++] = GetJa2TacticalEntityId(*member);
			continue;
		}
		if (!OK_CONTROLLABLE_MERC(member) || !member->roster().inSector() ||
			member->vitals().health() < OKLIFE || member->assignment().current() == VEHICLE ||
			(member->status().flags() & (SOLDIER_VEHICLE | SOLDIER_DRIVER | SOLDIER_PASSENGER)) != 0 ||
			member->deployment().groupId() != group->ubGroupID)
			return Code::MemberNotReady;
		plan.members[plan.memberCount++] = GetJa2TacticalEntityId(*member);
	}
	if (plan.memberCount && !awake) return Code::MemberNotReady;
	return plan.memberCount ? Code::Planned : Code::GroupUnavailable;
}

// The one edge between the plan's loaded sector and (x,y), crossed by every
// member near it, peacefully or out of a battle (plan.retreat).
DedicatedCoopExitGridCode PlanEdge(StrategicGroupId identity, std::uint8_t x, std::uint8_t y, DedicatedCoopExitGridPlan& plan)
{
	using Code = DedicatedCoopExitGridCode;
	const Code captured = CaptureTraversalGroup(identity, plan, true);
	if (captured != Code::Planned) return captured;
	if (plan.retreat && plan.originZ != 0 && !plan.menu) return Code::UnsupportedGroup;
	// The one edge between the loaded sector and (x,y), as stock's
	// InitSectorExitMenu direction and its strategic move.
	UINT8 edge = NoDedicatedCoopEdge, move = 0;
	if (x == plan.originX && y + 1 == plan.originY) { edge = NORTH; move = NORTH_STRATEGIC_MOVE; }
	else if (x == plan.originX + 1 && y == plan.originY) { edge = EAST; move = EAST_STRATEGIC_MOVE; }
	else if (x == plan.originX && y == plan.originY + 1) { edge = SOUTH; move = SOUTH_STRATEGIC_MOVE; }
	else if (x + 1 == plan.originX && y == plan.originY) { edge = WEST; move = WEST_STRATEGIC_MOVE; }
	if (edge == NoDedicatedCoopEdge || x < 1 || x > 16 || y < 1 || y > 16) return Code::InvalidDestination;
	GROUP* const group = ResolveJa2StrategicGroup(identity);
	if (!group) return Code::GroupUnavailable;
	// Stock's OKForSectorExit: the edge of the world or a barrier cannot be
	// crossed (gfInvalidTraversal). Underground every sector lies right beside the
	// next, wherever the map has an entry point on that side.
	const bool underground = plan.originZ != 0;
	const INT32 minutes = underground
		? (UndergroundTacticalTraversalTime(static_cast<INT8>(move)) == 0 ? 0 : -1)
		: GetSectorMvtTimeForGroupWithoutUiCache(static_cast<UINT8>(SECTOR(plan.originX, plan.originY)), move, group);
	if (minutes < 0 || (minutes == 0 && !underground)) return Code::ImpassableEdge;
	// An all-squad move: every member near that edge, as stock's
	// SoldierOKForSectorExit checks each.
	for (std::size_t i = 0; i < plan.memberCount; ++i)
	{
		TacticalActor* const member = ResolveJa2TacticalEntity(plan.members[i]);
		if (!member) return Code::GroupUnavailable;
		if (!SoldierOKForSectorExit(member, static_cast<INT8>(move), 0)) return Code::NotAtEdge;
	}
	plan.edge = edge;
	plan.edgeMinutes = static_cast<std::uint32_t>(minutes);
	plan.x = x; plan.y = y; plan.z = plan.originZ;
	// Stock loads the adjacent sector at once only for a crossing of five
	// minutes or less (AllMercsHaveWalkedOffSector); co-op enters peaceful
	// sectors only, so a hostile one is reached by travel and its arrival. Nobody
	// travels underground: there the squad walks on into whatever waits, as it
	// does down a flight of stairs.
	plan.edgeTravel = !underground && (plan.retreat || minutes > 5 || NumHostilesInSector(x, y, 0) != 0);
	// A vehicle takes the road over the map, also to the sector next door.
	if (group->fVehicle) plan.edgeTravel = true;
	return Code::Planned;
}

bool SectorStaysHeld(const DedicatedCoopExitGridPlan& plan)
{
	return DedicatedCoopLoadedSectorHeldWithout(plan.members.data(), plan.memberCount);
}
}

bool DedicatedCoopLoadedSectorHeldWithout(const TacticalEntityId* leaving, std::size_t count)
{
	auto& soldiers = GetJa2SoldierRepository();
	for (SoldierID id = gTacticalStatus.Team[OUR_TEAM].bFirstID; id <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++id)
	{
		const TacticalActor* const merc = soldiers.resolve(id);
		if (!merc || !merc->roster().active() || !merc->vitals().health() || merc->deployment().isBetweenSectors() ||
			!merc->roster().inSector() || (merc->status().flags() & SOLDIER_VEHICLE) || AM_A_ROBOT(merc) || AM_AN_EPC(merc) ||
			merc->assignment().current() == ASSIGNMENT_POW || merc->deployment().sectorX() != gWorldSectorX ||
			merc->deployment().sectorY() != gWorldSectorY || merc->deployment().sectorZ() != gbWorldSectorZ) continue;
		if (std::find(leaving, leaving + count, GetJa2TacticalEntityId(*merc)) == leaving + count) return true;
	}
	return false;
}

DedicatedCoopExitGridCode PlanDedicatedCoopSectorLeave(const DedicatedCoopSectorLeave& wish,
	DedicatedCoopExitGridPlan& output) noexcept
{
	using Code = DedicatedCoopExitGridCode;
	try
	{
		const TacticalActor* const merc = ResolveJa2TacticalEntity(wish.merc);
		if (!merc || !merc->roster().active() || !merc->roster().inSector()) return Code::GroupUnavailable;
		const StrategicGroupId identity = GetJa2StrategicGroupId(merc->deployment().groupId());
		const GROUP* const group = identity.valid() ? ResolveJa2StrategicGroup(identity) : nullptr;
		if (!group) return Code::GroupUnavailable;
		DedicatedCoopExitGridPlan plan;
		plan.menu = true; plan.leader = wish.merc; plan.load = wish.load; plan.retreat = wish.battle;
		// Whoever is their whole squad leaves with all of it.
		plan.alone = !wish.whole && group->ubGroupSize > 1;
		if (wish.way >= 0)
		{
			const int x = gWorldSectorX + (wish.way == EAST_STRATEGIC_MOVE) - (wish.way == WEST_STRATEGIC_MOVE);
			const int y = gWorldSectorY + (wish.way == SOUTH_STRATEGIC_MOVE) - (wish.way == NORTH_STRATEGIC_MOVE);
			if (x < 1 || x > 16 || y < 1 || y > 16) return Code::ImpassableEdge;
			const Code planned = PlanEdge(identity, static_cast<std::uint8_t>(x), static_cast<std::uint8_t>(y), plan);
			if (planned != Code::Planned) return planned;
		}
		else
		{
			const Code captured = CaptureTraversalGroup(identity, plan);
			if (captured != Code::Planned) return captured;
			EXITGRID exit;
			const INT32 grid = merc->position().gridNo();
			if (TileIsOutOfBounds(grid) || !GetExitGrid(static_cast<UINT32>(grid), &exit)) return Code::NotOnExitGrid;
			// The others of the squad within stock's reach of it.
			for (std::size_t i = 0; i < plan.memberCount; ++i)
			{
				TacticalActor* const member = ResolveJa2TacticalEntity(plan.members[i]);
				if (!member || (plan.members[i] != plan.leader && !SoldierOKForSectorExit(member, -1, grid))) return Code::NotAtEdge;
			}
			plan.sourceGrid = grid; plan.destinationGrid = exit.usGridNo;
			plan.x = exit.ubGotoSectorX; plan.y = exit.ubGotoSectorY; plan.z = exit.ubGotoSectorZ;
			if (plan.x < 1 || plan.x > 16 || plan.y < 1 || plan.y > 16 || plan.z > 3 || TileIsOutOfBounds(plan.destinationGrid) ||
				(plan.x == plan.originX && plan.y == plan.originY && plan.z == plan.originZ)) return Code::InvalidDestination;
		}
		// The unconscious lie on in a squad of their own each; so does whoever goes alone.
		std::size_t empty = 0;
		for (INT8 squad = 0; squad < NUMBER_OF_SQUADS; ++squad) empty += SquadIsEmpty(squad) ? 1u : 0u;
		if (empty < plan.downCount + (plan.alone ? 1u : 0u)) return Code::NoFreeSquad;
		// Over an edge of the surface the way is walked at once only into a sector without
		// enemies right beside this one, and only when nobody needs this one any more.
		const bool overland = plan.edge != NoDedicatedCoopEdge && plan.originZ == 0;
		// A vehicle always takes the road over the map.
		const bool longWay = overland && (plan.edgeMinutes > 5 || group->fVehicle || NumHostilesInSector(plan.x, plan.y, 0) != 0);
		const bool held = SectorStaysHeld(plan);
		if (plan.retreat)
		{
			// A battle goes on for whoever stays, and for militia: no other sector is loaded.
			plan.keepWorld = !ObserveDedicatedCoopRetreatRemainder(plan).nobody();
			plan.edgeTravel = overland && (longWay || !plan.load || plan.keepWorld);
			// Without a merc to hold it, stock would end this sector's battle by autoresolve.
			if (!overland && plan.keepWorld && !held) return Code::MilitiaFightOn;
		}
		else
		{
			plan.keepWorld = held && (longWay || !plan.load);
			plan.edgeTravel = overland && (longWay || plan.keepWorld);
		}
		output = plan;
		return Code::Planned;
	}
	catch (...)
	{
		return Code::WorldUnavailable;
	}
}

DedicatedCoopExitGridCode PlanDedicatedCoopScriptedTraversal(StrategicGroupId identity,
	std::uint8_t x, std::uint8_t y, std::uint8_t z, const std::int32_t* grids, std::size_t gridCount,
	DedicatedCoopExitGridPlan& output) noexcept
{
	using Code = DedicatedCoopExitGridCode;
	try
	{
		DedicatedCoopExitGridPlan plan;
		plan.scripted = true;
		const Code captured = CaptureTraversalGroup(identity, plan);
		if (captured != Code::Planned) return captured;
		if (!grids || !gridCount || x < 1 || x > 16 || y < 1 || y > 16 || z > 3 ||
			(x == plan.originX && y == plan.originY && z == plan.originZ))
			return Code::InvalidDestination;
		for (std::size_t i = 0; i < plan.memberCount; ++i)
		{
			plan.insertionGrids[i] = grids[i < gridCount ? i : gridCount - 1];
			if (TileIsOutOfBounds(plan.insertionGrids[i])) return Code::InvalidDestination;
		}
		if (NumHostilesInSector(x, y, z) != 0) return Code::HostileDestination;
		plan.destinationGrid = plan.insertionGrids[0];
		plan.x = x; plan.y = y; plan.z = z;
		output = plan;
		return Code::Planned;
	}
	catch (...)
	{
		return Code::WorldUnavailable;
	}
}

DedicatedCoopExitGridCode PlanDedicatedCoopEdgeTraversal(StrategicGroupId identity,
	std::uint8_t x, std::uint8_t y, DedicatedCoopExitGridPlan& output) noexcept
{
	using Code = DedicatedCoopExitGridCode;
	try
	{
		DedicatedCoopExitGridPlan plan;
		const Code planned = PlanEdge(identity, x, y, plan);
		if (planned == Code::Planned) output = plan;
		return planned;
	}
	catch (...)
	{
		return Code::WorldUnavailable;
	}
}

DedicatedCoopExitGridCode PlanDedicatedCoopBattleRetreat(StrategicGroupId identity,
	std::uint8_t x, std::uint8_t y, DedicatedCoopExitGridPlan& output) noexcept
{
	using Code = DedicatedCoopExitGridCode;
	try
	{
		DedicatedCoopExitGridPlan plan;
		plan.retreat = true;
		const Code planned = PlanEdge(identity, x, y, plan);
		if (planned == Code::Planned) output = plan;
		return planned;
	}
	catch (...)
	{
		return Code::WorldUnavailable;
	}
}

DedicatedCoopRetreatRemainder ObserveDedicatedCoopRetreatRemainder(const DedicatedCoopExitGridPlan& plan) noexcept
{
	DedicatedCoopRetreatRemainder left;
	auto& soldiers = GetJa2SoldierRepository();
	for (SoldierID id = gTacticalStatus.Team[OUR_TEAM].bFirstID; id <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++id)
	{
		const TacticalActor* const merc = soldiers.resolve(id);
		// Prisoners in their cells hold nothing, as CheckForLosingEndOfBattle sees it.
		if (!merc || !merc->roster().active() || !merc->roster().inSector() || !merc->vitals().health() ||
			(merc->status().flags() & SOLDIER_VEHICLE) || merc->assignment().current() == ASSIGNMENT_POW) continue;
		const TacticalEntityId entity = GetJa2TacticalEntityId(*merc);
		bool leaves = false;
		for (std::size_t i = 0; i < plan.memberCount; ++i) leaves = leaves || plan.members[i] == entity;
		if (leaves) continue;
		++(merc->vitals().health() < OKLIFE ? left.down : left.standing);
	}
	// As CheckForLosingEndOfBattle counts them.
	for (SoldierID id = gTacticalStatus.Team[MILITIA_TEAM].bFirstID; id <= gTacticalStatus.Team[MILITIA_TEAM].bLastID; ++id)
	{
		const TacticalActor* const militia = soldiers.resolve(id);
		if (militia && militia->roster().active() && militia->roster().inSector() &&
			militia->roster().side() == gbPlayerNum && militia->vitals().health() >= OKLIFE) ++left.militia;
	}
	return left;
}

void TakeDedicatedCoopVehicleOffTheField(const GROUP& group)
{
	if (!group.fVehicle) return;
	TacticalActor* const vehicle = GetSoldierStructureForVehicle(GivenMvtGroupIdFindVehicleId(group.ubGroupID));
	if (!vehicle) return;
	vehicle->deployment().beginStrategicTransit();
	if (vehicle->roster().inSector()) RemoveSoldierFromTacticalSector(vehicle, TRUE);
}

DedicatedCoopExitGridCode ApplyDedicatedCoopBattleRetreat(const DedicatedCoopExitGridPlan& plan) noexcept
{
	using Code = DedicatedCoopExitGridCode;
	try
	{
		DedicatedCoopExitGridPlan fresh;
		if (plan.menu) return ApplyDedicatedCoopSectorLeave(plan);
		if (!plan.retreat) return Code::Changed;
		const Code planned = PlanDedicatedCoopBattleRetreat(plan.group, plan.x, plan.y, fresh);
		if (planned != Code::Planned) return planned;
		if (!SameDedicatedCoopExitGridPlan(fresh, plan)) return Code::Changed;
		// Stock's walk-off takes the ones who cannot go out of the squad first
		// (JumpIntoAdjacentSector): each lies on in a squad of their own.
		for (std::size_t i = 0; i < plan.downCount; ++i)
			if (TacticalActor* const merc = ResolveJa2TacticalEntity(plan.down[i])) (void)AddCharacterToUniqueSquad(merc);
		GROUP* const group = ResolveJa2StrategicGroup(plan.group);
		if (!group) return Code::GroupUnavailable;
		// AllMercsHaveWalkedOffSector: the last of the players' mercs to leave
		// enemies behind pays for it; so do the militia they abandon.
		if (NumEnemiesInAnySector(gWorldSectorX, gWorldSectorY, gbWorldSectorZ))
		{
			// A vehicle's group counts the vehicle too, so the ones who leave are counted.
			if (plan.memberCount >= PlayerMercsInSector(plan.originX, plan.originY, plan.originZ))
			{
				HandleLoyaltyImplicationsOfMercRetreat(RETREAT_TACTICAL_TRAVERSAL, gWorldSectorX, gWorldSectorY, gbWorldSectorZ);
				HandlePOWQuestState(Q_END, QUEST_INTERROGATION, gWorldSectorX, gWorldSectorY, gbWorldSectorZ);
			}
			for (std::size_t i = 0; i < plan.memberCount; ++i)
			{
				const TacticalActor* const merc = ResolveJa2TacticalEntity(plan.members[i]);
				if (merc && merc->identity().profile() != NO_PROFILE)
					++gMercProfiles[merc->identity().profile()].records.usBattlesRetreated;
			}
		}
		// Stock's retreat of a squad on foot (JumpIntoEscapedSector sets the way
		// out like this too): the arrival event, everybody between sectors and
		// off the tactical map.
		ClearMercPathsAndWaypointsForAllInGroup(group);
		group->ubPrevX = plan.x;
		group->ubPrevY = plan.y;
		RetreatGroupToPreviousSector(group);
		TakeDedicatedCoopVehicleOffTheField(*group);
		return Code::Planned;
	}
	catch (...)
	{
		return Code::WorldUnavailable;
	}
}

DedicatedCoopExitGridCode ReplanDedicatedCoopTraversal(const DedicatedCoopExitGridPlan& accepted,
	DedicatedCoopExitGridPlan& fresh) noexcept
{
	if (accepted.menu)
	{
		DedicatedCoopSectorLeave wish;
		wish.merc = accepted.leader; wish.whole = !accepted.alone; wish.load = accepted.load; wish.battle = accepted.retreat;
		wish.way = static_cast<std::int8_t>(accepted.edge == NORTH ? NORTH_STRATEGIC_MOVE : accepted.edge == EAST ? EAST_STRATEGIC_MOVE :
			accepted.edge == SOUTH ? SOUTH_STRATEGIC_MOVE : accepted.edge == WEST ? WEST_STRATEGIC_MOVE : -1);
		return PlanDedicatedCoopSectorLeave(wish, fresh);
	}
	if (accepted.retreat) return PlanDedicatedCoopBattleRetreat(accepted.group, accepted.x, accepted.y, fresh);
	if (accepted.edge != NoDedicatedCoopEdge)
		return PlanDedicatedCoopEdgeTraversal(accepted.group, accepted.x, accepted.y, fresh);
	if (!accepted.scripted) return PlanDedicatedCoopExitGridTraversal(accepted.group, fresh);
	return PlanDedicatedCoopScriptedTraversal(accepted.group, accepted.x, accepted.y, accepted.z,
		accepted.insertionGrids.data(), accepted.memberCount, fresh);
}

StrategicGroupId DedicatedCoopLargestInSectorGroup() noexcept
{
	try
	{
		std::array<std::pair<UINT8, unsigned>, 32> counts{};
		std::size_t used = 0;
		for (SoldierID id = gTacticalStatus.Team[OUR_TEAM].bFirstID; id <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++id)
		{
			const TacticalActor* const merc = GetJa2SoldierRepository().resolve(id);
			if (!merc || !OK_CONTROLLABLE_MERC(merc) || !merc->roster().inSector() ||
				merc->vitals().health() < OKLIFE || !merc->deployment().groupId()) continue;
			const UINT8 group = merc->deployment().groupId();
			std::size_t at = 0;
			while (at < used && counts[at].first != group) ++at;
			if (at == used)
			{
				if (used == counts.size()) continue;
				counts[used++] = {group, 0};
			}
			++counts[at].second;
		}
		const std::pair<UINT8, unsigned>* best = nullptr;
		for (std::size_t i = 0; i < used; ++i)
			if (!best || counts[i].second > best->second ||
				(counts[i].second == best->second && counts[i].first < best->first)) best = &counts[i];
		return best ? GetJa2StrategicGroupId(best->first) : StrategicGroupId{};
	}
	catch (...)
	{
		return {};
	}
}

StrategicGroupId DedicatedCoopGroupNearestToProfile(std::uint8_t profile) noexcept
{
	try
	{
		const TacticalActor* const npc = FindSoldierByProfileID(profile, FALSE);
		if (!npc || !npc->roster().active() || !npc->roster().inSector()) return {};
		const TacticalActor* best = nullptr;
		INT16 bestDistance = 0;
		for (SoldierID id = gTacticalStatus.Team[OUR_TEAM].bFirstID; id <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++id)
		{
			const TacticalActor* const merc = GetJa2SoldierRepository().resolve(id);
			if (!merc || !OK_CONTROLLABLE_MERC(merc) || !merc->roster().inSector() ||
				merc->vitals().health() < OKLIFE || merc->position().level() != npc->position().level()) continue;
			const INT16 distance = PythSpacesAway(merc->position().gridNo(), npc->position().gridNo());
			if (best && distance >= bestDistance) continue;
			best = merc; bestDistance = distance;
		}
		return best ? GetJa2StrategicGroupId(best->deployment().groupId()) : StrategicGroupId{};
	}
	catch (...)
	{
		return {};
	}
}

DedicatedCoopExitGridCode PlanDedicatedCoopExitGridTraversal(StrategicGroupId identity,
	DedicatedCoopExitGridPlan& output) noexcept
{
	using Code = DedicatedCoopExitGridCode;
	try
	{
		DedicatedCoopExitGridPlan plan;
		const Code captured = CaptureTraversalGroup(identity, plan);
		if (captured != Code::Planned) return captured;
		bool haveExit = false;
		for (std::size_t i = 0; i < plan.memberCount; ++i)
		{
			const TacticalActor* const member = ResolveJa2TacticalEntity(plan.members[i]);
			if (!member) return Code::GroupUnavailable;
			EXITGRID exit;
			const INT32 grid = member->position().gridNo();
			if (TileIsOutOfBounds(grid) || !GetExitGrid(static_cast<UINT32>(grid), &exit)) continue;
			if (haveExit && (exit.ubGotoSectorX != plan.x || exit.ubGotoSectorY != plan.y ||
				exit.ubGotoSectorZ != plan.z || exit.usGridNo != plan.destinationGrid))
				return Code::AmbiguousExitGrid;
			if (!haveExit)
			{
				haveExit = true;
				plan.sourceGrid = grid;
				plan.destinationGrid = exit.usGridNo;
				plan.x = exit.ubGotoSectorX; plan.y = exit.ubGotoSectorY; plan.z = exit.ubGotoSectorZ;
			}
		}
		if (!haveExit) return Code::NotOnExitGrid;
		if (plan.x < 1 || plan.x > 16 || plan.y < 1 || plan.y > 16 || plan.z > 3 ||
			TileIsOutOfBounds(plan.destinationGrid) ||
			(plan.x == gWorldSectorX && plan.y == gWorldSectorY && plan.z == static_cast<UINT8>(gbWorldSectorZ)))
			return Code::InvalidDestination;
		// Enemies down there are no obstacle, as in stock: the squad walks into them.
		output = plan;
		return Code::Planned;
	}
	catch (...)
	{
		return Code::WorldUnavailable;
	}
}

DedicatedCoopExitGridCode ApplyDedicatedCoopExitGridRelocation(const DedicatedCoopExitGridPlan& plan,
	StrategicGroupId& resultGroup) noexcept
{
	using Code = DedicatedCoopExitGridCode;
	try
	{
		if (IsJa2TacticalWorldLoaded() || gfTacticalTraversal) return Code::WorldUnavailable;
		GROUP* const group = plan.group.valid() ? ResolveJa2StrategicGroup(plan.group) : nullptr;
		if (!group || group->usGroupTeam != OUR_TEAM || group->fVehicle || group->ubTransportationMask != FOOT ||
			group->fBetweenSectors || group->pWaypoints || group->ubSectorX != plan.originX ||
			group->ubSectorY != plan.originY || group->ubSectorZ != plan.originZ || !plan.memberCount)
			return Code::Changed;
		std::size_t members = 0;
		for (PLAYERGROUP* entry = group->pPlayerList; entry; entry = entry->next) ++members;
		if (members != plan.memberCount + plan.downCount) return Code::Changed;
		for (std::size_t i = 0; i < plan.memberCount; ++i)
		{
			TacticalActor* const member = ResolveJa2TacticalEntity(plan.members[i]);
			if (!member || member->deployment().groupId() != group->ubGroupID ||
				member->deployment().sectorX() != plan.originX || member->deployment().sectorY() != plan.originY ||
				member->deployment().sectorZ() != plan.originZ || member->vitals().health() < OKLIFE)
				return Code::Changed;
		}
		if ((plan.scripted || (plan.edge != NoDedicatedCoopEdge && plan.z == 0)) &&
			NumHostilesInSector(plan.x, plan.y, plan.z) != 0)
			return Code::HostileDestination;
		// Whoever cannot walk lies on where they are, each in a squad of their own.
		for (std::size_t i = 0; i < plan.downCount; ++i)
			if (TacticalActor* const merc = ResolveJa2TacticalEntity(plan.down[i])) (void)AddCharacterToUniqueSquad(merc);
		// The stock exit-grid insertion (SetInsertionDataFromAdjacentMoveDirection
		// case 255), using the destination grid captured while the map was loaded.
		for (std::size_t i = 0; i < plan.memberCount; ++i)
		{
			TacticalActor* const member = ResolveJa2TacticalEntity(plan.members[i]);
			if (plan.edge != NoDedicatedCoopEdge)
			{
				// Across a map edge: stock's own setter, the opposite edge's code.
				(void)SetInsertionDataFromAdjacentMoveDirection(member, plan.edge, 0);
				member->deployment().useExitGridForReentryDirection() = FALSE;
				continue;
			}
			member->deployment().strategicInsertionCode() = INSERTION_CODE_GRIDNO;
			// A scripted traversal uses its stock per-member grids and no
			// exit-grid facing (the hideout cutscene sets neither).
			member->deployment().strategicInsertionData() = plan.scripted ? plan.insertionGrids[i] : plan.destinationGrid;
			member->deployment().useExitGridForReentryDirection() = plan.scripted ? FALSE : TRUE;
		}
		SetGroupSectorValue(plan.x, plan.y, plan.z, group->ubGroupID);
		(void)AttemptToMergeSeparatedGroups(group, FALSE);
		TacticalActor* const first = ResolveJa2TacticalEntity(plan.members[0]);
		resultGroup = first ? GetJa2StrategicGroupId(first->deployment().groupId()) : StrategicGroupId{};
		return resultGroup.valid() ? Code::Planned : Code::GroupUnavailable;
	}
	catch (...)
	{
		return Code::GroupUnavailable;
	}
}
