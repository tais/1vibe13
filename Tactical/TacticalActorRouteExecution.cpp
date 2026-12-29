#include "TacticalActorAnimationTransitions.h"
#include "TacticalActorAnimationSelection.h"
#include "TacticalActorRouteExecution.h"
#include "DedicatedCoopMoveDiagnostic.h"

#include "Soldier Profile Constants.h"
#include "TacticalActorMovementState.h"
#include "TacticalActorPendingActionTypes.h"
#include "TacticalActorStateFlags.h"

#include "TacticalActorOrientation.h"
#include "TacticalActorBattleSounds.h"
#include "Animation Control.h"
#include "Dialogue Control.h"
#include "Event Pump.h"
#include "Handle UI.h"
#include "Interface.h"
#include "Isometric Utils.h"
#include "GameSettings.h"
#include "Handle Items.h"
#include "MovementDestinationPolicy.h"
#include "Items.h"
#include "Overhead.h"
#include "PATHAI.H"
#include "Points.h"
#include "Soldier Ani.h"
#include "TacticalActor.h"
#include "Soldier Functions.h"
#include "Soldier Profile.h"
#include "Soldier macros.h"
#include "TacticalActorAiBehavior.h"
#include "TacticalActorCombatReactions.h"
#include "TacticalActorConditions.h"
#include "TacticalActorMedicalServices.h"
#include "TacticalActorMedicalSession.h"
#include "TacticalActorMobility.h"
#include "TacticalActorMovementAudio.h"
#include "TacticalActorRecovery.h"
#include "TacticalActorWorldPlacement.h"
#include "TacticalWorldAdapter.h"
#include "Vehicles.h"
#include "connect.h"
#include "opplist.h"
#include "worlddef.h"
#include "Exit Grids.h"
#include "worldman.h"
#include "soldier tile.h"
#include "faces.h"

#include <cstdint>
#include <cstring>

BOOLEAN gfGetNewPathThroughPeople = FALSE;

namespace
{
bool hasLiveRouteContext(const TacticalActor& actor) noexcept
{
	return IsJa2TacticalWorldLoaded() &&
		actor.roster().active() &&
		actor.roster().inSector() &&
		actor.identity().id().i < TOTAL_SOLDIERS &&
		actor.identity().bodyType() < TOTALBODYTYPES &&
		!TileIsOutOfBounds(actor.position().gridNo()) &&
		actor.position().level() >= FIRST_LEVEL &&
		actor.position().level() <= SECOND_LEVEL &&
		actor.position().direction() < NUM_WORLD_DIRECTIONS &&
		actor.animationPlayback().state() < NUMANIMATIONSTATES;
}

bool isActiveEpc(const TacticalActor& actor) noexcept
{
	const auto profile = actor.identity().profile();
	return profile != NO_PROFILE &&
		profile < NUM_PROFILES &&
		(gMercProfiles[profile].ubMiscFlags &
		 PROFILE_MISC_FLAG_EPCACTIVE) != 0;
}

bool hasValidVehicleContext(const TacticalActor& actor) noexcept
{
	if (!(actor.status().flags() & SOLDIER_VEHICLE))
		return true;

	const auto vehicleId =
		actor.vehicleState().tacticalVehicleId();
	return pVehicleList != nullptr &&
		vehicleId >= 0 &&
		vehicleId < ubNumberOfVehicles &&
		pVehicleList[vehicleId].fValid != FALSE;
}

bool isValidPathOrigin(
	TacticalActorRouteExecution::PathOrigin origin) noexcept
{
	switch (origin)
	{
	case TacticalActorRouteExecution::PathOrigin::System:
	case TacticalActorRouteExecution::PathOrigin::PlayerUi:
	case TacticalActorRouteExecution::PathOrigin::ContinueMovement:
	case TacticalActorRouteExecution::PathOrigin::TeamAwareUi:
		return true;
	}
	return false;
}

bool continuesFromExistingDestination(
	const TacticalActor& actor,
	TacticalActorRouteExecution::PathOrigin origin) noexcept
{
	if (origin ==
		TacticalActorRouteExecution::PathOrigin::ContinueMovement)
	{
		return true;
	}

	const bool fromPlayerUi =
		origin == TacticalActorRouteExecution::PathOrigin::PlayerUi ||
		(origin == TacticalActorRouteExecution::PathOrigin::TeamAwareUi &&
		 actor.roster().team() == gbPlayerNum);
	return !IsJa2TacticalCombatActive() &&
		fromPlayerUi &&
		(gAnimControl[actor.animationPlayback().state()].uiFlags &
		 ANIM_MOVING) != 0;
}

void setOutOfActionPointsUnchecked(
	TacticalActor& actor,
	BOOLEAN stopped,
	BOOLEAN replicate)
{
	if (actor.identity().bodyType() == CROW)
		return;

	if ((actor.status().flags() & SOLDIER_VEHICLE) && stopped)
		HandleVehicleMovementSound(&actor, FALSE);

	if (replicate && is_networked && actor.identity().id() < 120)
	{
		EV_S_STOP_MERC stopEvent;
		stopEvent.sGridNo = actor.position().gridNo();
		stopEvent.ubDirection = actor.position().direction();
		stopEvent.usSoldierID = actor.identity().id();
		stopEvent.fset = stopped;
		stopEvent.sXPos = actor.position().worldXInt();
		stopEvent.sYPos = actor.position().worldYInt();

		// Remote copies apply the halt locally but never rebroadcast it.
		if (is_client &&
			!(!is_server && actor.identity().id() >= 20))
		{
			send_stop(&stopEvent);
		}
	}

	actor.movement().setOutOfActionPoints(stopped != FALSE);
	if (!stopped)
		actor.movement().stopReason() = REASON_STOPPED_NO_APS;
}

void settleIntoStationaryStanceUnchecked(TacticalActor& actor)
{
	if (actor.identity().bodyType() == QUEENMONSTER &&
		(actor.awareness().opponentCount() > 0 ||
		 actor.roster().team() == gbPlayerNum))
	{
		TacticalActorAnimationTransitions::initializeAnimation(actor, QUEEN_READY, 0, TRUE);
		return;
	}

	if (TacticalActorMobility::inDeepWater(actor))
	{
		TacticalActorAnimationTransitions::initializeAnimation(actor, DEEP_WATER_TRED, 0, FALSE);
		return;
	}

	if (TacticalActorMedicalSession::resumeProvidingAnimation(actor))
		return;

	switch (gAnimControl[actor.animationPlayback().state()].ubEndHeight)
	{
	case ANIM_STAND:
		if (actor.status().flags() & SOLDIER_COWERING)
			TacticalActorAnimationTransitions::initializeAnimation(actor, START_COWER, 0, FALSE);
		else if (actor.animationPlayback().state() == WALKING_WEAPON_RDY ||
			actor.animationPlayback().state() == AIM_RIFLE_STAND)
			TacticalActorAnimationTransitions::initializeAnimation(actor, AIM_RIFLE_STAND, 0, FALSE);
		else if (actor.animationPlayback().state() == WALKING_DUAL_RDY ||
			actor.animationPlayback().state() == AIM_DUAL_STAND)
			TacticalActorAnimationTransitions::initializeAnimation(actor, AIM_DUAL_STAND, 0, FALSE);
		else
			TacticalActorAnimationTransitions::initializeAnimation(actor, STANDING, 0, FALSE);
		break;

	case ANIM_CROUCH:
		if (actor.status().flags() & SOLDIER_COWERING)
			TacticalActorAnimationTransitions::initializeAnimation(actor, COWERING, 0, FALSE);
		else if (actor.animationPlayback().state() ==
				 CROUCHEDMOVE_RIFLE_READY ||
			actor.animationPlayback().state() ==
				 CROUCHEDMOVE_PISTOL_READY)
			TacticalActorAnimationTransitions::initializeAnimation(actor, AIM_RIFLE_CROUCH, 0, FALSE);
		else if (actor.animationPlayback().state() ==
			CROUCHEDMOVE_DUAL_READY)
			TacticalActorAnimationTransitions::initializeAnimation(actor, AIM_DUAL_CROUCH, 0, FALSE);
		else
			TacticalActorAnimationTransitions::initializeAnimation(actor, CROUCHING, 0, FALSE);
		break;

	case ANIM_PRONE:
		TacticalActorAnimationTransitions::initializeAnimation(actor, PRONE, 0, FALSE);
		break;
	}
}

void stopAtUnchecked(
	TacticalActor& actor,
	INT32 gridNo,
	INT8 direction)
{
	actor.runtime().worldObject.reset();
	INT16 worldX = 0;
	INT16 worldY = 0;
	ConvertGridNoToCenterCellXY(gridNo, &worldX, &worldY);

	if (!actor.movement().delayed())
	{
		actor.animationIntent().clearPendingAnimations();
		actor.animationIntent().clearPendingDirection();
		actor.pendingAction().clearAction();
	}

	actor.schedule().cancelDoorContinuation();
	actor.animationActivity().turningFromProneMode() = 0;
	actor.pathing().pathIndex() = actor.pathing().pathSize() = 0;
	actor.movement().clearDelay();
	actor.movement().setReverse(false);

	(void)TacticalActorWorldPlacement::setPosition(
		actor,
		static_cast<FLOAT>(worldX),
		static_cast<FLOAT>(worldY));
	actor.pathing().destinationX() =
		static_cast<INT16>(actor.position().worldX());
	actor.pathing().destinationY() =
		static_cast<INT16>(actor.position().worldY());
	(void)TacticalActorOrientation::setDirection(actor, direction);

	if (gAnimControl[actor.animationPlayback().state()].uiFlags & ANIM_MOVING)
		settleIntoStationaryStanceUnchecked(actor);

	if (actor.animationActivity().turningToShoot())
	{
		actor.animationActivity().turningToShoot() = FALSE;
		DebugMsg(
			TOPIC_JA2,
			DBG_LEVEL_3,
			String("@@@@@@@ Reducing attacker busy count..., ending fire because saw something"));
		DebugAttackBusy(
			"@@@@@@@ Reducing attacker busy count..., ending fire because saw something\n");
		FreeUpAttacker();
	}

	if (actor.position().gridNo() == actor.pathing().finalDestinationGrid())
		actor.movement().clearMoveSpeedOverride();

	UnSetUIBusy(actor.identity().id());
	UnMarkMovementReserved(&actor);
}

bool requestPathUnchecked(
	TacticalActor& actor,
	INT32 destinationGrid,
	UINT16 movementAnimation,
	TacticalActorRouteExecution::PathOrigin origin,
	BOOLEAN forceRestart,
	BOOLEAN replicate)
{
	INT32 destination;
	INT32 newGridNo;
	BOOLEAN continueMovement;
	UINT32 distance;
	UINT16 animationState;
	UINT16 moveAnimationState = movementAnimation;
	INT32 actorGridNo;
	UINT16 pathingData[MAX_PATH_LIST_SIZE];
	BOOLEAN advancePath = TRUE;
	UINT8 pathFlags = 0;

	if (actor.collapseState().tactical() &&
		actor.vitals().breath() >= OKBREATH)
	{
		(void)TacticalActorRecovery::beginGetUp(actor);
		if (!actor.collapseState().tactical())
			return false;
	}

	BOOLEAN fromUi = static_cast<BOOLEAN>(origin);
	if (origin ==
		TacticalActorRouteExecution::PathOrigin::TeamAwareUi)
	{
		fromUi = actor.roster().team() == gbPlayerNum ? TRUE : FALSE;
	}

	if (isActiveEpc(actor) && fromUi &&
		(actor.status().flags() & SOLDIER_COWERING))
	{
		(void)TacticalActorCombatReactions::setCowering(actor, false);
		// They get up and walk, also on the rest of a way too long for one route:
		// that part goes on in the movement mode.
		moveAnimationState = movementAnimation = WALKING;
		actor.movement().mode() = WALKING;
	}

	if (fromUi && actor.identity().bodyType() <= REGFEMALE &&
		TacticalActorConditions::isCowering(actor))
	{
		TacticalActorAiBehavior::stopCowering(actor);
	}

	if (moveAnimationState == RUNNING && actor.movement().reverse())
		moveAnimationState = WALKING;

	actor.movement().clearContinuedPath();
	if (actor.movement().delayed())
	{
		pathFlags = actor.movement().delayedFlags() &
			DELAYED_MOVEMENT_FLAG_PATH_THROUGH_PEOPLE
			? PATH_THROUGH_PEOPLE
			: PATH_IGNORE_PERSON_AT_DEST;
		actor.movement().clearDelay();
	}

	if (gfGetNewPathThroughPeople)
		pathFlags = PATH_THROUGH_PEOPLE;

	if ((!(IsJa2TacticalCombatActive()) &&
		 (gAnimControl[actor.animationPlayback().state()].uiFlags &
			 ANIM_MOVING) &&
		 fromUi == TRUE) ||
		origin ==
			TacticalActorRouteExecution::PathOrigin::ContinueMovement)
	{
		if (actor.collapseState().tactical())
			return false;

		actorGridNo = actor.position().gridNo();
		actor.position().gridNo() = actor.pathing().destinationGrid();
		distance = FindBestPath(
			&actor,
			destinationGrid,
			actor.position().level(),
			actor.movement().mode(),
			COPYROUTE,
			pathFlags);
		if (!distance)
		{
			actor.position().gridNo() = actorGridNo;
			return false;
		}

		actor.position().gridNo() = actorGridNo;
		actor.pathing().finalDestinationGrid() = destinationGrid;
		if (advancePath)
		{
			std::memcpy(
				pathingData,
				actor.pathing().path(),
				sizeof(pathingData));
			std::memcpy(
				&actor.pathing().path()[1],
				pathingData,
				sizeof(pathingData) - sizeof(UINT16));
			if (actor.pathing().pathSize() != MAX_PATH_LIST_SIZE)
				++actor.pathing().pathSize();
		}

		moveAnimationState = actor.movement().mode();
		if (TacticalActorMobility::inDeepWater(actor))
			moveAnimationState = DEEP_WATER_SWIM;

		if (moveAnimationState != actor.animationPlayback().state())
		{
			actor.movement().requestGridUpdateSuppression();
			TacticalActorAnimationTransitions::initializeAnimation(actor,
				moveAnimationState,
				0,
				FALSE);
			if (replicate &&
				(is_server || (is_client && actor.identity().id() < 20)))
			{
				send_path(
					&actor,
					destinationGrid,
					moveAnimationState,
					0,
					FALSE);
			}
			return true;
		}

		if (replicate &&
			(is_server || (is_client && actor.identity().id() < 20)))
		{
			send_path(
				&actor,
				destinationGrid,
				actor.animationPlayback().state(),
				255,
				FALSE);
		}
		return true;
	}

	destination = FindBestPath(
		&actor,
		destinationGrid,
		actor.position().level(),
		movementAnimation,
		COPYROUTE,
		pathFlags);
	continueMovement = destination != 0;
	if (!continueMovement)
		return false;

	DebugMsg(
		TOPIC_JA2,
		DBG_LEVEL_0,
		String("Soldier %d: Get new path", actor.identity().id()));
	actor.pathing().finalDestinationGrid() = destinationGrid;
	actor.movement().clearPastDestination();

	newGridNo = NewGridNo(
		actor.position().gridNo(),
		DirectionInc(static_cast<UINT8>(
			actor.pathing().path()[actor.pathing().pathIndex()])));
	(void)newGridNo;

	if (TacticalActorMobility::inDeepWater(actor))
		moveAnimationState = DEEP_WATER_SWIM;
	else if (TacticalActorMobility::inWater(actor))
		moveAnimationState = WALKING;

	if ((gAnimControl[actor.animationPlayback().state()].uiFlags &
		 (ANIM_FIREREADY | ANIM_FIRE)) &&
		(moveAnimationState == WALKING ||
		 moveAnimationState == SIDE_STEP) &&
		!TacticalActorMobility::inWater(actor))
	{
		animationState = INVALID_ANIMATION;
	}
	else
	{
		animationState =
			TacticalActorAnimationSelection::pickReady(
				actor,
				true,
				false);
	}

	if (animationState != INVALID_ANIMATION &&
		gAnimControl[actor.animationPlayback().state()].ubEndHeight ==
			ANIM_STAND)
	{
		TacticalActorAnimationTransitions::initializeAnimation(actor, animationState, 0, FALSE);
		actor.animationIntent().pendingAnimation() = moveAnimationState;
		if (replicate &&
			(is_server || (is_client && actor.identity().id() < 20)))
		{
			send_path(
				&actor,
				destinationGrid,
				animationState,
				0,
				FALSE);
		}
	}
	else
	{
		TacticalActorAnimationTransitions::initializeAnimation(actor,
			moveAnimationState,
			0,
			forceRestart);
		if (replicate &&
			(is_server || (is_client && actor.identity().id() < 20)))
		{
			send_path(
				&actor,
				destinationGrid,
				movementAnimation,
				0,
				forceRestart);
		}
	}
	return true;
}

void returnPendingItem(TacticalActor& actor)
{
	THROW_PARAMS* throwParameters =
		actor.pendingItem().throwParameters();
	if (throwParameters != nullptr &&
		throwParameters->ubActionCode == THROW_ARM_ITEM)
	{
		// With more of them still in the hand the one taken out goes back to the
		// inventory; stock put it nowhere then, and it was gone.
		if (actor.inventory()[HANDPOS].exists() ||
			!PlaceObject(
				&actor,
				HANDPOS,
				actor.pendingItem().object()))
		{
			AutoPlaceObject(
				&actor,
				actor.pendingItem().object(),
				FALSE);
		}
	}
	else
	{
		AutoPlaceObject(
			&actor,
			actor.pendingItem().object(),
			FALSE);
	}
	// Where no pocket takes it, it lies at their feet; stock lost it then. What an enemy
	// lays down is found by looking, as in stock.
	if (OBJECTTYPE* const left = actor.pendingItem().object();
		left != nullptr && left->exists() && !TileIsOutOfBounds(actor.position().gridNo()))
	{
		(void)AddItemToPool(
			actor.position().gridNo(),
			left,
			actor.roster().team() == gbPlayerNum ? VISIBLE : INVISIBLE,
			static_cast<UINT8>(actor.position().level()),
			0,
			-1);
	}

	actor.pendingItem().clearThrowTransaction();
	actor.animationIntent().clearPendingAnimations();
}

void haltForSightingUnchecked(
	TacticalActor& actor,
	BOOLEAN sightingEnemy)
{
	DebugMsg(
		TOPIC_JA2,
		DBG_LEVEL_3,
		String("TacticalActorRouteExecution::haltForSighting"));

	EV_S_STOP_MERC stopEvent;
	stopEvent.sGridNo = actor.position().gridNo();
	stopEvent.ubDirection = actor.position().direction();
	stopEvent.usSoldierID = actor.identity().id();
	stopEvent.fset = TRUE;
	stopEvent.sXPos = actor.position().worldXInt();
	stopEvent.sYPos = actor.position().worldYInt();

	if (is_networked && actor.identity().id() >= 120)
		return;
	if (is_client &&
		!(!is_server && actor.identity().id() >= 20))
	{
		send_stop(&stopEvent);
	}

	if (gAnimControl[actor.animationPlayback().state()].uiFlags &
		ANIM_SPECIALMOVE)
	{
		return;
	}

	if (actor.pendingItem().hasObject() && sightingEnemy)
	{
		returnPendingItem(actor);
		DebugMsg(
			TOPIC_JA2,
			DBG_LEVEL_3,
			String("@@@@@@@ Reducing attacker busy count..., ending throw because saw something"));
		DebugAttackBusy(
			"@@@@@@@ Reducing attacker busy count..., ending throw because saw something\n");
		FreeUpAttacker();
		settleIntoStationaryStanceUnchecked(actor);
		DirtyMercPanelInterface(&actor, DIRTYLEVEL2);
	}

	if (actor.animationIntent().pendingAnimation() == THROW_KNIFE ||
		actor.animationIntent().pendingAnimation() == THROW_KNIFE_SP_BM)
	{
		DebugMsg(
			TOPIC_JA2,
			DBG_LEVEL_3,
			String("@@@@@@@ Reducing attacker busy count..., ending throw knife because saw something"));
		DebugAttackBusy(
			"@@@@@@@ Reducing attacker busy count..., ending throw knife because saw something");
		FreeUpAttacker();
		settleIntoStationaryStanceUnchecked(actor);
		DirtyMercPanelInterface(&actor, DIRTYLEVEL2);
	}

	if (!IsJa2TacticalCombatActive())
	{
		stopAtUnchecked(
			actor,
			actor.position().gridNo(),
			actor.position().direction());
	}
	else
	{
		if (is_networked && actor.roster().team() >= LAN_TEAM_ONE &&
			(gAnimControl[actor.animationPlayback().state()].uiFlags &
			 ANIM_MOVING))
		{
			stopAtUnchecked(
				actor,
				actor.position().gridNo(),
				actor.position().direction());
		}

		setOutOfActionPointsUnchecked(actor, TRUE, TRUE);
		actor.movement().stopReason() = REASON_STOPPED_SIGHT;
		// Observe the native pause at its source; no command outcome or arrival
		// is inferred from this opt-in, server-local diagnostic.
		if (DedicatedCoopMoveDiagnosticEnabled())
		{
			(void)std::fprintf(stderr,
				"[coop-move] stage=sighting-halt actor=%u:%u sightingEnemy=%u reason=%u noAP=%u "
				"animation=%u ap=%d path=%u/%u grid=%d final=%d next=%d "
				"world=%.6f,%.6f destination=%d,%d\n",
				unsigned(actor.identity().id().i), unsigned(actor.identity().incarnation()), unsigned(sightingEnemy),
				unsigned(actor.movement().stopReason()), unsigned(actor.movement().outOfActionPoints()),
				unsigned(actor.animationPlayback().state()), int(actor.actionPoints().current()),
				unsigned(actor.pathing().pathIndex()), unsigned(actor.pathing().pathSize()),
				int(actor.position().gridNo()), int(actor.pathing().finalDestinationGrid()), int(actor.pathing().destinationGrid()),
				double(actor.position().worldX()), double(actor.position().worldY()),
				int(actor.pathing().destinationX()), int(actor.pathing().destinationY()));
		}


		if (actor.animationActivity().turningToShoot() && sightingEnemy)
		{
			actor.animationActivity().turningToShoot() = FALSE;
			actor.targeting().retainLastTargetFromTurn() = TRUE;
			DebugMsg(
				TOPIC_JA2,
				DBG_LEVEL_3,
				String("@@@@@@@ Reducing attacker busy count..., ending fire because saw something"));
			DebugAttackBusy(
				"@@@@@@@ Reducing attacker busy count..., ending fire because saw something\n");
			FreeUpAttacker();
		}

		if (sightingEnemy)
		{
			if (actor.pendingAction().active() &&
				actor.position().gridNo() ==
					actor.pathing().finalDestinationGrid())
			{
				actor.runtime().worldObject.reset();
				actor.pendingAction().clearAction();
			}
			actor.animationIntent().clearPendingAnimations();
			actor.animationIntent().clearContinuation();
			// The fence jump that held this lock is gone with its continuation.
			actor.status().flags() &= ~SOLDIER_LOCKPENDINGACTIONCOUNTER;
		}

		if (!actor.animationActivity().turningToShoot())
			actor.animationActivity().turningFromProneMode() = FALSE;
	}

	if (sightingEnemy ||
		(!actor.pendingItem().hasObject() &&
		 !actor.animationActivity().turningToShoot()))
	{
		UnSetUIBusy(actor.identity().id());
	}
	actor.animationIntent().clearTurningFromUi();
	UnSetEngagedInConvFromPCAction(&actor);
}
}

bool TacticalActorRouteExecution::haltedMidStride(const TacticalActor& actor) noexcept
{
	const UINT16 state = actor.animationPlayback().state();
	return state < NUMANIMATIONSTATES && (gAnimControl[state].uiFlags & ANIM_MOVING) != 0 &&
		actor.movement().outOfActionPoints() && actor.pathing().pathIndex() >= actor.pathing().pathSize();
}

bool TacticalActorRouteExecution::retainedLocomotionAtDestination(const TacticalActor& actor) noexcept
{
	const UINT16 animationState = actor.animationPlayback().state();
	const INT32 grid = actor.position().gridNo();
	if (animationState >= NUMANIMATIONSTATES || TileIsOutOfBounds(grid)) return false;
	const auto& movement = actor.movement();
	INT16 centerX = 0, centerY = 0;
	ConvertGridNoToCenterCellXY(grid, &centerX, &centerY);
	return actor.pathing().pathSize() == 0 && actor.pathing().pathIndex() == 0 &&
		movement.outOfActionPoints() &&
		actor.pathing().finalDestinationGrid() == grid && actor.pathing().destinationGrid() == grid &&
		actor.position().worldX() == centerX && actor.position().worldY() == centerY &&
		actor.pathing().destinationX() == centerX && actor.pathing().destinationY() == centerY &&
		!movement.delayedByNetwork() &&
		(actor.status().flags() & SOLDIER_PAUSEANIMOVE) == 0 &&
		(gAnimControl[animationState].uiFlags & ANIM_MOVING) != 0 &&
		ShouldRetainMovementAnimationAtDestination(
			IsJa2TacticalTurnBasedCombat() && (actor.status().flags() & SOLDIER_PC) &&
			gGameExternalOptions.fNoStandingAnimAdjustInCombat &&
			!actor.collapseState().tactical() && !actor.collapseState().breathTriggered(),
			animationState, gAnimControl[animationState]);
}

namespace
{
// The tile a merc on the move is stepping onto, for as long as a probe looks
// for the way from there (requestPath plans a redirected route the same way).
class StepTargetScope
{
public:
	StepTargetScope(TacticalActor& actor, bool active) noexcept
		: actor_(actor), saved_(actor.position().gridNo())
	{
		if (active) actor_.position().gridNo() = actor_.pathing().destinationGrid();
	}
	~StepTargetScope() { actor_.position().gridNo() = saved_; }
	StepTargetScope(const StepTargetScope&) = delete;
	StepTargetScope& operator=(const StepTargetScope&) = delete;

private:
	TacticalActor& actor_;
	const INT32 saved_;
};

// Native movement can start from steady weapon-ready poses. FIREREADY
// alone also marks active catch/knife work, so enumerate the idle poses.
bool IdleStance(UINT16 animation) noexcept
{
	switch (animation)
	{
		case STANDING: case CROUCHING: case PRONE:
		case AIM_RIFLE_STAND: case AIM_RIFLE_CROUCH: case AIM_RIFLE_PRONE:
		case AIM_DUAL_STAND: case AIM_DUAL_CROUCH: case AIM_DUAL_PRONE:
		case AIM_ALTERNATIVE_STAND: case PUNCH_BREATH: case NINJA_BREATH: case KNIFE_BREATH:
		// In deep water nobody stands: they tread water where they stop.
		case DEEP_WATER_TRED:
			return true;
		default:
			return false;
	}
}
}

bool TacticalActorRouteExecution::haltedEnRoute(const TacticalActor& actor) noexcept
{
	const UINT16 animationState = actor.animationPlayback().state();
	const auto& path = actor.pathing();
	const auto& movement = actor.movement();
	const bool arrived = path.finalDestinationGrid() == actor.position().gridNo();
	// A route holds thirty steps. One that goes on beyond them can end there, with
	// every step taken, when no further way is found.
	if (animationState >= NUMANIMATIONSTATES || path.pathSize() > MAX_PATH_LIST_SIZE ||
		path.pathIndex() > path.pathSize() || (path.pathIndex() == path.pathSize() && (path.pathSize() == 0 || arrived)))
		return false;
	const bool moving = (gAnimControl[animationState].uiFlags & ANIM_MOVING) != 0;
	// The end of a battle (ExitCombatMode) puts the destination on the merc's own
	// tile and leaves the old steps. Elsewhere in real time a merc rests on the way
	// once they idle with nothing under way: out of breath, they fell and got up
	// again, or the route found no further way.
	const bool rests = IdleStance(animationState) && !movement.movementPaused() &&
		!actor.animationIntent().hasPendingAnimation() && !actor.animationIntent().continuesAfterStance();
	const bool halted = IsJa2TacticalTurnBasedCombat() ? !moving || movement.outOfActionPoints()
		: !moving && (arrived || rests);
	return halted &&
		!movement.delayed() && !movement.delayedByNetwork() && !movement.continuedPathValid() &&
		!movement.waitingForAction() && !movement.turnActive();
}

bool TacticalActorRouteExecution::restsInStride(const TacticalActor& actor) noexcept
{
	const UINT16 animationState = actor.animationPlayback().state();
	return animationState < NUMANIMATIONSTATES &&
		(gAnimControl[animationState].uiFlags & ANIM_MOVING) != 0 &&
		(haltedEnRoute(actor) || retainedLocomotionAtDestination(actor));
}

bool TacticalActorRouteExecution::redirectable(const TacticalActor& actor) noexcept
{
	const UINT16 animationState = actor.animationPlayback().state();
	const auto& path = actor.pathing();
	const auto& movement = actor.movement();
	return !IsJa2TacticalCombatActive() && animationState < NUMANIMATIONSTATES &&
		(gAnimControl[animationState].uiFlags & ANIM_MOVING) != 0 &&
		path.pathSize() <= MAX_PATH_LIST_SIZE && path.pathIndex() < path.pathSize() &&
		path.finalDestinationGrid() != actor.position().gridNo() && !TileIsOutOfBounds(path.destinationGrid()) &&
		// Every stride has frames that do not move (movementPaused); the walk goes on.
		!movement.outOfActionPoints() && !movement.delayed() &&
		!movement.delayedByNetwork() && !movement.continuedPathValid() &&
		!movement.waitingForAction() && !movement.turnActive();
}

bool TacticalActorRouteExecution::returnInterruptedThrow(TacticalActor& actor)
{
	if (!actor.pendingItem().hasObject() || actor.pendingItem().throwParameters() == nullptr ||
		GetJa2PendingTacticalCombatActions() != 0)
		return false;
	returnPendingItem(actor);
	DirtyMercPanelInterface(&actor, DIRTYLEVEL2);
	return true;
}

bool TacticalActorRouteExecution::endInterruptedDoorAction(TacticalActor& actor)
{
	const auto& action = actor.pendingAction();
	const auto& intent = actor.animationIntent();
	const auto& activity = actor.animationActivity();
	const auto& path = actor.pathing();
	if (action.action() != MERC_OPENDOOR && action.action() != MERC_OPENSTRUCT) return false;
	if (!IdleStance(actor.animationPlayback().state()) && !TacticalActorConditions::cowersOrLiesStill(actor)) return false;
	// Getting up, turning and walking come before the door's own animation.
	if (intent.hasPendingAnimation() || intent.hasSecondaryPendingAnimation() || intent.hasPendingStance() ||
		intent.hasPendingDirection() || intent.continuesAfterStance() || activity.turningUntilDone() ||
		activity.turningFromProneMode() != 0 || activity.nonInterruptible() || activity.gettingHit() ||
		path.desiredDirection() != actor.position().direction() || actor.movement().delayed() ||
		actor.movement().waitingForAction() || (path.pathIndex() < path.pathSize() && !haltedEnRoute(actor)))
		return false;
	actor.pendingAction().clearAction();
	actor.runtime().worldObject.reset();
	return true;
}

bool TacticalActorRouteExecution::endHaltedRoute(TacticalActor& actor)
{
	if (!haltedEnRoute(actor) && !haltedMidStride(actor)) return false;
	actor.pathing().finalDestinationGrid() = actor.position().gridNo();
	return stopAt(actor, actor.position().gridNo(), actor.position().direction());
}

bool TacticalActorRouteExecution::waitsForTile(const TacticalActor& actor) noexcept
{
	const auto& path = actor.pathing();
	const auto& movement = actor.movement();
	const auto& intent = actor.animationIntent();
	return movement.delayed() && IdleStance(actor.animationPlayback().state()) &&
		path.pathSize() <= MAX_PATH_LIST_SIZE && path.pathIndex() <= path.pathSize() &&
		!movement.delayedByNetwork() && !movement.continuedPathValid() && !movement.waitingForAction() &&
		!movement.turnActive() && !intent.hasPendingAnimation() && !intent.continuesAfterStance();
}

bool TacticalActorRouteExecution::endTileWait(TacticalActor& actor)
{
	if (!waitsForTile(actor)) return false;
	actor.movement().clearDelay();
	// With the wait goes the leave to walk through people that a long one gives.
	actor.movement().delayedFlags() &= ~DELAYED_MOVEMENT_FLAG_PATH_THROUGH_PEOPLE;
	actor.pathing().finalDestinationGrid() = actor.position().gridNo();
	return stopAt(actor, actor.position().gridNo(), actor.position().direction());
}

bool TacticalActorRouteExecution::movementPausedEnRoute(const TacticalActor& actor) noexcept
{
	const auto& path = actor.pathing();
	return actor.movement().movementPaused() &&
		(path.pathIndex() < path.pathSize() ||
			(path.pathSize() != 0 && path.finalDestinationGrid() != actor.position().gridNo()));
}

bool TacticalActorRouteExecution::setOutOfActionPoints(
	TacticalActor& actor,
	bool stopped,
	bool replicate)
{
	if (!hasLiveRouteContext(actor) ||
		!hasValidVehicleContext(actor))
		return false;

	setOutOfActionPointsUnchecked(
		actor,
		stopped ? TRUE : FALSE,
		replicate ? TRUE : FALSE);
	return true;
}

TacticalActorRouteExecution::ExitGridPathScope::ExitGridPathScope(bool active) noexcept
	: saved_(gfPlotPathToExitGrid)
{
	gfPlotPathToExitGrid = active ? TRUE : FALSE;
}

TacticalActorRouteExecution::ExitGridPathScope::~ExitGridPathScope()
{
	gfPlotPathToExitGrid = saved_;
}

bool TacticalActorRouteExecution::canBeginMoveToGrid(
	TacticalActor& actor, std::int32_t destinationGrid,
	std::uint16_t movementMode, bool reverse, TacticalMoveDiagnostic* diagnostic,
	bool exitGridPath) noexcept
{
	if (diagnostic)
	{
		*diagnostic = {};
		diagnostic->actorObserved = true;
		diagnostic->actorSlot = actor.identity().id().i;
		diagnostic->incarnation = actor.identity().incarnation();
		diagnostic->origin = actor.position().gridNo();
		diagnostic->destination = destinationGrid;
		diagnostic->movementMode = movementMode;
		diagnostic->reverse = reverse;
		diagnostic->animation = actor.animationPlayback().state();
		diagnostic->pathIndex = actor.pathing().pathIndex();
		diagnostic->pathSize = actor.pathing().pathSize();
		diagnostic->finalDestination = actor.pathing().finalDestinationGrid();
		diagnostic->actionPoints = actor.actionPoints().current();
		diagnostic->breath = actor.vitals().breath();
		diagnostic->direction = actor.position().direction();
		diagnostic->desiredDirection = actor.pathing().desiredDirection();
		diagnostic->delayedGrid = actor.movement().delayedCauseGrid();
		diagnostic->delayedFlags = actor.movement().delayedFlags();
	}
	const auto reject = [&](TacticalMoveFailure reason) noexcept {
		if (diagnostic) diagnostic->reason = reason;
		return false;
	};
	if (!hasLiveRouteContext(actor)) return reject(TacticalMoveFailure::LiveRouteContext);
	if (actor.vitals().health() < OKLIFE) return reject(TacticalMoveFailure::Health);
	if (actor.collapseState().tactical()) return reject(TacticalMoveFailure::Collapsed);
	if (gfGetNewPathThroughPeople) return reject(TacticalMoveFailure::ThroughPeoplePolicy);
	if (TileIsOutOfBounds(destinationGrid)) return reject(TacticalMoveFailure::DestinationBounds);
	// Stock's click in real time sends a merc who is on the move elsewhere: the
	// new route goes on from the tile they are stepping onto.
	const bool redirected = redirectable(actor);
	if (destinationGrid == (redirected ? actor.pathing().destinationGrid() : actor.position().gridNo()))
		return reject(TacticalMoveFailure::SameDestination);
	// Stock's exit walk goes only to an exit tile, on the ground, forwards
	// (SoldierOKForSectorExit: level 0; JumpIntoAdjacentSector: WALKING).
	EXITGRID exit;
	if (exitGridPath && (reverse || actor.position().level() != 0 ||
		!GetExitGrid(static_cast<UINT32>(destinationGrid), &exit))) return reject(TacticalMoveFailure::ExitGridDestination);
	if (!TacticalActorMobility::isValidMoveOrder(actor, movementMode)) return reject(TacticalMoveFailure::MovementMode);
	if ((gAnimControl[movementMode].uiFlags & ANIM_MOVING) == 0) return reject(TacticalMoveFailure::MovementAnimation);

	const std::uint16_t animationState = actor.animationPlayback().state();
	if (animationState >= NUMANIMATIONSTATES) return reject(TacticalMoveFailure::AnimationBounds);
	if ((gAnimControl[animationState].uiFlags &
			(ANIM_SPECIALMOVE | ANIM_NONINTERRUPT | ANIM_FIRE | ANIM_ATTACK |
			 ANIM_HITSTART | ANIM_HITFINISH | ANIM_HITSTOP | ANIM_HITWHENDOWN)) != 0)
		return reject(TacticalMoveFailure::AnimationActivity);
	const auto& intent = actor.animationIntent();
	const auto& activity = actor.animationActivity();
	if (intent.hasPendingAnimation()) return reject(TacticalMoveFailure::PendingAnimation);
	if (intent.hasSecondaryPendingAnimation()) return reject(TacticalMoveFailure::SecondaryAnimation);
	if (intent.hasPendingStance()) return reject(TacticalMoveFailure::PendingStance);
	if (intent.hasPendingDirection()) return reject(TacticalMoveFailure::PendingDirection);
	if (intent.continuesAfterStance()) return reject(TacticalMoveFailure::StanceContinuation);
	if (intent.stopPendingNextTile()) return reject(TacticalMoveFailure::StopNextTile);
	if (activity.turningUntilDone()) return reject(TacticalMoveFailure::TurningUntilDone);
	if (activity.turningFromProneMode()) return reject(TacticalMoveFailure::TurningFromProne);
	if (activity.turningToShoot()) return reject(TacticalMoveFailure::TurningToShoot);
	if (activity.turningToFall()) return reject(TacticalMoveFailure::TurningToFall);
	if (activity.nonInterruptible()) return reject(TacticalMoveFailure::NonInterruptible);
	if (activity.realtimeNonInterruptible()) return reject(TacticalMoveFailure::RealtimeNonInterruptible);
	if (activity.paused()) return reject(TacticalMoveFailure::AnimationPaused);
	if (activity.gettingHit()) return reject(TacticalMoveFailure::GettingHit);
	if (activity.holdAttackerUntilDone()) return reject(TacticalMoveFailure::HeldAttacker);
	if (activity.suppressionStanceChange()) return reject(TacticalMoveFailure::SuppressionStance);
	if (actor.pendingAction().active()) return reject(TacticalMoveFailure::PendingAction);
	// Somebody the squad escorts gets up for an order, as in stock.
	const bool escort = actor.roster().team() == gbPlayerNum && AM_AN_EPC((&actor));
	if ((actor.status().flags() & SOLDIER_LOCKPENDINGACTIONCOUNTER) != 0 ||
		((actor.status().flags() & SOLDIER_COWERING) != 0 && !escort)) return reject(TacticalMoveFailure::ActionLockOrCowering);
	if (actor.fireControl().bulletsLeft() > 0) return reject(TacticalMoveFailure::RemainingShots);
	if (actor.runtime().pendingAction.delayedDamage) return reject(TacticalMoveFailure::DelayedDamage);
	if (actor.movement().waitingForAction()) return reject(TacticalMoveFailure::WaitingAction);
	if (actor.movement().turnActive()) return reject(TacticalMoveFailure::MovementTurn);
	if (actor.pathing().desiredDirection() != actor.position().direction() && !redirected)
		return reject(TacticalMoveFailure::DirectionMismatch);
	// A halted merc's old route and its pause end with the new order, as in stock.
	const bool halted = haltedEnRoute(actor);
	if (!halted && !redirected && movementPausedEnRoute(actor)) return reject(TacticalMoveFailure::MovementPaused);
	if (actor.movement().continuedPathValid()) return reject(TacticalMoveFailure::ContinuedPath);
	if (actor.schedule().assigned()) return reject(TacticalMoveFailure::ScheduleAssigned);
	if (actor.schedule().doorContinuationPending()) return reject(TacticalMoveFailure::ScheduleDoor);

	const UINT16 pathSize = actor.pathing().pathSize();
	const UINT16 pathIndex = actor.pathing().pathIndex();
	if (pathSize > MAX_PATH_LIST_SIZE) return reject(TacticalMoveFailure::PathSize);
	if (pathIndex > MAX_PATH_LIST_SIZE) return reject(TacticalMoveFailure::PathIndex);
	if (pathIndex > pathSize) return reject(TacticalMoveFailure::PathIndexAfterEnd);
	if (pathIndex < pathSize && !halted && !redirected) return reject(TacticalMoveFailure::PathUnconsumed);
	const bool idleStance = IdleStance(animationState);
	// Turn-based JA2 can retain locomotion presentation after reaching the
	// final tile. Other action/transition animations are not an idle boundary.
	const bool completedLocomotion = pathSize != 0 &&
		actor.pathing().finalDestinationGrid() == actor.position().gridNo() &&
		(gAnimControl[animationState].uiFlags & ANIM_MOVING) != 0;
	const auto& movement = actor.movement();
	// Overhead clears a completed route before retaining the movement pose.
	// Its out-of-AP marker pauses that pose even when usable AP remain. Admit
	// that exact policy boundary without settling the actor or charging the
	// native run restart surcharge on the next route.
	const bool retainedLocomotion = retainedLocomotionAtDestination(actor);
	// A halted stride is as good a start. So is a merc who cowers under fire:
	// the player's order ends it (requestPath, stock's StopCowering).
	const bool haltedStride = halted && (gAnimControl[animationState].uiFlags & ANIM_MOVING) != 0;
	const bool cowering = TacticalActorConditions::isCowering(actor) &&
		(actor.identity().bodyType() <= REGFEMALE || escort) && actor.roster().team() == gbPlayerNum;
	// So does a merc's fidget (a stretch, a head turn, a stone tossed): stock plays
	// it for the mercs the player has not selected and the next order cuts it off.
	// The server selects nobody, so every merc fidgets now and then.
	const bool fidgeting = (gAnimControl[animationState].uiFlags & ANIM_MERCIDLE) != 0 &&
		actor.roster().team() == gbPlayerNum;
	if (!idleStance && !completedLocomotion && !retainedLocomotion && !haltedStride && !cowering && !fidgeting &&
		!redirected)
		return reject(TacticalMoveFailure::NonIdlePose);
	// A stopped, exhausted tile-wait route can retain a destination it never
	// reached. Permit a new explicit route only from an ordinary idle stance;
	// standing traversal preparations (notably HOPFENCE) were excluded above.
	// A player's merc takes a new order in any such wait, also in one with no way
	// left or one that has come to push through people; the order ends the wait
	// first (MoveToGridCommand), so its leave does not carry over.
	const bool ownMerc = actor.roster().team() == gbPlayerNum;
	const bool stoppedTileWait = movement.delayed() && (pathSize != 0 || ownMerc) && idleStance &&
		!movement.movementPaused() && !movement.outOfActionPoints() &&
		!movement.waitingForAction() && !movement.turnActive() &&
		!movement.continuedPathValid() && !movement.delayedByNetwork() &&
		(ownMerc || (movement.delayedFlags() & DELAYED_MOVEMENT_FLAG_PATH_THROUGH_PEOPLE) == 0) &&
		(ownMerc || !TileIsOutOfBounds(movement.delayedCauseGrid()));
	if ((movement.delayed() ||
		(pathSize != 0 && actor.pathing().finalDestinationGrid() != actor.position().gridNo())) &&
		!stoppedTileWait && !halted && !redirected)
		return reject(TacticalMoveFailure::RetainedRoute);
	// requestPath() only reports that a route/animation was accepted. The first
	// native HandleGoto step (and its AP check) happens later, so capture the
	// same first step here before allowing the command into the inbox.
	UINT8 direction = 0;
	const StepTargetScope from(actor, redirected);
	TacticalMoveFailure probeFailure = TacticalMoveFailure::None;
	if (!FindBestPathForMoveAdmission(actor, destinationGrid,
		actor.position().level(), movementMode, direction, &probeFailure, exitGridPath)) return reject(probeFailure);

	const INT32 nextGrid = NewGridNo(
		actor.position().gridNo(), DirectionInc(direction));
	if (diagnostic) { diagnostic->firstDirection = direction; diagnostic->nextGrid = nextGrid; }
	if (TileIsOutOfBounds(nextGrid)) return reject(TacticalMoveFailure::NextGridBounds);
	if (nextGrid == actor.position().gridNo()) return reject(TacticalMoveFailure::NextGridUnchanged);

	UINT16 effectiveMovementMode = movementMode;
	if (effectiveMovementMode == RUNNING && reverse)
		effectiveMovementMode = WALKING;
	if (TacticalActorMobility::inDeepWater(actor))
		effectiveMovementMode = DEEP_WATER_SWIM;
	else if (TacticalActorMobility::inWater(actor))
		effectiveMovementMode = WALKING;
	// The exit tile's cost is its terrain's on stock's exit walk (Points.cpp).
	const ExitGridPathScope exitPath(exitGridPath);
	const INT16 firstStepActionPoints = ActionPointCost(
		&actor, nextGrid, static_cast<INT8>(direction),
		effectiveMovementMode);
	if (diagnostic) { diagnostic->firstStepObserved = true; diagnostic->firstStepCost = firstStepActionPoints; }
	if (firstStepActionPoints < 0) return reject(TacticalMoveFailure::NegativeStepCost);
	if (!EnoughPoints(&actor, firstStepActionPoints, 0, FALSE)) return reject(TacticalMoveFailure::InsufficientPoints);

	return true;
}

bool TacticalActorRouteExecution::requestPath(
	TacticalActor& actor,
	std::int32_t destinationGrid,
	std::uint16_t movementAnimation,
	PathOrigin origin,
	bool forceRestart,
	bool replicate)
{
	// Overhead deliberately reaches the end sentinel of a full route before
	// requesting its next segment. ContinueMovement copies a fresh route before
	// indexing it; the consumed old buffer is not a step to dereference.
	const bool exhaustedContinuation = origin == PathOrigin::ContinueMovement &&
		!actor.collapseState().tactical() &&
		(actor.status().flags() & SOLDIER_COWERING) == 0 &&
		!TacticalActorConditions::isCowering(actor) &&
		actor.pathing().pathIndex() == MAX_PATH_LIST_SIZE &&
		actor.pathing().pathSize() == MAX_PATH_LIST_SIZE;
	if (!hasLiveRouteContext(actor) ||
		TileIsOutOfBounds(destinationGrid) ||
		movementAnimation >= NUMANIMATIONSTATES ||
		!isValidPathOrigin(origin) ||
		(actor.pathing().pathIndex() >= MAX_PATH_LIST_SIZE && !exhaustedContinuation) ||
		actor.pathing().pathSize() > MAX_PATH_LIST_SIZE)
	{
		return false;
	}
	if (continuesFromExistingDestination(actor, origin) &&
		(TileIsOutOfBounds(actor.pathing().destinationGrid()) ||
		 actor.movement().mode() >= NUMANIMATIONSTATES))
	{
		return false;
	}

	return requestPathUnchecked(
		actor,
		static_cast<INT32>(destinationGrid),
		static_cast<UINT16>(movementAnimation),
		origin,
		forceRestart ? TRUE : FALSE,
		replicate ? TRUE : FALSE);
}

bool TacticalActorRouteExecution::continueMovement(
	TacticalActor& actor)
{
	if (!hasLiveRouteContext(actor) ||
		actor.movement().mode() >= NUMANIMATIONSTATES ||
		TileIsOutOfBounds(actor.pathing().finalDestinationGrid()))
	{
		return false;
	}

	INT32 destinationGrid =
		actor.pathing().finalDestinationGrid();
	if (actor.movement().continuedPathValid())
	{
		destinationGrid = actor.movement().continuedPathGrid();
		if (TileIsOutOfBounds(destinationGrid))
			return false;
	}
	else
		actor.pendingAction().resetAnimationCount();

	if (!FindBestPath(
			&actor,
			destinationGrid,
			actor.position().level(),
			actor.movement().mode(),
			NO_COPYROUTE,
			0))
	{
		return false;
	}

	const INT16 actionPointCost =
		PtsToMoveDirection(&actor, static_cast<UINT8>(guiPathingData[0]));
	if (!EnoughPoints(
			&actor,
			actionPointCost,
			0,
			static_cast<BOOLEAN>(
				actor.roster().team() == gbPlayerNum)))
	{
		return false;
	}

	if (actor.roster().team() == gbPlayerNum)
	{
		TacticalActorBattleSounds::play(actor, BATTLE_SOUND_OK1);
		const INT32 faceIndex = actor.renderBindings().faceIndex();
		if (faceIndex >= 0 && faceIndex < NUM_FACE_SLOTS)
			gFacesData[faceIndex].fDisplayTextOver = FACE_ERASE_TEXT_OVER;
	}

	setOutOfActionPointsUnchecked(actor, FALSE, TRUE);
	SetUIBusy(actor.identity().id());
	return requestPath(
		actor,
		destinationGrid,
		actor.movement().mode(),
		PathOrigin::System,
		true);
}

bool TacticalActorRouteExecution::stop(TacticalActor& actor)
{
	if (!hasLiveRouteContext(actor))
		return false;

	actor.runtime().worldObject.reset();
	TacticalActorMedicalServices::cancelReceiving(actor);
	TacticalActorMedicalServices::cancelProviding(actor);
	if (!(gAnimControl[actor.animationPlayback().state()].uiFlags &
		ANIM_STATIONARY))
	{
		stopAtUnchecked(
			actor,
			actor.position().gridNo(),
			actor.position().direction());
	}
	actor.pathing().finalDestinationGrid() = actor.position().gridNo();
	return true;
}

bool TacticalActorRouteExecution::settleIntoStationaryStance(
	TacticalActor& actor)
{
	if (!hasLiveRouteContext(actor))
		return false;

	settleIntoStationaryStanceUnchecked(actor);
	return true;
}

bool TacticalActorRouteExecution::haltForSighting(
	TacticalActor& actor,
	bool sightingEnemy)
{
	if (!hasLiveRouteContext(actor) ||
		!hasValidVehicleContext(actor) ||
		HANDPOS >= actor.inventory().size())
		return false;

	haltForSightingUnchecked(actor, sightingEnemy ? TRUE : FALSE);
	return true;
}

bool TacticalActorRouteExecution::stopAt(
	TacticalActor& actor,
	std::int32_t gridNo,
	std::int8_t direction)
{
	if (!hasLiveRouteContext(actor) ||
		TileIsOutOfBounds(gridNo) ||
		direction < 0 || direction >= NUM_WORLD_DIRECTIONS)
	{
		return false;
	}

	stopAtUnchecked(
		actor,
		static_cast<INT32>(gridNo),
		static_cast<INT8>(direction));
	return true;
}
