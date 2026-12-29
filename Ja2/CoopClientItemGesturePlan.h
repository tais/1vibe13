#ifndef COOP_CLIENT_ITEM_GESTURE_PLAN_H
#define COOP_CLIENT_ITEM_GESTURE_PLAN_H

#include <Multiplayer/CoopItemGestures.h>

#include <array>
#include <cstddef>
#include <cstdint>

// What stock would do with a click or a key about items, without the engine: the order of
// stock's questions in SMInvClickCallback, DrawItemTileCursor and Turn Based Input.cpp.
namespace CoopClientItemPlan
{
// ---- a click on a pocket of the merc panel ----

enum class PocketAct : std::uint8_t
{
	Nothing,
	TakeOne, TakeAll,  // onto the cursor
	LetGo,             // back where it came from
	Tidy,              // Ctrl with an empty cursor: the fuller ones first
	Join,              // Ctrl on the same item
	AttachEach,        // Ctrl on another one
	FitOnto,           // it goes on what lies there
	AskMerge,          // stock's question whether to make one thing of the two
	Place              // down, onto the same item, into the gun, or in exchange
};
struct PocketClick
{
	std::uint8_t slot = 0;
	std::uint16_t there = 0;   // the item in the slot, 0: none
	bool holding = false;
	bool own = true;           // the panel of the merc who holds it
	bool reach = true;         // stock does not hatch the whole panel
	bool closed = false;       // a pocket of a pack whose zipper is shut, in a fight
	std::uint8_t heldSlot = 0;
	std::uint16_t held = 0;
	bool ammunition = false;   // what is held
	bool fits = false;         // stock's tables let it be attached
	bool merges = false;       // stock's tables make something of the two
	bool ctrl = false, alt = false, shift = false;
};
// Stock asks about a merge only on what is worn or in the hands.
constexpr bool AsksAboutMerges(std::uint8_t slot) noexcept
{
	// HELMETPOS, VESTPOS, LEGPOS, HANDPOS, SECONDHANDPOS
	return slot <= 2 || slot == 5 || slot == 6;
}
constexpr PocketAct ChoosePocketAct(const PocketClick& click) noexcept
{
	if (click.closed) return PocketAct::Nothing;
	if (!click.holding)
		return !click.there ? PocketAct::Nothing : click.ctrl ? PocketAct::Tidy : click.shift ? PocketAct::TakeAll : PocketAct::TakeOne;
	if (click.own && click.slot == click.heldSlot) return PocketAct::LetGo;
	if (!click.reach) return PocketAct::Nothing;
	if (click.ctrl) return !click.there ? PocketAct::Nothing : click.there == click.held ? PocketAct::Join : PocketAct::AttachEach;
	if (!click.there) return PocketAct::Place;
	// Ammunition goes into the gun it fits by being put down on it.
	if (!click.alt && click.fits && !click.ammunition) return PocketAct::FitOnto;
	if (click.merges && AsksAboutMerges(click.slot)) return PocketAct::AskMerge;
	return PocketAct::Place;
}

// ---- the item cursor over the world ----

// What stock writes over the person under it (gfUIMouseOnValidCatcher).
enum class Offer : std::uint8_t { None = 0, Catch = 1, Give = 2, Reload = 3, Pass = 4 };
enum class AimAct : std::uint8_t { Drop, Throw, Pass, Give, Reload };
struct Aim
{
	bool person = false, self = false;
	bool ours = false;      // of the team, whoever commands them, and not a vehicle or an escorted person
	bool robot = false;
	bool talkable = false;
	std::int32_t away = 0;  // in tiles, as stock counts them
};
constexpr std::int32_t PassingDistance = 3; // PASSING_ITEM_DISTANCE_OKLIFE
constexpr AimAct ChooseAimAct(const Aim& aim) noexcept
{
	if (aim.person && !aim.self)
	{
		if (aim.robot) return AimAct::Reload;
		if (aim.talkable) return AimAct::Give;
		if (aim.ours && aim.away <= PassingDistance) return AimAct::Pass;
		return AimAct::Throw;
	}
	// Beside the merc stock lays it down on the merc's own level, whichever one is in view.
	return aim.away <= 1 ? AimAct::Drop : AimAct::Throw;
}
constexpr Offer OfferOf(AimAct act, const Aim& aim) noexcept
{
	switch (act)
	{
		case AimAct::Pass: return Offer::Pass;
		case AimAct::Give: return Offer::Give;
		case AimAct::Reload: return Offer::Reload;
		case AimAct::Throw: return aim.person && aim.ours ? Offer::Catch : Offer::None;
		case AimAct::Drop: break;
	}
	return Offer::None;
}

// ---- stock's item keys, and the buttons of its inventory menu ----

enum class KeyDoes : std::uint8_t { Nothing, Item, Pack, Sector, Menu, ReloadSquad, NextUnderMouse };
struct KeyChoice
{
	KeyDoes does = KeyDoes::Nothing;
	CoopSession::CoopItemKey key = CoopSession::CoopItemKey::DropHand;
	CoopSession::CoopPackAct pack = CoopSession::CoopPackAct::Button;
	CoopSession::CoopSectorItemsAct sector = CoopSession::CoopSectorItemsAct::Gather;
	std::uint8_t quick = 0; // of Draw: which of the player's ten quick items, 0 to 9
	bool newInventory = false; // stock has it only with its new inventory
};
constexpr KeyChoice Presses(CoopSession::CoopItemKey key, std::uint8_t quick = 0) noexcept
{
	KeyChoice choice;
	choice.does = KeyDoes::Item;
	choice.key = key;
	choice.quick = quick;
	return choice;
}
constexpr KeyChoice Presses(CoopSession::CoopPackAct act) noexcept
{
	KeyChoice choice;
	choice.does = KeyDoes::Pack;
	choice.pack = act;
	choice.newInventory = true;
	return choice;
}
constexpr KeyChoice Presses(CoopSession::CoopSectorItemsAct act) noexcept
{
	KeyChoice choice;
	choice.does = KeyDoes::Sector;
	choice.sector = act;
	return choice;
}
constexpr KeyChoice Presses(KeyDoes does) noexcept
{
	KeyChoice choice;
	choice.does = does;
	return choice;
}

// A capital letter comes with Shift, as stock's input tells them apart.
constexpr KeyChoice ChooseKey(std::uint32_t key, bool ctrl, bool alt) noexcept
{
	using Item = CoopSession::CoopItemKey;
	using Sector = CoopSession::CoopSectorItemsAct;
	switch (key)
	{
		case '`': return alt ? Presses(Item::Stow) : KeyChoice{};
		case '0': case '1': case '2': case '3': case '4':
		case '5': case '6': case '7': case '8': case '9':
			// With Ctrl as well they are stock's cheats.
			return alt && !ctrl ? Presses(Item::Draw, static_cast<std::uint8_t>(key - '0')) : KeyChoice{};
		// Alt+A is first aid for all, whatever Shift says.
		case 'A': return alt ? KeyChoice{} : Presses(ctrl ? Sector::Crates : Sector::Boxes);
		case 'B': return Presses(CoopSession::CoopPackAct::Everyone);
		case 'E': return Presses(Item::DropAll);
		case 'F': return Presses(ctrl ? Sector::SeparateSort : Sector::Separate);
		case 'H': return Presses(Item::Hands);
		case 'K': return Presses(alt ? Item::Knife : ctrl ? Item::Sidearm : Item::Sling);
		case 'M': return alt ? KeyChoice{} : Presses(ctrl ? Sector::Merge : Sector::Gather);
		case 'N': return Presses(alt ? Item::GasMasks : ctrl ? Item::DayNight : Item::Goggles);
		case 'n': return ctrl || alt ? KeyChoice{} : Presses(KeyDoes::NextUnderMouse);
		case 'q':
		{
			// HandleTBSwapGunsling, where Shift+K looks through the pockets of the old inventory too.
			KeyChoice sling = alt && !ctrl ? Presses(Item::Sling) : KeyChoice{};
			sling.newInventory = sling.does == KeyDoes::Item;
			return sling;
		}
		case 'Q': return Presses(Item::DropHand);
		case 'S': return Presses(Sector::SortAmmo);
		case 'v': return ctrl && !alt ? Presses(KeyDoes::Menu) : KeyChoice{};
		default: return {};
	}
}

// TacticalInventoryMessageBoxCallBack, counted from 0. The empty ones only close the box.
constexpr std::size_t MenuButtons = 16;
constexpr KeyChoice ChooseMenuButton(std::size_t button) noexcept
{
	using Sector = CoopSession::CoopSectorItemsAct;
	switch (button)
	{
		case 0: return Presses(CoopSession::CoopItemKey::Goggles);
		case 1: return Presses(KeyDoes::ReloadSquad);
		case 2: return Presses(Sector::Gather);
		case 4: return Presses(Sector::SortAmmo);
		case 5: return Presses(Sector::Merge);
		case 6: return Presses(Sector::Separate);
		case 7: return Presses(Sector::Organize);
		case 8: return Presses(Sector::Crates);
		case 9: return Presses(Sector::Boxes);
		case 10: return Presses(CoopSession::CoopPackAct::AllDrop);
		case 11: return Presses(CoopSession::CoopPackAct::AllTake);
		default: return {};
	}
}

// Stock's PythSpacesAway on a world of so many columns.
constexpr std::int32_t TilesAway(std::int32_t from, std::int32_t to, std::int32_t columns) noexcept
{
	if (columns <= 0) return 0;
	const std::int64_t row = from / columns - to / columns, column = from % columns - to % columns;
	const std::int64_t square = row * row + column * column;
	std::int32_t root = 0;
	while (std::int64_t{root + 1} * (root + 1) <= square) ++root;
	return root;
}
}

#endif
