#include "DedicatedCoopBattleEvents.h"
#include "TacticalActor.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "SoldierRepository.h"
#include "BattleEventObserver.h"
#include "Bullets.h"
#include "Explosion Control.h"
#include "GameSettings.h"
#include "Grid Direction.h"
#include "Isometric Utils.h"
#include "Items.h"
#include "LOS.h"
#include "opplist.h"
#include "Overhead.h"
#include "physics.h"
#include "Sound Control.h"
#include "soundman.h"
#include "TacticalActorPendingActionTypes.h"
#include "Tile Animation.h"
#include "tiledef.h"
#include "worlddef.h"

#include <Multiplayer/CoopBattleEvents.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <deque>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

// Tactical/bullets.cpp: with stock's old way of tracers one switch is for all shots.
extern BOOLEAN fTracer;

namespace
{
using CoopSession::CoopBattleEvent;
using Kind = CoopSession::CoopBattleEventKind;
using Look = CoopSession::CoopBattleMoverLook;
using Light = CoopSession::CoopBattleLight;
namespace Flag = CoopSession::CoopBattleFlag;

static_assert(CoopSession::CoopBattleTileFlags == (ANITILE_BACKWARD | ANITILE_FORWARD | ANITILE_USEABSOLUTEPOS |
	ANITILE_CACHEDTILE | ANITILE_NOZBLITTER | ANITILE_ALWAYS_TRANSLUCENT | ANITILE_USEBEST_TRANSLUCENT |
	ANITILE_ANIMATE_Z | ANITILE_USE_DIRECTION_FOR_START_FRAME | ANITILE_USE_4DIRECTION_FOR_START_FRAME) &&
	CoopSession::CoopBattleTileExactPlace == ANITILE_USEABSOLUTEPOS && CoopSession::CoopBattleTileFromFile == ANITILE_CACHEDTILE,
	"only the looks of a tile animation may travel");

constexpr std::size_t MaximumNotes = 4096;
// A grenade throws hundreds of fragments; more than this many at once are only a blur.
constexpr unsigned MaximumFragments = 48;
constexpr std::uint64_t BulletStepMs = 50;
constexpr std::uint64_t ObjectStepMs = 60;
constexpr std::uint64_t LookedAtMs = 250;
constexpr std::int16_t MuzzleLightMs = 150;
// The numbers stock gets for sounds that only the players hear. The gateway of real ones
// counts up from 1 and has none here.
constexpr UINT32 FirstTellingSound = 0x40000000u;
constexpr UINT32 LastTellingSound = 0x7FFFFFFEu;
constexpr std::size_t MaximumTellingSounds = 1024;

std::uint64_t Now() noexcept
{
	return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::steady_clock::now().time_since_epoch()).count());
}

std::uint64_t CurrentWorld() noexcept
{
	const auto& world = CaptureJa2TacticalWorld();
	return world.loaded ? world.worldGeneration : 0;
}

bool PersonSeen(const TacticalActor& actor) noexcept
{
	const UINT16 slot = actor.identity().id().i;
	return slot < TOTAL_SOLDIERS && gbPlayerNum < MAXTEAMS &&
		(actor.roster().team() == gbPlayerNum || gbPublicOpplist[gbPlayerNum][slot] == SEEN_CURRENTLY);
}

// As AddMissileTrail asks it.
bool LightsUp(const BULLET& bullet) noexcept
{
	return gGameExternalOptions.ubRealisticTracers == 0 ? fTracer != FALSE :
		gGameExternalOptions.ubNumBulletsPerTracer > 0 && bullet.fTracer != FALSE;
}

// Who may know of it.
enum class Audience : std::uint8_t
{
	Everyone,
	// The team has to see the tile.
	Seen,
	// Everybody hears it; only who sees it knows where exactly.
	Heard
};

struct Note
{
	CoopBattleEvent event;
	std::uint64_t world = 0;
	Audience audience = Audience::Everyone;
	// The animation it is about, while stock still has it.
	const ANITILE* animation = nullptr;
	bool explosion = false;
	INT32 explosionSlot = -1;
	// A bullet of somebody unseen: only the part of its way that is in view.
	bool partly = false;
	// Stock's number for the sound that starts or ends.
	UINT32 sound = NO_SAMPLE;
};

struct Mover
{
	std::uint32_t id = 0;
	std::uint64_t noted = 0;
	std::int16_t x = 0, y = 0, z = 0;
	bool partly = false;
	bool fragment = false;
	Look look = Look::None;
	std::uint32_t what = 0;
	std::uint8_t direction = 0;
	std::uint8_t flags = 0;
};

class Recorder final : public BattleEventObserver
{
public:
	Recorder() { notes_.reserve(256); }

	UINT32 soundStarted(UINT32 number, const CHAR8* file, UINT32 volume, UINT32 loops, INT32 place, UINT32 delay) override
	{
		// Whatever has no end is the weather's or the helicopter's, not the battle's.
		if (loops < 1 || loops > CoopSession::MaximumCoopBattleSoundLoops || !volume) return NO_SAMPLE;
		CoopBattleEvent event;
		event.kind = Kind::Sound;
		if (number == NO_SAMPLE)
		{
			// Every computer says for itself that there is a new message.
			if (!file || strstr(file, "newbeep") != nullptr) return NO_SAMPLE;
			event.flags |= Flag::Named;
			event.name = file;
		}
		else event.what = number;
		event.volume = static_cast<std::uint8_t>((std::min)(volume, UINT32{127}));
		event.loops = static_cast<std::uint8_t>(loops);
		if (place >= 0)
		{
			event.flags |= Flag::Placed | Flag::Fades;
			event.grid = place;
		}
		Note* const made = note(std::move(event), place >= 0 ? Audience::Heard : Audience::Everyone, delay);
		if (!made || delay) return NO_SAMPLE;
		made->sound = nextSound_;
		nextSound_ = nextSound_ < LastTellingSound ? nextSound_ + 1 : FirstTellingSound;
		return made->sound;
	}
	void soundEnded(UINT32 sound) override
	{
		if (sound < FirstTellingSound || sound > LastTellingSound) return;
		CoopBattleEvent event;
		event.kind = Kind::SoundEnd;
		if (Note* const made = note(std::move(event), Audience::Everyone)) made->sound = sound;
	}

	void voiceStarted(const TacticalActor& actor, const CHAR8* file, UINT32 volume, BOOLEAN softer, BOOLEAN cuts) override
	{
		if (!file) return;
		CoopBattleEvent event;
		event.kind = Kind::Sound;
		event.name = file;
		event.volume = static_cast<std::uint8_t>((std::min)(volume, UINT32{127}));
		event.loops = 1;
		event.flags = Flag::Named;
		if (!TileIsOutOfBounds(actor.position().gridNo()))
		{
			event.flags |= Flag::Placed;
			event.grid = actor.position().gridNo();
			if (softer) event.flags |= Flag::Fades;
		}
		const bool seen = PersonSeen(actor);
		// Whose voice an unseen one is stays unknown.
		if (seen && person(actor, event)) event.flags |= cuts ? Flag::Voice | Flag::Cuts : Flag::Voice;
		note(std::move(event), seen ? Audience::Everyone : Audience::Heard);
	}

	void animationStarted(const TAG_anitile_params& params, TAG_anitile& animation) override
	{
		// Doors, smoke and what goes round and round belong to the state of the world; a
		// tracer's light goes with its bullet.
		if (params.uiFlags & (ANITILE_DOOR | ANITILE_EXISTINGTILE | ANITILE_SMOKE_EFFECT | ANITILE_OPTIMIZEFORSMOKEEFFECT |
			ANITILE_PAUSED | ANITILE_PAUSE_AFTER_LOOP | ANITILE_LOOPING | ANITILE_REVERSE_LOOPING | ANITILE_LIGHT)) return;
		CoopBattleEvent event;
		event.kind = Kind::Tile;
		event.grid = params.sGridNo;
		event.level = static_cast<std::int8_t>(params.ubLevelID);
		event.tileFlags = params.uiFlags & CoopSession::CoopBattleTileFlags;
		event.x = params.sX; event.y = params.sY; event.z = params.sZ;
		event.delay = params.sDelay;
		event.frame = params.sStartFrame;
		if (params.uiKeyFrame1Code == ANI_KEYFRAME_BEGIN_TRANSLUCENCY) event.clearFrame = params.ubKeyFrame1;
		if (params.uiFlags & (ANITILE_USE_DIRECTION_FOR_START_FRAME | ANITILE_USE_4DIRECTION_FOR_START_FRAME))
			event.direction = static_cast<std::uint8_t>(params.uiUserData3);
		if (params.uiFlags & ANITILE_CACHEDTILE)
		{
			event.flags |= Flag::Named;
			event.name = params.zCachedFile;
		}
		else event.what = params.usTileIndex;
		const bool explosion = (params.uiFlags & ANITILE_EXPLOSION) != 0;
		Note* const made = note(std::move(event), explosion ? Audience::Everyone : Audience::Seen);
		if (!made) return;
		// Some callers put it in its exact place only after this.
		made->animation = &animation;
		made->explosion = explosion;
		made->explosionSlot = explosion ? static_cast<INT32>(params.uiUserData3) : -1;
	}

	void bulletFlies(INT32 number) override
	{
		const BULLET* const bullet = GetBulletPtr(number);
		if (!bullet || !bullet->fReal) return;
		Mover& mover = bullets_[static_cast<std::size_t>(number)];
		if (!mover.id)
		{
			// The others are nothing but the smoke or the fire behind them.
			if (bullet->usFlags & (BULLET_FLAG_CREATURE_SPIT | BULLET_FLAG_MISSILE | BULLET_FLAG_SMALL_MISSILE |
				BULLET_FLAG_TANK_CANNON | BULLET_FLAG_FLAME | BULLET_FLAG_WHITESMOKE)) return;
			if (bullet->fFragment && fragments_ >= MaximumFragments) return;
			mover.look = bullet->usFlags & BULLET_FLAG_KNIFE ? Look::Knife : Look::Bullet;
			mover.fragment = bullet->fFragment != FALSE;
			mover.flags = static_cast<std::uint8_t>((LightsUp(*bullet) ? Flag::Tracer : 0) | (mover.fragment ? Flag::Fragment : 0));
			const TacticalActor* const shooter = bullet->ubFirerID != NOBODY ?
				GetJa2SoldierRepository().resolve(bullet->ubFirerID.i) : nullptr;
			mover.direction = static_cast<std::uint8_t>(atan8(0, 0,
				static_cast<INT16>(static_cast<FLOAT>(bullet->qIncrX) / FIXEDPT_FRACTIONAL_RESOLUTION * 100),
				static_cast<INT16>(static_cast<FLOAT>(bullet->qIncrY) / FIXEDPT_FRACTIONAL_RESOLUTION * 100)) & 7);
			// A burst throws its fragments where everybody sees the burst.
			mover.partly = !mover.fragment && shooter && !PersonSeen(*shooter);
			if (mover.fragment) ++fragments_;
		}
		fly(mover, bullet->sGridNo, Cell(bullet->qCurrX), Cell(bullet->qCurrY), Height(bullet->qCurrZ),
			mover.fragment ? 2 * BulletStepMs : BulletStepMs);
	}
	void bulletEnds(INT32 number) override
	{
		const BULLET* const bullet = GetBulletPtr(number);
		if (!bullet) return;
		Mover& mover = bullets_[static_cast<std::size_t>(number)];
		if (!mover.id) return;
		if (mover.fragment && fragments_) --fragments_;
		end(mover, bullet->sGridNo, Cell(bullet->qCurrX), Cell(bullet->qCurrY), Height(bullet->qCurrZ));
	}

	void objectFlies(const REAL_OBJECT& object) override
	{
		if (object.iID < 0) return;
		const auto found = objects_.find(object.iID);
		if (!object.fVisible)
		{
			// Caught, or gone under water.
			landed(object);
			return;
		}
		const UINT16 item = object.Obj.usItem;
		// Stock shows it once it has left the first tile; a mortar shell is only its smoke.
		if (found == objects_.end() && (!object.uiNumTilesMoved || item >= MAXITEMS ||
			(Item[item].usItemClass == IC_BOMB && object.ubActionCode == THROW_ARM_ITEM))) return;
		try
		{
			Mover& mover = objects_[object.iID];
			if (!mover.id)
			{
				mover.look = Look::Item;
				mover.what = item;
				const TacticalActor* const owner = object.ubOwner != NOBODY ?
					GetJa2SoldierRepository().resolve(object.ubOwner.i) : nullptr;
				mover.partly = owner && !PersonSeen(*owner);
			}
			fly(mover, object.sGridNo, static_cast<std::int16_t>(object.Position.x), static_cast<std::int16_t>(object.Position.y),
				ObjectHeight(object), ObjectStepMs);
		}
		catch (...) {}
	}
	void objectEnds(const REAL_OBJECT& object) override { landed(object); }

	void muzzleLit(const TacticalActor& actor, INT32 grid) override
	{
		CoopBattleEvent event;
		event.kind = Kind::Light;
		event.grid = grid;
		event.light = Light::Small;
		event.delay = MuzzleLightMs;
		note(std::move(event), PersonSeen(actor) ? Audience::Everyone : Audience::Seen);
	}

	void personMarked(const TacticalActor& actor, BOOLEAN brief) override
	{
		CoopBattleEvent event;
		event.kind = Kind::PersonMark;
		event.flags = brief ? Flag::Short : 0;
		event.grid = actor.position().gridNo();
		if (PersonSeen(actor) && person(actor, event)) note(std::move(event), Audience::Everyone);
	}
	void placeMarked(INT32 grid, INT8 level) override { mark(Kind::PlaceMark, grid, level); }
	void itemsMarked(INT32 grid, INT8 level) override { mark(Kind::ItemMark, grid, level); }

	void cameraToPerson(const TacticalActor& actor, BOOLEAN slide) override
	{
		CoopBattleEvent event;
		event.flags = slide ? Flag::Slide : 0;
		const bool known = person(actor, event);
		// Stock's own merc of the moment is nobody's here: every player has another one, and
		// goes to that (cameraToSelected). The circles it drew just now do not count either.
		if (slide && actor.identity().id() == gusSelectedSoldier)
		{
			if (known && !notes_.empty() && notes_.back().event.kind == Kind::PersonMark &&
				notes_.back().event.actorSlot == event.actorSlot) notes_.pop_back();
			return;
		}
		if (!known || !PersonSeen(actor)) return;
		event.kind = Kind::CameraToPerson;
		event.grid = actor.position().gridNo();
		if (actor.roster().team() == gbPlayerNum) event.flags |= Flag::Own;
		note(std::move(event), Audience::Everyone);
	}
	void cameraToPlace(INT32 grid, BOOLEAN slide) override
	{
		CoopBattleEvent event;
		event.kind = Kind::CameraToPlace;
		event.flags = slide ? Flag::Slide : 0;
		event.grid = grid;
		note(std::move(event), Audience::Everyone);
	}
	void cameraToSelected() override
	{
		CoopBattleEvent event;
		event.kind = Kind::CameraToSelected;
		event.flags = Flag::Slide;
		note(std::move(event), Audience::Everyone);
	}
	void cameraToMiss(const TacticalActor& shooter, INT32 grid) override
	{
		CoopBattleEvent event;
		event.kind = Kind::CameraToPlace;
		event.flags = Flag::Own;
		event.grid = grid;
		if (person(shooter, event)) note(std::move(event), Audience::Everyone);
	}

	void lifeShown(const TacticalActor& actor, INT32 lost) override
	{
		CoopBattleEvent event;
		event.kind = Kind::Life;
		event.amount = lost;
		if (!lost || !PersonSeen(actor) || !person(actor, event)) return;
		// Stock's setting for how much a hit tells; life given back it always shows.
		const UINT8 shown = actor.roster().team() == gbPlayerNum ? gGameExternalOptions.ubPlayerHitCount :
			gGameExternalOptions.ubEnemyHitCount;
		if (lost > 0 && shown == 2) return;
		if (lost > 0 && shown)
		{
			event.flags = Flag::Hidden;
			event.amount = 1;
		}
		note(std::move(event), Audience::Everyone);
	}

	void write(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book)
	{
		settle();
		// One player's own merc moves only that player's camera.
		(void)log_.write(book, [&](const CoopBattleEvent& event) {
			return !CoopSession::IsCoopBattleCamera(event.kind) || !(event.flags & Flag::Own) ||
				view.controls({event.actorSlot, event.actorIncarnation});
		});
		CoopSession::CoopBookWriter bombs;
		if (!countdowns_.empty()) CoopSession::WriteCoopBattleCountdowns(bombs, log_.world(), countdowns_);
		(void)book.write(CoopSession::CoopBookChapter::BattleEvents, CoopSession::CoopBattleCountdownPage, bombs.bytes());
	}

private:
	static std::int16_t Cell(FIXEDPT value) noexcept { return static_cast<std::int16_t>(FIXEDPT_TO_INT32(value)); }
	static std::int16_t Height(FIXEDPT value) noexcept
	{
		return static_cast<std::int16_t>(CONVERT_HEIGHTUNITS_TO_PIXELS(FIXEDPT_TO_INT32(value)));
	}
	static std::int16_t ObjectHeight(const REAL_OBJECT& object) noexcept
	{
		return static_cast<std::int16_t>(CONVERT_HEIGHTUNITS_TO_PIXELS(static_cast<INT16>(object.Position.z)));
	}

	static bool person(const TacticalActor& actor, CoopBattleEvent& event) noexcept
	{
		const TacticalEntityId id = GetJa2TacticalEntityDirectory().identity(actor.identity().id().i);
		event.actorSlot = id.slot;
		event.actorIncarnation = id.incarnation;
		return id.valid();
	}

	// Called from the middle of stock's work: it only remembers. The rest waits for the
	// next page (settle).
	Note* note(CoopBattleEvent&& event, Audience audience, std::uint64_t delay = 0) noexcept
	{
		if (notes_.size() >= MaximumNotes) return nullptr;
		try
		{
			Note made;
			made.event = std::move(event);
			made.event.at = Now() + delay;
			made.world = CurrentWorld();
			made.audience = audience;
			notes_.push_back(std::move(made));
			return &notes_.back();
		}
		catch (...) { return nullptr; }
	}

	void mark(Kind kind, INT32 grid, INT8 level) noexcept
	{
		CoopBattleEvent event;
		event.kind = kind;
		event.grid = grid;
		event.level = level > 0 ? 1 : 0;
		note(std::move(event), Audience::Everyone);
	}

	void landed(const REAL_OBJECT& object)
	{
		const auto found = objects_.find(object.iID);
		if (found == objects_.end()) return;
		end(found->second, object.sGridNo, static_cast<std::int16_t>(object.Position.x),
			static_cast<std::int16_t>(object.Position.y), ObjectHeight(object));
		objects_.erase(found);
	}

	void fly(Mover& mover, INT32 grid, std::int16_t x, std::int16_t y, std::int16_t z, std::uint64_t step)
	{
		const std::uint64_t now = Now();
		const bool first = !mover.id;
		if (first) mover.id = nextMover_++;
		else if (now < mover.noted + step || (x == mover.x && y == mover.y && z == mover.z && now < mover.noted + 10 * step)) return;
		// It lay still since the last note: it did not creep here all that time.
		else if (now > mover.noted + 3 * step && (x != mover.x || y != mover.y || z != mover.z))
			moved(mover, Kind::MoverAt, grid, mover.x, mover.y, mover.z, now - step);
		moved(mover, first ? Kind::MoverStart : Kind::MoverAt, grid, x, y, z, now);
	}
	void end(Mover& mover, INT32 grid, std::int16_t x, std::int16_t y, std::int16_t z)
	{
		moved(mover, Kind::MoverEnd, grid, x, y, z, Now());
		mover = Mover{};
	}
	void moved(Mover& mover, Kind kind, INT32 grid, std::int16_t x, std::int16_t y, std::int16_t z, std::uint64_t at)
	{
		mover.noted = at;
		mover.x = x; mover.y = y; mover.z = z;
		CoopBattleEvent event;
		event.kind = kind;
		event.mover = mover.id;
		event.look = mover.look;
		event.what = mover.what;
		event.direction = mover.direction;
		event.flags = mover.flags;
		event.grid = grid;
		event.x = x; event.y = y; event.z = z;
		if (Note* const made = note(std::move(event), Audience::Everyone))
		{
			made->event.at = at;
			made->partly = mover.partly;
		}
	}

	// A merc of the team looks at this tile, or at the one before it when a wall is hit.
	bool seen(INT32 grid, INT8 level)
	{
		if (TileIsOutOfBounds(grid)) return false;
		const std::uint64_t now = Now();
		if (looked_.size() > 2048) looked_.clear();
		auto& known = looked_[grid * 2 + (level > 0 ? 1 : 0)];
		if (known.first > now) return known.second;
		known = {now + LookedAtMs, false};
		for (SoldierID id = gTacticalStatus.Team[gbPlayerNum].bFirstID; id <= gTacticalStatus.Team[gbPlayerNum].bLastID; ++id)
		{
			TacticalActor* const merc = GetJa2SoldierRepository().resolve(id.i);
			if (!merc || !merc->roster().active() || !merc->roster().inSector() || merc->vitals().health() < OKLIFE ||
				TileIsOutOfBounds(merc->position().gridNo())) continue;
			const auto sees = [&](INT32 tile) {
				return !TileIsOutOfBounds(tile) &&
					SoldierTo3DLocationLineOfSightTest(merc, tile, level > 0 ? 1 : 0, 0, TRUE, CALC_FROM_ALL_DIRS) != 0;
			};
			if (merc->position().gridNo() == grid || sees(grid))
				return known.second = true;
			const INT16 back = GetDirectionToGridNoFromGridNo(merc->position().gridNo(), grid);
			if (back >= 0 && back < NUM_WORLD_DIRECTIONS && sees(NewGridNo(grid, DirectionInc(static_cast<UINT8>(back)))))
				return known.second = true;
		}
		return false;
	}

	// Everybody is told where this bullet ends and where this bursts, so its splash and its
	// bang there need no merc who looks. Whose voice it is stays a matter of sight.
	bool struck(const CoopBattleEvent& event) const noexcept
	{
		if ((event.kind != Kind::Tile && event.kind != Kind::Sound) || TileIsOutOfBounds(event.grid) ||
			(event.kind == Kind::Sound && (event.flags & Flag::Named))) return false;
		const INT32 row = event.grid / WORLD_COLS, column = event.grid % WORLD_COLS;
		return std::any_of(struck_.begin(), struck_.end(), [&](INT32 grid) {
			const INT32 rows = grid / WORLD_COLS - row, columns = grid % WORLD_COLS - column;
			return rows >= -1 && rows <= 1 && columns >= -1 && columns <= 1;
		});
	}

	static bool StillThere(const Note& note) noexcept
	{
		for (const ANITILE* animation = pAniTileHead; animation; animation = animation->pNext)
			if (animation == note.animation) return animation->sGridNo == note.event.grid && animation->pLevelNode != nullptr;
		return false;
	}
	static INT8 RoofOf(const CoopBattleEvent& event) noexcept
	{
		return event.kind == Kind::Tile && (event.level == ANI_ROOF_LEVEL || event.level == ANI_ONROOF_LEVEL ||
			event.z >= WALL_HEIGHT) ? 1 : 0;
	}

	void placeAnimation(Note& note) const noexcept
	{
		CoopBattleEvent& event = note.event;
		if (StillThere(note))
		{
			const LEVELNODE& node = *note.animation->pLevelNode;
			if (event.flags & Flag::Named)
			{
				event.x = note.animation->sRelativeX;
				event.y = note.animation->sRelativeY;
				event.z = node.sRelativeZ;
			}
			else if (node.uiFlags & LEVELNODE_USEABSOLUTEPOS)
			{
				event.tileFlags |= ANITILE_USEABSOLUTEPOS;
				event.x = node.sRelativeX; event.y = node.sRelativeY; event.z = node.sRelativeZ;
			}
		}
		if (!note.explosion || note.explosionSlot < 0 || note.explosionSlot >= NUM_EXPLOSION_SLOTS) return;
		const EXPLOSIONTYPE& explosion = gExplosionData[note.explosionSlot];
		if (!explosion.fAllocated || explosion.iLightID == -1) return;
		event.light = explosion.Params.ubTypeID == FLASHBANG_EXP ? Light::Blinding : Light::Large;
		if (explosion.Params.bLevel > 0) event.flags |= Flag::OnRoof;
	}

	// The part of an unseen shooter's bullet that is in view is a flight of its own.
	void settlePartOfFlight(CoopBattleEvent&& event)
	{
		const auto part = parts_.find(event.mover);
		const bool showing = part != parts_.end();
		const bool inView = seen(event.grid, event.z >= WALL_HEIGHT ? 1 : 0);
		if (!showing && (!inView || event.kind == Kind::MoverEnd)) return;
		const std::uint32_t whole = event.mover;
		if (!showing)
		{
			event.mover = nextMover_++;
			event.kind = Kind::MoverStart;
			parts_.emplace(whole, event.mover);
		}
		else
		{
			event.mover = part->second;
			event.kind = inView && event.kind != Kind::MoverEnd ? Kind::MoverAt : Kind::MoverEnd;
			event.flags = 0;
			if (event.kind == Kind::MoverEnd) parts_.erase(part);
		}
		log_.add(std::move(event));
	}

	// Once for all players, at a point where nothing of stock's own is half done.
	void settle()
	{
		const std::uint64_t now = Now();
		if (now == settled_) return;
		settled_ = now;
		const std::uint64_t world = CurrentWorld();
		if (world != log_.world())
		{
			log_.begin(world);
			bullets_ = {};
			objects_.clear();
			parts_.clear();
			looked_.clear();
			sounds_.clear();
			countdowns_.clear();
			fragments_ = 0;
			counted_ = 0;
		}
		struck_.clear();
		for (const Note& note : notes_)
			if (note.world == world && note.event.at <= now && !TileIsOutOfBounds(note.event.grid) &&
				(note.explosion || (note.event.kind == Kind::MoverEnd && !note.partly))) struck_.push_back(note.event.grid);
		std::size_t kept = 0;
		for (std::size_t i = 0; i < notes_.size(); ++i)
		{
			Note& note = notes_[i];
			if (note.event.at > now)
			{
				// A sound stock starts later.
				if (kept != i) notes_[kept] = std::move(note);
				++kept;
				continue;
			}
			CoopBattleEvent& event = note.event;
			const bool nowhere = event.kind == Kind::Sound && !(event.flags & Flag::Placed);
			if (note.world != world && !nowhere) continue;
			if (CoopSession::IsCoopBattleMover(event.kind))
			{
				if (note.partly) { settlePartOfFlight(std::move(event)); continue; }
				if (event.kind != Kind::MoverStart) event.flags = 0;
				log_.add(std::move(event));
				continue;
			}
			if (event.kind == Kind::SoundEnd)
			{
				const auto told = std::find_if(sounds_.rbegin(), sounds_.rend(),
					[&](const std::pair<UINT32, std::uint64_t>& sound) { return sound.first == note.sound; });
				if (told == sounds_.rend()) continue;
				event.mover = static_cast<std::uint32_t>(told->second);
				log_.add(std::move(event));
				continue;
			}
			if (note.animation) placeAnimation(note);
			if (note.audience != Audience::Everyone && !struck(event) && !seen(event.grid, RoofOf(event)))
			{
				if (note.audience == Audience::Seen) continue;
				event.grid = CoopSession::CoopBattleHeardPlace(event.grid, WORLD_COLS, WORLD_ROWS);
				if (event.grid < 0) continue;
			}
			const std::uint64_t number = log_.add(std::move(event));
			if (!number || note.sound == NO_SAMPLE) continue;
			if (sounds_.size() >= MaximumTellingSounds) sounds_.pop_front();
			sounds_.emplace_back(note.sound, number);
		}
		notes_.erase(notes_.begin() + static_cast<std::ptrdiff_t>(kept), notes_.end());
		log_.forget(now);
		if (now >= counted_ + 500)
		{
			counted_ = now;
			countdowns_.clear();
			if (world)
			{
				counting = &countdowns_;
				VisitExplosionWarnings(&CountDown);
				counting = nullptr;
			}
		}
	}

	static void CountDown(INT32 grid, INT8 level, INT8 delay)
	{
		if (counting && !TileIsOutOfBounds(grid) && delay > 0 && delay <= 120 &&
			counting->size() < CoopSession::MaximumCoopBattleCountdowns)
			counting->push_back({grid, static_cast<std::int8_t>(level > 0 ? 1 : 0), delay});
	}
	static inline std::vector<CoopSession::CoopBattleCountdown>* counting = nullptr;

	CoopSession::CoopBattleEventLog log_;
	std::vector<Note> notes_;
	std::array<Mover, NUM_BULLET_SLOTS> bullets_{};
	std::unordered_map<INT32, Mover> objects_;
	// Unseen shooters' bullets in view: their number here and the one the players have.
	std::unordered_map<std::uint32_t, std::uint32_t> parts_;
	std::unordered_map<INT32, std::pair<std::uint64_t, bool>> looked_;
	std::vector<INT32> struck_;
	// Stock's numbers of the last sounds and those of their events.
	std::deque<std::pair<UINT32, std::uint64_t>> sounds_;
	UINT32 nextSound_ = FirstTellingSound;
	std::vector<CoopSession::CoopBattleCountdown> countdowns_;
	std::uint32_t nextMover_ = 1;
	unsigned fragments_ = 0;
	std::uint64_t settled_ = 0;
	std::uint64_t counted_ = 0;
};

std::unique_ptr<Recorder> recorder;
}

void BindDedicatedCoopBattleEvents() noexcept
{
	UnbindDedicatedCoopBattleEvents();
	try
	{
		recorder = std::make_unique<Recorder>();
		gpBattleEventObserver = recorder.get();
	}
	catch (...) {}
}

void UnbindDedicatedCoopBattleEvents() noexcept
{
	if (recorder && gpBattleEventObserver == recorder.get()) gpBattleEventObserver = NULL;
	recorder.reset();
}

void WriteDedicatedCoopBattleEvents(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book)
{
	if (recorder) recorder->write(view, book);
}
