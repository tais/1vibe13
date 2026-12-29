#ifndef JA2_FULL_ENGINE_COOP_CLIENT_PRESENTATION_CONTROL_FEEDBACK_H
#define JA2_FULL_ENGINE_COOP_CLIENT_PRESENTATION_CONTROL_FEEDBACK_H

#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>
#include <Multiplayer/CoopTacticalIntent.h>
#include <Multiplayer/CoopTacticalProtocol.h>

#include <array>
#include <cstddef>
#include <cstdint>

// Local controller modes are presentation choices only.  This closed enum is
// deliberately independent of JA2's legacy tactical UI modes and cursors.
enum class FullEngineCoopClientPresentationControlMode : std::uint8_t
{
	None,
	Attack,
	Door,
	// Stock's action cursor with a grenade, thrown item or launcher, and with
	// a medical kit (one left-click each).
	Throw,
	Aid,
	// Stock's cursor of another item in hand: cutters, a tool kit, a bomb.
	Use
};

// The numbers stock's targeting cursor shows, as the authority computed them
// for exactly the shot being aimed (10.8): its chance to hit and its cost at
// this aim, and whether it can be fired now.
struct FullEngineCoopClientPresentationShotPreview
{
	bool ready = false;
	bool possible = false;
	std::uint8_t chance = 0;
	std::uint8_t maximumAim = 0;
	std::int16_t actionPoints = 0;
	std::int16_t availablePoints = 0;
	// The rounds of the price, the counts one step of the cursor away in full
	// auto and what is loaded, and the chances of stock's bars (none for a blow).
	std::uint8_t rounds = 0;
	std::uint8_t moreRounds = 0;
	bool moreIsLast = false;
	std::uint8_t fewerRounds = 0;
	std::uint8_t loadedRounds = 0;
	std::uint8_t chanceCount = 0;
	std::array<std::uint8_t, 10> chances{};

	bool operator==(const FullEngineCoopClientPresentationShotPreview& other) const noexcept
	{
		return ready == other.ready && possible == other.possible && chance == other.chance &&
			maximumAim == other.maximumAim && actionPoints == other.actionPoints &&
			availablePoints == other.availablePoints && rounds == other.rounds &&
			moreRounds == other.moreRounds && moreIsLast == other.moreIsLast &&
			fewerRounds == other.fewerRounds && loadedRounds == other.loadedRounds &&
			chanceCount == other.chanceCount && chances == other.chances;
	}
	bool operator!=(const FullEngineCoopClientPresentationShotPreview& other) const noexcept
	{
		return !(*this == other);
	}
};

// Stock's move cursor cost in turn-based combat (10.10): the authority's
// action points for a move of the selected merc to the tile under the mouse.
struct FullEngineCoopClientPresentationMovePreview
{
	bool ready = false;
	bool possible = false;
	std::int32_t grid = -1;
	std::int16_t actionPoints = 0;
	std::int16_t availablePoints = 0;
	// Stock's turn-based confirm mode: the next click moves (11.20).
	bool armed = false;

	bool operator==(const FullEngineCoopClientPresentationMovePreview& other) const noexcept
	{
		return ready == other.ready && possible == other.possible && grid == other.grid &&
			actionPoints == other.actionPoints && availablePoints == other.availablePoints &&
			armed == other.armed;
	}
};

// Which of stock's cursors the player's own controller is in, and what that cursor shows:
// for read-only diagnostics.
struct FullEngineCoopClientPresentationControlFeedback
{
	TacticalEntityId selectedActor;
	FullEngineCoopClientPresentationControlMode mode =
		FullEngineCoopClientPresentationControlMode::None;

	TacticalEntityId attackTarget;
	std::uint8_t attackAimTime = 0;
	// A gun aimed at a tile (fire at a tile) instead of an actor; -1 if none.
	std::int32_t attackTileGrid = -1;
	// The authority's numbers for an aimed shot at an actor, once answered.
	FullEngineCoopClientPresentationShotPreview shotPreview;
	// The authority's cost of a move to the tile under the mouse (move cursor).
	FullEngineCoopClientPresentationMovePreview movePreview;

	std::int32_t doorBaseGrid = -1;
	std::uint16_t doorStructureId = 0;
	bool doorOpen = false;
};

#endif
