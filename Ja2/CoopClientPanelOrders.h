#ifndef COOP_CLIENT_PANEL_ORDERS_H
#define COOP_CLIENT_PANEL_ORDERS_H

#include "CoopClientStockPanels.h"
#include "FullEngineCoopClientController.h"

#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>
#include <Multiplayer/CoopTacticalProtocol.h>

// What a button of stock's panels does on the co-op client. Selecting is done here, a merc
// the host names (CoopClientPanelPress::target); an order to the server comes back as
// `request`; the rest the screen does as for its key.
enum class CoopClientPanelOrder : std::uint8_t
{
	None,       // nothing: the button is of a merc who is not selected any more, or the
	            // merc cannot do it now
	Request,
	EndTurn,
	Map,
	Options,
	Pause,
	Look,       // the three cursors of the panel: up, or down again
	Talk,
	Hand,
	ViewLevel,
	Mute,
	SquadList,  // it comes in the radar's place, or goes
	Selected,   // another merc is selected now: the camera goes there, as with stock's Space
	Picked,     // the same, but the camera stays
	Pack,       // the backpack down or up, with Shift everybody's
	Zipper      // its zipper open or shut
};

struct CoopClientPanelAnswer
{
	CoopClientPanelOrder order = CoopClientPanelOrder::None;
	FullEngineCoopClientIntentRequest request;
};

// Stock's PgUp and PgDn, and the arrows of the merc panel: one stance up or down.
bool CoopClientSteppedStance(TacticalStance current, bool up, CoopSession::TacticalIntentStance& stance) noexcept;

CoopClientPanelAnswer DispatchCoopClientPanelPress(FullEngineCoopClientController& controller,
	const FullEngineCoopClientControllerView& view, const CoopClientPanelPress& press) noexcept;

// Stock's right-click on a hand of the team panel (TMClickFirstHandInvCallback): what the
// selected merc holds in one hand goes to the other.
FullEngineCoopClientIntentRequest SwapCoopClientHands(FullEngineCoopClientController& controller,
	const FullEngineCoopClientControllerView& view) noexcept;

// Stock's click on the face of a merc who stopped on the way: they go on to that tile.
FullEngineCoopClientIntentRequest GoOnCoopClientMerc(FullEngineCoopClientController& controller,
	const FullEngineCoopClientControllerView& view, std::int32_t grid, std::uint16_t movementMode) noexcept;

#endif
