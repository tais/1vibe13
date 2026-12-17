#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_TRAVEL_REFUSAL_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_TRAVEL_REFUSAL_H

#include <Multiplayer/CoopCampaignGroups.h>
#include <Multiplayer/CoopCampaignTravelRefusal.h>
#include <cstdint>

// Stock's OK box that says why a squad may not travel
// (ReportMapScreenMovementError: "%s is too injured to travel!"). Stock checks
// when the plot starts; here the server checks the order, so the box opens when
// its refusal comes back. One box for each refused order of this player. Box
// state only: the server has decided already, and OK sends nothing.
class FullEngineCoopClientMapTravelRefusal
{
public:
	// `usable`: the map shows and no other box stands on it. A refusal that comes
	// in while it may not be shown is dropped, as is one about a squad that has
	// changed since: its text would name the wrong merc.
	void synchronize(const CoopSession::CoopCampaignActionResult* result,
		const CoopSession::CoopCampaignGroups* groups, bool usable) noexcept
	{
		if (!usable) close();
		if (result == nullptr || (result->request.sessionEpoch == session_ && result->request.requestId == request_))
			return;
		session_ = result->request.sessionEpoch;
		request_ = result->request.requestId;
		told_ = false;
		close();
		const auto refusal = CoopSession::ReadCoopCampaignTravelRefusal(*result);
		if (!usable || !refusal || groups == nullptr || !groups->available || groups->sessionEpoch != session_ ||
			groups->revision != result->groupsRevision) return;
		for (std::size_t index = 0; index < groups->groupCount && index < groups->groups.size(); ++index)
		{
			const auto& squad = groups->groups[index];
			if (squad.id != result->request.group || refusal->member >= squad.memberCount ||
				std::size_t(squad.firstMember) + refusal->member >= groups->members.size()) continue;
			actor_ = groups->members[squad.firstMember + refusal->member].actor;
			sentence_ = refusal->sentence;
			shown_ = told_ = true;
			return;
		}
	}
	bool shown() const noexcept { return shown_; }
	// Whether the box has told the player about this result; otherwise the map's
	// general line about the last order does.
	bool told(const CoopSession::CoopCampaignActionResult& result) const noexcept
	{
		return told_ && result.request.sessionEpoch == session_ && result.request.requestId == request_;
	}
	std::uint8_t sentence() const noexcept { return sentence_; }   // in stock's pMapErrorString
	TacticalEntityId actor() const noexcept { return actor_; }     // the merc it is about
	void close() noexcept { shown_ = false; }

private:
	bool shown_ = false, told_ = false;
	std::uint8_t sentence_ = 0;
	TacticalEntityId actor_{};
	std::uint64_t session_ = 0, request_ = 0;
};

#endif
