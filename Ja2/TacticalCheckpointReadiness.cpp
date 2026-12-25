#include "TacticalCheckpointReadiness.h"

#include "DedicatedCoopArrival.h"
#include "DedicatedCoopBattleNotice.h"
#include "DedicatedCoopMeanwhile.h"
#include "DedicatedCoopNativePrompt.h"
#include "DedicatedCoopSurrender.h"
#include "SoldierRepository.h"
#include "TacticalEntityHost.h"
#include "TacticalInterruptHost.h"
#include "TacticalActorRouteExecution.h"
#include "TacticalWorldAdapter.h"

#include "Animation Control.h"
#include "Auto Resolve.h"
#include "Boxing.h"
#include "Bullets.h"
#include "Dialogue Control.h"
#include "Event Pump.h"
#include "Explosion Control.h"
#include "Handle UI.h"
#include "Isometric Utils.h"
#include "LightEffects.h"
#include "Meanwhile.h"
#include "Overhead.h"
#include "physics.h"
#include "PreBattle Interface.h"
#include "SmokeEffects.h"
#include "TacticalActor.h"
#include "TacticalActorConditions.h"
#include "TacticalActorStateFlags.h"
#include "TeamTurns.h"
#include "Tile Animation.h"
#include "Timer Control.h"
#include "World Items.h"
#include "ai.h"
#include "gamescreen.h"
#include "strategicmap.h"

#include <algorithm>

extern BOOLEAN gfWaitingForTriggerTimer;

namespace
{
using Hazard = Ja2TacticalCheckpointActorHazard;

bool SteadyAnimation(UINT16 state) noexcept
{
	switch (state)
	{
	case STANDING:
	case CROUCHING:
	case PRONE:
	case AIM_RIFLE_STAND:
	case AIM_RIFLE_CROUCH:
	case AIM_RIFLE_PRONE:
	case AIM_DUAL_STAND:
	case AIM_DUAL_CROUCH:
	case AIM_DUAL_PRONE:
	case AIM_ALTERNATIVE_STAND:
	case PUNCH_BREATH:
	case NINJA_BREATH:
	case KNIFE_BREATH:
	case DEEP_WATER_TRED:
	// What a placement leaves people in until somebody needs them.
	case SLEEPING:
	case BEING_DOCTOR:
	case BEING_PATIENT:
	case BEING_REPAIRMAN:
	// The standing poses of crows at a corpse, larvae, the queen and an idle robot.
	case CROW_EAT:
	case LARVAE_BREATH:
	case QUEEN_MONSTER_BREATHING:
	case QUEEN_READY:
	case ROBOT_CAMERA_NOT_MOVING:
		return true;
	default:
		return false;
	}
}

std::uint32_t ActorHazards(const TacticalActor& actor, std::uint8_t actingTeam) noexcept
{
	std::uint32_t hazards = 0;
	const auto add = [&](Hazard value) { hazards |= static_cast<std::uint32_t>(value); };
	// A dead merc keeps their slot, and the last frame of the fall, for the rest
	// of the battle. The body is a corpse on the map; nothing of theirs runs again.
	if ((actor.status().flags() & SOLDIER_DEAD) != 0 && TileIsOutOfBounds(actor.position().gridNo()))
		return hazards;
	const auto state = actor.animationPlayback().state();
	// Both poses last for turns, and the save carries them exactly.
	const bool still = TacticalActorConditions::cowersOrLiesStill(actor);
	if (state >= NUMANIMATIONSTATES) add(Hazard::InvalidAnimation);
	else if (!still && !SteadyAnimation(state) && !TacticalActorRouteExecution::haltedMidStride(actor))
		add(Hazard::NonIdleAnimation); // a merc halted mid-stride waits for orders
	if ((actor.collapseState().collapsed() && !still) || actor.collapseState().breathCollapsed())
		add(Hazard::CoweringOrCollapsed);

	const auto& route = actor.pathing();
	const auto& movement = actor.movement();
	if (route.pathSize() > MAX_PATH_LIST_SIZE || route.pathIndex() > route.pathSize())
		add(Hazard::InvalidRoute);
	else if (route.pathIndex() < route.pathSize()) add(Hazard::RouteContinuation);
	// A consumed 30/30 cursor is valid and must never index the route array.
	// A reserved tile is a tile of the loaded map: someone who is not on it holds
	// none. A hired merc who has not landed still has the 0 they were made with;
	// stock sets NOWHERE only when it places them.
	if (movement.delayed() || movement.continuedPathValid() ||
		movement.blockedByAnotherMerc() || movement.waitingForAction() ||
		(movement.reservedGrid() != NOWHERE && actor.roster().inSector()) || movement.delayedByNetwork())
		add(Hazard::RouteContinuation);

	const auto& activity = actor.animationActivity();
	const auto& intent = actor.animationIntent();
	// Only vehicles turn by the fine direction. Stock drops an enemy's turn (NPCDoesAct)
	// without it, so for people a difference is left over, not a turn.
	if (route.desiredDirection() != actor.position().direction() ||
		((actor.status().flags() & SOLDIER_VEHICLE) != 0 &&
			movement.highResolutionDirection() != movement.highResolutionDesiredDirection()) ||
		activity.turningToShoot() || activity.turningToFall() || activity.turningUntilDone() ||
		activity.turningFromProneMode() != 0 || intent.turningFromUi())
		add(Hazard::Turning);
	if (intent.hasPendingAnimation() || intent.hasSecondaryPendingAnimation() ||
		intent.hasPendingStance() || intent.hasPendingDirection() ||
		intent.continuesAfterStance() || intent.stopPendingNextTile() ||
		activity.nonInterruptible() || activity.realtimeNonInterruptible())
		add(Hazard::AnimationContinuation);
	if (actor.pendingAction().active() || actor.longAction().active() ||
		(actor.status().flags() & (SOLDIER_ENGAGEDINACTION | SOLDIER_LOCKPENDINGACTIONCOUNTER)) != 0)
		add(Hazard::PendingAction);
	if (actor.pendingItem().hasObject() || actor.pendingItem().hasThrowParameters())
		add(Hazard::PendingItem);
	const auto& service = actor.service();
	if (service.active() || service.hasProviders() || service.hasPartner() ||
		service.hasAutoBandagingMedic()) add(Hazard::MedicalService);
	// postHitStance is no work of its own: it is chosen at the hit and read at the
	// end of the hit animation. A merc who cowers or falls instead keeps the old
	// choice. The way to fall (tryingToFall) is settled once they lie there, and a
	// merc at rest is not falling: a save from before 25 December may still say so.
	const bool rests = still || (state < NUMANIMATIONSTATES && SteadyAnimation(state)) ||
		TacticalActorRouteExecution::haltedMidStride(actor);
	if (activity.gettingHit() || activity.holdAttackerUntilDone() ||
		(activity.tryingToFall() && !rests) ||
		activity.suppressionStanceChange() || activity.reactingFromShot() ||
		activity.externalDeath() || (actor.status().flags() & SOLDIER_TURNINGFROMHIT) != 0)
		add(Hazard::DamageRecovery);
	// An AI action in progress on the acting team (or on a player merc) is
	// work. AI planning on an actor that is not executing is restored exactly
	// by the save, so it is evidence only; the plan object is a stateless
	// wrapper (LegacyAIPlan) the AI rebuilds on demand, not state at all.
	const auto& planning = actor.aiPlanning();
	if (planning.hasActionInProgress() &&
		(actor.roster().team() == actingTeam || actor.roster().team() == gbPlayerNum))
		add(Hazard::AiContinuation);
	else if (planning.hasActionInProgress() || planning.action() != AI_ACTION_NONE ||
		planning.nextAction() != AI_ACTION_NONE)
		add(Hazard::DormantAiState);
	// A schedule assignment alone is persistent idle data, not a continuation.
	if (actor.schedule().doorContinuationPending() || actor.schedule().progress() != 0 ||
		actor.aiBehavior().hasFlag(AI_CHECK_SCHEDULE)) add(Hazard::ScheduleContinuation);
	// The door keyframe can finish before its actor action or route resumes.
	if (actor.runtime().worldObject.active()) add(Hazard::WorldObjectContinuation);
	if (actor.runtime().pendingAction.delayedDamage) add(Hazard::DeferredCallback);
	if (actor.interaction().dragging() || actor.interaction().chatting()) add(Hazard::Interaction);
	// Burst/autofire selection is a retained weapon mode, not proof of a shot.
	if (actor.fireControl().bulletsLeft() != 0 || actor.fireControl().reloading())
		add(Hazard::FireContinuation);
	return hazards;
}

Ja2TacticalCheckpointActorEvidence CaptureActors(std::uint8_t actingTeam) noexcept
{
	Ja2TacticalCheckpointActorEvidence result;
	const auto& repository = GetJa2SoldierRepository();
	result.complete = repository.capacity() <= TOTAL_SOLDIERS;
	const auto count = std::min(repository.capacity(), std::size_t(TOTAL_SOLDIERS));
	for (std::size_t slot = 0; slot < count; ++slot)
	{
		++result.scannedSlots;
		const auto& actor = repository.record(slot);
		if (!actor.roster().active()) continue;
		++result.activeActors;
		if (actor.roster().inSector()) ++result.inSectorActors;
		else ++result.awayActors;
		auto hazards = ActorHazards(actor, actingTeam);
		if (!repository.contains(slot, actor) ||
			static_cast<std::uint16_t>(actor.identity().id()) != slot ||
			!GetJa2TacticalEntityId(actor).valid())
			hazards |= static_cast<std::uint32_t>(Hazard::InvalidBinding);
		// Whoever is not in the loaded sector keeps the pose and the path they left
		// their last one with. The next placement sets both anew.
		if (!actor.roster().inSector())
			hazards &= ~(static_cast<std::uint32_t>(Hazard::NonIdleAnimation) | static_cast<std::uint32_t>(Hazard::CoweringOrCollapsed) |
				static_cast<std::uint32_t>(Hazard::RouteContinuation) | static_cast<std::uint32_t>(Hazard::Turning) |
				static_cast<std::uint32_t>(Hazard::AnimationContinuation));
		result.hazards |= hazards;
		if ((hazards & Ja2TacticalCheckpointBlockingActorHazards) != 0)
		{
			if (result.busyActors++ == 0)
			{
				result.firstBusySlot = static_cast<std::uint16_t>(slot);
				result.firstBusyIncarnation = actor.identity().incarnation();
			}
		}
	}
	return result;
}

Ja2TacticalCheckpointEffectEvidence CaptureEffects() noexcept
{
	Ja2TacticalCheckpointEffectEvidence result;
	result.complete = guiNumBullets <= NUM_BULLET_SLOTS &&
		guiNumObjectSlots <= NUM_OBJECT_SLOTS && guiNumSmokeEffects <= NUM_SMOKE_EFFECT_SLOTS;
	for (INT32 slot = 0; slot < NUM_BULLET_SLOTS; ++slot)
		if (GetBulletPtr(slot)->fAllocated) ++result.bullets;
	for (const auto& object : ObjectSlots)
		if (object.fAllocated) ++result.physicsObjects;
	for (const auto& explosion : gExplosionData)
		if (explosion.fAllocated) ++result.explosions;
	for (const auto& smoke : gSmokeEffectData)
		if (smoke.fAllocated) ++result.smokeEffects;
	result.lightEffects = GetAllocatedLightEffectCount();
	result.queuedExplosions = gubElementsOnExplosionQueue;
	result.explosionQueueActive = gfExplosionQueueActive != FALSE;
	result.explosionSightUpdatePending = gfExplosionQueueMayHaveChangedSight != FALSE;
	// A corpse is drawn as an animation tile too, for as long as the map is loaded.
	// It is no work under way: the save carries the corpses in a table of their own.
	// Nor is a cloud, one looping tile for each of its tiles: the load draws it again.
	for (const ANITILE* tile = pAniTileHead; tile != nullptr && !result.animationTilesPresent; tile = tile->pNext)
		result.animationTilesPresent = (tile->uiFlags & ANITILE_SMOKE_EFFECT) == 0 && (tile->pLevelNode == nullptr ||
			(tile->pLevelNode->uiFlags & LEVELNODE_ROTTINGCORPSE) == 0);

	// Bound the legacy bomb table and validate references before dereferencing
	// its item objects. This is observation, not the native detonation helper.
	constexpr UINT32 MaximumObservedWorldBombs = 65536;
	if (guiNumWorldBombs > MaximumObservedWorldBombs ||
		(guiNumWorldBombs != 0 && gWorldBombs == nullptr))
		result.complete = false;
	else for (UINT32 slot = 0; slot < guiNumWorldBombs; ++slot)
	{
		const auto& bomb = gWorldBombs[slot];
		if (!bomb.fExists) continue;
		if (bomb.iItemIndex < 0 || std::size_t(bomb.iItemIndex) >= gWorldItems.size())
		{
			result.complete = false;
			continue;
		}
		const auto& item = gWorldItems[bomb.iItemIndex];
		if (!item.fExists || !item.object.exists() || item.object.objectStack.empty() ||
			item.object.objectStack.size() != item.object.ubNumberOfObjects)
		{
			result.complete = false;
			continue;
		}
		if (item.object[0]->data.misc.bDetonatorType == BOMB_TIMED &&
			(item.object.fFlags & OBJECT_DISABLED_BOMB) == 0) ++result.timedWorldBombs;
	}
	return result;
}
}

Ja2TacticalCheckpointReadiness CaptureJa2TacticalCheckpointReadiness() noexcept
{
	Ja2TacticalCheckpointReadiness result;
	const auto& world = CaptureJa2TacticalWorld();
	const auto& turn = world.turn;
	const auto interrupt = CaptureJa2TacticalInterruptProjection();
	result.turn.worldLoaded = world.loaded;
	result.turn.worldIntegrityValid = IsJa2TacticalWorldIntegrityValid();
	result.turn.sectorValid = world.sector.x >= 1 && world.sector.x <= 16 &&
		world.sector.y >= 1 && world.sector.y <= 16 && world.sector.z >= 0 && world.sector.z <= 3;
	result.turn.turnBased = turn.turnBased;
	result.turn.inCombat = turn.inCombat;
	result.turn.currentTeam = turn.currentTeam;
	result.turn.playerTeam = gbPlayerNum;
	result.turn.pendingCombatActions = turn.pendingCombatActions;
	result.turn.pendingInterrupt = world.interrupt.pending;
	result.turn.queuedInterrupters = gubOutOfTurnPersons;
	result.turn.interruptResolving = interrupt.phase == Ja2TacticalInterruptPhase::Resolving;
	result.turn.interruptActive = interrupt.phase == Ja2TacticalInterruptPhase::Active;
	result.turn.hiddenInterrupt = gfHiddenInterrupt != FALSE;
	result.turn.playerInterruptsDisabled = world.interrupt.playerInterruptsDisabled;
	result.actors = CaptureActors(turn.currentTeam);
	const auto events = GetEventQueueStatistics();
	result.events = {events.primary, events.delayed, events.demand, events.payloadBytes};
	result.effects = CaptureEffects();

	auto& pending = result.continuations;
	pending.dialogueActive = DialogueActive() != FALSE;
	pending.dialogueQueued = !DialogueQueueIsEmpty();
	pending.triggerTimer = gfWaitingForTriggerTimer != FALSE;
	pending.customTimer = gpCustomizableTimerCallback != nullptr;
	pending.arrivalDecision = DedicatedCoopArrivalDecisionPending();
	pending.surrenderDecision = DedicatedCoopSurrenderPending();
	pending.battleNotice = DedicatedCoopBattleNoticePending();
	pending.npcQuestion = DedicatedCoopNpcQuestionPending();
	pending.meanwhileDecision = DedicatedCoopMeanwhilePending();
	pending.meanwhile = gfInMeanwhile || gfMeanwhileTryingToStart;
	pending.autoResolve = IsAutoResolveActive() || gfAutomaticallyStartAutoResolve;
	pending.traversal = gfTacticalTraversal != FALSE;
	pending.autoBandage = gTacticalStatus.fAutoBandageMode || gTacticalStatus.fAutoBandagePending;
	pending.boxing = gTacticalStatus.bBoxingState != NOT_BOXING;
	pending.loading = (gTacticalStatus.uiFlags & LOADING_SAVED_GAME) != 0;
	pending.uiTransition = guiPendingOverrideEvent != I_DO_NOTHING || gfEnteringMapScreen;
	pending.conversation = (gTacticalStatus.uiFlags & ENGAGED_IN_CONV) != 0;
	pending.sightSuppressed = (gTacticalStatus.uiFlags & DISALLOW_SIGHT) != 0;
	pending.enemySighting = gTacticalStatus.fEnemySightingOnTheirTurn != FALSE;
	result.observed = true;
	return result;
}

std::size_t EndJa2HaltedRoutes()
{
	// What someone meant to do at the end of the way goes with it, as it does
	// when the merc takes a new order.
	constexpr auto halted = static_cast<std::uint32_t>(Hazard::RouteContinuation) |
		static_cast<std::uint32_t>(Hazard::PendingAction);
	std::size_t ended = 0;
	auto& repository = GetJa2SoldierRepository();
	const auto actingTeam = CaptureJa2TacticalTurn().currentTeam;
	const auto count = (std::min)(repository.capacity(), std::size_t(TOTAL_SOLDIERS));
	for (std::size_t slot = 0; slot < count; ++slot)
	{
		auto& actor = repository.record(slot);
		if (!actor.roster().active() || !actor.roster().inSector()) continue;
		// Someone who also turns, changes stance or recovers settles that first. A
		// halted merc may still hold the moving pose.
		auto busy = ActorHazards(actor, actingTeam) & Ja2TacticalCheckpointBlockingActorHazards;
		if (TacticalActorRouteExecution::haltedEnRoute(actor) &&
			(gAnimControl[actor.animationPlayback().state()].uiFlags & ANIM_MOVING) != 0)
			busy &= ~static_cast<std::uint32_t>(Hazard::NonIdleAnimation);
		if (busy == 0 || (busy & ~halted) != 0 || !TacticalActorRouteExecution::endHaltedRoute(actor))
			continue;
		// As stock does for everyone it halts at the start of a battle: an enemy
		// whose way is gone would wait in their next turn for a move that never ends.
		CancelAIAction(&actor, TRUE);
		++ended;
	}
	return ended;
}
