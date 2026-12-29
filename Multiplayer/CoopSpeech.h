#ifndef MULTIPLAYER_COOP_SPEECH_H
#define MULTIPLAYER_COOP_SPEECH_H

#include "CoopBook.h"

#include <Engine/Adapters/JA2/TacticalEntity.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <utility>
#include <vector>

// The chapter Speech of the shared book: every line somebody says on the server, for
// the players to hear, read and see on their own machines.
//
// A line happens once. It gets a rising number and stays on one of sixteen pages until
// the line sixteen further on takes its place. A client plays each number once; when it
// connects, or connects again, it starts at the newest number and plays nothing old.
// The server never waits for a client: a line ends there on its own clock, and a player
// who ends it early ends it for themselves.
namespace CoopSession
{
inline constexpr std::uint8_t CoopSpeechHeadPage = 0;
inline constexpr std::uint8_t CoopSpeechMutedPage = 1;
inline constexpr std::uint8_t CoopSpeechFirstLinePage = 2;
inline constexpr std::size_t CoopSpeechLinePages = 16;
inline constexpr std::size_t CoopSpeechCuts = 8;
inline constexpr std::size_t MaximumCoopSpokenText = 400;
inline constexpr std::size_t MaximumCoopSpokenName = 32;
inline constexpr std::size_t MaximumCoopSpokenPlace = 50;
inline constexpr std::size_t MaximumCoopSpokenVoices = 3;
inline constexpr std::size_t MaximumCoopVoicePath = 63;
// How much higher BeginChatQuote puts its box; no other box of stock's has this number.
inline constexpr std::uint8_t CoopChatBoxRaise = 30;
inline constexpr std::size_t MaximumCoopMutedMercs = 128;
// Nothing anybody says lasts longer; a broken voice file must not hold the game.
inline constexpr std::uint32_t MaximumCoopSpokenMilliseconds = 60000;
// The number of a line only one player hears, which their own client adds (CoopSpeechEar::tell).
inline constexpr std::uint32_t CoopOwnLine = 0xFFFFFFFFu;

inline constexpr std::uint16_t CoopEndLineOrder = CoopBookOrderKind(CoopBookChapter::Speech, 0);
inline constexpr std::uint16_t CoopMuteMercOrder = CoopBookOrderKind(CoopBookChapter::Speech, 1);
inline constexpr std::uint16_t CoopTalkToTeammateOrder = CoopBookOrderKind(CoopBookChapter::Speech, 2);

constexpr std::uint8_t CoopSpeechPageOf(std::uint32_t number) noexcept
{
	return static_cast<std::uint8_t>(CoopSpeechFirstLinePage + number % CoopSpeechLinePages);
}

enum class CoopLineKind : std::uint8_t
{
	Merc = 0,    // somebody with a face, in stock's box in the corner
	Panel = 1,   // the person of the open talk panel
	Outside = 2, // Skyrider, a mine's foreman, Waldo: with a place of its own on the map
	Box = 3,     // words in a box over somebody without a face of their own
	Shop = 4,    // the dealer whose shop is open: only for whoever trades there
	Last = Shop
};

// Where the eyes and the mouth are painted on a face, from its corner.
struct CoopFaceSpots
{
	std::uint16_t eyesX = 0, eyesY = 0, mouthX = 0, mouthY = 0;
	bool operator==(const CoopFaceSpots& other) const noexcept
	{
		return eyesX == other.eyesX && eyesY == other.eyesY && mouthX == other.mouthX && mouthY == other.mouthY;
	}
};

struct CoopSpokenFace
{
	// TacticalPortraitFamily: 0 = nobody's, 1 = FACES, 2 = IMPFACES.
	std::uint8_t family = 0;
	std::uint8_t index = 0;
	// TacticalPortraitCamouflage, on the small picture only.
	std::uint8_t camouflage = 0;
	// The letter of the big picture of somebody who looks different by now, or 0.
	std::uint8_t variant = 0;
	std::uint16_t blinkEvery = 0, expressionEvery = 0;
	CoopFaceSpots smallSpots, bigSpots;

	bool operator==(const CoopSpokenFace& other) const noexcept
	{
		return family == other.family && index == other.index && camouflage == other.camouflage &&
			variant == other.variant && blinkEvery == other.blinkEvery &&
			expressionEvery == other.expressionEvery && smallSpots == other.smallSpots && bigSpots == other.bigSpots;
	}
};

inline bool ValidCoopSpokenFace(const CoopSpokenFace& face) noexcept
{
	return face.family <= 2 && face.camouflage <= 4 && (!face.variant || (face.variant >= 'a' && face.variant <= 'z'));
}

inline void WriteCoopSpokenFace(const CoopSpokenFace& face, CoopBookWriter& page)
{
	const auto spots = [&](const CoopFaceSpots& at) {
		page.u16(at.eyesX); page.u16(at.eyesY); page.u16(at.mouthX); page.u16(at.mouthY);
	};
	page.u8(face.family); page.u8(face.index); page.u8(face.camouflage); page.u8(face.variant);
	page.u16(face.blinkEvery); page.u16(face.expressionEvery);
	spots(face.smallSpots); spots(face.bigSpots);
}

inline CoopSpokenFace ReadCoopSpokenFace(CoopBookReader& read) noexcept
{
	CoopSpokenFace face;
	const auto spots = [&](CoopFaceSpots& at) {
		at.eyesX = read.u16(); at.eyesY = read.u16(); at.mouthX = read.u16(); at.mouthY = read.u16();
	};
	face.family = read.u8(); face.index = read.u8(); face.camouflage = read.u8(); face.variant = read.u8();
	face.blinkEvery = read.u16(); face.expressionEvery = read.u16();
	spots(face.smallSpots); spots(face.bigSpots);
	return face;
}

struct CoopSpokenLine
{
	std::uint32_t number = 0;
	CoopLineKind kind = CoopLineKind::Merc;
	std::uint8_t profile = 0;
	// The person, when they are in the loaded sector.
	TacticalEntityId speaker{};
	std::uint16_t quote = 0;
	// How long the server gives it.
	std::uint32_t milliseconds = 0;
	std::wstring name;
	std::wstring text;
	// The voice files, played one after the other.
	std::vector<std::string> voices;
	CoopSpokenFace face;

	// Somebody with a body in the game: stock's box shows their bars, and their sector when
	// it is another one than the loaded one.
	bool here = false;
	std::uint8_t life = 0, lifeMax = 0, bleeding = 0, breath = 0, breathMax = 0, morale = 0;
	std::wstring place;

	// Outside: where the face goes on the map, before the screen's own offset.
	std::int16_t mapX = 0, mapY = 0;
	// Box: the tile and level the person stands on, and how much higher the box goes.
	std::int32_t grid = -1;
	std::int8_t level = 0;
	std::uint8_t raise = 0; // pixels stock lifts the box: CoopChatBoxRaise over a talk that distracts
};

// A voice file somebody's machine may open: a plain path inside the game's data.
inline bool ValidCoopVoicePath(const std::string& path) noexcept
{
	if (path.empty() || path.size() > MaximumCoopVoicePath || path.front() == '\\' || path.front() == '/' ||
		path.front() == '.') return false;
	for (std::size_t i = 0; i < path.size(); ++i)
	{
		const char c = path[i];
		const bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
			c == '_' || c == '-' || c == ' ' || c == '\\' || c == '/' || c == '.';
		if (!plain || (c == '.' && i + 1 < path.size() && path[i + 1] == '.')) return false;
	}
	return true;
}

inline bool ValidCoopSpokenLine(const CoopSpokenLine& line) noexcept
{
	if (!line.number || line.kind > CoopLineKind::Last || line.text.empty() ||
		!line.milliseconds || line.milliseconds > MaximumCoopSpokenMilliseconds ||
		line.voices.size() > MaximumCoopSpokenVoices || !ValidCoopSpokenFace(line.face) ||
		line.life > 100 || line.lifeMax > 100 || line.bleeding > 100 || line.breath > 100 || line.breathMax > 100 ||
		line.morale > 100 || (line.kind == CoopLineKind::Box && line.grid < 0)) return false;
	return std::all_of(line.voices.begin(), line.voices.end(),
		[](const std::string& path) { return ValidCoopVoicePath(path); });
}

inline void WriteCoopSpokenLine(const CoopSpokenLine& line, CoopBookWriter& page)
{
	page.u32(line.number);
	page.u8(static_cast<std::uint8_t>(line.kind));
	page.u8(line.profile);
	page.u16(line.speaker.slot); page.u32(line.speaker.incarnation);
	page.u16(line.quote);
	page.u32(line.milliseconds);
	page.text(line.name.c_str(), MaximumCoopSpokenName);
	page.text(line.text.c_str(), MaximumCoopSpokenText);
	page.u8(static_cast<std::uint8_t>(line.voices.size()));
	for (const std::string& path : line.voices)
	{
		page.u8(static_cast<std::uint8_t>(path.size()));
		page.raw(reinterpret_cast<const std::uint8_t*>(path.data()), path.size());
	}
	WriteCoopSpokenFace(line.face, page);
	page.flag(line.here);
	page.u8(line.life); page.u8(line.lifeMax); page.u8(line.bleeding);
	page.u8(line.breath); page.u8(line.breathMax); page.u8(line.morale);
	page.text(line.place.c_str(), MaximumCoopSpokenPlace);
	page.i16(line.mapX); page.i16(line.mapY);
	page.i32(line.grid); page.i8(line.level); page.u8(line.raise);
}

inline bool ReadCoopSpokenLine(const std::vector<std::uint8_t>& bytes, CoopSpokenLine& output)
{
	CoopBookReader read(bytes);
	CoopSpokenLine line;
	line.number = read.u32();
	line.kind = static_cast<CoopLineKind>(read.u8());
	line.profile = read.u8();
	line.speaker.slot = read.u16(); line.speaker.incarnation = read.u32();
	line.quote = read.u16();
	line.milliseconds = read.u32();
	line.name = read.text(MaximumCoopSpokenName);
	line.text = read.text(MaximumCoopSpokenText);
	const std::size_t voices = read.u8();
	if (voices > MaximumCoopSpokenVoices) return false;
	for (std::size_t i = 0; i < voices; ++i)
	{
		std::array<std::uint8_t, MaximumCoopVoicePath> path{};
		const std::size_t length = read.u8();
		if (length > path.size() || !read.raw(path.data(), length)) return false;
		line.voices.emplace_back(path.begin(), path.begin() + static_cast<std::ptrdiff_t>(length));
	}
	line.face = ReadCoopSpokenFace(read);
	line.here = read.flag();
	line.life = read.u8(); line.lifeMax = read.u8(); line.bleeding = read.u8();
	line.breath = read.u8(); line.breathMax = read.u8(); line.morale = read.u8();
	line.place = read.text(MaximumCoopSpokenPlace);
	line.mapX = read.i16(); line.mapY = read.i16();
	line.grid = read.i32(); line.level = read.i8(); line.raise = read.u8();
	if (!read.done() || !ValidCoopSpokenLine(line)) return false;
	output = std::move(line);
	return true;
}

// Page 0. `cuts` are the last lines the server broke off: the speaker was hit or left,
// the panel closed on them. A line that came to its end is not on it.
struct CoopSpeechHead
{
	std::uint32_t newest = 0;
	std::vector<std::uint32_t> cuts;

	bool cut(std::uint32_t number) const noexcept
	{
		return std::find(cuts.begin(), cuts.end(), number) != cuts.end();
	}
};

inline void WriteCoopSpeechHead(const CoopSpeechHead& head, CoopBookWriter& page)
{
	page.u32(head.newest);
	page.u16(static_cast<std::uint16_t>(head.cuts.size()));
	for (const std::uint32_t number : head.cuts) page.u32(number);
}

inline bool ReadCoopSpeechHead(const std::vector<std::uint8_t>& bytes, CoopSpeechHead& output)
{
	CoopBookReader read(bytes);
	CoopSpeechHead head;
	head.newest = read.u32();
	const std::size_t count = read.count(4);
	if (count > CoopSpeechCuts) return false;
	for (std::size_t i = 0; i < count; ++i)
	{
		head.cuts.push_back(read.u32());
		if (!head.cuts.back() || head.cuts.back() > head.newest) return false;
	}
	if (!read.done()) return false;
	output = std::move(head);
	return true;
}

// Page 1: the mercs a player told to keep quiet (stock's mute button), in rising order.
inline void WriteCoopMutedMercs(const std::vector<TacticalEntityId>& mercs, CoopBookWriter& page)
{
	const std::size_t count = (std::min)(mercs.size(), MaximumCoopMutedMercs);
	page.u16(static_cast<std::uint16_t>(count));
	for (std::size_t i = 0; i < count; ++i) { page.u16(mercs[i].slot); page.u32(mercs[i].incarnation); }
}

inline bool ReadCoopMutedMercs(const std::vector<std::uint8_t>& bytes, std::vector<TacticalEntityId>& output)
{
	CoopBookReader read(bytes);
	const std::size_t count = read.count(6);
	if (count > MaximumCoopMutedMercs) return false;
	std::vector<TacticalEntityId> mercs;
	for (std::size_t i = 0; i < count; ++i)
	{
		TacticalEntityId merc;
		merc.slot = read.u16(); merc.incarnation = read.u32();
		if (!merc.valid()) return false;
		mercs.push_back(merc);
	}
	if (!read.done()) return false;
	output = std::move(mercs);
	return true;
}

// Order 0: this player ended the line. Order 1: this merc keeps quiet, or no longer. Order 2:
// this merc talks to one of the team, who says what they think.
inline void WriteCoopEndLine(std::uint32_t number, CoopBookWriter& order) { order.u32(number); }
inline bool ReadCoopEndLine(const std::vector<std::uint8_t>& bytes, std::uint32_t& number)
{
	CoopBookReader read(bytes);
	number = read.u32();
	return read.done() && number;
}
inline void WriteCoopMuteMerc(const TacticalEntityId& merc, bool mute, CoopBookWriter& order)
{
	order.u16(merc.slot); order.u32(merc.incarnation); order.flag(mute);
}
inline bool ReadCoopMuteMerc(const std::vector<std::uint8_t>& bytes, TacticalEntityId& merc, bool& mute)
{
	CoopBookReader read(bytes);
	merc.slot = read.u16(); merc.incarnation = read.u32(); mute = read.flag();
	return read.done() && merc.valid();
}

inline void WriteCoopTalkToTeammate(const TacticalEntityId& merc, const TacticalEntityId& teammate, CoopBookWriter& order)
{
	order.u16(merc.slot); order.u32(merc.incarnation);
	order.u16(teammate.slot); order.u32(teammate.incarnation);
}
inline bool ReadCoopTalkToTeammate(const std::vector<std::uint8_t>& bytes, TacticalEntityId& merc, TacticalEntityId& teammate)
{
	CoopBookReader read(bytes);
	merc.slot = read.u16(); merc.incarnation = read.u32();
	teammate.slot = read.u16(); teammate.incarnation = read.u32();
	return read.done() && merc.valid() && teammate.valid();
}

// Server: the lines said, their numbers, and who has heard enough of the last one.
class CoopSpeechLedger
{
public:
	// The new line's number, or 0 when it makes no sense.
	std::uint32_t say(CoopSpokenLine line)
	{
		if (newest_ >= CoopOwnLine - 1) return 0;
		line.number = newest_ + 1;
		if (!ValidCoopSpokenLine(line)) return 0;
		++newest_;
		if (line.kind != CoopLineKind::Box)
		{
			talking_ = line.number;
			talkingKind_ = line.kind;
			skipped_.clear();
		}
		else box_ = line.number;
		const std::uint32_t number = line.number;
		CoopBookWriter page;
		WriteCoopSpokenLine(line, page);
		pages_[number % CoopSpeechLinePages] = page.bytes();
		return number;
	}
	// The line of a face that runs now, or 0.
	std::uint32_t talking() const noexcept { return talking_; }
	CoopLineKind talkingKind() const noexcept { return talkingKind_; }
	void over(bool cut)
	{
		if (cut) breakOff(talking_);
		talking_ = 0;
		skipped_.clear();
	}
	void boxOver(bool cut)
	{
		if (cut) breakOff(box_);
		box_ = 0;
	}
	// One player ended the line for themselves. True when it is over for everybody: it was
	// the panel's or the shop's and this player is who uses it, or nobody listens any more.
	bool skip(std::uint32_t number, const PeerIdentity& player, bool usesIt, const std::vector<PeerIdentity>& listeners)
	{
		if (!talking_ || number != talking_) return false;
		if (std::find(skipped_.begin(), skipped_.end(), player) == skipped_.end()) skipped_.push_back(player);
		if ((talkingKind_ == CoopLineKind::Panel || talkingKind_ == CoopLineKind::Shop) && usesIt) return true;
		return std::all_of(listeners.begin(), listeners.end(), [&](const PeerIdentity& listener) {
			return std::find(skipped_.begin(), skipped_.end(), listener) != skipped_.end();
		});
	}
	CoopSpeechHead head() const
	{
		CoopSpeechHead value;
		value.newest = newest_;
		value.cuts = cuts_;
		return value;
	}
	const std::array<std::vector<std::uint8_t>, CoopSpeechLinePages>& pages() const noexcept { return pages_; }

private:
	void breakOff(std::uint32_t number)
	{
		if (!number) return;
		if (cuts_.size() == CoopSpeechCuts) cuts_.erase(cuts_.begin());
		cuts_.push_back(number);
	}
	std::uint32_t newest_ = 0, talking_ = 0, box_ = 0;
	CoopLineKind talkingKind_ = CoopLineKind::Merc;
	std::vector<std::uint32_t> cuts_;
	std::vector<PeerIdentity> skipped_;
	std::array<std::vector<std::uint8_t>, CoopSpeechLinePages> pages_{};
};

// Client: which lines are played here and when. A line of a face waits for the one
// before it; a box goes up at once and takes the place of the last one, as in stock.
class CoopSpeechEar
{
public:
	// More than this waits only when somebody lets every line run out while the other
	// player skips them: the oldest go, and their words stay in the message history.
	static constexpr std::size_t MaximumWaiting = 8;

	// Null: the connection is gone. The next head starts everything again.
	void head(const CoopSpeechHead* value)
	{
		if (!value)
		{
			*this = {};
			return;
		}
		// Numbers only rise: a server with a lower one began again, and so does this player.
		if (value->newest < head_.newest) *this = {};
		if (!heard_)
		{
			heard_ = true;
			start_ = value->newest;
		}
		head_ = *value;
		waiting_.erase(std::remove_if(waiting_.begin(), waiting_.end(),
			[&](const CoopSpokenLine& line) { return head_.cut(line.number); }), waiting_.end());
		if (box_.number && head_.cut(box_.number)) box_ = {};
	}
	// A page with a line. True when it is one to play. `trades`: this player's shop is open;
	// nobody else hears its dealer.
	bool take(const CoopSpokenLine& line, bool trades = false)
	{
		std::uint32_t& last = last_[line.number % CoopSpeechLinePages];
		if (!heard_ || line.number <= start_ || line.number <= last || head_.cut(line.number)) return false;
		last = line.number;
		if (line.kind == CoopLineKind::Shop && !trades) return false;
		if (line.kind == CoopLineKind::Box)
		{
			if (line.number < box_.number) return false;
			box_ = line;
			return true;
		}
		// Behind everything said before it, and behind a line of the client's own that came first.
		auto after = waiting_.end();
		while (after != waiting_.begin() && (after - 1)->number != CoopOwnLine && (after - 1)->number > line.number) --after;
		waiting_.insert(after, line);
		if (waiting_.size() > MaximumWaiting) waiting_.pop_front();
		return true;
	}
	// A line nobody else hears, behind those that wait. The same person does not say the same
	// thing again before it is over. False when nothing is said here yet.
	bool tell(CoopSpokenLine line)
	{
		line.number = CoopOwnLine;
		if (!heard_ || line.kind == CoopLineKind::Box || !ValidCoopSpokenLine(line)) return false;
		const auto same = [&](const CoopSpokenLine& other) {
			return other.number == CoopOwnLine && other.profile == line.profile && other.quote == line.quote;
		};
		if (same(talking_) || std::any_of(waiting_.begin(), waiting_.end(), same)) return true;
		waiting_.push_back(std::move(line));
		if (waiting_.size() > MaximumWaiting) waiting_.pop_front();
		return true;
	}
	// The line a face says now; number 0 = none. next() begins the one that waited longest.
	const CoopSpokenLine& talking() const noexcept { return talking_; }
	bool next()
	{
		if (talking_.number || waiting_.empty()) return false;
		talking_ = std::move(waiting_.front());
		waiting_.pop_front();
		return true;
	}
	void over() { talking_ = {}; }
	// The server broke the line off.
	bool cutShort() const noexcept { return talking_.number && head_.cut(talking_.number); }
	const CoopSpokenLine& box() const noexcept { return box_; }
	void boxGone() { box_ = {}; }
	std::size_t waiting() const noexcept { return waiting_.size(); }
	// A line of the talk panel is said here now, or is still to come.
	bool panelTalks() const noexcept
	{
		return (talking_.number && talking_.kind == CoopLineKind::Panel) ||
			std::any_of(waiting_.begin(), waiting_.end(),
				[](const CoopSpokenLine& line) { return line.kind == CoopLineKind::Panel; });
	}

private:
	bool heard_ = false;
	std::uint32_t start_ = 0;
	std::array<std::uint32_t, CoopSpeechLinePages> last_{};
	CoopSpeechHead head_;
	std::deque<CoopSpokenLine> waiting_;
	CoopSpokenLine talking_, box_;
};
}

#endif
