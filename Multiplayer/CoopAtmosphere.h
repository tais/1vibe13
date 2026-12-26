#ifndef MULTIPLAYER_COOP_ATMOSPHERE_H
#define MULTIPLAYER_COOP_ATMOSPHERE_H

#include "CoopBook.h"

#include <cstddef>
#include <cstdint>

// The chapter Atmosphere of the shared book: what a co-op client cannot derive itself
// about the sounds and pictures around the game. Which song stock would play now, the
// weather over the loaded sector, a counter of its lightning, and the sector for the
// loading picture. The hour is not on it: that is in the campaign's status, and a clock
// here would send the page every second.
//
// Nothing here says more than stock's own music and weather do: the song tells that an
// enemy is about, not where or how many.
namespace CoopSession
{
enum class CoopMusicSituation : std::uint8_t
{
	Nothing, EnemyPresent, Battle, Victory, Death, Count
};

enum class CoopWeather : std::uint8_t
{
	Normal, Rain, Thunderstorm, Sandstorm, Snow, Count
};

struct CoopAtmosphere
{
	CoopMusicSituation music = CoopMusicSituation::Nothing;
	// The creatures' songs instead of the ordinary ones (stock's UseCreatureMusic).
	bool creatures = false;
	// The sector that is loaded, or being entered; 0/0/0 for none.
	std::uint8_t x = 0, y = 0, z = 0;
	// The game has just started: stock shows the helicopter for that first sector.
	bool landing = false;
	CoopWeather weather = CoopWeather::Normal;
	// Goes up with every flash of lightning. It wraps; only a change matters.
	std::uint16_t lightning = 0;

	bool inSector() const noexcept { return x != 0; }
};

inline constexpr std::uint8_t CoopAtmospherePageNumber = 0;
inline constexpr std::size_t CoopAtmosphereWireSize = 9;

inline bool SameCoopAtmosphere(const CoopAtmosphere& a, const CoopAtmosphere& b) noexcept
{
	return a.music == b.music && a.creatures == b.creatures && a.x == b.x && a.y == b.y && a.z == b.z &&
		a.landing == b.landing && a.weather == b.weather && a.lightning == b.lightning;
}

// Underground there is no weather, and the first landing is above ground.
inline bool ValidCoopAtmosphere(const CoopAtmosphere& value) noexcept
{
	if (value.music >= CoopMusicSituation::Count || value.weather >= CoopWeather::Count) return false;
	if (!value.x) return !value.y && !value.z && !value.landing && value.weather == CoopWeather::Normal;
	return value.x <= 16 && value.y >= 1 && value.y <= 16 && value.z <= 3 &&
		(value.z == 0 || (value.weather == CoopWeather::Normal && !value.landing));
}

inline bool WriteCoopAtmosphere(CoopBookWriter& output, const CoopAtmosphere& value)
{
	if (!ValidCoopAtmosphere(value)) return false;
	output.u8(static_cast<std::uint8_t>(value.music));
	output.flag(value.creatures);
	output.u8(value.x);
	output.u8(value.y);
	output.u8(value.z);
	output.flag(value.landing);
	output.u8(static_cast<std::uint8_t>(value.weather));
	output.u16(value.lightning);
	return true;
}

// False, and `output` untouched, for a page that is not exactly one of these.
inline bool ReadCoopAtmosphere(CoopBookReader& input, CoopAtmosphere& output) noexcept
{
	CoopAtmosphere value;
	value.music = static_cast<CoopMusicSituation>(input.u8());
	value.creatures = input.flag();
	value.x = input.u8();
	value.y = input.u8();
	value.z = input.u8();
	value.landing = input.flag();
	value.weather = static_cast<CoopWeather>(input.u8());
	value.lightning = input.u16();
	if (!input.done() || !ValidCoopAtmosphere(value)) return false;
	output = value;
	return true;
}

// Stock plays its victory and death songs once, when it happens. The server has no
// sound, so its music mode stays there until the next thing happens; after this long it
// is no news any more, and somebody who joins or reconnects hears no triumph.
inline constexpr std::uint64_t CoopMusicNewsMilliseconds = 120000;

class CoopMusicNews
{
public:
	CoopMusicSituation observe(CoopMusicSituation situation, std::uint64_t nowMilliseconds) noexcept
	{
		if (!seen_ || situation != last_)
		{
			seen_ = true;
			last_ = situation;
			since_ = nowMilliseconds;
		}
		const bool once = situation == CoopMusicSituation::Victory || situation == CoopMusicSituation::Death;
		return once && nowMilliseconds - since_ >= CoopMusicNewsMilliseconds ? CoopMusicSituation::Nothing : situation;
	}

private:
	CoopMusicSituation last_ = CoopMusicSituation::Nothing;
	std::uint64_t since_ = 0;
	bool seen_ = false;
};

// Counts the times a flag of the game went up between two looks.
class CoopRisingCount
{
public:
	std::uint16_t observe(bool up) noexcept
	{
		if (up && !up_) ++count_;
		up_ = up;
		return count_;
	}

private:
	std::uint16_t count_ = 0;
	bool up_ = false;
};
}

#endif
