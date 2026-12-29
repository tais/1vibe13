#ifndef JA2_FULL_ENGINE_COOP_CLIENT_CONTROLLER_H
#define JA2_FULL_ENGINE_COOP_CLIENT_CONTROLLER_H

#include <Multiplayer/CoopTacticalIntent.h>
#include <Multiplayer/CoopTacticalProtocol.h>
#include <Multiplayer/CoopInventoryProtocol.h>
#include <Utils/FireControlModel.h>

#include <cstddef>
#include <cstdint>
#include <array>

class TacticalWorldSnapshot;
struct TacticalDoorSnapshot;
struct FullEngineCoopClientPresentationLootHit;

struct FullEngineCoopClientControllerView
{
	const TacticalWorldSnapshot* snapshot = nullptr;
	const TacticalEntityId* assignedActors = nullptr;
	std::size_t assignedActorCount = 0;
	std::uint64_t outstandingCommandId = 0;
	bool resynchronizing = false;
	const CoopSession::CoopOwnerInventorySnapshot* const* ownerInventories = nullptr;
	const CoopSession::CoopOwnerInventorySnapshot* inventoryFor(TacticalEntityId actor) const noexcept;
};

struct FullEngineCoopClientIntentRequest
{
	TacticalEntityId actor{};
	CoopSession::TacticalIntentPayload payload =
		CoopSession::StopTacticalIntent{};
	bool valid = false;

	explicit operator bool() const noexcept { return valid; }
};

// Allocation-free input model for the worldless co-op screen. It retains only
// local presentation choices; every gameplay field comes from the current
// committed replica and every action becomes a typed server intent.
class FullEngineCoopClientController final
{
public:
	void synchronize(
		const FullEngineCoopClientControllerView& view) noexcept;
	// A standing decision (a Meanwhile scene, a battle's notice, a surrender
	// offer) takes every key and click: targeting, the door menu, first aid
	// and the inventory close. The selected merc stays, because the tactical
	// panel is still drawn under the decision's box and refuses a frame with
	// nobody selected while this player owns a merc.
	void hold(const FullEngineCoopClientControllerView& view) noexcept;

	// Stock's StartInterrupt selects the first merc who may act and goes there
	// with the camera. True until the Screen has done the camera's part.
	bool interruptFocusDue() const noexcept { return interruptFocusDue_; }
	void interruptFocusDone() noexcept { interruptFocusDue_ = false; }

	bool ready(const FullEngineCoopClientControllerView& view) const noexcept;
	bool actionsEnabled(
		const FullEngineCoopClientControllerView& view) const noexcept;
	TacticalEntityId selectedActor() const noexcept { return selectedActor_; }
	bool nearbyLootHitCurrent(const FullEngineCoopClientControllerView& view,
		const FullEngineCoopClientPresentationLootHit& hit) const noexcept;
	// A nonzero authority world may consume the retained local mode only when
	// every active modal was opened in that exact world generation.
	bool activeModalWorldMatches(std::uint64_t worldEpoch) const noexcept;

	bool selectActor(const FullEngineCoopClientControllerView& view,
		TacticalEntityId actor) noexcept;
	bool selectNext(
		const FullEngineCoopClientControllerView& view) noexcept;
	bool selectPrevious(
		const FullEngineCoopClientControllerView& view) noexcept;

	bool beginDestinationEntry(
		const FullEngineCoopClientControllerView& view) noexcept;
	bool appendDestinationDigit(unsigned digit) noexcept;
	bool eraseDestinationDigit() noexcept;
	void cancelDestinationEntry() noexcept;
	void toggleReverse() noexcept;
	// The player's run toggle: later moves of a standing merc run.
	void toggleRunning() noexcept { running_ = !running_; }
	bool running() const noexcept { return running_; }
	// Stock's turn-based confirm mode (Turn Based Input.cpp, 11.20): in
	// turn-based combat the first move click only arms (C_WAIT_FOR_CONFIRM);
	// the next one moves to the tile clicked then (C_MOVE_MERC). Another
	// merc, turn or world, a right-click or any sent command disarms it. Real
	// time moves at once. confirmMove answers whether this click moves now.
	bool moveArmed(const FullEngineCoopClientControllerView& view) const noexcept;
	bool confirmMove(const FullEngineCoopClientControllerView& view) noexcept;
	void disarmMove() noexcept { moveArmed_ = false; }
	bool enteringDestination() const noexcept { return enteringDestination_; }
	// A stock throw of the selected merc's hand grenade, thrown item or
	// launcher at a grid on a level (UIHandleMercAttack: a soldier's own level).
	FullEngineCoopClientIntentRequest throwAt(const FullEngineCoopClientControllerView& view,
		std::int32_t grid, std::int8_t level) const noexcept;
	// Stock's click with the item in hand on a tile or on whoever stands there
	// (HandleItem); `question` and `answer` once stock's box was answered.
	FullEngineCoopClientIntentRequest useHandItem(const FullEngineCoopClientControllerView& view,
		std::int32_t grid, std::int8_t level, HandItemQuestion question = HandItemQuestion::None,
		std::uint8_t answer = 0) const noexcept;
	// The selected merc stands settled: an idle or aim pose, or stock's last
	// stride kept at the tile's centre. Then the authority takes the next order.
	bool mercSettled(const FullEngineCoopClientControllerView& view) const noexcept;
	const char* destinationText() const noexcept { return destination_; }
	bool reverse() const noexcept { return reverse_; }

	// `melee`: the hand item stabs or punches (the Screen knows item classes);
	// only adjacent hostiles on the merc's level are targets, with no aim.
	bool beginAttackTargeting(
		const FullEngineCoopClientControllerView& view, bool melee = false) noexcept;
	bool meleeTargeting() const noexcept { return targetingAttack_ && meleeTargeting_; }
	bool selectNextTarget(
		const FullEngineCoopClientControllerView& view) noexcept;
	bool selectPreviousTarget(
		const FullEngineCoopClientControllerView& view) noexcept;
	bool selectAttackTarget(
		const FullEngineCoopClientControllerView& view,
		TacticalEntityId target) noexcept;
	bool adjustAttackAim(int delta) noexcept;
	void cancelAttackTargeting() noexcept;
	bool targetingAttack() const noexcept { return targetingAttack_; }
	TacticalEntityId attackTarget() const noexcept { return attackTarget_; }
	// Fire targeting at a tile instead of an actor (suppression, an enemy heard
	// but not seen): a world tile with no hostile under the action cursor.
	bool selectAttackTile(const FullEngineCoopClientControllerView& view, std::int32_t grid, std::int8_t level) noexcept;
	bool attackTileSelected() const noexcept { return targetingAttack_ && attackTileGrid_ >= 0; }
	std::int32_t attackTileGrid() const noexcept { return attackTileGrid_; }
	std::int8_t attackTileLevel() const noexcept { return attackTileLevel_; }
	FullEngineCoopClientIntentRequest submitFireAtTile(const FullEngineCoopClientControllerView& view) noexcept;
	std::uint8_t attackAimTime() const noexcept { return attackAimTime_; }

	// Stock's action cursor (Turn Based Input.cpp, UI Cursors.cpp): the right
	// button toggles the move and action cursors, and what the action cursor
	// does follows the hand item. Fire and melee start with nothing locked (a
	// hovered or clicked target locks); throw and aid act on one left-click.
	// Use: the item in hand on a tile or a person (cutters, a tool kit, a bomb...).
	enum class ActionCursor : std::uint8_t { None, Fire, Melee, Throw, Aid, Use };
	// byHover: stock's mouse-over switch (the move cursor became the action
	// cursor because it points at an enemy; it goes back when it leaves).
	bool beginActionCursor(const FullEngineCoopClientControllerView& view, ActionCursor kind,
		bool byHover = false) noexcept;
	bool actionCursorByHover() const noexcept { return actionByHover_ && actionCursor() != ActionCursor::None; }
	ActionCursor actionCursor() const noexcept;
	void cancelActionCursor() noexcept;
	// A lock on an actor or a tile keeps the action cursor; a new lock starts
	// at stock's first aim level (REFINE_AIM_1, 0), or at the one below.
	bool lockAttackTarget(const FullEngineCoopClientControllerView& view, TacticalEntityId target) noexcept;
	bool lockAttackTile(const FullEngineCoopClientControllerView& view, std::int32_t grid, std::int8_t level) noexcept;
	void clearAttackLock() noexcept;
	bool attackLocked() const noexcept { return targetingAttack_ && (attackTarget_.valid() || attackTileGrid_ >= 0); }
	// Stock's TOPTION_ALT_START_AIM: a new shot starts at the highest aim the merc can pay,
	// which only the authority knows. Until it is taken, or the player has aimed, the shot's
	// aim is the one it starts with.
	bool attackAimStarting() const noexcept { return attackAimStarting_ && attackLocked(); }
	void startAttackAim(std::uint8_t aim) noexcept;
	// Stock's right-click on a locked target: one more aim level up to
	// `maximum` (the shot's allowed aiming levels), then back to the first. A
	// blade and a fist have one level.
	bool cycleAttackAim(std::uint8_t maximum) noexcept;
	// Stock's mouse wheel on a locked shot (HandleWheelAdjustCursorWOAB): one
	// aim level more or less, stopping at 0 and `maximum` (no wrap).
	bool stepAttackAim(int delta, std::uint8_t maximum) noexcept;
	// The rounds of full auto on a locked shot; 0 until the player changes the
	// count the authority proposes. Only the authority knows what the next count
	// of stock's cursor is, so a step takes it from its last answer.
	struct AttackRoundsSteps
	{
		std::uint8_t more = 0;     // 0: no steps, not full auto
		bool moreIsLast = false;   // stock shows that count in orange
		std::uint8_t fewer = 0;
	};
	std::uint8_t attackRounds() const noexcept { return attackRounds_; }
	bool attackRoundsLast() const noexcept { return attackRoundsLast_; }
	// The count the cursor shows, which the authority lowers to what the merc can
	// pay: an order says what the player saw.
	void takeAttackRounds(std::uint8_t rounds) noexcept
	{
		if (attackLocked() && rounds <= CoopSession::MaximumTacticalAutofireRounds) attackRounds_ = rounds;
	}
	// Stock's right-click: more rounds, and after the last step one again.
	bool cycleAttackRounds(const AttackRoundsSteps& steps) noexcept;
	// Stock's wheel: one step more (+1) or fewer (-1), no wrap.
	bool stepAttackRounds(int delta, const AttackRoundsSteps& steps) noexcept;
	// Stock's L on a locked shot: the wheel counts rounds instead of aim, until
	// the lock ends.
	void toggleWheelRounds() noexcept { if (attackLocked()) wheelRounds_ = !wheelRounds_; }
	bool wheelRounds() const noexcept { return wheelRounds_; }
	// The part of the locked target the mouse is on (stock's AIM_SHOT codes:
	// 0 anywhere, 1 head, 2 torso, 3 legs). A tile has none.
	void aimAtBodyPart(std::uint8_t part) noexcept;
	std::uint8_t attackBodyPart() const noexcept { return attackBodyPart_; }
	// Stock's spread: the left button goes down on a burst or full auto and is
	// dragged over other tiles before it comes up. Every tile on the way is
	// gathered, or, as in stock, whoever stands within two tiles of it.
	bool beginSpread(const FullEngineCoopClientControllerView& view, std::int32_t grid, std::int8_t level) noexcept;
	void dragSpread(const FullEngineCoopClientControllerView& view, std::int32_t grid) noexcept;
	bool spreadHeld() const noexcept { return spreadHeld_; }
	// The mouse has left the first tile: letting go now fires a spread.
	bool spreading() const noexcept { return spreadHeld_ && spreadCount_ != 0 && spreadGrid_ != spreadStart_; }
	std::size_t spreadCount() const noexcept { return spreadCount_; }
	std::int32_t spreadGrid() const noexcept { return spreadGrid_; }
	std::int8_t spreadLevel() const noexcept { return spreadLevel_; }
	void cancelSpread() noexcept;
	// `rounds` as the authority priced them for this drag, 0 when it has not
	// answered: the tiles are spread over that many rounds.
	FullEngineCoopClientIntentRequest submitSpread(const FullEngineCoopClientControllerView& view,
		std::uint8_t rounds) noexcept;
	bool throwTargeting() const noexcept { return throwTargeting_; }
	bool aidTargeting() const noexcept { return aidTargeting_; }
	bool useTargeting() const noexcept { return useTargeting_; }

	// Stock's door click (11.2; Handle Doors.cpp): a door the selected merc
	// stands at opens, or closes when open; the authority answers a locked one
	// with DoorLocked and the client opens the door menu on that exact door
	// (selectingDoor), whose choice is submitDoorAction. A door farther away
	// is clicked too (11.9): the authority walks the merc to it first, and the
	// Screen asks for the door again once he stands at it (doorUsable).
	bool doorUsable(const FullEngineCoopClientControllerView& view, std::int32_t baseGrid) const noexcept;
	bool doorReachable(const FullEngineCoopClientControllerView& view, std::int32_t baseGrid) const noexcept;
	FullEngineCoopClientIntentRequest clickDoor(
		const FullEngineCoopClientControllerView& view, std::int32_t baseGrid) noexcept;
	bool openDoorMenu(const FullEngineCoopClientControllerView& view, std::int32_t baseGrid) noexcept;
	bool beginDoorSelection(
		const FullEngineCoopClientControllerView& view) noexcept;
	bool selectNextDoor(
		const FullEngineCoopClientControllerView& view) noexcept;
	bool selectPreviousDoor(
		const FullEngineCoopClientControllerView& view) noexcept;
	bool selectDoor(
		const FullEngineCoopClientControllerView& view,
		std::int32_t baseGrid) noexcept;
	void cancelDoorSelection() noexcept;
	bool selectingDoor() const noexcept { return selectingDoor_; }
	std::int32_t selectedDoorBaseGrid() const noexcept
	{
		return selectedDoorBaseGrid_;
	}
	std::uint16_t selectedDoorStructureId() const noexcept
	{
		return selectedDoorStructureId_;
	}
	bool selectedDoorOpen() const noexcept { return selectedDoorOpen_; }

	bool openInventory(const FullEngineCoopClientControllerView& view) noexcept;
	void closeInventory() noexcept;
	bool inventoryOpen() const noexcept { return inventoryOpen_ && !inventoryAside_; }
	// Stock's merc panel stays up while the player plays on (Interface Panels.cpp,
	// SM_PANEL). While it stands aside it blocks no order and no cursor, and goes along
	// to the merc who is selected next; `inventoryOpen` is then false. The screen puts it
	// aside whenever the mouse is off the panel and nothing is on the cursor.
	void setInventoryAside(bool aside) noexcept { inventoryAside_ = aside; }
	bool inventoryAside() const noexcept { return inventoryAside_; }
	bool inventoryShown() const noexcept { return inventoryOpen_; }
	std::uint16_t inventorySourceSlot() const noexcept { return inventorySourceSlot_; }
	std::uint16_t inventoryInspectedSlot() const noexcept { return inventoryInspectedSlot_; }
	// Reading an owned item is independent of command eligibility or swap support.
	// This retains no object and never changes an already selected swap source.
	bool inspectInventorySlot(const FullEngineCoopClientControllerView& view,
		std::uint16_t slot) noexcept;
	// `count` of the stack hang on stock's item cursor, 0 for all of them; or one
	// exact `object` of it, out of stock's stack popup. The same slot again puts
	// them back.
	bool selectInventorySource(const FullEngineCoopClientControllerView& view,
		std::uint16_t slot, std::uint8_t count = 0,
		std::uint8_t object = CoopSession::AnyObjectOfStack) noexcept;
	// Stock's item cursor for the gestures (CoopClientItemGestures.h): any item, also one the
	// plain moves of this file know nothing of. It stays there through news about other
	// things, and stock's panel of any other merc of this player may come up behind it. False
	// while `item`, unless it is 0, does not lie in that slot (yet).
	bool holdItem(const FullEngineCoopClientControllerView& view, std::uint16_t slot,
		std::uint8_t count, std::uint8_t object = CoopSession::AnyObjectOfStack, std::uint16_t item = 0) noexcept;
	// Back in its pocket, and the panel of the merc who has it is up again.
	void letGoOfHeldItem() noexcept;
	// The held item is one of those the plain moves of this file know.
	bool heldItemOrdinary(const FullEngineCoopClientControllerView& view) const noexcept
	{ return !transferringInventory() && inventorySourceCurrent(view); }
	std::uint8_t inventoryHeldCount() const noexcept
	{ return inventorySourceSlot_ == 0xffff ? std::uint8_t{0} : inventoryHeldCount_; }
	std::uint8_t inventoryHeldObject() const noexcept
	{ return inventorySourceSlot_ == 0xffff ? CoopSession::AnyObjectOfStack : inventoryHeldObject_; }
	FullEngineCoopClientIntentRequest inventorySwap(
		const FullEngineCoopClientControllerView& view, std::uint16_t destinationSlot) noexcept;
	bool beginInventoryTransfer(const FullEngineCoopClientControllerView& view) noexcept;
	// Stock's Space with the merc panel up (InternalSelectSoldier ->
	// SetCurrentTacticalPanelCurrentMerc; 11.14): the panel stays up and shows
	// the next merc. With an item held (stock's item cursor keeps its owner)
	// it shows the next teammate in reach, whose empty pocket then takes the
	// item; past the last one it is the holder's own panel again, the item
	// still held.
	bool cycleInventoryPanel(const FullEngineCoopClientControllerView& view) noexcept;
	bool selectInventoryRecipient(const FullEngineCoopClientControllerView& view,
		TacticalEntityId target) noexcept;
	bool selectNextInventoryRecipient(const FullEngineCoopClientControllerView& view,
		bool forward = true) noexcept;
	void cancelInventoryTransfer() noexcept;
	bool transferringInventory() const noexcept { return inventoryRecipient_.valid(); }
	TacticalEntityId inventoryRecipient() const noexcept { return inventoryRecipient_; }
	TacticalEntityId inventoryDisplayActor() const noexcept
	{ return transferringInventory() ? inventoryRecipient_ : selectedActor_; }
	const char* inventoryNotice() const noexcept { return inventoryNotice_; }
	FullEngineCoopClientIntentRequest inventoryTransfer(
		const FullEngineCoopClientControllerView& view, TacticalEntityId target,
		std::uint16_t destinationSlot) noexcept;
	bool beginInventoryPickup(const FullEngineCoopClientControllerView& view) noexcept;
	bool selectInventoryGroundItem(const FullEngineCoopClientControllerView& view,
		TacticalWorldItemId item) noexcept;
	bool selectNextInventoryGroundItem(const FullEngineCoopClientControllerView& view,
		bool forward = true) noexcept;
	void cancelInventoryPickup() noexcept;
	bool pickingUpInventory() const noexcept { return inventoryPickupOpen_; }
	TacticalWorldItemId inventoryGroundItem() const noexcept { return inventoryGroundItem_; }
	bool inventoryPickupActionsEnabled(const FullEngineCoopClientControllerView& view) const noexcept;
	FullEngineCoopClientIntentRequest inventoryPickup(
		const FullEngineCoopClientControllerView& view, std::uint16_t destinationSlot) noexcept;
	// Stock's item cursor (11.11; Interface Items.cpp, HandleItemPointerClick):
	// the held object (the selected source pocket) dropped by a click on the
	// merc's own tile or one beside him. The authority drops it at his feet.
	FullEngineCoopClientIntentRequest dropHeldItem(const FullEngineCoopClientControllerView& view) noexcept;
	// Stock's hand cursor over items the selected merc can take without a step
	// (11.16; Handle UI.cpp, UIHandleInteractiveTilesAndItemsOnTerrain): on the
	// merc's own tile, or on `grid` beside it when they lie on a table or in an
	// open container. A click picks the top item up, the authority placing it as
	// stock's AutoPlaceObject does (SoldierGetItemFromWorld). Not with an item
	// held. An item the authority refused (it does not fit) leaves everything as
	// it was; the next click then asks for the next item there.
	bool itemsAtFeet(const FullEngineCoopClientControllerView& view, std::int32_t grid) const noexcept;
	FullEngineCoopClientIntentRequest pickUpAtFeet(const FullEngineCoopClientControllerView& view,
		std::int32_t grid) noexcept;
	// The same while the merc has to wait for a moment, as for a teammate's shot:
	// the things are still in reach and it is still the merc's turn.
	bool pileInReach(const FullEngineCoopClientControllerView& view, std::int32_t grid) const noexcept;
	// Stock's question before a merc touches an item with a booby trap somebody has
	// noticed (ContinuePastBoobyTrap): up once such an item is the one the click
	// asks for, or once the merc who reached for one noticed its trap. It stands
	// while the item lies there for that merc, and waits while they cannot act.
	bool trapQuestion(const FullEngineCoopClientControllerView& view) noexcept;
	// YES has the merc disarm the trap, NO leaves the item; the question is gone.
	FullEngineCoopClientIntentRequest answerTrapQuestion(const FullEngineCoopClientControllerView& view,
		bool yes) noexcept;
	void dropTrapQuestion() noexcept { trappedItem_ = {}; }
	// The server refused an order: nobody reaches for an item any more, and a trap
	// somebody else finds on it later is no question to this player.
	void orderRefused() noexcept { reachedItem_ = {}; }
	// A mine under its blue flag that the selected merc can work on from where they
	// stand, and stock's answer to it (ExtendedDisarmMessageBox: disarm, inspect,
	// remove the flag, blow up).
	bool flaggedMineInReach(const FullEngineCoopClientControllerView& view, std::int32_t grid) const noexcept;
	FullEngineCoopClientIntentRequest answerMine(const FullEngineCoopClientControllerView& view,
		std::int32_t grid, std::uint8_t answer) noexcept;
	// Stock's pickup menu (Interface Items.cpp, InitItemPickupMenu): the things
	// that one click could take there, by their number in the merc's ground list,
	// and the order for those the player chose from it. The choice only counts for
	// the list the player saw.
	std::size_t pileAt(const FullEngineCoopClientControllerView& view, std::int32_t grid,
		std::array<std::uint8_t, CoopSession::MaximumCoopGroundItems>& entries) const noexcept;
	FullEngineCoopClientIntentRequest pickUpPile(const FullEngineCoopClientControllerView& view,
		std::int32_t grid, std::uint64_t revision, std::uint64_t chosen) noexcept;
	// Stock's hand over items farther away (11.23; Turn Based Input.cpp,
	// HandleMoveModeInteractiveClick): a pool the selected merc's private view
	// marks nearby, on his level, with nothing in it he could take from where he
	// stands. One click walks him there (a move, also in turn-based combat); the
	// Screen picks the top item up once he can reach it (FullEngineCoopClientItemWalk).
	bool itemsNearby(const FullEngineCoopClientControllerView& view, std::int32_t grid) const noexcept;
	// The pool there lies on furniture or in an open container: stock shows the
	// hand over such an interactive tile at once (Interactive Tiles.cpp).
	bool itemsOnFurniture(const FullEngineCoopClientControllerView& view, std::int32_t grid) const noexcept;
	// Stock's item cursor over the merc's body in his panel (11.15;
	// SMInvClickCamoCallback -> ApplyConsumable): the held item used on him.
	// The object leaves the cursor; the authority decides whether it applies.
	FullEngineCoopClientIntentRequest useHeldItem(const FullEngineCoopClientControllerView& view) noexcept;
	// Stock's item cursor over the money button in the merc's panel
	// (SMInvMoneyButtonCallback): the money held, and once the player has said
	// yes to stock's question, the order that pays it into the account.
	bool heldMoney(const FullEngineCoopClientControllerView& view, std::uint32_t& amount) const noexcept;
	FullEngineCoopClientIntentRequest depositHeldMoney(const FullEngineCoopClientControllerView& view) noexcept;
	// Stock's two money boxes (the money button with nothing held, and a
	// right-click on money): whether one may open for the merc whose panel is up,
	// and the order for the amount, from the account (0xffff) or off the money in
	// `source`. Stock puts the money on the item cursor: the pocket the authority
	// gives it is held as soon as the panel shows it there.
	bool moneyBoxAllowed(const FullEngineCoopClientControllerView& view) const noexcept;
	// The amount of money in one of that merc's slots, 0 for anything else.
	std::uint32_t moneyIn(const FullEngineCoopClientControllerView& view, std::uint16_t slot) const noexcept;
	FullEngineCoopClientIntentRequest takeMoney(const FullEngineCoopClientControllerView& view, std::uint16_t source,
		std::uint32_t amount) noexcept;
	// Stock's item cursor over an NPC (11.12; HandleItemPointerClick): the held
	// hand or pocket object given to him. The authority checks he stands beside
	// the merc and that he takes it.
	FullEngineCoopClientIntentRequest giveHeldItem(const FullEngineCoopClientControllerView& view,
		TacticalEntityId target) noexcept;
	// Stock's item cursor over a teammate in the world (11.21;
	// HandleItemPointerClick): the held hand or pocket object passed to him,
	// the authority placing it as stock's AutoPlaceObject does at 3 AP each.
	// Only the player's own mercs (whose inventories this client holds).
	bool passTarget(const FullEngineCoopClientControllerView& view, TacticalEntityId teammate) const noexcept;
	FullEngineCoopClientIntentRequest passHeldItem(const FullEngineCoopClientControllerView& view,
		TacticalEntityId teammate) noexcept;
	// Fit the object in `sourceSlot` onto the one in `targetSlot` (the Screen
	// uses the selected inventory item and the hand). A public preflight only:
	// both slots must hold an ordinary object of the selected owned merc.
	FullEngineCoopClientIntentRequest attachInventoryItem(const FullEngineCoopClientControllerView& view,
		std::uint16_t sourceSlot, std::uint16_t targetSlot) noexcept;
	// An order of stock's item box or key ring for the selected merc (CoopClientItemBox.h).
	// What it takes off (`arrives`, so many of it) hangs on the item cursor as soon as the
	// panel shows it, and so does what is left of the held stack, or all of it after a refusal.
	FullEngineCoopClientIntentRequest itemBoxOrder(const FullEngineCoopClientControllerView& view,
		const ItemBoxOrder& order, std::uint16_t arrives, std::uint8_t arriving) noexcept;
	// Stock's click with ammunition on the item cursor on the robot (Interface
	// Items.cpp, HandleItemPointerClick): one magazine for its gun. Whether the
	// calibre fits is the authority's to say, and it walks a merc who does not stand
	// beside the robot there first.
	bool heldAmmunition(const FullEngineCoopClientControllerView& view) const noexcept;
	FullEngineCoopClientIntentRequest reloadRobot(const FullEngineCoopClientControllerView& view,
		TacticalEntityId robot) noexcept;
	// The same order once more, where that walk ended; nothing when the magazine is no
	// longer in its pocket as it was, for then it went in at the click after all.
	FullEngineCoopClientIntentRequest reloadRobotAgain(const FullEngineCoopClientControllerView& view,
		const CoopSession::ReloadRobotTacticalIntent& order,
		const CoopSession::CoopInventorySlotSummary& pocket) const noexcept;
	// Use the object in `slot` on the selected merc itself (the stock portrait
	// drop: canteen, camouflage, drug, food). A public preflight only: the slot
	// must hold an ordinary object of the selected owned merc.
	FullEngineCoopClientIntentRequest useInventoryItem(const FullEngineCoopClientControllerView& view,
		std::uint16_t slot) noexcept;
	// Unload the gun in `slot` (the stock item box's ammo button). A public
	// preflight only: the slot must hold an ordinary object of the merc.
	FullEngineCoopClientIntentRequest unloadInventoryGun(const FullEngineCoopClientControllerView& view,
		std::uint16_t slot) noexcept;
	// One modal slot click: inspect/select, swap, or exact recipient placement.
	// With nothing held it takes one of the stack there, or all of them (stock:
	// BeginItemPointer, with Shift). A failed placement never becomes movement or
	// changes an authority object.
	FullEngineCoopClientIntentRequest clickInventorySlot(
		const FullEngineCoopClientControllerView& view, std::uint16_t slot, bool wholeStack = false) noexcept;

	FullEngineCoopClientIntentRequest submitMove(
		const FullEngineCoopClientControllerView& view,
		std::uint16_t movementMode) noexcept;
	FullEngineCoopClientIntentRequest moveToGrid(
		const FullEngineCoopClientControllerView& view,
		std::int32_t grid,
		std::uint16_t movementMode,
		bool reverse = false) const noexcept;
	// The exit menu's OK on an exit tile the merc does not stand on: stock's
	// exit walk there (JumpIntoAdjacentSector), a move whose route may end on
	// the exit tile (11.26b). The server checks that the tile is one.
	FullEngineCoopClientIntentRequest walkToExitGrid(
		const FullEngineCoopClientControllerView& view,
		std::int32_t grid,
		std::uint16_t movementMode) const noexcept;
	FullEngineCoopClientIntentRequest submitRelativeMove(
		const FullEngineCoopClientControllerView& view,
		int deltaRow, int deltaColumn,
		std::uint16_t movementMode) const noexcept;
	FullEngineCoopClientIntentRequest face(
		const FullEngineCoopClientControllerView& view,
		std::uint8_t direction) const noexcept;
	FullEngineCoopClientIntentRequest stance(
		const FullEngineCoopClientControllerView& view,
		CoopSession::TacticalIntentStance stance) const noexcept;
	FullEngineCoopClientIntentRequest stop(
		const FullEngineCoopClientControllerView& view) const noexcept;
	FullEngineCoopClientIntentRequest endTurn(
		const FullEngineCoopClientControllerView& view) const noexcept;
	// The live interrupt's serial while none of this player's mercs may act in
	// it and nothing holds the player's orders; otherwise 0.
	std::uint64_t teammatesInterrupt(
		const FullEngineCoopClientControllerView& view) const noexcept;
	FullEngineCoopClientIntentRequest reload(
		const FullEngineCoopClientControllerView& view) const noexcept;
	// The stock weapon-mode cycle for the selected merc's hand weapon, against
	// the mode it currently shows.
	// The stock J (climb a roof, jump a fence, climb a wall) or, with
	// `window`, Shift+J for the selected merc; the server finds the obstacle.
	FullEngineCoopClientIntentRequest traverse(const FullEngineCoopClientControllerView& view, bool window) const noexcept;
	// The stock stealth toggle for the selected merc, from the flag both see.
	FullEngineCoopClientIntentRequest toggleStealth(const FullEngineCoopClientControllerView& view) const noexcept;
	// Stock's scope mode key: the next sight of the gun in the merc's hand.
	FullEngineCoopClientIntentRequest cycleScopeMode(
		const FullEngineCoopClientControllerView& view) const noexcept;
	FullEngineCoopClientIntentRequest cycleWeaponMode(
		const FullEngineCoopClientControllerView& view) const noexcept;
	// Stock's first-aid click (Handle UI.cpp; HandleItem's medkit branch): the
	// selected medic and a patient it may treat on its level, wherever the
	// medic stands. The authority walks a medic that does not stand beside the
	// patient there first (slice 10).
	FullEngineCoopClientIntentRequest beginFirstAid(
		const FullEngineCoopClientControllerView& view,
		TacticalEntityId target) const noexcept;
	// The selected medic stands where stock's first aid begins at once: its own
	// tile for itself, else a straight neighbour of the patient.
	bool firstAidAdjacent(const FullEngineCoopClientControllerView& view,
		TacticalEntityId target) const noexcept;
	// The selected medic and the patient both stand settled, as the
	// authority's begin requires of both: an idle or aim pose, or stock's
	// turn-based last stride kept at its tile's centre after a route. No walk,
	// turn or other animation is still under way (a merc's tile changes
	// halfway into its last step).
	bool firstAidPosesSettled(const FullEngineCoopClientControllerView& view,
		TacticalEntityId target) const noexcept;
	FullEngineCoopClientIntentRequest submitAimedFirearmAttack(
		const FullEngineCoopClientControllerView& view) noexcept;
	FullEngineCoopClientIntentRequest submitMeleeAttack(
		const FullEngineCoopClientControllerView& view) noexcept;
	FullEngineCoopClientIntentRequest submitDoorOpenClose(
		const FullEngineCoopClientControllerView& view) noexcept;
	// A stock door-menu action (HANDLE_DOOR_* code) on the selected closed door.
	FullEngineCoopClientIntentRequest submitDoorAction(
		const FullEngineCoopClientControllerView& view, std::uint8_t action) noexcept;

	bool beginFirstAidSelection(const FullEngineCoopClientControllerView& view) noexcept;
	bool selectNextPatient(const FullEngineCoopClientControllerView& view) noexcept;
	bool selectPreviousPatient(const FullEngineCoopClientControllerView& view) noexcept;
	void cancelFirstAidSelection() noexcept;
	bool selectingFirstAid() const noexcept { return selectingFirstAid_; }
	TacticalEntityId firstAidPatient() const noexcept { return firstAidPatient_; }
	bool firstAidSelectionCurrent(const FullEngineCoopClientControllerView& view) const noexcept
	{ return exactFirstAidSelectionCurrent(view); }
	FullEngineCoopClientIntentRequest submitFirstAid(
		const FullEngineCoopClientControllerView& view) noexcept;

private:
	bool selectRelative(const FullEngineCoopClientControllerView& view,
		bool forward) noexcept;
	bool assignedAndPresent(
		const FullEngineCoopClientControllerView& view,
		TacticalEntityId actor) const noexcept;
	bool attackTargetCandidate(
		const FullEngineCoopClientControllerView& view,
		TacticalEntityId target) const noexcept;
	bool selectTargetRelative(
		const FullEngineCoopClientControllerView& view,
		bool forward) noexcept;
	bool doorCandidate(
		const FullEngineCoopClientControllerView& view,
		const TacticalDoorSnapshot& door, bool adjacent = true) const noexcept;
	bool exactDoorSelectionCurrent(
		const FullEngineCoopClientControllerView& view) const noexcept;
	bool selectDoorRelative(
		const FullEngineCoopClientControllerView& view,
		bool forward) noexcept;
	bool firstAidCandidate(const FullEngineCoopClientControllerView& view,
		TacticalEntityId patient) const noexcept;
	bool exactFirstAidSelectionCurrent(const FullEngineCoopClientControllerView& view) const noexcept;
	bool selectPatientRelative(const FullEngineCoopClientControllerView& view, bool forward) noexcept;
	FullEngineCoopClientIntentRequest request(
		const FullEngineCoopClientControllerView& view,
		const CoopSession::TacticalIntentPayload& payload) const noexcept;
	void cancelModalWorldMismatches(std::uint64_t worldEpoch) noexcept;
	bool inventorySourceCurrent(const FullEngineCoopClientControllerView& view) const noexcept;
	// What an order says about the held part of `source`: nothing for the whole
	// stack, which the orders for whole slots move.
	CoopSession::HeldStackPart heldPart(const CoopSession::CoopInventorySlotSummary& source) const noexcept;
	void letGoOfInventorySource() noexcept;
	bool mayHold(const FullEngineCoopClientControllerView& view) const noexcept;
	bool heldSourceCurrent(const FullEngineCoopClientControllerView& view) const noexcept;
	void keepHeldItem(const FullEngineCoopClientControllerView& view) noexcept;
	bool inventoryRecipientCandidate(const FullEngineCoopClientControllerView& view,
		TacticalEntityId target) const noexcept;
	bool inventoryTransferCurrent(const FullEngineCoopClientControllerView& view) const noexcept;
	bool inventoryGroundViewCurrent(const FullEngineCoopClientControllerView& view) const noexcept;
	bool inventoryPickupContextCurrent(const FullEngineCoopClientControllerView& view) const noexcept;
	bool inventoryDropCandidate(const FullEngineCoopClientControllerView& view) const noexcept;

	void selectForInterrupt(const FullEngineCoopClientControllerView& view) noexcept;

	TacticalEntityId selectedActor_{};
	// The interrupt a merc was last selected for, and the selected merc while
	// they could act in it: a merc the player picks afterwards stays.
	std::uint64_t interruptWorldEpoch_ = 0;
	std::uint64_t interruptSerial_ = 0;
	TacticalEntityId interruptActor_{};
	bool interruptFocusDue_ = false;
	char destination_[11]{};
	std::uint64_t destinationWorldEpoch_ = 0;
	std::uint8_t destinationLength_ = 0;
	bool enteringDestination_ = false;
	// Stock action cursor for a grenade or a medical kit (one left-click).
	bool throwTargeting_ = false;
	bool aidTargeting_ = false;
	bool useTargeting_ = false;
	std::uint64_t actionWorldEpoch_ = 0;
	bool actionByHover_ = false;
	bool reverse_ = false;
	bool running_ = false;
	bool moveArmed_ = false;
	TacticalEntityId armedMoveActor_;
	std::uint64_t armedMoveEpoch_ = 0;
	std::uint64_t armedMoveTurn_ = 0;
	TacticalEntityId attackTarget_{};
	std::uint64_t attackWorldEpoch_ = 0;
	std::uint8_t attackAimTime_ = 1;
	bool attackAimStarting_ = false;
	std::uint8_t attackRounds_ = 0;
	bool attackRoundsLast_ = false;
	std::uint8_t attackBodyPart_ = 0;
	bool wheelRounds_ = false;
	bool spreadHeld_ = false;
	std::int32_t spreadStart_ = -1;
	std::int32_t spreadGrid_ = -1;
	std::int8_t spreadLevel_ = 0;
	std::array<std::int32_t, FireControlModel::MaximumSpreadLocations> spreadTiles_{};
	std::size_t spreadCount_ = 0;
	bool targetingAttack_ = false;
	bool meleeTargeting_ = false;
	std::int32_t attackTileGrid_ = -1;
	std::int8_t attackTileLevel_ = 0;
	void resetFireControl() noexcept;
	std::uint8_t orderedRounds(const FullEngineCoopClientControllerView& view) const noexcept;
	void gatherSpreadTile(std::int32_t grid) noexcept;
	TacticalEntityId doorActor_{};
	std::uint64_t doorWorldEpoch_ = 0;
	std::int32_t selectedDoorBaseGrid_ = -1;
	std::uint16_t selectedDoorStructureId_ = 0;
	bool selectedDoorOpen_ = false;
	bool selectingDoor_ = false;
	bool selectingFirstAid_ = false;
	TacticalEntityId firstAidMedic_{};
	TacticalEntityId firstAidPatient_{};
	CoopSession::PeerIdentity firstAidOwner_{};
	std::uint64_t firstAidSessionEpoch_ = 0;
	std::uint64_t firstAidBaselineId_ = 0;
	std::uint64_t firstAidWorldEpoch_ = 0;
	std::uint64_t firstAidInventoryRevision_ = 0;
	// The shown teammate (give mode) only; the held item stays.
	void clearInventoryRecipient() noexcept;
	// Another mode begins: a panel in the way closes, one that stands aside stays.
	void clearInventoryAway() noexcept;
	// The panel shows the merc who was just selected.
	void followSelection(const FullEngineCoopClientControllerView& view) noexcept;
	void showInventory(const FullEngineCoopClientControllerView& view,
		const CoopSession::CoopOwnerInventorySnapshot& inventory) noexcept;

	bool inventoryOpen_ = false;
	bool inventoryAside_ = false;
	TacticalEntityId inventoryActor_;
	// Owner stream that opened the modal; a different owner closes it.
	CoopSession::PeerIdentity inventoryOwner_{};
	std::uint64_t inventorySessionEpoch_ = 0;
	std::uint64_t inventoryBaselineId_ = 0;
	std::uint64_t inventoryWorldEpoch_ = 0;
	std::uint64_t inventorySourceRevision_ = 0;
	std::uint16_t inventorySourceSlot_ = 0xffff;
	std::uint8_t inventoryHeldCount_ = 0;
	std::uint8_t inventoryHeldObject_ = CoopSession::AnyObjectOfStack;
	// Held by holdItem, and what lay in the slot then.
	bool inventoryHeldStays_ = false;
	CoopSession::CoopInventorySlotSummary inventoryHeldSeen_{};
	std::uint64_t inventoryInspectedRevision_ = 0;
	std::uint16_t inventoryInspectedSlot_ = 0xffff;
	// The money asked for with takeMoney: its amount, the inventory it was asked
	// for and the slots that were empty then.
	std::uint32_t moneyTaken_ = 0;
	std::uint64_t moneyTakenRevision_ = 0;
	std::uint64_t moneyTakenFree_ = 0;
	void holdTakenMoney(const FullEngineCoopClientControllerView& view,
		const CoopSession::CoopOwnerInventorySnapshot& inventory) noexcept;
	// What hangs on stock's item cursor once an order is done: the rest of the
	// held stack that found no room, or what came off or made room, which the
	// authority puts in a slot that was empty.
	struct HeldAfter
	{
		std::uint64_t revision = 0;             // the inventory it was asked for; 0: nothing
		std::uint64_t free = 0;                 // the slots that were empty then
		std::uint16_t arrives = 0;
		std::uint8_t arriving = 0;
		std::uint16_t slot = 0xffff, item = 0;  // the held stack
		std::uint8_t held = 0, stack = 0;       // how many were held, of how many
		std::uint8_t object = CoopSession::AnyObjectOfStack;
		bool stays = false;                     // the order has nothing to do with what is held
		bool again = false;                     // refused: it hangs there as before
		bool asked = false;                     // the order is under way
	};
	HeldAfter heldAfter_{};
	void expectHeldRest(const CoopSession::CoopOwnerInventorySnapshot& inventory) noexcept;
	void expectArrival(const CoopSession::CoopOwnerInventorySnapshot& inventory,
		std::uint16_t item, std::uint8_t count) noexcept;
	void holdAfterOrder(const FullEngineCoopClientControllerView& view,
		const CoopSession::CoopOwnerInventorySnapshot& inventory) noexcept;
	TacticalEntityId inventoryRecipient_{};
	std::uint64_t inventoryRecipientRevision_ = 0;
	CoopSession::PeerIdentity inventoryTransferOwner_{};
	std::array<TacticalEntityId, CoopSession::MaximumCoopTacticalAssignedActors>
		inventoryTransferAssignments_{};
	std::size_t inventoryTransferAssignmentCount_ = 0;
	bool inventoryPickupOpen_ = false;
	TacticalWorldItemId inventoryGroundItem_{};
	// The item the last click in reach asked for, and what it was asked under.
	struct AskedItem
	{
		TacticalEntityId actor;
		std::int32_t grid = -1;
		std::uint64_t world = 0, revision = 0;
		TacticalWorldItemId item;
	};
	AskedItem askedItem_{};
	// The item a merc reaches for right now, and the one whose trap stock asks about.
	AskedItem reachedItem_{};
	AskedItem trappedItem_{};
	// Everything chosen from the same pile: a trap found on one of them asks too.
	std::array<TacticalWorldItemId, CoopSession::MaximumCoopGroundItems> reachedPile_{};
	std::size_t reachedPileCount_ = 0;
	std::uint64_t inventoryPickupRevision_ = 0;
	CoopSession::PeerIdentity inventoryPickupOwner_{};
	std::int32_t inventoryPickupGrid_ = -1;
	std::int8_t inventoryPickupLevel_ = -1;
	std::array<TacticalEntityId, CoopSession::MaximumCoopTacticalAssignedActors>
		inventoryPickupAssignments_{};
	std::size_t inventoryPickupAssignmentCount_ = 0;
	const char* inventoryNotice_ = "";
};

#endif
