#ifndef JA2_FULL_ENGINE_COOP_CLIENT_ITEM_LISTS_PANEL_H
#define JA2_FULL_ENGINE_COOP_CLIENT_ITEM_LISTS_PANEL_H

#include "FullEngineCoopClientItemLists.h"

#include <array>
#include <cstdint>

// Stock's pickup menu, drawn only. The Screen builds the view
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

struct FullEngineCoopClientItemListsDrawn
{
	bool menu = false;
	FullEngineCoopClientPickupLayout menuLayout{};
	std::uint64_t frames = 0;
};

// Stock's pictures; false when they cannot be loaded (logged once): then the menu
// may not open, and nothing waits on a click in it.
bool FullEngineCoopClientPickupMenuReady(FullEngineCoopClientPickupFrames& frames) noexcept;
// null: none; the world and the panel under it are redrawn.
void RenderFullEngineCoopClientPickupMenu(const FullEngineCoopClientPickupMenuView* view) noexcept;
const FullEngineCoopClientItemListsDrawn& GetFullEngineCoopClientItemListsDrawn() noexcept;

#endif
