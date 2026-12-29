#ifndef COOP_CLIENT_PLACEMENT_H
#define COOP_CLIENT_PLACEMENT_H

#include "CoopClientPlacementHand.h"
#include "CoopClientWindowParts.h"

#include <array>
#include <cstdint>

struct InputAtom;

// Stock's placement screen on a co-op client (TileEngine/Tactical Placement GUI.cpp): its
// overhead map, drawn from the client's own map files, and its panel with the squad. The
// server keeps where everybody stands; every click and button is an order.

// The pre-battle panel's Go to Sector, for a battle whose mercs stock lets the player place.
void BeginCoopPlacement(std::uint64_t battle) noexcept;

// Once a frame on the map: opens, updates or closes the screen. True while it stands, and
// then it has the screen, the mouse and the keys to itself.
bool ServeCoopClientPlacement() noexcept;
void HandleCoopClientPlacementInput(const InputAtom& event) noexcept;
// One of stock's own pages (CoopClientPages.h) lies over it and got the release of a held button.
void CoverCoopClientPlacement() noexcept;
void RenderCoopClientPlacement() noexcept;
// Stock's cursor for a click here, from its database; -1 = the screen is not open.
std::int32_t CoopClientPlacementCursor() noexcept;
// The answer to one of its orders; false = say the usual.
bool TakeCoopClientPlacementAnswer(const CoopSession::CoopBookAnswer& answer);
// The sector itself is there, or about to be: only one map can be loaded.
void LeaveCoopClientPlacement() noexcept;

// What the last frame drew, for the test client.
struct CoopClientPlacementDrawn
{
	bool shown = false, picture = false, box = false;
	std::uint64_t battle = 0;
	std::array<CoopClientRect, CoopPlacementWindow::Buttons> buttons{};
	std::array<bool, CoopPlacementWindow::Buttons> enabled{};
	int selected = -1, faces = 0;
	CoopPlacementWindow::View view;
};
const CoopClientPlacementDrawn& GetCoopClientPlacementDrawn() noexcept;

#endif
