#include "CoopInventoryProtocol.h"

#include <algorithm>
#include <limits>
#include <utility>

namespace CoopSession
{
namespace
{
constexpr std::uint8_t Magic[] = {'J', '2', 'O', 'I'};
void Write(std::uint8_t*& cursor, std::uint64_t value, unsigned count) noexcept
{
	for (unsigned index = 0; index < count; ++index)
		*cursor++ = static_cast<std::uint8_t>(value >> (index * 8));
}
std::uint64_t Read(const std::uint8_t*& cursor, unsigned count) noexcept
{
	std::uint64_t value = 0;
	for (unsigned index = 0; index < count; ++index)
		value |= static_cast<std::uint64_t>(*cursor++) << (index * 8);
	return value;
}
}

bool operator==(const CoopInventorySlotSummary& left,
	const CoopInventorySlotSummary& right) noexcept
{
	return left.slot == right.slot && left.item == right.item &&
		left.count == right.count && left.firstCondition == right.firstCondition &&
		left.support == right.support && left.statusKind == right.statusKind &&
		left.resourceTotal == right.resourceTotal;
}
bool SameCoopInventoryBesidesNearbyLoot(const CoopOwnerInventorySnapshot& left,
	const CoopOwnerInventorySnapshot& right) noexcept
{
	return left.sessionEpoch == right.sessionEpoch && left.worldGeneration == right.worldGeneration &&
		left.baselineId == right.baselineId && left.inventoryRevision == right.inventoryRevision &&
		left.owner == right.owner && left.actor == right.actor &&
		left.usesNewInventory == right.usesNewInventory && left.slots == right.slots &&
		left.stackObjects == right.stackObjects && left.attachments == right.attachments &&
		left.groundGrid == right.groundGrid && left.groundLevel == right.groundLevel &&
		left.groundItemsTruncated == right.groundItemsTruncated && left.groundItems == right.groundItems &&
		left.disarmPoints == right.disarmPoints && left.minesInReach == right.minesInReach;
}
bool operator==(const CoopOwnerInventorySnapshot& left,
	const CoopOwnerInventorySnapshot& right) noexcept
{
	return SameCoopInventoryBesidesNearbyLoot(left, right) &&
		left.nearbyLoot == right.nearbyLoot && left.nearbyLootTruncated == right.nearbyLootTruncated;
}
bool operator==(const CoopGroundItemSummary& left, const CoopGroundItemSummary& right) noexcept
{
	return left.id == right.id && left.summary == right.summary && left.reach == right.reach &&
		left.knownTrapped == right.knownTrapped;
}
bool operator==(const CoopNearbyLootMarker& left, const CoopNearbyLootMarker& right) noexcept
{
	return left.grid == right.grid && left.level == right.level && left.hasMedicalKit == right.hasMedicalKit &&
		left.height == right.height && left.inContainer == right.inContainer;
}
std::int32_t CoopGroundReachGrid(std::int32_t groundGrid, CoopGroundReach reach,
	std::uint16_t columns, std::uint16_t rows) noexcept
{
	if (columns == 0 || rows == 0 || groundGrid < 0 ||
		groundGrid >= static_cast<std::int64_t>(columns) * rows) return -1;
	const std::int32_t column = groundGrid % columns, row = groundGrid / columns;
	switch (reach)
	{
		case CoopGroundReach::OwnTile: return groundGrid;
		case CoopGroundReach::North: return row > 0 ? groundGrid - columns : -1;
		case CoopGroundReach::East: return column + 1 < columns ? groundGrid + 1 : -1;
		case CoopGroundReach::South: return row + 1 < rows ? groundGrid + columns : -1;
		case CoopGroundReach::West: return column > 0 ? groundGrid - 1 : -1;
	}
	return -1;
}
namespace
{
bool IsValidSlot(const CoopInventorySlotSummary& slot, std::size_t index) noexcept
{
	if (slot.slot != index) return false;
		switch (slot.support)
		{
			case CoopInventorySlotSupport::Empty:
				if (slot.item != 0 || slot.count != 0 || slot.firstCondition != 0) return false;
				break;
			case CoopInventorySlotSupport::OrdinarySwappable:
			case CoopInventorySlotSupport::UnsupportedComplex:
				if (slot.item == 0 || slot.count == 0) return false;
				break;
			default: return false;
		}
		if (slot.support != CoopInventorySlotSupport::OrdinarySwappable &&
			slot.statusKind != CoopInventoryStatusKind::Unknown) return false;
		switch (slot.statusKind)
		{
			case CoopInventoryStatusKind::Unknown:
				if (slot.resourceTotal != 0) return false;
				break;
			case CoopInventoryStatusKind::Condition:
				if (slot.firstCondition < 0 || slot.firstCondition > 100 ||
					slot.resourceTotal != 0) return false;
				break;
			case CoopInventoryStatusKind::MedicalKitPoints:
			case CoopInventoryStatusKind::ToolKitPoints:
				if (slot.firstCondition < 0 || slot.firstCondition > 100 ||
					slot.resourceTotal < static_cast<std::uint32_t>(slot.firstCondition) ||
					slot.resourceTotal > static_cast<std::uint32_t>(slot.firstCondition) +
						(static_cast<std::uint32_t>(slot.count) - 1u) * 100u) return false;
				break;
			case CoopInventoryStatusKind::Money:
				if (slot.firstCondition < 0 || slot.firstCondition > 100 || slot.count != 1 ||
					slot.resourceTotal == 0) return false;
				break;
			case CoopInventoryStatusKind::AmmoRounds:
			{
				const std::uint32_t first = static_cast<std::uint16_t>(slot.firstCondition);
				if (slot.resourceTotal < first || slot.resourceTotal > first +
					(static_cast<std::uint32_t>(slot.count) - 1u) * 65535u) return false;
				break;
			}
			default: return false;
		}
	return true;
}
// Beside the side an item lies on: its booby trap is known.
constexpr std::uint8_t KnownTrapBit = 8;
void WriteSlot(std::uint8_t*& cursor, const CoopInventorySlotSummary& slot,
	CoopGroundReach reach = CoopGroundReach::OwnTile, bool knownTrapped = false) noexcept
{
	Write(cursor, slot.slot, 2);
	Write(cursor, slot.item, 2);
	*cursor++ = slot.count;
	Write(cursor, static_cast<std::uint16_t>(slot.firstCondition), 2);
	*cursor++ = static_cast<std::uint8_t>(slot.support);
	*cursor++ = static_cast<std::uint8_t>(slot.statusKind);
	*cursor++ = static_cast<std::uint8_t>(static_cast<std::uint8_t>(reach) | (knownTrapped ? KnownTrapBit : 0u));
	cursor += 2;
	Write(cursor, slot.resourceTotal, 4);
}
// Only a ground item says where it lies; a merc's slot has zero there.
bool ReadSlot(const std::uint8_t*& cursor, CoopInventorySlotSummary& slot, CoopGroundItemSummary* ground = nullptr) noexcept
{
	slot.slot = static_cast<std::uint16_t>(Read(cursor, 2));
	slot.item = static_cast<std::uint16_t>(Read(cursor, 2));
	slot.count = *cursor++;
	const std::int32_t condition = static_cast<std::uint16_t>(Read(cursor, 2));
	slot.firstCondition = static_cast<std::int16_t>(condition <= 32767 ? condition : condition - 65536);
	slot.support = static_cast<CoopInventorySlotSupport>(*cursor++);
	slot.statusKind = static_cast<CoopInventoryStatusKind>(*cursor++);
	const std::uint8_t where = *cursor++;
	const auto side = static_cast<std::uint8_t>(where & ~KnownTrapBit);
	if (ground ? side > static_cast<std::uint8_t>(CoopGroundReach::West) : where != 0) return false;
	if (ground)
	{
		ground->reach = static_cast<CoopGroundReach>(side);
		ground->knownTrapped = (where & KnownTrapBit) != 0;
	}
	for (unsigned index = 0; index < 2; ++index)
		if (*cursor++ != 0) return false;
	slot.resourceTotal = static_cast<std::uint32_t>(Read(cursor, 4));
	return true;
}
}
bool IsValidCoopInventorySlots(const std::vector<CoopInventorySlotSummary>& slots) noexcept
{
	if (slots.empty() || slots.size() > MaximumCoopInventorySlots) return false;
	for (std::size_t index = 0; index < slots.size(); ++index)
		if (!IsValidSlot(slots[index], index)) return false;
	return true;
}
bool IsValidCoopInventoryDetails(const CoopOwnerInventorySnapshot& snapshot) noexcept
{
	if (snapshot.stackObjects.size() > MaximumCoopStackObjects ||
		snapshot.attachments.size() > MaximumCoopAttachments) return false;
	const auto known = [&](std::uint8_t slot) {
		return slot < snapshot.slots.size() &&
			snapshot.slots[slot].support == CoopInventorySlotSupport::OrdinarySwappable;
	};
	for (std::size_t index = 0; index < snapshot.stackObjects.size();)
	{
		const std::uint8_t slot = snapshot.stackObjects[index].slot;
		if (!known(slot) || (index != 0 && snapshot.stackObjects[index - 1].slot >= slot)) return false;
		const std::size_t count = snapshot.slots[slot].count;
		if (count < 2 || count > snapshot.stackObjects.size() - index) return false;
		for (std::size_t object = 0; object < count; ++object, ++index)
			if (snapshot.stackObjects[index].slot != slot || snapshot.stackObjects[index].object != object) return false;
	}
	for (std::size_t index = 0; index < snapshot.attachments.size(); ++index)
	{
		const auto place = [](const CoopAttachmentSummary& entry) {
			return static_cast<std::uint32_t>(entry.slot) << 16 | static_cast<std::uint32_t>(entry.object) << 8 |
				entry.attachment;
		};
		const CoopAttachmentSummary& entry = snapshot.attachments[index];
		if (!known(entry.slot) || entry.object >= snapshot.slots[entry.slot].count || entry.item == 0 ||
			(index != 0 && place(snapshot.attachments[index - 1]) >= place(entry))) return false;
	}
	return true;
}
bool IsValidCoopGroundItems(const CoopOwnerInventorySnapshot& snapshot) noexcept
{
	if (!IsValidCoopNearbyLoot(snapshot)) return false;
	if (snapshot.groundGrid == -1 || snapshot.groundLevel == -1)
		return snapshot.groundGrid == -1 && snapshot.groundLevel == -1 &&
			snapshot.groundItems.empty() && !snapshot.groundItemsTruncated && snapshot.minesInReach == 0;
	if (snapshot.groundGrid < 0 || snapshot.groundLevel < 0 || snapshot.groundLevel > 1 ||
		snapshot.minesInReach >= (2u << static_cast<unsigned>(CoopGroundReach::West)) ||
		snapshot.groundItems.size() > MaximumCoopGroundItems ||
		(snapshot.groundItemsTruncated && snapshot.groundItems.size() != MaximumCoopGroundItems)) return false;
	for (std::size_t index = 0; index < snapshot.groundItems.size(); ++index)
	{
		const auto& item = snapshot.groundItems[index];
		if (!item.id.valid() || (index != 0 && snapshot.groundItems[index - 1].id.slot >= item.id.slot) ||
			!IsValidSlot(item.summary, index) || item.reach > CoopGroundReach::West ||
			// A plain misc item (a can, a letter, camouflage) has no status kind,
			// on the ground as in a pocket. IsValidSlot keeps its total at zero.
			item.summary.support != CoopInventorySlotSupport::OrdinarySwappable) return false;
	}
	return true;
}
bool IsValidCoopNearbyLoot(const CoopOwnerInventorySnapshot& snapshot) noexcept
{
	if (snapshot.groundGrid == -1 || snapshot.groundLevel == -1)
		return snapshot.groundGrid == -1 && snapshot.groundLevel == -1 &&
			snapshot.nearbyLoot.empty() && !snapshot.nearbyLootTruncated;
	if (snapshot.groundGrid < 0 || snapshot.groundLevel < 0 || snapshot.groundLevel > 1 ||
		snapshot.nearbyLoot.size() > MaximumCoopNearbyLootMarkers ||
		(snapshot.nearbyLootTruncated && snapshot.nearbyLoot.size() != MaximumCoopNearbyLootMarkers)) return false;
	for (std::size_t index = 0; index < snapshot.nearbyLoot.size(); ++index)
	{
		const auto& marker = snapshot.nearbyLoot[index];
		if (marker.grid < 0 || marker.level != snapshot.groundLevel || marker.height > MaximumCoopLootHeight ||
			(index != 0 && snapshot.nearbyLoot[index - 1].grid >= marker.grid)) return false;
	}
	return true;
}
bool IsValidCoopNearbyLootGeometry(const CoopOwnerInventorySnapshot& snapshot,
	std::uint16_t columns, std::uint16_t rows) noexcept
{
	if (!IsValidCoopGroundItems(snapshot)) return false;
	if (snapshot.groundGrid == -1) return true;
	const std::int64_t size = static_cast<std::int64_t>(columns) * rows;
	if (columns == 0 || rows == 0 || snapshot.groundGrid >= size) return false;
	for (const auto& item : snapshot.groundItems)
		if (CoopGroundReachGrid(snapshot.groundGrid, item.reach, columns, rows) < 0) return false;
	const auto originColumn = snapshot.groundGrid % columns;
	const auto originRow = snapshot.groundGrid / columns;
	for (const auto& marker : snapshot.nearbyLoot)
	{
		if (marker.grid >= size) return false;
		const auto dx = marker.grid % columns - originColumn;
		const auto dy = marker.grid / columns - originRow;
		if (dx < -CoopNearbyLootRadius || dx > CoopNearbyLootRadius ||
			dy < -CoopNearbyLootRadius || dy > CoopNearbyLootRadius) return false;
	}
	return true;
}
bool IsValidCoopOwnerInventorySnapshot(const CoopOwnerInventorySnapshot& snapshot) noexcept
{
	return snapshot.sessionEpoch != 0 && snapshot.worldGeneration != 0 &&
		snapshot.baselineId != 0 && snapshot.inventoryRevision != 0 &&
		!IsZero(snapshot.owner) && snapshot.actor.valid() &&
		snapshot.actor.slot < 256 && IsValidCoopInventorySlots(snapshot.slots) &&
		IsValidCoopInventoryDetails(snapshot) &&
		IsValidCoopGroundItems(snapshot);
}
CoopInventoryCodecResult EncodeCoopOwnerInventorySnapshot(
	const CoopOwnerInventorySnapshot& snapshot, std::vector<std::uint8_t>& output) noexcept
{
	if (!IsValidCoopOwnerInventorySnapshot(snapshot)) return CoopInventoryCodecResult::Invalid;
	static_assert(PeerIdentity{}.size() == 16, "owner inventory header contains exact 16-byte peer identity");
	try
	{
		std::vector<std::uint8_t> encoded(CoopOwnerInventoryHeaderWireSize +
			snapshot.slots.size() * CoopInventorySlotWireSize +
			snapshot.groundItems.size() * CoopGroundItemWireSize +
			snapshot.nearbyLoot.size() * CoopNearbyLootMarkerWireSize +
			snapshot.stackObjects.size() * CoopStackObjectWireSize +
			snapshot.attachments.size() * CoopAttachmentWireSize, 0);
		std::uint8_t* cursor = encoded.data();
		std::copy(std::begin(Magic), std::end(Magic), cursor); cursor += 4;
		Write(cursor, CoopInventoryWireVersion, 2);
		Write(cursor, CurrentProtocolVersion, 2);
		Write(cursor, snapshot.sessionEpoch, 8);
		Write(cursor, snapshot.worldGeneration, 8);
		Write(cursor, snapshot.baselineId, 8);
		Write(cursor, snapshot.inventoryRevision, 8);
		std::copy(snapshot.owner.begin(), snapshot.owner.end(), cursor); cursor += snapshot.owner.size();
		Write(cursor, snapshot.actor.slot, 2);
		Write(cursor, snapshot.actor.incarnation, 4);
		Write(cursor, snapshot.slots.size(), 2);
		*cursor++ = snapshot.usesNewInventory ? 1 : 0;
		Write(cursor, static_cast<std::uint32_t>(snapshot.groundGrid), 4);
		*cursor++ = static_cast<std::uint8_t>(snapshot.groundLevel);
		*cursor++ = static_cast<std::uint8_t>(snapshot.groundItems.size());
		*cursor++ = snapshot.groundItemsTruncated ? 1 : 0;
		Write(cursor, snapshot.nearbyLoot.size(), 2);
		*cursor++ = snapshot.nearbyLootTruncated ? 1 : 0;
		*cursor++ = snapshot.disarmPoints;
		*cursor++ = snapshot.minesInReach;
		Write(cursor, snapshot.stackObjects.size(), 2);
		Write(cursor, snapshot.attachments.size(), 2);
		++cursor;
		for (const auto& slot : snapshot.slots)
			WriteSlot(cursor, slot);
		for (const auto& item : snapshot.groundItems)
		{
			Write(cursor, item.id.slot, 4);
			Write(cursor, item.id.incarnation, 4);
			WriteSlot(cursor, item.summary, item.reach, item.knownTrapped);
		}
		for (const auto& marker : snapshot.nearbyLoot)
		{
			Write(cursor, static_cast<std::uint32_t>(marker.grid), 4);
			*cursor++ = static_cast<std::uint8_t>(marker.level);
			// Bit 0 a usable medkit, bits 1-3 the height, bit 4 in a container.
			*cursor++ = static_cast<std::uint8_t>((marker.hasMedicalKit ? 1u : 0u) | marker.height << 1 |
				(marker.inContainer ? 16u : 0u));
		}
		for (const auto& object : snapshot.stackObjects)
		{
			*cursor++ = object.slot;
			*cursor++ = object.object;
			Write(cursor, object.status, 2);
		}
		for (const auto& entry : snapshot.attachments)
		{
			*cursor++ = entry.slot;
			*cursor++ = entry.object;
			*cursor++ = entry.attachment;
			Write(cursor, entry.item, 2);
			Write(cursor, entry.status, 2);
		}
		output = std::move(encoded);
		return CoopInventoryCodecResult::Success;
	}
	catch (...) { return CoopInventoryCodecResult::AllocationFailure; }
}
CoopInventoryCodecResult DecodeCoopOwnerInventorySnapshot(
	const std::uint8_t* bytes, std::size_t size, CoopOwnerInventorySnapshot& output) noexcept
{
	if (!bytes || size < CoopOwnerInventoryHeaderWireSize || size > MaximumCoopOwnerInventoryWireSize ||
		!std::equal(std::begin(Magic), std::end(Magic), bytes)) return CoopInventoryCodecResult::Invalid;
	const std::uint8_t* cursor = bytes + 4;
	if (Read(cursor, 2) != CoopInventoryWireVersion || Read(cursor, 2) != CurrentProtocolVersion)
		return CoopInventoryCodecResult::UnsupportedVersion;
	CoopOwnerInventorySnapshot decoded;
	decoded.sessionEpoch = Read(cursor, 8);
	decoded.worldGeneration = Read(cursor, 8);
	decoded.baselineId = Read(cursor, 8);
	decoded.inventoryRevision = Read(cursor, 8);
	std::copy(cursor, cursor + decoded.owner.size(), decoded.owner.begin()); cursor += decoded.owner.size();
	decoded.actor.slot = static_cast<std::uint16_t>(Read(cursor, 2));
	decoded.actor.incarnation = static_cast<std::uint32_t>(Read(cursor, 4));
	const std::size_t count = static_cast<std::size_t>(Read(cursor, 2));
	const std::uint8_t inventoryMode = *cursor++;
	if (inventoryMode > 1) return CoopInventoryCodecResult::Invalid;
	decoded.usesNewInventory = inventoryMode != 0;
	const std::uint32_t groundGrid = static_cast<std::uint32_t>(Read(cursor, 4));
	decoded.groundGrid = groundGrid <= 0x7fffffffu ? static_cast<std::int32_t>(groundGrid) :
		static_cast<std::int32_t>(-1 - static_cast<std::int64_t>(0xffffffffu - groundGrid));
	const std::uint8_t groundLevel = *cursor++;
	decoded.groundLevel = static_cast<std::int8_t>(groundLevel <= 127 ? groundLevel : groundLevel - 256);
	const std::size_t groundCount = *cursor++;
	const std::uint8_t groundFlags = *cursor++;
	if (groundFlags > 1) return CoopInventoryCodecResult::Invalid;
	decoded.groundItemsTruncated = groundFlags != 0;
	const std::size_t markerCount = static_cast<std::size_t>(Read(cursor, 2));
	const std::uint8_t markerFlags = *cursor++;
	if (markerFlags > 1) return CoopInventoryCodecResult::Invalid;
	decoded.nearbyLootTruncated = markerFlags != 0;
	decoded.disarmPoints = *cursor++;
	decoded.minesInReach = *cursor++;
	const std::size_t stackObjectCount = static_cast<std::size_t>(Read(cursor, 2));
	const std::size_t attachmentCount = static_cast<std::size_t>(Read(cursor, 2));
	if (*cursor++ != 0) return CoopInventoryCodecResult::Invalid;
	if (count == 0 || count > MaximumCoopInventorySlots ||
		groundCount > MaximumCoopGroundItems || markerCount > MaximumCoopNearbyLootMarkers ||
		stackObjectCount > MaximumCoopStackObjects || attachmentCount > MaximumCoopAttachments ||
		size != CoopOwnerInventoryHeaderWireSize + count * CoopInventorySlotWireSize +
			groundCount * CoopGroundItemWireSize + markerCount * CoopNearbyLootMarkerWireSize +
			stackObjectCount * CoopStackObjectWireSize + attachmentCount * CoopAttachmentWireSize)
		return CoopInventoryCodecResult::Invalid;
	try
	{
		decoded.slots.resize(count);
		for (auto& slot : decoded.slots)
			if (!ReadSlot(cursor, slot)) return CoopInventoryCodecResult::Invalid;
		decoded.groundItems.resize(groundCount);
		for (auto& item : decoded.groundItems)
		{
			item.id.slot = static_cast<std::uint32_t>(Read(cursor, 4));
			item.id.incarnation = static_cast<std::uint32_t>(Read(cursor, 4));
			if (!ReadSlot(cursor, item.summary, &item)) return CoopInventoryCodecResult::Invalid;
		}
		decoded.nearbyLoot.resize(markerCount);
		for (auto& marker : decoded.nearbyLoot)
		{
			const auto grid = static_cast<std::uint32_t>(Read(cursor, 4));
			marker.grid = grid <= 0x7fffffffu ? static_cast<std::int32_t>(grid) :
				static_cast<std::int32_t>(-1 - static_cast<std::int64_t>(0xffffffffu - grid));
			const std::uint8_t level = *cursor++;
			marker.level = static_cast<std::int8_t>(level <= 127 ? level : level - 256);
			const std::uint8_t flags = *cursor++;
			if (flags > 31u) return CoopInventoryCodecResult::Invalid;
			marker.hasMedicalKit = (flags & 1u) != 0;
			marker.height = static_cast<std::uint8_t>(flags >> 1 & 7u);
			marker.inContainer = (flags & 16u) != 0;
		}
		decoded.stackObjects.resize(stackObjectCount);
		for (auto& object : decoded.stackObjects)
		{
			object.slot = *cursor++;
			object.object = *cursor++;
			object.status = static_cast<std::uint16_t>(Read(cursor, 2));
		}
		decoded.attachments.resize(attachmentCount);
		for (auto& entry : decoded.attachments)
		{
			entry.slot = *cursor++;
			entry.object = *cursor++;
			entry.attachment = *cursor++;
			entry.item = static_cast<std::uint16_t>(Read(cursor, 2));
			entry.status = static_cast<std::uint16_t>(Read(cursor, 2));
		}
		if (!IsValidCoopOwnerInventorySnapshot(decoded)) return CoopInventoryCodecResult::Invalid;
		output = std::move(decoded);
		return CoopInventoryCodecResult::Success;
	}
	catch (...) { return CoopInventoryCodecResult::AllocationFailure; }
}
}
