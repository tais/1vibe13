#ifndef SGP_PROCESS_RELAUNCH_H
#define SGP_PROCESS_RELAUNCH_H

#include <string>
#include <vector>

// Ends this program and starts it again with other arguments. The game cannot give up a
// campaign, a profile or its files and take others in one process, so the co-op lobby, a
// server that goes back to an older save and its clients all begin afresh this way.
namespace ProcessRelaunch
{
// First thing in main, before the working folder changes. Without it nothing here works.
void Remember(int argc, char* const* argv) noexcept;
bool Possible() noexcept;
// This very program, as a full path (UTF-8).
const std::string& Program() noexcept;
// What it was started with, without the program itself.
const std::vector<std::string>& Arguments() noexcept;

// Last thing in main, after everything is closed: gives this process to the same program
// with these arguments. On Windows a new process takes over and this returns true: then
// just end. False when it cannot be done.
bool Run(const std::vector<std::string>& arguments) noexcept;
}

#endif
