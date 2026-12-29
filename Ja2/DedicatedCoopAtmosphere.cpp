#include "DedicatedCoopAtmosphere.h"

#include "types.h"
#include "Game Clock.h"
#include "Music Control.h"
#include "Overhead.h"
#include "Isometric Utils.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "SoldierRepository.h"
#include "Sound Control.h"
#include "TacticalActor.h"
#include "TacticalActorStateFlags.h"
#include "Timer Control.h"
#include "environment.h"
#include "strategicmap.h"
#include "worlddef.h"

#include <Multiplayer/CoopAtmosphere.h>
#include <Multiplayer/CoopBattleEvents.h>

#include <algorithm>
#include <array>
#include <limits>

// Up while a flash lights the sector (environment.cpp).
extern BOOLEAN gfLightningInProgress;

namespace
{
CoopSession::CoopMusicSituation MusicSituation() noexcept
{
	using Situation = CoopSession::CoopMusicSituation;
	switch (GetMusicMode())
	{
		case MUSIC_TACTICAL_ENEMYPRESENT: return Situation::EnemyPresent;
		case MUSIC_TACTICAL_BATTLE: return Situation::Battle;
		case MUSIC_TACTICAL_VICTORY: return Situation::Victory;
		case MUSIC_TACTICAL_DEATH: return Situation::Death;
		default: return Situation::Nothing;
	}
}

CoopSession::CoopWeather SectorWeather() noexcept
{
	using Weather = CoopSession::CoopWeather;
	switch (GetWeatherInCurrentSector())
	{
		case WEATHER_FORECAST_RAIN: return Weather::Rain;
		case WEATHER_FORECAST_THUNDERSHOWERS: return Weather::Thunderstorm;
		case WEATHER_FORECAST_SANDSTORM: return Weather::Sandstorm;
		case WEATHER_FORECAST_SNOW: return Weather::Snow;
		default: return Weather::Normal;
	}
}

// Under this morale stock's mercs say their words another way
// (LOW_MORALE_BATTLE_SND_THREASHOLD in TacticalActorBattleSounds.cpp).
constexpr INT8 LowSpiritsMorale = 35;

void WriteVoices(CoopSession::CoopBookPublisher& book)
{
	std::array<const TacticalActor*, NUM_PROFILES> speaking{};
	const auto& repository = GetJa2SoldierRepository();
	const std::size_t last = gTacticalStatus.Team[OUR_TEAM].bLastID.i;
	for (std::size_t slot = gTacticalStatus.Team[OUR_TEAM].bFirstID.i; slot <= last && slot < repository.capacity(); ++slot)
	{
		const TacticalActor* const merc = repository.resolve(slot);
		if (!merc || !merc->roster().active() || (merc->status().flags() & SOLDIER_VEHICLE)) continue;
		const std::size_t profile = merc->identity().profile();
		if (profile < speaking.size() && profile != NO_PROFILE) speaking[profile] = merc;
	}
	CoopSession::CoopMercVoices voices;
	for (std::size_t profile = 0; profile < speaking.size(); ++profile)
	{
		if (!speaking[profile] || gMercProfiles[profile].usVoiceIndex > (std::numeric_limits<std::uint16_t>::max)()) continue;
		CoopSession::CoopMercVoice voice;
		voice.profile = static_cast<std::uint16_t>(profile);
		voice.voice = static_cast<std::uint16_t>(gMercProfiles[profile].usVoiceIndex);
		voice.low = speaking[profile]->morale().morale() < LowSpiritsMorale;
		(void)voices.add(voice);
	}
	CoopSession::CoopBookWriter output;
	CoopSession::WriteCoopMercVoices(output, voices);
	(void)book.write(CoopSession::CoopBookChapter::Atmosphere, CoopSession::CoopVoicesPageNumber, output.bytes());
}

// Stock's SetPositionSndsVolumeAndPanning keeps the sound of a body nobody sees this low.
constexpr UINT8 UnseenVolume = 10;
static_assert(CoopSession::MaximumCoopLastingSounds == MAX_POSITION_SOUND_EFFECT_SLOTS,
	"every one of stock's positional sounds has a place on the page");

void WriteLastingSounds(CoopSession::CoopBookPublisher& book)
{
	std::array<POSITION_SOUND_STATE, MAX_POSITION_SOUND_EFFECT_SLOTS> states{};
	const std::size_t count = GetPositionSnds(states.data(), static_cast<UINT32>(states.size()));
	CoopSession::CoopLastingSounds sounds;
	for (std::size_t index = 0; index < count; ++index)
	{
		const POSITION_SOUND_STATE& state = states[index];
		if (TileIsOutOfBounds(state.sGridNo) || state.uiSoundToPlay > (std::numeric_limits<std::uint16_t>::max)()) continue;
		CoopSession::CoopLastingSound row;
		row.slot = static_cast<std::uint8_t>(state.iIndex);
		row.grid = state.sGridNo;
		row.sound = static_cast<std::uint16_t>(state.uiSoundToPlay);
		row.volume = state.ubVolume;
		row.always = (state.uiFlags & POSITION_SOUND_STATIONATY_OBJECT) != 0;
		if (state.uiFlags & POSITION_SOUND_FROM_SOLDIER)
		{
			const TacticalActor* const body = GetJa2SoldierRepository().resolve(state.uiData);
			if (!body || !body->roster().active() || !body->roster().inSector()) continue;
			if (body->awareness().visibility() == -1)
			{
				row.volume = (std::min)(row.volume, UnseenVolume);
				row.grid = CoopSession::CoopBattleHeardPlace(row.grid, WORLD_COLS, WORLD_ROWS);
			}
		}
		(void)sounds.add(row);
	}
	CoopSession::CoopBookWriter output;
	CoopSession::WriteCoopLastingSounds(output, sounds);
	(void)book.write(CoopSession::CoopBookChapter::Atmosphere, CoopSession::CoopLastingSoundsPageNumber, output.bytes());
}
}

void WriteDedicatedCoopAtmosphere(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book)
{
	// The same for every player: who looks first sees the change, the others its result.
	static CoopSession::CoopMusicNews news;
	static CoopSession::CoopRisingCount lightning;
	CoopSession::CoopAtmosphere page;
	page.music = news.observe(MusicSituation(), GetJA2MonotonicMilliseconds());
	page.creatures = UsingCreatureMusic() != FALSE;
	page.lightning = lightning.observe(gfLightningInProgress != FALSE);
	// On the map no sector is loaded; what stands in the globals there is the last one.
	if (!view.strategic && gWorldSectorX >= 1 && gWorldSectorX <= 16 && gWorldSectorY >= 1 && gWorldSectorY <= 16 &&
		gbWorldSectorZ >= 0 && gbWorldSectorZ <= 3)
	{
		page.x = static_cast<std::uint8_t>(gWorldSectorX);
		page.y = static_cast<std::uint8_t>(gWorldSectorY);
		page.z = static_cast<std::uint8_t>(gbWorldSectorZ);
		if (!page.z)
		{
			page.landing = DidGameJustStart() != FALSE;
			page.weather = SectorWeather();
		}
	}
	CoopSession::CoopBookWriter output;
	if (CoopSession::WriteCoopAtmosphere(output, page))
		(void)book.write(CoopSession::CoopBookChapter::Atmosphere, CoopSession::CoopAtmospherePageNumber, output.bytes());
	WriteVoices(book);
	if (page.inSector()) WriteLastingSounds(book);
}
