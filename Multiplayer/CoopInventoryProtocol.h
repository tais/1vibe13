#ifndef MULTIPLAYER_COOP_INVENTORY_PROTOCOL_H
#define MULTIPLAYER_COOP_INVENTORY_PROTOCOL_H

#include "CoopSessionProtocol.h"

#include <Engine/Adapters/JA2/TacticalEntity.h>
#include <Engine/Adapters/JA2/TacticalWorldItem.h>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace CoopSession
{
inline constexpr char CoopOwnerInventoryMessageName[] = "coop.inventory.owner";
inline constexpr std::uint16_t CoopInventoryWireVersion = 2;
inline constexpr std::size_t MaximumCoopInventorySlots = 256;
inline constexpr std::size_t CoopOwnerInventoryHeaderWireSize = 82;
inline constexpr std::size_t CoopInventorySlotWireSize = 16;
inline constexpr std::size_t MaximumCoopGroundItems = 64;
inline constexpr std::size_t CoopGroundItemWireSize = 8 + CoopInventorySlotWireSize;
inline constexpr std::size_t MaximumCoopNearbyLootMarkers = 128;
inline constexpr std::int32_t CoopNearbyLootRadius = 12;
inline constexpr std::size_t CoopNearbyLootMarkerWireSize = 6;
// Far more than 55 slots of a merc hold; what is beyond them is left out whole.
inline constexpr std::size_t MaximumCoopStackObjects = 2048;
inline constexpr std::size_t CoopStackObjectWireSize = 4;
inline constexpr std::size_t MaximumCoopAttachments = 1024;
inline constexpr std::size_t CoopAttachmentWireSize = 7;
inline constexpr std::size_t MaximumCoopOwnerInventoryWireSize =
	CoopOwnerInventoryHeaderWireSize + MaximumCoopInventorySlots * CoopInventorySlotWireSize +
	MaximumCoopGroundItems * CoopGroundItemWireSize +
	MaximumCoopNearbyLootMarkers * CoopNearbyLootMarkerWireSize +
	MaximumCoopStackObjects * CoopStackObjectWireSize + MaximumCoopAttachments * CoopAttachmentWireSize;
static_assert(MaximumCoopOwnerInventoryWireSize < 64u * 1024u,
	"owner inventory summaries fit one bounded reliable frame");

enum class CoopInventorySlotSupport : std::uint8_t
{
	Empty = 0,
	OrdinarySwappable = 1,
	UnsupportedComplex = 2
};

enum class CoopInventoryStatusKind : std::uint8_t
{
	Unknown = 0,
	Condition = 1,
	AmmoRounds = 2,
	MedicalKitPoints = 3,
	ToolKitPoints = 4,
	Money = 5
};

// A display summary, not serialized OBJECTTYPE or complete inventory contents.
// The objects of a stack and the attachments follow in lists of their own; LBE
// contents remain private on the host.
struct CoopInventorySlotSummary
{
	std::uint16_t slot = 0;
	std::uint16_t item = 0;
	std::uint8_t count = 0;
	std::int16_t firstCondition = 0;
	CoopInventorySlotSupport support = CoopInventorySlotSupport::Empty;
	// AmmoRounds interprets firstCondition's 16 bits as an unsigned round count.
	// Resource kinds report the exact whole-stack total, not a first-object estimate.
	// Money is a single object whose total is its amount.
	// Unknown/Condition have no resource total; unsupported graphs stay Unknown.
	CoopInventoryStatusKind statusKind = CoopInventoryStatusKind::Unknown;
	std::uint32_t resourceTotal = 0;
};

bool operator==(const CoopInventorySlotSummary& left,
	const CoopInventorySlotSummary& right) noexcept;
inline bool operator!=(const CoopInventorySlotSummary& left,
	const CoopInventorySlotSummary& right) noexcept { return !(left == right); }

// One object of a stack of several, for stock's stack popup: its condition, or the
// rounds left in it. A slot's objects are all here, or none.
struct CoopStackObjectSummary
{
	std::uint8_t slot = 0;
	std::uint8_t object = 0;
	std::uint16_t status = 0;
};
constexpr bool operator==(const CoopStackObjectSummary& left, const CoopStackObjectSummary& right) noexcept
{ return left.slot == right.slot && left.object == right.object && left.status == right.status; }

// What is attached to an object of a slot. `attachment` is its number in the
// object's own list, whose empty places are left out here.
struct CoopAttachmentSummary
{
	std::uint8_t slot = 0;
	std::uint8_t object = 0;
	std::uint8_t attachment = 0;
	std::uint16_t item = 0;
	std::uint16_t status = 0;
};
constexpr bool operator==(const CoopAttachmentSummary& left, const CoopAttachmentSummary& right) noexcept
{
	return left.slot == right.slot && left.object == right.object && left.attachment == right.attachment &&
		left.item == right.item && left.status == right.status;
}

// Where a ground item lies: on the merc's own tile, or beside it on something
// nobody can stand on (a table, an open crate).
enum class CoopGroundReach : std::uint8_t { OwnTile = 0, North = 1, East = 2, South = 3, West = 4 };

struct CoopGroundItemSummary
{
	TacticalWorldItemId id;
	// Dense list index, not a native item slot. Only supported ordinary objects.
	CoopInventorySlotSummary summary;
	CoopGroundReach reach = CoopGroundReach::OwnTile;
	// Somebody of the team has noticed a booby trap on it: stock asks before a
	// merc touches it. A trap nobody has noticed is never told.
	bool knownTrapped = false;
};
// The tile an item in reach lies on, or -1 outside a map of this size.
std::int32_t CoopGroundReachGrid(std::int32_t groundGrid, CoopGroundReach reach,
	std::uint16_t columns, std::uint16_t rows) noexcept;
bool operator==(const CoopGroundItemSummary& left, const CoopGroundItemSummary& right) noexcept;
inline bool operator!=(const CoopGroundItemSummary& left,
	const CoopGroundItemSummary& right) noexcept { return !(left == right); }

// Location-only discovery. A marker is never an item identity or pickup token.
struct CoopNearbyLootMarker
{
	std::int32_t grid = -1;
	std::int8_t level = -1;
	bool hasMedicalKit = false;
	// Stock's height of the items above the ground, in quarters of a wall: 0 on
	// the ground, up to 4 on top of high furniture.
	std::uint8_t height = 0;
	bool inContainer = false;
};
inline constexpr std::uint8_t MaximumCoopLootHeight = 4;
bool operator==(const CoopNearbyLootMarker& left, const CoopNearbyLootMarker& right) noexcept;
inline bool operator!=(const CoopNearbyLootMarker& left,
	const CoopNearbyLootMarker& right) noexcept { return !(left == right); }

struct CoopOwnerInventorySnapshot
{
	std::uint64_t sessionEpoch = 0;
	std::uint64_t worldGeneration = 0;
	std::uint64_t baselineId = 0;
	std::uint64_t inventoryRevision = 0;
	PeerIdentity owner{};
	TacticalEntityId actor;
	bool usesNewInventory = false;
	// Complete dense slot-summary replacement, including canonical empty slots.
	std::vector<CoopInventorySlotSummary> slots;
	// By slot, object and attachment. The revision covers them.
	std::vector<CoopStackObjectSummary> stackObjects;
	std::vector<CoopAttachmentSummary> attachments;
	// Visible, neutral, supported whole stacks this actor can take without a
	// step: on its own tile, or beside it on a table or in an open container.
	// Native item incarnations prevent selecting a replacement at a reused slot.
	// Sorted by native slot; two incarnations of one slot cannot coexist.
	std::int32_t groundGrid = -1;
	std::int8_t groundLevel = -1;
	bool groundItemsTruncated = false;
	std::vector<CoopGroundItemSummary> groundItems;
	std::vector<CoopNearbyLootMarker> nearbyLoot;
	bool nearbyLootTruncated = false;
	// The points stock asks of this merc to disarm a mine or a booby trap
	// (GetAPsToDisarmMine), for the numbers on its box.
	std::uint8_t disarmPoints = 0;
	// Where a flagged mine lies that this merc can work on from here: a bit per
	// CoopGroundReach.
	std::uint8_t minesInReach = 0;
};

bool operator==(const CoopOwnerInventorySnapshot& left,
	const CoopOwnerInventorySnapshot& right) noexcept;
// Everything but the marks of loot nearby, which may change within a revision.
bool SameCoopInventoryBesidesNearbyLoot(const CoopOwnerInventorySnapshot& left,
	const CoopOwnerInventorySnapshot& right) noexcept;
inline bool operator!=(const CoopOwnerInventorySnapshot& left,
	const CoopOwnerInventorySnapshot& right) noexcept { return !(left == right); }
bool IsValidCoopInventorySlots(
	const std::vector<CoopInventorySlotSummary>& slots) noexcept;
// The two lists against the slots they belong to.
bool IsValidCoopInventoryDetails(const CoopOwnerInventorySnapshot& snapshot) noexcept;
bool IsValidCoopGroundItems(const CoopOwnerInventorySnapshot& snapshot) noexcept;
bool IsValidCoopNearbyLoot(const CoopOwnerInventorySnapshot& snapshot) noexcept;
bool IsValidCoopNearbyLootGeometry(const CoopOwnerInventorySnapshot& snapshot,
	std::uint16_t columns, std::uint16_t rows) noexcept;
bool IsValidCoopOwnerInventorySnapshot(const CoopOwnerInventorySnapshot& snapshot) noexcept;

enum class CoopInventoryCodecResult : std::uint8_t
{
	Success,
	Invalid,
	UnsupportedVersion,
	AllocationFailure
};

// Failure preserves the caller's complete previous output.
CoopInventoryCodecResult EncodeCoopOwnerInventorySnapshot(
	const CoopOwnerInventorySnapshot& snapshot, std::vector<std::uint8_t>& output) noexcept;
CoopInventoryCodecResult DecodeCoopOwnerInventorySnapshot(
	const std::uint8_t* bytes, std::size_t size, CoopOwnerInventorySnapshot& output) noexcept;
}

#endif
