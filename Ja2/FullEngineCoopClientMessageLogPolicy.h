#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MESSAGE_LOG_POLICY_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MESSAGE_LOG_POLICY_H

#include <Multiplayer/CoopMessageLog.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>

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

// The client's own stock lines: what stock's tactical code writes with
// ScreenMsg for a click the client answers by itself, such as a refused
// map-edge exit (HandleCheckForExitArrowsInput's MSG_UI_FEEDBACK lines). They
// share the server's lane, age and limit, ordered with its lines by this
// client's clock. A local line has no server sequence (those start at 1).
inline constexpr std::uint64_t FullEngineCoopClientLocalMessageSequence = 0;

class FullEngineCoopClientLocalMessages
{
public:
	// Keeps the newest lines, oldest first; a full list drops its oldest. An
	// empty line is not kept: the lane draws none.
	bool add(const CoopSession::CoopMessageLine& line, std::uint64_t now) noexcept
	{
		if (line.length == 0 || line.length > CoopSession::CoopMessageLogLineUnits) return false;
		if (count_ == entries_.size())
		{
			for (std::size_t index = 1; index < count_; ++index) entries_[index - 1] = entries_[index];
			--count_;
		}
		entries_[count_].at = now;
		entries_[count_].line = line;
		++count_;
		return true;
	}
	std::size_t size() const noexcept { return count_; }
	std::uint64_t at(std::size_t index) const noexcept { return entries_[index].at; }
	const CoopSession::CoopMessageLine& line(std::size_t index) const noexcept { return entries_[index].line; }

private:
	struct Entry
	{
		std::uint64_t at = 0;
		CoopSession::CoopMessageLine line{};
	};
	std::array<Entry, FullEngineCoopClientMessageViewLines> entries_{};
	std::size_t count_ = 0;
};

// Stock's wide text as one line in a stock colour and priority; a line break
// becomes a space, a unit beyond UTF-16's first plane '?', and the rest is cut
// at the line's width.
inline CoopSession::CoopMessageLine FullEngineCoopClientLocalLine(
	const wchar_t* text, std::uint8_t color, std::uint8_t priority) noexcept
{
	CoopSession::CoopMessageLine line;
	line.color = color;
	line.priority = priority;
	for (const wchar_t* at = text; at != nullptr && *at != L'\0' && line.length < line.text.size(); ++at)
	{
		const auto unit = static_cast<std::uint32_t>(*at);
		line.text[line.length++] = static_cast<std::uint16_t>(unit == L'\n' ? u' ' : unit < 0x10000 ? unit : u'?');
	}
	return line;
}

inline FullEngineCoopClientMessageView SelectFullEngineCoopClientMessageView(
	const CoopSession::CoopMessageHistory& history, const FullEngineCoopClientLocalMessages& local,
	std::uint64_t now) noexcept
{
	const auto fresh = [now](std::uint64_t at) noexcept {
		return !(now > at && now - at >= FullEngineCoopClientMessageLifetimeMs);
	};
	// The newest lines of both lists, newest first: the later arrival first
	// (the client's own on a tie), until six or the next one is too old. Each
	// list arrives in order, so its first line too old ends it.
	std::array<std::pair<bool, std::size_t>, FullEngineCoopClientMessageViewLines> picked{};
	std::size_t count = 0;
	std::size_t server = history.size();
	std::size_t mine = local.size();
	while (count < picked.size())
	{
		const bool serverFresh = server > 0 && fresh(history.at(server - 1).receivedAt);
		const bool mineFresh = mine > 0 && fresh(local.at(mine - 1));
		if (!serverFresh && !mineFresh) break;
		if (mineFresh && (!serverFresh || local.at(mine - 1) >= history.at(server - 1).receivedAt))
			picked[count++] = {true, --mine};
		else
			picked[count++] = {false, --server};
	}
	FullEngineCoopClientMessageView view;
	for (std::size_t index = count; index-- > 0;)
	{
		const bool isLocal = picked[index].first;
		const std::size_t at = picked[index].second;
		view.sequences[view.count] = isLocal ? FullEngineCoopClientLocalMessageSequence : history.at(at).sequence;
		view.lines[view.count] = isLocal ? local.line(at) : history.at(at).line;
		++view.count;
	}
	return view;
}

inline FullEngineCoopClientMessageView SelectFullEngineCoopClientMessageView(
	const CoopSession::CoopMessageHistory& history, std::uint64_t now) noexcept
{
	return SelectFullEngineCoopClientMessageView(history, FullEngineCoopClientLocalMessages{}, now);
}

#endif
