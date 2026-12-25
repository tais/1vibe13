#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_ETA_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_ETA_H

#include "FullEngineCoopClientMapPlot.h"

#include <Multiplayer/CoopCampaignTravelPreview.h>

#include <array>
#include <cstddef>
#include <cstdint>

// Stock's ETA box while a squad's route is plotted (map E1; mapscreen.cpp:
// DisplayGroundEta, GetGroundTravelTimeOfCharacter, PlotTemporaryPaths and
// DisplayThePotentialPathForCurrentDestinationCharacterForMapScreenInterface):
// - after the mouse reaches a new sector the box reads 0 until stock's
//   MIN_WAIT_TIME_FOR_TEMP_PATH (200 ms) has passed, then the route's time;
// - over the squad's own sector there is no route: 0;
// - with the mouse off the map the last route and time stay;
// - while confirming, the route ends at the plotted destination whatever the
//   mouse does;
// - the way the plot has already counts too, and the new part starts at its end.
// The time depends on the squad's load, traits and backgrounds, which the
// client has not got. So once the wait is over the client asks the server,
// which plans the real squad's route with the travel order's own planner, and
// shows the answer for the route it asked about: its minutes and its sectors.
// A new groups or team record for the same route asks again (stock recomputes
// every frame), at most every 200 ms; the last answer stays shown meanwhile.
// A request that gets no answer is asked again after a second. Pure, so it is
// unit-tested without the renderer or the network.
class FullEngineCoopClientMapEta
{
public:
	using Sector = FullEngineCoopClientMapPlot::Sector;
	using Outcome = CoopSession::CoopCampaignTravelPreviewOutcome;
	// Stock's MIN_WAIT_TIME_FOR_TEMP_PATH (Map Screen Interface Map.h); stock
	// draws the route once more than this has passed.
	static constexpr std::uint64_t WaitMs = 200;
	// The shortest time between two requests for the same route.
	static constexpr std::uint64_t SpacingMs = 200;
	// A request without an answer by then is asked again.
	static constexpr std::uint64_t OverdueMs = 1000;
	static constexpr std::size_t RouteCapacity = CoopSession::MaximumCoopCampaignTravelPreviewSectors;

	// One frame of the map: the plot and the records the route depends on.
	struct Frame
	{
		std::uint64_t nowMs = 0;
		std::uint64_t sessionEpoch = 0;
		std::uint64_t groupsRevision = 0, teamRevision = 0;
		bool plotting = false;
		StrategicGroupId group{};
		// The end of the way the plot has already and its minutes; none: the squad's own place.
		Sector start{};
		std::uint32_t wayMinutes = 0;
		// The plot's route end (FullEngineCoopClientMapPlot::routeEnd): the
		// destination while confirming, else the sector under the mouse;
		// invalid over the squad's own sector and with the mouse off the map.
		Sector end{};
		// The mouse is not over the map.
		bool offMap = false;
	};

	// Takes the frame and the newest answer the client holds (zeroed when
	// there is none). Returns true with `ask` naming the group and the
	// destination when a request should be sent now; the caller sends it and
	// reports it with asked().
	bool update(const Frame& frame, const CoopSession::CoopCampaignTravelPreviewResult& answer,
		CoopSession::CoopCampaignTravelPreviewRequest& ask) noexcept
	{
		ask = {};
		if (!frame.plotting || !frame.sessionEpoch || !frame.group.valid())
		{
			*this = FullEngineCoopClientMapEta{};
			return false;
		}
		// Off the map nothing new is plotted: the last route and time stay.
		const bool frozen = frame.offMap && !frame.end.valid() && plotting_ && session_ == frame.sessionEpoch &&
			group_ == frame.group && start_ == frame.start;
		if (!frozen && (!plotting_ || session_ != frame.sessionEpoch || group_ != frame.group || start_ != frame.start ||
			end_ != frame.end))
		{
			*this = FullEngineCoopClientMapEta{};
			plotting_ = true;
			session_ = frame.sessionEpoch;
			group_ = frame.group;
			start_ = frame.start;
			end_ = frame.end;
			started_ = frame.nowMs;
		}
		way_ = frame.wayMinutes;
		take(answer);
		if (!end_.valid()) return false;
		if (!waited_)
		{
			// Stock's wait only runs with the mouse on the map.
			if (frozen || frame.nowMs - started_ <= WaitMs) return false;
			waited_ = true;
		}
		if (askedId_)
		{
			if (frame.nowMs - askedAt_ < OverdueMs) return false;
		}
		else if (everAsked_ && (frame.nowMs - askedAt_ < SpacingMs ||
			(askedGroups_ == frame.groupsRevision && askedTeam_ == frame.teamRevision)))
			return false;
		ask.group = group_;
		ask.destinationX = end_.x;
		ask.destinationY = end_.y;
		ask.fromX = start_.x;
		ask.fromY = start_.y;
		return true;
	}

	// The request update() asked for was sent, with this id and these records.
	void asked(std::uint64_t requestId, std::uint64_t groupsRevision, std::uint64_t teamRevision,
		std::uint64_t nowMs) noexcept
	{
		if (!plotting_ || !requestId) return;
		askedId_ = requestId;
		askedAt_ = nowMs;
		askedGroups_ = groupsRevision;
		askedTeam_ = teamRevision;
		everAsked_ = true;
	}

	bool plotting() const noexcept { return plotting_; }
	// Where the shown route ends; it stays while the mouse is off the map.
	Sector end() const noexcept { return end_; }
	// What the box reads: the plot's way and the answered route's minutes once the wait is over.
	std::uint32_t minutes() const noexcept { return plotting_ ? way_ + (routeKnown() ? minutes_ : 0) : 0; }
	// The server's route for the shown end is known (drawn instead of the client's estimate).
	bool routeKnown() const noexcept
	{
		return plotting_ && end_.valid() && waited_ && answered_ && outcome_ == Outcome::Planned && routeCount_ > 1;
	}
	const std::array<Sector, RouteCapacity>& route() const noexcept { return route_; }
	std::size_t routeCount() const noexcept { return routeKnown() ? routeCount_ : 0; }
	bool pending() const noexcept { return askedId_ != 0; }
	bool answered() const noexcept { return answered_; }
	// The last answer's outcome for the shown end; 0 before one.
	std::uint8_t outcome() const noexcept { return answered_ ? static_cast<std::uint8_t>(outcome_) : 0; }
	// The minutes of each leg of the known route (route()[i] from route()[i - 1]).
	const std::array<std::uint32_t, RouteCapacity>& legMinutes() const noexcept { return legs_; }

private:
	// The answer to the request in flight, for exactly the shown route.
	void take(const CoopSession::CoopCampaignTravelPreviewResult& answer) noexcept
	{
		const auto& request = answer.request;
		if (!askedId_ || request.requestId != askedId_ || request.sessionEpoch != session_ || request.group != group_ ||
			request.destinationX != end_.x || request.destinationY != end_.y || request.fromX != start_.x ||
			request.fromY != start_.y ||
			!CoopSession::ValidCoopCampaignTravelPreviewResult(answer))
			return;
		askedId_ = 0;
		// A stale answer names records the client did not plot on: the last
		// answer stays, and the next record asks again.
		if (answer.outcome == Outcome::Stale) return;
		answered_ = true;
		outcome_ = answer.outcome;
		minutes_ = answer.outcome == Outcome::Planned ? answer.totalMinutes : 0;
		route_ = {};
		legs_ = {};
		routeCount_ = 0;
		if (answer.outcome != Outcome::Planned) return;
		for (std::size_t index = 0; index < answer.sectorCount && index < route_.size(); ++index)
		{
			route_[index] = {answer.sectors[index].x, answer.sectors[index].y};
			legs_[index] = answer.sectors[index].minutesFromPrevious;
		}
		routeCount_ = answer.sectorCount;
	}

	bool plotting_ = false;
	std::uint64_t session_ = 0;
	StrategicGroupId group_{};
	Sector start_{}, end_{};
	std::uint32_t way_ = 0;
	std::uint64_t started_ = 0;
	bool waited_ = false;
	std::uint64_t askedId_ = 0, askedAt_ = 0, askedGroups_ = 0, askedTeam_ = 0;
	bool everAsked_ = false;
	bool answered_ = false;
	Outcome outcome_ = Outcome::Unavailable;
	std::uint32_t minutes_ = 0;
	std::array<Sector, RouteCapacity> route_{};
	std::array<std::uint32_t, RouteCapacity> legs_{};
	std::size_t routeCount_ = 0;
};

#endif
