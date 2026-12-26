#ifndef STRATEGIC_MAP_CHARACTER_HOST_H
#define STRATEGIC_MAP_CHARACTER_HOST_H

#include "types.h"

// Stock's character panel on the map (DrawCharacterInfo) in a program that only shows the
// game: the co-op client. It has no squads on the road to ask when somebody arrives, so
// while a host is bound that is asked of the host: the world minute, or 0 for a merc who
// goes nowhere. Nothing is ever bound in the game itself or on the server.

class TacticalActor;

using MapCharacterArrivalHost = UINT32 (*)( const TacticalActor& soldier );

inline MapCharacterArrivalHost gpMapCharacterArrivalHost = nullptr;

// Null takes it away again.
inline void BindMapCharacterArrivalHost( MapCharacterArrivalHost pHost ) { gpMapCharacterArrivalHost = pHost; }

inline UINT32 MapCharacterHostArrival( const TacticalActor& soldier )
{
	return gpMapCharacterArrivalHost ? gpMapCharacterArrivalHost( soldier ) : 0;
}

// Where the panel has its parts, as it was laid out last; only mapscreen.cpp knows (UI_CHARPANEL).
struct MapCharacterPlaces
{
	SGPRectangle Region, Face, HandItem;
	SGPPoint Previous, Next, Contract;
};
MapCharacterPlaces GetMapCharacterPlaces();

#endif
