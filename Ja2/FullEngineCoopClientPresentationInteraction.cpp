#include "FullEngineCoopClientPresentationInteraction.h"

#include "FullEngineCoopClientMovementMode.h"

#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>

namespace
{

FullEngineCoopClientPresentationInteractionResult Result(
	FullEngineCoopClientPresentationInteractionKind kind) noexcept
{
	FullEngineCoopClientPresentationInteractionResult result;
	result.kind = kind;
	return result;
}
}

FullEngineCoopClientPresentationInteractionResult
DispatchFullEngineCoopClientPresentationClick(
	FullEngineCoopClientController& controller,
	const FullEngineCoopClientControllerView& view,
	const FullEngineCoopClientPresentationClick& click) noexcept
{
	using ClickKind = FullEngineCoopClientPresentationClickKind;
	using ResultKind = FullEngineCoopClientPresentationInteractionKind;
	// Stock's merc panel and door menu own every click, also one that hits nothing of them.
	if (controller.inventoryOpen() || controller.targetingAttack() || controller.selectingDoor() ||
		click.kind != ClickKind::WorldGrid || view.snapshot == nullptr)
		return {};

	// First aid is stock's action cursor with a kit in hand (the Screen), not a
	// move click. Clicking the current patient must still not fall through to
	// movement and inadvertently end the service.
	const auto* const servicingActor = view.snapshot->find(controller.selectedActor());
	if (servicingActor != nullptr && servicingActor->medicalService.providing)
	{
		const auto* const patient = view.snapshot->find(servicingActor->medicalService.patient);
		if (patient != nullptr && patient->grid == click.grid) return {};
	}

	TacticalEntityId actor;
	if (ResolveFullEngineCoopClientAssignedActorAtGrid(
			*view.snapshot, view.assignedActors, view.assignedActorCount,
			controller.selectedActor(), click.grid, click.level, actor))
		return Result(controller.selectActor(view, actor)
			? ResultKind::ActorSelected : ResultKind::Ignored);

	const TacticalActorSnapshot* const selected =
		view.snapshot->find(controller.selectedActor());
	// Stock plots no path to a tile on another level than the merc's own
	// (UIPlotPath); the way up or down is to climb.
	if (selected != nullptr && selected->level != click.level) return Result(ResultKind::OtherLevel);
	std::uint16_t movementMode = 0;
	if (selected == nullptr ||
		!FullEngineCoopClientMovementModeFor(*selected, controller.running(), movementMode))
		return {};
	FullEngineCoopClientIntentRequest intent =
		controller.moveToGrid(view, click.grid, movementMode);
	if (!intent) return {};
	// Stock's turn-based move (Turn Based Input.cpp): the first click on a
	// destination enters the confirm mode (C_WAIT_FOR_CONFIRM); the next click
	// moves to the tile clicked then (C_MOVE_MERC). Real time moves at once.
	if (!controller.confirmMove(view)) return Result(ResultKind::MoveArmed);
	FullEngineCoopClientPresentationInteractionResult result;
	result.kind = ResultKind::IntentReady;
	result.intent = intent;
	return result;
}
