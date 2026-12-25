#ifndef COOP_CLIENT_PANEL_PLAN_H
#define COOP_CLIENT_PANEL_PLAN_H

#include <Engine/Adapters/JA2/TacticalEntity.h>
#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

// What stock's panels show, worked out without any stock code, so a test can ask it.

// One merc of the players' team in this sector.
struct CoopClientPanelMember
{
	TacticalEntityId merc{};
	// Stock's squad number; negative while the merc does something else.
	std::int16_t squad = -1;
	// Controlled by this player.
	bool own = false;
};

struct CoopClientPanelSquad
{
	std::vector<TacticalEntityId> mercs;
};

inline bool CoopClientPanelMemberBefore(const CoopClientPanelMember& a, const CoopClientPanelMember& b) noexcept
{
	return a.merc < b.merc;
}

// The faces of the team panel: the squad the selected merc is in, with a teammate's mercs
// in it, as stock shows one squad. The player's mercs who are in no squad (a medic, a
// guard) stand together after the squads, so that nobody is out of reach. With more than
// fit, the part with the selected one.
inline CoopClientPanelSquad ChooseCoopClientPanelSquad(std::vector<CoopClientPanelMember> team,
	TacticalEntityId selected, std::size_t places)
{
	CoopClientPanelSquad chosen;
	if (places == 0) return chosen;
	std::sort(team.begin(), team.end(), CoopClientPanelMemberBefore);
	std::int16_t squad = -1;
	bool found = false;
	for (const CoopClientPanelMember& member : team)
		if (member.merc == selected)
		{
			squad = member.squad;
			found = true;
		}
	// Nobody is selected yet: the squad of the first merc of this player.
	for (std::size_t index = 0; !found && index < team.size(); ++index)
		if (team[index].own)
		{
			squad = team[index].squad;
			found = true;
		}
	std::size_t at = 0;
	for (const CoopClientPanelMember& member : team)
	{
		if (member.squad != squad || (squad < 0 && !member.own)) continue;
		if (member.merc == selected) at = chosen.mercs.size();
		chosen.mercs.push_back(member.merc);
	}
	const std::size_t first = at / places * places;
	chosen.mercs.erase(chosen.mercs.begin(), chosen.mercs.begin() + static_cast<std::ptrdiff_t>(first));
	if (chosen.mercs.size() > places) chosen.mercs.resize(places);
	return chosen;
}

// The squad button: this player's first merc in the squad that comes after the selected
// merc's; after the last squad the mercs who are in none, then the lowest again. Invalid
// when there is nobody else to go to.
inline TacticalEntityId NextCoopClientPanelSquadMerc(std::vector<CoopClientPanelMember> team, TacticalEntityId selected)
{
	std::sort(team.begin(), team.end(), CoopClientPanelMemberBefore);
	// "In no squad" comes last.
	const auto place = [](const CoopClientPanelMember& member) { return static_cast<std::uint16_t>(member.squad); };
	int now = -1;
	for (const CoopClientPanelMember& member : team)
		if (member.merc == selected) now = place(member);
	const CoopClientPanelMember* after = nullptr;
	const CoopClientPanelMember* lowest = nullptr;
	for (const CoopClientPanelMember& member : team)
	{
		if (!member.own || place(member) == now) continue;
		if (lowest == nullptr || place(member) < place(*lowest)) lowest = &member;
		if (place(member) > now && (after == nullptr || place(member) < place(*after))) after = &member;
	}
	return after != nullptr ? after->merc : lowest != nullptr ? lowest->merc : TacticalEntityId{};
}

// The bar at the top of the screen.
enum class CoopClientTurnBar : std::uint8_t
{
	None,          // real time: stock shows no bar
	Keep,          // the server works something out: the bar that is there stays
	Players,       // the players' turn
	Interrupt,     // one of this player's mercs may act
	TeamInterrupt, // a teammate's merc may act, this player waits
	Others         // enemies, creatures, militia or civilians
};

struct CoopClientPanelTurn
{
	bool turnBased = false;
	bool inCombat = false;
	// During an interrupt stock darkens everybody who may not act.
	bool interrupted = false;
	std::uint8_t team = 0;
	CoopClientTurnBar bar = CoopClientTurnBar::None;

	bool operator==(const CoopClientPanelTurn& other) const noexcept
	{
		return turnBased == other.turnBased && inCombat == other.inCombat && interrupted == other.interrupted &&
			team == other.team && bar == other.bar;
	}
	bool operator!=(const CoopClientPanelTurn& other) const noexcept { return !(*this == other); }
};

inline CoopClientPanelTurn ReadCoopClientPanelTurn(const TacticalTurnSnapshot& turn, bool ownMayAct) noexcept
{
	CoopClientPanelTurn read;
	if (!turn.turnBased) return read;
	read.turnBased = true;
	read.inCombat = turn.inCombat;
	if (turn.interruptPhase == TacticalInterruptPhase::Active)
	{
		// The interrupt of a player's merc: the players' team acts, whose turn it was.
		read.interrupted = true;
		read.bar = ownMayAct ? CoopClientTurnBar::Interrupt : CoopClientTurnBar::TeamInterrupt;
		return read;
	}
	read.team = turn.activeTeam;
	read.bar = turn.activeTeam != 0 ? CoopClientTurnBar::Others
		: turn.interruptPhase == TacticalInterruptPhase::Resolving ? CoopClientTurnBar::Keep
		: CoopClientTurnBar::Players;
	return read;
}

// What the panel shows of one merc out of the picture of the battle. The sheet and the
// items tell of their own changes.
struct CoopClientPanelFace
{
	TacticalEntityId merc{};
	std::int16_t actionPoints = 0, life = 0, maximumLife = 0, breath = 0, maximumBreath = 0, bleeding = 0;
	TacticalStance stance = TacticalStance::Unknown;
	std::uint8_t weaponMode = 0, helpers = 0;
	bool stealth = false, mayAct = false;
	TacticalActorLoadoutSnapshot loadout;

	bool operator==(const CoopClientPanelFace& other) const noexcept
	{
		return merc == other.merc && actionPoints == other.actionPoints && life == other.life &&
			maximumLife == other.maximumLife && breath == other.breath && maximumBreath == other.maximumBreath &&
			bleeding == other.bleeding && stance == other.stance && weaponMode == other.weaponMode &&
			helpers == other.helpers && stealth == other.stealth && mayAct == other.mayAct && loadout == other.loadout;
	}
	bool operator!=(const CoopClientPanelFace& other) const noexcept { return !(*this == other); }
};

inline CoopClientPanelFace ReadCoopClientPanelFace(const TacticalActorSnapshot& actor)
{
	CoopClientPanelFace face;
	face.merc = actor.id;
	face.actionPoints = actor.actionPoints;
	face.life = actor.life;
	face.maximumLife = actor.maximumLife;
	face.breath = actor.breath;
	face.maximumBreath = actor.maximumBreath;
	face.bleeding = actor.bleeding;
	face.stance = actor.stance;
	face.weaponMode = actor.weaponMode;
	face.helpers = actor.medicalService.receivingCount;
	face.stealth = actor.stealth;
	face.mayAct = actor.interruptActionEligible;
	face.loadout = actor.loadout;
	return face;
}

// The panel stays in the frame between two looks at it. Everything it was drawn from, so
// that a difference, and nothing else, draws it again.
struct CoopClientPanelPicture
{
	std::uint64_t world = 0;
	TacticalEntityId selected{};
	TacticalEntityId merc{};
	CoopClientPanelTurn turn{};
	std::vector<CoopClientPanelFace> faces;
	std::uint16_t heldSlot = 65535;
	std::uint8_t cursor = 0;
	std::int8_t level = 0;

	bool operator==(const CoopClientPanelPicture& other) const noexcept
	{
		return world == other.world && selected == other.selected && merc == other.merc && turn == other.turn &&
			faces == other.faces && heldSlot == other.heldSlot && cursor == other.cursor && level == other.level;
	}
	bool operator!=(const CoopClientPanelPicture& other) const noexcept { return !(*this == other); }
};

#endif
