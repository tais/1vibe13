#include "CoopBattleEventPlayer.h"

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

using namespace CoopSession;
namespace
{
int failures = 0;
void Check(int line, bool passed, const char* what)
{
	if (passed) return;
	++failures;
	std::printf("FAIL %d: %s\n", line, what);
}
#define CHECK(...) Check(__LINE__, __VA_ARGS__)

using Kind = CoopBattleEventKind;
constexpr std::uint64_t World = 41;
constexpr std::uint64_t Epoch = 9;
constexpr std::uint64_t Start = 100000;

CoopBattleEvent Event(Kind kind, std::uint64_t at = Start)
{
	CoopBattleEvent e;
	e.kind = kind;
	e.at = at;
	switch (kind)
	{
		case Kind::Sound: e.what = 12; e.flags = CoopBattleFlag::Placed | CoopBattleFlag::Fades; e.grid = 1234; e.volume = 65; e.loops = 1; break;
		case Kind::SoundEnd: e.mover = 12; break;
		case Kind::Tile:
			e.what = 77; e.grid = 1234; e.level = 4; e.x = -5; e.y = 1605; e.z = 40; e.tileFlags = CoopBattleTileForward | CoopBattleTileExactPlace;
			e.delay = 80; e.frame = 2; e.clearFrame = 5; e.direction = 3; e.light = CoopBattleLight::Large;
			break;
		case Kind::MoverStart: e.mover = 5; e.look = CoopBattleMoverLook::Item; e.what = 300; e.direction = 7; e.x = 100; e.y = 200; e.z = 30; break;
		case Kind::MoverAt:
		case Kind::MoverEnd: e.mover = 5; e.x = 110; e.y = 205; e.z = 28; break;
		case Kind::Light: e.grid = 99; e.light = CoopBattleLight::Small; e.delay = 150; break;
		case Kind::PersonMark:
		case Kind::CameraToPerson: e.flags = 1; e.grid = 88; e.actorSlot = 21; e.actorIncarnation = 4; break;
		case Kind::PlaceMark:
		case Kind::ItemMark: e.grid = 88; e.level = 1; break;
		case Kind::CameraToPlace: e.grid = 88; e.flags = CoopBattleFlag::Slide; break;
		case Kind::CameraToSelected: e.flags = CoopBattleFlag::Slide; break;
		case Kind::Life: e.actorSlot = 21; e.actorIncarnation = 4; e.amount = -12; break;
		case Kind::None: break;
	}
	return e;
}
std::vector<CoopBattleEvent> OneOfEach()
{
	std::vector<CoopBattleEvent> all;
	for (int kind = 1; kind <= static_cast<int>(Kind::Last); ++kind) all.push_back(Event(static_cast<Kind>(kind), Start + kind));
	auto voice = Event(Kind::Sound);
	voice.flags = CoopBattleFlag::Named | CoopBattleFlag::Placed | CoopBattleFlag::Voice | CoopBattleFlag::Cuts;
	voice.what = 0; voice.name = "BATTLESNDS\\021_HIT1.WAV"; voice.actorSlot = 21; voice.actorIncarnation = 4; voice.at = Start + 20;
	all.push_back(voice);
	auto file = Event(Kind::Tile);
	file.flags = CoopBattleFlag::Named; file.what = 0; file.name = "TILECACHE\\WAT_EXP.STI";
	file.tileFlags = CoopBattleTileBackward | CoopBattleTileFromFile; file.at = Start + 21;
	all.push_back(file);
	auto miss = Event(Kind::CameraToPlace, Start + 22);
	miss.flags = CoopBattleFlag::Own; miss.actorSlot = 21; miss.actorIncarnation = 4;
	all.push_back(miss);
	auto piece = Event(Kind::MoverStart, Start + 23);
	piece.flags = CoopBattleFlag::Tracer | CoopBattleFlag::Fragment;
	all.push_back(piece);
	for (std::size_t i = 0; i < all.size(); ++i) all[i].number = 640 + i;
	return all;
}

void EveryKindComesBack()
{
	CoopBattleEventPage page;
	page.world = World;
	page.events = OneOfEach();
	CoopBookWriter bytes;
	CoopBattleEventPage back;
	CHECK(WriteCoopBattleEventPage(bytes, page) && ReadCoopBattleEventPage(bytes.bytes(), back) && back.world == World &&
		back.time == Start + 23 && back.events == page.events, "every kind of event comes back as it was");
	for (std::size_t size = 0; size < bytes.size(); ++size)
	{
		const std::vector<std::uint8_t> cut(bytes.bytes().begin(), bytes.bytes().begin() + static_cast<std::ptrdiff_t>(size));
		CHECK(!ReadCoopBattleEventPage(cut, back), "a page cut short is refused");
	}
	auto longer = bytes.bytes();
	longer.push_back(0);
	CHECK(!ReadCoopBattleEventPage(longer, back), "so is one with something behind it");
	// Whatever a broken line makes of it: refused, or an event the client may play.
	for (std::size_t at = 0; at < bytes.size(); ++at)
		for (const std::uint8_t with : {0x00, 0x01, 0x80, 0xFF})
		{
			auto broken = bytes.bytes();
			broken[at] ^= with ? with : broken[at];
			CoopBattleEventPage odd;
			if (!ReadCoopBattleEventPage(broken, odd)) continue;
			bool fine = !odd.events.empty() && odd.events.size() <= CoopBattleEventsPerPage;
			for (const CoopBattleEvent& event : odd.events) fine = fine && ValidCoopBattleEvent(event);
			CHECK(fine, "broken bytes never give an event that is not valid");
		}
	auto version = bytes.bytes();
	version[0] = CoopBattleEventVersion + 1;
	CHECK(!ReadCoopBattleEventPage(version, back), "another version is refused");
	CHECK(!ReadCoopBattleEventPage({}, back), "no bytes are no page");

	auto other = page;
	other.events.back().number = 704;
	bytes.clear();
	CHECK(!WriteCoopBattleEventPage(bytes, other), "a number of another block has no place on the page");
	other = page;
	std::swap(other.events[0].number, other.events[1].number);
	bytes.clear();
	CHECK(!WriteCoopBattleEventPage(bytes, other), "numbers go up");
	other.events.clear();
	bytes.clear();
	CHECK(!WriteCoopBattleEventPage(bytes, other), "an empty block is no page");
}

void WhatMayNotTravel()
{
	const auto valid = [](CoopBattleEvent e) { e.number = 1; return ValidCoopBattleEvent(e); };
	CHECK(valid(Event(Kind::Tile)), "an animation that only looks like something may travel");
	// ANITILE_EXPLOSION, _RELEASE_ATTACKER_WHEN_DONE, _DOOR, _LOOPING, _EXISTINGTILE, _SMOKE_EFFECT and _LIGHT among them.
	for (unsigned bit = 0; bit < 32; ++bit)
	{
		auto e = Event(Kind::Tile);
		if (CoopBattleTileFlags & (1u << bit)) continue;
		e.tileFlags |= 1u << bit;
		CHECK(!valid(e), "one that hurts, ends an attack or never stops may not");
	}
	auto still = Event(Kind::Tile);
	still.tileFlags = CoopBattleTileExactPlace;
	CHECK(!valid(still), "nor one that has no end because it does not move on");
	for (const char* const name : {"", "C:\\BOOT.INI", "..\\..\\SECRET", "SOUNDS\\..\\..\\X", "\\\\HOST\\SHARE", "/etc/passwd", "A\nB"})
	{
		auto e = Event(Kind::Sound);
		e.flags |= CoopBattleFlag::Named; e.name = name;
		CHECK(!valid(e), "a file outside the game is refused");
	}
	auto name = Event(Kind::Sound);
	name.flags |= CoopBattleFlag::Named; name.name.assign(MaximumCoopBattleEventName + 1, 'A');
	CHECK(!valid(name), "a name has an end");
	name.name.pop_back();
	CHECK(valid(name), "the longest name fits");
	auto loops = Event(Kind::Sound);
	loops.loops = 0;
	CHECK(!valid(loops), "a sound without an end stays on the server");
	loops.loops = MaximumCoopBattleSoundLoops;
	CHECK(valid(loops), "a turret may turn for long");
	++loops.loops;
	CHECK(!valid(loops), "but not longer than stock's");
	auto end = Event(Kind::SoundEnd);
	end.mover = 0;
	CHECK(!valid(end), "what ends is a sound that began");
	auto miss = Event(Kind::CameraToPlace);
	miss.flags = CoopBattleFlag::Own;
	CHECK(!valid(miss), "a missed shot is somebody's");
	auto off = Event(Kind::Light);
	off.grid = -1;
	CHECK(!valid(off), "no light off the map");
	auto nobody = Event(Kind::Life);
	nobody.actorIncarnation = 0;
	CHECK(!valid(nobody), "life is somebody's");
	CHECK(!valid(Event(Kind::None)) && !ValidCoopBattleEvent(Event(Kind::Life)), "no kind or no number is no event");
}

void HeadAndCountdowns()
{
	CoopBookWriter bytes;
	WriteCoopBattleEventHead(bytes, {World, 63, 700});
	CoopBattleEventHead head;
	CHECK(ReadCoopBattleEventHead(bytes.bytes(), head) && head.world == World && head.before == 63 && head.newest == 700, "the head comes back");
	auto cut = bytes.bytes();
	cut.pop_back();
	CHECK(!ReadCoopBattleEventHead(cut, head) && !ReadCoopBattleEventHead({}, head), "a broken head is refused");
	bytes.clear();
	WriteCoopBattleEventHead(bytes, {World, 701, 700});
	CHECK(!ReadCoopBattleEventHead(bytes.bytes(), head), "the newest number is never below the first");

	const std::vector<CoopBattleCountdown> bombs{{500, 0, 3}, {25599, 1, 12}};
	bytes.clear();
	WriteCoopBattleCountdowns(bytes, World, bombs);
	std::vector<CoopBattleCountdown> back;
	std::uint64_t world = 0;
	CHECK(ReadCoopBattleCountdowns(bytes.bytes(), world, back) && world == World && back.size() == 2 && back[0].grid == 500 &&
		back[0].delay == 3 && back[1].level == 1 && back[1].delay == 12, "the bombs that count down come back");
	for (const std::size_t at : {std::size_t(9), std::size_t(14), std::size_t(15), std::size_t(16)})
	{
		auto broken = bytes.bytes();
		broken[at] = 0xF0;
		CHECK(!ReadCoopBattleCountdowns(broken, world, back) && back.size() == 2, "broken ones are refused and change nothing");
	}
	bytes.clear();
	WriteCoopBattleCountdowns(bytes, World, std::vector<CoopBattleCountdown>(1000, {1, 0, 1}));
	CHECK(ReadCoopBattleCountdowns(bytes.bytes(), world, back) && back.size() == MaximumCoopBattleCountdowns, "a minefield of them has a limit");
}

void HeardPlaces()
{
	const std::int32_t from = 53 * 160 + 40;
	const std::int32_t heard = CoopBattleHeardPlace(from, 160, 160);
	CHECK(heard == 54 * 160 + 42, "the middle of a square of twelve tiles");
	bool same = true, close = true;
	for (int row = 48; row < 60; ++row)
		for (int column = 36; column < 48; ++column) same = same && CoopBattleHeardPlace(row * 160 + column, 160, 160) == heard;
	CHECK(same, "from everywhere in the square it is the same place, so it tells no more than that");
	for (std::int32_t grid = 0; grid < 160 * 160; ++grid)
	{
		const std::int32_t place = CoopBattleHeardPlace(grid, 160, 160);
		const int rows = place / 160 - grid / 160, columns = place % 160 - grid % 160;
		close = close && place >= 0 && place < 160 * 160 && rows >= -6 && rows <= 6 && columns >= -6 && columns <= 6;
	}
	CHECK(close, "always on the map and on the right side of the screen");
	CHECK(CoopBattleHeardPlace(-1, 160, 160) == -1 && CoopBattleHeardPlace(160 * 160, 160, 160) == -1 &&
		CoopBattleHeardPlace(5, 0, 0) == -1, "nowhere stays nowhere");
}

// The server's book for one player, their line, and what their computer plays.
struct Table
{
	CoopBattleEventLog log;
	CoopBookPublisher book;
	std::unique_ptr<CoopBookStore> store = std::make_unique<CoopBookStore>();
	std::unique_ptr<CoopBattleEventPlayer> player = std::make_unique<CoopBattleEventPlayer>();
	std::array<std::uint64_t, 256> read{};
	TransportPeer line;
	std::size_t largest = 0, most = 0;
	std::vector<CoopBattleEvent> played;

	Table() { line.value = 1; log.begin(World); }
	template <class Knows> bool send(Knows knows)
	{
		const bool written = log.write(book, knows);
		std::size_t sent = 0;
		bool received = true;
		book.flush(line, Epoch, [&](const std::uint8_t* bytes, std::size_t size) {
			largest = (std::max)(largest, size);
			sent += size;
			received = store->receive(bytes, size, Epoch) && received;
			return true;
		});
		most = (std::max)(most, sent);
		return written && received;
	}
	bool send() { return send([](const CoopBattleEvent&) { return true; }); }
	void play(std::uint64_t now)
	{
		CoopBattleEventHead head;
		const CoopBookPage* const first = store->page(CoopBookChapter::BattleEvents, CoopBattleEventHeadPage);
		if (!first || !ReadCoopBattleEventHead(first->bytes, head)) { player->clear(); read = {}; return; }
		if (player->head(head)) read = {};
		for (unsigned i = FirstCoopBattleEventPage; i < FirstCoopBattleEventPage + unsigned(CoopBattleEventPages); ++i)
		{
			const CoopBookPage* const page = store->page(CoopBookChapter::BattleEvents, static_cast<std::uint8_t>(i));
			CoopBattleEventPage events;
			if (!page || page->revision == read[i] || !ReadCoopBattleEventPage(page->bytes, events)) continue;
			read[i] = page->revision;
			player->page(events, now);
		}
		CoopBattleEvent event;
		while (player->take(now, event)) played.push_back(event);
	}
	void reconnect()
	{
		store->disconnected();
		play(0);
		++line.value;
	}
};

void OnceAndInOrder()
{
	auto table = std::make_unique<Table>();
	CHECK(table->send() && table->store->page(CoopBookChapter::BattleEvents, CoopBattleEventHeadPage) != nullptr, "the head is there before anything happens");
	table->play(Start);
	std::uint64_t now = Start;
	std::size_t added = 0;
	// Much more than the ring holds.
	for (int step = 0; step < 1000; ++step, now += 50)
	{
		for (int i = 0; i < 5; ++i, ++added)
		{
			auto e = Event(Kind::Sound, now);
			e.what = static_cast<std::uint32_t>(added % 300);
			CHECK(table->log.add(e) == added + 1, "each event gets the next number");
		}
		table->log.forget(now);
		CHECK(table->send(), "every page is written and arrives");
		table->play(now);
	}
	CHECK(table->log.add(Event(Kind::None, now)) == 0, "what may not travel gets none");
	table->play(now + 1000);
	bool order = table->played.size() == added;
	for (std::size_t i = 0; order && i < added; ++i)
		order = table->played[i].what == i % 300 && (!i || table->played[i].number > table->played[i - 1].number);
	CHECK(order, "each event is played once, in the order in which it happened");
	CHECK(table->log.events().size() < added && table->log.events().size() <= CoopBattleEventsPerPage * CoopBattleEventPages, "old ones are forgotten");

	const auto pages = [&] {
		int count = 0;
		for (unsigned i = 1; i <= CoopBattleEventPages; ++i)
			count += table->store->page(CoopBookChapter::BattleEvents, static_cast<std::uint8_t>(i)) != nullptr;
		return count;
	};
	const auto before = table->book.revision(CoopBookChapter::BattleEvents, CoopBattleEventPageOf(table->log.events().back().number));
	table->log.forget(now + 100);
	(void)table->send();
	CHECK(table->book.revision(CoopBookChapter::BattleEvents, CoopBattleEventPageOf(table->log.events().back().number)) == before,
		"no page changes because time passes");
	CHECK(pages() > 0, "the last seconds are still there");
	table->log.forget(now + 2 * CoopBattleEventKeptMs);
	(void)table->send();
	CHECK(pages() == 0, "after a while the pages are taken away");
}

void NothingOldAfterRejoin()
{
	auto table = std::make_unique<Table>();
	(void)table->send();
	table->play(Start);
	for (int i = 0; i < 100; ++i) table->log.add(Event(Kind::Sound, Start + i));
	(void)table->send();
	table->play(Start + 5000);
	table->play(Start + 5300);
	CHECK(table->played.size() == 100, "what is on its way arrives, however slow the line");
	table->reconnect();
	for (int i = 0; i < 30; ++i) table->log.add(Event(Kind::Tile, Start + 5400));
	(void)table->send();
	table->play(Start + 5500);
	table->play(Start + 9000);
	CHECK(table->played.size() == 100, "after a break nothing old is played, though the server still has it");
	table->log.add(Event(Kind::Light, Start + 9000));
	(void)table->send();
	table->play(Start + 9000);
	table->play(Start + 9000 + CoopBattleEventPlayer::DelayMs);
	CHECK(table->played.size() == 101 && table->played.back().kind == Kind::Light, "what happens from then on is");

	table->log.add(Event(Kind::Sound, Start + 9100));
	table->log.begin(World + 1);
	table->log.add(Event(Kind::Sound, Start + 9200));
	table->log.add(Event(Kind::Life, Start + 9201));
	(void)table->send();
	table->play(Start + 9200);
	table->play(Start + 9500);
	CHECK(table->played.size() == 103 && table->player->world() == World + 1 && table->played.back().kind == Kind::Life,
		"in another sector the old one's events are gone and none of the new is missed");

	// Another server's numbers begin at one again.
	auto other = std::make_unique<Table>();
	other->player = std::move(table->player);
	(void)other->send();
	other->play(Start + 9600);
	other->log.add(Event(Kind::Sound, Start + 9700));
	(void)other->send();
	other->play(Start + 9700);
	other->play(Start + 9900);
	CHECK(other->played.size() == 1, "another server is followed from its own first event");
}

void OnlyWhatThePlayerMayKnow()
{
	auto table = std::make_unique<Table>();
	(void)table->send();
	table->play(Start);
	for (int i = 0; i < 10; ++i) table->log.add(Event(i % 2 ? Kind::CameraToPerson : Kind::Life, Start + i));
	const auto knows = [](const CoopBattleEvent& event) { return !IsCoopBattleCamera(event.kind); };
	(void)table->send(knows);
	table->play(Start);
	table->play(Start + 500);
	bool none = table->played.size() == 5;
	for (const CoopBattleEvent& event : table->played) none = none && event.kind == Kind::Life;
	CHECK(none, "what a player may not know is not on their page, and the rest is not held up by the gap");
}

void ALoudMinuteFits()
{
	auto table = std::make_unique<Table>();
	(void)table->send();
	table->play(Start);
	std::uint64_t now = Start;
	std::uint32_t mover = 0;
	std::size_t added = 0;
	// Two seconds of a machine gun and a chain of explosions, as thick as the server's
	// recorder lets them come: 48 fragments at once, each explosion with sound and smoke.
	for (int step = 0; step < 40; ++step, now += 50)
	{
		for (int shot = 0; shot < 3; ++shot)
		{
			auto sound = Event(Kind::Sound, now);
			sound.flags |= CoopBattleFlag::Named; sound.name.assign(MaximumCoopBattleEventName, 'S');
			auto start = Event(Kind::MoverStart, now), end = Event(Kind::MoverEnd, now + 40);
			start.mover = end.mover = ++mover;
			table->log.add(sound); table->log.add(Event(Kind::Light, now)); table->log.add(start); table->log.add(end);
			table->log.add(Event(Kind::Tile, now + 40)); table->log.add(Event(Kind::Life, now + 41));
			added += 6;
		}
		for (int piece = 0; piece < 48; ++piece, ++added)
		{
			auto at = Event(Kind::MoverAt, now);
			at.mover = 1000 + static_cast<std::uint32_t>(piece);
			table->log.add(at);
		}
		auto burst = Event(Kind::Tile, now);
		burst.flags = CoopBattleFlag::Named; burst.name.assign(MaximumCoopBattleEventName, 'E'); burst.tileFlags |= CoopBattleTileFromFile;
		table->log.add(burst);
		++added;
		table->log.forget(now);
		CHECK(table->send(), "a long burst among explosions is written and arrives");
		table->play(now);
	}
	table->play(now + 1000);
	CHECK(table->played.size() == added, "all of it is played");
	CHECK(table->largest <= CoopBookPageHeaderSize + MaximumCoopBookPageBytes / 2 && table->most <= CoopBookBytesPerFlush / 2,
		"and it stays far below what one message and one frame may carry");
}

void TheRhythm()
{
	auto player = std::make_unique<CoopBattleEventPlayer>();
	(void)player->head({World, 0, 0});
	const auto page = [&](std::uint64_t number, std::uint64_t at, Kind kind = Kind::Sound) {
		CoopBattleEventPage made;
		made.world = World; made.time = at;
		made.events.push_back(Event(kind, at));
		made.events.back().number = number;
		return made;
	};
	const auto plays = [&](std::uint64_t now) {
		CoopBattleEvent event;
		int count = 0;
		while (player->take(now, event)) ++count;
		return count;
	};
	// The player's clock runs 7000 ahead of the server's and the line takes 20.
	constexpr std::uint64_t Lag = 7020;
	player->page(page(1, 1000), 1000 + Lag);
	CHECK(plays(1000 + Lag) == 0 && plays(1000 + Lag + CoopBattleEventPlayer::DelayMs - 1) == 0 &&
		plays(1000 + Lag + CoopBattleEventPlayer::DelayMs) == 1, "an event waits a moment");
	// The next one was held up for 100: it still comes at its own time.
	player->page(page(2, 2000), 2000 + Lag + 100);
	CHECK(plays(2000 + Lag + 140) == 0 && plays(2000 + Lag + 155) == 1, "a slow message does not make the rhythm stumble");
	player->page(page(2, 2000), 2000 + Lag + 200);
	CHECK(plays(20000 + Lag) == 0, "the same page again plays nothing");
	player->page(page(3, 30000), 30000 + Lag);
	CHECK(plays(30000 + Lag + CoopBattleEventPlayer::DelayMs + CoopBattleEventPlayer::TooLateMs + 1) == 0,
		"whoever's computer stood still does not get the noise of it all at once");
	player->page(page(4, 40000, Kind::MoverStart), 40000 + Lag);
	CHECK(plays(40000 + Lag) == 1, "what flies is there before it is shown");
	auto foreign = page(5, 41000);
	foreign.world = World + 1;
	player->page(foreign, 41000 + Lag);
	CHECK(plays(42000 + Lag) == 0, "nothing of another world");
	player->page(page(5, 42000, Kind::SoundEnd), 42000 + Lag);
	CHECK(plays(42000 + Lag + CoopBattleEventPlayer::DelayMs + CoopBattleEventPlayer::TooLateMs + 1) == 1,
		"but what still turns is told to stop, however late");
	player->clear();
	player->page(page(6, 43000), 43000 + Lag);
	CHECK(!player->started() && plays(44000 + Lag) == 0, "nothing without a connection");
}

void TheWay()
{
	CoopBattlePath path;
	CoopBattlePath::Point at;
	CHECK(path.over(0) && !path.where(0, at) && path.first() == nullptr, "no way, no bullet");
	const auto point = [](Kind kind, std::uint64_t when, std::int16_t x, std::int16_t z) {
		auto e = Event(kind, when);
		e.x = x; e.y = 50; e.z = z;
		return e;
	};
	path.add(point(Kind::MoverStart, 1000, 100, 40));
	path.add(point(Kind::MoverAt, 1100, 200, 60));
	CHECK(!path.where(999, at) && !path.over(999), "not there before it is shot");
	CHECK(path.where(1050, at) && at.x == 150 && at.y == 50 && at.z == 50, "half way in time is half way there");
	CHECK(path.where(1500, at) && at.x == 200, "it waits for the server's next word");
	CHECK(!path.over(1100 + CoopBattlePath::LostMs) && path.over(1101 + CoopBattlePath::LostMs), "but not for ever");
	path.add(point(Kind::MoverEnd, 1200, 220, 0));
	path.add(point(Kind::MoverAt, 1300, 900, 0));
	CHECK(path.where(1150, at) && at.x == 210 && !path.where(1200, at) && path.over(1200), "and it is gone where it hits");
	CHECK(path.first() && path.first()->x == 100, "where it came from stays known");
}
}

int main()
{
	EveryKindComesBack();
	WhatMayNotTravel();
	HeadAndCountdowns();
	HeardPlaces();
	OnceAndInOrder();
	NothingOldAfterRejoin();
	OnlyWhatThePlayerMayKnow();
	ALoudMinuteFits();
	TheRhythm();
	TheWay();
	if (!failures) std::printf("coop battle events tests passed\n");
	return failures ? 1 : 0;
}
