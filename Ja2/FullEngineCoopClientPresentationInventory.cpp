#include "FullEngineCoopClientPresentationInventory.h"

namespace
{
using Rect = FullEngineCoopClientPassiveUiRect;
struct Point { std::int16_t x, y; };

// Exact stock InitializeSMPanelCoordsNew pocket origins. These are copied
// geometry, not mutable gSMInvPocketXY or registered legacy mouse regions.
constexpr std::array<Point, 55> New640{{
	{239,68},{239,96},{239,157},{124,68},{124,92},{124,146},{124,170},
	{274,13},{292,79},{340,79},{443,79},{486,13},{383,79},{499,79},
	{433,116},{433,140},{433,164},{582,10},{582,34},{582,58},{582,82},
	{439,10},{439,34},{295,164},{343,164},
	{324,10},{347,10},{370,10},{393,10},{416,10},
	{324,34},{347,34},{370,34},{393,34},{416,34},
	{291,116},{314,116},{291,140},{314,140},
	{339,116},{362,116},{339,140},{362,140},
	{387,116},{410,116},{387,140},{410,140},
	{536,10},{536,34},{536,58},{536,82},
	{559,10},{559,34},{559,58},{559,82}
}};
constexpr std::array<Point, 55> New800{{
	{258,68},{258,97},{258,157},{124,68},{124,92},{124,146},{124,170},
	{284,13},{323,79},{439,79},{586,79},{594,13},{505,79},{388,79},
	{565,116},{565,140},{565,164},{729,10},{729,34},{729,58},{729,82},
	{527,10},{527,34},{333,164},{419,164},
	{347,10},{383,10},{419,10},{455,10},{491,10},
	{347,34},{383,34},{419,34},{455,34},{491,34},
	{321,116},{357,116},{321,140},{357,140},
	{407,116},{443,116},{407,140},{443,140},
	{493,116},{529,116},{493,140},{529,140},
	{657,10},{657,34},{657,58},{657,82},
	{693,10},{693,34},{693,58},{693,82}
}};
constexpr std::array<Point, 55> New1024{{
	{258,68},{258,97},{258,157},{124,68},{124,92},{124,146},{124,170},
	{284,13},{358,79},{516,79},{594,128},{594,13},{429,79},{594,79},
	{729,116},{729,140},{729,164},{729,10},{729,34},{729,58},{729,82},
	{527,10},{527,34},{359,164},{517,164},
	{347,10},{383,10},{419,10},{455,10},{491,10},
	{347,34},{383,34},{419,34},{455,34},{491,34},
	{347,116},{383,116},{347,140},{383,140},
	{505,116},{541,116},{505,140},{541,140},
	{657,116},{693,116},{657,140},{693,140},
	{657,10},{657,34},{657,58},{657,82},
	{693,10},{693,34},{693,58},{693,82}
}};

bool Contains(const Rect& rectangle, std::int32_t x, std::int32_t y) noexcept
{
	return rectangle.valid() && x >= rectangle.left && x < rectangle.right &&
		y >= rectangle.top && y < rectangle.bottom;
}
bool Contains(const Rect& outer, const Rect& inner) noexcept
{
	return inner.valid() && Contains(outer, inner.left, inner.top) &&
		inner.right <= outer.right && inner.bottom <= outer.bottom;
}
bool SameRect(const Rect& a, const Rect& b) noexcept
{
	return a.left == b.left && a.top == b.top &&
		a.right == b.right && a.bottom == b.bottom;
}
bool OldSlotVisible(std::size_t slot) noexcept
{
	return slot <= 6 || (slot >= 14 && slot <= 17) ||
		(slot >= 25 && slot <= 32);
}
bool ValidLayout(const FullEngineCoopClientPresentationInventoryLayout& layout) noexcept
{
	FullEngineCoopClientPresentationInventoryLayout expected;
	if (!BuildFullEngineCoopClientPresentationInventoryLayout(layout.covered.right,
		layout.covered.bottom, layout.panelWidth, layout.newInventory, expected) ||
		!SameRect(expected.panel, layout.panel) || !SameRect(expected.covered, layout.covered) ||
		!SameRect(expected.body, layout.body) || !SameRect(expected.money, layout.money)) return false;
	for (std::size_t i = 0; i < layout.slots.size(); ++i)
		if (!SameRect(expected.slots[i], layout.slots[i])) return false;
	return true;
}
}

bool BuildFullEngineCoopClientPresentationInventoryLayout(
	std::int32_t screenWidth, std::int32_t screenHeight,
	std::uint16_t nativePanelWidth, bool newInventory,
	FullEngineCoopClientPresentationInventoryLayout& output) noexcept
{
	if ((nativePanelWidth != 640 && nativePanelWidth != 800 && nativePanelWidth != 1024) ||
		screenWidth < nativePanelWidth || screenWidth > 32767 ||
		screenHeight < 240 || screenHeight > 32767) return false;
	FullEngineCoopClientPresentationInventoryLayout result;
	result.panelWidth = nativePanelWidth;
	result.newInventory = newInventory;
	const std::int32_t x = (screenWidth - nativePanelWidth) / 2;
	const std::int32_t y = screenHeight - (newInventory ? 200 : 140);
	result.panel = {x, y, x + nativePanelWidth, screenHeight};
	result.covered = {0, y, screenWidth, screenHeight};
	// Stock's body region (Interface Panels.cpp: SM_BODYINV_X/Y; Interface
	// Items.cpp: CAMO_REGION_WIDTH/HEIGHT): NIV 141 (640) or 151, 68; OIV 244, 6.
	{
		const std::int32_t bodyX = !newInventory ? 244 : nativePanelWidth == 640 ? 141 : 151;
		const std::int32_t bodyY = newInventory ? 68 : 6;
		result.body = {x + bodyX, y + bodyY, x + bodyX + 75, y + bodyY + 75};
		if (!Contains(result.panel, result.body)) return false;
	}
	// Stock's money button (Interface Panels.cpp: MONEY_X/Y): NIV 185, 5; OIV 460, 105.
	{
		const std::int32_t moneyX = newInventory ? 185 : 460;
		const std::int32_t moneyY = newInventory ? 5 : 105;
		result.money = {x + moneyX, y + moneyY, x + moneyX + 30, y + moneyY + 22};
		if (!Contains(result.panel, result.money)) return false;
	}
	const auto& positions = nativePanelWidth == 640 ? New640 :
		nativePanelWidth == 800 ? New800 : New1024;
	for (std::size_t slot = 0; slot < result.slots.size(); ++slot)
	{
		if (!newInventory && !OldSlotVisible(slot)) continue;
		Point point = positions[slot];
		std::int32_t width = 30, height = 23;
		if (slot <= 2) { width = 43; height = 24; }
		else if (slot == 5 || slot == 6) { width = 61; height = 22; }
		else if (newInventory && slot >= 7)
		{
			const bool smallScreen = nativePanelWidth == 640;
			if (slot == 12 || (slot >= 14 && slot <= 20))
			{ width = smallScreen ? 48 : 61; height = smallScreen ? 20 : 22; }
			else if (slot == 13 || slot >= 25)
			{ width = smallScreen ? 17 : 30; height = smallScreen ? 20 : 23; }
			else { width = smallScreen ? 30 : 43; height = smallScreen ? 20 : 24; }
		}
		if (!newInventory)
		{
			constexpr std::array<Point, 7> equipped{{
				{344,6},{344,35},{344,95},{226,6},{226,30},{226,84},{226,108}}};
			if (slot <= 6) point = equipped[slot];
			else if (slot <= 17)
			{ point = {468, static_cast<std::int16_t>(5 + (slot - 14) * 24)}; width = 61; height = 22; }
			else point = {static_cast<std::int16_t>(slot < 29 ? 396 : 432),
				static_cast<std::int16_t>(5 + ((slot - 25) % 4) * 24)};
		}
		result.slots[slot] = {x + point.x, y + point.y,
			x + point.x + width, y + point.y + height};
		if (!Contains(result.panel, result.slots[slot])) return false;
	}
	output = result;
	return true;
}

FullEngineCoopClientPresentationInventoryClick
HitTestFullEngineCoopClientPresentationInventory(
	const FullEngineCoopClientPresentationInventoryLayout& layout, std::size_t slotCount,
	std::int32_t x, std::int32_t y) noexcept
{
	FullEngineCoopClientPresentationInventoryClick result;
	if (!ValidLayout(layout) || !Contains(layout.covered, x, y)) return result;
	result.consumed = true;
	for (std::size_t slot = 0; slot < slotCount && slot < layout.slots.size(); ++slot)
		if (Contains(layout.slots[slot], x, y))
		{
			result.slot = static_cast<std::uint16_t>(slot);
			return result;
		}
	result.body = Contains(layout.body, x, y);
	result.money = Contains(layout.money, x, y);
	return result;
}
