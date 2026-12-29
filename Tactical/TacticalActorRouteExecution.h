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
	// Whether a merc walks a route in real time, so a new order may send them
	// elsewhere on the way, as stock's click does.
	[[nodiscard]] bool redirectable(const TacticalActor& actor) noexcept;
	// In turn-based combat a merc stops with route left: out of points, at the
	// sight of an enemy, for an interrupt, or pressed to the ground by fire. They
	// stand still (the out-of-AP marker holds a moving pose; any other pose is an
	// idle one) and keep the rest of the old route. Stock's next move click
	// simply plans a new route from their tile (Turn Based Input.cpp,
	// C_MOVE_MERC). A wait for a tile or other pending movement is not a halt.
	// A battle that ends leaves the same rest behind in real time, and so does a
	// merc who fell out of breath on the way and got up again, or whose route
	// found no further way after its thirty stored steps.
	[[nodiscard]] bool haltedEnRoute(const TacticalActor& actor) noexcept;
	// A merc at rest who still holds a moving pose: halted on the way, or in the
	// last stride kept at a route's end. To stock both stand there, and may
	// handle their items, pick something up or help someone.
	[[nodiscard]] bool restsInStride(const TacticalActor& actor) noexcept;
	// Drops what is left of a halted walk before another order of the player's:
	// turning a merc who still holds a moving pose would walk the old route on.
	// Also ends the moving pose itself when the route is finished: out of a crawl
	// a merc turns on the ground and never reaches the pose the order waits for.
	// Stock's own stop, without cost. False when the merc was not halted.
	bool endHaltedRoute(TacticalActor& actor);
	// A merc who stands still because somebody is on the next tile of their way
	// (stock's SetDelayedTileWaiting) and walks on when it is free. To stock they are
	// idle: they handle their items, and may help or be helped.
	[[nodiscard]] bool waitsForTile(const TacticalActor& actor) noexcept;
	// Ends such a wait and the rest of the way, for an order that takes its place.
	// False when the merc did not wait.
	bool endTileWait(TacticalActor& actor);
	// Puts a grenade or thrown weapon back that an interrupt stopped before its
	// throw began (it left the hand with the order, as a sighting's halt does).
	// False when nothing was about to be thrown or the throw is under way.
	bool returnInterruptedThrow(TacticalActor& actor);
	// Drops a door action that never reached its keyframe: the merc fell, was
	// hit or was interrupted while kicking the door or picking its lock, and is
	// at rest again. Stock's next click wipes it; a server takes no order from a
	// merc with an action under way. False while the action still runs.
	bool endInterruptedDoorAction(TacticalActor& actor);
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
