// The boxes of the strategic map in the shared book: the pages there and back, bytes that
// are not one, and what the client remembers of them.
#include "CoopMapBoxes.h"
#include <Ja2/CoopClientMapBoxState.h>
#include <Ja2/FullEngineCoopClientMapBattle.h>
#include <Ja2/FullEngineCoopClientMapBoxes.h>

#include <cstdio>
#include <string>
#include <vector>

using namespace CoopSession;
using namespace CoopClientMapBoxes;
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

using Bytes = std::vector<std::uint8_t>;

template <class Value, class Write>
Bytes Page(const Value& value, Write write)
{
	CoopBookWriter page;
	write(page, value);
	return page.bytes();
}

// No shorter page and none with a byte more is taken for this one.
template <class Value, class Read>
bool OnlyWhole(const Bytes& bytes, Read read)
{
	Value value;
	for (std::size_t size = 0; size < bytes.size(); ++size)
		if (read(Bytes(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size)), value)) return false;
	Bytes longer = bytes;
	longer.push_back(0);
	return !read(longer, value) && read(bytes, value);
}

CoopMapNotice Told(std::uint32_t number, const wchar_t* text, std::uint8_t x = 0, std::uint8_t y = 0,
	CoopMapNoticeKind kind = CoopMapNoticeKind::Box)
{
	CoopMapNotice notice;
	notice.number = number;
	notice.kind = kind;
	notice.x = x;
	notice.y = y;
	notice.text = text;
	return notice;
}

void NoticePage()
{
	const auto readable = [](const std::vector<CoopMapNotice>& notices) {
		std::vector<CoopMapNotice> output;
		return ReadCoopMapNotices(Page(notices, &WriteCoopMapNotices), output);
	};
	const std::vector<CoopMapNotice> notices{Told(3, L"Enemy forces have just taken over Drassen.", 13, 4),
		Told(4, L"", 13, 4, CoopMapNoticeKind::Locator), Told(9, L"The mine of Drassen is lost.", 13, 4, CoopMapNoticeKind::SectorLost)};
	const Bytes bytes = Page(notices, &WriteCoopMapNotices);
	std::vector<CoopMapNotice> read;
	CHECK(ReadCoopMapNotices(bytes, read) && read.size() == 3 && read[0].number == 3 && read[0].text == notices[0].text &&
		read[1].kind == CoopMapNoticeKind::Locator && read[1].x == 13 && read[2].y == 4, "notices there and back");
	CHECK(OnlyWhole<std::vector<CoopMapNotice>>(bytes, &ReadCoopMapNotices), "part of a page is no page");

	std::vector<CoopMapNotice> many;
	for (std::uint32_t i = 1; i <= 20; ++i) many.push_back(Told(i, L"told"));
	CHECK(ReadCoopMapNotices(Page(many, &WriteCoopMapNotices), read) && read.size() == MaximumCoopMapNotices &&
		read.front().number == 13 && read.back().number == 20, "a page holds the last few");
	CHECK(ReadCoopMapNotices(Page(std::vector<CoopMapNotice>{}, &WriteCoopMapNotices), read) && read.empty(), "no notice yet is a page too");

	CHECK(!readable({Told(0, L"a")}) && !readable({Told(2, L"a"), Told(2, L"b")}) && !readable({Told(2, L"a"), Told(1, L"b")}),
		"the numbers go up from one");
	CHECK(!readable({Told(1, L"")}) && !readable({Told(1, L"a", 17, 1)}) && !readable({Told(1, L"a", 0, 4)}), "words, and a sector of the map");
	CHECK(!readable({Told(1, L"", 0, 0, CoopMapNoticeKind::Locator)}) && !readable({Told(1, L"a", 0, 0, CoopMapNoticeKind::SectorLost)}) &&
		!readable({Told(1, L"a", 1, 1, static_cast<CoopMapNoticeKind>(4))}) && !readable({Told(1, L"a", 1, 1, static_cast<CoopMapNoticeKind>(0))}),
		"a pointer points somewhere, and there are three kinds");
}

CoopMapUpdateBox UpdateOf(std::size_t mercs)
{
	CoopMapUpdateBox box;
	box.number = 5;
	box.reason = 2;
	for (std::size_t i = 0; i < mercs; ++i)
	{
		CoopMapUpdateMerc merc;
		merc.face = static_cast<std::uint16_t>(300 + i);
		merc.imp = i == 1;
		merc.lifeMax = 80; merc.life = 60; merc.bleeding = 70; merc.breathMax = 100; merc.morale = 55;
		merc.name = L"Ivan";
		box.mercs.push_back(merc);
	}
	return box;
}

void UpdatePage()
{
	CoopMapUpdateBox read;
	const auto readable = [&](const CoopMapUpdateBox& box) { return ReadCoopMapUpdateBox(Page(box, &WriteCoopMapUpdateBox), read); };
	CHECK(readable(UpdateOf(2)) && read.number == 5 && read.reason == 2 && read.mercs.size() == 2 && read.mercs[1].face == 301 &&
		read.mercs[1].imp && !read.mercs[0].imp && read.mercs[0].name == L"Ivan" && read.mercs[0].bleeding == 70, "the update box there and back");
	CHECK(OnlyWhole<CoopMapUpdateBox>(Page(UpdateOf(2), &WriteCoopMapUpdateBox), &ReadCoopMapUpdateBox), "part of a box is no box");
	CHECK(readable(UpdateOf(33)) && read.mercs.size() == MaximumCoopMapUpdateMercs, "stock's box has twenty places");
	CHECK(!readable(UpdateOf(0)), "a box without mercs is none");
	CoopMapUpdateBox box = UpdateOf(1);
	box.reason = 6;
	CHECK(!readable(box), "six reasons");
	box = UpdateOf(1); box.number = 0;
	CHECK(!readable(box), "a box has a number");
	box = UpdateOf(1); box.mercs[0].life = 81;
	CHECK(!readable(box), "no bar is taller than its place");
	box = UpdateOf(1); box.mercs[0].morale = 101;
	CHECK(!readable(box), "nor the morale's");
}

void GearPage()
{
	CoopMapGearQuestion gear, read;
	const auto readable = [&] { return ReadCoopMapGearQuestion(Page(gear, &WriteCoopMapGearQuestion), read); };
	gear.question = 7;
	gear.merc = TacticalEntityId{3, 44};
	gear.text = L"Where should the equipment go?";
	CHECK(readable() && !read.choice() && !read.rehire && read.merc == gear.merc && read.text == gear.text,
		"a question with only an OK button");
	gear.rehire = true;
	CHECK(readable() && read.rehire, "somebody who may stay");
	gear.here = L"C5"; gear.dropOff = L"Drassen";
	CHECK(readable() && read.choice() && read.here == L"C5" && read.dropOff == L"Drassen", "two places to choose from");
	CHECK(OnlyWhole<CoopMapGearQuestion>(Page(gear, &WriteCoopMapGearQuestion), &ReadCoopMapGearQuestion), "part of a question is none");
	gear.here.clear();
	CHECK(!readable(), "one place is no choice");
	gear.here = L"C5"; gear.merc = {};
	CHECK(!readable(), "it is about somebody");
	gear.merc = TacticalEntityId{3, 44}; gear.question = 0;
	CHECK(!readable(), "it has a number");
	gear.question = 7; gear.text.clear();
	CHECK(!readable(), "it asks something");
}

// Each button of the gear box says its own place, and the answer cannot say anything else.
void GearAnswers()
{
	using Choice = CoopMapGearChoice;
	CoopMapGearQuestion gear;
	gear.question = 7;
	gear.merc = TacticalEntityId{3, 44};
	gear.text = L"Where should the equipment go?";
	CoopMapGearAnswer read;
	const auto sent = [&](std::size_t button) {
		CoopBookWriter order;
		WriteCoopMapGearAnswer(order, GearAnswerOf(gear, button));
		return ReadCoopMapGearAnswer(order.bytes(), read) && read.question == 7;
	};
	CHECK(GearButtonsOf(gear).count == 1 && sent(0) && read.choice == Choice::Here && read.place.empty(), "OK alone names no place");
	gear.rehire = true;
	CHECK(GearButtonsOf(gear).count == 2 && sent(0) && read.choice == Choice::Here && sent(1) && read.choice == Choice::Rehire && read.place.empty(),
		"OK and Rehire");
	gear.here = L"C5"; gear.dropOff = L"B13";
	CHECK(GearButtonsOf(gear).count == 3 && sent(0) && read.choice == Choice::Here && read.place == L"C5" && sent(1) &&
		read.choice == Choice::DropOff && read.place == L"B13" && sent(2) && read.choice == Choice::Rehire && read.place.empty(),
		"two places and Rehire");
	gear.rehire = false;
	CHECK(GearButtonsOf(gear).count == 2 && sent(1) && read.choice == Choice::DropOff, "two places");

	const auto readable = [&](std::uint32_t question, std::uint8_t choice, const wchar_t* place) {
		CoopBookWriter order;
		order.u32(question); order.u8(choice); order.text(place);
		return ReadCoopMapGearAnswer(order.bytes(), read);
	};
	CHECK(readable(7, 0, L"C5") && !readable(0, 0, L"C5") && !readable(7, 3, L"C5") && !readable(7, 1, L"") && !readable(7, 2, L"C5"),
		"an answer that means nothing is none");

	// Stock's places in a box 380 wide.
	const auto x = &FullEngineCoopClientMapMessageButtonX;
	CHECK(x(380, 1, 0) == 159 && x(380, 2, 0) == 121 && x(380, 2, 1) == 197, "one or two buttons in the middle");
	CHECK(x(380, 3, 0) == 81 && x(380, 3, 1) == 157 && x(380, 3, 2) == 233, "three as stock's MSG_BOX_FLAG_GENERICCONTRACT");
}

void MapPages()
{
	CoopMapState map, read;
	map.everHired = true;
	map.sleepers = {{TacticalEntityId{1, 10}, CoopMapSleepRefusal::NotTired}, {TacticalEntityId{2, 11}, CoopMapSleepRefusal::EnemiesInSector}};
	map.ended = {TacticalEntityId{4, 13}};
	const Bytes bytes = Page(map, &WriteCoopMapState);
	CHECK(ReadCoopMapState(bytes, read) && read.everHired && read.ended == map.ended && read.sleeper(TacticalEntityId{2, 11}) &&
		read.sleeper(TacticalEntityId{2, 11})->why == CoopMapSleepRefusal::EnemiesInSector && !read.sleeper(TacticalEntityId{2, 12}),
		"what the map's clicks need");
	CHECK(OnlyWhole<CoopMapState>(bytes, &ReadCoopMapState), "part of it is nothing");
	map.sleepers[0].why = static_cast<CoopMapSleepRefusal>(6);
	CHECK(!ReadCoopMapState(Page(map, &WriteCoopMapState), read), "a reason nobody knows");
	map.sleepers.clear(); map.ended = {TacticalEntityId{}};
	CHECK(!ReadCoopMapState(Page(map, &WriteCoopMapState), read), "nobody's contract");
	// A count far beyond the bytes there are.
	CHECK(!ReadCoopMapState(Bytes{1, 0xFF, 0xFF, 0, 0}, read), "a page that promises too much");

	const std::vector<CoopMapRetreat> ways{{9, 1, 9, 2}, {9, 1, 8, 1}};
	std::vector<CoopMapRetreat> back;
	CHECK(ReadCoopMapRetreats(Page(ways, &WriteCoopMapRetreats), back) && back == ways, "the ways back");
	CHECK(OnlyWhole<std::vector<CoopMapRetreat>>(Page(ways, &WriteCoopMapRetreats), &ReadCoopMapRetreats), "part of them is none");
	CHECK(!ReadCoopMapRetreats(Page(std::vector<CoopMapRetreat>{{9, 1, 7, 1}}, &WriteCoopMapRetreats), back) &&
		!ReadCoopMapRetreats(Page(std::vector<CoopMapRetreat>{{9, 1, 9, 0}}, &WriteCoopMapRetreats), back) &&
		!ReadCoopMapRetreats(Page(std::vector<CoopMapRetreat>{{9, 1, 9, 1}}, &WriteCoopMapRetreats), back) &&
		!ReadCoopMapRetreats(Page(std::vector<CoopMapRetreat>{{9, 1, 10, 2}}, &WriteCoopMapRetreats), back), "only to a neighbour");
}

const std::wstring& Words(const Notices& notices)
{
	static const std::wstring none;
	return notices.box() ? notices.box()->text : none;
}

void ToldBoxes()
{
	Notices notices;
	notices.follow(1, {Told(1, L"old"), Told(2, L"older")}, 0);
	CHECK(!notices.box(), "whoever joins is not told what was told before");
	notices.follow(1, {Told(1, L"old"), Told(2, L"older"), Told(3, L"first", 5, 6), Told(4, L"second")}, 10);
	CHECK(Words(notices) == L"first" && notices.box()->sector == Sector{5, 6}, "a new one opens");
	notices.follow(1, {Told(3, L"first", 5, 6), Told(4, L"second")}, 20);
	notices.close();
	CHECK(Words(notices) == L"second", "in the order they came, each once");
	notices.close();
	CHECK(!notices.box(), "and then none");
	notices.close();

	notices.tell(L"Ivan isn't tired.");
	notices.tell(L"Ivan isn't tired.");
	notices.tell(L"");
	notices.close();
	CHECK(!notices.box(), "a second click gives no second box");
	notices.tell(L"one");
	const std::uint32_t one = notices.box() ? notices.box()->number : 0;
	for (int i = 0; i < 16; ++i) notices.tell(L"more " + std::to_wstring(i));
	const std::uint32_t pushed = notices.box() ? notices.box()->number : 0;
	CHECK(one && pushed > one, "a box that was pushed out is not taken for the next one");
	while (notices.box()) notices.close();

	notices.follow(1, {Told(5, L"while here")}, 30);
	notices.lost();
	CHECK(Words(notices) == L"while here", "a box that stands stays through a broken line");
	notices.follow(1, {Told(5, L"while here"), Told(6, L"while away")}, 40);
	notices.close();
	CHECK(!notices.box(), "whoever comes back is not told what happened meanwhile");
	notices.follow(1, {Told(7, L"next")}, 50);
	CHECK(Words(notices) == L"next", "but what comes next");
	notices.follow(2, {Told(1, L"other campaign")}, 60);
	CHECK(!notices.box(), "another campaign starts afresh");
	notices.follow(2, {Told(1, L"other campaign"), Told(2, L"its first")}, 70);
	CHECK(Words(notices) == L"its first" && notices.box()->number > pushed, "with its own numbers, and no box looks like an old one");
	notices.close();

	// The numbers go on when the server loads a save, and the page is empty for a while.
	notices.follow(2, {}, 80);
	notices.follow(2, {Told(2, L"its first")}, 90);
	CHECK(!notices.box(), "an empty page does not make old news new");
	for (std::uint32_t i = 3; i < 60; ++i) notices.follow(2, {Told(i, (L"box " + std::to_wstring(i)).c_str())}, 100);
	std::size_t boxes = 0;
	for (; notices.box(); notices.close()) ++boxes;
	CHECK(boxes == Notices::MostBoxes, "nobody has to close a hundred");

	notices.follow(2, {Told(60, L"", 4, 8, CoopMapNoticeKind::Locator), Told(61, L"The mine is lost.", 4, 8, CoopMapNoticeKind::SectorLost)}, 1000);
	CHECK(!notices.box() && notices.pointed(1000) == Sector{4, 8} && notices.pointed(1000 + Notices::PointingMs - 1).valid() &&
		!notices.pointed(1000 + Notices::PointingMs).valid(), "a sector flashes while somebody talks about it");
	CHECK(notices.lossWords({4, 8}) && std::wstring(notices.lossWords({4, 8})) == L"The mine is lost." && !notices.lossWords({4, 9}),
		"the words for a lost sector wait for the campaign's own notice");
}

void Bloodcats()
{
	Notices notices;
	notices.battle(8, L"ambushed by bloodcats");
	notices.tell(L"something else");
	CHECK(notices.holdsBattle() && Words(notices) == L"ambushed by bloodcats", "the box comes before the panel");
	notices.battle(8, L"ambushed by bloodcats");
	notices.close();
	notices.battle(8, L"ambushed by bloodcats");
	CHECK(!notices.holdsBattle() && Words(notices) == L"something else", "once for each battle");
	notices.battle(9, L"");
	CHECK(!notices.holdsBattle(), "other battles have none");
	notices.battle(10, L"a lair");
	notices.battle(0, L"");
	CHECK(!notices.holdsBattle() && Words(notices) == L"something else", "the box goes with its battle");
	notices.battle(11, L"something else");
	CHECK(notices.holdsBattle(), "the same words may be about a battle now");
}

void Answers()
{
	Answered answered;
	CHECK(!answered.down(0) && !answered.down(3), "nothing answered yet");
	answered.sent(3);
	CHECK(answered.down(3) && !answered.down(4), "the box is down at the click, the next one is not");
	answered.again();
	CHECK(!answered.down(3), "it comes back when the answer did not count");

	const TacticalEntityId ivan{1, 7}, ice{2, 8}, again{1, 9};
	ContractEnds ends;
	TacticalEntityId unknown{};
	const auto next = [&](const std::vector<TacticalEntityId>& ended) {
		return ends.next(ended, [&](const TacticalEntityId& merc) { return merc != unknown; });
	};
	CHECK(!next({}).valid() && next({ivan, ice}) == ivan, "the first merc whose time is up");
	unknown = ivan;
	CHECK(next({ivan, ice}) == ice, "whoever is not on the list yet does not hold up the others");
	unknown = {};
	CHECK(next({ivan, ice}) == ivan, "and has their turn later");
	ends.opened(ivan);
	CHECK(next({ivan, ice}) == ice, "then the second");
	ends.opened(ice);
	CHECK(!next({ivan, ice}).valid(), "each once");
	CHECK(next({ice, again}) == again, "somebody else in the same place counts");
	CHECK(next({ivan}) == ivan, "and a contract that ends again");
	ends.opened(ivan);
	ends.reset();
	CHECK(next({ivan}) == ivan, "whoever comes back sees the menu again");

	// Rehire opens the menu again, also for somebody whose contract runs on.
	ends.opened(ivan);
	ends.want(ivan);
	CHECK(next({ivan}) == ivan, "a merc who stays after all");
	ends.opened(ivan);
	CHECK(!next({ivan}).valid(), "once");
	ends.want(ice);
	CHECK(next({}) == ice, "with a contract that has not ended");
	ends.reset();
	CHECK(!next({}).valid(), "but not after a new start");
}

void Panel()
{
	namespace Battle = FullEngineCoopClientMapBattle;
	using Help = Battle::AutoResolveHelp;
	namespace Code = Battle::Code;
	CHECK(Battle::WantedListHeight(2, 0) == Battle::WantedListHeight(2, 1) && Battle::WantedListHeight(3, 1) - Battle::WantedListHeight(2, 1) == Battle::RowHeight,
		"an empty list has one row");
	CHECK(Battle::AutoResolveHelpOf(Code::EnteringEnemySector) == Help::Disabled && Battle::AutoResolveHelpOf(Code::EnteringBloodcatLair) == Help::Disabled &&
		Battle::AutoResolveHelpOf(Code::Ambush) == Help::NotInAmbush && Battle::AutoResolveHelpOf(Code::BloodcatAmbush) == Help::NotInAmbush &&
		Battle::AutoResolveHelpOf(Code::Invasion) == Help::Works, "stock's three help texts");

	ListScroll scroll;
	scroll.begin(1);
	scroll.page(false, 100, 120);
	CHECK(scroll.offset(100, 120) == 0, "a list that fits does not scroll");
	scroll.page(false, 300, 120);
	CHECK(scroll.offset(300, 120) == 120, "Page Down goes one list on");
	scroll.page(false, 300, 120);
	CHECK(scroll.offset(300, 120) == 180, "as far as its end");
	CHECK(scroll.offset(200, 120) == 80 && scroll.offset(90, 120) == 0, "it may get shorter");
	scroll.page(true, 300, 120);
	scroll.page(true, 300, 120);
	CHECK(scroll.offset(300, 120) == 0, "Page Up goes back to the top");
	scroll.page(false, 300, 120);
	scroll.begin(1);
	CHECK(scroll.offset(300, 120) == 120, "the same battle keeps its place");
	scroll.begin(2);
	CHECK(scroll.offset(300, 120) == 0, "another starts at the top");

	CHECK(Opening::Percent(0) == 0 && Opening::Percent(250) < 25 && Opening::Percent(750) > 75 && Opening::Percent(1000) == 100 &&
		Opening::Percent(1000000) == 100, "it starts slowly and ends fast");
	bool rises = true;
	for (std::uint64_t ms = 10; ms <= 1000; ms += 10) rises = rises && Opening::Percent(ms) >= Opening::Percent(ms - 10);
	CHECK(rises, "it never shrinks");
	Opening opening;
	const Rect place{100, 50, 261, 400};
	CHECK(!opening.running(0) && opening.begin(4, 5000) && !opening.begin(4, 5500) && opening.running(5500), "once for each battle");
	const Rect start = opening.at(5000, 400, 300, place), end = opening.at(6000, 400, 300, place);
	CHECK(start.x == 400 && start.y == 300 && start.width == 1 && start.height == 1, "out of the battle's sector");
	CHECK(end.x == place.x && end.y == place.y && end.width == place.width && end.height == place.height && !opening.running(6000), "into its place");
	opening.forget();
	CHECK(opening.begin(4, 9000), "the panel that comes back grows again");
}

void Arrows()
{
	const auto ways = RetreatWays({{9, 1, 9, 2}, {9, 1, 8, 1}, {9, 1, 9, 2}, {5, 5, 5, 4}}, {9, 1});
	CHECK(!ways[0] && !ways[1] && ways[2] && ways[3], "south and west out of this sector only");
	const auto other = RetreatWays({{5, 5, 5, 4}, {5, 5, 6, 5}}, {5, 5});
	CHECK(other[0] && other[1] && !other[2] && !other[3], "north and east");
	// A sector of 20 by 18 dots, an arrow of 6 by 10.
	const auto at = [](int way, bool entering) { return RetreatArrowPlace(way, 20, 18, 6, 10, entering); };
	const auto is = [](Point point, std::int32_t x, std::int32_t y) { return point.x == x && point.y == y; };
	CHECK(is(at(0, false), 7, -10) && is(at(1, false), 20, 4) && is(at(2, false), 7, 18) && is(at(3, false), -6, 4), "in the middle of each side");
	CHECK(is(at(0, true), 11, -10) && is(at(2, true), 3, 18) && is(at(1, true), 20, 10) && is(at(3, true), -6, -2), "beside whoever comes in");
}

void UpdateBox()
{
	const UpdateLayout one = LayoutUpdate(1, 400, 300);
	CHECK(one.columns == 2 && one.rows == 1 && one.width == 140 && one.height == 98 && one.x == 330 && one.y == 251, "one merc");
	CHECK(LayoutUpdate(4, 400, 300).rows == 2 && !LayoutUpdate(4, 400, 300).fourWide(), "four in two rows");
	const UpdateLayout five = LayoutUpdate(5, 400, 300);
	CHECK(five.fourWide() && five.rows == 2 && five.width == 280, "five are four wide");
	CHECK(LayoutUpdate(20, 400, 300).rows == 5, "twenty in five rows");
	CHECK(one.buttonX(0) == one.x && one.buttonX(1) == one.x + 70 && five.buttonX(0) == five.x + 70 && five.buttonX(1) == five.x + 140 &&
		one.buttonY() == one.y + one.height - 18, "the buttons stay in the middle");
}
}

int main()
{
	NoticePage();
	UpdatePage();
	GearPage();
	GearAnswers();
	MapPages();
	ToldBoxes();
	Bloodcats();
	Answers();
	Panel();
	Arrows();
	UpdateBox();
	if (!failures) std::puts("the map's boxes: all checks passed");
	return failures ? 1 : 0;
}
