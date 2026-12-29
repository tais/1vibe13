#ifndef COOP_CLIENT_MAP_KEYS_H
#define COOP_CLIENT_MAP_KEYS_H

#include "english.h"

#include <cstdint>

// The keys of stock's map screen that work the team list and the character panel
// (GetMapKeyboardInput): F1 to F6 sort the list, Alt+A opens the assignment menu, C the
// contract menu, and a digit selects everybody in that squad, with Shift in the squads 11
// to 20. Insert and Delete show the level above or below. The Screen carries them out.
struct CoopClientMapKey
{
	enum class Does : std::uint8_t { Nothing, Sort, Assign, Contract, Squad, Up, Down };
	Does does = Does::Nothing;
	// The sort button from the left, or stock's squad from 0.
	std::uint8_t which = 0;
};

constexpr CoopClientMapKey CoopClientMapKeyOf(std::uint32_t key, bool alt) noexcept
{
	using Does = CoopClientMapKey::Does;
	if (key >= F1 && key <= F6) return {Does::Sort, static_cast<std::uint8_t>(key - F1)};
	if (key == 'a' && alt) return {Does::Assign, 0};
	if (key == 'c') return {Does::Contract, 0};
	if (key == INSERT) return {Does::Up, 0};
	if (key == DEL) return {Does::Down, 0};
	if (key >= '1' && key <= '9') return {Does::Squad, static_cast<std::uint8_t>(key - '1')};
	constexpr char Shifted[] = {'0', '!', '@', '#', '$', '%', '^', '&', '*', '(', ')'};
	for (std::uint8_t at = 0; at < sizeof(Shifted); ++at)
		if (key == static_cast<std::uint32_t>(Shifted[at])) return {Does::Squad, static_cast<std::uint8_t>(9 + at)};
	return {};
}

#endif
