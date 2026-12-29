#include "DedicatedCoopTacticalPreview.h"
#include "DedicatedCoopBattleView.h"
#include "Handle UI.h"
#include "Simulation Commands.h"
#include "TacticalWorldAdapter.h"

// The wire's first-aid refusals are the native ones, number for number.
static_assert(static_cast<int>(CoopSession::CoopTacticalFirstAidRefusal::None) ==
		static_cast<int>(TacticalFirstAidRefusal::None) &&
	static_cast<int>(CoopSession::CoopTacticalFirstAidRefusal::CannotTreat) ==
		static_cast<int>(TacticalFirstAidRefusal::CannotTreat) &&
	static_cast<int>(CoopSession::CoopTacticalFirstAidRefusal::NoMedicalSkill) ==
		static_cast<int>(TacticalFirstAidRefusal::NoMedicalSkill) &&
	static_cast<int>(CoopSession::CoopTacticalFirstAidRefusal::NeedsRest) ==
		static_cast<int>(TacticalFirstAidRefusal::NeedsRest) &&
	static_cast<int>(CoopSession::CoopTacticalFirstAidRefusal::NoNeed) ==
		static_cast<int>(TacticalFirstAidRefusal::NoNeed) &&
	static_cast<int>(CoopSession::CoopTacticalFirstAidRefusal::NoWay) ==
		static_cast<int>(TacticalFirstAidRefusal::NoWay) &&
	static_cast<int>(CoopSession::CoopTacticalFirstAidRefusal::TooFewPoints) ==
		static_cast<int>(TacticalFirstAidRefusal::TooFewPoints) &&
	CoopSession::MaximumCoopTacticalFirstAidRefusal == static_cast<int>(TacticalFirstAidRefusal::TooFewPoints),
	"first-aid refusal numbers differ between the wire and the native preview");
static_assert(CoopSession::MaximumCoopTacticalPreviewChances == TacticalMaximumShotChances,
	"the wire carries every chance bar of the native preview");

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
		// Whoever drives moves the vehicle, on its points.
		TacticalEntityId body = request.shooter;
		std::uint16_t mode = CoopSession::CoopMoveGait(request.aim);
		const WalkBackwardsScope way((request.aim & CoopSession::CoopMoveBackwards) != 0);
		if (!TacticalMoverFor(request.shooter, body, mode) ||
			!PreviewTacticalMove(body, request.destination, mode, move) || !move.computed)
			return result;
		result.outcome = move.possible ? Outcome::Ready : Outcome::Refused;
		result.computed = true;
		result.actionPoints = move.actionPointCost;
		result.availablePoints = move.actionPointsAvailable;
		return result;
	}
	if (request.kind == CoopSession::CoopTacticalPreviewKind::FirstAid)
	{
		// Stock's first-aid cursor and click (slice 10): the number where
		// stock's action tile exists, and the refusal the click meets first.
		TacticalFirstAidPreview aid;
		if (!PreviewTacticalFirstAid(request.shooter, request.target, aid) || !aid.computed)
			return result;
		result.outcome = aid.priced ? Outcome::Ready : Outcome::Refused;
		result.computed = true;
		result.chance = static_cast<std::uint8_t>(aid.refusal);
		result.actionPoints = aid.priced ? aid.actionPointCost : 0;
		result.availablePoints = aid.actionPointsAvailable;
		return result;
	}
	if (request.kind == CoopSession::CoopTacticalPreviewKind::Pointer)
	{
		AnswerDedicatedCoopPointer(request, result);
		return result;
	}
	if (request.kind == CoopSession::CoopTacticalPreviewKind::HandItem)
	{
		// Stock's cursor for the item in hand: what the click would do there.
		TacticalHandItemPreview hand;
		if (!PreviewTacticalHandItem(request.shooter, request.destination, static_cast<std::int8_t>(request.aim), hand) ||
			!hand.computed)
			return result;
		result.outcome = hand.useful ? Outcome::Ready : Outcome::Refused;
		result.computed = true;
		result.actionPoints = hand.actionPointCost;
		result.availablePoints = hand.actionPointsAvailable;
		return result;
	}
	AimedFirearmAttackPreview preview;
	TacticalShotDetails details;
	details.rounds = request.rounds;
	details.bodyPart = request.bodyPart;
	details.tile = request.destination;
	details.level = static_cast<std::int8_t>(request.level);
	const std::uint8_t aim = request.aim == CoopSession::CoopTacticalPreviewHighestAim ? TacticalHighestPayableAim : request.aim;
	if (!PreviewAimedFirearmAttack(request.shooter, request.target, aim, preview, details)) return result;
	// No gun in the hand: the blow of a blade or a fist, where the merc has one.
	if (!preview.computed && request.target.valid() &&
		!PreviewMeleeAttack(request.shooter, request.target, request.aim != 0, request.bodyPart, preview))
		return result;
	if (!preview.computed) return result;
	result.outcome = preview.possible ? Outcome::Ready : Outcome::Refused;
	result.computed = true;
	result.chance = preview.chanceToHit;
	result.maximumAim = preview.maximumAim;
	result.aim = preview.aim;
	result.actionPoints = preview.actionPointCost;
	result.availablePoints = preview.actionPointsAvailable;
	result.rounds = preview.rounds;
	result.moreRounds = preview.moreRounds;
	result.moreIsLast = preview.moreIsLast;
	result.fewerRounds = preview.fewerRounds;
	result.loadedRounds = preview.loadedRounds;
	result.chanceCount = preview.chanceCount;
	result.chances = preview.chances;
	return result;
}
