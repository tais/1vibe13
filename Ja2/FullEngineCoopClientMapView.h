#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_VIEW_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_VIEW_H

#include "FullEngineCoopClientMapTime.h"

#include <Multiplayer/CoopCampaignAction.h>
#include <Multiplayer/CoopCampaignMap.h>
#include <Multiplayer/CoopCampaignStatus.h>
#include <Multiplayer/CoopCampaignTeam.h>

#include <cstddef>
#include <cstdint>
#include <optional>

// What the player wanted on the map of a won sector; it goes out once everybody has left
// that sector.
struct FullEngineCoopClientMapWish
{
	enum class Kind : std::uint8_t { Order, Time, Laptop };
	Kind kind = Kind::Laptop;
	CoopSession::CoopCampaignActionRequest order{};
	FullEngineCoopClientMapTime::Control control = FullEngineCoopClientMapTime::Control::Toggle;
};

// Stock's map screen while a sector stays loaded (m, the Map button): one player looks
// at the map, the sector and the other players go on. The map's records come with a
// sector loaded too, so opening it asks nobody. What the campaign can only do with no
// sector loaded is asked first in a sector that is won, since everybody then leaves it,
// and has to wait during a battle. Where the player clicks on a battle, or on the time
// controls during one, stock shows its small battle panel ("BATTLE IN PROGRESS").
class FullEngineCoopClientMapView
{
public:
	struct Sector
	{
		std::uint8_t x = 0, y = 0, z = 0;
		friend bool operator==(const Sector& a, const Sector& b) noexcept { return a.x == b.x && a.y == b.y && a.z == b.z; }
	};
	using Wish = FullEngineCoopClientMapWish;
	// How long a wish waits for the map before it is forgotten.
	static constexpr std::uint64_t WishMs = 60000;

	// A sector is loaded and nobody has to answer anything in it.
	static bool available(const CoopSession::CoopCampaignStatus& status) noexcept
	{
		return CoopSession::ValidCoopCampaignStatus(status) && status.phase == CoopSession::CoopCampaignPhase::Tactical &&
			!status.surrenderOffer && !status.battleNotice.id && !status.meanwhile.id && !status.npcQuestion && !status.autoBandage;
	}
	bool show(const CoopSession::CoopCampaignStatus& status, std::uint64_t world, Sector sector) noexcept
	{
		if (!world || !CoopSession::ValidCoopCampaignSector(sector.x, sector.y) || !available(status)) return false;
		open_ = true;
		panel_ = false;
		battle_ = !status.securedSector;
		world_ = world;
		session_ = status.sessionEpoch;
		sector_ = sector;
		return true;
	}
	void hide() noexcept { open_ = panel_ = false; }
	// Every frame. The view stays while the sector is left and ends with it; `world` is 0
	// while the client waits for a new picture of the sector.
	void synchronize(const CoopSession::CoopCampaignStatus* status, std::uint64_t world) noexcept
	{
		if (!open_) return;
		using Phase = CoopSession::CoopCampaignPhase;
		if (!status || status->sessionEpoch != session_ || (world && world != world_) ||
			(status->phase != Phase::Tactical && status->phase != Phase::Transition))
		{
			hide();
			return;
		}
		if (status->phase == Phase::Tactical) battle_ = !status->securedSector;
		if (!battle_) panel_ = false;
	}

	bool open() const noexcept { return open_; }
	// The loaded sector is not won.
	bool battle() const noexcept { return open_ && battle_; }
	Sector sector() const noexcept { return sector_; }
	bool here(std::uint8_t x, std::uint8_t y) const noexcept { return open_ && sector_.x == x && sector_.y == y; }

	// Stock's small battle panel (InitPreBattleInterface(NULL, FALSE)).
	bool panel() const noexcept { return open_ && panel_; }
	void openPanel() noexcept { panel_ = open_ && battle_; }
	void closePanel() noexcept { panel_ = false; }

	// The campaign as the map's own rules read it, which ask for a campaign with no sector
	// loaded: for this player's screen alone, the server still judges every order. The small
	// panel stands where a prepared battle's does, so it stands in as one here, with the
	// counts the player may know.
	void asMap(CoopSession::CoopCampaignStatus& status, const CoopSession::CoopCampaignTeam* team,
		const CoopSession::CoopCampaignMap* map) const noexcept
	{
		using namespace CoopSession;
		if (!open_ || status.meanwhile.id ||
			(status.phase != CoopCampaignPhase::Tactical && status.phase != CoopCampaignPhase::Transition)) return;
		status.phase = CoopCampaignPhase::Strategic;
		status.securedSector = 0;
		status.surrenderOffer = 0;
		status.battleNotice = {};
		status.npcQuestion = status.interruptUnanswered = status.autoBandage = status.pauseLocked = false;
		if (!panel_) return;
		status.gamePaused = status.pauseLocked = true;
		status.compressionActive = false;
		auto& arrival = status.arrival;
		arrival = {};
		arrival.decision = PanelDecision;
		arrival.kind = CoopCampaignArrivalKind::Battle;
		arrival.stage = CoopCampaignArrivalStage::Prepared;
		arrival.x = sector_.x; arrival.y = sector_.y; arrival.z = sector_.z;
		arrival.pendingCount = 1;
		arrival.nativeEnterSector = true;
		if (team && team->available)
			for (std::size_t index = 0; index < team->memberCount && index < team->members.size(); ++index)
			{
				const auto& member = team->members[index];
				if (!member.life || member.vehicleActor) continue;
				++(fights(member) ? arrival.involvedMercs : arrival.uninvolvedMercs);
			}
		// The team's record is not here yet: the panel then names nobody.
		if (!arrival.involvedMercs) arrival.involvedMercs = 1;
		if (map && map->available && !sector_.z)
		{
			unsigned militia = 0;
			for (const std::uint16_t rank : map->militia[CoopCampaignMapSector(sector_.x, sector_.y)]) militia += rank;
			arrival.militia = static_cast<std::uint8_t>(militia < 255 ? militia : 255);
		}
	}
	// The panel's upper list: the mercs who are in the loaded sector.
	void involve(CoopSession::CoopCampaignTeam& team) const noexcept
	{
		if (!panel()) return;
		for (std::size_t index = 0; index < team.memberCount && index < team.members.size(); ++index)
			team.members[index].involved = fights(team.members[index]);
	}

	// A wish of the player's is asked about ("Go back to the map?"), goes along with the yes,
	// or is forgotten with the no.
	void want(const Wish& wish) noexcept { wish_ = wish; going_ = false; }
	void go(std::uint64_t now) noexcept { going_ = wish_.has_value(); since_ = now; }
	void stay() noexcept { wish_.reset(); going_ = false; }
	bool going() const noexcept { return going_; }
	const std::optional<Wish>& wish() const noexcept { return wish_; }
	// The wish, once: `ready` when the map can take it now.
	std::optional<Wish> take(bool ready, std::uint64_t now) noexcept
	{
		if (!going_) return {};
		if (!ready)
		{
			if (now - since_ > WishMs) stay();
			return {};
		}
		const std::optional<Wish> wish = wish_;
		stay();
		return wish;
	}

private:
	static constexpr std::uint64_t PanelDecision = 1;
	bool fights(const CoopSession::CoopCampaignTeamMember& member) const noexcept
	{
		return !member.betweenSectors && member.x == sector_.x && member.y == sector_.y && member.z == sector_.z;
	}

	bool open_ = false, panel_ = false, battle_ = false, going_ = false;
	std::uint64_t world_ = 0, session_ = 0, since_ = 0;
	Sector sector_{};
	std::optional<Wish> wish_{};
};

#endif
