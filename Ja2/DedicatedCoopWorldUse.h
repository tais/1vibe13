#ifndef JA2_DEDICATED_COOP_WORLD_USE_H
#define JA2_DEDICATED_COOP_WORLD_USE_H

#include "types.h"

#include <Multiplayer/CoopBookServer.h>
#include <Multiplayer/CoopTacticalPreview.h>
#include <Multiplayer/CoopWorldUse.h>

class TacticalActor;
struct TAG_ITEM_POOL;

// The chapter WorldUse of the shared book on the server (Multiplayer/CoopWorldUse.h). What
// a merc may do, what it costs and what comes of it is asked of and done by stock's own
// functions. The boxes stock opens on the way stand on the page of whoever commands the
// merc, and nothing here waits for them.

void WriteDedicatedCoopWorldUse(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);

CoopSession::CoopBookAnswer UseDedicatedCoopPlace(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer RunDedicatedCoopSteal(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer TakeDedicatedCoopStolen(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer SearchDedicatedCoopTile(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer RunDedicatedCoopJump(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer RunDedicatedCoopFunction(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer AnswerDedicatedCoopParley(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer RunDedicatedCoopAid(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer PutDedicatedCoopAway(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer AskDedicatedCoopRange(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);

// Stock's functions that would open a box here leave the question behind instead: the
// thief holds somebody with more than one thing to take (StealItems; each row of `pockets`
// names a pocket of the victim's), and a merc spoke to somebody who can be captured
// (TacticalActorInteractions::startConversation).
void OfferDedicatedCoopStolenItems(TacticalActor& thief, TacticalActor& victim, const TAG_ITEM_POOL* pockets) noexcept;
void OfferDedicatedCoopParley(TacticalActor& merc, TacticalActor& target) noexcept;

// Whether a player agreed to this surgery (stock's ubLastRequesterSurgeryTargetID, which
// knows one player only).
bool DedicatedCoopSurgeryAgreed(const TacticalActor& medic, const TacticalActor& patient) noexcept;

// What stock's cursor shows before one of these: the tile the merc goes to and the points
// the walk and the action take. False: nothing there, or an ask of another kind.
bool PriceDedicatedCoopWorldUse(TacticalActor& merc, CoopSession::CoopPointerAsk ask, INT32 grid, INT32& from,
	INT32& cost);

#endif
