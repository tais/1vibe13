#ifndef __SOLDIER_TOOLTIPS_H
#define __SOLDIER_TOOLTIPS_H

#include "types.h"

class TacticalActor;

#define TOOLTIP_TEXT_SIZE 4096
// The room the text is put together in; the tooltip shows its first TOOLTIP_TEXT_SIZE characters.
#define TOOLTIP_WORK_SIZE ( TOOLTIP_TEXT_SIZE * sizeof( CHAR16 ) )

// The tooltip under the mouse with Alt held (Interface.cpp, DrawSelectedUIAboveGuy).
void SoldierTooltip( TacticalActor* pSoldier );

// Its words: what the selected merc can make out about a person. The target tells the
// range. FALSE: stock shows nothing. A co-op server writes them for a player's merc; it
// leaves out the AI's plans (fAiInfo), which are for whoever debugs the AI.
BOOLEAN WriteSoldierTooltip( TacticalActor* pSoldier, TacticalActor* selectedSoldier, TacticalActor* targetSoldier,
	INT32 usSoldierGridNo, BOOLEAN fAiInfo, CHAR16 (&pStrInfo)[ TOOLTIP_WORK_SIZE ] );

// Draws these words in stock's box beside the mouse.
void DrawSoldierTooltip( const CHAR16* pStrInfo );

#endif
