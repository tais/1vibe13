#ifndef TACTICAL_SIMULATION_COMMANDS_H
#define TACTICAL_SIMULATION_COMMANDS_H

#include <array>
#include <cstddef>
#include <cstdint>

#include <Engine/Adapters/JA2/SimulationCommand.h>
#include <Engine/Adapters/JA2/SimulationCommandExecutor.h>
#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>
#include <Engine/Core/CommandProcessor.h>

class GameContext;

// Installs the application-owned completion observer used by every execution
// entry point, including synchronous compatibility dispatch. Binding the same
// sink again is harmless; replacing a live binding is rejected. The sink must
// outlive all command execution.
bool BindSimulationCommandExecutionSink(
	SimulationCommandExecutionSink& sink) noexcept;

// Composition-time binding of the live JA2 compatibility executor. Runtime
// ownership prevents command drains from selecting a different world adapter.
bool BindJa2SimulationCommandExecutor(GameContext& game) noexcept;

enum class SimulationCommandDomainError
{
	None,
	ValuelessCommand,
	InvalidSource,
	InvalidEventPolicy,
	InvalidTeam,
	InvalidActor,
	InvalidStance,
	InvalidTargetGrid,
	InvalidTargetLevel,
	InvalidTargetCubeLevel,
	InvalidAimTime,
	InvalidActorGrid,
	InvalidActorLevel,
	InvalidReportedGrid,
	InvalidReplicatedPath,
	InvalidReplicatedPosition,
	InvalidAttackingHand,
	InvalidAttackingWeapon,
	InvalidDestinationGrid,
	InvalidMovementMode,
	InvalidMoveOrigin,
	InvalidPendingActionPolicy,
	InvalidDirection,
	InvalidTraversalKind,
	InvalidTraversalOrigin,
	InvalidTraversalContinuation,
	InvalidTraversalPrecondition,
	InvalidObjectGrid,
	InvalidWorldObjectOperation,
	InvalidWorldObjectOrigin,
	InvalidWorldObjectContinuation,
	InvalidWorldObjectPrecondition,
	InvalidTargetActor,
	InvalidVehicleSeat,
	InvalidWorldItem,
	InvalidWorldItemRenderHeight,
	InvalidWorldItemPickupKind,
	InvalidBulkReloadMode,
	InvalidBulkReloadSquad,
	InvalidBulkReloadRoster,
	InvalidInterruptPrecondition,
	InvalidFirstAidPrecondition,
	InvalidInventorySwapPrecondition,
	InvalidInventoryTransferPrecondition,
	InvalidAuthoritativePickupPrecondition,
	InvalidWeaponConfigurationResult,
	InvalidWeaponConfigurationCause,
	InvalidWeaponConfigurationPostApplyPolicy,
	InvalidWeaponConfigurationContinuation,
	InvalidAuthoritativeDropPrecondition,
	InvalidConversationPrecondition,
	InvalidGivePrecondition
};

// Complete value-domain validation shared by package admission and every
// execution entry point. Live actor/context checks remain executor policy.
SimulationCommandDomainError ValidateSimulationCommandDomain(
	const SimulationCommand& command) noexcept;

// Main-thread server seam for one exact hostile target. Success captures the
// current target position and hand item into a NetworkPeer command; failure
// leaves output unchanged. The executor repeats every live precondition.
// `rounds` are those of full auto: 0 lets the server choose as stock's cursor
// does, and the command then names the number. `bodyPart` is stock's AIM_SHOT code.
bool PrepareAimedFirearmAttackCommand(
	TacticalEntityId actor,
	TacticalEntityId target,
	std::uint8_t aimTime,
	AimedFirearmAttackCommand& output,
	std::uint8_t rounds = 0,
	std::uint8_t bodyPart = 0) noexcept;

// The numbers stock's targeting cursor shows for an aimed shot (10.8),
// computed on the server without firing. The shot's own checks
// (PrepareAimedFirearmAttackCommand) decide whether it can be fired now; the
// cost is CalcTotalAPsToAttack as those checks compute it, the chance is
// stock's readout (CalcChanceToHitGun with the used weapon and the target's
// level, restored afterwards, approximated when INACCURATE_CTH_READOUT is on).
// Runs inside a private random stream (ScopedReconstructionRandom's fixed-seed
// stream), so it never moves the campaign's. False for malformed input; true with
// computed == false when there is no live shooter, target or gun.
// Stock's move cursor cost (10.10): the action points a move of this merc to
// the tile in this movement mode would cost (PlotPath inside a probe scope that
// restores every path global it borrows), and whether he could pay them now.
// Nothing changes; computed is false when no path exists.
struct TacticalMovePreview
{
	bool computed = false;
	bool possible = false;
	std::int16_t actionPointCost = 0;
	std::int16_t actionPointsAvailable = 0;
};
bool PreviewTacticalMove(TacticalEntityId actor, std::int32_t destination, std::uint16_t movementMode,
	TacticalMovePreview& output) noexcept;

// Stock's locked-door menu (Interface.cpp, InitDoorOpenMenu; 11.22): which of
// its actions the merc can try now (DoorMenuActionAvailable: keys, kits,
// points), bit (code - HANDLE_DOOR_EXAMINE) for each HANDLE_DOOR_* code from
// EXAMINE to CROWBAR. Nothing changes; computed is false without a live merc.
struct TacticalDoorMenuPreview
{
	bool computed = false;
	std::uint8_t available = 0;
	std::int16_t actionPointsAvailable = 0;
};
bool PreviewTacticalDoorMenu(TacticalEntityId actor, std::int32_t doorGrid,
	TacticalDoorMenuPreview& output) noexcept;

// Stock's first-aid click refusals, in stock's order (slice 10): first
// UIMouseOnValidAttackLocation's medkit branch, then HandleItem's. The
// numbers are the co-op wire's (CoopTacticalFirstAidRefusal).
enum class TacticalFirstAidRefusal : std::uint8_t
{
	None = 0,
	CannotTreat = 1,    // the patient is a vehicle or the robot, or the medic cannot kneel there (water)
	NoMedicalSkill = 2, // the medic has no medical skill
	NeedsRest = 3,      // not bleeding, below full life
	NoNeed = 4,         // not bleeding, at full life
	NoWay = 5,          // no action tile beside the patient
	TooFewPoints = 6    // turn-based: the begin and the walk cost more than the medic has
};

// Stock's first-aid cursor and click (slice 10): whether stock's action tile
// beside the patient exists (`priced`), the cursor's number there (the begin,
// the walk and the turn to the patient, as DrawUIMovementPath adds them for
// MOVEUI_TARGET_MERCSFORAID), and the refusal the click meets first. The
// patient may be the medic itself. Nothing changes. computed is false without
// a live pair on the player team on one level, and for what only the
// authority refuses (a medic body or kit first aid can't use, a patient on
// duty or riding, a surgery stock would ask about, which co-op doesn't offer):
// the client then sends the click and the authority says no.
struct TacticalFirstAidPreview
{
	bool computed = false;
	bool priced = false;
	TacticalFirstAidRefusal refusal = TacticalFirstAidRefusal::None;
	std::int16_t actionPointCost = 0;
	std::int16_t actionPointsAvailable = 0;
};
bool PreviewTacticalFirstAid(TacticalEntityId medic, TacticalEntityId patient,
	TacticalFirstAidPreview& output) noexcept;
// Stock's refusal of the click itself, for any patient; `surgery`: it asks about one instead.
// CannotTreat when one of the two is not there.
TacticalFirstAidRefusal TacticalFirstAidClickRefusal(TacticalEntityId medic, TacticalEntityId patient,
	bool& surgery) noexcept;

// Stock's cursor for the item in hand over a tile (UseHandItem): whether there
// is anything to use it on, and the points the walk and the use take.
struct TacticalHandItemPreview
{
	bool computed = false;
	bool useful = false;
	std::int16_t actionPointCost = 0;
	std::int16_t actionPointsAvailable = 0;
};
bool PreviewTacticalHandItem(TacticalEntityId actor, std::int32_t grid, std::int8_t level,
	TacticalHandItemPreview& output) noexcept;

inline constexpr std::size_t TacticalMaximumShotChances = 10;
struct AimedFirearmAttackPreview
{
	bool computed = false;
	bool possible = false;
	std::int16_t actionPointCost = 0;
	std::int16_t actionPointsAvailable = 0;
	std::uint8_t chanceToHit = 0;
	std::uint8_t maximumAim = 0;
	// The aim these numbers are for.
	std::uint8_t aim = 0;
	// The rounds these numbers are for: in full auto as many of the wanted ones
	// as can be paid, in a burst what the gun fires, else 1.
	std::uint8_t rounds = 0;
	// Full auto: the count after one step of the cursor up (and whether that is
	// its last step, which stock shows in orange) and down, and what is loaded.
	std::uint8_t moreRounds = 0;
	bool moreIsLast = false;
	std::uint8_t fewerRounds = 0;
	std::uint8_t loadedRounds = 0;
	// The chance bars stock's cursor draws: one, or one for each round of a
	// burst, or the first and the last round of full auto (USE_NEW_BURST-AUTO_
	// TARGETING_CURSORS; full auto has none without it).
	std::uint8_t chanceCount = 0;
	std::array<std::uint8_t, TacticalMaximumShotChances> chances{};
};
// What else the cursor holds: the rounds wanted in full auto (0: stock's own
// first count), the aimed body part, and for a shot without a target the tile.
struct TacticalShotDetails
{
	std::uint8_t rounds = 0;
	std::uint8_t bodyPart = 0;
	std::int32_t tile = -1;
	std::int8_t level = 0;
};
// As aimTime: the highest aim the merc can pay, with which stock's cursor starts a shot.
inline constexpr std::uint8_t TacticalHighestPayableAim = 0xFF;
bool PreviewAimedFirearmAttack(
	TacticalEntityId actor,
	TacticalEntityId target,
	std::uint8_t aimTime,
	AimedFirearmAttackPreview& output,
	const TacticalShotDetails& details = {}) noexcept;
// The same for a blade or a fist: stock's melee cursor shows the points of the
// walk and the blow, aimed or not, and no chance. computed is false for a gun.
bool PreviewMeleeAttack(
	TacticalEntityId actor,
	TacticalEntityId target,
	bool aimed,
	std::uint8_t bodyPart,
	AimedFirearmAttackPreview& output) noexcept;

// Main-thread server seam for the native selected-actor reload action. The
// client chooses neither an inventory slot nor ammunition: JA2 resolves both
// under the same live checks at preparation and retained-command execution.
bool PrepareReloadWeaponCommand(
	TacticalEntityId actor,
	ReloadWeaponCommand& output) noexcept;

// Adjacent teammate only: captures exact identities, poses, and equipped kit.
// The native aid animation owns startup AP; this bridge only preflights it.
bool PrepareBeginFirstAidCommand(
	TacticalEntityId actor,
	TacticalEntityId target,
	BeginFirstAidCommand& output) noexcept;

// Complete ordinary stacks only; all slot, pose, AP and object proofs are
// prepared by the server and repeated by the one retained native command.
bool PrepareSwapInventorySlotsCommand(
	TacticalEntityId actor,
	std::uint8_t sourceSlot,
	std::uint8_t destinationSlot,
	SwapInventorySlotsCommand& output) noexcept;

bool PrepareTransferInventoryItemCommand(
	TacticalEntityId actor, TacticalEntityId target,
	std::uint8_t sourceSlot, std::uint8_t destinationSlot,
	TransferInventoryItemCommand& output) noexcept;

struct TacticalCoopGroundItemCandidate
{
	TacticalWorldItemId item;
	std::int32_t grid = -1;
	std::int8_t level = -1;
	std::uint64_t objectStateFingerprint = 0;
	// Somebody of the team has noticed the booby trap on it. One nobody has
	// noticed is for the server's log at most, never for a client.
	bool knownTrapped = false;
};

// Read-only projection of one exact visible, neutral, ordinary ground item on
// this actor's tile. Deliberately independent of AP/idle/turn admission gates.
// Failure leaves output unchanged; no UI, item discovery, or identity repair.
bool CaptureCoopPickupGroundItem(TacticalEntityId actor, TacticalWorldItemId item,
	TacticalCoopGroundItemCandidate& output) noexcept;

// What the team sees in the open container on this ground tile.
TacticalContainerContents CaptureCoopContainerContents(std::int32_t grid) noexcept;

constexpr std::int32_t TacticalCoopNearbyLootRadius = 12;

// Persistent, already-discovered loot within a same-floor Chebyshev radius.
// This is presentation only: no discovery, LOS, AP/idle or pickup admission.
// The retained pickup path still requires the actor's exact tile.
bool CaptureCoopNearbyLootItem(TacticalEntityId actor, TacticalWorldItemId item,
	TacticalCoopGroundItemCandidate& output) noexcept;

bool PrepareAuthoritativePickupWorldItemCommand(TacticalEntityId actor,
	TacticalWorldItemId item, std::uint8_t destinationSlot,
	AuthoritativePickupWorldItemCommand& output) noexcept;

// Ordinary whole pocket stack onto this actor's exact empty, safe ground tile.
// The retained command repeats source/pose/AP proofs and commits one native
// item insertion; no asynchronous drop animation or client inventory mutation.
// A stock throw of an idle co-op merc's hand grenade or thrown item at a tile.
// `refusal` says why there is none.
bool PrepareAuthoritativeThrowCommand(TacticalEntityId actor, std::int32_t targetGrid, std::int8_t targetLevel,
	AuthoritativeThrowCommand& output, DedicatedCoopThrowRefusal* refusal = nullptr) noexcept;
// The stock unload of a loaded gun in a slot of a settled co-op merc.
bool PrepareAuthoritativeUnloadGunCommand(TacticalEntityId actor, std::uint8_t slot,
	AuthoritativeUnloadGunCommand& output) noexcept;
// The money in a slot of a settled co-op merc, paid into the players' account.
bool PrepareAuthoritativeDepositMoneyCommand(TacticalEntityId actor, std::uint8_t slot,
	AuthoritativeDepositMoneyCommand& output) noexcept;
// An amount from the players' account (AuthoritativeMoneyAccount), or off the
// money in a slot of a settled co-op merc, into the first free place it fits.
bool PrepareAuthoritativeTakeMoneyCommand(TacticalEntityId actor, std::uint8_t sourceSlot, std::uint32_t amount,
	AuthoritativeTakeMoneyCommand& output) noexcept;
// A co-op merc into, out of, or across a vehicle in the sector.
bool PrepareAuthoritativeVehicleCommand(TacticalEntityId actor, TacticalEntityId vehicle, AuthoritativeVehicleUse use,
	std::uint8_t seat, AuthoritativeVehicleCommand& output) noexcept;
// Whose body goes where this merc is sent, in a movement mode it knows: stock's click
// moves the vehicle of whoever drives. False for a passenger, or where vehicles stay put.
bool TacticalMoverFor(TacticalEntityId actor, TacticalEntityId& body, std::uint16_t& movementMode) noexcept;
// A settled co-op merc's answer to the mine under the blue flag on `grid` (no
// item), or to the booby trap on an exact item within reach: AuthoritativeTrapDisarm
// for a noticed one, AuthoritativeTrapTouch while nobody has noticed it.
DedicatedCoopApproach PrepareAuthoritativeTrapAnswerCommand(TacticalEntityId actor, std::int32_t grid,
	TacticalWorldItemId item, std::uint8_t answer, AuthoritativeTrapAnswerCommand& output) noexcept;
// The stock shot of an idle co-op merc's hand gun at a tile, with an aim level
// and, in full auto, a number of rounds (0: as stock's cursor chooses). A burst
// or full auto can be spread over up to `spreadCount` tiles.
bool PrepareAuthoritativeFireAtTileCommand(TacticalEntityId actor, std::int32_t grid, std::int8_t level,
	std::uint8_t aimTime, AuthoritativeFireAtTileCommand& output, std::uint8_t rounds = 0,
	const std::array<std::int32_t, TacticalMaximumSpreadTiles>& spread = {}, std::uint8_t spreadCount = 0) noexcept;
// The stock use of a consumable on a settled co-op merc itself, from a slot.
bool PrepareAuthoritativeUseItemCommand(TacticalEntityId actor, std::uint8_t slot,
	AuthoritativeUseItemCommand& output) noexcept;
// A stock knife stab or punch of a settled co-op merc at an adjacent hostile,
// aimed (stock's one aim level) or not, at a body part.
bool PrepareAuthoritativeMeleeAttackCommand(TacticalEntityId actor, TacticalEntityId target,
	AuthoritativeMeleeAttackCommand& output, bool aimed = false, std::uint8_t bodyPart = 0) noexcept;
// The stock J / Shift+J (climb or jump; `window` for a window) of a settled
// co-op merc from where it stands now.
bool PrepareAuthoritativeTraverseCommand(TacticalEntityId actor, bool window,
	AuthoritativeTraverseCommand& output) noexcept;
// The stock stealth toggle of a co-op merc whose current flag the owner saw.
// Whether a player's merc may take the stance now, and if not, why.
DedicatedCoopStanceAnswer AnswerDedicatedCoopStance(TacticalEntityId actor, std::uint8_t stance) noexcept;

bool PrepareAuthoritativeStealthCommand(TacticalEntityId actor, bool expectedStealth,
	AuthoritativeStealthCommand& output) noexcept;
// The stock attach of one ordinary object of an idle co-op merc onto another.
bool PrepareAuthoritativeAttachItemCommand(TacticalEntityId actor, std::uint8_t sourceSlot, std::uint8_t targetSlot,
	AuthoritativeAttachItemCommand& output, std::uint8_t object = AnyStackObject) noexcept;
// Stock's item cursor over a slot of the merc or of a teammate, over a teammate
// (AuthoritativeStackFreePlace) or the ground (AuthoritativeStackGround), with a
// part of a stack or a stack for the same item.
DedicatedCoopItemAnswer PrepareAuthoritativeMoveStackCommand(TacticalEntityId actor, TacticalEntityId target,
	std::uint8_t sourceSlot, std::uint8_t destinationSlot, std::uint8_t count, std::uint8_t object,
	AuthoritativeMoveStackCommand& output) noexcept;
// Stock's pickup list with these things on one tile chosen.
DedicatedCoopItemAnswer PrepareAuthoritativePickupPileCommand(TacticalEntityId actor,
	const TacticalWorldItemId* items, std::size_t count, AuthoritativePickupPileCommand& output) noexcept;
// One attachment off an object the merc carries, into this empty slot or (255)
// the first free place.
DedicatedCoopItemAnswer PrepareAuthoritativeDetachItemCommand(TacticalEntityId actor, std::uint8_t slot,
	std::uint8_t object, std::uint8_t attachment, std::uint16_t item, std::uint8_t destinationSlot,
	AuthoritativeDetachItemCommand& output) noexcept;
// A click in stock's item description box or on the key ring, as the player saw the item.
DedicatedCoopItemAnswer PrepareAuthoritativeItemBoxCommand(TacticalEntityId actor, const ItemBoxOrder& order,
	AuthoritativeItemBoxCommand& output) noexcept;
// One magazine of the merc's into the gun of the robot beside them. From afar the
// answer is Walk and `walk` the way to stock's tile beside the robot, when the
// points do for the walk and the loading together; the client asks once more there.
DedicatedCoopItemAnswer PrepareAuthoritativeReloadRobotCommand(TacticalEntityId actor, TacticalEntityId robot,
	std::uint8_t sourceSlot, std::uint8_t object, AuthoritativeReloadRobotCommand& output,
	MoveToGridCommand& walk) noexcept;
// Whether the merc has a place for a thing on the ground, or for what a teammate
// carries in a slot. True when that cannot be told: the order itself decides.
bool CoopMercHasRoomFor(TacticalEntityId actor, TacticalWorldItemId item) noexcept;
bool CoopMercHasRoomFor(TacticalEntityId taker, TacticalEntityId giver, std::uint8_t sourceSlot) noexcept;
// The stock weapon-mode cycle for an idle co-op merc whose mode is still the
// one its owner saw.
bool PrepareAuthoritativeWeaponModeCommand(TacticalEntityId actor, std::uint8_t expectedWeaponMode,
	AuthoritativeWeaponModeCommand& output) noexcept;
// Stock's scope mode key for an idle co-op merc whose gun and sight are still
// the ones its owner saw.
bool PrepareAuthoritativeScopeModeCommand(TacticalEntityId actor, std::uint16_t expectedHandItem,
	std::uint8_t expectedSight, AuthoritativeScopeModeCommand& output) noexcept;
// A stock door-menu choice (HANDLE_DOOR_* code) on an exact adjacent locked
// closed door, with the stock button's availability proven against live state.
bool PrepareAuthoritativeDoorActionCommand(TacticalEntityId actor, TacticalWorldObjectId object,
	std::uint8_t handleCode, AuthoritativeDoorActionCommand& output) noexcept;
bool PrepareAuthoritativeGiveItemCommand(TacticalEntityId actor, TacticalEntityId target,
	std::uint8_t sourceSlot, AuthoritativeGiveItemCommand& output, std::uint8_t count = 0,
	std::uint8_t object = AnyStackObject) noexcept;
bool PrepareAuthoritativeDropInventoryItemCommand(TacticalEntityId actor,
	std::uint8_t sourceSlot, AuthoritativeDropInventoryItemCommand& output) noexcept;

// Read-only supported-object fingerprint, independent of turn/idle/AP gates.
// Zero means unsupported; this is a stale-state proof, not an item identity.
std::uint64_t CaptureInventorySwapObjectState(
	TacticalEntityId actor, std::uint8_t slot) noexcept;

// Main-thread server seam for an exact currently projected door. The public
// identity is combined with private live fingerprints/costs; both preparation
// and retained execution repeat the complete native eligibility predicate.
bool PrepareAuthoritativeDoorOpenCloseCommand(
	TacticalEntityId actor,
	TacticalWorldObjectId object,
	bool desiredOpen,
	AuthoritativeDoorOpenCloseCommand& output) noexcept;

// Stock's click from afar on a door or a crate (Handle UI.cpp, 11.9): a walk in
// the merc's movement mode to its action tile, when it is not yet as wanted and
// the merc does not stand at it. As in stock, the points must do for the walk
// and the opening together. Only the walk; the open or close is asked for again
// on arrival, through the door seam above.
DedicatedCoopApproach PrepareDedicatedCoopDoorApproach(
	TacticalEntityId actor,
	TacticalWorldObjectId object,
	bool desiredOpen,
	MoveToGridCommand& output) noexcept;

// Stock's first-aid click from afar (HandleItem's medkit branch, slice 10): a
// walk in the medic's movement mode to stock's action tile beside the
// patient, for a pair the begin would admit and a medic with a kit in hand,
// when the begin and the walk are affordable together. Only the walk; the
// begin is asked for again on arrival, through the first-aid seam above.
bool PrepareDedicatedCoopFirstAidApproach(
	TacticalEntityId actor,
	TacticalEntityId target,
	MoveToGridCommand& output) noexcept;

// Stock's click on loot a merc cannot stand on (a table, an open crate, a tile
// with somebody on it): the walk to stock's action tile beside it, when the
// merc could take something there and can pay for the walk and the pickup
// together. Only the walk; the client asks for the item once the merc is there.
DedicatedCoopApproach PrepareDedicatedCoopLootApproach(
	TacticalEntityId actor,
	std::int32_t lootGrid,
	std::uint16_t movementMode,
	MoveToGridCommand& output) noexcept;

// Stock's click with the item in hand on a tile or on whoever stands there
// (HandleItem, by the plan in HandItemUse.h). Use fills `use`, Walk fills
// `walk` (the way to stock's action tile; the click comes again on arrival),
// Asks fills `asked`: the answer sent along was not to that question.
DedicatedCoopHandItemAnswer PrepareDedicatedCoopUseHandItem(
	TacticalEntityId actor,
	std::int32_t grid,
	std::int8_t level,
	std::uint16_t expectedHandItem,
	HandItemQuestion question,
	std::uint8_t answer,
	AuthoritativeUseHandItemCommand& use,
	MoveToGridCommand& walk,
	HandItemQuestion& asked) noexcept;

enum class SimulationCommandDispatchStatus
{
	Applied,
	Discarded,
	InvalidActor,
	InvalidDomain,
	AuthoritativeBackpressure,
	FrameBudgetExhausted,
	SequenceExhausted,
	SubmissionFailure,
	RetryDeferred,
	QueueChanged
};

struct SimulationCommandDispatchResult
{
	SimulationCommandDispatchStatus status =
		SimulationCommandDispatchStatus::SubmissionFailure;
	std::uint64_t tick = 0;
	std::uint64_t sequence = 0;
	bool submitted = false;

	explicit operator bool() const
	{
		return status == SimulationCommandDispatchStatus::Applied;
	}

	bool processed() const
	{
		return status == SimulationCommandDispatchStatus::Applied ||
			status == SimulationCommandDispatchStatus::Discarded;
	}

	// Applied commands and retained commands both represent accepted ingress.
	// A retained command may finish at the next safe frame; a processed discard
	// is deliberately not accepted.
	bool accepted() const
	{
		return status == SimulationCommandDispatchStatus::Applied ||
			(submitted && !processed());
	}
};

// Starts the one bounded authoritative budget shared by synchronous player
// commands and the end-of-frame package drain. The composition root calls this
// once before each application frame.
void BeginSimulationCommandFrameBudget(
	std::uint64_t frameSequence, std::size_t maximumCommands) noexcept;
std::size_t RemainingSimulationCommandFrameBudget(
	std::size_t requestedMaximum) noexcept;
void ConsumeSimulationCommandFrameBudget(std::size_t commands) noexcept;

// Submit at the completed simulation-tick boundary and synchronously execute
// only that sequence. Existing authoritative backlog and an exhausted frame
// budget are reported without mutating the queue.
SimulationCommandDispatchResult TryDispatchSimulationCommandNow(
	SimulationCommand command) noexcept;

// Reliable network ingress first attempts the established synchronous boundary.
// If an earlier authoritative producer or the per-frame budget prevents
// immediate execution, the validated packet is retained in sequence for the
// safe-frame drain rather than being silently dropped.
SimulationCommandDispatchResult TryDispatchNetworkSimulationCommand(
	SimulationCommand command) noexcept;

SimulationCommandDispatchResult TryDispatchNetworkChangeStanceCommand(
	TacticalEntityId actor, std::uint8_t stance) noexcept;

SimulationCommandDispatchResult TryDispatchNetworkSetFacingCommand(
	TacticalEntityId actor, std::uint8_t direction) noexcept;

SimulationCommandDispatchResult TryDispatchNetworkActorPathCommand(
	TacticalEntityId actor,
	std::int32_t reportedGrid,
	std::int32_t destinationGrid,
	std::uint16_t movementState,
	std::uint16_t currentPathIndex,
	const std::uint16_t* path,
	std::uint16_t pathSize) noexcept;

SimulationCommandDispatchResult TryDispatchNetworkActorFireCommand(
	TacticalEntityId actor,
	std::int32_t targetGrid,
	std::int8_t targetLevel,
	std::int8_t targetCubeLevel,
	std::uint32_t attackingWeapon) noexcept;

SimulationCommandDispatchResult TryDispatchNetworkActorStopCommand(
	TacticalEntityId actor,
	std::int32_t reportedGrid,
	std::int16_t positionX,
	std::int16_t positionY,
	std::uint8_t direction,
	bool stop) noexcept;

SimulationCommandDispatchResult TryDispatchNetworkActorVitalsCommand(
	TacticalEntityId actor,
	std::int8_t health,
	std::int8_t bleeding) noexcept;

SimulationCommandDispatchResult TryDispatchNetworkTurnCommand(
	std::uint8_t nextTeam,
	bool enterCombat,
	bool endClientTurn) noexcept;

// AI and script actions have the same reliability requirement as received
// packets: a full frame or earlier authoritative work must defer, not erase,
// an action that the state machine already considers started.
SimulationCommandDispatchResult TryDispatchSystemSimulationCommand(
	SimulationCommand command) noexcept;

// Path completion can run recursively while another command is being
// executed. Playback already contains the recorded continuation, so that
// recursive producer must not synthesize a second System command.
bool IsReplaySimulationCommandExecutionActive() noexcept;
bool HasPendingReplayPathTraversalCommand(
	TacticalEntityId actor) noexcept;
bool HasPendingReplayWorldObjectInteractionCommand(
	TacticalEntityId actor,
	TacticalWorldObjectOrigin origin) noexcept;

SimulationCommandDispatchResult TryDispatchSystemChangeStanceCommand(
	TacticalEntityId actor,
	std::uint8_t stance,
	TacticalEventPolicy eventPolicy =
		TacticalEventPolicy::Replicated) noexcept;

SimulationCommandDispatchResult TryDispatchSystemSetFacingCommand(
	TacticalEntityId actor,
	std::uint8_t direction,
	TacticalEventPolicy eventPolicy =
		TacticalEventPolicy::Replicated) noexcept;

SimulationCommandDispatchResult TryDispatchSystemMoveToGridCommand(
	TacticalEntityId actor,
	std::int32_t destinationGrid,
	std::uint16_t movementMode,
	bool reverse,
	bool forceRestart) noexcept;

SimulationCommandDispatchResult
TryDispatchSystemBeginSelectedFireWeaponCommand(
	TacticalEntityId actor,
	std::int32_t targetGrid,
	std::int8_t targetLevel,
	std::int8_t targetCubeLevel,
	std::uint8_t attackingHand,
	std::uint32_t attackingWeapon) noexcept;

SimulationCommandDispatchResult
TryDispatchSystemApplyWeaponConfigurationCommand(
	TacticalEntityId actor,
	TacticalWeaponConfigurationResult result,
	TacticalWeaponConfigurationCause cause,
	TacticalWeaponConfigurationPostApplyPolicy postApplyPolicy,
	TacticalWeaponConfigurationContinuation continuation =
		TacticalWeaponConfigurationContinuation::None,
	TacticalEntityId target = {},
	std::int32_t targetGrid = TacticalNoTargetGrid,
	std::int8_t targetLevel = 0,
	std::uint32_t handItem = 0,
	std::uint32_t previousItem = 0,
	std::uint32_t changedItem = 0,
	std::uint32_t inventoryPosition = TacticalNoInventoryPosition,
	TacticalEventPolicy eventPolicy =
		TacticalEventPolicy::LocalOnly) noexcept;

SimulationCommandDispatchResult
TryDispatchSystemAiTraverseObstacleCommandNow(
	TacticalEntityId actor,
	TacticalTraversalKind kind) noexcept;

SimulationCommandDispatchResult
TryDispatchSystemPathTraverseObstacleCommandNow(
	TacticalEntityId actor,
	std::uint16_t movementAnimationState) noexcept;

SimulationCommandDispatchResult
TryDispatchSystemAiWorldObjectInteractionCommandNow(
	TacticalEntityId actor,
	std::int32_t objectGrid,
	std::uint16_t structureId,
	std::uint8_t direction,
	TacticalWorldObjectOperation operation) noexcept;

SimulationCommandDispatchResult
TryDispatchSystemPathWorldObjectInteractionCommandNow(
	TacticalEntityId actor,
	std::int32_t objectGrid,
	std::uint16_t structureId,
	std::uint8_t direction) noexcept;

SimulationCommandDispatchResult
TryDispatchSystemPendingWorldObjectInteractionCommandNow(
	TacticalEntityId actor) noexcept;

SimulationCommandDispatchResult
TryDispatchSystemDialogueWorldObjectInteractionCommandNow(
	TacticalEntityId actor,
	std::int32_t objectGrid,
	std::uint16_t structureId,
	std::uint8_t direction,
	std::int32_t actionGrid,
	std::uint16_t movementMode) noexcept;

SimulationCommandDispatchResult TryDispatchEndTurnCommandNow(
	std::uint8_t nextTeam,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer) noexcept;

// Every producer captures one complete, generation-aware identity before
// crossing this boundary. The executor is the only command layer that resolves
// the value back to JA2's compatibility record.
SimulationCommandDispatchResult TryDispatchChangeStanceCommandNow(
	TacticalEntityId actor,
	std::uint8_t stance,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer) noexcept;

SimulationCommandDispatchResult TryDispatchBeginFireWeaponCommandNow(
	TacticalEntityId actor,
	std::int32_t targetGrid,
	std::int8_t targetLevel,
	std::int8_t targetCubeLevel,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer) noexcept;

SimulationCommandDispatchResult TryDispatchMoveToGridCommandNow(
	TacticalEntityId actor,
	std::int32_t destinationGrid,
	std::uint16_t movementMode,
	bool reverse,
	bool forceRestart,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer) noexcept;

SimulationCommandDispatchResult TryDispatchSetFacingCommandNow(
	TacticalEntityId actor,
	std::uint8_t direction,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer) noexcept;

SimulationCommandDispatchResult TryDispatchSetStealthModeCommandNow(
	TacticalEntityId actor,
	bool enabled,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer) noexcept;

SimulationCommandDispatchResult TryDispatchStopMovementCommandNow(
	TacticalEntityId actor,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer) noexcept;

SimulationCommandDispatchResult TryDispatchCancelDragCommandNow(
	TacticalEntityId actor,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer) noexcept;

SimulationCommandDispatchResult TryDispatchCycleWeaponModeCommandNow(
	TacticalEntityId actor,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer) noexcept;

SimulationCommandDispatchResult TryDispatchCycleScopeModeCommandNow(
	TacticalEntityId actor,
	std::int32_t targetGrid,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer) noexcept;

SimulationCommandDispatchResult TryDispatchReloadWeaponCommandNow(
	TacticalEntityId actor,
	bool reloadEvenIfNotEmpty,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer) noexcept;

SimulationCommandDispatchResult TryDispatchBulkReloadWeaponsCommandNow(
	const TacticalEntityId* soldiers,
	std::uint16_t soldierCount,
	std::uint8_t squad,
	TacticalBulkReloadMode mode,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer) noexcept;

SimulationCommandDispatchResult TryDispatchSetWeaponReadyCommandNow(
	TacticalEntityId actor,
	std::uint8_t direction,
	bool ready,
	bool alternativeHold,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer) noexcept;

SimulationCommandDispatchResult TryDispatchTraverseObstacleCommandNow(
	TacticalEntityId actor,
	TacticalTraversalKind kind,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer) noexcept;

SimulationCommandDispatchResult TryDispatchActivateWorldObjectCommandNow(
	TacticalEntityId actor,
	std::int32_t objectGrid,
	std::uint16_t structureId,
	std::uint8_t direction,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer) noexcept;

SimulationCommandDispatchResult TryDispatchApproachWorldObjectCommandNow(
	TacticalEntityId actor,
	std::int32_t objectGrid,
	std::uint16_t structureId,
	std::uint8_t direction,
	std::int32_t destinationGrid,
	std::uint16_t movementMode,
	bool reverse,
	bool forceRestart,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer) noexcept;

SimulationCommandDispatchResult TryDispatchStartConversationCommandNow(
	TacticalEntityId actor,
	TacticalEntityId target,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer) noexcept;

SimulationCommandDispatchResult TryDispatchApproachConversationCommandNow(
	TacticalEntityId actor,
	TacticalEntityId target,
	std::int32_t destinationGrid,
	std::uint16_t movementMode,
	bool forceRestart,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer) noexcept;

SimulationCommandDispatchResult TryDispatchEnterVehicleCommandNow(
	TacticalEntityId actor,
	TacticalEntityId vehicle,
	std::uint8_t direction,
	std::uint8_t seatIndex,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer) noexcept;

SimulationCommandDispatchResult TryDispatchApproachVehicleCommandNow(
	TacticalEntityId actor,
	TacticalEntityId vehicle,
	std::uint8_t direction,
	std::uint8_t seatIndex,
	std::int32_t destinationGrid,
	std::uint16_t movementMode,
	bool forceRestart,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer) noexcept;

SimulationCommandDispatchResult TryDispatchPickupWorldItemCommandNow(
	TacticalEntityId actor,
	TacticalWorldItemId item,
	std::int32_t grid,
	std::int8_t renderHeight,
	TacticalWorldItemPickupKind kind,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer) noexcept;

SimulationCommandDispatchResult TryDispatchStealFromActorCommandNow(
	TacticalEntityId actor,
	TacticalEntityId target,
	std::int32_t targetGrid,
	std::int8_t targetLevel,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer) noexcept;

SimulationCommandDispatchResult TryDispatchExchangePositionsCommandNow(
	TacticalEntityId actor,
	TacticalEntityId target,
	std::int32_t soldierGrid,
	std::int32_t targetGrid,
	std::int8_t level,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer) noexcept;

// Sequence-only wrappers for compatibility code. New production migrations use
// the structured Try variants so backpressure never triggers UI follow-up.
std::uint64_t DispatchEndTurnCommandNow(
	std::uint8_t nextTeam,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer);

std::uint64_t DispatchChangeStanceCommandNow(
	TacticalEntityId actor,
	std::uint8_t stance,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer);

std::uint64_t DispatchBeginFireWeaponCommandNow(
	TacticalEntityId actor,
	std::int32_t targetGrid,
	std::int8_t targetLevel,
	std::int8_t targetCubeLevel,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer);

std::uint64_t DispatchMoveToGridCommandNow(
	TacticalEntityId actor,
	std::int32_t destinationGrid,
	std::uint16_t movementMode,
	bool reverse,
	bool forceRestart,
	SimulationCommandSource source = SimulationCommandSource::LocalPlayer);

CommandProcessingResult ExecuteSimulationCommandsThrough(std::uint64_t tick);
CommandProcessingResult ExecuteSimulationCommandsThrough(
	std::uint64_t tick, std::size_t maximumCommands);
CommandProcessingResult ExecuteSimulationCommandsThrough(
	std::uint64_t tick, std::size_t maximumCommands,
	SimulationCommandExecutionSink& sink);

#endif
