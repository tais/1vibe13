#ifndef COOP_CLIENT_ITEM_GESTURES_H
#define COOP_CLIENT_ITEM_GESTURES_H

#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>
#include <Multiplayer/CoopBook.h>

#include <cstdint>

struct InputAtom;

// The chapter MercItems on the player's side (Multiplayer/CoopItemGestures.h): every
// gesture of stock's item cursor that the plain moves of the controller do not know, stock's
// item keys, the two buttons of the backpack and stock's inventory menu.
//
// What hangs on the cursor lies in its pocket still. It stays on the cursor until the
// server's answer; then the answer says what hangs there next.

// What the tactical screen knows this moment.
struct CoopClientItemView
{
	const TacticalWorldSnapshot* snapshot = nullptr;
	std::uint64_t world = 0;
	TacticalEntityId selected;           // who holds what is on the cursor
	TacticalEntityId shown;              // whose panel is up; invalid without one
	std::uint16_t heldSlot = 65535;
	std::uint8_t heldCount = 0, heldObject = 255;
	bool mayAct = false;                 // the selected merc takes an order now
	bool keys = false;                   // no box or menu is open and nothing is held: stock's keys work
	bool turnBased = false;              // in a fight
	std::int8_t level = 0;               // the one the player looks at
};
// What comes onto the cursor: so many of this pocket, or a certain one of them.
struct CoopClientItemHold
{
	TacticalEntityId merc, shown;        // who has it, and whose panel stands behind it
	std::uint16_t place = 65535;
	std::uint8_t count = 0, object = 255;
	std::uint16_t item = 0;
	std::uint8_t there = 0;              // so many lie in the pocket
};
// What this file asks the screen to do, and stock's words, whose table takes no more readers.
struct CoopClientItemHands
{
	void (*tell)(const wchar_t* text) = nullptr;   // one line the way stock refuses
	bool (*hold)(const CoopClientItemHold& held) = nullptr; // false while the pocket is not like that yet
	void (*letGo)() = nullptr;
	void (*show)(TacticalEntityId merc) = nullptr; // select them, with their panel
	void (*askMerge)(std::uint16_t slot) = nullptr;
	void (*reloadSquad)() = nullptr;
	void (*nextUnderMouse)() = nullptr;
	void (*whyNoOrder)() = nullptr;               // says why the selected merc takes no order now
	bool (*escorted)(TacticalEntityId person) = nullptr;
	const wchar_t* notYet = nullptr;     // the records of the merc have not arrived
	const wchar_t* drop = nullptr;
	const wchar_t* throwIt = nullptr;
	const wchar_t* packOpen = nullptr; // NIV_ZIPPER_NO_MOVE
};
void AttachCoopClientItemGestures(const CoopClientItemHands& hands) noexcept;

// Once a frame, before the frame's input; null while no sector is shown.
void ServeCoopClientItemGestures(const CoopClientItemView* view) noexcept;
// Keys and the menu's box; true when the event was this file's.
bool HandleCoopClientItemInput(const InputAtom& event, const CoopClientItemView& view) noexcept;

// What a click on a pocket of the panel came to.
enum class CoopClientPocketClick : std::uint8_t
{
	Nothing, // stock does nothing either
	Done,    // taken, put back, asked or ordered
	NoOrder, // it would be an order, but the merc takes none now
	FitOnto  // the held item goes on what lies there: AttachCoopClientHeldItem, or the item's own box
};
CoopClientPocketClick ClickCoopClientPocket(const CoopClientItemView& view, std::uint16_t slot,
	bool ctrl, bool alt, bool shift) noexcept;
void AttachCoopClientHeldItem(const CoopClientItemView& view, std::uint16_t slot) noexcept;
// The answer to stock's question: one thing made of the two, or the usual exchange.
void MergeCoopClientHeldItem(const CoopClientItemView& view, std::uint16_t slot, bool merge) noexcept;
// On the merc of the panel (stock's click on their picture).
void UseCoopClientHeldItem(const CoopClientItemView& view) noexcept;
// Into the world: given, passed, laid down or thrown, as stock's cursor said.
void HandCoopClientHeldItem(const CoopClientItemView& view, TacticalEntityId person, std::int32_t tile) noexcept;
// The two buttons of the backpack; with Shift the whole squad does it.
void PressCoopClientPack(const CoopClientItemView& view, bool zipper, bool squad) noexcept;
// The slung weapon into the hand and back (stock's click on the second hand of the team panel).
void SwapCoopClientSling(const CoopClientItemView& view, TacticalEntityId merc) noexcept;

// An order is on its way or its answer is being carried out: the cursor waits.
bool CoopClientItemsBusy() noexcept;
// Before a walk: in a fight nobody walks with the backpack open, and stock says so. The
// server asks again (packLetsWalk).
bool CoopClientPackHoldsTheMerc(const TacticalWorldSnapshot& snapshot, TacticalEntityId merc) noexcept;
// Stock's item cursor over the world with its word and its price; false when it cannot be
// drawn. `talkable`: that person takes a gift.
bool ShowCoopClientItemCursor(const CoopClientItemView& view, TacticalEntityId person, bool talkable, std::int32_t tile) noexcept;
// What stock writes over that person meanwhile (gfUIMouseOnValidCatcher), 0 for nothing.
std::uint8_t CoopClientItemOffer(const CoopClientItemView& view, TacticalEntityId person, bool talkable) noexcept;

// Over everything else of the tactical view.
void RenderCoopClientItemGestures() noexcept;
bool CoopClientItemMenuUp() noexcept;

// The answers of this chapter that are this file's (CoopClientBook.cpp).
bool TakeCoopClientItemAnswer(const CoopSession::CoopBookAnswer& answer);

#endif
