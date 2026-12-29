#ifndef COOP_CLIENT_MERC_PICKS_H
#define COOP_CLIENT_MERC_PICKS_H

#include "CoopClientStockPanels.h"

#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>

#include <cstdint>

struct InputAtom;

// Stock's ways from one merc to another on the tactical screen (HandleLocateSelectMerc and
// the keys of Turn Based Input.cpp): a click on a face or on the number of enemies somebody
// sees, Space and Shift+Space, 1 to 0, F1 to F10, Ctrl with an arrow key, Alt+Shift+T, the
// mouse wheel. Who is meant the panels' host knows (CoopClientStockPanels.h); here the merc
// is selected, pointed at, or both. Nothing of this is an order to the server.
struct CoopClientMercPickView
{
	const TacticalWorldSnapshot* snapshot = nullptr;
	std::uint64_t world = 0;
	TacticalEntityId selected{};
};
// What this file asks the screen to do.
struct CoopClientMercPickHands
{
	// False: this player does not lead that merc.
	bool (*select)(TacticalEntityId merc) = nullptr;
	// Stock's line about the squad that is shown now.
	void (*squadShown)(std::int16_t squad) = nullptr;
	void (*someoneElses)(TacticalEntityId merc) = nullptr;
};
void AttachCoopClientMercPicks(const CoopClientMercPickHands& hands) noexcept;

// True when the key was one of these.
bool HandleCoopClientMercKey(const InputAtom& event, const CoopClientMercPickView& view) noexcept;
// Stock's wheel over the world: the merc before, or the next one.
void StepCoopClientMerc(const CoopClientMercPickView& view, bool forward) noexcept;
// A click with the left button on a picture of the panel. False: on none of these.
bool ClickCoopClientMerc(const CoopClientMercPickView& view, TacticalEntityId merc, CoopClientPanelPart part, bool alt) noexcept;

#endif
