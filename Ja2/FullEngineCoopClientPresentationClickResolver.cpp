#include "FullEngineCoopClientPresentationClickResolver.h"

#include "FullEngineCoopClientPresentationInput.h"
#include "FullEngineCoopClientPresentationPassiveUi.h"

namespace
{
bool ValidLayout(const FullEngineCoopClientPassiveUiLayout& layout) noexcept
{
	return layout.screenWidth > 0 && layout.screenHeight > 0 &&
		layout.panel.valid() && layout.radar.valid() &&
		layout.panel.right <= layout.screenWidth &&
		layout.panel.bottom <= layout.screenHeight &&
		layout.radar.right <= layout.screenWidth &&
		layout.radar.bottom <= layout.screenHeight &&
		layout.panel.right - layout.panel.left >=
			FullEngineCoopClientPassiveUiMinimumPanelWidth &&
		layout.panel.bottom - layout.panel.top >=
			FullEngineCoopClientPassiveUiMinimumPanelHeight;
}
}

bool ResolveFullEngineCoopClientPresentationClick(
	const FullEngineCoopClientPassiveUiModel& model,
	const FullEngineCoopClientPassiveUiLayout& layout,
	const FullEngineCoopClientPresentationRadarTransform& radar,
	const FullEngineCoopClientPresentationViewportTransform& viewport,
	std::int32_t screenX,
	std::int32_t screenY,
	FullEngineCoopClientPresentationClick& output,
	const FullEngineCoopClientPresentationLootModel* loot,
	const FullEngineCoopClientPresentationGround* ground) noexcept
{
	if (model.worldGeneration == 0 || !model.dimensions.valid() || !ValidLayout(layout) || !viewport.valid())
		return false;
	if (!radar.valid() || radar.radarLeft != layout.radar.left ||
		radar.radarTop != layout.radar.top ||
		radar.radarRight != layout.radar.right ||
		radar.radarBottom != layout.radar.bottom)
		return false;

	FullEngineCoopClientPresentationClick candidate;
	std::int32_t grid = -1;
	const auto radarResult = ResolveFullEngineCoopClientPresentationRadarGrid(
		radar, model.dimensions, screenX, screenY, grid);
	if (radarResult ==
		FullEngineCoopClientPresentationGridHitResult::Success)
	{
		candidate.kind =
			FullEngineCoopClientPresentationClickKind::RadarGrid;
		candidate.grid = grid;
		output = candidate;
		return true;
	}
	// A point in the drawn radar whose inverse lands outside the authority map
	// remains a consumed radar miss. It must never fall through into a movement
	// click merely because the native layout overlaps the tactical viewport.
	if (radarResult !=
		FullEngineCoopClientPresentationGridHitResult::OutsideViewport)
		return false;

	if (loot && loot->captionRect.contains(screenX, screenY)) return false;
	if (loot)
		candidate.hasLoot = HitTestFullEngineCoopClientPresentationLoot(
			*loot, screenX, screenY, candidate.loot);
	const auto tile = ground
		? ResolveFullEngineCoopClientPresentationGrid(viewport, model.dimensions, *ground, screenX, screenY, grid)
		: ResolveFullEngineCoopClientPresentationGrid(viewport, model.dimensions, screenX, screenY, grid);
	if (tile != FullEngineCoopClientPresentationGridHitResult::Success && !candidate.hasLoot)
		return false;
	if (ground) candidate.level = ground->level;
	candidate.kind = FullEngineCoopClientPresentationClickKind::WorldGrid;
	candidate.grid = grid;
	output = candidate;
	return true;
}
