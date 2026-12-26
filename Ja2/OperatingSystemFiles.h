#ifndef JA2_OPERATING_SYSTEM_FILES_H
#define JA2_OPERATING_SYSTEM_FILES_H

#include <cstddef>
#include <string>

// Finder, Explorer and KDE's Dolphin write these by themselves into a folder
// somebody opens. They are no part of the game or of a campaign. Other names
// with a leading dot (".45 ACP") are. Any case; `name` is the last part of the
// path.
inline bool IsOperatingSystemFileName(const std::string& name) noexcept
{
	const auto same = [&name](const char* expected) noexcept
	{
		std::size_t index = 0;
		for (; index < name.size() && expected[index]; ++index)
		{
			const char value = name[index];
			const char lower = value >= 'A' && value <= 'Z'
				? static_cast<char>(value - 'A' + 'a') : value;
			if (lower != expected[index]) return false;
		}
		return index == name.size() && !expected[index];
	};
	return same(".ds_store") || same("thumbs.db") || same("desktop.ini") ||
		same(".directory") ||
		(name.size() >= 2 && name[0] == '.' && name[1] == '_');
}

#endif
