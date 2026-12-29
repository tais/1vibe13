#ifndef JA2_COOP_LOBBY_SCREEN_H
#define JA2_COOP_LOBBY_SCREEN_H

#include "types.h"

// Hosting or joining a co-op campaign from the main menu (COOP_LOBBY_SCREEN), drawn as
// stock's join screen of the old multiplayer. Hosting starts the server as a program of
// its own, which keeps running when this one goes on as a client.
UINT32 CoopLobbyScreenInit( void );
UINT32 CoopLobbyScreenHandle( void );
UINT32 CoopLobbyScreenShutdown( void );

// Whether this program can start itself again as a client or a server.
BOOLEAN CoopLobbyPossible( void );
// The game was started for the lobby alone (--coop-menu): once, at the main menu.
BOOLEAN CoopLobbyWantedAtOnce( void );

#endif
