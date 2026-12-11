#include "Ja2/FullEngineCoopClientCursorPolicy.h"
#include "Ja2/FullEngineCoopClientEdgeScroll.h"
#include "Ja2/FullEngineCoopClientItemWalk.h"
#include "Ja2/FullEngineCoopClientTalkPanelPolicy.h"

#include <cstdio>

namespace
{
int failures = 0;

void Check(bool condition, const char* label)
{
	if (!condition)
	{
		std::fprintf(stderr, "FAIL: %s\n", label);
		++failures;
	}
}

FullEngineCoopClientCursorInput OverTheMap()
{
	FullEngineCoopClientCursorInput input;
	input.ready = true;
	input.overViewport = true;
	input.hasSelection = true;
	return input;
}
}

int main()
{
	using Cursor = FullEngineCoopClientCursor;
	{
		// The strategic map's plot (S1): stock's foot, the checkmark over the
		// destination a second click confirms; the arrow otherwise.
		FullEngineCoopClientCursorInput strategic;
		Check(ChooseFullEngineCoopClientCursor(strategic) == Cursor::Normal, "the map phase shows the arrow");
		strategic.mapPlotting = true;
		Check(ChooseFullEngineCoopClientCursor(strategic) == Cursor::MapFoot, "plotting over the map shows the foot");
		strategic.overPlotEnd = true;
		Check(ChooseFullEngineCoopClientCursor(strategic) == Cursor::MapConfirm,
			"over the plotted destination it is the checkmark");
		strategic.ready = true;
		strategic.overViewport = true;
		Check(ChooseFullEngineCoopClientCursor(strategic) != Cursor::MapFoot &&
			ChooseFullEngineCoopClientCursor(strategic) != Cursor::MapConfirm, "the tactical view never shows them");
	}
	auto input = OverTheMap();
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Walk, "a selected merc over the map shows the walk cursor");
	input.running = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Run, "with running on it is the run cursor");
	input = OverTheMap();
	input.targetingAttack = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Target, "aiming a gun shows the target cursor");
	input.meleeTargeting = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Knife, "a blade attack shows the knife cursor");
	input.emptyHand = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Punch, "an empty hand shows the punch cursor");
	input = OverTheMap();
	input.throwTargeting = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Throw, "a grenade's action cursor is stock's throw cursor");
	input = OverTheMap();
	input.selectingDoor = true;
	input.overUsableDoor = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Normal, "stock's open door menu shows the plain arrow");
	input = OverTheMap();
	input.overUsableDoor = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Door,
		"a door the merc stands at shows stock's door cursor");
	input.targetingAttack = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Target, "the action cursor wins over a door");
	input = OverTheMap();
	input.overUsableDoor = true;
	input.hasSelection = false;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Normal, "no merc, no door cursor");
	input = OverTheMap();
	input.overTalkTarget = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Talk,
		"an NPC the merc can talk to shows stock's talk cursor");
	input.running = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Talk, "running or not, the talk cursor shows");
	input.inventoryOpen = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Normal, "the open inventory keeps the plain arrow");
	input = OverTheMap();
	input.overExitGrid = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::ExitGrid,
		"an exit tile shows stock's exit cursor");
	input.targetingAttack = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Target, "the action cursor wins over an exit tile");
	input = OverTheMap();
	input.lookCursor = true;
	input.overExitGrid = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Look, "stock's look cursor shows while L is up");
	// 11.16: stock's hand over the items at the merc's feet; the OK hand in
	// turn-based combat. Stock looks for items before interactive tiles.
	input = OverTheMap();
	input.overItemsAtFeet = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Pickup, "items at the merc's feet show stock's hand");
	input.turnBasedCombat = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::PickupCombat, "in turn-based combat it is the OK hand");
	input.overUsableDoor = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::PickupCombat, "items come before a door, as in stock");
	input.targetingAttack = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Target, "the action cursor wins over items");
	input = OverTheMap();
	input.overItemsAtFeet = true;
	input.inventoryOpen = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Normal, "the open inventory keeps the plain arrow");
	// 11.19: stock's item cursor: with the panel up and an item held, the
	// cursor is the item's picture, over the map and over the panels.
	input = OverTheMap();
	input.inventoryOpen = true;
	input.heldItem = 207;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::HeldItem, "a held item is the cursor");
	input.overViewport = false;
	input.targetingAttack = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::HeldItem, "over the panel too, whatever else is armed");
	input.ready = false;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Normal, "no tactical view, no item cursor");
	input = OverTheMap();
	input.heldItem = 207;
	Check(ChooseFullEngineCoopClientCursor(input) != Cursor::HeldItem, "the panel down holds nothing");
	input = OverTheMap();
	input.selectingFirstAid = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Aid, "picking a patient shows the first-aid cross");
	input.aidOverActor = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::AidActive,
		"over a soldier the cross is stock's red one (HandleAidCursor)");
	input.selectingFirstAid = false;
	Check(ChooseFullEngineCoopClientCursor(input) != Cursor::AidActive, "no red cross without the aid cursor");
	input.selectingFirstAid = true;
	input.overViewport = false;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Normal, "over the panels it is the plain arrow");
	input = OverTheMap();
	input.enteringDestination = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Normal, "typing a grid shows the plain arrow");
	input = OverTheMap();
	input.hasSelection = false;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Normal, "nothing selected shows the plain arrow");
	input = OverTheMap();
	input.targetingAttack = true;
	input.overViewport = false;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Normal, "over the panels it is always the plain arrow");
	input = OverTheMap();
	input.inventoryOpen = true;
	input.targetingAttack = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Normal, "an open inventory shows the plain arrow");
	input = OverTheMap();
	input.ready = false;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Normal, "without the tactical view it is the plain arrow");
	// 1.3: stock's exit arrows on a screen edge the view cannot scroll past.
	using Edge = FullEngineCoopClientEdge;
	input = OverTheMap();
	input.edge = Edge::East;
	input.edgeAllowed = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::ExitEast, "the squad at the east edge shows stock's exit arrow");
	input.edgeArmed = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::ConfirmExitEast, "an armed edge shows stock's confirm arrow");
	input.edgeAllowed = false;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::NoExitEast, "a squad that cannot leave shows the no-exit arrow");
	const Edge edges[] = {Edge::North, Edge::South, Edge::West};
	const Cursor exits[] = {Cursor::ExitNorth, Cursor::ExitSouth, Cursor::ExitWest};
	const Cursor blocked[] = {Cursor::NoExitNorth, Cursor::NoExitSouth, Cursor::NoExitWest};
	for (int i = 0; i < 3; ++i)
	{
		input = OverTheMap();
		input.edge = edges[i];
		input.edgeAllowed = true;
		Check(ChooseFullEngineCoopClientCursor(input) == exits[i], "each edge has its own exit arrow");
		input.edgeAllowed = false;
		Check(ChooseFullEngineCoopClientCursor(input) == blocked[i], "each edge has its own no-exit arrow");
	}
	input = OverTheMap();
	input.edge = Edge::South;
	input.edgeAllowed = true;
	input.overViewport = false;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::ExitSouth,
		"the south arrow shows over the panel at the screen's bottom edge, as stock's");
	input = OverTheMap();
	input.edge = Edge::West;
	input.edgeAllowed = true;
	input.targetingAttack = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Target, "the exit arrows belong to the move mode");
	input.targetingAttack = false;
	input.inventoryOpen = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Normal, "no exit arrows with the panel up");
	input.inventoryOpen = false;
	input.hasSelection = false;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Normal, "no merc, no exit arrow");
	input = OverTheMap();
	input.overItemsAtFeet = true;
	input.edge = Edge::North;
	input.edgeAllowed = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::ExitNorth, "an exit arrow wins over the map below it");
	// 10.4: stock's mouse scrolling at the screen's edges (ScrollWorld).
	Check(FullEngineCoopClientMouseEdges(0, 300, 1366, 768) == FullEngineCoopClientScreenEdgeLeft &&
		FullEngineCoopClientMouseEdges(1365, 300, 1366, 768) == FullEngineCoopClientScreenEdgeRight &&
		FullEngineCoopClientMouseEdges(600, 0, 1366, 768) == FullEngineCoopClientScreenEdgeUp &&
		FullEngineCoopClientMouseEdges(600, 767, 1366, 768) == FullEngineCoopClientScreenEdgeDown &&
		FullEngineCoopClientMouseEdges(1365, 0, 1366, 768) ==
			(FullEngineCoopClientScreenEdgeUp | FullEngineCoopClientScreenEdgeRight) &&
		FullEngineCoopClientMouseEdges(1, 1, 1366, 768) == 0 && FullEngineCoopClientMouseEdges(1364, 766, 1366, 768) == 0,
		"only the screen's outermost rows and columns are its edges, a corner is two");
	{
		using Clock = FullEngineCoopClientEdgeScroll::Clock;
		using std::chrono::milliseconds;
		FullEngineCoopClientEdgeScroll scroll;
		const Clock::time_point start{};
		const unsigned right = FullEngineCoopClientScreenEdgeRight;
		Check(scroll.update(right, false, start) == 0 && scroll.update(right, false, start + milliseconds(199)) == 0,
			"the view waits stock's start time before it scrolls");
		Check(scroll.update(right, false, start + milliseconds(200)) == right, "then it scrolls toward the edge");
		Check(scroll.update(right, false, start + milliseconds(250)) == 0 &&
			scroll.update(right, false, start + milliseconds(280)) == right,
			"and keeps scrolling one step at a time while the mouse stays");
		Check(scroll.update(0, false, start + milliseconds(300)) == 0 && scroll.held() == 0 &&
			scroll.update(right, false, start + milliseconds(310)) == 0 &&
			scroll.update(right, false, start + milliseconds(500)) == 0 &&
			scroll.update(right, false, start + milliseconds(510)) == right,
			"leaving the edge stops it, and coming back waits again");
		Check(scroll.update(right, true, start + milliseconds(600)) == 0 && scroll.held() == 0 &&
			scroll.update(right, false, start + milliseconds(610)) == 0,
			"a popup or Alt/Ctrl stops it and restarts the wait");
		const unsigned corner = right | FullEngineCoopClientScreenEdgeUp;
		Check(scroll.update(corner, false, start + milliseconds(700)) == 0 &&
			scroll.update(corner, false, start + milliseconds(900)) == corner,
			"a corner waits once and then scrolls both ways");
	}
	// 11.23: stock's hand mode over a pool farther away shows the OK hand, in
	// real time too (UIHandleHCOnTerrain), after the action cursor and before
	// doors; the open panel keeps the arrow.
	{
		input = OverTheMap();
		input.handOverItems = true;
		Check(ChooseFullEngineCoopClientCursor(input) == Cursor::PickupCombat,
			"the hand mode over a pool farther away is stock's OK hand");
		input.overUsableDoor = true;
		Check(ChooseFullEngineCoopClientCursor(input) == Cursor::PickupCombat, "the pool comes before a door");
		input.overItemsAtFeet = true;
		Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Pickup, "the merc's own tile keeps 11.16's hand");
		input.overItemsAtFeet = false;
		input.targetingAttack = true;
		Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Target, "the action cursor wins over the hand");
		input = OverTheMap();
		input.handOverItems = true;
		input.inventoryOpen = true;
		Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Normal, "the open panel keeps the plain arrow");
	}
	// 11.23: the hand shows once the mouse rested on the same pool for more
	// than stock's 1500 ms; another pool, another world or no pool restarts.
	{
		FullEngineCoopClientItemHover hover;
		Check(!hover.update(7, 6451, 1000) && !hover.handOver(7, 6451), "the first frame over a pool is the move cursor");
		Check(!hover.update(7, 6451, 2500) && !hover.handOver(7, 6451), "1500 ms is not yet more than stock's wait");
		Check(hover.update(7, 6451, 2501) && hover.handOver(7, 6451) && !hover.handOver(7, 6452) &&
			!hover.handOver(8, 6451) && !hover.handOver(7, -1), "then the hand shows over that pool only");
		Check(!hover.update(7, 6452, 2600) && !hover.handOver(7, 6451) && !hover.update(7, 6452, 4000),
			"another pool waits again");
		Check(hover.update(7, 6452, 4101), "and shows the hand after its own wait");
		Check(!hover.update(7, -1, 4200) && !hover.handOver(7, 6452) && !hover.update(7, 6452, 5800),
			"leaving the pool switches back, and coming back waits again");
		Check(!hover.update(8, 6452, 9000), "a new world waits again");
	}
	// 11.23: the walk to the pool, then one pickup at the merc's feet.
	{
		using Walk = FullEngineCoopClientItemWalk;
		const TacticalEntityId merc{3, 9};
		const auto seenAt = [&](std::int32_t grid) {
			Walk::Seen seen;
			seen.world = 7;
			seen.selected = merc;
			seen.mercPresent = true;
			seen.mercGrid = grid;
			return seen;
		};
		Walk walk;
		walk.arm(7, merc, 6451, 41);
		Check(walk.armed() && !walk.walking() && walk.command() == 41 && walk.grid() == 6451, "a hand click arms the walk");
		auto seen = seenAt(6133);
		seen.outstanding = 41;
		seen.move = Walk::Answer::Queued;
		Check(!walk.update(seen, 0) && walk.armed() && !walk.walking(), "Queued is not the walk's answer yet");
		seen.move = Walk::Answer::Applied;
		Check(!walk.update(seen, 10) && walk.walking(), "the applied walk starts the wait for his arrival");
		seen.move = Walk::Answer::None;
		Check(!walk.update(seen, 20) && walk.armed(), "the walk's own command still outstanding is no other order");
		seen = seenAt(6292);
		Check(!walk.update(seen, 100) && !walk.update(seen, 599), "a merc on his way waits");
		seen = seenAt(6451);
		Check(!walk.update(seen, 700) && !walk.update(seen, 1300), "on the pool he stands still for a moment first");
		Check(!walk.update(seen, 1300) && walk.armed(), "no items listed at his feet yet: wait");
		seen.goalAtFeet = true;
		Check(!walk.update(seen, 1199) && walk.update(seen, 1200), "then the pickup at his feet goes, once");
		walk.sent(false, 1200);
		Check(walk.armed() && !walk.update(seen, 1699) && walk.update(seen, 1700), "a send the core refused is retried");
		walk.sent(false, 1700);
		Check(walk.update(seen, 2200), "a second time");
		walk.sent(false, 2200);
		Check(!walk.armed(), "and the third refusal ends it");
		walk.arm(7, merc, 6451, 42);
		seen.move = Walk::Answer::Applied;
		(void)walk.update(seen, 3000);
		seen.move = Walk::Answer::None;
		(void)walk.update(seen, 3010);
		Check(walk.update(seen, 3510), "a merc already standing there picks up after the moment");
		walk.sent(true, 3510);
		Check(!walk.armed(), "a pickup the core took ends the walk");
		walk.arm(7, merc, 6451, 43);
		seen = seenAt(6133);
		seen.move = Walk::Answer::Refused;
		Check(!walk.update(seen, 4000) && !walk.armed(), "a refused walk ends it");
		const auto walking = [&](std::uint64_t command) {
			Walk armed;
			armed.arm(7, merc, 6451, command);
			auto applied = seenAt(6133);
			applied.move = Walk::Answer::Applied;
			(void)armed.update(applied, 5000);
			return armed;
		};
		walk = walking(44);
		seen = seenAt(6133);
		seen.outstanding = 45;
		Check(!walk.update(seen, 5100) && !walk.armed(), "another command the owner sends ends it");
		walk = walking(46);
		seen = seenAt(6133);
		seen.selected = TacticalEntityId{4, 1};
		Check(!walk.update(seen, 5100) && !walk.armed(), "another selection ends it");
		walk = walking(47);
		seen = seenAt(6133);
		seen.world = 8;
		Check(!walk.update(seen, 5100) && !walk.armed(), "another world ends it");
		walk = walking(48);
		seen = seenAt(6133);
		seen.mercPresent = false;
		Check(!walk.update(seen, 5100) && !walk.armed(), "a merc gone or down ends it");
		walk = walking(49);
		seen = seenAt(6292);
		seen.goalAtFeet = true;
		Check(!walk.update(seen, 5100) && !walk.update(seen, 15099) && walk.armed(),
			"a merc stopped short of the pool waits");
		Check(!walk.update(seen, 15100) && !walk.armed(), "and gives up after ten seconds");
		walk.arm(7, merc, 6451, 0);
		Check(!walk.armed(), "no command, no walk");
		walk.arm(7, TacticalEntityId{}, 6451, 50);
		Check(!walk.armed(), "no merc, no walk");
	}
	{
		// Stock's talk panel (11.27a), InternalInitTalkingMenu's placement:
		// centred on the anchor, x kept on the screen (right edge, then left),
		// y below the view's top, then above the bottom panel's line.
		constexpr std::int32_t W = 200, H = 150, Screen = 640, Top = 20, Line = 360;
		const auto at = [](TalkPanelPoint point, std::int32_t x, std::int32_t y) { return point.x == x && point.y == y; };
		Check(at(TalkPanelPlace(320, 200, W, H, Screen, Top, Line), 220, 125), "the panel is centred on the anchor");
		Check(at(TalkPanelPlace(600, 200, W, H, Screen, Top, Line), 440, 125), "the right edge stays on the screen");
		Check(at(TalkPanelPlace(50, 200, W, H, Screen, Top, Line), 0, 125), "the left edge stays on the screen");
		Check(at(TalkPanelPlace(320, 30, W, H, Screen, Top, Line), 220, 20), "the panel stays below the view's top");
		Check(at(TalkPanelPlace(320, 340, W, H, Screen, Top, Line), 220, 210), "the panel stays above the bottom panel");
		Check(at(TalkPanelPlace(320, 0, W, 400, Screen, Top, Line), 220, -40), "the bottom check runs last and wins");
		Check(at(TalkPanelPlace(320, 200, 700, H, Screen, Top, Line), 0, 125), "the left check runs last and wins");

		// The mouse regions: both corners inside, rows 12 high every 16, so
		// the three rows of pixels between rows answer nothing.
		const TalkPanelPoint panel{100, 50};
		const TalkPanelRegion first = TalkPanelRowRegion(panel, 0);
		Check(first.left == 202 && first.top == 64 && first.right == 297 && first.bottom == 76, "row 0's region");
		Check(first.contains(202, 64) && first.contains(297, 76), "a region holds both of its corners");
		Check(!first.contains(298, 70) && !first.contains(201, 70), "a region ends at its corners");
		Check(TalkPanelRowAt(panel, 250, 76) == 0 && TalkPanelRowAt(panel, 250, 80) == 1, "rows 0 and 1");
		Check(TalkPanelRowAt(panel, 250, 77) == -1 && TalkPanelRowAt(panel, 250, 79) == -1, "the gap between rows");
		Check(TalkPanelRowAt(panel, 250, 156) == 5 && TalkPanelRowAt(panel, 250, 157) == -1, "row 5 is the last");
		Check(TalkPanelRowAt(panel, 200, 70) == -1, "left of the rows is the face");
		const TalkPanelRegion done = TalkPanelDoneRegion(panel, 80, 20);
		Check(done.left == 212 && done.top == 164 && done.right == 292 && done.bottom == 184, "Done's region");
		const TalkPanelRegion name = TalkPanelNameRegion(panel);
		Check(name.left == 105 && name.top == 164 && name.right == 197 && name.bottom == 179, "the name's region");
		Check(TalkPanelRowApproaches[0] == 5 && TalkPanelRowApproaches[1] == 1 && TalkPanelRowApproaches[2] == 2 &&
			TalkPanelRowApproaches[3] == 3 && TalkPanelRowApproaches[4] == 28 && TalkPanelRowApproaches[5] == 4 &&
			TalkPanelGiveRow == 4, "the rows' approaches in stock's order");

		// Who may use it: stock's busy look while the line is spoken, for a
		// player who may not answer, and over the rows of an NPC-to-NPC scene.
		for (int answerable = 0; answerable < 2; ++answerable)
			for (int speaking = 0; speaking < 2; ++speaking)
				for (int npcSource = 0; npcSource < 2; ++npcSource)
				{
					const TalkPanelState state = TalkPanelStateFor(answerable != 0, speaking != 0, npcSource != 0);
					Check(state.rowsEnabled == (answerable && !speaking && !npcSource), "rows answer only when free");
					Check(state.doneEnabled == (answerable && !speaking), "Done answers when the line is spoken");
					Check(state.shaded == !state.rowsEnabled, "the menu is shaded when its rows answer nothing");
				}

		// The subtitle box: below, else left, else above, else right.
		using Side = TalkPanelSubtitleSide;
		Check(TalkPanelSubtitleSideFor({100, 50}, H, 200, 60, Top, Line) == Side::Bottom, "below when it fits");
		Check(TalkPanelSubtitleSideFor({100, 150}, H, 50, 60, Top, Line) == Side::Left, "left when below does not fit");
		Check(TalkPanelSubtitleSideFor({100, 150}, H, 100, 60, Top, Line) == Side::Top,
			"above when neither below nor left fits (left needs x - width > 0)");
		Check(TalkPanelSubtitleSideFor({100, 70}, H, 150, 160, Top, Line) == Side::Right, "right otherwise");
		const auto placed = [&](Side side, std::int32_t x, std::int32_t y)
		{ return at(TalkPanelSubtitlePosition(side, {100, 150}, W, H, 60, 40), x, y); };
		Check(placed(Side::Bottom, 170, 300), "below: centred under the panel");
		Check(placed(Side::Left, 40, 205), "left: against the panel, centred on its height");
		Check(placed(Side::Top, 170, 110), "above: centred over the panel");
		Check(placed(Side::Right, 301, 205), "right: one pixel past the panel");
	}

	if (failures == 0) std::puts("co-op client cursor policy: all checks passed");
	return failures == 0 ? 0 : 1;
}
