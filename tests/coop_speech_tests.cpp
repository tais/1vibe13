#include "CoopSpeech.h"

#include <Ja2/CoopClientFaceMoves.h>
#include <Utils/VoiceFileLength.h>

#include <cstdio>
#include <random>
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

PeerIdentity Player(std::uint8_t number)
{
	PeerIdentity player{};
	player[0] = number;
	return player;
}

CoopSpokenLine Line(CoopLineKind kind = CoopLineKind::Merc)
{
	CoopSpokenLine line;
	line.kind = kind;
	line.profile = 11;
	line.speaker = {20, 7};
	line.quote = 61;
	line.milliseconds = 4200;
	line.name = L"Ivan";
	line.text = L"\"\u0414\u0430.\"";
	line.voices = {"SPEECH\\011_061.ogg", "speech/011_062.wav"};
	line.face.family = 1;
	line.face.index = 11;
	line.face.camouflage = 4;
	line.face.variant = 'c';
	line.face.blinkEvery = 3000;
	line.face.expressionEvery = 2000;
	line.face.smallSpots = {8, 5, 9, 21};
	line.face.bigSpots = {13, 34, 13, 55};
	line.here = true;
	line.life = 60; line.lifeMax = 88; line.bleeding = 10;
	line.breath = 70; line.breathMax = 95; line.morale = 55;
	line.place = L"A9: Omerta";
	line.mapX = -20; line.mapY = 40;
	line.grid = 12345; line.level = 1; line.raise = 30;
	return line;
}

std::vector<std::uint8_t> Bytes(const CoopSpokenLine& line)
{
	CoopBookWriter page;
	WriteCoopSpokenLine(line, page);
	return page.bytes();
}

void LinesThereAndBack()
{
	CoopSpokenLine line = Line();
	line.number = 41;
	const auto bytes = Bytes(line);
	CoopSpokenLine back;
	CHECK(ReadCoopSpokenLine(bytes, back), "a line is read back");
	CHECK(back.number == 41 && back.kind == CoopLineKind::Merc && back.profile == 11 && back.speaker == line.speaker &&
		back.quote == 61 && back.milliseconds == 4200, "who says what and for how long");
	CHECK(back.name == line.name && back.text == line.text && back.place == line.place, "the words");
	CHECK(back.voices == line.voices && back.face == line.face, "the voice and the face");
	CHECK(back.here && back.life == 60 && back.lifeMax == 88 && back.bleeding == 10 && back.breath == 70 &&
		back.breathMax == 95 && back.morale == 55, "the bars");
	CHECK(back.mapX == -20 && back.mapY == 40 && back.grid == 12345 && back.level == 1 && back.raise == 30, "the places");

	for (std::size_t size = 0; size < bytes.size(); ++size)
	{
		CoopSpokenLine untouched;
		CHECK(!ReadCoopSpokenLine({bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size)}, untouched) &&
			!untouched.number, "half a line is no line");
	}
	auto longer = bytes;
	longer.push_back(0);
	CHECK(!ReadCoopSpokenLine(longer, back), "nor is one with something behind it");

	// Whatever comes over the line, reading it ends and yields only lines that make sense.
	std::mt19937 dice{4711};
	for (int round = 0; round < 4000; ++round)
	{
		auto broken = bytes;
		for (int i = 0; i < 3; ++i) broken[dice() % broken.size()] = static_cast<std::uint8_t>(dice());
		CoopSpokenLine read;
		if (ReadCoopSpokenLine(broken, read)) CHECK(ValidCoopSpokenLine(read), "a broken line is refused or makes sense");
	}
}

void LinesThatMakeNoSense()
{
	const auto refused = [](void (*change)(CoopSpokenLine&)) {
		CoopSpokenLine line = Line();
		line.number = 1;
		change(line);
		return !ValidCoopSpokenLine(line);
	};
	CHECK(refused([](CoopSpokenLine& line) { line.number = 0; }), "a line has a number");
	CHECK(refused([](CoopSpokenLine& line) { line.text.clear(); }), "and words");
	CHECK(refused([](CoopSpokenLine& line) { line.milliseconds = 0; }), "and takes time");
	CHECK(refused([](CoopSpokenLine& line) { line.milliseconds = MaximumCoopSpokenMilliseconds + 1; }), "but not for ever");
	CHECK(refused([](CoopSpokenLine& line) { line.face.variant = '/'; }), "a picture's letter is a letter");
	CHECK(refused([](CoopSpokenLine& line) { line.kind = CoopLineKind::Box; line.grid = -1; }), "a box stands over a tile");
	CHECK(refused([](CoopSpokenLine& line) { line.voices.assign(4, "a.wav"); }), "three voices at most");
	for (const char* path : {"", "..\\Ja2.ini", "speech\\..\\..\\a.wav", "/etc/a.wav", "\\\\host\\a.wav", "C:\\a.wav", "a%n.wav",
		"a\n.wav"})
		CHECK(!ValidCoopVoicePath(path), "a voice lies inside the game's own data");
	CHECK(!ValidCoopVoicePath(std::string(MaximumCoopVoicePath + 1, 'a')), "and its name fits");
	CHECK(ValidCoopVoicePath("NPC_SPEECH\\d_057_3.wav") && ValidCoopVoicePath("Speech/Big Voice-2.mp3"), "stock's names do");
}

void OrdersAndMutedMercs()
{
	CoopBookWriter order;
	WriteCoopEndLine(9, order);
	std::uint32_t number = 0;
	CHECK(ReadCoopEndLine(order.bytes(), number) && number == 9, "the line to end");
	CHECK(!ReadCoopEndLine({9, 0, 0}, number) && !ReadCoopEndLine({0, 0, 0, 0}, number), "needs its number");

	CoopBookWriter mute;
	WriteCoopMuteMerc({3, 8}, true, mute);
	TacticalEntityId merc;
	bool quiet = false;
	CHECK(ReadCoopMuteMerc(mute.bytes(), merc, quiet) && merc == TacticalEntityId{3, 8} && quiet, "the merc to keep quiet");
	CHECK(!ReadCoopMuteMerc({3, 0, 8, 0, 0, 0}, merc, quiet), "whole or not at all");

	CoopBookWriter talk;
	WriteCoopTalkToTeammate({3, 8}, {5, 1}, talk);
	TacticalEntityId teammate;
	CHECK(ReadCoopTalkToTeammate(talk.bytes(), merc, teammate) && merc == TacticalEntityId{3, 8} && teammate == TacticalEntityId{5, 1},
		"who talks to whom");
	auto cut = talk.bytes();
	cut.pop_back();
	CHECK(!ReadCoopTalkToTeammate(cut, merc, teammate) && !ReadCoopTalkToTeammate(mute.bytes(), merc, teammate), "both of them");
	CHECK(CoopTalkToTeammateOrder != CoopMuteMercOrder && CoopTalkToTeammateOrder != CoopEndLineOrder &&
		CoopBookOrderChapter(CoopTalkToTeammateOrder) == CoopBookChapter::Speech, "an order of its own");

	CoopBookWriter page;
	WriteCoopMutedMercs({{3, 8}, {5, 1}}, page);
	std::vector<TacticalEntityId> muted;
	CHECK(ReadCoopMutedMercs(page.bytes(), muted) && muted.size() == 2 && muted[1] == TacticalEntityId{5, 1}, "the quiet mercs");
	auto broken = page.bytes();
	broken[0] = 200;
	CHECK(!ReadCoopMutedMercs(broken, muted) && muted.size() == 2, "a count that is not there is refused");
	CoopBookWriter tooMany;
	WriteCoopMutedMercs(std::vector<TacticalEntityId>(MaximumCoopMutedMercs + 9, {1, 1}), tooMany);
	CHECK(ReadCoopMutedMercs(tooMany.bytes(), muted) && muted.size() == MaximumCoopMutedMercs, "never more than the page holds");
}

void TheServerNumbersItsLines()
{
	CoopSpeechLedger ledger;
	CHECK(!ledger.say(CoopSpokenLine{}) && !ledger.head().newest, "a line without words has no number");
	for (std::uint32_t i = 1; i <= 40; ++i) CHECK(ledger.say(Line()) == i, "the numbers rise");
	const auto pages = ledger.pages();
	for (std::uint32_t i = 25; i <= 40; ++i)
	{
		CoopSpokenLine line;
		CHECK(ReadCoopSpokenLine(pages[CoopSpeechPageOf(i) - CoopSpeechFirstLinePage], line) && line.number == i,
			"the last sixteen lines each have their page");
	}
	// The longest line there can be still fits a page of the book.
	CoopSpokenLine longest = Line();
	longest.name.assign(200, L'W');
	longest.text.assign(2000, L'\u0436');
	longest.place.assign(200, L'W');
	longest.voices.assign(3, std::string(MaximumCoopVoicePath, 'a'));
	CHECK(ledger.say(longest) == 41, "a long line is said");
	const auto& page = ledger.pages()[41 % CoopSpeechLinePages];
	CoopSpokenLine back;
	CHECK(page.size() <= MaximumCoopBookPageBytes && ReadCoopSpokenLine(page, back) &&
		back.text.size() == MaximumCoopSpokenText, "cut to what a page holds");
}

void WhoEndsALine()
{
	const auto one = Player(1), two = Player(2);
	CoopSpeechLedger ledger;
	const std::uint32_t merc = ledger.say(Line());
	CHECK(!ledger.skip(merc, one, false, {one, two}), "one player's click leaves the line to the other");
	CHECK(!ledger.skip(merc, one, false, {one, two}), "however often");
	CHECK(ledger.skip(merc, two, false, {one, two}), "it is over once both had enough");
	ledger.over(false);
	CHECK(!ledger.skip(merc, two, false, {one, two}) && !ledger.talking(), "and then there is nothing to end");
	CHECK(ledger.head().cuts.empty(), "a line somebody ended is not broken off for the other");

	const std::uint32_t panel = ledger.say(Line(CoopLineKind::Panel));
	CHECK(!ledger.skip(merc, one, true, {one, two}), "an old number ends nothing");
	CHECK(!ledger.skip(panel, two, false, {one, two}), "who only watches the talk panel does not hurry it");
	CHECK(ledger.skip(panel, one, true, {one, two}), "whoever talks there does");
	ledger.over(false);

	const std::uint32_t dealer = ledger.say(Line(CoopLineKind::Shop));
	CHECK(dealer && !ledger.skip(dealer, two, false, {one, two}), "nobody hurries a dealer from outside their shop");
	CHECK(ledger.skip(dealer, one, true, {one, two}), "the customer does");
	ledger.over(false);

	const std::uint32_t last = ledger.say(Line());
	CHECK(ledger.skip(last, two, false, {two}), "a player alone needs nobody else");
	// The speaker falls in the middle of the line.
	ledger.over(true);
	CHECK(ledger.head().cut(last) && !ledger.head().cut(panel), "a line that was broken off says so");
	const std::uint32_t box = ledger.say(Line(CoopLineKind::Box));
	const std::uint32_t during = ledger.say(Line());
	CHECK(ledger.talking() == during, "a box and a face talk side by side");
	ledger.boxOver(true);
	CHECK(ledger.head().cut(box) && ledger.talking() == during, "and end each on their own");
	for (int i = 0; i < 30; ++i) { (void)ledger.say(Line()); ledger.over(true); }
	CHECK(ledger.head().cuts.size() == CoopSpeechCuts, "only the last ones are kept");
	CoopBookWriter page;
	WriteCoopSpeechHead(ledger.head(), page);
	CoopSpeechHead head;
	CHECK(ReadCoopSpeechHead(page.bytes(), head) && head.newest == ledger.head().newest && head.cuts == ledger.head().cuts,
		"the head there and back");
	CHECK(!ReadCoopSpeechHead({1, 0, 0, 0, 1, 0, 2, 0, 0, 0}, head), "nobody breaks off a line nobody said");
}

// What one client sees of a server.
struct Client
{
	CoopSpeechEar ear;
	void look(const CoopSpeechLedger& server)
	{
		const CoopSpeechHead head = server.head();
		ear.head(&head);
		for (const auto& page : server.pages())
		{
			CoopSpokenLine line;
			if (ReadCoopSpokenLine(page, line)) (void)ear.take(line);
		}
	}
};

void WhatAClientPlays()
{
	CoopSpeechLedger server;
	Client one;
	one.look(server);
	(void)server.say(Line());
	(void)server.say(Line());
	one.look(server);
	one.look(server);
	CHECK(one.ear.waiting() == 2, "each line comes once");
	CHECK(one.ear.next() && one.ear.talking().number == 1 && !one.ear.next(), "one after the other");
	one.ear.over();
	CHECK(one.ear.next() && one.ear.talking().number == 2, "in the order they were said");
	one.look(server);
	CHECK(!one.ear.waiting(), "and never again");

	// Somebody who comes later hears nothing old, and neither does one who comes back.
	Client late;
	late.look(server);
	CHECK(!late.ear.waiting(), "a new player hears nothing old");
	one.ear.head(nullptr);
	CHECK(!one.ear.talking().number, "without a connection nobody talks");
	(void)server.say(Line());
	one.look(server);
	CHECK(!one.ear.waiting(), "nothing said meanwhile is caught up on");
	(void)server.say(Line());
	one.look(server);
	late.look(server);
	CHECK(one.ear.waiting() == 1 && late.ear.waiting() == 2, "but what comes now");

	// One player ends the line; the other's goes on.
	(void)one.ear.next();
	(void)late.ear.next();
	one.ear.over();
	server.over(false);
	late.look(server);
	CHECK(!one.ear.talking().number && late.ear.talking().number && !late.ear.cutShort(), "one skip does not cut the other's text");
	late.ear.over();
	(void)late.ear.next();

	// The speaker dies: the line stops wherever it is said, and where it waits.
	const std::uint32_t dying = server.say(Line());
	late.look(server);
	one.look(server);
	(void)one.ear.next();
	CHECK(one.ear.talking().number == dying, "the line is said");
	server.over(true);
	one.look(server);
	late.look(server);
	CHECK(one.ear.cutShort(), "a line is broken off with its speaker");
	CHECK(!late.ear.cutShort() && !late.ear.waiting(), "and who has not heard it yet does not start it");

	// The server counts from the start again: what it says now is new, whatever its number.
	late.ear.over();
	(void)server.say(Line());
	late.look(server);
	CHECK(late.ear.next(), "somebody talks");
	CoopSpeechLedger again;
	(void)again.say(Line());
	late.look(again);
	CHECK(!late.ear.talking().number && !late.ear.waiting(), "nothing old goes on after a new start");
	(void)again.say(Line());
	late.look(again);
	CHECK(late.ear.waiting() == 1 && late.ear.next() && late.ear.talking().number == 2, "and new lines are heard");
}

void BoxesAndCrowds()
{
	CoopSpeechLedger server;
	Client client;
	client.look(server);
	(void)server.say(Line(CoopLineKind::Box));
	(void)server.say(Line());
	client.look(server);
	CHECK(client.ear.box().number == 1 && client.ear.waiting() == 1, "a box waits for no face");
	(void)server.say(Line(CoopLineKind::Box));
	client.look(server);
	CHECK(client.ear.box().number == 3, "the newest box takes the last one's place");
	server.boxOver(true);
	client.look(server);
	CHECK(!client.ear.box().number, "a box goes when the server takes it away");
	client.look(server);
	CHECK(!client.ear.box().number, "and stays away");

	(void)server.say(Line(CoopLineKind::Panel));
	client.look(server);
	CHECK(client.ear.panelTalks(), "the panel is about to talk");
	for (int i = 0; i < 12; ++i) { (void)server.say(Line()); client.look(server); }
	CHECK(client.ear.waiting() == CoopSpeechEar::MaximumWaiting, "a crowd does not talk for minutes");
	(void)client.ear.next();
	CHECK(client.ear.talking().number == 9, "the oldest are left out");
}

void DealersTalk()
{
	CoopSpeechLedger server;
	CoopSpeechEar customer, other;
	const auto look = [&](CoopSpeechEar& ear, bool trades) {
		const CoopSpeechHead head = server.head();
		ear.head(&head);
		for (const auto& page : server.pages())
		{
			CoopSpokenLine line;
			if (!page.empty() && ReadCoopSpokenLine(page, line)) (void)ear.take(line, trades);
		}
	};
	look(customer, true);
	look(other, false);
	(void)server.say(Line(CoopLineKind::Shop));
	(void)server.say(Line());
	look(customer, true);
	look(other, false);
	CHECK(customer.waiting() == 2, "the customer hears the dealer");
	CHECK(other.waiting() == 1 && other.next() && other.talking().kind == CoopLineKind::Merc, "nobody outside the shop does");
	look(other, true);
	CHECK(!other.waiting(), "nor later, when they trade themselves");
}

// Skyrider answers the player who plots for him; nobody else hears it.
void ALineOfOnesOwn()
{
	CoopSpeechLedger server;
	Client client;
	CoopSpokenLine own = Line(CoopLineKind::Outside);
	own.profile = 97; own.quote = 20;
	CHECK(!client.ear.tell(own), "nothing is said without a connection");
	client.look(server);
	(void)server.say(Line());
	client.look(server);
	CHECK(client.ear.tell(own) && client.ear.tell(own) && client.ear.waiting() == 2, "said once, behind what waits");
	(void)server.say(Line());
	client.look(server);
	(void)client.ear.next();
	CHECK(client.ear.talking().number == 1, "first what the server said before it");
	client.ear.over();
	(void)client.ear.next();
	CHECK(client.ear.talking().number == CoopOwnLine && client.ear.talking().quote == 20, "then the client's own");
	CHECK(client.ear.tell(own) && client.ear.waiting() == 1, "nobody repeats what they are saying");
	server.over(true);
	client.look(server);
	CHECK(!client.ear.cutShort(), "the server does not know of it and does not break it off");
	client.ear.over();
	(void)client.ear.next();
	CHECK(!client.ear.talking().number, "the line behind it was broken off");
	const std::uint32_t later = server.say(Line());
	client.look(server);
	(void)client.ear.next();
	CHECK(client.ear.talking().number == later && later != CoopOwnLine, "and the server's lines go on");
	client.ear.over();
	CHECK(client.ear.tell(own) && client.ear.waiting() == 1, "later he may say it again");
	own.kind = CoopLineKind::Box;
	CHECK(!client.ear.tell(own), "a box is no line of his");
}

void FacesMove()
{
	std::minstd_rand dice{7};
	const auto roll = [&](std::uint32_t below) { return static_cast<std::uint32_t>(dice() % below); };
	CoopClientFaceMoves face;
	CHECK(!face.started() && !face.step(1000, true, false, roll).mouth, "a face that has not begun is still");
	face.start(1000, 3000, 2000, roll);
	bool blinked = false, frowned = false, opened = false, shut = false;
	std::uint8_t mouth = 0;
	for (std::uint64_t now = 1000; now < 61000; now += 16)
	{
		const auto frames = face.step(now, true, false, roll);
		CHECK(frames.eyes <= 4 && (frames.mouth == 0 || (frames.mouth >= 5 && frames.mouth <= 7)), "only frames of the picture");
		blinked |= frames.eyes == 2;
		frowned |= frames.eyes >= 3;
		opened |= frames.mouth != 0;
		shut |= mouth != 0 && frames.mouth == 0;
		mouth = frames.mouth;
	}
	CHECK(blinked && frowned && opened && shut, "eyes and mouth move while somebody talks");
	CHECK(!face.step(61016, true, true, roll).mouth, "the mouth is shut while the voice pauses");
	CHECK(!face.step(61500, false, false, roll).mouth, "and after it");
	bool onlyBlinks = true;
	for (std::uint64_t now = 62000; now < 90000; now += 16) onlyBlinks &= face.step(now, false, false, roll).eyes < 3 || now < 63000;
	CHECK(onlyBlinks, "a silent face only blinks");
}

void Put(std::vector<std::uint8_t>& bytes, std::uint64_t value, unsigned count)
{
	for (unsigned i = 0; i < count; ++i) bytes.push_back(i < 8 ? static_cast<std::uint8_t>(value >> (8 * i)) : std::uint8_t{0});
}
void Put(std::vector<std::uint8_t>& bytes, const char* text)
{
	while (*text) bytes.push_back(static_cast<std::uint8_t>(*text++));
}

void VoicesHaveALength()
{
	std::vector<std::uint8_t> wave;
	Put(wave, "RIFF"); Put(wave, 0, 4); Put(wave, "WAVEfmt "); Put(wave, 16, 4);
	Put(wave, 1, 2); Put(wave, 1, 2); Put(wave, 22050, 4); Put(wave, 22050, 4); Put(wave, 1, 2); Put(wave, 8, 2);
	Put(wave, "data"); Put(wave, 33075, 4);
	wave.resize(wave.size() + 33075);
	CHECK(VoiceFileMilliseconds(wave.data(), wave.size()) == 1500, "a wave file by its bytes");
	wave.resize(wave.size() - 11025);
	CHECK(VoiceFileMilliseconds(wave.data(), wave.size()) == 1000, "a wave file cut short by what is there");
	for (std::size_t size = 0; size < 60; ++size) (void)VoiceFileMilliseconds(wave.data(), size);
	// A file that claims to talk for minutes would hold the game that long.
	std::vector<std::uint8_t> slow;
	Put(slow, "RIFF"); Put(slow, 0, 4); Put(slow, "WAVEfmt "); Put(slow, 16, 4);
	Put(slow, 1, 2); Put(slow, 1, 2); Put(slow, 100, 4); Put(slow, 100, 4); Put(slow, 1, 2); Put(slow, 8, 2);
	Put(slow, "data"); Put(slow, 6100, 4);
	slow.resize(slow.size() + 5900);
	CHECK(VoiceFileMilliseconds(slow.data(), slow.size()) == 59000, "a long line is still a line");
	slow.resize(slow.size() + 200);
	CHECK(VoiceFileMilliseconds(slow.data(), slow.size()) == 0, "nobody talks for longer than a minute");

	std::vector<std::uint8_t> ogg;
	Put(ogg, "OggS"); Put(ogg, 0, 2); Put(ogg, 0, 8); Put(ogg, 0, 12); Put(ogg, 1, 1); Put(ogg, 30, 1);
	Put(ogg, 1, 1); Put(ogg, "vorbis"); Put(ogg, 0, 4); Put(ogg, 1, 1); Put(ogg, 44100, 4); Put(ogg, 0, 14);
	ogg.resize(300);
	Put(ogg, "OggS"); Put(ogg, 0x400, 2); Put(ogg, 88200, 8); Put(ogg, 0, 12);
	CHECK(VoiceFileMilliseconds(ogg.data(), ogg.size()) == 2000, "an ogg file by its last page");
	for (std::size_t size = 0; size < ogg.size(); ++size) (void)VoiceFileMilliseconds(ogg.data(), size);

	// 128 kbit/s and 44.1 kHz: 16000 bytes a second.
	std::vector<std::uint8_t> mpeg{0xFF, 0xFB, 0x90, 0x00};
	mpeg.resize(48000);
	CHECK(VoiceFileMilliseconds(mpeg.data(), mpeg.size()) == 3000, "an mp3 file by its rate");
	std::mt19937 dice{99};
	std::vector<std::uint8_t> noise(2048);
	for (int round = 0; round < 500; ++round)
	{
		for (auto& byte : noise) byte = static_cast<std::uint8_t>(dice());
		(void)VoiceFileMilliseconds(noise.data(), dice() % noise.size());
	}
	CHECK(VoiceFileMilliseconds(nullptr, 0) == 0, "nothing has no length");
}
}

int main()
{
	LinesThereAndBack();
	LinesThatMakeNoSense();
	OrdersAndMutedMercs();
	TheServerNumbersItsLines();
	WhoEndsALine();
	WhatAClientPlays();
	BoxesAndCrowds();
	DealersTalk();
	ALineOfOnesOwn();
	FacesMove();
	VoicesHaveALength();
	if (!failures) std::printf("co-op speech: all checks passed\n");
	return failures ? 1 : 0;
}
