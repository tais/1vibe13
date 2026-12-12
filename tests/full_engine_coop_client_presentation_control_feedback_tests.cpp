#include "Ja2/FullEngineCoopClientPresentationControlFeedback.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, m); } } while (0)

using Mode = FullEngineCoopClientPresentationControlMode;
using Input = FullEngineCoopClientPresentationControlFeedbackInput;
using Plan = FullEngineCoopClientPresentationControlFeedbackPlan;
using Name = std::array<std::uint16_t, TacticalActorDisplayNameCodeUnits>;

constexpr TacticalWorldDimensions Dimensions{20, 10};

TacticalActorSnapshot Actor(std::uint16_t slot, std::uint32_t incarnation,
	std::int32_t grid, bool hostile = false, std::int8_t level = 0,
	std::int16_t life = 80)
{
	TacticalActorSnapshot actor;
	actor.id = {slot, incarnation};
	actor.team = hostile ? 1 : 0;
	actor.grid = grid;
	actor.level = level;
	actor.life = life;
	actor.maximumLife = 80;
	actor.breath = 100;
	actor.maximumBreath = 100;
	actor.active = true;
	actor.inSector = true;
	actor.hostileToPlayerTeam = hostile;
	return actor;
}

TacticalWorldSnapshot Snapshot(std::uint64_t world = 17,
	std::vector<TacticalActorSnapshot> actors = {
		Actor(1, 101, 21),
		Actor(2, 202, 23),
		Actor(7, 700, 42, true, 1),
		Actor(8, 800, 43, false),
		Actor(9, 900, 44, true, 0, 0)},
	std::vector<TacticalDoorSnapshot> doors = {
		{22, 41, false}, {80, 42, true}}, TacticalTurnSnapshot turn = {})
{
	TacticalWorldSnapshot snapshot;
	const auto result = TacticalWorldSnapshot::create(world, Dimensions,
		TacticalSectorSnapshot{9, 1, 0, true, {}},
		turn, std::move(actors), std::move(doors), snapshot);
	CHECK(result == TacticalSnapshotCreateError::None,
		"control-feedback fixture snapshot is valid");
	return snapshot;
}

Input BaseInput()
{
	Input input;
	input.currentWorldGeneration = 17;
	input.assignedActors[0] = {1, 101};
	input.assignedActors[1] = {2, 202};
	input.assignedActorCount = 2;
	input.selectedActor = {1, 101};
	return input;
}

// The None plan of a conscious selected merc with no medical state, outside
// combat: every field but the selection and consciousness keeps its default.
Plan IdlePlan(TacticalEntityId selected)
{
	Plan plan;
	plan.feedback.selectedActor = selected;
	plan.feedback.medicalActorConscious = true;
	return plan;
}

void SetDestination(Input& input, const char* digits)
{
	input.destination = {};
	input.destinationLength = static_cast<std::uint8_t>(std::strlen(digits));
	for (std::size_t index = 0; index < input.destinationLength; ++index)
		input.destination[index] = digits[index];
}

void SetPatientName(TacticalActorSnapshot& patient, const char16_t* name)
{
	patient.presentation.displayNameUtf16 = {};
	const auto length = std::char_traits<char16_t>::length(name);
	CHECK(length < patient.presentation.displayNameUtf16.size(), "patient name fixture fits its canonical bound");
	if (length >= patient.presentation.displayNameUtf16.size()) return;
	for (std::size_t index = 0; index < length; ++index)
		patient.presentation.displayNameUtf16[index] = static_cast<std::uint16_t>(name[index]);
}

void TestNoneIsAnEmptyOwnedPlan()
{
	const auto snapshot = Snapshot();
	Input input = BaseInput();
	Plan plan;
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(
			snapshot, input, plan) && plan.feedback.mode == Mode::None &&
		plan.feedback.selectedActor == (TacticalEntityId{1, 101}) &&
		plan == IdlePlan({1, 101}),
		"None produces an empty owned plan for the selected actor");

	Input spectator;
	spectator.currentWorldGeneration = 17;
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(
			snapshot, spectator, plan) &&
		!plan.feedback.selectedActor.valid() && plan == Plan{},
		"None also represents a canonical assignment-free presentation");
}

void TestMedicalFeedbackUsesReplicatedState()
{
	auto medic = Actor(1, 101, 21);
	medic.loadout.primaryHand = {99, 1, 80};
	medic.handMedicalKitPoints = 80;
	medic.bleeding = 12;
	auto input = BaseInput();
	Plan plan;
	const auto snapshot = Snapshot(17, {medic, Actor(2, 202, 23)});
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(snapshot, input, plan) &&
		plan.feedback.bleeding == 12 && plan.feedback.handMedicalKitPoints == 80 &&
		plan.feedback.medicalActorConscious && !plan.feedback.turnBasedFirstAid &&
		plan.feedback.medicalService == TacticalMedicalServiceSnapshot{} &&
		!plan.feedback.medicalPatientPresent,
		"idle feedback exposes authoritative bleeding and held-kit points, not a cure receipt");
	const auto previous = plan;
	const auto combat = Snapshot(17, {medic, Actor(2, 202, 23)}, {},
		TacticalTurnSnapshot{true, true, 0, 7});
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(combat, input, plan) &&
		plan.feedback.turnBasedFirstAid && plan.feedback.turnBased &&
		plan.feedback.bleeding == 12 && plan.feedback.handMedicalKitPoints == 80,
		"combat feedback flags that first-aid progression waits for native turn processing");
	medic.bleeding = 7;
	medic.handMedicalKitPoints = 70;
	const auto progressed = Snapshot(17, {medic, Actor(2, 202, 23)});
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(progressed, input, plan) &&
		!(plan == previous) && plan.feedback.bleeding == 7 && plan.feedback.handMedicalKitPoints == 70,
		"replicated medical progress invalidates the owned plan");
	input.mode = Mode::Destination;
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(progressed, input, plan) &&
		plan.feedback.mode == Mode::Destination && plan.feedback.bleeding == 0 &&
		plan.feedback.handMedicalKitPoints == 0 && !plan.feedback.medicalActorConscious,
		"an active command editor leaves the medical fields at their canonical defaults");
	input.mode = Mode::None;
	medic.handMedicalKitPoints = 0;
	const auto noKit = Snapshot(17, {medic, Actor(2, 202, 23)}, {},
		TacticalTurnSnapshot{true, true, 0, 7});
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(noKit, input, plan) &&
		plan.feedback.bleeding == 7 && plan.feedback.handMedicalKitPoints == 0 &&
		plan.feedback.turnBased && !plan.feedback.turnBasedFirstAid,
		"a wounded actor without a usable held kit carries no treatment state, even in combat");
	medic.bleeding = 0;
	const auto healed = Snapshot(17, {medic, Actor(2, 202, 23)});
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(healed, input, plan) &&
		plan == IdlePlan({1, 101}),
		"a healed actor with no usable held kit returns to the empty idle plan");
}

void TestActiveMedicalServicesAreCurrentAndBounded()
{
	auto medic = Actor(1, 101, 21);
	medic.loadout.primaryHand = {99, 1, 80};
	medic.handMedicalKitPoints = 80;
	medic.medicalService = {true, {2, 202}, 0};
	auto patient = Actor(2, 202, 22);
	patient.bleeding = 12;
	patient.medicalService.receivingCount = 1;
	auto input = BaseInput();
	Plan plan;
	auto current = Snapshot(17, {medic, patient});
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(current, input, plan) &&
		plan.feedback.medicalService == medic.medicalService &&
		plan.feedback.medicalPatientPresent && plan.feedback.medicalPatientBleeding == 12 &&
		plan.feedback.handMedicalKitPoints == 80 && plan.feedback.medicalActorConscious,
		"active aid names the exact current patient, current bleeding and kit points without claiming healing");
	const auto before = plan;
	patient.bleeding = 0;
	medic.handMedicalKitPoints = 70;
	current = Snapshot(17, {medic, patient});
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(current, input, plan) &&
		plan != before && plan.feedback.medicalService.providing &&
		plan.feedback.medicalPatientPresent && plan.feedback.medicalPatientBleeding == 0 &&
		plan.feedback.handMedicalKitPoints == 70,
		"zero bleeding alone does not declare the native service completed");
	input.selectedActor = patient.id;
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(current, input, plan) &&
		!plan.feedback.medicalService.providing &&
		plan.feedback.medicalService.receivingCount == 1 &&
		plan.feedback.bleeding == 0 && plan.feedback.medicalActorConscious,
		"patient feedback reflects receiving service even after bleeding reaches zero");
	patient.life = 10;
	current = Snapshot(17, {medic, patient});
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(current, input, plan) &&
		plan.feedback.medicalService.receivingCount == 1 &&
		!plan.feedback.medicalActorConscious,
		"a critically wounded recipient is captured as too weak for the Stop command native authority rejects");
	patient.life = 80;
	input.selectedActor = medic.id;
	patient.id.incarnation++;
	patient.bleeding = 9;
	input.assignedActorCount = 1;
	input.assignedActors[1] = {};
	current = Snapshot(17, {medic, patient});
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(current, input, plan) &&
		plan.feedback.medicalService.providing &&
		!plan.feedback.medicalPatientPresent && plan.feedback.medicalPatientBleeding == 0 &&
		plan.feedback.handMedicalKitPoints == 70,
		"a reused patient slot never leaks the replacement actor's medical state");
	medic.medicalService.patient = {};
	current = Snapshot(17, {medic});
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(current, input, plan) &&
		plan.feedback.medicalService.providing && !plan.feedback.medicalService.patient.valid() &&
		!plan.feedback.medicalPatientPresent && plan.feedback.handMedicalKitPoints == 70,
		"unresolved or withheld patient identity does not invent a target or fail presentation");
	medic.medicalService = {};
	medic.handMedicalKitPoints = 0;
	current = Snapshot(17, {medic});
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(current, input, plan) &&
		plan == IdlePlan(medic.id),
		"authoritative cancellation or completion clears all retained service feedback");
	medic.medicalService = {true, medic.id, 1};
	current = Snapshot(17, {medic});
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(current, input, plan) &&
		plan.feedback.medicalService == medic.medicalService &&
		plan.feedback.medicalPatientPresent && plan.feedback.medicalPatientBleeding == 0 &&
		plan.feedback.handMedicalKitPoints == 0,
		"native self service can be presented without enabling unsupported self-treatment input");
	patient.id = {65534, UINT32_MAX};
	patient.bleeding = 127;
	medic.medicalService = {true, patient.id, UINT8_MAX};
	medic.handMedicalKitPoints = UINT16_MAX;
	current = Snapshot(17, {medic, patient}, {}, TacticalTurnSnapshot{true, true, 0, 7});
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(current, input, plan) &&
		plan.feedback.medicalService == medic.medicalService &&
		plan.feedback.medicalPatientPresent && plan.feedback.medicalPatientBleeding == 127 &&
		plan.feedback.handMedicalKitPoints == UINT16_MAX &&
		plan.feedback.medicalActorConscious && plan.feedback.turnBasedFirstAid,
		"simultaneous native service and maximum wire values are captured without truncation");
}

void TestMedicalPatientNamesPreserveAuthorityUtf16()
{
	auto medic = Actor(1, 101, 21);
	medic.loadout.primaryHand = {99, 1, 80};
	medic.handMedicalKitPoints = 80;
	auto patient = Actor(2, 202, 22);
	patient.bleeding = 12;
	medic.medicalService = {true, patient.id, 0};
	auto input = BaseInput();
	Plan plan;
	SetPatientName(patient, u"Bull");
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(
		Snapshot(17, {medic, patient}), input, plan) &&
		plan.feedback.medicalPatientPresent &&
		plan.feedback.medicalPatientNameUtf16 == patient.presentation.displayNameUtf16,
		"medical service captures the current published patient name");
	const auto bull = plan;
	SetPatientName(patient, u"Vinny");
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(
		Snapshot(17, {medic, patient}), input, plan) && plan != bull &&
		plan.feedback != bull.feedback &&
		plan.feedback.medicalPatientNameUtf16 == patient.presentation.displayNameUtf16,
		"a patient name-only snapshot change invalidates the complete medical feedback plan");
	SetPatientName(patient, u"\u0416e\u0301\U0001f680");
	const Name exotic{{0x0416, 0x0065, 0x0301, 0xD83D, 0xDE80}};
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(
		Snapshot(17, {medic, patient}), input, plan) &&
		plan.feedback.medicalPatientNameUtf16 == exotic,
		"the captured patient name preserves non-Latin, combining and surrogate-pair UTF-16 units exactly");
	SetPatientName(patient, u"\u00e9");
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(
		Snapshot(17, {medic, patient}), input, plan), "first non-ASCII identity fixture builds");
	const auto accented = plan;
	SetPatientName(patient, u"\u00fc");
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(
		Snapshot(17, {medic, patient}), input, plan) &&
		plan.feedback != accented.feedback && plan != accented,
		"distinct non-ASCII names one UTF-16 unit apart still invalidate plan equality");
	SetPatientName(patient, u"");
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(
		Snapshot(17, {medic, patient}), input, plan) &&
		plan.feedback.medicalPatientPresent && plan.feedback.medicalPatientNameUtf16 == Name{} &&
		plan.feedback.medicalService.patient == patient.id,
		"a canonical empty patient name clears every prior UTF-16 unit while the exact patient identity remains");
}

void TestMedicalPatientNamesClearAndStayBounded()
{
	auto medic = Actor(1, 101, 21);
	medic.loadout.primaryHand = {99, 1, 80};
	medic.handMedicalKitPoints = UINT16_MAX;
	medic.life = 10;
	auto patient = Actor(65534, UINT32_MAX, 22);
	patient.bleeding = 127;
	medic.medicalService = {true, patient.id, UINT8_MAX};
	auto input = BaseInput();
	input.assignedActorCount = 1;
	input.assignedActors[1] = {};
	Plan plan;
	const TacticalTurnSnapshot combat{true, true, 0, 7};
	SetPatientName(patient, u"\U0001f680\U0001f680\U0001f680\U0001f680A");
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(
		Snapshot(17, {medic, patient}, {}, combat), input, plan) &&
		plan.feedback.medicalPatientPresent &&
		plan.feedback.medicalPatientNameUtf16 == patient.presentation.displayNameUtf16 &&
		plan.feedback.medicalPatientNameUtf16[TacticalActorDisplayNameCodeUnits - 2] == 'A' &&
		plan.feedback.medicalService == medic.medicalService &&
		plan.feedback.medicalPatientBleeding == 127 &&
		plan.feedback.handMedicalKitPoints == UINT16_MAX &&
		!plan.feedback.medicalActorConscious && plan.feedback.turnBasedFirstAid,
		"maximum canonical UTF-16 name and simultaneous critical service are captured whole in the plan");
	SetPatientName(patient, u"");
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(
		Snapshot(17, {medic, patient}, {}, combat), input, plan) &&
		plan.feedback.medicalPatientPresent && plan.feedback.medicalPatientNameUtf16 == Name{} &&
		plan.feedback.medicalService.patient == patient.id &&
		!plan.feedback.medicalActorConscious && plan.feedback.turnBasedFirstAid,
		"an empty name after the longest one keeps the worst-case exact identity without losing critical medic or turn facts");
	SetPatientName(patient, u"Gary");
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(
		Snapshot(17, {medic, patient}), input, plan) &&
		plan.feedback.medicalPatientNameUtf16 == patient.presentation.displayNameUtf16,
		"named patient clear fixture builds");
	patient.id.incarnation = 1;
	SetPatientName(patient, u"Bull");
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(
		Snapshot(17, {medic, patient}), input, plan) &&
		plan.feedback.medicalService.providing &&
		!plan.feedback.medicalPatientPresent && plan.feedback.medicalPatientNameUtf16 == Name{} &&
		plan.feedback.medicalPatientBleeding == 0,
		"retired or withheld patient names never leak a reused slot's new name into medical feedback");
	medic.medicalService.patient = patient.id;
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(
		Snapshot(17, {medic, patient}), input, plan) &&
		plan.feedback.medicalPatientPresent &&
		plan.feedback.medicalPatientNameUtf16 == patient.presentation.displayNameUtf16,
		"the reused slot's patient name is captured once the service names that exact patient");
	medic.medicalService = {};
	medic.handMedicalKitPoints = 0;
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(
		Snapshot(17, {medic, patient}), input, plan) &&
		!plan.feedback.medicalPatientPresent && plan.feedback.medicalPatientNameUtf16 == Name{} &&
		plan.feedback.medicalService == TacticalMedicalServiceSnapshot{},
		"service cancellation clears the complete captured name canonically");
}

void TestDestinationDigitsAndReverse()
{
	const auto snapshot = Snapshot();
	Input input = BaseInput();
	input.mode = Mode::Destination;
	Plan plan;
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(
			snapshot, input, plan) &&
		plan.feedback.mode == Mode::Destination &&
		plan.feedback.destinationLength == 0 && !plan.feedback.reverse &&
		plan.feedback.destination == input.destination,
		"an empty destination remains an editable state");

	SetDestination(input, "00199");
	input.reverse = true;
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(
			snapshot, input, plan) &&
		plan.feedback.destinationLength == 5 &&
		std::strcmp(plan.feedback.destination.data(), "00199") == 0 &&
		plan.feedback.reverse,
		"destination feedback preserves typed digits and reverse mode exactly");

	SetDestination(input, "2147483648");
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(
			snapshot, input, plan) &&
		plan.feedback.destinationLength == 10 &&
		std::strcmp(plan.feedback.destination.data(), "2147483648") == 0 &&
		plan.feedback.reverse,
		"the ten-digit editor state remains presentable before submit-time grid validation");
}

void TestAttackDerivesExactAuthorityTarget()
{
	const auto snapshot = Snapshot();
	Input input = BaseInput();
	input.mode = Mode::Attack;
	input.attackTarget = {7, 700};
	input.attackAimTime = 3;
	Plan plan;
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(
			snapshot, input, plan) &&
		plan.feedback.mode == Mode::Attack &&
		plan.feedback.attackTarget == (TacticalEntityId{7, 700}) &&
		plan.feedback.attackTargetGrid == 42 &&
		plan.feedback.attackTargetLevel == 1 &&
		plan.feedback.attackAimTime == 3 &&
		!plan.feedback.shotPreview.ready,
		"attack feedback derives exact grid and level from the current authority actor");

	input.attackAimTime = CoopSession::MaximumTacticalFirearmAimTime;
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(
			snapshot, input, plan) &&
		plan.feedback.attackAimTime ==
			CoopSession::MaximumTacticalFirearmAimTime,
		"maximum authoritative firearm aim time remains representable");
}

void TestAttackShowsTheAuthorityShotPreview()
{
	const auto snapshot = Snapshot();
	Input input = BaseInput();
	input.mode = Mode::Attack;
	input.attackTarget = {7, 700};
	input.attackAimTime = 2;
	input.shotPreview.ready = true;
	input.shotPreview.possible = true;
	input.shotPreview.chance = 63;
	input.shotPreview.maximumAim = 4;
	input.shotPreview.actionPoints = 8;
	input.shotPreview.availablePoints = 22;
	Plan plan;
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(snapshot, input, plan) &&
		plan.feedback.attackTarget == (TacticalEntityId{7, 700}) &&
		plan.feedback.attackAimTime == 2 &&
		plan.feedback.shotPreview == input.shotPreview,
		"an answered preview carries stock's numbers for exactly the aimed shot");
	input.shotPreview.possible = false;
	input.shotPreview.actionPoints = 30;
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(snapshot, input, plan) &&
		plan.feedback.shotPreview == input.shotPreview &&
		!plan.feedback.shotPreview.possible && plan.feedback.shotPreview.chance == 63 &&
		plan.feedback.shotPreview.actionPoints == 30 &&
		plan.feedback.shotPreview.availablePoints == 22,
		"a refused shot still carries its numbers and that it cannot be fired now");
	input.shotPreview.chance = 101;
	CHECK(!BuildFullEngineCoopClientPresentationControlFeedbackPlan(snapshot, input, plan),
		"a chance above 100 is not a preview");
	input.shotPreview = {};
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(snapshot, input, plan) &&
		plan.feedback.shotPreview == FullEngineCoopClientPresentationShotPreview{} &&
		plan.feedback.attackAimTime == 2 && !plan.feedback.turnBased,
		"until the answer arrives the plan carries only the plain aim");
	TacticalTurnSnapshot combat;
	combat.turnBased = true;
	combat.inCombat = true;
	const auto turnBased = Snapshot(17, {Actor(1, 101, 21), Actor(2, 202, 23), Actor(7, 700, 42, true, 1),
		Actor(8, 800, 43, false), Actor(9, 900, 44, true, 0, 0)}, {{22, 41, false}, {80, 42, true}}, combat);
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(turnBased, input, plan) &&
		plan.feedback.turnBased && plan.feedback.attackAimTime == 2,
		"in turn-based combat the plan flags that a right-click adds aim, as stock's");
}

// 10.10: stock's move cursor cost in turn-based combat. The plan carries the
// authority's price for the tile under the mouse, and the merc's bleeding.
void TestMoveCursorShowsTheAuthorityMovePreview()
{
	const auto snapshot = Snapshot();
	Input input = BaseInput();
	input.movePreview.ready = true;
	input.movePreview.possible = true;
	input.movePreview.grid = 45;
	input.movePreview.actionPoints = 16;
	input.movePreview.availablePoints = 22;
	Plan plan;
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(snapshot, input, plan) &&
		plan.feedback.mode == Mode::None && plan.feedback.movePreview == input.movePreview &&
		plan.feedback.movePreview.grid == 45 && plan.feedback.movePreview.actionPoints == 16 &&
		plan.feedback.movePreview.availablePoints == 22 && plan.feedback.movePreview.possible,
		"an answered move preview carries stock's price for the tile under the mouse");
	input.movePreview.possible = false;
	input.movePreview.actionPoints = 30;
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(snapshot, input, plan) &&
		plan.feedback.movePreview == input.movePreview &&
		plan.feedback.movePreview.grid == 45 && plan.feedback.movePreview.actionPoints == 30 &&
		plan.feedback.movePreview.availablePoints == 22 && !plan.feedback.movePreview.possible,
		"a move the merc can't pay for now still carries its price");
	const auto previous = plan;
	input.movePreview.grid = 46;
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(snapshot, input, plan) &&
		!(plan == previous) && plan.feedback.movePreview.grid == 46 &&
		plan.feedback.movePreview.actionPoints == 30 && !plan.feedback.movePreview.possible,
		"another tile is another plan");
	auto medic = Actor(1, 101, 21);
	medic.loadout.primaryHand = {99, 1, 80};
	medic.handMedicalKitPoints = 80;
	medic.bleeding = 12;
	const auto wounded = Snapshot(17, {medic, Actor(2, 202, 23)});
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(wounded, input, plan) &&
		plan.feedback.movePreview == input.movePreview &&
		plan.feedback.bleeding == 12 && plan.feedback.handMedicalKitPoints == 80,
		"a hovered tile keeps the merc's bleeding and held-kit points beside the price");
	input.movePreview.grid = Dimensions.columns * Dimensions.rows;
	CHECK(!BuildFullEngineCoopClientPresentationControlFeedbackPlan(snapshot, input, plan),
		"a tile off the map is not a preview");
	input.movePreview.grid = 46;
	input.movePreview.actionPoints = -1;
	CHECK(!BuildFullEngineCoopClientPresentationControlFeedbackPlan(snapshot, input, plan),
		"negative points are not a preview");
	input.movePreview.actionPoints = 16;
	input.mode = Mode::Attack;
	input.attackTarget = {7, 700};
	CHECK(!BuildFullEngineCoopClientPresentationControlFeedbackPlan(snapshot, input, plan),
		"a move preview belongs to the move cursor only");
	// 11.20: stock's turn-based confirm mode: the next click moves.
	input = BaseInput();
	input.movePreview.ready = true;
	input.movePreview.possible = true;
	input.movePreview.grid = 45;
	input.movePreview.actionPoints = 16;
	input.movePreview.availablePoints = 22;
	input.movePreview.armed = true;
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(snapshot, input, plan) &&
		plan.feedback.movePreview == input.movePreview && plan.feedback.movePreview.armed &&
		plan.feedback.movePreview.ready && plan.feedback.movePreview.grid == 45,
		"the armed move carries that the next click moves, with stock's price");
	input = BaseInput();
	input.movePreview.armed = true;
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(snapshot, input, plan) &&
		plan.feedback.movePreview.armed && !plan.feedback.movePreview.ready &&
		plan.feedback.movePreview.grid == -1, "armed with no priced tile under the mouse");
	input = BaseInput();
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(snapshot, input, plan) &&
		plan == IdlePlan({1, 101}), "until the answer arrives the move cursor carries no preview");
}

void TestThrowAndAidCursorsExplainTheirClick()
{
	const auto snapshot = Snapshot();
	Input input = BaseInput();
	input.mode = Mode::Throw;
	Plan plan;
	Plan expected;
	expected.feedback.mode = Mode::Throw;
	expected.feedback.selectedActor = input.selectedActor;
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(snapshot, input, plan) &&
		plan == expected,
		"a grenade's action cursor throws at the clicked tile");
	input.mode = Mode::Aid;
	expected.feedback.mode = Mode::Aid;
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(snapshot, input, plan) &&
		plan == expected,
		"a medical kit's action cursor treats the clicked merc");
	input.attackTarget = {7, 700};
	CHECK(!BuildFullEngineCoopClientPresentationControlFeedbackPlan(snapshot, input, plan),
		"the aid cursor carries no attack target");
}

void TestAttackWithoutAnActorAimsAtATileOrWaits()
{
	const auto snapshot = Snapshot();
	Input input = BaseInput();
	input.mode = Mode::Attack;
	input.attackAimTime = 1;
	Plan plan;
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(snapshot, input, plan) &&
		plan.feedback.mode == Mode::Attack &&
		!plan.feedback.attackTarget.valid() && plan.feedback.attackTargetGrid == -1 &&
		plan.feedback.attackAimTime == 1,
		"a gun aimed with nothing picked yet is a valid plan (it used to fail the whole view)");
	input.attackTileGrid = 44;
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(snapshot, input, plan) &&
		!plan.feedback.attackTarget.valid() && plan.feedback.attackTargetGrid == 44 &&
		plan.feedback.attackTargetLevel == 0 && plan.feedback.attackAimTime == 1,
		"a gun aimed at a tile names the tile");
	const Plan original = plan;
	input.attackTileGrid = 1 << 20;
	CHECK(!BuildFullEngineCoopClientPresentationControlFeedbackPlan(snapshot, input, plan) && plan == original,
		"a tile outside the map fails transactionally");
	input.attackTileGrid = 44;
	input.attackTarget = {7, 700};
	CHECK(!BuildFullEngineCoopClientPresentationControlFeedbackPlan(snapshot, input, plan) && plan == original,
		"an actor and a tile at once is malformed");
}

void TestAttackRejectsStaleOrIneligibleTargetsTransactionally()
{
	const auto snapshot = Snapshot();
	Input input = BaseInput();
	input.mode = Mode::Attack;
	input.attackTarget = {7, 700};
	input.attackAimTime = 2;
	Plan retained;
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(
		snapshot, input, retained), "retained attack plan builds");
	const Plan original = retained;

	const TacticalEntityId rejected[]{{7, 701}, {8, 800}, {9, 900},
		{1, 101}};
	for (const TacticalEntityId target : rejected)
	{
		input.attackTarget = target;
		CHECK(!BuildFullEngineCoopClientPresentationControlFeedbackPlan(
				snapshot, input, retained) && retained == original,
			"stale, friendly, dead and self targets preserve output");
	}
	input.attackTarget = {7, 700};
	input.attackAimTime =
		static_cast<std::uint8_t>(CoopSession::MaximumTacticalFirearmAimTime + 1);
	CHECK(!BuildFullEngineCoopClientPresentationControlFeedbackPlan(
			snapshot, input, retained) && retained == original,
		"out-of-range aim fails transactionally");
}

void TestDoorUsesExactCurrentTokenAndState()
{
	const auto snapshot = Snapshot();
	Input input = BaseInput();
	input.mode = Mode::Door;
	input.doorBaseGrid = 22;
	input.doorStructureId = 41;
	input.doorOpen = false;
	Plan plan;
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(
			snapshot, input, plan) && plan.feedback.mode == Mode::Door &&
		plan.feedback.doorBaseGrid == 22 &&
		plan.feedback.doorStructureId == 41 && !plan.feedback.doorOpen,
		"door feedback retains the exact adjacent authority token and state");

	const Plan original = plan;
	input.doorStructureId = 42;
	CHECK(!BuildFullEngineCoopClientPresentationControlFeedbackPlan(
			snapshot, input, plan) && plan == original,
		"a swapped door structure token preserves the prior plan");
	input.doorStructureId = 41;
	input.doorOpen = true;
	CHECK(!BuildFullEngineCoopClientPresentationControlFeedbackPlan(
			snapshot, input, plan) && plan == original,
		"a stale door open state preserves the prior plan");
	input.doorBaseGrid = 80;
	input.doorStructureId = 42;
	CHECK(!BuildFullEngineCoopClientPresentationControlFeedbackPlan(
			snapshot, input, plan) && plan == original,
		"a non-adjacent door cannot become local control feedback");
}

void TestMalformedInputsPreserveOutput()
{
	const auto snapshot = Snapshot();
	Input input = BaseInput();
	input.mode = Mode::Destination;
	SetDestination(input, "42");
	Plan retained;
	CHECK(BuildFullEngineCoopClientPresentationControlFeedbackPlan(
		snapshot, input, retained), "transaction fixture builds");
	const Plan original = retained;

	auto checkRejected = [&](const Input& malformed, const char* message) {
		CHECK(!BuildFullEngineCoopClientPresentationControlFeedbackPlan(
			snapshot, malformed, retained) && retained == original, message);
	};

	Input malformed = input;
	malformed.currentWorldGeneration = 0;
	checkRejected(malformed, "zero world generation fails transactionally");
	malformed = input;
	malformed.currentWorldGeneration = 18;
	checkRejected(malformed, "a mismatched world generation fails transactionally");
	malformed = input;
	malformed.assignedActorCount = malformed.assignedActors.size() + 1;
	checkRejected(malformed, "assignment count beyond fixed storage fails transactionally");
	malformed = input;
	std::swap(malformed.assignedActors[0], malformed.assignedActors[1]);
	checkRejected(malformed, "unordered assignments fail transactionally");
	malformed = input;
	malformed.assignedActors[0] = {1, 102};
	checkRejected(malformed, "a stale assigned incarnation fails transactionally");
	malformed = input;
	malformed.selectedActor = {2, 201};
	checkRejected(malformed, "selected actor must be an exact assignment");
	malformed = input;
	malformed.assignedActors[2] = {7, 700};
	checkRejected(malformed, "noncanonical assignment tail fails transactionally");
	malformed = input;
	malformed.mode = static_cast<Mode>(255);
	checkRejected(malformed, "unknown controller mode fails transactionally");
	malformed = input;
	malformed.destination[1] = 'x';
	checkRejected(malformed, "nondigit destination text fails transactionally");
	malformed = input;
	malformed.destination[2] = '9';
	checkRejected(malformed, "nonzero destination padding fails transactionally");
	malformed = input;
	malformed.attackTarget = {7, 700};
	checkRejected(malformed, "inactive attack fields cannot leak into destination mode");
	malformed = input;
	malformed.doorBaseGrid = 22;
	malformed.doorStructureId = 41;
	checkRejected(malformed, "inactive door fields cannot leak into destination mode");

	Input none = BaseInput();
	none.reverse = true;
	checkRejected(none, "None rejects stale destination state");

	Input noSelection;
	noSelection.currentWorldGeneration = 17;
	noSelection.assignedActors[0] = {1, 101};
	noSelection.assignedActorCount = 1;
	checkRejected(noSelection,
		"a nonempty assignment set requires one exact selected actor");
}
}

int main()
{
	TestNoneIsAnEmptyOwnedPlan();
	TestMedicalFeedbackUsesReplicatedState();
	TestActiveMedicalServicesAreCurrentAndBounded();
	TestMedicalPatientNamesPreserveAuthorityUtf16();
	TestMedicalPatientNamesClearAndStayBounded();
	TestDestinationDigitsAndReverse();
	TestAttackDerivesExactAuthorityTarget();
	TestAttackShowsTheAuthorityShotPreview();
	TestMoveCursorShowsTheAuthorityMovePreview();
	TestThrowAndAidCursorsExplainTheirClick();
	TestAttackWithoutAnActorAimsAtATileOrWaits();
	TestAttackRejectsStaleOrIneligibleTargetsTransactionally();
	TestDoorUsesExactCurrentTokenAndState();
	TestMalformedInputsPreserveOutput();
	if (failures == 0)
		std::printf("full-engine co-op control-feedback tests passed\n");
	return failures == 0 ? 0 : 1;
}
