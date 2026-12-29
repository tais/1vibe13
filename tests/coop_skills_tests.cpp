#include "CoopSkills.h"

#include "Ja2/CoopClientSkillMenu.h"

#include <cstdio>
#include <string>
#include <utility>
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

using Bytes = std::vector<std::uint8_t>;
constexpr TacticalEntityId Ivan{3, 11}, Robot{9, 40};

template <class Value>
Bytes Written(void (*write)(CoopBookWriter&, const Value&), const Value& value)
{
	CoopBookWriter to;
	write(to, value);
	return to.bytes();
}

// Every shorter message and one with a byte more is none, and leaves the output alone.
template <class Value>
void Broken(const Bytes& bytes, bool (*read)(const Bytes&, Value&), const char* what)
{
	Value out{};
	bool refused = true;
	for (std::size_t size = 0; size < bytes.size(); ++size)
		refused = refused && !read(Bytes(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size)), out);
	Bytes longer = bytes;
	longer.push_back(0);
	CHECK(refused && !read(longer, out), what);
}

CoopSkillMenu FullMenu()
{
	CoopSkillMenu menu;
	menu.number = 7;
	menu.look = {Ivan, 12345, 1};
	menu.lists = 0x1F;
	menu.skills = CoopSkillBit(CoopSkill::Artillery) | CoopSkillBit(CoopSkill::Reinforcements) | CoopSkillBit(CoopSkill::Jam) |
		CoopSkillBit(CoopSkill::Recruit) | CoopSkillBit(CoopSkill::Focus) | CoopSkillBit(CoopSkill::Drag);
	menu.artillery = {{9, 2, true, false}, {10, 1, false, false}};
	menu.reinforcements = {{9, 2, true, 12}, {8, 1, false, 0}};
	menu.drags = {{CoopDragKind::Person, 5, 0, L"Fox", 0}, {CoopDragKind::Corpse, 3, 0, L"Guard", 0},
		{CoopDragKind::Structure, 12346, 2, L"", 4}};
	menu.approaches = {{1, 0, 20}, {3, 500, 45}};
	return menu;
}

void Orders()
{
	const CoopSkillLook look{Ivan, 777, 1};
	CoopSkillLook lookOut;
	const Bytes lookBytes = Written<CoopSkillLook>(&WriteCoopSkillLook, look);
	CHECK(ReadCoopSkillLook(lookBytes, lookOut) && lookOut.merc == Ivan && lookOut.tile == 777 && lookOut.level == 1, "a look comes back");
	Broken<CoopSkillLook>(lookBytes, &ReadCoopSkillLook, "a cut look is none");
	CHECK(!ReadCoopSkillLook(Written<CoopSkillLook>(&WriteCoopSkillLook, {Ivan, 777, 2}), lookOut), "a third level");
	CHECK(!ReadCoopSkillLook(Written<CoopSkillLook>(&WriteCoopSkillLook, {Ivan, -1, 0}), lookOut), "a look at nowhere");
	CHECK(!ReadCoopSkillLook(Written<CoopSkillLook>(&WriteCoopSkillLook, {{}, 5, 0}), lookOut), "a look by nobody");

	const auto good = [](const CoopSkillUse& use) {
		CoopSkillUse out;
		return ReadCoopSkillUse(Written<CoopSkillUse>(&WriteCoopSkillUse, use), out) && out.look.merc == use.look.merc &&
			out.look.tile == use.look.tile && out.skill == use.skill && out.x == use.x && out.y == use.y &&
			out.number == use.number && out.drag == use.drag && out.what == use.what;
	};
	CoopSkillUse use;
	use.look = look;
	use.skill = CoopSkill::Focus;
	CHECK(good(use), "a plain skill comes back");
	Broken<CoopSkillUse>(Written<CoopSkillUse>(&WriteCoopSkillUse, use), &ReadCoopSkillUse, "a cut skill is none");
	use.number = 1;
	CHECK(!good(use), "a number where none belongs");
	use.number = 0; use.x = 3; use.y = 3;
	CHECK(!good(use), "a sector where none belongs");
	use.skill = CoopSkill::Artillery;
	CHECK(good(use), "artillery of the mercs there");
	use.number = 1;
	CHECK(good(use), "artillery of the militia there");
	use.number = 2;
	CHECK(!good(use), "artillery of nobody");
	use.number = 1; use.x = 17;
	CHECK(!good(use), "a sector off the map");
	use.skill = CoopSkill::Reinforcements; use.x = 3; use.number = 0;
	CHECK(!good(use), "no militia is no reinforcement");
	use.number = 40;
	CHECK(good(use), "forty militia");
	use = {}; use.look = look; use.skill = CoopSkill::Recruit;
	CHECK(!good(use), "winning over needs a way");
	use.number = 4;
	CHECK(good(use), "by intel");
	use.number = 5;
	CHECK(!good(use), "a way there is not");
	use.number = 0; use.skill = CoopSkill::Drag;
	CHECK(!good(use), "dragging nothing");
	use.drag = CoopDragKind::Structure; use.what = 12;
	CHECK(good(use), "dragging a crate");
	use.what = -1;
	CHECK(!good(use), "a crate that is nowhere");
	use.what = 1; use.drag = static_cast<CoopDragKind>(4);
	CHECK(!good(use), "something else to drag");
	use = {}; use.look = look; use.skill = CoopSkill::Count;
	CHECK(!good(use), "a skill there is not");

	CoopDisplayOrder display;
	const CoopDisplayOrder shown{CoopDisplay::Tracker, Ivan};
	const Bytes displayBytes = Written<CoopDisplayOrder>(&WriteCoopDisplayOrder, shown);
	CHECK(ReadCoopDisplayOrder(displayBytes, display) && display.display == CoopDisplay::Tracker && display.merc == Ivan, "a display comes back");
	Broken<CoopDisplayOrder>(displayBytes, &ReadCoopDisplayOrder, "a cut display is none");
	CHECK(ReadCoopDisplayOrder(Written<CoopDisplayOrder>(&WriteCoopDisplayOrder, {}), display), "off needs no merc");
	CHECK(!ReadCoopDisplayOrder(Written<CoopDisplayOrder>(&WriteCoopDisplayOrder, {CoopDisplay::NetA, {}}), display), "the rest does");
	CHECK(!ReadCoopDisplayOrder(Written<CoopDisplayOrder>(&WriteCoopDisplayOrder, {CoopDisplay::Count, Ivan}), display), "a display there is not");
	CHECK(ReadCoopDisplayOrder(Written<CoopDisplayOrder>(&WriteCoopDisplayOrder, {CoopDisplay::Shots, Ivan, MaximumCoopDisplayAim}), display) &&
		display.display == CoopDisplay::Shots && display.aim == MaximumCoopDisplayAim, "a shot is shown with the aim the player chose");
	CHECK(!ReadCoopDisplayOrder(Written<CoopDisplayOrder>(&WriteCoopDisplayOrder, {CoopDisplay::Shots, Ivan, MaximumCoopDisplayAim + 1}), display) &&
		!ReadCoopDisplayOrder(Written<CoopDisplayOrder>(&WriteCoopDisplayOrder, {CoopDisplay::Tracker, Ivan, 1}), display),
		"but never aimed longer than a shot can be, nor anything else aimed");

	CoopPlanOrder plan{Ivan, 500, 0, true, 3, 9}, planOut;
	const Bytes planBytes = Written<CoopPlanOrder>(&WriteCoopPlanOrder, plan);
	CHECK(ReadCoopPlanOrder(planBytes, planOut) && planOut.merc == Ivan && planOut.tile == 500 && planOut.build && planOut.structure == 3 &&
		planOut.index == 9, "a plan comes back");
	Broken<CoopPlanOrder>(planBytes, &ReadCoopPlanOrder, "a cut plan is none");
	plan.build = false;
	CHECK(!ReadCoopPlanOrder(Written<CoopPlanOrder>(&WriteCoopPlanOrder, plan), planOut), "tearing down asks for no picture");
	plan.structure = 0; plan.index = 0;
	CHECK(ReadCoopPlanOrder(Written<CoopPlanOrder>(&WriteCoopPlanOrder, plan), planOut) && !planOut.build, "tearing down");

	TacticalEntityId ahead;
	const Bytes aheadBytes = Written<TacticalEntityId>(&WriteCoopAheadOrder, Ivan);
	CHECK(ReadCoopAheadOrder(aheadBytes, ahead) && ahead == Ivan, "ahead comes back");
	Broken<TacticalEntityId>(aheadBytes, &ReadCoopAheadOrder, "a cut one is none");

	CoopRobotOrder give{Ivan, Robot, 21, 300}, giveOut;
	const Bytes giveBytes = Written<CoopRobotOrder>(&WriteCoopRobotOrder, give);
	CHECK(ReadCoopRobotOrder(giveBytes, giveOut) && giveOut.merc == Ivan && giveOut.robot == Robot && giveOut.pocket == 21 && giveOut.item == 300,
		"something for the robot comes back");
	Broken<CoopRobotOrder>(giveBytes, &ReadCoopRobotOrder, "a cut gift is none");
	give.robot = Ivan;
	CHECK(!ReadCoopRobotOrder(Written<CoopRobotOrder>(&WriteCoopRobotOrder, give), giveOut), "nobody loads themselves");
	give.robot = Robot; give.item = 0;
	CHECK(!ReadCoopRobotOrder(Written<CoopRobotOrder>(&WriteCoopRobotOrder, give), giveOut), "nothing is no gift");
}

void MenuPage()
{
	const CoopSkillMenu menu = FullMenu();
	const Bytes bytes = Written<CoopSkillMenu>(&WriteCoopSkillMenu, menu);
	CoopSkillMenu out;
	CHECK(ReadCoopSkillMenu(bytes, out) && out.number == 7 && out.look.tile == 12345 && out.lists == 0x1F && out.skills == menu.skills, "the menu");
	CHECK(out.artillery.size() == 2 && out.artillery[0].x == 9 && out.artillery[0].militia && !out.artillery[0].mercs, "its artillery");
	CHECK(out.reinforcements.size() == 2 && out.reinforcements[0].may && out.reinforcements[0].militia == 12, "its militia");
	CHECK(out.drags.size() == 3 && out.drags[1].name == L"Guard" && out.drags[2].structure == 4 && out.drags[2].direction == 2, "its drags");
	CHECK(out.approaches.size() == 2 && out.approaches[1].price == 500 && out.approaches[1].chance == 45, "its ways to win somebody over");
	CHECK(out.may(CoopSkill::Drag) && !out.may(CoopSkill::Hide) && !out.may(CoopSkill::Count), "what it allows");
	Broken<CoopSkillMenu>(bytes, &ReadCoopSkillMenu, "a cut menu is none");

	const auto refused = [](const CoopSkillMenu& wrong) {
		CoopSkillMenu read;
		return !ReadCoopSkillMenu(Written<CoopSkillMenu>(&WriteCoopSkillMenu, wrong), read);
	};
	CoopSkillMenu wrong = menu; wrong.number = 0;
	CHECK(refused(wrong), "a menu without a number");
	wrong = menu; wrong.lists = 0x20;
	CHECK(refused(wrong), "a list there is not");
	wrong = menu; wrong.skills = CoopSkillBit(CoopSkill::Count);
	CHECK(refused(wrong), "a skill there is not");
	wrong = menu; wrong.artillery[0].x = 0;
	CHECK(refused(wrong), "guns from off the map");
	wrong = menu; wrong.drags[0].kind = CoopDragKind::None;
	CHECK(refused(wrong), "nothing to drag");
	wrong = menu; wrong.drags[2].direction = 8;
	CHECK(refused(wrong), "a ninth direction");
	wrong = menu; wrong.approaches[0].chance = 101;
	CHECK(refused(wrong), "more than certain");
	wrong = menu; wrong.approaches[0].approach = 0;
	CHECK(refused(wrong), "no way at all");
	// Every single byte changed to something wild must not do harm.
	for (std::size_t i = 0; i < bytes.size(); ++i)
	{
		Bytes wild = bytes;
		wild[i] = 0xFF;
		CoopSkillMenu read;
		if (ReadCoopSkillMenu(wild, read)) CHECK(read.drags.size() <= MaximumCoopSkillDrags && read.artillery.size() <= 4, "a wild menu");
	}
	// The longest one fits on a page.
	wrong = menu;
	wrong.drags.assign(MaximumCoopSkillDrags + 5, {CoopDragKind::Person, 5, 0, std::wstring(100, L'x'), 0});
	const Bytes longest = Written<CoopSkillMenu>(&WriteCoopSkillMenu, wrong);
	CHECK(longest.size() <= MaximumCoopBookPageBytes && ReadCoopSkillMenu(longest, out) && out.drags.size() == MaximumCoopSkillDrags &&
		out.drags[0].name.size() == MaximumCoopSkillName, "the longest menu");
}

void DisplayPage()
{
	CoopDisplayPage page;
	page.shown = {CoopDisplay::Plan, Ivan};
	page.tiles = {{12, 3, false}, {10, 3, false}, {11, 3, false}, {13, 2, false}, {11, 3, true}};
	const Bytes bytes = Written<CoopDisplayPage>(&WriteCoopDisplayPage, page);
	CHECK(bytes.size() == 10u + 3u * 6u, "neighbours of one colour share a row");
	CoopDisplayPage out;
	const std::vector<CoopDisplayTile> sorted{{10, 3, false}, {11, 3, false}, {12, 3, false}, {13, 2, false}, {11, 3, true}};
	CHECK(ReadCoopDisplayPage(bytes, out) && out.shown.display == CoopDisplay::Plan && out.tiles == sorted, "the tiles come back");
	Broken<CoopDisplayPage>(bytes, &ReadCoopDisplayPage, "cut tiles are none");
	page.tiles = {{12, 6, false}};
	CHECK(!ReadCoopDisplayPage(Written<CoopDisplayPage>(&WriteCoopDisplayPage, page), out), "a sixth colour");
	page.tiles = {{12, 0, false}};
	CHECK(!ReadCoopDisplayPage(Written<CoopDisplayPage>(&WriteCoopDisplayPage, page), out), "no colour");
	page.tiles = {{-4, 1, false}};
	CHECK(!ReadCoopDisplayPage(Written<CoopDisplayPage>(&WriteCoopDisplayPage, page), out), "a tile that is nowhere");
	page.tiles.clear();
	for (std::int32_t tile = 0; tile < 300; ++tile) page.tiles.push_back({tile, 1, false});
	CHECK(ReadCoopDisplayPage(Written<CoopDisplayPage>(&WriteCoopDisplayPage, page), out) && out.tiles == page.tiles, "a long row");
	page.tiles.clear();
	for (std::int32_t tile = 0; tile < 12000; tile += 2) page.tiles.push_back({tile, 1, false});
	const Bytes most = Written<CoopDisplayPage>(&WriteCoopDisplayPage, page);
	CHECK(most.size() <= MaximumCoopBookPageBytes && ReadCoopDisplayPage(most, out) && out.tiles.size() == MaximumCoopDisplayRows, "never more than a page");
}

std::wstring Crate(std::uint16_t line) { return L"Crate " + std::to_wstring(unsigned(line)); }

void ClientMenu()
{
	using namespace CoopClientSkills;
	const wchar_t* skills[] = {L"Artillery", L"Jam", L"Scan", L"Listen", L"Reinforce", L"Off", L"Turn all", L"Hide", L"Spy", L"Recruit",
		L"Activate", L"Activate all", L"Disguise", L"Undisguise", L"Test", L"Undress", L"Spotter", L"Focus", L"Drag", L"Fill"};
	const wchar_t* directions[] = {L"N", L"NE", L"E", L"SE", L"S", L"SW", L"W", L"NW"};
	MenuWords words;
	words.lists = {L"Radio", L"Intel", L"Disguise", L"Various", L"Bandage"};
	words.skills = skills;
	words.militia = L"Militia"; words.otherSquads = L"Others"; words.cancel = L"Cancel"; words.someMilitia = L"%d Militia";
	words.allMilitia = L"All Militia"; words.corpse = L"Corpse: %s"; words.directions = directions; words.structure = &Crate;

	Menu menu;
	CHECK(!menu.up() && menu.choose(0) == Chosen::Nothing, "nothing is open");
	CoopSkillMenu page = FullMenu();
	page.lists = 0x0F; // no first aid now
	menu.open(page, words);
	CHECK(menu.up() && menu.boxes().back().lines == std::vector<std::wstring>({L"Radio", L"Intel", L"Disguise", L"Various", L"Bandage", L"Cancel"}) &&
		menu.boxes().back().shaded == 0x10, "the first box");
	CHECK(menu.choose(4) == Chosen::Nothing && menu.up(), "a grey line does nothing");
	CHECK(menu.choose(-1) == Chosen::Nothing && menu.choose(6) == Chosen::Nothing, "beside the lines");

	CHECK(menu.choose(0) == Chosen::Opened && menu.boxes().size() == 2 && menu.boxes()[1].lines.size() == 8 &&
		menu.boxes()[1].lines[4] == L"Reinforce" && menu.skillAt(1, 1) == CoopSkill::Jam && menu.skillAt(0, 1) == CoopSkill::Count &&
		menu.skillAt(1, 7) == CoopSkill::Count, "the radio's skills");
	CHECK(menu.boxes()[1].shaded == ((1u << 2) | (1u << 3) | (1u << 5) | (1u << 6)), "those the merc cannot use are grey");
	CHECK(!menu.showsTarget() && !menu.showsSpotterRange(), "no ring yet");
	CHECK(menu.choose(0) == Chosen::Opened && menu.showsTarget() && !menu.showsSpotterRange() && menu.boxes()[2].lines[0] == L"B9" &&
		menu.boxes()[2].shaded == 2, "the sectors with guns");
	CHECK(menu.choose(0) == Chosen::Opened && menu.boxes()[3].lines[0] == L"Militia" && menu.boxes()[3].shaded == 2, "whose guns");
	CHECK(menu.choose(2) == Chosen::Closed && menu.boxes().size() == 3, "Cancel closes one box");
	CHECK(menu.choose(0) == Chosen::Opened && menu.choose(0) == Chosen::Use && !menu.up(), "and the order is ready");
	CoopSkillUse use = menu.use();
	CHECK(ValidCoopSkillUse(use) && use.skill == CoopSkill::Artillery && use.x == 9 && use.y == 2 && use.number == 1 && use.look.tile == 12345,
		"artillery by the militia of B9");

	menu.open(page, words);
	(void)menu.choose(0);
	CHECK(menu.choose(4) == Chosen::Opened && menu.boxes()[2].shaded == 2 && menu.choose(0) == Chosen::Opened, "militia from B9");
	CHECK(menu.boxes()[3].lines == std::vector<std::wstring>({L"5 Militia", L"10 Militia", L"15 Militia", L"40 Militia", L"All Militia", L"Cancel"}) &&
		menu.boxes()[3].shaded == 0x0C, "no more than there are");
	CHECK(menu.choose(4) == Chosen::Use && ValidCoopSkillUse(menu.use()) && menu.use().number == 12, "all twelve");

	menu.open(page, words);
	(void)menu.choose(0);
	CHECK(menu.choose(1) == Chosen::Use && ValidCoopSkillUse(menu.use()) && menu.use().skill == CoopSkill::Jam, "jamming asks nothing more");
	menu.open(page, words);
	(void)menu.choose(0); (void)menu.choose(0); (void)menu.choose(0);
	(void)menu.choose(2); (void)menu.choose(2);
	CHECK(menu.boxes().size() == 2 && menu.choose(1) == Chosen::Use && ValidCoopSkillUse(menu.use()), "nothing stays of a closed box");

	menu.open(page, words);
	(void)menu.choose(3);
	CHECK(menu.showsSpotterRange() && menu.showsTarget(), "the spotter's range");
	CHECK(menu.choose(2) == Chosen::Opened && menu.boxes()[2].lines == std::vector<std::wstring>({L"Fox", L"Corpse: Guard", L"Crate 4 (E)", L"Cancel"}),
		"what can be dragged");
	CHECK(menu.choose(2) == Chosen::Use && ValidCoopSkillUse(menu.use()) && menu.use().drag == CoopDragKind::Structure && menu.use().what == 12346, "the crate");

	menu.open(page, words);
	(void)menu.choose(1);
	CHECK(!menu.showsTarget() && menu.choose(2) == Chosen::Recruit && !menu.up(), "winning over has a box of its own");
	use = menu.recruit(3);
	CHECK(ValidCoopSkillUse(use) && use.skill == CoopSkill::Recruit && use.number == 3 && use.look.merc == Ivan, "by money");

	page.lists = 0x1F;
	menu.open(page, words);
	CHECK(menu.choose(4) == Chosen::Bandage && !menu.up(), "first aid for all");

	CHECK(RingAt(10, 30, 10) == Ring::First && RingAt(20, 30, 10) == Ring::Second && RingAt(5, 1, 10) == Ring::First &&
		RingAt(5, 0, 10) == Ring::None && RingAt(0, 5, 0) == Ring::None, "the rings");
}

void DropDown()
{
	CoopClientSkills::Drop drop;
	CHECK(!drop.click(0, 0) && !drop.open(), "a list of nothing never opens");
	std::vector<std::wstring> lines;
	for (int i = 0; i < 12; ++i) lines.push_back(std::to_wstring(i));
	drop.set(lines, 10);
	drop.place(100, 50, 80, 12); // lines of 16 from y 74, the arrows from x 180
	CHECK(drop.chosen() == 10 && drop.shown() == 8 && drop.first() == 3, "what was chosen shows");
	CHECK(!drop.click(120, 60) && !drop.open(), "the text does not open it");
	CHECK(!drop.hover(120, 80) && drop.chosen() == 10, "a closed list takes no mouse");
	CHECK(drop.click(185, 60) && drop.open(), "the arrow does");
	CHECK(drop.lineAt(120, 74) == 3 && drop.lineAt(120, 74 + 7 * 16) == 10 && drop.lineAt(120, 74 + 8 * 16) == -1 &&
		drop.lineAt(120, 60) == -1 && drop.lineAt(99, 80) == -1, "the lines stand where they are drawn");
	CHECK(drop.hover(120, 74 + 16) && drop.chosen() == 4 && !drop.hover(120, 74 + 16), "the mouse chooses");
	(void)drop.hover(120, 74);
	CHECK(drop.chosen() == 3 && drop.click(185, 60) && drop.open() && drop.chosen() == 2 && drop.first() == 2, "the arrow goes up");
	for (int i = 0; i < 20; ++i) (void)drop.click(185, 50 + 8 * 16 + 5);
	CHECK(drop.open() && drop.chosen() == 11 && drop.first() == 4, "and down to the end");
	CHECK(drop.click(120, 74 + 2 * 16) && !drop.open() && drop.chosen() == 6, "a click on a line takes it");
	(void)drop.click(185, 60);
	CHECK(drop.click(500, 500) && !drop.open() && drop.chosen() == 6, "a click beside it closes it");
	drop.set({L"a"}, 7);
	CHECK(drop.chosen() == 0 && drop.first() == 0, "never past the end");
}

void Displays()
{
	using namespace CoopClientSkills;
	CoopDisplay shown = CoopDisplay::Off;
	const CoopDisplay order[] = {CoopDisplay::Detector, CoopDisplay::Network, CoopDisplay::Colouring, CoopDisplay::NetA, CoopDisplay::NetB,
		CoopDisplay::NetC, CoopDisplay::NetD, CoopDisplay::Off};
	bool right = true;
	for (const CoopDisplay next : order) right = right && (shown = NextTrapDisplay(shown)) == next;
	CHECK(right && NextTrapDisplay(CoopDisplay::Tracker) == CoopDisplay::Detector, "one key goes round them as in stock");
	// Shift is in the letter; Ctrl and Alt count where stock asks for them.
	CHECK(KeyMeans('a', false, false) == KeyAct::Menu && KeyMeans('$', false, false) == KeyAct::Menu, "A and $ open the menu");
	CHECK(KeyMeans('a', false, true) == KeyAct::None, "Alt+A stays first aid for all");
	CHECK(KeyMeans('a', true, false) == KeyAct::PlanBuild && KeyMeans('b', true, false) == KeyAct::PlanTearDown &&
		KeyMeans('a', true, true) == KeyAct::PlanBox && KeyMeans('b', false, false) == KeyAct::None && KeyMeans('b', true, true) == KeyAct::None,
		"the plan's keys");
	CHECK(KeyMeans('A', false, false) == KeyAct::None && KeyMeans('A', true, false) == KeyAct::None && KeyMeans('B', true, false) == KeyAct::None,
		"with Shift they are other keys of stock's");
	CHECK(KeyMeans('c', true, false) == KeyAct::CoverBox && KeyMeans('c', false, false) == KeyAct::None && KeyMeans('c', false, true) == KeyAct::None,
		"Ctrl+C opens the cover menu, C alone crouches");
	CHECK(KeyMeans('C', false, false) == KeyAct::EnemyView && KeyMeans('V', false, false) == KeyAct::MercView, "Shift+C and Shift+V");
	CHECK(KeyMeans('C', false, true) == KeyAct::EnemyTraps && KeyMeans('V', false, true) == KeyAct::TrapNetwork && KeyMeans('v', false, true) == KeyAct::None,
		"the traps take Alt and Shift");
	CHECK(KeyMeans('\\', false, false) == KeyAct::Ahead && KeyMeans('x', false, false) == KeyAct::None, "and the one for what is ahead");
	CHECK(CoverButtonPressed(5, CoopDisplay::Off) == CoopDisplay::Plan && CoverButtonPressed(5, CoopDisplay::Plan) == CoopDisplay::Off,
		"the plan's button is a switch");
	CHECK(CoverButtonPressed(7, CoopDisplay::MercView) == CoopDisplay::Shots && CoverButtonPressed(7, CoopDisplay::Shots) == CoopDisplay::Off,
		"and so is the one for the chance to hit");
	CHECK(CoverButtonPressed(1, CoopDisplay::EnemyView) == CoopDisplay::EnemyView, "the danger zones' is not");
	CHECK(BlastReaches(0, 2, 5) == BlastReach::Explosion && BlastReaches(2, 2, 5) == BlastReach::Explosion &&
		BlastReaches(3, 2, 5) == BlastReach::Splinters && BlastReaches(5, 2, 5) == BlastReach::Splinters &&
		BlastReaches(6, 2, 5) == BlastReach::None, "the blast first, its splinters beyond it, then nothing");
	CHECK(BlastReaches(0, 0, 0) == BlastReach::None && BlastReaches(0, 0, 3) == BlastReach::Splinters && BlastReaches(-1, 2, 5) == BlastReach::None,
		"and nothing from what does not explode");
	CHECK(CoverButtonPressed(3, CoopDisplay::NetA) == CoopDisplay::Count && CoverButtonPressed(16, CoopDisplay::Off) == CoopDisplay::Count &&
		CoverButtonPressed(-1, CoopDisplay::Off) == CoopDisplay::Count, "an empty button shows nothing");
}
}

int main()
{
	Orders();
	MenuPage();
	DisplayPage();
	ClientMenu();
	DropDown();
	Displays();
	if (failures) return 1;
	std::puts("coop skills tests passed");
	return 0;
}
