#ifndef JA2_COOP_CLIENT_SETTINGS_H
#define JA2_COOP_CLIENT_SETTINGS_H

#include <filesystem>

// A player's own options (stock's Ja2_Settings.ini: volumes, subtitles, tree tops...)
// from one evening to the next. The client's game folder begins empty at every start, so
// a copy lies beside it in the client's state folder.

// Before the game reads its files. Without a copy stock's own defaults hold.
bool RestoreCoopClientSettings(const std::filesystem::path& stateRoot, const std::filesystem::path& profile) noexcept;
// The first evening from the main menu: a player begins with the options they have in their
// own games. False when they have a copy already, or no options.
bool BeginCoopClientSettings(const std::filesystem::path& stateRoot, const std::filesystem::path& profile) noexcept;
// After the player left the options.
bool KeepCoopClientSettings(const std::filesystem::path& stateRoot, const std::filesystem::path& profile) noexcept;

#endif
