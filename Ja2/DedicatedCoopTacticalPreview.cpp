#include "DedicatedCoopTacticalPreview.h"
#include "Simulation Commands.h"
#include "TacticalWorldAdapter.h"

CoopSession::CoopTacticalPreviewResult AnswerDedicatedCoopTacticalPreview(
	const CoopSession::CoopTacticalPreviewRequest& request, bool shooterOwned) noexcept
{
	using Outcome = CoopSession::CoopTacticalPreviewOutcome;
	CoopSession::CoopTacticalPreviewResult result;
	result.request = request;
	const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
	if (!identity) return result;
	result.turnSerial = identity.serial;
	if (identity.worldGeneration != request.worldGeneration)
	{
		result.outcome = Outcome::Stale;
		return result;
	}
	if (!shooterOwned)
	{
		result.outcome = Outcome::NotYours;
		return result;
	}
	if (request.kind == CoopSession::CoopTacticalPreviewKind::DoorMenu)
	{
		// Stock's door menu (11.22): which rows the merc can use now.
		TacticalDoorMenuPreview door;
		if (!PreviewTacticalDoorMenu(request.shooter, request.destination, door) || !door.computed)
			return result;
		result.outcome = Outcome::Ready;
		result.computed = true;
		result.chance = door.available;
		result.availablePoints = door.actionPointsAvailable;
		return result;
	}
	if (request.kind == CoopSession::CoopTacticalPreviewKind::Move)
	{
		TacticalMovePreview move;
		if (!PreviewTacticalMove(request.shooter, request.destination, request.aim, move) || !move.computed)
			return result;
		result.outcome = move.possible ? Outcome::Ready : Outcome::Refused;
		result.computed = true;
		result.actionPoints = move.actionPointCost;
		result.availablePoints = move.actionPointsAvailable;
		return result;
	}
	AimedFirearmAttackPreview preview;
	if (!PreviewAimedFirearmAttack(request.shooter, request.target, request.aim, preview) || !preview.computed)
		return result;
	result.outcome = preview.possible ? Outcome::Ready : Outcome::Refused;
	result.computed = true;
	result.chance = preview.chanceToHit;
	result.maximumAim = preview.maximumAim;
	result.actionPoints = preview.actionPointCost;
	result.availablePoints = preview.actionPointsAvailable;
	return result;
}
