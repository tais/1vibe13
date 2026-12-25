#ifndef JA2_DEDICATED_COOP_SQUAD_ORDERS_H
#define JA2_DEDICATED_COOP_SQUAD_ORDERS_H

#include <Multiplayer/CoopBookServer.h>
#include <Multiplayer/CoopSquadOrders.h>

class DedicatedCoopTacticalHost;

// The chapter SquadOrders of the shared book on the server (Multiplayer/CoopSquadOrders.h).
// Every merc of a group gets the command their own order would give them, checked the same
// way (DedicatedCoopTacticalHost::orderOneOfMany); the rest is stock's own functions.

// The runtime lends its tactical host for as long as pages are written or an order runs.
class DedicatedCoopSquadHostLease
{
public:
	explicit DedicatedCoopSquadHostLease(DedicatedCoopTacticalHost& host) noexcept;
	~DedicatedCoopSquadHostLease();
	DedicatedCoopSquadHostLease(const DedicatedCoopSquadHostLease&) = delete;
	DedicatedCoopSquadHostLease& operator=(const DedicatedCoopSquadHostLease&) = delete;
};

void WriteDedicatedCoopSquadOrders(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);

CoopSession::CoopBookAnswer RunDedicatedCoopGroupOrder(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer RunDedicatedCoopExchange(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer AskDedicatedCoopMilitia(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer RunDedicatedCoopMilitia(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer RunDedicatedCoopTurnMode(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer RunDedicatedCoopPlayerPause(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer RunDedicatedCoopEndTurnQuietly(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);

#endif
