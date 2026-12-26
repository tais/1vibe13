#ifndef JA2_FULL_ENGINE_COOP_CLIENT_ITEM_LISTS_PANEL_H
#define JA2_FULL_ENGINE_COOP_CLIENT_ITEM_LISTS_PANEL_H

#include "FullEngineCoopClientItemLists.h"

#include <array>
#include <cstdint>

// Stock's pickup menu and stack popup, drawn only. The Screen builds the views
// (the words come from Text.h, which this file does not include) and decides what
// a click does.
struct FullEngineCoopClientPickupMenuView
{
	struct Line
	{
		std::uint16_t item = 0;
		std::uint8_t count = 0;
		bool chosen = false;
		const wchar_t* name = nullptr;
	};
	FullEngineCoopClientPickupLayout layout{};
	std::array<Line, static_cast<std::size_t>(FullEngineCoopClientPickupLayout::Lines)> lines{};
	std::int32_t under = -1;      // the line under the mouse: white
	// By FullEngineCoopClientPickupButton.
	std::array<bool, 5> enabled{};
	std::int32_t pressed = -1;
	const wchar_t* help = nullptr;  // stock's fast help for what is under the mouse
	std::int32_t helpX = 0, helpY = 0;
};

struct FullEngineCoopClientStackPopupView
{
	static constexpr std::size_t MostCells = 100;
	FullEngineCoopClientStackPopupLayout layout{};
	std::array<FullEngineCoopClientListedItem, MostCells> cells{};  // item 0: an empty cell
	std::size_t count = 0;
};

struct FullEngineCoopClientItemListsDrawn
{
	bool menu = false;
	FullEngineCoopClientPickupLayout menuLayout{};
	bool popup = false;
	FullEngineCoopClientStackPopupLayout popupLayout{};
	std::size_t cells = 0;
	std::uint64_t frames = 0;
};

// Stock's pictures; false when they cannot be loaded (logged once): then the lists
// may not open, and nothing waits on a click in them.
bool FullEngineCoopClientPickupMenuReady(FullEngineCoopClientPickupFrames& frames) noexcept;
bool FullEngineCoopClientStackPopupReady(std::int32_t& smallWidth, std::int32_t& height) noexcept;
// null: none; the world and the panel under it are redrawn.
void RenderFullEngineCoopClientPickupMenu(const FullEngineCoopClientPickupMenuView* view) noexcept;
void RenderFullEngineCoopClientStackPopup(const FullEngineCoopClientStackPopupView* view) noexcept;
const FullEngineCoopClientItemListsDrawn& GetFullEngineCoopClientItemListsDrawn() noexcept;

// The height of stock's status bar for an item, 0 to 100: its condition, or how
// full a magazine is.
std::uint8_t FullEngineCoopClientItemBar(std::uint16_t item, std::uint16_t status) noexcept;

#endif
