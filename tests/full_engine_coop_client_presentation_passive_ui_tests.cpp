#include "Ja2/FullEngineCoopClientPresentationPassiveUi.h"

#include <Multiplayer/CoopTacticalProtocol.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <limits>
#include <utility>
#include <vector>

namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, m); } } while (0)

TacticalActorSnapshot Actor(std::uint16_t slot, std::uint32_t incarnation,
	std::int32_t grid, const TacticalWorldDimensions& dimensions,
	bool hostile = false, std::int8_t level = 0,
	bool active = true, bool inSector = true, bool pose = true)
{
	TacticalActorSnapshot actor;
	actor.id = {slot, incarnation};
	actor.grid = grid;
	actor.level = level;
	actor.active = active;
	actor.inSector = inSector;
	actor.hostileToPlayerTeam = hostile;
	actor.life = 50;
	actor.maximumLife = 50;
	if (pose)
	{
		actor.presentation.flags = TacticalActorRenderPosePresent;
		actor.presentation.animationSurface = 0;
		actor.presentation.worldXQ8 =
			(grid % dimensions.columns) * TacticalWorldCellSize *
			TacticalWorldCoordinateScale;
		actor.presentation.worldYQ8 =
			(grid / dimensions.columns) * TacticalWorldCellSize *
			TacticalWorldCoordinateScale;
	}
	return actor;
}

TacticalWorldSnapshot Snapshot(std::uint64_t generation, const char* map,
	std::vector<TacticalActorSnapshot> actors,
	TacticalWorldDimensions dimensions = {20, 10},
	std::vector<TacticalDoorSnapshot> doors = {})
{
	TacticalSectorSnapshot sector{9, 10, 0, true};
	CHECK(AssignTacticalMapAssetKey(sector.mapAssetKey, map,
		std::strlen(map) + 1), "fixture map key is valid");
	TacticalWorldSnapshot snapshot;
	CHECK(TacticalWorldSnapshot::create(generation, dimensions, sector,
		TacticalTurnSnapshot{true, true, 0, 1}, std::move(actors),
		std::move(doors), snapshot) ==
		TacticalSnapshotCreateError::None, "fixture snapshot is valid");
	return snapshot;
}

CoopSession::CoopTacticalIntentReceipt FeedbackReceipt(
	std::uint64_t worldGeneration, std::uint64_t commandId,
	CoopSession::CoopTacticalIntentReceiptStatus status,
	CoopSession::CoopTacticalIntentReceiptReason reason)
{
	CoopSession::CoopTacticalIntentReceipt receipt;
	receipt.state.sessionEpoch = 71;
	receipt.state.worldGeneration = worldGeneration;
	receipt.state.revision = 9;
	receipt.state.turnSerial = 3;
	receipt.peerIdentity[0] = 0x41;
	receipt.commandId = commandId;
	receipt.nextExpectedCommandId = commandId ==
		(std::numeric_limits<std::uint64_t>::max)()
		? 0 : commandId + 1;
	receipt.status = status;
	receipt.reason = reason;
	receipt.authoritativeSequence =
		status == CoopSession::CoopTacticalIntentReceiptStatus::Rejected
			? 0 : 100 + commandId;
	receipt.simulationTick = 700;
	return receipt;
}

FullEngineCoopClientPassiveUiLayout Layout(
	std::int32_t screenWidth = 1280,
	std::int32_t panelWidth = 800)
{
	return {screenWidth, 720,
		{(screenWidth - panelWidth) / 2, 600,
		 (screenWidth - panelWidth) / 2 + panelWidth, 720},
		{screenWidth - 110, 613, screenWidth - 22, 657}};
}

FullEngineCoopClientPassiveUiProjection Projection(
	const FullEngineCoopClientPassiveUiLayout& layout)
{
	return {layout.radar, 0.1, 0.1, 40, 20,
		100, 100, 100, 50};
}

void TestOwnedModelMembershipAndRefresh()
{
	const TacticalWorldDimensions dimensions{20, 10};
	const auto first = Snapshot(7, "A9.dat", {
		Actor(1, 4, 21, dimensions),
		Actor(2, 5, 22, dimensions, false, 1),
		Actor(3, 6, 23, dimensions, true),
		Actor(4, 7, 24, dimensions, false, 0, false, false, false),
		Actor(5, 8, 25, dimensions, false, 0, true, true, false)});
	const TacticalEntityId assigned[]{{1, 4}, {2, 5}};
	FullEngineCoopClientPassiveUiModel model;
	CHECK(BuildFullEngineCoopClientPassiveUiModel(first, assigned, 2,
		{2, 5}, model) == FullEngineCoopClientPassiveUiModelResult::Success,
		"valid committed snapshot builds an owned model");
	CHECK(model.worldGeneration == 7 && model.markers.size() == 3 &&
		model.markers[0].kind ==
			FullEngineCoopClientPassiveMarkerKind::Assigned &&
		model.markers[1].selected && model.markers[1].level == 1 &&
		model.markers[2].kind ==
			FullEngineCoopClientPassiveMarkerKind::Hostile,
		"membership, hostility, exact assignment, selection, and level are copied");
	CHECK(model.markers[2].actor == (TacticalEntityId{3, 6}) &&
		model.markers[2].hostile,
		"hostile pin eligibility is limited to authority-published snapshot membership");

	const auto refreshed = Snapshot(7, "A9.dat",
		{Actor(3, 6, 29, dimensions, true, 1)});
	CHECK(BuildFullEngineCoopClientPassiveUiModel(refreshed, nullptr, 0,
		{}, model) == FullEngineCoopClientPassiveUiModelResult::Success &&
		model.markers.size() == 1 && model.markers[0].actor ==
			(TacticalEntityId{3, 6}) && model.markers[0].grid == 29,
		"revision replacement contains no stale or removed actor pins");

	const auto retained = model.markers;
	const TacticalEntityId duplicate[]{{3, 6}, {3, 6}};
	CHECK(BuildFullEngineCoopClientPassiveUiModel(refreshed, duplicate, 2,
		{}, model) ==
		FullEngineCoopClientPassiveUiModelResult::InvalidAssignments &&
		model.markers == retained,
		"invalid assignment input leaves the previous model untouched");
}

void TestAssignmentsAreExactAndOfOneTeam()
{
	const TacticalWorldDimensions dimensions{20, 10};
	std::vector<TacticalActorSnapshot> actors;
	std::vector<TacticalEntityId> assigned;
	for (std::uint16_t index = 0; index < 8; ++index)
	{
		auto actor = Actor(static_cast<std::uint16_t>(index + 1),
			static_cast<std::uint32_t>(100 + index), 21 + index, dimensions);
		actor.team = 4;
		assigned.push_back(actor.id);
		actors.push_back(actor);
	}
	const auto snapshot = Snapshot(17, "B10.dat", actors, dimensions);
	FullEngineCoopClientPassiveUiModel model;
	CHECK(BuildFullEngineCoopClientPassiveUiModel(snapshot, assigned.data(), assigned.size(), assigned[6], model) ==
		FullEngineCoopClientPassiveUiModelResult::Success && model.markers.size() == 8 &&
		model.markers[6].selected && !model.markers[5].selected && model.markers[6].team == 4,
		"every assigned merc has a marker, with the team, and one of them is selected");
	const auto retainedMarkers = model.markers;
	const TacticalEntityId stale[]{{1, 100}, {99, 1}};
	CHECK(BuildFullEngineCoopClientPassiveUiModel(snapshot, stale, 2, {}, model) ==
		FullEngineCoopClientPassiveUiModelResult::InvalidAssignments && model.markers == retainedMarkers,
		"a stale assigned incarnation is rejected transactionally");
	auto mixedActors = actors;
	mixedActors[1].team = 5;
	const auto mixedSnapshot = Snapshot(18, "B10.dat", std::move(mixedActors), dimensions);
	CHECK(BuildFullEngineCoopClientPassiveUiModel(mixedSnapshot, assigned.data(), assigned.size(), assigned[0], model) ==
		FullEngineCoopClientPassiveUiModelResult::InvalidAssignments && model.markers == retainedMarkers,
		"one player's mercs cannot be of two teams");

	std::array<TacticalEntityId, 257> oversized{};
	for (std::size_t index = 0; index < oversized.size(); ++index)
		oversized[index] = {static_cast<std::uint16_t>(index + 1), 1};
	CHECK(BuildFullEngineCoopClientPassiveUiModel(snapshot, oversized.data(), oversized.size(), {}, model) ==
		FullEngineCoopClientPassiveUiModelResult::InvalidAssignments && model.markers == retainedMarkers,
		"the UI rejects ownership lists beyond the tactical wire ceiling before reading them");
	const TacticalWorldDimensions wideDimensions{300, 2};
	std::vector<TacticalActorSnapshot> tooManyActors;
	tooManyActors.reserve(257);
	for (std::uint16_t index = 0; index < 257; ++index)
		tooManyActors.push_back(Actor(static_cast<std::uint16_t>(index + 1),
			static_cast<std::uint32_t>(index + 1), index, wideDimensions));
	const auto oversizedSnapshot = Snapshot(19, "B10.dat", std::move(tooManyActors), wideDimensions);
	CHECK(BuildFullEngineCoopClientPassiveUiModel(oversizedSnapshot, nullptr, 0, {}, model) ==
		FullEngineCoopClientPassiveUiModelResult::InvalidSnapshot && model.markers == retainedMarkers,
		"a generic snapshot above the co-op 256-actor wire ceiling is rejected transactionally");
}

struct FakeServices
{
	int overlays = 0;
	bool overlaySucceeds = true;

	static bool Overlay(const FullEngineCoopClientPassiveUiModel&,
		const FullEngineCoopClientPassiveUiLayout&,
		const FullEngineCoopClientPassiveUiProjection&,
		void* context) noexcept
	{
		auto& self = *static_cast<FakeServices*>(context);
		++self.overlays;
		return self.overlaySucceeds;
	}
	FullEngineCoopClientPassiveUiServices services() { return {Overlay, this}; }
};

// Stock's merc panel is higher than its team panel and has the radar in another place;
// what floats over the battle goes along.
void TestPlaceGoesAlongWithStocksPanel()
{
	const TacticalWorldDimensions dimensions{20, 10};
	const TacticalEntityId assigned[]{{1, 4}};
	const auto snapshot = Snapshot(40, "A9.dat", {Actor(1, 4, 21, dimensions)});
	FakeServices fake;
	FullEngineCoopClientPresentationPassiveUi ui(fake.services());
	CHECK(!ui.updatePanel(Layout()), "nothing to change before there is a world");
	CHECK(ui.synchronize(snapshot, assigned, 1, assigned[0], Layout()) ==
		FullEngineCoopClientPassiveUiResult::Success, "over the team panel");
	auto merc = Layout();
	merc.panel.top -= 20;
	merc.radar.top -= 20;
	merc.radar.bottom -= 20;
	CHECK(ui.updatePanel(merc) && ui.layout().panel.top == merc.panel.top &&
		ui.render(Projection(merc)) == FullEngineCoopClientPassiveUiRenderResult::Success && fake.overlays == 1,
		"over the merc panel");
	CHECK(ui.render(Projection(Layout())) == FullEngineCoopClientPassiveUiRenderResult::NotReady && fake.overlays == 1,
		"and only with the radar where that panel has it");
	auto bad = merc;
	bad.panel.bottom = bad.screenHeight + 1;
	CHECK(!ui.updatePanel(bad) && ui.layout().panel.bottom == merc.panel.bottom, "a place off the screen is refused");
}

void TestOwnedDoorMarkerRefreshAndRemoval()
{
	const TacticalWorldDimensions dimensions{20, 10};
	const TacticalEntityId assigned[]{{1, 4}};
	const auto first = Snapshot(29, "A9.dat",
		{Actor(1, 4, 21, dimensions)}, dimensions,
		{{22, 41, false}, {43, 77, true}});
	FakeServices fake;
	FullEngineCoopClientPresentationPassiveUi ui(fake.services());
	CHECK(ui.synchronize(first, assigned, 1, assigned[0], Layout()) ==
			FullEngineCoopClientPassiveUiResult::Success &&
		ui.model().doors == std::vector<FullEngineCoopClientPassiveDoorMarker>(
			{{22, 41, false, false}, {43, 77, true, false}}),
		"the passive model owns every exact authority door identity and state");

	const auto refreshed = Snapshot(29, "A9.dat",
		{Actor(1, 4, 21, dimensions)}, dimensions,
		{{22, 42, true}});
	CHECK(ui.synchronize(refreshed, assigned, 1, assigned[0], Layout()) ==
			FullEngineCoopClientPassiveUiResult::Success &&
		ui.model().doors.size() == 1 &&
		ui.model().doors[0] ==
			(FullEngineCoopClientPassiveDoorMarker{22, 42, true, false}),
		"same-world refresh replaces a swapped door token/state and removes absent doors");
}

void TestCommandFeedbackRefreshAndTransactionalRejection()
{
	using FeedbackState =
		FullEngineCoopClientPresentationCommandFeedbackState;
	using ReceiptStatus = CoopSession::CoopTacticalIntentReceiptStatus;
	using ReceiptReason = CoopSession::CoopTacticalIntentReceiptReason;

	const TacticalWorldDimensions dimensions{20, 10};
	const auto snapshot = Snapshot(31, "A9.dat",
		{Actor(1, 4, 21, dimensions)});
	const TacticalEntityId assigned[]{{1, 4}};
	FakeServices fake;
	FullEngineCoopClientPresentationPassiveUi ui(fake.services());
	CHECK(ui.synchronize(snapshot, assigned, 1, assigned[0], Layout()) ==
			FullEngineCoopClientPassiveUiResult::Success &&
		ui.model().commandFeedback.feedback.state == FeedbackState::None &&
		std::strcmp(ui.model().commandFeedback.ascii.data(),
			"No command submitted") == 0,
		"a synchronized native UI initializes neutral command feedback");

	CHECK(ui.updateCommandFeedback({31, 42, false, {}}) &&
		ui.model().commandFeedback.feedback.state ==
			FeedbackState::Submitted &&
		ui.model().commandFeedback.feedback.commandId == 42 &&
		std::strcmp(ui.model().commandFeedback.ascii.data(),
			"Command 42 submitted") == 0,
		"an outstanding command refreshes the native model before a receipt arrives");

	const auto queued = FeedbackReceipt(
		31, 42, ReceiptStatus::Queued, ReceiptReason::None);
	CHECK(ui.updateCommandFeedback({31, 42, true, queued}) &&
		ui.model().commandFeedback.feedback.state == FeedbackState::Accepted &&
		ui.model().commandFeedback.feedback.hasReceipt &&
		ui.model().commandFeedback.feedback.status == ReceiptStatus::Queued &&
		std::strcmp(ui.model().commandFeedback.ascii.data(),
			"Command 42 accepted (queued)") == 0,
		"a matching authority queue receipt is exposed as accepted, not applied");

	const auto applied = FeedbackReceipt(
		31, 42, ReceiptStatus::Applied, ReceiptReason::None);
	CHECK(ui.updateCommandFeedback({31, 0, true, applied}) &&
		ui.model().commandFeedback.feedback.state == FeedbackState::Applied &&
		ui.model().commandFeedback.feedback.commandId == 42 &&
		std::strcmp(ui.model().commandFeedback.ascii.data(),
			"Command 42 applied") == 0,
		"a terminal authority application replaces accepted feedback without a snapshot refresh");

	const auto rejected = FeedbackReceipt(
		31, 43, ReceiptStatus::Rejected, ReceiptReason::ActorUnavailable);
	CHECK(ui.updateCommandFeedback({31, 0, true, rejected}) &&
		ui.model().commandFeedback.feedback.state == FeedbackState::Rejected &&
		ui.model().commandFeedback.feedback.reason ==
			ReceiptReason::ActorUnavailable &&
		std::strcmp(ui.model().commandFeedback.ascii.data(),
			"Command 43 rejected (actor unavailable)") == 0,
		"an authority rejection retains its exact command and reason in the native model");

	CHECK(ui.updateCommandFeedback({31, 0, true, rejected, 31,
			FullEngineCoopClientPresentationLocalFailure::WireFailure}) &&
		ui.model().commandFeedback.feedback.state ==
			FeedbackState::LocalFailure &&
		!ui.model().commandFeedback.feedback.hasReceipt &&
		std::strcmp(ui.model().commandFeedback.ascii.data(),
			"Command not sent: network write failed") == 0,
		"a current local send failure replaces an older terminal receipt without claiming authority");

	const auto retained = ui.model().commandFeedback;
	const auto futureWorld = FeedbackReceipt(
		32, 44, ReceiptStatus::Applied, ReceiptReason::None);
	CHECK(!ui.updateCommandFeedback({31, 0, true, futureWorld}) &&
		ui.model().commandFeedback == retained,
		"a future-world receipt is rejected without partially replacing visible feedback");

	CHECK(!ui.updateCommandFeedback({32, 0, false, {}}) &&
		ui.model().commandFeedback == retained,
		"an input for a world other than the synchronized model is rejected transactionally");

	CHECK(!ui.updateCommandFeedback({31, 42, true, applied}) &&
		ui.model().commandFeedback == retained,
		"a terminal receipt that still claims its command is outstanding preserves the prior model");
}

void TestControlFeedbackAndExactTargetMarkerRefresh()
{
	using Mode = FullEngineCoopClientPresentationControlMode;
	const TacticalWorldDimensions dimensions{20, 10};
	TacticalDoorSnapshot lever{43, 45, false};
	lever.wallSwitch = true;
	const auto snapshot = Snapshot(37, "A9.dat",
		{Actor(1, 4, 21, dimensions),
		 Actor(7, 9, 42, dimensions, true, 1)},
		dimensions, {TacticalDoorSnapshot{22, 41, false}, TacticalDoorSnapshot{41, 44, false, true}, lever});
	const TacticalEntityId assigned[]{{1, 4}};
	FakeServices fake;
	FullEngineCoopClientPresentationPassiveUi ui(fake.services());
	CHECK(ui.synchronize(snapshot, assigned, 1, assigned[0], Layout()) ==
			FullEngineCoopClientPassiveUiResult::Success &&
		ui.model().controlFeedback.feedback.mode == Mode::None &&
		ui.model().doors == std::vector<FullEngineCoopClientPassiveDoorMarker>(
			{{22, 41, false, false}}),
		"a synchronized native UI starts with one owned unselected door marker");

	FullEngineCoopClientPresentationControlFeedbackInput attack;
	attack.currentWorldGeneration = 37;
	attack.assignedActors[0] = assigned[0];
	attack.assignedActorCount = 1;
	attack.selectedActor = assigned[0];
	attack.mode = Mode::Attack;
	attack.attackTarget = {7, 9};
	attack.attackAimTime = 4;
	CHECK(ui.updateControlFeedback(snapshot, attack) &&
		ui.model().controlFeedback.feedback.mode == Mode::Attack &&
		ui.model().controlFeedback.feedback.attackTarget ==
			(TacticalEntityId{7, 9}) &&
		ui.model().controlFeedback.feedback.attackTargetGrid == 42 &&
		ui.model().controlFeedback.feedback.attackTargetLevel == 1 &&
		ui.model().controlFeedback.feedback.attackAimTime == 4 &&
		ui.model().controlFeedback.feedback.turnBased &&
		std::count_if(ui.model().markers.begin(), ui.model().markers.end(),
			[](const auto& marker) { return marker.targeted; }) == 1 &&
		ui.model().markers[1].targeted,
		"attack mode publishes the exact authority target and one distinct target marker");

	// A gun aimed with no actor (nothing picked yet, or a tile) keeps the view:
	// it used to fail the refresh, which dropped the whole tactical view.
	auto untargeted = attack;
	untargeted.attackTarget = {};
	untargeted.attackAimTime = 1;
	CHECK(ui.updateControlFeedback(snapshot, untargeted) &&
		ui.model().controlFeedback.feedback.mode == Mode::Attack &&
		!ui.model().controlFeedback.feedback.attackTarget.valid() &&
		ui.model().controlFeedback.feedback.attackTargetGrid == -1 &&
		ui.model().controlFeedback.feedback.attackAimTime == 1 &&
		std::none_of(ui.model().markers.begin(), ui.model().markers.end(),
			[](const auto& marker) { return marker.targeted; }),
		"aiming with nothing picked keeps the view and marks no actor");
	untargeted.attackTileGrid = 44;
	CHECK(ui.updateControlFeedback(snapshot, untargeted) &&
		!ui.model().controlFeedback.feedback.attackTarget.valid() &&
		ui.model().controlFeedback.feedback.attackTargetGrid == 44 &&
		ui.model().controlFeedback.feedback.attackAimTime == 1 &&
		std::none_of(ui.model().markers.begin(), ui.model().markers.end(),
			[](const auto& marker) { return marker.targeted; }),
		"aiming at a tile keeps the view and marks no actor");
	CHECK(ui.updateControlFeedback(snapshot, attack), "an actor target can be picked again");

	const auto retainedPlan = ui.model().controlFeedback;
	const auto retainedMarkers = ui.model().markers;
	auto stale = attack;
	stale.attackTarget = {7, 10};
	CHECK(!ui.updateControlFeedback(snapshot, stale) &&
		ui.model().controlFeedback == retainedPlan &&
		ui.model().markers == retainedMarkers,
		"a stale target incarnation preserves both feedback and radar state transactionally");

	ui.updateSelected(assigned[0]);
	CHECK(ui.model().controlFeedback.feedback.mode == Mode::None &&
		ui.model().controlFeedback.feedback.selectedActor == assigned[0] &&
		!ui.model().controlFeedback.feedback.attackTarget.valid() &&
		ui.model().controlFeedback.feedback.attackTargetGrid == -1 &&
		ui.model().controlFeedback.feedback.attackAimTime == 0 &&
		std::none_of(ui.model().markers.begin(), ui.model().markers.end(),
			[](const auto& marker) { return marker.targeted; }),
		"a selection refresh immediately invalidates stale local mode and target styling");
	CHECK(ui.updateControlFeedback(snapshot, attack),
		"attack feedback can be restored after a selection refresh");
	const TacticalEntityId staleAssignment[]{{99, 1}};
	const auto activePlan = ui.model().controlFeedback;
	const auto activeMarkers = ui.model().markers;
	CHECK(!ui.updateAssignments(staleAssignment, 1, {}) &&
		ui.model().controlFeedback == activePlan &&
		ui.model().markers == activeMarkers,
		"a rejected assignment refresh preserves control feedback and target styling transactionally");
	CHECK(ui.updateAssignments(assigned, 1, assigned[0]) &&
		ui.model().controlFeedback.feedback.mode == Mode::None &&
		ui.model().controlFeedback.feedback.selectedActor == assigned[0] &&
		!ui.model().controlFeedback.feedback.attackTarget.valid() &&
		ui.model().controlFeedback.feedback.attackTargetGrid == -1 &&
		ui.model().controlFeedback.feedback.attackAimTime == 0 &&
		std::none_of(ui.model().markers.begin(), ui.model().markers.end(),
			[](const auto& marker) { return marker.targeted; }),
		"a successful assignment refresh immediately clears stale local mode state");
	CHECK(ui.updateControlFeedback(snapshot, attack),
		"attack feedback can be restored after an assignment refresh");

	FullEngineCoopClientPresentationControlFeedbackInput none;
	none.currentWorldGeneration = 37;
	none.assignedActors[0] = assigned[0];
	none.assignedActorCount = 1;
	none.selectedActor = assigned[0];
	CHECK(ui.updateControlFeedback(snapshot, none) &&
		ui.model().controlFeedback.feedback.mode == Mode::None &&
		std::none_of(ui.model().markers.begin(), ui.model().markers.end(),
			[](const auto& marker) { return marker.targeted; }),
		"cancelling target mode clears only presentation-owned target styling");

	auto door = none;
	door.mode = Mode::Door;
	door.doorBaseGrid = 22;
	door.doorStructureId = 41;
	CHECK(ui.updateControlFeedback(snapshot, door) &&
		ui.model().controlFeedback.feedback.mode == Mode::Door &&
		ui.model().controlFeedback.feedback.doorBaseGrid == 22 &&
		ui.model().controlFeedback.feedback.doorStructureId == 41 &&
		!ui.model().controlFeedback.feedback.doorOpen &&
		ui.model().doors.size() == 1 && ui.model().doors[0].selected,
		"exact adjacent door mode selects the matching authority marker and the door state");
	const auto retainedDoorPlan = ui.model().controlFeedback;
	const auto retainedDoors = ui.model().doors;
	auto staleDoorState = door;
	staleDoorState.doorOpen = true;
	CHECK(!ui.updateControlFeedback(snapshot, staleDoorState) &&
		ui.model().controlFeedback == retainedDoorPlan &&
		ui.model().doors == retainedDoors,
		"a stale open-state identity cannot move or clear the selected door marker");
	auto crate = none;
	crate.mode = Mode::Door;
	crate.doorBaseGrid = 41;
	crate.doorStructureId = 44;
	CHECK(ui.updateControlFeedback(snapshot, crate) &&
		ui.model().controlFeedback.feedback.mode == Mode::Door &&
		ui.model().controlFeedback.feedback.doorBaseGrid == 41 &&
		ui.model().doors.size() == 1 && !ui.model().doors[0].selected,
		"a crate can be chosen for the lock menu and has no mark on the radar");
	CHECK(ui.updateControlFeedback(snapshot, door) && ui.model().doors[0].selected,
		"the door can be chosen after the crate");
	CHECK(ui.updateControlFeedback(snapshot, none) &&
		std::none_of(ui.model().doors.begin(), ui.model().doors.end(),
			[](const auto& marker) { return marker.selected; }),
		"leaving door mode clears presentation-only door selection styling");
}

void TestMedicalRefreshAssignmentsAndTeardown()
{
	const TacticalWorldDimensions dimensions{20, 10};
	const auto snapshot = Snapshot(7, "A9.dat",
		{Actor(1, 4, 21, dimensions), Actor(2, 5, 22, dimensions, true)});
	const TacticalEntityId assigned[]{{1, 4}};
	const auto layout = Layout();
	FakeServices fake;
	FullEngineCoopClientPresentationPassiveUi ui(fake.services());
	CHECK(ui.synchronize(snapshot, assigned, 1, {1, 4}, layout) ==
		FullEngineCoopClientPassiveUiResult::Success && ui.ready(),
		"the first picture of the battle is taken");

	auto refreshedFirst = Actor(1, 4, 21, dimensions);
	auto refreshedSecond = Actor(2, 5, 22, dimensions, true);
	refreshedFirst.loadout.primaryHand = {99, 1, 80};
	refreshedFirst.handMedicalKitPoints = 80;
	refreshedFirst.bleeding = 12;
	const auto medicalRefresh = Snapshot(7, "A9.dat", {refreshedFirst, refreshedSecond});
	CHECK(ui.synchronize(medicalRefresh, assigned, 1, {1, 4}, layout) ==
		FullEngineCoopClientPassiveUiResult::Success &&
		ui.model().controlFeedback.feedback.bleeding == 12 &&
		ui.model().controlFeedback.feedback.handMedicalKitPoints == 80 &&
		ui.model().controlFeedback.feedback.turnBasedFirstAid,
		"medical snapshot refresh reaches the shipping HUD model");
	refreshedFirst.medicalService = {true, refreshedSecond.id, 0};
	refreshedSecond.bleeding = 27;
	refreshedSecond.medicalService.receivingCount = 1;
	const auto providingRefresh = Snapshot(7, "A9.dat", {refreshedFirst, refreshedSecond});
	CHECK(ui.synchronize(providingRefresh, assigned, 1, {1, 4}, layout) ==
		FullEngineCoopClientPassiveUiResult::Success &&
		ui.model().controlFeedback.feedback.medicalService.providing &&
		ui.model().controlFeedback.feedback.medicalService.patient == refreshedSecond.id &&
		ui.model().controlFeedback.feedback.medicalPatientPresent &&
		ui.model().controlFeedback.feedback.medicalPatientBleeding == 27,
		"active medical service and current patient vitals reach the shipping HUD without local services");
	const auto patientDeparted = Snapshot(7, "A9.dat", {refreshedFirst});
	CHECK(ui.synchronize(patientDeparted, assigned, 1, {1, 4}, layout) ==
		FullEngineCoopClientPassiveUiResult::Success &&
		ui.model().controlFeedback.feedback.medicalService.providing &&
		!ui.model().controlFeedback.feedback.medicalPatientPresent &&
		ui.model().controlFeedback.feedback.medicalPatientBleeding == 0,
		"departed patients clear exact-target medical feedback immediately");
	refreshedFirst.medicalService = {};
	refreshedSecond.medicalService = {};
	refreshedFirst.handMedicalKitPoints = 0;
	refreshedFirst.bleeding = 0;
	const auto medicalComplete = Snapshot(7, "A9.dat", {refreshedFirst, refreshedSecond});
	CHECK(ui.synchronize(medicalComplete, assigned, 1, {1, 4}, layout) ==
		FullEngineCoopClientPassiveUiResult::Success &&
		ui.model().controlFeedback.feedback.bleeding == 0 &&
		ui.model().controlFeedback.feedback.handMedicalKitPoints == 0 &&
		ui.model().controlFeedback.feedback.medicalService == TacticalMedicalServiceSnapshot{} &&
		!ui.model().controlFeedback.feedback.medicalPatientPresent &&
		!ui.model().controlFeedback.feedback.turnBasedFirstAid,
		"cleared bleeding and kit depletion remove stale medical state from the HUD model");
	const TacticalEntityId reassigned[]{{2, 5}};
	CHECK(ui.updateAssignments(reassigned, 1, {2, 5}) &&
		ui.model().markers[0].kind ==
			FullEngineCoopClientPassiveMarkerKind::Friendly &&
		ui.model().markers[1].kind ==
			FullEngineCoopClientPassiveMarkerKind::Assigned &&
		ui.model().markers[1].selected,
		"same-revision admission changes synchronously revoke old styling and select the exact new assignment");
	const auto retainedMarkers = ui.model().markers;
	const TacticalEntityId missing[]{{99, 1}};
	CHECK(!ui.updateAssignments(missing, 1, {}) && ui.model().markers == retainedMarkers,
		"same-revision stale assignment refresh fails without partially changing marker ownership");
	const TacticalEntityId twoTeams[]{{1, 4}, {2, 5}};
	auto other = refreshedSecond;
	other.team = 3;
	CHECK(ui.synchronize(Snapshot(7, "A9.dat", {refreshedFirst, other}), assigned, 1, {1, 4}, layout) ==
		FullEngineCoopClientPassiveUiResult::Success && !ui.updateAssignments(twoTeams, 2, {1, 4}) &&
		ui.model().markers[0].selected && ui.model().markers[1].kind != FullEngineCoopClientPassiveMarkerKind::Assigned,
		"nor can one player's mercs be of two teams");
	CHECK(ui.render(Projection(layout)) ==
		FullEngineCoopClientPassiveUiRenderResult::Success && fake.overlays == 1, "one overlay for one frame");

	ui.updateSelected({99, 1});
	CHECK(!ui.model().selectedActor.valid() &&
		std::none_of(ui.model().markers.begin(), ui.model().markers.end(),
			[](const auto& marker) { return marker.selected; }),
		"unassigned local selection cannot appear as a selected marker");
	ui.teardown();
	ui.teardown();
	CHECK(!ui.ready() && ui.render(Projection(layout)) == FullEngineCoopClientPassiveUiRenderResult::NotReady,
		"teardown is idempotent");
}

void TestFailureRollbackAndFailClosedRendering()
{
	const TacticalWorldDimensions dimensions{20, 10};
	const auto snapshot = Snapshot(7, "A9.dat",
		{Actor(1, 4, 21, dimensions)});
	const TacticalEntityId assigned[]{{1, 4}};
	const auto layout = Layout();
	{
		FakeServices fake;
		auto narrow = layout;
		narrow.panel.right = narrow.panel.left +
			FullEngineCoopClientPassiveUiMinimumPanelWidth - 1;
		FullEngineCoopClientPresentationPassiveUi ui(fake.services());
		CHECK(ui.synchronize(snapshot, assigned, 1, {1, 4}, narrow) ==
			FullEngineCoopClientPassiveUiResult::InvalidInput &&
			!ui.ready(), "a panel smaller than stock's smallest is rejected");
	}
	{
		FullEngineCoopClientPresentationPassiveUi ui(FullEngineCoopClientPassiveUiServices{});
		CHECK(ui.synchronize(snapshot, assigned, 1, {1, 4}, layout) ==
			FullEngineCoopClientPassiveUiResult::InvalidInput && !ui.ready(), "nothing to draw with");
	}
	{
		FakeServices fake;
		FullEngineCoopClientPresentationPassiveUi ui(fake.services());
		CHECK(ui.synchronize(snapshot, assigned, 1, {1, 4}, layout) ==
			FullEngineCoopClientPassiveUiResult::Success,
			"render failure fixture initializes");
		fake.overlaySucceeds = false;
		CHECK(ui.render(Projection(layout)) ==
			FullEngineCoopClientPassiveUiRenderResult::OverlayFailure && fake.overlays == 1 &&
			ui.lastRenderResult() == FullEngineCoopClientPassiveUiRenderResult::OverlayFailure,
			"what could not be drawn is told");
	}
}

}

int main()
{
	TestOwnedModelMembershipAndRefresh();
	TestAssignmentsAreExactAndOfOneTeam();
	TestOwnedDoorMarkerRefreshAndRemoval();
	TestPlaceGoesAlongWithStocksPanel();
	TestCommandFeedbackRefreshAndTransactionalRejection();
	TestControlFeedbackAndExactTargetMarkerRefresh();
	TestMedicalRefreshAssignmentsAndTeardown();
	TestFailureRollbackAndFailClosedRendering();
	if (failures == 0)
		std::printf("full-engine co-op passive overlay tests passed\n");
	return failures == 0 ? 0 : 1;
}
