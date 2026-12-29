#ifndef COOP_CLIENT_ATMOSPHERE_H
#define COOP_CLIENT_ATMOSPHERE_H

#include <cstddef>
#include <cstdint>

// The co-op client's songs, background and interface sounds, fades and loading pictures,
// made with stock's own functions from the server's page (Multiplayer/CoopAtmosphere.h)
// and the client's own screens. Without a sound card, or with the sound off, stock's
// sound functions do nothing, and so does this.

// Once a frame, on every screen: after the picture was drawn and before it is shown.
void ServiceCoopClientAtmosphere() noexcept;

// How many of stock's shades a flash of lightning makes the sector brighter now, for its
// picture (the server's light is the one without it). 0 without one.
std::uint8_t CoopClientLightningNow() noexcept;

// ---- Between the map and a sector (called by the co-op screen, which draws both) ------

struct CoopClientSceneInput
{
	// There is a connection and a campaign.
	bool campaign = false;
	// Without one: the client is getting it back.
	bool returning = false;
	// The map, or a page over it, is to be drawn now.
	bool map = false;
	// The server is in a sector, or on the way into one.
	bool entering = false;
	// The laptop's song belongs to the page that is open.
	bool laptop = false;
};
// Once a frame before anything is drawn: the last picture is still there then.
void AdvanceCoopClientScene(const CoopClientSceneInput& input) noexcept;
// The map was drawn in this frame.
void CoopClientMapShown() noexcept;
// One of stock's own pages, such as the options, has the screen in the map's place.
void CoopClientSceneCovered() noexcept;
// Stock's title picture, the zoom into the map, the picture that goes away or the
// sector's loading picture. False when the screen draws itself.
bool DrawCoopClientScene() noexcept;
// Takes the mouse pointer away while the map zooms or a sector fades, as stock does.
// False when it belongs on the screen.
bool HideCoopClientPointer() noexcept;
// A picture between the map and the sectors is up: status texts would only spoil it. Not
// when the connection stays away longer than such a way takes.
bool CoopClientSceneQuiet() noexcept;
// Loading a sector must wait until the zoom or the fade to it is over.
bool CoopClientSceneHoldsSectorLoad() noexcept;

// Around loading a sector: its picture with stock's bar, which stock's own loading
// functions move on.
void BeginCoopClientSectorLoad(std::int16_t x, std::int16_t y, std::int8_t z) noexcept;
void EndCoopClientSectorLoad() noexcept;
// One step of the loading; from and to are the bar's percentages for this step.
void CoopClientSectorLoadStep(unsigned from, unsigned to) noexcept;

// ---- Sounds that belong to a key, a click or an order ---------------------------------

// A character typed, or taken away.
void PlayCoopClientTyping(bool removing) noexcept;
// A button that acts on its press alone.
void PlayCoopClientClick() noexcept;
// Once a frame with the map's team list: the cell that glows under the mouse, -1 for
// none. Coming to another one clicks.
void CoopClientMapGlow(std::int32_t cell) noexcept;
// The merc's "OK" to an order in the sector.
void SayCoopClientOk(std::uint16_t profile, std::uint8_t bodyType, std::int32_t grid) noexcept;
// "Here" of a merc picked with the rubber band, a little quieter than one picked alone.
void SayCoopClientHere(std::uint16_t profile, std::uint8_t bodyType, std::int32_t grid) noexcept;
// On the map one of the squad answers.
void SayCoopClientOkOnMap(const std::uint16_t* profiles, std::size_t count) noexcept;

#endif
