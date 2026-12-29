#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_FILTERS_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_FILTERS_H

#include <array>
#include <cstddef>
#include <cstdint>

// Stock's filter buttons under the strategic map (Map Screen Interface
// Border.cpp): which layers the map shows. They are each player's own view,
// as in stock; nothing goes to the server. A session starts at stock's
// new-game defaults (InitMapScreenFlags) and keeps its filters across map
// visits and reconnects; stock keeps them in its save. Pure, so stock's rules
// are unit-tested without the renderer.
enum class FullEngineCoopClientMapFilter : std::uint8_t { Towns, Mines, Teams, Militia, Airspace, Items, Disease, Weather, Intel, Count };
inline constexpr std::size_t FullEngineCoopClientMapFilterCount =
	static_cast<std::size_t>(FullEngineCoopClientMapFilter::Count);

class FullEngineCoopClientMapFilters
{
public:
	using Filter = FullEngineCoopClientMapFilter;
	// gusMapDisplayColourMode.
	enum class Colour : std::uint8_t { Normal, Airspace, AirspaceSams, Disease, Weather, Intel };

	FullEngineCoopClientMapFilters() noexcept { reset(); }

	// A new session starts at stock's defaults; the same session keeps them.
	void synchronize(std::uint64_t sessionEpoch) noexcept
	{
		if (haveEpoch_ && sessionEpoch == epoch_) return;
		haveEpoch_ = true;
		epoch_ = sessionEpoch;
		reset();
	}

	// InitMapScreenFlags: Towns and Teams on, Mines, Militia and Items off,
	// the map in its normal colours.
	void reset() noexcept
	{
		on_ = {};
		set(Filter::Towns, true);
		set(Filter::Teams, true);
		colour_ = Colour::Normal;
	}

	// A press on a filter's button or key, as stock's toggles do it
	// (ToggleShowTownsMode, ToggleShowMinesMode, ToggleShowTeamsMode,
	// ToggleShowMilitiaMode, ToggleAirspaceMode, ToggleItemsFilter). Turning a
	// filter on turns the ones it excludes off; turning one off turns nothing
	// on. True when stock ends a route being plotted with it
	// (AbortMovementPlottingMode): each press that turns airspace on, Items
	// on, and Militia on (stock's CheckIfPlottingForCharacterWhileAirCraft
	// aborts a merc's route, plotting or confirming, in the same frame while
	// Militia is on).
	bool press(Filter filter) noexcept
	{
		switch (filter)
		{
			case Filter::Towns:
				if (flip(Filter::Towns)) { set(Filter::Mines, false); set(Filter::Items, false); }
				return false;
			case Filter::Mines:
				if (flip(Filter::Mines)) { set(Filter::Towns, false); set(Filter::Items, false); }
				return false;
			case Filter::Teams:
				if (on(Filter::Teams)) set(Filter::Teams, false);
				else turnOnTeams();
				return false;
			case Filter::Militia:
				if (flip(Filter::Militia)) { set(Filter::Teams, false); set(Filter::Items, false); return true; }
				return false;
			case Filter::Airspace:
				// From the coloured SAM sites back to normal; stock ends only a
				// helicopter's plot there, which co-op does not have.
				if (colour_ == Colour::AirspaceSams)
				{
					colour_ = Colour::Normal;
					return false;
				}
				// TurnOnAirSpaceMode: normal to airspace, airspace to the coloured
				// SAM sites; Towns, Mines and Items go off, Teams and Militia stay.
				colour_ = colour_ == Colour::Airspace ? Colour::AirspaceSams : Colour::Airspace;
				set(Filter::Towns, false);
				set(Filter::Mines, false);
				set(Filter::Items, false);
				return true;
			case Filter::Items:
				if (on(Filter::Items))
				{
					set(Filter::Items, false);
					return false;
				}
				// TurnOnItemFilterMode: every other filter but airspace goes off.
				set(Filter::Items, true);
				set(Filter::Towns, false);
				set(Filter::Mines, false);
				set(Filter::Teams, false);
				set(Filter::Militia, false);
				return true;
			case Filter::Disease:
			case Filter::Weather:
			case Filter::Intel:
				// TurnOnDiseaseFilterMode, TurnOnWeatherFilterMode, TurnOnIntelFilterMode:
				// the map in that colour with every other filter off. The others may go on
				// again over it, but Airspace takes its place.
				if (on(filter))
				{
					colour_ = Colour::Normal;
					return false;
				}
				colour_ = colourOf(filter);
				for (const Filter other : {Filter::Towns, Filter::Mines, Filter::Teams, Filter::Militia, Filter::Items})
					set(other, false);
				return true;
			case Filter::Count:
				break;
		}
		return false;
	}

	// A merc's route plot started from a click on the map (stock's
	// TurnOnShowTeamsMode in its map click): Teams on.
	void plotStartedOnMap() noexcept { turnOnTeams(); }
	// A route plot started from the team list's destination column
	// (MakeMapModesSuitableForDestPlotting, for a squad on foot): Teams on and
	// the map out of airspace.
	void plotStartedFromList() noexcept
	{
		turnOnTeams();
		if (on(Filter::Airspace)) colour_ = Colour::Normal;
	}
	// Stock's pre-battle panel turns Teams on when it opens (InitPreBattleInterface).
	void battleShown() noexcept { turnOnTeams(); }
	// Whether a click on the map may start a merc's route: stock's map click
	// opens the sector's items with Items on, gives militia orders with
	// Militia on and plots the helicopter in airspace; only otherwise does it
	// start a merc's route.
	bool mapClickMayPlot() const noexcept
	{
		return !on(Filter::Airspace) && !on(Filter::Militia) && !on(Filter::Items);
	}

	bool on(Filter filter) const noexcept
	{
		if (filter == Filter::Airspace) return colour_ == Colour::Airspace || colour_ == Colour::AirspaceSams;
		if (coloursTheMap(filter)) return colour_ == colourOf(filter);
		const std::size_t index = static_cast<std::size_t>(filter);
		return index < on_.size() && on_[index];
	}
	Colour colour() const noexcept { return colour_; }
	// The three that colour the whole map with something else than the airspace.
	static constexpr bool coloursTheMap(Filter filter) noexcept
	{
		return filter == Filter::Disease || filter == Filter::Weather || filter == Filter::Intel;
	}
	static constexpr bool coloursTheMap(Colour colour) noexcept
	{
		return colour == Colour::Disease || colour == Colour::Weather || colour == Colour::Intel;
	}

	// Stock's map keys for the filters (GetMapKeyboardInput; lower case only,
	// cheats off): t, m, i, d, r and q with any modifier, z without Ctrl, w and a
	// without Alt or Ctrl. Over the pre-battle panel a and r are its own buttons.
	static bool key(std::uint32_t key, bool alt, bool ctrl, bool battlePanel, Filter& filter) noexcept
	{
		switch (key)
		{
			case 't': filter = Filter::Teams; return true;
			case 'm': filter = Filter::Mines; return true;
			case 'i': filter = Filter::Items; return true;
			case 'z': filter = Filter::Militia; return !ctrl;
			case 'w': filter = Filter::Towns; return !alt && !ctrl;
			case 'a': filter = Filter::Airspace; return !alt && !ctrl && !battlePanel;
			case 'd': filter = Filter::Disease; return true;
			case 'r': filter = Filter::Weather; return !battlePanel;
			case 'q': filter = Filter::Intel; return true;
			default: return false;
		}
	}

	// The button's picture in map_border_buttons.sti
	// (CreateButtonsForMapBorder's LoadButtonImage calls: off, on).
	static std::uint16_t frame(Filter filter, bool on) noexcept
	{
		switch (filter)
		{
			case Filter::Towns: return on ? 14 : 5;
			case Filter::Mines: return on ? 13 : 4;
			case Filter::Teams: return on ? 12 : 3;
			case Filter::Militia: return on ? 17 : 8;
			case Filter::Airspace: return on ? 11 : 2;
			case Filter::Items: return on ? 10 : 1;
			case Filter::Disease: return on ? 32 : 31;
			case Filter::Weather: return on ? 38 : 37;
			case Filter::Intel: return on ? 40 : 39;
			case Filter::Count: break;
		}
		return 0;
	}

private:
	// TurnOnShowTeamsMode: Teams on, Militia and Items off.
	void turnOnTeams() noexcept
	{
		if (on(Filter::Teams)) return;
		set(Filter::Teams, true);
		set(Filter::Militia, false);
		set(Filter::Items, false);
	}
	void set(Filter filter, bool value) noexcept
	{
		const std::size_t index = static_cast<std::size_t>(filter);
		if (filter != Filter::Airspace && !coloursTheMap(filter) && index < on_.size()) on_[index] = value;
	}
	static constexpr Colour colourOf(Filter filter) noexcept
	{
		return filter == Filter::Disease ? Colour::Disease : filter == Filter::Weather ? Colour::Weather : Colour::Intel;
	}
	// Turns a plain filter over; true when it is now on.
	bool flip(Filter filter) noexcept
	{
		set(filter, !on(filter));
		return on(filter);
	}

	std::array<bool, FullEngineCoopClientMapFilterCount> on_{};
	Colour colour_ = Colour::Normal;
	std::uint64_t epoch_ = 0;
	bool haveEpoch_ = false;
};

#endif
