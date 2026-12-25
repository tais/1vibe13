#ifndef JA2_FULL_ENGINE_COOP_CLIENT_CURSOR_DECORATION_H
#define JA2_FULL_ENGINE_COOP_CLIENT_CURSOR_DECORATION_H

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
	std::uint8_t shotChance = 0;
	// The first-aid preview (slice 10), only when stock's tile beside exactly
	// the patient under the red cross exists.
	bool aidPriced = false;
	std::int16_t aidCost = 0;
	std::int16_t aidPoints = 0;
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
	bool singleShot = true;          // the weapon mode is WM_NORMAL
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
	std::uint8_t chance = 0;         // the server's
	std::uint8_t shown = 0;          // stock's smoothed value the bar draws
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
			else if (target && input.shotPriced)
			{
				// HandleActivatedTargetCursor centres the shot's cost. Stock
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
		// One bar for a single shot with TOPTION_CTH_CURSOR, in both modes
		// (stock draws it outside the turn-based block). Burst and autofire
		// need a chance per bullet, which the preview does not give.
		if (target && input.shotPriced && input.chanceCursorOption && input.singleShot)
		{
			// Stock's gbCtH[0] = (gbCtH[0] + chance) / 2, every frame; kept
			// while the bar is hidden.
			shown_ = static_cast<std::uint8_t>((shown_ + input.shotChance) / 2);
			decoration.bar = true;
			decoration.chance = input.shotChance;
			decoration.shown = shown_;
		}
		return decoration;
	}

	// A new session or world.
	void reset() noexcept
	{
		flashing_ = false;
		flashSince_ = 0;
		shown_ = 0;
	}

private:
	bool flashing_ = false;
	std::uint64_t flashSince_ = 0;
	std::uint8_t shown_ = 0;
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
};

#endif
