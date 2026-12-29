#ifndef JA2_COOP_CLIENT_PAGES_H
#define JA2_COOP_CLIENT_PAGES_H

#include <cstdint>

struct InputAtom;
namespace CoopSession { struct CoopCampaignStatus; }

// Stock's own pages around the game on the co-op client: the options, the help, the saved
// games and the chat box, each run by stock's own screen handler over the map or the
// battle. A player's switches are their own and stay on their computer; what changes the
// campaign, and every save, is an order to the server (chapters Saves, Chat, Players and
// Options of the shared book). The question whether to go back to an older save is shown
// here too.
enum class CoopClientPage : std::uint8_t { Options, SaveGame, LoadGame, Chat, Help };

// Once a frame, after the server's records came in and before any other input is read.
// `tell` shows one line the way stock does. True: a page has the screen and the input, and
// nothing else may draw or read either in this frame.
bool ServeCoopClientPages(bool battle, void (*tell)(const wchar_t* text)) noexcept;
bool CoopClientPageOpen() noexcept;
// Whether a click or a key may open one now. The chat needs no more than a session.
bool CoopClientPageAllowed(CoopClientPage page) noexcept;
// Something of the campaign has the players' attention first: a question, also one about a
// vehicle, or a battle on the map. No page and no laptop opens over it, and an open one closes.
bool CoopClientPlayerWanted(const CoopSession::CoopCampaignStatus& status) noexcept;
// It has the screen from the next frame on.
bool OpenCoopClientPage(CoopClientPage page, bool battle) noexcept;
// Stock's keys for these pages; true when the key was one of them.
bool TakeCoopClientPageKey(const InputAtom& event, bool battle) noexcept;
// A key for one of the switches everybody shares (CoopSharedOptions.h): asks the server for
// the other way. The server tells everybody who changed it.
void ToggleCoopClientSharedOption(std::uint8_t option) noexcept;
// The window is being closed. True: this player runs the server and is asked first whether
// it stops too; the game ends with the answer. Closing it once more ends it at once.
bool AskCoopHostBeforeClosing() noexcept;
// The client ends: nothing of stock's stays behind.
void CloseCoopClientPages() noexcept;

#endif
