#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_PLOT_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_PLOT_H

#include <Multiplayer/CoopCampaignGroups.h>
#include <Multiplayer/CoopCampaignTeam.h>
#include <Multiplayer/CoopRoutes.h>

#include <array>
#include <cstddef>
#include <cstdint>

// Whether somebody in the group is in one of stock's squads, not only on an
// assignment (a patient left behind, say) or dead.
inline bool FullEngineCoopClientSquadOnDuty(const CoopSession::CoopCampaignGroups& groups,
	const CoopSession::CoopCampaignGroup& group) noexcept
{
	for (std::size_t member = group.firstMember; member < std::size_t(group.firstMember) + group.memberCount &&
		member < groups.memberCount && member < groups.members.size(); ++member)
		if (groups.members[member].assignment >= 0 && groups.members[member].assignment < int(CoopSession::CoopCampaignSquads)) return true;
	return false;
}

// Whether somebody rides in a vehicle's group: the vehicle itself is a member of
// it too, and an empty one goes nowhere (AnyMovableCharsInOrBetweenThisSector).
inline bool FullEngineCoopClientVehicleCrewed(const CoopSession::CoopCampaignGroups& groups,
	const CoopSession::CoopCampaignGroup& group) noexcept
{
	constexpr std::int8_t Rider = 43;   // stock's VEHICLE assignment
	for (std::size_t member = group.firstMember; member < std::size_t(group.firstMember) + group.memberCount &&
		member < groups.memberCount && member < groups.members.size(); ++member)
		if (groups.members[member].assignment == Rider) return true;
	return false;
}

// Stock's travel plotting on the strategic map, for the co-op client's map
// (mapscreen.cpp: PollLeftButtonInMapView, PollRightButtonInMapView, HandleMapUI,
// StartConfirmMapMoveMode, CheckIfClickOnLastSectorInPath, CancelOrShortenPlottedPath):
// - a plot starts from stock's move box or from the destination column of the team
//   list, with the way the squad has already;
// - while plotting, the route from its end to the sector under the mouse is shown;
// - a left click on another sector adds the way there and asks for a second click
//   ("click again to confirm, or another sector for more waypoints");
// - a left click on the route's last sector sends the route;
// - a right click on the squad's own sector ends its route at once, on a sector of
//   the route it cuts the rest off, and anywhere else it ends the plot, and the squad
//   keeps the route it had; so does Esc.
// The server plans every part of the way (its travel preview) and carries out the
// route. Pure, so it is unit-tested without the renderer.
class FullEngineCoopClientMapPlot
{
public:
	struct Sector
	{
		std::uint8_t x = 0, y = 0;
		bool valid() const noexcept { return CoopSession::ValidCoopCampaignSector(x, y); }
		friend bool operator==(Sector left, Sector right) noexcept { return left.x == right.x && left.y == right.y; }
		friend bool operator!=(Sector left, Sector right) noexcept { return !(left == right); }
	};
	struct Leg { Sector sector{}; std::uint32_t minutes = 0; };
	static constexpr std::size_t MostSectors = CoopSession::MaximumCoopRouteSectors;
	enum class Answer : std::uint8_t { None, Started, Plotted, Send, Cancelled, Shortened, Cleared };
	struct Click
	{
		Answer answer = Answer::None;
		StrategicGroupId group{};   // with Send and Cleared: the squad and where it is
		Sector from{}, destination{};
		bool onTheRoad = false;
		// A squad that stood there without a route goes straight to one place.
		bool simple = false;
		// With Cleared: it had a route, so the server must hear of it. A squad that only
		// walks back to its sector has none any more.
		bool hadRoute = false;
		// The sectors after `from`; two that do not touch leave the way between them to the server.
		std::array<Sector, MostSectors> stops{};
		std::size_t stopCount = 0;
	};

	// A squad the map may send: on the surface, on foot or in its vehicle (Skyrider has his
	// own plot, FullEngineCoopClientMapHelicopter.h). One on the road goes on from the next
	// sector, or turns back to the one it left.
	static bool Routable(const CoopSession::CoopCampaignGroups& groups, const CoopSession::CoopCampaignGroup& group) noexcept
	{
		constexpr std::uint8_t Air = 0x10;   // stock's transportation mask
		return group.memberCount > 0 && group.z == 0 &&
			(!group.vehicle || (!(group.transportationMask & Air) && FullEngineCoopClientVehicleCrewed(groups, group))) &&
			(!group.betweenSectors || CoopSession::ValidCoopCampaignSector(group.nextX, group.nextY)) &&
			CoopSession::ValidCoopCampaignSector(group.x, group.y);
	}

	// The plot ends when the map may not be used, or the squad can no longer
	// be sent from where the plot started (another player sent it, say).
	void synchronize(const CoopSession::CoopCampaignGroups* groups, bool enabled) noexcept
	{
		if (!plotting()) return;
		const auto* squad = enabled && groups != nullptr && groups->available ? find(*groups, group_) : nullptr;
		if (squad == nullptr || !Routable(*groups, *squad) || Sector{squad->x, squad->y} != from() ||
			squad->betweenSectors != onTheRoad_ || (onTheRoad_ && Sector{squad->nextX, squad->nextY} != next_)) cancel();
		else arrival_ = squad->arrivalMinutes;
	}

	// Starts for a squad, if it may travel. `present` is the way it has now (the shared
	// book's page of routes); one that no longer fits the squad is left out.
	Answer start(const CoopSession::CoopCampaignGroups* groups, StrategicGroupId group, bool enabled,
		const CoopSession::CoopRouteSquad* present = nullptr) noexcept
	{
		synchronize(groups, enabled);
		if (!enabled || groups == nullptr || !groups->available) return Answer::None;
		const auto* squad = find(*groups, group);
		if (squad == nullptr || !Routable(*groups, *squad)) return Answer::None;
		cancel();
		group_ = squad->id;
		vehicle_ = squad->vehicle;
		onTheRoad_ = squad->betweenSectors;
		arrival_ = squad->arrivalMinutes;
		way_[0] = {{squad->x, squad->y}, 0};
		count_ = 1;
		if (onTheRoad_) next_ = {squad->nextX, squad->nextY};
		hadRoute_ = squad->destinationX != 0;
		if (present != nullptr && present->group == group_ && present->onTheRoad == onTheRoad_ && present->way.size() > 1 &&
			present->way.size() <= way_.size() && At(present->way[0].sector) == way_[0].sector &&
			(!onTheRoad_ || At(present->way[1].sector) == next_))
		{
			for (std::size_t index = 1; index < present->way.size(); ++index)
				way_[count_++] = {At(present->way[index].sector), present->way[index].minutes};
			hadRoute_ = true;
		}
		else if (onTheRoad_) way_[count_++] = {next_, squad->traverseMinutes};
		return Answer::Started;
	}

	Click leftClick(const CoopSession::CoopCampaignGroups* groups, Sector sector, bool enabled) noexcept
	{
		synchronize(groups, enabled);
		if (!plotting() || !enabled || !sector.valid()) return {};
		if (sector == lastClicked())
		{
			if (!confirms(sector)) return {};
			Click order = click(Answer::Send);
			order.destination = sector;
			order.simple = !hadRoute_ && !onTheRoad_ && clicks_ == 1;
			for (std::size_t index = 1; index < count_; ++index) order.stops[order.stopCount++] = way_[index].sector;
			for (const Sector later : {pending_ ? destination_ : Sector{}, queued_})
				if (later.valid() && order.stopCount + 1 < order.stops.size()) order.stops[order.stopCount++] = later;
			cancel();
			return order;
		}
		if (count_ + 1 >= way_.size()) return {};
		// The way to the sector before is not known yet: this one follows it. A third
		// click takes the second one's place; back on the first one it only drops that.
		if (pending_) queued_ = sector == destination_ ? Sector{} : sector;
		else { destination_ = sector; pending_ = true; }
		plotted_ = true;
		shortened_ = false;
		if (clicks_ < 2) ++clicks_;
		return {Answer::Plotted};
	}
	// The server's way from segmentStart() to the clicked sector, both included, with the
	// minutes of every step: it belongs to the route now.
	void segment(const Sector* route, const std::uint32_t* minutes, std::size_t count) noexcept
	{
		if (!pending_ || route == nullptr || minutes == nullptr || count < 2 || route[0] != end() || route[count - 1] != destination_) return;
		if (count_ + count - 1 > way_.size())
		{
			segmentRefused();
			return;
		}
		for (std::size_t index = 1; index < count; ++index) way_[count_++] = {route[index], minutes[index]};
		next();
	}
	// No way leads there: as in stock, the click did nothing.
	void segmentRefused() noexcept
	{
		if (!pending_) return;
		const bool more = queued_.valid();
		next();
		if (!more) destination_ = plotted_ && count_ > 1 ? end() : Sector{};
		if (!more && count_ < 2) { plotted_ = false; clicks_ = 0; }
	}

	Click rightClick(Sector sector) noexcept
	{
		if (!plotting()) return {};
		if (sector == from())
		{
			// Without a route to take away stock says that it stays as it was.
			Click answer;
			answer.answer = Answer::Cancelled;
			if (hadRoute_ || plotted_) answer = click(Answer::Cleared);
			cancel();
			return answer;
		}
		// ClearStrategicPathListAfterThisSector: the rest of the route goes.
		for (std::size_t index = sector == end() && !pending_ ? 1 : count_; index-- > 1;)
			if (way_[index].sector == sector)
			{
				count_ = index + 1;
				destination_ = sector;
				queued_ = {};
				pending_ = false;
				plotted_ = shortened_ = true;
				clicks_ = 2;
				return click(Answer::Shortened);
			}
		cancel();
		return {Answer::Cancelled};
	}
	void cancel() noexcept { *this = FullEngineCoopClientMapPlot{}; }

	bool plotting() const noexcept { return count_ != 0; }
	// Stock's confirm mode: something was plotted, and the next click may be the last.
	bool confirming() const noexcept { return plotted_; }
	// Stock's "click again to confirm" stands for the clicked sector.
	bool asking() const noexcept { return plotted_ && !shortened_; }
	// A click on the last sector of a route sends it, also of the route the squad has already.
	bool confirms(Sector sector) const noexcept
	{
		return plotting() && sector.valid() && sector == lastClicked() && (pending_ || queued_.valid() || count_ > 1);
	}
	StrategicGroupId group() const noexcept { return group_; }
	// The way is a car's: stock shows its own cursor for it.
	bool drives() const noexcept { return plotting() && vehicle_; }
	bool onTheRoad() const noexcept { return onTheRoad_; }
	// The squad's own sector.
	Sector from() const noexcept { return count_ ? way_[0].sector : Sector{}; }
	// The last clicked sector while confirming.
	Sector destination() const noexcept { return plotted_ ? lastClicked() : Sector{}; }
	// Where a second click confirms: the end of the route the squad would have.
	Sector lastClicked() const noexcept { return queued_.valid() ? queued_ : pending_ ? destination_ : end(); }
	// The route as far as its way is known, the squad's own sector first.
	const std::array<Leg, MostSectors>& way() const noexcept { return way_; }
	std::size_t wayCount() const noexcept { return count_; }
	Sector end() const noexcept { return count_ ? way_[count_ - 1].sector : Sector{}; }
	// Where the way to the next sector starts; none: where the squad itself is.
	Sector segmentStart() const noexcept { return count_ > 1 ? end() : Sector{}; }
	bool pending() const noexcept { return pending_; }
	// How long the known way takes from now on.
	std::uint32_t minutes(std::uint32_t nowMinutes) const noexcept
	{
		std::uint32_t total = 0;
		for (std::size_t index = 1; index < count_; ++index)
			total += index == 1 && onTheRoad_ ? (arrival_ > nowMinutes ? arrival_ - nowMinutes : 0) : way_[index].minutes;
		return total;
	}
	// Where the shown route ends beyond the known way: the clicked destination, else,
	// before the first click, the sector under the mouse.
	Sector routeEnd(Sector hovered) const noexcept
	{
		if (!plotting()) return {};
		if (pending_) return destination_;
		return !plotted_ && hovered.valid() && hovered != end() ? hovered : Sector{};
	}

private:
	static Sector At(CoopSession::CoopRouteSector sector) noexcept { return {sector.x, sector.y}; }
	static const CoopSession::CoopCampaignGroup* find(const CoopSession::CoopCampaignGroups& groups,
		StrategicGroupId id) noexcept
	{
		for (std::size_t index = 0; index < groups.groupCount && index < groups.groups.size(); ++index)
			if (groups.groups[index].id == id) return &groups.groups[index];
		return nullptr;
	}
	Click click(Answer answer) const noexcept
	{
		Click result;
		result.answer = answer;
		result.group = group_;
		result.from = from();
		result.onTheRoad = onTheRoad_;
		result.hadRoute = hadRoute_;
		return result;
	}
	void next() noexcept
	{
		destination_ = queued_.valid() ? queued_ : destination_;
		pending_ = queued_.valid() && queued_ != end();
		queued_ = {};
	}

	StrategicGroupId group_{};
	bool onTheRoad_ = false, vehicle_ = false, hadRoute_ = false, plotted_ = false, pending_ = false, shortened_ = false;
	std::uint8_t clicks_ = 0;
	std::uint32_t arrival_ = 0;
	Sector next_{}, destination_{}, queued_{};
	std::array<Leg, MostSectors> way_{};
	std::size_t count_ = 0;
};

// The sectors a route visits, as stock's strategic indices (x + 18 * y, the
// map's PathSt nodes): the start sector, then one per direction of
// QueryStrategicPathWithoutUi (0 north, 2 east, 4 south, 6 west). Returns the
// count written; 0 for a route that leaves the map or does not fit.
inline std::size_t FullEngineCoopClientRouteIndices(FullEngineCoopClientMapPlot::Sector from,
	const std::uint16_t* directions, std::size_t count, std::uint32_t* out, std::size_t capacity) noexcept
{
	if (!from.valid() || out == nullptr || count + 1 > capacity || (count > 0 && directions == nullptr)) return 0;
	int x = from.x, y = from.y;
	out[0] = static_cast<std::uint32_t>(x + 18 * y);
	for (std::size_t index = 0; index < count; ++index)
	{
		switch (directions[index])
		{
			case 0: --y; break;
			case 2: ++x; break;
			case 4: ++y; break;
			case 6: --x; break;
			default: return 0;
		}
		if (x < 1 || x > 16 || y < 1 || y > 16) return 0;
		out[index + 1] = static_cast<std::uint32_t>(x + 18 * y);
	}
	return count + 1;
}

#endif
