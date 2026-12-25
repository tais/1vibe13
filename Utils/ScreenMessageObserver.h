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

#endif
