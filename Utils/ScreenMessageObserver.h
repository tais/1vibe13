#ifndef UTILS_SCREEN_MESSAGE_OBSERVER_H
#define UTILS_SCREEN_MESSAGE_OBSERVER_H

#include "types.h"

// Stock's short answers to whoever just clicked (MSG_UI_FEEDBACK, "not enough action
// points") are a box on this machine's screen and never a line of the history. While
// somebody listens they get the text and no box opens: the co-op server sends it to the
// player who gave the order. Null when nobody listens.
typedef void (*ScreenFeedbackObserver)( const CHAR16* pText );
void SetScreenFeedbackObserver( ScreenFeedbackObserver observer );
// How many lines the history has kept so far, to know whether stock wrote something.
UINT32 GetScreenMessageCount( void );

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
