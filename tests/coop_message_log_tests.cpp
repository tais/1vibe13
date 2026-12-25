#include "CoopMessageLog.h"
#include "CoopCampaignStart.h"
#include "Ja2/FullEngineCoopClientMessageLogPolicy.h"
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

using namespace CoopSession;
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)

CoopMessageLine Line(const char16_t* text, std::uint8_t color = 144, std::uint8_t priority = 0,
	CoopMessageRoute route = CoopMessageRoute::TacticalAndMapList)
{
	CoopMessageLine line;
	line.color = color; line.priority = priority; line.route = route;
	for (std::size_t i = 0; text[i] && i < CoopMessageLogLineUnits; ++i) line.text[line.length++] = text[i];
	return line;
}

CoopMessageLine Numbered(int number)
{
	char16_t text[] = u"line 000";
	text[5] = static_cast<char16_t>(u'0' + number / 100 % 10);
	text[6] = static_cast<char16_t>(u'0' + number / 10 % 10);
	text[7] = static_cast<char16_t>(u'0' + number % 10);
	return Line(text);
}

// The windows are too large for the stack of a small thread.
struct Wire
{
	CoopMessageLogBytes bytes{};
	std::size_t size = 0;
};

void Codec()
{
	const auto log = std::make_unique<CoopMessageLog>();
	log->sessionEpoch = 7; log->revision = 3; log->firstSequence = 41; log->count = 2;
	log->lines[0] = Line(u"Vinny drank Canteen");
	log->lines[1] = Line(u"Interrupt for Kaboom", 5, 1, CoopMessageRoute::MapList);
	const auto wire = std::make_unique<Wire>();
	auto& bytes = wire->bytes;
	CHECK(EncodeCoopMessageLog(*log, bytes, wire->size) && bytes[0] == 'J' && bytes[2] == 'M' && bytes[3] == 'L' &&
		bytes[6] == 2 && bytes[7] == 2 && bytes[8] == 7 && bytes[16] == 3 && bytes[24] == 41 &&
		bytes[32] == 144 && bytes[33] == 0 && bytes[34] == 2 && bytes[35] == 19 && bytes[36] == 'V' && bytes[37] == 0,
		"a fixed little-endian header, then each line's colour, priority, route, length and text");
	const std::size_t second = 36 + 2 * 19;
	CHECK(bytes[second] == 5 && bytes[second + 1] == 1 && bytes[second + 2] == 0 && bytes[second + 3] == 20 &&
		bytes[second + 4] == 'I' && wire->size == second + 4 + 2 * 20, "a line takes only the room of its text");
	const auto decoded = std::make_unique<CoopMessageLog>();
	CHECK(DecodeCoopMessageLog(bytes.data(), wire->size, *decoded) && SameCoopMessageLogContent(*decoded, *log) &&
		decoded->revision == 3 && decoded->sessionEpoch == 7 &&
		decoded->lines[1].route == CoopMessageRoute::MapList, "the window roundtrips exactly");

	for (std::size_t size = 0; size < wire->size; ++size)
		CHECK(!DecodeCoopMessageLog(bytes.data(), size, *decoded), "a cut window never decodes");
	CHECK(!DecodeCoopMessageLog(bytes.data(), wire->size + 1, *decoded), "nor does one with bytes behind it");
	CHECK(!DecodeCoopMessageLog(nullptr, wire->size, *decoded), "nor nothing at all");
	const auto bad = [&](std::size_t at, std::uint8_t value) {
		const auto copy = std::make_unique<CoopMessageLogBytes>(bytes);
		(*copy)[at] = value;
		return !DecodeCoopMessageLog(copy->data(), wire->size, *decoded);
	};
	CHECK(bad(3, 'X') && bad(4, 0xff) && bad(6, 1), "magic, protocol and format are checked");
	CHECK(bad(7, 3) && bad(7, 1) && bad(7, CoopMessageLogLines + 1), "the number of lines must be right");
	CHECK(bad(33, MaximumCoopMessagePriority + 1) && bad(34, MaximumCoopMessageRoute + 1),
		"only stock's priorities and the known routes");
	CHECK(bad(35, 0) && bad(35, 18) && bad(35, 20) && bad(35, CoopMessageLogLineUnits + 1) && bad(35, 255),
		"a wrong length is no window");
	CHECK(bad(36, 0) && bad(16, 0) && bad(8, 0) && bad(24, 0), "no zero unit, revision, session or first number");
	CHECK(!ValidCoopMessageLogWireSize(CoopMessageLogHeaderSize - 1) && ValidCoopMessageLogWireSize(CoopMessageLogHeaderSize) &&
		ValidCoopMessageLogWireSize(MaximumCoopMessageLogWireSize) &&
		!ValidCoopMessageLogWireSize(MaximumCoopMessageLogWireSize + 1), "the transport's widths");

	const std::size_t kept = wire->size;
	const auto refuses = [&](void (*spoil)(CoopMessageLog&)) {
		const auto copy = std::make_unique<CoopMessageLog>(*log);
		spoil(*copy);
		return !EncodeCoopMessageLog(*copy, bytes, wire->size) && wire->size == kept;
	};
	CHECK(refuses([](CoopMessageLog& l) { l.lines[0].text[3] = 0; }), "a line has no zero unit inside its length");
	CHECK(refuses([](CoopMessageLog& l) { l.lines[1].priority = MaximumCoopMessagePriority + 1; }), "only stock history priorities");
	CHECK(refuses([](CoopMessageLog& l) { l.lines[1].route = static_cast<CoopMessageRoute>(3); }), "only the known routes");
	CHECK(refuses([](CoopMessageLog& l) { l.firstSequence = 0; }), "lines are numbered from 1");
	CHECK(refuses([](CoopMessageLog& l) { l.lines[1] = {}; }), "an empty line is never sent");
	CHECK(refuses([](CoopMessageLog& l) { l.lines[2] = l.lines[0]; }), "nothing behind the last line");

	const auto none = std::make_unique<CoopMessageLog>();
	none->sessionEpoch = 7; none->revision = 1;
	CHECK(EncodeCoopMessageLog(*none, bytes, wire->size) && wire->size == CoopMessageLogHeaderSize &&
		DecodeCoopMessageLog(bytes.data(), wire->size, *decoded) &&
		decoded->count == 0 && decoded->firstSequence == 0, "an empty history encodes");
	none->firstSequence = 5;
	CHECK(!EncodeCoopMessageLog(*none, bytes, wire->size), "an empty window has no first sequence");

	// The largest window there is.
	const auto full = std::make_unique<CoopMessageLog>();
	full->sessionEpoch = full->revision = full->firstSequence = 1;
	full->count = static_cast<std::uint8_t>(CoopMessageLogLines);
	for (CoopMessageLine& line : full->lines)
	{
		line.length = static_cast<std::uint16_t>(CoopMessageLogLineUnits);
		line.text.fill(0xffff);
	}
	CHECK(EncodeCoopMessageLog(*full, bytes, wire->size) && wire->size == MaximumCoopMessageLogWireSize &&
		DecodeCoopMessageLog(bytes.data(), wire->size, *decoded) && SameCoopMessageLogContent(*decoded, *full),
		"a full window of the longest lines fits");
}

void Ledger()
{
	const auto ledger = std::make_unique<CoopMessageLogLedger>();
	CHECK(!ledger->append(Line(u"before")), "no line outside a session");
	CHECK(ledger->beginSession(9) && !ledger->beginSession(10), "one session at a time");
	CHECK(ledger->value().count == 0 && ledger->value().revision == 1, "a new session starts empty");
	CHECK(!ledger->append(CoopMessageLine{}) && !ledger->append(Line(u"x", 1, 13)) && ledger->value().revision == 1,
		"an unsendable line changes nothing");
	const int lines = static_cast<int>(CoopMessageLogLines) + 2;
	for (int i = 1; i <= lines; ++i) CHECK(ledger->append(Numbered(i)), "a line appends");
	const auto& window = ledger->value();
	CHECK(window.count == CoopMessageLogLines && window.firstSequence == 3 &&
		window.revision == static_cast<std::uint64_t>(lines) + 1 &&
		SameCoopMessageLine(window.lines[0], Numbered(3)) &&
		SameCoopMessageLine(window.lines[CoopMessageLogLines - 1], Numbered(lines)),
		"the window keeps the newest lines in order");
	const auto wire = std::make_unique<Wire>();
	CHECK(EncodeCoopMessageLog(window, wire->bytes, wire->size), "every ledger window is sendable");
	ledger->clear();
	CHECK(!ledger->append(Line(u"after")) && ledger->beginSession(11) && ledger->append(Line(u"again")) &&
		ledger->value().firstSequence == 1, "a new session numbers from 1 again");
}

void History()
{
	const auto ledger = std::make_unique<CoopMessageLogLedger>();
	ledger->beginSession(5);
	const auto history = std::make_unique<CoopMessageHistory>();
	for (int i = 0; i < 3; ++i) ledger->append(Line(u"first"));
	CHECK(history->merge(ledger->value(), 100) == 3 && history->size() == 3 && history->lastSequence() == 3 &&
		history->at(0).sequence == 1 && history->at(2).receivedAt == 100, "a window's lines are appended in order");
	CHECK(history->merge(ledger->value(), 200) == 0 && history->size() == 3, "a repeated window adds nothing");
	for (int i = 0; i < 7; ++i) ledger->append(Line(u"more"));
	CHECK(history->merge(ledger->value(), 300) == 7 && history->lastSequence() == 10 && history->missed() == 0 &&
		history->at(3).sequence == 4, "overlapping windows join without repeats");
	const std::uint64_t window = CoopMessageLogLines;
	for (std::uint64_t i = 0; i < window + 4; ++i) ledger->append(Line(u"burst"));
	CHECK(history->merge(ledger->value(), 400) == window && history->missed() == 4 &&
		history->lastSequence() == 14 + window, "lines a coalesced window skipped are counted, never invented");
	const auto late = std::make_unique<CoopMessageHistory>();
	CHECK(late->merge(ledger->value(), 50) == window && late->missed() == 0 && late->at(0).sequence == 15,
		"a late joiner's first window misses nothing");
	for (std::size_t i = 0; i < CoopMessageHistoryLines + 9; ++i)
	{
		ledger->append(Line(u"long"));
		history->merge(ledger->value(), 500);
	}
	const std::uint64_t last = 14 + window + CoopMessageHistoryLines + 9;
	CHECK(history->size() == CoopMessageHistoryLines && history->lastSequence() == last &&
		history->at(0).sequence == last - CoopMessageHistoryLines + 1, "the history keeps its newest lines");
	const auto next = std::make_unique<CoopMessageLogLedger>();
	next->beginSession(6); next->append(Line(u"new server"));
	CHECK(history->merge(next->value(), 600) == 1 && history->size() == 1 && history->sessionEpoch() == 6 &&
		history->lastSequence() == 1 && history->missed() == 0, "a new session starts a new history");
	const auto invalid = std::make_unique<CoopMessageLog>(next->value());
	invalid->revision = 0;
	CHECK(history->merge(*invalid, 700) == 0 && history->size() == 1, "an invalid window is ignored");
}

// Every connection begins with lines that were written before it.
void OldLines()
{
	const auto ledger = std::make_unique<CoopMessageLogLedger>();
	ledger->beginSession(5);
	const auto history = std::make_unique<CoopMessageHistory>();
	history->merge(ledger->value(), 100);
	CHECK(history->oldNumber() == 0 && history->sessionEpoch() == 5, "an empty first window has no old line");
	ledger->append(Line(u"first"));
	history->merge(ledger->value(), 200);
	CHECK(history->oldNumber() == 0, "what comes after it is new");
	const auto late = std::make_unique<CoopMessageHistory>();
	late->merge(ledger->value(), 200);
	CHECK(late->oldNumber() == 1, "a late joiner's first window is old");
	ledger->append(Line(u"second"));
	late->merge(ledger->value(), 300);
	CHECK(late->oldNumber() == 1 && late->lastSequence() == 2, "and its second is not");
	late->disconnected();
	ledger->append(Line(u"while away"));
	late->merge(ledger->value(), 400);
	CHECK(late->oldNumber() == 3 && late->size() == 3 && late->missed() == 0,
		"what was written while the client was away is in its history, and old");
	late->disconnected();
	late->merge(ledger->value(), 500);
	ledger->append(Line(u"back"));
	late->merge(ledger->value(), 600);
	CHECK(late->oldNumber() == 3 && late->lastSequence() == 4, "the first line after the return is new again");
	const auto next = std::make_unique<CoopMessageLogLedger>();
	next->beginSession(6); next->append(Line(u"new server"));
	late->merge(next->value(), 700);
	CHECK(late->oldNumber() == 1, "another session begins with old lines too");
}

struct Shown
{
	std::vector<std::u16string> texts;
	std::vector<std::uint64_t> sequences;
	void operator()(const CoopMessageLine& line, std::uint64_t sequence)
	{
		texts.emplace_back(line.text.begin(), line.text.begin() + line.length);
		sequences.push_back(sequence);
	}
};

std::vector<std::u16string> Feed(FullEngineCoopClientMessageFeed& feed, const CoopMessageHistory& history,
	const FullEngineCoopClientLocalMessages& local, bool talking = false, std::vector<std::uint64_t>* sequences = nullptr)
{
	Shown shown;
	const std::size_t count = feed.feed(history, local, talking,
		[&shown](const CoopMessageLine& line, std::uint64_t sequence) { shown(line, sequence); });
	CHECK(count == shown.texts.size(), "the feed counts what it showed");
	if (sequences != nullptr) *sequences = shown.sequences;
	return shown.texts;
}

// What the slice is for: the lines of one volley all reach the player.
void Burst()
{
	const auto ledger = std::make_unique<CoopMessageLogLedger>();
	ledger->beginSession(3);
	const auto history = std::make_unique<CoopMessageHistory>();
	const auto local = std::make_unique<FullEngineCoopClientLocalMessages>();
	FullEngineCoopClientMessageFeed feed;
	history->merge(ledger->value(), 900);
	feed.open(*history, *local, 1, 1000);
	ledger->append(Numbered(0));
	history->merge(ledger->value(), 1000);
	CHECK(Feed(feed, *history, *local).size() == 1, "one line before the burst");

	// The server writes thirty lines in one step and sends the last window only.
	for (int i = 1; i <= 30; ++i) ledger->append(Numbered(i));
	const auto wire = std::make_unique<Wire>();
	const auto received = std::make_unique<CoopMessageLog>();
	CHECK(EncodeCoopMessageLog(ledger->value(), wire->bytes, wire->size) &&
		DecodeCoopMessageLog(wire->bytes.data(), wire->size, *received) &&
		history->merge(*received, 1016) == 30 && history->missed() == 0, "a burst of thirty lines arrives whole");
	const auto shown = Feed(feed, *history, *local);
	bool ordered = shown.size() == 30;
	for (int i = 1; ordered && i <= 30; ++i)
	{
		const CoopMessageLine line = Numbered(i);
		ordered = shown[static_cast<std::size_t>(i) - 1] ==
			std::u16string(line.text.begin(), line.text.begin() + line.length);
	}
	CHECK(ordered, "and goes into stock's queue complete and in order");
	CHECK(Feed(feed, *history, *local).empty(), "once");
}

void FeedRules()
{
	const auto ledger = std::make_unique<CoopMessageLogLedger>();
	ledger->beginSession(4);
	const auto history = std::make_unique<CoopMessageHistory>();
	const auto local = std::make_unique<FullEngineCoopClientLocalMessages>();
	ledger->append(Line(u"old"));
	history->merge(ledger->value(), 1000);
	local->add(Line(u"my old"), 1200);
	ledger->append(Line(u"loading"));
	history->merge(ledger->value(), 9000);
	local->add(Line(u"my loading"), 9500);
	FullEngineCoopClientMessageFeed feed;
	CHECK(!feed.open(*history, *local, 1, 1200 + FullEngineCoopClientMessageLifetimeMs),
		"the first view starts with empty lines");
	std::vector<std::uint64_t> sequences;
	auto shown = Feed(feed, *history, *local, false, &sequences);
	CHECK(shown == std::vector<std::u16string>({u"loading", u"my loading"}) &&
		sequences == std::vector<std::uint64_t>({2, FullEngineCoopClientLocalMessageSequence}),
		"a new view shows what came while it was made, and nothing older than stock's ten seconds");

	ledger->append(Line(u"server 1"));
	history->merge(ledger->value(), 20000);
	local->add(Line(u"mine"), 21000);
	ledger->append(Line(u"server 2"));
	history->merge(ledger->value(), 22000);
	local->add(Line(u"tie"), 22000);
	CHECK(Feed(feed, *history, *local) == std::vector<std::u16string>({u"server 1", u"mine", u"server 2", u"tie"}),
		"the client's lines stand between the server's in order of arrival, and on a tie after them");

	// Speech: in tactical only while no panel shows the words.
	const auto speech = Line(u"Speak up.", 1, FullEngineCoopClientDialoguePriority, CoopMessageRoute::MapList);
	CHECK(FullEngineCoopClientLineInTactical(speech, false) && !FullEngineCoopClientLineInTactical(speech, true),
		"what a person says is not shown twice");
	CHECK(FullEngineCoopClientLineInTactical(Line(u"hit"), true), "every line of ScreenMsg is");
	CHECK(!FullEngineCoopClientLineInTactical(Line(u"arrived", 1, 0, CoopMessageRoute::MapListWithBeep), false) &&
		!FullEngineCoopClientLineInTactical(Line(u"note", 1, 0, CoopMessageRoute::MapList), false),
		"what stock writes only in the map screen's list stays there");
	ledger->append(speech);
	ledger->append(Line(u"after"));
	history->merge(ledger->value(), 23000);
	CHECK(Feed(feed, *history, *local, true) == std::vector<std::u16string>({u"after"}) &&
		Feed(feed, *history, *local, false).empty(), "a line passed over in a conversation does not come back");

	// More lines of its own than the client keeps: the newest, none twice.
	for (std::size_t i = 0; i < FullEngineCoopClientLocalMessages::Capacity + 3; ++i) local->add(Line(u"again"), 24000);
	CHECK(Feed(feed, *history, *local).size() == FullEngineCoopClientLocalMessages::Capacity &&
		Feed(feed, *history, *local).empty(), "a full list of its own lines is shown once");

	const auto next = std::make_unique<CoopMessageLogLedger>();
	next->beginSession(5);
	next->append(Line(u"before us"));
	history->merge(next->value(), 25000);
	next->append(Line(u"new server"));
	history->merge(next->value(), 25100);
	CHECK(Feed(feed, *history, *local) == std::vector<std::u16string>({u"new server"}),
		"another session numbers its lines from 1 again");
}

// A player who joins, loses the line or gets the state anew reads no line twice
// and none from before.
void FeedAfterABreak()
{
	const auto ledger = std::make_unique<CoopMessageLogLedger>();
	ledger->beginSession(4);
	for (int i = 0; i < 5; ++i) ledger->append(Numbered(i));
	const auto history = std::make_unique<CoopMessageHistory>();
	auto local = std::make_unique<FullEngineCoopClientLocalMessages>();
	history->merge(ledger->value(), 1000);
	FullEngineCoopClientMessageFeed feed;
	CHECK(!feed.open(*history, *local, 7, 1500) && Feed(feed, *history, *local).empty(),
		"a late joiner is not told what happened before");
	ledger->append(Line(u"now"));
	history->merge(ledger->value(), 2000);
	local->add(Line(u"mine"), 2000);
	CHECK(Feed(feed, *history, *local) == std::vector<std::u16string>({u"now", u"mine"}), "but what happens then");

	feed.close(2100);
	ledger->append(Line(u"meanwhile"));
	history->merge(ledger->value(), 2200);
	CHECK(feed.open(*history, *local, 7, 2300), "the same sector a moment later keeps its lines");
	CHECK(Feed(feed, *history, *local) == std::vector<std::u16string>({u"meanwhile"}),
		"none of them comes twice, and none is lost");
	feed.close(2400);
	CHECK(!feed.open(*history, *local, 8, 2500) && Feed(feed, *history, *local).empty(),
		"another sector starts empty, without the lines of the last one");
	feed.close(2600);
	CHECK(!feed.open(*history, *local, 8, 2600 + FullEngineCoopClientMessageLifetimeMs),
		"after stock's ten seconds no line would stand there any more");

	history->disconnected();
	ledger->append(Line(u"while away"));
	history->merge(ledger->value(), 20000);
	CHECK(Feed(feed, *history, *local).empty(), "nor does a line that was written while the line was down");
	ledger->append(Line(u"back"));
	history->merge(ledger->value(), 20100);
	CHECK(Feed(feed, *history, *local) == std::vector<std::u16string>({u"back"}), "the next one is shown");

	// A client that starts over counts its own lines from 1 again.
	feed.close(20200);
	local->add(Line(u"mine 2"), 20200);
	(void)feed.open(*history, *local, 8, 20300);
	(void)Feed(feed, *history, *local);
	local = std::make_unique<FullEngineCoopClientLocalMessages>();
	local->add(Line(u"fresh"), 20400);
	(void)feed.open(*history, *local, 8, 20500);
	CHECK(Feed(feed, *history, *local) == std::vector<std::u16string>({u"fresh"}), "and they are shown");
}

void MapBeep()
{
	const auto ledger = std::make_unique<CoopMessageLogLedger>();
	ledger->beginSession(4);
	const auto history = std::make_unique<CoopMessageHistory>();
	FullEngineCoopClientMapBeep beep;
	const auto add = [&](CoopMessageRoute route) {
		ledger->append(Line(u"news", 1, 0, route));
		history->merge(ledger->value(), 1);
	};
	add(CoopMessageRoute::MapListWithBeep);
	CHECK(!beep.observe(*history), "lines from before the map opened are silent");
	CHECK(!beep.observe(*history), "no new line, no beep");
	add(CoopMessageRoute::MapListWithBeep);
	CHECK(beep.observe(*history) && !beep.observe(*history), "a new line beeps once");
	add(CoopMessageRoute::MapList);
	CHECK(!beep.observe(*history), "what a person says does not beep");
	add(CoopMessageRoute::TacticalAndMapList);
	add(CoopMessageRoute::MapList);
	CHECK(beep.observe(*history), "one of several new lines is enough");
	beep.close();
	add(CoopMessageRoute::MapListWithBeep);
	CHECK(!beep.observe(*history), "the map opens in silence again");
	history->disconnected();
	add(CoopMessageRoute::MapListWithBeep);
	CHECK(!beep.observe(*history), "nothing old beeps after a lost connection");
	add(CoopMessageRoute::MapListWithBeep);
	CHECK(beep.observe(*history), "and the next line does again");
}

void LocalLines()
{
	const CoopMessageLine refusal = FullEngineCoopClientLocalLine(L"Ana is\ntoo far away.", 144, 4);
	CHECK(refusal.color == 144 && refusal.priority == 4 && refusal.length == 20 && refusal.text[0] == u'A' &&
		refusal.text[6] == u' ' && refusal.route == CoopMessageRoute::TacticalAndMapList,
		"a stock line keeps its colour and priority; a line break becomes a space");
	const std::wstring wide(CoopMessageLogLineUnits + 9, L'x');
	CHECK(FullEngineCoopClientLocalLine(wide.c_str(), 144, 4).length == CoopMessageLogLineUnits,
		"a longer text is cut at the line's width");
	CHECK(FullEngineCoopClientLocalLine(nullptr, 144, 4).length == 0, "no text, an empty line");

	const auto local = std::make_unique<FullEngineCoopClientLocalMessages>();
	CHECK(!local->add(CoopMessageLine{}, 10) && local->size() == 0 && local->lastNumber() == 0,
		"an empty line is not kept");
	for (std::uint64_t i = 1; i <= FullEngineCoopClientLocalMessages::Capacity + 2; ++i) local->add(refusal, 5000 + i);
	CHECK(local->size() == FullEngineCoopClientLocalMessages::Capacity && local->at(0) == 5003 &&
		local->number(0) == 3 && local->number(local->size() - 1) == local->lastNumber() &&
		local->lastNumber() == FullEngineCoopClientLocalMessages::Capacity + 2,
		"the client keeps its newest lines and their numbers");
}
}

// V prints the campaign's settings for one player only: they stand in that player's
// own list among the server's lines, on the map as in a sector.
void OwnLines()
{
	const auto held = std::make_unique<CoopMessageLogLedger>();
	const auto kept = std::make_unique<CoopMessageHistory>();
	const auto local = std::make_unique<FullEngineCoopClientLocalMessages>();
	CoopMessageLogLedger& ledger = *held;
	CoopMessageHistory& history = *kept;
	ledger.beginSession(8);
	history.merge(ledger.value(), 900);
	ledger.append(Line(u"server 1"));
	history.merge(ledger.value(), 1000);
	FullEngineCoopClientMessageFeed feed;
	(void)feed.open(history, *local, 1, 1000);
	FullEngineCoopClientMapBeep beep;
	CHECK(Feed(feed, history, *local).size() == 1 && !beep.observe(history), "the map opens in silence");
	const std::uint64_t before = history.changes();
	CHECK(!history.addOwn(CoopMessageLine{}, 1500) && history.size() == 1 && history.changes() == before, "an empty line is not kept");
	CHECK(history.addOwn(Line(u"own"), 2000) && history.size() == 2 && history.changes() == before + 1 &&
		history.lastSequence() == 1 && history.missed() == 0, "the player's own line is no line of the server's");
	CHECK(beep.observe(history) && !beep.observe(history), "stock beeps on the map for it too");
	ledger.append(Line(u"server 2"));
	CHECK(history.merge(ledger.value(), 3000) == 1 && history.size() == 3 && history.at(1).sequence == 0 &&
		history.at(1).line.text[0] == u'o' && history.at(2).sequence == 2 && history.missed() == 0 &&
		history.changes() == before + 2, "the server's next line follows it and nothing is missed");
	std::vector<std::uint64_t> sequences;
	CHECK(Feed(feed, history, *local, false, &sequences) == std::vector<std::u16string>({u"own", u"server 2"}) &&
		sequences == std::vector<std::uint64_t>({FullEngineCoopClientLocalMessageSequence, 2}) &&
		Feed(feed, history, *local).empty(), "in a sector it shows with the others, once");
	// Once is what V prints at most.
	for (int twice = 0; twice < 2; ++twice)
		for (std::size_t i = 0; i < MaximumCoopCampaignSettingsLines; ++i) history.addOwn(Line(u"settings"), 4500);
	CHECK(history.at(0).sequence == 1 && history.at(2).sequence == 2, "V, pressed twice, takes away none of the server's lines");
	(void)Feed(feed, history, *local);
	for (std::size_t i = 0; i < CoopMessageHistoryLines + 2; ++i) history.addOwn(Line(u"more"), 5000);
	CHECK(history.size() == CoopMessageHistoryLines && history.at(0).receivedAt == 5000 &&
		history.number(history.size() - 1) == history.changes(), "the oldest line makes room");
	CHECK(Feed(feed, history, *local).size() == CoopMessageHistoryLines, "and all that is held is shown");
}

int main()
{
	Codec();
	Ledger();
	History();
	OldLines();
	Burst();
	FeedRules();
	FeedAfterABreak();
	MapBeep();
	OwnLines();
	LocalLines();
	if (failures) return 1;
	std::printf("coop message log tests passed\n");
	return 0;
}
