#ifndef COOP_CLIENT_SPEECH_H
#define COOP_CLIENT_SPEECH_H

#include <Multiplayer/CoopBook.h>
#include <Multiplayer/CoopSpeech.h>

#include "CoopClientFaceMoves.h"
#include "types.h"

struct InputAtom;

// The client's side of the chapter Speech (Multiplayer/CoopSpeech.h): plays every line
// the server says once, with stock's voice, face box, text box and boxes over people, at
// stock's places, and ends it when the player has heard enough. The talk panel draws its
// own lines (FullEngineCoopClientTalkPanel); it gets them from here.

// Once a frame on every co-op screen, after ServeCoopClientBook.
void ServeCoopClientSpeech() noexcept;
// Draws the boxes; `map` is the strategic screen, else the tactical view. `acting` is the
// merc the player gives orders to now.
void RenderCoopClientSpeech(bool map, TacticalEntityId acting) noexcept;
// Takes a click on a box, Backspace and, where nothing else wants it, Esc. False: not
// for the speech.
bool HandleCoopClientSpeechInput(const InputAtom& event, bool escape) noexcept;
// Ends the line that is said here, for this player. True when there was one, also when it
// is too young to end yet, as in stock.
bool EndCoopClientLine() noexcept;
// Somebody answers this player alone, when nobody talks any more: Skyrider, about the way
// that is being plotted for him. False when it could not be said.
bool SayCoopClientLine(CoopSession::CoopSpokenLine line) noexcept;
// Takes the box over somebody away; a young one stays unless `force`. True when there was one.
bool EndCoopClientBox(bool force = false) noexcept;
// Somebody says something in a box now.
bool CoopClientBoxTalks() noexcept;
// The mouse is on a speech box: the plain arrow, and nothing under it.
bool OverCoopClientSpeech(std::int32_t x, std::int32_t y) noexcept;
// Where the boxes were drawn last, for the rain, which falls beside them: how many of `places`.
inline constexpr std::size_t CoopClientSpeechPlaces = 3;
std::size_t CoopClientSpeechBoxes(SGPRect (&places)[CoopClientSpeechPlaces]) noexcept;

// The talk panel's share.
struct CoopClientPanelSpeech
{
	// A line of the panel is said here, or is about to be.
	bool talking = false;
	// The words to show beside the panel, in stock's quote marks; null = none.
	const wchar_t* text = nullptr;
	// The person's face as the last line of the panel described it; family 0 = unknown.
	CoopSession::CoopSpokenFace face;
	TacticalEntityId speaker;
	CoopClientFaceMoves::Frames frames;
};
CoopClientPanelSpeech CoopClientPanelLine() noexcept;
bool CoopClientPanelTalks() noexcept;

// The shop's share (CoopClientShop.h): the dealer's line that is said here now.
struct CoopClientShopSpeech
{
	bool talking = false; // there is one
	bool talks = false;   // it is still being said, and
	bool pauses = false;  // the voice is silent for a moment
	// The words to show, in stock's quote marks; null = none.
	const wchar_t* text = nullptr;
};
CoopClientShopSpeech CoopClientShopLine() noexcept;

// Stock's mute button on a merc's panel: whether it is pressed, and the order for it.
bool CoopClientMercMuted(TacticalEntityId merc) noexcept;
bool SendCoopClientMercMute(TacticalEntityId merc, bool mute) noexcept;
// The merc talks to one of the team.
bool SendCoopClientTalkToTeammate(TacticalEntityId merc, TacticalEntityId teammate) noexcept;

// CoopClientBook.cpp: ending a line needs no answer in words.
bool TakeCoopClientSpeechAnswer(const CoopSession::CoopBookAnswer& answer);

// For read-only diagnostics.
struct CoopClientSpeechView
{
	std::uint32_t line = 0, box = 0;
	bool voice = false, faceShown = false, textShown = false, boxShown = false;
	std::size_t waiting = 0;
};
CoopClientSpeechView CaptureCoopClientSpeech() noexcept;

#endif
