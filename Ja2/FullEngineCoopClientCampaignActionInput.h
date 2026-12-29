#ifndef JA2_FULL_ENGINE_COOP_CLIENT_CAMPAIGN_ACTION_INPUT_H
#define JA2_FULL_ENGINE_COOP_CLIENT_CAMPAIGN_ACTION_INPUT_H

#include "FullEngineCoopClientMapPlot.h"
#include "FullEngineCoopClientMapTeam.h"

#include <Multiplayer/CoopCampaignAction.h>
#include <Multiplayer/CoopCampaignGroups.h>
#include <Multiplayer/CoopCampaignStatus.h>
#include <Multiplayer/CoopCampaignTeam.h>
#include <optional>

// Whether a group can open the sector it stands in, as stock's CanGoToTacticalInSector
// counts the team: whoever is alive and really there will do, at work or in a car too. Not
// a car nobody sits in, nor Skyrider's passengers, who are above the sector. `team` says who
// is alive; without it everybody counts who is not known to be dead or away.
inline bool FullEngineCoopClientGroupOpensSector(const CoopSession::CoopCampaignGroups& groups,
	const CoopSession::CoopCampaignGroup& group, const CoopSession::CoopCampaignTeam* team) noexcept
{
	using Team = FullEngineCoopClientMapTeam;
	constexpr std::uint8_t Air = 0x10;   // stock's transportation mask
	if (group.betweenSectors || group.destinationX || (group.transportationMask & Air)) return false;
	if (group.vehicle && !FullEngineCoopClientVehicleCrewed(groups, group)) return false;
	for (std::size_t index = group.firstMember; index < std::size_t(group.firstMember) + group.memberCount &&
		index < groups.memberCount && index < groups.members.size(); ++index)
	{
		const auto& member = groups.members[index];
		if (group.vehicle && member.assignment != Team::Vehicle) continue;   // the car itself
		if (member.assignment == Team::InTransit || member.assignment == Team::Dead || member.assignment == Team::Pow ||
			member.assignment == Team::MiniEvent || member.assignment == Team::RebelCommand) continue;
		const auto* const known = team && team->available ? CoopSession::FindCoopCampaignTeamMember(*team, member.actor) : nullptr;
		if (!known || (known->life && !known->vehicleActor)) return true;
	}
	return false;
}

// The squad stock's map acts on, and stock's Tactical button under the map
// (S3e). No key reaches this input any more: travel is ordered with the
// mouse on stock's map (S1, S5b), every arrival is answered in stock's own
// boxes (S4a-S4c), and the time controls change hands in stock's boxes on
// them (S5d, FullEngineCoopClientMapTimeLead.h), which retired T with its
// Enter and Esc. It never advances a clock, plans a native route, loads a
// sector or decides whether native gameplay permits it.
class FullEngineCoopClientCampaignActionInput
{
public:
	void reset() noexcept { *this = {}; }
	void synchronize(const CoopSession::CoopCampaignStatus* status,
		const CoopSession::CoopCampaignGroups* groups, bool enabled, bool pending) noexcept
	{
		const bool valid = status && CoopSession::ValidCoopCampaignStatus(*status) &&
			status->phase == CoopSession::CoopCampaignPhase::Strategic && !status->meanwhile.id;
		const bool observedGroups = valid && groups && CoopSession::ValidCoopCampaignGroups(*groups) &&
			groups->sessionEpoch == status->sessionEpoch;
		const bool validGroups = observedGroups && groups->available;
		const auto session = valid ? status->sessionEpoch : 0;
		if (session != session_) selected_ = {};
		session_ = session;
		groupsRevision_ = observedGroups ? groups->revision : 0;
		enabled_ = enabled && valid && observedGroups && !pending;
		if (!validGroups) selected_ = {};
		else if (!selectedGroup(*groups)) selected_ = firstSquad(*groups);
	}

	// Stock's Tactical button under the map (S3e), which replaced E and Enter: as in stock
	// it goes to the map's yellow sector (underground included), whoever is selected in the
	// list, for peaceful play or, with enemies there, for the battle; without anybody of the
	// team there it is dead. The order names the group the sector opens for: the list's when
	// it stands there, else the first with somebody on duty, else the first there is. Any
	// ready player may; the server and the native rules decide.
	using Sector = FullEngineCoopClientMapTeam::Sector;
	bool tacticalAvailable(const CoopSession::CoopCampaignStatus* status, const CoopSession::CoopCampaignGroups* groups,
		const CoopSession::CoopCampaignTeam* team, Sector sector, bool enabled, bool pending) noexcept
	{
		return entrance(status, groups, team, sector, enabled, pending) != nullptr;
	}
	std::optional<CoopSession::CoopCampaignActionRequest> tactical(const CoopSession::CoopCampaignStatus* status,
		const CoopSession::CoopCampaignGroups* groups, const CoopSession::CoopCampaignTeam* team, Sector sector,
		bool enabled, bool pending) noexcept
	{
		const auto* const group = entrance(status, groups, team, sector, enabled, pending);
		if (!group) return {};
		CoopSession::CoopCampaignActionRequest request;
		request.action = CoopSession::CoopCampaignAction::EnterSector;
		request.group = group->id;
		request.destinationX = group->x;
		request.destinationY = group->y;
		return request;
	}

	// Without a choice, as after connecting again: the first real squad, before patients and the dead.
	static StrategicGroupId firstSquad(const CoopSession::CoopCampaignGroups& groups) noexcept
	{
		for (std::size_t index = 0; index < groups.groupCount && index < groups.groups.size(); ++index)
			if (FullEngineCoopClientSquadOnDuty(groups, groups.groups[index])) return groups.groups[index].id;
		return groups.groupCount ? groups.groups[0].id : StrategicGroupId{};
	}
	const CoopSession::CoopCampaignGroup* selectedGroup(const CoopSession::CoopCampaignGroups& groups) const noexcept
	{
		if (!selected_.valid() || groups.groupCount > groups.groups.size()) return nullptr;
		for (std::size_t index = 0; index < groups.groupCount; ++index)
			if (groups.groups[index].id == selected_) return &groups.groups[index];
		return nullptr;
	}
	StrategicGroupId selected() const noexcept { return selected_; }
	// The team list's selection (S2a): the squad of the merc chosen in the list
	// (by a click or stock's Left and Right arrows). Assignments go through
	// stock's assignment menu on the list (S2c-S2e).
	void select(StrategicGroupId group) noexcept { selected_ = group; }

private:
	const CoopSession::CoopCampaignGroup* entrance(const CoopSession::CoopCampaignStatus* status,
		const CoopSession::CoopCampaignGroups* groups, const CoopSession::CoopCampaignTeam* team, Sector sector,
		bool enabled, bool pending) noexcept
	{
		synchronize(status, groups, enabled, pending);
		if (!enabled_ || status->arrival.decision || !groupsRevision_ || !sector.valid()) return nullptr;
		if (team && team->sessionEpoch != session_) team = nullptr;
		const CoopSession::CoopCampaignGroup* first = nullptr;
		bool firstOnDuty = false;
		for (std::size_t index = 0; index < groups->groupCount && index < groups->groups.size(); ++index)
		{
			const auto& group = groups->groups[index];
			if (group.x != sector.x || group.y != sector.y || group.z != sector.z ||
				!FullEngineCoopClientGroupOpensSector(*groups, group, team)) continue;
			if (group.id == selected_) return &group;
			const bool onDuty = group.vehicle || FullEngineCoopClientSquadOnDuty(*groups, group);
			if (first && (firstOnDuty || !onDuty)) continue;
			first = &group;
			firstOnDuty = onDuty;
		}
		return first;
	}

	StrategicGroupId selected_{};
	std::uint64_t session_ = 0, groupsRevision_ = 0;
	bool enabled_ = false;
};

inline const wchar_t* FullEngineCoopClientCampaignActionOutcomeText(CoopSession::CoopCampaignActionOutcome outcome) noexcept
{
	using Outcome = CoopSession::CoopCampaignActionOutcome;
	switch (outcome)
	{
		case Outcome::Applied: return L"Applied by the server.";
		case Outcome::NotReady: return L"Campaign synchronization is required.";
		case Outcome::Unauthorized: return L"This player cannot submit this campaign action.";
		case Outcome::Stale: return L"Campaign state changed. Review the current group or arrival and choose again.";
		case Outcome::Unavailable: return L"This action is unavailable in the current campaign state.";
		case Outcome::NativeRejected: return L"The squad cannot perform this action right now; review its state.";
		case Outcome::Unsupported: return L"This encounter or travel option is not supported yet.";
		case Outcome::Failed: return L"The server could not complete this action. Check the server log.";
	}
	return L"Unknown campaign-action result.";
}

// The words for an order in a sector that the server turned down: to leave it,
// to bandage everyone or to hand a merc over. Null when it was carried out, for
// an order that is answered in a place of its own, and for a refused bandage
// whose reason stock's own box names (NoteAutoBandageRefusal).
inline const wchar_t* FullEngineCoopClientSectorOrderRefusalText(const CoopSession::CoopCampaignActionResult& result) noexcept
{
	using Action = CoopSession::CoopCampaignAction;
	using Outcome = CoopSession::CoopCampaignActionOutcome;
	// The server's own numbers: DedicatedCoopExitGridCode::NotAtEdge, and
	// handOverMerc's answer when nobody else plays in this sector.
	constexpr std::uint16_t NotAtEdge = 11, NobodyToHandTo = 3;
	const Action action = result.request.action;
	const bool leaves = action == Action::ReturnToMap || action == Action::TakeExitGrid || action == Action::ExitSector ||
		action == Action::RetreatFromSector;
	if ((!leaves && action != Action::HandOverMerc && action != Action::AutoBandage) || result.outcome == Outcome::Applied)
		return nullptr;
	if (result.outcome == Outcome::NativeRejected)
	{
		if (action == Action::HandOverMerc)
			return result.nativeDetail == NobodyToHandTo ? L"There is no other player in this sector." :
				L"That merc cannot be handed over right now.";
		if (action == Action::AutoBandage) return result.nativeDetail == 0 ? L"That is not possible right now." : nullptr;
		if ((action == Action::ExitSector || action == Action::RetreatFromSector) && result.nativeDetail == NotAtEdge)
			return L"Bring everyone in the squad who can walk to that edge first.";
	}
	if (result.outcome == Outcome::Unavailable) return L"That is not possible right now.";
	return FullEngineCoopClientCampaignActionOutcomeText(result.outcome);
}

// The words under the strategic map while no squad is selected there: the
// record has not come yet, or it came and nobody is in the country.
inline const wchar_t* FullEngineCoopClientNoSquadText(const CoopSession::CoopCampaignGroups* groups) noexcept
{
	return groups != nullptr && groups->available && groups->groupCount == 0
		? L"None of your mercs is in the country. Hire with the Laptop button, or run time until new ones land."
		: L"Waiting for the server's list of your squads...";
}
#endif
