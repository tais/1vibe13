#ifndef COOP_CLIENT_MAP_PEOPLE_H
#define COOP_CLIENT_MAP_PEOPLE_H

#include "FullEngineCoopClientMapTeam.h"

#include <Multiplayer/CoopMapCharacter.h>

#include <cstddef>
#include <cstdint>
#include <vector>

class TacticalActor;

// The team as stock's map screen finds it, while the co-op client shows the strategic map:
// a real soldier for everybody on the team list, in stock's own list (gCharactersList) with
// stock's selection (bSelectedInfoChar, fSelectedListOfMercsForMapScreen), so that stock's
// own code can draw the character panel, the inventory and more of any of them.
//
// They are copies. Nobody may change them: send an order and wait for the server's word.
// The things a merc carries are complete for this player's own mercs only.
struct CoopClientMapPeopleView
{
	const CoopSession::CoopCampaignTeam* team = nullptr;
	const FullEngineCoopClientMapTeam* list = nullptr;
	std::uint32_t worldSeconds = 0;
	// What the chapter MapCharacter says, for a test without a session; else null.
	const std::vector<CoopSession::CoopMapCharacter>* characters = nullptr;
};

// Once a frame while the map shows. True when anything stock could draw changed: somebody's
// record, the minute, or who is selected.
bool ShowCoopClientMapPeople(const CoopClientMapPeopleView& view) noexcept;
// The map is gone, or another screen wants the soldiers' places: nothing of it stays.
void CloseCoopClientMapPeople() noexcept;
bool CoopClientMapPeopleShown() noexcept;

TacticalActor* CoopClientMapPerson(TacticalEntityId merc) noexcept;
// What the chapter MapCharacter says of a merc, or null.
const CoopSession::CoopMapCharacter* CoopClientMapCharacterOf(TacticalEntityId merc) noexcept;
// Whether this player may give the merc an order that names several at once.
bool CoopClientMapMine(TacticalEntityId merc) noexcept;

#endif
