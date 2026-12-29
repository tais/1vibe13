#include "HandItemUse.h"

#include "TacticalActor.h"
#include "TacticalActorAnimationTransitions.h"
#include "TacticalActorCombatActions.h"
#include "TacticalActorConditions.h"
#include "TacticalActorDisease.h"
#include "TacticalActorExplosives.h"
#include "TacticalActorFieldOperations.h"
#include "TacticalActorInteractions.h"
#include "TacticalActorOrientation.h"
#include "TacticalActorSkills.h"
#include "TacticalActorStateFlags.h"
#include "TacticalWorldAdapter.h"
#include "TacticalEntityHost.h"
#include "DedicatedServerOptions.h"
#include "Animation Control.h"
#include "Explosion Control.h"
#include "GameSettings.h"
#include "Handle Items.h"
#include "Items.h"
#include "Isometric Utils.h"
#include "LOS.h"
#include "Overhead.h"
#include "PATHAI.H"
#include "Points.h"
#include "Queen Command.h"
#include "Rotting Corpses.h"
#include "SkillCheck.h"
#include "SoldierRepository.h"
#include "Sound Control.h"
#include "Structure Wrap.h"
#include "World Items.h"
#include "soldier profile type.h"
#include "strategicmap.h"
#include "structure.h"
#include "worlddef.h"
#include "worldman.h"

#include <array>
#include <cstddef>

namespace
{
// The answers of the mercs whose animation still has to reach stock's box. One
// each: a merc begins one use at a time.
struct HeldAnswer
{
	TacticalEntityId actor;
	HandItemQuestion question = HandItemQuestion::None;
	UINT8 answer = 0;
};
std::array<HeldAnswer, 64> gHeldAnswers{};

HeldAnswer* FindHeldAnswer(TacticalEntityId actor) noexcept
{
	for (HeldAnswer& held : gHeldAnswers)
		if (held.question != HandItemQuestion::None && held.actor == actor) return &held;
	return nullptr;
}

void ForgetAnswer(TacticalEntityId actor) noexcept
{
	if (HeldAnswer* const held = FindHeldAnswer(actor)) *held = {};
}

bool HoldAnswer(TacticalEntityId actor, HandItemQuestion question, UINT8 answer) noexcept
{
	ForgetAnswer(actor);
	HeldAnswer* place = nullptr;
	for (HeldAnswer& held : gHeldAnswers)
	{
		// A merc who died or left with an answer in hand leaves the place to others.
		if (held.question != HandItemQuestion::None && !ResolveJa2TacticalEntity(held.actor)) held = {};
		if (!place && held.question == HandItemQuestion::None) place = &held;
	}
	if (!place) return false;
	*place = {actor, question, answer};
	return true;
}

// HandItemWorks' first look: an item too worn to use. The dice that may break
// a worn one are for the use itself.
bool HandItemWornOut(const TacticalActor& merc, OBJECTTYPE& hand) noexcept
{
	const UINT16 item = hand.usItem;
	return ItemIsDamageable(item) && !ItemIsMine(item) && Item[item].usItemClass != IC_MEDKIT && !ItemIsGascan(item) &&
		!IsStructureConstructItem(item, merc.position().gridNo(), nullptr) && hand[0]->data.objectStatus < USABLE;
}

// Who stands there as far as the player knows: their own, or someone seen.
TacticalActor* SeenPersonAt(INT32 grid, INT8 level) noexcept
{
	const SoldierID id = WhoIsThere2(grid, level);
	if (id == NOBODY) return nullptr;
	TacticalActor* const person = GetJa2SoldierRepository().resolve(id);
	return person && person->roster().active() &&
		(person->roster().team() == gbPlayerNum || person->awareness().visibility() >= 0) ? person : nullptr;
}

bool CorpseOfUse(ROTTING_CORPSE* corpse) noexcept
{
	return corpse && (IsValidDecapitationCorpse(corpse) || IsValidGutCorpse(corpse) ||
		IsValidStripCorpse(corpse) || IsValidTakeCorpse(corpse));
}

// ArmBomb arms these without a detonator.
bool ArmsByItself(UINT16 item) noexcept
{
	return ItemIsMine(item) || item == TRIP_FLARE || item == TRIP_KLAXON || item == ACTION_ITEM || item == SWITCH;
}

// Ready, a walk first, or what stops it; `points` is the use itself, on top of
// the walk. Stock checks both together before the first step, and EnoughPoints
// always agrees outside turn-based combat.
void SettleReach(TacticalActor& merc, HandItemUsePlan& plan, HandItemReach reach, INT32 grid,
	TacticalActor* vehicle, INT32 points) noexcept
{
	INT16 walk = 0;
	plan.actionGrid = FindHandItemActionGrid(merc, grid, reach, vehicle, plan.direction, plan.usedGrid, walk);
	const INT32 cost = points + walk;
	if (!TileIsOutOfBounds(plan.actionGrid) && cost >= 0 && cost <= INT16_MAX) plan.cost = static_cast<INT16>(cost);
	plan.result = TileIsOutOfBounds(plan.actionGrid) ? HandItemUseResult::NoPath
		: cost < 0 || cost > INT16_MAX || !EnoughPoints(&merc, static_cast<INT16>(cost), 0, FALSE)
			? HandItemUseResult::TooFewPoints
		: plan.actionGrid == merc.position().gridNo() ? HandItemUseResult::Ready : HandItemUseResult::Walk;
}

HandItemUsePlan Stopped(HandItemUsePlan plan, HandItemUseKind kind, HandItemUseResult result) noexcept
{
	plan.kind = kind;
	plan.result = result;
	return plan;
}
}

HandItemQuestion BombBoxQuestion(const OBJECTTYPE& object) noexcept
{
	// The stock helpers take a plain pointer and only read.
	OBJECTTYPE* const bomb = const_cast<OBJECTTYPE*>(&object);
	if (!bomb->exists() || (bomb->fFlags & OBJECT_ARMED_BOMB) != 0) return HandItemQuestion::None;
	if (ItemIsRemoteTrigger(bomb->usItem)) return HandItemQuestion::TriggerFrequency;
	if (bomb->usItem == REMOTETRIGGER) return HandItemQuestion::None;
	const bool timed = HasAttachmentOfClass(bomb, AC_DETONATOR) != FALSE;
	const bool remote = HasAttachmentOfClass(bomb, AC_REMOTEDET) != FALSE;
	if (HasAttachmentOfClass(bomb, AC_DEFUSE))
		return timed ? HandItemQuestion::TimerAndDefuse :
			remote ? HandItemQuestion::RemoteAndDefuse : HandItemQuestion::None;
	return timed ? HandItemQuestion::Timer : remote ? HandItemQuestion::RemoteFrequency :
		ItemIsTripwire(bomb->usItem) ? HandItemQuestion::TripwireNetwork : HandItemQuestion::None;
}

bool HandItemAnswersComeWithTheOrder() noexcept
{
	const DedicatedServerOptions& options = GetDedicatedServerOptions();
	return options.enabled && options.mode == DedicatedServerMode::Coop;
}

bool TakeHandItemAnswer(const TacticalActor& merc, HandItemQuestion question, UINT8& answer) noexcept
{
	HeldAnswer* const held = FindHeldAnswer(GetJa2TacticalEntityId(merc));
	if (!held) return false;
	const HeldAnswer taken = *held;
	*held = {};
	if (taken.question != question) return false;
	answer = taken.answer;
	return true;
}

HandItemUsePlan PlanHandItemUse(TacticalActor& merc, INT32 grid, INT8 level) noexcept
{
	HandItemUsePlan plan;
	plan.level = level;
	if (merc.inventory().size() <= HANDPOS || TileIsOutOfBounds(grid)) return plan;
	OBJECTTYPE& hand = merc.inventory()[HANDPOS];
	if (!hand.exists() || hand.usItem >= MAXITEMS || hand.objectStack.empty()) return plan;
	const UINT16 item = hand.usItem;
	const UINT32 itemClass = Item[item].usItemClass;
	const UINT8 cursor = Item[item].ubCursor;
	// Weapons that fire or are thrown and first aid have orders of their own.
	if ((itemClass & (IC_GUN | IC_LAUNCHER | IC_THROWING_KNIFE | IC_THROWN | IC_GRENADE)) != 0 || itemClass == IC_MEDKIT)
		return plan;

	if (HasItemFlag(item, CAMERA))
	{
		// A picture is the one use that reaches across levels and distances.
		plan.kind = HandItemUseKind::Photo;
		if (HandItemWornOut(merc, hand)) return Stopped(plan, plan.kind, HandItemUseResult::Broken);
		plan.actionGrid = merc.position().gridNo();
		plan.usedGrid = grid;
		plan.cost = APBPConstants[AP_CAMERA];
		plan.result = !EnoughPoints(&merc, APBPConstants[AP_CAMERA], 0, FALSE) ? HandItemUseResult::TooFewPoints :
			SoldierTo3DLocationLineOfSightTest(&merc, grid, level, 0, TRUE, CALC_FROM_WANTED_DIR, TRUE)
				? HandItemUseResult::Ready : HandItemUseResult::Refused;
		return plan;
	}
	if (cursor == REMOTECURS && ItemHasXRay(item))
	{
		plan.kind = HandItemUseKind::XRay;
		if (HandItemWornOut(merc, hand)) return Stopped(plan, plan.kind, HandItemUseResult::Broken);
		plan.cost = APBPConstants[AP_USE_REMOTE];
		plan.actionGrid = plan.usedGrid = merc.position().gridNo();
		// ActivateXRayDevice takes the points and does nothing without batteries;
		// the player hears it instead.
		plan.result = ItemNeedsBatteries(item) && !FindAttachedBatteries(&hand) ? HandItemUseResult::Refused :
			!EnoughPoints(&merc, APBPConstants[AP_USE_REMOTE], 0, FALSE) ? HandItemUseResult::TooFewPoints :
			HandItemUseResult::Ready;
		return plan;
	}
	if (cursor == REMOTECURS)
	{
		plan.kind = HandItemUseKind::Remote;
		if (HandItemWornOut(merc, hand)) return Stopped(plan, plan.kind, HandItemUseResult::Broken);
		plan.question = BombBoxQuestion(hand);
		plan.cost = APBPConstants[AP_USE_REMOTE];
		plan.actionGrid = plan.usedGrid = merc.position().gridNo();
		plan.result = plan.question == HandItemQuestion::None && item != REMOTETRIGGER ? HandItemUseResult::NothingThere :
			!EnoughPoints(&merc, APBPConstants[AP_USE_REMOTE], 0, FALSE) ? HandItemUseResult::TooFewPoints :
			HandItemUseResult::Ready;
		return plan;
	}
	// Everything else is done at arm's length.
	if (level != merc.position().level()) return plan;

	TacticalActor* const person = SeenPersonAt(grid, level);
	// A body the team has not come across is not there to them.
	ROTTING_CORPSE* const lying = GetCorpseAtGridNo(grid, level);
	ROTTING_CORPSE* const corpse = lying && lying->def.bVisible == 1 ? lying : nullptr;
	const auto usable = [&](HandItemUseKind kind) noexcept {
		plan.kind = kind;
		if (!HandItemWornOut(merc, hand)) return true;
		plan.result = HandItemUseResult::Broken;
		return false;
	};

	if (ItemIsWirecutters(item) && !person && !corpse && level == FIRST_LEVEL && IsCuttableWireFenceAtGridNo(grid))
	{
		if (!usable(HandItemUseKind::CutFence)) return plan;
		// Stock's cutters see to a tripwire they know of first. Whoever comes from
		// afar cuts the fence over it there; here the box comes before the walk.
		if (FindWorldItemForTripwireInGridNo(grid, level, TRUE) != -1)
		{
			// One that was set off lies there until it blows up.
			if (gfExplosionQueueActive) return Stopped(plan, HandItemUseKind::DisarmWire, HandItemUseResult::Refused);
			plan.kind = HandItemUseKind::DisarmWire;
			plan.question = HandItemQuestion::DisarmTripwire;
			SettleReach(merc, plan, HandItemReach::BesidePerson, grid, nullptr, GetAPsToDisarmMine(&merc));
			if (plan.result == HandItemUseResult::Ready &&
				!EnoughPoints(&merc, plan.cost, APBPConstants[BP_DISARM_MINE], FALSE))
				plan.result = HandItemUseResult::TooFewPoints;
			plan.usedGrid = grid;
			return plan;
		}
		SettleReach(merc, plan, HandItemReach::BesidePerson, grid, nullptr, GetAPsToCutFence(&merc));
		return plan;
	}
	if (ItemIsToolkit(item))
	{
		if (!usable(HandItemUseKind::Repair)) return plan;
		UINT16 id = NOBODY;
		const UINT8 what = level == FIRST_LEVEL ? IsRepairableStructAtGridNo(grid, &id) : 0;
		TacticalActor* const machine = what == 1 || what == 2 ? GetJa2SoldierRepository().resolve(id) : nullptr;
		if (what == 0 || ((what == 1 || what == 2) && (!machine || machine->roster().team() != gbPlayerNum)))
			return plan;
		// In a fight stock kneels and mends nothing.
		if (IsJa2TacticalCombatActive()) return Stopped(plan, plan.kind, HandItemUseResult::Refused);
		SettleReach(merc, plan, HandItemReach::BesidePerson, grid, what == 2 ? machine : nullptr,
			GetAPsToBeginRepair(&merc));
		return plan;
	}
	if (ItemIsGascan(item))
	{
		plan.kind = HandItemUseKind::Refuel;
		UINT16 id = NOBODY;
		if (level != FIRST_LEVEL || !IsRefuelableStructAtGridNo(grid, &id)) return plan;
		TacticalActor* const vehicle = GetJa2SoldierRepository().resolve(id);
		if (!vehicle || vehicle->roster().team() != gbPlayerNum) return plan;
		SettleReach(merc, plan, HandItemReach::BesidePerson, grid, vehicle, GetAPsToRefuelVehicle(&merc));
		return plan;
	}
	if (ItemIsJar(item))
	{
		if (!usable(HandItemUseKind::TakeBlood) || !corpse) return plan;
		SettleReach(merc, plan, HandItemReach::BesidePerson, grid, nullptr, GetAPsToUseJar(&merc, grid));
		return plan;
	}
	const bool builds = IsStructureConstructItem(item, grid, &merc) != FALSE;
	const bool clears = IsStructureDeconstructItem(item, grid, &merc) != FALSE;
	if (builds || clears)
	{
		if (!usable(HandItemUseKind::Fortify)) return plan;
		if (level != FIRST_LEVEL) return Stopped(plan, plan.kind, HandItemUseResult::Refused);
		const bool stands = FindStructure(grid, STRUCTURE_GENERIC | STRUCTURE_WIREFENCE) != nullptr;
		if (stands ? !clears : !builds) return plan;
		if (!gGameExternalOptions.fFortificationAllowInHostileSector && gWorldSectorX > 0 && gWorldSectorY > 0 &&
			NumEnemiesInAnySector(gWorldSectorX, gWorldSectorY, gbWorldSectorZ) > 0)
			return Stopped(plan, plan.kind, HandItemUseResult::NoBuilding);
		// The merc who asks may stand there; they step aside first.
		if (!stands && grid != merc.position().gridNo() && !IsFortificationPossibleAtGridNo(grid))
			return Stopped(plan, plan.kind, HandItemUseResult::Refused);
		// It goes on over the turns, so any point left is enough to begin.
		SettleReach(merc, plan, HandItemReach::Beside, grid, nullptr, 0);
		plan.usedGrid = grid;
		if (plan.result == HandItemUseResult::Ready && IsJa2TacticalCombatActive() && merc.actionPoints().current() <= 0)
			plan.result = HandItemUseResult::TooFewPoints;
		return plan;
	}
	if (gGameExternalOptions.fAllowPrisonerSystem && HasItemFlag(item, HANDCUFFS))
	{
		if (!usable(HandItemUseKind::Handcuff) || !person) return plan;
		if (person == &merc || !TacticalActorConditions::canBeCaptured(*person))
			return Stopped(plan, plan.kind, HandItemUseResult::Refused);
		SettleReach(merc, plan, HandItemReach::BesidePerson, grid, nullptr, GetAPsToHandcuff(&merc, grid));
		return plan;
	}
	// A bomb goes to a person who stands there, and into the ground elsewhere;
	// the one who plants it stands on the spot by then.
	if (ItemCanBeAppliedToOthers(item) && cursor != AIDCURS && person && !(itemClass == IC_BOMB && person == &merc))
	{
		if (!usable(HandItemUseKind::Apply)) return plan;
		if ((person->status().flags() & (SOLDIER_VEHICLE | SOLDIER_ROBOT)) != 0)
			return Stopped(plan, plan.kind, HandItemUseResult::Refused);
		SettleReach(merc, plan, HandItemReach::BesidePerson, grid, nullptr, APBPConstants[AP_APPLYITEM]);
		return plan;
	}
	if (HasItemFlag(item, EMPTY_BLOOD_BAG))
	{
		if (!usable(HandItemUseKind::DrawBlood) || !person) return plan;
		if (person == &merc || !TacticalActorConditions::canDonateBlood(*person))
			return Stopped(plan, plan.kind, HandItemUseResult::Refused);
		SettleReach(merc, plan, HandItemReach::BesidePerson, grid, nullptr, APBPConstants[AP_FILLBLOODBAG]);
		return plan;
	}
	if (HasItemFlag(item, MEDICAL_SPLINT))
	{
		if (!usable(HandItemUseKind::Splint) || !person) return plan;
		const bool doctor = gGameOptions.fNewTraitSystem ? NUM_SKILL_TRAITS(&merc, DOCTOR_NT) > 0 : EffectiveMedical(&merc) >= 50;
		if (person == &merc || !doctor || !TacticalActorDisease::canReceiveSplint(*person))
			return Stopped(plan, plan.kind, HandItemUseResult::Refused);
		SettleReach(merc, plan, HandItemReach::BesidePerson, grid, nullptr, APBPConstants[AP_APPLYITEM]);
		return plan;
	}
	if (ItemIsCanAndString(item))
	{
		if (!usable(HandItemUseKind::AttachCan) || level != FIRST_LEVEL || !FindStructure(grid, STRUCTURE_ANYDOOR))
			return plan;
		SettleReach(merc, plan, HandItemReach::Door, grid, nullptr, APBPConstants[AP_ATTACH_CAN]);
		plan.usedGrid = grid;
		return plan;
	}
	const bool detonator = HasAttachmentOfClass(&hand, AC_DETONATOR | AC_REMOTEDET | AC_DEFUSE) != FALSE;
	if (itemClass == IC_BOMB || cursor == BOMBCURS || (cursor == INVALIDCURS && detonator))
	{
		if (!usable(HandItemUseKind::PlantBomb)) return plan;
		if ((hand.fFlags & OBJECT_ARMED_BOMB) != 0)
			return Stopped(plan, plan.kind, HandItemUseResult::AlreadyArmed);
		plan.question = BombBoxQuestion(hand);
		if (plan.question == HandItemQuestion::None && (detonator || !ArmsByItself(item)))
			return Stopped(plan, plan.kind, HandItemUseResult::NoDetonator);
		SettleReach(merc, plan, HandItemReach::OntoTile, grid, nullptr,
			ItemIsMine(item) ? GetAPsToPlantMine(&merc) : GetAPsToDropBomb(&merc));
		return plan;
	}
	if (itemClass == IC_BLADE)
	{
		if (!usable(HandItemUseKind::Corpse)) return plan;
		if (person && person != &merc) return Stopped(plan, plan.kind, HandItemUseResult::Refused);
		if (!CorpseOfUse(corpse)) return plan;
		plan.question = HandItemQuestion::CorpseUse;
		INT16 cost = 0;
		plan.actionGrid = FindMeleeActionGrid(merc, grid, true, plan.direction, plan.usedGrid, cost);
		if (!TileIsOutOfBounds(plan.actionGrid)) plan.cost = cost;
		plan.result = TileIsOutOfBounds(plan.actionGrid) ? HandItemUseResult::NoPath :
			!EnoughPoints(&merc, cost, 0, FALSE) ? HandItemUseResult::TooFewPoints :
			plan.actionGrid == merc.position().gridNo() ? HandItemUseResult::Ready : HandItemUseResult::Walk;
		return plan;
	}
	return plan;
}

bool HandItemAnswerPossible(const HandItemUsePlan& plan, UINT8 answer) noexcept
{
	if (!IsHandItemAnswer(plan.question, answer)) return false;
	if (plan.kind != HandItemUseKind::Corpse) return true;
	ROTTING_CORPSE* const corpse = GetCorpseAtGridNo(plan.usedGrid, plan.level);
	if (!corpse) return false;
	return (answer == 1 ? IsValidDecapitationCorpse(corpse) : answer == 2 ? IsValidGutCorpse(corpse) :
		answer == 3 ? IsValidStripCorpse(corpse) : IsValidTakeCorpse(corpse)) != FALSE;
}

bool BeginHandItemUse(TacticalActor& merc, const HandItemUsePlan& plan, UINT8 answer) noexcept
{
	if (plan.result != HandItemUseResult::Ready || !HandItemAnswerPossible(plan, answer)) return false;
	const TacticalEntityId actor = GetJa2TacticalEntityId(merc);
	ForgetAnswer(actor);
	// The first lines of HandleItem.
	merc.pendingAction().clearAction();
	merc.attackSelection().weapon() = merc.inventory()[HANDPOS].usItem;
	if (!HandItemWorks(&merc, HANDPOS)) return true;  // it broke in their hands, and they say so
	if (plan.question != HandItemQuestion::None && !HoldAnswer(actor, plan.question, answer)) return false;
	// Some of the animations look here for the tile they work on: the bomb, the
	// detonator and the fuel can.
	merc.pendingAction().secondaryData() = plan.usedGrid;

	bool began = false;
	switch (plan.kind)
	{
		case HandItemUseKind::CutFence:
			began = TacticalActorFieldOperations::beginFenceCutting(merc, plan.usedGrid, plan.direction);
			break;
		case HandItemUseKind::DisarmWire:
		{
			UINT8 yes = 0;
			const INT32 wire = FindWorldItemForTripwireInGridNo(plan.usedGrid, plan.level, TRUE);
			if (wire < 0 || !TakeHandItemAnswer(merc, plan.question, yes)) break;
			// beginTripwireDisarm, whose box is answered already. Stock crouches a
			// standing merc and leaves the wire for the next click.
			if (gAnimControl[merc.animationPlayback().state()].ubHeight == ANIM_STAND)
				(void)TacticalActorAnimationTransitions::initializeAnimation(merc, CROUCHING, 0, FALSE);
			began = AnswerTrapForPlayer(&merc, wire, FALSE, yes) != FALSE;
			break;
		}
		case HandItemUseKind::Repair:
			began = TacticalActorFieldOperations::beginRepair(merc, plan.usedGrid, plan.direction);
			break;
		case HandItemUseKind::Refuel:
			began = TacticalActorFieldOperations::beginRefuel(merc, plan.usedGrid, plan.direction);
			break;
		case HandItemUseKind::TakeBlood:
			began = TacticalActorFieldOperations::beginCorpseBloodCollection(merc, plan.usedGrid, plan.direction);
			break;
		case HandItemUseKind::Fortify:
			// Stock starts the work before it turns the merc, and a crouched merc
			// who looks elsewhere then gives up at once.
			if (merc.position().direction() != plan.direction)
			{
				merc.status().flags() |= SOLDIER_LOOK_NEXT_TURNSOLDIER;
				(void)TacticalActorOrientation::setDesiredDirection(merc, plan.direction);
				(void)TacticalActorOrientation::setDirection(merc, plan.direction);
			}
			began = TacticalActorFieldOperations::beginFortification(merc, plan.usedGrid, plan.direction);
			break;
		case HandItemUseKind::Handcuff:
			began = TacticalActorInteractions::handcuffPerson(merc, plan.usedGrid, plan.direction);
			break;
		case HandItemUseKind::Photo:
			TakePhoto(&merc, plan.usedGrid, plan.level);
			began = true;
			break;
		case HandItemUseKind::Apply:
			began = TacticalActorInteractions::applyItemToPerson(merc, plan.usedGrid, plan.direction);
			break;
		case HandItemUseKind::DrawBlood:
			began = TacticalActorInteractions::collectBloodFromPerson(merc, plan.usedGrid, plan.direction);
			break;
		case HandItemUseKind::Splint:
			began = TacticalActorInteractions::applySplintToPerson(merc, plan.usedGrid, plan.direction);
			break;
		case HandItemUseKind::AttachCan:
			began = TacticalActorFieldOperations::attachDoorAlarm(merc, plan.usedGrid, plan.direction);
			break;
		case HandItemUseKind::Remote:
			DeductPoints(&merc, APBPConstants[AP_USE_REMOTE], 0);
			began = TacticalActorExplosives::beginDetonatorUse(merc);
			break;
		case HandItemUseKind::PlantBomb:
			began = TacticalActorExplosives::beginBombPlacement(merc);
			break;
		case HandItemUseKind::XRay:
			DeductPoints(&merc, APBPConstants[AP_USE_REMOTE], 0);
			PlayJA2Sample(USE_X_RAY_MACHINE, RATE_11025, SoundVolume(HIGHVOLUME, merc.position().gridNo()), 1,
				SoundDir(merc.position().gridNo()));
			ActivateXRayDevice(&merc);
			began = true;
			break;
		case HandItemUseKind::Corpse:
			merc.aiPlanning().aimTime() = 0;
			merc.aiPlanning().shownAimTime() = 0;
			began = TacticalActorCombatActions::beginBladeAttack(merc, plan.usedGrid, plan.direction);
			break;
		case HandItemUseKind::None: break;
	}
	if (!began) ForgetAnswer(actor);
	return began;
}
