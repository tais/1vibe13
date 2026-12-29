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
// frontmost one (the lowest on screen) wins. Tanks, vehicles and the creature queen
// have a body box as big as their picture, and people beside one go before it. Pure,
// so it is unit-tested without the renderer.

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

// The bodies whose picture is far wider than a person's, by stock's numbers
// (SoldierBodyTypes, checked where the bodies are drawn). The boxes are what
// their pictures (Anims.slf) take up around the foot in most directions.
enum class FullEngineCoopClientBigBody : std::uint8_t
{
	CreatureQueen = 10,
	Humvee = 22, TankNorthWest, TankNorthEast, Eldorado, IceCreamTruck, Jeep, CombatJeep
};

inline bool FullEngineCoopClientBigBodyBox(std::uint8_t bodyType, FullEngineCoopClientActorScreenBox& box) noexcept
{
	switch (static_cast<FullEngineCoopClientBigBody>(bodyType))
	{
		case FullEngineCoopClientBigBody::CreatureQueen: box = {0, 0, -61, -107, 135, 45}; return true;
		case FullEngineCoopClientBigBody::TankNorthWest:
		case FullEngineCoopClientBigBody::TankNorthEast: box = {0, 0, -100, -80, 87, 66}; return true;
		case FullEngineCoopClientBigBody::Humvee:
		case FullEngineCoopClientBigBody::CombatJeep: box = {0, 0, -69, -50, 60, 45}; return true;
		case FullEngineCoopClientBigBody::Eldorado: box = {0, 0, -74, -48, 73, 50}; return true;
		case FullEngineCoopClientBigBody::IceCreamTruck: box = {0, 0, -68, -81, 60, 44}; return true;
		case FullEngineCoopClientBigBody::Jeep: box = {0, 0, -53, -45, 47, 32}; return true;
		default: return false;
	}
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
	FullEngineCoopClientActorScreenBox body{0, 0, -12, -48, 12, 4};
	if (!FullEngineCoopClientBigBodyBox(actor.presentation.bodyType, body))
	{
		if (actor.stance == TacticalStance::Crouched) body.top = -32;
		else if (actor.stance == TacticalStance::Prone) { body.left = -20; body.right = 20; body.top = -18; }
	}
	constexpr std::int64_t Limit = (std::numeric_limits<std::int32_t>::max)() / 2;
	if (x < -Limit || x > Limit || y < -Limit || y > Limit) return false;
	output = {static_cast<std::int32_t>(x), static_cast<std::int32_t>(y),
		static_cast<std::int32_t>(x) + body.left, static_cast<std::int32_t>(y) + body.top,
		static_cast<std::int32_t>(x) + body.right, static_cast<std::int32_t>(y) + body.bottom};
	return true;
}

// The label for the drawn actor under (mouseX, mouseY), or none: only over
// the viewport, the frontmost body box wins (its feet lowest on screen), and
// a person's before a tank's.
// `terrainHeight(grid, height)` reads the static map's height at a grid;
// `picture(actor, box)` puts the box of the actor's drawn picture in place of
// the body box, when there is one. `counts(actor)` leaves people out.
struct FullEngineCoopClientNoPictureBox
{
	void operator()(const TacticalActorSnapshot&, FullEngineCoopClientActorScreenBox&) const noexcept {}
};
struct FullEngineCoopClientEverybodyCounts
{
	bool operator()(const TacticalActorSnapshot&) const noexcept { return true; }
};
template <class TerrainHeight, class PictureBox = FullEngineCoopClientNoPictureBox, class Counts = FullEngineCoopClientEverybodyCounts>
bool ChooseFullEngineCoopClientHoverLabel(const TacticalWorldSnapshot& snapshot,
	const FullEngineCoopClientPresentationViewportTransform& transform,
	std::int32_t mouseX, std::int32_t mouseY, TerrainHeight terrainHeight,
	FullEngineCoopClientHoverLabel& output, PictureBox picture = {}, Counts counts = {}) noexcept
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
	bool bestBig = false;
	for (const TacticalActorSnapshot& actor : snapshot.actors())
	{
		std::uint16_t height = 0;
		FullEngineCoopClientActorScreenBox body;
		const bool big = FullEngineCoopClientBigBodyBox(actor.presentation.bodyType, body);
		if (!IsFullEngineCoopClientDrawnActor(actor, snapshot.dimensions()) ||
			!terrainHeight(actor.grid, height) ||
			!ProjectFullEngineCoopClientActorBody(transform, actor, height, body))
			continue;
		picture(actor, body);
		if (!counts(actor) || !body.contains(mouseX, mouseY) ||
			(best && (big != bestBig ? big : body.footY <= bestBody.footY)))
			continue;
		best = &actor;
		bestBody = body;
		bestBig = big;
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

// Stock's N (CycleSoldierFindStack): the people under the mouse one after another, from the
// front one back, and behind the last the ground itself. It ends when the one it stands on is
// no longer under the mouse, on the ground when the mouse goes to another tile.
class FullEngineCoopClientHoverCycle
{
public:
	bool active() const noexcept { return count_ != 0; }
	bool counts(TacticalEntityId actor) const noexcept
	{
		return !active() || (current_ < count_ && people_[current_] == actor);
	}
	// `under(left)` gives the front one of those for whom left(id) holds, or an invalid id.
	template <class Under>
	bool next(std::int32_t tile, Under under)
	{
		if (!active())
		{
			while (count_ < people_.size())
			{
				const TacticalEntityId actor = under([this](TacticalEntityId id) {
					for (std::size_t i = 0; i < count_; ++i) if (people_[i] == id) return false;
					return true;
				});
				if (!actor.valid()) break;
				people_[count_++] = actor;
			}
			current_ = 0;
			if (!active()) return false;
		}
		current_ = current_ == count_ ? 0 : current_ + 1;
		tile_ = tile;
		return true;
	}
	// After every choice made with counts().
	void chosen(bool somebody, std::int32_t tile) noexcept
	{
		if (current_ < count_ ? !somebody : tile_ != tile) end();
	}
	void end() noexcept { count_ = current_ = 0; }

private:
	std::array<TacticalEntityId, 16> people_{};
	std::size_t count_ = 0, current_ = 0;
	std::int32_t tile_ = -1;
};

#endif
