#include <Multiplayer/CoopSectorExit.h>
#include <Ja2/FullEngineCoopClientMapBattle.h>
#include <Ja2/FullEngineCoopClientMapView.h>
#include <Ja2/FullEngineCoopClientSectorExit.h>

#include <array>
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

CoopSectorExitOrder GridOrder()
{
	CoopSectorExitOrder order;
	order.world = 900;
	order.merc = {7, 3};
	order.way = CoopSectorExitWay::Grid;
	order.tile = 12345;
	return order;
}

void Orders()
{
	CoopSectorExitOrder order = GridOrder(), read;
	CoopBookWriter ask;
	WriteCoopSectorExitOrder(order, false, ask);
	CHECK(ReadCoopSectorExitOrder(ask.bytes(), false, read) && read == order, "the question comes back as it was asked");
	order.whole = order.load = true;
	CoopBookWriter leave;
	WriteCoopSectorExitOrder(order, true, leave);
	CHECK(ReadCoopSectorExitOrder(leave.bytes(), true, read) && read == order, "so does the menu's OK with its choices");
	order.way = CoopSectorExitWay::West; order.tile = -1; order.whole = false;
	CoopBookWriter edge;
	WriteCoopSectorExitOrder(order, true, edge);
	CHECK(ReadCoopSectorExitOrder(edge.bytes(), true, read) && read == order, "and one across an edge");

	const CoopSectorExitOrder kept = read;
	CHECK(!ReadCoopSectorExitOrder(ask.bytes(), true, read) && !ReadCoopSectorExitOrder(leave.bytes(), false, read),
		"a question is no OK, and an OK is no question");
	for (std::size_t size = 0; size < leave.size(); ++size)
	{
		const std::vector<std::uint8_t> cut(leave.bytes().begin(), leave.bytes().begin() + static_cast<std::ptrdiff_t>(size));
		CHECK(!ReadCoopSectorExitOrder(cut, true, read), "a cut order is refused");
	}
	std::vector<std::uint8_t> longer = leave.bytes();
	longer.push_back(0);
	CHECK(!ReadCoopSectorExitOrder(longer, true, read), "so is one with more behind it");
	const auto broken = [&](auto change) {
		CoopSectorExitOrder wrong = GridOrder();
		change(wrong);
		CoopBookWriter out;
		WriteCoopSectorExitOrder(wrong, true, out);
		return !ReadCoopSectorExitOrder(out.bytes(), true, read);
	};
	CHECK(broken([](CoopSectorExitOrder& o) { o.world = 0; }), "an order names its world");
	CHECK(broken([](CoopSectorExitOrder& o) { o.merc = {}; }), "and a merc");
	CHECK(broken([](CoopSectorExitOrder& o) { o.tile = -1; }) && broken([](CoopSectorExitOrder& o) { o.tile = -7; }),
		"an exit grid has a tile");
	CHECK(broken([](CoopSectorExitOrder& o) { o.way = CoopSectorExitWay::North; }) &&
		broken([](CoopSectorExitOrder& o) { o.way = CoopSectorExitWay::North; o.tile = -2; }), "an edge has none");
	CHECK(broken([](CoopSectorExitOrder& o) { o.way = static_cast<CoopSectorExitWay>(5); }), "there is no sixth way");
	std::vector<std::uint8_t> odd = leave.bytes();
	odd.back() = 2;
	CHECK(!ReadCoopSectorExitOrder(odd, true, read), "a choice is yes or no");
	CHECK(read == kept, "and nothing of a refused order is taken over");
}

void Answers()
{
	for (std::uint32_t value = 0; value < (1u << 14); ++value)
	{
		CoopSectorExitFacts facts, back;
		const bool valid = UnpackCoopSectorExitFacts(value, facts);
		CHECK(valid == ((value >> 12) <= 2), "three numbers of escorts exist");
		if (valid && (PackCoopSectorExitFacts(facts) != value || !UnpackCoopSectorExitFacts(PackCoopSectorExitFacts(facts), back) ||
			!(back == facts))) CHECK(false, "the facts come back as they were");
	}
	CoopSectorExitFacts facts;
	CHECK(!UnpackCoopSectorExitFacts(1u << 14, facts) && !UnpackCoopSectorExitFacts(0xffffffffu, facts), "more bits mean nothing");
	CoopSectorExitRefusal why = CoopSectorExitRefusal::None;
	bool female = false;
	for (std::uint32_t reason = 1; reason < static_cast<std::uint32_t>(CoopSectorExitRefusal::Count); ++reason)
		for (const bool she : {false, true})
			CHECK(UnpackCoopSectorExitRefusal(PackCoopSectorExitRefusal(static_cast<CoopSectorExitRefusal>(reason), she), why, female) &&
				static_cast<std::uint32_t>(why) == reason && female == she, "a reason comes back with he or she");
	CHECK(!UnpackCoopSectorExitRefusal(0, why, female) && !UnpackCoopSectorExitRefusal(CoopSectorExitRefusalFemale, why, female) &&
		!UnpackCoopSectorExitRefusal(static_cast<std::uint32_t>(CoopSectorExitRefusal::Count), why, female) &&
		!UnpackCoopSectorExitRefusal(0x200u | 1u, why, female), "anything else is no reason");
}

// InternalInitSectorExitMenu, SingleMoveAction, AllMoveAction and the check box.
void Menu()
{
	using Help = CoopSectorExitMenu::Help;
	CoopSectorExitMenu menu;
	CoopSectorExitFacts facts;
	facts.squad = facts.instant = facts.company = true;
	menu.open(facts);
	CHECK(menu.whole() && !menu.single() && menu.singleEnabled() && menu.wholeEnabled() && menu.load() && !menu.loadEnabled(),
		"a squad that stands together leaves whole, and nobody is left to stay with");
	CHECK(menu.wholeHelp() == Help::MovesSquad && menu.singleHelp() == Help::WillSeparate && menu.loadHelp() == Help::MustLoadAdjacent,
		"each line says what it does");
	menu.toggleLoad();
	CHECK(menu.load(), "a locked check box stays as it is");
	menu.chooseSingle();
	CHECK(menu.single() && !menu.whole() && menu.load() && menu.loadEnabled() && menu.loadHelp() == Help::LoadAdjacent,
		"alone the merc may stay with the others' sector or go on");
	menu.toggleLoad();
	CHECK(!menu.load(), "without loading the next sector");
	menu.chooseWhole();
	CHECK(menu.whole() && menu.load() && !menu.loadEnabled(), "back to everybody the load is a must again");

	facts.squad = false;
	menu.open(facts);
	CHECK(menu.single() && !menu.whole() && !menu.wholeEnabled() && menu.wholeHelp() == Help::MustBeTogether,
		"a squad that is spread out cannot leave whole");
	CHECK(!menu.load() && menu.loadEnabled(), "and the merc alone does not load by default");
	menu.chooseWhole();
	CHECK(menu.single() && !menu.whole(), "a grey line cannot be chosen");
	facts.robot = true;
	menu.open(facts);
	CHECK(menu.wholeHelp() == Help::UncontrolledRobot, "a robot nobody controls is named");
	CHECK(CoopSectorExitMenu::offers(facts, false) && !CoopSectorExitMenu::offers(facts, true), "the server asks the same menu");

	facts = {};
	facts.squad = facts.company = facts.others = true;
	menu.open(facts);
	CHECK(menu.whole() && menu.load() && menu.loadEnabled() && menu.loadHelp() == Help::GoToMap,
		"with another squad here the player may stay with them");
	menu.toggleLoad();
	CHECK(!menu.load(), "by the check box");
	menu.toggleLoad(); menu.chooseSingle();
	CHECK(!menu.load() && menu.loadEnabled(), "whoever goes alone leaves the sector loaded for the others");
	facts.enemies = facts.instant = true;
	menu.open(facts);
	CHECK(!menu.load() && !menu.loadEnabled() && menu.loadHelp() == Help::CannotLeaveHostile,
		"a sector with enemies in it stays loaded while others are here");
	facts.others = false; facts.combat = true;
	menu.open(facts);
	CHECK(menu.whole() && menu.load() && !menu.loadEnabled(), "the last ones out of a battle go on");
	menu.chooseSingle();
	CHECK(!menu.load() && !menu.loadEnabled(), "one alone leaves the others in it");
	facts.militia = true;
	menu.open(facts);
	CHECK(!menu.load() && !menu.loadEnabled(), "militia who fight keep the sector too");

	facts = {};
	facts.squad = facts.alone = true;
	menu.open(facts);
	CHECK(menu.whole() && !menu.singleEnabled() && menu.singleHelp() == Help::None, "a merc alone in the squad is the squad");
	facts.escorts = 1;
	menu.open(facts);
	CHECK(menu.singleHelp() == Help::CannotIsolate, "who escorts somebody does not leave them");
	facts.escorts = 2;
	menu.open(facts);
	CHECK(menu.singleHelp() == Help::CannotIsolateMany, "nor several");
	facts = {};
	facts.squad = facts.company = facts.escorted = true;
	menu.open(facts);
	CHECK(!menu.singleEnabled() && menu.singleHelp() == Help::MustBeEscorted, "somebody escorted goes with the squad");
	facts = {};
	facts.vehicle = facts.company = true;
	menu.open(facts);
	CHECK(menu.whole() && menu.wholeEnabled() && !menu.singleEnabled(), "a vehicle takes everybody in it");
}

// From the click to the moment the merc is gone.
void OneWayOut()
{
	using Exit = FullEngineCoopClientSectorExit;
	Exit exit;
	CoopSectorExitFacts facts;
	facts.squad = facts.company = true;
	CoopBookAnswer yes;
	yes.kind = CoopSectorExitAskOrder; yes.outcome = CoopBookOutcome::Applied;
	yes.detail = PackCoopSectorExitFacts(facts); yes.text = L"Dimitri";
	CHECK(exit.take(yes) && exit.stage() == Exit::Stage::None, "an answer nobody waits for opens nothing");
	exit.asked(GridOrder(), {2, 10, 1});
	CHECK(exit.waiting() && exit.place().edge == 2 && exit.place().x == 10 && exit.place().y == 1, "the wait cursor stands");
	CHECK(exit.take(yes) && exit.stage() == Exit::Stage::Answered && !exit.waiting() && exit.escorted() == L"Dimitri" &&
		exit.menu().whole(), "the answer brings the menu's lines");
	exit.open();
	exit.menu().chooseSingle();
	exit.menu().toggleLoad();
	const CoopSectorExitOrder choice = exit.choice();
	CHECK(exit.stage() == Exit::Stage::Menu && !choice.whole && !choice.load && choice.tile == 12345 && choice.merc == GridOrder().merc,
		"OK sends what is chosen");
	exit.walk();
	CHECK(exit.stage() == Exit::Stage::Walking && !exit.waiting(), "the merc walks to the exit first");
	exit.left();
	CHECK(exit.waiting() && !exit.goesToMap(true, false, 5), "the order is on its way");
	CoopBookAnswer gone;
	gone.kind = CoopSectorExitLeaveOrder; gone.outcome = CoopBookOutcome::Applied; gone.detail = 1;
	CHECK(exit.take(gone) && !exit.waiting() && !exit.goesToMap(false, true, 10) && !exit.goesToMap(true, true, 20),
		"with others of the player's here the view stays on them");
	const auto leaveWith = [&](std::uint32_t detail) {
		exit.asked(GridOrder(), {}); (void)exit.take(yes); exit.open(); exit.left();
		gone.detail = detail; (void)exit.take(gone); };
	leaveWith(1);
	CHECK(!exit.goesToMap(false, true, 10) && exit.goesToMap(true, false, 20) && !exit.goesToMap(true, false, 30),
		"without anybody left here the map opens, once");
	leaveWith(1);
	CHECK(exit.goesToMap(true, true, 20), "or when the player chose the map");
	leaveWith(1);
	CHECK(!exit.goesToMap(false, true, 10) && !exit.goesToMap(false, true, 11 + Exit::GoneMs) && !exit.goesToMap(true, false, 12 + Exit::GoneMs),
		"nobody who could not leave takes the player's view away");
	leaveWith(0);
	CHECK(!exit.goesToMap(true, false, 20), "when everybody leaves the campaign shows what comes next");

	CoopBookAnswer no;
	no.kind = CoopSectorExitAskOrder; no.outcome = CoopBookOutcome::Refused; no.text = L"Dimitri";
	no.detail = PackCoopSectorExitRefusal(CoopSectorExitRefusal::Isolates, true);
	exit.asked(GridOrder(), {});
	CHECK(exit.take(no) && exit.stage() == Exit::Stage::None, "a refusal ends the wait");
	const Exit::Refused told = exit.refused();
	CHECK(told.why == CoopSectorExitRefusal::Isolates && told.female && told.escorted == L"Dimitri" &&
		exit.refused().why == CoopSectorExitRefusal::None, "and is told once");
	no.detail = 0;
	exit.asked(GridOrder(), {});
	CHECK(!exit.take(no) && exit.stage() == Exit::Stage::None, "a refusal without a reason is told in the usual words");
	no.outcome = CoopBookOutcome::Stale;
	exit.asked(GridOrder(), {});
	CHECK(!exit.take(no) && !exit.waiting(), "so is a question that came too late");
	no.kind = static_cast<std::uint16_t>(CoopSectorExitLeaveOrder + 1);
	CHECK(!exit.take(no), "another order's answer is not this one's");

	CHECK(!exit.help(1, 1000) && !exit.help(1, 1000 + Exit::HelpMs - 1) && exit.help(1, 1000 + Exit::HelpMs),
		"the help text waits as stock's does");
	CHECK(!exit.help(2, 1000 + Exit::HelpMs) && !exit.help(-1, 9000), "and starts again on another line");

	CHECK(CoopClientExitWords(L"%s can't leave %s behind.", L"Ivan", L"Dimitri") == L"Ivan can't leave Dimitri behind." &&
		CoopClientExitWords(L"%s goes.", L"100%s", L"X") == L"100%s goes." && CoopClientExitWords(nullptr, L"A", L"B").empty() &&
		CoopClientExitWords(L"Nobody.", L"A", L"B") == L"Nobody.", "stock's sentences take the names in their order");
}

CoopCampaignStatus Loaded(std::uint32_t secured)
{
	CoopCampaignStatus status;
	status.sessionEpoch = 7; status.revision = 1;
	status.phase = CoopCampaignPhase::Tactical;
	status.securedSector = secured;
	return status;
}

void MapOverTheSector()
{
	using View = FullEngineCoopClientMapView;
	View view;
	const CoopCampaignStatus battle = Loaded(0), won = Loaded(4);
	CHECK(view.laptop(), "stock's laptop opens from the campaign's own map");
	CoopCampaignStatus map = Loaded(0);
	map.phase = CoopCampaignPhase::Strategic;
	CHECK(!view.show(map, 5, {9, 1, 0}) && !view.show(battle, 0, {9, 1, 0}) && !view.show(battle, 5, {0, 1, 0}),
		"the view needs a loaded sector on the map");
	CoopCampaignStatus asked = battle;
	asked.surrenderOffer = 3; asked.gamePaused = true;
	CHECK(!view.show(asked, 5, {9, 1, 0}), "a question in the sector is answered there");

	CHECK(view.show(battle, 5, {9, 1, 0}) && view.open() && view.battle() && view.here(9, 1, 0) && !view.here(9, 2, 0) && !view.here(9, 1, 1) && !view.panel(),
		"m shows the map during a battle");
	CHECK(!view.laptop(), "whose team waits for this player: no laptop");
	const auto team = std::make_unique<CoopCampaignTeam>();
	team->sessionEpoch = 7; team->available = true; team->memberCount = 4;
	for (std::size_t index = 0; index < 4; ++index)
	{
		team->members[index].life = 80;
		team->members[index].x = 9; team->members[index].y = 1;
	}
	team->members[1].x = 4;                // elsewhere
	team->members[2].life = 0;             // dead
	team->members[3].betweenSectors = true; // on the road
	const auto militia = std::make_unique<CoopCampaignMap>();
	militia->sessionEpoch = 7; militia->available = true;
	militia->militia[CoopCampaignMapSector(9, 1)] = {3, 2, 1};
	CoopCampaignStatus seen = battle;
	view.asMap(seen, team.get(), militia.get());
	CHECK(ValidCoopCampaignStatus(seen) && seen.phase == CoopCampaignPhase::Strategic && !seen.arrival.decision &&
		!FullEngineCoopClientMapBattle::Shown(&seen), "the map's rules see a campaign on the map");
	view.openPanel();
	seen = battle;
	view.asMap(seen, team.get(), militia.get());
	CHECK(view.panel() && ValidCoopCampaignStatus(seen) && FullEngineCoopClientMapBattle::Shown(&seen) && seen.arrival.x == 9 &&
		seen.arrival.y == 1 && seen.arrival.involvedMercs == 1 && seen.arrival.uninvolvedMercs == 2 && seen.arrival.militia == 6 &&
		!seen.arrival.enemiesKnown, "stock's small panel stands with what the player may know");
	view.involve(*team);
	CHECK(team->members[0].involved && !team->members[1].involved && !team->members[3].involved &&
		FullEngineCoopClientMapBattle::ListsOf(&seen, team.get()).known, "and names who fights");
	seen = battle;
	view.asMap(seen, nullptr, nullptr);
	CHECK(ValidCoopCampaignStatus(seen) && FullEngineCoopClientMapBattle::Shown(&seen), "it stands before the team's record is here too");
	view.closePanel();
	CHECK(!view.panel() && view.open(), "and closes without the map");

	view.openPanel();
	view.synchronize(&won, 5);
	CHECK(view.open() && !view.battle() && !view.panel(), "a battle that is won takes the panel away, not the map");
	CHECK(view.laptop(), "and the laptop opens over the won sector");
	view.synchronize(&won, 0);
	CHECK(view.open(), "a picture that is still coming takes nothing away");
	CoopCampaignStatus leaving = won;
	leaving.phase = CoopCampaignPhase::Transition; leaving.securedSector = 0;
	view.synchronize(&leaving, 5);
	CHECK(view.open(), "the map stays while the sector is left");
	seen = leaving;
	view.asMap(seen, nullptr, nullptr);
	CHECK(seen.phase == CoopCampaignPhase::Strategic && ValidCoopCampaignStatus(seen), "and is still a map");
	view.synchronize(&map, 0);
	CHECK(!view.open(), "and is the campaign's own from then on");
	CHECK(view.show(won, 5, {9, 1, 0}) && !view.battle(), "a won sector is no battle");
	view.openPanel();
	CHECK(!view.panel(), "so it has no panel");
	view.synchronize(&won, 6);
	CHECK(!view.open(), "another world ends the view");
	(void)view.show(won, 5, {9, 1, 0});
	view.synchronize(nullptr, 5);
	CHECK(!view.open(), "so does a lost campaign");
	seen = battle;
	view.asMap(seen, nullptr, nullptr);
	CHECK(seen.phase == CoopCampaignPhase::Tactical, "a closed view changes nothing");
}

// Who asks "Go back to the map?" before a route goes out.
void LastOnesOut()
{
	using View = FullEngineCoopClientMapView;
	const StrategicGroupId first{1, 1}, second{2, 1}, away{3, 1};
	const auto team = std::make_unique<CoopCampaignTeam>();
	const auto groups = std::make_unique<CoopCampaignGroups>();
	team->sessionEpoch = groups->sessionEpoch = 7;
	team->available = groups->available = true;
	team->memberCount = 4; groups->memberCount = 4; groups->groupCount = 3;
	for (std::uint8_t index = 0; index < 4; ++index)
	{
		team->members[index].actor = groups->members[index].actor = {index, 1};
		team->members[index].life = 80;
		team->members[index].x = 9; team->members[index].y = 1;
	}
	team->members[3].x = 4;
	groups->groups[0].id = first; groups->groups[0].firstMember = 0; groups->groups[0].memberCount = 2;
	groups->groups[1].id = second; groups->groups[1].firstMember = 2; groups->groups[1].memberCount = 1;
	groups->groups[2].id = away; groups->groups[2].firstMember = 3; groups->groups[2].memberCount = 1;
	const std::array<StrategicGroupId, 2> both{first, second};
	const auto empties = [&](const View& view, const StrategicGroupId* squads, std::size_t count) {
		return view.emptiedBy(*groups, *team, squads, count);
	};
	View view;
	CHECK(!empties(view, both.data(), 2), "with no sector loaded nobody is asked");
	CHECK(view.show(Loaded(4), 5, {9, 1, 0}) && !empties(view, both.data(), 1) && empties(view, both.data(), 2),
		"the last squads of a won sector take everybody back to the map");
	CHECK(!empties(view, &away, 1) && !empties(view, nullptr, 0), "a squad elsewhere empties nothing");
	team->members[2].life = 0;
	CHECK(empties(view, both.data(), 1), "the dead hold no sector");
	team->members[2].life = 80; team->members[2].epc = true;
	CHECK(empties(view, both.data(), 1), "nor does somebody the team escorts");
	team->members[2].epc = false; team->members[2].z = 1;
	CHECK(empties(view, both.data(), 1), "nor somebody under it");
	(void)view.show(Loaded(0), 5, {9, 1, 0});
	CHECK(!empties(view, both.data(), 2), "out of a battle the server refuses, in its own words");
}

void Wishes()
{
	using View = FullEngineCoopClientMapView;
	View view;
	View::Wish wish;
	wish.kind = View::Wish::Kind::Time;
	view.go(0);
	CHECK(!view.going() && !view.take(true, 0), "a yes without a wish sends nothing afterwards");
	view.want(wish);
	CHECK(view.wish() && !view.going() && !view.take(true, 1), "a wish waits for the yes");
	view.stay();
	CHECK(!view.wish(), "the no forgets it");
	view.want(wish); view.go(10);
	CHECK(view.going() && !view.take(false, 20) && view.going(), "it waits for the map");
	const auto taken = view.take(true, 30);
	CHECK(taken && taken->kind == View::Wish::Kind::Time && !view.take(true, 31), "and goes out once");
	View::Wish route;
	route.kind = View::Wish::Kind::Route;
	route.route.answer = FullEngineCoopClientMapPlot::Answer::Send;
	route.route.from = {9, 1}; route.route.stops[0] = {9, 2}; route.route.stopCount = 1;
	route.squads[0] = {1, 1}; route.squadCount = 1;
	view.want(route); view.go(10);
	const auto sent = view.take(true, 20);
	CHECK(sent && sent->kind == View::Wish::Kind::Route && sent->squadCount == 1 && sent->squads[0] == route.squads[0] &&
		sent->route.stopCount == 1 && sent->route.stops[0] == route.route.stops[0], "a route goes with its squads");
	view.want(wish); view.go(10);
	CHECK(!view.take(false, 11 + View::WishMs) && !view.going() && !view.take(true, 12 + View::WishMs), "but not for ever");
}
}

int main()
{
	Orders();
	Answers();
	Menu();
	OneWayOut();
	MapOverTheSector();
	LastOnesOut();
	Wishes();
	if (!failures) std::printf("coop sector exit: all checks passed\n");
	return failures ? 1 : 0;
}
