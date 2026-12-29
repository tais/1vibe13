#include <Ja2/FullEngineCoopClientPresentationInteraction.h>
#include <Ja2/FullEngineCoopClientHoverPolicy.h>
#include <Ja2/FullEngineCoopClientDamagePolicy.h>
#include <Ja2/FullEngineCoopClientWalkPolicy.h>

#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>

#include <array>
#include <cstdio>
#include <memory>
#include <utility>
#include <variant>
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

using InteractionKind =
	FullEngineCoopClientPresentationInteractionKind;
using ClickKind = FullEngineCoopClientPresentationClickKind;

TacticalEntityId Id(std::uint16_t slot, std::uint32_t incarnation)
{
	return {slot, incarnation};
}

TacticalActorSnapshot Actor(TacticalEntityId id, std::uint8_t team,
	std::int32_t grid, TacticalStance stance = TacticalStance::Standing,
	bool hostile = false)
{
	TacticalActorSnapshot actor;
	actor.id = id;
	actor.team = team;
	actor.profile = id.slot;
	actor.grid = grid;
	actor.level = 0;
	actor.direction = 2;
	actor.animation = 1;
	actor.stance = stance;
	actor.actionPoints = 20;
	actor.life = actor.maximumLife = 80;
	actor.breath = actor.maximumBreath = 100;
	actor.active = true;
	actor.inSector = true;
	actor.hostileToPlayerTeam = hostile;
	actor.presentation.flags = TacticalActorRenderPosePresent;
	actor.presentation.animationDirection = actor.direction;
	actor.presentation.worldXQ8 =
		(grid % 20) * TacticalWorldCellSize * TacticalWorldCoordinateScale;
	actor.presentation.worldYQ8 =
		(grid / 20) * TacticalWorldCellSize * TacticalWorldCoordinateScale;
	actor.presentation.animationSurface = 1;
	return actor;
}

TacticalWorldSnapshot Snapshot(std::vector<TacticalActorSnapshot> actors,
	std::vector<TacticalDoorSnapshot> doors = {},
	bool commandsBlocked = false)
{
	TacticalTurnSnapshot turn;
	turn.turnBased = true;
	turn.inCombat = true;
	turn.activeTeam = 0;
	turn.serial = 7;
	turn.commandsBlocked = commandsBlocked;
	TacticalWorldSnapshot snapshot;
	CHECK(TacticalWorldSnapshot::create(11,
		TacticalWorldDimensions{20, 20},
		TacticalSectorSnapshot{9, 2, 0, true}, turn,
		std::move(actors), std::move(doors), snapshot) ==
			TacticalSnapshotCreateError::None,
		"interaction fixture snapshot is canonical");
	return snapshot;
}

FullEngineCoopClientControllerView View(
	const TacticalWorldSnapshot& snapshot,
	const TacticalEntityId* assigned, std::size_t assignedCount,
	std::uint64_t outstanding = 0, bool resynchronizing = false)
{
	return {&snapshot, assigned, assignedCount, outstanding, resynchronizing};
}

FullEngineCoopClientPresentationClick ActorClick(TacticalEntityId actor)
{
	FullEngineCoopClientPresentationClick click;
	click.kind = ClickKind::RosterActor;
	click.actor = actor;
	return click;
}

FullEngineCoopClientPresentationClick GridClick(std::int32_t grid)
{
	FullEngineCoopClientPresentationClick click;
	click.kind = ClickKind::WorldGrid;
	click.grid = grid;
	return click;
}

// Whose face it is, stock's panel and the Screen say; here only tiles mean something.
void TestFaceClicksAreNotForTheWorld()
{
	const std::array<TacticalEntityId, 2> assigned{Id(1, 101), Id(2, 202)};
	const TacticalWorldSnapshot snapshot = Snapshot({Actor(assigned[0], 0, 21), Actor(assigned[1], 0, 22)});
	const auto view = View(snapshot, assigned.data(), assigned.size());
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	auto click = ActorClick(assigned[1]);
	click.grid = 42;
	const auto result = DispatchFullEngineCoopClientPresentationClick(controller, view, click);
	CHECK(result.kind == InteractionKind::Ignored && !result.intent && !controller.moveArmed(view) &&
		controller.selectedActor() == assigned[0], "a face neither moves nor selects anybody here");
}

void TestNormalGridClicksSelectBeforeMoving()
{
	const TacticalEntityId first = Id(1, 101);
	const TacticalEntityId second = Id(2, 202);
	const std::array<TacticalEntityId, 2> assigned{first, second};
	const TacticalWorldSnapshot snapshot = Snapshot({
		Actor(first, 0, 21), Actor(second, 0, 22)});
	const auto view = View(snapshot, assigned.data(), assigned.size());
	FullEngineCoopClientController controller;
	controller.synchronize(view);

	auto result = DispatchFullEngineCoopClientPresentationClick(
		controller, view, GridClick(21));
	CHECK(result.kind == InteractionKind::ActorSelected && !result.intent &&
		controller.selectedActor() == first,
		"the selected actor's grid reselects instead of generating movement");
	result = DispatchFullEngineCoopClientPresentationClick(
		controller, view, GridClick(22));
	CHECK(result.kind == InteractionKind::ActorSelected && !result.intent &&
		controller.selectedActor() == second,
		"another assigned actor's grid selects it without movement fallthrough");
	result = DispatchFullEngineCoopClientPresentationClick(
		controller, view, FullEngineCoopClientPresentationClick{});
	CHECK(result.kind == InteractionKind::Ignored && !result.intent &&
		controller.selectedActor() == second,
		"a non-click semantic value is ignored transactionally");
}

void TestEmptyGridProducesStanceMovementModesWithoutMutation()
{
	struct Case
	{
		TacticalStance stance;
		std::uint16_t movementMode;
	};
	const Case cases[]{
		{TacticalStance::Standing, 0},
		{TacticalStance::Crouched, 5},
		{TacticalStance::Prone, 8}};
	for (const Case expected : cases)
	{
		const TacticalEntityId selected = Id(1, 101);
		const std::array<TacticalEntityId, 1> assigned{selected};
		const TacticalWorldSnapshot snapshot = Snapshot({
			Actor(selected, 0, 21, expected.stance)});
		const auto view = View(snapshot, assigned.data(), assigned.size());
		FullEngineCoopClientController controller;
		controller.synchronize(view);
		// Stock's turn-based confirm mode (11.20): the first click only arms.
		const auto armed = DispatchFullEngineCoopClientPresentationClick(
			controller, view, GridClick(42));
		CHECK(armed.kind == InteractionKind::MoveArmed && !armed.intent && controller.moveArmed(view),
			"in turn-based combat the first click on an empty grid only arms");
		const auto result = DispatchFullEngineCoopClientPresentationClick(
			controller, view, GridClick(42));
		const auto* const move =
			std::get_if<CoopSession::MoveTacticalIntent>(&result.intent.payload);
		CHECK(result.kind == InteractionKind::IntentReady && result.intent &&
			result.intent.actor == selected && move != nullptr &&
			move->destinationGrid == 42 &&
			move->movementMode == expected.movementMode && !move->reverse &&
			snapshot.find(selected)->grid == 21,
			"an empty grid returns one stance-correct move intent without prediction");
	}

	const TacticalEntityId selected = Id(1, 101);
	const std::array<TacticalEntityId, 1> assigned{selected};
	const TacticalWorldSnapshot unknown = Snapshot({
		Actor(selected, 0, 21, TacticalStance::Unknown)});
	const auto unknownView = View(unknown, assigned.data(), assigned.size());
	FullEngineCoopClientController unknownController;
	unknownController.synchronize(unknownView);
	const auto unknownResult = DispatchFullEngineCoopClientPresentationClick(
		unknownController, unknownView, GridClick(42));
	CHECK(unknownResult.kind == InteractionKind::Ignored &&
		!unknownResult.intent,
		"unknown replicated stance cannot guess a JA2 movement mode");
}

// Stock's action cursor fires, throws or treats by the Screen's own clicks.
void TestAimingNeverFallsThroughToAMove()
{
	const TacticalEntityId selected = Id(1, 101);
	const TacticalEntityId friendly = Id(2, 202);
	const TacticalEntityId hostile = Id(10, 1001);
	const std::array<TacticalEntityId, 2> assigned{selected, friendly};
	const TacticalWorldSnapshot snapshot = Snapshot({
		Actor(selected, 0, 21), Actor(friendly, 0, 22),
		Actor(hostile, 1, 30, TacticalStance::Standing, true)});
	const auto view = View(snapshot, assigned.data(), assigned.size());
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	CHECK(controller.beginActionCursor(view, FullEngineCoopClientController::ActionCursor::Fire) &&
		controller.lockAttackTarget(view, hostile), "the merc aims");
	for (const std::int32_t grid : {30, 22, 21, 42})
	{
		const auto result = DispatchFullEngineCoopClientPresentationClick(controller, view, GridClick(grid));
		CHECK(result.kind == InteractionKind::Ignored && !result.intent && !controller.moveArmed(view) &&
			controller.selectedActor() == selected && controller.attackTarget() == hostile,
			"a click while aiming neither walks, nor picks another merc, nor changes the target here");
	}
}

// With another level in view than the merc stands on (stock's Tab) nothing on
// it can be walked to; who stands there can be picked and shot.
void TestClicksMeanTheLevelInView()
{
	const TacticalEntityId below = Id(1, 101), above = Id(2, 202), enemyAbove = Id(10, 1001);
	const std::array<TacticalEntityId, 2> assigned{below, above};
	auto roofMerc = Actor(above, 0, 22), roofEnemy = Actor(enemyAbove, 1, 31, TacticalStance::Standing, true);
	roofMerc.level = roofEnemy.level = 1;
	TacticalWorldSnapshot snapshot;
	CHECK(TacticalWorldSnapshot::create(11, TacticalWorldDimensions{20, 20}, TacticalSectorSnapshot{9, 2, 0, true},
		TacticalTurnSnapshot{}, {Actor(below, 0, 21), roofMerc, roofEnemy}, {}, snapshot) ==
		TacticalSnapshotCreateError::None, "two-level fixture is canonical");
	const auto view = View(snapshot, assigned.data(), assigned.size());
	const auto on = [](std::int32_t grid, std::int8_t level) {
		auto click = GridClick(grid);
		click.level = level;
		return click;
	};
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	CHECK(controller.selectActor(view, below) &&
		DispatchFullEngineCoopClientPresentationClick(controller, view, on(42, 1)).kind == InteractionKind::OtherLevel &&
		DispatchFullEngineCoopClientPresentationClick(controller, view, on(42, 0)).kind == InteractionKind::IntentReady,
		"a merc on the ground walks on the ground only");
	auto ground = DispatchFullEngineCoopClientPresentationClick(controller, view, on(22, 0));
	const auto* move = std::get_if<CoopSession::MoveTacticalIntent>(&ground.intent.payload);
	CHECK(ground.kind == InteractionKind::IntentReady && move && move->destinationGrid == 22 &&
		controller.selectedActor() == below, "the ground under a merc on the roof is a tile to walk to");
	CHECK(DispatchFullEngineCoopClientPresentationClick(controller, view, on(22, 1)).kind ==
			InteractionKind::ActorSelected && controller.selectedActor() == above, "on the roof that click picks the merc");
	auto roof = DispatchFullEngineCoopClientPresentationClick(controller, view, on(42, 1));
	move = std::get_if<CoopSession::MoveTacticalIntent>(&roof.intent.payload);
	CHECK(roof.kind == InteractionKind::IntentReady && move && move->destinationGrid == 42 &&
		roof.intent.actor == above &&
		DispatchFullEngineCoopClientPresentationClick(controller, view, on(42, 0)).kind == InteractionKind::OtherLevel,
		"a merc on the roof walks on the roof only");
}

void TestDoorMenuConsumesWorldClicks()
{
	const TacticalEntityId selected = Id(1, 101);
	const TacticalEntityId other = Id(2, 202);
	const std::array<TacticalEntityId, 2> assigned{selected, other};
	const TacticalWorldSnapshot snapshot = Snapshot({
		Actor(selected, 0, 21), Actor(other, 0, 25)}, {
		TacticalDoorSnapshot{20, 40, false},
		TacticalDoorSnapshot{22, 42, true}});
	const auto view = View(snapshot, assigned.data(), assigned.size());
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	CHECK(controller.openDoorMenu(view, 20) && controller.selectedDoorBaseGrid() == 20,
		"stock's door menu is up for the door beside the merc");
	for (const std::int32_t grid : {22, 25, 42})
	{
		const auto result = DispatchFullEngineCoopClientPresentationClick(controller, view, GridClick(grid));
		CHECK(result.kind == InteractionKind::Ignored && !result.intent &&
			controller.selectingDoor() && controller.selectedActor() == selected &&
			controller.selectedDoorBaseGrid() == 20,
			"a click beside the menu is no other door, no other merc and no walk");
	}
}

void TestEquippedMedicalKitUsesExactAdjacentPatient()
{
	const TacticalEntityId medicId = Id(1, 101);
	const TacticalEntityId patientId = Id(2, 202);
	const std::array<TacticalEntityId, 2> assigned{medicId, patientId};
	auto medic = Actor(medicId, 0, 21);
	medic.loadout.primaryHand = {99, 1, 80};
	medic.handMedicalKitPoints = 80;
	auto patient = Actor(patientId, 0, 22);
	patient.bleeding = 12;
	const auto snapshot = Snapshot({medic, patient});
	const auto view = View(snapshot, assigned.data(), assigned.size());
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	const auto result = DispatchFullEngineCoopClientPresentationClick(
		controller, view, GridClick(patient.grid));
	CHECK(result.kind == InteractionKind::ActorSelected && !result.intent &&
		controller.selectedActor() == patientId && snapshot.find(patientId)->bleeding == 12,
		"a move-cursor click on a teammate selects him even with a kit in hand: first aid is the "
		"action cursor's, as in stock");
	CHECK(controller.selectActor(view, medicId), "the medic is selected again");
	const auto otherPeerView = View(snapshot, assigned.data(), 1);
	CHECK(controller.beginFirstAid(otherPeerView, patientId),
		"a medic may request treatment of another peer's adjacent teammate");
	CHECK(!controller.beginFirstAid(view, medicId) &&
		!controller.beginFirstAid(view, Id(patientId.slot, patientId.incarnation + 1)),
		"self treatment and stale patient identities are not silently retargeted");
	CHECK(controller.selectActor(view, patientId) && controller.selectedActor() == patientId,
		"the wounded merc can always be selected");

	auto rejects = [&](TacticalActorSnapshot source, TacticalActorSnapshot target,
		const char* message) {
		for (auto* actor : {&source, &target})
		{
			actor->presentation.worldXQ8 = (actor->grid % 20) *
				TacticalWorldCellSize * TacticalWorldCoordinateScale;
			actor->presentation.worldYQ8 = (actor->grid / 20) *
				TacticalWorldCellSize * TacticalWorldCoordinateScale;
		}
		const auto rejectedSnapshot = Snapshot({source, target});
		const auto rejectedView = View(rejectedSnapshot, assigned.data(), 1);
		FullEngineCoopClientController rejectedController;
		rejectedController.synchronize(rejectedView);
		CHECK(!rejectedController.beginFirstAid(rejectedView, patientId), message);
	};
	auto changed = patient;
	changed.bleeding = 0;
	rejects(medic, changed, "a stable non-bleeding patient does not need first aid");
	changed.life = 10;
	rejects(medic, changed, "stock's click sends a teammate who no longer bleeds below full life to rest, "
		"even below OKLIFE (G5)");
	changed.maximumLife = 10;
	const auto critical = Snapshot({medic, changed});
	const auto criticalView = View(critical, assigned.data(), 1);
	controller.synchronize(criticalView);
	CHECK(controller.beginFirstAid(criticalView, patientId),
		"stock's click still treats a teammate below OKLIFE at its full life without bleeding");
	changed = patient; changed.life = 0;
	rejects(medic, changed, "first aid does not resurrect a dead patient");
	changed = patient; changed.level = 1;
	rejects(medic, changed, "first aid requires the same elevation");
	changed = patient; changed.team = 1;
	rejects(medic, changed, "first aid does not cross team ownership");
	changed = patient; changed.hostileToPlayerTeam = true;
	rejects(medic, changed, "a hostile actor cannot be a teammate patient");
	// Slice 10: stock's click on a patient the medic does not stand beside is
	// sent too; the authority walks the medic to its action tile first.
	auto walksUp = [&](TacticalActorSnapshot source, TacticalActorSnapshot target,
		const char* message) {
		for (auto* actor : {&source, &target})
		{
			actor->presentation.worldXQ8 = (actor->grid % 20) *
				TacticalWorldCellSize * TacticalWorldCoordinateScale;
			actor->presentation.worldYQ8 = (actor->grid / 20) *
				TacticalWorldCellSize * TacticalWorldCoordinateScale;
		}
		const auto walkSnapshot = Snapshot({source, target});
		const auto walkView = View(walkSnapshot, assigned.data(), 1);
		FullEngineCoopClientController walkController;
		walkController.synchronize(walkView);
		CHECK(walkController.beginFirstAid(walkView, patientId) &&
			!walkController.firstAidAdjacent(walkView, patientId), message);
	};
	changed = patient; changed.grid = 25;
	walksUp(medic, changed, "a distant patient is clicked too: the authority walks the medic there");
	changed = patient; changed.grid = 42;
	walksUp(medic, changed, "a diagonal neighbour is no first-aid action tile: the medic walks to one");
	changed = medic; changed.grid = 19;
	auto wrapped = patient; wrapped.grid = 20;
	walksUp(changed, wrapped, "linear grid neighbours across row edges are not adjacent: a walk-up");
	CHECK(controller.firstAidAdjacent(view, patientId), "the fixture's patient is a straight neighbour");
	// Someone lying down also covers the tile they fell towards; stock treats them
	// from beside that one too.
	{
		auto walker = medic; walker.grid = 105;
		auto lying = patient; lying.grid = 86; // a row up, a column right: no straight neighbour
		const auto besideLying = [&](std::uint8_t direction, TacticalStance stance) {
			lying.direction = direction; lying.stance = stance;
			for (auto* actor : {&walker, &lying})
			{
				actor->presentation.worldXQ8 = (actor->grid % 20) *
					TacticalWorldCellSize * TacticalWorldCoordinateScale;
				actor->presentation.worldYQ8 = (actor->grid / 20) *
					TacticalWorldCellSize * TacticalWorldCoordinateScale;
			}
			const auto lyingSnapshot = Snapshot({walker, lying});
			const auto lyingView = View(lyingSnapshot, assigned.data(), 1);
			FullEngineCoopClientController lyingController;
			lyingController.synchronize(lyingView);
			return lyingController.firstAidAdjacent(lyingView, patientId);
		};
		CHECK(besideLying(4, TacticalStance::Prone), "the medic stands beside the legs of someone who lies to the south");
		CHECK(!besideLying(1, TacticalStance::Prone), "not when they lie the other way");
		CHECK(!besideLying(4, TacticalStance::Standing), "nor when they stand");
		walker.grid = 125;
		CHECK(!besideLying(4, TacticalStance::Prone), "nor one tile farther on");
	}
	// The walk-up's arrival waits for both to stand settled, as the
	// authority's begin requires: a merc's tile changes before its walk ends.
	CHECK(controller.firstAidPosesSettled(view, patientId), "the fixture's medic and patient stand settled");
	auto settledIn = [&](TacticalActorSnapshot source, TacticalActorSnapshot target) {
		const auto settledSnapshot = Snapshot({source, target});
		const auto settledView = View(settledSnapshot, assigned.data(), 1);
		FullEngineCoopClientController settledController;
		settledController.synchronize(settledView);
		return settledController.firstAidPosesSettled(settledView, patientId);
	};
	changed = medic; changed.animation = 0;
	CHECK(!settledIn(changed, patient), "a medic whose walk has not ended is not settled");
	changed = patient; changed.animation = 0;
	CHECK(!settledIn(medic, changed), "nor is a patient still walking");
	changed = medic; changed.animation = TacticalMedicalAimRifleStandingAnimation;
	CHECK(settledIn(changed, patient), "a raised weapon after combat movement is a settled pose too");
	changed = medic; changed.stance = TacticalStance::Crouched;
	CHECK(!settledIn(changed, patient), "a standing animation under another stance is not settled");
	// Stock's turn-based last stride kept at a route's end: the medic stands at
	// its tile's centre (column 1, row 1 of the 20-wide fixture) in the stride.
	const auto atCentre = [](TacticalActorSnapshot actor) {
		actor.presentation.worldXQ8 = ((actor.grid % 20) * TacticalWorldCellSize + 5) * TacticalWorldCoordinateScale;
		actor.presentation.worldYQ8 = ((actor.grid / 20) * TacticalWorldCellSize + 5) * TacticalWorldCoordinateScale;
		return actor;
	};
	for (const std::uint16_t stride : {TacticalRetainedWalkingAnimation, TacticalRetainedRunningAnimation,
			TacticalRetainedPistolRunningAnimation})
	{
		changed = atCentre(medic); changed.animation = stride;
		CHECK(settledIn(changed, patient), "a kept last stride at the tile's centre is settled");
	}
	changed = atCentre(medic); changed.animation = TacticalRetainedCrawlingAnimation;
	changed.stance = TacticalStance::Prone;
	CHECK(settledIn(changed, patient), "a crawl kept at the tile's centre is settled");
	changed.stance = TacticalStance::Standing;
	CHECK(!settledIn(changed, patient), "a crawl under a standing stance is not");
	changed.stance = TacticalStance::Crouched;
	CHECK(!settledIn(changed, patient), "nor under a crouched one");
	changed = atCentre(medic); changed.animation = TacticalRetainedWalkingAnimation;
	changed.presentation.worldXQ8 += 1;
	CHECK(!settledIn(changed, patient), "a stride a step off the tile's centre is still walking");
	changed = atCentre(medic); changed.animation = TacticalRetainedWalkingAnimation;
	changed.presentation.worldYQ8 -= 1;
	CHECK(!settledIn(changed, patient), "a step off the centre the other way too");
	changed = atCentre(medic); changed.animation = 5;  // native SWATTING: crouched moves settle into a crouch
	changed.stance = TacticalStance::Crouched;
	CHECK(!settledIn(changed, patient), "crouched locomotion is never kept, so it is not settled");
	changed = atCentre(patient); changed.animation = TacticalRetainedRunningAnimation;
	CHECK(settledIn(medic, changed), "the patient's kept stride counts the same");
	for (const std::uint16_t fallen : TacticalFallenAnimations)
	{
		changed = patient; changed.animation = fallen; changed.stance = TacticalStance::Prone;
		CHECK(settledIn(medic, changed), "a fallen patient lies still in the pose they fell in");
		changed = medic; changed.animation = fallen; changed.stance = TacticalStance::Prone;
		CHECK(!settledIn(changed, patient), "a fallen medic treats nobody");
	}
	changed = medic; changed.handMedicalKitPoints = 0;
	rejects(changed, patient, "an exhausted or absent held kit cannot start aid");
	changed = medic; changed.life = 10;
	rejects(changed, patient, "a critically wounded medic cannot begin aid");
	changed = medic; changed.presentation.bodyType = 4;
	rejects(changed, patient, "a body without stock first-aid animations cannot begin aid");
	changed = medic; changed.medicalService = {true, patientId, 0};
	rejects(changed, patient, "a providing medic cannot queue a redundant aid start");
	changed = medic; changed.medicalService.receivingCount = 1;
	rejects(changed, patient, "a receiving medic cannot begin a conflicting service");
	changed = patient; changed.medicalService.providing = true;
	rejects(medic, changed, "a providing patient is not advertised as a new aid target");
	changed = patient; changed.medicalService.receivingCount = 1;
	rejects(medic, changed, "a patient already receiving aid cannot queue a conflicting service");
	changed = medic; changed.medicalService = {true, patientId, 0};
	const auto treating = Snapshot({changed, patient});
	const auto treatingView = View(treating, assigned.data(), assigned.size());
	controller.synchronize(treatingView);
	const auto duplicate = DispatchFullEngineCoopClientPresentationClick(
		controller, treatingView, GridClick(patient.grid));
	CHECK(duplicate.kind == InteractionKind::Ignored && !duplicate.intent &&
		controller.selectedActor() == medicId && controller.stop(treatingView),
		"reclicking the current patient neither moves nor cancels aid; explicit Stop remains available");
	CHECK(controller.selectActor(treatingView, patientId),
		"another merc can be selected while one is treating");
	CHECK(controller.selectActor(view, medicId) && controller.beginFirstAid(view, patientId),
		"a later cleared service snapshot permits a new aid request without stale UI locks");

	controller.synchronize(view);
	CHECK(!controller.beginFirstAid(View(snapshot, assigned.data(), 1, 88), patientId) &&
		!controller.beginFirstAid(View(snapshot, assigned.data(), 1, 0, true), patientId),
		"outstanding-command and resynchronization locks also cover treatment");
	const auto blocked = Snapshot({medic, patient}, {}, true);
	CHECK(!controller.beginFirstAid(View(blocked, assigned.data(), 1), patientId),
		"the authoritative combat busy gate also covers treatment");
	auto secondPatient = patient; secondPatient.id = Id(3, 303);
	const auto ambiguous = Snapshot({medic, patient, secondPatient});
	const auto ambiguousResult = DispatchFullEngineCoopClientPresentationClick(
		controller, View(ambiguous, assigned.data(), 1), GridClick(patient.grid));
	CHECK(!std::get_if<CoopSession::BeginFirstAidTacticalIntent>(&ambiguousResult.intent.payload),
		"a move-cursor click never starts first aid, on a shared tile or anywhere");
}

void TestOrderUnderWayBlocksMovesButNotSelection()
{
	const TacticalEntityId first = Id(1, 101);
	const TacticalEntityId second = Id(2, 202);
	const std::array<TacticalEntityId, 2> assigned{first, second};
	const TacticalWorldSnapshot snapshot = Snapshot({
		Actor(first, 0, 21), Actor(second, 0, 22)});
	auto view = View(snapshot, assigned.data(), assigned.size());
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	CHECK(DispatchFullEngineCoopClientPresentationClick(controller, view, GridClick(42)).kind ==
		InteractionKind::MoveArmed, "stock's turn-based confirm mode arms first");
	const auto firstMove = DispatchFullEngineCoopClientPresentationClick(
		controller, view, GridClick(42));
	CHECK(firstMove.kind == InteractionKind::IntentReady && firstMove.intent,
		"unlocked world click produces the first move request");

	// Mirrors the screen's same-frame causal lock after a successful send.
	view.outstandingCommandId = 77;
	const auto secondMove = DispatchFullEngineCoopClientPresentationClick(
		controller, view, GridClick(43));
	CHECK(secondMove.kind == InteractionKind::Ignored && !secondMove.intent,
		"a second queued map click cannot bypass the outstanding-command lock");
	const auto selection = DispatchFullEngineCoopClientPresentationClick(
		controller, view, GridClick(22));
	CHECK(selection.kind == InteractionKind::ActorSelected &&
		!selection.intent && controller.selectedActor() == second,
		"while an order is under way another merc can be picked");
}

void TestInventoryConsumesAllWorldClicks()
{
	const std::array<TacticalEntityId,2> assigned{Id(1,101),Id(2,202)};
	const auto snapshot = Snapshot({Actor(assigned[0],0,21),Actor(assigned[1],0,22)});
	CoopSession::CoopOwnerInventorySnapshot first;
	first.actor = assigned[0];
	first.owner[0] = 1;
	first.sessionEpoch = 1;
	first.baselineId = 1;
	first.worldGeneration = 11;
	first.inventoryRevision = 1;
	first.usesNewInventory = true;
	for (std::uint16_t i = 0; i < 55; ++i)
		first.slots.push_back({i,0,0,0,CoopSession::CoopInventorySlotSupport::Empty});
	first.slots[14] = {14,45,1,100,CoopSession::CoopInventorySlotSupport::OrdinarySwappable};
	auto second = first;
	second.actor = assigned[1];
	const std::array<const CoopSession::CoopOwnerInventorySnapshot*,2> owners{&first,&second};
	auto view = View(snapshot,assigned.data(),assigned.size());
	view.ownerInventories = owners.data();
	FullEngineCoopClientController controller;
	controller.synchronize(view);
	CHECK(controller.openInventory(view),"inventory modal opens before raw semantic clicks");
	for (const unsigned held : {0u, 1u, 2u})
	{
		if (held == 1) CHECK(controller.selectInventorySource(view,14), "an item hangs on stock's cursor");
		if (held == 2) CHECK(controller.selectInventoryRecipient(view,assigned[1]) && controller.transferringInventory(),
			"and is held over a teammate's panel");
		for (const std::int32_t grid : {42, 22, 21})
		{
			const auto result = DispatchFullEngineCoopClientPresentationClick(controller,view,GridClick(grid));
			CHECK(result.kind == InteractionKind::Ignored && !result.intent &&
				controller.selectedActor() == assigned[0] && controller.inventoryOpen() &&
				controller.transferringInventory() == (held == 2) &&
				controller.inventorySourceSlot() == (held == 0 ? 0xffff : 14),
				"with the merc's panel open a click walks nobody, picks nobody and drops nothing here");
		}
	}
}
}

void TestHoverLabelPicksTheFrontmostDrawnActor()
{
	// Tile (10,10) projects to the screen origin; (11,11) lies 20 pixels lower.
	FullEngineCoopClientPresentationViewportTransform transform;
	transform.viewportRight = 800;
	transform.viewportBottom = 480;
	transform.screenOriginX = 400;
	transform.screenOriginY = 240;
	transform.renderCenterWorldX = 100;
	transform.renderCenterWorldY = 100;
	auto merc = Actor(Id(1, 2), 0, 10 * 20 + 10);
	const char16_t name[] = u"Kaboom";
	for (std::size_t i = 0; name[i]; ++i) merc.presentation.displayNameUtf16[i] = name[i];
	merc.life = 37;
	auto enemy = Actor(Id(40, 9), 1, 11 * 20 + 11, TacticalStance::Standing, true);
	auto ghost = Actor(Id(41, 9), 1, 10 * 20 + 10, TacticalStance::Standing, true);
	ghost.presentation.flags = 0;
	ghost.presentation.animationDirection = 0;
	ghost.presentation.worldXQ8 = ghost.presentation.worldYQ8 = 0;
	ghost.presentation.animationSurface = TacticalAnimationSurfaceAbsent;
	const auto world = Snapshot({merc, enemy, ghost});
	std::uint16_t terrain = 0;
	const auto heights = [&terrain](std::int32_t, std::uint16_t& height) noexcept { height = terrain; return true; };
	FullEngineCoopClientHoverLabel label;
	CHECK(ChooseFullEngineCoopClientHoverLabel(world, transform, 400, 200, heights, label) &&
		label.actor == Id(1, 2) && !label.hostile && label.life == 37 && label.maximumLife == 80 &&
		label.nameLength == 6 && label.name[0] == u'K' && label.body.footX == 400 && label.body.footY == 240 &&
		label.body.top == 192 && label.body.left == 388 && label.body.right == 412,
		"the merc whose body is under the mouse is labelled with its name and life");
	CHECK(ChooseFullEngineCoopClientHoverLabel(world, transform, 400, 230, heights, label) &&
		label.actor == Id(40, 9) && label.hostile,
		"where two bodies overlap the frontmost (lowest) one wins");
	const auto lying = [](const TacticalActorSnapshot& actor, FullEngineCoopClientActorScreenBox& box) noexcept {
		if (actor.id != Id(1, 2)) return;
		box.left = 340; box.right = 460; box.top = 225; box.bottom = 241;
	};
	CHECK(ChooseFullEngineCoopClientHoverLabel(world, transform, 345, 230, heights, label, lying) &&
		label.actor == Id(1, 2) && label.body.left == 340 && label.body.footY == 240,
		"the box of the drawn picture counts where there is one");
	CHECK(ChooseFullEngineCoopClientHoverLabel(world, transform, 400, 200, heights, label, lying) &&
		label.actor != Id(1, 2), "and the body box does not then");
	CHECK(ChooseFullEngineCoopClientHoverLabel(world, transform, 400, 500, heights, label) &&
		!label.actor.valid(), "outside the view nothing is labelled");
	CHECK(ChooseFullEngineCoopClientHoverLabel(world, transform, 470, 200, heights, label) &&
		!label.actor.valid(), "open ground has no label, and an undrawn actor never gets one");
	{
		// N goes from the front one back to the ground and round again.
		const auto pick = [&](auto counts) {
			FullEngineCoopClientHoverLabel under;
			(void)ChooseFullEngineCoopClientHoverLabel(world, transform, 400, 230, heights, under,
				FullEngineCoopClientNoPictureBox{}, counts);
			return under.actor;
		};
		FullEngineCoopClientHoverCycle cycle;
		const auto next = [&](std::int32_t tile) {
			return cycle.next(tile, [&](auto left) {
				return pick([&left](const TacticalActorSnapshot& actor) noexcept { return left(actor.id); });
			});
		};
		const auto found = [&](std::int32_t tile) {
			const TacticalEntityId actor = pick([&cycle](const TacticalActorSnapshot& one) noexcept { return cycle.counts(one.id); });
			cycle.chosen(actor.valid(), tile);
			return actor;
		};
		CHECK(found(7) == Id(40, 9), "without the key the front one is found");
		CHECK(next(7) && found(7) == Id(1, 2) && found(8) == Id(1, 2), "then the one behind, as long as they are under the mouse");
		CHECK(next(8) && !found(8).valid() && !found(8).valid() && cycle.active(), "then the ground they stand on");
		CHECK(next(8) && found(8) == Id(40, 9) && next(8) && next(8) && !found(9).valid() && !cycle.active() &&
			found(9) == Id(40, 9), "then the front one again, and another tile ends it");
		CHECK(next(9), "it starts anew");
		cycle.chosen(false, 9);
		CHECK(!cycle.active(), "somebody who walked away ends it");
		CHECK(!cycle.next(3, [](auto) { return TacticalEntityId{}; }) && !cycle.active(), "with nobody there the key does nothing");
		CHECK(pick([](const TacticalActorSnapshot& actor) noexcept { return actor.grid == 10 * 20 + 10; }) == Id(1, 2),
			"with Shift only somebody on the tile counts");
	}
	auto tank = Actor(Id(42, 9), 1, 11 * 20 + 11, TacticalStance::Standing, true);
	tank.presentation.bodyType = static_cast<std::uint8_t>(FullEngineCoopClientBigBody::TankNorthWest);
	const auto armour = Snapshot({merc, tank});
	CHECK(ChooseFullEngineCoopClientHoverLabel(armour, transform, 320, 220, heights, label) &&
		label.actor == Id(42, 9) && label.hostile && label.body.left == 300 && label.body.right == 487,
		"a tank is under the mouse anywhere on its picture");
	CHECK(ChooseFullEngineCoopClientHoverLabel(armour, transform, 400, 220, heights, label) &&
		label.actor == Id(1, 2), "a merc behind it can still be picked");
	CHECK(ChooseFullEngineCoopClientHoverLabel(armour, transform, 280, 220, heights, label) &&
		!label.actor.valid(), "the ground beside the tank is the ground");
	terrain = 6;
	CHECK(ChooseFullEngineCoopClientHoverLabel(world, transform, 400, 190, heights, label) &&
		label.actor == Id(1, 2) && label.body.footY == 234, "terrain height raises the body as the renderer does");
	auto roof = merc;
	roof.presentation.heightAdjustment = 58;
	roof.stance = TacticalStance::Prone;
	FullEngineCoopClientActorScreenBox body;
	CHECK(ProjectFullEngineCoopClientActorBody(transform, roof, 0, body) && body.footY == 182 &&
		body.right - body.left == 40 && body.bottom - body.top == 22,
		"a merc on a roof is raised by its height adjustment; prone is low and wide");
	FullEngineCoopClientPresentationViewportTransform invalid;
	CHECK(!ProjectFullEngineCoopClientActorBody(invalid, merc, 0, body), "no projection without a view");
}

void TestDamageNumbersFollowLostLife()
{
	FullEngineCoopClientDamageTracker tracker;
	auto merc = Actor(Id(1, 2), 0, 210);
	auto enemy = Actor(Id(40, 9), 1, 231, TacticalStance::Standing, true);
	std::array<FullEngineCoopClientDamageNumber, FullEngineCoopClientDamageNumbers> shown{};
	tracker.observe(Snapshot({merc, enemy}), 11, 1000);
	CHECK(tracker.shown(1000, shown) == 0, "a world's first snapshot floats no damage");
	enemy.life = 62;
	tracker.observe(Snapshot({merc, enemy}), 11, 1100);
	CHECK(tracker.shown(1100, shown) == 1 && shown[0].pose.id == Id(40, 9) && shown[0].damage == 18,
		"life lost since the previous snapshot floats as one number");
	enemy.life = 55;
	tracker.observe(Snapshot({merc, enemy}), 11, 2900);
	CHECK(tracker.shown(2900, shown) == 1 && shown[0].damage == 25 && shown[0].drift(2900) == 7,
		"a hit while it shows adds to it and restarts it, the drift going on");
	CHECK(tracker.shown(4899, shown) == 1 && tracker.shown(4900, shown) == 0,
		"it shows for eight steps of 250 ms after the latest hit");
	merc.life = 60;
	tracker.observe(Snapshot({merc, enemy}), 11, 5000);
	merc.life = 70;
	tracker.observe(Snapshot({merc, enemy}), 11, 7100);
	CHECK(tracker.shown(7100, shown) == 0, "regained life floats nothing");
	enemy.life = 0;
	tracker.observe(Snapshot({merc, enemy}), 11, 8000);
	tracker.observe(Snapshot({merc}), 11, 8100);
	CHECK(tracker.shown(8100, shown) == 1 && shown[0].pose.id == Id(40, 9) && shown[0].pose.grid == 231 &&
		shown[0].damage == 55, "a killing hit still floats where the soldier was last seen");
	tracker.observe(Snapshot({merc}), 12, 8200);
	CHECK(tracker.shown(8200, shown) == 0, "a new world forgets every number");
}

void TestDamageNumbersAsTheServerTellsThem()
{
	FullEngineCoopClientDamageTracker tracker;
	auto merc = Actor(Id(1, 2), 0, 210);
	auto enemy = Actor(Id(40, 9), 1, 231, TacticalStance::Standing, true);
	std::array<FullEngineCoopClientDamageNumber, FullEngineCoopClientDamageNumbers> shown{};
	tracker.observe(Snapshot({merc, enemy}), 11, 1000, true);
	enemy.life = 62;
	tracker.observe(Snapshot({merc, enemy}), 11, 1100, true);
	CHECK(tracker.shown(1100, shown) == 0, "where the server tells the numbers a lower life shows none of its own");
	tracker.add(enemy, 7, false, 1200);
	tracker.add(merc, -5, false, 1200);
	CHECK(tracker.shown(1200, shown) == 2 && shown[0].pose.id == Id(40, 9) && shown[0].damage == 7 && !shown[0].hidden &&
		shown[1].pose.id == Id(1, 2) && shown[1].damage == -5, "each number floats as told, life won back below zero");
	tracker.add(merc, 5, false, 1250);
	CHECK(tracker.shown(1250, shown) == 1 && shown[0].pose.id == Id(40, 9), "life won back and lost again shows no number");
	tracker.add(merc, -5, false, 1250);
	tracker.add(enemy, 1, true, 1300);
	CHECK(tracker.shown(1300, shown) == 2 && shown[0].hidden, "a hit whose damage the game keeps secret makes the number secret");
	enemy.grid = 232;
	tracker.observe(Snapshot({merc, enemy}), 11, 1400, true);
	CHECK(tracker.shown(1400, shown) == 2 && shown[0].pose.grid == 232, "the number goes along with whoever was hit");
	CHECK(tracker.shown(1250 + FullEngineCoopClientDamageLifetimeMs, shown) == 1, "each lasts as long as stock's");
	merc.life = 50;
	tracker.observe(Snapshot({merc, enemy}), 11, 9000, true);
	merc.life = 40;
	tracker.observe(Snapshot({merc, enemy}), 11, 9100);
	CHECK(tracker.shown(9100, shown) == 1 && shown[0].damage == 10, "and without the server's word the lower life counts again");
}

// In stock a walking merc moves with every frame, not only when a snapshot comes.
void TestPeopleWalkBetweenTwoSnapshots()
{
	const auto walk = std::make_unique<FullEngineCoopClientWalkPolicy>();
	using Place = FullEngineCoopClientWalkPolicy::Place;
	const auto at = [&](TacticalEntityId who, std::uint64_t now) {
		Place place{-1, -1, -1};
		walk->show(now, [&](TacticalEntityId actor, const Place& where) { if (actor == who) place = where; });
		return place;
	};
	const auto stands = [](TacticalActorSnapshot& actor, int x, int y, int height = 0) {
		actor.grid = y / TacticalWorldCellSize * 20 + x / TacticalWorldCellSize;
		actor.presentation.worldXQ8 = x * TacticalWorldCoordinateScale;
		actor.presentation.worldYQ8 = y * TacticalWorldCoordinateScale;
		actor.presentation.heightAdjustment = static_cast<std::int16_t>(height);
	};
	auto merc = Actor(Id(1, 2), 0, 210), enemy = Actor(Id(40, 9), 1, 231);
	stands(merc, 100, 100); stands(enemy, 110, 110);
	walk->observe(Snapshot({merc, enemy}), 11, 1000);
	CHECK((at(Id(1, 2), 1000) == Place{100, 100, 0}) && (at(Id(40, 9), 1000) == Place{110, 110, 0}),
		"at first everybody is where the snapshot says");
	stands(merc, 104, 100);
	walk->observe(Snapshot({merc, enemy}), 11, 1080);
	CHECK((at(Id(1, 2), 1080) == Place{100, 100, 0}) && (at(Id(1, 2), 1120) == Place{102, 100, 0}) &&
		(at(Id(1, 2), 1160) == Place{104, 100, 0}) && (at(Id(1, 2), 5000) == Place{104, 100, 0}),
		"a step takes as long as the snapshots are apart, and then they stand there");
	CHECK((at(Id(40, 9), 1120) == Place{110, 110, 0}), "whoever stands still stands still");
	stands(merc, 108, 104, 10);
	walk->observe(Snapshot({merc, enemy}), 11, 1120);
	CHECK((at(Id(1, 2), 1120) == Place{102, 100, 0}) && (at(Id(1, 2), 1140) == Place{105, 102, 5}),
		"an early snapshot goes on from where they are drawn, never back");
	walk->observe(Snapshot({merc, enemy}), 11, 1150);
	CHECK((at(Id(1, 2), 1160) == Place{108, 104, 10}), "a snapshot about something else does not slow a step down");
	stands(merc, 111, 104, 10);
	walk->observe(Snapshot({merc, enemy}), 11, 9000);
	CHECK((at(Id(1, 2), 9050) == Place{109.5f, 104, 10}) && (at(Id(1, 2), 9100) == Place{111, 104, 10}),
		"the first step after a rest is a usual one");
	stands(merc, 150, 104, 10);
	walk->observe(Snapshot({merc, enemy}), 11, 9100);
	CHECK((at(Id(1, 2), 9100) == Place{150, 104, 10}), "somebody far away at once did not walk there");
	auto newcomer = Actor(Id(1, 3), 0, 210);
	stands(newcomer, 149, 104);
	walk->observe(Snapshot({newcomer, enemy}), 11, 9200);
	CHECK((at(Id(1, 3), 9200) == Place{149, 104, 0}) && (at(Id(1, 2), 9200) == Place{-1, -1, -1}),
		"another person in the same slot does not come from where the last one was");
	stands(newcomer, 140, 104);
	walk->observe(Snapshot({newcomer, enemy}), 12, 9300);
	CHECK((at(Id(1, 3), 9300) == Place{140, 104, 0}) && walk->worldGeneration() == 12, "nobody walks from one sector into another");
	walk->clear();
	CHECK((at(Id(1, 3), 9300) == Place{-1, -1, -1}) && walk->worldGeneration() == 0, "without a world there is nobody");
}

// 11.20: stock's move clicks (Turn Based Input.cpp): in turn-based combat the
// first click only arms (C_WAIT_FOR_CONFIRM) and the next one moves to the tile
// clicked then (C_MOVE_MERC); real time moves at once. Another merc, a new turn
// or a disarm (right-click, a sent command) ends the confirm mode.
void TestTurnBasedMovesNeedStocksConfirmClick()
{
	const TacticalEntityId first = Id(1, 101);
	const TacticalEntityId second = Id(2, 202);
	const std::array<TacticalEntityId, 2> assigned{first, second};
	TacticalTurnSnapshot realTime;
	TacticalWorldSnapshot peaceful;
	CHECK(TacticalWorldSnapshot::create(11, TacticalWorldDimensions{20, 20}, TacticalSectorSnapshot{9, 2, 0, true},
		realTime, {Actor(first, 0, 21), Actor(second, 0, 22)}, {}, peaceful) == TacticalSnapshotCreateError::None,
		"real-time fixture is canonical");
	auto calm = View(peaceful, assigned.data(), assigned.size());
	FullEngineCoopClientController controller;
	controller.synchronize(calm);
	const auto now = DispatchFullEngineCoopClientPresentationClick(controller, calm, GridClick(42));
	CHECK(now.kind == InteractionKind::IntentReady && !controller.moveArmed(calm), "real time moves on the first click");

	const TacticalWorldSnapshot combat = Snapshot({Actor(first, 0, 21), Actor(second, 0, 22)});
	auto view = View(combat, assigned.data(), assigned.size());
	FullEngineCoopClientController tb;
	tb.synchronize(view);
	CHECK(DispatchFullEngineCoopClientPresentationClick(tb, view, GridClick(42)).kind == InteractionKind::MoveArmed &&
		tb.moveArmed(view), "the first combat click arms");
	const auto moved = DispatchFullEngineCoopClientPresentationClick(tb, view, GridClick(43));
	const auto* const move = std::get_if<CoopSession::MoveTacticalIntent>(&moved.intent.payload);
	CHECK(moved.kind == InteractionKind::IntentReady && move && move->destinationGrid == 43 && !tb.moveArmed(view),
		"the confirming click moves to the tile clicked then and ends the confirm mode");
	CHECK(DispatchFullEngineCoopClientPresentationClick(tb, view, GridClick(42)).kind == InteractionKind::MoveArmed,
		"armed again");
	tb.disarmMove();
	CHECK(!tb.moveArmed(view) &&
		DispatchFullEngineCoopClientPresentationClick(tb, view, GridClick(42)).kind == InteractionKind::MoveArmed,
		"a disarm (a right-click or a sent command) makes the next click arm again");
	CHECK(tb.selectActor(view, second) && !tb.moveArmed(view), "another merc ends the confirm mode");
	CHECK(DispatchFullEngineCoopClientPresentationClick(tb, view, GridClick(44)).kind == InteractionKind::MoveArmed,
		"the other merc arms anew");
	TacticalTurnSnapshot later;
	later.turnBased = true; later.inCombat = true; later.activeTeam = 0; later.serial = 8;
	TacticalWorldSnapshot nextTurn;
	CHECK(TacticalWorldSnapshot::create(11, TacticalWorldDimensions{20, 20}, TacticalSectorSnapshot{9, 2, 0, true},
		later, {Actor(first, 0, 21), Actor(second, 0, 22)}, {}, nextTurn) == TacticalSnapshotCreateError::None,
		"next-turn fixture is canonical");
	const auto turned = View(nextTurn, assigned.data(), assigned.size());
	CHECK(!tb.moveArmed(turned) &&
		DispatchFullEngineCoopClientPresentationClick(tb, turned, GridClick(44)).kind == InteractionKind::MoveArmed,
		"a new turn ends the confirm mode");
}

int main()
{
	TestDamageNumbersFollowLostLife();
	TestDamageNumbersAsTheServerTellsThem();
	TestPeopleWalkBetweenTwoSnapshots();
	TestHoverLabelPicksTheFrontmostDrawnActor();
	TestFaceClicksAreNotForTheWorld();
	TestNormalGridClicksSelectBeforeMoving();
	TestEmptyGridProducesStanceMovementModesWithoutMutation();
	TestAimingNeverFallsThroughToAMove();
	TestClicksMeanTheLevelInView();
	TestDoorMenuConsumesWorldClicks();
	TestEquippedMedicalKitUsesExactAdjacentPatient();
	TestOrderUnderWayBlocksMovesButNotSelection();
	TestInventoryConsumesAllWorldClicks();
	TestTurnBasedMovesNeedStocksConfirmClick();
	if (Failures != 0)
	{
		std::printf("%d full-engine co-op presentation interaction test(s) failed\n",
			Failures);
		return 1;
	}
	std::printf("full-engine co-op presentation interaction tests passed\n");
	return 0;
}
