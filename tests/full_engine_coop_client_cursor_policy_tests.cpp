#include "Ja2/FullEngineCoopClientCursorDecoration.h"
#include "Ja2/FullEngineCoopClientCursorPolicy.h"
#include "Ja2/FullEngineCoopClientEdgeScroll.h"
#include "Ja2/FullEngineCoopClientItemWalk.h"
#include "Ja2/FullEngineCoopClientAidWalk.h"
#include "Ja2/FullEngineCoopClientFirstAidPolicy.h"
#include "Ja2/FullEngineCoopClientHandItemBox.h"
#include "Ja2/FullEngineCoopClientHandItemOrder.h"
#include "Ja2/FullEngineCoopClientTalkPanelPolicy.h"

#include "Utils/CursorStateModel.h"

#include <cstdint>
#include <cstdio>
#include <utility>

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
		// Stock's bullseye while the landing zone is moved.
		FullEngineCoopClientCursorInput landing;
		landing.mapLanding = true;
		Check(ChooseFullEngineCoopClientCursor(landing) == Cursor::MapBullseye, "the landing zone is on the cursor");
		landing.ready = landing.overViewport = true;
		Check(ChooseFullEngineCoopClientCursor(landing) != Cursor::MapBullseye, "but not over the tactical view");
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
	input.militiaTile = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::MilitiaTile, "the militia's \"Move to\" waits for its tile");
	// Stock's move mode: a jump before what lies there, changing places before talking.
	input = OverTheMap();
	input.overUsableDoor = true;
	input.overJump = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Jump, "a jump comes before the door behind it");
	input = OverTheMap();
	input.overTalkTarget = true;
	input.overExchange = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Exchange, "in its second the mouse changes places");
	input.overExchange = false;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Talk, "in the next one it talks");
	// The action cursor on a computer, a tap or a machine, with a free hand or an item
	// that has no use of its own.
	input = OverTheMap();
	input.targetingAttack = true;
	input.meleeTargeting = true;
	input.emptyHand = true;
	input.overPlace = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Place, "the empty hand uses the machine under it");
	input.overPlace = false;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Punch, "and punches anywhere else");
	input = OverTheMap();
	input.useTargeting = true;
	input.noUse = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::NoUse, "an item without a use shows stock's crossed-out cursor");
	input.overPlace = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Place, "but leaves the merc's hands to the machine");
	input = OverTheMap();
	input.handCursor = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Pickup, "Ctrl's hand over nothing");
	input.overVictim = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::PickupCombat, "and over somebody with pockets");
	// The Talk button's cursor: over nobody plain, over somebody red, also with
	// the merc's panel up; over the panel itself the arrow.
	input = OverTheMap();
	input.talkCursor = true;
	input.overExitGrid = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::TalkNobody, "the Talk button's cursor over nobody");
	input.inventoryOpen = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::TalkNobody, "the merc's panel does not take it away");
	input.overTalkTarget = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Talk, "over somebody to talk to it is the red one");
	input.overViewport = false;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Normal, "over the panel stock's arrow");
	input.inventoryOpen = false;
	input.edge = FullEngineCoopClientEdge::South;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Normal, "no exit arrows while the talk cursor is up");
	// The item in hand: its good and its bad cursor, over the map only, and no
	// exit arrows meanwhile.
	input = OverTheMap();
	input.useTargeting = true;
	input.overExitGrid = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::HandItemIdle, "the item in hand over nothing to use it on");
	input.handItemUseful = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::HandItem, "and over something");
	input.edge = FullEngineCoopClientEdge::South;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::HandItem, "a map edge does not take it away");
	input.overViewport = false;
	input.edge = FullEngineCoopClientEdge::None;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Normal, "over the panels stock's arrow");
	// The hand of the right-button menu: plain over nothing to use, the OK hand over
	// items and doors; no exit cursors.
	input = OverTheMap();
	input.handCursor = true;
	input.overExitGrid = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Pickup, "the hand cursor over nothing to use");
	input.handOverItems = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::PickupCombat, "over items the OK hand");
	input.handOverItems = false;
	input.overUsableDoor = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::PickupCombat, "and over a door");
	input.edge = FullEngineCoopClientEdge::South;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::PickupCombat, "no exit arrows while the hand is up");
	// Between stock's arrows the merc is drawn up or down with no cursor at all.
	input = OverTheMap();
	input.changingStance = true;
	input.overUsableDoor = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Hidden, "no cursor while the merc is drawn up or down");
	input.waiting = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Hidden, "whatever else it would be");
	input.changingStance = false;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Waiting, "and it comes back when the button is let go");
	// An order without an answer: stock's wait cursor, for clicks do nothing now.
	input = OverTheMap();
	input.waiting = true;
	input.targetingAttack = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Waiting, "a late answer shows the wait cursor");
	input.overViewport = false;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Waiting, "over the panels too, whose buttons wait as well");
	input.inventoryOpen = true;
	input.heldItem = 12;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::HeldItem, "but a held item stays on the mouse");
	input = {};
	input.waiting = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Waiting, "so does the map while a route is on its way");
	input.mapPlotting = input.overPlotEnd = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Waiting, "where a click does nothing either");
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
	input.heldOnMap = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::HeldItem, "but that of the map's own inventories");
	input.mapPlotting = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::HeldItem, "wherever the mouse is");
	input.waiting = true;
	Check(ChooseFullEngineCoopClientCursor(input) == Cursor::Waiting, "until an order waits for its answer");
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
		Check(hover.update(8, 6453, 9001, true) && hover.handOver(8, 6453) && !hover.update(8, 6454, 9002),
			"over a table or an open container the hand shows at once, over the floor next to it not");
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
		seen.goalReached = true;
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
		Check(!walk.update(seen, 5100) && !walk.update(seen, 15099) && walk.armed(),
			"a merc stopped short of the pool waits");
		Check(!walk.update(seen, 15100) && !walk.armed(), "and gives up after ten seconds");
		walk = walking(51);
		seen = seenAt(6450);
		seen.goalReached = true;
		Check(!walk.update(seen, 5100) && walk.update(seen, 5600), "beside a table he reaches what lies on it");
		walk.arm(7, merc, 6451, 0);
		Check(!walk.armed(), "no command, no walk");
		walk.arm(7, TacticalEntityId{}, 6451, 50);
		Check(!walk.armed(), "no merc, no walk");
	}
	// The item in hand: the click, stock's box, the walk there and the click
	// once more, with the box's answer, once the merc stands still.
	{
		using Use = FullEngineCoopClientHandItemOrder;
		using Step = Use::Step;
		using Question = HandItemQuestion;
		const TacticalEntityId merc{3, 9};
		Use::Order bomb;
		bomb.grid = 6451;
		bomb.item = 260;
		const auto seenAt = [&](std::int32_t grid) {
			Use::Seen seen;
			seen.world = 7;
			seen.selected = merc;
			seen.mercPresent = true;
			seen.mercGrid = grid;
			seen.columns = 160;
			seen.handItem = 260;
			seen.settled = true;
			return seen;
		};
		Use use;
		use.arm(7, merc, 6448, false, bomb, 41);
		Check(use.armed() && use.command() == 41 && use.question() == Question::None, "a click arms the order");
		auto seen = seenAt(6448);
		seen.outstanding = 41;
		seen.order = Use::Answer::Queued;
		Check(use.update(seen, 0) == Step::Nothing && use.armed() && !use.walking(), "Queued is not the answer yet");
		seen.outstanding = 0;
		seen.order = Use::Answer::Refused;
		seen.asked = Question::Timer;
		Check(use.update(seen, 10) == Step::Ask && use.question() == Question::Timer, "the authority's question opens stock's box");
		Check(use.update(seen, 20) == Step::Nothing && use.question() == Question::Timer, "once, and it stays up");
		Check(!use.answered(5) && !use.answered(0) && use.answered(3) && use.order().question == Question::Timer &&
			use.order().answer == 3 && use.order().grid == 6451, "one of its buttons goes with the order");
		use.arm(7, merc, 6448, false, use.order(), 42);
		Check(use.armed() && use.question() == Question::None && use.order().answer == 3, "the order with the answer is a new one");
		Use twice = use;
		Check(twice.update(seen, 30) == Step::Nothing && !twice.armed(), "the same question again is a refusal, not a circle");
		seen.asked = Question::None;
		seen.order = Use::Answer::Applied;
		Check(use.update(seen, 30) == Step::Nothing && use.walking(), "applied: they are on their way or at work");
		seen = seenAt(6449);
		seen.settled = false;
		Check(use.update(seen, 100) == Step::Nothing && use.update(seen, 1700) == Step::Nothing, "somebody on the way waits");
		seen = seenAt(6450);
		Check(use.update(seen, 2000) == Step::Nothing && use.update(seen, 2499) == Step::Nothing &&
			use.update(seen, 2500) == Step::Send && use.order().answer == 3, "beside the tile, still for a moment: the order again");
		Use stuck = use;
		Check(stuck.refused(2500) && stuck.refused(3000) && !stuck.refused(3500) && !stuck.armed(),
			"three times refused by the core is the end, and the player hears of it");
		Check(use.refused(2500) && use.update(seen, 2999) == Step::Nothing && use.update(seen, 3000) == Step::Send,
			"a send the core refused is retried");
		use.arm(7, merc, 6450, false, use.order(), 43);
		seen.order = Use::Answer::Applied;
		(void)use.update(seen, 3010);
		seen.order = Use::Answer::None;
		Check(use.update(seen, 3020) == Step::Nothing && use.update(seen, 4519) == Step::Nothing && use.armed() &&
			use.update(seen, 4520) == Step::Nothing && !use.armed(), "applied without a walk was the work itself: the end");
		const auto walking = [&] {
			Use there;
			there.arm(7, merc, 6448, false, bomb, 50);
			auto applied = seenAt(6448);
			applied.order = Use::Answer::Applied;
			(void)there.update(applied, 5000);
			return there;
		};
		use = walking();
		seen = seenAt(6440);
		Check(use.update(seen, 5100) == Step::Nothing && use.update(seen, 15099) == Step::Nothing && use.armed() &&
			use.update(seen, 15100) == Step::Stopped && !use.armed(), "stopped far from it: no order, and a word after ten seconds");
		use = walking();
		seen = seenAt(6449);
		seen.fighting = true;
		Check(use.update(seen, 5100) == Step::Nothing && !use.armed(), "a fight that breaks out on the way ends it");
		use = walking();
		seen = seenAt(6449);
		seen.handItem = 261;
		Check(use.update(seen, 5100) == Step::Nothing && !use.armed(), "another item in the hand ends it");
		use = walking();
		seen = seenAt(6449);
		seen.outstanding = 51;
		Check(use.update(seen, 5100) == Step::Nothing && !use.armed(), "another order of the player ends it");
		use = walking();
		seen = seenAt(6449);
		seen.selected = TacticalEntityId{4, 1};
		Check(use.update(seen, 5100) == Step::Nothing && !use.armed(), "another selection ends it");
		use = walking();
		seen = seenAt(6449);
		seen.world = 8;
		Check(use.update(seen, 5100) == Step::Nothing && !use.armed(), "another world ends it");
		// Never more than three orders for one click.
		use = walking();
		unsigned sent = 0;
		std::uint64_t now = 6000;
		for (std::int32_t grid = 6449; grid < 6453 && use.armed(); ++grid)
		{
			seen = seenAt(grid);
			(void)use.update(seen, now);
			if (use.update(seen, now + 500) != Step::Send) break;
			++sent;
			use.arm(7, merc, grid, false, use.order(), 60 + sent);
			seen.order = Use::Answer::Applied;
			(void)use.update(seen, now + 510);
			now += 1000;
		}
		Check(sent == 2, "the click, the arrival and one short stop more");
		Check(!use.armed(), "a third stop ends it");
		use.arm(7, merc, 6448, false, Use::Order{}, 70);
		Check(!use.armed(), "no tile and no item, no order");
		use.arm(7, merc, 6448, false, bomb, 0);
		Check(!use.armed(), "nothing sent, nothing to follow");
	}
	// The boxes themselves, where DoMessageBox puts their buttons.
	{
		using Question = HandItemQuestion;
		const auto label = [](Question question, std::size_t button, const wchar_t* text) {
			const auto made = FullEngineCoopClientHandItemBoxLabel(question, button);
			std::size_t at = 0;
			while (text[at] != 0 && made[at] == text[at]) ++at;
			return text[at] == 0 && made[at] == 0;
		};
		Check(label(Question::Timer, 0, L"1") && label(Question::RemoteFrequency, 3, L"4") && label(Question::Timer, 4, L"") &&
			label(Question::TriggerFrequency, 4, L"A") && label(Question::TriggerFrequency, 7, L"D") &&
			label(Question::TripwireNetwork, 0, L"1-A") && label(Question::TimerAndDefuse, 15, L"4-D") &&
			label(Question::CorpseUse, 0, L""), "stock's texts on a bomb's buttons");
		Check(FullEngineCoopClientHandItemBoxKey(Question::Timer, '3') == 3 &&
			FullEngineCoopClientHandItemBoxKey(Question::Timer, 'a') == 0 &&
			FullEngineCoopClientHandItemBoxKey(Question::TriggerFrequency, 'a') == 5 &&
			FullEngineCoopClientHandItemBoxKey(Question::TriggerFrequency, 'D') == 8 &&
			FullEngineCoopClientHandItemBoxKey(Question::TripwireNetwork, '1') == 0 &&
			FullEngineCoopClientHandItemBoxKey(Question::CorpseUse, '1') == 0, "a key answers with the button that carries it");
		bool apart = true, inside = true;
		for (const Question question : {Question::CorpseUse, Question::Timer, Question::TriggerFrequency,
			Question::TripwireNetwork})
		{
			const std::int32_t width = 300, height = 60 + FullEngineCoopClientHandItemBoxExtraHeight(question);
			const std::int32_t wide = question == Question::CorpseUse ? 115 : 31;
			for (std::size_t one = 0; one < HandItemQuestionButtons(question); ++one)
			{
				const auto place = FullEngineCoopClientHandItemBoxButtonPlace(question, one, width, height);
				inside = inside && place.x >= 0 && place.y >= 0 && place.x + wide <= width && place.y + 18 <= height;
				for (std::size_t two = 0; two < one; ++two)
				{
					const auto other = FullEngineCoopClientHandItemBoxButtonPlace(question, two, width, height);
					apart = apart && (place.x >= other.x + wide || other.x >= place.x + wide ||
						place.y >= other.y + 18 || other.y >= place.y + 18);
				}
			}
		}
		Check(inside && apart, "every button lies in its box and none on another");
	}
	// Slice 10: the walk to a patient the medic does not stand beside, then the
	// aid itself once the medic stands still beside the patient, settled.
	{
		using Walk = FullEngineCoopClientAidWalk;
		const TacticalEntityId medic{3, 9}, patient{5, 2};
		const auto seenAt = [&](std::int32_t grid, bool beside) {
			Walk::Seen seen;
			seen.world = 7;
			seen.selected = medic;
			seen.medicPresent = true;
			seen.medicGrid = grid;
			seen.patientInNeed = true;
			seen.besidePatient = beside;
			seen.settled = beside;
			return seen;
		};
		Walk walk;
		walk.arm(7, medic, patient, 41);
		Check(walk.armed() && !walk.walking() && walk.command() == 41 && walk.medic() == medic &&
			walk.patient() == patient, "a click on a far patient arms the walk");
		auto seen = seenAt(6133, false);
		seen.outstanding = 41;
		seen.walk = Walk::Answer::Queued;
		Check(!walk.update(seen, 0) && walk.armed() && !walk.walking(), "Queued is not the walk's answer yet");
		seen.walk = Walk::Answer::Applied;
		Check(!walk.update(seen, 10) && walk.walking(), "the applied walk starts the wait for the medic's arrival");
		seen.walk = Walk::Answer::None;
		Check(!walk.update(seen, 20) && walk.armed(), "the walk's own command still outstanding is no other order");
		seen = seenAt(6292, false);
		Check(!walk.update(seen, 100) && !walk.update(seen, 599), "a medic on the way waits");
		seen = seenAt(6451, true);
		Check(!walk.update(seen, 700) && !walk.update(seen, 1199), "beside the patient the medic stands still first");
		Check(walk.update(seen, 1200), "then the aid goes");
		walk.sent(false, 1200);
		Check(walk.armed() && !walk.update(seen, 1699) && walk.update(seen, 1700), "a send the core refused is retried");
		walk.sent(false, 1700);
		Check(walk.update(seen, 2200), "a second time");
		walk.sent(false, 2200);
		Check(!walk.armed(), "and the third refusal ends it");
		walk.arm(7, medic, patient, 42);
		seen.walk = Walk::Answer::Applied;
		(void)walk.update(seen, 3000);
		seen.walk = Walk::Answer::None;
		(void)walk.update(seen, 3010);
		Check(walk.update(seen, 3510), "a medic already beside the patient begins after the moment");
		walk.sent(true, 3510);
		Check(!walk.armed(), "an aid the core took ends the walk");
		walk.arm(7, medic, patient, 43);
		seen = seenAt(6133, false);
		seen.walk = Walk::Answer::Refused;
		Check(!walk.update(seen, 4000) && !walk.armed(), "a refused walk ends it");
		const auto walking = [&](std::uint64_t command) {
			Walk armed;
			armed.arm(7, medic, patient, command);
			auto applied = seenAt(6133, false);
			applied.walk = Walk::Answer::Applied;
			(void)armed.update(applied, 5000);
			return armed;
		};
		// Beside someone lying down the click may begin the aid at once.
		walk = walking(51);
		seen = seenAt(6133, true);
		seen.treating = true;
		Check(!walk.update(seen, 5100) && !walk.armed(), "an aid that began ends the wait");
		walk = walking(44);
		seen = seenAt(6133, false);
		seen.outstanding = 45;
		Check(!walk.update(seen, 5100) && !walk.armed(), "another command the owner sends ends it");
		walk = walking(46);
		seen = seenAt(6133, false);
		seen.selected = TacticalEntityId{4, 1};
		Check(!walk.update(seen, 5100) && !walk.armed(), "another selection ends it");
		walk = walking(47);
		seen = seenAt(6133, false);
		seen.world = 8;
		Check(!walk.update(seen, 5100) && !walk.armed(), "another world ends it");
		walk = walking(48);
		seen = seenAt(6133, false);
		seen.medicPresent = false;
		Check(!walk.update(seen, 5100) && !walk.armed(), "a medic gone or down ends it");
		walk = walking(49);
		seen = seenAt(6133, false);
		seen.patientInNeed = false;
		Check(!walk.update(seen, 5100) && !walk.armed(), "a patient gone or no longer in need ends it");
		walk = walking(50);
		seen = seenAt(6292, false);
		Check(!walk.update(seen, 5100) && !walk.update(seen, 15099) && walk.armed(),
			"a medic stopped short of the patient waits");
		Check(!walk.update(seen, 15100) && !walk.armed(), "and gives up after ten seconds");
		walk = walking(55);
		seen = seenAt(6292, false);
		seen.settled = true;
		Check(!walk.update(seen, 5100) && !walk.update(seen, 15099) && walk.armed(),
			"a medic standing settled short of the patient waits too");
		Check(!walk.update(seen, 15100) && !walk.armed(), "and gives up after ten seconds as well");
		// A merc's tile changes halfway into its last step: beside the patient,
		// the walk still under way is not yet the moment.
		walk = walking(53);
		seen = seenAt(6451, true);
		seen.settled = false;
		Check(!walk.update(seen, 5100) && !walk.update(seen, 5600) && !walk.update(seen, 6000) && walk.armed(),
			"beside the patient, a walk not yet ended waits");
		seen.settled = true;
		Check(walk.update(seen, 6010), "then the aid goes once both stand settled");
		walk = walking(54);
		seen = seenAt(6451, true);
		seen.settled = false;
		Check(!walk.update(seen, 5100) && !walk.update(seen, 15099) && walk.armed(), "a pose that never settles waits");
		Check(!walk.update(seen, 15100) && !walk.armed(), "and gives up after ten seconds too");
		walk.arm(7, medic, patient, 0);
		Check(!walk.armed(), "no command, no walk");
		walk.arm(7, TacticalEntityId{}, patient, 51);
		Check(!walk.armed(), "no medic, no walk");
		walk.arm(7, medic, medic, 52);
		Check(!walk.armed(), "self-aid never walks");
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

	{
		// Stock's cursor decorations (slice 8): the AP number and the chance
		// bar, from the authority's previews.
		using Decorator = FullEngineCoopClientCursorDecorator;
		using Input = FullEngineCoopClientCursorDecorationInput;
		constexpr std::uint8_t White = FullEngineCoopClientCursorNumberWhite;
		constexpr std::uint8_t Dark = FullEngineCoopClientCursorNumberDark;
		Check(White == 208 && Dark == 141, "the number's colours are stock's FONT_MCOLOR_WHITE and FONT_NEARBLACK");
		const auto move = [](Cursor cursor, std::int16_t cost, std::int16_t points)
		{
			Input input;
			input.cursor = cursor;
			input.turnBasedCombat = true;
			input.movePriced = true;
			input.moveCost = cost;
			input.movePoints = points;
			return input;
		};
		const auto shot = [](std::int16_t cost, std::int16_t points, std::uint8_t chance)
		{
			Input input;
			input.cursor = Cursor::Target;
			input.turnBasedCombat = true;
			input.shotPriced = true;
			input.shotCost = cost;
			input.shotPoints = points;
			input.shotChanceCount = 1;
			input.shotChances[0] = chance;
			return input;
		};

		Decorator walk;
		const auto walked = walk.compose(move(Cursor::Walk, 16, 40), 1000);
		Check(walked.number && walked.value == 16 && !walked.centred && walked.x == 16 && walked.y == 14 &&
				!walked.invalid && walked.color == White && !walked.bar,
			"the walk cursor shows the move's cost in white on stock's point (16,14)");
		Decorator run;
		const auto ran = run.compose(move(Cursor::Run, 9, 40), 1000);
		Check(ran.number && ran.value == 9 && !ran.centred && ran.x == 16 && ran.y == 14,
			"the run cursor shows its cost on the same point");
		// Stock's cursor of the moment has its own place for the number.
		Input placed = move(Cursor::Walk, 16, 40);
		placed.placed = true;
		placed.placedCentred = true;
		const auto centred = walk.compose(placed, 1000);
		placed.placedCentred = false;
		placed.placedX = 16;
		placed.placedY = 9;
		const auto low = walk.compose(placed, 1000);
		Check(centred.number && centred.centred && low.number && !low.centred && low.x == 16 && low.y == 9,
			"the number stands where stock's cursor of the moment has it");
		// A door, a pile, a talk or a blow: the server's price for it.
		Input door = move(Cursor::Door, 16, 40);
		door.movePriced = false;
		door.pointerPriced = true;
		door.pointerCost = 21;
		door.pointerPoints = 20;
		const auto priced = walk.compose(door, 1000);
		door.turnBasedCombat = false;
		Check(priced.number && priced.value == 21 && priced.invalid && !walk.compose(door, 1000).number,
			"another action shows its own price, in a turn only");
		// The look round over the tile the merc faces: stock flashes whatever it costs.
		Decorator looks;
		Input look = move(Cursor::Look, 16, 40);
		look.movePriced = false;
		look.pointerPriced = true;
		look.pointerCost = 0;
		look.pointerPoints = 20;
		Check(!looks.compose(look, 1000).invalid, "a price the merc can pay stands still");
		look.pointerPossible = false;
		Check(looks.compose(look, 1000).number && looks.compose(look, 1000).invalid, "one that buys nothing flashes");

		Decorator realTime;
		Input realWalk = move(Cursor::Walk, 16, 40);
		realWalk.turnBasedCombat = false;
		Input realShot = shot(20, 40, 63);
		realShot.turnBasedCombat = false;
		const auto realShown = realTime.compose(realShot, 1000);
		Check(!realTime.compose(realWalk, 1000).number && !realShown.number && realShown.bar,
			"in real time no cursor shows a number, but the locked target keeps its bar");

		Decorator unpriced;
		Input noMove = move(Cursor::Walk, 16, 40);
		noMove.movePriced = false;
		Input noShot = shot(20, 40, 63);
		noShot.shotPriced = false;
		const auto noShotShown = unpriced.compose(noShot, 1000);
		Check(!unpriced.compose(noMove, 1000).number && !noShotShown.number && !noShotShown.bar,
			"without a preview for exactly this tile or shot, nothing is shown");

		// Stock's flash: white for CURSORFLASH (150 ms), then near-black for
		// INVALID_AP_HOLD (500 ms), round again.
		Decorator flash;
		bool flashes = true;
		const std::pair<std::uint64_t, std::uint8_t> flashSteps[] = {
			{0, White}, {149, White}, {150, Dark}, {649, Dark}, {650, White}, {799, White}, {800, Dark}};
		for (const auto& [elapsed, color] : flashSteps)
		{
			const auto shown = flash.compose(move(Cursor::Walk, 50, 40), 5000 + elapsed);
			flashes = flashes && shown.number && shown.invalid && shown.flashMs == elapsed && shown.color == color;
		}
		Check(flashes, "a move the merc cannot afford flashes white 150 ms, near-black 500 ms");

		Decorator phase;
		(void)phase.compose(move(Cursor::Walk, 50, 40), 1000);
		for (std::uint64_t frame = 0; frame < 10; ++frame)
			(void)phase.compose(move(Cursor::Normal, 50, 40), 1020 + frame * 20);
		const auto resumed = phase.compose(move(Cursor::Walk, 50, 40), 1400);
		(void)phase.compose(move(Cursor::Walk, 10, 40), 1450);
		const auto restarted = phase.compose(move(Cursor::Walk, 50, 40), 1500);
		Check(resumed.flashMs == 400 && resumed.color == Dark && restarted.flashMs == 0 && restarted.color == White,
			"frames without a number keep the flash's phase; an affordable number restarts it");

		Decorator target;
		const auto aimed = target.compose(shot(20, 40, 63), 1000);
		const auto dear = target.compose(shot(50, 40, 63), 1020);
		Check(aimed.number && aimed.centred && aimed.value == 20 && !aimed.invalid && aimed.color == White &&
				dear.number && dear.invalid && dear.color == White && dear.flashMs == 0,
			"the locked target shows the shot's cost centred, flashing when the merc cannot afford it");

		// Stock's gbCtH[0] = (gbCtH[0] + chance) / 2, every frame.
		Decorator rising;
		bool rose = true;
		for (const std::uint8_t expected : {31, 47, 55, 59, 61, 62, 62})
		{
			const auto shown = rising.compose(shot(20, 40, 63), 1000);
			rose = rose && shown.bar && shown.chance == 63 && shown.shown == expected;
		}
		Decorator falling;
		for (int frame = 0; frame < 12; ++frame) (void)falling.compose(shot(20, 40, 100), 1000);
		bool fell = falling.compose(shot(20, 40, 100), 1000).shown == 99;
		for (const std::uint8_t expected : {81, 72, 67, 65, 64, 63})
			fell = fell && falling.compose(shot(20, 40, 63), 1000).shown == expected;
		Check(rose && fell, "the bar slides toward the chance as stock's smoothing does");

		Decorator hidden;
		(void)hidden.compose(shot(20, 40, 63), 1000);
		Input optionOff = shot(20, 40, 63);
		optionOff.chanceCursorOption = false;
		Input burst = shot(20, 40, 63);
		burst.singleShot = false;
		burst.shotChanceCount = 0;       // stock's plain burst cursor has no bar
		const auto offShown = hidden.compose(optionOff, 1000);
		const auto burstShown = hidden.compose(burst, 1000);
		const auto back = hidden.compose(shot(20, 40, 63), 1000);
		Check(!offShown.bar && offShown.number && !burstShown.bar && burstShown.number && back.shown == 47,
			"no bar with the option off or without a chance; the smoothed value waits meanwhile");

		// Stock's bars of a burst, one a round, and of full auto, the first and
		// the last round; each slides by itself.
		Decorator bars;
		Input three = shot(20, 40, 63);
		three.singleShot = false;
		three.shotChanceCount = 3;
		three.shotChances = {60, 40, 20};
		const auto firstBars = bars.compose(three, 1000);
		const auto secondBars = bars.compose(three, 1000);
		Check(firstBars.bar && firstBars.barCount == 3 && firstBars.bars[0] == 30 && firstBars.bars[1] == 20 &&
				firstBars.bars[2] == 10 && firstBars.bars[3] == 0 && firstBars.shown == 30 && firstBars.chance == 60 &&
				secondBars.bars[0] == 45 && secondBars.bars[1] == 30 && secondBars.bars[2] == 15 && !firstBars.rounds,
			"a burst has a bar for every round and no count");

		Decorator automatic;
		Input full = shot(24, 40, 63);
		full.singleShot = false;
		full.fullAuto = true;
		full.shotChanceCount = 2;
		full.shotChances = {63, 20};
		full.shotRounds = 11;
		full.shotLoaded = 28;
		const auto counted = automatic.compose(full, 1000);
		full.shotLastStep = true;
		full.shotChanceCount = 0;
		const auto lastCount = automatic.compose(full, 1000);
		full.shotChanceCount = 2;
		full.shotSpread = true;
		const auto drawn = automatic.compose(full, 1000);
		full.shotSpread = false;
		full.turnBasedCombat = false;
		const auto calm = automatic.compose(full, 1000);
		Check(counted.rounds && counted.roundsValue == 11 && !counted.roundsLast && !counted.loaded &&
				counted.barCount == 2 && lastCount.rounds && lastCount.roundsLast && lastCount.loaded &&
				lastCount.loadedValue == 28 && !lastCount.bar,
			"full auto counts its rounds beside two bars, or with the loaded ones below, in orange at the last step");
		Check(drawn.rounds && !drawn.bar && drawn.number && !calm.rounds && calm.bar,
			"a spread shows its count and no chance; out of combat stock counts nothing");

		Decorator parts;
		Input head = shot(20, 40, 63);
		head.bodyPart = true;
		const auto single = parts.compose(head, 1000);
		head.singleShot = false;
		head.shotChanceCount = 0;
		const auto plainBurst = parts.compose(head, 1000);
		head.shotChanceCount = 3;
		const auto barredBurst = parts.compose(head, 1000);
		head.shotSpread = true;
		const auto spreadPart = parts.compose(head, 1000);
		Input blow = shot(9, 40, 0);
		blow.cursor = Cursor::Knife;
		blow.shotChanceCount = 0;
		blow.bodyPart = true;
		const auto stab = parts.compose(blow, 1000);
		blow.turnBasedCombat = false;
		Check(single.bodyPart && !plainBurst.bodyPart && barredBurst.bodyPart && !spreadPart.bodyPart &&
				!parts.compose(shot(20, 40, 63), 1000).bodyPart,
			"the aimed body part is named for a single shot, for more rounds only beside their bars");
		Check(stab.number && stab.value == 9 && stab.centred && stab.bodyPart && !stab.bar &&
				!parts.compose(blow, 1000).number,
			"a blow shows its cost and the body part, and no chance");

		bool othersBare = true;
		for (std::uint8_t value = 0; value <= static_cast<std::uint8_t>(Cursor::AidActive); ++value)
		{
			const auto cursor = static_cast<Cursor>(value);
			if (cursor == Cursor::Walk || cursor == Cursor::Run || cursor == Cursor::Target ||
				cursor == Cursor::Punch || cursor == Cursor::Knife || cursor == Cursor::AidActive) continue;
			Decorator other;
			Input both = shot(20, 40, 63);
			both.cursor = cursor;
			both.movePriced = true;
			both.moveCost = 16;
			both.movePoints = 40;
			both.aidPriced = true;
			both.aidCost = 12;
			both.aidPoints = 40;
			const auto shown = other.compose(both, 1000);
			othersBare = othersBare && !shown.number && !shown.bar;
		}
		Check(othersBare, "every other cursor shows no number and no bar, even with previews ready");

		// Slice 10: stock's red cross over a merc centres the first-aid number
		// (HandleUIMovementCursor, MOVEUI_TARGET_MERCSFORAID), in turn-based
		// combat only, flashing when the whole number is more than the medic has.
		const auto aid = [](Cursor cursor, std::int16_t cost, std::int16_t points)
		{
			Input value;
			value.cursor = cursor;
			value.turnBasedCombat = true;
			value.aidPriced = true;
			value.aidCost = cost;
			value.aidPoints = points;
			return value;
		};
		Decorator aidShown;
		const auto treat = aidShown.compose(aid(Cursor::AidActive, 12, 40), 1000);
		const auto aidExact = aidShown.compose(aid(Cursor::AidActive, 40, 40), 1000);
		const auto aidDear = aidShown.compose(aid(Cursor::AidActive, 41, 40), 1000);
		Check(treat.number && treat.value == 12 && treat.centred && !treat.invalid && !treat.bar &&
				aidExact.number && !aidExact.invalid && aidDear.number && aidDear.invalid && aidDear.value == 41,
			"the red cross over a merc centres stock's first-aid number and flags it past the medic's points");
		Decorator aidHidden;
		Input aidRealTime = aid(Cursor::AidActive, 12, 40);
		aidRealTime.turnBasedCombat = false;
		Input aidUnpriced = aid(Cursor::AidActive, 12, 40);
		aidUnpriced.aidPriced = false;
		Check(!aidHidden.compose(aid(Cursor::Aid, 12, 40), 1000).number &&
				!aidHidden.compose(aidRealTime, 1000).number && !aidHidden.compose(aidUnpriced, 1000).number,
			"no number for the cross over nobody, in real time, or without stock's tile beside exactly this patient");

		// The item in hand is priced the same way, only over something to use it on.
		const auto hand = [](Cursor cursor, std::int16_t cost, std::int16_t points)
		{
			Input value;
			value.cursor = cursor;
			value.turnBasedCombat = true;
			value.handPriced = true;
			value.handCost = cost;
			value.handPoints = points;
			return value;
		};
		Decorator handShown;
		const auto cut = handShown.compose(hand(Cursor::HandItem, 14, 40), 1000);
		const auto dearCut = handShown.compose(hand(Cursor::HandItem, 41, 40), 1000);
		Input calmCut = hand(Cursor::HandItem, 14, 40);
		calmCut.turnBasedCombat = false;
		Input unpricedCut = hand(Cursor::HandItem, 14, 40);
		unpricedCut.handPriced = false;
		Check(cut.number && cut.value == 14 && cut.centred && !cut.invalid && !cut.bar && dearCut.invalid &&
				!handShown.compose(calmCut, 1000).number && !handShown.compose(unpricedCut, 1000).number &&
				!handShown.compose(hand(Cursor::HandItemIdle, 14, 40), 1000).number,
			"the item in hand shows its price in the middle, in turn-based combat over something to use it on");

		// Stock's click refusals in stock's order: the authority's answer for
		// exactly this medic and patient, else what the snapshot shows.
		using Refusal = FullEngineCoopClientFirstAidRefusal;
		const auto click = [](bool answered, std::uint8_t code, bool robot, std::int16_t life, std::int16_t maximum,
			std::int16_t bleeding)
		{
			FullEngineCoopClientFirstAidClick value;
			value.answered = answered;
			value.answeredRefusal = code;
			value.vehicleOrRobot = robot;
			value.life = life;
			value.maximumLife = maximum;
			value.bleeding = bleeding;
			return ChooseFullEngineCoopClientFirstAidRefusal(value);
		};
		Check(click(false, 0, true, 40, 80, 0) == Refusal::CannotTreat &&
				click(false, 0, false, 40, 80, 0) == Refusal::NeedsRest &&
				click(false, 0, false, 10, 80, 0) == Refusal::NeedsRest &&
				click(false, 0, false, 80, 80, 0) == Refusal::NoNeed &&
				click(false, 0, false, 10, 10, 0) == Refusal::None &&
				click(false, 0, false, 40, 80, 3) == Refusal::None,
			"before an answer: the vehicle or robot first, then no bleeding below full life, then at full life");
		Check(click(true, 2, false, 40, 80, 3) == Refusal::NoMedicalSkill &&
				click(true, 6, false, 40, 80, 3) == Refusal::TooFewPoints &&
				click(true, 5, false, 40, 80, 3) == Refusal::NoWay &&
				click(true, 0, true, 40, 80, 0) == Refusal::None &&
				click(true, 7, false, 80, 80, 0) == Refusal::NoNeed,
			"the authority's answer decides, an unknown one falls back to the snapshot");
		Check(FullEngineCoopClientFirstAidRefusalName(Refusal::CannotTreat) == FullEngineCoopClientFirstAidLineName::Patient &&
				FullEngineCoopClientFirstAidRefusalName(Refusal::NoMedicalSkill) == FullEngineCoopClientFirstAidLineName::Medic &&
				FullEngineCoopClientFirstAidRefusalName(Refusal::NeedsRest) == FullEngineCoopClientFirstAidLineName::Patient &&
				FullEngineCoopClientFirstAidRefusalName(Refusal::NoNeed) == FullEngineCoopClientFirstAidLineName::Patient &&
				FullEngineCoopClientFirstAidRefusalName(Refusal::TooFewPoints) == FullEngineCoopClientFirstAidLineName::None &&
				FullEngineCoopClientFirstAidRefusalName(Refusal::NoWay) == FullEngineCoopClientFirstAidLineName::None,
			"stock's lines name the patient, the medic for its skill, and nobody for points");
		Check(FullEngineCoopClientFirstAidPatientInNeed(40, 80, 3) && FullEngineCoopClientFirstAidPatientInNeed(10, 10, 0) &&
				!FullEngineCoopClientFirstAidPatientInNeed(10, 80, 0) && !FullEngineCoopClientFirstAidPatientInNeed(80, 80, 0),
			"first aid is for who bleeds, or a frail merc at full life, as stock's click lets through");

		Decorator reset;
		(void)reset.compose(shot(20, 40, 63), 1000);
		(void)reset.compose(move(Cursor::Walk, 50, 40), 1000);
		reset.reset();
		const auto freshMove = reset.compose(move(Cursor::Walk, 50, 40), 3500);
		const auto fresh = reset.compose(shot(20, 40, 63), 3600);
		Check(fresh.shown == 31 && freshMove.flashMs == 0, "a reset forgets the smoothed chance and the flash");

		// Stock's bar on the 35 x 35 target cursor (hotspot 17,17).
		const auto geometry = CursorStateModel::ComputeChanceBarGeometry(17, 17, 35, 35, false, 0);
		Check(geometry.left == 0 && geometry.right == 34 && geometry.top == 0 && geometry.interiorPixels == 33 &&
				CursorStateModel::ChanceBarFillPixels(33, 62) == 20 &&
				CursorStateModel::ChanceBarFillPixels(33, 63) == 21,
			"the target cursor's bar spans 33 pixels from the box's corner, one per 3 percent");
	}

	if (failures == 0) std::puts("co-op client cursor policy: all checks passed");
	return failures == 0 ? 0 : 1;
}
