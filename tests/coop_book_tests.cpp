#include "CoopAssignments.h"
#include "CoopBookServer.h"

#include <cstdio>
#include <memory>
#include <string>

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

constexpr std::uint64_t Epoch = 77;
constexpr std::uint16_t Greet = CoopBookOrderKind(CoopBookChapter::Chat, 1);
constexpr std::uint16_t Refuse = CoopBookOrderKind(CoopBookChapter::Chat, 2);

int greeted = 0;
std::uint32_t weather = 0, houses = 0;
bool brokenPen = false;
// The large pictures come behind the answers, and every number has a page of its own.
static_assert(static_cast<unsigned>(CoopBookChapter::Orders) == 39 && static_cast<unsigned>(CoopBookChapter::Last) == 63 &&
	static_cast<unsigned>(CoopBookChapter::Options) < static_cast<unsigned>(CoopBookChapter::Orders));

CoopBookAnswer RunGreet(const CoopBookView& view, const CoopBookOrder& order)
{
	CoopBookReader read(order.bytes);
	const std::wstring word = read.text();
	if (!read.done()) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	++greeted;
	return MakeCoopBookAnswer(view.timeLeader ? CoopBookOutcome::Applied : CoopBookOutcome::Refused, word.c_str(), 5);
}
// Builds one house on what the player saw.
CoopBookAnswer RunBuild(const CoopBookView& view, const CoopBookOrder& order)
{
	if (!view.sawLatest(order, CoopBookChapter::Shop)) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
	++houses;
	return MakeCoopBookAnswer(CoopBookOutcome::Applied);
}
CoopBookAnswer RunRefuse(const CoopBookView&, const CoopBookOrder&) { return MakeCoopBookAnswer(CoopBookOutcome::Refused, L"No."); }

void WriteWeather(const CoopBookView& view, CoopBookPublisher& book)
{
	CoopBookWriter page;
	page.u32(weather);
	page.flag(view.timeLeader);
	(void)book.write(CoopBookChapter::Atmosphere, 0, page.bytes());
}

void WriteHouses(const CoopBookView&, CoopBookPublisher& book)
{
	CoopBookWriter page;
	page.u32(houses);
	if (brokenPen) throw 1;
	(void)book.write(CoopBookChapter::Shop, 0, page.bytes());
}

constexpr std::uint16_t Build = CoopBookOrderKind(CoopBookChapter::Shop, 1);
const std::vector<CoopBookChapterRow> Chapters{{CoopBookChapter::Atmosphere, 0, &WriteWeather}};
const std::vector<CoopBookChapterRow> Slow{{CoopBookChapter::Shop, 250, &WriteHouses}};
const std::vector<CoopBookOrderRow> Orders{{Greet, &RunGreet}, {Refuse, &RunRefuse}, {Build, &RunBuild}};

PeerIdentity Player(std::uint8_t number)
{
	PeerIdentity player{};
	player[0] = number;
	return player;
}

void Fields()
{
	CoopBookWriter write;
	write.u8(0xFE); write.flag(true); write.u16(0xBEEF); write.u32(0xDEADBEEFu); write.u64(0x0123456789ABCDEFull);
	write.i8(-3); write.i16(-300); write.i32(-70000);
	write.text(L"Fatima: \u201Chello\u201D");
	write.text(L"");
	write.text(nullptr);
	write.u16(2); write.u32(1); write.u32(2);
	CoopBookReader read(write.bytes());
	CHECK(read.u8() == 0xFE && read.flag() && read.u16() == 0xBEEF && read.u32() == 0xDEADBEEFu &&
		read.u64() == 0x0123456789ABCDEFull, "unsigned fields come back");
	CHECK(read.i8() == -3 && read.i16() == -300 && read.i32() == -70000, "signed fields come back");
	CHECK(read.text() == L"Fatima: \u201Chello\u201D" && read.text().empty() && read.text().empty(), "text comes back");
	CHECK(read.count(4) == 2 && read.u32() == 1 && read.u32() == 2 && read.done(), "rows come back and nothing is left");
	CHECK(read.u8() == 0 && !read.ok() && !read.done(), "a read past the end gives zero and stays failed");

	CoopBookWriter longer;
	longer.text(std::wstring(600, L'x').c_str(), 10);
	CoopBookReader cut(longer.bytes());
	CHECK(cut.text() == std::wstring(10, L'x'), "text stops at its limit");
	CoopBookReader narrow(longer.bytes());
	CHECK(narrow.text(9).empty() && !narrow.ok(), "text over the reader's limit is no text");

	const std::vector<std::uint8_t> manyRows{0xFF, 0xFF, 1, 2, 3, 4};
	CoopBookReader rows(manyRows);
	CHECK(rows.count(4) == 0 && !rows.ok(), "more rows than there are bytes for");
	const std::vector<std::uint8_t> badFlag{2};
	CoopBookReader flag(badFlag);
	CHECK(!flag.flag() && !flag.done(), "a flag is 0 or 1");
	const std::vector<std::uint8_t> zeroInText{2, 0, 'a', 0, 0, 0};
	CoopBookReader zero(zeroInText);
	CHECK(zero.text().empty() && !zero.ok(), "no zero inside a text");
	CoopBookReader none(nullptr, 5);
	CHECK(none.done() && none.u8() == 0 && !none.ok(), "no bytes at all");
	if (sizeof(wchar_t) > 2)
	{
		std::wstring face(1, static_cast<wchar_t>(0x1F600));
		CoopBookWriter wide;
		wide.text(face.c_str());
		CoopBookReader back(wide.bytes());
		CHECK(wide.size() == 6 && back.text() == face && back.done(), "a character of two units comes back as one");
	}
	// Half a character, alone, before others and at the end.
	const wchar_t halves[] = {static_cast<wchar_t>(0xD83D), L'a', static_cast<wchar_t>(0xDE00), L'b', static_cast<wchar_t>(0xD83D), 0};
	const wchar_t whole[] = {static_cast<wchar_t>(0xFFFD), L'a', static_cast<wchar_t>(0xFFFD), L'b', static_cast<wchar_t>(0xFFFD), 0};
	CoopBookWriter torn;
	torn.text(halves);
	CoopBookReader mended(torn.bytes());
	CHECK(mended.text() == whole && mended.done(), "half a character does not spoil the page");
}

void Codec()
{
	CoopBookPage page;
	page.sessionEpoch = Epoch; page.revision = 3; page.chapter = CoopBookChapter::Shop; page.number = 9;
	page.bytes = {1, 2, 3};
	std::vector<std::uint8_t> wire;
	CoopBookPage back;
	CHECK(EncodeCoopBookPage(page, wire) && wire.size() == CoopBookPageHeaderSize + 3 && ValidCoopBookPageWireSize(wire.size()) &&
		DecodeCoopBookPage(wire.data(), wire.size(), back) && back.sessionEpoch == Epoch && back.revision == 3 &&
		back.chapter == CoopBookChapter::Shop && back.number == 9 && back.bytes == page.bytes, "a page comes back");
	for (const std::size_t at : {std::size_t(0), std::size_t(4), std::size_t(24), std::size_t(28)})
	{
		auto broken = wire;
		broken[at] ^= 0x40;
		CHECK(!DecodeCoopBookPage(broken.data(), broken.size(), back), "a page with a wrong header is refused");
	}
	auto noChapter = wire;
	noChapter[6] = 0;
	CHECK(!DecodeCoopBookPage(noChapter.data(), noChapter.size(), back) &&
		!DecodeCoopBookPage(wire.data(), wire.size() - 1, back) && !DecodeCoopBookPage(wire.data(), 5, back) &&
		!DecodeCoopBookPage(nullptr, wire.size(), back), "a page without a chapter or cut short is refused");
	page.bytes.assign(MaximumCoopBookPageBytes, 7);
	CHECK(EncodeCoopBookPage(page, wire) && DecodeCoopBookPage(wire.data(), wire.size(), back), "the largest page fits");
	page.bytes.push_back(7);
	CHECK(!EncodeCoopBookPage(page, wire), "a larger one is no page");

	CoopBookOrder order;
	order.sessionEpoch = Epoch; order.number = 4; order.seen = 11; order.kind = Greet; order.bytes = {9};
	CoopBookOrder orderBack;
	CHECK(EncodeCoopBookOrder(order, wire) && ValidCoopBookOrderWireSize(wire.size()) &&
		DecodeCoopBookOrder(wire.data(), wire.size(), orderBack) && orderBack.number == 4 && orderBack.seen == 11 &&
		orderBack.kind == Greet && orderBack.bytes == order.bytes, "an order comes back");
	CHECK(CoopBookOrderChapter(Greet) == CoopBookChapter::Chat && Greet != Refuse, "a kind names its chapter");
	auto broken = wire;
	broken[36] = 1;
	CHECK(!DecodeCoopBookOrder(broken.data(), broken.size(), orderBack) &&
		!DecodeCoopBookOrder(wire.data(), wire.size() - 1, orderBack), "a broken order is refused");
	order.number = 0;
	CHECK(!EncodeCoopBookOrder(order, wire), "an order has a number");
	order.number = 4; order.kind = 3;
	CHECK(!EncodeCoopBookOrder(order, wire), "an order has a chapter");
	order.kind = Greet; order.bytes.assign(MaximumCoopBookOrderBytes + 1, 0);
	CHECK(!EncodeCoopBookOrder(order, wire), "an order has a limit");
}

// One player's line: what the server sends reaches the client's store.
struct Line
{
	CoopBookServer& server;
	CoopBookView view;
	CoopBookStore client;
	TransportPeer transport;
	bool full = false;
	int pages = 0;
	std::uint64_t now = 1000;
	const std::vector<CoopBookChapterRow>* chapters = &Chapters;

	void frame()
	{
		now += 16;
		server.publish(view, transport, Epoch, now, *chapters, [this](const std::uint8_t* bytes, std::size_t size) {
			if (full) return false;
			++pages;
			CHECK(client.receive(bytes, size, Epoch), "the client takes every page the server sends");
			return true;
		});
	}
	std::vector<std::uint8_t> order(std::uint16_t kind, const wchar_t* word, std::uint64_t seen = 0)
	{
		CoopBookWriter write;
		write.text(word);
		CoopBookOrder value;
		value.sessionEpoch = Epoch; value.kind = kind; value.bytes = write.bytes(); value.seen = seen;
		std::vector<std::uint8_t> wire;
		CHECK(client.prepare(value) && EncodeCoopBookOrder(value, wire), "the client may order");
		client.sent(value);
		return wire;
	}
	bool arrive(const std::vector<std::uint8_t>& wire, bool runs = true)
	{
		return server.receive(view, wire.data(), wire.size(), Epoch, *chapters, Orders, runs);
	}
	void reconnect(std::uint64_t id)
	{
		client.disconnected();
		transport.value = id;
	}
};

void Session()
{
	auto server = std::make_unique<CoopBookServer>();
	auto ann = std::make_unique<Line>(Line{*server}), ben = std::make_unique<Line>(Line{*server});
	ann->view.player = Player(1); ann->view.timeLeader = true; ann->transport.value = 1;
	ben->view.player = Player(2); ben->transport.value = 2;

	CHECK(!ann->client.canOrder(), "no order before the server said which number is next");
	ann->frame(); ben->frame();
	CHECK(ann->pages == 2 && ann->client.canOrder(), "the first frame brings the weather and the order page");
	const CoopBookPage* const annPage = ann->client.page(CoopBookChapter::Atmosphere);
	const CoopBookPage* const benPage = ben->client.page(CoopBookChapter::Atmosphere);
	CHECK(annPage && benPage && annPage->bytes != benPage->bytes, "each player has a page of their own");
	ann->frame(); ann->frame();
	CHECK(ann->pages == 2, "what did not change is not sent again");
	weather = 4;
	const auto before = ann->client.changes(CoopBookChapter::Atmosphere);
	ann->full = true; ann->frame();
	CHECK(ann->pages == 2 && ann->client.changes(CoopBookChapter::Atmosphere) == before, "a full line brings nothing");
	ann->full = false; ann->frame();
	CHECK(ann->pages == 3 && ann->client.changes(CoopBookChapter::Atmosphere) == before + 1, "and the page follows later");

	CoopBookAnswer answer;
	auto wire = ann->order(Greet, L"hello");
	CHECK(ann->client.pending() && !ann->client.canOrder(), "one order at a time");
	CHECK(ann->arrive(wire) && ann->arrive(wire) && greeted == 1, "the same order runs once");
	CHECK(!ann->client.takeAnswer(answer), "no answer before the page");
	ann->frame();
	CHECK(ann->client.takeAnswer(answer) && answer.outcome == CoopBookOutcome::Applied && answer.text == L"hello" &&
		answer.detail == 5 && answer.kind == Greet && !ann->client.takeAnswer(answer), "the answer comes once");
	CHECK(ann->client.canOrder(), "the next order may go");

	wire = ben->order(Refuse, L"");
	CHECK(ben->arrive(wire), "another player's order");
	ben->frame();
	CHECK(ben->client.takeAnswer(answer) && answer.outcome == CoopBookOutcome::Refused && answer.text == L"No.", "a refusal says why");
	wire = ben->order(CoopBookOrderKind(CoopBookChapter::Shop, 3), L"");
	CHECK(ben->arrive(wire), "an order nobody knows");
	ben->frame();
	CHECK(ben->client.takeAnswer(answer) && answer.outcome == CoopBookOutcome::Invalid, "is answered as such");
	wire = ben->order(Greet, L"wait");
	CHECK(ben->arrive(wire, false) && greeted == 1, "an order at a moment when none may run");
	ben->frame();
	CHECK(ben->client.takeAnswer(answer) && answer.outcome == CoopBookOutcome::NotNow, "is answered too, so the player can go on");

	// The connection breaks after the server had the order: the answer still comes.
	wire = ann->order(Greet, L"again");
	CHECK(ann->arrive(wire) && greeted == 2, "the order arrived");
	ann->reconnect(3);
	CHECK(ann->client.pending() && !ann->client.canOrder() && !ann->client.page(CoopBookChapter::Atmosphere),
		"after a break the book is empty and the order still open");
	ann->frame();
	CHECK(ann->client.takeAnswer(answer) && answer.outcome == CoopBookOutcome::Applied && answer.text == L"again",
		"the new connection brings the answer");
	CHECK(ann->client.page(CoopBookChapter::Atmosphere) != nullptr, "and every page again");

	// It breaks before the server had it: the client hears that, and nothing runs later.
	wire = ann->order(Greet, L"lost");
	ann->reconnect(4);
	ann->frame();
	CHECK(ann->client.takeAnswer(answer) && answer.outcome == CoopBookOutcome::Lost && answer.kind == Greet && greeted == 2,
		"an order that never arrived is lost");
	wire = ann->order(Greet, L"once more");
	CHECK(ann->arrive(wire) && greeted == 3, "the number is used again");

	std::vector<std::uint8_t> foreign = wire;
	foreign[8] ^= 1;
	CHECK(!ann->arrive(foreign) && !server->receive(ann->view, wire.data(), 3, Epoch, Chapters, Orders), "an order of another session is none");

	// The server's listener starts again, as after every sector and every save, and
	// gives the new connection the number of the last one.
	ann->frame();
	CHECK(ann->client.takeAnswer(answer) && answer.text == L"once more", "the last answer is in");
	wire = ann->order(Greet, L"while it saves");
	CHECK(ann->arrive(wire) && greeted == 4, "the order arrived before the line went");
	server->linesGone();
	ann->reconnect(ann->transport.value);
	ann->frame();
	CHECK(ann->client.page(CoopBookChapter::Atmosphere) && ann->client.takeAnswer(answer) && answer.outcome == CoopBookOutcome::Applied &&
		ann->client.canOrder(), "the same connection number after a restart brings the whole book and the answer");

	// Whoever leaves for good makes room: more players in one evening than seats.
	for (std::uint8_t number = 10; number < 20; ++number)
	{
		auto guest = std::make_unique<Line>(Line{*server});
		guest->view.player = Player(number); guest->transport.value = number;
		guest->frame();
		CHECK(guest->client.canOrder(), "a guest has a book");
		server->forget(guest->view.player);
	}
}

// A chapter that is written four times a second only.
void SlowChapter()
{
	auto server = std::make_unique<CoopBookServer>();
	auto ann = std::make_unique<Line>(Line{*server}), ben = std::make_unique<Line>(Line{*server});
	ann->view.player = Player(1); ann->transport.value = 1; ann->chapters = &Slow;
	ben->view.player = Player(2); ben->transport.value = 2; ben->chapters = &Slow;
	const auto seen = [](const Line& line) {
		const CoopBookPage* const page = line.client.page(CoopBookChapter::Shop);
		return page ? CoopBookReader(page->bytes).u32() : 0xFFFFu;
	};
	const auto revision = [](const Line& line) { return line.client.page(CoopBookChapter::Shop)->revision; };
	ann->frame(); ben->frame();
	CHECK(seen(*ann) == 0 && seen(*ben) == 0, "both see no house");

	CoopBookAnswer answer;
	const auto first = ann->order(Build, L"", revision(*ann)), second = ben->order(Build, L"", revision(*ben));
	CHECK(ann->arrive(first) && ben->arrive(second) && houses == 1, "the second player's page was old before they knew");
	ann->frame(); ben->frame();
	CHECK(ann->client.takeAnswer(answer) && answer.outcome == CoopBookOutcome::Applied && seen(*ann) == 1,
		"the answer brings the page it changed, also between two times");
	CHECK(ben->client.takeAnswer(answer) && answer.outcome == CoopBookOutcome::Stale && seen(*ben) == 1, "and the refused one sees why");

	// A chapter that fails keeps its page and stops nothing else.
	brokenPen = true;
	ann->now += 1000;
	const CoopBookPage* const held = ann->client.page(CoopBookChapter::Shop);
	ann->frame();
	CHECK(ann->client.page(CoopBookChapter::Shop) == held && ann->client.canOrder(), "a broken chapter keeps its page");
	brokenPen = false;
	ann->client.disconnected();
	CHECK(held->bytes.size() == 4 && !ann->client.page(CoopBookChapter::Shop), "a page in a screen's hand outlives the line");

	CoopBookView map;
	map.player = Player(1);
	const TacticalEntityId mine{};
	map.owners.push_back({mine, Player(2)});
	CHECK(map.ownedByOther(mine) && map.ownerOf(mine) && *map.ownerOf(mine) == Player(2), "a merc of the other player");
	map.owners[0].player = Player(1);
	CHECK(!map.ownedByOther(mine), "and one's own");
}

void Pages()
{
	CoopBookPublisher book;
	CoopBookStore store;
	TransportPeer line;
	line.value = 8;
	std::size_t sent = 0;
	std::vector<std::uint8_t> last;
	const auto send = [&](const std::uint8_t* bytes, std::size_t size) {
		sent += size;
		last.assign(bytes, bytes + size);
		return store.receive(bytes, size, Epoch);
	};
	CHECK(book.write(CoopBookChapter::Shop, 0, {1}) && book.write(CoopBookChapter::Shop, 1, {2}) &&
		book.write(CoopBookChapter::Shop, 2, {}) && book.revision(CoopBookChapter::Shop, 2) == 0, "an empty page is no page");
	book.flush(line, Epoch, send);
	CHECK(store.page(CoopBookChapter::Shop, 0) && store.page(CoopBookChapter::Shop, 1) && !store.page(CoopBookChapter::Shop, 2), "two pages");
	CHECK(!store.receive(last.data(), last.size(), Epoch), "a page never goes back in time");
	CHECK(!store.receive(last.data(), last.size(), Epoch + 1), "a page of another session is none");
	book.truncate(CoopBookChapter::Shop, 1);
	book.flush(line, Epoch, send);
	CHECK(store.page(CoopBookChapter::Shop, 0) && !store.page(CoopBookChapter::Shop, 1), "the pages from a number on are gone");
	CHECK(!book.write(CoopBookChapter::Shop, 0, std::vector<std::uint8_t>(MaximumCoopBookPageBytes + 1, 1)) &&
		!book.write(CoopBookChapter::None, 0, {1}), "a page that is too large or nowhere is refused");
	for (std::uint8_t number = 0; number < 4; ++number)
		(void)book.write(CoopBookChapter::MapInventory, number, std::vector<std::uint8_t>(MaximumCoopBookPageBytes, number));
	sent = 0;
	int frames = 0;
	while (!store.page(CoopBookChapter::MapInventory, 3) && frames < 10)
	{
		const std::size_t start = sent;
		book.flush(line, Epoch, send);
		++frames;
		CHECK(sent - start <= CoopBookBytesPerFlush, "no frame sends more than its share");
	}
	CHECK(frames == 4, "large pages go one by one");
	const std::vector<std::uint8_t> nonsense{1, 2, 3};
	CoopBookPage page;
	page.sessionEpoch = Epoch; page.revision = 1; page.chapter = CoopBookChapter::Orders; page.bytes = nonsense;
	std::vector<std::uint8_t> wire;
	CHECK(EncodeCoopBookPage(page, wire) && !store.receive(wire.data(), wire.size(), Epoch), "a broken order page is refused");
}

// The assignment menu's page: it comes back whole, and bytes that lie are no menu.
CoopAssignMenu SomeMenu()
{
	CoopAssignMenu menu;
	menu.merc = {3, 41};
	menu.x = 9; menu.y = 1;
	menu.boxes.resize(3);
	menu.boxes[0].kind = CoopAssignBox::Main;
	menu.boxes[0].lines = {{8, CoopAssignShade::Green, CoopAssignAct::Open, 1, CoopAssignWork::None, 0, 0, 0, L""},
		{13, CoopAssignShade::Yellow, CoopAssignAct::Order, 0, CoopAssignWork::Administration, 0, 0, 0, L""}};
	menu.boxes[1].kind = CoopAssignBox::Training;
	menu.boxes[1].lines = {{0, CoopAssignShade::Green, CoopAssignAct::Open, 2, CoopAssignWork::None, 0, 0, 0, L"Practise"},
		{1, CoopAssignShade::Gray, CoopAssignAct::Nothing, 0, CoopAssignWork::None, 0, 0, 0, L"Workers"},
		{2, CoopAssignShade::Green, CoopAssignAct::Close, 0, CoopAssignWork::None, 0, 0, 0, L"Cancel"}};
	menu.boxes[2].kind = CoopAssignBox::Attribute;
	menu.boxes[2].key = 1;
	menu.boxes[2].lines = {{0, CoopAssignShade::Green, CoopAssignAct::Order, 0, CoopAssignWork::TrainSelf, 4, 0, 0, L"Marksmanship"}};
	return menu;
}

std::vector<std::uint8_t> Bytes(const CoopAssignMenu& menu)
{
	CoopBookWriter page;
	WriteCoopAssignMenu(page, menu);
	return page.bytes();
}

void AssignmentPages()
{
	const CoopAssignMenu menu = SomeMenu();
	const std::vector<std::uint8_t> good = Bytes(menu);
	CoopAssignMenu back;
	CHECK(ReadCoopAssignMenu(good, back) && back == menu, "a merc's assignment menu comes back");
	for (std::size_t size = 0; size < good.size(); ++size)
		CHECK(!ReadCoopAssignMenu({good.begin(), good.begin() + static_cast<std::ptrdiff_t>(size)}, back), "a cut menu is none");
	std::vector<std::uint8_t> longer = good;
	longer.push_back(0);
	CHECK(!ReadCoopAssignMenu(longer, back) && back == menu, "nor one with more behind it, and the last good one stays");
	const auto wrong = [&](auto change) {
		CoopAssignMenu other = SomeMenu();
		change(other);
		return !ReadCoopAssignMenu(Bytes(other), back);
	};
	CHECK(wrong([](CoopAssignMenu& m) { m.merc = {}; }), "a menu of nobody");
	CHECK(wrong([](CoopAssignMenu& m) { m.boxes.clear(); }), "a menu without a box");
	CHECK(wrong([](CoopAssignMenu& m) { m.boxes[0].kind = CoopAssignBox::Spy; }), "the first box is the merc's own");
	CHECK(wrong([](CoopAssignMenu& m) { m.boxes[2].kind = CoopAssignBox::Epc; }), "and no other is");
	CHECK(wrong([](CoopAssignMenu& m) { m.boxes[2].kind = CoopAssignBox::Training; m.boxes[2].key = 0; }), "two boxes of one name");
	CHECK(wrong([](CoopAssignMenu& m) { m.boxes[0].lines[0].opens = 3; }), "a line that opens no box");
	CHECK(wrong([](CoopAssignMenu& m) { m.boxes[1].lines[0].opens = 1; }), "a box that opens itself");
	CHECK(wrong([](CoopAssignMenu& m) { m.boxes[1].lines[1].opens = 2; }), "a dead line that opens a box");
	CHECK(wrong([](CoopAssignMenu& m) { m.boxes[2].lines[0].work = CoopAssignWork::None; }), "an order for nothing");
	CHECK(wrong([](CoopAssignMenu& m) { m.boxes[1].lines[2].work = CoopAssignWork::Fortify; }), "work on a line that gives no order");
	CHECK(wrong([](CoopAssignMenu& m) { m.boxes[1].lines[2].place = 64; }), "a line past stock's longest box");
	CHECK(wrong([](CoopAssignMenu& m) { m.boxes[1].lines[2].shade = static_cast<CoopAssignShade>(3); }), "a colour stock does not have");
	CHECK(wrong([](CoopAssignMenu& m) { m.boxes[1].lines.resize(65, m.boxes[1].lines[1]); }), "more lines than a box takes");
	// Every byte wrong in turn: read or refused, never past the end or outside the tables.
	for (std::size_t at = 0; at < good.size(); ++at)
		for (const std::uint8_t value : {std::uint8_t{0xFF}, std::uint8_t{0}, static_cast<std::uint8_t>(good[at] + 1)})
		{
			std::vector<std::uint8_t> bent = good;
			bent[at] = value;
			CoopAssignMenu read;
			if (!ReadCoopAssignMenu(bent, read)) continue;
			for (std::size_t box = 0; box < read.boxes.size(); ++box)
				for (const CoopAssignLine& line : read.boxes[box].lines)
					CHECK(line.act != CoopAssignAct::Open || (line.opens > box && line.opens < read.boxes.size()), "every line leads somewhere");
		}

	CoopAssignOrder order;
	order.merc = {3, 41}; order.x = 9; order.y = 1; order.work = CoopAssignWork::Facility;
	order.a = 2; order.b = 7; order.c = 1; order.agreed = 51;
	CoopBookWriter sent;
	WriteCoopAssignOrder(sent, order);
	CoopAssignOrder got;
	CHECK(ReadCoopAssignOrder(sent.bytes(), got) && got.merc == order.merc && got.x == 9 && got.y == 1 && got.z == 0 &&
		got.work == order.work && got.a == 2 && got.b == 7 && got.c == 1 && got.agreed == 51, "an assignment order comes back");
	std::vector<std::uint8_t> bad = sent.bytes();
	bad.pop_back();
	CHECK(!ReadCoopAssignOrder(bad, got), "a cut order is none");
	for (const std::uint8_t work : {std::uint8_t{0}, static_cast<std::uint8_t>(static_cast<unsigned>(CoopAssignWork::Last) + 1)})
	{
		bad = sent.bytes();
		bad[9] = work;
		CHECK(!ReadCoopAssignOrder(bad, got), "work nobody knows");
	}

	const std::vector<CoopAssignQuestion> asked{{5, L"Where to?", {L"Tixa", L"Alma"}}, {9, L"Train more militia?", {}}};
	CoopBookWriter page;
	WriteCoopAssignQuestions(page, asked);
	std::vector<CoopAssignQuestion> questions;
	CHECK(ReadCoopAssignQuestions(page.bytes(), questions) && questions == asked, "stock's questions come back");
	for (std::size_t size = 0; size < page.size(); ++size)
		CHECK(!ReadCoopAssignQuestions({page.bytes().begin(), page.bytes().begin() + static_cast<std::ptrdiff_t>(size)}, questions),
			"cut questions are none");
	CoopBookWriter nameless;
	WriteCoopAssignQuestions(nameless, {{0, L"Where to?", {}}});
	CHECK(!ReadCoopAssignQuestions(nameless.bytes(), questions) && questions == asked, "a question without a number can't be answered");
	CoopBookWriter answer;
	WriteCoopAssignReply(answer, {5, 1});
	CoopAssignReply reply;
	CHECK(ReadCoopAssignReply(answer.bytes(), reply) && reply.question == 5 && reply.choice == 1, "the answer comes back");
	CHECK(!ReadCoopAssignReply({0, 0, 0, 0, 1}, reply) && !ReadCoopAssignReply({5, 0, 0, 0}, reply), "an answer to nothing");

	constexpr std::uint32_t cost = PackCoopAssignAsk(CoopAssignAsk::FacilityCost, 250);
	CHECK(CoopAssignAskOf(cost) == CoopAssignAsk::FacilityCost && CoopAssignAskSum(cost) == 250 &&
		CoopAssignAskOf(0) == CoopAssignAsk::None && CoopAssignAskOf(0xFF) == CoopAssignAsk::None, "the question and its sum in one number");
	const std::vector<std::wstring> words = SplitCoopAssignWords(L"Operate?\x1F" L"With\x1F" L"Without\x1F" L"No\x1F");
	CHECK(words.size() == 5 && words[0] == L"Operate?" && words[2] == L"Without" && words[4].empty(), "a box with its own button words");
}
}

int main()
{
	AssignmentPages();
	Fields();
	Codec();
	Session();
	SlowChapter();
	Pages();
	if (!failures) std::puts("the shared book: all checks passed");
	return failures ? 1 : 0;
}
