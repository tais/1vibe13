#include "FullEngineCoopClient.h"

#include "CoopHandshakeProtocol.h"

#include <algorithm>
#include <limits>
#include <new>
#include <type_traits>
#include <vector>

namespace CoopSession
{
static_assert(std::is_nothrow_copy_assignable<TacticalIntentPayload>::value &&
	std::is_nothrow_copy_constructible<TacticalIntentPayload>::value,
	"the client keeps its last command, without allocating, to send it again after NotBaselineReady");

namespace
{
bool ZeroContentManifest(const ContentManifestSha256& digest) noexcept
{
	return std::all_of(digest.begin(), digest.end(),
		[](std::uint8_t value) noexcept { return value == 0; });
}

bool ValidConfiguration(
	const FullEngineCoopClientConfiguration& configuration) noexcept
{
	return configuration.protocolVersion == CurrentProtocolVersion &&
		configuration.runtimeFingerprint.schema != 0 &&
		!ZeroContentManifest(configuration.contentManifestSha256) &&
		configuration.maximumInboundWireBytes >=
			CoopTacticalIntentReceiptWireSize &&
		configuration.maximumInboundWireBytes <=
			MaximumCoopTacticalWireSize &&
		configuration.maximumAssignedActors != 0 &&
		configuration.maximumAssignedActors <=
			MaximumCoopTacticalAssignedActors;
}

std::uint64_t CommandAfter(std::uint64_t commandId) noexcept
{
	return commandId == (std::numeric_limits<std::uint64_t>::max)()
		? 0 : commandId + 1;
}

bool CursorAtOrAfter(std::uint64_t candidate,
	std::uint64_t current) noexcept
{
	if (current == 0) return candidate == 0;
	return candidate == 0 || candidate >= current;
}

bool ReceiptSequenceMatches(std::uint64_t commandId,
	std::uint64_t nextExpectedCommandId) noexcept
{
	return commandId != 0 &&
		nextExpectedCommandId == CommandAfter(commandId);
}

bool ReportsInvalidCommandSequence(
	const CoopTacticalIntentReceipt& receipt) noexcept
{
	return receipt.status == CoopTacticalIntentReceiptStatus::Rejected &&
		receipt.reason ==
			CoopTacticalIntentReceiptReason::InvalidCommandSequence;
}

bool ReportsInboxSequenceExhausted(
	const CoopTacticalIntentReceipt& receipt) noexcept
{
	return receipt.status == CoopTacticalIntentReceiptStatus::Rejected &&
		receipt.reason ==
			CoopTacticalIntentReceiptReason::InboxSequenceExhausted;
}

bool ReceiptCursorValid(const CoopTacticalIntentReceipt& receipt) noexcept
{
	if (ReportsInvalidCommandSequence(receipt))
		return receipt.nextExpectedCommandId != 0;
	if (ReportsInboxSequenceExhausted(receipt))
		return receipt.nextExpectedCommandId == 0;
	return ReceiptSequenceMatches(receipt.commandId,
		receipt.nextExpectedCommandId);
}

bool CursorAlreadyConsumed(std::uint64_t commandId,
	std::uint64_t nextExpectedCommandId,
	std::uint64_t current) noexcept
{
	if (!ReceiptSequenceMatches(commandId, nextExpectedCommandId))
		return false;
	if (current == 0) return true;
	return commandId < current && nextExpectedCommandId <= current;
}

bool ReceiptStateNotFuture(const CoopTacticalStateIdentity& receipt,
	const CoopTacticalStateIdentity& accepted) noexcept
{
	if (receipt.sessionEpoch != accepted.sessionEpoch ||
		receipt.worldGeneration > accepted.worldGeneration)
		return false;
	if (receipt.worldGeneration < accepted.worldGeneration) return true;
	return receipt.revision <= accepted.revision &&
		receipt.turnSerial <= accepted.turnSerial &&
		(receipt.revision != accepted.revision ||
			receipt.turnSerial == accepted.turnSerial);
}

bool DeltaTurnEdgeValid(const TacticalWorldDelta& delta,
	std::uint64_t previousTurnSerial,
	std::uint64_t resultingTurnSerial) noexcept
{
	const TacticalTurnChangedEvent* turn = nullptr;
	for (const TacticalWorldEvent& event : delta.events)
	{
		if (!std::holds_alternative<TacticalTurnChangedEvent>(event))
			continue;
		if (turn != nullptr) return false;
		turn = &std::get<TacticalTurnChangedEvent>(event);
	}
	if (turn == nullptr)
		return previousTurnSerial == resultingTurnSerial;
	return turn->previous.serial == previousTurnSerial &&
		turn->current.serial == resultingTurnSerial;
}
}

FullEngineCoopClient::FullEngineCoopClient(
	FullEngineCoopClientWire& wire,
	FullEngineCoopPassiveReplicaSink& replica,
	FullEngineCoopReconnectCredentialStore* credentialStore) noexcept
	: wire_(wire), replica_(replica), credentialStore_(credentialStore)
{
}

FullEngineCoopClientResult FullEngineCoopClient::configure(
	const FullEngineCoopClientConfiguration& configuration) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_)
		return FullEngineCoopClientResult::InvalidState;
	if (state_ != FullEngineCoopClientState::Disconnected)
		return FullEngineCoopClientResult::InvalidState;
	if (!ValidConfiguration(configuration) ||
		(configuration.durableReconnectCredentialRequired &&
			(configuration.expectedSessionEpoch == 0 ||
			 credentialStore_ == nullptr)))
	{
		configured_ = false;
		state_ = FullEngineCoopClientState::Failed;
		lastResult_ = FullEngineCoopClientResult::InvalidConfiguration;
		return lastResult_;
	}
	configuration_ = configuration;
	configured_ = true;
	lastResult_ = FullEngineCoopClientResult::Success;
	lastAdmissionRejectReason_ = AdmissionRejectReason::None;
	sessionEpoch_ = 0;
	clearCredentials();
	clearReplicaState();
	nextSelfRetirementRequestId_ = 1;
	selfRetirementRequestId_ = 0;
	selfRetirementAwaitingOutcome_ = false;
	selfRetirementResumeState_ = FullEngineCoopClientState::Disconnected;
	return lastResult_;
}

FullEngineCoopClientResult FullEngineCoopClient::restoreReconnectCredential(
	const AdmissionAck& credential) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_ ||
		!configured_ || state_ != FullEngineCoopClientState::Disconnected ||
		hasReconnectCredential() || sessionEpoch_ != 0)
		return FullEngineCoopClientResult::InvalidState;
	if (credential.protocolVersion != configuration_.protocolVersion ||
		credential.sessionEpoch == 0 ||
		(configuration_.expectedSessionEpoch != 0 &&
			credential.sessionEpoch != configuration_.expectedSessionEpoch) ||
		IsZero(credential.peerIdentity) || IsZero(credential.reconnectToken))
		return FullEngineCoopClientResult::InvalidMessage;

	sessionEpoch_ = credential.sessionEpoch;
	peerIdentity_ = credential.peerIdentity;
	reconnectToken_ = credential.reconnectToken;
	lastResult_ = FullEngineCoopClientResult::Success;
	return lastResult_;
}

FullEngineCoopClientResult FullEngineCoopClient::beginConnection() noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_)
		return FullEngineCoopClientResult::InvalidState;
	if (!configured_)
		return FullEngineCoopClientResult::InvalidConfiguration;
	if (state_ != FullEngineCoopClientState::Disconnected)
		return FullEngineCoopClientResult::InvalidState;
	clearConnectionState();
	state_ = FullEngineCoopClientState::Connecting;
	lastResult_ = FullEngineCoopClientResult::Success;
	return lastResult_;
}

FullEngineCoopClientResult FullEngineCoopClient::transportConnected() noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_)
		return FullEngineCoopClientResult::InvalidState;
	if (state_ != FullEngineCoopClientState::Connecting)
		return FullEngineCoopClientResult::InvalidState;
	state_ = FullEngineCoopClientState::Hello;
	lastResult_ = FullEngineCoopClientResult::Success;
	return lastResult_;
}

void FullEngineCoopClient::transportDisconnected() noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_) return;
	if (state_ == FullEngineCoopClientState::Retired) return;
	clearConnectionState();
	state_ = FullEngineCoopClientState::Disconnected;
}

void FullEngineCoopClient::disconnect() noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_) return;
	closeWire();
	transportDisconnected();
}

FullEngineCoopClientResult FullEngineCoopClient::receiveServerHello(
	const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_)
		return FullEngineCoopClientResult::InvalidState;
	if (state_ != FullEngineCoopClientState::Hello)
		return FullEngineCoopClientResult::InvalidState;
	if (bytes == nullptr || size > configuration_.maximumInboundWireBytes)
		return fail(FullEngineCoopClientResult::InvalidMessage);

	CoopServerHello hello;
	if (DecodeCoopServerHello(bytes, size, hello) !=
		CoopServerHelloDecodeResult::Success)
		return fail(FullEngineCoopClientResult::InvalidMessage);
	if (hello.protocolVersion != configuration_.protocolVersion ||
		hello.runtimeFingerprint != configuration_.runtimeFingerprint ||
		hello.contentManifestSha256 !=
			configuration_.contentManifestSha256 ||
		(configuration_.expectedSessionEpoch != 0 &&
			hello.sessionEpoch != configuration_.expectedSessionEpoch))
		return fail(FullEngineCoopClientResult::CompatibilityMismatch);

	clearReplicaState();
	if (sessionEpoch_ != hello.sessionEpoch)
	{
		clearCredentials();
		sessionEpoch_ = hello.sessionEpoch;
	}

	AdmissionRequest request;
	request.protocolVersion = configuration_.protocolVersion;
	request.sessionEpoch = sessionEpoch_;
	request.runtimeFingerprint = configuration_.runtimeFingerprint;
	request.contentManifestSha256 =
		configuration_.contentManifestSha256;
	request.peerIdentity = peerIdentity_;
	request.reconnectToken = reconnectToken_;
	AdmissionRequestBytes encoded{};
	if (!EncodeAdmissionRequest(request, encoded))
		return fail(FullEngineCoopClientResult::InvalidMessage);
	if (!sendFrame(CoopAdmissionRequestMessageName,
		encoded.data(), encoded.size()))
		return fail(FullEngineCoopClientResult::WireFailure);

	state_ = FullEngineCoopClientState::Admission;
	lastResult_ = FullEngineCoopClientResult::Success;
	return lastResult_;
}

FullEngineCoopClientResult FullEngineCoopClient::receiveAdmissionResponse(
	const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_)
		return FullEngineCoopClientResult::InvalidState;
	if (state_ != FullEngineCoopClientState::Admission)
		return FullEngineCoopClientResult::InvalidState;
	if (bytes == nullptr || size > configuration_.maximumInboundWireBytes)
		return fail(FullEngineCoopClientResult::InvalidMessage);

	AdmissionResponse response;
	if (DecodeAdmissionResponse(bytes, size, response) != DecodeResult::Ok ||
		response.protocolVersion != configuration_.protocolVersion ||
		response.sessionEpoch != sessionEpoch_)
		return fail(FullEngineCoopClientResult::InvalidMessage);
	const bool reconnect = hasReconnectCredential() &&
		!credentialAbandonPending_;
	const bool retrySelfRetirement = reconnect &&
		selfRetirementAwaitingOutcome_ && selfRetirementRequestId_ != 0;
	if (!response.admitted())
	{
		lastAdmissionRejectReason_ = response.rejectReason;
		if (reconnect && response.peerIdentity == peerIdentity_ &&
			response.rejectReason ==
				AdmissionRejectReason::CredentialRetirementPending)
		{
			selfRetirementAwaitingOutcome_ = true;
			clearReplicaState();
			state_ = FullEngineCoopClientState::Disconnected;
			lastResult_ =
				FullEngineCoopClientResult::CredentialRetirementPending;
			closeWire();
			return lastResult_;
		}
		if (reconnect && response.peerIdentity == peerIdentity_ &&
			response.rejectReason ==
				AdmissionRejectReason::CredentialRetired)
			return retireCredential();
		if (reconnect &&
			response.rejectReason == AdmissionRejectReason::UnknownPeer &&
			response.peerIdentity == peerIdentity_)
		{
			AdmissionCredentialAbandon abandonment;
			abandonment.protocolVersion = configuration_.protocolVersion;
			abandonment.sessionEpoch = sessionEpoch_;
			abandonment.runtimeFingerprint =
				configuration_.runtimeFingerprint;
			abandonment.contentManifestSha256 =
				configuration_.contentManifestSha256;
			abandonment.peerIdentity = peerIdentity_;
			abandonment.reconnectToken = reconnectToken_;
			AdmissionCredentialAbandonBytes encoded{};
			if (!EncodeAdmissionCredentialAbandon(abandonment, encoded))
				return fail(FullEngineCoopClientResult::InvalidMessage);
			if (!sendFrame(CoopAdmissionCredentialAbandonMessageName,
				encoded.data(), encoded.size()))
				return fail(FullEngineCoopClientResult::WireFailure);
			credentialAbandonPending_ = true;
			lastResult_ = FullEngineCoopClientResult::Success;
			return lastResult_;
		}
		return fail(FullEngineCoopClientResult::AdmissionRejected);
	}

	if (credentialAbandonPending_)
	{
		if (!hasReconnectCredential() ||
			response.peerIdentity == peerIdentity_ ||
			response.reconnectToken == reconnectToken_)
			return fail(FullEngineCoopClientResult::InvalidMessage);
	}
	else if (reconnect && (response.peerIdentity != peerIdentity_ ||
		response.reconnectToken != reconnectToken_))
		return fail(FullEngineCoopClientResult::InvalidMessage);

	AdmissionAck acknowledgement;
	acknowledgement.protocolVersion = configuration_.protocolVersion;
	acknowledgement.sessionEpoch = sessionEpoch_;
	acknowledgement.peerIdentity = response.peerIdentity;
	acknowledgement.reconnectToken = response.reconnectToken;
	AdmissionAckBytes encoded{};
	if (!EncodeAdmissionAck(acknowledgement, encoded))
		return fail(FullEngineCoopClientResult::InvalidMessage);
	if (credentialStore_ != nullptr)
	{
		credentialStoreCalling_ = true;
		const bool stored = credentialStore_->persistReconnectCredential(
			acknowledgement);
		credentialStoreCalling_ = false;
		if (!stored)
			return fail(
				FullEngineCoopClientResult::CredentialStorageFailure);
	}
	else if (configuration_.durableReconnectCredentialRequired)
	{
		return fail(FullEngineCoopClientResult::CredentialStorageFailure);
	}
	if (credentialAbandonPending_) clearCredentials();
	peerIdentity_ = response.peerIdentity;
	reconnectToken_ = response.reconnectToken;
	credentialAbandonPending_ = false;
	if (!sendFrame(CoopAdmissionAckMessageName,
		encoded.data(), encoded.size()))
	{
		if (!retrySelfRetirement)
			return fail(FullEngineCoopClientResult::WireFailure);
		clearReplicaState();
		state_ = FullEngineCoopClientState::Disconnected;
		lastResult_ = FullEngineCoopClientResult::WireFailure;
		closeWire();
		return lastResult_;
	}

	clearReplicaState();
	lastAdmissionRejectReason_ = AdmissionRejectReason::None;
	if (retrySelfRetirement)
	{
		// ACK must precede this exact replay on the ordered transport so the server
		// can resolve the transport-owned identity. A locally queued request may
		// have been lost before the server captured it; reconnect never cancels the
		// same-process leave intent or silently restores gameplay.
		AdmissionSelfRetirementRequest retirement;
		retirement.protocolVersion = configuration_.protocolVersion;
		retirement.sessionEpoch = sessionEpoch_;
		retirement.requestId = selfRetirementRequestId_;
		AdmissionSelfRetirementRequestBytes retirementBytes{};
		if (!EncodeAdmissionSelfRetirementRequest(
				retirement, retirementBytes))
			return fail(FullEngineCoopClientResult::InvalidMessage);
		selfRetirementResumeState_ =
			FullEngineCoopClientState::AwaitingBaseline;
		state_ = FullEngineCoopClientState::Retiring;
		if (!sendFrame(CoopAdmissionSelfRetirementRequestMessageName,
				retirementBytes.data(), retirementBytes.size()))
		{
			state_ = FullEngineCoopClientState::Disconnected;
			lastResult_ = FullEngineCoopClientResult::WireFailure;
			closeWire();
			return lastResult_;
		}
		lastResult_ = FullEngineCoopClientResult::Success;
		return lastResult_;
	}
	selfRetirementAwaitingOutcome_ = false;
	selfRetirementRequestId_ = 0;
	selfRetirementResumeState_ = FullEngineCoopClientState::Disconnected;
	state_ = FullEngineCoopClientState::AwaitingBaseline;
	lastResult_ = FullEngineCoopClientResult::Success;
	return lastResult_;
}

FullEngineCoopClientResult FullEngineCoopClient::receiveBaseline(
	const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_)
		return FullEngineCoopClientResult::InvalidState;
	if (state_ != FullEngineCoopClientState::AwaitingBaseline &&
		state_ != FullEngineCoopClientState::Active &&
		state_ != FullEngineCoopClientState::Retiring &&
		state_ != FullEngineCoopClientState::ResyncRequired)
		return FullEngineCoopClientResult::InvalidState;
	const bool retiring = state_ == FullEngineCoopClientState::Retiring;
	const bool replacingActiveState =
		state_ == FullEngineCoopClientState::Active ||
		state_ == FullEngineCoopClientState::ResyncRequired ||
		(retiring && hasAcceptedState_);
	if (bytes == nullptr || size > configuration_.maximumInboundWireBytes ||
		size > MaximumCoopTacticalBaselineWireSize)
		return replacingActiveState
			? requestResync(CoopTacticalResyncReason::InvalidEnvelope, true)
			: fail(FullEngineCoopClientResult::InvalidMessage);

	CoopTacticalBaseline baseline;
	const CoopTacticalCodecResult decoded = DecodeCoopTacticalBaseline(
		bytes, size, baseline);
	if (decoded != CoopTacticalCodecResult::Success)
		return decoded == CoopTacticalCodecResult::AllocationFailure
			? fail(FullEngineCoopClientResult::AllocationFailure)
			: (replacingActiveState
				? requestResync(
					decoded == CoopTacticalCodecResult::ChecksumMismatch
						? CoopTacticalResyncReason::PayloadChecksumMismatch
						: CoopTacticalResyncReason::InvalidEnvelope,
					true)
				: fail(FullEngineCoopClientResult::InvalidMessage));
	bool preserveOutstanding = false;
	bool replacementCursorValid = true;
	if (replacingActiveState)
	{
		if (outstandingCommandId_ == 0)
			replacementCursorValid =
				baseline.nextExpectedCommandId == nextExpectedCommandId_;
		else if (baseline.nextExpectedCommandId ==
			outstandingNextExpectedCommandId_)
			preserveOutstanding = hasAcceptedState_ &&
				baseline.state.worldGeneration ==
					acceptedState_.worldGeneration;
		else
			replacementCursorValid =
				baseline.nextExpectedCommandId == nextExpectedCommandId_;
	}
	if (baseline.state.sessionEpoch != sessionEpoch_ ||
		baseline.assignedActors.size() >
			configuration_.maximumAssignedActors ||
		(!replacingActiveState &&
		 !CursorAtOrAfter(baseline.nextExpectedCommandId,
			nextExpectedCommandId_)) || !replacementCursorValid)
		return replacingActiveState
			? requestResync(CoopTacticalResyncReason::StateMismatch, true)
			: fail(FullEngineCoopClientResult::InvalidMessage);
	if (replacingActiveState && hasAcceptedState_)
	{
		if (baseline.state.worldGeneration <
			acceptedState_.worldGeneration)
			return requestResync(
				CoopTacticalResyncReason::StateMismatch, true);
		if (baseline.state.worldGeneration ==
			acceptedState_.worldGeneration &&
			(baseline.state.revision < acceptedState_.revision ||
				baseline.state.turnSerial < acceptedState_.turnSerial ||
				(baseline.state.revision == acceptedState_.revision &&
					baseline.state.turnSerial !=
						acceptedState_.turnSerial)))
			return requestResync(
				CoopTacticalResyncReason::StateMismatch, true);
	}

	replicaApplying_ = true;
	const FullEngineCoopReplicaApplyResult applied =
		replica_.applyBaseline(baseline);
	replicaApplying_ = false;
	if (applied !=
		FullEngineCoopReplicaApplyResult::Committed)
		return requestResync(
			CoopTacticalResyncReason::BaselineRejected, true);

	acceptedState_ = baseline.state;
	ownerInventories_ = {};
	hasAcceptedState_ = true;
	assignedActorCount_ = baseline.assignedActors.size();
	for (std::size_t index = 0; index < assignedActorCount_; ++index)
		assignedActors_[index] = baseline.assignedActors[index];
	for (std::size_t index = assignedActorCount_;
		index < assignedActors_.size(); ++index)
		assignedActors_[index] = TacticalEntityId{};
	nextExpectedCommandId_ = baseline.nextExpectedCommandId;
	const bool orderLost = outstandingCommandId_ != 0 && !preserveOutstanding;
	if (!preserveOutstanding)
	{
		outstandingCommandId_ = 0;
		outstandingNextExpectedCommandId_ = 0;
	}
	endRetry();
	// The order crossed this picture on its way: the authority threw it away
	// unread and sends no answer. The player reads that it was not carried out.
	// It is not sent again: what changed the picture (somebody went down, an
	// interrupt) may well change the order.
	if (orderLost && baseline.state.worldGeneration == orderWorldGeneration_)
	{
		CoopTacticalIntentReceipt lost;
		lost.state = baseline.state;
		lost.peerIdentity = peerIdentity_;
		lost.commandId = orderCommandId_;
		lost.nextExpectedCommandId = CommandAfter(orderCommandId_);
		lost.reason = CoopTacticalIntentReceiptReason::NotBaselineReady;
		lastIntentReceipt_ = lost;
		hasLastIntentReceipt_ = true;
	}
	lastDeltaId_ = 0;
	acceptedBaselineId_ = baseline.baselineId;
	acceptedDimensions_ = baseline.snapshot.dimensions();
	lastPayloadChecksum_ = baseline.payloadChecksum;

	CoopTacticalBaselineAck acknowledgement;
	acknowledgement.state = baseline.state;
	acknowledgement.peerIdentity = peerIdentity_;
	acknowledgement.baselineId = baseline.baselineId;
	acknowledgement.payloadChecksum = baseline.payloadChecksum;
	acknowledgement.nextExpectedCommandId =
		baseline.nextExpectedCommandId;
	CoopTacticalBaselineAckBytes encoded{};
	if (EncodeCoopTacticalBaselineAck(acknowledgement, encoded) !=
		CoopTacticalCodecResult::Success)
		return fail(FullEngineCoopClientResult::InvalidMessage);
	if (!sendFrame(CoopTacticalBaselineAckMessageName,
		encoded.data(), encoded.size()))
		return fail(FullEngineCoopClientResult::WireFailure);

	if (retiring)
		selfRetirementResumeState_ = FullEngineCoopClientState::Active;
	else
		state_ = FullEngineCoopClientState::Active;
	resyncAttempts_ = 0;
	lastResult_ = FullEngineCoopClientResult::Success;
	return lastResult_;
}

FullEngineCoopClientResult FullEngineCoopClient::receiveOwnerInventory(
	const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_)
		return FullEngineCoopClientResult::InvalidState;
	if (state_ != FullEngineCoopClientState::Active &&
		state_ != FullEngineCoopClientState::AwaitingBaseline &&
		state_ != FullEngineCoopClientState::ResyncRequired &&
		state_ != FullEngineCoopClientState::Retiring)
		return FullEngineCoopClientResult::InvalidState;
	if (size > configuration_.maximumInboundWireBytes)
		return fail(FullEngineCoopClientResult::InvalidMessage);
	CoopOwnerInventorySnapshot incoming;
	const auto decoded = DecodeCoopOwnerInventorySnapshot(bytes, size, incoming);
	if (decoded != CoopInventoryCodecResult::Success)
		return fail(decoded == CoopInventoryCodecResult::AllocationFailure
			? FullEngineCoopClientResult::AllocationFailure : FullEngineCoopClientResult::InvalidMessage);
	if (incoming.owner != peerIdentity_ || incoming.sessionEpoch != sessionEpoch_)
		return fail(FullEngineCoopClientResult::InvalidMessage);
	// In-flight reliable frames can precede the replacement baseline or the
	// retirement result. They cannot resurrect a private view behind that gate.
	if (state_ == FullEngineCoopClientState::AwaitingBaseline || resyncPending() ||
		(state_ == FullEngineCoopClientState::Retiring && !hasAcceptedState_))
		return FullEngineCoopClientResult::Success;
	if (!hasAcceptedState_ || incoming.worldGeneration > acceptedState_.worldGeneration ||
		(incoming.worldGeneration == acceptedState_.worldGeneration && incoming.baselineId > acceptedBaselineId_))
		return fail(FullEngineCoopClientResult::InvalidMessage);
	if (incoming.worldGeneration < acceptedState_.worldGeneration || incoming.baselineId < acceptedBaselineId_)
		return FullEngineCoopClientResult::Success;
	if (!isActorAssigned(incoming.actor)) return fail(FullEngineCoopClientResult::ActorNotAssigned);
	if (!IsValidCoopNearbyLootGeometry(incoming, acceptedDimensions_.columns, acceptedDimensions_.rows))
		return fail(FullEngineCoopClientResult::InvalidMessage);
	auto& current = ownerInventories_[incoming.actor.slot];
	if (current.actor == incoming.actor && current.baselineId == incoming.baselineId)
	{
		if (incoming.inventoryRevision < current.inventoryRevision)
			return FullEngineCoopClientResult::Success;
		if (incoming.inventoryRevision == current.inventoryRevision &&
			!SameCoopInventoryBesidesNearbyLoot(incoming, current))
			return fail(FullEngineCoopClientResult::InvalidMessage);
	}
	current = std::move(incoming);
	lastResult_ = FullEngineCoopClientResult::Success;
	return lastResult_;
}

const CoopOwnerInventorySnapshot* FullEngineCoopClient::ownerInventory(TacticalEntityId actor) const noexcept
{
	if (state_ != FullEngineCoopClientState::Active || !hasAcceptedState_ ||
		!actor.valid() || actor.slot >= ownerInventories_.size() || !isActorAssigned(actor)) return nullptr;
	const auto& inventory = ownerInventories_[actor.slot];
	return inventory.actor == actor && inventory.owner == peerIdentity_ &&
		inventory.sessionEpoch == sessionEpoch_ && inventory.worldGeneration == acceptedState_.worldGeneration &&
		inventory.baselineId == acceptedBaselineId_ && inventory.inventoryRevision != 0
		? &inventory : nullptr;
}

FullEngineCoopClientResult FullEngineCoopClient::receiveDelta(
	const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_)
		return FullEngineCoopClientResult::InvalidState;
	if (resyncPending()) return FullEngineCoopClientResult::Success;
	if (state_ != FullEngineCoopClientState::Active &&
		state_ != FullEngineCoopClientState::Retiring)
		return state_ == FullEngineCoopClientState::AwaitingBaseline
			? fail(FullEngineCoopClientResult::InvalidMessage)
			: FullEngineCoopClientResult::InvalidState;
	if (bytes == nullptr || size > configuration_.maximumInboundWireBytes ||
		size > MaximumCoopTacticalDeltaWireSize)
		return requestResync(CoopTacticalResyncReason::InvalidEnvelope);

	CoopTacticalDelta delta;
	const CoopTacticalCodecResult decoded = DecodeCoopTacticalDelta(
		bytes, size, delta);
	if (decoded != CoopTacticalCodecResult::Success)
		return decoded == CoopTacticalCodecResult::AllocationFailure
			? fail(FullEngineCoopClientResult::AllocationFailure)
			: requestResync(decoded == CoopTacticalCodecResult::ChecksumMismatch
				? CoopTacticalResyncReason::PayloadChecksumMismatch
				: CoopTacticalResyncReason::InvalidEnvelope);
	if (!hasAcceptedState_ || delta.state.sessionEpoch != sessionEpoch_ ||
		delta.state.worldGeneration != acceptedState_.worldGeneration ||
		delta.baseRevision != acceptedState_.revision ||
		delta.state.revision <= acceptedState_.revision ||
		delta.state.turnSerial < acceptedState_.turnSerial ||
		!DeltaTurnEdgeValid(delta.delta,
			acceptedState_.turnSerial, delta.state.turnSerial))
		return requestResync(CoopTacticalResyncReason::StateMismatch);
	if (lastDeltaId_ != 0 &&
		(lastDeltaId_ == (std::numeric_limits<std::uint64_t>::max)() ||
			delta.deltaId != lastDeltaId_ + 1))
		return requestResync(CoopTacticalResyncReason::DeltaSequenceGap);

	replicaApplying_ = true;
	const FullEngineCoopReplicaApplyResult applied =
		replica_.applyDelta(delta);
	replicaApplying_ = false;
	if (applied !=
		FullEngineCoopReplicaApplyResult::Committed)
		return requestResync(CoopTacticalResyncReason::ReplicaRejected);

	acceptedState_ = delta.state;
	lastDeltaId_ = delta.deltaId;
	lastPayloadChecksum_ = delta.payloadChecksum;
	CoopTacticalDeltaAck acknowledgement;
	acknowledgement.state = delta.state;
	acknowledgement.peerIdentity = peerIdentity_;
	acknowledgement.deltaId = delta.deltaId;
	acknowledgement.payloadChecksum = delta.payloadChecksum;
	CoopTacticalDeltaAckBytes encoded{};
	if (EncodeCoopTacticalDeltaAck(acknowledgement, encoded) !=
		CoopTacticalCodecResult::Success)
		return fail(FullEngineCoopClientResult::InvalidMessage);
	if (!sendFrame(CoopTacticalDeltaAckMessageName,
		encoded.data(), encoded.size()))
		return fail(FullEngineCoopClientResult::WireFailure);

	lastResult_ = FullEngineCoopClientResult::Success;
	// The ack goes first, so the authority has this view before the retry.
	return sendRetryIfCaughtUp();
}

FullEngineCoopClientResult FullEngineCoopClient::receiveIntentReceipt(
	const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_)
		return FullEngineCoopClientResult::InvalidState;
	if (resyncPending()) return FullEngineCoopClientResult::Success;
	if (state_ != FullEngineCoopClientState::Active &&
		state_ != FullEngineCoopClientState::Retiring)
		return FullEngineCoopClientResult::InvalidState;
	if (bytes == nullptr || size > configuration_.maximumInboundWireBytes ||
		size != CoopTacticalIntentReceiptWireSize)
		return fail(FullEngineCoopClientResult::InvalidMessage);

	CoopTacticalIntentReceipt receipt;
	const CoopTacticalCodecResult decoded = DecodeCoopTacticalIntentReceipt(
		bytes, size, receipt);
	if (decoded != CoopTacticalCodecResult::Success)
		return decoded == CoopTacticalCodecResult::AllocationFailure
			? fail(FullEngineCoopClientResult::AllocationFailure)
			: fail(FullEngineCoopClientResult::InvalidMessage);
	CoopTacticalIntentReceiptBytes receiptBytes{};
	std::copy(bytes, bytes + size, receiptBytes.begin());
	if (receipt.peerIdentity != peerIdentity_ ||
		receipt.state.sessionEpoch != sessionEpoch_ ||
		!ReceiptCursorValid(receipt))
		return fail(FullEngineCoopClientResult::InvalidMessage);
	if (!hasAcceptedState_ ||
		!ReceiptStateNotFuture(receipt.state, acceptedState_))
		return requestResync(CoopTacticalResyncReason::StateMismatch);

	const bool reportsSequenceMismatch =
		ReportsInvalidCommandSequence(receipt);
	const bool reportsSequenceExhausted =
		ReportsInboxSequenceExhausted(receipt);
	const bool matchesOutstanding = outstandingCommandId_ != 0 &&
		receipt.commandId == outstandingCommandId_ &&
		(reportsSequenceMismatch || reportsSequenceExhausted ||
			receipt.nextExpectedCommandId ==
				outstandingNextExpectedCommandId_);
	const bool alreadyConsumed = CursorAlreadyConsumed(
		receipt.commandId, receipt.nextExpectedCommandId,
		nextExpectedCommandId_);
	if (!matchesOutstanding && !alreadyConsumed)
		return fail(FullEngineCoopClientResult::InvalidMessage);
	if (matchesOutstanding &&
		receipt.state.worldGeneration != acceptedState_.worldGeneration)
		return requestResync(CoopTacticalResyncReason::StateMismatch);
	if (matchesOutstanding && reportsSequenceMismatch)
		return requestResync(CoopTacticalResyncReason::StateMismatch);
	if (!acceptReceiptHistory(receipt, receiptBytes))
		return fail(FullEngineCoopClientResult::InvalidMessage);
	// "State catching up; retry": the same command again, so this is not the
	// order's answer yet.
	const bool sendAgain = matchesOutstanding && retryBudget_ != 0 &&
		receipt.status == CoopTacticalIntentReceiptStatus::Rejected &&
		receipt.reason == CoopTacticalIntentReceiptReason::NotBaselineReady;
	if (!sendAgain) showReceipt(receipt, matchesOutstanding);
	if (receipt.reason ==
		CoopTacticalIntentReceiptReason::AuthoritySequenceExhausted)
	{
		// This terminal result is consuming, so retain its exact cursor and
		// diagnostic receipt, but the active authority cannot ever accept
		// another command. Close instead of unlocking into endless rejections.
		if (matchesOutstanding)
			nextExpectedCommandId_ = receipt.nextExpectedCommandId;
		return fail(FullEngineCoopClientResult::SequenceExhausted);
	}
	if (!matchesOutstanding)
	{
		lastResult_ = FullEngineCoopClientResult::Success;
		return lastResult_;
	}

	if (receipt.status == CoopTacticalIntentReceiptStatus::Queued)
	{
		lastResult_ = FullEngineCoopClientResult::Success;
		return lastResult_;
	}
	nextExpectedCommandId_ = receipt.nextExpectedCommandId;
	outstandingCommandId_ = 0;
	outstandingNextExpectedCommandId_ = 0;
	lastResult_ = FullEngineCoopClientResult::Success;
	// Once this view has reached the refusal, at the latest right after the
	// next delta's ack.
	if (sendAgain)
	{
		--retryBudget_;
		retryPending_ = true;
		retryRefusal_ = receipt;
		return sendRetryIfCaughtUp();
	}
	return lastResult_;
}

void FullEngineCoopClient::showReceipt(
	const CoopTacticalIntentReceipt& receipt, bool answersOrder) noexcept
{
	// A repeat of one of the order's own receipts: its answer is shown, or
	// still to come.
	if (!answersOrder && orderCommandId_ != 0 && receipt.commandId >= orderCommandId_) return;
	lastIntentReceipt_ = receipt;
	hasLastIntentReceipt_ = true;
	if (!answersOrder || receipt.commandId == orderCommandId_) return;
	lastIntentReceipt_.commandId = orderCommandId_;
	if (receipt.nextExpectedCommandId == CommandAfter(receipt.commandId))
		lastIntentReceipt_.nextExpectedCommandId = CommandAfter(orderCommandId_);
}

void FullEngineCoopClient::endRetry() noexcept
{
	if (!retryPending_) return;
	retryPending_ = false;
	showReceipt(retryRefusal_, true);
}

FullEngineCoopClientResult FullEngineCoopClient::sendRetryIfCaughtUp() noexcept
{
	if (!retryPending_) return FullEngineCoopClientResult::Success;
	if (!hasAcceptedState_ || state_ != FullEngineCoopClientState::Active ||
		acceptedState_.sessionEpoch != retryRefusal_.state.sessionEpoch ||
		acceptedState_.worldGeneration != retryRefusal_.state.worldGeneration ||
		// The turn went on meanwhile: the order was not meant for the next one.
		acceptedState_.turnSerial != retryRefusal_.state.turnSerial)
	{
		endRetry();
		return FullEngineCoopClientResult::Success;
	}
	if (acceptedState_.revision < retryRefusal_.state.revision) return FullEngineCoopClientResult::Success;
	const FullEngineCoopClientResult sent = sendIntentNow(lastIntentActor_, lastIntentPayload_);
	if (sent == FullEngineCoopClientResult::Success)
	{
		retryPending_ = false;
		return sent;
	}
	// Only a broken wire or memory fails the client; after any other refusal
	// here (the actor no longer assigned, say) the authority's stands.
	if (state_ == FullEngineCoopClientState::Failed) return sent;
	endRetry();
	return FullEngineCoopClientResult::Success;
}

FullEngineCoopClientResult FullEngineCoopClient::sendIntent(
	TacticalEntityId actor,
	const TacticalIntentPayload& payload) noexcept
{
	if (retryPending_) return FullEngineCoopClientResult::IntentOutstanding;
	const FullEngineCoopClientResult sent = sendIntentNow(actor, payload);
	if (sent == FullEngineCoopClientResult::Success)
	{
		// A lost order's number is used again; its refusal is not this one's answer.
		if (hasLastIntentReceipt_ && lastIntentReceipt_.commandId == outstandingCommandId_)
		{
			lastIntentReceipt_ = CoopTacticalIntentReceipt{};
			hasLastIntentReceipt_ = false;
		}
		orderCommandId_ = outstandingCommandId_;
		orderWorldGeneration_ = acceptedState_.worldGeneration;
		retryBudget_ = MaximumBaselineRetries;
	}
	return sent;
}

FullEngineCoopClientResult FullEngineCoopClient::sendIntentNow(
	TacticalEntityId actor,
	const TacticalIntentPayload& payload) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_)
		return FullEngineCoopClientResult::InvalidState;
	if (state_ != FullEngineCoopClientState::Active ||
		!hasAcceptedState_)
		return FullEngineCoopClientResult::InvalidState;
	if (outstandingCommandId_ != 0)
		return FullEngineCoopClientResult::IntentOutstanding;
	if (nextExpectedCommandId_ == 0)
		return FullEngineCoopClientResult::SequenceExhausted;
	if (!isActorAssigned(actor))
		return FullEngineCoopClientResult::ActorNotAssigned;

	TacticalIntent intent;
	intent.protocolVersion = TacticalIntentWireVersion;
	intent.sessionEpoch = sessionEpoch_;
	intent.claimedPeerIdentity = peerIdentity_;
	intent.commandId = nextExpectedCommandId_;
	intent.worldGeneration = acceptedState_.worldGeneration;
	intent.baseRevision = acceptedState_.revision;
	intent.turnSerial = acceptedState_.turnSerial;
	intent.actor = actor;
	intent.payload = payload;
	if (!IsStructurallyValidTacticalIntent(intent))
		return FullEngineCoopClientResult::InvalidIntent;

	std::vector<std::uint8_t> encoded;
	const TacticalIntentCodecResult result =
		EncodeTacticalIntent(intent, encoded);
	if (result == TacticalIntentCodecResult::AllocationFailure)
		return fail(FullEngineCoopClientResult::AllocationFailure);
	if (result != TacticalIntentCodecResult::Success ||
		encoded.empty() || encoded.size() > MaximumTacticalIntentWireSize)
		return FullEngineCoopClientResult::InvalidIntent;
	if (!sendFrame(CoopTacticalIntentMessageName,
		encoded.data(), encoded.size()))
		return fail(FullEngineCoopClientResult::WireFailure);

	outstandingCommandId_ = intent.commandId;
	outstandingNextExpectedCommandId_ = CommandAfter(intent.commandId);
	lastIntentActor_ = actor;
	lastIntentPayload_ = payload;
	lastResult_ = FullEngineCoopClientResult::Success;
	return lastResult_;
}

FullEngineCoopClientResult
FullEngineCoopClient::requestSelfRetirement() noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_)
		return FullEngineCoopClientResult::InvalidState;
	if ((state_ != FullEngineCoopClientState::AwaitingBaseline &&
		 state_ != FullEngineCoopClientState::Active) ||
		!hasReconnectCredential() || sessionEpoch_ == 0 ||
		outstandingCommandId_ != 0 || campaignTimePending() || campaignActionPending() || campaignHirePending() || selfRetirementAwaitingOutcome_ ||
		nextSelfRetirementRequestId_ == 0)
		return FullEngineCoopClientResult::InvalidState;

	AdmissionSelfRetirementRequest request;
	request.protocolVersion = configuration_.protocolVersion;
	request.sessionEpoch = sessionEpoch_;
	request.requestId = nextSelfRetirementRequestId_;
	AdmissionSelfRetirementRequestBytes encoded{};
	if (!EncodeAdmissionSelfRetirementRequest(request, encoded))
		return fail(FullEngineCoopClientResult::InvalidMessage);

	// Publish the exact RAM-retained intent before touching the transport. If the
	// enqueue or connection fails, the same process replays this request ID after
	// its next admission ACK. A new process intentionally has no such marker.
	selfRetirementResumeState_ = state_;
	selfRetirementRequestId_ = request.requestId;
	selfRetirementAwaitingOutcome_ = true;
	nextSelfRetirementRequestId_ = request.requestId ==
		(std::numeric_limits<std::uint64_t>::max)()
		? 0 : request.requestId + 1;
	state_ = FullEngineCoopClientState::Retiring;
	if (!sendFrame(CoopAdmissionSelfRetirementRequestMessageName,
		encoded.data(), encoded.size()))
	{
		clearReplicaState();
		state_ = FullEngineCoopClientState::Disconnected;
		lastResult_ = FullEngineCoopClientResult::WireFailure;
		closeWire();
		return lastResult_;
	}
	lastResult_ = FullEngineCoopClientResult::Success;
	return lastResult_;
}

FullEngineCoopClientResult
FullEngineCoopClient::receiveSelfRetirementResult(
	const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_)
		return FullEngineCoopClientResult::InvalidState;
	if (state_ != FullEngineCoopClientState::Retiring)
		return FullEngineCoopClientResult::InvalidState;
	if (bytes == nullptr || size > configuration_.maximumInboundWireBytes ||
		size != AdmissionSelfRetirementResultWireSize)
		return fail(FullEngineCoopClientResult::InvalidMessage);

	AdmissionSelfRetirementResult result;
	if (DecodeAdmissionSelfRetirementResult(bytes, size, result) !=
			DecodeResult::Ok ||
		result.protocolVersion != configuration_.protocolVersion ||
		result.sessionEpoch != sessionEpoch_ ||
		result.requestId != selfRetirementRequestId_ ||
		result.peerIdentity != peerIdentity_)
		return fail(FullEngineCoopClientResult::InvalidMessage);
	if (result.result == AdmissionSelfRetirementResultCode::
		TombstoneCapacityReached)
	{
		state_ = selfRetirementResumeState_;
		selfRetirementResumeState_ = FullEngineCoopClientState::Disconnected;
		selfRetirementRequestId_ = 0;
		selfRetirementAwaitingOutcome_ = false;
		lastResult_ = FullEngineCoopClientResult::SelfRetirementRejected;
		return lastResult_;
	}
	if (result.result !=
		AdmissionSelfRetirementResultCode::CredentialRetired)
		return fail(FullEngineCoopClientResult::InvalidMessage);
	return retireCredential();
}

bool FullEngineCoopClient::isActorAssigned(
	TacticalEntityId actor) const noexcept
{
	return std::binary_search(assignedActors_.begin(),
		assignedActors_.begin() + assignedActorCount_, actor);
}

FullEngineCoopClientResult FullEngineCoopClient::fail(
	FullEngineCoopClientResult result) noexcept
{
	campaignStatus_ = {}; lastArrivalDecision_ = lastSurrenderOffer_ = lastBattleNotice_ = lastMeanwhile_ = 0;
	campaignGroups_ = {}; campaignTeam_ = {}; campaignMap_ = {}; campaignKnowledge_ = {};
	campaignEconomy_ = {}; campaignAimQuotes_ = {}; conversation_ = {}; messageLog_ = {};
	if (exitGrids_) ResetCoopExitGrids(*exitGrids_);
	revealedRooms_ = {}; lamps_ = {};
	book_.disconnected();
	pendingTacticalPreview_ = {}; tacticalPreview_ = {};
	pendingTravelPreview_ = {}; travelPreview_ = {};
	pendingCampaignHire_ = {}; lastCampaignHireResult_ = {}; pendingCampaignHireQuotedTotal_ = 0;
	pendingCampaignAction_ = {}; lastCampaignActionResult_ = {};
	pendingCampaignTime_ = {}; lastCampaignTimeResult_ = {};
	clearReplicaState();
	state_ = FullEngineCoopClientState::Failed;
	lastResult_ = result;
	closeWire();
	return result;
}

bool FullEngineCoopClient::resyncPending() const noexcept
{
	return state_ == FullEngineCoopClientState::ResyncRequired ||
		(state_ == FullEngineCoopClientState::Retiring &&
		 selfRetirementResumeState_ ==
			FullEngineCoopClientState::ResyncRequired);
}

FullEngineCoopClientResult FullEngineCoopClient::requestResync(
	CoopTacticalResyncReason reason, bool retry) noexcept
{
	ownerInventories_ = {};
	if (!hasAcceptedState_ || acceptedBaselineId_ == 0 ||
		!IsKnownCoopTacticalResyncReason(reason))
		return fail(FullEngineCoopClientResult::InvalidMessage);
	if (resyncPending() && !retry)
		return FullEngineCoopClientResult::ResyncRequired;
	if (resyncAttempts_ >= MaximumResyncAttempts ||
		nextResyncRequestId_ == 0)
		return fail(FullEngineCoopClientResult::ResyncRequired);

	CoopTacticalResyncRequest request;
	request.acceptedState = acceptedState_;
	request.requestId = nextResyncRequestId_;
	request.acceptedBaselineId = acceptedBaselineId_;
	request.lastAppliedDeltaId = lastDeltaId_;
	request.lastPayloadChecksum = lastPayloadChecksum_;
	request.reason = reason;
	request.nextExpectedCommandId = nextExpectedCommandId_;
	CoopTacticalResyncRequestBytes encoded{};
	if (EncodeCoopTacticalResyncRequest(request, encoded) !=
		CoopTacticalCodecResult::Success)
		return fail(FullEngineCoopClientResult::InvalidMessage);
	if (!sendFrame(CoopTacticalResyncRequestMessageName,
		encoded.data(), encoded.size()))
		return fail(FullEngineCoopClientResult::WireFailure);
	++resyncAttempts_;
	nextResyncRequestId_ = nextResyncRequestId_ ==
		(std::numeric_limits<std::uint64_t>::max)()
		? 0 : nextResyncRequestId_ + 1;
	if (state_ == FullEngineCoopClientState::Retiring)
		selfRetirementResumeState_ =
			FullEngineCoopClientState::ResyncRequired;
	else
		state_ = FullEngineCoopClientState::ResyncRequired;
	lastResult_ = FullEngineCoopClientResult::ResyncRequired;
	return lastResult_;
}

FullEngineCoopClientResult FullEngineCoopClient::retireCredential() noexcept
{
	if (!hasReconnectCredential())
		return fail(FullEngineCoopClientResult::InvalidMessage);
	if (credentialStore_ != nullptr)
	{
		AdmissionAck credential;
		credential.protocolVersion = configuration_.protocolVersion;
		credential.sessionEpoch = sessionEpoch_;
		credential.peerIdentity = peerIdentity_;
		credential.reconnectToken = reconnectToken_;
		credentialStoreCalling_ = true;
		const bool retired = credentialStore_->retireReconnectCredential(
			credential);
		credentialStoreCalling_ = false;
		if (!retired)
			return fail(
				FullEngineCoopClientResult::CredentialStorageFailure);
	}
	else if (configuration_.durableReconnectCredentialRequired)
	{
		return fail(FullEngineCoopClientResult::CredentialStorageFailure);
	}
	clearCredentials();
	clearReplicaState();
	credentialAbandonPending_ = false;
	selfRetirementAwaitingOutcome_ = false;
	selfRetirementRequestId_ = 0;
	selfRetirementResumeState_ = FullEngineCoopClientState::Disconnected;
	state_ = FullEngineCoopClientState::Retired;
	lastResult_ = FullEngineCoopClientResult::CredentialRetired;
	closeWire();
	return lastResult_;
}

bool FullEngineCoopClient::sendFrame(const char* messageName,
	const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (wireCalling_ || messageName == nullptr || bytes == nullptr || size == 0)
		return false;
	wireCalling_ = true;
	const bool sent = wire_.send(messageName, bytes, size);
	wireCalling_ = false;
	return sent;
}

void FullEngineCoopClient::closeWire() noexcept
{
	if (wireCalling_) return;
	wireCalling_ = true;
	wire_.close();
	wireCalling_ = false;
}

void FullEngineCoopClient::clearCredentials() noexcept
{
	campaignStatus_ = {}; lastArrivalDecision_ = lastSurrenderOffer_ = lastBattleNotice_ = lastMeanwhile_ = 0;
	campaignGroups_ = {}; campaignTeam_ = {}; campaignMap_ = {}; campaignKnowledge_ = {};
	campaignEconomy_ = {}; campaignAimQuotes_ = {}; conversation_ = {}; messageLog_ = {};
	if (exitGrids_) ResetCoopExitGrids(*exitGrids_);
	revealedRooms_ = {}; lamps_ = {};
	book_.disconnected();
	pendingTacticalPreview_ = {}; tacticalPreview_ = {};
	pendingTravelPreview_ = {}; travelPreview_ = {};
	pendingCampaignHire_ = {}; lastCampaignHireResult_ = {}; pendingCampaignHireQuotedTotal_ = 0;
	pendingCampaignAction_ = {}; lastCampaignActionResult_ = {};
	pendingCampaignTime_ = {}; lastCampaignTimeResult_ = {};
	peerIdentity_.fill(0);
	reconnectToken_.fill(0);
	nextExpectedCommandId_ = 1;
	clearReceiptHistory();
}

bool FullEngineCoopClient::acceptReceiptHistory(
	const CoopTacticalIntentReceipt& receipt,
	const CoopTacticalIntentReceiptBytes& bytes) noexcept
{
	for (std::size_t offset = 0; offset < receiptHistoryCount_; ++offset)
	{
		ReceiptHistoryEntry& existing = receiptHistory_[
			(receiptHistoryHead_ + offset) % receiptHistory_.size()];
		if (existing.commandId != receipt.commandId) continue;
		if (existing.bytes == bytes) return true;
		if (existing.status != CoopTacticalIntentReceiptStatus::Queued ||
			receipt.status == CoopTacticalIntentReceiptStatus::Queued)
			return false;
		existing.status = receipt.status;
		existing.bytes = bytes;
		return true;
	}

	std::size_t insertion = receiptHistoryCount_;
	if (receiptHistoryCount_ == receiptHistory_.size())
	{
		receiptHistoryHead_ =
			(receiptHistoryHead_ + 1) % receiptHistory_.size();
		--receiptHistoryCount_;
		insertion = receiptHistoryCount_;
	}
	ReceiptHistoryEntry& accepted = receiptHistory_[
		(receiptHistoryHead_ + insertion) % receiptHistory_.size()];
	accepted.commandId = receipt.commandId;
	accepted.status = receipt.status;
	accepted.bytes = bytes;
	++receiptHistoryCount_;
	return true;
}

void FullEngineCoopClient::clearReceiptHistory() noexcept
{
	receiptHistory_ = {};
	receiptHistoryHead_ = 0;
	receiptHistoryCount_ = 0;
	lastIntentReceipt_ = CoopTacticalIntentReceipt{};
	hasLastIntentReceipt_ = false;
}

void FullEngineCoopClient::clearReplicaState() noexcept
{
	// An order under way whose end this connection will not hear of: the next
	// picture shows what became of it. Its late answer is still recognised.
	if (hasLastIntentReceipt_ && lastIntentReceipt_.status == CoopTacticalIntentReceiptStatus::Queued)
	{
		lastIntentReceipt_ = CoopTacticalIntentReceipt{};
		hasLastIntentReceipt_ = false;
	}
	ownerInventories_ = {};
	acceptedState_ = CoopTacticalStateIdentity{};
	hasAcceptedState_ = false;
	assignedActors_ = {};
	assignedActorCount_ = 0;
	outstandingCommandId_ = 0;
	outstandingNextExpectedCommandId_ = 0;
	orderCommandId_ = 0;
	retryPending_ = false;
	lastDeltaId_ = 0;
	acceptedBaselineId_ = 0;
	acceptedDimensions_ = {};
	lastPayloadChecksum_ = 0;
	resyncAttempts_ = 0;
}

void FullEngineCoopClient::clearConnectionState() noexcept
{
	campaignStatus_ = {}; lastArrivalDecision_ = lastSurrenderOffer_ = lastBattleNotice_ = lastMeanwhile_ = 0;
	campaignGroups_ = {}; campaignTeam_ = {}; campaignMap_ = {}; campaignKnowledge_ = {};
	campaignEconomy_ = {}; campaignAimQuotes_ = {}; conversation_ = {}; messageLog_ = {};
	if (exitGrids_) ResetCoopExitGrids(*exitGrids_);
	revealedRooms_ = {}; lamps_ = {};
	book_.disconnected();
	pendingTacticalPreview_ = {}; tacticalPreview_ = {};
	pendingTravelPreview_ = {}; travelPreview_ = {};
	pendingCampaignHire_ = {}; lastCampaignHireResult_ = {}; pendingCampaignHireQuotedTotal_ = 0;
	// A lost campaign, hire or time request has an unknown outcome. Observe fresh server state on
	// reconnect; never replay a resume (unlike deliberate permanent retirement).
	// The next request's number goes on counting: a new refusal after a save is
	// not one the player has already been told about.
	pendingCampaignAction_ = {}; lastCampaignActionResult_ = {};
	pendingCampaignTime_ = {}; lastCampaignTimeResult_ = {};
	clearReplicaState();
	nextResyncRequestId_ = 1;
	credentialAbandonPending_ = false;
	lastAdmissionRejectReason_ = AdmissionRejectReason::None;
}

const CoopCampaignStatus* FullEngineCoopClient::campaignStatus() const noexcept
{
	return campaignStatus_.sessionEpoch == sessionEpoch_ && campaignStatus_.revision &&
		(state_ == FullEngineCoopClientState::AwaitingBaseline ||
		 state_ == FullEngineCoopClientState::Active || state_ == FullEngineCoopClientState::ResyncRequired)
		? &campaignStatus_ : nullptr;
}

FullEngineCoopClientResult FullEngineCoopClient::receiveCampaignStatus(
	const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_)
		return FullEngineCoopClientResult::InvalidState;
	if (state_ != FullEngineCoopClientState::AwaitingBaseline && state_ != FullEngineCoopClientState::Active &&
		state_ != FullEngineCoopClientState::ResyncRequired && state_ != FullEngineCoopClientState::Retiring)
		return FullEngineCoopClientResult::InvalidState;
	CoopCampaignStatus candidate;
	if (!DecodeCoopCampaignStatus(bytes, size, candidate) || candidate.sessionEpoch != sessionEpoch_ ||
		(candidate.timeLeader == peerIdentity_ && !candidate.timeLeaderReady) ||
		(candidate.readyPeers == 0) ||
		!ValidCoopCampaignArrivalReplacement(campaignStatus_.arrival, candidate.arrival, lastArrivalDecision_) ||
		(candidate.surrenderOffer && candidate.surrenderOffer != campaignStatus_.surrenderOffer &&
		 candidate.surrenderOffer <= lastSurrenderOffer_) ||
		!ValidCoopCampaignBattleNoticeReplacement(campaignStatus_.battleNotice, candidate.battleNotice, lastBattleNotice_) ||
		!ValidCoopCampaignMeanwhileReplacement(campaignStatus_.meanwhile, candidate.meanwhile, lastMeanwhile_))
		return fail(FullEngineCoopClientResult::InvalidMessage);
	if (campaignStatus_.revision &&
		(candidate.revision < campaignStatus_.revision || candidate.worldSeconds < campaignStatus_.worldSeconds ||
		 candidate.timeControlRevision < campaignStatus_.timeControlRevision ||
		 (candidate.timeControlRevision == campaignStatus_.timeControlRevision && !SameCoopCampaignTimeState(candidate, campaignStatus_)) ||
		 candidate.leadershipRevision < campaignStatus_.leadershipRevision ||
		 (candidate.leadershipRevision == campaignStatus_.leadershipRevision && candidate.timeLeader != campaignStatus_.timeLeader) ||
		 (candidate.revision == campaignStatus_.revision && !SameCoopCampaignStatus(candidate, campaignStatus_))))
		return fail(FullEngineCoopClientResult::InvalidMessage);
	campaignStatus_ = candidate;
	lastArrivalDecision_ = std::max(lastArrivalDecision_, candidate.arrival.decision);
	lastSurrenderOffer_ = std::max(lastSurrenderOffer_, candidate.surrenderOffer);
	lastBattleNotice_ = std::max(lastBattleNotice_, candidate.battleNotice.id);
	lastMeanwhile_ = std::max(lastMeanwhile_, candidate.meanwhile.id);
	return FullEngineCoopClientResult::Success;
}

const CoopCampaignGroups* FullEngineCoopClient::campaignGroups() const noexcept
{
	return campaignGroups_.sessionEpoch == sessionEpoch_ && campaignGroups_.revision &&
		(state_ == FullEngineCoopClientState::AwaitingBaseline || state_ == FullEngineCoopClientState::Active ||
		 state_ == FullEngineCoopClientState::ResyncRequired) ? &campaignGroups_ : nullptr;
}

FullEngineCoopClientResult FullEngineCoopClient::receiveCampaignGroups(const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_ ||
		(state_ != FullEngineCoopClientState::AwaitingBaseline && state_ != FullEngineCoopClientState::Active &&
		 state_ != FullEngineCoopClientState::ResyncRequired && state_ != FullEngineCoopClientState::Retiring))
		return FullEngineCoopClientResult::InvalidState;
	CoopCampaignGroups candidate;
	if (!DecodeCoopCampaignGroups(bytes, size, candidate) || candidate.sessionEpoch != sessionEpoch_ ||
		(candidate.revision < campaignGroups_.revision) ||
		(candidate.revision == campaignGroups_.revision && !SameCoopCampaignGroups(candidate, campaignGroups_)))
		return fail(FullEngineCoopClientResult::InvalidMessage);
	campaignGroups_ = candidate;
	return FullEngineCoopClientResult::Success;
}

const CoopCampaignTeam* FullEngineCoopClient::campaignTeam() const noexcept
{
	return campaignTeam_.sessionEpoch == sessionEpoch_ && campaignTeam_.revision &&
		(state_ == FullEngineCoopClientState::AwaitingBaseline || state_ == FullEngineCoopClientState::Active ||
		 state_ == FullEngineCoopClientState::ResyncRequired) ? &campaignTeam_ : nullptr;
}

FullEngineCoopClientResult FullEngineCoopClient::receiveCampaignTeam(const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_ ||
		(state_ != FullEngineCoopClientState::AwaitingBaseline && state_ != FullEngineCoopClientState::Active &&
		 state_ != FullEngineCoopClientState::ResyncRequired && state_ != FullEngineCoopClientState::Retiring))
		return FullEngineCoopClientResult::InvalidState;
	CoopCampaignTeam candidate;
	// Revisions only move forward; an equal revision must carry an equal team.
	if (!DecodeCoopCampaignTeam(bytes, size, candidate) || candidate.sessionEpoch != sessionEpoch_ ||
		(campaignTeam_.sessionEpoch == sessionEpoch_ && (candidate.revision < campaignTeam_.revision ||
		 (candidate.revision == campaignTeam_.revision && !SameCoopCampaignTeamContent(candidate, campaignTeam_)))))
		return fail(FullEngineCoopClientResult::InvalidMessage);
	campaignTeam_ = candidate;
	return FullEngineCoopClientResult::Success;
}

const CoopCampaignMap* FullEngineCoopClient::campaignMap() const noexcept
{
	return campaignMap_.sessionEpoch == sessionEpoch_ && campaignMap_.revision &&
		(state_ == FullEngineCoopClientState::AwaitingBaseline || state_ == FullEngineCoopClientState::Active ||
		 state_ == FullEngineCoopClientState::ResyncRequired) ? &campaignMap_ : nullptr;
}

FullEngineCoopClientResult FullEngineCoopClient::receiveCampaignMap(const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_ ||
		(state_ != FullEngineCoopClientState::AwaitingBaseline && state_ != FullEngineCoopClientState::Active &&
		 state_ != FullEngineCoopClientState::ResyncRequired && state_ != FullEngineCoopClientState::Retiring))
		return FullEngineCoopClientResult::InvalidState;
	CoopCampaignMap candidate;
	// Revisions only move forward; an equal revision must carry an equal map.
	if (!DecodeCoopCampaignMap(bytes, size, candidate) || candidate.sessionEpoch != sessionEpoch_ ||
		(campaignMap_.sessionEpoch == sessionEpoch_ && (candidate.revision < campaignMap_.revision ||
		 (candidate.revision == campaignMap_.revision && !SameCoopCampaignMapContent(candidate, campaignMap_)))))
		return fail(FullEngineCoopClientResult::InvalidMessage);
	campaignMap_ = candidate;
	return FullEngineCoopClientResult::Success;
}

const CoopCampaignKnowledge* FullEngineCoopClient::campaignKnowledge() const noexcept
{
	return campaignKnowledge_.sessionEpoch == sessionEpoch_ && campaignKnowledge_.revision &&
		(state_ == FullEngineCoopClientState::AwaitingBaseline || state_ == FullEngineCoopClientState::Active ||
		 state_ == FullEngineCoopClientState::ResyncRequired) ? &campaignKnowledge_ : nullptr;
}

FullEngineCoopClientResult FullEngineCoopClient::receiveCampaignKnowledge(const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_ ||
		(state_ != FullEngineCoopClientState::AwaitingBaseline && state_ != FullEngineCoopClientState::Active &&
		 state_ != FullEngineCoopClientState::ResyncRequired && state_ != FullEngineCoopClientState::Retiring))
		return FullEngineCoopClientResult::InvalidState;
	CoopCampaignKnowledge candidate;
	// Revisions only move forward; an equal revision must carry equal knowledge.
	if (!DecodeCoopCampaignKnowledge(bytes, size, candidate) || candidate.sessionEpoch != sessionEpoch_ ||
		(campaignKnowledge_.sessionEpoch == sessionEpoch_ && (candidate.revision < campaignKnowledge_.revision ||
		 (candidate.revision == campaignKnowledge_.revision && !SameCoopCampaignKnowledgeContent(candidate, campaignKnowledge_)))))
		return fail(FullEngineCoopClientResult::InvalidMessage);
	campaignKnowledge_ = candidate;
	return FullEngineCoopClientResult::Success;
}

const CoopCampaignEconomy* FullEngineCoopClient::campaignEconomy() const noexcept
{
	return campaignEconomy_.sessionEpoch == sessionEpoch_ && campaignEconomy_.revision &&
		(state_ == FullEngineCoopClientState::AwaitingBaseline || state_ == FullEngineCoopClientState::Active ||
		 state_ == FullEngineCoopClientState::ResyncRequired) ? &campaignEconomy_ : nullptr;
}

const CoopCampaignAimQuotes* FullEngineCoopClient::campaignAimQuotes() const noexcept
{
	return campaignEconomy() && campaignAimQuotes_.sessionEpoch == sessionEpoch_ && campaignAimQuotes_.revision &&
		campaignAimQuotes_.economyRevision == campaignEconomy_.revision ? &campaignAimQuotes_ : nullptr;
}

FullEngineCoopClientResult FullEngineCoopClient::receiveCampaignEconomy(const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_ ||
		(state_ != FullEngineCoopClientState::AwaitingBaseline && state_ != FullEngineCoopClientState::Active &&
		 state_ != FullEngineCoopClientState::ResyncRequired && state_ != FullEngineCoopClientState::Retiring))
		return FullEngineCoopClientResult::InvalidState;
	CoopCampaignEconomy candidate;
	if (!DecodeCoopCampaignEconomy(bytes, size, candidate) || candidate.sessionEpoch != sessionEpoch_ ||
		candidate.revision < campaignEconomy_.revision ||
		(candidate.revision == campaignEconomy_.revision && !SameCoopCampaignEconomy(candidate, campaignEconomy_)))
		return fail(FullEngineCoopClientResult::InvalidMessage);
	campaignEconomy_ = candidate;
	return FullEngineCoopClientResult::Success;
}

FullEngineCoopClientResult FullEngineCoopClient::receiveCampaignAimQuotes(const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_ ||
		(state_ != FullEngineCoopClientState::AwaitingBaseline && state_ != FullEngineCoopClientState::Active &&
		 state_ != FullEngineCoopClientState::ResyncRequired && state_ != FullEngineCoopClientState::Retiring))
		return FullEngineCoopClientResult::InvalidState;
	CoopCampaignAimQuotes candidate;
	if (!DecodeCoopCampaignAimQuotes(bytes, size, candidate) || candidate.sessionEpoch != sessionEpoch_ ||
		campaignEconomy_.sessionEpoch != sessionEpoch_ || candidate.economyRevision != campaignEconomy_.revision ||
		candidate.revision < campaignAimQuotes_.revision || candidate.economyRevision < campaignAimQuotes_.economyRevision ||
		(candidate.revision == campaignAimQuotes_.revision && !SameCoopCampaignAimQuotes(candidate, campaignAimQuotes_)))
		return fail(FullEngineCoopClientResult::InvalidMessage);
	campaignAimQuotes_ = candidate;
	return FullEngineCoopClientResult::Success;
}

const CoopConversation* FullEngineCoopClient::conversation() const noexcept
{
	return conversation_.sessionEpoch == sessionEpoch_ && conversation_.revision ? &conversation_ : nullptr;
}

FullEngineCoopClientResult FullEngineCoopClient::receiveConversation(const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_ ||
		(state_ != FullEngineCoopClientState::AwaitingBaseline && state_ != FullEngineCoopClientState::Active &&
		 state_ != FullEngineCoopClientState::ResyncRequired && state_ != FullEngineCoopClientState::Retiring))
		return FullEngineCoopClientResult::InvalidState;
	CoopConversation candidate;
	// Revisions only move forward; an equal revision must carry equal content.
	if (!DecodeCoopConversation(bytes, size, candidate) || candidate.sessionEpoch != sessionEpoch_ ||
		(conversation_.sessionEpoch == sessionEpoch_ && (candidate.revision < conversation_.revision ||
		 (candidate.revision == conversation_.revision && !SameCoopConversationContent(candidate, conversation_)))))
		return fail(FullEngineCoopClientResult::InvalidMessage);
	conversation_ = candidate;
	return FullEngineCoopClientResult::Success;
}

const CoopMessageLog* FullEngineCoopClient::messageLog() const noexcept
{
	return messageLog_.sessionEpoch == sessionEpoch_ && messageLog_.revision ? &messageLog_ : nullptr;
}

FullEngineCoopClientResult FullEngineCoopClient::receiveMessageLog(const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_ ||
		(state_ != FullEngineCoopClientState::AwaitingBaseline && state_ != FullEngineCoopClientState::Active &&
		 state_ != FullEngineCoopClientState::ResyncRequired && state_ != FullEngineCoopClientState::Retiring))
		return FullEngineCoopClientResult::InvalidState;
	CoopMessageLog candidate;
	// Revisions only move forward; an equal revision must carry equal lines.
	if (!DecodeCoopMessageLog(bytes, size, candidate) || candidate.sessionEpoch != sessionEpoch_ ||
		(messageLog_.sessionEpoch == sessionEpoch_ && (candidate.revision < messageLog_.revision ||
		 (candidate.revision == messageLog_.revision && !SameCoopMessageLogContent(candidate, messageLog_)))))
		return fail(FullEngineCoopClientResult::InvalidMessage);
	messageLog_ = candidate;
	return FullEngineCoopClientResult::Success;
}

const CoopExitGrids* FullEngineCoopClient::exitGrids() const noexcept
{
	return exitGrids_ && exitGrids_->sessionEpoch == sessionEpoch_ && exitGrids_->revision ? exitGrids_.get() : nullptr;
}

FullEngineCoopClientResult FullEngineCoopClient::receiveExitGrids(const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_ ||
		(state_ != FullEngineCoopClientState::AwaitingBaseline && state_ != FullEngineCoopClientState::Active &&
		 state_ != FullEngineCoopClientState::ResyncRequired && state_ != FullEngineCoopClientState::Retiring))
		return FullEngineCoopClientResult::InvalidState;
	if (!exitGrids_) exitGrids_.reset(new (std::nothrow) CoopExitGrids());
	if (!exitGridsScratch_) exitGridsScratch_.reset(new (std::nothrow) CoopExitGrids());
	if (!exitGrids_ || !exitGridsScratch_) return fail(FullEngineCoopClientResult::AllocationFailure);
	CoopExitGrids& candidate = *exitGridsScratch_;
	// Revisions only move forward; an equal revision must carry an equal table.
	if (!DecodeCoopExitGrids(bytes, size, candidate) || candidate.sessionEpoch != sessionEpoch_ ||
		(exitGrids_->sessionEpoch == sessionEpoch_ && (candidate.revision < exitGrids_->revision ||
		 (candidate.revision == exitGrids_->revision && !SameCoopExitGridsContent(candidate, *exitGrids_)))))
		return fail(FullEngineCoopClientResult::InvalidMessage);
	exitGrids_.swap(exitGridsScratch_);
	return FullEngineCoopClientResult::Success;
}

const CoopRevealedRooms* FullEngineCoopClient::revealedRooms() const noexcept
{
	return revealedRooms_.sessionEpoch == sessionEpoch_ && revealedRooms_.revision ? &revealedRooms_ : nullptr;
}

FullEngineCoopClientResult FullEngineCoopClient::receiveRevealedRooms(const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_ ||
		(state_ != FullEngineCoopClientState::AwaitingBaseline && state_ != FullEngineCoopClientState::Active &&
		 state_ != FullEngineCoopClientState::ResyncRequired && state_ != FullEngineCoopClientState::Retiring))
		return FullEngineCoopClientResult::InvalidState;
	CoopRevealedRooms candidate;
	// Revisions only move forward; an equal revision must carry equal rooms.
	if (!DecodeCoopRevealedRooms(bytes, size, candidate) || candidate.sessionEpoch != sessionEpoch_ ||
		(revealedRooms_.sessionEpoch == sessionEpoch_ && (candidate.revision < revealedRooms_.revision ||
		 (candidate.revision == revealedRooms_.revision && !SameCoopRevealedRoomsContent(candidate, revealedRooms_)))))
		return fail(FullEngineCoopClientResult::InvalidMessage);
	revealedRooms_ = candidate;
	return FullEngineCoopClientResult::Success;
}

const CoopLamps* FullEngineCoopClient::lamps() const noexcept
{
	return lamps_.sessionEpoch == sessionEpoch_ && lamps_.revision ? &lamps_ : nullptr;
}

FullEngineCoopClientResult FullEngineCoopClient::receiveLamps(const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_ ||
		(state_ != FullEngineCoopClientState::AwaitingBaseline && state_ != FullEngineCoopClientState::Active &&
		 state_ != FullEngineCoopClientState::ResyncRequired && state_ != FullEngineCoopClientState::Retiring))
		return FullEngineCoopClientResult::InvalidState;
	CoopLamps candidate;
	// Revisions only move forward; an equal revision must carry equal lamps.
	if (!DecodeCoopLamps(bytes, size, candidate) || candidate.sessionEpoch != sessionEpoch_ ||
		(lamps_.sessionEpoch == sessionEpoch_ && (candidate.revision < lamps_.revision ||
		 (candidate.revision == lamps_.revision && !SameCoopLampsContent(candidate, lamps_)))))
		return fail(FullEngineCoopClientResult::InvalidMessage);
	lamps_ = candidate;
	return FullEngineCoopClientResult::Success;
}

FullEngineCoopClientResult FullEngineCoopClient::receiveBookPage(const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_ ||
		(state_ != FullEngineCoopClientState::AwaitingBaseline && state_ != FullEngineCoopClientState::Active &&
		 state_ != FullEngineCoopClientState::ResyncRequired && state_ != FullEngineCoopClientState::Retiring))
		return FullEngineCoopClientResult::InvalidState;
	try
	{
		if (book_.receive(bytes, size, sessionEpoch_)) return FullEngineCoopClientResult::Success;
	}
	catch (...) {}
	return fail(FullEngineCoopClientResult::InvalidMessage);
}

FullEngineCoopClientResult FullEngineCoopClient::sendBookOrder(std::uint16_t kind, std::uint64_t seen,
	const std::vector<std::uint8_t>& bytes) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_ || !campaignStatus())
		return FullEngineCoopClientResult::InvalidState;
	if (book_.pending()) return FullEngineCoopClientResult::IntentOutstanding;
	try
	{
		CoopBookOrder order;
		order.sessionEpoch = sessionEpoch_;
		order.kind = kind; order.seen = seen; order.bytes = bytes;
		if (!book_.prepare(order)) return FullEngineCoopClientResult::InvalidState;
		std::vector<std::uint8_t> wire;
		if (!EncodeCoopBookOrder(order, wire)) return FullEngineCoopClientResult::InvalidIntent;
		if (!sendFrame(CoopBookOrderMessageName, wire.data(), wire.size()))
			return fail(FullEngineCoopClientResult::WireFailure);
		book_.sent(order);
	}
	catch (...) { return FullEngineCoopClientResult::InvalidState; }
	return FullEngineCoopClientResult::Success;
}

bool FullEngineCoopClient::takeBookAnswer(CoopBookAnswer& answer) noexcept
{
	try { return book_.takeAnswer(answer); }
	catch (...) { return false; }
}

FullEngineCoopClientResult FullEngineCoopClient::requestTacticalPreview(CoopTacticalPreviewRequest request) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_ || !sessionEpoch_ ||
		state_ != FullEngineCoopClientState::Active)
		return FullEngineCoopClientResult::InvalidState;
	if (!nextTacticalPreviewRequestId_) return FullEngineCoopClientResult::SequenceExhausted;
	request.sessionEpoch = sessionEpoch_;
	request.requestId = nextTacticalPreviewRequestId_;
	CoopTacticalPreviewRequestBytes bytes;
	if (!EncodeCoopTacticalPreviewRequest(request, bytes)) return FullEngineCoopClientResult::InvalidIntent;
	if (!sendFrame(CoopTacticalPreviewRequestMessageName, bytes.data(), bytes.size()))
		return fail(FullEngineCoopClientResult::WireFailure);
	pendingTacticalPreview_ = request;
	nextTacticalPreviewRequestId_ = request.requestId == UINT64_MAX ? 0 : request.requestId + 1;
	return FullEngineCoopClientResult::Success;
}

FullEngineCoopClientResult FullEngineCoopClient::receiveTacticalPreviewResult(
	const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_ ||
		(state_ != FullEngineCoopClientState::AwaitingBaseline && state_ != FullEngineCoopClientState::Active &&
		 state_ != FullEngineCoopClientState::ResyncRequired && state_ != FullEngineCoopClientState::Retiring))
		return FullEngineCoopClientResult::InvalidState;
	CoopTacticalPreviewResult candidate;
	if (!DecodeCoopTacticalPreviewResult(bytes, size, candidate))
		return fail(FullEngineCoopClientResult::InvalidMessage);
	// Only the answer to the request in flight is kept; an older one is late
	// and a preview is advisory, so it is simply dropped.
	if (candidate.request.sessionEpoch != sessionEpoch_ || !pendingTacticalPreview_.requestId ||
		!SameCoopTacticalPreviewRequest(candidate.request, pendingTacticalPreview_))
		return FullEngineCoopClientResult::Success;
	tacticalPreview_ = candidate;
	pendingTacticalPreview_ = {};
	return FullEngineCoopClientResult::Success;
}

const CoopTacticalPreviewRequest* FullEngineCoopClient::pendingTacticalPreview() const noexcept
{
	return pendingTacticalPreview_.requestId && pendingTacticalPreview_.sessionEpoch == sessionEpoch_
		? &pendingTacticalPreview_ : nullptr;
}

const CoopTacticalPreviewResult* FullEngineCoopClient::tacticalPreview() const noexcept
{
	return tacticalPreview_.request.requestId && tacticalPreview_.request.sessionEpoch == sessionEpoch_
		? &tacticalPreview_ : nullptr;
}

FullEngineCoopClientResult FullEngineCoopClient::requestTravelPreview(CoopCampaignTravelPreviewRequest request) noexcept
{
	// The map plots on the replicated groups, so a preview names their revision.
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_ || !campaignStatus() || !campaignGroups())
		return FullEngineCoopClientResult::InvalidState;
	if (!nextTravelPreviewRequestId_) return FullEngineCoopClientResult::SequenceExhausted;
	request.sessionEpoch = sessionEpoch_;
	request.groupsRevision = campaignGroups_.revision;
	request.requestId = nextTravelPreviewRequestId_;
	CoopCampaignTravelPreviewRequestBytes bytes;
	if (!EncodeCoopCampaignTravelPreviewRequest(request, bytes)) return FullEngineCoopClientResult::InvalidIntent;
	if (!sendFrame(CoopCampaignTravelPreviewRequestMessageName, bytes.data(), bytes.size()))
		return fail(FullEngineCoopClientResult::WireFailure);
	pendingTravelPreview_ = request;
	nextTravelPreviewRequestId_ = request.requestId == UINT64_MAX ? 0 : request.requestId + 1;
	return FullEngineCoopClientResult::Success;
}

FullEngineCoopClientResult FullEngineCoopClient::receiveTravelPreviewResult(
	const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_ ||
		(state_ != FullEngineCoopClientState::AwaitingBaseline && state_ != FullEngineCoopClientState::Active &&
		 state_ != FullEngineCoopClientState::ResyncRequired && state_ != FullEngineCoopClientState::Retiring))
		return FullEngineCoopClientResult::InvalidState;
	CoopCampaignTravelPreviewResult candidate;
	if (!DecodeCoopCampaignTravelPreviewResult(bytes, size, candidate))
		return fail(FullEngineCoopClientResult::InvalidMessage);
	// Only the answer to the request in flight is kept; an older one is late
	// and a preview is advisory, so it is simply dropped.
	if (candidate.request.sessionEpoch != sessionEpoch_ || !pendingTravelPreview_.requestId ||
		!SameCoopCampaignTravelPreviewRequest(candidate.request, pendingTravelPreview_))
		return FullEngineCoopClientResult::Success;
	travelPreview_ = candidate;
	pendingTravelPreview_ = {};
	return FullEngineCoopClientResult::Success;
}

const CoopCampaignTravelPreviewRequest* FullEngineCoopClient::pendingTravelPreview() const noexcept
{
	return pendingTravelPreview_.requestId && pendingTravelPreview_.sessionEpoch == sessionEpoch_
		? &pendingTravelPreview_ : nullptr;
}

const CoopCampaignTravelPreviewResult* FullEngineCoopClient::travelPreview() const noexcept
{
	return travelPreview_.request.requestId && travelPreview_.request.sessionEpoch == sessionEpoch_
		? &travelPreview_ : nullptr;
}

FullEngineCoopClientResult FullEngineCoopClient::requestCampaignHire(std::uint16_t profile, std::uint8_t days, bool buyGear) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_ || !campaignStatus())
		return FullEngineCoopClientResult::InvalidState;
	if (campaignTimePending() || campaignActionPending() || campaignHirePending()) return FullEngineCoopClientResult::IntentOutstanding;
	if (!campaignEconomy() || !campaignAimQuotes()) return FullEngineCoopClientResult::InvalidState;
	if (!nextCampaignHireRequestId_) return FullEngineCoopClientResult::SequenceExhausted;
	CoopCampaignHireRequest request;
	request.sessionEpoch = sessionEpoch_; request.controlRevision = campaignStatus_.timeControlRevision;
	request.economyRevision = campaignEconomy_.revision; request.quoteRevision = campaignAimQuotes_.revision;
	request.requestId = nextCampaignHireRequestId_; request.profile = profile; request.days = days; request.buyGear = buyGear;
	if (!ValidCoopCampaignHireRequest(request)) return FullEngineCoopClientResult::InvalidIntent;
	if (ValidateCoopCampaignHireRequest(request, campaignStatus_, campaignEconomy_, campaignAimQuotes_, true, true, true) !=
		CoopCampaignHireOutcome::Applied) return FullEngineCoopClientResult::InvalidState;
	const auto* quote = FindCoopCampaignAimQuote(campaignAimQuotes_, profile);
	const auto quotedTotal = quote->total[CoopCampaignHireChoiceIndex(days, buyGear)];
	CoopCampaignHireRequestBytes bytes;
	if (!EncodeCoopCampaignHireRequest(request, bytes)) return FullEngineCoopClientResult::InvalidMessage;
	if (!sendFrame(CoopCampaignHireRequestMessageName, bytes.data(), bytes.size()))
		return fail(FullEngineCoopClientResult::WireFailure);
	pendingCampaignHire_ = request; pendingCampaignHireQuotedTotal_ = quotedTotal;
	// Keep the previous receipt internally: an exact historical retransmission
	// cannot release this newer request or depend on an actor still being hired.
	nextCampaignHireRequestId_ = request.requestId == UINT64_MAX ? 0 : request.requestId + 1;
	return FullEngineCoopClientResult::Success;
}

// Leaving hides observations from the UI, but an exact terminal duplicate
// may already be queued on this connection. Keep validating it against the
// retained private context without exposing controls or replaying requests.
bool FullEngineCoopClient::canReceiveCampaignResult() const noexcept
{
	return campaignStatus_.sessionEpoch == sessionEpoch_ && campaignStatus_.revision &&
		(state_ == FullEngineCoopClientState::AwaitingBaseline || state_ == FullEngineCoopClientState::Active ||
		 state_ == FullEngineCoopClientState::ResyncRequired || state_ == FullEngineCoopClientState::Retiring);
}

FullEngineCoopClientResult FullEngineCoopClient::receiveCampaignHireResult(const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_ || !canReceiveCampaignResult() ||
		campaignEconomy_.sessionEpoch != sessionEpoch_ || !campaignEconomy_.revision)
		return FullEngineCoopClientResult::InvalidState;
	CoopCampaignHireResult result;
	if (!DecodeCoopCampaignHireResult(bytes, size, result) || result.request.sessionEpoch != sessionEpoch_ ||
		result.controlRevision > campaignStatus_.timeControlRevision || result.economyRevision > campaignEconomy_.revision ||
		result.quoteRevision > campaignAimQuotes_.revision)
		return fail(FullEngineCoopClientResult::InvalidMessage);
	if (SameCoopCampaignHireRequest(result.request, lastCampaignHireResult_.request) &&
		result.controlRevision == lastCampaignHireResult_.controlRevision && result.economyRevision == lastCampaignHireResult_.economyRevision &&
		result.quoteRevision == lastCampaignHireResult_.quoteRevision && result.actor == lastCampaignHireResult_.actor &&
		result.chargedTotal == lastCampaignHireResult_.chargedTotal && result.outcome == lastCampaignHireResult_.outcome &&
		result.nativeDetail == lastCampaignHireResult_.nativeDetail && result.nativeAttempted == lastCampaignHireResult_.nativeAttempted)
		return FullEngineCoopClientResult::Success;
	if (!campaignAimQuotes() || !SameCoopCampaignHireRequest(result.request, pendingCampaignHire_))
		return fail(FullEngineCoopClientResult::InvalidMessage);
	if (result.outcome == CoopCampaignHireOutcome::Failed)
		return fail(FullEngineCoopClientResult::InvalidState);
	if (result.outcome == CoopCampaignHireOutcome::Applied)
	{
		bool found = false;
		if (campaignEconomy_.available && result.chargedTotal == pendingCampaignHireQuotedTotal_)
			for (std::size_t i = 0; i < campaignEconomy_.rosterCount; ++i)
				if (campaignEconomy_.roster[i].actor == result.actor && campaignEconomy_.roster[i].profile == result.request.profile &&
					!campaignEconomy_.roster[i].vehicle) { found = true; break; }
		if (!found) return fail(FullEngineCoopClientResult::InvalidMessage);
	}
	lastCampaignHireResult_ = result; pendingCampaignHire_ = {}; pendingCampaignHireQuotedTotal_ = 0;
	return FullEngineCoopClientResult::Success;
}

FullEngineCoopClientResult FullEngineCoopClient::requestCampaignTime(CoopCampaignTimeAction action) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_ || !campaignStatus())
		return FullEngineCoopClientResult::InvalidState;
	if (campaignTimePending() || campaignActionPending() || campaignHirePending()) return FullEngineCoopClientResult::IntentOutstanding;
	if (!ValidCoopCampaignTimeAction(action)) return FullEngineCoopClientResult::InvalidIntent;
	if (!nextCampaignTimeRequestId_) return FullEngineCoopClientResult::SequenceExhausted;
	CoopCampaignTimeRequest request{sessionEpoch_, campaignStatus_.timeControlRevision, nextCampaignTimeRequestId_, action};
	if (ValidateCoopCampaignTimeRequest(request, campaignStatus_, peerIdentity_, true, true) != CoopCampaignTimeOutcome::Applied)
		return FullEngineCoopClientResult::InvalidState;
	CoopCampaignTimeRequestBytes bytes;
	if (!EncodeCoopCampaignTimeRequest(request, bytes)) return FullEngineCoopClientResult::InvalidMessage;
	if (!sendFrame(CoopCampaignTimeRequestMessageName, bytes.data(), bytes.size()))
		return fail(FullEngineCoopClientResult::WireFailure);
	pendingCampaignTime_ = request;
	lastCampaignTimeResult_ = {};
	nextCampaignTimeRequestId_ = request.requestId == UINT64_MAX ? 0 : request.requestId + 1;
	return FullEngineCoopClientResult::Success;
}

FullEngineCoopClientResult FullEngineCoopClient::requestCampaignAction(
	const CoopCampaignActionRequest& selection) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_ || !campaignStatus() || !campaignGroups())
		return FullEngineCoopClientResult::InvalidState;
	if (campaignActionPending() || campaignTimePending() || campaignHirePending()) return FullEngineCoopClientResult::IntentOutstanding;
	if (!nextCampaignActionRequestId_) return FullEngineCoopClientResult::SequenceExhausted;
	auto request = selection;
	request.sessionEpoch = sessionEpoch_;
	request.controlRevision = campaignStatus_.timeControlRevision;
	request.groupsRevision = campaignGroups_.revision;
	request.requestId = nextCampaignActionRequestId_;
	if (!ValidCoopCampaignActionRequest(request)) return FullEngineCoopClientResult::InvalidIntent;
	// Shared actions belong to every campaign-ready peer, independently of the
	// retained leader's exclusive time-control privilege.
	if (ValidateCoopCampaignActionRequest(request, campaignStatus_, campaignGroups_, true, true, true) !=
		CoopCampaignActionOutcome::Applied) return FullEngineCoopClientResult::InvalidState;
	CoopCampaignActionRequestBytes bytes;
	if (!EncodeCoopCampaignActionRequest(request, bytes)) return FullEngineCoopClientResult::InvalidMessage;
	if (!sendFrame(CoopCampaignActionRequestMessageName, bytes.data(), bytes.size()))
		return fail(FullEngineCoopClientResult::WireFailure);
	pendingCampaignAction_ = request;
	lastCampaignActionResult_ = {};
	nextCampaignActionRequestId_ = request.requestId == UINT64_MAX ? 0 : request.requestId + 1;
	return FullEngineCoopClientResult::Success;
}

FullEngineCoopClientResult FullEngineCoopClient::receiveCampaignActionResult(
	const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_ || !canReceiveCampaignResult() ||
		campaignGroups_.sessionEpoch != sessionEpoch_ || !campaignGroups_.revision)
		return FullEngineCoopClientResult::InvalidState;
	CoopCampaignActionResult result;
	if (!DecodeCoopCampaignActionResult(bytes, size, result) || result.request.sessionEpoch != sessionEpoch_ ||
		result.controlRevision > campaignStatus_.timeControlRevision || result.groupsRevision > campaignGroups_.revision)
		return fail(FullEngineCoopClientResult::InvalidMessage);
	if (SameCoopCampaignActionRequest(result.request, lastCampaignActionResult_.request) &&
		result.outcome == lastCampaignActionResult_.outcome && result.nativeDetail == lastCampaignActionResult_.nativeDetail &&
		result.controlRevision == lastCampaignActionResult_.controlRevision && result.groupsRevision == lastCampaignActionResult_.groupsRevision)
		return FullEngineCoopClientResult::Success;
	if (!SameCoopCampaignActionRequest(result.request, pendingCampaignAction_))
		return fail(FullEngineCoopClientResult::InvalidMessage);
	if (result.outcome == CoopCampaignActionOutcome::Failed)
		return fail(FullEngineCoopClientResult::InvalidState);
	lastCampaignActionResult_ = result;
	pendingCampaignAction_ = {};
	return FullEngineCoopClientResult::Success;
}

FullEngineCoopClientResult FullEngineCoopClient::receiveCampaignTimeResult(const std::uint8_t* bytes, std::size_t size) noexcept
{
	if (replicaApplying_ || wireCalling_ || credentialStoreCalling_ || !canReceiveCampaignResult())
		return FullEngineCoopClientResult::InvalidState;
	CoopCampaignTimeResult result;
	if (!DecodeCoopCampaignTimeResult(bytes, size, result) || result.request.sessionEpoch != sessionEpoch_ ||
		result.controlRevision > campaignStatus_.timeControlRevision)
		return fail(FullEngineCoopClientResult::InvalidMessage);
	// Ordered duplicate terminal frames are harmless; conflicting outcomes are not.
	if (SameCoopCampaignTimeRequest(result.request, lastCampaignTimeResult_.request) &&
		result.outcome == lastCampaignTimeResult_.outcome && result.controlRevision == lastCampaignTimeResult_.controlRevision)
		return FullEngineCoopClientResult::Success;
	if (!SameCoopCampaignTimeRequest(result.request, pendingCampaignTime_))
		return fail(FullEngineCoopClientResult::InvalidMessage);
	lastCampaignTimeResult_ = result;
	pendingCampaignTime_ = {};
	return FullEngineCoopClientResult::Success;
}
}
