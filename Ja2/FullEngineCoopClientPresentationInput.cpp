#include "FullEngineCoopClientPresentationInput.h"

#include <Multiplayer/CoopTacticalProtocol.h>

#include <limits>

namespace
{
bool PresentedAtGrid(const TacticalActorSnapshot& actor,
	const TacticalWorldDimensions& dimensions, std::int32_t grid, std::int8_t level) noexcept
{
	return actor.active && actor.inSector && actor.grid == grid &&
		dimensions.contains(actor.grid) && actor.level == level && level >= 0 && level <= 1 &&
		actor.direction < 8 &&
		(actor.presentation.flags & TacticalActorRenderPosePresent) != 0;
}

bool ValidAssignedActors(const TacticalWorldSnapshot& snapshot,
	const TacticalEntityId* assignedActors,
	std::size_t assignedActorCount) noexcept
{
	if (assignedActorCount >
			CoopSession::MaximumCoopTacticalAssignedActors ||
		(assignedActorCount != 0 && assignedActors == nullptr))
		return false;
	bool haveTeam = false;
	std::uint8_t team = 0;
	for (std::size_t index = 0; index < assignedActorCount; ++index)
	{
		if (!assignedActors[index].valid() ||
			(index != 0 &&
			 !(assignedActors[index - 1] < assignedActors[index])))
			return false;
		const TacticalActorSnapshot* const actor =
			snapshot.find(assignedActors[index]);
		if (actor == nullptr || !actor->active || !actor->inSector ||
			(actor->presentation.flags & TacticalActorRenderPosePresent) == 0 ||
			(haveTeam && actor->team != team))
			return false;
		team = actor->team;
		haveTeam = true;
	}
	return true;
}

bool ContainsActor(const TacticalEntityId* actors, std::size_t count,
	TacticalEntityId sought) noexcept
{
	for (std::size_t index = 0; index < count; ++index)
		if (actors[index] == sought) return true;
	return false;
}
}

bool FullEngineCoopClientPresentationViewportTransform::valid() const noexcept
{
	return viewportLeft >= 0 && viewportTop >= 0 &&
		viewportRight > viewportLeft && viewportBottom > viewportTop &&
		screenOriginX >= viewportLeft && screenOriginX < viewportRight &&
		screenOriginY >= viewportTop && screenOriginY < viewportBottom &&
		renderCenterWorldX >= 0 && renderCenterWorldY >= 0;
}

FullEngineCoopClientPresentationGridHitResult
ResolveFullEngineCoopClientPresentationGrid(
	const FullEngineCoopClientPresentationViewportTransform& transform,
	const TacticalWorldDimensions& dimensions,
	std::int32_t screenX,
	std::int32_t screenY,
	std::int32_t& destinationGrid) noexcept
{
	using Result = FullEngineCoopClientPresentationGridHitResult;
	if (!transform.valid() || !dimensions.valid())
		return Result::InvalidInput;
	if (screenX < transform.viewportLeft ||
		screenX >= transform.viewportRight ||
		screenY < transform.viewportTop ||
		screenY >= transform.viewportBottom)
		return Result::OutsideViewport;

	// The renderer projects a world delta as (2x - 2y, x + y), then
	// subtracts its render-world offset.  Keep the historical +2 inverse
	// rounding used by FromScreenToCellCoordinates so click ownership agrees
	// with the native renderer at diamond boundaries.
	const std::int64_t deltaScreenX =
		static_cast<std::int64_t>(screenX) - transform.screenOriginX +
		transform.renderWorldOffsetX;
	const std::int64_t deltaScreenY =
		static_cast<std::int64_t>(screenY) - transform.screenOriginY +
		transform.renderWorldOffsetY - transform.renderHeight;
	const std::int64_t deltaWorldX =
		(deltaScreenX + 2 * deltaScreenY + 2) / 4;
	const std::int64_t deltaWorldY =
		(2 * deltaScreenY - deltaScreenX + 2) / 4;
	const std::int64_t worldX =
		static_cast<std::int64_t>(transform.renderCenterWorldX) + deltaWorldX;
	const std::int64_t worldY =
		static_cast<std::int64_t>(transform.renderCenterWorldY) + deltaWorldY;
	if (worldX < 0 || worldY < 0)
		return Result::OutsideWorld;

	const std::int64_t column = worldX / TacticalWorldCellSize;
	const std::int64_t row = worldY / TacticalWorldCellSize;
	if (column < 0 || column >= dimensions.columns ||
		row < 0 || row >= dimensions.rows)
		return Result::OutsideWorld;
	const std::int64_t grid = row * dimensions.columns + column;
	if (grid < 0 ||
		grid > (std::numeric_limits<std::int32_t>::max)() ||
		!dimensions.contains(static_cast<std::int32_t>(grid)))
		return Result::OutsideWorld;

	destinationGrid = static_cast<std::int32_t>(grid);
	return Result::Success;
}

FullEngineCoopClientPresentationGridHitResult
ResolveFullEngineCoopClientPresentationGrid(
	const FullEngineCoopClientPresentationViewportTransform& transform,
	const TacticalWorldDimensions& dimensions,
	const FullEngineCoopClientPresentationGround& ground,
	std::int32_t screenX,
	std::int32_t screenY,
	std::int32_t& destinationGrid) noexcept
{
	using Result = FullEngineCoopClientPresentationGridHitResult;
	if (!ground.height || ground.level < 0 || ground.level > 1 || ground.roofHeight < 0)
		return Result::InvalidInput;
	FullEngineCoopClientPresentationViewportTransform drawn = transform;
	{
		// The view is drawn for the height people walk at.
		std::int32_t grid = -1;
		std::uint16_t own = 0;
		drawn.renderHeight = 0;
		if (ResolveFullEngineCoopClientPresentationGrid(drawn, dimensions, screenX, screenY, grid) == Result::Success &&
			ground.height(grid, own, ground.context) &&
			own == transform.renderHeight - ground.level * ground.roofHeight)
		{
			destinationGrid = grid;
			return Result::Success;
		}
	}
	for (std::int32_t height = (std::numeric_limits<std::uint8_t>::max)(); height >= 0; --height)
	{
		std::int32_t grid = -1;
		std::uint16_t own = 0;
		drawn.renderHeight = transform.renderHeight - ground.level * ground.roofHeight - height;
		const Result result = ResolveFullEngineCoopClientPresentationGrid(drawn, dimensions, screenX, screenY, grid);
		if (result == Result::InvalidInput || result == Result::OutsideViewport) return result;
		if (result != Result::Success || !ground.height(grid, own, ground.context) || own != height) continue;
		destinationGrid = grid;
		return Result::Success;
	}
	// The view is drawn lower by the height of its own ground and roofs.
	drawn.renderHeight = 0;
	return ResolveFullEngineCoopClientPresentationGrid(drawn, dimensions, screenX, screenY, destinationGrid);
}

bool ResolveFullEngineCoopClientAssignedActorAtGrid(
	const TacticalWorldSnapshot& snapshot,
	const TacticalEntityId* assignedActors,
	std::size_t assignedActorCount,
	TacticalEntityId preferredActor,
	std::int32_t grid,
	std::int8_t level,
	TacticalEntityId& output) noexcept
{
	const TacticalWorldDimensions& dimensions = snapshot.dimensions();
	if (!dimensions.contains(grid) ||
		!ValidAssignedActors(snapshot, assignedActors, assignedActorCount))
		return false;
	if (preferredActor.valid() &&
		ContainsActor(assignedActors, assignedActorCount, preferredActor))
	{
		const TacticalActorSnapshot* const actor = snapshot.find(preferredActor);
		if (actor != nullptr && PresentedAtGrid(*actor, dimensions, grid, level))
		{
			output = preferredActor;
			return true;
		}
	}
	for (std::size_t index = 0; index < assignedActorCount; ++index)
	{
		const TacticalActorSnapshot* const actor =
			snapshot.find(assignedActors[index]);
		if (actor == nullptr || !PresentedAtGrid(*actor, dimensions, grid, level))
			continue;
		output = assignedActors[index];
		return true;
	}
	return false;
}

bool ResolveFullEngineCoopClientHostileActorAtGrid(
	const TacticalWorldSnapshot& snapshot,
	TacticalEntityId selectedActor,
	TacticalEntityId preferredTarget,
	std::int32_t grid,
	std::int8_t level,
	TacticalEntityId& output) noexcept
{
	const TacticalWorldDimensions& dimensions = snapshot.dimensions();
	if (!selectedActor.valid() || snapshot.find(selectedActor) == nullptr ||
		!dimensions.contains(grid))
		return false;
	const auto eligible = [&](const TacticalActorSnapshot* actor) noexcept {
		return actor != nullptr && actor->id != selectedActor &&
			PresentedAtGrid(*actor, dimensions, grid, level) && actor->life > 0 &&
			actor->hostileToPlayerTeam;
	};
	const TacticalActorSnapshot* const retained = snapshot.find(preferredTarget);
	if (eligible(retained))
	{
		output = retained->id;
		return true;
	}
	for (const TacticalActorSnapshot& actor : snapshot.actors())
	{
		if (!eligible(&actor)) continue;
		output = actor.id;
		return true;
	}
	return false;
}
