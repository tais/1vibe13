#ifndef MULTIPLAYER_COOP_SECTOR_EXIT_H
#define MULTIPLAYER_COOP_SECTOR_EXIT_H

#include "CoopBook.h"

#include <Engine/Adapters/JA2/TacticalEntity.h>

#include <cstdint>

// Leaving a sector through stock's Exiting Sector menu (Strategic Exit GUI.cpp), in the
// shared book. Two orders: Ask, before the menu opens, whether the merc may leave there;
// the answer carries what stock's menu is built from, or why not. Then Leave, the menu's
// OK. The server asks the game again for each of them.
namespace CoopSession
{
inline constexpr std::uint16_t CoopSectorExitAskOrder = CoopBookOrderKind(CoopBookChapter::SectorExit, 0);
inline constexpr std::uint16_t CoopSectorExitLeaveOrder = CoopBookOrderKind(CoopBookChapter::SectorExit, 1);

// Across an edge of the map, as stock's strategic moves count them, or through an exit
// grid (stairs, a trapdoor, a tunnel).
enum class CoopSectorExitWay : std::uint8_t { North = 0, East, South, West, Grid };

struct CoopSectorExitOrder
{
	// The world the player looks at (its generation): never a later one.
	std::uint64_t world = 0;
	TacticalEntityId merc{};
	CoopSectorExitWay way = CoopSectorExitWay::North;
	std::int32_t tile = -1; // the exit grid's; -1 at an edge
	// The menu's choices, for Leave only.
	bool whole = false; // all mercs in the squad
	bool load = false;  // go to the next sector (or to the map) at once

	friend bool operator==(const CoopSectorExitOrder& a, const CoopSectorExitOrder& b) noexcept
	{
		return a.world == b.world && a.merc == b.merc && a.way == b.way && a.tile == b.tile &&
			a.whole == b.whole && a.load == b.load;
	}
};

inline void WriteCoopSectorExitOrder(const CoopSectorExitOrder& order, bool leave, CoopBookWriter& out)
{
	out.u64(order.world);
	out.u16(order.merc.slot);
	out.u32(order.merc.incarnation);
	out.u8(static_cast<std::uint8_t>(order.way));
	out.i32(order.tile);
	if (!leave) return;
	out.flag(order.whole);
	out.flag(order.load);
}

inline bool ReadCoopSectorExitOrder(const std::vector<std::uint8_t>& bytes, bool leave, CoopSectorExitOrder& out)
{
	CoopBookReader in(bytes);
	CoopSectorExitOrder order;
	order.world = in.u64();
	order.merc.slot = in.u16();
	order.merc.incarnation = in.u32();
	const std::uint8_t way = in.u8();
	order.tile = in.i32();
	if (leave)
	{
		order.whole = in.flag();
		order.load = in.flag();
	}
	if (!in.done() || !order.world || !order.merc.valid() || way > static_cast<std::uint8_t>(CoopSectorExitWay::Grid)) return false;
	order.way = static_cast<CoopSectorExitWay>(way);
	if ((order.way == CoopSectorExitWay::Grid) != (order.tile >= 0) || order.tile < -1) return false;
	out = order;
	return true;
}

// Why nobody leaves; the client says it in stock's words of its own language.
enum class CoopSectorExitRefusal : std::uint8_t
{
	None = 0,
	TooFar,        // the merc is too far away
	Impassable,    // not across this side of the sector
	Robot,         // nobody controls the robot
	Escorted,      // somebody escorted does not leave alone
	Isolates,      // the merc cannot leave the one they escort
	IsolatesMany,
	TurnMode,      // no exit grids in turn-based combat (an option)
	NotNow,        // another player's turn, or a fight just began
	Leaving,       // somebody is on the way out already
	Vehicle,       // cannot be left this way in a vehicle
	NoSquad,       // no free squad for whoever leaves alone
	MilitiaFight,  // the last ones cannot leave militia behind this way
	Unavailable,   // the merc cannot leave as they are
	Count
};

// A refusal's `detail`: the reason, and which of stock's two sentences fits the merc.
inline constexpr std::uint32_t CoopSectorExitRefusalFemale = 0x100;
inline std::uint32_t PackCoopSectorExitRefusal(CoopSectorExitRefusal why, bool female) noexcept
{
	return static_cast<std::uint32_t>(why) | (female ? CoopSectorExitRefusalFemale : 0u);
}
inline bool UnpackCoopSectorExitRefusal(std::uint32_t value, CoopSectorExitRefusal& why, bool& female) noexcept
{
	const std::uint32_t reason = value & ~CoopSectorExitRefusalFemale;
	if (!reason || reason >= static_cast<std::uint32_t>(CoopSectorExitRefusal::Count)) return false;
	why = static_cast<CoopSectorExitRefusal>(reason);
	female = (value & CoopSectorExitRefusalFemale) != 0;
	return true;
}

// What stock's menu is built from (InternalInitSectorExitMenu).
struct CoopSectorExitFacts
{
	bool squad = false;     // everybody in the squad is near enough
	bool instant = false;   // five minutes or less: the next sector is loaded
	bool vehicle = false;   // the merc sits in a vehicle
	bool combat = false;    // a fight is on, and the merc is not the only one in the sector
	bool others = false;    // conscious mercs of other squads are in the sector
	bool escorted = false;  // the merc is one who is escorted
	bool alone = false;     // no other merc in the squad (those they escort do not count)
	std::uint8_t escorts = 0; // how many the squad escorts: none, one, or 2 for more
	bool company = false;   // the squad has more than one member
	bool female = false;
	bool enemies = false;
	bool militia = false;   // militia here, on the surface
	bool robot = false;     // nobody controls the squad's robot

	friend bool operator==(const CoopSectorExitFacts& a, const CoopSectorExitFacts& b) noexcept
	{
		return a.squad == b.squad && a.instant == b.instant && a.vehicle == b.vehicle && a.combat == b.combat &&
			a.others == b.others && a.escorted == b.escorted && a.alone == b.alone && a.escorts == b.escorts &&
			a.company == b.company && a.female == b.female && a.enemies == b.enemies && a.militia == b.militia &&
			a.robot == b.robot;
	}
};

// In an answer's `detail`: the facts when the merc may leave, the reason when not.
inline std::uint32_t PackCoopSectorExitFacts(const CoopSectorExitFacts& facts) noexcept
{
	const bool flags[] = {facts.squad, facts.instant, facts.vehicle, facts.combat, facts.others, facts.escorted, facts.alone,
		facts.company, facts.female, facts.enemies, facts.militia, facts.robot};
	std::uint32_t value = 0, bit = 0;
	for (const bool flag : flags) value |= (flag ? 1u : 0u) << bit++;
	return value | ((facts.escorts > 2 ? 2u : facts.escorts) << bit);
}

inline bool UnpackCoopSectorExitFacts(std::uint32_t value, CoopSectorExitFacts& out) noexcept
{
	CoopSectorExitFacts facts;
	bool* const flags[] = {&facts.squad, &facts.instant, &facts.vehicle, &facts.combat, &facts.others, &facts.escorted,
		&facts.alone, &facts.company, &facts.female, &facts.enemies, &facts.militia, &facts.robot};
	std::uint32_t bit = 0;
	for (bool* const flag : flags) *flag = ((value >> bit++) & 1u) != 0;
	const std::uint32_t escorts = value >> bit;
	if (escorts > 2) return false;
	facts.escorts = static_cast<std::uint8_t>(escorts);
	out = facts;
	return true;
}

// Stock's menu itself: InternalInitSectorExitMenu's start, SingleMoveAction,
// AllMoveAction and the check box, and the help text each line shows. The server plays
// the same choices again before it lets anybody go.
class CoopSectorExitMenu
{
public:
	enum class Help : std::uint8_t
	{
		None, LoadAdjacent, GoToMap, MustLoadAdjacent, MustGoToMap, CannotLeaveHostile, // the check box
		WillSeparate, MustBeEscorted, CannotIsolate, CannotIsolateMany,                 // the selected merc
		MovesSquad, MustBeTogether, UncontrolledRobot                                   // all mercs in the squad
	};

	void open(const CoopSectorExitFacts& facts) noexcept
	{
		*this = CoopSectorExitMenu{};
		facts_ = facts;
		(facts.squad ? whole_ : single_) = true;
		bool all = facts.squad;
		wholeOff_ = !facts.squad;
		if (facts.vehicle)
		{
			singleOff_ = all = whole_ = true;
			single_ = wholeOff_ = false;
		}
		loadOff_ = facts.combat;
		load_ = all;
		if (facts.escorted)
		{
			all = all || facts.company;
			singleOff_ = true;
		}
		else if (facts.alone) all = singleOff_ = true;
		if (facts.enemies)
		{
			if (facts.others || facts.militia || !all) { loadOff_ = true; load_ = false; }
		}
		if (!facts.others && all) loadOff_ = true;
	}

	void chooseSingle() noexcept
	{
		if (singleOff_) return;
		if (facts_.others) load_ = false;
		else if (facts_.enemies) { loadOff_ = true; load_ = false; }
		else loadOff_ = false;
		single_ = true; whole_ = false;
	}

	void chooseWhole() noexcept
	{
		if (wholeOff_) return;
		if (!facts_.others) loadOff_ = load_ = true;
		single_ = false; whole_ = true;
	}

	void toggleLoad() noexcept { if (!loadOff_) load_ = !load_; }

	bool single() const noexcept { return single_; }
	bool whole() const noexcept { return whole_; }
	bool load() const noexcept { return load_; }
	bool singleEnabled() const noexcept { return !singleOff_; }
	bool wholeEnabled() const noexcept { return !wholeOff_; }
	bool loadEnabled() const noexcept { return !loadOff_; }
	// The check box names the next sector, or the map when that is too far away.
	bool instant() const noexcept { return facts_.instant; }
	const CoopSectorExitFacts& facts() const noexcept { return facts_; }

	Help loadHelp() const noexcept
	{
		if (!loadOff_) return facts_.instant ? Help::LoadAdjacent : Help::GoToMap;
		if (facts_.others && facts_.instant && facts_.enemies) return Help::CannotLeaveHostile;
		return facts_.instant ? Help::MustLoadAdjacent : Help::MustGoToMap;
	}
	Help singleHelp() const noexcept
	{
		if (!singleOff_) return Help::WillSeparate;
		if (facts_.escorted) return facts_.company ? Help::MustBeEscorted : Help::None;
		return !facts_.escorts || !facts_.alone ? Help::None : facts_.escorts > 1 ? Help::CannotIsolateMany : Help::CannotIsolate;
	}
	Help wholeHelp() const noexcept
	{
		return !wholeOff_ ? Help::MovesSquad : facts_.robot ? Help::UncontrolledRobot : Help::MustBeTogether;
	}

	// Whether stock's menu offers the choice: the server's own look.
	static bool offers(const CoopSectorExitFacts& facts, bool whole) noexcept
	{
		CoopSectorExitMenu menu;
		menu.open(facts);
		return whole ? menu.wholeEnabled() : menu.singleEnabled();
	}

private:
	CoopSectorExitFacts facts_{};
	bool single_ = false, whole_ = false, load_ = false;
	bool singleOff_ = false, wholeOff_ = false, loadOff_ = false;
};
}

#endif
