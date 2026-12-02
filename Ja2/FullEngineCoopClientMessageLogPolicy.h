#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MESSAGE_LOG_POLICY_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MESSAGE_LOG_POLICY_H

#include <Multiplayer/CoopMessageLog.h>

#include <array>
#include <cstddef>
#include <cstdint>

// The server's stock message lines the co-op client's tactical view shows
// (10.6), the way stock's tactical scroll shows its own: the lines received in
// the last ten seconds (stock's MAX_AGE), at most six (stock's default
// MAXIMUM_MESSAGES_IN_TACTICAL), oldest first so the newest is drawn lowest.
// Pure, so it is unit-tested without the renderer.
inline constexpr std::size_t FullEngineCoopClientMessageViewLines = 6;
inline constexpr std::uint64_t FullEngineCoopClientMessageLifetimeMs = 10000;

struct FullEngineCoopClientMessageView
{
	std::size_t count = 0;
	std::array<std::uint64_t, FullEngineCoopClientMessageViewLines> sequences{};
	std::array<CoopSession::CoopMessageLine, FullEngineCoopClientMessageViewLines> lines{};
};

inline FullEngineCoopClientMessageView SelectFullEngineCoopClientMessageView(
	const CoopSession::CoopMessageHistory& history, std::uint64_t now) noexcept
{
	FullEngineCoopClientMessageView view;
	std::size_t first = history.size();
	while (first > 0 && history.size() - first < FullEngineCoopClientMessageViewLines)
	{
		const CoopSession::CoopMessageHistoryEntry& entry = history.at(first - 1);
		// Lines arrive in order: the first one too old ends the view.
		if (now > entry.receivedAt && now - entry.receivedAt >= FullEngineCoopClientMessageLifetimeMs) break;
		--first;
	}
	for (std::size_t index = first; index < history.size(); ++index)
	{
		view.sequences[view.count] = history.at(index).sequence;
		view.lines[view.count] = history.at(index).line;
		++view.count;
	}
	return view;
}

#endif
