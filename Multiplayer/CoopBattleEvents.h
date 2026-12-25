#ifndef MULTIPLAYER_COOP_BATTLE_EVENTS_H
#define MULTIPLAYER_COOP_BATTLE_EVENTS_H

#include "CoopBook.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

// What happens in a battle and is over at once: a shot flies, something bursts, a door
// creaks, somebody is pointed at. The server writes each as one short event; a player
// gets what their team can see or hear, and their computer shows it once with stock's own
// pictures and sounds. An event changes nothing: what it did to the world travels in the
// world itself.
//
// The chapter BattleEvents of the shared book:
// - page 0: the world, the last number before it and the newest number. It changes only
//   when something happened, and tells a computer that just came in where to begin.
// - pages 1 to 48: a ring of blocks of 64 numbers. An event the player may not know is
//   left out, so numbers may be missing. A block that got old is taken away again.
// - page 63: the bombs that count down, for the circles stock draws around them.
namespace CoopSession
{
inline constexpr std::uint8_t CoopBattleEventVersion = 1;
inline constexpr std::uint8_t CoopBattleEventHeadPage = 0;
inline constexpr std::uint8_t FirstCoopBattleEventPage = 1;
inline constexpr std::uint8_t CoopBattleEventPages = 48;
inline constexpr std::uint8_t CoopBattleCountdownPage = 63;
inline constexpr std::uint64_t CoopBattleEventsPerPage = 64;
inline constexpr std::size_t MaximumCoopBattleEventName = 63;
inline constexpr std::size_t MaximumCoopBattleCountdowns = 200;
// Stock's longest sound with an end: a turret that turns, until the server says it stops.
inline constexpr std::uint8_t MaximumCoopBattleSoundLoops = 100;
// How long the server keeps an event for whoever has not got it yet.
inline constexpr std::uint64_t CoopBattleEventKeptMs = 10000;

enum class CoopBattleEventKind : std::uint8_t
{
	None = 0,
	Sound = 1,
	// Stock cuts one of those short.
	SoundEnd = 2,
	// A short animation on one tile: a hit, a burst, a trail, a splash.
	Tile = 3,
	// A bullet, a knife or a thrown thing on its way.
	MoverStart = 4, MoverAt = 5, MoverEnd = 6,
	Light = 7,
	PersonMark = 8, PlaceMark = 9, ItemMark = 10,
	CameraToPerson = 11, CameraToPlace = 12, CameraToSelected = 13,
	// Life lost, or given back below zero.
	Life = 14,
	Last = Life
};

namespace CoopBattleFlag
{
// Sound and Tile: by name, not by number.
inline constexpr std::uint8_t Named = 1;
// Sound: it has a place; it fades with the distance to it; somebody's voice, which their
// next one ends or waits for.
inline constexpr std::uint8_t Placed = 2;
inline constexpr std::uint8_t Fades = 4;
inline constexpr std::uint8_t Voice = 8;
inline constexpr std::uint8_t Cuts = 16;
// Tile: its light falls on the roof.
inline constexpr std::uint8_t OnRoof = 2;
// MoverStart: a round that lights up; a piece of a burst, which stock draws without a tail.
inline constexpr std::uint8_t Tracer = 1;
inline constexpr std::uint8_t Fragment = 2;
// PersonMark: three circles, not five.
inline constexpr std::uint8_t Short = 1;
// Camera: glide there; to one of the players' mercs, so only who leads them goes along. To a
// place: where that merc's shot missed, for whoever wants stock to show them that.
inline constexpr std::uint8_t Slide = 1;
inline constexpr std::uint8_t Own = 2;
// Life: the game settings hide how much.
inline constexpr std::uint8_t Hidden = 1;
}

// What flies.
enum class CoopBattleMoverLook : std::uint8_t { None = 0, Bullet = 1, Knife = 2, Item = 3, Last = Item };
// The light it gives, as stock's light files: a shot, a burst, a stun grenade.
enum class CoopBattleLight : std::uint8_t { None = 0, Small = 1, Large = 2, Blinding = 3, Last = Blinding };

// The settings of a tile animation (TileEngine/Tile Animation.h) that may travel: they
// say how it looks. Those that hurt, set off, end somebody's attack, touch a door or never
// stop may not.
inline constexpr std::uint32_t CoopBattleTileBackward = 0x00000020u;
inline constexpr std::uint32_t CoopBattleTileForward = 0x00000040u;
inline constexpr std::uint32_t CoopBattleTileExactPlace = 0x00004000u;
inline constexpr std::uint32_t CoopBattleTileFromFile = 0x00008000u;
inline constexpr std::uint32_t CoopBattleTileFlags = CoopBattleTileBackward | CoopBattleTileForward |
	CoopBattleTileExactPlace | CoopBattleTileFromFile |
	0x00040000u | 0x00100000u | 0x00200000u | 0x00800000u | 0x01000000u | 0x02000000u;

struct CoopBattleEvent
{
	std::uint64_t number = 0;
	// The server's clock in milliseconds.
	std::uint64_t at = 0;
	CoopBattleEventKind kind = CoopBattleEventKind::None;
	std::uint8_t flags = 0;
	// Tile: the layer it is drawn on. Marks: 1 on a roof.
	std::int8_t level = 0;
	std::int32_t grid = -1;
	// Where exactly, in cells and in pixels above the ground.
	std::int16_t x = 0;
	std::int16_t y = 0;
	std::int16_t z = 0;
	// The number of a sound, a tile picture or an item.
	std::uint32_t what = 0;
	// SoundEnd: the event number of the sound, its low half.
	std::uint32_t mover = 0;
	CoopBattleMoverLook look = CoopBattleMoverLook::None;
	CoopBattleLight light = CoopBattleLight::None;
	std::uint32_t tileFlags = 0;
	std::int16_t delay = 0;
	std::int16_t frame = 0;
	// The frame it turns see-through at; 0 for never.
	std::uint8_t clearFrame = 0;
	std::uint8_t direction = 0;
	std::uint8_t volume = 0;
	std::uint8_t loops = 0;
	std::uint16_t actorSlot = 0;
	std::uint32_t actorIncarnation = 0;
	std::int32_t amount = 0;
	std::string name;
};

inline bool operator==(const CoopBattleEvent& a, const CoopBattleEvent& b)
{
	return a.number == b.number && a.at == b.at && a.kind == b.kind && a.flags == b.flags && a.level == b.level &&
		a.grid == b.grid && a.x == b.x && a.y == b.y && a.z == b.z && a.what == b.what && a.mover == b.mover &&
		a.look == b.look && a.light == b.light && a.tileFlags == b.tileFlags && a.delay == b.delay && a.frame == b.frame &&
		a.clearFrame == b.clearFrame && a.direction == b.direction && a.volume == b.volume && a.loops == b.loops &&
		a.actorSlot == b.actorSlot && a.actorIncarnation == b.actorIncarnation && a.amount == b.amount && a.name == b.name;
}
inline bool operator!=(const CoopBattleEvent& a, const CoopBattleEvent& b) { return !(a == b); }

constexpr bool IsCoopBattleMover(CoopBattleEventKind kind) noexcept
{
	return kind == CoopBattleEventKind::MoverStart || kind == CoopBattleEventKind::MoverAt ||
		kind == CoopBattleEventKind::MoverEnd;
}
constexpr bool IsCoopBattleCamera(CoopBattleEventKind kind) noexcept
{
	return kind == CoopBattleEventKind::CameraToPerson || kind == CoopBattleEventKind::CameraToPlace ||
		kind == CoopBattleEventKind::CameraToSelected;
}

// A file of the game itself, never a path out of it.
inline bool ValidCoopBattleEventName(const std::string& name) noexcept
{
	if (name.empty() || name.size() > MaximumCoopBattleEventName || name.front() == '\\' || name.front() == '/') return false;
	for (std::size_t i = 0; i < name.size(); ++i)
	{
		const unsigned char c = static_cast<unsigned char>(name[i]);
		if (c < 0x20 || c > 0x7E || c == ':' || (c == '.' && i && name[i - 1] == '.')) return false;
	}
	return true;
}

inline bool ValidCoopBattleEvent(const CoopBattleEvent& e) noexcept
{
	using Kind = CoopBattleEventKind;
	const bool place = e.grid >= 0 && e.grid < 1000000;
	const bool person = e.actorIncarnation != 0;
	const bool named = (e.flags & CoopBattleFlag::Named) != 0;
	if (!e.number || e.kind == Kind::None || e.kind > Kind::Last) return false;
	switch (e.kind)
	{
		case Kind::Sound:
			return e.flags < 32 && (named ? ValidCoopBattleEventName(e.name) : e.what < 0xFFFFu) && e.loops >= 1 && e.loops <= MaximumCoopBattleSoundLoops &&
				e.volume <= 127 && ((e.flags & CoopBattleFlag::Placed) == 0 || place) &&
				((e.flags & CoopBattleFlag::Voice) == 0 || named);
		case Kind::SoundEnd: return !e.flags && e.mover;
		case Kind::Tile:
			return e.flags < 4 && place && e.level >= 1 && e.level <= 7 && !(e.tileFlags & ~CoopBattleTileFlags) &&
				named == ((e.tileFlags & CoopBattleTileFromFile) != 0) && (named ? ValidCoopBattleEventName(e.name) : e.what < 0xFFFFu) &&
				(e.tileFlags & (CoopBattleTileBackward | CoopBattleTileForward)) != 0 && e.delay >= 0 && e.frame >= 0 && e.direction < 8 && e.light <= CoopBattleLight::Last;
		case Kind::MoverStart:
			return e.flags < 4 && e.mover && e.look > CoopBattleMoverLook::None && e.look <= CoopBattleMoverLook::Last &&
				e.what < 0xFFFFu && e.direction < 8;
		case Kind::MoverAt:
		case Kind::MoverEnd: return !e.flags && e.mover;
		case Kind::Light: return !e.flags && place && e.light > CoopBattleLight::None && e.light <= CoopBattleLight::Last && e.delay > 0;
		case Kind::PersonMark: return e.flags < 2 && place && person;
		case Kind::CameraToPerson: return e.flags < 4 && place && person;
		case Kind::PlaceMark:
		case Kind::ItemMark: return !e.flags && place && (e.level == 0 || e.level == 1);
		case Kind::CameraToPlace: return e.flags < 4 && place && ((e.flags & CoopBattleFlag::Own) == 0 || person);
		case Kind::CameraToSelected: return e.flags < 2;
		case Kind::Life: return e.flags < 2 && person && e.amount != 0 && e.amount > -10000 && e.amount < 10000;
		case Kind::None: break;
	}
	return false;
}

namespace CoopBattleEventWire
{
struct Writing
{
	CoopBookWriter& to;
	void u8(std::uint8_t& v) { to.u8(v); }
	void i8(std::int8_t& v) { to.i8(v); }
	void i16(std::int16_t& v) { to.i16(v); }
	void i32(std::int32_t& v) { to.i32(v); }
	void u16(std::uint16_t& v) { to.u16(v); }
	void u32(std::uint32_t& v) { to.u32(v); }
	void name(std::string& v)
	{
		to.u8(static_cast<std::uint8_t>(v.size()));
		to.raw(reinterpret_cast<const std::uint8_t*>(v.data()), v.size());
	}
};
struct Reading
{
	CoopBookReader& from;
	void u8(std::uint8_t& v) { v = from.u8(); }
	void i8(std::int8_t& v) { v = from.i8(); }
	void i16(std::int16_t& v) { v = from.i16(); }
	void i32(std::int32_t& v) { v = from.i32(); }
	void u16(std::uint16_t& v) { v = from.u16(); }
	void u32(std::uint32_t& v) { v = from.u32(); }
	void name(std::string& v)
	{
		std::uint8_t text[256] = {};
		const std::size_t size = from.u8();
		v.clear();
		if (from.raw(text, size)) v.assign(reinterpret_cast<const char*>(text), size);
	}
};

// One list of fields for both ways.
template <class Wire, class Number> void Small(Wire& wire, Number& number)
{
	std::uint16_t value = static_cast<std::uint16_t>(number);
	wire.u16(value);
	number = static_cast<Number>(value);
}
template <class Wire, class Choice> void Pick(Wire& wire, Choice& choice)
{
	std::uint8_t value = static_cast<std::uint8_t>(choice);
	wire.u8(value);
	choice = static_cast<Choice>(value);
}
template <class Wire> void Point(Wire& wire, CoopBattleEvent& e) { wire.i16(e.x); wire.i16(e.y); wire.i16(e.z); }
template <class Wire> void Person(Wire& wire, CoopBattleEvent& e) { wire.u16(e.actorSlot); wire.u32(e.actorIncarnation); }
template <class Wire> void Fields(Wire& wire, CoopBattleEvent& e)
{
	using Kind = CoopBattleEventKind;
	wire.u8(e.flags);
	switch (e.kind)
	{
		case Kind::Sound:
			if (e.flags & CoopBattleFlag::Named) wire.name(e.name); else Small(wire, e.what);
			if (e.flags & CoopBattleFlag::Placed) wire.i32(e.grid);
			if (e.flags & CoopBattleFlag::Voice) Person(wire, e);
			wire.u8(e.volume); wire.u8(e.loops);
			break;
		case Kind::SoundEnd: wire.u32(e.mover); break;
		case Kind::Tile:
			if (e.flags & CoopBattleFlag::Named) wire.name(e.name); else Small(wire, e.what);
			wire.i32(e.grid); wire.i8(e.level); Point(wire, e); wire.u32(e.tileFlags);
			wire.i16(e.delay); wire.i16(e.frame); wire.u8(e.clearFrame); wire.u8(e.direction); Pick(wire, e.light);
			break;
		case Kind::MoverStart: wire.u32(e.mover); Pick(wire, e.look); Small(wire, e.what); wire.u8(e.direction); Point(wire, e); break;
		case Kind::MoverAt:
		case Kind::MoverEnd: wire.u32(e.mover); Point(wire, e); break;
		case Kind::Light: wire.i32(e.grid); Pick(wire, e.light); wire.i16(e.delay); break;
		case Kind::PersonMark:
		case Kind::CameraToPerson: Person(wire, e); wire.i32(e.grid); break;
		case Kind::PlaceMark:
		case Kind::ItemMark: wire.i32(e.grid); wire.i8(e.level); break;
		case Kind::CameraToPlace:
			wire.i32(e.grid);
			if (e.flags & CoopBattleFlag::Own) Person(wire, e);
			break;
		case Kind::CameraToSelected: break;
		case Kind::Life: Person(wire, e); wire.i32(e.amount); break;
		case Kind::None: break;
	}
}
}

struct CoopBattleEventHead
{
	std::uint64_t world = 0;
	// The last number from before this world, and the newest one now.
	std::uint64_t before = 0;
	std::uint64_t newest = 0;
};

inline void WriteCoopBattleEventHead(CoopBookWriter& output, const CoopBattleEventHead& head)
{
	output.u8(CoopBattleEventVersion);
	output.u64(head.world); output.u64(head.before); output.u64(head.newest);
}
inline bool ReadCoopBattleEventHead(const std::vector<std::uint8_t>& bytes, CoopBattleEventHead& output) noexcept
{
	CoopBookReader input(bytes);
	CoopBattleEventHead head;
	const std::uint8_t version = input.u8();
	head.world = input.u64(); head.before = input.u64(); head.newest = input.u64();
	if (!input.done() || version != CoopBattleEventVersion || head.newest < head.before) return false;
	output = head;
	return true;
}

constexpr std::uint8_t CoopBattleEventPageOf(std::uint64_t number) noexcept
{
	return static_cast<std::uint8_t>(FirstCoopBattleEventPage + number / CoopBattleEventsPerPage % CoopBattleEventPages);
}

// Events of one block, in the order they happened.
struct CoopBattleEventPage
{
	std::uint64_t world = 0;
	// When the newest one happened.
	std::uint64_t time = 0;
	std::vector<CoopBattleEvent> events;
};

inline bool WriteCoopBattleEventPage(CoopBookWriter& output, const CoopBattleEventPage& page)
{
	if (page.events.empty() || page.events.size() > CoopBattleEventsPerPage) return false;
	const std::uint64_t block = page.events.front().number / CoopBattleEventsPerPage;
	std::uint64_t time = 0;
	for (std::size_t i = 0; i < page.events.size(); ++i)
	{
		const CoopBattleEvent& event = page.events[i];
		if (!ValidCoopBattleEvent(event) || event.number / CoopBattleEventsPerPage != block ||
			(i && event.number <= page.events[i - 1].number)) return false;
		time = (std::max)(time, event.at);
	}
	output.u8(CoopBattleEventVersion);
	output.u64(page.world); output.u64(time); output.u64(block);
	output.u16(static_cast<std::uint16_t>(page.events.size()));
	for (CoopBattleEvent event : page.events)
	{
		output.u8(static_cast<std::uint8_t>(event.number % CoopBattleEventsPerPage));
		output.u16(static_cast<std::uint16_t>((std::min)(time - event.at, std::uint64_t{0xFFFF})));
		output.u8(static_cast<std::uint8_t>(event.kind));
		CoopBattleEventWire::Writing wire{output};
		CoopBattleEventWire::Fields(wire, event);
	}
	return output.size() <= MaximumCoopBookPageBytes;
}

inline bool ReadCoopBattleEventPage(const std::vector<std::uint8_t>& bytes, CoopBattleEventPage& output)
{
	CoopBookReader input(bytes);
	CoopBattleEventPage page;
	const std::uint8_t version = input.u8();
	page.world = input.u64(); page.time = input.u64();
	const std::uint64_t block = input.u64();
	const std::size_t count = input.count(5);
	if (!input.ok() || version != CoopBattleEventVersion || !count || count > CoopBattleEventsPerPage ||
		block > UINT64_MAX / CoopBattleEventsPerPage - 1) return false;
	page.events.reserve(count);
	for (std::size_t i = 0; i < count; ++i)
	{
		CoopBattleEvent event;
		const std::uint8_t step = input.u8();
		const std::uint16_t before = input.u16();
		event.kind = static_cast<CoopBattleEventKind>(input.u8());
		CoopBattleEventWire::Reading wire{input};
		CoopBattleEventWire::Fields(wire, event);
		event.number = block * CoopBattleEventsPerPage + step;
		event.at = page.time - (std::min)(page.time, std::uint64_t{before});
		if (!input.ok() || step >= CoopBattleEventsPerPage || !ValidCoopBattleEvent(event) ||
			(i && event.number <= page.events.back().number)) return false;
		page.events.push_back(std::move(event));
	}
	if (!input.done()) return false;
	output = std::move(page);
	return true;
}

struct CoopBattleCountdown
{
	std::int32_t grid = -1;
	std::int8_t level = 0;
	// Turns to go: the fewer, the busier the circles.
	std::int8_t delay = 0;
};

inline void WriteCoopBattleCountdowns(CoopBookWriter& output, std::uint64_t world, const std::vector<CoopBattleCountdown>& bombs)
{
	const std::size_t count = (std::min)(bombs.size(), MaximumCoopBattleCountdowns);
	output.u8(CoopBattleEventVersion); output.u64(world); output.u16(static_cast<std::uint16_t>(count));
	for (std::size_t i = 0; i < count; ++i)
	{
		output.i32(bombs[i].grid); output.i8(bombs[i].level); output.i8(bombs[i].delay);
	}
}
inline bool ReadCoopBattleCountdowns(const std::vector<std::uint8_t>& bytes, std::uint64_t& world,
	std::vector<CoopBattleCountdown>& output)
{
	CoopBookReader input(bytes);
	const std::uint8_t version = input.u8();
	const std::uint64_t of = input.u64();
	const std::size_t count = input.count(6);
	if (!input.ok() || version != CoopBattleEventVersion || count > MaximumCoopBattleCountdowns) return false;
	std::vector<CoopBattleCountdown> bombs(count);
	for (CoopBattleCountdown& bomb : bombs)
	{
		bomb.grid = input.i32(); bomb.level = input.i8(); bomb.delay = input.i8();
		if (bomb.grid < 0 || bomb.level < 0 || bomb.level > 1 || bomb.delay <= 0 || bomb.delay > 120) return false;
	}
	if (!input.done()) return false;
	world = of;
	output = std::move(bombs);
	return true;
}

// Stock lets a player hear from which side an unseen sound comes and whether it is out of
// view, no more. So the place that travels is the middle of a square of twelve tiles.
constexpr std::int32_t CoopBattleHeardPlace(std::int32_t grid, std::int32_t columns, std::int32_t rows) noexcept
{
	constexpr std::int32_t Side = 12;
	if (columns <= 0 || rows <= 0 || grid < 0 || grid / columns >= rows) return -1;
	std::int32_t row = grid / columns / Side * Side + Side / 2;
	std::int32_t column = grid % columns / Side * Side + Side / 2;
	if (row >= rows) row = rows - 1;
	if (column >= columns) column = columns - 1;
	return row * columns + column;
}

// The server's events of the last seconds, and the pages of them for one player.
class CoopBattleEventLog
{
public:
	// A new world: nothing of the old one is shown in it.
	void begin(std::uint64_t world) { world_ = world; before_ = newest_; events_.clear(); }
	std::uint64_t world() const noexcept { return world_; }

	// The number it got; 0 for one that may not travel.
	std::uint64_t add(CoopBattleEvent event)
	{
		event.number = newest_ + 1;
		if (!ValidCoopBattleEvent(event)) return 0;
		++newest_;
		events_.push_back(std::move(event));
		// The ring is full: its oldest block makes room for the next one.
		if (events_.size() > CoopBattleEventsPerPage * (CoopBattleEventPages - 1)) dropBlock();
		return newest_;
	}
	const std::deque<CoopBattleEvent>& events() const noexcept { return events_; }

	// Whole blocks go, and only when all of them is old: a page changes when something
	// happens, never because time passes.
	void forget(std::uint64_t now)
	{
		while (!events_.empty())
		{
			const std::uint64_t block = events_.front().number / CoopBattleEventsPerPage;
			for (const CoopBattleEvent& event : events_)
			{
				if (event.number / CoopBattleEventsPerPage != block) break;
				if (event.at + CoopBattleEventKeptMs >= now) return;
			}
			dropBlock();
		}
	}

	// `knows(event)`: may this player see or hear it?
	template <class Knows> bool write(CoopBookPublisher& book, Knows knows) const
	{
		constexpr CoopBookChapter chapter = CoopBookChapter::BattleEvents;
		std::vector<CoopBattleEventPage> pages(CoopBattleEventPages);
		for (const CoopBattleEvent& event : events_)
		{
			if (!knows(event)) continue;
			pages[CoopBattleEventPageOf(event.number) - FirstCoopBattleEventPage].events.push_back(event);
		}
		CoopBookWriter bytes;
		WriteCoopBattleEventHead(bytes, {world_, before_, newest_});
		bool written = book.write(chapter, CoopBattleEventHeadPage, bytes.bytes());
		for (std::size_t i = 0; i < pages.size(); ++i)
		{
			CoopBattleEventPage& page = pages[i];
			page.world = world_;
			bytes.clear();
			if (!page.events.empty() && !WriteCoopBattleEventPage(bytes, page)) { bytes.clear(); written = false; }
			written = book.write(chapter, static_cast<std::uint8_t>(FirstCoopBattleEventPage + i), bytes.bytes()) && written;
		}
		return written;
	}

private:
	void dropBlock()
	{
		const std::uint64_t block = events_.front().number / CoopBattleEventsPerPage;
		while (!events_.empty() && events_.front().number / CoopBattleEventsPerPage == block) events_.pop_front();
	}

	std::uint64_t world_ = 0;
	std::uint64_t before_ = 0;
	std::uint64_t newest_ = 0;
	std::deque<CoopBattleEvent> events_;
};
}

#endif
