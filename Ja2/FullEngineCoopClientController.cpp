#include "FullEngineCoopClientController.h"
#include "FullEngineCoopClientFirstAidPolicy.h"

#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>

#include <algorithm>

namespace
{
// The tile an item in the merc's reach lies on.
std::int32_t GroundItemGrid(const FullEngineCoopClientControllerView& view,
	const CoopSession::CoopOwnerInventorySnapshot& inventory,
	const CoopSession::CoopGroundItemSummary& item) noexcept
{
	return CoopSession::CoopGroundReachGrid(inventory.groundGrid, item.reach,
		view.snapshot->dimensions().columns, view.snapshot->dimensions().rows);
}

// Somebody of the team has noticed a booby trap on this item in reach.
bool KnownTrapIn(const CoopSession::CoopOwnerInventorySnapshot& inventory, TacticalWorldItemId item) noexcept
{
	return std::any_of(inventory.groundItems.begin(), inventory.groundItems.end(),
		[&](const auto& entry) { return entry.id == item && entry.knownTrapped; });
}

bool SupportedInventorySwapSlot(std::uint16_t slot) noexcept
{
	// Everything a merc wears, holds or carries. Native placement and projected
	// face compatibility remain authoritative.
	return slot < 55;
}

bool SupportedInventoryTransferSlot(std::uint16_t slot) noexcept
{
	// Giving worn equipment is a separate native flow, not an implicit unequip.
	return slot == 5 || slot == 6 || (slot >= 14 && slot < 55);
}

bool FirstAidIdlePose(const TacticalActorSnapshot& actor) noexcept
{
	if ((actor.presentation.flags & TacticalActorRenderPosePresent) == 0) return false;
	for (const std::uint16_t fidget : TacticalFidgetAnimations)
		if (actor.animation == fidget) return true;
	// Settled idle or stationary aim pose, matching the native first-aid gate.
	switch (actor.stance)
	{
		case TacticalStance::Standing:
			return actor.animation == TacticalMedicalIdleStandingAnimation ||
				actor.animation == TacticalMedicalAimRifleStandingAnimation ||
				actor.animation == TacticalMedicalAimDualStandingAnimation ||
				actor.animation == TacticalMedicalAimHipAnimation ||
				actor.animation == TacticalMedicalAfterPunchAnimation ||
				actor.animation == TacticalMedicalAfterKickAnimation ||
				actor.animation == TacticalMedicalAfterStabAnimation;
		case TacticalStance::Crouched:
			return actor.animation == TacticalMedicalIdleCrouchedAnimation ||
				actor.animation == TacticalMedicalAimRifleCrouchedAnimation ||
				actor.animation == TacticalMedicalAimDualCrouchedAnimation;
		case TacticalStance::Prone:
			return actor.animation == TacticalMedicalIdleProneAnimation ||
				actor.animation == TacticalMedicalAimRifleProneAnimation ||
				actor.animation == TacticalMedicalAimDualProneAnimation;
		default:
			return false;
	}
}

// Stock's turn-based last stride kept at a route's end (the authority's
// retained locomotion boundary): the merc stands exactly at its tile's centre
// (ConvertGridNoToCenterCellXY), where only the arrival puts a walking merc,
// in one of the kept strides of its stance. The begin accepts it like an idle
// pose; the client cannot see the out-of-AP marker, so the centre stands in.
bool FirstAidKeptStride(const TacticalActorSnapshot& actor, std::int32_t columns) noexcept
{
	if ((actor.presentation.flags & TacticalActorRenderPosePresent) == 0 || columns <= 0 || actor.grid < 0)
		return false;
	const bool stride = actor.stance == TacticalStance::Standing ?
		actor.animation == TacticalRetainedWalkingAnimation || actor.animation == TacticalRetainedRunningAnimation ||
			actor.animation == TacticalRetainedPistolRunningAnimation :
		actor.stance == TacticalStance::Prone && actor.animation == TacticalRetainedCrawlingAnimation;
	const std::int64_t half = TacticalWorldCellSize / 2;
	const std::int64_t centreX =
		(std::int64_t(actor.grid % columns) * TacticalWorldCellSize + half) * TacticalWorldCoordinateScale;
	const std::int64_t centreY =
		(std::int64_t(actor.grid / columns) * TacticalWorldCellSize + half) * TacticalWorldCoordinateScale;
	return stride && actor.presentation.worldXQ8 == centreX && actor.presentation.worldYQ8 == centreY;
}

// A patient only: someone who fell lies in the pose they fell in.
bool FirstAidFallenPose(const TacticalActorSnapshot& actor) noexcept
{
	if ((actor.presentation.flags & TacticalActorRenderPosePresent) == 0 ||
		actor.stance != TacticalStance::Prone) return false;
	for (const std::uint16_t fallen : TacticalFallenAnimations)
		if (actor.animation == fallen) return true;
	return false;
}

// Stock's OKLIFE: below it a merc lies unconscious and takes no orders.
constexpr int StandingLife = 15;

bool ValidView(const FullEngineCoopClientControllerView& view) noexcept
{
	return view.snapshot != nullptr &&
		view.snapshot->sector().loaded &&
		view.assignedActorCount <=
			CoopSession::MaximumCoopTacticalAssignedActors &&
		(view.assignedActorCount == 0 || view.assignedActors != nullptr);
}

bool HasMovementActionPoints(
	const FullEngineCoopClientControllerView& view,
	TacticalEntityId actorId) noexcept
{
	if (view.snapshot == nullptr) return false;
	const TacticalTurnSnapshot& turn = view.snapshot->turn();
	if (!turn.turnBased || !turn.inCombat) return true;
	const TacticalActorSnapshot* const actor = view.snapshot->find(actorId);
	return actor != nullptr && actor->actionPoints > 0;
}

bool MayActInInterrupt(
	const FullEngineCoopClientControllerView& view,
	TacticalEntityId actorId) noexcept
{
	const TacticalActorSnapshot* const actor = view.snapshot->find(actorId);
	return actor != nullptr && actor->interruptActionEligible && actor->life > 0;
}

TacticalEntityId FirstInterruptActor(
	const FullEngineCoopClientControllerView& view) noexcept
{
	for (std::size_t index = 0; index < view.assignedActorCount; ++index)
		if (MayActInInterrupt(view, view.assignedActors[index]))
			return view.assignedActors[index];
	return TacticalEntityId{};
}
}

const CoopSession::CoopOwnerInventorySnapshot*
FullEngineCoopClientControllerView::inventoryFor(TacticalEntityId actor) const noexcept
{
	if (!ValidView(*this) || resynchronizing || !ownerInventories) return nullptr;
	for (std::size_t index = 0; index < assignedActorCount; ++index)
		if (assignedActors[index] == actor)
		{
			const auto* inventory = ownerInventories[index];
			return inventory && inventory->actor == actor &&
				inventory->worldGeneration == snapshot->epoch() &&
				CoopSession::IsValidCoopOwnerInventorySnapshot(*inventory) ? inventory : nullptr;
		}
	return nullptr;
}

void FullEngineCoopClientController::synchronize(
	const FullEngineCoopClientControllerView& view) noexcept
{
	if (!ValidView(view))
	{
		selectedActor_ = TacticalEntityId{};
		// Back after a lost connection, an interrupt that still runs selects anew.
		interruptSerial_ = 0;
		interruptActor_ = TacticalEntityId{};
		cancelActionCursor();
		cancelDoorSelection();
		closeInventory();
		return;
	}

	selectForInterrupt(view);
	if (inventoryOpen_)
	{
		keepHeldItem(view);
		if (transferringInventory() && !inventoryTransferCurrent(view))
		{
			cancelInventoryTransfer();
			inventoryNotice_ = "Give cancelled: inventory, ownership or actor state changed";
		}
		const auto* inventory = view.inventoryFor(selectedActor_);
		if (!inventory || inventoryActor_ != selectedActor_ ||
			inventoryOwner_ != inventory->owner ||
			inventoryWorldEpoch_ != view.snapshot->epoch() ||
			inventorySessionEpoch_ != inventory->sessionEpoch ||
			inventoryBaselineId_ != inventory->baselineId) closeInventory();
		else
		{
			if (!mayHold(view) || inventorySourceRevision_ != inventory->inventoryRevision)
			{
				inventorySourceSlot_ = 0xffff;
				inventorySourceRevision_ = 0;
			}
			holdTakenMoney(view, *inventory);
			holdAfterOrder(view, *inventory);
		}
	}

	if (assignedAndPresent(view, selectedActor_))
	{
		if (!actionsEnabled(view))
		{
			cancelActionCursor();
			cancelDoorSelection();
		}
		else
		{
			if (targetingAttack_ &&
				view.snapshot->epoch() != attackWorldEpoch_)
				cancelAttackTargeting();
			else if (targetingAttack_ && attackTarget_.valid() &&
				!attackTargetCandidate(view, attackTarget_))
				// A lost target ends the lock and keeps the cursor, as moving
				// the cursor off it does in stock.
				clearAttackLock();
			if ((throwTargeting_ || aidTargeting_ || useTargeting_) && view.snapshot->epoch() != actionWorldEpoch_)
				cancelActionCursor();
			if (selectingDoor_ && !exactDoorSelectionCurrent(view))
				cancelDoorSelection();
		}
		return;
	}

	selectedActor_ = TacticalEntityId{};
	closeInventory();
	for (std::size_t index = 0; index < view.assignedActorCount; ++index)
	{
		const TacticalEntityId candidate = view.assignedActors[index];
		if (view.snapshot->find(candidate) == nullptr) continue;
		selectedActor_ = candidate;
		break;
	}
	cancelActionCursor();
	cancelDoorSelection();
}

void FullEngineCoopClientController::selectForInterrupt(
	const FullEngineCoopClientControllerView& view) noexcept
{
	const TacticalTurnSnapshot& turn = view.snapshot->turn();
	if (turn.interruptPhase != TacticalInterruptPhase::Active)
	{
		interruptFocusDue_ = false;
		return;
	}
	const bool begun = interruptSerial_ != turn.interruptSerial ||
		interruptWorldEpoch_ != view.snapshot->epoch();
	const bool finished = interruptActor_.valid() && interruptActor_ == selectedActor_ &&
		!MayActInInterrupt(view, selectedActor_);
	if (begun || finished)
	{
		// None while the interrupt is another player's.
		const TacticalEntityId actor = FirstInterruptActor(view);
		if (actor.valid() && selectActor(view, actor))
		{
			interruptWorldEpoch_ = view.snapshot->epoch();
			interruptSerial_ = turn.interruptSerial;
			interruptFocusDue_ = true;
		}
	}
	interruptActor_ = MayActInInterrupt(view, selectedActor_) ? selectedActor_ : TacticalEntityId{};
}

void FullEngineCoopClientController::hold(
	const FullEngineCoopClientControllerView& view) noexcept
{
	synchronize(view);
	cancelActionCursor();
	cancelDoorSelection();
	closeInventory();
}

bool FullEngineCoopClientController::ready(
	const FullEngineCoopClientControllerView& view) const noexcept
{
	return ValidView(view) && selectedActor_.valid() &&
		assignedAndPresent(view, selectedActor_);
}

bool FullEngineCoopClientController::actionsEnabled(
	const FullEngineCoopClientControllerView& view) const noexcept
{
	if (!ready(view) || view.resynchronizing ||
		view.outstandingCommandId != 0)
		return false;
	const TacticalActorSnapshot* const actor =
		view.snapshot->find(selectedActor_);
	if (actor == nullptr || !actor->active || !actor->inSector ||
		actor->life <= 0)
		return false;
	const TacticalTurnSnapshot& turn = view.snapshot->turn();
	if (turn.commandsBlocked) return false;
	switch (turn.interruptPhase)
	{
		case TacticalInterruptPhase::None:
			return !turn.turnBased || !turn.inCombat ||
				turn.activeTeam == actor->team;
		case TacticalInterruptPhase::Resolving:
			return false;
		case TacticalInterruptPhase::Active:
			return turn.turnBased && turn.inCombat &&
				turn.interruptSerial != 0 &&
				actor->interruptActionEligible;
	}
	return false;
}

bool FullEngineCoopClientController::activeModalWorldMatches(
	std::uint64_t worldEpoch) const noexcept
{
	return worldEpoch != 0 &&
		(!targetingAttack_ || attackWorldEpoch_ == worldEpoch) &&
		(!(throwTargeting_ || aidTargeting_ || useTargeting_) || actionWorldEpoch_ == worldEpoch) &&
		(!selectingDoor_ || doorWorldEpoch_ == worldEpoch) &&
		(!inventoryOpen_ || inventoryWorldEpoch_ == worldEpoch);
}

void FullEngineCoopClientController::cancelModalWorldMismatches(
	std::uint64_t worldEpoch) noexcept
{
	if (targetingAttack_ && attackWorldEpoch_ != worldEpoch)
		cancelAttackTargeting();
	if ((throwTargeting_ || aidTargeting_ || useTargeting_) && actionWorldEpoch_ != worldEpoch)
		cancelActionCursor();
	if (selectingDoor_ && doorWorldEpoch_ != worldEpoch)
		cancelDoorSelection();
	if (inventoryOpen_ && inventoryWorldEpoch_ != worldEpoch) closeInventory();
}

bool FullEngineCoopClientController::selectActor(
	const FullEngineCoopClientControllerView& view,
	TacticalEntityId actor) noexcept
{
	if (!assignedAndPresent(view, actor)) return false;
	cancelModalWorldMismatches(view.snapshot->epoch());
	const bool changed = actor != selectedActor_;
	selectedActor_ = actor;
	if (changed)
	{
		followSelection(view);
		cancelAttackTargeting();
		cancelDoorSelection();
	}
	return true;
}

bool FullEngineCoopClientController::selectNext(
	const FullEngineCoopClientControllerView& view) noexcept
{
	if (!ValidView(view) || view.assignedActorCount == 0) return false;
	std::size_t selectedIndex = 0;
	while (selectedIndex < view.assignedActorCount && view.assignedActors[selectedIndex] != selectedActor_)
		++selectedIndex;
	// Nobody selected: the first of them.
	const std::size_t from = selectedIndex == view.assignedActorCount ? 0 : selectedIndex + 1;
	for (std::size_t offset = 0; offset < view.assignedActorCount; ++offset)
		if (selectActor(view, view.assignedActors[(from + offset) % view.assignedActorCount])) return true;
	return false;
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::throwAt(
	const FullEngineCoopClientControllerView& view, std::int32_t grid, std::int8_t level) const noexcept
{
	if (!actionsEnabled(view) || view.snapshot == nullptr || !view.snapshot->dimensions().contains(grid) ||
		level < 0 || level > 1)
		return {};
	const TacticalActorSnapshot* const actor = view.snapshot->find(selectedActor_);
	if (actor == nullptr || !actor->active || !actor->inSector || actor->life <= 0 ||
		actor->loadout.primaryHand.item == 0 || actor->grid == grid)
		return {};
	return request(view, CoopSession::ThrowItemTacticalIntent{grid, level});
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::useHandItem(
	const FullEngineCoopClientControllerView& view, std::int32_t grid, std::int8_t level,
	HandItemQuestion question, std::uint8_t answer) const noexcept
{
	if (!actionsEnabled(view) || view.snapshot == nullptr || !view.snapshot->dimensions().contains(grid) ||
		level < 0 || level > 1 || !IsHandItemAnswer(question, answer))
		return {};
	const TacticalActorSnapshot* const actor = view.snapshot->find(selectedActor_);
	if (actor == nullptr || !actor->active || !actor->inSector || actor->life <= 0 ||
		actor->loadout.primaryHand.item == 0)
		return {};
	return request(view, CoopSession::UseHandItemTacticalIntent{grid, level, actor->loadout.primaryHand.item,
		question, answer});
}

bool FullEngineCoopClientController::beginActionCursor(
	const FullEngineCoopClientControllerView& view, ActionCursor kind, bool byHover) noexcept
{
	if (kind == ActionCursor::None || !actionsEnabled(view)) return false;
	clearInventoryAway();
	cancelDoorSelection();
	cancelActionCursor();
	actionByHover_ = byHover;
	if (kind == ActionCursor::Fire || kind == ActionCursor::Melee)
	{
		targetingAttack_ = true;
		meleeTargeting_ = kind == ActionCursor::Melee;
		attackTarget_ = TacticalEntityId{};
		attackTileGrid_ = -1;
		attackWorldEpoch_ = view.snapshot->epoch();
		resetFireControl();
		return true;
	}
	throwTargeting_ = kind == ActionCursor::Throw;
	aidTargeting_ = kind == ActionCursor::Aid;
	useTargeting_ = kind == ActionCursor::Use;
	actionWorldEpoch_ = view.snapshot->epoch();
	return true;
}

FullEngineCoopClientController::ActionCursor FullEngineCoopClientController::actionCursor() const noexcept
{
	if (targetingAttack_) return meleeTargeting_ ? ActionCursor::Melee : ActionCursor::Fire;
	if (throwTargeting_) return ActionCursor::Throw;
	if (aidTargeting_) return ActionCursor::Aid;
	if (useTargeting_) return ActionCursor::Use;
	return ActionCursor::None;
}

void FullEngineCoopClientController::cancelActionCursor() noexcept
{
	cancelAttackTargeting();
}

bool FullEngineCoopClientController::lockAttackTarget(
	const FullEngineCoopClientControllerView& view, TacticalEntityId target) noexcept
{
	if (!targetingAttack_ || !attackTargetCandidate(view, target)) return false;
	if (attackTarget_ != target)
	{
		attackTarget_ = target;
		attackTileGrid_ = -1;
		resetFireControl();
		attackAimStarting_ = !meleeTargeting_;
	}
	return true;
}

bool FullEngineCoopClientController::lockAttackTile(
	const FullEngineCoopClientControllerView& view, std::int32_t grid, std::int8_t level) noexcept
{
	if (!targetingAttack_ || meleeTargeting_ || !ValidView(view) || view.snapshot->epoch() != attackWorldEpoch_ ||
		!view.snapshot->dimensions().contains(grid) || level < 0 || level > 1)
		return false;
	const TacticalActorSnapshot* const actor = view.snapshot->find(selectedActor_);
	if (actor == nullptr || actor->grid == grid) return false;
	const bool same = attackTileGrid_ == grid && attackTileLevel_ == level;
	attackTileGrid_ = grid;
	attackTileLevel_ = level;
	attackTarget_ = TacticalEntityId{};
	if (!same)
	{
		resetFireControl();
		attackAimStarting_ = true;
	}
	return true;
}

void FullEngineCoopClientController::clearAttackLock() noexcept
{
	if (!targetingAttack_) return;
	attackTarget_ = TacticalEntityId{};
	attackTileGrid_ = -1;
	resetFireControl();
}

// Another shot starts as stock's cursor does: the first aim level, the rounds
// the authority proposes, and the wheel on the aim.
void FullEngineCoopClientController::resetFireControl() noexcept
{
	attackAimTime_ = 0;
	attackAimStarting_ = false;
	attackRounds_ = 0;
	attackRoundsLast_ = false;
	attackBodyPart_ = 0;
	wheelRounds_ = false;
}

void FullEngineCoopClientController::startAttackAim(std::uint8_t aim) noexcept
{
	if (!attackAimStarting() || aim > CoopSession::MaximumTacticalFirearmAimTime) return;
	attackAimTime_ = aim;
	attackAimStarting_ = false;
}

bool FullEngineCoopClientController::cycleAttackRounds(const AttackRoundsSteps& steps) noexcept
{
	if (!attackLocked() || meleeTargeting_ || steps.more == 0) return false;
	attackRounds_ = attackRoundsLast_ ? 1 : steps.more;
	attackRoundsLast_ = !attackRoundsLast_ && steps.moreIsLast;
	return true;
}

bool FullEngineCoopClientController::stepAttackRounds(int delta, const AttackRoundsSteps& steps) noexcept
{
	if (!attackLocked() || meleeTargeting_ || steps.more == 0 || (delta != 1 && delta != -1)) return false;
	attackRounds_ = delta > 0 ? steps.more : steps.fewer;
	attackRoundsLast_ = delta > 0 && steps.moreIsLast;
	return true;
}

void FullEngineCoopClientController::aimAtBodyPart(std::uint8_t part) noexcept
{
	attackBodyPart_ = targetingAttack_ && attackTarget_.valid() && part <= CoopSession::MaximumTacticalAimedBodyPart
		? part : 0;
}

// Rounds mean something in full auto only.
std::uint8_t FullEngineCoopClientController::orderedRounds(const FullEngineCoopClientControllerView& view) const noexcept
{
	const TacticalActorSnapshot* const actor = view.snapshot->find(selectedActor_);
	return actor != nullptr && FireControlModel::FullAutoMode(actor->weaponMode) ? attackRounds_ : 0;
}

bool FullEngineCoopClientController::beginSpread(
	const FullEngineCoopClientControllerView& view, std::int32_t grid, std::int8_t level) noexcept
{
	cancelSpread();
	if (!targetingAttack_ || meleeTargeting_ || !actionsEnabled(view) || view.snapshot->epoch() != attackWorldEpoch_ ||
		!view.snapshot->dimensions().contains(grid) || level < 0 || level > 1)
		return false;
	const TacticalActorSnapshot* const actor = view.snapshot->find(selectedActor_);
	if (actor == nullptr || !(FireControlModel::FullAutoMode(actor->weaponMode) ||
			FireControlModel::BurstMode(actor->weaponMode)))
		return false;
	spreadHeld_ = true;
	spreadStart_ = spreadGrid_ = grid;
	spreadLevel_ = level;
	return true;
}

void FullEngineCoopClientController::gatherSpreadTile(std::int32_t grid) noexcept
{
	for (std::size_t index = 0; index < spreadCount_; ++index)
		if (spreadTiles_[index] == grid) return;
	if (spreadCount_ < spreadTiles_.size()) spreadTiles_[spreadCount_++] = grid;
}

void FullEngineCoopClientController::dragSpread(
	const FullEngineCoopClientControllerView& view, std::int32_t grid) noexcept
{
	if (!spreadHeld_) return;
	if (!targetingAttack_ || view.snapshot == nullptr || view.snapshot->epoch() != attackWorldEpoch_)
	{
		cancelSpread();
		return;
	}
	const TacticalWorldDimensions dimensions = view.snapshot->dimensions();
	if (!dimensions.contains(grid)) return;
	spreadGrid_ = grid;
	const TacticalActorSnapshot* const shooter = view.snapshot->find(selectedActor_);
	if (shooter == nullptr || (spreadCount_ == 0 && grid == spreadStart_)) return;
	// Stock's AccumulateBurstLocation: whoever is on the tile, then whoever is
	// within two tiles of it, and the tile itself where there is nobody. It takes
	// anybody; here the players' own people are left out, as for a click, and so
	// is the tile they stand on.
	constexpr std::int32_t Range = 2;
	const std::int32_t row = grid / dimensions.columns, column = grid % dimensions.columns;
	const auto standing = [&](std::int32_t tile, bool own) noexcept {
		for (const TacticalActorSnapshot& actor : view.snapshot->actors())
			if (actor.grid == tile && actor.active && actor.inSector && actor.life > 0 &&
				(!actor.hostileToPlayerTeam && actor.team == shooter->team) == own)
				return true;
		return false;
	};
	bool found = standing(grid, false);
	if (found) gatherSpreadTile(grid);
	for (std::int32_t down = -Range; down <= Range; ++down)
		for (std::int32_t across = -Range; across <= Range; ++across)
		{
			const std::int32_t nearRow = row + down, nearColumn = column + across;
			if (nearRow < 0 || nearRow >= dimensions.rows || nearColumn < 0 || nearColumn >= dimensions.columns) continue;
			const std::int32_t tile = nearRow * dimensions.columns + nearColumn;
			if (!standing(tile, false)) continue;
			gatherSpreadTile(tile);
			found = true;
		}
	if (!found && !standing(grid, true)) gatherSpreadTile(grid);
}

void FullEngineCoopClientController::cancelSpread() noexcept
{
	spreadHeld_ = false;
	spreadStart_ = spreadGrid_ = -1;
	spreadCount_ = 0;
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::submitSpread(
	const FullEngineCoopClientControllerView& view, std::uint8_t rounds) noexcept
{
	if (!spreading() || !targetingAttack_ || meleeTargeting_ || !actionsEnabled(view) ||
		view.snapshot->epoch() != attackWorldEpoch_)
		return {};
	const TacticalActorSnapshot* const actor = view.snapshot->find(selectedActor_);
	if (actor == nullptr) return {};
	CoopSession::FireAtTileTacticalIntent payload;
	payload.level = spreadLevel_;
	payload.aimTime = attackAimTime_;
	// Without a price yet the rounds are those the drag began with, unless it has
	// gathered more tiles than that: then the authority counts them, and it picks
	// the tiles for its count itself.
	const bool fullAuto = FireControlModel::FullAutoMode(actor->weaponMode);
	const std::uint8_t counted = rounds != 0 || !fullAuto || attackRounds_ < spreadCount_ ? rounds : attackRounds_;
	payload.rounds = fullAuto ? counted : 0;
	payload.spreadCount = static_cast<std::uint8_t>(FireControlModel::PickSpreadTiles(spreadTiles_.data(), spreadCount_,
		counted != 0 ? counted : spreadCount_, payload.spread));
	// One tile gathered: stock fires every round at it.
	payload.grid = spreadCount_ == 1 ? spreadTiles_[0] : spreadGrid_;
	if (payload.grid == actor->grid) payload.grid = spreadTiles_[0];
	cancelAttackTargeting();
	return request(view, payload);
}

bool FullEngineCoopClientController::cycleAttackAim(std::uint8_t maximum) noexcept
{
	if (!attackLocked()) return false;
	const std::uint8_t top = meleeTargeting_ ? 1 : maximum < CoopSession::MaximumTacticalFirearmAimTime
		? maximum : static_cast<std::uint8_t>(CoopSession::MaximumTacticalFirearmAimTime);
	attackAimTime_ = attackAimTime_ >= top ? 0 : static_cast<std::uint8_t>(attackAimTime_ + 1);
	attackAimStarting_ = false;
	return true;
}

bool FullEngineCoopClientController::stepAttackAim(int delta, std::uint8_t maximum) noexcept
{
	if (!attackLocked() || (delta != 1 && delta != -1)) return false;
	const int top = meleeTargeting_ ? 1 : maximum < CoopSession::MaximumTacticalFirearmAimTime
		? maximum : static_cast<int>(CoopSession::MaximumTacticalFirearmAimTime);
	const int next = static_cast<int>(attackAimTime_) + delta;
	if (next < 0 || next > top) return false;
	attackAimTime_ = static_cast<std::uint8_t>(next);
	attackAimStarting_ = false;
	return true;
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::submitFireAtTile(
	const FullEngineCoopClientControllerView& view) noexcept
{
	if (!attackTileSelected() || meleeTargeting_ || !actionsEnabled(view) ||
		view.snapshot->epoch() != attackWorldEpoch_)
		return {};
	const TacticalActorSnapshot* const actor = view.snapshot->find(selectedActor_);
	if (actor == nullptr || !view.snapshot->dimensions().contains(attackTileGrid_)) return {};
	const CoopSession::FireAtTileTacticalIntent payload{attackTileGrid_, attackTileLevel_, attackAimTime_,
		orderedRounds(view)};
	cancelAttackTargeting();
	return request(view, payload);
}

void FullEngineCoopClientController::cancelAttackTargeting() noexcept
{
	attackTarget_ = TacticalEntityId{};
	attackWorldEpoch_ = 0;
	resetFireControl();
	cancelSpread();
	attackAimTime_ = 1;
	targetingAttack_ = false;
	meleeTargeting_ = false;
	attackTileGrid_ = -1;
	// One action cursor at a time: every cancel ends the throw and aid ones too.
	throwTargeting_ = false;
	aidTargeting_ = false;
	useTargeting_ = false;
	actionWorldEpoch_ = 0;
	actionByHover_ = false;
}

bool FullEngineCoopClientController::doorUsable(
	const FullEngineCoopClientControllerView& view, std::int32_t baseGrid) const noexcept
{
	if (!actionsEnabled(view)) return false;
	const TacticalDoorSnapshot* const door = view.snapshot->findDoor(baseGrid);
	return door != nullptr && doorCandidate(view, *door);
}

bool FullEngineCoopClientController::doorReachable(
	const FullEngineCoopClientControllerView& view, std::int32_t baseGrid) const noexcept
{
	if (!actionsEnabled(view)) return false;
	const TacticalDoorSnapshot* const door = view.snapshot->findDoor(baseGrid);
	return door != nullptr && doorCandidate(view, *door, false);
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::clickDoor(
	const FullEngineCoopClientControllerView& view, std::int32_t baseGrid) noexcept
{
	if (inventoryOpen() || targetingAttack_ || throwTargeting_ || aidTargeting_ || useTargeting_ ||
		selectingDoor_ || !doorReachable(view, baseGrid))
		return {};
	const TacticalDoorSnapshot* const door = view.snapshot->findDoor(baseGrid);
	return request(view, CoopSession::DoorOpenCloseTacticalIntent{door->baseGrid, door->structureId, !door->open});
}

bool FullEngineCoopClientController::openDoorMenu(
	const FullEngineCoopClientControllerView& view, std::int32_t baseGrid) noexcept
{
	if (!doorUsable(view, baseGrid)) return false;
	const TacticalDoorSnapshot* const door = view.snapshot->findDoor(baseGrid);
	if (door->open) return false;
	clearInventoryAway();
	cancelAttackTargeting();
	cancelDoorSelection();
	selectingDoor_ = true;
	doorActor_ = selectedActor_;
	doorWorldEpoch_ = view.snapshot->epoch();
	selectedDoorBaseGrid_ = door->baseGrid;
	selectedDoorStructureId_ = door->structureId;
	selectedDoorOpen_ = door->open;
	return true;
}

void FullEngineCoopClientController::cancelDoorSelection() noexcept
{
	doorActor_ = TacticalEntityId{};
	doorWorldEpoch_ = 0;
	selectedDoorBaseGrid_ = -1;
	selectedDoorStructureId_ = 0;
	selectedDoorOpen_ = false;
	selectingDoor_ = false;
}

FullEngineCoopClientIntentRequest
FullEngineCoopClientController::moveToGrid(
	const FullEngineCoopClientControllerView& view,
	std::int32_t grid,
	std::uint16_t movementMode) const noexcept
{
	if (!actionsEnabled(view) ||
		!HasMovementActionPoints(view, selectedActor_) ||
		view.snapshot == nullptr ||
		!view.snapshot->dimensions().contains(grid))
		return {};
	return request(view, CoopSession::MoveTacticalIntent{
		grid, movementMode, false});
}

FullEngineCoopClientIntentRequest
FullEngineCoopClientController::walkToExitGrid(
	const FullEngineCoopClientControllerView& view,
	std::int32_t grid,
	std::uint16_t movementMode) const noexcept
{
	if (!actionsEnabled(view) ||
		!HasMovementActionPoints(view, selectedActor_) ||
		view.snapshot == nullptr ||
		!view.snapshot->dimensions().contains(grid))
		return {};
	return request(view, CoopSession::MoveTacticalIntent{
		grid, movementMode, false, true});
}

bool FullEngineCoopClientController::moveArmed(
	const FullEngineCoopClientControllerView& view) const noexcept
{
	if (!moveArmed_ || view.snapshot == nullptr) return false;
	const TacticalTurnSnapshot& turn = view.snapshot->turn();
	return turn.turnBased && turn.inCombat && armedMoveActor_ == selectedActor_ &&
		armedMoveEpoch_ == view.snapshot->epoch() && armedMoveTurn_ == turn.serial;
}

bool FullEngineCoopClientController::confirmMove(
	const FullEngineCoopClientControllerView& view) noexcept
{
	if (view.snapshot == nullptr) return false;
	const TacticalTurnSnapshot& turn = view.snapshot->turn();
	if (!turn.turnBased || !turn.inCombat || moveArmed(view))
	{
		moveArmed_ = false;
		return true;
	}
	moveArmed_ = true;
	armedMoveActor_ = selectedActor_;
	armedMoveEpoch_ = view.snapshot->epoch();
	armedMoveTurn_ = turn.serial;
	return false;
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::face(
	const FullEngineCoopClientControllerView& view,
	std::uint8_t direction) const noexcept
{
	if (direction >= 8) return {};
	return request(view, CoopSession::FaceTacticalIntent{direction});
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::stance(
	const FullEngineCoopClientControllerView& view,
	CoopSession::TacticalIntentStance stanceValue) const noexcept
{
	if (!CoopSession::IsKnownTacticalIntentStance(stanceValue)) return {};
	return request(view, CoopSession::StanceTacticalIntent{stanceValue});
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::stop(
	const FullEngineCoopClientControllerView& view) const noexcept
{
	return request(view, CoopSession::StopTacticalIntent{});
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::endTurn(
	const FullEngineCoopClientControllerView& view) const noexcept
{
	if (view.snapshot == nullptr || !view.snapshot->turn().turnBased ||
		!view.snapshot->turn().inCombat)
		return {};
	const TacticalTurnSnapshot& turn = view.snapshot->turn();
	if (turn.interruptPhase == TacticalInterruptPhase::Active)
	{
		if (turn.interruptSerial == 0) return {};
		const CoopSession::PassInterruptTacticalIntent pass{turn.interruptSerial};
		if (!ready(view) || MayActInInterrupt(view, selectedActor_)) return request(view, pass);
		// Stock's D ends the interrupt whoever is selected, so it passes for
		// a merc who may act when the player looks at another.
		if (view.resynchronizing || view.outstandingCommandId != 0 ||
			turn.commandsBlocked || inventoryOpen())
			return {};
		FullEngineCoopClientIntentRequest output;
		output.actor = FirstInterruptActor(view);
		output.payload = pass;
		output.valid = output.actor.valid();
		return output;
	}
	// The end of the turn is nobody's own order: with the selected merc down it
	// goes in the name of one who stands, and otherwise in that merc's.
	FullEngineCoopClientIntentRequest output;
	const TacticalActorSnapshot* const selected = ready(view) ? view.snapshot->find(selectedActor_) : nullptr;
	if (selected != nullptr && selected->life < StandingLife && !view.resynchronizing &&
		view.outstandingCommandId == 0 && !turn.commandsBlocked && !inventoryOpen() && turn.activeTeam == selected->team &&
		turn.interruptPhase == TacticalInterruptPhase::None)
		for (std::size_t index = 0; index < view.assignedActorCount; ++index)
		{
			const TacticalActorSnapshot* const actor = view.snapshot->find(view.assignedActors[index]);
			if (actor == nullptr || !actor->active || !actor->inSector || actor->life < StandingLife) continue;
			output.actor = actor->id;
			output.payload = CoopSession::EndTurnTacticalIntent{};
			output.valid = true;
			return output;
		}
	return request(view, CoopSession::EndTurnTacticalIntent{});
}

std::uint64_t FullEngineCoopClientController::teammatesInterrupt(
	const FullEngineCoopClientControllerView& view) const noexcept
{
	if (!ValidView(view) || view.resynchronizing || view.outstandingCommandId != 0 || inventoryOpen()) return 0;
	const TacticalTurnSnapshot& turn = view.snapshot->turn();
	return turn.turnBased && turn.inCombat && !turn.commandsBlocked &&
		turn.interruptPhase == TacticalInterruptPhase::Active && !FirstInterruptActor(view).valid()
		? turn.interruptSerial : 0;
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::reload(
	const FullEngineCoopClientControllerView& view) const noexcept
{
	return request(view, CoopSession::ReloadTacticalIntent{});
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::cycleWeaponMode(
	const FullEngineCoopClientControllerView& view) const noexcept
{
	if (!actionsEnabled(view)) return {};
	const TacticalActorSnapshot* const actor = view.snapshot->find(selectedActor_);
	if (actor == nullptr || !actor->active || !actor->inSector || actor->life <= 0 ||
		actor->loadout.primaryHand.item == 0 || actor->weaponMode >= 10)
		return {};
	return request(view, CoopSession::CycleWeaponModeTacticalIntent{actor->weaponMode});
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::cycleScopeMode(
	const FullEngineCoopClientControllerView& view) const noexcept
{
	if (!actionsEnabled(view)) return {};
	const TacticalActorSnapshot* const actor = view.snapshot->find(selectedActor_);
	if (actor == nullptr || !actor->active || !actor->inSector || actor->life <= 0 ||
		actor->loadout.primaryHand.item == 0 || actor->sight > CoopSession::MaximumTacticalSight)
		return {};
	return request(view, CoopSession::CycleScopeModeTacticalIntent{actor->loadout.primaryHand.item, actor->sight});
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::toggleStealth(
	const FullEngineCoopClientControllerView& view) const noexcept
{
	if (!actionsEnabled(view)) return {};
	const TacticalActorSnapshot* const actor = view.snapshot->find(selectedActor_);
	if (actor == nullptr || !actor->active || !actor->inSector || actor->life <= 0) return {};
	return request(view, CoopSession::ToggleStealthTacticalIntent{actor->stealth});
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::traverse(
	const FullEngineCoopClientControllerView& view, bool window) const noexcept
{
	if (!actionsEnabled(view)) return {};
	const TacticalActorSnapshot* const actor = view.snapshot->find(selectedActor_);
	if (actor == nullptr || !actor->active || !actor->inSector || actor->life <= 0) return {};
	return request(view, CoopSession::TraverseTacticalIntent{window});
}

FullEngineCoopClientIntentRequest
FullEngineCoopClientController::beginFirstAid(
	const FullEngineCoopClientControllerView& view, TacticalEntityId target) const noexcept
{
	if (!actionsEnabled(view) || targetingAttack_ || selectingDoor_ ||
		!view.snapshot->dimensions().valid()) return {};
	const TacticalActorSnapshot* const medic = view.snapshot->find(selectedActor_);
	const TacticalActorSnapshot* const patient = view.snapshot->find(target);
	// The stock first-aid animation bank supports the four human merc bodies.
	if (medic == nullptr || patient == nullptr || medic->presentation.bodyType > 3 ||
		!medic->medicalStateValid() || !patient->medicalStateValid() ||
		medic->medicalService.providing || medic->medicalService.receivingCount != 0 ||
		patient->medicalService.providing || patient->medicalService.receivingCount != 0 ||
		medic->handMedicalKitPoints == 0 ||
		medic->life < 15 || !patient->active || !patient->inSector || patient->life <= 0 ||
		patient->hostileToPlayerTeam || patient->team != medic->team ||
		patient->level != medic->level ||
		// Stock's click rule (slice 10, G5); its refusals are the Screen's lines.
		!FullEngineCoopClientFirstAidPatientInNeed(patient->life, patient->maximumLife, patient->bleeding) ||
		!view.snapshot->dimensions().contains(medic->grid) ||
		!view.snapshot->dimensions().contains(patient->grid)) return {};
	// This is only a public presentation filter. Authority repeats native
	// adjacency/obstruction, skill, service, kit and exact-identity validation,
	// and walks a medic that does not stand beside the patient there first.
	return request(view, CoopSession::BeginFirstAidTacticalIntent{target});
}

bool FullEngineCoopClientController::firstAidAdjacent(
	const FullEngineCoopClientControllerView& view, TacticalEntityId target) const noexcept
{
	if (view.snapshot == nullptr || !view.snapshot->dimensions().valid()) return false;
	const TacticalActorSnapshot* const medic = view.snapshot->find(selectedActor_);
	const TacticalActorSnapshot* const patient = view.snapshot->find(target);
	if (medic == nullptr || patient == nullptr || patient->level != medic->level ||
		!view.snapshot->dimensions().contains(medic->grid) ||
		!view.snapshot->dimensions().contains(patient->grid)) return false;
	const std::int32_t columns = view.snapshot->dimensions().columns;
	const std::int32_t row = medic->grid / columns - patient->grid / columns;
	const std::int32_t column = medic->grid % columns - patient->grid % columns;
	// Native FindAdjacentGridEx uses cardinal action tiles for first aid, or
	// the medic's own tile when it treats itself.
	if (target == selectedActor_) return row == 0 && column == 0;
	const auto beside = [&](std::int32_t lyingRow, std::int32_t lyingColumn) {
		const std::int32_t rows = row - lyingRow, across = column - lyingColumn;
		return (rows == 0 && (across == -1 || across == 1)) || (across == 0 && (rows == -1 || rows == 1));
	};
	if (beside(0, 0)) return true;
	// Someone lying down also covers the tile before or behind them, and stock
	// treats them there too. Which one is in the body's structure, which the
	// client does not have: the authority decides, and walks the medic if needed.
	static constexpr std::int32_t rowStep[] = {-1, -1, 0, 1, 1, 1, 0, -1};
	static constexpr std::int32_t columnStep[] = {0, 1, 1, 1, 0, -1, -1, -1};
	if (patient->stance != TacticalStance::Prone || patient->direction >= 8) return false;
	const std::int32_t lyingRow = rowStep[patient->direction], lyingColumn = columnStep[patient->direction];
	return beside(lyingRow, lyingColumn) || beside(-lyingRow, -lyingColumn);
}

bool FullEngineCoopClientController::firstAidPosesSettled(
	const FullEngineCoopClientControllerView& view, TacticalEntityId target) const noexcept
{
	if (view.snapshot == nullptr || !view.snapshot->dimensions().valid()) return false;
	const std::int32_t columns = view.snapshot->dimensions().columns;
	const TacticalActorSnapshot* const medic = view.snapshot->find(selectedActor_);
	const TacticalActorSnapshot* const patient = view.snapshot->find(target);
	return medic != nullptr && patient != nullptr &&
		(FirstAidIdlePose(*medic) || FirstAidKeptStride(*medic, columns)) &&
		(FirstAidIdlePose(*patient) || FirstAidKeptStride(*patient, columns) || FirstAidFallenPose(*patient));
}

bool FullEngineCoopClientController::mercSettled(const FullEngineCoopClientControllerView& view) const noexcept
{
	if (view.snapshot == nullptr || !view.snapshot->dimensions().valid()) return false;
	const TacticalActorSnapshot* const merc = view.snapshot->find(selectedActor_);
	return merc != nullptr && (FirstAidIdlePose(*merc) || FirstAidKeptStride(*merc, view.snapshot->dimensions().columns));
}

FullEngineCoopClientIntentRequest
FullEngineCoopClientController::submitAimedFirearmAttack(
	const FullEngineCoopClientControllerView& view) noexcept
{
	if (!targetingAttack_ || meleeTargeting_ || !actionsEnabled(view) ||
		!attackTargetCandidate(view, attackTarget_))
		return {};
	const TacticalEntityId target = attackTarget_;
	const std::uint8_t aimTime = attackAimTime_;
	const std::uint8_t rounds = orderedRounds(view);
	const std::uint8_t bodyPart = attackBodyPart_;
	cancelAttackTargeting();
	return request(view, CoopSession::AimedFirearmAttackTacticalIntent{
		target, aimTime, rounds, bodyPart});
}

FullEngineCoopClientIntentRequest
FullEngineCoopClientController::submitMeleeAttack(
	const FullEngineCoopClientControllerView& view) noexcept
{
	if (!targetingAttack_ || !meleeTargeting_ || !actionsEnabled(view) ||
		!attackTargetCandidate(view, attackTarget_))
		return {};
	const TacticalEntityId target = attackTarget_;
	const bool aimed = attackAimTime_ != 0;
	const std::uint8_t bodyPart = attackBodyPart_;
	cancelAttackTargeting();
	return request(view, CoopSession::MeleeAttackTacticalIntent{target, aimed, bodyPart});
}

FullEngineCoopClientIntentRequest
FullEngineCoopClientController::submitDoorAction(
	const FullEngineCoopClientControllerView& view, std::uint8_t action) noexcept
{
	if (!selectingDoor_ || !actionsEnabled(view) || selectedDoorOpen_ ||
		!CoopSession::IsSupportedTacticalDoorAction(action) || !exactDoorSelectionCurrent(view))
		return {};
	const CoopSession::DoorActionTacticalIntent payload{
		selectedDoorBaseGrid_, selectedDoorStructureId_, action};
	cancelDoorSelection();
	return request(view, payload);
}

bool FullEngineCoopClientController::assignedAndPresent(
	const FullEngineCoopClientControllerView& view,
	TacticalEntityId actor) const noexcept
{
	if (!actor.valid() || !ValidView(view) ||
		view.snapshot->find(actor) == nullptr)
		return false;
	for (std::size_t index = 0; index < view.assignedActorCount; ++index)
		if (view.assignedActors[index] == actor) return true;
	return false;
}

bool FullEngineCoopClientController::attackTargetCandidate(
	const FullEngineCoopClientControllerView& view,
	TacticalEntityId target) const noexcept
{
	if (!target.valid() || target == selectedActor_ || !ValidView(view) ||
		!targetingAttack_ || view.snapshot->epoch() != attackWorldEpoch_)
		return false;
	const TacticalActorSnapshot* const actor =
		view.snapshot->find(selectedActor_);
	const TacticalActorSnapshot* const candidate = view.snapshot->find(target);
	if (actor == nullptr || candidate == nullptr || !candidate->active ||
		!candidate->inSector || candidate->life <= 0 || !candidate->hostileToPlayerTeam)
		return false;
	// As stock's melee cursor: any hostile on the merc's level; one farther
	// than a neighbouring tile is walked up to first (the authority's call).
	return !meleeTargeting_ || (candidate->level == actor->level && candidate->grid >= 0);
}

bool FullEngineCoopClientController::doorCandidate(
	const FullEngineCoopClientControllerView& view,
	const TacticalDoorSnapshot& door, bool adjacent) const noexcept
{
	if (!ValidView(view) || !view.snapshot->dimensions().valid() ||
		door.baseGrid < 0 || door.structureId == 0)
		return false;
	const TacticalActorSnapshot* const actor =
		view.snapshot->find(selectedActor_);
	if (actor == nullptr || !actor->active || !actor->inSector ||
		actor->life <= 0 || actor->level != 0 ||
		!view.snapshot->dimensions().contains(actor->grid) ||
		!view.snapshot->dimensions().contains(door.baseGrid))
		return false;
	if (!adjacent) return true;
	const std::int32_t columns = view.snapshot->dimensions().columns;
	const std::int32_t actorRow = actor->grid / columns;
	const std::int32_t actorColumn = actor->grid % columns;
	const std::int32_t doorRow = door.baseGrid / columns;
	const std::int32_t doorColumn = door.baseGrid % columns;
	const std::int32_t rowDistance = actorRow > doorRow
		? actorRow - doorRow : doorRow - actorRow;
	const std::int32_t columnDistance = actorColumn > doorColumn
		? actorColumn - doorColumn : doorColumn - actorColumn;
	return rowDistance + columnDistance <= 1;
}

bool FullEngineCoopClientController::exactDoorSelectionCurrent(
	const FullEngineCoopClientControllerView& view) const noexcept
{
	if (!selectingDoor_ || !ValidView(view) ||
		doorActor_ != selectedActor_ ||
		view.snapshot->epoch() != doorWorldEpoch_)
		return false;
	const TacticalDoorSnapshot* const door =
		view.snapshot->findDoor(selectedDoorBaseGrid_);
	return door != nullptr &&
		door->structureId == selectedDoorStructureId_ &&
		door->open == selectedDoorOpen_ && doorCandidate(view, *door);
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::request(
	const FullEngineCoopClientControllerView& view,
	const CoopSession::TacticalIntentPayload& payload) const noexcept
{
	if (!actionsEnabled(view) || inventoryOpen()) return {};
	FullEngineCoopClientIntentRequest output;
	output.actor = selectedActor_;
	output.payload = payload;
	output.valid = true;
	return output;
}

bool FullEngineCoopClientController::openInventory(
	const FullEngineCoopClientControllerView& view) noexcept
{
	synchronize(view);
	const auto* inventory = view.inventoryFor(selectedActor_);
	if (!ready(view) || view.resynchronizing || !inventory) return false;
	cancelAttackTargeting();
	cancelDoorSelection();
	closeInventory();
	showInventory(view, *inventory);
	return true;
}

void FullEngineCoopClientController::showInventory(const FullEngineCoopClientControllerView& view,
	const CoopSession::CoopOwnerInventorySnapshot& inventory) noexcept
{
	inventoryOpen_ = true;
	inventoryActor_ = selectedActor_;
	inventoryOwner_ = inventory.owner;
	inventoryWorldEpoch_ = view.snapshot->epoch();
	inventorySessionEpoch_ = inventory.sessionEpoch;
	inventoryBaselineId_ = inventory.baselineId;
}

void FullEngineCoopClientController::clearInventoryAway() noexcept
{
	if (inventoryAside_) return;
	closeInventory();
}

void FullEngineCoopClientController::followSelection(
	const FullEngineCoopClientControllerView& view) noexcept
{
	const bool follows = inventoryOpen_ && inventoryAside_;
	closeInventory();
	const auto* inventory = follows ? view.inventoryFor(selectedActor_) : nullptr;
	if (!inventory || view.resynchronizing) return;
	showInventory(view, *inventory);
}

void FullEngineCoopClientController::closeInventory() noexcept
{
	cancelInventoryTransfer();
	inventoryNotice_ = "";
	inventoryOpen_ = false;
	inventoryActor_ = {};
	inventoryOwner_ = {};
	inventorySessionEpoch_ = 0;
	inventoryBaselineId_ = 0;
	inventoryWorldEpoch_ = 0;
	inventorySourceSlot_ = 0xffff;
	inventorySourceRevision_ = 0;
	moneyTaken_ = 0;
	heldAfter_ = {};
}

bool FullEngineCoopClientController::selectInventorySource(
	const FullEngineCoopClientControllerView& view, std::uint16_t slot, std::uint8_t count,
	std::uint8_t object) noexcept
{
	synchronize(view);
	if (transferringInventory()) return false;
	const auto* inventory = view.inventoryFor(selectedActor_);
	if (!inventoryOpen_ || inventoryActor_ != selectedActor_ ||
		inventoryWorldEpoch_ != (view.snapshot ? view.snapshot->epoch() : 0) ||
		!actionsEnabled(view) || !inventory ||
		inventorySessionEpoch_ != inventory->sessionEpoch || inventoryBaselineId_ != inventory->baselineId ||
		!SupportedInventorySwapSlot(slot) || slot >= inventory->slots.size()) return false;
	const auto& item = inventory->slots[slot];
	if (item.slot != slot || item.support != CoopSession::CoopInventorySlotSupport::OrdinarySwappable ||
		item.item == 0 || item.count == 0 || count > item.count ||
		(object != CoopSession::AnyObjectOfStack && (count != 1 || object >= item.count))) return false;
	inventoryNotice_ = "";
	heldAfter_ = {};
	if (inventorySourceSlot_ == slot && inventorySourceRevision_ == inventory->inventoryRevision)
	{
		inventorySourceSlot_ = 0xffff;
		inventorySourceRevision_ = 0;
	}
	else
	{
		inventorySourceSlot_ = slot;
		inventorySourceRevision_ = inventory->inventoryRevision;
		inventoryHeldCount_ = count == 0 ? item.count : count;
		inventoryHeldObject_ = item.count == 1 ? CoopSession::AnyObjectOfStack : object;
		inventoryHeldStays_ = false;
	}
	return true;
}

bool FullEngineCoopClientController::holdItem(
	const FullEngineCoopClientControllerView& view, std::uint16_t slot, std::uint8_t count,
	std::uint8_t object, std::uint16_t item) noexcept
{
	synchronize(view);
	if (transferringInventory()) return false;
	const auto* inventory = view.inventoryFor(selectedActor_);
	if (!inventoryOpen_ || inventoryActor_ != selectedActor_ || !actionsEnabled(view) || !inventory ||
		inventoryWorldEpoch_ != view.snapshot->epoch() || inventorySessionEpoch_ != inventory->sessionEpoch ||
		inventoryBaselineId_ != inventory->baselineId || slot >= 55 || slot >= inventory->slots.size()) return false;
	const auto& there = inventory->slots[slot];
	if (there.slot != slot || there.item == 0 || there.count == 0 || count > there.count ||
		(item != 0 && there.item != item) ||
		(object != CoopSession::AnyObjectOfStack && (count != 1 || object >= there.count))) return false;
	inventoryNotice_ = "";
	heldAfter_ = {};
	inventorySourceSlot_ = slot;
	inventorySourceRevision_ = inventory->inventoryRevision;
	inventoryHeldCount_ = count == 0 ? there.count : count;
	inventoryHeldObject_ = there.count == 1 ? CoopSession::AnyObjectOfStack : object;
	inventoryHeldStays_ = true;
	inventoryHeldSeen_ = there;
	return true;
}

void FullEngineCoopClientController::letGoOfHeldItem() noexcept
{
	clearInventoryRecipient();
	letGoOfInventorySource();
	heldAfter_ = {};
	inventoryNotice_ = "";
}

// Every order of anybody nearby, and every pile that comes into reach, makes a new
// inventory of it. While the held item lies there as it did, stock's cursor keeps it.
void FullEngineCoopClientController::keepHeldItem(const FullEngineCoopClientControllerView& view) noexcept
{
	if (!inventoryHeldStays_ || inventorySourceSlot_ == 0xffff) return;
	const auto* inventory = view.inventoryFor(selectedActor_);
	if (!inventory || inventoryActor_ != selectedActor_ || inventorySourceSlot_ >= inventory->slots.size() ||
		inventory->slots[inventorySourceSlot_] != inventoryHeldSeen_) return;
	inventorySourceRevision_ = inventory->inventoryRevision;
	if (!transferringInventory()) return;
	if (const auto* recipient = view.inventoryFor(inventoryRecipient_)) inventoryRecipientRevision_ = recipient->inventoryRevision;
}

CoopSession::HeldStackPart FullEngineCoopClientController::heldPart(
	const CoopSession::CoopInventorySlotSummary& source) const noexcept
{
	if (inventoryHeldCount_ >= source.count && inventoryHeldObject_ == CoopSession::AnyObjectOfStack) return {};
	return {inventoryHeldCount_, inventoryHeldObject_};
}

void FullEngineCoopClientController::letGoOfInventorySource() noexcept
{
	inventorySourceSlot_ = 0xffff;
	inventorySourceRevision_ = 0;
}

void FullEngineCoopClientController::expectHeldRest(
	const CoopSession::CoopOwnerInventorySnapshot& inventory) noexcept
{
	heldAfter_ = {};
	if (inventorySourceSlot_ >= inventory.slots.size()) return;
	const auto& source = inventory.slots[inventorySourceSlot_];
	heldAfter_.revision = inventory.inventoryRevision;
	heldAfter_.slot = inventorySourceSlot_;
	heldAfter_.item = source.item;
	heldAfter_.held = inventoryHeldCount_;
	heldAfter_.stack = source.count;
	heldAfter_.object = inventoryHeldObject_;
}

void FullEngineCoopClientController::expectArrival(
	const CoopSession::CoopOwnerInventorySnapshot& inventory, std::uint16_t item, std::uint8_t count) noexcept
{
	heldAfter_.revision = inventory.inventoryRevision;
	heldAfter_.arrives = item;
	heldAfter_.arriving = count;
	heldAfter_.free = 0;
	for (std::size_t slot = 0; slot < inventory.slots.size() && slot < 64; ++slot)
		if (inventory.slots[slot].item == 0) heldAfter_.free |= std::uint64_t{1} << slot;
}

// The order is done once the inventory it was asked for has changed.
void FullEngineCoopClientController::holdAfterOrder(const FullEngineCoopClientControllerView& view,
	const CoopSession::CoopOwnerInventorySnapshot& inventory) noexcept
{
	if (heldAfter_.revision == 0) return;
	if (!actionsEnabled(view))
	{
		heldAfter_.asked = true;
		return;
	}
	const bool same = inventory.inventoryRevision == heldAfter_.revision;
	if (same && !heldAfter_.asked) return;
	const HeldAfter after = heldAfter_;
	heldAfter_ = {};
	// Answered, and nothing moved: it was refused.
	if (same && !after.again) return;
	if (inventorySourceSlot_ != 0xffff || transferringInventory()) return;
	const auto hold = [&](std::uint16_t slot, std::uint8_t count) noexcept {
		inventorySourceSlot_ = slot;
		inventorySourceRevision_ = inventory.inventoryRevision;
		inventoryHeldCount_ = count;
		inventoryHeldObject_ = CoopSession::AnyObjectOfStack;
		inventoryHeldStays_ = true;
		inventoryHeldSeen_ = inventory.slots[slot];
	};
	const auto ordinary = [&](std::size_t slot) noexcept {
		return SupportedInventorySwapSlot(static_cast<std::uint16_t>(slot)) &&
			inventory.slots[slot].support == CoopSession::CoopInventorySlotSupport::OrdinarySwappable;
	};
	for (std::size_t slot = 0; !same && after.arrives != 0 && slot < inventory.slots.size() && slot < 64; ++slot)
		if ((after.free >> slot & 1) != 0 && ordinary(slot) && inventory.slots[slot].item == after.arrives &&
			inventory.slots[slot].count == after.arriving) return hold(static_cast<std::uint16_t>(slot), after.arriving);
	if (after.slot >= inventory.slots.size() || !ordinary(after.slot)) return;
	const auto& rest = inventory.slots[after.slot];
	if (rest.item != after.item) return;
	if (after.stays || same)
	{
		if (rest.count != after.stack) return;
		hold(after.slot, after.held);
		inventoryHeldObject_ = after.object;
		return;
	}
	if (rest.count >= after.stack) return;
	const unsigned moved = after.stack - rest.count;
	if (moved < after.held) hold(after.slot, static_cast<std::uint8_t>(after.held - moved));
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::inventorySwap(
	const FullEngineCoopClientControllerView& view, std::uint16_t destinationSlot) noexcept
{
	synchronize(view);
	if (transferringInventory()) return {};
	const auto* inventory = view.inventoryFor(selectedActor_);
	if (!inventoryOpen_ || inventoryActor_ != selectedActor_ ||
		inventoryWorldEpoch_ != (view.snapshot ? view.snapshot->epoch() : 0) ||
		!actionsEnabled(view) || !inventory || inventorySourceRevision_ != inventory->inventoryRevision ||
		inventorySessionEpoch_ != inventory->sessionEpoch || inventoryBaselineId_ != inventory->baselineId ||
		!SupportedInventorySwapSlot(inventorySourceSlot_) || !SupportedInventorySwapSlot(destinationSlot) ||
		inventorySourceSlot_ >= inventory->slots.size() || destinationSlot >= inventory->slots.size() ||
		inventorySourceSlot_ == destinationSlot) return {};
	const auto& source = inventory->slots[inventorySourceSlot_];
	const auto& destination = inventory->slots[destinationSlot];
	if (source.slot != inventorySourceSlot_ || destination.slot != destinationSlot ||
		source.support != CoopSession::CoopInventorySlotSupport::OrdinarySwappable ||
		source.item == 0 || source.count == 0 ||
		destination.support == CoopSession::CoopInventorySlotSupport::UnsupportedComplex) return {};
	// Onto the same item the held ones join it; a part of a stack goes onto a
	// different item too, which then hangs on the cursor in its place.
	const CoopSession::HeldStackPart part = destination.item == source.item
		? CoopSession::HeldStackPart{inventoryHeldCount_, inventoryHeldObject_} : heldPart(source);
	FullEngineCoopClientIntentRequest result{selectedActor_,
		CoopSession::SwapInventorySlotsTacticalIntent{
			inventorySourceSlot_, destinationSlot, inventory->inventoryRevision, part}, true};
	expectHeldRest(*inventory);
	if (part.count != 0 && destination.item != 0 && destination.item != source.item)
		expectArrival(*inventory, destination.item, destination.count);
	// No cursor item is removed locally. Only the server's replacement can
	// change either slot; a lost or rejected command is never retried implicitly.
	inventorySourceSlot_ = 0xffff;
	inventorySourceRevision_ = 0;
	return result;
}

// A teammate's shot stops every order for a moment, and nobody lets go of what is on
// stock's cursor for that.
bool FullEngineCoopClientController::mayHold(const FullEngineCoopClientControllerView& view) const noexcept
{
	if (actionsEnabled(view)) return true;
	const TacticalActorSnapshot* const actor = inventoryHeldStays_ && ready(view) && !view.resynchronizing &&
		view.outstandingCommandId == 0 ? view.snapshot->find(selectedActor_) : nullptr;
	if (actor == nullptr || !actor->active || !actor->inSector || actor->life <= 0) return false;
	const TacticalTurnSnapshot& turn = view.snapshot->turn();
	return turn.commandsBlocked && turn.interruptPhase == TacticalInterruptPhase::None &&
		(!turn.turnBased || !turn.inCombat || turn.activeTeam == actor->team);
}

// What hangs on the cursor lies in its slot still, whatever it is.
bool FullEngineCoopClientController::heldSourceCurrent(
	const FullEngineCoopClientControllerView& view) const noexcept
{
	const auto* source = view.inventoryFor(selectedActor_);
	return inventoryOpen_ && inventoryActor_ == selectedActor_ && mayHold(view) && source &&
		inventoryWorldEpoch_ == view.snapshot->epoch() &&
		inventorySessionEpoch_ == source->sessionEpoch && inventoryBaselineId_ == source->baselineId &&
		inventorySourceRevision_ == source->inventoryRevision && inventorySourceSlot_ < source->slots.size() &&
		source->slots[inventorySourceSlot_].item != 0 && source->slots[inventorySourceSlot_].count != 0;
}

bool FullEngineCoopClientController::inventorySourceCurrent(
	const FullEngineCoopClientControllerView& view) const noexcept
{
	return actionsEnabled(view) && heldSourceCurrent(view) && SupportedInventorySwapSlot(inventorySourceSlot_) &&
		view.inventoryFor(selectedActor_)->slots[inventorySourceSlot_].support ==
			CoopSession::CoopInventorySlotSupport::OrdinarySwappable;
}

bool FullEngineCoopClientController::inventoryRecipientCandidate(
	const FullEngineCoopClientControllerView& view, TacticalEntityId target) const noexcept
{
	if (!(inventoryHeldStays_ ? heldSourceCurrent(view) : inventorySourceCurrent(view) &&
			SupportedInventoryTransferSlot(inventorySourceSlot_)) ||
		target == selectedActor_ || !assignedAndPresent(view, target)) return false;
	const auto* sourceInventory = view.inventoryFor(selectedActor_);
	const auto* targetInventory = view.inventoryFor(target);
	const auto* source = view.snapshot->find(selectedActor_);
	const auto* recipient = view.snapshot->find(target);
	// Stock shows the panel of anybody, and hatches it all over when the item cannot get
	// there from here; the server decides about every click on it.
	if (inventoryHeldStays_)
		return targetInventory && targetInventory->owner == sourceInventory->owner &&
			targetInventory->sessionEpoch == inventorySessionEpoch_ && targetInventory->baselineId == inventoryBaselineId_ &&
			source && recipient && recipient->active && recipient->inSector && recipient->life > 0 &&
			recipient->team == source->team && recipient->presentation.bodyType <= 3;
	if (!targetInventory || targetInventory->owner != sourceInventory->owner ||
		targetInventory->sessionEpoch != inventorySessionEpoch_ ||
		targetInventory->baselineId != inventoryBaselineId_ || !source || !recipient ||
		source->team != 0 || recipient->team != source->team || !recipient->active || !recipient->inSector ||
		source->life < 15 || recipient->life < 15 || source->level != recipient->level ||
		source->presentation.bodyType > 3 || recipient->presentation.bodyType > 3 ||
		source->medicalService.providing || source->medicalService.receivingCount ||
		recipient->medicalService.providing || recipient->medicalService.receivingCount ||
		!view.snapshot->dimensions().contains(source->grid) ||
		!view.snapshot->dimensions().contains(recipient->grid)) return false;
	const auto& turn = view.snapshot->turn();
	if (turn.interruptPhase == TacticalInterruptPhase::Resolving) return false;
	// During an active interrupt both actors spend AP, so the authority requires
	// each to be interrupt-eligible, exactly as for any other interrupt action.
	if (turn.interruptPhase == TacticalInterruptPhase::Active &&
		(!source->interruptActionEligible || !recipient->interruptActionEligible)) return false;
	// This is only a public-state preflight. The authority checks native LOS,
	// exact AP costs, animation readiness, pocket capacity and equipment rules.
	if (turn.turnBased && turn.inCombat && (source->actionPoints < 3 || recipient->actionPoints < 3)) return false;
	const std::int64_t columns = view.snapshot->dimensions().columns;
	const auto row = source->grid / columns - recipient->grid / columns;
	const auto column = source->grid % columns - recipient->grid % columns;
	return row * row + column * column <= 9;
}

bool FullEngineCoopClientController::inventoryTransferCurrent(
	const FullEngineCoopClientControllerView& view) const noexcept
{
	if (!transferringInventory() || !inventoryRecipientCandidate(view, inventoryRecipient_) ||
		view.assignedActorCount != inventoryTransferAssignmentCount_) return false;
	for (std::size_t index = 0; index < view.assignedActorCount; ++index)
		if (view.assignedActors[index] != inventoryTransferAssignments_[index]) return false;
	const auto* recipient = view.inventoryFor(inventoryRecipient_);
	return recipient && recipient->owner == inventoryTransferOwner_ &&
		recipient->inventoryRevision == inventoryRecipientRevision_;
}

bool FullEngineCoopClientController::selectInventoryRecipient(
	const FullEngineCoopClientControllerView& view, TacticalEntityId target) noexcept
{
	if ((transferringInventory() && !inventoryTransferCurrent(view)) ||
		!inventoryRecipientCandidate(view, target)) return false;
	inventoryRecipient_ = target;
	inventoryRecipientRevision_ = view.inventoryFor(target)->inventoryRevision;
	inventoryTransferOwner_ = view.inventoryFor(target)->owner;
	inventoryTransferAssignmentCount_ = view.assignedActorCount;
	for (std::size_t index = 0; index < view.assignedActorCount; ++index)
		inventoryTransferAssignments_[index] = view.assignedActors[index];
	inventoryNotice_ = "";
	return true;
}

bool FullEngineCoopClientController::cycleInventoryPanel(
	const FullEngineCoopClientControllerView& view) noexcept
{
	synchronize(view);
	if (!inventoryOpen_) return false;
	if (!transferringInventory() && !heldSourceCurrent(view))
	{
		// Nothing held: the next merc, his panel up.
		if (!selectNext(view)) return false;
		return openInventory(view);
	}
	if (!inventoryHeldStays_ && !SupportedInventoryTransferSlot(inventorySourceSlot_)) return false;
	const TacticalEntityId shown = transferringInventory() ? inventoryRecipient_ : selectedActor_;
	std::size_t current = 0;
	while (current < view.assignedActorCount && view.assignedActors[current] != shown) ++current;
	if (current == view.assignedActorCount) return false;
	for (std::size_t offset = 1; offset <= view.assignedActorCount; ++offset)
	{
		const TacticalEntityId candidate = view.assignedActors[(current + offset) % view.assignedActorCount];
		if (candidate == selectedActor_)
		{
			// Round to the holder: his own panel, the item still on the cursor.
			clearInventoryRecipient();
			inventoryNotice_ = "";
			return true;
		}
		if (selectInventoryRecipient(view, candidate)) return true;
	}
	return false;
}

void FullEngineCoopClientController::clearInventoryRecipient() noexcept
{
	inventoryRecipient_ = {};
	inventoryRecipientRevision_ = 0;
	inventoryTransferOwner_ = {};
	inventoryTransferAssignmentCount_ = 0;
	inventoryTransferAssignments_ = {};
}

void FullEngineCoopClientController::cancelInventoryTransfer() noexcept
{
	clearInventoryRecipient();
	inventorySourceSlot_ = 0xffff;
	inventorySourceRevision_ = 0;
	inventoryNotice_ = "Give cancelled; no items moved";
}

bool FullEngineCoopClientController::itemsAtFeet(
	const FullEngineCoopClientControllerView& view, std::int32_t grid) const noexcept
{
	return actionsEnabled(view) && !transferringInventory() &&
		(!inventoryOpen_ || inventorySourceSlot_ == 0xffff) && pileInReach(view, grid);
}

bool FullEngineCoopClientController::pileInReach(
	const FullEngineCoopClientControllerView& view, std::int32_t grid) const noexcept
{
	if (!ready(view) || view.resynchronizing) return false;
	const TacticalActorSnapshot* const actor = view.snapshot->find(selectedActor_);
	const auto* inventory = view.inventoryFor(selectedActor_);
	if (actor == nullptr || !actor->active || !actor->inSector || actor->life <= 0 || inventory == nullptr || grid < 0 ||
		inventory->groundGrid != actor->grid || inventory->groundLevel != actor->level) return false;
	const TacticalTurnSnapshot& turn = view.snapshot->turn();
	if (turn.turnBased && turn.inCombat && (turn.interruptPhase == TacticalInterruptPhase::Active
		? !actor->interruptActionEligible : turn.activeTeam != actor->team)) return false;
	return std::any_of(inventory->groundItems.begin(), inventory->groundItems.end(),
		[&](const auto& entry) { return GroundItemGrid(view, *inventory, entry) == grid; });
}

bool FullEngineCoopClientController::itemsNearby(
	const FullEngineCoopClientControllerView& view, std::int32_t grid) const noexcept
{
	if (!actionsEnabled(view) || transferringInventory() ||
		(inventoryOpen_ && inventorySourceSlot_ != 0xffff)) return false;
	const TacticalActorSnapshot* const actor = view.snapshot->find(selectedActor_);
	const auto* inventory = view.inventoryFor(selectedActor_);
	if (actor == nullptr || inventory == nullptr || grid < 0 || grid == actor->grid ||
		inventory->groundGrid != actor->grid || inventory->groundLevel != actor->level ||
		itemsAtFeet(view, grid)) return false;
	for (const auto& marker : inventory->nearbyLoot)
		if (marker.grid == grid && marker.level == actor->level) return true;
	return false;
}

bool FullEngineCoopClientController::itemsOnFurniture(
	const FullEngineCoopClientControllerView& view, std::int32_t grid) const noexcept
{
	const auto* inventory = ready(view) ? view.inventoryFor(selectedActor_) : nullptr;
	if (inventory == nullptr) return false;
	for (const auto& marker : inventory->nearbyLoot)
		if (marker.grid == grid) return marker.height != 0 || marker.inContainer;
	return false;
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::pickUpAtFeet(
	const FullEngineCoopClientControllerView& view, std::int32_t grid) noexcept
{
	synchronize(view);
	if (!itemsAtFeet(view, grid)) return {};
	const auto* inventory = view.inventoryFor(selectedActor_);
	// The same click again with nothing changed: the last item was refused, so
	// it is the next one's turn, and after the last one the first again.
	const bool again = askedItem_.actor == selectedActor_ && askedItem_.grid == grid &&
		askedItem_.world == inventory->worldGeneration && askedItem_.revision == inventory->inventoryRevision;
	TacticalWorldItemId first, next;
	for (const auto& entry : inventory->groundItems)
	{
		if (GroundItemGrid(view, *inventory, entry) != grid) continue;
		if (!first.valid()) first = entry.id;
		if (again && !next.valid() && askedItem_.item < entry.id) next = entry.id;
	}
	askedItem_ = {selectedActor_, grid, inventory->worldGeneration, inventory->inventoryRevision,
		next.valid() ? next : first};
	reachedItem_ = trappedItem_ = {};
	reachedPileCount_ = 0;
	if (KnownTrapIn(*inventory, askedItem_.item))
	{
		trappedItem_ = askedItem_;
		return {};
	}
	reachedItem_ = askedItem_;
	return {selectedActor_, CoopSession::PickupWorldItemTacticalIntent{askedItem_.item,
		CoopSession::PickupWorldItemAutoPlaceSlot, inventory->inventoryRevision}, true};
}

bool FullEngineCoopClientController::trapQuestion(const FullEngineCoopClientControllerView& view) noexcept
{
	const auto* inventory = ready(view) ? view.inventoryFor(selectedActor_) : nullptr;
	const auto current = [&](const AskedItem& asked) noexcept {
		return inventory != nullptr && asked.actor == selectedActor_ && asked.world == inventory->worldGeneration;
	};
	if (reachedItem_.item.valid())
	{
		if (!current(reachedItem_)) reachedItem_ = {};
		// The first news about what this merc carries and can reach says what
		// became of it: taken, gone off, or a trap they noticed in time.
		else if (inventory->inventoryRevision != reachedItem_.revision)
		{
			if (KnownTrapIn(*inventory, reachedItem_.item)) trappedItem_ = reachedItem_;
			for (std::size_t index = 0; !trappedItem_.item.valid() && index < reachedPileCount_; ++index)
				if (KnownTrapIn(*inventory, reachedPile_[index]))
				{
					trappedItem_ = reachedItem_;
					trappedItem_.item = reachedPile_[index];
				}
			reachedItem_ = {};
			reachedPileCount_ = 0;
		}
	}
	if (trappedItem_.item.valid() && (!current(trappedItem_) || !KnownTrapIn(*inventory, trappedItem_.item)))
		trappedItem_ = {};
	return trappedItem_.item.valid() && actionsEnabled(view);
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::answerTrapQuestion(
	const FullEngineCoopClientControllerView& view, bool yes) noexcept
{
	synchronize(view);
	const bool standing = trapQuestion(view);
	const AskedItem asked = trappedItem_;
	trappedItem_ = {};
	if (!standing || !yes) return {};
	return {selectedActor_, CoopSession::TrapAnswerTacticalIntent{asked.grid, asked.item,
		CoopSession::TrapAnswerDisarm}, true};
}

bool FullEngineCoopClientController::flaggedMineInReach(
	const FullEngineCoopClientControllerView& view, std::int32_t grid) const noexcept
{
	if (!actionsEnabled(view) || transferringInventory() ||
		(inventoryOpen_ && inventorySourceSlot_ != 0xffff)) return false;
	const TacticalActorSnapshot* const actor = view.snapshot->find(selectedActor_);
	const auto* inventory = view.inventoryFor(selectedActor_);
	if (actor == nullptr || inventory == nullptr || grid < 0 || inventory->groundGrid != actor->grid ||
		inventory->groundLevel != actor->level) return false;
	using Reach = CoopSession::CoopGroundReach;
	for (const Reach reach : {Reach::OwnTile, Reach::North, Reach::East, Reach::South, Reach::West})
		if ((inventory->minesInReach & (1u << static_cast<unsigned>(reach))) != 0 &&
			CoopSession::CoopGroundReachGrid(inventory->groundGrid, reach, view.snapshot->dimensions().columns,
				view.snapshot->dimensions().rows) == grid) return true;
	return false;
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::answerMine(
	const FullEngineCoopClientControllerView& view, std::int32_t grid, std::uint8_t answer) noexcept
{
	synchronize(view);
	if (!flaggedMineInReach(view, grid) || answer < CoopSession::TrapAnswerDisarm ||
		answer > CoopSession::TrapAnswerBlowUp) return {};
	return {selectedActor_, CoopSession::TrapAnswerTacticalIntent{grid, {}, answer}, true};
}

std::size_t FullEngineCoopClientController::pileAt(const FullEngineCoopClientControllerView& view, std::int32_t grid,
	std::array<std::uint8_t, CoopSession::MaximumCoopGroundItems>& entries) const noexcept
{
	if (!pileInReach(view, grid)) return 0;
	const auto* inventory = view.inventoryFor(selectedActor_);
	std::size_t count = 0;
	for (std::size_t index = 0; index < inventory->groundItems.size() && index < entries.size(); ++index)
		if (GroundItemGrid(view, *inventory, inventory->groundItems[index]) == grid)
			entries[count++] = static_cast<std::uint8_t>(index);
	return count;
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::pickUpPile(
	const FullEngineCoopClientControllerView& view, std::int32_t grid, std::uint64_t revision,
	std::uint64_t chosen) noexcept
{
	static_assert(CoopSession::MaximumCoopGroundItems <= 64, "a choice has one bit for every ground item");
	synchronize(view);
	if (!itemsAtFeet(view, grid)) return {};
	std::array<std::uint8_t, CoopSession::MaximumCoopGroundItems> entries{};
	const std::size_t count = pileAt(view, grid, entries);
	std::uint64_t there = 0;
	for (std::size_t index = 0; index < count; ++index) there |= std::uint64_t{1} << entries[index];
	const auto* inventory = view.inventoryFor(selectedActor_);
	if (chosen == 0 || (chosen & ~there) != 0 || inventory->inventoryRevision != revision) return {};
	// What has a known booby trap stays out of the order: its box asks once the rest
	// is taken, or at once when there is no rest.
	reachedItem_ = trappedItem_ = {};
	reachedPileCount_ = 0;
	TacticalWorldItemId trapped;
	for (std::size_t index = 0; index < count; ++index)
	{
		const std::uint64_t bit = std::uint64_t{1} << entries[index];
		if ((chosen & bit) == 0) continue;
		const TacticalWorldItemId item = inventory->groundItems[entries[index]].id;
		if (!KnownTrapIn(*inventory, item)) reachedPile_[reachedPileCount_++] = item;
		else
		{
			chosen &= ~bit;
			if (!trapped.valid()) trapped = item;
		}
	}
	const AskedItem asked{selectedActor_, grid, inventory->worldGeneration, inventory->inventoryRevision,
		trapped.valid() ? trapped : reachedPile_[0]};
	if (chosen == 0)
	{
		trappedItem_ = asked;
		return {};
	}
	reachedItem_ = asked;
	return {selectedActor_, CoopSession::PickupPileTacticalIntent{chosen, revision}, true};
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::useHeldItem(
	const FullEngineCoopClientControllerView& view) noexcept
{
	synchronize(view);
	if (!inventoryOpen_ || transferringInventory() || !inventorySourceCurrent(view))
		return {};
	const FullEngineCoopClientIntentRequest result = useInventoryItem(view, inventorySourceSlot_);
	if (!result) return {};
	inventorySourceSlot_ = 0xffff;
	inventorySourceRevision_ = 0;
	inventoryNotice_ = "";
	return result;
}

bool FullEngineCoopClientController::heldMoney(
	const FullEngineCoopClientControllerView& view, std::uint32_t& amount) const noexcept
{
	if (transferringInventory() || !inventorySourceCurrent(view)) return false;
	const auto& held = view.inventoryFor(selectedActor_)->slots[inventorySourceSlot_];
	if (held.statusKind != CoopSession::CoopInventoryStatusKind::Money) return false;
	amount = held.resourceTotal;
	return true;
}

bool FullEngineCoopClientController::moneyBoxAllowed(const FullEngineCoopClientControllerView& view) const noexcept
{
	const auto* inventory = view.inventoryFor(selectedActor_);
	return inventoryOpen_ && inventoryActor_ == selectedActor_ && inventory && view.snapshot &&
		inventoryWorldEpoch_ == view.snapshot->epoch() && inventorySessionEpoch_ == inventory->sessionEpoch &&
		inventoryBaselineId_ == inventory->baselineId && !transferringInventory() &&
		inventorySourceSlot_ == 0xffff && actionsEnabled(view);
}

std::uint32_t FullEngineCoopClientController::moneyIn(
	const FullEngineCoopClientControllerView& view, std::uint16_t slot) const noexcept
{
	const auto* inventory = view.inventoryFor(selectedActor_);
	if (!inventory || slot >= inventory->slots.size()) return 0;
	const auto& money = inventory->slots[slot];
	return money.slot == slot && money.item != 0 && SupportedInventorySwapSlot(slot) &&
		money.support == CoopSession::CoopInventorySlotSupport::OrdinarySwappable &&
		money.statusKind == CoopSession::CoopInventoryStatusKind::Money ? money.resourceTotal : 0;
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::takeMoney(
	const FullEngineCoopClientControllerView& view, std::uint16_t source, std::uint32_t amount) noexcept
{
	synchronize(view);
	if (!moneyBoxAllowed(view) || amount == 0 || amount % 10 != 0 ||
		(source == CoopSession::TakeMoneyFromAccount ? amount > CoopSession::MaximumTakenFromAccount
			: moneyIn(view, source) <= amount)) return {};
	const auto* inventory = view.inventoryFor(selectedActor_);
	moneyTaken_ = amount;
	moneyTakenRevision_ = inventory->inventoryRevision;
	moneyTakenFree_ = 0;
	for (std::size_t slot = 0; slot < inventory->slots.size() && slot < 64; ++slot)
		if (inventory->slots[slot].item == 0) moneyTakenFree_ |= std::uint64_t{1} << slot;
	inventoryNotice_ = "";
	return {selectedActor_, CoopSession::TakeMoneyTacticalIntent{source, amount, inventory->inventoryRevision}, true};
}

// The money that arrived in a pocket that was empty goes onto the item cursor.
void FullEngineCoopClientController::holdTakenMoney(const FullEngineCoopClientControllerView& view,
	const CoopSession::CoopOwnerInventorySnapshot& inventory) noexcept
{
	if (moneyTaken_ == 0 || inventory.inventoryRevision == moneyTakenRevision_ || !actionsEnabled(view)) return;
	const std::uint32_t amount = moneyTaken_;
	moneyTaken_ = 0;
	if (inventorySourceSlot_ != 0xffff || transferringInventory()) return;
	for (std::uint16_t slot = 0; slot < inventory.slots.size() && slot < 64; ++slot)
		if ((moneyTakenFree_ >> slot & 1) != 0 && moneyIn(view, slot) == amount)
		{
			inventorySourceSlot_ = slot;
			inventorySourceRevision_ = inventory.inventoryRevision;
			inventoryHeldCount_ = 1;
			inventoryHeldObject_ = CoopSession::AnyObjectOfStack;
			inventoryHeldStays_ = true;
			inventoryHeldSeen_ = inventory.slots[slot];
			return;
		}
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::depositHeldMoney(
	const FullEngineCoopClientControllerView& view) noexcept
{
	synchronize(view);
	std::uint32_t amount = 0;
	if (!heldMoney(view, amount)) return {};
	const FullEngineCoopClientIntentRequest result{selectedActor_, CoopSession::DepositMoneyTacticalIntent{
		inventorySourceSlot_, view.inventoryFor(selectedActor_)->inventoryRevision}, true};
	inventorySourceSlot_ = 0xffff;
	inventorySourceRevision_ = 0;
	inventoryNotice_ = "";
	return result;
}

bool FullEngineCoopClientController::passTarget(
	const FullEngineCoopClientControllerView& view, TacticalEntityId teammate) const noexcept
{
	if (!inventoryOpen_ || transferringInventory() || !actionsEnabled(view) ||
		!teammate.valid() || teammate == selectedActor_ || view.inventoryFor(teammate) == nullptr) return false;
	for (std::size_t index = 0; index < view.assignedActorCount; ++index)
		if (view.assignedActors[index] == teammate) return true;
	return false;
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::passHeldItem(
	const FullEngineCoopClientControllerView& view, TacticalEntityId teammate) noexcept
{
	synchronize(view);
	const std::uint16_t source = inventorySourceSlot_;
	if (!passTarget(view, teammate) || !inventorySourceCurrent(view)) return {};
	const auto* recipient = view.inventoryFor(teammate);
	const FullEngineCoopClientIntentRequest result{selectedActor_,
		CoopSession::TransferInventoryItemTacticalIntent{teammate, source,
			CoopSession::TransferInventoryItemAutoPlaceSlot, inventorySourceRevision_, recipient->inventoryRevision,
			heldPart(view.inventoryFor(selectedActor_)->slots[source])}, true};
	expectHeldRest(*view.inventoryFor(selectedActor_));
	// The object leaves the cursor with the click, as for a drop or a give.
	inventorySourceSlot_ = 0xffff;
	inventorySourceRevision_ = 0;
	inventoryNotice_ = "";
	return result;
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::giveHeldItem(
	const FullEngineCoopClientControllerView& view, TacticalEntityId target) noexcept
{
	synchronize(view);
	const std::uint16_t source = inventorySourceSlot_;
	if (!inventoryOpen_ || !actionsEnabled(view) || !target.valid() || target == selectedActor_ ||
		!inventorySourceCurrent(view) || !(source == 5 || source == 6 || (source >= 14 && source < 55)))
		return {};
	const FullEngineCoopClientIntentRequest result{selectedActor_,
		CoopSession::GiveItemTacticalIntent{target, source, inventorySourceRevision_,
			heldPart(view.inventoryFor(selectedActor_)->slots[source])}, true};
	// The object leaves the cursor with the click, as for a drop.
	inventorySourceSlot_ = 0xffff;
	inventorySourceRevision_ = 0;
	inventoryNotice_ = "";
	return result;
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::attachInventoryItem(
	const FullEngineCoopClientControllerView& view, std::uint16_t sourceSlot, std::uint16_t targetSlot) noexcept
{
	const auto* inventory = view.inventoryFor(selectedActor_);
	if (!inventory || sourceSlot == targetSlot || !actionsEnabled(view)) return {};
	const auto ordinary = [&](std::uint16_t slot) {
		for (const auto& summary : inventory->slots)
			if (summary.slot == slot)
				return summary.item != 0 && summary.support == CoopSession::CoopInventorySlotSupport::OrdinarySwappable;
		return false;
	};
	if (!ordinary(sourceSlot) || !ordinary(targetSlot)) return {};
	// A held object fitted onto another leaves the cursor (stock's item cursor),
	// and the rest of its stack stays there.
	std::uint8_t object = CoopSession::AnyObjectOfStack;
	if (sourceSlot == inventorySourceSlot_)
	{
		object = inventoryHeldObject_;
		expectHeldRest(*inventory);
		letGoOfInventorySource();
	}
	return {selectedActor_, CoopSession::AttachItemTacticalIntent{
		sourceSlot, targetSlot, inventory->inventoryRevision, object}, true};
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::itemBoxOrder(
	const FullEngineCoopClientControllerView& view, const ItemBoxOrder& order, std::uint16_t arrives,
	std::uint8_t arriving) noexcept
{
	synchronize(view);
	const auto* inventory = view.inventoryFor(selectedActor_);
	if (transferringInventory() || !inventory || !actionsEnabled(view) ||
		!IsStructurallyValidItemBoxOrder(order)) return {};
	const bool uses = order.heldSlot != NoItemBoxSlot;
	if (uses && (order.heldSlot != inventorySourceSlot_ || order.heldObject != inventoryHeldObject_ ||
			!inventorySourceCurrent(view))) return {};
	const FullEngineCoopClientIntentRequest result{selectedActor_,
		CoopSession::ItemBoxTacticalIntent{order, inventory->inventoryRevision}, true};
	heldAfter_ = {};
	const std::uint16_t source = inventorySourceSlot_;
	if (source != 0xffff) expectHeldRest(*inventory);
	heldAfter_.stays = source != 0xffff && !uses;
	heldAfter_.again = source != 0xffff;
	if (uses) letGoOfInventorySource();
	if (arrives != 0 && !heldAfter_.stays)
	{
		expectArrival(*inventory, arrives, arriving);
		// It may take the place of the held one, which all went into the other.
		if (uses && source < 64 && heldAfter_.held >= heldAfter_.stack) heldAfter_.free |= std::uint64_t{1} << source;
	}
	inventoryNotice_ = "";
	return result;
}

bool FullEngineCoopClientController::heldAmmunition(const FullEngineCoopClientControllerView& view) const noexcept
{
	return !transferringInventory() && inventorySourceCurrent(view) &&
		view.inventoryFor(selectedActor_)->slots[inventorySourceSlot_].statusKind ==
			CoopSession::CoopInventoryStatusKind::AmmoRounds;
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::reloadRobot(
	const FullEngineCoopClientControllerView& view, TacticalEntityId robot) noexcept
{
	synchronize(view);
	if (!heldAmmunition(view) || !robot.valid() || robot == selectedActor_) return {};
	const auto* target = view.snapshot->find(robot);
	if (!target || !target->active || !target->inSector || target->team != 0) return {};
	const FullEngineCoopClientIntentRequest result{selectedActor_, CoopSession::ReloadRobotTacticalIntent{
		robot, inventorySourceSlot_, inventoryHeldObject_, inventorySourceRevision_}, true};
	expectHeldRest(*view.inventoryFor(selectedActor_));
	letGoOfInventorySource();
	inventoryNotice_ = "";
	return result;
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::reloadRobotAgain(
	const FullEngineCoopClientControllerView& view, const CoopSession::ReloadRobotTacticalIntent& order,
	const CoopSession::CoopInventorySlotSummary& pocket) const noexcept
{
	const auto* const inventory = view.inventoryFor(selectedActor_);
	if (!inventory || !actionsEnabled(view) || pocket.item == 0 || order.sourceSlot >= inventory->slots.size() ||
		inventory->slots[order.sourceSlot] != pocket) return {};
	CoopSession::ReloadRobotTacticalIntent again = order;
	again.expectedInventoryRevision = inventory->inventoryRevision;
	return {selectedActor_, again, true};
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::useInventoryItem(
	const FullEngineCoopClientControllerView& view, std::uint16_t slot) noexcept
{
	const auto* inventory = view.inventoryFor(selectedActor_);
	if (!inventory || !actionsEnabled(view)) return {};
	for (const auto& summary : inventory->slots)
		if (summary.slot == slot && summary.item != 0 &&
			summary.support == CoopSession::CoopInventorySlotSupport::OrdinarySwappable)
			return {selectedActor_, CoopSession::UseItemTacticalIntent{slot, inventory->inventoryRevision}, true};
	return {};
}

FullEngineCoopClientIntentRequest FullEngineCoopClientController::unloadInventoryGun(
	const FullEngineCoopClientControllerView& view, std::uint16_t slot) noexcept
{
	const auto* inventory = view.inventoryFor(selectedActor_);
	if (!inventory || !actionsEnabled(view)) return {};
	for (const auto& summary : inventory->slots)
		if (summary.slot == slot && summary.item != 0 &&
			summary.support == CoopSession::CoopInventorySlotSupport::OrdinarySwappable)
			return {selectedActor_, CoopSession::UnloadGunTacticalIntent{slot, inventory->inventoryRevision}, true};
	return {};
}
