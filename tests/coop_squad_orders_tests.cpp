#include "CoopBookServer.h"
#include "CoopPlayerPause.h"
#include "CoopSquadOrders.h"
#include "CoopSquadSpread.h"

#include "Ja2/CoopClientSquadGroup.h"

#include <chrono>
#include <cstdio>
#include <set>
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

constexpr TacticalEntityId Ivan{3, 11}, Fox{4, 12}, Grunty{5, 13}, Militia{140, 9};

// Every shorter message and one with a byte more is no such order.
template <class Read>
void Broken(const std::vector<std::uint8_t>& bytes, Read&& read, const char* what)
{
	bool refused = true;
	for (std::size_t size = 0; size < bytes.size(); ++size)
		refused = refused && !read(std::vector<std::uint8_t>(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size)));
	std::vector<std::uint8_t> longer = bytes;
	longer.push_back(0);
	CHECK(refused && !read(longer), what);
}

void GroupOrder()
{
	CoopGroupOrder order;
	order.action = CoopGroupAction::Move;
	order.mode = CoopGroupMode::Run | CoopGroupMode::Formation;
	order.level = 1;
	order.tile = 12345;
	order.mercs = {Ivan, Fox};
	CoopBookWriter write;
	WriteCoopGroupOrder(write, order);
	CoopGroupOrder read;
	CHECK(ReadCoopGroupOrder(write.bytes(), read) && read.action == order.action && read.mode == order.mode && read.level == 1 &&
		read.tile == 12345 && read.mercs == order.mercs, "a group order comes back as it was");
	Broken(write.bytes(), [](const std::vector<std::uint8_t>& bytes) { CoopGroupOrder out; return ReadCoopGroupOrder(bytes, out); },
		"a cut or longer group order is none");

	const auto refused = [](CoopGroupOrder wrong) {
		CoopBookWriter to;
		WriteCoopGroupOrder(to, wrong);
		CoopGroupOrder out;
		out.tile = 7;
		return !ReadCoopGroupOrder(to.bytes(), out) && out.tile == 7;
	};
	CoopGroupOrder wrong = order; wrong.mercs = {};
	CHECK(refused(wrong), "nobody is no group");
	wrong = order; wrong.mercs = {Ivan, Ivan};
	CHECK(refused(wrong), "the same merc twice");
	wrong = order; wrong.mercs = {Ivan, TacticalEntityId{}};
	CHECK(refused(wrong), "a merc who is none");
	wrong = order; wrong.tile = -1;
	CHECK(refused(wrong), "a move to nowhere");
	wrong = order; wrong.level = 2;
	CHECK(refused(wrong), "a third level");
	wrong = order; wrong.mode = 8;
	CHECK(refused(wrong), "a way of walking that is none");
	wrong = order; wrong.action = static_cast<CoopGroupAction>(9);
	CHECK(refused(wrong), "an order that is none");
	wrong = order; wrong.action = CoopGroupAction::Stance; wrong.mode = 3;
	CHECK(refused(wrong), "a stance that is none");
	wrong = order; wrong.mercs.clear();
	for (std::uint16_t i = 0; i <= MaximumCoopGroupMercs; ++i) wrong.mercs.push_back({i, 1});
	CHECK(refused(wrong), "more mercs than there are");
	for (const auto action : {CoopGroupAction::Look, CoopGroupAction::Stance, CoopGroupAction::Stealth, CoopGroupAction::Stop,
		CoopGroupAction::Reload})
	{
		CoopGroupOrder other = order;
		other.action = action;
		other.mode = 0;
		CHECK(!refused(other), "the other orders");
	}
}

void OtherOrders()
{
	CoopBookWriter write;
	WriteCoopExchangeOrder(write, {Ivan, Fox});
	CoopExchangeOrder exchange;
	CHECK(ReadCoopExchangeOrder(write.bytes(), exchange) && exchange.merc == Ivan && exchange.other == Fox, "two who change places");
	Broken(write.bytes(), [](const std::vector<std::uint8_t>& bytes) { CoopExchangeOrder out; return ReadCoopExchangeOrder(bytes, out); },
		"a broken exchange");
	write.clear();
	WriteCoopExchangeOrder(write, {Ivan, Ivan});
	CHECK(!ReadCoopExchangeOrder(write.bytes(), exchange), "nobody changes places with themselves");

	CoopMilitiaOrder militia;
	militia.merc = Ivan; militia.militia = Militia; militia.line = CoopMilitiaLine::MoveTo; militia.tile = 5000; militia.level = 1;
	write.clear();
	WriteCoopMilitiaOrder(write, militia);
	CoopMilitiaOrder heard;
	CHECK(ReadCoopMilitiaOrder(write.bytes(), heard) && heard.line == CoopMilitiaLine::MoveTo && heard.tile == 5000 && heard.level == 1 &&
		heard.militia == Militia, "a militia order");
	Broken(write.bytes(), [](const std::vector<std::uint8_t>& bytes) { CoopMilitiaOrder out; return ReadCoopMilitiaOrder(bytes, out); },
		"a broken militia order");
	const auto refused = [](CoopMilitiaOrder wrong) {
		CoopBookWriter to;
		WriteCoopMilitiaOrder(to, wrong);
		CoopMilitiaOrder out;
		return !ReadCoopMilitiaOrder(to.bytes(), out);
	};
	militia.tile = -1;
	CHECK(refused(militia), "\"Move to\" needs its tile");
	militia.line = CoopMilitiaLine::Hold;
	CHECK(!refused(militia), "the others have none");
	militia.tile = 5000;
	CHECK(refused(militia), "and may not bring one");
	militia.tile = -1; militia.line = CoopMilitiaLine::Count;
	CHECK(refused(militia), "a line below the menu");

	for (std::uint8_t value = 0; value < 6; ++value)
	{
		CoopTurnModeOrder mode{};
		CHECK(ReadCoopTurnModeOrder({value}, mode) == (value >= 1 && value <= 4), "stock's four ways into turns and back");
	}
	write.clear();
	WriteCoopPauseOrder(write, {true, 7});
	CoopPauseOrder pause;
	CHECK(ReadCoopPauseOrder(write.bytes(), pause) && pause.pause && pause.serial == 7, "a pause order");
	Broken(write.bytes(), [](const std::vector<std::uint8_t>& bytes) { CoopPauseOrder out; return ReadCoopPauseOrder(bytes, out); },
		"a broken pause order");
}

// What stock's militia menu offers (DetermineWhichMilitiaControlMenusCanBeShown).
void MilitiaMenu()
{
	using Line = CoopMilitiaLine;
	const auto count = [](std::uint32_t may) {
		int lines = 0;
		for (int line = 0; line < static_cast<int>(Line::Count); ++line) lines += CoopMilitiaLineAllowed(static_cast<Line>(line), may);
		return lines;
	};
	CHECK(count(0) == 1 && CoopMilitiaLineAllowed(Line::Cancel, 0), "Cancel is always there");
	CHECK(count(CoopMilitiaMay::Hear) == 8 && !CoopMilitiaLineAllowed(Line::MoveTo, CoopMilitiaMay::Hear), "no \"Move to\" in turns");
	CHECK(count(CoopMilitiaMay::Hear | CoopMilitiaMay::MoveTo) == 9, "the upper half in real time");
	CHECK(count(CoopMilitiaMay::Radio) == 9 && !CoopMilitiaLineAllowed(Line::Attack, CoopMilitiaMay::Radio) &&
		CoopMilitiaLineAllowed(Line::AllAttack, CoopMilitiaMay::Radio), "a radio reaches all, not the one behind the wall");
	CHECK(count(7) == static_cast<int>(Line::Count) && !CoopMilitiaLineAllowed(Line::Count, 7), "everything");
}

void PagesOfTheChapter()
{
	CoopBookWriter write;
	CoopPausePage pause;
	pause.serial = 4; pause.paused = true; pause.mine = true; pause.name = L"Zo\u00eb";
	WriteCoopPausePage(write, pause);
	CoopPausePage seen;
	CHECK(ReadCoopPausePage(write.bytes(), seen) && seen.serial == 4 && seen.paused && seen.mine && seen.name == pause.name,
		"who paused");
	Broken(write.bytes(), [](const std::vector<std::uint8_t>& bytes) { CoopPausePage out; return ReadCoopPausePage(bytes, out); },
		"a broken pause page");
	pause.serial = 0;
	write.clear();
	WriteCoopPausePage(write, pause);
	CHECK(!ReadCoopPausePage(write.bytes(), seen), "a pause has a number");
	pause.serial = 5; pause.name.assign(200, L'x');
	write.clear();
	WriteCoopPausePage(write, pause);
	CHECK(ReadCoopPausePage(write.bytes(), seen) && seen.name.size() == MaximumCoopPauseName, "a long name is cut");

	CoopSquadResultPage result;
	result.serial = 9; result.action = CoopGroupAction::Move;
	result.refused = {{Ivan, CoopSquadReason::Last}, {Fox, CoopSquadReason::TooFewPoints}};
	write.clear();
	WriteCoopSquadResultPage(write, result);
	CoopSquadResultPage told;
	CHECK(ReadCoopSquadResultPage(write.bytes(), told) && told.serial == 9 && told.action == CoopGroupAction::Move &&
		told.refused.size() == 2 && told.refused[1].merc == Fox && told.refused[1].reason == CoopSquadReason::TooFewPoints,
		"who could not, and why");
	Broken(write.bytes(), [](const std::vector<std::uint8_t>& bytes) { CoopSquadResultPage out; return ReadCoopSquadResultPage(bytes, out); },
		"a broken result page");
	std::vector<std::uint8_t> wrong = write.bytes();
	wrong.back() = static_cast<std::uint8_t>(CoopSquadReason::Last) + 1;
	CHECK(!ReadCoopSquadResultPage(wrong, told), "a reason nobody knows");
	wrong = write.bytes();
	wrong[5] = 0xFF; wrong[6] = 0xFF;
	CHECK(!ReadCoopSquadResultPage(wrong, told), "more mercs than the page holds");
}

// A map of ten by ten with a wall between the columns 4 and 5.
constexpr std::int32_t Columns = 10, Rows = 10;
bool Step(std::int32_t from, std::int32_t to, int) { return (from % Columns <= 4) == (to % Columns <= 4); }

void Spread()
{
	std::set<std::int32_t> full;
	const auto room = [&](std::int32_t tile) { return full.count(tile) == 0; };
	const auto five = CoopSpreadTiles(44, Columns, Rows, 5, Step, room);
	CHECK(five.size() == 5 && five.front() == 44, "the tile that was clicked is the first");
	bool side = true, own = std::set<std::int32_t>(five.begin(), five.end()).size() == five.size();
	for (const std::int32_t tile : five) side = side && tile % Columns <= 4;
	CHECK(side && own, "a tile for each, and none behind the wall");
	full = {44, 34};
	const auto around = CoopSpreadTiles(44, Columns, Rows, 3, Step, room);
	CHECK(around.size() == 3 && around.front() != 44, "somebody stands there: the next ones");
	CHECK(CoopSpreadTiles(0, Columns, Rows, 200, Step, [](std::int32_t) { return true; }).size() == 50, "no more than there are");
	CHECK(CoopSpreadTiles(-1, Columns, Rows, 3, Step, room).empty() && CoopSpreadTiles(100, Columns, Rows, 3, Step, room).empty() &&
		CoopSpreadTiles(5, 0, 0, 3, Step, room).empty(), "off the map is nowhere");
	CHECK(CoopSpreadTiles(0, 100, 100, 5000, [](std::int32_t, std::int32_t, int) { return true; },
		[](std::int32_t) { return false; }).empty(), "a map without room ends the search");

	const auto given = CoopSpreadMercs({90, 45, 22}, {44, 45, 46, 47}, Columns);
	CHECK(given.size() == 3 && given[0] == 44 && given[1] == 45 && given[2] == 46, "the first gets the tile, who stands well stays");
	const auto few = CoopSpreadMercs({90, 80, 70}, {44, 45}, Columns);
	CHECK(few[0] == 44 && (few[1] == 45) != (few[2] == 45) && (few[1] == -1 || few[2] == -1), "one is left without");
	CHECK(CoopSpreadMercs({}, {44}, Columns).empty() && CoopSpreadMercs({1}, {}, Columns)[0] == -1, "nobody and nowhere");

	const auto kept = CoopFormationTiles({11, 13}, 55, Columns, Rows);
	CHECK(kept.size() == 2 && kept[0] == 54 && kept[1] == 56, "they keep their places to each other");
	const auto off = CoopFormationTiles({11, 19}, 50, Columns, Rows);
	CHECK(off[0] == -1 && off[1] == 54, "a place off the map is none");

	// Whoever waits for the others to make room is asked again, but not after their player was away.
	CHECK(CoopSquadWaitStep(10, 11, 6) == CoopSquadWait::Wait && CoopSquadWaitStep(11, 11, 6) == CoopSquadWait::Try &&
		CoopSquadWaitStep(17, 11, 6) == CoopSquadWait::Try && CoopSquadWaitStep(18, 11, 6) == CoopSquadWait::Forget,
		"an old order sends nobody off");
}

void Pause()
{
	using namespace std::chrono_literals;
	const CoopPlayerPause::Clock::time_point start{std::chrono::hours(1)};
	PeerIdentity ann{}, bob{};
	ann[0] = 1; bob[0] = 2;
	CoopPlayerPause pause;
	CHECK(!pause.on() && pause.gameNow(start) == start && !pause.end(start), "the game runs");
	CHECK(pause.begin(ann, L"Ivan", start) && pause.on() && pause.serial() == 1 && pause.by() == ann && pause.name() == L"Ivan", "a pause");
	CHECK(!pause.begin(bob, L"Fox", start + 1s) && pause.by() == ann && pause.serial() == 1, "the first pause stands");
	CHECK(pause.gameNow(start + 100s) == start, "no deadline runs in it");
	CHECK(pause.end(start + 100s) && !pause.on() && pause.gameNow(start + 101s) == start + 1s, "and it goes on where it stood");
	CHECK(pause.begin(bob, L"", start + 200s) && pause.serial() == 2, "the next one has the next number");
	// A player who came back waits for the running game.
	CHECK(!pause.heldUp(start + 210s) && !pause.heldUp(start + 212s) && pause.heldUp(start + 213s), "after three seconds it is too long");
	pause.nobodyHeldUp();
	CHECK(!pause.heldUp(start + 220s), "counted from the start again");
	CHECK(pause.end(start + 300s) && pause.gameNow(start + 300s) == start + 100s, "both pauses are left out");
	CHECK(!pause.heldUp(start + 301s), "nobody waits for a game that runs");
}

void Group()
{
	CoopClientSquadGroup group;
	group.pick({Ivan}, false);
	CHECK(!group.active() && group.mercs().empty(), "one merc is no group");
	group.toggle(Fox, Ivan);
	CHECK(group.active() && group.has(Ivan) && group.has(Fox), "the selected merc comes along");
	group.pick({Grunty, Fox}, true);
	CHECK(group.mercs().size() == 3, "Alt keeps the others");
	CHECK(group.ordered(Fox).front() == Fox && group.ordered(Fox).size() == 3, "the selected merc first");
	group.toggle(Grunty, Ivan);
	CHECK(group.mercs().size() == 2 && !group.has(Grunty), "and out again");
	group.refresh(Ivan, [](const TacticalEntityId& merc) { return merc != Fox; });
	CHECK(!group.active() && group.mercs().empty(), "who is gone leaves it");
	group.pick({Ivan, Fox}, false);
	group.refresh(Grunty, [](const TacticalEntityId&) { return true; });
	CHECK(!group.active(), "somebody else is selected: no group");
}

void Mouse()
{
	using Release = CoopClientSquadMouse::Release;
	CoopClientSquadMouse mouse;
	CHECK(mouse.release() == Release::Click && !mouse.rightPress(5), "without a press every click is an ordinary one");
	mouse.press(100, 100, true);
	mouse.move(108, 95);
	CHECK(!mouse.band() && mouse.release() == Release::Click, "a hand that trembles draws nothing");
	mouse.press(100, 100, true);
	mouse.move(60, 160);
	CHECK(mouse.band() && mouse.inside(80, 130) && mouse.inside(60, 160) && !mouse.inside(101, 130) && !mouse.inside(80, 99),
		"the band goes any way");
	CHECK(mouse.release() == Release::Band && !mouse.held(), "the release picks");
	mouse.press(100, 100, false);
	mouse.move(200, 200);
	CHECK(!mouse.band() && mouse.release() == Release::Click, "none from a merc's body");

	mouse.press(100, 100, true);
	CHECK(mouse.rightPress(1000) && mouse.wholeSquad() && !mouse.run(), "the right button meanwhile: the whole squad");
	mouse.move(300, 300);
	CHECK(mouse.release() == Release::WholeSquad && mouse.rightRelease() && !mouse.rightRelease(), "and both releases belong to it");
	mouse.press(100, 100, true);
	(void)mouse.rightPress(1000); (void)mouse.rightRelease();
	CHECK(mouse.rightPress(1200) && mouse.run() && mouse.release() == Release::WholeSquad && mouse.run(), "twice quickly: they run");
	mouse.press(100, 100, true);
	(void)mouse.rightPress(1000);
	CHECK(mouse.rightPress(2000) && !mouse.wholeSquad() && mouse.release() == Release::Nothing, "later once more: nobody goes");
	mouse.press(100, 100, true);
	CHECK(!mouse.run() && !mouse.wholeSquad(), "the next press begins anew");
	(void)mouse.rightPress(10);
	mouse.lost();
	CHECK(!mouse.held() && mouse.rightRelease() && !mouse.rightPress(20), "a lost release leaves the right one to come");
}
}

int main()
{
	GroupOrder();
	OtherOrders();
	MilitiaMenu();
	PagesOfTheChapter();
	Spread();
	Pause();
	Group();
	Mouse();
	if (!failures) std::puts("squad orders: all checks passed");
	return failures ? 1 : 0;
}
