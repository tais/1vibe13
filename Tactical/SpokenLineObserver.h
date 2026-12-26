#ifndef TACTICAL_SPOKEN_LINE_OBSERVER_H
#define TACTICAL_SPOKEN_LINE_OBSERVER_H

#include "types.h"

class TacticalActor;

// What everybody says, for a dedicated server: it has no speaker and no screen of its
// own, so its players hear and read it on theirs. The server times a line by the length
// of its voice files, or by its words when there are none. Nobody listens in any other
// game, and nothing here changes what is said.

#define SPOKEN_LINE_VOICES 3

struct SpokenLine
{
	UINT8 ubHandler;				// DIALOGUE_..._UI
	UINT8 ubProfile;
	TacticalActor* pSoldier;		// NULL for somebody who is not here
	const CHAR16* pText;
	UINT32 uiDuration;				// milliseconds, with stock's pause at the end
	const CHAR8* pVoices[ SPOKEN_LINE_VOICES ];	// the files, in order; NULL after the last
};

struct SpokenLineObserver
{
	void (*lineStarted)( const SpokenLine& line );
	// fCut: somebody broke it off (the speaker fell or left, the talk panel closed).
	void (*lineEnded)( BOOLEAN fCut );
	// A box with words over somebody (Civ Quotes.cpp), so much higher than their middle.
	void (*boxShown)( TacticalActor* pSpeaker, const CHAR16* pText, UINT32 uiDuration, UINT8 ubRaise );
	void (*boxEnded)( BOOLEAN fCut );
};

// The observer must stay alive until it is taken away with NULL.
void SetSpokenLineObserver( const SpokenLineObserver* pObserver );

// Stock's side (Faces.cpp, Dialogue Control.cpp, Civ Quotes.cpp).
// True on a dedicated server: a voice is noted instead of played.
BOOLEAN VoicesPlayElsewhere( void );
// Notes a voice file of the line that starts now, after forgetting the last line's when
// fFirst is set. Returns how long all of them take, or 0 when nobody knows.
UINT32 NoteVoiceElsewhere( const CHAR8* zSoundFile, BOOLEAN fFirst );
void SpokenLineStarted( UINT8 ubHandler, INT32 iFaceIndex, UINT8 ubProfile, TacticalActor* pSoldier, const CHAR16* pText, UINT32 uiDuration );
void SpokenLineEnded( INT32 iFaceIndex, BOOLEAN fCut );
void SpokenBoxShown( TacticalActor* pSpeaker, const CHAR16* pText, UINT32 uiDuration, UINT8 ubRaise );
void SpokenBoxEnded( BOOLEAN fCut );

#endif
