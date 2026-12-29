#ifndef JA2_FULL_ENGINE_COOP_CLIENT_CURSOR_POLICY_H
#define JA2_FULL_ENGINE_COOP_CLIENT_CURSOR_POLICY_H

#include <cstdint>

// The cursor the co-op client's tactical view shows, as stock does per action:
// the walk or run cursor over the map, the target, punch, knife or throw
// cursor while aiming, the grab hand while picking a door, the first-aid
// cross while picking a patient, stock's talk cursor over an NPC the merc can
// talk to, stock's hand over the items at the merc's feet (the normal hand in
// real time and the OK hand in turn-based combat as in stock's
// UIHandleInteractiveTilesAndItemsOnTerrain; 11.16) and the OK hand over a
// pool farther away once the mouse rested on it (stock's hand mode; 11.23),
// and the plain arrow over the panels or when nothing is selected. While the
// panel is up with an item held, the cursor is that item's picture
// everywhere, as stock's item cursor (11.19). On a screen edge the view cannot
// scroll past, in the move mode, stock's exit arrow for that map edge: the exit
// arrow when the squad can leave that way, the no-exit arrow when not, the
// confirm arrow once armed (1.3).
// Pure, so it is unit-tested without the renderer.
enum class FullEngineCoopClientCursor : std::uint8_t
{
	Normal,
	Walk,
	Run,
	Target,
	Punch,
	Knife,
	Throw,
	Door,
	Aid,
	Talk,
	ExitGrid,
	Look,
	Pickup,
	PickupCombat,
	HeldItem,
	ExitNorth,
	ExitEast,
	ExitSouth,
	ExitWest,
	NoExitNorth,
	NoExitEast,
	NoExitSouth,
	NoExitWest,
	ConfirmExitNorth,
	ConfirmExitEast,
	ConfirmExitSouth,
	ConfirmExitWest,
	// The strategic map's plot (S1): stock's walking foot, and the
	// checkmark over the plotted destination (mapscreen.cpp, HandleMapUI).
	MapFoot,
	MapConfirm,
	// Stock's red cross over a soldier while aiding (HandleAidCursor).
	AidActive,
	// The talk cursor of the panel's Talk button, over nobody to talk to.
	TalkNobody,
	// Stock's wait cursor: the last order is not answered yet, so a click does nothing.
	Waiting,
	// Stock's cursor of the item in hand (cutters, a tool kit, a bomb...): over
	// something it can be used on, and over nothing. The Screen knows the item.
	HandItem,
	HandItemIdle,
	// The landing zone on the cursor over the airspace map (SetUpCursorForStrategicMap).
	MapBullseye,
	// The tile the militia menu's "Move to" goes to (stock's PLACE_REMOTE_GREY_UICURSOR).
	MilitiaTile,
	// None at all, while the merc is drawn up or down between stock's arrows
	// (UIHandleMAdjustStanceMode, NO_UICURSOR).
	Hidden,
	// A computer, a tap or a machine under the action cursor (HandleHackCursor).
	Place,
	// The jump over what lies in the way (UIHandleJumpOverOnTerrain).
	Jump,
	// The action cursor with an item that has no use of its own (INVALID_ACTION_UICURSOR).
	NoUse,
	// A bystander right beside the merc, to change places with (EXCHANGE_PLACES_UICURSOR).
	Exchange
};

// A map edge under the mouse, in screen terms (stock's gfUIShowExit*).
enum class FullEngineCoopClientEdge : std::uint8_t { None, North, East, South, West };

struct FullEngineCoopClientCursorInput
{
	bool ready = false;          // the tactical view is shown
	bool overViewport = false;   // the mouse is over the map, not the panels
	bool inventoryOpen = false;
	bool targetingAttack = false;
	bool meleeTargeting = false;
	bool emptyHand = false;      // the selected merc's hand is empty: a punch
	bool throwTargeting = false;  // stock's throw cursor (a grenade or launcher in hand)
	bool useTargeting = false;     // stock's cursor of an item used on a tile or a person
	bool handItemUseful = false;   // ... with something under the mouse to use it on
	bool noUse = false;            // ... and an item nothing can be done with
	bool overPlace = false;        // a computer, tap or machine under the action cursor, and a hand free for it
	bool overVictim = false;       // stock's hand cursor over somebody the merc may rob
	bool overJump = false;         // the merc can jump to the tile under the mouse
	bool overExchange = false;     // a bystander the click changes places with
	bool selectingDoor = false;    // stock's door menu is open: the plain arrow
	bool overUsableDoor = false;   // a door the selected merc stands at (11.2)
	bool overTalkTarget = false;   // an NPC near enough to talk to (11.4)
	bool overExitGrid = false;     // an exit tile of the loaded map (11.5)
	bool lookCursor = false;       // stock's look cursor (L) is up (11.7)
	bool militiaTile = false;      // the militia menu waits for the tile of its "Move to"
	bool talkCursor = false;       // stock's talk cursor (the panel's Talk button) is up
	bool handCursor = false;       // stock's hand cursor (the hand of its right-button menu) is up
	bool changingStance = false;   // the left button holds the selected merc between stock's arrows
	bool overItemsAtFeet = false;  // items at the selected merc's own tile (11.16)
	bool handOverItems = false;    // stock's hand over a pool farther away, once the mouse rested there (11.23)
	std::uint16_t heldItem = 0;    // the item on stock's item cursor (11.19)
	bool waiting = false;          // an order has been without an answer for a moment
	// The mouse on a screen edge the view cannot scroll past (1.3), whether the
	// squad may leave across it (stock's OKForSectorExit), and whether that
	// exit is armed for the confirming click.
	FullEngineCoopClientEdge edge = FullEngineCoopClientEdge::None;
	bool edgeAllowed = false;
	bool edgeArmed = false;
	bool turnBasedCombat = false;
	bool selectingFirstAid = false;
	// A soldier is drawn under the mouse and the medic stands on the level in
	// view (stock's red cross: any soldier).
	bool aidOverActor = false;
	bool enteringDestination = false;
	bool hasSelection = false;
	bool running = false;
	bool mapPlotting = false;    // the strategic map plots a route; the mouse is over the map
	bool overPlotEnd = false;    // ... over the destination a second click confirms
	bool mapLanding = false;     // the landing zone is on the cursor; the mouse is over the map
	bool heldOnMap = false;      // the held item is one of the map's inventories
};

inline FullEngineCoopClientCursor ChooseFullEngineCoopClientCursor(
	const FullEngineCoopClientCursorInput& input) noexcept
{
	using Cursor = FullEngineCoopClientCursor;
	if (!input.ready && input.mapLanding) return Cursor::MapBullseye;
	// An order of the map without an answer: a click there does nothing either.
	if (!input.ready && input.waiting) return Cursor::Waiting;
	// An item of stock's inventories on the map hangs on the cursor wherever it goes.
	if (!input.ready && input.heldOnMap && input.heldItem != 0) return Cursor::HeldItem;
	if (!input.ready)
		return !input.mapPlotting ? Cursor::Normal : input.overPlotEnd ? Cursor::MapConfirm : Cursor::MapFoot;
	if (input.inventoryOpen && input.heldItem != 0) return Cursor::HeldItem;
	if (input.changingStance) return Cursor::Hidden;
	if (input.waiting) return Cursor::Waiting;
	// The Talk button's cursor, also with the panel up: red over somebody to talk to.
	if (input.talkCursor && input.overViewport) return input.overTalkTarget ? Cursor::Talk : Cursor::TalkNobody;
	// Stock's exit arrows belong to the move mode and win there, also over the
	// panel at the bottom edge (Handle UI.cpp, MOVE_MODE).
	if (input.edge != FullEngineCoopClientEdge::None && !input.inventoryOpen && !input.targetingAttack &&
		!input.throwTargeting && !input.useTargeting && !input.lookCursor && !input.talkCursor && !input.selectingDoor && !input.selectingFirstAid &&
		!input.handCursor && !input.enteringDestination && input.hasSelection)
	{
		const int side = static_cast<int>(input.edge) - static_cast<int>(FullEngineCoopClientEdge::North);
		const Cursor first = !input.edgeAllowed ? Cursor::NoExitNorth
			: input.edgeArmed ? Cursor::ConfirmExitNorth : Cursor::ExitNorth;
		return static_cast<Cursor>(static_cast<int>(first) + side);
	}
	if (input.inventoryOpen || !input.overViewport) return Cursor::Normal;
	if (input.overPlace && (input.targetingAttack || input.useTargeting)) return Cursor::Place;
	if (input.targetingAttack)
		return input.meleeTargeting ? (input.emptyHand ? Cursor::Punch : Cursor::Knife) : Cursor::Target;
	if (input.throwTargeting) return Cursor::Throw;
	if (input.useTargeting && input.noUse) return Cursor::NoUse;
	if (input.useTargeting) return input.handItemUseful ? Cursor::HandItem : Cursor::HandItemIdle;
	if (input.militiaTile) return Cursor::MilitiaTile;
	if (input.lookCursor) return Cursor::Look;
	if (input.selectingDoor) return Cursor::Normal;
	if (input.selectingFirstAid) return input.aidOverActor ? Cursor::AidActive : Cursor::Aid;
	if (input.enteringDestination || !input.hasSelection) return Cursor::Normal;
	// Stock's hand mode: the OK hand over what the merc can use, else the plain one.
	if (input.handCursor)
		return input.overVictim || input.overItemsAtFeet || input.handOverItems || input.overUsableDoor
			? Cursor::PickupCombat : Cursor::Pickup;
	// Stock's move mode asks for a jump before anything else.
	if (input.overJump) return Cursor::Jump;
	// Stock looks for items before interactive tiles such as doors.
	if (input.overItemsAtFeet) return input.turnBasedCombat ? Cursor::PickupCombat : Cursor::Pickup;
	// The hand mode over a pool farther away shows stock's OK hand (UIHandleHCOnTerrain).
	if (input.handOverItems) return Cursor::PickupCombat;
	if (input.overUsableDoor) return Cursor::Door;
	if (input.overExchange) return Cursor::Exchange;
	if (input.overTalkTarget) return Cursor::Talk;
	if (input.overExitGrid) return Cursor::ExitGrid;
	return input.running ? Cursor::Run : Cursor::Walk;
}

#endif
