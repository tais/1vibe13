#include "CoopClientBattleEvents.h"
#include "TacticalActor.h"
#include "GameSettings.h"
#include "Handle Items.h"
#include "Interactive Tiles.h"
#include "Interface.h"
#include "Interface Control.h"
#include "Interface Items.h"
#include "Isometric Utils.h"
#include "Items.h"
#include "lighting.h"
#include "Overhead.h"
#include "Render Dirty.h"
#include "renderworld.h"
#include "Soldier Find.h"
#include "Sound Control.h"
#include "soundman.h"
#include "structure.h"
#include "Tile Animation.h"
#include "tiledef.h"
#include "vobject.h"
#include "worlddef.h"
#include "worldman.h"

#include <Multiplayer/CoopBattleEventPlayer.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <deque>
#include <utility>
#include <vector>

namespace
{
using CoopSession::CoopBattleEvent;
using CoopSession::CoopBattlePath;
using CoopSession::CoopBookChapter;
using Kind = CoopSession::CoopBattleEventKind;
using Look = CoopSession::CoopBattleMoverLook;
using Light = CoopSession::CoopBattleLight;
namespace Flag = CoopSession::CoopBattleFlag;

// More than this at once is a blur, and every one costs time to draw.
constexpr std::size_t MaximumTiles = 300;
constexpr std::size_t MaximumMovers = 160;
constexpr std::size_t MaximumLights = 4;
constexpr std::size_t MaximumMarks = 12;
constexpr std::size_t MaximumDoors = 32;
constexpr std::size_t MaximumSounds = 64;
constexpr std::uint64_t MarkFrameMs = 80;
constexpr std::uint64_t ItemMarkFrameMs = 120;
constexpr unsigned MarkFrames = 5;
constexpr std::uint64_t NotDrawnMs = 500;
constexpr std::uint64_t TailMs = 40;
constexpr int TailPieces = 30;

std::uint64_t Now() noexcept
{
	return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::steady_clock::now().time_since_epoch()).count());
}

struct Tile
{
	ANITILE* animation = nullptr;
	// Where its frames begin: the direction it looks in chooses a row of them.
	int first = 0;
	std::uint8_t clearFrame = 0;
	Light light = Light::None;
	bool onRoof = false;
	bool loops = false;
	std::uint64_t steppedAt = 0;
};

struct Guest { std::int32_t grid = -1; LEVELNODE* node = nullptr; bool shadow = false; };

struct Mover
{
	std::uint32_t id = 0;
	Look look = Look::None;
	bool tracer = false;
	bool fragment = false;
	std::uint8_t direction = 0;
	std::uint16_t picture = 0;
	CoopBattlePath path;
	std::vector<Guest> guests;
	Tile knife;
	Tile knifeShadow;
	std::int32_t grid = -1;
};

struct Flash { std::int32_t grid = -1; Light light = Light::None; bool onRoof = false; std::uint64_t until = 0; };

struct Mark
{
	Kind kind = Kind::None;
	TacticalEntityId actor;
	std::int32_t grid = -1;
	std::int8_t level = 0;
	std::uint64_t since = 0;
	std::uint64_t frameMs = MarkFrameMs;
	std::uint64_t until = 0;
};

struct Door
{
	std::int32_t grid = -1;
	LEVELNODE* node = nullptr;
	std::uint16_t from = 0;
	std::uint16_t to = 0;
	bool open = false;
	std::vector<std::uint16_t> pictures;
	std::size_t next = 0;
	std::uint64_t steppedAt = 0;
};

struct Voice { TacticalEntityId actor; UINT32 sound = NO_SAMPLE; };
// The low half of its event's number, for the event that ends it.
struct Playing { std::uint32_t number = 0; UINT32 sound = NO_SAMPLE; bool repeats = false; };

class Show
{
public:
	void serve(const CoopSession::CoopBookStore* book) noexcept
	{
		const std::uint64_t now = Now();
		try { read(book, now); }
		catch (...) { player_.clear(); }
		if (drawnWorld_ && now > drawnAt_ + NotDrawnMs) clearWorld();
		try
		{
			CoopBattleEvent event;
			while (player_.take(now, event)) play(event, now);
		}
		catch (...) {}
	}

	void show(std::uint64_t world) noexcept
	{
		if (!world || !IsWorldPreparedForStaticPresentation()) return;
		if (drawnWorld_ != world) clearWorld();
		drawnWorld_ = world;
		const std::uint64_t now = Now();
		drawnAt_ = now;
		try
		{
			stepTiles(now);
			stepMovers(now);
			stepDoors(now, false);
			lights(now);
		}
		catch (...) { clearWorld(); drawnWorld_ = world; }
	}

	void marks(TacticalActor* (*drawn)(TacticalEntityId)) noexcept
	{
		if (!drawnWorld_) return;
		const std::uint64_t now = Now();
		marks_.erase(std::remove_if(marks_.begin(), marks_.end(), [&](const Mark& mark) { return now >= mark.until; }), marks_.end());
		for (const Mark& mark : marks_)
		{
			const UINT16 frame = static_cast<UINT16>((now - mark.since) / mark.frameMs % MarkFrames);
			INT16 x = 0, y = 0;
			UINT32 picture = guiRADIO;
			if (mark.kind == Kind::PersonMark)
			{
				TacticalActor* const actor = drawn ? drawn(mark.actor) : nullptr;
				if (!actor || TileIsOutOfBounds(actor->position().gridNo())) continue;
				GetSoldierAboveGuyPositions(actor, &x, &y, TRUE);
				x += 25; y += 25;
				if (!actor->aiBehavior().neutral() && actor->roster().side() != gbPlayerNum) picture = guiRADIO2;
			}
			else
			{
				if (TileIsOutOfBounds(mark.grid)) continue;
				Place(mark.grid, mark.level, x, y);
				x -= 20; y -= 20;
			}
			// The view only, never over the panel.
			if (x < gsVIEWPORT_START_X || y < gsVIEWPORT_WINDOW_START_Y ||
				x + 40 > gsVIEWPORT_END_X || y + 40 > gsVIEWPORT_WINDOW_END_Y) continue;
			const INT32 back = RegisterBackgroundRect(BGND_FLAG_SINGLE, NULL, x, y, static_cast<INT16>(x + 40), static_cast<INT16>(y + 40));
			if (back != -1) SetBackgroundRectFilled(back);
			BltVideoObjectFromIndex(FRAME_BUFFER, picture, frame, x, y, VO_BLT_SRCTRANSPARENCY, NULL);
		}
		if (bombsWorld_ != drawnWorld_) return;
		// Stock takes a step of the 120 every 30 ms.
		for (const CoopSession::CoopBattleCountdown& bomb : bombs_)
			if (GridNoOnScreen(bomb.grid))
				DrawExplosionWarningPhase(bomb.grid, bomb.level, bomb.delay, static_cast<INT32>(now / 30 % 120));
	}

	// Every tile gets back what it had.
	void clearWorld() noexcept
	{
		for (Tile& tile : tiles_) remove(tile);
		tiles_.clear();
		for (Mover& mover : movers_) hide(mover);
		movers_.clear();
		stepDoors(0, true);
		flashes_.clear();
		marks_.clear();
		if (IsWorldPreparedForStaticPresentation()) (void)LightShowFlashesForStaticPresentation(NULL, 0);
		// A turret that turns or a fire is not heard on after the world it is in.
		silence();
		drawnWorld_ = 0;
		cameras_.clear();
		lives_.clear();
	}

	void door(std::int32_t grid, std::uint16_t picture, std::uint16_t next, bool open)
	{
		// What the map looked like before anybody saw it does not swing.
		if (!drawnWorld_ || !IsWorldPreparedForStaticPresentation() || TileIsOutOfBounds(grid) || doors_.size() >= MaximumDoors ||
			picture >= giNumberOfTiles || next >= giNumberOfTiles || picture == next) return;
		LEVELNODE* node = GetMapElement(grid).pStructHead;
		while (node && node->usIndex != next) node = node->pNext;
		if (!node) return;
		Door made;
		made.grid = grid; made.node = node; made.from = picture; made.to = next; made.open = open;
		for (const std::uint16_t with : {picture, next})
		{
			const TILE_ANIMATION_DATA* const frames = gTileDatabase[with].pAnimData;
			if (!frames || !frames->pusFrames) continue;
			const auto* const begin = frames->pusFrames;
			const auto* const end = begin + frames->ubNumFrames;
			const auto* const from = std::find(begin, end, picture);
			const auto* const to = std::find(begin, end, next);
			if (from == end || to == end) continue;
			if (from < to) for (const auto* at = from + 1; at <= to; ++at) made.pictures.push_back(*at);
			else for (const auto* at = from; at != to; --at) made.pictures.push_back(*(at - 1));
			break;
		}
		if (made.pictures.size() < 2) return;
		doors_.erase(std::remove_if(doors_.begin(), doors_.end(), [&](const Door& door) { return door.node == node; }), doors_.end());
		node->usIndex = made.pictures.front();
		made.next = 1;
		made.steppedAt = Now();
		SetRenderFlags(RENDER_FLAG_FULL);
		doors_.push_back(std::move(made));
	}

	void carried(const CoopClientPersonalLight* lights, std::size_t count) noexcept
	{
		carriedCount_ = lights ? (std::min)(count, carried_.size()) : 0;
		for (std::size_t i = 0; i < carriedCount_; ++i) carried_[i] = lights[i];
	}

	// The circles round somebody, as at the start of a turn.
	void point(TacticalEntityId actor)
	{
		if (!drawnWorld_ || !actor.valid()) return;
		CoopBattleEvent event;
		event.kind = Kind::PersonMark;
		mark(event, actor, Now(), MarkFrameMs, 5 * MarkFrames * MarkFrameMs);
		pointed_ = actor;
		pointedUntil_ = Now() + 5 * MarkFrames * MarkFrameMs;
	}
	bool pointsAt(TacticalEntityId actor) const noexcept
	{
		return drawnWorld_ && actor.valid() && actor == pointed_ && Now() < pointedUntil_;
	}

	bool takeCamera(CoopClientBattleCamera& output) noexcept
	{
		if (cameras_.empty()) return false;
		output = cameras_.front();
		cameras_.pop_front();
		return true;
	}
	bool takeLife(CoopClientBattleLife& output) noexcept
	{
		if (lives_.empty()) return false;
		output = lives_.front();
		lives_.pop_front();
		return true;
	}
	bool lifeIsTold(std::uint64_t world) const noexcept { return player_.started() && world && player_.world() == world; }

private:
	void read(const CoopSession::CoopBookStore* book, std::uint64_t now)
	{
		const std::uint64_t changes = book ? book->changes(CoopBookChapter::BattleEvents) : 0;
		if (changes == changes_) return;
		changes_ = changes;
		const auto page = [&](std::uint8_t number) { return book ? book->page(CoopBookChapter::BattleEvents, number) : nullptr; };
		CoopSession::CoopBattleEventHead head;
		const auto* const first = page(CoopSession::CoopBattleEventHeadPage);
		if (!first || !CoopSession::ReadCoopBattleEventHead(first->bytes, head))
		{
			// No connection: nothing goes on, and what comes later begins anew.
			player_.clear();
			revisions_ = {};
			bombs_.clear();
			silence();
			return;
		}
		if (player_.head(head)) revisions_ = {};
		for (std::size_t i = 0; i < revisions_.size(); ++i)
		{
			const auto* const events = page(static_cast<std::uint8_t>(CoopSession::FirstCoopBattleEventPage + i));
			const std::uint64_t revision = events ? events->revision : 0;
			if (revision == revisions_[i]) continue;
			revisions_[i] = revision;
			CoopSession::CoopBattleEventPage read;
			if (events && !events->bytes.empty() && CoopSession::ReadCoopBattleEventPage(events->bytes, read)) player_.page(read, now);
		}
		const auto* const bombs = page(CoopSession::CoopBattleCountdownPage);
		if (!bombs || bombs->bytes.empty() || !CoopSession::ReadCoopBattleCountdowns(bombs->bytes, bombsWorld_, bombs_)) bombs_.clear();
	}

	bool inView() const noexcept
	{
		return drawnWorld_ && player_.world() == drawnWorld_ && IsWorldPreparedForStaticPresentation();
	}

	void play(const CoopBattleEvent& event, std::uint64_t now)
	{
		if (event.kind == Kind::Sound) { sound(event); return; }
		if (event.kind == Kind::SoundEnd)
		{
			const auto found = std::find_if(playing_.begin(), playing_.end(),
				[&](const Playing& sound) { return sound.number == event.mover; });
			if (found == playing_.end()) return;
			(void)SoundStop(found->sound);
			playing_.erase(found);
			return;
		}
		if (!inView()) return;
		const TacticalEntityId actor{event.actorSlot, event.actorIncarnation};
		switch (event.kind)
		{
			case Kind::Tile: startTile(event, now); break;
			case Kind::MoverStart: startMover(event); break;
			case Kind::MoverAt:
			case Kind::MoverEnd:
				for (Mover& mover : movers_) if (mover.id == event.mover) { mover.path.add(event); break; }
				break;
			case Kind::Light:
				if (flashes_.size() < 32) flashes_.push_back({event.grid, event.light, false, now + static_cast<std::uint64_t>(event.delay)});
				break;
			case Kind::PersonMark: mark(event, actor, now, MarkFrameMs, (event.flags & Flag::Short ? 3 : 5) * MarkFrames * MarkFrameMs); break;
			case Kind::PlaceMark: mark(event, {}, now, MarkFrameMs, 8 * MarkFrames * MarkFrameMs); break;
			case Kind::ItemMark: mark(event, {}, now, ItemMarkFrameMs, 4 * MarkFrames * ItemMarkFrameMs); break;
			case Kind::CameraToSelected: camera({CoopClientBattleCamera::To::Selected, {}, -1, (event.flags & Flag::Slide) != 0}); break;
			case Kind::CameraToPerson: camera({CoopClientBattleCamera::To::Person, actor, event.grid, (event.flags & Flag::Slide) != 0}); break;
			case Kind::CameraToPlace:
				// Where one's own shot missed, for who has stock's setting for it on.
				if (event.flags & Flag::Own && !gGameSettings.fOptions[TOPTION_SHOW_MISSES]) break;
				camera({CoopClientBattleCamera::To::Place, {}, event.grid, (event.flags & Flag::Slide) != 0}); break;
			case Kind::Life:
				if (lives_.size() < 64) lives_.push_back({actor, event.amount, (event.flags & Flag::Hidden) != 0});
				break;
			default: break;
		}
	}

	// Only the last one counts when stock changes its mind at once; but the merc of the
	// player's turn gets their circles all the same.
	void camera(const CoopClientBattleCamera& to)
	{
		using To = CoopClientBattleCamera::To;
		cameras_.erase(std::remove_if(cameras_.begin(), cameras_.end(), [&](const CoopClientBattleCamera& old) {
			return old.to != To::Selected || to.to == To::Selected;
		}), cameras_.end());
		cameras_.push_back(to);
	}

	void silence() noexcept
	{
		for (const Playing& sound : playing_) if (sound.repeats) (void)SoundStop(sound.sound);
		playing_.erase(std::remove_if(playing_.begin(), playing_.end(), [](const Playing& sound) { return sound.repeats; }), playing_.end());
	}

	void sound(const CoopBattleEvent& event)
	{
		const bool placed = (event.flags & Flag::Placed) != 0;
		if (placed && (!inView() || TileIsOutOfBounds(event.grid))) return;
		const UINT32 pan = placed ? static_cast<UINT32>(SoundDir(event.grid)) : MIDDLEPAN;
		if (event.flags & Flag::Voice) { voice(event, pan); return; }
		const UINT32 volume = event.flags & Flag::Fades ?
			static_cast<UINT32>(SoundVolume(static_cast<INT8>(event.volume), event.grid)) : event.volume;
		UINT32 started = SOUND_ERROR;
		if (event.flags & Flag::Named) started = PlayJA2SampleFromFile(event.name.c_str(), RATE_11025, volume, event.loops, pan);
		else if (event.what < NUM_SAMPLES) started = PlayJA2Sample(event.what, RATE_11025, volume, event.loops, pan);
		if (started == SOUND_ERROR) return;
		if (playing_.size() >= MaximumSounds)
			playing_.erase(std::remove_if(playing_.begin(), playing_.end(),
				[](const Playing& sound) { return !SoundIsPlaying(sound.sound); }), playing_.end());
		playing_.push_back({static_cast<std::uint32_t>(event.number), started, event.loops > 1});
	}

	// As stock plays the battle sound of a person: with the volume of speech, and not
	// through their last one unless it cuts it short.
	void voice(const CoopBattleEvent& event, UINT32 pan)
	{
		const TacticalEntityId actor{event.actorSlot, event.actorIncarnation};
		auto speaking = std::find_if(voices_.begin(), voices_.end(), [&](const Voice& voice) { return voice.actor == actor; });
		if (speaking != voices_.end() && speaking->sound != NO_SAMPLE && SoundIsPlaying(speaking->sound))
		{
			if (!(event.flags & Flag::Cuts)) return;
			(void)SoundStop(speaking->sound);
		}
		SOUNDPARMS parameters;
		memset(&parameters, 0xff, sizeof(parameters));
		parameters.uiSpeed = RATE_11025;
		parameters.uiVolume = CalculateSpeechVolume(event.volume);
		if (event.flags & Flag::Fades && GetSpeechVolume() != 0)
			parameters.uiVolume = static_cast<UINT32>(SoundVolume(static_cast<INT8>(parameters.uiVolume), event.grid));
		parameters.uiLoop = 1;
		parameters.uiPan = pan;
		parameters.uiPriority = GROUP_PLAYER;
		const UINT32 started = SoundPlay(event.name.c_str(), &parameters);
		if (started == SOUND_ERROR) return;
		if (speaking == voices_.end())
		{
			if (voices_.size() > 128) voices_.clear();
			speaking = voices_.insert(voices_.end(), Voice{actor, NO_SAMPLE});
		}
		speaking->sound = started;
	}

	// The effect tiles of stock without what they do: no damage, no smoke, no attack that
	// ends with them. ANITILE_PAUSED keeps stock's own clock away from them.
	static Tile makeTile(const CoopBattleEvent& event, UINT8 level, std::uint64_t now)
	{
		Tile tile;
		if (TileIsOutOfBounds(event.grid)) return tile;
		ANITILE_PARAMS parameters;
		memset(&parameters, 0, sizeof(parameters));
		parameters.uiFlags = event.tileFlags & CoopSession::CoopBattleTileFlags;
		parameters.ubLevelID = level;
		parameters.sGridNo = event.grid;
		parameters.sStartFrame = event.frame;
		parameters.sDelay = event.delay;
		parameters.sX = event.x; parameters.sY = event.y; parameters.sZ = event.z;
		parameters.uiUserData3 = event.direction;
		if (event.flags & Flag::Named)
			std::snprintf(parameters.zCachedFile, sizeof(parameters.zCachedFile), "%s", event.name.c_str());
		else parameters.usTileIndex = static_cast<UINT16>(event.what);
		tile.animation = CreateAnimationTile(&parameters);
		if (!tile.animation) return tile;
		tile.animation->uiFlags |= ANITILE_PAUSED;
		tile.first = tile.animation->sStartFrame - event.frame;
		tile.clearFrame = event.clearFrame;
		tile.light = event.light;
		tile.onRoof = (event.flags & Flag::OnRoof) != 0;
		tile.steppedAt = now;
		return tile;
	}
	void startTile(const CoopBattleEvent& event, std::uint64_t now)
	{
		if (tiles_.size() >= MaximumTiles) return;
		const Tile tile = makeTile(event, static_cast<UINT8>(event.level), now);
		if (tile.animation) tiles_.push_back(tile);
	}

	static bool exists(const ANITILE* animation) noexcept
	{
		for (const ANITILE* known = pAniTileHead; known; known = known->pNext) if (known == animation) return true;
		return false;
	}
	static void remove(Tile& tile) noexcept
	{
		if (tile.animation && exists(tile.animation)) DeleteAniTile(tile.animation);
		tile.animation = nullptr;
	}

	// UpdateAniTiles for one tile; false when it is over.
	static bool step(Tile& tile, std::uint64_t now) noexcept
	{
		if (!tile.animation || !exists(tile.animation)) { tile.animation = nullptr; return false; }
		ANITILE& animation = *tile.animation;
		if (now - tile.steppedAt <= static_cast<std::uint64_t>((std::max)(animation.sDelay, INT16{0}))) return true;
		tile.steppedAt = now;
		const int next = animation.sCurrentFrame + (animation.uiFlags & ANITILE_FORWARD ? 1 : -1);
		if (next < tile.first || next >= tile.first + animation.usNumFrames)
		{
			if (!tile.loops) return false;
			animation.sCurrentFrame = static_cast<INT16>(tile.first);
		}
		else animation.sCurrentFrame = static_cast<INT16>(next);
		animation.pLevelNode->sCurrentFrame = animation.sCurrentFrame;
		if (tile.clearFrame && animation.sCurrentFrame == tile.clearFrame) animation.pLevelNode->uiFlags |= LEVELNODE_REVEAL;
		return true;
	}
	void stepTiles(std::uint64_t now) noexcept
	{
		for (Tile& tile : tiles_) if (!step(tile, now)) remove(tile);
		tiles_.erase(std::remove_if(tiles_.begin(), tiles_.end(), [](const Tile& tile) { return !tile.animation; }), tiles_.end());
	}

	void startMover(const CoopBattleEvent& event)
	{
		if (movers_.size() >= MaximumMovers) return;
		Mover mover;
		mover.id = event.mover;
		mover.look = event.look;
		mover.tracer = (event.flags & Flag::Tracer) != 0;
		mover.fragment = (event.flags & Flag::Fragment) != 0;
		mover.direction = event.direction;
		if (event.look == Look::Bullet) mover.picture = BULLETTILE1;
		else if (event.look == Look::Item)
		{
			if (!event.what || event.what >= MAXITEMS) return;
			mover.picture = GetTileGraphicForItem(&Item[event.what]);
		}
		if (event.look != Look::Knife && (mover.picture >= giNumberOfTiles || !gTileDatabase[mover.picture].hTileSurface)) return;
		mover.path.add(event);
		movers_.push_back(std::move(mover));
	}

	void stepMovers(std::uint64_t now)
	{
		const std::uint64_t shown = player_.shownTime(now);
		for (Mover& mover : movers_)
		{
			CoopBattlePath::Point at;
			if (mover.path.where(shown, at)) draw(mover, at, shown, now);
			else hide(mover);
		}
		movers_.erase(std::remove_if(movers_.begin(), movers_.end(),
			[&](const Mover& mover) { return mover.path.over(shown); }), movers_.end());
	}

	static void guest(Mover& mover, std::int32_t grid, std::uint16_t picture, bool shadow, float x, float y, float z, UINT32 flags)
	{
		LEVELNODE* node = nullptr;
		if (!shadow) node = ForceStructToTail(grid, picture);
		else if (AddShadowToHead(grid, picture)) node = GetMapElement(grid).pShadowHead;
		if (!node) return;
		node->ubShadeLevel = DEFAULT_SHADE_LEVEL;
		node->ubNaturalShadeLevel = DEFAULT_SHADE_LEVEL;
		node->uiFlags |= LEVELNODE_USEABSOLUTEPOS | LEVELNODE_IGNOREHEIGHT | LEVELNODE_DYNAMIC | flags;
		node->sRelativeX = static_cast<INT16>(x);
		node->sRelativeY = static_cast<INT16>(y);
		node->sRelativeZ = static_cast<INT16>(z);
		mover.guests.push_back({grid, node, shadow});
	}
	static void hide(Mover& mover) noexcept
	{
		for (const Guest& guest : mover.guests)
		{
			if (guest.shadow) RemoveShadowFromLevelNode(guest.grid, guest.node);
			else RemoveStructFromLevelNode(guest.grid, guest.node);
		}
		mover.guests.clear();
		mover.grid = -1;
		remove(mover.knife);
		remove(mover.knifeShadow);
	}

	void draw(Mover& mover, const CoopBattlePath::Point& at, std::uint64_t shown, std::uint64_t now)
	{
		const INT32 row = static_cast<INT32>(at.y) / CELL_Y_SIZE, column = static_cast<INT32>(at.x) / CELL_X_SIZE;
		if (at.x < 0 || at.y < 0 || row >= WORLD_ROWS || column >= WORLD_COLS) { hide(mover); return; }
		const std::int32_t grid = row * WORLD_COLS + column;
		if (mover.look == Look::Knife)
		{
			mover.grid = grid;
			if (!mover.knife.animation)
			{
				CoopBattleEvent spin;
				spin.grid = grid;
				spin.flags = Flag::Named;
				spin.name = "TILECACHE\\KNIFING.STI";
				spin.tileFlags = ANITILE_CACHEDTILE | ANITILE_FORWARD | ANITILE_USE_DIRECTION_FOR_START_FRAME;
				spin.frame = 3; spin.delay = 100;
				spin.direction = mover.direction;
				mover.knife = makeTile(spin, ANI_STRUCT_LEVEL, now);
				mover.knifeShadow = makeTile(spin, ANI_SHADOW_LEVEL, now);
				mover.knife.loops = mover.knifeShadow.loops = true;
			}
			for (Tile* const tile : {&mover.knife, &mover.knifeShadow})
			{
				if (!step(*tile, now)) continue;
				tile->animation->sRelativeX = static_cast<INT16>(at.x);
				tile->animation->sRelativeY = static_cast<INT16>(at.y);
			}
			if (mover.knife.animation) mover.knife.animation->pLevelNode->sRelativeZ = static_cast<INT16>(at.z);
			return;
		}
		hide(mover);
		mover.grid = grid;
		const float ground = GetMapElement(grid).sHeight;
		if (mover.look == Look::Item)
		{
			guest(mover, grid, mover.picture, false, at.x, at.y, at.z, LEVELNODE_PHYSICSOBJECT);
			guest(mover, grid, mover.picture, true, at.x, at.y, ground, LEVELNODE_PHYSICSOBJECT);
			return;
		}
		guest(mover, grid, BULLETTILE1, false, at.x, at.y, at.z, 0);
		if (!gGameSettings.fOptions[TOPTION_ALTERNATE_BULLET_GRAPHICS])
		{
			guest(mover, grid, BULLETTILE2, false, at.x, at.y, ground, 0);
			return;
		}
		// Stock's other picture of a bullet: the line it drew in the last moment, no shadow.
		// The pieces of a burst are too many for a line each.
		if (mover.fragment) return;
		CoopBattlePath::Point behind;
		if (shown < TailMs || !mover.path.where(shown - TailMs, behind))
		{
			if (!mover.path.first()) return;
			behind = *mover.path.first();
		}
		const float x = at.x - behind.x, y = at.y - behind.y, z = at.z - behind.z;
		const int pieces = (std::min)(TailPieces, static_cast<int>((std::max)(x < 0 ? -x : x, y < 0 ? -y : y)));
		for (int i = 1; i <= pieces; ++i)
		{
			const float part = float(i) / float(pieces + 1);
			guest(mover, grid, BULLETTILE1, false, at.x - x * part, at.y - y * part, at.z - z * part, 0);
		}
	}

	void stepDoors(std::uint64_t now, bool finish) noexcept
	{
		const bool there = IsWorldPreparedForStaticPresentation() != FALSE;
		for (Door& door : doors_)
		{
			if (!finish && now - door.steppedAt <= INTTILE_DOOR_OPENSPEED) continue;
			door.steppedAt = now;
			LEVELNODE* node = there && !TileIsOutOfBounds(door.grid) ? GetMapElement(door.grid).pStructHead : nullptr;
			while (node && node != door.node) node = node->pNext;
			// Gone, or somebody gave it another picture: it is theirs now.
			if (!node || node->usIndex != door.pictures[door.next - 1]) { door.next = door.pictures.size(); continue; }
			if (finish) door.next = door.pictures.size() - 1;
			node->usIndex = door.pictures[door.next++];
			// It moved again while it swung.
			if (door.next == door.pictures.size() && node->pStructureData &&
				((node->pStructureData->fFlags & STRUCTURE_OPEN) != 0) != door.open)
				node->usIndex = door.from;
			SetRenderFlags(RENDER_FLAG_FULL);
		}
		doors_.erase(std::remove_if(doors_.begin(), doors_.end(),
			[](const Door& door) { return door.next >= door.pictures.size(); }), doors_.end());
	}

	void mark(const CoopBattleEvent& event, TacticalEntityId actor, std::uint64_t now, std::uint64_t frameMs, std::uint64_t lasts)
	{
		// Pointed at again: from the start.
		marks_.erase(std::remove_if(marks_.begin(), marks_.end(), [&](const Mark& old) {
			return old.kind == event.kind && (event.kind == Kind::PersonMark ? old.actor == actor : old.grid == event.grid);
		}), marks_.end());
		if (marks_.size() >= MaximumMarks) marks_.erase(marks_.begin());
		marks_.push_back({event.kind, actor, event.grid, event.level, now, frameMs, now + lasts});
	}

	static void Place(std::int32_t grid, std::int8_t level, INT16& x, INT16& y) noexcept
	{
		INT16 cellX = 0, cellY = 0;
		ConvertGridNoToCenterCellXY(grid, &cellX, &cellY);
		FLOAT screenX = 0, screenY = 0;
		FloatFromCellToScreenCoordinates(static_cast<FLOAT>(cellX - gsRenderCenterX),
			static_cast<FLOAT>(cellY - gsRenderCenterY), &screenX, &screenY);
		x = static_cast<INT16>((gsVIEWPORT_END_X - gsVIEWPORT_START_X) / 2 + static_cast<INT16>(screenX) - gsRenderWorldOffsetX);
		y = static_cast<INT16>((gsVIEWPORT_END_Y - gsVIEWPORT_START_Y) / 2 + static_cast<INT16>(screenY) -
			GetMapElement(grid).sHeight - gsRenderWorldOffsetY + gsRenderHeight - (level ? ROOF_LEVEL_HEIGHT : 0));
	}

	void lights(std::uint64_t now) noexcept
	{
		flashes_.erase(std::remove_if(flashes_.begin(), flashes_.end(),
			[&](const Flash& flash) { return now >= flash.until; }), flashes_.end());
		std::array<STATIC_PRESENTATION_LIGHT, MaximumLights + MaximumCoopClientPersonalLights> wanted{};
		UINT32 count = 0;
		const auto show = [&](std::int32_t grid, const char* file, bool onRoof, int beside) {
			const INT16 x = static_cast<INT16>((std::min)((std::max)(grid % WORLD_COLS + beside, 0), WORLD_COLS - 1));
			const INT16 y = static_cast<INT16>(grid / WORLD_COLS);
			for (UINT32 i = 0; i < count; ++i)
				if (wanted[i].iX == x && wanted[i].iY == y && strcmp(wanted[i].pName, file) == 0) return;
			wanted[count++] = {file, x, y, static_cast<BOOLEAN>(onRoof ? TRUE : FALSE)};
		};
		const auto want = [&](std::int32_t grid, Light light, bool onRoof, int beside) {
			if (count >= MaximumLights || light == Light::None || TileIsOutOfBounds(grid)) return;
			show(grid, light == Light::Blinding ? "FLSHBANG.LHT" : light == Light::Large ? "L-R04.LHT" : "L-R03.LHT", onRoof, beside);
		};
		// The latest burst first. A stun grenade sparkles: its light jumps with every picture.
		for (auto tile = tiles_.rbegin(); tile != tiles_.rend(); ++tile)
			if (tile->animation && tile->light != Light::None)
				want(tile->animation->sGridNo, tile->light, tile->onRoof,
					tile->light == Light::Blinding ? tile->animation->sCurrentFrame % 3 - 1 : 0);
		for (const Flash& flash : flashes_) want(flash.grid, flash.light, flash.onRoof, 0);
		for (const Mover& mover : movers_) if (mover.tracer && mover.grid >= 0) want(mover.grid, Light::Small, false, 0);
		for (std::size_t i = 0; i < carriedCount_; ++i)
			if (carried_[i].file && !TileIsOutOfBounds(carried_[i].grid)) show(carried_[i].grid, carried_[i].file, carried_[i].onRoof, 0);
		(void)LightShowFlashesForStaticPresentation(wanted.data(), count);
	}

	CoopSession::CoopBattleEventPlayer player_;
	std::uint64_t changes_ = ~std::uint64_t{0};
	std::array<std::uint64_t, CoopSession::CoopBattleEventPages> revisions_{};
	std::vector<CoopSession::CoopBattleCountdown> bombs_;
	std::uint64_t bombsWorld_ = 0;
	std::uint64_t drawnWorld_ = 0;
	TacticalEntityId pointed_;
	std::uint64_t pointedUntil_ = 0;
	std::uint64_t drawnAt_ = 0;
	std::vector<Tile> tiles_;
	std::vector<Mover> movers_;
	std::vector<Flash> flashes_;
	std::array<CoopClientPersonalLight, MaximumCoopClientPersonalLights> carried_{};
	std::size_t carriedCount_ = 0;
	std::vector<Mark> marks_;
	std::vector<Door> doors_;
	std::vector<Voice> voices_;
	std::vector<Playing> playing_;
	std::deque<CoopClientBattleCamera> cameras_;
	std::deque<CoopClientBattleLife> lives_;
};

Show& TheShow() noexcept
{
	static Show show;
	return show;
}
}

void ServeCoopClientBattleEvents(const CoopSession::CoopBookStore* book) noexcept { TheShow().serve(book); }
void SetCoopClientPersonalLights(const CoopClientPersonalLight* lights, std::size_t count) noexcept { TheShow().carried(lights, count); }
void ShowCoopClientBattleEvents(std::uint64_t worldGeneration) noexcept { TheShow().show(worldGeneration); }
void RenderCoopClientBattleMarks(TacticalActor* (*drawn)(TacticalEntityId actor)) noexcept { TheShow().marks(drawn); }
void ClearCoopClientBattleEvents() noexcept { TheShow().clearWorld(); }
void MoveCoopClientDoor(std::int32_t grid, std::uint16_t picture, std::uint16_t next, bool open) noexcept
{
	// Without room for it the door simply has its new picture.
	try { TheShow().door(grid, picture, next, open); }
	catch (...) {}
}
void PointCoopClientBattleAt(TacticalEntityId actor) noexcept
{
	try { TheShow().point(actor); }
	catch (...) {}
}
bool CoopClientBattlePointsAt(TacticalEntityId actor) noexcept { return TheShow().pointsAt(actor); }
bool TakeCoopClientBattleCamera(CoopClientBattleCamera& output) noexcept { return TheShow().takeCamera(output); }
bool TakeCoopClientBattleLife(CoopClientBattleLife& output) noexcept { return TheShow().takeLife(output); }
bool CoopClientBattleLifeIsTold(std::uint64_t worldGeneration) noexcept { return TheShow().lifeIsTold(worldGeneration); }
