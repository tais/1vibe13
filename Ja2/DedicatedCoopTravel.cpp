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
#include "TacticalWorldAdapter.h"
#include "Vehicles.h"
#include "Map Screen Helicopter.h"
#include "screenids.h"
#include "gameloop.h"
#include <algorithm>

INT32 DedicatedCoopRoadVehicleOf(const GROUP& group) noexcept
{
	const INT32 vehicle = group.fVehicle ? GivenMvtGroupIdFindVehicleId(group.ubGroupID) : -1;
	return VehicleIdIsValid(vehicle) && vehicle != iHelicopterVehicleId && !pVehicleList[vehicle].fDestroyed &&
		(group.ubTransportationMask & (CAR | TRUCK | TRACKED)) && !(group.ubTransportationMask & AIR) ? vehicle : -1;
}

namespace
{
// Stock's map plots a way with a sector loaded as well.
bool CampaignTakesRoutes() noexcept
{
	return !gTacticalStatus.fDidGameJustStart && (IsDedicatedCoopStarterMissionMapReady() ||
		(IsJa2TacticalWorldLoaded() && GetCurrentScreen() == GAME_SCREEN));
}
// Whether somebody of a travelling group goes the way it does: on foot in a squad, or, in
// a car's, the car itself and whoever is in it.
bool GoesAlong(TacticalActor& actor, INT32 vehicle) noexcept
{
	const bool itself = (actor.status().flags() & SOLDIER_VEHICLE) != 0;
	const INT8 assignment = actor.assignment().current();
	if (vehicle < 0) return !itself && assignment != VEHICLE && assignment >= 0;
	return itself ? actor.vehicleState().tacticalVehicleId() == vehicle :
		assignment == VEHICLE && actor.deployment().vehicleId() == vehicle;
}
// A squad on foot, or a car on the road with everybody in it; Skyrider takes his orders
// apart (DedicatedCoopVehicles.cpp).
bool TravelsByOrder(const GROUP& group, INT32 vehicle) noexcept
{
	return (vehicle >= 0 || (!group.fVehicle && group.ubTransportationMask == FOOT)) && !group.ubSectorZ && group.ubMoveType == ONE_WAY;
}
}

DedicatedCoopTravelPlanningResult PlanDedicatedCoopTravel(StrategicGroupId identity,
	std::uint8_t destinationX, std::uint8_t destinationY, DedicatedCoopTravelPlan& output,
	const DedicatedCoopTravelSector* later) noexcept
{
	using Code = DedicatedCoopTravelPlanCode;
	if (!CampaignTakesRoutes()) return {Code::HostUnavailable};
	if (!CoopSession::ValidCoopCampaignSector(destinationX, destinationY)) return {Code::InvalidDestination};
	// Bound and validate the native graph before any legacy group traversal.
	CoopSession::CoopCampaignGroups groups;
	if (!identity.valid() || CaptureDedicatedCoopCampaignGroups(groups)) return {Code::GroupUnavailable};
	const auto found = std::find_if(groups.groups.begin(), groups.groups.begin() + groups.groupCount,
		[&](const CoopSession::CoopCampaignGroup& group) { return group.id == identity; });
	if (found == groups.groups.begin() + groups.groupCount) return {Code::GroupUnavailable};
	GROUP* group = ResolveJa2StrategicGroup(identity);
	if (!group) return {Code::GroupUnavailable};
	const INT32 vehicle = DedicatedCoopRoadVehicleOf(*group);
	if (!TravelsByOrder(*group, vehicle)) return {Code::UnsupportedGroup};
	const bool onTheRoad = group->fBetweenSectors != FALSE;
	if (later && !CoopSession::ValidCoopCampaignSector(later->x, later->y)) return {Code::InvalidRoute};
	// Where the new way starts: the squad's sector, or the one it is walking to.
	const std::uint8_t startX = later ? later->x : onTheRoad ? group->ubNextX : group->ubSectorX;
	const std::uint8_t startY = later ? later->y : onTheRoad ? group->ubNextY : group->ubSectorY;
	if (later ? startX == destinationX && startY == destinationY
		: onTheRoad ? !CoopSession::ValidCoopCampaignSector(startX, startY) || group->uiArrivalTime <= GetWorldTotalMin()
		: group->pWaypoints != nullptr) return {later ? Code::InvalidDestination : Code::Busy};
	if (!onTheRoad && startX == destinationX && startY == destinationY) return {Code::InvalidDestination};
	// The way of a vehicle is kept with the vehicle, not with the mercs in it.
	if (vehicle >= 0 && !onTheRoad && GetLengthOfPath(pVehicleList[vehicle].pMercPath) > 1) return {Code::Busy};
	DedicatedCoopTravelPlan plan;
	plan.onTheRoad = onTheRoad && !later;
	plan.group = identity; plan.observedWorldSeconds = GetWorldTotalSeconds();
	for (std::size_t i = 0; i < found->memberCount; ++i)
	{
		const auto actorId = groups.members[found->firstMember + i].actor;
		auto* actor = ResolveJa2TacticalEntity(actorId);
		if (!actor || actor->deployment().groupId() != identity.slot ||
			actor->deployment().sectorX() != group->ubSectorX || actor->deployment().sectorY() != group->ubSectorY ||
			actor->deployment().sectorZ() != group->ubSectorZ || (actor->deployment().isBetweenSectors() != FALSE) != onTheRoad)
			return {Code::GroupUnavailable, actorId};
		if (!GoesAlong(*actor, vehicle)) return {Code::UnsupportedGroup, actorId};
		if (!later && !onTheRoad && !actor->strategicPath().empty()) return {Code::Busy, actorId};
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
	if (plan.onTheRoad)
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

DedicatedCoopTravelPlanningResult PlanDedicatedCoopRoute(StrategicGroupId identity,
	const DedicatedCoopTravelSector* steps, std::size_t count, DedicatedCoopTravelPlan& output) noexcept
{
	using Code = DedicatedCoopTravelPlanCode;
	if (!CampaignTakesRoutes()) return {Code::HostUnavailable};
	if (count && !steps) return {Code::InvalidRoute};
	CoopSession::CoopCampaignGroups groups;
	if (!identity.valid() || CaptureDedicatedCoopCampaignGroups(groups)) return {Code::GroupUnavailable};
	const auto found = std::find_if(groups.groups.begin(), groups.groups.begin() + groups.groupCount,
		[&](const CoopSession::CoopCampaignGroup& candidate) { return candidate.id == identity; });
	if (found == groups.groups.begin() + groups.groupCount) return {Code::GroupUnavailable};
	const GROUP* const group = ResolveJa2StrategicGroup(identity);
	if (!group) return {Code::GroupUnavailable};
	const INT32 vehicle = DedicatedCoopRoadVehicleOf(*group);
	if (!TravelsByOrder(*group, vehicle)) return {Code::UnsupportedGroup};
	DedicatedCoopTravelPlan plan;
	plan.group = identity; plan.observedWorldSeconds = GetWorldTotalSeconds();
	plan.onTheRoad = group->fBetweenSectors != FALSE;
	const std::uint32_t now = plan.observedWorldSeconds / 60;
	if (plan.onTheRoad && (!CoopSession::ValidCoopCampaignSector(group->ubNextX, group->ubNextY) || group->uiArrivalTime <= now))
		return {Code::Busy};
	if (!plan.onTheRoad && !count) return {Code::InvalidDestination};
	plan.turnsBack = plan.onTheRoad && (!count || steps[0].x != group->ubNextX || steps[0].y != group->ubNextY);
	// Back to where they came from or on to the next sector: stock never refuses that.
	const bool always = plan.onTheRoad && (!count || (count == 1 && !plan.turnsBack));
	for (std::size_t i = 0; i < found->memberCount; ++i)
	{
		const auto actorId = groups.members[found->firstMember + i].actor;
		auto* actor = ResolveJa2TacticalEntity(actorId);
		if (!actor || actor->deployment().groupId() != identity.slot || actor->deployment().sectorX() != group->ubSectorX ||
			actor->deployment().sectorY() != group->ubSectorY || actor->deployment().sectorZ() != group->ubSectorZ ||
			(actor->deployment().isBetweenSectors() != FALSE) != plan.onTheRoad) return {Code::GroupUnavailable, actorId};
		if (!GoesAlong(*actor, vehicle)) return {Code::UnsupportedGroup, actorId};
		INT8 error = -1, sentence = -1;
		if (!always && !CanCharacterMoveInStrategicWithoutSideEffects(actor, &error, &sentence))
			return {Code::NativeRejected, actorId, error, static_cast<std::int8_t>(error >= 0 ? error : sentence),
				static_cast<std::uint8_t>(i)};
		plan.members[plan.memberCount++] = actorId;
	}
	std::size_t next = 0;
	if (plan.turnsBack)
	{
		// As long back as they have walked. A squad that waits for others to arrive
		// with has a later arrival than its walk takes: it counts as not gone yet.
		const std::uint32_t left = group->uiArrivalTime - (std::min)(group->uiArrivalTime, group->uiTraverseTime);
		plan.totalMinutes = now - (std::min)(now, left);
		plan.sectors[plan.sectorCount++] = {group->ubNextX, group->ubNextY, 0};
		plan.sectors[plan.sectorCount++] = {group->ubSectorX, group->ubSectorY, plan.totalMinutes};
	}
	else
	{
		plan.sectors[plan.sectorCount++] = {group->ubSectorX, group->ubSectorY, 0};
		if (plan.onTheRoad)
		{
			plan.totalMinutes = group->uiArrivalTime - now;
			plan.sectors[plan.sectorCount++] = {group->ubNextX, group->ubNextY, plan.totalMinutes};
			next = 1;
		}
	}
	GROUP from = *group;
	for (; next < count; ++next)
	{
		if (plan.sectorCount == MaximumDedicatedCoopTravelSectors) return {Code::InvalidRoute};
		const auto& here = plan.sectors[plan.sectorCount - 1];
		if (!CoopSession::ValidCoopCampaignSector(steps[next].x, steps[next].y)) return {Code::InvalidRoute};
		const int dx = static_cast<int>(steps[next].x) - here.x, dy = static_cast<int>(steps[next].y) - here.y;
		if (dx * dx + dy * dy != 1) return {Code::InvalidRoute};
		from.ubSectorX = here.x; from.ubSectorY = here.y;
		const auto minutes = GetSectorMvtTimeForGroupWithoutUiCache(SECTOR(here.x, here.y),
			dy < 0 ? 0 : dx > 0 ? 1 : dy > 0 ? 2 : 3, &from);
		if (minutes <= 0) return {Code::NoRoute};
		const std::uint64_t total = static_cast<std::uint64_t>(plan.totalMinutes) + static_cast<std::uint32_t>(minutes);
		if ((static_cast<std::uint64_t>(now) + total) * 60 > UINT32_MAX) return {Code::InvalidRoute};
		plan.totalMinutes = static_cast<std::uint32_t>(total);
		plan.sectors[plan.sectorCount++] = {steps[next].x, steps[next].y, static_cast<std::uint32_t>(minutes)};
	}
	output = plan;
	return {Code::Planned};
}
