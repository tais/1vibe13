#include "SpokenLineObserver.h"

#include "FileMan.h"
#include "VoiceFileLength.h"

#include <string.h>
#include <vector>

extern BOOLEAN gfDedicatedServer;

namespace
{
const SpokenLineObserver* gpObserver = NULL;
CHAR8 gzVoices[ SPOKEN_LINE_VOICES ][ 64 ];
UINT8 gubVoices = 0;
UINT32 guiVoicesDuration = 0;
BOOLEAN gfVoiceLengthUnknown = FALSE;
INT32 giSpokenFace = -1;

// The game's longest voice files take some hundred kilobytes.
const UINT32 VOICE_FILE_LIMIT = 8 * 1024 * 1024;

UINT32 VoiceMilliseconds( const CHAR8* zSoundFile )
{
	const HWFILE hFile = FileOpen( const_cast<STR>( zSoundFile ), FILE_ACCESS_READ | FILE_OPEN_EXISTING, FALSE );
	if ( !hFile ) return( 0 );
	UINT32 uiDuration = 0;
	const UINT32 uiSize = FileGetSize( hFile );
	if ( uiSize > 0 && uiSize <= VOICE_FILE_LIMIT )
	{
		std::vector<UINT8> bytes( uiSize );
		UINT32 uiRead = 0;
		if ( FileRead( hFile, bytes.data(), uiSize, &uiRead ) && uiRead == uiSize )
			uiDuration = VoiceFileMilliseconds( bytes.data(), bytes.size() );
	}
	FileClose( hFile );
	return( uiDuration );
}
}

void SetSpokenLineObserver( const SpokenLineObserver* pObserver )
{
	gpObserver = pObserver;
	giSpokenFace = -1;
}

BOOLEAN VoicesPlayElsewhere( void )
{
	return( gfDedicatedServer );
}

UINT32 NoteVoiceElsewhere( const CHAR8* zSoundFile, BOOLEAN fFirst )
{
	if ( fFirst )
	{
		gubVoices = 0;
		guiVoicesDuration = 0;
		gfVoiceLengthUnknown = FALSE;
	}
	if ( zSoundFile && zSoundFile[ 0 ] && gubVoices < SPOKEN_LINE_VOICES && strlen( zSoundFile ) < sizeof( gzVoices[ 0 ] ) &&
		FileExists( const_cast<STR>( zSoundFile ) ) )
	{
		memcpy( gzVoices[ gubVoices ], zSoundFile, strlen( zSoundFile ) + 1 );
		++gubVoices;
		const UINT32 uiDuration = VoiceMilliseconds( zSoundFile );
		if ( uiDuration && guiVoicesDuration + uiDuration <= LongestVoiceMilliseconds ) guiVoicesDuration += uiDuration;
		else gfVoiceLengthUnknown = TRUE;
	}
	return( gfVoiceLengthUnknown ? 0 : guiVoicesDuration );
}

void SpokenLineStarted( UINT8 ubHandler, INT32 iFaceIndex, UINT8 ubProfile, TacticalActor* pSoldier, const CHAR16* pText, UINT32 uiDuration )
{
	if ( !gpObserver || !gpObserver->lineStarted || !pText ) return;
	giSpokenFace = iFaceIndex;
	SpokenLine line = { ubHandler, ubProfile, pSoldier, pText, uiDuration, {} };
	for ( UINT8 ubVoice = 0; ubVoice < gubVoices; ++ubVoice ) line.pVoices[ ubVoice ] = gzVoices[ ubVoice ];
	gpObserver->lineStarted( line );
}

void SpokenLineEnded( INT32 iFaceIndex, BOOLEAN fCut )
{
	if ( iFaceIndex == -1 || iFaceIndex != giSpokenFace ) return;
	giSpokenFace = -1;
	if ( gpObserver && gpObserver->lineEnded ) gpObserver->lineEnded( fCut );
}

void SpokenBoxShown( TacticalActor* pSpeaker, const CHAR16* pText, UINT32 uiDuration, UINT8 ubRaise )
{
	if ( gpObserver && gpObserver->boxShown && pSpeaker && pText ) gpObserver->boxShown( pSpeaker, pText, uiDuration, ubRaise );
}

void SpokenBoxEnded( BOOLEAN fCut )
{
	if ( gpObserver && gpObserver->boxEnded ) gpObserver->boxEnded( fCut );
}
