#ifndef COOP_CLIENT_ATMOSPHERE_POLICY_H
#define COOP_CLIENT_ATMOSPHERE_POLICY_H

#include <Multiplayer/CoopAtmosphere.h>

#include <cstddef>
#include <cstdint>

// What the co-op client plays and shows around the game, decided from what the server
// said and the client's own clock. No drawing and no sound here, so it is tested without
// a game (tests/coop_atmosphere_tests.cpp); CoopClientAtmosphere.cpp does the rest.

// ---- The song -----------------------------------------------------------------------

enum class CoopClientSong : std::uint8_t
{
	MainMenu, Laptop, Nothing, EnemyPresent, Battle, Victory, Death
};

// Before there is a campaign stock's main menu plays, and on the laptop its own song;
// everywhere else, map and sector alike, the game's situation decides.
inline CoopClientSong CoopClientSongFor(bool campaign, bool laptop, const CoopSession::CoopAtmosphere* page) noexcept
{
	using Situation = CoopSession::CoopMusicSituation;
	if (!campaign) return CoopClientSong::MainMenu;
	if (laptop) return CoopClientSong::Laptop;
	switch (page ? page->music : Situation::Nothing)
	{
		case Situation::EnemyPresent: return CoopClientSong::EnemyPresent;
		case Situation::Battle: return CoopClientSong::Battle;
		case Situation::Victory: return CoopClientSong::Victory;
		case Situation::Death: return CoopClientSong::Death;
		case Situation::Nothing:
		case Situation::Count: break;
	}
	return CoopClientSong::Nothing;
}

// Which song to ask for now. Only a change is asked for, so a stock screen that sets its
// own song (the laptop) is not fought; and a triumph is not cut short because the server
// no longer calls it news.
class CoopClientSongChoice
{
public:
	// True when `song` must be set now. `triumphPlaying`: the victory or death song is
	// still to be heard.
	bool choose(CoopClientSong song, bool triumphPlaying) noexcept
	{
		if (known_ && song == last_) return false;
		if (known_ && song == CoopClientSong::Nothing && triumphPlaying &&
			(last_ == CoopClientSong::Victory || last_ == CoopClientSong::Death)) return false;
		known_ = true;
		last_ = song;
		return true;
	}

private:
	CoopClientSong last_ = CoopClientSong::MainMenu;
	bool known_ = false;
};

// ---- The hour -----------------------------------------------------------------------

// Stock's own four parts of the day for its random sounds (AMB_TOD_DAWN and on), with
// the times of environment.cpp: 6:47, 7:05, 20:57 and 21:15.
enum class CoopClientDayPart : std::uint8_t { Dawn, Day, Dusk, Night };

inline unsigned CoopClientMinuteOfDay(std::uint32_t worldSeconds) noexcept
{
	return static_cast<unsigned>((worldSeconds / 60u) % 1440u);
}

inline CoopClientDayPart CoopClientDayPartAt(unsigned minuteOfDay) noexcept
{
	if (minuteOfDay < 407u || minuteOfDay >= 1275u) return CoopClientDayPart::Night;
	if (minuteOfDay < 425u) return CoopClientDayPart::Dawn;
	return minuteOfDay < 1257u ? CoopClientDayPart::Day : CoopClientDayPart::Dusk;
}

// Stock's NightTime(), for the night's songs and loading pictures.
inline bool CoopClientNightTime(unsigned minuteOfDay) noexcept
{
	return minuteOfDay < 7u * 60u || minuteOfDay >= 21u * 60u;
}

// Stock's steady sound turns to the night's when the light gets to the dusk's
// (gubEnvLightValue >= LIGHT_DUSK_CUTOFF): from 21:05 to 6:55.
inline bool CoopClientDarkOutside(unsigned minuteOfDay) noexcept
{
	return minuteOfDay < 415u || minuteOfDay >= 1265u;
}

// ---- Thunder ------------------------------------------------------------------------

// Stock's thunder follows its lightning after one to five seconds. The counter that
// stands there when the client first looks is nothing new.
class CoopClientThunder
{
public:
	void forget() noexcept { known_ = false; due_ = 0; }

	// True when it thunders now. `delay` is this strike's, in milliseconds.
	bool observe(std::uint16_t lightning, std::uint64_t nowMilliseconds, std::uint32_t delay) noexcept
	{
		if (!known_)
		{
			known_ = true;
			last_ = lightning;
			due_ = 0;
			return false;
		}
		bool thunder = false;
		if (due_ && nowMilliseconds >= due_)
		{
			due_ = 0;
			thunder = true;
		}
		if (lightning != last_)
		{
			last_ = lightning;
			if (!due_) due_ = nowMilliseconds + (delay ? delay : 1);
		}
		return thunder;
	}

private:
	bool known_ = false;
	std::uint16_t last_ = 0;
	std::uint64_t due_ = 0;
};

// ---- Lightning ----------------------------------------------------------------------

// Stock's flash (ubLightningTable): ten steps of a sixtieth of a second, and how much
// brighter each of the three strikes makes them. The server sends the light without it.
// The counter that stands there when the client first looks is nothing new.
class CoopClientLightning
{
public:
	void forget() noexcept { known_ = flashing_ = false; }

	// How many of stock's shades it is brighter now. `strike` is used by a new flash only.
	std::uint8_t observe(std::uint16_t lightning, std::uint64_t nowMilliseconds, unsigned strike) noexcept
	{
		if (known_ && lightning != last_)
		{
			flashing_ = true;
			since_ = nowMilliseconds;
			strike_ = strike % 3;
		}
		known_ = true;
		last_ = lightning;
		if (!flashing_) return 0;
		const std::uint64_t step = nowMilliseconds < since_ ? Steps : (nowMilliseconds - since_) * 60 / 1000;
		if (step >= Steps)
		{
			flashing_ = false;
			return 0;
		}
		static constexpr std::uint8_t Brighter[3][Steps] = {
			{15, 0, 0, 6, 0, 0, 0, 0, 0, 0}, {15, 0, 0, 6, 0, 15, 0, 6, 0, 0}, {15, 0, 15, 0, 0, 0, 0, 0, 0, 0}};
		return Brighter[strike_][step];
	}

private:
	static constexpr std::size_t Steps = 10;
	bool known_ = false, flashing_ = false;
	std::uint16_t last_ = 0;
	std::uint64_t since_ = 0;
	unsigned strike_ = 0;
};

// ---- The way from the map to a sector ------------------------------------------------

// Stock's zoom into the map screen's laptop (BeginLoadScreen): two seconds with its
// falling speed, darker over the second half.
inline constexpr std::uint64_t CoopClientZoomMilliseconds = 2000;
// One fade, as Fade Screen.cpp's FADE_TOTAL_MS.
inline constexpr std::uint64_t CoopClientFadeMilliseconds = 220;
// So long the line may be away before the player reads about it: the server hangs up
// whenever a sector is loaded or left, and is back in a moment.
inline constexpr std::uint64_t CoopClientQuietMilliseconds = 5000;

struct CoopClientZoomFrame
{
	std::int32_t percentage = 0;
	// The part of the map's picture that fills the screen now.
	std::int32_t left = 0, top = 0, right = 0, bottom = 0;
	bool darken = false;
};

inline CoopClientZoomFrame CoopClientZoomAt(std::uint64_t elapsed, std::int32_t width, std::int32_t height) noexcept
{
	std::int32_t percentage = elapsed >= CoopClientZoomMilliseconds ? 100 :
		static_cast<std::int32_t>(elapsed * 100u / CoopClientZoomMilliseconds);
	const std::int32_t factor = (percentage - 50) * 2;
	if (percentage < 50) percentage = static_cast<std::int32_t>(percentage + percentage * factor * 0.01 + 0.5);
	else percentage = static_cast<std::int32_t>(percentage + (100 - percentage) * factor * 0.01 + 0.05);
	CoopClientZoomFrame frame;
	frame.percentage = percentage;
	frame.darken = percentage > 50;
	frame.left = 536 * percentage / 100;
	frame.right = width - percentage / 20;
	frame.top = 367 * percentage / 100;
	frame.bottom = height - 39 * percentage / 100;
	return frame;
}

// The black over the picture, 0 to 255, while it comes up or goes away.
inline std::uint8_t CoopClientFadeInAlpha(std::uint64_t elapsed) noexcept
{
	return elapsed >= CoopClientFadeMilliseconds ? 0 :
		static_cast<std::uint8_t>(255u - 255u * elapsed / CoopClientFadeMilliseconds);
}

inline std::uint8_t CoopClientFadeOutAlpha(std::uint64_t elapsed) noexcept
{
	return static_cast<std::uint8_t>(255u - CoopClientFadeInAlpha(elapsed));
}

// What the client shows while neither the map nor a sector is there: stock's title
// picture without a campaign, the map's zoom or the sector's fade on the way to a
// sector, its loading picture, and otherwise the last picture until the next one comes.
// The picture that goes away is kept as it stood (`capture`), so nothing jumps to black.
enum class CoopClientScenePart : std::uint8_t
{
	// The map or the sector draws itself.
	None,
	Title,
	Held,
	Zoom,
	FadeOut,
	Loading
};

struct CoopClientSceneNow
{
	std::uint64_t nowMilliseconds = 0;
	// There is a campaign and a connection to it.
	bool campaign = false;
	// Without one: the client is getting it back.
	bool returning = false;
	// The strategic map is to be seen now.
	bool map = false;
	// The server is in a sector, or on the way into one.
	bool entering = false;
	// Stock's option DISABLE_STRATEGIC_TRANSITION is off.
	bool zoom = true;
};

class CoopClientScene
{
public:
	void mapShown() noexcept { last_ = Picture::Map; }
	void sectorShown() noexcept
	{
		last_ = Picture::Sector;
		part_ = CoopClientScenePart::None;
	}
	// Another screen lies over it: no picture to zoom into or to keep.
	void covered() noexcept { last_ = Picture::None; }
	CoopClientScenePart part() const noexcept { return part_; }
	// Stock takes the mouse pointer away while the map zooms or a sector fades.
	bool hidesPointer() const noexcept { return part_ == CoopClientScenePart::Zoom || part_ == CoopClientScenePart::FadeOut; }
	std::uint64_t elapsed(std::uint64_t nowMilliseconds) const noexcept
	{
		return nowMilliseconds > started_ ? nowMilliseconds - started_ : 0;
	}
	// The connection is away for a moment, and what the player saw last stands.
	bool away() const noexcept { return away_ != 0; }
	// A picture between the map and the sectors is up, and speaks for itself. When the
	// connection does not come back soon, the player must be told.
	bool quiet(std::uint64_t nowMilliseconds) const noexcept
	{
		return onItsWay() && (!away() || nowMilliseconds < away_ + CoopClientQuietMilliseconds);
	}

	// Once a frame, before anything is drawn. `capture`: the picture on the screen must
	// be kept now, it goes away.
	CoopClientScenePart advance(const CoopClientSceneNow& now, bool& capture) noexcept
	{
		using Part = CoopClientScenePart;
		capture = false;
		if (now.campaign || !now.returning || (last_ == Picture::None && !onItsWay())) away_ = 0;
		else if (!away_) away_ = now.nowMilliseconds ? now.nowMilliseconds : 1;
		if (away())
		{
			if (last_ != Picture::None)
			{
				capture = part_ != Part::Held;
				part_ = Part::Held;
			}
			else if (!running(now.nowMilliseconds)) part_ = Part::Loading;
			return part_;
		}
		if (!now.campaign)
		{
			last_ = Picture::None;
			return part_ = Part::Title;
		}
		if (now.map) return part_ = Part::None;
		if (now.entering)
		{
			if (last_ != Picture::None)
			{
				capture = part_ != Part::Held;
				part_ = last_ == Picture::Sector ? Part::FadeOut : now.zoom ? Part::Zoom : Part::Loading;
				started_ = now.nowMilliseconds;
				last_ = Picture::None;
			}
			else if (!running(now.nowMilliseconds)) part_ = Part::Loading;
			return part_;
		}
		if (last_ != Picture::None)
		{
			capture = part_ != Part::Held;
			part_ = Part::Held;
		}
		else if (part_ != Part::Loading) part_ = Part::Title;
		return part_;
	}

	// Loading a sector takes the client's whole attention for a moment: not before the
	// zoom or the fade that leads there is over.
	bool holdsLoading(std::uint64_t nowMilliseconds, bool zoom) const noexcept
	{
		if (part_ == CoopClientScenePart::Held) return last_ == Picture::Sector || (last_ == Picture::Map && zoom);
		return (last_ == Picture::Map && zoom) || running(nowMilliseconds);
	}

private:
	enum class Picture : std::uint8_t { None, Map, Sector };

	bool onItsWay() const noexcept { return part_ != CoopClientScenePart::None && part_ != CoopClientScenePart::Title; }
	bool running(std::uint64_t nowMilliseconds) const noexcept
	{
		return (part_ == CoopClientScenePart::Zoom && elapsed(nowMilliseconds) < CoopClientZoomMilliseconds) ||
			(part_ == CoopClientScenePart::FadeOut && elapsed(nowMilliseconds) < CoopClientFadeMilliseconds);
	}

	Picture last_ = Picture::None;
	CoopClientScenePart part_ = CoopClientScenePart::Title;
	std::uint64_t started_ = 0, away_ = 0;
};

// ---- Buttons ------------------------------------------------------------------------

enum class CoopClientClick : std::uint8_t { None, In, Out };

// Stock's button sounds: one when a button goes down and one when it comes up, also when
// the mouse has left it. `held` names the button that is down now; 0 for none.
class CoopClientButtonSound
{
public:
	CoopClientClick observe(std::uint32_t held) noexcept
	{
		const std::uint32_t before = held_;
		held_ = held;
		if (held == before) return CoopClientClick::None;
		return held ? CoopClientClick::In : CoopClientClick::Out;
	}

private:
	std::uint32_t held_ = 0;
};

// ---- The turn -----------------------------------------------------------------------

// Stock's gong when the players' turn or interrupt begins in a fight. A fight that is
// already going on when the client comes to it makes no sound of its own.
class CoopClientTurnSound
{
public:
	void forget() noexcept { *this = {}; }

	bool observe(bool fighting, bool ours, std::uint64_t serial, bool interrupt, std::uint64_t interruptSerial) noexcept
	{
		const bool first = !known_;
		known_ = true;
		bool begins = false;
		if (!fighting)
		{
			hadTurn_ = hadInterrupt_ = false;
			return false;
		}
		if (interrupt)
		{
			begins = !hadInterrupt_ || interruptSerial != interruptSerial_;
			hadInterrupt_ = true;
			interruptSerial_ = interruptSerial;
		}
		else if (ours)
		{
			begins = !hadTurn_ || serial != serial_;
			hadTurn_ = true;
			serial_ = serial;
		}
		return begins && !first;
	}

private:
	bool known_ = false, hadTurn_ = false, hadInterrupt_ = false;
	std::uint64_t serial_ = 0, interruptSerial_ = 0;
};

// ---- The mercs' answers -------------------------------------------------------------

// The two words, as the names of stock's sound files have them. Somebody in low spirits
// says them another way.
inline constexpr std::size_t CoopClientWords = 4;

struct CoopClientWord
{
	const char* name;
	std::size_t index;
};

inline CoopClientWord CoopClientWordFor(bool attention, bool low) noexcept
{
	if (attention) return low ? CoopClientWord{"lmattn", 3} : CoopClientWord{"attn", 1};
	return low ? CoopClientWord{"lmok", 2} : CoopClientWord{"ok", 0};
}

// Stock's merc says "OK" to an order to move when the way is longer than five steps
// (Handle UI.cpp). The client has no path: the straight way there is never longer.
inline constexpr std::int32_t CoopClientSilentSteps = 5;

inline bool CoopClientAnswersMove(std::int32_t from, std::int32_t to, std::int32_t columns) noexcept
{
	if (from < 0 || to < 0 || columns <= 0) return false;
	const std::int32_t across = from % columns - to % columns, down = from / columns - to / columns;
	const std::int32_t acrossSteps = across < 0 ? -across : across, downSteps = down < 0 ? -down : down;
	return (acrossSteps > downSteps ? acrossSteps : downSteps) > CoopClientSilentSteps;
}

#endif
