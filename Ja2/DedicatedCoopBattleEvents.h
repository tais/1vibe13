#ifndef DEDICATED_COOP_BATTLE_EVENTS_H
#define DEDICATED_COOP_BATTLE_EVENTS_H

#include <Multiplayer/CoopBookServer.h>

// The server's side of the battle events (Multiplayer/CoopBattleEvents.h): takes notes of
// what stock shows and sounds from here on, until it is told to stop.
void BindDedicatedCoopBattleEvents() noexcept;
void UnbindDedicatedCoopBattleEvents() noexcept;

// The chapter BattleEvents for one player.
void WriteDedicatedCoopBattleEvents(const CoopSession::CoopBookView& view, CoopSession::CoopBookPublisher& book);

#endif
