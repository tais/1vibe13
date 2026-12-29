#include "CoopTacticalIntent.h"

#include <algorithm>
#include <type_traits>
#include <utility>

namespace CoopSession
{
namespace
{
constexpr std::uint8_t TacticalIntentMagic[4] = {'J', '2', 'C', 'I'};

void WriteU16(std::vector<std::uint8_t>& bytes, std::uint16_t value)
{
	bytes.push_back(static_cast<std::uint8_t>(value));
	bytes.push_back(static_cast<std::uint8_t>(value >> 8));
}

void WriteU32(std::vector<std::uint8_t>& bytes, std::uint32_t value)
{
	for (unsigned shift = 0; shift < 32; shift += 8)
		bytes.push_back(static_cast<std::uint8_t>(value >> shift));
}

void WriteU64(std::vector<std::uint8_t>& bytes, std::uint64_t value)
{
	for (unsigned shift = 0; shift < 64; shift += 8)
		bytes.push_back(static_cast<std::uint8_t>(value >> shift));
}

void WriteI32(std::vector<std::uint8_t>& bytes, std::int32_t value)
{
	WriteU32(bytes, static_cast<std::uint32_t>(value));
}

void WritePart(std::vector<std::uint8_t>& bytes, const HeldStackPart& part)
{
	bytes.push_back(part.count);
	bytes.push_back(part.object);
}

bool ReadU16(
	const std::uint8_t*& input,
	const std::uint8_t* end,
	std::uint16_t& value) noexcept
{
	if (static_cast<std::size_t>(end - input) < 2) return false;
	value = static_cast<std::uint16_t>(input[0]) |
		(static_cast<std::uint16_t>(input[1]) << 8);
	input += 2;
	return true;
}

bool ReadU32(
	const std::uint8_t*& input,
	const std::uint8_t* end,
	std::uint32_t& value) noexcept
{
	if (static_cast<std::size_t>(end - input) < 4) return false;
	value = 0;
	for (unsigned shift = 0; shift < 32; shift += 8)
		value |= static_cast<std::uint32_t>(*input++) << shift;
	return true;
}

bool ReadU64(
	const std::uint8_t*& input,
	const std::uint8_t* end,
	std::uint64_t& value) noexcept
{
	if (static_cast<std::size_t>(end - input) < 8) return false;
	value = 0;
	for (unsigned shift = 0; shift < 64; shift += 8)
		value |= static_cast<std::uint64_t>(*input++) << shift;
	return true;
}

// A tile of a spread, in three bytes.
void WriteSpreadGrid(std::vector<std::uint8_t>& bytes, std::int32_t grid)
{
	for (unsigned shift = 0; shift < 24; shift += 8)
		bytes.push_back(static_cast<std::uint8_t>(static_cast<std::uint32_t>(grid) >> shift));
}

std::int32_t ReadSpreadGrid(const std::uint8_t*& input) noexcept
{
	std::int32_t grid = 0;
	for (unsigned shift = 0; shift < 24; shift += 8)
		grid |= static_cast<std::int32_t>(*input++) << shift;
	return grid;
}

bool ReadI32(
	const std::uint8_t*& input,
	const std::uint8_t* end,
	std::int32_t& value) noexcept
{
	std::uint32_t encoded = 0;
	if (!ReadU32(input, end, encoded)) return false;
	value = encoded <= 0x7fffffffu
		? static_cast<std::int32_t>(encoded)
		: static_cast<std::int32_t>(-1 -
			static_cast<std::int64_t>(0xffffffffu - encoded));
	return true;
}

bool ReadPart(
	const std::uint8_t*& input,
	const std::uint8_t* end,
	HeldStackPart& part) noexcept
{
	if (end - input < 2) return false;
	part.count = *input++;
	part.object = *input++;
	return true;
}

std::size_t PayloadSize(TacticalIntentKind kind) noexcept
{
	switch (kind)
	{
		case TacticalIntentKind::Move: return 7;
		case TacticalIntentKind::Face: return 1;
		case TacticalIntentKind::Stance: return 1;
		case TacticalIntentKind::AimedFirearmAttack: return 9;
		case TacticalIntentKind::DoorOpenClose: return 7;
		case TacticalIntentKind::PassInterrupt: return 8;
		case TacticalIntentKind::BeginFirstAid: return 6;
		case TacticalIntentKind::SwapInventorySlots: return 14;
		case TacticalIntentKind::TransferInventoryItem: return 28;
		case TacticalIntentKind::PickupWorldItem: return 18;
		case TacticalIntentKind::DropInventoryItem: return 12;
		case TacticalIntentKind::Talk: return 6;
		case TacticalIntentKind::Converse: return 5;
		case TacticalIntentKind::GiveItem: return 18;
		case TacticalIntentKind::DoorAction: return 7;
		case TacticalIntentKind::CycleWeaponMode: return 1;
		case TacticalIntentKind::ThrowItem: return 5;
		case TacticalIntentKind::AttachItem: return 13;
		case TacticalIntentKind::ToggleStealth: return 1;
		case TacticalIntentKind::Traverse: return 1;
		case TacticalIntentKind::MeleeAttack: return 8;
		case TacticalIntentKind::UseItem: return 10;
		case TacticalIntentKind::FireAtTile: return 26;
		case TacticalIntentKind::UnloadGun: return 10;
		case TacticalIntentKind::DepositMoney: return 10;
		case TacticalIntentKind::TakeMoney: return 14;
		case TacticalIntentKind::TrapAnswer: return 13;
		case TacticalIntentKind::UseHandItem: return 9;
		case TacticalIntentKind::CycleScopeMode: return 3;
		case TacticalIntentKind::PickupPile: return 16;
		case TacticalIntentKind::DetachItem: return 16;
		case TacticalIntentKind::ReloadRobot: return 17;
		case TacticalIntentKind::UseVehicle: return 8;
		case TacticalIntentKind::ItemBox: return ItemBoxOrderBytes + 8;
		case TacticalIntentKind::Stop:
		case TacticalIntentKind::EndTurn:
		case TacticalIntentKind::Reload: return 0;
	}
	return MaximumTacticalIntentPayloadWireSize + 1;
}
}

bool IsKnownTacticalIntentKind(TacticalIntentKind kind) noexcept
{
	switch (kind)
	{
		case TacticalIntentKind::Move:
		case TacticalIntentKind::Face:
		case TacticalIntentKind::Stance:
		case TacticalIntentKind::Stop:
		case TacticalIntentKind::EndTurn:
		case TacticalIntentKind::AimedFirearmAttack:
		case TacticalIntentKind::Reload:
		case TacticalIntentKind::DoorOpenClose:
		case TacticalIntentKind::PassInterrupt:
		case TacticalIntentKind::BeginFirstAid:
		case TacticalIntentKind::SwapInventorySlots:
		case TacticalIntentKind::TransferInventoryItem:
		case TacticalIntentKind::PickupWorldItem:
		case TacticalIntentKind::DropInventoryItem:
		case TacticalIntentKind::Talk:
		case TacticalIntentKind::Converse:
		case TacticalIntentKind::GiveItem:
		case TacticalIntentKind::DoorAction:
		case TacticalIntentKind::CycleWeaponMode:
		case TacticalIntentKind::ThrowItem:
		case TacticalIntentKind::AttachItem:
		case TacticalIntentKind::ToggleStealth:
		case TacticalIntentKind::Traverse:
		case TacticalIntentKind::MeleeAttack:
		case TacticalIntentKind::UseItem:
		case TacticalIntentKind::FireAtTile:
		case TacticalIntentKind::UnloadGun:
		case TacticalIntentKind::DepositMoney:
		case TacticalIntentKind::TakeMoney:
		case TacticalIntentKind::TrapAnswer:
		case TacticalIntentKind::UseHandItem:
		case TacticalIntentKind::CycleScopeMode:
		case TacticalIntentKind::PickupPile:
		case TacticalIntentKind::DetachItem:
		case TacticalIntentKind::ReloadRobot:
		case TacticalIntentKind::UseVehicle:
		case TacticalIntentKind::ItemBox:
			return true;
	}
	return false;
}

bool IsKnownTacticalIntentStance(TacticalIntentStance stance) noexcept
{
	switch (stance)
	{
		case TacticalIntentStance::Standing:
		case TacticalIntentStance::Crouched:
		case TacticalIntentStance::Prone:
			return true;
	}
	return false;
}

TacticalIntentKind KindOf(const TacticalIntentPayload& payload) noexcept
{
	if (payload.valueless_by_exception())
		return static_cast<TacticalIntentKind>(0);
	return std::visit([](const auto& value) noexcept {
		using Payload = typename std::decay<decltype(value)>::type;
		if constexpr (std::is_same<Payload, MoveTacticalIntent>::value)
			return TacticalIntentKind::Move;
		if constexpr (std::is_same<Payload, FaceTacticalIntent>::value)
			return TacticalIntentKind::Face;
		if constexpr (std::is_same<Payload, StanceTacticalIntent>::value)
			return TacticalIntentKind::Stance;
		if constexpr (std::is_same<Payload, StopTacticalIntent>::value)
			return TacticalIntentKind::Stop;
		if constexpr (std::is_same<Payload, EndTurnTacticalIntent>::value)
			return TacticalIntentKind::EndTurn;
		if constexpr (std::is_same<Payload,
			AimedFirearmAttackTacticalIntent>::value)
			return TacticalIntentKind::AimedFirearmAttack;
		if constexpr (std::is_same<Payload, ReloadTacticalIntent>::value)
			return TacticalIntentKind::Reload;
		if constexpr (std::is_same<Payload,
			DoorOpenCloseTacticalIntent>::value)
			return TacticalIntentKind::DoorOpenClose;
		if constexpr (std::is_same<Payload, BeginFirstAidTacticalIntent>::value)
			return TacticalIntentKind::BeginFirstAid;
		if constexpr (std::is_same<Payload, SwapInventorySlotsTacticalIntent>::value)
			return TacticalIntentKind::SwapInventorySlots;
		if constexpr (std::is_same<Payload, TransferInventoryItemTacticalIntent>::value)
			return TacticalIntentKind::TransferInventoryItem;
		if constexpr (std::is_same<Payload, PickupWorldItemTacticalIntent>::value)
			return TacticalIntentKind::PickupWorldItem;
		if constexpr (std::is_same<Payload, DropInventoryItemTacticalIntent>::value)
			return TacticalIntentKind::DropInventoryItem;
		if constexpr (std::is_same<Payload, TalkTacticalIntent>::value)
			return TacticalIntentKind::Talk;
		if constexpr (std::is_same<Payload, ConverseTacticalIntent>::value)
			return TacticalIntentKind::Converse;
		if constexpr (std::is_same<Payload, GiveItemTacticalIntent>::value)
			return TacticalIntentKind::GiveItem;
		if constexpr (std::is_same<Payload, DoorActionTacticalIntent>::value)
			return TacticalIntentKind::DoorAction;
		if constexpr (std::is_same<Payload, CycleWeaponModeTacticalIntent>::value)
			return TacticalIntentKind::CycleWeaponMode;
		if constexpr (std::is_same<Payload, ThrowItemTacticalIntent>::value)
			return TacticalIntentKind::ThrowItem;
		if constexpr (std::is_same<Payload, AttachItemTacticalIntent>::value)
			return TacticalIntentKind::AttachItem;
		if constexpr (std::is_same<Payload, ToggleStealthTacticalIntent>::value)
			return TacticalIntentKind::ToggleStealth;
		if constexpr (std::is_same<Payload, TraverseTacticalIntent>::value)
			return TacticalIntentKind::Traverse;
		if constexpr (std::is_same<Payload, MeleeAttackTacticalIntent>::value)
			return TacticalIntentKind::MeleeAttack;
		if constexpr (std::is_same<Payload, UseItemTacticalIntent>::value)
			return TacticalIntentKind::UseItem;
		if constexpr (std::is_same<Payload, FireAtTileTacticalIntent>::value)
			return TacticalIntentKind::FireAtTile;
		if constexpr (std::is_same<Payload, UnloadGunTacticalIntent>::value)
			return TacticalIntentKind::UnloadGun;
		if constexpr (std::is_same<Payload, DepositMoneyTacticalIntent>::value)
			return TacticalIntentKind::DepositMoney;
		if constexpr (std::is_same<Payload, TakeMoneyTacticalIntent>::value)
			return TacticalIntentKind::TakeMoney;
		if constexpr (std::is_same<Payload, TrapAnswerTacticalIntent>::value)
			return TacticalIntentKind::TrapAnswer;
		if constexpr (std::is_same<Payload, UseHandItemTacticalIntent>::value)
			return TacticalIntentKind::UseHandItem;
		if constexpr (std::is_same<Payload, CycleScopeModeTacticalIntent>::value)
			return TacticalIntentKind::CycleScopeMode;
		if constexpr (std::is_same<Payload, PickupPileTacticalIntent>::value)
			return TacticalIntentKind::PickupPile;
		if constexpr (std::is_same<Payload, DetachItemTacticalIntent>::value)
			return TacticalIntentKind::DetachItem;
		if constexpr (std::is_same<Payload, ReloadRobotTacticalIntent>::value)
			return TacticalIntentKind::ReloadRobot;
		if constexpr (std::is_same<Payload, UseVehicleTacticalIntent>::value)
			return TacticalIntentKind::UseVehicle;
		if constexpr (std::is_same<Payload, ItemBoxTacticalIntent>::value)
			return TacticalIntentKind::ItemBox;
		return TacticalIntentKind::PassInterrupt;
	}, payload);
}

bool IsStructurallyValidTacticalIntent(const TacticalIntent& intent) noexcept
{
	if (intent.protocolVersion != TacticalIntentWireVersion ||
		intent.sessionEpoch == 0 || IsZero(intent.claimedPeerIdentity) ||
		intent.commandId == 0 || intent.worldGeneration == 0 ||
		intent.baseRevision == 0 || intent.turnSerial == 0 ||
		!intent.actor.valid() || intent.payload.valueless_by_exception())
		return false;

	return std::visit([&intent](const auto& payload) noexcept {
		using Payload = typename std::decay<decltype(payload)>::type;
		if constexpr (std::is_same<Payload, MoveTacticalIntent>::value)
			return payload.destinationGrid >= 0 && !(payload.reverse && payload.exitGrid);
		if constexpr (std::is_same<Payload, FaceTacticalIntent>::value)
			return payload.direction < 8;
		if constexpr (std::is_same<Payload, StanceTacticalIntent>::value)
			return IsKnownTacticalIntentStance(payload.stance);
		if constexpr (std::is_same<Payload,
			AimedFirearmAttackTacticalIntent>::value)
			return payload.target.valid() &&
				payload.aimTime <= MaximumTacticalFirearmAimTime &&
				payload.rounds <= MaximumTacticalAutofireRounds &&
				payload.bodyPart <= MaximumTacticalAimedBodyPart;
		if constexpr (std::is_same<Payload,
			DoorOpenCloseTacticalIntent>::value)
			return payload.baseGrid >= 0 && payload.structureId != 0;
		if constexpr (std::is_same<Payload,
			PassInterruptTacticalIntent>::value)
			return payload.interruptSerial != 0;
		if constexpr (std::is_same<Payload, BeginFirstAidTacticalIntent>::value)
			return payload.target.valid();
		if constexpr (std::is_same<Payload, SwapInventorySlotsTacticalIntent>::value)
			return payload.sourceSlot < 256 && payload.destinationSlot < 256 &&
				payload.sourceSlot != payload.destinationSlot &&
				payload.expectedInventoryRevision != 0 && IsStructurallyValidHeldStackPart(payload.part);
		if constexpr (std::is_same<Payload, TransferInventoryItemTacticalIntent>::value)
			return payload.target.valid() && payload.target != intent.actor &&
				payload.sourceSlot < 256 && payload.destinationSlot < 256 &&
				payload.expectedInventoryRevision != 0 &&
				payload.expectedTargetInventoryRevision != 0 && IsStructurallyValidHeldStackPart(payload.part);
		if constexpr (std::is_same<Payload, PickupWorldItemTacticalIntent>::value)
			return payload.item.valid() && payload.destinationSlot < 256 &&
				payload.expectedInventoryRevision != 0;
		if constexpr (std::is_same<Payload, DropInventoryItemTacticalIntent>::value)
			return payload.sourceSlot < 55 && payload.expectedInventoryRevision != 0 &&
				IsStructurallyValidHeldStackPart(payload.part);
		if constexpr (std::is_same<Payload, TalkTacticalIntent>::value)
			return payload.target.valid() && payload.target != intent.actor;
		if constexpr (std::is_same<Payload, MeleeAttackTacticalIntent>::value)
			return payload.target.valid() && payload.target != intent.actor &&
				payload.bodyPart <= MaximumTacticalAimedBodyPart;
		if constexpr (std::is_same<Payload, ConverseTacticalIntent>::value)
			return payload.conversation != 0 && ValidTacticalConverseApproach(payload.approach);
		if constexpr (std::is_same<Payload, GiveItemTacticalIntent>::value)
			return payload.target.valid() && payload.target != intent.actor &&
				(payload.sourceSlot == 5 || payload.sourceSlot == 6 ||
				 (payload.sourceSlot >= 14 && payload.sourceSlot < 55)) &&
				payload.expectedInventoryRevision != 0 && IsStructurallyValidHeldStackPart(payload.part);
		if constexpr (std::is_same<Payload, DoorActionTacticalIntent>::value)
			return payload.baseGrid >= 0 && payload.structureId != 0 && IsSupportedTacticalDoorAction(payload.action);
		if constexpr (std::is_same<Payload, CycleWeaponModeTacticalIntent>::value)
			return payload.expectedWeaponMode < 10;
		if constexpr (std::is_same<Payload, CycleScopeModeTacticalIntent>::value)
			return payload.expectedHandItem != 0 && payload.expectedSight <= MaximumTacticalSight;
		if constexpr (std::is_same<Payload, ThrowItemTacticalIntent>::value)
			return payload.targetGrid >= 0 && (payload.targetLevel == 0 || payload.targetLevel == 1);
		if constexpr (std::is_same<Payload, AttachItemTacticalIntent>::value)
			return payload.sourceSlot < 256 && payload.targetSlot < 256 && payload.sourceSlot != payload.targetSlot &&
				payload.expectedInventoryRevision != 0;
		if constexpr (std::is_same<Payload, UseItemTacticalIntent>::value ||
			std::is_same<Payload, UnloadGunTacticalIntent>::value ||
			std::is_same<Payload, DepositMoneyTacticalIntent>::value)
			return payload.slot < 256 && payload.expectedInventoryRevision != 0;
		if constexpr (std::is_same<Payload, TakeMoneyTacticalIntent>::value)
			return payload.amount != 0 && payload.amount % 10 == 0 && payload.expectedInventoryRevision != 0 &&
				(payload.slot == TakeMoneyFromAccount ? payload.amount <= MaximumTakenFromAccount : payload.slot < 256);
		if constexpr (std::is_same<Payload, UseVehicleTacticalIntent>::value)
			return payload.vehicle.valid() && payload.use <= VehicleUse::Seat &&
				(payload.use == VehicleUse::Leave ? payload.seat == 0 : payload.seat < MaximumTacticalVehicleSeats);
		if constexpr (std::is_same<Payload, PickupPileTacticalIntent>::value)
			return payload.chosen != 0 && payload.expectedInventoryRevision != 0;
		if constexpr (std::is_same<Payload, DetachItemTacticalIntent>::value)
			return payload.slot < 256 && payload.item != 0 && payload.expectedInventoryRevision != 0 &&
				payload.destinationSlot < 256 && payload.destinationSlot != payload.slot;
		if constexpr (std::is_same<Payload, ReloadRobotTacticalIntent>::value)
			return payload.target.valid() && payload.target != intent.actor && payload.sourceSlot < 256 &&
				payload.expectedInventoryRevision != 0;
		if constexpr (std::is_same<Payload, ItemBoxTacticalIntent>::value)
			return IsStructurallyValidItemBoxOrder(payload.order) && payload.expectedInventoryRevision != 0;
		if constexpr (std::is_same<Payload, TrapAnswerTacticalIntent>::value)
			return payload.grid >= 0 && (payload.item == TacticalWorldItemId{}
				? payload.answer >= TrapAnswerDisarm && payload.answer <= TrapAnswerBlowUp
				: payload.item.valid() && payload.answer == TrapAnswerDisarm);
		if constexpr (std::is_same<Payload, UseHandItemTacticalIntent>::value)
			return payload.grid >= 0 && (payload.level == 0 || payload.level == 1) &&
				payload.expectedHandItem != 0 && IsHandItemAnswer(payload.question, payload.answer);
		if constexpr (std::is_same<Payload, FireAtTileTacticalIntent>::value)
		{
			// A spread has two tiles or more, and nothing behind its last one.
			for (std::size_t tile = 0; tile < payload.spread.size(); ++tile)
				if (tile < payload.spreadCount ? payload.spread[tile] <= 0 || payload.spread[tile] > MaximumTacticalSpreadGrid
					: payload.spread[tile] != 0)
					return false;
			return payload.grid >= 0 && (payload.level == 0 || payload.level == 1) &&
				payload.aimTime <= MaximumTacticalFirearmAimTime &&
				payload.rounds <= MaximumTacticalAutofireRounds &&
				payload.spreadCount != 1 && payload.spreadCount <= MaximumTacticalSpreadTiles;
		}
		return true;
	}, intent.payload);
}

TacticalIntentCodecResult EncodeTacticalIntent(
	const TacticalIntent& intent,
	std::vector<std::uint8_t>& bytes) noexcept
{
	if (!IsStructurallyValidTacticalIntent(intent))
		return TacticalIntentCodecResult::Invalid;
	const TacticalIntentKind kind = KindOf(intent.payload);
	const std::size_t payloadSize = PayloadSize(kind);
	if (!IsKnownTacticalIntentKind(kind) ||
		payloadSize > MaximumTacticalIntentPayloadWireSize)
		return TacticalIntentCodecResult::Invalid;

	try
	{
		std::vector<std::uint8_t> encoded;
		encoded.reserve(TacticalIntentHeaderWireSize + payloadSize);
		encoded.insert(encoded.end(), TacticalIntentMagic,
			TacticalIntentMagic + 4);
		WriteU16(encoded, intent.protocolVersion);
		encoded.push_back(static_cast<std::uint8_t>(kind));
		encoded.push_back(0);
		WriteU64(encoded, intent.sessionEpoch);
		encoded.insert(encoded.end(), intent.claimedPeerIdentity.begin(),
			intent.claimedPeerIdentity.end());
		WriteU64(encoded, intent.commandId);
		WriteU64(encoded, intent.worldGeneration);
		WriteU64(encoded, intent.baseRevision);
		WriteU64(encoded, intent.turnSerial);
		WriteU16(encoded, intent.actor.slot);
		WriteU32(encoded, intent.actor.incarnation);
		WriteU16(encoded, static_cast<std::uint16_t>(payloadSize));

		std::visit([&encoded](const auto& payload) {
			using Payload = typename std::decay<decltype(payload)>::type;
			if constexpr (std::is_same<Payload, MoveTacticalIntent>::value)
			{
				WriteI32(encoded, payload.destinationGrid);
				WriteU16(encoded, payload.movementMode);
				encoded.push_back(static_cast<std::uint8_t>(
					(payload.reverse ? 1u : 0u) | (payload.exitGrid ? 2u : 0u)));
			}
			else if constexpr (std::is_same<Payload, FaceTacticalIntent>::value)
				encoded.push_back(payload.direction);
			else if constexpr (std::is_same<Payload, StanceTacticalIntent>::value)
				encoded.push_back(static_cast<std::uint8_t>(payload.stance));
			else if constexpr (std::is_same<Payload,
				AimedFirearmAttackTacticalIntent>::value)
			{
				WriteU16(encoded, payload.target.slot);
				WriteU32(encoded, payload.target.incarnation);
				encoded.push_back(payload.aimTime);
				encoded.push_back(payload.rounds);
				encoded.push_back(payload.bodyPart);
			}
			else if constexpr (std::is_same<Payload,
				DoorOpenCloseTacticalIntent>::value)
			{
				WriteI32(encoded, payload.baseGrid);
				WriteU16(encoded, payload.structureId);
				encoded.push_back(payload.desiredOpen ? 1u : 0u);
			}
			else if constexpr (std::is_same<Payload, CycleWeaponModeTacticalIntent>::value)
				encoded.push_back(payload.expectedWeaponMode);
			else if constexpr (std::is_same<Payload, CycleScopeModeTacticalIntent>::value)
			{
				WriteU16(encoded, payload.expectedHandItem);
				encoded.push_back(payload.expectedSight);
			}
			else if constexpr (std::is_same<Payload, ThrowItemTacticalIntent>::value)
			{
				WriteI32(encoded, payload.targetGrid);
				encoded.push_back(static_cast<std::uint8_t>(payload.targetLevel));
			}
			else if constexpr (std::is_same<Payload, ToggleStealthTacticalIntent>::value)
				encoded.push_back(payload.expectedStealth ? 1 : 0);
			else if constexpr (std::is_same<Payload, TraverseTacticalIntent>::value)
				encoded.push_back(payload.window ? 1 : 0);
			else if constexpr (std::is_same<Payload, AttachItemTacticalIntent>::value)
			{
				WriteU16(encoded, payload.sourceSlot);
				WriteU16(encoded, payload.targetSlot);
				WriteU64(encoded, payload.expectedInventoryRevision);
				encoded.push_back(payload.object);
			}
			else if constexpr (std::is_same<Payload, UseItemTacticalIntent>::value ||
				std::is_same<Payload, UnloadGunTacticalIntent>::value ||
				std::is_same<Payload, DepositMoneyTacticalIntent>::value)
			{
				WriteU16(encoded, payload.slot);
				WriteU64(encoded, payload.expectedInventoryRevision);
			}
			else if constexpr (std::is_same<Payload, UseVehicleTacticalIntent>::value)
			{
				WriteU16(encoded, payload.vehicle.slot);
				WriteU32(encoded, payload.vehicle.incarnation);
				encoded.push_back(static_cast<std::uint8_t>(payload.use));
				encoded.push_back(payload.seat);
			}
			else if constexpr (std::is_same<Payload, TakeMoneyTacticalIntent>::value)
			{
				WriteU16(encoded, payload.slot);
				WriteU32(encoded, payload.amount);
				WriteU64(encoded, payload.expectedInventoryRevision);
			}
			else if constexpr (std::is_same<Payload, TrapAnswerTacticalIntent>::value)
			{
				WriteI32(encoded, payload.grid);
				WriteU32(encoded, payload.item.slot);
				WriteU32(encoded, payload.item.incarnation);
				encoded.push_back(payload.answer);
			}
			else if constexpr (std::is_same<Payload, UseHandItemTacticalIntent>::value)
			{
				WriteI32(encoded, payload.grid);
				encoded.push_back(static_cast<std::uint8_t>(payload.level));
				WriteU16(encoded, payload.expectedHandItem);
				encoded.push_back(static_cast<std::uint8_t>(payload.question));
				encoded.push_back(payload.answer);
			}
			else if constexpr (std::is_same<Payload, PickupPileTacticalIntent>::value)
			{
				WriteU64(encoded, payload.chosen);
				WriteU64(encoded, payload.expectedInventoryRevision);
			}
			else if constexpr (std::is_same<Payload, DetachItemTacticalIntent>::value)
			{
				WriteU16(encoded, payload.slot);
				encoded.push_back(payload.object);
				encoded.push_back(payload.attachment);
				WriteU16(encoded, payload.item);
				WriteU16(encoded, payload.destinationSlot);
				WriteU64(encoded, payload.expectedInventoryRevision);
			}
			else if constexpr (std::is_same<Payload, ReloadRobotTacticalIntent>::value)
			{
				WriteU16(encoded, payload.target.slot);
				WriteU32(encoded, payload.target.incarnation);
				WriteU16(encoded, payload.sourceSlot);
				encoded.push_back(payload.object);
				WriteU64(encoded, payload.expectedInventoryRevision);
			}
			else if constexpr (std::is_same<Payload, ItemBoxTacticalIntent>::value)
			{
				const auto order = EncodeItemBoxOrder(payload.order);
				encoded.insert(encoded.end(), order.begin(), order.end());
				WriteU64(encoded, payload.expectedInventoryRevision);
			}
			else if constexpr (std::is_same<Payload, FireAtTileTacticalIntent>::value)
			{
				WriteI32(encoded, payload.grid);
				encoded.push_back(static_cast<std::uint8_t>(payload.level));
				encoded.push_back(payload.aimTime);
				encoded.push_back(payload.rounds);
				encoded.push_back(payload.spreadCount);
				for (const std::int32_t tile : payload.spread) WriteSpreadGrid(encoded, tile);
			}
			else if constexpr (std::is_same<Payload, DoorActionTacticalIntent>::value)
			{
				WriteI32(encoded, payload.baseGrid);
				WriteU16(encoded, payload.structureId);
				encoded.push_back(payload.action);
			}
			else if constexpr (std::is_same<Payload,
				PassInterruptTacticalIntent>::value)
				WriteU64(encoded, payload.interruptSerial);
			else if constexpr (std::is_same<Payload, BeginFirstAidTacticalIntent>::value ||
				std::is_same<Payload, TalkTacticalIntent>::value)
			{
				WriteU16(encoded, payload.target.slot);
				WriteU32(encoded, payload.target.incarnation);
			}
			else if constexpr (std::is_same<Payload, MeleeAttackTacticalIntent>::value)
			{
				WriteU16(encoded, payload.target.slot);
				WriteU32(encoded, payload.target.incarnation);
				encoded.push_back(payload.aimed ? 1 : 0);
				encoded.push_back(payload.bodyPart);
			}
			else if constexpr (std::is_same<Payload, ConverseTacticalIntent>::value)
			{
				WriteU32(encoded, payload.conversation);
				encoded.push_back(payload.approach);
			}
			else if constexpr (std::is_same<Payload, GiveItemTacticalIntent>::value)
			{
				WriteU16(encoded, payload.target.slot);
				WriteU32(encoded, payload.target.incarnation);
				WriteU16(encoded, payload.sourceSlot);
				WriteU64(encoded, payload.expectedInventoryRevision);
				WritePart(encoded, payload.part);
			}
			else if constexpr (std::is_same<Payload, SwapInventorySlotsTacticalIntent>::value)
			{
				WriteU16(encoded, payload.sourceSlot);
				WriteU16(encoded, payload.destinationSlot);
				WriteU64(encoded, payload.expectedInventoryRevision);
				WritePart(encoded, payload.part);
			}
			else if constexpr (std::is_same<Payload, TransferInventoryItemTacticalIntent>::value)
			{
				WriteU16(encoded, payload.target.slot);
				WriteU32(encoded, payload.target.incarnation);
				WriteU16(encoded, payload.sourceSlot);
				WriteU16(encoded, payload.destinationSlot);
				WriteU64(encoded, payload.expectedInventoryRevision);
				WriteU64(encoded, payload.expectedTargetInventoryRevision);
				WritePart(encoded, payload.part);
			}
			else if constexpr (std::is_same<Payload, PickupWorldItemTacticalIntent>::value)
			{
				WriteU32(encoded, payload.item.slot);
				WriteU32(encoded, payload.item.incarnation);
				WriteU16(encoded, payload.destinationSlot);
				WriteU64(encoded, payload.expectedInventoryRevision);
			}
			else if constexpr (std::is_same<Payload, DropInventoryItemTacticalIntent>::value)
			{
				WriteU16(encoded, payload.sourceSlot);
				WriteU64(encoded, payload.expectedInventoryRevision);
				WritePart(encoded, payload.part);
			}
		}, intent.payload);

		if (encoded.size() != TacticalIntentHeaderWireSize + payloadSize)
			return TacticalIntentCodecResult::Invalid;
		bytes = std::move(encoded);
		return TacticalIntentCodecResult::Success;
	}
	catch (...)
	{
		return TacticalIntentCodecResult::AllocationFailure;
	}
}

TacticalIntentCodecResult DecodeTacticalIntent(
	const std::uint8_t* bytes,
	std::size_t size,
	TacticalIntent& intent) noexcept
{
	if (bytes == nullptr || size < TacticalIntentHeaderWireSize ||
		size > MaximumTacticalIntentWireSize)
		return TacticalIntentCodecResult::Invalid;
	if (!std::equal(TacticalIntentMagic, TacticalIntentMagic + 4, bytes))
		return TacticalIntentCodecResult::Invalid;

	const std::uint8_t* input = bytes + 4;
	const std::uint8_t* end = bytes + size;
	TacticalIntent decoded;
	if (!ReadU16(input, end, decoded.protocolVersion))
		return TacticalIntentCodecResult::Invalid;
	if (decoded.protocolVersion != TacticalIntentWireVersion)
		return TacticalIntentCodecResult::UnsupportedVersion;
	if (end - input < 2) return TacticalIntentCodecResult::Invalid;
	const TacticalIntentKind kind =
		static_cast<TacticalIntentKind>(*input++);
	if (!IsKnownTacticalIntentKind(kind) || *input++ != 0)
		return TacticalIntentCodecResult::Invalid;
	if (!ReadU64(input, end, decoded.sessionEpoch) || end - input < 16)
		return TacticalIntentCodecResult::Invalid;
	std::copy(input, input + 16, decoded.claimedPeerIdentity.begin());
	input += 16;
	std::uint16_t payloadSize = 0;
	if (!ReadU64(input, end, decoded.commandId) ||
		!ReadU64(input, end, decoded.worldGeneration) ||
		!ReadU64(input, end, decoded.baseRevision) ||
		!ReadU64(input, end, decoded.turnSerial) ||
		!ReadU16(input, end, decoded.actor.slot) ||
		!ReadU32(input, end, decoded.actor.incarnation) ||
		!ReadU16(input, end, payloadSize) ||
		payloadSize != PayloadSize(kind) ||
		static_cast<std::size_t>(end - input) != payloadSize)
		return TacticalIntentCodecResult::Invalid;

	switch (kind)
	{
		case TacticalIntentKind::Move:
		{
			MoveTacticalIntent payload;
			std::uint8_t flags = 0;
			if (!ReadI32(input, end, payload.destinationGrid) ||
				!ReadU16(input, end, payload.movementMode) || input == end)
				return TacticalIntentCodecResult::Invalid;
			// 0 forward, 1 reverse, 2 an exit walk (never backwards: 3 is invalid).
			flags = *input++;
			if (flags > 2) return TacticalIntentCodecResult::Invalid;
			payload.reverse = (flags & 1u) != 0;
			payload.exitGrid = (flags & 2u) != 0;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::Face:
			decoded.payload = FaceTacticalIntent{*input++};
			break;
		case TacticalIntentKind::Stance:
			decoded.payload = StanceTacticalIntent{
				static_cast<TacticalIntentStance>(*input++)};
			break;
		case TacticalIntentKind::Stop:
			decoded.payload = StopTacticalIntent{};
			break;
		case TacticalIntentKind::EndTurn:
			decoded.payload = EndTurnTacticalIntent{};
			break;
		case TacticalIntentKind::Reload:
			decoded.payload = ReloadTacticalIntent{};
			break;
		case TacticalIntentKind::AimedFirearmAttack:
		{
			AimedFirearmAttackTacticalIntent payload;
			if (!ReadU16(input, end, payload.target.slot) ||
				!ReadU32(input, end, payload.target.incarnation) ||
				end - input < 3)
				return TacticalIntentCodecResult::Invalid;
			payload.aimTime = *input++;
			payload.rounds = *input++;
			payload.bodyPart = *input++;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::BeginFirstAid:
		{
			BeginFirstAidTacticalIntent payload;
			if (!ReadU16(input, end, payload.target.slot) ||
				!ReadU32(input, end, payload.target.incarnation))
				return TacticalIntentCodecResult::Invalid;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::Talk:
		{
			TalkTacticalIntent payload;
			if (!ReadU16(input, end, payload.target.slot) ||
				!ReadU32(input, end, payload.target.incarnation))
				return TacticalIntentCodecResult::Invalid;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::GiveItem:
		{
			GiveItemTacticalIntent payload;
			if (!ReadU16(input, end, payload.target.slot) ||
				!ReadU32(input, end, payload.target.incarnation) ||
				!ReadU16(input, end, payload.sourceSlot) ||
				!ReadU64(input, end, payload.expectedInventoryRevision) ||
				!ReadPart(input, end, payload.part))
				return TacticalIntentCodecResult::Invalid;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::Converse:
		{
			ConverseTacticalIntent payload;
			if (!ReadU32(input, end, payload.conversation) || input == end)
				return TacticalIntentCodecResult::Invalid;
			payload.approach = *input++;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::DoorOpenClose:
		{
			DoorOpenCloseTacticalIntent payload;
			if (!ReadI32(input, end, payload.baseGrid) ||
				!ReadU16(input, end, payload.structureId) || input == end)
				return TacticalIntentCodecResult::Invalid;
			const std::uint8_t desiredOpen = *input++;
			if (desiredOpen > 1) return TacticalIntentCodecResult::Invalid;
			payload.desiredOpen = desiredOpen != 0;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::ToggleStealth:
		{
			if (input == end || *input > 1) return TacticalIntentCodecResult::Invalid;
			decoded.payload = ToggleStealthTacticalIntent{*input++ != 0};
			break;
		}
		case TacticalIntentKind::Traverse:
		{
			if (input == end || *input > 1) return TacticalIntentCodecResult::Invalid;
			decoded.payload = TraverseTacticalIntent{*input++ != 0};
			break;
		}
		case TacticalIntentKind::MeleeAttack:
		{
			MeleeAttackTacticalIntent payload;
			if (!ReadU16(input, end, payload.target.slot) ||
				!ReadU32(input, end, payload.target.incarnation) ||
				end - input < 2 || *input > 1)
				return TacticalIntentCodecResult::Invalid;
			payload.aimed = *input++ != 0;
			payload.bodyPart = *input++;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::FireAtTile:
		{
			FireAtTileTacticalIntent payload;
			if (!ReadI32(input, end, payload.grid) || end - input < 22)
				return TacticalIntentCodecResult::Invalid;
			payload.level = static_cast<std::int8_t>(*input++);
			payload.aimTime = *input++;
			payload.rounds = *input++;
			payload.spreadCount = *input++;
			for (std::int32_t& tile : payload.spread) tile = ReadSpreadGrid(input);
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::UnloadGun:
		{
			UnloadGunTacticalIntent payload;
			if (!ReadU16(input, end, payload.slot) ||
				!ReadU64(input, end, payload.expectedInventoryRevision))
				return TacticalIntentCodecResult::Invalid;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::UseVehicle:
		{
			UseVehicleTacticalIntent payload;
			if (!ReadU16(input, end, payload.vehicle.slot) ||
				!ReadU32(input, end, payload.vehicle.incarnation) ||
				end - input < 2)
				return TacticalIntentCodecResult::Invalid;
			payload.use = static_cast<VehicleUse>(*input++);
			payload.seat = *input++;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::TakeMoney:
		{
			TakeMoneyTacticalIntent payload;
			if (!ReadU16(input, end, payload.slot) ||
				!ReadU32(input, end, payload.amount) ||
				!ReadU64(input, end, payload.expectedInventoryRevision))
				return TacticalIntentCodecResult::Invalid;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::TrapAnswer:
		{
			TrapAnswerTacticalIntent payload;
			if (!ReadI32(input, end, payload.grid) ||
				!ReadU32(input, end, payload.item.slot) ||
				!ReadU32(input, end, payload.item.incarnation) || input == end)
				return TacticalIntentCodecResult::Invalid;
			payload.answer = *input++;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::DepositMoney:
		{
			DepositMoneyTacticalIntent payload;
			if (!ReadU16(input, end, payload.slot) ||
				!ReadU64(input, end, payload.expectedInventoryRevision))
				return TacticalIntentCodecResult::Invalid;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::UseHandItem:
		{
			UseHandItemTacticalIntent payload;
			if (!ReadI32(input, end, payload.grid) || input == end) return TacticalIntentCodecResult::Invalid;
			payload.level = static_cast<std::int8_t>(*input++);
			if (!ReadU16(input, end, payload.expectedHandItem) || end - input < 2)
				return TacticalIntentCodecResult::Invalid;
			payload.question = static_cast<HandItemQuestion>(*input++);
			payload.answer = *input++;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::UseItem:
		{
			UseItemTacticalIntent payload;
			if (!ReadU16(input, end, payload.slot) ||
				!ReadU64(input, end, payload.expectedInventoryRevision))
				return TacticalIntentCodecResult::Invalid;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::AttachItem:
		{
			AttachItemTacticalIntent payload;
			if (!ReadU16(input, end, payload.sourceSlot) ||
				!ReadU16(input, end, payload.targetSlot) ||
				!ReadU64(input, end, payload.expectedInventoryRevision) || input == end)
				return TacticalIntentCodecResult::Invalid;
			payload.object = *input++;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::PickupPile:
		{
			PickupPileTacticalIntent payload;
			if (!ReadU64(input, end, payload.chosen) ||
				!ReadU64(input, end, payload.expectedInventoryRevision))
				return TacticalIntentCodecResult::Invalid;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::DetachItem:
		{
			DetachItemTacticalIntent payload;
			if (!ReadU16(input, end, payload.slot) || end - input < 2)
				return TacticalIntentCodecResult::Invalid;
			payload.object = *input++;
			payload.attachment = *input++;
			if (!ReadU16(input, end, payload.item) ||
				!ReadU16(input, end, payload.destinationSlot) ||
				!ReadU64(input, end, payload.expectedInventoryRevision))
				return TacticalIntentCodecResult::Invalid;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::ReloadRobot:
		{
			ReloadRobotTacticalIntent payload;
			if (!ReadU16(input, end, payload.target.slot) ||
				!ReadU32(input, end, payload.target.incarnation) ||
				!ReadU16(input, end, payload.sourceSlot) || input == end)
				return TacticalIntentCodecResult::Invalid;
			payload.object = *input++;
			if (!ReadU64(input, end, payload.expectedInventoryRevision))
				return TacticalIntentCodecResult::Invalid;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::ItemBox:
		{
			ItemBoxTacticalIntent payload;
			std::array<std::uint8_t, ItemBoxOrderBytes> order{};
			std::copy(input, input + order.size(), order.begin());
			input += order.size();
			if (!DecodeItemBoxOrder(order, payload.order) ||
				!ReadU64(input, end, payload.expectedInventoryRevision))
				return TacticalIntentCodecResult::Invalid;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::ThrowItem:
		{
			ThrowItemTacticalIntent payload;
			if (!ReadI32(input, end, payload.targetGrid) || input == end) return TacticalIntentCodecResult::Invalid;
			const std::uint8_t level = *input++;
			if (payload.targetGrid < 0 || level > 1) return TacticalIntentCodecResult::Invalid;
			payload.targetLevel = static_cast<std::int8_t>(level);
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::CycleWeaponMode:
		{
			CycleWeaponModeTacticalIntent payload;
			if (input == end) return TacticalIntentCodecResult::Invalid;
			payload.expectedWeaponMode = *input++;
			if (payload.expectedWeaponMode >= 10) return TacticalIntentCodecResult::Invalid;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::CycleScopeMode:
		{
			CycleScopeModeTacticalIntent payload;
			if (!ReadU16(input, end, payload.expectedHandItem) || input == end)
				return TacticalIntentCodecResult::Invalid;
			payload.expectedSight = *input++;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::DoorAction:
		{
			DoorActionTacticalIntent payload;
			if (!ReadI32(input, end, payload.baseGrid) ||
				!ReadU16(input, end, payload.structureId) || input == end)
				return TacticalIntentCodecResult::Invalid;
			payload.action = *input++;
			if (!IsSupportedTacticalDoorAction(payload.action)) return TacticalIntentCodecResult::Invalid;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::SwapInventorySlots:
		{
			SwapInventorySlotsTacticalIntent payload;
			if (!ReadU16(input, end, payload.sourceSlot) ||
				!ReadU16(input, end, payload.destinationSlot) ||
				!ReadU64(input, end, payload.expectedInventoryRevision) ||
				!ReadPart(input, end, payload.part))
				return TacticalIntentCodecResult::Invalid;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::PassInterrupt:
		{
			PassInterruptTacticalIntent payload;
			if (!ReadU64(input, end, payload.interruptSerial))
				return TacticalIntentCodecResult::Invalid;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::TransferInventoryItem:
		{
			TransferInventoryItemTacticalIntent payload;
			if (!ReadU16(input, end, payload.target.slot) ||
				!ReadU32(input, end, payload.target.incarnation) ||
				!ReadU16(input, end, payload.sourceSlot) ||
				!ReadU16(input, end, payload.destinationSlot) ||
				!ReadU64(input, end, payload.expectedInventoryRevision) ||
				!ReadU64(input, end, payload.expectedTargetInventoryRevision) ||
				!ReadPart(input, end, payload.part))
				return TacticalIntentCodecResult::Invalid;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::PickupWorldItem:
		{
			PickupWorldItemTacticalIntent payload;
			if (!ReadU32(input, end, payload.item.slot) ||
				!ReadU32(input, end, payload.item.incarnation) ||
				!ReadU16(input, end, payload.destinationSlot) ||
				!ReadU64(input, end, payload.expectedInventoryRevision))
				return TacticalIntentCodecResult::Invalid;
			decoded.payload = payload;
			break;
		}
		case TacticalIntentKind::DropInventoryItem:
		{
			DropInventoryItemTacticalIntent payload;
			if (!ReadU16(input, end, payload.sourceSlot) ||
				!ReadU64(input, end, payload.expectedInventoryRevision) ||
				!ReadPart(input, end, payload.part))
				return TacticalIntentCodecResult::Invalid;
			decoded.payload = payload;
			break;
		}
	}

	if (input != end || !IsStructurallyValidTacticalIntent(decoded))
		return TacticalIntentCodecResult::Invalid;
	intent = std::move(decoded);
	return TacticalIntentCodecResult::Success;
}
}
