#include "FullEngineCoopClientPresentationClickResolver.h"

#include "FullEngineCoopClientPresentationInput.h"
#include "FullEngineCoopClientPresentationPassiveUi.h"

bool ResolveFullEngineCoopClientPresentationClick(
	const FullEngineCoopClientPassiveUiModel& model,
	const FullEngineCoopClientPassiveUiLayout& layout,
	const FullEngineCoopClientPresentationViewportTransform& viewport,
	std::int32_t screenX,
	std::int32_t screenY,
	FullEngineCoopClientPresentationClick& output,
	const FullEngineCoopClientPresentationGround* ground) noexcept
{
	if (model.worldGeneration == 0 || !model.dimensions.valid() || !layout.valid() || !viewport.valid())
		return false;
	// The radar lies over the view: what is under it is not meant.
	if (layout.radar.contains(screenX, screenY)) return false;

	std::int32_t grid = -1;
	const auto tile = ground
		? ResolveFullEngineCoopClientPresentationGrid(viewport, model.dimensions, *ground, screenX, screenY, grid)
		: ResolveFullEngineCoopClientPresentationGrid(viewport, model.dimensions, screenX, screenY, grid);
	if (tile != FullEngineCoopClientPresentationGridHitResult::Success) return false;
	FullEngineCoopClientPresentationClick candidate;
	if (ground) candidate.level = ground->level;
	candidate.kind = FullEngineCoopClientPresentationClickKind::WorldGrid;
	candidate.grid = grid;
	output = candidate;
	return true;
}
