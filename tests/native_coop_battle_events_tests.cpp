// What the dedicated server's recorder tells the players of a battle, with stock's own
// world, bullets and tile animations: nothing that the team does not see or hear.
#include "DedicatedCoopBattleEvents.h"
#include "DedicatedServerOptions.h"
#include "BattleEventObserver.h"
#include "Animation Control.h"
#include "Bullets.h"
#include "Explosion Control.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "Isometric Utils.h"
#include "MemMan.h"
#include "Overhead.h"
#include "Soldier Profile Constants.h"
#include "SoldierRepository.h"
#include "Sound Control.h"
#include "TacticalActor.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "Tile Animation.h"
#include "World Tile Map.h"
#include "connect.h"
#include "opplist.h"
#include "random.h"
#include "renderworld.h"
#include "sgp.h"
#include "soundman.h"
#include "tiledef.h"
#include "worlddef.h"
#include <Engine/Core/SimulationRandom.h>
#include <Multiplayer/CoopBattleEvents.h>
#include <vfs/Core/vfs.h>
#include <vfs/Core/Location/vfs_directory_tree.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{ std::fprintf(stderr, "%s\n", message ? message : ""); std::exit(1); }

extern BOOLEAN fTracer;

namespace
{
using namespace CoopSession;
using Kind = CoopBattleEventKind;
int failures = 0;
#define CHECK(condition, message) do { if (!(condition)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, message); } } while (false)

constexpr std::uint64_t Epoch = 5;

// One player's pages, and the events that are new on them.
struct Reader
{
	CoopBookView view;
	CoopBookPublisher book;
	std::unique_ptr<CoopBookStore> store = std::make_unique<CoopBookStore>();
	std::uint64_t taken = 0;
	std::uint64_t world = 0;

	std::vector<CoopBattleEvent> news()
	{
		// The notes are settled once in a millisecond.
		std::this_thread::sleep_for(std::chrono::milliseconds(3));
		WriteDedicatedCoopBattleEvents(view, book);
		TransportPeer line;
		line.value = 1;
		book.flush(line, Epoch, [&](const std::uint8_t* bytes, std::size_t size) { return store->receive(bytes, size, Epoch); });
		std::vector<CoopBattleEvent> found;
		CoopBattleEventHead head;
		const CoopBookPage* const first = store->page(CoopBookChapter::BattleEvents, CoopBattleEventHeadPage);
		CHECK(first && ReadCoopBattleEventHead(first->bytes, head), "the head can be read");
		world = head.world;
		for (unsigned i = FirstCoopBattleEventPage; i < FirstCoopBattleEventPage + unsigned(CoopBattleEventPages); ++i)
		{
			const CoopBookPage* const page = store->page(CoopBookChapter::BattleEvents, static_cast<std::uint8_t>(i));
			CoopBattleEventPage events;
			if (!page) continue;
			CHECK(ReadCoopBattleEventPage(page->bytes, events), "what the server writes can be read");
			for (const CoopBattleEvent& event : events.events) if (event.number > taken) found.push_back(event);
		}
		std::sort(found.begin(), found.end(), [](const CoopBattleEvent& a, const CoopBattleEvent& b) { return a.number < b.number; });
		if (!found.empty()) taken = found.back().number;
		return found;
	}
};

bool Only(const std::vector<CoopBattleEvent>& events, Kind kind) { return events.size() == 1 && events.front().kind == kind; }
}

int main()
{
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	CHECK(InstallGameSimulationRandom(20261225) == GameSimulationRandomInstallError::None, "native RNG installed");
	GameContext& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(),
		"the battle event fixture starts");
	if (failures) return 1;
	auto& repository = GetJa2SoldierRepository();
	repository.initializeSlots(); ResetJa2TacticalActorRosters();
	CHECK(AllocateWorldTileMap(static_cast<std::uint32_t>(WORLD_MAX)), "a world is there");
	gubWorldMovementCosts = static_cast<UINT8 (*)[MAXDIR][2]>(MemAlloc(static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2));
	if (!gubWorldMovementCosts || !GetWorldTileMapSize()) return 1;
	std::memset(gubWorldMovementCosts, 0, static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2);
	InitRenderParams(0); NotifyJa2TacticalWorldLoaded(1);
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
	gbPlayerNum = OUR_TEAM; gusSelectedSoldier = SoldierID{0};
	is_networked = is_client = is_server = false;
	for (auto& team : gTacticalStatus.Team) { team.bFirstID = SoldierID{1}; team.bLastID = SoldierID{0}; }
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0};
	gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{3};
	gTacticalStatus.Team[ENEMY_TEAM].bFirstID = SoldierID{263};
	gTacticalStatus.Team[ENEMY_TEAM].bLastID = SoldierID{263};

	const INT32 here = 40 * WORLD_COLS + 40, there = 130 * WORLD_COLS + 131;
	TacticalActor& merc = *repository.resolve(3);
	TacticalActor& enemy = *repository.resolve(263);
	for (TacticalActor* actor : {&merc, &enemy})
	{
		const UINT16 slot = actor == &merc ? 3 : 263;
		actor->identity().id() = SoldierID{slot}; actor->identity().incarnation() = slot + 1;
		actor->identity().profile() = NO_PROFILE; actor->identity().bodyType() = REGMALE;
		actor->roster().active() = actor->roster().inSector() = TRUE;
		actor->roster().team() = actor == &enemy ? ENEMY_TEAM : OUR_TEAM;
		actor->roster().side() = actor == &enemy ? 1 : 0;
		actor->aiBehavior().neutral() = FALSE;
		actor->position().gridNo() = actor == &enemy ? there : here;
		actor->position().level() = 0; actor->position().direction() = SOUTH;
		actor->pathing().desiredDirection() = SOUTH;
		actor->animationPlayback().state() = STANDING; actor->animationPlayback().surface() = 0;
		actor->vitals().health() = actor->vitals().maximumHealth() = 100;
		actor->vitals().breath() = actor->vitals().maximumBreath() = 100;
		CHECK(AdoptJa2TacticalEntity(*actor), "the actor has an identity");
	}
	const TacticalEntityId mercId = GetJa2TacticalEntityId(merc), enemyId = GetJa2TacticalEntityId(enemy);
	const auto known = [&](bool seen) { gbPublicOpplist[OUR_TEAM][263] = seen ? SEEN_CURRENTLY : NOT_HEARD_OR_SEEN; };
	known(false);
	// One picture that moves.
	static UINT16 frames[] = {1, 1, 1};
	static TILE_ANIMATION_DATA moving{};
	moving.pusFrames = frames; moving.ubNumFrames = 3;
	giNumberOfTiles = 2;
	gTileDatabase[1] = {}; gTileDatabase[1].pAnimData = &moving;

	const INT32 panBefore = SoundDir(there);
	BindDedicatedCoopBattleEvents();
	CHECK(gpBattleEventObserver != NULL, "the recorder listens");
	CHECK(PlaceOfSoundPan(SoundDir(there)) == there && SoundVolume(65, there) == 65 && PlaceOfSoundPan(MIDDLEPAN) == -1 &&
		PlaceOfSoundPan(static_cast<UINT32>(panBefore)) == -1, "while it does, a sound keeps its place and its own volume");
	const auto owner = std::make_unique<Reader>();
	const auto other = std::make_unique<Reader>();
	owner->view.mercs.push_back(mercId);
	CHECK(owner->news().empty() && other->news().empty() && owner->world != 0 && owner->world == other->world, "nothing has happened yet");

	// Sounds: the exact place only where a merc looks.
	gpBattleEventObserver->soundStarted(DROPEN_1, NULL, 65, 1, here, 0);
	auto news = owner->news();
	CHECK(Only(news, Kind::Sound) && news[0].grid == here && news[0].what == DROPEN_1 && news[0].volume == 65, "a door beside a merc creaks there");
	gpBattleEventObserver->soundStarted(DROPEN_1, NULL, 65, 1, there, 0);
	news = owner->news();
	CHECK(Only(news, Kind::Sound) && news[0].grid == CoopBattleHeardPlace(there, WORLD_COLS, WORLD_ROWS) && news[0].grid != there,
		"one far away is heard, but where it is stays open");
	gpBattleEventObserver->soundStarted(DROPEN_1, NULL, 65, 0, here, 0);
	gpBattleEventObserver->soundStarted(NO_SAMPLE, "Sounds\\newbeep.wav", 65, 1, -1, 0);
	CHECK(owner->news().empty(), "a sound without an end does not travel, nor the beep of a new message");
	gpBattleEventObserver->soundStarted(DROPEN_1, NULL, 65, 1, here, 60);
	CHECK(owner->news().empty(), "a sound stock starts later is not there yet");
	std::this_thread::sleep_for(std::chrono::milliseconds(80));
	CHECK(Only(owner->news(), Kind::Sound), "and then it is");

	// Stock asks whether a sound plays, and ends it later by its number. This machine has no
	// sound: it is what the players hear that counts.
	{
		const std::filesystem::path data = std::filesystem::temp_directory_path() /
			("ja2-sounds-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
		std::filesystem::create_directories(data / "SOUNDS");
		std::ofstream(data / "SOUNDS" / "BURST3.WAV") << "RIFF";
		auto* const profile = new vfs::CVirtualProfile(L"_SOUND_TEST", vfs::Path(data.c_str()), true);
		getVFS()->getProfileStack()->pushProfile(profile);
		auto* const tree = new vfs::CDirectoryTree(vfs::Path(""), vfs::Path(data.c_str()));
		CHECK(tree->init(), "the sounds have a folder");
		profile->addLocation(tree);
		CHECK(getVFS()->addLocation(tree, profile), "the game finds them");
		CHECK(PlayJA2SampleFromFile("SOUNDS\\BURST7.WAV", RATE_11025, 65, 1, SoundDir(here)) == NO_SAMPLE,
			"without the file stock takes the sound of single shots");
		(void)owner->news();
		const UINT32 burst = PlayJA2SampleFromFile("SOUNDS\\BURST3.WAV", RATE_11025, 65, 1, SoundDir(here));
		const UINT32 turret = PlayJA2SampleFromFile("SOUNDS\\BURST3.WAV", RATE_11025, 65, 100, SoundDir(here));
		CHECK(burst != NO_SAMPLE && turret != NO_SAMPLE && turret != burst, "with it a burst has its own sound, and no other on top");
		CHECK(PlayJA2SampleFromFile("SOUNDS\\BURST3.WAV", RATE_11025, 65, 0, SoundDir(here)) == NO_SAMPLE, "what the players do not hear does not play");
		(void)StopJA2Sample(turret);
		news = owner->news();
		CHECK(news.size() == 3 && news[1].kind == Kind::Sound && news[1].loops == 100 && news[2].kind == Kind::SoundEnd &&
			news[2].mover == static_cast<std::uint32_t>(news[1].number), "a turret is heard until it stands still");
		(void)StopJA2Sample(NO_SAMPLE);
		(void)StopJA2Sample(turret + 1);
		CHECK(owner->news().empty(), "the end of a sound nobody heard is not told");
		vfs::CVirtualFileSystem::shutdownVFS();
		std::error_code ignored;
		std::filesystem::remove_all(data, ignored);
	}

	// Voices: whose it is only of somebody in view.
	gpBattleEventObserver->voiceStarted(enemy, "BATTLESNDS\\BAD1_ENEM.WAV", 60, TRUE, FALSE);
	news = owner->news();
	CHECK(Only(news, Kind::Sound) && !(news[0].flags & CoopBattleFlag::Voice) && news[0].actorIncarnation == 0 && news[0].grid != there,
		"an unseen enemy shouts, and nobody knows who or where");
	known(true);
	gpBattleEventObserver->voiceStarted(enemy, "BATTLESNDS\\BAD1_ENEM.WAV", 60, TRUE, FALSE);
	news = owner->news();
	CHECK(Only(news, Kind::Sound) && (news[0].flags & CoopBattleFlag::Voice) && news[0].actorSlot == enemyId.slot && news[0].grid == there,
		"one in view shouts from where they stand");

	// The circles, the camera and the numbers.
	gpBattleEventObserver->personMarked(enemy, FALSE);
	gpBattleEventObserver->cameraToPerson(enemy, FALSE);
	gGameExternalOptions.ubEnemyHitCount = 0;
	gpBattleEventObserver->lifeShown(enemy, 14);
	news = owner->news();
	CHECK(news.size() == 3 && news[0].kind == Kind::PersonMark && news[1].kind == Kind::CameraToPerson && news[2].kind == Kind::Life &&
		news[2].amount == 14 && news[2].actorIncarnation == enemyId.incarnation, "an enemy in view is pointed at, looked at and hurt for all to see");
	gGameExternalOptions.ubEnemyHitCount = 1;
	gpBattleEventObserver->lifeShown(enemy, 14);
	news = owner->news();
	CHECK(Only(news, Kind::Life) && (news[0].flags & CoopBattleFlag::Hidden) && news[0].amount == 1, "a number the settings keep secret does not travel");
	gGameExternalOptions.ubEnemyHitCount = 2;
	gpBattleEventObserver->lifeShown(enemy, 14);
	CHECK(owner->news().empty(), "nor does a hit the settings do not show");
	gGameExternalOptions.ubEnemyHitCount = 0;
	known(false);
	gpBattleEventObserver->personMarked(enemy, FALSE);
	gpBattleEventObserver->cameraToPerson(enemy, TRUE);
	gpBattleEventObserver->lifeShown(enemy, 14);
	gpBattleEventObserver->muzzleLit(enemy, there);
	CHECK(owner->news().empty(), "of an unseen enemy none of this is told");
	(void)other->news();
	gpBattleEventObserver->cameraToPerson(merc, FALSE);
	gpBattleEventObserver->lifeShown(merc, -5);
	news = owner->news();
	CHECK(news.size() == 2 && news[0].kind == Kind::CameraToPerson && news[1].kind == Kind::Life && news[1].amount == -5,
		"a player's own merc moves their camera");
	CHECK(Only(other->news(), Kind::Life), "and nobody else's");
	LocateMiss(merc, there);
	news = owner->news();
	CHECK(Only(news, Kind::CameraToPlace) && (news[0].flags & CoopBattleFlag::Own) && news[0].grid == there &&
		news[0].actorIncarnation == mercId.incarnation && other->news().empty(), "where a shot missed is told to who leads the shooter");
	// The turn begins: stock turns to its own merc of the moment, the players each to theirs.
	gusSelectedSoldier = SoldierID{3};
	gpBattleEventObserver->cameraToSelected();
	SlideTo(SoldierID{3}, SETLOCATOR);
	for (Reader* const player : {owner.get(), other.get()})
	{
		news = player->news();
		CHECK(Only(news, Kind::CameraToSelected) && (news[0].flags & CoopBattleFlag::Slide), "at the start of a turn nobody is taken to another player's merc");
	}
	gusSelectedSoldier = SoldierID{0};

	// Pictures, through stock's own function.
	const auto picture = [](INT32 grid, UINT32 flags) {
		ANITILE_PARAMS parameters;
		memset(&parameters, 0, sizeof(parameters));
		parameters.sGridNo = grid; parameters.ubLevelID = ANI_STRUCT_LEVEL; parameters.usTileIndex = 1; parameters.sDelay = 50;
		parameters.uiFlags = ANITILE_FORWARD | flags;
		return CreateAnimationTile(&parameters);
	};
	ANITILE* const close = picture(here, 0);
	ANITILE* const unseen = picture(there, 0);
	ANITILE* const endless = picture(here, ANITILE_LOOPING);
	CHECK(close && unseen && endless, "stock makes the pictures");
	news = owner->news();
	CHECK(Only(news, Kind::Tile) && news[0].grid == here && news[0].what == 1 && news[0].level == ANI_STRUCT_LEVEL &&
		news[0].tileFlags == CoopBattleTileForward, "a splash is told where a merc looks, not elsewhere, and never one without an end");
	for (ANITILE* const tile : {close, unseen, endless}) DeleteAniTile(tile);
	CHECK(owner->news().empty(), "its end is the client's own affair");

	// Bullets: of an unseen shooter only the part in view.
	const INT32 number = CreateBullet(enemy.identity().id(), TRUE, 0, 0);
	BULLET* const bullet = number >= 0 ? GetBulletPtr(number) : NULL;
	CHECK(bullet != NULL, "stock makes a bullet");
	if (bullet)
	{
		bullet->fReal = TRUE;
		const auto flies = [&](INT32 grid) {
			bullet->sGridNo = grid;
			bullet->qCurrX = static_cast<FIXEDPT>(grid % WORLD_COLS * CELL_X_SIZE + 5) * FIXEDPT_FRACTIONAL_RESOLUTION;
			bullet->qCurrY = static_cast<FIXEDPT>(grid / WORLD_COLS * CELL_Y_SIZE + 5) * FIXEDPT_FRACTIONAL_RESOLUTION;
			bullet->qCurrZ = static_cast<FIXEDPT>(100) * FIXEDPT_FRACTIONAL_RESOLUTION;
			gpBattleEventObserver->bulletFlies(number);
			std::this_thread::sleep_for(std::chrono::milliseconds(60));
		};
		flies(there);
		flies(there - 1);
		CHECK(owner->news().empty(), "a bullet out of the dark is not told while nobody can see it");
		flies(here);
		news = owner->news();
		CHECK(Only(news, Kind::MoverStart) && news[0].x == 405 && news[0].y == 405 && news[0].look == CoopBattleMoverLook::Bullet,
			"it appears where it comes into view");
		const std::uint32_t mover = news.empty() ? 0 : news[0].mover;
		gpBattleEventObserver->bulletEnds(number);
		news = owner->news();
		CHECK(Only(news, Kind::MoverEnd) && news[0].mover == mover, "and is gone where it hits");
		known(true);
		flies(there);
		gpBattleEventObserver->bulletEnds(number);
		news = owner->news();
		CHECK(news.size() == 2 && news[0].kind == Kind::MoverStart && news[0].x == 1315 && news[1].kind == Kind::MoverEnd,
			"the shot of an enemy in view is seen from the muzzle on");
		bullet->fReal = FALSE; bullet->fAllocated = FALSE;
	}
	known(false);

	// A merc's own shot into the dark: everybody sees it go, so everybody sees it hit.
	const auto shot = [&](BOOLEAN piece) {
		const INT32 index = CreateBullet(merc.identity().id(), TRUE, 0, 0);
		BULLET* const flying = index >= 0 ? GetBulletPtr(index) : NULL;
		CHECK(flying != NULL, "stock makes another bullet");
		if (!flying) return;
		flying->fReal = TRUE; flying->fFragment = piece;
		flying->sGridNo = there;
		flying->qCurrX = static_cast<FIXEDPT>(1315) * FIXEDPT_FRACTIONAL_RESOLUTION;
		flying->qCurrY = static_cast<FIXEDPT>(1305) * FIXEDPT_FRACTIONAL_RESOLUTION;
		gpBattleEventObserver->bulletFlies(index);
		gpBattleEventObserver->bulletEnds(index);
		flying->fReal = FALSE; flying->fAllocated = FALSE;
	};
	gGameExternalOptions.ubRealisticTracers = 0;
	fTracer = TRUE;
	shot(FALSE);
	fTracer = FALSE;
	gpBattleEventObserver->soundStarted(DROPEN_1, NULL, 65, 1, there + 1, 0);
	gpBattleEventObserver->voiceStarted(enemy, "BATTLESNDS\\BAD1_ENEM.WAV", 60, TRUE, FALSE);
	ANITILE* const splash = picture(there, 0);
	news = owner->news();
	CHECK(news.size() == 5 && news[0].kind == Kind::MoverStart && news[0].flags == CoopBattleFlag::Tracer && news[1].kind == Kind::MoverEnd &&
		news[2].kind == Kind::Sound && news[2].grid == there + 1 && news[4].kind == Kind::Tile && news[4].grid == there,
		"it glows as stock's tracers do, and its hit is heard and seen where it ends");
	CHECK(news.size() == 5 && news[3].kind == Kind::Sound && news[3].grid != there && !(news[3].flags & CoopBattleFlag::Voice),
		"but not who cries out there");
	if (splash) DeleteAniTile(splash);
	gpBattleEventObserver->soundStarted(DROPEN_1, NULL, 65, 1, there, 0);
	news = owner->news();
	CHECK(Only(news, Kind::Sound) && news[0].grid != there, "and the next thing there is as unknown as before");
	shot(TRUE);
	news = owner->news();
	CHECK(news.size() == 2 && news[0].flags == CoopBattleFlag::Fragment, "a piece of a burst is told as one");

	// Nothing of one sector is told in the next.
	gpBattleEventObserver->placeMarked(here, 0);
	NotifyJa2TacticalWorldUnloaded();
	NotifyJa2TacticalWorldLoaded(2);
	const std::uint64_t before = owner->world;
	CHECK(owner->news().empty() && owner->world != before, "a new world begins with nothing");
	UnbindDedicatedCoopBattleEvents();
	CHECK(gpBattleEventObserver == NULL && SoundDir(there) == panBefore, "without the recorder everything is as in single player");

	std::puts(failures ? "native battle events: FAIL" : "native battle events: PASS");
	return failures ? 1 : 0;
}
