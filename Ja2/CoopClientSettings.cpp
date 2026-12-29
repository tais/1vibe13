#include "CoopClientSettings.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>

namespace
{
// Stock's name for it (GameSettings.cpp).
constexpr const char* Settings = "Ja2_Settings.ini";
constexpr const char* Copy = "player-options.ini";
constexpr std::uintmax_t LargestSettings = 256 * 1024;

// The whole file goes over, or what was there stays.
bool CopySettings(const std::filesystem::path& from, const std::filesystem::path& to) noexcept
{
	try
	{
		std::error_code error;
		if (!std::filesystem::is_regular_file(std::filesystem::symlink_status(from, error)) || error) return false;
		const std::uintmax_t size = std::filesystem::file_size(from, error);
		if (error || !size || size > LargestSettings) return false;
		std::string bytes;
		{
			std::ifstream input(from, std::ios::binary);
			bytes.assign(std::istreambuf_iterator<char>(input), {});
			if (!input || bytes.size() != size) return false;
		}
		std::filesystem::path fresh = to;
		fresh += ".new";
		{
			std::ofstream output(fresh, std::ios::binary | std::ios::trunc);
			output << bytes;
			output.close();
			if (!output) return false;
		}
		std::filesystem::rename(fresh, to, error);
		if (!error) return true;
		std::filesystem::remove(fresh, error);
	}
	catch (...) {}
	return false;
}

// The game's file system asks for no letter case; the computer's may.
std::filesystem::path GameSettingsFile(const std::filesystem::path& profile)
{
	const auto same = [](const std::string& name) {
		const std::string wanted = Settings;
		return name.size() == wanted.size() && std::equal(name.begin(), name.end(), wanted.begin(), [](char left, char right) {
			return std::tolower(static_cast<unsigned char>(left)) == std::tolower(static_cast<unsigned char>(right)); });
	};
	std::error_code error;
	for (std::filesystem::directory_iterator at(profile, error), end; !error && at != end; at.increment(error))
		if (same(at->path().filename().u8string())) return at->path();
	return profile / Settings;
}
}

bool RestoreCoopClientSettings(const std::filesystem::path& stateRoot, const std::filesystem::path& profile) noexcept
{
	try { return CopySettings(stateRoot / Copy, profile / Settings); }
	catch (...) { return false; }
}

bool BeginCoopClientSettings(const std::filesystem::path& stateRoot, const std::filesystem::path& profile) noexcept
{
	try
	{
		std::error_code error;
		return !std::filesystem::exists(stateRoot / Copy, error) && !error && KeepCoopClientSettings(stateRoot, profile);
	}
	catch (...) { return false; }
}

bool KeepCoopClientSettings(const std::filesystem::path& stateRoot, const std::filesystem::path& profile) noexcept
{
	try { return CopySettings(GameSettingsFile(profile), stateRoot / Copy); }
	catch (...) { return false; }
}
