#ifndef JA2_SAVE_LOAD_SCREEN_HOST_H
#define JA2_SAVE_LOAD_SCREEN_HOST_H

#include "SaveLoadGame.h"

// The saved games are not on this computer (a co-op client's lie with the server): what
// the save and load screen shows and does with them is asked here. Null in every other
// game.
struct SaveLoadScreenHost
{
	// Fills the header of the game in that place. FALSE: the place is empty.
	BOOLEAN (*header)( INT32 iSlot, SAVED_GAME_HEADER *pSaveGameHeader );
	// When that game was saved, in local time, for the note under the mouse.
	void (*savedAt)( INT32 iSlot, SYSTEMTIME *pTime );
	// The same for the game as it is now: the line the player is about to save.
	void (*current)( SAVED_GAME_HEADER *pSaveGameHeader );
	void (*save)( INT32 iSlot, const CHAR16 *pDescription );
	void (*load)( INT32 iSlot );
};
extern const SaveLoadScreenHost *gSaveLoadScreenHost;

#endif
