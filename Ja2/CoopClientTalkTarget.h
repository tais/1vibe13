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

// Whoever can be captured talks about giving up (TacticalActorConditions::canBeCaptured);
// the server knows the rest of that rule.
inline bool CoopClientMayGiveUp(const TacticalActorSnapshot& actor) noexcept
{
	return (actor.team == ENEMY_TEAM || actor.team == CREATURE_TEAM) && !CoopClientHasName(actor) &&
		actor.presentation.bodyType <= REGFEMALE;
}

// Nobody is stopped on their way for a talk, except in a battle.
inline bool CoopClientWalksBy(const TacticalActorSnapshot& actor, bool inCombat) noexcept
{
	return !inCombat && actor.animation < NUMANIMATIONSTATES &&
		(gAnimControl[actor.animation].uiFlags & ANIM_MOVING) != 0;
}

// The Talk button's cursor works on one of the team as well, the merc themselves included:
// they say what they think. The robot neither talks nor listens.
inline bool CoopClientTeammateTalks(const TacticalActorSnapshot& merc, const TacticalActorSnapshot& other, bool inCombat) noexcept
{
	return merc.presentation.bodyType != ROBOTNOWEAPON && other.presentation.bodyType != ROBOTNOWEAPON &&
		other.team == merc.team && other.active && other.inSector && other.life > 0 && CoopClientHasName(other) &&
		!CoopClientWalksBy(other, inCombat);
}

#endif
