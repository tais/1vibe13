#ifndef JA2_FULL_ENGINE_COOP_CLIENT_CURSOR_POLICY_H
#define JA2_FULL_ENGINE_COOP_CLIENT_CURSOR_POLICY_H

#include <cstdint>

// The cursor the co-op client's tactical view shows, as stock does per action:
// the walk or run cursor over the map, the target, punch, knife or throw
// cursor while aiming, the grab hand while picking a door, the first-aid
// cross while picking a patient, and the plain arrow over the panels or when
// nothing is selected. Pure, so it is unit-tested without the renderer.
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
	Aid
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
	bool selectingFirstAid = false;
	bool enteringDestination = false;
	bool hasSelection = false;
	bool running = false;
};

inline FullEngineCoopClientCursor ChooseFullEngineCoopClientCursor(
	const FullEngineCoopClientCursorInput& input) noexcept
{
	using Cursor = FullEngineCoopClientCursor;
	if (!input.ready || input.inventoryOpen || !input.overViewport) return Cursor::Normal;
	if (input.targetingAttack)
		return input.meleeTargeting ? (input.emptyHand ? Cursor::Punch : Cursor::Knife) : Cursor::Target;
	if (input.throwEntry) return Cursor::Throw;
	if (input.selectingDoor) return Cursor::Normal;
	if (input.selectingFirstAid) return Cursor::Aid;
	if (input.enteringDestination || !input.hasSelection) return Cursor::Normal;
	if (input.overUsableDoor) return Cursor::Door;
	return input.running ? Cursor::Run : Cursor::Walk;
}

#endif
