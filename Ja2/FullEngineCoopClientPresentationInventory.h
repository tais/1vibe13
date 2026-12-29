#ifndef JA2_FULL_ENGINE_COOP_CLIENT_PRESENTATION_INVENTORY_H
#define JA2_FULL_ENGINE_COOP_CLIENT_PRESENTATION_INVENTORY_H

#include "FullEngineCoopClientPresentationPassiveUi.h"

#include <array>
#include <cstddef>
#include <cstdint>

inline constexpr std::uint16_t FullEngineCoopClientInventoryNoSlot = 0xffff;
inline constexpr std::size_t FullEngineCoopClientInventoryNativeSlots = 55;

// What the controller has open and on stock's item cursor; not a second inventory.
struct FullEngineCoopClientPresentationInventoryControls
{
	bool open = false;
	TacticalEntityId actor;
	std::uint64_t worldGeneration = 0;
	// The pocket the item on the cursor lies in, of whoever has it.
	std::uint16_t selectedSourceSlot = FullEngineCoopClientInventoryNoSlot;
	bool actionsEnabled = false;
	// While the item on the cursor is held over somebody else's panel, `actor` is that
	// other merc; transferSource remains the one who has it.
	TacticalEntityId transferSource;
	// Stock's talk cursor is up: the panel's Talk button is pressed.
	bool talkCursor = false;
	// How many of the selected stack hang on stock's item cursor; 0: all of it.
	std::uint8_t heldCount = 0;
};

struct FullEngineCoopClientPresentationInventoryClick
{
	// The whole panel takes the click, also between and around the slots.
	bool consumed = false;
	std::uint16_t slot = FullEngineCoopClientInventoryNoSlot;
	// Stock's body picture in the merc panel (gSMInvCamoRegion, 11.15): an
	// item dropped there is used on the merc.
	bool body = false;
	// Stock's money button (gSM_SELMERCMoneyRegion): money dropped there goes to
	// the players' account.
	bool money = false;
};

// Where stock's merc panel has things: the panel itself is stock's own drawing and stock's
// own buttons (CoopClientStockPanels.h), and what is clicked in its pockets is an order of
// the controller. native_coop_stock_panels_tests holds the places against stock's regions.
struct FullEngineCoopClientPresentationInventoryLayout
{
	FullEngineCoopClientPassiveUiRect panel;
	// The band of the panel over the whole width of the screen.
	FullEngineCoopClientPassiveUiRect covered;
	// Stock's body region (SM_BODYINV_X/Y, CAMO_REGION_WIDTH/HEIGHT 75).
	FullEngineCoopClientPassiveUiRect body;
	// Stock's money button (MONEY_X/Y, 30 by 22).
	FullEngineCoopClientPassiveUiRect money;
	std::array<FullEngineCoopClientPassiveUiRect,
		FullEngineCoopClientInventoryNativeSlots> slots{};
	std::uint16_t panelWidth = 0;
	bool newInventory = true;
};

// Pure stock SM-panel geometry, without native global coordinates, regions,
// game options, local inventory, cursor state, or callbacks. Width is the
// already-initialized native family (640/800/1024), not a guessed resolution.
bool BuildFullEngineCoopClientPresentationInventoryLayout(
	std::int32_t screenWidth, std::int32_t screenHeight,
	std::uint16_t nativePanelWidth, bool newInventory,
	FullEngineCoopClientPresentationInventoryLayout& output) noexcept;

// What lies at that point, whatever is in the pockets and on the item cursor. `slotCount`:
// how many pockets the merc has.
FullEngineCoopClientPresentationInventoryClick
HitTestFullEngineCoopClientPresentationInventory(
	const FullEngineCoopClientPresentationInventoryLayout& layout, std::size_t slotCount,
	std::int32_t x, std::int32_t y) noexcept;

// Stock's item cursor fits a held item onto the one it is placed on when the
// item data allows it (an attachment onto a gun, a grenade into a launcher;
// 11.13). A public preflight from item numbers only: the authority repeats the
// full native check on the real objects.
bool FullEngineCoopClientItemFitsOnto(std::uint16_t held, std::uint16_t target) noexcept;
// Stock's item cursor shows the held item's interface picture (11.19): the
// video object and its frame.
bool FullEngineCoopClientItemCursorGraphic(std::uint16_t item, std::uint32_t& videoObject,
	std::uint16_t& frame) noexcept;
// Stock's IC_GUN test for a slot's item (the Shift+right-click unload).
bool FullEngineCoopClientItemIsGun(std::uint16_t item) noexcept;
// Stock's action cursor for the hand item in the weapon mode
// (GetActionModeCursor: the mode, then Item[].ubCursor), as far as a co-op
// action takes it: 1 the target cursor of a gun, a throwing knife or a rocket
// launcher, 2 a blade's (also the bayonet under a gun set to it) or a fist's, 3 a
// toss or a trajectory launcher, 4 first aid, 5 the item is used on a tile or a
// person (UseHandItem: cutters, a tool kit, a bomb, handcuffs and so on), 0 none.
std::uint8_t FullEngineCoopClientHandActionKind(std::uint16_t item, std::uint8_t weaponMode) noexcept;
// Stock's cursor picture (Cursors.h) for an item of kind 5: `useful` when there
// is something to use it on, `overSomebody` with a person under the mouse (a
// bomb is then handed to them, and shows it).
std::uint32_t FullEngineCoopClientHandItemCursor(std::uint16_t item, bool useful, bool overSomebody) noexcept;

// Implemented by the passive screen, which owns/synchronizes the controller.
bool CaptureFullEngineCoopClientPresentationInventoryControls(
	FullEngineCoopClientPresentationInventoryControls& output) noexcept;

#endif
