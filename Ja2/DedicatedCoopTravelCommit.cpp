#include "DedicatedCoopTravel.h"
#include "DedicatedCoopArrival.h"
#include "types.h"
#include "CampaignEventAdapter.h"
#include "Game Clock.h"
#include "Game Events.h"
#include "Strategic Movement.h"
#include "Strategic Path Types.h"
#include "Strategic Pathing.h"
#include "StrategicGroupHost.h"
#include "TacticalEntityHost.h"
#include "TacticalActor.h"
#include "Overhead.h"
#include "PreBattle Interface.h"
#include "Assignments.h"
#include "TacticalActorStateFlags.h"
#include "Vehicles.h"
#include "MemMan.h"

extern BOOLEAN gfProcessingGameEvents;
extern BOOLEAN gfRandomizingPatrolGroup;
extern void RemoveSoldierFromTacticalSector(TacticalActor*, BOOLEAN);
void DelayEnemyGroupsIfPathsCross(GROUP* pPlayerGroup); // Strategic Movement.cpp, not exported

namespace
{
// Native path/waypoint consumers release nodes using MemFree, not delete.
// Storage stays private until every allocation and event insertion succeeds.
struct PreparedDeparture
{
	// One waypoint per sector after the origin: native movement walks toward the
	// next waypoint one adjacent sector at a time and advances at each.
	WAYPOINT* waypoint = nullptr;
	std::array<PathSt*, 256> paths{};
	~PreparedDeparture()
	{
		while (waypoint) { auto* next = waypoint->next; MemFree(waypoint); waypoint = next; }
		for (auto* path : paths)
			while (path) { auto* next = path->pNext; MemFree(path); path = next; }
	}
	// One way for each merc of the squad, or the one of the vehicle they are in.
	bool allocate(const DedicatedCoopTravelPlan& plan, std::size_t ways) noexcept
	{
		WAYPOINT* last = nullptr;
		for (std::size_t j = 1; j < plan.sectorCount; ++j)
		{
			auto* node = static_cast<WAYPOINT*>(MemAlloc(sizeof(WAYPOINT)));
			if (!node) return false;
			*node = {plan.sectors[j].x, plan.sectors[j].y, nullptr};
			if (last) last->next = node; else waypoint = node;
			last = node;
		}
		for (std::size_t i = 0; i < ways; ++i)
		{
			PathSt* previous = nullptr;
			std::uint32_t eta = plan.observedWorldSeconds / 60;
			for (std::size_t j = 0; j < plan.sectorCount; ++j)
			{
				auto* node = static_cast<PathSt*>(MemAlloc(sizeof(PathSt)));
				if (!node) return false;
				*node = {};
				eta += plan.sectors[j].minutesFromPrevious;
				node->uiSectorId = plan.sectors[j].y * MAP_WORLD_X + plan.sectors[j].x;
				node->uiEta = eta;
				node->fSpeed = NORMAL_MVT; node->pPrev = previous;
				if (previous) previous->pNext = node; else paths[i] = node;
				previous = node;
			}
		}
		return true;
	}
};
}

DedicatedCoopTravelStartResult StartDedicatedCoopTravel(StrategicGroupId identity,
	std::uint8_t destinationX, std::uint8_t destinationY) noexcept
{
	using Code = DedicatedCoopTravelStartCode;
	DedicatedCoopTravelPlan plan;
	const auto preflight = PlanDedicatedCoopTravel(identity, destinationX, destinationY, plan);
	if (preflight.code != DedicatedCoopTravelPlanCode::Planned) return {Code::PreflightRejected, preflight};
	// The first leg is committed here; native arrival processing continues each
	// later leg toward the next waypoint, with its usual encounter checks.
	if (plan.sectorCount < 2 || plan.sectorCount > MaximumDedicatedCoopTravelSectors)
		return {Code::AdjacentSectorRequired, preflight};
	if (gfProcessingGameEvents || gfPreBattleInterfaceActive || gfTacticalTraversal || gfRandomizingPatrolGroup)
		return {Code::NativeInteractionRequired, preflight};
	if (DedicatedCoopArrivalDecisionPending()) return {Code::NativeInteractionRequired, preflight};
	GROUP* group = ResolveJa2StrategicGroup(identity);
	if (!group) return {Code::NativeInteractionRequired, preflight};
	const INT32 vehicle = DedicatedCoopRoadVehicleOf(*group);
	const std::size_t ways = vehicle < 0 ? plan.memberCount : 1;
	std::array<TacticalActor*, 256> members{};
	for (std::size_t i = 0; i < plan.memberCount; ++i)
	{
		members[i] = ResolveJa2TacticalEntity(plan.members[i]);
		if (!members[i] || members[i]->roster().inSector()) return {Code::NativeInteractionRequired, preflight};
	}
	const auto minutes = plan.sectors[1].minutesFromPrevious;
	const auto arrival = plan.observedWorldSeconds / 60 + minutes;
	auto& queue = GetJa2CampaignEventQueue();
	if (!queue.validate()) return {Code::EventQueueFailure, preflight};
	if (plan.onTheRoad)
	{
		// The leg under way stays as it is, with its one arrival event.
		unsigned arrivals = 0;
		for (const auto* event = queue.head(); event; event = event->next)
			if (event->parameter == identity.slot && event->callbackId == EVENT_GROUP_ARRIVAL)
				arrivals += event->scheduledSeconds == group->uiArrivalTime * 60u ? 1 : 2;
		if (arrivals != 1) return {Code::EventConflict, preflight};
		PreparedDeparture onward;
		if (!onward.allocate(plan, ways)) return {Code::AllocationFailure, preflight};
		ClearMercPathsAndWaypointsForAllInGroup(group);
		group->pWaypoints = onward.waypoint; onward.waypoint = nullptr;
		group->ubNextWaypointID = 0;
		if (vehicle >= 0) { pVehicleList[vehicle].pMercPath = onward.paths[0]; onward.paths[0] = nullptr; }
		else for (std::size_t i = 0; i < plan.memberCount; ++i)
		{
			members[i]->strategicPath().adopt(onward.paths[i]); onward.paths[i] = nullptr;
		}
		return {Code::Started, preflight, group->uiArrivalTime};
	}
	for (const auto* event = queue.head(); event; event = event->next)
		if (event->parameter == identity.slot &&
			(event->callbackId == EVENT_GROUP_ARRIVAL || event->callbackId == EVENT_GROUP_ABOUT_TO_ARRIVE))
			return {Code::EventConflict, preflight};
	PreparedDeparture prepared;
	if (!prepared.allocate(plan, ways)) return {Code::AllocationFailure, preflight};
	// Match native arrival and optional 30-minute warning scheduling. The batch
	// retains equal-time FIFO ordering and cannot expose half a departure.
	std::array<CampaignEventSnapshot, 2> events{{
		{arrival * 60, identity.slot, 0, ONETIME_EVENT, EVENT_GROUP_ARRIVAL, 0},
		{minutes > 30 ? (arrival - 30) * 60 : 0, identity.slot, 0, ONETIME_EVENT, EVENT_GROUP_ABOUT_TO_ARRIVE, 0}}};
	if (queue.scheduleBatch(events.data(), minutes > 30 ? 2 : 1) != CampaignEventQueueError::None)
		return {Code::EventQueueFailure, preflight};
	// No allocation or failing operation remains. This is the idle, worldless
	// subset of native departure; normal arrival processing owns the rest.
	group->pWaypoints = prepared.waypoint; prepared.waypoint = nullptr;
	group->ubNextWaypointID = 0;
	group->ubNextX = plan.sectors[1].x; group->ubNextY = plan.sectors[1].y;
	group->uiTraverseTime = minutes;
	SetGroupArrivalTime(group, arrival);
	group->fBetweenSectors = TRUE;
	if (vehicle >= 0)
	{
		// A leftover of the last trip goes with the new one (native arrival keeps its last sector).
		pVehicleList[vehicle].pMercPath = ClearStrategicPathList(pVehicleList[vehicle].pMercPath, 0);
		pVehicleList[vehicle].pMercPath = prepared.paths[0]; prepared.paths[0] = nullptr;
		pVehicleList[vehicle].fBetweenSectors = TRUE;
	}
	for (std::size_t i = 0; i < plan.memberCount; ++i)
	{
		// Nobody walks in their sleep; whoever does not drive sleeps on.
		if (members[i]->assignment().isAsleep() &&
			(vehicle < 0 || (members[i]->status().flags() & SOLDIER_DRIVER))) WakeMercForOrders(*members[i]);
		if (vehicle < 0) { members[i]->strategicPath().adopt(prepared.paths[i]); prepared.paths[i] = nullptr; }
		members[i]->deployment().beginStrategicTransit();
		RemoveSoldierFromTacticalSector(members[i], FALSE);
		members[i]->deployment().strategicInsertionCode() = 0;
	}
	// As stock ends a departure: an enemy group coming the other way arrives just
	// after the squad, so the two meet on the road.
	DelayEnemyGroupsIfPathsCross(group);
	gfReEvaluateEveryonesNothingToDo = TRUE;
	return {Code::Started, preflight, arrival};
}
