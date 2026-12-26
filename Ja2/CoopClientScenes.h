#ifndef COOP_CLIENT_SCENES_H
#define COOP_CLIENT_SCENES_H

#include <Multiplayer/CoopScenes.h>

#include <array>
#include <cstdint>

// What stock stops the game for and shows on the whole screen (Multiplayer/CoopScenes.h):
// a Meanwhile with its people, the ending with its film and credits, the brothel's smile.
// Every client plays it by itself; the server only hears when this player is through.

// Stock's own words, which only the screen may look up.
struct CoopClientSceneWords
{
	std::array<const wchar_t*, 6> talk{};     // zTalkMenuStrings
	const wchar_t* done = nullptr;            // zDialogActions[DIALOG_DONE]
	const wchar_t* question = nullptr;        // TacticalStr[YESNOLIE_STR]
	const wchar_t* yes = nullptr;
	const wchar_t* no = nullptr;
	const wchar_t* lie = nullptr;
};

// Once a frame from the co-op screens, beside ServeCoopClientBook: reads the pages and
// decides whether something begins.
void WatchCoopClientScenes(const CoopClientSceneWords& words) noexcept;
// First thing in a client's frame. True: a scene has the whole screen and drew this frame.
bool CoopClientSceneFrame() noexcept;
bool CoopClientSceneShown() noexcept;
// Film and credits have no pointer, as in stock.
bool CoopClientSceneHidesCursor() noexcept;

// A helicopter that has just brought mercs to this world: once, and never one from
// before this player came in (Ja2/CoopClientLanding.h shows it).
bool TakeCoopClientLanding(std::uint64_t worldGeneration, CoopSession::CoopLanding& landing) noexcept;

// What the campaign's Meanwhile box is about.
enum class CoopClientSceneBox : std::uint8_t
{
	// The scene cannot be shown: the box tells about it, as before.
	Text,
	// Nothing yet: whether it can be shown is known in a moment.
	Wait,
	// Stock's "Meanwhile....." with OK and SKIP.
	Ask,
	// This player saw it; another one still looks.
	OthersWatch,
	// Only this machine cannot show it: the text, and its answer is this player's alone.
	Broken
};
CoopClientSceneBox CoopClientSceneBoxFor(std::uint64_t meanwhile) noexcept;
// OK on that box. False when the click did nothing.
bool PlayCoopClientScene() noexcept;
void LeaveCoopClientScene() noexcept;

#endif
