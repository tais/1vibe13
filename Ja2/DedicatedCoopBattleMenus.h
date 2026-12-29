#ifndef DEDICATED_COOP_BATTLE_MENUS_H
#define DEDICATED_COOP_BATTLE_MENUS_H

#include <Multiplayer/CoopBattleMenus.h>
#include <Multiplayer/CoopBookServer.h>

class TacticalActor;

// The server's side of the chapter BattleMenus (Multiplayer/CoopBattleMenus.h).
void WriteDedicatedCoopBattleMenus(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);
CoopSession::CoopBookAnswer RunDedicatedCoopPersonLook(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);
CoopSession::CoopBookAnswer RunDedicatedCoopSectorAssign(const CoopSession::CoopBookView& view, const CoopSession::CoopBookOrder& order);

// What stock's menus would show for this merc now, as PopupMovementMenu, PopupDoorOpenMenu
// and the stance arrows ask it.
CoopSession::CoopBattleMenuMerc CaptureDedicatedCoopBattleMenus(TacticalActor& merc);
// Stock's words with Alt over a person, as this merc makes them out; empty when stock
// shows none. Never of somebody the team does not see.
std::wstring DedicatedCoopPersonText(TacticalActor& merc, TacticalActor& person);
// Why nobody may give a merc of the loaded sector other work now; nullptr when they may.
// The assignment's own rules come after it. `kind` is a DedicatedCoopAssignmentKind, or
// 0 for the work of the whole menu (DedicatedCoopAssignments).
const wchar_t* DedicatedCoopSectorAssignRefusal(const CoopSession::CoopBookView& view, TacticalActor& merc, std::uint8_t kind) noexcept;
// The same, and whether this player may: for their own mercs, and for whoever works on
// something, who is nobody's to command. Else `refusal` has the words.
bool MayAssignInDedicatedCoopSector(const CoopSession::CoopBookView& view, TacticalActor& merc, std::uint8_t kind,
	CoopSession::CoopBookAnswer& refusal);
// Whose merc it is, for a player who may not give them an order.
CoopSession::CoopBookAnswer RefuseOthersDedicatedCoopMerc(const CoopSession::CoopBookView& view, const TacticalActor& merc);
// A merc in the loaded sector has got other work: they stop where they are and take the
// pose stock gives them for it. Stock works from the tile the merc arrived at and so moves
// them back to it; here they begin where they stand. Nothing happens to somebody who does
// not stand there.
void ShowDedicatedCoopSectorAssignment(TacticalActor& merc);
// An assignment of the map (DedicatedCoopAssignmentKind) for a merc in the loaded sector,
// with the pose stock gives them for it.
CoopSession::CoopBookAnswer ApplyDedicatedCoopSectorAssignment(TacticalActor& merc, std::uint8_t kind, std::uint8_t parameter);

#endif
