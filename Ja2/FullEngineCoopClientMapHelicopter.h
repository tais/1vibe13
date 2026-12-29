#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_HELICOPTER_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_HELICOPTER_H

#include <Multiplayer/CoopVehicles.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

// Stock's plotting for Skyrider on the airspace map, as a pure model (mapscreen.cpp
// RequestGiveSkyriderNewDestination, CheckIfClickOnLastSectorInPath,
// CancelOrShortenPlottedPath; Map Screen Interface Map.cpp PlotPathForHelicopter,
// ClearPathAfterThisSectorForHelicopter, DisplayDistancesForHelicopter):
// - a left click on the helicopter's picture starts a plot, or he says why not; the first
//   time stock only reminds a player who left the mercs below him;
// - every left click adds a leg from the last sector to the one clicked, unless he could
//   not reach a place to refuel from there;
// - a left click on the last sector confirms the whole way;
// - a right click on a sector of the way shortens it to there, on his own sector takes it
//   back altogether, anywhere else gives the plot up;
// - the way he already flies stays, and new legs go on from its end.
// The server checks the way again and lets him fly exactly that.
class FullEngineCoopClientMapHelicopter
{
public:
	using Sector = CoopSession::CoopVehicleSector;
	using Way = std::vector<Sector>;
	using Helicopter = CoopSession::CoopHelicopter;
	// Stock's search: the sectors from the one after `from` up to `to`; false when there is no way.
	using Search = std::function<bool(Sector from, Sector to, Way& way)>;

	enum class Say : std::uint8_t
	{
		Nothing, EmptyHelp, Hi, WhyNot, ClickAgain, EnemyAirspace, TooFar, Unchanged, Canceled, Shortened
	};
	struct Answer
	{
		bool taken = false;   // the click was about the helicopter
		Say say = Say::Nothing;
		Way order;            // not empty: send it
	};

	// The sector his picture is over, which is not always the one he counts as being in.
	static Sector Over(const Helicopter& heli) noexcept
	{
		return heli.overNext && heli.next.valid() ? heli.next : Sector{heli.x, heli.y};
	}
	static Sector Here(const Helicopter& heli) noexcept { return {heli.x, heli.y}; }

	bool plotting() const noexcept { return !way_.empty(); }
	// The way as far as it is plotted, his own sector first.
	const Way& way() const noexcept { return way_; }
	bool confirming() const noexcept { return added_ && way_.size() > 1; }
	Sector end() const noexcept { return way_.empty() ? Sector{} : way_.back(); }
	void cancel() noexcept
	{
		way_.clear();
		added_ = false;
	}

	Answer start(const Helicopter* heli, std::size_t aboard)
	{
		cancel();
		Answer answer;
		if (!heli || !heli->owned) return answer;
		answer.taken = true;
		if (heli->grounded != CoopSession::CoopHelicopterGrounded::No)
		{
			answer.say = Say::WhyNot;
			return answer;
		}
		if (!helped_ && !aboard && heli->mercsBelow)
		{
			helped_ = true;
			answer.say = Say::EmptyHelp;
			return answer;
		}
		way_ = heli->way.empty() ? Way{Here(*heli)} : heli->way;
		answer.say = Say::Hi;
		return answer;
	}

	// He may fly on, land or be sent elsewhere by the other player while this one plots.
	// True when that ended the plot.
	bool follow(const Helicopter* heli)
	{
		if (!plotting()) return false;
		if (heli && heli->owned && heli->grounded == CoopSession::CoopHelicopterGrounded::No)
		{
			const auto at = std::find(way_.begin(), way_.end(), Here(*heli));
			if (at != way_.end())
			{
				way_.erase(way_.begin(), at);
				return false;
			}
		}
		cancel();
		return true;
	}

	Answer leftClick(const Helicopter& heli, Sector sector, const Search& search)
	{
		Answer answer;
		if (!plotting() || !sector.valid()) return answer;
		answer.taken = true;
		if (sector == way_.back())
		{
			// Without a way there is nothing to confirm.
			if (way_.size() > 1) answer.order = way_;
			else answer.say = Say::Unchanged;
			cancel();
			return answer;
		}
		Way leg;
		if (!search || !search(way_.back(), sector, leg) || leg.empty() ||
			way_.size() + leg.size() > CoopSession::MaximumCoopHelicopterWay) return answer;
		if (refuelDistance(heli, sector, search) > left(heli, way_.size() - 1 + leg.size()))
		{
			answer.say = Say::TooFar;
			return answer;
		}
		way_.insert(way_.end(), leg.begin(), leg.end());
		added_ = true;
		// GetNumUnSafeSectorsInPath counts the way he has and the one just clicked.
		answer.say = unsafe(heli, way_) ? Say::EnemyAirspace : Say::ClickAgain;
		return answer;
	}

	Answer rightClick(const Helicopter& heli, Sector sector)
	{
		Answer answer;
		if (!plotting()) return answer;
		answer.taken = true;
		if (sector == way_.front() && way_.size() > 1)
		{
			// Stock takes the way back at once, also the one he is already flying.
			answer.say = Say::Canceled;
			if (!heli.way.empty()) answer.order = {Here(heli)};
			cancel();
			return answer;
		}
		// The last time he passes there, as stock looks from the end.
		const auto at = std::find(way_.rbegin(), way_.rend(), sector);
		if (at == way_.rend() || at == way_.rbegin())
		{
			answer.say = Say::Unchanged;
			cancel();
			return answer;
		}
		way_.erase(at.base(), way_.end());
		added_ = true;
		answer.say = Say::Shortened;
		return answer;
	}

	// The figures of stock's box, with the leg to the sector under the mouse.
	struct Figures
	{
		std::size_t sectors = 0, safe = 0, unsafe = 0;
		std::uint32_t cost = 0, minutes = 0;
		std::int32_t fuel = 0, refuel = 0;   // sectors left at the end, and to the nearest place to refuel
		Way way;                             // what the arrows show
	};
	Figures figures(const Helicopter& heli, Sector mouse, const Search& search) const
	{
		Figures out;
		out.way = way_;
		Way leg;
		if (mouse.valid() && plotting() && mouse != way_.back() && search && search(way_.back(), mouse, leg))
			out.way.insert(out.way.end(), leg.begin(), leg.end());
		if (out.way.empty()) return out;
		out.sectors = out.way.size() - 1;
		for (std::size_t step = 1; step < out.way.size(); ++step) ++(heli.unsafe(out.way[step]) ? out.unsafe : out.safe);
		out.cost = heli.price(out.way);
		out.minutes = static_cast<std::uint32_t>(out.sectors) * heli.sectorMinutes;
		out.fuel = left(heli, out.sectors);
		out.refuel = refuelDistance(heli, mouse.valid() ? mouse : out.way.back(), search);
		return out;
	}

	// LocationOfNearestRefuelPoint: the nearest one he may use, or any when there is none.
	static std::int32_t refuelDistance(const Helicopter& heli, Sector from, const Search& search)
	{
		constexpr std::int32_t Nowhere = 9999;
		for (const bool available : {true, false})
		{
			std::int32_t best = Nowhere;
			for (const auto& site : heli.refuel)
			{
				if (site.available != available) continue;
				Way leg;
				const std::int32_t steps = site.sector == from ? 0 :
					search && search(from, site.sector, leg) ? static_cast<std::int32_t>(leg.size()) : Nowhere;
				best = (std::min)(best, steps);
			}
			if (best != Nowhere) return best;
		}
		return Nowhere;
	}

private:
	static std::int32_t left(const Helicopter& heli, std::size_t sectors) noexcept
	{
		return static_cast<std::int32_t>(heli.range) - heli.flown - static_cast<std::int32_t>(sectors);
	}
	static bool unsafe(const Helicopter& heli, const Way& way) noexcept
	{
		return way.size() > 1 && std::any_of(way.begin() + 1, way.end(), [&heli](Sector sector) { return heli.unsafe(sector); });
	}

	Way way_;
	bool added_ = false;    // the player changed it: stock asks for the confirming click
	bool helped_ = false;   // gfSkyriderEmptyHelpGiven
};

#endif
