#ifndef MULTIPLAYER_COOP_MESSAGE_LOG_H
#define MULTIPLAYER_COOP_MESSAGE_LOG_H

#include "CoopSessionProtocol.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace CoopSession
{
// The stock message history on the authority: the lines the map screen's
// message list keeps after stock's own filters (interrupts, special hits and
// stat loss, drinks, repairs, arrivals; never debug lines or the immediate
// feedback popups). Replicated to every campaign-ready peer as the newest
// lines with consecutive sequence numbers. Like the other observations it is a
// full replacement that coalesces under backpressure: a peer merges windows by
// sequence, so only a burst larger than the window loses its oldest lines
// (counted as missed), and none is reordered or repeated. The window is larger
// than what a volley, a grenade in a crowd or a whole enemy turn writes at once.
// On the wire a line takes only as much room as its text.
inline constexpr const char* CoopMessageLogMessageName = "coop.message.log";
inline constexpr std::size_t CoopMessageLogLines = 48;
inline constexpr std::size_t CoopMessageLogLineUnits = 240;
inline constexpr std::size_t CoopMessageLogHeaderSize = 32;
// Colour, priority, route and the number of text units before each text.
inline constexpr std::size_t CoopMessageLogLineHeaderSize = 4;
inline constexpr std::size_t MaximumCoopMessageLogWireSize =
	CoopMessageLogHeaderSize + CoopMessageLogLines * (CoopMessageLogLineHeaderSize + CoopMessageLogLineUnits * 2);
// Stock priorities run from MSG_INTERFACE (0) to MSG_CHAT (12).
inline constexpr std::uint8_t MaximumCoopMessagePriority = 12;

// How stock got the line. ScreenMsg writes it to the map screen's list with a
// beep and, unless time is compressed, to the tactical lines. MapScreenMessage
// alone writes it to the list only, in silence: what a person says, which
// tactical shows in a box of its own.
enum class CoopMessageRoute : std::uint8_t { MapList = 0, MapListWithBeep = 1, TacticalAndMapList = 2 };
inline constexpr std::uint8_t MaximumCoopMessageRoute = 2;

struct CoopMessageLine
{
	// Stock font colour index (FONT_MCOLOR_*), after stock's own adjustment.
	std::uint8_t color = 0;
	std::uint8_t priority = 0;
	CoopMessageRoute route = CoopMessageRoute::TacticalAndMapList;
	std::uint16_t length = 0;
	std::array<std::uint16_t, CoopMessageLogLineUnits> text{};
};

struct CoopMessageLog
{
	std::uint64_t sessionEpoch = 0;
	std::uint64_t revision = 0;
	// Sequence of lines[0]: the window holds firstSequence ..
	// firstSequence + count - 1. Zero exactly when no line was sent yet.
	std::uint64_t firstSequence = 0;
	std::uint8_t count = 0;
	std::array<CoopMessageLine, CoopMessageLogLines> lines{};
};
using CoopMessageLogBytes = std::array<std::uint8_t, MaximumCoopMessageLogWireSize>;

inline bool SameCoopMessageLine(const CoopMessageLine& a, const CoopMessageLine& b) noexcept
{
	return a.color == b.color && a.priority == b.priority && a.route == b.route && a.length == b.length &&
		a.text == b.text;
}

inline bool ValidCoopMessageLine(const CoopMessageLine& line) noexcept
{
	if (!line.length || line.length > CoopMessageLogLineUnits || line.priority > MaximumCoopMessagePriority ||
		static_cast<std::uint8_t>(line.route) > MaximumCoopMessageRoute)
		return false;
	for (std::size_t i = 0; i < line.length; ++i) if (!line.text[i]) return false;
	for (std::size_t i = line.length; i < line.text.size(); ++i) if (line.text[i]) return false;
	return true;
}

inline bool ValidCoopMessageLog(const CoopMessageLog& value) noexcept
{
	if (!value.sessionEpoch || !value.revision || value.count > CoopMessageLogLines ||
		(value.count == 0) != (value.firstSequence == 0) ||
		(value.count && value.firstSequence > UINT64_MAX - value.count))
		return false;
	for (std::size_t i = 0; i < CoopMessageLogLines; ++i)
		if (i < value.count ? !ValidCoopMessageLine(value.lines[i])
			: !SameCoopMessageLine(value.lines[i], CoopMessageLine{}))
			return false;
	return true;
}

inline bool SameCoopMessageLogContent(const CoopMessageLog& a, const CoopMessageLog& b) noexcept
{
	if (a.firstSequence != b.firstSequence || a.count != b.count) return false;
	for (std::size_t i = 0; i < a.count && i < CoopMessageLogLines; ++i)
		if (!SameCoopMessageLine(a.lines[i], b.lines[i])) return false;
	return true;
}

// Writes the first size bytes of output; nothing changes for a log that cannot
// be sent.
inline bool EncodeCoopMessageLog(const CoopMessageLog& value, CoopMessageLogBytes& output, std::size_t& size) noexcept
{
	if (!ValidCoopMessageLog(value)) return false;
	const auto put = [&](std::size_t at, std::uint64_t number, unsigned count) {
		for (unsigned i = 0; i < count; ++i) output[at + i] = static_cast<std::uint8_t>(number >> (8 * i));
	};
	output[0] = 'J'; output[1] = '2'; output[2] = 'M'; output[3] = 'L';
	put(4, CurrentProtocolVersion, 2);
	output[6] = 2; output[7] = value.count;
	put(8, value.sessionEpoch, 8); put(16, value.revision, 8); put(24, value.firstSequence, 8);
	std::size_t at = CoopMessageLogHeaderSize;
	for (std::size_t line = 0; line < value.count; ++line)
	{
		const CoopMessageLine& source = value.lines[line];
		output[at] = source.color; output[at + 1] = source.priority;
		output[at + 2] = static_cast<std::uint8_t>(source.route);
		output[at + 3] = static_cast<std::uint8_t>(source.length);
		at += CoopMessageLogLineHeaderSize;
		for (std::size_t i = 0; i < source.length; ++i, at += 2) put(at, source.text[i], 2);
	}
	size = at;
	return true;
}

inline bool ValidCoopMessageLogWireSize(std::size_t size) noexcept
{
	return size >= CoopMessageLogHeaderSize && size <= MaximumCoopMessageLogWireSize;
}

inline bool DecodeCoopMessageLog(const std::uint8_t* bytes, std::size_t size, CoopMessageLog& output) noexcept
{
	if (!bytes || !ValidCoopMessageLogWireSize(size) || bytes[0] != 'J' || bytes[1] != '2' || bytes[2] != 'M' ||
		bytes[3] != 'L' || bytes[6] != 2 || bytes[7] > CoopMessageLogLines) return false;
	const auto get = [&](std::size_t at, unsigned count) {
		std::uint64_t number = 0;
		for (unsigned i = 0; i < count; ++i) number |= static_cast<std::uint64_t>(bytes[at + i]) << (8 * i);
		return number;
	};
	if (get(4, 2) != CurrentProtocolVersion) return false;
	CoopMessageLog value;
	value.count = bytes[7];
	value.sessionEpoch = get(8, 8); value.revision = get(16, 8); value.firstSequence = get(24, 8);
	std::size_t at = CoopMessageLogHeaderSize;
	for (std::size_t line = 0; line < value.count; ++line)
	{
		if (size - at < CoopMessageLogLineHeaderSize) return false;
		CoopMessageLine& target = value.lines[line];
		target.color = bytes[at]; target.priority = bytes[at + 1];
		if (bytes[at + 2] > MaximumCoopMessageRoute) return false;
		target.route = static_cast<CoopMessageRoute>(bytes[at + 2]);
		target.length = bytes[at + 3];
		at += CoopMessageLogLineHeaderSize;
		if (target.length > CoopMessageLogLineUnits || (size - at) / 2 < target.length) return false;
		for (std::size_t i = 0; i < target.length; ++i, at += 2)
			target.text[i] = static_cast<std::uint16_t>(get(at, 2));
	}
	if (at != size || !ValidCoopMessageLog(value)) return false;
	output = value;
	return true;
}

// Authority-side window over the stock history. A new line moves the window
// and the revision; the oldest line leaves a full window.
class CoopMessageLogLedger
{
public:
	bool beginSession(std::uint64_t epoch) noexcept
	{
		if (!epoch || value_.sessionEpoch) return false;
		value_ = {}; value_.sessionEpoch = epoch; value_.revision = 1;
		return true;
	}
	void clear() noexcept { value_ = {}; }
	const CoopMessageLog& value() const noexcept { return value_; }
	// False outside a session or for a line that cannot be sent; nothing
	// changes then.
	bool append(const CoopMessageLine& line) noexcept
	{
		if (!value_.sessionEpoch || !ValidCoopMessageLine(line) || value_.revision == UINT64_MAX ||
			(value_.count && value_.firstSequence + value_.count == UINT64_MAX))
			return false;
		if (value_.count == CoopMessageLogLines)
		{
			std::move(value_.lines.begin() + 1, value_.lines.end(), value_.lines.begin());
			value_.lines.back() = line;
			++value_.firstSequence;
		}
		else
		{
			if (!value_.count) value_.firstSequence = 1;
			value_.lines[value_.count++] = line;
		}
		++value_.revision;
		return true;
	}
private:
	CoopMessageLog value_;
};

// A peer's own record of the lines it received, oldest first, each with the
// time it arrived on the caller's clock (for fading, as stock ages its lines). Enough
// that V (the campaign's settings, some 30 lines), pressed twice, leaves the server's
// last lines standing; stock's own list has 256.
inline constexpr std::size_t CoopMessageHistoryLines = 128;

struct CoopMessageHistoryEntry
{
	std::uint64_t sequence = 0;
	std::uint64_t receivedAt = 0;
	CoopMessageLine line;
};

class CoopMessageHistory
{
public:
	void clear() noexcept { *this = CoopMessageHistory{}; }
	// The connection is gone: what the next window brings was written without us.
	void disconnected() noexcept { joined_ = false; }
	// Appends the window's lines newer than the newest held and returns how
	// many. A new session epoch starts a new history. Lines a window skipped
	// count as missed; the first window of a late joiner misses nothing. The
	// server sends a window, also an empty one, as soon as a peer is ready, so
	// the first window of a connection holds only old lines.
	std::size_t merge(const CoopMessageLog& log, std::uint64_t now) noexcept
	{
		if (!ValidCoopMessageLog(log)) return 0;
		if (log.sessionEpoch != epoch_) { clear(); epoch_ = log.sessionEpoch; }
		std::size_t added = 0;
		for (std::size_t i = 0; i < log.count; ++i)
		{
			const std::uint64_t sequence = log.firstSequence + i;
			if (sequence <= lastSequence_) continue;
			if (lastSequence_ && sequence > lastSequence_ + 1) missed_ += sequence - lastSequence_ - 1;
			keep({sequence, now, log.lines[i]});
			lastSequence_ = sequence;
			++added;
		}
		if (!joined_) { joined_ = true; oldNumber_ = changes_; }
		return added;
	}
	// A line stock prints for one player's own key (V: the campaign's settings). It
	// stands among the server's lines where it was printed, without a number of theirs.
	bool addOwn(const CoopMessageLine& line, std::uint64_t now) noexcept
	{
		if (!ValidCoopMessageLine(line)) return false;
		keep({0, now, line});
		return true;
	}
	std::size_t size() const noexcept { return size_; }
	// 0 is the oldest held line; index must be below size().
	const CoopMessageHistoryEntry& at(std::size_t index) const noexcept
	{
		return entries_[(start_ + (std::min)(index, size_ ? size_ - 1 : 0)) % CoopMessageHistoryLines];
	}
	std::uint64_t sessionEpoch() const noexcept { return epoch_; }
	std::uint64_t lastSequence() const noexcept { return lastSequence_; }
	std::uint64_t missed() const noexcept { return missed_; }
	// Goes up with every line kept, the player's own included. So every held line
	// has a number of its own here, from 1 in a new history.
	std::uint64_t changes() const noexcept { return changes_; }
	std::uint64_t number(std::size_t index) const noexcept { return changes_ - size_ + index + 1; }
	// The number of the newest line written before this connection. It and all before it
	// stand in the map screen's list and are never shown or heard as new.
	std::uint64_t oldNumber() const noexcept { return oldNumber_; }
private:
	void keep(const CoopMessageHistoryEntry& entry) noexcept
	{
		if (size_ == CoopMessageHistoryLines) { start_ = (start_ + 1) % CoopMessageHistoryLines; --size_; }
		entries_[(start_ + size_) % CoopMessageHistoryLines] = entry;
		++size_;
		++changes_;
	}
	std::array<CoopMessageHistoryEntry, CoopMessageHistoryLines> entries_{};
	std::size_t start_ = 0;
	std::size_t size_ = 0;
	std::uint64_t epoch_ = 0;
	std::uint64_t lastSequence_ = 0;
	std::uint64_t missed_ = 0;
	std::uint64_t changes_ = 0;
	std::uint64_t oldNumber_ = 0;
	bool joined_ = false;
};
}
#endif
