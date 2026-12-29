#ifndef COOP_CLIENT_BATTLE_MENUS_H
#define COOP_CLIENT_BATTLE_MENUS_H

#include "FullEngineCoopClientBattleMenuPolicy.h"
#include "FullEngineCoopClientDoorMenuPolicy.h"

#include <array>
#include <cstdint>

struct InputAtom;
namespace CoopSession { struct CoopBookAnswer; }

// Stock's right-button menu, its door menu, the up and down arrows and the words it shows
// with Alt over a person, drawn over the co-op client's battle with stock's own pictures.
// The Screen says when they show and what a click orders; what they need to know comes
// from the chapter BattleMenus of the shared book.

// The server's row for this merc, or null while it is not here.
const CoopSession::CoopBattleMenuMerc* CoopClientBattleMenuMerc(TacticalEntityId merc) noexcept;
// What stock's action button does with this item in the merc's hand.
CoopBattleMenu::HandUse CoopClientHandUse(std::uint16_t item) noexcept;

// The right-button menu, one at a time, for one merc. False when stock's pictures are
// missing: then nothing opens and nothing takes the mouse.
bool OpenCoopClientActionMenu(TacticalEntityId merc, std::int32_t mouseX, std::int32_t mouseY) noexcept;
bool CoopClientActionMenuOpen() noexcept;
TacticalEntityId CoopClientActionMenuMerc() noexcept;
void CloseCoopClientActionMenu() noexcept;

struct CoopClientActionPick
{
	bool picked = false;
	CoopBattleMenu::Entry entry = CoopBattleMenu::CancelEntry;
	// Closed by a click beside the buttons or Esc: the cursor goes back to moving.
	bool moves = false;
};
// One event against the open menu, which takes them all, as stock's does. `hand` is what
// the merc holds now.
CoopClientActionPick HandleCoopClientActionMenuInput(const InputAtom& event, CoopBattleMenu::HandUse hand) noexcept;

// The left button goes down over the open door menu, or up again: which button shows pressed.
void PressCoopClientDoorMenu(const FullEngineCoopClientDoorMenuView& menu, std::int32_t x, std::int32_t y) noexcept;
void ReleaseCoopClientDoorMenu() noexcept;

// What stands over the battle this frame.
struct CoopClientBattleMenusView
{
	// Shown while open: the menu's buttons and their tooltips (null: none).
	CoopBattleMenu::HandUse hand = CoopBattleMenu::HandUse::None;
	std::array<const wchar_t*, CoopBattleMenu::Buttons> actionHelp{};
	FullEngineCoopClientDoorMenuView door;
	// The arrows (CoopBattleMenu::ArrowBits) around a merc's feet.
	std::uint8_t arrows = 0;
	std::int32_t footX = 0, footY = 0;
	// Alt over a person: who looks, and at whom.
	TacticalEntityId looker{}, person{};
};
// The answer to a look with Alt needs no words; a refused assignment's are said as usual.
bool TakeCoopClientBattleMenusAnswer(const CoopSession::CoopBookAnswer& answer);

// Once a frame, after the world and the panels. Repaints the battle under whatever moved
// or went.
void RenderCoopClientBattleMenus(const CoopClientBattleMenusView& view) noexcept;

#endif
