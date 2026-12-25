#ifndef COOP_CLIENT_TALK_TARGET_H
#define COOP_CLIENT_TALK_TARGET_H

#include "Animation Control.h"
#include "Animation Data.h"
#include "Overhead Types.h"
#include "Soldier Profile Constants.h"
#include "soldier profile type.h"

#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>

// Whom a merc can talk to: what stock's IsValidTalkableNPC asks about a person, answered
// from the actors the server shows. An actor without a name has NO_PROFILE, not 0: that is
// a merc's number like any other.

inline bool CoopClientHasName(const TacticalActorSnapshot& actor) noexcept
{
	return actor.profile < NUM_PROFILES && actor.profile != NO_PROFILE;
}

// Townspeople and militia without a name of their own say one line in a box
// (GetCivType's grown-ups and children).
inline bool CoopClientSaysALine(const TacticalActorSnapshot& actor) noexcept
{
	if (CoopClientHasName(actor) || (actor.team != CIV_TEAM && actor.team != MILITIA_TEAM)) return false;
	switch (actor.presentation.bodyType)
	{
		case REGMALE: case BIGMALE: case STOCKYMALE: case REGFEMALE: case FATCIV: case MANCIV: case MINICIV:
		case DRESSCIV: case CRIPPLECIV: case HATKIDCIV: case KIDCIV: return true;
		default: return false;
	}
}

// Nobody is stopped on their way for a talk, except in a battle.
inline bool CoopClientWalksBy(const TacticalActorSnapshot& actor, bool inCombat) noexcept
{
	return !inCombat && actor.animation < NUMANIMATIONSTATES &&
		(gAnimControl[actor.animation].uiFlags & ANIM_MOVING) != 0;
}

#endif
