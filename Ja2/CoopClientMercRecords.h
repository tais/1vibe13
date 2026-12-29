#ifndef COOP_CLIENT_MERC_RECORDS_H
#define COOP_CLIENT_MERC_RECORDS_H

#include <Engine/Adapters/JA2/TacticalEntity.h>
#include <Multiplayer/CoopBook.h>
#include <Multiplayer/CoopCampaignRules.h>
#include <Multiplayer/CoopMercSheet.h>

#include <cstdint>
#include <memory>

class TacticalActor;

// The team's mercs as the server told them (Multiplayer/CoopMercSheet.h), and the way
// they get into the soldiers stock's own code draws.
//
// For a screen that shows a merc:
//   - in a sector, take the soldier from the repository as stock does: the numbers, the
//     skills and real OBJECTTYPEs in every slot are already in it.
//   - elsewhere (the map), CoopClientMercSheet(id) and CoopClientMercItems(id) are the
//     records, and BuildCoopItem (CoopItemRecords.h) makes an object of any of them.
//   - never change what you find there. It is a copy; send an order and wait for the page.
//
// The client's soldiers are made anew with every picture of the battle the server sends.
// What a merc wears here, the face that is loaded and a running flash go from the old
// soldier to the new one, so an OBJECTTYPE keeps its address until that very item changes.
class CoopClientMercRecords
{
public:
	using Page = const CoopSession::CoopBookPage* (*)(CoopSession::CoopBookChapter chapter, std::uint8_t number);

	CoopClientMercRecords();
	~CoopClientMercRecords();
	CoopClientMercRecords(const CoopClientMercRecords&) = delete;
	CoopClientMercRecords& operator=(const CoopClientMercRecords&) = delete;

	// Takes in what is new and puts it on at once. With no book at all (a broken line)
	// everything stays as it is. True when something changed.
	bool take(Page page);
	// The records of a merc of the team, or null.
	const CoopSession::CoopMercSheet* sheet(TacticalEntityId merc) const noexcept;
	const CoopSession::CoopMercItems* items(TacticalEntityId merc) const noexcept;

	// Around every exchange of the soldiers: before it, and after it whether it worked.
	void undress() noexcept;
	void dress() noexcept;
	// The face of a merc in the sector, loaded when it is not; -1 when there is none.
	std::int32_t face(TacticalEntityId merc) noexcept;
	// Another session, or the end: every item, pack and face is released.
	void clear() noexcept;

private:
	struct Entry;
	struct State;
	const Entry* find(TacticalEntityId merc) const noexcept;
	std::unique_ptr<State> state_;
};

// The one of this client, served once a frame by the panels' host.
CoopClientMercRecords& GetCoopClientMercRecords();
bool SynchronizeCoopClientMercRecords() noexcept;
// Everything is released, and the same pages are news to the next Synchronize. For a screen
// that fills stock's soldiers and its list of the packs' contents with things of its own.
void ForgetCoopClientMercRecords() noexcept;
const CoopSession::CoopMercSheet* CoopClientMercSheet(TacticalEntityId merc) noexcept;
const CoopSession::CoopMercItems* CoopClientMercItems(TacticalEntityId merc) noexcept;

// Stock's options as this campaign has them. False when they are the ones in force: the
// host lays the panels out anew after a change, for the inventory and the squad size
// decide where everything is.
bool ApplyCoopCampaignRules(const CoopSession::CoopCampaignRules& rules) noexcept;

#endif
