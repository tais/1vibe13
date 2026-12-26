#ifndef JA2_COOP_PROCESS_FLOW_H
#define JA2_COOP_PROCESS_FLOW_H

#include <string>
#include <vector>

// Which program comes after this one (sgp/ProcessRelaunch): the lobby in the main menu
// starts a client, a client goes back to the menu or comes back to a server that started
// again, and a server that goes back to an older save resumes it.

// The lobby or the client decided: end the game loop and go on with these arguments.
void GoOnWithProcess(std::vector<std::string> arguments) noexcept;
// Client: the server starts again (an older save); wait for it and join once more.
void ComeBackToCoopServer() noexcept;
bool ComingBackToCoopServer() noexcept;
// Client: the server said that it is about to do so, or that it is not after all. A
// connection that fails now is no reason to end.
void ExpectCoopServerAgain(bool expected) noexcept;

// The player closed the window: neither the menu nor another game comes after this one.
void EndCoopProcessForGood() noexcept;

// Last thing in main, after everything is closed. True when another process took over
// and this one just ends; where the system can do it, it does not come back at all.
// `otherwise` is why it ended when that is not co-op's own reason.
bool GoOnInNewProcess(int exitStatus, const char* otherwise = nullptr) noexcept;

// Server, every frame: the host's own game asks it to stop (Ja2/CoopLobby.h).
bool CoopHostAsksToStop() noexcept;

// Why the last co-op game ended, for the lobby to show once. Empty without a reason.
std::wstring TakeCoopLastWords() noexcept;

#endif
