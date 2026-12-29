// The songs, sounds, fades and loading pictures around the co-op game: the page the
// server writes (Multiplayer/CoopAtmosphere.h) and what the client makes of it
// (Ja2/CoopClientAtmospherePolicy.h).
#include <CoopAtmosphere.h>
#include <Ja2/CoopClientAtmospherePolicy.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

using namespace CoopSession;

namespace
{
int failures = 0;

#define CHECK(condition, words) \
	do { if (!(condition)) { ++failures; std::fprintf(stderr, "FAIL %d: %s\n", __LINE__, words); } } while (0)

CoopAtmosphere Storm()
{
	CoopAtmosphere value;
	value.music = CoopMusicSituation::Battle;
	value.creatures = true;
	value.x = 9;
	value.y = 1;
	value.landing = true;
	value.weather = CoopWeather::Thunderstorm;
	value.lightning = 0xFFFE;
	return value;
}

bool Read(const std::vector<std::uint8_t>& bytes, CoopAtmosphere& output)
{
	CoopBookReader reader(bytes);
	return ReadCoopAtmosphere(reader, output);
}

void ThePageThereAndBack()
{
	for (const CoopAtmosphere& value : {CoopAtmosphere{}, Storm()})
	{
		CoopBookWriter writer;
		CHECK(WriteCoopAtmosphere(writer, value) && writer.size() == CoopAtmosphereWireSize, "the page is written");
		CoopAtmosphere back;
		back.lightning = 77;
		CHECK(Read(writer.bytes(), back) && SameCoopAtmosphere(value, back), "the page reads back as it was");
	}
	CHECK(!SameCoopAtmosphere(CoopAtmosphere{}, Storm()), "two pages differ");
}

void ABrokenPage()
{
	CoopBookWriter writer;
	CHECK(WriteCoopAtmosphere(writer, Storm()), "the page is written");
	const std::vector<std::uint8_t> good = writer.bytes();
	CoopAtmosphere kept = Storm();
	kept.lightning = 5;
	const CoopAtmosphere before = kept;
	for (std::size_t length = 0; length < good.size(); ++length)
		CHECK(!Read({good.begin(), good.begin() + static_cast<std::ptrdiff_t>(length)}, kept), "a short page is refused");
	std::vector<std::uint8_t> longer = good;
	longer.push_back(0);
	CHECK(!Read(longer, kept), "a longer page is refused");
	// Every byte that has a limit, over it.
	const struct { std::size_t at; std::uint8_t value; } hostile[] = {
		{0, 5}, {0, 255}, {1, 2}, {2, 0}, {2, 17}, {3, 0}, {3, 17}, {4, 1}, {4, 4}, {5, 2}, {6, 5}, {6, 255}};
	for (const auto& change : hostile)
	{
		std::vector<std::uint8_t> bytes = good;
		bytes[change.at] = change.value;
		CHECK(!Read(bytes, kept), "a value over its limit is refused");
	}
	CHECK(SameCoopAtmosphere(kept, before), "a refused page changes nothing");
	CoopBookReader none(nullptr, 0);
	CHECK(!ReadCoopAtmosphere(none, kept), "no page is refused");

	CoopAtmosphere wrong;
	wrong.weather = CoopWeather::Rain;
	CoopBookWriter output;
	CHECK(!WriteCoopAtmosphere(output, wrong) && !output.size(), "no weather without a sector");
	wrong = Storm();
	wrong.z = 1;
	CHECK(!WriteCoopAtmosphere(output, wrong) && !output.size(), "no storm underground");
	wrong = Storm();
	wrong.music = CoopMusicSituation::Count;
	CHECK(!WriteCoopAtmosphere(output, wrong) && !output.size(), "no song that is none");
}

CoopMercVoice Voice(std::uint16_t profile, std::uint16_t voice, bool low)
{
	CoopMercVoice row;
	row.profile = profile;
	row.voice = voice;
	row.low = low;
	return row;
}

void TheTeamsVoices()
{
	const auto team = std::make_unique<CoopMercVoices>(), back = std::make_unique<CoopMercVoices>();
	CoopBookWriter none;
	WriteCoopMercVoices(none, *team);
	CHECK(!none.size() && team->find(0) == nullptr, "no mercs, no page");
	// Barry has number 0; the player's own merc took the third voice.
	CHECK(team->add(Voice(0, 0, false)) && team->add(Voice(51, 3, true)) && team->add(Voice(254, 254, false)), "three mercs");
	CHECK(!team->add(Voice(254, 1, false)) && !team->add(Voice(9, 9, false)) && team->count == 3, "each once and in order");
	CoopBookWriter writer;
	WriteCoopMercVoices(writer, *team);
	CHECK(writer.size() == 2 + 3 * CoopMercVoiceWireSize, "the page is written");
	const std::vector<std::uint8_t> good = writer.bytes();
	const auto read = [&back](const std::vector<std::uint8_t>& bytes) {
		CoopBookReader reader(bytes);
		return ReadCoopMercVoices(reader, *back);
	};
	CHECK(read(good) && back->count == 3, "and read back");
	const CoopMercVoice* const own = back->find(51);
	CHECK(own && own->voice == 3 && own->low, "the chosen voice, in low spirits");
	CHECK(back->find(0) && !back->find(0)->low && back->find(254) && !back->find(50) && !back->find(255), "and only who is there");
	for (std::size_t length = 0; length < good.size(); ++length)
		CHECK(!read({good.begin(), good.begin() + static_cast<std::ptrdiff_t>(length)}) && !back->count, "a short page is refused");
	std::vector<std::uint8_t> bytes = good;
	bytes.push_back(0);
	CHECK(!read(bytes) && !back->count, "a longer page is refused");
	bytes = good;
	bytes[6] = 2;
	CHECK(!read(bytes) && !back->count, "spirits are low or not");
	bytes = good;
	bytes[7] = 0;
	CHECK(!read(bytes) && !back->count, "nobody twice");
	CHECK(!read({0, 0}), "a page without anybody is none");
	bytes.assign(2 + 256 * CoopMercVoiceWireSize, 0);
	bytes[1] = 1;
	for (std::size_t row = 0; row < 256; ++row) bytes[2 + row * CoopMercVoiceWireSize] = static_cast<std::uint8_t>(row);
	CHECK(!read(bytes) && !back->count, "more than there can be are refused");
	team->count = 0;
	for (std::uint16_t profile = 0; profile < MaximumCoopMercVoices; ++profile) CHECK(team->add(Voice(profile, 1, false)), "a full team");
	CHECK(!team->add(Voice(400, 1, false)), "and no more");
}

void TheLastingSounds()
{
	CoopLastingSounds sounds, back;
	CoopBookWriter none;
	WriteCoopLastingSounds(none, sounds);
	CHECK(!none.size(), "no sounds, no page");
	CoopLastingSound queen, fan;
	queen.slot = 2; queen.grid = 12345; queen.sound = 500; queen.volume = 15;
	fan.slot = 9; fan.grid = 0; fan.sound = 5001; fan.volume = 127; fan.always = true;
	CHECK(sounds.add(queen) && sounds.add(fan) && !sounds.add(queen), "each once and in order");
	CoopLastingSound wrong = queen;
	CoopLastingSounds other;
	wrong.grid = -1;
	CHECK(!other.add(wrong), "a sound is somewhere");
	wrong = queen; wrong.volume = 128;
	CHECK(!other.add(wrong), "no louder than stock can");
	wrong = queen; wrong.slot = 10;
	CHECK(!other.add(wrong) && !other.count, "stock keeps ten of them");
	CoopBookWriter writer;
	WriteCoopLastingSounds(writer, sounds);
	CHECK(writer.size() == 2 + 2 * CoopLastingSoundWireSize, "the page is written");
	const std::vector<std::uint8_t> good = writer.bytes();
	const auto read = [&back](const std::vector<std::uint8_t>& bytes) {
		CoopBookReader reader(bytes);
		return ReadCoopLastingSounds(reader, back);
	};
	CHECK(read(good) && back.count == 2 && back.rows[0] == queen && back.rows[1] == fan, "and read back");
	for (std::size_t length = 0; length < good.size(); ++length)
		CHECK(!read({good.begin(), good.begin() + static_cast<std::ptrdiff_t>(length)}) && !back.count, "a short page is refused");
	std::vector<std::uint8_t> bytes = good;
	bytes.push_back(0);
	CHECK(!read(bytes) && !back.count, "a longer page is refused");
	bytes = good;
	bytes[2 + CoopLastingSoundWireSize] = 2;
	CHECK(!read(bytes) && !back.count, "no slot twice");
	CHECK(!read({0, 0}), "a page without any is none");
}

void ATriumphIsNewsForAWhile()
{
	CoopMusicNews news;
	CHECK(news.observe(CoopMusicSituation::Battle, 1000) == CoopMusicSituation::Battle, "a battle");
	CHECK(news.observe(CoopMusicSituation::Battle, 9000000) == CoopMusicSituation::Battle, "a battle stays a battle");
	CHECK(news.observe(CoopMusicSituation::Victory, 9000001) == CoopMusicSituation::Victory, "a victory");
	CHECK(news.observe(CoopMusicSituation::Victory, 9000000 + CoopMusicNewsMilliseconds) == CoopMusicSituation::Victory,
		"still a victory");
	CHECK(news.observe(CoopMusicSituation::Victory, 9000001 + CoopMusicNewsMilliseconds) == CoopMusicSituation::Nothing,
		"an old victory is no news");
	CHECK(news.observe(CoopMusicSituation::Death, 9900000) == CoopMusicSituation::Death, "a death is news again");
	CHECK(news.observe(CoopMusicSituation::Nothing, 9900001) == CoopMusicSituation::Nothing, "and quiet after it");
	CoopMusicNews restored;
	CHECK(restored.observe(CoopMusicSituation::Victory, 0) == CoopMusicSituation::Victory &&
		restored.observe(CoopMusicSituation::Victory, CoopMusicNewsMilliseconds) == CoopMusicSituation::Nothing,
		"also when the first look finds it");
}

void LightningIsCounted()
{
	CoopRisingCount count;
	CHECK(count.observe(false) == 0 && count.observe(true) == 1 && count.observe(true) == 1, "one flash counts once");
	CHECK(count.observe(false) == 1 && count.observe(true) == 2, "the next one counts again");
}

void TheRightSong()
{
	CoopAtmosphere page;
	CHECK(CoopClientSongFor(false, false, nullptr) == CoopClientSong::MainMenu, "no campaign: the main menu's");
	CHECK(CoopClientSongFor(false, true, &page) == CoopClientSong::MainMenu, "no laptop without a campaign");
	CHECK(CoopClientSongFor(true, false, nullptr) == CoopClientSong::Nothing, "no page yet: the quiet one");
	page.music = CoopMusicSituation::Battle;
	CHECK(CoopClientSongFor(true, true, &page) == CoopClientSong::Laptop, "the laptop has its own");
	const struct { CoopMusicSituation situation; CoopClientSong song; } songs[] = {
		{CoopMusicSituation::Nothing, CoopClientSong::Nothing},
		{CoopMusicSituation::EnemyPresent, CoopClientSong::EnemyPresent},
		{CoopMusicSituation::Battle, CoopClientSong::Battle},
		{CoopMusicSituation::Victory, CoopClientSong::Victory},
		{CoopMusicSituation::Death, CoopClientSong::Death}};
	for (const auto& row : songs)
	{
		page.music = row.situation;
		CHECK(CoopClientSongFor(true, false, &page) == row.song, "every situation has its song");
	}

	CoopClientSongChoice choice;
	CHECK(choice.choose(CoopClientSong::MainMenu, false), "the first song is set");
	CHECK(!choice.choose(CoopClientSong::MainMenu, false), "the same song is not set again");
	CHECK(choice.choose(CoopClientSong::Victory, false), "a victory is set");
	CHECK(!choice.choose(CoopClientSong::Nothing, true), "the triumph plays to its end");
	CHECK(choice.choose(CoopClientSong::EnemyPresent, true), "but new enemies are heard at once");
	CHECK(choice.choose(CoopClientSong::Victory, false) && choice.choose(CoopClientSong::Nothing, false),
		"after the triumph the quiet song follows");
}

void TheHour()
{
	CHECK(CoopClientMinuteOfDay(0) == 0 && CoopClientMinuteOfDay(86400u + 3661u) == 61, "the minute of the day");
	const struct { unsigned hour, minute; CoopClientDayPart part; } times[] = {
		{0, 0, CoopClientDayPart::Night}, {6, 46, CoopClientDayPart::Night}, {6, 47, CoopClientDayPart::Dawn},
		{7, 4, CoopClientDayPart::Dawn}, {7, 5, CoopClientDayPart::Day}, {20, 56, CoopClientDayPart::Day},
		{20, 57, CoopClientDayPart::Dusk}, {21, 14, CoopClientDayPart::Dusk}, {21, 15, CoopClientDayPart::Night},
		{23, 59, CoopClientDayPart::Night}};
	for (const auto& row : times)
		CHECK(CoopClientDayPartAt(row.hour * 60 + row.minute) == row.part, "stock's part of the day");
	CHECK(CoopClientNightTime(6 * 60 + 59) && !CoopClientNightTime(7 * 60) && !CoopClientNightTime(20 * 60 + 59) &&
		CoopClientNightTime(21 * 60), "stock's NightTime");
	CHECK(CoopClientDarkOutside(414) && !CoopClientDarkOutside(415) && !CoopClientDarkOutside(1264) &&
		CoopClientDarkOutside(1265), "the steady sound's night");
}

void ThunderAfterLightning()
{
	CoopClientThunder thunder;
	CHECK(!thunder.observe(7, 1000, 2000) && !thunder.observe(7, 900000, 2000), "what was there before is not heard");
	CHECK(!thunder.observe(8, 900001, 2000) && !thunder.observe(8, 902000, 2000), "not at once");
	CHECK(thunder.observe(8, 902001, 2000) && !thunder.observe(8, 902002, 2000), "once, after its delay");
	CHECK(!thunder.observe(0, 902003, 0) && thunder.observe(0, 902004, 0), "the counter may wrap");
	thunder.forget();
	CHECK(!thunder.observe(3, 902005, 10) && !thunder.observe(3, 999999, 10), "another connection starts quietly");
}

void TheFlash()
{
	CoopClientLightning lightning;
	CHECK(!lightning.observe(7, 1000, 0) && !lightning.observe(7, 5000, 0), "what was there before is not seen");
	// Stock's three strikes, step by step.
	const std::uint8_t strikes[3][11] = {{15, 0, 0, 6, 0, 0, 0, 0, 0, 0, 0}, {15, 0, 0, 6, 0, 15, 0, 6, 0, 0, 0},
		{15, 0, 15, 0, 0, 0, 0, 0, 0, 0, 0}};
	std::uint16_t count = 7;
	std::uint64_t at = 10000;
	for (unsigned strike = 0; strike < 3; ++strike, at += 1000)
	{
		++count;
		for (unsigned step = 0; step < 11; ++step)
			CHECK(lightning.observe(count, at + (step * 1000 + 59) / 60, step ? 9 : strike) == strikes[strike][step],
				"every step is as bright as stock's");
	}
	CHECK(lightning.observe(0, at, 1) == 15 && !lightning.observe(0, at + 600, 1), "a flash whose steps were missed is over");
	lightning.forget();
	CHECK(!lightning.observe(3, at + 700, 1) && lightning.observe(4, at + 701, 1) == 15, "another sector starts dark");
}

void TheZoom()
{
	const auto first = CoopClientZoomAt(0, 1024, 768);
	CHECK(first.percentage == 0 && first.left == 0 && first.top == 0 && first.right == 1024 && first.bottom == 768 &&
		!first.darken, "it starts with the whole map");
	const auto last = CoopClientZoomAt(CoopClientZoomMilliseconds, 640, 480);
	CHECK(last.percentage == 100 && last.left == 536 && last.top == 367 && last.right == 635 && last.bottom == 441 &&
		last.darken, "it ends on stock's part of the screen");
	std::int32_t before = 0;
	for (std::uint64_t at = 0; at <= CoopClientZoomMilliseconds + 100; at += 10)
	{
		const auto frame = CoopClientZoomAt(at, 640, 480);
		CHECK(frame.percentage >= before && frame.left < frame.right && frame.top < frame.bottom, "it only goes in");
		before = frame.percentage;
	}
	CHECK(CoopClientFadeInAlpha(0) == 255 && CoopClientFadeInAlpha(110) == 128 && CoopClientFadeInAlpha(220) == 0 &&
		CoopClientFadeInAlpha(~std::uint64_t{0}) == 0, "a picture comes up out of the black");
	CHECK(CoopClientFadeOutAlpha(0) == 0 && CoopClientFadeOutAlpha(220) == 255, "and goes away into it");
}

CoopClientSceneNow At(std::uint64_t now, bool map, bool entering)
{
	CoopClientSceneNow scene;
	scene.nowMilliseconds = now;
	scene.campaign = true;
	scene.map = map;
	scene.entering = entering;
	return scene;
}

void FromTheMapToASector()
{
	using Part = CoopClientScenePart;
	CoopClientScene scene;
	bool capture = true;
	CHECK(scene.advance({}, capture) == Part::Title && !capture, "without a campaign stock's title picture");
	CHECK(scene.advance(At(1000, true, false), capture) == Part::None && !capture, "the map draws itself");
	scene.mapShown();
	CHECK(scene.holdsLoading(1500, true) && !scene.holdsLoading(1500, false), "a sector waits for the zoom, if there is one");
	CHECK(!scene.hidesPointer(), "the map has its pointer");
	CHECK(scene.advance(At(2000, false, true), capture) == Part::Zoom && capture, "the zoom starts with the map's picture");
	CHECK(scene.advance(At(3999, false, true), capture) == Part::Zoom && !capture && scene.elapsed(3999) == 1999 &&
		scene.holdsLoading(3999, true) && scene.hidesPointer(), "it goes on, without a pointer");
	CHECK(!scene.holdsLoading(4000, true) && scene.advance(At(4000, false, true), capture) == Part::Loading && !capture,
		"then the loading picture");
	CHECK(scene.advance(At(90000, false, true), capture) == Part::Loading && !scene.hidesPointer(), "as long as it takes");
	scene.sectorShown();
	CHECK(scene.part() == Part::None && !scene.holdsLoading(90001, true), "the sector is there, and stays there");

	CoopClientSceneNow quick = At(2000, false, true);
	quick.zoom = false;
	CoopClientScene plain;
	(void)plain.advance(At(1000, true, false), capture);
	plain.mapShown();
	CHECK(plain.advance(quick, capture) == Part::Loading, "stock's option leaves the zoom out");

	CoopClientScene hidden;
	(void)hidden.advance(At(1000, true, false), capture);
	hidden.mapShown();
	hidden.covered();
	CHECK(hidden.advance(At(1016, true, false), capture) == Part::None && !capture, "a page over the map changes nothing there");
	hidden.covered();
	CHECK(hidden.advance(At(2000, false, true), capture) == Part::Loading && !capture && !hidden.holdsLoading(2000, true),
		"a sector that comes then has no picture of that page to zoom into");
}

void FromASectorOn()
{
	using Part = CoopClientScenePart;
	CoopClientScene scene;
	bool capture = false;
	CHECK(scene.advance(At(500, false, true), capture) == Part::Loading && !capture && !scene.holdsLoading(500, true),
		"who joins a battle sees its loading picture at once");
	scene.sectorShown();
	CHECK(scene.advance(At(1000, false, false), capture) == Part::Held && capture, "leaving it keeps its picture");
	CHECK(scene.advance(At(1016, false, false), capture) == Part::Held && !capture, "which is kept once");
	CHECK(scene.holdsLoading(1020, true), "the next sector waits for the fade");
	CHECK(scene.advance(At(1032, false, true), capture) == Part::FadeOut && !capture && scene.holdsLoading(1033, true),
		"the next sector: the old one fades away");
	CHECK(scene.advance(At(1032 + CoopClientFadeMilliseconds, false, true), capture) == Part::Loading,
		"and the loading picture follows");
	scene.sectorShown();
	(void)scene.advance(At(5000, false, false), capture);
	CHECK(scene.advance(At(5100, true, false), capture) == Part::None, "or the map comes");
	scene.mapShown();
	CHECK(scene.advance(At(6000, false, false), capture) == Part::Held && capture, "the map stands behind a notice");
	CHECK(scene.advance(At(6016, true, false), capture) == Part::None && !capture, "and goes on after it");
	scene.mapShown();
	CoopClientSceneNow lost;
	lost.nowMilliseconds = 7000;
	CHECK(scene.advance(lost, capture) == Part::Title && !capture, "a lost connection shows the title picture");
	CHECK(scene.advance(At(7100, false, true), capture) == Part::Loading, "and no zoom from a map that is long gone");
	CHECK(scene.advance(At(7200, false, false), capture) == Part::Loading, "the loading picture stands until another comes");
}

// The server hangs up at every way into a sector and out of it, and is back in a moment.
void TheConnectionIsAwayForAMoment()
{
	using Part = CoopClientScenePart;
	const auto away = [](std::uint64_t milliseconds) {
		CoopClientSceneNow now;
		now.nowMilliseconds = milliseconds;
		now.returning = true;
		return now;
	};
	CoopClientScene scene;
	bool capture = true;
	CHECK(scene.advance(away(100), capture) == Part::Title && !capture && !scene.away() && !scene.quiet(100),
		"before the first campaign it is the title picture, with its words");
	scene.sectorShown();
	CHECK(scene.advance(away(1000), capture) == Part::Held && capture && scene.away() && scene.quiet(1000), "a sector that is left stands");
	CHECK(scene.advance(away(1016), capture) == Part::Held && !capture && scene.quiet(1000 + CoopClientQuietMilliseconds - 1),
		"without a word");
	CHECK(!scene.quiet(1000 + CoopClientQuietMilliseconds), "until it takes too long");
	CHECK(scene.advance(At(2000, true, false), capture) == Part::None && !capture && !scene.away() && !scene.quiet(2000),
		"and the map follows it at once");
	scene.mapShown();
	CHECK(scene.advance(At(3000, false, true), capture) == Part::Zoom && capture, "the map zooms");
	CHECK(scene.advance(away(3500), capture) == Part::Zoom && !capture && scene.quiet(3500) && scene.holdsLoading(3500, true),
		"and goes on with it while the server loads the sector");
	CHECK(scene.advance(away(3000 + CoopClientZoomMilliseconds), capture) == Part::Loading && !capture, "then the loading picture");
	CHECK(scene.advance(At(5100, false, true), capture) == Part::Loading && !scene.away() && scene.quiet(90000), "which has no words however long");
	scene.sectorShown();
	(void)scene.advance(away(9000), capture);
	CHECK(scene.advance(At(9100, false, true), capture) == Part::FadeOut && !capture, "the way from sector to sector fades the kept picture");
	CoopClientSceneNow gone;
	gone.nowMilliseconds = 9200;
	CHECK(scene.advance(gone, capture) == Part::Title && !scene.away(), "who has left the server for good is back at the title");
}

void TheTurnBegins()
{
	CoopClientTurnSound turn;
	CHECK(!turn.observe(true, true, 4, false, 0), "a fight that goes on already is quiet");
	CHECK(!turn.observe(true, true, 4, false, 0) && !turn.observe(true, false, 5, false, 0), "the enemy's turn is quiet, too");
	CHECK(turn.observe(true, false, 5, true, 1) && !turn.observe(true, false, 5, true, 1), "an interrupt is heard once");
	CHECK(turn.observe(true, false, 5, true, 2), "and the next one again");
	CHECK(turn.observe(true, true, 6, false, 2) && !turn.observe(true, true, 6, false, 2), "the players' turn is heard once");
	CHECK(!turn.observe(true, false, 6, false, 2) && !turn.observe(true, true, 6, false, 2),
		"a turn that goes on after an interrupt is not a new one");
	CHECK(!turn.observe(false, true, 6, false, 2) && turn.observe(true, true, 6, false, 2), "a new fight is heard");
	turn.forget();
	CHECK(!turn.observe(false, false, 0, false, 0) && turn.observe(true, true, 1, false, 0), "a fight that begins is heard");
}

void ButtonsAndAnswers()
{
	CoopClientButtonSound sound;
	CHECK(sound.observe(0) == CoopClientClick::None && sound.observe(3) == CoopClientClick::In, "a button goes down");
	CHECK(sound.observe(3) == CoopClientClick::None && sound.observe(0) == CoopClientClick::Out, "and comes up");
	CHECK(sound.observe(4) == CoopClientClick::In && sound.observe(5) == CoopClientClick::In, "another one goes down");

	constexpr std::int32_t columns = 160;
	const std::int32_t from = 50 * columns + 50;
	CHECK(!CoopClientAnswersMove(from, from, columns) && !CoopClientAnswersMove(from, from + 5, columns) &&
		!CoopClientAnswersMove(from, from - 5 * columns - 5, columns), "a short way is walked in silence");
	CHECK(!std::strcmp(CoopClientWordFor(false, false).name, "ok") && !std::strcmp(CoopClientWordFor(true, false).name, "attn") &&
		!std::strcmp(CoopClientWordFor(false, true).name, "lmok") && !std::strcmp(CoopClientWordFor(true, true).name, "lmattn"),
		"stock's words, in low spirits, too");
	bool counted[CoopClientWords] = {};
	for (const bool attention : {false, true})
		for (const bool low : {false, true})
		{
			const std::size_t index = CoopClientWordFor(attention, low).index;
			CHECK(index < CoopClientWords && !counted[index], "each word has its own files");
			if (index < CoopClientWords) counted[index] = true;
		}
	CHECK(CoopClientAnswersMove(from, from + 6, columns) && CoopClientAnswersMove(from, from - 6 * columns, columns),
		"a longer one gets an answer");
	CHECK(!CoopClientAnswersMove(-1, from, columns) && !CoopClientAnswersMove(from, -1, columns) &&
		!CoopClientAnswersMove(from, 0, 0), "nothing without a place");
}
}

int main()
{
	ThePageThereAndBack();
	ABrokenPage();
	TheTeamsVoices();
	TheLastingSounds();
	ATriumphIsNewsForAWhile();
	LightningIsCounted();
	TheRightSong();
	TheHour();
	ThunderAfterLightning();
	TheFlash();
	TheZoom();
	FromTheMapToASector();
	FromASectorOn();
	TheConnectionIsAwayForAMoment();
	TheTurnBegins();
	ButtonsAndAnswers();
	std::printf("co-op atmosphere: %d failures\n", failures);
	return failures ? 1 : 0;
}
