#include "CoopMessageLog.h"
#include "CoopCampaignStart.h"
#include "Ja2/FullEngineCoopClientMessageLogPolicy.h"
#include <cstdio>
#include <string>

using namespace CoopSession;
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)

CoopMessageLine Line(const char16_t* text, std::uint8_t color = 144, std::uint8_t priority = 0)
{
	CoopMessageLine line;
	line.color = color; line.priority = priority;
	for (std::size_t i = 0; text[i] && i < CoopMessageLogLineUnits; ++i) line.text[line.length++] = text[i];
	return line;
}

void Codec()
{
	CoopMessageLog log;
	log.sessionEpoch = 7; log.revision = 3; log.firstSequence = 41; log.count = 2;
	log.lines[0] = Line(u"Vinny drank Canteen");
	log.lines[1] = Line(u"Interrupt for Kaboom", 5, 1);
	CoopMessageLogBytes bytes{};
	CHECK(EncodeCoopMessageLog(log, bytes) && bytes[0] == 'J' && bytes[2] == 'M' && bytes[3] == 'L' &&
		bytes[6] == 1 && bytes[7] == 2 && bytes[8] == 7 && bytes[16] == 3 && bytes[24] == 41 &&
		bytes[32] == 144 && bytes[33] == 0 && bytes[34] == 19 && bytes[36] == 'V' && bytes[37] == 0 &&
		bytes[32 + CoopMessageLogLineWireSize] == 5 && bytes[33 + CoopMessageLogLineWireSize] == 1,
		"fixed little-endian message-log layout");
	CoopMessageLog decoded;
	CHECK(DecodeCoopMessageLog(bytes.data(), bytes.size(), decoded) && SameCoopMessageLogContent(decoded, log) &&
		decoded.revision == 3 && decoded.sessionEpoch == 7, "the window roundtrips exactly");
	for (std::size_t size : {std::size_t(0), CoopMessageLogWireSize - 1, CoopMessageLogWireSize + 1})
		CHECK(!DecodeCoopMessageLog(bytes.data(), size, decoded), "only the exact width decodes");
	for (std::size_t at : {std::size_t(3), std::size_t(6), std::size_t(36 + 2 * 19),
		CoopMessageLogHeaderSize + 2 * CoopMessageLogLineWireSize})
	{
		auto bad = bytes; bad[at] ^= 0x5a;
		CHECK(!DecodeCoopMessageLog(bad.data(), bad.size(), decoded), "magic, format, a line tail and unused lines are checked");
	}
	auto many = bytes; many[7] = CoopMessageLogLines + 1;
	CHECK(!DecodeCoopMessageLog(many.data(), many.size(), decoded), "at most a full window");
	auto hole = log; hole.lines[0].text[3] = 0;
	CHECK(!EncodeCoopMessageLog(hole, bytes), "a line has no zero unit inside its length");
	auto loud = log; loud.lines[1].priority = MaximumCoopMessagePriority + 1;
	CHECK(!EncodeCoopMessageLog(loud, bytes), "only stock history priorities");
	CoopMessageLog none; none.sessionEpoch = 7; none.revision = 1;
	CHECK(EncodeCoopMessageLog(none, bytes) && DecodeCoopMessageLog(bytes.data(), bytes.size(), decoded) &&
		decoded.count == 0 && decoded.firstSequence == 0, "an empty history encodes");
	auto stray = none; stray.firstSequence = 5;
	CHECK(!EncodeCoopMessageLog(stray, bytes), "an empty window has no first sequence");
	auto unnumbered = log; unnumbered.firstSequence = 0;
	CHECK(!EncodeCoopMessageLog(unnumbered, bytes), "lines are numbered from 1");
	auto empty = log; empty.lines[1] = {};
	CHECK(!EncodeCoopMessageLog(empty, bytes), "an empty line is never sent");
}

void Ledger()
{
	CoopMessageLogLedger ledger;
	CHECK(!ledger.append(Line(u"before")), "no line outside a session");
	CHECK(ledger.beginSession(9) && !ledger.beginSession(10), "one session at a time");
	CHECK(ledger.value().count == 0 && ledger.value().revision == 1, "a new session starts empty");
	CHECK(!ledger.append(CoopMessageLine{}) && !ledger.append(Line(u"x", 1, 13)) && ledger.value().revision == 1,
		"an unsendable line changes nothing");
	for (int i = 1; i <= 10; ++i)
	{
		char16_t text[] = u"line 00";
		text[5] = static_cast<char16_t>(u'0' + i / 10); text[6] = static_cast<char16_t>(u'0' + i % 10);
		CHECK(ledger.append(Line(text)), "a line appends");
	}
	const auto& window = ledger.value();
	CHECK(window.count == CoopMessageLogLines && window.firstSequence == 3 && window.revision == 11 &&
		window.lines[0].text[6] == u'3' && window.lines[7].text[5] == u'1' && window.lines[7].text[6] == u'0',
		"the window keeps the newest lines in order");
	CoopMessageLogBytes bytes{};
	CHECK(EncodeCoopMessageLog(window, bytes), "every ledger window is sendable");
	ledger.clear();
	CHECK(!ledger.append(Line(u"after")) && ledger.beginSession(11) && ledger.append(Line(u"again")) &&
		ledger.value().firstSequence == 1, "a new session numbers from 1 again");
}

void History()
{
	CoopMessageLogLedger ledger;
	ledger.beginSession(5);
	CoopMessageHistory history;
	for (int i = 0; i < 3; ++i) ledger.append(Line(u"first"));
	CHECK(history.merge(ledger.value(), 100) == 3 && history.size() == 3 && history.lastSequence() == 3 &&
		history.at(0).sequence == 1 && history.at(2).receivedAt == 100, "a window's lines are appended in order");
	CHECK(history.merge(ledger.value(), 200) == 0 && history.size() == 3, "a repeated window adds nothing");
	for (int i = 0; i < 7; ++i) ledger.append(Line(u"more"));
	CHECK(ledger.value().firstSequence == 3 && history.merge(ledger.value(), 300) == 7 &&
		history.lastSequence() == 10 && history.missed() == 0 && history.at(3).sequence == 4,
		"overlapping windows join without repeats");
	for (int i = 0; i < 12; ++i) ledger.append(Line(u"burst"));
	CHECK(history.merge(ledger.value(), 400) == 8 && history.missed() == 4 && history.lastSequence() == 22,
		"lines a coalesced window skipped are counted, never invented");
	CoopMessageHistory late;
	CHECK(late.merge(ledger.value(), 50) == 8 && late.missed() == 0 && late.at(0).sequence == 15,
		"a late joiner's first window misses nothing");
	for (std::size_t i = 0; i < CoopMessageHistoryLines + 8; ++i) { ledger.append(Line(u"long")); history.merge(ledger.value(), 500); }
	CHECK(history.size() == CoopMessageHistoryLines && history.lastSequence() == 22 + CoopMessageHistoryLines + 8 &&
		history.at(0).sequence == history.lastSequence() - CoopMessageHistoryLines + 1, "the history keeps its newest lines");
	CoopMessageLogLedger next;
	next.beginSession(6); next.append(Line(u"new server"));
	CHECK(history.merge(next.value(), 600) == 1 && history.size() == 1 && history.sessionEpoch() == 6 &&
		history.lastSequence() == 1 && history.missed() == 0, "a new session starts a new history");
	CoopMessageLog invalid = next.value(); invalid.revision = 0;
	CHECK(history.merge(invalid, 700) == 0 && history.size() == 1, "an invalid window is ignored");
}
}

void View()
{
	CoopMessageLogLedger ledger;
	ledger.beginSession(3);
	CoopMessageHistory history;
	for (int i = 0; i < 4; ++i) ledger.append(Line(u"old"));
	history.merge(ledger.value(), 1000);
	for (int i = 0; i < 5; ++i) ledger.append(Line(u"new"));
	history.merge(ledger.value(), 8000);
	auto view = SelectFullEngineCoopClientMessageView(history, 9000);
	CHECK(view.count == FullEngineCoopClientMessageViewLines && view.sequences[0] == 4 && view.sequences[5] == 9 &&
		view.lines[5].text[0] == u'n', "at most six lines, oldest first, the newest last");
	view = SelectFullEngineCoopClientMessageView(history, 11000);
	CHECK(view.count == 5 && view.sequences[0] == 5, "a line shows for ten seconds, as stock's");
	CHECK(SelectFullEngineCoopClientMessageView(history, 18000).count == 0, "every line fades");
	CHECK(SelectFullEngineCoopClientMessageView(CoopMessageHistory{}, 5).count == 0, "no history, no lines");
}

// The client's own stock lines join the server's in arrival order.
void LocalLines()
{
	const CoopMessageLine refusal = FullEngineCoopClientLocalLine(L"Ana is\ntoo far away.", 144, 4);
	CHECK(refusal.color == 144 && refusal.priority == 4 && refusal.length == 20 && refusal.text[0] == u'A' &&
		refusal.text[6] == u' ', "a stock line keeps its colour and priority; a line break becomes a space");
	const std::wstring wide(CoopMessageLogLineUnits + 9, L'x');
	CHECK(FullEngineCoopClientLocalLine(wide.c_str(), 144, 4).length == CoopMessageLogLineUnits,
		"a longer text is cut at the line's width");
	CHECK(FullEngineCoopClientLocalLine(nullptr, 144, 4).length == 0, "no text, an empty line");

	FullEngineCoopClientLocalMessages local;
	CHECK(!local.add(CoopMessageLine{}, 10) && local.size() == 0, "an empty line is not kept");
	CoopMessageLogLedger ledger;
	ledger.beginSession(4);
	CoopMessageHistory history;
	ledger.append(Line(u"server 1"));
	history.merge(ledger.value(), 1000);
	CHECK(local.add(refusal, 2000), "the client keeps its own line");
	ledger.append(Line(u"server 2"));
	history.merge(ledger.value(), 3000);
	auto view = SelectFullEngineCoopClientMessageView(history, local, 4000);
	CHECK(view.count == 3 && view.sequences[0] == 1 && view.sequences[1] == FullEngineCoopClientLocalMessageSequence &&
		view.sequences[2] == 2 && view.lines[1].color == 144 && view.lines[1].text[0] == u'A',
		"the client's line stands between the server's lines it came between, with no sequence");
	CHECK(SelectFullEngineCoopClientMessageView(history, local, 11500).count == 2,
		"the client's line fades after ten seconds like the server's");
	CHECK(local.add(refusal, 3000), "a second line at the same moment as a server line");
	view = SelectFullEngineCoopClientMessageView(history, local, 4000);
	CHECK(view.count == 4 && view.sequences[2] == 2 && view.sequences[3] == FullEngineCoopClientLocalMessageSequence,
		"on a tie the client's own line is the newer");
	for (int i = 0; i < 6; ++i) local.add(refusal, 5000 + i);
	CHECK(local.size() == FullEngineCoopClientMessageViewLines && local.at(0) == 5000,
		"the client keeps only its newest lines");
	view = SelectFullEngineCoopClientMessageView(history, local, 6000);
	CHECK(view.count == FullEngineCoopClientMessageViewLines && view.sequences[0] == 0 && view.sequences[5] == 0,
		"six lines in all, the newest of both lists");
	const auto alone = SelectFullEngineCoopClientMessageView(CoopMessageHistory{}, local, 6000);
	CHECK(alone.count == FullEngineCoopClientMessageViewLines, "the client's lines show without any server line");
	CHECK(SelectFullEngineCoopClientMessageView(history, FullEngineCoopClientLocalMessages{}, 4000).count ==
		SelectFullEngineCoopClientMessageView(history, 4000).count, "no lines of its own, the server's view");
}

// V prints the campaign's settings for one player only: they stand in that player's
// own list among the server's lines, on the map as in a sector.
void OwnLines()
{
	CoopMessageLogLedger ledger;
	ledger.beginSession(8);
	ledger.append(Line(u"server 1"));
	CoopMessageHistory history;
	history.merge(ledger.value(), 1000);
	const std::uint64_t before = history.changes();
	CHECK(!history.addOwn(CoopMessageLine{}, 1500) && history.size() == 1 && history.changes() == before, "an empty line is not kept");
	CHECK(history.addOwn(Line(u"own"), 2000) && history.size() == 2 && history.changes() == before + 1 &&
		history.lastSequence() == 1 && history.missed() == 0, "the player's own line is no line of the server's");
	ledger.append(Line(u"server 2"));
	CHECK(history.merge(ledger.value(), 3000) == 1 && history.size() == 3 && history.at(1).sequence == 0 &&
		history.at(1).line.text[0] == u'o' && history.at(2).sequence == 2 && history.missed() == 0 &&
		history.changes() == before + 2, "the server's next line follows it and nothing is missed");
	const auto view = SelectFullEngineCoopClientMessageView(history, 4000);
	CHECK(view.count == 3 && view.lines[1].text[0] == u'o', "in a sector it shows with the others");
	// Once is what V prints at most.
	for (int twice = 0; twice < 2; ++twice)
		for (std::size_t i = 0; i < MaximumCoopCampaignSettingsLines; ++i) history.addOwn(Line(u"settings"), 4500);
	CHECK(history.at(0).sequence == 1 && history.at(2).sequence == 2, "V, pressed twice, takes away none of the server's lines");
	for (std::size_t i = 0; i < CoopMessageHistoryLines; ++i) history.addOwn(Line(u"more"), 5000);
	CHECK(history.size() == CoopMessageHistoryLines && history.at(0).receivedAt == 5000, "the oldest line makes room");
}

int main()
{
	Codec();
	Ledger();
	History();
	OwnLines();
	View();
	LocalLines();
	if (failures) return 1;
	std::printf("coop message log tests passed\n");
	return 0;
}
