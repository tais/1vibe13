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
	// An inventory/recipient modal owns every click, including missed slots.
	// It must never select another actor or accidentally dispatch movement.
	if (controller.inventoryOpen()) return {};
	if (click.kind == ClickKind::RosterActor)
		return Result(controller.selectActor(view, click.actor)
			? ResultKind::ActorSelected : ResultKind::Ignored);
	if (click.kind != ClickKind::WorldGrid || view.snapshot == nullptr)
		return {};

	if (controller.targetingAttack())
	{
		TacticalEntityId target;
		if (ResolveFullEngineCoopClientHostileActorAtGrid(
				*view.snapshot, controller.selectedActor(),
				controller.attackTarget(), click.grid, click.level, target))
			return Result(controller.selectAttackTarget(view, target)
				? ResultKind::TargetSelected : ResultKind::Ignored);
		// A tile someone else stands on is never a tile target (no aiming at a
		// teammate or a civilian); an empty tile is (fire targeting only).
		for (const TacticalActorSnapshot& actor : view.snapshot->actors())
			if (actor.active && actor.inSector && actor.grid == click.grid && actor.level == click.level)
				return Result(ResultKind::Ignored);
		return Result(controller.selectAttackTile(view, click.grid, click.level)
			? ResultKind::TargetSelected : ResultKind::Ignored);
	}
	if (controller.enteringDestination()) return {};
	if (controller.selectingDoor())
		return Result(controller.selectDoor(view, click.grid)
			? ResultKind::DoorSelected : ResultKind::Ignored);
	// A stale drawn hint is a consumed miss, not a different terrain move.
	if (click.hasLoot && !controller.nearbyLootHitCurrent(view, click.loot)) return {};
	const auto grid = click.hasLoot ? click.loot.grid : click.grid;

	// First aid is stock's action cursor with a kit in hand (the Screen), not a
	// move click. Clicking the current patient must still not fall through to
	// movement and inadvertently end the service.
	const auto* const servicingActor = view.snapshot->find(controller.selectedActor());
	if (servicingActor != nullptr && servicingActor->medicalService.providing)
	{
		const auto* const patient = view.snapshot->find(servicingActor->medicalService.patient);
		if (patient != nullptr && patient->grid == grid) return {};
	}

	TacticalEntityId actor;
	if (click.hasLoot)
	{
		// Other mercs (and aid above) still own an occupied tile. The selected
		// merc alone must not swallow its own exact-tile pickup affordance.
		for (std::size_t i = 0; i < view.assignedActorCount; ++i)
		{
			const auto id = view.assignedActors[i];
			const auto* other = view.snapshot->find(id);
			if (id != controller.selectedActor() && other && other->active && other->inSector &&
				other->grid == grid && other->level == click.loot.level)
				return Result(controller.selectActor(view, id) ? ResultKind::ActorSelected : ResultKind::Ignored);
		}
		// The marker in reach (at the merc's feet, or on a table or in an open
		// container beside it) is stock's hand there (11.16): the top item,
		// placed by the authority as stock's AutoPlaceObject does.
		if (grid == click.loot.context.originGrid || controller.itemsAtFeet(view, grid))
		{
			const FullEngineCoopClientIntentRequest pickup = controller.pickUpAtFeet(view, grid);
			if (!pickup) return Result(ResultKind::Ignored);
			FullEngineCoopClientPresentationInteractionResult picked;
			picked.kind = ResultKind::IntentReady;
			picked.intent = pickup;
			return picked;
		}
	}
	if (!click.hasLoot && ResolveFullEngineCoopClientAssignedActorAtGrid(
			*view.snapshot, view.assignedActors, view.assignedActorCount,
			controller.selectedActor(), grid, click.level, actor))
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
		controller.moveToGrid(view, grid, movementMode);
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
