#ifndef JA2_FULL_ENGINE_COOP_CLIENT_RETURN_TO_MAP_INPUT_H
#define JA2_FULL_ENGINE_COOP_CLIENT_RETURN_TO_MAP_INPUT_H

#include <Multiplayer/CoopCampaignAction.h>
#include <array>
#include <optional>

// Leaving a secured sector is a shared, irreversible campaign action: M (stock's
// map key) arms the return to the map, a click on an exit grid (stairs) arms
// taking it for the selected merc's group (11.5), and a click on stock's exit
// arrow at a map edge arms leaving across that edge (1.3); Enter or a second
// click confirms. Key repeat, a stale or replaced secured sector or group,
// another pending campaign request, or any modal decision disarms it.
// Authentication/revisions are filled by Client.
class FullEngineCoopClientReturnToMapInput
{
public:
	enum class Key : unsigned { None, Arm, Confirm, Cancel, ArmExit, ArmEdge, Count };
	void reset() noexcept { *this = {}; }
	static bool available(const CoopSession::CoopCampaignStatus* status,
		const CoopSession::CoopCampaignGroups* groups) noexcept
	{
		return status && groups && CoopSession::ValidCoopCampaignStatus(*status) &&
			CoopSession::ValidCoopCampaignGroups(*groups) && groups->sessionEpoch == status->sessionEpoch &&
			status->phase == CoopSession::CoopCampaignPhase::Tactical && status->securedSector &&
			!status->surrenderOffer && !status->battleNotice.id && !status->meanwhile.id;
	}
	void synchronize(const CoopSession::CoopCampaignStatus* status,
		const CoopSession::CoopCampaignGroups* groups, bool enabled, bool pending) noexcept
	{
		const bool valid = available(status, groups);
		const auto session = valid ? status->sessionEpoch : 0;
		const auto control = valid ? status->timeControlRevision : 0;
		const auto revision = valid ? groups->revision : 0;
		const auto sector = valid ? status->securedSector : 0;
		if (!enabled || pending || session != session_ || control != control_ || revision != groups_ || sector != sector_)
		{
			armed_ = false;
			exitGroup_ = {};
			edgeGroup_ = {};
		}
		session_ = session; control_ = control; groups_ = revision; sector_ = sector;
		enabled_ = enabled && valid && !pending;
	}
	// ArmEdge names the sector across the edge (edgeX, edgeY) and its stock
	// tactical direction (edge), which only the hint shows.
	std::optional<CoopSession::CoopCampaignActionRequest> handle(Key key, bool down, bool up,
		const CoopSession::CoopCampaignStatus* status, const CoopSession::CoopCampaignGroups* groups,
		bool enabled, bool pending, StrategicGroupId selectedGroup = {},
		std::uint8_t edgeX = 0, std::uint8_t edgeY = 0, std::uint8_t edge = 0) noexcept
	{
		synchronize(status, groups, enabled, pending);
		const auto index = static_cast<unsigned>(key);
		if (key == Key::None || index >= held_.size()) return {};
		if (up) { held_[index] = false; return {}; }
		if (!down) return {};
		const bool wasHeld = held_[index]; held_[index] = true;
		if (wasHeld || !enabled_) return {};
		if (key == Key::Cancel) { armed_ = false; exitGroup_ = {}; edgeGroup_ = {}; return {}; }
		if (key == Key::Arm) { armed_ = true; exitGroup_ = {}; edgeGroup_ = {}; return {}; }
		if (key == Key::ArmExit)
		{
			armed_ = false; edgeGroup_ = {};
			exitGroup_ = observedGroup(*groups, selectedGroup) ? selectedGroup : StrategicGroupId{};
			return {};
		}
		if (key == Key::ArmEdge)
		{
			armed_ = false; exitGroup_ = {};
			const bool across = observedEdge(*groups, selectedGroup, edgeX, edgeY);
			edgeGroup_ = across ? selectedGroup : StrategicGroupId{};
			edgeX_ = across ? edgeX : 0; edgeY_ = across ? edgeY : 0; edge_ = across ? edge : 0;
			return {};
		}
		if (key != Key::Confirm) return {};
		CoopSession::CoopCampaignActionRequest request;
		request.decision = sector_;
		if (armed_)
			request.action = CoopSession::CoopCampaignAction::ReturnToMap;
		else if (exitGroup_.valid() && observedGroup(*groups, exitGroup_))
		{
			request.action = CoopSession::CoopCampaignAction::TakeExitGrid;
			request.group = exitGroup_;
		}
		else if (edgeGroup_.valid() && observedEdge(*groups, edgeGroup_, edgeX_, edgeY_))
		{
			request.action = CoopSession::CoopCampaignAction::ExitSector;
			request.group = edgeGroup_;
			request.destinationX = edgeX_; request.destinationY = edgeY_;
		}
		else return {};
		armed_ = false; exitGroup_ = {}; edgeGroup_ = {};
		return request;
	}
	bool armed() const noexcept { return armed_; }
	bool exitArmed() const noexcept { return exitGroup_.valid(); }
	StrategicGroupId exitGroup() const noexcept { return exitGroup_; }
	bool edgeArmed() const noexcept { return edgeGroup_.valid(); }
	std::uint8_t edge() const noexcept { return edgeGroup_.valid() ? edge_ : 0; }
	std::uint8_t edgeX() const noexcept { return edgeGroup_.valid() ? edgeX_ : 0; }
	std::uint8_t edgeY() const noexcept { return edgeGroup_.valid() ? edgeY_ : 0; }
	bool enabled() const noexcept { return enabled_; }
private:
	static bool observedGroup(const CoopSession::CoopCampaignGroups& groups, StrategicGroupId id) noexcept
	{
		if (!id.valid() || groups.groupCount > groups.groups.size()) return false;
		for (std::size_t i = 0; i < groups.groupCount; ++i)
			if (groups.groups[i].id == id) return !groups.groups[i].betweenSectors && !groups.groups[i].vehicle;
		return false;
	}
	// The group on the surface and (x,y) the sector across one edge of its own.
	static bool observedEdge(const CoopSession::CoopCampaignGroups& groups, StrategicGroupId id,
		std::uint8_t x, std::uint8_t y) noexcept
	{
		if (!observedGroup(groups, id) || !CoopSession::ValidCoopCampaignSector(x, y)) return false;
		for (std::size_t i = 0; i < groups.groupCount; ++i)
		{
			const auto& group = groups.groups[i];
			if (group.id != id) continue;
			const int dx = static_cast<int>(x) - group.x, dy = static_cast<int>(y) - group.y;
			return !group.z && (dx == 0) != (dy == 0) && dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1;
		}
		return false;
	}
	std::array<bool, static_cast<unsigned>(Key::Count)> held_{};
	StrategicGroupId exitGroup_{}, edgeGroup_{};
	std::uint8_t edgeX_ = 0, edgeY_ = 0, edge_ = 0;
	std::uint64_t session_ = 0, control_ = 0, groups_ = 0, sector_ = 0;
	bool armed_ = false;
	bool enabled_ = false;
};
#endif
