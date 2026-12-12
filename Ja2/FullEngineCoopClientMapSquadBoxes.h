#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_SQUAD_BOXES_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_SQUAD_BOXES_H

#include "FullEngineCoopClientMapTeam.h"

#include <Multiplayer/CoopCampaignTeam.h>

#include <array>
#include <cstddef>
#include <cstdint>

// Stock's squad boxes on the strategic map (ShowTeamAndVehicles, Map Screen
// Interface Map.cpp), from the replicated team (F2). Per sector stock draws
// ShowOnDutyTeam's yellow boxes, then ShowAssignedTeam's dull yellow ones,
// then ShowVehicles' white ones. Each kind draws a 10x box per ten, then a
// box per one, and the places run on across the three kinds; DrawMapBoxIcon
// draws nothing from place 30 on. Pure, so stock's rules are unit-tested
// without the renderer.
class FullEngineCoopClientMapSquadBoxes
{
public:
	using Member = CoopSession::CoopCampaignTeamMember;
	using Team = FullEngineCoopClientMapTeam;
	enum class Kind : std::uint8_t { OnDuty, Assigned, Vehicle, Count };
	static constexpr std::size_t Kinds = static_cast<std::size_t>(Kind::Count);
	// MERC_ICONS_PER_LINE * ROWS_PER_SECTOR.
	static constexpr std::size_t Places = 30;
	// Stock's map sectors are 1..16 on both axes; a sector's index is x + Stride * y.
	static constexpr std::size_t Stride = 18, Sectors = Stride * Stride;
	// Stock's HELICOPTER vehicle type (Tactical/Vehicles.h); the renderer checks it.
	static constexpr std::uint8_t HelicopterType = 163;

	struct Counts
	{
		std::array<std::uint16_t, Kinds> kinds{};
	};
	using Map = std::array<Counts, Sectors>;
	using Frames = std::array<std::uint16_t, Places>;

	// The icon frames in guiCHARICONS (the defines in Map Screen Interface
	// Map.cpp): SMALL_YELLOW_BOX, SMALL_DULL_YELLOW_BOX, SMALL_WHITE_BOX and
	// their 10x boxes.
	static constexpr std::uint16_t frame(Kind kind, bool ten) noexcept
	{
		return kind == Kind::OnDuty ? (ten ? 12 : 0) : kind == Kind::Assigned ? (ten ? 13 : 2) : (ten ? 14 : 4);
	}
	// The kind a frame draws.
	static constexpr Kind kindOf(std::uint16_t frame) noexcept
	{
		return frame == 0 || frame == 12 ? Kind::OnDuty : frame == 2 || frame == 13 ? Kind::Assigned : Kind::Vehicle;
	}

	// ShowOnDutyTeam: a merc in a squad (an assignment below ON_DUTY) or
	// riding a vehicle that is not the helicopter; not a vehicle itself;
	// alive; not between sectors (stock asks the merc's group); on the level
	// shown.
	static bool onDuty(const Member& member, std::uint8_t level) noexcept
	{
		return !member.vehicleActor && member.z == level &&
			(member.assignment < Team::OnDuty ||
				(member.assignment == Team::Vehicle && member.vehicleType != HelicopterType)) &&
			member.life > 0 && !member.betweenSectors;
	}

	// ShowAssignedTeam: a merc on an assignment from ON_DUTY on, but not in a
	// vehicle, in transit, a prisoner, on a mini event or in rebel command;
	// not a vehicle itself; alive; not between sectors; on the level shown,
	// or a spy (concealed or gathering intel) 10 levels below it, where stock
	// keeps a spy.
	static bool assigned(const Member& member, std::uint8_t level) noexcept
	{
		const bool spy = member.assignment == Team::Concealed || member.assignment == Team::GatherIntel;
		return !member.vehicleActor &&
			(member.z == level || (spy && member.z == static_cast<std::uint8_t>(level + 10))) &&
			member.assignment >= Team::OnDuty && member.assignment != Team::Vehicle &&
			member.assignment != Team::InTransit && member.assignment != Team::Pow &&
			member.assignment != Team::MiniEvent && member.assignment != Team::RebelCommand &&
			member.life > 0 && !member.betweenSectors;
	}

	// ShowVehicles: one of the team's vehicles, not between sectors, on the
	// level shown. Stock goes through the vehicles and counts those with a
	// soldier on the player's team; the helicopter has no soldier, so it is
	// never a team member here either.
	static bool vehicle(const Member& member, std::uint8_t level) noexcept
	{
		return member.vehicleActor && member.z == level && !member.betweenSectors;
	}

	// Every sector's counts of the three kinds, for the level shown.
	static void count(const CoopSession::CoopCampaignTeam& team, std::uint8_t level, Map& map) noexcept
	{
		map = {};
		if (!team.available) return;
		for (std::size_t index = 0; index < team.memberCount && index < team.members.size(); ++index)
		{
			const Member& member = team.members[index];
			if (member.x < 1 || member.x > 16 || member.y < 1 || member.y > 16) continue;
			auto& kinds = map[member.x + Stride * member.y].kinds;
			if (onDuty(member, level)) ++kinds[static_cast<std::size_t>(Kind::OnDuty)];
			else if (assigned(member, level)) ++kinds[static_cast<std::size_t>(Kind::Assigned)];
			else if (vehicle(member, level)) ++kinds[static_cast<std::size_t>(Kind::Vehicle)];
		}
	}

	// The frames stock draws for one sector, in its order, up to place 30.
	// Returns how many.
	static std::size_t frames(const Counts& counts, Frames& out) noexcept
	{
		std::size_t used = 0;
		for (std::size_t index = 0; index < Kinds; ++index)
		{
			const auto kind = static_cast<Kind>(index);
			const unsigned count = counts.kinds[index];
			for (unsigned ten = 0; ten < count / 10 && used < Places; ++ten) out[used++] = frame(kind, true);
			for (unsigned one = 0; one < count % 10 && used < Places; ++one) out[used++] = frame(kind, false);
		}
		return used;
	}
};

#endif
