#include "CoopClientAtmosphere.h"

#include "CoopClientAtmospherePolicy.h"
#include "CoopClientBook.h"
#include "CoopClientOverheadMap.h"
#include "CoopClientScenes.h"
#include "CoopClientSectorPicture.h"
#include "CoopClientShop.h"
#include "FullEngineCoopClientMessageLogPolicy.h"
#include "FullEngineCoopClientPresentationRuntime.h"
#include "FullEngineCoopClientRuntime.h"
#include "FullEngineCoopClientScreen.h"

#include "Ambient Control.h"
#include "Animated ProgressBar.h"
#include "Animation Data.h"
#include "Cursor Control.h"
#include "FileMan.h"
#include "Font Control.h"
#include "Font.h"
#include "GameSettings.h"
#include "Loading Screen.h"
#include "Map Screen Interface.h"
#include "Music Control.h"
#include "Overhead Types.h"
#include "Rain.h"
#include "Render Dirty.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "SmokeEffects.h"
#include "Sound Control.h"
#include "Timer Control.h"
#include "renderworld.h"
#include "Isometric Utils.h"
#include "WorldDat.h"
#include "environment.h"
#include "gameloop.h"
#include "local.h"
#include "mainmenuscreen.h"
#include "message.h"
#include "screenids.h"
#include "soundman.h"
#include "sysutil.h"
#include "video.h"
#include "vsurface.h"
#include "worlddef.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <iterator>

namespace
{
constexpr std::uint64_t MusicStepMilliseconds = 10;
constexpr std::uint64_t SameWordMilliseconds = 2000;

// What guiSAVEBUFFER holds for the scenes. Stock's renderers use it, too, so this is
// forgotten whenever the map or a sector is drawn.
enum class SavedPicture : std::uint8_t { None, Title, Captured, Loading };

struct LoadingKey
{
	std::int16_t x = 0, y = 0;
	std::int8_t z = 0;
	bool night = false, landing = false;

	bool sameSector(const LoadingKey& other) const noexcept { return x == other.x && y == other.y && z == other.z; }
	bool operator==(const LoadingKey& other) const noexcept
	{
		return sameSector(other) && night == other.night && landing == other.landing;
	}
	bool valid() const noexcept { return x >= 1 && x <= 16 && y >= 1 && y <= 16 && z >= 0 && z <= 3; }
};

struct AmbienceKey
{
	std::uint8_t x = 0, y = 0, z = 0;
	std::int32_t tileset = -1;
	CoopClientDayPart part = CoopClientDayPart::Day;

	bool operator==(const AmbienceKey& other) const noexcept
	{
		return x == other.x && y == other.y && z == other.z && tileset == other.tileset && part == other.part;
	}
};

struct MercVoice
{
	bool ready = false;
	bool attention = false;
	std::uint64_t at = 0;
	std::uint32_t sound = NO_SAMPLE;
	// How many files this voice has for each of the words; 0 = not counted yet.
	unsigned set = 0;
	std::array<std::uint8_t, CoopClientWords> files{};
};

struct AtmosphereState
{
	// The engine is up and one of the co-op screens has run.
	bool started = false;
	CoopClientSceneInput screen;
	CoopClientScene scene;
	SavedPicture saved = SavedPicture::None;
	LoadingKey loading;
	bool hintChosen = false, titleMissing = false, bar = false;
	// The sector's first picture takes long: its fade begins with the second one.
	bool sectorSeen = false, sectorFades = false;
	std::uint64_t sectorSince = 0;

	std::uint64_t pageChanges = 0;
	bool havePage = false;
	CoopSession::CoopAtmosphere page;
	CoopSession::CoopMercVoices team;
	unsigned minuteOfDay = 12 * 60;

	CoopClientSongChoice song;
	bool creatures = false;
	std::uint64_t musicAt = 0;

	bool ambience = false;
	AmbienceKey ambienceKey;
	bool steady = false;
	CoopSession::CoopWeather weather = CoopSession::CoopWeather::Normal;
	std::uint32_t weatherSound = NO_SAMPLE;
	CoopClientThunder thunder;
	CoopClientLightning lightning;
	std::uint8_t flash = 0;
	// The sounds that stand at a place, and stock's number for each of them here.
	CoopSession::CoopLastingSounds told;
	std::array<CoopSession::CoopLastingSound, CoopSession::MaximumCoopLastingSounds> lasting{};
	std::array<std::int32_t, CoopSession::MaximumCoopLastingSounds> lastingSound{};
	bool lastingKept = false;
	std::uint64_t lastingAt = 0;

	CoopClientButtonSound buttons;
	CoopClientTurnSound turn;
	std::uint64_t world = 0;
	TacticalEntityId selected;

	std::array<MercVoice, NUM_PROFILES> voices{};
};

AtmosphereState& State() noexcept
{
	static AtmosphereState state;
	return state;
}

void ReadPage(AtmosphereState& state) noexcept
{
	const auto chapter = CoopSession::CoopBookChapter::Atmosphere;
	const std::uint64_t changes = CoopClientBookChanges(chapter);
	if (state.pageChanges == changes) return;
	state.pageChanges = changes;
	state.havePage = false;
	if (const auto* page = CoopClientBookPage(chapter, CoopSession::CoopAtmospherePageNumber))
	{
		CoopSession::CoopBookReader reader(page->bytes);
		state.havePage = CoopSession::ReadCoopAtmosphere(reader, state.page);
	}
	state.team.count = 0;
	if (const auto* page = CoopClientBookPage(chapter, CoopSession::CoopVoicesPageNumber))
	{
		CoopSession::CoopBookReader reader(page->bytes);
		(void)CoopSession::ReadCoopMercVoices(reader, state.team);
	}
	state.told.count = 0;
	if (const auto* page = CoopClientBookPage(chapter, CoopSession::CoopLastingSoundsPageNumber))
	{
		CoopSession::CoopBookReader reader(page->bytes);
		(void)CoopSession::ReadCoopLastingSounds(reader, state.told);
	}
}

void ReadHour(AtmosphereState& state) noexcept
{
	CoopSession::CoopCampaignStatus status;
	bool leader = false;
	if (GetFullEngineCoopClientRuntime().campaignStatus(status, leader))
		state.minuteOfDay = CoopClientMinuteOfDay(static_cast<std::uint32_t>(status.worldSeconds));
}

// ---- Pictures -----------------------------------------------------------------------

void SaveFrame() noexcept
{
	BlitBufferToBuffer(FRAME_BUFFER, guiSAVEBUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
}

void RestoreFrame() noexcept
{
	BlitBufferToBuffer(guiSAVEBUFFER, FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
}

void BlackFrame() noexcept
{
	ColorFillVideoSurfaceArea(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0);
}

void DrawTitle(AtmosphereState& state) noexcept
{
	if (state.saved == SavedPicture::Title)
	{
		RestoreFrame();
		return;
	}
	state.saved = SavedPicture::None;
	if (state.titleMissing) return;
	try { state.titleMissing = !DrawMainMenuPictures(); }
	catch (...) { state.titleMissing = true; }
	if (state.titleMissing) BlackFrame();
	else state.saved = SavedPicture::Title;
}

// The hint of the loading picture stands among the messages after it, for who reads slowly.
void TellHint() noexcept
{
	CHAR16 hint[CoopSession::CoopMessageLogLineUnits + 1] = {};
	if (TakeLoadScreenHintForLog(hint, static_cast<UINT32>(std::size(hint))))
		(void)GetFullEngineCoopClientRuntime().addOwnMessage(FullEngineCoopClientLocalLine(hint, FONT_GRAY2, MSG_INTERFACE));
}

void DrawLoading(AtmosphereState& state, const LoadingKey& key) noexcept
{
	if (state.saved == SavedPicture::Loading && state.loading == key)
	{
		RestoreFrame();
		return;
	}
	BlackFrame();
	try
	{
		DrawLoadScreenWithID(GetLoadScreenIDAt(key.x, key.y, key.z, key.night, key.landing), key.x, key.y);
		if (!state.hintChosen)
		{
			SetNewLoadScreenHint();
			state.hintChosen = true;
		}
		// Stock writes the hint as it makes the bar. The bar itself comes with the loading.
		CreateLoadingScreenProgressBar(FALSE);
		RemoveProgressBar(0);
	}
	// A sector's own picture comes from the installation's scripts and tables.
	catch (...) { BlackFrame(); }
	SetFontShadow(DEFAULT_SHADOW);
	SaveFrame();
	state.saved = SavedPicture::Loading;
	state.loading = key;
}

// ---- Songs --------------------------------------------------------------------------

UINT8 MusicModeFor(CoopClientSong song) noexcept
{
	switch (song)
	{
		case CoopClientSong::MainMenu: return MUSIC_MAIN_MENU;
		case CoopClientSong::Laptop: return MUSIC_LAPTOP;
		case CoopClientSong::Nothing: return MUSIC_TACTICAL_NOTHING;
		case CoopClientSong::EnemyPresent: return MUSIC_TACTICAL_ENEMYPRESENT;
		case CoopClientSong::Battle: return MUSIC_TACTICAL_BATTLE;
		case CoopClientSong::Victory: return MUSIC_TACTICAL_VICTORY;
		case CoopClientSong::Death: return MUSIC_TACTICAL_DEATH;
	}
	return MUSIC_TACTICAL_NOTHING;
}

// `scene`: a scene has the screen and its own song; the songs here come back after it.
void ServiceMusic(AtmosphereState& state, bool sector, bool scene, std::uint64_t now) noexcept
{
	const CoopSession::CoopAtmosphere* page = state.havePage ? &state.page : nullptr;
	UseMusicForRemoteGame(CoopClientNightTime(state.minuteOfDay));
	// Only when the server changes it: stock's victory turns the creatures' songs off
	// itself, and each change starts the song again.
	if (!scene && page && page->creatures != state.creatures)
	{
		state.creatures = page->creatures;
		UseCreatureMusic(state.creatures);
	}
	const UINT8 mode = GetMusicMode();
	const bool triumph = IsMusicPlaying() && (mode == MUSIC_TACTICAL_VICTORY || mode == MUSIC_TACTICAL_DEATH);
	const CoopClientSong song = CoopClientSongFor(sector || state.screen.campaign, !sector && state.screen.laptop, page);
	// While the connection is away the song goes on; the title's is for who has no campaign.
	if (!scene && !state.scene.away() && state.song.choose(song, triumph)) SetMusicMode(MusicModeFor(song));
	// Stock's counters stand still on a client, which has no clock of its own to run.
	if (now >= state.musicAt + MusicStepMilliseconds)
	{
		state.musicAt = now;
		ZEROTIMECOUNTER(giTimerCounters[MUSICOVERHEAD]);
	}
	MusicPoll(FALSE);
}

// ---- The sounds of the place ---------------------------------------------------------

void StopWeatherSound(AtmosphereState& state) noexcept
{
	if (state.weatherSound != NO_SAMPLE) SoundStop(state.weatherSound);
	state.weatherSound = NO_SAMPLE;
}

void StopLastingSounds(AtmosphereState& state) noexcept
{
	if (!state.lastingKept) return;
	state.lastingKept = false;
	for (const std::int32_t sound : state.lastingSound) DeletePositionSnd(sound);
	SetPositionSndsInActive();
}

// Stock's positional sounds, which follow the view (SetPositionSndsVolumeAndPanning).
void ServiceLastingSounds(AtmosphereState& state, std::uint64_t now) noexcept
{
	if (!state.lastingKept)
	{
		if (!state.told.count) return;
		state.lastingKept = true;
		state.lasting = {};
		state.lastingSound.fill(-1);
		SetPositionSndsActive();
	}
	for (std::size_t slot = 0; slot < state.lasting.size(); ++slot)
	{
		const CoopSession::CoopLastingSound* wanted = nullptr;
		for (std::size_t index = 0; index < state.told.count; ++index)
			if (state.told.rows[index].slot == slot) wanted = &state.told.rows[index];
		if (wanted && TileIsOutOfBounds(wanted->grid)) wanted = nullptr;
		CoopSession::CoopLastingSound& kept = state.lasting[slot];
		std::int32_t& sound = state.lastingSound[slot];
		if (wanted && *wanted == kept) continue;
		if (sound != -1 && wanted && wanted->sound == kept.sound && wanted->volume == kept.volume && wanted->always == kept.always)
			SetPositionSndGridNo(sound, wanted->grid);
		else
		{
			DeletePositionSnd(sound);
			sound = wanted ? NewPositionSnd(wanted->grid, wanted->always ? POSITION_SOUND_STATIONATY_OBJECT : 0, 0,
				wanted->sound, wanted->volume) : -1;
		}
		kept = wanted ? *wanted : CoopSession::CoopLastingSound{};
	}
	if (now < state.lastingAt + 100) return;
	state.lastingAt = now;
	SetPositionSndsVolumeAndPanning();
}

// Stock's sound of fires in the view (UpdateFireAmbient).
void ServiceFire(std::uint64_t now) noexcept
{
	bool burning = false;
	FullEngineCoopClientPresentationView view;
	if (gGameExternalOptions.fEnableTA && GetFullEngineCoopClientRuntime().presentationView(view) && view.snapshot != nullptr)
		if (const auto* const picture = CoopClientSectorPicture(*view.snapshot, view.state.worldGeneration))
			for (const auto& entry : picture->pages())
				for (const CoopSession::CoopSectorCloud& cloud : entry.second.clouds)
				{
					const std::int32_t grid = static_cast<std::int32_t>(cloud.row) * WORLD_COLS + cloud.column;
					burning = burning || (cloud.type == BURNABLEGAS_SMOKE_EFFECT && !TileIsOutOfBounds(grid) && GridNoOnScreen(grid));
				}
	UpdateFireAmbientFor(burning ? TRUE : FALSE, static_cast<UINT32>(now));
}

void StopAmbience(AtmosphereState& state) noexcept
{
	if (!state.ambience) return;
	state.ambience = state.steady = false;
	SoundStopAllRandom();
	StopSSA();
	StopFireAmbient();
	StopLastingSounds(state);
	StopWeatherSound(state);
	state.weather = CoopSession::CoopWeather::Normal;
	state.thunder.forget();
	state.lightning.forget();
	state.flash = 0;
}

void StartRandomSounds(const AmbienceKey& key) noexcept
{
	SoundStopAllRandom();
	if (gfBasement || gfCaves || key.tileset < 0 || key.tileset >= MAX_TILESETS ||
		!LoadAmbientControlFile(gTilesets[key.tileset].ubAmbientID)) return;
	for (INT32 index = 0; index < gsNumAmbData && index < MAX_AMBIENT_SOUNDS; ++index)
		if (gAmbData[index].ubTimeCatagory == static_cast<UINT8>(key.part))
			(void)SetupNewAmbientSound(static_cast<UINT32>(index));
}

void ServiceAmbience(AtmosphereState& state, bool sector, std::uint64_t now) noexcept
{
	using Weather = CoopSession::CoopWeather;
	const CoopSession::CoopAtmosphere& page = state.page;
	if (!sector || !state.havePage || !page.inSector())
	{
		StopAmbience(state);
		return;
	}
	const bool fresh = !state.ambience;
	state.ambience = true;
	const AmbienceKey key{page.x, page.y, page.z, giCurrentTilesetID, CoopClientDayPartAt(state.minuteOfDay)};
	const bool moved = fresh || key.x != state.ambienceKey.x || key.y != state.ambienceKey.y || key.z != state.ambienceKey.z;
	if (fresh || !(key == state.ambienceKey)) StartRandomSounds(key);
	state.ambienceKey = key;

	// Stock's steady sound gives way to the rain, and is chosen again after it.
	const bool steady = page.weather == Weather::Normal;
	if (moved || steady != state.steady)
	{
		if (steady) StartSSA(key.x, key.y, static_cast<INT8>(key.z), CoopClientDarkOutside(state.minuteOfDay),
			state.minuteOfDay / 60);
		else StopSSA();
	}
	state.steady = steady;

	const Weather weather = gGameSettings.fOptions[TOPTION_RAIN_SOUND] ? page.weather : Weather::Normal;
	if (moved || weather != state.weather)
	{
		StopWeatherSound(state);
		if (weather == Weather::Thunderstorm) state.weatherSound = PlayJA2Ambient(RAIN_1, 140, 0);
		else if (weather == Weather::Sandstorm) state.weatherSound = PlayJA2Ambient(WIND, 105, 0);
		else if (weather == Weather::Rain) state.weatherSound = PlayJA2Ambient(RAIN_1, 70, 0);
	}
	state.weather = weather;
	if (state.thunder.observe(page.lightning, now, 1000 + SoundRandomRange(4000)) && page.weather == Weather::Thunderstorm)
		(void)PlayJA2Ambient(LIGHTNING_1 + SoundRandomRange(2), HIGHVOLUME, 1);
	ServiceLastingSounds(state, now);
	ServiceFire(now);
	const std::uint8_t flash = state.lightning.observe(page.lightning, now, SoundRandomRange(3));
	state.flash = page.weather == Weather::Thunderstorm ? flash : 0;
}

UINT8 StockWeather(CoopSession::CoopWeather weather) noexcept
{
	switch (weather)
	{
		case CoopSession::CoopWeather::Rain: return WEATHER_FORECAST_RAIN;
		case CoopSession::CoopWeather::Thunderstorm: return WEATHER_FORECAST_THUNDERSHOWERS;
		case CoopSession::CoopWeather::Sandstorm: return WEATHER_FORECAST_SANDSTORM;
		case CoopSession::CoopWeather::Snow: return WEATHER_FORECAST_SNOW;
		default: return WEATHER_FORECAST_NORMAL;
	}
}

// Stock's drops, flakes and sand. It draws them over the tactical screen alone: not behind
// its message boxes, which are a screen of their own, not over the overhead map, and beside
// the boxes of who speaks. Around the shop's screen they hang still, and none is on it.
void ServiceRain(const AtmosphereState& state, bool sector, std::uint64_t now) noexcept
{
	UINT8 weather = WEATHER_FORECAST_NORMAL, light = 0;
	FullEngineCoopClientPresentationView view;
	if (sector && state.havePage && state.page.inSector() && !FullEngineCoopClientBattleCovered() &&
		!CoopClientOverheadMapOpen() && GetFullEngineCoopClientRuntime().presentationView(view) && view.snapshot != nullptr)
	{
		weather = StockWeather(state.page.weather);
		light = view.snapshot->lighting().ambientLightLevel;
	}
	// Not enough memory for the drops: the sector is there without them.
	SGPRect dry[FullEngineCoopClientDryPlaces];
	const std::size_t boxes = weather == WEATHER_FORECAST_NORMAL ? 0 : FullEngineCoopClientDryBoxes(dry);
	const auto fall = [&] { RenderRainFor(weather, light, static_cast<UINT32>(now), dry, static_cast<UINT32>(boxes)); };
	try
	{
		if (CoopClientShopOpen())
		{
			const auto screen = OverrideCurrentScreen(SHOPKEEPER_SCREEN);
			fall();
		}
		else fall();
	}
	catch (...) { }
}

// ---- The mercs ----------------------------------------------------------------------

// Stock's battle sound (TacticalActorBattleSounds) for the two words that answer the
// player. The client's mercs are pictures of the server's: who spoke last is kept here.
void Say(std::uint16_t profile, std::uint8_t bodyType, std::int32_t grid, bool attention, UINT32 loud = HIGHVOLUME) noexcept
{
	AtmosphereState& state = State();
	if (bodyType == ROBOTNOWEAPON)
	{
		const UINT32 volume = CalculateSpeechVolume(HIGHVOLUME);
		PlayJA2Sample(attention ? ROBOT_GREETING : ROBOT_BEEP, RATE_11025,
			grid < 0 ? volume : SoundVolume(static_cast<INT8>(volume), grid), 1, grid < 0 ? MIDDLEPAN : SoundDir(grid));
		return;
	}
	if (profile >= state.voices.size() || profile == NO_PROFILE) return;
	MercVoice& voice = state.voices[profile];
	const std::uint64_t now = GetJA2MonotonicMilliseconds();
	if (voice.ready && voice.attention == attention && now < voice.at + SameWordMilliseconds) return;
	if (voice.sound != NO_SAMPLE && SoundIsPlaying(voice.sound)) return;
	voice.ready = true;
	voice.attention = attention;
	voice.at = now;
	if (!attention && (gGameSettings.fOptions[TOPTION_MUTE_CONFIRMATIONS] ||
		static_cast<INT32>(SoundRandomRange(100)) >= gGameExternalOptions.iChanceSayAnnoyingPhrase)) return;

	// The voice of a merc the players made, and everybody's spirits, are the server's.
	const CoopSession::CoopMercVoice* const told = state.team.find(profile);
	const unsigned set = told ? told->voice : gMercProfiles[profile].usVoiceIndex ? gMercProfiles[profile].usVoiceIndex : profile;
	if (voice.set != set)
	{
		voice.set = set;
		voice.files = {};
	}
	const CoopClientWord spoken = CoopClientWordFor(attention, told && told->low);
	const char* const word = spoken.name;
	char name[SGPFILENAME_LEN], found[SGPFILENAME_LEN];
	std::uint8_t& files = voice.files[spoken.index];
	if (!files)
		for (files = 1; files < 99; ++files)
		{
			std::snprintf(name, sizeof(name), "BATTLESNDS\\%03u_%s%u", set, word, files + 1u);
			if (!SoundFileExists(name, found)) break;
		}
	const unsigned choice = 1 + SoundRandomRange(files);
	// The first one is called with or without its number.
	bool have = false;
	if (choice == 1)
	{
		std::snprintf(name, sizeof(name), "BATTLESNDS\\%03u_%s", set, word);
		have = SoundFileExists(name, found) != FALSE;
	}
	if (!have)
	{
		std::snprintf(name, sizeof(name), "BATTLESNDS\\%03u_%s%u", set, word, choice);
		have = SoundFileExists(name, found) != FALSE;
	}
	if (!have)
	{
		std::snprintf(name, sizeof(name), "BATTLESNDS\\%c_%s", bodyType == REGFEMALE ? 'f' : 'm', word);
		have = SoundFileExists(name, found) != FALSE;
	}
	if (!have) return;
	SOUNDPARMS parameters;
	std::memset(&parameters, 0xff, sizeof(parameters));
	parameters.uiSpeed = RATE_11025;
	parameters.uiVolume = CalculateSpeechVolume(loud);
	parameters.uiLoop = 1;
	parameters.uiPan = grid < 0 ? MIDDLEPAN : SoundDir(grid);
	parameters.uiPriority = GROUP_PLAYER;
	voice.sound = SoundPlay(found, &parameters);
}

void SayAttention(const TacticalWorldSnapshot& snapshot, TacticalEntityId actor) noexcept
{
	const TacticalActorSnapshot* const merc = snapshot.find(actor);
	if (merc && merc->team == OUR_TEAM && merc->life >= OKLIFE)
		Say(merc->profile, merc->presentation.bodyType, merc->grid, true);
}

void ServiceSectorSounds(AtmosphereState& state, bool sector) noexcept
{
	FullEngineCoopClientPresentationView view;
	if (!sector || !GetFullEngineCoopClientRuntime().presentationView(view) || view.snapshot == nullptr)
	{
		state.turn.forget();
		state.selected = {};
		return;
	}
	if (state.world != view.state.worldGeneration)
	{
		state.world = view.state.worldGeneration;
		state.turn.forget();
		state.selected = {};
	}
	const TacticalEntityId selected = GetFullEngineCoopClientSelectedActor();
	const TacticalTurnSnapshot& turn = view.snapshot->turn();
	const bool interrupt = turn.interruptPhase == TacticalInterruptPhase::Active;
	if (state.turn.observe(turn.turnBased && turn.inCombat, turn.activeTeam == OUR_TEAM &&
			turn.interruptPhase == TacticalInterruptPhase::None, turn.serial, interrupt, turn.interruptSerial))
	{
		// The server's gong is one of its battle sounds, where it sends those.
		if (!CoopClientBookPage(CoopSession::CoopBookChapter::BattleEvents))
			PlayJA2Sample(ENDTURN_1, RATE_11025, MIDVOLUME, 1, MIDDLEPAN);
		SayAttention(*view.snapshot, selected);
	}
	else if (selected.valid() && state.selected.valid() && !(selected == state.selected) &&
		!gGameSettings.fOptions[TOPTION_MUTE_CONFIRMATIONS])
		SayAttention(*view.snapshot, selected);
	if (selected.valid()) state.selected = selected;
}

// ---- The interface ------------------------------------------------------------------

void ServiceButtons(AtmosphereState& state) noexcept
{
	switch (state.buttons.observe(GetFullEngineCoopClientHeldControl()))
	{
		case CoopClientClick::In: PlayJA2Sample(SM_SWITCH2_IN, RATE_11025, 15, 1, MIDDLEPAN); break;
		case CoopClientClick::Out: PlayJA2Sample(SM_SWITCH2_OUT, RATE_11025, 15, 1, MIDDLEPAN); break;
		case CoopClientClick::None: break;
	}
}
}

void AdvanceCoopClientScene(const CoopClientSceneInput& input) noexcept
{
	AtmosphereState& state = State();
	state.started = true;
	state.screen = input;
	ReadPage(state);
	ReadHour(state);
	CoopClientSceneNow now;
	now.nowMilliseconds = GetJA2MonotonicMilliseconds();
	now.campaign = input.campaign;
	now.returning = input.returning;
	now.map = input.map;
	now.entering = input.entering;
	now.zoom = !gGameExternalOptions.fDisableStrategicTransition;
	const CoopClientScenePart before = state.scene.part();
	bool capture = false;
	const CoopClientScenePart part = state.scene.advance(now, capture);
	if (capture)
	{
		SaveFrame();
		state.saved = SavedPicture::Captured;
	}
	switch (part)
	{
		case CoopClientScenePart::None:
			state.saved = SavedPicture::None;
			state.hintChosen = false;
			break;
		case CoopClientScenePart::Zoom:
			if (before != CoopClientScenePart::Zoom)
			{
				static char blast[] = "SOUNDS\\Final Psionic Blast 01 (16-44).wav";
				PlayJA2SampleFromFile(blast, RATE_11025, HIGHVOLUME, 1, MIDDLEPAN);
			}
			break;
		case CoopClientScenePart::Title:
		case CoopClientScenePart::Held: state.hintChosen = false; break;
		case CoopClientScenePart::FadeOut:
		case CoopClientScenePart::Loading: break;
	}
}

namespace
{
bool HidePointer() noexcept
{
	try { return SetCurrentCursorFromDatabase(VIDEO_NO_CURSOR) != FALSE; }
	catch (...) { return false; }
}
}

bool HideCoopClientPointer() noexcept { return State().scene.hidesPointer() && HidePointer(); }

void CoopClientMapShown() noexcept { State().scene.mapShown(); }

void CoopClientSceneCovered() noexcept { State().scene.covered(); }

bool DrawCoopClientScene() noexcept
{
	AtmosphereState& state = State();
	const std::uint64_t elapsed = state.scene.elapsed(GetJA2MonotonicMilliseconds());
	switch (state.scene.part())
	{
		case CoopClientScenePart::None: return false;
		case CoopClientScenePart::Title: DrawTitle(state); break;
		case CoopClientScenePart::Held:
		case CoopClientScenePart::FadeOut:
			if (state.saved == SavedPicture::Captured) RestoreFrame();
			break;
		case CoopClientScenePart::Zoom:
			if (state.saved == SavedPicture::Captured)
			{
				const CoopClientZoomFrame zoom = CoopClientZoomAt(elapsed, SCREEN_WIDTH, SCREEN_HEIGHT);
				if (zoom.darken) ShadowVideoSurfaceRectUsingLowPercentTable(guiSAVEBUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
				SGPRect from, to;
				from.iLeft = zoom.left;
				from.iTop = zoom.top;
				from.iRight = zoom.right;
				from.iBottom = zoom.bottom;
				to.iLeft = to.iTop = 0;
				to.iRight = SCREEN_WIDTH;
				to.iBottom = SCREEN_HEIGHT;
				BltStretchVideoSurface(FRAME_BUFFER, guiSAVEBUFFER, 0, 0, 0, &from, &to);
			}
			break;
		case CoopClientScenePart::Loading:
		{
			LoadingKey key;
			if (state.havePage && state.page.inSector())
			{
				key.x = state.page.x;
				key.y = state.page.y;
				key.z = static_cast<std::int8_t>(state.page.z);
				key.landing = state.page.landing;
			}
			key.night = CoopClientNightTime(state.minuteOfDay);
			if (key.valid()) DrawLoading(state, key);
			// The connection is away, and with it the page that names the sector.
			else if (state.saved == SavedPicture::Loading) RestoreFrame();
			// The server says in a moment which sector it is, or it has none yet.
			else if (elapsed > 2 * CoopClientZoomMilliseconds) DrawTitle(state);
			break;
		}
	}
	return true;
}

bool CoopClientSceneQuiet() noexcept { return State().scene.quiet(GetJA2MonotonicMilliseconds()); }

bool CoopClientSceneHoldsSectorLoad() noexcept
{
	return State().scene.holdsLoading(GetJA2MonotonicMilliseconds(), !gGameExternalOptions.fDisableStrategicTransition);
}

void BeginCoopClientSectorLoad(std::int16_t x, std::int16_t y, std::int8_t z) noexcept
{
	AtmosphereState& state = State();
	LoadingKey key;
	key.x = x;
	key.y = y;
	key.z = z;
	if (!state.started || !key.valid()) return;
	ReadPage(state);
	key.night = CoopClientNightTime(state.minuteOfDay);
	key.landing = state.havePage && state.page.landing && state.page.x == x && state.page.y == y && state.page.z == z;
	if (state.saved == SavedPicture::Loading && state.loading.sameSector(key)) key = state.loading;
	DrawLoading(state, key);
	SetFrameFadeAlpha(0);
	// Another sector may follow at once: its first picture comes up out of the black, too.
	state.sectorSeen = state.sectorFades = false;
	// Until the next frame, which draws the pointer again.
	(void)HidePointer();
	CreateLoadingScreenProgressBar(FALSE);
	InvalidateScreen();
	state.bar = true;
	RenderProgressBar(0, 0);
}

void CoopClientSectorLoadStep(unsigned from, unsigned to) noexcept
{
	if (!State().bar) return;
	SetRelativeStartAndEndPercentage(0, static_cast<UINT16>(from), static_cast<UINT16>(to), nullptr);
	RenderProgressBar(0, 100);
}

void EndCoopClientSectorLoad() noexcept
{
	AtmosphereState& state = State();
	if (!state.bar) return;
	state.bar = false;
	RemoveProgressBar(0);
	SetFontShadow(DEFAULT_SHADOW);
}

void PlayCoopClientTyping(bool removing) noexcept
{
	PlayJA2Sample(removing ? REMOVING_TEXT : ENTERING_TEXT, RATE_11025, BTNVOLUME, 1, MIDDLEPAN);
}

void PlayCoopClientClick() noexcept { PlayJA2Sample(SM_SWITCH2_IN, RATE_11025, 15, 1, MIDDLEPAN); }

void CoopClientMapGlow(std::int32_t cell) noexcept
{
	static std::int32_t last = -1;
	if (cell >= 0 && cell != last) PlayGlowRegionSound();
	last = cell;
}

void SayCoopClientOk(std::uint16_t profile, std::uint8_t bodyType, std::int32_t grid) noexcept
{
	Say(profile, bodyType, grid, false);
}

void SayCoopClientHere(std::uint16_t profile, std::uint8_t bodyType, std::int32_t grid) noexcept
{
	if (!gGameSettings.fOptions[TOPTION_MUTE_CONFIRMATIONS]) Say(profile, bodyType, grid, true, MIDVOLUME);
}

void SayCoopClientOkOnMap(const std::uint16_t* profiles, std::size_t count) noexcept
{
	// The robot is no one to ask (stock's AM_A_ROBOT).
	const auto answers = [](std::uint16_t profile) noexcept {
		return profile < NUM_PROFILES && profile != NO_PROFILE && gMercProfiles[profile].ubBodyType != ROBOTNOWEAPON;
	};
	UINT32 able = 0;
	for (std::size_t index = 0; index < count; ++index) able += answers(profiles[index]) ? 1 : 0;
	if (!able) return;
	UINT32 chosen = SoundRandomRange(able);
	for (std::size_t index = 0; index < count; ++index)
	{
		if (!answers(profiles[index]) || chosen-- > 0) continue;
		Say(profiles[index], gMercProfiles[profiles[index]].ubBodyType, -1, false);
		return;
	}
}

void ServiceCoopClientAtmosphere() noexcept
{
	AtmosphereState& state = State();
	const bool sector = GetCurrentScreen() == GAME_SCREEN && GetFullEngineCoopClientPresentationReadiness().ready();
	if (sector) state.started = true;
	// The engine starts on this path, too: nothing of it before it is there.
	if (!state.started) return;
	const std::uint64_t now = GetJA2MonotonicMilliseconds();
	ReadPage(state);
	ReadHour(state);

	std::uint8_t fade = 0;
	if (sector)
	{
		state.scene.sectorShown();
		TellHint();
		state.saved = SavedPicture::None;
		state.hintChosen = false;
		if (!state.sectorSeen || !state.sectorFades)
		{
			state.sectorFades = state.sectorSeen;
			state.sectorSeen = true;
			state.sectorSince = now;
		}
		fade = CoopClientFadeInAlpha(now - state.sectorSince);
	}
	else
	{
		state.sectorSeen = state.sectorFades = false;
		if (state.scene.part() == CoopClientScenePart::FadeOut) fade = CoopClientFadeOutAlpha(state.scene.elapsed(now));
	}
	// A Meanwhile, the ending and the film fade by themselves (CoopClientScenes.h).
	const bool scene = CoopClientSceneShown();
	if (!scene) SetFrameFadeAlpha(fade);

	ServiceMusic(state, sector, scene, now);
	ServiceAmbience(state, sector, now);
	ServiceRain(state, sector, now);
	ServiceSectorSounds(state, sector);
	ServiceButtons(state);
}

std::uint8_t CoopClientLightningNow() noexcept { return State().flash; }
