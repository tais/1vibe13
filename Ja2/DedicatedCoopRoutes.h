#ifndef DEDICATED_COOP_ROUTES_H
#define DEDICATED_COOP_ROUTES_H

#include <Multiplayer/CoopBookServer.h>
#include <Multiplayer/CoopCampaignGroups.h>
#include <Multiplayer/CoopRoutes.h>

#include <cstddef>
#include <vector>

// The server's side of the shared book's chapter Routes (Multiplayer/CoopRoutes.h),
// with stock's rules and functions on the strategic map, also over a loaded sector: a won
// one lets its squads go (DedicatedCoopMapOrders.h). Main thread.
void WriteDedicatedCoopRoutes(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);
void WriteDedicatedCoopTownsMilitia(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);

CoopSession::CoopBookAnswer RunDedicatedCoopRouteOrder(const CoopSession::CoopBookView& view,
	const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer RunDedicatedCoopSquadSplitOrder(const CoopSession::CoopBookView& view,
	const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer RunDedicatedCoopTownMilitiaOrder(const CoopSession::CoopBookView& view,
	const CoopSession::CoopBookOrder& order);

// Somebody's merc obeys them alone while they are here.
inline bool DedicatedCoopMercObeys(const CoopSession::CoopBookView& view, TacticalEntityId merc) noexcept
{
	return !view.ownedByOther(merc);
}
// A whole squad: not when everybody in it is another player's. One with mercs of both,
// or of nobody who is here, goes where either of them says.
template <class Members>
bool DedicatedCoopSquadObeys(const CoopSession::CoopBookView& view, const Members& members) noexcept
{
	bool any = false;
	for (const TacticalEntityId& merc : members)
	{
		if (DedicatedCoopMercObeys(view, merc)) return true;
		any = true;
	}
	return !any;
}
// The people of a squad or in a car, for the question above: the car itself, a member of its
// own group, is nobody's merc and says nothing about who may send it.
std::vector<TacticalEntityId> DedicatedCoopSquadMembers(const CoopSession::CoopCampaignGroups& groups, StrategicGroupId squad);

#endif
