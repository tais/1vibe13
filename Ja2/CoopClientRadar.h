#ifndef JA2_COOP_CLIENT_RADAR_H
#define JA2_COOP_CLIENT_RADAR_H

#include <cstdint>

// Stock's radar (TileEngine/Radar Screen.cpp) in the co-op client's tactical
// view, and the mouse and keys that belong to it and to the overhead map.

class TacticalWorldSnapshot;
struct FullEngineCoopClientPresentationView;
struct InputAtom;

// Every tactical frame, over the panel.
void RenderCoopClientRadar(const TacticalWorldSnapshot& snapshot) noexcept;
// Whether the radar is at this point of the screen.
bool CoopClientRadarAt(std::int32_t x, std::int32_t y) noexcept;
// Stock's NightTime by the server's clock.
bool CoopClientNight() noexcept;
// Every frame before the input: the view follows a mouse held down on the
// radar. Blocked: something else holds the mouse.
void RefreshCoopClientRadar(const FullEngineCoopClientPresentationView& view, bool blocked) noexcept;
// True when the event was the radar's or the overhead map's. Those keep the
// keys while the map is open; Alt+X and every release of a key pass on.
bool HandleCoopClientRadarInput(const InputAtom& event, const FullEngineCoopClientPresentationView& view,
	bool blocked) noexcept;

#endif
