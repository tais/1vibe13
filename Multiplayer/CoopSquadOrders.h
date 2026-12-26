#ifndef MULTIPLAYER_COOP_SQUAD_ORDERS_H
#define MULTIPLAYER_COOP_SQUAD_ORDERS_H

#include "CoopBook.h"

#include <Engine/Adapters/JA2/TacticalEntity.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// The chapter SquadOrders of the shared book (CoopBook.h): one order for several mercs,
// two mercs who exchange places, stock's militia menu, going into turns and back, and the
// pause in a loaded sector.
namespace CoopSession
{
namespace CoopSquadOrder
{
inline constexpr std::uint16_t Group = CoopBookOrderKind(CoopBookChapter::SquadOrders, 0);
inline constexpr std::uint16_t Exchange = CoopBookOrderKind(CoopBookChapter::SquadOrders, 1);
inline constexpr std::uint16_t MilitiaAsk = CoopBookOrderKind(CoopBookChapter::SquadOrders, 2);
inline constexpr std::uint16_t Militia = CoopBookOrderKind(CoopBookChapter::SquadOrders, 3);
inline constexpr std::uint16_t TurnMode = CoopBookOrderKind(CoopBookChapter::SquadOrders, 4);
inline constexpr std::uint16_t Pause = CoopBookOrderKind(CoopBookChapter::SquadOrders, 5);
inline constexpr std::uint16_t EndTurnQuietly = CoopBookOrderKind(CoopBookChapter::SquadOrders, 6);
}
namespace CoopSquadPage
{
inline constexpr std::uint8_t Pause = 0;
inline constexpr std::uint8_t Result = 1;
}

inline constexpr std::size_t MaximumCoopGroupMercs = 128;
inline constexpr std::size_t MaximumCoopPauseName = 32;

enum class CoopGroupAction : std::uint8_t { Move = 1, Look = 2, Stance = 3, Stealth = 4, Stop = 5, Reload = 6 };

// What `mode` means for each action.
namespace CoopGroupMode
{
// Move: any of these.
inline constexpr std::uint8_t Run = 1;
inline constexpr std::uint8_t Formation = 2;     // they keep their places to each other
inline constexpr std::uint8_t LeaveSleepers = 4; // stock's move of the whole squad wakes nobody
// Stance: one of these.
inline constexpr std::uint8_t Stand = 0;
inline constexpr std::uint8_t Crouch = 1;
inline constexpr std::uint8_t Prone = 2;
// Stealth: each merc the other way, or all alike (Alt+Z: off when anybody sneaks).
inline constexpr std::uint8_t Each = 0;
inline constexpr std::uint8_t Alike = 1;
}

struct CoopGroupOrder
{
	CoopGroupAction action = CoopGroupAction::Stop;
	std::uint8_t mode = 0;
	std::int8_t level = 0;
	std::int32_t tile = -1;
	// The first is the selected merc: they get the tile itself.
	std::vector<TacticalEntityId> mercs;
};

inline void WriteCoopSquadMerc(CoopBookWriter& to, const TacticalEntityId& merc)
{
	to.u16(merc.slot);
	to.u32(merc.incarnation);
}
inline TacticalEntityId ReadCoopSquadMerc(CoopBookReader& from)
{
	TacticalEntityId merc;
	merc.slot = from.u16();
	merc.incarnation = from.u32();
	return merc;
}

inline bool ValidCoopGroupOrder(const CoopGroupOrder& order)
{
	if (order.mercs.empty() || order.mercs.size() > MaximumCoopGroupMercs || order.level < 0 || order.level > 1) return false;
	for (std::size_t i = 0; i < order.mercs.size(); ++i)
		if (!order.mercs[i].valid() || std::find(order.mercs.begin(), order.mercs.begin() + static_cast<std::ptrdiff_t>(i),
			order.mercs[i]) != order.mercs.begin() + static_cast<std::ptrdiff_t>(i)) return false;
	switch (order.action)
	{
		case CoopGroupAction::Move:
			return order.tile >= 0 &&
				order.mode <= (CoopGroupMode::Run | CoopGroupMode::Formation | CoopGroupMode::LeaveSleepers);
		case CoopGroupAction::Look: return order.tile >= 0 && order.mode == 0;
		case CoopGroupAction::Stance: return order.mode <= CoopGroupMode::Prone;
		case CoopGroupAction::Stealth: return order.mode <= CoopGroupMode::Alike;
		case CoopGroupAction::Stop:
		case CoopGroupAction::Reload: return order.mode == 0;
	}
	return false;
}

inline void WriteCoopGroupOrder(CoopBookWriter& to, const CoopGroupOrder& order)
{
	to.u8(static_cast<std::uint8_t>(order.action));
	to.u8(order.mode);
	to.i8(order.level);
	to.i32(order.tile);
	to.u16(static_cast<std::uint16_t>(order.mercs.size()));
	for (const auto& merc : order.mercs) WriteCoopSquadMerc(to, merc);
}
inline bool ReadCoopGroupOrder(const std::vector<std::uint8_t>& bytes, CoopGroupOrder& output)
{
	CoopBookReader from(bytes);
	CoopGroupOrder order;
	order.action = static_cast<CoopGroupAction>(from.u8());
	order.mode = from.u8();
	order.level = from.i8();
	order.tile = from.i32();
	const std::size_t count = from.count(6);
	if (count > MaximumCoopGroupMercs) return false;
	for (std::size_t i = 0; i < count; ++i) order.mercs.push_back(ReadCoopSquadMerc(from));
	if (!from.done() || !ValidCoopGroupOrder(order)) return false;
	output = std::move(order);
	return true;
}

struct CoopExchangeOrder
{
	TacticalEntityId merc;
	TacticalEntityId other;
};
inline void WriteCoopExchangeOrder(CoopBookWriter& to, const CoopExchangeOrder& order)
{
	WriteCoopSquadMerc(to, order.merc);
	WriteCoopSquadMerc(to, order.other);
}
inline bool ReadCoopExchangeOrder(const std::vector<std::uint8_t>& bytes, CoopExchangeOrder& output)
{
	CoopBookReader from(bytes);
	CoopExchangeOrder order;
	order.merc = ReadCoopSquadMerc(from);
	order.other = ReadCoopSquadMerc(from);
	if (!from.done() || !order.merc.valid() || !order.other.valid() || order.merc == order.other) return false;
	output = order;
	return true;
}

// The lines of stock's militia menu, in its order (MILCON_MENU_*).
enum class CoopMilitiaLine : std::uint8_t
{
	Attack = 0, Hold, Retreat, ComeToMe, GetDown, Crouch, TakeCover, MoveTo,
	AllAttack, AllHold, AllRetreat, AllComeToMe, AllSpread, AllGetDown, AllCrouch, AllTakeCover,
	Cancel, Count
};
constexpr bool CoopMilitiaLineForAll(CoopMilitiaLine line) noexcept
{
	return line >= CoopMilitiaLine::AllAttack && line <= CoopMilitiaLine::AllTakeCover;
}

// What the menu may offer, told in the detail of the answer to MilitiaAsk.
namespace CoopMilitiaMay
{
inline constexpr std::uint32_t Hear = 1;   // this one sees or hears the merc: the upper half
inline constexpr std::uint32_t Radio = 2;  // the merc has a radio: the orders to all
inline constexpr std::uint32_t MoveTo = 4; // stock's "Move to" is there in real time only
}
constexpr bool CoopMilitiaLineAllowed(CoopMilitiaLine line, std::uint32_t may) noexcept
{
	if (line >= CoopMilitiaLine::Count) return false;
	if (line == CoopMilitiaLine::Cancel) return true;
	if (CoopMilitiaLineForAll(line)) return (may & CoopMilitiaMay::Radio) != 0;
	return (may & CoopMilitiaMay::Hear) != 0 &&
		(line != CoopMilitiaLine::MoveTo || (may & CoopMilitiaMay::MoveTo) != 0);
}

struct CoopMilitiaOrder
{
	TacticalEntityId merc;
	TacticalEntityId militia;
	CoopMilitiaLine line = CoopMilitiaLine::Cancel;
	// "Move to" only.
	std::int32_t tile = -1;
	std::int8_t level = 0;
};
inline void WriteCoopMilitiaOrder(CoopBookWriter& to, const CoopMilitiaOrder& order)
{
	WriteCoopSquadMerc(to, order.merc);
	WriteCoopSquadMerc(to, order.militia);
	to.u8(static_cast<std::uint8_t>(order.line));
	to.i32(order.tile);
	to.i8(order.level);
}
inline bool ReadCoopMilitiaOrder(const std::vector<std::uint8_t>& bytes, CoopMilitiaOrder& output)
{
	CoopBookReader from(bytes);
	CoopMilitiaOrder order;
	order.merc = ReadCoopSquadMerc(from);
	order.militia = ReadCoopSquadMerc(from);
	order.line = static_cast<CoopMilitiaLine>(from.u8());
	order.tile = from.i32();
	order.level = from.i8();
	if (!from.done() || !order.merc.valid() || !order.militia.valid() || order.merc == order.militia ||
		order.line >= CoopMilitiaLine::Count || order.level < 0 || order.level > 1 ||
		(order.line == CoopMilitiaLine::MoveTo) != (order.tile >= 0)) return false;
	output = order;
	return true;
}

// Stock's four ways between real time and turns.
enum class CoopTurnModeOrder : std::uint8_t
{
	Start = 1,        // D: turns now
	StartSneaking = 2,// Ctrl+X: turns now, while the squad sneaks up on somebody
	ToggleSneak = 3,  // Ctrl+Shift+X: a seen enemy no longer starts the turns by itself
	ToggleForced = 4  // Ctrl+T: turns also with nobody to fight
};
inline void WriteCoopTurnModeOrder(CoopBookWriter& to, CoopTurnModeOrder order) { to.u8(static_cast<std::uint8_t>(order)); }
inline bool ReadCoopTurnModeOrder(const std::vector<std::uint8_t>& bytes, CoopTurnModeOrder& output)
{
	CoopBookReader from(bytes);
	const std::uint8_t value = from.u8();
	if (!from.done() || value < 1 || value > 4) return false;
	output = static_cast<CoopTurnModeOrder>(value);
	return true;
}

// Pause, or go on: from the pause with that number, so a late key cannot end the next one.
struct CoopPauseOrder
{
	bool pause = false;
	std::uint32_t serial = 0;
};
inline void WriteCoopPauseOrder(CoopBookWriter& to, const CoopPauseOrder& order)
{
	to.flag(order.pause);
	to.u32(order.serial);
}
inline bool ReadCoopPauseOrder(const std::vector<std::uint8_t>& bytes, CoopPauseOrder& output)
{
	CoopBookReader from(bytes);
	CoopPauseOrder order;
	order.pause = from.flag();
	order.serial = from.u32();
	if (!from.done()) return false;
	output = order;
	return true;
}

// Page 0: whether somebody has paused the game, and who.
struct CoopPausePage
{
	std::uint32_t serial = 0; // goes up with every pause
	bool paused = false;
	bool mine = false;        // this player paused it
	std::wstring name;        // whoever paused; empty when they have no name in the campaign
};
inline void WriteCoopPausePage(CoopBookWriter& to, const CoopPausePage& page)
{
	to.u32(page.serial);
	to.flag(page.paused);
	to.flag(page.mine);
	to.text(page.name.c_str(), MaximumCoopPauseName);
}
inline bool ReadCoopPausePage(const std::vector<std::uint8_t>& bytes, CoopPausePage& output)
{
	CoopBookReader from(bytes);
	CoopPausePage page;
	page.serial = from.u32();
	page.paused = from.flag();
	page.mine = from.flag();
	page.name = from.text(MaximumCoopPauseName);
	if (!from.done() || (page.paused && !page.serial)) return false;
	output = std::move(page);
	return true;
}

// Why one merc of a group does not do it. The client says it in stock's words.
enum class CoopSquadReason : std::uint8_t
{
	None = 0,
	NoPath = 1,
	TooFewPoints = 2,
	NoRoom = 3,       // a stance that is not possible where they are
	Unavailable = 4,  // down, gone, or not this player's any more
	NotNow = 5,       // somebody else's turn, an attack or an interrupt
	NothingToLoad = 6,
	NoAnswer = 7,     // asked of one who cannot hear: no line of sight and no radio
	NotPossible = 8,
	Theirs = 9,       // a teammate's merc, whom only the teammate moves in a battle
	Speechless = 10,  // on the ground: stock says they can't speak
	TooFar = 11,      // seen, but too far to talk: the merc walks up to them, as in stock
	Last = TooFar
};
struct CoopSquadRefusal
{
	TacticalEntityId merc;
	CoopSquadReason reason = CoopSquadReason::NotPossible;
};
// Page 1: who of the last group order could not, and why. A merc who only waited for the
// others to make room is told of later, with a new serial.
struct CoopSquadResultPage
{
	std::uint32_t serial = 0;
	CoopGroupAction action = CoopGroupAction::Stop;
	std::vector<CoopSquadRefusal> refused;
};
inline void WriteCoopSquadResultPage(CoopBookWriter& to, const CoopSquadResultPage& page)
{
	to.u32(page.serial);
	to.u8(static_cast<std::uint8_t>(page.action));
	const std::size_t count = (std::min)(page.refused.size(), MaximumCoopGroupMercs);
	to.u16(static_cast<std::uint16_t>(count));
	for (std::size_t i = 0; i < count; ++i)
	{
		WriteCoopSquadMerc(to, page.refused[i].merc);
		to.u8(static_cast<std::uint8_t>(page.refused[i].reason));
	}
}
inline bool ReadCoopSquadResultPage(const std::vector<std::uint8_t>& bytes, CoopSquadResultPage& output)
{
	CoopBookReader from(bytes);
	CoopSquadResultPage page;
	page.serial = from.u32();
	const std::uint8_t action = from.u8();
	page.action = static_cast<CoopGroupAction>(action);
	const std::size_t count = from.count(7);
	if (count > MaximumCoopGroupMercs || action < static_cast<std::uint8_t>(CoopGroupAction::Move) ||
		action > static_cast<std::uint8_t>(CoopGroupAction::Reload)) return false;
	for (std::size_t i = 0; i < count; ++i)
	{
		CoopSquadRefusal row;
		row.merc = ReadCoopSquadMerc(from);
		const std::uint8_t reason = from.u8();
		row.reason = static_cast<CoopSquadReason>(reason);
		if (!row.merc.valid() || !reason || reason > static_cast<std::uint8_t>(CoopSquadReason::Last)) return false;
		page.refused.push_back(row);
	}
	if (!from.done() || !page.serial) return false;
	output = std::move(page);
	return true;
}
}

#endif
