#include "DedicatedCoopAtmosphere.h"

#include "types.h"
#include "Game Clock.h"
#include "Music Control.h"
#include "Timer Control.h"
#include "environment.h"
#include "strategicmap.h"

#include <Multiplayer/CoopAtmosphere.h>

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
}
