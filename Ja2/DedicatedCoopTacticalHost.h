#ifndef JA2_DEDICATED_COOP_TACTICAL_HOST_H
#define JA2_DEDICATED_COOP_TACTICAL_HOST_H

#include "CoopInventoryAuthority.h"
#include "DedicatedCoopAttack.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <thread>

#include <Engine/Adapters/JA2/TacticalCommandService.h>
#include <Engine/Adapters/JA2/TacticalCommandResult.h>
#include <Engine/Adapters/JA2/TacticalMoveDiagnostic.h>
#include <Engine/Core/RuntimeMessageBus.h>
#include <Multiplayer/CoopTacticalProtocol.h>
#include <Multiplayer/FullEngineCoopIngress.h>

class GameContext;

inline constexpr std::size_t MaximumDedicatedCoopTacticalCorrelations =
	CoopSession::MaximumCoopTacticalAssignedActors;

using DedicatedCoopTacticalActorList = std::array<TacticalEntityId,
	CoopSession::MaximumCoopTacticalAssignedActors>;

// A receipt has already crossed the gameplay boundary when this callback runs.
// The implementation must copy it into its own bounded main-thread outbound
// state before returning true. It must never call back into this host.
class DedicatedCoopTacticalReceiptSink
{
public:
	virtual ~DedicatedCoopTacticalReceiptSink() = default;
	virtual bool publish(
		const CoopSession::CoopTacticalIntentReceipt& receipt) noexcept = 0;
};

struct DedicatedCoopTacticalActorState
{
	bool exactIdentity = false;
	bool active = false;
	bool inSector = false;
	bool playerTeam = false;
	bool controllable = false;
	// Authoritative native interrupt eligibility. This includes the actor's
	// active-queue/moved state and the co-op coordinator's pass vote.
	bool interruptActionEligible = false;
};

// Who goes where a player clicks, and how (moverFor).
struct DedicatedCoopMover
{
	TacticalEntityId body;
	std::uint16_t movementMode = 0;
};

struct DedicatedCoopTacticalTurnState
{
	bool worldLoaded = false;
	std::uint64_t worldGeneration = 0;
	std::uint64_t turnSerial = 0;
	bool turnBased = false;
	bool inCombat = false;
	std::uint8_t currentTeam = 0;
	std::uint8_t playerTeam = 0;
	std::uint8_t nextTeam = 0;
	std::uint32_t pendingCombatActions = 0;
	bool interruptPending = false;
	TacticalInterruptPhase interruptPhase = TacticalInterruptPhase::None;
	std::uint64_t interruptSerial = 0;
	bool sharedDecisionPending = false;
	// Only a box both players share, not a shot or auto-bandage under way.
	bool sharedBoxPending = false;
};

// Read-only seams used by the main-thread bridge. The production implementation
// below resolves exact JA2 incarnations; focused tests can supply pointer-free
// snapshots without constructing a tactical world.
class DedicatedCoopTacticalLiveState
{
public:
	virtual ~DedicatedCoopTacticalLiveState() = default;
	virtual bool onMainThread() const noexcept = 0;
	virtual bool dedicatedCoopActive() const noexcept = 0;
	virtual bool campaignPackageActive(
		const std::string& packageId) const noexcept = 0;
	virtual bool legacyNetworkingActive() const noexcept = 0;
	virtual bool captureTurn(
		DedicatedCoopTacticalTurnState& state) const noexcept = 0;
	virtual bool captureActor(
		TacticalEntityId actor,
		DedicatedCoopTacticalActorState& state) const noexcept = 0;
	// `refusal`, when asked for, says why not.
	virtual bool canBeginMoveToGrid(
		TacticalEntityId actor,
		std::int32_t destinationGrid,
		std::uint16_t movementMode,
		bool reverse,
		bool exitGridPath,
		TacticalMoveFailure* refusal = nullptr) const noexcept = 0;
	// Stock's question before a walk by hand (UIHandleCMoveMerc): in a fight nobody
	// walks with the backpack open, and else its zipper closes.
	virtual bool packLetsWalk(TacticalEntityId) const noexcept { return true; }
	virtual bool prepareAimedFirearmAttack(
		TacticalEntityId actor,
		TacticalEntityId target,
		std::uint8_t aimTime,
		std::uint8_t rounds,
		std::uint8_t bodyPart,
		AimedFirearmAttackCommand& command) const noexcept = 0;
	virtual DedicatedCoopAttackOutcome captureAttackOutcome(
		std::uint64_t sequence, std::uint64_t world, TacticalEntityId actor) const noexcept = 0;
	virtual void releaseAttackOutcome(
		std::uint64_t sequence, std::uint64_t world, TacticalEntityId actor) noexcept = 0;
	// Stock wakes a sleeping merc as the player selects them. The server selects
	// nobody: the first order for them does it.
	virtual void wakeForOrder(TacticalEntityId actor) noexcept = 0;
	virtual bool prepareReloadWeapon(
		TacticalEntityId actor,
		ReloadWeaponCommand& command) const noexcept = 0;
	virtual bool prepareBeginFirstAid(
		TacticalEntityId actor, TacticalEntityId target,
		BeginFirstAidCommand& command) const noexcept = 0;
	// Stock's first-aid click from afar: the walk to the medic's action tile
	// beside the patient (slice 10).
	virtual bool prepareFirstAidApproach(
		TacticalEntityId actor, TacticalEntityId target,
		MoveToGridCommand& command) const noexcept = 0;
	// Stock's click on loot nobody can stand on (a table, an open crate): the
	// walk to the tile beside it.
	virtual DedicatedCoopApproach prepareLootApproach(
		TacticalEntityId actor, std::int32_t lootGrid, std::uint16_t movementMode,
		MoveToGridCommand& command) const noexcept = 0;
	// Talk preflight: a talk now, or stock's walk-up with the talk pending.
	// On success remembers `peer` as the requester of exactly this merc/NPC
	// pair so the panel that opens takes it as initiator.
	virtual bool prepareTalk(const CoopSession::PeerIdentity& peer,
		TacticalEntityId actor, TacticalEntityId target,
		SimulationCommand& command) noexcept = 0;
	// Why prepareTalk just refused, in the words stock has for it.
	virtual CoopSession::CoopTacticalIntentReceiptReason refusedTalkReason(
		TacticalEntityId, TacticalEntityId) const noexcept
	{
		return CoopSession::CoopTacticalIntentReceiptReason::GameplayRejected;
	}
	// Answer preflight against the exact published conversation.
	virtual bool prepareConverse(const CoopSession::PeerIdentity& peer,
		TacticalEntityId actor, std::uint32_t conversation, std::uint8_t approach,
		std::uint64_t worldGeneration, AuthoritativeConverseCommand& command) const noexcept = 0;
	virtual bool prepareSwapInventorySlots(
		TacticalEntityId actor, std::uint16_t sourceSlot, std::uint16_t destinationSlot,
		std::uint64_t expectedInventoryRevision,
		SwapInventorySlotsCommand& command) const noexcept = 0;
	virtual bool prepareTransferInventoryItem(
		TacticalEntityId actor, TacticalEntityId target,
		std::uint16_t sourceSlot, std::uint16_t destinationSlot,
		std::uint64_t expectedInventoryRevision,
		std::uint64_t expectedTargetInventoryRevision,
		TransferInventoryItemCommand& command) const noexcept = 0;
	virtual bool prepareDoorOpenClose(
		TacticalEntityId actor,
		TacticalWorldObjectId object,
		bool desiredOpen,
		AuthoritativeDoorOpenCloseCommand& command) const noexcept = 0;
	// Stock's click from afar on a door or a crate: the walk to its action tile
	// (11.9).
	virtual DedicatedCoopApproach prepareDoorApproach(
		TacticalEntityId actor,
		TacticalWorldObjectId object,
		bool desiredOpen,
		MoveToGridCommand& command) const noexcept = 0;
	virtual bool prepareDoorAction(
		TacticalEntityId actor,
		TacticalWorldObjectId object,
		std::uint8_t action,
		AuthoritativeDoorActionCommand& command) const noexcept = 0;
	virtual bool prepareWeaponMode(
		TacticalEntityId actor,
		std::uint8_t expectedWeaponMode,
		AuthoritativeWeaponModeCommand& command) const noexcept = 0;
	virtual bool prepareScopeMode(
		TacticalEntityId actor,
		std::uint16_t expectedHandItem,
		std::uint8_t expectedSight,
		AuthoritativeScopeModeCommand& command) const noexcept = 0;
	virtual bool prepareThrow(
		TacticalEntityId actor,
		std::int32_t targetGrid,
		std::int8_t targetLevel,
		AuthoritativeThrowCommand& command,
		DedicatedCoopThrowRefusal& refusal) const noexcept = 0;
	virtual bool prepareAttachItem(
		TacticalEntityId actor,
		std::uint8_t sourceSlot,
		std::uint8_t targetSlot,
		std::uint8_t object,
		AuthoritativeAttachItemCommand& command) const noexcept = 0;
	virtual DedicatedCoopStanceAnswer answerStance(
		TacticalEntityId actor,
		std::uint8_t stance) const noexcept = 0;
	virtual bool prepareStealth(
		TacticalEntityId actor,
		bool expectedStealth,
		AuthoritativeStealthCommand& command) const noexcept = 0;
	virtual bool prepareTraverse(
		TacticalEntityId actor,
		bool window,
		AuthoritativeTraverseCommand& command) const noexcept = 0;
	virtual bool prepareMeleeAttack(
		TacticalEntityId actor,
		TacticalEntityId target,
		bool aimed,
		std::uint8_t bodyPart,
		AuthoritativeMeleeAttackCommand& command) const noexcept = 0;
	// Stock's click with the item in hand: the use itself, the walk to stock's
	// action tile, the question the player has to answer first, or a refusal.
	virtual DedicatedCoopHandItemAnswer prepareUseHandItem(
		TacticalEntityId actor,
		std::int32_t grid,
		std::int8_t level,
		std::uint16_t expectedHandItem,
		HandItemQuestion question,
		std::uint8_t answer,
		AuthoritativeUseHandItemCommand& use,
		MoveToGridCommand& walk,
		HandItemQuestion& asked) const noexcept = 0;
	virtual bool prepareUseItem(
		TacticalEntityId actor,
		std::uint8_t slot,
		AuthoritativeUseItemCommand& command) const noexcept = 0;
	virtual bool prepareUnloadGun(
		TacticalEntityId actor,
		std::uint8_t slot,
		AuthoritativeUnloadGunCommand& command) const noexcept = 0;
	virtual bool prepareDepositMoney(
		TacticalEntityId actor,
		std::uint8_t slot,
		AuthoritativeDepositMoneyCommand& command) const noexcept = 0;
	virtual bool prepareTakeMoney(
		TacticalEntityId actor,
		std::uint8_t sourceSlot,
		std::uint32_t amount,
		AuthoritativeTakeMoneyCommand& command) const noexcept = 0;
	// Into, out of, or across a vehicle in the sector.
	virtual bool prepareVehicle(
		TacticalEntityId actor,
		TacticalEntityId vehicle,
		AuthoritativeVehicleUse use,
		std::uint8_t seat,
		AuthoritativeVehicleCommand& command) const noexcept = 0;
	// Whose body goes where the player clicks: the merc's own, or the vehicle a driver
	// sits in, in a mode it knows. None for a passenger.
	virtual DedicatedCoopMover moverFor(
		TacticalEntityId actor,
		std::uint16_t movementMode) const noexcept = 0;
	// An answer to a flagged mine (`grid`, no item) or to the booby trap on an item
	// within reach; AuthoritativeTrapTouch reaches for one nobody has noticed.
	virtual DedicatedCoopApproach prepareTrapAnswer(
		TacticalEntityId actor,
		std::int32_t grid,
		TacticalWorldItemId item,
		std::uint8_t answer,
		AuthoritativeTrapAnswerCommand& command) const noexcept = 0;
	virtual bool prepareFireAtTile(
		TacticalEntityId actor,
		std::int32_t grid,
		std::int8_t level,
		std::uint8_t aimTime,
		std::uint8_t rounds,
		const std::array<std::int32_t, TacticalMaximumSpreadTiles>& spread,
		std::uint8_t spreadCount,
		AuthoritativeFireAtTileCommand& command) const noexcept = 0;
	virtual bool preparePickupWorldItem(
		TacticalEntityId actor, TacticalWorldItemId item, std::uint16_t destinationSlot,
		std::uint64_t expectedInventoryRevision,
		AuthoritativePickupWorldItemCommand& command) const noexcept = 0;
	virtual bool prepareDropInventoryItem(
		TacticalEntityId actor, std::uint16_t sourceSlot,
		std::uint64_t expectedInventoryRevision,
		AuthoritativeDropInventoryItemCommand& command) const noexcept = 0;
	virtual bool prepareGiveItem(
		TacticalEntityId actor, TacticalEntityId target, std::uint16_t sourceSlot,
		CoopSession::HeldStackPart part, std::uint64_t expectedInventoryRevision,
		AuthoritativeGiveItemCommand& command) const noexcept = 0;
	// Part of a stack, or a stack onto the same item: into a slot of `target`, a
	// free place there (255) or onto the ground (254). A stack the merc puts into
	// an own slot or on the ground has no revision of a target.
	virtual DedicatedCoopItemAnswer prepareMoveStack(
		TacticalEntityId actor, TacticalEntityId target,
		std::uint16_t sourceSlot, std::uint16_t destinationSlot, CoopSession::HeldStackPart part,
		std::uint64_t expectedInventoryRevision, std::uint64_t expectedTargetInventoryRevision,
		AuthoritativeMoveStackCommand& command) const noexcept = 0;
	// The ground items the merc's inventory record lists under these bits.
	virtual DedicatedCoopItemAnswer preparePickupPile(
		TacticalEntityId actor, std::uint64_t chosen, std::uint64_t expectedInventoryRevision,
		AuthoritativePickupPileCommand& command) const noexcept = 0;
	// The first of them with a booby trap that nobody has noticed, for the merc to reach for.
	virtual DedicatedCoopApproach prepareTrapInPile(
		TacticalEntityId actor, std::uint64_t chosen, std::uint64_t expectedInventoryRevision,
		AuthoritativeTrapAnswerCommand& command) const noexcept = 0;
	virtual DedicatedCoopItemAnswer prepareDetachItem(
		TacticalEntityId actor, const CoopSession::DetachItemTacticalIntent& order,
		AuthoritativeDetachItemCommand& command) const noexcept = 0;
	// Walk: stock's click from afar, and `walk` the way beside the robot.
	virtual DedicatedCoopItemAnswer prepareReloadRobot(
		TacticalEntityId actor, const CoopSession::ReloadRobotTacticalIntent& order,
		AuthoritativeReloadRobotCommand& command, MoveToGridCommand& walk) const noexcept = 0;
	virtual DedicatedCoopItemAnswer prepareItemBox(
		TacticalEntityId actor, const CoopSession::ItemBoxTacticalIntent& order,
		AuthoritativeItemBoxCommand& command) const noexcept = 0;
	// Whether stock would find a place for a thing on the ground, or for what a
	// teammate carries. Stock says so when there is none.
	virtual bool hasRoomFor(TacticalEntityId taker, TacticalWorldItemId item) const noexcept = 0;
	virtual bool hasRoomFor(
		TacticalEntityId taker, TacticalEntityId giver, std::uint16_t sourceSlot) const noexcept = 0;
	virtual bool collectControllableActors(
		DedicatedCoopTacticalActorList& actors,
		std::size_t& count) const noexcept = 0;
};

// The only legacy-facing part of the composition. It is read-only and records
// the constructing thread as the JA2 coordinator thread.
class DedicatedCoopTacticalJa2LiveState final
	: public DedicatedCoopTacticalLiveState
{
public:
	explicit DedicatedCoopTacticalJa2LiveState(GameContext& game) noexcept;

	bool onMainThread() const noexcept override;
	bool dedicatedCoopActive() const noexcept override;
	bool campaignPackageActive(
		const std::string& packageId) const noexcept override;
	bool legacyNetworkingActive() const noexcept override;
	bool captureTurn(
		DedicatedCoopTacticalTurnState& state) const noexcept override;
	bool captureActor(
		TacticalEntityId actor,
		DedicatedCoopTacticalActorState& state) const noexcept override;
	bool canBeginMoveToGrid(
		TacticalEntityId actor,
		std::int32_t destinationGrid,
		std::uint16_t movementMode,
		bool reverse,
		bool exitGridPath,
		TacticalMoveFailure* refusal = nullptr) const noexcept override;
	bool packLetsWalk(TacticalEntityId actor) const noexcept override;
	bool prepareAimedFirearmAttack(
		TacticalEntityId actor,
		TacticalEntityId target,
		std::uint8_t aimTime,
		std::uint8_t rounds,
		std::uint8_t bodyPart,
		AimedFirearmAttackCommand& command) const noexcept override;
	DedicatedCoopAttackOutcome captureAttackOutcome(
		std::uint64_t sequence, std::uint64_t world, TacticalEntityId actor) const noexcept override;
	void releaseAttackOutcome(
		std::uint64_t sequence, std::uint64_t world, TacticalEntityId actor) noexcept override;
	void wakeForOrder(TacticalEntityId actor) noexcept override;
	bool prepareReloadWeapon(
		TacticalEntityId actor,
		ReloadWeaponCommand& command) const noexcept override;
	bool prepareBeginFirstAid(
		TacticalEntityId actor, TacticalEntityId target,
		BeginFirstAidCommand& command) const noexcept override;
	bool prepareFirstAidApproach(
		TacticalEntityId actor, TacticalEntityId target,
		MoveToGridCommand& command) const noexcept override;
	DedicatedCoopApproach prepareLootApproach(
		TacticalEntityId actor, std::int32_t lootGrid, std::uint16_t movementMode,
		MoveToGridCommand& command) const noexcept override;
	bool prepareTalk(const CoopSession::PeerIdentity& peer,
		TacticalEntityId actor, TacticalEntityId target,
		SimulationCommand& command) noexcept override;
	CoopSession::CoopTacticalIntentReceiptReason refusedTalkReason(
		TacticalEntityId actor, TacticalEntityId target) const noexcept override;
	bool prepareConverse(const CoopSession::PeerIdentity& peer,
		TacticalEntityId actor, std::uint32_t conversation, std::uint8_t approach,
		std::uint64_t worldGeneration, AuthoritativeConverseCommand& command) const noexcept override;
	bool prepareSwapInventorySlots(
		TacticalEntityId actor, std::uint16_t sourceSlot, std::uint16_t destinationSlot,
		std::uint64_t expectedInventoryRevision,
		SwapInventorySlotsCommand& command) const noexcept override;
	bool prepareTransferInventoryItem(
		TacticalEntityId actor, TacticalEntityId target,
		std::uint16_t sourceSlot, std::uint16_t destinationSlot,
		std::uint64_t expectedInventoryRevision,
		std::uint64_t expectedTargetInventoryRevision,
		TransferInventoryItemCommand& command) const noexcept override;
	bool preparePickupWorldItem(
		TacticalEntityId actor, TacticalWorldItemId item, std::uint16_t destinationSlot,
		std::uint64_t expectedInventoryRevision,
		AuthoritativePickupWorldItemCommand& command) const noexcept override;
	bool prepareDropInventoryItem(
		TacticalEntityId actor, std::uint16_t sourceSlot,
		std::uint64_t expectedInventoryRevision,
		AuthoritativeDropInventoryItemCommand& command) const noexcept override;
	bool prepareGiveItem(
		TacticalEntityId actor, TacticalEntityId target, std::uint16_t sourceSlot,
		CoopSession::HeldStackPart part, std::uint64_t expectedInventoryRevision,
		AuthoritativeGiveItemCommand& command) const noexcept override;
	DedicatedCoopItemAnswer prepareMoveStack(
		TacticalEntityId actor, TacticalEntityId target,
		std::uint16_t sourceSlot, std::uint16_t destinationSlot, CoopSession::HeldStackPart part,
		std::uint64_t expectedInventoryRevision, std::uint64_t expectedTargetInventoryRevision,
		AuthoritativeMoveStackCommand& command) const noexcept override;
	DedicatedCoopItemAnswer preparePickupPile(
		TacticalEntityId actor, std::uint64_t chosen, std::uint64_t expectedInventoryRevision,
		AuthoritativePickupPileCommand& command) const noexcept override;
	DedicatedCoopApproach prepareTrapInPile(
		TacticalEntityId actor, std::uint64_t chosen, std::uint64_t expectedInventoryRevision,
		AuthoritativeTrapAnswerCommand& command) const noexcept override;
	DedicatedCoopItemAnswer prepareDetachItem(
		TacticalEntityId actor, const CoopSession::DetachItemTacticalIntent& order,
		AuthoritativeDetachItemCommand& command) const noexcept override;
	DedicatedCoopItemAnswer prepareReloadRobot(
		TacticalEntityId actor, const CoopSession::ReloadRobotTacticalIntent& order,
		AuthoritativeReloadRobotCommand& command, MoveToGridCommand& walk) const noexcept override;
	DedicatedCoopItemAnswer prepareItemBox(
		TacticalEntityId actor, const CoopSession::ItemBoxTacticalIntent& order,
		AuthoritativeItemBoxCommand& command) const noexcept override;
	bool hasRoomFor(TacticalEntityId taker, TacticalWorldItemId item) const noexcept override;
	bool hasRoomFor(
		TacticalEntityId taker, TacticalEntityId giver, std::uint16_t sourceSlot) const noexcept override;
	bool prepareDoorOpenClose(
		TacticalEntityId actor,
		TacticalWorldObjectId object,
		bool desiredOpen,
		AuthoritativeDoorOpenCloseCommand& command) const noexcept override;
	DedicatedCoopApproach prepareDoorApproach(
		TacticalEntityId actor,
		TacticalWorldObjectId object,
		bool desiredOpen,
		MoveToGridCommand& command) const noexcept override;
	bool prepareDoorAction(
		TacticalEntityId actor,
		TacticalWorldObjectId object,
		std::uint8_t action,
		AuthoritativeDoorActionCommand& command) const noexcept override;
	bool prepareWeaponMode(
		TacticalEntityId actor,
		std::uint8_t expectedWeaponMode,
		AuthoritativeWeaponModeCommand& command) const noexcept override;
	bool prepareScopeMode(
		TacticalEntityId actor,
		std::uint16_t expectedHandItem,
		std::uint8_t expectedSight,
		AuthoritativeScopeModeCommand& command) const noexcept override;
	bool prepareThrow(
		TacticalEntityId actor,
		std::int32_t targetGrid,
		std::int8_t targetLevel,
		AuthoritativeThrowCommand& command,
		DedicatedCoopThrowRefusal& refusal) const noexcept override;
	bool prepareAttachItem(
		TacticalEntityId actor,
		std::uint8_t sourceSlot,
		std::uint8_t targetSlot,
		std::uint8_t object,
		AuthoritativeAttachItemCommand& command) const noexcept override;
	DedicatedCoopStanceAnswer answerStance(
		TacticalEntityId actor,
		std::uint8_t stance) const noexcept override;
	bool prepareStealth(
		TacticalEntityId actor,
		bool expectedStealth,
		AuthoritativeStealthCommand& command) const noexcept override;
	bool prepareTraverse(
		TacticalEntityId actor,
		bool window,
		AuthoritativeTraverseCommand& command) const noexcept override;
	bool prepareMeleeAttack(
		TacticalEntityId actor,
		TacticalEntityId target,
		bool aimed,
		std::uint8_t bodyPart,
		AuthoritativeMeleeAttackCommand& command) const noexcept override;
	DedicatedCoopHandItemAnswer prepareUseHandItem(
		TacticalEntityId actor,
		std::int32_t grid,
		std::int8_t level,
		std::uint16_t expectedHandItem,
		HandItemQuestion question,
		std::uint8_t answer,
		AuthoritativeUseHandItemCommand& use,
		MoveToGridCommand& walk,
		HandItemQuestion& asked) const noexcept override;
	bool prepareUseItem(
		TacticalEntityId actor,
		std::uint8_t slot,
		AuthoritativeUseItemCommand& command) const noexcept override;
	bool prepareFireAtTile(
		TacticalEntityId actor,
		std::int32_t grid,
		std::int8_t level,
		std::uint8_t aimTime,
		std::uint8_t rounds,
		const std::array<std::int32_t, TacticalMaximumSpreadTiles>& spread,
		std::uint8_t spreadCount,
		AuthoritativeFireAtTileCommand& command) const noexcept override;
	bool prepareUnloadGun(
		TacticalEntityId actor,
		std::uint8_t slot,
		AuthoritativeUnloadGunCommand& command) const noexcept override;
	bool prepareDepositMoney(
		TacticalEntityId actor,
		std::uint8_t slot,
		AuthoritativeDepositMoneyCommand& command) const noexcept override;
	bool prepareTakeMoney(
		TacticalEntityId actor,
		std::uint8_t sourceSlot,
		std::uint32_t amount,
		AuthoritativeTakeMoneyCommand& command) const noexcept override;
	bool prepareVehicle(
		TacticalEntityId actor,
		TacticalEntityId vehicle,
		AuthoritativeVehicleUse use,
		std::uint8_t seat,
		AuthoritativeVehicleCommand& command) const noexcept override;
	DedicatedCoopMover moverFor(
		TacticalEntityId actor,
		std::uint16_t movementMode) const noexcept override;
	DedicatedCoopApproach prepareTrapAnswer(
		TacticalEntityId actor,
		std::int32_t grid,
		TacticalWorldItemId item,
		std::uint8_t answer,
		AuthoritativeTrapAnswerCommand& command) const noexcept override;
	bool collectControllableActors(
		DedicatedCoopTacticalActorList& actors,
		std::size_t& count) const noexcept override;

	// Read native carried contents only on the committed-frame coordinator thread.
	const Ja2CoopInventoryAuthority& inventoryAuthority() const noexcept { return inventoryAuthority_; }
	bool captureInventory(TacticalEntityId actor, std::uint64_t worldGeneration,
		CoopSession::CoopOwnerInventorySnapshot& inventory) const noexcept;

private:
	bool inventoryAsSeen(TacticalEntityId actor, std::uint64_t expectedRevision,
		CoopSession::CoopOwnerInventorySnapshot& current) const noexcept;
	mutable Ja2CoopInventoryAuthority inventoryAuthority_;
	GameContext* game_ = nullptr;
	std::thread::id mainThread_;
};

// Main-thread bridge from authenticated co-op intent to the existing bounded
// package command inbox, and from its runtime result topic back to wire-level
// co-op receipts. It never observes a peer-claimed identity.
class DedicatedCoopTacticalHost final
	: public CoopSession::TacticalIntentExecutionSink,
	  public RuntimeMessageSink
{
public:
	explicit DedicatedCoopTacticalHost(
		DedicatedCoopTacticalLiveState& liveState,
		TacticalCommandService& commands,
		DedicatedCoopTacticalReceiptSink& receipts,
		std::string campaignPackageId,
		std::size_t maximumCorrelations =
			MaximumDedicatedCoopTacticalCorrelations) noexcept;

	DedicatedCoopTacticalHost(const DedicatedCoopTacticalHost&) = delete;
	DedicatedCoopTacticalHost& operator=(
		const DedicatedCoopTacticalHost&) = delete;

	CoopSession::TacticalIntentExecutionDisposition execute(
		const CoopSession::AuthorizedTacticalIntent& intent) noexcept override;
	// FullEngineCoopIngress queries this before authorization consumes the
	// admission-epoch command identifier. It is intentionally read-only.
	bool ready() const noexcept override;
	// Runtime-result delivery only retains the terminal obligation. The
	// coordinator publishes it with flushPendingReceipts() after the resulting
	// authoritative world revision has crossed the observer boundary.
	void receiveMessage(const RuntimeMessage& message) noexcept override;

	// Retry receipts retained after bounded outbound backpressure. This performs
	// no work off the constructing/main thread.
	std::size_t flushPendingReceipts() noexcept;
	// Convert every still-correlated request into a terminal session-ended
	// receipt. The coordinator must first drain/cancel the underlying command
	// service; this bridge deliberately has no host-only inbox mutation API.
	// False means outbound backpressure retained one or more receipts for a later
	// flush/endWorld retry.
	bool endWorld() noexcept;

	// Server-originated (System) interrupt pass for one eligible merc whose
	// owner is offline or idle, against the live interrupt grant. No peer receipt: the
	// result is uncorrelated. False when no live grant/context allows it.
	bool passInterruptForAbsentOwner(TacticalEntityId actor) noexcept;

	// Server-originated (System) end of the players' turn when no merc of either
	// player can act: every order names a merc who can, End Turn too. False when
	// it is not a players' turn that could be ended now.
	bool endTurnForNobody() noexcept;

	// One merc of a group order (Ja2/DedicatedCoopSquadOrders.cpp): the checks and
	// the command of the merc's own order, without a receipt, because the group's
	// one answer names whoever does not go. None = the merc does it.
	CoopSession::CoopTacticalIntentReceiptReason orderOneOfMany(const CoopSession::PeerIdentity& player,
		TacticalEntityId actor, const CoopSession::TacticalIntentPayload& payload) noexcept;

	// Goes up with every order a player gives that merc alone.
	std::uint32_t ownOrders(TacticalEntityId actor) const noexcept
	{
		return ownOrders_[actor.slot % ownOrders_.size()];
	}

	// Deterministic assignment input for the server coordinator. Failure leaves
	// both caller outputs unchanged.
	bool collectControllableActors(
		DedicatedCoopTacticalActorList& actors,
		std::size_t& count) noexcept;

	std::size_t correlationCount() const noexcept
	{
		return correlationCount_;
	}
	std::size_t pendingImmediateReceiptCount() const noexcept
	{
		return immediateReceiptCount_;
	}
	const std::string& campaignPackageId() const noexcept
	{
		return campaignPackageId_;
	}

private:
	struct Correlation
	{
		bool occupied = false;
		std::uint64_t requestId = 0;
		CoopSession::PeerIdentity peerIdentity{};
		std::uint64_t commandId = 0;
		std::uint64_t nextExpectedCommandId = 0;
		CoopSession::CoopTacticalStateIdentity state;
		bool immediateReceiptPending = false;
		bool queuedReceiptPending = false;
		bool terminalReceiptPending = false;
		bool nativeAttack = false;
		bool nativeAttackTerminal = false;
		TacticalEntityId actor{};
		CoopSession::CoopTacticalIntentReceipt terminalReceipt;
	};

	class OperationGuard
	{
	public:
		explicit OperationGuard(bool& active) noexcept : active_(active)
		{
			active_ = true;
		}
		~OperationGuard() { active_ = false; }
		OperationGuard(const OperationGuard&) = delete;
		OperationGuard& operator=(const OperationGuard&) = delete;
	private:
		bool& active_;
	};

	CoopSession::CoopTacticalStateIdentity stateFor(
		const CoopSession::AuthorizedTacticalIntent& intent) const noexcept;
	CoopSession::CoopTacticalIntentReceipt receiptFor(
		const CoopSession::AuthorizedTacticalIntent& intent,
		CoopSession::CoopTacticalIntentReceiptStatus status,
		CoopSession::CoopTacticalIntentReceiptReason reason) const noexcept;
	CoopSession::TacticalIntentExecutionDisposition reject(
		const CoopSession::AuthorizedTacticalIntent& intent,
		CoopSession::CoopTacticalIntentReceiptReason reason,
		Correlation& obligation) noexcept;
	bool tryPublish(
		const CoopSession::CoopTacticalIntentReceipt& receipt) noexcept;
	bool hasPendingOutboundReceipt() const noexcept;
	std::size_t flushPendingReceiptsInternal() noexcept;
	Correlation* emptyCorrelation() noexcept;
	Correlation* findCorrelation(std::uint64_t requestId) noexcept;
	void releaseCorrelation(Correlation& correlation) noexcept;
	bool validateContextAndActor(
		const CoopSession::AuthorizedTacticalIntent& intent,
		DedicatedCoopTacticalTurnState& turn,
		CoopSession::CoopTacticalIntentReceiptReason& reason) const noexcept;
	bool translate(
		const CoopSession::AuthorizedTacticalIntent& intent,
		const DedicatedCoopTacticalTurnState& turn,
		SimulationCommand& command,
		CoopSession::CoopTacticalIntentReceiptReason& reason) const noexcept;
	bool mapTerminalResult(
		const TacticalCommandResult& result,
		const Correlation& correlation,
		CoopSession::CoopTacticalIntentReceipt& receipt) const noexcept;

	DedicatedCoopTacticalLiveState* liveState_ = nullptr;
	TacticalCommandService* commands_ = nullptr;
	DedicatedCoopTacticalReceiptSink* receipts_ = nullptr;
	std::string campaignPackageId_;
	std::size_t maximumCorrelations_ = 0;
	std::array<Correlation,
		MaximumDedicatedCoopTacticalCorrelations> correlations_{};
	std::size_t obligationCount_ = 0;
	std::size_t correlationCount_ = 0;
	std::size_t immediateReceiptCount_ = 0;
	std::array<std::uint32_t, MaximumDedicatedCoopTacticalCorrelations> ownOrders_{};
	bool operationActive_ = false;
};

#endif
