#ifndef MULTIPLAYER_COOP_LANDING_SHOW_H
#define MULTIPLAYER_COOP_LANDING_SHOW_H

#include <algorithm>
#include <cstddef>
#include <cstdint>

// When the helicopter comes, hovers and goes, and when who slides down its ropes:
// the script tables of Tactical/Merc Entering.cpp as a function of time. The server
// put the mercs on the ground at once; this is only what the players see.
namespace CoopSession
{
struct CoopLandingMoment
{
	bool over = false;
	// The helicopter's shadow, in world units from the landing spot, and its height.
	bool helicopter = false;
	std::int32_t x = 0, y = 0;
	double height = 0;
	// Of its noise: 0 to 127.
	std::uint32_t volume = 0;
	std::uint64_t flying = 0;
};

class CoopLandingShow
{
public:
	static constexpr std::uint64_t Tick = 100;       // ME_SCRIPT_DELAY
	static constexpr std::uint64_t Script = 30;      // MAX_HELI_SCRIPT
	static constexpr std::size_t Seats = 6;          // NUM_PER_HELI_RUN
	static constexpr std::size_t Ropes = 3;
	static constexpr std::uint32_t Loud = 127, Louder = 5;

	CoopLandingShow() = default;
	// direction: where the helicopter comes from, as gHeliEnterDirection; drop: how
	// long somebody is on the rope.
	CoopLandingShow(std::size_t mercs, std::uint8_t direction, std::uint64_t drop) noexcept
		: mercs_(mercs), direction_(direction), dropTicks_((std::max<std::uint64_t>)((drop + Tick - 1) / Tick, 1) + 1) {}

	// Milliseconds after the start at which this merc takes the rope.
	std::uint64_t drops(std::size_t merc) const noexcept
	{
		std::uint64_t ticks = 0;
		for (std::size_t round = 0; round < merc / Seats; ++round) ticks += roundTicks(round);
		return (ticks + 3 * Script + merc % Seats / Ropes * dropTicks_) * Tick;
	}

	std::uint64_t length() const noexcept
	{
		std::uint64_t ticks = 0;
		for (std::size_t round = 0; round < rounds(); ++round) ticks += roundTicks(round);
		return (ticks + Script + Loud / Louder + 1) * Tick;
	}

	CoopLandingMoment at(std::uint64_t milliseconds) const noexcept
	{
		CoopLandingMoment moment;
		if (!mercs_ || milliseconds >= length()) { moment.over = true; return moment; }
		std::uint64_t tick = milliseconds / Tick;
		moment.volume = static_cast<std::uint32_t>((std::min<std::uint64_t>)(tick * Louder, Loud));
		std::size_t round = 0;
		while (round < rounds() && tick >= roundTicks(round)) tick -= roundTicks(round++);
		if (round == rounds())
		{
			// HELI_EXIT: it is gone, and its noise goes after it.
			const std::uint64_t quieter = tick < Script ? 0 : (tick - Script) * Louder;
			moment.volume = quieter < Loud ? static_cast<std::uint32_t>(Loud - quieter) : 0;
			return moment;
		}
		if (tick < Script) return moment; // HELI_APPROACH: only heard
		tick -= Script;
		moment.helicopter = true;
		moment.flying = tick * Tick;
		// HELI_MOVETO: one tick to appear, one to go over to the next script.
		std::int32_t slow = static_cast<std::int32_t>((std::min<std::uint64_t>)(tick, Script - 2)), fast = 0;
		const std::uint64_t hover = groups(round) * dropTicks_ + 2;
		if (tick >= Script)
		{
			tick -= Script;
			if (tick < Script) moment.height = -static_cast<double>((std::min<std::uint64_t>)(tick, Script - 1));
			else if ((tick -= Script) < hover)
			{
				// Five small steps up, five down.
				const std::uint64_t beat = tick % 10;
				moment.height = -static_cast<double>(Script) + 0.25 * static_cast<double>(beat < 5 ? beat : 10 - beat);
			}
			else if ((tick -= hover) < Script)
				moment.height = -static_cast<double>(Script) + static_cast<double>((std::min<std::uint64_t>)(tick, Script - 1));
			else fast = static_cast<std::int32_t>((std::min<std::uint64_t>)(tick - Script, Script - 1));
		}
		const std::int32_t ahead = 4 * slow + 6 * fast, aside = slow + fast;
		switch (direction_)
		{
			case 4: moment.x = -20; moment.y = 100 - ahead; break;                    // SOUTH
			case 2: moment.x = 100 - ahead; moment.y = 20 - aside; break;             // EAST
			case 6: moment.x = -100 + ahead; moment.y = -20 + aside; break;           // WEST
			default: moment.x = -20; moment.y = -100 + ahead; break;                  // NORTH
		}
		return moment;
	}

private:
	std::size_t rounds() const noexcept { return (mercs_ + Seats - 1) / Seats; }
	std::uint64_t groups(std::size_t round) const noexcept
	{
		const std::size_t aboard = (std::min)(mercs_ - round * Seats, Seats);
		return (aboard + Ropes - 1) / Ropes;
	}
	std::uint64_t roundTicks(std::size_t round) const noexcept { return 5 * Script + groups(round) * dropTicks_ + 2; }

	std::size_t mercs_ = 0;
	std::uint8_t direction_ = 0;
	std::uint64_t dropTicks_ = 1;
};
}

#endif
