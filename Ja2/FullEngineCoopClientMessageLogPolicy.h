#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MESSAGE_LOG_POLICY_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MESSAGE_LOG_POLICY_H

#include <Multiplayer/CoopMessageLog.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

// Which of the server's stock message lines, and of the client's own, go into
// stock's tactical message queue (Utils/message.cpp), and in what order. The
// queue itself does the rest: rows, gaps, one line a frame, age and place.
// Pure, so it is unit-tested without the renderer.

// Stock's MAX_AGE: an older line is not worth showing when the view opens.
inline constexpr std::uint64_t FullEngineCoopClientMessageLifetimeMs = 10000;
// The most rows stock's MAXIMUM_MESSAGES_IN_TACTICAL allows.
inline constexpr std::size_t FullEngineCoopClientMessageViewLines = 36;

// What stock's tactical lines show now, oldest first, for read-only diagnostics.
struct FullEngineCoopClientMessageView
{
	std::size_t count = 0;
	std::array<std::uint64_t, FullEngineCoopClientMessageViewLines> sequences{};
	std::array<CoopSession::CoopMessageLine, FullEngineCoopClientMessageViewLines> lines{};
};

// The client's own stock lines: what stock's tactical code writes with
// ScreenMsg for a click the client answers by itself, such as a refused
// map-edge exit (HandleCheckForExitArrowsInput's MSG_UI_FEEDBACK lines). They
// go into the same queue, in order of arrival with the server's lines. A local
// line has no server sequence (those start at 1).
inline constexpr std::uint64_t FullEngineCoopClientLocalMessageSequence = 0;

class FullEngineCoopClientLocalMessages
{
public:
	static constexpr std::size_t Capacity = 16;

	// Keeps the newest lines, oldest first; a full list drops its oldest. An
	// empty line is not kept: stock's queue shows none.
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
		++added_;
		return true;
	}
	std::size_t size() const noexcept { return count_; }
	std::uint64_t at(std::size_t index) const noexcept { return entries_[index].at; }
	const CoopSession::CoopMessageLine& line(std::size_t index) const noexcept { return entries_[index].line; }
	// Lines are numbered from 1 in the order they were added.
	std::uint64_t number(std::size_t index) const noexcept { return added_ - count_ + index + 1; }
	std::uint64_t lastNumber() const noexcept { return added_; }

private:
	struct Entry
	{
		std::uint64_t at = 0;
		CoopSession::CoopMessageLine line{};
	};
	std::array<Entry, Capacity> entries_{};
	std::size_t count_ = 0;
	std::uint64_t added_ = 0;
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

// Stock's MSG_DIALOG: what a person says.
inline constexpr std::uint8_t FullEngineCoopClientDialoguePriority = 1;

// Stock shows in tactical what ScreenMsg wrote while time was not compressed.
// What a person says stands only in the map screen's list, and in tactical in
// a box beside the face. The co-op client has no such box yet, so the words
// still stand among the lines, but not while the talk panel shows them.
inline bool FullEngineCoopClientLineInTactical(const CoopSession::CoopMessageLine& line, bool talking) noexcept
{
	if (line.route == CoopSession::CoopMessageRoute::TacticalAndMapList) return true;
	return line.route == CoopSession::CoopMessageRoute::MapList &&
		line.priority == FullEngineCoopClientDialoguePriority && !talking;
}

// Gives every line to stock's queue once, in order of arrival.
class FullEngineCoopClientMessageFeed
{
public:
	// The tactical view of a loaded sector opened: stock starts with empty lines
	// (EnterTacticalScreen). What arrived while the view was being made is
	// still new to the player; anything older is only in the map's list, and a
	// line given once is never given again. True when the same sector was only
	// away for a moment (the client asked the server for its state anew): the
	// lines still stand then, as if nothing had happened.
	bool open(const CoopSession::CoopMessageHistory& history, const FullEngineCoopClientLocalMessages& local,
		std::uint64_t world, std::uint64_t now) noexcept
	{
		const auto old = [now](std::uint64_t at) noexcept {
			return now > at && now - at >= FullEngineCoopClientMessageLifetimeMs;
		};
		const bool stands = world_ == world && session_ == history.sessionEpoch() && !old(closedAt_);
		world_ = world;
		// A client that began anew numbers its own lines from 1 again.
		if (number_ > local.lastNumber()) number_ = 0;
		follow(history);
		for (std::size_t index = 0; index < history.size() && old(history.at(index).receivedAt); ++index)
			given_ = (std::max)(given_, history.number(index));
		for (std::size_t index = 0; index < local.size() && old(local.at(index)); ++index)
			number_ = (std::max)(number_, local.number(index));
		return stands;
	}
	void close(std::uint64_t now) noexcept { closedAt_ = now; }

	// Calls show(line, sequence) for every line not given yet. On a tie the
	// client's own line is the newer. Returns how many were shown.
	template <typename Show>
	std::size_t feed(const CoopSession::CoopMessageHistory& history,
		const FullEngineCoopClientLocalMessages& local, bool talking, Show show) noexcept
	{
		follow(history);
		std::size_t server = 0, mine = 0, shown = 0;
		while (server < history.size() && history.number(server) <= given_) ++server;
		while (mine < local.size() && local.number(mine) <= number_) ++mine;
		while (server < history.size() || mine < local.size())
		{
			if (mine < local.size() &&
				(server == history.size() || local.at(mine) < history.at(server).receivedAt))
			{
				show(local.line(mine), FullEngineCoopClientLocalMessageSequence);
				number_ = local.number(mine++);
				++shown;
				continue;
			}
			given_ = history.number(server);
			const CoopSession::CoopMessageHistoryEntry& entry = history.at(server++);
			if (!FullEngineCoopClientLineInTactical(entry.line, talking)) continue;
			show(entry.line, entry.sequence);
			++shown;
		}
		return shown;
	}

private:
	void follow(const CoopSession::CoopMessageHistory& history) noexcept
	{
		// A new server session starts a new history, and so does a client that begins anew.
		if (history.sessionEpoch() != session_ || given_ > history.changes())
		{
			session_ = history.sessionEpoch();
			given_ = 0;
		}
		given_ = (std::max)(given_, history.oldNumber());
	}

	std::uint64_t session_ = 0, given_ = 0, number_ = 0;
	std::uint64_t world_ = 0, closedAt_ = 0;
};

// Stock's beep on the map screen, for each line ScreenMsg writes there. Lines
// that came before the map was open, or before this connection, do not beep.
class FullEngineCoopClientMapBeep
{
public:
	void close() noexcept { open_ = false; }
	bool observe(const CoopSession::CoopMessageHistory& history) noexcept
	{
		const std::uint64_t before = (std::max)(known_, history.oldNumber());
		const bool followed = open_ && history.sessionEpoch() == session_;
		open_ = true;
		session_ = history.sessionEpoch();
		known_ = history.changes();
		if (!followed) return false;
		for (std::size_t index = history.size(); index-- > 0 && history.number(index) > before;)
			if (history.at(index).line.route != CoopSession::CoopMessageRoute::MapList) return true;
		return false;
	}

private:
	bool open_ = false;
	std::uint64_t session_ = 0, known_ = 0;
};

#endif
