#ifndef JA2_FULL_ENGINE_COOP_CLIENT_RETURN_TO_MAP_INPUT_H
#define JA2_FULL_ENGINE_COOP_CLIENT_RETURN_TO_MAP_INPUT_H

#include <Multiplayer/CoopCampaignAction.h>
#include <array>
#include <optional>

// Leaving a secured sector is a shared, irreversible campaign action: M (stock's
// map key) arms the return to the map, a click on an exit grid (stairs) arms
// taking it for the selected merc's group (11.5), and a click on stock's exit
// arrow at a map edge arms leaving across that edge (1.3), and stock's Alt+A
// arms auto-bandage (5.6, stock's "Apply first aid automatically?"); Enter or
// a second click confirms. While auto-bandage runs only its stop (stock's Esc)
// is offered, as stock masks the rest. Key repeat, a replaced secured
// sector or a group that changed, another pending campaign request, or any modal decision
// disarms it. Authentication/revisions are filled by Client.
// In a battle (`battle`: its world, while the squad may walk out of it) only
// the exit arrow at a map edge arms, for the retreat.
class FullEngineCoopClientReturnToMapInput
{
public:
	enum class Key : unsigned { None, Arm, Confirm, Cancel, ArmExit, ArmEdge, ArmBandage, StopBandage, Count };
	void reset() noexcept { *this = {}; }
	// A loaded sector with nothing asked in it.
	static bool inASector(const CoopSession::CoopCampaignStatus* status,
		const CoopSession::CoopCampaignGroups* groups) noexcept
	{
		return status && groups && CoopSession::ValidCoopCampaignStatus(*status) &&
			CoopSession::ValidCoopCampaignGroups(*groups) && groups->sessionEpoch == status->sessionEpoch &&
			status->phase == CoopSession::CoopCampaignPhase::Tactical &&
			!status->surrenderOffer && !status->battleNotice.id && !status->meanwhile.id && !status->npcQuestion;
	}
	// The sector is won.
	static bool available(const CoopSession::CoopCampaignStatus* status,
		const CoopSession::CoopCampaignGroups* groups) noexcept
	{
		return inASector(status, groups) && status->securedSector;
	}
	// The sector is not won yet: its battle, and nothing asked in it.
	static bool retreatAvailable(const CoopSession::CoopCampaignStatus* status,
		const CoopSession::CoopCampaignGroups* groups, std::uint64_t battle) noexcept
	{
		return battle && inASector(status, groups) && !status->securedSector;
	}
	// M or Alt+A pressed (not held) in a sector that is not won: handle() does
	// nothing with it, so the player has to be told. Ask before handle().
	bool refusedBeforeWon(Key key, const CoopSession::CoopCampaignStatus& status) const noexcept
	{
		return (key == Key::Arm || key == Key::ArmBandage) && !held_[static_cast<unsigned>(key)] &&
			CoopSession::ValidCoopCampaignStatus(status) &&
			status.phase == CoopSession::CoopCampaignPhase::Tactical && !status.securedSector &&
			!status.surrenderOffer && !status.battleNotice.id && !status.meanwhile.id && !status.npcQuestion;
	}
	void synchronize(const CoopSession::CoopCampaignStatus* status,
		const CoopSession::CoopCampaignGroups* groups, bool enabled, bool pending, std::uint64_t battle = 0) noexcept
	{
		const bool retreats = retreatAvailable(status, groups, battle);
		const bool valid = retreats || available(status, groups);
		const auto session = valid ? status->sessionEpoch : 0;
		const std::uint64_t sector = retreats ? battle : valid ? status->securedSector : 0;
		if (!enabled || pending || session != session_ || retreats != retreats_ || sector != sector_ ||
			(valid && status->autoBandage))
		{
			armed_ = false;
			exitGroup_ = {};
			edgeGroup_ = {};
			bandageArmed_ = false;
		}
		// What the box asks about. A teammate who hands over a merc, or another
		// squad that arrives somewhere, leaves the question as it was.
		if (exitGroup_.valid() && !observedGroup(*groups, exitGroup_)) exitGroup_ = {};
		if (edgeGroup_.valid() && !observedEdge(*groups, edgeGroup_, edgeX_, edgeY_, retreats)) edgeGroup_ = {};
		session_ = session; sector_ = sector; retreats_ = retreats;
		enabled_ = enabled && valid && !pending;
	}
	// ArmEdge names the sector across the edge (edgeX, edgeY) and its stock
	// tactical direction (edge), which only the hint shows.
	std::optional<CoopSession::CoopCampaignActionRequest> handle(Key key, bool down, bool up,
		const CoopSession::CoopCampaignStatus* status, const CoopSession::CoopCampaignGroups* groups,
		bool enabled, bool pending, StrategicGroupId selectedGroup = {},
		std::uint8_t edgeX = 0, std::uint8_t edgeY = 0, std::uint8_t edge = 0, std::uint64_t battle = 0) noexcept
	{
		synchronize(status, groups, enabled, pending, battle);
		const auto index = static_cast<unsigned>(key);
		if (key == Key::None || index >= held_.size()) return {};
		if (up) { held_[index] = false; return {}; }
		if (!down) return {};
		const bool wasHeld = held_[index]; held_[index] = true;
		if (wasHeld || !enabled_) return {};
		if (key == Key::Cancel) { armed_ = false; exitGroup_ = {}; edgeGroup_ = {}; bandageArmed_ = false; return {}; }
		if (retreats_ && key != Key::ArmEdge && key != Key::Confirm) return {};
		if (key == Key::StopBandage)
		{
			if (!status->autoBandage) return {};
			CoopSession::CoopCampaignActionRequest request;
			request.action = CoopSession::CoopCampaignAction::StopAutoBandage;
			request.decision = sector_;
			return request;
		}
		// Stock masks every other input while auto-bandage runs.
		if (status->autoBandage) return {};
		if (key == Key::Arm) { armed_ = true; exitGroup_ = {}; edgeGroup_ = {}; bandageArmed_ = false; return {}; }
		if (key == Key::ArmBandage)
		{
			armed_ = false; exitGroup_ = {}; edgeGroup_ = {}; bandageArmed_ = true;
			return {};
		}
		if (key == Key::ArmExit)
		{
			armed_ = false; edgeGroup_ = {}; bandageArmed_ = false;
			exitGroup_ = observedGroup(*groups, selectedGroup) ? selectedGroup : StrategicGroupId{};
			return {};
		}
		if (key == Key::ArmEdge)
		{
			armed_ = false; exitGroup_ = {}; bandageArmed_ = false;
			const bool across = observedEdge(*groups, selectedGroup, edgeX, edgeY, retreats_);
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
		else if (edgeGroup_.valid() && observedEdge(*groups, edgeGroup_, edgeX_, edgeY_, retreats_))
		{
			request.action = retreats_ ? CoopSession::CoopCampaignAction::RetreatFromSector
				: CoopSession::CoopCampaignAction::ExitSector;
			request.group = edgeGroup_;
			request.destinationX = edgeX_; request.destinationY = edgeY_;
		}
		else if (bandageArmed_)
			request.action = CoopSession::CoopCampaignAction::AutoBandage;
		else return {};
		armed_ = false; exitGroup_ = {}; edgeGroup_ = {}; bandageArmed_ = false;
		return request;
	}
	bool bandageArmed() const noexcept { return bandageArmed_; }
	bool armed() const noexcept { return armed_; }
	bool exitArmed() const noexcept { return exitGroup_.valid(); }
	StrategicGroupId exitGroup() const noexcept { return exitGroup_; }
	bool edgeArmed() const noexcept { return edgeGroup_.valid(); }
	std::uint8_t edge() const noexcept { return edgeGroup_.valid() ? edge_ : 0; }
	std::uint8_t edgeX() const noexcept { return edgeGroup_.valid() ? edgeX_ : 0; }
	std::uint8_t edgeY() const noexcept { return edgeGroup_.valid() ? edgeY_ : 0; }
	bool enabled() const noexcept { return enabled_; }
	bool retreats() const noexcept { return retreats_; }
private:
	static bool observedGroup(const CoopSession::CoopCampaignGroups& groups, StrategicGroupId id) noexcept
	{
		if (!id.valid() || groups.groupCount > groups.groups.size()) return false;
		for (std::size_t i = 0; i < groups.groupCount; ++i)
			if (groups.groups[i].id == id) return !groups.groups[i].betweenSectors && !groups.groups[i].vehicle;
		return false;
	}
	// (x,y) is the sector across one edge of the group's own, on the same level (the
	// way to a creature lair). Only out of a battle there is no way underground yet.
	static bool observedEdge(const CoopSession::CoopCampaignGroups& groups, StrategicGroupId id,
		std::uint8_t x, std::uint8_t y, bool retreats) noexcept
	{
		if (!observedGroup(groups, id) || !CoopSession::ValidCoopCampaignSector(x, y)) return false;
		for (std::size_t i = 0; i < groups.groupCount; ++i)
		{
			const auto& group = groups.groups[i];
			if (group.id != id) continue;
			const int dx = static_cast<int>(x) - group.x, dy = static_cast<int>(y) - group.y;
			return !(retreats && group.z) && (dx == 0) != (dy == 0) && dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1;
		}
		return false;
	}
	std::array<bool, static_cast<unsigned>(Key::Count)> held_{};
	StrategicGroupId exitGroup_{}, edgeGroup_{};
	std::uint8_t edgeX_ = 0, edgeY_ = 0, edge_ = 0;
	std::uint64_t session_ = 0, sector_ = 0;
	bool armed_ = false;
	bool bandageArmed_ = false;
	bool enabled_ = false;
	bool retreats_ = false;
};
#endif
