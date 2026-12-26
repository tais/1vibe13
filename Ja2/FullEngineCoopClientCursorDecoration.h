#ifndef JA2_FULL_ENGINE_COOP_CLIENT_CURSOR_DECORATION_H
#define JA2_FULL_ENGINE_COOP_CLIENT_CURSOR_DECORATION_H

#include <array>
#include <cstddef>
#include <cstdint>

#include "FullEngineCoopClientCursorPolicy.h"

// Which of stock's cursor decorations the co-op client shows (slice 8): the AP
// number of stock's DrawMouseText and the chance bar of DrawChanceToHitBars,
// composed from the server's move and shot previews instead of stock's
// tactical globals. Pure: the Screen turns the answer into pixels through sgp.

// Stock's colours and timings: FONT_MCOLOR_WHITE and FONT_NEARBLACK (Font
// Control.h; the Screen checks both), CURSORFLASH and INVALID_AP_HOLD (Timer
// Control.cpp), and the point DrawUICursor gives both move numbers.
inline constexpr std::uint8_t FullEngineCoopClientCursorNumberWhite = 208;
inline constexpr std::uint8_t FullEngineCoopClientCursorNumberDark = 141;
inline constexpr std::uint64_t FullEngineCoopClientCursorFlashWhiteMs = 150;
inline constexpr std::uint64_t FullEngineCoopClientCursorFlashDarkMs = 500;
inline constexpr std::int16_t FullEngineCoopClientMoveNumberX = 16;
inline constexpr std::int16_t FullEngineCoopClientMoveNumberY = 14;

struct FullEngineCoopClientCursorDecorationInput
{
	FullEngineCoopClientCursor cursor = FullEngineCoopClientCursor::Normal;
	bool turnBasedCombat = false;
	// The move preview, only when it prices exactly the hovered tile.
	bool movePriced = false;
	std::int16_t moveCost = 0;
	std::int16_t movePoints = 0;
	// The shot preview, only when it prices exactly the locked shot.
	bool shotPriced = false;
	std::int16_t shotCost = 0;
	std::int16_t shotPoints = 0;
	// The chances of stock's bars: the single shot's, one for each round of a
	// burst, or the first and the last round of full auto. None, no bar.
	std::uint8_t shotChanceCount = 0;
	std::array<std::uint8_t, 10> shotChances{};
	// Full auto: the rounds the price is for, whether that was the last step
	// of the cursor, and the rounds in the gun.
	bool fullAuto = false;
	std::uint8_t shotRounds = 0;
	bool shotLastStep = false;
	std::uint8_t shotLoaded = 0;
	bool shotSpread = false;         // the shot is being drawn over several tiles
	bool bodyPart = false;           // the mouse is on a part of the locked target
	// The first-aid preview (slice 10), only when stock's tile beside exactly
	// the patient under the red cross exists.
	bool aidPriced = false;
	std::int16_t aidCost = 0;
	std::int16_t aidPoints = 0;
	// The preview of the item in hand, only over something to use it on.
	bool handPriced = false;
	std::int16_t handCost = 0;
	std::int16_t handPoints = 0;
	// What the server says another action on the tile costs: a door, a pile, talking, a
	// blow, a look round, or a gun that is not locked on anything or has to be loaded.
	// Not possible: the number flashes whatever it is.
	bool pointerPriced = false;
	bool pointerPossible = true;
	std::int16_t pointerCost = 0;
	std::int16_t pointerPoints = 0;
	// Where stock puts the number of the cursor shown now (CoopClientBattleCursor.h).
	bool placed = false;
	bool placedCentred = false;
	std::int16_t placedX = 0;
	std::int16_t placedY = 0;
	bool singleShot = true;          // neither a burst nor full auto
	bool chanceCursorOption = true;  // the player's TOPTION_CTH_CURSOR
};

struct FullEngineCoopClientCursorDecoration
{
	bool number = false;
	std::int16_t value = 0;
	bool invalid = false;            // the merc cannot afford it
	std::uint64_t flashMs = 0;       // since the number turned invalid
	std::uint8_t color = FullEngineCoopClientCursorNumberWhite;
	bool centred = false;            // in the box, else on (x, y)
	std::int16_t x = 0;
	std::int16_t y = 0;
	bool bar = false;
	std::uint8_t chance = 0;         // the server's, of the first bar
	std::uint8_t shown = 0;          // stock's smoothed value the first bar draws
	std::uint8_t barCount = 0;
	std::array<std::uint8_t, 10> bars{};     // the smoothed values, first included
	bool rounds = false;             // stock's gfUIAutofireBulletCount
	std::uint8_t roundsValue = 0;
	bool roundsLast = false;         // in orange: the last step
	bool loaded = false;             // the rounds in the gun below them
	std::uint8_t loadedValue = 0;
	bool bodyPart = false;           // stock's gfUIBodyHitLocation
};

class FullEngineCoopClientCursorDecorator
{
public:
	FullEngineCoopClientCursorDecoration compose(
		const FullEngineCoopClientCursorDecorationInput& input,
		std::uint64_t nowMs) noexcept
	{
		using Cursor = FullEngineCoopClientCursor;
		FullEngineCoopClientCursorDecoration decoration;
		const bool move = input.cursor == Cursor::Walk || input.cursor == Cursor::Run;
		const bool target = input.cursor == Cursor::Target;
		const bool blow = input.cursor == Cursor::Punch || input.cursor == Cursor::Knife;
		// Stock shows a cursor number only in turn-based combat (Handle
		// UI.cpp's move block, UI Cursors.cpp's activated target cursor).
		if (input.turnBasedCombat)
		{
			if (move && input.movePriced)
			{
				// DrawUICursor puts the walk and the run number on (16,14).
				decoration.number = true;
				decoration.value = input.moveCost;
				decoration.invalid = input.moveCost > input.movePoints;
				decoration.x = FullEngineCoopClientMoveNumberX;
				decoration.y = FullEngineCoopClientMoveNumberY;
			}
			else if ((target || blow) && input.shotPriced)
			{
				// HandleActivatedTargetCursor centres the shot's cost, and the
				// punch and knife cursors the blow's, the walk there included. Stock
				// flashes it only at aim 0 because its aim never passes what the
				// merc can afford; the client's can, so it flashes at any aim.
				decoration.number = true;
				decoration.value = input.shotCost;
				decoration.invalid = input.shotCost > input.shotPoints;
				decoration.centred = true;
			}
			else if (input.cursor == Cursor::AidActive && input.aidPriced)
			{
				// HandleUIMovementCursor centres the first-aid number
				// (MOVEUI_TARGET_MERCSFORAID) and flags it as it flags a move's:
				// EnoughPoints on the whole number, the turn included.
				decoration.number = true;
				decoration.value = input.aidCost;
				decoration.invalid = input.aidCost > input.aidPoints;
				decoration.centred = true;
			}
			else if (input.cursor == Cursor::HandItem && input.handPriced)
			{
				// The same for every other item (MOVEUI_TARGET_WIREFENCE and on):
				// the walk there and the use together.
				decoration.number = true;
				decoration.value = input.handCost;
				decoration.invalid = input.handCost > input.handPoints;
				decoration.centred = true;
			}
			else if (input.pointerPriced)
			{
				decoration.number = true;
				decoration.value = input.pointerCost;
				decoration.invalid = !input.pointerPossible || input.pointerCost > input.pointerPoints;
				decoration.centred = true;
			}
			if (decoration.number && input.placed)
			{
				decoration.centred = input.placedCentred;
				decoration.x = input.placedX;
				decoration.y = input.placedY;
			}
		}
		if (decoration.number)
		{
			if (!decoration.invalid)
				flashing_ = false;
			else
			{
				// Stock's fShow and fHoldInvalid: white for CURSORFLASH, then
				// near-black for INVALID_AP_HOLD, round again. Only a number
				// shown affordable restarts the cycle.
				if (!flashing_)
				{
					flashing_ = true;
					flashSince_ = nowMs;
				}
				decoration.flashMs = nowMs >= flashSince_ ? nowMs - flashSince_ : 0;
				const std::uint64_t phase = decoration.flashMs %
					(FullEngineCoopClientCursorFlashWhiteMs +
						FullEngineCoopClientCursorFlashDarkMs);
				decoration.color = phase < FullEngineCoopClientCursorFlashWhiteMs ?
					FullEngineCoopClientCursorNumberWhite :
					FullEngineCoopClientCursorNumberDark;
			}
		}
		// Stock's bars with TOPTION_CTH_CURSOR, in both modes (stock draws them
		// outside the turn-based block): one for a single shot, one for each
		// round of a burst, two for full auto. A spread has none.
		if (target && input.shotPriced && input.chanceCursorOption && !input.shotSpread)
		{
			decoration.barCount = static_cast<std::uint8_t>(
				input.shotChanceCount < shown_.size() ? input.shotChanceCount : shown_.size());
			// Stock's gbCtH[i] = (gbCtH[i] + chance) / 2, every frame; kept
			// while the bar is hidden.
			for (std::size_t index = 0; index < decoration.barCount; ++index)
				decoration.bars[index] = shown_[index] =
					static_cast<std::uint8_t>((shown_[index] + input.shotChances[index]) / 2);
			decoration.bar = decoration.barCount != 0;
			if (decoration.bar)
			{
				decoration.chance = input.shotChances[0];
				decoration.shown = shown_[0];
			}
		}
		// Stock's count of full auto, in turn-based combat and for a spread. With
		// a bar for the first and the last round it stands beside them; without,
		// the loaded rounds show below.
		if (target && input.shotPriced && input.fullAuto && input.shotRounds != 0 &&
			(input.turnBasedCombat || input.shotSpread))
		{
			decoration.rounds = true;
			decoration.roundsValue = input.shotRounds;
			decoration.roundsLast = input.shotLastStep;
			decoration.loaded = input.shotChanceCount < 2;
			decoration.loadedValue = input.shotLoaded;
		}
		// The body part in words: for a burst or full auto only with the new bars.
		decoration.bodyPart = (target || blow) && input.bodyPart && !input.shotSpread &&
			(blow || input.singleShot || (input.shotPriced && input.shotChanceCount > 1));
		return decoration;
	}

	// A new session or world.
	void reset() noexcept
	{
		flashing_ = false;
		flashSince_ = 0;
		shown_ = {};
	}

private:
	bool flashing_ = false;
	std::uint64_t flashSince_ = 0;
	std::array<std::uint8_t, 10> shown_{};
};

// What the Screen last put on the cursor, for the test driver: the policy's
// answer and what sgp reported drawing.
struct FullEngineCoopClientCursorDecorationRecord
{
	FullEngineCoopClientCursorDecoration composed;
	bool option = false;             // TOPTION_CTH_CURSOR as read
	bool boxKnown = false;           // the cursor's box, from sgp
	std::int16_t hotX = 0;
	std::int16_t hotY = 0;
	std::uint16_t width = 0;
	std::uint16_t height = 0;
	bool numberDrawn = false;
	std::int16_t numberX = 0;        // where the text was printed
	std::int16_t numberY = 0;
	bool barDrawn = false;
	std::int16_t barLeft = 0;
	std::int16_t barTop = 0;
	std::uint16_t barInterior = 0;
	std::uint16_t barFill = 0;
	bool roundsDrawn = false;
	bool bodyPartDrawn = false;
};

#endif
