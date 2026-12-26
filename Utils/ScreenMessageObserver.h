#ifndef UTILS_SCREEN_MESSAGE_OBSERVER_H
#define UTILS_SCREEN_MESSAGE_OBSERVER_H

#include "types.h"

// Every line the stock message history keeps (the map screen's list), after
// stock's own filters and colour change and before wrapping. The dedicated
// co-op server replicates them to its players. Null when nobody listens.
typedef void (*ScreenMessageObserver)( UINT16 usColor, UINT8 ubPriority, const CHAR16* pText );
void SetScreenMessageObserver( ScreenMessageObserver observer );

// For the listener only: how the line it hears now got there. Written to the
// history alone (what a person says, which tactical shows in a box); by
// ScreenMsg, which beeps on the map screen; or by ScreenMsg while time is not
// compressed, when the tactical lines show it too.
#define SCREEN_MESSAGE_MAP_LIST					0
#define SCREEN_MESSAGE_MAP_LIST_BEEP			1
#define SCREEN_MESSAGE_TACTICAL_AND_MAP_LIST	2
UINT8 GetScreenMessageRoute( void );

#endif
