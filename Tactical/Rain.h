#ifndef ___RAIN_H___
#define ___RAIN_H___

#include "types.h"

BOOLEAN IsItAllowedToRenderRain();
void RenderRain();
// For a co-op client: the weather and the light the server says, a clock that runs, and the
// boxes over the picture where no drop falls. WEATHER_FORECAST_NORMAL shows none.
void RenderRainFor( UINT8 ubWeather, UINT8 ubLightLevel, UINT32 uiClock, const SGPRect *pDry = NULL, UINT32 uiDry = 0 );
void ResetRain();
void RainClipVideoOverlay();

#endif
