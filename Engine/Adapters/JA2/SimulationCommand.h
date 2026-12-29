#ifndef ENGINE_ADAPTERS_JA2_SIMULATION_COMMAND_H
#define ENGINE_ADAPTERS_JA2_SIMULATION_COMMAND_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>
#include <variant>

#include <Engine/Adapters/JA2/HandItemQuestion.h>
#include <Engine/Adapters/JA2/ItemBoxOrder.h>
#include <Engine/Adapters/JA2/TacticalEntity.h>
#include <Engine/Adapters/JA2/TacticalWorldItem.h>

enum class SimulationCommandSource : std::uint8_t
{
	LocalPlayer,
	NetworkPeer,
	System,
	Replay
};

// Keep source validation beside the public wire vocabulary so package
// ingress, codecs, and application executors cannot silently disagree when a
// new producer is added.
constexpr bool IsValidSimulationCommandSource(
	SimulationCommandSource source) noexcept
{
	switch (source)
	{
		case SimulationCommandSource::LocalPlayer:
		case SimulationCommandSource::NetworkPeer:
		case SimulationCommandSource::System:
		case SimulationCommandSource::Replay:
			return true;
	}
	return false;
}

// NetworkPeer is also the established provenance for legacy replica updates.
// Only commands translated by the dedicated co-op authority opt into strict
// live execution-time authorization. This policy survives Replay source
// substitution while ordinary legacy multiplayer keeps its prior semantics.
enum class TacticalCommandAuthorityPolicy : std::uint8_t
{
	Legacy,
	DedicatedCoop
};

constexpr bool IsValidTacticalCommandAuthorityPolicy(
	TacticalCommandAuthorityPolicy policy) noexcept
{
	switch (policy)
	{
		case TacticalCommandAuthorityPolicy::Legacy:
		case TacticalCommandAuthorityPolicy::DedicatedCoop:
			return true;
	}
	return false;
}

constexpr bool IsValidTacticalCommandAuthorityPolicyForSource(
	TacticalCommandAuthorityPolicy policy,
	SimulationCommandSource source) noexcept
{
	return IsValidTacticalCommandAuthorityPolicy(policy) &&
		(policy != TacticalCommandAuthorityPolicy::DedicatedCoop ||
		 source == SimulationCommandSource::NetworkPeer ||
		 source == SimulationCommandSource::Replay);
}

struct EndTurnCommand
{
	std::uint8_t nextTeam;
	SimulationCommandSource source;
	TacticalCommandAuthorityPolicy authority =
		TacticalCommandAuthorityPolicy::Legacy;
};

// Whether the JA2 compatibility executor should use the established
// multiplayer-aware event wrapper or apply the same local action without
// outbound replication. Keeping this explicit lets AI, dialogue scripts,
// network ingress, and replay preserve their original behavior independently
// from command provenance.
enum class TacticalEventPolicy : std::uint8_t
{
	Replicated,
	LocalOnly
};

constexpr bool IsValidTacticalEventPolicy(
	TacticalEventPolicy policy) noexcept
{
	switch (policy)
	{
		case TacticalEventPolicy::Replicated:
		case TacticalEventPolicy::LocalOnly:
			return true;
	}
	return false;
}

// Whether a player's merc may take the stance now, and if not, why: stock tells
// the last two apart (Handle UI.cpp, UIHandleSoldierStanceChange).
enum class DedicatedCoopStanceAnswer : std::uint8_t { Allowed, NotNow, NotHere, TooFewPoints };

// Why a player's merc may not throw or launch at a tile: stock tells the last two
// apart (Handle Items.cpp, HandleItem).
enum class DedicatedCoopThrowRefusal : std::uint8_t { NotNow, TooFewPoints, NoRoom };

// Whether a player's merc may walk to a door, a crate or loot it cannot stand
// on, and if not, whether only the points are missing.
enum class DedicatedCoopApproach : std::uint8_t { Ready, TooFewPoints, Refused };

// What the server makes of a click with the item in hand (UseHandItem): begin
// it, walk there first, ask the player something, or say why not. Each refusal
// is one stock gives in words, in a merc's voice or with a grey cursor.
enum class DedicatedCoopHandItemAnswer : std::uint8_t
{
	Use,
	Walk,
	Asks,
	NotNow,  // the turn, the world or the merc does not allow any order
	NothingThere,
	Refused,
	Broken,
	NoDetonator,
	AlreadyArmed,
	NoBuilding,
	TooFewPoints,
	NoPath
};

// Whether a player's merc can handle an item that way now, and if not, why.
// Exchange: two single things of a kind that do not stack there; stock then
// swaps them, as the order for whole slots does. Walk: the merc has to go there
// first.
enum class DedicatedCoopItemAnswer : std::uint8_t
{
	Ready,
	NotNow,
	TooFewPoints,
	NoRoom,
	WrongAmmunition,
	Exchange,
	Walk,
	NoPath,
	DoesNotFit,
	NotInBattle
};

struct ChangeStanceCommand
{
	TacticalEntityId soldier;
	std::uint8_t stance;
	SimulationCommandSource source;
	TacticalEventPolicy eventPolicy = TacticalEventPolicy::Replicated;
	TacticalCommandAuthorityPolicy authority =
		TacticalCommandAuthorityPolicy::Legacy;
};

struct BeginFireWeaponCommand
{
	TacticalEntityId soldier;
	std::int32_t targetGrid;
	std::int8_t targetLevel;
	std::int8_t targetCubeLevel;
	SimulationCommandSource source;
};

// AI item handling selects an attacking hand/weapon before it reaches the
// final fire event. Capture that selection with the target so retained System
// ingress cannot later fire using unrelated mutable actor state.
struct BeginSelectedFireWeaponCommand
{
	TacticalEntityId soldier;
	std::int32_t targetGrid;
	std::int8_t targetLevel;
	std::int8_t targetCubeLevel;
	std::uint8_t attackingHand;
	std::uint32_t attackingWeapon;
	SimulationCommandSource source;
};

inline constexpr std::uint8_t TacticalMaximumAimedFirearmAimTime = 8;
// What stock keeps in the merc itself while its cursor aims: the rounds counted
// for full auto (0 in every other fire mode), the aimed body part (stock's
// AIM_SHOT codes: 0 anywhere, 1 head, 2 torso, 3 legs) and the tiles of a spread
// (one a round, MAX_BURST_SPREAD_TARGETS). An order carries them, so that the
// attack is the one its player saw.
inline constexpr std::uint8_t TacticalMaximumAutofireRounds = 100;
inline constexpr std::uint8_t TacticalMaximumAimedBodyPart = 3;
inline constexpr std::size_t TacticalMaximumSpreadTiles = 6;
// The kinds of sight a merc's gun is fired over (TacticalActorSnapshot::sight).
inline constexpr std::uint8_t TacticalSightCount = 5;

// A server-authorized single-shot attack captures every identity and mutable
// lookup needed to reject drift at execution time. The JA2 compatibility
// executor still revalidates the live target, hand item, ammunition, aim/AP
// budget, and turn before it commits a local-only fire event.
struct AimedFirearmAttackCommand
{
	TacticalEntityId soldier;
	TacticalEntityId target;
	std::int32_t expectedTargetGrid;
	std::int8_t expectedTargetLevel;
	std::uint8_t aimTime;
	std::uint32_t expectedHandItem;
	SimulationCommandSource source;
	std::uint8_t rounds = 0;
	std::uint8_t bodyPart = 0;
};

// Server-prepared, adjacent first aid. The patient identity and both poses
// remain exact across queueing; no grid-only approach or surgery is implied.
// Kit fingerprints are private authority expectations, never client input.
struct BeginFirstAidCommand
{
	TacticalEntityId soldier;
	TacticalEntityId target;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	std::int32_t expectedActorGrid = -1;
	std::int32_t expectedTargetGrid = -1;
	std::int8_t expectedLevel = -1;
	std::uint8_t direction = 8;
	std::uint16_t expectedAnimationState = UINT16_MAX;
	std::uint16_t expectedTargetAnimationState = UINT16_MAX;
	std::uint16_t expectedHandItem = 0;
	std::uint64_t expectedKitStateFingerprint = 0;
	std::int16_t expectedActionPointCost = -1;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
};

static_assert(std::is_trivially_copyable<BeginFirstAidCommand>::value,
	"first-aid commands must remain pointer-free values");

constexpr bool IsStructurallyValidBeginFirstAidCommand(
	const BeginFirstAidCommand& command) noexcept
{
	// A medic treats itself (stock: the kit used on its own tile) or a patient
	// on another tile.
	return command.soldier.valid() && command.target.valid() &&
		command.expectedWorldGeneration != 0 &&
		command.expectedTurnSerial != 0 && command.expectedActorGrid >= 0 &&
		command.expectedTargetGrid >= 0 &&
		(command.soldier == command.target) == (command.expectedActorGrid == command.expectedTargetGrid) &&
		(command.expectedLevel == 0 || command.expectedLevel == 1) &&
		command.direction < 8 && command.expectedAnimationState != UINT16_MAX &&
		command.expectedTargetAnimationState != UINT16_MAX && command.expectedHandItem != 0 &&
		command.expectedKitStateFingerprint != 0 && command.expectedActionPointCost >= 0 &&
		(command.source == SimulationCommandSource::NetworkPeer ||
		 command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

// One retained authority command swaps complete ordinary stacks. Fingerprints
// are server-prepared stale-state proofs, not persistent item identities.
struct SwapInventorySlotsCommand
{
	TacticalEntityId soldier;
	std::uint8_t sourceSlot = UINT8_MAX;
	std::uint8_t destinationSlot = UINT8_MAX;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	std::int32_t expectedActorGrid = -1;
	std::int8_t expectedActorLevel = -1;
	std::uint16_t expectedAnimationState = UINT16_MAX;
	std::uint8_t expectedDirection = 8;
	std::uint64_t expectedActorStateFingerprint = 0;
	std::uint64_t sourceStateFingerprint = 0;
	std::uint64_t destinationStateFingerprint = 0;
	std::uint64_t handStateFingerprint = 0;
	std::uint64_t offhandStateFingerprint = 0;
	std::int16_t expectedActionPointCost = -1;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
};

static_assert(std::is_trivially_copyable<SwapInventorySlotsCommand>::value,
	"inventory swap commands must remain pointer-free values");

constexpr bool IsSupportedInventorySwapSlot(std::uint8_t slot) noexcept
{
	return slot < 55;
}

// The vest, the two thigh rigs, the combat pack and the backpack a merc wears:
// what their pockets hold comes off and goes on with them.
constexpr bool IsWornGearSlot(std::uint8_t slot) noexcept
{
	return slot >= 7 && slot <= 11;
}

// A transfer into an exact slot does not edit worn equipment; stock's pass by a
// click on a teammate takes the object from any slot.
constexpr bool IsSupportedInventoryTransferSlot(std::uint8_t slot) noexcept
{
	return slot == 5 || slot == 6 || (slot >= 14 && slot < 55);
}

constexpr bool IsStructurallyValidSwapInventorySlotsCommand(
	const SwapInventorySlotsCommand& command) noexcept
{
	return command.soldier.valid() && IsSupportedInventorySwapSlot(command.sourceSlot) &&
		IsSupportedInventorySwapSlot(command.destinationSlot) &&
		command.sourceSlot != command.destinationSlot && command.expectedWorldGeneration != 0 &&
		command.expectedTurnSerial != 0 && command.expectedActorGrid >= 0 &&
		(command.expectedActorLevel == 0 || command.expectedActorLevel == 1) &&
		command.expectedAnimationState != UINT16_MAX && command.expectedDirection < 8 &&
		command.expectedActorStateFingerprint != 0 && command.sourceStateFingerprint != 0 &&
		command.destinationStateFingerprint != 0 && command.handStateFingerprint != 0 &&
		command.offhandStateFingerprint != 0 && command.expectedActionPointCost >= 0 &&
		(command.source == SimulationCommandSource::NetworkPeer || command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

// Whole ordinary stack between two already-authorized merc inventories. The
// destination is empty; fingerprints are retained stale-state proofs, not IDs.
struct TransferInventoryItemCommand
{
	TacticalEntityId soldier;
	TacticalEntityId target;
	std::uint8_t sourceSlot = UINT8_MAX;
	std::uint8_t destinationSlot = UINT8_MAX;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	std::int32_t expectedActorGrid = -1;
	std::int32_t expectedTargetGrid = -1;
	std::int8_t expectedLevel = -1;
	std::uint16_t expectedAnimationState = UINT16_MAX;
	std::uint16_t expectedTargetAnimationState = UINT16_MAX;
	std::uint8_t expectedDirection = 8;
	std::uint8_t expectedTargetDirection = 8;
	std::uint64_t expectedActorStateFingerprint = 0;
	std::uint64_t expectedTargetStateFingerprint = 0;
	std::uint64_t sourceStateFingerprint = 0;
	std::uint64_t destinationStateFingerprint = 0;
	std::uint64_t handStateFingerprint = 0;
	std::uint64_t offhandStateFingerprint = 0;
	std::uint64_t targetHandStateFingerprint = 0;
	std::uint64_t targetOffhandStateFingerprint = 0;
	std::int16_t expectedActionPointCost = -1;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
};

static_assert(std::is_trivially_copyable<TransferInventoryItemCommand>::value,
	"inventory transfer commands must remain pointer-free values");

// A transfer with this destination is stock's pass by a click on a teammate
// (Interface Items.cpp, HandleItemPointerClick; 11.21): the object goes through
// AutoPlaceObject into him, both pay stock's 3 AP, and the destination
// fingerprint pins his whole inventory instead of one empty slot.
constexpr std::uint8_t TransferInventoryAutoPlaceSlot = UINT8_MAX;

constexpr bool IsStructurallyValidTransferInventoryItemCommand(
	const TransferInventoryItemCommand& command) noexcept
{
	const bool pass = command.destinationSlot == TransferInventoryAutoPlaceSlot;
	const bool pocketOnly = command.sourceSlot >= 14 && command.destinationSlot >= 14;
	const bool handProofs = pass || pocketOnly
		? command.handStateFingerprint == 0 && command.offhandStateFingerprint == 0 &&
			command.targetHandStateFingerprint == 0 && command.targetOffhandStateFingerprint == 0
		: command.handStateFingerprint != 0 && command.offhandStateFingerprint != 0 &&
			command.targetHandStateFingerprint != 0 && command.targetOffhandStateFingerprint != 0;
	return command.soldier.valid() && command.target.valid() && command.soldier != command.target &&
		(pass ? IsSupportedInventorySwapSlot(command.sourceSlot) :
			IsSupportedInventoryTransferSlot(command.sourceSlot) &&
			IsSupportedInventoryTransferSlot(command.destinationSlot)) &&
		command.expectedWorldGeneration != 0 && command.expectedTurnSerial != 0 &&
		command.expectedActorGrid >= 0 && command.expectedTargetGrid >= 0 &&
		(command.expectedLevel == 0 || command.expectedLevel == 1) &&
		command.expectedAnimationState != UINT16_MAX && command.expectedTargetAnimationState != UINT16_MAX &&
		command.expectedDirection < 8 && command.expectedTargetDirection < 8 &&
		command.expectedActorStateFingerprint != 0 && command.expectedTargetStateFingerprint != 0 &&
		command.sourceStateFingerprint != 0 &&
		(pass ? command.destinationStateFingerprint != 0 : command.destinationStateFingerprint == 1) &&
		handProofs &&
		command.expectedActionPointCost == (pass ? 3 : 2) &&
		(command.source == SimulationCommandSource::NetworkPeer || command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

// Preserve the legacy fFromUI modes as explicit replay/network vocabulary.
// Values are intentionally identical to TacticalActorRouteExecution's
// established 0/1/2/3 ingress policy.
enum class TacticalMoveOrigin : std::uint8_t
{
	System = 0,
	PlayerUi = 1,
	ContinueMovement = 2,
	TeamAwareUi = 3
};

constexpr bool IsValidTacticalMoveOrigin(TacticalMoveOrigin origin) noexcept
{
	switch (origin)
	{
		case TacticalMoveOrigin::System:
		case TacticalMoveOrigin::PlayerUi:
		case TacticalMoveOrigin::ContinueMovement:
		case TacticalMoveOrigin::TeamAwareUi:
			return true;
	}
	return false;
}

enum class TacticalPendingActionPolicy : std::uint8_t
{
	Preserve,
	Clear
};

constexpr bool IsValidTacticalPendingActionPolicy(
	TacticalPendingActionPolicy policy) noexcept
{
	switch (policy)
	{
		case TacticalPendingActionPolicy::Preserve:
		case TacticalPendingActionPolicy::Clear:
			return true;
	}
	return false;
}

struct MoveToGridCommand
{
	TacticalEntityId soldier;
	std::int32_t destinationGrid;
	std::uint16_t movementMode;
	bool reverse;
	bool forceRestart;
	SimulationCommandSource source;
	// Appended defaults retain source compatibility for existing aggregate
	// initializers and preserve the original synchronous UI behavior.
	TacticalMoveOrigin origin = TacticalMoveOrigin::PlayerUi;
	TacticalPendingActionPolicy pendingAction =
		TacticalPendingActionPolicy::Clear;
	TacticalCommandAuthorityPolicy authority =
		TacticalCommandAuthorityPolicy::Legacy;
	// Stock's exit walk (strategicmap.cpp, JumpIntoAdjacentSector): the route
	// is planned with gfPlotPathToExitGrid, so it can end on an exit tile.
	// Dedicated co-op admission accepts it only to an exit tile (11.26b).
	bool exitGridPath = false;
};

struct SetFacingCommand
{
	TacticalEntityId soldier;
	std::uint8_t direction;
	SimulationCommandSource source;
	TacticalEventPolicy eventPolicy = TacticalEventPolicy::Replicated;
	TacticalCommandAuthorityPolicy authority =
		TacticalCommandAuthorityPolicy::Legacy;
};

inline constexpr std::uint8_t TacticalDirectionCount = 8;

constexpr bool IsValidTacticalDirection(std::uint8_t direction) noexcept
{
	return direction < TacticalDirectionCount;
}

struct SetStealthModeCommand
{
	TacticalEntityId soldier;
	bool enabled;
	SimulationCommandSource source;
};

struct StopMovementCommand
{
	TacticalEntityId soldier;
	SimulationCommandSource source;
	TacticalCommandAuthorityPolicy authority =
		TacticalCommandAuthorityPolicy::Legacy;
};

struct CancelDragCommand
{
	TacticalEntityId soldier;
	SimulationCommandSource source;
};

struct CycleWeaponModeCommand
{
	TacticalEntityId soldier;
	SimulationCommandSource source;
};

// A target grid lets the compatibility executor retain the merc's current aim
// level where possible. -1 is the stable value-only spelling of "no target".
inline constexpr std::int32_t TacticalNoTargetGrid = -1;

struct CycleScopeModeCommand
{
	TacticalEntityId soldier;
	std::int32_t targetGrid;
	SimulationCommandSource source;
};

struct ReloadWeaponCommand
{
	TacticalEntityId soldier;
	bool reloadEvenIfNotEmpty;
	SimulationCommandSource source;
	TacticalCommandAuthorityPolicy authority =
		TacticalCommandAuthorityPolicy::Legacy;
};

// The configurable player-team storage contains at most 254 mercenary and
// six vehicle slots. Bulk reload excludes vehicles, but retaining the complete
// compatibility range keeps the command independent from the current runtime
// team-size option.
inline constexpr std::size_t TacticalBulkReloadActorCapacity = 260;

enum class TacticalBulkReloadMode : std::uint8_t
{
	PeacefulSector = 0,
	HostileTurnBased = 1,
	HostileRealTime = 2
};

constexpr bool IsValidTacticalBulkReloadMode(
	TacticalBulkReloadMode mode) noexcept
{
	switch (mode)
	{
		case TacticalBulkReloadMode::PeacefulSector:
		case TacticalBulkReloadMode::HostileTurnBased:
		case TacticalBulkReloadMode::HostileRealTime:
			return true;
	}
	return false;
}

// Reload-all is one ordered inventory transaction: peaceful sectors first
// consume ground ammunition for every chosen merc and only then refill loose
// magazines. Capturing the complete, slot-ordered squad roster prevents a
// deferred or replayed command from being redirected to reused soldier slots.
struct BulkReloadWeaponsCommand
{
	std::array<TacticalEntityId, TacticalBulkReloadActorCapacity> soldiers{};
	std::uint16_t soldierCount = 0;
	std::uint8_t squad = 0;
	TacticalBulkReloadMode mode = TacticalBulkReloadMode::PeacefulSector;
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer;
};

// Equipment changes and system reactions choose an exact configuration before
// entering the deterministic stream. They are results, not requests to cycle
// mutable player state: a retained command therefore cannot select a different
// mode after another attachment or weapon has changed.
inline constexpr std::int8_t TacticalWeaponModeCount = 10;
inline constexpr std::int8_t TacticalMinimumScopeMode = -1;
inline constexpr std::int8_t TacticalScopeModeCount = 10;
inline constexpr std::uint32_t TacticalNoInventoryPosition =
	std::numeric_limits<std::uint32_t>::max();

struct TacticalWeaponConfigurationResult
{
	std::int8_t weaponMode = 0;
	std::int8_t scopeMode = 0;
	std::int8_t burstCounter = 0;
	std::uint8_t autofireShots = 0;
	std::uint8_t barrelMode = 0;
	std::int8_t shownAimTime = 0;
	bool grenadeLauncherDelay = false;
	bool resetAutofireBulletInitialization = false;
};

constexpr bool operator==(
	const TacticalWeaponConfigurationResult& left,
	const TacticalWeaponConfigurationResult& right) noexcept
{
	return left.weaponMode == right.weaponMode &&
		left.scopeMode == right.scopeMode &&
		left.burstCounter == right.burstCounter &&
		left.autofireShots == right.autofireShots &&
		left.barrelMode == right.barrelMode &&
		left.shownAimTime == right.shownAimTime &&
		left.grenadeLauncherDelay == right.grenadeLauncherDelay &&
		left.resetAutofireBulletInitialization ==
			right.resetAutofireBulletInitialization;
}

constexpr bool operator!=(
	const TacticalWeaponConfigurationResult& left,
	const TacticalWeaponConfigurationResult& right) noexcept
{
	return !(left == right);
}

constexpr bool IsValidTacticalWeaponConfigurationResult(
	const TacticalWeaponConfigurationResult& result) noexcept
{
	if (result.weaponMode < 0 ||
		result.weaponMode >= TacticalWeaponModeCount ||
		result.scopeMode < TacticalMinimumScopeMode ||
		result.scopeMode >= TacticalScopeModeCount)
		return false;
	// Fire progress is carried exactly because legacy attachment insertion can
	// change the selected weapon mode without resetting an in-progress counter.
	// Barrel mode is likewise an item-table-dependent component value, not a
	// public enum. The one impossible representation is autofire without burst
	// progression. JA2's executor supplies semantic validation by re-running the
	// cause-specific resolver and comparing every result field before mutation.
	return result.burstCounter >= 0 &&
		(result.autofireShots == 0 || result.burstCounter != 0) &&
		(!result.resetAutofireBulletInitialization ||
			result.weaponMode == 2 || result.weaponMode == 5 ||
			result.weaponMode == 8);
}

// Cause is stable replay/diagnostic vocabulary and constrains the legal
// presentation/continuation combinations. Keeping it explicit makes an
// equipment correction distinguishable from a friendly retaliation even when
// both happen to select the same resulting mode.
enum class TacticalWeaponConfigurationCause : std::uint8_t
{
	EquipmentChanged = 0,
	LauncherUnavailable = 1,
	ScopeAttachmentChanged = 2,
	FriendlyRetaliation = 3,
	AttachedLauncherShotCompleted = 4
};

constexpr bool IsValidTacticalWeaponConfigurationCause(
	TacticalWeaponConfigurationCause cause) noexcept
{
	switch (cause)
	{
		case TacticalWeaponConfigurationCause::EquipmentChanged:
		case TacticalWeaponConfigurationCause::LauncherUnavailable:
		case TacticalWeaponConfigurationCause::ScopeAttachmentChanged:
		case TacticalWeaponConfigurationCause::FriendlyRetaliation:
		case TacticalWeaponConfigurationCause::AttachedLauncherShotCompleted:
			return true;
	}
	return false;
}

// Presentation work is independent from event replication and gameplay
// continuation. Only these established combinations are public vocabulary.
enum class TacticalWeaponConfigurationPostApplyPolicy : std::uint8_t
{
	None = 0,
	DirtyMercPanel = 1,
	DirtyMercPanelAndCursor = 2,
	DirtyMercPanelCursorAndSight = 3
};

constexpr bool IsValidTacticalWeaponConfigurationPostApplyPolicy(
	TacticalWeaponConfigurationPostApplyPolicy policy) noexcept
{
	switch (policy)
	{
		case TacticalWeaponConfigurationPostApplyPolicy::None:
		case TacticalWeaponConfigurationPostApplyPolicy::DirtyMercPanel:
		case TacticalWeaponConfigurationPostApplyPolicy::DirtyMercPanelAndCursor:
		case TacticalWeaponConfigurationPostApplyPolicy::DirtyMercPanelCursorAndSight:
			return true;
	}
	return false;
}

enum class TacticalWeaponConfigurationContinuation : std::uint8_t
{
	None = 0,
	CompleteHandItemChange = 1,
	BeginFriendlyRetaliation = 2,
	CompleteEquipmentChange = 3
};

constexpr bool IsValidTacticalWeaponConfigurationContinuation(
	TacticalWeaponConfigurationContinuation continuation) noexcept
{
	switch (continuation)
	{
		case TacticalWeaponConfigurationContinuation::None:
		case TacticalWeaponConfigurationContinuation::CompleteHandItemChange:
		case TacticalWeaponConfigurationContinuation::BeginFriendlyRetaliation:
		case TacticalWeaponConfigurationContinuation::CompleteEquipmentChange:
			return true;
	}
	return false;
}

constexpr bool IsValidTacticalWeaponConfigurationPolicyForCause(
	TacticalWeaponConfigurationCause cause,
	TacticalWeaponConfigurationPostApplyPolicy postApplyPolicy,
	TacticalWeaponConfigurationContinuation continuation) noexcept
{
	switch (cause)
	{
		case TacticalWeaponConfigurationCause::EquipmentChanged:
			return postApplyPolicy ==
					TacticalWeaponConfigurationPostApplyPolicy::None &&
				(continuation ==
						TacticalWeaponConfigurationContinuation::
							CompleteEquipmentChange ||
					continuation ==
						TacticalWeaponConfigurationContinuation::
							CompleteHandItemChange);
		case TacticalWeaponConfigurationCause::LauncherUnavailable:
			return postApplyPolicy ==
					TacticalWeaponConfigurationPostApplyPolicy::
						DirtyMercPanelAndCursor &&
				continuation ==
					TacticalWeaponConfigurationContinuation::None;
		case TacticalWeaponConfigurationCause::ScopeAttachmentChanged:
			return postApplyPolicy ==
					TacticalWeaponConfigurationPostApplyPolicy::
						DirtyMercPanelCursorAndSight &&
				continuation ==
					TacticalWeaponConfigurationContinuation::None;
		case TacticalWeaponConfigurationCause::FriendlyRetaliation:
			return postApplyPolicy ==
					TacticalWeaponConfigurationPostApplyPolicy::
						DirtyMercPanelAndCursor &&
				continuation ==
					TacticalWeaponConfigurationContinuation::
						BeginFriendlyRetaliation;
		case TacticalWeaponConfigurationCause::
				AttachedLauncherShotCompleted:
			return postApplyPolicy ==
					TacticalWeaponConfigurationPostApplyPolicy::
						DirtyMercPanel &&
				continuation ==
					TacticalWeaponConfigurationContinuation::None;
	}
	return false;
}

struct ApplyWeaponConfigurationCommand
{
	TacticalEntityId soldier;
	TacticalWeaponConfigurationResult result;
	TacticalWeaponConfigurationCause cause =
		TacticalWeaponConfigurationCause::EquipmentChanged;
	TacticalWeaponConfigurationPostApplyPolicy postApplyPolicy =
		TacticalWeaponConfigurationPostApplyPolicy::None;
	TacticalWeaponConfigurationContinuation continuation =
		TacticalWeaponConfigurationContinuation::None;
	TacticalEventPolicy eventPolicy = TacticalEventPolicy::LocalOnly;
	// The expected hand item is populated for every command and rejects a
	// correction retained across a weapon swap. Target identity/location belong
	// only to BeginFriendlyRetaliation; inventory position and previous/changed
	// item belong only to equipment continuations. The executor re-resolves the
	// complete result from this context before any mutation, so a retained
	// command cannot apply a result made stale by an in-place attachment or
	// configuration change. Exact target incarnation and issued location prevent
	// deferred retaliation from following a reused soldier slot.
	TacticalEntityId target;
	std::int32_t targetGrid = TacticalNoTargetGrid;
	std::int8_t targetLevel = 0;
	std::uint32_t handItem = 0;
	std::uint32_t previousItem = 0;
	std::uint32_t changedItem = 0;
	std::uint32_t inventoryPosition = TacticalNoInventoryPosition;
	SimulationCommandSource source = SimulationCommandSource::System;
};

// Ready/lower intent records the resolved eight-way direction rather than a
// mouse coordinate. The compatibility executor may still select JA2's exact
// animation, while replay and network producers retain the player's choice.
struct SetWeaponReadyCommand
{
	TacticalEntityId soldier;
	std::uint8_t direction;
	bool ready;
	bool alternativeHold;
	SimulationCommandSource source;
};

// Explicit values keep the current replay/network vocabulary independent from
// legacy animation constants.
enum class TacticalTraversalKind : std::uint8_t
{
	ClimbUpRoof = 0,
	ClimbDownRoof = 1,
	JumpFence = 2,
	ClimbWall = 3,
	JumpWindow = 4
};

constexpr bool IsValidTacticalTraversalKind(
	TacticalTraversalKind kind) noexcept
{
	switch (kind)
	{
		case TacticalTraversalKind::ClimbUpRoof:
		case TacticalTraversalKind::ClimbDownRoof:
		case TacticalTraversalKind::JumpFence:
		case TacticalTraversalKind::ClimbWall:
		case TacticalTraversalKind::JumpWindow:
			return true;
	}
	return false;
}

// Traversal has three distinct producers. Player intent is synchronous and
// carries no mutable compatibility state. AI actions and path completion can
// be retained behind another authoritative command, so they capture the
// exact state against which the legacy continuation was selected.
enum class TacticalTraversalOrigin : std::uint8_t
{
	PlayerIntent = 0,
	AiAction = 1,
	PathCompletion = 2
};

constexpr bool IsValidTacticalTraversalOrigin(
	TacticalTraversalOrigin origin) noexcept
{
	switch (origin)
	{
		case TacticalTraversalOrigin::PlayerIntent:
		case TacticalTraversalOrigin::AiAction:
		case TacticalTraversalOrigin::PathCompletion:
			return true;
	}
	return false;
}

enum class TacticalTraversalContinuation : std::uint8_t
{
	None = 0,
	CompleteAiAction = 1,
	ContinuePathAfterStance = 2
};

constexpr bool IsValidTacticalTraversalContinuation(
	TacticalTraversalContinuation continuation) noexcept
{
	switch (continuation)
	{
		case TacticalTraversalContinuation::None:
		case TacticalTraversalContinuation::CompleteAiAction:
		case TacticalTraversalContinuation::ContinuePathAfterStance:
			return true;
	}
	return false;
}

inline constexpr std::int8_t TacticalTraversalNoExpectedLevel = -1;
inline constexpr std::uint8_t TacticalTraversalNoExpectedDirection =
	TacticalDirectionCount;
inline constexpr std::uint16_t TacticalTraversalNoExpectedAnimation =
	std::numeric_limits<std::uint16_t>::max();
inline constexpr std::uint16_t TacticalTraversalNoExpectedPathValue =
	std::numeric_limits<std::uint16_t>::max();
inline constexpr std::uint64_t TacticalTraversalNoExpectedStateFingerprint =
	std::numeric_limits<std::uint64_t>::max();
inline constexpr std::int16_t TacticalTraversalNoExpectedPointCost =
	std::numeric_limits<std::int16_t>::min();
inline constexpr std::uint16_t TacticalTraversalPathCapacity = 30;

struct TraverseObstacleCommand
{
	TacticalEntityId soldier;
	TacticalTraversalKind kind;
	SimulationCommandSource source;
	// Appended fields preserve the original aggregate prefix and make only the
	// retained System/Replay forms stateful. Sentinel-only player commands keep
	// their established request semantics.
	TacticalTraversalOrigin origin =
		TacticalTraversalOrigin::PlayerIntent;
	TacticalTraversalContinuation continuation =
		TacticalTraversalContinuation::None;
	TacticalEventPolicy eventPolicy = TacticalEventPolicy::LocalOnly;
	std::int32_t expectedGrid = TacticalNoTargetGrid;
	std::int32_t expectedFinalDestination = TacticalNoTargetGrid;
	std::int8_t expectedLevel = TacticalTraversalNoExpectedLevel;
	std::uint8_t expectedDirection = TacticalTraversalNoExpectedDirection;
	std::uint16_t expectedAnimationState =
		TacticalTraversalNoExpectedAnimation;
	std::uint16_t movementAnimationState =
		TacticalTraversalNoExpectedAnimation;
	std::uint16_t expectedPathIndex =
		TacticalTraversalNoExpectedPathValue;
	std::uint16_t expectedPathSize =
		TacticalTraversalNoExpectedPathValue;
	std::uint8_t expectedPathDirection =
		TacticalTraversalNoExpectedDirection;
	std::uint8_t expectedNextPathDirection =
		TacticalTraversalNoExpectedDirection;
	std::uint64_t expectedStateFingerprint =
		TacticalTraversalNoExpectedStateFingerprint;
	std::int16_t expectedActionPointCost =
		TacticalTraversalNoExpectedPointCost;
	std::int16_t expectedBreathPointCost =
		TacticalTraversalNoExpectedPointCost;
};

constexpr bool HasNoTacticalTraversalExpectation(
	const TraverseObstacleCommand& command) noexcept
{
	return command.expectedGrid == TacticalNoTargetGrid &&
		command.expectedFinalDestination == TacticalNoTargetGrid &&
		command.expectedLevel == TacticalTraversalNoExpectedLevel &&
		command.expectedDirection == TacticalTraversalNoExpectedDirection &&
		command.expectedAnimationState ==
			TacticalTraversalNoExpectedAnimation &&
		command.movementAnimationState ==
			TacticalTraversalNoExpectedAnimation &&
		command.expectedPathIndex == TacticalTraversalNoExpectedPathValue &&
		command.expectedPathSize == TacticalTraversalNoExpectedPathValue &&
		command.expectedPathDirection ==
			TacticalTraversalNoExpectedDirection &&
		command.expectedNextPathDirection ==
			TacticalTraversalNoExpectedDirection &&
		command.expectedStateFingerprint ==
			TacticalTraversalNoExpectedStateFingerprint &&
		command.expectedActionPointCost ==
			TacticalTraversalNoExpectedPointCost &&
		command.expectedBreathPointCost ==
			TacticalTraversalNoExpectedPointCost;
}

constexpr bool IsStructurallyValidTacticalTraversalCommand(
	const TraverseObstacleCommand& command) noexcept
{
	if (!IsValidTacticalTraversalKind(command.kind) ||
		!IsValidTacticalTraversalOrigin(command.origin) ||
		!IsValidTacticalTraversalContinuation(command.continuation) ||
		!IsValidTacticalEventPolicy(command.eventPolicy))
		return false;

	if (command.origin == TacticalTraversalOrigin::PlayerIntent)
		return command.continuation ==
				TacticalTraversalContinuation::None &&
			command.eventPolicy == TacticalEventPolicy::LocalOnly &&
			HasNoTacticalTraversalExpectation(command);

	if ((command.source != SimulationCommandSource::System &&
		 command.source != SimulationCommandSource::Replay) ||
		command.expectedGrid < 0 ||
		(command.expectedLevel != 0 && command.expectedLevel != 1) ||
		!IsValidTacticalDirection(command.expectedDirection) ||
		command.expectedAnimationState ==
			TacticalTraversalNoExpectedAnimation)
		return false;

	if (command.origin == TacticalTraversalOrigin::AiAction)
	{
		const bool roofAction =
			command.kind == TacticalTraversalKind::ClimbUpRoof ||
			command.kind == TacticalTraversalKind::ClimbDownRoof;
		const bool windowAction =
			command.kind == TacticalTraversalKind::JumpWindow;
		const bool commonAiShape =
			command.expectedFinalDestination == TacticalNoTargetGrid &&
			command.movementAnimationState ==
				TacticalTraversalNoExpectedAnimation &&
			command.expectedNextPathDirection ==
				TacticalTraversalNoExpectedDirection;
		if (!commonAiShape) return false;
		if (roofAction)
			return command.eventPolicy == TacticalEventPolicy::Replicated &&
				(command.kind == TacticalTraversalKind::ClimbUpRoof
					? command.expectedLevel == 0
					: command.expectedLevel == 1) &&
				command.continuation ==
					TacticalTraversalContinuation::None &&
				command.expectedPathIndex ==
					TacticalTraversalNoExpectedPathValue &&
				command.expectedPathSize ==
					TacticalTraversalNoExpectedPathValue &&
				command.expectedPathDirection ==
					TacticalTraversalNoExpectedDirection &&
				command.expectedStateFingerprint !=
					TacticalTraversalNoExpectedStateFingerprint &&
				command.expectedActionPointCost !=
					TacticalTraversalNoExpectedPointCost &&
				command.expectedBreathPointCost == 0;
		if (!windowAction ||
			command.eventPolicy != TacticalEventPolicy::Replicated ||
			command.continuation !=
				TacticalTraversalContinuation::CompleteAiAction ||
			command.expectedStateFingerprint ==
				TacticalTraversalNoExpectedStateFingerprint ||
			command.expectedActionPointCost !=
				TacticalTraversalNoExpectedPointCost ||
			command.expectedBreathPointCost !=
				TacticalTraversalNoExpectedPointCost ||
			command.expectedPathSize > TacticalTraversalPathCapacity ||
			command.expectedPathIndex > command.expectedPathSize)
			return false;
		return command.expectedPathIndex < command.expectedPathSize
			? IsValidTacticalDirection(command.expectedPathDirection)
			: command.expectedPathDirection ==
				TacticalTraversalNoExpectedDirection;
	}

	return command.kind == TacticalTraversalKind::JumpFence &&
		command.continuation ==
			TacticalTraversalContinuation::ContinuePathAfterStance &&
		command.eventPolicy == TacticalEventPolicy::Replicated &&
		command.expectedFinalDestination >= 0 &&
		command.movementAnimationState !=
			TacticalTraversalNoExpectedAnimation &&
		command.expectedStateFingerprint !=
			TacticalTraversalNoExpectedStateFingerprint &&
		command.expectedActionPointCost !=
			TacticalTraversalNoExpectedPointCost &&
		command.expectedBreathPointCost !=
			TacticalTraversalNoExpectedPointCost &&
		command.expectedPathSize >= 2 &&
		command.expectedPathSize <= TacticalTraversalPathCapacity &&
		command.expectedPathIndex < command.expectedPathSize &&
		command.expectedPathIndex + 1 < command.expectedPathSize &&
		IsValidTacticalDirection(command.expectedPathDirection) &&
		IsValidTacticalDirection(command.expectedNextPathDirection);
}

// Traversal continuation may emit the established stance/stop traffic only
// for a newly produced System action. Captured replay applies the same local
// stance, no-AP halt, and AI completion without reflecting traffic outward.
constexpr bool ShouldReplicateTraversalContinuation(
	SimulationCommandSource source,
	TacticalEventPolicy eventPolicy) noexcept
{
	return source == SimulationCommandSource::System &&
		eventPolicy == TacticalEventPolicy::Replicated;
}

// A map-local, pointer-free identity for an interactive structure. The grid
// and structure ID are resolved against the live tactical world only by the
// JA2 compatibility executor.
struct TacticalWorldObjectId
{
	std::int32_t grid;
	std::uint16_t structureId;
};

struct ActivateWorldObjectCommand
{
	TacticalEntityId soldier;
	TacticalWorldObjectId object;
	std::uint8_t direction;
	SimulationCommandSource source;
};

// Approaching an object must be one authoritative operation: accepting a
// movement command without its pending door/structure action would leave the
// actor at the destination with the player's interaction silently lost.
struct ApproachWorldObjectCommand
{
	TacticalEntityId soldier;
	TacticalWorldObjectId object;
	std::uint8_t direction;
	std::int32_t destinationGrid;
	std::uint16_t movementMode;
	bool reverse;
	bool forceRestart;
	SimulationCommandSource source;
};

// Automatic structure handling is not player intent. It can be retained by
// the authoritative stream, so the selected operation and every live-world
// precondition needed by its continuation travel as values instead of being
// rediscovered after backpressure.
enum class TacticalWorldObjectOperation : std::uint8_t
{
	Open = 0,
	Close = 1,
	Unlock = 2,
	Lock = 3
};

constexpr bool IsValidTacticalWorldObjectOperation(
	TacticalWorldObjectOperation operation) noexcept
{
	switch (operation)
	{
		case TacticalWorldObjectOperation::Open:
		case TacticalWorldObjectOperation::Close:
		case TacticalWorldObjectOperation::Unlock:
		case TacticalWorldObjectOperation::Lock:
			return true;
	}
	return false;
}

enum class TacticalWorldObjectOrigin : std::uint8_t
{
	AiAction = 0,
	PathTraversal = 1,
	PendingAction = 2,
	Dialogue = 3
};

constexpr bool IsValidTacticalWorldObjectOrigin(
	TacticalWorldObjectOrigin origin) noexcept
{
	switch (origin)
	{
		case TacticalWorldObjectOrigin::AiAction:
		case TacticalWorldObjectOrigin::PathTraversal:
		case TacticalWorldObjectOrigin::PendingAction:
		case TacticalWorldObjectOrigin::Dialogue:
			return true;
	}
	return false;
}

enum class TacticalWorldObjectContinuation : std::uint8_t
{
	None = 0,
	ResumePathAndCloseDoor = 1,
	MarkDialogueActionPending = 2,
	MarkDialogueApproachPending = 3
};

constexpr bool IsValidTacticalWorldObjectContinuation(
	TacticalWorldObjectContinuation continuation) noexcept
{
	switch (continuation)
	{
		case TacticalWorldObjectContinuation::None:
		case TacticalWorldObjectContinuation::ResumePathAndCloseDoor:
		case TacticalWorldObjectContinuation::MarkDialogueActionPending:
		case TacticalWorldObjectContinuation::MarkDialogueApproachPending:
			return true;
	}
	return false;
}

inline constexpr std::int32_t TacticalWorldObjectNoExpectedGrid = -1;
inline constexpr std::int8_t TacticalWorldObjectNoExpectedLevel = -1;
inline constexpr std::uint16_t TacticalWorldObjectNoExpectedAnimation =
	std::numeric_limits<std::uint16_t>::max();
inline constexpr std::uint16_t TacticalWorldObjectNoExpectedPathValue =
	std::numeric_limits<std::uint16_t>::max();
inline constexpr std::uint64_t TacticalWorldObjectNoExpectedFingerprint =
	std::numeric_limits<std::uint64_t>::max();
inline constexpr std::int16_t TacticalWorldObjectNoExpectedPointCost =
	std::numeric_limits<std::int16_t>::min();

struct SystemWorldObjectInteractionCommand
{
	TacticalEntityId soldier;
	TacticalWorldObjectId object;
	std::uint8_t direction;
	TacticalWorldObjectOperation operation;
	SimulationCommandSource source;
	TacticalWorldObjectOrigin origin;
	TacticalWorldObjectContinuation continuation;
	TacticalEventPolicy eventPolicy;
	bool unlockBeforeInteraction = false;
	std::int32_t expectedGrid;
	std::int32_t expectedDestinationGrid =
		TacticalWorldObjectNoExpectedGrid;
	std::int8_t expectedLevel;
	std::uint16_t expectedAnimationState;
	std::uint16_t movementMode =
		TacticalWorldObjectNoExpectedAnimation;
	std::uint16_t expectedPathIndex =
		TacticalWorldObjectNoExpectedPathValue;
	std::uint16_t expectedPathSize =
		TacticalWorldObjectNoExpectedPathValue;
	std::uint8_t expectedPathDirection = TacticalDirectionCount;
	std::uint64_t expectedStateFingerprint;
	std::uint64_t expectedObjectFingerprint;
	std::int16_t expectedActionPointCost =
		TacticalWorldObjectNoExpectedPointCost;
	std::int16_t expectedBreathPointCost =
		TacticalWorldObjectNoExpectedPointCost;
};

static_assert(
	std::is_trivially_copyable<SystemWorldObjectInteractionCommand>::value,
	"automatic world-object commands must remain pointer-free values");

constexpr bool IsStructurallyValidSystemWorldObjectInteractionCommand(
	const SystemWorldObjectInteractionCommand& command) noexcept
{
	if ((command.source != SimulationCommandSource::System &&
		 command.source != SimulationCommandSource::Replay) ||
		command.object.grid < 0 ||
		!IsValidTacticalDirection(command.direction) ||
		!IsValidTacticalWorldObjectOperation(command.operation) ||
		!IsValidTacticalWorldObjectOrigin(command.origin) ||
		!IsValidTacticalWorldObjectContinuation(command.continuation) ||
		!IsValidTacticalEventPolicy(command.eventPolicy) ||
		command.eventPolicy != TacticalEventPolicy::Replicated ||
		command.expectedGrid < 0 ||
		(command.expectedLevel != 0 && command.expectedLevel != 1) ||
		command.expectedAnimationState ==
			TacticalWorldObjectNoExpectedAnimation ||
		command.expectedStateFingerprint ==
			TacticalWorldObjectNoExpectedFingerprint ||
		command.expectedObjectFingerprint ==
			TacticalWorldObjectNoExpectedFingerprint)
		return false;

	const bool noPath =
		command.expectedPathIndex == TacticalWorldObjectNoExpectedPathValue &&
		command.expectedPathSize == TacticalWorldObjectNoExpectedPathValue &&
		command.expectedPathDirection == TacticalDirectionCount;
	const bool noPoints =
		command.expectedActionPointCost ==
			TacticalWorldObjectNoExpectedPointCost &&
		command.expectedBreathPointCost ==
			TacticalWorldObjectNoExpectedPointCost;
	const bool noDestination =
		command.expectedDestinationGrid ==
			TacticalWorldObjectNoExpectedGrid &&
		command.movementMode == TacticalWorldObjectNoExpectedAnimation;
	const bool opensOrCloses =
		command.operation == TacticalWorldObjectOperation::Open ||
		command.operation == TacticalWorldObjectOperation::Close;

	switch (command.origin)
	{
		case TacticalWorldObjectOrigin::AiAction:
			return command.continuation ==
					TacticalWorldObjectContinuation::None &&
				!command.unlockBeforeInteraction && noPath && noPoints &&
				noDestination;
		case TacticalWorldObjectOrigin::PathTraversal:
			return opensOrCloses && !command.unlockBeforeInteraction &&
				noPoints &&
				(command.continuation ==
					TacticalWorldObjectContinuation::None ||
				 command.continuation ==
					TacticalWorldObjectContinuation::
						ResumePathAndCloseDoor) &&
				command.expectedDestinationGrid >= 0 &&
				command.movementMode !=
					TacticalWorldObjectNoExpectedAnimation &&
				command.expectedPathSize > 0 &&
				command.expectedPathSize <= TacticalTraversalPathCapacity &&
				command.expectedPathIndex < command.expectedPathSize &&
				IsValidTacticalDirection(command.expectedPathDirection) &&
				(command.direction & 1u) == 0 &&
				command.expectedPathDirection == command.direction;
		case TacticalWorldObjectOrigin::PendingAction:
			return opensOrCloses &&
				!command.unlockBeforeInteraction &&
				command.continuation ==
					TacticalWorldObjectContinuation::None &&
				noPath && noDestination &&
				command.expectedActionPointCost !=
					TacticalWorldObjectNoExpectedPointCost &&
				command.expectedBreathPointCost !=
					TacticalWorldObjectNoExpectedPointCost;
		case TacticalWorldObjectOrigin::Dialogue:
			if (command.operation != TacticalWorldObjectOperation::Open ||
				!noPath || !noPoints ||
				command.expectedDestinationGrid < 0)
				return false;
			if (command.continuation ==
				TacticalWorldObjectContinuation::
					MarkDialogueActionPending)
				return command.movementMode ==
						TacticalWorldObjectNoExpectedAnimation &&
					command.expectedDestinationGrid == command.expectedGrid;
			return command.continuation ==
					TacticalWorldObjectContinuation::
						MarkDialogueApproachPending &&
				command.movementMode !=
					TacticalWorldObjectNoExpectedAnimation &&
				command.expectedDestinationGrid != command.expectedGrid;
	}
	return false;
}

// Dedicated co-op's first door slice is intentionally synchronous: the
// retained command carries exact public identity plus private actor/object
// fingerprints, costs, world generation, and turn serial. It never requests
// pathfinding, lock/key/trap work, animation, or client-side audio.
struct AuthoritativeDoorOpenCloseCommand
{
	TacticalEntityId soldier;
	TacticalWorldObjectId object;
	TacticalWorldObjectOperation operation =
		TacticalWorldObjectOperation::Open;
	std::uint8_t direction = TacticalDirectionCount;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority =
		TacticalCommandAuthorityPolicy::DedicatedCoop;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	std::int32_t expectedActorGrid = -1;
	std::int8_t expectedActorLevel = -1;
	std::uint16_t expectedAnimationState =
		TacticalWorldObjectNoExpectedAnimation;
	std::uint64_t expectedActorStateFingerprint =
		TacticalWorldObjectNoExpectedFingerprint;
	std::uint64_t expectedObjectFingerprint =
		TacticalWorldObjectNoExpectedFingerprint;
	std::int16_t expectedActionPointCost =
		TacticalWorldObjectNoExpectedPointCost;
	std::int16_t expectedBreathPointCost =
		TacticalWorldObjectNoExpectedPointCost;
};

static_assert(
	std::is_trivially_copyable<AuthoritativeDoorOpenCloseCommand>::value,
	"authoritative door commands must remain pointer-free values");

constexpr bool IsStructurallyValidAuthoritativeDoorOpenCloseCommand(
	const AuthoritativeDoorOpenCloseCommand& command) noexcept
{
	return command.soldier.valid() && command.object.grid >= 0 &&
		command.object.structureId != 0 &&
		(command.operation == TacticalWorldObjectOperation::Open ||
		 command.operation == TacticalWorldObjectOperation::Close) &&
		IsValidTacticalDirection(command.direction) &&
		(command.source == SimulationCommandSource::NetworkPeer ||
		 command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop &&
		command.expectedWorldGeneration != 0 &&
		command.expectedTurnSerial != 0 &&
		command.expectedActorGrid >= 0 &&
		(command.expectedActorLevel == 0 ||
		 command.expectedActorLevel == 1) &&
		command.expectedAnimationState !=
			TacticalWorldObjectNoExpectedAnimation &&
		command.expectedActorStateFingerprint !=
			TacticalWorldObjectNoExpectedFingerprint &&
		command.expectedObjectFingerprint !=
			TacticalWorldObjectNoExpectedFingerprint &&
		command.expectedActionPointCost !=
			TacticalWorldObjectNoExpectedPointCost &&
		command.expectedBreathPointCost !=
			TacticalWorldObjectNoExpectedPointCost;
}

// A co-op pass is an exact actor vote within one authoritative interrupt
// generation. It does not mutate JA2's native moved flag; the compatibility
// executor records the vote and performs one native EndInterrupt only after
// every still-eligible actor has passed.
struct PassInterruptCommand
{
	TacticalEntityId soldier;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedInterruptSerial = 0;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority =
		TacticalCommandAuthorityPolicy::DedicatedCoop;
};

// Stock's NO_PROFILE. Profile 0 is a real merc (Barry).
inline constexpr std::uint8_t TacticalNoProfile = 200;

// One answer to the open native talk panel on the co-op authority: a stock
// approach (1 friendly .. 5 repeat, 9 who are you), 28 to leave and give the
// waiting person something, or 0 to leave. Bound to the conversation's
// exact merc, NPC profile and world; refused while a line is still spoken.
struct AuthoritativeConverseCommand
{
	TacticalEntityId soldier;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint8_t npcProfile = 0;
	// The panel's other party: the soldier's own profile, or another merc's or
	// NPC's, whose panel the soldier's player may only leave.
	std::uint8_t sourceProfile = TacticalNoProfile;
	std::uint8_t approach = 0;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority =
		TacticalCommandAuthorityPolicy::DedicatedCoop;
};

// Any object of a stack: the first ones go. Otherwise its number in the stack.
inline constexpr std::uint8_t AnyStackObject = UINT8_MAX;

// Stock give-to-NPC on the co-op authority: the chosen objects of one hand or
// pocket slot go to an exact adjacent NPC through SoldierGiveItem. Peaceful
// realtime only, with every pose, slot and NPC proof re-checked at execution.
struct AuthoritativeGiveItemCommand
{
	TacticalEntityId soldier;
	TacticalEntityId target;
	std::uint8_t sourceSlot = UINT8_MAX;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	std::int32_t expectedActorGrid = -1;
	std::int32_t expectedTargetGrid = -1;
	std::int8_t expectedActorLevel = -1;
	std::uint16_t expectedAnimationState = UINT16_MAX;
	std::uint8_t expectedDirection = 8;
	std::uint64_t expectedActorStateFingerprint = 0;
	std::uint64_t sourceStateFingerprint = 0;
	// How many of the stack go (0: all of it), and which one if it is one.
	std::uint8_t count = 0;
	std::uint8_t object = AnyStackObject;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
};

static_assert(std::is_trivially_copyable<AuthoritativeGiveItemCommand>::value,
	"give-to-NPC commands must remain pointer-free values");

constexpr bool IsSupportedAuthoritativeGiveSlot(std::uint8_t slot) noexcept
{
	return slot == 5 || slot == 6 || (slot >= 14 && slot < 55);
}

constexpr bool IsStructurallyValidAuthoritativeGiveItemCommand(
	const AuthoritativeGiveItemCommand& command) noexcept
{
	return command.soldier.valid() && command.target.valid() && command.target != command.soldier &&
		IsSupportedAuthoritativeGiveSlot(command.sourceSlot) &&
		(command.object == AnyStackObject || command.count == 1) &&
		command.expectedWorldGeneration != 0 && command.expectedTurnSerial != 0 &&
		command.expectedActorGrid >= 0 && command.expectedTargetGrid >= 0 &&
		command.expectedActorGrid != command.expectedTargetGrid && command.expectedActorLevel == 0 &&
		command.expectedAnimationState != UINT16_MAX && command.expectedDirection < 8 &&
		command.expectedActorStateFingerprint != 0 && command.sourceStateFingerprint != 0 &&
		(command.source == SimulationCommandSource::NetworkPeer || command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

// A stock door-menu choice on a locked closed door (dedicated co-op only). The
// handle code is a stock HANDLE_DOOR_* menu action: 2 examine, 3 lockpick,
// 4 force (kick), 6 unlock with a key, 7 explode, 8 untrap, 9 crowbar. It
// starts the stock animated door interaction; the stock chance rolls, point
// costs, traps and experience apply at the animation keyframe.
struct AuthoritativeDoorActionCommand
{
	TacticalEntityId soldier;
	TacticalWorldObjectId object;
	std::uint8_t handleCode = 0;
	std::uint8_t direction = TacticalDirectionCount;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	std::int32_t expectedActorGrid = -1;
	std::int8_t expectedActorLevel = -1;
	std::uint16_t expectedAnimationState = TacticalWorldObjectNoExpectedAnimation;
	std::uint64_t expectedActorStateFingerprint = TacticalWorldObjectNoExpectedFingerprint;
	std::uint64_t expectedObjectFingerprint = TacticalWorldObjectNoExpectedFingerprint;
};
static_assert(std::is_trivially_copyable<AuthoritativeDoorActionCommand>::value,
	"door-menu commands must remain pointer-free values");

constexpr bool IsSupportedAuthoritativeDoorAction(std::uint8_t code) noexcept
{
	return code == 1 || code == 2 || code == 3 || code == 4 || code == 6 || code == 7 || code == 8 || code == 9;
}

constexpr bool IsStructurallyValidAuthoritativeDoorActionCommand(
	const AuthoritativeDoorActionCommand& command) noexcept
{
	return command.soldier.valid() && command.object.grid >= 0 && command.object.structureId != 0 &&
		IsSupportedAuthoritativeDoorAction(command.handleCode) && command.direction < TacticalDirectionCount &&
		command.expectedWorldGeneration != 0 && command.expectedTurnSerial != 0 &&
		command.expectedActorGrid >= 0 && command.expectedActorLevel == 0 &&
		command.expectedAnimationState != TacticalWorldObjectNoExpectedAnimation &&
		command.expectedActorStateFingerprint != TacticalWorldObjectNoExpectedFingerprint &&
		command.expectedObjectFingerprint != TacticalWorldObjectNoExpectedFingerprint &&
		(command.source == SimulationCommandSource::NetworkPeer || command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

// A stock throw of the hand item (a grenade or a thrown item) at a tile, as the
// toss cursor does: HandleItem, UseThrown, the throw animation and the physics
// object; the stock AP, scatter and landing apply.
struct AuthoritativeThrowCommand
{
	TacticalEntityId soldier;
	std::int32_t targetGrid = -1;
	std::int8_t targetLevel = 0;
	std::uint16_t expectedHandItem = 0;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
};
// The stock attach of one ordinary inventory object onto another (scope or
// silencer onto a gun, grenade into a launcher), as the item description box
// does: ValidAttachment, AttachmentAPCost, AttachObject, then the AP. The
// stock skill check may fail and damage both, which is still the action.
struct AuthoritativeAttachItemCommand
{
	TacticalEntityId soldier;
	std::uint8_t sourceSlot = UINT8_MAX;
	std::uint8_t targetSlot = UINT8_MAX;
	std::uint64_t sourceStateFingerprint = 0;
	std::uint64_t targetStateFingerprint = 0;
	std::int16_t expectedActionPointCost = -1;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	// The object of the source stack that is attached.
	std::uint8_t object = AnyStackObject;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
};
static_assert(std::is_trivially_copyable<AuthoritativeAttachItemCommand>::value,
	"attach commands must remain pointer-free values");
constexpr bool IsStructurallyValidAuthoritativeAttachItemCommand(const AuthoritativeAttachItemCommand& command) noexcept
{
	return command.soldier.valid() && IsSupportedInventorySwapSlot(command.sourceSlot) &&
		IsSupportedInventorySwapSlot(command.targetSlot) &&
		command.sourceSlot != command.targetSlot && command.sourceStateFingerprint > 1 &&
		command.targetStateFingerprint > 1 && command.expectedActionPointCost >= 0 &&
		command.expectedWorldGeneration != 0 && command.expectedTurnSerial != 0 &&
		(command.source == SimulationCommandSource::NetworkPeer || command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

static_assert(std::is_trivially_copyable<AuthoritativeThrowCommand>::value,
	"throw commands must remain pointer-free values");
constexpr bool IsStructurallyValidAuthoritativeThrowCommand(const AuthoritativeThrowCommand& command) noexcept
{
	return command.soldier.valid() && command.targetGrid >= 0 && (command.targetLevel == 0 || command.targetLevel == 1) &&
		command.expectedHandItem != 0 && command.expectedWorldGeneration != 0 && command.expectedTurnSerial != 0 &&
		(command.source == SimulationCommandSource::NetworkPeer || command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

// The stock weapon-mode cycle (ChangeWeaponMode: single, burst, auto and the
// attached launcher's modes, as the weapon allows) for a co-op merc, against
// the exact hand item and mode its owner saw.
struct AuthoritativeWeaponModeCommand
{
	TacticalEntityId soldier;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	std::uint16_t expectedHandItem = 0;
	std::uint8_t expectedWeaponMode = 0;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
};
// Stock's scope mode key (ChangeScopeMode) for a co-op merc: the next sight of
// the gun in hand, against the exact gun and scope mode it was ordered for.
struct AuthoritativeScopeModeCommand
{
	TacticalEntityId soldier;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	std::uint16_t expectedHandItem = 0;
	std::int8_t expectedScopeMode = 0;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
};
static_assert(std::is_trivially_copyable<AuthoritativeScopeModeCommand>::value,
	"scope-mode commands must remain pointer-free values");
// The stock stealth (sneaking) toggle of an exact co-op merc: the movement
// flag the stock ToggleStealthMode sets, without its interface-panel state.
struct AuthoritativeStealthCommand
{
	TacticalEntityId soldier;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	bool expectedStealth = false;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
};
// The stock unload of an exact loaded gun in one of an exact settled co-op
// merc's slots (the item box's ammo button, EmptyWeaponMagazine); the
// magazine is placed as the stock box places it when the cursor is busy.
struct AuthoritativeUnloadGunCommand
{
	TacticalEntityId soldier;
	std::uint8_t slot = 0;
	std::uint64_t objectStateFingerprint = 0;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
};
static_assert(std::is_trivially_copyable<AuthoritativeUnloadGunCommand>::value,
	"unload commands must remain pointer-free values");
constexpr bool IsStructurallyValidAuthoritativeUnloadGunCommand(const AuthoritativeUnloadGunCommand& command) noexcept
{
	return command.soldier.valid() && command.objectStateFingerprint != 0 &&
		command.expectedWorldGeneration != 0 && command.expectedTurnSerial != 0 &&
		(command.source == SimulationCommandSource::NetworkPeer || command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

// The exact money in one of an exact settled co-op merc's slots, paid into the
// players' account (stock's ConfirmationToDepositMoneyToPlayersAccount).
struct AuthoritativeDepositMoneyCommand
{
	TacticalEntityId soldier;
	std::uint8_t slot = 0;
	std::uint64_t objectStateFingerprint = 0;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
};
static_assert(std::is_trivially_copyable<AuthoritativeDepositMoneyCommand>::value,
	"deposit commands must remain pointer-free values");
constexpr bool IsStructurallyValidAuthoritativeDepositMoneyCommand(const AuthoritativeDepositMoneyCommand& command) noexcept
{
	return command.soldier.valid() && command.objectStateFingerprint != 0 &&
		command.expectedWorldGeneration != 0 && command.expectedTurnSerial != 0 &&
		(command.source == SimulationCommandSource::NetworkPeer || command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

// An exact amount taken by an exact settled co-op merc into an exact empty
// place: out of the players' account, or off the money in one of the merc's own
// slots (stock's RemoveMoney, from either of its two money boxes).
inline constexpr std::uint8_t AuthoritativeMoneyAccount = 255;
struct AuthoritativeTakeMoneyCommand
{
	TacticalEntityId soldier;
	std::uint8_t sourceSlot = AuthoritativeMoneyAccount;
	std::uint8_t destinationSlot = 0;
	std::uint32_t amount = 0;
	// The money taken from; 0 for the account, whose balance is checked anew.
	std::uint64_t sourceStateFingerprint = 0;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
};
static_assert(std::is_trivially_copyable<AuthoritativeTakeMoneyCommand>::value,
	"money commands must remain pointer-free values");
constexpr bool IsStructurallyValidAuthoritativeTakeMoneyCommand(const AuthoritativeTakeMoneyCommand& command) noexcept
{
	return command.soldier.valid() && command.amount != 0 && command.amount <= 0x7fffffffu &&
		command.destinationSlot != command.sourceSlot && command.destinationSlot != AuthoritativeMoneyAccount &&
		(command.sourceSlot == AuthoritativeMoneyAccount) == (command.sourceStateFingerprint == 0) &&
		command.expectedWorldGeneration != 0 && command.expectedTurnSerial != 0 &&
		(command.source == SimulationCommandSource::NetworkPeer || command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

// A co-op merc and a vehicle in the sector: walk there and get in, get out, or take
// another seat, as stock's menu of seats and its panel do. Stock's own rules decide again
// as it runs, and it takes stock's points.
enum class AuthoritativeVehicleUse : std::uint8_t { Enter = 0, Leave = 1, Seat = 2 };
struct AuthoritativeVehicleCommand
{
	TacticalEntityId soldier;
	TacticalEntityId vehicle;
	AuthoritativeVehicleUse use = AuthoritativeVehicleUse::Enter;
	std::uint8_t seat = 0;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
};
static_assert(std::is_trivially_copyable<AuthoritativeVehicleCommand>::value,
	"vehicle commands must remain pointer-free values");
constexpr bool IsStructurallyValidAuthoritativeVehicleCommand(const AuthoritativeVehicleCommand& command) noexcept
{
	return command.soldier.valid() && command.vehicle.valid() && command.soldier != command.vehicle &&
		command.use <= AuthoritativeVehicleUse::Seat &&
		(command.use == AuthoritativeVehicleUse::Leave ? command.seat == 0 : command.seat < 10) &&
		command.expectedWorldGeneration != 0 && command.expectedTurnSerial != 0 &&
		(command.source == SimulationCommandSource::NetworkPeer || command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

inline constexpr std::uint32_t TacticalMaximumWorldItemSlot =
	static_cast<std::uint32_t>(
		std::numeric_limits<std::int32_t>::max());

// A merc's answer to a mine the team has found (stock's box of four), or to a
// booby trap on an exact ground item within reach: stock's YES to a noticed one,
// or reaching for the item while nobody has noticed the trap.
inline constexpr std::uint8_t AuthoritativeTrapTouch = 0;
inline constexpr std::uint8_t AuthoritativeTrapDisarm = 1;
inline constexpr std::uint8_t AuthoritativeTrapInspect = 2;
inline constexpr std::uint8_t AuthoritativeTrapRemoveFlag = 3;
inline constexpr std::uint8_t AuthoritativeTrapBlowUp = 4;
struct AuthoritativeTrapAnswerCommand
{
	TacticalEntityId soldier;
	TacticalWorldItemId item;
	std::int32_t grid = -1;
	bool mine = false;
	std::uint8_t answer = AuthoritativeTrapTouch;
	// The bomb or the trapped object, exactly as prepared.
	std::uint64_t itemStateFingerprint = 0;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
};
static_assert(std::is_trivially_copyable<AuthoritativeTrapAnswerCommand>::value,
	"trap answers must remain pointer-free values");
constexpr bool IsStructurallyValidAuthoritativeTrapAnswerCommand(const AuthoritativeTrapAnswerCommand& command) noexcept
{
	return command.soldier.valid() && command.item.valid() && command.item.slot <= TacticalMaximumWorldItemSlot &&
		command.grid >= 0 && (command.mine
			? command.answer >= AuthoritativeTrapDisarm && command.answer <= AuthoritativeTrapBlowUp
			: command.answer <= AuthoritativeTrapDisarm) &&
		command.itemStateFingerprint != 0 && command.expectedWorldGeneration != 0 && command.expectedTurnSerial != 0 &&
		(command.source == SimulationCommandSource::NetworkPeer || command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

// Stock's use of the item in hand on a tile or on whoever stands there
// (HandleItem's branches past the weapons), by an exact settled co-op merc on
// the tile stock uses it from: the walk there is an ordinary move before this.
// Which use it is follows from the item and the tile (HandItemUse.h); the
// answer to stock's own box, where it has one, comes with the order.
struct AuthoritativeUseHandItemCommand
{
	TacticalEntityId soldier;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	std::int32_t expectedActorGrid = TacticalNoTargetGrid;
	std::int32_t targetGrid = TacticalNoTargetGrid;
	std::int8_t targetLevel = 0;
	std::uint16_t expectedHandItem = 0;
	HandItemQuestion question = HandItemQuestion::None;
	std::uint8_t answer = 0;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
};
static_assert(std::is_trivially_copyable<AuthoritativeUseHandItemCommand>::value,
	"hand-item commands must remain pointer-free values");
constexpr bool IsStructurallyValidAuthoritativeUseHandItemCommand(const AuthoritativeUseHandItemCommand& command) noexcept
{
	return command.soldier.valid() && command.expectedWorldGeneration != 0 && command.expectedTurnSerial != 0 &&
		command.expectedActorGrid >= 0 && command.targetGrid >= 0 &&
		(command.targetLevel == 0 || command.targetLevel == 1) && command.expectedHandItem != 0 &&
		IsHandItemAnswer(command.question, command.answer) &&
		(command.source == SimulationCommandSource::NetworkPeer || command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

// Part of a stack, or a stack onto the same item, as stock's item cursor puts
// it down: into an own or a teammate's slot, wherever it fits at a teammate
// (stock's click on one), or on the ground where the merc stands. What does not
// fit stays in the source slot. A different item in the slot makes room for it
// and goes to `displacedSlot`, the place of stock's cursor.
inline constexpr std::uint8_t AuthoritativeStackFreePlace = 255;
inline constexpr std::uint8_t AuthoritativeStackGround = 254;
inline constexpr std::uint8_t NoDisplacedSlot = 255;
struct AuthoritativeMoveStackCommand
{
	TacticalEntityId soldier;
	// The merc whose slot takes it; the soldier for an own slot or the ground.
	TacticalEntityId target;
	std::uint8_t sourceSlot = UINT8_MAX;
	std::uint8_t destinationSlot = UINT8_MAX;
	std::uint8_t count = 0;
	std::uint8_t object = AnyStackObject;
	std::uint8_t displacedSlot = NoDisplacedSlot;
	std::int16_t expectedActionPointCost = -1;
	std::uint64_t sourceStateFingerprint = 0;
	// The slot; the whole inventory for a free place; 0 for the ground.
	std::uint64_t destinationStateFingerprint = 0;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
};
static_assert(std::is_trivially_copyable<AuthoritativeMoveStackCommand>::value,
	"stack commands must remain pointer-free values");
constexpr bool IsStructurallyValidAuthoritativeMoveStackCommand(const AuthoritativeMoveStackCommand& command) noexcept
{
	const bool own = command.target == command.soldier;
	const bool ground = command.destinationSlot == AuthoritativeStackGround;
	const bool freePlace = command.destinationSlot == AuthoritativeStackFreePlace;
	return command.soldier.valid() && command.target.valid() && command.count != 0 &&
		(command.object == AnyStackObject || command.count == 1) &&
		IsSupportedInventorySwapSlot(command.sourceSlot) &&
		(ground ? own : freePlace ? !own : IsSupportedInventorySwapSlot(command.destinationSlot) &&
			(!own || command.destinationSlot != command.sourceSlot)) &&
		(command.displacedSlot == NoDisplacedSlot || (own && !ground &&
			IsSupportedInventorySwapSlot(command.displacedSlot) && command.displacedSlot != command.destinationSlot)) &&
		command.expectedActionPointCost >= 0 && command.sourceStateFingerprint > 1 &&
		ground == (command.destinationStateFingerprint == 0) &&
		command.expectedWorldGeneration != 0 && command.expectedTurnSerial != 0 &&
		(command.source == SimulationCommandSource::NetworkPeer || command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

// The things chosen in stock's pickup list, in the order they lie there: bit n
// is the n-th thing on the tile a merc could take, from the top of the furniture
// first. The points of one pickup pay for all; what finds no place stays.
struct AuthoritativePickupPileCommand
{
	TacticalEntityId soldier;
	std::int32_t grid = -1;
	std::int8_t level = -1;
	std::uint64_t chosen = 0;
	std::int16_t expectedActionPointCost = -1;
	// Everything on the tile, and everything the merc carries.
	std::uint64_t pileStateFingerprint = 0;
	std::uint64_t inventoryStateFingerprint = 0;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
};
static_assert(std::is_trivially_copyable<AuthoritativePickupPileCommand>::value,
	"pile commands must remain pointer-free values");
constexpr bool IsStructurallyValidAuthoritativePickupPileCommand(const AuthoritativePickupPileCommand& command) noexcept
{
	return command.soldier.valid() && command.grid >= 0 && (command.level == 0 || command.level == 1) &&
		command.chosen != 0 && command.expectedActionPointCost > 0 && command.pileStateFingerprint != 0 &&
		command.inventoryStateFingerprint != 0 &&
		command.expectedWorldGeneration != 0 && command.expectedTurnSerial != 0 &&
		(command.source == SimulationCommandSource::NetworkPeer || command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

// Stock's removal of one attachment (the item description box) from an exact
// object into an exact empty slot of the same merc.
struct AuthoritativeDetachItemCommand
{
	TacticalEntityId soldier;
	std::uint8_t slot = UINT8_MAX;
	std::uint8_t object = 0;
	std::uint8_t attachment = 0;
	std::uint8_t destinationSlot = UINT8_MAX;
	std::uint16_t item = 0;
	std::int16_t expectedActionPointCost = -1;
	std::uint64_t objectStateFingerprint = 0;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
};
static_assert(std::is_trivially_copyable<AuthoritativeDetachItemCommand>::value,
	"detach commands must remain pointer-free values");
constexpr bool IsStructurallyValidAuthoritativeDetachItemCommand(const AuthoritativeDetachItemCommand& command) noexcept
{
	return command.soldier.valid() && IsSupportedInventorySwapSlot(command.slot) &&
		IsSupportedInventorySwapSlot(command.destinationSlot) && command.destinationSlot != command.slot &&
		command.item != 0 && command.expectedActionPointCost >= 0 && command.objectStateFingerprint > 1 &&
		command.expectedWorldGeneration != 0 && command.expectedTurnSerial != 0 &&
		(command.source == SimulationCommandSource::NetworkPeer || command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

// A click in stock's item description box or on its key ring (ItemBoxOrder.h), for an
// exact idle co-op merc and everything the merc carries as it is now.
struct AuthoritativeItemBoxCommand
{
	TacticalEntityId soldier;
	ItemBoxOrder order;
	std::int16_t expectedActionPointCost = -1;
	std::uint64_t carriedStateFingerprint = 0;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
};
static_assert(std::is_trivially_copyable<AuthoritativeItemBoxCommand>::value,
	"item box commands must remain pointer-free values");
constexpr bool IsStructurallyValidAuthoritativeItemBoxCommand(const AuthoritativeItemBoxCommand& command) noexcept
{
	return command.soldier.valid() && IsStructurallyValidItemBoxOrder(command.order) &&
		command.expectedActionPointCost >= 0 && command.carriedStateFingerprint != 0 &&
		command.expectedWorldGeneration != 0 && command.expectedTurnSerial != 0 &&
		(command.source == SimulationCommandSource::NetworkPeer || command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

// Stock's reload of the robot by a merc beside it: one magazine out of a slot
// into the gun in the robot's hand. What is left of it goes back to the merc.
struct AuthoritativeReloadRobotCommand
{
	TacticalEntityId soldier;
	TacticalEntityId robot;
	std::uint8_t sourceSlot = UINT8_MAX;
	std::uint8_t object = AnyStackObject;
	std::int32_t expectedActorGrid = -1;
	std::int32_t expectedRobotGrid = -1;
	std::uint64_t sourceStateFingerprint = 0;
	std::uint64_t gunStateFingerprint = 0;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
};
static_assert(std::is_trivially_copyable<AuthoritativeReloadRobotCommand>::value,
	"robot commands must remain pointer-free values");
constexpr bool IsStructurallyValidAuthoritativeReloadRobotCommand(const AuthoritativeReloadRobotCommand& command) noexcept
{
	return command.soldier.valid() && command.robot.valid() && command.robot != command.soldier &&
		IsSupportedInventorySwapSlot(command.sourceSlot) && command.expectedActorGrid >= 0 &&
		command.expectedRobotGrid >= 0 && command.expectedActorGrid != command.expectedRobotGrid &&
		command.sourceStateFingerprint > 1 && command.gunStateFingerprint > 1 &&
		command.expectedWorldGeneration != 0 && command.expectedTurnSerial != 0 &&
		(command.source == SimulationCommandSource::NetworkPeer || command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

// The stock shot of an exact idle co-op merc's hand gun at a tile, with an aim
// level, through the stock HandleItem fire sequence (no actor target proof:
// stock fires at the location, hitting whoever the shot meets).
struct AuthoritativeFireAtTileCommand
{
	TacticalEntityId soldier;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	std::int32_t targetGrid = TacticalNoTargetGrid;
	std::int8_t targetLevel = 0;
	std::uint8_t aimTime = 0;
	std::uint16_t expectedHandItem = 0;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
	std::uint8_t rounds = 0;
	// A burst or full auto drawn over several tiles: the tiles in the order they
	// are fired at, and zeroes behind the last one.
	std::uint8_t spreadCount = 0;
	std::array<std::int32_t, TacticalMaximumSpreadTiles> spread{};
};
static_assert(std::is_trivially_copyable<AuthoritativeFireAtTileCommand>::value,
	"fire-at-tile commands must remain pointer-free values");
constexpr bool IsStructurallyValidAuthoritativeFireAtTileCommand(const AuthoritativeFireAtTileCommand& command) noexcept
{
	if (command.spreadCount == 1 || command.spreadCount > command.spread.size() ||
		command.rounds > TacticalMaximumAutofireRounds) return false;
	for (std::size_t tile = 0; tile < command.spread.size(); ++tile)
		if (tile < command.spreadCount ? command.spread[tile] <= 0 : command.spread[tile] != 0) return false;
	return command.soldier.valid() && command.expectedWorldGeneration != 0 && command.expectedTurnSerial != 0 &&
		command.targetGrid >= 0 && (command.targetLevel == 0 || command.targetLevel == 1) &&
		command.aimTime <= TacticalMaximumAimedFirearmAimTime && command.expectedHandItem != 0 &&
		(command.source == SimulationCommandSource::NetworkPeer || command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

// The stock use of a consumable on the merc itself (ApplyConsumable, as an
// object dropped on its own portrait) by an exact settled co-op merc, from an
// exact object in one of its inventory slots.
struct AuthoritativeUseItemCommand
{
	TacticalEntityId soldier;
	std::uint8_t slot = 0;
	std::uint64_t objectStateFingerprint = 0;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
};
static_assert(std::is_trivially_copyable<AuthoritativeUseItemCommand>::value,
	"use-item commands must remain pointer-free values");
constexpr bool IsStructurallyValidAuthoritativeUseItemCommand(const AuthoritativeUseItemCommand& command) noexcept
{
	return command.soldier.valid() && command.objectStateFingerprint != 0 &&
		command.expectedWorldGeneration != 0 && command.expectedTurnSerial != 0 &&
		(command.source == SimulationCommandSource::NetworkPeer || command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

// A stock knife stab or punch (by the hand item's class; an empty hand
// punches) of an exact settled co-op merc at an exact adjacent hostile it can
// see, with the stock AP: the stock HandleItem path for a merc already on the
// tile the stock action-grid search would walk it to (no walk-up).
struct AuthoritativeMeleeAttackCommand
{
	TacticalEntityId soldier;
	TacticalEntityId target;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	std::int32_t expectedActorGrid = TacticalNoTargetGrid;
	std::int32_t expectedTargetGrid = TacticalNoTargetGrid;
	std::int8_t expectedTargetLevel = 0;
	std::uint16_t expectedHandItem = 0;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
	// Stock's one aim level for a blow, and the body part it is aimed at.
	bool aimed = false;
	std::uint8_t bodyPart = 0;
};
static_assert(std::is_trivially_copyable<AuthoritativeMeleeAttackCommand>::value,
	"melee commands must remain pointer-free values");
constexpr bool IsStructurallyValidAuthoritativeMeleeAttackCommand(const AuthoritativeMeleeAttackCommand& command) noexcept
{
	return command.soldier.valid() && command.target.valid() && command.soldier != command.target &&
		command.expectedWorldGeneration != 0 && command.expectedTurnSerial != 0 &&
		command.expectedActorGrid >= 0 && command.expectedTargetGrid >= 0 &&
		command.expectedActorGrid != command.expectedTargetGrid &&
		(command.expectedTargetLevel == 0 || command.expectedTargetLevel == 1) &&
		command.bodyPart <= TacticalMaximumAimedBodyPart &&
		(command.source == SimulationCommandSource::NetworkPeer || command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

// The stock J key (climb a roof, jump a fence, climb a wall) or, with
// `window`, Shift+J (jump through a window) of an exact settled co-op merc
// that has not moved or turned since its owner pressed it. The options and
// their checks are the stock key's (TacticalActorTraversal::
// choosePlayerTraversal); the first that starts is taken.
struct AuthoritativeTraverseCommand
{
	TacticalEntityId soldier;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	std::int32_t expectedGrid = TacticalNoTargetGrid;
	std::int8_t expectedLevel = 0;
	std::uint8_t expectedDirection = 0;
	bool window = false;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
};
static_assert(std::is_trivially_copyable<AuthoritativeTraverseCommand>::value,
	"traverse commands must remain pointer-free values");
constexpr bool IsStructurallyValidAuthoritativeTraverseCommand(const AuthoritativeTraverseCommand& command) noexcept
{
	return command.soldier.valid() && command.expectedWorldGeneration != 0 && command.expectedTurnSerial != 0 &&
		command.expectedGrid >= 0 && (command.expectedLevel == 0 || command.expectedLevel == 1) &&
		command.expectedDirection < TacticalDirectionCount &&
		(command.source == SimulationCommandSource::NetworkPeer || command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

static_assert(std::is_trivially_copyable<AuthoritativeStealthCommand>::value,
	"stealth commands must remain pointer-free values");
constexpr bool IsStructurallyValidAuthoritativeStealthCommand(const AuthoritativeStealthCommand& command) noexcept
{
	return command.soldier.valid() && command.expectedWorldGeneration != 0 && command.expectedTurnSerial != 0 &&
		(command.source == SimulationCommandSource::NetworkPeer || command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

static_assert(std::is_trivially_copyable<AuthoritativeWeaponModeCommand>::value,
	"weapon-mode commands must remain pointer-free values");
constexpr bool IsStructurallyValidAuthoritativeWeaponModeCommand(
	const AuthoritativeWeaponModeCommand& command) noexcept
{
	return command.soldier.valid() && command.expectedWorldGeneration != 0 && command.expectedTurnSerial != 0 &&
		command.expectedHandItem != 0 && command.expectedWeaponMode < TacticalWeaponModeCount &&
		(command.source == SimulationCommandSource::NetworkPeer || command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

constexpr bool IsStructurallyValidAuthoritativeScopeModeCommand(
	const AuthoritativeScopeModeCommand& command) noexcept
{
	return command.soldier.valid() && command.expectedWorldGeneration != 0 && command.expectedTurnSerial != 0 &&
		command.expectedHandItem != 0 && command.expectedScopeMode >= TacticalMinimumScopeMode &&
		command.expectedScopeMode < TacticalScopeModeCount &&
		(command.source == SimulationCommandSource::NetworkPeer || command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

static_assert(std::is_trivially_copyable<AuthoritativeConverseCommand>::value,
	"conversation answers must remain pointer-free values");

constexpr bool IsStructurallyValidAuthoritativeConverseCommand(
	const AuthoritativeConverseCommand& command) noexcept
{
	return command.soldier.valid() && command.expectedWorldGeneration != 0 &&
		command.npcProfile != 0 && command.sourceProfile != TacticalNoProfile &&
		command.sourceProfile != command.npcProfile &&
		(command.approach <= 5 || command.approach == 9 || command.approach == 28) &&
		(command.source == SimulationCommandSource::NetworkPeer ||
		 command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

static_assert(std::is_trivially_copyable<PassInterruptCommand>::value,
	"interrupt pass commands must remain pointer-free values");

constexpr bool IsStructurallyValidPassInterruptCommand(
	const PassInterruptCommand& command) noexcept
{
	// System: the server passes for a merc whose owner is offline (the
	// interrupt otherwise waits for a vote nobody can send).
	return command.soldier.valid() &&
		command.expectedWorldGeneration != 0 &&
		command.expectedInterruptSerial != 0 &&
		(command.source == SimulationCommandSource::NetworkPeer ||
		 command.source == SimulationCommandSource::System ||
		 command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

// Door completion can outlive the executor scope. Newly produced local/System
// work may cross the established peer boundary; replay and peer-originated work
// perform the same local animation without reflection.
constexpr bool ShouldReplicateWorldObjectCompletion(
	SimulationCommandSource source,
	TacticalEventPolicy eventPolicy) noexcept
{
	return eventPolicy == TacticalEventPolicy::Replicated &&
		(source == SimulationCommandSource::LocalPlayer ||
		 source == SimulationCommandSource::System);
}

// Entity-to-entity player intent always carries both incarnations. Soldier
// pool slots are reused, including while an actor is walking toward a delayed
// interaction, so a slot alone is not an authoritative target identity.
struct StartConversationCommand
{
	TacticalEntityId soldier;
	TacticalEntityId target;
	SimulationCommandSource source;
};

struct ApproachConversationCommand
{
	TacticalEntityId soldier;
	TacticalEntityId target;
	std::int32_t destinationGrid;
	std::uint16_t movementMode;
	bool forceRestart;
	SimulationCommandSource source;
};

inline constexpr std::uint8_t TacticalMaximumVehicleSeats = 10;

struct EnterVehicleCommand
{
	TacticalEntityId soldier;
	TacticalEntityId vehicle;
	std::uint8_t direction;
	std::uint8_t seatIndex;
	SimulationCommandSource source;
};

struct ApproachVehicleCommand
{
	TacticalEntityId soldier;
	TacticalEntityId vehicle;
	std::uint8_t direction;
	std::uint8_t seatIndex;
	std::int32_t destinationGrid;
	std::uint16_t movementMode;
	bool forceRestart;
	SimulationCommandSource source;
};

enum class TacticalWorldItemPickupKind : std::uint8_t
{
	SpecificItem = 0,
	SearchGrid = 1
};

constexpr bool IsValidTacticalWorldItemPickupKind(
	TacticalWorldItemPickupKind kind) noexcept
{
	switch (kind)
	{
		case TacticalWorldItemPickupKind::SpecificItem:
		case TacticalWorldItemPickupKind::SearchGrid:
			return true;
	}
	return false;
}

// Exact, synchronous dedicated-co-op pickup into an empty ordinary pocket.
// These proofs are captured by the authority, never supplied by a client.
struct AuthoritativePickupWorldItemCommand
{
	TacticalEntityId soldier;
	TacticalWorldItemId item;
	std::uint8_t destinationSlot = UINT8_MAX;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	std::int32_t expectedActorGrid = -1;
	std::int8_t expectedActorLevel = -1;
	std::uint16_t expectedAnimationState = UINT16_MAX;
	std::uint8_t expectedDirection = 8;
	std::uint64_t expectedActorStateFingerprint = 0;
	std::uint64_t sourceStateFingerprint = 0;
	std::uint64_t destinationStateFingerprint = 0;
	std::uint64_t expectedPoolStateFingerprint = 0;
	std::int16_t expectedActionPointCost = -1;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
};

static_assert(std::is_trivially_copyable<AuthoritativePickupWorldItemCommand>::value,
	"ground pickup commands must remain pointer-free values");

constexpr bool IsSupportedAuthoritativePickupPocket(std::uint8_t slot) noexcept
{
	return slot >= 14 && slot < 55;
}

// A prepared pickup with this destination runs stock's AutoPlaceObject on the
// ground object (SoldierGetItemFromWorld, 11.16); its destination fingerprint
// pins the whole inventory instead of one empty pocket.
constexpr std::uint8_t AuthoritativePickupAutoPlaceSlot = UINT8_MAX;

constexpr bool IsStructurallyValidAuthoritativePickupWorldItemCommand(
	const AuthoritativePickupWorldItemCommand& command) noexcept
{
	return command.soldier.valid() && command.item.valid() &&
		command.item.slot <= TacticalMaximumWorldItemSlot &&
		(IsSupportedAuthoritativePickupPocket(command.destinationSlot) ||
			command.destinationSlot == AuthoritativePickupAutoPlaceSlot) &&
		command.expectedWorldGeneration != 0 && command.expectedTurnSerial != 0 &&
		command.expectedActorGrid >= 0 &&
		(command.expectedActorLevel == 0 || command.expectedActorLevel == 1) &&
		command.expectedAnimationState != UINT16_MAX && command.expectedDirection < 8 &&
		command.expectedActorStateFingerprint != 0 && command.sourceStateFingerprint != 0 &&
		command.destinationStateFingerprint != 0 && command.expectedPoolStateFingerprint != 0 &&
		command.expectedActionPointCost > 0 &&
		(command.source == SimulationCommandSource::NetworkPeer || command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

// Exact, synchronous dedicated-co-op drop. The authority pins the whole
// source object and actor pose. From a pocket onto a bare tile the object moves
// without an allocation; anything else goes stock's way (AddItemToPool).
struct AuthoritativeDropInventoryItemCommand
{
	TacticalEntityId soldier;
	std::uint8_t sourceSlot = UINT8_MAX;
	std::uint64_t expectedWorldGeneration = 0;
	std::uint64_t expectedTurnSerial = 0;
	std::int32_t expectedActorGrid = -1;
	std::int8_t expectedActorLevel = -1;
	std::uint16_t expectedAnimationState = UINT16_MAX;
	std::uint8_t expectedDirection = 8;
	std::uint64_t expectedActorStateFingerprint = 0;
	std::uint64_t sourceStateFingerprint = 0;
	std::int16_t expectedActionPointCost = -1;
	SimulationCommandSource source = SimulationCommandSource::NetworkPeer;
	TacticalCommandAuthorityPolicy authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
};

static_assert(std::is_trivially_copyable<AuthoritativeDropInventoryItemCommand>::value,
	"ground drop commands must remain pointer-free values");

constexpr bool IsStructurallyValidAuthoritativeDropInventoryItemCommand(
	const AuthoritativeDropInventoryItemCommand& command) noexcept
{
	return command.soldier.valid() && IsSupportedInventorySwapSlot(command.sourceSlot) &&
		command.expectedWorldGeneration != 0 && command.expectedTurnSerial != 0 &&
		command.expectedActorGrid >= 0 &&
		(command.expectedActorLevel == 0 || command.expectedActorLevel == 1) &&
		command.expectedAnimationState != UINT16_MAX && command.expectedDirection < 8 &&
		command.expectedActorStateFingerprint != 0 && command.sourceStateFingerprint != 0 &&
		command.expectedActionPointCost > 0 &&
		(command.source == SimulationCommandSource::NetworkPeer || command.source == SimulationCommandSource::Replay) &&
		command.authority == TacticalCommandAuthorityPolicy::DedicatedCoop;
}

struct PickupWorldItemCommand
{
	TacticalEntityId soldier;
	TacticalWorldItemId item;
	std::int32_t grid;
	// Item-pool display height above its tactical floor, not the actor's
	// ground/roof level. The JA2 executor validates that floor separately.
	std::int8_t renderHeight;
	TacticalWorldItemPickupKind kind;
	SimulationCommandSource source;
};

// Stealing is a delayed actor-to-actor interaction. Capture both the target
// incarnation and its issued location so walking to the target cannot silently
// retarget a replacement slot occupant or follow an actor that has moved.
struct StealFromActorCommand
{
	TacticalEntityId soldier;
	TacticalEntityId target;
	std::int32_t targetGrid;
	std::int8_t targetLevel;
	SimulationCommandSource source;
};

// Position exchange mutates two actors atomically. Capturing both issued grids
// and their common level makes a queued/replayed command reject changed world
// state instead of swapping actors from unrelated later positions.
struct ExchangePositionsCommand
{
	TacticalEntityId soldier;
	TacticalEntityId target;
	std::int32_t soldierGrid;
	std::int32_t targetGrid;
	std::int8_t level;
	SimulationCommandSource source;
};

// Multiplayer movement packets are authoritative path snapshots, not local
// pathfinding intent. Keeping the fixed legacy capacity in a value command
// lets network and replay ingress preserve the exact remote path without
// exposing TacticalActor storage or re-running pathfinding on the receiver.
inline constexpr std::size_t TacticalReplicatedPathCapacity = 30;

struct SynchronizeActorPathCommand
{
	TacticalEntityId soldier;
	std::int32_t reportedGrid;
	std::int32_t destinationGrid;
	std::uint16_t movementState;
	std::uint16_t currentPathIndex;
	std::uint16_t pathSize;
	std::array<std::uint16_t, TacticalReplicatedPathCapacity> path{};
	SimulationCommandSource source;
};

// The established multiplayer fire packet carries the selected weapon in a
// field that is separate from the normal fire event. Capture it as part of the
// same authoritative operation so a queued packet cannot use later actor
// state.
struct SynchronizeActorFireCommand
{
	TacticalEntityId soldier;
	std::int32_t targetGrid;
	std::int8_t targetLevel;
	std::int8_t targetCubeLevel;
	std::uint32_t attackingWeapon;
	SimulationCommandSource source;
};

// A remote stop is also a small reconciliation snapshot. The receiver first
// restores the owner's reported cell/direction and then applies the legacy
// halt/no-AP policy as one ordered command.
struct SynchronizeActorStopCommand
{
	TacticalEntityId soldier;
	std::int32_t reportedGrid;
	std::int16_t positionX;
	std::int16_t positionY;
	std::uint8_t direction;
	bool stop;
	SimulationCommandSource source;
};

// Multiplayer healing is an authoritative vitals snapshot rather than a
// request to run local medical treatment. Retain both signed legacy bytes with
// the resolved actor incarnation so queue pressure cannot redirect a packet to
// a later occupant of the same soldier slot. Application is intrinsically
// local-only: received and replayed snapshots never emit another heal packet.
struct SynchronizeActorVitalsCommand
{
	TacticalEntityId soldier;
	std::int8_t health;
	std::int8_t bleeding;
	SimulationCommandSource source;
};

// Network turn synchronization has two host-dependent compatibility actions:
// clients may need to enter combat and close their current turn before the
// common BeginTeamTurn boundary. Recording those decisions makes replay
// execution independent from whatever network role exists later.
struct SynchronizeTurnCommand
{
	std::uint8_t nextTeam;
	bool enterCombat;
	bool endClientTurn;
	SimulationCommandSource source;
};

constexpr bool IsSimulationSynchronizationSource(
	SimulationCommandSource source) noexcept
{
	return source == SimulationCommandSource::NetworkPeer ||
		source == SimulationCommandSource::Replay;
}

constexpr bool IsSimulationSystemSource(
	SimulationCommandSource source) noexcept
{
	return source == SimulationCommandSource::System ||
		source == SimulationCommandSource::Replay;
}

// Only a freshly produced authoritative System continuation may cross the
// legacy multiplayer boundary. Replay is executable System provenance, but it
// must never re-emit captured outbound traffic.
constexpr bool ShouldReplicateWeaponConfigurationFire(
	SimulationCommandSource source,
	TacticalEventPolicy eventPolicy) noexcept
{
	return source == SimulationCommandSource::System &&
		eventPolicy == TacticalEventPolicy::Replicated;
}

// A closed, value-only command set keeps the deterministic queue independent
// from JA2 globals and pointers. New commands extend this variant while their
// legacy executors remain in the compatibility layer during migration.
using SimulationCommand = std::variant<
	EndTurnCommand,
	ChangeStanceCommand,
	BeginFireWeaponCommand,
	BeginSelectedFireWeaponCommand,
	MoveToGridCommand,
	SetFacingCommand,
	SetStealthModeCommand,
	StopMovementCommand,
	CycleWeaponModeCommand,
	CycleScopeModeCommand,
	ReloadWeaponCommand,
	TraverseObstacleCommand,
	ActivateWorldObjectCommand,
	ApproachWorldObjectCommand,
	StartConversationCommand,
	ApproachConversationCommand,
	EnterVehicleCommand,
	ApproachVehicleCommand,
	PickupWorldItemCommand,
	StealFromActorCommand,
	ExchangePositionsCommand,
	SetWeaponReadyCommand,
	CancelDragCommand,
	SynchronizeActorPathCommand,
	SynchronizeActorFireCommand,
	SynchronizeActorStopCommand,
	SynchronizeTurnCommand,
	BulkReloadWeaponsCommand,
	ApplyWeaponConfigurationCommand,
	SystemWorldObjectInteractionCommand,
	SynchronizeActorVitalsCommand,
	AimedFirearmAttackCommand,
	AuthoritativeDoorOpenCloseCommand,
	PassInterruptCommand,
	BeginFirstAidCommand,
	SwapInventorySlotsCommand,
	TransferInventoryItemCommand,
	AuthoritativePickupWorldItemCommand,
	AuthoritativeDropInventoryItemCommand,
	AuthoritativeConverseCommand,
	AuthoritativeGiveItemCommand,
	AuthoritativeDoorActionCommand,
	AuthoritativeWeaponModeCommand,
	AuthoritativeThrowCommand,
	AuthoritativeAttachItemCommand,
	AuthoritativeStealthCommand,
	AuthoritativeTraverseCommand,
	AuthoritativeMeleeAttackCommand,
	AuthoritativeUseItemCommand,
	AuthoritativeFireAtTileCommand,
	AuthoritativeUnloadGunCommand,
	AuthoritativeDepositMoneyCommand,
	AuthoritativeTakeMoneyCommand,
	AuthoritativeUseHandItemCommand,
	AuthoritativeTrapAnswerCommand,
	AuthoritativeScopeModeCommand,
	AuthoritativeMoveStackCommand,
	AuthoritativePickupPileCommand,
	AuthoritativeDetachItemCommand,
	AuthoritativeReloadRobotCommand,
	AuthoritativeVehicleCommand,
	AuthoritativeItemBoxCommand>;

// EngineRuntime fixes this policy into its CommandStream type. Playback gets a
// distinct execution origin for every variant while the stream journals the
// original captured command; callers cannot supply a mismatched execution
// batch and diagnostic batch.
struct SimulationCommandPlaybackPolicy
{
	static SimulationCommand executionCommand(SimulationCommand command)
	{
		std::visit([](auto& value) noexcept {
			value.source = SimulationCommandSource::Replay;
		}, command);
		return command;
	}
};

// Shared transport/admission validation deliberately covers only the public
// value shape. Application-specific ranges and live-world policy belong to the
// JA2 executor. Keeping this visitor here prevents codecs and package ingress
// from acquiring subtly different command allowlists as the vocabulary grows.
inline bool IsStructurallyValidSimulationCommand(
	const SimulationCommand& command) noexcept
{
	if (command.valueless_by_exception()) return false;
	return std::visit([](const auto& value) noexcept {
		using Command = typename std::decay<decltype(value)>::type;
		if (!IsValidSimulationCommandSource(value.source)) return false;
		if constexpr (
			std::is_same<Command, EndTurnCommand>::value ||
			std::is_same<Command, SynchronizeTurnCommand>::value)
		{
			if constexpr (
				std::is_same<Command, SynchronizeTurnCommand>::value)
				return IsSimulationSynchronizationSource(value.source);
			else
				return IsValidTacticalCommandAuthorityPolicyForSource(
					value.authority, value.source);
		}
		else if constexpr (
			std::is_same<Command, BulkReloadWeaponsCommand>::value)
		{
			if ((value.source != SimulationCommandSource::LocalPlayer &&
					value.source != SimulationCommandSource::Replay) ||
				!IsValidTacticalBulkReloadMode(value.mode) ||
				value.soldierCount == 0 ||
				value.soldierCount > TacticalBulkReloadActorCapacity)
				return false;
			for (std::size_t index = 0; index < value.soldierCount; ++index)
			{
				if (!value.soldiers[index].valid() ||
					(index != 0 &&
						value.soldiers[index - 1].slot >=
							value.soldiers[index].slot))
					return false;
			}
			for (std::size_t index = value.soldierCount;
				index < TacticalBulkReloadActorCapacity; ++index)
				if (value.soldiers[index] != TacticalEntityId{}) return false;
			return true;
		}
		else if constexpr (
			std::is_same<Command, ApplyWeaponConfigurationCommand>::value)
		{
			if (!IsSimulationSystemSource(value.source) ||
				!value.soldier.valid() ||
				!IsValidTacticalWeaponConfigurationResult(value.result) ||
				!IsValidTacticalWeaponConfigurationCause(value.cause) ||
				!IsValidTacticalWeaponConfigurationPostApplyPolicy(
					value.postApplyPolicy) ||
				!IsValidTacticalWeaponConfigurationContinuation(
					value.continuation) ||
				!IsValidTacticalEventPolicy(value.eventPolicy) ||
				!IsValidTacticalWeaponConfigurationPolicyForCause(
					value.cause, value.postApplyPolicy,
					value.continuation))
				return false;
			const bool continuesRetaliation =
				value.continuation ==
					TacticalWeaponConfigurationContinuation::
						BeginFriendlyRetaliation;
			if (continuesRetaliation)
				return value.cause ==
						TacticalWeaponConfigurationCause::FriendlyRetaliation &&
					value.eventPolicy == TacticalEventPolicy::Replicated &&
					value.postApplyPolicy ==
						TacticalWeaponConfigurationPostApplyPolicy::
							DirtyMercPanelAndCursor &&
					value.target.valid() && value.target != value.soldier &&
					value.targetGrid >= 0 &&
					value.handItem <=
						std::numeric_limits<std::uint16_t>::max() &&
					value.previousItem == 0 && value.changedItem == 0 &&
					value.inventoryPosition == TacticalNoInventoryPosition;
			const bool completesHandItemChange =
				value.continuation ==
					TacticalWeaponConfigurationContinuation::
						CompleteHandItemChange;
			const bool completesEquipmentChange =
				value.continuation ==
					TacticalWeaponConfigurationContinuation::
						CompleteEquipmentChange;
			if (completesHandItemChange || completesEquipmentChange)
				return value.cause ==
						TacticalWeaponConfigurationCause::EquipmentChanged &&
					value.eventPolicy == TacticalEventPolicy::LocalOnly &&
					value.handItem <=
						std::numeric_limits<std::uint16_t>::max() &&
					value.previousItem <=
						std::numeric_limits<std::uint16_t>::max() &&
					value.changedItem <=
						std::numeric_limits<std::uint16_t>::max() &&
					value.inventoryPosition <=
						std::numeric_limits<std::uint16_t>::max() &&
					value.target == TacticalEntityId{} &&
					value.targetGrid == TacticalNoTargetGrid &&
					value.targetLevel == 0;
			return value.cause !=
					TacticalWeaponConfigurationCause::FriendlyRetaliation &&
				value.eventPolicy == TacticalEventPolicy::LocalOnly &&
				value.handItem <=
					std::numeric_limits<std::uint16_t>::max() &&
				value.target == TacticalEntityId{} &&
				value.targetGrid == TacticalNoTargetGrid &&
				value.targetLevel == 0 && value.previousItem == 0 &&
				value.changedItem == 0 &&
				value.inventoryPosition == TacticalNoInventoryPosition;
		}
		else if constexpr (
			std::is_same<Command,
				SystemWorldObjectInteractionCommand>::value)
		{
			return value.soldier.valid() &&
				IsStructurallyValidSystemWorldObjectInteractionCommand(value);
		}
		else if constexpr (
			std::is_same<Command, AimedFirearmAttackCommand>::value)
		{
			return value.soldier.valid() && value.target.valid() &&
				value.target != value.soldier &&
				value.expectedTargetGrid >= 0 &&
				value.expectedTargetLevel >= 0 &&
				value.expectedTargetLevel <= 1 &&
				value.aimTime <= TacticalMaximumAimedFirearmAimTime &&
				value.rounds <= TacticalMaximumAutofireRounds &&
				value.bodyPart <= TacticalMaximumAimedBodyPart &&
				value.expectedHandItem != 0 &&
				IsSimulationSynchronizationSource(value.source);
		}
		else if constexpr (
			std::is_same<Command,
				AuthoritativeDoorOpenCloseCommand>::value)
		{
			return IsStructurallyValidAuthoritativeDoorOpenCloseCommand(value);
		}
		else if constexpr (std::is_same<Command, BeginFirstAidCommand>::value)
		{
			return IsStructurallyValidBeginFirstAidCommand(value);
		}
		else if constexpr (
			std::is_same<Command, PassInterruptCommand>::value)
		{
			return IsStructurallyValidPassInterruptCommand(value);
		}
		else if constexpr (std::is_same<Command, AuthoritativeConverseCommand>::value)
		{
			return IsStructurallyValidAuthoritativeConverseCommand(value);
		}
		else if constexpr (std::is_same<Command, AuthoritativeGiveItemCommand>::value)
		{
			return IsStructurallyValidAuthoritativeGiveItemCommand(value);
		}
		else if constexpr (std::is_same<Command, AuthoritativeDoorActionCommand>::value)
		{
			return IsStructurallyValidAuthoritativeDoorActionCommand(value);
		}
		else if constexpr (std::is_same<Command, AuthoritativeWeaponModeCommand>::value)
		{
			return IsStructurallyValidAuthoritativeWeaponModeCommand(value);
		}
		else if constexpr (std::is_same<Command, AuthoritativeThrowCommand>::value)
		{
			return IsStructurallyValidAuthoritativeThrowCommand(value);
		}
		else if constexpr (std::is_same<Command, AuthoritativeAttachItemCommand>::value)
		{
			return IsStructurallyValidAuthoritativeAttachItemCommand(value);
		}
		else if constexpr (std::is_same<Command, AuthoritativeStealthCommand>::value)
		{
			return IsStructurallyValidAuthoritativeStealthCommand(value);
		}
		else if constexpr (std::is_same<Command, AuthoritativeTraverseCommand>::value)
		{
			return IsStructurallyValidAuthoritativeTraverseCommand(value);
		}
		else if constexpr (std::is_same<Command, AuthoritativeMeleeAttackCommand>::value)
		{
			return IsStructurallyValidAuthoritativeMeleeAttackCommand(value);
		}
		else if constexpr (std::is_same<Command, AuthoritativeUseItemCommand>::value)
		{
			return IsStructurallyValidAuthoritativeUseItemCommand(value);
		}
		else if constexpr (std::is_same<Command, AuthoritativeUseHandItemCommand>::value)
		{
			return IsStructurallyValidAuthoritativeUseHandItemCommand(value);
		}
		else if constexpr (std::is_same<Command, AuthoritativeFireAtTileCommand>::value)
		{
			return IsStructurallyValidAuthoritativeFireAtTileCommand(value);
		}
		else if constexpr (std::is_same<Command, AuthoritativeUnloadGunCommand>::value)
		{
			return IsStructurallyValidAuthoritativeUnloadGunCommand(value);
		}
		else if constexpr (std::is_same<Command, AuthoritativeDepositMoneyCommand>::value)
		{
			return IsStructurallyValidAuthoritativeDepositMoneyCommand(value);
		}
		else if constexpr (std::is_same<Command, AuthoritativeTakeMoneyCommand>::value)
		{
			return IsStructurallyValidAuthoritativeTakeMoneyCommand(value);
		}
		else if constexpr (std::is_same<Command, AuthoritativeVehicleCommand>::value)
		{
			return IsStructurallyValidAuthoritativeVehicleCommand(value);
		}
		else if constexpr (std::is_same<Command, AuthoritativeTrapAnswerCommand>::value)
		{
			return IsStructurallyValidAuthoritativeTrapAnswerCommand(value);
		}
		else if constexpr (std::is_same<Command, AuthoritativeScopeModeCommand>::value)
		{
			return IsStructurallyValidAuthoritativeScopeModeCommand(value);
		}
		else if constexpr (std::is_same<Command, AuthoritativeMoveStackCommand>::value)
		{
			return IsStructurallyValidAuthoritativeMoveStackCommand(value);
		}
		else if constexpr (std::is_same<Command, AuthoritativePickupPileCommand>::value)
		{
			return IsStructurallyValidAuthoritativePickupPileCommand(value);
		}
		else if constexpr (std::is_same<Command, AuthoritativeDetachItemCommand>::value)
		{
			return IsStructurallyValidAuthoritativeDetachItemCommand(value);
		}
		else if constexpr (std::is_same<Command, AuthoritativeReloadRobotCommand>::value)
		{
			return IsStructurallyValidAuthoritativeReloadRobotCommand(value);
		}
		else if constexpr (std::is_same<Command, AuthoritativeItemBoxCommand>::value)
		{
			return IsStructurallyValidAuthoritativeItemBoxCommand(value);
		}
		else if constexpr (std::is_same<Command, SwapInventorySlotsCommand>::value)
		{
			return IsStructurallyValidSwapInventorySlotsCommand(value);
		}
		else if constexpr (std::is_same<Command, TransferInventoryItemCommand>::value)
		{
			return IsStructurallyValidTransferInventoryItemCommand(value);
		}
		else if constexpr (std::is_same<Command, AuthoritativePickupWorldItemCommand>::value)
		{
			return IsStructurallyValidAuthoritativePickupWorldItemCommand(value);
		}
		else if constexpr (std::is_same<Command, AuthoritativeDropInventoryItemCommand>::value)
		{
			return IsStructurallyValidAuthoritativeDropInventoryItemCommand(value);
		}
		else
		{
			if (!value.soldier.valid()) return false;
			if constexpr (
				std::is_same<Command, SynchronizeActorPathCommand>::value)
				return IsSimulationSynchronizationSource(value.source) &&
					value.pathSize <= TacticalReplicatedPathCapacity &&
					value.currentPathIndex <= value.pathSize;
			if constexpr (
				std::is_same<Command, BeginSelectedFireWeaponCommand>::value)
				return IsSimulationSystemSource(value.source);
			if constexpr (
				std::is_same<Command, SynchronizeActorFireCommand>::value)
				return IsSimulationSynchronizationSource(value.source);
			if constexpr (
				std::is_same<Command, SynchronizeActorStopCommand>::value)
				return IsSimulationSynchronizationSource(value.source) &&
					IsValidTacticalDirection(value.direction);
			if constexpr (
				std::is_same<Command, SynchronizeActorVitalsCommand>::value)
				return IsSimulationSynchronizationSource(value.source);
			if constexpr (std::is_same<Command, MoveToGridCommand>::value)
				return IsValidTacticalMoveOrigin(value.origin) &&
					IsValidTacticalPendingActionPolicy(value.pendingAction) &&
					IsValidTacticalCommandAuthorityPolicyForSource(
						value.authority, value.source);
			if constexpr (std::is_same<Command, ChangeStanceCommand>::value)
				return IsValidTacticalEventPolicy(value.eventPolicy) &&
					(value.source != SimulationCommandSource::NetworkPeer ||
						value.eventPolicy == TacticalEventPolicy::LocalOnly) &&
					(value.authority !=
							TacticalCommandAuthorityPolicy::DedicatedCoop ||
					 value.eventPolicy == TacticalEventPolicy::LocalOnly) &&
					IsValidTacticalCommandAuthorityPolicyForSource(
						value.authority, value.source);
			if constexpr (std::is_same<Command, SetFacingCommand>::value)
				return IsValidTacticalDirection(value.direction) &&
					IsValidTacticalEventPolicy(value.eventPolicy) &&
					(value.source != SimulationCommandSource::NetworkPeer ||
						value.eventPolicy == TacticalEventPolicy::LocalOnly) &&
					(value.authority !=
							TacticalCommandAuthorityPolicy::DedicatedCoop ||
					 value.eventPolicy == TacticalEventPolicy::LocalOnly) &&
					IsValidTacticalCommandAuthorityPolicyForSource(
						value.authority, value.source);
			if constexpr (
				std::is_same<Command, StopMovementCommand>::value ||
				std::is_same<Command, ReloadWeaponCommand>::value)
				return IsValidTacticalCommandAuthorityPolicyForSource(
					value.authority, value.source);
			if constexpr (std::is_same<Command, SetWeaponReadyCommand>::value)
				return IsValidTacticalDirection(value.direction);
			if constexpr (std::is_same<Command, TraverseObstacleCommand>::value)
				return IsStructurallyValidTacticalTraversalCommand(value);
			if constexpr (
				std::is_same<Command, ActivateWorldObjectCommand>::value ||
				std::is_same<Command, ApproachWorldObjectCommand>::value)
				return IsValidTacticalDirection(value.direction);
			if constexpr (
				std::is_same<Command, StartConversationCommand>::value ||
				std::is_same<Command, ApproachConversationCommand>::value ||
				std::is_same<Command, StealFromActorCommand>::value ||
				std::is_same<Command, ExchangePositionsCommand>::value)
				return value.target.valid() && value.target != value.soldier;
			if constexpr (
				std::is_same<Command, EnterVehicleCommand>::value ||
				std::is_same<Command, ApproachVehicleCommand>::value)
				return value.vehicle.valid() &&
					value.vehicle != value.soldier &&
					IsValidTacticalDirection(value.direction) &&
					value.seatIndex < TacticalMaximumVehicleSeats;
			if constexpr (
				std::is_same<Command, PickupWorldItemCommand>::value)
				return IsValidTacticalWorldItemPickupKind(value.kind) &&
					(value.kind ==
						TacticalWorldItemPickupKind::SpecificItem
						? value.item.valid() &&
							value.item.slot <= TacticalMaximumWorldItemSlot
						: value.item == TacticalWorldItemId{});
			return true;
		}
	}, command);
}

#endif
