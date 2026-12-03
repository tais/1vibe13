#ifndef JA2_FULL_ENGINE_COOP_CLIENT_CURSOR_POLICY_H
#define JA2_FULL_ENGINE_COOP_CLIENT_CURSOR_POLICY_H

#include <cstdint>

// The cursor the co-op client's tactical view shows, as stock does per action:
// the walk or run cursor over the map, the target, punch, knife or throw
// cursor while aiming, the grab hand while picking a door, the first-aid
// cross while picking a patient, stock's talk cursor over an NPC the merc can
// talk to, stock's hand over the items at the merc's feet (the normal hand in
// real time and the OK hand in turn-based combat as in stock's
// UIHandleInteractiveTilesAndItemsOnTerrain; 11.16), and the plain arrow over
// the panels or when nothing is selected. While the panel is up with an item
// held, the cursor is that item's picture everywhere, as stock's item cursor
// (11.19).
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
	HeldItem
};

struct FullEngineCoopClientCursorInput
{
	bool ready = false;          // the tactical view is shown
	bool overViewport = false;   // the mouse is over the map, not the panels
	bool inventoryOpen = false;
	bool targetingAttack = false;
	bool meleeTargeting = false;
	bool emptyHand = false;      // the selected merc's hand is empty: a punch
	bool throwEntry = false;
	bool selectingDoor = false;    // stock's door menu is open: the plain arrow
	bool overUsableDoor = false;   // a door the selected merc stands at (11.2)
	bool overTalkTarget = false;   // an NPC near enough to talk to (11.4)
	bool overExitGrid = false;     // an exit tile of the loaded map (11.5)
	bool lookCursor = false;       // stock's look cursor (L) is up (11.7)
	bool overItemsAtFeet = false;  // items at the selected merc's own tile (11.16)
	std::uint16_t heldItem = 0;    // the item on stock's item cursor (11.19)
	bool turnBasedCombat = false;
	bool selectingFirstAid = false;
	bool enteringDestination = false;
	bool hasSelection = false;
	bool running = false;
};

inline FullEngineCoopClientCursor ChooseFullEngineCoopClientCursor(
	const FullEngineCoopClientCursorInput& input) noexcept
{
	using Cursor = FullEngineCoopClientCursor;
	if (!input.ready) return Cursor::Normal;
	if (input.inventoryOpen && input.heldItem != 0) return Cursor::HeldItem;
	if (input.inventoryOpen || !input.overViewport) return Cursor::Normal;
	if (input.targetingAttack)
		return input.meleeTargeting ? (input.emptyHand ? Cursor::Punch : Cursor::Knife) : Cursor::Target;
	if (input.throwEntry) return Cursor::Throw;
	if (input.lookCursor) return Cursor::Look;
	if (input.selectingDoor) return Cursor::Normal;
	if (input.selectingFirstAid) return Cursor::Aid;
	if (input.enteringDestination || !input.hasSelection) return Cursor::Normal;
	// Stock looks for items before interactive tiles such as doors.
	if (input.overItemsAtFeet) return input.turnBasedCombat ? Cursor::PickupCombat : Cursor::Pickup;
	if (input.overUsableDoor) return Cursor::Door;
	if (input.overTalkTarget) return Cursor::Talk;
	if (input.overExitGrid) return Cursor::ExitGrid;
	return input.running ? Cursor::Run : Cursor::Walk;
}

#endif
