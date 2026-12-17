#ifndef JA2_FULL_ENGINE_COOP_CLIENT_DOOR_MENU_POLICY_H
#define JA2_FULL_ENGINE_COOP_CLIENT_DOOR_MENU_POLICY_H

#include <array>
#include <cstddef>
#include <cstdint>

// Stock's locked-door menu (Tactical/Interface.cpp InitDoorOpenMenu): what a
// merc standing at a locked door can try. The client draws it as rows beside
// the point the door was clicked and sends the chosen HANDLE_DOOR_* code as
// the co-op door action; the authority proves the choice is available (keys,
// kits, points), as stock's buttons do. Pure: geometry and hit testing only.
inline constexpr std::size_t FullEngineCoopClientDoorMenuRows = 8;
inline constexpr std::uint8_t FullEngineCoopClientDoorMenuCancel = 0;
// Stock's order: HANDLE_DOOR_UNLOCK, _CROWBAR, _LOCKPICK, _EXPLODE, _EXAMINE,
// _FORCE, _UNTRAP, then Cancel.
inline constexpr std::array<std::uint8_t, FullEngineCoopClientDoorMenuRows>
	FullEngineCoopClientDoorMenuActions{{6, 9, 3, 7, 2, 4, 8, FullEngineCoopClientDoorMenuCancel}};
inline constexpr std::int32_t FullEngineCoopClientDoorMenuWidth = 150;
inline constexpr std::int32_t FullEngineCoopClientDoorMenuRowHeight = 14;
inline constexpr std::int32_t FullEngineCoopClientDoorMenuPadding = 2;
inline constexpr std::size_t FullEngineCoopClientDoorMenuLabelUnits = 32;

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

// The open menu as the tactical view draws it: the map view it stays inside,
// where the door was clicked and each row's label (stock's localized button
// text, UTF-16). Input hit-tests the same geometry.
struct FullEngineCoopClientDoorMenuView
{
	bool open = false;
	std::int32_t doorGrid = -1;
	std::int32_t viewLeft = 0;
	std::int32_t viewTop = 0;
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
// The stock row for a HANDLE_DOOR_* code is greyed when the authority's bits
// (bit code - HANDLE_DOOR_EXAMINE) lack it; Cancel never is.
inline bool FullEngineCoopClientDoorMenuRowDisabled(std::uint8_t action, std::uint8_t availableBits) noexcept
{
	if (action == FullEngineCoopClientDoorMenuCancel || action < 2 || action > 9) return false;
	return (availableBits & (1u << (action - 2))) == 0;
}

// The menu beside (anchorX, anchorY), kept inside the view [left, right) x
// [top, bottom): to the right of the point unless that leaves the view, and
// centred on it vertically. False when the view cannot hold the menu.
inline bool BuildFullEngineCoopClientDoorMenuGeometry(std::int32_t viewLeft, std::int32_t viewTop,
	std::int32_t viewRight, std::int32_t viewBottom, std::int32_t anchorX, std::int32_t anchorY,
	FullEngineCoopClientDoorMenuGeometry& output) noexcept
{
	constexpr std::int32_t width = FullEngineCoopClientDoorMenuWidth;
	constexpr std::int32_t height = static_cast<std::int32_t>(FullEngineCoopClientDoorMenuRows) *
		FullEngineCoopClientDoorMenuRowHeight + 2 * FullEngineCoopClientDoorMenuPadding;
	if (viewRight - viewLeft < width || viewBottom - viewTop < height) return false;
	std::int32_t left = anchorX + 12;
	if (left + width > viewRight) left = anchorX - 12 - width;
	if (left < viewLeft) left = viewLeft;
	if (left + width > viewRight) left = viewRight - width;
	std::int32_t top = anchorY - height / 2;
	if (top < viewTop) top = viewTop;
	if (top + height > viewBottom) top = viewBottom - height;
	FullEngineCoopClientDoorMenuGeometry candidate;
	candidate.box = {left, top, left + width, top + height};
	for (std::size_t row = 0; row < FullEngineCoopClientDoorMenuRows; ++row)
	{
		const std::int32_t rowTop = top + FullEngineCoopClientDoorMenuPadding +
			static_cast<std::int32_t>(row) * FullEngineCoopClientDoorMenuRowHeight;
		candidate.rows[row] = {left + FullEngineCoopClientDoorMenuPadding, rowTop,
			left + width - FullEngineCoopClientDoorMenuPadding, rowTop + FullEngineCoopClientDoorMenuRowHeight};
	}
	output = candidate;
	return true;
}

inline bool BuildFullEngineCoopClientDoorMenuGeometry(const FullEngineCoopClientDoorMenuView& menu,
	FullEngineCoopClientDoorMenuGeometry& output) noexcept
{
	return menu.open && BuildFullEngineCoopClientDoorMenuGeometry(menu.viewLeft, menu.viewTop, menu.viewRight,
		menu.viewBottom, menu.anchorX, menu.anchorY, output);
}

// The row under (x, y): its action (Cancel is 0) and true. False outside the
// rows; `inside` tells whether the point is still on the menu's box.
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
