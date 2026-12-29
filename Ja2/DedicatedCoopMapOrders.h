#ifndef JA2_DEDICATED_COOP_MAP_ORDERS_H
#define JA2_DEDICATED_COOP_MAP_ORDERS_H

#include "DedicatedCoopAssignment.h"
#include "DedicatedCoopContract.h"
#include "DedicatedCoopTravel.h"

#include <Multiplayer/CoopBookServer.h>
#include <Multiplayer/CoopCampaignAction.h>

#include <cstdint>
#include <vector>

class TacticalActor;

// Stock's map screen gives its orders over a loaded sector too: whoever is somewhere else
// takes them as ever, and in a won sector so does whoever stands in it. An order that takes
// somebody out of the loaded sector waits until nothing in it is half done; the frame loop
// carries it out then, there or on the map, whichever comes first.

enum class DedicatedCoopMapMerc : std::uint8_t
{
	Elsewhere, // no sector is loaded, or the merc is not in it
	Here,      // in the loaded sector, which is won
	Fighting,  // in the loaded sector, which is not won
	Others     // in the loaded sector, where the other player leads them
};
DedicatedCoopMapMerc DedicatedCoopMapMercNow(const CoopSession::CoopBookView& view, const TacticalActor& merc);
// Why an order does not reach Fighting or Others. Work is judged by
// MayAssignInDedicatedCoopSector, which also calls somebody back from it in a battle.
CoopSession::CoopBookAnswer DedicatedCoopMapMercRefusal(const CoopSession::CoopBookView& view, DedicatedCoopMapMerc where,
	const TacticalActor& merc);

// A merc's plain work and their sleep, as the map gives them with and without a loaded
// sector. When the sector is what stands in the way, `refusal` has the words for it.
// `clicked` is ApplyDedicatedCoopAssignment's.
DedicatedCoopAssignmentCode AssignDedicatedCoopMapMerc(const CoopSession::CoopBookView& view, const TacticalEntityId& identity,
	std::uint8_t kind, std::uint8_t parameter, CoopSession::CoopBookAnswer& refusal, bool clicked = true);

// The campaign's own orders about one merc (assignment and sleep, contract, dismissal)
// while a sector is loaded.
CoopSession::CoopCampaignActionNativeResult RunDedicatedCoopMapActionOverSector(const CoopSession::CoopBookView& view,
	const CoopSession::CoopCampaignActionRequest& request);

// Whether a merc of the players would still hold the loaded sector without these.
bool DedicatedCoopSectorHeldWithout(const std::vector<TacticalEntityId>& leaving);

// Out of the loaded sector: squads who set out on their way over the map, or a merc who
// leaves the team. One at a time; false while another one waits.
bool AcceptDedicatedCoopMapDeparture(const std::vector<StrategicGroupId>& squads, const std::vector<DedicatedCoopTravelSector>& steps);
bool AcceptDedicatedCoopMapDeparture(TacticalEntityId merc, DedicatedCoopLeavingGear gear, bool unasked);
bool DedicatedCoopMapDepartureWaits() noexcept;
// Whether everybody has to go back to the map for it: nobody would be left in the sector.
bool DedicatedCoopMapDepartureNeedsMap() noexcept;
// Carries it out now. Null when it was done, else why it was not, for the log; it is over
// either way.
const char* RunDedicatedCoopMapDeparture() noexcept;
void DropDedicatedCoopMapDeparture() noexcept;

#endif
