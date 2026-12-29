#ifndef COOP_CLIENT_STOCK_PANELS_H
#define COOP_CLIENT_STOCK_PANELS_H

#include "CoopClientPanelPlan.h"
#include "PanelHost.h"

#include <Engine/Adapters/JA2/TacticalEntity.h>
#include <Multiplayer/CoopTurnProgress.h>

#include <cstddef>
#include <cstdint>

class TacticalWorldSnapshot;
struct InputAtom;
namespace CoopSession { struct CoopItem; }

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
// Stock's item box, stack popup and key ring lie over the merc panel and have their own host
// (CoopClientItemBox.h), which this one feeds and draws.
//
// For a slice that opens more of stock over the merc panel: it needs nothing from the server to draw. Give the callbacks of the box
// the one line PanelHost.h describes, open it with stock's own function between Prepare and
// Render, and call CoopClientStockPanelsDirty() when it opens and when it goes. The regions
// and buttons of the box get their mouse from this host.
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
	// What hangs on the cursor lies in this slot of this merc (invalid: of the panel's): stock
	// shows it empty, or the rest of the stack in it. So many of them, 0 for all; or one
	// certain one.
	std::uint16_t heldSlot = 65535;
	TacticalEntityId holder{};
	std::uint8_t heldCount = 0;
	std::uint8_t heldObject = 255;
	std::uint32_t worldSeconds = 0;
	// What is held and lies in no pocket, as in a shop, and the slot the item box says for it.
	const CoopSession::CoopItem* heldElsewhere = nullptr;
	std::uint8_t heldElsewhereSlot = 0;
	// The cursor one of the panel's buttons called up: that button stays down.
	TacticalPanelAction cursor = TacticalPanelAction::None;
	// Stock's words for the bar at the top, for what the bar has to say.
	const wchar_t* (*turnWords)(CoopClientTurnBar bar, std::uint8_t team) = nullptr;
	// Whose face says that a click on it goes on with a move, and stock's word for it.
	TacticalEntityId goesOn{};
	const wchar_t* goesOnWord = nullptr;
	// The person the mouse is on in the world: a white frame round the face says who it is.
	TacticalEntityId underMouse{};
	// How far the others are with their turn; not valid: nothing was told yet.
	CoopSession::CoopTurnProgress progress{};
	// The game stands still for both players: stock's clock says so.
	bool paused = false;
	// Something lies over the battle, and stock shuts the panel's buttons off.
	bool covered = false;
};

struct CoopClientPanelPress
{
	TacticalPanelAction action = TacticalPanelAction::None;
	// Whose panel it is; invalid for a button of the whole team.
	TacticalEntityId merc{};
	// Whom it leads to: the arrows of the merc panel, and a row of the squad list.
	TacticalEntityId target{};
};

void PrepareCoopClientStockPanels(const CoopClientStockPanelsView& view) noexcept;
bool CoopClientStockPanelsStay() noexcept;
bool RenderCoopClientStockPanels() noexcept;
void RenderCoopClientStockPanelTips() noexcept;
void CloseCoopClientStockPanels() noexcept;
// Closed, and nothing of the panels or the mercs' records is left in stock's data: stock's
// laptop puts the campaign's own options, soldiers and packs there. The next Prepare takes
// the server's pages in again and lays the panels out anew.
void ReleaseCoopClientStockPanels() noexcept;
void CoopClientStockPanelsDirty() noexcept;
// The campaign's rules changed while no panel was up: the next one is laid out anew.
void CoopClientStockPanelsLayOutAgain() noexcept;

bool HandleCoopClientStockPanelsInput(const InputAtom& event, CoopClientPanelPress& press) noexcept;

// A stock panel is up now, and whether it is the merc panel.
bool CoopClientStockPanelsShown() noexcept;
bool CoopClientMercPanelShown() noexcept;
// The item on the cursor gets to the merc of the panel from where its holder stands. While
// it does not, stock hatches the whole panel and no pocket takes a click.
bool CoopClientMercPanelInReach() noexcept;
// Stock has no merc panel for this one: an escorted person, a vehicle, a robot without hands.
bool CoopClientMercPanelRefused(TacticalEntityId merc) noexcept;
// A merc's panel was asked for and is not on the screen: the inventory must not stay open.
bool CoopClientMercPanelMissing() noexcept;
// Below the world, but not on the radar: its clicks and drags are the client's own.
bool CoopClientStockPanelsAt(std::int32_t x, std::int32_t y) noexcept;
// The merc whose picture is there: a face (and its bars), the number of enemies the merc
// sees or a hand of the team panel, or the face of the merc panel.
enum class CoopClientPanelPart : std::uint8_t { Face, FirstHand, SecondHand, Enemies };
TacticalEntityId CoopClientStockPanelMercAt(std::int32_t x, std::int32_t y, CoopClientPanelPart& part) noexcept;
// The middle of that merc's face, and the End Turn button. For probes and the installed test.
bool CoopClientStockPanelMercPoint(TacticalEntityId merc, std::int32_t& x, std::int32_t& y) noexcept;
struct CoopClientPanelButton { std::int32_t left = 0, top = 0, right = 0, bottom = 0; bool enabled = false; };
bool CoopClientStockPanelButton(TacticalPanelAction action, CoopClientPanelButton& button) noexcept;
CoopClientPanelTurn CoopClientStockPanelsTurn() noexcept;

// Stock's squad list, which stands in the radar's place (Radar Screen.cpp): the squad button
// calls it up and sends it away; a click on a row comes back as a press of that button with
// the merc it leads to. The radar's drawing calls the second one instead of its own.
void ToggleCoopClientSquadList() noexcept;
void RenderCoopClientSquadList() noexcept;
bool CoopClientSquadListShown() noexcept;

// Where stock's keys lead (CoopClientPanelPlan.h); invalid when nowhere.
TacticalEntityId CoopClientStockPanelsNextSquad() noexcept;
TacticalEntityId CoopClientStockPanelsStep(TacticalEntityId from, bool forward, bool nextSquad) noexcept;
// The merc in a place of the team panel, counted from 0, also a teammate's.
TacticalEntityId CoopClientStockPanelsFace(std::size_t place) noexcept;
TacticalEntityId CoopClientStockPanelsSquadByKey(std::size_t key) noexcept;
// Stock's number of the merc's squad; negative for none.
std::int16_t CoopClientStockPanelsSquadOf(TacticalEntityId merc) noexcept;
// Ctrl with an arrow key: the merc and the one beside them exchange their places in this
// player's panel, and nowhere else. The second one puts a squad back in stock's order.
void MoveCoopClientStockPanelsFace(TacticalEntityId merc, bool right) noexcept;
void SortCoopClientStockPanelsFaces(std::int16_t squad) noexcept;

#endif
