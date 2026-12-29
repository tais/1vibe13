#ifndef COOP_CLIENT_AUTO_RESOLVE_H
#define COOP_CLIENT_AUTO_RESOLVE_H

#include "CoopClientAutoResolveButtons.h"
#include "CoopClientWindowParts.h"

#include <Multiplayer/CoopCampaignStatus.h>

#include <cstdint>

struct InputAtom;

// Stock's autoresolve window on a co-op client (Strategic/Auto Resolve.cpp): stock's
// cells filled from the server's pages and drawn by stock's own code. The battle itself
// is fought on the server; every button is an order.

// The pre-battle panel's Autoresolve button: whether it works for this battle now, and
// what a press does.
bool CoopAutoResolveOffered(const CoopSession::CoopCampaignStatus& battle) noexcept;
void BeginCoopAutoResolve(const CoopSession::CoopCampaignStatus& battle) noexcept;

// Once a frame on the map: opens, updates or closes the window. True while it stands,
// and then it has the screen, the mouse and the keys to itself.
bool ServeCoopClientAutoResolve() noexcept;
void HandleCoopClientAutoResolveInput(const InputAtom& event) noexcept;
// Once a frame while one of stock's own pages (CoopClientPages.h) lies over it. The page got
// the release of a held button. The battle goes on behind it, and is heard as it happens.
void CoverCoopClientAutoResolve() noexcept;
// Over the finished picture of the map.
void RenderCoopClientAutoResolve() noexcept;
// The answer to one of its orders; false = say the usual.
bool TakeCoopClientAutoResolveAnswer(const CoopSession::CoopBookAnswer& answer);

// What the last frame drew, for the test client.
struct CoopClientAutoResolveDrawn
{
	bool shown = false;
	std::uint64_t fight = 0;
	std::array<CoopClientRect, CoopAutoResolveWindow::Buttons> buttons{};
	CoopAutoResolveWindow::ButtonStates states{};
	bool box = false;
};
const CoopClientAutoResolveDrawn& GetCoopClientAutoResolveDrawn() noexcept;

#endif
