#ifndef MULTIPLAYER_COOP_TACTICAL_INTENT_H
#define MULTIPLAYER_COOP_TACTICAL_INTENT_H

#include "CoopSessionProtocol.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <variant>
#include <vector>

#include <Engine/Adapters/JA2/HandItemQuestion.h>
#include <Engine/Adapters/JA2/ItemBoxOrder.h>
#include <Engine/Adapters/JA2/TacticalEntity.h>
#include <Engine/Adapters/JA2/TacticalWorldItem.h>

namespace CoopSession
{
inline constexpr std::uint16_t TacticalIntentWireVersion = 1;
inline constexpr std::size_t TacticalIntentHeaderWireSize = 72;
inline constexpr std::size_t MaximumTacticalIntentPayloadWireSize = 28;
inline constexpr std::size_t MaximumTacticalIntentWireSize =
	TacticalIntentHeaderWireSize + MaximumTacticalIntentPayloadWireSize;

enum class TacticalIntentKind : std::uint8_t
{
	Move = 1,
	Face = 2,
	Stance = 3,
	Stop = 4,
	EndTurn = 5,
	AimedFirearmAttack = 6,
	Reload = 7,
	DoorOpenClose = 8,
	PassInterrupt = 9,
	BeginFirstAid = 10,
	SwapInventorySlots = 11,
	TransferInventoryItem = 12,
	PickupWorldItem = 13,
	DropInventoryItem = 14,
	Talk = 15,
	Converse = 16,
	GiveItem = 17,
	DoorAction = 18,
	CycleWeaponMode = 19,
	ThrowItem = 20,
	AttachItem = 21,
	ToggleStealth = 22,
	Traverse = 23,
	MeleeAttack = 24,
	UseItem = 25,
	FireAtTile = 26,
	UnloadGun = 27,
	DepositMoney = 28,
	TakeMoney = 29,
	UseHandItem = 30,
	TrapAnswer = 32,
	CycleScopeMode = 33,
	PickupPile = 34,
	DetachItem = 35,
	ReloadRobot = 36,
	UseVehicle = 45,
	ItemBox = 70
};

enum class TacticalIntentStance : std::uint8_t
{
	Standing = 1,
	Crouched = 2,
	Prone = 3
};

struct MoveTacticalIntent
{
	std::int32_t destinationGrid = -1;
	std::uint16_t movementMode = 0;
	bool reverse = false;
	// Stock's exit walk (11.26b; strategicmap.cpp, JumpIntoAdjacentSector):
	// the route is planned with gfPlotPathToExitGrid set, so the exit tile at
	// its end, an obstacle to every other route, can be reached. Only to an
	// exit tile, never backwards. Wire: bit 1 of the move's flag byte, whose
	// bit 0 is reverse.
	bool exitGrid = false;
};

struct FaceTacticalIntent
{
	std::uint8_t direction = 0;
};

struct StanceTacticalIntent
{
	TacticalIntentStance stance = TacticalIntentStance::Standing;
};

struct StopTacticalIntent {};
struct EndTurnTacticalIntent {};
struct ReloadTacticalIntent {};

// An exact friendly patient. The server validates adjacency and the equipped
// medical kit; no path, item transfer, surgery or local treatment is requested.
struct BeginFirstAidTacticalIntent
{
	TacticalEntityId target;
};

// How much of the stack in the source slot goes along: what stock's item cursor
// holds. A count of 0 is the whole stack. `object` names one exact object of
// the stack, as taken out of stock's stack popup; otherwise the first ones go.
inline constexpr std::uint8_t AnyObjectOfStack = 255;
struct HeldStackPart
{
	std::uint8_t count = 0;
	std::uint8_t object = AnyObjectOfStack;
};
constexpr bool operator==(const HeldStackPart& left, const HeldStackPart& right) noexcept
{ return left.count == right.count && left.object == right.object; }
constexpr bool IsStructurallyValidHeldStackPart(const HeldStackPart& part) noexcept
{ return part.object == AnyObjectOfStack || part.count == 1; }

// Whole-stack, same-actor swap. The private revision belongs to the owning
// peer's inventory stream, not the public tactical snapshot. Native authority
// still prepares and revalidates both actual objects, slot rules and AP cost.
struct SwapInventorySlotsTacticalIntent
{
	std::uint16_t sourceSlot = 0;
	std::uint16_t destinationSlot = 0;
	std::uint64_t expectedInventoryRevision = 0;
	// With a count: that many go into an empty slot or onto the same item there;
	// a different item makes room and lies in a free place afterwards.
	HeldStackPart part;
};

// A whole ordinary stack between two actors owned by the submitting peer.
// Both private inventory streams must still match the displayed revisions.
struct TransferInventoryItemTacticalIntent
{
	TacticalEntityId target;
	std::uint16_t sourceSlot = 0;
	std::uint16_t destinationSlot = 0;
	std::uint64_t expectedInventoryRevision = 0;
	std::uint64_t expectedTargetInventoryRevision = 0;
	HeldStackPart part;
};
// The destination of stock's pass by a click on a teammate (Interface
// Items.cpp, HandleItemPointerClick; 11.21): the authority places the object as
// stock's AutoPlaceObject does, at stock's 3 AP each. Any other value names an
// empty slot (stock's merc-panel placement, 2 AP each).
constexpr std::uint16_t TransferInventoryItemAutoPlaceSlot = 255;

// One exact visible ground stack into an explicitly selected empty pocket.
struct PickupWorldItemTacticalIntent
{
	TacticalWorldItemId item;
	std::uint16_t destinationSlot = 0;
	std::uint64_t expectedInventoryRevision = 0;
};
// The destination of stock's ground pickup (Handle Items.cpp,
// SoldierGetItemFromWorld): the authority places the object as stock's
// AutoPlaceObject does (11.16). Every other value names an empty pocket.
constexpr std::uint16_t PickupWorldItemAutoPlaceSlot = 255;

// Whole ordinary pocket stack onto the actor's current safe, empty tile.
// The client names no destination, world item, or native object properties.
struct DropInventoryItemTacticalIntent
{
	std::uint16_t sourceSlot = 0;
	std::uint64_t expectedInventoryRevision = 0;
	HeldStackPart part;
};

// Start (walking if needed) a native conversation between the actor and an
// exact replicated NPC. The authority opens the single native talk panel.
struct TalkTacticalIntent
{
	TacticalEntityId target;
};

// Answer the open conversation: a stock approach (1 friendly, 2 direct,
// 3 threaten, 4 recruit, 5 repeat, 9 who are you: a click on the name), 28 to
// leave it and give the waiting person something, or 0 to leave it. Bound to the
// exact replicated conversation identity; CoopConversationUseFor says who may.
inline constexpr std::uint8_t TacticalConverseLeave = 0;
inline constexpr std::uint8_t MaximumTacticalConverseApproach = 5;
inline constexpr std::uint8_t TacticalConverseWhoAreYou = 9;
inline constexpr std::uint8_t TacticalConverseGive = 28;
constexpr bool ValidTacticalConverseApproach(std::uint8_t approach) noexcept
{
	return approach <= MaximumTacticalConverseApproach || approach == TacticalConverseWhoAreYou ||
		approach == TacticalConverseGive;
}
struct ConverseTacticalIntent
{
	std::uint32_t conversation = 0;
	std::uint8_t approach = 0;
};

// Hand the whole object in one owned hand or pocket slot to an exact adjacent
// replicated NPC (the stock give: the NPC keeps or returns it in conversation).
struct GiveItemTacticalIntent
{
	TacticalEntityId target;
	std::uint16_t sourceSlot = 0;
	std::uint64_t expectedInventoryRevision = 0;
	HeldStackPart part;
};

struct PassInterruptTacticalIntent
{
	std::uint64_t interruptSerial = 0;
};

struct DoorOpenCloseTacticalIntent
{
	std::int32_t baseGrid = -1;
	std::uint16_t structureId = 0;
	bool desiredOpen = false;
};

// A stock door-menu choice on an adjacent locked closed door. The action is
// the stock HANDLE_DOOR_* code: 2 examine, 3 lockpick, 4 force, 6 unlock with a
// key, 7 explode, 8 untrap, 9 crowbar.
struct DoorActionTacticalIntent
{
	std::int32_t baseGrid = -1;
	std::uint16_t structureId = 0;
	std::uint8_t action = 0;
};
// A stock throw of the hand grenade or thrown item at a tile and level.
struct ThrowItemTacticalIntent
{
	std::int32_t targetGrid = -1;
	std::int8_t targetLevel = 0;
};
// Fit the ordinary object in one slot onto the object in another (a scope or
// a silencer onto the gun in hand, a grenade into a launcher), as the stock
// item description box does. The private inventory must still match the
// displayed revision.
struct AttachItemTacticalIntent
{
	std::uint16_t sourceSlot = 0;
	std::uint16_t targetSlot = 0;
	std::uint64_t expectedInventoryRevision = 0;
	// One exact object of the stack in the source slot; stock attaches one.
	std::uint8_t object = AnyObjectOfStack;
};
// The stock unload of the gun in `slot` (the item box's ammo button): the
// magazine goes into the merc's inventory, or to its feet without room.
struct UnloadGunTacticalIntent
{
	std::uint16_t slot = 0;
	std::uint64_t expectedInventoryRevision = 0;
};
// The money in `slot` paid into the players' account (stock's money button in
// the merc's panel, after its question).
struct DepositMoneyTacticalIntent
{
	std::uint16_t slot = 0;
	std::uint64_t expectedInventoryRevision = 0;
};
// An amount taken out of the players' account, or off the money in `slot`, into
// a free pocket (stock's two money boxes: the money button with nothing held,
// and a right-click on money). Stock's buttons count in tens, and it gives out
// at most MaximumTakenFromAccount from the account at once.
inline constexpr std::uint16_t TakeMoneyFromAccount = 0xffff;
inline constexpr std::uint32_t MaximumTakenFromAccount = 20000;
struct TakeMoneyTacticalIntent
{
	std::uint16_t slot = TakeMoneyFromAccount;
	std::uint32_t amount = 0;
	std::uint64_t expectedInventoryRevision = 0;
};
// The vehicle's body in the sector, from stock's click on it, its menu of seats, or the
// click on its picture in the panel: walk there and get in, get out, or take another seat,
// also from whoever sits there. The seat counts for the first and the last.
enum class VehicleUse : std::uint8_t { Enter = 0, Leave = 1, Seat = 2 };
inline constexpr std::uint8_t MaximumTacticalVehicleSeats = 10;
struct UseVehicleTacticalIntent
{
	TacticalEntityId vehicle;
	VehicleUse use = VehicleUse::Enter;
	std::uint8_t seat = 0;
};

// The things chosen in stock's pickup list for one tile (Interface Items.cpp,
// InitItemPickupMenu): bit n is entry n of the ground items the player saw. All
// of them lie on the same tile. The merc takes them one after the other, as
// stock does, for the points of one pickup; what finds no place stays there.
struct PickupPileTacticalIntent
{
	std::uint64_t chosen = 0;
	std::uint64_t expectedInventoryRevision = 0;
};
// An attachment taken off the object in `slot` (stock's item description box):
// number `attachment` in the list of object `object` of the stack, which was
// `item` when the player saw it. It goes into an exact empty hand or pocket, or
// into a free place the server picks, as stock puts it on the item cursor.
inline constexpr std::uint16_t DetachItemFreePlace = 255;
struct DetachItemTacticalIntent
{
	std::uint16_t slot = 0;
	std::uint8_t object = 0;
	std::uint8_t attachment = 0;
	std::uint16_t item = 0;
	std::uint16_t destinationSlot = DetachItemFreePlace;
	std::uint64_t expectedInventoryRevision = 0;
};
// One magazine out of a slot into the gun of the robot beside the merc (stock's
// click on the robot with ammunition held).
struct ReloadRobotTacticalIntent
{
	TacticalEntityId target;
	std::uint16_t sourceSlot = 0;
	std::uint8_t object = AnyObjectOfStack;
	std::uint64_t expectedInventoryRevision = 0;
};

// A click in stock's item description box or on its key ring.
struct ItemBoxTacticalIntent
{
	ItemBoxOrder order;
	std::uint64_t expectedInventoryRevision = 0;
};

// What a merc does with a mine the team has found (stock's box of four
// answers), or with a booby trap it has noticed on an item within reach (its
// YES). Without an item, `grid` is the flagged tile, and the authority picks the
// mine there; with one, only TrapAnswerDisarm is an answer.
inline constexpr std::uint8_t TrapAnswerDisarm = 1;
inline constexpr std::uint8_t TrapAnswerInspect = 2;
inline constexpr std::uint8_t TrapAnswerRemoveFlag = 3;
inline constexpr std::uint8_t TrapAnswerBlowUp = 4;
struct TrapAnswerTacticalIntent
{
	std::int32_t grid = -1;
	TacticalWorldItemId item;
	std::uint8_t answer = 0;
};

// What stock's cursor adds to a shot. In full auto the rounds it counts, 0 for
// the count stock proposes; no rounds are named in any other fire mode. The
// aimed body part: 0 anywhere, 1 head, 2 torso, 3 legs.
inline constexpr std::uint8_t MaximumTacticalAutofireRounds = 100;
inline constexpr std::uint8_t MaximumTacticalAimedBodyPart = 3;
// Stock's spread: at most one tile a round for the first six rounds. A tile
// takes three bytes on the wire.
inline constexpr std::size_t MaximumTacticalSpreadTiles = 6;
inline constexpr std::int32_t MaximumTacticalSpreadGrid = 0xffffff;
// The stock shot of the hand gun at a tile (suppression, or where an enemy
// was heard): aim levels as for an aimed shot. A burst or full auto drawn over
// several tiles (stock's drag with the left button) names them in `spread`, in
// the order they are fired at; `grid` is then where the button was let go.
struct FireAtTileTacticalIntent
{
	std::int32_t grid = 0;
	std::int8_t level = 0;
	std::uint8_t aimTime = 0;
	std::uint8_t rounds = 0;
	std::uint8_t spreadCount = 0;
	std::array<std::int32_t, MaximumTacticalSpreadTiles> spread{};
};
// The stock use of a consumable on the merc itself (an object dropped on its
// own portrait): drink a canteen, apply camouflage, take a drug, eat. The
// object in `slot` at the owner's displayed inventory revision.
struct UseItemTacticalIntent
{
	std::uint16_t slot = 0;
	std::uint64_t expectedInventoryRevision = 0;
};
// Stock's click with the item in hand on a tile or on whoever stands there
// (HandleItem): cut a fence, repair, refuel, plant a bomb, take a head and so
// on; the server decides which from the item it saw in the hand. Where stock
// asks something first, `question` and `answer` carry the button the player
// chose; without them the server's refusal names the question.
struct UseHandItemTacticalIntent
{
	std::int32_t grid = -1;
	std::int8_t level = 0;
	std::uint16_t expectedHandItem = 0;
	HandItemQuestion question = HandItemQuestion::None;
	std::uint8_t answer = 0;
};
// A stock knife stab or punch (the hand item decides; an empty hand punches)
// at a hostile. `aimed` is stock's one aim level for a blow, for more points.
struct MeleeAttackTacticalIntent
{
	TacticalEntityId target;
	bool aimed = false;
	std::uint8_t bodyPart = 0;
};
// The stock J key (climb a roof, jump a fence, climb a wall) or, with
// `window`, Shift+J (jump through a window), from where the merc stands.
struct TraverseTacticalIntent
{
	bool window = false;
};
// The stock stealth (sneaking) toggle; the state the owner saw (stale otherwise).
struct ToggleStealthTacticalIntent
{
	bool expectedStealth = false;
};
// The stock weapon-mode cycle; the mode the owner saw (stale otherwise).
struct CycleWeaponModeTacticalIntent
{
	std::uint8_t expectedWeaponMode = 0;
};
// Stock's scope mode key: the next sight of the gun in hand (the best scope, a
// smaller one, the iron sights, from the hip). The gun and the sight the owner
// saw (stale otherwise); the sight as in TacticalActorSnapshot::sight.
inline constexpr std::uint8_t MaximumTacticalSight = 4;
struct CycleScopeModeTacticalIntent
{
	std::uint16_t expectedHandItem = 0;
	std::uint8_t expectedSight = 0;
};
constexpr bool IsSupportedTacticalDoorAction(std::uint8_t action) noexcept
{
	return action == 1 || action == 2 || action == 3 || action == 4 || action == 6 || action == 7 || action == 8 || action == 9;
}

inline constexpr std::uint8_t MaximumTacticalFirearmAimTime = 8;

// The client names an exact replicated target, never a locally interpreted
// grid or mutable weapon. The authority resolves the target's live position
// and captures the actor's exact hand item before admitting the command.
struct AimedFirearmAttackTacticalIntent
{
	TacticalEntityId target;
	std::uint8_t aimTime = 0;
	std::uint8_t rounds = 0;
	std::uint8_t bodyPart = 0;
};

using TacticalIntentPayload = std::variant<
	MoveTacticalIntent,
	FaceTacticalIntent,
	StanceTacticalIntent,
	StopTacticalIntent,
	EndTurnTacticalIntent,
	AimedFirearmAttackTacticalIntent,
	ReloadTacticalIntent,
	DoorOpenCloseTacticalIntent,
	PassInterruptTacticalIntent,
	BeginFirstAidTacticalIntent,
	SwapInventorySlotsTacticalIntent,
	TransferInventoryItemTacticalIntent,
	PickupWorldItemTacticalIntent,
	DropInventoryItemTacticalIntent,
	TalkTacticalIntent,
	ConverseTacticalIntent,
	GiveItemTacticalIntent,
	DoorActionTacticalIntent,
	CycleWeaponModeTacticalIntent,
	ThrowItemTacticalIntent,
	AttachItemTacticalIntent,
	ToggleStealthTacticalIntent,
	TraverseTacticalIntent,
	MeleeAttackTacticalIntent,
	UseItemTacticalIntent,
	FireAtTileTacticalIntent,
	UnloadGunTacticalIntent,
	DepositMoneyTacticalIntent,
	TakeMoneyTacticalIntent,
	UseHandItemTacticalIntent,
	TrapAnswerTacticalIntent,
	CycleScopeModeTacticalIntent,
	PickupPileTacticalIntent,
	DetachItemTacticalIntent,
	ReloadRobotTacticalIntent,
	UseVehicleTacticalIntent,
	ItemBoxTacticalIntent>;

struct TacticalIntent
{
	std::uint16_t protocolVersion = TacticalIntentWireVersion;
	std::uint64_t sessionEpoch = 0;
	PeerIdentity claimedPeerIdentity{};
	std::uint64_t commandId = 0;
	std::uint64_t worldGeneration = 0;
	std::uint64_t baseRevision = 0;
	std::uint64_t turnSerial = 0;
	TacticalEntityId actor;
	TacticalIntentPayload payload = StopTacticalIntent{};
};

enum class TacticalIntentCodecResult
{
	Success,
	Invalid,
	UnsupportedVersion,
	AllocationFailure
};

bool IsKnownTacticalIntentKind(TacticalIntentKind kind) noexcept;
bool IsKnownTacticalIntentStance(TacticalIntentStance stance) noexcept;
TacticalIntentKind KindOf(const TacticalIntentPayload& payload) noexcept;
bool IsStructurallyValidTacticalIntent(const TacticalIntent& intent) noexcept;

// Exact little-endian, field-by-field transport. Both operations are
// transactional: failure preserves the caller's previous output.
TacticalIntentCodecResult EncodeTacticalIntent(
	const TacticalIntent& intent,
	std::vector<std::uint8_t>& bytes) noexcept;
TacticalIntentCodecResult DecodeTacticalIntent(
	const std::uint8_t* bytes,
	std::size_t size,
	TacticalIntent& intent) noexcept;

inline TacticalIntentCodecResult DecodeTacticalIntent(
	const std::vector<std::uint8_t>& bytes,
	TacticalIntent& intent) noexcept
{
	return DecodeTacticalIntent(bytes.data(), bytes.size(), intent);
}
}

#endif
