#include <Ja2/FullEngineCoopClientController.h>
#include <Ja2/FullEngineCoopClientItemLists.h>
#include <Ja2/FullEngineCoopClientMoneyBox.h>
#include <Ja2/FullEngineCoopClientCommandTranslator.h>
#include <Ja2/FullEngineCoopClientOrderRefusal.h>
#include <Ja2/FullEngineCoopClientPresentationControlFeedback.h>

#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>

#include <array>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace
{
int Failures = 0;

#define CHECK(condition, message) do { \
	if (!(condition)) { \
		std::printf("FAIL: %s\n", message); \
		++Failures; \
	} \
} while (false)

TacticalActorSnapshot Actor(std::uint16_t slot, std::int32_t grid,
	TacticalStance stance = TacticalStance::Standing)
{
	TacticalActorSnapshot actor;
	actor.id = TacticalEntityId{slot, 1};
	actor.team = slot >= 3 ? 1 : 0;
	actor.profile = slot;
	actor.grid = grid;
	actor.direction = 2;
	actor.stance = stance;
	actor.actionPoints = 20;
	actor.life = 80;
	actor.maximumLife = 90;
	actor.breath = 70;
	actor.maximumBreath = 100;
	actor.active = true;
	actor.inSector = true;
	actor.hostileToPlayerTeam = slot >= 3;
	return actor;
}

TacticalTurnSnapshot Turn(std::uint8_t activeTeam,
	bool commandsBlocked = false,
	TacticalInterruptPhase interruptPhase = TacticalInterruptPhase::None,
	std::uint64_t interruptSerial = 0)
{
	TacticalTurnSnapshot turn;
	turn.turnBased = true;
	turn.inCombat = true;
	turn.activeTeam = activeTeam;
	turn.serial = 7;
	turn.interruptPhase = interruptPhase;
	turn.interruptSerial = interruptSerial;
	turn.commandsBlocked = commandsBlocked;
	return turn;
}

TacticalWorldSnapshot Snapshot(bool loaded = true,
	std::uint8_t activeTeam = 0,
	std::vector<TacticalDoorSnapshot> doors = {},
	std::uint64_t epoch = 11,
	bool commandsBlocked = false,
	TacticalInterruptPhase interruptPhase = TacticalInterruptPhase::None,
	std::uint64_t interruptSerial = 0,
	bool firstInterruptEligible = false,
	bool secondInterruptEligible = false)
{
	std::vector<TacticalActorSnapshot> actors{
		Actor(1, 1001), Actor(2, 1002, TacticalStance::Crouched),
		Actor(3, 1200), Actor(4, 1201)};
	actors[0].interruptActionEligible = firstInterruptEligible;
	actors[1].interruptActionEligible = secondInterruptEligible;
	TacticalWorldSnapshot snapshot;
	CHECK(TacticalWorldSnapshot::create(epoch,
		TacticalWorldDimensions{160, 160},
		TacticalSectorSnapshot{9, 2, 0, loaded,
			loaded ? TacticalMapAssetKey{{"A9.dat"}} : TacticalMapAssetKey{}},
		Turn(activeTeam, commandsBlocked, interruptPhase, interruptSerial),
		std::move(actors), std::move(doors), snapshot) ==
			TacticalSnapshotCreateError::None,
		"controller fixture snapshot is valid");
	return snapshot;
}

TacticalWorldSnapshot RelativeMoveSnapshot(TacticalActorSnapshot actor,
	TacticalWorldDimensions dimensions = TacticalWorldDimensions{5, 5},
	std::uint8_t activeTeam = 0, bool loaded = true,
	bool turnBased = true, bool inCombat = true)
{
	std::vector<TacticalActorSnapshot> actors{actor};
	TacticalTurnSnapshot turn = Turn(activeTeam);
	turn.turnBased = turnBased;
	turn.inCombat = inCombat;
	TacticalWorldSnapshot snapshot;
	CHECK(TacticalWorldSnapshot::create(11, dimensions,
		TacticalSectorSnapshot{9, 2, 0, loaded},
		turn,
		std::move(actors), snapshot) == TacticalSnapshotCreateError::None,
		"relative-move fixture snapshot is valid");
	return snapshot;
}

FullEngineCoopClientControllerView View(
	const TacticalWorldSnapshot& snapshot,
	const std::array<TacticalEntityId, 3>& assigned,
	std::uint64_t outstanding = 0, bool resynchronizing = false)
{
	return FullEngineCoopClientControllerView{
		&snapshot, assigned.data(), assigned.size(), outstanding,
		resynchronizing};
}

void TestSelectionUsesOnlyAssignedPresentActors()
{
	const TacticalWorldSnapshot snapshot = Snapshot();
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{2, 1},
		TacticalEntityId{5, 1}};
	const FullEngineCoopClientControllerView view = View(snapshot, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	CHECK(controller.ready(view) &&
		controller.selectedActor() == (TacticalEntityId{1, 1}),
		"first assigned present actor is selected");
	CHECK(controller.selectNext(view) &&
		controller.selectedActor() == (TacticalEntityId{2, 1}),
		"next selection advances across assigned present actors");
	CHECK(controller.selectNext(view) &&
		controller.selectedActor() == (TacticalEntityId{1, 1}),
		"selection skips an assigned actor absent from the replica");
	CHECK(controller.selectPrevious(view) &&
		controller.selectedActor() == (TacticalEntityId{2, 1}),
		"previous selection wraps over absent assignments");
}

// What the tactical panel is drawn from while `controller` is held: the
// player's mercs and the selected one, with no targeting mode.
bool PanelAccepts(const TacticalWorldSnapshot& snapshot, const FullEngineCoopClientController& controller)
{
	FullEngineCoopClientPresentationControlFeedbackInput input;
	input.currentWorldGeneration = snapshot.epoch();
	input.assignedActors[0] = TacticalEntityId{1, 1};
	input.assignedActors[1] = TacticalEntityId{2, 1};
	input.assignedActorCount = 2;
	input.selectedActor = controller.selectedActor();
	FullEngineCoopClientPresentationControlFeedbackPlan plan;
	return BuildFullEngineCoopClientPresentationControlFeedbackPlan(snapshot, input, plan);
}

void TestStandingDecisionClosesModesAndKeepsTheMerc()
{
	const TacticalWorldSnapshot snapshot = Snapshot();
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{2, 1},
		TacticalEntityId{5, 1}};
	const FullEngineCoopClientControllerView view = View(snapshot, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	CHECK(controller.selectNext(view) && controller.beginDestinationEntry(view) && controller.enteringDestination(),
		"a destination is being typed for the second merc");
	controller.hold(view);
	CHECK(controller.selectedActor() == (TacticalEntityId{2, 1}) && !controller.enteringDestination() &&
		!controller.targetingAttack() && !controller.selectingDoor() && !controller.selectingFirstAid() &&
		!controller.inventoryOpen(), "a standing decision ends the typing and keeps the second merc");
	CHECK(PanelAccepts(snapshot, controller), "the panel under the decision's box can be drawn");
	controller.hold(view);
	CHECK(controller.selectedActor() == (TacticalEntityId{2, 1}), "every later frame of the decision keeps the merc");
	// An empty view is for a screen with no tactical view. With one, it left
	// the panel undrawable: the view was rebuilt without end and the surrender
	// box never came.
	controller.synchronize(FullEngineCoopClientControllerView{});
	CHECK(!PanelAccepts(snapshot, controller), "the panel refuses a frame with nobody selected");
	controller.hold(FullEngineCoopClientControllerView{});
	CHECK(!controller.selectedActor().valid(), "without a tactical view a decision selects nobody");
	controller.hold(view);
	CHECK(controller.selectedActor() == (TacticalEntityId{1, 1}) && PanelAccepts(snapshot, controller),
		"a decision that meets a new view selects the player's first merc");
}

void TestExactActorSelectionValidatesIdentityAndModalState()
{
	const TacticalWorldSnapshot snapshot = Snapshot(true, 0,
		{TacticalDoorSnapshot{1000, 41, false}});
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{2, 1},
		TacticalEntityId{3, 1}};
	const FullEngineCoopClientControllerView view = View(snapshot, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(view);

	CHECK(controller.beginDestinationEntry(view) &&
		controller.appendDestinationDigit(4),
		"exact-selection fixture enters destination mode");
	controller.toggleReverse();
	CHECK(controller.selectActor(view, TacticalEntityId{1, 1}) &&
		controller.enteringDestination() && controller.reverse() &&
		std::string(controller.destinationText()) == "4",
		"reselecting the exact actor retains its local modal state");
	CHECK(controller.selectActor(view, TacticalEntityId{2, 1}) &&
		controller.selectedActor() == (TacticalEntityId{2, 1}) &&
		!controller.enteringDestination(),
		"changing to an exact assigned actor cancels destination state");

	CHECK(controller.beginDestinationEntry(view) &&
		controller.appendDestinationDigit(7),
		"invalid exact-selection fixture re-enters destination mode");
	CHECK(!controller.selectActor(view, TacticalEntityId{4, 1}) &&
		!controller.selectActor(view, TacticalEntityId{1, 2}) &&
		!controller.selectActor(view, TacticalEntityId{}) &&
		controller.selectedActor() == (TacticalEntityId{2, 1}) &&
		controller.enteringDestination() &&
		std::string(controller.destinationText()) == "7",
		"unassigned, stale, and invalid identities fail without changing selection or modal state");
	controller.cancelDestinationEntry();

	CHECK(controller.selectActor(view, TacticalEntityId{1, 1}) &&
		controller.beginAttackTargeting(view) &&
		controller.selectActor(view, TacticalEntityId{1, 1}) &&
		controller.targetingAttack(),
		"reselecting an actor retains attack targeting");
	CHECK(controller.selectActor(view, TacticalEntityId{2, 1}) &&
		!controller.targetingAttack(),
		"changing actor cancels attack targeting");

	CHECK(controller.selectActor(view, TacticalEntityId{1, 1}) &&
		controller.beginDoorSelection(view) &&
		controller.selectActor(view, TacticalEntityId{1, 1}) &&
		controller.selectingDoor(),
		"reselecting an actor retains exact door selection");
	CHECK(controller.selectActor(view, TacticalEntityId{2, 1}) &&
		!controller.selectingDoor(),
		"changing actor cancels exact door selection");

	const FullEngineCoopClientControllerView locked =
		View(snapshot, assigned, 44, true);
	CHECK(controller.selectActor(locked, TacticalEntityId{1, 1}) &&
		controller.selectedActor() == (TacticalEntityId{1, 1}) &&
		!controller.actionsEnabled(locked),
		"presentation selection remains available while authoritative actions are locked");
}

void TestNumericMoveEntryProducesOneTypedRequest()
{
	const TacticalWorldSnapshot snapshot = Snapshot();
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{2, 1},
		TacticalEntityId{3, 1}};
	const FullEngineCoopClientControllerView view = View(snapshot, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	CHECK(controller.beginDestinationEntry(view),
		"ready controller begins explicit destination entry");
	CHECK(controller.appendDestinationDigit(1) &&
		controller.appendDestinationDigit(2) &&
		controller.appendDestinationDigit(3) &&
		controller.appendDestinationDigit(4),
		"destination accepts bounded decimal digits");
	controller.toggleReverse();
	const FullEngineCoopClientIntentRequest request =
		controller.submitMove(view, 5);
	const auto* move = std::get_if<CoopSession::MoveTacticalIntent>(
		&request.payload);
	CHECK(request && request.actor == (TacticalEntityId{1, 1}) &&
		move != nullptr && move->destinationGrid == 1234 &&
		move->movementMode == 5 && move->reverse,
		"move entry emits actor-owned typed payload without local mutation");
	CHECK(!controller.enteringDestination(),
		"successful submission closes destination entry");
	CHECK(snapshot.find(TacticalEntityId{1, 1})->grid == 1001,
		"intent construction never speculates into the replica");
}

void TestDirectGridMoveIsBoundedPureAndAuthorityGated()
{
	const TacticalWorldSnapshot snapshot = Snapshot();
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{2, 1},
		TacticalEntityId{3, 1}};
	const FullEngineCoopClientControllerView view = View(snapshot, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	const FullEngineCoopClientController& readOnlyController = controller;

	const FullEngineCoopClientIntentRequest forward =
		readOnlyController.moveToGrid(view, 0, 65535);
	const auto* const forwardMove =
		std::get_if<CoopSession::MoveTacticalIntent>(&forward.payload);
	CHECK(forward && forward.actor == (TacticalEntityId{1, 1}) &&
		forwardMove != nullptr && forwardMove->destinationGrid == 0 &&
		forwardMove->movementMode == 65535 && !forwardMove->reverse,
		"direct movement accepts the first authority grid and preserves the full movement mode");
	const FullEngineCoopClientIntentRequest reverse =
		readOnlyController.moveToGrid(view, 25599, 5, true);
	const auto* const reverseMove =
		std::get_if<CoopSession::MoveTacticalIntent>(&reverse.payload);
	CHECK(reverse && reverse.actor == (TacticalEntityId{1, 1}) &&
		reverseMove != nullptr && reverseMove->destinationGrid == 25599 &&
		reverseMove->movementMode == 5 && reverseMove->reverse,
		"direct movement accepts the inclusive last grid and explicit reverse flag");
	CHECK(!readOnlyController.moveToGrid(view, -1, 0) &&
		!readOnlyController.moveToGrid(view, 25600, 0),
		"direct movement rejects both sides of the authority dimension bounds");
	// The exit menu's OK on an exit tile (11.26b): stock's exit walk.
	const FullEngineCoopClientIntentRequest exitWalk =
		readOnlyController.walkToExitGrid(view, 12562, 5);
	const auto* const exitMove =
		std::get_if<CoopSession::MoveTacticalIntent>(&exitWalk.payload);
	CHECK(exitWalk && exitWalk.actor == (TacticalEntityId{1, 1}) &&
		exitMove != nullptr && exitMove->destinationGrid == 12562 &&
		exitMove->movementMode == 5 && exitMove->exitGrid && !exitMove->reverse &&
		forwardMove != nullptr && !forwardMove->exitGrid,
		"the exit walk is a forward move on stock's exit-walk route; an ordinary move is not");
	CHECK(!readOnlyController.walkToExitGrid(view, -1, 5) &&
		!readOnlyController.walkToExitGrid(view, 25600, 5),
		"the exit walk keeps the authority dimension bounds");
	CHECK(snapshot.find(TacticalEntityId{1, 1})->grid == 1001 &&
		snapshot.find(TacticalEntityId{1, 1})->actionPoints == 20,
		"direct movement does not mutate the controller's committed replica");

	const FullEngineCoopClientControllerView outstanding =
		View(snapshot, assigned, 44);
	const FullEngineCoopClientControllerView resynchronizing =
		View(snapshot, assigned, 0, true);
	const TacticalWorldSnapshot enemyTurn = Snapshot(true, 1);
	const FullEngineCoopClientControllerView observing =
		View(enemyTurn, assigned);
	const TacticalWorldSnapshot commandsBlocked =
		Snapshot(true, 0, {}, 11, true);
	const FullEngineCoopClientControllerView blocked =
		View(commandsBlocked, assigned);
	CHECK(!readOnlyController.moveToGrid(outstanding, 1002, 0) &&
		!readOnlyController.moveToGrid(resynchronizing, 1002, 0) &&
		!readOnlyController.moveToGrid(observing, 1002, 0) &&
		!readOnlyController.moveToGrid(blocked, 1002, 0),
		"direct movement obeys outstanding, resync, turn, and replicated command gates");
	CHECK(!readOnlyController.walkToExitGrid(outstanding, 1002, 0) &&
		!readOnlyController.walkToExitGrid(resynchronizing, 1002, 0) &&
		!readOnlyController.walkToExitGrid(observing, 1002, 0) &&
		!readOnlyController.walkToExitGrid(blocked, 1002, 0),
		"the exit walk obeys the same gates as any move");

	TacticalActorSnapshot actor = Actor(1, 12);
	actor.actionPoints = 0;
	const TacticalWorldSnapshot noActionPoints =
		RelativeMoveSnapshot(actor);
	const std::array<TacticalEntityId, 3> oneAssigned{
		TacticalEntityId{1, 1}, TacticalEntityId{8, 1},
		TacticalEntityId{9, 1}};
	const FullEngineCoopClientControllerView noActionPointView =
		View(noActionPoints, oneAssigned);
	FullEngineCoopClientController noActionPointController;
	noActionPointController.synchronize(noActionPointView);
	CHECK(!noActionPointController.moveToGrid(
		noActionPointView, 13, 0),
		"turn-based direct movement requires positive replicated action points");
	const TacticalWorldSnapshot realTime = RelativeMoveSnapshot(
		actor, TacticalWorldDimensions{5, 5}, 0, true, false, false);
	const FullEngineCoopClientControllerView realTimeView =
		View(realTime, oneAssigned);
	noActionPointController.synchronize(realTimeView);
	CHECK(noActionPointController.moveToGrid(realTimeView, 13, 0),
		"real-time direct movement does not add a turn-based action-point gate");

	CHECK(controller.beginDestinationEntry(view) &&
		controller.appendDestinationDigit(3) &&
		controller.appendDestinationDigit(0) &&
		controller.appendDestinationDigit(0) &&
		controller.appendDestinationDigit(0) &&
		controller.appendDestinationDigit(0) &&
		!controller.submitMove(view, 0) && controller.enteringDestination(),
		"numeric submission reuses direct dimension validation and retains invalid input for correction");
}

void TestRelativeMoveProducesEveryAdjacentPayload()
{
	const TacticalWorldSnapshot snapshot = RelativeMoveSnapshot(
		Actor(1, 12, TacticalStance::Crouched));
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{8, 1},
		TacticalEntityId{9, 1}};
	const FullEngineCoopClientControllerView view = View(snapshot, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(view);

	struct AdjacentCase
	{
		int deltaRow;
		int deltaColumn;
		std::int32_t destination;
		const char* message;
	};
	const std::array<AdjacentCase, 8> cases{{
		{-1, -1, 6, "up-arrow delta maps to the isometric upper tile"},
		{1, 1, 18, "down-arrow delta maps to the isometric lower tile"},
		{1, -1, 16, "left-arrow delta maps to the isometric left tile"},
		{-1, 1, 8, "right-arrow delta maps to the isometric right tile"},
		{-1, 0, 7, "north cardinal delta remains adjacent"},
		{1, 0, 17, "south cardinal delta remains adjacent"},
		{0, -1, 11, "west cardinal delta remains adjacent"},
		{0, 1, 13, "east cardinal delta remains adjacent"}}};
	for (const AdjacentCase& adjacent : cases)
	{
		const FullEngineCoopClientIntentRequest request =
			controller.submitRelativeMove(view, adjacent.deltaRow,
				adjacent.deltaColumn, 5);
		const auto* const move =
			std::get_if<CoopSession::MoveTacticalIntent>(&request.payload);
		CHECK(request && request.actor == (TacticalEntityId{1, 1}) &&
			move != nullptr && move->destinationGrid == adjacent.destination &&
			move->movementMode == 5 && !move->reverse, adjacent.message);
	}
	CHECK(snapshot.find(TacticalEntityId{1, 1})->grid == 12,
		"relative move requests never predict movement into the replica");
}

void TestRelativeMoveUsesRectangularColumnStride()
{
	const TacticalWorldSnapshot snapshot = RelativeMoveSnapshot(
		Actor(1, 10), TacticalWorldDimensions{7, 3});
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{8, 1},
		TacticalEntityId{9, 1}};
	const FullEngineCoopClientControllerView view = View(snapshot, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(view);

	struct DirectionCase
	{
		int deltaRow;
		int deltaColumn;
		std::int32_t destination;
	};
	const std::array<DirectionCase, 8> cases{{
		{-1, -1, 2}, {-1, 0, 3}, {-1, 1, 4}, {0, 1, 11},
		{1, 1, 18}, {1, 0, 17}, {1, -1, 16}, {0, -1, 9}}};
	for (const DirectionCase& direction : cases)
	{
		const FullEngineCoopClientIntentRequest request =
			controller.submitRelativeMove(view, direction.deltaRow,
				direction.deltaColumn, 0);
		const auto* const move =
			std::get_if<CoopSession::MoveTacticalIntent>(&request.payload);
		CHECK(request && move != nullptr &&
			move->destinationGrid == direction.destination,
			"rectangular relative movement uses columns as its row-major stride");
	}

	const TacticalWorldSnapshot topEdge = RelativeMoveSnapshot(
		Actor(1, 3), TacticalWorldDimensions{7, 3});
	const FullEngineCoopClientControllerView topView = View(topEdge, assigned);
	controller.synchronize(topView);
	CHECK(!controller.submitRelativeMove(topView, -1, 0, 0),
		"rectangular relative movement validates the destination edge");
	const TacticalWorldSnapshot invalidSource = RelativeMoveSnapshot(
		Actor(1, 21), TacticalWorldDimensions{7, 3});
	const FullEngineCoopClientControllerView invalidView =
		View(invalidSource, assigned);
	controller.synchronize(invalidView);
	CHECK(!controller.submitRelativeMove(invalidView, 0, -1, 0),
		"rectangular relative movement validates the source grid");
}

void TestRelativeMoveRejectsEdgesAndRowWrapping()
{
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{8, 1},
		TacticalEntityId{9, 1}};
	struct EdgeCase
	{
		std::int32_t grid;
		int deltaRow;
		int deltaColumn;
		const char* message;
	};
	const std::array<EdgeCase, 10> cases{{
		{2, -1, 0, "top edge rejects an upward cardinal step"},
		{22, 1, 0, "bottom edge rejects a downward cardinal step"},
		{10, 0, -1, "left edge rejects a horizontal row wrap"},
		{14, 0, 1, "right edge rejects a horizontal row wrap"},
		{0, -1, -1, "top-left corner rejects its outward diagonal"},
		{4, -1, 1, "top-right corner rejects its outward diagonal"},
		{20, 1, -1, "bottom-left corner rejects its outward diagonal"},
		{24, 1, 1, "bottom-right corner rejects its outward diagonal"},
		{5, 0, -1, "row-start movement cannot wrap to the previous row"},
		{9, 0, 1, "row-end movement cannot wrap to the next row"}}};
	for (const EdgeCase& edge : cases)
	{
		const TacticalWorldSnapshot snapshot =
			RelativeMoveSnapshot(Actor(1, edge.grid));
		const FullEngineCoopClientControllerView view = View(snapshot, assigned);
		FullEngineCoopClientController controller;
		controller.synchronize(view);
		CHECK(!controller.submitRelativeMove(
			view, edge.deltaRow, edge.deltaColumn, 0), edge.message);
	}
}

void TestRelativeMoveFailsClosedForInvalidState()
{
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{8, 1},
		TacticalEntityId{9, 1}};
	const TacticalWorldSnapshot snapshot =
		RelativeMoveSnapshot(Actor(1, 12));
	const FullEngineCoopClientControllerView ready = View(snapshot, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(ready);
	CHECK(!controller.submitRelativeMove(ready, 0, 0, 0) &&
		!controller.submitRelativeMove(ready, -2, 0, 0) &&
		!controller.submitRelativeMove(ready, 2, 0, 0) &&
		!controller.submitRelativeMove(ready, 0, -2, 0) &&
		!controller.submitRelativeMove(ready, 0, 2, 0),
		"zero and out-of-range relative deltas are rejected");

	const FullEngineCoopClientControllerView outstanding =
		View(snapshot, assigned, 44);
	CHECK(!controller.submitRelativeMove(outstanding, -1, -1, 0),
		"outstanding command lock rejects relative movement");

	const TacticalWorldSnapshot enemyTurn =
		RelativeMoveSnapshot(Actor(1, 12), {5, 5}, 1);
	const FullEngineCoopClientControllerView observing =
		View(enemyTurn, assigned);
	controller.synchronize(observing);
	CHECK(!controller.submitRelativeMove(observing, -1, -1, 0),
		"another team's active turn rejects relative movement");

	TacticalWorldSnapshot invalidDimensions;
	const FullEngineCoopClientControllerView invalidView =
		View(invalidDimensions, assigned);
	controller.synchronize(invalidView);
	CHECK(!controller.submitRelativeMove(invalidView, -1, -1, 0),
		"a default snapshot with zero dimensions rejects relative movement");

	struct ActorStateCase
	{
		TacticalActorSnapshot actor;
		bool unavailable;
		const char* message;
	};
	TacticalActorSnapshot dead = Actor(1, 12);
	dead.life = 0;
	TacticalActorSnapshot inactive = Actor(1, 12);
	inactive.active = false;
	TacticalActorSnapshot absent = Actor(1, 12);
	absent.inSector = false;
	const std::array<ActorStateCase, 5> actorStates{{
		{Actor(1, -1), false,
			"negative current grid rejects relative movement"},
		{Actor(1, 25), false,
			"current grid outside dimensions rejects relative movement"},
		{dead, true, "dead selected actor rejects every action"},
		{inactive, true, "inactive selected actor rejects every action"},
		{absent, true, "out-of-sector selected actor rejects every action"}}};
	for (const ActorStateCase& actorState : actorStates)
	{
		const TacticalWorldSnapshot stateSnapshot =
			RelativeMoveSnapshot(actorState.actor);
		const FullEngineCoopClientControllerView stateView =
			View(stateSnapshot, assigned);
		controller.synchronize(stateView);
		CHECK((!actorState.unavailable ||
			(!controller.actionsEnabled(stateView) &&
			 !controller.stop(stateView))) &&
			!controller.submitRelativeMove(stateView, -1, -1, 0),
			actorState.message);
	}
}

void TestTurnBasedMovementRequiresPositiveActionPoints()
{
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{8, 1},
		TacticalEntityId{9, 1}};
	TacticalActorSnapshot actor = Actor(1, 12);
	actor.actionPoints = 0;
	const TacticalWorldSnapshot noActionPoints =
		RelativeMoveSnapshot(actor);
	const FullEngineCoopClientControllerView turnBased =
		View(noActionPoints, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(turnBased);

	CHECK(controller.actionsEnabled(turnBased) &&
		controller.stop(turnBased) && controller.face(turnBased, 3) &&
		controller.stance(turnBased,
			CoopSession::TacticalIntentStance::Crouched) &&
		controller.reload(turnBased) && controller.endTurn(turnBased),
		"zero AP leaves non-movement turn controls available");
	CHECK(!controller.submitRelativeMove(turnBased, -1, -1, 0),
		"zero AP rejects an arrow movement intent in turn-based combat");
	CHECK(controller.beginDestinationEntry(turnBased) &&
		controller.appendDestinationDigit(1) &&
		controller.appendDestinationDigit(3) &&
		!controller.submitMove(turnBased, 0),
		"zero AP rejects an explicit-grid movement intent in turn-based combat");
	controller.cancelDestinationEntry();

	const TacticalWorldSnapshot realTime = RelativeMoveSnapshot(
		actor, TacticalWorldDimensions{5, 5}, 0, true, false, false);
	const FullEngineCoopClientControllerView realTimeView =
		View(realTime, assigned);
	controller.synchronize(realTimeView);
	CHECK(controller.submitRelativeMove(realTimeView, -1, -1, 0),
		"real-time movement does not inherit the turn-based AP guard");
}

void TestInvalidAndOutstandingInputsFailClosed()
{
	const TacticalWorldSnapshot snapshot = Snapshot();
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{2, 1},
		TacticalEntityId{3, 1}};
	FullEngineCoopClientController controller;
	const FullEngineCoopClientControllerView ready = View(snapshot, assigned);
	controller.synchronize(ready);
	CHECK(controller.beginDestinationEntry(ready),
		"overflow fixture enters move mode");
	for (char digit : std::string("2147483648"))
		CHECK(controller.appendDestinationDigit(
			static_cast<unsigned>(digit - '0')),
			"ten digit destination remains bounded");
	CHECK(!controller.submitMove(ready, 0),
		"destination above signed grid range is rejected");

	const FullEngineCoopClientControllerView outstanding =
		View(snapshot, assigned, 44);
	controller.synchronize(outstanding);
	CHECK(!controller.actionsEnabled(outstanding) &&
		!controller.stop(outstanding) &&
		!controller.reload(outstanding) &&
		!controller.beginDestinationEntry(outstanding),
		"one outstanding command disables every action");

	const TacticalWorldSnapshot unloaded = Snapshot(false);
	const FullEngineCoopClientControllerView waiting = View(unloaded, assigned);
	controller.synchronize(waiting);
	CHECK(!controller.ready(waiting) &&
		!controller.selectedActor().valid() && !controller.endTurn(waiting),
		"unloaded strategic snapshot remains a non-actionable waiting view");

	const TacticalWorldSnapshot enemyTurn = Snapshot(true, 1);
	const FullEngineCoopClientControllerView observing =
		View(enemyTurn, assigned);
	controller.synchronize(observing);
	CHECK(controller.ready(observing) &&
		!controller.actionsEnabled(observing) && !controller.stop(observing),
		"turn-based controls remain passive during another team's turn");
}

void TestResynchronizationRetainsSelectionAndFreezesActions()
{
	const TacticalWorldSnapshot snapshot = Snapshot(true, 0,
		{TacticalDoorSnapshot{1000, 41, false}});
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{2, 1},
		TacticalEntityId{3, 1}};
	const FullEngineCoopClientControllerView ready = View(snapshot, assigned);
	const FullEngineCoopClientControllerView resynchronizing =
		View(snapshot, assigned, 0, true);
	FullEngineCoopClientController controller;
	controller.synchronize(ready);
	CHECK(controller.beginDestinationEntry(ready),
		"resynchronization fixture enters a local modal");
	controller.synchronize(resynchronizing);
	CHECK(controller.ready(resynchronizing) &&
		controller.selectedActor() == (TacticalEntityId{1, 1}),
		"resynchronization keeps the last committed replica selection visible");
	CHECK(!controller.actionsEnabled(resynchronizing) &&
		!controller.enteringDestination() &&
		!controller.stop(resynchronizing) &&
		!controller.endTurn(resynchronizing),
		"resynchronization cancels local modals and freezes every action");

	controller.synchronize(ready);
	CHECK(controller.actionsEnabled(ready),
		"a replacement committed baseline restores tactical controls");
}

void TestDestinationAndAttackModesAreWorldEpochBound()
{
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{2, 1},
		TacticalEntityId{3, 1}};
	const TacticalWorldSnapshot firstWorld = Snapshot(true, 0, {}, 11);
	const TacticalWorldSnapshot nextWorld = Snapshot(true, 0, {}, 12);
	const FullEngineCoopClientControllerView first = View(firstWorld, assigned);
	const FullEngineCoopClientControllerView next = View(nextWorld, assigned);
	FullEngineCoopClientController epochQuery;
	epochQuery.synchronize(first);
	CHECK(!epochQuery.activeModalWorldMatches(0) &&
		epochQuery.activeModalWorldMatches(11) &&
		epochQuery.activeModalWorldMatches(12),
		"the modal epoch query rejects zero and accepts any nonzero world while idle");
	CHECK(epochQuery.beginDestinationEntry(first) &&
		epochQuery.activeModalWorldMatches(11) &&
		!epochQuery.activeModalWorldMatches(12),
		"the modal epoch query exposes destination ownership without mutation");
	epochQuery.cancelDestinationEntry();
	CHECK(epochQuery.beginAttackTargeting(first) &&
		epochQuery.activeModalWorldMatches(11) &&
		!epochQuery.activeModalWorldMatches(12),
		"the modal epoch query exposes attack ownership without mutation");
	epochQuery.cancelAttackTargeting();
	const TacticalWorldSnapshot doorWorld = Snapshot(true, 0,
		{TacticalDoorSnapshot{1000, 41, false}}, 11);
	const FullEngineCoopClientControllerView doorView =
		View(doorWorld, assigned);
	epochQuery.synchronize(doorView);
	CHECK(epochQuery.beginDoorSelection(doorView) &&
		epochQuery.activeModalWorldMatches(11) &&
		!epochQuery.activeModalWorldMatches(12),
		"the modal epoch query covers the existing door modal as well");

	FullEngineCoopClientController synchronizedDestination;
	synchronizedDestination.synchronize(first);
	CHECK(synchronizedDestination.beginDestinationEntry(first) &&
		synchronizedDestination.appendDestinationDigit(4),
		"destination epoch fixture enters numeric mode in the first world");
	synchronizedDestination.synchronize(next);
	CHECK(!synchronizedDestination.enteringDestination(),
		"a synchronized world-generation change cancels destination mode");

	FullEngineCoopClientController directDestination;
	directDestination.synchronize(first);
	CHECK(directDestination.beginDestinationEntry(first) &&
		directDestination.appendDestinationDigit(4) &&
		!directDestination.submitMove(next, 0) &&
		directDestination.enteringDestination(),
		"direct destination submission against another world fails transactionally");

	FullEngineCoopClientController synchronizedAttack;
	synchronizedAttack.synchronize(first);
	CHECK(synchronizedAttack.beginAttackTargeting(first),
		"attack epoch fixture enters targeting in the first world");
	synchronizedAttack.synchronize(next);
	CHECK(!synchronizedAttack.targetingAttack(),
		"a synchronized world-generation change cancels attack targeting");

	FullEngineCoopClientController directAttack;
	directAttack.synchronize(first);
	CHECK(directAttack.beginAttackTargeting(first) &&
		directAttack.adjustAttackAim(2),
		"direct stale-world attack fixture retains meaningful target state");
	const TacticalEntityId retainedTarget = directAttack.attackTarget();
	CHECK(!directAttack.selectNextTarget(next) &&
		directAttack.attackTarget() == retainedTarget &&
		!directAttack.selectAttackTarget(next, TacticalEntityId{4, 1}) &&
		directAttack.attackTarget() == retainedTarget &&
		directAttack.attackAimTime() == 3 &&
		!directAttack.submitAimedFirearmAttack(next) &&
		directAttack.targetingAttack(),
		"direct target selection and submission against another world fail transactionally");

	FullEngineCoopClientController exactSelection;
	exactSelection.synchronize(first);
	CHECK(exactSelection.beginDestinationEntry(first) &&
		exactSelection.appendDestinationDigit(7) &&
		exactSelection.selectActor(next, TacticalEntityId{1, 1}) &&
		!exactSelection.enteringDestination() &&
		exactSelection.activeModalWorldMatches(12),
		"same-actor exact selection in a new world cancels stale destination state");
	CHECK(exactSelection.beginAttackTargeting(next),
		"same-actor attack fixture enters the current world");
	CHECK(exactSelection.selectActor(first, TacticalEntityId{1, 1}) &&
		!exactSelection.targetingAttack() &&
		exactSelection.activeModalWorldMatches(11),
		"same-actor exact selection in another world cancels stale attack state");

	FullEngineCoopClientController rejectedCycle;
	rejectedCycle.synchronize(first);
	const FullEngineCoopClientControllerView emptyNext{
		&nextWorld, nullptr, 0, 0, false};
	CHECK(rejectedCycle.beginDestinationEntry(first) &&
		rejectedCycle.appendDestinationDigit(8) &&
		!rejectedCycle.selectNext(emptyNext) &&
		rejectedCycle.enteringDestination() &&
		std::string(rejectedCycle.destinationText()) == "8",
		"a failed empty-roster cycle preserves retained modal state transactionally");

	const std::array<TacticalEntityId, 1> oneAssigned{
		TacticalEntityId{1, 1}};
	const FullEngineCoopClientControllerView oneFirst{
		&firstWorld, oneAssigned.data(), oneAssigned.size(), 0, false};
	const FullEngineCoopClientControllerView oneNext{
		&nextWorld, oneAssigned.data(), oneAssigned.size(), 0, false};
	FullEngineCoopClientController oneActorCycle;
	oneActorCycle.synchronize(oneFirst);
	CHECK(oneActorCycle.beginDestinationEntry(oneFirst) &&
		oneActorCycle.selectNext(oneNext) &&
		oneActorCycle.selectedActor() == (TacticalEntityId{1, 1}) &&
		!oneActorCycle.enteringDestination(),
		"one-actor forward cycling cannot carry destination mode across worlds");
	CHECK(oneActorCycle.beginAttackTargeting(oneNext) &&
		oneActorCycle.selectPrevious(oneFirst) &&
		oneActorCycle.selectedActor() == (TacticalEntityId{1, 1}) &&
		!oneActorCycle.targetingAttack(),
		"one-actor reverse cycling cannot carry attack mode across worlds");
}

void TestReplicatedCommandGateLocksAndRecovers()
{
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{2, 1},
		TacticalEntityId{3, 1}};
	const std::vector<TacticalDoorSnapshot> doors{
		TacticalDoorSnapshot{1000, 41, false}};
	const TacticalWorldSnapshot readySnapshot =
		Snapshot(true, 0, doors);
	const TacticalWorldSnapshot blockedSnapshot =
		Snapshot(true, 0, doors, 11, true);
	const FullEngineCoopClientControllerView ready =
		View(readySnapshot, assigned);
	const FullEngineCoopClientControllerView blocked =
		View(blockedSnapshot, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(ready);

	CHECK(controller.beginDestinationEntry(ready),
		"busy-gate fixture enters numeric movement mode");
	controller.synchronize(blocked);
	CHECK(!controller.actionsEnabled(blocked) &&
		!controller.enteringDestination() && !controller.stop(blocked),
		"replicated command-busy gate closes movement mode and blocks actions");

	controller.synchronize(ready);
	CHECK(controller.actionsEnabled(ready) &&
		controller.beginAttackTargeting(ready),
		"cleared command-busy gate restores actions and attack targeting");
	controller.synchronize(blocked);
	CHECK(!controller.targetingAttack(),
		"replicated command-busy gate closes attack targeting");

	controller.synchronize(ready);
	CHECK(controller.beginDoorSelection(ready),
		"cleared command-busy gate restores door selection");
	controller.synchronize(blocked);
	CHECK(!controller.selectingDoor(),
		"replicated command-busy gate closes door selection");

	controller.synchronize(ready);
	CHECK(controller.beginDestinationEntry(ready),
		"turn-lock fixture enters a modal on the actor's own turn");
	const TacticalWorldSnapshot enemyTurn = Snapshot(true, 1, doors);
	const FullEngineCoopClientControllerView observing =
		View(enemyTurn, assigned);
	controller.synchronize(observing);
	CHECK(!controller.actionsEnabled(observing) &&
		!controller.enteringDestination(),
		"own-turn to other-team transition closes stale modal state");
}

void TestAuthoritativeInterruptGatesActionsAndPassesSelectedMerc()
{
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{2, 1},
		TacticalEntityId{3, 1}};
	const TacticalWorldSnapshot activeSnapshot = Snapshot(
		true, 0, {}, 11, false, TacticalInterruptPhase::Active, 44,
		false, true);
	const FullEngineCoopClientControllerView active =
		View(activeSnapshot, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(active);
	CHECK(controller.ready(active) && controller.interruptFocusDue() &&
		controller.selectedActor() == (TacticalEntityId{2, 1}) &&
		controller.actionsEnabled(active) && controller.stop(active),
		"an interrupt selects the merc who may act, and the camera goes there");
	controller.interruptFocusDone();
	CHECK(controller.selectPrevious(active) &&
		controller.selectedActor() == (TacticalEntityId{1, 1}), "the player looks at another merc");
	controller.synchronize(active);
	controller.synchronize(active);
	CHECK(controller.selectedActor() == (TacticalEntityId{1, 1}) && !controller.interruptFocusDue() &&
		!controller.actionsEnabled(active) && !controller.stop(active),
		"who stays selected, and may not act");
	const FullEngineCoopClientIntentRequest passForOther = controller.endTurn(active);
	CHECK(passForOther && passForOther.actor == (TacticalEntityId{2, 1}) &&
		std::holds_alternative<CoopSession::PassInterruptTacticalIntent>(passForOther.payload) &&
		!controller.endTurn(View(activeSnapshot, assigned, 9)) &&
		!controller.endTurn(View(activeSnapshot, assigned, 0, true)),
		"D still passes for the merc who may act, one order at a time");
	CHECK(controller.selectNext(active) &&
		controller.selectedActor() == (TacticalEntityId{2, 1}) &&
		controller.actionsEnabled(active) && controller.stop(active),
		"an eligible selected merc may act while an ineligible teammate may not");
	const FullEngineCoopClientIntentRequest pass = controller.endTurn(active);
	const auto* const passPayload =
		std::get_if<CoopSession::PassInterruptTacticalIntent>(&pass.payload);
	CHECK(pass && pass.actor == (TacticalEntityId{2, 1}) &&
		passPayload != nullptr && passPayload->interruptSerial == 44,
		"T emits an exact interrupt pass for the selected eligible merc");

	CHECK(controller.beginDestinationEntry(active),
		"eligible interrupt action can enter a local modal");
	const TacticalWorldSnapshot resolvingSnapshot = Snapshot(
		true, 0, {}, 11, false, TacticalInterruptPhase::Resolving, 45);
	const FullEngineCoopClientControllerView resolving =
		View(resolvingSnapshot, assigned);
	controller.synchronize(resolving);
	CHECK(!controller.actionsEnabled(resolving) &&
		!controller.enteringDestination() && !controller.stop(resolving) &&
		!controller.endTurn(resolving),
		"authoritative interrupt resolution cancels modals and disables every action");

	const TacticalWorldSnapshot blockedSnapshot = Snapshot(
		true, 0, {}, 11, true, TacticalInterruptPhase::Active, 46,
		false, true);
	const FullEngineCoopClientControllerView blocked =
		View(blockedSnapshot, assigned);
	controller.synchronize(blocked);
	CHECK(!controller.actionsEnabled(blocked) && !controller.stop(blocked) &&
		!controller.endTurn(blocked),
		"the replicated command gate overrides active interrupt eligibility");

	const TacticalWorldSnapshot normalSnapshot = Snapshot();
	const FullEngineCoopClientControllerView normal =
		View(normalSnapshot, assigned);
	controller.synchronize(normal);
	const FullEngineCoopClientIntentRequest end = controller.endTurn(normal);
	CHECK(end && end.actor == (TacticalEntityId{2, 1}) &&
		std::holds_alternative<CoopSession::EndTurnTacticalIntent>(end.payload),
		"T remains the ordinary end-turn intent outside an active interrupt");
}

void TestInterruptSelectsTheMercsOfThisPlayerInTurn()
{
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{2, 1},
		TacticalEntityId{5, 1}};
	const auto interrupt = [](std::uint64_t serial, bool first, bool second) {
		return Snapshot(true, 0, {}, 11, false, TacticalInterruptPhase::Active, serial, first, second);
	};
	const TacticalWorldSnapshot normal = Snapshot();
	const TacticalWorldSnapshot both = interrupt(44, true, true);
	const TacticalWorldSnapshot secondLeft = interrupt(44, false, true);
	const TacticalWorldSnapshot others = interrupt(44, false, false);
	const TacticalWorldSnapshot next = interrupt(45, true, false);
	FullEngineCoopClientController controller;
	controller.synchronize(View(normal, assigned));
	CHECK(controller.selectNext(View(normal, assigned)) && !controller.interruptFocusDue() &&
		controller.selectedActor() == (TacticalEntityId{2, 1}), "the second merc is selected");
	controller.synchronize(View(both, assigned));
	CHECK(controller.selectedActor() == (TacticalEntityId{1, 1}) && controller.interruptFocusDue() &&
		controller.endTurn(View(both, assigned)).actor == (TacticalEntityId{1, 1}),
		"a collective interrupt starts with the first merc who may act");
	controller.interruptFocusDone();
	controller.synchronize(View(secondLeft, assigned));
	CHECK(controller.selectedActor() == (TacticalEntityId{2, 1}) && controller.interruptFocusDue() &&
		controller.endTurn(View(secondLeft, assigned)).actor == (TacticalEntityId{2, 1}),
		"once the first has passed, the next one is selected and D passes for them");
	controller.synchronize(View(others, assigned));
	CHECK(controller.selectedActor() == (TacticalEntityId{2, 1}) && !controller.endTurn(View(others, assigned)),
		"the last one stays selected while another player's mercs decide");
	CHECK(controller.teammatesInterrupt(View(others, assigned)) == 44, "whose interrupt it is");
	CHECK(!controller.teammatesInterrupt(View(secondLeft, assigned)) && !controller.teammatesInterrupt(View(normal, assigned)) &&
		!controller.teammatesInterrupt(View(others, assigned, 9)) && !controller.teammatesInterrupt(View(others, assigned, 0, true)),
		"not this player's own, none at all, or with an order under way");
	controller.synchronize(View(normal, assigned));
	CHECK(!controller.interruptFocusDue() && controller.selectedActor() == (TacticalEntityId{2, 1}),
		"after the interrupt the camera is left alone");
	controller.synchronize(View(next, assigned));
	CHECK(controller.selectedActor() == (TacticalEntityId{1, 1}) && controller.interruptFocusDue(),
		"the next interrupt selects again");

	controller.synchronize(View(secondLeft, assigned));
	controller.interruptFocusDone();
	controller.synchronize(FullEngineCoopClientControllerView{});
	CHECK(!controller.selectedActor().valid(), "a lost connection leaves nobody selected");
	controller.synchronize(View(secondLeft, assigned));
	CHECK(controller.selectedActor() == (TacticalEntityId{2, 1}) && controller.interruptFocusDue() &&
		controller.actionsEnabled(View(secondLeft, assigned)),
		"back in the same interrupt, the merc who may act is selected again");

	FullEngineCoopClientController bystander;
	bystander.synchronize(View(normal, assigned));
	CHECK(bystander.selectNext(View(normal, assigned)), "another player watches");
	bystander.synchronize(View(others, assigned));
	CHECK(bystander.selectedActor() == (TacticalEntityId{2, 1}) && !bystander.interruptFocusDue(),
		"somebody else's interrupt moves neither selection nor camera");
}

void TestRemainingTypedActions()
{
	const TacticalWorldSnapshot snapshot = Snapshot();
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{2, 1},
		TacticalEntityId{3, 1}};
	const FullEngineCoopClientControllerView view = View(snapshot, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(view);

	const FullEngineCoopClientIntentRequest face = controller.face(view, 7);
	const auto* facing = std::get_if<CoopSession::FaceTacticalIntent>(
		&face.payload);
	CHECK(face && facing != nullptr && facing->direction == 7,
		"face action carries an absolute bounded direction");

	const FullEngineCoopClientIntentRequest stance = controller.stance(
		view, CoopSession::TacticalIntentStance::Prone);
	const auto* changed = std::get_if<CoopSession::StanceTacticalIntent>(
		&stance.payload);
	CHECK(stance && changed != nullptr &&
		changed->stance == CoopSession::TacticalIntentStance::Prone,
		"stance action carries only the closed protocol enum");
	CHECK(controller.stop(view) &&
		std::holds_alternative<CoopSession::StopTacticalIntent>(
			controller.stop(view).payload),
		"stop action is typed and actor-owned");
	CHECK(controller.endTurn(view) &&
		std::holds_alternative<CoopSession::EndTurnTacticalIntent>(
			controller.endTurn(view).payload),
		"combat end-turn action is typed and actor-owned");
	const FullEngineCoopClientIntentRequest reload = controller.reload(view);
	CHECK(reload && reload.actor == (TacticalEntityId{1, 1}) &&
		std::holds_alternative<CoopSession::ReloadTacticalIntent>(
			reload.payload),
		"reload is a zero-payload selected-actor request without local mutation");
	CHECK(!controller.face(view, 8),
		"out-of-range face direction is rejected locally");

	CHECK(controller.beginAttackTargeting(view) &&
		controller.targetingAttack() &&
		controller.attackTarget() == (TacticalEntityId{3, 1}) &&
		controller.attackAimTime() == 1,
		"aimed fire begins on the first live different-team replica actor");
	CHECK(controller.selectNextTarget(view) &&
		controller.attackTarget() == (TacticalEntityId{4, 1}) &&
		controller.selectPreviousTarget(view) &&
		controller.attackTarget() == (TacticalEntityId{3, 1}),
		"target selection cycles only replicated opposing actors");
	CHECK(controller.adjustAttackAim(1) &&
		controller.attackAimTime() == 2,
		"targeting adjusts the bounded authoritative aim request");
	const FullEngineCoopClientIntentRequest attack =
		controller.submitAimedFirearmAttack(view);
	const auto* aimed =
		std::get_if<CoopSession::AimedFirearmAttackTacticalIntent>(
			&attack.payload);
	CHECK(attack && attack.actor == (TacticalEntityId{1, 1}) &&
		aimed != nullptr && aimed->target == (TacticalEntityId{3, 1}) &&
		aimed->aimTime == 2 && !controller.targetingAttack(),
		"aimed fire emits exact actor/target identities without local mutation");
	CHECK(snapshot.find(TacticalEntityId{3, 1})->life == 80,
		"targeting never speculates damage into the passive replica");
}

// D ends the turn for everybody, so it needs a merc who stands to send it, not
// the selected one: that merc may be the one who was just shot down.
void TestEndTurnWithTheSelectedMercDown()
{
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{2, 1}, TacticalEntityId{3, 1}};
	// The third is another merc of the players' here, not an enemy.
	const auto people = [](std::int16_t first, std::int16_t second, bool secondHere, std::int16_t third,
		std::uint8_t activeTeam = 0, bool blocked = false) {
		std::vector<TacticalActorSnapshot> actors{Actor(1, 1001), Actor(2, 1002), Actor(3, 1003)};
		actors[0].life = first;
		actors[1].life = second;
		actors[1].inSector = secondHere;
		actors[2].life = third;
		actors[2].team = 0;
		actors[2].hostileToPlayerTeam = false;
		TacticalWorldSnapshot snapshot;
		CHECK(TacticalWorldSnapshot::create(11, TacticalWorldDimensions{160, 160},
			TacticalSectorSnapshot{9, 2, 0, true}, Turn(activeTeam, blocked), std::move(actors), snapshot) ==
			TacticalSnapshotCreateError::None, "the wounded fixture is canonical");
		return snapshot;
	};
	const auto ends = [&](const TacticalWorldSnapshot& snapshot, std::uint64_t outstanding = 0) {
		const FullEngineCoopClientControllerView view = View(snapshot, assigned, outstanding);
		FullEngineCoopClientController controller;
		controller.synchronize(view);
		CHECK(controller.selectActor(view, TacticalEntityId{1, 1}), "the wounded merc is selected");
		const FullEngineCoopClientIntentRequest end = controller.endTurn(view);
		CHECK(!end || std::holds_alternative<CoopSession::EndTurnTacticalIntent>(end.payload), "it is an end of turn");
		CHECK(controller.selectedActor() == (TacticalEntityId{1, 1}), "the selection stays");
		return end ? end.actor : TacticalEntityId{};
	};
	const TacticalEntityId first{1, 1}, second{2, 1}, third{3, 1};
	CHECK(ends(people(80, 80, true, 80)) == first, "a selected merc who stands ends the turn themselves");
	CHECK(ends(people(15, 80, true, 80)) == first, "just standing is standing");
	CHECK(ends(people(14, 80, true, 80)) == second && ends(people(0, 80, true, 80)) == second,
		"with the selected merc down the next one who stands ends it");
	CHECK(ends(people(14, 14, true, 80)) == third && ends(people(14, 80, false, 80)) == third,
		"one who is down too, or not here, is passed over");
	CHECK(ends(people(14, 14, true, 14)) == first, "with nobody standing the selected merc still ends it");
	CHECK(!ends(people(0, 14, true, 14)).valid(), "a dead merc alone ends nothing");
	CHECK(!ends(people(14, 80, true, 80, 1)).valid() && !ends(people(14, 80, true, 80, 0, true)).valid() &&
		!ends(people(14, 80, true, 80), 9).valid(),
		"not on the enemy's turn, during a shot or with an order under way");
}

void TestWhyNoOrderGoes()
{
	using Refusal = FullEngineCoopClientOrderRefusal;
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{2, 1}, TacticalEntityId{5, 1}};
	const TacticalEntityId first{1, 1}, second{2, 1};
	// Every reason belongs to an order the controller drops.
	const auto why = [&](const FullEngineCoopClientControllerView& view, TacticalEntityId merc, bool needsPoints = false) {
		const Refusal refusal = FullEngineCoopClientWhyNoOrder(view, merc, needsPoints);
		FullEngineCoopClientController controller;
		controller.synchronize(view);
		CHECK(controller.selectActor(view, merc), "the merc is selected");
		CHECK(refusal == Refusal::None || !(needsPoints ? controller.moveToGrid(view, 1100, 0) : controller.stop(view)),
			"an order that goes is not refused in words");
		return refusal;
	};
	const TacticalWorldSnapshot ours = Snapshot(), enemys = Snapshot(true, 1),
		shot = Snapshot(true, 0, {}, 11, true), enemyShot = Snapshot(true, 1, {}, 11, true),
		resolving = Snapshot(true, 0, {}, 11, true, TacticalInterruptPhase::Resolving, 44),
		interrupt = Snapshot(true, 0, {}, 11, false, TacticalInterruptPhase::Active, 44, false, true);
	CHECK(why(View(ours, assigned), first) == Refusal::None && why(View(ours, assigned), first, true) == Refusal::None,
		"on the players' turn an order goes");
	CHECK(why(View(enemys, assigned), first) == Refusal::None && why(View(enemyShot, assigned), first) == Refusal::None &&
		why(View(ours, assigned, 9), first) == Refusal::None && why(View(shot, assigned, 9), first) == Refusal::None,
		"the banner and the wait cursor already say it");
	CHECK(why(View(shot, assigned), first) == Refusal::ShotRunning, "a shot is still under way");
	CHECK(why(View(resolving, assigned), first) == Refusal::CatchingUp &&
		why(View(ours, assigned, 0, true), first) == Refusal::CatchingUp &&
		why(View(ours, assigned, 9, true), first) == Refusal::CatchingUp, "nobody knows yet who may act");
	CHECK(why(View(interrupt, assigned), first) == Refusal::Unavailable &&
		why(View(interrupt, assigned), second) == Refusal::None, "only who is in the interrupt may act");
	auto tired = Actor(1, 1001);
	tired.actionPoints = 0;
	const TacticalWorldSnapshot combat = RelativeMoveSnapshot(tired, TacticalWorldDimensions{160, 160});
	const TacticalWorldSnapshot peace = RelativeMoveSnapshot(tired, TacticalWorldDimensions{160, 160}, 0, true, false, false);
	CHECK(why(View(combat, assigned), first, true) == Refusal::NoPoints &&
		why(View(combat, assigned), first) == Refusal::None && why(View(peace, assigned), first, true) == Refusal::None,
		"a step in combat needs a point; the server counts the rest");
	tired.life = 0;
	CHECK(why(View(RelativeMoveSnapshot(tired, TacticalWorldDimensions{160, 160}), assigned), first) == Refusal::Unavailable,
		"the dead take no orders");
	CHECK(FullEngineCoopClientWhyNoOrder(View(ours, assigned), {}) == Refusal::None &&
		FullEngineCoopClientWhyNoOrder({}, first) == Refusal::None, "with nobody selected there is nothing to say");
	CHECK(FullEngineCoopClientOrderRefusalWords(Refusal::ShotRunning) != nullptr &&
		FullEngineCoopClientOrderRefusalWords(Refusal::CatchingUp) != nullptr &&
		FullEngineCoopClientOrderRefusalWords(Refusal::NoPoints) == nullptr &&
		FullEngineCoopClientOrderRefusalWords(Refusal::Unavailable) == nullptr &&
		FullEngineCoopClientOrderRefusalWords(Refusal::None) == nullptr, "stock's lines are the Screen's");
}

// Stock's keys that open something with any cursor up, and no other.
void TestKeysThatWorkOverACursor()
{
	for (std::uint32_t key = 0; key < 512; ++key)
	{
		const bool letter = key == 'a' || key == 'A' || key == 'j' || key == 'J' || key == 'x' || key == 'X';
		CHECK(FullEngineCoopClientKeyWorksOverCursor(key, true) == (letter || key == 'm') &&
			FullEngineCoopClientKeyWorksOverCursor(key, false) == (key == 'm'),
			"M goes to the map, and Alt with A, J or X bandages, hands over or leaves");
	}
	// What the Screen does with such a key: the cursor goes, chosen or hovered.
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{2, 1}, TacticalEntityId{5, 1}};
	const TacticalWorldSnapshot snapshot = Snapshot();
	const FullEngineCoopClientControllerView view = View(snapshot, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	using Cursor = FullEngineCoopClientController::ActionCursor;
	for (const bool hovered : {true, false})
	{
		CHECK(controller.beginActionCursor(view, Cursor::Fire, hovered) && controller.targetingAttack() &&
			controller.actionCursorByHover() == hovered, "only the mouse's own cursor counts as hovered");
		controller.cancelActionCursor();
		CHECK(!controller.targetingAttack() && !controller.actionCursorByHover() &&
			controller.actionCursor() == Cursor::None, "nothing of the cursor is left");
	}
}

// The gun cursor on somebody who is no enemy: the queen is neutral to the game.
void TestAttackClickOnOtherPeople()
{
	using Click = FullEngineCoopClientAttackClick;
	using Kind = Click::Kind;
	auto queen = Actor(6, 1300), militia = Actor(7, 1301), roof = Actor(8, 1302);
	queen.team = roof.team = 4;
	militia.team = 3;
	queen.hostileToPlayerTeam = militia.hostileToPlayerTeam = roof.hostileToPlayerTeam = false;
	roof.level = 1;
	std::vector<TacticalActorSnapshot> actors{Actor(1, 1001), Actor(2, 1002), queen, militia, roof};
	TacticalWorldSnapshot snapshot;
	CHECK(TacticalWorldSnapshot::create(11, TacticalWorldDimensions{160, 160}, TacticalSectorSnapshot{9, 2, 0, true},
		Turn(0), std::move(actors), snapshot) == TacticalSnapshotCreateError::None, "the crowd is canonical");
	const TacticalEntityId shooter{1, 1}, nobody{};
	const auto click = [&](TacticalEntityId hovered, std::int32_t grid, std::int8_t level = 0, bool melee = false) {
		return ChooseFullEngineCoopClientAttackClick(FullEngineCoopClientPersonMeant(snapshot, hovered, grid, level),
			shooter, melee, grid, level);
	};
	const auto shot = [](const Click& made, std::int32_t grid, std::int8_t level) {
		return made.kind == Kind::Tile && made.grid == grid && made.level == level;
	};
	CHECK(shot(click(queen.id, 1140), 1300, 0), "a shot at a body drawn over another tile goes to where they stand");
	CHECK(shot(click(nobody, 1300), 1300, 0), "a neutral person on the clicked tile is shot at");
	CHECK(shot(click(roof.id, 1142), 1302, 1) && shot(click(nobody, 1302), 1302, 0) && shot(click(nobody, 1302, 1), 1302, 1),
		"somebody on a roof is shot at up there, and is not on the ground below");
	CHECK(shot(click(nobody, 1400), 1400, 0), "an empty tile is a tile");
	const auto asked = [](const Click& made, std::int32_t grid) {
		return made.kind == Kind::OwnPeople && made.grid == grid && made.level == 0;
	};
	CHECK(asked(click({2, 1}, 1140), 1002) && asked(click(nobody, 1002), 1002) && asked(click(militia.id, 1301), 1301),
		"a shot at the players' own people, militia included, asks first and then goes to where they stand");
	CHECK(click(shooter, 1001).kind == Kind::Nothing && click(nobody, 1001).kind == Kind::Nothing,
		"nobody aims at themselves");
	CHECK(click(queen.id, 1300, 0, true).kind == Kind::OnlyEnemies && click({2, 1}, 1002, 0, true).kind == Kind::OnlyEnemies &&
		click(nobody, 1400, 0, true).kind == Kind::Nothing, "a fist or a blade needs an enemy");
	// What it chooses the controller takes: aim it, then shoot.
	const std::array<TacticalEntityId, 3> assigned{shooter, TacticalEntityId{2, 1}, TacticalEntityId{9, 1}};
	const FullEngineCoopClientControllerView view = View(snapshot, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	const Click atRoof = click(roof.id, 1142);
	CHECK(controller.beginActionCursor(view, FullEngineCoopClientController::ActionCursor::Fire) &&
		controller.lockAttackTile(view, atRoof.grid, atRoof.level), "the tile is locked");
	const FullEngineCoopClientIntentRequest fired = controller.submitFireAtTile(view);
	const auto* const fire = std::get_if<CoopSession::FireAtTileTacticalIntent>(&fired.payload);
	CHECK(fired && fire != nullptr && fire->grid == 1302 && fire->level == 1, "and shot at on their level");
}

void TestWhyNoAidStarts()
{
	using Refusal = FullEngineCoopClientAidRefusal;
	TacticalActorSnapshot medic = Actor(1, 1001), patient = Actor(2, 1002);
	medic.handMedicalKitPoints = 100;
	patient.bleeding = 5;
	CHECK(FullEngineCoopClientWhyNoAid(medic, patient) == Refusal::None &&
		FullEngineCoopClientWhyNoAid(medic, medic) == Refusal::None, "a free medic with bandages treats");
	auto other = medic;
	other.life = 14;
	CHECK(FullEngineCoopClientWhyNoAid(other, patient) == Refusal::Unavailable, "a medic who is down does not");
	other = medic;
	other.handMedicalKitPoints = 0;
	CHECK(FullEngineCoopClientWhyNoAid(other, patient) == Refusal::NoBandages, "nor one without bandages");
	other = medic;
	other.medicalService.providing = true;
	CHECK(FullEngineCoopClientWhyNoAid(other, patient) == Refusal::MedicBusy, "nor one who treats somebody");
	other = medic;
	other.medicalService.receivingCount = 1;
	CHECK(FullEngineCoopClientWhyNoAid(other, patient) == Refusal::MedicBusy, "or is treated");
	other = patient;
	other.medicalService.receivingCount = 1;
	CHECK(FullEngineCoopClientWhyNoAid(medic, other) == Refusal::PatientBusy, "one medic at a time");
	other = patient;
	other.level = 1;
	CHECK(FullEngineCoopClientWhyNoAid(medic, other) == Refusal::NoWay, "a patient on the roof is out of reach");
	other = patient;
	other.team = 3;
	CHECK(FullEngineCoopClientWhyNoAid(medic, other) == Refusal::NotOurs, "militia is not treated");
	other = patient;
	other.hostileToPlayerTeam = true;
	CHECK(FullEngineCoopClientWhyNoAid(medic, other) == Refusal::NotOurs, "nor an enemy");
}

void TestItemsThatStay()
{
	using Support = CoopSession::CoopInventorySlotSupport;
	CoopSession::CoopOwnerInventorySnapshot inventory;
	inventory.slots.resize(3);
	for (std::uint16_t slot = 0; slot < 3; ++slot) inventory.slots[slot].slot = slot;
	inventory.slots[1].item = inventory.slots[2].item = 7;
	inventory.slots[1].support = Support::OrdinarySwappable;
	inventory.slots[2].support = Support::UnsupportedComplex;
	CHECK(FullEngineCoopClientItemStays(&inventory, 2) && !FullEngineCoopClientItemStays(&inventory, 0) &&
		!FullEngineCoopClientItemStays(&inventory, 1) && !FullEngineCoopClientItemStays(&inventory, 3) &&
		!FullEngineCoopClientItemStays(nullptr, 2), "only an item the server takes no orders for stays");
}

void TestExactAttackTargetSelectionFailsClosed()
{
	const TacticalWorldSnapshot snapshot = Snapshot();
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{2, 1},
		TacticalEntityId{3, 1}};
	const FullEngineCoopClientControllerView view = View(snapshot, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(view);

	CHECK(!controller.selectAttackTarget(view, TacticalEntityId{4, 1}) &&
		!controller.targetingAttack() && !controller.attackTarget().valid(),
		"an exact attack target cannot be selected outside attack mode");
	CHECK(controller.beginAttackTargeting(view) &&
		controller.attackTarget() == (TacticalEntityId{3, 1}) &&
		controller.adjustAttackAim(2),
		"exact-target fixture begins with a valid hostile and adjusted aim");
	CHECK(controller.selectAttackTarget(view, TacticalEntityId{4, 1}) &&
		controller.attackTarget() == (TacticalEntityId{4, 1}) &&
		controller.attackAimTime() == 3 &&
		controller.selectAttackTarget(view, TacticalEntityId{4, 1}),
		"exact target selection accepts and reselects a live authority identity without resetting aim");
	CHECK(!controller.selectAttackTarget(view, TacticalEntityId{2, 1}) &&
		!controller.selectAttackTarget(view, TacticalEntityId{1, 1}) &&
		!controller.selectAttackTarget(view, TacticalEntityId{4, 2}) &&
		!controller.selectAttackTarget(view, TacticalEntityId{}) &&
		controller.targetingAttack() &&
		controller.attackTarget() == (TacticalEntityId{4, 1}) &&
		controller.attackAimTime() == 3,
		"friendly, self, stale, and invalid targets fail without changing exact target or aim");
	controller.cancelAttackTargeting();
	CHECK(!controller.selectAttackTarget(view, TacticalEntityId{3, 1}),
		"cancelled attack mode rejects an otherwise valid exact hostile");
}

void TestStockActionCursorLocksAimsAndCancels()
{
	using Cursor = FullEngineCoopClientController::ActionCursor;
	const TacticalWorldSnapshot snapshot = Snapshot();
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{2, 1},
		TacticalEntityId{3, 1}};
	const FullEngineCoopClientControllerView view = View(snapshot, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	CHECK(!controller.beginActionCursor(view, Cursor::None) && controller.actionCursor() == Cursor::None,
		"a hand with no action gets no action cursor");
	CHECK(controller.beginActionCursor(view, Cursor::Fire) && controller.actionCursor() == Cursor::Fire &&
		controller.targetingAttack() && !controller.attackLocked() && controller.attackAimTime() == 0,
		"the gun's action cursor starts with nothing locked, as stock's");
	CHECK(!controller.cycleAttackAim(4), "no aim without a lock");
	CHECK(controller.lockAttackTarget(view, TacticalEntityId{4, 1}) && controller.attackLocked() &&
		controller.attackTarget() == (TacticalEntityId{4, 1}) && controller.attackAimTime() == 0,
		"a hostile locks at stock's first aim level");
	{
		FullEngineCoopClientController starting = controller;
		CHECK(starting.attackAimStarting(), "until the authority or the player says otherwise, that is the aim it starts with");
		starting.startAttackAim(3);
		CHECK(starting.attackAimTime() == 3 && !starting.attackAimStarting(), "the shot starts at the aim the authority gave");
		starting.startAttackAim(1);
		CHECK(starting.attackAimTime() == 3 && starting.lockAttackTarget(view, TacticalEntityId{4, 1}) &&
			!starting.attackAimStarting(), "and starts once");
		starting.clearAttackLock();
		CHECK(starting.attackAimTime() == 0 && !starting.attackAimStarting() &&
			starting.lockAttackTarget(view, TacticalEntityId{4, 1}) && starting.attackAimStarting(), "until it is locked again");
		starting.startAttackAim(9);
		CHECK(starting.attackAimTime() == 0 && starting.attackAimStarting(), "no shot has nine levels");
		FullEngineCoopClientController wheel = starting;
		CHECK(starting.cycleAttackAim(4) && !starting.attackAimStarting() && wheel.stepAttackAim(1, 4) &&
			!wheel.attackAimStarting(), "nor does it start after the player has aimed");
	}
	CHECK(controller.cycleAttackAim(2) && controller.attackAimTime() == 1 &&
		controller.cycleAttackAim(2) && controller.attackAimTime() == 2 &&
		controller.cycleAttackAim(2) && controller.attackAimTime() == 0,
		"each right-click adds an aim level, then starts over past the shot's limit");
	CHECK(controller.cycleAttackAim(1) && controller.lockAttackTarget(view, TacticalEntityId{4, 1}) &&
		controller.attackAimTime() == 1, "re-locking the same target keeps its aim");
	CHECK(controller.lockAttackTarget(view, TacticalEntityId{3, 1}) && controller.attackAimTime() == 0,
		"another target starts at the first aim level again");
	CHECK(!controller.lockAttackTarget(view, TacticalEntityId{2, 1}) &&
		controller.attackTarget() == (TacticalEntityId{3, 1}), "a teammate never locks");
	controller.clearAttackLock();
	CHECK(controller.targetingAttack() && !controller.attackLocked(),
		"moving off the target ends the lock, not the cursor");
	CHECK(controller.lockAttackTile(view, 50, 0) && controller.attackTileSelected() &&
		controller.attackTileGrid() == 50 && controller.attackTileLevel() == 0 && controller.cycleAttackAim(3) &&
		controller.attackAimTime() == 1, "a tile locks and aims like a target");
	CHECK(controller.lockAttackTile(view, 50, 0) && controller.attackAimTime() == 1 &&
		controller.lockAttackTile(view, 50, 1) && controller.attackTileLevel() == 1 && controller.attackAimTime() == 0,
		"the roof above that tile is another target");
	CHECK(!controller.lockAttackTile(view, 50, 2) && !controller.lockAttackTile(view, 50, -1) &&
		controller.attackTileLevel() == 1, "there are two levels");
	{
		FullEngineCoopClientController shot = controller;
		const auto fired = shot.submitFireAtTile(view);
		const auto* const tile = std::get_if<CoopSession::FireAtTileTacticalIntent>(&fired.payload);
		CHECK(fired && tile && tile->grid == 50 && tile->level == 1,
			"the shot goes to the level the tile was picked on, not the merc's own");
	}
	CHECK(controller.lockAttackTile(view, 50, 0) && controller.cycleAttackAim(3), "back on the ground");
	CHECK(!controller.actionCursorByHover(), "a right-click's cursor is not the mouse-over one");
	controller.cancelActionCursor();
	CHECK(controller.beginActionCursor(view, Cursor::Fire, true) && controller.actionCursorByHover() &&
		!controller.attackLocked(), "pointing at an enemy turns the move cursor into the action cursor");
	CHECK(controller.lockAttackTarget(view, TacticalEntityId{4, 1}) && controller.actionCursorByHover(),
		"the mouse-over cursor locks like any other");
	CHECK(controller.beginActionCursor(view, Cursor::Fire) && !controller.actionCursorByHover() &&
		!controller.attackLocked(), "a right-click makes it a cursor of its own");
	CHECK(controller.beginActionCursor(view, Cursor::Melee, true) && controller.actionCursorByHover(),
		"a blade's cursor appears over an enemy too");
	controller.cancelActionCursor();
	CHECK(!controller.actionCursorByHover(), "a cancel ends the mouse-over cursor");
	CHECK(controller.actionCursor() == Cursor::None && !controller.targetingAttack(),
		"Esc or a right-click ends the cursor");
	CHECK(controller.beginActionCursor(view, Cursor::Melee) && controller.actionCursor() == Cursor::Melee &&
		!controller.cycleAttackAim(4) && controller.lockAttackTarget(view, TacticalEntityId{3, 1}) &&
		controller.attackAimTime() == 0 && !controller.attackAimStarting(), "a blade's cursor locks unaimed, whatever the option");
	CHECK(controller.cycleAttackAim(4) && controller.attackAimTime() == 1 &&
		controller.cycleAttackAim(4) && controller.attackAimTime() == 0,
		"a right-click aims a blade by stock's one level, and the next one takes it back");
	CHECK(controller.beginActionCursor(view, Cursor::Throw) && controller.actionCursor() == Cursor::Throw &&
		controller.throwTargeting() && !controller.targetingAttack(), "a grenade's cursor replaces the blade's");
	CHECK(controller.beginActionCursor(view, Cursor::Aid) && controller.actionCursor() == Cursor::Aid &&
		controller.aidTargeting() && !controller.throwTargeting(), "a medical kit's cursor replaces the grenade's");
	CHECK(controller.beginActionCursor(view, Cursor::Use) && controller.actionCursor() == Cursor::Use &&
		controller.useTargeting() && !controller.aidTargeting() && !controller.targetingAttack(),
		"the cursor of another item replaces the medical kit's");
	controller.cancelAttackTargeting();
	CHECK(controller.actionCursor() == Cursor::None && !controller.aidTargeting() && !controller.useTargeting(),
		"every cancel ends the throw, aid and item cursors too");
}

void TestAttackTargetingUsesCanonicalHostility()
{
	std::vector<TacticalActorSnapshot> actors{
		Actor(1, 1001), Actor(3, 1200), Actor(4, 1201), Actor(5, 1202)};
	actors[2].hostileToPlayerTeam = false;
	actors[3].team = actors[0].team;
	actors[3].hostileToPlayerTeam = true;
	TacticalWorldSnapshot snapshot;
	CHECK(TacticalWorldSnapshot::create(11,
		TacticalWorldDimensions{160, 160},
		TacticalSectorSnapshot{9, 2, 0, true, TacticalMapAssetKey{{"A9.dat"}}},
		Turn(0),
		std::move(actors), snapshot) == TacticalSnapshotCreateError::None,
		"hostility targeting fixture is valid");
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{8, 1},
		TacticalEntityId{9, 1}};
	const FullEngineCoopClientControllerView view = View(snapshot, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	CHECK(controller.beginAttackTargeting(view) &&
		controller.attackTarget() == (TacticalEntityId{3, 1}),
		"targeting offers a canonically hostile actor");
	CHECK(controller.selectNextTarget(view) &&
		controller.attackTarget() == (TacticalEntityId{5, 1}),
		"targeting skips neutral militia and trusts hostility over team number");
}

// Stock's click with the item in hand: the tile and the item it was made with,
// the merc's own tile too (a bomb underfoot), and only an answer stock's box has.
void TestHandItemCarriesTheItemAndTheAnswer()
{
	std::vector<TacticalActorSnapshot> actors{Actor(1, 1001), Actor(2, 1003)};
	actors[0].loadout.primaryHand.item = 260;
	actors[0].loadout.primaryHand.quantity = 1;
	TacticalWorldSnapshot snapshot;
	CHECK(TacticalWorldSnapshot::create(12, TacticalWorldDimensions{160, 160},
		TacticalSectorSnapshot{9, 2, 0, true, TacticalMapAssetKey{{"A9.dat"}}},
		Turn(0), std::move(actors), snapshot) == TacticalSnapshotCreateError::None, "hand-item fixture is valid");
	const std::array<TacticalEntityId, 3> assigned{TacticalEntityId{1, 1}, TacticalEntityId{2, 1}, TacticalEntityId{}};
	const FullEngineCoopClientControllerView view = View(snapshot, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	CHECK(controller.selectActor(view, TacticalEntityId{1, 1}), "the merc with the bomb is selected");
	const FullEngineCoopClientIntentRequest asked = controller.useHandItem(view, 1001, 0);
	const auto* const plain = asked ? std::get_if<CoopSession::UseHandItemTacticalIntent>(&asked.payload) : nullptr;
	CHECK(plain != nullptr && plain->grid == 1001 && plain->level == 0 && plain->expectedHandItem == 260 &&
		plain->question == HandItemQuestion::None && plain->answer == 0, "a click carries the tile and the item in the hand");
	const FullEngineCoopClientIntentRequest told = controller.useHandItem(view, 1050, 1, HandItemQuestion::Timer, 4);
	const auto* const timed = told ? std::get_if<CoopSession::UseHandItemTacticalIntent>(&told.payload) : nullptr;
	CHECK(timed != nullptr && timed->level == 1 && timed->question == HandItemQuestion::Timer && timed->answer == 4,
		"the box's answer goes with it");
	CHECK(!controller.useHandItem(view, 1050, 0, HandItemQuestion::Timer, 5) &&
		!controller.useHandItem(view, 1050, 0, HandItemQuestion::Timer, 0) &&
		!controller.useHandItem(view, 1050, 0, HandItemQuestion::None, 1), "only a button the box has");
	CHECK(!controller.useHandItem(view, 1050, 2) && !controller.useHandItem(view, -1, 0) &&
		!controller.useHandItem(view, 160 * 160, 0), "a tile of the map, on the ground or a roof");
	CHECK(controller.selectActor(view, TacticalEntityId{2, 1}) && !controller.useHandItem(view, 1050, 0),
		"an empty hand uses nothing");
}

// Stock's throw click (UIHandleMercAttack): a soldier under the cursor is the
// target on the soldier's own level, a tile is on the ground, and the thrower's own tile
// is never one (FireWeapon refuses it on any level).
void TestThrowCarriesTheTargetLevel()
{
	std::vector<TacticalActorSnapshot> actors{Actor(1, 1001), Actor(2, 1003), Actor(4, 1201)};
	actors[0].loadout.primaryHand.item = 136;
	actors[0].loadout.primaryHand.quantity = 1;
	actors[2].level = 1;
	TacticalWorldSnapshot snapshot;
	CHECK(TacticalWorldSnapshot::create(12,
		TacticalWorldDimensions{160, 160},
		TacticalSectorSnapshot{9, 2, 0, true, TacticalMapAssetKey{{"A9.dat"}}},
		Turn(0),
		std::vector<TacticalActorSnapshot>(actors), snapshot) == TacticalSnapshotCreateError::None,
		"throw fixture is valid");
	const std::array<TacticalEntityId, 3> assigned{TacticalEntityId{1, 1}, TacticalEntityId{2, 1}, TacticalEntityId{}};
	const FullEngineCoopClientControllerView view = View(snapshot, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	CHECK(controller.selectedActor() == (TacticalEntityId{1, 1}), "the thrower is selected");
	FullEngineCoopClientIntentRequest thrown = controller.throwAt(view, 1201, 1);
	const auto* onRoof = std::get_if<CoopSession::ThrowItemTacticalIntent>(&thrown.payload);
	CHECK(thrown && onRoof != nullptr && onRoof->targetGrid == 1201 && onRoof->targetLevel == 1,
		"a soldier on a roof is thrown at on the roof");
	thrown = controller.throwAt(view, 1050, 0);
	const auto* onGround = std::get_if<CoopSession::ThrowItemTacticalIntent>(&thrown.payload);
	CHECK(thrown && onGround != nullptr && onGround->targetGrid == 1050 && onGround->targetLevel == 0,
		"a tile is thrown at on the ground");
	CHECK(!controller.throwAt(view, 1001, 0) && !controller.throwAt(view, 1001, 1),
		"never at the thrower's own tile, on either level");
	CHECK(!controller.throwAt(view, 1050, 2) && !controller.throwAt(view, 1050, -1), "only the two levels");
}

// Self-aid: the stock kit used on the merc's own tile.
void TestFirstAidOffersSelfAid()
{
	std::vector<TacticalActorSnapshot> actors{Actor(1, 1001), Actor(2, 1003)};
	actors[0].bleeding = 6;
	actors[0].handMedicalKitPoints = 40;
	actors[0].loadout.primaryHand.item = 201;
	actors[0].loadout.primaryHand.quantity = 1;
	TacticalWorldSnapshot snapshot;
	CHECK(TacticalWorldSnapshot::create(11,
		TacticalWorldDimensions{160, 160},
		TacticalSectorSnapshot{9, 2, 0, true, TacticalMapAssetKey{{"A9.dat"}}},
		Turn(0),
		std::vector<TacticalActorSnapshot>(actors), snapshot) == TacticalSnapshotCreateError::None,
		"self-aid fixture is valid");
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{2, 1}, TacticalEntityId{9, 1}};
	const FullEngineCoopClientControllerView view = View(snapshot, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	const FullEngineCoopClientIntentRequest self = controller.beginFirstAid(view, TacticalEntityId{1, 1});
	const auto* aid = std::get_if<CoopSession::BeginFirstAidTacticalIntent>(&self.payload);
	CHECK(self && self.actor == (TacticalEntityId{1, 1}) && aid && aid->target == (TacticalEntityId{1, 1}),
		"a bleeding medic holding a kit may treat itself");
	CHECK(controller.firstAidAdjacent(view, TacticalEntityId{1, 1}), "self-aid begins on the medic's own tile");
	CHECK(!controller.beginFirstAid(view, TacticalEntityId{2, 1}),
		"a healthy teammate two tiles away is not a patient");
	{
		std::vector<TacticalActorSnapshot> wounded(actors);
		wounded[1].bleeding = 4;
		TacticalWorldSnapshot distant;
		CHECK(TacticalWorldSnapshot::create(11, TacticalWorldDimensions{160, 160},
			TacticalSectorSnapshot{9, 2, 0, true, TacticalMapAssetKey{{"A9.dat"}}}, Turn(0),
			std::move(wounded), distant) == TacticalSnapshotCreateError::None, "far patient fixture is valid");
		const FullEngineCoopClientControllerView farView = View(distant, assigned);
		controller.synchronize(farView);
		const FullEngineCoopClientIntentRequest walk = controller.beginFirstAid(farView, TacticalEntityId{2, 1});
		const auto* walkAid = std::get_if<CoopSession::BeginFirstAidTacticalIntent>(&walk.payload);
		CHECK(walk && walkAid && walkAid->target == (TacticalEntityId{2, 1}) &&
			!controller.firstAidAdjacent(farView, TacticalEntityId{2, 1}),
			"a bleeding teammate two tiles away is a patient the medic walks to (slice 10)");
		controller.synchronize(view);
	}
	actors[0].bleeding = 0;
	TacticalWorldSnapshot healthy;
	CHECK(TacticalWorldSnapshot::create(11, TacticalWorldDimensions{160, 160},
		TacticalSectorSnapshot{9, 2, 0, true, TacticalMapAssetKey{{"A9.dat"}}}, Turn(0),
		std::move(actors), healthy) == TacticalSnapshotCreateError::None, "healthy fixture is valid");
	const FullEngineCoopClientControllerView healthyView = View(healthy, assigned);
	controller.synchronize(healthyView);
	CHECK(!controller.beginFirstAid(healthyView, TacticalEntityId{1, 1}),
		"a medic with nothing to treat does not treat itself");
}

// Melee targeting (F with a knife, punching item or empty hand): as stock's
// melee cursor, hostiles on the merc's level at any distance (one farther than
// a neighbouring tile is walked up to first, the authority's call), no aim, a
// melee intent.
void TestMeleeTargetingOffersHostilesOnTheMercsLevel()
{
	// Grid 1001 on a 160-column map: 1162 is diagonal, 1002 beside, 1003 two away.
	std::vector<TacticalActorSnapshot> actors{
		Actor(1, 1001), Actor(3, 1003), Actor(4, 1162), Actor(5, 1002)};
	actors[3].level = 1; // beside, but on the roof
	TacticalWorldSnapshot snapshot;
	CHECK(TacticalWorldSnapshot::create(11,
		TacticalWorldDimensions{160, 160},
		TacticalSectorSnapshot{9, 2, 0, true, TacticalMapAssetKey{{"A9.dat"}}},
		Turn(0),
		std::move(actors), snapshot) == TacticalSnapshotCreateError::None,
		"melee targeting fixture is valid");
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{8, 1}, TacticalEntityId{9, 1}};
	const FullEngineCoopClientControllerView view = View(snapshot, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	CHECK(controller.beginAttackTargeting(view, true) && controller.meleeTargeting() &&
		controller.attackTarget() == (TacticalEntityId{3, 1}) && controller.attackAimTime() == 0,
		"melee targeting starts on the first hostile on the merc's level, two tiles away, without aim");
	CHECK(controller.selectNextTarget(view) && controller.attackTarget() == (TacticalEntityId{4, 1}) &&
		controller.selectNextTarget(view) && controller.attackTarget() == (TacticalEntityId{3, 1}),
		"the diagonal hostile comes next and the one on the roof is never offered");
	CHECK(!controller.selectAttackTarget(view, TacticalEntityId{5, 1}) && !controller.adjustAttackAim(1),
		"an other-level hostile cannot be chosen and a stab has no aim");
	CHECK(controller.lockAttackTarget(view, TacticalEntityId{3, 1}) &&
		!controller.lockAttackTarget(view, TacticalEntityId{5, 1}) &&
		controller.attackTarget() == (TacticalEntityId{3, 1}),
		"the melee cursor locks a hostile two tiles away, never one on the roof");
	CHECK(controller.stepAttackAim(1, 8) && !controller.stepAttackAim(1, 8) && controller.attackAimTime() == 1,
		"the wheel aims a blow by its one level");
	controller.aimAtBodyPart(2);
	CHECK(!controller.submitAimedFirearmAttack(view) && controller.targetingAttack(),
		"melee targeting never submits an aimed shot");
	const FullEngineCoopClientIntentRequest strike = controller.submitMeleeAttack(view);
	const auto* melee = std::get_if<CoopSession::MeleeAttackTacticalIntent>(&strike.payload);
	CHECK(strike && melee != nullptr && melee->target == (TacticalEntityId{3, 1}) &&
		melee->aimed && melee->bodyPart == 2 &&
		!controller.targetingAttack() && !controller.meleeTargeting(),
		"Enter sends the stab or punch at the exact distant hostile and ends targeting");
	CHECK(controller.beginAttackTargeting(view) && !controller.meleeTargeting() &&
		controller.attackTarget() == (TacticalEntityId{3, 1}) && !controller.submitMeleeAttack(view),
		"fire targeting still offers every hostile and never submits a melee intent");
}

void TestDoorSelectionProducesExactInverseIntent()
{
	const TacticalWorldSnapshot snapshot = Snapshot(true, 0, {
		TacticalDoorSnapshot{1000, 41, false},
		TacticalDoorSnapshot{1001, 42, true},
		TacticalDoorSnapshot{1003, 43, false}});
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{2, 1},
		TacticalEntityId{3, 1}};
	const FullEngineCoopClientControllerView view = View(snapshot, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	CHECK(controller.beginDoorSelection(view) && controller.selectingDoor() &&
		controller.selectedDoorBaseGrid() == 1000 &&
		controller.selectedDoorStructureId() == 41 &&
		!controller.selectedDoorOpen(),
		"door mode selects the first visible same-or-cardinal adjacent door");
	CHECK(controller.selectNextDoor(view) &&
		controller.selectedDoorBaseGrid() == 1001 &&
		controller.selectedDoorOpen() &&
		controller.selectPreviousDoor(view) &&
		controller.selectedDoorBaseGrid() == 1000,
		"door mode cycles only coarse adjacent projected doors");
	const FullEngineCoopClientIntentRequest request =
		controller.submitDoorOpenClose(view);
	const auto* door = std::get_if<CoopSession::DoorOpenCloseTacticalIntent>(
		&request.payload);
	CHECK(request && request.actor == (TacticalEntityId{1, 1}) &&
		door != nullptr && door->baseGrid == 1000 &&
		door->structureId == 41 && door->desiredOpen &&
		!controller.selectingDoor(),
		"door submit carries exact public identity and requests inverse state");
	CHECK(!snapshot.findDoor(1000)->open,
		"door selection never speculates into the passive replica");
	CHECK(controller.beginDoorSelection(view) && controller.selectedDoorBaseGrid() == 1000 &&
		!controller.submitDoorAction(view, 5) && controller.selectingDoor(),
		"locking is not a locked-door menu choice");
	const FullEngineCoopClientIntentRequest pick = controller.submitDoorAction(view, 3);
	const auto* action = std::get_if<CoopSession::DoorActionTacticalIntent>(&pick.payload);
	CHECK(pick && pick.actor == (TacticalEntityId{1, 1}) && action && action->baseGrid == 1000 &&
		action->structureId == 41 && action->action == 3 && !controller.selectingDoor(),
		"a closed door's lockpick choice names the exact door and stock code");
	CHECK(controller.beginDoorSelection(view) && controller.selectNextDoor(view) && controller.selectedDoorOpen() &&
		!controller.submitDoorAction(view, 4),
		"an open door offers no locked-door menu");
}

void TestWheelStepsAimWithinTheShot()
{
	using Cursor = FullEngineCoopClientController::ActionCursor;
	const TacticalWorldSnapshot snapshot = Snapshot();
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{2, 1},
		TacticalEntityId{3, 1}};
	const FullEngineCoopClientControllerView view = View(snapshot, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	CHECK(controller.beginActionCursor(view, Cursor::Fire) && !controller.stepAttackAim(1, 2),
		"the wheel steps no aim without a lock");
	CHECK(controller.lockAttackTarget(view, TacticalEntityId{4, 1}) && !controller.stepAttackAim(-1, 2) &&
		controller.attackAimTime() == 0, "no aim below the first level");
	CHECK(controller.stepAttackAim(1, 2) && controller.stepAttackAim(1, 2) && controller.attackAimTime() == 2 &&
		!controller.stepAttackAim(1, 2) && controller.attackAimTime() == 2,
		"wheel down adds aim and stops at the shot's limit, without starting over");
	CHECK(controller.stepAttackAim(-1, 2) && controller.attackAimTime() == 1 && !controller.stepAttackAim(2, 2) &&
		controller.attackAimTime() == 1, "wheel up takes one level a step");
	CHECK(controller.beginActionCursor(view, Cursor::Melee) && !controller.stepAttackAim(1, 2),
		"a blade's cursor takes no aim without a lock");
}

// A merc with a gun in the given fire mode, a teammate and two enemies who stand
// next to each other: grid 1200 is column 80 of row 7.
TacticalWorldSnapshot FireControlSnapshot(std::uint8_t weaponMode, std::uint8_t sight = 0)
{
	std::vector<TacticalActorSnapshot> actors{Actor(1, 1001), Actor(2, 1006), Actor(3, 1200), Actor(4, 1206)};
	actors[0].weaponMode = weaponMode;
	actors[0].sight = sight;
	actors[0].loadout.primaryHand.item = 17;
	actors[0].loadout.primaryHand.quantity = 1;
	TacticalWorldSnapshot snapshot;
	CHECK(TacticalWorldSnapshot::create(11, TacticalWorldDimensions{160, 160},
		TacticalSectorSnapshot{9, 2, 0, true, TacticalMapAssetKey{{"A9.dat"}}}, Turn(0),
		std::move(actors), snapshot) == TacticalSnapshotCreateError::None, "fire-control fixture is valid");
	return snapshot;
}

// Stock's count of full auto (HandleRightClickAdjustCursor, the wheel): the steps
// are the authority's, the client only keeps where it is.
void TestFullAutoCountsRounds()
{
	using Cursor = FullEngineCoopClientController::ActionCursor;
	using Steps = FullEngineCoopClientController::AttackRoundsSteps;
	const std::array<TacticalEntityId, 3> assigned{TacticalEntityId{1, 1}, TacticalEntityId{2, 1}, TacticalEntityId{}};
	const TacticalWorldSnapshot snapshot = FireControlSnapshot(2);
	const FullEngineCoopClientControllerView view = View(snapshot, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	CHECK(controller.beginActionCursor(view, Cursor::Fire) && !controller.cycleAttackRounds(Steps{4, false, 1}),
		"nothing counts without a lock");
	CHECK(controller.lockAttackTarget(view, TacticalEntityId{3, 1}) && controller.attackRounds() == 0 &&
		!controller.cycleAttackRounds(Steps{}) && !controller.stepAttackRounds(1, Steps{}),
		"a shot starts with the rounds the authority proposes, and counts only where it names steps");
	CHECK(controller.cycleAttackRounds(Steps{4, false, 1}) && controller.attackRounds() == 4 &&
		!controller.attackRoundsLast() && controller.cycleAttackRounds(Steps{6, true, 1}) &&
		controller.attackRounds() == 6 && controller.attackRoundsLast() &&
		controller.cycleAttackRounds(Steps{6, true, 4}) && controller.attackRounds() == 1 && !controller.attackRoundsLast(),
		"a right-click takes the next step and starts over after the last");
	CHECK(controller.stepAttackRounds(1, Steps{4, true, 1}) && controller.attackRounds() == 4 &&
		controller.attackRoundsLast() && controller.stepAttackRounds(1, Steps{4, true, 1}) &&
		controller.attackRounds() == 4 && controller.stepAttackRounds(-1, Steps{4, true, 1}) &&
		controller.attackRounds() == 1 && !controller.attackRoundsLast() && !controller.stepAttackRounds(2, Steps{4, true, 1}),
		"the wheel steps up and down and stops at the ends");
	CHECK(!controller.wheelRounds(), "the wheel starts on the aim");
	controller.toggleWheelRounds();
	CHECK(controller.wheelRounds() && controller.lockAttackTarget(view, TacticalEntityId{4, 1}) &&
		!controller.wheelRounds() && controller.attackRounds() == 0, "another target starts over");
	controller.takeAttackRounds(5);
	controller.aimAtBodyPart(3);
	CHECK(controller.attackRounds() == 5 && controller.attackBodyPart() == 3, "the shot is what the cursor shows");
	controller.takeAttackRounds(CoopSession::MaximumTacticalAutofireRounds + 1);
	controller.aimAtBodyPart(4);
	CHECK(controller.attackRounds() == 5 && controller.attackBodyPart() == 0,
		"no more rounds than an order can name, and only stock's body parts");
	controller.aimAtBodyPart(1);
	const FullEngineCoopClientIntentRequest shot = controller.submitAimedFirearmAttack(view);
	const auto* attack = std::get_if<CoopSession::AimedFirearmAttackTacticalIntent>(&shot.payload);
	CHECK(shot && attack && attack->target == (TacticalEntityId{4, 1}) && attack->rounds == 5 && attack->bodyPart == 1 &&
		attack->aimTime == 0, "the order names the rounds and the body part");
	CHECK(controller.beginActionCursor(view, Cursor::Fire) && controller.lockAttackTile(view, 50, 0),
		"a tile locks too");
	controller.takeAttackRounds(7);
	controller.aimAtBodyPart(1);
	const FullEngineCoopClientIntentRequest tiled = controller.submitFireAtTile(view);
	const auto* tile = std::get_if<CoopSession::FireAtTileTacticalIntent>(&tiled.payload);
	CHECK(tiled && tile && tile->grid == 50 && tile->rounds == 7 && tile->spreadCount == 0,
		"a shot at a tile carries its rounds and spreads over nothing");
	const TacticalWorldSnapshot burst = FireControlSnapshot(1);
	const FullEngineCoopClientControllerView burstView = View(burst, assigned);
	controller.synchronize(burstView);
	CHECK(controller.beginActionCursor(burstView, Cursor::Fire) &&
		controller.lockAttackTarget(burstView, TacticalEntityId{3, 1}), "a burst locks");
	controller.takeAttackRounds(7);
	const FullEngineCoopClientIntentRequest three = controller.submitAimedFirearmAttack(burstView);
	const auto* fixed = std::get_if<CoopSession::AimedFirearmAttackTacticalIntent>(&three.payload);
	CHECK(three && fixed && fixed->rounds == 0, "a burst has the rounds of its gun, never a count");
}

// Stock's spread (AccumulateBurstLocation, PickBurstLocations): drag the left
// button from one tile over others.
void TestSpreadGathersTheTilesOfTheDrag()
{
	using Cursor = FullEngineCoopClientController::ActionCursor;
	const std::array<TacticalEntityId, 3> assigned{TacticalEntityId{1, 1}, TacticalEntityId{2, 1}, TacticalEntityId{}};
	const TacticalWorldSnapshot single = FireControlSnapshot(0);
	const FullEngineCoopClientControllerView singleView = View(single, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(singleView);
	CHECK(controller.beginActionCursor(singleView, Cursor::Fire) && !controller.beginSpread(singleView, 1200, 0) &&
		!controller.spreadHeld(), "single shots do not spread");
	const TacticalWorldSnapshot snapshot = FireControlSnapshot(2);
	const FullEngineCoopClientControllerView view = View(snapshot, assigned);
	controller.synchronize(view);
	CHECK(!controller.beginSpread(view, -1, 0) && !controller.beginSpread(view, 1200, 2) &&
		controller.beginSpread(view, 1200, 0) && controller.spreadHeld() && !controller.spreading(),
		"the button goes down on a tile of the map");
	controller.dragSpread(view, 1200);
	CHECK(!controller.spreading() && controller.spreadCount() == 0 && !controller.submitSpread(view, 6),
		"a button that stays on its tile is a click");
	controller.dragSpread(view, 1201);
	CHECK(controller.spreading() && controller.spreadCount() == 1 && controller.spreadGrid() == 1201,
		"beside the first enemy the drag takes them");
	controller.dragSpread(view, 1203);
	CHECK(controller.spreadCount() == 2, "between two enemies, out of reach of both, it takes the tile");
	controller.dragSpread(view, 1205);
	controller.dragSpread(view, 1206);
	CHECK(controller.spreadCount() == 3, "and then the second enemy, once");
	const FullEngineCoopClientIntentRequest spread = controller.submitSpread(view, 5);
	const auto* tiles = std::get_if<CoopSession::FireAtTileTacticalIntent>(&spread.payload);
	CHECK(spread && tiles && tiles->grid == 1206 && tiles->level == 0 && tiles->rounds == 5 && tiles->spreadCount == 5 &&
		tiles->spread == (std::array<std::int32_t, 6>{1200, 1200, 1203, 1203, 1206, 0}) &&
		!controller.spreadHeld() && !controller.targetingAttack(),
		"the rounds go evenly over the gathered tiles, the last one at the last tile");
	CHECK(controller.beginActionCursor(view, Cursor::Fire) && controller.beginSpread(view, 60, 0),
		"another drag begins");
	controller.dragSpread(view, 1007);
	CHECK(controller.spreadCount() == 1, "a teammate beside the way is no target; the tile is");
	controller.dragSpread(view, 1006);
	controller.dragSpread(view, 1001);
	CHECK(controller.spreadCount() == 1, "a drag across a teammate, or the merc, fires at neither");
	controller.dragSpread(view, 60);
	CHECK(!controller.spreading(), "back on the first tile there is nothing to spread");
	controller.cancelSpread();
	CHECK(!controller.spreadHeld() && controller.spreadCount() == 0 && controller.actionCursor() == Cursor::Fire,
		"giving the drag up keeps the cursor");
	CHECK(controller.beginSpread(view, 60, 1), "a drag on the roofs");
	controller.dragSpread(view, 70);
	const FullEngineCoopClientIntentRequest one = controller.submitSpread(view, 0);
	const auto* alone = std::get_if<CoopSession::FireAtTileTacticalIntent>(&one.payload);
	CHECK(one && alone && alone->grid == 70 && alone->level == 1 && alone->spreadCount == 0,
		"one gathered tile takes every round");
	// Let go before the authority has priced the drag.
	const auto unpriced = [&](std::uint8_t counted) {
		CHECK(controller.beginActionCursor(view, Cursor::Fire) && controller.lockAttackTarget(view, TacticalEntityId{3, 1}),
			"a shot is locked");
		controller.takeAttackRounds(counted);
		CHECK(controller.attackRounds() == counted && controller.beginSpread(view, 60, 0), "and a quick drag begins from it");
		for (const std::int32_t tile : {1201, 1203, 1206}) controller.dragSpread(view, tile);
		const FullEngineCoopClientIntentRequest sent = controller.submitSpread(view, 0);
		const auto* shot = std::get_if<CoopSession::FireAtTileTacticalIntent>(&sent.payload);
		CHECK(sent && shot, "and is ordered");
		return shot ? *shot : CoopSession::FireAtTileTacticalIntent{};
	};
	const CoopSession::FireAtTileTacticalIntent few = unpriced(2);
	CHECK(few.rounds == 0 && few.spreadCount == 3 && few.spread == (std::array<std::int32_t, 6>{1200, 1203, 1206, 0, 0, 0}),
		"with fewer rounds counted than tiles the authority counts them, and no tile of the drag is lost");
	const CoopSession::FireAtTileTacticalIntent enough = unpriced(4);
	CHECK(enough.rounds == 4 && enough.spreadCount == 4, "with enough of them the count stands");
}

// Stock's scope key: the gun and the sight the player sees go with the order.
void TestScopeModeNamesTheSeenSight()
{
	const std::array<TacticalEntityId, 3> assigned{TacticalEntityId{1, 1}, TacticalEntityId{2, 1}, TacticalEntityId{}};
	const TacticalWorldSnapshot snapshot = FireControlSnapshot(0, 2);
	const FullEngineCoopClientControllerView view = View(snapshot, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	const FullEngineCoopClientIntentRequest next = controller.cycleScopeMode(view);
	const auto* scope = std::get_if<CoopSession::CycleScopeModeTacticalIntent>(&next.payload);
	CHECK(next && scope && scope->expectedHandItem == 17 && scope->expectedSight == 2,
		"the scope key asks for the next sight of the gun in the hand");
	CHECK(controller.selectActor(view, TacticalEntityId{2, 1}) && !controller.cycleScopeMode(view),
		"an empty hand has no sight");
}

void TestStockDoorClickAndMenu()
{
	using Cursor = FullEngineCoopClientController::ActionCursor;
	{
		// A switch on a wall is clicked like a door, and no door selection names it.
		TacticalDoorSnapshot lever{1000, 41, true};
		lever.wallSwitch = true;
		const TacticalWorldSnapshot world = Snapshot(true, 0, {lever, TacticalDoorSnapshot{1001, 42, true}});
		const std::array<TacticalEntityId, 3> team{TacticalEntityId{1, 1}, TacticalEntityId{2, 1}, TacticalEntityId{3, 1}};
		const FullEngineCoopClientControllerView seen = View(world, team);
		FullEngineCoopClientController hand;
		hand.synchronize(seen);
		const FullEngineCoopClientIntentRequest thrown = hand.clickDoor(seen, 1000);
		const auto* const order = std::get_if<CoopSession::DoorOpenCloseTacticalIntent>(&thrown.payload);
		CHECK(hand.doorUsable(seen, 1000) && thrown && order && order->baseGrid == 1000 && order->structureId == 41 &&
			!order->desiredOpen, "a click on a thrown switch asks to throw it back");
		CHECK(hand.beginDoorSelection(seen) && hand.selectedDoorBaseGrid() == 1001 && hand.selectNextDoor(seen) &&
			hand.selectedDoorBaseGrid() == 1001, "and no key steps to a switch");
	}
	const TacticalWorldSnapshot snapshot = Snapshot(true, 0, {
		TacticalDoorSnapshot{1000, 41, false},
		TacticalDoorSnapshot{1001, 42, true},
		TacticalDoorSnapshot{1003, 43, false}});
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{2, 1},
		TacticalEntityId{3, 1}};
	const FullEngineCoopClientControllerView view = View(snapshot, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	CHECK(controller.doorUsable(view, 1000) && controller.doorUsable(view, 1001) &&
		!controller.doorUsable(view, 1003) && !controller.doorUsable(view, 999),
		"only a door the merc stands at is usable, as stock's door cursor shows");
	const FullEngineCoopClientIntentRequest open = controller.clickDoor(view, 1000);
	const auto* opening = std::get_if<CoopSession::DoorOpenCloseTacticalIntent>(&open.payload);
	CHECK(open && open.actor == (TacticalEntityId{1, 1}) && opening && opening->baseGrid == 1000 &&
		opening->structureId == 41 && opening->desiredOpen && !controller.selectingDoor(),
		"a click on a closed door asks to open it; no menu before the authority answers");
	const FullEngineCoopClientIntentRequest close = controller.clickDoor(view, 1001);
	const auto* closing = std::get_if<CoopSession::DoorOpenCloseTacticalIntent>(&close.payload);
	CHECK(close && closing && closing->baseGrid == 1001 && !closing->desiredOpen,
		"a click on an open door closes it");
	const FullEngineCoopClientIntentRequest far = controller.clickDoor(view, 1003);
	const auto* walking = std::get_if<CoopSession::DoorOpenCloseTacticalIntent>(&far.payload);
	CHECK(controller.doorReachable(view, 1003) && !controller.doorReachable(view, 999) && far && walking &&
		walking->baseGrid == 1003 && walking->desiredOpen && !controller.selectingDoor(),
		"a far door is clicked too: the authority walks the merc up first (11.9)");
	CHECK(!controller.openDoorMenu(view, 1001) && !controller.openDoorMenu(view, 1003) &&
		!controller.selectingDoor(), "the door menu opens only on a closed door the merc stands at");
	CHECK(controller.openDoorMenu(view, 1000) && controller.selectingDoor() &&
		controller.selectedDoorBaseGrid() == 1000 && controller.selectedDoorStructureId() == 41,
		"a locked answer opens stock's menu on exactly that door");
	CHECK(!controller.clickDoor(view, 1000), "while the menu is open a door click waits");
	const FullEngineCoopClientIntentRequest pick = controller.submitDoorAction(view, 3);
	const auto* action = std::get_if<CoopSession::DoorActionTacticalIntent>(&pick.payload);
	CHECK(pick && action && action->baseGrid == 1000 && action->structureId == 41 && action->action == 3 &&
		!controller.selectingDoor(), "the menu's Lockpick row names the exact door and closes the menu");
	CHECK(controller.openDoorMenu(view, 1000), "the menu opens again");
	controller.cancelDoorSelection();
	CHECK(!controller.selectingDoor(), "Cancel closes the menu");
	CHECK(controller.beginActionCursor(view, Cursor::Fire) && !controller.clickDoor(view, 1000),
		"the action cursor owns world clicks");
}

void TestExactDoorSelectionIsTransactionalAndEpochBound()
{
	const std::vector<TacticalDoorSnapshot> doors{
		TacticalDoorSnapshot{1000, 41, false},
		TacticalDoorSnapshot{1001, 42, true},
		TacticalDoorSnapshot{1162, 43, false}};
	const TacticalWorldSnapshot snapshot = Snapshot(true, 0, doors);
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{2, 1},
		TacticalEntityId{3, 1}};
	const FullEngineCoopClientControllerView view = View(snapshot, assigned);
	FullEngineCoopClientController controller;
	controller.synchronize(view);

	CHECK(!controller.selectDoor(view, 1001),
		"an exact door grid cannot be selected outside door mode");
	CHECK(controller.beginDoorSelection(view) &&
		controller.selectedDoorBaseGrid() == 1000,
		"exact door selection fixture begins on the canonical candidate");
	CHECK(controller.selectDoor(view, 1001) &&
		controller.selectedDoorBaseGrid() == 1001 &&
		controller.selectedDoorStructureId() == 42 &&
		controller.selectedDoorOpen(),
		"a clicked published grid selects its exact structure identity and state");

	CHECK(!controller.selectDoor(view, 1002) &&
		!controller.selectDoor(view, 1162) &&
		controller.selectedDoorBaseGrid() == 1001 &&
		controller.selectedDoorStructureId() == 42 &&
		controller.selectedDoorOpen(),
		"missing and nonadjacent grids preserve the prior exact door selection");

	const TacticalWorldSnapshot nextWorld = Snapshot(true, 0, doors, 12);
	const FullEngineCoopClientControllerView nextWorldView =
		View(nextWorld, assigned);
	CHECK(!controller.selectDoor(nextWorldView, 1000) &&
		controller.selectedDoorBaseGrid() == 1001 &&
		controller.selectedDoorStructureId() == 42 &&
		controller.selectedDoorOpen(),
		"a click from another world epoch cannot replace retained door identity");

	const FullEngineCoopClientIntentRequest request =
		controller.submitDoorOpenClose(view);
	const auto* const door =
		std::get_if<CoopSession::DoorOpenCloseTacticalIntent>(&request.payload);
	CHECK(request && request.actor == (TacticalEntityId{1, 1}) &&
		door != nullptr && door->baseGrid == 1001 &&
		door->structureId == 42 && !door->desiredOpen &&
		!controller.selectingDoor(),
		"submission preserves the clicked identity and requests its inverse state");
}

void TestDoorSelectionFailsClosedAcrossReplicaChanges()
{
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{2, 1},
		TacticalEntityId{3, 1}};
	const TacticalWorldSnapshot closed = Snapshot(true, 0,
		{TacticalDoorSnapshot{1000, 41, false}});
	FullEngineCoopClientController controller;
	auto view = View(closed, assigned);
	controller.synchronize(view);
	CHECK(controller.beginDoorSelection(view),
		"door invalidation fixture enters door mode");
	const TacticalWorldSnapshot swapped = Snapshot(true, 0,
		{TacticalDoorSnapshot{1000, 42, true}});
	auto swappedView = View(swapped, assigned);
	controller.synchronize(swappedView);
	CHECK(!controller.selectingDoor() &&
		!controller.submitDoorOpenClose(swappedView),
		"partner ID and open-state change cancels stale door selection");

	view = View(closed, assigned);
	controller.synchronize(view);
	CHECK(controller.beginDoorSelection(view),
		"door mode can restart after a committed change");
	const TacticalWorldSnapshot nextWorld = Snapshot(true, 0,
		{TacticalDoorSnapshot{1000, 41, false}}, 12);
	auto nextWorldView = View(nextWorld, assigned);
	controller.synchronize(nextWorldView);
	CHECK(!controller.selectingDoor(),
		"world-generation epoch change cancels door selection");

	controller.synchronize(view);
	CHECK(controller.beginDoorSelection(view),
		"outstanding-command fixture enters door mode");
	auto outstanding = View(closed, assigned, 9);
	controller.synchronize(outstanding);
	CHECK(!controller.selectingDoor(),
		"an outstanding command cancels door selection");

	controller.synchronize(view);
	CHECK(controller.beginDoorSelection(view) &&
		controller.selectNext(view) && !controller.selectingDoor(),
		"changing selected actor cancels door selection");
}

void TestNormalTacticalUiCommandsTranslateWithoutLocalExecution()
{
	using Translation = FullEngineCoopClientCommandTranslationResult;
	const TacticalWorldSnapshot snapshot = Snapshot();
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{2, 1},
		TacticalEntityId{3, 1}};
	const FullEngineCoopClientControllerView view = View(snapshot, assigned);
	const TacticalEntityId selected{1, 1};
	FullEngineCoopClientIntentRequest output;

	CHECK(TranslateFullEngineCoopClientUiCommand(
		SimulationCommand{MoveToGridCommand{
			selected, 1005, 5, true, false,
			SimulationCommandSource::LocalPlayer}},
		view, selected, output) == Translation::Success,
		"normal tactical move command translates to authoritative intent");
	const auto* move =
		std::get_if<CoopSession::MoveTacticalIntent>(&output.payload);
	CHECK(output && output.actor == selected && move != nullptr &&
		move->destinationGrid == 1005 && move->movementMode == 5 &&
		move->reverse,
		"translated move retains only server-validated intent fields");

	CHECK(TranslateFullEngineCoopClientUiCommand(
		SimulationCommand{SetFacingCommand{
			selected, 7, SimulationCommandSource::LocalPlayer}},
		view, selected, output) == Translation::Success &&
		std::get<CoopSession::FaceTacticalIntent>(output.payload).direction == 7,
		"normal tactical facing command translates to authoritative intent");
	CHECK(TranslateFullEngineCoopClientUiCommand(
		SimulationCommand{ChangeStanceCommand{
			selected, 1, SimulationCommandSource::LocalPlayer}},
		view, selected, output) == Translation::Success &&
		std::get<CoopSession::StanceTacticalIntent>(output.payload).stance ==
			CoopSession::TacticalIntentStance::Prone,
		"normal tactical stance vocabulary translates to the closed wire enum");
	CHECK(TranslateFullEngineCoopClientUiCommand(
		SimulationCommand{StopMovementCommand{
			selected, SimulationCommandSource::LocalPlayer}},
		view, selected, output) == Translation::Success &&
		std::holds_alternative<CoopSession::StopTacticalIntent>(output.payload),
		"normal tactical stop command translates to authoritative intent");
	CHECK(TranslateFullEngineCoopClientUiCommand(
		SimulationCommand{ReloadWeaponCommand{
			selected, true, SimulationCommandSource::LocalPlayer}},
		view, selected, output) == Translation::Success &&
		std::holds_alternative<CoopSession::ReloadTacticalIntent>(output.payload),
		"normal tactical reload command leaves weapon and ammunition selection to authority");
	CHECK(TranslateFullEngineCoopClientUiCommand(
		SimulationCommand{EndTurnCommand{
			1, SimulationCommandSource::LocalPlayer}},
		view, selected, output) == Translation::Success &&
		output.actor == selected &&
		std::holds_alternative<CoopSession::EndTurnTacticalIntent>(output.payload),
		"normal tactical end-turn command uses the exact selected authority actor");

	const TacticalWorldSnapshot interruptSnapshot = Snapshot(
		true, 0, {}, 11, false, TacticalInterruptPhase::Active, 44,
		false, true);
	const FullEngineCoopClientControllerView interruptView =
		View(interruptSnapshot, assigned);
	const TacticalEntityId interruptActor{2, 1};
	CHECK(TranslateFullEngineCoopClientUiCommand(
		SimulationCommand{EndTurnCommand{
			1, SimulationCommandSource::LocalPlayer}},
		interruptView, interruptActor, output) == Translation::Success,
		"normal end-turn input becomes an interrupt pass during the exact active grant");
	const auto* pass =
		std::get_if<CoopSession::PassInterruptTacticalIntent>(&output.payload);
	CHECK(output.actor == interruptActor && pass != nullptr &&
		pass->interruptSerial == 44,
		"translated interrupt pass binds exact actor and serial");
	CHECK(snapshot.find(selected)->grid == 1001 &&
		snapshot.find(selected)->actionPoints == 20,
		"translation never predicts into the committed replica");
}

void TestNormalTacticalUiTranslationFailsClosed()
{
	using Translation = FullEngineCoopClientCommandTranslationResult;
	const TacticalWorldSnapshot snapshot = Snapshot();
	const std::array<TacticalEntityId, 3> assigned{
		TacticalEntityId{1, 1}, TacticalEntityId{2, 1},
		TacticalEntityId{3, 1}};
	const TacticalEntityId selected{1, 1};
	const FullEngineCoopClientControllerView view = View(snapshot, assigned);
	FullEngineCoopClientIntentRequest output;
	output.actor = TacticalEntityId{9, 9};
	output.payload = CoopSession::StopTacticalIntent{};
	output.valid = true;
	const auto outputUnchanged = [&]() {
		return output.valid && output.actor == (TacticalEntityId{9, 9}) &&
			std::holds_alternative<CoopSession::StopTacticalIntent>(
				output.payload);
	};

	CHECK(TranslateFullEngineCoopClientUiCommand(
		SimulationCommand{SetFacingCommand{
			selected, 3, SimulationCommandSource::NetworkPeer,
			TacticalEventPolicy::LocalOnly}},
		view, selected, output) == Translation::WrongSource &&
		outputUnchanged(),
		"network/system/replay commands cannot masquerade as local UI intents");
	CHECK(TranslateFullEngineCoopClientUiCommand(
		SimulationCommand{MoveToGridCommand{
			TacticalEntityId{2, 1}, 1005, 0, false, false,
			SimulationCommandSource::LocalPlayer}},
		view, selected, output) == Translation::ActorNotSelected &&
		outputUnchanged(),
		"a UI command cannot act through a different assigned actor");
	CHECK(TranslateFullEngineCoopClientUiCommand(
		SimulationCommand{MoveToGridCommand{
			selected, 30000, 0, false, false,
			SimulationCommandSource::LocalPlayer}},
		view, selected, output) == Translation::InvalidCommand &&
		outputUnchanged(),
		"a destination outside authority dimensions is rejected locally");
	CHECK(TranslateFullEngineCoopClientUiCommand(
		SimulationCommand{BeginFireWeaponCommand{
			selected, 1200, 0, 0,
			SimulationCommandSource::LocalPlayer}},
		view, selected, output) == Translation::Unsupported &&
		outputUnchanged(),
		"grid-only legacy fire is not guessed into an exact-target co-op attack");
	CHECK(TranslateFullEngineCoopClientUiCommand(
		SimulationCommand{EndTurnCommand{
			9, SimulationCommandSource::LocalPlayer}},
		view, selected, output) == Translation::InvalidCommand &&
		outputUnchanged(),
		"a legacy next-team value inconsistent with the selected actor is rejected");
	const FullEngineCoopClientControllerView outstanding =
		View(snapshot, assigned, 77);
	CHECK(TranslateFullEngineCoopClientUiCommand(
		SimulationCommand{StopMovementCommand{
			selected, SimulationCommandSource::LocalPlayer}},
		outstanding, selected, output) == Translation::ActionsDisabled &&
		outputUnchanged(),
		"the authoritative one-command lock applies before UI translation");
	CHECK(TranslateFullEngineCoopClientUiCommand(
		SimulationCommand{StopMovementCommand{
			selected, SimulationCommandSource::LocalPlayer}},
		view, TacticalEntityId{8, 1}, output) == Translation::InvalidView &&
		outputUnchanged(),
		"an unassigned presentation selection fails closed");
}

struct InventoryFixture
{
	TacticalWorldSnapshot snapshot = Snapshot(true, 0, {{1000,77,false}});
	std::array<TacticalEntityId,3> assigned{{{1,1},{2,1},{8,1}}};
	CoopSession::CoopOwnerInventorySnapshot first;
	CoopSession::CoopOwnerInventorySnapshot second;
	std::array<const CoopSession::CoopOwnerInventorySnapshot*,3> owners;
	InventoryFixture()
	{
		first.sessionEpoch=31;
		first.worldGeneration=11;
		first.baselineId=41;
		first.inventoryRevision=51;
		first.owner[0]=1;
		first.actor={1,1};
		first.usesNewInventory=true;
		for(std::uint16_t slot=0;slot<55;++slot)
			first.slots.push_back({slot,0,0,0,CoopSession::CoopInventorySlotSupport::Empty});
		first.slots[5]={5,24,1,91,CoopSession::CoopInventorySlotSupport::OrdinarySwappable};
		first.slots[14]={14,45,2,99,CoopSession::CoopInventorySlotSupport::OrdinarySwappable};
		first.slots[15]={15,66,1,88,CoopSession::CoopInventorySlotSupport::UnsupportedComplex};
		first.slots[0]={0,77,1,100,CoopSession::CoopInventorySlotSupport::OrdinarySwappable};
		first.slots[7]={7,78,1,100,CoopSession::CoopInventorySlotSupport::OrdinarySwappable};
		second=first;
		second.actor={2,1};
		owners={&first,&second,nullptr};
	}
	FullEngineCoopClientControllerView view(std::uint64_t outstanding=0,bool resync=false)
	{
		auto result=View(snapshot,assigned,outstanding,resync);
		result.ownerInventories=owners.data();
		return result;
	}
};

struct DropFixture : InventoryFixture
{
	DropFixture()
	{
		auto actors = snapshot.actors();
		for (auto& actor : actors)
		{
			actor.presentation.flags = TacticalActorRenderPosePresent;
			actor.presentation.animationDirection = actor.direction;
			actor.presentation.animationSurface = 1;
			actor.presentation.worldXQ8 = (actor.grid % 160 * TacticalWorldCellSize + 5) * TacticalWorldCoordinateScale;
			actor.presentation.worldYQ8 = (actor.grid / 160 * TacticalWorldCellSize + 5) * TacticalWorldCoordinateScale;
		}
		CHECK(TacticalWorldSnapshot::create(11,{160,160},{9,2,0,true},Turn(0),std::move(actors),snapshot) ==
			TacticalSnapshotCreateError::None,"drop fixture has a valid pinned render pose");
	}
};

// 11.11: stock's item cursor (Interface Items.cpp, HandleItemPointerClick).
// A held ordinary pocket stack drops with one click beside the merc; there is
// no separate confirmation, and the object leaves the cursor with the click.
void TestInventoryDropIsStocksItemCursorClick()
{
	DropFixture fixture; auto view = fixture.view();
	FullEngineCoopClientController controller; controller.synchronize(view);
	const auto before = fixture.first; const auto actorBefore = *fixture.snapshot.find({1,1});
	CHECK(!controller.dropHeldItem(view) && controller.openInventory(view) && !controller.dropHeldItem(view),
		"nothing drops without a held object");
	for (const std::uint16_t slot : {5, 0})
	{
		const bool held = controller.selectInventorySource(view,slot);
		const auto off = controller.dropHeldItem(view);
		const auto* request = std::get_if<CoopSession::DropInventoryItemTacticalIntent>(&off.payload);
		CHECK(held && off && request && request->sourceSlot == slot && fixture.first == before,
			"what the merc holds or wears drops like anything in a pocket");
	}
	CHECK(!controller.selectInventorySource(view,15) && !controller.selectInventorySource(view,16) &&
		!controller.dropHeldItem(view), "complex objects and empty pockets cannot be dropped");
	CHECK(controller.selectInventorySource(view,14) && controller.inventorySourceSlot() == 14,
		"an ordinary pocket stack is held");
	const auto result = controller.dropHeldItem(view);
	const auto* drop = std::get_if<CoopSession::DropInventoryItemTacticalIntent>(&result.payload);
	CHECK(result && result.actor == (TacticalEntityId{1,1}) && drop && drop->sourceSlot == 14 &&
		drop->expectedInventoryRevision == before.inventoryRevision && fixture.first == before &&
		*fixture.snapshot.find({1,1}) == actorBefore && controller.inventoryOpen() &&
		controller.inventorySourceSlot() == 65535,
		"the click emits exactly the held pocket and its private token; the object leaves the cursor, nothing changes locally");
	CHECK(!controller.dropHeldItem(view), "the dropped object is spent; receipt loss cannot replay the drop");
	CHECK(controller.selectInventorySource(view,14) && controller.selectInventorySource(view,14) &&
		controller.inventorySourceSlot() == 65535 && !controller.dropHeldItem(view),
		"a click on the held pocket puts it back; then nothing drops");
	CHECK(controller.selectInventorySource(view,14) && controller.inventorySwap(view,16),
		"a held object still goes into another pocket");
	CHECK(controller.selectInventorySource(view,14), "held again");
	controller.closeInventory();
	CHECK(!controller.dropHeldItem(view), "closing the panel puts the held object back");
}

// 11.12: stock's item cursor over an NPC gives him the held hand or pocket
// object as one command; the object leaves the cursor. The authority checks
// that he stands beside the merc and takes it.
void TestHeldItemIsGivenByAClickOnAnNpc()
{
	DropFixture fixture; auto view = fixture.view();
	FullEngineCoopClientController controller; controller.synchronize(view);
	const TacticalEntityId npc{7,700};
	CHECK(!controller.giveHeldItem(view, npc) && controller.openInventory(view) && !controller.giveHeldItem(view, npc),
		"nothing is given without a held object");
	CHECK(controller.selectInventorySource(view,0) && !controller.giveHeldItem(view, npc),
		"worn equipment is not given from the cursor");
	CHECK(controller.selectInventorySource(view,14), "a pocket stack is held");
	CHECK(!controller.giveHeldItem(view, TacticalEntityId{}) && !controller.giveHeldItem(view, {1,1}) &&
		controller.inventorySourceSlot() == 14, "nobody or the merc himself is not a recipient; the object stays held");
	const auto result = controller.giveHeldItem(view, npc);
	const auto* give = std::get_if<CoopSession::GiveItemTacticalIntent>(&result.payload);
	CHECK(result && result.actor == (TacticalEntityId{1,1}) && give && give->target == npc && give->sourceSlot == 14 &&
		give->expectedInventoryRevision == fixture.first.inventoryRevision && controller.inventorySourceSlot() == 65535 &&
		controller.inventoryOpen(), "the click gives exactly the held pocket to that NPC and empties the cursor");
	CHECK(!controller.giveHeldItem(view, npc), "the given object is spent; receipt loss cannot replay the give");
	CHECK(controller.selectInventorySource(view,5) && controller.giveHeldItem(view, npc), "the hand item is given too");
}

// 11.13: stock's item cursor fits a held item onto the item it is placed on.
// The attach names the held pocket and the clicked one and empties the cursor;
// fitting a source that is not held leaves the held object alone.
void TestHeldItemFittedOntoAnotherLeavesTheCursor()
{
	InventoryFixture fixture; auto view = fixture.view();
	FullEngineCoopClientController controller; controller.synchronize(view);
	CHECK(controller.openInventory(view) && controller.selectInventorySource(view,14), "a pocket item is held");
	CHECK(!controller.attachInventoryItem(view,14,15) && !controller.attachInventoryItem(view,14,14) &&
		!controller.attachInventoryItem(view,14,20) && controller.inventorySourceSlot() == 14,
		"a complex target, the item itself or an empty pocket is refused and the object stays held");
	const auto result = controller.attachInventoryItem(view,14,5);
	const auto* attach = std::get_if<CoopSession::AttachItemTacticalIntent>(&result.payload);
	CHECK(result && result.actor == (TacticalEntityId{1,1}) && attach && attach->sourceSlot == 14 &&
		attach->targetSlot == 5 && attach->expectedInventoryRevision == fixture.first.inventoryRevision &&
		controller.inventorySourceSlot() == 65535 && controller.inventoryOpen(),
		"the click fits exactly the held pocket onto the clicked item and empties the cursor");
	CHECK(controller.selectInventorySource(view,14) && controller.attachInventoryItem(view,0,5) &&
		controller.inventorySourceSlot() == 14, "fitting another pocket's item leaves the held one alone");
}

// Stock's merc panel stays up while the player plays on beside it: put aside it holds
// back no order and no cursor, and it follows whoever is selected. Under the mouse, or with
// an item on the cursor, it takes everything.
void TestMercPanelStandsAside()
{
	InventoryFixture fixture; auto view = fixture.view();
	FullEngineCoopClientController controller; controller.synchronize(view);
	CHECK(controller.openInventory(view) && controller.inventoryOpen() && controller.inventoryShown() &&
		!controller.endTurn(view) && !controller.stance(view, CoopSession::TacticalIntentStance::Prone),
		"in the way the panel holds back every order of the world");
	controller.setInventoryAside(true);
	CHECK(!controller.inventoryOpen() && controller.inventoryShown() && controller.endTurn(view) &&
		controller.stance(view, CoopSession::TacticalIntentStance::Prone), "aside it holds back none");
	CHECK(controller.beginActionCursor(view, FullEngineCoopClientController::ActionCursor::Fire) && controller.inventoryShown(),
		"the action cursor comes up and the panel stays");
	controller.cancelActionCursor();
	CHECK(controller.selectNext(view) && controller.selectedActor() == (TacticalEntityId{2,1}) &&
		controller.inventoryShown() && controller.inventoryDisplayActor() == (TacticalEntityId{2,1}) &&
		controller.selectActor(view,{1,1}) && controller.inventoryShown() &&
		controller.inventoryDisplayActor() == (TacticalEntityId{1,1}), "it follows whoever is selected");
	controller.setInventoryAside(false);
	CHECK(controller.selectInventorySource(view,14) && controller.inventoryOpen() && !controller.endTurn(view),
		"an item on the cursor puts the panel in the way again");
	controller.setInventoryAside(true);
	controller.closeInventory();
	CHECK(!controller.inventoryShown() && !controller.inventoryOpen() && controller.selectNext(view) && !controller.inventoryShown(),
		"closed it stays closed, whoever is selected");
}

// 11.14: stock's Space with the merc panel up (InternalSelectSoldier keeps the
// panel and shows the new merc). Nothing held: the next merc, his panel up.
// An item held: the next teammate in reach shows while the holder stays
// selected; round to the holder shows his own panel with the item still held;
// the shown teammate's empty pocket takes the item.
void TestSpaceWithThePanelUpFollowsStock()
{
	InventoryFixture fixture; auto view = fixture.view();
	FullEngineCoopClientController controller; controller.synchronize(view);
	CHECK(!controller.cycleInventoryPanel(view), "Space here needs the panel up");
	CHECK(controller.openInventory(view) && controller.cycleInventoryPanel(view) && controller.inventoryOpen() &&
		controller.selectedActor() == (TacticalEntityId{2,1}) && controller.inventoryDisplayActor() == (TacticalEntityId{2,1}),
		"nothing held: the next merc is selected and the panel stays up on him");
	CHECK(controller.selectActor(view,{1,1}) && controller.openInventory(view) &&
		controller.selectInventorySource(view,14) && controller.cycleInventoryPanel(view) &&
		controller.transferringInventory() && controller.inventoryDisplayActor() == (TacticalEntityId{2,1}) &&
		controller.selectedActor() == (TacticalEntityId{1,1}) && controller.inventorySourceSlot() == 14,
		"an item held: the teammate in reach shows and the holder keeps the item");
	CHECK(controller.cycleInventoryPanel(view) && !controller.transferringInventory() && controller.inventoryOpen() &&
		controller.inventoryDisplayActor() == (TacticalEntityId{1,1}) && controller.inventorySourceSlot() == 14,
		"past the last teammate in reach: the holder's own panel, the item still held");
	CHECK(controller.cycleInventoryPanel(view) && controller.inventoryDisplayActor() == (TacticalEntityId{2,1}),
		"Space goes round again");
	fixture.second.inventoryRevision = 64;
	controller.synchronize(view);
	CHECK(!controller.transferringInventory() && controller.inventorySourceSlot() == 65535 &&
		controller.inventoryOpen() && controller.inventoryNotice()[0],
		"a teammate panel that changed under it cancels the pass with a notice; nothing is sent");
	CHECK(controller.selectInventorySource(view,14) && controller.cycleInventoryPanel(view) &&
		controller.inventoryDisplayActor() == (TacticalEntityId{2,1}), "held again, Space shows his current panel");
	const auto result = controller.clickInventorySlot(view,6);
	const auto* pass = std::get_if<CoopSession::TransferInventoryItemTacticalIntent>(&result.payload);
	CHECK(result && result.actor == (TacticalEntityId{1,1}) && pass && pass->target == (TacticalEntityId{2,1}) &&
		pass->sourceSlot == 14 && pass->destinationSlot == 6 && pass->expectedTargetInventoryRevision == 64 &&
		controller.inventorySourceSlot() == 65535 && !controller.transferringInventory(),
		"the shown teammate's empty pocket takes the held item against his current panel");
	CHECK(controller.selectInventorySource(view,0) && !controller.cycleInventoryPanel(view) &&
		controller.inventorySourceSlot() == 0 && !controller.transferringInventory(),
		"held armour does not pass; Space leaves it held");
}

// 11.15: stock's item cursor over the merc's body in his panel uses the held
// item on him (SMInvClickCamoCallback -> ApplyConsumable): one use command for
// exactly the held slot, and the object leaves the cursor.
void TestHeldItemIsUsedByAClickOnTheBody()
{
	InventoryFixture fixture; auto view = fixture.view();
	FullEngineCoopClientController controller; controller.synchronize(view);
	CHECK(!controller.useHeldItem(view) && controller.openInventory(view) && !controller.useHeldItem(view),
		"nothing is used without a held object");
	CHECK(controller.selectInventorySource(view,14), "a pocket item is held");
	const auto result = controller.useHeldItem(view);
	const auto* use = std::get_if<CoopSession::UseItemTacticalIntent>(&result.payload);
	CHECK(result && result.actor == (TacticalEntityId{1,1}) && use && use->slot == 14 &&
		use->expectedInventoryRevision == fixture.first.inventoryRevision && controller.inventorySourceSlot() == 65535 &&
		controller.inventoryOpen(), "the click uses exactly the held pocket on the merc and empties the cursor");
	CHECK(!controller.useHeldItem(view), "the used object left the cursor; receipt loss cannot replay the use");
	CHECK(controller.selectInventorySource(view,14) && controller.cycleInventoryPanel(view) &&
		controller.transferringInventory() && !controller.useHeldItem(view) && controller.inventorySourceSlot() == 14,
		"over a teammate's panel the body is his: the holder's item is not used on the holder");
}

// Stock's money button: only money held by the merc whose panel is up can be
// paid in, once, at the revision the player saw.
void TestHeldMoneyIsPaidIn()
{
	InventoryFixture fixture;
	fixture.first.slots[16]={16,300,1,100,CoopSession::CoopInventorySlotSupport::OrdinarySwappable,
		CoopSession::CoopInventoryStatusKind::Money,450};
	auto view = fixture.view();
	FullEngineCoopClientController controller; controller.synchronize(view);
	std::uint32_t amount = 7;
	CHECK(!controller.heldMoney(view, amount) && !controller.depositHeldMoney(view) && controller.openInventory(view) &&
		!controller.heldMoney(view, amount) && !controller.depositHeldMoney(view) && amount == 7, "nothing is held");
	CHECK(controller.selectInventorySource(view,14) && !controller.heldMoney(view, amount) && !controller.depositHeldMoney(view) &&
		controller.inventorySourceSlot() == 14 && amount == 7, "another item stays on the cursor");
	controller.closeInventory();
	CHECK(controller.openInventory(view) && controller.selectInventorySource(view,16) && controller.heldMoney(view, amount) &&
		amount == 450, "the money and its amount");
	const auto result = controller.depositHeldMoney(view);
	const auto* deposit = std::get_if<CoopSession::DepositMoneyTacticalIntent>(&result.payload);
	CHECK(result && result.actor == (TacticalEntityId{1,1}) && deposit && deposit->slot == 16 &&
		deposit->expectedInventoryRevision == fixture.first.inventoryRevision && controller.inventorySourceSlot() == 65535 &&
		controller.inventoryOpen(), "exactly that slot is paid in, and the cursor is empty");
	CHECK(!controller.depositHeldMoney(view), "a lost answer cannot pay twice");
	CHECK(controller.selectInventorySource(view,16) && controller.cycleInventoryPanel(view) && controller.transferringInventory() &&
		!controller.heldMoney(view, amount) && !controller.depositHeldMoney(view), "over a teammate's panel it is passed, not paid in");
}

// Stock's money boxes: an exact amount out of the account or off a pile, at the
// revision the player saw; the money that arrives is on the item cursor.
void TestMoneyIsTakenAndHeld()
{
	const auto money = [](std::uint16_t slot, std::uint32_t amount) {
		return CoopSession::CoopInventorySlotSummary{slot,300,1,100,CoopSession::CoopInventorySlotSupport::OrdinarySwappable,
			CoopSession::CoopInventoryStatusKind::Money,amount};
	};
	InventoryFixture fixture;
	fixture.first.slots[16] = money(16, 450);
	fixture.first.slots[20] = fixture.first.slots[21] = {};
	fixture.first.slots[20].slot = 20;
	fixture.first.slots[21].slot = 21;
	auto view = fixture.view();
	FullEngineCoopClientController controller; controller.synchronize(view);
	constexpr std::uint16_t account = CoopSession::TakeMoneyFromAccount;
	CHECK(!controller.moneyBoxAllowed(view) && !controller.takeMoney(view, account, 100), "not without the merc's panel");
	CHECK(controller.openInventory(view) && controller.moneyBoxAllowed(view) && controller.moneyIn(view, 16) == 450 &&
		controller.moneyIn(view, 14) == 0 && controller.moneyIn(view, 9999) == 0, "money and nothing else has an amount");
	CHECK(!controller.takeMoney(view, account, 0) && !controller.takeMoney(view, account, 15) &&
		!controller.takeMoney(view, account, 20010) && !controller.takeMoney(view, 16, 450) &&
		!controller.takeMoney(view, 14, 10), "nothing, odd amounts, too much, the whole pile and other items are no orders");
	CHECK(controller.selectInventorySource(view, 14) && !controller.moneyBoxAllowed(view) &&
		!controller.takeMoney(view, account, 100), "not with something on the cursor");
	controller.closeInventory();
	CHECK(controller.openInventory(view), "the panel is open again");
	const auto result = controller.takeMoney(view, account, 1130);
	const auto* take = std::get_if<CoopSession::TakeMoneyTacticalIntent>(&result.payload);
	CHECK(result && result.actor == (TacticalEntityId{1,1}) && take && take->slot == account && take->amount == 1130 &&
		take->expectedInventoryRevision == fixture.first.inventoryRevision && controller.inventorySourceSlot() == 65535,
		"the exact amount out of the account; nothing is held yet");
	controller.synchronize(view);
	CHECK(controller.inventorySourceSlot() == 65535, "nor before the merc has it");
	fixture.first.slots[21] = money(21, 1130);
	++fixture.first.inventoryRevision;
	view = fixture.view();
	controller.synchronize(view);
	CHECK(controller.inventorySourceSlot() == 21, "the money that arrived is on the cursor");
	controller.closeInventory();
	CHECK(controller.openInventory(view), "the panel is open for the split");
	const auto split = controller.takeMoney(view, 16, 200);
	take = std::get_if<CoopSession::TakeMoneyTacticalIntent>(&split.payload);
	CHECK(split && take && take->slot == 16 && take->amount == 200, "part of a pile");
	fixture.first.slots[16] = money(16, 250);
	fixture.first.slots[20] = {20,300,1,100,CoopSession::CoopInventorySlotSupport::OrdinarySwappable,
		CoopSession::CoopInventoryStatusKind::Money,190};
	++fixture.first.inventoryRevision;
	view = fixture.view();
	controller.synchronize(view);
	CHECK(controller.inventorySourceSlot() == 65535, "another amount is not what was asked for");
	fixture.first.slots[20] = money(20, 200);
	++fixture.first.inventoryRevision;
	view = fixture.view();
	controller.synchronize(view);
	CHECK(controller.inventorySourceSlot() == 65535, "and a later one is not taken for it");
}

void TestMoneyBoxCounts()
{
	using Box = FullEngineCoopClientMoneyBox;
	using Button = FullEngineCoopClientMoneyButton;
	using Press = FullEngineCoopClientMoneyPress;
	Box box;
	CHECK(!box.isOpen() && box.press(Button::Ten, false) == Press::Nothing, "a closed box does nothing");
	box.open({1,1}, Box::Account, 45000);
	CHECK(box.isOpen() && box.fromAccount() && box.press(Button::Hundred, true) == Press::Nothing && box.removing() == 0,
		"nothing to take off yet");
	for (int press = 0; press < 20; ++press) CHECK(box.press(Button::Thousand, false) == Press::Changed, "up to 20000");
	CHECK(box.press(Button::Ten, false) == Press::TooMuch && box.removing() == 20000 && box.remaining() == 25000,
		"stock's limit for the account");
	CHECK(box.press(Button::Hundred, true) == Press::Changed && box.removing() == 19900 &&
		box.press(Button::Ten, false) == Press::Changed && box.removing() == 19910, "down and up again");
	box.setTotal(30000);
	CHECK(box.removing() == 19910 && box.remaining() == 10090, "the amount stands while the account has it");
	box.setTotal(500);
	CHECK(box.removing() == 0 && box.remaining() == 500 && box.press(Button::Thousand, false) == Press::Nothing,
		"and starts again when it does not");
	CHECK(box.press(Button::Done, true) == Press::Nothing && box.press(Button::Done, false) == Press::Done, "Done is the left button");
	box.open({1,1}, 16, 45000);
	for (int press = 0; press < 45; ++press) (void)box.press(Button::Thousand, false);
	CHECK(!box.fromAccount() && box.removing() == 45000 && box.remaining() == 0, "a pile has no limit of its own");
	box.close();
	CHECK(!box.isOpen() && box.removing() == 0, "closed and forgotten");

	const auto place = FullEngineCoopClientMoneyBoxLayout::At(100, 400, true);
	CHECK(place.left == 215 && place.top == 401 && FullEngineCoopClientMoneyBoxLayout::At(100, 400, false).left == 314,
		"stock's two places over the panel");
	CHECK(place.buttonAt(344, 411) == Button::Thousand && place.buttonAt(378, 411) == Button::Hundred &&
		place.buttonAt(344, 443) == Button::Ten && place.buttonAt(411, 462) == Button::Done &&
		place.buttonAt(412, 462) == Button::None && place.buttonAt(344, 431) == Button::None &&
		place.buttonAt(343, 411) == Button::None, "the four buttons and nothing between them");
}

// 11.21: stock's item cursor over a teammate in the world passes the held
// object to him; the authority places it as stock's AutoPlaceObject does.
void TestHeldItemIsPassedByAClickOnATeammate()
{
	InventoryFixture fixture; auto view = fixture.view();
	FullEngineCoopClientController controller; controller.synchronize(view);
	CHECK(!controller.passTarget(view, {2,1}) && controller.openInventory(view) &&
		controller.selectInventorySource(view,14), "the panel down passes nothing; a pocket item is held");
	CHECK(controller.passTarget(view, {2,1}) && !controller.passTarget(view, {1,1}) &&
		!controller.passTarget(view, {8,1}) && !controller.passTarget(view, {7,700}),
		"only another of the player's mercs whose inventory this client holds");
	const auto result = controller.passHeldItem(view, {2,1});
	const auto* pass = std::get_if<CoopSession::TransferInventoryItemTacticalIntent>(&result.payload);
	CHECK(result && result.actor == (TacticalEntityId{1,1}) && pass && pass->target == (TacticalEntityId{2,1}) &&
		pass->sourceSlot == 14 && pass->destinationSlot == CoopSession::TransferInventoryItemAutoPlaceSlot &&
		pass->expectedInventoryRevision == fixture.first.inventoryRevision &&
		pass->expectedTargetInventoryRevision == fixture.second.inventoryRevision &&
		controller.inventorySourceSlot() == 65535,
		"the click passes exactly the held pocket for stock's placement and empties the cursor");
	CHECK(!controller.passHeldItem(view, {2,1}), "the passed object left the cursor; a lost receipt cannot pass it twice");
	{
		const bool held = controller.selectInventorySource(view,0);
		const auto armour = controller.passHeldItem(view, {2,1});
		const auto* request = std::get_if<CoopSession::TransferInventoryItemTacticalIntent>(&armour.payload);
		CHECK(held && armour && request && request->sourceSlot == 0 &&
			request->destinationSlot == CoopSession::TransferInventoryItemAutoPlaceSlot,
			"worn armour passes like anything the merc holds");
	}
}

// The held object is checked when it is dropped, not armed earlier: a stale
// private token, view or readiness refuses; where the merc stands, faces or
// how he is posed does not matter (stock drops at his feet whatever he does).
void TestInventoryDropRefusesStaleContextOnly()
{
	for (unsigned change = 0; change < 23; ++change)
	{
		if (change == 3 || change == 4) continue; // owner/assignment bookkeeping is the transfer's concern
		DropFixture fixture; auto view = fixture.view();
		FullEngineCoopClientController controller; controller.synchronize(view);
		CHECK(controller.openInventory(view) && controller.selectInventorySource(view,14),
			"drop fixture holds the pocket stack");
		bool refuses = true;
		switch (change)
		{
			case 0: ++fixture.first.inventoryRevision; break;
			case 1: ++fixture.first.baselineId; break;
			case 2: ++fixture.first.sessionEpoch; break;
			case 5: view.outstandingCommandId = 1; break;
			case 6: view.resynchronizing = true; break;
			case 7: fixture.snapshot = Snapshot(true,0,{},12); break;
			case 8: fixture.owners[0] = nullptr; break;
			case 9: view.snapshot = nullptr; break;
			case 10: fixture.first.slots[14] = {14,0,0,0,CoopSession::CoopInventorySlotSupport::Empty}; break;
			default:
			{
				auto actors = fixture.snapshot.actors(); auto& actor = actors[0]; auto turn = Turn(0);
				switch (change)
				{
					case 11: ++actor.grid; actor.presentation.worldXQ8 += TacticalWorldCellSize*TacticalWorldCoordinateScale;
						refuses = false; break;
					case 12: actor.level = 1; refuses = false; break;
					case 13: ++actor.direction; actor.presentation.animationDirection = actor.direction; refuses = false; break;
					case 14: actor.stance = TacticalStance::Crouched; refuses = false; break;
					case 15: ++actor.animation; refuses = false; break;
					case 16: ++actor.presentation.worldXQ8; refuses = false; break;
					case 17: ++actor.presentation.worldYQ8; refuses = false; break;
					case 18: actor.presentation.bodyType = 4; break;
					case 19: actor.life = 14; break;
					case 20: actor.actionPoints = 0; break;
					case 21: turn.activeTeam = 1; break;
					case 22: ++actor.presentation.heightAdjustment; refuses = false; break;
				}
				CHECK(TacticalWorldSnapshot::create(11,{160,160},{9,2,0,true},turn,std::move(actors),fixture.snapshot) ==
					TacticalSnapshotCreateError::None,"changed drop pose/readiness remains canonical public state");
			}
		}
		const auto result = controller.dropHeldItem(view);
		CHECK(static_cast<bool>(result) != refuses,
			refuses ? "a stale token, view or readiness refuses the drop" : "the merc's pose or tile does not stop a drop");
	}
}

void TestInventoryOrdinarySwapsArePureAndSlotBounded()
{
	InventoryFixture fixture;
	auto view=fixture.view();
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	CHECK(controller.openInventory(view) && controller.inventoryOpen(),
		"owned current-baseline inventory opens through normal controller state");
	const auto before=fixture.first;
	CHECK(!controller.selectInventorySource(view,6) && !controller.selectInventorySource(view,15) &&
		!controller.selectInventorySource(view,55) && !controller.selectInventorySource(view,65535),
		"empty, complex and out-of-range slots cannot become a movable item cursor");
	for (const std::uint16_t destination : {7,12,13})
	{
		CHECK(controller.selectInventorySource(view,14),"ordinary stack is held");
		const auto wear=controller.inventorySwap(view,destination);
		const auto* request=std::get_if<CoopSession::SwapInventorySlotsTacticalIntent>(&wear.payload);
		CHECK(wear && request && request->sourceSlot==14 && request->destinationSlot==destination && fixture.first==before,
			"worn gear, the sling and the sheath are places like any other; the server knows what fits");
	}
	CHECK(controller.selectInventorySource(view,7) && controller.inventorySourceSlot()==7 &&
		controller.selectInventorySource(view,7) && controller.inventorySourceSlot()==65535,
		"worn gear goes onto the item cursor and back");
	CHECK(controller.selectInventorySource(view,14) && controller.inventorySourceSlot()==14,
		"ordinary carried stack becomes only a local source-slot choice");
	for(std::uint16_t destination : {15,55,65535})
		CHECK(!controller.inventorySwap(view,destination) && controller.inventorySourceSlot()==14,
			"complex and out-of-range destinations are rejected without losing source");
	CHECK(!controller.inventorySwap(view,14) && controller.inventorySourceSlot()==14,
		"same-slot direct swap cannot generate a command");
	const auto equip=controller.inventorySwap(view,6);
	CHECK(equip && equip.actor==(TacticalEntityId{1,1}) &&
		std::holds_alternative<CoopSession::SwapInventorySlotsTacticalIntent>(equip.payload) &&
		controller.inventorySourceSlot()==65535,
		"equip to empty off-hand emits one typed authority request and clears local selection");
	const auto payload=std::get<CoopSession::SwapInventorySlotsTacticalIntent>(equip.payload);
	CHECK(payload.sourceSlot==14 && payload.destinationSlot==6 && payload.expectedInventoryRevision==51 &&
		fixture.first==before && fixture.snapshot.find({1,1})->actionPoints==20,
		"request carries exact private token and both slots without moving objects or predicting AP");
	CHECK(!controller.inventorySwap(view,6),"no selected source means no automatic second submission");
	CHECK(controller.selectInventorySource(view,5),"held item can be selected for unequip");
	const auto unequip=controller.inventorySwap(view,16);
	CHECK(unequip && std::get<CoopSession::SwapInventorySlotsTacticalIntent>(unequip.payload).destinationSlot==16 &&
		fixture.first==before,"hand-to-empty-pocket unequip is supported without local mutation");
	CHECK(controller.selectInventorySource(view,14),"ordinary stack can be reselected");
	const auto pocket=controller.inventorySwap(view,17);
	CHECK(pocket && std::get<CoopSession::SwapInventorySlotsTacticalIntent>(pocket.payload).sourceSlot==14 &&
		fixture.first.slots[14].count==2,"pocket-to-pocket operation preserves the entire stack on the client");
	CHECK(controller.selectInventorySource(view,14) && controller.selectInventorySource(view,14) &&
		controller.inventorySourceSlot()==65535,"clicking the selected source again cancels its local highlight");
}

void TestOrdinaryArmorAndFaceSwapsKeepTransferAndDropBounded()
{
	for (const std::uint16_t equipment : {0,1,2,3,4})
	{
		InventoryFixture fixture;
		fixture.first.slots[equipment] = {equipment,77,1,73,CoopSession::CoopInventorySlotSupport::OrdinarySwappable};
		auto view = fixture.view();
		FullEngineCoopClientController controller;
		controller.synchronize(view);
		const auto before = fixture.first;
		CHECK(controller.openInventory(view) && controller.selectInventorySource(view,equipment),
			"ordinary helmet, vest, legs and face equipment can be selected without local unequip");
		CHECK(!controller.beginInventoryTransfer(view) && !controller.selectInventoryRecipient(view,{2,1}) &&
			controller.inventorySourceSlot()==equipment && fixture.first==before,
			"worn equipment does not go into a chosen slot of somebody else");
		const auto remove = controller.inventorySwap(view,16);
		const auto* request = std::get_if<CoopSession::SwapInventorySlotsTacticalIntent>(&remove.payload);
		CHECK(remove && request && request->sourceSlot==equipment && request->destinationSlot==16 &&
			request->expectedInventoryRevision==51 && fixture.first==before,
			"ordinary worn equipment removal emits one exact-revision native swap request");
		CHECK(controller.selectInventorySource(view,14),"ordinary carried source can request native equipment placement");
		const auto equip = controller.inventorySwap(view,equipment);
		CHECK(equip && std::get<CoopSession::SwapInventorySlotsTacticalIntent>(equip.payload).destinationSlot==equipment &&
			fixture.first==before,"server alone validates armor class, face compatibility and whole-stack capacity");
		fixture.first.slots[equipment].support = CoopSession::CoopInventorySlotSupport::UnsupportedComplex;
		CHECK(!controller.selectInventorySource(view,equipment) && controller.selectInventorySource(view,14) &&
			!controller.inventorySwap(view,equipment),"complex worn objects still cannot be moved or overwritten");
		controller.closeInventory();
		CHECK(controller.openInventory(view) && controller.selectInventorySource(view,14) && controller.beginInventoryTransfer(view) &&
			!controller.inventoryTransfer(view,controller.inventoryRecipient(),equipment),
			"giving into armor or face equipment stays outside the hand/pocket transfer scope");
	}
}

// Stock's item cursor for the gestures: anything hangs on it, for as long as it lies in its
// pocket as it did, and the panel behind it may be anybody's.
void TestAnyItemHangsOnTheCursorWhileItLiesThere()
{
	InventoryFixture fixture;
	auto view = fixture.view();
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	CHECK(!controller.holdItem(view, 14, 1), "not without the panel");
	CHECK(controller.openInventory(view) && !controller.selectInventorySource(view, 15) && controller.holdItem(view, 15, 1),
		"an item the plain moves do not know can be held");
	CHECK(controller.inventorySourceSlot() == 15 && controller.inventoryHeldCount() == 1 && !controller.heldItemOrdinary(view),
		"and is told apart from the plain ones");
	CHECK(!controller.holdItem(view, 16, 1) && !controller.holdItem(view, 14, 3) && !controller.holdItem(view, 14, 2, 1) &&
		!controller.holdItem(view, 14, 1, 2) && !controller.holdItem(view, 14, 1, CoopSession::AnyObjectOfStack, 46) &&
		!controller.holdItem(view, 55, 1) && controller.inventorySourceSlot() == 15,
		"never what is not there, and what is held stays");
	CHECK(controller.holdItem(view, 14, 1, 1, 45) && controller.inventoryHeldObject() == 1 && controller.heldItemOrdinary(view),
		"one exact object of a stack");
	// News about something else: the item stays on the cursor.
	++fixture.first.inventoryRevision;
	fixture.first.slots[16] = {16, 30, 1, 90, CoopSession::CoopInventorySlotSupport::OrdinarySwappable};
	controller.synchronize(view);
	CHECK(controller.inventorySourceSlot() == 14 && controller.inventoryHeldCount() == 1 && controller.heldItemOrdinary(view),
		"news about another pocket does not take it away");
	// Any other merc of this player may stand behind the cursor.
	CHECK(controller.selectInventoryRecipient(view, {2,1}) && controller.transferringInventory() &&
		(controller.inventoryDisplayActor() == TacticalEntityId{2, 1}) && !controller.heldItemOrdinary(view), "with the panel of a teammate");
	++fixture.second.inventoryRevision;
	++fixture.first.inventoryRevision;
	controller.synchronize(view);
	CHECK(controller.transferringInventory() && controller.inventorySourceSlot() == 14, "news about either does not close it");
	// A teammate's shot stops the orders for a moment, and the enemy's turn ends all.
	const TacticalWorldSnapshot before = fixture.snapshot;
	fixture.snapshot = Snapshot(true, 0, {}, 11, true);
	view = fixture.view();
	controller.synchronize(view);
	CHECK(controller.transferringInventory() && controller.inventorySourceSlot() == 14 && !controller.actionsEnabled(view),
		"a shot of somebody else does not take it off the cursor");
	fixture.snapshot = before;
	view = fixture.view();
	CHECK(controller.cycleInventoryPanel(view) && !controller.transferringInventory() && controller.inventorySourceSlot() == 14 &&
		(controller.inventoryDisplayActor() == TacticalEntityId{1, 1}), "Space goes round to the holder again");
	CHECK(controller.selectInventoryRecipient(view, {2,1}), "once more to the other");
	controller.letGoOfHeldItem();
	CHECK(controller.inventorySourceSlot() == 65535 && controller.inventoryHeldCount() == 0 && !controller.transferringInventory() &&
		controller.inventoryShown() && (controller.inventoryDisplayActor() == TacticalEntityId{1, 1}), "let go: back in its pocket, the holder's panel up");
	// Somebody else took it or used it: the cursor is empty.
	CHECK(controller.holdItem(view, 14, 2), "all of the stack");
	++fixture.first.inventoryRevision;
	fixture.first.slots[14].count = 1;
	controller.synchronize(view);
	CHECK(controller.inventorySourceSlot() == 65535 && controller.inventoryShown(), "what changed is not on the cursor any more");
	CHECK(controller.holdItem(view, 14, 1), "what is left of it");
	fixture.snapshot = Snapshot(true, 0, {}, 11, true);
	view = fixture.view();
	controller.synchronize(view);
	CHECK(controller.inventorySourceSlot() == 14 && !controller.heldItemOrdinary(view) && !controller.useHeldItem(view),
		"held on during a shot, and no order goes with it");
	fixture.snapshot = Snapshot(true, 1);
	view = fixture.view();
	controller.synchronize(view);
	CHECK(controller.inventorySourceSlot() == 65535, "with the turn it goes back into its pocket");
	fixture.snapshot = before;
	const auto pending = fixture.view(77);
	CHECK(!controller.holdItem(pending, 14, 1), "nothing is lifted while an order is under way");
}

void TestInventoryModalControlsAndBusyInspection()
{
	InventoryFixture fixture;
	auto view=fixture.view();
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	CHECK(controller.beginDestinationEntry(view) && controller.appendDestinationDigit(9) &&
		controller.openInventory(view) && !controller.enteringDestination(),
		"inventory entry cancels pending numeric movement");
	CHECK(controller.beginAttackTargeting(view) && !controller.inventoryOpen() &&
		controller.openInventory(view) && !controller.targetingAttack(),
		"explicit modal changes cancel previous inventory/fire targeting rather than leak modes");
	CHECK(controller.beginDoorSelection(view) && !controller.inventoryOpen() &&
		controller.openInventory(view) && !controller.selectingDoor(),
		"inventory entry cancels door targeting and preserves modal exclusivity");
	CHECK(!controller.moveToGrid(view,1010,0) && !controller.submitRelativeMove(view,0,1,0) &&
		!controller.face(view,2) && !controller.stance(view,CoopSession::TacticalIntentStance::Prone) &&
		!controller.stop(view) && !controller.endTurn(view) && !controller.reload(view) &&
		!controller.beginFirstAid(view,{2,1}),
		"open inventory suppresses terrain/tactical intents rather than becoming a local simulation path");
	CHECK(controller.selectInventorySource(view,14),"source selected before outstanding request appears");
	auto pending=fixture.view(77);
	controller.synchronize(pending);
	CHECK(controller.inventoryOpen() && controller.inventorySourceSlot()==65535 &&
		!controller.selectInventorySource(pending,14) && !controller.inventorySwap(pending,6),
		"pending command retains inspectable panel but clears source and prevents another operation");
	controller.closeInventory();
	CHECK(controller.openInventory(pending),"inventory can be opened read-only while a receipt is outstanding");
	fixture.snapshot=Snapshot(true,1);
	view=fixture.view();
	controller.synchronize(view);
	CHECK(controller.inventoryOpen() && !controller.actionsEnabled(view) &&
		!controller.selectInventorySource(view,14),"enemy turn keeps inventory inspection, not equip authority");
	controller.closeInventory();
	CHECK(controller.openInventory(view),"enemy turn permits opening the owned inventory for inspection");
	fixture.snapshot=Snapshot(true,0,{},11,true);
	view=fixture.view();
	controller.synchronize(view);
	CHECK(controller.inventoryOpen() && !controller.selectInventorySource(view,14),
		"native command gate permits read-only panel but blocks item requests");
	fixture.snapshot=Snapshot();
	view=fixture.view();
	controller.synchronize(view);
	CHECK(controller.inventoryOpen() && controller.selectInventorySource(view,14),
		"new ordinary player phase recovers selection only after the real gate clears");
	controller.closeInventory();
	CHECK(!controller.inventoryOpen() && controller.inventorySourceSlot()==65535 && controller.moveToGrid(view,1010,0),
		"explicit close drops all inventory selection and restores ordinary typed movement");
}

void TestInventoryInspectionNeverBecomesASwapCursor()
{
	InventoryFixture fixture;
	fixture.first.slots[7].support = CoopSession::CoopInventorySlotSupport::UnsupportedComplex;
	auto view=fixture.view();
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	CHECK(controller.openInventory(view) && controller.inventoryInspectedSlot()==65535,
		"fresh owner inventory starts with no retained inspected item");
	const auto before=fixture.first;
	CHECK(controller.inspectInventorySlot(view,15) && controller.inventoryInspectedSlot()==15 &&
		controller.inventorySourceSlot()==65535 && !controller.selectInventorySource(view,15) &&
		!controller.inventorySwap(view,6),
		"complex stack can be inspected without selecting or submitting a swap");
	CHECK(controller.inspectInventorySlot(view,7) && controller.inventoryInspectedSlot()==7 &&
		!controller.selectInventorySource(view,7) && controller.inventorySourceSlot()==65535,
		"worn gear that holds something unsupported can expose its details without equipment authority");
	CHECK(!controller.inspectInventorySlot(view,6) && !controller.inspectInventorySlot(view,55) &&
		!controller.inspectInventorySlot(view,65535) && controller.inventoryInspectedSlot()==7,
		"empty and out-of-range clicks cannot invent or replace inspected item details");
	CHECK(controller.selectInventorySource(view,14) && controller.inventoryInspectedSlot()==14 &&
		controller.inventorySourceSlot()==14,"ordinary source selection also inspects the same item");
	CHECK(controller.inspectInventorySlot(view,15) && !controller.inventorySwap(view,15) &&
		controller.inventoryInspectedSlot()==15 && controller.inventorySourceSlot()==14,
		"clicked unsupported destination inspects its contents without silently forgetting a live source");
	CHECK(controller.inspectInventorySlot(view,7) && !controller.inventorySwap(view,7) &&
		controller.inventoryInspectedSlot()==7 && controller.inventorySourceSlot()==14 &&
		fixture.first==before && fixture.snapshot.find({1,1})->actionPoints==20,
		"inspection and invalid destination clicks never mutate private items or public action points");
	CHECK(controller.selectInventorySource(view,14) && controller.inventorySourceSlot()==65535 &&
		controller.inventoryInspectedSlot()==14,
		"canceling a swap source still permits reading that item's details");
	auto pending=fixture.view(77);
	CHECK(controller.inspectInventorySlot(pending,15) && !controller.selectInventorySource(pending,14),
		"pending command permits inspection but cannot open a second operation");
	controller.synchronize(pending);
	CHECK(controller.inventoryInspectedSlot()==15 && controller.inventorySourceSlot()==65535,
		"outstanding-command synchronization does not erase read-only inspection");
	fixture.snapshot=Snapshot(true,1);
	view=fixture.view();
	CHECK(controller.inspectInventorySlot(view,0) && !controller.inventorySwap(view,6),
		"enemy turn allows owned equipment inspection without command authority");
	controller.synchronize(view);
	CHECK(controller.inventoryInspectedSlot()==0,"enemy phase retains current inspected item details");
	fixture.snapshot=Snapshot(true,0,{},11,true);
	view=fixture.view();
	CHECK(controller.inspectInventorySlot(view,14) && !controller.selectInventorySource(view,14),
		"native busy gate also remains inspectable without permitting swaps");
	controller.closeInventory();
	CHECK(controller.inventoryInspectedSlot()==65535 && !controller.inspectInventorySlot(view,0),
		"closing the panel revokes inspection as well as the selected source");
	for(const bool remove : {false,true})
	{
		CHECK(controller.openInventory(view) && controller.inspectInventorySlot(view,15),
			"inspection fixture begins with a currently occupied complex slot");
		if(remove)fixture.first.slots.resize(15);
		else fixture.first.slots[15]={15,0,0,0,CoopSession::CoopInventorySlotSupport::Empty};
		controller.synchronize(view);
		CHECK(controller.inventoryOpen() && controller.inventoryInspectedSlot()==65535,
			"slot removal or empty replacement clears stale inspection even before a private token changes");
		fixture.first=before;
	}
}

void TestInventoryContextChangesRevokeRetainedChoices()
{
	for(unsigned change=0;change<11;++change)
	{
		InventoryFixture fixture;
		auto view=fixture.view();
		FullEngineCoopClientController controller;
		controller.synchronize(view);
		CHECK(controller.openInventory(view) && controller.selectInventorySource(view,14),"context fixture opens selected item");
		switch(change)
		{
			case 0: ++fixture.first.inventoryRevision; break;
			case 1: ++fixture.first.baselineId; break;
			case 2: ++fixture.first.sessionEpoch; break;
			case 3: fixture.owners[0]=nullptr; break;
			case 4: view.resynchronizing=true; break;
			case 5: fixture.snapshot=Snapshot(true,0,{},12); fixture.first.worldGeneration=12; break;
			case 6: fixture.assigned[0]={9,1}; break;
			case 7: ++fixture.first.actor.incarnation; break;
			case 8: view.snapshot=nullptr; break;
			case 9: fixture.first.baselineId=0; break;
			case 10: fixture.first.slots[14].slot=15; break;
		}
		CHECK(!controller.inventorySwap(view,6),
			"source operation fails immediately on private token/context change, even before synchronize");
		if(change!=0)CHECK(!controller.inspectInventorySlot(view,15),
			"lost session/baseline/world/assignment or resync rejects a new inspection before synchronize");
		controller.synchronize(view);
		CHECK(controller.inventorySourceSlot()==65535 && controller.inventoryInspectedSlot()==65535 &&
			(change==0 ? controller.inventoryOpen() : !controller.inventoryOpen()),
			"private revision clears source; baseline/session/actor/world/assignment/resync replacements close the panel");
		if(change==0)
			CHECK(controller.selectInventorySource(view,14) && controller.inventorySwap(view,6),
				"a new explicit selection may use the refreshed private token; no prior request is replayed");
	}
	InventoryFixture fixture;
	auto view=fixture.view();
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	CHECK(controller.openInventory(view) && controller.selectInventorySource(view,14) &&
		controller.selectActor(view,{2,1}) && !controller.inventoryOpen() && controller.inventorySourceSlot()==65535 &&
		controller.inventoryInspectedSlot()==65535,
		"selecting another exact owned actor closes previous owner's inventory rather than carrying its source over");
	CHECK(controller.openInventory(view) && controller.selectPrevious(view) && !controller.inventoryOpen(),
		"relative roster selection also revokes inventory modal context");
	fixture.owners={nullptr,nullptr,nullptr};
	CHECK(!controller.openInventory(view),"no admitted owner state cannot open a client-local inventory fallback");
}

void TestInventoryTransferUsesBothPrivateRevisionsWithoutMutation()
{
	InventoryFixture fixture;
	fixture.second.inventoryRevision = 63;
	auto view = fixture.view();
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	CHECK(controller.openInventory(view) && !controller.beginInventoryTransfer(view) &&
		controller.inventoryNotice()[0], "give without a selected item provides a visible explanation");
	CHECK(controller.selectInventorySource(view,14) && controller.beginInventoryTransfer(view) &&
		controller.inventoryRecipient() == (TacticalEntityId{2,1}) &&
		controller.inventoryDisplayActor() == (TacticalEntityId{2,1}) &&
		controller.selectedActor() == (TacticalEntityId{1,1}),
		"give opens the owned recipient inventory while the source merc remains selected");
	const auto first = fixture.first;
	const auto second = fixture.second;
	CHECK(!controller.selectInventorySource(view,5) && !controller.inspectInventorySlot(view,5) &&
		!controller.inventorySwap(view,6), "recipient view cannot select or swap a source merc's slots");
	for (std::uint16_t slot : {0,5,7,15,55,65535})
		CHECK(!controller.clickInventorySlot(view,slot) && controller.transferringInventory() &&
			controller.inventorySourceSlot() == 14,
			"other items, complex and unsupported destinations leave the same whole-stack transfer selected");
	CHECK(controller.selectNextInventoryRecipient(view) && controller.selectNextInventoryRecipient(view,false) &&
		controller.inventoryRecipient() == (TacticalEntityId{2,1}), "recipient cycling skips source and unavailable actors");
	const auto result = controller.clickInventorySlot(view,6);
	CHECK(result && result.actor == (TacticalEntityId{1,1}) &&
		std::holds_alternative<CoopSession::TransferInventoryItemTacticalIntent>(result.payload),
		"empty recipient off-hand click emits one exact typed give intent");
	if (result)
	{
		const auto& intent = std::get<CoopSession::TransferInventoryItemTacticalIntent>(result.payload);
		CHECK(intent.target == (TacticalEntityId{2,1}) && intent.sourceSlot == 14 && intent.destinationSlot == 6 &&
			intent.expectedInventoryRevision == 51 && intent.expectedTargetInventoryRevision == 63,
			"give binds both actor inventories independently, not just public world revision");
	}
	CHECK(fixture.first == first && fixture.second == second && fixture.snapshot.find({1,1})->actionPoints == 20 &&
		fixture.snapshot.find({2,1})->actionPoints == 20 && !controller.transferringInventory() &&
		controller.inventorySourceSlot() == 65535 && !controller.inventoryTransfer(view,{2,1},6),
		"submission clears presentation choices without changing either inventory/AP or automatically resubmitting");
	CHECK(controller.selectInventorySource(view,14) && controller.selectInventoryRecipient(view,{2,1}),
		"explicit recipient entry supports test-driver and mouse-independent input");
	controller.cancelInventoryTransfer();
	CHECK(controller.inventoryOpen() && !controller.transferringInventory() && controller.inventorySourceSlot() == 65535 &&
		fixture.first == first && fixture.second == second && !controller.moveToGrid(view,1010,0),
		"Esc cancellation returns to source inventory with no drop, transfer or movement");
}

void TestInventoryTransferAndDropFollowInterruptEligibility()
{
	// During an active interrupt the authority admits an inventory action only
	// when every AP-spending actor is interrupt-eligible; Resolving admits none.
	struct Case { TacticalInterruptPhase phase; bool sourceEligible, recipientEligible, transfer, drop; };
	const Case cases[] = {
		{TacticalInterruptPhase::Active, true, true, true, true},
		{TacticalInterruptPhase::Active, true, false, false, true},
		{TacticalInterruptPhase::Active, false, true, false, false},
		// Eligibility is only representable during an active interrupt.
		{TacticalInterruptPhase::Resolving, false, false, false, false},
	};
	for (const auto& test : cases)
	{
		DropFixture fixture;
		auto actors = fixture.snapshot.actors();
		for (auto& actor : actors)
			actor.interruptActionEligible = actor.id == TacticalEntityId{1,1} ? test.sourceEligible :
				actor.id == TacticalEntityId{2,1} ? test.recipientEligible : false;
		CHECK(TacticalWorldSnapshot::create(11, {160,160}, {9,2,0,true},
			Turn(0, false, test.phase, 5), std::move(actors), fixture.snapshot) == TacticalSnapshotCreateError::None,
			"interrupt inventory fixture snapshot is valid");
		auto view = fixture.view();
		FullEngineCoopClientController controller; controller.synchronize(view);
		// The interrupt selected a merc who may act; the player picks the source.
		CHECK(controller.selectActor(view,{1,1}), "the source is selected");
		const bool opened = controller.openInventory(view) && controller.selectInventorySource(view,14);
		const bool transfer = opened && controller.beginInventoryTransfer(view) &&
			controller.inventoryRecipient() == (TacticalEntityId{2,1});
		CHECK(transfer == test.transfer,
			"transfer during an interrupt requires both actors to be interrupt-eligible and never runs while resolving");
		if (transfer)
		{
			const auto result = controller.clickInventorySlot(view,6);
			CHECK(result && std::holds_alternative<CoopSession::TransferInventoryItemTacticalIntent>(result.payload),
				"eligible interrupt transfer emits one exact typed give intent");
		}
		controller.cancelInventoryTransfer();
		const bool drop = (controller.inventoryOpen() || controller.openInventory(view)) &&
			controller.selectInventorySource(view,14) && static_cast<bool>(controller.dropHeldItem(view));
		CHECK(drop == test.drop,
			"drop during an interrupt requires the selected actor to be interrupt-eligible and never runs while resolving");
	}
}

void TestInventoryTransferInvalidatesBothContexts()
{
	for (unsigned change = 0; change < 15; ++change)
	{
		InventoryFixture fixture;
		auto view = fixture.view();
		FullEngineCoopClientController controller;
		controller.synchronize(view);
		CHECK(controller.openInventory(view) && controller.selectInventorySource(view,14) &&
			controller.beginInventoryTransfer(view), "transfer context fixture starts with source and exact recipient");
		switch (change)
		{
			case 0: ++fixture.first.inventoryRevision; break;
			case 1: ++fixture.second.inventoryRevision; break;
			case 2: ++fixture.second.baselineId; break;
			case 3: ++fixture.second.sessionEpoch; break;
			case 4: fixture.second.owner[0] = 2; break;
			case 5: fixture.owners[1] = nullptr; break;
			case 6: fixture.assigned[1] = {2,2}; break;
			case 7: fixture.assigned[2] = {9,1}; break;
			case 8: view.outstandingCommandId = 7; break;
			case 9: view.resynchronizing = true; break;
			case 10: fixture.snapshot = Snapshot(true,0,{},12); break;
			case 11: ++fixture.first.baselineId; break;
			case 12: ++fixture.first.sessionEpoch; break;
			case 13: fixture.first.owner[0] = fixture.second.owner[0] = 2; break;
			case 14: fixture.snapshot = Snapshot(true,1); break;
		}
		CHECK(!controller.inventoryTransfer(view,{2,1},6) && !controller.selectNextInventoryRecipient(view),
			"stale source, target, session, world, assignment and busy states fail before synchronization");
		controller.synchronize(view);
		CHECK(!controller.transferringInventory() && controller.inventorySourceSlot() == 65535 &&
			controller.inventoryInspectedSlot() == 65535,
			"synchronization invalidates both retained choices without replaying the transfer");
	}
}

void TestInventoryTransferRecipientsAreOwnedReadyHumans()
{
	for (unsigned change = 0; change < 10; ++change)
	{
		InventoryFixture fixture;
		auto actors = fixture.snapshot.actors();
		switch (change)
		{
			case 0: actors[1].life = 14; break;
			case 1: actors[1].presentation.bodyType = 4; break;
			case 2: actors[1].grid += 5; break;
			case 3: actors[1].level = 1; break;
			case 4: actors[1].actionPoints = 2; break;
			case 5: actors[0].actionPoints = 2; break;
			case 6: actors[1].medicalService.receivingCount = 1; break;
			case 7: actors[0].medicalService.providing = true; break;
			case 8: fixture.owners[1] = nullptr; break;
			case 9: fixture.second.owner[0] = 2; break;
		}
		CHECK(TacticalWorldSnapshot::create(11,{160,160},{9,2,0,true},Turn(0),
			std::move(actors),fixture.snapshot) == TacticalSnapshotCreateError::None,
			"recipient rejection fixture is a valid public snapshot");
		auto view = fixture.view();
		FullEngineCoopClientController controller;
		controller.synchronize(view);
		CHECK(controller.openInventory(view) && controller.selectInventorySource(view,14) &&
			!controller.selectInventoryRecipient(view,{1,1}) && !controller.selectInventoryRecipient(view,{3,1}) &&
			!controller.selectInventoryRecipient(view,{2,2}) && !controller.beginInventoryTransfer(view) &&
			!controller.transferringInventory() && controller.inventorySourceSlot() == 14 && controller.inventoryNotice()[0],
			"give rejects self, hostile/unassigned/reincarnated, unready, remote, nonhuman or differently owned recipients");
	}
}

// Stock's item cursor takes one of a stack with a click and all of it with
// Shift, puts it down as often as there is something left, and joins what lies
// there of the same kind. What finds no room, and what made room, is held next.
void TestStackIsSplitMergedAndPutDown()
{
	const auto stack = [](std::uint16_t slot, std::uint16_t item, std::uint8_t count) {
		return CoopSession::CoopInventorySlotSummary{slot,item,count,99,CoopSession::CoopInventorySlotSupport::OrdinarySwappable};
	};
	const auto swapOf = [](const FullEngineCoopClientIntentRequest& request) {
		const auto* swap = std::get_if<CoopSession::SwapInventorySlotsTacticalIntent>(&request.payload);
		return request && swap ? *swap : CoopSession::SwapInventorySlotsTacticalIntent{};
	};
	InventoryFixture fixture;
	fixture.first.slots[14] = stack(14, 45, 5);
	fixture.first.slots[16] = stack(16, 45, 3);
	auto view = fixture.view();
	FullEngineCoopClientController controller; controller.synchronize(view);
	const auto changed = [&] { ++fixture.first.inventoryRevision; view = fixture.view(); controller.synchronize(view); };
	CHECK(controller.openInventory(view) && !controller.clickInventorySlot(view, 14) &&
		controller.inventorySourceSlot() == 14 && controller.inventoryHeldCount() == 1, "a click takes one");
	CHECK(!controller.clickInventorySlot(view, 14) && controller.inventorySourceSlot() == 65535 &&
		controller.inventoryHeldCount() == 0, "the same pocket again puts it back");
	CHECK(!controller.clickInventorySlot(view, 14, true) && controller.inventoryHeldCount() == 5, "with Shift it takes all");
	CHECK(swapOf(controller.clickInventorySlot(view, 17)).part == CoopSession::HeldStackPart{},
		"the whole stack goes by the order for whole slots");
	CHECK(!controller.selectInventorySource(view, 14, 6) && !controller.selectInventorySource(view, 14, 2, 1) &&
		!controller.selectInventorySource(view, 14, 1, 5) && controller.inventorySourceSlot() == 65535,
		"nobody holds more than there is, or an object that is not there");

	(void)controller.clickInventorySlot(view, 14);
	auto swap = swapOf(controller.clickInventorySlot(view, 17));
	CHECK(swap.sourceSlot == 14 && swap.destinationSlot == 17 &&
		swap.part == (CoopSession::HeldStackPart{1}) && swap.expectedInventoryRevision == 51,
		"one goes into an empty pocket");
	fixture.first.slots[14] = stack(14, 45, 4);
	fixture.first.slots[17] = stack(17, 45, 1);
	changed();
	CHECK(controller.inventorySourceSlot() == 65535, "then nothing is held");

	(void)controller.clickInventorySlot(view, 14, true);
	swap = swapOf(controller.clickInventorySlot(view, 16));
	CHECK(swap.part == (CoopSession::HeldStackPart{4}), "onto the same item the held ones join it");
	fixture.first.slots[14] = stack(14, 45, 2);
	fixture.first.slots[16] = stack(16, 45, 5);
	changed();
	CHECK(controller.inventorySourceSlot() == 14 && controller.inventoryHeldCount() == 2,
		"those that found no room stay on the cursor");
	(void)controller.clickInventorySlot(view, 14);

	(void)controller.clickInventorySlot(view, 14);
	swap = swapOf(controller.clickInventorySlot(view, 5));
	CHECK(swap.part == (CoopSession::HeldStackPart{1}) && swap.destinationSlot == 5, "one changes places with another item");
	fixture.first.slots[14] = stack(14, 45, 1);
	fixture.first.slots[5] = stack(5, 45, 1);
	fixture.first.slots[18] = stack(18, 24, 1);
	changed();
	CHECK(controller.inventorySourceSlot() == 18 && controller.inventoryHeldCount() == 1, "which then hangs on the cursor");
	(void)controller.clickInventorySlot(view, 18);

	fixture.first.slots[14] = stack(14, 45, 5);
	changed();
	(void)controller.clickInventorySlot(view, 14, true);
	(void)controller.clickInventorySlot(view, 16);
	view = fixture.view(77);
	controller.synchronize(view);
	view = fixture.view();
	controller.synchronize(view);
	fixture.first.slots[14] = stack(14, 45, 3);
	changed();
	CHECK(controller.inventorySourceSlot() == 65535, "a refused order leaves nothing to wait for");

	CHECK(controller.selectInventorySource(view, 14, 1, 2) && controller.inventoryHeldObject() == 2, "the popup gives the one clicked");
	const auto off = controller.dropHeldItem(view);
	const auto* drop = std::get_if<CoopSession::DropInventoryItemTacticalIntent>(&off.payload);
	CHECK(off && drop && drop->part == (CoopSession::HeldStackPart{1, 2}), "exactly that one drops");
	(void)controller.clickInventorySlot(view, 14);
	const auto gift = controller.giveHeldItem(view, {7,700});
	const auto* give = std::get_if<CoopSession::GiveItemTacticalIntent>(&gift.payload);
	CHECK(gift && give && give->part == (CoopSession::HeldStackPart{1}), "one is given");
	(void)controller.clickInventorySlot(view, 14);
	const auto thrown = controller.passHeldItem(view, {2,1});
	const auto* pass = std::get_if<CoopSession::TransferInventoryItemTacticalIntent>(&thrown.payload);
	CHECK(thrown && pass && pass->part == (CoopSession::HeldStackPart{1}), "one is passed");
	CHECK(!controller.clickInventorySlot(view, 14) && controller.selectInventoryRecipient(view, {2,1}),
		"one is held over a teammate's panel");
	const auto across = controller.clickInventorySlot(view, 14);
	pass = std::get_if<CoopSession::TransferInventoryItemTacticalIntent>(&across.payload);
	CHECK(across && pass && pass->destinationSlot == 14 && pass->part == (CoopSession::HeldStackPart{1}),
		"and joins the same item there");
	(void)controller.clickInventorySlot(view, 14, true);
	const auto fitted = controller.attachInventoryItem(view, 14, 7);
	const auto* attach = std::get_if<CoopSession::AttachItemTacticalIntent>(&fitted.payload);
	CHECK(fitted && attach && attach->object == CoopSession::AnyObjectOfStack, "one of the held ones is fitted");
	fixture.first.slots[14] = stack(14, 45, 2);
	changed();
	CHECK(controller.inventorySourceSlot() == 14 && controller.inventoryHeldCount() == 2, "the others stay on the cursor");
}

// Stock's click on an attachment, and on the robot with ammunition held.
void TestAttachmentComesOffAndTheRobotIsReloaded()
{
	InventoryFixture fixture;
	fixture.first.attachments = {{5, 0, 1, 210, 80}, {5, 0, 3, 211, 90}};
	fixture.first.slots[17] = {17,72,3,30,CoopSession::CoopInventorySlotSupport::OrdinarySwappable,
		CoopSession::CoopInventoryStatusKind::AmmoRounds,90};
	auto view = fixture.view();
	FullEngineCoopClientController controller; controller.synchronize(view);
	CHECK(!controller.detachAttachment(view, 5, 0, 1) && controller.openInventory(view), "not without the merc's panel");
	CHECK(!controller.detachAttachment(view, 5, 0, 0) && !controller.detachAttachment(view, 5, 1, 1) &&
		!controller.detachAttachment(view, 14, 0, 1), "only what the server told is there");
	CHECK(controller.selectInventorySource(view, 14) && !controller.detachAttachment(view, 5, 0, 1) &&
		controller.selectInventorySource(view, 14), "not with something on the cursor");
	const auto off = controller.detachAttachment(view, 5, 0, 3);
	const auto* detach = std::get_if<CoopSession::DetachItemTacticalIntent>(&off.payload);
	CHECK(off && off.actor == (TacticalEntityId{1,1}) && detach && detach->slot == 5 && detach->object == 0 &&
		detach->attachment == 3 && detach->item == 211 && detach->destinationSlot == CoopSession::DetachItemFreePlace &&
		detach->expectedInventoryRevision == 51, "exactly the attachment the player saw comes off");
	fixture.first.attachments.pop_back();
	fixture.first.slots[20] = {20,211,1,90,CoopSession::CoopInventorySlotSupport::OrdinarySwappable};
	++fixture.first.inventoryRevision;
	view = fixture.view();
	controller.synchronize(view);
	CHECK(controller.inventorySourceSlot() == 20, "and hangs on the cursor");
	(void)controller.clickInventorySlot(view, 20);

	CHECK(!controller.heldAmmunition(view) && !controller.reloadRobot(view, {2,1}) &&
		controller.selectInventorySource(view, 14) && !controller.heldAmmunition(view) && !controller.reloadRobot(view, {2,1}) &&
		controller.selectInventorySource(view, 14), "only with ammunition held");
	CHECK(!controller.clickInventorySlot(view, 17, true) && controller.heldAmmunition(view) &&
		!controller.reloadRobot(view, {1,1}) && !controller.reloadRobot(view, {7,700}) && !controller.reloadRobot(view, {}) &&
		controller.inventorySourceSlot() == 17, "nobody else is a robot of ours");
	const auto load = controller.reloadRobot(view, {2,1});
	const auto* robot = std::get_if<CoopSession::ReloadRobotTacticalIntent>(&load.payload);
	CHECK(load && load.actor == (TacticalEntityId{1,1}) && robot && robot->target == (TacticalEntityId{2,1}) &&
		robot->sourceSlot == 17 && robot->object == CoopSession::AnyObjectOfStack && robot->expectedInventoryRevision == 52 &&
		controller.inventorySourceSlot() == 65535, "one magazine for its gun");
	fixture.first.slots[17] = {17,72,2,30,CoopSession::CoopInventorySlotSupport::OrdinarySwappable,
		CoopSession::CoopInventoryStatusKind::AmmoRounds,60};
	++fixture.first.inventoryRevision;
	view = fixture.view();
	controller.synchronize(view);
	CHECK(controller.inventorySourceSlot() == 17 && controller.inventoryHeldCount() == 2, "the other two stay on the cursor");

	// From afar the merc walks beside the robot first, and the order goes once more there.
	const auto pocket = fixture.first.slots[17];
	const auto again = controller.reloadRobotAgain(view, *robot, pocket);
	const auto* const second = std::get_if<CoopSession::ReloadRobotTacticalIntent>(&again.payload);
	CHECK(again && again.actor == load.actor && second && second->target == robot->target && second->sourceSlot == 17 &&
		second->object == robot->object && second->expectedInventoryRevision == 53,
		"the same magazine, for the inventory as it is by now");
	auto loaded = pocket;
	++loaded.count;
	CHECK(!controller.reloadRobotAgain(view, *robot, loaded) && !controller.reloadRobotAgain(view, *robot, {}),
		"but no second one when the first has left the pocket");
	view.outstandingCommandId = 77;
	CHECK(!controller.reloadRobotAgain(view, *robot, pocket), "nor while another order waits for its answer");
}

// Stock's pickup menu: what is where, what is chosen, and the pile told again.
void TestPickupMenuChoosesFromThePile()
{
	using Menu = FullEngineCoopClientPickupMenu;
	using Button = FullEngineCoopClientPickupButton;
	using Layout = FullEngineCoopClientPickupLayout;
	Menu::Items items{};
	for (std::uint8_t index = 0; index < 8; ++index)
	{
		items[index].item = static_cast<std::uint16_t>(100 + index);
		items[index].number = static_cast<std::uint8_t>(index * 2);
		items[index].thing = index + 1;
	}
	Menu menu;
	menu.open({}, 11, 51, 1001, items, 8, 0, 0);
	CHECK(!menu.isOpen(), "no menu without a merc");
	menu.open({1,1}, 11, 51, 1001, items, 0, 0, 0);
	CHECK(!menu.isOpen(), "no menu without a pile");
	menu.open({1,1}, 11, 51, 1001, items, 8, 300, 200);
	CHECK(menu.isOpen() && menu.size() == 8 && !menu.canTake() && menu.choice() == 0 && !menu.canPageUp() &&
		menu.canPageDown() && menu.line(5) && menu.line(5)->item == 105 && !menu.line(6), "six lines, nothing chosen");
	menu.toggle(1); menu.toggle(2); menu.toggle(2); menu.toggle(9);
	CHECK(menu.canTake() && menu.chosen(1) && !menu.chosen(2) && menu.choice() == UINT64_C(4),
		"a click chooses, another one does not; the choice names the things of the pile");
	menu.page(true);
	CHECK(menu.canPageUp() && !menu.canPageDown() && menu.line(0)->item == 106 && menu.line(1) && !menu.line(2) &&
		!menu.chosen(1), "the next page");
	menu.toggle(1); menu.toggle(2);
	menu.page(true);
	CHECK(menu.line(0)->item == 106 && menu.choice() == (UINT64_C(4) | UINT64_C(1) << 14), "chosen on both pages");
	menu.page(false); menu.page(false);
	CHECK(menu.line(0)->item == 100 && menu.chosen(1), "back again");
	menu.refresh(52, items, 8);
	CHECK(menu.revision() == 52 && menu.chosen(1), "the same pile keeps the choice");
	auto fewer = items;
	for (std::uint8_t index = 1; index < 7; ++index) fewer[index] = items[index + 1];
	menu.refresh(53, fewer, 7);
	CHECK(menu.isOpen() && menu.size() == 7 && menu.revision() == 53 && !menu.canTake() && menu.mouseX() == 300,
		"another pile is chosen from again");
	menu.toggleAll();
	CHECK(menu.choice() == (UINT64_C(1) | UINT64_C(4) << 2 | UINT64_C(4) << 4 | UINT64_C(4) << 6 | UINT64_C(4) << 8 |
		UINT64_C(4) << 10 | UINT64_C(4) << 12), "all of them");
	menu.toggleAll();
	CHECK(!menu.canTake(), "and none");
	menu.refresh(54, fewer, 0);
	CHECK(!menu.isOpen(), "nothing left, no menu");

	FullEngineCoopClientPickupFrames frames{36, 26, 40, 170, {{{29, 23}, {22, 14}, {29, 23}, {22, 14}, {29, 23}}}};
	auto place = Layout::At(300, 200, 8, frames, 640, 0, 340);
	CHECK(place.scrolls && place.lines == 6 && place.height == 36 + 5 * 26 + 40 && place.left == 310 && place.top == 97,
		"beside the mouse");
	CHECK(place.lineAt(320, place.top + 13) == 0 && place.lineAt(320, place.top + 12) == -1 &&
		place.lineAt(320, place.top + 12 + 26 * 6 - 1) == 5 && place.lineAt(320, place.top + 12 + 26 * 6) == -1 &&
		place.lineAt(309, place.top + 20) == -1, "the lines");
	for (const Button button : {Button::Ok, Button::Up, Button::All, Button::Down, Button::Cancel})
		CHECK(place.buttonAt(place.button(button).x, place.button(button).y) == button, "every button answers where it stands");
	CHECK(place.buttonAt(place.left, place.top) == Button::None, "and nowhere else");
	place = Layout::At(600, 330, 2, frames, 640, 0, 340);
	CHECK(!place.scrolls && place.lines == 2 && place.left == 640 - 170 - 10 && place.top == 340 - place.height &&
		place.buttonAt(place.button(Button::Up).x, place.button(Button::Up).y) == Button::None,
		"whole on the screen; a short pile does not scroll");
	CHECK(Layout::At(10, 5, 8, frames, 640, 0, 340).top == 0, "nor over the top");

	using Popup = FullEngineCoopClientStackPopupLayout;
	const auto small = Popup::At(100, 400, true, 30, 40, 30), medium = Popup::At(100, 400, true, 21, 40, 30),
		big = Popup::At(100, 400, true, 14, 40, 30), old = Popup::At(100, 400, false, 14, 40, 30);
	CHECK(small.perRow == 7 && medium.perRow == 6 && big.perRow == 5 && old.perRow == 7 && old.left == 313 &&
		big.at(6).x == 348 + 75 && big.at(6).y == 430 && small.cellAt(348 + 40, 400, 2) == 1 &&
		small.cellAt(348 + 40, 400, 1) == -1 && small.cellAt(347, 400, 2) == -1, "a cell for every object");
}

struct PickupFixture : InventoryFixture
{
	PickupFixture()
	{
		first.groundGrid = 1001;
		first.groundLevel = 0;
		first.groundItems = {
			{{30,7},{0,45,2,99,CoopSession::CoopInventorySlotSupport::OrdinarySwappable,
				CoopSession::CoopInventoryStatusKind::MedicalKitPoints,180}},
			{{31,8},{1,77,2,6,CoopSession::CoopInventorySlotSupport::OrdinarySwappable,
				CoopSession::CoopInventoryStatusKind::AmmoRounds,12}}};
	}
};

// 11.16: stock's hand over the items at the merc's feet. A click on his own
// tile picks the top item up as one command asking the authority for stock's
// AutoPlaceObject; nothing else is a pickup.
void TestItemsAtFeetArePickedUpByAClickWithStocksAutoPlacement()
{
	PickupFixture fixture; auto view = fixture.view();
	FullEngineCoopClientController controller; controller.synchronize(view);
	const std::int32_t feet = fixture.snapshot.find({1,1})->grid;
	CHECK(feet == fixture.first.groundGrid, "the fixture's ground list lies at the merc's feet");
	CHECK(controller.itemsAtFeet(view, feet) && !controller.itemsAtFeet(view, feet + 1) &&
		!controller.itemsAtFeet(view, -1), "only the merc's own tile with items shows the hand");
	const auto result = controller.pickUpAtFeet(view, feet);
	const auto* pickup = std::get_if<CoopSession::PickupWorldItemTacticalIntent>(&result.payload);
	CHECK(result && result.actor == (TacticalEntityId{1,1}) && pickup && pickup->item == (TacticalWorldItemId{30,7}) &&
		pickup->destinationSlot == CoopSession::PickupWorldItemAutoPlaceSlot &&
		pickup->expectedInventoryRevision == fixture.first.inventoryRevision,
		"the click picks the top item up and lets the authority place it as stock does");
	CHECK(!controller.pickUpAtFeet(view, feet + 1), "another tile is no pickup");
	CHECK(controller.openInventory(view) && controller.pickUpAtFeet(view, feet),
		"with the panel up and nothing held the click still picks up");
	CHECK(controller.selectInventorySource(view,14) && !controller.itemsAtFeet(view, feet) &&
		!controller.pickUpAtFeet(view, feet), "with an item held the click is the drop, not a pickup");
	const auto busy = fixture.view(1);
	CHECK(!controller.itemsAtFeet(busy, feet), "an outstanding command shows no hand");
	fixture.first.groundItems.clear();
	CHECK(!controller.itemsAtFeet(fixture.view(), feet), "no items, no hand");
}

// Everything chosen from a pile is one order, and only for the pile the player saw.
void TestChosenThingsAreTakenAtOnce()
{
	PickupFixture fixture;
	const std::int32_t feet = fixture.snapshot.find({1,1})->grid;
	auto more = fixture.first.groundItems[1];
	more.id = {32,9}; more.summary.slot = 2;
	fixture.first.groundItems.push_back(more);
	fixture.first.groundItems[1].reach = CoopSession::CoopGroundReach::East;
	auto view = fixture.view();
	FullEngineCoopClientController controller; controller.synchronize(view);
	std::array<std::uint8_t, CoopSession::MaximumCoopGroundItems> entries{};
	CHECK(controller.pileAt(view, feet, entries) == 2 && entries[0] == 0 && entries[1] == 2 &&
		controller.pileAt(view, feet + 1, entries) == 1 && entries[0] == 1 && controller.pileAt(view, feet + 9, entries) == 0,
		"each tile is its own pile");
	const auto both = controller.pickUpPile(view, feet, 51, 5);
	const auto* pile = std::get_if<CoopSession::PickupPileTacticalIntent>(&both.payload);
	CHECK(both && both.actor == (TacticalEntityId{1,1}) && pile && pile->chosen == 5 && pile->expectedInventoryRevision == 51,
		"both go in one order");
	CHECK(!controller.pickUpPile(view, feet, 51, 0) && !controller.pickUpPile(view, feet, 51, 7) &&
		!controller.pickUpPile(view, feet, 50, 5) && !controller.pickUpPile(view, feet + 9, 51, 1) &&
		!controller.pickUpPile(fixture.view(77), feet, 51, 5),
		"nothing, a thing of another pile, an older pile, and an order under way are refused");
}

// What has a known trap stays out of the order for the rest of the pile, and
// its question comes; so does the one for a trap found while taking them.
void TestTrappedThingsOfAPileAreAskedAbout()
{
	PickupFixture fixture;
	const std::int32_t feet = fixture.snapshot.find({1,1})->grid;
	auto view = fixture.view();
	FullEngineCoopClientController controller; controller.synchronize(view);
	const auto both = controller.pickUpPile(view, feet, 51, 3);
	const auto* pile = std::get_if<CoopSession::PickupPileTacticalIntent>(&both.payload);
	CHECK(both && pile && pile->chosen == 3 && !controller.trapQuestion(view), "two things without a known trap go in one order");
	fixture.first.groundItems[1].knownTrapped = true;
	++fixture.first.inventoryRevision;
	view = fixture.view();
	CHECK(controller.trapQuestion(view), "a trap found on the second of them is asked about");
	controller.dropTrapQuestion();
	const auto rest = controller.pickUpPile(view, feet, 52, 3);
	pile = std::get_if<CoopSession::PickupPileTacticalIntent>(&rest.payload);
	CHECK(rest && pile && pile->chosen == 1 && !controller.trapQuestion(view), "the trapped one stays out of the order");
	++fixture.first.inventoryRevision;
	view = fixture.view();
	CHECK(controller.trapQuestion(view), "and is asked about once the rest is taken");
	controller.dropTrapQuestion();
	CHECK(!controller.pickUpPile(view, feet, 53, 2) && controller.trapQuestion(view),
		"only a trapped thing chosen: its question comes and nothing is sent");
}

// A teammate's shot stops every order for a moment. The pickup menu stands on
// what is still in reach; only the order waits.
void TestPileStaysInReachWhileOrdersWait()
{
	PickupFixture fixture;
	const std::int32_t feet = fixture.snapshot.find({1,1})->grid;
	FullEngineCoopClientController controller; controller.synchronize(fixture.view());
	std::array<std::uint8_t, CoopSession::MaximumCoopGroundItems> entries{};
	CHECK(controller.pileInReach(fixture.view(), feet) && !controller.pileInReach(fixture.view(), feet + 9), "what lies there is in reach");
	CHECK(controller.pileInReach(fixture.view(77), feet) && controller.pileAt(fixture.view(77), feet, entries) == 2 &&
		!controller.itemsAtFeet(fixture.view(77), feet), "also while an order is under way");
	fixture.snapshot = Snapshot(true, 0, {}, 11, true);
	auto view = fixture.view();
	CHECK(controller.pileInReach(view, feet) && controller.pileAt(view, feet, entries) == 2 &&
		!controller.itemsAtFeet(view, feet) && !controller.pickUpPile(view, feet, 51, 1),
		"a teammate's shot leaves the pile and takes no order");
	fixture.snapshot = Snapshot(true, 1);
	view = fixture.view();
	CHECK(!controller.pileInReach(view, feet) && controller.pileAt(view, feet, entries) == 0, "the enemy's turn ends it");
	fixture.snapshot = Snapshot();
	view = fixture.view();
	CHECK(controller.pileInReach(view, feet) && controller.pickUpPile(view, feet, 51, 1), "and it is there again on the players' turn");
}

// Loot on a table or in an open container beside the merc: each tile is its
// own pile, and an item that doesn't fit makes room for the next click.
void TestItemsBesideTheMercAreTakenPerTile()
{
	using Reach = CoopSession::CoopGroundReach;
	PickupFixture fixture;
	const std::int32_t feet = fixture.snapshot.find({1,1})->grid;
	const std::int32_t columns = fixture.snapshot.dimensions().columns;
	const std::int32_t table = feet - columns, crate = feet + 1;
	auto more = fixture.first.groundItems[1];
	more.id = {32,9}; more.summary.slot = 2;
	fixture.first.groundItems.push_back(more);
	more.id = {33,1}; more.summary.slot = 3;
	fixture.first.groundItems.push_back(more);
	fixture.first.groundItems[1].reach = fixture.first.groundItems[3].reach = Reach::North;
	fixture.first.groundItems[2].reach = Reach::East;
	fixture.first.nearbyLoot = {{table, 0, false, 2, false}, {feet, 0, true}, {crate, 0, false, 1, true},
		{feet + 4, 0, false, 1, false}, {feet + 6, 0, false}};
	auto view = fixture.view();
	FullEngineCoopClientController controller; controller.synchronize(view);
	const auto asked = [&](std::int32_t grid) {
		const auto request = controller.pickUpAtFeet(view, grid);
		const auto* pickup = std::get_if<CoopSession::PickupWorldItemTacticalIntent>(&request.payload);
		return request && pickup ? pickup->item : TacticalWorldItemId{};
	};
	CHECK(controller.itemsAtFeet(view, feet) && controller.itemsAtFeet(view, table) && controller.itemsAtFeet(view, crate) &&
		!controller.itemsAtFeet(view, feet - 1) && !controller.itemsAtFeet(view, feet + columns),
		"the hand shows over every pile in reach and over nothing else");
	CHECK(asked(crate) == (TacticalWorldItemId{32,9}) && asked(feet) == (TacticalWorldItemId{30,7}) &&
		asked(table) == (TacticalWorldItemId{31,8}), "a click takes from the pile it is on");
	CHECK(!controller.itemsNearby(view, table) && !controller.itemsNearby(view, crate) &&
		controller.itemsNearby(view, feet + 4) && controller.itemsNearby(view, feet + 6),
		"nobody walks to what is in reach");
	CHECK(controller.itemsOnFurniture(view, table) && controller.itemsOnFurniture(view, crate) &&
		controller.itemsOnFurniture(view, feet + 4) && !controller.itemsOnFurniture(view, feet) &&
		!controller.itemsOnFurniture(view, feet + 6) && !controller.itemsOnFurniture(view, -1),
		"a pile above the floor or in a container lies on furniture");
	// Nothing changed since the last click on the table: that item was refused.
	CHECK(asked(table) == (TacticalWorldItemId{33,1}) && asked(table) == (TacticalWorldItemId{31,8}) &&
		asked(table) == (TacticalWorldItemId{33,1}), "an item that doesn't fit makes way for the next one, round and round");
	++fixture.first.inventoryRevision;
	view = fixture.view();
	CHECK(asked(table) == (TacticalWorldItemId{31,8}), "a changed inventory starts at the top again");
	CHECK(asked(feet) == (TacticalWorldItemId{30,7}) && asked(feet) == (TacticalWorldItemId{30,7}),
		"a pile of one stays that one");
	fixture.first.groundItems.resize(1);
	view = fixture.view();
	CHECK(!controller.itemsAtFeet(view, table) && controller.itemsNearby(view, table),
		"a table on the other side of a wall is one to walk to");
}

// Stock's question before a merc touches an item with a booby trap somebody has
// noticed: asked here, answered to the authority. A trap nobody has noticed never
// shows; a merc who finds it while reaching for the item gets the question then.
void TestTrappedItemsAskBeforeTheyAreTouched()
{
	PickupFixture fixture;
	const std::int32_t feet = fixture.snapshot.find({1,1})->grid;
	auto view = fixture.view();
	FullEngineCoopClientController controller; controller.synchronize(view);
	CHECK(!controller.trapQuestion(view) && !controller.answerTrapQuestion(view, true), "nothing is asked without a trap");
	CHECK(controller.pickUpAtFeet(view, feet) && !controller.trapQuestion(view), "the merc reaches for the item");
	CHECK(!controller.trapQuestion(fixture.view(1)), "and nothing is known before the answer");
	fixture.first.groundItems[0].knownTrapped = true;
	++fixture.first.inventoryRevision;
	CHECK(!controller.trapQuestion(fixture.view(1)), "a merc who is still at it is not asked yet");
	view = fixture.view();
	CHECK(controller.trapQuestion(view) && controller.trapQuestion(view), "they noticed a trap: the question stands");
	const auto yes = controller.answerTrapQuestion(view, true);
	const auto* answer = std::get_if<CoopSession::TrapAnswerTacticalIntent>(&yes.payload);
	CHECK(yes && yes.actor == (TacticalEntityId{1,1}) && answer && answer->grid == feet &&
		answer->item == (TacticalWorldItemId{30,7}) && answer->answer == CoopSession::TrapAnswerDisarm &&
		!controller.trapQuestion(view), "YES has the merc disarm that item, once");
	CHECK(!controller.pickUpAtFeet(view, feet) && controller.trapQuestion(view),
		"a click on an item with a known trap asks and sends nothing");
	CHECK(!controller.answerTrapQuestion(view, false) && !controller.trapQuestion(view), "NO leaves it where it lies");
	const auto below = controller.pickUpAtFeet(view, feet);
	const auto* under = std::get_if<CoopSession::PickupWorldItemTacticalIntent>(&below.payload);
	CHECK(below && under && under->item == (TacticalWorldItemId{31,8}) && !controller.trapQuestion(view),
		"and the next click is for what lies under it");
	++fixture.first.inventoryRevision;
	view = fixture.view();
	CHECK(!controller.pickUpAtFeet(view, feet) && controller.trapQuestion(view), "it can be asked again");
	controller.dropTrapQuestion();
	CHECK(!controller.trapQuestion(view), "a box that cannot be drawn takes its question along");
	++fixture.first.inventoryRevision;
	view = fixture.view();
	CHECK(!controller.pickUpAtFeet(view, feet) && controller.trapQuestion(view), "and again");
	fixture.first.groundItems.erase(fixture.first.groundItems.begin());
	fixture.first.groundItems[0].summary.slot = 0;
	CHECK(!controller.trapQuestion(fixture.view()), "somebody else took the item, or it went off");
	// A refused order ends the reach: what others find out later is not asked here.
	fixture.first.groundItems[0].knownTrapped = false;
	++fixture.first.inventoryRevision;
	view = fixture.view();
	CHECK(controller.pickUpAtFeet(view, feet), "the merc reaches for the other item");
	controller.orderRefused();
	fixture.first.groundItems[0].knownTrapped = true;
	++fixture.first.inventoryRevision;
	view = fixture.view();
	CHECK(!controller.trapQuestion(view) && !controller.pickUpAtFeet(view, feet) && controller.trapQuestion(view),
		"somebody else notices its trap: only a new click asks");
}

// A mine under its blue flag: only where the authority says this merc can work on
// it, with one of stock's four answers.
void TestFlaggedMinesTakeStocksFourAnswers()
{
	using Reach = CoopSession::CoopGroundReach;
	PickupFixture fixture;
	const std::int32_t feet = fixture.snapshot.find({1,1})->grid;
	const std::int32_t columns = fixture.snapshot.dimensions().columns;
	FullEngineCoopClientController controller;
	auto view = fixture.view(); controller.synchronize(view);
	CHECK(!controller.flaggedMineInReach(view, feet + 1) && !controller.answerMine(view, feet + 1, CoopSession::TrapAnswerDisarm),
		"no mine, no answer");
	fixture.first.minesInReach = static_cast<std::uint8_t>((1u << static_cast<unsigned>(Reach::East)) |
		(1u << static_cast<unsigned>(Reach::North)));
	view = fixture.view();
	CHECK(controller.flaggedMineInReach(view, feet + 1) && controller.flaggedMineInReach(view, feet - columns) &&
		!controller.flaggedMineInReach(view, feet) && !controller.flaggedMineInReach(view, feet - 1) &&
		!controller.flaggedMineInReach(view, feet + columns) && !controller.flaggedMineInReach(view, -1),
		"the mines beside the merc, by their own tiles");
	for (std::uint8_t choice = CoopSession::TrapAnswerDisarm; choice <= CoopSession::TrapAnswerBlowUp; ++choice)
	{
		const auto request = controller.answerMine(view, feet + 1, choice);
		const auto* answer = std::get_if<CoopSession::TrapAnswerTacticalIntent>(&request.payload);
		CHECK(request && request.actor == (TacticalEntityId{1,1}) && answer && answer->grid == feet + 1 &&
			!answer->item.valid() && answer->answer == choice, "each answer names the tile");
	}
	CHECK(!controller.answerMine(view, feet + 1, 0) && !controller.answerMine(view, feet + 1, 5), "and there are four");
	CHECK(!controller.flaggedMineInReach(fixture.view(1), feet + 1), "not while the merc is busy");
}

// 11.23: stock's hand over items farther away. Only a pool the merc's private
// view marks on his level, not his own tile, and only while he can act.
void TestItemsNearbyAreThePoolsTheMercsViewMarks()
{
	PickupFixture fixture;
	const std::int32_t feet = fixture.snapshot.find({1,1})->grid;
	fixture.first.nearbyLoot = {{feet, 0, false}, {feet + 3, 0, false}, {feet + 5, 0, true}};
	auto view = fixture.view();
	FullEngineCoopClientController controller; controller.synchronize(view);
	CHECK(controller.itemsNearby(view, feet + 3) && controller.itemsNearby(view, feet + 5),
		"a marked pool farther away is one the hand can walk to");
	CHECK(!controller.itemsNearby(view, feet), "his own tile is the pickup at his feet (11.16), not a walk");
	CHECK(!controller.itemsNearby(view, feet + 4) && !controller.itemsNearby(view, -1), "an unmarked tile is no pool");
	fixture.first.nearbyLoot = {{feet + 3, 1, false}};
	view = fixture.view();
	CHECK(!controller.itemsNearby(view, feet + 3), "a pool on another level is not his");
	fixture.first.nearbyLoot = {{feet + 3, 0, false}};
	fixture.first.groundGrid = feet + 1;
	view = fixture.view();
	CHECK(!controller.itemsNearby(view, feet + 3), "a private view from another tile is stale");
	fixture.first.groundGrid = feet;
	view = fixture.view();
	CHECK(controller.itemsNearby(view, feet + 3) && !controller.itemsNearby(fixture.view(1), feet + 3),
		"an outstanding command shows no hand");
	CHECK(controller.openInventory(view) && controller.selectInventorySource(view, 14) &&
		!controller.itemsNearby(view, feet + 3), "with an item held there is no hand");
}

void TestGroundPickupSelectsExactAuthorityIdAndEmptyPocket()
{
	PickupFixture fixture;
	auto view = fixture.view();
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	const auto original = fixture.first;
	CHECK(controller.openInventory(view) && controller.selectInventorySource(view,14) &&
		controller.beginInventoryPickup(view) && controller.pickingUpInventory() &&
		controller.inventorySourceSlot() == 65535 && controller.inventoryInspectedSlot() == 65535 &&
		controller.inventoryGroundItem() == (TacticalWorldItemId{30,7}),
		"P opens an exact-tile authority ground list and clears the former inventory swap source");
	CHECK(!controller.selectInventorySource(view,5) && !controller.inspectInventorySlot(view,14) &&
		!controller.inventorySwap(view,16) && !controller.beginInventoryTransfer(view) &&
		!controller.selectInventoryRecipient(view,{2,1}),
		"ground selection cannot become a held inventory source, swap or give action");
	CHECK(!controller.selectInventoryGroundItem(view,{30,8}) && !controller.selectInventoryGroundItem(view,{}) &&
		controller.inventoryGroundItem() == (TacticalWorldItemId{30,7}),
		"unknown/reused world-item incarnations cannot replace the selected server identity");
	CHECK(controller.selectNextInventoryGroundItem(view) && controller.inventoryGroundItem() == (TacticalWorldItemId{31,8}) &&
		controller.selectNextInventoryGroundItem(view) && controller.inventoryGroundItem() == (TacticalWorldItemId{30,7}) &&
		controller.selectNextInventoryGroundItem(view,false) && controller.inventoryGroundItem() == (TacticalWorldItemId{31,8}),
		"Tab/brackets cycle the bounded sorted authority list in both directions without changing actors");
	for (std::uint16_t slot : {0,5,6,7,13,14,15,55,65535})
		CHECK(!controller.clickInventorySlot(view,slot) && controller.pickingUpInventory() &&
			controller.inventoryGroundItem() == (TacticalWorldItemId{31,8}),
			"only exact empty pockets accept pickup; hands, occupied slots, equipment and invalid indices retain selection");
	CHECK(controller.inventoryPickupActionsEnabled(view),"pickup readiness is independent of inventory swap source");
	const auto request = controller.clickInventorySlot(view,16);
	CHECK(request && request.actor == (TacticalEntityId{1,1}) &&
		std::holds_alternative<CoopSession::PickupWorldItemTacticalIntent>(request.payload),
		"an empty pocket click emits one typed pickup intent");
	if (request)
	{
		const auto& item = std::get<CoopSession::PickupWorldItemTacticalIntent>(request.payload);
		CHECK(item.item == (TacticalWorldItemId{31,8}) && item.destinationSlot == 16 && item.expectedInventoryRevision == 51,
			"pickup command binds the stable world item, exact destination and private inventory revision");
	}
	CHECK(fixture.first == original && fixture.snapshot.find({1,1})->actionPoints == 20 &&
		controller.inventoryOpen() && !controller.pickingUpInventory() && !controller.inventoryGroundItem().valid() &&
		!controller.inventoryPickup(view,16),
		"submission clears only local mode; no pool item, pocket, AP or command replay is created locally");
	CHECK(controller.selectInventoryGroundItem(view,{30,7}) && controller.pickingUpInventory(),
		"explicit item selection can enter pickup mode for the installed controller driver");
	controller.cancelInventoryPickup();
	CHECK(controller.inventoryOpen() && !controller.pickingUpInventory() && fixture.first == original &&
		!controller.moveToGrid(view,1010,0) && controller.selectInventorySource(view,14) && controller.inventorySwap(view,16),
		"Esc/P cancels without dropping or moving, then ordinary inventory swaps still work");
	CHECK(controller.selectInventorySource(view,14) && controller.beginInventoryTransfer(view) &&
		!controller.beginInventoryPickup(view) && controller.transferringInventory(),
		"pickup cannot silently replace a live give recipient");
}

void TestGroundPickupContextChangesInvalidateBeforeSubmit()
{
	for (unsigned change = 0; change < 15; ++change)
	{
		PickupFixture fixture;
		auto view = fixture.view();
		FullEngineCoopClientController controller;
		controller.synchronize(view);
		CHECK(controller.openInventory(view) && controller.beginInventoryPickup(view),"pickup context fixture starts selected");
		switch (change)
		{
			case 0: ++fixture.first.inventoryRevision; break;
			case 1: ++fixture.first.baselineId; break;
			case 2: ++fixture.first.sessionEpoch; break;
			case 3: fixture.first.owner[0] = 2; break;
			case 4: ++fixture.first.groundItems[0].id.incarnation; break;
			case 5: fixture.first.groundItems.clear(); break;
			case 6: ++fixture.first.groundGrid; break;
			case 7: fixture.first.groundLevel = 1; break;
			case 8: fixture.assigned[2] = {9,1}; break;
			case 9: view.resynchronizing = true; break;
			case 10: fixture.snapshot = Snapshot(true,0,{},12); break;
			case 11: fixture.owners[0] = nullptr; break;
			case 12: view.snapshot = nullptr; break;
			case 13: case 14:
			{
				auto actors = fixture.snapshot.actors();
				if (change == 13) ++actors[0].grid;
				else actors[0].level = 1;
				CHECK(TacticalWorldSnapshot::create(11,{160,160},{9,2,0,true},Turn(0),
					std::move(actors),fixture.snapshot) == TacticalSnapshotCreateError::None,
					"changed actor tile/floor remains valid public state");
				break;
			}
		}
		CHECK(!controller.inventoryPickup(view,16) && !controller.inventoryPickupActionsEnabled(view) &&
			!controller.selectNextInventoryGroundItem(view) && !controller.selectInventoryGroundItem(view,{31,8}),
			"stale list, tile/floor, ownership, assignment, session, world or private revision cannot submit or silently rebind");
		controller.synchronize(view);
		CHECK(!controller.pickingUpInventory() && !controller.inventoryGroundItem().valid() &&
			controller.inventorySourceSlot() == 65535 && controller.inventoryInspectedSlot() == 65535,
			"synchronization revokes the pending ground item without carrying a new object into its selection");
	}
}

void TestGroundPickupBusyInspectionAndEmptyScope()
{
	for (unsigned busy = 0; busy < 6; ++busy)
	{
		PickupFixture fixture;
		auto actors = fixture.snapshot.actors();
		if (busy == 3) actors[0].actionPoints = 0;
		if (busy == 4) actors[0].life = 14;
		if (busy == 5) actors[0].medicalService.providing = true;
		CHECK(TacticalWorldSnapshot::create(11,{160,160},{9,2,0,true},Turn(busy == 2 ? 1 : 0,busy == 1),
			std::move(actors),fixture.snapshot) == TacticalSnapshotCreateError::None,"busy pickup inspection fixture");
		auto view = fixture.view(busy == 0 ? 77 : 0);
		FullEngineCoopClientController controller;
		controller.synchronize(view);
		CHECK(controller.openInventory(view) && controller.beginInventoryPickup(view) &&
			controller.selectNextInventoryGroundItem(view) && !controller.inventoryPickupActionsEnabled(view) &&
			!controller.inventoryPickup(view,16) && controller.inventoryNotice()[0],
			"outstanding, blocked, enemy phase, no AP, unconscious or servicing actors can inspect ground without pickup authority");
		controller.synchronize(view);
		CHECK(controller.pickingUpInventory() && controller.inventoryGroundItem() == (TacticalWorldItemId{31,8}),
			"busy-state synchronization keeps current read-only ground details, not a false empty list");
	}
	PickupFixture fixture;
	fixture.first.groundItems.clear();
	auto view = fixture.view();
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	CHECK(controller.openInventory(view) && controller.beginInventoryPickup(view) && controller.pickingUpInventory() &&
		!controller.inventoryGroundItem().valid() && !controller.selectNextInventoryGroundItem(view) &&
		!controller.inventoryPickup(view,16),"an authoritative empty exact-tile list is inspectable without inventing a target");
	controller.cancelInventoryPickup();
	fixture.first.groundGrid = -1;
	fixture.first.groundLevel = -1;
	CHECK(!controller.beginInventoryPickup(view) && !controller.pickingUpInventory() && controller.inventoryNotice()[0],
		"unavailable ground projection is explicitly different from no supported items on a known tile");
	fixture.first.groundGrid = 1001;
	fixture.first.groundLevel = 0;
	for (std::uint16_t index = 0; index < 64; ++index)
		fixture.first.groundItems.push_back({{static_cast<std::uint32_t>(70000 + index),9},
			{index,45,1,100,CoopSession::CoopInventorySlotSupport::OrdinarySwappable,
				CoopSession::CoopInventoryStatusKind::Condition,0}});
	fixture.first.groundItemsTruncated = true;
	CHECK(controller.beginInventoryPickup(view),"bounded capped ground list can be browsed without guessing omitted items");
	for (unsigned index = 0; index < 64; ++index)
	{
		CHECK(controller.inventoryGroundItem() == (TacticalWorldItemId{70000 + index,9}),
			"every capped-list entry retains its exact world-item identity");
		CHECK(controller.selectNextInventoryGroundItem(view),"all64 listed entries can be reached through normal item cycling");
	}
	CHECK(controller.inventoryGroundItem() == (TacticalWorldItemId{70000,9}) &&
		!controller.selectInventoryGroundItem(view,{70064,9}),
		"capped list wraps after the64th entry and cannot select an item the server did not publish");
}
}

void TestInventoryReadinessLossRevokesSourceWithoutExternalSynchronization()
{
	for (unsigned change = 0; change < 5; ++change)
	{
		InventoryFixture fixture;
		auto view = fixture.view();
		FullEngineCoopClientController controller;
		CHECK(controller.openInventory(view) && controller.selectInventorySource(view,14),
			"direct readiness fixture selects a source");
		if (change == 0) view.outstandingCommandId = 77;
		else if (change == 1) fixture.snapshot = Snapshot(true,1);
		else if (change == 2) fixture.snapshot = Snapshot(true,0,{},11,true);
		else if (change == 3) fixture.snapshot = Snapshot(true,0,{},11,false,TacticalInterruptPhase::Resolving,9);
		else fixture.snapshot = Snapshot(true,0,{},11,false,TacticalInterruptPhase::Active,9);
		CHECK(!controller.inventorySwap(view,6) && controller.inventorySourceSlot()==65535 &&
			controller.inventoryOpen() && controller.inspectInventorySlot(view,15),
			"direct confirmation revokes blocked source while retaining read-only owned inspection");
		fixture.snapshot = Snapshot(); view.outstandingCommandId = 0;
		CHECK(!controller.inventorySwap(view,6) && controller.selectInventorySource(view,14) &&
			controller.inventorySwap(view,6), "readiness recovery requires a deliberate fresh source");
	}
}

void TestInventoryOrdinaryEquipmentRemainsAuthorityValidated()
{
	for (std::uint16_t equipment : {0,1,2,3,4})
	{
		InventoryFixture fixture;
		fixture.first.slots[equipment] = {equipment,77,1,73,CoopSession::CoopInventorySlotSupport::OrdinarySwappable};
		auto view = fixture.view();
		FullEngineCoopClientController controller;
		const auto before = fixture.first;
		CHECK(controller.openInventory(view) && controller.selectInventorySource(view,equipment),
			"ordinary armor and face equipment may become a retained source");
		const auto remove = controller.inventorySwap(view,16);
		const auto* request = std::get_if<CoopSession::SwapInventorySlotsTacticalIntent>(&remove.payload);
		CHECK(remove && request && request->sourceSlot==equipment && request->destinationSlot==16 &&
			request->expectedInventoryRevision==51 && fixture.first==before,
			"worn equipment emits exact slots and private revision without local unequip");
		CHECK(controller.selectInventorySource(view,14) && controller.inventorySwap(view,equipment) && fixture.first==before,
			"native authority alone validates equipment placement, face compatibility and capacity");
	}
}

int main()
{
	TestThrowCarriesTheTargetLevel();
	TestHandItemCarriesTheItemAndTheAnswer();
	TestInventoryOrdinarySwapsArePureAndSlotBounded();
	TestAnyItemHangsOnTheCursorWhileItLiesThere();
	TestInventoryModalControlsAndBusyInspection();
	TestInventoryInspectionNeverBecomesASwapCursor();
	TestInventoryContextChangesRevokeRetainedChoices();
	TestInventoryReadinessLossRevokesSourceWithoutExternalSynchronization();
	TestInventoryOrdinaryEquipmentRemainsAuthorityValidated();
	TestSelectionUsesOnlyAssignedPresentActors();
	TestStandingDecisionClosesModesAndKeepsTheMerc();
	TestExactActorSelectionValidatesIdentityAndModalState();
	TestNumericMoveEntryProducesOneTypedRequest();
	TestDirectGridMoveIsBoundedPureAndAuthorityGated();
	TestRelativeMoveProducesEveryAdjacentPayload();
	TestRelativeMoveUsesRectangularColumnStride();
	TestRelativeMoveRejectsEdgesAndRowWrapping();
	TestRelativeMoveFailsClosedForInvalidState();
	TestTurnBasedMovementRequiresPositiveActionPoints();
	TestInvalidAndOutstandingInputsFailClosed();
	TestResynchronizationRetainsSelectionAndFreezesActions();
	TestDestinationAndAttackModesAreWorldEpochBound();
	TestReplicatedCommandGateLocksAndRecovers();
	TestAuthoritativeInterruptGatesActionsAndPassesSelectedMerc();
	TestInterruptSelectsTheMercsOfThisPlayerInTurn();
	TestRemainingTypedActions();
	TestEndTurnWithTheSelectedMercDown();
	TestWhyNoOrderGoes();
	TestKeysThatWorkOverACursor();
	TestAttackClickOnOtherPeople();
	TestWhyNoAidStarts();
	TestItemsThatStay();
	TestExactAttackTargetSelectionFailsClosed();
	TestStockActionCursorLocksAimsAndCancels();
	TestStockDoorClickAndMenu();
	TestWheelStepsAimWithinTheShot();
	TestFullAutoCountsRounds();
	TestSpreadGathersTheTilesOfTheDrag();
	TestScopeModeNamesTheSeenSight();
	TestAttackTargetingUsesCanonicalHostility();
	TestMeleeTargetingOffersHostilesOnTheMercsLevel();
	TestFirstAidOffersSelfAid();
	TestDoorSelectionProducesExactInverseIntent();
	TestExactDoorSelectionIsTransactionalAndEpochBound();
	TestDoorSelectionFailsClosedAcrossReplicaChanges();
	TestNormalTacticalUiCommandsTranslateWithoutLocalExecution();
	TestNormalTacticalUiTranslationFailsClosed();
	TestInventoryOrdinarySwapsArePureAndSlotBounded();
	TestOrdinaryArmorAndFaceSwapsKeepTransferAndDropBounded();
	TestInventoryDropIsStocksItemCursorClick();
	TestInventoryDropRefusesStaleContextOnly();
	TestHeldItemIsGivenByAClickOnAnNpc();
	TestHeldItemFittedOntoAnotherLeavesTheCursor();
	TestSpaceWithThePanelUpFollowsStock();
	TestMercPanelStandsAside();
	TestHeldItemIsUsedByAClickOnTheBody();
	TestHeldMoneyIsPaidIn();
	TestMoneyIsTakenAndHeld();
	TestMoneyBoxCounts();
	TestStackIsSplitMergedAndPutDown();
	TestAttachmentComesOffAndTheRobotIsReloaded();
	TestPickupMenuChoosesFromThePile();
	TestChosenThingsAreTakenAtOnce();
	TestPileStaysInReachWhileOrdersWait();
	TestHeldItemIsPassedByAClickOnATeammate();
	TestItemsAtFeetArePickedUpByAClickWithStocksAutoPlacement();
	TestItemsBesideTheMercAreTakenPerTile();
	TestTrappedItemsAskBeforeTheyAreTouched();
	TestTrappedThingsOfAPileAreAskedAbout();
	TestFlaggedMinesTakeStocksFourAnswers();
	TestItemsNearbyAreThePoolsTheMercsViewMarks();
	TestAnyItemHangsOnTheCursorWhileItLiesThere();
	TestInventoryModalControlsAndBusyInspection();
	TestInventoryInspectionNeverBecomesASwapCursor();
	TestInventoryContextChangesRevokeRetainedChoices();
	TestInventoryTransferUsesBothPrivateRevisionsWithoutMutation();
	TestInventoryTransferAndDropFollowInterruptEligibility();
	TestInventoryTransferInvalidatesBothContexts();
	TestInventoryTransferRecipientsAreOwnedReadyHumans();
	TestGroundPickupSelectsExactAuthorityIdAndEmptyPocket();
	TestGroundPickupContextChangesInvalidateBeforeSubmit();
	TestInventoryReadinessLossRevokesSourceWithoutExternalSynchronization();
	TestInventoryOrdinaryEquipmentRemainsAuthorityValidated();
	TestGroundPickupBusyInspectionAndEmptyScope();
	if (Failures == 0)
		std::printf("full-engine co-op client controller tests passed\n");
	return Failures == 0 ? 0 : 1;
}
