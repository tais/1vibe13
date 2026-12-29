#include "FullEngineCoopTacticalServer.h"
#include "CoopRevealedRooms.h"
#include <Ja2/DedicatedCheckpointRuntimeEvidence.h>

#include <SDL3/SDL.h>

#include <array>
#include <chrono>
#include <memory>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <string>
#include <utility>
#include <thread>
#include <vector>

using namespace CoopSession;
using namespace ja2::mp;
using namespace ja2::mp::net;

namespace
{
int failures = 0;

#define CHECK(condition, message) do { if (!(condition)) { \
	++failures; std::printf("FAIL %s:%d  %s\n", \
		__FILE__, __LINE__, message); } } while (false)

constexpr std::uint64_t SessionEpoch = 0x1122334455667788ull;
constexpr std::uint64_t WorldGeneration = 7;
constexpr std::uint64_t InitialRevision = 20;
constexpr std::uint64_t TurnSerial = 3;
constexpr TacticalEntityId ActorId{1, 1};

class SequentialTokenSource final : public AdmissionTokenSource
{
public:
	bool issue(PeerIdentity& identity, ReconnectToken& token) noexcept override
	{
		++sequence_;
		for (std::size_t index = 0; index < identity.size(); ++index)
			identity[index] = static_cast<std::uint8_t>(sequence_ + index);
		for (std::size_t index = 0; index < token.size(); ++index)
			token[index] = static_cast<std::uint8_t>(0x80 + sequence_ + index);
		return true;
	}

private:
	std::uint8_t sequence_ = 0;
};

class PublishingExecutionSink final : public TacticalIntentExecutionSink
{
public:
	enum class Mode
	{
		RetainedQueued,
		RejectedTerminal,
		AppliedTerminal,
		NoReceipt
	};

	bool ready() const noexcept override
	{
		++readyCalls;
		return readyToExecute &&
			(blockReadyAtCall == 0 || readyCalls < blockReadyAtCall);
	}

	TacticalIntentExecutionDisposition execute(
		const AuthorizedTacticalIntent& intent) noexcept override
	{
		++calls;
		lastIntent = intent;
		if (server != nullptr) pumpObserved = server->observation().pumpInProgress;
		if (server != nullptr && mode != Mode::NoReceipt)
		{
			CoopTacticalIntentReceipt receipt;
			receipt.peerIdentity = intent.peerIdentity;
			receipt.commandId = intent.commandId;
			receipt.simulationTick = 900 + intent.commandId;
			if (mode == Mode::RetainedQueued)
			{
				receipt.status = CoopTacticalIntentReceiptStatus::Queued;
				receipt.reason = CoopTacticalIntentReceiptReason::None;
			}
			else if (mode == Mode::RejectedTerminal)
			{
				receipt.status = CoopTacticalIntentReceiptStatus::Rejected;
				receipt.reason =
					CoopTacticalIntentReceiptReason::ActorUnavailable;
			}
			else
			{
				receipt.status = CoopTacticalIntentReceiptStatus::Applied;
				receipt.reason = CoopTacticalIntentReceiptReason::None;
			}
			recordResult = server->recordReceipt(receipt);
			reentrantFlushResult = server->flushOutbound().result;
			reentrantDeadlineResult = server->pumpPendingCommandDeadlines().result;
		}
		switch (mode)
		{
			case Mode::RetainedQueued:
				return TacticalIntentExecutionDisposition::Retained;
			case Mode::RejectedTerminal:
				return TacticalIntentExecutionDisposition::Rejected;
			case Mode::AppliedTerminal:
				return TacticalIntentExecutionDisposition::Applied;
			case Mode::NoReceipt:
				return TacticalIntentExecutionDisposition::Applied;
		}
		return TacticalIntentExecutionDisposition::Rejected;
	}

	FullEngineCoopTacticalServer* server = nullptr;
	Mode mode = Mode::RetainedQueued;
	bool readyToExecute = true;
	bool pumpObserved = false;
	mutable std::size_t readyCalls = 0;
	std::size_t blockReadyAtCall = 0;
	std::size_t calls = 0;
	AuthorizedTacticalIntent lastIntent;
	FullEngineCoopTacticalServerResult recordResult =
		FullEngineCoopTacticalServerResult::InternalFailure;
	FullEngineCoopTacticalServerResult reentrantFlushResult =
		FullEngineCoopTacticalServerResult::InternalFailure;
	FullEngineCoopTacticalServerResult reentrantDeadlineResult =
		FullEngineCoopTacticalServerResult::InternalFailure;
};

AuthorityConfiguration Authority(
	std::size_t maximumPeers = 2)
{
	AuthorityConfiguration configuration;
	configuration.enabled = true;
	configuration.sessionEpoch = SessionEpoch;
	configuration.runtimeFingerprintSupplied = true;
	configuration.runtimeFingerprint = {
		0x01020304u, 0x1122334455667788ull, 0x99aabbccddeeff00ull};
	configuration.contentManifestSupplied = true;
	for (std::size_t index = 0;
		index < configuration.contentManifestSha256.size(); ++index)
		configuration.contentManifestSha256[index] =
			static_cast<std::uint8_t>(0xa0 + index);
	configuration.maximumPeers = maximumPeers;
	return configuration;
}

CoopCampaignBootstrapDescriptor Bootstrap(
	const AuthorityConfiguration& authority)
{
	CoopCampaignBootstrapDescriptor bootstrap;
	bootstrap.protocolVersion = CurrentProtocolVersion;
	bootstrap.sessionEpoch = authority.sessionEpoch;
	bootstrap.campaignSeed = 17;
	CHECK(ComputeCoopCampaignIdentitySha256(
		"tactical-server-test", bootstrap.campaignSeed,
		bootstrap.campaignIdentitySha256),
		"coordinator campaign identity hashes");
	bootstrap.runtimeFingerprint = authority.runtimeFingerprint;
	bootstrap.contentManifestSha256 = authority.contentManifestSha256;
	return bootstrap;
}

TacticalWorldSnapshot Snapshot(
	std::uint64_t generation = WorldGeneration,
	std::uint64_t turnSerial = TurnSerial,
	std::size_t actorCount = 1)
{
	TacticalWorldSnapshot snapshot;
	std::vector<TacticalActorSnapshot> actors;
	for (std::size_t index = 0; index < actorCount; ++index)
	{
		TacticalActorSnapshot actor;
		actor.id = TacticalEntityId{
			static_cast<std::uint16_t>(index + 1), 1};
		actor.team = 0;
		actor.profile = static_cast<std::uint16_t>(index + 1);
		actor.grid = static_cast<std::int32_t>(1001 + index);
		actor.direction = 2;
		actor.stance = TacticalStance::Standing;
		actor.actionPoints = 20;
		actor.life = 80;
		actor.maximumLife = 90;
		actor.breath = 75;
		actor.maximumBreath = 100;
		actor.active = true;
		actor.inSector = true;
		actors.push_back(actor);
	}
	CHECK(TacticalWorldSnapshot::create(generation,
		TacticalWorldDimensions{160, 160},
		TacticalSectorSnapshot{9, 2, 0, true,
			TacticalMapAssetKey{{'A', '9', '.', 'D', 'A', 'T'}}},
		TacticalTurnSnapshot{true, true, 0, turnSerial},
		std::move(actors), snapshot) == TacticalSnapshotCreateError::None,
		"coordinator snapshot fixture is valid");
	return snapshot;
}

TacticalWorldSnapshot RenderedSnapshot(
	std::uint16_t frame,
	std::int16_t firstActorActionPoints = 20,
	std::size_t actorCount = 1)
{
	const TacticalWorldSnapshot seed =
		Snapshot(WorldGeneration, TurnSerial, actorCount);
	std::vector<TacticalActorSnapshot> actors(
		seed.actors().begin(), seed.actors().end());
	for (std::size_t index = 0; index < actors.size(); ++index)
	{
		TacticalActorSnapshot& actor = actors[index];
		if (index == 0) actor.actionPoints = firstActorActionPoints;
		actor.presentation.flags = TacticalActorRenderPosePresent;
		actor.presentation.animationSurface = 0;
		actor.presentation.animationFrame = frame;
		actor.presentation.worldXQ8 =
			(actor.grid % 160 * 10 + 5) * 256;
		actor.presentation.worldYQ8 =
			(actor.grid / 160 * 10 + 5) * 256;
	}
	TacticalWorldSnapshot result;
	CHECK(TacticalWorldSnapshot::create(seed.epoch(), seed.dimensions(),
		seed.sector(), seed.turn(), std::move(actors), result) ==
			TacticalSnapshotCreateError::None,
		"rendered frame-window snapshot is valid");
	return result;
}

// Actor 2, the other player's, walks one tile a step. Step 2 is under way
// while an action of theirs blocks input.
TacticalWorldSnapshot WalkingSnapshot(std::uint16_t step,
	TacticalInterruptPhase phase = TacticalInterruptPhase::None,
	std::uint64_t turnSerial = TurnSerial)
{
	const TacticalWorldSnapshot seed = RenderedSnapshot(step, 20, 2);
	std::vector<TacticalActorSnapshot> actors(
		seed.actors().begin(), seed.actors().end());
	TacticalActorSnapshot& walker = actors[1];
	walker.grid += step;
	walker.actionPoints = static_cast<std::int16_t>(20 - 2 * step);
	walker.presentation.worldXQ8 = (walker.grid % 160 * 10 + 5) * 256;
	TacticalTurnSnapshot turn = seed.turn();
	turn.serial = turnSerial;
	turn.commandsBlocked = step == 2 || phase == TacticalInterruptPhase::Resolving;
	turn.interruptPhase = phase;
	TacticalWorldSnapshot result;
	CHECK(TacticalWorldSnapshot::create(seed.epoch(), seed.dimensions(),
		seed.sector(), turn, std::move(actors), result) ==
			TacticalSnapshotCreateError::None,
		"walking snapshot is valid");
	return result;
}

TacticalWorldDelta EmptyDelta()
{
	TacticalWorldDelta delta;
	delta.previousEpoch = WorldGeneration;
	delta.currentEpoch = WorldGeneration;
	return delta;
}

TacticalWorldDelta InterruptDelta()
{
	TacticalWorldDelta delta;
	CHECK(DiffTacticalWorldSnapshots(WalkingSnapshot(0),
			WalkingSnapshot(0, TacticalInterruptPhase::Resolving), 4, delta) ==
				TacticalWorldDiffResult::Success && delta.events.size() == 1,
		"an interrupt alone changes only the turn");
	return delta;
}

TacticalWorldDelta OversizedDelta()
{
	TacticalWorldDelta delta = EmptyDelta();
	delta.events.reserve(MaximumCoopTacticalDeltaEvents);
	for (std::size_t index = 0;
		index < MaximumCoopTacticalDeltaEvents; ++index)
	{
		TacticalActorSnapshot actor;
		actor.id = TacticalEntityId{
			static_cast<std::uint16_t>(index), 1};
		actor.team = 1;
		actor.profile = static_cast<std::uint16_t>(index);
		actor.grid = static_cast<std::int32_t>(index);
		actor.direction = 2;
		actor.stance = TacticalStance::Standing;
		actor.actionPoints = 20;
		actor.life = 80;
		actor.maximumLife = 90;
		actor.breath = 75;
		actor.maximumBreath = 100;
		actor.active = true;
		actor.inSector = true;
		delta.events.emplace_back(TacticalActorEnteredEvent{actor});
	}
	return delta;
}

AdmissionRequestBytes AdmissionBytes(const AuthorityConfiguration& authority,
	const AdmissionResponse* reconnect = nullptr)
{
	AdmissionRequest request;
	request.sessionEpoch = authority.sessionEpoch;
	request.runtimeFingerprint = authority.runtimeFingerprint;
	request.contentManifestSha256 = authority.contentManifestSha256;
	if (reconnect != nullptr)
	{
		request.peerIdentity = reconnect->peerIdentity;
		request.reconnectToken = reconnect->reconnectToken;
	}
	AdmissionRequestBytes bytes{};
	CHECK(EncodeAdmissionRequest(request, bytes),
		"coordinator admission request encodes");
	return bytes;
}

AdmissionAckBytes AdmissionAckFor(const AdmissionResponse& admitted)
{
	AdmissionAck acknowledgement;
	acknowledgement.sessionEpoch = admitted.sessionEpoch;
	acknowledgement.peerIdentity = admitted.peerIdentity;
	acknowledgement.reconnectToken = admitted.reconnectToken;
	AdmissionAckBytes bytes{};
	CHECK(EncodeAdmissionAck(acknowledgement, bytes),
		"coordinator admission ACK encodes");
	return bytes;
}

struct Capture
{
	std::vector<std::vector<std::uint8_t>> messages;
	std::vector<std::string>* order = nullptr;
	const char* label = nullptr;
};

void CaptureMessage(SdlNetMessage* message, void* context)
{
	if (message == nullptr || context == nullptr) return;
	Capture& capture = *static_cast<Capture*>(context);
	try
	{
		capture.messages.emplace_back(
			message->data, message->data + message->size);
		if (capture.order != nullptr && capture.label != nullptr)
			capture.order->emplace_back(capture.label);
	}
	catch (...)
	{
	}
}

struct Client
{
	SdlNetPeer* peer = nullptr;
	ConnectionId server;
	bool connected = false;
	bool disconnected = false;
	Capture hello;
	Capture admission;
	Capture baseline;
	Capture delta;
	Capture inventory;
	Capture receipt;
	Capture retirement;
	std::vector<std::string> order;
};

void PumpClient(Client& client)
{
	if (client.peer == nullptr) return;
	for (SdlNetEvent* event = client.peer->Poll(); event;
		event = client.peer->Poll())
	{
		if (event->size != 0 && event->data != nullptr)
		{
			if (event->data[0] == SDLNET_CONNECTION_ACCEPTED)
			{
				client.connected = true;
				client.server = event->connection;
			}
			if (event->data[0] == SDLNET_DISCONNECTION_NOTIFICATION ||
				event->data[0] == SDLNET_CONNECTION_LOST)
				client.disconnected = true;
		}
		client.peer->Release(event);
	}
}

bool StartClient(Client& client, std::uint16_t port)
{
	client.baseline.order = &client.order;
	client.baseline.label = "baseline";
	client.delta.order = &client.order;
	client.delta.label = "delta";
	client.inventory.order = &client.order;
	client.inventory.label = "inventory";
	client.receipt.order = &client.order;
	client.receipt.label = "receipt";
	client.peer = CreateSdlNetPeer();
	if (client.peer == nullptr ||
		!client.peer->Start(1, SdlNetEndpoint()) ||
		!client.peer->RegisterMessage(
			CoopServerHelloMessageName, CaptureMessage, &client.hello) ||
		!client.peer->RegisterMessage(CoopAdmissionResponseMessageName,
			CaptureMessage, &client.admission) ||
		!client.peer->RegisterMessage(CoopTacticalBaselineMessageName,
			CaptureMessage, &client.baseline) ||
		!client.peer->RegisterMessage(CoopTacticalDeltaMessageName,
			CaptureMessage, &client.delta) ||
		!client.peer->RegisterMessage(CoopOwnerInventoryMessageName,
			CaptureMessage, &client.inventory) ||
		!client.peer->RegisterMessage(CoopTacticalIntentReceiptMessageName,
			CaptureMessage, &client.receipt) ||
		!client.peer->RegisterMessage(
			CoopAdmissionSelfRetirementResultMessageName,
			CaptureMessage, &client.retirement))
		return false;
	return client.peer->Connect("127.0.0.1", port);
}

void DestroyClient(Client& client)
{
	if (client.peer == nullptr) return;
	client.peer->Shutdown(20);
	DestroySdlNetPeer(client.peer);
	client.peer = nullptr;
}

template <typename Predicate>
bool WaitUntil(FullEngineCoopAdmissionListener& listener,
	std::vector<Client*> clients, Predicate predicate,
	unsigned timeoutMilliseconds = 5000)
{
	const Uint64 start = SDL_GetTicks();
	for (;;)
	{
		listener.poll();
		for (Client* client : clients)
			if (client != nullptr) PumpClient(*client);
		if (predicate()) return true;
		if (SDL_GetTicks() - start >= timeoutMilliseconds) return false;
		SDL_Delay(2);
	}
}

bool StartListener(FullEngineCoopAdmissionListener& listener,
	FullEngineCoopAdmissionListenerConfiguration& configuration)
{
	static Uint64 sequence = static_cast<Uint64>(
		std::chrono::steady_clock::now().time_since_epoch().count());
	for (unsigned attempt = 0; attempt < 128; ++attempt)
	{
		configuration.endpoint = SdlNetEndpoint(static_cast<std::uint16_t>(
			40000 + (sequence += 157) % 20000), "127.0.0.1");
		if (listener.start(configuration) ==
			FullEngineCoopAdmissionListenerStartResult::Success)
			return true;
	}
	return false;
}

bool Admit(FullEngineCoopAdmissionListener& listener,
	Client& client, const AuthorityConfiguration& authority,
	AdmissionResponse& admitted, const AdmissionResponse* reconnect = nullptr)
{
	if (!WaitUntil(listener, {&client}, [&] {
		return client.connected && client.hello.messages.size() == 1;
	})) return false;
	const AdmissionRequestBytes request = AdmissionBytes(authority, reconnect);
	if (!client.peer->SendMessage(CoopAdmissionRequestMessageName,
		request.data(), request.size(), client.server, false) ||
		!WaitUntil(listener, {&client}, [&] {
			return client.admission.messages.size() == 1;
		})) return false;
	if (DecodeAdmissionResponse(client.admission.messages.back().data(),
		client.admission.messages.back().size(), admitted) != DecodeResult::Ok ||
		!admitted.admitted()) return false;
	const AdmissionAckBytes acknowledgement = AdmissionAckFor(admitted);
	if (!client.peer->SendMessage(CoopAdmissionAckMessageName,
		acknowledgement.data(), acknowledgement.size(), client.server, false))
		return false;
	return WaitUntil(listener, {&client}, [&] {
		TransportPeer transport;
		return listener.authenticatedTransportForPeer(
			admitted.peerIdentity, transport);
	});
}

bool SendIntent(Client& client, const PeerIdentity& claimedPeer,
	std::uint64_t commandId, std::uint64_t revision,
	TacticalEntityId actor = ActorId,
	const TacticalIntentPayload& payload = StopTacticalIntent{})
{
	TacticalIntent intent;
	intent.sessionEpoch = SessionEpoch;
	intent.claimedPeerIdentity = claimedPeer;
	intent.commandId = commandId;
	intent.worldGeneration = WorldGeneration;
	intent.baseRevision = revision;
	intent.turnSerial = TurnSerial;
	intent.actor = actor;
	intent.payload = payload;
	std::vector<std::uint8_t> bytes;
	if (EncodeTacticalIntent(intent, bytes) !=
		TacticalIntentCodecResult::Success) return false;
	return client.peer->SendMessage(CoopTacticalIntentMessageName,
		bytes.data(), bytes.size(), client.server, false);
}

bool SendSelfRetirement(Client& client, std::uint64_t requestId)
{
	AdmissionSelfRetirementRequest request;
	request.sessionEpoch = SessionEpoch;
	request.requestId = requestId;
	AdmissionSelfRetirementRequestBytes bytes{};
	return EncodeAdmissionSelfRetirementRequest(request, bytes) &&
		client.peer->SendMessage(
			CoopAdmissionSelfRetirementRequestMessageName,
			bytes.data(), bytes.size(), client.server, false);
}

CoopTacticalBaseline DecodeLastBaseline(const Client& client)
{
	CoopTacticalBaseline baseline;
	CHECK(!client.baseline.messages.empty() &&
		DecodeCoopTacticalBaseline(client.baseline.messages.back(), baseline) ==
			CoopTacticalCodecResult::Success,
		"client baseline decodes");
	return baseline;
}

CoopTacticalIntentReceipt DecodeLastReceipt(const Client& client)
{
	CoopTacticalIntentReceipt receipt;
	CHECK(!client.receipt.messages.empty() &&
		DecodeCoopTacticalIntentReceipt(client.receipt.messages.back().data(),
			client.receipt.messages.back().size(), receipt) ==
			CoopTacticalCodecResult::Success,
		"client receipt decodes");
	return receipt;
}

bool SendBaselineAck(Client& client, const CoopTacticalBaseline& baseline,
	const PeerIdentity& claimedPeer)
{
	CoopTacticalBaselineAck acknowledgement;
	acknowledgement.state = baseline.state;
	acknowledgement.peerIdentity = claimedPeer;
	acknowledgement.baselineId = baseline.baselineId;
	acknowledgement.payloadChecksum = baseline.payloadChecksum;
	acknowledgement.nextExpectedCommandId =
		baseline.nextExpectedCommandId;
	CoopTacticalBaselineAckBytes bytes{};
	if (EncodeCoopTacticalBaselineAck(acknowledgement, bytes) !=
		CoopTacticalCodecResult::Success) return false;
	return client.peer->SendMessage(CoopTacticalBaselineAckMessageName,
		bytes.data(), bytes.size(), client.server, false);
}

bool SendDeltaAck(Client& client, const CoopTacticalDelta& delta,
	const PeerIdentity& peer)
{
	CoopTacticalDeltaAck acknowledgement;
	acknowledgement.state = delta.state;
	acknowledgement.peerIdentity = peer;
	acknowledgement.deltaId = delta.deltaId;
	acknowledgement.payloadChecksum = delta.payloadChecksum;
	CoopTacticalDeltaAckBytes bytes{};
	if (EncodeCoopTacticalDeltaAck(acknowledgement, bytes) !=
		CoopTacticalCodecResult::Success) return false;
	return client.peer->SendMessage(CoopTacticalDeltaAckMessageName,
		bytes.data(), bytes.size(), client.server, false);
}

bool QueueArrived(FullEngineCoopAdmissionListener& listener,
	Client& client, std::size_t count = 1)
{
	return WaitUntil(listener, {&client}, [&] {
		return listener.pendingInboundCount() >= count;
	});
}

bool CompleteCapturedSelfRetirement(FullEngineCoopIngress& ingress,
	FullEngineCoopAdmissionListener& listener,
	FullEngineCoopTacticalServer& server, Client& client,
	std::uint64_t requestId,
	FullEngineCoopSelfRetirementInbound& captured)
{
	if (!listener.popSelfRetirement(captured) ||
		server.discardInboundAfterSelfRetirementGate() !=
			FullEngineCoopTacticalServerResult::Success)
		return false;
	AdmissionSelfRetirementResult result;
	result.sessionEpoch = captured.request.sessionEpoch;
	result.requestId = captured.request.requestId;
	result.peerIdentity = captured.peerIdentity;
	result.result = AdmissionSelfRetirementResultCode::CredentialRetired;
	AdmissionSelfRetirementResultBytes bytes{};
	if (!EncodeAdmissionSelfRetirementResult(result, bytes) ||
		listener.sendCommittedSelfRetirementResult(captured, bytes) ||
		ingress.completeSelfRetirement(captured.peerIdentity, requestId) !=
			AdmissionSelfRetirementRegistryResult::Success ||
		!listener.sendCommittedSelfRetirementResult(captured, bytes) ||
		!WaitUntil(listener, {&client}, [&] {
			return client.retirement.messages.size() == 1;
		}))
		return false;
	AdmissionSelfRetirementResult decoded;
	return DecodeAdmissionSelfRetirementResult(
		client.retirement.messages[0].data(),
		client.retirement.messages[0].size(), decoded) == DecodeResult::Ok &&
		decoded.result == AdmissionSelfRetirementResultCode::CredentialRetired &&
		decoded.requestId == requestId &&
		decoded.peerIdentity == captured.peerIdentity;
}

bool CommitSelfRetirement(FullEngineCoopIngress& ingress,
	FullEngineCoopAdmissionListener& listener,
	FullEngineCoopTacticalServer& server, Client& client,
	std::uint64_t requestId,
	FullEngineCoopSelfRetirementInbound& captured)
{
	if (!SendSelfRetirement(client, requestId) ||
		!WaitUntil(listener, {&client}, [&] {
			return listener.selfRetirementInputFrozen() &&
				ingress.pendingSelfRetirementCount() == 1;
		}))
		return false;
	return CompleteCapturedSelfRetirement(ingress, listener, server, client,
		requestId, captured);
}

bool SameCommandState(const FullEngineCoopTacticalPeerCommandState& left,
	const FullEngineCoopTacticalPeerCommandState& right)
{
	return left.peerIdentity == right.peerIdentity &&
		left.transport == right.transport &&
		left.nextExpectedCommandId == right.nextExpectedCommandId &&
		left.connected == right.connected && left.exhausted == right.exhausted &&
		left.pendingCommands == right.pendingCommands;
}

bool SameReplicationState(const CoopTacticalPeerReplicationState& left,
	const CoopTacticalPeerReplicationState& right)
{
	return left.peerIdentity == right.peerIdentity &&
		left.phase == right.phase && left.connected == right.connected &&
		left.baselineId == right.baselineId &&
		left.baselineRevision == right.baselineRevision &&
		left.baselineNextExpectedCommandId ==
			right.baselineNextExpectedCommandId &&
		left.nextDeltaToSend == right.nextDeltaToSend &&
		left.nextDeltaToAcknowledge == right.nextDeltaToAcknowledge &&
		left.lastSentRevision == right.lastSentRevision &&
		left.lastAcknowledgedDeltaId == right.lastAcknowledgedDeltaId &&
		left.lastAcknowledgedRevision == right.lastAcknowledgedRevision &&
		left.inFlightDeltas == right.inFlightDeltas &&
		left.retainedReceipts == right.retainedReceipts &&
		left.pendingReceipts == right.pendingReceipts;
}

void TestRetirementBeforeCampaignReadyHasNoTacticalSlot()
{
	SequentialTokenSource tokens;
	PublishingExecutionSink execution;
	FullEngineCoopIngress ingress(tokens, execution);
	const AuthorityConfiguration authority = Authority(4);
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"pre-campaign retirement admission epoch begins");
	FullEngineCoopAdmissionListener listener(ingress);
	FullEngineCoopAdmissionListenerConfiguration listenerConfiguration;
	listenerConfiguration.campaignBootstrap = Bootstrap(authority);
	CHECK(StartListener(listener, listenerConfiguration),
		"pre-campaign retirement listener starts");
	Client client;
	AdmissionResponse admitted;
	CHECK(StartClient(client, listenerConfiguration.endpoint.port) &&
		WaitUntil(listener, {&client}, [&] {
			return client.connected && client.hello.messages.size() == 1;
		}), "pre-campaign retirement client receives server hello");
	const AdmissionRequestBytes admission = AdmissionBytes(authority);
	CHECK(client.peer->SendMessage(CoopAdmissionRequestMessageName,
			admission.data(), admission.size(), client.server, false) &&
		WaitUntil(listener, {&client}, [&] {
			return client.admission.messages.size() == 1;
		}) && DecodeAdmissionResponse(client.admission.messages.back().data(),
			client.admission.messages.back().size(), admitted) == DecodeResult::Ok &&
		admitted.admitted(),
		"client receives a seat but has not ACK-authenticated it yet");
	FullEngineCoopTacticalServer server(ingress, listener);
	execution.server = &server;
	CHECK(server.beginEpoch(SessionEpoch) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.beginWorld(WorldGeneration, InitialRevision, TurnSerial) ==
			FullEngineCoopTacticalServerResult::Success,
		"pre-campaign tactical coordinator is active with an empty peer table");
	FullEngineCoopTacticalPeerCommandState absent;
	CHECK(!server.peerCommandState(admitted.peerIdentity, absent) &&
		server.replication().peerCount() == 0,
		"admission ACK alone creates no tactical/coordinator record");
	const AdmissionAckBytes acknowledgement = AdmissionAckFor(admitted);
	constexpr std::uint64_t requestId = UINT64_C(0x7001);
	CHECK(client.peer->SendMessage(CoopAdmissionAckMessageName,
			acknowledgement.data(), acknowledgement.size(), client.server, false) &&
		SendSelfRetirement(client, requestId),
		"ACK and retirement are queued FIFO before the listener drains either");
	CHECK(WaitUntil(listener, {&client}, [&] {
		return listener.selfRetirementInputFrozen() &&
			ingress.pendingSelfRetirementCount() == 1;
	}), "one listener drain may authenticate ACK then capture retirement");
	FullEngineCoopSelfRetirementInbound captured;
	CHECK(CompleteCapturedSelfRetirement(ingress, listener, server, client,
			requestId, captured),
		"ACK-authenticated retirement commits before campaign readiness");
	listener.stop(20);
	CHECK(server.reconcilePeers() ==
			FullEngineCoopTacticalServerResult::Success &&
		server.retirePeer(admitted.peerIdentity) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.replication().peerCount() == 0 &&
		!server.peerCommandState(admitted.peerIdentity, absent),
		"absent tactical state is an idempotent committed-boundary no-op");
	DestroyClient(client);

	CHECK(StartListener(listener, listenerConfiguration),
		"listener restarts after pre-campaign retirement");
	Client replacement;
	AdmissionResponse replacementAdmission;
	CHECK(StartClient(replacement, listenerConfiguration.endpoint.port) &&
		Admit(listener, replacement, authority, replacementAdmission) &&
		replacementAdmission.peerIdentity != admitted.peerIdentity &&
		server.setCampaignReadyPeers(
			&replacementAdmission.peerIdentity, 1) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.reconcilePeers() ==
			FullEngineCoopTacticalServerResult::Success &&
		server.stageBaseline(replacementAdmission.peerIdentity, Snapshot()) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result ==
			FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&replacement}, [&] {
			return replacement.baseline.messages.size() == 1;
		}) && DecodeLastBaseline(replacement).nextExpectedCommandId == 1,
		"distinct replacement takes the freed seat through a fresh baseline");
	listener.stop(20);
	CHECK(server.reconcilePeers() ==
		FullEngineCoopTacticalServerResult::Success,
		"pre-campaign replacement disconnects cleanly");
	DestroyClient(replacement);
}

void TestFullRosterRetirementCompactsAllPeerState()
{
	SequentialTokenSource tokens;
	PublishingExecutionSink execution;
	FullEngineCoopIngress ingress(tokens, execution);
	const AuthorityConfiguration authority = Authority(4);
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"full-roster retirement admission epoch begins");
	FullEngineCoopAdmissionListener listener(ingress);
	FullEngineCoopAdmissionListenerConfiguration listenerConfiguration;
	listenerConfiguration.campaignBootstrap = Bootstrap(authority);
	CHECK(StartListener(listener, listenerConfiguration),
		"full-roster retirement listener starts");
	std::array<Client, MaximumAuthorityPeers> clients{};
	std::array<AdmissionResponse, MaximumAuthorityPeers> admitted{};
	for (std::size_t index = 0; index < clients.size(); ++index)
		CHECK(StartClient(clients[index], listenerConfiguration.endpoint.port) &&
			Admit(listener, clients[index], authority, admitted[index]),
			"each fixed roster seat authenticates");

	FullEngineCoopTacticalServer server(ingress, listener);
	execution.server = &server;
	execution.mode = PublishingExecutionSink::Mode::AppliedTerminal;
	std::array<PeerIdentity, MaximumAuthorityPeers> ready{};
	std::array<CoopTacticalActorAssignment, MaximumAuthorityPeers> assignments{};
	for (std::size_t index = 0; index < ready.size(); ++index)
	{
		ready[index] = admitted[index].peerIdentity;
		assignments[index] = CoopTacticalActorAssignment{
			TacticalEntityId{static_cast<std::uint16_t>(index + 1), 1},
			admitted[index].peerIdentity};
	}
	std::sort(ready.begin(), ready.end());
	const TacticalWorldSnapshot snapshot = Snapshot(
		WorldGeneration, TurnSerial, MaximumAuthorityPeers);
	CHECK(server.beginEpoch(SessionEpoch) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.beginWorld(WorldGeneration, InitialRevision, TurnSerial) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.setCampaignReadyPeers(ready.data(), ready.size()) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.reconcilePeers() ==
			FullEngineCoopTacticalServerResult::Success &&
		server.replaceAssignments(assignments.data(), assignments.size()) ==
			FullEngineCoopTacticalServerResult::Success,
		"four-peer roster publishes deterministic assignments");
	for (std::size_t index = 0; index < clients.size(); ++index)
		CHECK(server.stageBaseline(admitted[index].peerIdentity, snapshot) ==
			FullEngineCoopTacticalServerResult::Success,
			"each full-roster peer stages a baseline");
	CHECK(server.flushOutbound().result ==
		FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener,
			{&clients[0], &clients[1], &clients[2], &clients[3]}, [&] {
				return std::all_of(clients.begin(), clients.end(),
					[](const Client& client) {
						return client.baseline.messages.size() == 1;
					});
			}), "all full-roster baselines flush");
	for (std::size_t index = 0; index < clients.size(); ++index)
		CHECK(SendBaselineAck(clients[index],
			DecodeLastBaseline(clients[index]), admitted[index].peerIdentity),
			"each full-roster baseline ACK queues");
	CHECK(WaitUntil(listener,
			{&clients[0], &clients[1], &clients[2], &clients[3]}, [&] {
				return listener.pendingInboundCount() == clients.size();
			}) && server.pumpInbound().acknowledgementsAccepted == clients.size(),
		"full roster becomes tactically authoritative");
	for (std::size_t index = 0; index < clients.size(); ++index)
		CHECK(SendIntent(clients[index], admitted[index].peerIdentity, 1,
			InitialRevision,
			TacticalEntityId{static_cast<std::uint16_t>(index + 1), 1}),
			"every identity consumes an authority sequence slot");
	CHECK(WaitUntil(listener,
			{&clients[0], &clients[1], &clients[2], &clients[3]}, [&] {
				return listener.pendingInboundCount() == clients.size();
			}) && server.pumpInbound().intentsConsumed == clients.size() &&
		execution.calls == clients.size(),
		"all four command-issuing identities settle terminal receipts");

	FullEngineCoopSelfRetirementInbound captured;
	CHECK(CommitSelfRetirement(ingress, listener, server, clients[0],
			UINT64_C(0x7002), captured),
		"one peer commits self-retirement from the full roster");
	CHECK(server.reconcilePeers() ==
		FullEngineCoopTacticalServerResult::Success,
		"pending retirement revokes only the target while survivors remain live");
	FullEngineCoopTacticalPeerCommandState targetBeforeRejectedRetirement;
	FullEngineCoopTacticalPeerCommandState survivorBeforeRejectedRetirement;
	CoopTacticalPeerReplicationState targetReplicationBeforeRejectedRetirement;
	CoopTacticalPeerReplicationState survivorReplicationBeforeRejectedRetirement;
	CHECK(server.peerCommandState(admitted[0].peerIdentity,
			targetBeforeRejectedRetirement) &&
		server.peerCommandState(admitted[1].peerIdentity,
			survivorBeforeRejectedRetirement) &&
		server.replication().peerState(admitted[0].peerIdentity,
			targetReplicationBeforeRejectedRetirement) &&
		server.replication().peerState(admitted[1].peerIdentity,
			survivorReplicationBeforeRejectedRetirement) &&
		!targetBeforeRejectedRetirement.connected &&
		!targetReplicationBeforeRejectedRetirement.connected &&
		survivorBeforeRejectedRetirement.connected &&
		survivorReplicationBeforeRejectedRetirement.connected,
		"retirement atomicity fixture has an offline target and live survivor");
	listener.stop(20);
	CHECK(server.retirePeer(admitted[0].peerIdentity) ==
		FullEngineCoopTacticalServerResult::InvalidContext,
		"compaction rejects until every survivor mapping is reconciled offline");
	FullEngineCoopTacticalPeerCommandState targetAfterRejectedRetirement;
	FullEngineCoopTacticalPeerCommandState survivorAfterRejectedRetirement;
	CoopTacticalPeerReplicationState targetReplicationAfterRejectedRetirement;
	CoopTacticalPeerReplicationState survivorReplicationAfterRejectedRetirement;
	CHECK(server.peerCommandState(admitted[0].peerIdentity,
			targetAfterRejectedRetirement) &&
		server.peerCommandState(admitted[1].peerIdentity,
			survivorAfterRejectedRetirement) &&
		server.replication().peerState(admitted[0].peerIdentity,
			targetReplicationAfterRejectedRetirement) &&
		server.replication().peerState(admitted[1].peerIdentity,
			survivorReplicationAfterRejectedRetirement) &&
		SameCommandState(targetBeforeRejectedRetirement,
			targetAfterRejectedRetirement) &&
		SameCommandState(survivorBeforeRejectedRetirement,
			survivorAfterRejectedRetirement) &&
		SameReplicationState(targetReplicationBeforeRejectedRetirement,
			targetReplicationAfterRejectedRetirement) &&
		SameReplicationState(survivorReplicationBeforeRejectedRetirement,
			survivorReplicationAfterRejectedRetirement),
		"rejected compaction leaves target and survivor state byte-exact");
	CHECK(server.reconcilePeers() ==
		FullEngineCoopTacticalServerResult::Success,
		"listener stop reconciles all restartable wire obligations");
	FullEngineCoopTacticalPeerCommandState survivorCommandBefore;
	CoopTacticalPeerReplicationState survivorReplicationBefore;
	CHECK(server.peerCommandState(admitted[1].peerIdentity,
			survivorCommandBefore) &&
		server.replication().peerState(admitted[1].peerIdentity,
			survivorReplicationBefore),
		"survivor state is captured immediately before compaction");
	CHECK(server.retirePeer(admitted[0].peerIdentity) ==
		FullEngineCoopTacticalServerResult::Success,
		"coordinator compacts replication, command, ACL, and authority state");
	FullEngineCoopTacticalPeerCommandState survivorCommandAfter;
	CoopTacticalPeerReplicationState survivorReplicationAfter;
	FullEngineCoopTacticalPeerCommandState retiredCommand;
	CoopTacticalPeerReplicationState retiredReplication;
	CHECK(!server.peerCommandState(admitted[0].peerIdentity, retiredCommand) &&
		!server.replication().peerState(
			admitted[0].peerIdentity, retiredReplication) &&
		server.peerCommandState(admitted[1].peerIdentity,
			survivorCommandAfter) &&
		server.replication().peerState(admitted[1].peerIdentity,
			survivorReplicationAfter) &&
		SameCommandState(survivorCommandBefore, survivorCommandAfter) &&
		SameReplicationState(
			survivorReplicationBefore, survivorReplicationAfter),
		"retiree disappears while survivor cursor and receipt history remain exact");
	for (Client& client : clients) DestroyClient(client);

	CHECK(StartListener(listener, listenerConfiguration),
		"listener restarts after full-roster compaction");
	Client fifth;
	Client survivor;
	AdmissionResponse fifthAdmission;
	AdmissionResponse survivorAdmission;
	CHECK(StartClient(fifth, listenerConfiguration.endpoint.port) &&
		Admit(listener, fifth, authority, fifthAdmission) &&
		fifthAdmission.peerIdentity != admitted[0].peerIdentity &&
		StartClient(survivor, listenerConfiguration.endpoint.port) &&
		Admit(listener, survivor, authority, survivorAdmission, &admitted[1]) &&
		survivorAdmission.peerIdentity == admitted[1].peerIdentity,
		"distinct fifth identity and retained survivor authenticate after restart");
	ready = {admitted[1].peerIdentity, admitted[2].peerIdentity,
		admitted[3].peerIdentity, fifthAdmission.peerIdentity};
	std::sort(ready.begin(), ready.end());
	assignments = {{
		{TacticalEntityId{1, 1}, fifthAdmission.peerIdentity},
		{TacticalEntityId{2, 1}, admitted[1].peerIdentity},
		{TacticalEntityId{3, 1}, admitted[2].peerIdentity},
		{TacticalEntityId{4, 1}, admitted[3].peerIdentity}}};
	CHECK(server.setCampaignReadyPeers(ready.data(), ready.size()) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.reconcilePeers() ==
			FullEngineCoopTacticalServerResult::Success &&
		server.replaceAssignments(assignments.data(), assignments.size()) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.stageBaseline(fifthAdmission.peerIdentity, snapshot) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.stageBaseline(admitted[1].peerIdentity, snapshot) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result ==
			FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&fifth, &survivor}, [&] {
			return fifth.baseline.messages.size() == 1 &&
				survivor.baseline.messages.size() == 1;
		}), "replacement and survivor receive fresh baselines");
	const CoopTacticalBaseline fifthBaseline = DecodeLastBaseline(fifth);
	const CoopTacticalBaseline survivorBaseline = DecodeLastBaseline(survivor);
	CHECK(fifthBaseline.nextExpectedCommandId == 1 &&
		survivorBaseline.nextExpectedCommandId == 2 &&
		SendBaselineAck(fifth, fifthBaseline, fifthAdmission.peerIdentity) &&
		SendBaselineAck(survivor, survivorBaseline, admitted[1].peerIdentity) &&
		WaitUntil(listener, {&fifth, &survivor}, [&] {
			return listener.pendingInboundCount() == 2;
		}) && server.pumpInbound().acknowledgementsAccepted == 2,
		"fifth starts fresh while survivor resumes its exact command cursor");
	const std::size_t callsBefore = execution.calls;
	CHECK(SendIntent(fifth, fifthAdmission.peerIdentity, 1, InitialRevision,
			TacticalEntityId{1, 1}) &&
		SendIntent(survivor, admitted[1].peerIdentity, 2, InitialRevision,
			TacticalEntityId{2, 1}) &&
		WaitUntil(listener, {&fifth, &survivor}, [&] {
			return listener.pendingInboundCount() == 2;
		}) && server.pumpInbound().intentsConsumed == 2 &&
		execution.calls == callsBefore + 2,
		"freed authority slot admits the fifth command and preserves survivor sequencing");
	listener.stop(20);
	CHECK(server.reconcilePeers() ==
		FullEngineCoopTacticalServerResult::Success,
		"full-roster replacement fixture disconnects cleanly");
	DestroyClient(fifth);
	DestroyClient(survivor);
}

void TestCoordinatorEndToEnd(bool interrupted = false)
{
	SequentialTokenSource tokens;
	PublishingExecutionSink execution;
	FullEngineCoopIngress ingress(tokens, execution);
	const AuthorityConfiguration authority = Authority();
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"coordinator admission epoch begins");
	FullEngineCoopAdmissionListener listener(ingress);
	FullEngineCoopAdmissionListenerConfiguration listenerConfiguration;
	listenerConfiguration.campaignBootstrap = Bootstrap(authority);
	listenerConfiguration.maximumQueuedTacticalMessages = 4;
	CHECK(StartListener(listener, listenerConfiguration),
		"coordinator listener starts on loopback");

	Client client;
	CHECK(StartClient(client, listenerConfiguration.endpoint.port),
		"coordinator client connects");
	AdmissionResponse admitted;
	CHECK(Admit(listener, client, authority, admitted),
		"coordinator client authenticates and ACKs admission");

	FullEngineCoopTacticalServerConfiguration serverConfiguration;
	serverConfiguration.replication.maximumDeltaHistory = 2;
	serverConfiguration.replication.maximumInFlightDeltasPerPeer = 1;
	serverConfiguration.replication.maximumMessagesPerFlush = 16;
	serverConfiguration.replication.maximumReceiptHistoryPerPeer = 8;
	serverConfiguration.maximumInboundMessagesPerPump = 4;
	serverConfiguration.maximumTransientReceipts = 4;
	FullEngineCoopTacticalServer server(
		ingress, listener, serverConfiguration);
	execution.server = &server;
	CHECK(server.beginEpoch(SessionEpoch) ==
		FullEngineCoopTacticalServerResult::Success &&
		server.beginWorld(WorldGeneration, InitialRevision, TurnSerial) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.reconcilePeers() ==
			FullEngineCoopTacticalServerResult::Success,
		"coordinator begins one admission epoch and tactical world");
	std::array<PeerIdentity, MaximumCoopTacticalSessionPeers> readyPeers{};
	CHECK(server.campaignReadyPeers(readyPeers) == 0 &&
		server.replication().connectedPeerCount() == 0,
		"campaign-ready tactical allowlist is fail-closed by default");
	CHECK(SendIntent(client, admitted.peerIdentity, 1, InitialRevision) &&
		QueueArrived(listener, client),
		"admitted but campaign-unready intent reaches isolated FIFO");
	const FullEngineCoopTacticalServerPumpResult campaignBlocked =
		server.pumpInbound(99);
	FullEngineCoopTacticalPeerCommandState commandState;
	CHECK(campaignBlocked.inputsRejected == 1 &&
		campaignBlocked.intentsConsumed == 0 && execution.calls == 0 &&
		!server.peerCommandState(admitted.peerIdentity, commandState),
		"campaign-unready intent retires without peer activation or cursor consumption");
	PeerIdentity zeroPeer{};
	CHECK(server.setCampaignReadyPeers(&zeroPeer, 1) ==
			FullEngineCoopTacticalServerResult::InvalidPeerSet &&
		server.campaignReadyPeers(readyPeers) == 0,
		"invalid ready set preserves the fail-closed allowlist");
	CHECK(server.setCampaignReadyPeers(&admitted.peerIdentity, 1) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.campaignReadyPeers(readyPeers) == 1 &&
		readyPeers[0] == admitted.peerIdentity &&
		server.replication().connectedPeerCount() == 1,
		"committed campaign peer enters tactical replication through the allowlist");
	const CoopTacticalActorAssignment assignment{ActorId,
		admitted.peerIdentity};
	CHECK(server.replaceAssignments(&assignment, 1) ==
		FullEngineCoopTacticalServerResult::Success &&
		ingress.actorBindingCount() == 0,
		"assignment stays outside ingress ACL before exact baseline ACK");

	CHECK(SendIntent(client, admitted.peerIdentity, 1, InitialRevision) &&
		QueueArrived(listener, client),
		"pre-baseline exact-expected intent reaches bounded queue");
	const FullEngineCoopTacticalServerPumpResult early =
		server.pumpInbound(100);
	CHECK(early.intentsConsumed == 0 && early.inputsRejected == 1 &&
		execution.calls == 0 &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.nextExpectedCommandId == 1,
		"pre-baseline intent is dropped without consuming its command cursor");

	const TacticalWorldSnapshot snapshot = Snapshot();
	CHECK(server.stageBaseline(admitted.peerIdentity, snapshot) ==
		FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result ==
			FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&client}, [&] {
			return client.baseline.messages.size() == 1;
		}), "current baseline flushes without advancing the rejected cursor");
	CoopTacticalBaseline baseline = DecodeLastBaseline(client);
	CHECK(baseline.nextExpectedCommandId == 1 &&
		baseline.assignedActors == std::vector<TacticalEntityId>{ActorId},
		"baseline publishes exact cursor and deterministic assignment");
	CHECK(SendIntent(client, admitted.peerIdentity, 1, InitialRevision) &&
		QueueArrived(listener, client),
		"exact-cursor intent can arrive while baseline ACK is outstanding");
	execution.readyToExecute = false;
	const FullEngineCoopTacticalServerPumpResult overlappingBaseline =
		server.pumpInbound(100);
	CHECK(overlappingBaseline.inputsRejected == 1 && execution.calls == 0 &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.nextExpectedCommandId == 1 &&
		server.replication().peerPhase(admitted.peerIdentity) ==
			CoopTacticalPeerPhase::AwaitingBaselineAck &&
		client.baseline.messages.size() == 1,
		"awaiting-baseline intent bypasses unavailable execution and cannot replace the sent baseline");
	execution.readyToExecute = true;
	PeerIdentity forged = admitted.peerIdentity;
	forged[0] ^= 0x40;
	CHECK(SendBaselineAck(client, baseline, forged) &&
		QueueArrived(listener, client),
		"forged payload identity reaches authenticated ACK queue");
	const FullEngineCoopTacticalServerPumpResult forgedResult =
		server.pumpInbound();
	CHECK(forgedResult.inputsRejected == 1 &&
		server.replication().peerPhase(admitted.peerIdentity) ==
			CoopTacticalPeerPhase::AwaitingBaselineAck &&
		ingress.actorBindingCount() == 0,
		"transport identity defeats a forged baseline ACK identity");
	CHECK(server.setCampaignReadyPeers(nullptr, 0) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.replication().peerPhase(admitted.peerIdentity) ==
			CoopTacticalPeerPhase::Offline &&
		ingress.actorBindingCount() == 0,
		"campaign readiness loss immediately disconnects tactical replication");
	CHECK(SendBaselineAck(client, baseline, admitted.peerIdentity) &&
		QueueArrived(listener, client),
		"old tactical ACK queues while campaign readiness is absent");
	const FullEngineCoopTacticalServerPumpResult blockedAck =
		server.pumpInbound();
	CHECK(blockedAck.inputsRejected == 1 &&
		blockedAck.acknowledgementsAccepted == 0 &&
		server.replication().peerPhase(admitted.peerIdentity) ==
			CoopTacticalPeerPhase::Offline &&
		ingress.actorBindingCount() == 0,
		"campaign-unready ACK cannot reactivate replication or ACL");
	CHECK(server.setCampaignReadyPeers(&admitted.peerIdentity, 1) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.replication().peerPhase(admitted.peerIdentity) ==
			CoopTacticalPeerPhase::NeedsBaseline &&
		server.stageBaseline(admitted.peerIdentity, snapshot) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result ==
			FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&client}, [&] {
			return client.baseline.messages.size() == 2;
		}), "readiness restoration requires a newly staged baseline");
	baseline = DecodeLastBaseline(client);
	CHECK(SendBaselineAck(client, baseline, admitted.peerIdentity) &&
		QueueArrived(listener, client),
		"fresh exact baseline ACK returns through ready transport");
	CHECK(server.pumpInbound().acknowledgementsAccepted == 1 &&
		server.replication().peerPhase(admitted.peerIdentity) ==
			CoopTacticalPeerPhase::Active &&
		ingress.actorBindingCount() == 1,
		"exact baseline ACK activates ACL without a stale pre-baseline receipt");
	execution.mode = PublishingExecutionSink::Mode::AppliedTerminal;
	CHECK(SendIntent(client, admitted.peerIdentity, 1, InitialRevision) &&
		QueueArrived(listener, client) && server.pumpInbound(100).intentsConsumed == 1 &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.nextExpectedCommandId == 2 &&
		WaitUntil(listener, {&client}, [&] {
			return !client.receipt.messages.empty();
		}),
		"client retries the same cursor after baseline ACK and advances exactly once");
	CoopTacticalIntentReceipt receipt = DecodeLastReceipt(client);
	execution.calls = 0;
	CHECK(server.replaceAssignments(&assignment, 1) ==
		FullEngineCoopTacticalServerResult::Success &&
		server.replication().peerPhase(admitted.peerIdentity) ==
			CoopTacticalPeerPhase::Active &&
		ingress.actorBindingCount() == 1,
		"identical assignment publication preserves the committed baseline and ACL");

	execution.mode = PublishingExecutionSink::Mode::RetainedQueued;
	const std::size_t beforeQueued = client.receipt.messages.size();
	CHECK(SendIntent(client, admitted.peerIdentity, 2, InitialRevision) &&
		QueueArrived(listener, client),
		"active exact-expected intent queues");
	const FullEngineCoopTacticalServerPumpResult accepted =
		server.pumpInbound(101);
	CHECK(accepted.intentsConsumed == 1 && execution.calls == 1 &&
		execution.recordResult == FullEngineCoopTacticalServerResult::Success &&
		execution.reentrantFlushResult ==
			FullEngineCoopTacticalServerResult::Busy &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.nextExpectedCommandId == 3 &&
		commandState.pendingCommands == 1,
		"reserved slot accepts synchronous host Queued receipt during execute");
	CHECK(WaitUntil(listener, {&client}, [&] {
		return client.receipt.messages.size() == beforeQueued + 1;
	}), "host-owned Queued receipt reaches the client");
	const std::size_t afterQueued = client.receipt.messages.size();
	CHECK(SendIntent(client, admitted.peerIdentity, 3, InitialRevision) &&
		QueueArrived(listener, client),
		"pipelined exact-next command reaches the untrusted boundary");
	const FullEngineCoopTacticalServerPumpResult pipelineRejected =
		server.pumpInbound(102);
	CHECK(pipelineRejected.intentsConsumed == 0 && execution.calls == 1 &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.nextExpectedCommandId == 3 &&
		commandState.pendingCommands == 1 &&
		WaitUntil(listener, {&client}, [&] {
			return client.receipt.messages.size() == afterQueued + 1;
		}),
		"one retained command rejects same-peer pipelining without consuming "
		"the cursor or entering gameplay");
	receipt = DecodeLastReceipt(client);
	CHECK(receipt.commandId == 3 &&
		receipt.nextExpectedCommandId == 3 &&
		receipt.status == CoopTacticalIntentReceiptStatus::Rejected &&
		receipt.reason ==
			CoopTacticalIntentReceiptReason::InvalidCommandSequence,
		"pipelining rejection reports the unchanged authoritative cursor");
	const std::size_t afterPipelineRejection = client.receipt.messages.size();
	CHECK(SendIntent(client, admitted.peerIdentity, 2, InitialRevision) &&
		QueueArrived(listener, client),
		"duplicate retained command arrives");
	CHECK(server.pumpInbound().duplicateReceiptsReplayed == 1 &&
		execution.calls == 1 &&
		WaitUntil(listener, {&client}, [&] {
			return client.receipt.messages.size() == afterPipelineRejection + 1;
		}), "duplicate replays cached receipt without a second execution");

	CHECK(server.publishDelta(EmptyDelta(), 21, TurnSerial) ==
		FullEngineCoopTacticalServerResult::Success,
		"committed state delta advances authority and replication together");
	CoopTacticalIntentReceipt terminal;
	terminal.peerIdentity = admitted.peerIdentity;
	terminal.commandId = 2;
	terminal.status = interrupted ? CoopTacticalIntentReceiptStatus::Cancelled : CoopTacticalIntentReceiptStatus::Applied;
	terminal.reason = interrupted ? CoopTacticalIntentReceiptReason::NativeAttackInterrupted : CoopTacticalIntentReceiptReason::None;
	terminal.simulationTick = 1234;
	CHECK(server.recordReceipt(terminal) ==
		FullEngineCoopTacticalServerResult::Success,
		"host terminal receipt replaces retained Queued receipt");
	const std::size_t receiptBeforeTerminal = client.receipt.messages.size();
	const std::size_t orderStart = client.order.size();
	CHECK(server.flushOutbound().result ==
		FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&client}, [&] {
			return client.delta.messages.size() == 1 &&
			client.receipt.messages.size() == receiptBeforeTerminal + 1;
		}), "delta and terminal receipt reach the client");
	CHECK(client.order.size() >= orderStart + 2 &&
		client.order[orderStart] == "delta" &&
		client.order[orderStart + 1] == "receipt",
		"committed delta is queued before its terminal receipt");
	receipt = DecodeLastReceipt(client);
	CHECK(receipt.commandId == 2 &&
		receipt.status == terminal.status && receipt.reason == terminal.reason &&
		receipt.authoritativeSequence == 2 &&
		receipt.nextExpectedCommandId == 3,
		"terminal receipt retains server-owned sequence and command cursor");
	CoopTacticalDelta delta;
	CHECK(DecodeCoopTacticalDelta(client.delta.messages.back(), delta) ==
		CoopTacticalCodecResult::Success &&
		SendDeltaAck(client, delta, admitted.peerIdentity) &&
		QueueArrived(listener, client) &&
		server.pumpInbound().acknowledgementsAccepted == 1,
		"exact cumulative delta ACK restores input readiness");

	execution.mode = PublishingExecutionSink::Mode::RejectedTerminal;
	CHECK(SendIntent(client, admitted.peerIdentity, 3, 21) &&
		QueueArrived(listener, client),
		"host-rejected exact command queues");
	CHECK(server.pumpInbound().intentsConsumed == 1 &&
		execution.calls == 2 && execution.recordResult ==
			FullEngineCoopTacticalServerResult::Success &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.nextExpectedCommandId == 4 &&
		commandState.pendingCommands == 0,
		"retry after the prior terminal consumes once and leaves no obligation");
	CHECK(WaitUntil(listener, {&client}, [&] {
		return DecodeLastReceipt(client).commandId == 3;
	}) && DecodeLastReceipt(client).reason ==
		CoopTacticalIntentReceiptReason::ActorUnavailable,
		"host rejection reason is preserved instead of coordinator duplication");

	execution.mode = PublishingExecutionSink::Mode::AppliedTerminal;
	execution.readyToExecute = false;
	CHECK(SendIntent(client, admitted.peerIdentity, 4, 21) &&
		QueueArrived(listener, client),
		"readiness fixture queues exact intent");
	const FullEngineCoopTacticalServerPumpResult blocked =
		server.pumpInbound();
	CHECK(blocked.backpressured &&
		blocked.result ==
			FullEngineCoopTacticalServerResult::ExecutionBackpressured &&
		listener.pendingInboundCount() == 0 && execution.calls == 2 &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.nextExpectedCommandId == 4,
		"not-ready host leaves all inbound bytes and command cursor untouched");
	execution.readyToExecute = true;
	CHECK(server.pumpInbound().intentsConsumed == 1 && execution.calls == 3 &&
		listener.pendingInboundCount() == 0,
		"readiness recovery executes the retained transport frame once");

	std::array<std::uint8_t, TacticalIntentHeaderWireSize> malformed{};
	malformed.fill(0xff);
	CHECK(client.peer->SendMessage(CoopTacticalIntentMessageName,
		malformed.data(), malformed.size(), client.server, false) &&
		QueueArrived(listener, client),
		"malformed fixed-bound intent queues for main-thread decode");
	CHECK(server.pumpInbound().inputsRejected == 1 && execution.calls == 3 &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.nextExpectedCommandId == 5,
		"malformed ingress never consumes authority sequence");
	CHECK(SendIntent(client, admitted.peerIdentity, 6, 21) &&
		QueueArrived(listener, client),
		"future command ID queues");
	CHECK(server.pumpInbound().result ==
		FullEngineCoopTacticalServerResult::Success &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.nextExpectedCommandId == 5 && execution.calls == 3,
		"future command receives non-consuming rejection without execution");
	execution.mode = PublishingExecutionSink::Mode::NoReceipt;
	CHECK(SendIntent(client, admitted.peerIdentity, 5, 21) &&
		QueueArrived(listener, client),
		"exact cursor remains usable after future-ID rejection");
	const FullEngineCoopTacticalServerPumpResult receiptBlocked =
		server.pumpInbound();
	CHECK(receiptBlocked.result ==
			FullEngineCoopTacticalServerResult::ExecutionBackpressured &&
		receiptBlocked.intentsConsumed == 1 && execution.calls == 4 &&
		listener.pendingInboundCount() == 0 &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.nextExpectedCommandId == 6 &&
		commandState.pendingCommands == 1,
		"missing host receipt keeps its reservation without replaying consumed input");
	CoopTacticalIntentReceipt retriedReceipt;
	retriedReceipt.peerIdentity = admitted.peerIdentity;
	retriedReceipt.commandId = 5;
	retriedReceipt.status = CoopTacticalIntentReceiptStatus::Applied;
	retriedReceipt.reason = CoopTacticalIntentReceiptReason::None;
	CHECK(server.recordReceipt(retriedReceipt) ==
		FullEngineCoopTacticalServerResult::Success &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.pendingCommands == 0,
		"host can retry its reserved terminal receipt after pump returns");

	client.peer->Shutdown(20);
	CHECK(WaitUntil(listener, {&client}, [&] {
		return listener.authenticatedPeerCount() == 0;
	}) && server.reconcilePeers() ==
		FullEngineCoopTacticalServerResult::Success &&
		ingress.actorBindingCount() == 0,
		"disconnect removes transport mapping and actor ACL");
	DestroyClient(client);

	Client reconnect;
	CHECK(StartClient(reconnect, listenerConfiguration.endpoint.port),
		"reconnect transport starts");
	AdmissionResponse reconnected;
	CHECK(Admit(listener, reconnect, authority, reconnected, &admitted) &&
		reconnected.peerIdentity == admitted.peerIdentity &&
		server.reconcilePeers() ==
			FullEngineCoopTacticalServerResult::Success &&
		server.replication().peerPhase(admitted.peerIdentity) ==
			CoopTacticalPeerPhase::NeedsBaseline,
		"same credential reconnects only into fresh-baseline phase");
	CHECK(server.stageBaseline(admitted.peerIdentity, snapshot) ==
		FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result ==
			FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&reconnect}, [&] {
			return reconnect.baseline.messages.size() == 1;
		}), "reconnect baseline flushes");
	baseline = DecodeLastBaseline(reconnect);
	CHECK(baseline.nextExpectedCommandId == 6,
		"reconnect baseline resynchronizes admission-epoch command cursor");
	CHECK(SendBaselineAck(reconnect, baseline, admitted.peerIdentity) &&
		QueueArrived(listener, reconnect) &&
		server.pumpInbound().acknowledgementsAccepted == 1 &&
		ingress.actorBindingCount() == 1,
		"reconnect exact baseline ACK restores its assignment ACL");

	CHECK(server.publishDelta(EmptyDelta(), 22, TurnSerial) ==
		FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result ==
			FullEngineCoopTacticalServerResult::Success &&
		server.publishDelta(EmptyDelta(), 23, TurnSerial) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.publishDelta(EmptyDelta(), 24, TurnSerial) ==
			FullEngineCoopTacticalServerResult::Success,
		"bounded delta history advances while first delta stays unacknowledged");
	std::array<PeerIdentity, MaximumCoopTacticalSessionPeers> needs{};
	CHECK(server.peersNeedingBaseline(needs) == 1 &&
		needs[0] == admitted.peerIdentity && ingress.actorBindingCount() == 0,
		"delta eviction forces deterministic resync and clears actor ACL");
	const FullEngineCoopTacticalServerDrainState beforeEnd =
		server.drainState();
	CHECK(beforeEnd.worldActive && beforeEnd.peersAwaitingReplication == 1 &&
		!beforeEnd.drained(),
		"drain diagnostics expose unfinished world replication");
	CHECK(server.stageBaseline(admitted.peerIdentity, snapshot) ==
		FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result ==
			FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&reconnect}, [&] {
			return reconnect.baseline.messages.size() == 2;
		}), "resync baseline replaces evicted delta history");
	baseline = DecodeLastBaseline(reconnect);
	CHECK(SendBaselineAck(reconnect, baseline, admitted.peerIdentity) &&
		QueueArrived(listener, reconnect) &&
		server.pumpInbound().acknowledgementsAccepted == 1,
		"resync baseline ACK returns peer to active phase");
	execution.mode = PublishingExecutionSink::Mode::RetainedQueued;
	CHECK(SendIntent(reconnect, admitted.peerIdentity, 6, 24) &&
		QueueArrived(listener, reconnect) &&
		server.pumpInbound().intentsConsumed == 1 &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.pendingCommands == 1 && !server.drainState().ordersSettled(),
		"offline-receipt fixture retains one accepted command");
	reconnect.peer->Shutdown(20);
	CHECK(WaitUntil(listener, {&reconnect}, [&] {
		return listener.authenticatedPeerCount() == 0;
	}) && server.reconcilePeers() ==
		FullEngineCoopTacticalServerResult::Success,
		"offline-receipt peer disconnects before terminal publication");
	terminal = CoopTacticalIntentReceipt{};
	terminal.peerIdentity = admitted.peerIdentity;
	terminal.commandId = 6;
	terminal.status = CoopTacticalIntentReceiptStatus::Applied;
	terminal.reason = CoopTacticalIntentReceiptReason::None;
	CHECK(server.recordReceipt(terminal) ==
		FullEngineCoopTacticalServerResult::Success &&
		server.drainState().ordersSettled() &&
		server.drainState().pendingReplicationReceipts == 0,
		"offline terminal retires host obligation without blocking on delivery");
	CHECK(server.endWorld() == FullEngineCoopTacticalServerResult::Success &&
		!server.worldActive() && !server.drained() &&
		server.transportRestartRequired() &&
		server.takeTransportRestartRequired() &&
		!server.takeTransportRestartRequired() && !server.drained(),
		"offline pending wire receipt does not block world teardown restart");

	listener.stop(20);
	CHECK(server.drained(),
		"checkpoint drain waits for the admission transport to stop");
	DestroyClient(reconnect);
	CHECK(StartListener(listener, listenerConfiguration),
		"transport restarts after the explicit world-unload signal");
	Client nextWorldClient;
	CHECK(StartClient(nextWorldClient, listenerConfiguration.endpoint.port),
		"same peer opens a transport for the next world");
	AdmissionResponse nextWorldAdmission;
	CHECK(Admit(listener, nextWorldClient, authority,
		nextWorldAdmission, &admitted) &&
		nextWorldAdmission.peerIdentity == admitted.peerIdentity,
		"retained admission credential reconnects after world unload");
	CHECK(server.beginWorld(8, 1, 4) ==
		FullEngineCoopTacticalServerResult::Success &&
		server.reconcilePeers() ==
			FullEngineCoopTacticalServerResult::Success &&
		server.replaceAssignments(&assignment, 1) ==
			FullEngineCoopTacticalServerResult::Success,
		"next tactical generation begins with the retained peer identity");
	const TacticalWorldSnapshot nextSnapshot = Snapshot(8, 4);
	CHECK(server.stageBaseline(admitted.peerIdentity, nextSnapshot) ==
		FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result ==
			FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&nextWorldClient}, [&] {
			return nextWorldClient.baseline.messages.size() == 1;
		}), "next-world reconnect receives a fresh baseline");
	CHECK(DecodeLastBaseline(nextWorldClient).nextExpectedCommandId == 7,
		"next-world baseline preserves admission-epoch cursor across offline receipt retirement");
	baseline = DecodeLastBaseline(nextWorldClient);
	CHECK(SendBaselineAck(nextWorldClient, baseline, admitted.peerIdentity) &&
		QueueArrived(listener, nextWorldClient) &&
		server.pumpInbound().acknowledgementsAccepted == 1,
		"teardown fixture activates the next-world peer");
	execution.blockReadyAtCall = execution.readyCalls + 2;
	CHECK(SendIntent(nextWorldClient, admitted.peerIdentity, 7, 1) &&
		QueueArrived(listener, nextWorldClient),
		"teardown fixture queues an exact unconsumed intent");
	const FullEngineCoopTacticalServerPumpResult deferred =
		server.pumpInbound();
	CHECK(deferred.result ==
			FullEngineCoopTacticalServerResult::ExecutionBackpressured &&
		deferred.intentsConsumed == 0 &&
		server.drainState().inboundMessages == 1 &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.nextExpectedCommandId == 7,
		"readiness loss between probe and authorization retains one deferred intent without consuming its cursor");
	CHECK(server.discardInboundAfterTransportStop() ==
		FullEngineCoopTacticalServerResult::InvalidContext &&
		server.drainState().inboundMessages == 1,
		"live authenticated transport cannot discard deferred tactical input");
	listener.stop(20);
	CHECK(server.reconcilePeers() ==
			FullEngineCoopTacticalServerResult::Success &&
		server.discardInboundAfterTransportStop() ==
			FullEngineCoopTacticalServerResult::Success &&
		server.drainState().inboundMessages == 0 &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.nextExpectedCommandId == 7,
		"stopped and reconciled transport retires deferred bytes without advancing authority cursor");
	CHECK(server.endWorld() == FullEngineCoopTacticalServerResult::Success &&
		server.takeTransportRestartRequired(),
		"retired deferred input permits the next world to end through the restart contract");
	CHECK(server.drained(),
		"checkpoint drain waits until authenticated transport state is cleared");
	DestroyClient(nextWorldClient);
}

void TestGroundPickupPrivateRevisionGate()
{
	SequentialTokenSource tokens;
	PublishingExecutionSink execution;
	FullEngineCoopIngress ingress(tokens, execution);
	const auto authority = Authority();
	CHECK(ingress.beginAdmissionSession(authority) == FullEngineCoopStartResult::Success,
		"ground pickup admission starts");
	FullEngineCoopAdmissionListener listener(ingress);
	FullEngineCoopAdmissionListenerConfiguration configuration;
	configuration.campaignBootstrap = Bootstrap(authority);
	CHECK(StartListener(listener, configuration), "ground pickup socket starts");
	Client client;
	AdmissionResponse admitted;
	CHECK(StartClient(client, configuration.endpoint.port) && Admit(listener, client, authority, admitted),
		"ground pickup peer authenticates");
	FullEngineCoopTacticalServer server(ingress, listener);
	execution.server = &server;
	execution.mode = PublishingExecutionSink::Mode::AppliedTerminal;
	const auto peer = admitted.peerIdentity;
	const CoopTacticalActorAssignment assignment{ActorId, peer};
	CHECK(server.beginEpoch(SessionEpoch) == FullEngineCoopTacticalServerResult::Success &&
		server.beginWorld(WorldGeneration, InitialRevision, TurnSerial) == FullEngineCoopTacticalServerResult::Success &&
		server.setCampaignReadyPeers(&peer, 1) == FullEngineCoopTacticalServerResult::Success &&
		server.replaceAssignments(&assignment, 1) == FullEngineCoopTacticalServerResult::Success &&
		server.stageBaseline(peer, Snapshot(WorldGeneration, TurnSerial)) == FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result == FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&client}, [&] { return client.baseline.messages.size() == 1; }) &&
		SendBaselineAck(client, DecodeLastBaseline(client), peer) && QueueArrived(listener, client) &&
		server.pumpInbound().acknowledgementsAccepted == 1, "ground pickup baseline grants exact actor authority");
	CoopOwnerInventorySnapshot inventory;
	inventory.actor = ActorId;
	inventory.worldGeneration = WorldGeneration;
	inventory.inventoryRevision = 1;
	inventory.usesNewInventory = true;
	inventory.slots = {{0, 0, 0, 0, CoopInventorySlotSupport::Empty}};
	inventory.groundGrid = 1001;
	inventory.groundLevel = 0;
	inventory.groundItems = {{{19, 3}, {0, 45, 2, 93, CoopInventorySlotSupport::OrdinarySwappable,
		CoopInventoryStatusKind::MedicalKitPoints, 170}}};
	inventory.nearbyLoot = {{1002, 0, true}};
	const auto send = [&](std::uint64_t command, TacticalWorldItemId item, std::uint64_t revision) {
		TacticalIntent intent;
		intent.sessionEpoch = SessionEpoch;
		intent.claimedPeerIdentity = peer;
		intent.commandId = command;
		intent.worldGeneration = WorldGeneration;
		intent.baseRevision = InitialRevision;
		intent.turnSerial = TurnSerial;
		intent.actor = ActorId;
		intent.payload = PickupWorldItemTacticalIntent{item, 14, revision};
		std::vector<std::uint8_t> bytes;
		return EncodeTacticalIntent(intent, bytes) == TacticalIntentCodecResult::Success &&
			client.peer->SendMessage(CoopTacticalIntentMessageName, bytes.data(), bytes.size(), client.server, false) &&
			QueueArrived(listener, client);
	};
	const auto reject = [&](std::uint64_t command, TacticalWorldItemId item, std::uint64_t revision) {
		const auto receipts = client.receipt.messages.size();
		const auto calls = execution.calls;
		CHECK(send(command, item, revision), "pickup rejection fixture submits exact wire request");
		const auto pumped = server.pumpInbound();
		CHECK(pumped.intentsConsumed == 1 && pumped.inputsRejected == 1 && execution.calls == calls &&
			WaitUntil(listener, {&client}, [&] { return client.receipt.messages.size() == receipts + 1; }) &&
			DecodeLastReceipt(client).reason == CoopTacticalIntentReceiptReason::RevisionMismatch,
			"unknown, stale or unsent ground identity rejects before native execution");
	};
	reject(1, {19, 3}, 1);
	CHECK(server.stageInventory(peer, inventory) == FullEngineCoopTacticalServerResult::Success &&
		!server.hasGroundItemRevision(peer, ActorId, 1, {19, 3}) &&
		server.flushOutbound().result == FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&client}, [&] { return client.inventory.messages.size() == 1; }) &&
		server.hasGroundItemRevision(peer, ActorId, 1, {19, 3}), "only sent ground listing authorizes next pickup");
	reject(2, {19, 4}, 1);
	reject(3, {20, 3}, 1);
	inventory.inventoryRevision = 2;
	inventory.groundItems[0].id.incarnation = 4;
	CHECK(server.stageInventory(peer, inventory) == FullEngineCoopTacticalServerResult::Success,
		"ground slot is replaced without public revision change");
	reject(4, {19, 3}, 1);
	reject(5, {19, 3}, 2);
	const auto receipts = client.receipt.messages.size();
	CHECK(send(6, {19, 4}, 2) && server.pumpInbound().intentsConsumed == 1 && execution.calls == 1 &&
		WaitUntil(listener, {&client}, [&] { return client.receipt.messages.size() == receipts + 1; }) &&
		DecodeLastReceipt(client).status == CoopTacticalIntentReceiptStatus::Applied &&
		std::get<PickupWorldItemTacticalIntent>(execution.lastIntent.payload).item == TacticalWorldItemId({19, 4}),
		"only exact current sent ground item reaches native authority");
	CHECK(send(6, {19, 4}, 2) && server.pumpInbound().duplicateReceiptsReplayed == 1 && execution.calls == 1 &&
		WaitUntil(listener, {&client}, [&] { return client.receipt.messages.size() == receipts + 2; }),
		"duplicate pickup replays receipt without a second native mutation");
	execution.mode = PublishingExecutionSink::Mode::RetainedQueued;
	CHECK(send(7, {19, 4}, 2) && server.pumpInbound().intentsConsumed == 1 && execution.calls == 2 &&
		WaitUntil(listener, {&client}, [&] { return client.receipt.messages.size() == receipts + 3; }),
		"pickup native command may be retained until exact mutation outcome");
	const auto order = client.order.size();
	inventory.inventoryRevision = 3;
	inventory.slots[0] = inventory.groundItems[0].summary;
	inventory.groundItems.clear();
	CoopTacticalIntentReceipt terminal;
	terminal.peerIdentity = peer;
	terminal.commandId = 7;
	terminal.simulationTick = 599;
	terminal.status = CoopTacticalIntentReceiptStatus::Applied;
	terminal.reason = CoopTacticalIntentReceiptReason::None;
	CHECK(server.stageInventory(peer, inventory) == FullEngineCoopTacticalServerResult::Success &&
		server.recordReceipt(terminal) == FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result == FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&client}, [&] { return client.receipt.messages.size() == receipts + 4; }) &&
		client.order.size() == order + 2 && client.order[order] == "inventory" && client.order[order + 1] == "receipt" &&
		!server.hasGroundItemRevision(peer, ActorId, 2, {19, 4}) && !server.hasGroundItemRevision(peer, ActorId, 3, {19, 4}),
		"carried stack and ground retirement publish atomically before Applied receipt");
	reject(8, {19, 4}, 3);
	CHECK(server.hasInventoryRevision(peer, ActorId, 3) &&
		!server.hasGroundItemRevision(peer, ActorId, 3, {1002, 1}),
		"published nearby medical location carries no pickable item identity or capability");
	listener.stop(20);
	DestroyClient(client);
}

void TestTransferPrivateRevisionsAndOwnershipLifetime()
{
	SequentialTokenSource tokens;
	PublishingExecutionSink execution;
	FullEngineCoopIngress ingress(tokens, execution);
	const AuthorityConfiguration authority = Authority();
	CHECK(ingress.beginAdmissionSession(authority) == FullEngineCoopStartResult::Success,
		"transfer socket admission starts");
	FullEngineCoopAdmissionListener listener(ingress);
	FullEngineCoopAdmissionListenerConfiguration listenerConfiguration;
	listenerConfiguration.campaignBootstrap = Bootstrap(authority);
	CHECK(StartListener(listener, listenerConfiguration), "transfer socket listener starts");
	std::array<Client, 2> clients;
	std::array<AdmissionResponse, 2> admitted;
	for (std::size_t index = 0; index < clients.size(); ++index)
		CHECK(StartClient(clients[index], listenerConfiguration.endpoint.port) &&
			Admit(listener, clients[index], authority, admitted[index]), "transfer peers authenticate");
	FullEngineCoopTacticalServer server(ingress, listener);
	execution.server = &server;
	execution.mode = PublishingExecutionSink::Mode::AppliedTerminal;
	const TacticalEntityId target{2, 1};
	const TacticalEntityId outsider{3, 1};
	const std::array<PeerIdentity, 2> peers{admitted[0].peerIdentity, admitted[1].peerIdentity};
	const std::array<CoopTacticalActorAssignment, 3> assignments{{
		{ActorId, peers[0]}, {target, peers[0]}, {outsider, peers[1]}}};
	const auto snapshot = Snapshot(WorldGeneration, TurnSerial, 3);
	CHECK(server.beginEpoch(SessionEpoch) == FullEngineCoopTacticalServerResult::Success &&
		server.beginWorld(WorldGeneration, InitialRevision, TurnSerial) == FullEngineCoopTacticalServerResult::Success &&
		server.setCampaignReadyPeers(peers.data(), peers.size()) == FullEngineCoopTacticalServerResult::Success &&
		server.replaceAssignments(assignments.data(), assignments.size()) == FullEngineCoopTacticalServerResult::Success,
		"transfer coordinator publishes two owned actors and a different peer's actor");
	for (std::size_t index = 0; index < clients.size(); ++index)
	{
		CHECK(server.stageBaseline(peers[index], snapshot) == FullEngineCoopTacticalServerResult::Success &&
			server.flushOutbound().result == FullEngineCoopTacticalServerResult::Success &&
			WaitUntil(listener, {&clients[0], &clients[1]}, [&] { return clients[index].baseline.messages.size() == 1; }),
			"transfer peers receive exact baselines");
		CHECK(SendBaselineAck(clients[index], DecodeLastBaseline(clients[index]), peers[index]) &&
			QueueArrived(listener, clients[index]) && server.pumpInbound().acknowledgementsAccepted == 1,
			"transfer baseline ACK enables exact actor bindings");
	}
	std::vector<CoopInventorySlotSummary> sourceSlots{
		{0, 991, 1, 93, CoopInventorySlotSupport::OrdinarySwappable},
		{1, 0, 0, 0, CoopInventorySlotSupport::Empty}};
	std::vector<CoopInventorySlotSummary> targetSlots{
		{0, 0, 0, 0, CoopInventorySlotSupport::Empty},
		{1, 0, 0, 0, CoopInventorySlotSupport::Empty}};
	CHECK(server.stageInventory(peers[0], ActorId, 1, true, sourceSlots) == FullEngineCoopTacticalServerResult::Success &&
		server.stageInventory(peers[1], outsider, 1, true, targetSlots) == FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result == FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&clients[0], &clients[1]}, [&] {
			return clients[0].inventory.messages.size() == 1 && clients[1].inventory.messages.size() == 1;
		}), "only source and outsider inventory streams have been published initially");
	const auto sendTransfer = [&](std::uint64_t command, TacticalEntityId recipient,
		std::uint64_t sourceRevision, std::uint64_t targetRevision) {
		TacticalIntent intent;
		intent.sessionEpoch = SessionEpoch;
		intent.claimedPeerIdentity = peers[0];
		intent.commandId = command;
		intent.worldGeneration = WorldGeneration;
		intent.baseRevision = InitialRevision;
		intent.turnSerial = TurnSerial;
		intent.actor = ActorId;
		intent.payload = TransferInventoryItemTacticalIntent{recipient, 0, 1, sourceRevision, targetRevision};
		std::vector<std::uint8_t> bytes;
		return EncodeTacticalIntent(intent, bytes) == TacticalIntentCodecResult::Success &&
			clients[0].peer->SendMessage(CoopTacticalIntentMessageName, bytes.data(), bytes.size(),
				clients[0].server, false) && QueueArrived(listener, clients[0]);
	};
	const auto expectRejected = [&](std::uint64_t command, TacticalEntityId recipient,
		std::uint64_t sourceRevision, std::uint64_t targetRevision, const char* message) {
		const auto receiptCount = clients[0].receipt.messages.size();
		const auto executionCount = execution.calls;
		CHECK(sendTransfer(command, recipient, sourceRevision, targetRevision), message);
		const auto pumped = server.pumpInbound();
		CHECK(pumped.intentsConsumed == 1 && pumped.inputsRejected == 1 && execution.calls == executionCount &&
			WaitUntil(listener, {&clients[0], &clients[1]}, [&] {
				return clients[0].receipt.messages.size() == receiptCount + 1;
			}) && DecodeLastReceipt(clients[0]).reason == CoopTacticalIntentReceiptReason::RevisionMismatch,
			message);
	};
	expectRejected(1, target, 1, 1, "recipient revision never sent to source owner rejects before execution");
	CHECK(server.stageInventory(peers[0], target, 1, true, targetSlots) == FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result == FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&clients[0]}, [&] { return clients[0].inventory.messages.size() == 2; }),
		"recipient gets its own independent private revision");
	sourceSlots[0].firstCondition = 92;
	CHECK(server.stageInventory(peers[0], ActorId, 2, true, sourceSlots) == FullEngineCoopTacticalServerResult::Success,
		"source inventory changes independently of public revision");
	expectRejected(2, target, 1, 1, "stale source revision rejects even with current recipient revision");
	targetSlots[0] = {0, 992, 1, 94, CoopInventorySlotSupport::OrdinarySwappable};
	CHECK(server.stageInventory(peers[0], target, 2, true, targetSlots) == FullEngineCoopTacticalServerResult::Success,
		"recipient inventory changes independently of source inventory");
	expectRejected(3, target, 2, 1, "stale recipient revision rejects even with current source revision");
	const auto rejectedReceiptCount = clients[0].receipt.messages.size();
	CHECK(sendTransfer(3, target, 2, 2) && server.pumpInbound().duplicateReceiptsReplayed == 1 && execution.calls == 0 &&
		WaitUntil(listener, {&clients[0]}, [&] { return clients[0].receipt.messages.size() == rejectedReceiptCount + 1; }) &&
		DecodeLastReceipt(clients[0]).status == CoopTacticalIntentReceiptStatus::Rejected,
		"fresh revisions cannot revive a duplicate rejected transfer");
	expectRejected(4, outsider, 2, 1, "other peer's published revision cannot authorize recipient inventory access");
	expectRejected(5, TacticalEntityId{target.slot, target.incarnation + 1}, 2, 2,
		"replacement incarnation cannot borrow previous recipient private stream");
	const auto beforeApplied = clients[0].receipt.messages.size();
	CHECK(sendTransfer(6, target, 2, 2) && server.pumpInbound().intentsConsumed == 1 && execution.calls == 1 &&
		WaitUntil(listener, {&clients[0]}, [&] { return clients[0].receipt.messages.size() == beforeApplied + 1; }) &&
		DecodeLastReceipt(clients[0]).status == CoopTacticalIntentReceiptStatus::Applied &&
		std::get<TransferInventoryItemTacticalIntent>(execution.lastIntent.payload).target == target,
		"both owned exact private revisions reach native execution once");
	CHECK(sendTransfer(6, target, 2, 2) && server.pumpInbound().duplicateReceiptsReplayed == 1 && execution.calls == 1 &&
		WaitUntil(listener, {&clients[0]}, [&] { return clients[0].receipt.messages.size() == beforeApplied + 2; }),
		"duplicate applied transfer replays outcome without mutating twice");
	execution.mode = PublishingExecutionSink::Mode::RetainedQueued;
	CHECK(sendTransfer(7, target, 2, 2) && server.pumpInbound().intentsConsumed == 1 && execution.calls == 2,
		"transfer retains native request for two-inventory publication checks");
	CHECK(WaitUntil(listener, {&clients[0]}, [&] { return clients[0].receipt.messages.size() == beforeApplied + 3; }),
		"queued transfer result arrives before terminal dependency fixture");
	const auto publicationOrder = clients[0].order.size();
	targetSlots[1] = sourceSlots[0];
	targetSlots[1].slot = 1;
	sourceSlots[0] = {0, 0, 0, 0, CoopInventorySlotSupport::Empty};
	CoopTacticalIntentReceipt terminal;
	terminal.peerIdentity = peers[0];
	terminal.commandId = 7;
	terminal.simulationTick = 599;
	terminal.status = CoopTacticalIntentReceiptStatus::Applied;
	terminal.reason = CoopTacticalIntentReceiptReason::None;
	CHECK(server.stageInventory(peers[0], ActorId, 3, true, sourceSlots) == FullEngineCoopTacticalServerResult::Success &&
		server.stageInventory(peers[0], target, 3, true, targetSlots) == FullEngineCoopTacticalServerResult::Success &&
		server.recordReceipt(terminal) == FullEngineCoopTacticalServerResult::Success &&
		!server.hasInventoryRevision(peers[0], ActorId, 3) && !server.hasInventoryRevision(peers[0], target, 3) &&
		server.flushOutbound().result == FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&clients[0]}, [&] { return clients[0].receipt.messages.size() == beforeApplied + 4; }) &&
		clients[0].order.size() == publicationOrder + 3 &&
		clients[0].order[publicationOrder] == "inventory" &&
		clients[0].order[publicationOrder + 1] == "inventory" &&
		clients[0].order[publicationOrder + 2] == "receipt" &&
		server.hasInventoryRevision(peers[0], ActorId, 3) && server.hasInventoryRevision(peers[0], target, 3) &&
		clients[1].inventory.messages.size() == 1,
		"both independent owner inventory replacements precede Applied and remain private to that owner");
	CHECK(sendTransfer(8, target, 3, 3) && server.pumpInbound().intentsConsumed == 1 && execution.calls == 3,
		"fresh transfer retains a native request for ownership-lifetime checks");
	auto changed = assignments;
	changed[1].peerIdentity = peers[1];
	CHECK(server.replaceAssignments(assignments.data(), assignments.size()) == FullEngineCoopTacticalServerResult::Success &&
		server.replaceAssignments(changed.data(), changed.size()) == FullEngineCoopTacticalServerResult::Busy &&
		server.replaceAssignments(nullptr, 0) == FullEngineCoopTacticalServerResult::Busy &&
		server.replication().assignmentCount() == assignments.size() &&
		server.replication().assignment(1)->peerIdentity == peers[0] &&
		ingress.actorBindingCount() == assignments.size() &&
		server.hasInventoryRevision(peers[0], target, 3),
		"retained transfer keeps ownership and private streams stable; identical publication stays idempotent");
	clients[0].peer->Shutdown(20);
	CHECK(WaitUntil(listener, {&clients[0], &clients[1]}, [&] { return listener.authenticatedPeerCount() == 1; }) &&
		server.reconcilePeers() == FullEngineCoopTacticalServerResult::Success &&
		server.replaceAssignments(changed.data(), changed.size()) == FullEngineCoopTacticalServerResult::Busy,
		"disconnect cannot transfer recipient ownership under an outstanding native command");
	terminal.commandId = 8;
	terminal.simulationTick = 600;
	terminal.status = CoopTacticalIntentReceiptStatus::Applied;
	terminal.reason = CoopTacticalIntentReceiptReason::None;
	FullEngineCoopTacticalPeerCommandState state;
	CHECK(server.recordReceipt(terminal) == FullEngineCoopTacticalServerResult::Success &&
		server.peerCommandState(peers[0], state) && state.pendingCommands == 0,
		"disconnected peer's native terminal outcome releases ownership reservation without reconnect");
	auto invalid = changed;
	invalid[1].actor = invalid[0].actor;
	CHECK(server.replaceAssignments(invalid.data(), invalid.size()) != FullEngineCoopTacticalServerResult::Success &&
		server.replication().assignment(1)->actor == target &&
		server.replication().assignment(1)->peerIdentity == peers[0],
		"invalid replacement remains transactional after ownership reservation ends");
	CHECK(server.replaceAssignments(changed.data(), changed.size()) == FullEngineCoopTacticalServerResult::Success &&
		server.replication().assignment(1)->peerIdentity == peers[1],
		"completed transfer allows a later explicit ownership change");
	listener.stop(20);
	for (auto& client : clients) DestroyClient(client);
}

// `itemOrder`: 1 the chosen things of a pile, 2 an attachment taken off, 3 the
// robot's ammunition, 4 a click in the item box, each with the revision of the inventory
// the player saw.
void TestOwnerInventoryTransportAndCommandGate(bool drop = false, unsigned itemOrder = 0)
{
	SequentialTokenSource tokens;
	PublishingExecutionSink execution;
	FullEngineCoopIngress ingress(tokens, execution);
	const AuthorityConfiguration authority = Authority();
	CHECK(ingress.beginAdmissionSession(authority) == FullEngineCoopStartResult::Success,
		"private inventory admission starts");
	FullEngineCoopAdmissionListener listener(ingress);
	FullEngineCoopAdmissionListenerConfiguration listenerConfiguration;
	listenerConfiguration.campaignBootstrap = Bootstrap(authority);
	CHECK(StartListener(listener, listenerConfiguration), "private inventory listener starts");
	std::array<Client, 2> clients;
	std::array<AdmissionResponse, 2> admitted;
	for (std::size_t index = 0; index < clients.size(); ++index)
		CHECK(StartClient(clients[index], listenerConfiguration.endpoint.port) &&
			Admit(listener, clients[index], authority, admitted[index]),
			"private inventory peers authenticate separately");
	FullEngineCoopTacticalServerConfiguration configuration;
	configuration.replication.maximumInFlightDeltasPerPeer = 1;
	FullEngineCoopTacticalServer server(ingress, listener, configuration);
	execution.server = &server;
	execution.mode = PublishingExecutionSink::Mode::AppliedTerminal;
	const std::array<PeerIdentity, 2> peers{admitted[0].peerIdentity, admitted[1].peerIdentity};
	const std::array<CoopTacticalActorAssignment, 2> assignments{{
		{ActorId, peers[0]}, {{2, 1}, peers[1]}}};
	const TacticalWorldSnapshot snapshot = Snapshot(WorldGeneration, TurnSerial, 2);
	CHECK(server.beginEpoch(SessionEpoch) == FullEngineCoopTacticalServerResult::Success &&
		server.beginWorld(WorldGeneration, InitialRevision, TurnSerial) == FullEngineCoopTacticalServerResult::Success &&
		server.setCampaignReadyPeers(peers.data(), peers.size()) == FullEngineCoopTacticalServerResult::Success &&
		server.replaceAssignments(assignments.data(), assignments.size()) == FullEngineCoopTacticalServerResult::Success,
		"private inventory coordinator binds disjoint actors");
	for (std::size_t index = 0; index < clients.size(); ++index)
	{
		CHECK(server.stageBaseline(peers[index], snapshot) == FullEngineCoopTacticalServerResult::Success &&
			server.flushOutbound().result == FullEngineCoopTacticalServerResult::Success &&
			WaitUntil(listener, {&clients[0], &clients[1]}, [&] { return clients[index].baseline.messages.size() == 1; }),
			"private inventory baseline reaches each exact peer");
		CHECK(SendBaselineAck(clients[index], DecodeLastBaseline(clients[index]), peers[index]) &&
			QueueArrived(listener, clients[index]) && server.pumpInbound(500).acknowledgementsAccepted == 1,
			"private inventory actor authority waits for exact baseline ACK");
	}
	std::vector<CoopInventorySlotSummary> slots{
		{0, 991, 1, 93, CoopInventorySlotSupport::OrdinarySwappable},
		{1, 0, 0, 0, CoopInventorySlotSupport::Empty}};
	const std::size_t sourceSlot = drop ? 14 : 0;
	if (drop)
	{
		slots.resize(15);
		for (std::size_t slot = 0; slot < slots.size(); ++slot)
			slots[slot] = {static_cast<std::uint16_t>(slot), 0, 0, 0, CoopInventorySlotSupport::Empty};
		slots[sourceSlot] = {14, 991, 1, 93, CoopInventorySlotSupport::OrdinarySwappable};
		TacticalIntent missingInventory;
		missingInventory.sessionEpoch = SessionEpoch;
		missingInventory.claimedPeerIdentity = peers[1];
		missingInventory.commandId = 1;
		missingInventory.worldGeneration = WorldGeneration;
		missingInventory.baseRevision = InitialRevision;
		missingInventory.turnSerial = TurnSerial;
		missingInventory.actor = assignments[1].actor;
		missingInventory.payload = DropInventoryItemTacticalIntent{14, 1};
		std::vector<std::uint8_t> bytes;
		CHECK(EncodeTacticalIntent(missingInventory, bytes) == TacticalIntentCodecResult::Success &&
			clients[1].peer->SendMessage(CoopTacticalIntentMessageName, bytes.data(), bytes.size(), clients[1].server, false) &&
			QueueArrived(listener, clients[1]), "drop cannot fabricate an inventory revision before first owner publication");
		const auto rejected = server.pumpInbound(500);
		CHECK(rejected.intentsConsumed == 1 && rejected.inputsRejected == 1 && execution.calls == 0 &&
			WaitUntil(listener, {&clients[0], &clients[1]}, [&] { return clients[1].receipt.messages.size() == 1; }) &&
			DecodeLastReceipt(clients[1]).reason == CoopTacticalIntentReceiptReason::RevisionMismatch,
			"drop with no successfully-sent private inventory is rejected before native preparation");
	}
	CHECK(server.stageInventory(peers[0], ActorId, 1, true, slots) == FullEngineCoopTacticalServerResult::Success &&
		!server.hasInventoryRevision(peers[0], ActorId, 1) &&
		server.flushOutbound().result == FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&clients[0], &clients[1]}, [&] { return clients[0].inventory.messages.size() == 1; }),
		"owner full-state frame uses the authenticated listener route");
	CoopOwnerInventorySnapshot received;
	CHECK(DecodeCoopOwnerInventorySnapshot(clients[0].inventory.messages[0].data(),
		clients[0].inventory.messages[0].size(), received) == CoopInventoryCodecResult::Success &&
		received.owner == peers[0] && received.actor == ActorId && received.inventoryRevision == 1 &&
		received.slots == slots && clients[1].inventory.messages.empty() &&
		server.hasInventoryRevision(peers[0], ActorId, 1) && !server.hasInventoryRevision(peers[1], ActorId, 1),
		"only the exact owner receives private item IDs and obtains the sent revision token");
	const auto sendSwap = [&](std::uint64_t command, std::uint64_t privateRevision) {
		TacticalIntent intent;
		intent.sessionEpoch = SessionEpoch;
		intent.claimedPeerIdentity = peers[0];
		intent.commandId = command;
		intent.worldGeneration = WorldGeneration;
		intent.baseRevision = InitialRevision;
		intent.turnSerial = TurnSerial;
		intent.actor = ActorId;
		intent.payload = SwapInventorySlotsTacticalIntent{0, 1, privateRevision};
		if (drop) intent.payload = DropInventoryItemTacticalIntent{14, privateRevision};
		if (itemOrder == 1) intent.payload = PickupPileTacticalIntent{1, privateRevision};
		if (itemOrder == 2) intent.payload = DetachItemTacticalIntent{0, 0, 1, 992, 1, privateRevision};
		if (itemOrder == 3) intent.payload = ReloadRobotTacticalIntent{{2, 1}, 0, AnyObjectOfStack, privateRevision};
		if (itemOrder == 4) intent.payload = ItemBoxTacticalIntent{{ItemBoxAct::Detach, 0, 0, NoItemBoxPlace, 1, NoItemBoxSlot,
			AnyItemBoxObject, 0, 991, 992}, privateRevision};
		std::vector<std::uint8_t> bytes;
		return EncodeTacticalIntent(intent, bytes) == TacticalIntentCodecResult::Success &&
			clients[0].peer->SendMessage(CoopTacticalIntentMessageName,
				bytes.data(), bytes.size(), clients[0].server, false) && QueueArrived(listener, clients[0]);
	};
	// This mutation does not change the public tactical revision. Both tokens
	// are invalid while pending. The coordinator flushes before consuming input,
	// so test the previously displayed token across that publication boundary.
	slots[sourceSlot].firstCondition = 92;
	CHECK(server.stageInventory(peers[0], ActorId, 2, true, slots) == FullEngineCoopTacticalServerResult::Success &&
		!server.hasInventoryRevision(peers[0], ActorId, 1) &&
		!server.hasInventoryRevision(peers[0], ActorId, 2) && sendSwap(1, 1),
		"new unsent private state invalidates old and guessed-new tokens before flushing");
	const auto unsent = server.pumpInbound(501);
	FullEngineCoopTacticalPeerCommandState commandState;
	CHECK(unsent.result == FullEngineCoopTacticalServerResult::Success &&
		unsent.intentsConsumed == 1 && unsent.inputsRejected == 1 && execution.calls == 0 &&
		server.peerCommandState(peers[0], commandState) && commandState.nextExpectedCommandId == 2 &&
		WaitUntil(listener, {&clients[0], &clients[1]}, [&] { return clients[0].receipt.messages.size() == 1; }),
		"superseded private token consumes once without native gameplay execution");
	CHECK(DecodeLastReceipt(clients[0]).reason == CoopTacticalIntentReceiptReason::RevisionMismatch &&
		clients[0].inventory.messages.size() == 2 && clients[0].order.size() >= 2 &&
		clients[0].order[clients[0].order.size() - 2] == "inventory" &&
		clients[0].order.back() == "receipt" && clients[1].inventory.messages.empty(),
		"private replacement precedes the consuming rejection and never reaches the other peer");
	CHECK(sendSwap(2, 1), "stale displayed private revision reaches coordinator");
	CHECK(server.pumpInbound(502).inputsRejected == 1 && execution.calls == 0 &&
		WaitUntil(listener, {&clients[0]}, [&] { return clients[0].receipt.messages.size() == 2; }) &&
		DecodeLastReceipt(clients[0]).reason == CoopTacticalIntentReceiptReason::RevisionMismatch,
		"previously sent but superseded private revision remains a side-effect-free rejection");
	CHECK(sendSwap(2, 2), "duplicate rejected command is resent with a fresh token");
	CHECK(server.pumpInbound(503).duplicateReceiptsReplayed == 1 && execution.calls == 0 &&
		WaitUntil(listener, {&clients[0]}, [&] { return clients[0].receipt.messages.size() == 3; }) &&
		DecodeLastReceipt(clients[0]).status == CoopTacticalIntentReceiptStatus::Rejected,
		"changing duplicate command payload cannot turn a prior rejection into execution");
	CHECK(sendSwap(3, 2), "fresh command uses the exact sent private revision");
	CHECK(server.pumpInbound(504).intentsConsumed == 1 && execution.calls == 1 &&
		execution.lastIntent.commandId == 3 &&
		(!drop || std::holds_alternative<DropInventoryItemTacticalIntent>(execution.lastIntent.payload)) &&
		WaitUntil(listener, {&clients[0]}, [&] { return clients[0].receipt.messages.size() == 4; }) &&
		DecodeLastReceipt(clients[0]).status == CoopTacticalIntentReceiptStatus::Applied,
		"fresh sent private revision reaches the execution sink exactly once");
	CHECK(sendSwap(3, 2) && server.pumpInbound(505).duplicateReceiptsReplayed == 1 && execution.calls == 1,
		"duplicate applied inventory command never re-executes");
	CHECK(WaitUntil(listener, {&clients[0]}, [&] { return clients[0].receipt.messages.size() == 5; }),
		"duplicate applied result reaches owner before dependency fixture");

	// Regression: private state waits for a newer public delta, but that delta
	// waits for a queued ACK. Logical private draining must not suppress ACK
	// consumption at pumpInbound's preflush boundary.
	execution.mode = PublishingExecutionSink::Mode::RetainedQueued;
	CHECK(sendSwap(4, 2) && server.pumpInbound(506).intentsConsumed == 1 && execution.calls == 2 &&
		WaitUntil(listener, {&clients[0]}, [&] { return clients[0].receipt.messages.size() == 6; }) &&
		DecodeLastReceipt(clients[0]).status == CoopTacticalIntentReceiptStatus::Queued,
		"inventory command retains one queued native obligation for the dependency fixture");
	CHECK(server.publishDelta(EmptyDelta(), InitialRevision + 1, TurnSerial) == FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result == FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&clients[0], &clients[1]}, [&] { return clients[0].delta.messages.size() == 1; }),
		"first public delta occupies the single in-flight window");
	CoopTacticalDelta firstDelta;
	CHECK(DecodeCoopTacticalDelta(clients[0].delta.messages[0], firstDelta) == CoopTacticalCodecResult::Success,
		"occupied-window delta decodes for its exact pending ACK");
	if (drop) slots[sourceSlot] = {14, 0, 0, 0, CoopInventorySlotSupport::Empty};
	else slots[sourceSlot].firstCondition = 91;
	CoopTacticalIntentReceipt terminal;
	terminal.peerIdentity = peers[0];
	terminal.commandId = 4;
	terminal.simulationTick = 907;
	terminal.status = CoopTacticalIntentReceiptStatus::Applied;
	terminal.reason = CoopTacticalIntentReceiptReason::None;
	CHECK(server.publishDelta(EmptyDelta(), InitialRevision + 2, TurnSerial) == FullEngineCoopTacticalServerResult::Success &&
		server.stageInventory(peers[0], ActorId, 3, true, slots) == FullEngineCoopTacticalServerResult::Success &&
		server.recordReceipt(terminal) == FullEngineCoopTacticalServerResult::Success,
		"new owner state and terminal receipt both depend on an unsent second public delta");
	const auto waitingForAck = server.flushOutbound();
	CoopTacticalPeerReplicationState waitingPeer;
	CHECK(waitingForAck.result == FullEngineCoopTacticalServerResult::Success &&
		waitingForAck.inventoryPending && !waitingForAck.backpressured && waitingForAck.messagesSent == 0 &&
		server.replication().peerState(peers[0], waitingPeer) && waitingPeer.inFlightDeltas == 1 &&
		waitingPeer.lastSentRevision == InitialRevision + 1 && waitingPeer.pendingReceipts == 1 &&
		!server.hasInventoryRevision(peers[0], ActorId, 3),
		"logical private dependency holds terminal receipt without pretending the socket is blocked");
	CHECK(SendDeltaAck(clients[0], firstDelta, peers[0]) && QueueArrived(listener, clients[0]),
		"the ACK that can release private publication is already queued inbound");
	const auto recovered = server.pumpInbound(507);
	CHECK(recovered.result == FullEngineCoopTacticalServerResult::Success &&
		recovered.acknowledgementsAccepted == 1 && !recovered.backpressured && !recovered.inventoryPending &&
		server.hasInventoryRevision(peers[0], ActorId, 3) && execution.calls == 2 &&
		WaitUntil(listener, {&clients[0], &clients[1]}, [&] {
			return clients[0].delta.messages.size() == 2 && clients[0].inventory.messages.size() == 3 &&
				clients[0].receipt.messages.size() == 7;
		}), "queued ACK is consumed despite private preflush waiting, releasing publication without replay");
	CHECK(clients[0].order.size() >= 3 && clients[0].order[clients[0].order.size() - 3] == "delta" &&
		clients[0].order[clients[0].order.size() - 2] == "inventory" && clients[0].order.back() == "receipt" &&
		DecodeLastReceipt(clients[0]).commandId == 4 &&
		DecodeLastReceipt(clients[0]).status == CoopTacticalIntentReceiptStatus::Applied &&
		DecodeLastReceipt(clients[0]).state.revision == InitialRevision + 2 && clients[1].inventory.messages.empty(),
		"recovery preserves exact public delta, owner replacement, terminal outcome order and owner isolation");
	if (drop)
	{
		CoopOwnerInventorySnapshot afterDrop;
		CHECK(DecodeCoopOwnerInventorySnapshot(clients[0].inventory.messages.back().data(),
			clients[0].inventory.messages.back().size(), afterDrop) ==
			CoopInventoryCodecResult::Success && afterDrop.inventoryRevision == 3 &&
			afterDrop.slots.size() > sourceSlot && afterDrop.slots[sourceSlot].support == CoopInventorySlotSupport::Empty &&
			afterDrop.slots[sourceSlot].item == 0 && afterDrop.slots[sourceSlot].count == 0,
			"drop source retirement is present in the owner replacement sent before Applied");
	}
	listener.stop(20);
	for (Client& client : clients) DestroyClient(client);
}

void TestPrivateBudgetHoldsTransientReceiptsAndWorldEnd()
{
	SequentialTokenSource tokens;
	PublishingExecutionSink execution;
	FullEngineCoopIngress ingress(tokens, execution);
	const AuthorityConfiguration authority = Authority();
	CHECK(ingress.beginAdmissionSession(authority) == FullEngineCoopStartResult::Success,
		"private drain coordinator admission begins");
	FullEngineCoopAdmissionListener listener(ingress);
	FullEngineCoopAdmissionListenerConfiguration listenerConfiguration;
	listenerConfiguration.campaignBootstrap = Bootstrap(authority);
	CHECK(StartListener(listener, listenerConfiguration), "private drain coordinator listener starts");
	Client client;
	AdmissionResponse admitted;
	CHECK(StartClient(client, listenerConfiguration.endpoint.port) && Admit(listener, client, authority, admitted),
		"private drain coordinator owner authenticates");
	FullEngineCoopTacticalServerConfiguration configuration;
	configuration.replication.maximumMessagesPerFlush = 1;
	FullEngineCoopTacticalServer server(ingress, listener, configuration);
	execution.server = &server;
	std::array<CoopTacticalActorAssignment, 4> assignments{};
	for (std::size_t index = 0; index < assignments.size(); ++index)
		assignments[index] = {{static_cast<std::uint16_t>(index + 1), 1}, admitted.peerIdentity};
	CHECK(server.beginEpoch(SessionEpoch) == FullEngineCoopTacticalServerResult::Success &&
		server.beginWorld(WorldGeneration, InitialRevision, TurnSerial) == FullEngineCoopTacticalServerResult::Success &&
		server.setCampaignReadyPeers(&admitted.peerIdentity, 1) == FullEngineCoopTacticalServerResult::Success &&
		server.replaceAssignments(assignments.data(), assignments.size()) == FullEngineCoopTacticalServerResult::Success &&
		server.stageBaseline(admitted.peerIdentity, Snapshot(WorldGeneration, TurnSerial, 4)) == FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result == FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&client}, [&] { return client.baseline.messages.size() == 1; }),
		"private drain coordinator sends one exact four-actor baseline");
	CHECK(SendBaselineAck(client, DecodeLastBaseline(client), admitted.peerIdentity) && QueueArrived(listener, client) &&
		server.pumpInbound(600).acknowledgementsAccepted == 1, "private drain coordinator baseline acknowledges");
	const std::vector<CoopInventorySlotSummary> slots{
		{0, 991, 1, 85, CoopInventorySlotSupport::OrdinarySwappable}};
	for (const auto& assignment : assignments)
		CHECK(server.stageInventory(admitted.peerIdentity, assignment.actor, 1, true, slots) == FullEngineCoopTacticalServerResult::Success,
			"private drain coordinator stages all four owner summaries");
	CHECK(server.endWorld() == FullEngineCoopTacticalServerResult::PendingReceipts && server.replication().worldActive(),
		"one-message cap cannot let world teardown discard unsent private state without a retained command");
	CHECK(SendIntent(client, admitted.peerIdentity, 2, InitialRevision) && QueueArrived(listener, client),
		"out-of-sequence input queues one non-consuming transient rejection");
	const auto pumped = server.pumpInbound(601);
	FullEngineCoopTacticalPeerCommandState commandState;
	CHECK(pumped.inboundConsumed == 1 && pumped.intentsConsumed == 0 && pumped.inventoryPending &&
		!pumped.backpressured && execution.calls == 0 && server.drainState().transientReceipts == 1 &&
		server.peerCommandState(admitted.peerIdentity, commandState) && commandState.nextExpectedCommandId == 1 &&
		WaitUntil(listener, {&client}, [&] { return client.inventory.messages.size() == 3; }) && client.receipt.messages.empty(),
		"two bounded flushes allow input progress but cannot emit a transient receipt ahead of remaining private state");
	CHECK(server.endWorld() == FullEngineCoopTacticalServerResult::Success && !server.replication().worldActive() &&
		WaitUntil(listener, {&client}, [&] { return client.inventory.messages.size() == 4 && client.receipt.messages.size() == 1; }),
		"last private frame and held transient outcome enter reliable transport before world teardown succeeds");
	CHECK(client.order.size() >= 2 && client.order[client.order.size() - 2] == "inventory" && client.order.back() == "receipt" &&
		DecodeLastReceipt(client).commandId == 2 &&
		DecodeLastReceipt(client).reason == CoopTacticalIntentReceiptReason::InvalidCommandSequence && execution.calls == 0,
		"world drain preserves owner-frame-before-transient ordering without executing rejected gameplay");
	listener.stop(20);
	DestroyClient(client);
}

void TestDeltaLagConsumesCommandBeforeFreshRevisionRecovery()
{
	SequentialTokenSource tokens;
	PublishingExecutionSink execution;
	FullEngineCoopIngress ingress(tokens, execution);
	const AuthorityConfiguration authority = Authority();
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"delta-lag admission epoch begins");
	FullEngineCoopAdmissionListener listener(ingress);
	FullEngineCoopAdmissionListenerConfiguration listenerConfiguration;
	listenerConfiguration.campaignBootstrap = Bootstrap(authority);
	listenerConfiguration.maximumQueuedTacticalMessages = 4;
	CHECK(StartListener(listener, listenerConfiguration),
		"delta-lag listener starts");

	Client client;
	AdmissionResponse admitted;
	CHECK(StartClient(client, listenerConfiguration.endpoint.port) &&
		Admit(listener, client, authority, admitted),
		"delta-lag client authenticates");

	FullEngineCoopTacticalServerConfiguration configuration;
	configuration.replication.maximumDeltaHistory = 4;
	configuration.replication.maximumInFlightDeltasPerPeer = 1;
	configuration.replication.maximumMessagesPerFlush = 8;
	configuration.replication.maximumReceiptHistoryPerPeer = 4;
	FullEngineCoopTacticalServer server(ingress, listener, configuration);
	execution.server = &server;
	execution.mode = PublishingExecutionSink::Mode::AppliedTerminal;
	const CoopTacticalActorAssignment assignment{
		ActorId, admitted.peerIdentity};
	const TacticalWorldSnapshot snapshot = Snapshot();
	CHECK(server.beginEpoch(SessionEpoch) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.beginWorld(WorldGeneration, InitialRevision, TurnSerial) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.setCampaignReadyPeers(&admitted.peerIdentity, 1) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.replaceAssignments(&assignment, 1) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.stageBaseline(admitted.peerIdentity, snapshot) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result ==
			FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&client}, [&] {
			return client.baseline.messages.size() == 1;
		}), "delta-lag client receives its initial baseline");
	const CoopTacticalBaseline baseline = DecodeLastBaseline(client);
	CHECK(SendBaselineAck(client, baseline, admitted.peerIdentity) &&
		QueueArrived(listener, client) &&
		server.pumpInbound(500).acknowledgementsAccepted == 1 &&
		ingress.actorBindingCount() == 1,
		"exact baseline ACK initially enables command authority");

	constexpr std::uint64_t LatestRevision = InitialRevision + 1;
	CHECK(server.publishDelta(InterruptDelta(), LatestRevision, TurnSerial) ==
			FullEngineCoopTacticalServerResult::Success &&
		ingress.actorBindingCount() == 0 &&
		server.flushOutbound().result ==
			FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&client}, [&] {
			return client.delta.messages.size() == 1;
		}), "unacknowledged interrupt closes the actor authority gate");
	CoopTacticalDelta delta;
	CHECK(DecodeCoopTacticalDelta(client.delta.messages.back(), delta) ==
			CoopTacticalCodecResult::Success &&
		delta.state.revision == LatestRevision,
		"delta-lag client receives the latest authoritative revision");
	CoopTacticalPeerReplicationState replicationState;
	CHECK(server.replication().peerState(
			admitted.peerIdentity, replicationState) &&
		replicationState.phase == CoopTacticalPeerPhase::Active &&
		replicationState.lastAcknowledgedRevision == InitialRevision &&
		replicationState.lastSentRevision == LatestRevision &&
		replicationState.inFlightDeltas == 1,
		"active peer remains replication-lagged until its delta ACK arrives");

	CHECK(SendIntent(client, admitted.peerIdentity, 1, InitialRevision) &&
		QueueArrived(listener, client),
		"exact command cursor arrives from the stale client revision");
	const FullEngineCoopTacticalServerPumpResult lagRejected =
		server.pumpInbound(501);
	FullEngineCoopTacticalPeerCommandState commandState;
	CHECK(lagRejected.result ==
			FullEngineCoopTacticalServerResult::Success &&
		lagRejected.intentsConsumed == 1 &&
		lagRejected.inputsRejected == 1 &&
		lagRejected.authorizationReason ==
			TacticalIntentAuthorizationReason::StaleRevision &&
		execution.calls == 0 &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.nextExpectedCommandId == 2 &&
		commandState.pendingCommands == 0 &&
		WaitUntil(listener, {&client}, [&] {
			return client.receipt.messages.size() == 1;
		}), "replication lag consumes the command without gameplay execution");
	const CoopTacticalIntentReceipt rejected = DecodeLastReceipt(client);
	CHECK(rejected.commandId == 1 &&
		rejected.nextExpectedCommandId == 2 &&
		rejected.state.revision == LatestRevision &&
		rejected.authoritativeSequence == 0 &&
		rejected.status == CoopTacticalIntentReceiptStatus::Rejected &&
		rejected.reason ==
			CoopTacticalIntentReceiptReason::NotBaselineReady,
		"lag rejection reports a terminal consuming not-baseline-ready receipt");

	CHECK(SendDeltaAck(client, delta, admitted.peerIdentity) &&
		QueueArrived(listener, client) &&
		server.pumpInbound(502).acknowledgementsAccepted == 1 &&
		server.replication().peerState(
			admitted.peerIdentity, replicationState) &&
		replicationState.lastAcknowledgedRevision == LatestRevision &&
		replicationState.inFlightDeltas == 0 &&
		ingress.actorBindingCount() == 1,
		"latest delta ACK restores exact command authority");
	CHECK(SendIntent(client, admitted.peerIdentity, 2, LatestRevision) &&
		QueueArrived(listener, client),
		"fresh command uses the advanced cursor and acknowledged revision");
	const FullEngineCoopTacticalServerPumpResult recovered =
		server.pumpInbound(503);
	CHECK(recovered.result == FullEngineCoopTacticalServerResult::Success &&
		recovered.intentsConsumed == 1 && recovered.inputsRejected == 0 &&
		execution.calls == 1 && execution.lastIntent.commandId == 2 &&
		execution.lastIntent.context.revision == LatestRevision &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.nextExpectedCommandId == 3 &&
		commandState.pendingCommands == 0 &&
		WaitUntil(listener, {&client}, [&] {
			return client.receipt.messages.size() == 2;
		}), "fresh acknowledged command executes exactly once");
	const CoopTacticalIntentReceipt applied = DecodeLastReceipt(client);
	CHECK(applied.commandId == 2 && applied.nextExpectedCommandId == 3 &&
		applied.state.revision == LatestRevision &&
		applied.authoritativeSequence == 1 &&
		applied.status == CoopTacticalIntentReceiptStatus::Applied &&
		applied.reason == CoopTacticalIntentReceiptReason::None,
		"fresh command publishes the first authoritative applied sequence");

	client.peer->Shutdown(20);
	CHECK(WaitUntil(listener, {&client}, [&] {
		return listener.authenticatedPeerCount() == 0;
	}) && server.reconcilePeers() ==
		FullEngineCoopTacticalServerResult::Success,
		"delta-lag peer disconnects cleanly");
	DestroyClient(client);
	CHECK(server.endWorld() == FullEngineCoopTacticalServerResult::Success,
		"delta-lag fixture ends its world");
	listener.stop(20);
}

void TestFrameOnlyTurnEndRevisionWindow()
{
	// The same authenticated socket fixture exercises acceptance and the
	// adversarial boundaries, without relaxing the ordinary ingress authority.
	// End Turn is the order whose native checks miss a merc still walking.
	for (unsigned scenario = 0; scenario < 8; ++scenario)
	{
		SequentialTokenSource tokens;
		PublishingExecutionSink execution;
		FullEngineCoopIngress ingress(tokens, execution);
		const AuthorityConfiguration authority = Authority();
		CHECK(ingress.beginAdmissionSession(authority) == FullEngineCoopStartResult::Success,
			"frame-window admission starts");
		FullEngineCoopAdmissionListener listener(ingress);
		FullEngineCoopAdmissionListenerConfiguration listenerConfiguration;
		listenerConfiguration.campaignBootstrap = Bootstrap(authority);
		CHECK(StartListener(listener, listenerConfiguration), "frame-window listener starts");
		Client client;
		AdmissionResponse admitted;
		CHECK(StartClient(client, listenerConfiguration.endpoint.port) &&
			Admit(listener, client, authority, admitted), "frame-window peer authenticates");
		FullEngineCoopTacticalServer server(ingress, listener);
		execution.server = &server;
		execution.mode = PublishingExecutionSink::Mode::AppliedTerminal;
		TacticalWorldSnapshot snapshot = RenderedSnapshot(0);
		const CoopTacticalActorAssignment assignment{ActorId, admitted.peerIdentity};
		CHECK(server.beginEpoch(SessionEpoch) == FullEngineCoopTacticalServerResult::Success &&
			server.beginWorld(WorldGeneration, InitialRevision, TurnSerial) ==
				FullEngineCoopTacticalServerResult::Success &&
			server.setCampaignReadyPeers(&admitted.peerIdentity, 1) ==
				FullEngineCoopTacticalServerResult::Success &&
			server.replaceAssignments(&assignment, 1) == FullEngineCoopTacticalServerResult::Success &&
			server.stageBaseline(admitted.peerIdentity, snapshot) == FullEngineCoopTacticalServerResult::Success &&
			server.flushOutbound().result == FullEngineCoopTacticalServerResult::Success &&
			WaitUntil(listener, {&client}, [&] { return client.baseline.messages.size() == 1; }),
			"frame-window baseline is published");
		CHECK(SendBaselineAck(client, DecodeLastBaseline(client), admitted.peerIdentity) &&
			QueueArrived(listener, client) && server.pumpInbound().acknowledgementsAccepted == 1,
			"frame-window baseline is exactly acknowledged");
		std::uint64_t revision = InitialRevision;
		for (unsigned step = 1; step <= 2; ++step)
		{
			const TacticalWorldSnapshot next = RenderedSnapshot(
				static_cast<std::uint16_t>(step),
				scenario == 1 && step == 1 ? 19 : 20);
			TacticalWorldDelta delta;
			CHECK(DiffTacticalWorldSnapshots(snapshot, next, 4, delta) == TacticalWorldDiffResult::Success,
				"frame-window predecessor delta is exact");
			revision += scenario == 6 && step == 1 ? 2 : 1;
			CHECK(server.publishDeltaWithBaselineFallback(delta, next, revision, TurnSerial) ==
				FullEngineCoopTacticalServerResult::Success, "frame-window delta publishes");
			snapshot = next;
		}
		if (scenario == 5)
			CHECK(server.publishDelta(EmptyDelta(), ++revision, TurnSerial) ==
				FullEngineCoopTacticalServerResult::Success, "unclassified publication closes window");
		CHECK(ingress.actorBindingCount() == (scenario == 6 ? 0U : 1U),
			"only a revision gap takes the command bindings away");
		CHECK(server.flushOutbound().result == FullEngineCoopTacticalServerResult::Success &&
			WaitUntil(listener, {&client}, [&] { return client.delta.messages.size() == (scenario == 5 ? 3U : 2U); }),
			"frame-window deltas remain independently unacknowledged");
		CHECK(server.drainState().peersAwaitingReplication == 1 && server.drainState().inFlightDeltas != 0,
			"cosmetic command readiness does not weaken exact drain readiness");
		std::size_t firstUnacknowledgedDelta = 0;
		if (scenario == 7)
		{
			CoopTacticalDelta intermediate;
			CoopTacticalPeerReplicationState replicationState;
			CHECK(DecodeCoopTacticalDelta(
					client.delta.messages.front(), intermediate) ==
						CoopTacticalCodecResult::Success &&
				intermediate.state.revision == InitialRevision + 1 &&
				SendDeltaAck(client, intermediate, admitted.peerIdentity) &&
				QueueArrived(listener, client) &&
				server.pumpInbound(600).acknowledgementsAccepted == 1 &&
				server.replication().peerState(
					admitted.peerIdentity, replicationState) &&
				replicationState.lastAcknowledgedRevision == InitialRevision + 1 &&
				replicationState.inFlightDeltas != 0,
				"intermediate frame ACK commits while the later frame remains in flight");
			firstUnacknowledgedDelta = 1;
		}
		const std::uint64_t originalRevision = scenario == 2 ? revision :
			scenario == 3 ? revision + 1 :
			scenario == 7 ? InitialRevision + 1 : InitialRevision;
		CHECK(SendIntent(client, admitted.peerIdentity, 1, originalRevision,
			scenario == 4 ? TacticalEntityId{2, 1} : ActorId, EndTurnTacticalIntent{}) && QueueArrived(listener, client),
			"frame-window command reaches ordinary server ingress");
		CHECK(server.pumpInbound(601).intentsConsumed == 1 &&
			WaitUntil(listener, {&client}, [&] { return client.receipt.messages.size() == 1; }),
			"frame-window command receives one consuming result");
		const CoopTacticalIntentReceipt receipt = DecodeLastReceipt(client);
		const bool commandApplied = scenario == 0 || scenario == 7;
		if (commandApplied)
		{
			CHECK(execution.calls == 1 && execution.lastIntent.context.revision == revision &&
				execution.lastIntent.commandId == 1 && receipt.status == CoopTacticalIntentReceiptStatus::Applied &&
				receipt.state.revision == revision && ingress.actorBindingCount() == 1,
				"ACKed frame-equivalent End Turn executes once at current revision");
		}
		else
		{
			const CoopTacticalIntentReceiptReason reason = scenario == 3
				? CoopTacticalIntentReceiptReason::RevisionMismatch : scenario == 4
				? CoopTacticalIntentReceiptReason::ActorNotOwned : CoopTacticalIntentReceiptReason::NotBaselineReady;
			CHECK(execution.calls == 0 && receipt.status == CoopTacticalIntentReceiptStatus::Rejected &&
				receipt.reason == reason && receipt.nextExpectedCommandId == 2,
				"gameplay-and-revert, unACKed, future, unowned, plain and gap inputs never execute");
		}
		for (std::size_t index = firstUnacknowledgedDelta;
			index < client.delta.messages.size(); ++index)
		{
			CoopTacticalDelta delta;
			CHECK(DecodeCoopTacticalDelta(client.delta.messages[index], delta) ==
					CoopTacticalCodecResult::Success &&
				SendDeltaAck(client, delta, admitted.peerIdentity) && QueueArrived(listener, client) &&
				server.pumpInbound(602).acknowledgementsAccepted == 1, "frame-window delta ACK is exact");
		}
		CHECK(SendIntent(client, admitted.peerIdentity, 2, revision) && QueueArrived(listener, client) &&
			server.pumpInbound(603).intentsConsumed == 1 &&
			WaitUntil(listener, {&client}, [&] { return client.receipt.messages.size() == 2; }) &&
			execution.calls == (commandApplied ? 2U : 1U) &&
			DecodeLastReceipt(client).status == CoopTacticalIntentReceiptStatus::Applied,
			"exact latest ACK and fresh cursor still recover normally");
		listener.stop(20);
		DestroyClient(client);
	}
}

// One player's connection takes nothing more, as when their computer has left the
// network. The other player's orders still count and are still answered.
void TestFullConnectionDoesNotStopTheOtherPlayer()
{
	for (std::size_t silent = 0; silent < 2; ++silent)
	{
		const std::size_t playing = 1 - silent;
		SequentialTokenSource tokens;
		PublishingExecutionSink execution;
		FullEngineCoopIngress ingress(tokens, execution);
		const AuthorityConfiguration authority = Authority(2);
		CHECK(ingress.beginAdmissionSession(authority) == FullEngineCoopStartResult::Success,
			"full connection admission starts");
		FullEngineCoopAdmissionListener listener(ingress);
		FullEngineCoopAdmissionListenerConfiguration listenerConfiguration;
		listenerConfiguration.campaignBootstrap = Bootstrap(authority);
		CHECK(StartListener(listener, listenerConfiguration), "full connection listener starts");
		Client clients[2];
		AdmissionResponse admitted[2];
		CHECK(StartClient(clients[0], listenerConfiguration.endpoint.port) &&
			Admit(listener, clients[0], authority, admitted[0]) &&
			StartClient(clients[1], listenerConfiguration.endpoint.port) &&
			Admit(listener, clients[1], authority, admitted[1]), "both players connect");
		const auto server = std::make_unique<FullEngineCoopTacticalServer>(ingress, listener);
		execution.server = server.get();
		execution.mode = PublishingExecutionSink::Mode::AppliedTerminal;
		std::array<PeerIdentity, 2> ready{admitted[0].peerIdentity, admitted[1].peerIdentity};
		std::sort(ready.begin(), ready.end());
		const CoopTacticalActorAssignment assignments[2]{
			{TacticalEntityId{1, 1}, admitted[0].peerIdentity}, {TacticalEntityId{2, 1}, admitted[1].peerIdentity}};
		const TacticalWorldSnapshot snapshot = RenderedSnapshot(0, 20, 2);
		CHECK(server->beginEpoch(SessionEpoch) == FullEngineCoopTacticalServerResult::Success &&
			server->beginWorld(WorldGeneration, InitialRevision, TurnSerial) ==
				FullEngineCoopTacticalServerResult::Success &&
			server->setCampaignReadyPeers(ready.data(), ready.size()) ==
				FullEngineCoopTacticalServerResult::Success &&
			server->reconcilePeers() == FullEngineCoopTacticalServerResult::Success &&
			server->replaceAssignments(assignments, 2) == FullEngineCoopTacticalServerResult::Success &&
			server->stageBaselines(snapshot) == FullEngineCoopTacticalServerResult::Success &&
			server->flushOutbound().result == FullEngineCoopTacticalServerResult::Success &&
			WaitUntil(listener, {&clients[0], &clients[1]}, [&] {
				return clients[0].baseline.messages.size() == 1 && clients[1].baseline.messages.size() == 1;
			}), "both players see the battle");
		for (std::size_t index = 0; index < 2; ++index)
			CHECK(SendBaselineAck(clients[index], DecodeLastBaseline(clients[index]), admitted[index].peerIdentity) &&
				QueueArrived(listener, clients[index]) && server->pumpInbound(620).acknowledgementsAccepted == 1,
				"the player is in the battle");

		// Nobody reads the silent player's connection from here on; fill it to the brim,
		// at the end with messages smaller than a change in the battle. The system may
		// take a little more after a while, so it has to stay full for a moment.
		const std::vector<std::uint8_t> filler(MaximumCoopCampaignSyncWireSize, 1);
		const auto refused = [&](const char* name, std::size_t size) {
			bool first = true;
			while (listener.sendToPeer(admitted[silent].peerIdentity, name, filler.data(), size)) first = false;
			return first;
		};
		unsigned fullRounds = 0;
		for (unsigned round = 0; round < 2000 && fullRounds < 25; ++round)
		{
			const bool large = refused(CoopCampaignSyncChunkMessageName, filler.size());
			const bool medium = refused(CoopCampaignSyncChunkMessageName, CoopCampaignSyncChunkHeaderWireSize);
			const bool little = refused(CoopRevealedRoomsMessageName, CoopRevealedRoomsHeaderWireSize);
			fullRounds = large && medium && little ? fullRounds + 1 : 0;
			listener.poll();
			std::this_thread::sleep_for(std::chrono::milliseconds(2));
		}
		CHECK(fullRounds == 25 && listener.authenticatedPeerCount() == 2,
			"the silent player's connection is full and still counts as a connection");

		CHECK(server->publishDelta(EmptyDelta(), InitialRevision + 1, TurnSerial) ==
			FullEngineCoopTacticalServerResult::Success, "the battle moves on");
		CHECK(server->flushOutbound().backpressured && WaitUntil(listener, {&clients[playing]}, [&] {
				return clients[playing].delta.messages.size() == 1;
			}), "the other player sees it");
		CoopTacticalDelta delta;
		CHECK(!clients[playing].delta.messages.empty() &&
			DecodeCoopTacticalDelta(clients[playing].delta.messages.front(), delta) ==
				CoopTacticalCodecResult::Success &&
			SendDeltaAck(clients[playing], delta, admitted[playing].peerIdentity) &&
			QueueArrived(listener, clients[playing]) && server->pumpInbound(621).acknowledgementsAccepted == 1,
			"the other player's confirmation is read");
		CHECK(SendIntent(clients[playing], admitted[playing].peerIdentity, 1, InitialRevision + 1,
				assignments[playing].actor) && QueueArrived(listener, clients[playing]) &&
			server->pumpInbound(622).intentsConsumed == 1 && execution.calls == 1 &&
			WaitUntil(listener, {&clients[playing]}, [&] {
				return clients[playing].receipt.messages.size() == 1;
			}) && DecodeLastReceipt(clients[playing]).status == CoopTacticalIntentReceiptStatus::Applied,
			"the other player's order counts and is answered");
		CHECK(clients[silent].delta.messages.empty() && listener.authenticatedPeerCount() == 2,
			"all that time the silent player's connection was full");
		// Nor does what the silent player has not received hold up what the server does
		// next, such as leaving the sector.
		const FullEngineCoopTacticalServerDrainState state = server->drainState();
		CHECK(state.peersAwaitingReplication == 1 && state.ordersSettled(),
			"every order is carried out, whatever is still on its way");
		listener.stop(20);
		DestroyClient(clients[0]);
		DestroyClient(clients[1]);
	}
}

void TestPendingCommandClosesTurnEndWindowForOtherPeer()
{
	SequentialTokenSource tokens;
	PublishingExecutionSink execution;
	FullEngineCoopIngress ingress(tokens, execution);
	const AuthorityConfiguration authority = Authority(2);
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"pending-frame-window admission starts");
	FullEngineCoopAdmissionListener listener(ingress);
	FullEngineCoopAdmissionListenerConfiguration listenerConfiguration;
	listenerConfiguration.campaignBootstrap = Bootstrap(authority);
	CHECK(StartListener(listener, listenerConfiguration),
		"pending-frame-window listener starts");
	Client clients[2];
	AdmissionResponse admitted[2];
	CHECK(StartClient(clients[0], listenerConfiguration.endpoint.port) &&
		Admit(listener, clients[0], authority, admitted[0]) &&
		StartClient(clients[1], listenerConfiguration.endpoint.port) &&
		Admit(listener, clients[1], authority, admitted[1]),
		"pending-frame-window peers authenticate");

	FullEngineCoopTacticalServer server(ingress, listener);
	execution.server = &server;
	execution.mode = PublishingExecutionSink::Mode::RetainedQueued;
	std::array<PeerIdentity, 2> ready{
		admitted[0].peerIdentity, admitted[1].peerIdentity};
	std::sort(ready.begin(), ready.end());
	const CoopTacticalActorAssignment assignments[2]{
		{TacticalEntityId{1, 1}, admitted[0].peerIdentity},
		{TacticalEntityId{2, 1}, admitted[1].peerIdentity}};
	TacticalWorldSnapshot snapshot = RenderedSnapshot(0, 20, 2);
	CHECK(server.beginEpoch(SessionEpoch) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.beginWorld(WorldGeneration, InitialRevision, TurnSerial) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.setCampaignReadyPeers(ready.data(), ready.size()) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.reconcilePeers() == FullEngineCoopTacticalServerResult::Success &&
		server.replaceAssignments(assignments, 2) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.stageBaselines(snapshot) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result ==
			FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&clients[0], &clients[1]}, [&] {
			return clients[0].baseline.messages.size() == 1 &&
				clients[1].baseline.messages.size() == 1;
		}), "pending-frame-window baselines publish");
	const CoopTacticalBaseline baselines[2]{
		DecodeLastBaseline(clients[0]), DecodeLastBaseline(clients[1])};
	CHECK(SendBaselineAck(clients[0], baselines[0], admitted[0].peerIdentity) &&
		SendBaselineAck(clients[1], baselines[1], admitted[1].peerIdentity) &&
		WaitUntil(listener, {&clients[0], &clients[1]}, [&] {
			return listener.pendingInboundCount() == 2;
		}) && server.pumpInbound(610).acknowledgementsAccepted == 2 &&
		ingress.actorBindingCount() == 2,
		"both pending-frame-window peers become command ready");

	CHECK(SendIntent(clients[0], admitted[0].peerIdentity, 1,
			InitialRevision, TacticalEntityId{1, 1}) &&
		QueueArrived(listener, clients[0]) &&
		server.pumpInbound(611).intentsConsumed == 1 &&
		WaitUntil(listener, {&clients[0]}, [&] {
			return clients[0].receipt.messages.size() == 1;
		}), "peer A retains one authoritative command");
	FullEngineCoopTacticalPeerCommandState peerAState;
	CHECK(server.peerCommandState(admitted[0].peerIdentity, peerAState) &&
		peerAState.pendingCommands == 1 && execution.calls == 1,
		"peer A retained command remains pending");

	std::uint64_t revision = InitialRevision;
	for (unsigned step = 1; step <= 2; ++step)
	{
		const TacticalWorldSnapshot next = RenderedSnapshot(
			static_cast<std::uint16_t>(step), 20, 2);
		TacticalWorldDelta delta;
		CHECK(DiffTacticalWorldSnapshots(snapshot, next, 4, delta) ==
				TacticalWorldDiffResult::Success &&
			server.publishDeltaWithBaselineFallback(
				delta, next, ++revision, TurnSerial) ==
					FullEngineCoopTacticalServerResult::Success,
			"pending-frame-window cosmetic delta publishes");
		snapshot = next;
	}
	CHECK(ingress.actorBindingCount() == 2 &&
		server.flushOutbound().result ==
			FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&clients[0], &clients[1]}, [&] {
			return clients[0].delta.messages.size() == 2 &&
				clients[1].delta.messages.size() == 2;
		}), "frames published during a retained command arrive unacknowledged");

	CHECK(SendIntent(clients[1], admitted[1].peerIdentity, 1,
			InitialRevision, TacticalEntityId{2, 1}, EndTurnTacticalIntent{}) &&
		QueueArrived(listener, clients[1]) &&
		server.pumpInbound(612).intentsConsumed == 1 &&
		WaitUntil(listener, {&clients[1]}, [&] {
			return clients[1].receipt.messages.size() == 1;
		}), "peer B receives a consuming result while peer A remains pending");
	const CoopTacticalIntentReceipt peerBReceipt =
		DecodeLastReceipt(clients[1]);
	CHECK(execution.calls == 1 &&
		peerBReceipt.status == CoopTacticalIntentReceiptStatus::Rejected &&
		peerBReceipt.reason ==
			CoopTacticalIntentReceiptReason::NotBaselineReady &&
		peerBReceipt.nextExpectedCommandId == 2 &&
		server.peerCommandState(admitted[0].peerIdentity, peerAState) &&
		peerAState.pendingCommands == 1,
		"peer B cannot end the turn across frames published during peer A's command");

	listener.stop(20);
	DestroyClient(clients[0]);
	DestroyClient(clients[1]);
}

void TestExecutionBackpressureClosesTurnEndWindowImmediately()
{
	SequentialTokenSource tokens;
	PublishingExecutionSink execution;
	FullEngineCoopIngress ingress(tokens, execution);
	const AuthorityConfiguration authority = Authority(2);
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"execution-barrier admission starts");
	FullEngineCoopAdmissionListener listener(ingress);
	FullEngineCoopAdmissionListenerConfiguration listenerConfiguration;
	listenerConfiguration.campaignBootstrap = Bootstrap(authority);
	CHECK(StartListener(listener, listenerConfiguration),
		"execution-barrier listener starts");
	Client clients[2];
	AdmissionResponse admitted[2];
	CHECK(StartClient(clients[0], listenerConfiguration.endpoint.port) &&
		Admit(listener, clients[0], authority, admitted[0]) &&
		StartClient(clients[1], listenerConfiguration.endpoint.port) &&
		Admit(listener, clients[1], authority, admitted[1]),
		"execution-barrier peers authenticate");

	FullEngineCoopTacticalServer server(ingress, listener);
	execution.server = &server;
	execution.mode = PublishingExecutionSink::Mode::NoReceipt;
	std::array<PeerIdentity, 2> ready{
		admitted[0].peerIdentity, admitted[1].peerIdentity};
	std::sort(ready.begin(), ready.end());
	const CoopTacticalActorAssignment assignments[2]{
		{TacticalEntityId{1, 1}, admitted[0].peerIdentity},
		{TacticalEntityId{2, 1}, admitted[1].peerIdentity}};
	TacticalWorldSnapshot snapshot = RenderedSnapshot(0, 20, 2);
	CHECK(server.beginEpoch(SessionEpoch) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.beginWorld(WorldGeneration, InitialRevision, TurnSerial) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.setCampaignReadyPeers(ready.data(), ready.size()) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.reconcilePeers() == FullEngineCoopTacticalServerResult::Success &&
		server.replaceAssignments(assignments, 2) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.stageBaselines(snapshot) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result ==
			FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&clients[0], &clients[1]}, [&] {
			return clients[0].baseline.messages.size() == 1 &&
				clients[1].baseline.messages.size() == 1;
		}), "execution-barrier baselines publish");
	const CoopTacticalBaseline baselines[2]{
		DecodeLastBaseline(clients[0]), DecodeLastBaseline(clients[1])};
	CHECK(SendBaselineAck(clients[0], baselines[0], admitted[0].peerIdentity) &&
		SendBaselineAck(clients[1], baselines[1], admitted[1].peerIdentity) &&
		WaitUntil(listener, {&clients[0], &clients[1]}, [&] {
			return listener.pendingInboundCount() == 2;
		}) && server.pumpInbound(620).acknowledgementsAccepted == 2,
		"execution-barrier peers acknowledge the same base revision");

	std::uint64_t revision = InitialRevision;
	for (unsigned step = 1; step <= 2; ++step)
	{
		const TacticalWorldSnapshot next = RenderedSnapshot(
			static_cast<std::uint16_t>(step), 20, 2);
		TacticalWorldDelta delta;
		CHECK(DiffTacticalWorldSnapshots(snapshot, next, 4, delta) ==
				TacticalWorldDiffResult::Success &&
			server.publishDeltaWithBaselineFallback(
				delta, next, ++revision, TurnSerial) ==
					FullEngineCoopTacticalServerResult::Success,
			"execution-barrier cosmetic delta publishes");
		snapshot = next;
	}
	CHECK(ingress.actorBindingCount() == 2 &&
		server.flushOutbound().result ==
			FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&clients[0], &clients[1]}, [&] {
			return clients[0].delta.messages.size() == 2 &&
				clients[1].delta.messages.size() == 2;
		}), "execution-barrier cosmetic command window opens for both peers");

	CHECK(SendIntent(clients[0], admitted[0].peerIdentity, 1,
			InitialRevision, TacticalEntityId{1, 1}) &&
		QueueArrived(listener, clients[0]),
		"peer A submits through the open cosmetic window");
	const FullEngineCoopTacticalServerPumpResult first =
		server.pumpInbound(621);
	FullEngineCoopTacticalPeerCommandState peerAState;
	CHECK(first.result ==
			FullEngineCoopTacticalServerResult::ExecutionBackpressured &&
		first.backpressured && first.intentsConsumed == 1 &&
		execution.calls == 1 && clients[0].receipt.messages.empty() &&
		ingress.actorBindingCount() == 2 &&
		server.peerCommandState(admitted[0].peerIdentity, peerAState) &&
		peerAState.nextExpectedCommandId == 2 &&
		peerAState.pendingCommands == 1,
		"peer A's order runs but its receipt is missing");

	CHECK(SendIntent(clients[1], admitted[1].peerIdentity, 1,
			InitialRevision, TacticalEntityId{2, 1}, EndTurnTacticalIntent{}) &&
		QueueArrived(listener, clients[1]) &&
		server.pumpInbound(622).intentsConsumed == 1 &&
		WaitUntil(listener, {&clients[1]}, [&] {
			return clients[1].receipt.messages.size() == 1;
		}), "peer B receives a consuming result before another observer publication");
	const CoopTacticalIntentReceipt peerBReceipt =
		DecodeLastReceipt(clients[1]);
	CHECK(execution.calls == 1 &&
		peerBReceipt.status == CoopTacticalIntentReceiptStatus::Rejected &&
		peerBReceipt.reason ==
			CoopTacticalIntentReceiptReason::NotBaselineReady &&
		peerBReceipt.nextExpectedCommandId == 2 &&
		server.peerCommandState(admitted[0].peerIdentity, peerAState) &&
		peerAState.pendingCommands == 1,
		"peer B cannot end the turn across peer A's unobserved native mutation");

	listener.stop(20);
	DestroyClient(clients[0]);
	DestroyClient(clients[1]);
}

void TestOrderStandsWhileTheOtherPlayersMercWalks()
{
	SequentialTokenSource tokens;
	PublishingExecutionSink execution;
	FullEngineCoopIngress ingress(tokens, execution);
	const AuthorityConfiguration authority = Authority(2);
	CHECK(ingress.beginAdmissionSession(authority) == FullEngineCoopStartResult::Success,
		"walking admission starts");
	FullEngineCoopAdmissionListener listener(ingress);
	FullEngineCoopAdmissionListenerConfiguration listenerConfiguration;
	listenerConfiguration.campaignBootstrap = Bootstrap(authority);
	CHECK(StartListener(listener, listenerConfiguration), "walking listener starts");
	Client clients[2];
	AdmissionResponse admitted[2];
	for (unsigned index = 0; index < 2; ++index)
		CHECK(StartClient(clients[index], listenerConfiguration.endpoint.port) &&
			Admit(listener, clients[index], authority, admitted[index]), "walking peer authenticates");
	FullEngineCoopTacticalServer server(ingress, listener);
	execution.server = &server;
	execution.mode = PublishingExecutionSink::Mode::AppliedTerminal;
	std::array<PeerIdentity, 2> ready{admitted[0].peerIdentity, admitted[1].peerIdentity};
	std::sort(ready.begin(), ready.end());
	const CoopTacticalActorAssignment assignments[2]{
		{TacticalEntityId{1, 1}, admitted[0].peerIdentity},
		{TacticalEntityId{2, 1}, admitted[1].peerIdentity}};
	TacticalWorldSnapshot snapshot = WalkingSnapshot(0);
	CHECK(server.beginEpoch(SessionEpoch) == FullEngineCoopTacticalServerResult::Success &&
		server.beginWorld(WorldGeneration, InitialRevision, TurnSerial) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.setCampaignReadyPeers(ready.data(), ready.size()) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.reconcilePeers() == FullEngineCoopTacticalServerResult::Success &&
		server.replaceAssignments(assignments, 2) == FullEngineCoopTacticalServerResult::Success &&
		server.stageBaselines(snapshot) == FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result == FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&clients[0], &clients[1]}, [&] {
			return clients[0].baseline.messages.size() == 1 && clients[1].baseline.messages.size() == 1;
		}), "walking baselines publish");
	CHECK(SendBaselineAck(clients[0], DecodeLastBaseline(clients[0]), admitted[0].peerIdentity) &&
		SendBaselineAck(clients[1], DecodeLastBaseline(clients[1]), admitted[1].peerIdentity) &&
		WaitUntil(listener, {&clients[0], &clients[1]}, [&] {
			return listener.pendingInboundCount() == 2;
		}) && server.pumpInbound(630).acknowledgementsAccepted == 2,
		"both players see the world the walk starts in");

	std::uint64_t revision = InitialRevision;
	const auto publish = [&](const TacticalWorldSnapshot& next, std::uint64_t turnSerial) {
		TacticalWorldDelta delta;
		const bool published =
			DiffTacticalWorldSnapshots(snapshot, next, 8, delta) == TacticalWorldDiffResult::Success &&
			server.publishDeltaWithBaselineFallback(delta, next, ++revision, turnSerial) ==
				FullEngineCoopTacticalServerResult::Success &&
			server.flushOutbound().result == FullEngineCoopTacticalServerResult::Success;
		snapshot = next;
		return published;
	};
	const auto order = [&](unsigned player, std::uint64_t command, std::uint64_t base,
		const TacticalIntentPayload& payload) {
		CoopTacticalIntentReceipt receipt;
		const std::size_t before = clients[player].receipt.messages.size();
		const bool answered = SendIntent(clients[player], admitted[player].peerIdentity, command, base,
				assignments[player].actor, payload) &&
			QueueArrived(listener, clients[player]) && server.pumpInbound(631).intentsConsumed == 1 &&
			WaitUntil(listener, {&clients[player]}, [&] {
				return clients[player].receipt.messages.size() == before + 1;
			});
		CHECK(answered, "the order is answered");
		if (answered) receipt = DecodeLastReceipt(clients[player]);
		return receipt;
	};
	const auto refused = [](const CoopTacticalIntentReceipt& receipt, CoopTacticalIntentReceiptReason reason) {
		return receipt.status == CoopTacticalIntentReceiptStatus::Rejected && receipt.reason == reason;
	};
	for (std::uint16_t step = 1; step <= 3; ++step)
		CHECK(publish(WalkingSnapshot(step), TurnSerial), "a step of the walk publishes");
	CHECK(ingress.actorBindingCount() == 2 &&
		order(0, 1, InitialRevision, StopTacticalIntent{}).status == CoopTacticalIntentReceiptStatus::Applied &&
		execution.calls == 1 && execution.lastIntent.context.revision == revision &&
		execution.lastIntent.commandId == 1,
		"an order given while the other player's merc walks runs, at today's revision");
	CHECK(refused(order(0, 2, InitialRevision, EndTurnTacticalIntent{}),
			CoopTacticalIntentReceiptReason::NotBaselineReady) &&
		refused(order(0, 3, InitialRevision, PassInterruptTacticalIntent{1}),
			CoopTacticalIntentReceiptReason::NotBaselineReady) && execution.calls == 1,
		"nobody ends the turn or passes under a walk they have not seen");
	CHECK(refused(order(0, 4, revision, StopTacticalIntent{}),
			CoopTacticalIntentReceiptReason::NotBaselineReady) && execution.calls == 1,
		"an order from a view that was never acknowledged stays refused");
	CHECK(order(1, 1, InitialRevision, StopTacticalIntent{}).status == CoopTacticalIntentReceiptStatus::Applied &&
		order(0, 5, InitialRevision, StopTacticalIntent{}).status == CoopTacticalIntentReceiptStatus::Applied &&
		execution.calls == 3,
		"the other player's own order does not cost this one's");

	CHECK(publish(WalkingSnapshot(3, TacticalInterruptPhase::Resolving), TurnSerial) &&
		ingress.actorBindingCount() == 0 &&
		refused(order(0, 6, InitialRevision, StopTacticalIntent{}),
			CoopTacticalIntentReceiptReason::NotBaselineReady) && execution.calls == 3,
		"an order from before an interrupt does not reach into it");
	CHECK(publish(WalkingSnapshot(3, TacticalInterruptPhase::None, TurnSerial + 1), TurnSerial + 1) &&
		refused(order(0, 7, InitialRevision, StopTacticalIntent{}),
			CoopTacticalIntentReceiptReason::TurnMismatch) && execution.calls == 3,
		"an order from another turn is told apart, so the client does not send it again");

	listener.stop(20);
	DestroyClient(clients[0]);
	DestroyClient(clients[1]);
}

void TestAuthoritySequenceExhaustionFlushesTerminalReceipt()
{
	SequentialTokenSource tokens;
	PublishingExecutionSink execution;
	FullEngineCoopIngress ingress(tokens, execution);
	const AuthorityConfiguration authority = Authority();
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"authority-exhaustion admission epoch begins");
	FullEngineCoopAdmissionListener listener(ingress);
	FullEngineCoopAdmissionListenerConfiguration listenerConfiguration;
	listenerConfiguration.campaignBootstrap = Bootstrap(authority);
	CHECK(StartListener(listener, listenerConfiguration),
		"authority-exhaustion listener starts");

	Client client;
	CHECK(StartClient(client, listenerConfiguration.endpoint.port),
		"authority-exhaustion client connects");
	AdmissionResponse admitted;
	CHECK(Admit(listener, client, authority, admitted),
		"authority-exhaustion client authenticates");

	FullEngineCoopTacticalServerConfiguration configuration;
	configuration.maximumAuthoritativeSequence = 1;
	FullEngineCoopTacticalServer server(ingress, listener, configuration);
	execution.server = &server;
	execution.mode = PublishingExecutionSink::Mode::AppliedTerminal;
	const CoopTacticalActorAssignment assignment{
		ActorId, admitted.peerIdentity};
	CHECK(server.beginEpoch(SessionEpoch) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.beginWorld(WorldGeneration, InitialRevision, TurnSerial) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.setCampaignReadyPeers(&admitted.peerIdentity, 1) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.reconcilePeers() ==
			FullEngineCoopTacticalServerResult::Success &&
		server.replaceAssignments(&assignment, 1) ==
			FullEngineCoopTacticalServerResult::Success,
		"authority-exhaustion world publishes its peer and assignment");
	const TacticalWorldSnapshot snapshot = Snapshot();
	CHECK(server.stageBaseline(admitted.peerIdentity, snapshot) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result ==
			FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&client}, [&] {
			return client.baseline.messages.size() == 1;
		}), "authority-exhaustion baseline reaches the client");
	const CoopTacticalBaseline baseline = DecodeLastBaseline(client);
	CHECK(SendBaselineAck(client, baseline, admitted.peerIdentity) &&
		QueueArrived(listener, client) &&
		server.pumpInbound().acknowledgementsAccepted == 1,
		"authority-exhaustion baseline ACK activates gameplay");

	CHECK(SendIntent(client, admitted.peerIdentity, 1, InitialRevision) &&
		QueueArrived(listener, client),
		"last available authoritative sequence receives one exact command");
	const FullEngineCoopTacticalServerPumpResult accepted =
		server.pumpInbound(200);
	CHECK(accepted.result == FullEngineCoopTacticalServerResult::Success &&
		accepted.intentsConsumed == 1 && execution.calls == 1 &&
		WaitUntil(listener, {&client}, [&] {
			return client.receipt.messages.size() == 1;
		}), "last authoritative command and terminal receipt complete normally");
	CoopTacticalIntentReceipt receipt = DecodeLastReceipt(client);
	CHECK(receipt.commandId == 1 && receipt.authoritativeSequence == 1 &&
		receipt.status == CoopTacticalIntentReceiptStatus::Applied,
		"configured ceiling is consumed by the accepted command");

	CHECK(SendIntent(client, admitted.peerIdentity, 2, InitialRevision) &&
		QueueArrived(listener, client),
		"post-exhaustion exact command reaches the authority boundary");
	const FullEngineCoopTacticalServerPumpResult exhausted =
		server.pumpInbound(201);
	FullEngineCoopTacticalPeerCommandState commandState;
	CHECK(exhausted.result == FullEngineCoopTacticalServerResult::Success &&
		exhausted.intentsConsumed == 1 && exhausted.inputsRejected == 1 &&
		execution.calls == 1 && server.active() &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.nextExpectedCommandId == 3 &&
		commandState.pendingCommands == 0 &&
		WaitUntil(listener, {&client}, [&] {
			return client.receipt.messages.size() == 2;
		}),
		"authority exhaustion consumes the peer cursor and flushes before any "
		"server failure latch");
	receipt = DecodeLastReceipt(client);
	CHECK(receipt.commandId == 2 && receipt.nextExpectedCommandId == 3 &&
		receipt.authoritativeSequence == 0 &&
		receipt.status == CoopTacticalIntentReceiptStatus::Rejected &&
		receipt.reason ==
			CoopTacticalIntentReceiptReason::AuthoritySequenceExhausted,
		"terminal authority exhaustion is distinct from inbox exhaustion");

	client.peer->Shutdown(20);
	CHECK(WaitUntil(listener, {&client}, [&] {
		return listener.authenticatedPeerCount() == 0;
	}) && server.reconcilePeers() ==
		FullEngineCoopTacticalServerResult::Success,
		"authority-exhaustion fixture disconnects cleanly");
	DestroyClient(client);
	CHECK(server.endWorld() == FullEngineCoopTacticalServerResult::Success,
		"authority-exhaustion fixture ends its world");
	listener.stop(20);
}

void TestMissingTerminalReceiptFailsWithinMainThreadFrameBound()
{
	SequentialTokenSource tokens;
	PublishingExecutionSink execution;
	FullEngineCoopIngress ingress(tokens, execution);
	const AuthorityConfiguration authority = Authority();
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"command-deadline admission epoch begins");
	FullEngineCoopAdmissionListener listener(ingress);
	FullEngineCoopAdmissionListenerConfiguration listenerConfiguration;
	listenerConfiguration.campaignBootstrap = Bootstrap(authority);
	CHECK(StartListener(listener, listenerConfiguration),
		"command-deadline listener starts");

	Client client;
	AdmissionResponse admitted;
	CHECK(StartClient(client, listenerConfiguration.endpoint.port) &&
		Admit(listener, client, authority, admitted),
		"command-deadline client authenticates");

	FullEngineCoopTacticalServerConfiguration configuration;
	configuration.maximumPendingCommandFrames = 2;
	FullEngineCoopTacticalServer server(ingress, listener, configuration);
	execution.server = &server;
	execution.mode = PublishingExecutionSink::Mode::RetainedQueued;
	const CoopTacticalActorAssignment assignment{
		ActorId, admitted.peerIdentity};
	const TacticalWorldSnapshot snapshot = Snapshot();
	CHECK(server.beginEpoch(SessionEpoch) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.beginWorld(WorldGeneration, InitialRevision, TurnSerial) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.setCampaignReadyPeers(&admitted.peerIdentity, 1) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.reconcilePeers() ==
			FullEngineCoopTacticalServerResult::Success &&
		server.replaceAssignments(&assignment, 1) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.stageBaseline(admitted.peerIdentity, snapshot) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result ==
			FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&client}, [&] {
			return client.baseline.messages.size() == 1;
		}), "command-deadline world publishes its baseline");
	const CoopTacticalBaseline baseline = DecodeLastBaseline(client);
	CHECK(SendBaselineAck(client, baseline, admitted.peerIdentity) &&
		QueueArrived(listener, client) &&
		server.pumpInbound().acknowledgementsAccepted == 1,
		"command-deadline baseline ACK activates gameplay");

	CHECK(SendIntent(client, admitted.peerIdentity, 1, InitialRevision) &&
		QueueArrived(listener, client),
		"command-deadline exact intent reaches authority");
	const FullEngineCoopTacticalServerPumpResult accepted =
		server.pumpInbound(700);
	FullEngineCoopTacticalPeerCommandState commandState;
	CHECK(accepted.result == FullEngineCoopTacticalServerResult::Success &&
		accepted.intentsConsumed == 1 && execution.calls == 1 &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.nextExpectedCommandId == 2 &&
		commandState.pendingCommands == 1 &&
		WaitUntil(listener, {&client}, [&] {
			return client.receipt.messages.size() == 1;
		}), "accepted retained command publishes Queued and owns one obligation");
	client.peer->Shutdown(20);
	CHECK(WaitUntil(listener, {&client}, [&] {
		return listener.authenticatedPeerCount() == 0;
	}) && server.setCampaignReadyPeers(nullptr, 0) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.reconcilePeers() ==
			FullEngineCoopTacticalServerResult::Success &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		!commandState.connected && commandState.pendingCommands == 1,
		"disconnect preserves the accepted obligation for authoritative recovery");
	CHECK(server.pumpInbound(701).result ==
			FullEngineCoopTacticalServerResult::Success &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.pendingCommands == 1,
		"pending command remains valid strictly before its frame deadline");

	const FullEngineCoopTacticalServerPumpResult expired =
		server.pumpInbound(702);
	CHECK(expired.result == FullEngineCoopTacticalServerResult::
			CommandCompletionDeadlineExceeded &&
		expired.peerIdentity == admitted.peerIdentity &&
		expired.commandId == 1 && ingress.actorBindingCount() == 0 &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.nextExpectedCommandId == 2 &&
		commandState.pendingCommands == 1 &&
		client.receipt.messages.size() == 1,
		"deadline fail-stops authority without inventing terminal state or changing cursors");
	CHECK(server.pumpInbound(703).result ==
			FullEngineCoopTacticalServerResult::NotActive &&
		server.recordReceipt(CoopTacticalIntentReceipt{}) ==
			FullEngineCoopTacticalServerResult::NotActive,
		"failed command session rejects later ingress and receipts");

	listener.stop(20);
	DestroyClient(client);
}

void TestDeadlineOnlyPumpDoesNotPublishOrConsume()
{
	for (const bool completes : {false, true})
	{
		SequentialTokenSource tokens;
		PublishingExecutionSink execution;
		FullEngineCoopIngress ingress(tokens, execution);
		const auto authority = Authority();
		CHECK(ingress.beginAdmissionSession(authority) == FullEngineCoopStartResult::Success,
			"watchdog-only admission starts");
		FullEngineCoopAdmissionListener listener(ingress);
		FullEngineCoopAdmissionListenerConfiguration listenerConfiguration;
		listenerConfiguration.campaignBootstrap = Bootstrap(authority);
		CHECK(StartListener(listener, listenerConfiguration), "watchdog-only listener starts");
		Client client;
		AdmissionResponse admitted;
		CHECK(StartClient(client, listenerConfiguration.endpoint.port) &&
			Admit(listener, client, authority, admitted), "watchdog-only peer authenticates");
		FullEngineCoopTacticalServerConfiguration configuration;
		configuration.maximumPendingCommandFrames = 2;
		FullEngineCoopTacticalServer server(ingress, listener, configuration);
		execution.server = &server;
		execution.mode = PublishingExecutionSink::Mode::RetainedQueued;
		const CoopTacticalActorAssignment assignment{ActorId, admitted.peerIdentity};
		CHECK(server.pumpPendingCommandDeadlines().result == FullEngineCoopTacticalServerResult::NotActive &&
			server.beginEpoch(SessionEpoch) == FullEngineCoopTacticalServerResult::Success &&
			server.pumpPendingCommandDeadlines().result == FullEngineCoopTacticalServerResult::NoWorld &&
			server.beginWorld(WorldGeneration, InitialRevision, TurnSerial) == FullEngineCoopTacticalServerResult::Success &&
			server.setCampaignReadyPeers(&admitted.peerIdentity, 1) == FullEngineCoopTacticalServerResult::Success &&
			server.replaceAssignments(&assignment, 1) == FullEngineCoopTacticalServerResult::Success &&
			server.stageBaseline(admitted.peerIdentity, Snapshot()) == FullEngineCoopTacticalServerResult::Success &&
			server.flushOutbound().result == FullEngineCoopTacticalServerResult::Success &&
			WaitUntil(listener, {&client}, [&] { return client.baseline.messages.size() == 1; }) &&
			SendBaselineAck(client, DecodeLastBaseline(client), admitted.peerIdentity) &&
			QueueArrived(listener, client) && server.pumpInbound().acknowledgementsAccepted == 1,
			"watchdog-only peer commits its baseline after inactive/no-world checks");
		CHECK(SendIntent(client, admitted.peerIdentity, 1, InitialRevision) && QueueArrived(listener, client) &&
			server.pumpInbound().intentsConsumed == 1 && execution.calls == 1 &&
			execution.reentrantDeadlineResult == FullEngineCoopTacticalServerResult::Busy &&
			WaitUntil(listener, {&client}, [&] { return client.receipt.messages.size() == 1; }),
			"native request remains pending; reentrant watchdog cannot advance its boundary");
		server.holdPendingCommandDeadlines(true);
		for (unsigned frame = 0; frame < 20; ++frame)
			CHECK(server.pumpPendingCommandDeadlines().result == FullEngineCoopTacticalServerResult::Success,
				"an order cannot be overdue while the game waits for a person");
		server.holdPendingCommandDeadlines(false);
		const std::vector<CoopInventorySlotSummary> slots{
			{0, 991, 1, 85, CoopInventorySlotSupport::OrdinarySwappable}};
		CHECK(server.publishDelta(EmptyDelta(), InitialRevision + 1, TurnSerial) == FullEngineCoopTacticalServerResult::Success &&
			server.stageInventory(admitted.peerIdentity, ActorId, 1, true, slots) == FullEngineCoopTacticalServerResult::Success &&
			SendIntent(client, admitted.peerIdentity, 2, InitialRevision + 1) && QueueArrived(listener, client) &&
			server.replaceAssignments(nullptr, 0) == FullEngineCoopTacticalServerResult::Busy,
			"deferred assignment has unsent world/private data and queued unconsumed input");
		const auto quietBoundary = server.pumpPendingCommandDeadlines();
		FullEngineCoopTacticalPeerCommandState commandState;
		CoopTacticalPeerReplicationState replica;
		CHECK(quietBoundary.result == FullEngineCoopTacticalServerResult::Success &&
			quietBoundary.messagesSent == 0 && quietBoundary.inboundConsumed == 0 &&
			quietBoundary.intentsConsumed == 0 && quietBoundary.acknowledgementsAccepted == 0 &&
			quietBoundary.peersConnected == 0 && quietBoundary.peersDisconnected == 0 &&
			server.drainState().inboundMessages == 1 && execution.calls == 1 &&
			server.peerCommandState(admitted.peerIdentity, commandState) && commandState.pendingCommands == 1 &&
			commandState.nextExpectedCommandId == 2 &&
			server.replication().peerState(admitted.peerIdentity, replica) && replica.lastSentRevision == InitialRevision &&
			!server.hasInventoryRevision(admitted.peerIdentity, ActorId, 1) &&
			client.delta.messages.empty() && client.inventory.messages.empty() && client.receipt.messages.size() == 1,
			"watchdog-only boundary preserves staged data, input bytes, cursors and native obligation without publication");
		if (completes)
		{
			CoopTacticalIntentReceipt terminal;
			terminal.peerIdentity = admitted.peerIdentity;
			terminal.commandId = 1;
			terminal.simulationTick = 800;
			terminal.status = CoopTacticalIntentReceiptStatus::Discarded;
			terminal.reason = CoopTacticalIntentReceiptReason::AuthoritativeDiscard;
			CHECK(server.recordReceipt(terminal) == FullEngineCoopTacticalServerResult::Success &&
				server.pumpPendingCommandDeadlines().result == FullEngineCoopTacticalServerResult::Success &&
				server.peerCommandState(admitted.peerIdentity, commandState) && commandState.pendingCommands == 0 &&
				server.replication().peerState(admitted.peerIdentity, replica) && replica.pendingReceipts == 1 &&
				replica.lastSentRevision == InitialRevision && !server.hasInventoryRevision(admitted.peerIdentity, ActorId, 1) &&
				server.drainState().inboundMessages == 1 && execution.calls == 1 &&
				client.delta.messages.empty() && client.inventory.messages.empty() && client.receipt.messages.size() == 1,
				"native terminal can settle on deadline boundary while receipt and all dependent state remain unsent");
			CHECK(server.replaceAssignments(nullptr, 0) == FullEngineCoopTacticalServerResult::Success &&
				server.replication().assignmentCount() == 0 && ingress.actorBindingCount() == 0,
				"settled native obligation permits deferred ownership removal before a fresh capture publishes");
		}
		else
		{
			const auto expired = server.pumpPendingCommandDeadlines();
			CHECK(expired.result == FullEngineCoopTacticalServerResult::CommandCompletionDeadlineExceeded &&
				expired.peerIdentity == admitted.peerIdentity && expired.commandId == 1 &&
				expired.messagesSent == 0 && expired.inboundConsumed == 0 && ingress.actorBindingCount() == 0 &&
				server.drainState().inboundMessages == 1 && execution.calls == 1 &&
				server.peerCommandState(admitted.peerIdentity, commandState) && commandState.pendingCommands == 1 &&
				commandState.nextExpectedCommandId == 2 && client.delta.messages.empty() &&
				client.inventory.messages.empty() && client.receipt.messages.size() == 1 &&
				server.pumpPendingCommandDeadlines().result == FullEngineCoopTacticalServerResult::NotActive &&
				server.pumpInbound().result == FullEngineCoopTacticalServerResult::NotActive,
				"watchdog-only deferral expires on the normal bounded deadline without accepting input or inventing receipts");
		}
		listener.stop(20);
		DestroyClient(client);
	}
}

void TestTerminalReceiptAtPendingCommandDeadlineRemainsAuthoritative()
{
	SequentialTokenSource tokens;
	PublishingExecutionSink execution;
	FullEngineCoopIngress ingress(tokens, execution);
	const AuthorityConfiguration authority = Authority();
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"deadline-boundary admission epoch begins");
	FullEngineCoopAdmissionListener listener(ingress);
	FullEngineCoopAdmissionListenerConfiguration listenerConfiguration;
	listenerConfiguration.campaignBootstrap = Bootstrap(authority);
	CHECK(StartListener(listener, listenerConfiguration),
		"deadline-boundary listener starts");

	Client client;
	AdmissionResponse admitted;
	CHECK(StartClient(client, listenerConfiguration.endpoint.port) &&
		Admit(listener, client, authority, admitted),
		"deadline-boundary client authenticates");

	FullEngineCoopTacticalServerConfiguration configuration;
	configuration.maximumPendingCommandFrames = 2;
	FullEngineCoopTacticalServer server(ingress, listener, configuration);
	execution.server = &server;
	execution.mode = PublishingExecutionSink::Mode::RetainedQueued;
	const CoopTacticalActorAssignment assignment{
		ActorId, admitted.peerIdentity};
	const TacticalWorldSnapshot snapshot = Snapshot();
	CHECK(server.beginEpoch(SessionEpoch) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.beginWorld(WorldGeneration, InitialRevision, TurnSerial) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.setCampaignReadyPeers(&admitted.peerIdentity, 1) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.reconcilePeers() ==
			FullEngineCoopTacticalServerResult::Success &&
		server.replaceAssignments(&assignment, 1) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.stageBaseline(admitted.peerIdentity, snapshot) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result ==
			FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&client}, [&] {
			return client.baseline.messages.size() == 1;
		}), "deadline-boundary world publishes its baseline");
	const CoopTacticalBaseline baseline = DecodeLastBaseline(client);
	CHECK(SendBaselineAck(client, baseline, admitted.peerIdentity) &&
		QueueArrived(listener, client) &&
		server.pumpInbound().acknowledgementsAccepted == 1,
		"deadline-boundary baseline ACK activates gameplay");

	CHECK(SendIntent(client, admitted.peerIdentity, 1, InitialRevision) &&
		QueueArrived(listener, client),
		"deadline-boundary exact intent reaches authority");
	const FullEngineCoopTacticalServerPumpResult accepted =
		server.pumpInbound(700);
	FullEngineCoopTacticalPeerCommandState commandState;
	CHECK(accepted.result == FullEngineCoopTacticalServerResult::Success &&
		accepted.intentsConsumed == 1 && execution.calls == 1 &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.nextExpectedCommandId == 2 &&
		commandState.pendingCommands == 1 &&
		WaitUntil(listener, {&client}, [&] {
			return client.receipt.messages.size() == 1;
		}), "deadline-boundary retained command publishes Queued");
	CHECK(server.pumpInbound(701).result ==
			FullEngineCoopTacticalServerResult::Success &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.nextExpectedCommandId == 2 &&
		commandState.pendingCommands == 1,
		"deadline-boundary obligation remains pending one frame before expiry");

	CoopTacticalIntentReceipt terminal;
	terminal.peerIdentity = admitted.peerIdentity;
	terminal.commandId = 1;
	terminal.status = CoopTacticalIntentReceiptStatus::Applied;
	terminal.reason = CoopTacticalIntentReceiptReason::None;
	terminal.simulationTick = 702;
	CHECK(server.recordReceipt(terminal) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.nextExpectedCommandId == 2 &&
		commandState.pendingCommands == 0,
		"authoritative terminal receipt retires the obligation immediately before its exact deadline");
	const FullEngineCoopTacticalServerPumpResult boundary =
		server.pumpInbound(702);
	CHECK(boundary.result == FullEngineCoopTacticalServerResult::Success &&
		boundary.peerIdentity == PeerIdentity{} && boundary.commandId == 0 &&
		server.active() && ingress.actorBindingCount() == 1 &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.nextExpectedCommandId == 2 &&
		commandState.pendingCommands == 0 &&
		WaitUntil(listener, {&client}, [&] {
			return client.receipt.messages.size() == 2;
		}), "exact deadline pump flushes the real terminal result without a false timeout");
	const CoopTacticalIntentReceipt delivered = DecodeLastReceipt(client);
	CHECK(delivered.commandId == 1 &&
		delivered.nextExpectedCommandId == 2 &&
		delivered.authoritativeSequence == 1 &&
		delivered.simulationTick == 702 &&
		delivered.status == CoopTacticalIntentReceiptStatus::Applied &&
		delivered.reason == CoopTacticalIntentReceiptReason::None,
		"deadline-boundary delivery preserves exact authority cursor and receipt fields");

	client.peer->Shutdown(20);
	CHECK(WaitUntil(listener, {&client}, [&] {
		return listener.authenticatedPeerCount() == 0;
	}) && server.setCampaignReadyPeers(nullptr, 0) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.reconcilePeers() ==
			FullEngineCoopTacticalServerResult::Success,
		"deadline-boundary peer disconnects cleanly");
	DestroyClient(client);
	CHECK(server.endWorld() == FullEngineCoopTacticalServerResult::Success,
		"deadline-boundary fixture ends its world");
	listener.stop(20);
}

void TestPeerLocalReceiptCapacityDoesNotStrandBaselineAck()
{
	SequentialTokenSource tokens;
	PublishingExecutionSink execution;
	FullEngineCoopIngress ingress(tokens, execution);
	const AuthorityConfiguration authority = Authority(2);
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success, "two-peer FIFO epoch begins");
	FullEngineCoopAdmissionListener listener(ingress);
	FullEngineCoopAdmissionListenerConfiguration listenerConfiguration;
	listenerConfiguration.campaignBootstrap = Bootstrap(authority);
	CHECK(StartListener(listener, listenerConfiguration),
		"two-peer FIFO listener starts");
	Client clients[2];
	AdmissionResponse admitted[2];
	CHECK(StartClient(clients[0], listenerConfiguration.endpoint.port) &&
		Admit(listener, clients[0], authority, admitted[0]) &&
		StartClient(clients[1], listenerConfiguration.endpoint.port) &&
		Admit(listener, clients[1], authority, admitted[1]),
		"two peers authenticate");
	FullEngineCoopTacticalServerConfiguration configuration;
	configuration.replication.maximumReceiptHistoryPerPeer = 1;
	FullEngineCoopTacticalServer server(ingress, listener, configuration);
	execution.server = &server;
	execution.mode = PublishingExecutionSink::Mode::AppliedTerminal;
	std::array<PeerIdentity, 2> ready{
		admitted[0].peerIdentity, admitted[1].peerIdentity};
	std::sort(ready.begin(), ready.end());
	const CoopTacticalActorAssignment assignments[2]{
		{TacticalEntityId{1, 1}, admitted[0].peerIdentity},
		{TacticalEntityId{2, 1}, admitted[1].peerIdentity}};
	const TacticalWorldSnapshot snapshot = Snapshot(WorldGeneration, TurnSerial, 2);
	CHECK(server.beginEpoch(SessionEpoch) == FullEngineCoopTacticalServerResult::Success &&
		server.beginWorld(WorldGeneration, InitialRevision, TurnSerial) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.setCampaignReadyPeers(ready.data(), ready.size()) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.reconcilePeers() == FullEngineCoopTacticalServerResult::Success &&
		server.replaceAssignments(assignments, 2) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.stageBaselines(snapshot) == FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result == FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&clients[0], &clients[1]}, [&] {
			return clients[0].baseline.messages.size() == 1 &&
				clients[1].baseline.messages.size() == 1;
		}), "both peers receive initial baselines");
	CoopTacticalBaseline baselines[2]{
		DecodeLastBaseline(clients[0]), DecodeLastBaseline(clients[1])};
	CHECK(SendBaselineAck(clients[0], baselines[0], admitted[0].peerIdentity) &&
		SendBaselineAck(clients[1], baselines[1], admitted[1].peerIdentity) &&
		WaitUntil(listener, {&clients[0], &clients[1]}, [&] {
			return listener.pendingInboundCount() == 2;
		}) && server.pumpInbound().acknowledgementsAccepted == 2,
		"both peers activate");
	CoopTacticalResyncRequest request;
	request.acceptedState = baselines[0].state;
	request.requestId = 1;
	request.acceptedBaselineId = baselines[0].baselineId;
	request.lastPayloadChecksum = baselines[0].payloadChecksum;
	request.nextExpectedCommandId = 1;
	request.reason = CoopTacticalResyncReason::ReplicaRejected;
	CoopTacticalResyncRequestBytes requestBytes{};
	CHECK(SendIntent(clients[0], admitted[0].peerIdentity, 1, InitialRevision,
			TacticalEntityId{1, 1}) &&
		EncodeCoopTacticalResyncRequest(request, requestBytes) ==
			CoopTacticalCodecResult::Success &&
		clients[0].peer->SendMessage(CoopTacticalResyncRequestMessageName,
			requestBytes.data(), requestBytes.size(), clients[0].server, false) &&
		WaitUntil(listener, {&clients[0]}, [&] {
			return listener.pendingInboundCount() == 2;
		}) &&
		server.pumpInbound(499).intentsConsumed == 1 &&
		server.replication().peerPhase(admitted[0].peerIdentity) ==
			CoopTacticalPeerPhase::ResyncRequired,
		"peer A fills its one-entry history and requests same-connection resync");
	CHECK(
		server.stageBaseline(admitted[0].peerIdentity, snapshot) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result == FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&clients[0]}, [&] {
			return clients[0].baseline.messages.size() == 2;
		}), "peer A awaits a replacement ACK with full receipt history");
	const CoopTacticalBaseline replacement = DecodeLastBaseline(clients[0]);
	CHECK(SendIntent(clients[1], admitted[1].peerIdentity, 1, InitialRevision,
			TacticalEntityId{2, 1}) &&
		WaitUntil(listener, {&clients[1]}, [&] {
			return listener.pendingInboundCount() == 1;
		}) &&
		SendBaselineAck(clients[0], replacement, admitted[0].peerIdentity) &&
		WaitUntil(listener, {&clients[0], &clients[1]}, [&] {
			return listener.pendingInboundCount() == 2;
		}), "peer B intent is queued ahead of peer A baseline ACK");
	const FullEngineCoopTacticalServerPumpResult pumped = server.pumpInbound(500);
	FullEngineCoopTacticalPeerCommandState stateB;
	CHECK(pumped.intentsConsumed == 1 && pumped.acknowledgementsAccepted == 1 &&
		server.peerCommandState(admitted[1].peerIdentity, stateB) &&
		stateB.nextExpectedCommandId == 2 &&
		server.replication().peerPhase(admitted[0].peerIdentity) ==
			CoopTacticalPeerPhase::Active,
		"peer-local capacity lets B consume and then releases A's queued ACK");
	listener.stop(20);
	DestroyClient(clients[0]);
	DestroyClient(clients[1]);
}

void TestOversizedDeltaUsesBaselineWithoutLosingCommandState()
{
	SequentialTokenSource tokens;
	PublishingExecutionSink execution;
	FullEngineCoopIngress ingress(tokens, execution);
	const AuthorityConfiguration authority = Authority();
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"oversized-delta coordinator admission epoch begins");
	FullEngineCoopAdmissionListener listener(ingress);
	FullEngineCoopAdmissionListenerConfiguration listenerConfiguration;
	listenerConfiguration.campaignBootstrap = Bootstrap(authority);
	CHECK(StartListener(listener, listenerConfiguration),
		"oversized-delta coordinator listener starts");
	Client client;
	AdmissionResponse admitted;
	CHECK(StartClient(client, listenerConfiguration.endpoint.port) &&
		Admit(listener, client, authority, admitted),
		"oversized-delta client authenticates");

	FullEngineCoopTacticalServer server(ingress, listener);
	execution.server = &server;
	execution.mode = PublishingExecutionSink::Mode::RetainedQueued;
	const CoopTacticalActorAssignment assignment{
		ActorId, admitted.peerIdentity};
	const TacticalWorldSnapshot snapshot = Snapshot();
	CHECK(server.beginEpoch(SessionEpoch) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.beginWorld(WorldGeneration, InitialRevision, TurnSerial) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.setCampaignReadyPeers(&admitted.peerIdentity, 1) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.reconcilePeers() ==
			FullEngineCoopTacticalServerResult::Success &&
		server.replaceAssignments(&assignment, 1) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.stageBaseline(admitted.peerIdentity, snapshot) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result ==
			FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&client}, [&] {
			return client.baseline.messages.size() == 1;
		}), "oversized-delta fixture publishes its initial baseline");
	const CoopTacticalBaseline initial = DecodeLastBaseline(client);
	CHECK(SendBaselineAck(client, initial, admitted.peerIdentity) &&
		QueueArrived(listener, client) &&
		server.pumpInbound().acknowledgementsAccepted == 1 &&
		ingress.actorBindingCount() == 1,
		"initial ACK enables the assigned actor");

	constexpr std::uint64_t DeltaRevision = InitialRevision + 1;
	constexpr std::uint64_t BaselineRevision = InitialRevision + 2;
	bool ordinaryUsedFallback = true;
	CHECK(server.publishDeltaWithBaselineFallback(
			EmptyDelta(), snapshot, DeltaRevision, TurnSerial,
			&ordinaryUsedFallback) ==
			FullEngineCoopTacticalServerResult::Success &&
		!ordinaryUsedFallback &&
		server.flushOutbound().result ==
			FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&client}, [&] {
			return client.delta.messages.size() == 1;
		}), "ordinary runtime update remains on the delta path");
	CoopTacticalDelta ordinaryDelta;
	CHECK(DecodeCoopTacticalDelta(client.delta.messages.back(), ordinaryDelta) ==
			CoopTacticalCodecResult::Success &&
		ordinaryDelta.state.revision == DeltaRevision &&
		SendDeltaAck(client, ordinaryDelta, admitted.peerIdentity) &&
		QueueArrived(listener, client) &&
		server.pumpInbound().acknowledgementsAccepted == 1,
		"ordinary delta ACK restores exact input readiness");

	CHECK(SendIntent(client, admitted.peerIdentity, 1, DeltaRevision) &&
		QueueArrived(listener, client) &&
		server.pumpInbound(700).intentsConsumed == 1 &&
		WaitUntil(listener, {&client}, [&] {
			return client.receipt.messages.size() == 1;
		}), "one retained command advances and publishes its queued receipt");
	FullEngineCoopTacticalPeerCommandState commandState;
	CHECK(server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.nextExpectedCommandId == 2 &&
		commandState.pendingCommands == 1,
		"command cursor and pending execution are authoritative before fallback");

	bool usedBaselineFallback = false;
	CHECK(server.publishDeltaWithBaselineFallback(
			OversizedDelta(), snapshot, BaselineRevision, TurnSerial,
			&usedBaselineFallback) ==
			FullEngineCoopTacticalServerResult::Success &&
		usedBaselineFallback &&
		server.replication().revision() == BaselineRevision &&
		server.replication().deltaHistorySize() == 0 &&
		server.replication().peerPhase(admitted.peerIdentity) ==
			CoopTacticalPeerPhase::AwaitingBaselineAck &&
		ingress.actorBindingCount() == 0 &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.nextExpectedCommandId == 2 &&
		commandState.pendingCommands == 1,
		"coordinator advances authority and gates input behind the replacement baseline");
	CoopTacticalIntentReceipt terminal;
	terminal.peerIdentity = admitted.peerIdentity;
	terminal.commandId = 1;
	terminal.status = CoopTacticalIntentReceiptStatus::Applied;
	terminal.reason = CoopTacticalIntentReceiptReason::None;
	terminal.simulationTick = 701;
	CHECK(server.recordReceipt(terminal) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.peerCommandState(admitted.peerIdentity, commandState) &&
		commandState.pendingCommands == 0,
		"post-snapshot terminal result replaces the queued receipt without losing its cursor");
	const std::size_t receiptCountBeforeReplacement =
		client.receipt.messages.size();
	const std::size_t orderBeforeReplacement = client.order.size();
	CHECK(server.flushOutbound().result ==
			FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&client}, [&] {
			return client.baseline.messages.size() == 2;
		}) && client.delta.messages.size() == 1 &&
		client.receipt.messages.size() == receiptCountBeforeReplacement,
		"wire sends a fresh baseline, not the oversized delta or terminal receipt");
	const CoopTacticalBaseline replacement = DecodeLastBaseline(client);
	CHECK(replacement.state.revision == BaselineRevision &&
		replacement.state.turnSerial == TurnSerial &&
		replacement.nextExpectedCommandId == 2 &&
		replacement.assignedActors ==
			std::vector<TacticalEntityId>({ActorId}) &&
		replacement.snapshot.find(ActorId) != nullptr &&
		client.order.size() == orderBeforeReplacement + 1 &&
		client.order.back() == "baseline",
		"replacement baseline carries the same committed state, assignment, and command cursor");
	CHECK(SendBaselineAck(client, replacement, admitted.peerIdentity) &&
		QueueArrived(listener, client) &&
		server.pumpInbound(702).acknowledgementsAccepted == 1 &&
		WaitUntil(listener, {&client}, [&] {
			return client.receipt.messages.size() ==
				receiptCountBeforeReplacement + 1;
		}) && ingress.actorBindingCount() == 1,
		"replacement ACK restores actor authority and releases the terminal receipt");
	const CoopTacticalIntentReceipt applied = DecodeLastReceipt(client);
	CHECK(applied.commandId == 1 &&
		applied.state.revision == BaselineRevision &&
		applied.nextExpectedCommandId == 2 &&
		applied.status == CoopTacticalIntentReceiptStatus::Applied &&
		client.order.size() >= orderBeforeReplacement + 2 &&
		client.order[orderBeforeReplacement] == "baseline" &&
		client.order[orderBeforeReplacement + 1] == "receipt",
		"terminal outcome follows the replacement state with its frozen cursor");

	CoopTacticalResyncRequest request;
	request.acceptedState = replacement.state;
	request.requestId = 1;
	request.acceptedBaselineId = replacement.baselineId;
	request.lastAppliedDeltaId = 0;
	request.lastPayloadChecksum = replacement.payloadChecksum;
	request.reason = CoopTacticalResyncReason::ReplicaRejected;
	request.nextExpectedCommandId = 2;
	CoopTacticalResyncRequestBytes requestBytes{};
	CHECK(EncodeCoopTacticalResyncRequest(request, requestBytes) ==
			CoopTacticalCodecResult::Success &&
		client.peer->SendMessage(CoopTacticalResyncRequestMessageName,
			requestBytes.data(), requestBytes.size(), client.server, false) &&
		QueueArrived(listener, client) &&
		server.pumpInbound(703).resyncRequired &&
		server.replication().peerPhase(admitted.peerIdentity) ==
			CoopTacticalPeerPhase::ResyncRequired &&
		server.stageBaselines(snapshot) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result ==
			FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&client}, [&] {
			return client.baseline.messages.size() == 3;
		}), "same-connection resync can restage the cached replacement revision");
	const CoopTacticalBaseline resynced = DecodeLastBaseline(client);
	CHECK(resynced.state.revision == BaselineRevision &&
		resynced.nextExpectedCommandId == 2 &&
		SendBaselineAck(client, resynced, admitted.peerIdentity) &&
		QueueArrived(listener, client) &&
		server.pumpInbound(704).acknowledgementsAccepted == 1,
		"resync baseline preserves the replacement lineage and cursor");

	client.peer->Shutdown(20);
	CHECK(WaitUntil(listener, {&client}, [&] {
		return listener.authenticatedPeerCount() == 0;
	}) && server.reconcilePeers() ==
		FullEngineCoopTacticalServerResult::Success,
		"fallback peer disconnects cleanly after resync");
	DestroyClient(client);
	Client reconnect;
	AdmissionResponse reconnected;
	CHECK(StartClient(reconnect, listenerConfiguration.endpoint.port) &&
		Admit(listener, reconnect, authority, reconnected, &admitted) &&
		reconnected.peerIdentity == admitted.peerIdentity &&
		server.reconcilePeers() ==
			FullEngineCoopTacticalServerResult::Success &&
		server.stageBaseline(admitted.peerIdentity, snapshot) ==
			FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result ==
			FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&reconnect}, [&] {
			return reconnect.baseline.messages.size() == 1;
		}) && DecodeLastBaseline(reconnect).state.revision ==
			BaselineRevision &&
		DecodeLastBaseline(reconnect).nextExpectedCommandId == 2,
		"reconnect enters through a fresh baseline at the replacement revision and cursor");
	listener.stop(20);
	DestroyClient(reconnect);
}
}

void TestOwnerInventoryAckDependencyAndReceiptOrder()
{
	SequentialTokenSource tokens;
	PublishingExecutionSink execution;
	FullEngineCoopIngress ingress(tokens, execution);
	const AuthorityConfiguration authority = Authority();
	CHECK(ingress.beginAdmissionSession(authority) == FullEngineCoopStartResult::Success,
		"owner ACK fixture admission starts");
	FullEngineCoopAdmissionListener listener(ingress);
	FullEngineCoopAdmissionListenerConfiguration listenerConfiguration;
	listenerConfiguration.campaignBootstrap = Bootstrap(authority);
	CHECK(StartListener(listener, listenerConfiguration), "owner ACK fixture opens real loopback listener");
	std::array<Client, 2> clients;
	std::array<AdmissionResponse, 2> admitted;
	std::array<PeerIdentity, 2> peers;
	for (std::size_t index = 0; index < clients.size(); ++index)
	{
		CHECK(StartClient(clients[index], listenerConfiguration.endpoint.port) &&
			Admit(listener, clients[index], authority, admitted[index]), "both inventory owners authenticate");
		peers[index] = admitted[index].peerIdentity;
	}
	FullEngineCoopTacticalServerConfiguration configuration;
	configuration.replication.maximumInFlightDeltasPerPeer = 1;
	FullEngineCoopTacticalServer server(ingress, listener, configuration);
	execution.server = &server;
	const std::array<CoopTacticalActorAssignment, 2> assignments{{
		{ActorId, peers[0]}, {{2, 1}, peers[1]}}};
	CHECK(server.beginEpoch(SessionEpoch) == FullEngineCoopTacticalServerResult::Success &&
		server.beginWorld(WorldGeneration, InitialRevision, TurnSerial) == FullEngineCoopTacticalServerResult::Success &&
		server.setCampaignReadyPeers(peers.data(), peers.size()) == FullEngineCoopTacticalServerResult::Success &&
		server.replaceAssignments(assignments.data(), assignments.size()) == FullEngineCoopTacticalServerResult::Success,
		"two owners enter one exact authoritative world");
	DedicatedCampaignObservationDeliveries statusObservations{}, groupsObservations{}, economyObservations{}, quoteObservations{};
	DedicatedCheckpointRuntimeEvidence::Campaign campaignObservation;
	CaptureDedicatedCampaignObservationEvidence(server, listener,
		statusObservations, 1, groupsObservations, 2, economyObservations, 3, quoteObservations, 4, campaignObservation);
	CHECK(campaignObservation.observationDeliveriesObserved && campaignObservation.readyPeers == 2 &&
		campaignObservation.readyPeersWithoutTransport == 0 && campaignObservation.pendingStatusObservations == 2 &&
		campaignObservation.pendingGroupsObservations == 2 && campaignObservation.pendingEconomyObservations == 2 &&
		campaignObservation.pendingQuotesObservations == 2,
		"active real ready peers retain separate missing observation dependencies");
	std::array<std::vector<CoopInventorySlotSummary>, 2> slots{{
		{{0, 991, 3, 70, CoopInventorySlotSupport::OrdinarySwappable, CoopInventoryStatusKind::MedicalKitPoints, 170}},
		{{0, 111, 2, 15, CoopInventorySlotSupport::OrdinarySwappable, CoopInventoryStatusKind::AmmoRounds, 21}}}};
	for (std::size_t index = 0; index < peers.size(); ++index)
		CHECK(server.stageBaseline(peers[index], Snapshot(WorldGeneration, TurnSerial, 2)) == FullEngineCoopTacticalServerResult::Success &&
			server.stageInventory(peers[index], assignments[index].actor, 1, true, slots[index]) == FullEngineCoopTacticalServerResult::Success,
			"private full replacement can stage behind an exact pending public baseline");
	for (unsigned sample = 0; sample < 2; ++sample)
	{
		const auto observed = server.observation();
		CHECK(observed.drain.worldActive && !observed.drain.drained() &&
			observed.privateReplication.pendingOwnerInventories == 2 &&
			!observed.pumpInProgress && !observed.flushInProgress && !observed.privateReplication.flushInProgress,
			"raw active-world evidence preserves pending private state without changing strategic drain policy");
	}
	const auto baselineFlush = server.flushOutbound();
	CHECK(baselineFlush.messagesSent == 2 && baselineFlush.inventoryPending && !baselineFlush.backpressured &&
		WaitUntil(listener, {&clients[0], &clients[1]}, [&] {
			return clients[0].baseline.messages.size() == 1 && clients[1].baseline.messages.size() == 1;
		}) && clients[0].inventory.messages.empty() && clients[1].inventory.messages.empty(),
		"private bytes never precede either recipient's baseline ACK over the socket");
	for (std::size_t index = 0; index < peers.size(); ++index)
		CHECK(SendBaselineAck(clients[index], DecodeLastBaseline(clients[index]), peers[index]) &&
			QueueArrived(listener, clients[index]), "exact owner baseline ACK queues inbound");
	CHECK(WaitUntil(listener, {&clients[0], &clients[1]}, [&] { return listener.pendingInboundCount() == 2; }),
		"both independently arriving baseline ACKs reach the listener before the bounded pump");
	const auto admittedFlush = server.pumpInbound(610);
	CHECK(admittedFlush.acknowledgementsAccepted == 2 && !admittedFlush.inventoryPending &&
		WaitUntil(listener, {&clients[0], &clients[1]}, [&] {
			return clients[0].inventory.messages.size() == 1 && clients[1].inventory.messages.size() == 1;
		}), "baseline ACKs progress while private publication is logically pending");
	for (std::size_t index = 0; index < peers.size(); ++index)
	{
		CoopOwnerInventorySnapshot received;
		CHECK(clients[index].inventory.messages.size() == 1 &&
			DecodeCoopOwnerInventorySnapshot(clients[index].inventory.messages[0].data(),
				clients[index].inventory.messages[0].size(), received) == CoopInventoryCodecResult::Success &&
			received.owner == peers[index] && received.actor == assignments[index].actor && received.slots == slots[index] &&
			received.sessionEpoch == SessionEpoch && received.worldGeneration == WorldGeneration &&
			received.baselineId == DecodeLastBaseline(clients[index]).baselineId,
			"independent sockets receive only their owner's exact resources under authenticated public lineage");
	}
	CHECK(SendIntent(clients[0], peers[0], 1, InitialRevision) && QueueArrived(listener, clients[0]) &&
		server.pumpInbound(611).intentsConsumed == 1 && execution.calls == 1 &&
		WaitUntil(listener, {&clients[0]}, [&] { return clients[0].receipt.messages.size() == 1; }) &&
		DecodeLastReceipt(clients[0]).status == CoopTacticalIntentReceiptStatus::Queued,
		"ordinary stop request retains an actual command obligation without new inventory intent vocabulary");
	CHECK(execution.pumpObserved && !server.observation().pumpInProgress,
		"actual execution callback observes pump activity until the normal call unwinds");
	CHECK(server.publishDelta(EmptyDelta(), InitialRevision + 1, TurnSerial) == FullEngineCoopTacticalServerResult::Success &&
		server.flushOutbound().result == FullEngineCoopTacticalServerResult::Success &&
		WaitUntil(listener, {&clients[0], &clients[1]}, [&] {
			return clients[0].delta.messages.size() == 1 && clients[1].delta.messages.size() == 1;
		}), "first public delta occupies both one-message in-flight windows");
	if (clients[0].delta.messages.empty())
	{
		listener.stop(20);
		for (auto& client : clients) DestroyClient(client);
		return;
	}
	CoopTacticalDelta firstDelta;
	CHECK(DecodeCoopTacticalDelta(clients[0].delta.messages[0], firstDelta) == CoopTacticalCodecResult::Success,
		"first exact delta decodes for delayed ACK");
	--slots[0][0].resourceTotal;
	CoopTacticalIntentReceipt terminal;
	terminal.peerIdentity = peers[0];
	terminal.commandId = 1;
	terminal.simulationTick = 912;
	terminal.status = CoopTacticalIntentReceiptStatus::Applied;
	terminal.reason = CoopTacticalIntentReceiptReason::None;
	CHECK(server.publishDelta(EmptyDelta(), InitialRevision + 2, TurnSerial) == FullEngineCoopTacticalServerResult::Success &&
		server.stageInventory(peers[0], ActorId, 2, true, slots[0]) == FullEngineCoopTacticalServerResult::Success &&
		server.recordReceipt(terminal) == FullEngineCoopTacticalServerResult::Success,
		"current private resources and terminal outcome both depend on the unsent second delta");
	const auto retainedObservation = server.observation();
	CHECK(retainedObservation.privateReplication.pendingOwnerInventories == 1 &&
		retainedObservation.drain.pendingReplicationReceipts == 1 && retainedObservation.drain.inFlightDeltas == 2,
		"raw evidence distinguishes private replacement, terminal receipt and public in-flight deltas");
	const auto held = server.flushOutbound();
	CHECK(held.inventoryPending && !held.backpressured && held.messagesSent == 0 &&
		!server.hasInventoryRevision(peers[0], ActorId, 1) && !server.hasInventoryRevision(peers[0], ActorId, 2),
		"unsent current state revokes old token and holds receipts without faking socket backpressure");
	CHECK(server.observation().privateReplication.pendingOwnerInventories == 1 &&
		server.observation().drain.pendingReplicationReceipts == 1 && execution.calls == 1,
		"repeated observation cannot release the private-before-terminal dependency or replay gameplay");
	CHECK(SendDeltaAck(clients[0], firstDelta, peers[0]) && QueueArrived(listener, clients[0]),
		"the public ACK that can release private publication is queued inbound");
	const auto recovered = server.pumpInbound(612);
	CHECK(recovered.acknowledgementsAccepted == 1 && !recovered.inventoryPending && !recovered.backpressured &&
		server.hasInventoryRevision(peers[0], ActorId, 2) && execution.calls == 1 &&
		WaitUntil(listener, {&clients[0], &clients[1]}, [&] {
			return clients[0].delta.messages.size() == 2 && clients[0].inventory.messages.size() == 2 &&
				clients[0].receipt.messages.size() == 2;
		}), "pending private state cannot strand the queued ACK or replay the retained gameplay request");
	CHECK(clients[0].order.size() >= 3 && clients[0].order[clients[0].order.size() - 3] == "delta" &&
		clients[0].order[clients[0].order.size() - 2] == "inventory" && clients[0].order.back() == "receipt" &&
		DecodeLastReceipt(clients[0]).status == CoopTacticalIntentReceiptStatus::Applied &&
		DecodeLastReceipt(clients[0]).state.revision == InitialRevision + 2 && clients[1].inventory.messages.size() == 1,
		"socket delivery is public delta, owner replacement, terminal receipt with no foreign inventory leak");
	CHECK(server.observation().privateReplication.pendingOwnerInventories == 0 &&
		server.observation().drain.pendingReplicationReceipts == 0 && !server.observation().drain.drained(),
		"ordinary sends clear pending evidence while active world remains outside strategic drained policy");
	// The records use transport identities from the real authenticated sends
	// above; their meaning is enqueue revision, never remote application ACK.
	for (std::size_t index = 0; index < peers.size(); ++index)
	{
		TransportPeer transport;
		CHECK(listener.authenticatedTransportForPeer(peers[index], transport), "exact current transport observed");
		statusObservations[index] = {peers[index], transport, 1};
		groupsObservations[index] = {peers[index], transport, 2};
		economyObservations[index] = {peers[index], transport, 3};
		quoteObservations[index] = {peers[index], transport, 4};
	}
	groupsObservations[0].revision = 1;
	quoteObservations[1].transport = TransportPeer{};
	for (unsigned sample = 0; sample < 2; ++sample)
	{
		CaptureDedicatedCampaignObservationEvidence(server, listener,
			statusObservations, 1, groupsObservations, 2, economyObservations, 3, quoteObservations, 4, campaignObservation);
		CHECK(campaignObservation.pendingStatusObservations == 0 && campaignObservation.pendingGroupsObservations == 1 &&
			campaignObservation.pendingEconomyObservations == 0 && campaignObservation.pendingQuotesObservations == 1 &&
			groupsObservations[0].revision == 1 && !quoteObservations[1].transport && execution.calls == 1,
			"production revision scan preserves stale-revision and changed-transport obligations separately");
	}
	listener.stop(0);
	CaptureDedicatedCampaignObservationEvidence(server, listener,
		statusObservations, 1, groupsObservations, 2, economyObservations, 3, quoteObservations, 4, campaignObservation);
	CHECK(campaignObservation.readyPeers == 2 && campaignObservation.readyPeersWithoutTransport == 2,
		"stored ready peers without a live transport are explicit rather than falsely delivered");
	listener.stop(20);
	for (auto& client : clients) DestroyClient(client);
}

int main()
{
	TestOwnerInventoryTransportAndCommandGate();
	TestOwnerInventoryAckDependencyAndReceiptOrder();
	TestPrivateBudgetHoldsTransientReceiptsAndWorldEnd();
	TestRetirementBeforeCampaignReadyHasNoTacticalSlot();
	TestFullRosterRetirementCompactsAllPeerState();
	TestCoordinatorEndToEnd();
	TestCoordinatorEndToEnd(true);
	TestGroundPickupPrivateRevisionGate();
	TestTransferPrivateRevisionsAndOwnershipLifetime();
	TestOwnerInventoryTransportAndCommandGate();
	TestOwnerInventoryTransportAndCommandGate(true);
	for (const unsigned itemOrder : {1u, 2u, 3u, 4u}) TestOwnerInventoryTransportAndCommandGate(false, itemOrder);
	TestPrivateBudgetHoldsTransientReceiptsAndWorldEnd();
	TestDeltaLagConsumesCommandBeforeFreshRevisionRecovery();
	TestFrameOnlyTurnEndRevisionWindow();
	TestFullConnectionDoesNotStopTheOtherPlayer();
	TestPendingCommandClosesTurnEndWindowForOtherPeer();
	TestExecutionBackpressureClosesTurnEndWindowImmediately();
	TestOrderStandsWhileTheOtherPlayersMercWalks();
	TestAuthoritySequenceExhaustionFlushesTerminalReceipt();
	TestMissingTerminalReceiptFailsWithinMainThreadFrameBound();
	TestDeadlineOnlyPumpDoesNotPublishOrConsume();
	TestTerminalReceiptAtPendingCommandDeadlineRemainsAuthoritative();
	TestPeerLocalReceiptCapacityDoesNotStrandBaselineAck();
	TestOwnerInventoryAckDependencyAndReceiptOrder();
	TestOversizedDeltaUsesBaselineWithoutLosingCommandState();
	if (failures == 0)
		std::printf("all full-engine coop tactical server tests passed\n");
	return failures == 0 ? 0 : 1;
}
