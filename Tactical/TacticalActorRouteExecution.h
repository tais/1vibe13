#pragma once

#include <cstdint>
#include <Engine/Adapters/JA2/TacticalMoveDiagnostic.h>

class TacticalActor;

// Legacy UI path-through-people request owned by route execution.
extern std::uint8_t gfGetNewPathThroughPeople;

namespace TacticalActorRouteExecution
{
	enum class PathOrigin : std::uint8_t
	{
		System = 0,
		PlayerUi = 1,
		ContinueMovement = 2,
		TeamAwareUi = 3
	};

	[[nodiscard]] bool setOutOfActionPoints(
		TacticalActor& actor,
		bool stopped,
		bool replicate = true);
	// Stock halts a moving merc mid-stride after a sighting or an interrupt
	// (the no-AP-to-finish flag): frozen on one moving frame with no route
	// left, it waits for its next order. A stable state: the save carries it
	// exactly, and a load must not execute its next animation instruction.
	[[nodiscard]] bool haltedMidStride(const TacticalActor& actor) noexcept;
	// Stock pauses a walking merc on a moving animation's do-not-move frame
	// (Soldier Ani.cpp, code 402) and lifts the pause on its next moving frame
	// (Overhead.cpp). A merc whose route ended on such a frame keeps the pause
	// standing or holding the movement pose, and stock ignores it: the next
	// walk lifts it before its first step. Only a pause with route left to walk
	// (an unconsumed path or an unreached final tile) holds the merc.
	[[nodiscard]] bool movementPausedEnRoute(const TacticalActor& actor) noexcept;
	// Stock's turn-based NO_STANDING_ANIM_ADJUSTMENT_IN_COMBAT keeps a player
	// merc's last stride at the end of a route instead of settling it
	// (Overhead.cpp): the route is cleared, the merc stands at its tile's
	// centre and the out-of-AP marker pauses the pose. A stable idle boundary:
	// the next route starts from it without the run restart surcharge, and
	// stock's pending first aid (MERC_GIVEAID) begins from it.
	[[nodiscard]] bool retainedLocomotionAtDestination(const TacticalActor& actor) noexcept;
	// Dedicated co-op admission and immediate execution revalidation. This
	// checks a fresh ordinary route without changing actor, path policy or RNG;
	// with exitGridPath, stock's exit-walk route, accepted only to an exit tile
	// on the ground (11.26b).
	[[nodiscard]] bool canBeginMoveToGrid(
		TacticalActor& actor, std::int32_t destinationGrid,
		std::uint16_t movementMode, bool reverse,
		TacticalMoveDiagnostic* diagnostic = nullptr,
		bool exitGridPath = false) noexcept;
	// Stock's exit walk (strategicmap.cpp, JumpIntoAdjacentSector) plans its
	// route with gfPlotPathToExitGrid set, so the exit tile at its end, an
	// obstacle to every other route, can be reached. For one scope the flag
	// is exactly `active`: an ordinary route never inherits a stale TRUE.
	class ExitGridPathScope
	{
	public:
		explicit ExitGridPathScope(bool active) noexcept;
		~ExitGridPathScope();
		ExitGridPathScope(const ExitGridPathScope&) = delete;
		ExitGridPathScope& operator=(const ExitGridPathScope&) = delete;

	private:
		std::uint8_t saved_;
	};
	[[nodiscard]] bool requestPath(
		TacticalActor& actor,
		std::int32_t destinationGrid,
		std::uint16_t movementAnimation,
		PathOrigin origin = PathOrigin::System,
		bool forceRestart = true,
		bool replicate = true);
	[[nodiscard]] bool continueMovement(TacticalActor& actor);
	[[nodiscard]] bool stop(TacticalActor& actor);
	[[nodiscard]] bool settleIntoStationaryStance(
		TacticalActor& actor);
	[[nodiscard]] bool haltForSighting(
		TacticalActor& actor,
		bool sightingEnemy);
	[[nodiscard]] bool stopAt(
		TacticalActor& actor,
		std::int32_t gridNo,
		std::int8_t direction);
}
