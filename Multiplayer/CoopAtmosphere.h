#ifndef MULTIPLAYER_COOP_ATMOSPHERE_H
#define MULTIPLAYER_COOP_ATMOSPHERE_H

#include "CoopBook.h"

#include <array>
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
//
// Its second page says how each merc of the team answers the player: with which voice,
// and in what spirits. The client's own campaign is cold and knows neither.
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

// How one merc answers. `voice` is the number in its sound files' names: for the mercs
// that come with the game their own, for one the players made the voice they chose.
struct CoopMercVoice
{
	std::uint16_t profile = 0, voice = 0;
	// In low spirits (stock: morale under 35) the same words sound another way.
	bool low = false;
};

inline constexpr std::uint8_t CoopVoicesPageNumber = 1;
inline constexpr std::size_t CoopMercVoiceWireSize = 5;
inline constexpr std::size_t MaximumCoopMercVoices = 255;

// The team's voices, ordered by profile, each of them once.
struct CoopMercVoices
{
	std::array<CoopMercVoice, MaximumCoopMercVoices> rows{};
	std::size_t count = 0;

	bool add(const CoopMercVoice& row) noexcept
	{
		if (count >= rows.size() || (count && row.profile <= rows[count - 1].profile)) return false;
		rows[count++] = row;
		return true;
	}
	const CoopMercVoice* find(std::uint16_t profile) const noexcept
	{
		for (std::size_t index = 0; index < count && rows[index].profile <= profile; ++index)
			if (rows[index].profile == profile) return &rows[index];
		return nullptr;
	}
};

// Nothing is written for no mercs: an empty page is no page.
inline void WriteCoopMercVoices(CoopBookWriter& output, const CoopMercVoices& voices)
{
	if (!voices.count) return;
	output.u16(static_cast<std::uint16_t>(voices.count));
	for (std::size_t index = 0; index < voices.count; ++index)
	{
		output.u16(voices.rows[index].profile);
		output.u16(voices.rows[index].voice);
		output.flag(voices.rows[index].low);
	}
}

// False, and `output` empty, for a page that is not exactly one of these.
inline bool ReadCoopMercVoices(CoopBookReader& input, CoopMercVoices& output) noexcept
{
	output.count = 0;
	const std::size_t rows = input.count(CoopMercVoiceWireSize);
	bool right = rows != 0 && rows <= MaximumCoopMercVoices;
	for (std::size_t index = 0; index < rows && right; ++index)
	{
		CoopMercVoice row;
		row.profile = input.u16();
		row.voice = input.u16();
		row.low = input.flag();
		right = input.ok() && output.add(row);
	}
	if (right && input.done()) return true;
	output.count = 0;
	return false;
}

// A sound that stands at a place for as long as the sector lives, or that somebody carries
// about: the creatures' queen (stock's positional sounds). The client makes it louder and
// quieter as its view moves. What an unseen body makes comes from about there and is low,
// as in stock.
struct CoopLastingSound
{
	std::uint8_t slot = 0;
	std::int32_t grid = -1;
	std::uint16_t sound = 0;
	std::uint8_t volume = 0;
	// Stock never lets one of these fall silent, however far away it is.
	bool always = false;

	bool operator==(const CoopLastingSound& other) const noexcept
	{
		return slot == other.slot && grid == other.grid && sound == other.sound && volume == other.volume &&
			always == other.always;
	}
};

inline constexpr std::uint8_t CoopLastingSoundsPageNumber = 2;
inline constexpr std::size_t CoopLastingSoundWireSize = 9;
inline constexpr std::size_t MaximumCoopLastingSounds = 10; // stock's MAX_POSITION_SOUND_EFFECT_SLOTS

struct CoopLastingSounds
{
	std::array<CoopLastingSound, MaximumCoopLastingSounds> rows{};
	std::size_t count = 0;

	// Ordered by their slots, each of them once.
	bool add(const CoopLastingSound& row) noexcept
	{
		if (count >= rows.size() || row.slot >= MaximumCoopLastingSounds || row.grid < 0 || row.volume > 127 ||
			(count && row.slot <= rows[count - 1].slot)) return false;
		rows[count++] = row;
		return true;
	}
};

// Nothing is written for no sounds: an empty page is no page.
inline void WriteCoopLastingSounds(CoopBookWriter& output, const CoopLastingSounds& sounds)
{
	if (!sounds.count) return;
	output.u16(static_cast<std::uint16_t>(sounds.count));
	for (std::size_t index = 0; index < sounds.count; ++index)
	{
		const CoopLastingSound& row = sounds.rows[index];
		output.u8(row.slot);
		output.i32(row.grid);
		output.u16(row.sound);
		output.u8(row.volume);
		output.flag(row.always);
	}
}

// False, and `output` empty, for a page that is not exactly one of these.
inline bool ReadCoopLastingSounds(CoopBookReader& input, CoopLastingSounds& output) noexcept
{
	output.count = 0;
	const std::size_t rows = input.count(CoopLastingSoundWireSize);
	bool right = rows != 0 && rows <= MaximumCoopLastingSounds;
	for (std::size_t index = 0; index < rows && right; ++index)
	{
		CoopLastingSound row;
		row.slot = input.u8();
		row.grid = input.i32();
		row.sound = input.u16();
		row.volume = input.u8();
		row.always = input.flag();
		right = input.ok() && output.add(row);
	}
	if (right && input.done()) return true;
	output.count = 0;
	return false;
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
