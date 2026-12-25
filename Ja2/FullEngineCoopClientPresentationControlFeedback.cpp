#include "FullEngineCoopClientPresentationControlFeedback.h"

#include <algorithm>

namespace
{
using Mode = FullEngineCoopClientPresentationControlMode;
using Input = FullEngineCoopClientPresentationControlFeedbackInput;
using Feedback = FullEngineCoopClientPresentationControlFeedback;

bool KnownMode(Mode mode) noexcept
{
	switch (mode)
	{
		case Mode::None:
		case Mode::Destination:
		case Mode::Attack:
		case Mode::Door:
		case Mode::Throw:
		case Mode::Aid:
		case Mode::Use:
			return true;
	}
	return false;
}

bool EmptyDestination(const Input& input) noexcept
{
	if (input.destinationLength != 0 || input.reverse) return false;
	return std::all_of(input.destination.begin(), input.destination.end(),
		[](char value) { return value == '\0'; });
}

bool ValidDestination(const Input& input) noexcept
{
	if (input.destinationLength >= input.destination.size()) return false;
	for (std::size_t index = 0; index < input.destinationLength; ++index)
		if (input.destination[index] < '0' || input.destination[index] > '9')
			return false;
	for (std::size_t index = input.destinationLength;
		index < input.destination.size(); ++index)
		if (input.destination[index] != '\0') return false;
	return true;
}

bool EmptyAttack(const Input& input) noexcept
{
	return !input.attackTarget.valid() && input.attackTarget ==
		TacticalEntityId{} && input.attackAimTime == 0 &&
		input.attackTileGrid == -1;
}

bool EmptyDoor(const Input& input) noexcept
{
	return input.doorBaseGrid == -1 && input.doorStructureId == 0 &&
		!input.doorOpen;
}

bool AssignedActorsValid(const TacticalWorldSnapshot& snapshot,
	const Input& input, const TacticalActorSnapshot*& selected) noexcept
{
	selected = nullptr;
	if (input.assignedActorCount > input.assignedActors.size()) return false;
	for (std::size_t index = 0; index < input.assignedActorCount; ++index)
	{
		const TacticalEntityId actor = input.assignedActors[index];
		if (!actor.valid() || (index != 0 &&
			!(input.assignedActors[index - 1] < actor)) ||
			snapshot.find(actor) == nullptr)
			return false;
		if (actor == input.selectedActor) selected = snapshot.find(actor);
	}
	for (std::size_t index = input.assignedActorCount;
		index < input.assignedActors.size(); ++index)
		if (input.assignedActors[index] != TacticalEntityId{}) return false;

	if (input.assignedActorCount == 0)
		return input.selectedActor == TacticalEntityId{};
	return input.selectedActor.valid() && selected != nullptr;
}

bool SelectedCanControl(const TacticalWorldSnapshot& snapshot,
	const TacticalActorSnapshot* actor) noexcept
{
	return actor != nullptr && actor->active && actor->inSector &&
		actor->life > 0 && actor->level >= 0 && actor->level <= 1 &&
		snapshot.dimensions().contains(actor->grid);
}

bool DoorIsAdjacent(const TacticalWorldSnapshot& snapshot,
	const TacticalActorSnapshot& actor,
	const TacticalDoorSnapshot& door) noexcept
{
	if (actor.level != 0 || !snapshot.dimensions().contains(actor.grid) ||
		!snapshot.dimensions().contains(door.baseGrid))
		return false;
	const std::int32_t columns = snapshot.dimensions().columns;
	const std::int32_t actorRow = actor.grid / columns;
	const std::int32_t actorColumn = actor.grid % columns;
	const std::int32_t doorRow = door.baseGrid / columns;
	const std::int32_t doorColumn = door.baseGrid % columns;
	const std::int32_t rowDistance = actorRow > doorRow
		? actorRow - doorRow : doorRow - actorRow;
	const std::int32_t columnDistance = actorColumn > doorColumn
		? actorColumn - doorColumn : doorColumn - actorColumn;
	return rowDistance + columnDistance <= 1;
}

bool Classify(const TacticalWorldSnapshot& snapshot, const Input& input,
	Feedback& output) noexcept
{
	if (input.currentWorldGeneration == 0 ||
		input.currentWorldGeneration != snapshot.epoch() ||
		!snapshot.sector().loaded || !snapshot.dimensions().valid() ||
		!KnownMode(input.mode))
		return false;

	const TacticalActorSnapshot* selected = nullptr;
	if (!AssignedActorsValid(snapshot, input, selected)) return false;
	if (input.mode != Mode::None && !(input.movePreview == FullEngineCoopClientPresentationMovePreview{}))
		return false;

	Feedback candidate;
	candidate.mode = input.mode;
	candidate.selectedActor = input.selectedActor;
	switch (input.mode)
	{
		case Mode::None:
			if (!EmptyDestination(input) || !EmptyAttack(input) ||
				!EmptyDoor(input))
				return false;
			if (input.movePreview.ready && (!snapshot.dimensions().contains(input.movePreview.grid) ||
					input.movePreview.actionPoints < 0 || input.movePreview.availablePoints < 0))
				return false;
			candidate.movePreview = input.movePreview;
			if (selected != nullptr)
			{
				if (!selected->medicalStateValid()) return false;
				candidate.bleeding = selected->bleeding;
				candidate.handMedicalKitPoints = selected->handMedicalKitPoints;
				candidate.medicalService = selected->medicalService;
				candidate.medicalActorConscious = selected->life >= 15;
				const TacticalActorSnapshot* const patient =
					snapshot.find(selected->medicalService.patient);
				if (selected->medicalService.providing && patient != nullptr &&
					patient->active && patient->inSector && patient->medicalStateValid())
				{
					candidate.medicalPatientPresent = true;
					candidate.medicalPatientBleeding = patient->bleeding;
					if (!IsCanonicalTacticalDisplayName(patient->presentation.displayNameUtf16))
						return false;
					candidate.medicalPatientNameUtf16 = patient->presentation.displayNameUtf16;
				}
				candidate.turnBasedFirstAid = (selected->handMedicalKitPoints != 0 ||
					selected->medicalService.providing || selected->medicalService.receivingCount != 0) &&
					snapshot.turn().turnBased && snapshot.turn().inCombat;
			}
			break;

		case Mode::Destination:
			if (!SelectedCanControl(snapshot, selected) ||
				!ValidDestination(input) || !EmptyAttack(input) ||
				!EmptyDoor(input))
				return false;
			candidate.destination = input.destination;
			candidate.destinationLength = input.destinationLength;
			candidate.reverse = input.reverse;
			break;

		case Mode::Attack:
		{
			if (!SelectedCanControl(snapshot, selected) ||
				!EmptyDestination(input) || !EmptyDoor(input) ||
				input.attackAimTime >
					CoopSession::MaximumTacticalFirearmAimTime)
				return false;
			if (!input.attackTarget.valid())
			{
				// A gun aimed at a tile (fire at a tile), or nothing picked
				// yet: stock lets a gun aim at the ground as well.
				if (input.attackTarget != TacticalEntityId{} ||
					(input.attackTileGrid != -1 &&
					 !snapshot.dimensions().contains(input.attackTileGrid)))
					return false;
				candidate.attackTargetGrid = input.attackTileGrid;
				candidate.attackAimTime = input.attackAimTime;
				break;
			}
			if (input.attackTarget == input.selectedActor ||
				input.attackTileGrid != -1)
				return false;
			const TacticalActorSnapshot* const target =
				snapshot.find(input.attackTarget);
			if (target == nullptr || !target->active || !target->inSector ||
				target->life <= 0 || !target->hostileToPlayerTeam ||
				target->level < 0 || target->level > 1 ||
				!snapshot.dimensions().contains(target->grid))
				return false;
			candidate.attackTarget = target->id;
			candidate.attackTargetGrid = target->grid;
			candidate.attackTargetLevel = target->level;
			candidate.attackAimTime = input.attackAimTime;
			if (input.shotPreview.ready &&
				(input.shotPreview.chance > 100 || input.shotPreview.actionPoints < 0 ||
				 input.shotPreview.availablePoints < 0))
				return false;
			candidate.shotPreview = input.shotPreview;
			break;
		}

		case Mode::Door:
		{
			if (!SelectedCanControl(snapshot, selected) ||
				!EmptyDestination(input) || !EmptyAttack(input) ||
				!snapshot.dimensions().contains(input.doorBaseGrid) ||
				input.doorStructureId == 0)
				return false;
			const TacticalDoorSnapshot* const door =
				snapshot.findDoor(input.doorBaseGrid);
			if (door == nullptr ||
				door->structureId != input.doorStructureId ||
				door->open != input.doorOpen ||
				!DoorIsAdjacent(snapshot, *selected, *door))
				return false;
			candidate.doorBaseGrid = door->baseGrid;
			candidate.doorStructureId = door->structureId;
			candidate.doorOpen = door->open;
			break;
		}

		case Mode::Throw:
		case Mode::Aid:
		case Mode::Use:
			if (!SelectedCanControl(snapshot, selected) ||
				!EmptyDestination(input) || !EmptyAttack(input) || input.doorBaseGrid != -1)
				return false;
			break;
	}
	candidate.turnBased = snapshot.turn().turnBased && snapshot.turn().inCombat;
	output = candidate;
	return true;
}

}

bool BuildFullEngineCoopClientPresentationControlFeedbackPlan(
	const TacticalWorldSnapshot& snapshot,
	const FullEngineCoopClientPresentationControlFeedbackInput& input,
	FullEngineCoopClientPresentationControlFeedbackPlan& output) noexcept
{
	FullEngineCoopClientPresentationControlFeedbackPlan candidate;
	if (!Classify(snapshot, input, candidate.feedback))
		return false;
	output = candidate;
	return true;
}
