#include "FullEngineCoopServerSession.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace CoopSession;

namespace
{
int failures = 0;

#define CHECK(condition, message) do { if (!(condition)) { ++failures; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, message); } } while (0)

PeerIdentity Identity(std::uint8_t seed)
{
	PeerIdentity identity{};
	for (std::size_t index = 0; index < identity.size(); ++index)
		identity[index] = static_cast<std::uint8_t>(seed + index);
	return identity;
}

TacticalActorSnapshot Actor(std::uint16_t slot)
{
	TacticalActorSnapshot actor;
	actor.id = TacticalEntityId{slot, 1};
	actor.team = 0;
	actor.profile = slot;
	actor.grid = 1000 + slot;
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

TacticalWorldSnapshot Snapshot(
	std::uint64_t generation,
	std::uint64_t turn,
	std::size_t actorCount = 2)
{
	std::vector<TacticalActorSnapshot> actors;
	for (std::size_t index = 0; index < actorCount; ++index)
		actors.push_back(Actor(static_cast<std::uint16_t>(index + 1)));
	TacticalWorldSnapshot snapshot;
	CHECK(TacticalWorldSnapshot::create(
		generation, TacticalWorldDimensions{160, 160},
		TacticalSectorSnapshot{9, 2, 0, true,
			TacticalMapAssetKey{{'A', '9', '.', 'D', 'A', 'T'}}},
		TacticalTurnSnapshot{true, true, 0, turn},
		std::move(actors), snapshot) == TacticalSnapshotCreateError::None,
		"session snapshot fixture is valid");
	return snapshot;
}

TacticalWorldDelta EmptyDelta(std::uint64_t generation)
{
	TacticalWorldDelta delta;
	delta.previousEpoch = generation;
	delta.currentEpoch = generation;
	return delta;
}

TacticalWorldDelta OversizedDelta(std::uint64_t generation)
{
	TacticalWorldDelta delta = EmptyDelta(generation);
	delta.events.reserve(MaximumCoopTacticalDeltaEvents);
	for (std::size_t index = 0;
		index < MaximumCoopTacticalDeltaEvents; ++index)
	{
		TacticalActorSnapshot actor = Actor(
			static_cast<std::uint16_t>(index));
		actor.id.incarnation = 1;
		delta.events.emplace_back(TacticalActorEnteredEvent{actor});
	}
	return delta;
}

CoopTacticalIntentReceipt Receipt(
	const PeerIdentity& peer,
	std::uint64_t command,
	std::uint64_t session,
	std::uint64_t generation,
	std::uint64_t revision,
	std::uint64_t turn)
{
	CoopTacticalIntentReceipt receipt;
	receipt.state.sessionEpoch = session;
	receipt.state.worldGeneration = generation;
	receipt.state.revision = revision;
	receipt.state.turnSerial = turn;
	receipt.peerIdentity = peer;
	receipt.commandId = command;
	receipt.nextExpectedCommandId = command + 1;
	receipt.authoritativeSequence = command - 1;
	receipt.simulationTick = 100 + command;
	receipt.status = CoopTacticalIntentReceiptStatus::Applied;
	receipt.reason = CoopTacticalIntentReceiptReason::None;
	return receipt;
}

struct SentMessage
{
	PeerIdentity peer{};
	CoopTacticalOutboundMessageKind kind =
		CoopTacticalOutboundMessageKind::Baseline;
	std::string name;
	std::vector<std::uint8_t> bytes;
};

class RecordingSink : public FullEngineCoopServerSessionWireSink
{
public:
	bool send(const PeerIdentity& peer,
		CoopTacticalOutboundMessageKind kind,
		const char* messageName,
		const std::uint8_t* bytes,
		std::size_t size) noexcept override
	{
		if (rejectNext)
		{
			rejectNext = false;
			return false;
		}
		if (peer == full) return false;
		try
		{
			messages.push_back(SentMessage{
				peer, kind, messageName,
				std::vector<std::uint8_t>(bytes, bytes + size)});
			return true;
		}
		catch (...)
		{
			return false;
		}
	}

	bool rejectNext = false;
	PeerIdentity full{};		// this player's connection takes nothing
	std::vector<SentMessage> messages;
};

CoopTacticalBaseline DecodeBaseline(const SentMessage& message)
{
	CoopTacticalBaseline baseline;
	CHECK(message.kind == CoopTacticalOutboundMessageKind::Baseline &&
		message.name == CoopTacticalBaselineMessageName,
		"captured message is a named baseline");
	CHECK(DecodeCoopTacticalBaseline(message.bytes, baseline) ==
		CoopTacticalCodecResult::Success,
		"captured baseline decodes");
	return baseline;
}

CoopTacticalDelta DecodeDelta(const SentMessage& message)
{
	CoopTacticalDelta delta;
	CHECK(message.kind == CoopTacticalOutboundMessageKind::Delta &&
		message.name == CoopTacticalDeltaMessageName,
		"captured message is a named delta");
	CHECK(DecodeCoopTacticalDelta(message.bytes, delta) ==
		CoopTacticalCodecResult::Success,
		"captured delta decodes");
	return delta;
}

CoopTacticalBaselineAckBytes BaselineAckBytes(
	const CoopTacticalBaseline& baseline,
	const PeerIdentity& peer)
{
	CoopTacticalBaselineAck acknowledgement;
	acknowledgement.state = baseline.state;
	acknowledgement.peerIdentity = peer;
	acknowledgement.baselineId = baseline.baselineId;
	acknowledgement.payloadChecksum = baseline.payloadChecksum;
	acknowledgement.nextExpectedCommandId =
		baseline.nextExpectedCommandId;
	CoopTacticalBaselineAckBytes bytes{};
	CHECK(EncodeCoopTacticalBaselineAck(acknowledgement, bytes) ==
		CoopTacticalCodecResult::Success, "test baseline ACK encodes");
	return bytes;
}

CoopTacticalDeltaAckBytes DeltaAckBytes(
	const CoopTacticalDelta& delta,
	const PeerIdentity& peer)
{
	CoopTacticalDeltaAck acknowledgement;
	acknowledgement.state = delta.state;
	acknowledgement.peerIdentity = peer;
	acknowledgement.deltaId = delta.deltaId;
	acknowledgement.payloadChecksum = delta.payloadChecksum;
	CoopTacticalDeltaAckBytes bytes{};
	CHECK(EncodeCoopTacticalDeltaAck(acknowledgement, bytes) ==
		CoopTacticalCodecResult::Success, "test delta ACK encodes");
	return bytes;
}

CoopTacticalResyncRequestBytes ResyncBytes(
	const CoopTacticalStateIdentity& state, std::uint64_t requestId,
	std::uint64_t baselineId, std::uint64_t deltaId,
	std::uint32_t checksum, CoopTacticalResyncReason reason)
{
	CoopTacticalResyncRequest request;
	request.acceptedState = state;
	request.requestId = requestId;
	request.acceptedBaselineId = baselineId;
	request.lastAppliedDeltaId = deltaId;
	request.lastPayloadChecksum = checksum;
	request.reason = reason;
	request.nextExpectedCommandId = UINT64_C(0xfedcba9876543210);
	CoopTacticalResyncRequestBytes bytes{};
	CHECK(EncodeCoopTacticalResyncRequest(request, bytes) ==
		CoopTacticalCodecResult::Success, "test resync request encodes");
	return bytes;
}

CoopTacticalBaseline MakePeerLive(
	FullEngineCoopServerSession& session,
	RecordingSink& sink,
	const PeerIdentity& peer,
	const TacticalWorldSnapshot& snapshot)
{
	CHECK(session.stageBaseline(peer, snapshot, 1) ==
		FullEngineCoopServerSessionResult::Success,
		"peer baseline stages");
	const std::size_t before = sink.messages.size();
	CHECK(session.flush(sink).messagesSent == 1,
		"peer baseline flushes");
	CoopTacticalBaseline baseline = DecodeBaseline(sink.messages[before]);
	const CoopTacticalBaselineAckBytes acknowledgement =
		BaselineAckBytes(baseline, peer);
	CHECK(session.acknowledgeBaseline(peer, acknowledgement.data(),
		acknowledgement.size()) == FullEngineCoopServerSessionResult::Success,
		"peer baseline ACK enables live phase");
	CHECK(session.peerPhase(peer) == CoopTacticalPeerPhase::Active,
		"peer is live after exact baseline ACK");
	return baseline;
}

bool SamePeerState(const CoopTacticalPeerReplicationState& left,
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

void TestConfigurationLifecycleAndAssignments()
{
	FullEngineCoopServerSessionConfiguration invalidConfiguration;
	invalidConfiguration.maximumDeltaHistory = 0;
	FullEngineCoopServerSession invalid(invalidConfiguration);
	CHECK(invalid.beginSession(1) ==
		FullEngineCoopServerSessionResult::InvalidConfiguration &&
		!invalid.active(), "invalid bounded configuration fails closed");

	FullEngineCoopServerSessionConfiguration configuration;
	configuration.maximumPeers = 2;
	FullEngineCoopServerSession session(configuration);
	CHECK(session.beginSession(0) ==
		FullEngineCoopServerSessionResult::InvalidContext,
		"zero session epoch is rejected");
	CHECK(session.beginSession(101) ==
		FullEngineCoopServerSessionResult::Success,
		"valid session begins");
	const PeerIdentity high = Identity(0x40);
	const PeerIdentity low = Identity(0x10);
	CHECK(session.connectPeer(high) ==
		FullEngineCoopServerSessionResult::Success &&
		session.connectPeer(low) ==
		FullEngineCoopServerSessionResult::Success,
		"peers connect in arbitrary order");
	CHECK(session.connectPeer(Identity(0x70)) ==
		FullEngineCoopServerSessionResult::PeerCapacityReached,
		"peer table is bounded");
	std::array<PeerIdentity, MaximumCoopTacticalSessionPeers> needs{};
	CHECK(session.peersNeedingBaseline(needs) == 2 && needs[0] == low &&
		needs[1] == high,
		"baseline work is exposed in deterministic identity order");

	CHECK(session.beginWorld(7, 1, 3) ==
		FullEngineCoopServerSessionResult::Success,
		"first tactical world begins");
	const std::array<CoopTacticalActorAssignment, 2> assignments{{
		{TacticalEntityId{1, 1}, high},
		{TacticalEntityId{2, 1}, low}}};
	const TacticalEntityId firstActor{1, 1};
	CHECK(session.replaceAssignments(assignments.data(), assignments.size()) ==
		FullEngineCoopServerSessionResult::Success &&
		session.assignmentCount() == 2 &&
		session.assignment(0)->actor == firstActor &&
		session.assignment(1)->peerIdentity == low,
		"strict actor-ordered assignments publish transactionally");
	auto malformed = assignments;
	std::swap(malformed[0], malformed[1]);
	CHECK(session.replaceAssignments(malformed.data(), malformed.size()) ==
		FullEngineCoopServerSessionResult::InvalidAssignment &&
		session.assignment(0)->actor == firstActor,
		"unordered assignment input is rejected without mutation");
	malformed = assignments;
	malformed[1].actor = malformed[0].actor;
	CHECK(session.replaceAssignments(malformed.data(), malformed.size()) ==
		FullEngineCoopServerSessionResult::InvalidAssignment,
		"duplicate actor ownership is rejected");
	malformed = assignments;
	malformed[1].peerIdentity = Identity(0x70);
	CHECK(session.replaceAssignments(malformed.data(), malformed.size()) ==
		FullEngineCoopServerSessionResult::InvalidAssignment,
		"assignment to an unretained peer is rejected");
	CHECK(session.beginWorld(7, 2, 4) ==
		FullEngineCoopServerSessionResult::StaleContext,
		"world generation cannot rewind or restart in place");
	CHECK(session.beginWorld(8, 2, 4) ==
		FullEngineCoopServerSessionResult::Success &&
		session.assignmentCount() == 0,
		"new world generation clears old actor ownership");
	session.endSession();
	CHECK(!session.active() && session.peerCount() == 0,
		"session teardown clears all retained identities");
}

void TestBaselineAckGatingAndCatchup()
{
	FullEngineCoopServerSessionConfiguration configuration;
	configuration.maximumInFlightDeltasPerPeer = 2;
	FullEngineCoopServerSession session(configuration);
	const PeerIdentity peer = Identity(0x20);
	CHECK(session.beginSession(201) ==
		FullEngineCoopServerSessionResult::Success &&
		session.connectPeer(peer) ==
		FullEngineCoopServerSessionResult::Success &&
		session.beginWorld(11, 20, 5) ==
		FullEngineCoopServerSessionResult::Success,
		"baseline gating fixture starts");
	const TacticalWorldSnapshot snapshot = Snapshot(11, 5);
	const CoopTacticalActorAssignment assignment{
		TacticalEntityId{1, 1}, peer};
	CHECK(session.replaceAssignments(&assignment, 1) ==
		FullEngineCoopServerSessionResult::Success,
		"server installs deterministic peer actor assignment");
	CHECK(session.stageBaseline(peer, snapshot, 7) ==
		FullEngineCoopServerSessionResult::Success,
		"baseline stages before deltas");
	RecordingSink sink;
	sink.rejectNext = true;
	const FullEngineCoopServerSessionFlushResult blocked = session.flush(sink);
	CHECK(blocked.backpressured && blocked.messagesSent == 0 &&
		session.peerPhase(peer) == CoopTacticalPeerPhase::AwaitingBaselineAck,
		"transport backpressure does not advance baseline state");
	CHECK(session.flush(sink).messagesSent == 1 && sink.messages.size() == 1,
		"baseline retries exactly after backpressure");
	const CoopTacticalBaseline baseline = DecodeBaseline(sink.messages[0]);
	CHECK(baseline.assignedActors ==
		std::vector<TacticalEntityId>({TacticalEntityId{1, 1}}) &&
		baseline.nextExpectedCommandId == 7,
		"baseline carries the exact peer assignment and command cursor before activation");

	CHECK(session.publishDelta(EmptyDelta(11), 21, 5) ==
		FullEngineCoopServerSessionResult::Success &&
		session.flush(sink).messagesSent == 0,
		"delta cannot pass an unacknowledged baseline");
	CoopTacticalBaselineAckBytes acknowledgement =
		BaselineAckBytes(baseline, peer);
	auto corruptAck = acknowledgement;
	corruptAck[72] ^= 1;
	CHECK(session.acknowledgeBaseline(peer, corruptAck.data(), corruptAck.size()) ==
		FullEngineCoopServerSessionResult::IntegrityMismatch,
		"baseline ACK must echo exact payload checksum");
	corruptAck = acknowledgement;
	corruptAck[65] ^= 1;
	CHECK(session.acknowledgeBaseline(peer, corruptAck.data(), corruptAck.size()) ==
		FullEngineCoopServerSessionResult::UnexpectedAcknowledgement,
		"baseline ACK must echo exact baseline ID");
	corruptAck = acknowledgement;
	corruptAck[48] ^= 1;
	CHECK(session.acknowledgeBaseline(peer, corruptAck.data(), corruptAck.size()) ==
		FullEngineCoopServerSessionResult::UnexpectedAcknowledgement,
		"baseline ACK must echo transport-resolved peer identity");
	corruptAck = acknowledgement;
	corruptAck[80] ^= 1;
	CHECK(session.acknowledgeBaseline(peer, corruptAck.data(),
		corruptAck.size()) ==
		FullEngineCoopServerSessionResult::UnexpectedAcknowledgement,
		"baseline ACK must echo the exact authoritative command cursor");
	CHECK(session.acknowledgeBaseline(peer, acknowledgement.data(),
		acknowledgement.size()) == FullEngineCoopServerSessionResult::Success,
		"exact delayed baseline ACK opens catch-up");
	CHECK(session.flush(sink).messagesSent == 1 && sink.messages.size() == 2,
		"retained post-baseline delta flushes after ACK");
	const CoopTacticalDelta delta = DecodeDelta(sink.messages[1]);
	CHECK(delta.baseRevision == 20 && delta.state.revision == 21,
		"catch-up delta carries exact revision edge");
	const CoopTacticalDeltaAckBytes deltaAck = DeltaAckBytes(delta, peer);
	auto wrongDeltaAck = deltaAck;
	wrongDeltaAck[64] += 1;
	CHECK(session.acknowledgeDelta(peer, wrongDeltaAck.data(),
		wrongDeltaAck.size()) ==
		FullEngineCoopServerSessionResult::UnexpectedAcknowledgement,
		"out-of-order delta ACK is rejected");
	wrongDeltaAck = deltaAck;
	wrongDeltaAck[72] ^= 1;
	CHECK(session.acknowledgeDelta(peer, wrongDeltaAck.data(),
		wrongDeltaAck.size()) ==
		FullEngineCoopServerSessionResult::IntegrityMismatch,
		"delta ACK must echo exact checksum");
	CHECK(session.acknowledgeDelta(peer, deltaAck.data(), deltaAck.size()) ==
		FullEngineCoopServerSessionResult::Success,
		"exact delta ACK advances peer window");
	CoopTacticalPeerReplicationState peerState;
	CHECK(session.peerState(peer, peerState) &&
		peerState.inFlightDeltas == 0,
		"delta ACK closes the in-flight slot");
}

void TestDeltaRingForcesResync()
{
	FullEngineCoopServerSessionConfiguration configuration;
	configuration.maximumDeltaHistory = 2;
	configuration.maximumInFlightDeltasPerPeer = 1;
	FullEngineCoopServerSession session(configuration);
	RecordingSink sink;
	const PeerIdentity peer = Identity(0x30);
	CHECK(session.beginSession(301) ==
		FullEngineCoopServerSessionResult::Success &&
		session.connectPeer(peer) ==
		FullEngineCoopServerSessionResult::Success &&
		session.beginWorld(15, 1, 1) ==
		FullEngineCoopServerSessionResult::Success,
		"delta eviction fixture starts");
	const CoopTacticalBaseline original =
		MakePeerLive(session, sink, peer, Snapshot(15, 1));
	const std::size_t deltaMessage = sink.messages.size();
	CHECK(session.publishDelta(EmptyDelta(15), 2, 1) ==
		FullEngineCoopServerSessionResult::Success &&
		session.flush(sink).messagesSent == 1,
		"first delta is sent and remains unacknowledged");
	CHECK(session.publishDelta(EmptyDelta(15), 3, 1) ==
		FullEngineCoopServerSessionResult::Success &&
		session.publishDelta(EmptyDelta(15), 4, 1) ==
		FullEngineCoopServerSessionResult::Success,
		"ring accepts later authoritative deltas");
	CHECK(session.deltaHistorySize() == 2 &&
		session.peerPhase(peer) == CoopTacticalPeerPhase::ResyncRequired,
		"evicting an unacknowledged delta forces resynchronization");
	const CoopTacticalDelta applied = DecodeDelta(sink.messages[deltaMessage]);
	const CoopTacticalDeltaAckBytes lateAck = DeltaAckBytes(applied, peer);
	std::array<PeerIdentity, MaximumCoopTacticalSessionPeers> needs{};
	CHECK(session.peersNeedingBaseline(needs) == 1 && needs[0] == peer,
		"resync peer is exposed for caller-owned baseline capture");

	CHECK(session.stageBaseline(peer, Snapshot(15, 1), 1) ==
		FullEngineCoopServerSessionResult::Success,
		"current baseline replaces lost delta history");
	const std::size_t before = sink.messages.size();
	CHECK(session.flush(sink).messagesSent == 1,
		"replacement baseline flushes");
	const CoopTacticalBaseline current = DecodeBaseline(sink.messages[before]);
	CHECK(current.state.revision == 4,
		"replacement baseline identifies current revision");
	CHECK(session.acknowledgeDelta(peer, lateAck.data(), lateAck.size()) ==
		FullEngineCoopServerSessionResult::Success &&
		session.peerPhase(peer) == CoopTacticalPeerPhase::AwaitingBaselineAck,
		"late exact ACK promotes its server-sent checkpoint without activating replacement B1");
	const CoopTacticalResyncRequestBytes rejected = ResyncBytes(
		applied.state, 1, original.baselineId, applied.deltaId,
		applied.payloadChecksum, CoopTacticalResyncReason::BaselineRejected);
	CHECK(session.requestResync(peer, rejected.data(), rejected.size()) ==
		FullEngineCoopServerSessionResult::Success &&
		session.peerPhase(peer) == CoopTacticalPeerPhase::ResyncRequired,
		"rejected replacement validates against the promoted late-ACK checkpoint");
	CHECK(session.stageBaseline(peer, Snapshot(15, 1), 1) ==
		FullEngineCoopServerSessionResult::Success &&
		session.flush(sink).messagesSent == 1,
		"newer precise request permits a fresh replacement baseline");
	const CoopTacticalBaseline recovery = DecodeBaseline(sink.messages.back());
	const CoopTacticalBaselineAckBytes recoveryAck =
		BaselineAckBytes(recovery, peer);
	CHECK(session.acknowledgeBaseline(peer, recoveryAck.data(), recoveryAck.size()) ==
		FullEngineCoopServerSessionResult::Success &&
		session.peerPhase(peer) == CoopTacticalPeerPhase::Active,
		"fresh replacement ACK completes recovery after delta eviction");
}

// A line with a long round trip that also stands still for a while: with 40 deltas
// a second, 200 of them wait for their acknowledgement. The player stays in step.
void TestSlowLineStaysInStep()
{
	const auto session = std::make_unique<FullEngineCoopServerSession>();
	RecordingSink sink;
	const PeerIdentity peer = Identity(0x34);
	CHECK(session->beginSession(331) == FullEngineCoopServerSessionResult::Success &&
		session->connectPeer(peer) == FullEngineCoopServerSessionResult::Success &&
		session->beginWorld(16, 1, 1) == FullEngineCoopServerSessionResult::Success,
		"slow line fixture starts");
	CHECK(session->stageBaseline(peer, Snapshot(16, 1), 1) == FullEngineCoopServerSessionResult::Success &&
		session->flush(sink).messagesSent == 1, "slow line baseline is on its way");
	const CoopTacticalBaseline baseline = DecodeBaseline(sink.messages.back());
	std::uint64_t revision = 1;
	const auto publish = [&](unsigned count) {
		bool published = true;
		for (unsigned index = 0; index < count; ++index)
		{
			published = published && session->publishDelta(EmptyDelta(16), ++revision, 1) ==
				FullEngineCoopServerSessionResult::Success;
			(void)session->flush(sink);
		}
		return published;
	};
	sink.messages.clear();
	CHECK(publish(200) && session->peerPhase(peer) == CoopTacticalPeerPhase::AwaitingBaselineAck,
		"a battle that moves on does not outrun the baseline of a slow player");
	const CoopTacticalBaselineAckBytes joined = BaselineAckBytes(baseline, peer);
	CHECK(session->acknowledgeBaseline(peer, joined.data(), joined.size()) ==
		FullEngineCoopServerSessionResult::Success &&
		session->peerPhase(peer) == CoopTacticalPeerPhase::Active,
		"the late baseline acknowledgement still counts");
	while (session->flush(sink).messagesSent != 0) {}
	CoopTacticalPeerReplicationState state;
	CHECK(session->peerState(peer, state) && state.inFlightDeltas == 200 && sink.messages.size() == 200,
		"everything published in the meantime follows at once");
	CHECK(publish(56) && session->peerState(peer, state) &&
		state.inFlightDeltas == MaximumCoopTacticalInFlightDeltas &&
		publish(1) && session->peerState(peer, state) &&
		state.inFlightDeltas == MaximumCoopTacticalInFlightDeltas,
		"the window has an end");
	const CoopTacticalDeltaAckBytes newest = DeltaAckBytes(DecodeDelta(sink.messages.back()), peer);
	CHECK(session->acknowledgeDelta(peer, newest.data(), newest.size()) ==
		FullEngineCoopServerSessionResult::Success &&
		session->flush(sink).messagesSent == 1 && session->peerState(peer, state) &&
		state.inFlightDeltas == 1 && state.phase == CoopTacticalPeerPhase::Active,
		"one acknowledgement of the newest clears the whole window");
	CHECK(publish(static_cast<unsigned>(MaximumCoopTacticalDeltaHistory) + 1) &&
		session->deltaHistorySize() == MaximumCoopTacticalDeltaHistory &&
		session->peerPhase(peer) == CoopTacticalPeerPhase::ResyncRequired,
		"a player who falls out of the history gets a baseline");
}

// A player whose connection takes nothing more does not hold up the other one.
void TestFullConnectionHoldsUpOnlyItsPlayer()
{
	const auto session = std::make_unique<FullEngineCoopServerSession>();
	RecordingSink sink;
	const PeerIdentity silent = Identity(0x21), playing = Identity(0x61);
	const std::array<CoopTacticalActorAssignment, 2> assignments{{{{1, 1}, silent}, {{2, 1}, playing}}};
	CHECK(session->beginSession(361) == FullEngineCoopServerSessionResult::Success &&
		session->connectPeer(silent) == FullEngineCoopServerSessionResult::Success &&
		session->connectPeer(playing) == FullEngineCoopServerSessionResult::Success &&
		session->beginWorld(18, 1, 1) == FullEngineCoopServerSessionResult::Success &&
		session->replaceAssignments(assignments.data(), assignments.size()) ==
			FullEngineCoopServerSessionResult::Success, "full connection fixture starts two players");
	const std::vector<CoopInventorySlotSummary> slots{{0, 991, 1, 85, CoopInventorySlotSupport::OrdinarySwappable}};
	const auto reaches = [&](std::size_t messages) {
		sink.messages.clear();
		const auto flushed = session->flush(sink);
		return flushed.result == FullEngineCoopServerSessionResult::Success && flushed.backpressured &&
			flushed.messagesSent == messages && sink.messages.size() == messages &&
			std::all_of(sink.messages.begin(), sink.messages.end(),
				[&](const SentMessage& message) { return message.peer == playing; });
	};
	sink.full = silent;
	CHECK(session->stageBaseline(silent, Snapshot(18, 1, 2), 1) == FullEngineCoopServerSessionResult::Success &&
		session->stageBaseline(playing, Snapshot(18, 1, 2), 1) == FullEngineCoopServerSessionResult::Success &&
		reaches(1), "the other player's battle still arrives");
	if (sink.messages.empty()) return;
	const auto ack = BaselineAckBytes(DecodeBaseline(sink.messages.front()), playing);
	CHECK(session->acknowledgeBaseline(playing, ack.data(), ack.size()) == FullEngineCoopServerSessionResult::Success,
		"the other player joins the battle");
	sink.full = {};
	sink.messages.clear();
	CHECK(session->flush(sink).messagesSent == 1, "the silent player's battle leaves later");
	if (sink.messages.empty()) return;
	const auto late = BaselineAckBytes(DecodeBaseline(sink.messages.front()), silent);
	CHECK(session->acknowledgeBaseline(silent, late.data(), late.size()) == FullEngineCoopServerSessionResult::Success,
		"the silent player joins the battle");
	sink.full = silent;
	CHECK(session->publishDelta(EmptyDelta(18), 2, 1) == FullEngineCoopServerSessionResult::Success &&
		reaches(1), "changes still arrive");
	sink.full = {};
	CHECK(session->flush(sink).messagesSent == 1, "the silent player's change leaves later");
	sink.full = silent;
	for (const auto& assignment : assignments)
		CHECK(session->stageInventory(assignment.peerIdentity, assignment.actor, 1, true, slots) ==
			FullEngineCoopServerSessionResult::Success, "both players' own things change");
	CHECK(reaches(1), "the other player's own things still arrive");
	sink.full = {};
	CHECK(session->flush(sink).messagesSent == 1, "the silent player's own things leave later");
	sink.full = silent;
	CHECK(session->recordReceipt(Receipt(silent, 1, 361, 18, 2, 1)) == FullEngineCoopServerSessionResult::Success &&
		session->recordReceipt(Receipt(playing, 1, 361, 18, 2, 1)) == FullEngineCoopServerSessionResult::Success &&
		reaches(1), "answers to orders still arrive");
}

// The window also has an end in bytes, and one delta larger than it still goes out.
void TestInFlightDeltaBytesAreBounded()
{
	std::size_t deltaBytes = 0;
	const auto check = [&deltaBytes](std::size_t limit, std::size_t expected) {
		FullEngineCoopServerSessionConfiguration configuration;
		configuration.maximumInFlightDeltaBytesPerPeer = limit;
		const auto session = std::make_unique<FullEngineCoopServerSession>(configuration);
		RecordingSink sink;
		const PeerIdentity peer = Identity(0x36);
		CHECK(session->beginSession(341) == FullEngineCoopServerSessionResult::Success &&
			session->connectPeer(peer) == FullEngineCoopServerSessionResult::Success &&
			session->beginWorld(16, 1, 1) == FullEngineCoopServerSessionResult::Success,
			"byte window fixture starts");
		MakePeerLive(*session, sink, peer, Snapshot(16, 1));
		sink.messages.clear();
		for (std::uint64_t revision = 2; revision <= 4; ++revision)
			CHECK(session->publishDelta(EmptyDelta(16), revision, 1) ==
				FullEngineCoopServerSessionResult::Success, "byte window delta publishes");
		CHECK(session->flush(sink).messagesSent == expected && session->flush(sink).messagesSent == 0,
			"the window stops at its bytes");
		if (sink.messages.empty()) return;
		deltaBytes = sink.messages.front().bytes.size();
		const CoopTacticalDeltaAckBytes ack = DeltaAckBytes(DecodeDelta(sink.messages.back()), peer);
		CHECK(session->acknowledgeDelta(peer, ack.data(), ack.size()) ==
			FullEngineCoopServerSessionResult::Success && session->flush(sink).messagesSent == 1,
			"an acknowledgement makes room again");
	};
	check(1, 1);
	check(2 * deltaBytes, 2);
}

void TestCumulativeDeltaAckAndReceiptOrdering()
{
	FullEngineCoopServerSessionConfiguration configuration;
	configuration.maximumInFlightDeltasPerPeer = 4;
	FullEngineCoopServerSession session(configuration);
	RecordingSink sink;
	const PeerIdentity peer = Identity(0x38);
	CHECK(session.beginSession(351) ==
		FullEngineCoopServerSessionResult::Success &&
		session.connectPeer(peer) ==
		FullEngineCoopServerSessionResult::Success &&
		session.beginWorld(17, 1, 1) ==
		FullEngineCoopServerSessionResult::Success,
		"cumulative ACK fixture starts");
	MakePeerLive(session, sink, peer, Snapshot(17, 1));
	sink.messages.clear();
	for (std::uint64_t revision = 2; revision <= 4; ++revision)
		CHECK(session.publishDelta(EmptyDelta(17), revision, 1) ==
			FullEngineCoopServerSessionResult::Success,
			"ordered delta publishes for cumulative ACK");
	CHECK(session.flush(sink).messagesSent == 3 && sink.messages.size() == 3,
		"all deltas enter the bounded in-flight window");
	const CoopTacticalDelta first = DecodeDelta(sink.messages[0]);
	const CoopTacticalDelta last = DecodeDelta(sink.messages[2]);
	const CoopTacticalDeltaAckBytes cumulative = DeltaAckBytes(last, peer);
	CHECK(session.acknowledgeDelta(peer, cumulative.data(), cumulative.size()) ==
		FullEngineCoopServerSessionResult::Success,
		"latest exact ACK cumulatively confirms its sent prefix");
	CoopTacticalPeerReplicationState state;
	CHECK(session.peerState(peer, state) && state.inFlightDeltas == 0 &&
		state.lastAcknowledgedDeltaId == last.deltaId &&
		state.lastAcknowledgedRevision == 4,
		"cumulative ACK closes every earlier in-flight delta");
	CHECK(session.acknowledgeDelta(peer, cumulative.data(), cumulative.size()) ==
		FullEngineCoopServerSessionResult::Success,
		"exact duplicate cumulative ACK is idempotent");
	CHECK(session.publishDelta(EmptyDelta(17), 5, 1) ==
		FullEngineCoopServerSessionResult::Success,
		"outcome revision delta publishes");
	CHECK(session.recordReceipt(Receipt(peer, 7, 351, 17, 5, 1)) ==
		FullEngineCoopServerSessionResult::Success,
		"terminal outcome is retained for its resulting revision");
	sink.messages.clear();
	CHECK(session.flush(sink).messagesSent == 2 &&
		sink.messages.size() == 2 &&
		sink.messages[0].kind == CoopTacticalOutboundMessageKind::Delta &&
		sink.messages[1].kind ==
			CoopTacticalOutboundMessageKind::IntentReceipt,
		"state delta is always queued before its terminal receipt");
	const CoopTacticalDeltaAckBytes stale = DeltaAckBytes(first, peer);
	CHECK(session.acknowledgeDelta(peer, stale.data(), stale.size()) ==
		FullEngineCoopServerSessionResult::Success,
		"older exact sent ACK remains harmless with a newer delta in flight");
	CHECK(session.peerState(peer, state) && state.inFlightDeltas == 1 &&
		state.lastAcknowledgedDeltaId == last.deltaId &&
		state.lastAcknowledgedRevision == 4,
		"older exact sent ACK cannot rewind or consume the newer in-flight delta");
}

void TestReceiptReplayAndCapacity()
{
	FullEngineCoopServerSessionConfiguration configuration;
	configuration.maximumReceiptHistoryPerPeer = 2;
	FullEngineCoopServerSession session(configuration);
	RecordingSink sink;
	const PeerIdentity peer = Identity(0x50);
	CHECK(session.beginSession(401) ==
		FullEngineCoopServerSessionResult::Success &&
		session.connectPeer(peer) ==
		FullEngineCoopServerSessionResult::Success &&
		session.beginWorld(21, 9, 2) ==
		FullEngineCoopServerSessionResult::Success,
		"receipt fixture starts");
	MakePeerLive(session, sink, peer, Snapshot(21, 2));
	sink.messages.clear();
	const CoopTacticalIntentReceipt first =
		Receipt(peer, 1, 401, 21, 9, 2);
	const CoopTacticalIntentReceipt second =
		Receipt(peer, 2, 401, 21, 9, 2);
	const CoopTacticalIntentReceipt third =
		Receipt(peer, 3, 401, 21, 9, 2);
	CoopTacticalIntentReceipt queuedFirst = first;
	queuedFirst.status = CoopTacticalIntentReceiptStatus::Queued;
	CHECK(session.recordReceipt(queuedFirst) ==
		FullEngineCoopServerSessionResult::Success &&
		session.recordReceipt(first) ==
		FullEngineCoopServerSessionResult::Success &&
		session.recordReceipt(second) ==
		FullEngineCoopServerSessionResult::Success,
		"queued receipt advances once to its terminal replay record");
	CHECK(session.recordReceipt(third) ==
		FullEngineCoopServerSessionResult::ReceiptCapacityReached,
		"pending receipt is never silently evicted");
	CHECK(session.flush(sink).messagesSent == 2 && sink.messages.size() == 2,
		"pending receipts flush in record order");
	CoopTacticalIntentReceipt decodedFirst;
	CHECK(sink.messages[0].kind ==
		CoopTacticalOutboundMessageKind::IntentReceipt &&
		sink.messages[0].name == CoopTacticalIntentReceiptMessageName &&
		DecodeCoopTacticalIntentReceipt(sink.messages[0].bytes.data(),
			sink.messages[0].bytes.size(), decodedFirst) ==
			CoopTacticalCodecResult::Success &&
		decodedFirst.commandId == 1,
		"first flushed receipt is exact and decodable");
	CHECK(session.recordReceipt(third) ==
		FullEngineCoopServerSessionResult::Success,
		"delivered oldest receipt may be deterministically evicted");
	CoopTacticalIntentReceipt conflict = second;
	conflict.simulationTick++;
	CHECK(session.recordReceipt(conflict) ==
		FullEngineCoopServerSessionResult::ConflictingReceipt,
		"same command cannot acquire a different terminal receipt");
	CHECK(session.replayReceipt(peer, 2) ==
		FullEngineCoopServerSessionResult::Success,
		"retained command receipt can be explicitly replayed");
	sink.messages.clear();
	CHECK(session.flush(sink).messagesSent == 2,
		"explicit replay and newly queued receipt both flush");
	CHECK(session.replayReceipt(peer, 1) ==
		FullEngineCoopServerSessionResult::NotFound,
		"evicted receipt cannot be ambiguously reconstructed");

	CHECK(session.disconnectPeer(peer) ==
		FullEngineCoopServerSessionResult::Success &&
		session.connectPeer(peer) ==
		FullEngineCoopServerSessionResult::Success &&
		session.peerPhase(peer) == CoopTacticalPeerPhase::NeedsBaseline,
		"reconnect retains identity but requires a fresh baseline");
	CHECK(session.replayReceipt(peer, 2) ==
		FullEngineCoopServerSessionResult::Success,
		"receipt history survives transport reconnect");
}

void TestCommittedPeerRetirementFreesCapacityExactly()
{
	FullEngineCoopServerSessionConfiguration configuration;
	configuration.maximumPeers = MaximumCoopTacticalSessionPeers;
	FullEngineCoopServerSession session(configuration);
	CHECK(session.beginSession(451) ==
			FullEngineCoopServerSessionResult::Success &&
		session.beginWorld(25, 9, 2) ==
			FullEngineCoopServerSessionResult::Success,
		"peer retirement replication fixture starts");
	std::array<PeerIdentity, MaximumCoopTacticalSessionPeers> peers{};
	std::array<CoopTacticalActorAssignment,
		MaximumCoopTacticalSessionPeers> assignments{};
	for (std::size_t index = 0; index < peers.size(); ++index)
	{
		peers[index] = Identity(static_cast<std::uint8_t>(0x70 + index * 0x10));
		assignments[index] = CoopTacticalActorAssignment{
			TacticalEntityId{static_cast<std::uint16_t>(index + 1), 1},
			peers[index]};
		CHECK(session.connectPeer(peers[index]) ==
			FullEngineCoopServerSessionResult::Success,
			"all four fixed replication records connect");
	}
	CHECK(session.replaceAssignments(assignments.data(), assignments.size()) ==
		FullEngineCoopServerSessionResult::Success,
		"retirement fixture publishes sorted assignments for every peer");
	const TacticalWorldSnapshot snapshot = Snapshot(25, 2, peers.size());
	for (std::size_t index = 0; index < peers.size(); ++index)
		CHECK(session.stageBaseline(peers[index], snapshot, 11 + index) ==
			FullEngineCoopServerSessionResult::Success,
			"each peer retains a distinct pending baseline cursor");
	CHECK(session.recordReceipt(Receipt(peers[2], 7, 451, 25, 9, 2)) ==
		FullEngineCoopServerSessionResult::Success,
		"survivor retains an unsent terminal receipt obligation");

	std::array<CoopTacticalPeerReplicationState,
		MaximumCoopTacticalSessionPeers> before{};
	for (std::size_t index = 1; index < peers.size(); ++index)
		CHECK(session.peerState(peers[index], before[index]),
			"survivor replication state is captured before compaction");
	CHECK(session.retirePeer(peers[0]) ==
		FullEngineCoopServerSessionResult::InvalidContext,
		"a connected record cannot be retired");
	CHECK(session.disconnectPeer(peers[0]) ==
			FullEngineCoopServerSessionResult::Success &&
		session.retirePeer(peers[0]) ==
			FullEngineCoopServerSessionResult::Success,
		"offline peer compacts only at the explicit committed boundary");
	CoopTacticalPeerReplicationState absent;
	CHECK(session.peerCount() == peers.size() - 1 &&
		!session.peerState(peers[0], absent) &&
		session.assignmentCount() == peers.size() - 1,
		"retired record and only its actor assignment are absent");
	for (std::size_t index = 1; index < peers.size(); ++index)
	{
		CoopTacticalPeerReplicationState after;
		CHECK(session.peerState(peers[index], after) &&
			SamePeerState(before[index], after),
			"stable compaction preserves every survivor cursor and receipt count exactly");
	}
	CHECK(session.replayReceipt(peers[2], 7) ==
		FullEngineCoopServerSessionResult::Success,
		"survivor retained receipt bytes remain replayable after compaction");

	const PeerIdentity replacement = Identity(0xc5);
	CHECK(session.connectPeer(replacement) ==
			FullEngineCoopServerSessionResult::Success &&
		session.peerCount() == peers.size() &&
		session.peerPhase(replacement) == CoopTacticalPeerPhase::NeedsBaseline &&
		session.stageBaseline(replacement, snapshot, 1) ==
			FullEngineCoopServerSessionResult::Success,
		"a distinct fifth identity reuses the slot and receives a fresh baseline cursor");
	CoopTacticalPeerReplicationState replacementState;
	CHECK(session.peerState(replacement, replacementState) &&
		replacementState.baselineNextExpectedCommandId == 1 &&
		replacementState.retainedReceipts == 0,
		"replacement starts with no retired history or inherited command cursor");
}

class ReentrantSink final : public FullEngineCoopServerSessionWireSink
{
public:
	explicit ReentrantSink(FullEngineCoopServerSession& session,
		PeerIdentity peer) : session_(session), peer_(peer) {}

	bool send(const PeerIdentity&,
		CoopTacticalOutboundMessageKind,
		const char*, const std::uint8_t*, std::size_t) noexcept override
	{
		flushObserved = session_.pendingObservation().flushInProgress;
		reentrantResult = session_.disconnectPeer(peer_);
		return true;
	}

	bool flushObserved = false;
	FullEngineCoopServerSessionResult reentrantResult =
		FullEngineCoopServerSessionResult::Success;

private:
	FullEngineCoopServerSession& session_;
	PeerIdentity peer_{};
};

void TestFlushReentrancyGuardAndSequenceExhaustion()
{
	FullEngineCoopServerSessionConfiguration configuration;
	configuration.maximumBaselineId = 1;
	configuration.maximumDeltaId = 1;
	FullEngineCoopServerSession session(configuration);
	const PeerIdentity peer = Identity(0x60);
	CHECK(session.beginSession(501) ==
		FullEngineCoopServerSessionResult::Success &&
		session.connectPeer(peer) ==
		FullEngineCoopServerSessionResult::Success &&
		session.beginWorld(31, 1, 1) ==
		FullEngineCoopServerSessionResult::Success &&
		session.stageBaseline(peer, Snapshot(31, 1), 0) ==
		FullEngineCoopServerSessionResult::Success,
		"reentrancy fixture stages its only baseline ID");
	ReentrantSink sink(session, peer);
	CHECK(session.flush(sink).messagesSent == 1 &&
		sink.reentrantResult == FullEngineCoopServerSessionResult::Busy && sink.flushObserved &&
		!session.pendingObservation().flushInProgress &&
		session.peerPhase(peer) == CoopTacticalPeerPhase::AwaitingBaselineAck,
		"wire callback cannot re-enter session mutation");
	CHECK(session.stageBaseline(peer, Snapshot(31, 1), 0) ==
		FullEngineCoopServerSessionResult::SequenceExhausted,
		"baseline identity never wraps");
	CHECK(session.publishDelta(EmptyDelta(31), 2, 1) ==
		FullEngineCoopServerSessionResult::Success &&
		session.publishDelta(EmptyDelta(31), 3, 1) ==
		FullEngineCoopServerSessionResult::SequenceExhausted,
		"delta identity never wraps");
}

void TestDeltaTurnIdentity()
{
	FullEngineCoopServerSession session;
	CHECK(session.beginSession(601) ==
		FullEngineCoopServerSessionResult::Success &&
		session.beginWorld(41, 1, 10) ==
		FullEngineCoopServerSessionResult::Success,
		"turn identity fixture starts");
	CHECK(session.publishDelta(EmptyDelta(41), 2, 11) ==
		FullEngineCoopServerSessionResult::InvalidContext,
		"turn serial cannot advance without its authoritative turn event");
	TacticalWorldDelta turnDelta = EmptyDelta(41);
	turnDelta.events.push_back(TacticalTurnChangedEvent{
		TacticalTurnSnapshot{true, true, 0, 10},
		TacticalTurnSnapshot{true, true, 1, 11}});
	CHECK(session.publishDelta(turnDelta, 2, 11) ==
		FullEngineCoopServerSessionResult::Success &&
		session.turnSerial() == 11,
		"matching turn edge advances revision and turn atomically");
	turnDelta.events[0] = TacticalTurnChangedEvent{
		TacticalTurnSnapshot{true, true, 1, 10},
		TacticalTurnSnapshot{true, true, 0, 12}};
	CHECK(session.publishDelta(turnDelta, 3, 12) ==
		FullEngineCoopServerSessionResult::InvalidContext,
		"turn event cannot skip its exact previous serial");
}

void TestAuthenticatedResyncPreservesAuthorityState()
{
	FullEngineCoopServerSessionConfiguration configuration;
	FullEngineCoopServerSession session(configuration);
	const PeerIdentity peer = Identity(0x64);
	CHECK(session.beginSession(801) == FullEngineCoopServerSessionResult::Success &&
		session.connectPeer(peer) == FullEngineCoopServerSessionResult::Success &&
		session.beginWorld(71, 4, 9) == FullEngineCoopServerSessionResult::Success,
		"resync fixture starts");
	const CoopTacticalActorAssignment assignment{TacticalEntityId{1, 1}, peer};
	CHECK(session.replaceAssignments(&assignment, 1) ==
		FullEngineCoopServerSessionResult::Success, "resync fixture assigns actor");
	RecordingSink sink;
	CHECK(session.stageBaseline(peer, Snapshot(71, 9), 1) ==
		FullEngineCoopServerSessionResult::Success, "resync baseline stages");
	CHECK(session.flush(sink).messagesSent == 1, "resync baseline flushes");
	if (sink.messages.empty()) return;
	const CoopTacticalBaseline baseline = DecodeBaseline(sink.messages.back());
	const CoopTacticalBaselineAckBytes baselineAck = BaselineAckBytes(baseline, peer);
	CHECK(session.acknowledgeBaseline(peer, baselineAck.data(), baselineAck.size()) ==
		FullEngineCoopServerSessionResult::Success, "resync baseline is active");
	for (std::uint64_t commandId = 1; commandId <= 32; ++commandId)
		CHECK(session.recordReceipt(Receipt(
			peer, commandId, 801, 71, 4, 9)) ==
			FullEngineCoopServerSessionResult::Success,
			"resync fixture fills authoritative receipt history");
	CHECK(session.flush(sink).messagesSent == 32,
		"resync fixture sends maximum receipt history before retaining it");
	const CoopTacticalResyncRequestBytes request = ResyncBytes(
		baseline.state, 1, baseline.baselineId, 0, baseline.payloadChecksum,
		CoopTacticalResyncReason::ReplicaRejected);
	CoopTacticalPeerReplicationState resyncState;
	CHECK(session.requestResync(peer, request.data(), request.size()) ==
		FullEngineCoopServerSessionResult::Success &&
		session.peerPhase(peer) == CoopTacticalPeerPhase::ResyncRequired &&
		session.assignmentCount() == 1 && session.assignment(0)->actor == assignment.actor &&
		session.peerState(peer, resyncState) && resyncState.retainedReceipts == 32 &&
		resyncState.pendingReceipts == 0,
		"exact-cursor resync preserves maximum history without replaying it");
	CHECK(session.requestResync(peer, request.data(), request.size()) ==
		FullEngineCoopServerSessionResult::Success,
		"exact resync duplicate is idempotent after replication reset");
	auto conflicting = request;
	conflicting[80] ^= 1;
	CHECK(session.requestResync(peer, conflicting.data(), conflicting.size()) !=
		FullEngineCoopServerSessionResult::Success,
		"same resync request ID with different bytes is rejected");
	CHECK(session.stageBaseline(peer, Snapshot(71, 9), 23) ==
		FullEngineCoopServerSessionResult::Success,
		"next safe frame may stage a fresh baseline on the same connection");
	const FullEngineCoopServerSessionFlushResult replacementFlush = session.flush(sink);
	CHECK(replacementFlush.messagesSent == 1, "replacement baseline sends");
	if (replacementFlush.messagesSent != 1) return;
	const CoopTacticalBaseline replacement = DecodeBaseline(sink.messages.back());
	const CoopTacticalResyncRequestBytes rejected = ResyncBytes(
		baseline.state, 2, baseline.baselineId, 0,
		baseline.payloadChecksum, CoopTacticalResyncReason::BaselineRejected);
	CHECK(session.requestResync(peer, rejected.data(), rejected.size()) ==
		FullEngineCoopServerSessionResult::Success &&
		session.peerPhase(peer) == CoopTacticalPeerPhase::ResyncRequired,
		"newer rejected-baseline request rotates the awaiting baseline");
	CHECK(session.stageBaseline(peer, Snapshot(71, 9), 23) ==
		FullEngineCoopServerSessionResult::Success,
		"state-mismatch retry stages another replacement baseline");
	const CoopTacticalResyncRequestBytes stateMismatch = ResyncBytes(
		baseline.state, 3, baseline.baselineId, 0, baseline.payloadChecksum,
		CoopTacticalResyncReason::StateMismatch);
	CHECK(session.requestResync(peer, stateMismatch.data(), stateMismatch.size()) ==
		FullEngineCoopServerSessionResult::Success,
		"state-mismatch retry validates the retained committed checkpoint");
	CHECK(session.stageBaseline(peer, Snapshot(71, 9), 23) ==
		FullEngineCoopServerSessionResult::Success,
		"invalid-envelope retry stages another replacement baseline");
	const CoopTacticalResyncRequestBytes invalidEnvelope = ResyncBytes(
		baseline.state, 4, baseline.baselineId, 0, baseline.payloadChecksum,
		CoopTacticalResyncReason::InvalidEnvelope);
	CHECK(session.requestResync(peer, invalidEnvelope.data(), invalidEnvelope.size()) ==
		FullEngineCoopServerSessionResult::Success,
		"invalid-envelope retry validates the retained committed checkpoint");
}

void TestEqualRevisionLateBaselineAckCannotRegressLineage()
{
	FullEngineCoopServerSession session;
	const PeerIdentity peer = Identity(0x72);
	CHECK(session.beginSession(901) == FullEngineCoopServerSessionResult::Success &&
		session.connectPeer(peer) == FullEngineCoopServerSessionResult::Success &&
		session.beginWorld(81, 7, 3) == FullEngineCoopServerSessionResult::Success,
		"equal-revision late ACK fixture starts");
	const CoopTacticalActorAssignment firstAssignment{
		TacticalEntityId{1, 1}, peer};
	const CoopTacticalActorAssignment secondAssignment{
		TacticalEntityId{2, 1}, peer};
	RecordingSink sink;
	CHECK(session.replaceAssignments(&firstAssignment, 1) ==
		FullEngineCoopServerSessionResult::Success &&
		session.stageBaseline(peer, Snapshot(81, 3), 1) ==
		FullEngineCoopServerSessionResult::Success &&
		session.flush(sink).messagesSent == 1,
		"first same-revision baseline is sent");
	const CoopTacticalBaseline first = DecodeBaseline(sink.messages.back());
	const CoopTacticalBaselineAckBytes firstAck = BaselineAckBytes(first, peer);
	CHECK(session.replaceAssignments(&secondAssignment, 1) ==
		FullEngineCoopServerSessionResult::Success &&
		session.stageBaseline(peer, Snapshot(81, 3), 1) ==
		FullEngineCoopServerSessionResult::Success &&
		session.flush(sink).messagesSent == 1,
		"changed assignment supersedes the first baseline at the same revision");
	const CoopTacticalBaseline second = DecodeBaseline(sink.messages.back());
	const CoopTacticalBaselineAckBytes secondAck = BaselineAckBytes(second, peer);
	CHECK(session.acknowledgeBaseline(peer, secondAck.data(), secondAck.size()) ==
		FullEngineCoopServerSessionResult::Success &&
		session.acknowledgeBaseline(peer, firstAck.data(), firstAck.size()) ==
		FullEngineCoopServerSessionResult::Success,
		"older server-authored ACK is harmless after newer lineage commits");
	const CoopTacticalResyncRequestBytes current = ResyncBytes(second.state, 1,
		second.baselineId, 0, second.payloadChecksum,
		CoopTacticalResyncReason::BaselineRejected);
	CHECK(session.requestResync(peer, current.data(), current.size()) ==
		FullEngineCoopServerSessionResult::Success,
		"precise resync retains the newer equal-revision lineage");
	const CoopTacticalResyncRequestBytes rejectedOld = ResyncBytes(first.state, 2,
		first.baselineId, 0, first.payloadChecksum,
		CoopTacticalResyncReason::BaselineRejected);
	CHECK(session.requestResync(peer, rejectedOld.data(), rejectedOld.size()) ==
		FullEngineCoopServerSessionResult::UnexpectedAcknowledgement &&
		session.acknowledgeBaseline(peer, firstAck.data(), firstAck.size()) ==
		FullEngineCoopServerSessionResult::UnexpectedAcknowledgement,
		"accepted resync purges rejected same-revision sent proofs");

	FullEngineCoopServerSession ordered;
	RecordingSink orderedSink;
	CHECK(ordered.beginSession(902) == FullEngineCoopServerSessionResult::Success &&
		ordered.connectPeer(peer) == FullEngineCoopServerSessionResult::Success &&
		ordered.beginWorld(82, 7, 3) == FullEngineCoopServerSessionResult::Success &&
		ordered.replaceAssignments(&firstAssignment, 1) ==
			FullEngineCoopServerSessionResult::Success &&
		ordered.stageBaseline(peer, Snapshot(82, 3), 1) ==
			FullEngineCoopServerSessionResult::Success &&
		ordered.flush(orderedSink).messagesSent == 1,
		"assignment-race fixture sends B1");
	const CoopTacticalBaseline b1 = DecodeBaseline(orderedSink.messages.back());
	const CoopTacticalBaselineAckBytes b1Ack = BaselineAckBytes(b1, peer);
	CHECK(ordered.replaceAssignments(&secondAssignment, 1) ==
			FullEngineCoopServerSessionResult::Success &&
		ordered.stageBaseline(peer, Snapshot(82, 3), 1) ==
			FullEngineCoopServerSessionResult::Success &&
		ordered.flush(orderedSink).messagesSent == 1,
		"assignment replacement sends B2 before B1 ACK arrives");
	const CoopTacticalBaseline b2 = DecodeBaseline(orderedSink.messages.back());
	const CoopTacticalBaselineAckBytes b2Ack = BaselineAckBytes(b2, peer);
	CHECK(ordered.acknowledgeBaseline(peer, b1Ack.data(), b1Ack.size()) ==
			FullEngineCoopServerSessionResult::Success &&
		ordered.peerPhase(peer) == CoopTacticalPeerPhase::AwaitingBaselineAck,
		"late B1 ACK promotes committed evidence without activating B2");
	const CoopTacticalResyncRequestBytes b2Rejected = ResyncBytes(b1.state, 1,
		b1.baselineId, 0, b1.payloadChecksum,
		CoopTacticalResyncReason::BaselineRejected);
	CHECK(ordered.requestResync(peer, b2Rejected.data(), b2Rejected.size()) ==
			FullEngineCoopServerSessionResult::Success &&
		ordered.peerPhase(peer) == CoopTacticalPeerPhase::ResyncRequired &&
		ordered.acknowledgeBaseline(peer, b2Ack.data(), b2Ack.size()) ==
			FullEngineCoopServerSessionResult::UnexpectedAcknowledgement,
		"B2 rejection validates precisely against late-committed B1");
}

void TestOversizedDeltaFallsBackToCommittedBaseline()
{
	FullEngineCoopServerSession session;
	RecordingSink sink;
	const PeerIdentity peer = Identity(0x7a);
	const TacticalWorldSnapshot snapshot = Snapshot(91, 4);
	const CoopTacticalActorAssignment assignment{
		TacticalEntityId{1, 1}, peer};
	CHECK(session.beginSession(1001) ==
			FullEngineCoopServerSessionResult::Success &&
		session.connectPeer(peer) ==
			FullEngineCoopServerSessionResult::Success &&
		session.beginWorld(91, 1, 4) ==
			FullEngineCoopServerSessionResult::Success &&
		session.replaceAssignments(&assignment, 1) ==
			FullEngineCoopServerSessionResult::Success,
		"oversized-delta fallback fixture starts");
	MakePeerLive(session, sink, peer, snapshot);
	sink.messages.clear();
	CHECK(session.publishDelta(EmptyDelta(91), 2, 4) ==
			FullEngineCoopServerSessionResult::Success &&
		session.flush(sink).messagesSent == 1,
		"one ordinary delta is in flight before the discontinuity");
	if (sink.messages.empty()) return;
	const CoopTacticalDelta oldDelta = DecodeDelta(sink.messages.back());
	const CoopTacticalDeltaAckBytes oldAck = DeltaAckBytes(oldDelta, peer);

	const TacticalWorldDelta oversized = OversizedDelta(91);
	CHECK(session.publishDelta(oversized, 3, 4) ==
			FullEngineCoopServerSessionResult::DeltaPayloadTooLarge &&
		session.revision() == 2 && session.deltaHistorySize() == 1,
		"wire-too-large delta is distinguished without advancing state");
	CoopTacticalPeerReplicationState before;
	CHECK(session.peerState(peer, before),
		"peer state is captured before transactional replacement validation");
	const CoopTacticalPeerBaselineCursor cursor{peer, 8};
	CHECK(session.replaceOversizedDeltaWithBaselines(
			oversized, snapshot, 3, 4, nullptr, 0) ==
			FullEngineCoopServerSessionResult::InvalidContext,
		"an incomplete command-cursor set rejects the fallback transaction");
	CoopTacticalPeerReplicationState afterRejected;
	CHECK(session.peerState(peer, afterRejected) &&
		SamePeerState(before, afterRejected) && session.revision() == 2 &&
		session.deltaHistorySize() == 1,
		"rejected fallback leaves revision, history, and peer cursors untouched");

	CHECK(session.replaceOversizedDeltaWithBaselines(
			oversized, snapshot, 3, 4, &cursor, 1) ==
			FullEngineCoopServerSessionResult::Success &&
		session.revision() == 3 && session.turnSerial() == 4 &&
		session.deltaHistorySize() == 0 &&
		session.assignmentCount() == 1 &&
		session.peerPhase(peer) == CoopTacticalPeerPhase::AwaitingBaselineAck,
		"oversized edge atomically becomes a same-revision fresh baseline");
	CoopTacticalPeerReplicationState replacementState;
	CHECK(session.peerState(peer, replacementState) &&
		replacementState.baselineRevision == 3 &&
		replacementState.baselineNextExpectedCommandId == 8 &&
		replacementState.inFlightDeltas == 0,
		"replacement cancels old in-flight lineage but preserves the exact cursor");
	CHECK(session.acknowledgeDelta(peer, oldAck.data(), oldAck.size()) ==
			FullEngineCoopServerSessionResult::Success &&
		session.peerPhase(peer) == CoopTacticalPeerPhase::AwaitingBaselineAck,
		"late exact ACK evidence is harmless and cannot activate the replacement");

	CHECK(session.recordReceipt(Receipt(peer, 7, 1001, 91, 3, 4)) ==
		FullEngineCoopServerSessionResult::Success,
		"terminal receipt is retained against the replacement revision");
	sink.messages.clear();
	CHECK(session.flush(sink).messagesSent == 1 &&
		sink.messages.size() == 1 &&
		sink.messages[0].kind == CoopTacticalOutboundMessageKind::Baseline,
		"replacement baseline is queued before its terminal receipt");
	if (sink.messages.empty()) return;
	const CoopTacticalBaseline replacement = DecodeBaseline(sink.messages[0]);
	CHECK(replacement.state.revision == 3 &&
		replacement.state.turnSerial == 4 &&
		replacement.nextExpectedCommandId == 8 &&
		replacement.assignedActors ==
			std::vector<TacticalEntityId>({assignment.actor}) &&
		replacement.snapshot.epoch() == snapshot.epoch() &&
		replacement.snapshot.find(assignment.actor) != nullptr,
		"replacement wire image carries exact state, assignment, cursor, and snapshot");
	const CoopTacticalBaselineAckBytes replacementAck =
		BaselineAckBytes(replacement, peer);
	CHECK(session.acknowledgeBaseline(peer, replacementAck.data(),
			replacementAck.size()) ==
			FullEngineCoopServerSessionResult::Success &&
		session.peerPhase(peer) == CoopTacticalPeerPhase::Active,
		"exact replacement ACK reactivates the peer");
	sink.messages.clear();
	CHECK(session.flush(sink).messagesSent == 1 &&
		sink.messages.size() == 1 &&
		sink.messages[0].kind ==
			CoopTacticalOutboundMessageKind::IntentReceipt,
		"terminal receipt releases only after replacement state enters transport");
	CHECK(session.acknowledgeDelta(peer, oldAck.data(), oldAck.size()) ==
		FullEngineCoopServerSessionResult::Success,
		"old exact ACK remains idempotent after the newer baseline commits");
}
}

namespace
{
void TestInventoryPendingSurvivesSharedMessageBudget()
{
	FullEngineCoopServerSessionConfiguration configuration;
	configuration.maximumMessagesPerFlush = 1;
	FullEngineCoopServerSession session(configuration);
	const auto owner = Identity(1), other = Identity(40);
	const std::array<CoopTacticalActorAssignment, 3> assignments{{
		{{1, 1}, owner}, {{2, 1}, owner}, {{3, 1}, other}}};
	CHECK(session.beginSession(71) == FullEngineCoopServerSessionResult::Success &&
		session.beginWorld(9, 10, 1) == FullEngineCoopServerSessionResult::Success &&
		session.connectPeer(owner) == FullEngineCoopServerSessionResult::Success &&
		session.connectPeer(other) == FullEngineCoopServerSessionResult::Success &&
		session.replaceAssignments(assignments.data(), assignments.size()) == FullEngineCoopServerSessionResult::Success,
		"one-message private barrier fixture starts two owners");
	const auto snapshot = Snapshot(9, 1, 3);
	const std::vector<CoopInventorySlotSummary> slots{
		{0, 991, 1, 85, CoopInventorySlotSupport::OrdinarySwappable}};
	for (const auto& peer : {owner, other})
		CHECK(session.stageBaseline(peer, snapshot, 1) == FullEngineCoopServerSessionResult::Success,
			"budget fixture stages each public baseline");
	for (const auto& assignment : assignments)
		CHECK(session.stageInventory(assignment.peerIdentity, assignment.actor, 1, true, slots) ==
			FullEngineCoopServerSessionResult::Success, "budget fixture stages private state before baseline ACK");
	RecordingSink sink;
	for (std::size_t index = 0; index < 2; ++index)
	{
		const auto flushed = session.flush(sink);
		CHECK(flushed.messagesSent == 1 && flushed.inventoryPending && !flushed.backpressured &&
			sink.messages.size() == index + 1 && sink.messages.back().kind == CoopTacticalOutboundMessageKind::Baseline,
			"baseline budget exit preserves private backlog even on an unvisited peer");
	}
	const auto waiting = session.flush(sink);
	CHECK(waiting.messagesSent == 0 && waiting.inventoryPending && !waiting.backpressured,
		"private state behind baseline ACK remains a logical dependency, not socket pressure");
	for (const auto& message : sink.messages)
	{
		const auto ack = BaselineAckBytes(DecodeBaseline(message), message.peer);
		CHECK(session.acknowledgeBaseline(message.peer, ack.data(), ack.size()) == FullEngineCoopServerSessionResult::Success,
			"budget fixture acknowledges each exact baseline");
	}
	sink.messages.clear();
	CHECK(session.recordReceipt(Receipt(owner, 1, 71, 9, 10, 1)) == FullEngineCoopServerSessionResult::Success,
		"budget fixture retains an owner terminal receipt");
	const std::array<CoopTacticalOutboundMessageKind, 4> expected{{
		CoopTacticalOutboundMessageKind::OwnerInventory,
		CoopTacticalOutboundMessageKind::OwnerInventory,
		CoopTacticalOutboundMessageKind::IntentReceipt,
		CoopTacticalOutboundMessageKind::OwnerInventory}};
	for (std::size_t index = 0; index < expected.size(); ++index)
	{
		const auto flushed = session.flush(sink);
		CHECK(flushed.messagesSent == 1 && flushed.inventoryPending == (index + 1 < expected.size()) &&
			!flushed.backpressured && sink.messages.size() == index + 1 && sink.messages.back().kind == expected[index] &&
			sink.messages.back().peer == (index < 3 ? owner : other),
			"private, receipt, and next-peer budget exits preserve exact remaining backlog and owner order");
	}
	CHECK(session.publishDelta(EmptyDelta(9), 11, 1) == FullEngineCoopServerSessionResult::Success &&
		session.stageInventory(owner, {1, 1}, 2, true, slots) == FullEngineCoopServerSessionResult::Success &&
		session.stageInventory(other, {3, 1}, 2, true, slots) == FullEngineCoopServerSessionResult::Success,
		"new private revisions depend on one shared public delta");
	sink.messages.clear();
	for (std::size_t index = 0; index < 4; ++index)
	{
		const auto flushed = session.flush(sink);
		CHECK(flushed.messagesSent == 1 && flushed.inventoryPending == (index != 3) && !flushed.backpressured &&
			sink.messages.size() == index + 1 && sink.messages.back().kind == (index % 2 == 0
				? CoopTacticalOutboundMessageKind::Delta : CoopTacticalOutboundMessageKind::OwnerInventory),
			"public delta budget exits retain the private barrier until the last exact owner frame sends");
	}
	CHECK(!session.flush(sink).inventoryPending, "quiescent private barrier clears without requiring extra publication");
}

void TestGroundInventoryIdentityAndRevision()
{
	FullEngineCoopServerSession session;
	const auto owner = Identity(1), other = Identity(40);
	const TacticalEntityId actor{1, 1};
	const CoopTacticalActorAssignment assignment{actor, owner};
	CHECK(session.beginSession(71) == FullEngineCoopServerSessionResult::Success &&
		session.beginWorld(9, 10, 1) == FullEngineCoopServerSessionResult::Success &&
		session.connectPeer(owner) == FullEngineCoopServerSessionResult::Success &&
		session.connectPeer(other) == FullEngineCoopServerSessionResult::Success &&
		session.replaceAssignments(&assignment, 1) == FullEngineCoopServerSessionResult::Success &&
		session.stageBaseline(owner, Snapshot(9, 1), 1) == FullEngineCoopServerSessionResult::Success,
		"ground fixture stages exact owner baseline");
	RecordingSink sink;
	CHECK(session.flush(sink).messagesSent == 1, "ground baseline publishes");
	const auto baseline = DecodeBaseline(sink.messages.back());
	const auto ack = BaselineAckBytes(baseline, owner);
	CHECK(session.acknowledgeBaseline(owner, ack.data(), ack.size()) == FullEngineCoopServerSessionResult::Success,
		"ground owner baseline acknowledged");
	CoopOwnerInventorySnapshot captured;
	captured.actor = actor;
	captured.worldGeneration = 9;
	captured.inventoryRevision = 1;
	captured.usesNewInventory = true;
	captured.slots = {{0, 0, 0, 0, CoopInventorySlotSupport::Empty}};
	captured.groundGrid = 1001;
	captured.groundLevel = 0;
	captured.groundItems = {{{19, 3}, {0, 45, 2, 93, CoopInventorySlotSupport::OrdinarySwappable,
		CoopInventoryStatusKind::MedicalKitPoints, 170}}};
	captured.nearbyLoot = {{1002, 0, false}, {1163, 0, true}};
	const auto item = captured.groundItems[0].id;
	CHECK(session.stageInventory(other, captured) == FullEngineCoopServerSessionResult::InvalidAssignment &&
		session.stageInventory(owner, captured) == FullEngineCoopServerSessionResult::Success &&
		!session.hasGroundItemRevision(owner, actor, 1, item),
		"captured ground inventory is owner-only and does not authorize before enqueue");
	sink.messages.clear();
	sink.rejectNext = true;
	CHECK(session.flush(sink).backpressured && !session.hasGroundItemRevision(owner, actor, 1, item) &&
		session.flush(sink).messagesSent == 1 && session.hasGroundItemRevision(owner, actor, 1, item) &&
		!session.hasGroundItemRevision(other, actor, 1, item) &&
		!session.hasGroundItemRevision(owner, actor, 1, {19, 4}) &&
		!session.hasGroundItemRevision(owner, actor, 1, {20, 3}),
		"only exact successfully sent owner item incarnation grants pickup token");
	CoopOwnerInventorySnapshot decoded;
	CHECK(sink.messages.size() == 1 && sink.messages[0].peer == owner &&
		DecodeCoopOwnerInventorySnapshot(sink.messages[0].bytes.data(), sink.messages[0].bytes.size(), decoded) ==
			CoopInventoryCodecResult::Success && decoded.sessionEpoch == 71 && decoded.owner == owner &&
		decoded.baselineId == baseline.baselineId && decoded.groundItems == captured.groundItems &&
		decoded.groundGrid == captured.groundGrid && decoded.groundLevel == captured.groundLevel &&
		decoded.nearbyLoot == captured.nearbyLoot,
		"session stamps its own lineage while preserving exact native ground listing");
	// New marks of loot nearby may go out under the same revision (below).
	for (unsigned mutation = 0; mutation < 4; ++mutation)
	{
		auto conflict = captured;
		if (mutation == 0) ++conflict.groundGrid;
		else if (mutation == 1) conflict.groundLevel = 1;
		else if (mutation == 2) ++conflict.groundItems[0].id.incarnation;
		else --conflict.groundItems[0].summary.resourceTotal;
		CHECK(session.stageInventory(owner, conflict) == FullEngineCoopServerSessionResult::InvalidContext &&
			session.hasGroundItemRevision(owner, actor, 1, item),
			"same-revision ground mutation rejects without changing sent authority");
	}
	for (unsigned mutation = 0; mutation < 4; ++mutation)
	{
		auto invalid = captured;
		++invalid.inventoryRevision;
		if (mutation == 0) invalid.nearbyLoot.back().grid = 160 * 160;
		else if (mutation == 1) invalid.nearbyLoot.back().grid = 1001 + 13 * 160;
		else if (mutation == 2) invalid.nearbyLoot[0].grid = 1014;
		else invalid.groundGrid = 160 * 160;
		CHECK(session.stageInventory(owner, invalid) == FullEngineCoopServerSessionResult::InvalidContext &&
			session.hasGroundItemRevision(owner, actor, 1, item),
			"out-of-world origin/markers or radius13 never enter owner stream or revoke valid proof");
	}
	auto wrongWorld = captured;
	wrongWorld.worldGeneration = 10;
	CHECK(session.stageInventory(owner, wrongWorld) == FullEngineCoopServerSessionResult::StaleContext,
		"native capture cannot cross world generation");
	auto marked = captured;
	++marked.nearbyLoot[0].grid;
	marked.nearbyLoot[1].hasMedicalKit = !marked.nearbyLoot[1].hasMedicalKit;
	CHECK(session.stageInventory(owner, marked) == FullEngineCoopServerSessionResult::Success &&
		session.hasGroundItemRevision(owner, actor, 1, item),
		"new marks of loot nearby replace the old ones without revoking what may be picked up");
	captured.inventoryRevision = 2;
	captured.groundItems[0].id.incarnation = 4;
	CHECK(session.stageInventory(owner, captured) == FullEngineCoopServerSessionResult::Success &&
		!session.hasGroundItemRevision(owner, actor, 1, item) &&
		!session.hasGroundItemRevision(owner, actor, 2, captured.groundItems[0].id),
		"ground slot reuse revokes old and unsent new incarnations immediately");
	sink.messages.clear();
	CHECK(session.recordReceipt(Receipt(owner, 1, 71, 9, 10, 1)) == FullEngineCoopServerSessionResult::Success &&
		session.flush(sink).messagesSent == 2 &&
		sink.messages[0].kind == CoopTacticalOutboundMessageKind::OwnerInventory &&
		sink.messages[1].kind == CoopTacticalOutboundMessageKind::IntentReceipt &&
		session.hasGroundItemRevision(owner, actor, 2, captured.groundItems[0].id),
		"ground+carried replacement publishes before terminal pickup outcome");
	captured.inventoryRevision = 3;
	captured.groundItems.clear();
	CHECK(session.stageInventory(owner, captured) == FullEngineCoopServerSessionResult::Success &&
		!session.hasGroundItemRevision(owner, actor, 2, {19, 4}) &&
		!session.hasGroundItemRevision(owner, actor, 3, {19, 4}) &&
		session.disconnectPeer(owner) == FullEngineCoopServerSessionResult::Success &&
		!session.hasGroundItemRevision(owner, actor, 3, item),
		"nearby markers never grant pickup identity; ground removal and disconnect revoke prior tokens");
}

void TestOwnerInventoryIsolationAndReplacement()
{
	FullEngineCoopServerSession session;
	const auto owner = Identity(1), other = Identity(40);
	CHECK(session.beginSession(71) == FullEngineCoopServerSessionResult::Success &&
		session.beginWorld(9, 10, 1) == FullEngineCoopServerSessionResult::Success &&
		session.connectPeer(owner) == FullEngineCoopServerSessionResult::Success &&
		session.connectPeer(other) == FullEngineCoopServerSessionResult::Success,
		"private session fixture starts two authenticated owners");
	std::array<CoopTacticalActorAssignment, 5> assignments{};
	for (std::size_t index = 0; index < assignments.size(); ++index)
		assignments[index] = {{static_cast<std::uint16_t>(index + 1), 1}, index == 4 ? other : owner};
	CHECK(session.replaceAssignments(assignments.data(), assignments.size()) == FullEngineCoopServerSessionResult::Success,
		"private session fixture assigns four actors to A and one to B");
	const auto snapshot = Snapshot(9, 1, 5);
	RecordingSink sink;
	auto baseline = [&](const PeerIdentity& peer) {
		CHECK(session.stageBaseline(peer, snapshot, 1) == FullEngineCoopServerSessionResult::Success,
			"fresh private baseline stages");
		sink.messages.clear();
		CHECK(session.flush(sink).messagesSent == 1, "fresh public baseline sends alone");
		if (sink.messages.empty()) return std::uint64_t(0);
		const auto value = DecodeBaseline(sink.messages.back());
		const auto ack = BaselineAckBytes(value, peer);
		CHECK(session.acknowledgeBaseline(peer, ack.data(), ack.size()) == FullEngineCoopServerSessionResult::Success,
			"fresh private baseline acknowledges");
		sink.messages.clear();
		return value.baselineId;
	};
	const auto firstBaseline = baseline(owner);
	(void)baseline(other);
	const std::vector<CoopInventorySlotSummary> privateSlots = {
		{0, 991, 3, 85, CoopInventorySlotSupport::OrdinarySwappable,
			CoopInventoryStatusKind::MedicalKitPoints, 230},
		{1, 992, 3, 61, CoopInventorySlotSupport::UnsupportedComplex}};
	const std::vector<CoopInventorySlotSummary> otherSlots = {
		{0, 111, 1, -1, CoopInventorySlotSupport::OrdinarySwappable,
			CoopInventoryStatusKind::AmmoRounds, 65535}};
	for (std::uint16_t slot = 1; slot <= 4; ++slot)
		CHECK(session.stageInventory(owner, {slot, 1}, 1, true, privateSlots) == FullEngineCoopServerSessionResult::Success,
			"owner summary stages independently of public revision");
	CHECK(session.stageInventory(owner, {5, 1}, 1, true, privateSlots) == FullEngineCoopServerSessionResult::InvalidAssignment &&
		session.stageInventory(other, {5, 1}, 1, false, otherSlots) == FullEngineCoopServerSessionResult::Success,
		"foreign owner cannot stage another actor's private state");
	CHECK(session.recordReceipt(Receipt(owner, 1, 71, 9, 10, 1)) == FullEngineCoopServerSessionResult::Success,
		"terminal receipt waits behind private replacement barrier");
	const auto firstFlush = session.flush(sink);
	CHECK(firstFlush.messagesSent == 3 && firstFlush.inventoryPending && !firstFlush.backpressured && sink.messages.size() == 3 &&
		session.hasInventoryRevision(owner, {1, 1}, 1) && !session.hasInventoryRevision(owner, {3, 1}, 1) &&
		session.hasInventoryRevision(other, {5, 1}, 1),
		"two-per-peer private budget retains later A actors without starving B");
	for (const auto& sent : sink.messages)
	{
		CoopOwnerInventorySnapshot decoded;
		CHECK(sent.kind == CoopTacticalOutboundMessageKind::OwnerInventory &&
			DecodeCoopOwnerInventorySnapshot(sent.bytes.data(), sent.bytes.size(), decoded) == CoopInventoryCodecResult::Success &&
			decoded.owner == sent.peer && (sent.peer == owner ? decoded.slots == privateSlots : decoded.slots == otherSlots),
			"each private frame contains only its exact recipient's distinct items, semantic kinds and exact resource totals");
	}
	CHECK(session.stageInventory(owner, {1, 1}, 2, true, privateSlots) == FullEngineCoopServerSessionResult::Success,
		"changing an early actor does not rewind fairness cursor");
	sink.messages.clear();
	CHECK(session.flush(sink).messagesSent == 2 && sink.messages.size() == 2 &&
		session.hasInventoryRevision(owner, {3, 1}, 1) && session.hasInventoryRevision(owner, {4, 1}, 1) &&
		!session.hasInventoryRevision(owner, {1, 1}, 1) && !session.hasInventoryRevision(owner, {1, 1}, 2),
		"later actors send before refreshed early actor; receipt remains retained");
	sink.messages.clear();
	CHECK(session.flush(sink).messagesSent == 2 && sink.messages.size() == 2 &&
		sink.messages[0].kind == CoopTacticalOutboundMessageKind::OwnerInventory &&
		sink.messages[1].kind == CoopTacticalOutboundMessageKind::IntentReceipt &&
		session.hasInventoryRevision(owner, {1, 1}, 2),
		"terminal receipt releases only after every pending owner summary enters reliable transport");
	sink.messages.clear();
	CHECK(session.stageInventory(owner, {1, 1}, 2, true, privateSlots) == FullEngineCoopServerSessionResult::Success &&
		session.flush(sink).messagesSent == 0,
		"unchanged revision/content never resends");
	auto changedSlots = privateSlots;
	--changedSlots[0].resourceTotal;
	auto changedKind = privateSlots;
	changedKind[0].statusKind = CoopInventoryStatusKind::ToolKitPoints;
	auto changedFirst = privateSlots;
	--changedFirst[0].firstCondition;
	CHECK(session.stageInventory(owner, {1, 1}, 2, true, changedSlots) == FullEngineCoopServerSessionResult::InvalidContext &&
		session.stageInventory(owner, {1, 1}, 2, true, changedKind) == FullEngineCoopServerSessionResult::InvalidContext &&
		session.stageInventory(owner, {1, 1}, 2, true, changedFirst) == FullEngineCoopServerSessionResult::InvalidContext &&
		session.stageInventory(owner, {1, 1}, 2, false, privateSlots) == FullEngineCoopServerSessionResult::InvalidContext &&
		session.stageInventory(owner, {1, 1}, 1, true, privateSlots) == FullEngineCoopServerSessionResult::StaleContext &&
		session.hasInventoryRevision(owner, {1, 1}, 2),
		"same-revision total-only/kind-only/status/mode conflicts and backward revisions preserve staged truth");
	// Somebody takes a pile ten tiles away: the mark goes, the revision stands,
	// and an order that names it stays good while the new marks are on their way.
	CoopOwnerInventorySnapshot marked;
	marked.actor = {1, 1};
	marked.inventoryRevision = 2;
	marked.usesNewInventory = true;
	marked.slots = privateSlots;
	marked.nearbyLootTruncated = false;
	const auto stagedMarks = [&](std::vector<CoopNearbyLootMarker> marks) {
		marked.nearbyLoot = std::move(marks);
		return session.stageInventory(owner, marked);
	};
	marked.groundGrid = 200;
	marked.groundLevel = 0;
	CHECK(stagedMarks({}) == FullEngineCoopServerSessionResult::InvalidContext,
		"another tile is another revision");
	marked.inventoryRevision = 3;
	sink.messages.clear();
	CHECK(stagedMarks({{201, 0, false}}) == FullEngineCoopServerSessionResult::Success &&
		!session.hasInventoryRevision(owner, {1, 1}, 3) && stagedMarks({{202, 0, false}}) == FullEngineCoopServerSessionResult::Success &&
		!session.hasInventoryRevision(owner, {1, 1}, 3) && session.flush(sink).messagesSent == 1 &&
		session.hasInventoryRevision(owner, {1, 1}, 3),
		"marks that change before the revision went out do not make it known");
	CHECK(stagedMarks({}) == FullEngineCoopServerSessionResult::Success && session.hasInventoryRevision(owner, {1, 1}, 3) &&
		session.flush(sink).messagesSent == 1 && session.hasInventoryRevision(owner, {1, 1}, 3) &&
		stagedMarks({}) == FullEngineCoopServerSessionResult::Success && session.flush(sink).messagesSent == 0,
		"marks alone go out once under a revision that stays good all the while");
	sink.messages.clear();
	CHECK(session.stageInventory(owner, {1, 1}, 4, true, changedSlots) == FullEngineCoopServerSessionResult::Success &&
		!session.hasInventoryRevision(owner, {1, 1}, 3),
		"new private revision immediately revokes old token without a public delta");
	sink.rejectNext = true;
	CHECK(session.flush(sink).backpressured && !session.hasInventoryRevision(owner, {1, 1}, 4),
		"failed enqueue never grants a private swap token");
	CHECK(session.flush(sink).messagesSent == 1 && session.hasInventoryRevision(owner, {1, 1}, 4),
		"retry enqueues the exact latest private replacement once");
	CoopOwnerInventorySnapshot resourceReplacement;
	CHECK(sink.messages.size() == 1 && sink.messages[0].peer == owner &&
		DecodeCoopOwnerInventorySnapshot(sink.messages[0].bytes.data(), sink.messages[0].bytes.size(),
			resourceReplacement) == CoopInventoryCodecResult::Success &&
		resourceReplacement.inventoryRevision == 4 && resourceReplacement.slots == changedSlots &&
		resourceReplacement.slots[0].firstCondition == privateSlots[0].firstCondition,
		"new-revision total-only replacement reaches only its owner with exact metrics and unchanged first status");
	CHECK(session.stageInventory(owner, {1, 1}, 5, true, privateSlots) == FullEngineCoopServerSessionResult::Success &&
		session.disconnectPeer(owner) == FullEngineCoopServerSessionResult::Success &&
		!session.hasInventoryRevision(owner, {1, 1}, 4), "disconnect clears pending and sent private state");
	sink.messages.clear();
	CHECK(session.flush(sink).messagesSent == 0, "disconnected private bytes cannot flush to another peer");
	CHECK(session.connectPeer(owner) == FullEngineCoopServerSessionResult::Success, "private owner reconnects");
	CHECK(baseline(owner) != firstBaseline, "reconnect requires a new private baseline identity");
	CHECK(session.stageInventory(owner, {1, 1}, 4, true, privateSlots) == FullEngineCoopServerSessionResult::Success &&
		session.flush(sink).messagesSent == 1 && session.hasInventoryRevision(owner, {1, 1}, 4),
		"fresh baseline resends unchanged native inventory revision");
	CoopOwnerInventorySnapshot reconnectedResources;
	CHECK(sink.messages.size() == 1 && sink.messages[0].peer == owner &&
		DecodeCoopOwnerInventorySnapshot(sink.messages[0].bytes.data(), sink.messages[0].bytes.size(),
			reconnectedResources) == CoopInventoryCodecResult::Success &&
		reconnectedResources.slots == privateSlots && reconnectedResources.baselineId != firstBaseline,
		"reconnect restores exact current typed resources under the fresh baseline without old pending totals");
	CHECK(session.stageInventory(owner, {1, 1}, 5, true, privateSlots) == FullEngineCoopServerSessionResult::Success,
		"reassignment fixture retains a pending old-owner frame");
	assignments[0].peerIdentity = other;
	CHECK(session.replaceAssignments(assignments.data(), assignments.size()) == FullEngineCoopServerSessionResult::Success &&
		!session.hasInventoryRevision(owner, {1, 1}, 4), "assignment replacement revokes every old private token");
	sink.messages.clear();
	CHECK(session.flush(sink).messagesSent == 0, "reassignment drops old pending private bytes behind fresh-baseline gate");
	session.endWorld();
	CHECK(!session.hasInventoryRevision(other, {5, 1}, 1), "world end clears owner state");
}
}

void TestOwnerInventoryResyncRevokesPendingAndSentState()
{
	FullEngineCoopServerSession session;
	RecordingSink sink;
	const auto peer = Identity(1);
	const CoopTacticalActorAssignment assignment{{1, 1}, peer};
	CHECK(session.beginSession(71) == FullEngineCoopServerSessionResult::Success &&
		session.beginWorld(9, 10, 1) == FullEngineCoopServerSessionResult::Success &&
		session.connectPeer(peer) == FullEngineCoopServerSessionResult::Success &&
		session.replaceAssignments(&assignment, 1) == FullEngineCoopServerSessionResult::Success,
		"private resync fixture begins exact owner scope");
	const auto snapshot = Snapshot(9, 1);
	const auto baseline = MakePeerLive(session, sink, peer, snapshot);
	const std::vector<CoopInventorySlotSummary> slots{
		{0, 991, 1, 70, CoopInventorySlotSupport::OrdinarySwappable}};
	CHECK(session.stageInventory(peer, assignment.actor, 1, true, slots) == FullEngineCoopServerSessionResult::Success &&
		session.flush(sink).messagesSent == 1 && session.hasInventoryRevision(peer, assignment.actor, 1),
		"private resync fixture has one successfully sent inventory token");
	CHECK(session.stageInventory(peer, assignment.actor, 2, true, slots) == FullEngineCoopServerSessionResult::Success,
		"private resync fixture also has an unsent replacement");
	const auto request = ResyncBytes(baseline.state, 1, baseline.baselineId, 0, baseline.payloadChecksum,
		CoopTacticalResyncReason::ReplicaRejected);
	CHECK(session.requestResync(peer, request.data(), request.size()) == FullEngineCoopServerSessionResult::Success &&
		!session.hasInventoryRevision(peer, assignment.actor, 1) && !session.hasInventoryRevision(peer, assignment.actor, 2),
		"authenticated public resync revokes both sent and pending private tokens");
	sink.messages.clear();
	const auto cleared = session.flush(sink);
	CHECK(cleared.messagesSent == 0 && !cleared.inventoryPending && !cleared.backpressured,
		"resync discards private bytes from the old baseline instead of blocking its replacement");
	const auto replacement = MakePeerLive(session, sink, peer, snapshot);
	CHECK(replacement.baselineId != baseline.baselineId &&
		session.stageInventory(peer, assignment.actor, 2, true, slots) == FullEngineCoopServerSessionResult::Success &&
		!session.hasInventoryRevision(peer, assignment.actor, 2) && session.flush(sink).messagesSent == 1 &&
		session.hasInventoryRevision(peer, assignment.actor, 2),
		"unchanged native revision must publish again under the newly acknowledged baseline");
	CoopOwnerInventorySnapshot received;
	CHECK(!sink.messages.empty() && DecodeCoopOwnerInventorySnapshot(sink.messages.back().bytes.data(),
		sink.messages.back().bytes.size(), received) == CoopInventoryCodecResult::Success &&
		received.baselineId == replacement.baselineId && received.inventoryRevision == 2,
		"recovery wire frame is bound to the replacement baseline rather than the retained old bytes");
	session.endSession();
	CHECK(!session.hasInventoryRevision(peer, assignment.actor, 2) && !session.flush(sink).inventoryPending,
		"session retirement clears every private token and pending publication barrier");
}

int main()
{
	TestInventoryPendingSurvivesSharedMessageBudget();
	TestGroundInventoryIdentityAndRevision();
	TestOwnerInventoryIsolationAndReplacement();
	TestConfigurationLifecycleAndAssignments();
	TestBaselineAckGatingAndCatchup();
	TestDeltaRingForcesResync();
	TestSlowLineStaysInStep();
	TestInFlightDeltaBytesAreBounded();
	TestFullConnectionHoldsUpOnlyItsPlayer();
	TestCumulativeDeltaAckAndReceiptOrdering();
	TestReceiptReplayAndCapacity();
	TestCommittedPeerRetirementFreesCapacityExactly();
	TestFlushReentrancyGuardAndSequenceExhaustion();
	TestDeltaTurnIdentity();
	TestAuthenticatedResyncPreservesAuthorityState();
	TestEqualRevisionLateBaselineAckCannotRegressLineage();
	TestOwnerInventoryResyncRevokesPendingAndSentState();
	TestOversizedDeltaFallsBackToCommittedBaseline();
	if (failures == 0)
		std::printf("all full-engine coop server session tests passed\n");
	return failures == 0 ? 0 : 1;
}
