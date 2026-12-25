#include "CoopClientSceneStage.h"

#include "FullEngineCoopClientPresentationActorProxyBank.h"
#include "FullEngineCoopClientPresentationMapPlan.h"
#include "FullEngineCoopClientPresentationStaticGeometry.h"

#include "Animation Control.h"
#include "Animation Data.h"
#include "GameSettings.h"
#include "Interface.h"
#include "Isometric Utils.h"
#include "local.h"
#include "Overhead.h"
#include "Render Fun.h"
#include "renderworld.h"
#include "Sound Control.h"
#include "structure.h"
#include "Structure Internals.h"
#include "tiledef.h"
#include "worlddef.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <utility>

// Stock's pictures for people with empty hands or a pistol (Animation Control.cpp).
extern UINT16 gusNothingBreath[];
extern UINT16 gubAnimSurfaceItemSubIndex[ TOTALBODYTYPES ][ NUMANIMATIONSTATES ];

namespace
{
using namespace CoopSession;

// Any number that no world of the server has at the same time.
constexpr std::uint64_t SceneWorld = 1;
// Stock's special codes in gusAnimInst: from here on they are no pictures.
constexpr UINT16 FirstCode = 399;
constexpr UINT16 SlapLands = 759;

struct Look
{
	UINT16 state = STANDING;
	UINT16 surface = INVALID_ANIMATION_SURFACE;
};

UINT16 SurfaceOf(std::uint8_t body, UINT16 state) noexcept
{
	if (body >= TOTALBODYTYPES || state >= NUMANIMATIONSTATES) return INVALID_ANIMATION_SURFACE;
	UINT16 surface = gubAnimSurfaceIndex[body][state];
	if (body <= REGFEMALE)
	{
		const UINT16 empty = state == STANDING ? gusNothingBreath[body] : gubAnimSurfaceItemSubIndex[body][state];
		if (empty < NUMANIMATIONSURFACETYPES) surface = empty;
	}
	if (surface >= NUMANIMATIONSURFACETYPES || !gAnimSurfaceDatabase[surface].uiNumFramesPerDir) return INVALID_ANIMATION_SURFACE;
	return surface;
}

// The first of stock's animations for this that the body has.
Look LookFor(std::uint8_t body, CoopSceneMove move) noexcept
{
	static constexpr std::array<UINT16, 4> Standing{STANDING, STANDING, STANDING, STANDING},
		Walking{WALKING, WALKING, WALKING, WALKING}, Slapping{QUEEN_SLAP, QUEEN_SLAP, PUNCH, PUNCH},
		Slapped{SLAP_HIT, SLAP_HIT, GENERIC_HIT_STAND, GENERIC_HIT_STAND},
		Shooting{SHOOT_RIFLE_STAND, SHOOT_RIFLE_STAND, SHOOT_RIFLE_STAND, SHOOT_RIFLE_STAND},
		Falling{JFK_HITDEATH, CIV_DIE2, FALLBACK_HIT_DEATH, GENERIC_HIT_DEATH},
		Punching{PUNCH, PUNCH, PUNCH, PUNCH}, Struck{GENERIC_HIT_STAND, GENERIC_HIT_STAND, SLAP_HIT, SLAP_HIT};
	const auto& states = move == CoopSceneMove::Walk ? Walking : move == CoopSceneMove::Slap ? Slapping :
		move == CoopSceneMove::Slapped ? Slapped : move == CoopSceneMove::Shoot ? Shooting :
		move == CoopSceneMove::Falls ? Falling : move == CoopSceneMove::Punch ? Punching :
		move == CoopSceneMove::Struck ? Struck : Standing;
	for (const UINT16 state : states)
	{
		const Look look{state, SurfaceOf(body, state)};
		if (look.surface != INVALID_ANIMATION_SURFACE) return look;
	}
	return {};
}

// Stock's TacticalActorAnimationFrames for people who only know eight directions.
UINT16 PictureAt(UINT16 surface, UINT16 picture, std::uint8_t direction) noexcept
{
	const AnimationSurfaceType& pictures = gAnimSurfaceDatabase[surface];
	if (pictures.ubFlags & ANIM_DATA_FLAG_NOFRAMES) picture = 0;
	const UINT32 most = pictures.uiNumFramesPerDir;
	UINT32 side = gOneCDirection[direction & 7u];
	if (pictures.uiNumDirections == 4) side /= 2;
	else if (pictures.uiNumDirections < 8) side = 0;
	return static_cast<UINT16>((std::min<UINT32>)(picture, most - 1) + most * side);
}

bool Blocked(INT32 grid) noexcept
{
	for (const STRUCTURE* at = GetMapElement(grid).pStructureHead; at; at = at->pNext)
		if (at->sCubeOffset == STRUCTURE_ON_GROUND && !(at->fFlags & STRUCTURE_PASSABLE) && (at->fFlags & STRUCTURE_BLOCKSMOVES))
			return true;
	return false;
}

// A wall stands on the tile's south edge (the TOP_LEFT ones) or on its east edge.
bool WalledOff(INT32 grid, bool southEdge) noexcept
{
	for (const STRUCTURE* at = GetMapElement(grid).pStructureHead; at; at = at->pNext)
	{
		// Doors stand open for whoever plays in the scene.
		if (at->sCubeOffset != STRUCTURE_ON_GROUND || !(at->fFlags & STRUCTURE_WALLSTUFF) || (at->fFlags & STRUCTURE_ANYDOOR) ||
			(at->fFlags & STRUCTURE_PASSABLE)) continue;
		const bool south = at->ubWallOrientation == INSIDE_TOP_LEFT || at->ubWallOrientation == OUTSIDE_TOP_LEFT;
		const bool east = at->ubWallOrientation == INSIDE_TOP_RIGHT || at->ubWallOrientation == OUTSIDE_TOP_RIGHT;
		if (southEdge ? south : east) return true;
	}
	return false;
}

INT32 Beside(INT32 grid, std::uint8_t direction) noexcept
{
	return grid + CoopSceneRowStep[direction] * CoopSceneMapSide + CoopSceneColumnStep[direction];
}

bool StraightOpen(INT32 from, std::uint8_t direction, INT32 end) noexcept
{
	const INT32 to = Beside(from, direction);
	if (TileIsOutOfBounds(from) || TileIsOutOfBounds(to) || (to != end && Blocked(to))) return false;
	switch (direction)
	{
		case NORTH: return !WalledOff(to, true);
		case SOUTH: return !WalledOff(from, true);
		case EAST: return !WalledOff(from, false);
		case WEST: return !WalledOff(to, false);
		default: return false;
	}
}

bool StepOpen(INT32 from, std::uint8_t direction, INT32 end) noexcept
{
	if (direction % 2 == 0) return StraightOpen(from, direction, end);
	// A corner is passed only where both ways round it are open.
	const std::uint8_t before = static_cast<std::uint8_t>(direction - 1), after = static_cast<std::uint8_t>((direction + 1) % 8);
	return StraightOpen(from, before, end) && StraightOpen(Beside(from, before), after, end) &&
		StraightOpen(from, after, end) && StraightOpen(Beside(from, after), before, end);
}
}

struct CoopClientSceneStage::World
{
	CoopScene scene;
	TacticalSectorSnapshot sector;
	TacticalWorldDimensions size;
	FullEngineCoopClientPresentationMapPlan plan;
	FullEngineCoopClientPresentationStaticGeometry geometry;
	FullEngineCoopClientPresentationActorProxyBank people;
	std::vector<CoopScenePose> shown;
	bool drawn = false, reported = false;

	// What the tactical view had.
	bool changed = false;
	BOOLEAN logicalBodies = FALSE;
	SoldierID selected = NOBODY;
	INT16 level = 0, height = 0;
	UINT32 roofs = 0;

	~World()
	{
		people.teardown();
		geometry.teardown();
		if (!changed) return;
		gGameSettings.fOptions[TOPTION_USE_LOGICAL_BODYTYPES] = logicalBodies;
		gusSelectedSoldier = selected;
		gsInterfaceLevel = level;
		gsRenderHeight = height;
		gTacticalStatus.uiFlags = (gTacticalStatus.uiFlags & ~static_cast<UINT32>(SHOW_ALL_ROOFS)) | roofs;
		SetRenderFlags(RENDER_FLAG_FULL);
	}

	bool load()
	{
		size.columns = size.rows = CoopSceneMapSide;
		sector.x = 1;
		sector.y = 1;
		sector.z = 0;
		sector.loaded = true;
		if (!AssignTacticalMapAssetKey(sector.mapAssetKey, scene.map.c_str(), scene.map.size() + 1)) return false;
		const auto read = ReadFullEngineCoopClientPresentationMapAsset(sector, size, plan);
		if (read != FullEngineCoopClientPresentationMapPlanResult::Success)
		{
			std::fprintf(stderr, "[co-op client] scene map cannot be read: %s\n",
				FullEngineCoopClientPresentationMapPlanResultName(read));
			return false;
		}
		TacticalWorldLightingSnapshot light;
		light.ambientLightLevel = scene.light;
		const auto loaded = geometry.load(plan, light);
		if (loaded != FullEngineCoopClientPresentationStaticGeometryResult::Success)
		{
			std::fprintf(stderr, "[co-op client] scene map cannot be shown: %s\n",
				FullEngineCoopClientPresentationStaticGeometryResultName(loaded));
			return false;
		}
		logicalBodies = gGameSettings.fOptions[TOPTION_USE_LOGICAL_BODYTYPES];
		selected = gusSelectedSoldier;
		level = gsInterfaceLevel;
		height = gsRenderHeight;
		roofs = gTacticalStatus.uiFlags & SHOW_ALL_ROOFS;
		changed = true;
		gGameSettings.fOptions[TOPTION_USE_LOGICAL_BODYTYPES] = FALSE;
		gusSelectedSoldier = NOBODY;
		gsInterfaceLevel = 0;
		gsRenderHeight = plan.playAreaHeight();
		gTacticalStatus.uiFlags &= ~static_cast<UINT32>(SHOW_ALL_ROOFS);

		// Into every room where something happens.
		std::vector<UINT16> rooms;
		const auto look = [&](std::int32_t grid) {
			if (grid < 0 || !gusWorldRoomInfo || !gusWorldRoomInfo[grid]) return;
			if (std::find(rooms.begin(), rooms.end(), gusWorldRoomInfo[grid]) == rooms.end()) rooms.push_back(gusWorldRoomInfo[grid]);
		};
		look(scene.camera);
		for (const CoopScenePerson& person : scene.people) look(person.grid);
		for (const CoopSceneBeat& beat : scene.beats) look(beat.grid);
		std::sort(rooms.begin(), rooms.end());
		const auto open = std::make_unique<CoopRevealedRooms>();
		for (const UINT16 room : rooms)
			if (open->count < open->rooms.size()) open->rooms[open->count++] = room;
		(void)geometry.revealRooms(*open);

		const INT16 x = static_cast<INT16>(scene.camera % CoopSceneMapSide * CELL_X_SIZE + CELL_X_SIZE / 2);
		const INT16 y = static_cast<INT16>(scene.camera / CoopSceneMapSide * CELL_Y_SIZE + CELL_Y_SIZE / 2);
		if (!ApplyScrollingForStaticPresentation(x, y, TRUE, FALSE)) return false;
		InvalidateWorldRedundency();
		SetRenderFlags(RENDER_FLAG_FULL);
		return true;
	}

	bool place(const CoopScenePlayer& player)
	{
		std::vector<TacticalActorSnapshot> actors;
		for (std::size_t i = 0; i < player.size() && i < scene.people.size(); ++i)
		{
			const CoopScenePose& pose = player.pose(i);
			const CoopScenePerson& person = scene.people[i];
			const Look look = LookFor(person.body, pose.move);
			if (pose.gone || pose.grid < 0 || look.surface == INVALID_ANIMATION_SURFACE) continue;
			TacticalActorSnapshot actor;
			actor.id = {static_cast<std::uint16_t>(i), 1};
			actor.team = person.files == CoopSceneVoice::Merc ? OUR_TEAM : CIV_TEAM;
			actor.profile = person.profile;
			actor.grid = pose.grid;
			actor.direction = pose.direction;
			actor.animation = look.state;
			actor.life = actor.maximumLife = actor.breath = actor.maximumBreath = 100;
			actor.active = actor.inSector = true;
			auto& picture = actor.presentation;
			picture.bodyType = person.body;
			picture.flags = TacticalActorRenderPosePresent;
			picture.animationDirection = static_cast<std::int8_t>(pose.direction);
			picture.worldXQ8 = static_cast<std::int32_t>(std::lround(pose.x * TacticalWorldCoordinateScale));
			picture.worldYQ8 = static_cast<std::int32_t>(std::lround(pose.y * TacticalWorldCoordinateScale));
			picture.animationSurface = look.surface;
			picture.animationFrame = PictureAt(look.surface, pose.picture, pose.direction);
			const auto paint = [&](std::size_t palette, std::uint8_t flag, std::uint8_t& index) {
				if (person.palettes[palette] == 255) return;
				picture.flags = static_cast<std::uint8_t>(picture.flags | flag);
				index = person.palettes[palette];
			};
			paint(0, TacticalActorHeadPalettePresent, picture.headPaletteIndex);
			paint(1, TacticalActorSkinPalettePresent, picture.skinPaletteIndex);
			paint(2, TacticalActorVestPalettePresent, picture.vestPaletteIndex);
			paint(3, TacticalActorPantsPalettePresent, picture.pantsPaletteIndex);
			actors.push_back(std::move(actor));
		}
		TacticalWorldLightingSnapshot light;
		light.ambientLightLevel = scene.light;
		TacticalWorldSnapshot snapshot;
		const auto made = TacticalWorldSnapshot::create(SceneWorld, size, sector, {}, std::move(actors), snapshot,
			TacticalWorldSnapshot::DefaultMaximumActors, light);
		const auto placed = made == TacticalSnapshotCreateError::None ? people.materialize(snapshot) :
			FullEngineCoopClientPresentationActorProxyResult::InvalidSnapshot;
		if (placed == FullEngineCoopClientPresentationActorProxyResult::Success) return true;
		if (!reported)
			std::fprintf(stderr, "[co-op client] somebody in the scene cannot be drawn: %s\n",
				FullEngineCoopClientPresentationActorProxyResultName(placed));
		reported = true;
		// Later pictures may fail once; the one drawn before stands a little longer.
		return drawn;
	}
};

CoopClientSceneStage::CoopClientSceneStage() noexcept = default;
CoopClientSceneStage::~CoopClientSceneStage() = default;

bool CoopClientSceneStage::open(const CoopScene& scene) noexcept
{
	close();
	try
	{
		world_ = std::make_unique<World>();
		world_->scene = scene;
		if (world_->load()) return true;
	}
	catch (...) {}
	close();
	return false;
}

void CoopClientSceneStage::close() noexcept { world_.reset(); }

CoopSceneMotion CoopClientSceneStage::motion(std::uint8_t person, CoopSceneMove move) const
{
	CoopSceneMotion motion;
	if (!world_ || person >= world_->scene.people.size()) return motion;
	const std::uint8_t body = world_->scene.people[person].body;
	const Look look = LookFor(body, move);
	if (look.surface == INVALID_ANIMATION_SURFACE) return motion;
	bool landed = false;
	for (std::size_t i = 0; i < MAX_FRAMES_PER_ANIM; ++i)
	{
		const UINT16 code = gusAnimInst[look.state][i];
		// Again from the start, or something else after it.
		if (code == 999 || code == 499 || code == 440) break;
		if (code == SlapLands && !landed)
		{
			motion.lands = motion.pictures.size();
			landed = true;
		}
		if (code == 0 || code >= FirstCode) continue;
		motion.pictures.push_back(static_cast<std::uint16_t>(code - 1));
	}
	if (motion.pictures.empty()) motion.pictures.push_back(0);
	if (!landed) motion.lands = move == CoopSceneMove::Shoot ? 0 : motion.pictures.size() / 2;
	INT16 speed = gAnimControl[look.state].sSpeed;
	if (move == CoopSceneMove::Stand) speed = 200;
	if (move == CoopSceneMove::Walk)
	{
		// TacticalActorAnimationTiming's walking: a floor, somebody rested and fairly agile.
		speed = static_cast<INT16>(35 + (std::max<INT16>)(gubAnimWalkSpeeds[body].sSpeed, 0));
		if (gubAnimWalkSpeeds[body].dMovementChange > 0) motion.distance = gubAnimWalkSpeeds[body].dMovementChange;
	}
	motion.milliseconds = static_cast<std::uint32_t>((std::max<int>)(speed, 20));
	return motion;
}

std::vector<std::int32_t> CoopClientSceneStage::route(std::int32_t from, std::int32_t to) const
{
	if (!world_) return {};
	return CoopSceneRoute(from, to, CoopSceneMapSide, [to](std::int32_t tile, std::uint8_t direction) {
		return StepOpen(tile, direction, to);
	});
}

bool CoopClientSceneStage::draw(const CoopScenePlayer& player) noexcept
{
	if (!world_) return false;
	try
	{
		World& world = *world_;
		std::vector<CoopScenePose> now;
		for (std::size_t i = 0; i < player.size(); ++i) now.push_back(player.pose(i));
		const auto same = [](const CoopScenePose& left, const CoopScenePose& right) {
			return left.move == right.move && left.picture == right.picture && left.direction == right.direction &&
				left.grid == right.grid && left.x == right.x && left.y == right.y && left.gone == right.gone;
		};
		if (!world.drawn || now.size() != world.shown.size() || !std::equal(now.begin(), now.end(), world.shown.begin(), same))
		{
			if (!world.place(player)) return false;
			world.shown = std::move(now);
		}
		// Panels and boxes stood on the last picture: always the whole view again.
		SetRenderFlags(RENDER_FLAG_FULL);
		if (!RenderWorldForStaticPresentation()) return false;
		world.drawn = true;
		return true;
	}
	catch (...) { return false; }
}
