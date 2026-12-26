#ifndef COOP_CLIENT_STOCK_PANELS_H
#define COOP_CLIENT_STOCK_PANELS_H

#include "CoopClientPanelPlan.h"
#include "PanelHost.h"

#include <Engine/Adapters/JA2/TacticalEntity.h>

#include <cstddef>
#include <cstdint>

class TacticalWorldSnapshot;
struct InputAtom;

// The host of stock's own team panel, merc panel and turn bar on the co-op client. What is
// on the screen is drawn by stock (RenderTEAMPanel, RenderSMPanel, HandleTopMessages) out
// of the soldiers the client keeps of the server's mercs (CoopClientMercRecords.h).
//
// In a frame, in this order:
//   HandleCoopClientStockPanelsInput  for every event, before anything else looks at it.
//     True: it was for a button of a panel. A button let go comes back as a press, and
//     DispatchCoopClientPanelPress (CoopClientPanelOrders.h) makes the order of it.
//   PrepareCoopClientStockPanels      before the world is drawn, for the panel says how
//     high the world's window is.
//   CoopClientStockPanelsStay         true: the panel of the last frame is still right and
//     must stay in the frame buffer.
//   RenderCoopClientStockPanels       after the world. False: no stock panel; the client
//     draws its own.
//   RenderCoopClientStockPanelTips    after everything a tooltip may cover.
// CloseCoopClientStockPanels, before the soldiers of the sector go, puts everything back.
//
// While a panel is up stock's code finds in this program what it finds in the game: the
// soldiers in the repository and by their identity (ResolveJa2TacticalEntity), the squad in
// gTeamPanel, whose turn it is, the sector, the clock's text, and a running JA2 clock.
// No callback of a panel changes anything: Tactical/PanelHost.h is asked first.
//
// For a slice that opens more of stock over the merc panel (the item box, the stack popup,
// the key ring): it needs nothing from the server to draw. Give the callbacks of the box
// the one line PanelHost.h describes, open it with stock's own function between Prepare and
// Render, and call CoopClientStockPanelsDirty() when it opens and when it goes. The regions
// and buttons of the box get their mouse from this host.
//
// JA2_COOP_OLD_PANELS=1 brings the hand-made panel back; so does a missing picture.
struct CoopClientStockPanelsView
{
	const TacticalWorldSnapshot* snapshot = nullptr;
	std::uint64_t world = 0;
	std::uint64_t revision = 0;
	// This player's mercs.
	const TacticalEntityId* own = nullptr;
	std::size_t ownCount = 0;
	TacticalEntityId selected{};
	// Whose panel is open; invalid shows the team panel.
	TacticalEntityId merc{};
	// The slot whose item hangs on the cursor: stock shows it empty.
	std::uint16_t heldSlot = 65535;
	std::uint32_t worldSeconds = 0;
	// The cursor one of the panel's buttons called up: that button stays down.
	TacticalPanelAction cursor = TacticalPanelAction::None;
	// Stock's words for the bar at the top, for what the bar has to say.
	const wchar_t* (*turnWords)(CoopClientTurnBar bar, std::uint8_t team) = nullptr;
};

struct CoopClientPanelPress
{
	TacticalPanelAction action = TacticalPanelAction::None;
	// Whose panel it is; invalid for a button of the whole team.
	TacticalEntityId merc{};
};

// Not switched off. That the pictures are there only shows once a panel was asked for.
bool CoopClientStockPanelsWanted() noexcept;

void PrepareCoopClientStockPanels(const CoopClientStockPanelsView& view) noexcept;
bool CoopClientStockPanelsStay() noexcept;
bool RenderCoopClientStockPanels() noexcept;
void RenderCoopClientStockPanelTips() noexcept;
void CloseCoopClientStockPanels() noexcept;
void CoopClientStockPanelsDirty() noexcept;
// The campaign's rules changed while no panel was up: the next one is laid out anew.
void CoopClientStockPanelsLayOutAgain() noexcept;

bool HandleCoopClientStockPanelsInput(const InputAtom& event, CoopClientPanelPress& press) noexcept;

// A stock panel is up now, and whether it is the merc panel.
bool CoopClientStockPanelsShown() noexcept;
bool CoopClientMercPanelShown() noexcept;
// Stock has no merc panel for this one: an escorted person, a vehicle, a robot without hands.
bool CoopClientMercPanelRefused(TacticalEntityId merc) noexcept;
// Below the world, but not on the radar: its clicks and drags are the client's own.
bool CoopClientStockPanelsAt(std::int32_t x, std::int32_t y) noexcept;
// The merc whose picture is there: a face (and its bars) or a hand of the team panel, or the
// face of the merc panel.
enum class CoopClientPanelPart : std::uint8_t { Face, FirstHand, SecondHand };
TacticalEntityId CoopClientStockPanelMercAt(std::int32_t x, std::int32_t y, CoopClientPanelPart& part) noexcept;
// The middle of that merc's face, and the End Turn button. For probes and the installed test.
bool CoopClientStockPanelMercPoint(TacticalEntityId merc, std::int32_t& x, std::int32_t& y) noexcept;
struct CoopClientPanelButton { std::int32_t left = 0, top = 0, right = 0, bottom = 0; bool enabled = false; };
bool CoopClientStockPanelButton(TacticalPanelAction action, CoopClientPanelButton& button) noexcept;
// The squad button: this player's first merc of the next squad here.
TacticalEntityId CoopClientStockPanelsNextSquad() noexcept;
CoopClientPanelTurn CoopClientStockPanelsTurn() noexcept;

#endif
