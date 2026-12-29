#ifndef COOP_CLIENT_MAP_WAYS_H
#define COOP_CLIENT_MAP_WAYS_H

#include "FullEngineCoopClientMapPlot.h"

#include <Multiplayer/CoopCampaignGroups.h>
#include <Multiplayer/CoopRoutes.h>

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

// The right button on a destination takes the way of everybody selected away
// (CancelPathsOfAllSelectedCharacters). An order to the server is about squads in one place,
// and one is on its way at a time: the other squads' ways end here one after the other.
class CoopClientMapWays
{
public:
	// The squads and cars of these mercs that have a way, except the one whose order went out
	// already. Skyrider has orders of his own.
	void end(const CoopSession::CoopCampaignGroups& groups, const std::vector<TacticalEntityId>& mercs, StrategicGroupId gone)
	{
		for (const TacticalEntityId merc : mercs)
		{
			const CoopSession::CoopCampaignGroup* const squad = SquadOf(groups, merc);
			if (squad && squad->destinationX && !(squad->id == gone) && FullEngineCoopClientMapPlot::Routable(groups, *squad) &&
				std::find(squads_.begin(), squads_.end(), squad->id) == squads_.end()) squads_.push_back(squad->id);
		}
	}
	// The next order, from where its squad is by now. False: nothing is left to end.
	bool next(const CoopSession::CoopCampaignGroups& groups, CoopSession::CoopRouteOrder& order)
	{
		for (; !squads_.empty(); sent())
			for (std::size_t at = 0; groups.available && at < groups.groupCount && at < groups.groups.size(); ++at)
			{
				const CoopSession::CoopCampaignGroup& squad = groups.groups[at];
				// It may have arrived in the meantime.
				if (!(squad.id == squads_.front()) || !squad.destinationX) continue;
				order = {};
				order.groups = {squad.id};
				order.from = {squad.x, squad.y};
				order.onTheRoad = squad.betweenSectors;
				return true;
			}
		return false;
	}
	void sent() { if (!squads_.empty()) squads_.erase(squads_.begin()); }
	// One of them sits in the helicopter: Skyrider's way ends after the squads', by an order
	// of his own.
	void endFlight(TacticalEntityId passenger) noexcept { passenger_ = passenger; }
	TacticalEntityId takeFlight() noexcept
	{
		return squads_.empty() ? std::exchange(passenger_, TacticalEntityId{}) : TacticalEntityId{};
	}
	void clear() noexcept { squads_.clear(); passenger_ = {}; }
	bool waiting() const noexcept { return !squads_.empty() || passenger_.valid(); }

private:
	static const CoopSession::CoopCampaignGroup* SquadOf(const CoopSession::CoopCampaignGroups& groups, TacticalEntityId merc) noexcept
	{
		for (std::size_t at = 0; groups.available && at < groups.groupCount && at < groups.groups.size(); ++at)
			for (std::size_t member = groups.groups[at].firstMember; member < std::size_t{groups.groups[at].firstMember} +
				groups.groups[at].memberCount && member < groups.members.size(); ++member)
				if (groups.members[member].actor == merc) return &groups.groups[at];
		return nullptr;
	}
	std::vector<StrategicGroupId> squads_;
	TacticalEntityId passenger_{};
};

#endif
