#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_PLOT_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_PLOT_H

#include <Multiplayer/CoopCampaignGroups.h>
#include <Multiplayer/CoopCampaignTeam.h>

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
// (mapscreen.cpp: PollLeftButtonInMapView, HandleMapUI, StartConfirmMapMoveMode,
// CheckIfClickOnLastSectorInPath, CancelOrShortenPlottedPath):
// - a left click on a squad's sector starts plotting for that squad (stock
//   also gets there through the team list's destination column or the
//   sector's move box, which this map does not draw yet: with more than one
//   there it takes the selected merc's squad, else the first real squad, and
//   somebody who only lies there as a patient last);
// - while plotting, the route to the sector under the mouse is shown;
// - a left click on another sector plots the route there and asks for a
//   second click ("click again to confirm"; a click elsewhere moves it);
// - a left click on that sector again sends the travel order;
// - a right click or Esc cancels.
// The server plans the route the squad actually takes. Pure, so it is
// unit-tested without the renderer.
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
	enum class Answer : std::uint8_t { None, Started, Plotted, Send, Cancelled };
	struct Click
	{
		Answer answer = Answer::None;
		StrategicGroupId group{};   // with Send: the squad and its destination
		Sector destination{};
	};

	// A squad the map may send: on the surface, on foot or in its vehicle (Skyrider
	// has his own plot, FullEngineCoopClientMapHelicopter.h), standing in its sector
	// with no route yet, or on the road (the squads the server's travel order
	// takes). One on the road goes on from the next sector, may stop there, or turns
	// round there when its own sector is the destination.
	static bool Routable(const CoopSession::CoopCampaignGroups& groups, const CoopSession::CoopCampaignGroup& group) noexcept
	{
		constexpr std::uint8_t Air = 0x10;   // stock's transportation mask
		return group.memberCount > 0 && group.z == 0 &&
			(!group.vehicle || (!(group.transportationMask & Air) && FullEngineCoopClientVehicleCrewed(groups, group))) &&
			(group.betweenSectors ? CoopSession::ValidCoopCampaignSector(group.nextX, group.nextY) : group.destinationX == 0) &&
			CoopSession::ValidCoopCampaignSector(group.x, group.y);
	}

	// The plot ends when the map may not be used, or the squad can no longer
	// be sent from where the plot started (another player sent it, say).
	void synchronize(const CoopSession::CoopCampaignGroups* groups, bool enabled) noexcept
	{
		if (!plotting()) return;
		const auto* squad = enabled && groups != nullptr && groups->available ? find(*groups, group_) : nullptr;
		if (squad == nullptr || !Routable(*groups, *squad) || Sector{squad->x, squad->y} != from_ ||
			squad->betweenSectors != onTheRoad_) cancel();
	}

	Click leftClick(const CoopSession::CoopCampaignGroups* groups, Sector sector, bool enabled,
		StrategicGroupId selected = {}) noexcept
	{
		synchronize(groups, enabled);
		if (!enabled || groups == nullptr || !groups->available || !sector.valid()) return {};
		if (!plotting())
		{
			const CoopSession::CoopCampaignGroup* chosen = nullptr;
			for (std::size_t index = 0; index < groups->groupCount && index < groups->groups.size(); ++index)
			{
				const auto& squad = groups->groups[index];
				if (!Routable(*groups, squad) || Sector{squad.x, squad.y} != sector) continue;
				// The selected squad first, then one that stands there, then one on duty.
				if (chosen == nullptr || squad.id == selected ||
					(chosen->id != selected && !squad.betweenSectors && chosen->betweenSectors) ||
					(chosen->id != selected && squad.betweenSectors == chosen->betweenSectors &&
						FullEngineCoopClientSquadOnDuty(*groups, squad) &&
						!FullEngineCoopClientSquadOnDuty(*groups, *chosen))) chosen = &squad;
			}
			if (chosen == nullptr) return {};
			group_ = chosen->id;
			onTheRoad_ = chosen->betweenSectors;
			from_ = sector;
			destination_ = {};
			return {Answer::Started};
		}
		if (sector == from_ && !onTheRoad_) return {};
		if (sector == destination_)
		{
			const Click order{Answer::Send, group_, destination_};
			cancel();
			return order;
		}
		destination_ = sector;
		return {Answer::Plotted};
	}
	// Stock's team list (S2a, TeamListDestinationRegionBtnCallBack): a click
	// on a merc's destination starts plotting for his squad, if it may travel.
	Answer start(const CoopSession::CoopCampaignGroups* groups, StrategicGroupId group, bool enabled) noexcept
	{
		synchronize(groups, enabled);
		if (!enabled || groups == nullptr || !groups->available) return Answer::None;
		const auto* squad = find(*groups, group);
		if (squad == nullptr || !Routable(*groups, *squad)) return Answer::None;
		group_ = squad->id;
		onTheRoad_ = squad->betweenSectors;
		from_ = {squad->x, squad->y};
		destination_ = {};
		return Answer::Started;
	}
	Answer rightClick() noexcept
	{
		if (!plotting()) return Answer::None;
		cancel();
		return Answer::Cancelled;
	}
	void cancel() noexcept
	{
		group_ = {};
		onTheRoad_ = false;
		from_ = destination_ = {};
	}

	bool plotting() const noexcept { return from_.valid(); }
	bool confirming() const noexcept { return destination_.valid(); }
	StrategicGroupId group() const noexcept { return group_; }
	Sector from() const noexcept { return from_; }
	Sector destination() const noexcept { return destination_; }
	// Where the shown route ends: the plotted destination, else the sector
	// under the mouse (none over the squad's own sector, unless it is on the road).
	Sector routeEnd(Sector hovered) const noexcept
	{
		if (!plotting()) return {};
		if (confirming()) return destination_;
		return hovered.valid() && (hovered != from_ || onTheRoad_) ? hovered : Sector{};
	}

private:
	static const CoopSession::CoopCampaignGroup* find(const CoopSession::CoopCampaignGroups& groups,
		StrategicGroupId id) noexcept
	{
		for (std::size_t index = 0; index < groups.groupCount && index < groups.groups.size(); ++index)
			if (groups.groups[index].id == id) return &groups.groups[index];
		return nullptr;
	}

	StrategicGroupId group_{};
	bool onTheRoad_ = false;
	Sector from_{};
	Sector destination_{};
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
