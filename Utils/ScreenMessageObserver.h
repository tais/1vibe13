#ifndef UTILS_SCREEN_MESSAGE_OBSERVER_H
#define UTILS_SCREEN_MESSAGE_OBSERVER_H

#include "types.h"

// Every line the stock message history keeps (the map screen's list), after
// stock's own filters and colour change and before wrapping. The dedicated
// co-op server replicates them to its players. Null when nobody listens.
typedef void (*ScreenMessageObserver)( UINT16 usColor, UINT8 ubPriority, const CHAR16* pText );
void SetScreenMessageObserver( ScreenMessageObserver observer );

#endif
