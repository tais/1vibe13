#include "DedicatedCoopTravel.h"
#include "DedicatedCoopCampaignGroups.h"
#include "DedicatedCoopMissionBootstrap.h"
#include "StrategicGroupHost.h"
#include "TacticalEntityHost.h"
#include "TacticalActor.h"
#include "TacticalActorStateFlags.h"
#include "Strategic Movement.h"
#include "StrategicPathQuery.h"
#include "Strategic Pathing.h"
#include "Map Screen Interface.h"
#include "Campaign Types.h"
#include "Assignments.h"
#include "Game Clock.h"
#include "Overhead.h"
#include "Vehicles.h"
#include "Map Screen Helicopter.h"
#include <algorithm>

INT32 DedicatedCoopRoadVehicleOf(const GROUP& group) noexcept
{
	const INT32 vehicle = group.fVehicle ? GivenMvtGroupIdFindVehicleId(group.ubGroupID) : -1;
	return VehicleIdIsValid(vehicle) && vehicle != iHelicopterVehicleId && !pVehicleList[vehicle].fDestroyed &&
		(group.ubTransportationMask & (CAR | TRUCK | TRACKED)) && !(group.ubTransportationMask & AIR) ? vehicle : -1;
}

DedicatedCoopTravelPlanningResult PlanDedicatedCoopTravel(StrategicGroupId identity,
	std::uint8_t destinationX, std::uint8_t destinationY, DedicatedCoopTravelPlan& output) noexcept
{
	using Code = DedicatedCoopTravelPlanCode;
	if (!IsDedicatedCoopStarterMissionMapReady() || gTacticalStatus.fDidGameJustStart) return {Code::HostUnavailable};
	if (!CoopSession::ValidCoopCampaignSector(destinationX, destinationY)) return {Code::InvalidDestination};
	// Bound and validate the native graph before any legacy group traversal.
	CoopSession::CoopCampaignGroups groups;
	if (!identity.valid() || CaptureDedicatedCoopCampaignGroups(groups)) return {Code::GroupUnavailable};
	const auto found = std::find_if(groups.groups.begin(), groups.groups.begin() + groups.groupCount,
		[&](const CoopSession::CoopCampaignGroup& group) { return group.id == identity; });
	if (found == groups.groups.begin() + groups.groupCount) return {Code::GroupUnavailable};
	GROUP* group = ResolveJa2StrategicGroup(identity);
	if (!group) return {Code::GroupUnavailable};
	// A squad on foot, or a vehicle on the road with everybody in it; Skyrider takes his
	// orders apart (DedicatedCoopVehicles.cpp).
	const INT32 vehicle = DedicatedCoopRoadVehicleOf(*group);
	if ((vehicle < 0 && (group->fVehicle || group->ubTransportationMask != FOOT)) || group->ubSectorZ || group->ubMoveType != ONE_WAY)
		return {Code::UnsupportedGroup};
	const bool onTheRoad = group->fBetweenSectors != FALSE;
	// Where the new way starts: the squad's sector, or the one it is walking to.
	const std::uint8_t startX = onTheRoad ? group->ubNextX : group->ubSectorX;
	const std::uint8_t startY = onTheRoad ? group->ubNextY : group->ubSectorY;
	if (onTheRoad ? !CoopSession::ValidCoopCampaignSector(startX, startY) || group->uiArrivalTime <= GetWorldTotalMin()
		: group->pWaypoints != nullptr) return {Code::Busy};
	if (!onTheRoad && startX == destinationX && startY == destinationY) return {Code::InvalidDestination};
	// The way of a vehicle is kept with the vehicle, not with the mercs in it.
	if (vehicle >= 0 && !onTheRoad && GetLengthOfPath(pVehicleList[vehicle].pMercPath) > 1) return {Code::Busy};
	DedicatedCoopTravelPlan plan;
	plan.onTheRoad = onTheRoad;
	plan.group = identity; plan.observedWorldSeconds = GetWorldTotalSeconds();
	for (std::size_t i = 0; i < found->memberCount; ++i)
	{
		const auto actorId = groups.members[found->firstMember + i].actor;
		auto* actor = ResolveJa2TacticalEntity(actorId);
		if (!actor || actor->deployment().groupId() != identity.slot ||
			actor->deployment().sectorX() != group->ubSectorX || actor->deployment().sectorY() != group->ubSectorY ||
			actor->deployment().sectorZ() != group->ubSectorZ || (actor->deployment().isBetweenSectors() != FALSE) != onTheRoad)
			return {Code::GroupUnavailable, actorId};
		const bool itself = (actor->status().flags() & SOLDIER_VEHICLE) != 0;
		if (vehicle >= 0 ? (itself ? actor->vehicleState().tacticalVehicleId() != vehicle :
				actor->assignment().current() != VEHICLE || actor->deployment().vehicleId() != vehicle) :
			itself || actor->assignment().current() == VEHICLE || actor->assignment().current() < 0)
			return {Code::UnsupportedGroup, actorId};
		if (!onTheRoad && !actor->strategicPath().empty()) return {Code::Busy, actorId};
		// Stock names its own message, or none at all (-1); a customized one (-99)
		// by its sentence.
		INT8 error = -1, sentence = -1;
		// Whoever walks can always be told to stop at the next sector.
		if (!(onTheRoad && startX == destinationX && startY == destinationY) &&
			!CanCharacterMoveInStrategicWithoutSideEffects(actor, &error, &sentence))
		{
			return {Code::NativeRejected, actorId, error, static_cast<std::int8_t>(error >= 0 ? error : sentence),
				static_cast<std::uint8_t>(i)};
		}
		plan.members[plan.memberCount++] = actorId;
	}
	StrategicPathDirections path;
	GROUP from = *group;
	from.ubSectorX = startX; from.ubSectorY = startY;
	if (startX != destinationX || startY != destinationY)
	{
		if (!QueryStrategicPathWithoutUi(from, destinationX, destinationY, path)) return {Code::NoRoute};
		// Where it starts, and on the road also the sector it left.
		if (!path.count || path.count + (onTheRoad ? 2u : 1u) > plan.sectors.size()) return {Code::InvalidRoute};
	}
	std::array<bool, 256> visited{};
	std::uint8_t x = startX, y = startY;
	if (onTheRoad)
	{
		plan.sectors[plan.sectorCount++] = {group->ubSectorX, group->ubSectorY, 0};
		plan.totalMinutes = group->uiArrivalTime - GetWorldTotalMin();
	}
	visited[SECTOR(x, y)] = true; plan.sectors[plan.sectorCount++] = {x, y, plan.totalMinutes};
	for (std::size_t i = 0; i < path.count; ++i)
	{
		const auto direction = path.directions[i];
		if (direction > 6 || direction % 2) return {Code::InvalidRoute};
		const auto minutes = GetSectorMvtTimeForGroupWithoutUiCache(SECTOR(x, y), direction / 2, &from);
		if (minutes <= 0) return {Code::InvalidRoute};
		if (direction == 0) --y;
		else if (direction == 2) ++x;
		else if (direction == 4) ++y;
		else --x;
		if (!CoopSession::ValidCoopCampaignSector(x, y) || visited[SECTOR(x, y)]) return {Code::InvalidRoute};
		visited[SECTOR(x, y)] = true;
		const std::uint64_t total = static_cast<std::uint64_t>(plan.totalMinutes) + static_cast<std::uint32_t>(minutes);
		// Native event timestamps are seconds, even though group arrivals use
		// minutes. Do not expose a plan that would overflow either representation.
		if ((static_cast<std::uint64_t>(plan.observedWorldSeconds / 60) + total) * 60 > UINT32_MAX) return {Code::InvalidRoute};
		plan.totalMinutes = static_cast<std::uint32_t>(total);
		plan.sectors[plan.sectorCount++] = {x, y, static_cast<std::uint32_t>(minutes)};
	}
	if (x != destinationX || y != destinationY) return {Code::InvalidRoute};
	output = plan;
	return {Code::Planned};
}
