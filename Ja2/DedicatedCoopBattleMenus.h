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
// An assignment of the map (DedicatedCoopAssignmentKind) for a merc in the loaded sector,
// with the pose stock gives them for it.
CoopSession::CoopBookAnswer ApplyDedicatedCoopSectorAssignment(TacticalActor& merc, std::uint8_t kind, std::uint8_t parameter);
// Whoever got other work in the loaded sector stops there and takes that pose.
void ShowDedicatedCoopSectorWork(TacticalActor& merc);

#endif
