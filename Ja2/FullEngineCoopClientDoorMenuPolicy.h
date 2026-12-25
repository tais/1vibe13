#ifndef JA2_FULL_ENGINE_COOP_CLIENT_DOOR_MENU_POLICY_H
#define JA2_FULL_ENGINE_COOP_CLIENT_DOOR_MENU_POLICY_H

#include "FullEngineCoopClientBattleMenuPolicy.h"

#include <array>
#include <cstddef>
#include <cstdint>

// Stock's locked-door menu (Tactical/Interface.cpp PopupDoorOpenMenu): what a
// merc standing at a locked door can try. The client draws stock's panel over
// the merc and sends the chosen HANDLE_DOOR_* code as the co-op door action;
// the authority proves the choice is available (keys, kits, points), as
// stock's buttons do. Pure: geometry and hit testing only.
inline constexpr std::size_t FullEngineCoopClientDoorMenuRows = CoopBattleMenu::Buttons;
inline constexpr std::uint8_t FullEngineCoopClientDoorMenuCancel = 0;
// Stock's buttons row by row: HANDLE_DOOR_OPEN, _UNLOCK, _CROWBAR; _EXAMINE,
// Cancel, _LOCKPICK; _FORCE, _UNTRAP, _EXPLODE.
inline constexpr std::array<std::uint8_t, FullEngineCoopClientDoorMenuRows>
	FullEngineCoopClientDoorMenuActions{{1, 6, 9, 2, FullEngineCoopClientDoorMenuCancel, 3, 4, 8, 7}};
inline constexpr std::size_t FullEngineCoopClientDoorMenuLabelUnits = 48;

struct FullEngineCoopClientDoorMenuRect
{
	std::int32_t left = 0;
	std::int32_t top = 0;
	std::int32_t right = 0;  // exclusive
	std::int32_t bottom = 0; // exclusive

	bool contains(std::int32_t x, std::int32_t y) const noexcept
	{
		return x >= left && x < right && y >= top && y < bottom;
	}
};

struct FullEngineCoopClientDoorMenuGeometry
{
	FullEngineCoopClientDoorMenuRect box;
	std::array<FullEngineCoopClientDoorMenuRect, FullEngineCoopClientDoorMenuRows> rows{};
};

// The open menu as the tactical view draws it: the screen it stays inside, the
// panel's corner and each button's tooltip (stock's localized text with the
// points it costs, UTF-16). Input hit-tests the same geometry.
struct FullEngineCoopClientDoorMenuView
{
	bool open = false;
	std::int32_t doorGrid = -1;
	std::int32_t viewRight = 0;
	std::int32_t viewBottom = 0;
	std::int32_t anchorX = 0;
	std::int32_t anchorY = 0;
	std::array<std::array<std::uint16_t, FullEngineCoopClientDoorMenuLabelUnits>, FullEngineCoopClientDoorMenuRows>
		labels{};
	std::array<std::uint8_t, FullEngineCoopClientDoorMenuRows> labelLengths{};
	// Stock greys the buttons the merc cannot use (DisableButton unless
	// DoorMenuActionAvailable; 11.22): known once the authority answered.
	bool availabilityKnown = false;
	std::array<bool, FullEngineCoopClientDoorMenuRows> disabled{};
};
// The stock button for a HANDLE_DOOR_* code is greyed when the authority's bits
// (bit code - HANDLE_DOOR_EXAMINE) lack it. They leave out opening, which takes
// nothing but points; Cancel never is grey.
inline bool FullEngineCoopClientDoorMenuRowDisabled(std::uint8_t action, std::uint8_t availableBits) noexcept
{
	if (action == FullEngineCoopClientDoorMenuCancel || action < 2 || action > 9) return false;
	return (availableBits & (1u << (action - 2))) == 0;
}
// Stock's EnoughPoints for opening: only a turn of the battle asks for points.
inline bool FullEngineCoopClientDoorMenuOpenDisabled(bool turnBased, std::int32_t points, std::int32_t cost) noexcept
{
	return turnBased && points < cost;
}

// Stock's panel with its corner at (anchorX, anchorY), kept inside the screen
// [0, viewRight) x [0, viewBottom). False when the screen cannot hold it.
inline bool BuildFullEngineCoopClientDoorMenuGeometry(std::int32_t viewRight, std::int32_t viewBottom,
	std::int32_t anchorX, std::int32_t anchorY, FullEngineCoopClientDoorMenuGeometry& output) noexcept
{
	if (viewRight < CoopBattleMenu::PanelWidth || viewBottom < CoopBattleMenu::PanelHeight) return false;
	const CoopBattleMenu::Place panel = CoopBattleMenu::KeepPanelInView(anchorX, anchorY, viewRight, viewBottom);
	FullEngineCoopClientDoorMenuGeometry candidate;
	candidate.box = {panel.x, panel.y, panel.x + CoopBattleMenu::PanelWidth, panel.y + CoopBattleMenu::PanelHeight};
	for (std::size_t row = 0; row < FullEngineCoopClientDoorMenuRows; ++row)
	{
		const CoopBattleMenu::Place button = CoopBattleMenu::ButtonPlace(panel, row);
		candidate.rows[row] = {button.x, button.y, button.x + CoopBattleMenu::ButtonStep, button.y + CoopBattleMenu::ButtonStep};
	}
	output = candidate;
	return true;
}

inline bool BuildFullEngineCoopClientDoorMenuGeometry(const FullEngineCoopClientDoorMenuView& menu,
	FullEngineCoopClientDoorMenuGeometry& output) noexcept
{
	return menu.open && BuildFullEngineCoopClientDoorMenuGeometry(menu.viewRight, menu.viewBottom, menu.anchorX,
		menu.anchorY, output);
}

// The button under (x, y): its action (Cancel is 0) and true. False beside the
// buttons; `inside` tells whether the point is still on the menu's panel.
inline bool HitTestFullEngineCoopClientDoorMenu(const FullEngineCoopClientDoorMenuGeometry& geometry,
	std::int32_t x, std::int32_t y, std::uint8_t& action, bool& inside) noexcept
{
	inside = geometry.box.contains(x, y);
	for (std::size_t row = 0; row < FullEngineCoopClientDoorMenuRows; ++row)
		if (geometry.rows[row].contains(x, y))
		{
			action = FullEngineCoopClientDoorMenuActions[row];
			return true;
		}
	return false;
}

#endif
