#include "DedicatedCoopRoutes.h"

#include "DedicatedCoopCampaignGroups.h"
#include "DedicatedCoopMapOrders.h"
#include "DedicatedCoopSectorExit.h"
#include "DedicatedCoopTravel.h"
#include "StrategicGroupHost.h"
#include "TacticalEntityHost.h"
#include "TacticalActor.h"
#include "TacticalActorStateFlags.h"
#include "SoldierRepository.h"
#include "Strategic Movement.h"
#include "Strategic Path Types.h"
#include "Strategic Pathing.h"
#include "Map Screen Helicopter.h"
#include "Map Screen Interface.h"
#include "Campaign Types.h"
#include "Assignments.h"
#include "Squads.h"
#include "Vehicles.h"
#include "Overhead.h"

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <vector>

extern STR16 pMapErrorString[];
extern STR16 pMapPlotStrings[];

using CoopSession::CoopBookAnswer;
using CoopSession::CoopBookChapter;
using CoopSession::CoopBookOutcome;
using CoopSession::CoopRouteSector;
using CoopSession::MakeCoopBookAnswer;

namespace
{
// The people of a group. A car is a member of its own group too, but nobody's merc.
const CoopSession::CoopCampaignGroup* Find(const CoopSession::CoopCampaignGroups& groups, StrategicGroupId id) noexcept
{
	for (std::size_t i = 0; i < groups.groupCount; ++i)
		if (groups.groups[i].id == id) return &groups.groups[i];
	return nullptr;
}

// Stock's own reason why somebody cannot travel now.
std::int8_t ReasonNotToTravel(TacticalActor& merc)
{
	INT8 error = -1, sentence = -1;
	if (CanCharacterMoveInStrategicWithoutSideEffects(&merc, &error, &sentence)) return CoopSession::CoopRouteMayTravel;
	const INT8 said = error >= 0 ? error : sentence;
	return said >= 0 && said <= CoopSession::MaximumCoopRouteReason ? said : CoopSession::CoopRouteNoReason;
}

// The way a squad still has, from its mercs' own path, or a car from the car's: that names
// every sector, where the squad's waypoints may only name the turns.
void ReadWay(GROUP& group, const PathSt* node, CoopSession::CoopRouteSquad& squad)
{
	const CoopRouteSector here{group.ubSectorX, group.ubSectorY};
	squad.way.push_back({here, 0});
	const auto sectorOf = [](const PathSt& at) {
		return CoopRouteSector{static_cast<std::uint8_t>(at.uiSectorId % MAP_WORLD_X), static_cast<std::uint8_t>(at.uiSectorId / MAP_WORLD_X)};
	};
	if (node && sectorOf(*node) == here) node = node->pNext;
	for (; node && squad.way.size() < CoopSession::MaximumCoopRouteSectors; node = node->pNext)
	{
		const CoopRouteSector from = squad.way.back().sector, to = sectorOf(*node);
		if (!to.valid() || !to.beside(from)) break;
		INT32 minutes = squad.way.size() == 1 && squad.onTheRoad && to == CoopRouteSector{group.ubNextX, group.ubNextY}
			? static_cast<INT32>((std::min)(group.uiTraverseTime, static_cast<UINT32>(UINT16_MAX)))
			: GetSectorMvtTimeForGroupWithoutUiCache(from.packed(), to.y < from.y ? 0 : to.x > from.x ? 1 : to.y > from.y ? 2 : 3, &group);
		minutes = (std::max)(static_cast<INT32>(1), (std::min)(minutes, static_cast<INT32>(UINT16_MAX)));
		squad.way.push_back({to, static_cast<std::uint16_t>(minutes)});
	}
}

template <class Visit>
void ForEachMerc(Visit&& visit, bool carsToo = false)
{
	auto& repository = GetJa2SoldierRepository();
	const std::size_t last = gTacticalStatus.Team[OUR_TEAM].bLastID.i;
	for (std::size_t slot = gTacticalStatus.Team[OUR_TEAM].bFirstID.i; slot <= last && slot < repository.capacity(); ++slot)
	{
		TacticalActor* const merc = repository.resolve(slot);
		if (merc && merc->roster().active() && merc->roster().team() == OUR_TEAM &&
			(carsToo || !(merc->status().flags() & SOLDIER_VEHICLE)) &&
			GetJa2TacticalEntityId(*merc).valid()) visit(*merc);
	}
}

// Why the squad cannot take this way, in stock's words.
CoopBookAnswer Refusal(const DedicatedCoopTravelPlanningResult& why)
{
	using Code = DedicatedCoopTravelPlanCode;
	switch (why.code)
	{
		case Code::NativeRejected:
			return MakeCoopBookAnswer(CoopBookOutcome::Refused, nullptr,
				CoopSession::CoopRouteRefusal(why.nativeSentence, why.blockedActor.slot));
		case Code::GroupUnavailable: return MakeCoopBookAnswer(CoopBookOutcome::Stale);
		case Code::HostUnavailable:
		case Code::Busy: return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
		default: return MakeCoopBookAnswer(CoopBookOutcome::Refused, pMapPlotStrings[2]);
	}
}

// The order's stops as one sector after the other: where two do not touch, the way
// between them is the one stock would plot.
bool WalkedOut(const CoopSession::CoopRouteOrder& route, std::vector<DedicatedCoopTravelSector>& steps, CoopBookAnswer& answer)
{
	CoopRouteSector at = route.from;
	for (const CoopRouteSector stop : route.stops)
	{
		if (stop == at) { answer = MakeCoopBookAnswer(CoopBookOutcome::Invalid); return false; }
		if (stop.beside(at)) steps.push_back({stop.x, stop.y, 0});
		else
		{
			DedicatedCoopTravelPlan part;
			const DedicatedCoopTravelSector from{at.x, at.y, 0};
			const auto planned = PlanDedicatedCoopTravel(route.groups.front(), stop.x, stop.y, part, &from);
			if (planned.code != DedicatedCoopTravelPlanCode::Planned) { answer = Refusal(planned); return false; }
			steps.insert(steps.end(), part.sectors.begin() + 1, part.sectors.begin() + part.sectorCount);
		}
		if (steps.size() >= MaximumDedicatedCoopTravelSectors)
		{
			answer = MakeCoopBookAnswer(CoopBookOutcome::Refused, pMapPlotStrings[2]);
			return false;
		}
		at = stop;
	}
	return true;
}
}

std::vector<TacticalEntityId> DedicatedCoopSquadMembers(const CoopSession::CoopCampaignGroups& groups, StrategicGroupId squad)
{
	std::vector<TacticalEntityId> members;
	const auto* const group = Find(groups, squad);
	for (std::size_t i = 0; group && i < group->memberCount; ++i)
	{
		const TacticalEntityId actor = groups.members[group->firstMember + i].actor;
		const TacticalActor* const member = ResolveJa2TacticalEntity(actor);
		if (!member || !(member->status().flags() & SOLDIER_VEHICLE)) members.push_back(actor);
	}
	return members;
}

void WriteDedicatedCoopRoutes(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book)
{
	CoopSession::CoopCampaignGroups groups;
	CoopSession::CoopRoutesOnMap value;
	CoopSession::CoopBookWriter page;
	// While a sector loads there is no map to plot on; between two captures the last one stays.
	if (view.map())
	{
		if (CaptureDedicatedCoopCampaignGroups(groups)) return;
		for (std::size_t i = 0; i < groups.groupCount; ++i)
		{
			const auto& group = groups.groups[i];
			GROUP* const native = ResolveJa2StrategicGroup(group.id);
			const TacticalActor* const first = ResolveJa2TacticalEntity(groups.members[group.firstMember].actor);
			if (group.z || !native || !first) continue;
			const INT32 vehicle = DedicatedCoopRoadVehicleOf(*native);
			if (vehicle < 0 && (group.vehicle || group.transportationMask != FOOT)) continue;
			CoopSession::CoopRouteSquad squad;
			squad.group = group.id;
			squad.mayOrder = DedicatedCoopSquadObeys(view, DedicatedCoopSquadMembers(groups, group.id));
			squad.onTheRoad = group.betweenSectors;
			ReadWay(*native, vehicle < 0 ? first->strategicPath().head() : pVehicleList[vehicle].pMercPath, squad);
			value.squads.push_back(std::move(squad));
		}
		ForEachMerc([&](TacticalActor& merc) {
			const TacticalEntityId actor = GetJa2TacticalEntityId(merc);
			const bool car = (merc.status().flags() & SOLDIER_VEHICLE) != 0;
			value.mercs.push_back({actor, !car && DedicatedCoopMercObeys(view, actor), ReasonNotToTravel(merc)});
		}, true);
		CoopSession::WriteCoopRoutes(value, page);
	}
	(void)book.write(CoopBookChapter::Routes, CoopSession::CoopRoutesPage, page.bytes());
}

CoopBookAnswer RunDedicatedCoopRouteOrder(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order)
{
	CoopSession::CoopRouteOrder route;
	if (!CoopSession::ReadCoopRouteOrder(order.bytes, route) || (route.onTheRoad && route.groups.size() > 1))
		return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	CoopSession::CoopCampaignGroups groups;
	if (!view.map() || CaptureDedicatedCoopCampaignGroups(groups)) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	// All of them stand in one place, so they are all in the loaded sector or none is.
	const TacticalActor* standsHere = nullptr;
	for (const StrategicGroupId id : route.groups)
	{
		const auto* const group = Find(groups, id);
		if (!group || group->z || group->x != route.from.x || group->y != route.from.y || group->betweenSectors != route.onTheRoad)
			return MakeCoopBookAnswer(CoopBookOutcome::Stale);
		if (!DedicatedCoopSquadObeys(view, DedicatedCoopSquadMembers(groups, id)))
			return MakeCoopBookAnswer(CoopBookOutcome::Refused, CoopSession::CoopRouteOthersSquad);
		for (const TacticalEntityId member : DedicatedCoopSquadMembers(groups, id))
			if (const TacticalActor* const merc = ResolveJa2TacticalEntity(member);
				merc && DedicatedCoopMapMercNow(view, *merc) != DedicatedCoopMapMerc::Elsewhere) standsHere = merc;
	}
	if (route.stops.empty() && !route.onTheRoad)
	{
		// Where stock stopped a squad on its way it still has the rest of it, which the
		// players see: that goes, and nobody has to walk back for it.
		for (const StrategicGroupId id : route.groups)
			if (GROUP* const group = ResolveJa2StrategicGroup(id)) ClearMercPathsAndWaypointsForAllInGroup(group);
		std::printf("[dedicated] route ended where the squad stands: squads=%zu; at=%u,%u\n", route.groups.size(),
			unsigned(route.from.x), unsigned(route.from.y));
		std::fflush(stdout);
		return MakeCoopBookAnswer(CoopBookOutcome::Applied, nullptr, CoopSession::CoopRouteEnded);
	}
	std::vector<DedicatedCoopTravelSector> steps;
	CoopBookAnswer answer;
	if (!WalkedOut(route, steps, answer)) return answer;
	// Nobody leaves before it is sure that all of them can.
	for (const StrategicGroupId id : route.groups)
	{
		DedicatedCoopTravelPlan plan;
		const auto planned = PlanDedicatedCoopRoute(id, steps.data(), steps.size(), plan);
		if (planned.code != DedicatedCoopTravelPlanCode::Planned) return Refusal(planned);
	}
	if (standsHere)
	{
		// Enemies nobody has seen yet: stock's own sentence knows only the ones it counts.
		if (!view.securedSector) return DedicatedCoopMapMercRefusal(view, DedicatedCoopMapMerc::Fighting, *standsHere);
		if (DedicatedCoopSectorExitBusy() || !AcceptDedicatedCoopMapDeparture(route.groups, steps))
			return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
		std::printf("[dedicated] route accepted out of the loaded sector: squads=%zu; from=%u,%u; sectors=%zu\n", route.groups.size(),
			unsigned(route.from.x), unsigned(route.from.y), steps.size());
		std::fflush(stdout);
		return MakeCoopBookAnswer(CoopBookOutcome::Applied, nullptr, CoopSession::CoopRouteSet);
	}
	for (const StrategicGroupId id : route.groups)
	{
		const auto started = StartDedicatedCoopRoute(id, steps.data(), steps.size());
		const bool set = started.code == DedicatedCoopTravelStartCode::Started;
		std::printf("[dedicated] route %s: group=%u:%u; from=%u,%u; sectors=%zu; arrival=%u; start=%u; preflight=%u\n",
			!set ? "refused" : steps.empty() ? "ended" : "set", unsigned(id.slot), unsigned(id.incarnation), unsigned(route.from.x),
			unsigned(route.from.y), steps.size(), unsigned(started.arrivalMinutes), unsigned(started.code),
			unsigned(started.preflight.code));
		std::fflush(stdout);
		if (!set) return started.code == DedicatedCoopTravelStartCode::PreflightRejected ? Refusal(started.preflight)
			: MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	}
	return MakeCoopBookAnswer(CoopBookOutcome::Applied, nullptr, steps.empty() ? CoopSession::CoopRouteEnded : CoopSession::CoopRouteSet);
}

// Stock's HandleMoveoutOfSectorMovementTroops for the mercs the player marked: whoever
// goes without their squad, or stays without it, changes to one that does the same.
CoopBookAnswer RunDedicatedCoopSquadSplitOrder(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order)
{
	CoopSession::CoopSquadSplitOrder split;
	if (!CoopSession::ReadCoopSquadSplitOrder(order.bytes, split)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	if (!view.map()) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	std::array<bool, NUMBER_OF_SQUADS> goes{};
	for (const std::uint8_t squad : split.squads)
	{
		if (squad >= goes.size()) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		goes[squad] = true;
	}
	const auto drives = [&split](INT32 vehicle) {
		return std::find(split.vehicles.begin(), split.vehicles.end(), vehicle) != split.vehicles.end();
	};
	struct Person { TacticalActor* merc; TacticalEntityId actor; bool goes, parts; };
	std::vector<Person> people;
	std::size_t found = 0;
	ForEachMerc([&](TacticalActor& merc) {
		const auto& place = merc.deployment();
		const INT8 assignment = merc.assignment().current();
		const INT32 vehicle = assignment == VEHICLE ? merc.deployment().vehicleId() : -1;
		// SetUpMovingListsForSector's people; whoever is aboard Skyrider stays there.
		if (place.sectorX() != split.sector.x || place.sectorY() != split.sector.y || place.sectorZ() || merc.vitals().health() < OKLIFE ||
			assignment == IN_TRANSIT || assignment == ASSIGNMENT_POW || SPY_LOCATION(assignment) || assignment == ASSIGNMENT_MINIEVENT ||
			assignment == ASSIGNMENT_REBELCOMMAND || assignment < 0 ||
			(assignment == VEHICLE && (!VehicleIdIsValid(vehicle) || vehicle == iHelicopterVehicleId))) return;
		Person person{&merc, GetJa2TacticalEntityId(merc), false, false};
		person.goes = std::find(split.going.begin(), split.going.end(), person.actor) != split.going.end();
		person.parts = person.goes != (assignment < ON_DUTY ? goes[static_cast<std::size_t>(assignment)] : assignment == VEHICLE && drives(vehicle));
		found += person.goes ? 1 : 0;
		people.push_back(person);
	});
	if (found != split.going.size()) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
	for (const Person& person : people)
		if (person.parts && DedicatedCoopMapMercNow(view, *person.merc) == DedicatedCoopMapMerc::Fighting)
			return DedicatedCoopMapMercRefusal(view, DedicatedCoopMapMerc::Fighting, *person.merc);
	// A car without anybody who goes would be left with nobody, on its way nowhere.
	for (const std::uint8_t vehicle : split.vehicles)
		if (std::none_of(people.begin(), people.end(), [&](const Person& person) {
			return person.goes && person.merc->assignment().current() == VEHICLE && person.merc->deployment().vehicleId() == vehicle; }))
			return MakeCoopBookAnswer(CoopBookOutcome::Stale);
	const auto squadMembers = [](INT8 squad) {
		std::vector<TacticalEntityId> members;
		for (INT32 slot = 0; slot < NUMBER_OF_SOLDIERS_PER_SQUAD; ++slot)
			if (const TacticalActor* const member = ResolveSquadMember(squad, slot)) members.push_back(GetJa2TacticalEntityId(*member));
		return members;
	};
	// Everybody who goes with this merc, in their squad or their car.
	const auto companions = [&](const TacticalActor& merc) {
		if (merc.assignment().current() != VEHICLE) return squadMembers(merc.assignment().current());
		std::vector<TacticalEntityId> members;
		for (INT32 seat = 0; seat < MAXPASSENGERS; ++seat)
			if (const TacticalActor* const rider = ResolveVehiclePassenger(merc.deployment().vehicleId(), seat))
				members.push_back(GetJa2TacticalEntityId(*rider));
		return members;
	};
	for (const Person& person : people)
	{
		if (person.goes)
			if (const std::int8_t reason = ReasonNotToTravel(*person.merc); reason != CoopSession::CoopRouteMayTravel)
				return MakeCoopBookAnswer(CoopBookOutcome::Refused, nullptr, CoopSession::CoopRouteRefusal(reason, person.actor.slot));
		if (person.parts && person.merc->deployment().isBetweenSectors())
			return MakeCoopBookAnswer(CoopBookOutcome::Refused, pMapErrorString[41]);
		if (person.parts && !DedicatedCoopMercObeys(view, person.actor)) return MakeCoopBookAnswer(CoopBookOutcome::Refused, CoopSession::CoopRouteOthersMerc);
		if (person.goes && !person.parts && !DedicatedCoopSquadObeys(view, companions(*person.merc)))
			return MakeCoopBookAnswer(CoopBookOutcome::Refused, CoopSession::CoopRouteOthersSquad);
	}
	for (const Person& person : people)
	{
		if (!person.parts) continue;
		// FindSquadThatSoldierCanJoin; not into a squad that is all the other player's.
		INT8 joins = -1;
		for (INT8 squad = 0; squad < static_cast<INT8>(NUMBER_OF_SQUADS) && joins < 0; ++squad)
		{
			const TacticalActor* const first = ResolveSquadMember(squad, 0);
			if (!first || (first->status().flags() & SOLDIER_VEHICLE) || goes[static_cast<std::size_t>(squad)] != person.goes ||
				squad == person.merc->assignment().current() || IsThisSquadFull(squad) || IsThisSquadOnTheMove(squad)) continue;
			INT16 x = 0, y = 0;
			INT8 z = 0;
			GetLocationOfSquad(&x, &y, &z, squad);
			if (x == split.sector.x && y == split.sector.y && !z && DedicatedCoopSquadObeys(view, squadMembers(squad))) joins = squad;
		}
		bool joined = joins >= 0 && AddCharacterToSquad(person.merc, joins);
		if (!joined)
		{
			joins = AddCharacterToUniqueSquad(person.merc);
			joined = joins >= 0;
			// Whoever goes the same way can join them.
			if (joined) goes[static_cast<std::size_t>(joins)] = person.goes;
		}
		std::printf("[dedicated] merc %u:%u parts from the squad: goes=%u; squad=%d\n", unsigned(person.actor.slot),
			unsigned(person.actor.incarnation), unsigned(person.goes), int(joins));
		std::fflush(stdout);
		if (!joined) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
	}
	ReEvaluateEveryonesNothingToDo();
	return MakeCoopBookAnswer(CoopBookOutcome::Applied);
}
