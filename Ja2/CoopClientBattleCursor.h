#ifndef COOP_CLIENT_BATTLE_CURSOR_H
#define COOP_CLIENT_BATTLE_CURSOR_H

#include "types.h"
#include "Interface Cursors.h"

#include "FullEngineCoopClientCursorPolicy.h"

#include <Multiplayer/CoopBattleView.h>
#include <Multiplayer/CoopTacticalPreview.h>

#include <cstdint>

// Which of stock's cursors (UICursorDefines) shows what a click would do, from the
// client's own mouse and the server's last answer: the rules of Handle UI.cpp, UI
// Cursors.cpp and Interface Cursors.cpp. Pure, so the tests read the whole table.

// The picture the client's own cursor policy chose stands.
constexpr std::uint16_t CoopClientOwnCursor = NUM_UI_CURSORS;

enum class CoopClientGait : std::uint8_t { Walk, Run, Swat, Prone, Vehicle };

struct CoopClientBattleCursorInput
{
	FullEngineCoopClientCursor choice = FullEngineCoopClientCursor::Normal;
	bool turnBased = false;
	// The server answered about exactly this pointer; `flags` are its CoopBattlePointerFlags.
	bool answered = false;
	std::uint8_t flags = 0;
	CoopClientGait gait = CoopClientGait::Walk;
	// The next click walks, opens or leaves; everybody walks.
	bool armed = false;
	bool wholeSquad = false;
	// Somebody is drawn under the mouse, or an ally or bystander, or the merc themselves.
	bool overPerson = false;
	bool overFriend = false;
	bool overSelf = false;
	// The roof is in view and the merc is not on it, or the other way round.
	bool otherLevel = false;
	// The tile lies at another height than the merc's.
	bool otherHeight = false;
	// The attack cursor holds a target, at this aim.
	bool locked = false;
	std::uint8_t aim = 0;
	bool burst = false;
	// The burst is being drawn over several tiles with the button held.
	bool spread = false;
	bool throwingKnife = false;
	// A right-click at the top of the aim: stock's yellow ring.
	bool fullRing = false;
	// Talking: whether the merc stands close enough to nobody in particular.
	bool inTalkRange = false;
	// The exit tile: whether the squad may leave by it.
	bool exitAllowed = true;
	// What there is to use under the mouse (CoopWorldUse.h), and whether the merc knows how.
	std::uint8_t place = 0;
	bool placeKnown = false;

	bool has(std::uint8_t flag) const noexcept { return answered && (flags & flag) != 0; }
};

namespace CoopClientBattleCursorDetail
{
// The aimed cursors count up in the order of the enumeration.
constexpr std::uint16_t Plus(UICursorDefines first, unsigned more) noexcept
{
	return static_cast<std::uint16_t>(static_cast<unsigned>(first) + more);
}

// HandleActivatedTargetCursor.
inline std::uint16_t LockedGun(const CoopClientBattleCursorInput& input) noexcept
{
	const bool knife = input.throwingKnife;
	const unsigned aim = input.aim > 8 ? 8u : input.aim;
	if (aim == 0 && input.has(CoopSession::CoopPointerTooDear))
		return input.burst ? ACTION_TARGETREDBURST_UICURSOR : knife ? RED_THROW_UICURSOR : ACTION_TARGETRED_UICURSOR;
	if (input.burst) return ACTION_TARGETCONFIRMBURST_UICURSOR;
	if (input.fullRing)
	{
		constexpr std::uint8_t ring[9]{0, 0, 1, 2, 2, 3, 3, 4, 4};
		if (ring[aim] == 4) return knife ? ACTION_THROWAIMFULL_UICURSOR : ACTION_TARGETAIMFULL_UICURSOR;
		return Plus(knife ? ACTION_THROWAIMYELLOW1_UICURSOR : ACTION_TARGETAIMYELLOW1_UICURSOR, ring[aim]);
	}
	if (input.has(CoopSession::CoopPointerNextAimTooDear))
	{
		constexpr std::uint8_t cannot[9]{0, 0, 1, 2, 2, 3, 3, 4, 4};
		return Plus(knife ? ACTION_THROWAIMCANT1_UICURSOR : ACTION_TARGETAIMCANT1_UICURSOR, cannot[aim]);
	}
	return Plus(knife ? ACTION_THROWAIM1_UICURSOR : ACTION_TARGETAIM1_UICURSOR, aim);
}

// HandleNonActivatedTargetCursor.
inline std::uint16_t LooseGun(const CoopClientBattleCursorInput& input) noexcept
{
	const bool knife = input.throwingKnife;
	if (input.has(CoopSession::CoopPointerEmpty))
		return input.has(CoopSession::CoopPointerReload) ? GOOD_RELOAD_UICURSOR : BAD_RELOAD_UICURSOR;
	if (input.has(CoopSession::CoopPointerBlocked))
		return input.burst ? ACTION_NOCHANCE_BURST_UICURSOR : knife ? BAD_THROW_UICURSOR : ACTION_NOCHANCE_SHOOT_UICURSOR;
	if (input.has(CoopSession::CoopPointerOutOfRange))
		return knife ? FLASH_THROW_UICURSOR : input.burst ? ACTION_FLASH_BURST_UICURSOR : ACTION_FLASH_SHOOT_UICURSOR;
	return knife ? GOOD_THROW_UICURSOR : input.burst ? ACTION_TARGETBURST_UICURSOR : ACTION_SHOOT_UICURSOR;
}
}

inline std::uint16_t ChooseCoopClientBattleCursor(const CoopClientBattleCursorInput& input) noexcept
{
	using Cursor = FullEngineCoopClientCursor;
	using namespace CoopClientBattleCursorDetail;
	switch (input.choice)
	{
		case Cursor::Walk:
		case Cursor::Run:
		{
			// Over somebody stock takes the mouse away and rings them.
			if (input.overFriend) return NO_UICURSOR;
			if (input.otherHeight) return FLOATING_X_UICURSOR;
			if (input.has(CoopSession::CoopPointerCannotMove)) return CANNOT_MOVE_UICURSOR;
			const unsigned gait = static_cast<unsigned>(input.gait);
			constexpr std::uint8_t order[5]{1, 0, 2, 3, 4}; // stock lists running first
			if (!input.turnBased)
				return input.wholeSquad ? ALL_MOVE_REALTIME_UICURSOR
					: input.armed ? CONFIRM_MOVE_REALTIME_UICURSOR : MOVE_REALTIME_UICURSOR;
			return Plus(input.wholeSquad ? ALL_MOVE_RUN_UICURSOR
				: input.armed ? CONFIRM_MOVE_RUN_UICURSOR : MOVE_RUN_UICURSOR, order[gait > 4 ? 0 : gait]);
		}
		case Cursor::Target:
			// HandleActivatedTargetCursor's spreadIndex().
			if (input.burst && input.spread) return ACTION_TARGETREDBURST_UICURSOR;
			return input.locked ? LockedGun(input) : LooseGun(input);
		case Cursor::Punch:
		case Cursor::Knife:
		{
			// HandlePunchCursor, HandleKnifeCursor: nobody strikes from one level to the
			// other, nor themselves.
			const bool punch = input.choice == Cursor::Punch;
			const bool somebody = input.overPerson && !input.overSelf && !input.otherLevel;
			if (!input.locked || input.otherLevel)
				return punch ? (somebody ? ACTION_PUNCH_RED : ACTION_PUNCH_GRAY)
					: somebody ? KNIFE_HIT_UICURSOR : KNIFE_REG_UICURSOR;
			const unsigned aim = input.aim ? 1u : 0u;
			if (!aim && input.has(CoopSession::CoopPointerTooDear)) return punch ? ACTION_PUNCH_RED : KNIFE_HIT_UICURSOR;
			if (input.fullRing) return Plus(punch ? ACTION_PUNCH_YELLOW_AIM1_UICURSOR : KNIFE_YELLOW_AIM1_UICURSOR, aim);
			if (input.has(CoopSession::CoopPointerNextAimTooDear))
				return Plus(punch ? ACTION_PUNCH_NOGO_AIM1_UICURSOR : KNIFE_NOGO_AIM1_UICURSOR, aim);
			return Plus(punch ? ACTION_PUNCH_RED_AIM1_UICURSOR : KNIFE_HIT_AIM1_UICURSOR, aim);
		}
		// GetInteractiveTileCursor: the hand closes once a click confirms.
		case Cursor::Door: return input.armed ? OKHANDCURSOR_UICURSOR : NORMALHANDCURSOR_UICURSOR;
		// UIHandleTOnTerrain.
		case Cursor::Talk:
			return input.has(CoopSession::CoopPointerUnheard) ? TALK_OUT_RANGE_A_UICURSOR : TALK_A_UICURSOR;
		case Cursor::TalkNobody: return input.inTalkRange ? TALK_NA_UICURSOR : TALK_OUT_RANGE_NA_UICURSOR;
		// The hand of the pile, a closed one once the click counts.
		case Cursor::Pickup: return NORMALHANDCURSOR_UICURSOR;
		case Cursor::PickupCombat: return OKHANDCURSOR_UICURSOR;
		case Cursor::Aid: return ACTION_FIRSTAID_GRAY;
		case Cursor::AidActive: return ACTION_FIRSTAID_RED;
		case Cursor::Throw: return GOOD_THROW_UICURSOR;
		case Cursor::Look: return LOOK_UICURSOR;
		case Cursor::Jump: return JUMP_OVER_UICURSOR;
		case Cursor::NoUse: return INVALID_ACTION_UICURSOR;
		case Cursor::Exchange: return EXCHANGE_PLACES_UICURSOR;
		// HandleHackCursor.
		case Cursor::Place:
		{
			constexpr UICursorDefines places[6]{HACK_GREY_UICURSOR, READFILE_GREY_UICURSOR, WATERTAP_GREY_UICURSOR,
				SODAMACHINE_GREY_UICURSOR, MINIGAME_GREY_UICURSOR, GEARWHEEL_GREY_UICURSOR};
			return input.place >= 1 && input.place <= 6 ? Plus(places[input.place - 1], input.placeKnown ? 0u : 1u)
				: static_cast<std::uint16_t>(INVALID_ACTION_UICURSOR);
		}
		case Cursor::ExitGrid:
			return !input.exitAllowed ? NOEXIT_GRID_UICURSOR : input.armed ? CONFIRM_EXIT_GRID_UICURSOR : EXIT_GRID_UICURSOR;
		default: return CoopClientOwnCursor;
	}
}

// A right-click on a locked shot (HandleRightClickAdjustCursor): one aim more; where the
// gun has no more or the merc cannot pay it, first stock's yellow ring, then no aim again.
enum class CoopClientAimClick : std::uint8_t { More, Ring, Again };
constexpr CoopClientAimClick CoopClientAimClickAt(std::uint8_t aim, std::uint8_t most, bool nextTooDear,
	bool ringShown) noexcept
{
	return aim < most && !nextTooDear ? CoopClientAimClick::More
		: ringShown ? CoopClientAimClick::Again : CoopClientAimClick::Ring;
}

// The server's last word about one question. A question without a price (a tile nobody
// gets to) is asked again every now and then; until the new answer is here the last one
// stands, so the cursor neither blinks nor turns into the hourglass.
template <class Question>
struct CoopClientStandingAnswer
{
	Question question{};
	bool priced = false;
	CoopSession::CoopTacticalPreviewResult price;
	bool said = false;
	CoopSession::CoopBattlePointer view;

	// `askedId`: the request under way or answered for exactly this question, 0 for none.
	void refresh(const Question& now, std::uint64_t askedId, const CoopSession::CoopTacticalPreviewResult* answered,
		const CoopSession::CoopBattlePointer* page)
	{
		if (!(question == now))
		{
			*this = CoopClientStandingAnswer{};
			question = now;
		}
		if (askedId == 0) return;
		if (answered != nullptr && answered->request.requestId == askedId)
		{
			priced = true;
			price = *answered;
		}
		if (page != nullptr && page->requestId == askedId && (!said || view.requestId != askedId))
		{
			said = false;
			view = *page;
			said = true;
		}
	}
};

// Stock's CheckForMercContMove: there is a way to where the merc stopped on the way to, and
// the points are enough for the first step of it.
inline bool CoopClientMayGoOn(const CoopSession::CoopBattlePointer& way) noexcept
{
	constexpr std::uint8_t TooFar = 4;
	return !way.steps.empty() && way.steps.front().colour < TooFar;
}

// Which of stock's pointer pictures lie on the tile under the mouse: the number in
// FIRSTPOINTERS<n>, 0 for none (DrawUICursor).
struct CoopClientTileMark
{
	std::uint8_t ground = 0;
	// On the roof in view.
	std::uint8_t roof = 0;
	// The mark belongs to the person under the mouse, on the ground below them.
	bool below = false;
};

// `flags` and `additional` are gUICursors' row of the cursor; `additional` as the
// number of a pointer picture.
inline CoopClientTileMark ChooseCoopClientTileMark(std::uint32_t flags, std::uint8_t additional,
	bool roofView, bool stealth, bool noPoints) noexcept
{
	CoopClientTileMark mark;
	if (flags & UICURSOR_SHOWTILE)
	{
		mark.ground = roofView ? 3 : additional;
		if (roofView) mark.roof = additional;
	}
	else if (flags & UICURSOR_SHOWTILEAPDEPENDENT)
	{
		const std::uint8_t tile = noPoints ? (stealth ? 10 : 6) : stealth ? 9 : additional;
		mark.ground = roofView ? 14 : tile;
		if (roofView) mark.roof = tile;
	}
	else if (roofView && (flags & UICURSOR_FREEFLOWING) && !(flags & UICURSOR_DONTSHOW2NDLEVEL))
	{
		mark.ground = 14;
		mark.below = true;
	}
	return mark;
}

// Where the cursor's number stands: stock's offsets for the free cursors, its place in
// the world for a confirmed move. The walking cursor's own mark (UICURSOR_CENTERAPS)
// comes too late in stock: DrawUICursor has made the picture by then, and the next frame
// clears it, so its number stands where the running one's does.
struct CoopClientNumberPlace
{
	bool centred = true;
	bool onTile = false;
	std::int16_t x = 0, y = 0;
};
inline CoopClientNumberPlace CoopClientCursorNumberPlace(std::uint16_t cursor) noexcept
{
	switch (cursor)
	{
		case MOVE_WALK_UICURSOR: case MOVE_RUN_UICURSOR:
		case MOVE_VEHICLE_UICURSOR: return {false, false, 16, 14};
		case MOVE_SWAT_UICURSOR: return {false, false, 16, 10};
		case MOVE_PRONE_UICURSOR: return {false, false, 16, 9};
		case NORMALHANDCURSOR_UICURSOR: case OKHANDCURSOR_UICURSOR: return {false, false, 22, 15};
		case LOOK_UICURSOR: return {false, false, 14, 7};
		case TALK_A_UICURSOR: case TALK_NA_UICURSOR:
		case TALK_OUT_RANGE_A_UICURSOR: case TALK_OUT_RANGE_NA_UICURSOR: return {false, false, 8, 3};
		default: break;
	}
	if (cursor >= CONFIRM_MOVE_RUN_UICURSOR && cursor <= ALL_MOVE_VEHICLE_UICURSOR) return {false, true, 0, 0};
	return {};
}

#endif
