#ifndef MULTIPLAYER_COOP_BOOK_H
#define MULTIPLAYER_COOP_BOOK_H

#include "CoopAdmission.h"
#include "CoopSessionProtocol.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

// The shared book: one channel for everything the server knows and a player only
// looks at (pages), and for what a player asks for (orders). A new subject needs a
// chapter here, a writer in Ja2/DedicatedCoopBook.cpp and a reader on the client; no
// message, transport or queue of its own.
//
// Pages. A page is a full replacement, up to 32 KB, addressed by chapter and number and
// written for one player: what they may not know is not on it. It is sent when its
// bytes change, and all of them again after a reconnect. An empty page is no page.
//
// Orders. A player has one order under way at a time. The server runs each number
// exactly once; the answer comes back on page 0 of the chapter Orders, so a lost
// connection cannot lose it or run the order twice. The number of an order's kind is its
// chapter times 16 plus 0 to 15, so chapters never need each other's numbers.
namespace CoopSession
{
inline constexpr const char* CoopBookPageMessageName = "coop.book.page";
inline constexpr const char* CoopBookOrderMessageName = "coop.book.order";
inline constexpr std::size_t CoopBookPageHeaderSize = 32;
inline constexpr std::size_t MaximumCoopBookPageBytes = 32u * 1024u;
inline constexpr std::size_t CoopBookOrderHeaderSize = 40;
inline constexpr std::size_t MaximumCoopBookOrderBytes = 2048;
inline constexpr std::size_t MaximumCoopBookAnswerText = 400;
// What one player is sent at most in one frame: a whole book after a reconnect must not
// flood the line that carries the battle too.
inline constexpr std::size_t CoopBookBytesPerFlush = 48u * 1024u;

enum class CoopBookChapter : std::uint8_t
{
	None = 0, Country = 1,
	BattleEvents = 2, Atmosphere = 3, BattleView = 4, Messages = 5, SquadOrders = 6,
	Routes = 7, MapBoxes = 8, Assignments = 9, Vehicles = 10, AutoResolve = 11,
	Placement = 12, Scenes = 13, Saves = 14, Chat = 15, Shop = 16, Speech = 17,
	MapInventory = 18, SectorExit = 19, Skills = 20, Players = 21, Options = 22,
	CampaignRules = 23, MercSheets = 24, MercItems = 25,
	MineFlags = 26, WorldUse = 27,
	TurnBar = 29,
	CampaignStart = 30,
	BattleMenus = 35,
	// The campaign's records for stock's own laptop, shop and map screens
	// (CoopCampaignSections.h; the last page says which orders are in them), and what a
	// player orders on the laptop (CoopLaptopOrders.h).
	Campaign = 44, Laptop = 45,
	// Stock's intel map and weather map (CoopIntelMap.h), and the laptop's orders after the
	// first sixteen.
	Intel = 48, LaptopOrders2 = 49,
	// Page 0: the number of this player's next order and the answer to the last one.
	// Behind every chapter an order changes, because pages go out by number: whoever
	// reads the answer already has what the order changed.
	Orders = 39,
	// From 40 on: large pictures nobody waits for. They must not hold up an answer.
	// What a sector looks like now (CoopSectorPicture.h).
	SectorTerrain = 40, SectorClouds = 41, SectorCorpses = 42, SectorItems = 43,
	Last = 63
};

constexpr std::uint16_t CoopBookOrderKind(CoopBookChapter chapter, unsigned number) noexcept
{
	return static_cast<std::uint16_t>(static_cast<unsigned>(chapter) * 16u + (number & 15u));
}
constexpr CoopBookChapter CoopBookOrderChapter(std::uint16_t kind) noexcept
{
	return static_cast<CoopBookChapter>(kind / 16u);
}
constexpr bool ValidCoopBookChapter(CoopBookChapter chapter) noexcept
{
	return chapter > CoopBookChapter::None && chapter <= CoopBookChapter::Last;
}

// Little-endian fields, one after the other.
class CoopBookWriter
{
public:
	void u8(std::uint8_t value) { bytes_.push_back(value); }
	void flag(bool value) { u8(value ? 1 : 0); }
	void u16(std::uint16_t value) { put(value, 2); }
	void u32(std::uint32_t value) { put(value, 4); }
	void u64(std::uint64_t value) { put(value, 8); }
	void i8(std::int8_t value) { u8(static_cast<std::uint8_t>(value)); }
	void i16(std::int16_t value) { u16(static_cast<std::uint16_t>(value)); }
	void i32(std::int32_t value) { u32(static_cast<std::uint32_t>(value)); }
	void raw(const std::uint8_t* bytes, std::size_t size) { bytes_.insert(bytes_.end(), bytes, bytes + size); }
	// wchar_t has two bytes on Windows and four elsewhere: UTF-16 units on the wire. Half
	// a character, which a client may have typed, goes out as U+FFFD: a reader elsewhere
	// would refuse the whole page for it.
	void text(const wchar_t* value, std::size_t maximum = 512)
	{
		std::vector<std::uint16_t> units;
		for (; value && *value; ++value)
		{
			std::uint32_t code = static_cast<std::uint32_t>(*value);
			if (sizeof(wchar_t) == 2 && code >= 0xD800u && code < 0xDC00u &&
				static_cast<std::uint32_t>(value[1]) >= 0xDC00u && static_cast<std::uint32_t>(value[1]) <= 0xDFFFu)
			{
				code = 0x10000u + ((code - 0xD800u) << 10) + (static_cast<std::uint32_t>(value[1]) - 0xDC00u);
				++value;
			}
			else if ((code >= 0xD800u && code <= 0xDFFFu) || code > 0x10FFFFu) code = 0xFFFDu;
			const std::size_t needed = code > 0xFFFFu ? 2u : 1u;
			if (units.size() + needed > maximum) break;
			if (needed == 2u)
			{
				units.push_back(static_cast<std::uint16_t>(0xD800u + ((code - 0x10000u) >> 10)));
				units.push_back(static_cast<std::uint16_t>(0xDC00u + ((code - 0x10000u) & 0x3FFu)));
			}
			else units.push_back(static_cast<std::uint16_t>(code));
		}
		u16(static_cast<std::uint16_t>(units.size()));
		for (const std::uint16_t unit : units) u16(unit);
	}
	const std::vector<std::uint8_t>& bytes() const noexcept { return bytes_; }
	std::size_t size() const noexcept { return bytes_.size(); }
	void clear() noexcept { bytes_.clear(); }

private:
	void put(std::uint64_t value, unsigned count)
	{
		for (unsigned i = 0; i < count; ++i) bytes_.push_back(static_cast<std::uint8_t>(value >> (8u * i)));
	}
	std::vector<std::uint8_t> bytes_;
};

// Reads the same fields. After anything that does not fit it gives zeros and stays
// failed: read everything, then ask done().
class CoopBookReader
{
public:
	CoopBookReader(const std::uint8_t* bytes, std::size_t size) noexcept : bytes_(bytes), size_(bytes ? size : 0) {}
	explicit CoopBookReader(const std::vector<std::uint8_t>& bytes) noexcept : CoopBookReader(bytes.data(), bytes.size()) {}
	std::uint8_t u8() noexcept { return static_cast<std::uint8_t>(get(1)); }
	bool flag() noexcept
	{
		const std::uint8_t value = u8();
		if (value > 1) failed_ = true;
		return value == 1;
	}
	std::uint16_t u16() noexcept { return static_cast<std::uint16_t>(get(2)); }
	std::uint32_t u32() noexcept { return static_cast<std::uint32_t>(get(4)); }
	std::uint64_t u64() noexcept { return get(8); }
	std::int8_t i8() noexcept { return static_cast<std::int8_t>(u8()); }
	std::int16_t i16() noexcept { return static_cast<std::int16_t>(u16()); }
	std::int32_t i32() noexcept { return static_cast<std::int32_t>(u32()); }
	bool raw(std::uint8_t* output, std::size_t count) noexcept
	{
		if (failed_ || count > size_ - at_) { failed_ = true; return false; }
		std::copy(bytes_ + at_, bytes_ + at_ + count, output);
		at_ += count;
		return true;
	}
	std::wstring text(std::size_t maximum = 512)
	{
		std::wstring value;
		const std::size_t count = u16();
		if (count > maximum || count * 2u > size_ - at_) failed_ = true;
		for (std::size_t i = 0; i < count && !failed_; ++i)
		{
			std::uint32_t unit = u16();
			if (sizeof(wchar_t) > 2 && unit >= 0xD800u && unit < 0xDC00u && i + 1 < count)
			{
				const std::uint32_t low = u16();
				++i;
				if (low < 0xDC00u || low > 0xDFFFu) { failed_ = true; break; }
				unit = 0x10000u + ((unit - 0xD800u) << 10) + (low - 0xDC00u);
			}
			if (!unit) { failed_ = true; break; }
			value.push_back(static_cast<wchar_t>(unit));
		}
		if (failed_) value.clear();
		return value;
	}
	// A number of rows to come, each at least so many bytes: never more than there are.
	std::size_t count(std::size_t rowBytes) noexcept
	{
		const std::size_t rows = u16();
		if (failed_ || (rowBytes && rows > (size_ - at_) / rowBytes)) { failed_ = true; return 0; }
		return rows;
	}
	bool ok() const noexcept { return !failed_; }
	bool done() const noexcept { return !failed_ && at_ == size_; }

private:
	std::uint64_t get(unsigned count) noexcept
	{
		if (failed_ || count > size_ - at_) { failed_ = true; return 0; }
		std::uint64_t value = 0;
		for (unsigned i = 0; i < count; ++i) value |= static_cast<std::uint64_t>(bytes_[at_ + i]) << (8u * i);
		at_ += count;
		return value;
	}
	const std::uint8_t* bytes_;
	std::size_t size_;
	std::size_t at_ = 0;
	bool failed_ = false;
};

struct CoopBookPage
{
	std::uint64_t sessionEpoch = 0;
	// Goes up with every change of this page; 0 = there was none.
	std::uint64_t revision = 0;
	CoopBookChapter chapter = CoopBookChapter::None;
	std::uint8_t number = 0;
	std::vector<std::uint8_t> bytes;
};

struct CoopBookOrder
{
	std::uint64_t sessionEpoch = 0;
	std::uint64_t number = 0;
	// The revision of the page the player decided on; 0 when none matters.
	std::uint64_t seen = 0;
	std::uint16_t kind = 0;
	std::vector<std::uint8_t> bytes;
};

enum class CoopBookOutcome : std::uint8_t
{
	None = 0,
	Applied = 1,
	// The rules of the game say no; the text says why, in stock's words.
	Refused = 2,
	// What the player saw is no longer so.
	Stale = 3,
	// Right, but not at this moment.
	NotNow = 4,
	// No such order, or it makes no sense.
	Invalid = 5,
	// Set on the client only: the connection broke before the server saw it.
	Lost = 6
};

struct CoopBookAnswer
{
	std::uint64_t number = 0;
	std::uint16_t kind = 0;
	CoopBookOutcome outcome = CoopBookOutcome::None;
	// What more a chapter wants to say with it.
	std::uint32_t detail = 0;
	std::wstring text;
};

namespace CoopBookDetail
{
inline void Put(std::uint8_t* to, std::uint64_t value, unsigned count) noexcept
{
	for (unsigned i = 0; i < count; ++i) to[i] = static_cast<std::uint8_t>(value >> (8u * i));
}
inline std::uint64_t Get(const std::uint8_t* from, unsigned count) noexcept
{
	std::uint64_t value = 0;
	for (unsigned i = 0; i < count; ++i) value |= static_cast<std::uint64_t>(from[i]) << (8u * i);
	return value;
}
}

constexpr bool ValidCoopBookPageWireSize(std::size_t size) noexcept
{
	return size >= CoopBookPageHeaderSize && size <= CoopBookPageHeaderSize + MaximumCoopBookPageBytes;
}
constexpr bool ValidCoopBookOrderWireSize(std::size_t size) noexcept
{
	return size >= CoopBookOrderHeaderSize && size <= CoopBookOrderHeaderSize + MaximumCoopBookOrderBytes;
}

inline bool EncodeCoopBookPage(const CoopBookPage& page, std::vector<std::uint8_t>& output)
{
	if (!page.sessionEpoch || !page.revision || !ValidCoopBookChapter(page.chapter) ||
		page.bytes.size() > MaximumCoopBookPageBytes) return false;
	output.assign(CoopBookPageHeaderSize, 0);
	output[0] = 'C'; output[1] = 'B'; output[2] = 'K'; output[3] = 'P';
	CoopBookDetail::Put(&output[4], CurrentProtocolVersion, 2);
	output[6] = static_cast<std::uint8_t>(page.chapter); output[7] = page.number;
	CoopBookDetail::Put(&output[8], page.sessionEpoch, 8);
	CoopBookDetail::Put(&output[16], page.revision, 8);
	CoopBookDetail::Put(&output[24], page.bytes.size(), 4);
	output.insert(output.end(), page.bytes.begin(), page.bytes.end());
	return true;
}

inline bool DecodeCoopBookPage(const std::uint8_t* bytes, std::size_t size, CoopBookPage& output)
{
	if (!bytes || !ValidCoopBookPageWireSize(size) || bytes[0] != 'C' || bytes[1] != 'B' || bytes[2] != 'K' || bytes[3] != 'P' ||
		CoopBookDetail::Get(bytes + 4, 2) != CurrentProtocolVersion || CoopBookDetail::Get(bytes + 28, 4) ||
		CoopBookDetail::Get(bytes + 24, 4) != size - CoopBookPageHeaderSize) return false;
	CoopBookPage page;
	page.chapter = static_cast<CoopBookChapter>(bytes[6]);
	page.number = bytes[7];
	page.sessionEpoch = CoopBookDetail::Get(bytes + 8, 8);
	page.revision = CoopBookDetail::Get(bytes + 16, 8);
	if (!page.sessionEpoch || !page.revision || !ValidCoopBookChapter(page.chapter)) return false;
	page.bytes.assign(bytes + CoopBookPageHeaderSize, bytes + size);
	output = std::move(page);
	return true;
}

inline bool ValidCoopBookOrder(const CoopBookOrder& order) noexcept
{
	return order.sessionEpoch && order.number && ValidCoopBookChapter(CoopBookOrderChapter(order.kind)) &&
		order.bytes.size() <= MaximumCoopBookOrderBytes;
}

inline bool EncodeCoopBookOrder(const CoopBookOrder& order, std::vector<std::uint8_t>& output)
{
	if (!ValidCoopBookOrder(order)) return false;
	output.assign(CoopBookOrderHeaderSize, 0);
	output[0] = 'C'; output[1] = 'B'; output[2] = 'K'; output[3] = 'O';
	CoopBookDetail::Put(&output[4], CurrentProtocolVersion, 2);
	CoopBookDetail::Put(&output[6], order.kind, 2);
	CoopBookDetail::Put(&output[8], order.sessionEpoch, 8);
	CoopBookDetail::Put(&output[16], order.number, 8);
	CoopBookDetail::Put(&output[24], order.seen, 8);
	CoopBookDetail::Put(&output[32], order.bytes.size(), 4);
	output.insert(output.end(), order.bytes.begin(), order.bytes.end());
	return true;
}

inline bool DecodeCoopBookOrder(const std::uint8_t* bytes, std::size_t size, CoopBookOrder& output)
{
	if (!bytes || !ValidCoopBookOrderWireSize(size) || bytes[0] != 'C' || bytes[1] != 'B' || bytes[2] != 'K' || bytes[3] != 'O' ||
		CoopBookDetail::Get(bytes + 4, 2) != CurrentProtocolVersion || CoopBookDetail::Get(bytes + 36, 4) ||
		CoopBookDetail::Get(bytes + 32, 4) != size - CoopBookOrderHeaderSize) return false;
	CoopBookOrder order;
	order.kind = static_cast<std::uint16_t>(CoopBookDetail::Get(bytes + 6, 2));
	order.sessionEpoch = CoopBookDetail::Get(bytes + 8, 8);
	order.number = CoopBookDetail::Get(bytes + 16, 8);
	order.seen = CoopBookDetail::Get(bytes + 24, 8);
	order.bytes.assign(bytes + CoopBookOrderHeaderSize, bytes + size);
	if (!ValidCoopBookOrder(order)) return false;
	output = std::move(order);
	return true;
}

// Server: the pages one player has or is still owed.
class CoopBookPublisher
{
public:
	// The page as this player should see it now. False when it is too large.
	bool write(CoopBookChapter chapter, std::uint8_t number, const std::vector<std::uint8_t>& bytes)
	{
		if (!ValidCoopBookChapter(chapter) || bytes.size() > MaximumCoopBookPageBytes) return false;
		const auto key = std::make_pair(static_cast<std::uint8_t>(chapter), number);
		const auto found = entries_.find(key);
		if (found == entries_.end() ? bytes.empty() : found->second.bytes == bytes) return true;
		Entry& entry = entries_[key];
		entry.bytes = bytes;
		++entry.revision;
		entry.owed = true;
		return true;
	}
	// The pages from this number on are gone.
	void truncate(CoopBookChapter chapter, unsigned from)
	{
		for (auto& [key, entry] : entries_)
			if (key.first == static_cast<std::uint8_t>(chapter) && key.second >= from && !entry.bytes.empty())
			{
				entry.bytes.clear();
				++entry.revision;
				entry.owed = true;
			}
	}
	// Sends what is owed, lowest chapter first, until `send(bytes, size)` says no (the
	// line is full) or a frame's share is used up: the rest follows with a later call.
	template <class Send>
	void flush(const TransportPeer& transport, std::uint64_t sessionEpoch, Send&& send)
	{
		if (transport_ != transport)
		{
			// A new connection starts with an empty book.
			transport_ = transport;
			for (auto& [key, entry] : entries_) entry.owed = !entry.bytes.empty();
		}
		std::size_t sentBytes = 0;
		for (auto& [key, entry] : entries_)
		{
			if (!entry.owed) continue;
			if (sentBytes && sentBytes + CoopBookPageHeaderSize + entry.bytes.size() > CoopBookBytesPerFlush) return;
			CoopBookPage page;
			page.sessionEpoch = sessionEpoch;
			page.revision = entry.revision;
			page.chapter = static_cast<CoopBookChapter>(key.first);
			page.number = key.second;
			page.bytes = entry.bytes;
			std::vector<std::uint8_t> wire;
			if (!EncodeCoopBookPage(page, wire) || !send(wire.data(), wire.size())) return;
			entry.owed = false;
			sentBytes += wire.size();
		}
	}
	std::uint64_t revision(CoopBookChapter chapter, std::uint8_t number) const
	{
		const auto found = entries_.find(std::make_pair(static_cast<std::uint8_t>(chapter), number));
		return found == entries_.end() ? 0 : found->second.revision;
	}
	// The server's listener starts again and counts its connections from 1: the next one
	// may have the number of the last one and is new all the same.
	void lineGone() noexcept { transport_ = {}; }
	void clear() { entries_.clear(); transport_ = {}; }

private:
	struct Entry { std::vector<std::uint8_t> bytes; std::uint64_t revision = 0; bool owed = false; };
	std::map<std::pair<std::uint8_t, std::uint8_t>, Entry> entries_;
	TransportPeer transport_;
};

// Server: one player's order numbers and the last answer.
class CoopBookOrderSeat
{
public:
	// True once for each number, in order. A repeated or skipped one is nothing new:
	// page 0 of Orders already says how things stand.
	bool take(const CoopBookOrder& order) noexcept
	{
		if (order.number != next_) return false;
		++next_;
		return true;
	}
	void answer(const CoopBookOrder& order, CoopBookAnswer value)
	{
		value.number = order.number;
		value.kind = order.kind;
		last_ = std::move(value);
	}
	void write(CoopBookWriter& page) const
	{
		page.u64(next_);
		page.u64(last_.number);
		page.u16(last_.kind);
		page.u8(static_cast<std::uint8_t>(last_.outcome));
		page.u32(last_.detail);
		page.text(last_.text.c_str(), MaximumCoopBookAnswerText);
	}

private:
	std::uint64_t next_ = 1;
	CoopBookAnswer last_;
};

inline bool ReadCoopBookOrdersPage(const CoopBookPage& page, std::uint64_t& next, CoopBookAnswer& last)
{
	CoopBookReader read(page.bytes);
	CoopBookAnswer value;
	const std::uint64_t number = read.u64();
	value.number = read.u64();
	value.kind = read.u16();
	const std::uint8_t outcome = read.u8();
	value.detail = read.u32();
	value.text = read.text(MaximumCoopBookAnswerText);
	if (!read.done() || !number || value.number >= number || outcome > static_cast<std::uint8_t>(CoopBookOutcome::Invalid) ||
		(value.number != 0) != (outcome != 0)) return false;
	value.outcome = static_cast<CoopBookOutcome>(outcome);
	next = number;
	last = std::move(value);
	return true;
}

// Client: the pages of the server's book and the order under way.
class CoopBookStore
{
public:
	// False when the bytes are not a page of this session or go back in time.
	bool receive(const std::uint8_t* bytes, std::size_t size, std::uint64_t sessionEpoch)
	{
		CoopBookPage page;
		if (!DecodeCoopBookPage(bytes, size, page) || page.sessionEpoch != sessionEpoch) return false;
		const auto key = std::make_pair(static_cast<std::uint8_t>(page.chapter), page.number);
		const auto found = pages_.find(key);
		if (found != pages_.end() && page.revision <= found->second.revision) return false;
		if (page.chapter == CoopBookChapter::Orders && page.number == 0)
		{
			std::uint64_t next = 0;
			CoopBookAnswer last;
			if (!ReadCoopBookOrdersPage(page, next, last)) return false;
			next_ = next;
			if (pending_)
			{
				if (last.number == pending_ && pendingEpoch_ == sessionEpoch)
				{
					answer_ = std::move(last);
					answered_ = true; pending_ = 0;
				}
				else if (lineBroke_)
				{
					// The connection broke before the server had it.
					answer_ = {};
					answer_.number = pending_; answer_.kind = pendingKind_; answer_.outcome = CoopBookOutcome::Lost;
					answered_ = true; pending_ = 0;
				}
			}
			lineBroke_ = false;
		}
		++changes_[key.first];
		pages_[key] = std::move(page);
		gone_.clear();
		return true;
	}
	// A page with contents, or null. It stays readable until the next page arrives, also
	// when an order sent meanwhile finds the connection gone.
	const CoopBookPage* page(CoopBookChapter chapter, std::uint8_t number = 0) const
	{
		const auto found = pages_.find(std::make_pair(static_cast<std::uint8_t>(chapter), number));
		return found == pages_.end() || found->second.bytes.empty() ? nullptr : &found->second;
	}
	// Goes up with every page of the chapter that arrives.
	std::uint64_t changes(CoopBookChapter chapter) const
	{
		const auto found = changes_.find(static_cast<std::uint8_t>(chapter));
		return found == changes_.end() ? 0 : found->second;
	}
	bool canOrder() const noexcept { return next_ && !pending_; }
	bool pending() const noexcept { return pending_ != 0; }
	// Fills in the number; the order counts as under way once it was sent.
	bool prepare(CoopBookOrder& order) const noexcept
	{
		if (!canOrder()) return false;
		order.number = next_;
		return true;
	}
	void sent(const CoopBookOrder& order) noexcept
	{
		pending_ = order.number; pendingEpoch_ = order.sessionEpoch; pendingKind_ = order.kind;
		answered_ = false;
	}
	// The answer to the last order, once.
	bool takeAnswer(CoopBookAnswer& output)
	{
		if (!answered_) return false;
		output = std::move(answer_);
		answer_ = {};
		answered_ = false;
		return true;
	}
	// The connection is gone. An order under way is settled by the next one.
	void disconnected()
	{
		for (const auto& [key, page] : pages_) ++changes_[key.first];
		if (!pages_.empty()) gone_ = std::move(pages_);
		pages_.clear();
		next_ = 0;
		lineBroke_ = pending_ != 0;
	}

private:
	std::map<std::pair<std::uint8_t, std::uint8_t>, CoopBookPage> pages_, gone_;
	std::map<std::uint8_t, std::uint64_t> changes_;
	std::uint64_t next_ = 0, pending_ = 0, pendingEpoch_ = 0;
	std::uint16_t pendingKind_ = 0;
	CoopBookAnswer answer_;
	bool answered_ = false, lineBroke_ = false;
};
}

#endif
