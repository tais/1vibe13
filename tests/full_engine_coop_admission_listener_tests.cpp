#include "FullEngineCoopAdmissionListener.h"
#include "CoopAdmission.h"
#include "CoopCampaignStatus.h"
#include "CoopCampaignGroups.h"
#include "CoopCampaignMap.h"
#include "CoopRevealedRooms.h"
#include "CoopLamps.h"
#include "CoopBook.h"
#include "CoopCampaignTime.h"
#include "CoopCampaignTravelPreview.h"
#include "CoopTacticalPreview.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <tuple>
#include <vector>

using namespace CoopSession;
using namespace ja2::mp;
using namespace ja2::mp::net;

namespace
{
int failures = 0;

#define CHECK(condition, message) do { \
	if (!(condition)) { \
		std::printf("FAIL: %s\n", message); \
		++failures; \
	} \
} while (false)

bool SameListenerObservation(
	const FullEngineCoopAdmissionListenerObservation& left,
	const FullEngineCoopAdmissionListenerObservation& right) noexcept
{
	return left.connections == right.connections &&
		left.authenticatedPeers == right.authenticatedPeers &&
		left.tacticalInbound == right.tacticalInbound && left.campaignInbound == right.campaignInbound &&
		left.pollDepth == right.pollDepth && left.handlerDepth == right.handlerDepth &&
		left.running == right.running && left.stopPending == right.stopPending &&
		left.campaignRequestsEnabled == right.campaignRequestsEnabled &&
		left.selfRetirementPending == right.selfRetirementPending &&
		left.selfRetirementInputFrozen == right.selfRetirementInputFrozen;
}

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

class StopDuringIssueTokenSource final : public AdmissionTokenSource
{
public:
	bool issue(PeerIdentity& identity, ReconnectToken& token) noexcept override
	{
		for (std::size_t index = 0; index < identity.size(); ++index)
			identity[index] = static_cast<std::uint8_t>(0x20 + index);
		for (std::size_t index = 0; index < token.size(); ++index)
			token[index] = static_cast<std::uint8_t>(0x60 + index);
		if (listener != nullptr)
		{
			beforeStop = listener->observation();
			listener->stop(0);
			afterStop = listener->observation();
			repeatedAfterStop = listener->observation();
			observed = true;
		}
		return true;
	}

	FullEngineCoopAdmissionListener* listener = nullptr;
	FullEngineCoopAdmissionListenerObservation beforeStop, afterStop, repeatedAfterStop;
	bool observed = false;
};

class RejectingExecutionSink final : public TacticalIntentExecutionSink
{
public:
	TacticalIntentExecutionDisposition execute(
		const AuthorizedTacticalIntent&) noexcept override
	{
		++calls;
		return TacticalIntentExecutionDisposition::Rejected;
	}

	std::size_t calls = 0;
};

AuthorityConfiguration Authority(std::uint64_t epoch)
{
	AuthorityConfiguration configuration;
	configuration.enabled = true;
	configuration.sessionEpoch = epoch;
	configuration.runtimeFingerprintSupplied = true;
	configuration.runtimeFingerprint = {
		0x0a0b0c0du, 0x1122334455667788ull, 0x99aabbccddeeff00ull};
	configuration.contentManifestSupplied = true;
	for (std::size_t index = 0;
		index < configuration.contentManifestSha256.size(); ++index)
	{
		configuration.contentManifestSha256[index] =
			static_cast<std::uint8_t>(0xa0 + index);
	}
	configuration.maximumPeers = 2;
	return configuration;
}

CoopCampaignBootstrapDescriptor Bootstrap(
	const AuthorityConfiguration& authority,
	std::uint64_t campaignSeed = UINT64_C(0x1020304050607080))
{
	CoopCampaignBootstrapDescriptor descriptor;
	descriptor.sessionEpoch = authority.sessionEpoch;
	descriptor.campaignSeed = campaignSeed;
	for (std::size_t index = 0;
		index < descriptor.campaignIdentitySha256.size(); ++index)
	{
		descriptor.campaignIdentitySha256[index] =
			static_cast<std::uint8_t>(0x40u + index +
				static_cast<std::uint8_t>(campaignSeed));
	}
	descriptor.runtimeFingerprint = authority.runtimeFingerprint;
	descriptor.contentManifestSha256 = authority.contentManifestSha256;
	return descriptor;
}

FullEngineCoopAdmissionListenerConfiguration ListenerConfiguration(
	const AuthorityConfiguration& authority,
	std::uint64_t campaignSeed = UINT64_C(0x1020304050607080))
{
	FullEngineCoopAdmissionListenerConfiguration configuration;
	configuration.campaignBootstrap = Bootstrap(authority, campaignSeed);
	return configuration;
}

AdmissionRequestBytes FirstJoinBytes(
	const AuthorityConfiguration& configuration,
	const PlayerKey& playerKey = {})
{
	AdmissionRequest request;
	request.sessionEpoch = configuration.sessionEpoch;
	request.runtimeFingerprint = configuration.runtimeFingerprint;
	request.contentManifestSha256 = configuration.contentManifestSha256;
	request.playerKey = playerKey;
	AdmissionRequestBytes bytes{};
	CHECK(EncodeAdmissionRequest(request, bytes),
		"listener test request encodes");
	return bytes;
}

AdmissionRequestBytes ReconnectBytes(
	const AuthorityConfiguration& configuration,
	const AdmissionResponse& admitted)
{
	AdmissionRequest request;
	request.sessionEpoch = configuration.sessionEpoch;
	request.runtimeFingerprint = configuration.runtimeFingerprint;
	request.contentManifestSha256 = configuration.contentManifestSha256;
	request.peerIdentity = admitted.peerIdentity;
	request.reconnectToken = admitted.reconnectToken;
	AdmissionRequestBytes bytes{};
	CHECK(EncodeAdmissionRequest(request, bytes),
		"listener test reconnect request encodes");
	return bytes;
}

AdmissionAckBytes AckBytes(const AdmissionResponse& admitted)
{
	AdmissionAck acknowledgement;
	acknowledgement.sessionEpoch = admitted.sessionEpoch;
	acknowledgement.peerIdentity = admitted.peerIdentity;
	acknowledgement.reconnectToken = admitted.reconnectToken;
	AdmissionAckBytes bytes{};
	CHECK(EncodeAdmissionAck(acknowledgement, bytes),
		"listener test admission ACK encodes");
	return bytes;
}

AdmissionCredentialAbandonBytes AbandonBytes(
	const AuthorityConfiguration& configuration,
	const AdmissionResponse& abandoned)
{
	AdmissionCredentialAbandon request;
	request.sessionEpoch = configuration.sessionEpoch;
	request.runtimeFingerprint = configuration.runtimeFingerprint;
	request.contentManifestSha256 = configuration.contentManifestSha256;
	request.peerIdentity = abandoned.peerIdentity;
	request.reconnectToken = abandoned.reconnectToken;
	AdmissionCredentialAbandonBytes bytes{};
	CHECK(EncodeAdmissionCredentialAbandon(request, bytes),
		"listener credential-abandon fixture encodes");
	return bytes;
}

struct Capture
{
	std::size_t count = 0;
	std::vector<std::uint8_t> bytes;
	ConnectionId sender;
	std::vector<int>* order = nullptr;
	int orderValue = 0;
};

void CaptureMessage(SdlNetMessage* message, void* context)
{
	if (message == nullptr || context == nullptr) return;
	Capture& capture = *static_cast<Capture*>(context);
	++capture.count;
	capture.bytes.assign(message->data, message->data + message->size);
	capture.sender = message->sender;
	if (capture.order != nullptr) capture.order->push_back(capture.orderValue);
}

struct ClientEvents
{
	bool connected = false;
	bool disconnected = false;
	ConnectionId server;
};

void PumpClient(SdlNetPeer& client, ClientEvents& events)
{
	for (SdlNetEvent* event = client.Poll(); event; event = client.Poll())
	{
		if (event->size != 0 && event->data != nullptr)
		{
			if (event->data[0] == SDLNET_CONNECTION_ACCEPTED)
			{
				events.connected = true;
				events.server = event->connection;
			}
			if (event->data[0] == SDLNET_DISCONNECTION_NOTIFICATION ||
				event->data[0] == SDLNET_CONNECTION_LOST)
				events.disconnected = true;
		}
		client.Release(event);
	}
}

template <typename Predicate>
bool PumpUntil(FullEngineCoopAdmissionListener& listener,
	SdlNetPeer& client, ClientEvents& events, Predicate predicate,
	unsigned timeoutMilliseconds = 5000)
{
	const Uint64 started = SDL_GetTicks();
	for (;;)
	{
		listener.poll();
		PumpClient(client, events);
		if (predicate()) return true;
		if (SDL_GetTicks() - started >= timeoutMilliseconds) return false;
		SDL_Delay(2);
	}
}

struct LiveClient
{
	SdlNetPeer* peer = nullptr;
	Capture hello;
	Capture campaignBootstrap;
	Capture response;
	Capture receipt;
	Capture baseline;
	Capture delta;
	Capture campaignMetadata;
	Capture campaignChunk;
	Capture campaignComplete;
	Capture campaignReject;
	Capture campaignStatus;
	Capture campaignGroups;
	Capture campaignMap;
	Capture campaignTimeResult;
	Capture campaignActionResult;
	Capture campaignEconomy;
	Capture campaignAimQuotes;
	Capture campaignHireResult;
	ClientEvents events;
};

bool StartClient(LiveClient& client, std::uint16_t port)
{
	client.peer = CreateSdlNetPeer();
	SdlNetEndpoint endpoint;
	if (!client.peer->Start(1, endpoint)) return false;
	if (!client.peer->RegisterMessage(
		CoopServerHelloMessageName, CaptureMessage, &client.hello) ||
		!client.peer->RegisterMessage(
			CoopCampaignBootstrapMessageName,
			CaptureMessage, &client.campaignBootstrap) ||
		!client.peer->RegisterMessage(
			CoopAdmissionResponseMessageName, CaptureMessage, &client.response) ||
		!client.peer->RegisterMessage(
			CoopTacticalIntentReceiptMessageName,
			CaptureMessage, &client.receipt) ||
		!client.peer->RegisterMessage(
			CoopTacticalBaselineMessageName,
			CaptureMessage, &client.baseline) ||
		!client.peer->RegisterMessage(
			CoopTacticalDeltaMessageName,
			CaptureMessage, &client.delta) ||
		!client.peer->RegisterMessage(
			CoopCampaignSyncMetadataMessageName,
			CaptureMessage, &client.campaignMetadata) ||
		!client.peer->RegisterMessage(
			CoopCampaignSyncChunkMessageName,
			CaptureMessage, &client.campaignChunk) ||
		!client.peer->RegisterMessage(
			CoopCampaignSyncCompleteMessageName,
			CaptureMessage, &client.campaignComplete) ||
		!client.peer->RegisterMessage(
			CoopCampaignStatusMessageName, CaptureMessage, &client.campaignStatus) ||
		!client.peer->RegisterMessage(CoopCampaignGroupsMessageName, CaptureMessage, &client.campaignGroups) ||
		!client.peer->RegisterMessage(CoopCampaignMapMessageName, CaptureMessage, &client.campaignMap) ||
		!client.peer->RegisterMessage(CoopCampaignTimeResultMessageName, CaptureMessage, &client.campaignTimeResult) ||
		!client.peer->RegisterMessage(CoopCampaignActionResultMessageName, CaptureMessage, &client.campaignActionResult) ||
		!client.peer->RegisterMessage(CoopCampaignEconomyMessageName, CaptureMessage, &client.campaignEconomy) ||
		!client.peer->RegisterMessage(CoopCampaignAimQuotesMessageName, CaptureMessage, &client.campaignAimQuotes) ||
		!client.peer->RegisterMessage(CoopCampaignHireResultMessageName, CaptureMessage, &client.campaignHireResult) ||
		!client.peer->RegisterMessage(
			CoopCampaignSyncRejectMessageName,
			CaptureMessage, &client.campaignReject))
		return false;
	return client.peer->Connect("127.0.0.1", port);
}

void DestroyClient(LiveClient& client)
{
	if (client.peer == nullptr) return;
	client.peer->Shutdown(20);
	DestroySdlNetPeer(client.peer);
	client.peer = nullptr;
}

template <typename Predicate>
bool PumpManyUntil(FullEngineCoopAdmissionListener& listener,
	std::vector<LiveClient*> clients, Predicate predicate,
	unsigned timeoutMilliseconds = 5000)
{
	const Uint64 started = SDL_GetTicks();
	for (;;)
	{
		listener.poll();
		for (LiveClient* client : clients)
			if (client != nullptr && client->peer != nullptr)
				PumpClient(*client->peer, client->events);
		if (predicate()) return true;
		if (SDL_GetTicks() - started >= timeoutMilliseconds) return false;
		SDL_Delay(2);
	}
}

bool StartListenerOnLoopback(FullEngineCoopAdmissionListener& listener,
	FullEngineCoopAdmissionListenerConfiguration& configuration)
{
	static Uint64 sequence = static_cast<Uint64>(
		std::chrono::steady_clock::now().time_since_epoch().count());
	for (unsigned attempt = 0; attempt < 128; ++attempt)
	{
		// Windows reserves whole blocks of neighbouring ports: spread the
		// attempts over the range (157 shares no factor with its size).
		const std::uint16_t port = static_cast<std::uint16_t>(
			40000 + ((sequence += 157) % 20000));
		configuration.endpoint = SdlNetEndpoint(port, "127.0.0.1");
		if (listener.start(configuration) ==
			FullEngineCoopAdmissionListenerStartResult::Success)
			return true;
	}
	return false;
}

bool SendAck(LiveClient& client, const AdmissionResponse& admitted)
{
	const AdmissionAckBytes acknowledgement = AckBytes(admitted);
	return client.peer != nullptr && client.peer->SendMessage(
		CoopAdmissionAckMessageName, acknowledgement.data(),
		acknowledgement.size(), client.events.server, false);
}

bool DecodeLatestResponse(
	const LiveClient& client, AdmissionResponse& response)
{
	return DecodeAdmissionResponse(client.response.bytes.data(),
		client.response.bytes.size(), response) == DecodeResult::Ok;
}

bool AdmitAndAcknowledge(FullEngineCoopAdmissionListener& listener,
	LiveClient& client, const AuthorityConfiguration& authority,
	std::vector<LiveClient*> clients, AdmissionResponse& admitted)
{
	const std::size_t responseCount = client.response.count;
	const AdmissionRequestBytes request = FirstJoinBytes(authority);
	if (client.peer == nullptr || !client.peer->SendMessage(
		CoopAdmissionRequestMessageName, request.data(), request.size(),
		client.events.server, false))
		return false;
	if (!PumpManyUntil(listener, clients, [&] {
		return client.response.count == responseCount + 1;
	}) || !DecodeLatestResponse(client, admitted) || !admitted.admitted() ||
		!SendAck(client, admitted))
		return false;
	return PumpManyUntil(listener, clients, [&] {
		TransportPeer transport;
		return listener.authenticatedTransportForPeer(
			admitted.peerIdentity, transport);
	});
}

void TestServerHelloCodec()
{
	const AuthorityConfiguration configuration = Authority(0x0102030405060708ull);
	CoopServerHello hello;
	hello.protocolVersion = CurrentProtocolVersion;
	hello.sessionEpoch = configuration.sessionEpoch;
	hello.runtimeFingerprint = configuration.runtimeFingerprint;
	hello.contentManifestSha256 = configuration.contentManifestSha256;
	CoopServerHelloBytes bytes{};
	CHECK(EncodeCoopServerHello(hello, bytes),
		"complete server hello encodes");
	const CoopServerHelloBytes expected{{
		0x4a, 0x32, 0x43, 0x48, 0x01, 0x00, 0x01, 0x00,
		0x01, 0x00, 0x00, 0x00,
		0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01,
		0x0d, 0x0c, 0x0b, 0x0a,
		0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11,
		0x00, 0xff, 0xee, 0xdd, 0xcc, 0xbb, 0xaa, 0x99,
		0xa0, 0xa1, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7,
		0xa8, 0xa9, 0xaa, 0xab, 0xac, 0xad, 0xae, 0xaf,
		0xb0, 0xb1, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6, 0xb7,
		0xb8, 0xb9, 0xba, 0xbb, 0xbc, 0xbd, 0xbe, 0xbf
	}};
	CHECK(bytes == expected,
		"server hello is the pinned 72-byte little-endian wire image");

	CoopServerHello decoded;
	CHECK(DecodeCoopServerHello(bytes.data(), bytes.size(), decoded) ==
		CoopServerHelloDecodeResult::Success &&
		decoded.protocolVersion == hello.protocolVersion &&
		decoded.sessionEpoch == hello.sessionEpoch &&
		decoded.runtimeFingerprint == hello.runtimeFingerprint &&
		decoded.contentManifestSha256 == hello.contentManifestSha256,
		"server hello round-trips every compatibility field");
	CoopServerHelloBytes malformed = bytes;
	malformed[10] = 1;
	CHECK(DecodeCoopServerHello(malformed.data(), malformed.size(), decoded) ==
		CoopServerHelloDecodeResult::NonZeroReserved,
		"server hello rejects nonzero reserved bytes");
	CHECK(DecodeCoopServerHello(bytes.data(), bytes.size() - 1, decoded) ==
		CoopServerHelloDecodeResult::WrongSize,
		"server hello rejects every non-exact width");
}

void TestAdmissionOnlyListener()
{
	SequentialTokenSource tokens;
	RejectingExecutionSink sink;
	FullEngineCoopIngress ingress(tokens, sink);
	FullEngineCoopAdmissionListener listener(ingress);
	const AuthorityConfiguration authority =
		Authority(0x5566778899aabbccull);
	CHECK(!listener.hasConnections(), "new listener has no checkpoint-blocking connections");
	FullEngineCoopAdmissionListenerConfiguration listenerConfiguration =
		ListenerConfiguration(authority);
	listenerConfiguration.endpoint = SdlNetEndpoint(1, "127.0.0.1");
	CHECK(listener.start(listenerConfiguration) ==
		FullEngineCoopAdmissionListenerStartResult::AdmissionSessionInactive,
		"listener refuses to bind before admission is configured");

	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"listener test starts admission without tactical authority");
	listenerConfiguration.maximumConnections =
		MaximumCoopAdmissionTransportConnections + 1;
	CHECK(listener.start(listenerConfiguration) ==
		FullEngineCoopAdmissionListenerStartResult::InvalidConfiguration,
		"listener enforces its transport connection bound");
	listenerConfiguration.maximumConnections = 4;
	listenerConfiguration.maximumQueuedTacticalMessages = 0;
	CHECK(listener.start(listenerConfiguration) ==
		FullEngineCoopAdmissionListenerStartResult::InvalidConfiguration,
		"listener rejects an unbounded zero-capacity tactical queue configuration");
	listenerConfiguration.maximumQueuedTacticalMessages =
		MaximumCoopTacticalInboundMessages;
	listenerConfiguration.maximumQueuedCampaignMessages = 0;
	CHECK(listener.start(listenerConfiguration) ==
		FullEngineCoopAdmissionListenerStartResult::InvalidConfiguration,
		"listener rejects an unbounded zero-capacity campaign queue configuration");
	listenerConfiguration.maximumQueuedCampaignMessages =
		MaximumCoopCampaignInboundMessages;
	FullEngineCoopAdmissionListenerConfiguration invalidBootstrap =
		listenerConfiguration;
	invalidBootstrap.campaignBootstrap = {};
	CHECK(listener.start(invalidBootstrap) ==
		FullEngineCoopAdmissionListenerStartResult::InvalidConfiguration,
		"listener rejects a semantically incomplete campaign bootstrap");
	FullEngineCoopAdmissionListenerConfiguration mismatchedBootstrap =
		listenerConfiguration;
	mismatchedBootstrap.campaignBootstrap.protocolVersion = 0;
	CHECK(listener.start(mismatchedBootstrap) ==
		FullEngineCoopAdmissionListenerStartResult::InvalidConfiguration,
		"listener rejects a bootstrap with the wrong admission protocol");
	mismatchedBootstrap = listenerConfiguration;
	++mismatchedBootstrap.campaignBootstrap.sessionEpoch;
	CHECK(listener.start(mismatchedBootstrap) ==
		FullEngineCoopAdmissionListenerStartResult::InvalidConfiguration,
		"listener rejects a valid bootstrap for another admission epoch");
	mismatchedBootstrap = listenerConfiguration;
	mismatchedBootstrap.campaignBootstrap.runtimeFingerprint.high ^= 1;
	CHECK(listener.start(mismatchedBootstrap) ==
		FullEngineCoopAdmissionListenerStartResult::InvalidConfiguration,
		"listener rejects a bootstrap for another runtime fingerprint");
	mismatchedBootstrap = listenerConfiguration;
	mismatchedBootstrap.campaignBootstrap.contentManifestSha256[0] ^= 1;
	CHECK(listener.start(mismatchedBootstrap) ==
		FullEngineCoopAdmissionListenerStartResult::InvalidConfiguration,
		"listener rejects a bootstrap for another content manifest");

	const bool started = StartListenerOnLoopback(listener, listenerConfiguration);
	CHECK(started, "isolated admission listener binds a loopback endpoint");
	if (!started) return;
	CHECK(listener.running() && ingress.admissionActive() &&
		!ingress.tacticalActive(),
		"listener stays admission-only after bind");
	CHECK(!listener.hasConnections(), "bound idle listener permits optional checkpoint consideration");

	LiveClient client;
	CHECK(StartClient(client, listenerConfiguration.endpoint.port),
		"client initiates admission listener connection");
	std::vector<int> handshakeOrder;
	client.hello.order = &handshakeOrder;
	client.hello.orderValue = 1;
	client.campaignBootstrap.order = &handshakeOrder;
	client.campaignBootstrap.orderValue = 2;
	client.response.order = &handshakeOrder;
	client.response.orderValue = 3;
	CHECK(PumpManyUntil(listener, {&client}, [&] {
		return client.events.connected && client.hello.count == 1 &&
			client.campaignBootstrap.count == 1;
	}), "accepted client receives one ordered server handshake prelude");
	CHECK(listener.hasConnections() && listener.authenticatedPeerCount() == 0,
		"pre-admission transport blocks optional checkpoint teardown before authentication");
	CHECK(client.hello.bytes.size() == CoopServerHelloWireSize,
		"live listener sends the exact fixed-width hello");
	CoopServerHello liveHello;
	CHECK(DecodeCoopServerHello(client.hello.bytes.data(),
		client.hello.bytes.size(), liveHello) ==
			CoopServerHelloDecodeResult::Success &&
		liveHello.sessionEpoch == authority.sessionEpoch &&
		liveHello.runtimeFingerprint == authority.runtimeFingerprint &&
		liveHello.contentManifestSha256 == authority.contentManifestSha256,
		"live hello advertises only the server-owned compatibility contract");
	CoopCampaignBootstrapDescriptor liveBootstrap;
	CHECK(client.campaignBootstrap.bytes.size() ==
			CoopCampaignBootstrapWireSize &&
		DecodeCoopCampaignBootstrap(client.campaignBootstrap.bytes.data(),
			client.campaignBootstrap.bytes.size(), liveBootstrap) ==
				CoopCampaignBootstrapDecodeResult::Success &&
		SameCoopCampaignBootstrapDescriptor(liveBootstrap,
			listenerConfiguration.campaignBootstrap) &&
		handshakeOrder.size() == 2 && handshakeOrder[0] == 1 &&
		handshakeOrder[1] == 2,
		"listener sends the exact retained 128-byte bootstrap after hello");

	LiveClient duplicate;
	CHECK(StartClient(duplicate, listenerConfiguration.endpoint.port),
		"second pre-admission client connects");
	CHECK(PumpManyUntil(listener, {&client, &duplicate}, [&] {
		return duplicate.events.connected && duplicate.hello.count == 1 &&
			duplicate.campaignBootstrap.count == 1;
	}) && duplicate.hello.bytes == client.hello.bytes &&
		duplicate.campaignBootstrap.bytes == client.campaignBootstrap.bytes,
		"each connection receives one identical retained handshake prelude");
	(void)PumpManyUntil(listener, {&client, &duplicate},
		[] { return false; }, 30);
	CHECK(duplicate.hello.count == 1 &&
		duplicate.campaignBootstrap.count == 1,
		"accept and idle polling never duplicate either prelude frame");
	DestroyClient(duplicate);

	const std::uint8_t malformed = 0xff;
	CHECK(client.peer->SendMessage(CoopAdmissionRequestMessageName,
		&malformed, 1, client.events.server, false),
		"malformed admission request reaches only the admission namespace");
	CHECK(PumpManyUntil(listener, {&client}, [&] {
		return client.response.count == 1;
	}), "malformed admission receives a fixed response");
	AdmissionResponse response;
	CHECK(DecodeLatestResponse(client, response) &&
		response.rejectReason == AdmissionRejectReason::MalformedRequest &&
		handshakeOrder.size() == 3 && handshakeOrder[0] == 1 &&
		handshakeOrder[1] == 2 && handshakeOrder[2] == 3,
		"listener sanitizes malformed admission through full-engine ingress");

	const AdmissionRequestBytes firstJoin = FirstJoinBytes(authority);
	CHECK(client.peer->SendMessage(CoopAdmissionRequestMessageName,
		firstJoin.data(), firstJoin.size(), client.events.server, false),
		"valid fixed-width admission request sends");
	CHECK(PumpManyUntil(listener, {&client}, [&] {
		return client.response.count == 2;
	}), "valid admission receives a targeted response");
	CHECK(DecodeLatestResponse(client, response) &&
		response.admitted() && ingress.admittedPeerCount() == 1 &&
		ingress.boundPeerCount() == 1,
		"listener binds issued identity to the sender-derived connection");
	const AdmissionResponse firstCredential = response;
	CHECK(SendAck(client, firstCredential),
		"client explicitly ACKs its issued credential");
	(void)PumpManyUntil(listener, {&client}, [] { return false; }, 30);
	CHECK(listener.hasConnections() && listener.authenticatedPeerCount() == 1,
		"ACK-confirmed client remains a checkpoint-blocking connection");

	std::array<std::uint8_t, TacticalIntentHeaderWireSize> fakeTactical{};
	for (std::size_t index = 0; index < fakeTactical.size(); ++index)
		fakeTactical[index] = static_cast<std::uint8_t>(0x30 + index);
	CHECK(client.peer->SendMessage(CoopTacticalIntentMessageName,
		fakeTactical.data(), fakeTactical.size(), client.events.server, false),
		"authenticated tactical wire frame sends to the isolated namespace");
	CHECK(PumpManyUntil(listener, {&client}, [&] {
		return listener.pendingInboundCount() == 1;
	}), "listener copies one authenticated tactical frame into its bounded queue");
	FullEngineCoopTacticalInboundMessage queued;
	CHECK(listener.popInbound(queued) &&
		queued.kind == FullEngineCoopTacticalInboundKind::Intent &&
		queued.peerIdentity == firstCredential.peerIdentity &&
		queued.size == fakeTactical.size() &&
		std::equal(fakeTactical.begin(), fakeTactical.end(), queued.bytes.begin()) &&
		sink.calls == 0 && !ingress.tacticalActive(),
		"transport callback attaches server identity and copies bytes without executing JA2");

	// Stop while the acknowledged transport is still live. The transport's next
	// instance restarts ConnectionId allocation from one, so stale bindings would
	// hand the old credential to the next socket's zero-credential request.
	listener.stop(20);
	CHECK(!listener.running() && ingress.boundPeerCount() == 0 &&
		ingress.admittedPeerCount() == 1,
		"listener stop clears bindings while retaining ACKed credentials");
	CHECK(!listener.hasConnections(), "stopped listener clears every checkpoint-blocking connection");
	const std::vector<std::uint8_t> firstBootstrapBytes =
		client.campaignBootstrap.bytes;
	DestroyClient(client);
	listenerConfiguration.campaignBootstrap = Bootstrap(
		authority, UINT64_C(0x8877665544332211));
	CHECK(StartListenerOnLoopback(listener, listenerConfiguration),
		"admission listener restarts over the same live session");
	LiveClient afterRestart;
	CHECK(StartClient(afterRestart, listenerConfiguration.endpoint.port),
		"post-restart client connects");
	CHECK(PumpManyUntil(listener, {&afterRestart}, [&] {
		return afterRestart.events.connected && afterRestart.hello.count == 1 &&
			afterRestart.campaignBootstrap.count == 1;
	}), "post-restart transport receives a complete fresh prelude");
	CoopCampaignBootstrapDescriptor restartedBootstrap;
	CHECK(DecodeCoopCampaignBootstrap(
			afterRestart.campaignBootstrap.bytes.data(),
			afterRestart.campaignBootstrap.bytes.size(), restartedBootstrap) ==
			CoopCampaignBootstrapDecodeResult::Success &&
		SameCoopCampaignBootstrapDescriptor(restartedBootstrap,
			listenerConfiguration.campaignBootstrap) &&
		afterRestart.campaignBootstrap.bytes != firstBootstrapBytes,
		"listener restart replaces every retained bootstrap byte without stale reuse");
	CHECK(ingress.boundPeerCount() == 0,
		"restarted ConnectionId cannot inherit the old transport binding");
	CHECK(afterRestart.peer->SendMessage(CoopAdmissionRequestMessageName,
		firstJoin.data(), firstJoin.size(), afterRestart.events.server, false),
		"post-restart zero-credential join sends");
	CHECK(PumpManyUntil(listener, {&afterRestart}, [&] {
		return afterRestart.response.count == 1;
	}), "post-restart zero-credential join receives response");
	AdmissionResponse restartResponse;
	CHECK(DecodeLatestResponse(afterRestart, restartResponse) &&
		restartResponse.admitted() &&
		restartResponse.peerIdentity != firstCredential.peerIdentity,
		"ConnectionId reuse cannot take over the retained credential");
	afterRestart.peer->Shutdown(20);
	CHECK(PumpManyUntil(listener, {&afterRestart}, [&] {
		return ingress.admittedPeerCount() == 1;
	}), "unacknowledged post-restart seat is reclaimed on disconnect");
	DestroyClient(afterRestart);
	listener.stop(0);
}

void TestLostAckCredentialAbandonRetry()
{
	SequentialTokenSource tokens;
	RejectingExecutionSink sink;
	FullEngineCoopIngress ingress(tokens, sink);
	AuthorityConfiguration authority = Authority(0x5566778899000042ull);
	authority.maximumPeers = 1;
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"lost-ACK retry admission session starts");
	FullEngineCoopAdmissionListener listener(ingress);
	FullEngineCoopAdmissionListenerConfiguration configuration =
		ListenerConfiguration(authority);
	configuration.maximumRejectedAdmissionMessages = 1;
	CHECK(StartListenerOnLoopback(listener, configuration),
		"lost-ACK retry listener starts");

	AdmissionResponse arbitrary;
	arbitrary.sessionEpoch = authority.sessionEpoch;
	arbitrary.peerIdentity.fill(0x31);
	arbitrary.reconnectToken.fill(0x71);
	const AdmissionCredentialAbandonBytes arbitraryAbandon =
		AbandonBytes(authority, arbitrary);
	LiveClient attacker;
	CHECK(StartClient(attacker, configuration.endpoint.port),
		"unsolicited-abandon client connects");
	CHECK(PumpManyUntil(listener, {&attacker}, [&] {
		return attacker.events.connected && attacker.hello.count == 1 &&
			attacker.campaignBootstrap.count == 1;
	}), "unsolicited-abandon client receives hello");
	CHECK(attacker.peer->SendMessage(
		CoopAdmissionCredentialAbandonMessageName,
		arbitraryAbandon.data(), arbitraryAbandon.size(),
		attacker.events.server, false),
		"unsolicited credential abandonment reaches isolated namespace");
	CHECK(PumpManyUntil(listener, {&attacker}, [&] {
		return attacker.events.disconnected;
	}) && attacker.response.count == 0 && ingress.admittedPeerCount() == 0,
		"abandonment without a transport-bound UnknownPeer offer fails closed");
	DestroyClient(attacker);

	LiveClient first;
	CHECK(StartClient(first, configuration.endpoint.port),
		"lost-ACK first client connects");
	CHECK(PumpManyUntil(listener, {&first}, [&] {
		return first.events.connected && first.hello.count == 1 &&
			first.campaignBootstrap.count == 1;
	}), "lost-ACK first client receives hello");
	const AdmissionRequestBytes firstJoin = FirstJoinBytes(authority);
	CHECK(first.peer->SendMessage(CoopAdmissionRequestMessageName,
		firstJoin.data(), firstJoin.size(), first.events.server, false),
		"lost-ACK first join sends");
	CHECK(PumpManyUntil(listener, {&first}, [&] {
		return first.response.count == 1;
	}), "lost-ACK first credential arrives");
	AdmissionResponse lostCredential;
	CHECK(DecodeLatestResponse(first, lostCredential) &&
		lostCredential.admitted() && ingress.admittedPeerCount() == 1,
		"unacknowledged credential occupies one pending seat");
	DestroyClient(first);
	CHECK(PumpManyUntil(listener, {}, [&] {
		return ingress.admittedPeerCount() == 0;
	}), "disconnect reclaims the unacknowledged credential");

	const AdmissionRequestBytes reconnect =
		ReconnectBytes(authority, lostCredential);
	const AdmissionCredentialAbandonBytes exactAbandon =
		AbandonBytes(authority, lostCredential);
	LiveClient repeated;
	CHECK(StartClient(repeated, configuration.endpoint.port),
		"repeat-offer adversary reconnects");
	CHECK(PumpManyUntil(listener, {&repeated}, [&] {
		return repeated.events.connected && repeated.hello.count == 1 &&
			repeated.campaignBootstrap.count == 1;
	}), "repeat-offer adversary receives hello");
	CHECK(repeated.peer->SendMessage(CoopAdmissionRequestMessageName,
		reconnect.data(), reconnect.size(), repeated.events.server, false),
		"repeat-offer first stale request sends");
	CHECK(PumpManyUntil(listener, {&repeated}, [&] {
		return repeated.response.count == 1;
	}), "repeat-offer adversary receives its one permit");
	CHECK(repeated.peer->SendMessage(CoopAdmissionRequestMessageName,
		reconnect.data(), reconnect.size(), repeated.events.server, false),
		"repeat-offer second stale request sends");
	CHECK(PumpManyUntil(listener, {&repeated}, [&] {
		return repeated.events.disconnected;
	}) && ingress.admittedPeerCount() == 0,
		"one transport cannot renew an unused abandonment offer");
	DestroyClient(repeated);

	// The bearer or, since 7.3, the player key: neither may differ from the offer.
	for (const std::size_t changed : {exactAbandon.size() - std::tuple_size<PlayerKey>::value - 1,
		exactAbandon.size() - 1})
	{
		LiveClient mismatched;
		CHECK(StartClient(mismatched, configuration.endpoint.port),
			"mismatched-abandon client reconnects");
		CHECK(PumpManyUntil(listener, {&mismatched}, [&] {
			return mismatched.events.connected && mismatched.hello.count == 1 &&
				mismatched.campaignBootstrap.count == 1;
		}), "mismatched-abandon client receives hello");
		CHECK(mismatched.peer->SendMessage(CoopAdmissionRequestMessageName,
			reconnect.data(), reconnect.size(), mismatched.events.server, false),
			"stale reconnect credential sends");
		CHECK(PumpManyUntil(listener, {&mismatched}, [&] {
			return mismatched.response.count == 1;
		}), "stale reconnect receives explicit response");
		AdmissionResponse unknown;
		CHECK(DecodeLatestResponse(mismatched, unknown) &&
			unknown.rejectReason == AdmissionRejectReason::UnknownPeer &&
			unknown.peerIdentity == lostCredential.peerIdentity &&
			!mismatched.events.disconnected,
			"exact UnknownPeer offer does not consume the rejection budget");
		AdmissionCredentialAbandonBytes wrongAbandon = exactAbandon;
		wrongAbandon[changed] ^= 1;
		CHECK(mismatched.peer->SendMessage(
			CoopAdmissionCredentialAbandonMessageName,
			wrongAbandon.data(), wrongAbandon.size(),
			mismatched.events.server, false),
			"mismatched abandonment echo sends");
		CHECK(PumpManyUntil(listener, {&mismatched}, [&] {
			return mismatched.events.disconnected;
		}) && ingress.admittedPeerCount() == 0,
			"mismatched abandonment consumes its one-shot permit without issuing");
		DestroyClient(mismatched);
	}

	LiveClient recovered;
	CHECK(StartClient(recovered, configuration.endpoint.port),
		"lost-ACK client reconnects for explicit recovery");
	CHECK(PumpManyUntil(listener, {&recovered}, [&] {
		return recovered.events.connected && recovered.hello.count == 1 &&
			recovered.campaignBootstrap.count == 1;
	}), "recovery transport receives hello");
	CHECK(recovered.peer->SendMessage(CoopAdmissionRequestMessageName,
		reconnect.data(), reconnect.size(), recovered.events.server, false),
		"recovery repeats the stale reconnect explicitly");
	CHECK(PumpManyUntil(listener, {&recovered}, [&] {
		return recovered.response.count == 1;
	}), "recovery receives a fresh UnknownPeer offer");
	CHECK(recovered.peer->SendMessage(
		CoopAdmissionCredentialAbandonMessageName,
		exactAbandon.data(), exactAbandon.size(),
		recovered.events.server, false),
		"exact offered credential abandonment sends");
	CHECK(PumpManyUntil(listener, {&recovered}, [&] {
		return recovered.response.count == 2;
	}), "explicit abandonment receives one fresh credential response");
	AdmissionResponse replacement;
	CHECK(DecodeLatestResponse(recovered, replacement) &&
		replacement.admitted() &&
		replacement.peerIdentity != lostCredential.peerIdentity &&
		ingress.admittedPeerCount() == 1 && ingress.boundPeerCount() == 1,
		"explicit retry allocates exactly one distinct pending seat");
	CHECK(SendAck(recovered, replacement),
		"replacement credential ACK sends");
	CHECK(PumpManyUntil(listener, {&recovered}, [&] {
		return listener.authenticatedPeerCount() == 1;
	}), "replacement ACK alone promotes the recovered transport");

	DestroyClient(recovered);
	listener.stop(0);
}

void TestUnauthenticatedTacticalTrafficFailsClosed()
{
	SequentialTokenSource tokens;
	RejectingExecutionSink sink;
	FullEngineCoopIngress ingress(tokens, sink);
	FullEngineCoopAdmissionListener listener(ingress);
	const AuthorityConfiguration authority = Authority(0x4450);
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"unauthenticated tactical rejection session starts");
	FullEngineCoopAdmissionListenerConfiguration configuration =
		ListenerConfiguration(authority);
	CHECK(StartListenerOnLoopback(listener, configuration),
		"unauthenticated tactical rejection listener starts");
	LiveClient client;
	CHECK(StartClient(client, configuration.endpoint.port),
		"unauthenticated tactical client connects");
	CHECK(PumpManyUntil(listener, {&client}, [&] {
		return client.events.connected && client.hello.count == 1 &&
			client.campaignBootstrap.count == 1;
	}), "unauthenticated tactical client receives hello");

	std::array<std::uint8_t, TacticalIntentHeaderWireSize> intent{};
	intent.fill(0xa5);
	CHECK(client.peer->SendMessage(CoopTacticalIntentMessageName,
		intent.data(), intent.size(), client.events.server, false),
		"pre-admission tactical frame reaches the transport boundary");
	CHECK(PumpManyUntil(listener, {&client}, [&] {
		return client.events.disconnected;
	}), "pre-admission tactical traffic closes the unauthenticated transport");
	CHECK(listener.pendingInboundCount() == 0 &&
		listener.authenticatedPeerCount() == 0 &&
		ingress.boundPeerCount() == 0 && ingress.admittedPeerCount() == 0 &&
		sink.calls == 0,
		"unauthenticated tactical bytes neither queue nor execute nor retain authority");
	DestroyClient(client);
	listener.stop(0);
}

void TestUnauthenticatedCampaignTrafficFailsClosed(
	const char* messageName = CoopCampaignSyncAckMessageName,
	std::size_t wireSize = CoopCampaignSyncAckWireSize)
{
	SequentialTokenSource tokens;
	RejectingExecutionSink sink;
	FullEngineCoopIngress ingress(tokens, sink);
	FullEngineCoopAdmissionListener listener(ingress);
	const AuthorityConfiguration authority = Authority(0x4454);
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"unauthenticated campaign rejection session starts");
	FullEngineCoopAdmissionListenerConfiguration configuration =
		ListenerConfiguration(authority);
	configuration.enableCampaignRequests = true;
	CHECK(StartListenerOnLoopback(listener, configuration),
		"unauthenticated campaign rejection listener starts");
	LiveClient client;
	CHECK(StartClient(client, configuration.endpoint.port),
		"unauthenticated campaign client connects");
	CHECK(PumpManyUntil(listener, {&client}, [&] {
		return client.events.connected && client.hello.count == 1 &&
			client.campaignBootstrap.count == 1;
	}), "unauthenticated campaign client receives hello");

	CoopCampaignSyncAckBytes acknowledgement{};
	acknowledgement.fill(0xa6u);
	CHECK(client.peer->SendMessage(messageName,
		acknowledgement.data(), wireSize,
		client.events.server, false),
		"pre-admission campaign control reaches the transport boundary");
	CHECK(PumpManyUntil(listener, {&client}, [&] {
		return client.events.disconnected;
	}), "pre-admission campaign control closes the unauthenticated transport");
	CHECK(listener.pendingInboundCount() == 0 &&
		listener.pendingCampaignInboundCount() == 0 &&
		listener.authenticatedPeerCount() == 0 &&
		ingress.boundPeerCount() == 0 && ingress.admittedPeerCount() == 0 &&
		sink.calls == 0,
		"unauthenticated campaign bytes enter neither bounded server FIFO");
	DestroyClient(client);
	listener.stop(0);
}

void TestAuthenticatedCampaignQueueAndTargetedDelivery()
{
	SequentialTokenSource tokens;
	RejectingExecutionSink sink;
	FullEngineCoopIngress ingress(tokens, sink);
	FullEngineCoopAdmissionListener listener(ingress);
	const AuthorityConfiguration authority = Authority(0x4455);
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"authenticated campaign queue session starts");
	FullEngineCoopAdmissionListenerConfiguration configuration =
		ListenerConfiguration(authority);
	configuration.maximumQueuedCampaignMessages = 4;
	configuration.enableCampaignRequests = true;
	CHECK(StartListenerOnLoopback(listener, configuration),
		"authenticated campaign queue listener starts");
	LiveClient client;
	CHECK(StartClient(client, configuration.endpoint.port),
		"campaign queue client connects");
	CHECK(PumpManyUntil(listener, {&client}, [&] {
		return client.events.connected && client.hello.count == 1 &&
			client.campaignBootstrap.count == 1;
	}), "campaign queue client receives hello");
	AdmissionResponse admitted;
	CHECK(AdmitAndAcknowledge(listener, client, authority, {&client}, admitted),
		"campaign queue client admits and ACKs");
	TransportPeer authenticatedTransport;
	CHECK(listener.authenticatedTransportForPeer(
		admitted.peerIdentity, authenticatedTransport),
		"campaign queue resolves the authenticated transport");

	CoopCampaignSyncAckBytes acknowledgement{};
	CoopCampaignSyncResultBytes result{};
	CoopCampaignSyncResyncBytes resync{};
	acknowledgement.fill(0x31u);
	result.fill(0x52u);
	resync.fill(0x73u);
	CHECK(client.peer->SendMessage(CoopCampaignSyncAckMessageName,
			acknowledgement.data(), acknowledgement.size(),
			client.events.server, false) &&
		client.peer->SendMessage(CoopCampaignSyncResultMessageName,
			result.data(), result.size(), client.events.server, false) &&
		client.peer->SendMessage(CoopCampaignSyncResyncMessageName,
			resync.data(), resync.size(), client.events.server, false),
		"authenticated campaign controls send in one ordered burst");
	CHECK(PumpManyUntil(listener, {&client}, [&] {
		return listener.pendingCampaignInboundCount() == 3;
	}) && listener.pendingInboundCount() == 0,
		"campaign controls occupy only their independent bounded FIFO");
	const auto campaignObservation = listener.observation();
	CHECK(campaignObservation.running && campaignObservation.connections == 1 &&
		campaignObservation.authenticatedPeers == 1 && campaignObservation.campaignInbound == 3 &&
		campaignObservation.tacticalInbound == 0 && campaignObservation.pollDepth == 0 &&
		campaignObservation.handlerDepth == 0 && !campaignObservation.stopPending &&
		campaignObservation.campaignRequestsEnabled && !campaignObservation.selfRetirementPending &&
		!campaignObservation.selfRetirementInputFrozen,
		"stored observation exposes the live campaign FIFO without claiming an active callback");
	for (unsigned capture = 0; capture < 3; ++capture)
		CHECK(SameListenerObservation(campaignObservation, listener.observation()),
			"repeated listener captures retain connections and every queued campaign message");
	FullEngineCoopCampaignInboundMessage queued;
	CHECK(listener.popCampaignInbound(queued) &&
		queued.kind == FullEngineCoopCampaignInboundKind::Ack &&
		queued.peerIdentity == admitted.peerIdentity &&
		queued.transport == authenticatedTransport &&
		queued.size == acknowledgement.size() &&
		std::equal(acknowledgement.begin(), acknowledgement.end(),
			queued.bytes.begin()),
		"campaign ACK dequeue attaches the transport-resolved identity");
	CHECK(listener.popCampaignInbound(queued) &&
		queued.kind == FullEngineCoopCampaignInboundKind::Result &&
		queued.peerIdentity == admitted.peerIdentity &&
		queued.size == result.size() &&
		std::equal(result.begin(), result.end(), queued.bytes.begin()),
		"campaign result retains exact FIFO bytes");
	CHECK(listener.popCampaignInbound(queued) &&
		queued.kind == FullEngineCoopCampaignInboundKind::Resync &&
		queued.peerIdentity == admitted.peerIdentity &&
		queued.size == resync.size() &&
		std::equal(resync.begin(), resync.end(), queued.bytes.begin()) &&
		!listener.popCampaignInbound(queued) && sink.calls == 0,
		"campaign resync completes FIFO delivery without gameplay execution");
	CoopCampaignTimeRequestBytes timeRequest{}; timeRequest.fill(0xa7u);
	CHECK(client.peer->SendMessage(CoopCampaignTimeRequestMessageName, timeRequest.data(), timeRequest.size(), client.events.server, false) &&
		PumpManyUntil(listener, {&client}, [&] { return listener.pendingCampaignInboundCount() == 1; }) &&
		listener.popCampaignInbound(queued) && queued.kind == FullEngineCoopCampaignInboundKind::TimeRequest &&
		queued.peerIdentity == admitted.peerIdentity && queued.transport == authenticatedTransport && queued.size == timeRequest.size() &&
		std::equal(timeRequest.begin(), timeRequest.end(), queued.bytes.begin()) && sink.calls == 0,
		"time callback copies fixed bytes with transport-owned identity, no decode or native gameplay");
	CoopCampaignActionRequestBytes actionRequest{};
	actionRequest.fill(0xb9u);
	CHECK(client.peer->SendMessage(CoopCampaignActionRequestMessageName,
			actionRequest.data(), actionRequest.size(), client.events.server, false) &&
		client.peer->SendMessage(CoopCampaignTimeRequestMessageName,
			timeRequest.data(), timeRequest.size(), client.events.server, false) &&
		PumpManyUntil(listener, {&client}, [&] {
			return listener.pendingCampaignInboundCount() == 2;
		}) && listener.popCampaignInbound(queued) &&
		queued.kind == FullEngineCoopCampaignInboundKind::ActionRequest &&
		queued.peerIdentity == admitted.peerIdentity &&
		queued.transport == authenticatedTransport && queued.size == actionRequest.size() &&
		std::equal(actionRequest.begin(), actionRequest.end(), queued.bytes.begin()) &&
		listener.popCampaignInbound(queued) &&
		queued.kind == FullEngineCoopCampaignInboundKind::TimeRequest &&
		!listener.popCampaignInbound(queued) && sink.calls == 0,
		"action requests retain opaque bytes and authenticated attribution in campaign FIFO order");
	CoopCampaignActionResultBytes actionResult{};
	CoopCampaignHireRequestBytes hireRequest{}; hireRequest.fill(0xbau);
	CHECK(client.peer->SendMessage(CoopCampaignHireRequestMessageName, hireRequest.data(), hireRequest.size(), client.events.server, false) &&
		client.peer->SendMessage(CoopCampaignTimeRequestMessageName, timeRequest.data(), timeRequest.size(), client.events.server, false) &&
		PumpManyUntil(listener, {&client}, [&] { return listener.pendingCampaignInboundCount() == 2; }) &&
		listener.popCampaignInbound(queued) && queued.kind == FullEngineCoopCampaignInboundKind::HireRequest &&
		queued.peerIdentity == admitted.peerIdentity && queued.transport == authenticatedTransport && queued.size == hireRequest.size() &&
		std::equal(hireRequest.begin(), hireRequest.end(), queued.bytes.begin()) && listener.popCampaignInbound(queued) &&
		queued.kind == FullEngineCoopCampaignInboundKind::TimeRequest && !listener.popCampaignInbound(queued) && sink.calls == 0,
		"hire callbacks copy opaque bounded bytes with authenticated attribution before native decoding");
	CoopCampaignHireResultBytes hireResult{}; hireResult.fill(0xcbu);
	CHECK(listener.sendToPeer(admitted.peerIdentity, CoopCampaignHireResultMessageName, hireResult.data(), hireResult.size()) &&
		PumpManyUntil(listener, {&client}, [&] { return client.campaignHireResult.count == 1; }) &&
		client.campaignHireResult.bytes == std::vector<std::uint8_t>(hireResult.begin(),hireResult.end()) &&
		!listener.sendToPeer(admitted.peerIdentity, CoopCampaignHireResultMessageName, hireResult.data(), hireResult.size() - 1) &&
		!listener.sendToPeer(admitted.peerIdentity, CoopCampaignHireResultMessageName, hireResult.data(), hireResult.size() + 1) &&
		!listener.sendToPeer(admitted.peerIdentity, CoopCampaignHireRequestMessageName, hireRequest.data(), hireRequest.size()) &&
		!listener.sendToPeer(PeerIdentity{}, CoopCampaignHireResultMessageName, hireResult.data(), hireResult.size()),
		"only exact hire results unicast to authenticated peers in server direction");
	const std::vector<std::uint8_t> roomBytes(MaximumCoopRevealedRoomsWireSize + 2, 0x5au);
	const auto sendRooms = [&](std::size_t size) {
		return listener.sendToPeer(admitted.peerIdentity, CoopRevealedRoomsMessageName, roomBytes.data(), size); };
	CHECK(sendRooms(CoopRevealedRoomsHeaderWireSize) && sendRooms(MaximumCoopRevealedRoomsWireSize) &&
		!sendRooms(CoopRevealedRoomsHeaderWireSize - 2) && !sendRooms(CoopRevealedRoomsHeaderWireSize + 1) &&
		!sendRooms(MaximumCoopRevealedRoomsWireSize + 2),
		"the seen rooms go out from the bare header to the longest list, in whole rooms");
	const std::vector<std::uint8_t> lampBytes(MaximumCoopLampsWireSize + CoopLampsUnitWireSize, 0x5au);
	const auto sendLamps = [&](std::size_t size) {
		return listener.sendToPeer(admitted.peerIdentity, CoopLampsMessageName, lampBytes.data(), size); };
	CHECK(sendLamps(CoopLampsHeaderWireSize) && sendLamps(MaximumCoopLampsWireSize) &&
		!sendLamps(CoopLampsHeaderWireSize - CoopLampsUnitWireSize) && !sendLamps(CoopLampsHeaderWireSize + 4) &&
		!sendLamps(MaximumCoopLampsWireSize + CoopLampsUnitWireSize),
		"so do the lamps, in whole units");
	const std::vector<std::uint8_t> pageBytes(CoopBookPageHeaderSize + MaximumCoopBookPageBytes + 1, 0x5au);
	const auto sendPage = [&](std::size_t size) {
		return listener.sendToPeer(admitted.peerIdentity, CoopBookPageMessageName, pageBytes.data(), size); };
	std::size_t waiting = 1;
	CHECK(PumpManyUntil(listener, {&client}, [&] {
			return listener.pendingBytesToPeer(admitted.peerIdentity, waiting) && waiting == 0; }),
		"nothing waits on a connection that keeps up");
	CHECK(sendPage(CoopBookPageHeaderSize) && sendPage(pageBytes.size() - 1) &&
		!sendPage(CoopBookPageHeaderSize - 1) && !sendPage(pageBytes.size()),
		"a page of the shared book goes out from the bare header to a full page");
	waiting = 1;
	CHECK(!listener.pendingBytesToPeer(PeerIdentity{}, waiting) && waiting == 1,
		"only an admitted player has a connection to wait for");
	CHECK(PumpManyUntil(listener, {&client}, [&] {
			return listener.pendingBytesToPeer(admitted.peerIdentity, waiting) && waiting == 0; }),
		"a full page gets through");
	actionResult.fill(0xcau);
	CHECK(listener.sendToPeer(admitted.peerIdentity, CoopCampaignActionResultMessageName,
			actionResult.data(), actionResult.size()) &&
		PumpManyUntil(listener, {&client}, [&] { return client.campaignActionResult.count == 1; }) &&
		client.campaignActionResult.bytes == std::vector<std::uint8_t>(actionResult.begin(), actionResult.end()) &&
		!listener.sendToPeer(admitted.peerIdentity, CoopCampaignActionResultMessageName,
			actionResult.data(), actionResult.size() - 1) &&
		!listener.sendToPeer(admitted.peerIdentity, CoopCampaignActionResultMessageName,
			actionResult.data(), actionResult.size() + 1) &&
		!listener.sendToPeer(admitted.peerIdentity, CoopCampaignActionRequestMessageName,
			actionRequest.data(), actionRequest.size()) &&
		!listener.sendToPeer(PeerIdentity{}, CoopCampaignActionResultMessageName,
			actionResult.data(), actionResult.size()),
		"only exact action results unicast to an authenticated peer; reverse direction is rejected");
	CoopCampaignTimeResultBytes timeResult{}; timeResult.fill(0xa8u);
	CHECK(listener.sendToPeer(admitted.peerIdentity, CoopCampaignTimeResultMessageName, timeResult.data(), timeResult.size()) &&
		PumpManyUntil(listener, {&client}, [&] { return client.campaignTimeResult.count == 1; }) &&
		client.campaignTimeResult.bytes == std::vector<std::uint8_t>(timeResult.begin(), timeResult.end()) &&
		!listener.sendToPeer(admitted.peerIdentity, CoopCampaignTimeResultMessageName, timeResult.data(), timeResult.size() - 1) &&
		!listener.sendToPeer(admitted.peerIdentity, CoopCampaignTimeRequestMessageName, timeRequest.data(), timeRequest.size()),
		"time outcomes unicast exact bytes; wrong width and reversed request namespace rejected");

	CoopCampaignSyncMetadataBytes metadata{};
	CoopCampaignStatusBytes status{};
	CoopCampaignGroupsBytes groups{};
	CoopCampaignEconomyBytes economy{}; economy.fill(0xdau);
	CoopCampaignAimQuotesBytes quotes{}; quotes.fill(0xdbu);
	CHECK(listener.sendToPeer(admitted.peerIdentity, CoopCampaignEconomyMessageName, economy.data(), economy.size()) &&
		listener.sendToPeer(admitted.peerIdentity, CoopCampaignAimQuotesMessageName, quotes.data(), quotes.size()) &&
		PumpManyUntil(listener, {&client}, [&] { return client.campaignEconomy.count == 1 && client.campaignAimQuotes.count == 1; }) &&
		client.campaignEconomy.bytes == std::vector<std::uint8_t>(economy.begin(),economy.end()) &&
		client.campaignAimQuotes.bytes == std::vector<std::uint8_t>(quotes.begin(),quotes.end()),
		"maximum full economy and quote observations unicast intact");
	CHECK(!listener.sendToPeer(admitted.peerIdentity, CoopCampaignEconomyMessageName, economy.data(), CoopCampaignEconomyHeaderSize - 1) &&
		!listener.sendToPeer(admitted.peerIdentity, CoopCampaignEconomyMessageName, economy.data(), economy.size() + 1) &&
		!listener.sendToPeer(admitted.peerIdentity, CoopCampaignAimQuotesMessageName, quotes.data(), CoopCampaignAimQuotesHeaderSize - 1) &&
		!listener.sendToPeer(admitted.peerIdentity, CoopCampaignAimQuotesMessageName, quotes.data(), quotes.size() + 1) &&
		!listener.sendToPeer(PeerIdentity{}, CoopCampaignAimQuotesMessageName, quotes.data(), quotes.size()),
		"economic observation bounds and authenticated recipient are enforced before send");
	CHECK(listener.sendToPeer(admitted.peerIdentity, CoopCampaignGroupsMessageName, groups.data(), groups.size()) &&
		PumpManyUntil(listener, {&client}, [&] { return client.campaignGroups.count == 1; }) &&
		client.campaignGroups.bytes == std::vector<std::uint8_t>(groups.begin(), groups.end()), "maximum group observation unicasts intact to authenticated peer");
	CHECK(!listener.sendToPeer(admitted.peerIdentity, CoopCampaignGroupsMessageName, groups.data(), CoopCampaignGroupsHeaderSize - 1) &&
		!listener.sendToPeer(admitted.peerIdentity, CoopCampaignGroupsMessageName, groups.data(), groups.size() + 1) &&
		!listener.sendToPeer(PeerIdentity{}, CoopCampaignGroupsMessageName, groups.data(), groups.size()), "group unicast rejects unauthenticated recipient and out-of-bound widths");
	CoopCampaignMapBytes map{}; map.fill(0x4du);
	CHECK(listener.sendToPeer(admitted.peerIdentity, CoopCampaignMapMessageName, map.data(), map.size()) &&
		listener.sendToPeer(admitted.peerIdentity, CoopCampaignMapMessageName, map.data(), CoopCampaignMapHeaderSize) &&
		PumpManyUntil(listener, {&client}, [&] { return client.campaignMap.count == 2; }) &&
		client.campaignMap.bytes == std::vector<std::uint8_t>(map.begin(), map.begin() + CoopCampaignMapHeaderSize),
		"the map record unicasts intact to the authenticated peer at both its widths (M1b)");
	CHECK(!listener.sendToPeer(admitted.peerIdentity, CoopCampaignMapMessageName, map.data(), CoopCampaignMapHeaderSize - 1) &&
		!listener.sendToPeer(admitted.peerIdentity, CoopCampaignMapMessageName, map.data(), map.size() + 1) &&
		!listener.sendToPeer(PeerIdentity{}, CoopCampaignMapMessageName, map.data(), map.size()),
		"the map record rejects an unauthenticated recipient and out-of-bound widths");
	status.fill(0x59u);
	CHECK(listener.sendToPeer(admitted.peerIdentity, CoopCampaignStatusMessageName, status.data(), status.size()) &&
		PumpManyUntil(listener, {&client}, [&] { return client.campaignStatus.count == 1; }) &&
		client.campaignStatus.bytes == std::vector<std::uint8_t>(status.begin(), status.end()),
		"campaign observation unicasts exact fixed bytes to authenticated identity");
	CHECK(!listener.sendToPeer(admitted.peerIdentity, CoopCampaignStatusMessageName, status.data(), status.size() - 1) &&
		!listener.sendToPeer(admitted.peerIdentity, CoopCampaignStatusMessageName, status.data(), status.size() + 1) &&
		!listener.sendToPeer(PeerIdentity{}, CoopCampaignStatusMessageName, status.data(), status.size()),
		"campaign status rejects wrong width and unknown recipient");
	std::vector<std::uint8_t> chunk(MaximumCoopCampaignSyncWireSize, 0x25u);
	CoopCampaignSyncCompleteBytes complete{};
	CoopCampaignSyncRejectBytes reject{};
	metadata.fill(0x14u);
	complete.fill(0x36u);
	reject.fill(0x47u);
	CHECK(listener.sendToPeer(admitted.peerIdentity,
			CoopCampaignSyncMetadataMessageName,
			metadata.data(), metadata.size()) &&
		PumpManyUntil(listener, {&client}, [&] {
			return client.campaignMetadata.count == 1;
		}), "campaign metadata unicasts to its authenticated identity");
	CHECK(listener.sendToPeer(admitted.peerIdentity,
			CoopCampaignSyncChunkMessageName, chunk.data(), chunk.size()) &&
		PumpManyUntil(listener, {&client}, [&] {
			return client.campaignChunk.count == 1;
		}), "the maximum campaign chunk passes the bounded unicast whitelist");
	CHECK(listener.sendToPeer(admitted.peerIdentity,
			CoopCampaignSyncCompleteMessageName,
			complete.data(), complete.size()) &&
		PumpManyUntil(listener, {&client}, [&] {
			return client.campaignComplete.count == 1;
		}), "campaign completion unicasts to its authenticated identity");
	CHECK(listener.sendToPeer(admitted.peerIdentity,
			CoopCampaignSyncRejectMessageName,
			reject.data(), reject.size()) &&
		PumpManyUntil(listener, {&client}, [&] {
			return client.campaignReject.count == 1;
		}), "campaign rejection unicasts to its authenticated identity");
	CHECK(client.campaignMetadata.bytes == std::vector<std::uint8_t>(
			metadata.begin(), metadata.end()) &&
		client.campaignChunk.bytes == chunk &&
		client.campaignComplete.bytes == std::vector<std::uint8_t>(
			complete.begin(), complete.end()) &&
		client.campaignReject.bytes == std::vector<std::uint8_t>(
			reject.begin(), reject.end()),
		"campaign unicasts preserve every bounded wire byte");
	CHECK(!listener.sendToPeer(admitted.peerIdentity,
			CoopCampaignSyncAckMessageName,
			acknowledgement.data(), acknowledgement.size()) &&
		!listener.sendToPeer(admitted.peerIdentity,
			CoopCampaignSyncChunkMessageName,
			chunk.data(), MaximumCoopCampaignSyncWireSize + 1) &&
		!listener.sendToPeer(admitted.peerIdentity,
			CoopCampaignSyncMetadataMessageName,
			metadata.data(), metadata.size() - 1),
		"campaign unicast rejects reversed names and every out-of-bound shape");

	std::array<std::uint8_t, TacticalIntentHeaderWireSize> tactical{};
	tactical.fill(0x88u);
	CHECK(client.peer->SendMessage(CoopTacticalIntentMessageName,
			tactical.data(), tactical.size(), client.events.server, false) &&
		client.peer->SendMessage(CoopCampaignSyncAckMessageName,
			acknowledgement.data(), acknowledgement.size(),
			client.events.server, false) &&
		PumpManyUntil(listener, {&client}, [&] {
			return listener.pendingInboundCount() == 1 &&
				listener.pendingCampaignInboundCount() == 1;
		}), "one transport can queue independent tactical and campaign work");
	const auto mixedObservation = listener.observation();
	CHECK(mixedObservation.connections == 1 && mixedObservation.authenticatedPeers == 1 &&
		mixedObservation.tacticalInbound == 1 && mixedObservation.campaignInbound == 1 &&
		SameListenerObservation(mixedObservation, listener.observation()),
		"one observation reports both disjoint FIFO obligations without reconciling the connection");
	client.peer->CloseConnection(client.events.server, true);
	CHECK(PumpManyUntil(listener, {&client}, [&] {
		return listener.authenticatedPeerCount() == 0;
	}) && listener.pendingInboundCount() == 0 &&
		listener.pendingCampaignInboundCount() == 0,
		"disconnect removes that transport from both independent FIFOs");
	DestroyClient(client);
	listener.stop(0);
}

void TestCampaignRequestValidation(const char* name,
	std::size_t wireSize, bool enabled)
{
	const std::vector<std::size_t> sizes = enabled
		? std::vector<std::size_t>{0, wireSize - 1, wireSize + 1}
		: std::vector<std::size_t>{wireSize};
	for (const std::size_t size : sizes)
	{
		SequentialTokenSource tokens;
		RejectingExecutionSink sink;
		FullEngineCoopIngress ingress(tokens, sink);
		FullEngineCoopAdmissionListener listener(ingress);
		const AuthorityConfiguration authority = Authority(0x445a);
		CHECK(ingress.beginAdmissionSession(authority) == FullEngineCoopStartResult::Success,
			"action width session starts");
		auto configuration = ListenerConfiguration(authority);
		CHECK(!configuration.enableCampaignRequests,
			"campaign mutation requests require coordinator opt-in by default");
		configuration.enableCampaignRequests = enabled;
		CHECK(StartListenerOnLoopback(listener, configuration), "campaign request listener starts");
		LiveClient client;
		CHECK(StartClient(client, configuration.endpoint.port), "action width client connects");
		CHECK(PumpManyUntil(listener, {&client}, [&] {
			return client.events.connected && client.hello.count == 1 && client.campaignBootstrap.count == 1;
		}), "action width client receives handshake prelude");
		AdmissionResponse admitted;
		CHECK(AdmitAndAcknowledge(listener, client, authority, {&client}, admitted),
			"action width client authenticates before malformed request");
		std::vector<std::uint8_t> bytes(wireSize + 1);
		CHECK(client.peer->SendMessage(name,
			bytes.data(), size, client.events.server, false), "noncanonical action width reaches listener");
		CHECK(PumpManyUntil(listener, {&client}, [&] { return client.events.disconnected; }) &&
			listener.running() && ingress.admissionActive() && listener.authenticatedPeerCount() == 0 &&
			listener.pendingCampaignInboundCount() == 0 && listener.pendingInboundCount() == 0 && sink.calls == 0,
			"disabled or malformed campaign request closes only its transport without reaching the coordinator");
		DestroyClient(client);
		listener.stop(0);
	}
}

void TestCampaignQueueSaturationFailsClosed()
{
	SequentialTokenSource tokens;
	RejectingExecutionSink sink;
	FullEngineCoopIngress ingress(tokens, sink);
	FullEngineCoopAdmissionListener listener(ingress);
	const AuthorityConfiguration authority = Authority(0x4456);
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"campaign saturation session starts");
	FullEngineCoopAdmissionListenerConfiguration configuration =
		ListenerConfiguration(authority);
	configuration.maximumQueuedCampaignMessages = 1;
	CHECK(StartListenerOnLoopback(listener, configuration),
		"one-entry campaign queue listener starts");
	LiveClient client;
	CHECK(StartClient(client, configuration.endpoint.port),
		"campaign saturation client connects");
	CHECK(PumpManyUntil(listener, {&client}, [&] {
		return client.events.connected && client.hello.count == 1 &&
			client.campaignBootstrap.count == 1;
	}), "campaign saturation client receives hello");
	AdmissionResponse admitted;
	CHECK(AdmitAndAcknowledge(listener, client, authority, {&client}, admitted),
		"campaign saturation client authenticates");

	std::array<std::uint8_t, TacticalIntentHeaderWireSize> tactical{};
	CoopCampaignSyncAckBytes acknowledgement{};
	CoopCampaignSyncResultBytes result{};
	CHECK(client.peer->SendMessage(CoopTacticalIntentMessageName,
			tactical.data(), tactical.size(), client.events.server, false) &&
		client.peer->SendMessage(CoopCampaignSyncAckMessageName,
			acknowledgement.data(), acknowledgement.size(),
			client.events.server, false) &&
		PumpManyUntil(listener, {&client}, [&] {
			return listener.pendingInboundCount() == 1 &&
				listener.pendingCampaignInboundCount() == 1;
		}), "campaign saturation fixture fills both independent queues");
	CHECK(client.peer->SendMessage(CoopCampaignSyncResultMessageName,
		result.data(), result.size(), client.events.server, false),
		"one campaign control beyond the configured ceiling sends");
	CHECK(PumpManyUntil(listener, {&client}, [&] {
		return client.events.disconnected;
	}), "campaign FIFO saturation closes the offending transport");
	CHECK(listener.pendingInboundCount() == 0 &&
		listener.pendingCampaignInboundCount() == 0 &&
		listener.authenticatedPeerCount() == 0 &&
		ingress.boundPeerCount() == 0 && ingress.admittedPeerCount() == 1 &&
		sink.calls == 0,
		"campaign saturation retires both stale queues for only that transport");
	DestroyClient(client);
	listener.stop(0);
}

void TestCampaignQueueSaturationEvictsDominantProducer()
{
	SequentialTokenSource tokens;
	RejectingExecutionSink sink;
	FullEngineCoopIngress ingress(tokens, sink);
	FullEngineCoopAdmissionListener listener(ingress);
	const AuthorityConfiguration authority = Authority(0x4457);
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"cross-peer campaign saturation session starts");
	FullEngineCoopAdmissionListenerConfiguration configuration =
		ListenerConfiguration(authority);
	configuration.maximumConnections = 2;
	configuration.maximumQueuedCampaignMessages = 2;
	CHECK(StartListenerOnLoopback(listener, configuration),
		"cross-peer campaign saturation listener starts");

	LiveClient flooder;
	LiveClient healthy;
	CHECK(StartClient(flooder, configuration.endpoint.port) &&
		StartClient(healthy, configuration.endpoint.port),
		"cross-peer campaign clients connect");
	CHECK(PumpManyUntil(listener, {&flooder, &healthy}, [&] {
		return flooder.events.connected && healthy.events.connected &&
			flooder.hello.count == 1 && healthy.hello.count == 1 &&
			flooder.campaignBootstrap.count == 1 &&
			healthy.campaignBootstrap.count == 1;
	}), "cross-peer campaign clients receive server preludes");
	AdmissionResponse flooderPeer;
	AdmissionResponse healthyPeer;
	CHECK(AdmitAndAcknowledge(listener, flooder, authority,
		{&flooder, &healthy}, flooderPeer) &&
		AdmitAndAcknowledge(listener, healthy, authority,
			{&flooder, &healthy}, healthyPeer),
		"cross-peer campaign clients authenticate");
	TransportPeer healthyTransport;
	CHECK(listener.authenticatedTransportForPeer(
		healthyPeer.peerIdentity, healthyTransport),
		"healthy campaign peer has an authenticated transport");

	CoopCampaignSyncAckBytes first{};
	CoopCampaignSyncResultBytes second{};
	CoopCampaignSyncResyncBytes healthyMessage{};
	first.fill(0x17u);
	second.fill(0x28u);
	healthyMessage.fill(0x39u);
	CHECK(flooder.peer->SendMessage(CoopCampaignSyncAckMessageName,
			first.data(), first.size(), flooder.events.server, false) &&
		flooder.peer->SendMessage(CoopCampaignSyncResultMessageName,
			second.data(), second.size(), flooder.events.server, false) &&
		PumpManyUntil(listener, {&flooder, &healthy}, [&] {
			return listener.pendingCampaignInboundCount() == 2;
		}), "one campaign producer fills the shared FIFO");
	CHECK(healthy.peer->SendMessage(CoopCampaignSyncResyncMessageName,
		healthyMessage.data(), healthyMessage.size(),
		healthy.events.server, false),
		"healthy campaign peer sends at the shared ceiling");
	CHECK(PumpManyUntil(listener, {&flooder, &healthy}, [&] {
		return flooder.events.disconnected &&
			listener.pendingCampaignInboundCount() == 1;
	}), "shared campaign pressure disconnects the dominant producer");
	CHECK(!healthy.events.disconnected &&
		listener.authenticatedPeerCount() == 1 &&
		ingress.boundPeerCount() == 1 && ingress.admittedPeerCount() == 2 &&
		listener.pendingInboundCount() == 0,
		"healthy campaign peer retains transport and the flooder's credential remains reconnectable");
	FullEngineCoopCampaignInboundMessage queued;
	CHECK(listener.popCampaignInbound(queued) &&
		queued.kind == FullEngineCoopCampaignInboundKind::Resync &&
		queued.peerIdentity == healthyPeer.peerIdentity &&
		queued.transport == healthyTransport &&
		queued.size == healthyMessage.size() &&
		std::equal(healthyMessage.begin(), healthyMessage.end(),
			queued.bytes.begin()) &&
		!listener.popCampaignInbound(queued),
		"dominant eviction preserves the healthy campaign frame exactly");
	CHECK(healthy.peer->SendMessage(CoopCampaignSyncAckMessageName,
			first.data(), first.size(), healthy.events.server, false) &&
		PumpManyUntil(listener, {&flooder, &healthy}, [&] {
			return listener.pendingCampaignInboundCount() == 1;
		}) && !healthy.events.disconnected,
		"healthy campaign peer continues after flooder eviction");

	DestroyClient(flooder);
	DestroyClient(healthy);
	listener.stop(0);
}

void TestCampaignQueueSaturationDoesNotChooseAnEqualVictim()
{
	SequentialTokenSource tokens;
	RejectingExecutionSink sink;
	FullEngineCoopIngress ingress(tokens, sink);
	FullEngineCoopAdmissionListener listener(ingress);
	const AuthorityConfiguration authority = Authority(0x4458);
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"equal-share campaign saturation session starts");
	FullEngineCoopAdmissionListenerConfiguration configuration =
		ListenerConfiguration(authority);
	configuration.maximumConnections = 2;
	configuration.maximumQueuedCampaignMessages = 2;
	CHECK(StartListenerOnLoopback(listener, configuration),
		"equal-share campaign saturation listener starts");

	LiveClient first;
	LiveClient second;
	CHECK(StartClient(first, configuration.endpoint.port) &&
		StartClient(second, configuration.endpoint.port),
		"equal-share campaign clients connect");
	CHECK(PumpManyUntil(listener, {&first, &second}, [&] {
		return first.events.connected && second.events.connected &&
			first.hello.count == 1 && second.hello.count == 1 &&
			first.campaignBootstrap.count == 1 &&
			second.campaignBootstrap.count == 1;
	}), "equal-share campaign clients receive server preludes");
	AdmissionResponse firstPeer;
	AdmissionResponse secondPeer;
	CHECK(AdmitAndAcknowledge(listener, first, authority,
		{&first, &second}, firstPeer) &&
		AdmitAndAcknowledge(listener, second, authority,
			{&first, &second}, secondPeer),
		"equal-share campaign clients authenticate");
	TransportPeer secondTransport;
	CHECK(listener.authenticatedTransportForPeer(
		secondPeer.peerIdentity, secondTransport),
		"second equal-share campaign peer has an authenticated transport");

	std::array<std::uint8_t, CoopTacticalDeltaAckWireSize> tacticalMessage{};
	CoopCampaignSyncAckBytes firstMessage{};
	CoopCampaignSyncResultBytes secondMessage{};
	CoopCampaignSyncResyncBytes overflowMessage{};
	tacticalMessage.fill(0x63u);
	firstMessage.fill(0x74u);
	secondMessage.fill(0x85u);
	overflowMessage.fill(0x96u);
	CHECK(second.peer->SendMessage(CoopTacticalDeltaAckMessageName,
			tacticalMessage.data(), tacticalMessage.size(),
			second.events.server, false) &&
		first.peer->SendMessage(CoopCampaignSyncAckMessageName,
			firstMessage.data(), firstMessage.size(), first.events.server,
			false) &&
		second.peer->SendMessage(CoopCampaignSyncResultMessageName,
			secondMessage.data(), secondMessage.size(), second.events.server,
			false) &&
		PumpManyUntil(listener, {&first, &second}, [&] {
			return listener.pendingInboundCount() == 1 &&
				listener.pendingCampaignInboundCount() == 2;
		}), "equal campaign producers fill the shared FIFO without touching tactical work");
	CHECK(first.peer->SendMessage(CoopCampaignSyncResyncMessageName,
		overflowMessage.data(), overflowMessage.size(), first.events.server,
		false), "one equal campaign producer sends at the shared ceiling");
	CHECK(PumpManyUntil(listener, {&first, &second}, [&] {
		return first.events.disconnected &&
			listener.pendingCampaignInboundCount() == 1;
	}), "equal campaign ownership fails closed against the incoming producer");
	CHECK(!second.events.disconnected &&
		listener.authenticatedPeerCount() == 1 &&
		ingress.boundPeerCount() == 1 && listener.pendingInboundCount() == 1,
		"equal campaign ownership never selects the other producer as a victim or clears tactical work");
	FullEngineCoopCampaignInboundMessage queuedCampaign;
	CHECK(listener.popCampaignInbound(queuedCampaign) &&
		queuedCampaign.kind == FullEngineCoopCampaignInboundKind::Result &&
		queuedCampaign.peerIdentity == secondPeer.peerIdentity &&
		queuedCampaign.transport == secondTransport &&
		queuedCampaign.size == secondMessage.size() &&
		std::equal(secondMessage.begin(), secondMessage.end(),
			queuedCampaign.bytes.begin()) &&
		!listener.popCampaignInbound(queuedCampaign),
		"equal-share failure preserves the other campaign producer's frame exactly");
	FullEngineCoopTacticalInboundMessage queuedTactical;
	CHECK(listener.popInbound(queuedTactical) &&
		queuedTactical.kind == FullEngineCoopTacticalInboundKind::DeltaAck &&
		queuedTactical.peerIdentity == secondPeer.peerIdentity &&
		queuedTactical.transport == secondTransport &&
		queuedTactical.size == tacticalMessage.size() &&
		std::equal(tacticalMessage.begin(), tacticalMessage.end(),
			queuedTactical.bytes.begin()) && !listener.popInbound(queuedTactical),
		"equal campaign saturation preserves the independent tactical FIFO exactly");

	DestroyClient(first);
	DestroyClient(second);
	listener.stop(0);
}

void TestAuthenticatedTacticalQueueAndTargetedDelivery()
{
	SequentialTokenSource tokens;
	RejectingExecutionSink sink;
	FullEngineCoopIngress ingress(tokens, sink);
	FullEngineCoopAdmissionListener listener(ingress);
	const AuthorityConfiguration authority = Authority(0x4451);
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"authenticated tactical queue session starts");
	FullEngineCoopAdmissionListenerConfiguration configuration =
		ListenerConfiguration(authority);
	configuration.maximumConnections = 2;
	configuration.maximumQueuedTacticalMessages = 8;
	CHECK(StartListenerOnLoopback(listener, configuration),
		"authenticated tactical queue listener starts");

	LiveClient first;
	LiveClient second;
	CHECK(StartClient(first, configuration.endpoint.port) &&
		StartClient(second, configuration.endpoint.port),
		"two tactical clients connect");
	CHECK(PumpManyUntil(listener, {&first, &second}, [&] {
		return first.events.connected && second.events.connected &&
			first.hello.count == 1 && second.hello.count == 1 &&
			first.campaignBootstrap.count == 1 &&
			second.campaignBootstrap.count == 1;
	}), "two tactical clients receive isolated server hellos");
	AdmissionResponse firstPeer;
	AdmissionResponse secondPeer;
	CHECK(AdmitAndAcknowledge(listener, first, authority,
		{&first, &second}, firstPeer),
		"first tactical client admits and ACKs");
	CHECK(AdmitAndAcknowledge(listener, second, authority,
		{&first, &second}, secondPeer),
		"second tactical client admits and ACKs");
	CHECK(firstPeer.peerIdentity != secondPeer.peerIdentity &&
		listener.authenticatedPeerCount() == 2,
		"listener exposes two distinct ACK-confirmed identities");

	std::array<FullEngineCoopAuthenticatedPeer, MaximumAuthorityPeers> peers{};
	const std::size_t peerCount = listener.authenticatedPeers(peers);
	CHECK(peerCount == 2 &&
		peers[0].peerIdentity < peers[1].peerIdentity,
		"authenticated enumeration is bounded and identity-sorted");
	TransportPeer firstTransport;
	TransportPeer secondTransport;
	PeerIdentity mapped{};
	CHECK(listener.authenticatedTransportForPeer(
		firstPeer.peerIdentity, firstTransport) &&
		listener.authenticatedPeerForTransport(firstTransport, mapped) &&
		mapped == firstPeer.peerIdentity &&
		listener.authenticatedTransportForPeer(
			secondPeer.peerIdentity, secondTransport) &&
		firstTransport != secondTransport,
		"authenticated identity and transport mappings round-trip without aliasing");

	TacticalIntent claimedAsSecond;
	claimedAsSecond.sessionEpoch = authority.sessionEpoch;
	claimedAsSecond.claimedPeerIdentity = secondPeer.peerIdentity;
	claimedAsSecond.commandId = 1;
	claimedAsSecond.worldGeneration = 4;
	claimedAsSecond.baseRevision = 9;
	claimedAsSecond.turnSerial = 2;
	claimedAsSecond.actor = TacticalEntityId{7, 3};
	claimedAsSecond.payload = MoveTacticalIntent{123, 5, false};
	std::vector<std::uint8_t> intent;
	CHECK(EncodeTacticalIntent(claimedAsSecond, intent) ==
		TacticalIntentCodecResult::Success,
		"sender-identity test intent encodes with another claimed identity");
	std::array<std::uint8_t, CoopTacticalBaselineAckWireSize> baselineAck{};
	std::array<std::uint8_t, CoopTacticalDeltaAckWireSize> deltaAck{};
	std::array<std::uint8_t, CoopTacticalResyncRequestWireSize> resync{};
	for (std::size_t index = 0; index < baselineAck.size(); ++index)
		baselineAck[index] = static_cast<std::uint8_t>(0x80 + index);
	for (std::size_t index = 0; index < deltaAck.size(); ++index)
		deltaAck[index] = static_cast<std::uint8_t>(0x40 + index);
	for (std::size_t index = 0; index < resync.size(); ++index)
		resync[index] = static_cast<std::uint8_t>(0x20 + index);
	CHECK(first.peer->SendMessage(CoopTacticalIntentMessageName,
		intent.data(), intent.size(), first.events.server, false) &&
		PumpManyUntil(listener, {&first, &second}, [&] {
			return listener.pendingInboundCount() == 1;
		}), "authenticated intent is copied into the queue");
	CHECK(second.peer->SendMessage(CoopTacticalBaselineAckMessageName,
		baselineAck.data(), baselineAck.size(), second.events.server, false) &&
		PumpManyUntil(listener, {&first, &second}, [&] {
			return listener.pendingInboundCount() == 2;
		}), "authenticated baseline ACK is copied into the queue");
	CHECK(first.peer->SendMessage(CoopTacticalDeltaAckMessageName,
		deltaAck.data(), deltaAck.size(), first.events.server, false) &&
		PumpManyUntil(listener, {&first, &second}, [&] {
			return listener.pendingInboundCount() == 3;
		}), "authenticated delta ACK is copied into the queue");
	CHECK(second.peer->SendMessage(CoopTacticalResyncRequestMessageName,
		resync.data(), resync.size(), second.events.server, false) &&
		PumpManyUntil(listener, {&first, &second}, [&] {
			return listener.pendingInboundCount() == 4;
		}), "authenticated tactical resync is copied into the queue");
	const auto tacticalObservation = listener.observation();
	CHECK(tacticalObservation.running && tacticalObservation.connections == 2 &&
		tacticalObservation.authenticatedPeers == 2 && tacticalObservation.tacticalInbound == 4 &&
		tacticalObservation.campaignInbound == 0,
		"stored observation distinguishes live tactical FIFO obligations from campaign work");
	for (unsigned capture = 0; capture < 3; ++capture)
		CHECK(SameListenerObservation(tacticalObservation, listener.observation()),
			"repeated tactical captures leave exact FIFO delivery and peer attribution for explicit dequeue");

	FullEngineCoopTacticalInboundMessage queued;
	CHECK(listener.popInbound(queued) &&
		queued.kind == FullEngineCoopTacticalInboundKind::Intent &&
		queued.peerIdentity == firstPeer.peerIdentity &&
		queued.transport == firstTransport && queued.size == intent.size() &&
		std::equal(intent.begin(), intent.end(), queued.bytes.begin()),
		"intent dequeue uses transport-derived sender identity despite the copied peer claim");
	CHECK(listener.popInbound(queued) &&
		queued.kind == FullEngineCoopTacticalInboundKind::BaselineAck &&
		queued.peerIdentity == secondPeer.peerIdentity &&
		queued.transport == secondTransport &&
		queued.size == baselineAck.size() &&
		std::equal(baselineAck.begin(), baselineAck.end(), queued.bytes.begin()),
		"baseline ACK dequeue preserves its authenticated sender and bytes");
	CHECK(listener.popInbound(queued) &&
		queued.kind == FullEngineCoopTacticalInboundKind::DeltaAck &&
		queued.peerIdentity == firstPeer.peerIdentity &&
		queued.size == deltaAck.size() &&
		std::equal(deltaAck.begin(), deltaAck.end(), queued.bytes.begin()) &&
		sink.calls == 0,
		"delta ACK dequeue preserves FIFO delivery without gameplay execution");
	CHECK(listener.popInbound(queued) &&
		queued.kind == FullEngineCoopTacticalInboundKind::ResyncRequest &&
		queued.peerIdentity == secondPeer.peerIdentity &&
		queued.transport == secondTransport && queued.size == resync.size() &&
		std::equal(resync.begin(), resync.end(), queued.bytes.begin()) &&
		!listener.popInbound(queued),
		"resync dequeue preserves its authenticated sender and exact bytes");

	CoopTacticalIntentReceiptBytes receipt{};
	receipt.fill(0x11);
	std::array<std::uint8_t, CoopTacticalBaselineHeaderWireSize> baseline{};
	baseline.fill(0x22);
	std::array<std::uint8_t, CoopTacticalDeltaHeaderWireSize> delta{};
	delta.fill(0x33);
	CHECK(listener.sendToPeer(firstPeer.peerIdentity,
		CoopTacticalIntentReceiptMessageName,
		receipt.data(), receipt.size()),
		"targeted receipt queues for the first identity");
	CHECK(PumpManyUntil(listener, {&first, &second}, [&] {
		return first.receipt.count == 1;
	}), "first client receives its targeted receipt");
	CHECK(listener.sendToPeer(secondPeer.peerIdentity,
		CoopTacticalBaselineMessageName,
		baseline.data(), baseline.size()),
		"targeted baseline queues for the second identity");
	CHECK(PumpManyUntil(listener, {&first, &second}, [&] {
		return second.baseline.count == 1;
	}), "second client receives its targeted baseline");
	CHECK(listener.sendToPeer(firstPeer.peerIdentity,
		CoopTacticalDeltaMessageName, delta.data(), delta.size()),
		"targeted delta queues for the first identity");
	CHECK(PumpManyUntil(listener, {&first, &second}, [&] {
		return first.delta.count == 1;
	}), "first client receives its targeted delta");
	(void)PumpManyUntil(listener, {&first, &second}, [] { return false; }, 30);
	CHECK(first.receipt.bytes == std::vector<std::uint8_t>(
		receipt.begin(), receipt.end()) && second.receipt.count == 0 &&
		second.baseline.bytes == std::vector<std::uint8_t>(
			baseline.begin(), baseline.end()) && first.baseline.count == 0 &&
		first.delta.bytes == std::vector<std::uint8_t>(
			delta.begin(), delta.end()) && second.delta.count == 0,
		"identity-targeted outbound frames never cross-deliver");

	PeerIdentity unknown{};
	unknown.fill(0xfe);
	CHECK(!listener.sendToPeer(unknown,
		CoopTacticalIntentReceiptMessageName,
		receipt.data(), receipt.size()) &&
		!listener.sendToPeer(firstPeer.peerIdentity,
			CoopTacticalBaselineAckMessageName,
			baselineAck.data(), baselineAck.size()) &&
		!listener.sendToPeer(firstPeer.peerIdentity,
			CoopTacticalDeltaMessageName, delta.data(),
			MaximumCoopTacticalWireSize + 1),
		"targeted send rejects unknown identities, client-to-server names and oversized bytes");

	CHECK(first.peer->SendMessage(CoopTacticalIntentMessageName,
		intent.data(), intent.size(), first.events.server, false) &&
		PumpManyUntil(listener, {&first, &second}, [&] {
			return listener.pendingInboundCount() == 1;
		}), "stop-clear test leaves one authenticated inbound frame queued");
	listener.stop(20);
	mapped.fill(0xdd);
	CHECK(!listener.running() && listener.pendingInboundCount() == 0 &&
		listener.authenticatedPeerCount() == 0 &&
		!listener.authenticatedPeerForTransport(firstTransport, mapped) &&
		ingress.boundPeerCount() == 0 &&
		!listener.sendToPeer(firstPeer.peerIdentity,
			CoopTacticalIntentReceiptMessageName,
			receipt.data(), receipt.size()),
		"listener stop clears inbound bytes and every transport/identity mapping");
	DestroyClient(first);
	DestroyClient(second);
}

void TestTacticalQueueSaturationFailsClosed()
{
	SequentialTokenSource tokens;
	RejectingExecutionSink sink;
	FullEngineCoopIngress ingress(tokens, sink);
	FullEngineCoopAdmissionListener listener(ingress);
	const AuthorityConfiguration authority = Authority(0x4452);
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"tactical saturation admission session starts");
	FullEngineCoopAdmissionListenerConfiguration configuration =
		ListenerConfiguration(authority);
	configuration.maximumQueuedTacticalMessages = 2;
	CHECK(StartListenerOnLoopback(listener, configuration),
		"two-entry tactical queue listener starts");
	LiveClient client;
	CHECK(StartClient(client, configuration.endpoint.port),
		"tactical saturation client connects");
	CHECK(PumpManyUntil(listener, {&client}, [&] {
		return client.events.connected && client.hello.count == 1 &&
			client.campaignBootstrap.count == 1;
	}), "tactical saturation client receives hello");
	AdmissionResponse peer;
	CHECK(AdmitAndAcknowledge(listener, client, authority, {&client}, peer),
		"tactical saturation client authenticates");

	std::array<std::uint8_t, TacticalIntentHeaderWireSize> intent{};
	intent.fill(0x5a);
	CHECK(client.peer->SendMessage(CoopTacticalIntentMessageName,
		intent.data(), intent.size(), client.events.server, false) &&
		PumpManyUntil(listener, {&client}, [&] {
			return listener.pendingInboundCount() == 1;
		}), "first tactical frame occupies the bounded queue");
	CHECK(client.peer->SendMessage(CoopTacticalIntentMessageName,
		intent.data(), intent.size(), client.events.server, false) &&
		PumpManyUntil(listener, {&client}, [&] {
			return listener.pendingInboundCount() == 2;
		}), "second tactical frame reaches the configured queue ceiling");
	CHECK(client.peer->SendMessage(CoopTacticalIntentMessageName,
		intent.data(), intent.size(), client.events.server, false),
		"one frame beyond the tactical queue ceiling sends");
	CHECK(PumpManyUntil(listener, {&client}, [&] {
		return client.events.disconnected;
	}), "queue saturation closes the offending transport");
	CHECK(listener.pendingInboundCount() == 0 &&
		listener.authenticatedPeerCount() == 0 &&
		ingress.boundPeerCount() == 0 && ingress.admittedPeerCount() == 1 &&
		sink.calls == 0,
		"saturation clears that transport's stale queue while retaining only its reconnect credential");
	DestroyClient(client);
	listener.stop(0);
}

// A line that stood still for some seconds delivers all its acknowledgements at once.
void TestBurstAfterAStallKeepsTheTransport()
{
	SequentialTokenSource tokens;
	RejectingExecutionSink sink;
	FullEngineCoopIngress ingress(tokens, sink);
	FullEngineCoopAdmissionListener listener(ingress);
	const AuthorityConfiguration authority = Authority(0x4456);
	CHECK(ingress.beginAdmissionSession(authority) == FullEngineCoopStartResult::Success,
		"acknowledgement burst session starts");
	FullEngineCoopAdmissionListenerConfiguration configuration = ListenerConfiguration(authority);
	configuration.enableCampaignRequests = true;
	CHECK(StartListenerOnLoopback(listener, configuration), "acknowledgement burst listener starts");
	LiveClient client;
	CHECK(StartClient(client, configuration.endpoint.port) &&
		PumpManyUntil(listener, {&client}, [&] {
			return client.events.connected && client.hello.count == 1 && client.campaignBootstrap.count == 1;
		}), "acknowledgement burst client receives hello");
	AdmissionResponse peer;
	CHECK(AdmitAndAcknowledge(listener, client, authority, {&client}, peer),
		"acknowledgement burst client authenticates");

	std::array<std::uint8_t, CoopTacticalDeltaAckWireSize> acknowledgement{};
	std::array<std::uint8_t, TacticalIntentHeaderWireSize> intent{};
	intent.fill(0x5a);
	bool sent = true;
	const auto acknowledge = [&](std::uint8_t first, unsigned count) {
		for (unsigned index = 0; index < count; ++index)
		{
			acknowledgement.fill(static_cast<std::uint8_t>(first + index));
			sent = sent && client.peer->SendMessage(CoopTacticalDeltaAckMessageName,
				acknowledgement.data(), acknowledgement.size(), client.events.server, false);
		}
	};
	acknowledge(0, 150);
	sent = sent && client.peer->SendMessage(CoopTacticalIntentMessageName,
		intent.data(), intent.size(), client.events.server, false);
	acknowledge(50, 150);
	// The last frame tells that the listener has read everything before it.
	std::array<std::uint8_t, CoopTacticalBaselineAckWireSize> last{};
	last.fill(0x63);
	sent = sent && client.peer->SendMessage(CoopTacticalBaselineAckMessageName,
		last.data(), last.size(), client.events.server, false);
	CHECK(sent && PumpManyUntil(listener, {&client}, [&] {
		return listener.pendingInboundCount() == 4;
	}) && !client.events.disconnected && listener.authenticatedPeerCount() == 1,
		"three hundred acknowledgements at once do not cost the player the connection");
	FullEngineCoopTacticalInboundMessage queued;
	const auto next = [&](FullEngineCoopTacticalInboundKind kind, std::size_t size, std::uint8_t byte) {
		return listener.popInbound(queued) && queued.kind == kind && queued.size == size &&
			queued.peerIdentity == peer.peerIdentity && std::all_of(queued.bytes.begin(),
				queued.bytes.begin() + size, [byte](std::uint8_t value) { return value == byte; });
	};
	CHECK(next(FullEngineCoopTacticalInboundKind::DeltaAck, acknowledgement.size(), 149) &&
		next(FullEngineCoopTacticalInboundKind::Intent, intent.size(), 0x5a) &&
		next(FullEngineCoopTacticalInboundKind::DeltaAck, acknowledgement.size(), 199) &&
		next(FullEngineCoopTacticalInboundKind::BaselineAck, last.size(), 0x63) &&
		!listener.popInbound(queued),
		"the newest acknowledgement before and after an order stays, in that order");

	// The same for what the client asks for every tile under a moving mouse.
	std::array<std::uint8_t, CoopTacticalPreviewRequestWireSize> preview{};
	std::array<std::uint8_t, CoopCampaignTravelPreviewRequestWireSize> travel{};
	std::array<std::uint8_t, CoopCampaignTimeRequestWireSize> time{};
	time.fill(0x5b);
	const auto ask = [&](const char* name, auto& request) {
		for (unsigned index = 0; index < 150; ++index)
		{
			request.fill(static_cast<std::uint8_t>(index));
			sent = sent && client.peer->SendMessage(name, request.data(), request.size(), client.events.server, false);
		}
	};
	ask(CoopTacticalPreviewRequestMessageName, preview);
	sent = sent && client.peer->SendMessage(CoopCampaignTimeRequestMessageName,
		time.data(), time.size(), client.events.server, false);
	ask(CoopTacticalPreviewRequestMessageName, preview);
	ask(CoopCampaignTravelPreviewRequestMessageName, travel);
	sent = sent && client.peer->SendMessage(CoopTacticalBaselineAckMessageName,
		last.data(), last.size(), client.events.server, false);
	CHECK(sent && PumpManyUntil(listener, {&client}, [&] {
		return listener.pendingInboundCount() == 1;
	}) && !client.events.disconnected && listener.authenticatedPeerCount() == 1,
		"hundreds of questions at once do not cost the player the connection");
	FullEngineCoopCampaignInboundMessage question;
	const auto nextQuestion = [&](FullEngineCoopCampaignInboundKind kind, std::size_t size, std::uint8_t byte) {
		return listener.popCampaignInbound(question) && question.kind == kind && question.size == size &&
			question.peerIdentity == peer.peerIdentity && std::all_of(question.bytes.begin(),
				question.bytes.begin() + size, [byte](std::uint8_t value) { return value == byte; });
	};
	CHECK(nextQuestion(FullEngineCoopCampaignInboundKind::PreviewRequest, preview.size(), 149) &&
		nextQuestion(FullEngineCoopCampaignInboundKind::TimeRequest, time.size(), 0x5b) &&
		nextQuestion(FullEngineCoopCampaignInboundKind::PreviewRequest, preview.size(), 149) &&
		nextQuestion(FullEngineCoopCampaignInboundKind::TravelPreviewRequest, travel.size(), 149) &&
		!listener.popCampaignInbound(question),
		"the newest question of each kind stays, on its own side of an order");
	DestroyClient(client);
	listener.stop(0);
}

void TestTacticalQueueSaturationEvictsDominantProducer()
{
	SequentialTokenSource tokens;
	RejectingExecutionSink sink;
	FullEngineCoopIngress ingress(tokens, sink);
	FullEngineCoopAdmissionListener listener(ingress);
	const AuthorityConfiguration authority = Authority(0x4458);
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"cross-peer tactical saturation session starts");
	FullEngineCoopAdmissionListenerConfiguration configuration =
		ListenerConfiguration(authority);
	configuration.maximumConnections = 2;
	configuration.maximumQueuedTacticalMessages = 2;
	CHECK(StartListenerOnLoopback(listener, configuration),
		"cross-peer tactical saturation listener starts");

	LiveClient flooder;
	LiveClient healthy;
	CHECK(StartClient(flooder, configuration.endpoint.port) &&
		StartClient(healthy, configuration.endpoint.port),
		"cross-peer tactical clients connect");
	CHECK(PumpManyUntil(listener, {&flooder, &healthy}, [&] {
		return flooder.events.connected && healthy.events.connected &&
			flooder.hello.count == 1 && healthy.hello.count == 1 &&
			flooder.campaignBootstrap.count == 1 &&
			healthy.campaignBootstrap.count == 1;
	}), "cross-peer tactical clients receive server preludes");
	AdmissionResponse flooderPeer;
	AdmissionResponse healthyPeer;
	CHECK(AdmitAndAcknowledge(listener, flooder, authority,
		{&flooder, &healthy}, flooderPeer) &&
		AdmitAndAcknowledge(listener, healthy, authority,
			{&flooder, &healthy}, healthyPeer),
		"cross-peer tactical clients authenticate");
	TransportPeer healthyTransport;
	CHECK(listener.authenticatedTransportForPeer(
		healthyPeer.peerIdentity, healthyTransport),
		"healthy tactical peer has an authenticated transport");

	std::array<std::uint8_t, TacticalIntentHeaderWireSize> first{};
	std::array<std::uint8_t, CoopTacticalDeltaAckWireSize> second{};
	std::array<std::uint8_t, CoopTacticalBaselineAckWireSize> healthyMessage{};
	first.fill(0x41u);
	second.fill(0x52u);
	healthyMessage.fill(0x63u);
	CHECK(flooder.peer->SendMessage(CoopTacticalIntentMessageName,
			first.data(), first.size(), flooder.events.server, false) &&
		flooder.peer->SendMessage(CoopTacticalDeltaAckMessageName,
			second.data(), second.size(), flooder.events.server, false) &&
		PumpManyUntil(listener, {&flooder, &healthy}, [&] {
			return listener.pendingInboundCount() == 2;
		}), "one tactical producer fills the shared FIFO");
	CHECK(healthy.peer->SendMessage(CoopTacticalBaselineAckMessageName,
		healthyMessage.data(), healthyMessage.size(),
		healthy.events.server, false),
		"healthy tactical peer sends at the shared ceiling");
	CHECK(PumpManyUntil(listener, {&flooder, &healthy}, [&] {
		return flooder.events.disconnected &&
			listener.pendingInboundCount() == 1;
	}), "shared tactical pressure disconnects the dominant producer");
	CHECK(!healthy.events.disconnected &&
		listener.authenticatedPeerCount() == 1 &&
		ingress.boundPeerCount() == 1 && ingress.admittedPeerCount() == 2 &&
		listener.pendingCampaignInboundCount() == 0 && sink.calls == 0,
		"healthy tactical peer retains transport without executing callback work");
	FullEngineCoopTacticalInboundMessage queued;
	CHECK(listener.popInbound(queued) &&
		queued.kind == FullEngineCoopTacticalInboundKind::BaselineAck &&
		queued.peerIdentity == healthyPeer.peerIdentity &&
		queued.transport == healthyTransport &&
		queued.size == healthyMessage.size() &&
		std::equal(healthyMessage.begin(), healthyMessage.end(),
			queued.bytes.begin()) && !listener.popInbound(queued),
		"dominant eviction preserves the healthy tactical frame exactly");
	CHECK(healthy.peer->SendMessage(CoopTacticalDeltaAckMessageName,
			second.data(), second.size(), healthy.events.server, false) &&
		PumpManyUntil(listener, {&flooder, &healthy}, [&] {
			return listener.pendingInboundCount() == 1;
		}) && !healthy.events.disconnected,
		"healthy tactical peer continues after flooder eviction");

	DestroyClient(flooder);
	DestroyClient(healthy);
	listener.stop(0);
}

void TestTacticalQueueSaturationDoesNotChooseAnEqualVictim()
{
	SequentialTokenSource tokens;
	RejectingExecutionSink sink;
	FullEngineCoopIngress ingress(tokens, sink);
	FullEngineCoopAdmissionListener listener(ingress);
	const AuthorityConfiguration authority = Authority(0x4459);
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"equal-share tactical saturation session starts");
	FullEngineCoopAdmissionListenerConfiguration configuration =
		ListenerConfiguration(authority);
	configuration.maximumConnections = 2;
	configuration.maximumQueuedTacticalMessages = 2;
	CHECK(StartListenerOnLoopback(listener, configuration),
		"equal-share tactical saturation listener starts");

	LiveClient first;
	LiveClient second;
	CHECK(StartClient(first, configuration.endpoint.port) &&
		StartClient(second, configuration.endpoint.port),
		"equal-share tactical clients connect");
	CHECK(PumpManyUntil(listener, {&first, &second}, [&] {
		return first.events.connected && second.events.connected &&
			first.hello.count == 1 && second.hello.count == 1 &&
			first.campaignBootstrap.count == 1 &&
			second.campaignBootstrap.count == 1;
	}), "equal-share tactical clients receive server preludes");
	AdmissionResponse firstPeer;
	AdmissionResponse secondPeer;
	CHECK(AdmitAndAcknowledge(listener, first, authority,
		{&first, &second}, firstPeer) &&
		AdmitAndAcknowledge(listener, second, authority,
			{&first, &second}, secondPeer),
		"equal-share tactical clients authenticate");
	TransportPeer secondTransport;
	CHECK(listener.authenticatedTransportForPeer(
		secondPeer.peerIdentity, secondTransport),
		"second equal-share peer has an authenticated transport");

	std::array<std::uint8_t, TacticalIntentHeaderWireSize> firstMessage{};
	std::array<std::uint8_t, CoopTacticalBaselineAckWireSize> secondMessage{};
	firstMessage.fill(0x74u);
	secondMessage.fill(0x85u);
	CHECK(first.peer->SendMessage(CoopTacticalIntentMessageName,
			firstMessage.data(), firstMessage.size(), first.events.server,
			false) &&
		second.peer->SendMessage(CoopTacticalBaselineAckMessageName,
			secondMessage.data(), secondMessage.size(), second.events.server,
			false) &&
		PumpManyUntil(listener, {&first, &second}, [&] {
			return listener.pendingInboundCount() == 2;
		}), "equal tactical producers each occupy one FIFO slot");
	CHECK(first.peer->SendMessage(CoopTacticalIntentMessageName,
		firstMessage.data(), firstMessage.size(), first.events.server, false),
		"one equal producer sends at the shared ceiling");
	CHECK(PumpManyUntil(listener, {&first, &second}, [&] {
		return first.events.disconnected &&
			listener.pendingInboundCount() == 1;
	}), "equal ownership fails closed against the incoming producer");
	CHECK(!second.events.disconnected &&
		listener.authenticatedPeerCount() == 1 &&
		ingress.boundPeerCount() == 1,
		"equal ownership never selects the other producer as a victim");
	FullEngineCoopTacticalInboundMessage queued;
	CHECK(listener.popInbound(queued) &&
		queued.kind == FullEngineCoopTacticalInboundKind::BaselineAck &&
		queued.peerIdentity == secondPeer.peerIdentity &&
		queued.transport == secondTransport &&
		queued.size == secondMessage.size() &&
		std::equal(secondMessage.begin(), secondMessage.end(),
			queued.bytes.begin()) && !listener.popInbound(queued),
		"equal-share failure preserves the other producer's frame exactly");

	DestroyClient(first);
	DestroyClient(second);
	listener.stop(0);
}

void TestTacticalOutboundHighWaterFailsClosed()
{
	SequentialTokenSource tokens;
	RejectingExecutionSink sink;
	FullEngineCoopIngress ingress(tokens, sink);
	FullEngineCoopAdmissionListener listener(ingress);
	const AuthorityConfiguration authority = Authority(0x4453);
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"outbound high-water admission session starts");
	FullEngineCoopAdmissionListenerConfiguration configuration =
		ListenerConfiguration(authority);
	// A valid receipt plus its transport/name envelope cannot fit this bound,
	// making the fail-closed branch deterministic without depending on OS socket
	// buffer sizes.
	configuration.maximumPendingWriteBytesPerConnection =
		CoopTacticalIntentReceiptWireSize;
	CHECK(StartListenerOnLoopback(listener, configuration),
		"bounded-output listener starts");
	LiveClient client;
	CHECK(StartClient(client, configuration.endpoint.port),
		"bounded-output client connects");
	CHECK(PumpManyUntil(listener, {&client}, [&] {
		return client.events.connected && client.hello.count == 1 &&
			client.campaignBootstrap.count == 1;
	}), "bounded-output client receives hello");
	AdmissionResponse peer;
	CHECK(AdmitAndAcknowledge(listener, client, authority, {&client}, peer),
		"bounded-output client authenticates");

	CoopTacticalIntentReceiptBytes receipt{};
	receipt.fill(0x7c);
	CHECK(!listener.sendToPeer(peer.peerIdentity,
		CoopTacticalIntentReceiptMessageName,
		receipt.data(), receipt.size()),
		"an outbound frame beyond the configured byte high-water is refused");
	CHECK(listener.authenticatedPeerCount() == 0 &&
		ingress.boundPeerCount() == 0 && ingress.admittedPeerCount() == 1,
		"high-water refusal immediately clears authority transport binding");
	CHECK(PumpManyUntil(listener, {&client}, [&] {
		return client.events.disconnected;
	}), "high-water refusal closes the slow transport");
	DestroyClient(client);
	listener.stop(0);
}

void TestTemporaryOutboundHighWaterRetainsConnection()
{
	SequentialTokenSource tokens;
	RejectingExecutionSink sink;
	FullEngineCoopIngress ingress(tokens, sink);
	FullEngineCoopAdmissionListener listener(ingress);
	const AuthorityConfiguration authority = Authority(0x4454);
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"temporary-output admission session starts");
	std::vector<std::uint8_t> chunk(MaximumCoopCampaignSyncWireSize, 0x5a);
	const std::size_t frameBytes = 6 +
		std::strlen(CoopCampaignSyncChunkMessageName) + chunk.size();
	FullEngineCoopAdmissionListenerConfiguration configuration =
		ListenerConfiguration(authority);
	configuration.maximumPendingWriteBytesPerConnection = frameBytes * 2;
	CHECK(StartListenerOnLoopback(listener, configuration),
		"temporary-output listener starts");
	LiveClient client;
	CHECK(StartClient(client, configuration.endpoint.port),
		"temporary-output client connects");
	CHECK(PumpManyUntil(listener, {&client}, [&] {
		return client.events.connected && client.hello.count == 1 &&
			client.campaignBootstrap.count == 1;
	}), "temporary-output client receives hello");
	AdmissionResponse peer;
	CHECK(AdmitAndAcknowledge(listener, client, authority, {&client}, peer),
		"temporary-output client authenticates");
	TransportPeer originalTransport;
	CHECK(listener.authenticatedTransportForPeer(
		peer.peerIdentity, originalTransport),
		"temporary-output identity has an authenticated transport");

	// Stop pumping the receiver and fill the real SDL/kernel write path. Every
	// frame fits the configured bound by itself; refusal can therefore only be
	// temporary queue pressure, not an impossible message shape.
	bool backpressured = false;
	for (unsigned attempt = 0; attempt < 4096 && !backpressured; ++attempt)
	{
		backpressured = !listener.sendToPeer(peer.peerIdentity,
			CoopCampaignSyncChunkMessageName, chunk.data(), chunk.size());
	}
	CHECK(backpressured,
		"an unpumped receiver reaches temporary outbound backpressure");
	TransportPeer retainedTransport;
	CHECK(listener.authenticatedTransportForPeer(
			peer.peerIdentity, retainedTransport) &&
		retainedTransport == originalTransport &&
		listener.authenticatedPeerCount() == 1 &&
		ingress.boundPeerCount() == 1,
		"temporary outbound backpressure retains authenticated authority");

	listener.stop(0);
	DestroyClient(client);
}

void TestHelloPrecedesPresendRequest()
{
	SequentialTokenSource tokens;
	RejectingExecutionSink sink;
	FullEngineCoopIngress ingress(tokens, sink);
	FullEngineCoopAdmissionListener listener(ingress);
	const AuthorityConfiguration authority = Authority(0x4401);
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"presend test admission session starts");
	FullEngineCoopAdmissionListenerConfiguration configuration =
		ListenerConfiguration(authority);
	CHECK(StartListenerOnLoopback(listener, configuration),
		"presend test listener starts");
	LiveClient client;
	CHECK(StartClient(client, configuration.endpoint.port),
		"presend client starts connecting");
	const Uint64 connectStarted = SDL_GetTicks();
	while (!client.events.connected && SDL_GetTicks() - connectStarted < 5000)
	{
		// Deliberately do not poll the server. The completed TCP client can send
		// admission before the listener consumes its queued accept event.
		PumpClient(*client.peer, client.events);
		SDL_Delay(2);
	}
	CHECK(client.events.connected,
		"presend client connects before server application poll");
	std::vector<int> order;
	client.hello.order = &order;
	client.hello.orderValue = 1;
	client.campaignBootstrap.order = &order;
	client.campaignBootstrap.orderValue = 2;
	client.response.order = &order;
	client.response.orderValue = 3;
	const AdmissionRequestBytes request = FirstJoinBytes(authority);
	CHECK(client.peer->SendMessage(CoopAdmissionRequestMessageName,
		request.data(), request.size(), client.events.server, false),
		"client pre-sends admission before accept event handling");
	CHECK(PumpManyUntil(listener, {&client}, [&] {
		return client.response.count == 1;
	}), "pre-sent admission receives response");
	CHECK(order.size() == 3 && order[0] == 1 && order[1] == 2 &&
		order[2] == 3 && client.hello.count == 1 &&
		client.campaignBootstrap.count == 1 && client.response.count == 1,
		"pre-sent admission receives exactly hello then bootstrap then response");
	client.peer->Shutdown(20);
	(void)PumpManyUntil(listener, {&client}, [&] {
		return ingress.admittedPeerCount() == 0;
	});
	DestroyClient(client);
	listener.stop(0);
}

void TestReconnectDisplacesLiveTransport()
{
	SequentialTokenSource tokens;
	RejectingExecutionSink sink;
	FullEngineCoopIngress ingress(tokens, sink);
	FullEngineCoopAdmissionListener listener(ingress);
	const AuthorityConfiguration authority = Authority(0x4402);
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"reconnect displacement session starts");
	FullEngineCoopAdmissionListenerConfiguration configuration =
		ListenerConfiguration(authority);
	configuration.maximumConnections = 2;
	CHECK(StartListenerOnLoopback(listener, configuration),
		"two-socket reconnect listener starts");

	LiveClient first;
	CHECK(StartClient(first, configuration.endpoint.port),
		"first reconnect client connects");
	CHECK(PumpManyUntil(listener, {&first}, [&] {
		return first.events.connected && first.hello.count == 1 &&
			first.campaignBootstrap.count == 1;
	}), "first reconnect client receives hello");
	const AdmissionRequestBytes firstJoin = FirstJoinBytes(authority);
	CHECK(first.peer->SendMessage(CoopAdmissionRequestMessageName,
		firstJoin.data(), firstJoin.size(), first.events.server, false),
		"first reconnect client requests a seat");
	CHECK(PumpManyUntil(listener, {&first}, [&] {
		return first.response.count == 1;
	}), "first reconnect client is admitted");
	AdmissionResponse credential;
	CHECK(DecodeLatestResponse(first, credential) && credential.admitted(),
		"first reconnect credential decodes");
	CHECK(SendAck(first, credential), "first reconnect credential ACK sends");
	TransportPeer firstTransport;
	CHECK(PumpManyUntil(listener, {&first}, [&] {
		return listener.authenticatedTransportForPeer(
			credential.peerIdentity, firstTransport);
	}), "first ACK publishes the transport-derived peer mapping");
	std::array<std::uint8_t, TacticalIntentHeaderWireSize> staleIntent{};
	staleIntent.fill(0x6c);
	CHECK(first.peer->SendMessage(CoopTacticalIntentMessageName,
		staleIntent.data(), staleIntent.size(), first.events.server, false) &&
		PumpManyUntil(listener, {&first}, [&] {
			return listener.pendingInboundCount() == 1;
		}), "old reconnect transport leaves one tactical frame queued");

	LiveClient second;
	CHECK(StartClient(second, configuration.endpoint.port),
		"second reconnect client connects beside old transport");
	CHECK(PumpManyUntil(listener, {&first, &second}, [&] {
		return second.events.connected && second.hello.count == 1 &&
			second.campaignBootstrap.count == 1;
	}), "second reconnect client receives hello");
	const AdmissionRequestBytes reconnect = ReconnectBytes(authority, credential);
	CHECK(second.peer->SendMessage(CoopAdmissionRequestMessageName,
		reconnect.data(), reconnect.size(), second.events.server, false),
		"second transport presents reconnect credential");
	CHECK(PumpManyUntil(listener, {&first, &second}, [&] {
		return second.response.count == 1 && first.events.disconnected;
	}), "reconnect response closes and displaces the old live transport");
	AdmissionResponse elsewhere;
	CHECK(first.response.count == 2 && DecodeLatestResponse(first, elsewhere) &&
		elsewhere.rejectReason == AdmissionRejectReason::PlaysFromElsewhere &&
		elsewhere.peerIdentity == credential.peerIdentity && elsewhere.sessionEpoch == credential.sessionEpoch,
		"whoever loses the seat to another computer hears why before the connection ends");
	AdmissionResponse secondResponse;
	CHECK(DecodeLatestResponse(second, secondResponse) &&
		secondResponse.admitted() &&
		secondResponse.peerIdentity == credential.peerIdentity,
		"replacement transport retains the server peer identity");
	TransportPeer unchangedTransport{0xfeed};
	CHECK(listener.pendingInboundCount() == 0 &&
		listener.authenticatedPeerCount() == 0 &&
		!listener.authenticatedTransportForPeer(
			credential.peerIdentity, unchangedTransport) &&
		unchangedTransport == TransportPeer{0xfeed},
		"reconnect displacement clears stale bytes and withholds mapping until fresh ACK");
	CHECK(SendAck(second, secondResponse),
		"replacement transport ACKs its binding");
	TransportPeer secondTransport;
	CHECK(PumpManyUntil(listener, {&first, &second}, [&] {
		return listener.authenticatedTransportForPeer(
			credential.peerIdentity, secondTransport);
	}) && secondTransport != firstTransport,
		"fresh reconnect ACK replaces rather than aliases the old transport mapping");

	LiveClient third;
	CHECK(StartClient(third, configuration.endpoint.port),
		"third reconnect client connects after displaced socket closes");
	CHECK(PumpManyUntil(listener, {&second, &third}, [&] {
		return third.events.connected && third.hello.count == 1 &&
			third.campaignBootstrap.count == 1;
	}), "third reconnect client proves socket capacity was reclaimed");
	CHECK(third.peer->SendMessage(CoopAdmissionRequestMessageName,
		reconnect.data(), reconnect.size(), third.events.server, false),
		"third transport repeats reconnect");
	CHECK(PumpManyUntil(listener, {&second, &third}, [&] {
		return third.response.count == 1 && second.events.disconnected;
	}), "repeated reconnect displaces the immediately previous transport");
	AdmissionResponse thirdResponse;
	CHECK(DecodeLatestResponse(third, thirdResponse) &&
		thirdResponse.admitted() && listener.authenticatedPeerCount() == 0 &&
		SendAck(third, thirdResponse),
		"third replacement receives the credential but has no mapping before ACK");
	TransportPeer thirdTransport;
	CHECK(PumpManyUntil(listener, {&third}, [&] {
		return listener.authenticatedTransportForPeer(
			credential.peerIdentity, thirdTransport);
	}) && thirdTransport != secondTransport,
		"third replacement ACK installs one fresh transport mapping");
	CHECK(ingress.admittedPeerCount() == 1 &&
		ingress.boundPeerCount() == 1,
		"repeated reconnect retains one credential and one live binding");

	DestroyClient(first);
	DestroyClient(second);
	third.peer->Shutdown(20);
	(void)PumpManyUntil(listener, {&third}, [&] {
		return ingress.boundPeerCount() == 0;
	});
	DestroyClient(third);
	listener.stop(0);
}

// 7.3: a co-op folder copied to another computer brings its key along.
void TestCopiedPlayerKeyTakesNobodysPlace()
{
	SequentialTokenSource tokens;
	RejectingExecutionSink sink;
	FullEngineCoopIngress ingress(tokens, sink);
	FullEngineCoopAdmissionListener listener(ingress);
	const AuthorityConfiguration authority = Authority(0x4404);
	CHECK(ingress.beginAdmissionSession(authority) == FullEngineCoopStartResult::Success, "player-key session starts");
	FullEngineCoopAdmissionListenerConfiguration configuration = ListenerConfiguration(authority);
	configuration.maximumConnections = 2;
	CHECK(StartListenerOnLoopback(listener, configuration), "player-key listener starts");
	PlayerKey key{};
	key.fill(0x5a);
	const AdmissionRequestBytes join = FirstJoinBytes(authority, key);
	const auto ask = [&](LiveClient& client, std::vector<LiveClient*> others, AdmissionResponse& response) {
		CHECK(StartClient(client, configuration.endpoint.port), "a keyed client connects");
		others.push_back(&client);
		const auto pump = [&](auto done) { return PumpManyUntil(listener, others, done); };
		CHECK(pump([&] { return client.events.connected && client.hello.count == 1 &&
			client.campaignBootstrap.count == 1; }), "a keyed client receives hello");
		CHECK(client.peer->SendMessage(CoopAdmissionRequestMessageName, join.data(), join.size(),
			client.events.server, false) && pump([&] { return client.response.count == 1; }) &&
			DecodeLatestResponse(client, response), "a keyed client is answered");
	};

	LiveClient player, copy, back;
	AdmissionResponse seat, refused, again;
	ask(player, {}, seat);
	CHECK(seat.admitted() && seat.peerIdentity == PlayerIdentityForKey(key) && SendAck(player, seat) &&
		PumpManyUntil(listener, {&player}, [&] { return listener.authenticatedPeerCount() == 1; }),
		"the player is seated under the identity of their key");
	ask(copy, {&player}, refused);
	CHECK(refused.rejectReason == AdmissionRejectReason::PlayerAlreadyConnected && !player.events.disconnected &&
		listener.authenticatedPeerCount() == 1 && ingress.admittedPeerCount() == 1,
		"the copy is told why, and the player notices nothing");
	DestroyClient(copy);
	player.peer->Shutdown(20);
	CHECK(PumpManyUntil(listener, {&player}, [&] { return ingress.boundPeerCount() == 0; }) &&
		ingress.admittedPeerCount() == 1, "the player goes away and keeps the seat");
	DestroyClient(player);
	ask(back, {}, again);
	CHECK(again.admitted() && again.peerIdentity == seat.peerIdentity &&
		again.reconnectToken != seat.reconnectToken && SendAck(back, again) &&
		PumpManyUntil(listener, {&back}, [&] { return listener.authenticatedPeerCount() == 1; }) &&
		ingress.admittedPeerCount() == 1, "the same key gives the seat back without a credential");
	DestroyClient(back);
	listener.stop(0);
}

void TestHandshakeDeadlineAndRejectionBudget()
{
	{
		SequentialTokenSource tokens;
		RejectingExecutionSink sink;
		FullEngineCoopIngress ingress(tokens, sink);
		FullEngineCoopAdmissionListener listener(ingress);
		const AuthorityConfiguration authority = Authority(0x4403);
		CHECK(ingress.beginAdmissionSession(authority) ==
			FullEngineCoopStartResult::Success,
			"handshake deadline session starts");
		FullEngineCoopAdmissionListenerConfiguration configuration =
			ListenerConfiguration(authority);
		configuration.handshakeTimeoutMilliseconds = 500;
		configuration.timeoutMilliseconds = 120000;
		CHECK(StartListenerOnLoopback(listener, configuration),
			"handshake deadline listener starts");
		LiveClient client;
		CHECK(StartClient(client, configuration.endpoint.port),
			"deadline client connects");
		CHECK(PumpManyUntil(listener, {&client}, [&] {
			return client.events.connected && client.hello.count == 1 &&
				client.campaignBootstrap.count == 1;
		}), "deadline client receives hello");
		const AdmissionRequestBytes request = FirstJoinBytes(authority);
		CHECK(client.peer->SendMessage(CoopAdmissionRequestMessageName,
			request.data(), request.size(), client.events.server, false),
			"deadline client requests pending seat");
		CHECK(PumpManyUntil(listener, {&client}, [&] {
			return client.response.count == 1;
		}), "deadline client receives acceptance but sends no ACK");
		CHECK(ingress.admittedPeerCount() == 1,
			"unacknowledged accepted seat is pending");
		const std::uint8_t keepalive = 1;
		const Uint64 deadlineStarted = SDL_GetTicks();
		while (!client.events.disconnected &&
			SDL_GetTicks() - deadlineStarted < 1000)
		{
			(void)client.peer->SendMessage("coop.unregistered.keepalive",
				&keepalive, 1, client.events.server, false);
			listener.poll();
			PumpClient(*client.peer, client.events);
			SDL_Delay(5);
		}
		CHECK(client.events.disconnected && ingress.admittedPeerCount() == 0,
			"handshake deadline ignores liveness traffic, closes socket, and reclaims pending seat");
		DestroyClient(client);
		listener.stop(0);
	}

	{
		SequentialTokenSource tokens;
		RejectingExecutionSink sink;
		FullEngineCoopIngress ingress(tokens, sink);
		FullEngineCoopAdmissionListener listener(ingress);
		const AuthorityConfiguration authority = Authority(0x4404);
		CHECK(ingress.beginAdmissionSession(authority) ==
			FullEngineCoopStartResult::Success,
			"rejection budget session starts");
		FullEngineCoopAdmissionListenerConfiguration configuration =
			ListenerConfiguration(authority);
		configuration.maximumRejectedAdmissionMessages = 2;
		CHECK(StartListenerOnLoopback(listener, configuration),
			"rejection budget listener starts");
		LiveClient client;
		CHECK(StartClient(client, configuration.endpoint.port),
			"rejection budget client connects");
		CHECK(PumpManyUntil(listener, {&client}, [&] {
			return client.events.connected && client.hello.count == 1 &&
				client.campaignBootstrap.count == 1;
		}), "rejection budget client receives hello");
		const std::uint8_t malformed = 0xff;
		CHECK(client.peer->SendMessage(CoopAdmissionRequestMessageName,
			&malformed, 1, client.events.server, false),
			"first rejected request sends");
		CHECK(PumpManyUntil(listener, {&client}, [&] {
			return client.response.count == 1;
		}) && !client.events.disconnected,
			"first rejected request consumes budget without closing");
		CHECK(client.peer->SendMessage(CoopAdmissionRequestMessageName,
			&malformed, 1, client.events.server, false),
			"second rejected request sends");
		CHECK(PumpManyUntil(listener, {&client}, [&] {
			return client.events.disconnected;
		}), "rejection budget closes transport at its exact bound");
		CHECK(ingress.admittedPeerCount() == 0,
			"rejected unauthenticated transport retains no admission capacity");
		DestroyClient(client);
		listener.stop(0);
	}
}

void TestStopDefersAcrossActiveHandler()
{
	StopDuringIssueTokenSource tokens;
	RejectingExecutionSink sink;
	FullEngineCoopIngress ingress(tokens, sink);
	FullEngineCoopAdmissionListener listener(ingress);
	tokens.listener = &listener;
	const AuthorityConfiguration authority = Authority(0x4405);
	CHECK(ingress.beginAdmissionSession(authority) ==
		FullEngineCoopStartResult::Success,
		"deferred-stop admission session starts");
	FullEngineCoopAdmissionListenerConfiguration configuration =
		ListenerConfiguration(authority);
	CHECK(StartListenerOnLoopback(listener, configuration),
		"deferred-stop listener starts");
	LiveClient client;
	CHECK(StartClient(client, configuration.endpoint.port),
		"deferred-stop client connects");
	CHECK(PumpManyUntil(listener, {&client}, [&] {
		return client.events.connected && client.hello.count == 1 &&
			client.campaignBootstrap.count == 1;
	}), "deferred-stop client receives hello");
	const AdmissionRequestBytes request = FirstJoinBytes(authority);
	CHECK(client.peer->SendMessage(CoopAdmissionRequestMessageName,
		request.data(), request.size(), client.events.server, false),
		"request enters token source that stops listener reentrantly");
	CHECK(PumpManyUntil(listener, {&client}, [&] {
		return !listener.running();
	}), "listener defers transport destruction until active handler and poll unwind");
	CHECK(ingress.admittedPeerCount() == 0 &&
		ingress.boundPeerCount() == 0,
		"deferred stop reclaims the handler-created pending credential");
	CHECK(tokens.observed && tokens.beforeStop.running && tokens.beforeStop.connections == 1 &&
		tokens.beforeStop.pollDepth != 0 && tokens.beforeStop.handlerDepth != 0 &&
		!tokens.beforeStop.stopPending && !tokens.afterStop.running &&
		tokens.afterStop.connections == 1 && tokens.afterStop.stopPending &&
		tokens.afterStop.pollDepth == tokens.beforeStop.pollDepth &&
		tokens.afterStop.handlerDepth == tokens.beforeStop.handlerDepth &&
		SameListenerObservation(tokens.afterStop, tokens.repeatedAfterStop),
		"reentrant captures expose stopped admission with pending teardown before its live callback unwinds");
	const auto stopped = listener.observation();
	CHECK(!stopped.running && stopped.connections == 0 && stopped.authenticatedPeers == 0 &&
		stopped.tacticalInbound == 0 && stopped.campaignInbound == 0 &&
		stopped.pollDepth == 0 && stopped.handlerDepth == 0 && !stopped.stopPending &&
		SameListenerObservation(stopped, listener.observation()),
		"after explicit callback unwind, repeated captures retain the completed listener teardown");
	DestroyClient(client);
}
}

int main()
{
	SDL_Init(0);
	TestServerHelloCodec();
	TestAdmissionOnlyListener();
	TestLostAckCredentialAbandonRetry();
	TestUnauthenticatedTacticalTrafficFailsClosed();
	TestUnauthenticatedCampaignTrafficFailsClosed();
	TestUnauthenticatedCampaignTrafficFailsClosed(CoopCampaignTimeRequestMessageName,
		CoopCampaignTimeRequestWireSize);
	TestUnauthenticatedCampaignTrafficFailsClosed(CoopCampaignActionRequestMessageName,
		CoopCampaignActionRequestWireSize);
	TestUnauthenticatedCampaignTrafficFailsClosed(CoopCampaignHireRequestMessageName,
		CoopCampaignHireRequestWireSize);
	TestAuthenticatedCampaignQueueAndTargetedDelivery();
	for (const bool enabled : {false, true})
	{
		TestCampaignRequestValidation(CoopCampaignActionRequestMessageName, CoopCampaignActionRequestWireSize, enabled);
		TestCampaignRequestValidation(CoopCampaignHireRequestMessageName, CoopCampaignHireRequestWireSize, enabled);
		TestCampaignRequestValidation(CoopCampaignTimeRequestMessageName, CoopCampaignTimeRequestWireSize, enabled);
	}
	TestCampaignQueueSaturationFailsClosed();
	TestCampaignQueueSaturationEvictsDominantProducer();
	TestCampaignQueueSaturationDoesNotChooseAnEqualVictim();
	TestAuthenticatedTacticalQueueAndTargetedDelivery();
	TestTacticalQueueSaturationFailsClosed();
	TestBurstAfterAStallKeepsTheTransport();
	TestTacticalQueueSaturationEvictsDominantProducer();
	TestTacticalQueueSaturationDoesNotChooseAnEqualVictim();
	TestTemporaryOutboundHighWaterRetainsConnection();
	TestTacticalOutboundHighWaterFailsClosed();
	TestHelloPrecedesPresendRequest();
	TestReconnectDisplacesLiveTransport();
	TestCopiedPlayerKeyTakesNobodysPlace();
	TestHandshakeDeadlineAndRejectionBudget();
	TestStopDefersAcrossActiveHandler();
	SDL_Quit();
	if (failures != 0)
	{
		std::printf("%d full-engine admission listener test(s) failed\n", failures);
		return 1;
	}
	std::puts("all full-engine admission listener tests passed");
	return 0;
}
