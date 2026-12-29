#include "DedicatedCoopAttack.h"
#include "DedicatedCoopRuntime.h"
#include "TacticalActor.h"
#include "TacticalActorAnimationState.h"
#include "TacticalActorEquipment.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "Items.h"
#include "SoldierRepository.h"
#include "Animation Control.h"
#include "TacticalActorPendingActionTypes.h"
#include "connect.h"

namespace
{
DedicatedCoopAttackState* bound = nullptr;
TacticalEntityId chainStarter;
// A walk-up that has not arrived after this many committed frames (two
// minutes at the default 60 frames a second) has stalled.
// Below the 3600 boundaries after which an unanswered order ends the session.
constexpr std::uint32_t ApproachFrameLimit = 3000;
// A gun (with its rounds), a melee weapon: a blade, a punching item, an empty
// hand, which punches (item NOTHING is of the punch class), or a gun set to the
// bayonet under it, whose rounds have no part in it; or throwing knives
// (with how many) or a rocket launcher.
bool NativeWeapon(const TacticalActor& actor, std::uint16_t& item,
	std::uint16_t& ammunition, bool& melee) noexcept
{
	const auto& hand = actor.inventory()[HANDPOS];
	melee = false;
	ammunition = 0;
	if (!hand.exists())
	{
		item = NOTHING;
		melee = Item[NOTHING].usItemClass == IC_PUNCH;
		return melee;
	}
	if (hand.usItem >= MAXITEMS) return false;
	item = hand.usItem;
	if (IsDedicatedCoopAimedWeapon(item) && Item[item].usItemClass != IC_GUN)
	{
		ammunition = hand.ubNumberOfObjects;
		return true;
	}
	if (hand.ubNumberOfObjects != 1) return false;
	if (Item[item].usItemClass == IC_BLADE || Item[item].usItemClass == IC_PUNCH)
		return melee = true;
	if (Item[item].usItemClass != IC_GUN) return false;
	if (actor.attackSelection().weaponMode() == WM_ATTACHED_BAYONET)
		return melee = DedicatedCoopMeleeWeapon(actor) < MAXITEMS;
	ammunition = hand[0]->data.gun.ubGunShotsLeft;
	return true;
}

// The launcher or the gun under the barrel fires its own rounds, which stock's
// EnoughAmmo has counted: the magazine of the rifle that holds it may be empty.
bool FiresFromUnderTheBarrel(const TacticalActor& actor) noexcept
{
	switch (actor.attackSelection().weaponMode())
	{
		case WM_ATTACHED_GL:
		case WM_ATTACHED_GL_BURST:
		case WM_ATTACHED_GL_AUTO:
		case WM_ATTACHED_UB:
		case WM_ATTACHED_UB_BURST:
		case WM_ATTACHED_UB_AUTO:
			return true;
		default:
			return false;
	}
}

// What a launch of this attack may leave from: the weapon in the hand, or the
// launcher under its barrel, by which stock names such a shot.
bool LaunchesFrom(const TacticalActor& actor, std::uint16_t item, std::uint16_t handItem) noexcept
{
	return item == handItem || (FiresFromUnderTheBarrel(actor) && item < MAXITEMS && Item[item].usItemClass == IC_LAUNCHER);
}

// Stock clears the rounds of full auto and the spread once the gun has fired.
// An attack that did not come leaves the order's on the merc, where the next
// attack of another kind would find them.
void ForgetUnfiredOrder(TacticalActor& actor) noexcept
{
	auto& fire = actor.fireControl();
	if (fire.autofiring()) fire.autofireShots() = 1;
	fire.autofireLastStep() = FALSE;
	fire.spreadIndex() = FALSE;
	actor.attackSelection().shotLocation() = AIM_SHOT_RANDOM;
}
}

bool IsDedicatedCoopAimedWeapon(std::uint16_t item) noexcept
{
	if (item >= MAXITEMS) return false;
	const UINT32 itemClass = Item[item].usItemClass;
	return itemClass == IC_GUN || itemClass == IC_THROWING_KNIFE ||
		(itemClass == IC_LAUNCHER && ItemIsRocketLauncher(item));
}

std::uint16_t DedicatedCoopMeleeWeapon(const TacticalActor& actor) noexcept
{
	const OBJECTTYPE& hand = actor.inventory()[HANDPOS];
	std::uint16_t item = hand.exists() ? hand.usItem : NOTHING;
	if (item >= MAXITEMS) return MAXITEMS;
	// The stock helper takes a plain pointer and only reads. Without a bayonet it
	// names the gun.
	if (Item[item].usItemClass == IC_GUN && actor.attackSelection().weaponMode() == WM_ATTACHED_BAYONET)
		item = TacticalActorEquipment::usedWeaponNumber(actor, const_cast<OBJECTTYPE*>(&hand));
	return item < MAXITEMS && (Item[item].usItemClass == IC_BLADE || Item[item].usItemClass == IC_PUNCH) ? item : MAXITEMS;
}

DedicatedCoopAttackState::~DedicatedCoopAttackState()
{ UnbindDedicatedCoopAttackState(*this); }
void DedicatedCoopAttackState::reset() noexcept
{
	occupied_ = false; sequence_ = world_ = 0; actor_ = {};
	handItem_ = strikeItem_ = ammunition_ = 0; roundCommitted_ = false; melee_ = launch_ = false;
	approaching_ = false; approachAction_ = approachDirection_ = 0;
	approachStrikeGrid_ = 0; approachFrames_ = 0;
	observedX_ = observedY_ = 0; observedAnimation_ = 0; observedDirection_ = 0;
	outcome_ = DedicatedCoopAttackOutcome::Untracked; failure_ = nullptr;
}
bool BindDedicatedCoopAttackState(DedicatedCoopAttackState& state) noexcept
{
	if (bound && bound != &state) return false;
	bound = &state;
	return true;
}
void UnbindDedicatedCoopAttackState(DedicatedCoopAttackState& state) noexcept
{ if (bound == &state) bound = nullptr; }
bool DedicatedCoopAttackPending() noexcept
{
	return bound && (bound->failure_ || (bound->occupied_ &&
		bound->outcome_ == DedicatedCoopAttackOutcome::Pending));
}

bool BeginDedicatedCoopAttack(std::uint64_t sequence, TacticalActor& actor) noexcept
{
	// Unbound seams leave ordinary single-player and legacy multiplayer alone.
	if (!bound) return true;
	if (bound->failure_ || bound->occupied_ || !IsDedicatedCoopProcess() ||
		is_networked || is_client || is_server) return false;
	const auto& world = CaptureJa2TacticalWorld();
	const auto id = GetJa2TacticalEntityId(actor);
	std::uint16_t item = 0, ammunition = 0;
	bool melee = false;
	if (!world.loaded || !world.worldGeneration || world.turn.pendingCombatActions != 0 || !id.valid() ||
		ResolveJa2TacticalEntity(id) != &actor || !actor.roster().active() ||
		!actor.roster().inSector() || !NativeWeapon(actor, item, ammunition, melee) ||
		(!melee && !ammunition && !FiresFromUnderTheBarrel(actor))) return false;
	bound->occupied_ = true; bound->sequence_ = sequence;
	bound->world_ = world.worldGeneration; bound->actor_ = id;
	bound->handItem_ = item; bound->ammunition_ = ammunition; bound->melee_ = melee;
	bound->strikeItem_ = melee ? DedicatedCoopMeleeWeapon(actor) : item;
	bound->launch_ = !melee && Item[item].usItemClass != IC_GUN;
	bound->outcome_ = DedicatedCoopAttackOutcome::Pending;
	return true;
}

bool BeginDedicatedCoopMeleeApproach(std::uint64_t sequence, TacticalActor& actor,
	std::int32_t strikeGrid, std::uint8_t direction) noexcept
{
	if (!bound) return true;
	if (!BeginDedicatedCoopAttack(sequence, actor)) return false;
	if (!bound->melee_) { bound->reset(); return false; }
	bound->approaching_ = true;
	bound->approachAction_ = Item[bound->strikeItem_].usItemClass == IC_BLADE
		? static_cast<std::uint8_t>(MERC_KNIFEATTACK) : static_cast<std::uint8_t>(MERC_PUNCH);
	bound->approachStrikeGrid_ = strikeGrid;
	bound->approachDirection_ = direction;
	bound->approachFrames_ = 0;
	return true;
}

void NoteDedicatedCoopMeleeArrival(TacticalActor& actor, bool began) noexcept
{
	if (!bound || !bound->occupied_ || !bound->approaching_ || bound->failure_ ||
		bound->outcome_ != DedicatedCoopAttackOutcome::Pending ||
		GetJa2TacticalEntityId(actor) != bound->actor_) return;
	// From here the native chain is this attack's, as for an adjacent strike.
	bound->approaching_ = false;
	if (!began) bound->outcome_ = DedicatedCoopAttackOutcome::Interrupted;
}

const char* UpdateDedicatedCoopMeleeApproach() noexcept
{
	if (!bound || !bound->occupied_ || !bound->approaching_ || bound->failure_ ||
		bound->outcome_ != DedicatedCoopAttackOutcome::Pending) return nullptr;
	const auto& world = CaptureJa2TacticalWorld();
	TacticalActor* const actor = world.loaded && world.worldGeneration == bound->world_
		? ResolveJa2TacticalEntity(bound->actor_) : nullptr;
	const char* why = nullptr;
	if (!actor) why = "merc gone";
	else
	{
		auto& pending = actor->pendingAction();
		const bool ours = pending.action() == bound->approachAction_ &&
			pending.secondaryData() == bound->approachStrikeGrid_ &&
			static_cast<std::uint8_t>(pending.tertiaryData()) == bound->approachDirection_;
		// Stock walks on while its route lasts (a door on the way, a tile wait)
		// unless a sighting or interrupt halted it ("no AP to finish the move",
		// which a new animation clears); a moving pose or a queued move is a
		// walk under way.
		const UINT16 animation = actor->animationPlayback().state();
		const UINT16 queued = actor->animationIntent().pendingAnimation();
		const bool moving = (animation < NUMANIMATIONSTATES && (gAnimControl[animation].uiFlags & ANIM_MOVING)) ||
			(queued < NUMANIMATIONSTATES && (gAnimControl[queued].uiFlags & ANIM_MOVING));
		const bool walking = !actor->movement().outOfActionPoints() &&
			(actor->pathing().pathIndex() < actor->pathing().pathSize() || actor->movement().delayed() || moving);
		if (!actor->roster().active() || !actor->roster().inSector() || actor->vitals().health() < OKLIFE)
			why = "merc down";
		else if (!ours) why = "cancelled";
		else if (!walking) why = "stopped";
		else if (++bound->approachFrames_ > ApproachFrameLimit) why = "stalled";
		if (ours && why) pending.clearAction();
	}
	if (why)
	{
		bound->approaching_ = false;
		bound->outcome_ = DedicatedCoopAttackOutcome::Interrupted;
	}
	return why;
}

void AbandonDedicatedCoopAttack(std::uint64_t sequence) noexcept
{
	if (!bound || !bound->occupied_ || bound->sequence_ != sequence) return;
	// A walk-up refused before its route started: the caller restored stock's
	// pending action, and no native chain began.
	if (bound->approaching_ && bound->outcome_ == DedicatedCoopAttackOutcome::Pending && !bound->failure_)
	{ bound->reset(); return; }
	// This is only the synchronous pre-fire HandleItem refusal. A native
	// completion already observed here is evidence that execution did mutate.
	if (bound->outcome_ != DedicatedCoopAttackOutcome::Pending)
	{ bound->failure_ = "refused native attack already completed"; return; }
	TacticalActor* actor = nullptr;
	if (!ResolveDedicatedCoopAttackOwner(actor) || !actor) return;
	std::uint16_t item = 0, ammunition = 0;
	bool melee = false;
	if (!NativeWeapon(*actor, item, ammunition, melee) || melee != bound->melee_ || item != bound->handItem_ ||
		ammunition != bound->ammunition_ || bound->roundCommitted_ || GetJa2PendingTacticalCombatActions() != 0 ||
		actor->animationActivity().turningToShoot())
	{ bound->failure_ = "refused native attack retained effects"; return; }
	bound->reset();
}

bool ResolveDedicatedCoopAttackOwner(TacticalActor*& actor) noexcept
{
	actor = nullptr;
	if (!bound || !bound->occupied_ ||
		bound->outcome_ != DedicatedCoopAttackOutcome::Pending) return false;
	if (bound->failure_) return true;
	// A merc still walking up owns no native chain yet; a chain ending now is
	// someone else's (an enemy's interrupt, militia in real time).
	if (bound->approaching_) return false;
	const auto& world = CaptureJa2TacticalWorld();
	const bool sameWorld = world.loaded && world.worldGeneration == bound->world_;
	if (sameWorld && (actor = ResolveJa2TacticalEntity(bound->actor_))) return true;
	actor = nullptr;
	// A recruit whose own blast or stray round hurts somebody of their group walks
	// out on the players with that whole group: stock takes the merc away and makes
	// a civilian of them, in the middle of the attack. That ends it.
	const TacticalActor* const place = sameWorld ? GetJa2SoldierRepository().resolve(bound->actor_.slot) : nullptr;
	if (place && !place->roster().active())
	{
		bound->outcome_ = bound->roundCommitted_
			? DedicatedCoopAttackOutcome::Completed : DedicatedCoopAttackOutcome::Interrupted;
		return false;
	}
	bound->failure_ = "native attack owner left its exact world or incarnation";
	return true;
}

bool ResolveDedicatedCoopAttackChainOwner(TacticalActor*& actor) noexcept
{
	if (!ResolveDedicatedCoopAttackOwner(actor)) return false;
	if (!actor) return true;
	const auto& intent = actor->animationIntent();
	const std::uint16_t pending = intent.hasPendingAnimation() ? intent.pendingAnimation() : NUMANIMATIONSTATES;
	if (!actor->animationActivity().turningToShoot() &&
		(pending >= NUMANIMATIONSTATES || (gAnimControl[pending].uiFlags & ANIM_ATTACK) == 0))
		return true;
	actor = nullptr;
	return false;
}

void NoteDedicatedCoopChainStarter(const TacticalActor& actor) noexcept
{
	chainStarter = GetJa2TacticalEntityId(actor);
}

TacticalActor* ResolveDedicatedCoopChainStarter() noexcept
{
	return chainStarter.valid() ? ResolveJa2TacticalEntity(chainStarter) : nullptr;
}

void ForgetDedicatedCoopChainStarter() noexcept
{
	chainStarter = {};
}

void CompleteDedicatedCoopAttack(TacticalActor& actor) noexcept
{
	if (!bound || !bound->occupied_ || bound->failure_ || bound->approaching_ ||
		bound->outcome_ != DedicatedCoopAttackOutcome::Pending) return;
	TacticalActor* exact = nullptr;
	const bool pending = ResolveDedicatedCoopAttackOwner(exact);
	if (bound->outcome_ != DedicatedCoopAttackOutcome::Pending) return;
	if (!pending || exact != &actor)
	{ bound->failure_ = "native attack completed for a different actor"; return; }
	if (GetJa2PendingTacticalCombatActions() != 0) return;
	// The knife is gone from the hand, and so is a launcher of one shot.
	if (bound->launch_ && bound->roundCommitted_)
	{
		bound->outcome_ = DedicatedCoopAttackOutcome::Completed;
		return;
	}
	std::uint16_t item = 0, ammunition = 0;
	bool melee = false;
	const bool sameWeapon = NativeWeapon(actor, item, ammunition, melee) && melee == bound->melee_ &&
		item == bound->handItem_;
	// The weapon can be knocked out of the hand before the attack is over: by an
	// enemy's hit in their interrupt, and then the attack just did not come, or by
	// the shooter's own blast, and then it did.
	if (!sameWeapon)
	{
		bound->outcome_ = bound->roundCommitted_
			? DedicatedCoopAttackOutcome::Completed : DedicatedCoopAttackOutcome::Interrupted;
		if (!bound->roundCommitted_) ForgetUnfiredOrder(actor);
		return;
	}
	if (ammunition > bound->ammunition_ ||
		(ammunition < bound->ammunition_ && !bound->roundCommitted_))
	{ bound->failure_ = "native attack weapon changed before completion"; return; }
	bound->outcome_ = bound->roundCommitted_
		? DedicatedCoopAttackOutcome::Completed : DedicatedCoopAttackOutcome::Interrupted;
	if (!bound->roundCommitted_) ForgetUnfiredOrder(actor);
}

bool DedicatedCoopAttackAwaitsStance(const TacticalActor& actor) noexcept
{
	TacticalActor* owner = nullptr;
	if (!ResolveDedicatedCoopAttackOwner(owner) || owner != &actor || GetJa2PendingTacticalCombatActions() != 0)
		return false;
	const auto& activity = actor.animationActivity();
	if (activity.turningToShoot() && activity.turningFromProneMode() != TURNING_FROM_PRONE_OFF) return true;
	const std::uint16_t pose = actor.animationPlayback().state();
	const bool weaponUp = activity.turningToShoot() && pose < NUMANIMATIONSTATES &&
		(gAnimControl[pose].uiFlags & ANIM_FIREREADY) != 0;
	return actor.animationIntent().hasPendingAnimation() && !weaponUp;
}

void DropDedicatedCoopAttack(TacticalActor& actor) noexcept
{
	actor.animationActivity().turningToShoot() = FALSE;
	TacticalActor* owner = nullptr;
	if (ResolveDedicatedCoopAttackOwner(owner) && owner == &actor) CompleteDedicatedCoopAttack(actor);
}

bool ObserveDedicatedCoopAttackAtRest() noexcept
{
	TacticalActor* actor = nullptr;
	if (!ResolveDedicatedCoopAttackOwner(actor) || !actor || bound->failure_ ||
		GetJa2PendingTacticalCombatActions() != 0) return false;
	const float x = actor->position().worldX(), y = actor->position().worldY();
	const std::uint16_t animation = actor->animationPlayback().state();
	const std::uint8_t direction = static_cast<std::uint8_t>(actor->position().direction());
	const bool still = bound->observedX_ == x && bound->observedY_ == y &&
		bound->observedAnimation_ == animation && bound->observedDirection_ == direction;
	bound->observedX_ = x; bound->observedY_ = y;
	bound->observedAnimation_ = animation; bound->observedDirection_ = direction;
	return still;
}

TacticalEntityId SettleDedicatedCoopStalledAttack() noexcept
{
	TacticalActor* actor = nullptr;
	if (!ResolveDedicatedCoopAttackOwner(actor) || !actor) return {};
	const TacticalEntityId attacker = bound->actor_;
	actor->animationActivity().turningFromProneMode() = TURNING_FROM_PRONE_OFF;
	DropDedicatedCoopAttack(*actor);
	return attacker;
}

void RecordDedicatedCoopAttackAmmunitionUse(TacticalActor& actor, std::uint16_t item) noexcept
{
	if (!bound || !bound->occupied_ || bound->outcome_ != DedicatedCoopAttackOutcome::Pending ||
		GetJa2TacticalEntityId(actor) != bound->actor_) return;
	TacticalActor* exact = nullptr;
	if (!ResolveDedicatedCoopAttackOwner(exact) || exact != &actor || item >= MAXITEMS || Item[item].usItemClass != IC_GUN)
	{ bound->failure_ = "native attack discharged a different weapon or actor"; return; }
	bound->roundCommitted_ = true;
}

void RecordDedicatedCoopAttackStrike(TacticalActor& actor, std::uint16_t item) noexcept
{
	if (!bound || !bound->occupied_ || bound->outcome_ != DedicatedCoopAttackOutcome::Pending ||
		GetJa2TacticalEntityId(actor) != bound->actor_) return;
	if (bound->approaching_)
	{ bound->failure_ = "native attack struck before its walk-up arrived"; return; }
	TacticalActor* exact = nullptr;
	if (!ResolveDedicatedCoopAttackOwner(exact) || exact != &actor || !bound->melee_ || item != bound->strikeItem_)
	{ bound->failure_ = "native attack struck with a different weapon or actor"; return; }
	bound->roundCommitted_ = true;
}

void RecordDedicatedCoopAttackLaunch(TacticalActor& actor, std::uint16_t item) noexcept
{
	if (!bound || !bound->occupied_ || bound->outcome_ != DedicatedCoopAttackOutcome::Pending ||
		GetJa2TacticalEntityId(actor) != bound->actor_) return;
	TacticalActor* exact = nullptr;
	if (!ResolveDedicatedCoopAttackOwner(exact) || exact != &actor || bound->melee_ ||
		!LaunchesFrom(actor, item, bound->handItem_))
	{ bound->failure_ = "native attack launched a different weapon or actor"; return; }
	bound->roundCommitted_ = true;
}

DedicatedCoopAttackOutcome CaptureDedicatedCoopAttackOutcome(
	std::uint64_t sequence, std::uint64_t world, TacticalEntityId actor) noexcept
{
	if (!bound) return DedicatedCoopAttackOutcome::Untracked;
	if (bound->failure_ || !bound->occupied_ || bound->sequence_ != sequence ||
		bound->world_ != world || bound->actor_ != actor)
		return DedicatedCoopAttackOutcome::Invalid;
	return bound->outcome_;
}
bool ReleaseDedicatedCoopAttack(
	std::uint64_t sequence, std::uint64_t world, TacticalEntityId actor) noexcept
{
	if (!bound) return true;
	const auto outcome = CaptureDedicatedCoopAttackOutcome(sequence, world, actor);
	if (outcome != DedicatedCoopAttackOutcome::Completed &&
		outcome != DedicatedCoopAttackOutcome::Interrupted) return false;
	bound->reset();
	return true;
}
