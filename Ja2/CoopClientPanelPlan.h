#ifndef COOP_CLIENT_PANEL_PLAN_H
#define COOP_CLIENT_PANEL_PLAN_H

#include <Engine/Adapters/JA2/TacticalEntity.h>
#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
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
	// On their feet, and not one who only watches while others have an interrupt: stock's
	// keys lead to them.
	bool ready = true;
	// Alive. The arrows of stock's merc panel stop at the unconscious too, but not at
	// somebody the squad escorts nor at a robot: they have no such panel.
	bool alive = true;
	bool regular = true;
	// The place Ctrl and an arrow key gave them; negative goes by the number of the merc.
	std::int32_t place = -1;
};

struct CoopClientPanelSquad
{
	std::vector<TacticalEntityId> mercs;
};

inline std::int32_t CoopClientPanelPlace(const CoopClientPanelMember& member) noexcept
{
	return member.place >= 0 ? member.place : static_cast<std::int32_t>(member.merc.slot);
}

inline bool CoopClientPanelMemberBefore(const CoopClientPanelMember& a, const CoopClientPanelMember& b) noexcept
{
	const std::int32_t left = CoopClientPanelPlace(a), right = CoopClientPanelPlace(b);
	return left != right ? left < right : a.merc < b.merc;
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

// Stock's FindNextActiveSquad: this player's first merc in the squad that comes after the
// selected merc's; after the last squad the mercs who are in none, then the lowest again.
// Invalid when there is nobody else to go to.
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
		if (!member.own || !member.ready || place(member) == now) continue;
		if (lowest == nullptr || place(member) < place(*lowest)) lowest = &member;
		if (place(member) > now && (after == nullptr || place(member) < place(*after))) after = &member;
	}
	return after != nullptr ? after->merc : lowest != nullptr ? lowest->merc : TacticalEntityId{};
}

// Stock's Space and wheel down (FindNextMercInTeamPanel): the next merc of the squad who can
// act; after the last of them the next squad, with stock's option for it, else the first
// again. Invalid when nobody else can.
inline TacticalEntityId NextCoopClientPanelMerc(std::vector<CoopClientPanelMember> team, TacticalEntityId selected, bool nextSquad)
{
	std::sort(team.begin(), team.end(), CoopClientPanelMemberBefore);
	const auto at = std::find_if(team.begin(), team.end(),
		[&](const CoopClientPanelMember& member) { return member.merc == selected; });
	if (at == team.end()) return NextCoopClientPanelSquadMerc(std::move(team), selected);
	const auto next = [&](const CoopClientPanelMember& member) {
		return member.squad == at->squad && member.own && member.ready;
	};
	const auto after = std::find_if(at + 1, team.end(), next);
	if (after != team.end()) return after->merc;
	if (nextSquad)
	{
		const TacticalEntityId other = NextCoopClientPanelSquadMerc(team, selected);
		if (other.valid()) return other;
	}
	const auto before = std::find_if(team.begin(), at, next);
	return before != at ? before->merc : TacticalEntityId{};
}

// The arrows of stock's merc panel, and the wheel up (FindPrevActiveAndAliveMerc): round the
// squad by the numbers of the mercs. Invalid when the merc is the only one.
inline TacticalEntityId StepCoopClientPanelMerc(const std::vector<CoopClientPanelMember>& team, TacticalEntityId selected, bool forward)
{
	const CoopClientPanelMember* now = nullptr;
	for (const CoopClientPanelMember& member : team)
		if (member.merc == selected) now = &member;
	if (now == nullptr) return {};
	const CoopClientPanelMember* nearest = nullptr;
	const CoopClientPanelMember* farthest = nullptr;
	const auto nearer = [&](const CoopClientPanelMember& a, const CoopClientPanelMember& b) {
		return forward ? a.merc < b.merc : b.merc < a.merc;
	};
	for (const CoopClientPanelMember& member : team)
	{
		if (!member.own || !member.alive || !member.regular || member.squad != now->squad || member.merc == selected) continue;
		if (nearer(*now, member) && (nearest == nullptr || nearer(member, *nearest))) nearest = &member;
		if (farthest == nullptr || nearer(member, *farthest)) farthest = &member;
	}
	return nearest != nullptr ? nearest->merc : farthest != nullptr ? farthest->merc : TacticalEntityId{};
}

// The rows of stock's squad list: the squads here that a merc of this player is in.
inline std::vector<std::int16_t> CoopClientPanelSquadsHere(const std::vector<CoopClientPanelMember>& team, bool ready = false)
{
	std::vector<std::int16_t> squads;
	for (const CoopClientPanelMember& member : team)
		if (member.own && member.alive && (member.ready || !ready) && member.squad >= 0) squads.push_back(member.squad);
	std::sort(squads.begin(), squads.end());
	squads.erase(std::unique(squads.begin(), squads.end()), squads.end());
	return squads;
}

// Who leads a squad that is chosen by its number: its first merc who can act, else nobody.
inline TacticalEntityId FirstCoopClientPanelMerc(std::vector<CoopClientPanelMember> team, std::int16_t squad)
{
	std::sort(team.begin(), team.end(), CoopClientPanelMemberBefore);
	for (const CoopClientPanelMember& member : team)
		if (member.own && member.ready && member.squad == squad) return member.merc;
	return {};
}

// Stock's 1 to 9 and 0: the squads here with somebody who can act, counted from the lowest
// (ChangeCurrentSquad). Invalid when there are not so many.
inline TacticalEntityId CoopClientPanelSquadByKey(const std::vector<CoopClientPanelMember>& team, std::size_t key)
{
	const std::vector<std::int16_t> squads = CoopClientPanelSquadsHere(team, true);
	return key < squads.size() ? FirstCoopClientPanelMerc(team, squads[key]) : TacticalEntityId{};
}

// What a click on a face and the keys for it do (HandleLocateSelectMerc). `rings`: stock's
// circles stand round the merc already.
enum class CoopClientMercPick : std::uint8_t { Point, Glide, Select };
struct CoopClientMercPickAsked
{
	bool selected = false, standing = true, alt = false, rings = false;
	// F1 to F10 select at once.
	bool always = false;
	// Stock's option for the way of Jagged Alliance 1: a first click only points.
	bool oldWay = false;
};
inline CoopClientMercPick PickCoopClientMerc(const CoopClientMercPickAsked& asked) noexcept
{
	if (!asked.standing) return CoopClientMercPick::Point;
	if (asked.alt) return asked.oldWay ? CoopClientMercPick::Select : CoopClientMercPick::Point;
	if (asked.selected) return CoopClientMercPick::Glide;
	return asked.oldWay && !asked.rings && !asked.always ? CoopClientMercPick::Point : CoopClientMercPick::Select;
}

// A click on the number of enemies a merc sees goes to the next of them (CycleVisibleEnemies).
inline TacticalEntityId NextCoopClientSeenPerson(std::vector<TacticalEntityId> seen, TacticalEntityId last)
{
	if (seen.empty()) return {};
	std::sort(seen.begin(), seen.end());
	for (const TacticalEntityId person : seen)
		if (last.valid() && last < person) return person;
	return seen.front();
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
	// Of whom, how many, and whether the merc of the panel is too far away for it.
	TacticalEntityId holder{};
	std::uint8_t heldCount = 0, heldObject = 255;
	bool outOfReach = false;
	std::uint8_t cursor = 0;
	std::int8_t level = 0;
	// The game is paused, the buttons are shut off, the squad list stands for the radar.
	bool paused = false, covered = false, squadList = false;
	// Whose face says that they can go on.
	TacticalEntityId goesOn{};

	bool operator==(const CoopClientPanelPicture& other) const noexcept
	{
		return world == other.world && selected == other.selected && merc == other.merc && turn == other.turn &&
			faces == other.faces && heldSlot == other.heldSlot && holder == other.holder && heldCount == other.heldCount &&
			heldObject == other.heldObject && outOfReach == other.outOfReach && cursor == other.cursor && level == other.level &&
			paused == other.paused && covered == other.covered && squadList == other.squadList && goesOn == other.goesOn;
	}
	bool operator!=(const CoopClientPanelPicture& other) const noexcept { return !(*this == other); }
};

#endif
