#ifndef JA2_FULL_ENGINE_COOP_CLIENT_HOVER_POLICY_H
#define JA2_FULL_ENGINE_COOP_CLIENT_HOVER_POLICY_H

#include "FullEngineCoopClientPresentationInput.h"

#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

// The actor whose name and health the co-op client's tactical view shows
// under the mouse (10.5b), as stock labels the soldier under the cursor
// (DrawSelectedUIAboveGuy): its name centred above it and, like stock's
// health bars on heads, how much life it has left. Stock picks the soldier
// whose sprite is under the cursor; the caller gives that box where it has the
// picture, else a stance-sized body box over the actor's feet stands in. The
// frontmost one (the lowest on screen) wins. Pure, so it is unit-tested
// without the renderer.

struct FullEngineCoopClientActorScreenBox
{
	std::int32_t footX = 0;
	std::int32_t footY = 0;
	std::int32_t left = 0;
	std::int32_t top = 0;
	std::int32_t right = 0;  // exclusive
	std::int32_t bottom = 0; // exclusive

	bool contains(std::int32_t x, std::int32_t y) const noexcept
	{
		return x >= left && x < right && y >= top && y < bottom;
	}
};

struct FullEngineCoopClientHoverLabel
{
	TacticalEntityId actor;
	bool hostile = false;
	std::int16_t life = 0;
	std::int16_t maximumLife = 0;
	std::array<std::uint16_t, TacticalActorDisplayNameCodeUnits> name{};
	std::size_t nameLength = 0;
	FullEngineCoopClientActorScreenBox body;
	// Stock's own label stands there already, so the overlay draws none.
	bool labelled = false;
};

// The actors the client draws: the passive UI's own pose rule.
inline bool IsFullEngineCoopClientDrawnActor(const TacticalActorSnapshot& actor,
	const TacticalWorldDimensions& dimensions) noexcept
{
	return actor.active && actor.inSector && dimensions.contains(actor.grid) &&
		actor.level >= 0 && actor.level <= 1 &&
		(actor.presentation.flags & TacticalActorRenderPosePresent) != 0;
}

// The renderer's placement of a soldier (renderworld.cpp): its world position
// projected, raised by the terrain height under it and by its own height
// adjustment (stock sets WALL_HEIGHT there on a roof). The box is sized for
// the stance the way stock's standing, crouched and prone frames are.
inline bool ProjectFullEngineCoopClientActorBody(
	const FullEngineCoopClientPresentationViewportTransform& transform,
	const TacticalActorSnapshot& actor, std::uint16_t terrainHeight,
	FullEngineCoopClientActorScreenBox& output) noexcept
{
	if (!transform.valid()) return false;
	const std::int64_t dx = std::int64_t(actor.presentation.worldXQ8) / TacticalWorldCoordinateScale -
		transform.renderCenterWorldX;
	const std::int64_t dy = std::int64_t(actor.presentation.worldYQ8) / TacticalWorldCoordinateScale -
		transform.renderCenterWorldY;
	const std::int64_t x = std::int64_t(transform.screenOriginX) + 2 * dx - 2 * dy - transform.renderWorldOffsetX;
	const std::int64_t y = std::int64_t(transform.screenOriginY) + dx + dy - transform.renderWorldOffsetY -
		terrainHeight - actor.presentation.heightAdjustment + transform.renderHeight;
	std::int32_t halfWidth = 12, height = 48;
	if (actor.stance == TacticalStance::Crouched) height = 32;
	else if (actor.stance == TacticalStance::Prone) { halfWidth = 20; height = 18; }
	constexpr std::int64_t Limit = (std::numeric_limits<std::int32_t>::max)() / 2;
	if (x < -Limit || x > Limit || y < -Limit || y > Limit) return false;
	output = {static_cast<std::int32_t>(x), static_cast<std::int32_t>(y),
		static_cast<std::int32_t>(x) - halfWidth, static_cast<std::int32_t>(y) - height,
		static_cast<std::int32_t>(x) + halfWidth, static_cast<std::int32_t>(y) + 4};
	return true;
}

// The label for the drawn actor under (mouseX, mouseY), or none: only over
// the viewport, the frontmost body box wins (its feet lowest on screen).
// `terrainHeight(grid, height)` reads the static map's height at a grid;
// `picture(actor, box)` puts the box of the actor's drawn picture in place of
// the body box, when there is one.
struct FullEngineCoopClientNoPictureBox
{
	void operator()(const TacticalActorSnapshot&, FullEngineCoopClientActorScreenBox&) const noexcept {}
};
template <class TerrainHeight, class PictureBox = FullEngineCoopClientNoPictureBox>
bool ChooseFullEngineCoopClientHoverLabel(const TacticalWorldSnapshot& snapshot,
	const FullEngineCoopClientPresentationViewportTransform& transform,
	std::int32_t mouseX, std::int32_t mouseY, TerrainHeight terrainHeight,
	FullEngineCoopClientHoverLabel& output, PictureBox picture = {}) noexcept
{
	FullEngineCoopClientHoverLabel candidate;
	if (!transform.valid() || mouseX < transform.viewportLeft || mouseX >= transform.viewportRight ||
		mouseY < transform.viewportTop || mouseY >= transform.viewportBottom)
	{
		output = candidate;
		return true;
	}
	const TacticalActorSnapshot* best = nullptr;
	FullEngineCoopClientActorScreenBox bestBody;
	for (const TacticalActorSnapshot& actor : snapshot.actors())
	{
		std::uint16_t height = 0;
		FullEngineCoopClientActorScreenBox body;
		if (!IsFullEngineCoopClientDrawnActor(actor, snapshot.dimensions()) ||
			!terrainHeight(actor.grid, height) ||
			!ProjectFullEngineCoopClientActorBody(transform, actor, height, body))
			continue;
		picture(actor, body);
		if (!body.contains(mouseX, mouseY) || (best && body.footY <= bestBody.footY))
			continue;
		best = &actor;
		bestBody = body;
	}
	if (best)
	{
		candidate.actor = best->id;
		candidate.hostile = best->hostileToPlayerTeam;
		candidate.life = best->life;
		candidate.maximumLife = best->maximumLife;
		candidate.name = best->presentation.displayNameUtf16;
		while (candidate.nameLength < candidate.name.size() && candidate.name[candidate.nameLength])
			++candidate.nameLength;
		candidate.body = bestBody;
	}
	output = candidate;
	return true;
}

#endif
