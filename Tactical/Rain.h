#ifndef ___RAIN_H___
#define ___RAIN_H___

BOOLEAN IsItAllowedToRenderRain();
void RenderRain();
// For a co-op client: the weather and the light the server says, and a clock that runs.
// WEATHER_FORECAST_NORMAL shows none.
void RenderRainFor( UINT8 ubWeather, UINT8 ubLightLevel, UINT32 uiClock );
void ResetRain();
void RainClipVideoOverlay();

#endif
