#include "CoopClientLanding.h"

#include "CoopClientAnimations.h"
#include "CoopClientScenes.h"
#include "FullEngineCoopClientPresentationActorProxyBank.h"
#include "FullEngineCoopClientPresentationRuntime.h"
#include "FullEngineCoopClientRuntime.h"

#include "Animation Control.h"
#include "Animation Data.h"
#include "english.h"
#include "input.h"
#include "Isometric Utils.h"
#include "local.h"
#include "Render Fun.h"
#include "renderworld.h"
#include "Sound Control.h"
#include "soundman.h"
#include "TacticalActor.h"
#include "Utilities.h"
#include "video.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "vsurface.h"
#include "worlddef.h"

#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>

#include <Multiplayer/CoopLandingShow.h>
#include <Multiplayer/CoopScenes.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
using namespace CoopSession;

// Stock's order in the rope's script: the next one may come, this one walks away.
constexpr UINT16 OffTheRope = 467;
constexpr std::uint64_t RotorStep = 90;
constexpr double StepLength = 2.2;
constexpr std::uint64_t WalkStep = 45;

struct Rider
{
	TacticalEntityId id;
	std::int32_t grid = -1;
	std::uint16_t rope = INVALID_ANIMATION_SURFACE, walk = INVALID_ANIMATION_SURFACE;
	std::uint64_t drops = 0;
	bool done = false;
};

struct Landing
{
	bool shown = false;
	std::uint64_t world = 0, began = 0;
	CoopLanding what;
	CoopLandingShow show;
	std::vector<Rider> riders;
	std::vector<std::uint16_t> rope, steps;
	CoopClientAnimationLoan pictures;
	UINT32 noise = NO_SAMPLE;
	UINT32 shadow = 0;
	bool shadowLoaded = false;
	std::uint32_t volume = 0;
};

Landing& State()
{
	static Landing landing;
	return landing;
}

FullEngineCoopClientLegacyPresentationActorProxyServices& Services()
{
	static FullEngineCoopClientLegacyPresentationActorProxyServices services;
	return services;
}

const TacticalActorSnapshot* Find(const TacticalWorldSnapshot& snapshot, TacticalEntityId id) noexcept
{
	for (const TacticalActorSnapshot& actor : snapshot.actors())
		if (actor.id == id) return &actor;
	return nullptr;
}

double CentreX(std::int32_t grid) noexcept { return grid % WORLD_COLS * CELL_X_SIZE + CELL_X_SIZE / 2.0; }
double CentreY(std::int32_t grid) noexcept { return grid / WORLD_COLS * CELL_Y_SIZE + CELL_Y_SIZE / 2.0; }

bool Wear(TacticalActor& proxy, const TacticalActorSnapshot& actor, std::uint16_t state, std::uint16_t surface,
	std::uint16_t frame, double x, double y, std::uint8_t direction)
{
	const bool changed = proxy.animationPlayback().surface() != surface;
	proxy.animationPlayback().state() = state;
	proxy.animationPlayback().surface() = surface;
	proxy.animationPlayback().frame() = frame;
	proxy.position().setWorldCoordinates(static_cast<FLOAT>(x), static_cast<FLOAT>(y));
	proxy.position().direction() = direction;
	proxy.movement().animationDirection() = static_cast<INT8>(direction);
	proxy.movement().setHighResolutionFacing(direction, direction);
	proxy.awareness().setVisibilityAndRendered(TRUE);
	if (!changed) return true;
	TacticalActorPresentationSnapshot look = actor.presentation;
	look.animationSurface = surface;
	look.animationFrame = frame;
	return Services().prepareExactResources(proxy, look, true);
}

// As the server says the merc stands there.
void Undress(TacticalActor* proxy, const TacticalActorSnapshot& actor)
{
	if (!proxy) return;
	(void)Wear(*proxy, actor, actor.animation, actor.presentation.animationSurface, actor.presentation.animationFrame,
		static_cast<double>(actor.presentation.worldXQ8) / TacticalWorldCoordinateScale,
		static_cast<double>(actor.presentation.worldYQ8) / TacticalWorldCoordinateScale, actor.direction);
	proxy->movement().animationDirection() = actor.presentation.animationDirection;
}

void Close(Landing& landing) noexcept
{
	if (landing.noise != NO_SAMPLE && landing.noise != SOUND_ERROR) SoundStop(landing.noise);
	landing.noise = NO_SAMPLE;
	if (landing.shadowLoaded) DeleteVideoObjectFromIndex(landing.shadow);
	landing.shadowLoaded = false;
	landing.riders.clear();
	landing.pictures.release();
	landing.shown = false;
}

bool Begin(Landing& landing, const TacticalWorldSnapshot& snapshot, std::uint64_t world)
{
	if (!TakeCoopClientLanding(world, landing.what) || snapshot.turn().inCombat || TileIsOutOfBounds(landing.what.grid)) return false;
	landing.world = world;
	landing.began = FullEngineCoopClientMessageClock();
	landing.rope = ReadCoopClientAnimation(HELIDROP, OffTheRope, true).pictures;
	landing.steps = ReadCoopClientAnimation(WALKING, 0xFFFF, true).pictures;
	if (landing.rope.empty() || landing.steps.empty()) return false;
	const std::uint64_t slide = landing.rope.size() * static_cast<std::uint64_t>((std::max<int>)(gAnimControl[HELIDROP].sSpeed, 20));
	landing.riders.clear();
	for (const TacticalEntityId id : landing.what.mercs)
	{
		const TacticalActorSnapshot* const actor = Find(snapshot, id);
		if (!actor || (actor->presentation.flags & TacticalActorRenderPosePresent) == 0) continue;
		Rider rider;
		rider.id = id;
		rider.grid = actor->grid;
		rider.rope = CoopClientAnimationSurface(actor->presentation.bodyType, HELIDROP);
		rider.walk = CoopClientAnimationSurface(actor->presentation.bodyType, WALKING);
		// Somebody without such pictures simply stands there.
		if (!landing.pictures.hold(rider.rope, HELIDROP) || !landing.pictures.hold(rider.walk, WALKING)) continue;
		landing.riders.push_back(rider);
	}
	if (landing.riders.empty()) { Close(landing); return false; }
	landing.show = CoopLandingShow(landing.riders.size(), landing.what.direction, slide);
	for (std::size_t i = 0; i < landing.riders.size(); ++i) landing.riders[i].drops = landing.show.drops(i);

	const char* const file = landing.what.direction == SOUTH ? "TILECACHE\\HELI_SH_SOUTH.STI" :
		landing.what.direction == EAST ? "TILECACHE\\HELI_SH_EAST.STI" :
		landing.what.direction == WEST ? "TILECACHE\\HELI_SH_WEST.STI" : "TILECACHE\\HELI_SH.STI";
	VOBJECT_DESC description{};
	description.fCreateFlags = VOBJECT_CREATE_FROMFILE;
	std::array<char, 64> name{};
	std::snprintf(name.data(), name.size(), "%s", file);
	FilenameForBPP(name.data(), description.ImageFile);
	landing.shadowLoaded = GraphicFileExists(description.ImageFile) && AddVideoObject(&description, &landing.shadow) != FALSE;
	landing.noise = PlayJA2Sample(HELI_1, RATE_11025, 0, 10000, MIDDLEPAN);
	landing.volume = 0;
	landing.shown = true;
	(void)CenterFullEngineCoopClientPresentationCameraAtGrid(world, landing.what.grid);
	std::fprintf(stderr, "[co-op client] helicopter: number=%llu; mercs=%u; grid=%d; direction=%u\n",
		static_cast<unsigned long long>(landing.what.number), unsigned(landing.riders.size()), int(landing.what.grid),
		unsigned(landing.what.direction));
	return true;
}

// Down the rope and to the place where the server put the merc. False: nothing more to play.
bool Play(Landing& landing, const Rider& rider, TacticalActor& proxy, const TacticalActorSnapshot& actor, std::uint64_t since)
{
	if (since < rider.drops)
	{
		proxy.awareness().setVisibilityAndRendered(-1);
		return true;
	}
	since -= rider.drops;
	const double fromX = CentreX(landing.what.grid), fromY = CentreY(landing.what.grid);
	const std::uint64_t each = static_cast<std::uint64_t>((std::max<int>)(gAnimControl[HELIDROP].sSpeed, 20));
	if (since / each < landing.rope.size())
		return Wear(proxy, actor, HELIDROP, rider.rope,
			CoopClientAnimationPicture(rider.rope, landing.rope[static_cast<std::size_t>(since / each)], actor.direction),
			fromX, fromY, actor.direction);
	since -= each * landing.rope.size();
	const double x = static_cast<double>(actor.presentation.worldXQ8) / TacticalWorldCoordinateScale - fromX;
	const double y = static_cast<double>(actor.presentation.worldYQ8) / TacticalWorldCoordinateScale - fromY;
	const double way = std::hypot(x, y), gone = static_cast<double>(since / WalkStep) * StepLength;
	if (gone >= way) return false;
	const int direction = static_cast<int>(std::lround(std::atan2(x, -y) / 0.78539816339744831)) & 7;
	return Wear(proxy, actor, WALKING, rider.walk,
		CoopClientAnimationPicture(rider.walk, landing.steps[static_cast<std::size_t>(since / WalkStep) % landing.steps.size()],
			static_cast<std::uint8_t>(direction)),
		fromX + x * gone / way, fromY + y * gone / way, static_cast<std::uint8_t>(direction));
}
}

bool DressCoopClientLanding(FullEngineCoopClientPresentationActorProxyBank& actors, const TacticalWorldSnapshot& snapshot,
	std::uint64_t worldGeneration) noexcept
{
	Landing& landing = State();
	try
	{
		if (landing.shown && landing.world != worldGeneration) Close(landing);
		if (!landing.shown && !Begin(landing, snapshot, worldGeneration)) return false;
		const std::uint64_t since = FullEngineCoopClientMessageClock() - landing.began;
		const CoopLandingMoment moment = landing.show.at(since);
		// Stock's Esc puts everybody down at once; a fight does so here.
		const bool stop = moment.over || snapshot.turn().inCombat || _KeyDown(ESC);
		for (Rider& rider : landing.riders)
		{
			if (rider.done) continue;
			const TacticalActorSnapshot* const actor = Find(snapshot, rider.id);
			TacticalActor* const proxy = actor ? actors.proxy(rider.id.slot) : nullptr;
			if (proxy && !stop && actor->grid == rider.grid && Play(landing, rider, *proxy, *actor, since)) continue;
			if (actor) Undress(proxy, *actor);
			rider.done = true;
		}
		if (stop) { Close(landing); return true; }
		if (moment.volume != landing.volume && landing.noise != NO_SAMPLE && landing.noise != SOUND_ERROR && GetSoundEffectsVolume() != 0)
			(void)SoundSetVolume(landing.noise, moment.volume);
		landing.volume = moment.volume;
		return true;
	}
	catch (...) {}
	Close(landing);
	return true;
}

void DrawCoopClientLanding() noexcept
{
	const Landing& landing = State();
	if (!landing.shown || !landing.shadowLoaded) return;
	const CoopLandingMoment moment = landing.show.at(FullEngineCoopClientMessageClock() - landing.began);
	HVOBJECT picture = nullptr;
	if (!moment.helicopter || !GetVideoObject(&picture, landing.shadow) || !picture || !picture->usNumberOfObjects) return;
	// RenderTiles' place for a cached picture on stock's shadow level.
	FLOAT x = 0, y = 0;
	FloatFromCellToScreenCoordinates(static_cast<FLOAT>(CentreX(landing.what.grid) + moment.x - gsRenderCenterX),
		static_cast<FLOAT>(CentreY(landing.what.grid) + moment.y - gsRenderCenterY), &x, &y);
	const INT32 left = (gsVIEWPORT_END_X - gsVIEWPORT_START_X) / 2 + static_cast<INT32>(x) - gsRenderWorldOffsetX;
	const INT32 top = (gsVIEWPORT_END_Y - gsVIEWPORT_START_Y) / 2 + static_cast<INT32>(y) - gsRenderWorldOffsetY -
		GetMapElement(landing.what.grid).sHeight - static_cast<INT32>(moment.height);
	SGPRect before{}, view{};
	GetClippingRect(&before);
	view.iLeft = gsVIEWPORT_START_X;
	view.iTop = gsVIEWPORT_WINDOW_START_Y;
	view.iRight = gsVIEWPORT_END_X;
	view.iBottom = gsVIEWPORT_WINDOW_END_Y;
	SetClippingRect(&view);
	(void)BltVideoObjectFromIndex(FRAME_BUFFER, landing.shadow,
		static_cast<UINT16>(moment.flying / RotorStep % picture->usNumberOfObjects), left, top, VO_BLT_SHADOW, nullptr);
	SetClippingRect(&before);
}

void EndCoopClientLanding() noexcept
{
	if (State().shown) Close(State());
}
