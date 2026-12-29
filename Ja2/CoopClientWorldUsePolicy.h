#ifndef COOP_CLIENT_WORLD_USE_POLICY_H
#define COOP_CLIENT_WORLD_USE_POLICY_H

#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>

#include <cstdint>
#include <string>

// The part of these clicks that needs neither the screen nor the server, for the tests.

// A line of stock's with a name (%s) and up to two numbers (%d or %i, as the line has them).
inline std::wstring CoopClientFillWords(const wchar_t* format, const std::wstring& name, unsigned first = 0, unsigned second = 0)
{
	std::wstring text;
	if (!format) return text;
	unsigned numbers = 0;
	for (const wchar_t* at = format; *at; ++at)
	{
		if (*at != L'%' || !at[1])
		{
			text.push_back(*at);
			continue;
		}
		switch (*++at)
		{
			case L'%': text.push_back(L'%'); break;
			case L's': text += name; break;
			case L'd':
			case L'i': text += std::to_wstring(numbers++ ? second : first); break;
			default: text.push_back(L'%'); text.push_back(*at); break;
		}
	}
	return text;
}

// Which jump of stock's the mouse could mean (MayJumpTo): over somebody who lies between
// the merc and a tile two away, or with Shift and Alt held over anything low, two or three
// tiles in a straight line. The server says whether it is possible.
enum class CoopClientJump : std::uint8_t { None, OverPerson, Held };

inline CoopClientJump CoopClientJumpMeant(const TacticalWorldSnapshot& world, const TacticalActorSnapshot& merc,
	std::int32_t tile, std::int8_t level, bool held) noexcept
{
	const std::int32_t columns = world.dimensions().columns;
	if (columns <= 0 || tile < 0 || level != merc.level || tile == merc.grid) return CoopClientJump::None;
	const std::int32_t across = tile % columns - merc.grid % columns, down = tile / columns - merc.grid / columns;
	if (across != 0 && down != 0) return CoopClientJump::None;
	const std::int32_t away = across + down < 0 ? -(across + down) : across + down;
	if (away < 2 || away > 3) return CoopClientJump::None;
	if (held) return CoopClientJump::Held;
	if (away != 2) return CoopClientJump::None;
	const std::int32_t between = (tile + merc.grid) / 2;
	for (const TacticalActorSnapshot& other : world.actors())
		if (other.grid == between && other.level == merc.level && other.active && other.inSector && other.life > 0 &&
			other.id != merc.id && other.stance == TacticalStance::Prone) return CoopClientJump::OverPerson;
	return CoopClientJump::None;
}

// Stock's mouse over a bystander right beside the merc offers in turn to change places and
// to talk, each for a second (ValidQuickExchangePosition). `since`: when it came there.
constexpr bool CoopClientOffersExchange(std::uint64_t now, std::uint64_t since) noexcept
{
	return now < since || (now - since) / 1000 % 2 == 0;
}

#endif
