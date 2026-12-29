#include "DedicatedCoopMoveDiagnostic.h"
#include "DedicatedCoopTacticalHost.h"

#include <Engine/Adapters/JA2/TacticalCommandResultCodec.h>
#include <Engine/Adapters/JA2/TacticalCommandResultPublisher.h>
#include <Engine/Core/Identifier.h>

#include <limits>
#include <type_traits>
#include <utility>
#include <variant>

namespace
{
using CoopSession::AuthorizedTacticalIntent;
using CoopSession::CoopTacticalIntentReceipt;
using CoopSession::CoopTacticalIntentReceiptReason;
using CoopSession::CoopTacticalIntentReceiptStatus;
using CoopSession::TacticalIntentExecutionDisposition;

constexpr std::uint8_t InvalidTacticalTeam =
	std::numeric_limits<std::uint8_t>::max();
// ChangeStanceCommand deliberately retains the established JA2 animation
// height vocabulary. The production adapter TU statically ratchets these
// values against the legacy definitions without importing those headers here.
constexpr std::uint8_t Ja2StandingStance = 6;
constexpr std::uint8_t Ja2CrouchedStance = 3;
constexpr std::uint8_t Ja2ProneStance = 1;
constexpr std::uint8_t Ja2TacticalTeamCount = 11;

// True when one of stock's locked-door menu actions (the HANDLE_DOOR_* codes
// the co-op door action carries) can be prepared for this merc and door.
bool DoorMenuOffered(const DedicatedCoopTacticalLiveState& liveState, TacticalEntityId actor,
	TacticalWorldObjectId door) noexcept
{
	for (const std::uint8_t action : {std::uint8_t{6}, std::uint8_t{9}, std::uint8_t{3}, std::uint8_t{7},
			std::uint8_t{1}, std::uint8_t{2}, std::uint8_t{4}, std::uint8_t{8}})
	{
		AuthoritativeDoorActionCommand command{};
		if (CoopSession::IsSupportedTacticalDoorAction(action) &&
			liveState.prepareDoorAction(actor, door, action, command))
			return true;
	}
	return false;
}

// Why the item in hand is not used, or what the player is asked first.
CoopTacticalIntentReceiptReason HandItemReason(DedicatedCoopHandItemAnswer answer, HandItemQuestion asked) noexcept
{
	switch (answer)
	{
		case DedicatedCoopHandItemAnswer::Asks:
			return asked == HandItemQuestion::None ? CoopTacticalIntentReceiptReason::GameplayRejected
				: CoopSession::HandItemQuestionReason(asked);
		case DedicatedCoopHandItemAnswer::NothingThere: return CoopTacticalIntentReceiptReason::HandItemNothingThere;
		case DedicatedCoopHandItemAnswer::Refused: return CoopTacticalIntentReceiptReason::HandItemRefused;
		case DedicatedCoopHandItemAnswer::Broken: return CoopTacticalIntentReceiptReason::HandItemBroken;
		case DedicatedCoopHandItemAnswer::NoDetonator: return CoopTacticalIntentReceiptReason::HandItemNoDetonator;
		case DedicatedCoopHandItemAnswer::AlreadyArmed: return CoopTacticalIntentReceiptReason::HandItemAlreadyArmed;
		case DedicatedCoopHandItemAnswer::NoBuilding: return CoopTacticalIntentReceiptReason::HandItemNoBuilding;
		case DedicatedCoopHandItemAnswer::TooFewPoints: return CoopTacticalIntentReceiptReason::NotEnoughPoints;
		case DedicatedCoopHandItemAnswer::NoPath: return CoopTacticalIntentReceiptReason::NoPath;
		case DedicatedCoopHandItemAnswer::Use:
		case DedicatedCoopHandItemAnswer::Walk:
		case DedicatedCoopHandItemAnswer::NotNow: break;
	}
	return CoopTacticalIntentReceiptReason::GameplayRejected;
}

// Why an item order cannot be done, for the player's receipt.
CoopTacticalIntentReceiptReason ItemRefusal(DedicatedCoopItemAnswer answer) noexcept
{
	switch (answer)
	{
		case DedicatedCoopItemAnswer::TooFewPoints: return CoopTacticalIntentReceiptReason::NotEnoughPoints;
		case DedicatedCoopItemAnswer::NoRoom: return CoopTacticalIntentReceiptReason::NoRoom;
		case DedicatedCoopItemAnswer::WrongAmmunition: return CoopTacticalIntentReceiptReason::WrongAmmunition;
		case DedicatedCoopItemAnswer::NoPath: return CoopTacticalIntentReceiptReason::NoPath;
		case DedicatedCoopItemAnswer::DoesNotFit: return CoopTacticalIntentReceiptReason::ItemDoesNotFit;
		case DedicatedCoopItemAnswer::NotInBattle: return CoopTacticalIntentReceiptReason::ItemNotInBattle;
		default: return CoopTacticalIntentReceiptReason::GameplayRejected;
	}
}

static_assert(CoopSession::AnyObjectOfStack == AnyStackObject &&
	CoopSession::TransferInventoryItemAutoPlaceSlot == AuthoritativeStackFreePlace,
	"the wire's stack vocabulary is the native command's");

static_assert(CoopSession::MaximumTacticalFirearmAimTime ==
	TacticalMaximumAimedFirearmAimTime,
	"co-op firearm aim vocabulary must match the command boundary");

bool ValidAuthorizedIntentMetadata(
	const AuthorizedTacticalIntent& intent) noexcept
{
	CoopSession::CoopTacticalStateIdentity state;
	state.sessionEpoch = intent.context.sessionEpoch;
	state.worldGeneration = intent.context.worldGeneration;
	state.revision = intent.context.revision;
	state.turnSerial = intent.context.turnSerial;
	return CoopSession::IsValidCoopTacticalStateIdentity(state) &&
		!CoopSession::IsZero(intent.peerIdentity) &&
		intent.commandId != 0 && intent.actor.valid() &&
		!intent.payload.valueless_by_exception();
}

bool IsPassInterruptIntent(
	const CoopSession::TacticalIntentPayload& payload) noexcept
{
	return std::holds_alternative<
		CoopSession::PassInterruptTacticalIntent>(payload);
}

// Done or Give on the talk panel: both close it. That is no action of a merc, and an
// open panel holds the game: stock takes it in the enemies' turn and in an interrupt too.
bool IsLeaveConversationIntent(
	const CoopSession::TacticalIntentPayload& payload) noexcept
{
	const auto* converse =
		std::get_if<CoopSession::ConverseTacticalIntent>(&payload);
	return converse != nullptr &&
		(converse->approach == CoopSession::TacticalConverseLeave ||
		 converse->approach == CoopSession::TacticalConverseGive);
}

CoopTacticalIntentReceiptReason SubmissionReason(
	TacticalCommandSubmissionError error) noexcept
{
	switch (error)
	{
		case TacticalCommandSubmissionError::CapacityReached:
			return CoopTacticalIntentReceiptReason::InboxCapacityReached;
		case TacticalCommandSubmissionError::SequenceExhausted:
			return CoopTacticalIntentReceiptReason::AuthoritySequenceExhausted;
		case TacticalCommandSubmissionError::AllocationFailure:
			return CoopTacticalIntentReceiptReason::AllocationFailure;
		case TacticalCommandSubmissionError::InvalidCommand:
			return CoopTacticalIntentReceiptReason::GameplayRejected;
		case TacticalCommandSubmissionError::InvalidOwner:
		case TacticalCommandSubmissionError::None:
			return CoopTacticalIntentReceiptReason::QueueUnavailable;
	}
	return CoopTacticalIntentReceiptReason::QueueUnavailable;
}
}

DedicatedCoopTacticalHost::DedicatedCoopTacticalHost(
	DedicatedCoopTacticalLiveState& liveState,
	TacticalCommandService& commands,
	DedicatedCoopTacticalReceiptSink& receipts,
	std::string campaignPackageId,
	std::size_t maximumCorrelations) noexcept
	: liveState_(&liveState), commands_(&commands), receipts_(&receipts),
	  campaignPackageId_(std::move(campaignPackageId)),
	  maximumCorrelations_(
		maximumCorrelations <= MaximumDedicatedCoopTacticalCorrelations
			? maximumCorrelations : 0)
{
	if (!IsValidEngineIdentifier(campaignPackageId_))
		campaignPackageId_.clear();
}

CoopSession::CoopTacticalStateIdentity
DedicatedCoopTacticalHost::stateFor(
	const AuthorizedTacticalIntent& intent) const noexcept
{
	CoopSession::CoopTacticalStateIdentity state;
	state.sessionEpoch = intent.context.sessionEpoch;
	state.worldGeneration = intent.context.worldGeneration;
	state.revision = intent.context.revision;
	state.turnSerial = intent.context.turnSerial;
	return state;
}

CoopTacticalIntentReceipt DedicatedCoopTacticalHost::receiptFor(
	const AuthorizedTacticalIntent& intent,
	CoopTacticalIntentReceiptStatus status,
	CoopTacticalIntentReceiptReason reason) const noexcept
{
	CoopTacticalIntentReceipt receipt;
	receipt.state = stateFor(intent);
	receipt.peerIdentity = intent.peerIdentity;
	receipt.commandId = intent.commandId;
	receipt.nextExpectedCommandId =
		intent.commandId == std::numeric_limits<std::uint64_t>::max()
			? 0 : intent.commandId + 1;
	receipt.status = status;
	receipt.reason = reason;
	return receipt;
}

bool DedicatedCoopTacticalHost::tryPublish(
	const CoopTacticalIntentReceipt& receipt) noexcept
{
	return receipts_ != nullptr && receipts_->publish(receipt);
}

bool DedicatedCoopTacticalHost::hasPendingOutboundReceipt() const noexcept
{
	for (const Correlation& correlation : correlations_)
		if (correlation.occupied &&
			(correlation.immediateReceiptPending ||
			 correlation.queuedReceiptPending ||
			 correlation.terminalReceiptPending))
			return true;
	return false;
}

TacticalIntentExecutionDisposition DedicatedCoopTacticalHost::reject(
	const AuthorizedTacticalIntent& intent,
	CoopTacticalIntentReceiptReason reason,
	Correlation& obligation) noexcept
{
	obligation.terminalReceipt = receiptFor(intent,
		CoopTacticalIntentReceiptStatus::Rejected, reason);
	obligation.immediateReceiptPending = true;
	++immediateReceiptCount_;
	(void)flushPendingReceiptsInternal();
	return TacticalIntentExecutionDisposition::Rejected;
}

DedicatedCoopTacticalHost::Correlation*
DedicatedCoopTacticalHost::emptyCorrelation() noexcept
{
	if (obligationCount_ >= maximumCorrelations_) return nullptr;
	for (Correlation& correlation : correlations_)
		if (!correlation.occupied) return &correlation;
	return nullptr;
}

DedicatedCoopTacticalHost::Correlation*
DedicatedCoopTacticalHost::findCorrelation(std::uint64_t requestId) noexcept
{
	if (requestId == 0) return nullptr;
	for (Correlation& correlation : correlations_)
		if (correlation.occupied && correlation.requestId == requestId)
			return &correlation;
	return nullptr;
}

void DedicatedCoopTacticalHost::releaseCorrelation(
	Correlation& correlation) noexcept
{
	if (!correlation.occupied) return;
	if (correlation.requestId != 0 && correlationCount_ != 0)
		--correlationCount_;
	if (correlation.immediateReceiptPending && immediateReceiptCount_ != 0)
		--immediateReceiptCount_;
	correlation = Correlation{};
	if (obligationCount_ != 0) --obligationCount_;
}

bool DedicatedCoopTacticalHost::validateContextAndActor(
	const AuthorizedTacticalIntent& intent,
	DedicatedCoopTacticalTurnState& turn,
	CoopTacticalIntentReceiptReason& reason) const noexcept
{
	const auto rejectContext = [&](TacticalMoveFailure failure, const char* stage = "admission-context") noexcept {
		if (const auto* move = std::get_if<CoopSession::MoveTacticalIntent>(&intent.payload))
		{
			TacticalMoveDiagnostic diagnostic;
			diagnostic.reason = failure; diagnostic.actorSlot = intent.actor.slot;
			diagnostic.incarnation = intent.actor.incarnation; diagnostic.commandId = intent.commandId;
			diagnostic.destination = move->destinationGrid; diagnostic.movementMode = move->movementMode;
			diagnostic.reverse = move->reverse; diagnostic.pendingCombatActions = turn.pendingCombatActions;
			diagnostic.interruptPhase = static_cast<std::uint8_t>(turn.interruptPhase);
			TraceDedicatedCoopMoveRejection(stage, diagnostic);
		}
		return false;
	};
	if (liveState_ == nullptr || !liveState_->captureTurn(turn) ||
		!turn.worldLoaded || turn.worldGeneration == 0 || turn.turnSerial == 0 ||
		turn.worldGeneration != intent.context.worldGeneration ||
		turn.turnSerial != intent.context.turnSerial ||
		turn.playerTeam >= Ja2TacticalTeamCount ||
		(turn.inCombat &&
			(!turn.turnBased ||
			 turn.currentTeam >= Ja2TacticalTeamCount)))
	{
		reason = CoopTacticalIntentReceiptReason::UnavailableContext;
		return rejectContext(TacticalMoveFailure::ContextUnavailable);
	}

	DedicatedCoopTacticalActorState actor;
	if (!liveState_->captureActor(intent.actor, actor))
	{
		reason = CoopTacticalIntentReceiptReason::UnavailableContext;
		return rejectContext(TacticalMoveFailure::ActorCapture);
	}
	if (!actor.exactIdentity || !actor.active || !actor.inSector)
	{
		reason = CoopTacticalIntentReceiptReason::ActorUnavailable;
		return rejectContext(TacticalMoveFailure::ActorIdentity);
	}
	if (!actor.playerTeam)
	{
		reason = CoopTacticalIntentReceiptReason::WrongTeam;
		return rejectContext(TacticalMoveFailure::WrongTeam);
	}
	// Somebody whose mercs are all down can still end the turn.
	if (!actor.controllable && !std::holds_alternative<CoopSession::EndTurnTacticalIntent>(intent.payload))
	{
		reason = CoopTacticalIntentReceiptReason::GameplayRejected;
		return rejectContext(TacticalMoveFailure::NotControllable);
	}

	// Leaving waits for no turn, interrupt or attack; prepareConverse still binds
	// it to the exact published conversation.
	if (!turn.sharedBoxPending && IsLeaveConversationIntent(intent.payload)) return true;

	if (turn.sharedDecisionPending || turn.pendingCombatActions != 0 || turn.interruptPending ||
		turn.interruptPhase == TacticalInterruptPhase::Resolving)
	{
		reason = CoopTacticalIntentReceiptReason::GameplayRejected;
		return turn.sharedDecisionPending
			? rejectContext(TacticalMoveFailure::ContextUnavailable, "admission-shared-decision")
			: rejectContext(TacticalMoveFailure::CombatOrInterruptPending);
	}

	switch (turn.interruptPhase)
	{
		case TacticalInterruptPhase::None:
			if (IsPassInterruptIntent(intent.payload) ||
				(turn.turnBased && turn.inCombat &&
				 turn.currentTeam != turn.playerTeam))
			{
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				return rejectContext(TacticalMoveFailure::WrongTurn);
			}
			break;
		case TacticalInterruptPhase::Resolving:
			// Rejected above together with the live pending-interrupt gate.
			reason = CoopTacticalIntentReceiptReason::GameplayRejected;
			return rejectContext(TacticalMoveFailure::InterruptResolving);
		case TacticalInterruptPhase::Active:
			if (!turn.turnBased || !turn.inCombat ||
				turn.interruptSerial == 0 ||
				turn.currentTeam != turn.playerTeam ||
				!actor.interruptActionEligible ||
				std::holds_alternative<
					CoopSession::EndTurnTacticalIntent>(intent.payload))
			{
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				return rejectContext(TacticalMoveFailure::InterruptEligibility);
			}
			break;
		default:
			reason = CoopTacticalIntentReceiptReason::UnavailableContext;
			return rejectContext(TacticalMoveFailure::InterruptPhase);
	}
	return true;
}

bool DedicatedCoopTacticalHost::translate(
	const AuthorizedTacticalIntent& intent,
	const DedicatedCoopTacticalTurnState& turn,
	SimulationCommand& command,
	CoopTacticalIntentReceiptReason& reason) const noexcept
{
	if (intent.payload.valueless_by_exception())
	{
		reason = CoopTacticalIntentReceiptReason::GameplayRejected;
		return false;
	}

	bool translated = true;
	const auto answerItemOrder = [&](DedicatedCoopItemAnswer answer, const auto& prepared) noexcept {
		if (answer == DedicatedCoopItemAnswer::Ready)
		{
			command = prepared;
			return;
		}
		reason = ItemRefusal(answer);
		translated = false;
	};
	std::visit([&](const auto& payload) noexcept {
		using Payload = typename std::decay<decltype(payload)>::type;
		if constexpr (std::is_same<Payload,
			CoopSession::MoveTacticalIntent>::value)
		{
			// MoveToGridCommand predates TacticalEventPolicy and its executor's
			// route call defaults to replication. Keeping every legacy role off is
			// therefore part of the production non-replication precondition.
			if (liveState_->legacyNetworkingActive())
			{
				reason = CoopTacticalIntentReceiptReason::UnavailableContext;
				translated = false;
				return;
			}
			// Whoever drives moves the vehicle; a passenger goes nowhere. An open pack keeps
			// a merc on foot where they are; the client says so before it asks
			// (CoopClientPackHoldsTheMerc).
			const DedicatedCoopMover mover = liveState_->moverFor(intent.actor, payload.movementMode);
			if (!mover.body.valid() || (mover.body == intent.actor && !liveState_->packLetsWalk(intent.actor)))
			{
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			if (mover.body != intent.actor)
			{
				TacticalMoveFailure blocked = TacticalMoveFailure::None;
				if (payload.reverse || payload.exitGrid || !liveState_->canBeginMoveToGrid(
						mover.body, payload.destinationGrid, mover.movementMode, false, false, &blocked))
				{
					reason = blocked == TacticalMoveFailure::InsufficientPoints ? CoopTacticalIntentReceiptReason::NotEnoughPoints :
						blocked == TacticalMoveFailure::NoPath ? CoopTacticalIntentReceiptReason::NoPath :
						CoopTacticalIntentReceiptReason::GameplayRejected;
					translated = false;
					return;
				}
				command = MoveToGridCommand{
					mover.body, payload.destinationGrid, mover.movementMode,
					false, false, SimulationCommandSource::NetworkPeer,
					TacticalMoveOrigin::TeamAwareUi,
					TacticalPendingActionPolicy::Clear,
					TacticalCommandAuthorityPolicy::DedicatedCoop, false};
				return;
			}
			TacticalMoveFailure refusal = TacticalMoveFailure::None;
			if (!liveState_->canBeginMoveToGrid(
					intent.actor, payload.destinationGrid, payload.movementMode,
					payload.reverse, payload.exitGrid, &refusal))
			{
				// Stock walks a merc beside loot it cannot stand on (a table, an
				// open crate) and takes it from there; the client asks for the
				// item once the merc is beside it.
				MoveToGridCommand approach{};
				const DedicatedCoopApproach answer = payload.reverse || payload.exitGrid ?
					DedicatedCoopApproach::Refused :
					liveState_->prepareLootApproach(intent.actor, payload.destinationGrid, payload.movementMode, approach);
				if (answer == DedicatedCoopApproach::Ready && approach.soldier == intent.actor &&
					liveState_->canBeginMoveToGrid(intent.actor, approach.destinationGrid,
						approach.movementMode, false, false))
				{
					command = approach;
					return;
				}
				// Stock says so when no path leads there, or the points do not
				// reach for the first step (Handle UI.cpp).
				reason = answer == DedicatedCoopApproach::TooFewPoints || refusal == TacticalMoveFailure::InsufficientPoints ?
					CoopTacticalIntentReceiptReason::NotEnoughPoints :
					refusal == TacticalMoveFailure::NoPath ? CoopTacticalIntentReceiptReason::NoPath :
					CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			// An exit walk plans its route as stock's does (11.26b).
			command = MoveToGridCommand{
				intent.actor, payload.destinationGrid, payload.movementMode,
				payload.reverse, false, SimulationCommandSource::NetworkPeer,
				TacticalMoveOrigin::TeamAwareUi,
				TacticalPendingActionPolicy::Clear,
				TacticalCommandAuthorityPolicy::DedicatedCoop, payload.exitGrid};
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::FaceTacticalIntent>::value)
		{
			command = SetFacingCommand{
				intent.actor, payload.direction,
				SimulationCommandSource::NetworkPeer,
				TacticalEventPolicy::LocalOnly,
				TacticalCommandAuthorityPolicy::DedicatedCoop};
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::StanceTacticalIntent>::value)
		{
			std::uint8_t stance = 0;
			switch (payload.stance)
			{
				case CoopSession::TacticalIntentStance::Standing:
					stance = Ja2StandingStance;
					break;
				case CoopSession::TacticalIntentStance::Crouched:
					stance = Ja2CrouchedStance;
					break;
				case CoopSession::TacticalIntentStance::Prone:
					stance = Ja2ProneStance;
					break;
				default:
					reason = CoopTacticalIntentReceiptReason::GameplayRejected;
					translated = false;
					return;
			}
			// Stock says why a merc does not change stance (Handle UI.cpp).
			const DedicatedCoopStanceAnswer answer = liveState_->answerStance(intent.actor, stance);
			if (answer != DedicatedCoopStanceAnswer::Allowed)
			{
				reason = answer == DedicatedCoopStanceAnswer::TooFewPoints ? CoopTacticalIntentReceiptReason::NotEnoughPoints :
					answer == DedicatedCoopStanceAnswer::NotHere ? CoopTacticalIntentReceiptReason::NoStanceChange :
					CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			command = ChangeStanceCommand{
				intent.actor, stance, SimulationCommandSource::NetworkPeer,
				TacticalEventPolicy::LocalOnly,
				TacticalCommandAuthorityPolicy::DedicatedCoop};
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::StopTacticalIntent>::value)
		{
			const DedicatedCoopMover mover = liveState_->moverFor(intent.actor, 0);
			command = StopMovementCommand{
				mover.body.valid() ? mover.body : intent.actor, SimulationCommandSource::NetworkPeer,
				TacticalCommandAuthorityPolicy::DedicatedCoop};
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::AimedFirearmAttackTacticalIntent>::value)
		{
			if (liveState_->legacyNetworkingActive())
			{
				reason = CoopTacticalIntentReceiptReason::UnavailableContext;
				translated = false;
				return;
			}
			AimedFirearmAttackCommand prepared{};
			if (!liveState_->prepareAimedFirearmAttack(
					intent.actor, payload.target, payload.aimTime, payload.rounds, payload.bodyPart, prepared))
			{
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			command = prepared;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::BeginFirstAidTacticalIntent>::value)
		{
			if (liveState_->legacyNetworkingActive())
			{
				reason = CoopTacticalIntentReceiptReason::UnavailableContext;
				translated = false;
				return;
			}
			// A sleeping patient is woken like any merc who gets an order: nobody can
			// bandage them lying asleep.
			liveState_->wakeForOrder(payload.target);
			BeginFirstAidCommand prepared{};
			if (!liveState_->prepareBeginFirstAid(intent.actor, payload.target, prepared))
			{
				// Stock's first-aid click from afar (HandleItem's medkit
				// branch): the medic walks to its action tile beside the
				// patient first, as an ordinary move; the client asks for the
				// aid again once it stands there (slice 10, as doors in 11.9).
				MoveToGridCommand approach{};
				if (liveState_->prepareFirstAidApproach(intent.actor, payload.target, approach) &&
					approach.soldier == intent.actor &&
					liveState_->canBeginMoveToGrid(intent.actor, approach.destinationGrid,
						approach.movementMode, false, false))
				{
					command = approach;
					return;
				}
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			command = prepared;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::TalkTacticalIntent>::value)
		{
			if (liveState_->legacyNetworkingActive())
			{
				reason = CoopTacticalIntentReceiptReason::UnavailableContext;
				translated = false;
				return;
			}
			// A talk now, or stock's walk-up with the talk pending; nothing else.
			SimulationCommand prepared = StopMovementCommand{intent.actor, SimulationCommandSource::NetworkPeer};
			if (!liveState_->prepareTalk(intent.peerIdentity, intent.actor, payload.target, prepared) ||
				(!std::holds_alternative<StartConversationCommand>(prepared) &&
					!std::holds_alternative<ApproachConversationCommand>(prepared)))
			{
				reason = liveState_->refusedTalkReason(intent.actor, payload.target);
				translated = false;
				return;
			}
			command = prepared;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::ConverseTacticalIntent>::value)
		{
			if (liveState_->legacyNetworkingActive())
			{
				reason = CoopTacticalIntentReceiptReason::UnavailableContext;
				translated = false;
				return;
			}
			AuthoritativeConverseCommand prepared{};
			if (!liveState_->prepareConverse(intent.peerIdentity, intent.actor, payload.conversation,
					payload.approach, turn.worldGeneration, prepared))
			{
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			command = prepared;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::ReloadTacticalIntent>::value)
		{
			ReloadWeaponCommand prepared{};
			if (!liveState_->prepareReloadWeapon(intent.actor, prepared))
			{
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			command = prepared;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::SwapInventorySlotsTacticalIntent>::value)
		{
			if (liveState_->legacyNetworkingActive())
			{
				reason = CoopTacticalIntentReceiptReason::UnavailableContext;
				translated = false;
				return;
			}
			if (payload.part.count != 0)
			{
				AuthoritativeMoveStackCommand moved{};
				const DedicatedCoopItemAnswer answer = liveState_->prepareMoveStack(intent.actor, intent.actor,
					payload.sourceSlot, payload.destinationSlot, payload.part, payload.expectedInventoryRevision,
					payload.expectedInventoryRevision, moved);
				if (answer != DedicatedCoopItemAnswer::Exchange)
				{
					answerItemOrder(answer, moved);
					return;
				}
			}
			SwapInventorySlotsCommand prepared{};
			if (!liveState_->prepareSwapInventorySlots(intent.actor, payload.sourceSlot,
					payload.destinationSlot, payload.expectedInventoryRevision, prepared))
			{
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			command = prepared;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::TransferInventoryItemTacticalIntent>::value)
		{
			if (liveState_->legacyNetworkingActive())
			{
				reason = CoopTacticalIntentReceiptReason::UnavailableContext;
				translated = false;
				return;
			}
			if (payload.part.count != 0)
			{
				AuthoritativeMoveStackCommand moved{};
				answerItemOrder(liveState_->prepareMoveStack(intent.actor, payload.target,
					payload.sourceSlot, payload.destinationSlot, payload.part, payload.expectedInventoryRevision,
					payload.expectedTargetInventoryRevision, moved), moved);
				return;
			}
			TransferInventoryItemCommand prepared{};
			if (!liveState_->prepareTransferInventoryItem(intent.actor, payload.target,
					payload.sourceSlot, payload.destinationSlot, payload.expectedInventoryRevision,
					payload.expectedTargetInventoryRevision, prepared))
			{
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			if (payload.destinationSlot == CoopSession::TransferInventoryItemAutoPlaceSlot &&
				!liveState_->hasRoomFor(payload.target, intent.actor, payload.sourceSlot))
			{
				reason = CoopTacticalIntentReceiptReason::NoRoom;
				translated = false;
				return;
			}
			command = prepared;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::ThrowItemTacticalIntent>::value)
		{
			if (liveState_->legacyNetworkingActive())
			{
				reason = CoopTacticalIntentReceiptReason::UnavailableContext;
				translated = false;
				return;
			}
			AuthoritativeThrowCommand prepared{};
			DedicatedCoopThrowRefusal refusal = DedicatedCoopThrowRefusal::NotNow;
			if (!liveState_->prepareThrow(intent.actor, payload.targetGrid, payload.targetLevel, prepared, refusal))
			{
				// Stock says so when the points do not reach, or a mortar has no room.
				reason = refusal == DedicatedCoopThrowRefusal::TooFewPoints ? CoopTacticalIntentReceiptReason::NotEnoughPoints :
					refusal == DedicatedCoopThrowRefusal::NoRoom ? CoopTacticalIntentReceiptReason::NoRoomToFire :
					CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			command = prepared;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::UnloadGunTacticalIntent>::value)
		{
			AuthoritativeUnloadGunCommand prepared{};
			if (liveState_->legacyNetworkingActive() || payload.slot > UINT8_MAX ||
				!liveState_->prepareUnloadGun(intent.actor, static_cast<std::uint8_t>(payload.slot), prepared))
			{
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			command = prepared;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::DepositMoneyTacticalIntent>::value)
		{
			AuthoritativeDepositMoneyCommand prepared{};
			if (liveState_->legacyNetworkingActive() || payload.slot > UINT8_MAX ||
				!liveState_->prepareDepositMoney(intent.actor, static_cast<std::uint8_t>(payload.slot), prepared))
			{
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			command = prepared;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::TakeMoneyTacticalIntent>::value)
		{
			AuthoritativeTakeMoneyCommand prepared{};
			const bool account = payload.slot == CoopSession::TakeMoneyFromAccount;
			if (liveState_->legacyNetworkingActive() || (!account && payload.slot >= AuthoritativeMoneyAccount) ||
				!liveState_->prepareTakeMoney(intent.actor,
					account ? AuthoritativeMoneyAccount : static_cast<std::uint8_t>(payload.slot), payload.amount, prepared))
			{
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			command = prepared;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::UseVehicleTacticalIntent>::value)
		{
			AuthoritativeVehicleCommand prepared{};
			if (liveState_->legacyNetworkingActive() ||
				!liveState_->prepareVehicle(intent.actor, payload.vehicle,
					static_cast<AuthoritativeVehicleUse>(payload.use), payload.seat, prepared))
			{
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			command = prepared;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::TrapAnswerTacticalIntent>::value)
		{
			AuthoritativeTrapAnswerCommand prepared{};
			const DedicatedCoopApproach answer = liveState_->legacyNetworkingActive() ? DedicatedCoopApproach::Refused :
				liveState_->prepareTrapAnswer(intent.actor, payload.grid, payload.item, payload.answer, prepared);
			if (answer != DedicatedCoopApproach::Ready)
			{
				reason = answer == DedicatedCoopApproach::TooFewPoints ?
					CoopTacticalIntentReceiptReason::NotEnoughPoints : CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			command = prepared;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::FireAtTileTacticalIntent>::value)
		{
			AuthoritativeFireAtTileCommand prepared{};
			if (liveState_->legacyNetworkingActive() ||
				!liveState_->prepareFireAtTile(intent.actor, payload.grid, payload.level, payload.aimTime,
					payload.rounds, payload.spread, payload.spreadCount, prepared))
			{
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			command = prepared;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::UseHandItemTacticalIntent>::value)
		{
			AuthoritativeUseHandItemCommand use{};
			MoveToGridCommand walk{};
			HandItemQuestion asked = HandItemQuestion::None;
			const DedicatedCoopHandItemAnswer answer = liveState_->legacyNetworkingActive()
				? DedicatedCoopHandItemAnswer::NotNow
				: liveState_->prepareUseHandItem(intent.actor, payload.grid, payload.level, payload.expectedHandItem,
					payload.question, payload.answer, use, walk, asked);
			if (answer == DedicatedCoopHandItemAnswer::Use)
			{
				command = use;
				return;
			}
			TacticalMoveFailure refusal = TacticalMoveFailure::None;
			if (answer == DedicatedCoopHandItemAnswer::Walk && walk.soldier == intent.actor &&
				liveState_->canBeginMoveToGrid(intent.actor, walk.destinationGrid, walk.movementMode, false, false, &refusal))
			{
				// Stock walks the merc to where the item is used; the client
				// asks for the use again once they stand there.
				command = walk;
				return;
			}
			reason = refusal == TacticalMoveFailure::InsufficientPoints ? CoopTacticalIntentReceiptReason::NotEnoughPoints :
				refusal == TacticalMoveFailure::NoPath ? CoopTacticalIntentReceiptReason::NoPath :
				HandItemReason(answer, asked);
			translated = false;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::UseItemTacticalIntent>::value)
		{
			AuthoritativeUseItemCommand prepared{};
			if (liveState_->legacyNetworkingActive() || payload.slot > UINT8_MAX ||
				!liveState_->prepareUseItem(intent.actor, static_cast<std::uint8_t>(payload.slot), prepared))
			{
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			command = prepared;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::MeleeAttackTacticalIntent>::value)
		{
			AuthoritativeMeleeAttackCommand prepared{};
			if (liveState_->legacyNetworkingActive() ||
				!liveState_->prepareMeleeAttack(intent.actor, payload.target, payload.aimed, payload.bodyPart, prepared))
			{
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			command = prepared;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::TraverseTacticalIntent>::value)
		{
			AuthoritativeTraverseCommand prepared{};
			if (liveState_->legacyNetworkingActive() ||
				!liveState_->prepareTraverse(intent.actor, payload.window, prepared))
			{
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			command = prepared;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::ToggleStealthTacticalIntent>::value)
		{
			AuthoritativeStealthCommand prepared{};
			if (liveState_->legacyNetworkingActive() ||
				!liveState_->prepareStealth(intent.actor, payload.expectedStealth, prepared))
			{
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			command = prepared;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::AttachItemTacticalIntent>::value)
		{
			AuthoritativeAttachItemCommand prepared{};
			if (liveState_->legacyNetworkingActive() || payload.sourceSlot > UINT8_MAX || payload.targetSlot > UINT8_MAX ||
				!liveState_->prepareAttachItem(intent.actor, static_cast<std::uint8_t>(payload.sourceSlot),
					static_cast<std::uint8_t>(payload.targetSlot), payload.object, prepared))
			{
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			command = prepared;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::CycleWeaponModeTacticalIntent>::value)
		{
			AuthoritativeWeaponModeCommand prepared{};
			if (!liveState_->prepareWeaponMode(intent.actor, payload.expectedWeaponMode, prepared))
			{
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			command = prepared;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::CycleScopeModeTacticalIntent>::value)
		{
			AuthoritativeScopeModeCommand prepared{};
			if (!liveState_->prepareScopeMode(intent.actor, payload.expectedHandItem, payload.expectedSight, prepared))
			{
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			command = prepared;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::DoorActionTacticalIntent>::value)
		{
			if (liveState_->legacyNetworkingActive())
			{
				reason = CoopTacticalIntentReceiptReason::UnavailableContext;
				translated = false;
				return;
			}
			AuthoritativeDoorActionCommand prepared{};
			if (!liveState_->prepareDoorAction(intent.actor,
					TacticalWorldObjectId{payload.baseGrid, payload.structureId}, payload.action, prepared))
			{
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			command = prepared;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::DoorOpenCloseTacticalIntent>::value)
		{
			// The native synchronous door seam assumes there is no legacy event
			// producer that could reflect or race the same mutation.
			if (liveState_->legacyNetworkingActive())
			{
				reason = CoopTacticalIntentReceiptReason::UnavailableContext;
				translated = false;
				return;
			}
			AuthoritativeDoorOpenCloseCommand prepared{};
			const TacticalWorldObjectId door{payload.baseGrid, payload.structureId};
			if (!liveState_->prepareDoorOpenClose(
					intent.actor, door, payload.desiredOpen, prepared))
			{
				// Stock brings up its door menu when a merc reaches a locked
				// door (Handle Doors.cpp): one of the menu's actions can be
				// prepared exactly when the door is closed, locked and seen and
				// the merc stands at it. The client then shows the menu (11.2).
				if (payload.desiredOpen && DoorMenuOffered(*liveState_, intent.actor, door))
				{
					reason = CoopTacticalIntentReceiptReason::DoorLocked;
					translated = false;
					return;
				}
				// Stock's door click from afar (Handle UI.cpp): the merc walks
				// to its action tile first, as an ordinary move; the
				// client asks for the door again once he stands there (11.9).
				MoveToGridCommand approach{};
				const DedicatedCoopApproach answer =
					liveState_->prepareDoorApproach(intent.actor, door, payload.desiredOpen, approach);
				if (answer == DedicatedCoopApproach::Ready && approach.soldier == intent.actor &&
					liveState_->canBeginMoveToGrid(intent.actor, approach.destinationGrid,
						approach.movementMode, false, false))
				{
					command = approach;
					return;
				}
				reason = answer == DedicatedCoopApproach::TooFewPoints ?
					CoopTacticalIntentReceiptReason::NotEnoughPoints : CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			command = prepared;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::PickupWorldItemTacticalIntent>::value)
		{
			if (liveState_->legacyNetworkingActive())
			{
				reason = CoopTacticalIntentReceiptReason::UnavailableContext;
				translated = false;
				return;
			}
			AuthoritativePickupWorldItemCommand prepared{};
			if (!liveState_->preparePickupWorldItem(intent.actor, payload.item,
					payload.destinationSlot, payload.expectedInventoryRevision, prepared))
			{
				// Something is on it that nobody has noticed: the merc reaches for it
				// as in stock, and sees the trap or sets it off. When even that cannot be,
				// the answer is the one for any other item: another would tell of the trap.
				AuthoritativeTrapAnswerCommand trap{};
				if (liveState_->prepareTrapAnswer(intent.actor, -1, payload.item,
						AuthoritativeTrapTouch, trap) == DedicatedCoopApproach::Ready)
				{
					command = trap;
					return;
				}
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			if (payload.destinationSlot == CoopSession::PickupWorldItemAutoPlaceSlot &&
				!liveState_->hasRoomFor(intent.actor, payload.item))
			{
				reason = CoopTacticalIntentReceiptReason::NoRoom;
				translated = false;
				return;
			}
			command = prepared;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::PickupPileTacticalIntent>::value)
		{
			if (liveState_->legacyNetworkingActive())
			{
				reason = CoopTacticalIntentReceiptReason::UnavailableContext;
				translated = false;
				return;
			}
			AuthoritativePickupPileCommand prepared{};
			const DedicatedCoopItemAnswer answer = liveState_->preparePickupPile(intent.actor, payload.chosen,
				payload.expectedInventoryRevision, prepared);
			// One of them has a trap nobody has noticed: the merc reaches for that one
			// first, as for a single thing, and the others wait for the next click.
			AuthoritativeTrapAnswerCommand trap{};
			if (answer == DedicatedCoopItemAnswer::NotNow && liveState_->prepareTrapInPile(intent.actor, payload.chosen,
					payload.expectedInventoryRevision, trap) == DedicatedCoopApproach::Ready)
			{
				command = trap;
				return;
			}
			answerItemOrder(answer, prepared);
			return;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::DetachItemTacticalIntent>::value)
		{
			if (liveState_->legacyNetworkingActive())
			{
				reason = CoopTacticalIntentReceiptReason::UnavailableContext;
				translated = false;
				return;
			}
			AuthoritativeDetachItemCommand prepared{};
			answerItemOrder(liveState_->prepareDetachItem(intent.actor, payload, prepared), prepared);
			return;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::ReloadRobotTacticalIntent>::value)
		{
			if (liveState_->legacyNetworkingActive())
			{
				reason = CoopTacticalIntentReceiptReason::UnavailableContext;
				translated = false;
				return;
			}
			AuthoritativeReloadRobotCommand prepared{};
			MoveToGridCommand walk{};
			const DedicatedCoopItemAnswer answer = liveState_->prepareReloadRobot(intent.actor, payload, prepared, walk);
			// Stock's click from afar (HandleItemPointerClick) walks the merc beside the
			// robot first, here as an ordinary move; the client asks again there.
			if (answer == DedicatedCoopItemAnswer::Walk && walk.soldier == intent.actor &&
				liveState_->canBeginMoveToGrid(intent.actor, walk.destinationGrid, walk.movementMode, false, false))
			{
				command = walk;
				return;
			}
			answerItemOrder(answer, prepared);
			return;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::ItemBoxTacticalIntent>::value)
		{
			if (liveState_->legacyNetworkingActive())
			{
				reason = CoopTacticalIntentReceiptReason::UnavailableContext;
				translated = false;
				return;
			}
			AuthoritativeItemBoxCommand prepared{};
			answerItemOrder(liveState_->prepareItemBox(intent.actor, payload, prepared), prepared);
			return;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::DropInventoryItemTacticalIntent>::value)
		{
			if (liveState_->legacyNetworkingActive())
			{
				reason = CoopTacticalIntentReceiptReason::UnavailableContext;
				translated = false;
				return;
			}
			if (payload.part.count != 0)
			{
				AuthoritativeMoveStackCommand moved{};
				answerItemOrder(liveState_->prepareMoveStack(intent.actor, intent.actor,
					payload.sourceSlot, AuthoritativeStackGround, payload.part, payload.expectedInventoryRevision,
					payload.expectedInventoryRevision, moved), moved);
				return;
			}
			AuthoritativeDropInventoryItemCommand prepared{};
			if (!liveState_->prepareDropInventoryItem(intent.actor, payload.sourceSlot,
					payload.expectedInventoryRevision, prepared))
			{
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			command = prepared;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::GiveItemTacticalIntent>::value)
		{
			if (liveState_->legacyNetworkingActive())
			{
				reason = CoopTacticalIntentReceiptReason::UnavailableContext;
				translated = false;
				return;
			}
			AuthoritativeGiveItemCommand prepared{};
			if (!liveState_->prepareGiveItem(intent.actor, payload.target, payload.sourceSlot,
					payload.part, payload.expectedInventoryRevision, prepared))
			{
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			command = prepared;
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::EndTurnTacticalIntent>::value)
		{
			if (!turn.turnBased || !turn.inCombat ||
				turn.currentTeam != turn.playerTeam ||
				turn.playerTeam >= Ja2TacticalTeamCount - 1 ||
				turn.nextTeam >= Ja2TacticalTeamCount ||
				turn.nextTeam != turn.playerTeam + 1 ||
				turn.nextTeam == InvalidTacticalTeam ||
				turn.nextTeam == turn.playerTeam)
			{
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			command = EndTurnCommand{
				turn.nextTeam, SimulationCommandSource::NetworkPeer,
				TacticalCommandAuthorityPolicy::DedicatedCoop};
		}
		else if constexpr (std::is_same<Payload,
			CoopSession::PassInterruptTacticalIntent>::value)
		{
			if (turn.interruptPhase != TacticalInterruptPhase::Active ||
				turn.interruptSerial == 0 ||
				payload.interruptSerial != turn.interruptSerial)
			{
				reason = CoopTacticalIntentReceiptReason::GameplayRejected;
				translated = false;
				return;
			}
			command = PassInterruptCommand{
				intent.actor, turn.worldGeneration, turn.interruptSerial,
				SimulationCommandSource::NetworkPeer,
				TacticalCommandAuthorityPolicy::DedicatedCoop};
		}
		else
		{
			reason = CoopTacticalIntentReceiptReason::GameplayRejected;
			translated = false;
		}
	}, intent.payload);
	if (!translated) return false;
	if (!IsStructurallyValidSimulationCommand(command))
	{
		reason = CoopTacticalIntentReceiptReason::GameplayRejected;
		return false;
	}
	return true;
}

bool DedicatedCoopTacticalHost::ready() const noexcept
{
	if (liveState_ == nullptr || commands_ == nullptr || receipts_ == nullptr ||
		campaignPackageId_.empty() || !liveState_->onMainThread() ||
		operationActive_ || obligationCount_ >= maximumCorrelations_ ||
		hasPendingOutboundReceipt() || !liveState_->dedicatedCoopActive() ||
		!liveState_->campaignPackageActive(campaignPackageId_))
		return false;
	DedicatedCoopTacticalTurnState turn;
	return liveState_->captureTurn(turn) && turn.worldLoaded &&
		turn.worldGeneration != 0 && turn.turnSerial != 0;
}

bool DedicatedCoopTacticalHost::passInterruptForAbsentOwner(TacticalEntityId actor) noexcept
{
	if (liveState_ == nullptr || commands_ == nullptr || !liveState_->onMainThread() || operationActive_ ||
		campaignPackageId_.empty() || !liveState_->dedicatedCoopActive() ||
		!liveState_->campaignPackageActive(campaignPackageId_) || !actor.valid())
		return false;
	DedicatedCoopTacticalTurnState turn;
	if (!liveState_->captureTurn(turn) || !turn.worldLoaded || turn.worldGeneration == 0 ||
		turn.interruptPhase != TacticalInterruptPhase::Active || turn.interruptSerial == 0)
		return false;
	const SimulationCommand command = PassInterruptCommand{
		actor, turn.worldGeneration, turn.interruptSerial,
		SimulationCommandSource::System, TacticalCommandAuthorityPolicy::DedicatedCoop};
	if (!IsStructurallyValidSimulationCommand(command)) return false;
	OperationGuard operation(operationActive_);
	return static_cast<bool>(commands_->submit(campaignPackageId_, command));
}

bool DedicatedCoopTacticalHost::endTurnForNobody() noexcept
{
	if (liveState_ == nullptr || commands_ == nullptr || !liveState_->onMainThread() || operationActive_ ||
		campaignPackageId_.empty() || !liveState_->dedicatedCoopActive() ||
		!liveState_->campaignPackageActive(campaignPackageId_))
		return false;
	DedicatedCoopTacticalTurnState turn;
	if (!liveState_->captureTurn(turn) || !turn.worldLoaded || turn.worldGeneration == 0 ||
		!turn.turnBased || !turn.inCombat || turn.sharedDecisionPending ||
		turn.interruptPhase != TacticalInterruptPhase::None || turn.currentTeam != turn.playerTeam ||
		turn.playerTeam >= Ja2TacticalTeamCount - 1 || turn.nextTeam != turn.playerTeam + 1)
		return false;
	const SimulationCommand command = EndTurnCommand{turn.nextTeam, SimulationCommandSource::System};
	if (!IsStructurallyValidSimulationCommand(command)) return false;
	OperationGuard operation(operationActive_);
	return static_cast<bool>(commands_->submit(campaignPackageId_, command));
}

CoopTacticalIntentReceiptReason DedicatedCoopTacticalHost::orderOneOfMany(const CoopSession::PeerIdentity& player,
	TacticalEntityId actor, const CoopSession::TacticalIntentPayload& payload) noexcept
{
	if (liveState_ == nullptr || commands_ == nullptr || !liveState_->onMainThread() || operationActive_ ||
		campaignPackageId_.empty() || !liveState_->dedicatedCoopActive() ||
		!liveState_->campaignPackageActive(campaignPackageId_))
		return CoopTacticalIntentReceiptReason::UnavailableContext;
	OperationGuard operation(operationActive_);
	DedicatedCoopTacticalTurnState turn;
	if (!liveState_->captureTurn(turn)) return CoopTacticalIntentReceiptReason::UnavailableContext;
	AuthorizedTacticalIntent intent;
	intent.peerIdentity = player;
	intent.context.worldGeneration = turn.worldGeneration;
	intent.context.turnSerial = turn.turnSerial;
	intent.actor = actor;
	intent.payload = payload;
	CoopTacticalIntentReceiptReason reason = CoopTacticalIntentReceiptReason::GameplayRejected;
	if (!validateContextAndActor(intent, turn, reason)) return reason;
	if (!std::holds_alternative<CoopSession::EndTurnTacticalIntent>(payload)) liveState_->wakeForOrder(actor);
	SimulationCommand command = StopMovementCommand{actor, SimulationCommandSource::NetworkPeer};
	if (!translate(intent, turn, command, reason)) return reason;
	const TacticalCommandSubmissionResult submitted = commands_->submit(campaignPackageId_, command);
	return submitted ? CoopTacticalIntentReceiptReason::None : SubmissionReason(submitted.error);
}

TacticalIntentExecutionDisposition DedicatedCoopTacticalHost::execute(
	const AuthorizedTacticalIntent& intent) noexcept
{
	if (liveState_ == nullptr || commands_ == nullptr || receipts_ == nullptr ||
		!liveState_->onMainThread() || operationActive_)
		return TacticalIntentExecutionDisposition::Rejected;
	OperationGuard operation(operationActive_);
	(void)flushPendingReceiptsInternal();
	Correlation* obligation = emptyCorrelation();
	if (obligation == nullptr)
		return TacticalIntentExecutionDisposition::Rejected;
	obligation->occupied = true;
	++obligationCount_;

	if (!ValidAuthorizedIntentMetadata(intent))
	{
		releaseCorrelation(*obligation);
		return TacticalIntentExecutionDisposition::Rejected;
	}
	++ownOrders_[intent.actor.slot % ownOrders_.size()];
	if (campaignPackageId_.empty() || !liveState_->dedicatedCoopActive() ||
		!liveState_->campaignPackageActive(campaignPackageId_))
		return reject(intent,
			CoopTacticalIntentReceiptReason::UnavailableContext, *obligation);

	DedicatedCoopTacticalTurnState turn;
	CoopTacticalIntentReceiptReason reason =
		CoopTacticalIntentReceiptReason::GameplayRejected;
	if (!validateContextAndActor(intent, turn, reason))
		return reject(intent, reason, *obligation);
	// The end of the turn and a passed interrupt are nobody's own order.
	if (!IsPassInterruptIntent(intent.payload) &&
		!std::holds_alternative<CoopSession::EndTurnTacticalIntent>(intent.payload))
		liveState_->wakeForOrder(intent.actor);

	SimulationCommand command = StopMovementCommand{
		intent.actor, SimulationCommandSource::NetworkPeer};
	if (!translate(intent, turn, command, reason))
		return reject(intent, reason, *obligation);

	const TacticalCommandSubmissionResult submitted =
		commands_->submit(campaignPackageId_, command);
	if (!submitted)
		return reject(intent, SubmissionReason(submitted.error), *obligation);
	if (findCorrelation(submitted.requestId) != nullptr)
		return reject(intent,
			CoopTacticalIntentReceiptReason::QueueUnavailable, *obligation);

	obligation->actor = intent.actor;
	obligation->nativeAttack = std::holds_alternative<CoopSession::AimedFirearmAttackTacticalIntent>(intent.payload) ||
		std::holds_alternative<CoopSession::MeleeAttackTacticalIntent>(intent.payload) ||
		std::holds_alternative<CoopSession::FireAtTileTacticalIntent>(intent.payload);
	obligation->requestId = submitted.requestId;
	obligation->peerIdentity = intent.peerIdentity;
	obligation->commandId = intent.commandId;
	obligation->nextExpectedCommandId =
		intent.commandId == std::numeric_limits<std::uint64_t>::max()
			? 0 : intent.commandId + 1;
	obligation->state = stateFor(intent);
	++correlationCount_;

	obligation->queuedReceiptPending = true;
	(void)flushPendingReceiptsInternal();
	return TacticalIntentExecutionDisposition::Retained;
}

bool DedicatedCoopTacticalHost::mapTerminalResult(
	const TacticalCommandResult& result,
	const Correlation& correlation,
	CoopTacticalIntentReceipt& receipt) const noexcept
{
	CoopTacticalIntentReceipt mapped;
	mapped.state = correlation.state;
	mapped.peerIdentity = correlation.peerIdentity;
	mapped.commandId = correlation.commandId;
	mapped.nextExpectedCommandId = correlation.nextExpectedCommandId;
	mapped.authoritativeSequence = result.authoritativeSequence;
	mapped.simulationTick = result.simulationTick;

	switch (result.status)
	{
		case TacticalCommandTerminalStatus::Applied:
			if (result.reason != TacticalCommandTerminalReason::None)
				return false;
			mapped.status = CoopTacticalIntentReceiptStatus::Applied;
			mapped.reason = CoopTacticalIntentReceiptReason::None;
			break;
		case TacticalCommandTerminalStatus::Discarded:
			if (result.reason !=
				TacticalCommandTerminalReason::AuthoritativeDiscard)
				return false;
			mapped.status = CoopTacticalIntentReceiptStatus::Discarded;
			mapped.reason =
				CoopTacticalIntentReceiptReason::AuthoritativeDiscard;
			break;
		case TacticalCommandTerminalStatus::Cancelled:
			if (result.reason != TacticalCommandTerminalReason::PackageTeardown)
				return false;
			mapped.status = CoopTacticalIntentReceiptStatus::Cancelled;
			mapped.reason = CoopTacticalIntentReceiptReason::SessionEnded;
			break;
		case TacticalCommandTerminalStatus::Rejected:
			mapped.status = CoopTacticalIntentReceiptStatus::Rejected;
			switch (result.reason)
			{
				case TacticalCommandTerminalReason::InactiveOwner:
				case TacticalCommandTerminalReason::UnavailableContext:
					mapped.reason =
						CoopTacticalIntentReceiptReason::UnavailableContext;
					break;
				case TacticalCommandTerminalReason::InvalidDomain:
					mapped.reason =
						CoopTacticalIntentReceiptReason::GameplayRejected;
					break;
					case TacticalCommandTerminalReason::SequenceExhausted:
						mapped.reason = CoopTacticalIntentReceiptReason::
							AuthoritySequenceExhausted;
					break;
				case TacticalCommandTerminalReason::None:
				case TacticalCommandTerminalReason::PackageTeardown:
				case TacticalCommandTerminalReason::AuthoritativeDiscard:
					return false;
			}
			break;
	}
	receipt = mapped;
	return true;
}

void DedicatedCoopTacticalHost::receiveMessage(
	const RuntimeMessage& message) noexcept
{
	if (liveState_ == nullptr || !liveState_->onMainThread() ||
		operationActive_)
		return;
	OperationGuard operation(operationActive_);
	if (message.topic != TacticalCommandResultMessageTopic ||
		message.source != TacticalCommandResultMessageSource)
		return;

	TacticalCommandResult result;
	if (DecodeTacticalCommandResult(message.payload, result) !=
		TacticalCommandResultDecodeError::None ||
		result.packageId != campaignPackageId_)
		return;
	Correlation* correlation = findCorrelation(result.requestId);
	if (correlation == nullptr || correlation->terminalReceiptPending) return;

	CoopTacticalIntentReceipt terminal;
	if (!mapTerminalResult(result, *correlation, terminal)) return;
	correlation->terminalReceipt = terminal;
	correlation->terminalReceiptPending = true;
	// RuntimeMessage dispatch precedes the committed-frame world observer. Keep
	// the terminal result private until the coordinator explicitly flushes: the
	// production sink then normalizes it to the newly published revision and
	// server-owned command cursor.
}

std::size_t DedicatedCoopTacticalHost::flushPendingReceiptsInternal() noexcept
{
	std::size_t published = 0;
	for (Correlation& correlation : correlations_)
	{
		if (!correlation.occupied) continue;
		if (correlation.immediateReceiptPending)
		{
			if (!tryPublish(correlation.terminalReceipt)) return published;
			++published;
			releaseCorrelation(correlation);
			continue;
		}
		if (correlation.queuedReceiptPending)
		{
			CoopTacticalIntentReceipt queued;
			queued.state = correlation.state;
			queued.peerIdentity = correlation.peerIdentity;
			queued.commandId = correlation.commandId;
			queued.nextExpectedCommandId =
				correlation.nextExpectedCommandId;
			queued.status = CoopTacticalIntentReceiptStatus::Queued;
			queued.reason = CoopTacticalIntentReceiptReason::None;
			if (!tryPublish(queued)) return published;
			correlation.queuedReceiptPending = false;
			++published;
		}
		if (!correlation.terminalReceiptPending) continue;
		if (correlation.nativeAttack && !correlation.nativeAttackTerminal &&
			correlation.terminalReceipt.status == CoopTacticalIntentReceiptStatus::Applied)
		{
			const auto outcome = liveState_->captureAttackOutcome(
				correlation.terminalReceipt.authoritativeSequence,
				correlation.state.worldGeneration, correlation.actor);
			if (outcome != DedicatedCoopAttackOutcome::Completed &&
				outcome != DedicatedCoopAttackOutcome::Interrupted) continue;
			correlation.nativeAttackTerminal = true;
			if (outcome == DedicatedCoopAttackOutcome::Interrupted)
			{
				correlation.terminalReceipt.status = CoopTacticalIntentReceiptStatus::Cancelled;
				correlation.terminalReceipt.reason = CoopTacticalIntentReceiptReason::NativeAttackInterrupted;
			}
		}
		if (!tryPublish(correlation.terminalReceipt)) return published;
		++published;
		if (correlation.nativeAttackTerminal)
			liveState_->releaseAttackOutcome(correlation.terminalReceipt.authoritativeSequence,
				correlation.state.worldGeneration, correlation.actor);
		releaseCorrelation(correlation);
	}
	return published;
}

std::size_t DedicatedCoopTacticalHost::flushPendingReceipts() noexcept
{
	if (liveState_ == nullptr || !liveState_->onMainThread() ||
		operationActive_)
		return 0;
	OperationGuard operation(operationActive_);
	return flushPendingReceiptsInternal();
}

bool DedicatedCoopTacticalHost::endWorld() noexcept
{
	if (liveState_ == nullptr || !liveState_->onMainThread() ||
		operationActive_)
		return false;
	OperationGuard operation(operationActive_);
	(void)flushPendingReceiptsInternal();
	for (Correlation& correlation : correlations_)
	{
		// A failed validation/submission is already a terminal obligation.  Keep
		// its precise rejection reason if world teardown races outbound
		// backpressure; only accepted requests still awaiting a result become
		// session-ended cancellations here.
		if (!correlation.occupied || correlation.immediateReceiptPending ||
			correlation.terminalReceiptPending)
			continue;
		CoopTacticalIntentReceipt cancelled;
		cancelled.state = correlation.state;
		cancelled.peerIdentity = correlation.peerIdentity;
		cancelled.commandId = correlation.commandId;
		cancelled.nextExpectedCommandId =
			correlation.nextExpectedCommandId;
		cancelled.status = CoopTacticalIntentReceiptStatus::Cancelled;
		cancelled.reason = CoopTacticalIntentReceiptReason::SessionEnded;
		correlation.terminalReceipt = cancelled;
		correlation.terminalReceiptPending = true;
	}
	(void)flushPendingReceiptsInternal();
	return obligationCount_ == 0;
}

bool DedicatedCoopTacticalHost::collectControllableActors(
	DedicatedCoopTacticalActorList& actors,
	std::size_t& count) noexcept
{
	if (liveState_ == nullptr || !liveState_->onMainThread() ||
		operationActive_ || campaignPackageId_.empty())
		return false;
	OperationGuard operation(operationActive_);
	if (!liveState_->dedicatedCoopActive() ||
		!liveState_->campaignPackageActive(campaignPackageId_))
		return false;

	DedicatedCoopTacticalTurnState turn;
	if (!liveState_->captureTurn(turn) || !turn.worldLoaded ||
		turn.worldGeneration == 0 || turn.turnSerial == 0)
		return false;
	DedicatedCoopTacticalActorList captured{};
	std::size_t capturedCount = 0;
	if (!liveState_->collectControllableActors(captured, capturedCount) ||
		capturedCount > captured.size())
		return false;

	for (std::size_t index = 0; index < capturedCount; ++index)
	{
		if (!captured[index].valid() ||
			(index != 0 && !(captured[index - 1] < captured[index])))
			return false;
		DedicatedCoopTacticalActorState state;
		if (!liveState_->captureActor(captured[index], state) ||
			!state.exactIdentity || !state.active || !state.inSector ||
			!state.playerTeam || !state.controllable)
			return false;
	}
	actors = captured;
	count = capturedCount;
	return true;
}
