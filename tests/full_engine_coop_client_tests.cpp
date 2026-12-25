#include "FullEngineCoopClient.h"

#include "CoopHandshakeProtocol.h"
#include <Ja2/FullEngineCoopClientController.h>

#include <array>
#include <memory>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <utility>
#include <vector>

using namespace CoopSession;

namespace
{
int failures = 0;

#define CHECK(condition, message) do { if (!(condition)) { ++failures; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, message); } } while (0)

RuntimeCompatibilityFingerprint Fingerprint(std::uint64_t seed = 1)
{
	return RuntimeCompatibilityFingerprint{
		1, UINT64_C(0x1000000000000000) + seed,
		UINT64_C(0x2000000000000000) + seed};
}

ContentManifestSha256 Manifest(std::uint8_t seed = 1)
{
	ContentManifestSha256 digest{};
	for (std::size_t index = 0; index < digest.size(); ++index)
		digest[index] = static_cast<std::uint8_t>(seed + index);
	return digest;
}

PeerIdentity Identity(std::uint8_t seed)
{
	PeerIdentity identity{};
	for (std::size_t index = 0; index < identity.size(); ++index)
		identity[index] = static_cast<std::uint8_t>(seed + index);
	return identity;
}

ReconnectToken Token(std::uint8_t seed)
{
	ReconnectToken token{};
	for (std::size_t index = 0; index < token.size(); ++index)
		token[index] = static_cast<std::uint8_t>(seed + index);
	return token;
}

FullEngineCoopClientConfiguration Configuration()
{
	FullEngineCoopClientConfiguration configuration;
	configuration.runtimeFingerprint = Fingerprint();
	configuration.contentManifestSha256 = Manifest();
	return configuration;
}

CoopServerHelloBytes HelloBytes(
	const FullEngineCoopClientConfiguration& configuration,
	std::uint64_t epoch)
{
	CoopServerHello hello;
	hello.protocolVersion = configuration.protocolVersion;
	hello.sessionEpoch = epoch;
	hello.runtimeFingerprint = configuration.runtimeFingerprint;
	hello.contentManifestSha256 = configuration.contentManifestSha256;
	CoopServerHelloBytes bytes{};
	CHECK(EncodeCoopServerHello(hello, bytes), "server hello fixture encodes");
	return bytes;
}

AdmissionResponseBytes ResponseBytes(std::uint64_t epoch,
	const PeerIdentity& identity, const ReconnectToken& token,
	AdmissionRejectReason reason = AdmissionRejectReason::None)
{
	AdmissionResponse response;
	response.sessionEpoch = epoch;
	response.peerIdentity = identity;
	response.reconnectToken = reason == AdmissionRejectReason::None
		? token : ReconnectToken{};
	response.rejectReason = reason;
	AdmissionResponseBytes bytes{};
	CHECK(EncodeAdmissionResponse(response, bytes),
		"admission response fixture encodes");
	return bytes;
}

AdmissionSelfRetirementResultBytes RetirementResultBytes(
	std::uint64_t epoch, std::uint64_t requestId,
	const PeerIdentity& identity,
	AdmissionSelfRetirementResultCode code =
		AdmissionSelfRetirementResultCode::CredentialRetired)
{
	AdmissionSelfRetirementResult result;
	result.sessionEpoch = epoch;
	result.requestId = requestId;
	result.peerIdentity = identity;
	result.result = code;
	AdmissionSelfRetirementResultBytes bytes{};
	CHECK(EncodeAdmissionSelfRetirementResult(result, bytes),
		"self-retirement result fixture encodes");
	return bytes;
}

TacticalActorSnapshot Actor(
	std::uint16_t slot, std::int32_t grid = 1000)
{
	TacticalActorSnapshot actor;
	actor.id = TacticalEntityId{slot, 1};
	actor.team = 0;
	actor.profile = slot;
	actor.grid = grid + slot;
	actor.direction = 2;
	actor.stance = TacticalStance::Standing;
	actor.actionPoints = 20;
	actor.life = 80;
	actor.maximumLife = 90;
	actor.breath = 75;
	actor.maximumBreath = 100;
	actor.active = true;
	actor.inSector = true;
	return actor;
}

TacticalWorldSnapshot Snapshot(std::uint64_t generation,
	std::uint64_t turn, std::size_t actorCount = 2)
{
	std::vector<TacticalActorSnapshot> actors;
	for (std::size_t index = 0; index < actorCount; ++index)
		actors.push_back(Actor(static_cast<std::uint16_t>(index + 1)));
	TacticalWorldSnapshot snapshot;
	CHECK(TacticalWorldSnapshot::create(generation,
		TacticalWorldDimensions{160, 160},
		TacticalSectorSnapshot{9, 2, 0, true,
			TacticalMapAssetKey{{'A', '9', '.', 'D', 'A', 'T'}}},
		TacticalTurnSnapshot{true, true, 0, turn},
		std::move(actors), snapshot) == TacticalSnapshotCreateError::None,
		"client snapshot fixture is valid");
	return snapshot;
}

std::vector<std::uint8_t> BaselineBytes(std::uint64_t sessionEpoch,
	std::uint64_t generation, std::uint64_t revision,
	std::uint64_t turn, std::uint64_t baselineId,
	std::uint64_t nextExpectedCommandId,
	std::size_t actorCount = 2)
{
	CoopTacticalBaseline baseline;
	baseline.state.sessionEpoch = sessionEpoch;
	baseline.state.worldGeneration = generation;
	baseline.state.revision = revision;
	baseline.state.turnSerial = turn;
	baseline.baselineId = baselineId;
	baseline.nextExpectedCommandId = nextExpectedCommandId;
	baseline.snapshot = Snapshot(generation, turn, actorCount);
	for (const TacticalActorSnapshot& actor : baseline.snapshot.actors())
		baseline.assignedActors.push_back(actor.id);
	std::vector<std::uint8_t> bytes;
	CHECK(EncodeCoopTacticalBaseline(baseline, bytes) ==
		CoopTacticalCodecResult::Success, "client baseline fixture encodes");
	return bytes;
}

std::vector<std::uint8_t> DeltaBytes(std::uint64_t sessionEpoch,
	std::uint64_t generation, std::uint64_t baseRevision,
	std::uint64_t revision, std::uint64_t turn,
	std::uint64_t deltaId, std::uint64_t previousTurn = 0)
{
	CoopTacticalDelta envelope;
	envelope.state.sessionEpoch = sessionEpoch;
	envelope.state.worldGeneration = generation;
	envelope.state.revision = revision;
	envelope.state.turnSerial = turn;
	envelope.deltaId = deltaId;
	envelope.baseRevision = baseRevision;
	envelope.delta.previousEpoch = generation;
	envelope.delta.currentEpoch = generation;
	TacticalActorSnapshot actor = Actor(1);
	actor.grid = static_cast<std::int32_t>(1001 + revision);
	actor.direction = 3;
	if (previousTurn != 0)
		envelope.delta.events.push_back(TacticalTurnChangedEvent{
			TacticalTurnSnapshot{true, true, 0, previousTurn},
			TacticalTurnSnapshot{true, true, 1, turn}});
	envelope.delta.events.push_back(TacticalActorUpdatedEvent{actor});
	std::vector<std::uint8_t> bytes;
	CHECK(EncodeCoopTacticalDelta(envelope, bytes) ==
		CoopTacticalCodecResult::Success, "client delta fixture encodes");
	return bytes;
}

CoopTacticalIntentReceiptBytes ReceiptBytes(
	const CoopTacticalStateIdentity& state,
	const PeerIdentity& identity, std::uint64_t commandId,
	std::uint64_t nextExpectedCommandId,
	CoopTacticalIntentReceiptStatus status,
	CoopTacticalIntentReceiptReason reason)
{
	CoopTacticalIntentReceipt receipt;
	receipt.state = state;
	receipt.peerIdentity = identity;
	receipt.commandId = commandId;
	receipt.nextExpectedCommandId = nextExpectedCommandId;
	receipt.authoritativeSequence =
		status == CoopTacticalIntentReceiptStatus::Rejected ? 0 : commandId;
	receipt.simulationTick = 100 + commandId;
	receipt.status = status;
	receipt.reason = reason;
	CoopTacticalIntentReceiptBytes bytes{};
	CHECK(EncodeCoopTacticalIntentReceipt(receipt, bytes) ==
		CoopTacticalCodecResult::Success, "client receipt fixture encodes");
	return bytes;
}

struct WireMessage
{
	std::string name;
	std::vector<std::uint8_t> bytes;
	int order = 0;
};

class RecordingWire final : public FullEngineCoopClientWire
{
public:
	bool send(const char* messageName, const std::uint8_t* bytes,
		std::size_t size) noexcept override
	{
		if (failNextSend)
		{
			failNextSend = false;
			return false;
		}
		try
		{
			if (reenterOnSend && reenterClient != nullptr)
			{
				reenterOnSend = false;
				reentrantResult = reenterClient->sendIntent(
					reenterActor, StopTacticalIntent{});
			}
			messages.push_back(WireMessage{messageName,
				std::vector<std::uint8_t>(bytes, bytes + size),
				clock ? ++*clock : 0});
			return true;
		}
		catch (...)
		{
			return false;
		}
	}

	void close() noexcept override
	{
		closeOrder = clock ? ++*clock : 0;
		++closeCalls;
	}

	int* clock = nullptr;
	FullEngineCoopClient* reenterClient = nullptr;
	TacticalEntityId reenterActor{1, 1};
	FullEngineCoopClientResult reentrantResult =
		FullEngineCoopClientResult::Success;
	bool failNextSend = false;
	bool reenterOnSend = false;
	unsigned closeCalls = 0;
	int closeOrder = 0;
	std::vector<WireMessage> messages;
};

class RecordingReplica final : public FullEngineCoopPassiveReplicaSink
{
public:
	FullEngineCoopReplicaApplyResult applyBaseline(
		const CoopTacticalBaseline& baseline) noexcept override
	{
		baselineOrder = clock ? ++*clock : 0;
		++baselineCalls;
		lastBaselineCursor = baseline.nextExpectedCommandId;
		return rejectBaseline
			? FullEngineCoopReplicaApplyResult::Rejected
			: FullEngineCoopReplicaApplyResult::Committed;
	}

	FullEngineCoopReplicaApplyResult applyDelta(
		const CoopTacticalDelta& delta) noexcept override
	{
		deltaOrder = clock ? ++*clock : 0;
		++deltaCalls;
		lastDeltaRevision = delta.state.revision;
		if (reenterClient != nullptr)
			reentrantResult = reenterClient->sendIntent(
				reenterActor, StopTacticalIntent{});
		return rejectDelta
			? FullEngineCoopReplicaApplyResult::Rejected
			: FullEngineCoopReplicaApplyResult::Committed;
	}

	int* clock = nullptr;
	FullEngineCoopClient* reenterClient = nullptr;
	TacticalEntityId reenterActor{1, 1};
	FullEngineCoopClientResult reentrantResult =
		FullEngineCoopClientResult::Success;
	bool rejectBaseline = false;
	bool rejectDelta = false;
	unsigned baselineCalls = 0;
	unsigned deltaCalls = 0;
	std::uint64_t lastBaselineCursor = 0;
	std::uint64_t lastDeltaRevision = 0;
	int baselineOrder = 0;
	int deltaOrder = 0;
};

class RecordingCredentialStore final :
	public FullEngineCoopReconnectCredentialStore
{
public:
	bool persistReconnectCredential(
		const AdmissionAck& credential) noexcept override
	{
		order = clock ? ++*clock : 0;
		++calls;
		last = credential;
		return !fail;
	}

	bool retireReconnectCredential(
		const AdmissionAck&) noexcept override
	{
		retireOrder = clock ? ++*clock : 0;
		++retireCalls;
		return !failRetire;
	}

	int* clock = nullptr;
	AdmissionAck last{};
	unsigned calls = 0;
	unsigned retireCalls = 0;
	int order = 0;
	int retireOrder = 0;
	bool fail = false;
	bool failRetire = false;
};

struct Harness
{
	explicit Harness(FullEngineCoopReconnectCredentialStore* store = nullptr)
		: client(wire, replica, store)
	{
		wire.clock = &clock;
		replica.clock = &clock;
	}

	int clock = 0;
	RecordingWire wire;
	RecordingReplica replica;
	FullEngineCoopClient client;
};

void ReachAdmission(Harness& harness,
	const FullEngineCoopClientConfiguration& configuration,
	std::uint64_t epoch, bool configure = true)
{
	if (configure)
		CHECK(harness.client.configure(configuration) ==
			FullEngineCoopClientResult::Success, "client configures");
	CHECK(harness.client.beginConnection() ==
		FullEngineCoopClientResult::Success, "client begins connection");
	CHECK(harness.client.transportConnected() ==
		FullEngineCoopClientResult::Success, "client reaches hello phase");
	const CoopServerHelloBytes hello = HelloBytes(configuration, epoch);
	CHECK(harness.client.receiveServerHello(hello.data(), hello.size()) ==
		FullEngineCoopClientResult::Success,
		"compatible hello starts admission");
	CHECK(harness.client.state() == FullEngineCoopClientState::Admission &&
		!harness.wire.messages.empty() &&
		harness.wire.messages.back().name == CoopAdmissionRequestMessageName,
		"client emits exact admission request name");
}

void ReachBaseline(Harness& harness,
	const FullEngineCoopClientConfiguration& configuration,
	std::uint64_t epoch, const PeerIdentity& identity,
	const ReconnectToken& token, bool configure = true)
{
	ReachAdmission(harness, configuration, epoch, configure);
	const AdmissionResponseBytes response =
		ResponseBytes(epoch, identity, token);
	CHECK(harness.client.receiveAdmissionResponse(
		response.data(), response.size()) ==
		FullEngineCoopClientResult::Success,
		"admitted client acknowledges its credential");
	CHECK(harness.client.state() ==
		FullEngineCoopClientState::AwaitingBaseline &&
		harness.wire.messages.back().name == CoopAdmissionAckMessageName,
		"admission ACK precedes baseline wait");
}

void Activate(Harness& harness, std::uint64_t epoch,
	std::uint64_t cursor = 1, std::uint64_t generation = 11,
	std::uint64_t revision = 2, std::uint64_t turn = 3,
	std::uint64_t baselineId = 1, std::size_t actorCount = 2)
{
	const std::vector<std::uint8_t> baseline = BaselineBytes(epoch,
		generation, revision, turn, baselineId, cursor, actorCount);
	CHECK(harness.client.receiveBaseline(baseline.data(), baseline.size()) ==
		FullEngineCoopClientResult::Success,
		"committed baseline activates client");
	CHECK(harness.client.state() == FullEngineCoopClientState::Active &&
		harness.client.nextExpectedCommandId() == cursor &&
		harness.wire.messages.back().name ==
			CoopTacticalBaselineAckMessageName,
		"active client adopts and ACKs exact baseline cursor");
}

void TestConfigurationAndHelloValidation()
{
	{
		Harness harness;
		FullEngineCoopClientConfiguration invalid = Configuration();
		invalid.runtimeFingerprint.schema = 0;
		CHECK(harness.client.configure(invalid) ==
			FullEngineCoopClientResult::InvalidConfiguration &&
			harness.client.state() == FullEngineCoopClientState::Failed,
			"invalid runtime identity fails configuration closed");
	}

	const FullEngineCoopClientConfiguration configuration = Configuration();
	{
		Harness harness;
		CHECK(harness.client.configure(configuration) == FullEngineCoopClientResult::Success &&
			harness.client.beginConnection() == FullEngineCoopClientResult::Success &&
			harness.client.transportConnected() == FullEngineCoopClientResult::Success,
			"current client reaches the versioned hello boundary");
		auto previous = configuration;
		previous.protocolVersion = CurrentProtocolVersion + 1;
		const auto hello = HelloBytes(previous, 100);
		CHECK(harness.client.receiveServerHello(hello.data(), hello.size()) ==
			FullEngineCoopClientResult::CompatibilityMismatch &&
			harness.client.state() == FullEngineCoopClientState::Failed &&
			harness.wire.closeCalls == 1 && harness.wire.messages.empty(),
			"mismatched-protocol server hello closes before any credential or campaign exchange");
	}
	{
		Harness harness;
		CHECK(harness.client.configure(configuration) ==
			FullEngineCoopClientResult::Success,
			"valid client configuration is accepted");
		CHECK(harness.client.beginConnection() ==
			FullEngineCoopClientResult::Success &&
			harness.client.state() ==
				FullEngineCoopClientState::Connecting,
			"connection lifecycle begins explicitly");
		CHECK(harness.client.transportConnected() ==
			FullEngineCoopClientResult::Success &&
			harness.client.state() == FullEngineCoopClientState::Hello,
			"transport connection awaits server hello");

		FullEngineCoopClientConfiguration foreign = configuration;
		foreign.runtimeFingerprint = Fingerprint(9);
		const CoopServerHelloBytes hello = HelloBytes(foreign, 100);
		CHECK(harness.client.receiveServerHello(
			hello.data(), hello.size()) ==
				FullEngineCoopClientResult::CompatibilityMismatch &&
			harness.client.state() == FullEngineCoopClientState::Failed &&
			harness.wire.closeCalls == 1 && harness.wire.messages.empty(),
			"foreign runtime hello closes before credential transmission");
	}

	{
		Harness harness;
		ReachAdmission(harness, configuration, 101);
		AdmissionRequest request;
		const WireMessage& message = harness.wire.messages.back();
		CHECK(DecodeAdmissionRequest(message.bytes.data(),
			message.bytes.size(), request) == DecodeResult::Ok &&
			request.sessionEpoch == 101 &&
			request.runtimeFingerprint == configuration.runtimeFingerprint &&
			request.contentManifestSha256 ==
				configuration.contentManifestSha256 &&
			IsZero(request.peerIdentity) && IsZero(request.reconnectToken),
			"first join derives exact identity and carries no credential");
	}
}

void TestDurableCredentialOrderingRestoreAndEpochPin()
{
	const PeerIdentity firstPeer = Identity(0x32);
	const ReconnectToken firstToken = Token(0x62);
	{
		Harness missingStore;
		FullEngineCoopClientConfiguration configuration = Configuration();
		configuration.expectedSessionEpoch = 150;
		configuration.durableReconnectCredentialRequired = true;
		CHECK(missingStore.client.configure(configuration) ==
				FullEngineCoopClientResult::InvalidConfiguration &&
			missingStore.client.state() == FullEngineCoopClientState::Failed,
			"durable production mode requires both an epoch pin and credential store");
	}
	{
		RecordingCredentialStore store;
		Harness harness(&store);
		store.clock = &harness.clock;
		FullEngineCoopClientConfiguration configuration = Configuration();
		configuration.expectedSessionEpoch = 150;
		configuration.durableReconnectCredentialRequired = true;
		ReachAdmission(harness, configuration, 150);
		const std::size_t before = harness.wire.messages.size();
		const AdmissionResponseBytes response =
			ResponseBytes(150, firstPeer, firstToken);
		CHECK(harness.client.receiveAdmissionResponse(
				response.data(), response.size()) ==
					FullEngineCoopClientResult::Success &&
			store.calls == 1 && store.last.sessionEpoch == 150 &&
			store.last.peerIdentity == firstPeer &&
			store.last.reconnectToken == firstToken &&
			harness.wire.messages.size() == before + 1 &&
			harness.wire.messages.back().name ==
				CoopAdmissionAckMessageName &&
			store.order < harness.wire.messages.back().order,
			"exact bearer is synchronously durable before its admission ACK");
	}
	{
		RecordingCredentialStore store;
		Harness restored(&store);
		FullEngineCoopClientConfiguration configuration = Configuration();
		configuration.expectedSessionEpoch = 151;
		configuration.durableReconnectCredentialRequired = true;
		AdmissionAck credential;
		credential.sessionEpoch = 151;
		credential.peerIdentity = firstPeer;
		credential.reconnectToken = firstToken;
		CHECK(restored.client.configure(configuration) ==
				FullEngineCoopClientResult::Success &&
			restored.client.restoreReconnectCredential(credential) ==
				FullEngineCoopClientResult::Success &&
			restored.client.restoreReconnectCredential(credential) ==
				FullEngineCoopClientResult::InvalidState,
			"configured disconnected client restores one exact durable credential");
		CHECK(restored.client.beginConnection() ==
				FullEngineCoopClientResult::Success &&
			restored.client.transportConnected() ==
				FullEngineCoopClientResult::Success,
			"restored client reaches its pinned hello boundary");
		const CoopServerHelloBytes hello = HelloBytes(configuration, 151);
		CHECK(restored.client.receiveServerHello(
			hello.data(), hello.size()) ==
				FullEngineCoopClientResult::Success,
			"exact pinned hello admits restored identity");
		AdmissionRequest request;
		CHECK(DecodeAdmissionRequest(
			restored.wire.messages.back().bytes.data(),
			restored.wire.messages.back().bytes.size(), request) ==
				DecodeResult::Ok && request.peerIdentity == firstPeer &&
			request.reconnectToken == firstToken,
			"first post-restart request carries only the restored exact bearer");
	}
	{
		RecordingCredentialStore store;
		Harness changedLiveEpoch(&store);
		FullEngineCoopClientConfiguration configuration = Configuration();
		configuration.expectedSessionEpoch = 152;
		configuration.durableReconnectCredentialRequired = true;
		AdmissionAck credential;
		credential.sessionEpoch = 152;
		credential.peerIdentity = firstPeer;
		credential.reconnectToken = firstToken;
		CHECK(changedLiveEpoch.client.configure(configuration) ==
				FullEngineCoopClientResult::Success &&
			changedLiveEpoch.client.restoreReconnectCredential(credential) ==
				FullEngineCoopClientResult::Success &&
			changedLiveEpoch.client.beginConnection() ==
				FullEngineCoopClientResult::Success &&
			changedLiveEpoch.client.transportConnected() ==
				FullEngineCoopClientResult::Success,
			"live epoch mismatch fixture restores without sending");
		const CoopServerHelloBytes changed = HelloBytes(configuration, 153);
		CHECK(changedLiveEpoch.client.receiveServerHello(
				changed.data(), changed.size()) ==
					FullEngineCoopClientResult::CompatibilityMismatch &&
			changedLiveEpoch.client.state() == FullEngineCoopClientState::Failed &&
			changedLiveEpoch.wire.messages.empty() &&
			changedLiveEpoch.wire.closeCalls == 1 &&
			changedLiveEpoch.client.hasReconnectCredential(),
			"changed live epoch closes before any fresh-seat request and retains disk identity");
	}
	{
		RecordingCredentialStore store;
		store.fail = true;
		Harness harness(&store);
		FullEngineCoopClientConfiguration configuration = Configuration();
		configuration.expectedSessionEpoch = 154;
		configuration.durableReconnectCredentialRequired = true;
		ReachAdmission(harness, configuration, 154);
		const std::size_t before = harness.wire.messages.size();
		const AdmissionResponseBytes response =
			ResponseBytes(154, firstPeer, firstToken);
		CHECK(harness.client.receiveAdmissionResponse(
				response.data(), response.size()) ==
					FullEngineCoopClientResult::CredentialStorageFailure &&
			store.calls == 1 && harness.client.state() ==
				FullEngineCoopClientState::Failed &&
			harness.wire.closeCalls == 1 &&
			harness.wire.messages.size() == before &&
			harness.wire.messages.back().name ==
				CoopAdmissionRequestMessageName &&
			!harness.client.hasReconnectCredential(),
			"storage failure closes without ACKing or adopting an unpersisted seat");
	}
	{
		RecordingCredentialStore store;
		Harness replacement(&store);
		store.clock = &replacement.clock;
		FullEngineCoopClientConfiguration configuration = Configuration();
		configuration.expectedSessionEpoch = 155;
		configuration.durableReconnectCredentialRequired = true;
		AdmissionAck oldCredential;
		oldCredential.sessionEpoch = 155;
		oldCredential.peerIdentity = firstPeer;
		oldCredential.reconnectToken = firstToken;
		CHECK(replacement.client.configure(configuration) ==
				FullEngineCoopClientResult::Success &&
			replacement.client.restoreReconnectCredential(oldCredential) ==
				FullEngineCoopClientResult::Success,
			"replacement fixture restores the server-rejected old bearer");
		ReachAdmission(replacement, configuration, 155, false);
		const AdmissionResponseBytes unknown = ResponseBytes(
			155, firstPeer, firstToken, AdmissionRejectReason::UnknownPeer);
		CHECK(replacement.client.receiveAdmissionResponse(
				unknown.data(), unknown.size()) ==
					FullEngineCoopClientResult::Success &&
			store.calls == 0 && replacement.wire.messages.back().name ==
				CoopAdmissionCredentialAbandonMessageName,
			"UnknownPeer retains old disk credential until replacement is issued");
		const PeerIdentity newPeer = Identity(0x42);
		const ReconnectToken newToken = Token(0x72);
		const AdmissionResponseBytes admitted =
			ResponseBytes(155, newPeer, newToken);
		CHECK(replacement.client.receiveAdmissionResponse(
				admitted.data(), admitted.size()) ==
					FullEngineCoopClientResult::Success &&
			store.calls == 1 && store.last.peerIdentity == newPeer &&
			store.last.reconnectToken == newToken &&
			replacement.wire.messages.back().name ==
				CoopAdmissionAckMessageName &&
			store.order < replacement.wire.messages.back().order &&
			replacement.client.peerIdentity() == newPeer,
			"UnknownPeer replacement atomically persists new bearer before ACK and memory swap");
	}
}

void TestAdmissionBaselineAndFiveIntents()
{
	Harness harness;
	const FullEngineCoopClientConfiguration configuration = Configuration();
	const PeerIdentity peer = Identity(0x20);
	const ReconnectToken token = Token(0x40);
	ReachBaseline(harness, configuration, 200, peer, token);

	AdmissionAck admissionAck;
	const WireMessage& admissionMessage = harness.wire.messages.back();
	CHECK(DecodeAdmissionAck(admissionMessage.bytes.data(),
		admissionMessage.bytes.size(), admissionAck) == DecodeResult::Ok &&
		admissionAck.sessionEpoch == 200 &&
		admissionAck.peerIdentity == peer &&
		admissionAck.reconnectToken == token,
		"client sends exact admission ACK and retains credential");

	harness.wire.messages.clear();
	Activate(harness, 200, 7);
	CoopTacticalBaselineAck baselineAck;
	CHECK(harness.replica.baselineCalls == 1 &&
		harness.replica.baselineOrder < harness.wire.messages.back().order &&
		DecodeCoopTacticalBaselineAck(harness.wire.messages.back().bytes.data(),
			harness.wire.messages.back().bytes.size(), baselineAck) ==
				CoopTacticalCodecResult::Success &&
		baselineAck.peerIdentity == peer &&
		baselineAck.nextExpectedCommandId == 7,
		"baseline is committed before exact cursor ACK");
	CHECK(harness.client.assignedActorCount() == 2 &&
		harness.client.assignedActor(0) == (TacticalEntityId{1, 1}) &&
		!harness.client.assignedActor(2).valid() &&
		harness.client.isActorAssigned(TacticalEntityId{1, 1}) &&
		!harness.client.isActorAssigned(TacticalEntityId{9, 1}),
		"baseline installs a bounded sorted actor assignment set");
	CHECK(harness.client.sendIntent(TacticalEntityId{9, 1},
		StopTacticalIntent{}) ==
		FullEngineCoopClientResult::ActorNotAssigned,
		"unassigned actor intent never reaches the wire");
	const std::size_t beforeInvalidPass = harness.wire.messages.size();
	CHECK(harness.client.sendIntent(TacticalEntityId{1, 1},
			PassInterruptTacticalIntent{}) ==
				FullEngineCoopClientResult::InvalidIntent &&
		harness.wire.messages.size() == beforeInvalidPass &&
		harness.client.outstandingCommandId() == 0,
		"client rejects a zero-serial interrupt pass without taking its command lock");

	const std::vector<TacticalIntentPayload> payloads{
		MoveTacticalIntent{1200, 1, false},
		FaceTacticalIntent{4},
		StanceTacticalIntent{TacticalIntentStance::Crouched},
		StopTacticalIntent{}, EndTurnTacticalIntent{},
		AimedFirearmAttackTacticalIntent{TacticalEntityId{7, 3}, 4},
		ReloadTacticalIntent{},
		PassInterruptTacticalIntent{UINT64_C(0x8877665544332211)}};
	std::uint64_t command = 7;
	for (std::size_t index = 0; index < payloads.size(); ++index)
	{
		const std::size_t before = harness.wire.messages.size();
		CHECK(harness.client.sendIntent(TacticalEntityId{1, 1},
			payloads[index]) == FullEngineCoopClientResult::Success &&
			harness.wire.messages.size() == before + 1 &&
			harness.wire.messages.back().name ==
				CoopTacticalIntentMessageName,
			"each typed tactical intent is sent only while active");
		TacticalIntent intent;
		CHECK(DecodeTacticalIntent(harness.wire.messages.back().bytes,
			intent) == TacticalIntentCodecResult::Success &&
			intent.sessionEpoch == 200 &&
			intent.claimedPeerIdentity == peer &&
			intent.commandId == command &&
			intent.worldGeneration == 11 && intent.baseRevision == 2 &&
			intent.turnSerial == 3 &&
			KindOf(intent.payload) == KindOf(payloads[index]) &&
			(!std::holds_alternative<PassInterruptTacticalIntent>(
				payloads[index]) ||
			 std::get<PassInterruptTacticalIntent>(intent.payload).
				interruptSerial == UINT64_C(0x8877665544332211)),
			"client derives every authority-controlled intent field");
		CHECK(harness.client.sendIntent(TacticalEntityId{1, 1},
			StopTacticalIntent{}) ==
				FullEngineCoopClientResult::IntentOutstanding,
			"one outstanding command bounds the client intent queue");

		const CoopTacticalStateIdentity state = harness.client.acceptedState();
		const CoopTacticalIntentReceiptBytes queued = ReceiptBytes(state,
			peer, command, command + 1,
			CoopTacticalIntentReceiptStatus::Queued,
			CoopTacticalIntentReceiptReason::None);
		CHECK(harness.client.receiveIntentReceipt(
			queued.data(), queued.size()) ==
				FullEngineCoopClientResult::Success &&
			harness.client.outstandingCommandId() == command &&
			harness.client.hasLastIntentReceipt() &&
			harness.client.lastIntentReceipt().commandId == command &&
			harness.client.lastIntentReceipt().status ==
				CoopTacticalIntentReceiptStatus::Queued,
			"queued receipt retains the one-command lock");
		const CoopTacticalIntentReceiptBytes terminal = ReceiptBytes(state,
			peer, command, command + 1,
			CoopTacticalIntentReceiptStatus::Applied,
			CoopTacticalIntentReceiptReason::None);
		CHECK(harness.client.receiveIntentReceipt(
			terminal.data(), terminal.size()) ==
				FullEngineCoopClientResult::Success &&
			harness.client.outstandingCommandId() == 0 &&
			harness.client.nextExpectedCommandId() == command + 1 &&
			harness.client.lastIntentReceipt().status ==
				CoopTacticalIntentReceiptStatus::Applied,
			"terminal receipt monotonically advances and unlocks");
		++command;
	}

	harness.wire.reenterClient = &harness.client;
	harness.wire.reenterOnSend = true;
	CHECK(harness.client.sendIntent(TacticalEntityId{1, 1},
		StopTacticalIntent{}) == FullEngineCoopClientResult::Success &&
		harness.wire.reentrantResult ==
			FullEngineCoopClientResult::InvalidState &&
		harness.client.outstandingCommandId() == command,
		"wire callbacks cannot reenter and overfill the one-command queue");
}

void TestNativeAttackCancellationUnlocksWithoutReplay()
{
	Harness harness; const auto configuration = Configuration();
	const auto peer = Identity(0x20); const auto token = Token(0x70);
	ReachBaseline(harness, configuration, 225, peer, token);
	Activate(harness, 225, 10);
	CHECK(harness.client.sendIntent(TacticalEntityId{1, 1},
		AimedFirearmAttackTacticalIntent{TacticalEntityId{7, 3}, 2}) == FullEngineCoopClientResult::Success,
		"native-cancellation fixture submits one exact firearm intent");
	const auto state = harness.client.acceptedState();
	const auto queued = ReceiptBytes(state, peer, 10, 11, CoopTacticalIntentReceiptStatus::Queued,
		CoopTacticalIntentReceiptReason::None);
	CHECK(harness.client.receiveIntentReceipt(queued.data(), queued.size()) == FullEngineCoopClientResult::Success &&
		harness.client.outstandingCommandId() == 10, "dispatch acknowledgement keeps the shot outstanding");
	const auto cancelled = ReceiptBytes(state, peer, 10, 11, CoopTacticalIntentReceiptStatus::Cancelled,
		CoopTacticalIntentReceiptReason::NativeAttackInterrupted);
	const auto sends = harness.wire.messages.size();
	CHECK(harness.client.receiveIntentReceipt(cancelled.data(), cancelled.size()) == FullEngineCoopClientResult::Success &&
		harness.client.outstandingCommandId() == 0 && harness.client.nextExpectedCommandId() == 11 &&
		harness.client.lastIntentReceipt().reason == CoopTacticalIntentReceiptReason::NativeAttackInterrupted &&
		harness.wire.messages.size() == sends, "native cancellation releases input without automatically retrying the shot");
	CHECK(harness.client.receiveIntentReceipt(cancelled.data(), cancelled.size()) == FullEngineCoopClientResult::Success &&
		harness.client.nextExpectedCommandId() == 11 && harness.wire.messages.size() == sends,
		"exact cancelled receipt replay is idempotent");
	CHECK(harness.client.sendIntent(TacticalEntityId{1, 1}, StopTacticalIntent{}) == FullEngineCoopClientResult::Success &&
		harness.client.outstandingCommandId() == 11 && harness.wire.messages.size() == sends + 1,
		"a later player choice gets a fresh command identity");
}

void TestNotBaselineReadyRetriesTheSameCommand()
{
	Harness harness;
	const FullEngineCoopClientConfiguration configuration = Configuration();
	const PeerIdentity peer = Identity(0x31);
	const ReconnectToken token = Token(0x61);
	ReachBaseline(harness, configuration, 300, peer, token);
	harness.wire.messages.clear();
	Activate(harness, 300, 10, 21, 4, 5);
	harness.wire.messages.clear();
	const TacticalEntityId actor{1, 1};
	CHECK(harness.client.sendIntent(actor, ReloadTacticalIntent{}) == FullEngineCoopClientResult::Success,
		"a command goes out");
	const CoopTacticalStateIdentity state = harness.client.acceptedState();
	auto lastIntent = [&](std::uint64_t command) {
		TacticalIntent decoded;
		return harness.wire.messages.back().name == CoopTacticalIntentMessageName &&
			DecodeTacticalIntent(harness.wire.messages.back().bytes, decoded) == TacticalIntentCodecResult::Success &&
			decoded.commandId == command && decoded.actor == actor &&
			KindOf(decoded.payload) == TacticalIntentKind::Reload;
	};
	for (std::uint64_t command = 10; command < 13; ++command)
	{
		const CoopTacticalIntentReceiptBytes refused = ReceiptBytes(state, peer, command, command + 1,
			CoopTacticalIntentReceiptStatus::Rejected, CoopTacticalIntentReceiptReason::NotBaselineReady);
		CHECK(harness.client.receiveIntentReceipt(refused.data(), refused.size()) ==
				FullEngineCoopClientResult::Success &&
			!harness.client.retryPending() && lastIntent(command + 1),
			"a refusal that only says the view was behind sends the same command again, as the next command");
		CHECK(harness.client.outstandingCommandId() == 10 && !harness.client.hasLastIntentReceipt(),
			"the player still waits for the same order, and is not told of a refusal in between");
	}
	const std::size_t sent = harness.wire.messages.size();
	const CoopTacticalIntentReceiptBytes last = ReceiptBytes(state, peer, 13, 14,
		CoopTacticalIntentReceiptStatus::Rejected, CoopTacticalIntentReceiptReason::NotBaselineReady);
	CHECK(harness.client.receiveIntentReceipt(last.data(), last.size()) == FullEngineCoopClientResult::Success &&
		harness.client.outstandingCommandId() == 0 && harness.wire.messages.size() == sent,
		"after three retries the refusal stands and the lock opens");
	const auto answers = [&](std::uint64_t order, CoopTacticalIntentReceiptReason reason) {
		return harness.client.hasLastIntentReceipt() &&
			harness.client.lastIntentReceipt().commandId == order &&
			harness.client.lastIntentReceipt().nextExpectedCommandId == order + 1 &&
			harness.client.lastIntentReceipt().reason == reason;
	};
	CHECK(answers(10, CoopTacticalIntentReceiptReason::NotBaselineReady),
		"that refusal is shown, under the order's own number");
	CHECK(harness.client.sendIntent(actor, ReloadTacticalIntent{}) == FullEngineCoopClientResult::Success &&
		harness.client.outstandingCommandId() == 14, "a new command gets its own retries");
	const CoopTacticalIntentReceiptBytes plain = ReceiptBytes(state, peer, 14, 15,
		CoopTacticalIntentReceiptStatus::Rejected, CoopTacticalIntentReceiptReason::GameplayRejected);
	const std::size_t beforePlain = harness.wire.messages.size();
	CHECK(harness.client.receiveIntentReceipt(plain.data(), plain.size()) == FullEngineCoopClientResult::Success &&
		harness.client.outstandingCommandId() == 0 && !harness.client.retryPending() &&
		harness.wire.messages.size() == beforePlain, "any other refusal is final");

	// A locked door after one retry: the menu waits for the order's number.
	const auto answer = [&](std::uint64_t command, CoopTacticalIntentReceiptStatus status,
		CoopTacticalIntentReceiptReason reason) {
		const CoopTacticalIntentReceiptBytes bytes = ReceiptBytes(harness.client.acceptedState(),
			peer, command, command + 1, status, reason);
		return harness.client.receiveIntentReceipt(bytes.data(), bytes.size()) ==
			FullEngineCoopClientResult::Success;
	};
	CHECK(harness.client.sendIntent(actor, ReloadTacticalIntent{}) == FullEngineCoopClientResult::Success &&
		harness.client.outstandingCommandId() == 15 &&
		answer(15, CoopTacticalIntentReceiptStatus::Rejected, CoopTacticalIntentReceiptReason::NotBaselineReady) &&
		answers(14, CoopTacticalIntentReceiptReason::GameplayRejected) &&
		answer(16, CoopTacticalIntentReceiptStatus::Queued, CoopTacticalIntentReceiptReason::None) &&
		harness.client.outstandingCommandId() == 15 &&
		answers(15, CoopTacticalIntentReceiptReason::None) &&
		answer(15, CoopTacticalIntentReceiptStatus::Rejected, CoopTacticalIntentReceiptReason::NotBaselineReady) &&
		answers(15, CoopTacticalIntentReceiptReason::None),
		"a repeated refusal of the first try does not replace the answer to the order");
	CHECK(answer(16, CoopTacticalIntentReceiptStatus::Rejected, CoopTacticalIntentReceiptReason::DoorLocked) &&
		harness.client.outstandingCommandId() == 0 && harness.client.nextExpectedCommandId() == 17 &&
		answers(15, CoopTacticalIntentReceiptReason::DoorLocked),
		"the answer to a re-sent order carries the number it was first sent as");

	// A fresh baseline took the merc away meanwhile: nothing goes out again,
	// and the refusal is the answer.
	const std::vector<std::uint8_t> gap = DeltaBytes(300, 21, 5, 6, 5, 42);
	const std::vector<std::uint8_t> without = BaselineBytes(300, 21, 6, 5, 2, 18, 1);
	CHECK(harness.client.sendIntent(TacticalEntityId{2, 1}, ReloadTacticalIntent{}) ==
			FullEngineCoopClientResult::Success &&
		harness.client.receiveDelta(gap.data(), gap.size()) == FullEngineCoopClientResult::ResyncRequired &&
		harness.client.receiveBaseline(without.data(), without.size()) == FullEngineCoopClientResult::Success &&
		harness.client.assignedActorCount() == 1 && harness.client.outstandingCommandId() == 17,
		"a merc is handed over while their order is under way");
	const std::size_t beforeHandOver = harness.wire.messages.size();
	CHECK(answer(17, CoopTacticalIntentReceiptStatus::Rejected, CoopTacticalIntentReceiptReason::NotBaselineReady) &&
		!harness.client.retryPending() && harness.client.outstandingCommandId() == 0 &&
		harness.wire.messages.size() == beforeHandOver &&
		answers(17, CoopTacticalIntentReceiptReason::NotBaselineReady),
		"a retry that cannot be sent leaves its refusal standing");
}

void TestNoRetryCarriesAnOrderIntoAnotherTurn()
{
	Harness harness;
	const FullEngineCoopClientConfiguration configuration = Configuration();
	const PeerIdentity peer = Identity(0x31);
	ReachBaseline(harness, configuration, 300, peer, Token(0x61));
	Activate(harness, 300, 10, 21, 4, 5);
	CHECK(harness.client.sendIntent(TacticalEntityId{1, 1}, EndTurnTacticalIntent{}) ==
		FullEngineCoopClientResult::Success, "a player ends the turn");
	const CoopTacticalIntentReceiptBytes refused = ReceiptBytes(harness.client.acceptedState(), peer, 10, 11,
		CoopTacticalIntentReceiptStatus::Rejected, CoopTacticalIntentReceiptReason::NotBaselineReady);
	// The other player was first: the next turn arrives before the refusal.
	const std::vector<std::uint8_t> nextTurn = DeltaBytes(300, 21, 4, 5, 6, 40, 5);
	CHECK(harness.client.receiveDelta(nextTurn.data(), nextTurn.size()) == FullEngineCoopClientResult::Success &&
		harness.client.acceptedState().turnSerial == 6, "the turn goes on");
	const std::size_t sent = harness.wire.messages.size();
	CHECK(harness.client.receiveIntentReceipt(refused.data(), refused.size()) == FullEngineCoopClientResult::Success &&
		harness.wire.messages.size() == sent && !harness.client.retryPending() &&
		harness.client.outstandingCommandId() == 0 && harness.client.hasLastIntentReceipt() &&
		harness.client.lastIntentReceipt().reason == CoopTacticalIntentReceiptReason::NotBaselineReady,
		"the late end of turn is not sent into the next one; its refusal is shown");
}

void TestDeltaChainAndOlderReceipt()
{
	Harness harness;
	const FullEngineCoopClientConfiguration configuration = Configuration();
	const PeerIdentity peer = Identity(0x30);
	const ReconnectToken token = Token(0x60);
	ReachBaseline(harness, configuration, 300, peer, token);
	harness.wire.messages.clear();
	Activate(harness, 300, 10, 21, 4, 5);
	harness.wire.messages.clear();

	CHECK(harness.client.sendIntent(TacticalEntityId{1, 1},
		StopTacticalIntent{}) == FullEngineCoopClientResult::Success,
		"intent can precede later authoritative deltas");
	const CoopTacticalStateIdentity receiptState =
		harness.client.acceptedState();
	const std::vector<std::uint8_t> delta =
		DeltaBytes(300, 21, 4, 7, 5, 40);
	CHECK(harness.client.receiveDelta(delta.data(), delta.size()) ==
		FullEngineCoopClientResult::Success &&
		harness.replica.deltaCalls == 1 &&
		harness.replica.deltaOrder < harness.wire.messages.back().order &&
		harness.client.acceptedState().revision == 7,
		"gap-free delta commits before its exact ACK");
	CoopTacticalDeltaAck deltaAck;
	CHECK(DecodeCoopTacticalDeltaAck(harness.wire.messages.back().bytes.data(),
		harness.wire.messages.back().bytes.size(), deltaAck) ==
		CoopTacticalCodecResult::Success && deltaAck.deltaId == 40 &&
		deltaAck.state.revision == 7 && deltaAck.peerIdentity == peer,
		"delta ACK echoes the committed state and checksum");

	const CoopTacticalIntentReceiptBytes terminal = ReceiptBytes(receiptState,
		peer, 10, 11, CoopTacticalIntentReceiptStatus::Applied,
		CoopTacticalIntentReceiptReason::None);
	CHECK(harness.client.receiveIntentReceipt(
		terminal.data(), terminal.size()) ==
			FullEngineCoopClientResult::Success &&
		harness.client.nextExpectedCommandId() == 11,
		"receipt for an already traversed revision remains valid after ordered deltas");
	CHECK(harness.client.sendIntent(TacticalEntityId{1, 1},
		StopTacticalIntent{}) == FullEngineCoopClientResult::Success &&
		harness.client.outstandingCommandId() == 11,
		"resync fixture retains one outstanding command");

	const std::vector<std::uint8_t> gap =
		DeltaBytes(300, 21, 7, 8, 5, 42);
	CHECK(harness.client.receiveDelta(gap.data(), gap.size()) ==
		FullEngineCoopClientResult::ResyncRequired &&
		harness.client.state() ==
			FullEngineCoopClientState::ResyncRequired &&
		harness.wire.closeCalls == 0 &&
		harness.client.hasAcceptedState() &&
		harness.client.acceptedState().revision == 7 &&
		harness.client.assignedActorCount() == 2 &&
		harness.client.nextExpectedCommandId() == 11 &&
		harness.client.outstandingCommandId() == 11 &&
		harness.wire.messages.back().name ==
			CoopTacticalResyncRequestMessageName &&
		harness.client.sendIntent(TacticalEntityId{1, 1},
			StopTacticalIntent{}) == FullEngineCoopClientResult::InvalidState,
		"delta ID gap requests same-connection resync while retaining state");
	CHECK(harness.client.beginConnection() ==
			FullEngineCoopClientResult::InvalidState &&
		harness.client.resyncPending() &&
		harness.client.hasAcceptedState() &&
		harness.client.acceptedState().revision == 7 &&
		harness.client.outstandingCommandId() == 11,
		"live resync cannot be replaced by a reconnect transition before disconnect");
	CoopTacticalResyncRequest resync;
	CHECK(DecodeCoopTacticalResyncRequest(
		harness.wire.messages.back().bytes.data(),
		harness.wire.messages.back().bytes.size(), resync) ==
			CoopTacticalCodecResult::Success &&
		resync.reason == CoopTacticalResyncReason::DeltaSequenceGap &&
		resync.acceptedBaselineId == 1 && resync.lastAppliedDeltaId == 40 &&
		resync.nextExpectedCommandId == 11,
		"resync request echoes only the last committed checkpoint and cursor");
	const std::size_t messagesBeforeIgnored = harness.wire.messages.size();
	CHECK(harness.client.receiveDelta(gap.data(), gap.size()) ==
			FullEngineCoopClientResult::Success &&
		harness.client.receiveIntentReceipt(terminal.data(), terminal.size()) ==
			FullEngineCoopClientResult::Success &&
		harness.wire.messages.size() == messagesBeforeIgnored,
		"pending resync ignores later deltas and receipts without ACKs or requests");
	const std::vector<std::uint8_t> replacement =
		BaselineBytes(300, 21, 9, 5, 5, 12);
	CHECK(harness.client.receiveBaseline(replacement.data(), replacement.size()) ==
			FullEngineCoopClientResult::Success &&
		harness.client.state() == FullEngineCoopClientState::Active &&
		harness.client.nextExpectedCommandId() == 12 &&
		harness.client.outstandingCommandId() == 11 &&
		harness.wire.messages.back().name == CoopTacticalBaselineAckMessageName,
		"replacement baseline preserves a consumed outstanding command lock");
	const CoopTacticalIntentReceiptBytes recoveredTerminal = ReceiptBytes(
		harness.client.acceptedState(), peer, 11, 12,
		CoopTacticalIntentReceiptStatus::Applied,
		CoopTacticalIntentReceiptReason::None);
	CHECK(harness.client.receiveIntentReceipt(
		recoveredTerminal.data(), recoveredTerminal.size()) ==
			FullEngineCoopClientResult::Success &&
		harness.client.outstandingCommandId() == 0 &&
		harness.client.nextExpectedCommandId() == 12,
		"terminal receipt unlocks the command preserved across resync");
}

void TestReconnectEpochAndExhaustedCursor()
{
	Harness harness;
	const FullEngineCoopClientConfiguration configuration = Configuration();
	const PeerIdentity firstPeer = Identity(0x40);
	const ReconnectToken firstToken = Token(0x70);
	ReachBaseline(harness, configuration, 400, firstPeer, firstToken);
	Activate(harness, 400, 25);
	CHECK(harness.client.sendIntent(TacticalEntityId{1, 1},
		StopTacticalIntent{}) == FullEngineCoopClientResult::Success,
		"pre-reconnect intent sends");
	const CoopTacticalIntentReceiptBytes receipt = ReceiptBytes(
		harness.client.acceptedState(), firstPeer, 25, 26,
		CoopTacticalIntentReceiptStatus::Rejected,
		CoopTacticalIntentReceiptReason::GameplayRejected);
	CHECK(harness.client.receiveIntentReceipt(receipt.data(), receipt.size()) ==
		FullEngineCoopClientResult::Success,
		"terminal rejection consumes its epoch-wide command ID");
	harness.client.disconnect();
	CHECK(harness.client.hasReconnectCredential() &&
		harness.client.nextExpectedCommandId() == 26,
		"disconnect retains credential and epoch-wide command cursor");

	harness.wire.messages.clear();
	ReachAdmission(harness, configuration, 400, false);
	AdmissionRequest reconnect;
	CHECK(DecodeAdmissionRequest(harness.wire.messages.back().bytes.data(),
		harness.wire.messages.back().bytes.size(), reconnect) ==
		DecodeResult::Ok && reconnect.peerIdentity == firstPeer &&
		reconnect.reconnectToken == firstToken,
		"same-epoch reconnect reuses exact credential without exposing it elsewhere");
	const AdmissionResponseBytes accepted =
		ResponseBytes(400, firstPeer, firstToken);
	CHECK(harness.client.receiveAdmissionResponse(
		accepted.data(), accepted.size()) ==
		FullEngineCoopClientResult::Success,
		"same credential re-acknowledges on new transport");
	Activate(harness, 400, 26, 31, 1, 1, 2);

	harness.client.disconnect();
	harness.wire.messages.clear();
	ReachAdmission(harness, configuration, 401, false);
	AdmissionRequest newEpoch;
	CHECK(DecodeAdmissionRequest(harness.wire.messages.back().bytes.data(),
		harness.wire.messages.back().bytes.size(), newEpoch) ==
		DecodeResult::Ok && IsZero(newEpoch.peerIdentity) &&
		IsZero(newEpoch.reconnectToken) &&
		!harness.client.hasReconnectCredential() &&
		harness.client.nextExpectedCommandId() == 1,
		"changed hello epoch clears credential and local cursor");
	const PeerIdentity secondPeer = Identity(0x50);
	const ReconnectToken secondToken = Token(0x80);
	const AdmissionResponseBytes second =
		ResponseBytes(401, secondPeer, secondToken);
	CHECK(harness.client.receiveAdmissionResponse(
		second.data(), second.size()) ==
		FullEngineCoopClientResult::Success,
		"new epoch issues a distinct credential");
	Activate(harness, 401, 0, 41, 1, 1, 3);
	CHECK(harness.client.sendIntent(TacticalEntityId{1, 1},
		StopTacticalIntent{}) ==
		FullEngineCoopClientResult::SequenceExhausted &&
		harness.client.state() == FullEngineCoopClientState::Active,
		"zero baseline cursor is canonical exhaustion and freezes intent emission");
}

void TestNonConsumingReceiptCursors()
{
	const FullEngineCoopClientConfiguration configuration = Configuration();
	const PeerIdentity peer = Identity(0x4a);
	const ReconnectToken token = Token(0x7a);

	{
		Harness harness;
		ReachBaseline(harness, configuration, 425, peer, token);
		Activate(harness, 425, 10);
		CHECK(harness.client.sendIntent(TacticalEntityId{1, 1},
			StopTacticalIntent{}) == FullEngineCoopClientResult::Success,
			"sequence-mismatch fixture sends the local expected command");
		const CoopTacticalIntentReceiptBytes mismatch = ReceiptBytes(
			harness.client.acceptedState(), peer, 10, 7,
			CoopTacticalIntentReceiptStatus::Rejected,
			CoopTacticalIntentReceiptReason::InvalidCommandSequence);
		CHECK(harness.client.receiveIntentReceipt(
			mismatch.data(), mismatch.size()) ==
				FullEngineCoopClientResult::ResyncRequired &&
			harness.client.state() ==
				FullEngineCoopClientState::ResyncRequired &&
			harness.client.nextExpectedCommandId() == 10 &&
			harness.wire.closeCalls == 0 &&
			harness.wire.messages.back().name ==
				CoopTacticalResyncRequestMessageName,
			"non-consuming sequence rejection accepts the authority cursor "
			"shape but fails closed without adopting it");
	}

	{
		Harness harness;
		ReachBaseline(harness, configuration, 426, peer, token);
		Activate(harness, 426,
			(std::numeric_limits<std::uint64_t>::max)());
		CHECK(harness.client.sendIntent(TacticalEntityId{1, 1},
			StopTacticalIntent{}) == FullEngineCoopClientResult::Success,
			"sequence-exhaustion fixture sends the last command ID");
		const CoopTacticalIntentReceiptBytes exhausted = ReceiptBytes(
			harness.client.acceptedState(), peer,
			(std::numeric_limits<std::uint64_t>::max)(), 0,
			CoopTacticalIntentReceiptStatus::Rejected,
			CoopTacticalIntentReceiptReason::InboxSequenceExhausted);
		CHECK(harness.client.receiveIntentReceipt(
			exhausted.data(), exhausted.size()) ==
				FullEngineCoopClientResult::Success &&
			harness.client.state() == FullEngineCoopClientState::Active &&
			harness.client.outstandingCommandId() == 0 &&
			harness.client.nextExpectedCommandId() == 0 &&
			harness.client.sendIntent(TacticalEntityId{1, 1},
				StopTacticalIntent{}) ==
					FullEngineCoopClientResult::SequenceExhausted,
			"canonical exhausted receipt unlocks and permanently freezes intents");
	}

	{
		Harness harness;
		ReachBaseline(harness, configuration, 427, peer, token);
		Activate(harness, 427, 27);
		CHECK(harness.client.sendIntent(TacticalEntityId{1, 1},
			StopTacticalIntent{}) == FullEngineCoopClientResult::Success,
			"authority-exhaustion fixture sends the exact local cursor");
		const CoopTacticalIntentReceiptBytes exhausted = ReceiptBytes(
			harness.client.acceptedState(), peer, 27, 28,
			CoopTacticalIntentReceiptStatus::Rejected,
			CoopTacticalIntentReceiptReason::AuthoritySequenceExhausted);
		CHECK(harness.client.receiveIntentReceipt(
			exhausted.data(), exhausted.size()) ==
				FullEngineCoopClientResult::SequenceExhausted &&
			harness.client.state() == FullEngineCoopClientState::Failed &&
			harness.client.nextExpectedCommandId() == 28 &&
			harness.client.outstandingCommandId() == 0 &&
			harness.client.hasLastIntentReceipt() &&
			harness.client.lastIntentReceipt().reason ==
				CoopTacticalIntentReceiptReason::AuthoritySequenceExhausted &&
			harness.wire.closeCalls == 1,
			"consuming authority exhaustion is retained diagnostically and closes "
			"the unrecoverable active authority");
	}
}

void TestExplicitCredentialAbandonRetry()
{
	const FullEngineCoopClientConfiguration configuration = Configuration();
	const PeerIdentity oldPeer = Identity(0x44);
	const ReconnectToken oldToken = Token(0x74);
	const PeerIdentity newPeer = Identity(0x54);
	const ReconnectToken newToken = Token(0x84);

	{
		Harness harness;
		ReachBaseline(harness, configuration, 425, oldPeer, oldToken);
		Activate(harness, 425, 26);
		harness.client.disconnect();
		harness.wire.messages.clear();
		ReachAdmission(harness, configuration, 425, false);
		const AdmissionResponseBytes unknown = ResponseBytes(
			425, oldPeer, oldToken, AdmissionRejectReason::UnknownPeer);
		CHECK(harness.client.receiveAdmissionResponse(
			unknown.data(), unknown.size()) ==
				FullEngineCoopClientResult::Success &&
			harness.client.state() == FullEngineCoopClientState::Admission &&
			harness.client.hasReconnectCredential() &&
			harness.client.nextExpectedCommandId() == 26 &&
			harness.wire.messages.back().name ==
				CoopAdmissionCredentialAbandonMessageName,
			"exact UnknownPeer offers an explicit same-transport abandonment");
		AdmissionCredentialAbandon abandonment;
		CHECK(DecodeAdmissionCredentialAbandon(
			harness.wire.messages.back().bytes.data(),
			harness.wire.messages.back().bytes.size(), abandonment) ==
				DecodeResult::Ok &&
			abandonment.sessionEpoch == 425 &&
			abandonment.runtimeFingerprint ==
				configuration.runtimeFingerprint &&
			abandonment.contentManifestSha256 ==
				configuration.contentManifestSha256 &&
			abandonment.peerIdentity == oldPeer &&
			abandonment.reconnectToken == oldToken,
			"client explicitly echoes only the rejected credential contract");

		const AdmissionResponseBytes replacement =
			ResponseBytes(425, newPeer, newToken);
		CHECK(harness.client.receiveAdmissionResponse(
			replacement.data(), replacement.size()) ==
				FullEngineCoopClientResult::Success &&
			harness.client.state() ==
				FullEngineCoopClientState::AwaitingBaseline &&
			harness.client.peerIdentity() == newPeer &&
			harness.client.nextExpectedCommandId() == 1 &&
			harness.wire.messages.back().name == CoopAdmissionAckMessageName,
			"fresh response replaces stale credentials and resets epoch-wide state");
		AdmissionAck acknowledgement;
		CHECK(DecodeAdmissionAck(harness.wire.messages.back().bytes.data(),
			harness.wire.messages.back().bytes.size(), acknowledgement) ==
				DecodeResult::Ok && acknowledgement.peerIdentity == newPeer &&
			acknowledgement.reconnectToken == newToken,
			"client ACKs only the newly issued credential");
	}

	{
		// The connection breaks while the player's own shot is in the air.
		Harness harness;
		ReachBaseline(harness, configuration, 424, oldPeer, oldToken);
		Activate(harness, 424, 10);
		CHECK(harness.client.sendIntent(TacticalEntityId{1, 1},
			AimedFirearmAttackTacticalIntent{TacticalEntityId{7, 3}, 2}) == FullEngineCoopClientResult::Success, "a shot is ordered");
		const auto queued = ReceiptBytes(harness.client.acceptedState(), oldPeer, 10, 11,
			CoopTacticalIntentReceiptStatus::Queued, CoopTacticalIntentReceiptReason::None);
		CHECK(harness.client.receiveIntentReceipt(queued.data(), queued.size()) == FullEngineCoopClientResult::Success &&
			harness.client.hasLastIntentReceipt(), "and the server says it is under way");
		harness.client.transportDisconnected();
		CHECK(!harness.client.hasLastIntentReceipt() && harness.client.outstandingCommandId() == 0,
			"nothing of it is left to wait for after the connection is lost");
	}

	{
		Harness harness;
		ReachBaseline(harness, configuration, 425, oldPeer, oldToken);
		const auto other = ResponseBytes(425, Identity(0x70), oldToken, AdmissionRejectReason::PlaysFromElsewhere);
		const auto old = ResponseBytes(424, oldPeer, oldToken, AdmissionRejectReason::PlaysFromElsewhere);
		const auto wrong = ResponseBytes(425, oldPeer, oldToken, AdmissionRejectReason::PlayerAlreadyConnected);
		for (const auto* bytes : {&other, &old, &wrong})
			CHECK(harness.client.receiveAdmissionResponse(bytes->data(), bytes->size()) ==
				FullEngineCoopClientResult::InvalidState && harness.client.seated(),
				"only the exact words about this player's own seat end a game that is on");
		const auto elsewhere = ResponseBytes(425, oldPeer, oldToken, AdmissionRejectReason::PlaysFromElsewhere);
		CHECK(harness.client.receiveAdmissionResponse(elsewhere.data(), elsewhere.size()) ==
				FullEngineCoopClientResult::AdmissionRejected &&
			harness.client.state() == FullEngineCoopClientState::Failed &&
			harness.client.lastAdmissionRejectReason() == AdmissionRejectReason::PlaysFromElsewhere,
			"a player whose seat went to another computer stays away and can say why");
	}

	{
		Harness harness;
		ReachBaseline(harness, configuration, 426, oldPeer, oldToken);
		harness.client.transportDisconnected();
		harness.wire.messages.clear();
		ReachAdmission(harness, configuration, 426, false);
		const AdmissionResponseBytes wrongToken = ResponseBytes(
			426, oldPeer, oldToken,
			AdmissionRejectReason::InvalidReconnectToken);
		CHECK(harness.client.receiveAdmissionResponse(
			wrongToken.data(), wrongToken.size()) ==
				FullEngineCoopClientResult::AdmissionRejected &&
			harness.client.state() == FullEngineCoopClientState::Failed &&
			harness.wire.messages.size() == 1,
			"arbitrary reconnect rejection never silently falls back to fresh join");
	}

	{
		Harness harness;
		ReachBaseline(harness, configuration, 427, oldPeer, oldToken);
		harness.client.transportDisconnected();
		harness.wire.messages.clear();
		ReachAdmission(harness, configuration, 427, false);
		const AdmissionResponseBytes forged = ResponseBytes(
			427, Identity(0x70), oldToken,
			AdmissionRejectReason::UnknownPeer);
		CHECK(harness.client.receiveAdmissionResponse(
			forged.data(), forged.size()) ==
				FullEngineCoopClientResult::AdmissionRejected &&
			harness.wire.messages.size() == 1,
			"UnknownPeer must echo the exact rejected identity before reset");
	}

	{
		Harness harness;
		ReachBaseline(harness, configuration, 428, oldPeer, oldToken);
		harness.client.transportDisconnected();
		harness.wire.messages.clear();
		ReachAdmission(harness, configuration, 428, false);
		const AdmissionResponseBytes unknown = ResponseBytes(
			428, oldPeer, oldToken, AdmissionRejectReason::UnknownPeer);
		CHECK(harness.client.receiveAdmissionResponse(
			unknown.data(), unknown.size()) ==
				FullEngineCoopClientResult::Success,
			"one explicit abandonment attempt starts");
		const std::size_t afterAbandon = harness.wire.messages.size();
		CHECK(harness.client.receiveAdmissionResponse(
			unknown.data(), unknown.size()) ==
				FullEngineCoopClientResult::AdmissionRejected &&
			harness.wire.messages.size() == afterAbandon,
			"abandonment response cannot recursively trigger another fallback");
	}

	{
		Harness harness;
		ReachBaseline(harness, configuration, 429, oldPeer, oldToken);
		harness.client.transportDisconnected();
		harness.wire.messages.clear();
		ReachAdmission(harness, configuration, 429, false);
		const AdmissionResponseBytes unknown = ResponseBytes(
			429, oldPeer, oldToken, AdmissionRejectReason::UnknownPeer);
		CHECK(harness.client.receiveAdmissionResponse(
			unknown.data(), unknown.size()) ==
				FullEngineCoopClientResult::Success,
			"stale-reuse fixture starts explicit abandonment");
		const AdmissionResponseBytes reused =
			ResponseBytes(429, oldPeer, oldToken);
		CHECK(harness.client.receiveAdmissionResponse(
			reused.data(), reused.size()) ==
				FullEngineCoopClientResult::InvalidMessage &&
			harness.client.state() == FullEngineCoopClientState::Failed,
			"replacement response must contain independently fresh bearer values");
	}

	{
		// 7.3: with a key the player stays themselves, the bearer must be new.
		FullEngineCoopClientConfiguration keyed = configuration;
		for (std::size_t index = 0; index < keyed.playerKey.size(); ++index)
			keyed.playerKey[index] = static_cast<std::uint8_t>(0xc0u + index);
		for (const bool freshBearer : {true, false})
		{
			Harness harness;
			ReachAdmission(harness, keyed, 430);
			AdmissionRequest join;
			CHECK(DecodeAdmissionRequest(harness.wire.messages.back().bytes.data(),
				harness.wire.messages.back().bytes.size(), join) == DecodeResult::Ok &&
				join.playerKey == keyed.playerKey && IsZero(join.peerIdentity),
				"a first join says which player this is");
			const AdmissionResponseBytes accepted = ResponseBytes(430, oldPeer, oldToken);
			CHECK(harness.client.receiveAdmissionResponse(accepted.data(), accepted.size()) ==
				FullEngineCoopClientResult::Success, "the keyed player is admitted");
			harness.client.transportDisconnected();
			harness.wire.messages.clear();
			ReachAdmission(harness, keyed, 430, false);
			CHECK(DecodeAdmissionRequest(harness.wire.messages.back().bytes.data(),
				harness.wire.messages.back().bytes.size(), join) == DecodeResult::Ok &&
				join.playerKey == keyed.playerKey && join.peerIdentity == oldPeer,
				"a reconnect says so too");
			const AdmissionResponseBytes unknown = ResponseBytes(
				430, oldPeer, oldToken, AdmissionRejectReason::UnknownPeer);
			CHECK(harness.client.receiveAdmissionResponse(unknown.data(), unknown.size()) ==
				FullEngineCoopClientResult::Success, "the unknown credential is given up");
			AdmissionCredentialAbandon abandonment;
			CHECK(DecodeAdmissionCredentialAbandon(harness.wire.messages.back().bytes.data(),
				harness.wire.messages.back().bytes.size(), abandonment) == DecodeResult::Ok &&
				abandonment.playerKey == keyed.playerKey, "but not the player");
			const AdmissionResponseBytes again = ResponseBytes(430, oldPeer, freshBearer ? newToken : oldToken);
			CHECK(harness.client.receiveAdmissionResponse(again.data(), again.size()) ==
				(freshBearer ? FullEngineCoopClientResult::Success : FullEngineCoopClientResult::InvalidMessage) &&
				(!freshBearer || harness.client.peerIdentity() == oldPeer),
				"the same player under a new bearer is accepted, the old bearer never");
		}
		for (const bool withKey : {true, false})
		{
			Harness harness;
			const FullEngineCoopClientConfiguration& used = withKey ? keyed : configuration;
			ReachBaseline(harness, used, 431, oldPeer, oldToken);
			harness.client.transportDisconnected();
			ReachAdmission(harness, used, 431, false);
			const AdmissionResponseBytes renewed = ResponseBytes(431, oldPeer, newToken);
			CHECK(harness.client.receiveAdmissionResponse(renewed.data(), renewed.size()) ==
				(withKey ? FullEngineCoopClientResult::Success : FullEngineCoopClientResult::InvalidMessage),
				"only a player with a key can come back under a new bearer");
			AdmissionAck acknowledgement;
			CHECK(!withKey || (DecodeAdmissionAck(harness.wire.messages.back().bytes.data(),
				harness.wire.messages.back().bytes.size(), acknowledgement) == DecodeResult::Ok &&
				acknowledgement.reconnectToken == newToken), "and confirms the new one");
		}
	}
}

void TestBaselineSupersedesOutstandingReceipt()
{
	Harness harness;
	const FullEngineCoopClientConfiguration configuration = Configuration();
	const PeerIdentity peer = Identity(0x55);
	const ReconnectToken token = Token(0x85);
	ReachBaseline(harness, configuration, 450, peer, token);
	Activate(harness, 450, 8, 45, 3, 4);
	CHECK(harness.client.sendIntent(TacticalEntityId{1, 1},
		StopTacticalIntent{}) == FullEngineCoopClientResult::Success,
		"receipt-rebase fixture has an outstanding command");
	const CoopTacticalStateIdentity oldState =
		harness.client.acceptedState();
	const CoopTacticalIntentReceiptBytes queued = ReceiptBytes(oldState,
		peer, 8, 9, CoopTacticalIntentReceiptStatus::Queued,
		CoopTacticalIntentReceiptReason::None);
	CHECK(harness.client.receiveIntentReceipt(queued.data(), queued.size()) ==
		FullEngineCoopClientResult::Success &&
		harness.client.outstandingCommandId() == 8,
		"queued outcome initially retains the command lock");

	const std::vector<std::uint8_t> newerBaseline =
		BaselineBytes(450, 45, 4, 4, 2, 9);
	CHECK(harness.client.receiveBaseline(newerBaseline.data(),
		newerBaseline.size()) == FullEngineCoopClientResult::Success &&
		harness.client.outstandingCommandId() == 8 &&
		harness.client.nextExpectedCommandId() == 9 &&
		harness.client.acceptedState().revision == 4,
		"new baseline advances the cursor but preserves the consumed command lock");
	CHECK(harness.client.receiveIntentReceipt(queued.data(), queued.size()) ==
		FullEngineCoopClientResult::Success,
		"already-consumed queued receipt replay is idempotent");

	const CoopTacticalIntentReceiptBytes terminal = ReceiptBytes(oldState,
		peer, 8, 9, CoopTacticalIntentReceiptStatus::Applied,
		CoopTacticalIntentReceiptReason::None);
	CHECK(harness.client.receiveIntentReceipt(
		terminal.data(), terminal.size()) ==
			FullEngineCoopClientResult::Success &&
		harness.client.outstandingCommandId() == 0 &&
		harness.client.nextExpectedCommandId() == 9 &&
		harness.client.acceptedState().revision == 4 &&
		harness.client.receiveIntentReceipt(
			terminal.data(), terminal.size()) ==
				FullEngineCoopClientResult::Success,
		"late terminal receipt and its exact replay cannot move state backward");

	const CoopTacticalIntentReceiptBytes conflicting = ReceiptBytes(oldState,
		peer, 8, 9, CoopTacticalIntentReceiptStatus::Rejected,
		CoopTacticalIntentReceiptReason::GameplayRejected);
	CHECK(harness.client.receiveIntentReceipt(
		conflicting.data(), conflicting.size()) ==
			FullEngineCoopClientResult::InvalidMessage &&
		harness.client.state() == FullEngineCoopClientState::Failed,
		"conflicting retained receipt fails closed");

	Harness unconsumed;
	ReachBaseline(unconsumed, configuration, 451, peer, token);
	Activate(unconsumed, 451, 8, 46, 3, 4);
	CHECK(unconsumed.client.sendIntent(TacticalEntityId{1, 1},
		StopTacticalIntent{}) == FullEngineCoopClientResult::Success,
		"unconsumed replacement fixture has an outstanding command");
	const std::vector<std::uint8_t> unchangedCursorBaseline =
		BaselineBytes(451, 46, 4, 4, 2, 8);
	CHECK(!unconsumed.client.hasLastIntentReceipt() &&
		unconsumed.client.receiveBaseline(unchangedCursorBaseline.data(),
			unchangedCursorBaseline.size()) ==
			FullEngineCoopClientResult::Success &&
		unconsumed.client.outstandingCommandId() == 0 &&
		unconsumed.client.nextExpectedCommandId() == 8,
		"unchanged replacement cursor proves non-consumption and safely unlocks retry");
	const CoopTacticalIntentReceipt lost = unconsumed.client.lastIntentReceipt();
	CoopTacticalIntentReceiptBytes lostBytes{};
	CHECK(unconsumed.client.hasLastIntentReceipt() && lost.commandId == 8 &&
		lost.status == CoopTacticalIntentReceiptStatus::Rejected &&
		lost.reason == CoopTacticalIntentReceiptReason::NotBaselineReady &&
		lost.state.revision == 4 && lost.peerIdentity == peer &&
		EncodeCoopTacticalIntentReceipt(lost, lostBytes) == CoopTacticalCodecResult::Success,
		"the player is told that the order the authority threw away was not carried out");
	CHECK(unconsumed.client.sendIntent(TacticalEntityId{1, 1},
			StopTacticalIntent{}) == FullEngineCoopClientResult::Success &&
		unconsumed.client.outstandingCommandId() == 8 &&
		!unconsumed.client.hasLastIntentReceipt(),
		"the next order has the same number, and the old refusal is not its answer");
}

void TestNewWorldBaselineRetiresOldOutstandingCommand()
{
	Harness harness;
	const FullEngineCoopClientConfiguration configuration = Configuration();
	const PeerIdentity peer = Identity(0x57);
	const ReconnectToken token = Token(0x87);
	ReachBaseline(harness, configuration, 452, peer, token);
	Activate(harness, 452, 8, 46, 3, 4);
	CHECK(harness.client.sendIntent(TacticalEntityId{1, 1},
		StopTacticalIntent{}) == FullEngineCoopClientResult::Success,
		"new-world fixture has an outstanding old-world command");
	const CoopTacticalStateIdentity oldState = harness.client.acceptedState();

	const std::vector<std::uint8_t> newWorldBaseline =
		BaselineBytes(452, 47, 1, 1, 2, 9);
	CHECK(harness.client.receiveBaseline(newWorldBaseline.data(),
			newWorldBaseline.size()) == FullEngineCoopClientResult::Success &&
		harness.client.acceptedState().worldGeneration == 47 &&
		harness.client.nextExpectedCommandId() == 9 &&
		harness.client.outstandingCommandId() == 0,
		"new world adopts the authoritative cursor without retaining an old-world lock");

	const CoopTacticalIntentReceiptBytes oldTerminal = ReceiptBytes(oldState,
		peer, 8, 9, CoopTacticalIntentReceiptStatus::Applied,
		CoopTacticalIntentReceiptReason::None);
	CHECK(harness.client.receiveIntentReceipt(
			oldTerminal.data(), oldTerminal.size()) ==
			FullEngineCoopClientResult::Success &&
		harness.client.state() == FullEngineCoopClientState::Active &&
		harness.client.acceptedState().worldGeneration == 47 &&
		harness.client.nextExpectedCommandId() == 9 &&
		harness.client.outstandingCommandId() == 0,
		"late old-world terminal receipt is idempotent after the generation barrier");
}

void TestVoluntarySelfRetirementAndReconnectReplay()
{
	const PeerIdentity peer = Identity(0x66);
	const ReconnectToken token = Token(0x96);

	{
		RecordingCredentialStore store;
		Harness harness(&store);
		store.clock = &harness.clock;
		FullEngineCoopClientConfiguration configuration = Configuration();
		configuration.expectedSessionEpoch = 480;
		configuration.durableReconnectCredentialRequired = true;
		ReachBaseline(harness, configuration, 480, peer, token);
		Activate(harness, 480, 9);
		harness.wire.messages.clear();
		CHECK(harness.client.requestSelfRetirement() ==
				FullEngineCoopClientResult::Success &&
			harness.client.state() == FullEngineCoopClientState::Retiring &&
			harness.client.selfRetirementPending() &&
			harness.client.selfRetirementRequestId() == 1 &&
			harness.wire.messages.size() == 1 &&
			harness.wire.messages.back().name ==
				CoopAdmissionSelfRetirementRequestMessageName,
			"active client emits one bounded self-only retirement request");
		AdmissionSelfRetirementRequest request;
		CHECK(DecodeAdmissionSelfRetirementRequest(
			harness.wire.messages.back().bytes.data(),
			harness.wire.messages.back().bytes.size(), request) ==
				DecodeResult::Ok && request.sessionEpoch == 480 &&
			request.requestId == 1,
			"retirement request carries only epoch and exact request ID");
		CHECK(harness.client.sendIntent(TacticalEntityId{1, 1},
			StopTacticalIntent{}) == FullEngineCoopClientResult::InvalidState,
			"Retiring client cannot submit more gameplay intents");

		const AdmissionSelfRetirementResultBytes refused =
			RetirementResultBytes(480, 1, peer,
				AdmissionSelfRetirementResultCode::TombstoneCapacityReached);
		CHECK(harness.client.receiveSelfRetirementResult(
				refused.data(), refused.size()) ==
					FullEngineCoopClientResult::SelfRetirementRejected &&
			harness.client.state() == FullEngineCoopClientState::Active &&
			harness.client.hasReconnectCredential() && store.retireCalls == 0,
			"precommit capacity refusal restores play without retiring bearer");

		CHECK(harness.client.requestSelfRetirement() ==
			FullEngineCoopClientResult::Success &&
			harness.client.selfRetirementRequestId() == 2,
			"a later voluntary attempt receives a distinct request ID");
		const AdmissionSelfRetirementResultBytes completed =
			RetirementResultBytes(480, 2, peer);
		CHECK(harness.client.receiveSelfRetirementResult(
				completed.data(), completed.size()) ==
					FullEngineCoopClientResult::CredentialRetired &&
			store.retireCalls == 1 && store.retireOrder < harness.wire.closeOrder &&
			harness.client.state() == FullEngineCoopClientState::Retired &&
			!harness.client.hasReconnectCredential() &&
			!harness.client.selfRetirementPending() &&
			harness.client.beginConnection() ==
				FullEngineCoopClientResult::InvalidState,
			"exact postcommit result durably marks the bearer retired before clean terminal stop");
	}

	{
		Harness harness;
		const FullEngineCoopClientConfiguration configuration = Configuration();
		ReachBaseline(harness, configuration, 481, peer, token);
		Activate(harness, 481, 3);
		CHECK(harness.client.requestSelfRetirement() ==
			FullEngineCoopClientResult::Success,
			"dropped-request fixture queues the original leave request");
		harness.client.transportDisconnected();
		CHECK(harness.client.state() == FullEngineCoopClientState::Disconnected &&
			harness.client.selfRetirementPending() &&
			harness.client.selfRetirementRequestId() == 1,
			"same-process disconnect retains exact leave intent in RAM");
		harness.wire.messages.clear();
		ReachAdmission(harness, configuration, 481, false);
		const AdmissionResponseBytes accepted = ResponseBytes(481, peer, token);
		CHECK(harness.client.receiveAdmissionResponse(
				accepted.data(), accepted.size()) ==
					FullEngineCoopClientResult::Success &&
			harness.client.state() == FullEngineCoopClientState::Retiring &&
			harness.wire.messages.size() == 3 &&
			harness.wire.messages[1].name == CoopAdmissionAckMessageName &&
			harness.wire.messages[2].name ==
				CoopAdmissionSelfRetirementRequestMessageName,
			"normal reconnect ACK precedes replay when server never captured leave");
		AdmissionSelfRetirementRequest replay;
		CHECK(DecodeAdmissionSelfRetirementRequest(
			harness.wire.messages[2].bytes.data(),
			harness.wire.messages[2].bytes.size(), replay) == DecodeResult::Ok &&
			replay.requestId == 1,
			"reconnect replays the exact request ID instead of resuming gameplay");
		const AdmissionSelfRetirementResultBytes completed =
			RetirementResultBytes(481, 1, peer);
		CHECK(harness.client.receiveSelfRetirementResult(
			completed.data(), completed.size()) ==
				FullEngineCoopClientResult::CredentialRetired,
			"replayed request accepts its exact committed result once");
	}

	{
		Harness harness;
		const FullEngineCoopClientConfiguration configuration = Configuration();
		ReachBaseline(harness, configuration, 482, peer, token);
		Activate(harness, 482, 1);
		CHECK(harness.client.requestSelfRetirement() ==
			FullEngineCoopClientResult::Success,
			"pending reconnect fixture starts retirement");
		harness.client.transportDisconnected();
		harness.wire.messages.clear();
		ReachAdmission(harness, configuration, 482, false);
		const AdmissionResponseBytes pending = ResponseBytes(482, peer, token,
			AdmissionRejectReason::CredentialRetirementPending);
		CHECK(harness.client.receiveAdmissionResponse(
				pending.data(), pending.size()) ==
					FullEngineCoopClientResult::CredentialRetirementPending &&
			harness.client.state() == FullEngineCoopClientState::Disconnected &&
			harness.client.hasReconnectCredential() &&
			harness.client.selfRetirementRequestId() == 1,
			"server Pending response never reauthorizes gameplay or retires storage early");
		ReachAdmission(harness, configuration, 482, false);
		const AdmissionResponseBytes retired = ResponseBytes(482, peer, token,
			AdmissionRejectReason::CredentialRetired);
		CHECK(harness.client.receiveAdmissionResponse(
				retired.data(), retired.size()) ==
					FullEngineCoopClientResult::CredentialRetired &&
			harness.client.state() == FullEngineCoopClientState::Retired &&
			!harness.client.hasReconnectCredential(),
			"lost direct result converges through bearer-authenticated retirement");
	}

	{
		RecordingCredentialStore store;
		store.failRetire = true;
		Harness harness(&store);
		store.clock = &harness.clock;
		FullEngineCoopClientConfiguration configuration = Configuration();
		configuration.expectedSessionEpoch = 483;
		configuration.durableReconnectCredentialRequired = true;
		ReachBaseline(harness, configuration, 483, peer, token);
		Activate(harness, 483);
		CHECK(harness.client.requestSelfRetirement() ==
			FullEngineCoopClientResult::Success,
			"marker-publication failure fixture starts retirement");
		const AdmissionSelfRetirementResultBytes completed =
			RetirementResultBytes(483, 1, peer);
		CHECK(harness.client.receiveSelfRetirementResult(
				completed.data(), completed.size()) ==
					FullEngineCoopClientResult::CredentialStorageFailure &&
			store.retireCalls == 1 &&
			harness.client.state() == FullEngineCoopClientState::Failed &&
			harness.client.hasReconnectCredential(),
			"durable marker failure retains bearer evidence and fails closed");
	}
}

void TestAdversarialFailures()
{
	const FullEngineCoopClientConfiguration configuration = Configuration();
	const PeerIdentity peer = Identity(0x60);
	const ReconnectToken token = Token(0x90);

	{
		Harness harness;
		ReachBaseline(harness, configuration, 509, peer, token);
		Activate(harness, 509, 4, 59, 3, 4);
		std::vector<std::uint8_t> corrupt =
			BaselineBytes(509, 59, 4, 4, 2, 4);
		corrupt.back() ^= 0x01u;
		CHECK(harness.client.receiveBaseline(corrupt.data(), corrupt.size()) ==
				FullEngineCoopClientResult::ResyncRequired,
			"replacement baseline checksum failure requests resync");
		CoopTacticalResyncRequest first;
		CHECK(DecodeCoopTacticalResyncRequest(
			harness.wire.messages.back().bytes.data(),
			harness.wire.messages.back().bytes.size(), first) ==
				CoopTacticalCodecResult::Success &&
			first.reason ==
				CoopTacticalResyncReason::PayloadChecksumMismatch,
			"replacement checksum failure reports its precise reason");
		CHECK(harness.client.receiveBaseline(corrupt.data(), corrupt.size()) ==
				FullEngineCoopClientResult::ResyncRequired,
			"checksum failure may retry while replacement is pending");
		CoopTacticalResyncRequest retry;
		CHECK(DecodeCoopTacticalResyncRequest(
			harness.wire.messages.back().bytes.data(),
			harness.wire.messages.back().bytes.size(), retry) ==
				CoopTacticalCodecResult::Success &&
			retry.requestId == first.requestId + 1 &&
			retry.reason ==
				CoopTacticalResyncReason::PayloadChecksumMismatch,
			"pending replacement checksum retry retains precise reason and advances ID");
	}

	{
		Harness harness;
		ReachBaseline(harness, configuration, 500, peer, token);
		const std::vector<std::uint8_t> baseline =
			BaselineBytes(500, 51, 1, 1, 1, 1);
		harness.wire.failNextSend = true;
		CHECK(harness.client.receiveBaseline(baseline.data(), baseline.size()) ==
			FullEngineCoopClientResult::WireFailure &&
			harness.replica.baselineCalls == 1 &&
			harness.client.state() == FullEngineCoopClientState::Failed,
			"baseline ACK failure occurs only after commit and fails closed");
	}

	{
		Harness harness;
		FullEngineCoopClientConfiguration bounded = configuration;
		bounded.maximumInboundWireBytes =
			CoopTacticalIntentReceiptWireSize;
		ReachBaseline(harness, bounded, 501, peer, token);
		const std::vector<std::uint8_t> baseline =
			BaselineBytes(501, 52, 1, 1, 1, 1);
		CHECK(baseline.size() > bounded.maximumInboundWireBytes &&
			harness.client.receiveBaseline(baseline.data(), baseline.size()) ==
				FullEngineCoopClientResult::InvalidMessage &&
			harness.replica.baselineCalls == 0,
			"configured inbound byte ceiling rejects before replica allocation/work");
	}

	{
		Harness harness;
		ReachBaseline(harness, configuration, 502, peer, token);
		Activate(harness, 502, 1, 52, 1, 1);
		harness.replica.rejectBaseline = true;
		const std::vector<std::uint8_t> baseline =
			BaselineBytes(502, 53, 1, 1, 2, 1);
		CHECK(harness.client.receiveBaseline(baseline.data(), baseline.size()) ==
			FullEngineCoopClientResult::ResyncRequired &&
			harness.wire.messages.back().name ==
				CoopTacticalResyncRequestMessageName &&
			harness.wire.closeCalls == 0,
			"replacement baseline rejection requests same-connection retry");
		CoopTacticalResyncRequest resync;
		CHECK(DecodeCoopTacticalResyncRequest(
			harness.wire.messages.back().bytes.data(),
			harness.wire.messages.back().bytes.size(), resync) ==
				CoopTacticalCodecResult::Success &&
			resync.reason == CoopTacticalResyncReason::BaselineRejected,
			"replacement rejection reports its precise resync reason");
		CHECK(harness.client.receiveBaseline(baseline.data(), baseline.size()) ==
				FullEngineCoopClientResult::ResyncRequired &&
			harness.client.receiveBaseline(baseline.data(), baseline.size()) ==
				FullEngineCoopClientResult::ResyncRequired &&
			harness.wire.closeCalls == 0,
			"three bounded resync requests may recover rejected baselines");
		CHECK(harness.client.receiveBaseline(baseline.data(), baseline.size()) ==
				FullEngineCoopClientResult::ResyncRequired &&
			harness.client.state() == FullEngineCoopClientState::Failed &&
			harness.wire.closeCalls == 1,
			"a fourth rejected replacement baseline fails closed");
	}

	{
		Harness harness;
		ReachBaseline(harness, configuration, 503, peer, token);
		Activate(harness, 503, 1, 54, 1, 1);
		harness.replica.reenterClient = &harness.client;
		const std::vector<std::uint8_t> delta =
			DeltaBytes(503, 54, 1, 2, 1, 1);
		CHECK(harness.client.receiveDelta(delta.data(), delta.size()) ==
			FullEngineCoopClientResult::Success &&
			harness.replica.reentrantResult ==
				FullEngineCoopClientResult::InvalidState,
			"passive replica callback cannot reenter intent emission");
	}

	{
		Harness harness;
		ReachBaseline(harness, configuration, 506, peer, token);
		Activate(harness, 506, 8, 56, 3, 4);
		const std::vector<std::uint8_t> staleCursor =
			BaselineBytes(506, 56, 4, 4, 2, 7);
		CHECK(harness.client.receiveBaseline(staleCursor.data(),
			staleCursor.size()) ==
				FullEngineCoopClientResult::ResyncRequired &&
			harness.client.state() ==
				FullEngineCoopClientState::ResyncRequired &&
			harness.replica.baselineCalls == 1,
			"same-epoch baseline cannot move the command cursor backwards");
	}

	{
		Harness harness;
		ReachBaseline(harness, configuration, 507, peer, token);
		Activate(harness, 507, 1, 57, 3, 4);
		const std::vector<std::uint8_t> impossibleTurn =
			DeltaBytes(507, 57, 3, 4, 5, 1);
		CHECK(harness.client.receiveDelta(impossibleTurn.data(),
			impossibleTurn.size()) ==
				FullEngineCoopClientResult::ResyncRequired &&
			harness.replica.deltaCalls == 0,
			"delta turn edge must exactly connect to the accepted turn");
	}

	{
		Harness harness;
		ReachBaseline(harness, configuration, 504, peer, token);
		Activate(harness, 504, 4, 55, 1, 1);
		CHECK(harness.client.sendIntent(TacticalEntityId{1, 1},
			StopTacticalIntent{}) == FullEngineCoopClientResult::Success,
			"receipt mismatch fixture has outstanding command");
		const CoopTacticalIntentReceiptBytes foreign = ReceiptBytes(
			harness.client.acceptedState(), Identity(0x7f), 4, 5,
			CoopTacticalIntentReceiptStatus::Applied,
			CoopTacticalIntentReceiptReason::None);
		CHECK(harness.client.receiveIntentReceipt(
			foreign.data(), foreign.size()) ==
				FullEngineCoopClientResult::InvalidMessage &&
			harness.client.state() == FullEngineCoopClientState::Failed,
			"receipt for foreign identity fails closed without unlocking");
	}

	{
		Harness harness;
		ReachBaseline(harness, configuration, 505, peer, token);
		harness.client.transportDisconnected();
		ReachAdmission(harness, configuration, 505, false);
		const AdmissionResponseBytes substituted = ResponseBytes(
			505, Identity(0x22), Token(0x33));
		CHECK(harness.client.receiveAdmissionResponse(
			substituted.data(), substituted.size()) ==
				FullEngineCoopClientResult::InvalidMessage &&
			harness.client.state() == FullEngineCoopClientState::Failed,
			"same-epoch reconnect refuses credential substitution");
	}
}
}

namespace
{
CoopOwnerInventorySnapshot OwnerInventory(const PeerIdentity& peer, std::uint64_t baseline = 1)
{
	CoopOwnerInventorySnapshot snapshot;
	snapshot.sessionEpoch = 901;
	snapshot.worldGeneration = 11;
	snapshot.baselineId = baseline;
	snapshot.inventoryRevision = 1;
	snapshot.owner = peer;
	snapshot.actor = {1, 1};
	snapshot.usesNewInventory = true;
	snapshot.slots = {{0, 0, 0, 0, CoopInventorySlotSupport::Empty},
		{1, 91, 3, 95, CoopInventorySlotSupport::OrdinarySwappable,
			CoopInventoryStatusKind::MedicalKitPoints, 210}};
	return snapshot;
}

FullEngineCoopClientResult DeliverInventory(Harness& harness, const CoopOwnerInventorySnapshot& snapshot)
{
	std::vector<std::uint8_t> bytes;
	CHECK(EncodeCoopOwnerInventorySnapshot(snapshot, bytes) == CoopInventoryCodecResult::Success,
		"private client fixture encodes");
	return harness.client.receiveOwnerInventory(bytes.data(), bytes.size());
}

void TestPrivateOwnerInventory()
{
	const auto configuration = Configuration();
	const auto peer = Identity(10);
	const auto token = Token(30);
	Harness harness;
	ReachBaseline(harness, configuration, 901, peer, token);
	auto snapshot = OwnerInventory(peer);
	snapshot.groundGrid = 1001;
	snapshot.groundLevel = 0;
	snapshot.groundItems = {{{19, 3}, {0, 45, 2, 93, CoopInventorySlotSupport::OrdinarySwappable,
		CoopInventoryStatusKind::MedicalKitPoints, 170}}};
	snapshot.nearbyLoot = {{1002, 0, false}, {1163, 0, true}};
	CHECK(DeliverInventory(harness, snapshot) == FullEngineCoopClientResult::Success &&
		!harness.client.ownerInventory(snapshot.actor), "pre-baseline private frames cannot activate an inventory view");
	Activate(harness, 901);
	const auto wireCount = harness.wire.messages.size();
	CHECK(DeliverInventory(harness, snapshot) == FullEngineCoopClientResult::Success &&
		harness.client.ownerInventory(snapshot.actor) && *harness.client.ownerInventory(snapshot.actor) == snapshot &&
		harness.replica.baselineCalls == 1 && harness.replica.deltaCalls == 0 && harness.wire.messages.size() == wireCount,
		"private full replacement neither enters public replica nor emits a new ACK protocol");
	auto newer = snapshot;
	newer.inventoryRevision = 2;
	newer.slots[1].resourceTotal = 205;
	newer.nearbyLoot[1].hasMedicalKit = false;
	CHECK(DeliverInventory(harness, newer) == FullEngineCoopClientResult::Success &&
		harness.client.ownerInventory(snapshot.actor) && *harness.client.ownerInventory(snapshot.actor) == newer &&
		harness.client.ownerInventory(snapshot.actor)->slots[1].firstCondition == snapshot.slots[1].firstCondition &&
		harness.client.acceptedState().revision == 2,
		"total-only private replacement copies exact typed metrics without changing first status or public revision");
	CHECK(DeliverInventory(harness, snapshot) == FullEngineCoopClientResult::Success &&
		DeliverInventory(harness, newer) == FullEngineCoopClientResult::Success &&
		*harness.client.ownerInventory(snapshot.actor) == newer,
		"old and identical private frames are harmless idempotent input");
	Activate(harness, 901, 1, 11, 2, 3, 2);
	CHECK(!harness.client.ownerInventory(snapshot.actor) &&
		DeliverInventory(harness, newer) == FullEngineCoopClientResult::Success &&
		!harness.client.ownerInventory(snapshot.actor), "replacement baseline clears private cache and ignores late old-baseline state");
	newer.baselineId = 2;
	CHECK(DeliverInventory(harness, newer) == FullEngineCoopClientResult::Success &&
		harness.client.ownerInventory(newer.actor) && *harness.client.ownerInventory(newer.actor) == newer,
		"same native inventory revision repopulates exact typed resources only under new baseline identity");
	CHECK(harness.client.receiveDelta(nullptr, 0) == FullEngineCoopClientResult::ResyncRequired &&
		!harness.client.ownerInventory(newer.actor) && DeliverInventory(harness, newer) == FullEngineCoopClientResult::Success &&
		!harness.client.ownerInventory(newer.actor), "resync clears owner view and in-flight frames cannot resurrect it");
	Activate(harness, 901, 1, 11, 2, 3, 3);
	newer.baselineId = 3;
	CHECK(DeliverInventory(harness, newer) == FullEngineCoopClientResult::Success, "private resync snapshot commits");
	CHECK(harness.client.requestSelfRetirement() == FullEngineCoopClientResult::Success &&
		!harness.client.ownerInventory(newer.actor), "retiring client hides private controls");
	newer.inventoryRevision = 3;
	newer.slots[1].resourceTotal = 190;
	CHECK(DeliverInventory(harness, newer) == FullEngineCoopClientResult::Success,
		"in-flight private replacement may be retained invisibly while retirement is pending");
	const auto rejected = RetirementResultBytes(901, harness.client.selfRetirementRequestId(), peer,
		AdmissionSelfRetirementResultCode::TombstoneCapacityReached);
	CHECK(harness.client.receiveSelfRetirementResult(rejected.data(), rejected.size()) == FullEngineCoopClientResult::SelfRetirementRejected &&
		harness.client.ownerInventory(newer.actor) && *harness.client.ownerInventory(newer.actor) == newer,
		"rejected retirement restores exact latest private metrics without requiring a never-scheduled resend");
	harness.client.transportDisconnected();
	CHECK(!harness.client.ownerInventory(newer.actor), "disconnect immediately removes private owner state");
	ReachBaseline(harness, configuration, 901, peer, token, false);
	Activate(harness, 901, 1, 11, 2, 3, 4);
	CHECK(!harness.client.ownerInventory(newer.actor), "reconnect does not retain prior private data");
}

void TestPrivateOwnerInventoryRejectsForeignAndConflictingFrames()
{
	for (unsigned scenario = 0; scenario < 14; ++scenario)
	{
		Harness harness;
		const auto peer = Identity(10);
		ReachBaseline(harness, Configuration(), 901, peer, Token(30));
		Activate(harness, 901);
		auto original = OwnerInventory(peer);
		original.groundGrid = 1001;
		original.groundLevel = 0;
		original.groundItems = {{{19, 3}, {0, 45, 2, 93, CoopInventorySlotSupport::OrdinarySwappable,
			CoopInventoryStatusKind::MedicalKitPoints, 170}}};
		original.nearbyLoot = {{1002, 0, false}, {1163, 0, true}};
		CHECK(DeliverInventory(harness, original) == FullEngineCoopClientResult::Success, "private adversarial fixture commits");
		auto invalid = original;
		switch (scenario)
		{
			case 0: invalid.owner = Identity(11); break;
			case 1: ++invalid.sessionEpoch; break;
			case 2: ++invalid.worldGeneration; break;
			case 3: ++invalid.baselineId; break;
			case 4: ++invalid.actor.incarnation; break;
			case 5: invalid.usesNewInventory = false; break;
			case 6: --invalid.slots[1].resourceTotal; break;
			case 7: invalid.slots[1].statusKind = CoopInventoryStatusKind::ToolKitPoints; break;
			case 8: ++invalid.groundGrid; break;
			case 9: invalid.groundLevel = 1;
				for (auto& marker : invalid.nearbyLoot) marker.level = 1;
				break;
			case 10: ++invalid.groundItems[0].id.incarnation; break;
			case 11: --invalid.groundItems[0].summary.resourceTotal; break;
			case 12: ++invalid.inventoryRevision; invalid.nearbyLoot.back().grid = 160 * 160; break;
			case 13: ++invalid.inventoryRevision; invalid.nearbyLoot[0].grid = 1014; break;
		}
		CHECK(DeliverInventory(harness, invalid) != FullEngineCoopClientResult::Success &&
			harness.client.state() == FullEngineCoopClientState::Failed && !harness.client.ownerInventory(original.actor),
			"foreign/future/exact-actor mismatch or same-revision changed mode/typed metrics fails closed and clears owner state");
	}
	// The marks of loot nearby are no part of a revision: an order names only
	// what the merc carries and what lies in reach.
	Harness harness;
	const auto peer = Identity(10);
	ReachBaseline(harness, Configuration(), 901, peer, Token(30));
	Activate(harness, 901);
	auto marked = OwnerInventory(peer);
	marked.groundGrid = 1001;
	marked.groundLevel = 0;
	marked.nearbyLoot = {{1002, 0, false}, {1163, 0, true}};
	CHECK(DeliverInventory(harness, marked) == FullEngineCoopClientResult::Success, "marked fixture commits");
	marked.nearbyLoot.pop_back();
	marked.nearbyLoot[0].hasMedicalKit = true;
	CHECK(DeliverInventory(harness, marked) == FullEngineCoopClientResult::Success &&
		harness.client.ownerInventory(marked.actor) && *harness.client.ownerInventory(marked.actor) == marked,
		"new marks of loot nearby replace the old ones under the same revision");
}
}

namespace
{
CoopCampaignStatus CampaignStatus(std::uint64_t epoch, PeerIdentity leader)
{
	CoopCampaignStatus s;
	s.sessionEpoch = epoch; s.revision = 10; s.worldSeconds = 111600;
	s.phase = CoopCampaignPhase::Tactical; s.timeLeader = leader;
	s.leadershipRevision = 1; s.timeLeaderReady = true; s.readyPeers = 2;
	return s;
}
FullEngineCoopClientResult DeliverStatus(Harness& harness, const CoopCampaignStatus& status)
{
	CoopCampaignStatusBytes bytes;
	CHECK(EncodeCoopCampaignStatus(status, bytes), "client campaign fixture encodes");
	return harness.client.receiveCampaignStatus(bytes.data(), bytes.size());
}
CoopCampaignGroups CampaignGroups(std::uint64_t epoch)
{
	CoopCampaignGroups value; value.sessionEpoch = epoch; value.revision = 10; value.available = true;
	value.groupCount = 1; value.memberCount = 1;
	value.groups[0].id = {2, 12}; value.groups[0].x = 9; value.groups[0].y = 1; value.groups[0].memberCount = 1;
	value.members[0] = {{0, 1}, 238, 0}; return value;
}
FullEngineCoopClientResult DeliverGroups(Harness& harness, const CoopCampaignGroups& value)
{
	CoopCampaignGroupsBytes bytes; std::size_t size = 0;
	CHECK(EncodeCoopCampaignGroups(value, bytes, size), "client group fixture encodes");
	return harness.client.receiveCampaignGroups(bytes.data(), size);
}
CoopCampaignMap CampaignMap(std::uint64_t epoch)
{
	CoopCampaignMap value; value.sessionEpoch = epoch; value.revision = 10; value.available = true;
	value.anyMilitia = true; value.militia[CoopCampaignMapSector(13, 4)] = {7, 3, 1};
	return value;
}
FullEngineCoopClientResult DeliverMap(Harness& harness, const CoopCampaignMap& value)
{
	CoopCampaignMapBytes bytes; std::size_t size = 0;
	CHECK(EncodeCoopCampaignMap(value, bytes, size), "client map fixture encodes");
	return harness.client.receiveCampaignMap(bytes.data(), size);
}
CoopCampaignEconomy CampaignEconomy(std::uint64_t epoch)
{
	CoopCampaignEconomy value; value.sessionEpoch = epoch; value.revision = 10; value.available = true;
	value.balance = 10000; value.mercenaryCount = value.rosterCount = 1; value.mercenaryLimit = 32;
	value.roster[0].actor = {0,1}; value.roster[0].profile = 238; value.roster[0].x = 9; value.roster[0].y = 1;
	return value;
}
CoopCampaignAimQuotes CampaignQuotes(std::uint64_t epoch)
{
	CoopCampaignAimQuotes value; value.sessionEpoch = epoch; value.revision = 10; value.economyRevision = 10; value.available = true;
	value.arrivalMinutes = 1900; value.landingX = 9; value.landingY = 1; value.quoteCount = 1;
	auto& q = value.quotes[0]; q.profile = 0; q.status = CoopCampaignAimQuoteStatus::Available; q.gearAvailable = true;
	q.salary = {100,600,1100}; q.medicalDeposit = 300; q.gearCost = 50; q.total = {400,450,900,950,1400,1450};
	return value;
}
FullEngineCoopClientResult DeliverEconomy(Harness& harness, const CoopCampaignEconomy& value)
{
	CoopCampaignEconomyBytes bytes; std::size_t size = 0;
	CHECK(EncodeCoopCampaignEconomy(value, bytes, size), "client economy fixture encodes");
	return harness.client.receiveCampaignEconomy(bytes.data(), size);
}
FullEngineCoopClientResult DeliverQuotes(Harness& harness, const CoopCampaignAimQuotes& value)
{
	CoopCampaignAimQuotesBytes bytes; std::size_t size = 0;
	CHECK(EncodeCoopCampaignAimQuotes(value, bytes, size), "client quote fixture encodes");
	return harness.client.receiveCampaignAimQuotes(bytes.data(), size);
}
CoopCampaignHireRequest LastHireRequest(const Harness& harness)
{
	CoopCampaignHireRequest request; const auto& wire = harness.wire.messages.back().bytes;
	CHECK(DecodeCoopCampaignHireRequest(wire.data(),wire.size(),request), "core hire request decodes"); return request;
}
FullEngineCoopClientResult DeliverHireResult(Harness& harness, const CoopCampaignHireResult& result)
{
	CoopCampaignHireResultBytes bytes; CHECK(EncodeCoopCampaignHireResult(result,bytes), "client hire receipt fixture encodes");
	return harness.client.receiveCampaignHireResult(bytes.data(),bytes.size());
}
void TestCampaignReceiptsDuringRetirement()
{
	using R = FullEngineCoopClientResult;
	for (unsigned kind = 0; kind < 3; ++kind)
	{
		Harness h; const auto peer = Identity(10);
		ReachBaseline(h, Configuration(), 902, peer, Token(30));
		auto status = CampaignStatus(902, peer); status.phase = CoopCampaignPhase::Strategic;
		auto groups = CampaignGroups(902); auto economy = CampaignEconomy(902); auto quotes = CampaignQuotes(902);
		CHECK(DeliverStatus(h, status) == R::Success && DeliverGroups(h, groups) == R::Success &&
			DeliverEconomy(h, economy) == R::Success && DeliverQuotes(h, quotes) == R::Success,
			"retirement receipt fixture has coherent campaign observations");
		std::vector<std::uint8_t> receipt, unrelated;
		const auto deliver = [&](const std::vector<std::uint8_t>& bytes) {
			return kind == 0 ? h.client.receiveCampaignTimeResult(bytes.data(), bytes.size()) :
				kind == 1 ? h.client.receiveCampaignActionResult(bytes.data(), bytes.size()) :
				h.client.receiveCampaignHireResult(bytes.data(), bytes.size());
		};
		if (kind == 0)
		{
			CHECK(h.client.requestCampaignTime(CoopCampaignTimeAction::Pause) == R::Success, "time receipt fixture submits");
			const auto& sent = h.wire.messages.back().bytes; CoopCampaignTimeRequest request;
			CHECK(DecodeCoopCampaignTimeRequest(sent.data(), sent.size(), request), "time fixture request decodes");
			++status.revision; ++status.timeControlRevision;
			CHECK(DeliverStatus(h, status) == R::Success, "time commit observed");
			CoopCampaignTimeResult result{request, status.timeControlRevision, CoopCampaignTimeOutcome::Applied};
			CoopCampaignTimeResultBytes bytes;
			CHECK(EncodeCoopCampaignTimeResult(result, bytes), "time receipt encodes"); receipt.assign(bytes.begin(), bytes.end());
			++result.request.requestId;
			CHECK(EncodeCoopCampaignTimeResult(result, bytes), "unrelated time receipt encodes"); unrelated.assign(bytes.begin(), bytes.end());
		}
		else if (kind == 1)
		{
			CoopCampaignActionRequest request; request.group = groups.groups[0].id; request.destinationX = 10; request.destinationY = 1;
			CHECK(h.client.requestCampaignAction(request) == R::Success, "action receipt fixture submits");
			const auto& sent = h.wire.messages.back().bytes;
			CHECK(DecodeCoopCampaignActionRequest(sent.data(), sent.size(), request), "action fixture request decodes");
			++status.revision; ++status.timeControlRevision;
			CHECK(DeliverStatus(h, status) == R::Success, "action commit observed");
			CoopCampaignActionResult result{request, status.timeControlRevision, groups.revision, CoopCampaignActionOutcome::Applied, 0};
			CoopCampaignActionResultBytes bytes;
			CHECK(EncodeCoopCampaignActionResult(result, bytes), "action receipt encodes"); receipt.assign(bytes.begin(), bytes.end());
			++result.request.requestId;
			CHECK(EncodeCoopCampaignActionResult(result, bytes), "unrelated action receipt encodes"); unrelated.assign(bytes.begin(), bytes.end());
		}
		else
		{
			CHECK(h.client.requestCampaignHire(0, 7, true) == R::Success, "hire receipt fixture submits");
			CoopCampaignHireResult result; result.request = LastHireRequest(h);
			++status.revision; ++status.timeControlRevision; ++economy.revision; ++quotes.revision; quotes.economyRevision = economy.revision;
			economy.balance -= 950; economy.rosterCount = economy.mercenaryCount = 2;
			economy.roster[1] = economy.roster[0]; economy.roster[1].actor = {5, 7}; economy.roster[1].profile = 0;
			CHECK(DeliverStatus(h, status) == R::Success && DeliverEconomy(h, economy) == R::Success &&
				DeliverQuotes(h, quotes) == R::Success, "hire commit observed");
			result.controlRevision = status.timeControlRevision; result.economyRevision = economy.revision; result.quoteRevision = quotes.revision;
			result.actor = {5, 7}; result.chargedTotal = 950; result.nativeAttempted = true; result.outcome = CoopCampaignHireOutcome::Applied;
			CoopCampaignHireResultBytes bytes;
			CHECK(EncodeCoopCampaignHireResult(result, bytes), "hire receipt encodes"); receipt.assign(bytes.begin(), bytes.end());
			++result.request.requestId;
			CHECK(EncodeCoopCampaignHireResult(result, bytes), "unrelated hire receipt encodes"); unrelated.assign(bytes.begin(), bytes.end());
		}
		CHECK(deliver(receipt) == R::Success && h.client.requestSelfRetirement() == R::Success,
			"settled campaign request permits explicit retirement");
		const auto sent = h.wire.messages.size();
		CHECK(deliver(receipt) == R::Success && h.client.state() == FullEngineCoopClientState::Retiring &&
			!h.client.campaignStatus() && !h.client.campaignGroups() && !h.client.campaignEconomy() &&
			!h.client.campaignAimQuotes() && !h.client.campaignTimeResult() && !h.client.lastCampaignActionResult() &&
			!h.client.lastCampaignHireResult() && h.wire.messages.size() == sent,
			"exact queued campaign receipt cannot interrupt retirement, expose controls or replay an action");
		CHECK(deliver(unrelated) == R::InvalidMessage && h.client.state() == FullEngineCoopClientState::Failed,
			"retirement still rejects an unrequested receipt instead of treating all results as duplicates");
	}
}

void TestCampaignMeanwhileLifecycle()
{
	const auto peer = Identity(20), leader = Identity(10);
	auto status = CampaignStatus(902, leader);
	status.phase = CoopCampaignPhase::Strategic; status.pauseLocked = true;
	status.meanwhile = {8, CoopCampaignMeanwhileScene::FirstBattle};
	Harness client; ReachBaseline(client, Configuration(), 902, peer, Token(30));
	CHECK(DeliverStatus(client, status) == FullEngineCoopClientResult::Success &&
		DeliverGroups(client, CampaignGroups(902)) == FullEngineCoopClientResult::Success &&
		!client.replica.baselineCalls, "ready nonleader observes a scene without tactical ownership");
	CoopCampaignActionRequest request; request.action = CoopCampaignAction::SkipMeanwhile; request.decision = 8;
	CHECK(client.client.requestCampaignAction(request) == FullEngineCoopClientResult::Success && client.client.campaignActionPending(),
		"nonleader submits an explicit native scene skip");
	const auto& wire = client.wire.messages.back().bytes;
	CHECK(DecodeCoopCampaignActionRequest(wire.data(), wire.size(), request) && request.decision == 8 && request.action == CoopCampaignAction::SkipMeanwhile,
		"wire binds the exact displayed scene notice");
	const auto original = status; status.meanwhile = {}; status.phase = CoopCampaignPhase::Transition; ++status.revision; ++status.timeControlRevision;
	CHECK(DeliverStatus(client, status) == FullEngineCoopClientResult::Success && client.client.campaignActionPending(),
		"clearing a notice alone cannot invent the acknowledgement receipt");
	CoopCampaignActionResult receipt{request, status.timeControlRevision, 10, CoopCampaignActionOutcome::Applied, 0};
	CoopCampaignActionResultBytes bytes;
	CHECK(EncodeCoopCampaignActionResult(receipt, bytes) && client.client.receiveCampaignActionResult(bytes.data(), bytes.size()) == FullEngineCoopClientResult::Success &&
		!client.client.campaignActionPending(), "exact acknowledgement receipt settles before native consequences run");
	for (unsigned fault = 0; fault != 3; ++fault)
	{
		Harness bad; ReachBaseline(bad, Configuration(), 902, peer, Token(30));
		CHECK(DeliverStatus(bad, original) == FullEngineCoopClientResult::Success, "native notice rejection fixture admitted");
		auto changed = original; ++changed.revision; ++changed.timeControlRevision;
		if (fault == 0) changed.meanwhile.scene = CoopCampaignMeanwhileScene::Flowers;
		if (fault == 1) --changed.meanwhile.id;
		if (fault == 2)
		{
			changed.meanwhile = {};
			CHECK(DeliverStatus(bad, changed) == FullEngineCoopClientResult::Success, "consumed scene notice fixture");
			changed.meanwhile = original.meanwhile; ++changed.revision; ++changed.timeControlRevision;
		}
		CHECK(DeliverStatus(bad, changed) == FullEngineCoopClientResult::InvalidMessage && !bad.client.campaignStatus(),
			"retargeted or resurrected native notice fails closed on the passive client");
	}
	client.client.transportDisconnected();
	CHECK(!client.client.campaignStatus(), "transport loss hides the notice and cannot skip automatically on reconnect");
}

void TestCampaignBattleNoticeLifecycle()
{
	const auto peer = Identity(20), leader = Identity(10);
	auto status = CampaignStatus(902, leader);
	status.battleNotice = {8, CoopCampaignBattleNoticeKind::Captured, 9, 1, 0};
	Harness client; ReachBaseline(client, Configuration(), 902, peer, Token(30));
	CHECK(DeliverStatus(client, status) == FullEngineCoopClientResult::Success &&
		DeliverGroups(client, CampaignGroups(902)) == FullEngineCoopClientResult::Success &&
		!client.replica.baselineCalls, "ready nonleader observes capture without requiring tactical ownership");
	CoopCampaignActionRequest request; request.action = CoopCampaignAction::AcknowledgeBattleNotice; request.decision = 8;
	CHECK(client.client.requestCampaignAction(request) == FullEngineCoopClientResult::Success && client.client.campaignActionPending(),
		"nonleader submits an explicit native outcome acknowledgement");
	const auto& wire = client.wire.messages.back().bytes;
	CHECK(DecodeCoopCampaignActionRequest(wire.data(), wire.size(), request) && request.decision == 8 && request.action == CoopCampaignAction::AcknowledgeBattleNotice,
		"wire binds the exact displayed battle notice");
	const auto original = status; status.battleNotice = {}; status.phase = CoopCampaignPhase::Transition; ++status.revision; ++status.timeControlRevision;
	CHECK(DeliverStatus(client, status) == FullEngineCoopClientResult::Success && client.client.campaignActionPending(),
		"clearing a notice alone cannot invent the acknowledgement receipt");
	CoopCampaignActionResult receipt{request, status.timeControlRevision, 10, CoopCampaignActionOutcome::Applied, 0};
	CoopCampaignActionResultBytes bytes;
	CHECK(EncodeCoopCampaignActionResult(receipt, bytes) && client.client.receiveCampaignActionResult(bytes.data(), bytes.size()) == FullEngineCoopClientResult::Success &&
		!client.client.campaignActionPending(), "exact acknowledgement receipt settles before native unload and transport close");
	for (unsigned fault = 0; fault != 6; ++fault)
	{
		Harness bad; ReachBaseline(bad, Configuration(), 902, peer, Token(30));
		CHECK(DeliverStatus(bad, original) == FullEngineCoopClientResult::Success, "native notice rejection fixture admitted");
		auto changed = original; ++changed.revision; ++changed.timeControlRevision;
		if (fault == 0) changed.battleNotice.kind = CoopCampaignBattleNoticeKind::Defeated;
		if (fault == 1) ++changed.battleNotice.x;
		if (fault == 2) ++changed.battleNotice.y;
		if (fault == 3) ++changed.battleNotice.z;
		if (fault == 4) --changed.battleNotice.id;
		if (fault == 5)
		{
			changed.battleNotice = {};
			CHECK(DeliverStatus(bad, changed) == FullEngineCoopClientResult::Success, "consumed battle notice fixture");
			changed.battleNotice = original.battleNotice; ++changed.revision; ++changed.timeControlRevision;
		}
		CHECK(DeliverStatus(bad, changed) == FullEngineCoopClientResult::InvalidMessage && !bad.client.campaignStatus(),
			"retargeted or resurrected native notice fails closed on the passive client");
	}
	client.client.transportDisconnected();
	CHECK(!client.client.campaignStatus(), "transport loss hides the notice and cannot acknowledge on reconnect");
}

void TestCampaignEconomyLifecycle()
{
	Harness harness; auto economy = CampaignEconomy(902); auto quotes = CampaignQuotes(902);
	CHECK(DeliverEconomy(harness,economy) == FullEngineCoopClientResult::InvalidState && DeliverQuotes(harness,quotes) == FullEngineCoopClientResult::InvalidState &&
		!harness.client.campaignEconomy() && !harness.client.campaignAimQuotes(), "economy and quotes unavailable before admission");
	ReachBaseline(harness,Configuration(),902,Identity(20),Token(30));
	CHECK(DeliverEconomy(harness,economy) == FullEngineCoopClientResult::Success && !harness.client.campaignAimQuotes() &&
		DeliverQuotes(harness,quotes) == FullEngineCoopClientResult::Success && SameCoopCampaignEconomy(*harness.client.campaignEconomy(),economy) &&
		SameCoopCampaignAimQuotes(*harness.client.campaignAimQuotes(),quotes) && !harness.replica.baselineCalls, "ordered economic observations require no local tactical world");
	Activate(harness,902);
	CHECK(harness.client.campaignAimQuotes() && DeliverQuotes(harness,quotes) == FullEngineCoopClientResult::Success, "baseline preserves quotes and exact repeat is harmless");
	auto badDelta = DeltaBytes(902,11,9,10,3,1);
	CHECK(harness.client.receiveDelta(badDelta.data(),badDelta.size()) == FullEngineCoopClientResult::ResyncRequired &&
		harness.client.campaignAimQuotes(), "same-connection tactical resync preserves independent campaign observations");
	++economy.revision; economy.balance -= 100;
	CHECK(DeliverEconomy(harness,economy) == FullEngineCoopClientResult::Success && !harness.client.campaignAimQuotes(), "new economy hides old offers until coherent quote replacement");
	++quotes.revision; quotes.economyRevision = economy.revision;
	CHECK(DeliverQuotes(harness,quotes) == FullEngineCoopClientResult::Success && harness.client.campaignAimQuotes(), "matching offer binding restores copied current choices");
	economy = {}; economy.sessionEpoch = 902; economy.revision = 12;
	quotes = {}; quotes.sessionEpoch = 902; quotes.revision = 12; quotes.economyRevision = 12;
	CHECK(DeliverEconomy(harness,economy) == FullEngineCoopClientResult::Success && DeliverQuotes(harness,quotes) == FullEngineCoopClientResult::Success &&
		!harness.client.campaignEconomy()->rosterCount && !harness.client.campaignEconomy()->roster[0].actor.valid() &&
		!harness.client.campaignAimQuotes()->quoteCount && !harness.client.campaignAimQuotes()->quotes[0].salary[0], "unavailable replacements erase old roster and quote payloads");
	harness.client.transportDisconnected();
	CHECK(!harness.client.campaignEconomy() && !harness.client.campaignAimQuotes(), "transport loss erases session economy");
	ReachBaseline(harness,Configuration(),902,Identity(20),Token(30),false);
	CHECK(!harness.client.campaignEconomy() && !harness.client.campaignAimQuotes(), "replacement connection cannot borrow old offers");
	for (unsigned fault = 0; fault < 9; ++fault)
	{
		Harness bad; ReachBaseline(bad,Configuration(),902,Identity(20),Token(30)); auto e = CampaignEconomy(902); auto q = CampaignQuotes(902);
		CHECK(DeliverEconomy(bad,e) == FullEngineCoopClientResult::Success && DeliverQuotes(bad,q) == FullEngineCoopClientResult::Success, "invalid economic observation fixture");
		FullEngineCoopClientResult result;
		if (fault < 4)
		{
			if (fault == 0) --e.revision; if (fault == 1) ++e.sessionEpoch; if (fault == 2) --e.balance;
			if (fault == 3) ++e.roster[0].actor.incarnation;
			result = DeliverEconomy(bad,e);
		}
		else
		{
			if (fault == 4) --q.revision; if (fault == 5) ++q.sessionEpoch; if (fault == 6) ++q.economyRevision;
			if (fault == 7) --q.economyRevision; if (fault == 8) q.quotes[0].willingnessReason = 2;
			result = DeliverQuotes(bad,q);
		}
		CHECK(result == FullEngineCoopClientResult::InvalidMessage && !bad.client.campaignEconomy() && !bad.client.campaignAimQuotes() &&
			bad.client.state() == FullEngineCoopClientState::Failed, "wrong epoch, regressed stamps, mixed quote binding or same-revision mutation closes authenticated client");
	}
}
void TestCampaignHireControls()
{
	using R = FullEngineCoopClientResult; using O = CoopCampaignHireOutcome;
	Harness harness; const auto peer = Identity(20), leader = Identity(10);
	CHECK(harness.client.requestCampaignHire(0,7,true) == R::InvalidState, "hire requires admission and copied observations");
	ReachBaseline(harness,Configuration(),902,peer,Token(30));
	auto status = CampaignStatus(902,leader); status.phase = CoopCampaignPhase::Strategic;
	auto economy = CampaignEconomy(902); auto quotes = CampaignQuotes(902); auto groups = CampaignGroups(902);
	CHECK(DeliverStatus(harness,status) == R::Success && DeliverGroups(harness,groups) == R::Success && DeliverEconomy(harness,economy) == R::Success &&
		harness.client.requestCampaignHire(0,7,true) == R::InvalidState && DeliverQuotes(harness,quotes) == R::Success, "hire needs coherent economy and quotes");
	CHECK(harness.client.requestCampaignHire(255,7,true) == R::InvalidIntent && harness.client.requestCampaignHire(0,2,true) == R::InvalidIntent,
		"unsupported profile and contract never emit a request");
	CoopCampaignActionRequest travel; travel.group = {2,12}; travel.destinationX = 10; travel.destinationY = 1;
	CoopCampaignHireResult previous;
	for (unsigned code = 1; code <= 10; ++code)
	{
		CHECK(harness.client.requestCampaignHire(0,7,true) == R::Success && harness.client.campaignHirePending() && !harness.client.lastCampaignHireResult(),
			"ready nonleader may submit shared hire without tactical baseline");
		auto request = LastHireRequest(harness);
		CHECK(request.requestId == code && request.sessionEpoch == 902 && request.controlRevision == status.timeControlRevision &&
			request.economyRevision == economy.revision && request.quoteRevision == quotes.revision && request.profile == 0 && request.days == 7 && request.buyGear,
			"core binds exact current snapshots and local monotonic sequence");
		const auto sent = harness.wire.messages.size();
		CHECK(harness.client.requestCampaignHire(0,7,true) == R::IntentOutstanding && harness.client.requestCampaignAction(travel) == R::IntentOutstanding &&
			harness.client.requestCampaignTime(CoopCampaignTimeAction::Pause) == R::IntentOutstanding && harness.client.requestSelfRetirement() == R::InvalidState &&
			harness.wire.messages.size() == sent, "one pending mutation covers hiring, travel, time and voluntary retirement");
		if (previous.request.requestId) CHECK(DeliverHireResult(harness,previous) == R::Success && harness.client.campaignHirePending(),
			"historical duplicate cannot clear a newer pending hire or depend on old actor still being hired");
		CoopCampaignHireResult result; result.request = request; result.controlRevision = ++status.timeControlRevision;
		++status.revision; result.economyRevision = economy.revision; result.quoteRevision = quotes.revision; result.outcome = static_cast<O>(code);
		result.nativeAttempted = code == 1 || code == 9;
		if (code == 1)
		{
			result.actor = {5,7}; result.chargedTotal = 950;
			economy.rosterCount = economy.mercenaryCount = 2; economy.roster[1] = economy.roster[0];
			economy.roster[1].actor = result.actor; economy.roster[1].profile = 0; economy.roster[1].pendingHire = true;
			economy.roster[1].arrivalMinutes = 1900; economy.balance -= result.chargedTotal;
		}
		++economy.revision; ++quotes.revision; quotes.economyRevision = economy.revision;
		CHECK(DeliverStatus(harness,status) == R::Success && DeliverEconomy(harness,economy) == R::Success && DeliverQuotes(harness,quotes) == R::Success &&
			harness.client.campaignHirePending() && DeliverHireResult(harness,result) == R::Success && !harness.client.campaignHirePending() &&
			harness.client.lastCampaignHireResult()->outcome == result.outcome && DeliverHireResult(harness,result) == R::Success,
			"terminal result follows observations, verifies native actor/debit, and unlocks once");
		previous = result;
		if (code == 1)
		{
			economy.rosterCount = economy.mercenaryCount = 1; ++economy.revision; ++quotes.revision; quotes.economyRevision = economy.revision;
			CHECK(DeliverEconomy(harness,economy) == R::Success && DeliverQuotes(harness,quotes) == R::Success, "later native roster may remove previously hired actor");
		}
	}
	CHECK(harness.client.requestCampaignHire(0,7,true) == R::Success, "unresolved hire before transport loss");
	harness.client.transportDisconnected();
	CHECK(!harness.client.campaignHirePending() && !harness.client.lastCampaignHireResult() && !harness.client.campaignAimQuotes(), "disconnect drops unknown hire outcome without replay");
	ReachBaseline(harness,Configuration(),902,peer,Token(30),false); const auto sent = harness.wire.messages.size();
	CHECK(DeliverStatus(harness,status) == R::Success && DeliverEconomy(harness,economy) == R::Success && DeliverQuotes(harness,quotes) == R::Success &&
		harness.wire.messages.size() == sent, "reconnect observations do not automatically retry a hire");
	harness.wire.failNextSend = true;
	CHECK(harness.client.requestCampaignHire(0,7,true) == R::WireFailure && !harness.client.campaignHirePending() && !harness.client.campaignEconomy(), "failed hire write closes and clears economic authority");
	for (bool time : {false,true})
	{
		Harness h; ReachBaseline(h,Configuration(),902,leader,Token(30));
		CHECK(DeliverStatus(h,status) == R::Success && DeliverGroups(h,groups) == R::Success && DeliverEconomy(h,economy) == R::Success && DeliverQuotes(h,quotes) == R::Success,
			"reverse pending mutation fixture");
		CHECK((time ? h.client.requestCampaignTime(CoopCampaignTimeAction::Pause) : h.client.requestCampaignAction(travel)) == R::Success &&
			h.client.requestCampaignHire(0,7,true) == R::IntentOutstanding, "pending time/travel also blocks hiring");
	}
}
void TestCampaignHireReceiptRejections()
{
	using R = FullEngineCoopClientResult; using O = CoopCampaignHireOutcome;
	for (unsigned fault = 0; fault < 17; ++fault)
	{
		Harness h; ReachBaseline(h,Configuration(),902,Identity(20),Token(30));
		auto status = CampaignStatus(902,Identity(10)); status.phase = CoopCampaignPhase::Strategic;
		auto e = CampaignEconomy(902); auto q = CampaignQuotes(902);
		CHECK(DeliverStatus(h,status) == R::Success && DeliverEconomy(h,e) == R::Success && DeliverQuotes(h,q) == R::Success &&
			h.client.requestCampaignHire(0,7,true) == R::Success, "receipt rejection fixture has exact pending hire");
		CoopCampaignHireResult result; result.request = LastHireRequest(h); result.controlRevision = status.timeControlRevision + 2;
		result.economyRevision = e.revision; result.quoteRevision = q.revision; result.outcome = O::Applied;
		result.nativeAttempted = true; result.actor = {5,7}; result.chargedTotal = 950;
		status.timeControlRevision += 2; ++status.revision; ++e.revision; e.rosterCount = e.mercenaryCount = 2;
		e.roster[1] = e.roster[0]; e.roster[1].actor = result.actor; e.roster[1].profile = 0;
		if (fault == 0) ++result.request.sessionEpoch; if (fault == 1) ++result.request.requestId;
		if (fault == 2) ++result.request.controlRevision; if (fault == 3) ++result.request.profile;
		if (fault == 4) result.request.days = 14; if (fault == 5) result.request.buyGear = false;
		if (fault == 6) ++result.controlRevision; if (fault == 7) result.economyRevision = e.revision + 1;
		if (fault == 8) result.quoteRevision = q.revision + 2;
		if (fault == 9) ++result.actor.incarnation; if (fault == 10) ++e.roster[1].profile;
		if (fault == 11) result.chargedTotal--; if (fault == 12) e.rosterCount = e.mercenaryCount = 1;
		if (fault == 13) { result.outcome = O::Failed; result.actor = {}; result.chargedTotal = 0; }
		++q.revision; q.economyRevision = e.revision;
		CHECK(DeliverStatus(h,status) == R::Success && DeliverEconomy(h,e) == R::Success, "receipt rejection fixture observes completed economic mutation");
		if (fault != 16) CHECK(DeliverQuotes(h,q) == R::Success, "receipt rejection fixture receives coherent current quotes");
		CoopCampaignHireResultBytes bytes; CHECK(EncodeCoopCampaignHireResult(result,bytes), "wrong semantic receipt remains structurally valid");
		if (fault == 14) bytes[94] = 1;
		CHECK(h.client.receiveCampaignHireResult(bytes.data(),bytes.size() - (fault == 15 ? 1 : 0)) == (fault == 13 ? R::InvalidState : R::InvalidMessage) &&
			h.client.state() == FullEngineCoopClientState::Failed && !h.client.campaignHirePending() && !h.client.lastCampaignHireResult() && !h.client.campaignEconomy(),
			"wrong echo/stamps/actor/profile/debit, missing observations, malformed or failed receipt closes and clears client");
	}
}
void TestCampaignGroupsLifecycle()
{
	Harness harness; auto groups = CampaignGroups(902);
	CHECK(DeliverGroups(harness, groups) == FullEngineCoopClientResult::InvalidState && !harness.client.campaignGroups(), "no squad data before admission");
	ReachBaseline(harness, Configuration(), 902, Identity(10), Token(30));
	CHECK(DeliverGroups(harness, groups) == FullEngineCoopClientResult::Success && harness.client.campaignGroups() &&
		SameCoopCampaignGroups(*harness.client.campaignGroups(), groups) && harness.replica.baselineCalls == 0,
		"strategic groups require no local tactical world or baseline");
	Activate(harness, 902);
	CHECK(harness.client.campaignGroups() && DeliverGroups(harness, groups) == FullEngineCoopClientResult::Success, "baseline preserves independent groups and exact replay is idempotent");
	auto badDelta = DeltaBytes(902, 11, 9, 10, 3, 1);
	CHECK(harness.client.receiveDelta(badDelta.data(), badDelta.size()) == FullEngineCoopClientResult::ResyncRequired &&
		harness.client.campaignGroups(), "tactical resync preserves campaign observations");
	groups = {}; groups.sessionEpoch = 902; groups.revision = 11;
	CHECK(DeliverGroups(harness, groups) == FullEngineCoopClientResult::Success && !harness.client.campaignGroups()->available &&
		!harness.client.campaignGroups()->memberCount, "unavailable replacement clears stale members during transition");
	harness.client.transportDisconnected();
	CHECK(!harness.client.campaignGroups(), "transport loss clears groups");
	ReachBaseline(harness, Configuration(), 902, Identity(10), Token(30), false);
	CHECK(!harness.client.campaignGroups(), "reconnect cannot borrow old group data");
	groups = CampaignGroups(902);
	CHECK(DeliverGroups(harness, groups) == FullEngineCoopClientResult::Success, "fresh transport accepts its first observation");
	CHECK(harness.client.requestSelfRetirement() == FullEngineCoopClientResult::Success && !harness.client.campaignGroups(), "retirement hides groups");
	CHECK(DeliverGroups(harness, groups) == FullEngineCoopClientResult::Success && !harness.client.campaignGroups(), "already queued group observation does not disrupt leave");
	for (unsigned fault = 0; fault < 4; ++fault)
	{
		Harness rejected; ReachBaseline(rejected, Configuration(), 902, Identity(10), Token(30));
		auto first = CampaignGroups(902);
		CHECK(DeliverGroups(rejected, first) == FullEngineCoopClientResult::Success, "rejection fixture populated");
		if (fault == 0) --first.revision;
		if (fault == 1) ++first.members[0].actor.incarnation;
		if (fault == 2) ++first.sessionEpoch;
		if (fault == 3) { first.available = false; first.groupCount = first.memberCount = 0; }
		CHECK(DeliverGroups(rejected, first) == FullEngineCoopClientResult::InvalidMessage && !rejected.client.campaignGroups(),
			"regression, wrong epoch and contradictory same-revision observations fail closed");
	}
}
void TestCampaignMapLifecycle()
{
	Harness harness; auto map = CampaignMap(902);
	CHECK(DeliverMap(harness, map) == FullEngineCoopClientResult::InvalidState && !harness.client.campaignMap(),
		"no map record before admission");
	ReachBaseline(harness, Configuration(), 902, Identity(10), Token(30));
	CHECK(DeliverMap(harness, map) == FullEngineCoopClientResult::Success && harness.client.campaignMap() &&
		SameCoopCampaignMap(*harness.client.campaignMap(), map) && harness.replica.baselineCalls == 0,
		"the map record needs no local tactical world or baseline");
	Activate(harness, 902);
	CHECK(harness.client.campaignMap() && DeliverMap(harness, map) == FullEngineCoopClientResult::Success,
		"baseline keeps the map record and an exact replay is idempotent");
	auto badDelta = DeltaBytes(902, 11, 9, 10, 3, 1);
	CHECK(harness.client.receiveDelta(badDelta.data(), badDelta.size()) == FullEngineCoopClientResult::ResyncRequired &&
		harness.client.campaignMap(), "tactical resync keeps the map record");
	map = {}; map.sessionEpoch = 902; map.revision = 11;
	CHECK(DeliverMap(harness, map) == FullEngineCoopClientResult::Success && !harness.client.campaignMap()->available &&
		!harness.client.campaignMap()->anyMilitia && !harness.client.campaignMap()->militia[CoopCampaignMapSector(13, 4)][0],
		"the unavailable replacement clears stock's flag and counts");
	harness.client.transportDisconnected();
	CHECK(!harness.client.campaignMap(), "transport loss clears the map record");
	ReachBaseline(harness, Configuration(), 902, Identity(10), Token(30), false);
	CHECK(!harness.client.campaignMap(), "reconnect cannot borrow the old map record");
	map = CampaignMap(902);
	CHECK(DeliverMap(harness, map) == FullEngineCoopClientResult::Success, "a fresh transport accepts its first map record");
	CHECK(harness.client.requestSelfRetirement() == FullEngineCoopClientResult::Success && !harness.client.campaignMap(),
		"retirement hides the map record");
	CHECK(DeliverMap(harness, map) == FullEngineCoopClientResult::Success && !harness.client.campaignMap(),
		"an already queued map record does not disrupt leave");
	for (unsigned fault = 0; fault < 4; ++fault)
	{
		Harness rejected; ReachBaseline(rejected, Configuration(), 902, Identity(10), Token(30));
		auto first = CampaignMap(902);
		CHECK(DeliverMap(rejected, first) == FullEngineCoopClientResult::Success, "rejection fixture populated");
		if (fault == 0) --first.revision;
		if (fault == 1) ++first.militia[CoopCampaignMapSector(13, 4)][2];
		if (fault == 2) ++first.sessionEpoch;
		if (fault == 3) first.militiaTraining = true;
		CHECK(DeliverMap(rejected, first) == FullEngineCoopClientResult::InvalidMessage && !rejected.client.campaignMap() &&
			rejected.client.state() == FullEngineCoopClientState::Failed,
			"regression, the wrong epoch and a same-revision map with other content fail the session");
	}
}
// The lamps that burn, by the same rules.
void TestLampsLifecycle()
{
	const auto deliver = [](Harness& harness, const CoopLamps& value) {
		const auto bytes = std::make_unique<CoopLampsBytes>(); std::size_t size = 0;
		CHECK(EncodeCoopLamps(value, *bytes, size), "client lamp fixture encodes");
		return harness.client.receiveLamps(bytes->data(), size);
	};
	const auto lamps = [] {
		auto value = std::make_unique<CoopLamps>(); value->sessionEpoch = 902; value->revision = 10; value->loaded = true;
		value->worldGeneration = 3; value->sectorX = 5; value->sectorY = 3; value->count = 1; value->shapeCount = 1;
		std::strcpy(value->shapes[0].data(), "L-R05.LHT"); value->lamps[0] = {70, 80, 0, false};
		return value;
	};
	Harness harness; const auto value = lamps();
	CHECK(deliver(harness, *value) == FullEngineCoopClientResult::InvalidState && !harness.client.lamps(),
		"no lamps before admission");
	ReachBaseline(harness, Configuration(), 902, Identity(10), Token(30));
	CHECK(!harness.client.lamps() && deliver(harness, *value) == FullEngineCoopClientResult::Success &&
		harness.client.lamps() && SameCoopLampsContent(*harness.client.lamps(), *value),
		"the lamps may come before the baseline");
	Activate(harness, 902);
	value->revision = 11; value->count = 2; value->lamps[1] = {71, 80, 0, false};
	CHECK(deliver(harness, *value) == FullEngineCoopClientResult::Success &&
		deliver(harness, *value) == FullEngineCoopClientResult::Success &&
		harness.client.lamps()->count == 2, "one more lamp replaces the old list, which may be repeated");
	harness.client.transportDisconnected();
	CHECK(!harness.client.lamps(), "the lamps go with the connection");
	ReachBaseline(harness, Configuration(), 902, Identity(10), Token(30), false);
	CHECK(!harness.client.lamps() && deliver(harness, *lamps()) == FullEngineCoopClientResult::Success,
		"a fresh connection starts over");
	for (unsigned fault = 0; fault < 3; ++fault)
	{
		Harness rejected; ReachBaseline(rejected, Configuration(), 902, Identity(10), Token(30));
		const auto wrong = lamps();
		CHECK(deliver(rejected, *wrong) == FullEngineCoopClientResult::Success, "lamp rejection fixture populated");
		if (fault == 0) --wrong->revision;
		if (fault == 1) wrong->lamps[0].column = 72;
		if (fault == 2) ++wrong->sessionEpoch;
		CHECK(deliver(rejected, *wrong) == FullEngineCoopClientResult::InvalidMessage && !rejected.client.lamps() &&
			rejected.client.state() == FullEngineCoopClientState::Failed,
			"an older list, other lamps under the same number and another session fail closed");
	}
}
// The rooms the team has seen: only forward, only for this session, and gone
// with the connection (the next world's roofs must not follow an old list).
void TestRevealedRoomsLifecycle()
{
	const auto deliver = [](Harness& harness, const CoopRevealedRooms& value) {
		CoopRevealedRoomsBytes bytes; std::size_t size = 0;
		CHECK(EncodeCoopRevealedRooms(value, bytes, size), "client room fixture encodes");
		return harness.client.receiveRevealedRooms(bytes.data(), size);
	};
	const auto rooms = [] {
		CoopRevealedRooms value; value.sessionEpoch = 902; value.revision = 10; value.loaded = true;
		value.worldGeneration = 3; value.sectorX = 9; value.sectorY = 1; value.count = 1; value.rooms[0] = 12;
		return value;
	};
	Harness harness; auto value = rooms();
	CHECK(deliver(harness, value) == FullEngineCoopClientResult::InvalidState && !harness.client.revealedRooms(),
		"no rooms before admission");
	ReachBaseline(harness, Configuration(), 902, Identity(10), Token(30));
	CHECK(!harness.client.revealedRooms() && deliver(harness, value) == FullEngineCoopClientResult::Success &&
		harness.client.revealedRooms() && SameCoopRevealedRoomsContent(*harness.client.revealedRooms(), value),
		"the rooms may come before the baseline");
	Activate(harness, 902);
	value.revision = 11; value.count = 2; value.rooms[1] = 30;
	CHECK(deliver(harness, value) == FullEngineCoopClientResult::Success &&
		deliver(harness, value) == FullEngineCoopClientResult::Success &&
		harness.client.revealedRooms()->count == 2, "a longer list replaces the old one and may be repeated");
	harness.client.transportDisconnected();
	CHECK(!harness.client.revealedRooms(), "the rooms go with the connection");
	ReachBaseline(harness, Configuration(), 902, Identity(10), Token(30), false);
	CHECK(!harness.client.revealedRooms() && deliver(harness, rooms()) == FullEngineCoopClientResult::Success,
		"a fresh connection starts over");
	for (unsigned fault = 0; fault < 3; ++fault)
	{
		Harness rejected; ReachBaseline(rejected, Configuration(), 902, Identity(10), Token(30));
		auto wrong = rooms();
		CHECK(deliver(rejected, wrong) == FullEngineCoopClientResult::Success, "room rejection fixture populated");
		if (fault == 0) --wrong.revision;
		if (fault == 1) wrong.rooms[0] = 13;
		if (fault == 2) ++wrong.sessionEpoch;
		CHECK(deliver(rejected, wrong) == FullEngineCoopClientResult::InvalidMessage && !rejected.client.revealedRooms() &&
			rejected.client.state() == FullEngineCoopClientState::Failed,
			"an older list, other rooms under the same number and another session fail closed");
	}
}
void TestCampaignStatusLifecycle()
{
	const auto peer = Identity(10); const auto token = Token(30);
	auto status = CampaignStatus(902, peer);
	Harness harness;
	CHECK(DeliverStatus(harness, status) == FullEngineCoopClientResult::InvalidState &&
		!harness.client.campaignStatus(), "no campaign data before admission");
	ReachBaseline(harness, Configuration(), 902, peer, token);
	CHECK(DeliverStatus(harness, status) == FullEngineCoopClientResult::Success &&
		harness.client.campaignStatus() && SameCoopCampaignStatus(*harness.client.campaignStatus(), status) &&
		harness.replica.baselineCalls == 0, "live campaign status does not require tactical map/baseline");
	Activate(harness, 902);
	CHECK(harness.client.campaignStatus() && SameCoopCampaignStatus(*harness.client.campaignStatus(), status),
		"tactical baseline commits without erasing independent campaign clock");
	CHECK(DeliverStatus(harness, status) == FullEngineCoopClientResult::Success,
		"identical revision is an idempotent replay");
	++status.revision; ++status.worldSeconds;
	CHECK(DeliverStatus(harness, status) == FullEngineCoopClientResult::Success, "newer clock observation accepted");
	const auto badDelta = DeltaBytes(902, 11, 9, 10, 3, 1);
	CHECK(harness.client.receiveDelta(badDelta.data(), badDelta.size()) == FullEngineCoopClientResult::ResyncRequired &&
		harness.client.campaignStatus(), "tactical resync does not invalidate current campaign session");
	++status.revision;
	CHECK(DeliverStatus(harness, status) == FullEngineCoopClientResult::Success, "campaign observation continues during tactical resync");
	harness.client.transportDisconnected();
	CHECK(!harness.client.campaignStatus(), "disconnect immediately removes stale clock and role");
	ReachBaseline(harness, Configuration(), 902, peer, token, false);
	CHECK(!harness.client.campaignStatus(), "reconnected client cannot borrow previous transport observation");
	CHECK(DeliverStatus(harness, status) == FullEngineCoopClientResult::Success, "fresh status received on reconnected transport");
	CHECK(harness.client.requestSelfRetirement() == FullEngineCoopClientResult::Success &&
		!harness.client.campaignStatus(), "voluntary leave hides live role immediately");
	++status.revision;
	CHECK(DeliverStatus(harness, status) == FullEngineCoopClientResult::Success && !harness.client.campaignStatus(),
		"already queued status cannot disrupt or expose authority while retiring");
}
void TestCampaignTimeControls()
{
	const auto peer = Identity(10); const auto token = Token(30);
	Harness harness;
	CHECK(harness.client.requestCampaignTime(CoopCampaignTimeAction::Pause) == FullEngineCoopClientResult::InvalidState,
		"no time control before admission");
	ReachBaseline(harness, Configuration(), 902, peer, token);
	auto status = CampaignStatus(902, peer);
	CHECK(DeliverStatus(harness, status) == FullEngineCoopClientResult::Success &&
		harness.client.requestCampaignTime(CoopCampaignTimeAction::Pause) == FullEngineCoopClientResult::InvalidState,
		"tactical state cannot pause native tactical play");
	status.phase = CoopCampaignPhase::Strategic; ++status.revision; ++status.timeControlRevision;
	CHECK(DeliverStatus(harness, status) == FullEngineCoopClientResult::Success, "strategic control state arrives");
	for (unsigned code = 1; code <= 6; ++code)
	{
		CHECK(harness.client.requestCampaignTime(CoopCampaignTimeAction::ThirtyMinutes) == FullEngineCoopClientResult::Success &&
			harness.client.campaignTimePending() && !harness.client.campaignTimeResult() &&
			harness.wire.messages.back().name == CoopCampaignTimeRequestMessageName,
			"leader can request strategic time without any tactical baseline");
		CoopCampaignTimeRequest request;
		const auto& wire = harness.wire.messages.back().bytes;
		CHECK(DecodeCoopCampaignTimeRequest(wire.data(), wire.size(), request) && request.requestId == code &&
			request.controlRevision == status.timeControlRevision && request.sessionEpoch == 902,
			"request binds fresh observed control revision and monotone local id");
		const auto sent = harness.wire.messages.size();
		CHECK(harness.client.requestCampaignTime(CoopCampaignTimeAction::Pause) == FullEngineCoopClientResult::IntentOutstanding &&
			harness.client.requestSelfRetirement() == FullEngineCoopClientResult::InvalidState && harness.wire.messages.size() == sent,
			"outstanding result serializes UI and voluntary leave");
		++status.revision; ++status.timeControlRevision; ++status.worldSeconds;
		CHECK(DeliverStatus(harness, status) == FullEngineCoopClientResult::Success && harness.client.campaignTimePending(),
			"clock observation alone never fabricates a successful command");
		CoopCampaignTimeResult result{request, status.timeControlRevision, static_cast<CoopCampaignTimeOutcome>(code)};
		CoopCampaignTimeResultBytes bytes;
		CHECK(EncodeCoopCampaignTimeResult(result, bytes) && harness.client.receiveCampaignTimeResult(bytes.data(), bytes.size()) ==
			FullEngineCoopClientResult::Success && !harness.client.campaignTimePending() &&
			harness.client.campaignTimeResult()->outcome == result.outcome &&
			harness.client.receiveCampaignTimeResult(bytes.data(), bytes.size()) == FullEngineCoopClientResult::Success,
			"all terminal outcomes unlock exactly once and duplicate matches are harmless");
	}
	CHECK(harness.client.requestCampaignTime(CoopCampaignTimeAction::FiveMinutes) == FullEngineCoopClientResult::Success,
		"disconnect fixture has outstanding resume");
	harness.client.transportDisconnected();
	CHECK(!harness.client.campaignTimePending() && !harness.client.campaignTimeResult(), "disconnect clears outcome and pending resume");
	ReachBaseline(harness, Configuration(), 902, peer, token, false);
	const auto sent = harness.wire.messages.size();
	CHECK(DeliverStatus(harness, status) == FullEngineCoopClientResult::Success && harness.wire.messages.size() == sent,
		"fresh reconnect status does not replay unknown resume");
	harness.wire.failNextSend = true;
	CHECK(harness.client.requestCampaignTime(CoopCampaignTimeAction::Pause) == FullEngineCoopClientResult::WireFailure &&
		!harness.client.campaignTimePending() && !harness.client.campaignStatus(), "send failure closes and clears time state");
	Harness follower; ReachBaseline(follower, Configuration(), 902, Identity(20), token);
	CHECK(DeliverStatus(follower, status) == FullEngineCoopClientResult::Success &&
		follower.client.requestCampaignTime(CoopCampaignTimeAction::Pause) == FullEngineCoopClientResult::InvalidState,
		"follower cannot emit a time request");
	for (unsigned fault = 0; fault < 7; ++fault)
	{
		Harness bad; ReachBaseline(bad, Configuration(), 902, peer, token);
		CHECK(DeliverStatus(bad, status) == FullEngineCoopClientResult::Success &&
			bad.client.requestCampaignTime(CoopCampaignTimeAction::Pause) == FullEngineCoopClientResult::Success, "malformed result fixture");
		CoopCampaignTimeRequest request;
		const auto& wire = bad.wire.messages.back().bytes;
		CHECK(DecodeCoopCampaignTimeRequest(wire.data(), wire.size(), request), "fault fixture request decoded");
		auto next = status; ++next.revision; next.timeControlRevision += 2;
		CHECK(DeliverStatus(bad, next) == FullEngineCoopClientResult::Success, "fault fixture clock delivered first");
		CoopCampaignTimeResult result{request, next.timeControlRevision, CoopCampaignTimeOutcome::Applied};
		if (fault == 0) ++result.request.sessionEpoch;
		if (fault == 1) ++result.request.requestId;
		if (fault == 2) ++result.request.controlRevision;
		if (fault == 3) result.request.action = CoopCampaignTimeAction::FiveMinutes;
		if (fault == 4) ++result.controlRevision;
		CoopCampaignTimeResultBytes bytes; CHECK(EncodeCoopCampaignTimeResult(result, bytes), "bad-but-structural receipt encoded");
		if (fault == 5) bytes[7] = 0;
		CHECK(bad.client.receiveCampaignTimeResult(bytes.data(), bytes.size() - (fault == 6 ? 1 : 0)) == FullEngineCoopClientResult::InvalidMessage &&
			!bad.client.campaignTimePending() && !bad.client.campaignTimeResult(), "unmatched, future or malformed result fails closed");
	}
}

void TestCampaignActionControls()
{
	const auto peer = Identity(20), leader = Identity(10); const auto token = Token(30);
	CoopCampaignActionRequest selection;
	selection.group = {2, 12}; selection.destinationX = 10; selection.destinationY = 1;
	// The public API accepts a selection, never caller-assigned sequencing or authority.
	selection.sessionEpoch = selection.controlRevision = selection.groupsRevision = selection.requestId = 999;
	Harness harness;
	CHECK(harness.client.requestCampaignAction(selection) == FullEngineCoopClientResult::InvalidState,
		"shared actions require admission and fresh copied campaign observations");
	ReachBaseline(harness, Configuration(), 902, peer, token);
	auto status = CampaignStatus(902, leader); status.phase = CoopCampaignPhase::Strategic;
	auto groups = CampaignGroups(902);
	CHECK(DeliverStatus(harness, status) == FullEngineCoopClientResult::Success &&
		harness.client.requestCampaignAction(selection) == FullEngineCoopClientResult::InvalidState &&
		DeliverGroups(harness, groups) == FullEngineCoopClientResult::Success, "shared action needs both observations");
	CHECK(harness.client.requestCampaignTime(CoopCampaignTimeAction::Pause) == FullEngineCoopClientResult::InvalidState,
		"shared campaign permission does not grant the follower time control");
	for (unsigned code = 1; code <= 7; ++code)
	{
		CHECK(harness.client.requestCampaignAction(selection) == FullEngineCoopClientResult::Success &&
			harness.client.campaignActionPending() && !harness.client.lastCampaignActionResult() &&
			harness.wire.messages.back().name == CoopCampaignActionRequestMessageName,
			"ready nonleader submits shared action without a tactical baseline");
		CoopCampaignActionRequest request;
		const auto& wire = harness.wire.messages.back().bytes;
		CHECK(DecodeCoopCampaignActionRequest(wire.data(), wire.size(), request) && request.requestId == code &&
			request.controlRevision == status.timeControlRevision && request.groupsRevision == groups.revision &&
			request.sessionEpoch == 902 && request.group == selection.group && request.destinationX == 10,
			"core binds observed campaign revisions and its own monotone sequence");
		const auto sent = harness.wire.messages.size();
		CHECK(harness.client.requestCampaignAction(selection) == FullEngineCoopClientResult::IntentOutstanding &&
			harness.client.requestCampaignTime(CoopCampaignTimeAction::Pause) == FullEngineCoopClientResult::IntentOutstanding &&
			harness.client.requestSelfRetirement() == FullEngineCoopClientResult::InvalidState && harness.wire.messages.size() == sent,
			"pending shared action serializes controls and voluntary leave");
		++status.revision; ++status.timeControlRevision; ++groups.revision;
		CHECK(DeliverStatus(harness, status) == FullEngineCoopClientResult::Success &&
			DeliverGroups(harness, groups) == FullEngineCoopClientResult::Success && harness.client.campaignActionPending(),
			"new committed observations never fabricate an action receipt");
		CoopCampaignActionResult result{request, status.timeControlRevision, groups.revision,
			static_cast<CoopCampaignActionOutcome>(code), 0};
		CoopCampaignActionResultBytes bytes;
		CHECK(EncodeCoopCampaignActionResult(result, bytes) &&
			harness.client.receiveCampaignActionResult(bytes.data(), bytes.size()) == FullEngineCoopClientResult::Success &&
			!harness.client.campaignActionPending() && harness.client.lastCampaignActionResult()->outcome == result.outcome &&
			harness.client.receiveCampaignActionResult(bytes.data(), bytes.size()) == FullEngineCoopClientResult::Success,
			"all nonfatal receipts unlock once and exact retransmissions are harmless");
	}
	CHECK(harness.client.requestCampaignAction(selection) == FullEngineCoopClientResult::Success,
		"disconnect fixture has an unresolved campaign action");
	harness.client.transportDisconnected();
	CHECK(!harness.client.campaignActionPending() && !harness.client.lastCampaignActionResult(),
		"disconnect clears both pending action and stale result");
	ReachBaseline(harness, Configuration(), 902, peer, token, false);
	const auto sent = harness.wire.messages.size();
	CHECK(DeliverStatus(harness, status) == FullEngineCoopClientResult::Success &&
		DeliverGroups(harness, groups) == FullEngineCoopClientResult::Success && harness.wire.messages.size() == sent,
		"replacement connection never replays an action whose outcome was lost");
	CoopCampaignActionRequest afterReconnect;
	CHECK(harness.client.requestCampaignAction(selection) == FullEngineCoopClientResult::Success &&
		DecodeCoopCampaignActionRequest(harness.wire.messages.back().bytes.data(), harness.wire.messages.back().bytes.size(),
			afterReconnect) && afterReconnect.requestId == 9,
		"request numbers go on counting over a reconnect, so a new refusal is never taken for an old one");
	CoopCampaignActionResultBytes refusedAfterReconnect;
	CHECK(EncodeCoopCampaignActionResult({afterReconnect, status.timeControlRevision, groups.revision,
			CoopCampaignActionOutcome::Unavailable, 0}, refusedAfterReconnect) &&
		harness.client.receiveCampaignActionResult(refusedAfterReconnect.data(), refusedAfterReconnect.size()) ==
			FullEngineCoopClientResult::Success, "the new refusal arrives");
	harness.wire.failNextSend = true;
	CHECK(harness.client.requestCampaignAction(selection) == FullEngineCoopClientResult::WireFailure &&
		!harness.client.campaignActionPending() && !harness.client.campaignStatus(), "send failure clears campaign authority");
	Harness time; ReachBaseline(time, Configuration(), 902, leader, token);
	CHECK(DeliverStatus(time, status) == FullEngineCoopClientResult::Success && DeliverGroups(time, groups) == FullEngineCoopClientResult::Success &&
		time.client.requestCampaignTime(CoopCampaignTimeAction::Pause) == FullEngineCoopClientResult::Success &&
		time.client.requestCampaignAction(selection) == FullEngineCoopClientResult::IntentOutstanding,
		"pending time control also serializes shared actions");
	for (unsigned fault = 0; fault < 10; ++fault)
	{
		Harness bad; ReachBaseline(bad, Configuration(), 902, peer, token);
		CHECK(DeliverStatus(bad, status) == FullEngineCoopClientResult::Success && DeliverGroups(bad, groups) == FullEngineCoopClientResult::Success &&
			bad.client.requestCampaignAction(selection) == FullEngineCoopClientResult::Success, "action rejection fixture ready");
		CoopCampaignActionRequest request;
		const auto& wire = bad.wire.messages.back().bytes;
		CHECK(DecodeCoopCampaignActionRequest(wire.data(), wire.size(), request), "action rejection fixture decoded");
		auto next = status; ++next.revision; next.timeControlRevision += 2;
		auto nextGroups = groups; ++nextGroups.revision;
		CHECK(DeliverStatus(bad, next) == FullEngineCoopClientResult::Success && DeliverGroups(bad, nextGroups) == FullEngineCoopClientResult::Success,
			"receipt follows committed observations");
		CoopCampaignActionResult result{request, next.timeControlRevision, nextGroups.revision, CoopCampaignActionOutcome::Applied, 0};
		if (fault == 0) ++result.request.sessionEpoch;
		if (fault == 1) ++result.request.requestId;
		if (fault == 2) ++result.request.controlRevision;
		if (fault == 3) ++result.request.groupsRevision;
		if (fault == 4) ++result.request.group.incarnation;
		if (fault == 5) ++result.controlRevision;
		if (fault == 6) ++result.groupsRevision;
		if (fault == 9) result.outcome = CoopCampaignActionOutcome::Failed;
		CoopCampaignActionResultBytes bytes; CHECK(EncodeCoopCampaignActionResult(result, bytes), "structural wrong action receipt encodes");
		if (fault == 7) bytes[74] = 1;
		CHECK(bad.client.receiveCampaignActionResult(bytes.data(), bytes.size() - (fault == 8 ? 1 : 0)) ==
			(fault == 9 ? FullEngineCoopClientResult::InvalidState : FullEngineCoopClientResult::InvalidMessage) &&
			!bad.client.campaignActionPending() && !bad.client.lastCampaignActionResult() && !bad.client.campaignStatus(),
			"foreign, conflicting, future, malformed and native-failed receipts close and clear the client");
	}
}

void TestCampaignStatusRejections()
{
	const auto peer = Identity(10); const auto token = Token(30);
	for (unsigned kind = 0; kind < 9; ++kind)
	{
		Harness harness; ReachBaseline(harness, Configuration(), 902, peer, token);
		auto status = CampaignStatus(902, peer);
		CHECK(DeliverStatus(harness, status) == FullEngineCoopClientResult::Success, "rejection fixture initially synchronized");
		switch (kind)
		{
			case 0: ++status.sessionEpoch; break;
			case 1: --status.revision; break;
			case 2: ++status.revision; --status.worldSeconds; break;
			case 3: ++status.worldSeconds; break;
			case 4: status.timeLeader = Identity(20); ++status.revision; break;
			case 5: status.timeLeaderReady = false; ++status.revision; break;
			case 6: status.timeLeader = {}; status.leadershipRevision = 0;
				status.timeLeaderReady = false; ++status.revision; break;
			case 7: status.timeLeader = Identity(20); status.timeLeaderReady = false;
				status.readyPeers = 0; ++status.leadershipRevision; ++status.revision; break;
			case 8: status.phase = CoopCampaignPhase::Strategic; break;
		}
		CHECK(DeliverStatus(harness, status) == FullEngineCoopClientResult::InvalidMessage &&
			harness.client.state() == FullEngineCoopClientState::Failed && !harness.client.campaignStatus(),
			"foreign, stale, conflicting, unavailable-self or zero-ready snapshot fails closed and clears status");
	}
	Harness harness; ReachBaseline(harness, Configuration(), 902, peer, token);
	auto status = CampaignStatus(902, Identity(20));
	status.timeLeaderReady = false; status.readyPeers = 1;
	CHECK(DeliverStatus(harness, status) == FullEngineCoopClientResult::Success &&
		!harness.client.campaignStatus()->timeLeaderReady, "nonleader observes retained offline leader");
	CoopCampaignStatusBytes malformed{};
	CHECK(harness.client.receiveCampaignStatus(malformed.data(), malformed.size()) ==
		FullEngineCoopClientResult::InvalidMessage && !harness.client.campaignStatus(), "malformed record clears status");
}

void TestCampaignArrivalLifecycle()
{
	const auto peer = Identity(10), other = Identity(20); const auto token = Token(30);
	auto status = CampaignStatus(902, peer); status.phase = CoopCampaignPhase::Strategic;
	auto& arrival = status.arrival;
	arrival.decision = 5; arrival.kind = CoopCampaignArrivalKind::Battle; arrival.stage = CoopCampaignArrivalStage::Prepared;
	arrival.x = 10; arrival.y = 1; arrival.pendingCount = 1; arrival.involvedMercs = 2;
	arrival.nativeEnterSector = arrival.nativePlacement = true;
	Harness a, b;
	ReachBaseline(a, Configuration(), 902, peer, token); ReachBaseline(b, Configuration(), 902, other, Token(40));
	CHECK(DeliverStatus(a, status) == FullEngineCoopClientResult::Success && DeliverStatus(b, status) == FullEngineCoopClientResult::Success &&
		SameCoopCampaignStatus(*a.client.campaignStatus(), *b.client.campaignStatus()) && !a.replica.baselineCalls && !b.replica.baselineCalls,
		"two independent passive clients share a native battle notice before any tactical baseline");
	CHECK(a.client.requestCampaignTime(CoopCampaignTimeAction::FiveMinutes) != FullEngineCoopClientResult::Success &&
		b.client.requestCampaignTime(CoopCampaignTimeAction::FiveMinutes) != FullEngineCoopClientResult::Success &&
		!a.client.campaignTimePending() && !b.client.campaignTimePending(), "neither leader nor other peer can bypass the arrival hold");
	++status.revision; ++status.timeControlRevision; arrival.pendingCount = 2;
	CHECK(DeliverStatus(a, status) == FullEngineCoopClientResult::Success && a.client.campaignStatus()->arrival.pendingCount == 2,
		"front decision survives an update to the remaining queue count");
	const auto active = status;
	arrival = {}; ++status.revision; ++status.timeControlRevision;
	CHECK(DeliverStatus(a, status) == FullEngineCoopClientResult::Success && !a.client.campaignStatus()->arrival.decision,
		"explicit server resolution clears all displayed native choices");
	a.client.transportDisconnected();
	CHECK(!a.client.campaignStatus(), "disconnect hides both clock and arrival immediately");
	ReachBaseline(a, Configuration(), 902, peer, token, false);
	CHECK(!a.client.campaignStatus() && DeliverStatus(a, active) == FullEngineCoopClientResult::Success,
		"replacement transport requires fresh authoritative observation and owns a fresh observation lineage");
	for (unsigned fault = 0; fault < 5; ++fault)
	{
		Harness bad; ReachBaseline(bad, Configuration(), 902, peer, token);
		CHECK(DeliverStatus(bad, active) == FullEngineCoopClientResult::Success, "arrival rejection fixture ready");
		auto changed = active; ++changed.revision; ++changed.timeControlRevision;
		if (fault == 0) --changed.arrival.decision;
		if (fault == 1) ++changed.arrival.x;
		if (fault == 2) { ++changed.arrival.pendingCount; changed.revision = active.revision; }
		if (fault == 3) { changed.arrival = {}; changed.timeControlRevision = active.timeControlRevision; }
		if (fault == 4)
		{
			changed.arrival = {};
			CHECK(DeliverStatus(bad, changed) == FullEngineCoopClientResult::Success, "rejection fixture consumed arrival");
			changed.arrival = active.arrival; ++changed.revision; ++changed.timeControlRevision;
		}
		CHECK(DeliverStatus(bad, changed) == FullEngineCoopClientResult::InvalidMessage && !bad.client.campaignStatus(),
			"old, retargeted, conflicting, unchanged-control or resurrected decision fails closed without stale presentation");
	}
}
}

void TestInventoryControllerUsesAuthenticatedCacheAndWire()
{
	const auto configuration = Configuration();
	const auto peer = Identity(10);
	const auto token = Token(30);
	auto ownedHarness = std::make_unique<Harness>();
	auto& harness = *ownedHarness;
	ReachBaseline(harness, configuration, 901, peer, token);
	Activate(harness, 901);
	const auto publicSnapshot = Snapshot(11,3);
	const auto publicActor = *publicSnapshot.find({1,1});
	std::array<TacticalEntityId,MaximumCoopTacticalAssignedActors> actors{};
	std::array<const CoopOwnerInventorySnapshot*,MaximumCoopTacticalAssignedActors> owners{};
	FullEngineCoopClientControllerView view;
	auto refresh = [&]()
	{
		actors.fill({}); owners.fill(nullptr);
		for (std::size_t index=0; index<harness.client.assignedActorCount(); ++index)
		{
			actors[index]=harness.client.assignedActor(index);
			owners[index]=harness.client.ownerInventory(actors[index]);
		}
		view={&publicSnapshot,actors.data(),harness.client.assignedActorCount(),
			harness.client.outstandingCommandId(),harness.client.resyncPending(),owners.data()};
	};
	FullEngineCoopClientController controller;
	refresh();
	CHECK(!controller.openInventory(view), "no private publication means no local inventory fallback");
	auto inventory = OwnerInventory(peer);
	inventory.slots.clear();
	for (std::uint16_t slot=0; slot<55; ++slot)
		inventory.slots.push_back({slot,0,0,0,CoopInventorySlotSupport::Empty});
	inventory.slots[14]={14,91,3,95,CoopInventorySlotSupport::OrdinarySwappable,
		CoopInventoryStatusKind::MedicalKitPoints,210};
	CHECK(DeliverInventory(harness,inventory)==FullEngineCoopClientResult::Success,
		"authoritative private wire frame populates authenticated owner cache");
	refresh();
	CHECK(!view.inventoryFor({2,1}) && controller.openInventory(view) &&
		controller.selectInventorySource(view,14), "only the published exact owner actor can supply a source");
	const auto request=controller.inventorySwap(view,6);
	CHECK(request && harness.client.sendIntent(request.actor,request.payload)==FullEngineCoopClientResult::Success,
		"controller request enters the production client wire path");
	TacticalIntent decoded;
	CHECK(harness.wire.messages.back().name==CoopTacticalIntentMessageName &&
		DecodeTacticalIntent(harness.wire.messages.back().bytes,decoded)==TacticalIntentCodecResult::Success &&
		decoded.protocolVersion==1 && decoded.commandId==1 && decoded.claimedPeerIdentity==peer &&
		decoded.sessionEpoch==901 && decoded.worldGeneration==11 && decoded.baseRevision==2 &&
		decoded.turnSerial==3 && decoded.actor==inventory.actor &&
		KindOf(decoded.payload)==TacticalIntentKind::SwapInventorySlots,
		"actual kind-11 wire record carries authenticated peer and current public identity");
	const auto* swap=std::get_if<SwapInventorySlotsTacticalIntent>(&decoded.payload);
	CHECK(swap && swap->sourceSlot==14 && swap->destinationSlot==6 && swap->expectedInventoryRevision==1 &&
		*harness.client.ownerInventory(inventory.actor)==inventory && *publicSnapshot.find({1,1})==publicActor,
		"sending exact cached private revision does not predict item movement or AP");
	refresh(); controller.synchronize(view);
	CHECK(controller.inventoryOpen() && controller.inventorySourceSlot()==65535 &&
		!controller.actionsEnabled(view) && controller.inspectInventorySlot(view,14) &&
		!controller.selectInventorySource(view,14), "pending production command permits inspection but cannot start another swap");
	const auto queued=ReceiptBytes(harness.client.acceptedState(),peer,1,2,
		CoopTacticalIntentReceiptStatus::Queued,CoopTacticalIntentReceiptReason::None);
	CHECK(harness.client.receiveIntentReceipt(queued.data(),queued.size())==FullEngineCoopClientResult::Success,
		"queued authoritative receipt preserves one-command lock");
	auto replacement=inventory;
	replacement.inventoryRevision=2;
	std::swap(replacement.slots[14],replacement.slots[6]);
	replacement.slots[14].slot=14; replacement.slots[6].slot=6;
	const auto wireCount=harness.wire.messages.size();
	CHECK(DeliverInventory(harness,replacement)==FullEngineCoopClientResult::Success &&
		*harness.client.ownerInventory(inventory.actor)==replacement && harness.client.acceptedState().revision==2,
		"private-only replacement installs authoritative equipment before terminal receipt with unchanged public revision");
	refresh(); controller.synchronize(view);
	CHECK(!controller.actionsEnabled(view) && controller.inventoryInspectedSlot()==65535 &&
		controller.inspectInventorySlot(view,6) && !controller.inventorySwap(view,14),
		"replacement clears prior item details but cannot release the pending command");
	const auto terminal=ReceiptBytes(harness.client.acceptedState(),peer,1,2,
		CoopTacticalIntentReceiptStatus::Applied,CoopTacticalIntentReceiptReason::None);
	CHECK(harness.client.receiveIntentReceipt(terminal.data(),terminal.size())==FullEngineCoopClientResult::Success,
		"terminal receipt accepts prior ordered private replacement");
	refresh(); controller.synchronize(view);
	CHECK(controller.actionsEnabled(view) && view.inventoryFor(inventory.actor)->inventoryRevision==2 &&
		view.inventoryFor(inventory.actor)->slots[6].count==3 && controller.inventoryInspectedSlot()==6 &&
		!controller.inventorySwap(view,14) && harness.wire.messages.size()==wireCount &&
		harness.replica.baselineCalls==1 && harness.replica.deltaCalls==0,
		"terminal unlock observes new private cache without local public mutation, private ACK or implicit retry");
	CHECK(controller.selectInventorySource(view,6), "new explicit choice may use the committed replacement");
	auto drift=replacement; ++drift.inventoryRevision; drift.slots[6].resourceTotal=205;
	CHECK(DeliverInventory(harness,drift)==FullEngineCoopClientResult::Success,
		"another native private-only change advances cache revision");
	refresh();
	CHECK(!controller.inventorySwap(view,14) && controller.inventorySourceSlot()==65535 &&
		controller.selectInventorySource(view,6), "fresh cache revision revokes old choice before direct confirm");
	const auto refreshed=controller.inventorySwap(view,14);
	const auto* freshSwap=std::get_if<SwapInventorySlotsTacticalIntent>(&refreshed.payload);
	CHECK(refreshed && freshSwap && freshSwap->expectedInventoryRevision==3,
		"deliberate reselection carries the newly authoritative private revision");
	CHECK(controller.selectInventorySource(view,6), "baseline replacement fixture retains a source");
	Activate(harness,901,2,11,2,3,2);
	drift.baselineId=2;
	CHECK(DeliverInventory(harness,drift)==FullEngineCoopClientResult::Success,
		"new baseline republishes numerically identical private revision");
	refresh();
	CHECK(!controller.inventorySwap(view,14) && !controller.inventoryOpen() && controller.inventorySourceSlot()==65535,
		"new baseline cannot inherit a pending choice even when native revision is unchanged");
	CHECK(controller.openInventory(view) && controller.selectInventorySource(view,6), "new exact baseline permits explicit re-open");
	CHECK(harness.client.receiveDelta(nullptr,0)==FullEngineCoopClientResult::ResyncRequired,
		"invalid public delta revokes owner cache through production resynchronization");
	refresh();
	CHECK(!controller.inventorySwap(view,14) && !controller.inventoryOpen() && !view.inventoryFor(inventory.actor),
		"resynchronizing client closes inventory and cannot reuse a borrowed old cache token");
	Activate(harness,901,2,11,2,3,3); drift.baselineId=3;
	CHECK(DeliverInventory(harness,drift)==FullEngineCoopClientResult::Success, "resync receives fresh private publication");
	refresh();
	CHECK(controller.openInventory(view) && controller.selectInventorySource(view,6), "recovered baseline starts a deliberate source");
	harness.client.transportDisconnected(); refresh();
	CHECK(!controller.inventorySwap(view,14) && !controller.inventoryOpen() && !view.inventoryFor(inventory.actor),
		"transport disconnect revokes pending inventory choice without speculative native mutation");
}

void TestPrivateInventoryMalformedPayloadsAndReassignment()
{
	for (unsigned fault = 0; fault < 5; ++fault)
	{
		Harness harness;
		const auto peer = Identity(10);
		ReachBaseline(harness, Configuration(), 901, peer, Token(30));
		Activate(harness, 901);
		auto inventory = OwnerInventory(peer);
		inventory.slots.resize(MaximumCoopInventorySlots);
		for (std::size_t index = 2; index < inventory.slots.size(); ++index)
			inventory.slots[index].slot = static_cast<std::uint16_t>(index);
		CHECK(DeliverInventory(harness, inventory) == FullEngineCoopClientResult::Success &&
			harness.client.ownerInventory(inventory.actor)->slots.size() == MaximumCoopInventorySlots,
			"maximum bounded slot replacement is retained without public simulation");
		std::vector<std::uint8_t> bytes;
		CHECK(EncodeCoopOwnerInventorySnapshot(inventory, bytes) == CoopInventoryCodecResult::Success,
			"maximum private fixture encodes");
		if (fault == 0) bytes.pop_back();
		if (fault == 1) bytes.push_back(0);
		if (fault == 2) bytes.front() ^= 0xffu;
		if (fault == 3) bytes.resize(MaximumCoopTacticalWireSize + 1);
		CHECK(harness.client.receiveOwnerInventory(fault == 4 ? nullptr : bytes.data(), bytes.size()) ==
			FullEngineCoopClientResult::InvalidMessage &&
			harness.client.state() == FullEngineCoopClientState::Failed &&
			!harness.client.ownerInventory(inventory.actor),
			"truncated, trailing, invalid, over-budget and null private frames fail closed and clear cache");
		CHECK(harness.replica.baselineCalls == 1 && harness.replica.deltaCalls == 0,
			"private payload validation never applies client-local tactical state");
	}
	Harness harness;
	const auto peer = Identity(10);
	ReachBaseline(harness, Configuration(), 901, peer, Token(30));
	Activate(harness, 901);
	auto inventory = OwnerInventory(peer);
	CHECK(DeliverInventory(harness, inventory) == FullEngineCoopClientResult::Success,
		"reassignment private fixture commits");
	CoopTacticalBaseline baseline;
	auto bytes = BaselineBytes(901, 11, 3, 3, 2, 1);
	CHECK(DecodeCoopTacticalBaseline(bytes.data(), bytes.size(), baseline) == CoopTacticalCodecResult::Success,
		"reassignment baseline decodes");
	baseline.assignedActors = {{2, 1}};
	baseline.payloadChecksum = 0;
	CHECK(EncodeCoopTacticalBaseline(baseline, bytes) == CoopTacticalCodecResult::Success &&
		harness.client.receiveBaseline(bytes.data(), bytes.size()) == FullEngineCoopClientResult::Success &&
		!harness.client.ownerInventory(inventory.actor),
		"replacement ownership clears a formerly owned actor even while its public actor remains present");
	inventory.baselineId = 2;
	CHECK(DeliverInventory(harness, inventory) == FullEngineCoopClientResult::ActorNotAssigned &&
		harness.client.state() == FullEngineCoopClientState::Failed,
		"public visibility never authorizes a private inventory replacement");
}

int main()
{
	TestNotBaselineReadyRetriesTheSameCommand();
	TestNoRetryCarriesAnOrderIntoAnotherTurn();
	TestCampaignReceiptsDuringRetirement();
	TestCampaignMeanwhileLifecycle();
	TestCampaignBattleNoticeLifecycle();
	TestCampaignGroupsLifecycle();
	TestCampaignMapLifecycle();
	TestRevealedRoomsLifecycle();
	TestLampsLifecycle();
	TestCampaignEconomyLifecycle();
	TestCampaignHireControls();
	TestCampaignHireReceiptRejections();
	TestCampaignStatusLifecycle();
	TestCampaignArrivalLifecycle();
	TestCampaignTimeControls();
	TestCampaignActionControls();
	TestCampaignStatusRejections();
	TestPrivateOwnerInventory();
	TestPrivateOwnerInventoryRejectsForeignAndConflictingFrames();
	TestConfigurationAndHelloValidation();
	TestDurableCredentialOrderingRestoreAndEpochPin();
	TestAdmissionBaselineAndFiveIntents();
	TestNativeAttackCancellationUnlocksWithoutReplay();
	TestDeltaChainAndOlderReceipt();
	TestReconnectEpochAndExhaustedCursor();
	TestNonConsumingReceiptCursors();
	TestExplicitCredentialAbandonRetry();
	TestBaselineSupersedesOutstandingReceipt();
	TestNewWorldBaselineRetiresOldOutstandingCommand();
	TestVoluntarySelfRetirementAndReconnectReplay();
	TestInventoryControllerUsesAuthenticatedCacheAndWire();
	TestPrivateInventoryMalformedPayloadsAndReassignment();
	TestAdversarialFailures();
	if (failures == 0)
		std::printf("all full-engine co-op client tests passed\n");
	return failures == 0 ? 0 : 1;
}
