#include "CoopAdmission.h"
#include "CoopTacticalAuthority.h"
#include "CoopTacticalIntent.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <limits>
#include <utility>
#include <vector>

using namespace CoopSession;

namespace
{
int failures = 0;

#define CHECK(condition, message) do { if (!(condition)) { ++failures; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, message); } } while (0)

static_assert(noexcept(std::declval<TacticalIntentAuthority&>().authorize(
	std::declval<const TransportPeer&>(), std::declval<const TacticalIntent&>())));
static_assert(noexcept(std::declval<TacticalIntentAuthority&>().bindActor(
	std::declval<const PeerIdentity&>(), TacticalEntityId{})));
static_assert(noexcept(
	std::declval<const TacticalIntentAuthority&>().canRetirePeerSequence(
		std::declval<const PeerIdentity&>())));
static_assert(noexcept(
	std::declval<TacticalIntentAuthority&>().retirePeerSequence(
		std::declval<const PeerIdentity&>())));
static_assert(TacticalIntentHeaderWireSize == 72);
static_assert(MaximumTacticalIntentWireSize == 100);

PeerIdentity Identity(std::uint8_t seed)
{
	PeerIdentity value{};
	for (std::size_t index = 0; index < value.size(); ++index)
		value[index] = static_cast<std::uint8_t>(seed + index);
	return value;
}

ReconnectToken Token(std::uint8_t seed)
{
	ReconnectToken value{};
	for (std::size_t index = 0; index < value.size(); ++index)
		value[index] = static_cast<std::uint8_t>(seed + index);
	return value;
}

ContentManifestSha256 ContentHash(std::uint8_t seed)
{
	ContentManifestSha256 value{};
	for (std::size_t index = 0; index < value.size(); ++index)
		value[index] = static_cast<std::uint8_t>(seed + index);
	return value;
}

class SequentialTokenSource final : public AdmissionTokenSource
{
public:
	bool issue(PeerIdentity& identity, ReconnectToken& token) noexcept override
	{
		if (next_ == 0 || next_ > 15) return false;
		identity = Identity(static_cast<std::uint8_t>(0x10 * next_));
		token = Token(static_cast<std::uint8_t>(0x80 + 0x10 * next_));
		++next_;
		return true;
	}

private:
	std::size_t next_ = 1;
};

AuthorityConfiguration Configuration(std::uint64_t epoch = 0x101)
{
	AuthorityConfiguration configuration;
	configuration.enabled = true;
	configuration.sessionEpoch = epoch;
	configuration.runtimeFingerprintSupplied = true;
	configuration.runtimeFingerprint = RuntimeCompatibilityFingerprint{
		1, UINT64_C(0x1122334455667788), UINT64_C(0x99aabbccddeeff00)};
	configuration.contentManifestSupplied = true;
	configuration.contentManifestSha256 = ContentHash(0x40);
	configuration.maximumPeers = MaximumAuthorityPeers;
	return configuration;
}

AdmissionRequest FirstJoin(const AuthorityConfiguration& configuration)
{
	AdmissionRequest request;
	request.sessionEpoch = configuration.sessionEpoch;
	request.runtimeFingerprint = configuration.runtimeFingerprint;
	request.contentManifestSha256 = configuration.contentManifestSha256;
	return request;
}

AdmissionRequest Reconnect(
	const AuthorityConfiguration& configuration,
	const AdmissionResponse& accepted)
{
	AdmissionRequest request = FirstJoin(configuration);
	request.peerIdentity = accepted.peerIdentity;
	request.reconnectToken = accepted.reconnectToken;
	return request;
}

AdmissionResponse AdmitAndAck(AdmissionRegistry& admission,
	const TransportPeer& sender, const AdmissionRequest& request)
{
	const AdmissionResponse response = admission.admit(sender, request);
	if (!response.admitted()) return response;
	AdmissionAck acknowledgement;
	acknowledgement.sessionEpoch = request.sessionEpoch;
	acknowledgement.peerIdentity = response.peerIdentity;
	acknowledgement.reconnectToken = response.reconnectToken;
	CHECK(admission.acknowledge(sender, acknowledgement) ==
		AdmissionRejectReason::None,
		"test admission binding ACK succeeds");
	return response;
}

TacticalAuthorityContext Context(std::uint64_t epoch = 0x101)
{
	return TacticalAuthorityContext{epoch, 7, 20, 3};
}

TacticalIntent Intent(
	const PeerIdentity& peer,
	std::uint64_t commandId,
	TacticalEntityId actor,
	TacticalAuthorityContext context = Context())
{
	TacticalIntent intent;
	intent.sessionEpoch = context.sessionEpoch;
	intent.claimedPeerIdentity = peer;
	intent.commandId = commandId;
	intent.worldGeneration = context.worldGeneration;
	intent.baseRevision = context.revision;
	intent.turnSerial = context.turnSerial;
	intent.actor = actor;
	intent.payload = StopTacticalIntent{};
	return intent;
}

bool SameIntent(const TacticalIntent& left, const TacticalIntent& right)
{
	if (left.protocolVersion != right.protocolVersion ||
		left.sessionEpoch != right.sessionEpoch ||
		left.claimedPeerIdentity != right.claimedPeerIdentity ||
		left.commandId != right.commandId ||
		left.worldGeneration != right.worldGeneration ||
		left.baseRevision != right.baseRevision ||
		left.turnSerial != right.turnSerial || left.actor != right.actor ||
		KindOf(left.payload) != KindOf(right.payload))
		return false;
	if (const auto* move = std::get_if<MoveTacticalIntent>(&left.payload))
	{
		const auto& other = std::get<MoveTacticalIntent>(right.payload);
		return move->destinationGrid == other.destinationGrid &&
			move->movementMode == other.movementMode &&
			move->reverse == other.reverse &&
			move->exitGrid == other.exitGrid;
	}
	if (const auto* face = std::get_if<FaceTacticalIntent>(&left.payload))
		return face->direction == std::get<FaceTacticalIntent>(right.payload).direction;
	if (const auto* stance = std::get_if<StanceTacticalIntent>(&left.payload))
		return stance->stance == std::get<StanceTacticalIntent>(right.payload).stance;
	if (const auto* attack =
		std::get_if<AimedFirearmAttackTacticalIntent>(&left.payload))
	{
		const auto& other =
			std::get<AimedFirearmAttackTacticalIntent>(right.payload);
		return attack->target == other.target &&
			attack->aimTime == other.aimTime &&
			attack->rounds == other.rounds &&
			attack->bodyPart == other.bodyPart;
	}
	if (const auto* door =
		std::get_if<DoorOpenCloseTacticalIntent>(&left.payload))
	{
		const auto& other =
			std::get<DoorOpenCloseTacticalIntent>(right.payload);
		return door->baseGrid == other.baseGrid &&
			door->structureId == other.structureId &&
			door->desiredOpen == other.desiredOpen;
	}
	if (const auto* pass =
		std::get_if<PassInterruptTacticalIntent>(&left.payload))
		return pass->interruptSerial ==
			std::get<PassInterruptTacticalIntent>(right.payload).interruptSerial;
	if (const auto* aid = std::get_if<BeginFirstAidTacticalIntent>(&left.payload))
		return aid->target == std::get<BeginFirstAidTacticalIntent>(right.payload).target;
	if (const auto* give = std::get_if<GiveItemTacticalIntent>(&left.payload))
	{
		const auto& other = std::get<GiveItemTacticalIntent>(right.payload);
		return give->target == other.target && give->sourceSlot == other.sourceSlot &&
			give->expectedInventoryRevision == other.expectedInventoryRevision;
	}
	if (const auto* talk = std::get_if<TalkTacticalIntent>(&left.payload))
		return talk->target == std::get<TalkTacticalIntent>(right.payload).target;
	if (const auto* unload = std::get_if<UnloadGunTacticalIntent>(&left.payload))
	{
		const auto& other = std::get<UnloadGunTacticalIntent>(right.payload);
		return unload->slot == other.slot && unload->expectedInventoryRevision == other.expectedInventoryRevision;
	}
	if (const auto* deposit = std::get_if<DepositMoneyTacticalIntent>(&left.payload))
	{
		const auto& other = std::get<DepositMoneyTacticalIntent>(right.payload);
		return deposit->slot == other.slot && deposit->expectedInventoryRevision == other.expectedInventoryRevision;
	}
	if (const auto* ride = std::get_if<UseVehicleTacticalIntent>(&left.payload))
	{
		const auto& other = std::get<UseVehicleTacticalIntent>(right.payload);
		return ride->vehicle == other.vehicle && ride->use == other.use && ride->seat == other.seat;
	}
	if (const auto* taken = std::get_if<TakeMoneyTacticalIntent>(&left.payload))
	{
		const auto& other = std::get<TakeMoneyTacticalIntent>(right.payload);
		return taken->slot == other.slot && taken->amount == other.amount &&
			taken->expectedInventoryRevision == other.expectedInventoryRevision;
	}
	if (const auto* trap = std::get_if<TrapAnswerTacticalIntent>(&left.payload))
	{
		const auto& other = std::get<TrapAnswerTacticalIntent>(right.payload);
		return trap->grid == other.grid && trap->item == other.item && trap->answer == other.answer;
	}
	if (const auto* tile = std::get_if<FireAtTileTacticalIntent>(&left.payload))
	{
		const auto& other = std::get<FireAtTileTacticalIntent>(right.payload);
		return tile->grid == other.grid && tile->level == other.level && tile->aimTime == other.aimTime &&
			tile->rounds == other.rounds && tile->spreadCount == other.spreadCount && tile->spread == other.spread;
	}
	if (const auto* hand = std::get_if<UseHandItemTacticalIntent>(&left.payload))
	{
		const auto& other = std::get<UseHandItemTacticalIntent>(right.payload);
		return hand->grid == other.grid && hand->level == other.level && hand->expectedHandItem == other.expectedHandItem &&
			hand->question == other.question && hand->answer == other.answer;
	}
	if (const auto* use = std::get_if<UseItemTacticalIntent>(&left.payload))
	{
		const auto& other = std::get<UseItemTacticalIntent>(right.payload);
		return use->slot == other.slot && use->expectedInventoryRevision == other.expectedInventoryRevision;
	}
	if (const auto* melee = std::get_if<MeleeAttackTacticalIntent>(&left.payload))
	{
		const auto& other = std::get<MeleeAttackTacticalIntent>(right.payload);
		return melee->target == other.target && melee->aimed == other.aimed && melee->bodyPart == other.bodyPart;
	}
	if (const auto* scope = std::get_if<CycleScopeModeTacticalIntent>(&left.payload))
	{
		const auto& other = std::get<CycleScopeModeTacticalIntent>(right.payload);
		return scope->expectedHandItem == other.expectedHandItem && scope->expectedSight == other.expectedSight;
	}
	if (const auto* climb = std::get_if<TraverseTacticalIntent>(&left.payload))
		return climb->window == std::get<TraverseTacticalIntent>(right.payload).window;
	if (const auto* stealth = std::get_if<ToggleStealthTacticalIntent>(&left.payload))
		return stealth->expectedStealth == std::get<ToggleStealthTacticalIntent>(right.payload).expectedStealth;
	if (const auto* attach = std::get_if<AttachItemTacticalIntent>(&left.payload))
	{
		const auto& other = std::get<AttachItemTacticalIntent>(right.payload);
		return attach->sourceSlot == other.sourceSlot && attach->targetSlot == other.targetSlot &&
			attach->expectedInventoryRevision == other.expectedInventoryRevision && attach->object == other.object;
	}
	if (const auto* pile = std::get_if<PickupPileTacticalIntent>(&left.payload))
	{
		const auto& other = std::get<PickupPileTacticalIntent>(right.payload);
		return pile->chosen == other.chosen && pile->expectedInventoryRevision == other.expectedInventoryRevision;
	}
	if (const auto* detach = std::get_if<DetachItemTacticalIntent>(&left.payload))
	{
		const auto& other = std::get<DetachItemTacticalIntent>(right.payload);
		return detach->slot == other.slot && detach->object == other.object && detach->attachment == other.attachment &&
			detach->item == other.item && detach->destinationSlot == other.destinationSlot &&
			detach->expectedInventoryRevision == other.expectedInventoryRevision;
	}
	if (const auto* robot = std::get_if<ReloadRobotTacticalIntent>(&left.payload))
	{
		const auto& other = std::get<ReloadRobotTacticalIntent>(right.payload);
		return robot->target == other.target && robot->sourceSlot == other.sourceSlot && robot->object == other.object &&
			robot->expectedInventoryRevision == other.expectedInventoryRevision;
	}
	if (const auto* box = std::get_if<ItemBoxTacticalIntent>(&left.payload))
	{
		const auto& other = std::get<ItemBoxTacticalIntent>(right.payload);
		return box->order == other.order && box->expectedInventoryRevision == other.expectedInventoryRevision;
	}
	if (const auto* given = std::get_if<GiveItemTacticalIntent>(&left.payload))
	{
		const auto& other = std::get<GiveItemTacticalIntent>(right.payload);
		return given->target == other.target && given->sourceSlot == other.sourceSlot && given->part == other.part &&
			given->expectedInventoryRevision == other.expectedInventoryRevision;
	}
	if (const auto* thrown = std::get_if<ThrowItemTacticalIntent>(&left.payload))
	{
		const auto& other = std::get<ThrowItemTacticalIntent>(right.payload);
		return thrown->targetGrid == other.targetGrid && thrown->targetLevel == other.targetLevel;
	}
	if (const auto* mode = std::get_if<CycleWeaponModeTacticalIntent>(&left.payload))
		return mode->expectedWeaponMode == std::get<CycleWeaponModeTacticalIntent>(right.payload).expectedWeaponMode;
	if (const auto* action = std::get_if<DoorActionTacticalIntent>(&left.payload))
	{
		const auto& other = std::get<DoorActionTacticalIntent>(right.payload);
		return action->baseGrid == other.baseGrid && action->structureId == other.structureId && action->action == other.action;
	}
	if (const auto* answer = std::get_if<ConverseTacticalIntent>(&left.payload))
	{
		const auto& other = std::get<ConverseTacticalIntent>(right.payload);
		return answer->conversation == other.conversation && answer->approach == other.approach;
	}
	if (const auto* swap = std::get_if<SwapInventorySlotsTacticalIntent>(&left.payload))
	{
		const auto& other = std::get<SwapInventorySlotsTacticalIntent>(right.payload);
		return swap->sourceSlot == other.sourceSlot &&
			swap->destinationSlot == other.destinationSlot && swap->part == other.part &&
			 swap->expectedInventoryRevision == other.expectedInventoryRevision;
	}
	if (const auto* transfer = std::get_if<TransferInventoryItemTacticalIntent>(&left.payload))
	{
		const auto& other = std::get<TransferInventoryItemTacticalIntent>(right.payload);
		return transfer->target == other.target && transfer->sourceSlot == other.sourceSlot &&
			transfer->destinationSlot == other.destinationSlot && transfer->part == other.part &&
			transfer->expectedInventoryRevision == other.expectedInventoryRevision &&
			transfer->expectedTargetInventoryRevision == other.expectedTargetInventoryRevision;
	}
	if (const auto* pickup = std::get_if<PickupWorldItemTacticalIntent>(&left.payload))
	{
		const auto& other = std::get<PickupWorldItemTacticalIntent>(right.payload);
		return pickup->item == other.item && pickup->destinationSlot == other.destinationSlot &&
			pickup->expectedInventoryRevision == other.expectedInventoryRevision;
	}
	if (const auto* drop = std::get_if<DropInventoryItemTacticalIntent>(&left.payload))
	{
		const auto& other = std::get<DropInventoryItemTacticalIntent>(right.payload);
		return drop->sourceSlot == other.sourceSlot && drop->part == other.part &&
			drop->expectedInventoryRevision == other.expectedInventoryRevision;
	}
	return true;
}

void CheckReason(
	const TacticalIntentAuthorizationResult& result,
	TacticalIntentAuthorizationReason expected,
	const char* message)
{
	CHECK(result.reason == expected, message);
	CHECK(static_cast<bool>(result) ==
		(expected == TacticalIntentAuthorizationReason::None),
		"authorization boolean agrees with reason");
}

void TestIntentCodec()
{
	TacticalIntent intent;
	intent.sessionEpoch = UINT64_C(0x0807060504030201);
	intent.claimedPeerIdentity = Identity(0x20);
	intent.commandId = UINT64_C(0x1817161514131211);
	intent.worldGeneration = UINT64_C(0x2827262524232221);
	intent.baseRevision = UINT64_C(0x3837363534333231);
	intent.turnSerial = UINT64_C(0x4847464544434241);
	intent.actor = TacticalEntityId{UINT16_C(0x5251), UINT32_C(0x56555453)};
	intent.payload = MoveTacticalIntent{
		INT32_C(0x04030201), UINT16_C(0x0605), true};

	std::vector<std::uint8_t> bytes;
	CHECK(EncodeTacticalIntent(intent, bytes) == TacticalIntentCodecResult::Success,
		"canonical move intent encodes");
	CHECK(bytes.size() == 79, "move intent has its exact wire size");
	CHECK(bytes[0] == 'J' && bytes[1] == '2' && bytes[2] == 'C' && bytes[3] == 'I',
		"intent magic is byte exact");
	CHECK(bytes[4] == 1 && bytes[5] == 0 && bytes[6] == 1 && bytes[7] == 0,
		"intent version, kind, and reserved byte are exact");
	for (std::size_t index = 0; index < 8; ++index)
	{
		CHECK(bytes[8 + index] == index + 1, "epoch is little endian");
		CHECK(bytes[32 + index] == index + 0x11, "command ID is little endian");
		CHECK(bytes[40 + index] == index + 0x21, "generation is little endian");
		CHECK(bytes[48 + index] == index + 0x31, "revision is little endian");
		CHECK(bytes[56 + index] == index + 0x41, "turn serial is little endian");
	}
	for (std::size_t index = 0; index < 16; ++index)
		CHECK(bytes[16 + index] == index + 0x20, "identity occupies exact range");
	CHECK(bytes[64] == 0x51 && bytes[65] == 0x52 &&
		bytes[66] == 0x53 && bytes[67] == 0x54 &&
		bytes[68] == 0x55 && bytes[69] == 0x56,
		"actor identity is explicitly little endian");
	CHECK(bytes[70] == 7 && bytes[71] == 0,
		"payload length is exact and little endian");
	CHECK(bytes[72] == 1 && bytes[73] == 2 && bytes[74] == 3 && bytes[75] == 4 &&
		bytes[76] == 5 && bytes[77] == 6 && bytes[78] == 1,
		"move payload is canonical");

	TacticalIntent decoded;
	CHECK(DecodeTacticalIntent(bytes, decoded) == TacticalIntentCodecResult::Success,
		"golden move intent decodes");
	CHECK(SameIntent(intent, decoded), "move intent round trip preserves every field");

	TacticalIntent sentinel = intent;
	sentinel.commandId = 99;
	for (std::size_t size = 0; size < bytes.size(); ++size)
	{
		TacticalIntent output = sentinel;
		CHECK(DecodeTacticalIntent(bytes.data(), size, output) !=
			TacticalIntentCodecResult::Success,
			"every truncated intent is rejected");
		CHECK(output.commandId == sentinel.commandId,
			"failed truncated decode is transactional");
	}
	std::vector<std::uint8_t> extended = bytes;
	extended.push_back(0);
	CHECK(DecodeTacticalIntent(extended, decoded) == TacticalIntentCodecResult::Invalid,
		"extended intent is rejected");
	CHECK(DecodeTacticalIntent(nullptr, bytes.size(), decoded) ==
		TacticalIntentCodecResult::Invalid, "null intent input is rejected");

	auto malformed = bytes;
	malformed[0] ^= 1;
	CHECK(DecodeTacticalIntent(malformed, decoded) == TacticalIntentCodecResult::Invalid,
		"wrong intent magic is rejected");
	malformed = bytes;
	malformed[4] = 2;
	CHECK(DecodeTacticalIntent(malformed, decoded) ==
		TacticalIntentCodecResult::UnsupportedVersion,
		"unsupported intent version is explicit");
	malformed = bytes;
	malformed[4] = 0;
	decoded = sentinel;
	CHECK(DecodeTacticalIntent(malformed, decoded) ==
		TacticalIntentCodecResult::UnsupportedVersion &&
		SameIntent(decoded, sentinel),
		"intent version 0 is rejected transactionally");
	malformed = bytes;
	malformed[6] = 0xff;
	CHECK(DecodeTacticalIntent(malformed, decoded) == TacticalIntentCodecResult::Invalid,
		"unknown intent kind is rejected");
	malformed = bytes;
	malformed[7] = 1;
	CHECK(DecodeTacticalIntent(malformed, decoded) == TacticalIntentCodecResult::Invalid,
		"nonzero reserved byte is rejected");
	malformed = bytes;
	malformed[70] = 6;
	CHECK(DecodeTacticalIntent(malformed, decoded) == TacticalIntentCodecResult::Invalid,
		"wrong payload length is rejected");
	// The move's flag byte: 0 forward, 1 reverse, 2 stock's exit walk (11.26b).
	for (const std::uint8_t flags : {std::uint8_t{3}, std::uint8_t{4}, std::uint8_t{0x80}})
	{
		malformed = bytes;
		malformed[78] = flags;
		CHECK(DecodeTacticalIntent(malformed, decoded) == TacticalIntentCodecResult::Invalid,
			"a backwards exit walk or an unknown move flag is rejected");
	}
	{
		TacticalIntent exitWalk = intent;
		exitWalk.payload = MoveTacticalIntent{INT32_C(0x04030201), UINT16_C(0x0605), false, true};
		std::vector<std::uint8_t> exitBytes;
		CHECK(EncodeTacticalIntent(exitWalk, exitBytes) == TacticalIntentCodecResult::Success &&
			exitBytes.size() == 79 && exitBytes[78] == 2,
			"stock's exit walk is bit 1 of the move's flag byte, in the same 79 bytes");
		TacticalIntent exitDecoded;
		CHECK(DecodeTacticalIntent(exitBytes, exitDecoded) == TacticalIntentCodecResult::Success &&
			SameIntent(exitWalk, exitDecoded) &&
			std::get<MoveTacticalIntent>(exitDecoded.payload).exitGrid &&
			!std::get<MoveTacticalIntent>(exitDecoded.payload).reverse,
			"an exit walk round trips");
		TacticalIntent ordinary;
		CHECK(DecodeTacticalIntent(bytes, ordinary) == TacticalIntentCodecResult::Success &&
			!std::get<MoveTacticalIntent>(ordinary.payload).exitGrid,
			"an ordinary move is no exit walk");
		exitWalk.payload = MoveTacticalIntent{INT32_C(0x04030201), UINT16_C(0x0605), true, true};
		exitBytes.clear();
		CHECK(EncodeTacticalIntent(exitWalk, exitBytes) != TacticalIntentCodecResult::Success,
			"a backwards exit walk does not encode");
	}

	struct PayloadCase
	{
		TacticalIntentPayload payload;
		std::size_t wireSize;
	};
	const std::array<PayloadCase, 49> payloads{{
		{MoveTacticalIntent{12, 3, false}, 79},
		{FaceTacticalIntent{7}, 73},
		{StanceTacticalIntent{TacticalIntentStance::Prone}, 73},
		{StopTacticalIntent{}, 72},
		{EndTurnTacticalIntent{}, 72},
		{AimedFirearmAttackTacticalIntent{
			TacticalEntityId{0x1234, 0x50607080}, 6, 12, 3}, 81},
		{ReloadTacticalIntent{}, 72},
		{DoorOpenCloseTacticalIntent{0x04030201, 0x0605, true}, 79},
		{PassInterruptTacticalIntent{
			UINT64_C(0x0807060504030201)}, 80},
		{BeginFirstAidTacticalIntent{TacticalEntityId{0x1234, 0x50607080}}, 78},
		{SwapInventorySlotsTacticalIntent{14, 5, UINT64_C(0x0807060504030201)}, 86},
		{SwapInventorySlotsTacticalIntent{14, 5, UINT64_C(0x0807060504030201), {3}}, 86},
		{TransferInventoryItemTacticalIntent{{9, 5}, 14, 14,
			UINT64_C(0x0807060504030201), UINT64_C(0x1817161514131211)}, 100},
		{TransferInventoryItemTacticalIntent{{9, 5}, 14, 255,
			UINT64_C(0x0807060504030201), UINT64_C(0x1817161514131211), {1, 4}}, 100},
		{PickupWorldItemTacticalIntent{{0x04030201, 0x08070605}, 14, UINT64_C(0x1817161514131211)}, 90},
		{DropInventoryItemTacticalIntent{54, UINT64_C(0x1817161514131211)}, 84},
		{DropInventoryItemTacticalIntent{54, UINT64_C(0x1817161514131211), {1}}, 84},
		{TalkTacticalIntent{TacticalEntityId{0x1234, 0x50607080}}, 78},
		{ConverseTacticalIntent{0x04030201, 5}, 77},
		{GiveItemTacticalIntent{TacticalEntityId{0x1234, 0x50607080}, 6, UINT64_C(0x1817161514131211)}, 90},
		{GiveItemTacticalIntent{TacticalEntityId{0x1234, 0x50607080}, 6, UINT64_C(0x1817161514131211), {2}}, 90},
		{DoorActionTacticalIntent{0x04030201, 0x0605, 3}, 79},
		{CycleWeaponModeTacticalIntent{1}, 73},
		{ThrowItemTacticalIntent{0x04030201, 1}, 77},
		{AttachItemTacticalIntent{20, 0, 0x0807060504030201ull}, 85},
		{AttachItemTacticalIntent{20, 0, 0x0807060504030201ull, 2}, 85},
		{ToggleStealthTacticalIntent{true}, 73},
		{TraverseTacticalIntent{true}, 73},
		{MeleeAttackTacticalIntent{TacticalEntityId{0x1234, 0x50607080}, true, 2}, 80},
		{UseItemTacticalIntent{5, 0x0807060504030201ull}, 82},
		{FireAtTileTacticalIntent{0x04030201, 1, 3}, 98},
		{FireAtTileTacticalIntent{0x04030201, 0, 1, 14, 3, {0x010203, 0xffffff, 1}}, 98},
		{CycleScopeModeTacticalIntent{0x0605, 4}, 75},
		{UnloadGunTacticalIntent{5, 0x0807060504030201ull}, 82},
		{DepositMoneyTacticalIntent{5, 0x0807060504030201ull}, 82},
		{TakeMoneyTacticalIntent{5, 0x01020304u / 10 * 10, 0x0807060504030201ull}, 86},
		{TakeMoneyTacticalIntent{TakeMoneyFromAccount, 20000, 0x0807060504030201ull}, 86},
		{UseVehicleTacticalIntent{TacticalEntityId{0x1234, 0x50607080}, VehicleUse::Enter, 5}, 80},
		{UseVehicleTacticalIntent{TacticalEntityId{0x1234, 0x50607080}, VehicleUse::Leave, 0}, 80},
		{UseVehicleTacticalIntent{TacticalEntityId{0x1234, 0x50607080}, VehicleUse::Seat, 9}, 80},
		{UseHandItemTacticalIntent{0x04030201, 1, 0x0605}, 81},
		{UseHandItemTacticalIntent{0x04030201, 0, 0x0605, HandItemQuestion::TripwireNetwork, 16}, 81},
		{TrapAnswerTacticalIntent{0x04030201, {}, TrapAnswerBlowUp}, 85},
		{TrapAnswerTacticalIntent{0x04030201, {0x04030201, 0x08070605}, TrapAnswerDisarm}, 85},
		{PickupPileTacticalIntent{UINT64_C(0x8000000000000005), 0x0807060504030201ull}, 88},
		{DetachItemTacticalIntent{5, 1, 3, 0x0203, 31, 0x0807060504030201ull}, 88},
		{ReloadRobotTacticalIntent{TacticalEntityId{0x1234, 0x50607080}, 31, 2, 0x0807060504030201ull}, 89},
		{ItemBoxTacticalIntent{ItemBoxOrder{ItemBoxAct::Attach, 5, 1, NoItemBoxPlace, 3, 31, 2, 1, 0x0203, 0x0405},
			0x0807060504030201ull}, 92},
		{ItemBoxTacticalIntent{ItemBoxOrder{ItemBoxAct::KeysOff, NoItemBoxSlot, 0, NoItemBoxPlace, 2, NoItemBoxSlot,
			AnyItemBoxObject, 2, 5, 0}, 0x0807060504030201ull}, 92}}};
	for (const PayloadCase& payloadCase : payloads)
	{
		TacticalIntent candidate = intent;
		candidate.payload = payloadCase.payload;
		std::vector<std::uint8_t> candidateBytes;
		CHECK(EncodeTacticalIntent(candidate, candidateBytes) ==
			TacticalIntentCodecResult::Success,
			"every closed intent payload encodes");
		CHECK(candidateBytes.size() == payloadCase.wireSize,
			"every intent payload has its exact wire size");
		TacticalIntent output;
		CHECK(DecodeTacticalIntent(candidateBytes, output) ==
			TacticalIntentCodecResult::Success && SameIntent(candidate, output),
			"every closed intent payload round trips");
	}
	TacticalIntent rideIntent = intent;
	rideIntent.payload = UseVehicleTacticalIntent{TacticalEntityId{0x1234, 0x50607080}, VehicleUse::Seat, 3};
	std::vector<std::uint8_t> rideBytes;
	CHECK(EncodeTacticalIntent(rideIntent, rideBytes) == TacticalIntentCodecResult::Success &&
		rideBytes.size() == 80 && rideBytes[6] == 45 && rideBytes[70] == 8 && rideBytes[72] == 0x34 && rideBytes[73] == 0x12 &&
		rideBytes[77] == 0x50 && rideBytes[78] == 2 && rideBytes[79] == 3,
		"an order about a vehicle names its body, what the merc does there, and the seat");
	std::vector<std::uint8_t> strangeRide = rideBytes, farSeat = rideBytes, leaveWithSeat = rideBytes, bodylessRide = rideBytes;
	strangeRide[78] = 3;
	farSeat[79] = MaximumTacticalVehicleSeats;
	leaveWithSeat[78] = 1;
	std::fill(bodylessRide.begin() + 74, bodylessRide.begin() + 78, std::uint8_t(0));
	for (const auto& broken : {strangeRide, farSeat, leaveWithSeat, bodylessRide})
	{
		TacticalIntent output = sentinel;
		CHECK(DecodeTacticalIntent(broken, output) != TacticalIntentCodecResult::Success && SameIntent(output, sentinel),
			"an unknown use, a seat no vehicle has, a seat to leave for, or no vehicle at all is refused");
	}
	for (const TrapAnswerTacticalIntent& answer : {TrapAnswerTacticalIntent{-1, {}, TrapAnswerDisarm},
		TrapAnswerTacticalIntent{7, {}, 0}, TrapAnswerTacticalIntent{7, {}, 5},
		TrapAnswerTacticalIntent{7, {3, 0}, TrapAnswerDisarm}, TrapAnswerTacticalIntent{7, {3, 1}, TrapAnswerInspect},
		TrapAnswerTacticalIntent{7, {3, 1}, 0}})
	{
		TacticalIntent candidate = intent;
		candidate.payload = answer;
		std::vector<std::uint8_t> refused;
		CHECK(EncodeTacticalIntent(candidate, refused) == TacticalIntentCodecResult::Invalid,
			"a mine takes one of stock's four answers, an item's trap only the disarm");
	}
	// A box stock does not have, a button it does not have, no item, no level.
	for (const UseHandItemTacticalIntent& wrong : {
		UseHandItemTacticalIntent{0x04030201, 0, 0x0605, HandItemQuestion::Timer, 5},
		UseHandItemTacticalIntent{0x04030201, 0, 0x0605, HandItemQuestion::Timer, 0},
		UseHandItemTacticalIntent{0x04030201, 0, 0x0605, HandItemQuestion::None, 1},
		UseHandItemTacticalIntent{0x04030201, 0, 0x0605, HandItemQuestion::DisarmTripwire, 2},
		UseHandItemTacticalIntent{0x04030201, 0, 0x0605, static_cast<HandItemQuestion>(9), 1},
		UseHandItemTacticalIntent{0x04030201, 0, 0}, UseHandItemTacticalIntent{0x04030201, 2, 0x0605},
		UseHandItemTacticalIntent{-1, 0, 0x0605}})
	{
		TacticalIntent refused = intent;
		refused.payload = wrong;
		std::vector<std::uint8_t> refusedBytes;
		CHECK(EncodeTacticalIntent(refused, refusedBytes) != TacticalIntentCodecResult::Success,
			"the item in hand is used on a tile, with one of stock's own answers");
	}
	TacticalIntent attackIntent = intent;
	attackIntent.payload = AimedFirearmAttackTacticalIntent{
		TacticalEntityId{0x1234, 0x50607080}, 6};
	std::vector<std::uint8_t> attackBytes;
	CHECK(EncodeTacticalIntent(attackIntent, attackBytes) ==
			TacticalIntentCodecResult::Success && attackBytes.size() == 81 &&
		attackBytes[6] == 6 && attackBytes[70] == 9 &&
		attackBytes[72] == 0x34 && attackBytes[73] == 0x12 &&
		attackBytes[74] == 0x80 && attackBytes[75] == 0x70 &&
		attackBytes[76] == 0x60 && attackBytes[77] == 0x50 &&
		attackBytes[78] == 6 && attackBytes[79] == 0 && attackBytes[80] == 0,
		"aimed firearm target identity and aim are byte exact");
	attackIntent.payload = AimedFirearmAttackTacticalIntent{
		TacticalEntityId{0x1234, 0x50607080}, 6, 12, 3};
	CHECK(EncodeTacticalIntent(attackIntent, attackBytes) ==
			TacticalIntentCodecResult::Success && attackBytes[79] == 12 && attackBytes[80] == 3,
		"the rounds of full auto and the aimed body part follow the aim");
	// The spread of a burst: its count and always six tiles of three bytes.
	TacticalIntent spreadIntent = intent;
	spreadIntent.payload = FireAtTileTacticalIntent{0x04030201, 1, 2, 14, 2, {0x010203, 0x0a0b0c}};
	std::vector<std::uint8_t> spreadBytes;
	CHECK(EncodeTacticalIntent(spreadIntent, spreadBytes) ==
			TacticalIntentCodecResult::Success && spreadBytes.size() == 98 &&
		spreadBytes[6] == 26 && spreadBytes[70] == 26 && spreadBytes[72] == 1 && spreadBytes[75] == 4 &&
		spreadBytes[76] == 1 && spreadBytes[77] == 2 && spreadBytes[78] == 14 && spreadBytes[79] == 2 &&
		spreadBytes[80] == 3 && spreadBytes[81] == 2 && spreadBytes[82] == 1 &&
		spreadBytes[83] == 0x0c && spreadBytes[84] == 0x0b && spreadBytes[85] == 0x0a && spreadBytes[86] == 0,
		"a spread shot is byte exact");
	for (std::size_t size = 0; size < spreadBytes.size(); ++size)
	{
		TacticalIntent output = sentinel;
		CHECK(DecodeTacticalIntent(spreadBytes.data(), size, output) !=
				TacticalIntentCodecResult::Success && SameIntent(output, sentinel),
			"every truncated spread shot rejects transactionally");
	}
	for (unsigned mutation = 0; mutation < 5; ++mutation)
	{
		auto malformed = spreadBytes;
		if (mutation == 0) malformed[79] = 1;            // one tile is no spread
		else if (mutation == 1) malformed[79] = 7;       // more tiles than there are
		else if (mutation == 2) malformed[79] = 3;       // a counted tile without a number
		else if (mutation == 3) malformed[86] = 1;       // a tile nobody counted
		else malformed[78] = MaximumTacticalAutofireRounds + 1;
		TacticalIntent output = sentinel;
		CHECK(DecodeTacticalIntent(malformed, output) == TacticalIntentCodecResult::Invalid &&
			SameIntent(output, sentinel), "a spread names two to six tiles, no more and no fewer than it counts");
	}
	TacticalIntent scopeIntent = intent;
	scopeIntent.payload = CycleScopeModeTacticalIntent{0x0605, 2};
	std::vector<std::uint8_t> scopeBytes;
	CHECK(EncodeTacticalIntent(scopeIntent, scopeBytes) ==
			TacticalIntentCodecResult::Success && scopeBytes.size() == 75 &&
		scopeBytes[6] == 33 && scopeBytes[70] == 3 && scopeBytes[72] == 5 && scopeBytes[73] == 6 && scopeBytes[74] == 2,
		"the scope key carries the gun and the sight the player saw in kind 33");
	std::vector<std::uint8_t> aimedBlow;
	TacticalIntent blowIntent = intent;
	blowIntent.payload = MeleeAttackTacticalIntent{TacticalEntityId{0x1234, 0x50607080}, true, 1};
	CHECK(EncodeTacticalIntent(blowIntent, aimedBlow) == TacticalIntentCodecResult::Success &&
		aimedBlow.size() == 80 && aimedBlow[78] == 1 && aimedBlow[79] == 1,
		"a blow carries its one aim level and the body part");
	aimedBlow[78] = 2;
	CHECK(DecodeTacticalIntent(aimedBlow, decoded) == TacticalIntentCodecResult::Invalid,
		"the aim of a blow is a strict boolean");
	TacticalIntent reloadIntent = intent;
	reloadIntent.payload = ReloadTacticalIntent{};
	std::vector<std::uint8_t> reloadBytes;
	CHECK(EncodeTacticalIntent(reloadIntent, reloadBytes) ==
			TacticalIntentCodecResult::Success && reloadBytes.size() == 72 &&
		reloadBytes[6] == 7 && reloadBytes[70] == 0 && reloadBytes[71] == 0,
		"reload is a byte-exact zero-payload intent");
	TacticalIntent doorIntent = intent;
	doorIntent.payload = DoorOpenCloseTacticalIntent{
		INT32_C(0x04030201), UINT16_C(0x0605), true};
	std::vector<std::uint8_t> doorBytes;
	CHECK(EncodeTacticalIntent(doorIntent, doorBytes) ==
			TacticalIntentCodecResult::Success && doorBytes.size() == 79 &&
		doorBytes[6] == 8 && doorBytes[70] == 7 &&
		doorBytes[72] == 1 && doorBytes[73] == 2 &&
		doorBytes[74] == 3 && doorBytes[75] == 4 &&
		doorBytes[76] == 5 && doorBytes[77] == 6 &&
		doorBytes[78] == 1,
		"door logical grid, structure token, and desired state are byte exact");
	std::vector<std::uint8_t> malformedDoor = doorBytes;
	malformedDoor[78] = 2;
	CHECK(DecodeTacticalIntent(malformedDoor, decoded) ==
		TacticalIntentCodecResult::Invalid,
		"noncanonical desired-door-state boolean is rejected");
	TacticalIntent passIntent = intent;
	passIntent.payload = PassInterruptTacticalIntent{
		UINT64_C(0x0807060504030201)};
	std::vector<std::uint8_t> passBytes;
	CHECK(EncodeTacticalIntent(passIntent, passBytes) ==
			TacticalIntentCodecResult::Success && passBytes.size() == 80 &&
		passBytes[6] == 9 && passBytes[70] == 8 && passBytes[71] == 0 &&
		passBytes[72] == 1 && passBytes[73] == 2 &&
		passBytes[74] == 3 && passBytes[75] == 4 &&
		passBytes[76] == 5 && passBytes[77] == 6 &&
		passBytes[78] == 7 && passBytes[79] == 8,
		"interrupt pass carries its exact serial in a bounded frame");
	for (std::size_t size = 0; size < passBytes.size(); ++size)
	{
		TacticalIntent output = sentinel;
		CHECK(DecodeTacticalIntent(passBytes.data(), size, output) !=
				TacticalIntentCodecResult::Success &&
			output.commandId == sentinel.commandId,
			"every truncated interrupt pass rejects transactionally");
	}
	std::vector<std::uint8_t> oversizedPass = passBytes;
	oversizedPass.push_back(0);
	CHECK(DecodeTacticalIntent(oversizedPass, decoded) ==
		TacticalIntentCodecResult::Invalid,
		"an interrupt pass with surplus payload bytes is rejected");
	std::vector<std::uint8_t> zeroPass = passBytes;
	std::fill(zeroPass.begin() + 72, zeroPass.end(), 0);
	CHECK(DecodeTacticalIntent(zeroPass, decoded) ==
		TacticalIntentCodecResult::Invalid,
		"a zero interrupt serial is rejected");
	TacticalIntent aidIntent = intent;
	aidIntent.payload = BeginFirstAidTacticalIntent{TacticalEntityId{0x1234, 0x50607080}};
	std::vector<std::uint8_t> aidBytes;
	CHECK(EncodeTacticalIntent(aidIntent, aidBytes) ==
			TacticalIntentCodecResult::Success && aidBytes.size() == 78 &&
		aidBytes[6] == 10 && aidBytes[70] == 6 && aidBytes[71] == 0 &&
		aidBytes[72] == 0x34 && aidBytes[73] == 0x12 &&
		aidBytes[74] == 0x80 && aidBytes[75] == 0x70 &&
		aidBytes[76] == 0x60 && aidBytes[77] == 0x50,
		"first aid carries only its exact six-byte patient identity in kind 10");
	for (std::size_t size = 0; size < aidBytes.size(); ++size)
	{
		TacticalIntent output = sentinel;
		CHECK(DecodeTacticalIntent(aidBytes.data(), size, output) !=
				TacticalIntentCodecResult::Success && SameIntent(output, sentinel),
			"every truncated first-aid intent rejects transactionally");
	}
	for (unsigned mutation = 0; mutation < 5; ++mutation)
	{
		auto invalidAid = aidBytes;
		if (mutation == 0)
			std::fill(invalidAid.begin() + 74, invalidAid.end(), 0);
		else if (mutation == 1)
			invalidAid[70] = 5;
		else if (mutation == 2)
			invalidAid[70] = 7;
		else if (mutation == 3)
			invalidAid.push_back(0);
		else
			invalidAid[71] = 1;
		TacticalIntent output = sentinel;
		CHECK(DecodeTacticalIntent(invalidAid, output) ==
				TacticalIntentCodecResult::Invalid && SameIntent(output, sentinel),
			"first aid rejects missing target incarnation, wrong length, surplus bytes, and oversized length transactionally");
	}

	TacticalIntent swapIntent = intent;
	swapIntent.payload = SwapInventorySlotsTacticalIntent{14, 5, UINT64_C(0x0807060504030201)};
	std::vector<std::uint8_t> swapBytes;
	CHECK(EncodeTacticalIntent(swapIntent, swapBytes) == TacticalIntentCodecResult::Success &&
		swapBytes.size() == 86 && swapBytes[6] == 11 && swapBytes[70] == 14 &&
		swapBytes[71] == 0 && swapBytes[72] == 14 && swapBytes[73] == 0 &&
		swapBytes[74] == 5 && swapBytes[75] == 0,
		"swap pins kind 11, two LE slots, and an independent private inventory revision");
	CHECK(swapBytes[84] == 0 && swapBytes[85] == 255, "a swap of the whole stack names no part of it");
	for (std::size_t index = 0; index < 8; ++index)
		CHECK(swapBytes[76 + index] == index + 1, "private revision is little endian");
	for (std::size_t size = 0; size < swapBytes.size(); ++size)
	{
		TacticalIntent output = sentinel;
		CHECK(DecodeTacticalIntent(swapBytes.data(), size, output) !=
			TacticalIntentCodecResult::Success && SameIntent(output, sentinel),
			"every truncated maximum-size inventory swap rejects transactionally");
	}
	for (unsigned mutation = 0; mutation < 7; ++mutation)
	{
		auto malformedSwap = swapBytes;
		if (mutation == 0) std::fill(malformedSwap.begin() + 76, malformedSwap.end(), 0);
		else if (mutation == 1) malformedSwap[73] = 1;
		else if (mutation == 2) malformedSwap[75] = 1;
		else if (mutation == 3) malformedSwap[74] = 14;
		else if (mutation == 4) malformedSwap[70] = 11;
		else if (mutation == 5) malformedSwap[70] = 13;
		else malformedSwap.push_back(0);
		TacticalIntent output = sentinel;
		CHECK(DecodeTacticalIntent(malformedSwap, output) == TacticalIntentCodecResult::Invalid &&
			SameIntent(output, sentinel),
			"swap rejects zero revision, out-of-bound/same slots, and wrong lengths transactionally");
	}

	TacticalIntent transferIntent = intent;
	transferIntent.payload = TransferInventoryItemTacticalIntent{{0x1234, 0x50607080}, 14, 5,
		UINT64_C(0x0807060504030201), UINT64_C(0x1817161514131211)};
	std::vector<std::uint8_t> transferBytes;
	CHECK(EncodeTacticalIntent(transferIntent, transferBytes) == TacticalIntentCodecResult::Success &&
		transferBytes.size() == MaximumTacticalIntentWireSize && transferBytes.size() == 100 &&
		transferBytes[6] == 12 && transferBytes[70] == 28 && transferBytes[71] == 0 &&
		transferBytes[72] == 0x34 && transferBytes[73] == 0x12 && transferBytes[74] == 0x80 &&
		transferBytes[75] == 0x70 && transferBytes[76] == 0x60 && transferBytes[77] == 0x50 &&
		transferBytes[78] == 14 && transferBytes[79] == 0 &&
		transferBytes[80] == 5 && transferBytes[81] == 0,
		"transfer pins exact target identity, kind, two slots, and payload length");
	for (std::size_t index = 0; index < 8; ++index)
		CHECK(transferBytes[82 + index] == index + 1 && transferBytes[90 + index] == index + 17,
			"both independent private inventory revisions are little endian");
	for (std::size_t size = 0; size < transferBytes.size(); ++size)
	{
		TacticalIntent output = sentinel;
		CHECK(DecodeTacticalIntent(transferBytes.data(), size, output) !=
			TacticalIntentCodecResult::Success && SameIntent(output, sentinel),
			"every truncated transfer rejects without replacing output");
	}
	for (unsigned mutation = 0; mutation < 9; ++mutation)
	{
		auto malformedTransfer = transferBytes;
		if (mutation == 0) std::fill(malformedTransfer.begin() + 82, malformedTransfer.begin() + 90, 0);
		else if (mutation == 1) std::fill(malformedTransfer.begin() + 90, malformedTransfer.end(), 0);
		else if (mutation == 2) std::fill(malformedTransfer.begin() + 74, malformedTransfer.begin() + 78, 0);
		else if (mutation == 3) malformedTransfer[79] = 1;
		else if (mutation == 4) malformedTransfer[81] = 1;
		else if (mutation == 5) malformedTransfer[70] = 27;
		else if (mutation == 6) malformedTransfer[70] = 29;
		else if (mutation == 7) malformedTransfer.push_back(0);
		else std::copy(malformedTransfer.begin() + 64, malformedTransfer.begin() + 70,
			malformedTransfer.begin() + 72);
		TacticalIntent output = sentinel;
		CHECK(DecodeTacticalIntent(malformedTransfer, output) == TacticalIntentCodecResult::Invalid &&
			SameIntent(output, sentinel),
			"transfer rejects zero proofs, absent/self target, out-of-range slots and wrong lengths transactionally");
	}
	for (unsigned mutation = 0; mutation < 6; ++mutation)
	{
		auto invalidTransfer = transferIntent;
		auto& payload = std::get<TransferInventoryItemTacticalIntent>(invalidTransfer.payload);
		if (mutation == 0) payload.target = {};
		else if (mutation == 1) payload.target = invalidTransfer.actor;
		else if (mutation == 2) payload.sourceSlot = 256;
		else if (mutation == 3) payload.destinationSlot = 256;
		else if (mutation == 4) payload.expectedInventoryRevision = 0;
		else payload.expectedTargetInventoryRevision = 0;
		std::vector<std::uint8_t> output{0xaa};
		CHECK(!IsStructurallyValidTacticalIntent(invalidTransfer) &&
			EncodeTacticalIntent(invalidTransfer, output) == TacticalIntentCodecResult::Invalid &&
			output == std::vector<std::uint8_t>({0xaa}),
			"direct malformed transfer encoding preserves previous bytes");
	}

	TacticalIntent pickupIntent = intent;
	pickupIntent.payload = PickupWorldItemTacticalIntent{{0x04030201, 0x08070605}, 14,
		UINT64_C(0x1817161514131211)};
	std::vector<std::uint8_t> pickupBytes;
	CHECK(EncodeTacticalIntent(pickupIntent, pickupBytes) == TacticalIntentCodecResult::Success &&
		pickupBytes.size() == 90 && pickupBytes[6] == 13 && pickupBytes[70] == 18 &&
		pickupBytes[71] == 0 && pickupBytes[80] == 14 && pickupBytes[81] == 0,
		"pickup pins exact kind, destination and 18-byte payload");
	for (std::size_t index = 0; index < 8; ++index)
		CHECK(pickupBytes[72 + index] == index + 1 && pickupBytes[82 + index] == index + 17,
			"pickup item slot/incarnation and private revision are exact little endian");
	for (std::size_t size = 0; size < pickupBytes.size(); ++size)
	{
		TacticalIntent output = sentinel;
		CHECK(DecodeTacticalIntent(pickupBytes.data(), size, output) != TacticalIntentCodecResult::Success &&
			SameIntent(output, sentinel), "every truncated pickup preserves previous intent");
	}
	for (unsigned mutation = 0; mutation < 7; ++mutation)
	{
		auto malformedPickup = pickupBytes;
		if (mutation == 0) std::fill(malformedPickup.begin() + 72, malformedPickup.begin() + 76, 255);
		else if (mutation == 1) std::fill(malformedPickup.begin() + 76, malformedPickup.begin() + 80, 0);
		else if (mutation == 2) malformedPickup[81] = 1;
		else if (mutation == 3) std::fill(malformedPickup.begin() + 82, malformedPickup.end(), 0);
		else if (mutation == 4) malformedPickup[70] = 17;
		else if (mutation == 5) malformedPickup[70] = 19;
		else malformedPickup.push_back(0);
		TacticalIntent output = sentinel;
		CHECK(DecodeTacticalIntent(malformedPickup, output) == TacticalIntentCodecResult::Invalid &&
			SameIntent(output, sentinel), "pickup invalid IDs, revision, slot and exact length reject transactionally");
	}
	for (unsigned mutation = 0; mutation < 4; ++mutation)
	{
		auto invalidPickup = pickupIntent;
		auto& payload = std::get<PickupWorldItemTacticalIntent>(invalidPickup.payload);
		if (mutation == 0) payload.item = {};
		else if (mutation == 1) payload.item.incarnation = 0;
		else if (mutation == 2) payload.destinationSlot = 256;
		else payload.expectedInventoryRevision = 0;
		std::vector<std::uint8_t> output{0xaa};
		CHECK(EncodeTacticalIntent(invalidPickup, output) == TacticalIntentCodecResult::Invalid &&
			output == std::vector<std::uint8_t>({0xaa}), "malformed direct pickup encoding preserves bytes");
	}
	// 11.21: slot 255 asks for stock's world-click pass into the teammate.
	{
		TacticalIntent passIntent = intent;
		passIntent.payload = TransferInventoryItemTacticalIntent{{0x1234, 0x50607080}, 14,
			TransferInventoryItemAutoPlaceSlot, UINT64_C(0x1817161514131211), UINT64_C(0x2827262524232221)};
		std::vector<std::uint8_t> passBytes;
		TacticalIntent passDecoded = sentinel;
		CHECK(TransferInventoryItemAutoPlaceSlot == 255 &&
			EncodeTacticalIntent(passIntent, passBytes) == TacticalIntentCodecResult::Success &&
			DecodeTacticalIntent(passBytes, passDecoded) == TacticalIntentCodecResult::Success &&
			SameIntent(passDecoded, passIntent), "the world-click pass is the same transfer payload with slot 255");
	}
	// 11.16: pocket 255 asks the authority for stock's AutoPlaceObject.
	TacticalIntent autoPickup = pickupIntent;
	std::get<PickupWorldItemTacticalIntent>(autoPickup.payload).destinationSlot = PickupWorldItemAutoPlaceSlot;
	std::vector<std::uint8_t> autoBytes;
	TacticalIntent autoDecoded = sentinel;
	CHECK(PickupWorldItemAutoPlaceSlot == 255 &&
		EncodeTacticalIntent(autoPickup, autoBytes) == TacticalIntentCodecResult::Success && autoBytes.size() == 90 &&
		autoBytes[80] == 255 && autoBytes[81] == 0 &&
		DecodeTacticalIntent(autoBytes, autoDecoded) == TacticalIntentCodecResult::Success &&
		SameIntent(autoDecoded, autoPickup), "the auto-placement pickup is the same 18-byte payload with pocket 255");
		TacticalIntent dropIntent = intent;
	dropIntent.payload = DropInventoryItemTacticalIntent{54, UINT64_C(0x1817161514131211)};
	std::vector<std::uint8_t> dropBytes;
	CHECK(EncodeTacticalIntent(dropIntent, dropBytes) == TacticalIntentCodecResult::Success &&
		dropBytes.size() == 84 && dropBytes[6] == 14 && dropBytes[70] == 12 &&
		dropBytes[71] == 0 && dropBytes[72] == 54 && dropBytes[73] == 0,
		"drop pins kind14 and exact12-byte pocket/revision/part payload without a destination or item ID");
	for (std::size_t index = 0; index < 8; ++index)
		CHECK(dropBytes[74 + index] == index + 17, "drop private revision is exact little endian");
	for (std::size_t size = 0; size < dropBytes.size(); ++size)
	{
		TacticalIntent output = sentinel;
		CHECK(DecodeTacticalIntent(dropBytes.data(), size, output) != TacticalIntentCodecResult::Success &&
			SameIntent(output, sentinel), "every truncated drop preserves previous intent");
	}
	for (unsigned mutation = 0; mutation < 8; ++mutation)
	{
		auto malformedDrop = dropBytes;
		if (mutation == 0) malformedDrop[72] = 255;
		else if (mutation == 1) malformedDrop[72] = 55;
		else if (mutation == 2) malformedDrop[73] = 1;
		else if (mutation == 3) std::fill(malformedDrop.begin() + 74, malformedDrop.end(), 0);
		else if (mutation == 4) malformedDrop[70] = 9;
		else if (mutation == 5) malformedDrop[70] = 11;
		else if (mutation == 6) malformedDrop[7] = 1;
		else malformedDrop.push_back(0);
		TacticalIntent output = sentinel;
		CHECK(DecodeTacticalIntent(malformedDrop, output) == TacticalIntentCodecResult::Invalid &&
			SameIntent(output, sentinel), "drop invalid pocket/revision/length/reserved bytes reject transactionally");
	}
	for (unsigned slot : {0u, 5u, 6u, 13u, 14u, 54u, 55u, 255u, 256u, 65535u})
	{
		dropIntent.payload = DropInventoryItemTacticalIntent{static_cast<std::uint16_t>(slot), 1};
		std::vector<std::uint8_t> output{0xaa};
		const bool supported = slot < 55;
		CHECK(IsStructurallyValidTacticalIntent(dropIntent) == supported &&
			(EncodeTacticalIntent(dropIntent, output) == TacticalIntentCodecResult::Success) == supported &&
			(supported || output == std::vector<std::uint8_t>({0xaa})),
			"drop accepts every carried slot and preserves output for anything else");
	}
	dropIntent.payload = DropInventoryItemTacticalIntent{14, 0};
	std::vector<std::uint8_t> dropSentinel{0xaa};
	CHECK(EncodeTacticalIntent(dropIntent, dropSentinel) == TacticalIntentCodecResult::Invalid &&
		dropSentinel == std::vector<std::uint8_t>({0xaa}), "drop requires a nonzero private revision");
	// Part of a stack: how many, and which one when it is one.
	for (const auto [part, supported] : {std::pair(HeldStackPart{}, true), std::pair(HeldStackPart{255}, true),
		std::pair(HeldStackPart{1, 0}, true), std::pair(HeldStackPart{2, 0}, false), std::pair(HeldStackPart{0, 0}, false)})
	{
		dropIntent.payload = DropInventoryItemTacticalIntent{14, 1, part};
		swapIntent.payload = SwapInventorySlotsTacticalIntent{14, 5, 1, part};
		transferIntent.payload = TransferInventoryItemTacticalIntent{{9, 5}, 14, 5, 1, 1, part};
		CHECK(IsStructurallyValidTacticalIntent(dropIntent) == supported &&
			IsStructurallyValidTacticalIntent(swapIntent) == supported &&
			IsStructurallyValidTacticalIntent(transferIntent) == supported,
			"only a single object of a stack can be named, by its number");
	}
	for (const TacticalIntentPayload& malformed : std::initializer_list<TacticalIntentPayload>{
		PickupPileTacticalIntent{0, 1}, PickupPileTacticalIntent{1, 0},
		DetachItemTacticalIntent{5, 0, 0, 0, 31, 1}, DetachItemTacticalIntent{5, 0, 0, 7, 5, 1},
		DetachItemTacticalIntent{5, 0, 0, 7, 31, 0}, DetachItemTacticalIntent{256, 0, 0, 7, 31, 1},
		ReloadRobotTacticalIntent{{}, 31, 0, 1}, ReloadRobotTacticalIntent{intent.actor, 31, 0, 1},
		ReloadRobotTacticalIntent{{9, 5}, 31, 0, 0},
		ItemBoxTacticalIntent{}, ItemBoxTacticalIntent{ItemBoxOrder{ItemBoxAct::Attach, 5, 1, NoItemBoxPlace, 3, 31, 2, 1, 0x0203, 0x0405}, 0}})
	{
		TacticalIntent bad = intent;
		bad.payload = malformed;
		std::vector<std::uint8_t> output{0xaa};
		CHECK(!IsStructurallyValidTacticalIntent(bad) &&
			EncodeTacticalIntent(bad, output) == TacticalIntentCodecResult::Invalid &&
			output == std::vector<std::uint8_t>({0xaa}),
			"an empty choice, a nameless attachment, a merc for the robot and a missing revision never encode");
	}
	// Stock's item box: every act with what it needs, and nothing it does not.
	{
		using Act = ItemBoxAct;
		const std::uint8_t no = NoItemBoxSlot, off = NoItemBoxPlace, any = AnyItemBoxObject;
		for (const ItemBoxOrder& good : {
			ItemBoxOrder{Act::Attach, 5, 0, off, 0, 31, any, 0, 7, 0}, ItemBoxOrder{Act::Detach, 5, 2, off, 31, no, any, 0, 7, 9},
			ItemBoxOrder{Act::Ammunition, 5, 0, off, off, no, any, 0, 7, 30}, ItemBoxOrder{Act::Ammunition, 5, 0, 4, off, 31, any, 0, 7, 0},
			ItemBoxOrder{Act::Transform, 5, 0, off, off, no, any, 3, 7, 8}, ItemBoxOrder{Act::SplitCrate, 5, 0, off, off, no, any, 0, 7, 0},
			ItemBoxOrder{Act::Arm, 5, 0, off, off, no, any, 16, 7, 0}, ItemBoxOrder{Act::Disarm, 5, 0, off, off, no, any, 0, 7, 0},
			ItemBoxOrder{Act::SetOff, 5, 0, off, off, no, any, 0, 7, 0}, ItemBoxOrder{Act::GrenadeMode, 5, 0, off, off, no, any, 1, 7, 0},
			ItemBoxOrder{Act::KeysOn, no, 0, off, 63, 31, any, 0, 1, 255}, ItemBoxOrder{Act::Merge, 6, 0, off, off, 31, 0, 0, 7, 0}})
		{
			ItemBoxOrder back;
			CHECK(IsStructurallyValidItemBoxOrder(good) && DecodeItemBoxOrder(EncodeItemBoxOrder(good), back) && back == good,
				"every click in the item box has an order that comes back whole");
		}
		for (const ItemBoxOrder& bad : {
			ItemBoxOrder{}, ItemBoxOrder{static_cast<Act>(13), 5, 0, off, off, no, any, 0, 7, 0},
			ItemBoxOrder{Act::Attach, 5, 0, off, 0, no, any, 0, 7, 0}, ItemBoxOrder{Act::Attach, 5, 0, off, 0, 5, any, 0, 7, 0},
			ItemBoxOrder{Act::Attach, 5, 0, off, 32, 31, any, 0, 7, 0}, ItemBoxOrder{Act::Attach, 5, 0, 2, 0, 31, any, 0, 7, 0},
			ItemBoxOrder{Act::Attach, 5, 0, off, 0, 31, any, 2, 7, 0}, ItemBoxOrder{Act::Attach, 55, 0, off, 0, 31, any, 0, 7, 0},
			ItemBoxOrder{Act::Attach, 5, 0, off, 0, 55, any, 0, 7, 0}, ItemBoxOrder{Act::Attach, 5, 0, off, 0, 31, any, 0, 0, 0},
			ItemBoxOrder{Act::Detach, 5, 0, off, 0, no, any, 0, 7, 0}, ItemBoxOrder{Act::Detach, 5, 0, off, 0, 31, any, 0, 7, 9},
			ItemBoxOrder{Act::Detach, 5, 255, off, 0, no, any, 0, 7, 9}, ItemBoxOrder{Act::Detach, 5, 0, off, 0, no, 0, 0, 7, 9},
			ItemBoxOrder{Act::Ammunition, 5, 1, 4, off, no, any, 0, 7, 30}, ItemBoxOrder{Act::Transform, 5, 0, off, off, no, any, 3, 7, 0},
			ItemBoxOrder{Act::SplitCrate, 5, 0, 3, off, no, any, 0, 7, 0}, ItemBoxOrder{Act::Arm, 5, 0, off, off, no, any, 0, 7, 0},
			ItemBoxOrder{Act::Arm, 5, 0, off, off, no, any, 17, 7, 0}, ItemBoxOrder{Act::GrenadeMode, 5, 0, off, off, no, any, 2, 7, 0},
			ItemBoxOrder{Act::KeysOff, no, 0, off, 64, no, any, 1, 1, 0}, ItemBoxOrder{Act::KeysOff, no, 0, off, 1, no, any, 3, 1, 0},
			ItemBoxOrder{Act::KeysOff, 5, 0, off, 1, no, any, 1, 1, 0}, ItemBoxOrder{Act::KeysOn, no, 0, off, 1, no, any, 0, 1, 0},
			ItemBoxOrder{Act::KeysOn, no, 0, off, 1, 31, any, 0, 256, 0}, ItemBoxOrder{Act::Merge, 6, 0, off, 1, 31, 0, 0, 7, 0}})
		{
			ItemBoxOrder back{Act::Disarm};
			CHECK(!IsStructurallyValidItemBoxOrder(bad) && !DecodeItemBoxOrder(EncodeItemBoxOrder(bad), back) &&
				back == ItemBoxOrder{Act::Disarm}, "and an order stock's box could not give is no order");
		}
	}
	std::vector<std::uint8_t> unchanged{0xaa, 0xbb};
	for (std::uint8_t version : {3, 4, 6})
	{
		auto wrongVersion = swapBytes;
		wrongVersion[4] = version;
		TacticalIntent output = sentinel;
		CHECK(DecodeTacticalIntent(wrongVersion, output) == TacticalIntentCodecResult::UnsupportedVersion &&
			SameIntent(output, sentinel), "old and unknown swap intent versions reject transactionally");
	}
	for (SwapInventorySlotsTacticalIntent payload : {
		SwapInventorySlotsTacticalIntent{14, 5, 0}, {14, 14, 1}, {256, 5, 1}, {14, 256, 1}})
	{
		TacticalIntent invalidSwap = swapIntent;
		invalidSwap.payload = payload;
		std::vector<std::uint8_t> unchanged{17, 23};
		CHECK(!IsStructurallyValidTacticalIntent(invalidSwap) &&
			EncodeTacticalIntent(invalidSwap, unchanged) == TacticalIntentCodecResult::Invalid &&
			unchanged == std::vector<std::uint8_t>({17, 23}),
			"invalid private revision and slot operands never partially encode");
	}

	TacticalIntent invalid = intent;
	invalid.commandId = 0;
	CHECK(EncodeTacticalIntent(invalid, unchanged) == TacticalIntentCodecResult::Invalid &&
		unchanged == std::vector<std::uint8_t>({0xaa, 0xbb}),
		"failed encode preserves output");
	invalid = intent;
	invalid.actor = {};
	CHECK(!IsStructurallyValidTacticalIntent(invalid), "invalid actor is structural failure");
	invalid = intent;
	invalid.payload = MoveTacticalIntent{-1, 0, false};
	CHECK(!IsStructurallyValidTacticalIntent(invalid), "negative move grid is rejected");
	invalid = intent;
	invalid.payload = FaceTacticalIntent{8};
	CHECK(!IsStructurallyValidTacticalIntent(invalid), "direction eight is rejected");
	invalid = intent;
	invalid.payload = StanceTacticalIntent{static_cast<TacticalIntentStance>(9)};
	CHECK(!IsStructurallyValidTacticalIntent(invalid), "unknown stance is rejected");
	invalid = intent;
	invalid.payload = AimedFirearmAttackTacticalIntent{
		TacticalEntityId{}, 1};
	CHECK(!IsStructurallyValidTacticalIntent(invalid),
		"unresolved firearm target is rejected");
	invalid = intent;
	invalid.payload = AimedFirearmAttackTacticalIntent{
		TacticalEntityId{2, 1},
		static_cast<std::uint8_t>(MaximumTacticalFirearmAimTime + 1)};
	CHECK(!IsStructurallyValidTacticalIntent(invalid),
		"out-of-range firearm aim is rejected");
	invalid.payload = AimedFirearmAttackTacticalIntent{
		TacticalEntityId{2, 1}, 1, static_cast<std::uint8_t>(MaximumTacticalAutofireRounds + 1)};
	CHECK(!IsStructurallyValidTacticalIntent(invalid), "more rounds than any magazine holds are rejected");
	invalid.payload = AimedFirearmAttackTacticalIntent{
		TacticalEntityId{2, 1}, 1, 0, static_cast<std::uint8_t>(MaximumTacticalAimedBodyPart + 1)};
	CHECK(!IsStructurallyValidTacticalIntent(invalid), "a body part stock does not know is rejected");
	invalid.payload = MeleeAttackTacticalIntent{
		TacticalEntityId{2, 1}, false, static_cast<std::uint8_t>(MaximumTacticalAimedBodyPart + 1)};
	CHECK(!IsStructurallyValidTacticalIntent(invalid), "a blow has stock's body parts too");
	invalid.payload = CycleScopeModeTacticalIntent{0, 0};
	CHECK(!IsStructurallyValidTacticalIntent(invalid), "the scope key names the gun in the hand");
	invalid.payload = CycleScopeModeTacticalIntent{5, static_cast<std::uint8_t>(MaximumTacticalSight + 1)};
	CHECK(!IsStructurallyValidTacticalIntent(invalid), "an unknown sight is rejected");
	invalid = intent;
	invalid.payload = DoorOpenCloseTacticalIntent{-1, 1, true};
	CHECK(!IsStructurallyValidTacticalIntent(invalid),
		"negative logical door grid is rejected");
	invalid.payload = DoorOpenCloseTacticalIntent{100, 0, true};
	CHECK(!IsStructurallyValidTacticalIntent(invalid),
		"zero door structure token is rejected");
	invalid.payload = PassInterruptTacticalIntent{};
	CHECK(!IsStructurallyValidTacticalIntent(invalid),
		"zero interrupt-pass serial is rejected");
	invalid.payload = GiveItemTacticalIntent{TacticalEntityId{0x1234, 0x50607080}, 7, 1};
	CHECK(!IsStructurallyValidTacticalIntent(invalid), "only the two hands and the pockets can be given from");
	invalid.payload = GiveItemTacticalIntent{TacticalEntityId{0x1234, 0x50607080}, 14, 0};
	CHECK(!IsStructurallyValidTacticalIntent(invalid), "a give is bound to a nonzero inventory revision");
	invalid.payload = TalkTacticalIntent{};
	CHECK(!IsStructurallyValidTacticalIntent(invalid), "unresolved talk target is rejected");
	invalid.payload = TalkTacticalIntent{invalid.actor};
	CHECK(!IsStructurallyValidTacticalIntent(invalid), "a merc cannot talk to itself");
	invalid.payload = ConverseTacticalIntent{0, 1};
	CHECK(!IsStructurallyValidTacticalIntent(invalid), "an answer needs a conversation identity");
	invalid.payload = ConverseTacticalIntent{1, 6};
	CHECK(!IsStructurallyValidTacticalIntent(invalid), "only the five stock approaches, the name, give and leave exist");
	for (const std::uint8_t approach : {std::uint8_t{8}, std::uint8_t{10}, std::uint8_t{27}, std::uint8_t{29}, std::uint8_t{255}})
	{
		invalid.payload = ConverseTacticalIntent{1, approach};
		CHECK(!IsStructurallyValidTacticalIntent(invalid), "and nothing beside them");
	}
	for (const std::uint8_t approach : {TacticalConverseWhoAreYou, TacticalConverseGive})
	{
		TacticalIntent question = intent;
		question.payload = ConverseTacticalIntent{1, approach};
		std::vector<std::uint8_t> bytes;
		TacticalIntent back = sentinel;
		CHECK(EncodeTacticalIntent(question, bytes) == TacticalIntentCodecResult::Success && bytes[76] == approach &&
			DecodeTacticalIntent(bytes, back) == TacticalIntentCodecResult::Success && SameIntent(back, question),
			"who are you and give come over the line");
	}
	{
		TacticalIntent answer = intent;
		answer.payload = ConverseTacticalIntent{0x04030201, 0};
		std::vector<std::uint8_t> bytes;
		CHECK(EncodeTacticalIntent(answer, bytes) == TacticalIntentCodecResult::Success && bytes.size() == 77 &&
			bytes[6] == 16 && bytes[70] == 5 && bytes[71] == 0 && bytes[72] == 1 && bytes[75] == 4 &&
			bytes[76] == 0, "leave is kind 16 with a five-byte conversation-plus-approach payload");
		bytes[76] = 6;
		TacticalIntent output = sentinel;
		CHECK(DecodeTacticalIntent(bytes, output) == TacticalIntentCodecResult::Invalid && SameIntent(output, sentinel),
			"an unknown approach byte rejects transactionally");
	}
	invalid.payload = BeginFirstAidTacticalIntent{};
	CHECK(!IsStructurallyValidTacticalIntent(invalid) &&
		EncodeTacticalIntent(invalid, unchanged) == TacticalIntentCodecResult::Invalid &&
		unchanged == std::vector<std::uint8_t>({0xaa, 0xbb}),
		"unresolved first-aid patient cannot encode or replace retained bytes");
}

void TestAuthorityConfigurationAndBindings()
{
	SequentialTokenSource tokens;
	AdmissionRegistry admission(&tokens);
	TacticalIntentAuthority authority(admission);
	CHECK(authority.beginSession(Context()) ==
		TacticalAuthorityConfigurationResult::AdmissionUnavailable,
		"authority fails closed before admission configuration");

	AuthorityConfiguration configuration = Configuration();
	admission.beginSession(configuration);
	TacticalAuthorityContext invalid = Context();
	invalid.revision = 0;
	CHECK(authority.beginSession(invalid) ==
		TacticalAuthorityConfigurationResult::InvalidContext,
		"zero authority context is rejected");
	CHECK(authority.beginSession(Context(0x102)) ==
		TacticalAuthorityConfigurationResult::AdmissionUnavailable,
		"authority epoch must match admission epoch");
	CHECK(authority.beginSession(Context()) ==
		TacticalAuthorityConfigurationResult::Success && authority.configured(),
		"complete matching authority session starts");

	PeerIdentity zero{};
	CHECK(authority.bindActor(zero, TacticalEntityId{1, 1}) ==
		TacticalActorBindingResult::InvalidPeer, "zero actor owner is rejected");
	CHECK(authority.bindActor(Identity(1), TacticalEntityId{}) ==
		TacticalActorBindingResult::InvalidActor, "invalid actor identity is rejected");
	const PeerIdentity owner = Identity(1);
	CHECK(authority.bindActor(owner, TacticalEntityId{1, 1}) ==
		TacticalActorBindingResult::Success, "actor binds to owner");
	CHECK(authority.bindActor(owner, TacticalEntityId{1, 1}) ==
		TacticalActorBindingResult::Success, "same actor binding is idempotent");
	CHECK(authority.actorBindingCount() == 1, "idempotent bind does not consume capacity");
	CHECK(authority.bindActor(Identity(2), TacticalEntityId{1, 1}) ==
		TacticalActorBindingResult::ActorAlreadyOwned,
		"actor cannot be rebound to another peer");
	CHECK(authority.unbindActor(TacticalEntityId{1, 1}), "bound actor can be removed");
	CHECK(!authority.unbindActor(TacticalEntityId{1, 1}),
		"removing absent actor is a no-op");

	for (std::size_t index = 0; index < MaximumAuthoritativeActors; ++index)
	{
		CHECK(authority.bindActor(owner, TacticalEntityId{
			static_cast<std::uint16_t>(index), 1}) ==
			TacticalActorBindingResult::Success,
			"bounded actor table accepts every declared slot");
	}
	CHECK(authority.bindActor(owner, TacticalEntityId{300, 1}) ==
		TacticalActorBindingResult::CapacityReached,
		"actor table refuses overflow");
	CHECK(authority.beginGeneration(7, 1, 1) ==
		TacticalAuthorityConfigurationResult::StaleContext,
		"generation cannot repeat");
	CHECK(authority.beginGeneration(8, 0, 1) ==
		TacticalAuthorityConfigurationResult::InvalidContext,
		"new generation requires nonzero context");
	CHECK(authority.beginGeneration(8, 1, 1) ==
		TacticalAuthorityConfigurationResult::Success,
		"strictly newer generation starts");
	CHECK(authority.actorBindingCount() == 0,
		"generation barrier clears actor bindings");
	CHECK(authority.advanceContext(0, 1) ==
		TacticalAuthorityConfigurationResult::InvalidContext,
		"zero context advance is rejected");
	CHECK(authority.advanceContext(1, 0) ==
		TacticalAuthorityConfigurationResult::InvalidContext,
		"zero turn advance is rejected");
	CHECK(authority.advanceContext(1, 1) ==
		TacticalAuthorityConfigurationResult::Success,
		"unchanged context is idempotent");
	CHECK(authority.advanceContext(2, 2) ==
		TacticalAuthorityConfigurationResult::Success,
		"revision and turn advance monotonically");
	CHECK(authority.advanceContext(1, 2) ==
		TacticalAuthorityConfigurationResult::StaleContext,
		"revision cannot move backwards");
}

void TestAuthorityAuthorization()
{
	SequentialTokenSource tokens;
	AdmissionRegistry admission(&tokens);
	AuthorityConfiguration configuration = Configuration();
	admission.beginSession(configuration);
	const TransportPeer senderA{5001};
	const TransportPeer senderB{5002};
	const TransportPeer senderC{5003};
	const AdmissionResponse peerA = AdmitAndAck(
		admission, senderA, FirstJoin(configuration));
	const AdmissionResponse peerB = AdmitAndAck(
		admission, senderB, FirstJoin(configuration));
	CHECK(peerA.admitted() && peerB.admitted(), "two peers are admitted");

	TacticalIntentAuthority authority(admission);
	CHECK(authority.beginSession(Context()) ==
		TacticalAuthorityConfigurationResult::Success,
		"authority starts over admitted session");
	const TacticalEntityId actorA{10, 1};
	const TacticalEntityId actorB{11, 1};
	CHECK(authority.bindActor(peerA.peerIdentity, actorA) ==
		TacticalActorBindingResult::Success, "peer A owns actor A");
	CHECK(authority.bindActor(peerB.peerIdentity, actorB) ==
		TacticalActorBindingResult::Success, "peer B owns actor B");

	TacticalIntent command = Intent(peerA.peerIdentity, 1, actorA);
	TacticalIntentAuthorizationResult result = authority.authorize(senderA, command);
	CheckReason(result, TacticalIntentAuthorizationReason::None,
		"first owned command is authorized");
	CHECK(result.peerIdentity == peerA.peerIdentity && result.commandId == 1,
		"authorization returns server-resolved peer and command ID");
	CHECK(result.commandConsumed && result.nextExpectedCommandId == 2,
		"authorized command consumes exactly one admission-epoch ID");
	CheckReason(authority.authorize(senderA, command),
		TacticalIntentAuthorizationReason::DuplicateCommand,
		"accepted command cannot be replayed");
	command.commandId = 3;
	CheckReason(authority.authorize(senderA, command),
		TacticalIntentAuthorizationReason::OutOfOrderCommand,
		"command gaps fail closed");

	command.commandId = 2;
	command.actor = actorB;
	result = authority.authorize(senderA, command);
	CheckReason(result,
		TacticalIntentAuthorizationReason::ActorNotOwned,
		"peer cannot command another peer's actor");
	CHECK(result.commandConsumed && result.nextExpectedCommandId == 3,
		"terminal actor rejection consumes its exact expected ID");
	result = authority.authorize(senderA, command);
	CheckReason(result, TacticalIntentAuthorizationReason::DuplicateCommand,
		"replaying a terminal rejection is duplicate before later ACL checks");
	CHECK(!result.commandConsumed && result.nextExpectedCommandId == 3,
		"duplicate rejection cannot consume the command twice");
	command.actor = actorA;
	command.claimedPeerIdentity = peerB.peerIdentity;
	command.commandId = 3;
	result = authority.authorize(senderA, command);
	CheckReason(result,
		TacticalIntentAuthorizationReason::ClaimedIdentityMismatch,
		"payload identity cannot spoof transport-bound peer");
	CHECK(result.commandConsumed && result.nextExpectedCommandId == 4,
		"terminal claimed-identity rejection consumes at most once");
	command.claimedPeerIdentity = peerA.peerIdentity;
	command.commandId = 0;
	result = authority.authorize(senderA, command);
	CheckReason(result,
		TacticalIntentAuthorizationReason::InvalidCommandId,
		"zero command identifier is rejected explicitly");
	CHECK(!result.commandConsumed && result.nextExpectedCommandId == 0,
		"zero command identifier never consumes or exposes a false cursor");
	command.commandId = 4;
	command.payload = FaceTacticalIntent{8};
	result = authority.authorize(senderA, command);
	CheckReason(result,
		TacticalIntentAuthorizationReason::InvalidIntent,
		"direct callers cannot bypass structural intent validation");
	CHECK(!result.commandConsumed,
		"structurally invalid intent does not consume the expected ID");
	command.payload = StopTacticalIntent{};

	command.worldGeneration = 8;
	result = authority.authorize(senderA, command);
	CheckReason(result,
		TacticalIntentAuthorizationReason::WrongGeneration,
		"wrong world generation is rejected");
	CHECK(result.commandConsumed && result.nextExpectedCommandId == 5,
		"current-epoch wrong-generation command terminates ID four");
	command.worldGeneration = 7;
	command.commandId = 5;
	command.baseRevision = 19;
	CheckReason(authority.authorize(senderA, command),
		TacticalIntentAuthorizationReason::StaleRevision,
		"stale base revision is rejected");
	command.commandId = 6;
	command.baseRevision = 21;
	CheckReason(authority.authorize(senderA, command),
		TacticalIntentAuthorizationReason::FutureRevision,
		"future base revision is rejected");
	command.commandId = 7;
	command.baseRevision = 20;
	command.turnSerial = 2;
	CheckReason(authority.authorize(senderA, command),
		TacticalIntentAuthorizationReason::StaleTurn,
		"stale turn serial is rejected");
	command.commandId = 8;
	command.turnSerial = 4;
	CheckReason(authority.authorize(senderA, command),
		TacticalIntentAuthorizationReason::FutureTurn,
		"future turn serial is rejected");
	command.commandId = 9;
	command.turnSerial = 3;
	result = authority.authorize(senderA, command);
	CheckReason(result,
		TacticalIntentAuthorizationReason::None,
		"next unused ID authorizes after terminally consumed rejections");
	CHECK(result.nextExpectedCommandId == 10,
		"authority reports the exact cursor after mixed terminal outcomes");

	TacticalIntent peerBCommand = Intent(peerB.peerIdentity, 1, actorB);
	TacticalIntent peerASpoof = peerBCommand;
	peerASpoof.commandId = 10;
	CheckReason(authority.authorize(senderA, peerASpoof),
		TacticalIntentAuthorizationReason::ClaimedIdentityMismatch,
		"sender A cannot submit peer B envelope");
	CheckReason(authority.authorize(senderC, peerBCommand),
		TacticalIntentAuthorizationReason::NotAdmitted,
		"unknown transport cannot submit an intent");
	CheckReason(authority.authorize(senderB, peerBCommand),
		TacticalIntentAuthorizationReason::None,
		"peer command sequences are independent");

	admission.disconnect(senderA);
	command.commandId = 11;
	CheckReason(authority.authorize(senderA, command),
		TacticalIntentAuthorizationReason::NotAdmitted,
		"disconnect immediately removes command authority");
	const AdmissionResponse rebound = AdmitAndAck(admission,
		senderC, Reconnect(configuration, peerA));
	CHECK(rebound.admitted() && rebound.peerIdentity == peerA.peerIdentity,
		"credential reconnects peer on a new transport");
	CheckReason(authority.authorize(senderA, command),
		TacticalIntentAuthorizationReason::NotAdmitted,
		"reconnect invalidates old transport");
	CheckReason(authority.authorize(senderC, command),
		TacticalIntentAuthorizationReason::None,
		"reconnect preserves peer command sequence");

	CHECK(authority.beginGeneration(8, 1, 1) ==
		TacticalAuthorityConfigurationResult::Success,
		"generation barrier starts after reconnect");
	TacticalIntent generationCommand = Intent(
		peerA.peerIdentity, 12, actorA, TacticalAuthorityContext{0x101, 8, 1, 1});
	CheckReason(authority.authorize(senderC, generationCommand),
		TacticalIntentAuthorizationReason::ActorNotOwned,
		"generation barrier requires fresh actor binding");
	CHECK(authority.bindActor(peerA.peerIdentity, actorA) ==
		TacticalActorBindingResult::Success, "actor rebinds in new generation");
	generationCommand.commandId = 13;
	CheckReason(authority.authorize(senderC, generationCommand),
		TacticalIntentAuthorizationReason::None,
		"command sequence remains session-monotonic across generation");
	CHECK(authority.beginSession(TacticalAuthorityContext{}) ==
		TacticalAuthorityConfigurationResult::InvalidContext &&
		authority.beginSession(
			TacticalAuthorityContext{0x101, 9, 1, 1}) ==
			TacticalAuthorityConfigurationResult::Success,
		"tactical context teardown and reactivation preserve admission ordering");
	CHECK(authority.bindActor(peerA.peerIdentity, actorA) ==
		TacticalActorBindingResult::Success,
		"reactivated tactical context receives fresh actor ACL");
	TacticalIntent reactivated = Intent(peerA.peerIdentity, 14, actorA,
		TacticalAuthorityContext{0x101, 9, 1, 1});
	result = authority.authorize(senderC, reactivated);
	CheckReason(result, TacticalIntentAuthorizationReason::None,
		"reactivated tactical world continues the epoch-wide command cursor");
	CHECK(result.nextExpectedCommandId == 15,
		"reactivated authority exposes its retained next command ID");
}

void TestTransferRequiresBothExactOwnedActors()
{
	SequentialTokenSource tokens;
	AdmissionRegistry admission(&tokens);
	const auto configuration = Configuration();
	admission.beginSession(configuration);
	const TransportPeer senderA{5501};
	const TransportPeer senderB{5502};
	const auto peerA = AdmitAndAck(admission, senderA, FirstJoin(configuration));
	const auto peerB = AdmitAndAck(admission, senderB, FirstJoin(configuration));
	TacticalIntentAuthority authority(admission);
	CHECK(authority.beginSession(Context()) == TacticalAuthorityConfigurationResult::Success,
		"transfer authority starts");
	const TacticalEntityId source{10, 1};
	const TacticalEntityId target{11, 2};
	CHECK(authority.bindActor(peerA.peerIdentity, source) == TacticalActorBindingResult::Success &&
		authority.bindActor(peerB.peerIdentity, target) == TacticalActorBindingResult::Success,
		"transfer source and target begin with different owners");
	auto intent = Intent(peerA.peerIdentity, 1, source);
	intent.payload = TransferInventoryItemTacticalIntent{target, 14, 14, 1, 2};
	auto result = authority.authorize(senderA, intent);
	CHECK(result.reason == TacticalIntentAuthorizationReason::ActorNotOwned &&
		result.commandConsumed && result.nextExpectedCommandId == 2,
		"owning source does not authorize changing another peer's inventory or AP");
	CHECK(authority.unbindActor(target) &&
		authority.bindActor(peerA.peerIdentity, target) == TacticalActorBindingResult::Success,
		"transfer target can be rebound by the trusted coordinator");
	result = authority.authorize(senderA, intent);
	CHECK(result.reason == TacticalIntentAuthorizationReason::DuplicateCommand && !result.commandConsumed,
		"ownership change cannot revive a previously consumed transfer rejection");
	intent.commandId = 2;
	std::get<TransferInventoryItemTacticalIntent>(intent.payload).target.incarnation = 1;
	result = authority.authorize(senderA, intent);
	CHECK(result.reason == TacticalIntentAuthorizationReason::ActorNotOwned && result.commandConsumed,
		"stale target incarnation cannot borrow the replacement actor ownership");
	intent.commandId = 3;
	std::get<TransferInventoryItemTacticalIntent>(intent.payload).target = target;
	result = authority.authorize(senderA, intent);
	CHECK(result && result.commandConsumed && result.nextExpectedCommandId == 4,
		"both exact actors owned by the peer authorize once, including equal slot numbers");
	CHECK(authority.authorize(senderA, intent).reason == TacticalIntentAuthorizationReason::DuplicateCommand,
		"accepted transfer cannot be authorized twice");
}

void TestDropRequiresExactOwnedActor()
{
	SequentialTokenSource tokens;
	AdmissionRegistry admission(&tokens);
	const auto configuration = Configuration();
	admission.beginSession(configuration);
	const TransportPeer senderA{5601};
	const TransportPeer senderB{5602};
	const auto peerA = AdmitAndAck(admission, senderA, FirstJoin(configuration));
	const auto peerB = AdmitAndAck(admission, senderB, FirstJoin(configuration));
	TacticalIntentAuthority authority(admission);
	const TacticalEntityId actor{10, 2};
	CHECK(authority.beginSession(Context()) == TacticalAuthorityConfigurationResult::Success &&
		authority.bindActor(peerA.peerIdentity, actor) == TacticalActorBindingResult::Success,
		"drop authority starts with an exact owned actor");
	auto intent = Intent(peerB.peerIdentity, 1, actor);
	intent.payload = DropInventoryItemTacticalIntent{14, 9};
	auto result = authority.authorize(senderB, intent);
	CHECK(result.reason == TacticalIntentAuthorizationReason::ActorNotOwned && result.commandConsumed,
		"foreign peer cannot drop another actor's source inventory");
	intent = Intent(peerA.peerIdentity, 1, {actor.slot, actor.incarnation - 1});
	intent.payload = DropInventoryItemTacticalIntent{14, 9};
	result = authority.authorize(senderA, intent);
	CHECK(result.reason == TacticalIntentAuthorizationReason::ActorNotOwned && result.commandConsumed,
		"old actor incarnation cannot authorize a replacement occupant's drop");
	intent.commandId = 2;
	intent.actor = actor;
	result = authority.authorize(senderA, intent);
	CHECK(result && result.commandConsumed && result.nextExpectedCommandId == 3 &&
		authority.authorize(senderA, intent).reason == TacticalIntentAuthorizationReason::DuplicateCommand,
		"exact owner authorizes once and duplicate drop cannot execute again");
	CHECK(authority.unbindActor(actor), "trusted assignment change revokes drop actor");
	intent.commandId = 3;
	result = authority.authorize(senderA, intent);
	CHECK(result.reason == TacticalIntentAuthorizationReason::ActorNotOwned && result.commandConsumed,
		"revoked actor assignment denies subsequent drop");
}

void TestAuthoritySessionResetAndPeerBound()
{
	SequentialTokenSource tokens;
	AdmissionRegistry admission(&tokens);
	AuthorityConfiguration first = Configuration(0x201);
	admission.beginSession(first);
	TacticalIntentAuthority authority(admission);
	CHECK(authority.beginSession(TacticalAuthorityContext{0x201, 1, 1, 1}) ==
		TacticalAuthorityConfigurationResult::Success, "first session starts");

	std::array<TransportPeer, MaximumAuthorityPeers> senders{};
	std::array<AdmissionResponse, MaximumAuthorityPeers> peers{};
	for (std::size_t index = 0; index < MaximumAuthorityPeers; ++index)
	{
		senders[index] = TransportPeer{
			static_cast<std::uint64_t>(6000 + index)};
		peers[index] = AdmitAndAck(
			admission, senders[index], FirstJoin(first));
		CHECK(peers[index].admitted(), "fixed peer registry admits declared capacity");
		const TacticalEntityId actor{static_cast<std::uint16_t>(index), 1};
		CHECK(authority.bindActor(peers[index].peerIdentity, actor) ==
			TacticalActorBindingResult::Success, "each admitted peer binds one actor");
		TacticalIntent command = Intent(peers[index].peerIdentity, 1, actor,
			TacticalAuthorityContext{0x201, 1, 1, 1});
		CheckReason(authority.authorize(senders[index], command),
			TacticalIntentAuthorizationReason::None,
			"authority sequence table covers admission capacity exactly");
	}

	AuthorityConfiguration second = Configuration(0x202);
	admission.beginSession(second);
	CHECK(authority.beginSession(TacticalAuthorityContext{0x202, 2, 1, 1}) ==
		TacticalAuthorityConfigurationResult::Success,
		"new admission epoch starts new authority session");
	CHECK(authority.actorBindingCount() == 0,
		"new session clears every prior actor binding");
	const TransportPeer newSender{7000};
	const AdmissionResponse newPeer = AdmitAndAck(
		admission, newSender, FirstJoin(second));
	CHECK(newPeer.admitted(), "new session issues a fresh peer identity");
	const TacticalEntityId actor{20, 1};
	CHECK(authority.bindActor(newPeer.peerIdentity, actor) ==
		TacticalActorBindingResult::Success, "new session binds new actor");
	TacticalIntent command = Intent(newPeer.peerIdentity, 1, actor,
		TacticalAuthorityContext{0x202, 2, 1, 1});
	CheckReason(authority.authorize(newSender, command),
		TacticalIntentAuthorizationReason::None,
		"new session resets command sequence to one");
}

void TestRetiredPeerSequenceCompactionAndChurn()
{
	SequentialTokenSource tokens;
	AdmissionRegistry admission(&tokens);
	const AuthorityConfiguration configuration = Configuration(0x251);
	admission.beginSession(configuration);
	const TacticalAuthorityContext context{0x251, 4, 5, 6};
	TacticalIntentAuthority authority(admission);
	CHECK(authority.beginSession(context) ==
		TacticalAuthorityConfigurationResult::Success,
		"retirement churn authority starts");

	struct LiveSlot
	{
		TransportPeer transport;
		AdmissionResponse admission;
		std::uint64_t nextCommandId = 1;
	};
	std::array<LiveSlot, MaximumAuthorityPeers> live{};
	for (std::size_t index = 0; index < live.size(); ++index)
	{
		live[index].transport = TransportPeer{UINT64_C(9000) + index};
		live[index].admission = AdmitAndAck(admission,
			live[index].transport, FirstJoin(configuration));
		const TacticalEntityId actor{
			static_cast<std::uint16_t>(100 + index), 1};
		CHECK(live[index].admission.admitted() &&
			authority.bindActor(live[index].admission.peerIdentity, actor) ==
				TacticalActorBindingResult::Success,
			"churn fixture admits and binds each initial peer");
		const TacticalIntentAuthorizationResult authorized = authority.authorize(
			live[index].transport, Intent(live[index].admission.peerIdentity,
				live[index].nextCommandId, actor, context));
		CHECK(authorized && authorized.nextExpectedCommandId == 2,
			"every initial identity consumes an authority sequence slot");
		++live[index].nextCommandId;
	}
	CHECK(authority.peerSequenceCount() == MaximumAuthorityPeers,
		"authority sequence table reaches its fixed live-peer capacity");

	for (std::size_t cycle = 0; cycle < 8; ++cycle)
	{
		const std::size_t victim = cycle % live.size();
		const std::uint64_t requestId = UINT64_C(0x1000) + cycle;
		const AdmissionSelfRetirementRegistryBegin begun =
			admission.beginSelfRetirement(live[victim].transport,
				configuration.sessionEpoch, requestId);
		CHECK(begun.result ==
				AdmissionSelfRetirementRegistryResult::Success &&
			begun.peerIdentity == live[victim].admission.peerIdentity &&
			admission.completeSelfRetirement(
				begun.peerIdentity, requestId) ==
					AdmissionSelfRetirementRegistryResult::Success,
			"authenticated victim self-retires before sequence compaction");
		CHECK(authority.canRetirePeerSequence(begun.peerIdentity) &&
			authority.retirePeerSequence(begun.peerIdentity) &&
			authority.peerSequenceCount() == MaximumAuthorityPeers - 1 &&
			authority.retirePeerSequence(begun.peerIdentity) &&
			authority.peerSequenceCount() == MaximumAuthorityPeers - 1,
			"tombstone-gated assigned-peer ACL/sequence compaction is exact and idempotent");

		live[victim] = LiveSlot{};
		live[victim].transport = TransportPeer{UINT64_C(10000) + cycle};
		live[victim].admission = AdmitAndAck(admission,
			live[victim].transport, FirstJoin(configuration));
		CHECK(live[victim].admission.admitted(),
			"a distinct identity takes the freed live admission seat");

		for (std::size_t index = 0; index < live.size(); ++index)
		{
			const TacticalEntityId actor{
				static_cast<std::uint16_t>(100 + index), 1};
			CHECK(authority.bindActor(live[index].admission.peerIdentity, actor) ==
				TacticalActorBindingResult::Success,
				"survivor and replacement ACLs rebuild after compaction");
			const std::uint64_t expected = live[index].nextCommandId;
			const TacticalIntentAuthorizationResult authorized = authority.authorize(
				live[index].transport, Intent(live[index].admission.peerIdentity,
					expected, actor, context));
			CHECK(authorized && authorized.commandConsumed &&
				authorized.nextExpectedCommandId == expected + 1,
				"survivor cursor is unchanged and replacement starts fresh at one");
			++live[index].nextCommandId;
		}
		CHECK(authority.peerSequenceCount() == MaximumAuthorityPeers,
			"each replacement reuses exactly the freed authority slot");
	}
}

void TestAdmissionEpochCannotOutrunAuthority()
{
	SequentialTokenSource tokens;
	AdmissionRegistry admission(&tokens);
	AuthorityConfiguration first = Configuration(0x301);
	admission.beginSession(first);
	const TransportPeer firstSender{8001};
	const AdmissionResponse firstPeer = AdmitAndAck(
		admission, firstSender, FirstJoin(first));
	CHECK(firstPeer.admitted(), "first epoch peer is admitted");

	TacticalIntentAuthority authority(admission);
	const TacticalAuthorityContext staleContext{0x301, 5, 6, 7};
	CHECK(authority.beginSession(staleContext) ==
		TacticalAuthorityConfigurationResult::Success,
		"first authority epoch starts");

	// Deliberately omit authority.beginSession after rotating admission. This is
	// the integration failure mode the explicit context epoch check must contain.
	AuthorityConfiguration second = Configuration(0x302);
	admission.beginSession(second);
	const TransportPeer secondSender{8002};
	const AdmissionResponse secondPeer = AdmitAndAck(
		admission, secondSender, FirstJoin(second));
	CHECK(secondPeer.admitted(), "second epoch peer is admitted");
	const TacticalEntityId actor{30, 1};
	CHECK(authority.bindActor(secondPeer.peerIdentity, actor) ==
		TacticalActorBindingResult::Success,
		"stale authority can be misconfigured with a new peer for the negative test");
	TacticalIntent command = Intent(secondPeer.peerIdentity, 1, actor,
		TacticalAuthorityContext{0x302, staleContext.worldGeneration,
			staleContext.revision, staleContext.turnSerial});
	CheckReason(authority.authorize(secondSender, command),
		TacticalIntentAuthorizationReason::WrongSessionEpoch,
		"new admission epoch cannot authorize against stale authority context");
}
}

int main()
{
	TestIntentCodec();
	TestAuthorityConfigurationAndBindings();
	TestAuthorityAuthorization();
	TestTransferRequiresBothExactOwnedActors();
	TestDropRequiresExactOwnedActor();
	TestAuthoritySessionResetAndPeerBound();
	TestRetiredPeerSequenceCompactionAndChurn();
	TestAdmissionEpochCannotOutrunAuthority();
	if (failures != 0)
	{
		std::printf("%d co-op tactical authority test(s) failed\n", failures);
		return 1;
	}
	std::puts("all co-op tactical authority tests passed");
	return 0;
}
