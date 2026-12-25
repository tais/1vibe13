#ifndef JA2_COOP_LOBBY_FOLDERS_H
#define JA2_COOP_LOBBY_FOLDERS_H

#include "CoopLobby.h"

#include <filesystem>
#include <string>

// Where the lobby keeps its things: this user's own folder for the game's settings.
struct CoopLobbyFolders
{
	std::filesystem::path base;
	std::filesystem::path server;
	std::filesystem::path player;

	std::filesystem::path settings() const { return base / "coop-lobby.txt"; }
	std::filesystem::path lastWords() const { return base / "coop-last-words.txt"; }
	std::filesystem::path serverLog() const { return base / "coop-server.log"; }
	std::filesystem::path olderServerLog() const { return base / "coop-server-older.log"; }
};
// Makes them, closed to other users, when they are not there. False when that cannot be.
bool OpenCoopLobbyFolders(CoopLobbyFolders& folders, CoopLobbySettings& settings) noexcept;

// UTF-8 to the game's own text and back.
std::wstring CoopTextFromUtf8(const std::string& text);
std::string CoopTextToUtf8(const std::wstring& text);

#endif
