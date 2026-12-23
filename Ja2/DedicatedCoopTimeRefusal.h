#ifndef JA2_DEDICATED_COOP_TIME_REFUSAL_H
#define JA2_DEDICATED_COOP_TIME_REFUSAL_H

#include "Map Screen Interface Bottom.h"
#include "Creature Spreading.h"
#include <Multiplayer/CoopCampaignTime.h>

// Why stock keeps time from running (TellPlayerWhyHeCantCompressTime), asked
// once AllowedToTimeCompress has refused. Only the
// reasons that can stand on a map without a loaded sector: its timed bombs and
// its hostile civilians and bloodcats need one. The others (an event's pause
// lock, somebody talking) pass by themselves, and stock says nothing then.
inline CoopSession::CoopCampaignTimeOutcome DedicatedCoopTimeRefusal() noexcept
{
	using Outcome = CoopSession::CoopCampaignTimeOutcome;
	if (!AnyUsableRealMercenariesOnTeam()) return Outcome::NoUsableMercs;
	if (PlayerGroupIsInACreatureInfestedMine()) return Outcome::InfestedMine;
	return Outcome::NativeBlocked;
}

#endif
