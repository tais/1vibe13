#include "DedicatedCoopMapOrders.h"

#include "Assignments.h"
#include "DedicatedCoopArrival.h"
#include "DedicatedCoopBattleMenus.h"
#include "DedicatedCoopExitGrid.h"
#include "DedicatedCoopSectorExit.h"
#include "Overhead.h"
#include "Soldier macros.h"
#include "Strategic Movement.h"
#include "StrategicGroupHost.h"
#include "TacticalActor.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "strategic.h"
#include "strategicmap.h"

#include <algorithm>
#include <cstdio>

using CoopSession::CoopBookAnswer;
using CoopSession::CoopBookOutcome;
using CoopSession::CoopBookView;
using CoopSession::CoopCampaignAction;
using CoopSession::CoopCampaignActionNativeResult;
using CoopSession::CoopCampaignActionOutcome;
using CoopSession::CoopCampaignActionRequest;
using CoopSession::MakeCoopBookAnswer;

namespace
{
// The client tells these two in words (TellMapWorkRefusal).
static_assert(static_cast<int>(DedicatedCoopAssignmentCode::WorldLoaded) == 2 &&
	static_cast<int>(DedicatedCoopAssignmentCode::OthersMerc) == 11);

struct Departure
{
	std::vector<StrategicGroupId> squads;
	std::vector<DedicatedCoopTravelSector> steps;
	// Or a merc who leaves the team.
	TacticalEntityId merc{};
	DedicatedCoopLeavingGear gear = DedicatedCoopLeavingGear::Here;
	bool unasked = false;
};
Departure departure;
bool departureWaits = false;

bool InLoadedSector(const TacticalActor& merc) noexcept
{
	const auto& place = merc.deployment();
	return IsJa2TacticalWorldLoaded() && !place.isBetweenSectors() && place.sectorX() == gWorldSectorX &&
		place.sectorY() == gWorldSectorY && place.sectorZ() == gbWorldSectorZ;
}

std::vector<TacticalEntityId> MembersOf(StrategicGroupId squad)
{
	std::vector<TacticalEntityId> members;
	const GROUP* const group = squad.valid() ? ResolveJa2StrategicGroup(squad) : nullptr;
	for (PLAYERGROUP* entry = group ? group->pPlayerList : nullptr; entry; entry = entry->next)
		if (const TacticalActor* const member = ResolvePlayerGroupMember(entry)) members.push_back(GetJa2TacticalEntityId(*member));
	return members;
}

// Everybody the departure takes out of the sector.
std::vector<TacticalEntityId> Leaving(const Departure& who)
{
	if (who.merc.valid()) return {who.merc};
	std::vector<TacticalEntityId> all;
	for (const StrategicGroupId squad : who.squads)
	{
		const std::vector<TacticalEntityId> members = MembersOf(squad);
		all.insert(all.end(), members.begin(), members.end());
	}
	return all;
}

bool Accept(Departure&& next)
{
	if (departureWaits) return false;
	departure = std::move(next);
	departureWaits = true;
	return true;
}

const char* SetOut(const Departure& who)
{
	// All of them or nobody: each is planned before the first one goes.
	for (const StrategicGroupId squad : who.squads)
	{
		DedicatedCoopTravelPlan plan;
		if (PlanDedicatedCoopRoute(squad, who.steps.data(), who.steps.size(), plan).code != DedicatedCoopTravelPlanCode::Planned)
			return "a squad cannot go that way any more";
	}
	for (const StrategicGroupId squad : who.squads)
	{
		const auto started = StartDedicatedCoopRoute(squad, who.steps.data(), who.steps.size(), true);
		std::printf("[dedicated] squad %u:%u sets out over the map: start=%u; arrival=%u\n", unsigned(squad.slot),
			unsigned(squad.incarnation), unsigned(started.code), unsigned(started.arrivalMinutes));
		if (started.code != DedicatedCoopTravelStartCode::Started) return "a squad could not set out";
	}
	return nullptr;
}
}

DedicatedCoopMapMerc DedicatedCoopMapMercNow(const CoopBookView& view, const TacticalActor& merc)
{
	if (!InLoadedSector(merc)) return DedicatedCoopMapMerc::Elsewhere;
	if (!view.securedSector) return DedicatedCoopMapMerc::Fighting;
	// Whoever works on something is nobody's to lead; either player may give them other work.
	return !view.controls(GetJa2TacticalEntityId(merc)) && OK_CONTROLLABLE_MERC((&merc)) ? DedicatedCoopMapMerc::Others
		: DedicatedCoopMapMerc::Here;
}

CoopBookAnswer DedicatedCoopMapMercRefusal(const CoopBookView& view, DedicatedCoopMapMerc where, const TacticalActor& merc)
{
	if (where == DedicatedCoopMapMerc::Fighting)
		return MakeCoopBookAnswer(CoopBookOutcome::Refused, L"Not while there may be enemies in this sector.");
	return RefuseOthersDedicatedCoopMerc(view, merc);
}

DedicatedCoopAssignmentCode AssignDedicatedCoopMapMerc(const CoopBookView& view, const TacticalEntityId& identity, std::uint8_t kind,
	std::uint8_t parameter, CoopBookAnswer& refusal, bool clicked)
{
	using Code = DedicatedCoopAssignmentCode;
	using Kind = DedicatedCoopAssignmentKind;
	TacticalActor* const merc = identity.valid() ? ResolveJa2TacticalEntity(identity) : nullptr;
	if (!merc || !merc->roster().active() || merc->roster().team() != OUR_TEAM) return Code::MercUnavailable;
	const bool there = DedicatedCoopMapMercNow(view, *merc) != DedicatedCoopMapMerc::Elsewhere;
	if (there && !MayAssignInDedicatedCoopSector(view, *merc, kind, refusal))
		return refusal.outcome == CoopBookOutcome::Refused ? Code::OthersMerc : Code::WorldLoaded;
	// Nor while everybody is on the way out.
	if (there && DedicatedCoopSectorExitBusy()) return Code::WorldLoaded;
	const bool here = there && merc->roster().inSector();
	const Code code = ApplyDedicatedCoopAssignment(identity, kind, parameter, here, clicked);
	const auto work = static_cast<Kind>(kind);
	// Stock lays a sleeper down and wakes them itself; whoever is no longer on the
	// team keeps the pose they had.
	if (code == Code::Applied && here && work != Kind::Rest && work != Kind::Wake && work != Kind::Unescort &&
		ResolveJa2TacticalEntity(identity) == merc) ShowDedicatedCoopSectorAssignment(*merc);
	return code;
}

CoopCampaignActionNativeResult RunDedicatedCoopMapActionOverSector(const CoopBookView& view, const CoopCampaignActionRequest& request)
{
	using Outcome = CoopCampaignActionOutcome;
	const TacticalEntityId identity{static_cast<std::uint16_t>(request.decision & 0xFFFFu),
		static_cast<std::uint32_t>(request.decision >> 16)};
	const auto contract = [](DedicatedCoopContractCode code) {
		using Code = DedicatedCoopContractCode;
		return CoopCampaignActionNativeResult{code == Code::Applied ? Outcome::Applied : code == Code::Failed ? Outcome::Failed :
			code == Code::NotAimMerc ? Outcome::Unsupported : Outcome::NativeRejected, static_cast<std::uint16_t>(code)};
	};
	const auto assigned = [](DedicatedCoopAssignmentCode code) {
		using Code = DedicatedCoopAssignmentCode;
		return CoopCampaignActionNativeResult{code == Code::Applied ? Outcome::Applied :
			code == Code::UnsupportedKind ? Outcome::Unsupported : Outcome::NativeRejected, static_cast<std::uint16_t>(code)};
	};
	TacticalActor* const merc = identity.valid() ? ResolveJa2TacticalEntity(identity) : nullptr;
	switch (request.action)
	{
		// A contract is signed anywhere: stock's menu asks nothing about the sector.
		case CoopCampaignAction::ExtendContract: return contract(ExtendDedicatedCoopContract(identity, request.destinationX));
		// The living are asked about their gear first (DedicatedCoopMapBoxes).
		case CoopCampaignAction::DismissMerc:
			if (!merc || merc->vitals().health() > 0) return contract(DedicatedCoopContractCode::MercUnavailable);
			return contract(DismissDedicatedCoopMerc(identity));
		case CoopCampaignAction::SetAssignment:
		{
			CoopBookAnswer refusal;
			return assigned(AssignDedicatedCoopMapMerc(view, identity, request.destinationX, request.destinationY, refusal));
		}
		default: return {Outcome::NativeRejected, 0};
	}
}

bool DedicatedCoopSectorHeldWithout(const std::vector<TacticalEntityId>& leaving)
{
	return DedicatedCoopLoadedSectorHeldWithout(leaving.data(), leaving.size());
}

bool AcceptDedicatedCoopMapDeparture(const std::vector<StrategicGroupId>& squads, const std::vector<DedicatedCoopTravelSector>& steps)
{
	Departure next;
	next.squads = squads;
	next.steps = steps;
	return !squads.empty() && Accept(std::move(next));
}

bool AcceptDedicatedCoopMapDeparture(TacticalEntityId merc, DedicatedCoopLeavingGear gear, bool unasked)
{
	Departure next;
	next.merc = merc;
	next.gear = gear;
	next.unasked = unasked;
	return merc.valid() && Accept(std::move(next));
}

bool DedicatedCoopMapDepartureWaits() noexcept { return departureWaits; }

bool DedicatedCoopMapDepartureNeedsMap() noexcept
{
	try { return departureWaits && IsJa2TacticalWorldLoaded() && !DedicatedCoopSectorHeldWithout(Leaving(departure)); }
	catch (...) { return false; }
}

const char* RunDedicatedCoopMapDeparture() noexcept
{
	if (!departureWaits) return "nobody waits";
	departureWaits = false;
	try
	{
		const Departure who = std::move(departure);
		departure = {};
		// On the map a battle may wait: its mercs are counted already.
		if (DedicatedCoopArrivalDecisionPending()) return "a battle waits";
		if (IsJa2TacticalWorldLoaded() && !DedicatedCoopSectorHeldWithout(Leaving(who))) return "nobody would stay in the sector";
		if (!who.merc.valid()) return SetOut(who);
		const DedicatedCoopContractCode code = DismissDedicatedCoopMerc(who.merc, who.gear, who.unasked, true);
		std::printf("[dedicated] merc %u:%u leaves the team: result=%u\n", unsigned(who.merc.slot), unsigned(who.merc.incarnation),
			unsigned(code));
		return code == DedicatedCoopContractCode::Applied ? nullptr : "the merc could not leave";
	}
	catch (...)
	{
		return "it failed";
	}
}

void DropDedicatedCoopMapDeparture() noexcept
{
	departureWaits = false;
	try { departure = {}; }
	catch (...) {}
}
