#ifndef MULTIPLAYER_COOP_PLAYERS_H
#define MULTIPLAYER_COOP_PLAYERS_H

#include "CoopBook.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// Who plays, by name, and what they write to each other (chapters Players and Chat of
// the shared book). A player says their own name; the server keeps it for this run and
// tells the others when somebody comes or goes.
namespace CoopSession
{
inline constexpr std::size_t MaximumCoopPlayerNameUnits = 20;
inline constexpr std::size_t MaximumCoopPlayers = 32;
inline constexpr std::size_t MaximumCoopChatUnits = 200;
inline constexpr std::size_t MaximumCoopChatLines = 40;

// text: the name this player wants to go by.
inline constexpr std::uint16_t CoopPlayerNameOrder = CoopBookOrderKind(CoopBookChapter::Players, 0);
// text: what they say to everybody.
inline constexpr std::uint16_t CoopChatSayOrder = CoopBookOrderKind(CoopBookChapter::Chat, 0);

// One line of plain text: no control characters, no space at either end, never half a
// character at the cut.
inline std::wstring CleanCoopLine(const std::wstring& typed, std::size_t maximum)
{
	std::wstring line;
	std::size_t units = 0;
	for (const wchar_t letter : typed)
	{
		const std::uint32_t code = static_cast<std::uint32_t>(letter);
		const bool blank = code < 0x20u || (code >= 0x7Fu && code <= 0xA0u) || code == ' ' ||
			code == 0x2028u || code == 0x2029u;
		if (blank && (line.empty() || line.back() == L' ')) continue;
		const std::size_t needed = code > 0xFFFFu ? 2u : 1u;
		if (units + needed > maximum) break;
		line.push_back(blank ? L' ' : letter);
		units += needed;
	}
	if (sizeof(wchar_t) == 2 && !line.empty() && static_cast<std::uint32_t>(line.back()) >= 0xD800u &&
		static_cast<std::uint32_t>(line.back()) < 0xDC00u) line.pop_back();
	while (!line.empty() && line.back() == L' ') line.pop_back();
	return line;
}

struct CoopPlayerRow
{
	std::wstring name;
	// Whose page this is.
	bool self = false;
	bool timeLeader = false;
	// The name they gave themselves, as the server took it; false: one it made up.
	bool named = false;
};

inline void WriteCoopPlayers(const std::vector<CoopPlayerRow>& players, CoopBookWriter& output)
{
	const std::size_t count = (std::min)(players.size(), MaximumCoopPlayers);
	output.u16(static_cast<std::uint16_t>(count));
	for (std::size_t i = 0; i < count; ++i)
	{
		output.text(players[i].name.c_str(), MaximumCoopPlayerNameUnits);
		output.flag(players[i].self);
		output.flag(players[i].timeLeader);
		output.flag(players[i].named);
	}
}

inline bool ReadCoopPlayers(const std::vector<std::uint8_t>& bytes, std::vector<CoopPlayerRow>& output)
{
	CoopBookReader input(bytes);
	const std::size_t count = input.count(5);
	if (count > MaximumCoopPlayers) return false;
	std::vector<CoopPlayerRow> players(count);
	for (CoopPlayerRow& player : players)
	{
		player.name = input.text(MaximumCoopPlayerNameUnits);
		player.self = input.flag();
		player.timeLeader = input.flag();
		player.named = input.flag();
	}
	if (!input.done()) return false;
	output = std::move(players);
	return true;
}

struct CoopChatLine
{
	// Goes up by one with every line of this server run; the client shows each once.
	std::uint64_t number = 0;
	std::wstring from;
	std::wstring text;
};

inline void WriteCoopChat(const std::vector<CoopChatLine>& lines, CoopBookWriter& output)
{
	const std::size_t count = (std::min)(lines.size(), MaximumCoopChatLines);
	output.u16(static_cast<std::uint16_t>(count));
	for (std::size_t i = lines.size() - count; i < lines.size(); ++i)
	{
		output.u64(lines[i].number);
		output.text(lines[i].from.c_str(), MaximumCoopPlayerNameUnits);
		output.text(lines[i].text.c_str(), MaximumCoopChatUnits);
	}
}

inline bool ReadCoopChat(const std::vector<std::uint8_t>& bytes, std::vector<CoopChatLine>& output)
{
	CoopBookReader input(bytes);
	const std::size_t count = input.count(12);
	if (count > MaximumCoopChatLines) return false;
	std::vector<CoopChatLine> lines(count);
	std::uint64_t last = 0;
	for (CoopChatLine& line : lines)
	{
		line.number = input.u64();
		line.from = input.text(MaximumCoopPlayerNameUnits);
		line.text = input.text(MaximumCoopChatUnits);
		if (line.number <= last) return false;
		last = line.number;
	}
	if (!input.done()) return false;
	output = std::move(lines);
	return true;
}

// Server: the players of this run by name, and who came and went. A connection that
// breaks and is back within a few seconds is nobody's news: a save on the map does that
// to everybody.
class CoopPlayerNames
{
public:
	static constexpr std::uint64_t NameGrace = 5000;
	static constexpr std::uint64_t LeaveGrace = 12000;

	struct Note
	{
		std::wstring name;
		bool joined = false;
	};

	// The name as it is taken; empty when it says nothing.
	std::wstring setName(const PeerIdentity& player, const std::wstring& wanted)
	{
		const std::wstring clean = CleanCoopLine(wanted, MaximumCoopPlayerNameUnits);
		if (clean.empty()) return {};
		Entry& entry = entryOf(player);
		entry.name = distinct(clean, &entry);
		entry.wanted = clean;
		entry.named = true;
		return entry.name;
	}
	const std::wstring& nameOf(const PeerIdentity& player) { return entryOf(player).name; }

	// Once a frame with who is ready to play now.
	template <class Ready>
	std::vector<Note> observe(const Ready& ready, std::size_t count, std::uint64_t now)
	{
		for (Entry& entry : entries_)
			entry.here = std::find(ready.begin(), ready.begin() + count, entry.player) != ready.begin() + count;
		for (std::size_t i = 0; i < count; ++i) entryOf(ready[i]).here = true;
		std::vector<Note> notes;
		for (Entry& entry : entries_)
		{
			if (entry.here == entry.told)
			{
				entry.since = 0;
				continue;
			}
			if (!entry.since) entry.since = now ? now : 1;
			const std::uint64_t waited = now >= entry.since ? now - entry.since : 0;
			// Their name is a moment behind them.
			if (entry.here ? !entry.named && waited < NameGrace : waited < LeaveGrace) continue;
			entry.told = entry.here;
			entry.since = 0;
			notes.push_back({entry.name, entry.here});
		}
		return notes;
	}

	std::vector<CoopPlayerRow> rows(const PeerIdentity& reader, const PeerIdentity& timeLeader) const
	{
		std::vector<CoopPlayerRow> rows;
		for (const Entry& entry : entries_)
			if (entry.here && rows.size() < MaximumCoopPlayers)
				rows.push_back({entry.name, entry.player == reader, entry.player == timeLeader, entry.named});
		return rows;
	}
	// What the player asked to be called; the page may show it with a number behind it.
	bool goesBy(const PeerIdentity& player, const std::wstring& wanted) const
	{
		const auto found = std::find_if(entries_.begin(), entries_.end(),
			[&](const Entry& entry) { return entry.player == player; });
		return found != entries_.end() && found->named && found->wanted == wanted;
	}

private:
	struct Entry
	{
		PeerIdentity player{};
		std::wstring name, wanted;
		bool named = false, here = false, told = false;
		std::uint64_t since = 0;
	};
	Entry& entryOf(const PeerIdentity& player)
	{
		const auto found = std::find_if(entries_.begin(), entries_.end(),
			[&](const Entry& entry) { return entry.player == player; });
		if (found != entries_.end()) return *found;
		// Strangers that only knock may not fill the list.
		if (entries_.size() >= 4 * MaximumCoopPlayers)
		{
			const auto gone = std::find_if(entries_.begin(), entries_.end(),
				[](const Entry& entry) { return !entry.here && !entry.told; });
			if (gone != entries_.end()) entries_.erase(gone);
		}
		Entry entry;
		entry.player = player;
		entry.name = distinct(L"Player " + std::to_wstring(++made_), nullptr);
		entries_.push_back(std::move(entry));
		return entries_.back();
	}
	// Two players with one name: the later one gets a number.
	std::wstring distinct(const std::wstring& wanted, const Entry* own) const
	{
		for (unsigned number = 1;; ++number)
		{
			std::wstring name = wanted;
			if (number > 1)
			{
				const std::wstring tail = L" (" + std::to_wstring(number) + L")";
				name = CleanCoopLine(wanted, MaximumCoopPlayerNameUnits - tail.size()) + tail;
			}
			const bool taken = std::any_of(entries_.begin(), entries_.end(),
				[&](const Entry& entry) { return &entry != own && entry.name == name; });
			if (!taken) return name;
		}
	}
	std::vector<Entry> entries_;
	unsigned made_ = 0;
};

// Server: the last lines everybody wrote.
class CoopChat
{
public:
	static constexpr std::size_t MostLinesPerWindow = 5;
	static constexpr std::uint64_t Window = 4000;

	enum class Result : std::uint8_t { Said, Empty, TooFast };

	Result say(const PeerIdentity& player, const std::wstring& from, const std::wstring& typed, std::uint64_t now)
	{
		const std::wstring text = CleanCoopLine(typed, MaximumCoopChatUnits);
		if (text.empty()) return Result::Empty;
		recent_.erase(std::remove_if(recent_.begin(), recent_.end(),
			[&](const auto& said) { return now < said.second || now - said.second >= Window; }), recent_.end());
		if (static_cast<std::size_t>(std::count_if(recent_.begin(), recent_.end(),
			[&](const auto& said) { return said.first == player; })) >= MostLinesPerWindow) return Result::TooFast;
		recent_.push_back({player, now});
		lines_.push_back({++last_, from, text});
		if (lines_.size() > MaximumCoopChatLines) lines_.erase(lines_.begin());
		return Result::Said;
	}
	const std::vector<CoopChatLine>& lines() const noexcept { return lines_; }

private:
	std::vector<CoopChatLine> lines_;
	std::vector<std::pair<PeerIdentity, std::uint64_t>> recent_;
	std::uint64_t last_ = 0;
};
}

#endif
