#ifndef JA2_FULL_ENGINE_COOP_CLIENT_CAMPAIGN_ACTION_INPUT_H
#define JA2_FULL_ENGINE_COOP_CLIENT_CAMPAIGN_ACTION_INPUT_H

#include "FullEngineCoopClientMapPlot.h"

#include <Multiplayer/CoopCampaignAction.h>
#include <Multiplayer/CoopCampaignGroups.h>
#include <Multiplayer/CoopCampaignStatus.h>
#include <optional>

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

	// Stock's Tactical button under the map (S3e), which replaced E and Enter:
	// stock goes to tactical in the selected sector; here the server loads the
	// selected squad's own sector (underground included), for peaceful play or,
	// with enemies there, for the battle. Any ready player may; the server and
	// the native rules decide.
	bool tacticalAvailable(const CoopSession::CoopCampaignStatus* status,
		const CoopSession::CoopCampaignGroups* groups, bool enabled, bool pending) noexcept
	{
		synchronize(status, groups, enabled, pending);
		if (!enabled_ || status->arrival.decision || !groupsRevision_) return false;
		const auto* group = selectedGroup(*groups);
		return group && !group->betweenSectors && !group->vehicle && !group->destinationX;
	}
	std::optional<CoopSession::CoopCampaignActionRequest> tactical(const CoopSession::CoopCampaignStatus* status,
		const CoopSession::CoopCampaignGroups* groups, bool enabled, bool pending) noexcept
	{
		if (!tacticalAvailable(status, groups, enabled, pending)) return {};
		const auto* group = selectedGroup(*groups);
		CoopSession::CoopCampaignActionRequest request;
		request.action = CoopSession::CoopCampaignAction::EnterSector;
		request.group = selected_;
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
	// The team list's selection (S2a): the Tactical button's squad follows the
	// merc chosen in the list (by a click or stock's Left and Right arrows).
	// Assignments go through stock's assignment menu on the list (S2c-S2e).
	void select(StrategicGroupId group) noexcept { selected_ = group; }

private:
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
