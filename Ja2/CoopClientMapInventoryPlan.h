#ifndef COOP_CLIENT_MAP_INVENTORY_PLAN_H
#define COOP_CLIENT_MAP_INVENTORY_PLAN_H

#include <Multiplayer/CoopMapInventory.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

// What the mouse does in stock's two inventories on the strategic map, without the game:
// the sector's (Map Screen Interface Map Inventory.cpp, MapInvenPoolSlots) and the merc's
// (mapscreen.cpp, MAPInvClickCallback, TrashCanBtnCallback). The host asks here, then
// draws, says or sends (CoopClientMapInventory.cpp).

// What hangs on the player's cursor. It is still where it was, on the server; only this
// player does not see it there any more.
struct CoopClientMapHand
{
	CoopSession::CoopItemPlace place;
	std::uint16_t item = 0;
	std::uint8_t count = 0; // of what lies there, never 0 while something is held
	bool any() const noexcept { return item != 0; }
};

// Where this player sees the sector's items: which pile is in which place, from the first
// page to the last. Stock sorts them when it opens the inventory and when the filter
// changes; then everything keeps its place, and the player moves things about at will.
class CoopClientPoolPlaces
{
public:
	static constexpr std::size_t Nowhere = static_cast<std::size_t>(-1);

	// Anew: `piles` in stock's order.
	void open(std::vector<std::uint32_t> piles)
	{
		places_ = std::move(piles);
		wished_ = Nowhere;
	}
	void clear() noexcept
	{
		places_.clear();
		wished_ = Nowhere;
	}
	// The next pile that is new comes to lie here, wherever else there is room.
	void wish(std::size_t place) noexcept { wished_ = place; }
	std::size_t wished() const noexcept { return wished_; }

	std::size_t size() const noexcept { return places_.size(); }
	std::uint32_t at(std::size_t place) const noexcept { return place < places_.size() ? places_[place] : 0; }
	std::size_t placeOf(std::uint32_t handle) const noexcept
	{
		const auto found = handle ? std::find(places_.begin(), places_.end(), handle) : places_.end();
		return found == places_.end() ? Nowhere : static_cast<std::size_t>(found - places_.begin());
	}
	// The server told what lies there now: what is gone leaves a hole, what is new takes
	// the wished place or the first hole. True when anything is in another place.
	bool follow(const std::vector<std::uint32_t>& piles)
	{
		std::vector<std::uint32_t> known(piles);
		std::sort(known.begin(), known.end());
		bool changed = false;
		for (std::uint32_t& place : places_)
			if (place && !std::binary_search(known.begin(), known.end(), place))
			{
				place = 0;
				changed = true;
			}
		std::vector<std::uint32_t> here(places_);
		std::sort(here.begin(), here.end());
		for (const std::uint32_t pile : piles)
		{
			if (!pile || std::binary_search(here.begin(), here.end(), pile)) continue;
			changed = true;
			if (wished_ != Nowhere)
			{
				// What lies there goes out of the way: it is the one stock put on the cursor.
				const std::uint32_t before = at(wished_);
				put(wished_, pile);
				wished_ = Nowhere;
				if (before) put(hole(), before);
			}
			else put(hole(), pile);
		}
		trim();
		return changed;
	}
	// The player puts a pile of the sector elsewhere in it; whatever lies there changes
	// places with it. Nobody else sees that.
	void move(std::uint32_t handle, std::size_t place)
	{
		const std::size_t from = placeOf(handle);
		if (from == Nowhere || from == place) return;
		const std::uint32_t there = at(place);
		put(place, handle);
		places_[from] = there;
		trim();
	}

private:
	void put(std::size_t place, std::uint32_t handle)
	{
		if (place >= places_.size()) places_.resize(place + 1, 0);
		places_[place] = handle;
	}
	std::size_t hole() const noexcept
	{
		return static_cast<std::size_t>(std::find(places_.begin(), places_.end(), 0u) - places_.begin());
	}
	void trim()
	{
		while (!places_.empty() && !places_.back()) places_.pop_back();
	}

	std::vector<std::uint32_t> places_;
	std::size_t wished_ = Nowhere;
};

struct CoopClientMapKeys
{
	bool shift = false, ctrl = false, alt = false, tab = false, del = false, y = false;
};

enum class CoopClientMapAct : std::uint8_t
{
	None,
	Tell,         // `words` in stock's box
	EndZoom, Zoom,
	Close,        // the sector's inventory
	Lift,         // `count` of it onto the cursor
	PutBack,      // the cursor's item is where it was again
	Shift,        // ... lies elsewhere in this player's view: nothing changes in the sector
	Exchange,     // ... and what lies there hangs on the cursor
	Place,        // the ordinary click with an item: put it there, onto its kind, or swap
	Merge,        // with Ctrl: fill up what is there, or fix it on it
	Across,       // with Ctrl and nothing on the cursor: to the merc, or into the sector
	Discard, Sell, Convert,
	MarkMilitia, MarkMovers,
	Unload,
	Box,          // stock's description box
	Menu,         // stock's menu over an empty pocket: what of the sector goes in there
	Fit           // the box of what the cursor's item can be fixed on, or stock's question
};

enum class CoopClientMapWords : std::uint8_t
{
	None,
	NotReachable, NotThatMerc, NotThereToTake, NotThereToDrop, BattleTake, BattleDrop,
	BattleBox, BattleAttach, BattleMerge,
	RobotWeaponStays, RobotAttachments
};

struct CoopClientMapDeed
{
	CoopClientMapAct act = CoopClientMapAct::None;
	CoopClientMapWords words = CoopClientMapWords::None;
	CoopSession::CoopItemScope scope = CoopSession::CoopItemScope::Some;
	std::uint8_t count = 0; // Lift, Across: 0 for all of them
};

namespace CoopClientMapPlanDetail
{
constexpr CoopClientMapDeed Do(CoopClientMapAct act, std::uint8_t count = 0) noexcept
{
	CoopClientMapDeed deed;
	deed.act = act;
	deed.count = count;
	return deed;
}
constexpr CoopClientMapDeed Say(CoopClientMapWords words) noexcept
{
	CoopClientMapDeed deed;
	deed.act = CoopClientMapAct::Tell;
	deed.words = words;
	return deed;
}
// Stock's three sizes of one deed: Y all of its kind, Shift the pile, else one.
constexpr CoopClientMapDeed Scoped(CoopClientMapAct act, const CoopClientMapKeys& keys) noexcept
{
	CoopClientMapDeed deed;
	deed.act = act;
	deed.scope = keys.y ? CoopSession::CoopItemScope::Kind : keys.shift ? CoopSession::CoopItemScope::Stack : CoopSession::CoopItemScope::Some;
	return deed;
}
}

// A click on a place of the sector's inventory, let go where it was pressed.
struct CoopClientPoolClick
{
	bool right = false;
	CoopClientMapKeys keys;
	bool zooms = false;        // the zoom button waits for a page
	std::size_t there = 0;     // how many lie there, without those on the cursor
	bool reachable = false;
	bool gunLoaded = false;    // a gun with rounds in it, which can be taken out
	std::size_t held = 0;      // how many hang on the cursor
	bool ownPlace = false;     // they come from this very place
	bool wholePile = false;    // they are all there is of a pile of this sector
	bool sameItem = false;
	bool fits = false;         // the cursor's item can go on or into what lies there
	bool merc = false;         // somebody is selected
	bool here = false;         // ... and is in this sector, not on the road
	bool battle = false;
	bool itemBox = false, resources = false, militia = false, sells = false;
	bool movers = false;       // the display of what the movers leave alone is on
};

constexpr CoopClientMapDeed PlanCoopClientPoolClick(const CoopClientPoolClick& click) noexcept
{
	using Act = CoopClientMapAct;
	using Words = CoopClientMapWords;
	using namespace CoopClientMapPlanDetail;
	const CoopClientMapKeys& keys = click.keys;
	const bool holds = click.held != 0, item = click.there != 0;
	if (click.right)
	{
		if (click.zooms) return Do(Act::EndZoom);
		if (!click.itemBox) return Do(holds ? Act::None : Act::Close);
		if (!click.merc || !click.here || !item || !click.reachable || (holds && !click.sameItem && !click.fits)) return {};
		if (keys.alt && click.resources) return Scoped(Act::Convert, keys);
		if (click.battle) return Say(Words::BattleBox);
		return Do(!holds && keys.shift && click.gunLoaded ? Act::Unload : Act::Box);
	}
	if (click.zooms) return Do(Act::Zoom);
	if (!holds && !item) return {};
	// Stock asks for nobody and for no way to what is thrown away.
	if (!holds && keys.del) return Scoped(Act::Discard, keys);
	if (item && !click.reachable) return Say(Words::NotReachable);
	if (!click.merc) return Say(Words::NotThatMerc);
	const bool movers = !holds && keys.tab && keys.ctrl && click.movers, militia = !holds && keys.tab && !movers && click.militia;
	if (!click.here && !movers && !militia) return Say(holds ? Words::NotThereToDrop : Words::NotThereToTake);
	if (click.battle) return Say(holds ? Words::BattleDrop : Words::BattleTake);
	if (movers) return Do(Act::MarkMovers);
	if (militia) return Do(Act::MarkMilitia);
	if (!holds)
	{
		if (keys.ctrl) return Do(Act::Across, keys.shift ? std::uint8_t{0} : std::uint8_t{1});
		if (keys.alt && click.sells) return Scoped(Act::Sell, keys);
		return Do(Act::Lift, keys.shift ? std::uint8_t{0} : std::uint8_t{1});
	}
	if (click.ownPlace) return Do(Act::PutBack);
	if (item && keys.ctrl) return Do(Act::Merge);
	if (click.wholePile && !item) return Do(Act::Shift);
	if (click.wholePile && !click.sameItem) return Do(Act::Exchange);
	return Do(Act::Place);
}

// A click on a slot of the merc's inventory.
struct CoopClientSlotClick
{
	bool right = false;
	CoopClientMapKeys keys;
	std::size_t there = 0;
	bool gunLoaded = false;
	std::size_t held = 0;
	bool ownPlace = false;
	bool mine = false;         // a merc this player may order about
	bool robotWeapon = false;  // the robot's own gun, which is not taken off
	bool attaches = false;     // the cursor's item is an attachment for what is there
	bool merges = false;       // ... or stock asks whether the two shall become one
	bool battle = false;
	bool menu = false;         // the merc could take something out of the open sector
};

constexpr CoopClientMapDeed PlanCoopClientSlotClick(const CoopClientSlotClick& click) noexcept
{
	using Act = CoopClientMapAct;
	using Words = CoopClientMapWords;
	using namespace CoopClientMapPlanDetail;
	const CoopClientMapKeys& keys = click.keys;
	const bool holds = click.held != 0, item = click.there != 0;
	if (click.right)
	{
		if (!item) return {};
		if (click.robotWeapon) return Say(Words::RobotAttachments);
		if (!click.mine) return Say(Words::NotThatMerc);
		return Do(!holds && keys.shift && click.gunLoaded ? Act::Unload : Act::Box);
	}
	if (!holds)
	{
		if (!item && !click.menu) return {};
		if (!click.mine) return Say(Words::NotThatMerc);
		if (!item) return Do(Act::Menu);
		if (click.robotWeapon) return Say(Words::RobotWeaponStays);
		if (keys.ctrl) return click.battle ? Say(Words::BattleDrop) : Do(Act::Across, keys.shift ? std::uint8_t{0} : std::uint8_t{1});
		return Do(Act::Lift, keys.shift ? std::uint8_t{0} : std::uint8_t{1});
	}
	if (click.ownPlace) return Do(Act::PutBack);
	if (keys.ctrl) return Do(item ? Act::Merge : Act::None);
	if (item && !keys.alt && click.mine && (click.attaches || click.merges))
	{
		if (click.robotWeapon) return Say(Words::RobotAttachments);
		if (click.battle) return Say(click.attaches ? Words::BattleAttach : Words::BattleMerge);
		return Do(Act::Fit);
	}
	return Do(Act::Place);
}

// Whether the merc on row `to` may be selected while something hangs on the cursor
// (MapscreenCanPassItemToCharNum).
struct CoopClientMapWhereabouts
{
	CoopSession::CoopPoolSector sector;
	bool between = false;
	std::int32_t assignment = 0;
	std::int32_t vehicle = 0;
	bool accessible = false;
	bool inVehicle = false;
};
constexpr bool CoopClientMapMayPass(const CoopClientMapWhereabouts& from, const CoopClientMapWhereabouts& to) noexcept
{
	if (!to.accessible || from.sector.x != to.sector.x || from.sector.y != to.sector.y || from.sector.z != to.sector.z ||
		from.between != to.between) return false;
	if (!to.between) return true;
	return from.assignment == to.assignment && (!to.inVehicle || from.vehicle == to.vehicle);
}

// How long what lies in a sector has cooled (and gone bad) since somebody was there, in
// seconds: that time is in minutes, 0 for never, and then nothing changed.
constexpr std::uint32_t CoopClientPoolCooledSeconds(std::uint32_t worldSeconds, std::uint32_t lookedAfterMinutes) noexcept
{
	const std::uint32_t now = worldSeconds / 60;
	return lookedAfterMinutes && now > lookedAfterMinutes ? (now - lookedAfterMinutes) * 60 : 0;
}

// Stock's tooltips wait before they show, and a new thing under the mouse starts anew.
class CoopClientTipClock
{
public:
	// True once the mouse has been over the same thing for `delay`.
	bool over(std::int32_t thing, std::uint64_t now, std::uint64_t delay) noexcept
	{
		if (thing != thing_)
		{
			thing_ = thing;
			since_ = now;
		}
		return thing_ >= 0 && now - since_ >= delay;
	}

private:
	std::int32_t thing_ = -1;
	std::uint64_t since_ = 0;
};

#endif
