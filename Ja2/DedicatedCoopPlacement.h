#ifndef DEDICATED_COOP_PLACEMENT_H
#define DEDICATED_COOP_PLACEMENT_H

#include <Multiplayer/CoopBookServer.h>

#include <cstdint>
#include <functional>
#include <vector>

// Stock's placement screen before a battle, on a dedicated server (Multiplayer/CoopPlacement.h).
// The sector is entered only once everybody is placed, so all of it happens while the prepared
// battle still holds the campaign: a server that stops keeps the battle, and the players place
// their mercs again. Everybody places their own; whoever stays away longer than usual has their
// mercs placed by the other player, or spread.
struct DedicatedCoopPlacementFrame
{
	std::uint64_t nowMilliseconds = 0;
	// The players who can see the screen now.
	std::vector<CoopSession::PeerIdentity> players;
	// The prepared battle whose mercs stock lets the players place, or 0; and whether it may be
	// entered: no scene and no box comes first.
	std::uint64_t battle = 0;
	bool mayEnter = false;
	// Who leads each of these mercs now, in the same order; nobody = the zero identity.
	std::function<std::vector<CoopSession::PeerIdentity>(const std::vector<TacticalEntityId>&)> leaders;
};

// Once a frame, before the campaign's own decisions. The battle to enter now with everybody
// where they were put, or 0. The caller tells how that went with EndDedicatedCoopPlacement.
std::uint64_t UpdateDedicatedCoopPlacement(const DedicatedCoopPlacementFrame& frame) noexcept;
void EndDedicatedCoopPlacement(bool entered) noexcept;
// Mercs are placed now: nothing else is decided about this battle.
bool DedicatedCoopPlacementActive() noexcept;
void ResetDedicatedCoopPlacement() noexcept;

// The rows of the shared book.
void WriteDedicatedCoopPlacement(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);
CoopSession::CoopBookAnswer OrderDedicatedCoopPlacement(const CoopSession::CoopBookView& view,
	const CoopSession::CoopBookOrder& order);

#endif
