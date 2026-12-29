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
//
// Stock's map opens over a loaded sector too (m), and there stock's places belong to the
// sector's soldiers, whom the battle's picture goes on changing. The map's people then have
// soldiers of their own and take the places only on their stage, CoopClientMapStage.
struct CoopClientMapPeopleView
{
	const CoopSession::CoopCampaignTeam* team = nullptr;
	const FullEngineCoopClientMapTeam* list = nullptr;
	std::uint32_t worldSeconds = 0;
	// What the chapter MapCharacter says, for a test without a session; else null.
	const std::vector<CoopSession::CoopMapCharacter>* characters = nullptr;
	// The map stands over a loaded sector.
	bool overSector = false;
};

// Once a frame while the map shows. True when anything stock could draw changed: somebody's
// record, the minute, or who is selected.
bool ShowCoopClientMapPeople(const CoopClientMapPeopleView& view) noexcept;
// The map is gone, or another screen wants the soldiers' places: nothing of it stays.
void CloseCoopClientMapPeople() noexcept;
// New soldiers of a loaded sector come: whoever has their places goes. The people of a map
// over that sector have none of them.
void CoopClientMapPeopleMakeRoom() noexcept;

// While one of these lives stock's code finds the map's people: around everything that draws
// the map or reads its input. Off it, over a loaded sector, it finds the sector's. With no
// sector loaded the people have the places as long as they are shown, and this does nothing.
class CoopClientMapStage
{
public:
	CoopClientMapStage() noexcept;
	~CoopClientMapStage();
	CoopClientMapStage(const CoopClientMapStage&) = delete;
	CoopClientMapStage& operator=(const CoopClientMapStage&) = delete;
};

bool CoopClientMapPeopleShown() noexcept;

// Off the stage these are only who they are: what they carry is on the sector's soldiers.
TacticalActor* CoopClientMapPerson(TacticalEntityId merc) noexcept;
// What the chapter MapCharacter says of a merc, or null.
const CoopSession::CoopMapCharacter* CoopClientMapCharacterOf(TacticalEntityId merc) noexcept;
// Whether this player may give the merc an order that names several at once.
bool CoopClientMapMine(TacticalEntityId merc) noexcept;
// The same, with the car this one is and what they teach or learn.
FullEngineCoopClientMapTeam::About CoopClientMapAbout(TacticalEntityId merc) noexcept;

#endif
