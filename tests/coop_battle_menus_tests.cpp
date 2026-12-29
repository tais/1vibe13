#include "CoopBattleMenus.h"
#include "CoopTacticalIntent.h"

#include <Ja2/FullEngineCoopClientBattleMenuPolicy.h>
#include <Ja2/FullEngineCoopClientDoorMenuPolicy.h>

#include <cstdio>
#include <string>
#include <vector>

using namespace CoopSession;
using namespace CoopBattleMenu;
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

CoopBattleMenuMerc Row(std::uint16_t slot)
{
	CoopBattleMenuMerc row;
	row.merc = {slot, slot + 100u};
	row.greyed = static_cast<std::uint8_t>(CoopBattleMenuBit(Entry::Run) | CoopBattleMenuBit(Entry::Crawl));
	row.climbUp = (slot & 1) != 0;
	row.climbDown = !row.climbUp;
	for (std::size_t code = 0; code < row.doorPoints.size(); ++code) row.doorPoints[code] = static_cast<std::int16_t>(slot * 10 + code);
	return row;
}

// The server's pages and the player's orders come out as they went in, and bytes that
// are none of them are refused.
void Wire()
{
	const std::vector<CoopBattleMenuMerc> rows{Row(1), Row(2), Row(300)};
	CoopBookWriter page;
	WriteCoopBattleMenuMercs(page, rows);
	std::vector<CoopBattleMenuMerc> read;
	CHECK(ReadCoopBattleMenuMercs(page.bytes(), read) && read == rows, "the mercs' rows come out as they went in");
	CHECK(read[0].isGreyed(Entry::Run) && !read[0].isGreyed(Entry::Walk) && read[0].doorCost(1) == 10 &&
		read[0].doorCost(9) == 18 && read[0].doorCost(0) == 0 && read[0].doorCost(10) == 0,
		"a row names greyed entries and the cost of each door choice");
	bool cut = true;
	for (std::size_t length = 0; length < page.bytes().size(); ++length)
	{
		std::vector<CoopBattleMenuMerc> kept = rows;
		cut = cut && !ReadCoopBattleMenuMercs({page.bytes().begin(), page.bytes().begin() + static_cast<std::ptrdiff_t>(length)}, kept) &&
			kept == rows;
	}
	CHECK(cut, "a page that breaks off anywhere changes nothing");
	std::vector<std::uint8_t> longer = page.bytes();
	longer.push_back(0);
	CHECK(!ReadCoopBattleMenuMercs(longer, read), "nothing may follow the rows");
	CoopBookWriter nobody;
	WriteCoopBattleMenuMercs(nobody, {CoopBattleMenuMerc{}});
	CHECK(!ReadCoopBattleMenuMercs(nobody.bytes(), read), "a row belongs to somebody");
	CoopBookWriter negative;
	auto below = Row(4);
	below.doorPoints[3] = -1;
	WriteCoopBattleMenuMercs(negative, {below});
	CHECK(!ReadCoopBattleMenuMercs(negative.bytes(), read), "no choice costs less than nothing");
	const std::vector<CoopBattleMenuMerc> many(MaximumCoopBattleMenuMercs + 5, Row(9));
	CoopBookWriter full;
	WriteCoopBattleMenuMercs(full, many);
	CHECK(ReadCoopBattleMenuMercs(full.bytes(), read) && read.size() == MaximumCoopBattleMenuMercs, "a page holds 64 rows");

	const CoopPersonLook look{{7, 70}, {40, 400}, L"|Location: 1234\n|Health: 80/80 \u00e9"};
	CoopBookWriter words;
	WriteCoopPersonLook(words, look);
	CoopPersonLook seen;
	CHECK(ReadCoopPersonLook(words.bytes(), seen) && seen.merc == look.merc && seen.person == look.person && seen.text == look.text,
		"the words about a person come out as they went in");
	CoopBookWriter silent;
	WriteCoopPersonLook(silent, {{7, 70}, {40, 400}, L""});
	CHECK(ReadCoopPersonLook(silent.bytes(), seen) && seen.text.empty(), "no words is an answer too");

	CoopBookWriter ask;
	WriteCoopPersonLookOrder(ask, {7, 70}, {40, 400});
	TacticalEntityId merc{}, person{};
	CHECK(ReadCoopPersonLookOrder(ask.bytes(), merc, person) && merc == TacticalEntityId{7, 70} && person == TacticalEntityId{40, 400},
		"a look names who looks and at whom");
	CHECK(!ReadCoopPersonLookOrder({}, merc, person) && !ReadCoopPersonLookOrder(words.bytes(), merc, person),
		"other bytes are no look");

	CoopBookWriter assign;
	WriteCoopSectorAssign(assign, {{3, 30}, 5, 7});
	CoopSectorAssign given;
	CHECK(ReadCoopSectorAssign(assign.bytes(), given) && given.merc == TacticalEntityId{3, 30} && given.kind == 5 && given.parameter == 7,
		"an assignment names the merc, the work and its detail");
	CHECK(!ReadCoopSectorAssign(ask.bytes(), given) && given.kind == 5, "other bytes are no assignment");
}

// PopupMovementMenu's places: the panel stays on the screen, its nine buttons are 20 by 20.
void Panels()
{
	const Place middle = ActionMenuPlace(400, 300, 1366, 648);
	CHECK(middle.x == 382 && middle.y == 282 && ButtonAt(middle, 400, 300) == 0, "the menu opens at the mouse");
	const Place corner = ActionMenuPlace(1365, 647, 1366, 648);
	CHECK(corner.x + PanelWidth == 1366 && corner.y + PanelHeight == 648, "it stays above the panel at the bottom");
	const Place top = ActionMenuPlace(0, 0, 1366, 648);
	CHECK(top.x == 0 && top.y == 0, "and right of the left edge");
	bool each = true;
	for (std::size_t button = 0; button < Buttons; ++button)
	{
		const Place at = ButtonPlace(middle, button);
		each = each && ButtonAt(middle, at.x, at.y) == static_cast<std::int32_t>(button) &&
			ButtonAt(middle, at.x + ButtonStep - 1, at.y + ButtonStep - 1) == static_cast<std::int32_t>(button) &&
			OnPanel(middle, at.x, at.y);
	}
	CHECK(each, "each button is found all over its square");
	const Place first = ButtonPlace(middle, 0), last = ButtonPlace(middle, 8);
	CHECK(ButtonAt(middle, first.x - 1, first.y) < 0 && ButtonAt(middle, first.x, first.y - 1) < 0 &&
		ButtonAt(middle, last.x + ButtonStep, last.y) < 0 && ButtonAt(middle, last.x, last.y + ButtonStep) < 0,
		"the panel's rim is no button");
	const Place door = DoorMenuPlace(600, 200, 24, 48, 1366, 648);
	CHECK(door.x == 600 - (78 - 24) / 2 && door.y == 200 - (76 - 48) / 2, "the door menu stands over the merc");
}

// Which button is which, its picture, and when stock greys it.
void ActionMenu()
{
	CHECK(ActionButtons[0] == Entry::Look && ActionButtons[1] == Entry::Run && ActionButtons[2] == Entry::Walk &&
		ActionButtons[3] == Entry::Action && ActionButtons[4] == CancelEntry && ActionButtons[5] == Entry::Sneak &&
		ActionButtons[6] == Entry::Talk && ActionButtons[7] == Entry::Hand && ActionButtons[8] == Entry::Crawl,
		"stock's three by three buttons");
	CHECK(ActionPicture(Entry::Action, HandUse::Gun) == 24 && ActionPicture(Entry::Action, HandUse::Blade) == 27 &&
		ActionPicture(Entry::Action, HandUse::Medkit) == 30 && ActionPicture(Entry::Action, HandUse::Punch) == 33 &&
		ActionPicture(Entry::Action, HandUse::Explosive) == 36 && ActionPicture(Entry::Action, HandUse::Toolkit) == 39 &&
		ActionPicture(Entry::Action, HandUse::Wirecutters) == 42 && ActionPicture(Entry::Action, HandUse::None) == 15 &&
		ActionPicture(CancelEntry, HandUse::Gun) == 15, "the action button shows what the hand holds");
	CHECK(ActionGreyed(Entry::Action, HandUse::None, nullptr) && !ActionGreyed(Entry::Action, HandUse::Gun, nullptr) &&
		!ActionGreyed(Entry::Run, HandUse::None, nullptr), "before the server's row only an unusable hand is grey");
	const CoopBattleMenuMerc row = Row(1);
	CHECK(ActionGreyed(Entry::Run, HandUse::Gun, &row) && ActionGreyed(Entry::Crawl, HandUse::Gun, &row) &&
		!ActionGreyed(Entry::Walk, HandUse::Gun, &row) && !ActionGreyed(CancelEntry, HandUse::Gun, &row),
		"the server's row greys the rest, never Cancel");
}

// What the mouse and Esc do to the open menu.
void ActionMenuAnswers()
{
	const CoopBattleMenuMerc row = Row(1); // Run and Crawl are grey
	std::int32_t pressed = -1;
	const auto answer = [&](MenuEvent event, std::int32_t button) { return AnswerActionMenu(event, button, pressed, HandUse::Gun, &row); };
	const auto click = [&](std::int32_t down, std::int32_t up) {
		const MenuAnswer first = answer(MenuEvent::LeftDown, down);
		CHECK(!first.closes && !first.moves, "a press alone chooses nothing");
		return answer(MenuEvent::LeftUp, up);
	};
	MenuAnswer given = click(2, 2);
	CHECK(given.closes && !given.moves && given.entry == Entry::Walk && pressed < 0, "a button acts when it is let go where it was pressed");
	given = click(2, 5);
	CHECK(!given.closes, "let go on another button it does nothing");
	given = click(1, 1);
	CHECK(!given.closes, "nor does a grey one, and the menu stays");
	given = click(4, 4);
	CHECK(given.closes && !given.moves && given.entry == CancelEntry, "Cancel closes the menu and leaves the cursor that was up");
	given = click(-1, -1);
	CHECK(given.closes && given.moves && given.entry == CancelEntry, "a click beside the buttons goes back to moving");
	given = answer(MenuEvent::Escape, 2);
	CHECK(given.closes && given.moves && given.entry == CancelEntry, "and so does Esc");
	bool ignored = true;
	for (const MenuEvent event : {MenuEvent::RightDown, MenuEvent::RightUp, MenuEvent::Other})
		for (const std::int32_t button : {-1, 2, 4}) ignored = ignored && !answer(event, button).closes;
	CHECK(ignored, "the right button and the rest do nothing to it");
	pressed = -1;
	CHECK(!answer(MenuEvent::LeftUp, 2).closes, "nor does a release whose press the menu never saw");
}

void DoorMenu()
{
	FullEngineCoopClientDoorMenuGeometry geometry;
	CHECK(BuildFullEngineCoopClientDoorMenuGeometry(1366, 648, 683, 300, geometry) && geometry.box.left == 683 &&
		geometry.box.top == 300 && geometry.box.right - geometry.box.left == PanelWidth, "the menu stands where it is put");
	std::uint8_t action = 99;
	bool inside = false;
	const FullEngineCoopClientDoorMenuRect lockpick = geometry.rows[5];
	CHECK(HitTestFullEngineCoopClientDoorMenu(geometry, lockpick.left + 3, lockpick.top + 3, action, inside) && action == 3 && inside,
		"the sixth button picks the lock");
	const FullEngineCoopClientDoorMenuRect cancel = geometry.rows[4];
	CHECK(HitTestFullEngineCoopClientDoorMenu(geometry, cancel.right - 1, cancel.bottom - 1, action, inside) &&
		action == FullEngineCoopClientDoorMenuCancel, "the middle one cancels");
	CHECK(!HitTestFullEngineCoopClientDoorMenu(geometry, geometry.box.left - 1, lockpick.top + 3, action, inside) && !inside,
		"a click beside the menu is off it");
	CHECK(!HitTestFullEngineCoopClientDoorMenu(geometry, geometry.box.left, geometry.box.top, action, inside) && inside,
		"the rim belongs to the menu but sends nothing");
	CHECK(BuildFullEngineCoopClientDoorMenuGeometry(1366, 648, 1360, 640, geometry) && geometry.box.right == 1366 &&
		geometry.box.bottom == 648, "in the corner it stays inside");
	CHECK(!BuildFullEngineCoopClientDoorMenuGeometry(60, 648, 50, 50, geometry), "a screen narrower than the menu has none");
	FullEngineCoopClientDoorMenuView closed;
	CHECK(!BuildFullEngineCoopClientDoorMenuGeometry(closed, geometry), "a closed menu has no geometry");
	bool sent = true;
	for (const std::uint8_t code : FullEngineCoopClientDoorMenuActions)
		sent = sent && (code == FullEngineCoopClientDoorMenuCancel || IsSupportedTacticalDoorAction(code));
	CHECK(sent, "every button but Cancel is an order the server knows");
	CHECK(!IsSupportedTacticalDoorAction(5) && !IsSupportedTacticalDoorAction(0) && !IsSupportedTacticalDoorAction(10),
		"stock's menu offers no locking");

	const std::uint8_t lockpickOnly = static_cast<std::uint8_t>(1u << (3 - 2));
	bool rows = true;
	for (const std::uint8_t code : FullEngineCoopClientDoorMenuActions)
	{
		const bool grey = code != FullEngineCoopClientDoorMenuCancel && code != 3 && code != 1;
		rows = rows && FullEngineCoopClientDoorMenuRowDisabled(code, lockpickOnly) == grey;
	}
	CHECK(rows, "with only a locksmith's kit all but Lockpick, Open and Cancel are grey");
	CHECK(!FullEngineCoopClientDoorMenuRowDisabled(9, 0xff) && FullEngineCoopClientDoorMenuRowDisabled(9, 0x7f),
		"the crowbar is the top bit");
	CHECK(FullEngineCoopClientDoorMenuOpenDisabled(true, 5, 6) && !FullEngineCoopClientDoorMenuOpenDisabled(true, 6, 6) &&
		!FullEngineCoopClientDoorMenuOpenDisabled(false, 0, 6), "opening asks for points in a turn only");
}

// A click acts when it is let go; held for a quarter of a second it opens a menu, and
// letting go then is no click.
void RightClick()
{
	RightButton button;
	button.press(1000);
	CHECK(!button.held(1249) && button.release(), "a short press is a click");
	button.press(2000);
	CHECK(button.held(2250) && !button.held(2300) && !button.release(), "a long one opens a menu once and is no click");
	CHECK(button.release(), "the next release is a click again");
	button.press(3000);
	CHECK(button.held(3250), "held");
	button.refuse();
	CHECK(!button.held(4000) && button.release(), "a hold that opened nothing is a click after all");
}

void Arrows3()
{
	const Arrows beside = ArrowsFor(UpBeside | DownBeside);
	CHECK(beside.count == 2 && beside.at[0].picture == ArrowPicture::Up && beside.at[1].picture == ArrowPicture::Down,
		"both arrows stand beside the merc");
	CHECK(ArrowsFor(UpTwo).count == 2 && ArrowsFor(DownTwo).count == 2 && ArrowsFor(UpOne).count == 1 &&
		ArrowsFor(UpClimb).count == 1 && ArrowsFor(UpClimb).at[0].picture == ArrowPicture::ClimbUp &&
		ArrowsFor(DownClimb).at[0].picture == ArrowPicture::ClimbDown && ArrowsFor(0).count == 0,
		"one arrow a step, another picture to climb");
}

StanceDrag::Order Drag(StanceDrag::Height height, bool roof, bool ground, std::int32_t by, std::uint8_t* shown = nullptr)
{
	StanceDrag drag;
	drag.begin(500, height, roof, ground);
	const std::int32_t step = by < 0 ? -1 : 1;
	for (std::int32_t at = 0; at != by; at += step) drag.move(500 + at);
	drag.move(500 + by);
	if (shown) *shown = drag.arrows();
	return drag.release();
}

// UIHandleMAdjustStanceMode: forty points are one stance.
void Stances()
{
	std::uint8_t shown = 0;
	StanceDrag::Order order = Drag(StanceDrag::Standing, false, false, 20, &shown);
	CHECK(!order.stance && order.climb == 0 && shown == (UpBeside | DownBeside), "a small pull changes nothing");
	order = Drag(StanceDrag::Standing, false, false, 60, &shown);
	CHECK(order.stance && order.height == StanceDrag::Crouched && shown == DownOne, "down once crouches");
	order = Drag(StanceDrag::Standing, false, false, 90, &shown);
	CHECK(order.stance && order.height == StanceDrag::Prone && shown == DownTwo, "down twice lies down");
	order = Drag(StanceDrag::Prone, false, false, -90, &shown);
	CHECK(order.stance && order.height == StanceDrag::Standing && shown == UpTwo, "up twice stands");
	order = Drag(StanceDrag::Crouched, false, false, -60, &shown);
	CHECK(order.stance && order.height == StanceDrag::Standing && shown == UpOne, "up once from a crouch stands");
	order = Drag(StanceDrag::Standing, false, false, -200);
	CHECK(!order.stance && order.climb == 0, "nobody stands taller");
	order = Drag(StanceDrag::Standing, true, false, -60, &shown);
	CHECK(order.climb == 1 && !order.stance && shown == UpClimb, "under a roof a standing merc climbs up");
	order = Drag(StanceDrag::Crouched, true, false, -60, &shown);
	CHECK(order.climb == 0 && order.stance && order.height == StanceDrag::Standing && shown == UpOne, "a crouched one stands first");
	order = Drag(StanceDrag::Crouched, true, false, -90, &shown);
	CHECK(order.climb == 1 && shown == UpClimb, "and climbs when pulled on");
	order = Drag(StanceDrag::Prone, false, true, 60, &shown);
	CHECK(order.climb == -1 && shown == DownClimb, "at a roof's edge a lying merc climbs down");
	order = Drag(StanceDrag::Standing, false, true, 130, &shown);
	CHECK(order.climb == -1 && shown == DownClimb, "a standing one after two stances");
	StanceDrag drag;
	drag.begin(100, StanceDrag::Standing, false, false);
	drag.move(170);
	drag.cancel();
	order = drag.release();
	CHECK(!order.stance && order.climb == 0 && !drag.active(), "a pull that was called off orders nothing");
}

void SectorMenu()
{
	const Place beside = SectorAssignPlace(500, 200, 1366, 768);
	CHECK(beside.x == 530 && beside.y == 200, "the assignment menu opens beside the merc");
	const Place edge = SectorAssignPlace(1350, 700, 1366, 768);
	CHECK(edge.x == 1266 && edge.y == 478, "not past the screen's edges");
	Place kept = KeepAssignBoxesInView({900, 300}, 1300, 600, 1366, 768);
	CHECK(kept.x == 900 && kept.y == 300, "boxes in view stay");
	kept = KeepAssignBoxesInView({1200, 400}, 1400, 700, 1366, 768);
	CHECK(kept.x == 1200 - 35 && kept.y == 400 - 53, "a second box pulls them all back");
	kept = KeepAssignBoxesInView({10, 10}, 1500, 900, 1366, 768);
	CHECK(kept.x == 0 && kept.y == 0, "never off the other side");
}
}

int main()
{
	Wire();
	Panels();
	ActionMenu();
	ActionMenuAnswers();
	DoorMenu();
	RightClick();
	Arrows3();
	Stances();
	SectorMenu();
	if (failures) std::printf("%d failed\n", failures);
	else std::printf("coop battle menus: ok\n");
	return failures ? 1 : 0;
}
