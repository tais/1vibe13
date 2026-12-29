#include "DedicatedCoopMoveDiagnostic.h"
#include "DedicatedCoopInventoryDiagnostic.h"
#include "DedicatedCoopAttack.h"
#include "FireControlModel.h"
#include "TacticalActorAnimationTransitions.h"
#include "TacticalActorAnimationState.h"
#include "TacticalActorEvents.h"
#include "TacticalActorConditions.h"
#include "TacticalActorMovementState.h"
#include "TacticalActorPendingActionTypes.h"
#include "TacticalActorStateFlags.h"
#include "TacticalActorOrientation.h"
#include "TacticalActorRouteExecution.h"
#include "TacticalActorWorldPlacement.h"
#include "TacticalActorMobility.h"
#include "Simulation Commands.h"
#include "Arms Dealer Init.h"
#include "NPC.h"
#include "Dialogue Control.h"
#include "Explosion Control.h"
#include "interface Dialogue.h"
#include "Simulation Command Legacy.h"
#include "SoldierRepository.h"
#include "TacticalActorDragging.h"
#include "TacticalActorAiBehavior.h"
#include "TacticalActorInteractions.h"
#include "TacticalActorLongActions.h"
#include "TacticalActorRangedActions.h"
#include "TacticalActorTraversal.h"
#include "TacticalActorConsumables.h"
#include "TacticalActorWeaponHandling.h"
#include "TacticalActorMedicalSession.h"
#include "TacticalActorModifiers.h"
#include "TacticalActorLighting.h"
#include "TacticalWorldAdapter.h"

#include <array>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <limits>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <variant>

#include <Engine/Adapters/JA2/SimulationCommandExecutor.h>

#include "Animation Control.h"
#include "Animation Data.h"
#include "Soldier Ani.h"
#include "Font Control.h"
#include "Game Clock.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "VehiclePassengerHost.h"
#include "Grid Direction.h"
#include "Handle UI.h"
#include "Handle Items.h"
#include "Handle Doors.h"
#include "Interface.h"
#include "Interactive Tiles.h"
#include "Interface Panels.h"
#include "Interface Items.h"
#include "Isometric Utils.h"
#include "Items.h"
#include "HandItemUse.h"
#include "ItemBoxActions.h"
#include "message.h"
#include "random.h"
#include "TacticalActorEquipment.h"
#include "UI Cursors.h"
#include "LOS.h"
#include "Map Information.h"
#include "Keys.h"
#include "LaptopSave.h"
#include "Overhead.h"
#include "PATHAI.H"
#include "Points.h"
#include "TacticalActor.h"
#include "Soldier Add.h"
#include "Soldier Functions.h"
#include "Soldier Profile Constants.h"
#include "Soldier macros.h"
#include "Squads.h"
#include "TacticalEntityHost.h"
#include "TacticalInterruptHost.h"
#include "TacticalWorldItemHost.h"
#include "TeamTurns.h"
#include "Vehicles.h"
#include "Weapons.h"
#include "connect.h"
#include "CampaignLedger.h"
#include "finances.h"
#include "opplist.h"
#include "soldier tile.h"
#include "structure.h"
#include "worlddef.h"
#include "worldman.h"
#include "World Tile Map.h"
#include "ai.h"
#include "Soldier Profile.h"

extern BOOLEAN gfAutofireInitBulletNum;
extern BOOLEAN gfDedicatedServer;

namespace
{
	static_assert(
		TacticalMaximumVehicleSeats == MAXPASSENGERS,
		"public vehicle command seat bound must match legacy passenger storage");
	static_assert(
		TacticalBulkReloadActorCapacity ==
			CODE_MAXIMUM_NUMBER_OF_PLAYER_MERCS +
			CODE_MAXIMUM_NUMBER_OF_PLAYER_VEHICLES,
		"public bulk-reload roster bound must match legacy player storage");

	DedicatedCoopStanceAnswer AnswerStance(TacticalActor& soldier, UINT8 stance) noexcept
	{
		if (soldier.animationPlayback().state() >= NUMANIMATIONSTATES ||
			soldier.animationActivity().nonInterruptible())
			return DedicatedCoopStanceAnswer::NotNow;
		if (!TacticalActorMobility::isValidStance(soldier, stance))
			return DedicatedCoopStanceAnswer::NotHere;
		const INT16 cost = GetAPsToChangeStance(&soldier, stance);
		return cost < 0 || !EnoughPoints(&soldier, cost, 0, FALSE)
			? DedicatedCoopStanceAnswer::TooFewPoints : DedicatedCoopStanceAnswer::Allowed;
	}

	// Stock's stance change for a merc on the move in real time: they go on along
	// their route in the new stance's way of walking.
	void ContinueWalkInStance(TacticalActor& soldier, UINT8 stance)
	{
		soldier.movement().mode() =
			TacticalActorMobility::movementStateForStance(soldier, stance);
		soldier.animationIntent().clearDesiredHeight();
		soldier.movement().requestGridUpdateSuppression();
		TacticalActorAnimationTransitions::changeState(soldier,
			soldier.movement().mode(), 0, FALSE);
	}
	static_assert(
		TacticalWeaponModeCount == NUM_WEAPON_MODES,
		"public weapon-configuration mode bound must match JA2");
	static_assert(
		TacticalMinimumScopeMode == USE_ALT_WEAPON_HOLD &&
			TacticalScopeModeCount == NUM_SCOPE_MODES,
		"public weapon-configuration scope bound must match JA2");
	static_assert(
		TacticalNoProfile == NO_PROFILE,
		"public no-profile value must match JA2");
	static_assert(
		TacticalTraversalPathCapacity == MAX_PATH_LIST_SIZE,
		"public traversal path bound must match JA2 route storage");

	struct SimulationCommandFrameBudget
	{
		std::uint64_t frameSequence = 0;
		std::size_t maximumCommands = 64;
		std::size_t consumedCommands = 0;
		bool initialized = false;
	};

	SimulationCommandFrameBudget& FrameBudget() noexcept
	{
		static SimulationCommandFrameBudget budget;
		return budget;
	}

	SimulationCommandExecutionSink*& ApplicationExecutionSink() noexcept
	{
		static SimulationCommandExecutionSink* sink = nullptr;
		return sink;
	}

	struct SimulationCommandExecutionContext
	{
		bool active = false;
		SimulationCommandSource source = SimulationCommandSource::System;
	};

	SimulationCommandExecutionContext& CurrentExecutionContext() noexcept
	{
		static thread_local SimulationCommandExecutionContext context;
		return context;
	}

	class ScopedSimulationCommandExecutionContext
	{
	public:
		explicit ScopedSimulationCommandExecutionContext(
			SimulationCommandSource source) noexcept
			: previous_(CurrentExecutionContext())
		{
			CurrentExecutionContext() =
				SimulationCommandExecutionContext{true, source};
		}

		~ScopedSimulationCommandExecutionContext()
		{
			CurrentExecutionContext() = previous_;
		}

		ScopedSimulationCommandExecutionContext(
			const ScopedSimulationCommandExecutionContext&) = delete;
		ScopedSimulationCommandExecutionContext& operator=(
			const ScopedSimulationCommandExecutionContext&) = delete;

	private:
		SimulationCommandExecutionContext previous_;
	};

	bool HasNetworkPeerTacticalExecutionContext() noexcept
	{
		if (!IsJa2TacticalWorldLoaded() || gbPlayerNum >= MAXTEAMS)
			return false;
		if (!IsJa2TacticalCombatActive()) return true;
		return IsJa2TacticalTurnBased() &&
			GetJa2TacticalCurrentTeam() == gbPlayerNum &&
			GetJa2PendingTacticalCombatActions() == 0 &&
			CaptureJa2TacticalInterruptProjection().phase !=
				Ja2TacticalInterruptPhase::Resolving;
	}

	bool HasEndTurnExecutionContext(
		const EndTurnCommand& command) noexcept
	{
		if (!IsJa2TacticalWorldLoaded() ||
			!IsJa2TacticalTurnBasedCombat() ||
			GetJa2TacticalCurrentTeam() >= MAXTEAMS)
			return false;
		if (command.authority !=
			TacticalCommandAuthorityPolicy::DedicatedCoop)
			return true;
		if ((command.source != SimulationCommandSource::NetworkPeer &&
			 command.source != SimulationCommandSource::Replay) ||
			!HasNetworkPeerTacticalExecutionContext() ||
			CaptureJa2TacticalInterruptProjection().phase ==
				Ja2TacticalInterruptPhase::Active ||
			gbPlayerNum >= MAXTEAMS - 1)
			return false;
		return command.nextTeam ==
			static_cast<std::uint8_t>(gbPlayerNum + 1);
	}

	TacticalActor* ResolveLiveCommandActor(TacticalEntityId actor) noexcept
	{
		if (!IsJa2TacticalWorldLoaded()) return nullptr;
		TacticalActor* soldier = ResolveJa2TacticalEntity(actor);
		if (!soldier || !soldier->roster().inSector()) return nullptr;
		return soldier;
	}

	// Stock's click with a driver selected moves the vehicle (Handle UI.cpp), unless the
	// players' settings keep vehicles where they stand.
	bool DrivenByOwnMerc(const TacticalActor& vehicle) noexcept
	{
		if ((vehicle.status().flags() & SOLDIER_VEHICLE) == 0 || !gGameExternalOptions.fAllowDrivingVehiclesInTactical ||
			!VehicleIdIsValid(vehicle.vehicleState().tacticalVehicleId())) return false;
		const TacticalActor* const driver = ResolveJa2TacticalEntity(
			GetJa2VehicleDriverActor(static_cast<std::size_t>(vehicle.vehicleState().tacticalVehicleId())));
		return driver != nullptr && OK_CONTROLLABLE_MERC(driver) &&
			driver->deployment().vehicleId() == vehicle.vehicleState().tacticalVehicleId();
	}

	TacticalActor* ResolveCoopAuthorizedLegacyCommandActor(
		TacticalEntityId actor,
		SimulationCommandSource source,
		TacticalCommandAuthorityPolicy authority) noexcept
	{
		TacticalActor* const soldier = ResolveLiveCommandActor(actor);
		if (!soldier || authority !=
			TacticalCommandAuthorityPolicy::DedicatedCoop)
			return soldier;
		if ((source != SimulationCommandSource::NetworkPeer &&
			 source != SimulationCommandSource::Replay) ||
			!HasNetworkPeerTacticalExecutionContext() ||
			(CaptureJa2TacticalInterruptProjection().phase ==
				Ja2TacticalInterruptPhase::Active &&
			 !IsJa2TacticalInterruptActorEligible(actor)) ||
			OK_CONTROLLABLE_MERC(soldier) == FALSE ||
			soldier->assignment().current() >= ON_DUTY ||
			((soldier->status().flags() &
				(SOLDIER_VEHICLE | SOLDIER_DRIVER | SOLDIER_PASSENGER)) != 0 && !DrivenByOwnMerc(*soldier)))
			return nullptr;
		return soldier;
	}

	// No burst or autofire is under way. Stock keeps the burst counter at 1 (and
	// the autofire count at the chosen number of rounds) while burst or auto is
	// merely selected; it only climbs while the rounds are being fired.
	bool FireSequenceIdle(const TacticalActor& actor) noexcept
	{
		const INT8 mode = actor.attackSelection().weaponMode();
		const bool repeating = mode == WM_BURST || mode == WM_AUTOFIRE || mode == WM_ATTACHED_GL_BURST ||
			mode == WM_ATTACHED_GL_AUTO || mode == WM_ATTACHED_UB_BURST || mode == WM_ATTACHED_UB_AUTO;
		// A throw is under way from the stock toss until its launch keyframe (the
		// combat-action count only covers the object once it flies).
		if (actor.pendingItem().hasObject()) return false;
		return repeating ? actor.fireControl().burstCounter() <= 1
			: actor.fireControl().burstCounter() == 0 && actor.fireControl().autofireShots() == 0;
	}

	static_assert(FireControlModel::BurstMode(WM_BURST) && FireControlModel::BurstMode(WM_ATTACHED_GL_BURST) &&
		FireControlModel::BurstMode(WM_ATTACHED_UB_BURST) && FireControlModel::FullAutoMode(WM_AUTOFIRE) &&
		FireControlModel::FullAutoMode(WM_ATTACHED_GL_AUTO) && FireControlModel::FullAutoMode(WM_ATTACHED_UB_AUTO),
		"the fire modes of the co-op cursor rules must be stock's");
	static_assert(static_cast<int>(FireControlModel::BodyPart::Anywhere) == AIM_SHOT_RANDOM &&
		static_cast<int>(FireControlModel::BodyPart::Head) == AIM_SHOT_HEAD &&
		static_cast<int>(FireControlModel::BodyPart::Torso) == AIM_SHOT_TORSO &&
		static_cast<int>(FireControlModel::BodyPart::Legs) == AIM_SHOT_LEGS,
		"the body parts of the co-op cursor rules must be stock's");
	static_assert(FireControlModel::MaximumRounds == TacticalMaximumAutofireRounds &&
		FireControlModel::MaximumSpreadTiles == TacticalMaximumSpreadTiles &&
		TacticalMaximumSpreadTiles == MAX_BURST_SPREAD_TARGETS &&
		TacticalMaximumShotChances == CTH_BURST_SAMPLE_CAPACITY,
		"the bounds of a co-op shot must be stock's");

	// Stock's cursor keeps the rounds of full auto, the aimed body part and the
	// spread in the merc itself. A co-op order carries them instead: this puts
	// them on the merc for a price, a check or the attack, and takes them off
	// again unless the attack keeps them.
	class OrderedFireControl
	{
	public:
		OrderedFireControl(TacticalActor& actor, std::uint8_t rounds, std::uint8_t bodyPart) noexcept
			: actor_(actor), rounds_(actor.fireControl().autofireShots()),
			  lastStep_(actor.fireControl().autofireLastStep()), spread_(actor.fireControl().spreadIndex()),
			  shotLocation_(actor.attackSelection().shotLocation()),
			  meleeLocation_(actor.attackSelection().meleeLocation())
		{
			std::copy(std::begin(actor.fireControl().spreadLocations()),
				std::end(actor.fireControl().spreadLocations()), tiles_.begin());
			auto& fire = actor.fireControl();
			if (FireControlModel::FullAutoMode(actor.attackSelection().weaponMode()))
				fire.autofireShots() = rounds != 0 ? rounds : 1;
			fire.autofireLastStep() = FALSE;
			fire.spreadIndex() = FALSE;
			actor.attackSelection().shotLocation() = bodyPart;
			actor.attackSelection().meleeLocation() = bodyPart;
		}
		~OrderedFireControl()
		{
			if (kept_) return;
			auto& fire = actor_.fireControl();
			fire.autofireShots() = rounds_;
			fire.autofireLastStep() = lastStep_;
			fire.spreadIndex() = spread_;
			std::copy(tiles_.begin(), tiles_.end(), std::begin(fire.spreadLocations()));
			actor_.attackSelection().shotLocation() = shotLocation_;
			actor_.attackSelection().meleeLocation() = meleeLocation_;
		}
		OrderedFireControl(const OrderedFireControl&) = delete;
		OrderedFireControl& operator=(const OrderedFireControl&) = delete;
		void spreadOver(const std::array<std::int32_t, TacticalMaximumSpreadTiles>& tiles) noexcept
		{
			std::copy(tiles.begin(), tiles.end(), std::begin(actor_.fireControl().spreadLocations()));
			actor_.fireControl().spreadIndex() = TRUE;
		}
		void keep() noexcept { kept_ = true; }

	private:
		TacticalActor& actor_;
		UINT8 rounds_;
		BOOLEAN lastStep_;
		BOOLEAN spread_;
		UINT8 shotLocation_;
		UINT8 meleeLocation_;
		std::array<INT32, TacticalMaximumSpreadTiles> tiles_{};
		bool kept_ = false;
	};

	// The rounds full auto can fire: those in the gun it is fired with (the one
	// under the barrel has its own), and with a gun in each hand no more than in
	// the emptier one, as stock's cursor counts them.
	int LoadedAutofireRounds(TacticalActor& actor) noexcept
	{
		OBJECTTYPE& hand = actor.inventory()[HANDPOS];
		if (!hand.exists()) return 0;
		int loaded = 0;
		if (actor.attackSelection().weaponMode() == WM_ATTACHED_GL_AUTO)
		{
			const OBJECTTYPE* const grenades = FindLaunchableAttachment(&hand, GetAttachedGrenadeLauncher(&hand));
			loaded = grenades != nullptr && grenades->exists() ? grenades->ubNumberOfObjects : 0;
		}
		else
		{
			OBJECTTYPE* const used = TacticalActorEquipment::usedWeapon(actor, &hand);
			loaded = used != nullptr && used->exists() ? (*used)[0]->data.gun.ubGunShotsLeft : 0;
			if (actor.attackSelection().weaponMode() == WM_AUTOFIRE &&
				TacticalActorWeaponHandling::isValidSecondHandBurst(actor))
				loaded = (std::min)(loaded, static_cast<int>(actor.inventory()[SECONDHANDPOS][0]->data.gun.ubGunShotsLeft));
		}
		return (std::min)(loaded, FireControlModel::MaximumRounds);
	}

	// An order names rounds only in full auto, and none that are not loaded.
	bool CanFireOrderedRounds(TacticalActor& actor, std::uint8_t rounds) noexcept
	{
		return rounds == 0 || (FireControlModel::FullAutoMode(actor.attackSelection().weaponMode()) &&
			rounds <= LoadedAutofireRounds(actor));
	}

	// What `rounds` rounds of full auto at the tile cost, for the rules of
	// FireControlModel. Only under an OrderedFireControl, which puts the count back.
	auto AutofirePrice(TacticalActor& actor, INT32 grid, INT16 aimTime) noexcept
	{
		return [&actor, grid, aimTime](int rounds) noexcept {
			actor.fireControl().autofireShots() = static_cast<UINT8>(rounds);
			return static_cast<int>(CalcTotalAPsToAttack(&actor, grid, TRUE, aimTime));
		};
	}

	auto CanPay(TacticalActor& actor) noexcept
	{
		return [&actor](int points) noexcept {
			return points >= 0 && EnoughPoints(&actor, static_cast<INT16>(points), 0, FALSE) != FALSE;
		};
	}

	// The rounds an order without a number fires, 0 where rounds mean nothing.
	// Turn-based this is where stock's cursor starts to count: the number set for
	// the class of gun, or as many as can be paid with the best aim. In real time
	// stock fires six. A drag over more tiles than that raises the count, as in
	// stock: one round for each tile.
	std::uint8_t ProposedAutofireRounds(TacticalActor& actor, INT32 grid, std::uint8_t aimTime,
		std::uint8_t tiles = 0) noexcept
	{
		if (!FireControlModel::FullAutoMode(actor.attackSelection().weaponMode()) || TileIsOutOfBounds(grid) ||
			!actor.inventory()[HANDPOS].exists())
			return 0;
		const OrderedFireControl control(actor, 1, AIM_SHOT_RANDOM);
		const int loaded = LoadedAutofireRounds(actor);
		if (loaded < 1) return 0;
		if (!IsJa2TacticalTurnBasedCombat())
			return static_cast<std::uint8_t>((std::min)(loaded, FireControlModel::RealTimeRounds));
		const int wanted = DefaultAutofireBulletsByGunClass(&actor);
		const INT16 aim = wanted == 0 ? static_cast<INT16>(AllowedAimingLevels(&actor, grid)) : static_cast<INT16>(aimTime);
		return static_cast<std::uint8_t>(FireControlModel::AffordedRounds(
			wanted == 0 ? loaded : (std::max)(wanted, static_cast<int>(tiles)), loaded,
			AutofirePrice(actor, grid, aim), CanPay(actor)));
	}

	// The aim of a shot. In real time nobody sets one: stock's click then gives
	// every attack all the aim that the weapon allows at that range.
	std::uint8_t ShotAimTime(TacticalActor& actor, INT32 grid, std::uint8_t ordered) noexcept
	{
		if (IsJa2TacticalTurnBasedCombat() || TileIsOutOfBounds(grid) ||
			actor.attackSelection().hand() != HANDPOS || !actor.inventory()[HANDPOS].exists())
			return ordered;
		return static_cast<std::uint8_t>((std::min)(static_cast<int>(AllowedAimingLevels(&actor, grid)),
			static_cast<int>(TacticalMaximumAimedFirearmAimTime)));
	}

	// How many rounds a burst or full auto fires; 0 for a single shot.
	std::size_t RepeatingRounds(TacticalActor& actor, std::uint8_t rounds) noexcept
	{
		const INT8 mode = actor.attackSelection().weaponMode();
		OBJECTTYPE& hand = actor.inventory()[HANDPOS];
		if (FireControlModel::FullAutoMode(mode)) return rounds != 0 ? rounds : 1;
		if (!FireControlModel::BurstMode(mode) || !hand.exists()) return 0;
		if (mode == WM_ATTACHED_GL_BURST)
		{
			const UINT16 launcher = GetAttachedGrenadeLauncher(&hand);
			return launcher < MAXITEMS ? Weapon[launcher].ubShotsPerBurst : 0;
		}
		OBJECTTYPE* const used = TacticalActorEquipment::usedWeapon(actor, &hand);
		return used != nullptr ? GetShotsPerBurst(used) : 0;
	}

	// What the aim of a blow costs: nothing, or the one level stock's cursor
	// offers. The blow itself counts it double (UseBlade, UseHandToHand).
	INT16 MeleeAimTime(bool aimed, bool blade) noexcept
	{
		return static_cast<INT16>(!aimed ? 0 : (blade ? REFINE_KNIFE_2 : REFINE_PUNCH_2) / 2);
	}

	// Somebody the attacker's side has lost, as the attacks themselves see it: no preview
	// says anything about them, as even the price would tell how far away they are.
	bool LostFromSight(const TacticalActor& attacker, const TacticalActor& person) noexcept
	{
		const SoldierID id = person.identity().id();
		return person.roster().team() != attacker.roster().team() &&
			attacker.awareness().opponentKnowledge()[id] != SEEN_CURRENTLY &&
			gbPublicOpplist[attacker.roster().team()][id] != SEEN_CURRENTLY;
	}

	// Where no weapon can be raised or struck with, the attack would never end:
	// someone who collapsed (out of breath, hurt) or swims in deep water, which
	// stock's cursor refuses, and someone in an animation that may not be cut off.
	bool CanAttackFromPose(const TacticalActor& actor) noexcept
	{
		return !actor.collapseState().tactical() && !actor.collapseState().breathTriggered() &&
			!actor.animationActivity().nonInterruptible() &&
			(actor.position().level() != FIRST_LEVEL ||
			 !WaterTooDeepForAttacks(actor.position().gridNo(), actor.position().level()));
	}

	// A rifle grenade is driven by a round in the rifle (stock's cursor refuses
	// it with an empty one); EnoughAmmo looks at the grenade alone.
	bool RifleGrenadeHasItsRound(TacticalActor& actor) noexcept
	{
		OBJECTTYPE& hand = actor.inventory()[HANDPOS];
		return actor.attackSelection().weaponMode() != WM_ATTACHED_GL ||
			!HasAttachmentOfClass(&hand, AC_RIFLEGRENADE) || hand[0]->data.gun.ubGunShotsLeft > 0;
	}

	bool ResolveAimedFirearmAttack(
		const AimedFirearmAttackCommand& command,
		TacticalActor*& soldier,
		TacticalActor*& target) noexcept
	{
		soldier = nullptr;
		target = nullptr;
		if (!IsSimulationSynchronizationSource(command.source) ||
			command.aimTime > TacticalMaximumAimedFirearmAimTime ||
			command.soldier == command.target ||
			!IsJa2TacticalWorldLoaded())
			return false;
		if (IsJa2TacticalTurnBasedCombat() &&
			(GetJa2TacticalCurrentTeam() != gbPlayerNum ||
			 GetJa2PendingTacticalCombatActions() != 0 ||
			 CaptureJa2TacticalInterruptProjection().phase ==
				Ja2TacticalInterruptPhase::Resolving))
			return false;

		TacticalActor* const resolvedSoldier =
			ResolveLiveCommandActor(command.soldier);
		TacticalActor* const resolvedTarget =
			ResolveLiveCommandActor(command.target);
		if (!resolvedSoldier || !resolvedTarget ||
			(CaptureJa2TacticalInterruptProjection().phase ==
				Ja2TacticalInterruptPhase::Active &&
			 !IsJa2TacticalInterruptActorEligible(command.soldier)) ||
			OK_CONTROLLABLE_MERC(resolvedSoldier) == FALSE ||
			resolvedSoldier->roster().team() != gbPlayerNum ||
			OK_ENEMY_MERC(resolvedTarget) == FALSE ||
			resolvedTarget->position().gridNo() !=
				command.expectedTargetGrid ||
			// Straight above or below: no shot can be fired there.
			resolvedSoldier->position().gridNo() ==
				command.expectedTargetGrid ||
			resolvedTarget->position().level() !=
				command.expectedTargetLevel)
			return false;
		const SoldierID targetId = resolvedTarget->identity().id();
		if (resolvedSoldier->awareness().opponentKnowledge()[targetId] !=
				SEEN_CURRENTLY &&
			gbPublicOpplist[resolvedSoldier->roster().team()][targetId] !=
				SEEN_CURRENTLY)
			return false;

		// A bayonet is no shot: FireWeapon turns the mode into a blade attack
		// and UseBlade strikes whoever stands on the tile, at any distance.
		if (resolvedSoldier->attackSelection().hand() != HANDPOS ||
			resolvedSoldier->attackSelection().weaponMode() ==
				WM_ATTACHED_BAYONET ||
			!CanAttackFromPose(*resolvedSoldier) ||
			!FireSequenceIdle(*resolvedSoldier) ||
			resolvedSoldier->fireControl().reloading())
			return false;
		const OBJECTTYPE& hand = resolvedSoldier->inventory()[HANDPOS];
		if (!hand.exists() || hand.usItem != command.expectedHandItem ||
			command.expectedHandItem >= MAXITEMS ||
			!IsDedicatedCoopAimedWeapon(static_cast<std::uint16_t>(command.expectedHandItem)) ||
			(resolvedSoldier->attackSelection().weaponMode() == WM_NORMAL &&
			 Weapon[Item[command.expectedHandItem].ubClassIndex].NoSemiAuto) ||
			HandItemWorks(resolvedSoldier, HANDPOS) == FALSE ||
			EnoughAmmo(resolvedSoldier, FALSE, HANDPOS) == FALSE ||
			!RifleGrenadeHasItsRound(*resolvedSoldier) ||
			command.aimTime > AllowedAimingLevels(
				resolvedSoldier, command.expectedTargetGrid))
			return false;
		const OrderedFireControl control(*resolvedSoldier, command.rounds, command.bodyPart);
		if (!CanFireOrderedRounds(*resolvedSoldier, command.rounds)) return false;
		const INT16 actionPointCost = CalcTotalAPsToAttack(
			resolvedSoldier, command.expectedTargetGrid, TRUE,
			static_cast<INT16>(command.aimTime));
		if (actionPointCost < 0 ||
			EnoughPoints(resolvedSoldier, actionPointCost, 0, FALSE) == FALSE)
			return false;

		soldier = resolvedSoldier;
		target = resolvedTarget;
		return true;
	}

	bool ResolveAuthoritativeReload(
		const ReloadWeaponCommand& command,
		TacticalActor*& soldier) noexcept
	{
		soldier = nullptr;
		if (command.authority !=
				TacticalCommandAuthorityPolicy::DedicatedCoop ||
			!command.reloadEvenIfNotEmpty)
			return false;

		TacticalActor* const resolved =
			ResolveCoopAuthorizedLegacyCommandActor(
				command.soldier, command.source, command.authority);
		if (!resolved ||
			resolved->roster().team() != gbPlayerNum ||
			resolved->attackSelection().hand() != HANDPOS ||
			!FireSequenceIdle(*resolved) ||
			resolved->fireControl().reloading())
			return false;

		const std::uint16_t animation =
			resolved->animationPlayback().state();
		if (animation >= NUMANIMATIONSTATES ||
			(gAnimControl[animation].uiFlags & ANIM_FIRE) != 0)
			return false;
		const std::int8_t weaponMode =
			resolved->attackSelection().weaponMode();
		// This first co-op reload slice deliberately excludes attached weapon
		// modes. AutoReload's native primary/dual-hand policy remains intact.
		if (weaponMode < WM_NORMAL || weaponMode > WM_AUTOFIRE)
			return false;

		OBJECTTYPE& hand = resolved->inventory()[HANDPOS];
		if (!hand.exists() || hand.usItem >= MAXITEMS)
			return false;
		OBJECTTYPE* const usedWeapon =
			TacticalActorEquipment::usedWeapon(*resolved, &hand);
		if (!usedWeapon || !usedWeapon->exists() ||
			usedWeapon->usItem >= MAXITEMS ||
			(*usedWeapon)[0]->data.objectStatus < USABLE ||
			(Item[usedWeapon->usItem].usItemClass != IC_GUN &&
			 Item[usedWeapon->usItem].usItemClass != IC_LAUNCHER))
			return false;

		const bool primaryNeedsChamber =
			(*usedWeapon)[0]->data.gun.ubGunShotsLeft != 0 &&
			((*usedWeapon)[0]->data.gun.ubGunState &
				GS_CARTRIDGE_IN_CHAMBER) == 0;
		const OBJECTTYPE& secondHand = resolved->inventory()[SECONDHANDPOS];
		const bool secondNeedsChamber =
			TacticalActorWeaponHandling::isValidSecondHandShot(*resolved) &&
			secondHand.exists() && secondHand.usItem < MAXITEMS &&
			secondHand[0]->data.gun.ubGunShotsLeft != 0 &&
			(secondHand[0]->data.gun.ubGunState &
				GS_CARTRIDGE_IN_CHAMBER) == 0;
		INT8 ammoSlot = NO_SLOT;
		if (!primaryNeedsChamber && !secondNeedsChamber)
			ammoSlot = FindAmmoToReload(resolved, HANDPOS, NO_SLOT);
		if (!primaryNeedsChamber && !secondNeedsChamber &&
			(ammoSlot == NO_SLOT || ammoSlot < 0 ||
			 static_cast<std::size_t>(ammoSlot) >=
				 resolved->inventory().size()))
			return false;
		if (ammoSlot != NO_SLOT && ammoSlot != HANDPOS)
		{
			const OBJECTTYPE& ammunition = resolved->inventory()[ammoSlot];
			if (!ammunition.exists() || ammunition.usItem >= MAXITEMS)
				return false;
		}

		const INT16 actionPointCost =
			GetAPsToAutoReload(resolved, command.reloadEvenIfNotEmpty);
		if (actionPointCost < 0 ||
			EnoughPoints(resolved, actionPointCost, 0, FALSE) == FALSE)
			return false;
		soldier = resolved;
		return true;
	}

	TacticalActor* ResolveWeaponConfigurationActor(
		TacticalEntityId actor) noexcept
	{
		// Equipment reconciliation also runs for mercs viewed from the map
		// screen. Exact entity identity is still required, but a loaded tactical
		// world and in-sector membership are not.
		return ResolveJa2TacticalEntity(actor);
	}

	void ApplyWeaponConfigurationResult(
		TacticalActor& soldier,
		const TacticalWeaponConfigurationResult& result) noexcept
	{
		soldier.attackSelection().weaponMode() = result.weaponMode;
		soldier.attackSelection().scopeMode() = result.scopeMode;
		soldier.fireControl().burstCounter() = result.burstCounter;
		soldier.fireControl().autofireShots() = result.autofireShots;
		soldier.fireControl().selectBarrelMode(result.barrelMode);
		soldier.fireControl().setGrenadeLauncherDelay(
			result.grenadeLauncherDelay);
		soldier.aiPlanning().shownAimTime() = result.shownAimTime;
		if (result.resetAutofireBulletInitialization)
			gfAutofireInitBulletNum = FALSE;
	}

	void ApplyWeaponConfigurationPresentation(
		TacticalActor& soldier,
		TacticalWeaponConfigurationPostApplyPolicy policy)
	{
		if (policy == TacticalWeaponConfigurationPostApplyPolicy::None)
			return;
		DirtyMercPanelInterface(&soldier, DIRTYLEVEL2);
		if (policy ==
				TacticalWeaponConfigurationPostApplyPolicy::
					DirtyMercPanelAndCursor ||
			policy ==
				TacticalWeaponConfigurationPostApplyPolicy::
					DirtyMercPanelCursorAndSight)
			gfUIForceReExamineCursorData = TRUE;
		if (policy ==
			TacticalWeaponConfigurationPostApplyPolicy::
				DirtyMercPanelCursorAndSight)
			ManLooksForOtherTeams(&soldier);
	}

	// Private composite-safe equipment core: the caller has already admitted
	// its retained command. No nested System command is dispatched here.
	void ApplyResolvedEquipmentChange(TacticalActor& soldier,
		const TacticalWeaponConfigurationResult& result,
		TacticalWeaponConfigurationPostApplyPolicy policy, UINT32 slot,
		UINT16 previousItem, UINT16 changedItem, bool refreshHand)
	{
		ApplyWeaponConfigurationResult(soldier, result);
		ApplyWeaponConfigurationPresentation(soldier, policy);
		CompleteEquipmentTacticalEffects(soldier, slot, previousItem, changedItem, refreshHand);
	}

	bool IsAttachedLauncherWeaponMode(std::int8_t weaponMode) noexcept
	{
		return weaponMode == WM_ATTACHED_GL ||
			weaponMode == WM_ATTACHED_GL_BURST ||
			weaponMode == WM_ATTACHED_GL_AUTO;
	}

	// The item stock's click gives to HandleItem: the launcher or the gun under
	// the barrel, not the rifle that holds it. The price that is taken, the sound,
	// the bullets and the merc's records go by it.
	UINT16 StockAttackItem(TacticalActor& actor) noexcept
	{
		OBJECTTYPE& hand = actor.inventory()[HANDPOS];
		if (!IsAttachedLauncherWeaponMode(actor.attackSelection().weaponMode()))
			return TacticalActorEquipment::usedWeaponNumber(actor, &hand);
		// HandleItem says yes to an item of another class and does nothing, and then
		// the attack would never end.
		const UINT16 launcher = GetAttachedGrenadeLauncher(&hand);
		return launcher < MAXITEMS && Item[launcher].usItemClass == IC_LAUNCHER ? launcher : hand.usItem;
	}

	bool ResolveExpectedWeaponConfiguration(
		TacticalActor& soldier,
		const ApplyWeaponConfigurationCommand& command,
		TacticalWeaponConfigurationResult& expected,
		bool& expectedHandItemRefresh)
	{
		expectedHandItemRefresh = false;
		switch (command.cause)
		{
			case TacticalWeaponConfigurationCause::EquipmentChanged:
				if (command.inventoryPosition >= NUM_INV_SLOTS ||
					command.previousItem >= MAXITEMS ||
					command.changedItem >= MAXITEMS ||
					soldier.inventory()[command.inventoryPosition].usItem !=
						command.changedItem)
					return false;
				(void)ResolveEquipmentTacticalWeaponConfiguration(
					soldier,
					static_cast<UINT32>(command.inventoryPosition),
					static_cast<UINT16>(command.previousItem),
					static_cast<UINT16>(command.changedItem), expected,
					expectedHandItemRefresh);
				return true;
			case TacticalWeaponConfigurationCause::LauncherUnavailable:
				if (!IsAttachedLauncherWeaponMode(
						soldier.attackSelection().weaponMode()) ||
					!soldier.inventory()[HANDPOS].exists() ||
					!IsGrenadeLauncherAttached(
						&soldier.inventory()[HANDPOS]) ||
					EnoughAmmo(&soldier, FALSE, HANDPOS))
					return false;
				return ResolveNextTacticalWeaponConfiguration(
					soldier, expected);
			case TacticalWeaponConfigurationCause::FriendlyRetaliation:
				if (soldier.fireControl().burstCounter() != 0 ||
					!IsGunBurstCapable(
						&soldier.inventory()[HANDPOS], FALSE, &soldier))
					return false;
				return ResolveNextTacticalWeaponConfiguration(
					soldier, expected);
			case TacticalWeaponConfigurationCause::ScopeAttachmentChanged:
				return ResolveNextTacticalScopeConfiguration(
					soldier, NOWHERE, expected);
			case TacticalWeaponConfigurationCause::
				AttachedLauncherShotCompleted:
				if (!IsAttachedLauncherWeaponMode(
						soldier.attackSelection().weaponMode()))
					return false;
				expected = ResolveDefaultTacticalWeaponConfiguration(
					soldier,
					static_cast<UINT16>(command.handItem));
				return true;
		}
		return false;
	}

	SimulationCommandDispatchResult InvalidCommandActorResult() noexcept
	{
		SimulationCommandDispatchResult result;
		result.status = SimulationCommandDispatchStatus::InvalidActor;
		result.tick =
			GetGameContext().runtime().simulationTicks().completedTickSequence();
		return result;
	}

	SimulationCommandDispatchResult InvalidCommandDomainResult() noexcept
	{
		SimulationCommandDispatchResult result;
		result.status = SimulationCommandDispatchStatus::InvalidDomain;
		result.tick =
			GetGameContext().runtime().simulationTicks().completedTickSequence();
		return result;
	}

	template <typename Builder>
	SimulationCommandDispatchResult DispatchActorCommand(
		TacticalEntityId actor, Builder&& builder) noexcept
	{
		if (!actor.valid()) return InvalidCommandActorResult();
		return TryDispatchSimulationCommandNow(
			SimulationCommand{builder(actor)});
	}

	template <typename Builder>
	SimulationCommandDispatchResult DispatchNetworkActorCommand(
		TacticalEntityId actor, Builder&& builder) noexcept
	{
		if (!actor.valid()) return InvalidCommandActorResult();
		return TryDispatchNetworkSimulationCommand(
			SimulationCommand{builder(actor)});
	}

	template <typename Builder>
	SimulationCommandDispatchResult DispatchSystemActorCommand(
		TacticalEntityId actor, Builder&& builder) noexcept
	{
		if (!actor.valid()) return InvalidCommandActorResult();
		return TryDispatchSystemSimulationCommand(
			SimulationCommand{builder(actor)});
	}

	template <typename Builder>
	SimulationCommandDispatchResult DispatchActorPairCommand(
		TacticalEntityId actor,
		TacticalEntityId target,
		Builder&& builder) noexcept
	{
		if (!actor.valid() || !target.valid())
			return InvalidCommandActorResult();
		return TryDispatchSimulationCommandNow(
			SimulationCommand{builder(actor, target)});
	}

	STRUCTURE* ResolveLiveWorldObject(TacticalWorldObjectId object) noexcept
	{
		if (!IsJa2TacticalWorldLoaded() ||
			object.grid < 0 || object.grid >= WORLD_MAX) return nullptr;
		return FindStructureByID(object.grid, object.structureId);
	}

	bool CanBeginWorldObjectInteraction(const TacticalActor& soldier) noexcept
	{
		return soldier.animationPlayback().state() != OPEN_STRUCT &&
			soldier.animationPlayback().state() != OPEN_STRUCT_CROUCHED &&
			soldier.animationPlayback().state() != BEGIN_OPENSTRUCT &&
			soldier.animationPlayback().state() != BEGIN_OPENSTRUCT_CROUCHED;
	}

	bool IsValidConversationPair(
		const TacticalActor& soldier, const TacticalActor& target) noexcept
	{
		return soldier.identity().id() != target.identity().id() && target.roster().active() && target.roster().inSector();
	}

	bool IsAtIssuedTacticalPosition(
		const TacticalActor& soldier,
		std::int32_t grid,
		std::int8_t level) noexcept
	{
		return soldier.position().gridNo() == grid && soldier.position().level() == level;
	}

	bool CanExecutePositionExchange(
		TacticalActor& soldier,
		TacticalActor& target,
		const ExchangePositionsCommand& command) noexcept
	{
		if (!IsAtIssuedTacticalPosition(
				soldier, command.soldierGrid, command.level) ||
			!IsAtIssuedTacticalPosition(
				target, command.targetGrid, command.level) ||
			soldier.vitals().health() < OKLIFE ||
			target.vitals().health() < OKLIFE ||
			PythSpacesAway(soldier.position().gridNo(), target.position().gridNo()) != 1 ||
			(!target.aiBehavior().neutral() && target.roster().side() != gbPlayerNum))
			return false;
		return CanExchangePlaces(&soldier, &target, FALSE) == TRUE;
	}

	bool HasValidVehicleSeat(
		const TacticalActor& vehicle, std::uint8_t seatIndex) noexcept
	{
		const INT32 capacity =
			GetVehicleSeatingCapacity(vehicle.vehicleState().tacticalVehicleId());
		return capacity > 0 && seatIndex < capacity;
	}

	bool CanEnterCommandVehicle(
		TacticalActor& soldier, TacticalActor& vehicle,
		std::uint8_t seatIndex) noexcept
	{
		if (soldier.identity().id() == vehicle.identity().id() ||
			(soldier.status().flags() &
				(SOLDIER_DRIVER | SOLDIER_PASSENGER | SOLDIER_VEHICLE)) != 0 ||
			!OK_ENTERABLE_VEHICLE((&vehicle)) ||
			vehicle.awareness().visibility() == -1 ||
			!OKUseVehicle(vehicle.identity().profile()) ||
			!IsThisVehicleAccessibleToSoldier(
				&soldier, vehicle.vehicleState().tacticalVehicleId()) ||
			!HasValidVehicleSeat(vehicle, seatIndex))
			return false;
		return IsEnoughSpaceInVehicle(vehicle.vehicleState().tacticalVehicleId()) == TRUE;
	}

	void ClearPendingWorldItemPickup(TacticalActor& soldier) noexcept
	{
		soldier.pendingAction().clearAction();
		soldier.pendingAction().primaryData() = 0;
		soldier.pendingAction().secondaryData() = 0;
		soldier.pendingAction().tertiaryData() = 0;
		soldier.pendingAction().quaternaryData() = 0;
		soldier.runtime().pendingAction.targetIncarnation = 0;
		UnSetUIBusy(soldier.identity().id());
	}

	void ClearPendingSteal(TacticalActor& soldier) noexcept
	{
		soldier.pendingAction().clearAction();
		soldier.pendingAction().primaryData() = 0;
		soldier.pendingAction().secondaryData() = 0;
		soldier.pendingAction().tertiaryData() = 0;
		soldier.pendingAction().quaternaryData() = 0;
		soldier.runtime().pendingAction.targetIncarnation = 0;
		UnSetUIBusy(soldier.identity().id());
	}

	TacticalActor* ResolveStablePendingStealTarget(
		const TacticalActor& soldier) noexcept
	{
		const UINT32 rawSlot = soldier.pendingAction().primaryData();
		if (rawSlot >= TOTAL_SOLDIERS ||
			soldier.runtime().pendingAction.targetIncarnation == 0)
			return nullptr;
		return ResolveLiveCommandActor(TacticalEntityId{
			static_cast<std::uint16_t>(rawSlot),
			soldier.runtime().pendingAction.targetIncarnation});
	}

	bool PendingWorldItemMatches(
		const TacticalActor& soldier,
		std::int32_t itemIndex,
		std::int32_t grid,
		std::int8_t level) noexcept
	{
		if (soldier.runtime().pendingAction.targetIncarnation == 0)
			return true;
		const UINT32 rawSlot = soldier.pendingAction().primaryData();
		const TacticalWorldItemId itemId{
			rawSlot, soldier.runtime().pendingAction.targetIncarnation};
		WORLDITEM* item = ResolveJa2TacticalWorldItem(itemId);
		return item &&
			itemIndex >= 0 &&
			static_cast<UINT32>(itemIndex) == rawSlot &&
			grid == soldier.pendingAction().quaternaryData() &&
			level == soldier.pendingAction().tertiaryData() &&
			item->sGridNo == grid &&
			item->ubLevel == soldier.position().level() &&
			(level == ITEM_IGNORE_Z_LEVEL ||
				item->bRenderZHeightAboveLevel == level);
	}

	bool IsSelectedTraversalAiAction(
		const TacticalActor& soldier,
		TacticalTraversalKind kind) noexcept
	{
		if (kind == TacticalTraversalKind::JumpWindow)
			return soldier.aiPlanning().action() == AI_ACTION_JUMP_WINDOW;
		return (kind == TacticalTraversalKind::ClimbUpRoof ||
			kind == TacticalTraversalKind::ClimbDownRoof) &&
			soldier.aiPlanning().action() == AI_ACTION_CLIMB_ROOF;
	}

	template <typename Value>
	void MixTraversalState(
		std::uint64_t& fingerprint,
		Value value) noexcept
	{
		using Unsigned = typename std::make_unsigned<Value>::type;
		std::uint64_t encoded = static_cast<std::uint64_t>(
			static_cast<Unsigned>(value));
		for (std::size_t byte = 0; byte < sizeof(Unsigned); ++byte)
		{
			fingerprint ^=
				static_cast<std::uint8_t>(encoded & 0xffu);
			fingerprint *= 1099511628211ull;
			encoded >>= 8;
		}
	}

	bool HasOnlyEmptyAttachmentSlots(const StackedObjectData& stack) noexcept;

	// Armed mercs end combat movement and Stop in these stationary aim poses
	// (settleIntoStationaryStance keeps a raised weapon raised). The stock
	// inventory panel and first aid accept them: the native hand-item refresh
	// settles or lowers the weapon. The same goes for a weapon held at the hip
	// and for the fists or knife a merc keeps up after a punch, a kick or a
	// stab. READY/SHOOT/END transitions are not settled poses and stay excluded.
	bool IsStationaryAimPose(UINT16 animation) noexcept
	{
		switch (animation)
		{
			case AIM_RIFLE_STAND: case AIM_RIFLE_CROUCH: case AIM_RIFLE_PRONE:
			case AIM_DUAL_STAND: case AIM_DUAL_CROUCH: case AIM_DUAL_PRONE:
			case AIM_ALTERNATIVE_STAND:
			case PUNCH_BREATH: case NINJA_BREATH: case KNIFE_BREATH:
				return true;
			default:
				return false;
		}
	}

	bool IsSettledIdleOrAimPose(UINT16 animation) noexcept
	{
		return animation == STANDING || animation == CROUCHING || animation == PRONE ||
			IsStationaryAimPose(animation);
	}

	// What a merc does with their hands free: a settled pose, a fidget (a stretch, a
	// head turn; stock plays those for every merc it has not selected, and the
	// server selects nobody), or crouching low under fire. Stock's panel takes all
	// of them, and what the merc does next cuts them off.
	bool RestsInIdlePose(const TacticalActor& actor) noexcept
	{
		const UINT16 animation = actor.animationPlayback().state();
		return IsSettledIdleOrAimPose(animation) ||
			(animation < NUMANIMATIONSTATES && actor.roster().team() == gbPlayerNum &&
				actor.identity().bodyType() <= REGFEMALE &&
				((gAnimControl[animation].uiFlags & ANIM_MERCIDLE) != 0 || TacticalActorConditions::isCowering(actor)));
	}

	// The height the merc was last told to take is the one they have. Who went
	// down to cower keeps the old one: stock corrects it as they get out of it.
	bool KeepsAskedHeight(const TacticalActor& actor) noexcept
	{
		const auto& intent = actor.animationIntent();
		return !intent.hasDesiredHeight() || TacticalActorConditions::isCowering(actor) ||
			intent.desiredHeight() == gAnimControl[actor.animationPlayback().state()].ubEndHeight;
	}

	// A fire-ready state that is not one of the settled aim poses: raising,
	// shooting or another transition still owns the actor's animation.
	bool IsUnsettledFireReadyPose(UINT16 animation) noexcept
	{
		// Out-of-range states fail closed before indexing the native table.
		return animation >= NUMANIMATIONSTATES ||
			((gAnimControl[animation].uiFlags & ANIM_FIREREADY) != 0 &&
			 !IsStationaryAimPose(animation));
	}

	bool FirstAidPoseReady(const TacticalActor& actor) noexcept
	{
		const UINT16 animation = actor.animationPlayback().state();
		return animation < NUMANIMATIONSTATES &&
			(gAnimControl[animation].uiFlags &
				(ANIM_SPECIALMOVE | ANIM_FIRE)) == 0 &&
			((gAnimControl[animation].uiFlags & ANIM_MOVING) == 0 ||
			 TacticalActorRouteExecution::restsInStride(actor)) &&
			!actor.animationIntent().hasPendingAnimation() &&
			!actor.animationIntent().hasSecondaryPendingAnimation() &&
			!actor.animationActivity().nonInterruptible() &&
			!actor.animationActivity().realtimeNonInterruptible() &&
			!actor.animationActivity().turningUntilDone() &&
			actor.pendingAction().action() == NO_PENDING_ACTION &&
			!actor.runtime().worldObject.active() &&
			!actor.fireControl().reloading() &&
			FireSequenceIdle(actor) &&
			!actor.service().hasPartner() && !actor.service().hasProviders() &&
			!actor.vitals().isUndergoingSurgery();
	}

	bool IsCanonicalEmptyInventoryObject(const OBJECTTYPE& object) noexcept
	{
		if (object.usItem != NOTHING || object.ubNumberOfObjects != 0 ||
			object.ubMission != 0 || object.fFlags != 0 || object.objectStack.size() != 1)
			return false;
		const StackedObjectData& stack = object.objectStack.front();
		const ObjectData& data = stack.data;
		return stack.attachments.empty() && data.gun.bGunStatus == 0 &&
			data.gun.ubGunAmmoType == 0 && data.gun.ubGunShotsLeft == 0 &&
			data.gun.usGunAmmoItem == 0 && data.gun.bGunAmmoStatus == 0 && data.gun.ubGunState == 0 &&
			data.bTrap == 0 && data.fUsed == 0 && data.ubImprintID == 0 &&
			data.bTemperature == 0 && data.ubDirection == 0 && data.ubWireNetworkFlag == 0 &&
			data.bDefuseFrequency == 0 && data.sRepairThreshold == 0 && data.sObjectFlag == 0;
	}

	bool HasOnlyEmptyAttachmentSlots(const StackedObjectData& stack) noexcept
	{
		if (stack.attachments.size() > MAX_ATTACHMENTS) return false;
		for (const OBJECTTYPE& attachment : stack.attachments)
			if (!IsCanonicalEmptyInventoryObject(attachment)) return false;
		return true;
	}

	void MixInventoryObjectData(std::uint64_t& fingerprint, const ObjectData& data) noexcept
	{
		// Named union fields cover the storage native ObjectData actually copies;
		// never compare/hash padding, save markers, or the unused bFiller member.
		MixTraversalState(fingerprint, data.gun.bGunStatus);
		MixTraversalState(fingerprint, data.gun.ubGunAmmoType);
		MixTraversalState(fingerprint, data.gun.ubGunShotsLeft);
		MixTraversalState(fingerprint, data.gun.usGunAmmoItem);
		MixTraversalState(fingerprint, data.gun.bGunAmmoStatus);
		MixTraversalState(fingerprint, data.gun.ubGunState);
		MixTraversalState(fingerprint, data.bTrap);
		MixTraversalState(fingerprint, data.fUsed);
		MixTraversalState(fingerprint, data.ubImprintID);
		static_assert(sizeof(data.bTemperature) == sizeof(std::uint32_t), "native temperature width");
		std::uint32_t temperature = 0;
		std::memcpy(&temperature, &data.bTemperature, sizeof(temperature));
		MixTraversalState(fingerprint, temperature);
		MixTraversalState(fingerprint, data.ubDirection);
		MixTraversalState(fingerprint, data.ubWireNetworkFlag);
		MixTraversalState(fingerprint, data.bDefuseFrequency);
		MixTraversalState(fingerprint, data.sRepairThreshold);
		MixTraversalState(fingerprint, data.sObjectFlag);
	}

	// Attachments are ordinary objects themselves (a scope, a loaded launcher
	// grenade, an under-barrel launcher with its own grenade); two levels bound
	// the recursion, deeper graphs stay outside this slice.
	constexpr unsigned MaximumOrdinaryAttachmentDepth = 2;
	// A pack may hold a vest that holds something itself; deeper stays outside.
	constexpr unsigned MaximumOrdinaryGearDepth = 2;

	// What a taken-off vest or pack holds; stock keeps it in LBEArray, by ID.
	// GetLBEPointer repairs a missing entry on the way, so a proof cannot use it.
	const LBENODE* FindGearContents(const ObjectData& data) noexcept
	{
		for (const LBENODE& contents : LBEArray)
			if (contents.uniqueID == data.lbe.uniqueID) return &contents;
		return nullptr;
	}

	// What a merc who reaches for an object may find on the object itself: a trap, and on
	// an explosive the fuse of a bomb somebody put down or of a grenade that did not go off.
	int DangersOf(UINT16 item) noexcept
	{
		return OBJECT_KNOWN_TO_BE_TRAPPED | ((Item[item].usItemClass & IC_EXPLOSV) != 0 ? OBJECT_ARMED_BOMB : 0);
	}

	// `trapped`: the object itself, not what is on or in it, may carry one of those.
	std::uint64_t CaptureOrdinaryInventoryObjectAtDepth(const OBJECTTYPE& object, unsigned depth,
		unsigned gearDepth = 0, bool trapped = false) noexcept
	{
		if (!object.exists())
			return IsCanonicalEmptyInventoryObject(object) ? 1 : 0;
		if (object.usItem >= MAXITEMS || object.usItem >= gMAXITEMS_READ ||
			object.usItem == SWITCH || object.usItem == ACTION_ITEM || object.usItem == OWNERSHIP ||
			object.ubNumberOfObjects == 0 || object.objectStack.size() != object.ubNumberOfObjects ||
			(object.fFlags & (OBJECT_ARMED_BOMB | OBJECT_KNOWN_TO_BE_TRAPPED |
				OBJECT_DISABLED_BOMB | OBJECT_ALARM_TRIGGER) &
				(trapped ? ~DangersOf(object.usItem) : ~0)) != 0)
			return 0;
		const UINT32 itemClass = Item[object.usItem].usItemClass;
		switch (itemClass)
		{
			case IC_GUN: case IC_AMMO: case IC_BLADE: case IC_THROWING_KNIFE: case IC_PUNCH:
			case IC_ARMOUR: case IC_MEDKIT: case IC_KIT: case IC_FACE: case IC_MISC:
			// Loot a campaign needs: launchers, thrown items and grenades,
			// unarmed explosives, appliables, keys and load-bearing gear.
			case IC_LAUNCHER: case IC_THROWN: case IC_GRENADE: case IC_BOMB: case IC_APPLIABLE: case IC_KEY:
			case IC_LBEGEAR: break;
			// Stock keeps all the money of one slot in a single object.
			case IC_MONEY: if (object.ubNumberOfObjects != 1) return 0; break;
			default: return 0;
		}
		const bool gunLike = itemClass == IC_GUN || itemClass == IC_LAUNCHER;
		std::uint64_t fingerprint = 1469598103934665603ull;
		MixTraversalState(fingerprint, object.usItem);
		MixTraversalState(fingerprint, object.ubNumberOfObjects);
		MixTraversalState(fingerprint, object.ubMission);
		MixTraversalState(fingerprint, object.fFlags);
		for (const StackedObjectData& stack : object.objectStack)
		{
			const ObjectData& data = stack.data;
			const bool filledGear = itemClass == IC_LBEGEAR && data.lbe.bLBE == -1;
			// Stock reads the trap of the first object of a stack only.
			const bool allowedTrap = trapped && data.bTrap > 0 && &stack == &object.objectStack.front();
			if ((data.bTrap != 0 && !allowedTrap) || !std::isfinite(data.bTemperature) ||
				stack.attachments.size() > MAX_ATTACHMENTS || (data.gun.ubGunAmmoType == UINT8_MAX && !filledGear))
				return 0; // Only load-bearing gear can hold something.
			if (gunLike)
			{
				if (data.gun.bGunStatus < 0 || data.gun.bGunStatus > 100 ||
					data.gun.usGunAmmoItem >= MAXITEMS) return 0;
			}
			else if (itemClass == IC_MONEY)
			{
				// The amount lies where a gun has its rounds and its magazine.
				if (data.money.bMoneyStatus < 0 || data.money.bMoneyStatus > 100 || data.money.uiMoneyAmount == 0 ||
					data.gun.ubGunAmmoType != 0 || data.gun.bGunAmmoStatus != 0 || data.gun.ubGunState != 0) return 0;
				MixTraversalState(fingerprint, data.money.uiMoneyAmount);
			}
			else if (filledGear)
			{
				// The contents' ID lies where a gun has its rounds and its magazine.
				const LBENODE* const contents = object.ubNumberOfObjects == 1 && gearDepth < MaximumOrdinaryGearDepth
					? FindGearContents(data) : nullptr;
				if (!contents || data.objectStatus < 0 || data.objectStatus > 100 ||
					data.gun.bGunAmmoStatus != 0 || data.gun.ubGunState != 0) return 0;
				MixTraversalState(fingerprint, static_cast<std::uint32_t>(contents->inv.size()));
				for (const OBJECTTYPE& held : contents->inv)
				{
					const std::uint64_t state = CaptureOrdinaryInventoryObjectAtDepth(held, 0, gearDepth + 1);
					if (state == 0) return 0;
					MixTraversalState(fingerprint, state);
				}
			}
			else if ((itemClass & IC_EXPLOSV) != 0)
			{
				// An explosive keeps its detonator there. Disarmed, it remembers what it was
				// set to; stock never clears all of that.
				if (data.objectStatus < 0 || data.objectStatus > 100) return 0;
			}
			// A key's ID shares the union byte of a gun's ammo type (mixed below).
			else if ((itemClass != IC_KEY && data.gun.ubGunAmmoType != 0) || data.gun.ubGunShotsLeft != 0 ||
				data.gun.usGunAmmoItem != 0 || data.gun.bGunAmmoStatus != 0 || data.gun.ubGunState != 0 ||
				(itemClass != IC_AMMO && (data.objectStatus < 0 || data.objectStatus > 100)))
				return 0; // No hidden alternate-union payload in this ordinary slice.
			MixInventoryObjectData(fingerprint, data);
			MixTraversalState(fingerprint, static_cast<std::uint8_t>(stack.attachments.size()));
			for (const OBJECTTYPE& attachment : stack.attachments)
			{
				if (IsCanonicalEmptyInventoryObject(attachment)) { MixTraversalState(fingerprint, std::uint8_t{1}); continue; }
				if (depth >= MaximumOrdinaryAttachmentDepth) return 0;
				const std::uint64_t attached = CaptureOrdinaryInventoryObjectAtDepth(attachment, depth + 1, gearDepth);
				if (attached == 0) return 0;
				MixTraversalState(fingerprint, attached);
			}
		}
		return fingerprint != 0 ? fingerprint : 1;
	}

	std::uint64_t CaptureOrdinaryInventoryObject(const OBJECTTYPE& object) noexcept
	{
		return CaptureOrdinaryInventoryObjectAtDepth(object, 0);
	}

	// An object that is ordinary but for the booby trap on it: stock shows it like
	// any other, and only a merc who reaches for it finds the trap.
	bool IsArmedExplosive(const OBJECTTYPE& object) noexcept
	{
		return object.exists() && object.usItem < MAXITEMS && (object.fFlags & OBJECT_ARMED_BOMB) != 0 &&
			(Item[object.usItem].usItemClass & IC_EXPLOSV) != 0;
	}

	std::uint64_t CaptureTrappedInventoryObject(const OBJECTTYPE& object) noexcept
	{
		return object.exists() && !object.objectStack.empty() && object.usItem < MAXITEMS &&
			(object.objectStack.front().data.bTrap > 0 || IsArmedExplosive(object))
			? CaptureOrdinaryInventoryObjectAtDepth(object, 0, 0, true) : 0;
	}

	bool InventorySwapPoseReady(const TacticalActor& actor) noexcept
	{
		// Some active traversals (including HOPFENCE) are ANIM_STATIONARY.
		// Only settled idle or stationary aim poses, or a stride the merc rests
		// in, may enter an equipment continuation; the native hand refresh
		// handles a raised weapon.
		if (!RestsInIdlePose(actor) && !TacticalActorRouteExecution::restsInStride(actor))
			return false;
		// What is left of a halted walk stays the merc's, as in stock, and so does the
		// way of one who waits for the next tile.
		const bool waits = TacticalActorRouteExecution::waitsForTile(actor);
		const bool halted = waits || TacticalActorRouteExecution::haltedEnRoute(actor);
		const auto& intent = actor.animationIntent();
		const auto& activity = actor.animationActivity();
		const auto& movement = actor.movement();
		const auto& path = actor.pathing();
		return !intent.hasPendingAnimation() && !intent.hasSecondaryPendingAnimation() &&
			!intent.hasPendingStance() && !intent.hasPendingDirection() &&
			!intent.continuesAfterStance() && !intent.stopPendingNextTile() &&
			!intent.turningFromUi() &&
			KeepsAskedHeight(actor) &&
			!activity.nonInterruptible() && !activity.realtimeNonInterruptible() &&
			!activity.turningUntilDone() && !activity.turningFromProneMode() &&
			!activity.turningToShoot() && !activity.turningToFall() && // at rest, so no fall is on (tryingToFall may be left over)
			!activity.paused() && !activity.gettingHit() && !activity.holdAttackerUntilDone() &&
			!activity.suppressionStanceChange() &&
			!actor.pendingAction().active() && !actor.runtime().worldObject.active() &&
			!actor.runtime().pendingAction.delayedDamage &&
			(actor.status().flags() & SOLDIER_LOCKPENDINGACTIONCOUNTER) == 0 &&
			!actor.schedule().assigned() && !actor.schedule().doorContinuationPending() &&
			// A settled merc may still carry the stock halted flag (out of AP
			// to finish a move after a sighting or interrupt); stock treats it
			// as idle and clears the flag when the next animation starts. A
			// pause left from a finished route is stale the same way.
			(waits || !movement.delayed()) && (halted || !TacticalActorRouteExecution::movementPausedEnRoute(actor)) &&
			!movement.waitingForAction() && !movement.turnActive() &&
			!movement.continuedPathValid() && !movement.delayedByNetwork() &&
			path.pathSize() <= MAX_PATH_LIST_SIZE && (halted || (path.pathIndex() == path.pathSize() &&
			(path.pathSize() == 0 || path.finalDestinationGrid() == actor.position().gridNo()))) &&
			!actor.fireControl().reloading() && actor.fireControl().bulletsLeft() == 0 &&
			FireSequenceIdle(actor) &&
			!actor.service().hasPartner() && !actor.service().hasProviders() &&
			!actor.vitals().isUndergoingSurgery();
	}

	bool InventorySwapSlotAccessible(TacticalActor& actor, std::uint8_t slot,
		const OBJECTTYPE& incoming) noexcept
	{
		if (!IsSupportedInventorySwapSlot(slot) || actor.inventory().size() != NUM_INV_SLOTS)
			return false;
		if (!UsingNewInventorySystem()) return oldInv[slot] != 0;
		if (slot <= SECONDHANDPOS) return true;
		const auto withinTable = [&](std::size_t pocket) {
			// Check bounds before native placement/capacity helpers index the
			// data-driven vectors.
			if (pocket == 0 || pocket >= LBEPocketType.size()) return false;
			const auto& capacities = LBEPocketType[pocket].ItemCapacityPerSize;
			for (const OBJECTTYPE* object : {&incoming, static_cast<const OBJECTTYPE*>(&actor.inventory()[slot])})
				if (object->exists() &&
					static_cast<std::size_t>(std::min<UINT32>(Item[object->usItem].ItemSize,
						gGameExternalOptions.guiMaxItemSize)) >= capacities.size()) return false;
			return true;
		};
		if (IsWornGearSlot(slot))
		{
			// One piece is worn, and what it holds lies in the merc's pockets: stock
			// throws away what it finds inside worn gear itself. An open backpack
			// would first have to be closed, which costs points in combat.
			const OBJECTTYPE& worn = actor.inventory()[slot];
			for (const OBJECTTYPE* gear : {&worn, &incoming})
				if (gear->exists() && (Item[gear->usItem].usItemClass != IC_LBEGEAR || gear->ubNumberOfObjects != 1 ||
					Item[gear->usItem].ubClassIndex >= LoadBearingEquipment.size())) return false;
			return (!worn.exists() || worn.objectStack.front().data.lbe.bLBE == 0) &&
				(slot != BPACKPOCKPOS || !IsJa2TacticalCombatActive() || !actor.inventory().zipperFlag());
		}
		if (slot == GUNSLINGPOCKPOS || slot == KNIFEPOCKPOS)
		{
			// Stock loads or fits a magazine or an attachment put here into the
			// weapon that hangs there; that is not a slot swap.
			const UINT32 itemClass = incoming.exists() ? Item[incoming.usItem].usItemClass : 0;
			return withinTable(slot == GUNSLINGPOCKPOS ? GUNSLING_POCKET_TYPE : KNIFE_POCKET_TYPE) &&
				(slot == GUNSLINGPOCKPOS ? (itemClass & (IC_AMMO | IC_GRENADE | IC_MONEY)) == 0
					: itemClass == 0 || itemClass == IC_BLADE || itemClass == IC_THROWING_KNIFE);
		}
		if (icLBE[slot] < 0 || icPocket[slot] < 0 || icDefault[slot] <= 0) return false;
		if (icLBE[slot] == BPACKPOCKPOS && IsJa2TacticalCombatActive() &&
			(!actor.inventory().zipperFlag() ||
			 gAnimControl[actor.animationPlayback().state()].ubEndHeight == ANIM_STAND))
			return false;
		const OBJECTTYPE& gear = actor.inventory()[icLBE[slot]];
		const UINT16 gearItem = gear.exists() ? gear.usItem : icDefault[slot];
		if (gearItem >= MAXITEMS || gearItem >= gMAXITEMS_READ ||
			Item[gearItem].usItemClass != IC_LBEGEAR ||
			Item[gearItem].ubClassIndex >= LoadBearingEquipment.size()) return false;
		if (gear.exists())
		{
			if (gear.ubNumberOfObjects != 1 || gear.objectStack.size() != 1 ||
				gear.objectStack.front().data.lbe.bLBE != 0 ||
				gear.objectStack.front().data.bTrap != 0 ||
				!HasOnlyEmptyAttachmentSlots(gear.objectStack.front())) return false;
		}
		const LBETYPE& definition = LoadBearingEquipment[Item[gearItem].ubClassIndex];
		if (static_cast<std::size_t>(icPocket[slot]) >= definition.lbePocketIndex.size()) return false;
		// No attachment-supplied or disabled pockets.
		return withinTable(definition.lbePocketIndex[icPocket[slot]]);
	}

	// Worn gear as it comes off: with what its pockets hold inside, which makes
	// it bigger. A copy for stock's size checks; the merc keeps everything.
	class TakenOffGear
	{
	public:
		TakenOffGear() = default;
		TakenOffGear(const TakenOffGear&) = delete;
		TakenOffGear& operator=(const TakenOffGear&) = delete;
		~TakenOffGear() { DestroyLBE(&gear_); }
		OBJECTTYPE& of(TacticalActor& merc, std::uint8_t slot)
		{
			gear_ = merc.inventory()[slot];
			if (!gear_.exists()) return gear_;
			std::vector<INT8> pockets;
			GetLBESlots(slot, pockets);
			CreateLBE(&gear_, merc.identity().id(), static_cast<int>(pockets.size()));
			LBENODE* const contents = gear_.GetLBEPointer(0);
			for (std::size_t index = 0; contents && index < pockets.size(); ++index)
				contents->inv[index] = merc.inventory()[pockets[index]];
			(void)DestroyLBEIfEmpty(&gear_);
			return gear_;
		}
		// Gear that holds something no order can move stays on: off the body it
		// could not be put on, dropped or picked up again.
		bool movable() const noexcept { return CaptureOrdinaryInventoryObject(gear_) != 0; }
	private:
		OBJECTTYPE gear_;
	};

	bool IsInventoryFaceSlot(std::uint8_t slot) noexcept
	{
		return slot == HEAD1POS || slot == HEAD2POS;
	}

	bool InventorySwapFacePairReady(const TacticalActor& actor, std::uint8_t source,
		std::uint8_t destination) noexcept
	{
		if (!IsInventoryFaceSlot(source) && !IsInventoryFaceSlot(destination)) return true;
		const auto projected = [&](std::uint8_t slot) -> const OBJECTTYPE& {
			return actor.inventory()[source == slot ? destination : destination == slot ? source : slot];
		};
		const OBJECTTYPE& first = projected(HEAD1POS);
		const OBJECTTYPE& second = projected(HEAD2POS);
		for (const OBJECTTYPE* object : {&first, &second})
			if (CaptureOrdinaryInventoryObject(*object) == 0 ||
				(object->exists() && (object->ubNumberOfObjects != 1 || Item[object->usItem].usItemClass != IC_FACE)))
				return false;
		if (!first.exists() || !second.exists()) return true;
		// Native CompatibleFaceItem walks a sentinel-terminated global table.
		// Prove a sentinel lies within its real allocation before calling it.
		bool bounded = false;
		for (std::size_t index = 1; index <= MAXITEMS; ++index)
			if (CompatibleFaceItems[index][0] == 0) { bounded = true; break; }
		if (!bounded) return false;
		return ((source != HEAD1POS && destination != HEAD1POS) || CompatibleFaceItem(first.usItem, second.usItem)) &&
			((source != HEAD2POS && destination != HEAD2POS) || CompatibleFaceItem(second.usItem, first.usItem));
	}

	// How much of a stack goes into an empty slot that holds less of it, as when
	// stock's cursor puts one grenade of three into the hand; the rest stays where
	// it is. 0: it all fits, or nothing does.
	std::uint8_t InventoryStackPart(TacticalActor& giver, std::uint8_t source,
		TacticalActor& taker, std::uint8_t destination)
	{
		OBJECTTYPE& object = giver.inventory()[source];
		OBJECTTYPE& empty = taker.inventory()[destination];
		if (!object.exists() || object.ubNumberOfObjects < 2 || !IsCanonicalEmptyInventoryObject(empty) ||
			source < HANDPOS || destination < HANDPOS || IsWornGearSlot(source) || IsWornGearSlot(destination)) return 0;
		const UINT8 capacity = ItemSlotLimit(&object, destination, &taker, FALSE);
		return capacity < object.ubNumberOfObjects ? capacity : 0;
	}

	bool InventorySwapPlacementReady(TacticalActor& actor, std::uint8_t source,
		std::uint8_t destination)
	{
		OBJECTTYPE& left = actor.inventory()[source];
		OBJECTTYPE& right = actor.inventory()[destination];
		if ((!left.exists() && !right.exists()) ||
			!InventorySwapSlotAccessible(actor, source, right) ||
			!InventorySwapSlotAccessible(actor, destination, left) ||
			!InventorySwapFacePairReady(actor, source, destination)) return false;
		if ((IsInventoryFaceSlot(source) || IsInventoryFaceSlot(destination)) &&
			!TacticalActorLighting::canRefreshEquipmentPersonalLight(actor)) return false;
		// Preserve HandleNailsVestFetish's read-only placement rule without its
		// dialogue/UI side effects. Merging compound/blood is not a slot swap.
		if (actor.identity().profile() == 34 && (source == VESTPOS || destination == VESTPOS))
		{
			const OBJECTTYPE& replacement = source == VESTPOS ? right : left;
			if (!replacement.exists() || !ItemIsLeatherJacket(replacement.usItem)) return false;
		}
		// Worn gear never goes into one of its own pockets.
		const auto ownPocket = [&](std::uint8_t gear, std::uint8_t slot) {
			return IsWornGearSlot(gear) && actor.inventory()[gear].exists() && slot >= 14 && icLBE[slot] == gear;
		};
		if (ownPocket(source, destination) || ownPocket(destination, source)) return false;
		const OBJECTTYPE& finalHand = source == HANDPOS ? right :
			(destination == HANDPOS ? left : actor.inventory()[HANDPOS]);
		const OBJECTTYPE& finalOffhand = source == SECONDHANDPOS ? right :
			(destination == SECONDHANDPOS ? left : actor.inventory()[SECONDHANDPOS]);
		if (finalHand.exists() && ItemIsTwoHanded(finalHand.usItem) && finalOffhand.exists()) return false;
		const auto fits = [&](OBJECTTYPE& object, std::uint8_t slot) {
			if (!object.exists()) return true;
			if ((slot == HELMETPOS || slot == VESTPOS || slot == LEGPOS) &&
				(Item[object.usItem].usItemClass != IC_ARMOUR || Item[object.usItem].ubClassIndex >= MAXITEMS ||
				 Armour[Item[object.usItem].ubClassIndex].uiIndex != Item[object.usItem].ubClassIndex))
				return false; // Bound the native armour lookup before placement.
			const UINT8 capacity = ItemSlotLimit(&object, slot, &actor, FALSE);
			return capacity != 0 && (object.ubNumberOfObjects <= capacity ||
					(&object == &left && InventoryStackPart(actor, source, actor, destination) != 0)) &&
				CanItemFitInPosition(&actor, &object, slot, FALSE);
		};
		TakenOffGear leftGear, rightGear;
		return fits(IsWornGearSlot(source) ? leftGear.of(actor, source) : left, destination) &&
			fits(IsWornGearSlot(destination) ? rightGear.of(actor, destination) : right, source) &&
			leftGear.movable() && rightGear.movable();
	}

	// Takes the whole object out of a slot. Worn gear comes off stock's way: what
	// its pockets hold goes along inside it.
	void TakeFromSlot(TacticalActor& merc, std::uint8_t slot, OBJECTTYPE& held)
	{
		OBJECTTYPE& object = merc.inventory()[slot];
		if (!object.exists()) return;
		if (IsWornGearSlot(slot)) (void)object.MoveThisObjectTo(held, ALL_OBJECTS, &merc, slot);
		else std::swap(object, held);
		// The backpack's zipper and its link to a pack left on the ground.
		if (slot == BPACKPOCKPOS)
			merc.inventory().zipperFlag() = merc.inventory().dropPackFlag() = FALSE;
		if (object.exists() || !held.exists())
			throw std::runtime_error("an object stayed in its slot");
	}

	// Stock's way back. Gear put on hands what it holds to the pockets; what does
	// not fit there goes into other pockets, else to the ground, as in stock.
	void PutIntoSlot(TacticalActor& merc, std::uint8_t slot, OBJECTTYPE& held)
	{
		if (!held.exists()) return;
		OBJECTTYPE& object = merc.inventory()[slot];
		if (!object.exists())
		{
			if (IsWornGearSlot(slot)) (void)held.MoveThisObjectTo(object, ALL_OBJECTS, &merc, slot);
			else std::swap(object, held);
		}
		// Something other gear held may have gone into the slot meanwhile.
		if (held.exists() && !AutoPlaceObjectAnywhere(&merc, &held, FALSE))
			throw std::runtime_error("an object found no place");
	}

	// Stock's change of a worn vest, thigh rig or pack.
	void MoveWornGear(TacticalActor& merc, std::uint8_t source, std::uint8_t destination)
	{
		OBJECTTYPE left, right;
		TakeFromSlot(merc, source, left);
		TakeFromSlot(merc, destination, right);
		// What goes into a hand or pocket first: its place is still free.
		if (IsWornGearSlot(destination)) { PutIntoSlot(merc, source, right); PutIntoSlot(merc, destination, left); }
		else { PutIntoSlot(merc, destination, left); PutIntoSlot(merc, source, right); }
	}

	// Whether the merc can let go of what is in this slot.
	bool SlotCanBeEmptied(TacticalActor& merc, std::uint8_t slot)
	{
		if (!InventorySwapSlotAccessible(merc, slot, merc.inventory()[slot]) ||
			(IsInventoryFaceSlot(slot) && !TacticalActorLighting::canRefreshEquipmentPersonalLight(merc)) ||
			// HandleNailsVestFetish: the vest does not come off.
			(merc.identity().profile() == 34 && slot == VESTPOS)) return false;
		TakenOffGear gear;
		if (IsWornGearSlot(slot)) (void)gear.of(merc, slot);
		return gear.movable();
	}

	bool InventorySwapCost(TacticalActor& actor, std::uint8_t source,
		std::uint8_t destination, std::int16_t& cost)
	{
		std::int64_t total = 0;
		if (UsingInventoryCostsAPSystem())
		{
			const std::int64_t modifier = 100 + TacticalActorModifiers::backgroundValue(actor, BG_INVENTORY);
			if (modifier < 0) return false;
			if (actor.inventory()[source].exists())
				total += GetInvMovementCost(&actor.inventory()[source], source, destination) * modifier / 100;
			if (actor.inventory()[destination].exists())
				total += GetInvMovementCost(&actor.inventory()[destination], destination, source) * modifier / 100;
		}
		if (total < 0 || total > INT16_MAX || actor.actionPoints().current() < total) return false;
		cost = static_cast<std::int16_t>(total);
		return true;
	}

	std::uint64_t CaptureInventorySwapActorState(const TacticalActor& actor) noexcept
	{
		std::uint64_t fingerprint = 1469598103934665603ull;
		MixTraversalState(fingerprint, actor.actionPoints().current());
		MixTraversalState(fingerprint, actor.vitals().health());
		MixTraversalState(fingerprint, actor.vitals().breath());
		MixTraversalState(fingerprint, actor.identity().bodyType());
		MixTraversalState(fingerprint, actor.attackSelection().weaponMode());
		MixTraversalState(fingerprint, actor.attackSelection().scopeMode());
		MixTraversalState(fingerprint, actor.fireControl().barrelMode());
		MixTraversalState(fingerprint, static_cast<std::uint8_t>(actor.fireControl().delaysGrenadeLauncherExplosion()));
		MixTraversalState(fingerprint, actor.aiPlanning().shownAimTime());
		MixTraversalState(fingerprint, static_cast<std::uint8_t>(actor.inventory().zipperFlag()));
		MixTraversalState(fingerprint, static_cast<std::uint8_t>(UsingNewInventorySystem()));
		return fingerprint != 0 ? fingerprint : 1;
	}

	// Every slot of the merc's inventory, for stock's AutoPlaceObject (11.16):
	// the ordinary fingerprint where the slice has one, otherwise the item and
	// count (a trapped object and the like stay as they are).
	std::uint64_t CaptureAutoPlaceInventoryState(const TacticalActor& actor) noexcept
	{
		if (actor.inventory().size() != NUM_INV_SLOTS) return 0;
		std::uint64_t fingerprint = 1469598103934665603ull;
		for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot)
		{
			const OBJECTTYPE& object = actor.inventory()[slot];
			const std::uint64_t ordinary = CaptureOrdinaryInventoryObject(object);
			MixTraversalState(fingerprint, ordinary);
			if (ordinary == 0)
			{
				MixTraversalState(fingerprint, object.usItem);
				MixTraversalState(fingerprint, object.ubNumberOfObjects);
			}
		}
		return fingerprint != 0 ? fingerprint : 1;
	}

	std::uint64_t CaptureInventorySwapCommandActorState(const TacticalActor& actor,
		std::uint8_t source, std::uint8_t destination) noexcept
	{
		std::uint64_t fingerprint = CaptureInventorySwapActorState(actor);
		if (IsInventoryFaceSlot(source) || IsInventoryFaceSlot(destination))
		{
			for (std::uint8_t slot : {std::uint8_t(HEAD1POS), std::uint8_t(HEAD2POS)})
			{
				const auto object = CaptureOrdinaryInventoryObject(actor.inventory()[slot]);
				if (object == 0) return 0;
				MixTraversalState(fingerprint, object);
			}
		}
		return fingerprint != 0 ? fingerprint : 1;
	}

	void TraceInventorySwapFailure(const char* stage, const SwapInventorySlotsCommand& command,
		const TacticalActor* actor = nullptr, std::uint64_t expected = 0, std::uint64_t observed = 0) noexcept
	{
		if (!DedicatedCoopInventoryDiagnosticEnabled()) return;
		DedicatedCoopInventoryDiagnostic value;
		value.actorSlot = command.soldier.slot; value.incarnation = command.soldier.incarnation;
		value.sourceSlot = command.sourceSlot; value.destinationSlot = command.destinationSlot;
		value.world = command.expectedWorldGeneration; value.turn = command.expectedTurnSerial;
		value.expected = expected; value.observed = observed;
		if (actor)
		{
			// Raw scalar accessors only: never resolve an actor, recapture objects,
			// or re-run readiness, placement, cost, or native preparation for a trace.
			value.actorObserved = true;
			value.grid = actor->position().gridNo();
			value.animation = actor->animationPlayback().state();
			value.surface = actor->animationPlayback().surface();
			value.actionPoints = actor->actionPoints().current();
			value.direction = actor->position().direction();
			value.desiredDirection = actor->pathing().desiredDirection();
			value.pathIndex = actor->pathing().pathIndex(); value.pathSize = actor->pathing().pathSize();
			const auto& intent = actor->animationIntent();
			value.desiredHeight = intent.desiredHeight();
			// Bits follow the listed predicates in increasing order.
			value.intentFlags = unsigned(intent.hasPendingAnimation() != 0) |
				(unsigned(intent.hasSecondaryPendingAnimation() != 0) << 1) |
				(unsigned(intent.hasPendingStance() != 0) << 2) | (unsigned(intent.hasPendingDirection() != 0) << 3) |
				(unsigned(intent.continuesAfterStance() != 0) << 4) | (unsigned(intent.stopPendingNextTile() != 0) << 5) |
				(unsigned(intent.turningFromUi() != 0) << 6) | (unsigned(intent.hasDesiredHeight() != 0) << 7);
			const auto& activity = actor->animationActivity();
			value.activityFlags = unsigned(activity.nonInterruptible() != 0) |
				(unsigned(activity.realtimeNonInterruptible() != 0) << 1) | (unsigned(activity.turningUntilDone() != 0) << 2) |
				(unsigned(activity.turningFromProneMode() != 0) << 3) | (unsigned(activity.turningToShoot() != 0) << 4) |
				(unsigned(activity.turningToFall() != 0) << 5) | (unsigned(activity.tryingToFall() != 0) << 6) |
				(unsigned(activity.paused() != 0) << 7) | (unsigned(activity.gettingHit() != 0) << 8) |
				(unsigned(activity.holdAttackerUntilDone() != 0) << 9) | (unsigned(activity.suppressionStanceChange() != 0) << 10);
			const auto& movement = actor->movement();
			value.movementFlags = unsigned(movement.delayed() != 0) | (unsigned(movement.movementPaused() != 0) << 1) |
				(unsigned(movement.outOfActionPoints() != 0) << 2) | (unsigned(movement.waitingForAction() != 0) << 3) |
				(unsigned(movement.turnActive() != 0) << 4) | (unsigned(movement.continuedPathValid() != 0) << 5) |
				(unsigned(movement.delayedByNetwork() != 0) << 6);
			value.otherFlags = unsigned(actor->pendingAction().active()) |
				(unsigned(actor->runtime().worldObject.active()) << 1) |
				(unsigned(actor->runtime().pendingAction.delayedDamage != 0) << 2) |
				(unsigned((actor->status().flags() & SOLDIER_LOCKPENDINGACTIONCOUNTER) != 0) << 3) |
				(unsigned(actor->schedule().assigned()) << 4) | (unsigned(actor->schedule().doorContinuationPending()) << 5) |
				(unsigned(actor->fireControl().reloading() != 0) << 6) | (unsigned(actor->fireControl().bulletsLeft() != 0) << 7) |
				(unsigned(actor->fireControl().burstCounter() != 0) << 8) | (unsigned(actor->fireControl().autofireShots() != 0) << 9) |
				(unsigned(actor->service().hasPartner()) << 10) | (unsigned(actor->service().hasProviders()) << 11) |
				(unsigned(actor->vitals().isUndergoingSurgery()) << 12);
		}
		TraceDedicatedCoopInventoryRejection(stage, value);
	}

	// The co-op authority's answer to its single native talk panel: exactly the
	// stock talk-panel button paths (TalkPanelClickCallback / Done button),
	// refused while the open line is still being spoken.
	bool ApplyDedicatedCoopConversationChoice(const TacticalActor& merc,
		std::uint8_t npcProfile, std::uint8_t sourceProfile, std::uint8_t approach)
	{
		if (!gfInTalkPanel || gTalkPanel.ubCharNum != npcProfile ||
			gubSrcSoldierProfile != sourceProfile ||
			DialogueActive() || !DialogueQueueIsEmpty())
			return false;
		// Another party's panel (an NPC-to-NPC scene, or a merc whose player does
		// not answer) may only be closed (the stock Done button): nobody speaks
		// for that party. The answer's preflight decided who may close it.
		if (merc.identity().profile() != sourceProfile && approach != 0)
			return false;
		if (approach == APPROACH_BUYSELL && IsMercADealer(npcProfile))
		{
			GoToShopFromTalkPanel();
			return true;
		}
		if (approach == 0 || approach == APPROACH_BUYSELL)
		{
			TacticalActor* const person = approach ? FindSoldierByProfileID(npcProfile, FALSE) : nullptr;
			(void)HandleTalkingMenuEscape(TRUE, FALSE);
			// Give: the person waits for what the merc brings out of their pockets
			// (TalkPanelClickCallback).
			if (person)
			{
				person->aiPlanning().nextAction() = AI_ACTION_WAIT;
				person->aiPlanning().nextActionData() = 10000;
				if (person->aiPlanning().action() != AI_ACTION_PENDING_ACTION) CancelAIAction(person, TRUE);
			}
			return true;
		}
		Converse(gTalkPanel.ubCharNum, gubSrcSoldierProfile, static_cast<INT8>(approach), 0);
		return true;
	}

	// Moves that part and says whether both slots now hold what they should.
	bool MoveStackPart(OBJECTTYPE& source, OBJECTTYPE& destination, std::uint8_t part)
	{
		const UINT16 item = source.usItem;
		const UINT8 before = source.ubNumberOfObjects;
		(void)source.MoveThisObjectTo(destination, part);
		return source.usItem == item && destination.usItem == item && source.ubNumberOfObjects + part == before &&
			destination.ubNumberOfObjects == part && CaptureOrdinaryInventoryObject(source) != 0 &&
			CaptureOrdinaryInventoryObject(destination) != 0;
	}

	TacticalActor* ResolveInventorySwap(const SwapInventorySlotsCommand& command)
	{
		const auto reject = [&](const char* stage, const TacticalActor* actor = nullptr,
			std::uint64_t expected = 0, std::uint64_t observed = 0) -> TacticalActor* {
			TraceInventorySwapFailure(stage, command, actor, expected, observed);
			return nullptr;
		};
		if (!IsStructurallyValidSwapInventorySlotsCommand(command)) return reject("resolve.structure");
		if (is_networked || is_client || is_server) return reject("resolve.legacy_network");
		if (!IsJa2TacticalWorldIntegrityValid()) return reject("resolve.integrity");
		if (!HasNetworkPeerTacticalExecutionContext()) return reject("resolve.context");
		const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!identity) return reject("resolve.world");
		if (identity.worldGeneration != command.expectedWorldGeneration)
			return reject("resolve.world_generation", nullptr, command.expectedWorldGeneration, identity.worldGeneration);
		if (identity.serial != command.expectedTurnSerial)
			return reject("resolve.turn", nullptr, command.expectedTurnSerial, identity.serial);
		TacticalActor* const actor = ResolveCoopAuthorizedLegacyCommandActor(
			command.soldier, command.source, command.authority);
		if (!actor) return reject("resolve.authority");
		if (actor->identity().bodyType() > REGFEMALE || actor->inventory().size() != NUM_INV_SLOTS)
			return reject("resolve.actor_shape", actor);
		// Equipment continuations need an ordinary idle pose. ANIM_STATIONARY
		// traversals such as HOPFENCE pass the generic first-aid pose gate.
		if (!InventorySwapPoseReady(*actor)) return reject("resolve.pose", actor);
		if (actor->animationPlayback().surface() >= NUMANIMATIONSURFACETYPES)
			return reject("resolve.surface_index", actor);
		if (!gAnimSurfaceDatabase[actor->animationPlayback().surface()].hVideoObject)
			return reject("resolve.surface_unloaded", actor);
		if (IsUnsettledFireReadyPose(actor->animationPlayback().state()))
			return reject("resolve.fire_ready", actor);
		if (actor->position().gridNo() != command.expectedActorGrid || TileIsOutOfBounds(command.expectedActorGrid) ||
			actor->position().level() != command.expectedActorLevel)
			return reject("resolve.position", actor);
		if (actor->animationPlayback().state() != command.expectedAnimationState)
			return reject("resolve.animation", actor, command.expectedAnimationState, actor->animationPlayback().state());
		if (actor->position().direction() != command.expectedDirection)
			return reject("resolve.direction", actor, command.expectedDirection, actor->position().direction());
		if (actor->pathing().desiredDirection() != command.expectedDirection)
			return reject("resolve.desired_direction", actor, command.expectedDirection, actor->pathing().desiredDirection());
		const auto actorState = CaptureInventorySwapCommandActorState(*actor, command.sourceSlot, command.destinationSlot);
		if (actorState != command.expectedActorStateFingerprint)
			return reject("resolve.actor_fingerprint", actor, command.expectedActorStateFingerprint, actorState);
		const auto sourceState = CaptureOrdinaryInventoryObject(actor->inventory()[command.sourceSlot]);
		if (sourceState != command.sourceStateFingerprint)
			return reject("resolve.source_fingerprint", actor, command.sourceStateFingerprint, sourceState);
		const auto destinationState = CaptureOrdinaryInventoryObject(actor->inventory()[command.destinationSlot]);
		if (destinationState != command.destinationStateFingerprint)
			return reject("resolve.destination_fingerprint", actor, command.destinationStateFingerprint, destinationState);
		const auto handState = CaptureOrdinaryInventoryObject(actor->inventory()[HANDPOS]);
		if (handState != command.handStateFingerprint)
			return reject("resolve.hand_fingerprint", actor, command.handStateFingerprint, handState);
		const auto offhandState = CaptureOrdinaryInventoryObject(actor->inventory()[SECONDHANDPOS]);
		if (offhandState != command.offhandStateFingerprint)
			return reject("resolve.offhand_fingerprint", actor, command.offhandStateFingerprint, offhandState);
		if (!InventorySwapPlacementReady(*actor, command.sourceSlot, command.destinationSlot))
			return reject("resolve.placement", actor);
		std::int16_t cost = 0;
		if (!InventorySwapCost(*actor, command.sourceSlot, command.destinationSlot, cost))
			return reject("resolve.cost", actor);
		if (cost != command.expectedActionPointCost)
			return reject("resolve.cost_changed", actor, command.expectedActionPointCost, cost);
		return actor;
	}

	bool InventoryTransferActorReady(TacticalActor& actor, INT32 grid, INT8 level,
		UINT16 animation, UINT8 direction, std::uint64_t fingerprint) noexcept
	{
		const TacticalActor* const merc = &actor;
		return actor.roster().team() == gbPlayerNum && actor.identity().bodyType() <= REGFEMALE &&
			(actor.identity().profile() == NO_PROFILE || actor.identity().profile() < NUM_PROFILES) &&
			!AM_AN_EPC(merc) && actor.vitals().health() >= CONSCIOUSNESS &&
			actor.inventory().size() == NUM_INV_SLOTS && FirstAidPoseReady(actor) &&
			actor.animationPlayback().surface() < NUMANIMATIONSURFACETYPES &&
			gAnimSurfaceDatabase[actor.animationPlayback().surface()].hVideoObject &&
			!IsUnsettledFireReadyPose(actor.animationPlayback().state()) &&
			!TileIsOutOfBounds(grid) && actor.position().gridNo() == grid &&
			actor.position().level() == level && actor.animationPlayback().state() == animation &&
			actor.position().direction() == direction && actor.pathing().desiredDirection() == direction &&
			CaptureInventorySwapActorState(actor) == fingerprint &&
			// Preserve the stock inventory-panel admission gate (3), distinct
			// from its successful-placement cost (2), and suppress local UI.
			EnoughPoints(&actor, 3, 0, FALSE);
	}

	bool ResolveInventoryTransfer(const TransferInventoryItemCommand& command,
		TacticalActor*& actor, TacticalActor*& target)
	{
		actor = target = nullptr;
		if (!IsStructurallyValidTransferInventoryItemCommand(command) ||
			is_networked || is_client || is_server || !IsJa2TacticalWorldIntegrityValid() ||
			!HasNetworkPeerTacticalExecutionContext()) return false;
		const auto identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!identity || identity.worldGeneration != command.expectedWorldGeneration ||
			identity.serial != command.expectedTurnSerial) return false;
		// The dedicated pending-command assignment barrier retains the common
		// owner checked at ingress. Both actors must still be gameplay eligible,
		// including interrupt eligibility, because both spend AP here.
		TacticalActor* const from = ResolveCoopAuthorizedLegacyCommandActor(
			command.soldier, command.source, command.authority);
		TacticalActor* const to = ResolveCoopAuthorizedLegacyCommandActor(
			command.target, command.source, command.authority);
		if (!from || !to || !InventoryTransferActorReady(*from, command.expectedActorGrid,
				command.expectedLevel, command.expectedAnimationState, command.expectedDirection,
				command.expectedActorStateFingerprint) ||
			!InventoryTransferActorReady(*to, command.expectedTargetGrid, command.expectedLevel,
				command.expectedTargetAnimationState, command.expectedTargetDirection,
				command.expectedTargetStateFingerprint)) return false;
		OBJECTTYPE& object = from->inventory()[command.sourceSlot];
		if (command.destinationSlot == TransferInventoryAutoPlaceSlot)
		{
			// Stock's world-click pass (HandleItemPointerClick): within 3 tiles,
			// the teammate sees the giver, both have 3 AP (the readiness gate);
			// the teammate's whole inventory is as prepared.
			if (!object.exists() || CaptureOrdinaryInventoryObject(object) != command.sourceStateFingerprint ||
				!SlotCanBeEmptied(*from, command.sourceSlot) ||
				CaptureAutoPlaceInventoryState(*to) != command.destinationStateFingerprint ||
				PythSpacesAway(command.expectedActorGrid, command.expectedTargetGrid) > PASSING_ITEM_DISTANCE_OKLIFE ||
				!SoldierTo3DLocationLineOfSightTest(to, command.expectedActorGrid,
					command.expectedLevel, 3, TRUE, CALC_FROM_ALL_DIRS)) return false;
			actor = from;
			target = to;
			return true;
		}
		OBJECTTYPE& empty = to->inventory()[command.destinationSlot];
		const bool pocketOnly = command.sourceSlot >= 14 && command.destinationSlot >= 14;
		if (!object.exists() || !IsCanonicalEmptyInventoryObject(empty) ||
			CaptureOrdinaryInventoryObject(object) != command.sourceStateFingerprint ||
			CaptureOrdinaryInventoryObject(empty) != command.destinationStateFingerprint ||
			(!pocketOnly && (CaptureOrdinaryInventoryObject(from->inventory()[HANDPOS]) != command.handStateFingerprint ||
			CaptureOrdinaryInventoryObject(from->inventory()[SECONDHANDPOS]) != command.offhandStateFingerprint ||
			CaptureOrdinaryInventoryObject(to->inventory()[HANDPOS]) != command.targetHandStateFingerprint ||
			CaptureOrdinaryInventoryObject(to->inventory()[SECONDHANDPOS]) != command.targetOffhandStateFingerprint)) ||
			!InventorySwapSlotAccessible(*from, command.sourceSlot, empty) ||
			!InventorySwapSlotAccessible(*to, command.destinationSlot, object)) return false;
		if (!pocketOnly)
		{
			const OBJECTTYPE& finalHand = command.destinationSlot == HANDPOS ? object : to->inventory()[HANDPOS];
			const OBJECTTYPE& finalOffhand = command.destinationSlot == SECONDHANDPOS ? object : to->inventory()[SECONDHANDPOS];
			if (finalHand.exists() && ItemIsTwoHanded(finalHand.usItem) && finalOffhand.exists()) return false;
		}
		const UINT8 capacity = ItemSlotLimit(&object, command.destinationSlot, to, FALSE);
		if (capacity == 0 || (object.ubNumberOfObjects > capacity &&
				InventoryStackPart(*from, command.sourceSlot, *to, command.destinationSlot) == 0) ||
			!CanItemFitInPosition(to, &object, command.destinationSlot, FALSE) ||
			PythSpacesAway(command.expectedActorGrid, command.expectedTargetGrid) > PASSING_ITEM_DISTANCE_OKLIFE ||
			!SoldierTo3DLocationLineOfSightTest(from, command.expectedTargetGrid,
				command.expectedLevel, 3, TRUE, CALC_FROM_ALL_DIRS)) return false;
		actor = from;
		target = to;
		return true;
	}

	bool CoopGroundProjectionActorReady(const TacticalActor& actor) noexcept
	{
		return actor.roster().active() && actor.roster().inSector() && actor.roster().team() == gbPlayerNum &&
			!TileIsOutOfBounds(actor.position().gridNo()) && gpWorldLevelData &&
			static_cast<UINT32>(actor.position().gridNo()) < GetWorldTileMapSize() &&
			(actor.position().level() == FIRST_LEVEL || actor.position().level() == SECOND_LEVEL);
	}

	// What lies on this tile and level lies in a container: closed hides it,
	// open shows it. A door is openable too, but holds nothing.
	enum class ItemTileContainer : std::uint8_t { None, Open, Closed };
	ItemTileContainer ContainerOnTile(INT32 grid, INT8 level) noexcept
	{
		for (const STRUCTURE* box = FindStructure(grid, STRUCTURE_OPENABLE); box != nullptr;
			box = FindNextStructure(const_cast<STRUCTURE*>(box), STRUCTURE_OPENABLE))
		{
			if ((box->fFlags & STRUCTURE_ANYDOOR) != 0 ||
				box->sCubeOffset != (level ? STRUCTURE_ON_ROOF : STRUCTURE_ON_GROUND)) continue;
			return (box->fFlags & STRUCTURE_SWITCH) == 0 && StructureStandsOpen(box) ?
				ItemTileContainer::Open : ItemTileContainer::Closed;
		}
		return ItemTileContainer::None;
	}

	// What lies there with a booby trap can be seen, but a pickup does not take it:
	// the merc who reaches for it first has to deal with the trap. So it is with a
	// bomb somebody put down, or a grenade that did not go off.
	enum class GroundTraps : std::uint8_t { Refused, Shown };
	bool CaptureOrdinaryGroundItemPool(TacticalWorldItemId itemId, WORLDITEM*& item,
		ITEM_POOL*& itemPool, std::uint64_t& objectFingerprint, std::uint64_t& poolFingerprint,
		GroundTraps traps = GroundTraps::Refused) noexcept
	{
		item = nullptr;
		itemPool = nullptr;
		objectFingerprint = poolFingerprint = 0;
		if (!itemId.valid() || itemId.slot > TacticalMaximumWorldItemSlot ||
			!IsJa2TacticalWorldIntegrityValid() || is_networked || is_client || is_server ||
			!gpWorldLevelData) return false;
		WORLDITEM* const selected = ResolveJa2TacticalWorldItem(itemId);
		if (!selected || TileIsOutOfBounds(selected->sGridNo) ||
			static_cast<UINT32>(selected->sGridNo) >= GetWorldTileMapSize() ||
			(selected->ubLevel != FIRST_LEVEL && selected->ubLevel != SECOND_LEVEL) ||
			selected->bVisible != VISIBLE ||
			(GetMapElement(selected->sGridNo).uiFlags & MAPELEMENT_PLAYER_MINE_PRESENT) != 0 ||
			(selected->usFlags & WORLD_ITEM_GRIDNO_NOT_SET_USE_ENTRY_POINT) != 0 ||
			((selected->usFlags & WORLD_ITEM_ARMED_BOMB) != 0 &&
				(traps == GroundTraps::Refused || !IsArmedExplosive(selected->object))) || !selected->object.exists() ||
			selected->object.usItem == SWITCH || selected->object.usItem == ACTION_ITEM ||
			selected->object.usItem == OWNERSHIP) return false;
		std::uint64_t objectState = CaptureOrdinaryInventoryObject(selected->object);
		if (objectState == 0 && traps == GroundTraps::Shown)
			objectState = CaptureTrappedInventoryObject(selected->object);
		if (objectState == 0) return false;
		ITEM_POOL* pool = nullptr;
		if (!GetItemPool(selected->sGridNo, &pool, selected->ubLevel)) return false;
		// Nothing leaves a closed container, and what stock keeps out of the
		// picture is only in reach in an open one.
		const ItemTileContainer container = ContainerOnTile(selected->sGridNo, selected->ubLevel);
		if (container == ItemTileContainer::Closed || (container == ItemTileContainer::None &&
			(selected->usFlags & WORLD_ITEM_DONTRENDER) != 0)) return false;
		ITEM_POOL* const head = pool;
		const std::size_t maximum = std::min<std::size_t>(guiNumWorldItems, gWorldItems.size());
		std::size_t count = 0;
		ITEM_POOL* found = nullptr;
		ITEM_POOL* previous = nullptr;
		std::uint64_t fingerprint = 1469598103934665603ull;
		for (; pool != nullptr; previous = pool, pool = pool->pNext)
		{
			if (++count > maximum || pool->pPrev != previous || pool->iItemIndex < 0 ||
				static_cast<std::size_t>(pool->iItemIndex) >= maximum ||
				pool->sGridNo != selected->sGridNo || pool->ubLevel != selected->ubLevel) return false;
			const auto poolId = GetJa2TacticalWorldItemDirectory().identity(pool->iItemIndex);
			const WORLDITEM* const member = ResolveJa2TacticalWorldItem(poolId);
			// A marker (OWNERSHIP, normally hidden) says that the pile belongs to
			// somebody. Nobody can take the marker; what lies with it can be taken,
			// and the owner's reaction follows (AwaitOwnerReaction).
			if (!member || member->sGridNo != selected->sGridNo || member->ubLevel != selected->ubLevel) return false;
			MixTraversalState(fingerprint, poolId.slot);
			MixTraversalState(fingerprint, poolId.incarnation);
			MixTraversalState(fingerprint, member->object.usItem);
			MixTraversalState(fingerprint, member->sGridNo);
			MixTraversalState(fingerprint, member->ubLevel);
			MixTraversalState(fingerprint, member->usFlags);
			MixTraversalState(fingerprint, member->bVisible);
			MixTraversalState(fingerprint, member->bRenderZHeightAboveLevel);
			MixTraversalState(fingerprint, member->soldierID.i);
			MixTraversalState(fingerprint, pool->usFlags);
			MixTraversalState(fingerprint, pool->bRenderZHeightAboveLevel);
			if (poolId == itemId)
			{
				if (found || pool->pLevelNode == nullptr ||
					(pool->pLevelNode->uiFlags & LEVELNODE_ITEM) == 0) return false;
				found = pool;
			}
		}
		// Stock takes from the top of the furniture or from the ground, by the
		// height in the pool (ItemPoolOKForPickup), not in the world item.
		if (!found || (found->bRenderZHeightAboveLevel != 0 &&
			found->bRenderZHeightAboveLevel != GetLargestZLevelOfItemPool(head))) return false;
		item = selected;
		itemPool = found;
		objectFingerprint = objectState;
		poolFingerprint = fingerprint == 0 ? 1 : fingerprint;
		return true;
	}

	bool CaptureGroundPickupPool(TacticalActor& actor, TacticalWorldItemId itemId,
		WORLDITEM*& item, std::uint64_t& objectFingerprint, std::uint64_t& poolFingerprint,
		GroundTraps traps = GroundTraps::Refused) noexcept
	{
		item = nullptr;
		objectFingerprint = poolFingerprint = 0;
		if (!CoopGroundProjectionActorReady(actor)) return false;
		const WORLDITEM* const selected = ResolveJa2TacticalWorldItem(itemId);
		if (!selected || TileIsOutOfBounds(selected->sGridNo) ||
			static_cast<UINT32>(selected->sGridNo) >= GetWorldTileMapSize() ||
			selected->ubLevel != actor.position().level() ||
			!ItemPoolWithinReach(&actor, selected->sGridNo)) return false;
		ITEM_POOL* selectedPool = nullptr;
		return CaptureOrdinaryGroundItemPool(itemId, item, selectedPool, objectFingerprint, poolFingerprint, traps);
	}

	bool BelongsToSomebody(const WORLDITEM& item) noexcept
	{
		return ItemTypeExistsAtLocation(item.sGridNo, OWNERSHIP, item.ubLevel, nullptr) != FALSE;
	}

	// The merc's words with something new in hand, and what lies hidden beside it, as
	// after stock's own pickup. The items have moved already: no words are worth the game.
	void SayWhatWasPickedUp(TacticalActor& merc, INT32 grid, bool cool) noexcept
	{
		try { SpeakAboutPickup(&merc, 0, grid, cool ? TRUE : FALSE, FALSE); }
		catch (...) {}
	}

	// Stock picks up from where this merc stands now, for `cost` points.
	bool PickupFromHere(TacticalActor& actor, INT32 poolGrid, UINT16& cost) noexcept
	{
		const INT32 grid = actor.position().gridNo();
		if (poolGrid == grid)
		{
			cost = GetAPsToPickupItem(&actor, grid);
			return AdjustGridNoForItemPlacement(&actor, grid) == grid;
		}
		INT32 actionGrid = NOWHERE;
		return FindItemPickupAction(actor, poolGrid, actionGrid, cost) && actionGrid == grid;
	}

	bool ResolveAuthoritativeGroundPickup(const AuthoritativePickupWorldItemCommand& command,
		TacticalActor*& actor, WORLDITEM*& item)
	{
		actor = nullptr;
		item = nullptr;
		if (!IsStructurallyValidAuthoritativePickupWorldItemCommand(command) ||
			!HasNetworkPeerTacticalExecutionContext() || gpItemPointer != nullptr) return false;
		const auto identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!identity || identity.worldGeneration != command.expectedWorldGeneration ||
			identity.serial != command.expectedTurnSerial) return false;
		TacticalActor* const live = ResolveCoopAuthorizedLegacyCommandActor(
			command.soldier, command.source, command.authority);
		const TacticalActor* const merc = live;
		if (!live || live->identity().bodyType() > REGFEMALE ||
			(live->identity().profile() != NO_PROFILE && live->identity().profile() >= NUM_PROFILES) || AM_AN_EPC(merc) ||
			live->vitals().health() < CONSCIOUSNESS || live->inventory().size() != NUM_INV_SLOTS ||
			!FirstAidPoseReady(*live) || live->movement().waitAction() ||
			live->animationPlayback().surface() >= NUMANIMATIONSURFACETYPES ||
			!gAnimSurfaceDatabase[live->animationPlayback().surface()].hVideoObject ||
			IsUnsettledFireReadyPose(live->animationPlayback().state()) ||
			live->position().gridNo() != command.expectedActorGrid ||
			live->position().level() != command.expectedActorLevel ||
			live->animationPlayback().state() != command.expectedAnimationState ||
			live->position().direction() != command.expectedDirection ||
			live->pathing().desiredDirection() != command.expectedDirection ||
			CaptureInventorySwapActorState(*live) != command.expectedActorStateFingerprint) return false;
		WORLDITEM* selected = nullptr;
		std::uint64_t objectState = 0, poolState = 0;
		if (!CaptureGroundPickupPool(*live, command.item, selected, objectState, poolState) ||
			objectState != command.sourceStateFingerprint || poolState != command.expectedPoolStateFingerprint) return false;
		// What belongs to somebody stays while something else waits on the timer the
		// owner's reaction needs: for a second or so, and the player clicks again.
		if (BelongsToSomebody(*selected) && !OwnerReactionCanWait()) return false;
		if (command.destinationSlot == AuthoritativePickupAutoPlaceSlot)
		{
			if (CaptureAutoPlaceInventoryState(*live) != command.destinationStateFingerprint) return false;
		}
		else
		{
			OBJECTTYPE& destination = live->inventory()[command.destinationSlot];
			if (!IsCanonicalEmptyInventoryObject(destination) ||
				CaptureOrdinaryInventoryObject(destination) != command.destinationStateFingerprint ||
				!InventorySwapSlotAccessible(*live, command.destinationSlot, selected->object)) return false;
			const UINT8 capacity = ItemSlotLimit(&selected->object, command.destinationSlot, live, FALSE);
			if (capacity == 0 || selected->object.ubNumberOfObjects > capacity ||
				!CanItemFitInPosition(live, &selected->object, command.destinationSlot, FALSE)) return false;
		}
		UINT16 cost = 0;
		if (!PickupFromHere(*live, selected->sGridNo, cost) ||
			cost == 0 || cost > INT16_MAX || cost != command.expectedActionPointCost ||
			(IsJa2TacticalTurnBasedCombat() && live->actionPoints().current() < cost) ||
			!EnoughPoints(live, static_cast<INT16>(cost), 0, FALSE)) return false;
		actor = live;
		item = selected;
		return true;
	}

	// The co-op equipment continuation after a hand changed (the exact
	// transfer's; the auto placements share it, 11.21).
	void CompleteCoopHandEquipmentChange(TacticalActor& merc, UINT8 slot, UINT16 before, UINT16 after)
	{
		TacticalWeaponConfigurationResult result{};
		bool refreshHand = false;
		(void)ResolveEquipmentTacticalWeaponConfiguration(merc, slot, before, after, result, refreshHand);
		if (!IsValidTacticalWeaponConfigurationResult(result))
			throw std::runtime_error("invalid transfer equipment continuation");
		ApplyResolvedEquipmentChange(merc, result,
			TacticalWeaponConfigurationPostApplyPolicy::None, slot, before, after, refreshHand);
		if (!ApplyEquipmentBonusesChecked(merc))
			throw std::runtime_error("transfer equipment bonuses failed after mutation");
	}

	// The same after any slot below the pockets changed: what a merc wears on the
	// face can bring its own light.
	void CompleteCoopEquipmentChange(TacticalActor& merc, UINT8 slot, UINT16 before, UINT16 after)
	{
		if (!IsInventoryFaceSlot(slot))
		{
			CompleteCoopHandEquipmentChange(merc, slot, before, after);
			return;
		}
		TacticalWeaponConfigurationResult result{};
		bool refreshHand = false;
		(void)ResolveEquipmentTacticalWeaponConfiguration(merc, slot, before, after, result, refreshHand);
		if (!IsValidTacticalWeaponConfigurationResult(result))
			throw std::runtime_error("invalid face equipment continuation");
		ApplyWeaponConfigurationResult(merc, result);
		if (!TacticalActorLighting::refreshEquipmentPersonalLight(merc) || !ApplyEquipmentBonusesChecked(merc))
			throw std::runtime_error("face equipment continuation failed after mutation");
	}

	// The merc's hand items, before an auto placement may change them.
	std::array<UINT16, 2> CoopHandItems(const TacticalActor& merc) noexcept
	{
		const auto item = [&](UINT8 slot) {
			return merc.inventory()[slot].exists() ? merc.inventory()[slot].usItem : static_cast<UINT16>(NOTHING);
		};
		return {item(HANDPOS), item(SECONDHANDPOS)};
	}

	// Stock's AutoPlaceObject may put a gun into an empty hand: the hand's
	// equipment continuation follows, as for an exact transfer into a hand.
	void CompleteAutoPlacedHands(TacticalActor& merc, const std::array<UINT16, 2>& before)
	{
		const std::array<UINT16, 2> after = CoopHandItems(merc);
		if (after[0] != before[0]) CompleteCoopHandEquipmentChange(merc, HANDPOS, before[0], after[0]);
		if (after[1] != before[1]) CompleteCoopHandEquipmentChange(merc, SECONDHANDPOS, before[1], after[1]);
	}

	// A swap that changes what the merc wears on vest, thighs or back. The exact
	// states of the swapped objects do not hold here: the gear fills or empties.
	CommandDisposition ExecuteWornGearMove(const SwapInventorySlotsCommand& value, TacticalActor* actor)
	{
		try
		{
			const std::array<UINT16, 2> hands = CoopHandItems(*actor);
			MoveWornGear(*actor, value.sourceSlot, value.destinationSlot);
			CompleteAutoPlacedHands(*actor, hands);
			if (!ApplyEquipmentBonusesChecked(*actor))
				throw std::runtime_error("worn gear bonuses failed after mutation");
			actor->actionPoints().current() -= value.expectedActionPointCost;
			const UINT16 surface = actor->animationPlayback().surface();
			if (!IsJa2TacticalWorldIntegrityValid() || ResolveJa2TacticalEntity(value.soldier) != actor ||
				surface >= NUMANIMATIONSURFACETYPES || !gAnimSurfaceDatabase[surface].hVideoObject)
				throw std::runtime_error("worn gear move failed after mutation");
			return CommandDisposition::Applied;
		}
		catch (...)
		{
			MarkJa2TacticalWorldIntegrityFailure();
			throw;
		}
	}

	// Stock's single-item pickup (Handle Items.cpp, SoldierGetItemFromWorld)
	// for a command with pocket 255 (11.16): the ground object itself goes
	// through AutoPlaceObject. Taken whole, it leaves the pool and the merc pays
	// stock's AP. A part stacked into the inventory leaves the rest on the
	// ground, free, as stock's failed placement charges nothing (the co-op
	// client has no native cursor to take the rest). Nothing placed: refused,
	// nothing changed.
	CommandDisposition ExecuteAutoPlacedGroundPickup(const AuthoritativePickupWorldItemCommand& value,
		TacticalActor* actor, WORLDITEM* item, INT16 beforeAP, INT16 chargedAP)
	{
		// The item's own tile: beside the merc when it lay on a table or in a
		// crate. Read before the mutation empties the world item.
		const INT32 itemGrid = item->sGridNo;
		const UINT8 itemLevel = item->ubLevel;
		const bool owned = BelongsToSomebody(*item), cool = ItemIsCool(&item->object) != FALSE;
		try
		{
			const std::array<UINT16, 2> hands = CoopHandItems(*actor);
			// Gear the merc puts on at once may push something to the ground, which
			// can move the world's items: stock works on a copy meanwhile.
			OBJECTTYPE held = item->object;
			const BOOLEAN placed = AutoPlaceObject(actor, &held, TRUE);
			item = ResolveJa2TacticalWorldItem(value.item);
			if (!item) throw std::runtime_error("authoritative auto-placed pickup lost the world item");
			item->object = held;
			if (item->object.exists() && CaptureOrdinaryInventoryObject(item->object) == value.sourceStateFingerprint)
			{
				if (placed || CaptureAutoPlaceInventoryState(*actor) != value.destinationStateFingerprint)
					throw std::runtime_error("authoritative auto-placed pickup changed the merc but not the object");
				return CommandDisposition::Discard;
			}
			CompleteAutoPlacedHands(*actor, hands);
			if (!item->object.exists())
			{
				if (!placed ||
					!RemoveItemFromPool(itemGrid,
						static_cast<INT32>(value.item.slot), itemLevel) ||
					ResolveJa2TacticalWorldItem(value.item) != nullptr ||
					ItemExistsAtLocation(itemGrid, static_cast<INT32>(value.item.slot),
						itemLevel) ||
					ResolveJa2TacticalEntity(value.soldier) != actor)
					throw std::runtime_error("authoritative auto-placed pickup failed after mutation");
				DeductPoints(actor, value.expectedActionPointCost, 0);
				if (!IsJa2TacticalWorldIntegrityValid() || ResolveJa2TacticalEntity(value.soldier) != actor ||
					actor->actionPoints().current() != beforeAP - chargedAP)
					throw std::runtime_error("authoritative auto-placed pickup accounting failed after mutation");
				SayWhatWasPickedUp(*actor, itemGrid, cool);
				if (owned) AwaitOwnerReaction(*actor, itemGrid);
				return CommandDisposition::Applied;
			}
			if (!IsJa2TacticalWorldIntegrityValid() || ResolveJa2TacticalEntity(value.soldier) != actor ||
				ResolveJa2TacticalWorldItem(value.item) != item || actor->actionPoints().current() != beforeAP)
				throw std::runtime_error("authoritative partial pickup failed after mutation");
			SayWhatWasPickedUp(*actor, itemGrid, cool);
			if (owned) AwaitOwnerReaction(*actor, itemGrid);
			return CommandDisposition::Applied;
		}
		catch (...)
		{
			MarkJa2TacticalWorldIntegrityFailure();
			throw;
		}
	}

	// Stock's pass by a click on a teammate (Interface Items.cpp,
	// HandleItemPointerClick; 11.21): the giver's object goes through
	// AutoPlaceObject into the teammate and both pay stock's 3 AP, whole or in
	// part (the rest stays in the giver's slot, as stock leaves it on the
	// cursor). Nothing placed: refused, nothing changed (stock spends the AP and
	// says there is no room). No turn-to-face or pass animation.
	CommandDisposition ExecuteWorldClickPass(const TransferInventoryItemCommand& value,
		TacticalActor* actor, TacticalActor* target)
	{
		try
		{
			// Worn gear comes off first, with what its pockets hold.
			const bool worn = IsWornGearSlot(value.sourceSlot);
			OBJECTTYPE takenOff;
			const UINT16 item = actor->inventory()[value.sourceSlot].usItem;
			if (worn) TakeFromSlot(*actor, value.sourceSlot, takenOff);
			OBJECTTYPE& object = worn ? takenOff : actor->inventory()[value.sourceSlot];
			const std::array<UINT16, 2> targetHands = CoopHandItems(*target);
			const BOOLEAN placed = AutoPlaceObject(target, &object, TRUE);
			const bool whole = !object.exists();
			if (worn && !whole)
			{
				if (placed || CaptureAutoPlaceInventoryState(*target) != value.destinationStateFingerprint)
					throw std::runtime_error("world-click pass changed the teammate but not the gear");
				PutIntoSlot(*actor, value.sourceSlot, takenOff);
				return CommandDisposition::Discard;
			}
			if (!whole && CaptureOrdinaryInventoryObject(object) == value.sourceStateFingerprint)
			{
				if (placed || CaptureAutoPlaceInventoryState(*target) != value.destinationStateFingerprint)
					throw std::runtime_error("world-click pass changed the teammate but not the object");
				return CommandDisposition::Discard;
			}
			if (whole && !placed) throw std::runtime_error("world-click pass lost the object");
			CompleteAutoPlacedHands(*target, targetHands);
			if (whole && value.sourceSlot < 14) CompleteCoopEquipmentChange(*actor, value.sourceSlot, item, NOTHING);
			const auto validSurface = [](const TacticalActor& merc) {
				const auto surface = merc.animationPlayback().surface();
				return surface < NUMANIMATIONSURFACETYPES && gAnimSurfaceDatabase[surface].hVideoObject;
			};
			if (ResolveJa2TacticalEntity(value.soldier) != actor || ResolveJa2TacticalEntity(value.target) != target ||
				!validSurface(*actor) || !validSurface(*target))
				throw std::runtime_error("world-click pass failed after mutation");
			DeductPoints(actor, value.expectedActionPointCost, 0, UNTRIGGERED_INTERRUPT);
			DeductPoints(target, value.expectedActionPointCost, 0, UNTRIGGERED_INTERRUPT);
			return CommandDisposition::Applied;
		}
		catch (...)
		{
			MarkJa2TacticalWorldIntegrityFailure();
			throw;
		}
	}

	// Whether stock's own drop (AddItemToPool) can put this object down where the
	// merc stands: never where it would sink or turn into a corpse.
	bool StockGroundDropReady(const TacticalActor& merc, const OBJECTTYPE& object) noexcept
	{
		const INT32 grid = merc.position().gridNo();
		if (!gpWorldLevelData || TileIsOutOfBounds(grid) || static_cast<UINT32>(grid) >= GetWorldTileMapSize() ||
			HasItemFlag(object.usItem, CORPSE)) return false;
		const auto& directory = GetJa2TacticalWorldItemDirectory();
		return directory.nextIncarnation() != 0 && gWorldItems.size() < directory.maximumSlots() &&
			(merc.position().level() != FIRST_LEVEL || !ItemSinks(object.usItem) ||
			 !TERRAIN_IS_WATER(GetTerrainType(grid)));
	}

	// `placement` stays empty when stock's own drop puts the object down.
	bool ResolveAuthoritativeInventoryDrop(const AuthoritativeDropInventoryItemCommand& command,
		TacticalActor*& actor, std::optional<CoopOrdinaryGroundDropPlacement>& placement)
	{
		actor = nullptr;
		placement.reset();
		if (!IsStructurallyValidAuthoritativeDropInventoryItemCommand(command) ||
			!HasNetworkPeerTacticalExecutionContext() || gpItemPointer != nullptr) return false;
		const auto identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!identity || identity.worldGeneration != command.expectedWorldGeneration ||
			identity.serial != command.expectedTurnSerial) return false;
		TacticalActor* const live = ResolveCoopAuthorizedLegacyCommandActor(
			command.soldier, command.source, command.authority);
		const TacticalActor* const merc = live;
		if (!live || live->identity().bodyType() > REGFEMALE ||
			(live->identity().profile() != NO_PROFILE && live->identity().profile() >= NUM_PROFILES) || AM_AN_EPC(merc) ||
			live->vitals().health() < CONSCIOUSNESS || live->inventory().size() != NUM_INV_SLOTS ||
			!FirstAidPoseReady(*live) || live->movement().waitAction() ||
			live->animationPlayback().surface() >= NUMANIMATIONSURFACETYPES ||
			!gAnimSurfaceDatabase[live->animationPlayback().surface()].hVideoObject ||
			IsUnsettledFireReadyPose(live->animationPlayback().state()) ||
			live->position().gridNo() != command.expectedActorGrid ||
			live->position().level() != command.expectedActorLevel ||
			live->animationPlayback().state() != command.expectedAnimationState ||
			live->position().direction() != command.expectedDirection ||
			live->pathing().desiredDirection() != command.expectedDirection ||
			CaptureInventorySwapActorState(*live) != command.expectedActorStateFingerprint) return false;
		const OBJECTTYPE& source = live->inventory()[command.sourceSlot];
		if (!source.exists() || CaptureOrdinaryInventoryObject(source) != command.sourceStateFingerprint ||
			!SlotCanBeEmptied(*live, command.sourceSlot) ||
			AdjustGridNoForItemPlacement(live, command.expectedActorGrid) != command.expectedActorGrid) return false;
		CoopOrdinaryGroundDropPlacement exact;
		if (CaptureCoopOrdinaryGroundDropPlacement(command.soldier, command.sourceSlot, exact)) placement = exact;
		else if (!StockGroundDropReady(*live, source)) return false;
		// The native UI charges its basic pickup cost when dropping even if the
		// destination tile currently has no items. GetAPsToPickupItem returns zero
		// on such a tile and therefore is not the drop cost.
		const UINT16 cost = GetBasicAPsToPickupItem(live);
		if (cost == 0 || cost > INT16_MAX || cost != command.expectedActionPointCost ||
			(IsJa2TacticalTurnBasedCombat() && live->actionPoints().current() < cost) ||
			!EnoughPoints(live, static_cast<INT16>(cost), 0, FALSE)) return false;
		actor = live;
		return true;
	}

	// Stock's drop where the merc stands (Interface Items.cpp, HandleItemPointerClick),
	// onto whatever lies there already. Worn gear goes with what its pockets hold.
	CommandDisposition ExecuteStockGroundDrop(const AuthoritativeDropInventoryItemCommand& value,
		TacticalActor* actor, INT16 beforeAP, INT16 chargedAP)
	{
		try
		{
			const UINT16 item = actor->inventory()[value.sourceSlot].usItem;
			OBJECTTYPE dropped;
			TakeFromSlot(*actor, value.sourceSlot, dropped);
			INT32 index = -1;
			if (!AddItemToPoolAndGetIndex(actor->position().gridNo(), &dropped, VISIBLE,
					static_cast<UINT8>(actor->position().level()), 0, -1, actor->identity().id(), &index) ||
				index < 0 || static_cast<std::size_t>(index) >= gWorldItems.size() ||
				!gWorldItems[index].fExists || gWorldItems[index].object.usItem != item ||
				!GetJa2TacticalWorldItemDirectory().identity(static_cast<UINT32>(index)).valid() ||
				!IsCanonicalEmptyInventoryObject(actor->inventory()[value.sourceSlot]))
				throw std::runtime_error("stock ground drop failed after mutation");
			if (value.sourceSlot < 14) CompleteCoopEquipmentChange(*actor, value.sourceSlot, item, NOTHING);
			DeductPoints(actor, value.expectedActionPointCost, 0);
			if (!IsJa2TacticalWorldIntegrityValid() || ResolveJa2TacticalEntity(value.soldier) != actor ||
				actor->actionPoints().current() != beforeAP - chargedAP)
				throw std::runtime_error("stock ground drop accounting failed after mutation");
			return CommandDisposition::Applied;
		}
		catch (...)
		{
			MarkJa2TacticalWorldIntegrityFailure();
			throw;
		}
	}

	// Peaceful stock give-to-NPC: every proof of the prepared command, no open
	// talk panel (merc chatter may be playing; stock gives start or queue their
	// conversation behind it), and an exact adjacent profiled non-player NPC who is no
	// recruited RPC. A dealer puts it on the table of their shop (Tactical/ShopHost.h).
	bool ResolveAuthoritativeGiveItem(const AuthoritativeGiveItemCommand& command,
		TacticalActor*& actor, TacticalActor*& npc)
	{
		actor = npc = nullptr;
		const TacticalActor* observed = nullptr;
		// Opt-in (JA2_COOP_INVENTORY_DIAGNOSTIC=1) scalar trace of the first
		// refused stage; never changes the outcome.
		const auto fail = [&](const char* stage, std::uint64_t expected = 0, std::uint64_t seen = 0) noexcept {
			if (!DedicatedCoopInventoryDiagnosticEnabled()) return false;
			DedicatedCoopInventoryDiagnostic value;
			value.actorSlot = command.soldier.slot; value.incarnation = command.soldier.incarnation;
			value.sourceSlot = command.sourceSlot; value.destinationSlot = command.target.slot;
			value.world = command.expectedWorldGeneration; value.turn = command.expectedTurnSerial;
			value.expected = expected; value.observed = seen;
			if (observed)
			{
				value.actorObserved = true;
				value.grid = observed->position().gridNo();
				value.animation = observed->animationPlayback().state();
				value.direction = observed->position().direction();
				value.desiredDirection = observed->pathing().desiredDirection();
				value.otherFlags = static_cast<std::uint32_t>(observed->status().flags() & 0xFFFFFFFFu);
			}
			TraceDedicatedCoopInventoryRejection(stage, value);
			return false;
		};
		if (!IsStructurallyValidAuthoritativeGiveItemCommand(command)) return fail("give-structure");
		if (!HasNetworkPeerTacticalExecutionContext() || gpItemPointer != nullptr) return fail("give-context");
		if (IsJa2TacticalCombatActive() || gfInTalkPanel || DedicatedCoopConversationStarting()) return fail("give-combat-or-panel");
		const auto identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!identity || identity.worldGeneration != command.expectedWorldGeneration ||
			identity.serial != command.expectedTurnSerial)
			return fail("give-world", command.expectedTurnSerial, identity ? identity.serial : 0);
		TacticalActor* const live = ResolveCoopAuthorizedLegacyCommandActor(
			command.soldier, command.source, command.authority);
		observed = live;
		const TacticalActor* const merc = live;
		if (!live || live->identity().bodyType() > REGFEMALE || live->identity().profile() == NO_PROFILE ||
			live->identity().profile() >= NUM_PROFILES || AM_AN_EPC(merc) ||
			live->vitals().health() < OKLIFE || live->inventory().size() != NUM_INV_SLOTS) return fail("give-merc");
		if (!FirstAidPoseReady(*live) || live->movement().waitAction() ||
			(live->status().flags() & SOLDIER_ENGAGEDINACTION) != 0 ||
			IsUnsettledFireReadyPose(live->animationPlayback().state())) return fail("give-merc-busy");
		if (live->position().gridNo() != command.expectedActorGrid ||
			live->position().level() != command.expectedActorLevel ||
			live->animationPlayback().state() != command.expectedAnimationState ||
			live->position().direction() != command.expectedDirection)
			return fail("give-merc-pose", command.expectedAnimationState, live->animationPlayback().state());
		const std::uint64_t actorState = CaptureInventorySwapActorState(*live);
		if (actorState != command.expectedActorStateFingerprint)
			return fail("give-merc-state", command.expectedActorStateFingerprint, actorState);
		const OBJECTTYPE& source = live->inventory()[command.sourceSlot];
		const std::uint64_t objectState = source.exists() ? CaptureOrdinaryInventoryObject(source) : 0;
		if (!source.exists() || objectState != command.sourceStateFingerprint ||
			!InventorySwapSlotAccessible(*live, command.sourceSlot, source) || command.count > source.ubNumberOfObjects ||
			(command.object != AnyStackObject && command.object >= source.ubNumberOfObjects))
			return fail("give-source", command.sourceStateFingerprint, objectState);
		TacticalActor* const target = ResolveLiveCommandActor(command.target);
		if (!target || target == live || !target->roster().active() || !target->roster().inSector() ||
			target->roster().team() == OUR_TEAM || target->identity().profile() == NO_PROFILE ||
			target->identity().profile() >= NUM_PROFILES || target->vitals().health() < OKLIFE ||
			RPC_RECRUITED(target)) return fail("give-npc");
		observed = target;
		if ((target->status().flags() & SOLDIER_ENGAGEDINACTION) != 0 ||
			target->position().level() != live->position().level() ||
			target->position().gridNo() != command.expectedTargetGrid)
			return fail("give-npc-busy", command.expectedTargetGrid, target->position().gridNo());
		UINT8 direction = 0;
		INT32 adjusted = 0;
		if (FindAdjacentGridEx(live, target->position().gridNo(), &direction, &adjusted, TRUE, FALSE) !=
			live->position().gridNo()) return fail("give-not-adjacent");
		actor = live;
		npc = target;
		return true;
	}

	std::uint64_t CaptureFirstAidKitStateFingerprint(const TacticalActor& medic) noexcept
	{
		if (medic.inventory().size() <= HANDPOS) return 0;
		const OBJECTTYPE& kit = medic.inventory()[HANDPOS];
		const std::uint64_t fingerprint = CaptureOrdinaryInventoryObject(kit);
		// Stock kits carry no attachments; an attached object stays outside first aid.
		return fingerprint != 0 && kit.exists() && Item[kit.usItem].usItemClass == IC_MEDKIT &&
			HasOnlyEmptyAttachmentSlots(*kit[0]) && kit[0]->data.objectStatus > 0 ? fingerprint : 0;
	}

	bool FirstAidStartPoseReady(const TacticalActor& actor) noexcept
	{
		// Some active traversals (including HOPFENCE) are ANIM_STATIONARY.
		// Only settled idle or stationary aim poses may start or receive this
		// medical service; native START_AID replaces the medic's pose. Stock's
		// turn-based last stride kept at a route's end is that idle boundary
		// too: stock's pending first aid (MERC_GIVEAID, Overhead.cpp) begins
		// from it on arrival, as the walk-up's aid does after it (slice 10).
		// So is the stride a merc was halted in; the begin ends that walk first.
		// People the squad escorts crouch low in their own way, and can be helped there.
		const TacticalActor* const person = &actor;
		const bool escortCowers = TacticalActorConditions::isCowering(actor) &&
			actor.roster().team() == gbPlayerNum && AM_AN_EPC(person);
		if (!RestsInIdlePose(actor) && !escortCowers && !TacticalActorRouteExecution::restsInStride(actor))
			return false;
		const bool waits = TacticalActorRouteExecution::waitsForTile(actor);
		const bool halted = waits || TacticalActorRouteExecution::haltedEnRoute(actor);
		const auto& intent = actor.animationIntent();
		const auto& activity = actor.animationActivity();
		const auto& movement = actor.movement();
		const auto& path = actor.pathing();
		return !intent.hasPendingAnimation() && !intent.hasSecondaryPendingAnimation() &&
			!intent.hasPendingStance() && !intent.hasPendingDirection() &&
			!intent.continuesAfterStance() && !intent.stopPendingNextTile() &&
			!intent.turningFromUi() &&
			KeepsAskedHeight(actor) &&
			!activity.nonInterruptible() && !activity.realtimeNonInterruptible() &&
			!activity.turningUntilDone() && !activity.turningFromProneMode() &&
			!activity.turningToShoot() && !activity.turningToFall() && // at rest, so no fall is on (tryingToFall may be left over)
			!activity.paused() && !activity.gettingHit() && !activity.holdAttackerUntilDone() &&
			!activity.suppressionStanceChange() &&
			!actor.pendingAction().active() && !actor.runtime().worldObject.active() &&
			!actor.runtime().pendingAction.delayedDamage &&
			(actor.status().flags() & SOLDIER_LOCKPENDINGACTIONCOUNTER) == 0 &&
			!actor.schedule().assigned() && !actor.schedule().doorContinuationPending() &&
			// A settled merc may still carry the stock halted flag (out of AP
			// to finish a move after a sighting or interrupt); stock treats it
			// as idle and clears the flag when the next animation starts. A
			// pause left from a finished route is stale the same way.
			(waits || !movement.delayed()) && (halted || !TacticalActorRouteExecution::movementPausedEnRoute(actor)) &&
			!movement.waitingForAction() && !movement.turnActive() &&
			!movement.continuedPathValid() && !movement.delayedByNetwork() &&
			path.desiredDirection() == actor.position().direction() &&
			path.pathSize() <= MAX_PATH_LIST_SIZE && (halted || (path.pathIndex() == path.pathSize() &&
			(path.pathSize() == 0 || path.finalDestinationGrid() == actor.position().gridNo()))) &&
			!actor.fireControl().reloading() && actor.fireControl().bulletsLeft() == 0 &&
			FireSequenceIdle(actor) &&
			!actor.service().hasPartner() && !actor.service().hasProviders() &&
			!actor.vitals().isUndergoingSurgery();
	}

	// Whether the medic can take the aid's pose where they stand: stock's
	// START_AID kneels, and the prone aid lies. Nobody kneels in water, and who
	// lies the wrong way round rises, turns and lies down again. Asked before the
	// aid begins: stock starts it even when the change of stance is refused.
	bool FirstAidStancePossible(TacticalActor& medic, const TacticalActor& patient, std::uint8_t direction) noexcept
	{
		const UINT16 medicState = medic.animationPlayback().state();
		const UINT16 patientState = patient.animationPlayback().state();
		if (medicState >= NUMANIMATIONSTATES || patientState >= NUMANIMATIONSTATES) return false;
		const UINT8 height = gAnimControl[medicState].ubEndHeight;
		if (height == ANIM_CROUCH) return true;
		if (height != ANIM_PRONE || gAnimControl[patientState].ubEndHeight != ANIM_PRONE)
			return TacticalActorMobility::isValidStance(medic, ANIM_CROUCH);
		return direction == medic.position().direction() ||
			(TacticalActorMobility::isValidStance(medic, ANIM_CROUCH) &&
			 TacticalActorMobility::isValidStance(medic, static_cast<std::int8_t>(direction), ANIM_PRONE));
	}

	// Where a fall or a collapse leaves someone who does not get up again: the
	// rest poses HandleCheckForDeathCommonCode (Soldier Ani.cpp) ends in.
	bool IsFallenRestPose(UINT16 animation) noexcept
	{
		switch (animation)
		{
			case FLYBACKHIT_STOP: case FALLBACKHIT_STOP: case FALLOFF_STOP: case FALLOFF_FORWARD_STOP:
			case STAND_FALLFORWARD_STOP: case PRONE_LAYFROMHIT_STOP:
				return true;
			default:
				return false;
		}
	}

	// The patient of a first aid. Someone who collapsed lies in the pose they
	// fell in and still holds the walk or the turn they were on; stock treats
	// them all the same. Only what still happens to them has to end first.
	bool FirstAidPatientReady(const TacticalActor& patient) noexcept
	{
		if (!patient.collapseState().tactical() || !IsFallenRestPose(patient.animationPlayback().state()))
			return FirstAidStartPoseReady(patient);
		const auto& activity = patient.animationActivity();
		return !patient.animationIntent().hasPendingAnimation() &&
			!activity.nonInterruptible() && !activity.gettingHit() && !activity.holdAttackerUntilDone() &&
			!patient.runtime().pendingAction.delayedDamage &&
			!patient.service().hasPartner() && !patient.service().hasProviders() &&
			!patient.vitals().isUndergoingSurgery();
	}

	// Stock's click asks before a surgery instead of refusing
	// (UIMouseOnValidAttackLocation's medkit branch): a doctor holding a
	// medical bag, under the new trait system, over a patient below full life
	// with a healable injury. The medic's hand slot must exist.
	bool StockFirstAidAsksSurgery(TacticalActor& medic, const TacticalActor& patient) noexcept
	{
		return NUM_SKILL_TRAITS(&medic, DOCTOR_NT) >= gSkillTraitValues.ubDONumberTraitsNeededForSurgery &&
			ItemIsMedicalKit(medic.inventory()[HANDPOS].usItem) && gGameOptions.fNewTraitSystem &&
			patient.vitals().health() != patient.vitals().maximumHealth() &&
			patient.vitals().healableInjury() >= 100;
	}

	// Stock's first-aid click refusals before any walk, in stock's order
	// (UIMouseOnValidAttackLocation's medkit branch, Handle UI.cpp): a vehicle
	// or the robot can't be treated, a medic without medical skill can't
	// treat, a surgery stock would ask about passes (`surgery`), and a patient
	// who doesn't bleed needs rest below full life and no aid at full life.
	// The medic's hand slot must exist.
	TacticalFirstAidRefusal StockFirstAidClickRefusal(TacticalActor& medic, const TacticalActor& patient,
		bool& surgery) noexcept
	{
		surgery = false;
		if ((patient.status().flags() & (SOLDIER_VEHICLE | SOLDIER_ROBOT)) != 0)
			return TacticalFirstAidRefusal::CannotTreat;
		if (medic.statistics().medical() == 0) return TacticalFirstAidRefusal::NoMedicalSkill;
		if (StockFirstAidAsksSurgery(medic, patient))
		{
			surgery = true;
			return TacticalFirstAidRefusal::None;
		}
		if (patient.vitals().bleeding() == 0 && patient.vitals().health() != patient.vitals().maximumHealth())
			return TacticalFirstAidRefusal::NeedsRest;
		if (patient.vitals().bleeding() == 0 && patient.vitals().health() >= OKLIFE)
			return TacticalFirstAidRefusal::NoNeed;
		return TacticalFirstAidRefusal::None;
	}

	// Who may treat whom, wherever the medic stands; shared by the begin and
	// the walk-up to it. The medic: a merc body (the native first-aid
	// animation surfaces exist only for merc body types; MedicalSession
	// associates the service even when surface loading fails, so unsupported
	// bodies must never enter that mutating path) with a hand slot, on the
	// player team. The patient: an active, living teammate, not on duty
	// elsewhere and not riding a vehicle. And no surgery, which co-op does not
	// offer. Then stock's click rule (slice 10, G5): stock's refusals refuse.
	// Stock asks before a surgery; co-op never asks, so for such a pair the
	// authority keeps its earlier rule: plain first aid for a patient who
	// bleeds or is below OKLIFE.
	bool FirstAidPairAdmissible(TacticalActor& medic, const TacticalActor& patient) noexcept
	{
		if (medic.identity().bodyType() > REGFEMALE ||
			medic.inventory().size() <= HANDPOS ||
			medic.roster().team() != gbPlayerNum ||
			patient.roster().team() != gbPlayerNum ||
			!patient.roster().active() ||
			patient.vitals().health() <= 0 ||
			patient.assignment().current() >= ON_DUTY ||
			(patient.status().flags() & (SOLDIER_VEHICLE | SOLDIER_DRIVER | SOLDIER_PASSENGER)) != 0 ||
			TacticalActorMedicalSession::wouldPerformSurgery(medic, patient))
			return false;
		bool surgery = false;
		if (StockFirstAidClickRefusal(medic, patient, surgery) != TacticalFirstAidRefusal::None) return false;
		return !surgery || patient.vitals().bleeding() > 0 || patient.vitals().health() < OKLIFE;
	}

	bool ResolveFirstAidActionTile(TacticalActor& medic, const TacticalActor& patient,
		std::uint8_t& direction) noexcept
	{
		const INT32 actorGrid = medic.position().gridNo();
		const INT32 targetGrid = patient.position().gridNo();
		const INT8 level = medic.position().level();
		if (!gubWorldMovementCosts || TileIsOutOfBounds(actorGrid) || TileIsOutOfBounds(targetGrid) ||
			level < FIRST_LEVEL || level > SECOND_LEVEL || patient.position().level() != level) return false;
		// Self-aid: the stock action-grid search returns the medic's own tile
		// and its current facing.
		if (&medic == &patient)
		{
			direction = medic.position().direction();
			return direction < NUM_WORLD_DIRECTIONS;
		}
		// FindAdjacentGridEx returns the medic's current cardinal action tile
		// after this same native travel-cost check. Calling its general search
		// can PlotPath through earlier candidates, mutating path scratch/RNG.
		// Adjacent-only aid needs neither an approach route nor those searches.
		// Someone lying down covers more than their own tile. Stock also tries the
		// sides of the first tile around it where it finds them.
		INT32 lyingGrid = NOWHERE;
		if (gAnimControl[patient.animationPlayback().state()].ubEndHeight == ANIM_PRONE)
			for (UINT8 side = 0; side < NUM_WORLD_DIRECTIONS && lyingGrid == NOWHERE; ++side)
				if (WhoIsThere2(targetGrid + DirectionInc(side), level) == patient.identity().id())
					lyingGrid = targetGrid + DirectionInc(side);
		for (const INT32 treatedGrid : {targetGrid, lyingGrid})
			for (const UINT8 fromPatient : {NORTH, EAST, SOUTH, WEST})
			{
				if (treatedGrid == NOWHERE ||
					NewGridNo(treatedGrid, DirectionInc(fromPatient)) != actorGrid) continue;
				if (DoorTravelCost(&medic, actorGrid,
					gubWorldMovementCosts[actorGrid][fromPatient][level], FALSE, nullptr) >= TRAVELCOST_BLOCKED)
					continue;
				direction = GetDirectionFromGridNo(treatedGrid, &medic);
				return direction < NUM_WORLD_DIRECTIONS;
			}
		return false;
	}

	bool ResolveBeginFirstAid(const BeginFirstAidCommand& command,
		TacticalActor*& medic, TacticalActor*& patient) noexcept
	{
		medic = nullptr;
		patient = nullptr;
		if (!IsStructurallyValidBeginFirstAidCommand(command) ||
			is_networked || is_client || is_server ||
			!IsJa2TacticalWorldIntegrityValid() ||
			!HasNetworkPeerTacticalExecutionContext())
			return false;
		const Ja2TacticalTurnIdentity identity =
			GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!identity || identity.worldGeneration != command.expectedWorldGeneration ||
			identity.serial != command.expectedTurnSerial)
			return false;
		TacticalActor* const resolvedMedic = ResolveCoopAuthorizedLegacyCommandActor(
			command.soldier, command.source, command.authority);
		TacticalActor* const resolvedPatient = ResolveLiveCommandActor(command.target);
		if (!resolvedMedic || !resolvedPatient ||
			!FirstAidPairAdmissible(*resolvedMedic, *resolvedPatient) ||
			TileIsOutOfBounds(command.expectedActorGrid) ||
			TileIsOutOfBounds(command.expectedTargetGrid) ||
			!gubWorldMovementCosts ||
			!FirstAidStartPoseReady(*resolvedMedic) || !FirstAidPatientReady(*resolvedPatient) ||
			resolvedMedic->position().gridNo() != command.expectedActorGrid ||
			resolvedPatient->position().gridNo() != command.expectedTargetGrid ||
			resolvedMedic->position().level() != command.expectedLevel ||
			resolvedPatient->position().level() != command.expectedLevel ||
			resolvedMedic->animationPlayback().state() != command.expectedAnimationState ||
			resolvedPatient->animationPlayback().state() != command.expectedTargetAnimationState ||
			resolvedMedic->inventory()[HANDPOS].usItem != command.expectedHandItem ||
			CaptureFirstAidKitStateFingerprint(*resolvedMedic) != command.expectedKitStateFingerprint ||
			WhoIsThere2(command.expectedTargetGrid, command.expectedLevel) !=
				resolvedPatient->identity().id())
			return false;
		UINT8 direction = 0;
		if (!ResolveFirstAidActionTile(*resolvedMedic, *resolvedPatient, direction) ||
			direction != command.direction ||
			!FirstAidStancePossible(*resolvedMedic, *resolvedPatient, direction))
			return false;
		const INT16 cost = TacticalActorMedicalSession::beginActionPointCost(*resolvedMedic);
		if (cost != command.expectedActionPointCost ||
			!EnoughPoints(resolvedMedic, cost, APBPConstants[BP_START_FIRST_AID], FALSE))
			return false;
		medic = resolvedMedic;
		patient = resolvedPatient;
		return true;
	}

	// Retained window completion and fence continuation can clear or rewrite
	// route, pending-action, animation-intent, schedule, and movement state.
	// Capture every such scalar plus the complete fixed route so changed
	// same-kind AI/action state cannot be mistaken for the issued continuation.
	// An indistinguishable identical-state ABA still needs a future generation
	// token and therefore remains documented debt.
	std::uint64_t CaptureTraversalStateFingerprint(
		const TacticalActor& soldier) noexcept
	{
		std::uint64_t fingerprint = 1469598103934665603ull;
		MixTraversalState(fingerprint, soldier.roster().active());
		MixTraversalState(fingerprint, soldier.roster().inSector());
		MixTraversalState(fingerprint, soldier.identity().bodyType());
		MixTraversalState(fingerprint, soldier.vitals().health());
		MixTraversalState(fingerprint, soldier.position().gridNo());
		MixTraversalState(fingerprint, soldier.position().level());
		MixTraversalState(fingerprint, soldier.position().direction());
		MixTraversalState(fingerprint, soldier.position().worldXInt());
		MixTraversalState(fingerprint, soldier.position().worldYInt());
		MixTraversalState(
			fingerprint, soldier.animationPlayback().state());
		MixTraversalState(fingerprint, soldier.aiPlanning().lastAction());
		MixTraversalState(fingerprint, soldier.aiPlanning().action());
		MixTraversalState(fingerprint, soldier.aiPlanning().actionData());
		// ExecuteAction publishes actionInProgress=TRUE only after a retained
		// producer returns. It is the one expected post-dispatch transition and
		// therefore cannot participate in this pre-execution fingerprint.
		MixTraversalState(
			fingerprint, soldier.pathing().destinationX());
		MixTraversalState(
			fingerprint, soldier.pathing().destinationY());
		MixTraversalState(
			fingerprint, soldier.pathing().destinationGrid());
		MixTraversalState(
			fingerprint, soldier.pathing().finalDestinationGrid());
		MixTraversalState(fingerprint, soldier.pathing().pathIndex());
		MixTraversalState(fingerprint, soldier.pathing().pathSize());
		MixTraversalState(fingerprint, soldier.pathing().stored());
		for (std::size_t index = 0;
			index < TacticalTraversalPathCapacity;
			++index)
			MixTraversalState(
				fingerprint, soldier.pathing().path()[index]);
		MixTraversalState(fingerprint, soldier.movement().delayCounter());
		MixTraversalState(
			fingerprint, soldier.movement().delayedCauseGrid());
		MixTraversalState(fingerprint, soldier.movement().delayedFlags());
		MixTraversalState(fingerprint, soldier.movement().reverse());
		MixTraversalState(
			fingerprint,
			static_cast<std::uint8_t>(
				soldier.movement().outOfActionPoints()));
		MixTraversalState(fingerprint, soldier.movement().reservedGrid());
		MixTraversalState(
			fingerprint, soldier.movement().moveSpeedOverride().i);
		MixTraversalState(
			fingerprint, soldier.movement().usesMoveSpeedOverride());
		MixTraversalState(fingerprint, soldier.pendingAction().action());
		MixTraversalState(
			fingerprint, soldier.pendingAction().animationCount());
		MixTraversalState(
			fingerprint, soldier.pendingAction().primaryData());
		MixTraversalState(
			fingerprint, soldier.pendingAction().secondaryData());
		MixTraversalState(
			fingerprint, soldier.pendingAction().tertiaryData());
		MixTraversalState(
			fingerprint, soldier.pendingAction().doorHandleCode());
		MixTraversalState(
			fingerprint, soldier.pendingAction().quaternaryData());
		MixTraversalState(
			fingerprint, soldier.pendingAction().nextSpecialData());
		MixTraversalState(
			fingerprint, soldier.pendingAction().interruptionMarker());
		MixTraversalState(
			fingerprint, soldier.pendingAction().inventorySlot());
		MixTraversalState(fingerprint, soldier.actionPoints().current());
		MixTraversalState(fingerprint, soldier.vitals().breath());
		MixTraversalState(
			fingerprint,
			static_cast<std::uint8_t>(
				soldier.collapseState().tactical() != FALSE));
		MixTraversalState(fingerprint, soldier.schedule().doorOpenPhase());
		MixTraversalState(fingerprint, soldier.schedule().doorGrid());
		MixTraversalState(
			fingerprint, soldier.animationIntent().pendingAnimation());
		MixTraversalState(
			fingerprint, soldier.animationIntent().secondaryPendingAnimation());
		MixTraversalState(
			fingerprint, soldier.animationIntent().pendingDirection());
		MixTraversalState(
			fingerprint, soldier.animationIntent().continuationMode());
		MixTraversalState(
			fingerprint, soldier.animationActivity().turningFromProneMode());
		MixTraversalState(
			fingerprint, soldier.animationActivity().turningToShoot());
		return fingerprint == TacticalTraversalNoExpectedStateFingerprint
			? fingerprint - 1
			: fingerprint;
	}

	std::uint64_t CaptureWorldObjectActorStateFingerprint(
		const TacticalActor& soldier) noexcept
	{
		std::uint64_t fingerprint =
			CaptureTraversalStateFingerprint(soldier);
		MixTraversalState(fingerprint, soldier.roster().team());
		MixTraversalState(fingerprint, soldier.movement().mode());
		MixTraversalState(
			fingerprint, soldier.movement().absoluteDestination());
		MixTraversalState(fingerprint, soldier.aiBehavior().flags());
		MixTraversalState(fingerprint, soldier.schedule().id());
		MixTraversalState(fingerprint, soldier.schedule().progress());
		MixTraversalState(
			fingerprint,
			soldier.runtime().pendingAction.targetIncarnation);
		// Replication provenance deliberately stays out: playback changes it
		// from live System to Replay. The async owner's exact identity remains
		// deterministic and must still match across the delayed completion.
		MixTraversalState(
			fingerprint,
			soldier.runtime().worldObject.actorIncarnation());
		MixTraversalState(
			fingerprint, soldier.runtime().worldObject.objectGrid());
		MixTraversalState(
			fingerprint,
			soldier.runtime().worldObject.objectStructureId());
		MixTraversalState(
			fingerprint,
			static_cast<std::uint8_t>(
				soldier.runtime().worldObject.owner()));
		MixTraversalState(
			fingerprint,
			static_cast<std::uint8_t>(
				soldier.runtime().worldObject.awaitsDoorChange()));
		return fingerprint == TacticalWorldObjectNoExpectedFingerprint
			? fingerprint - 1
			: fingerprint;
	}

	std::uint64_t CaptureWorldObjectFingerprint(
		const STRUCTURE& structure) noexcept
	{
		std::uint64_t fingerprint = 1469598103934665603ull;
		const STRUCTURE* base = FindBaseStructure(
			const_cast<STRUCTURE*>(&structure));
		if (!base) return TacticalWorldObjectNoExpectedFingerprint;
		const auto mixStructure = [&fingerprint](const STRUCTURE& value) {
			// Only persisted/gameplay value fields participate. Linkage,
			// database/shape pointers, density caches, and other address-backed
			// representation details are deliberately excluded.
			MixTraversalState(fingerprint, value.fFlags);
			MixTraversalState(fingerprint, value.sGridNo);
			MixTraversalState(fingerprint, value.sBaseGridNo);
			MixTraversalState(fingerprint, value.usStructureID);
			MixTraversalState(fingerprint, value.sCubeOffset);
			MixTraversalState(fingerprint, value.ubWallOrientation);
			MixTraversalState(fingerprint, value.ubStructureHeight);
		};
		mixStructure(structure);
		mixStructure(*base);
		if (const DOOR* door = FindDoorInfoAtGridNo(base->sGridNo))
		{
			MixTraversalState(
				fingerprint, static_cast<std::uint8_t>(1));
			MixTraversalState(fingerprint, door->sGridNo);
			MixTraversalState(fingerprint, door->fLocked);
			MixTraversalState(fingerprint, door->ubTrapLevel);
			MixTraversalState(fingerprint, door->ubTrapID);
			MixTraversalState(fingerprint, door->ubLockID);
			MixTraversalState(fingerprint, door->bPerceivedLocked);
			MixTraversalState(fingerprint, door->bPerceivedTrapped);
			MixTraversalState(fingerprint, door->bLockDamage);
		}
		else
			MixTraversalState(
				fingerprint, static_cast<std::uint8_t>(0));
		if (const DOOR_STATUS* status = GetDoorStatus(base->sGridNo))
		{
			MixTraversalState(
				fingerprint, static_cast<std::uint8_t>(1));
			MixTraversalState(fingerprint, status->sGridNo);
			MixTraversalState(fingerprint, status->ubFlags);
		}
		else
			MixTraversalState(
				fingerprint, static_cast<std::uint8_t>(0));
		return fingerprint == TacticalWorldObjectNoExpectedFingerprint
			? fingerprint - 1
			: fingerprint;
	}

	bool IsWorldObjectOperationCurrent(
		const STRUCTURE& structure,
		TacticalWorldObjectOperation operation) noexcept;

	bool IsAuthoritativeDoorActorEligible(
		TacticalActor& soldier) noexcept
	{
		if (OK_CONTROLLABLE_MERC((&soldier)) == FALSE ||
			soldier.roster().team() != gbPlayerNum ||
			soldier.assignment().current() >= ON_DUTY ||
			(soldier.status().flags() &
				(SOLDIER_VEHICLE | SOLDIER_DRIVER | SOLDIER_PASSENGER |
				 SOLDIER_PCUNDERAICONTROL)) != 0 ||
			gTacticalStatus.fAutoBandageMode ||
			soldier.position().level() != FIRST_LEVEL ||
			soldier.collapseState().tactical() ||
			soldier.movement().waitingForAction() ||
			soldier.fireControl().reloading() ||
			!FireSequenceIdle(soldier) ||
			soldier.pendingAction().action() != NO_PENDING_ACTION ||
			soldier.runtime().worldObject.active() ||
			soldier.animationIntent().hasPendingAnimation() ||
			soldier.animationIntent().hasSecondaryPendingAnimation() ||
			!CanBeginWorldObjectInteraction(soldier))
			return false;
		const UINT16 animation = soldier.animationPlayback().state();
		// Stock's turn-based last stride kept at the end of a walk is at rest
		// too, and so is a stride the merc was halted in; the executors end it
		// before the merc touches the door.
		return animation < NUMANIMATIONSTATES &&
			((gAnimControl[animation].uiFlags &
				(ANIM_MOVING | ANIM_SPECIALMOVE | ANIM_FIRE)) == 0 ||
			 TacticalActorRouteExecution::restsInStride(soldier));
	}

	// A door, a crate, locker or cupboard, or a switch on a wall: the same order opens all.
	bool ResolveAuthoritativeDoorOpenClose(
		const AuthoritativeDoorOpenCloseCommand& command,
		TacticalActor*& soldier,
		STRUCTURE*& structure,
		INT16& actionPointCost,
		INT16& breathPointCost) noexcept
	{
		soldier = nullptr;
		structure = nullptr;
		actionPointCost = 0;
		breathPointCost = 0;
		if (!IsStructurallyValidAuthoritativeDoorOpenCloseCommand(command) ||
			is_networked || is_client || is_server ||
			!IsJa2TacticalWorldIntegrityValid() ||
			!HasNetworkPeerTacticalExecutionContext())
			return false;
		const Ja2TacticalTurnIdentity identity =
			GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!identity || identity.worldGeneration !=
				command.expectedWorldGeneration ||
			identity.serial != command.expectedTurnSerial)
			return false;

		TacticalActor* const resolvedSoldier =
			ResolveLiveCommandActor(command.soldier);
		if (!resolvedSoldier ||
			(CaptureJa2TacticalInterruptProjection().phase ==
				Ja2TacticalInterruptPhase::Active &&
			 !IsJa2TacticalInterruptActorEligible(command.soldier)) ||
			!IsAuthoritativeDoorActorEligible(*resolvedSoldier) ||
			resolvedSoldier->position().gridNo() != command.expectedActorGrid ||
			resolvedSoldier->position().level() != command.expectedActorLevel ||
			resolvedSoldier->animationPlayback().state() !=
				command.expectedAnimationState ||
			CaptureWorldObjectActorStateFingerprint(*resolvedSoldier) !=
				command.expectedActorStateFingerprint)
			return false;

		STRUCTURE* const resolvedStructure =
			ResolveLiveWorldObject(command.object);
		const bool container = IsWorkingContainer(resolvedStructure) != FALSE;
		const bool wallSwitch = IsWorkingSwitch(resolvedStructure) != FALSE;
		if (!resolvedStructure ||
			FindBaseStructure(resolvedStructure) != resolvedStructure ||
			resolvedStructure->sGridNo != command.object.grid ||
			(resolvedStructure->fFlags & STRUCTURE_BASE_TILE) == 0 ||
			(!container && !wallSwitch && (resolvedStructure->fFlags & STRUCTURE_ANYDOOR) == 0) ||
			(!wallSwitch && (resolvedStructure->fFlags & STRUCTURE_SWITCH) != 0) ||
			resolvedStructure->sCubeOffset != STRUCTURE_ON_GROUND ||
			!resolvedStructure->pDBStructureRef ||
			!resolvedStructure->pDBStructureRef->pDBStructure ||
			resolvedStructure->pDBStructureRef->pDBStructure->bPartnerDelta ==
				NO_PARTNER_STRUCTURE ||
			!FindLevelNodeBasedOnStructure(
				command.object.grid, resolvedStructure) ||
			(FindLevelNodeBasedOnStructure(
				command.object.grid, resolvedStructure)->uiFlags &
				LEVELNODE_ANIMATION) != 0 ||
			!IsWorldObjectOperationCurrent(
				*resolvedStructure, command.operation) ||
			CaptureWorldObjectFingerprint(*resolvedStructure) !=
				command.expectedObjectFingerprint)
			return false;
		// Only a door has a door status. Stock springs a trap only while the lock is
		// locked, so an unlocked door or crate opens like any other.
		if (const DOOR_STATUS* status = container || wallSwitch ? nullptr :
			GetDoorStatus(command.object.grid))
		{
			const bool open =
				(resolvedStructure->fFlags & STRUCTURE_OPEN) != 0;
			if ((status->ubFlags & (DOOR_BUSY | DOOR_HAS_TIN_CAN)) != 0 ||
				((status->ubFlags & DOOR_OPEN) != 0) != open)
				return false;
		}
		if (const DOOR* door =
			FindDoorInfoAtGridNo(command.object.grid))
		{
			if (door->fLocked) return false;
		}
		if (container || wallSwitch ? !IsContainerVisibleToPlayerTeam(*resolvedStructure) :
			!IsJa2TacticalDoorVisibleToPlayerTeam(command.object.grid))
			return false;
		// Stock takes what shows in an open container; only an empty one closes.
		if (container && command.operation == TacticalWorldObjectOperation::Close &&
			CaptureCoopContainerContents(command.object.grid) != TacticalContainerContents::None)
			return false;
		UINT8 direction = 0;
		if (FindAdjacentGridEx(
				resolvedSoldier, command.object.grid, &direction,
				nullptr, FALSE, TRUE) !=
				resolvedSoldier->position().gridNo() ||
			direction != command.direction)
			return false;

		const INT16 currentActionPointCost =
			GetAPsToOpenDoor(resolvedSoldier);
		const INT16 currentBreathPointCost =
			APBPConstants[BP_OPEN_DOOR];
		if (currentActionPointCost != command.expectedActionPointCost ||
			currentBreathPointCost != command.expectedBreathPointCost ||
			!EnoughPoints(resolvedSoldier, currentActionPointCost,
				currentBreathPointCost, FALSE))
			return false;

		soldier = resolvedSoldier;
		structure = resolvedStructure;
		actionPointCost = currentActionPointCost;
		breathPointCost = currentBreathPointCost;
		return true;
	}

	// Stock sets a mortar up on the tile in front of the merc, toward the target
	// (HandleItem, ITEM_HANDLE_NOROOM).
	bool RoomForMortar(TacticalActor& soldier, INT32 targetGrid) noexcept
	{
		if (!ItemIsMortar(soldier.inventory()[HANDPOS].usItem)) return true;
		const UINT8 direction = static_cast<UINT8>(GetDirectionFromGridNo(targetGrid, &soldier));
		const INT32 inFront = NewGridNo(soldier.position().gridNo(), static_cast<UINT16>(DirectionInc(direction)));
		return OKFallDirection(&soldier, inFront, soldier.position().level(), direction,
			soldier.animationPlayback().state()) != FALSE;
	}

	// A stock throw of an exact idle co-op merc's hand grenade or thrown item.
	TacticalActor* ResolveAuthoritativeThrow(const AuthoritativeThrowCommand& command,
		DedicatedCoopThrowRefusal* refusal = nullptr) noexcept
	{
		const auto refuse = [refusal](DedicatedCoopThrowRefusal why) -> TacticalActor* {
			if (refusal) *refusal = why;
			return nullptr;
		};
		(void)refuse(DedicatedCoopThrowRefusal::NotNow);
		if (!IsStructurallyValidAuthoritativeThrowCommand(command) || is_networked || is_client || is_server ||
			!IsJa2TacticalWorldLoaded() || TileIsOutOfBounds(command.targetGrid))
			return nullptr;
		const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!identity || identity.worldGeneration != command.expectedWorldGeneration ||
			identity.serial != command.expectedTurnSerial)
			return nullptr;
		if (IsJa2TacticalTurnBasedCombat() &&
			(GetJa2TacticalCurrentTeam() != gbPlayerNum || GetJa2PendingTacticalCombatActions() != 0 ||
			 CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::Resolving))
			return nullptr;
		TacticalActor* const soldier = ResolveCoopAuthorizedLegacyCommandActor(command.soldier, command.source, command.authority);
		if (!soldier || OK_CONTROLLABLE_MERC(soldier) == FALSE || soldier->roster().team() != gbPlayerNum ||
			(CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::Active &&
			 !IsJa2TacticalInterruptActorEligible(command.soldier)) ||
			!CanAttackFromPose(*soldier) ||
			!FireSequenceIdle(*soldier) || soldier->fireControl().reloading() ||
			soldier->position().gridNo() == command.targetGrid)
			return nullptr;
		const OBJECTTYPE& hand = soldier->inventory()[HANDPOS];
		const UINT16 animation = soldier->animationPlayback().state();
		if (!hand.exists() || hand.usItem != command.expectedHandItem || command.expectedHandItem >= MAXITEMS ||
			HandItemWorks(soldier, HANDPOS) == FALSE ||
			animation >= NUMANIMATIONSTATES || (gAnimControl[animation].uiFlags & ANIM_FIRE) != 0)
			return nullptr;
		// A tossed grenade or thrown item, or a trajectory launcher (grenade
		// launcher, mortar) with a launchable loaded: the stock HandleItem
		// branch for all three, at a tile.
		const INVTYPE& item = Item[command.expectedHandItem];
		const bool tossed = (item.usItemClass == IC_GRENADE || item.usItemClass == IC_THROWN) && item.ubCursor == TOSSCURS;
		const bool launched = item.usItemClass == IC_LAUNCHER && item.ubCursor == TRAJECTORYCURS &&
			EnoughAmmo(soldier, FALSE, HANDPOS) != FALSE;
		if (!tossed && !launched)
			return nullptr;
		// Stock looks for the mortar's room before it counts the points.
		if (!RoomForMortar(*soldier, command.targetGrid)) return refuse(DedicatedCoopThrowRefusal::NoRoom);
		const INT16 actionPointCost = MinAPsToAttack(soldier, command.targetGrid, TRUE, 0, 0);
		if (actionPointCost < 0) return nullptr;
		if (EnoughPoints(soldier, actionPointCost, 0, FALSE) == FALSE)
			return refuse(DedicatedCoopThrowRefusal::TooFewPoints);
		return soldier;
	}

	// Stock's magazine put onto a gun (PlaceObject): of the gun's calibre, or of
	// the weapon under its barrel while that is the one in use. A box of ammunition
	// fills magazines instead. The weapon it loads, or null.
	OBJECTTYPE* WeaponLoadedWith(TacticalActor& soldier, const OBJECTTYPE& ammunition, OBJECTTYPE& gun) noexcept
	{
		if (Item[ammunition.usItem].usItemClass != IC_AMMO || Item[gun.usItem].usItemClass != IC_GUN ||
			gun.ubNumberOfObjects != 1) return nullptr;
		OBJECTTYPE* const used = TacticalActorEquipment::usedWeapon(soldier, &gun);
		const auto& magazine = Magazine[Item[ammunition.usItem].ubClassIndex];
		return used && used->exists() && magazine.ubMagType < AMMO_BOX &&
			Weapon[used->usItem].ubCalibre == magazine.ubCalibre ? used : nullptr;
	}

	INT16 AttachItemCost(TacticalActor& soldier, OBJECTTYPE& source, OBJECTTYPE& target) noexcept
	{
		OBJECTTYPE* const loaded = WeaponLoadedWith(soldier, source, target);
		if (!loaded) return AttachmentAPCost(source.usItem, &target, &soldier);
		return IsJa2TacticalTurnBasedCombat() ? GetAPsToReloadGunWithAmmo(&soldier, loaded, &source) : 0;
	}

	// The stock attach of one ordinary inventory object onto another, for an
	// exact idle co-op merc, as the item description box does it, or a magazine
	// put onto a gun it fits.
	TacticalActor* ResolveAuthoritativeAttachItem(const AuthoritativeAttachItemCommand& command) noexcept
	{
		if (!IsStructurallyValidAuthoritativeAttachItemCommand(command) || is_networked || is_client || is_server ||
			!IsJa2TacticalWorldLoaded() || !IsJa2TacticalWorldIntegrityValid())
			return nullptr;
		const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!identity || identity.worldGeneration != command.expectedWorldGeneration ||
			identity.serial != command.expectedTurnSerial)
			return nullptr;
		if (IsJa2TacticalTurnBasedCombat() &&
			(GetJa2TacticalCurrentTeam() != gbPlayerNum || GetJa2PendingTacticalCombatActions() != 0 ||
			 CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::Resolving))
			return nullptr;
		TacticalActor* const soldier = ResolveCoopAuthorizedLegacyCommandActor(command.soldier, command.source, command.authority);
		if (!soldier || OK_CONTROLLABLE_MERC(soldier) == FALSE || soldier->roster().team() != gbPlayerNum ||
			soldier->inventory().size() != NUM_INV_SLOTS ||
			(CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::Active &&
			 !IsJa2TacticalInterruptActorEligible(command.soldier)) ||
			!InventorySwapPoseReady(*soldier))
			return nullptr;
		OBJECTTYPE& source = soldier->inventory()[command.sourceSlot];
		OBJECTTYPE& target = soldier->inventory()[command.targetSlot];
		if (!source.exists() || !target.exists() ||
			CaptureOrdinaryInventoryObject(source) != command.sourceStateFingerprint ||
			CaptureOrdinaryInventoryObject(target) != command.targetStateFingerprint ||
			// A pouch on a vest gives it pockets, which co-op does not hand out.
			Item[target.usItem].usItemClass == IC_LBEGEAR ||
			(command.object != AnyStackObject && command.object >= source.ubNumberOfObjects) ||
			(!WeaponLoadedWith(*soldier, source, target) && ValidAttachment(source.usItem, &target) == FALSE))
			return nullptr;
		const INT16 cost = AttachItemCost(*soldier, source, target);
		if (cost != command.expectedActionPointCost || EnoughPoints(soldier, cost, 0, FALSE) == FALSE) return nullptr;
		return soldier;
	}

	// The exact settled merc of an order about things that lie or are carried:
	// the gates of the pickup and the drop.
	template <typename Command>
	TacticalActor* ResolveItemMerc(const Command& command, TacticalEntityId who) noexcept
	{
		if (is_networked || is_client || is_server || !IsJa2TacticalWorldIntegrityValid() ||
			!HasNetworkPeerTacticalExecutionContext() || gpItemPointer != nullptr) return nullptr;
		const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!identity || identity.worldGeneration != command.expectedWorldGeneration ||
			identity.serial != command.expectedTurnSerial ||
			(IsJa2TacticalTurnBasedCombat() && (GetJa2TacticalCurrentTeam() != gbPlayerNum ||
				GetJa2PendingTacticalCombatActions() != 0 ||
				CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::Resolving))) return nullptr;
		TacticalActor* const live = ResolveCoopAuthorizedLegacyCommandActor(who, command.source, command.authority);
		const TacticalActor* const merc = live;
		if (!live || live->roster().team() != gbPlayerNum || live->identity().bodyType() > REGFEMALE ||
			(live->identity().profile() != NO_PROFILE && live->identity().profile() >= NUM_PROFILES) || AM_AN_EPC(merc) ||
			live->vitals().health() < CONSCIOUSNESS || live->inventory().size() != NUM_INV_SLOTS ||
			!FirstAidPoseReady(*live) || live->movement().waitAction() ||
			live->animationPlayback().surface() >= NUMANIMATIONSURFACETYPES ||
			!gAnimSurfaceDatabase[live->animationPlayback().surface()].hVideoObject ||
			IsUnsettledFireReadyPose(live->animationPlayback().state()) ||
			TileIsOutOfBounds(live->position().gridNo()) ||
			live->pathing().desiredDirection() != live->position().direction()) return nullptr;
		return live;
	}

	// One exact object of a stack comes to its front, where stock's functions look
	// first. The order within a stack means nothing else.
	bool BringToFront(OBJECTTYPE& stack, std::uint8_t object)
	{
		if (object == AnyStackObject) return true;
		if (!stack.exists() || object >= stack.ubNumberOfObjects || stack.objectStack.size() != stack.ubNumberOfObjects)
			return false;
		stack.objectStack.splice(stack.objectStack.begin(), stack.objectStack,
			std::next(stack.objectStack.begin(), object));
		return true;
	}

	// Takes that many objects off the front of a stack, as stock's cursor does.
	void LiftFromStack(OBJECTTYPE& stack, std::uint8_t count, OBJECTTYPE& held)
	{
		const UINT8 before = stack.ubNumberOfObjects;
		if (count >= before) std::swap(stack, held);
		else (void)stack.MoveThisObjectTo(held, count, nullptr, STACK_SIZE_LIMIT, MAX_OBJECTS_PER_SLOT);
		if (held.ubNumberOfObjects != count || (stack.exists() ? stack.ubNumberOfObjects : 0) + count != before)
			throw std::runtime_error("a stack was not parted");
	}

	// A copy of what that would take, for stock's questions about it.
	OBJECTTYPE PartOfStack(const OBJECTTYPE& stack, std::uint8_t count, std::uint8_t object)
	{
		OBJECTTYPE rest(stack), part;
		(void)BringToFront(rest, object);
		LiftFromStack(rest, count, part);
		return part;
	}

	// What found no place goes back to its slot, else wherever the merc has room,
	// else to the ground, as when stock's cursor is emptied.
	void PutBack(TacticalActor& merc, std::uint8_t slot, OBJECTTYPE& rest)
	{
		if (!rest.exists()) return;
		OBJECTTYPE& stack = merc.inventory()[slot];
		if (!stack.exists()) std::swap(stack, rest);
		else if (stack.usItem == rest.usItem && Item[rest.usItem].usItemClass != IC_MONEY)
			(void)stack.AddObjectsToStack(rest, ALL_OBJECTS, nullptr, STACK_SIZE_LIMIT, MAX_OBJECTS_PER_SLOT);
		if (rest.exists() && !AutoPlaceObjectAnywhere(&merc, &rest, FALSE) && !AutoPlaceObjectToWorld(&merc, &rest, TRUE))
			throw std::runtime_error("an object found no place");
	}

	bool FaceItemsGoTogether(UINT16 first, UINT16 second) noexcept
	{
		// Stock's CompatibleFaceItem walks a table to its end mark: it must have one.
		for (std::size_t index = 1; index <= MAXITEMS; ++index)
			if (CompatibleFaceItems[index][0] == 0) return CompatibleFaceItem(first, second) != FALSE;
		return false;
	}

	// How many of `held` stock's PlaceObject puts into this slot: into an empty
	// one, or onto the same item. `cleared`: what lies there makes room first.
	std::uint8_t RoomInSlot(TacticalActor& merc, std::uint8_t slot, OBJECTTYPE& held, bool cleared)
	{
		const OBJECTTYPE& there = merc.inventory()[slot];
		if (IsWornGearSlot(slot) || !InventorySwapSlotAccessible(merc, slot, held)) return 0;
		const UINT32 itemClass = Item[held.usItem].usItemClass;
		if (there.exists() && !cleared)
		{
			if (there.usItem != held.usItem || CaptureOrdinaryInventoryObject(there) == 0 ||
				there[0]->data.bTrap > 0 || held[0]->data.bTrap > 0) return 0;
			// Stock adds the amounts up. Its sums are 32 bits wide, with the condition.
			if (itemClass == IC_MONEY)
				return std::uint64_t{there[0]->data.money.uiMoneyAmount} + held[0]->data.money.uiMoneyAmount <=
					static_cast<std::uint64_t>((std::numeric_limits<INT32>::max)() / 100) ? 1 : 0;
			if (itemClass == IC_KEY && there[0]->data.key.ubKeyID != held[0]->data.key.ubKeyID) return 0;
			const UINT8 most = ItemSlotLimit(&held, slot, &merc);
			return most > there.ubNumberOfObjects ? static_cast<std::uint8_t>(most - there.ubNumberOfObjects) : 0;
		}
		if ((slot == HELMETPOS || slot == VESTPOS || slot == LEGPOS) &&
			(itemClass != IC_ARMOUR || Item[held.usItem].ubClassIndex >= MAXITEMS ||
			 Armour[Item[held.usItem].ubClassIndex].uiIndex != Item[held.usItem].ubClassIndex)) return 0;
		// HandleNailsVestFetish: only leather goes on.
		if (slot == VESTPOS && merc.identity().profile() == 34 && !ItemIsLeatherJacket(held.usItem)) return 0;
		if (IsInventoryFaceSlot(slot))
		{
			const OBJECTTYPE& other = merc.inventory()[slot == HEAD1POS ? HEAD2POS : HEAD1POS];
			if (itemClass != IC_FACE || !TacticalActorLighting::canRefreshEquipmentPersonalLight(merc) ||
				(other.exists() && !FaceItemsGoTogether(held.usItem, other.usItem))) return 0;
		}
		if ((slot == HANDPOS && ItemIsTwoHanded(held.usItem) && merc.inventory()[SECONDHANDPOS].exists()) ||
			(slot == SECONDHANDPOS && merc.inventory()[HANDPOS].exists() &&
			 ItemIsTwoHanded(merc.inventory()[HANDPOS].usItem))) return 0;
		return CanItemFitInPosition(&merc, &held, slot, FALSE) ? ItemSlotLimit(&held, slot, &merc, FALSE) : 0;
	}

	// The first free pocket for an object the player's cursor would hold, a hand
	// last; 255: none.
	std::uint8_t FreePlaceFor(TacticalActor& merc, OBJECTTYPE& object, std::uint8_t busy, std::uint8_t alsoBusy, bool hands)
	{
		const auto place = [&](int first, int last) {
			for (int slot = first; slot <= last; ++slot)
				if (slot != busy && slot != alsoBusy && IsCanonicalEmptyInventoryObject(merc.inventory()[slot]) &&
					RoomInSlot(merc, static_cast<std::uint8_t>(slot), object, false) >= object.ubNumberOfObjects)
					return static_cast<std::uint8_t>(slot);
			return std::uint8_t{255};
		};
		std::uint8_t slot = place(SMALLPOCK1POS, NUM_INV_SLOTS - 1);
		if (slot == 255) slot = place(BIGPOCK1POS, SMALLPOCK1POS - 1);
		if (slot == 255 && hands) slot = place(SECONDHANDPOS, SECONDHANDPOS);
		if (slot == 255 && hands) slot = place(HANDPOS, HANDPOS);
		return slot;
	}

	// Whether stock's AutoPlaceObject has a place for at least one of these. A vest
	// or a pack may be put on, which only stock's own placement can tell.
	bool HasRoomFor(TacticalActor& merc, OBJECTTYPE& object)
	{
		const UINT32 itemClass = Item[object.usItem].usItemClass;
		if (itemClass == IC_LBEGEAR) return true;
		for (int slot = HELMETPOS; slot < NUM_INV_SLOTS; ++slot)
		{
			if (IsWornGearSlot(static_cast<std::uint8_t>(slot)) || (!UsingNewInventorySystem() && !oldInv[slot])) continue;
			const OBJECTTYPE& there = merc.inventory()[slot];
			// Money has a limit of two everywhere, and stock then adds the amounts up.
			if (there.exists() ? there.usItem == object.usItem &&
					ItemSlotLimit(&object, static_cast<INT16>(slot), &merc) > there.ubNumberOfObjects
				: CanItemFitInPosition(&merc, &object, static_cast<INT8>(slot), FALSE) != FALSE) return true;
		}
		return false;
	}

	// The points stock's inventory asks for these moves, where it asks for any.
	std::int64_t HeldItemCost(TacticalActor& merc, OBJECTTYPE& held, std::uint8_t from, std::uint8_t to)
	{
		if (!UsingInventoryCostsAPSystem() || !held.exists()) return 0;
		const std::int64_t modifier = 100 + TacticalActorModifiers::backgroundValue(merc, BG_INVENTORY);
		return modifier < 0 ? 0 : std::int64_t{GetInvMovementCost(&held, from, to)} * modifier / 100;
	}

	struct StackMovePlan
	{
		TacticalActor* giver = nullptr;
		TacticalActor* taker = nullptr;
		std::uint8_t moved = 0;
		std::int16_t cost = 0;
	};

	// Stock's item cursor over a slot, a teammate or the ground: how many of the
	// held objects go there, and what it costs. The command's own cost is compared
	// by the caller, which may still be preparing it.
	DedicatedCoopItemAnswer PlanStackMove(const AuthoritativeMoveStackCommand& command, StackMovePlan& plan)
	{
		using Answer = DedicatedCoopItemAnswer;
		plan = StackMovePlan{};
		if (!IsStructurallyValidAuthoritativeMoveStackCommand(command)) return Answer::NotNow;
		const bool own = command.target == command.soldier;
		const bool ground = command.destinationSlot == AuthoritativeStackGround;
		TacticalActor* const giver = ResolveItemMerc(command, command.soldier);
		TacticalActor* const taker = own ? giver : ResolveItemMerc(command, command.target);
		if (!giver || !taker || (own && !ground && !InventorySwapPoseReady(*giver))) return Answer::NotNow;
		const OBJECTTYPE& source = giver->inventory()[command.sourceSlot];
		if (!source.exists() || CaptureOrdinaryInventoryObject(source) != command.sourceStateFingerprint ||
			command.count > source.ubNumberOfObjects ||
			(command.object != AnyStackObject && command.object >= source.ubNumberOfObjects)) return Answer::NotNow;
		if (IsWornGearSlot(command.sourceSlot))
		{
			// What is worn joins no stack: another piece of its kind changes places with
			// it, which is the order for whole slots.
			if (!own || command.destinationSlot >= NUM_INV_SLOTS) return Answer::NotNow;
			const OBJECTTYPE& other = giver->inventory()[command.destinationSlot];
			return other.exists() && other.usItem == source.usItem && other.ubNumberOfObjects == 1 &&
				source.ubNumberOfObjects == 1 &&
				CaptureOrdinaryInventoryObject(other) == command.destinationStateFingerprint ? Answer::Exchange : Answer::NotNow;
		}
		if (!SlotCanBeEmptied(*giver, command.sourceSlot)) return Answer::NotNow;
		OBJECTTYPE held(PartOfStack(source, command.count, command.object));
		plan.giver = giver;
		plan.taker = taker;
		plan.moved = command.count;
		if (ground)
		{
			const UINT16 cost = GetBasicAPsToPickupItem(giver);
			if (AdjustGridNoForItemPlacement(giver, giver->position().gridNo()) != giver->position().gridNo() ||
				!StockGroundDropReady(*giver, source) || cost == 0 || cost > INT16_MAX) return Answer::NotNow;
			plan.cost = static_cast<std::int16_t>(cost);
			return (IsJa2TacticalTurnBasedCombat() && giver->actionPoints().current() < cost) ||
				!EnoughPoints(giver, plan.cost, 0, FALSE) ? Answer::TooFewPoints : Answer::Ready;
		}
		if (!own)
		{
			const INT32 from = giver->position().gridNo(), to = taker->position().gridNo();
			const INT8 level = giver->position().level();
			const bool freePlace = command.destinationSlot == AuthoritativeStackFreePlace;
			// Stock looks from the teammate for a pass, and from the giver across the panel.
			if (taker->position().level() != level || PythSpacesAway(from, to) > PASSING_ITEM_DISTANCE_OKLIFE ||
				!SoldierTo3DLocationLineOfSightTest(freePlace ? taker : giver, freePlace ? from : to, level, 3, TRUE,
					CALC_FROM_ALL_DIRS)) return Answer::NotNow;
			if (freePlace)
			{
				if (CaptureAutoPlaceInventoryState(*taker) != command.destinationStateFingerprint) return Answer::NotNow;
				if (!HasRoomFor(*taker, held)) return Answer::NoRoom;
			}
			else
			{
				if (!IsSupportedInventoryTransferSlot(command.sourceSlot) ||
					!IsSupportedInventoryTransferSlot(command.destinationSlot) ||
					CaptureOrdinaryInventoryObject(taker->inventory()[command.destinationSlot]) !=
						command.destinationStateFingerprint) return Answer::NotNow;
				plan.moved = (std::min)(command.count, RoomInSlot(*taker, command.destinationSlot, held, false));
				if (plan.moved == 0) return Answer::NoRoom;
			}
			plan.cost = freePlace ? 3 : 2;
			return EnoughPoints(giver, 3, 0, FALSE) && EnoughPoints(taker, 3, 0, FALSE) ? Answer::Ready : Answer::TooFewPoints;
		}
		const OBJECTTYPE& there = giver->inventory()[command.destinationSlot];
		if (CaptureOrdinaryInventoryObject(there) != command.destinationStateFingerprint) return Answer::NotNow;
		const bool displaces = there.exists() && there.usItem != source.usItem;
		std::int64_t cost = HeldItemCost(*giver, held, command.sourceSlot, command.destinationSlot);
		if (displaces)
		{
			// Stock's cursor takes what lay there. The server has none: it needs a place.
			if (command.displacedSlot == NoDisplacedSlot) return Answer::NoRoom;
			OBJECTTYPE away(there);
			if (IsWornGearSlot(command.destinationSlot) || !SlotCanBeEmptied(*giver, command.destinationSlot))
				return Answer::NotNow;
			if (command.displacedSlot == command.sourceSlot || command.displacedSlot < BIGPOCK1POS ||
				!IsCanonicalEmptyInventoryObject(giver->inventory()[command.displacedSlot]) ||
				RoomInSlot(*giver, command.displacedSlot, away, false) < away.ubNumberOfObjects) return Answer::NoRoom;
			cost += HeldItemCost(*giver, away, command.destinationSlot, command.displacedSlot);
		}
		else if (command.displacedSlot != NoDisplacedSlot) return Answer::NotNow;
		plan.moved = (std::min)(command.count, RoomInSlot(*giver, command.destinationSlot, held, displaces));
		if (plan.moved == 0)
			return !displaces && there.exists() && source.ubNumberOfObjects == 1 && there.ubNumberOfObjects == 1 &&
				ItemSlotLimit(&held, command.destinationSlot, giver) == 1 ? Answer::Exchange : Answer::NoRoom;
		if (cost < 0 || cost > INT16_MAX) return Answer::NotNow;
		plan.cost = static_cast<std::int16_t>(cost);
		return giver->actionPoints().current() < cost ? Answer::TooFewPoints : Answer::Ready;
	}

	// The things on one tile this merc could take from where they stand, in the
	// order of stock's list: from the top of the furniture, else from the ground.
	struct CoopPile
	{
		std::array<TacticalWorldItemId, 64> items{};
		std::size_t count = 0;
		std::uint64_t fingerprint = 0;
	};

	bool CaptureCoopPile(TacticalActor& merc, INT32 grid, CoopPile& pile) noexcept
	{
		pile = CoopPile{};
		ITEM_POOL* head = nullptr;
		if (!CoopGroundProjectionActorReady(merc) || TileIsOutOfBounds(grid) ||
			static_cast<UINT32>(grid) >= GetWorldTileMapSize() ||
			!GetItemPool(grid, &head, static_cast<UINT8>(merc.position().level()))) return false;
		const std::size_t most = (std::min)(static_cast<std::size_t>(guiNumWorldItems), gWorldItems.size());
		const INT8 top = GetLargestZLevelOfItemPool(head);
		std::uint64_t fingerprint = 1469598103934665603ull;
		for (const INT8 height : {top, INT8(0)})
		{
			if (pile.count != 0) break;
			std::size_t visited = 0;
			for (ITEM_POOL* pool = head; pool && pile.count < pile.items.size(); pool = pool->pNext)
			{
				if (++visited > most || pool->iItemIndex < 0) return false;
				if (pool->bRenderZHeightAboveLevel != height) continue;
				const TacticalWorldItemId id = GetJa2TacticalWorldItemDirectory().identity(
					static_cast<std::uint32_t>(pool->iItemIndex));
				WORLDITEM* item = nullptr;
				std::uint64_t objectState = 0, poolState = 0;
				if (!CaptureGroundPickupPool(merc, id, item, objectState, poolState)) continue;
				MixTraversalState(fingerprint, id.slot);
				MixTraversalState(fingerprint, id.incarnation);
				MixTraversalState(fingerprint, objectState);
				MixTraversalState(fingerprint, poolState);
				pile.items[pile.count++] = id;
			}
		}
		pile.fingerprint = fingerprint != 0 ? fingerprint : 1;
		return pile.count != 0;
	}

	constexpr bool PileEntryChosen(std::uint64_t chosen, std::size_t entry) noexcept
	{ return entry < 64 && ((chosen >> entry) & 1u) != 0; }

	// Stock's pickup list (Interface Items.cpp, InitItemPickupMenu) with these
	// entries chosen: the gates of a single pickup, for all of them together.
	DedicatedCoopItemAnswer PlanPilePickup(const AuthoritativePickupPileCommand& command,
		TacticalActor*& merc, CoopPile& pile)
	{
		using Answer = DedicatedCoopItemAnswer;
		merc = nullptr;
		if (!IsStructurallyValidAuthoritativePickupPileCommand(command)) return Answer::NotNow;
		TacticalActor* const live = ResolveItemMerc(command, command.soldier);
		if (!live || live->position().level() != command.level || !CaptureCoopPile(*live, command.grid, pile) ||
			pile.fingerprint != command.pileStateFingerprint ||
			(pile.count < 64 && (command.chosen >> pile.count) != 0) ||
			CaptureAutoPlaceInventoryState(*live) != command.inventoryStateFingerprint) return Answer::NotNow;
		bool room = false;
		for (std::size_t entry = 0; entry < pile.count; ++entry)
		{
			if (!PileEntryChosen(command.chosen, entry)) continue;
			WORLDITEM* const item = ResolveJa2TacticalWorldItem(pile.items[entry]);
			// What belongs to somebody waits while the owner's reaction cannot.
			if (!item || (BelongsToSomebody(*item) && !OwnerReactionCanWait())) return Answer::NotNow;
			if (!room) room = HasRoomFor(*live, item->object);
		}
		UINT16 cost = 0;
		if (!PickupFromHere(*live, command.grid, cost) || cost == 0 || cost > INT16_MAX ||
			cost != command.expectedActionPointCost) return Answer::NotNow;
		if ((IsJa2TacticalTurnBasedCombat() && live->actionPoints().current() < cost) ||
			!EnoughPoints(live, static_cast<INT16>(cost), 0, FALSE)) return Answer::TooFewPoints;
		if (!room) return Answer::NoRoom;
		merc = live;
		return Answer::Ready;
	}

	// The attachment an order names, on an object whose attachments come off: no
	// pouch of a vest, which holds things, and no detonator of a set bomb.
	OBJECTTYPE* DetachableAttachment(OBJECTTYPE& object, std::uint8_t number, std::uint8_t attachment, UINT16 item) noexcept
	{
		if (!object.exists() || number >= object.ubNumberOfObjects || Item[object.usItem].usItemClass == IC_LBEGEAR)
			return nullptr;
		StackedObjectData& one = *object[number];
		if (attachment >= one.attachments.size() || (Item[object.usItem].usItemClass == IC_BOMB &&
			(one.data.misc.bDetonatorType == BOMB_TIMED || one.data.misc.bDetonatorType == BOMB_REMOTE))) return nullptr;
		OBJECTTYPE& found = *std::next(one.attachments.begin(), attachment);
		return found.exists() && found.usItem == item && !Item[found.usItem].inseparable &&
			CaptureOrdinaryInventoryObject(found) != 0 ? &found : nullptr;
	}

	// Stock's click on an attachment in the item description box.
	DedicatedCoopItemAnswer PlanDetach(const AuthoritativeDetachItemCommand& command, TacticalActor*& merc)
	{
		using Answer = DedicatedCoopItemAnswer;
		merc = nullptr;
		if (!IsStructurallyValidAuthoritativeDetachItemCommand(command)) return Answer::NotNow;
		TacticalActor* const live = ResolveItemMerc(command, command.soldier);
		// It goes into a pocket or a hand, never straight onto the merc's body.
		if (!live || !InventorySwapPoseReady(*live) || (command.destinationSlot < BIGPOCK1POS &&
			command.destinationSlot != HANDPOS && command.destinationSlot != SECONDHANDPOS)) return Answer::NotNow;
		OBJECTTYPE& object = live->inventory()[command.slot];
		if (CaptureOrdinaryInventoryObject(object) != command.objectStateFingerprint ||
			!InventorySwapSlotAccessible(*live, command.slot, object)) return Answer::NotNow;
		OBJECTTYPE* const attachment = DetachableAttachment(object, command.object, command.attachment, command.item);
		if (!attachment || AttachmentAPCost(attachment->usItem, &object, live) != command.expectedActionPointCost)
			return Answer::NotNow;
		// Stock asks for the points and does not take them.
		if (!EnoughPoints(live, command.expectedActionPointCost, 0, FALSE)) return Answer::TooFewPoints;
		OBJECTTYPE off(*attachment);
		if (!IsCanonicalEmptyInventoryObject(live->inventory()[command.destinationSlot]) ||
			RoomInSlot(*live, command.destinationSlot, off, false) < off.ubNumberOfObjects) return Answer::NoRoom;
		merc = live;
		return Answer::Ready;
	}

	// A click in stock's item description box or on the key ring: the merc's own gates
	// here, what the box does with the things in ItemBoxActions. `cost` is what it takes
	// now; the caller compares it with what the command says.
	DedicatedCoopItemAnswer PlanItemBox(const AuthoritativeItemBoxCommand& command, TacticalActor*& merc, INT16& cost)
	{
		using Answer = DedicatedCoopItemAnswer;
		merc = nullptr;
		cost = 0;
		if (!IsStructurallyValidItemBoxOrder(command.order)) return Answer::NotNow;
		TacticalActor* const live = ResolveItemMerc(command, command.soldier);
		const std::uint8_t slot = command.order.slot, held = command.order.heldSlot;
		if (!live || !InventorySwapPoseReady(*live) ||
			CaptureItemBoxCarriedState(*live) != command.carriedStateFingerprint ||
			(slot != NoItemBoxSlot && (!IsSupportedInventorySwapSlot(slot) || (!IsWornGearSlot(slot) &&
				!InventorySwapSlotAccessible(*live, slot, live->inventory()[slot])))) ||
			(held != NoItemBoxSlot && (!IsSupportedInventorySwapSlot(held) || !SlotCanBeEmptied(*live, held))))
			return Answer::NotNow;
		const Answer answer = PlanItemBoxOrder(*live, command.order, true, cost);
		if (answer == Answer::Ready) merc = live;
		return answer;
	}

	// Stock's click with ammunition on the robot (HandleItemPointerClick and the
	// RELOAD_ROBOT animation's end). The points for the loading itself are the
	// robot's, as in stock. Only a caller with room for the walk hears that the
	// merc does not stand beside it yet.
	DedicatedCoopItemAnswer PlanRobotReload(const AuthoritativeReloadRobotCommand& command,
		TacticalActor*& merc, TacticalActor*& robot, MoveToGridCommand* walk = nullptr)
	{
		// GetAPsToReloadRobot: these and the way there.
		constexpr INT32 reloadPoints = 4;
		using Answer = DedicatedCoopItemAnswer;
		merc = robot = nullptr;
		if (!IsStructurallyValidAuthoritativeReloadRobotCommand(command)) return Answer::NotNow;
		TacticalActor* const live = ResolveItemMerc(command, command.soldier);
		TacticalActor* const target = ResolveLiveCommandActor(command.robot);
		if (!live || !target || !target->roster().active() || !target->roster().inSector() ||
			target->roster().team() != gbPlayerNum || (target->status().flags() & SOLDIER_ROBOT) == 0 ||
			target->vitals().health() < OKLIFE || target->inventory().size() <= HANDPOS ||
			target->position().level() != live->position().level() ||
			live->position().gridNo() != command.expectedActorGrid ||
			target->position().gridNo() != command.expectedRobotGrid) return Answer::NotNow;
		OBJECTTYPE& ammunition = live->inventory()[command.sourceSlot];
		OBJECTTYPE& gun = target->inventory()[HANDPOS];
		if (!ammunition.exists() || CaptureOrdinaryInventoryObject(ammunition) != command.sourceStateFingerprint ||
			!SlotCanBeEmptied(*live, command.sourceSlot) ||
			(command.object != AnyStackObject && command.object >= ammunition.ubNumberOfObjects) ||
			!gun.exists() || Item[gun.usItem].usItemClass != IC_GUN ||
			CaptureOrdinaryInventoryObject(gun) != command.gunStateFingerprint) return Answer::NotNow;
		// The item cursor's own test (CompatibleAmmoForGun).
		if ((Item[ammunition.usItem].usItemClass & IC_AMMO) == 0 || Item[ammunition.usItem].ubClassIndex >= MAXITEMS ||
			Weapon[gun.usItem].ubCalibre != Magazine[Item[ammunition.usItem].ubClassIndex].ubCalibre)
			return Answer::WrongAmmunition;
		// Stock takes the same tile beside the robot as for first aid beside a person.
		UINT8 direction = 0;
		INT32 stands = NOWHERE;
		INT16 way = 0;
		const INT32 actionGrid = FindFirstAidActionGrid(*live, target->position().gridNo(), direction, stands, way);
		const bool beside = actionGrid == live->position().gridNo();
		if (!beside && !walk) return Answer::NotNow;
		if (TileIsOutOfBounds(actionGrid)) return Answer::NoPath;
		// A full magazine of the same kind: nothing would go in.
		if (gun[0]->data.gun.ubGunShotsLeft >= GetMagSize(&gun) &&
			gun[0]->data.gun.ubGunAmmoType == Magazine[Item[ammunition.usItem].ubClassIndex].ubAmmoType) return Answer::NoRoom;
		const INT32 points = way + reloadPoints;
		if (points > INT16_MAX || !EnoughPoints(live, static_cast<INT16>(points), 0, FALSE) ||
			(IsJa2TacticalTurnBasedCombat() &&
			 !EnoughPoints(target, GetAPsToReloadGunWithAmmo(target, &gun, &ammunition), 0, FALSE))) return Answer::TooFewPoints;
		if (!beside)
		{
			*walk = MoveToGridCommand{command.soldier, actionGrid, static_cast<std::uint16_t>(live->movement().mode()),
				false, false, SimulationCommandSource::NetworkPeer, TacticalMoveOrigin::TeamAwareUi,
				TacticalPendingActionPolicy::Clear, TacticalCommandAuthorityPolicy::DedicatedCoop};
			return Answer::Walk;
		}
		merc = live;
		robot = target;
		return Answer::Ready;
	}

	// The merc and the game are still whole after an item order.
	bool ItemOrderSettled(TacticalEntityId who, const TacticalActor* merc) noexcept
	{
		const UINT16 surface = merc->animationPlayback().surface();
		return IsJa2TacticalWorldIntegrityValid() && ResolveJa2TacticalEntity(who) == merc &&
			surface < NUMANIMATIONSURFACETYPES && gAnimSurfaceDatabase[surface].hVideoObject;
	}

	CommandDisposition ExecuteStackMove(const AuthoritativeMoveStackCommand& value)
	{
		StackMovePlan plan;
		if (PlanStackMove(value, plan) != DedicatedCoopItemAnswer::Ready || plan.cost != value.expectedActionPointCost)
			return CommandDisposition::Discard;
		TacticalActor& giver = *plan.giver;
		TacticalActor& taker = *plan.taker;
		const bool own = value.target == value.soldier;
		try
		{
			OBJECTTYPE& source = giver.inventory()[value.sourceSlot];
			const UINT16 item = source.usItem;
			const bool money = Item[item].usItemClass == IC_MONEY;
			const UINT32 amount = money ? source[0]->data.money.uiMoneyAmount : 0;
			const OBJECTTYPE untouched(source);
			OBJECTTYPE held;
			if (!BringToFront(source, value.object)) throw std::runtime_error("the stack lost an object");
			LiftFromStack(source, plan.moved, held);
			if (value.destinationSlot == AuthoritativeStackGround)
			{
				INT32 index = -1;
				if (!AddItemToPoolAndGetIndex(giver.position().gridNo(), &held, VISIBLE,
						static_cast<UINT8>(giver.position().level()), 0, -1, giver.identity().id(), &index) ||
					index < 0 || static_cast<std::size_t>(index) >= gWorldItems.size() ||
					!gWorldItems[index].fExists || gWorldItems[index].object.usItem != item ||
					gWorldItems[index].object.ubNumberOfObjects != plan.moved ||
					!GetJa2TacticalWorldItemDirectory().identity(static_cast<UINT32>(index)).valid())
					throw std::runtime_error("part of a stack did not reach the ground");
			}
			else if (value.destinationSlot == AuthoritativeStackFreePlace)
			{
				const std::array<UINT16, 2> hands = CoopHandItems(taker);
				const std::uint64_t before = CaptureOrdinaryInventoryObject(held);
				const BOOLEAN placed = AutoPlaceObject(&taker, &held, TRUE);
				if (held.exists() && CaptureOrdinaryInventoryObject(held) == before)
				{
					source = untouched;
					if (placed || CaptureAutoPlaceInventoryState(taker) != value.destinationStateFingerprint ||
						CaptureOrdinaryInventoryObject(source) != value.sourceStateFingerprint)
						throw std::runtime_error("a pass changed the teammate but not the object");
					return CommandDisposition::Discard;
				}
				PutBack(giver, value.sourceSlot, held);
				CompleteAutoPlacedHands(taker, hands);
			}
			else
			{
				OBJECTTYPE& there = taker.inventory()[value.destinationSlot];
				const UINT16 previous = there.exists() ? there.usItem : static_cast<UINT16>(NOTHING);
				const int already = previous == item ? there.ubNumberOfObjects : 0;
				const UINT32 sum = amount + (money && previous == item ? there[0]->data.money.uiMoneyAmount : 0);
				OBJECTTYPE displaced;
				if (value.displacedSlot != NoDisplacedSlot) std::swap(there, displaced);
				if (!there.exists()) std::swap(there, held);
				else (void)there.AddObjectsToStack(held, ALL_OBJECTS, nullptr, STACK_SIZE_LIMIT, MAX_OBJECTS_PER_SLOT);
				if (displaced.exists()) std::swap(giver.inventory()[value.displacedSlot], displaced);
				if (held.exists() || displaced.exists() || there.usItem != item ||
					there.ubNumberOfObjects != (money ? 1 : already + plan.moved) ||
					(money && there[0]->data.money.uiMoneyAmount != sum) || CaptureOrdinaryInventoryObject(there) == 0)
					throw std::runtime_error("part of a stack did not reach its slot");
				if (value.destinationSlot < 14 && previous != item)
					CompleteCoopEquipmentChange(taker, value.destinationSlot, previous, item);
			}
			if (value.sourceSlot < 14 && !source.exists())
				CompleteCoopEquipmentChange(giver, value.sourceSlot, item, NOTHING);
			if (!ItemOrderSettled(value.soldier, &giver) || !ItemOrderSettled(value.target, &taker) ||
				CaptureOrdinaryInventoryObject(source) == 0)
				throw std::runtime_error("a stack move failed after mutation");
			if (value.destinationSlot == AuthoritativeStackGround) DeductPoints(&giver, plan.cost, 0);
			// As for the slot swap: no interrupts or breath for the own inventory.
			else if (own) giver.actionPoints().current() -= plan.cost;
			else
			{
				DeductPoints(&giver, plan.cost, 0, UNTRIGGERED_INTERRUPT);
				DeductPoints(&taker, plan.cost, 0, UNTRIGGERED_INTERRUPT);
			}
			return CommandDisposition::Applied;
		}
		catch (...)
		{
			MarkJa2TacticalWorldIntegrityFailure();
			throw;
		}
	}

	// Stock's OK in the pickup list (SoldierGetItemFromWorld with a selection): one
	// after the other through AutoPlaceObject, for the points of one pickup.
	CommandDisposition ExecutePilePickup(const AuthoritativePickupPileCommand& value)
	{
		TacticalActor* actor = nullptr;
		CoopPile pile;
		if (PlanPilePickup(value, actor, pile) != DedicatedCoopItemAnswer::Ready) return CommandDisposition::Discard;
		const INT16 beforeAP = actor->actionPoints().current();
		const INT16 chargedAP = IsJa2TacticalTurnBasedCombat() ? value.expectedActionPointCost : 0;
		try
		{
			const std::array<UINT16, 2> hands = CoopHandItems(*actor);
			bool changed = false, whole = false, owned = false, cool = false;
			for (std::size_t entry = 0; entry < pile.count; ++entry)
			{
				if (!PileEntryChosen(value.chosen, entry)) continue;
				const TacticalWorldItemId id = pile.items[entry];
				WORLDITEM* item = ResolveJa2TacticalWorldItem(id);
				if (!item) throw std::runtime_error("a pile lost an item");
				const bool somebodys = BelongsToSomebody(*item), nice = ItemIsCool(&item->object) != FALSE;
				// Gear the merc puts on at once may push something to the ground, which
				// can move the world's items: stock works on a copy meanwhile.
				OBJECTTYPE held(item->object);
				const std::uint64_t before = CaptureOrdinaryInventoryObject(held);
				(void)AutoPlaceObject(actor, &held, TRUE);
				item = ResolveJa2TacticalWorldItem(id);
				if (!item) throw std::runtime_error("a pile lost an item while it was taken");
				item->object = held;
				if (item->object.exists() && CaptureOrdinaryInventoryObject(item->object) == before) continue;
				changed = true;
				owned = owned || somebodys;
				cool = cool || nice;
				if (item->object.exists()) continue;
				whole = true;
				if (!RemoveItemFromPool(value.grid, static_cast<INT32>(id.slot), static_cast<UINT8>(value.level)) ||
					ResolveJa2TacticalWorldItem(id) != nullptr)
					throw std::runtime_error("an item stayed on the ground after it was taken");
			}
			if (!changed)
			{
				if (CaptureAutoPlaceInventoryState(*actor) != value.inventoryStateFingerprint)
					throw std::runtime_error("a pile changed the merc but not its items");
				return CommandDisposition::Discard;
			}
			CompleteAutoPlacedHands(*actor, hands);
			if (whole) DeductPoints(actor, value.expectedActionPointCost, 0);
			if (!ItemOrderSettled(value.soldier, actor) ||
				actor->actionPoints().current() != beforeAP - (whole ? chargedAP : 0))
				throw std::runtime_error("a pile pickup failed after mutation");
			SayWhatWasPickedUp(*actor, value.grid, cool);
			if (owned) AwaitOwnerReaction(*actor, value.grid);
			return CommandDisposition::Applied;
		}
		catch (...)
		{
			MarkJa2TacticalWorldIntegrityFailure();
			throw;
		}
	}

	CommandDisposition ExecuteDetach(const AuthoritativeDetachItemCommand& value)
	{
		TacticalActor* actor = nullptr;
		if (PlanDetach(value, actor) != DedicatedCoopItemAnswer::Ready) return CommandDisposition::Discard;
		try
		{
			const std::array<UINT16, 2> hands = CoopHandItems(*actor);
			OBJECTTYPE& object = actor->inventory()[value.slot];
			OBJECTTYPE* const attachment = DetachableAttachment(object, value.object, value.attachment, value.item);
			OBJECTTYPE off;
			// Stock may eject the magazine that no longer fits, and take along what
			// only this attachment held.
			if (!attachment || !object.RemoveAttachment(attachment, &off, value.object, actor))
				return CommandDisposition::Discard;
			if (!off.exists() || off.usItem != value.item)
				throw std::runtime_error("an attachment came off and is not there");
			OBJECTTYPE& destination = actor->inventory()[value.destinationSlot];
			if (IsCanonicalEmptyInventoryObject(destination) &&
				RoomInSlot(*actor, value.destinationSlot, off, false) >= off.ubNumberOfObjects) std::swap(destination, off);
			else if (!AutoPlaceObjectAnywhere(actor, &off, FALSE) && !AutoPlaceObjectToWorld(actor, &off, TRUE))
				throw std::runtime_error("an attachment found no place");
			CompleteAutoPlacedHands(*actor, hands);
			// A gun without its scope is aimed another way (stock's detach).
			TacticalWeaponConfigurationResult aim{};
			const bool aimedAnew = value.slot == HANDPOS && gGameExternalOptions.fScopeModes &&
				Item[object.usItem].usItemClass == IC_GUN;
			if (aimedAnew && ResolveNextTacticalScopeConfiguration(*actor, NOWHERE, aim))
				ApplyWeaponConfigurationResult(*actor, aim);
			if (!ApplyEquipmentBonusesChecked(*actor) || !ItemOrderSettled(value.soldier, actor))
				throw std::runtime_error("an attachment came off and the merc did not settle");
			if (aimedAnew) ManLooksForOtherTeams(actor);
			return CommandDisposition::Applied;
		}
		catch (...)
		{
			MarkJa2TacticalWorldIntegrityFailure();
			throw;
		}
	}

	CommandDisposition ExecuteItemBox(const AuthoritativeItemBoxCommand& value)
	{
		TacticalActor* actor = nullptr;
		INT16 cost = 0;
		if (PlanItemBox(value, actor, cost) != DedicatedCoopItemAnswer::Ready || cost != value.expectedActionPointCost)
			return CommandDisposition::Discard;
		try
		{
			const std::array<UINT16, 2> hands = CoopHandItems(*actor);
			if (!CarryOutItemBoxOrder(*actor, value.order, true)) return CommandDisposition::Discard;
			CompleteAutoPlacedHands(*actor, hands);
			// A gun without its scope is aimed another way (stock's detach).
			const OBJECTTYPE& weapon = actor->inventory()[HANDPOS];
			TacticalWeaponConfigurationResult aim{};
			const bool aimedAnew = value.order.act == ItemBoxAct::Detach && value.order.slot == HANDPOS &&
				gGameExternalOptions.fScopeModes && weapon.exists() && Item[weapon.usItem].usItemClass == IC_GUN;
			if (aimedAnew && ResolveNextTacticalScopeConfiguration(*actor, NOWHERE, aim))
				ApplyWeaponConfigurationResult(*actor, aim);
			if (!ApplyEquipmentBonusesChecked(*actor) || !ItemOrderSettled(value.soldier, actor))
				throw std::runtime_error("an item box order was done and the merc did not settle");
			if (aimedAnew) ManLooksForOtherTeams(actor);
			return CommandDisposition::Applied;
		}
		catch (...)
		{
			MarkJa2TacticalWorldIntegrityFailure();
			throw;
		}
	}

	// One exact object of a stack onto another object: only that one leaves the
	// stack, and what comes back (the old magazine) goes where there is room.
	CommandDisposition AttachOneOfStack(const AuthoritativeAttachItemCommand& value, TacticalActor& merc)
	{
		try
		{
			OBJECTTYPE& stack = merc.inventory()[value.sourceSlot];
			OBJECTTYPE& target = merc.inventory()[value.targetSlot];
			const std::array<UINT16, 2> hands = CoopHandItems(merc);
			const OBJECTTYPE untouched(stack);
			OBJECTTYPE one;
			if (!BringToFront(stack, value.object)) throw std::runtime_error("the stack lost an object");
			LiftFromStack(stack, 1, one);
			const std::uint64_t before = CaptureOrdinaryInventoryObject(one);
			OBJECTTYPE* const loaded = WeaponLoadedWith(merc, one, target);
			const bool done = loaded ? ReloadGun(&merc, loaded, &one) != FALSE
				: target.AttachObject(&merc, &one, FALSE, 0, -1) != FALSE;
			if (!done && CaptureOrdinaryInventoryObject(one) == before &&
				CaptureOrdinaryInventoryObject(target) == value.targetStateFingerprint)
			{
				stack = untouched;
				return CommandDisposition::Discard;
			}
			if (done && !loaded) DeductPoints(&merc, value.expectedActionPointCost, 0);
			PutBack(merc, value.sourceSlot, one);
			// The old magazine may have gone into an empty hand.
			CompleteAutoPlacedHands(merc, hands);
			if (!ItemOrderSettled(value.soldier, &merc)) throw std::runtime_error("one of a stack was fitted and the merc did not settle");
			return CommandDisposition::Applied;
		}
		catch (...)
		{
			MarkJa2TacticalWorldIntegrityFailure();
			throw;
		}
	}

	CommandDisposition ExecuteRobotReload(const AuthoritativeReloadRobotCommand& value)
	{
		TacticalActor* actor = nullptr;
		TacticalActor* robot = nullptr;
		if (PlanRobotReload(value, actor, robot) != DedicatedCoopItemAnswer::Ready) return CommandDisposition::Discard;
		try
		{
			OBJECTTYPE& stack = actor->inventory()[value.sourceSlot];
			const UINT16 item = stack.usItem;
			const std::array<UINT16, 2> hands = CoopHandItems(*actor);
			const OBJECTTYPE untouched(stack);
			OBJECTTYPE& gun = robot->inventory()[HANDPOS];
			const OBJECTTYPE gunBefore(gun);
			OBJECTTYPE magazine, old;
			if (!BringToFront(stack, value.object)) throw std::runtime_error("the stack lost a magazine");
			LiftFromStack(stack, 1, magazine);
			// Stock keeps an old magazine of another size and kind with the robot, in a
			// pocket no co-op player reaches, or refuses. Here the merc takes it too.
			const auto& fresh = Magazine[Item[item].ubClassIndex];
			const UINT16 inside = gun[0]->data.gun.usGunAmmoItem;
			if (gun[0]->data.gun.ubGunShotsLeft != 0 && gun[0]->data.gun.ubGunAmmoType != fresh.ubAmmoType &&
				GetMagSize(&gun) != fresh.ubMagSize && inside != NOTHING && inside < MAXITEMS &&
				(Item[inside].usItemClass & IC_AMMO) != 0 && !EmptyWeaponMagazine(&gun, &old))
				throw std::runtime_error("the robot's gun kept its magazine");
			if (!ReloadGun(robot, &gun, &magazine))
			{
				stack = untouched;
				gun = gunBefore;
				if (CaptureOrdinaryInventoryObject(stack) != value.sourceStateFingerprint ||
					CaptureOrdinaryInventoryObject(robot->inventory()[HANDPOS]) != value.gunStateFingerprint)
					throw std::runtime_error("a refused robot reload changed something");
				return CommandDisposition::Discard;
			}
			// What the magazine still holds, or the one that came out of the gun.
			PutBack(*actor, value.sourceSlot, magazine);
			PutBack(*actor, value.sourceSlot, old);
			CompleteAutoPlacedHands(*actor, hands);
			const UINT16 left = stack.exists() ? stack.usItem : static_cast<UINT16>(NOTHING);
			if (value.sourceSlot < 14 && value.sourceSlot != HANDPOS && value.sourceSlot != SECONDHANDPOS && left != item)
				CompleteCoopEquipmentChange(*actor, value.sourceSlot, item, left);
			if (!ItemOrderSettled(value.soldier, actor) || ResolveJa2TacticalEntity(value.robot) != robot)
				throw std::runtime_error("a robot reload failed after mutation");
			return CommandDisposition::Applied;
		}
		catch (...)
		{
			MarkJa2TacticalWorldIntegrityFailure();
			throw;
		}
	}

	// The stock weapon-mode cycle for an exact idle co-op merc and hand weapon.
	// The stock stealth toggle for an exact co-op merc whose flag the owner saw.
	TacticalActor* ResolveAuthoritativeStealth(const AuthoritativeStealthCommand& command) noexcept
	{
		if (!IsStructurallyValidAuthoritativeStealthCommand(command) || is_networked || is_client || is_server)
			return nullptr;
		const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!identity || identity.worldGeneration != command.expectedWorldGeneration ||
			identity.serial != command.expectedTurnSerial)
			return nullptr;
		TacticalActor* const soldier = ResolveCoopAuthorizedLegacyCommandActor(command.soldier, command.source, command.authority);
		if (!soldier || soldier->roster().team() != gbPlayerNum || OK_CONTROLLABLE_MERC(soldier) == FALSE ||
			(soldier->status().flags() & SOLDIER_VEHICLE) != 0 ||
			(soldier->movement().stealthMode() != FALSE) != command.expectedStealth)
			return nullptr;
		return soldier;
	}

	// The stock unload (the item box's ammo button) of an exact loaded gun in
	// one of an exact settled co-op merc's slots: the box's reload-AP check.
	TacticalActor* ResolveAuthoritativeUnloadGun(const AuthoritativeUnloadGunCommand& command) noexcept
	{
		if (!IsStructurallyValidAuthoritativeUnloadGunCommand(command) || is_networked || is_client || is_server ||
			!IsJa2TacticalWorldLoaded() || !IsJa2TacticalWorldIntegrityValid())
			return nullptr;
		const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!identity || identity.worldGeneration != command.expectedWorldGeneration ||
			identity.serial != command.expectedTurnSerial)
			return nullptr;
		if (IsJa2TacticalTurnBasedCombat() &&
			(GetJa2TacticalCurrentTeam() != gbPlayerNum || GetJa2PendingTacticalCombatActions() != 0 ||
			 CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::Resolving))
			return nullptr;
		TacticalActor* const soldier = ResolveCoopAuthorizedLegacyCommandActor(command.soldier, command.source, command.authority);
		if (!soldier || OK_CONTROLLABLE_MERC(soldier) == FALSE || soldier->roster().team() != gbPlayerNum ||
			soldier->inventory().size() != NUM_INV_SLOTS || !IsSupportedInventorySwapSlot(command.slot) ||
			(CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::Active &&
			 !IsJa2TacticalInterruptActorEligible(command.soldier)) ||
			soldier->fireControl().reloading() || !InventorySwapPoseReady(*soldier))
			return nullptr;
		const OBJECTTYPE& gun = soldier->inventory()[command.slot];
		if (!gun.exists() || gun.usItem >= MAXITEMS || Item[gun.usItem].usItemClass != IC_GUN ||
			gun.ubNumberOfObjects != 1 || CaptureOrdinaryInventoryObject(gun) != command.objectStateFingerprint ||
			gun[0]->data.gun.ubGunShotsLeft == 0 ||
			EnoughPoints(soldier, APBPConstants[AP_RELOAD_GUN], 0, FALSE) == FALSE)
			return nullptr;
		return soldier;
	}

	// The exact settled co-op merc of a money order, with the panel's gates.
	template <typename Command>
	TacticalActor* ResolveMoneyMerc(const Command& command) noexcept
	{
		if (is_networked || is_client || is_server || !IsJa2TacticalWorldLoaded() || !IsJa2TacticalWorldIntegrityValid())
			return nullptr;
		const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!identity || identity.worldGeneration != command.expectedWorldGeneration ||
			identity.serial != command.expectedTurnSerial)
			return nullptr;
		if (IsJa2TacticalTurnBasedCombat() &&
			(GetJa2TacticalCurrentTeam() != gbPlayerNum || GetJa2PendingTacticalCombatActions() != 0 ||
			 CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::Resolving))
			return nullptr;
		TacticalActor* const soldier = ResolveCoopAuthorizedLegacyCommandActor(command.soldier, command.source, command.authority);
		if (!soldier || OK_CONTROLLABLE_MERC(soldier) == FALSE || soldier->roster().team() != gbPlayerNum ||
			soldier->identity().profile() >= NUM_PROFILES || soldier->inventory().size() != NUM_INV_SLOTS ||
			(CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::Active &&
			 !IsJa2TacticalInterruptActorEligible(command.soldier)) ||
			!InventorySwapPoseReady(*soldier))
			return nullptr;
		return soldier;
	}

	// Stock's money button: exact money in one of an exact settled co-op merc's
	// slots, no more than the account can still hold. It costs no points.
	TacticalActor* ResolveAuthoritativeDepositMoney(const AuthoritativeDepositMoneyCommand& command) noexcept
	{
		if (!IsStructurallyValidAuthoritativeDepositMoneyCommand(command) || !IsSupportedInventorySwapSlot(command.slot))
			return nullptr;
		TacticalActor* const soldier = ResolveMoneyMerc(command);
		if (!soldier) return nullptr;
		const OBJECTTYPE& money = soldier->inventory()[command.slot];
		if (!money.exists() || money.usItem >= MAXITEMS || Item[money.usItem].usItemClass != IC_MONEY ||
			CaptureOrdinaryInventoryObject(money) != command.objectStateFingerprint)
			return nullptr;
		const std::int64_t balance = std::int64_t{LaptopSaveInfo.iCurrentBalance} + money[0]->data.money.uiMoneyAmount;
		return balance <= (std::numeric_limits<INT32>::max)() ? soldier : nullptr;
	}

	// Whether a new pile of money may go into this empty pocket or hand.
	bool MoneyFits(TacticalActor& merc, std::uint8_t slot, OBJECTTYPE& money)
	{
		return (IsSupportedAuthoritativePickupPocket(slot) || slot == HANDPOS || slot == SECONDHANDPOS) &&
			IsCanonicalEmptyInventoryObject(merc.inventory()[slot]) && InventorySwapSlotAccessible(merc, slot, money) &&
			ItemSlotLimit(&money, slot, &merc, FALSE) != 0 && CanItemFitInPosition(&merc, &money, slot, FALSE) != FALSE;
	}

	// Stock's money boxes (RemoveMoney): an amount the account can pay, or less
	// than the exact money in one of the merc's slots, into an exact empty place.
	// Stock puts it on the item cursor, which the server does not have. It costs
	// no points.
	TacticalActor* ResolveAuthoritativeTakeMoney(const AuthoritativeTakeMoneyCommand& command)
	{
		if (!IsStructurallyValidAuthoritativeTakeMoneyCommand(command)) return nullptr;
		TacticalActor* const soldier = ResolveMoneyMerc(command);
		if (!soldier) return nullptr;
		if (command.sourceSlot == AuthoritativeMoneyAccount)
		{
			if (command.amount > MAX_MONEY_PER_SLOT ||
				std::int64_t{LaptopSaveInfo.iCurrentBalance} < std::int64_t{command.amount}) return nullptr;
		}
		else
		{
			if (!IsSupportedInventorySwapSlot(command.sourceSlot)) return nullptr;
			const OBJECTTYPE& money = soldier->inventory()[command.sourceSlot];
			if (!money.exists() || money.usItem >= MAXITEMS || Item[money.usItem].usItemClass != IC_MONEY ||
				CaptureOrdinaryInventoryObject(money) != command.sourceStateFingerprint ||
				money[0]->data.money.uiMoneyAmount <= command.amount) return nullptr;
		}
		OBJECTTYPE taken;
		return CreateMoney(command.amount, &taken) && MoneyFits(*soldier, command.destinationSlot, taken) ? soldier : nullptr;
	}

	// Where stock's click on a vehicle sends a merc: the tile beside it, their own when
	// they stand there. False: no room, no way, or too few points.
	bool FindVehicleDoor(TacticalActor& soldier, TacticalActor& vehicle, INT32& grid, UINT8& direction, UINT16& mode) noexcept
	{
		mode = soldier.movement().mode();
		if (!TacticalActorMobility::isValidMovementMode(soldier, mode))
			mode = TacticalActorMobility::movementStateForStance(soldier,
				gAnimControl[soldier.animationPlayback().state()].ubEndHeight);
		direction = NORTH;
		grid = FindGridNoFromSweetSpotWithStructDataFromSoldier(&soldier, mode, 5, &direction, 0, &vehicle, TRUE);
		if (TileIsOutOfBounds(grid) || !IsValidTacticalDirection(direction)) return false;
		return grid == soldier.position().gridNo() ||
			TacticalActorRouteExecution::canBeginMoveToGrid(soldier, grid, mode, false);
	}

	// Stock's menu of seats, its click on a vehicle, and the click on the vehicle's picture
	// in the panel. A rider's pose is the seat's, so only somebody on foot must stand still.
	TacticalActor* ResolveAuthoritativeVehicle(const AuthoritativeVehicleCommand& command, TacticalActor*& vehicle) noexcept
	{
		vehicle = nullptr;
		if (!IsStructurallyValidAuthoritativeVehicleCommand(command) || is_networked || is_client || is_server ||
			!IsJa2TacticalWorldLoaded() || !IsJa2TacticalWorldIntegrityValid() || !HasNetworkPeerTacticalExecutionContext())
			return nullptr;
		const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!identity || identity.worldGeneration != command.expectedWorldGeneration ||
			identity.serial != command.expectedTurnSerial ||
			(CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::Active &&
			 !IsJa2TacticalInterruptActorEligible(command.soldier)))
			return nullptr;
		TacticalActor* const soldier = ResolveLiveCommandActor(command.soldier);
		TacticalActor* const body = ResolveLiveCommandActor(command.vehicle);
		if (!soldier || !body || OK_CONTROLLABLE_MERC(soldier) == FALSE || (soldier->status().flags() & SOLDIER_VEHICLE) != 0 ||
			(body->status().flags() & SOLDIER_VEHICLE) == 0 || !VehicleIdIsValid(body->vehicleState().tacticalVehicleId()))
			return nullptr;
		const bool riding = (soldier->status().flags() & (SOLDIER_DRIVER | SOLDIER_PASSENGER)) != 0;
		if (command.use == AuthoritativeVehicleUse::Enter)
		{
			if (riding || soldier->assignment().current() >= ON_DUTY || !InventorySwapPoseReady(*soldier) ||
				!CanEnterCommandVehicle(*soldier, *body, command.seat)) return nullptr;
		}
		else if (!riding || soldier->deployment().vehicleId() != body->vehicleState().tacticalVehicleId() ||
			(command.use == AuthoritativeVehicleUse::Seat && (!HasValidVehicleSeat(*body, command.seat) ||
				GetSeatIndexFromSoldier(soldier) == static_cast<INT8>(command.seat)))) return nullptr;
		vehicle = body;
		return soldier;
	}

	// The walk to the vehicle, with the seat waiting for the merc's arrival
	// (TryCompletePendingVehicleCommand), as ApproachVehicleCommand.
	bool WalkToVehicle(TacticalActor& soldier, const AuthoritativeVehicleCommand& command, INT32 grid, UINT8 direction,
		UINT16 mode) noexcept
	{
		soldier.movement().mode() = mode;
		soldier.pendingAction().begin(MERC_ENTER_VEHICLE);
		soldier.pendingAction().primaryData() = 0;
		soldier.runtime().pendingAction.targetIncarnation = command.vehicle.incarnation;
		soldier.pendingAction().secondaryData() = command.vehicle.slot;
		soldier.pendingAction().tertiaryData() = direction;
		soldier.pendingAction().quaternaryData() = command.seat;
		soldier.pendingAction().resetAnimationCount();
		if (TacticalActorRouteExecution::requestPath(soldier, grid, mode, TacticalActorRouteExecution::PathOrigin::TeamAwareUi,
				false)) return true;
		ClearPendingSteal(soldier);
		return false;
	}

	// The bomb under a blue flag, as a trap answer names it. Only a flag makes it
	// known; the merc's own floor decides which of two floors it is on.
	WORLDITEM* FlaggedMine(INT32 grid, INT8 level) noexcept
	{
		if (!BlueFlagStandsOn(grid)) return nullptr;
		const INT32 index = FindWorldItemForBombInGridNo(grid, level);
		return index >= 0 && static_cast<std::size_t>(index) < gWorldItems.size() &&
			gWorldItems[index].fExists && gWorldItems[index].object.exists() ? &gWorldItems[index] : nullptr;
	}

	std::uint64_t CaptureMineState(const WORLDITEM& mine) noexcept
	{
		std::uint64_t fingerprint = 1469598103934665603ull;
		MixTraversalState(fingerprint, mine.object.usItem);
		MixTraversalState(fingerprint, mine.object.ubNumberOfObjects);
		MixTraversalState(fingerprint, mine.object.fFlags);
		if (!mine.object.objectStack.empty())
			MixInventoryObjectData(fingerprint, mine.object.objectStack.front().data);
		return fingerprint != 0 ? fingerprint : 1;
	}

	// Stock's boxes for a mine and for a booby trap, answered by an exact settled
	// co-op merc who stands at it; `tooFewPoints` when only the points are missing.
	TacticalActor* ResolveAuthoritativeTrapAnswer(const AuthoritativeTrapAnswerCommand& command, bool& tooFewPoints)
	{
		tooFewPoints = false;
		if (!IsStructurallyValidAuthoritativeTrapAnswerCommand(command) || gpItemPointer != nullptr) return nullptr;
		// A bomb that was set off lies there until it blows up, a moment later. Stock
		// locks its screen for that time; here somebody else could take it away or set
		// it off again.
		if (gfExplosionQueueActive) return nullptr;
		TacticalActor* const merc = ResolveMoneyMerc(command);
		if (!merc || AM_AN_EPC(merc) || merc->vitals().health() < CONSCIOUSNESS || TileIsOutOfBounds(command.grid) ||
			!ItemPoolWithinReach(merc, command.grid)) return nullptr;
		WORLDITEM* const item = ResolveJa2TacticalWorldItem(command.item);
		if (!item || item->sGridNo != command.grid || item->ubLevel != merc->position().level()) return nullptr;
		INT32 points = GetAPsToDisarmMine(merc), breath = APBPConstants[BP_DISARM_MINE];
		if (command.mine)
		{
			if (FlaggedMine(command.grid, merc->position().level()) != item ||
				CaptureMineState(*item) != command.itemStateFingerprint) return nullptr;
			const INT32 share = command.answer == AuthoritativeTrapDisarm ? 1 :
				command.answer == AuthoritativeTrapBlowUp ? 4 : 2;
			points /= share;
			breath /= share;
		}
		else
		{
			WORLDITEM* selected = nullptr;
			std::uint64_t objectState = 0, poolState = 0;
			UINT16 cost = 0;
			if (!CaptureGroundPickupPool(*merc, command.item, selected, objectState, poolState, GroundTraps::Shown) ||
				selected != item || objectState != command.itemStateFingerprint ||
				CaptureTrappedInventoryObject(item->object) != objectState ||
				((item->object.fFlags & OBJECT_KNOWN_TO_BE_TRAPPED) != 0) != (command.answer == AuthoritativeTrapDisarm) ||
				// As for a pickup without a trap.
				(BelongsToSomebody(*item) && !OwnerReactionCanWait()) ||
				!PickupFromHere(*merc, item->sGridNo, cost) || cost == 0 || cost > INT16_MAX) return nullptr;
			// Reaching for the item takes what a pickup needs; stock charges it only
			// for what the merc then has.
			if (command.answer == AuthoritativeTrapTouch) { points = cost; breath = 0; }
		}
		tooFewPoints = !EnoughPoints(merc, static_cast<INT16>(points), breath, FALSE);
		return tooFewPoints ? nullptr : merc;
	}

	// The stock shot of an exact idle co-op merc's weapon in hand at a tile: the aimed
	// shot's weapon, ammunition, aim and AP gates without a target actor.
	TacticalActor* ResolveAuthoritativeFireAtTile(const AuthoritativeFireAtTileCommand& command) noexcept
	{
		if (!IsStructurallyValidAuthoritativeFireAtTileCommand(command) || is_networked || is_client || is_server ||
			!IsJa2TacticalWorldLoaded() || !IsJa2TacticalWorldIntegrityValid() || TileIsOutOfBounds(command.targetGrid))
			return nullptr;
		const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!identity || identity.worldGeneration != command.expectedWorldGeneration ||
			identity.serial != command.expectedTurnSerial)
			return nullptr;
		if (IsJa2TacticalTurnBasedCombat() &&
			(GetJa2TacticalCurrentTeam() != gbPlayerNum || GetJa2PendingTacticalCombatActions() != 0 ||
			 CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::Resolving))
			return nullptr;
		TacticalActor* const soldier = ResolveCoopAuthorizedLegacyCommandActor(command.soldier, command.source, command.authority);
		if (!soldier || OK_CONTROLLABLE_MERC(soldier) == FALSE || soldier->roster().team() != gbPlayerNum ||
			(CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::Active &&
			 !IsJa2TacticalInterruptActorEligible(command.soldier)) ||
			soldier->position().gridNo() == command.targetGrid ||
			soldier->attackSelection().hand() != HANDPOS ||
			// A bayonet's blade attack at a distant tile, as in the aimed fire.
			soldier->attackSelection().weaponMode() == WM_ATTACHED_BAYONET ||
			!CanAttackFromPose(*soldier) ||
			!FireSequenceIdle(*soldier) || soldier->fireControl().reloading())
			return nullptr;
		const OBJECTTYPE& hand = soldier->inventory()[HANDPOS];
		if (!hand.exists() || hand.usItem != command.expectedHandItem || command.expectedHandItem >= MAXITEMS ||
			!IsDedicatedCoopAimedWeapon(static_cast<std::uint16_t>(command.expectedHandItem)) ||
			(soldier->attackSelection().weaponMode() == WM_NORMAL &&
			 Weapon[Item[command.expectedHandItem].ubClassIndex].NoSemiAuto) ||
			HandItemWorks(soldier, HANDPOS) == FALSE || EnoughAmmo(soldier, FALSE, HANDPOS) == FALSE ||
			!RifleGrenadeHasItsRound(*soldier) ||
			command.aimTime > AllowedAimingLevels(soldier, command.targetGrid))
			return nullptr;
		if (command.spreadCount != 0 && RepeatingRounds(*soldier, command.rounds) == 0) return nullptr;
		for (std::size_t tile = 0; tile < command.spreadCount; ++tile)
			if (TileIsOutOfBounds(command.spread[tile]) || command.spread[tile] == soldier->position().gridNo())
				return nullptr;
		const OrderedFireControl control(*soldier, command.rounds, AIM_SHOT_RANDOM);
		if (!CanFireOrderedRounds(*soldier, command.rounds)) return nullptr;
		const INT16 actionPointCost = CalcTotalAPsToAttack(soldier, command.targetGrid, TRUE,
			static_cast<INT16>(command.aimTime));
		if (actionPointCost < 0 || EnoughPoints(soldier, actionPointCost, 0, FALSE) == FALSE)
			return nullptr;
		return soldier;
	}

	// The stock use of a consumable on an exact settled co-op merc itself (as an
	// object dropped on its own portrait) from an exact object in one of its
	// slots: something ApplyConsumable can apply (camouflage, canteen, elixir,
	// clothes, food or a drug).
	TacticalActor* ResolveAuthoritativeUseItem(const AuthoritativeUseItemCommand& command) noexcept
	{
		if (!IsStructurallyValidAuthoritativeUseItemCommand(command) || is_networked || is_client || is_server ||
			!IsJa2TacticalWorldLoaded() || !IsJa2TacticalWorldIntegrityValid())
			return nullptr;
		const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!identity || identity.worldGeneration != command.expectedWorldGeneration ||
			identity.serial != command.expectedTurnSerial)
			return nullptr;
		if (IsJa2TacticalTurnBasedCombat() &&
			(GetJa2TacticalCurrentTeam() != gbPlayerNum || GetJa2PendingTacticalCombatActions() != 0 ||
			 CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::Resolving))
			return nullptr;
		TacticalActor* const soldier = ResolveCoopAuthorizedLegacyCommandActor(command.soldier, command.source, command.authority);
		if (!soldier || OK_CONTROLLABLE_MERC(soldier) == FALSE || soldier->roster().team() != gbPlayerNum ||
			soldier->inventory().size() != NUM_INV_SLOTS || !IsSupportedInventorySwapSlot(command.slot) ||
			(CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::Active &&
			 !IsJa2TacticalInterruptActorEligible(command.soldier)) ||
			soldier->vitals().health() < CONSCIOUSNESS || !InventorySwapPoseReady(*soldier))
			return nullptr;
		OBJECTTYPE& object = soldier->inventory()[command.slot];
		if (!object.exists() || object.usItem >= MAXITEMS ||
			CaptureOrdinaryInventoryObject(object) != command.objectStateFingerprint ||
			!(Item[object.usItem].usItemClass & (IC_KIT | IC_MISC)))
			return nullptr;
		const INVTYPE& item = Item[object.usItem];
		const bool consumable = ItemIsCamoKit(object.usItem) || HasItemFlag(object.usItem, CAMO_REMOVAL) ||
			ItemIsCanteen(object.usItem) || object.usItem == JAR_ELIXIR || item.clothestype || item.foodtype ||
			item.drugtype;
		return consumable ? soldier : nullptr;
	}

	// Who may use the item in hand at all, and when: an exact settled co-op merc
	// on the turn stock gives them, conscious and not swimming, with that item in
	// hand. Stock shows no such cursor for a robot, a vehicle or an escortee.
	TacticalActor* ResolveHandItemUser(TacticalEntityId actor, UINT16 expectedHandItem, SimulationCommandSource source,
		TacticalCommandAuthorityPolicy authority) noexcept
	{
		if (is_networked || is_client || is_server || !IsJa2TacticalWorldLoaded() || !IsJa2TacticalWorldIntegrityValid())
			return nullptr;
		if (IsJa2TacticalTurnBasedCombat() &&
			(GetJa2TacticalCurrentTeam() != gbPlayerNum || GetJa2PendingTacticalCombatActions() != 0 ||
			 CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::Resolving))
			return nullptr;
		TacticalActor* const soldier = ResolveCoopAuthorizedLegacyCommandActor(actor, source, authority);
		if (!soldier || OK_CONTROLLABLE_MERC(soldier) == FALSE || soldier->roster().team() != gbPlayerNum ||
			soldier->identity().bodyType() > REGFEMALE || AM_AN_EPC(soldier) ||
			(soldier->status().flags() & (SOLDIER_VEHICLE | SOLDIER_ROBOT | SOLDIER_DRIVER | SOLDIER_PASSENGER)) != 0 ||
			(CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::Active &&
			 !IsJa2TacticalInterruptActorEligible(actor)) ||
			soldier->vitals().health() < OKLIFE || soldier->inventory().size() <= HANDPOS ||
			!CanAttackFromPose(*soldier) || !FireSequenceIdle(*soldier) || soldier->fireControl().reloading() ||
			// First aid's pose check also takes stock's last stride kept at the
			// end of a walk, which is where the walk-up leaves the merc.
			(!InventorySwapPoseReady(*soldier) && !FirstAidStartPoseReady(*soldier)))
			return nullptr;
		const OBJECTTYPE& hand = soldier->inventory()[HANDPOS];
		return hand.exists() && hand.usItem == expectedHandItem && expectedHandItem < MAXITEMS ? soldier : nullptr;
	}

	// Stock's use of the item in hand from where the merc stands, the answer to
	// stock's box included.
	TacticalActor* ResolveAuthoritativeUseHandItem(const AuthoritativeUseHandItemCommand& command,
		HandItemUsePlan& plan) noexcept
	{
		plan = {};
		if (!IsStructurallyValidAuthoritativeUseHandItemCommand(command)) return nullptr;
		const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!identity || identity.worldGeneration != command.expectedWorldGeneration ||
			identity.serial != command.expectedTurnSerial)
			return nullptr;
		TacticalActor* const soldier = ResolveHandItemUser(command.soldier, command.expectedHandItem, command.source,
			command.authority);
		if (!soldier || soldier->position().gridNo() != command.expectedActorGrid) return nullptr;
		plan = PlanHandItemUse(*soldier, command.targetGrid, command.targetLevel);
		return plan.result == HandItemUseResult::Ready && plan.question == command.question &&
			HandItemAnswerPossible(plan, command.answer) ? soldier : nullptr;
	}

	// Where stock's HandleItem strikes from: its action tile (the merc's own
	// when adjacent), the tile it strikes and the direction.
	struct MeleeStrikePlan
	{
		INT32 actionGrid = NOWHERE;
		INT32 strikeGrid = NOWHERE;
		UINT8 direction = 0;
	};

	// A stock knife stab or punch (the hand item's class; an empty hand punches)
	// of an exact settled co-op merc at an exact hostile on its level that the
	// team sees, with the stock AP for the walk and the strike (stock's melee
	// cursor cost). Stock's HandleItem search picks the tile to strike from; a
	// merc not standing there walks first (stock's pending strike), which must
	// pass the co-op move admission as any walk does.
	bool ResolveAuthoritativeMeleeAttack(const AuthoritativeMeleeAttackCommand& command,
		TacticalActor*& soldier, TacticalActor*& target, MeleeStrikePlan& plan) noexcept
	{
		soldier = nullptr;
		target = nullptr;
		plan = {};
		if (!IsStructurallyValidAuthoritativeMeleeAttackCommand(command) || is_networked || is_client || is_server ||
			!IsJa2TacticalWorldLoaded() || !IsJa2TacticalWorldIntegrityValid())
			return false;
		const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!identity || identity.worldGeneration != command.expectedWorldGeneration ||
			identity.serial != command.expectedTurnSerial)
			return false;
		if (IsJa2TacticalTurnBasedCombat() &&
			(GetJa2TacticalCurrentTeam() != gbPlayerNum || GetJa2PendingTacticalCombatActions() != 0 ||
			 CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::Resolving))
			return false;
		TacticalActor* const attacker = ResolveCoopAuthorizedLegacyCommandActor(command.soldier, command.source, command.authority);
		TacticalActor* const victim = ResolveLiveCommandActor(command.target);
		if (!attacker || !victim || OK_CONTROLLABLE_MERC(attacker) == FALSE ||
			attacker->roster().team() != gbPlayerNum || OK_ENEMY_MERC(victim) == FALSE ||
			(CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::Active &&
			 !IsJa2TacticalInterruptActorEligible(command.soldier)) ||
			attacker->position().gridNo() != command.expectedActorGrid ||
			victim->position().gridNo() != command.expectedTargetGrid ||
			victim->position().level() != command.expectedTargetLevel ||
			attacker->position().level() != victim->position().level())
			return false;
		const SoldierID targetId = victim->identity().id();
		if (attacker->awareness().opponentKnowledge()[targetId] != SEEN_CURRENTLY &&
			gbPublicOpplist[attacker->roster().team()][targetId] != SEEN_CURRENTLY)
			return false;
		if (attacker->attackSelection().hand() != HANDPOS || !CanAttackFromPose(*attacker) ||
			!FireSequenceIdle(*attacker) ||
			attacker->fireControl().reloading())
			return false;
		const OBJECTTYPE& hand = attacker->inventory()[HANDPOS];
		const UINT16 item = hand.exists() ? hand.usItem : NOTHING;
		// A gun set to its bayonet strikes with that, as stock's click has it.
		const UINT16 weapon = DedicatedCoopMeleeWeapon(*attacker);
		if (item != command.expectedHandItem || item >= MAXITEMS || weapon >= MAXITEMS)
			return false;
		const bool blade = Item[weapon].usItemClass == IC_BLADE;
		MeleeStrikePlan found;
		INT16 actionPointCost = 0;
		found.actionGrid = FindMeleeActionGrid(*attacker, command.expectedTargetGrid,
			blade, found.direction, found.strikeGrid, actionPointCost, MeleeAimTime(command.aimed, blade));
		if (TileIsOutOfBounds(found.actionGrid) || actionPointCost <= 0 ||
			EnoughPoints(attacker, actionPointCost, 0, FALSE) == FALSE)
			return false;
		if (found.actionGrid != attacker->position().gridNo() &&
			!TacticalActorRouteExecution::canBeginMoveToGrid(*attacker, found.actionGrid,
				static_cast<std::uint16_t>(attacker->movement().mode()), false))
			return false;
		soldier = attacker;
		target = victim;
		plan = found;
		return true;
	}

	// The stock J / Shift+J of an exact settled co-op merc that has not moved
	// or turned since its owner pressed it: the stock key's options, now.
	TacticalActor* ResolveAuthoritativeTraverse(const AuthoritativeTraverseCommand& command,
		TacticalActorTraversal::PlayerTraversalChoice& choice) noexcept
	{
		if (!IsStructurallyValidAuthoritativeTraverseCommand(command) || is_networked || is_client || is_server ||
			!IsJa2TacticalWorldLoaded() || !IsJa2TacticalWorldIntegrityValid())
			return nullptr;
		const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!identity || identity.worldGeneration != command.expectedWorldGeneration ||
			identity.serial != command.expectedTurnSerial)
			return nullptr;
		if (IsJa2TacticalTurnBasedCombat() &&
			(GetJa2TacticalCurrentTeam() != gbPlayerNum || GetJa2PendingTacticalCombatActions() != 0 ||
			 CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::Resolving))
			return nullptr;
		TacticalActor* const soldier = ResolveCoopAuthorizedLegacyCommandActor(command.soldier, command.source, command.authority);
		if (!soldier || OK_CONTROLLABLE_MERC(soldier) == FALSE || soldier->roster().team() != gbPlayerNum ||
			(soldier->status().flags() & SOLDIER_VEHICLE) != 0 ||
			(CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::Active &&
			 !IsJa2TacticalInterruptActorEligible(command.soldier)) ||
			soldier->position().gridNo() != command.expectedGrid ||
			soldier->position().level() != command.expectedLevel ||
			soldier->position().direction() != command.expectedDirection ||
			// First aid's pose check also takes stock's last stride kept at the
			// end of a walk; the executor ends it before the climb or jump.
			(!InventorySwapPoseReady(*soldier) && !FirstAidStartPoseReady(*soldier)))
			return nullptr;
		choice = TacticalActorTraversal::choosePlayerTraversal(*soldier, command.window);
		return choice.count != 0 ? soldier : nullptr;
	}

	TacticalActor* ResolveAuthoritativeWeaponMode(const AuthoritativeWeaponModeCommand& command) noexcept
	{
		if (!IsStructurallyValidAuthoritativeWeaponModeCommand(command) || is_networked || is_client || is_server)
			return nullptr;
		const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!identity || identity.worldGeneration != command.expectedWorldGeneration ||
			identity.serial != command.expectedTurnSerial)
			return nullptr;
		TacticalActor* const soldier = ResolveCoopAuthorizedLegacyCommandActor(command.soldier, command.source, command.authority);
		if (!soldier || soldier->roster().team() != gbPlayerNum ||
			(CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::Active &&
			 !IsJa2TacticalInterruptActorEligible(command.soldier)) ||
			soldier->attackSelection().weaponMode() != static_cast<INT8>(command.expectedWeaponMode) ||
			!FireSequenceIdle(*soldier) || soldier->fireControl().reloading())
			return nullptr;
		const OBJECTTYPE& hand = soldier->inventory()[HANDPOS];
		const UINT16 animation = soldier->animationPlayback().state();
		if (!hand.exists() || hand.usItem != command.expectedHandItem || animation >= NUMANIMATIONSTATES ||
			(gAnimControl[animation].uiFlags & ANIM_FIRE) != 0)
			return nullptr;
		return soldier;
	}

	// Stock's scope mode key for a co-op merc's gun: as the fire mode above,
	// against the scope mode the merc had when the order was taken.
	TacticalActor* ResolveAuthoritativeScopeMode(const AuthoritativeScopeModeCommand& command) noexcept
	{
		if (!IsStructurallyValidAuthoritativeScopeModeCommand(command) || is_networked || is_client || is_server ||
			!gGameExternalOptions.fScopeModes)
			return nullptr;
		const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!identity || identity.worldGeneration != command.expectedWorldGeneration ||
			identity.serial != command.expectedTurnSerial)
			return nullptr;
		TacticalActor* const soldier = ResolveCoopAuthorizedLegacyCommandActor(command.soldier, command.source, command.authority);
		if (!soldier || soldier->roster().team() != gbPlayerNum ||
			(CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::Active &&
			 !IsJa2TacticalInterruptActorEligible(command.soldier)) ||
			soldier->attackSelection().scopeMode() != command.expectedScopeMode ||
			!FireSequenceIdle(*soldier) || soldier->fireControl().reloading())
			return nullptr;
		const OBJECTTYPE& hand = soldier->inventory()[HANDPOS];
		const UINT16 animation = soldier->animationPlayback().state();
		if (!hand.exists() || hand.usItem != command.expectedHandItem || Item[hand.usItem].usItemClass != IC_GUN ||
			animation >= NUMANIMATIONSTATES || (gAnimControl[animation].uiFlags & ANIM_FIRE) != 0)
			return nullptr;
		return soldier;
	}

	// A stock door-menu choice: the same exact actor/door/adjacency proofs as an
	// open/close, on a locked closed door or container, with the stock menu button
	// available.
	bool ResolveAuthoritativeDoorAction(
		const AuthoritativeDoorActionCommand& command,
		TacticalActor*& soldier,
		STRUCTURE*& structure) noexcept
	{
		soldier = nullptr;
		structure = nullptr;
		if (!IsStructurallyValidAuthoritativeDoorActionCommand(command) ||
			is_networked || is_client || is_server ||
			!IsJa2TacticalWorldIntegrityValid() ||
			!HasNetworkPeerTacticalExecutionContext())
			return false;
		const Ja2TacticalTurnIdentity identity =
			GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!identity || identity.worldGeneration != command.expectedWorldGeneration ||
			identity.serial != command.expectedTurnSerial)
			return false;
		TacticalActor* const resolvedSoldier = ResolveLiveCommandActor(command.soldier);
		if (!resolvedSoldier ||
			(CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::Active &&
			 !IsJa2TacticalInterruptActorEligible(command.soldier)) ||
			!IsAuthoritativeDoorActorEligible(*resolvedSoldier) ||
			resolvedSoldier->position().gridNo() != command.expectedActorGrid ||
			resolvedSoldier->position().level() != command.expectedActorLevel ||
			resolvedSoldier->animationPlayback().state() != command.expectedAnimationState ||
			CaptureWorldObjectActorStateFingerprint(*resolvedSoldier) != command.expectedActorStateFingerprint)
			return false;
		STRUCTURE* const resolvedStructure = ResolveLiveWorldObject(command.object);
		const bool container = IsWorkingContainer(resolvedStructure) != FALSE;
		if (!resolvedStructure ||
			FindBaseStructure(resolvedStructure) != resolvedStructure ||
			resolvedStructure->sGridNo != command.object.grid ||
			(resolvedStructure->fFlags & STRUCTURE_BASE_TILE) == 0 ||
			(!container && (resolvedStructure->fFlags & STRUCTURE_ANYDOOR) == 0) ||
			(resolvedStructure->fFlags & STRUCTURE_SWITCH) != 0 ||
			StructureStandsOpen(resolvedStructure) ||
			resolvedStructure->sCubeOffset != STRUCTURE_ON_GROUND ||
			!FindLevelNodeBasedOnStructure(command.object.grid, resolvedStructure) ||
			(FindLevelNodeBasedOnStructure(command.object.grid, resolvedStructure)->uiFlags & LEVELNODE_ANIMATION) != 0 ||
			CaptureWorldObjectFingerprint(*resolvedStructure) != command.expectedObjectFingerprint)
			return false;
		if (const DOOR_STATUS* status = container ? nullptr : GetDoorStatus(command.object.grid))
			if ((status->ubFlags & (DOOR_BUSY | DOOR_OPEN)) != 0) return false;
		const DOOR* const door = FindDoorInfoAtGridNo(command.object.grid);
		if (!door || !door->fLocked || !(container ? IsContainerVisibleToPlayerTeam(*resolvedStructure) :
				IsJa2TacticalDoorVisibleToPlayerTeam(command.object.grid)) ||
			!DoorMenuActionAvailable(resolvedSoldier, command.handleCode, FALSE))
			return false;
		UINT8 direction = 0;
		if (FindAdjacentGridEx(resolvedSoldier, command.object.grid, &direction, nullptr, FALSE, TRUE) !=
				resolvedSoldier->position().gridNo() || direction != command.direction)
			return false;
		soldier = resolvedSoldier;
		structure = resolvedStructure;
		return true;
	}

	bool IsWorldObjectOperationCurrent(
		const STRUCTURE& structure,
		TacticalWorldObjectOperation operation) noexcept
	{
		const bool open = StructureStandsOpen(&structure) != FALSE;
		const STRUCTURE* base = FindBaseStructure(
			const_cast<STRUCTURE*>(&structure));
		const DOOR* door = base ? FindDoorInfoAtGridNo(base->sGridNo) : nullptr;
		switch (operation)
		{
			case TacticalWorldObjectOperation::Open:
				return !open;
			case TacticalWorldObjectOperation::Close:
				return open;
			case TacticalWorldObjectOperation::Unlock:
				return !open && door && door->fLocked;
			case TacticalWorldObjectOperation::Lock:
				return !open && door && !door->fLocked;
		}
		return false;
	}

	bool WorldObjectKindMatchesOrigin(
		const STRUCTURE& structure,
		TacticalWorldObjectOrigin origin) noexcept
	{
		if (origin == TacticalWorldObjectOrigin::AiAction ||
			origin == TacticalWorldObjectOrigin::PathTraversal)
			return (structure.fFlags & STRUCTURE_ANYDOOR) != 0;
		return (structure.fFlags &
			(STRUCTURE_ANYDOOR | STRUCTURE_OPENABLE)) != 0;
	}

	bool IsSelectedAiWorldObjectOperation(
		const TacticalActor& soldier,
		TacticalWorldObjectOperation operation) noexcept
	{
		const UINT8 action = soldier.aiPlanning().action();
		return (action == AI_ACTION_OPEN_OR_CLOSE_DOOR &&
				(operation == TacticalWorldObjectOperation::Open ||
				 operation == TacticalWorldObjectOperation::Close)) ||
			(action == AI_ACTION_UNLOCK_DOOR &&
				operation == TacticalWorldObjectOperation::Unlock) ||
			(action == AI_ACTION_LOCK_DOOR &&
				(operation == TacticalWorldObjectOperation::Lock ||
				 ((soldier.aiBehavior().flags() &
					AI_LOCK_DOOR_INCLUDES_CLOSE) != 0 &&
				  operation == TacticalWorldObjectOperation::Close)));
	}

	bool IsSelectedAiWorldObjectInteraction(
		TacticalActor& soldier,
		std::int32_t objectGrid,
		std::uint8_t direction,
		TacticalWorldObjectOperation operation) noexcept
	{
		const UINT8 selectedDirection = GetDirectionFromGridNo(
			soldier.aiPlanning().actionData(), &soldier);
		if (selectedDirection != direction ||
			(selectedDirection != NORTH && selectedDirection != EAST &&
			 selectedDirection != SOUTH && selectedDirection != WEST))
			return false;
		const INT32 expectedObjectGrid =
			selectedDirection == NORTH || selectedDirection == WEST
				? soldier.position().gridNo() +
					DirectionInc(selectedDirection)
				: soldier.position().gridNo();
		return objectGrid == expectedObjectGrid &&
			IsSelectedAiWorldObjectOperation(soldier, operation);
	}

	bool WorldObjectExpectationMatches(
		TacticalActor& soldier,
		STRUCTURE& structure,
		const SystemWorldObjectInteractionCommand& command) noexcept
	{
		if (soldier.position().gridNo() != command.expectedGrid ||
			soldier.position().level() != command.expectedLevel ||
			soldier.animationPlayback().state() !=
				command.expectedAnimationState ||
			CaptureWorldObjectActorStateFingerprint(soldier) !=
				command.expectedStateFingerprint ||
			CaptureWorldObjectFingerprint(structure) !=
				command.expectedObjectFingerprint ||
			!WorldObjectKindMatchesOrigin(structure, command.origin) ||
			!IsWorldObjectOperationCurrent(structure, command.operation))
			return false;

		if (command.origin == TacticalWorldObjectOrigin::PathTraversal)
		{
			const INT32 expectedObjectGrid =
				command.direction == NORTH || command.direction == WEST
					? NewGridNo(
						soldier.position().gridNo(),
						DirectionInc(command.direction))
					: soldier.position().gridNo();
			if (soldier.pathing().finalDestinationGrid() !=
					command.expectedDestinationGrid ||
				command.object.grid != expectedObjectGrid ||
				soldier.movement().mode() != command.movementMode ||
				soldier.pathing().pathIndex() != command.expectedPathIndex ||
				soldier.pathing().pathSize() != command.expectedPathSize ||
				soldier.pathing().path()[command.expectedPathIndex] !=
					command.expectedPathDirection)
				return false;
		}
		else if (command.origin == TacticalWorldObjectOrigin::AiAction)
		{
			if (!IsSelectedAiWorldObjectInteraction(
					soldier, command.object.grid, command.direction,
					command.operation))
				return false;
		}
		else if (command.origin ==
			TacticalWorldObjectOrigin::PendingAction)
		{
			INT16 actionPointCost = 0;
			INT16 breathPointCost = 0;
			if (soldier.pendingAction().secondaryData() !=
					command.object.grid ||
				soldier.pendingAction().primaryData() !=
					command.object.structureId ||
				soldier.pendingAction().tertiaryData() !=
					command.direction ||
				!CalcInteractiveObjectAPs(
					&soldier, command.object.grid, &structure,
					&actionPointCost, &breathPointCost) ||
				actionPointCost != command.expectedActionPointCost ||
				breathPointCost != command.expectedBreathPointCost ||
				!EnoughPoints(
					&soldier, actionPointCost, breathPointCost, TRUE))
				return false;
		}
		else if (command.origin == TacticalWorldObjectOrigin::Dialogue)
		{
			if (command.expectedDestinationGrid < 0 ||
				(command.continuation ==
					TacticalWorldObjectContinuation::
						MarkDialogueActionPending
					? soldier.position().gridNo() !=
						command.expectedDestinationGrid
					: soldier.movement().mode() != command.movementMode))
				return false;
		}
		return CanBeginWorldObjectInteraction(soldier);
	}

	bool TraversalExpectationMatches(
		TacticalActor& soldier,
		const TraverseObstacleCommand& command) noexcept
	{
		if (command.origin == TacticalTraversalOrigin::PlayerIntent)
			return true;
		if (soldier.position().gridNo() != command.expectedGrid ||
			soldier.position().level() != command.expectedLevel ||
			soldier.position().direction() != command.expectedDirection ||
			soldier.animationPlayback().state() !=
				command.expectedAnimationState)
			return false;
		if (command.expectedStateFingerprint !=
				TacticalTraversalNoExpectedStateFingerprint &&
			CaptureTraversalStateFingerprint(soldier) !=
				command.expectedStateFingerprint)
			return false;

		if (command.origin == TacticalTraversalOrigin::AiAction)
		{
			if (!IsSelectedTraversalAiAction(soldier, command.kind))
				return false;
			if (command.kind != TacticalTraversalKind::JumpWindow)
				return GetAPsToClimbRoof(
					&soldier,
					command.kind == TacticalTraversalKind::ClimbDownRoof
						? TRUE
						: FALSE) == command.expectedActionPointCost &&
					command.expectedBreathPointCost == 0;
			if (soldier.pathing().pathIndex() != command.expectedPathIndex ||
				soldier.pathing().pathSize() != command.expectedPathSize)
				return false;
			return command.expectedPathIndex < command.expectedPathSize
				? soldier.pathing().path()[command.expectedPathIndex] ==
					command.expectedPathDirection
				: command.expectedPathDirection ==
					TacticalTraversalNoExpectedDirection;
		}

		if (soldier.pathing().finalDestinationGrid() !=
				command.expectedFinalDestination ||
			soldier.pathing().pathIndex() != command.expectedPathIndex ||
			soldier.pathing().pathSize() != command.expectedPathSize ||
			command.expectedPathIndex + 1 >= command.expectedPathSize ||
			command.expectedPathSize > MAX_PATH_LIST_SIZE)
			return false;
		return soldier.pathing().path()[command.expectedPathIndex] ==
				command.expectedPathDirection &&
			soldier.pathing().path()[command.expectedPathIndex + 1] ==
				command.expectedNextPathDirection;
	}

	bool BeginTraversal(
		TacticalActor& soldier,
		TacticalTraversalKind kind)
	{
		switch (kind)
		{
			case TacticalTraversalKind::ClimbUpRoof:
				return TacticalActorTraversal::beginRoofClimb(soldier);
			case TacticalTraversalKind::ClimbDownRoof:
				return TacticalActorTraversal::beginRoofDescent(soldier);
			case TacticalTraversalKind::JumpFence:
				return TacticalActorTraversal::beginFenceJump(soldier);
			case TacticalTraversalKind::ClimbWall:
				return TacticalActorTraversal::beginWallClimb(soldier);
			case TacticalTraversalKind::JumpWindow:
				return TacticalActorTraversal::beginWindowJump(soldier);
		}
		return false;
	}

	CommandDisposition ExecutePathCompletionTraversal(
		TacticalActor& soldier,
		const TraverseObstacleCommand& command)
	{
		const std::int32_t fenceGrid = NewGridNo(
			soldier.position().gridNo(),
			DirectionInc(command.expectedPathDirection));
		if (TileIsOutOfBounds(fenceGrid) ||
			fenceGrid == soldier.position().gridNo() ||
			gubWorldMovementCosts[fenceGrid]
				[command.expectedPathDirection]
				[soldier.position().level()] != TRAVELCOST_FENCE)
			return CommandDisposition::Discard;

		const INT16 actionPointCost = ActionPointCost(
			&soldier,
			fenceGrid,
			static_cast<INT8>(command.expectedPathDirection),
			command.movementAnimationState);
		const INT16 breathPointCost = TerrainBreathPoints(
			&soldier,
			fenceGrid,
			static_cast<INT8>(command.expectedPathDirection),
			command.movementAnimationState);
		if (actionPointCost != command.expectedActionPointCost ||
			breathPointCost != command.expectedBreathPointCost)
			return CommandDisposition::Discard;
		const BOOLEAN replicateContinuation =
			ShouldReplicateTraversalContinuation(
				command.source,
				command.eventPolicy)
				? TRUE
				: FALSE;
		if (!EnoughPoints(
				&soldier,
				actionPointCost,
				breathPointCost,
				FALSE))
		{
			HaltGuyFromNewGridNoBecauseOfNoAPs(
				&soldier, replicateContinuation);
			return CommandDisposition::Applied;
		}

		return TacticalActorTraversal::beginPathFenceJump(
			soldier, replicateContinuation != FALSE)
			? CommandDisposition::Applied
			: CommandDisposition::Discard;
	}

	CommandDisposition ExecuteSimulationCommand(const SimulationCommand& command, std::uint64_t sequence)
	{
		if (ValidateSimulationCommandDomain(command) !=
			SimulationCommandDomainError::None)
			return CommandDisposition::Discard;
		return std::visit([sequence](const auto& value) {
			using Command = typename std::decay<decltype(value)>::type;
			if constexpr (std::is_same<Command, EndTurnCommand>::value)
			{
				if (value.nextTeam >= MAXTEAMS ||
					!HasEndTurnExecutionContext(value))
					return CommandDisposition::Discard;
				EndTurn(value.nextTeam);
				return CommandDisposition::Applied;
			}
			else if constexpr (
				std::is_same<Command, AuthoritativeGiveItemCommand>::value)
			{
				TacticalActor* merc = nullptr;
				TacticalActor* npc = nullptr;
				if (is_networked || is_client || is_server ||
					!ResolveAuthoritativeGiveItem(value, merc, npc)) return CommandDisposition::Discard;
				// The stock UI first lifts the object into its item cursor; the
				// authority has none, so what goes (the whole stack, or the part the
				// player held) leaves its slot here and travels only in the native
				// pending give. Native refusal and failure paths return it to the
				// giver (or the ground) in dedicated co-op instead of to a cursor.
				OBJECTTYPE& stack = merc->inventory()[value.sourceSlot];
				const OBJECTTYPE untouched(stack);
				OBJECTTYPE given;
				try
				{
					if (!BringToFront(stack, value.object)) throw std::runtime_error("the stack lost an object");
					LiftFromStack(stack, value.count == 0 ? stack.ubNumberOfObjects : value.count, given);
				}
				catch (...)
				{
					MarkJa2TacticalWorldIntegrityFailure();
					throw;
				}
				SoldierGiveItem(merc, npc, &given, NO_SLOT);
				if (merc->pendingAction().action() != MERC_GIVEITEM || !merc->pendingItem().object() ||
					!merc->pendingItem().object()->exists())
				{
					if (DedicatedCoopInventoryDiagnosticEnabled())
					{
						DedicatedCoopInventoryDiagnostic trace;
						trace.actorSlot = value.soldier.slot; trace.incarnation = value.soldier.incarnation;
						trace.sourceSlot = value.sourceSlot; trace.destinationSlot = value.target.slot;
						trace.observed = merc->pendingAction().action();
						TraceDedicatedCoopInventoryRejection("give-no-pending-give", trace);
					}
					merc->pendingAction().clearAction();
					merc->status().flags() &= ~SOLDIER_ENGAGEDINACTION;
					npc->status().flags() &= ~SOLDIER_ENGAGEDINACTION;
					merc->inventory()[value.sourceSlot] = untouched;
					if (CaptureOrdinaryInventoryObject(merc->inventory()[value.sourceSlot]) != value.sourceStateFingerprint)
					{
						MarkJa2TacticalWorldIntegrityFailure();
						throw std::runtime_error("authoritative give could not restore its source object");
					}
					return CommandDisposition::Discard;
				}
				return CommandDisposition::Applied;
			}
			else if constexpr (
				std::is_same<Command, AuthoritativeConverseCommand>::value)
			{
				const Ja2TacticalTurnIdentity identity =
					GetJa2TacticalWorldAdapter().liveTurnIdentity();
				// Leaving is no action of the merc: stock's Done closes the panel at
				// any time, also in the enemies' turn or an interrupt.
				TacticalActor* const merc = value.approach == 0 || value.approach == APPROACH_BUYSELL
					? ResolveLiveCommandActor(value.soldier)
					: ResolveCoopAuthorizedLegacyCommandActor(
						value.soldier, value.source, value.authority);
				if (is_networked || is_client || is_server || !identity ||
					identity.worldGeneration != value.expectedWorldGeneration || !merc ||
					merc->roster().team() != gbPlayerNum ||
					!ApplyDedicatedCoopConversationChoice(*merc, value.npcProfile, value.sourceProfile, value.approach))
					return CommandDisposition::Discard;
				return CommandDisposition::Applied;
			}
			else if constexpr (
				std::is_same<Command, PassInterruptCommand>::value)
			{
				switch (PassJa2TacticalInterruptActor(
					value.expectedWorldGeneration,
					value.expectedInterruptSerial,
					value.soldier))
				{
					case Ja2TacticalInterruptPassResult::Applied:
					case Ja2TacticalInterruptPassResult::AppliedAndReleased:
						return CommandDisposition::Applied;
					case Ja2TacticalInterruptPassResult::InvalidWorld:
					case Ja2TacticalInterruptPassResult::NotActive:
					case Ja2TacticalInterruptPassResult::SerialMismatch:
					case Ja2TacticalInterruptPassResult::ActorUnavailable:
					case Ja2TacticalInterruptPassResult::ActorIneligible:
					case Ja2TacticalInterruptPassResult::AlreadyPassed:
						return CommandDisposition::Discard;
				}
				return CommandDisposition::Discard;
			}
			else if constexpr (
				std::is_same<Command, SynchronizeTurnCommand>::value)
			{
				if (!IsJa2TacticalWorldLoaded() ||
					value.nextTeam >= MAXTEAMS ||
					!IsSimulationSynchronizationSource(value.source))
					return CommandDisposition::Discard;
				if (value.enterCombat)
					EnterCombatMode(0);
				if (value.endClientTurn)
				{
					EndTurnEvents();
					EndTurn(value.nextTeam);
				}
				BeginTeamTurn(value.nextTeam);
				return CommandDisposition::Applied;
			}
			else if constexpr (
				std::is_same<Command, BulkReloadWeaponsCommand>::value)
			{
				return ExecuteBulkReloadWeaponsCommand(value)
					? CommandDisposition::Applied
					: CommandDisposition::Discard;
			}
			else if constexpr (
				std::is_same<Command, ApplyWeaponConfigurationCommand>::value)
			{
				TacticalActor* soldier =
					ResolveWeaponConfigurationActor(value.soldier);
				if (!soldier || !IsSimulationSystemSource(value.source) ||
					value.handItem >= MAXITEMS ||
					soldier->inventory()[HANDPOS].usItem != value.handItem)
					return CommandDisposition::Discard;

				TacticalWeaponConfigurationResult expectedConfiguration{};
				bool expectedHandItemRefresh = false;
				if (!ResolveExpectedWeaponConfiguration(
						*soldier, value, expectedConfiguration,
						expectedHandItemRefresh) ||
					expectedConfiguration != value.result)
					return CommandDisposition::Discard;

				TacticalActor* retaliationTarget = nullptr;
				const bool completesHandItemChange =
					value.continuation ==
						TacticalWeaponConfigurationContinuation::
							CompleteHandItemChange;
				const bool completesEquipmentChange =
					value.continuation ==
						TacticalWeaponConfigurationContinuation::
							CompleteEquipmentChange;
				if ((completesHandItemChange || completesEquipmentChange) &&
					(expectedHandItemRefresh != completesHandItemChange ||
						value.inventoryPosition >= NUM_INV_SLOTS))
					return CommandDisposition::Discard;
				if (value.continuation ==
					TacticalWeaponConfigurationContinuation::
						BeginFriendlyRetaliation)
				{
					retaliationTarget = ResolveLiveCommandActor(value.target);
					if (!retaliationTarget ||
						!soldier->roster().inSector() ||
						retaliationTarget->position().gridNo() !=
							value.targetGrid ||
						retaliationTarget->position().level() !=
							value.targetLevel ||
						!soldier->inventory()[HANDPOS].exists() ||
						soldier->inventory()[HANDPOS].usItem !=
							value.handItem ||
						Item[value.handItem].usItemClass != IC_GUN)
						return CommandDisposition::Discard;

					INT16 targetX = 0;
					INT16 targetY = 0;
					ConvertGridNoToXY(
						value.targetGrid, &targetX, &targetY);
					soldier->animationActivity().readyCostWaived() = TRUE;
					(void)TacticalActorRangedActions::readyToward(
						*soldier, targetX, targetY, false,
						AIDecideHipOrShoulderStance(
							soldier, value.targetGrid));
				}

				if (completesHandItemChange || completesEquipmentChange)
					ApplyResolvedEquipmentChange(
						*soldier, value.result, value.postApplyPolicy,
						static_cast<UINT32>(value.inventoryPosition),
						static_cast<UINT16>(value.previousItem),
						static_cast<UINT16>(value.changedItem),
						completesHandItemChange);
				else
				{
					ApplyWeaponConfigurationResult(*soldier, value.result);
					ApplyWeaponConfigurationPresentation(*soldier, value.postApplyPolicy);
				}

				if (retaliationTarget)
					(void)HandleItemFromWeaponConfigurationCommand(
						soldier, value.targetGrid, value.targetLevel,
						static_cast<UINT16>(value.handItem), value.source,
						value.eventPolicy);
				return CommandDisposition::Applied;
			}
			else if constexpr (std::is_same<Command, ChangeStanceCommand>::value)
			{
				if (TacticalActor* soldier =
					ResolveCoopAuthorizedLegacyCommandActor(
						value.soldier, value.source, value.authority))
				{
					if (value.eventPolicy == TacticalEventPolicy::LocalOnly)
					{
						if (value.authority == TacticalCommandAuthorityPolicy::DedicatedCoop)
						{
							// Remote player input bypasses ChangeSoldierStance's UI
							// preflight. Recheck the complete native cost here, before
							// the first step of a possible prone-to-standing rise.
							if (AnswerStance(*soldier, value.stance) != DedicatedCoopStanceAnswer::Allowed)
								return CommandDisposition::Discard;
							// Stock's stance keys in real time change how a walking
							// merc goes on; they do not stop the walk.
							if (TacticalActorRouteExecution::redirectable(*soldier))
							{
								ContinueWalkInStance(*soldier, value.stance);
								return CommandDisposition::Applied;
							}
							(void)TacticalActorRouteExecution::endHaltedRoute(*soldier);
							// An explicit player posture is not a continuation of a
							// movement turn's already-paid prone transition.
							soldier->animationActivity().turningFromProneMode() = TURNING_FROM_PRONE_OFF;
						}
						// Some received and scripted actions deliberately bypass
						// outbound replication while retaining the same local
						// stance transition.
						(void)TacticalActorOrientation::changeStance(*soldier, value.stance);
						return CommandDisposition::Applied;
					}
					const bool realtimeStanceChange =
						(gTacticalStatus.uiFlags & REALTIME) != 0 ||
						(IsJa2TacticalCombatActive()) == 0;
					if (realtimeStanceChange &&
						(gAnimControl[soldier->animationPlayback().state()].uiFlags &
							ANIM_STATIONARY) == 0)
					{
						ContinueWalkInStance(*soldier, value.stance);
					}
					else
					{
						SendChangeSoldierStanceEvent(soldier, value.stance);
					}
					return CommandDisposition::Applied;
				}
				return CommandDisposition::Discard;
			}
			else if constexpr (std::is_same<Command, BeginFireWeaponCommand>::value)
			{
				if (TacticalActor* soldier = ResolveLiveCommandActor(value.soldier))
				{
					SendBeginFireWeaponEvent(
						soldier, value.targetGrid,
						value.targetLevel, value.targetCubeLevel);
					return CommandDisposition::Applied;
				}
				return CommandDisposition::Discard;
			}
			else if constexpr (
				std::is_same<Command, BeginSelectedFireWeaponCommand>::value)
			{
				TacticalActor* soldier = ResolveLiveCommandActor(value.soldier);
				if (!soldier ||
					!IsSimulationSystemSource(value.source) ||
					value.attackingHand >= NUM_INV_SLOTS ||
					value.attackingWeapon >= MAXITEMS)
					return CommandDisposition::Discard;
				soldier->attackSelection().selectWeapon(
					value.attackingHand,
					static_cast<UINT16>(value.attackingWeapon));
				soldier->targeting().gridNo() = value.targetGrid;
				soldier->targeting().level() = value.targetLevel;
				soldier->targeting().cubeLevel() = value.targetCubeLevel;
				SendBeginFireWeaponEvent(soldier, value.targetGrid);
				if (value.source == SimulationCommandSource::System &&
					(is_server ||
						(is_client && soldier->identity().id() < 20)))
					send_fire(soldier, value.targetGrid);
				return CommandDisposition::Applied;
			}
			else if constexpr (
				std::is_same<Command, AimedFirearmAttackCommand>::value)
			{
				TacticalActor* soldier = nullptr;
				TacticalActor* target = nullptr;
				if (!ResolveAimedFirearmAttack(value, soldier, target))
					return CommandDisposition::Discard;
				(void)target;
				if (!BeginDedicatedCoopAttack(sequence, *soldier))
					return CommandDisposition::Discard;
				if (gfDedicatedServer && !is_networked)
					(void)TacticalActorRouteExecution::endHaltedRoute(*soldier);
				const INT8 previousAimTime = soldier->aiPlanning().aimTime();
				const INT8 previousShownAimTime =
					soldier->aiPlanning().shownAimTime();
				soldier->aiPlanning().aimTime() =
					ShotAimTime(*soldier, value.expectedTargetGrid, value.aimTime);
				soldier->aiPlanning().shownAimTime() =
					static_cast<INT8>(value.aimTime);
				OrderedFireControl control(*soldier, value.rounds, value.bodyPart);
				const INT32 result =
					HandleItemFromWeaponConfigurationCommand(
						soldier, value.expectedTargetGrid,
						value.expectedTargetLevel,
						StockAttackItem(*soldier),
						value.source, TacticalEventPolicy::LocalOnly);
				if (result != ITEM_HANDLE_OK)
				{
					AbandonDedicatedCoopAttack(sequence);
					soldier->aiPlanning().aimTime() = previousAimTime;
					soldier->aiPlanning().shownAimTime() =
						previousShownAimTime;
					return CommandDisposition::Discard;
				}
				control.keep();
				return CommandDisposition::Applied;
			}
			else if constexpr (std::is_same<Command, SwapInventorySlotsCommand>::value)
			{
				TacticalActor* const actor = ResolveInventorySwap(value);
				if (!actor) return CommandDisposition::Discard;
				const UINT16 leftItem = actor->inventory()[value.sourceSlot].usItem;
				const UINT16 rightItem = actor->inventory()[value.destinationSlot].usItem;
				if (IsWornGearSlot(value.sourceSlot) || IsWornGearSlot(value.destinationSlot))
					return ExecuteWornGearMove(value, actor);
				try
				{
					// Native OBJECTTYPE copy-swap can allocate; once entered, neither
					// a failed copy nor an equipment continuation is transactional.
					const std::uint8_t part = InventoryStackPart(*actor, value.sourceSlot, *actor, value.destinationSlot);
					const bool parted = part != 0 &&
						MoveStackPart(actor->inventory()[value.sourceSlot], actor->inventory()[value.destinationSlot], part);
					if (part != 0 && !parted)
						throw std::runtime_error("authoritative inventory stack was not parted");
					if (part == 0)
						SwapObjs(&actor->inventory()[value.sourceSlot], &actor->inventory()[value.destinationSlot]);
					const auto complete = [&](std::uint8_t slot, UINT16 previousItem, UINT16 changedItem) {
						TacticalWeaponConfigurationResult result{};
						bool refreshHand = false;
						(void)ResolveEquipmentTacticalWeaponConfiguration(
							*actor, slot, previousItem, changedItem, result, refreshHand);
						if (!IsValidTacticalWeaponConfigurationResult(result))
							throw std::runtime_error("invalid inventory equipment continuation");
						if (IsInventoryFaceSlot(slot))
							ApplyWeaponConfigurationResult(*actor, result);
						else
							ApplyResolvedEquipmentChange(*actor, result,
								TacticalWeaponConfigurationPostApplyPolicy::None,
								slot, previousItem, changedItem, refreshHand);
					};
					if (part == 0) complete(value.sourceSlot, leftItem, rightItem);
					complete(value.destinationSlot, rightItem, leftItem);
					if ((IsInventoryFaceSlot(value.sourceSlot) || IsInventoryFaceSlot(value.destinationSlot)) &&
						!TacticalActorLighting::refreshEquipmentPersonalLight(*actor))
						throw std::runtime_error("authoritative face equipment lighting failed after mutation");
					// Even ordinary weapons contribute worn camouflage while held.
					// Refresh the committed equipment's native derived state once;
					// a failed palette continuation cannot certify this parent.
					if (!ApplyEquipmentBonusesChecked(*actor))
						throw std::runtime_error("authoritative inventory equipment bonuses failed after mutation");
					// Match native inventory AP accounting (not DeductPoints, which
					// would add movement/interrupt side effects to an inventory move).
					actor->actionPoints().current() -= value.expectedActionPointCost;
					const UINT16 surface = actor->animationPlayback().surface();
					if (ResolveJa2TacticalEntity(value.soldier) != actor ||
						(part == 0 &&
							(CaptureOrdinaryInventoryObject(actor->inventory()[value.sourceSlot]) != value.destinationStateFingerprint ||
							 CaptureOrdinaryInventoryObject(actor->inventory()[value.destinationSlot]) != value.sourceStateFingerprint)) ||
						surface >= NUMANIMATIONSURFACETYPES || !gAnimSurfaceDatabase[surface].hVideoObject)
						throw std::runtime_error("authoritative inventory swap failed after mutation");
					return CommandDisposition::Applied;
				}
				catch (...)
				{
					MarkJa2TacticalWorldIntegrityFailure();
					throw;
				}
			}
			else if constexpr (std::is_same<Command, TransferInventoryItemCommand>::value)
			{
				TacticalActor* actor = nullptr;
				TacticalActor* target = nullptr;
				if (!ResolveInventoryTransfer(value, actor, target)) return CommandDisposition::Discard;
				if (value.destinationSlot == TransferInventoryAutoPlaceSlot)
					return ExecuteWorldClickPass(value, actor, target);
				const UINT16 item = actor->inventory()[value.sourceSlot].usItem;
				try
				{
					// Ordinary OBJECTTYPE moves exchange existing list nodes without
					// allocation. No cursor object, split, autoplace or world drop.
					static_assert(std::is_nothrow_swappable<OBJECTTYPE>::value,
						"retained transfer must exchange native storage without allocation");
					const std::uint8_t part = InventoryStackPart(*actor, value.sourceSlot, *target, value.destinationSlot);
					if (part != 0 &&
						!MoveStackPart(actor->inventory()[value.sourceSlot], target->inventory()[value.destinationSlot], part))
						throw std::runtime_error("authoritative inventory stack was not parted");
					if (part == 0)
						std::swap(actor->inventory()[value.sourceSlot], target->inventory()[value.destinationSlot]);
					const auto complete = CompleteCoopHandEquipmentChange;
					// Ordinary pockets (14..54) contribute no worn bonuses and
					// trigger no human hand/head equipment continuation. Leaving
					// opaque untouched hands alone is essential to normal rosters.
					if (value.sourceSlot < 14 || value.destinationSlot < 14)
					{
						if (part == 0) complete(*actor, value.sourceSlot, item, NOTHING);
						complete(*target, value.destinationSlot, NOTHING, item);
					}
					const auto validSurface = [](const TacticalActor& merc) {
						const auto surface = merc.animationPlayback().surface();
						return surface < NUMANIMATIONSURFACETYPES && gAnimSurfaceDatabase[surface].hVideoObject;
					};
					if (ResolveJa2TacticalEntity(value.soldier) != actor || ResolveJa2TacticalEntity(value.target) != target ||
						(part == 0 && (!IsCanonicalEmptyInventoryObject(actor->inventory()[value.sourceSlot]) ||
							CaptureOrdinaryInventoryObject(target->inventory()[value.destinationSlot]) != value.sourceStateFingerprint)) ||
						!validSurface(*actor) || !validSurface(*target))
						throw std::runtime_error("authoritative inventory transfer failed after mutation");
					// Match successful native inventory-panel placement, not the
					// distinct 3-AP world-click pass/animation route. Silent native
					// animation failure is detected above before charging either.
					DeductPoints(actor, value.expectedActionPointCost, 0, UNTRIGGERED_INTERRUPT);
					DeductPoints(target, value.expectedActionPointCost, 0, UNTRIGGERED_INTERRUPT);
					return CommandDisposition::Applied;
				}
				catch (...)
				{
					MarkJa2TacticalWorldIntegrityFailure();
					throw;
				}
			}
			else if constexpr (std::is_same<Command, AuthoritativePickupWorldItemCommand>::value)
			{
				TacticalActor* actor = nullptr;
				WORLDITEM* item = nullptr;
				if (!ResolveAuthoritativeGroundPickup(value, actor, item)) return CommandDisposition::Discard;
				const INT16 beforeAP = actor->actionPoints().current();
				const INT16 chargedAP = IsJa2TacticalTurnBasedCombat() ? value.expectedActionPointCost : 0;
				if (value.destinationSlot == AuthoritativePickupAutoPlaceSlot)
					return ExecuteAutoPlacedGroundPickup(value, actor, item, beforeAP, chargedAP);
				const INT32 itemGrid = item->sGridNo;
				const UINT8 itemLevel = item->ubLevel;
				const bool owned = BelongsToSomebody(*item), cool = ItemIsCool(&item->object) != FALSE;
				try
				{
					// The only object mutation exchanges native list storage with an
					// already canonical-empty ordinary pocket. No cleanup/clamping,
					// cursor, autoplace, split, animation or equipment continuation.
					static_assert(std::is_nothrow_swappable<OBJECTTYPE>::value,
						"retained ground pickup must move native storage without allocation");
					std::swap(item->object, actor->inventory()[value.destinationSlot]);
					if (!RemoveItemFromPool(itemGrid,
							static_cast<INT32>(value.item.slot), itemLevel) ||
						ResolveJa2TacticalWorldItem(value.item) != nullptr ||
						ItemExistsAtLocation(itemGrid, static_cast<INT32>(value.item.slot), itemLevel) ||
						ResolveJa2TacticalEntity(value.soldier) != actor ||
						CaptureOrdinaryInventoryObject(actor->inventory()[value.destinationSlot]) != value.sourceStateFingerprint)
						throw std::runtime_error("authoritative ground pickup failed after mutation");
					// Use the stock successful world-pickup accounting, including its
					// real-time no-AP policy and ordinary interrupt bookkeeping.
					DeductPoints(actor, value.expectedActionPointCost, 0);
					if (!IsJa2TacticalWorldIntegrityValid() || ResolveJa2TacticalEntity(value.soldier) != actor ||
						actor->actionPoints().current() != beforeAP - chargedAP ||
						CaptureOrdinaryInventoryObject(actor->inventory()[value.destinationSlot]) != value.sourceStateFingerprint)
						throw std::runtime_error("authoritative ground pickup accounting failed after mutation");
					SayWhatWasPickedUp(*actor, itemGrid, cool);
					if (owned) AwaitOwnerReaction(*actor, itemGrid);
					return CommandDisposition::Applied;
				}
				catch (...)
				{
					MarkJa2TacticalWorldIntegrityFailure();
					throw;
				}
			}
			else if constexpr (std::is_same<Command, AuthoritativeDropInventoryItemCommand>::value)
			{
				TacticalActor* actor = nullptr;
				std::optional<CoopOrdinaryGroundDropPlacement> placement;
				if (!ResolveAuthoritativeInventoryDrop(value, actor, placement)) return CommandDisposition::Discard;
				const INT16 beforeAP = actor->actionPoints().current();
				const INT16 chargedAP = IsJa2TacticalTurnBasedCombat() ? value.expectedActionPointCost : 0;
				if (!placement) return ExecuteStockGroundDrop(value, actor, beforeAP, chargedAP);
				TacticalWorldItemId itemId;
				const auto inserted = CommitCoopOrdinaryGroundDrop(value.soldier, value.sourceSlot,
					value.sourceStateFingerprint, *placement, itemId);
				if (inserted != CoopOrdinaryGroundDropResult::Applied)
				{
					if (inserted == CoopOrdinaryGroundDropResult::IntegrityFailure || !IsJa2TacticalWorldIntegrityValid())
					{
						MarkJa2TacticalWorldIntegrityFailure();
						throw std::runtime_error("authoritative ground drop insertion integrity failure");
					}
					return CommandDisposition::Discard;
				}
				try
				{
					WORLDITEM* item = nullptr;
					std::uint64_t objectState = 0, poolState = 0;
					if (ResolveJa2TacticalEntity(value.soldier) != actor ||
						!IsCanonicalEmptyInventoryObject(actor->inventory()[value.sourceSlot]) ||
						!CaptureGroundPickupPool(*actor, itemId, item, objectState, poolState) ||
						objectState != value.sourceStateFingerprint)
						throw std::runtime_error("authoritative ground drop failed after insertion");
					DeductPoints(actor, value.expectedActionPointCost, 0);
					if (!IsJa2TacticalWorldIntegrityValid() || ResolveJa2TacticalEntity(value.soldier) != actor ||
						actor->actionPoints().current() != beforeAP - chargedAP ||
						!IsCanonicalEmptyInventoryObject(actor->inventory()[value.sourceSlot]) ||
						ResolveJa2TacticalWorldItem(itemId) != item ||
						CaptureOrdinaryInventoryObject(item->object) != value.sourceStateFingerprint)
						throw std::runtime_error("authoritative ground drop accounting failed after mutation");
					return CommandDisposition::Applied;
				}
				catch (...)
				{
					MarkJa2TacticalWorldIntegrityFailure();
					throw;
				}
			}
			else if constexpr (std::is_same<Command, BeginFirstAidCommand>::value)
			{
				TacticalActor* medic = nullptr;
				TacticalActor* patient = nullptr;
				if (!ResolveBeginFirstAid(value, medic, patient))
					return CommandDisposition::Discard;
				try
				{
					// The aid begins at the middle of the medic's tile, and what was
					// left of a halted walk does not go on after it.
					(void)TacticalActorRouteExecution::endHaltedRoute(*medic);
					(void)TacticalActorRouteExecution::endTileWait(*medic);
					// Nor does the patient walk away from the aid.
					if (patient != medic) (void)TacticalActorRouteExecution::endTileWait(*patient);
					if (!TacticalActorMedicalSession::beginFirstAid(
							*medic, patient->position().gridNo(), value.direction))
						return CommandDisposition::Discard;
					if (ResolveJa2TacticalEntity(value.soldier) != medic ||
						ResolveJa2TacticalEntity(value.target) != patient)
						throw std::runtime_error("authoritative first aid binding changed");
					const auto hasLoadedSurface = [](const TacticalActor& actor) noexcept {
						const UINT16 surface = actor.animationPlayback().surface();
						return surface < NUMANIMATIONSURFACETYPES &&
							gAnimSurfaceDatabase[surface].hVideoObject != nullptr;
					};
					// Stock picks the aid's way in by height (beginAidAnimation,
					// then the stance change the animation start makes): the
					// prone aid when both lie prone, else START_AID, entered at
					// once from a crouch, after KNEEL_DOWN from any standing
					// height (idle, aim or a kept last stride) and after PRONE_UP
					// from a prone one. A medic who cowers gets out of that first.
					if (value.expectedAnimationState >= NUMANIMATIONSTATES ||
						value.expectedTargetAnimationState >= NUMANIMATIONSTATES)
						throw std::runtime_error("authoritative first aid startup failed");
					const UINT8 medicHeight = gAnimControl[value.expectedAnimationState].ubEndHeight;
					const UINT8 patientHeight = gAnimControl[value.expectedTargetAnimationState].ubEndHeight;
					const UINT16 requestedAid = medicHeight == ANIM_PRONE &&
						patientHeight == ANIM_PRONE ? START_AID_PRN : START_AID;
					const UINT16 startedAnimation = medic->animationPlayback().state();
					const bool pendingAidStance = requestedAid == START_AID &&
						medic->animationIntent().pendingAnimation() == requestedAid &&
						((medicHeight == ANIM_STAND && startedAnimation == KNEEL_DOWN) ||
						 (medicHeight == ANIM_PRONE && startedAnimation == PRONE_UP));
					// A prone medic who still has to turn to a lying patient rises
					// for it, and lies down again before the prone aid.
					const bool pendingProneAid = requestedAid == START_AID_PRN &&
						medic->animationIntent().pendingAnimation() == requestedAid &&
						startedAnimation == PRONE_DOWN;
					const bool pendingCowerEnd = medic->animationIntent().pendingAnimation() == requestedAid &&
						((value.expectedAnimationState == COWERING && startedAnimation == END_COWER_CROUCHED) ||
						 (value.expectedAnimationState == COWERING_PRONE && startedAnimation == END_COWER_PRONE));
					// An invalid aid mapping can leave the old idle surface loaded
					// while legacy startup still associates a service. Prove actual
					// aid entry or its exact native stance continuation before Applied.
					if (medic->service().partner() != patient->identity().id() ||
						!patient->service().hasProviders() ||
						medic->targeting().gridNo() != value.expectedTargetGrid ||
						(startedAnimation != requestedAid && !pendingAidStance && !pendingProneAid && !pendingCowerEnd) ||
						!IsAnimationValidForBodyType(medic, requestedAid) ||
						!hasLoadedSurface(*medic) || !hasLoadedSurface(*patient))
						throw std::runtime_error("authoritative first aid startup failed");
					return CommandDisposition::Applied;
				}
				catch (...)
				{
					// Native startup can charge AP or associate services before
					// allocating animation/dialogue/drug data. A throwing command
					// is retained by the generic processor; poison this world before
					// it can retry, publish a misleading receipt, or save partial aid.
					MarkJa2TacticalWorldIntegrityFailure();
					throw;
				}
			}
			else if constexpr (
				std::is_same<Command, SynchronizeActorFireCommand>::value)
			{
				TacticalActor* soldier = ResolveLiveCommandActor(value.soldier);
				if (!soldier ||
					!IsSimulationSynchronizationSource(value.source) ||
					value.attackingWeapon >= MAXITEMS)
					return CommandDisposition::Discard;
				soldier->targeting().gridNo() = value.targetGrid;
				soldier->targeting().level() = value.targetLevel;
				soldier->targeting().cubeLevel() = value.targetCubeLevel;
				soldier->attackSelection().weapon() =
					static_cast<UINT16>(value.attackingWeapon);
				SendBeginFireWeaponEvent(soldier, value.targetGrid);
				return CommandDisposition::Applied;
			}
			else if constexpr (std::is_same<Command, MoveToGridCommand>::value)
			{
				TacticalActor* soldier =
					ResolveCoopAuthorizedLegacyCommandActor(
						value.soldier, value.source, value.authority);
				TacticalMoveDiagnostic diagnostic;
				diagnostic.actorSlot = value.soldier.slot;
				diagnostic.incarnation = value.soldier.incarnation;
				diagnostic.destination = value.destinationGrid;
				diagnostic.movementMode = value.movementMode;
				diagnostic.reverse = value.reverse;
				if (!soldier)
				{
					diagnostic.reason = TacticalMoveFailure::ActorUnavailable;
					if (value.authority == TacticalCommandAuthorityPolicy::DedicatedCoop)
						TraceDedicatedCoopMoveRejection("execution-context", diagnostic);
					return CommandDisposition::Discard;
				}
				if (!TacticalActorMobility::isValidMoveOrder(*soldier, value.movementMode))
				{
					diagnostic.reason = TacticalMoveFailure::MovementMode;
					if (value.authority == TacticalCommandAuthorityPolicy::DedicatedCoop)
						TraceDedicatedCoopMoveRejection("execution-context", diagnostic);
					return CommandDisposition::Discard;
				}

				// Admission precedes the simulation frame. Recheck before replacing
				// any route/pending state: a wait may have resumed or traversal/target
				// occupancy may have changed since the intent entered the inbox.
				if (value.authority == TacticalCommandAuthorityPolicy::DedicatedCoop &&
					!TacticalActorRouteExecution::canBeginMoveToGrid(*soldier,
						value.destinationGrid, value.movementMode, value.reverse, &diagnostic,
						value.exitGridPath))
				{
					TraceDedicatedCoopMoveRejection("execution-readiness", diagnostic);
					return CommandDisposition::Discard;
				}
				// The order ends the wait for a tile, and with it the leave to walk
				// through people that a long wait gives (stock's GetNewSoldierPath).
				if (value.authority == TacticalCommandAuthorityPolicy::DedicatedCoop && soldier->movement().delayed())
				{
					soldier->movement().clearDelay();
					soldier->movement().delayedFlags() &= ~DELAYED_MOVEMENT_FLAG_PATH_THROUGH_PEOPLE;
				}
				// Revalidation accepts zero-route locomotion only at the native
				// retained arrival boundary. Seed the new first tile while preserving
				// the old movement pose for native run-start AP accounting.
				// A merc halted with route left starts a new stride too, as
				// stock's move click asks for (forceRestart is fNoAPToFinishMove).
				const bool restartRetainedLocomotion =
					value.authority == TacticalCommandAuthorityPolicy::DedicatedCoop &&
					(soldier->pathing().pathSize() == 0 ||
						TacticalActorRouteExecution::haltedEnRoute(*soldier)) &&
					(gAnimControl[soldier->animationPlayback().state()].uiFlags & ANIM_MOVING) != 0;
				// The legacy route entry rejects an index at its fixed capacity.
				// Only after dedicated revalidation may a fully consumed buffer be
				// released. Keep its delay intact for requestPath's normal cleanup.
				if (value.authority == TacticalCommandAuthorityPolicy::DedicatedCoop &&
					soldier->pathing().pathIndex() == MAX_PATH_LIST_SIZE &&
					soldier->pathing().pathSize() == MAX_PATH_LIST_SIZE)
				{
					soldier->pathing().pathIndex() = 0;
					soldier->pathing().pathSize() = 0;
				}

				soldier->movement().mode() = value.movementMode;
				soldier->movement().setReverse(value.reverse);
				if (value.pendingAction == TacticalPendingActionPolicy::Clear)
					soldier->pendingAction().clearAction();
				// Stock's exit walk plans with gfPlotPathToExitGrid only for this
				// request (JumpIntoAdjacentSector); the steps need no flag.
				const TacticalActorRouteExecution::ExitGridPathScope exitPath(value.exitGridPath);
				const bool pathStarted = TacticalActorRouteExecution::requestPath(*soldier,
					value.destinationGrid, value.movementMode,
					static_cast<TacticalActorRouteExecution::PathOrigin>(
						value.origin),
					value.forceRestart || restartRetainedLocomotion);
				if (!pathStarted && value.authority == TacticalCommandAuthorityPolicy::DedicatedCoop)
				{
					diagnostic.reason = TacticalMoveFailure::NativePathStart;
					TraceDedicatedCoopMoveRejection("execution-path-start", diagnostic);
				}
				return pathStarted ? CommandDisposition::Applied : CommandDisposition::Discard;
			}
			else if constexpr (std::is_same<Command, SetFacingCommand>::value)
			{
				if (TacticalActor* soldier =
					ResolveCoopAuthorizedLegacyCommandActor(
						value.soldier, value.source, value.authority))
				{
					if (value.authority == TacticalCommandAuthorityPolicy::DedicatedCoop)
					{
						// Stock's MakeSoldierTurn checks these before it turns anyone.
						if ((!TacticalActorMobility::isValidStance(*soldier, ANIM_CROUCH) &&
							 !TacticalActorMobility::isValidStance(*soldier, ANIM_STAND)) ||
							(value.direction != soldier->position().direction() &&
							 !EnoughPoints(soldier, GetAPsToLook(soldier), 0, FALSE)))
							return CommandDisposition::Discard;
						(void)TacticalActorRouteExecution::endHaltedRoute(*soldier);
					}
					if (value.eventPolicy == TacticalEventPolicy::LocalOnly)
						(void)TacticalActorOrientation::setDesiredDirection(*soldier, value.direction);
					else
						SendSoldierSetDesiredDirectionEvent(
							soldier, value.direction);
					return CommandDisposition::Applied;
				}
				return CommandDisposition::Discard;
			}
			else if constexpr (
				std::is_same<Command, SynchronizeActorPathCommand>::value)
			{
				TacticalActor* soldier = ResolveLiveCommandActor(value.soldier);
				if (!soldier ||
					!IsSimulationSynchronizationSource(value.source))
					return CommandDisposition::Discard;

				for (std::size_t index = 0;
					index < TacticalReplicatedPathCapacity; ++index)
					soldier->pathing().path()[index] = value.path[index];
				soldier->pathing().destinationGrid() = value.destinationGrid;
				soldier->pathing().finalDestinationGrid() = value.destinationGrid;
				soldier->pathing().pathIndex() = value.currentPathIndex;
				soldier->pathing().pathSize() = value.pathSize;

				SendGetNewSoldierPathEvent(
					soldier, value.destinationGrid, value.movementState);

				INT16 positionX = 0;
				INT16 positionY = 0;
				ConvertGridNoToCenterCellXY(
					value.reportedGrid, &positionX, &positionY);
				if ((gAnimControl[soldier->animationPlayback().state()].uiFlags &
						(ANIM_MOVING | ANIM_SPECIALMOVE)) == 0 ||
					soldier->movement().outOfActionPoints())
					(void)TacticalActorWorldPlacement::setPosition(*soldier,
						positionX, positionY, FALSE, FALSE, FALSE);
				TacticalActorAnimationTransitions::initializeAnimation(*soldier,
					value.movementState, 0, FALSE);
				return CommandDisposition::Applied;
			}
			else if constexpr (std::is_same<Command, SetStealthModeCommand>::value)
			{
				TacticalActor* soldier = ResolveLiveCommandActor(value.soldier);
				if (!soldier ||
					(soldier->status().flags() & SOLDIER_VEHICLE) != 0)
					return CommandDisposition::Discard;
				soldier->movement().setStealth(value.enabled);
				return CommandDisposition::Applied;
			}
			else if constexpr (std::is_same<Command, StopMovementCommand>::value)
			{
				TacticalActor* soldier =
					ResolveCoopAuthorizedLegacyCommandActor(
						value.soldier, value.source, value.authority);
				if (!soldier) return CommandDisposition::Discard;
				soldier->movement().clearDelay();
				soldier->pathing().finalDestinationGrid() = soldier->position().gridNo();
				(void)TacticalActorRouteExecution::stop(*soldier);
				return CommandDisposition::Applied;
			}
			else if constexpr (
				std::is_same<Command, SynchronizeActorStopCommand>::value)
			{
				TacticalActor* soldier = ResolveLiveCommandActor(value.soldier);
				if (!soldier ||
					!IsSimulationSynchronizationSource(value.source))
					return CommandDisposition::Discard;
				(void)TacticalActorWorldPlacement::setPosition(*soldier,
					value.positionX, value.positionY, FALSE, FALSE, FALSE);
				(void)TacticalActorOrientation::setDirection(*soldier, value.direction);
				if (value.stop && soldier->roster().team() >= LAN_TEAM_ONE &&
					soldier->position().gridNo() >= 0 &&
					soldier->position().gridNo() < WORLD_MAX &&
					(gAnimControl[soldier->animationPlayback().state()].uiFlags &
						ANIM_MOVING) != 0)
					(void)TacticalActorRouteExecution::stopAt(*soldier,
						soldier->position().gridNo(), soldier->position().direction());
				(void)TacticalActorRouteExecution::setOutOfActionPoints(*soldier,
					value.stop ? TRUE : FALSE);
				soldier->animationActivity().turningFromProneMode() = FALSE;
				return CommandDisposition::Applied;
			}
			else if constexpr (
				std::is_same<Command, SynchronizeActorVitalsCommand>::value)
			{
				// The legacy handler accepted any SafeMerc result, including a
				// currently off-sector record. Exact identity is the only added
				// retention precondition; do not strengthen packet validation.
				TacticalActor* soldier = ResolveJa2TacticalEntity(value.soldier);
				if (!soldier ||
					!IsSimulationSynchronizationSource(value.source))
					return CommandDisposition::Discard;
				// Preserve the legacy receive order and signed-byte assignment.
				soldier->vitals().bleeding() = value.bleeding;
				soldier->vitals().health() = value.health;
				return CommandDisposition::Applied;
			}
			else if constexpr (std::is_same<Command, CancelDragCommand>::value)
			{
				TacticalActor* soldier = ResolveLiveCommandActor(value.soldier);
				if (!soldier || !TacticalActorDragging::isDragging(*soldier))
					return CommandDisposition::Discard;
				TacticalActorDragging::cancel(*soldier);
				return CommandDisposition::Applied;
			}
			else if constexpr (std::is_same<Command, CycleWeaponModeCommand>::value)
			{
				TacticalActor* soldier = ResolveLiveCommandActor(value.soldier);
				if (!soldier || !soldier->inventory()[HANDPOS].exists() ||
					(gAnimControl[soldier->animationPlayback().state()].uiFlags & ANIM_FIRE) != 0)
					return CommandDisposition::Discard;
				ChangeWeaponMode(soldier);
				return CommandDisposition::Applied;
			}
			else if constexpr (std::is_same<Command, CycleScopeModeCommand>::value)
			{
				TacticalActor* soldier = ResolveLiveCommandActor(value.soldier);
				if (!soldier || !soldier->inventory()[HANDPOS].exists() ||
					(gAnimControl[soldier->animationPlayback().state()].uiFlags & ANIM_FIRE) != 0)
					return CommandDisposition::Discard;
				ChangeScopeMode(soldier, value.targetGrid);
				ManLooksForOtherTeams(soldier);
				return CommandDisposition::Applied;
			}
			else if constexpr (std::is_same<Command, ReloadWeaponCommand>::value)
			{
				TacticalActor* soldier = nullptr;
				if (value.authority ==
					TacticalCommandAuthorityPolicy::DedicatedCoop)
				{
					if (!ResolveAuthoritativeReload(value, soldier))
						return CommandDisposition::Discard;
				}
				else
					soldier = ResolveLiveCommandActor(value.soldier);
				if (!soldier || !soldier->inventory()[HANDPOS].exists())
					return CommandDisposition::Discard;
				return AutoReload(soldier, value.reloadEvenIfNotEmpty)
					? CommandDisposition::Applied
					: CommandDisposition::Discard;
			}
			else if constexpr (
				std::is_same<Command, SetWeaponReadyCommand>::value)
			{
				TacticalActor* soldier = ResolveLiveCommandActor(value.soldier);
				if (!soldier) return CommandDisposition::Discard;
				return TacticalActorRangedActions::readyFacing(
					*soldier,
					value.direction,
					!value.ready,
					value.alternativeHold)
					? CommandDisposition::Applied
					: CommandDisposition::Discard;
			}
			else if constexpr (std::is_same<Command, TraverseObstacleCommand>::value)
			{
				TacticalActor* soldier = ResolveLiveCommandActor(value.soldier);
				if (!soldier) return CommandDisposition::Discard;
				if (!TraversalExpectationMatches(*soldier, value))
				{
					// A changed route/pose may belong to a newer same-kind AI
					// action. Without an AI action generation token, stale work
					// must not stop or complete that newer action.
					return CommandDisposition::Discard;
				}
				if (value.origin == TacticalTraversalOrigin::PathCompletion)
					return ExecutePathCompletionTraversal(*soldier, value);

				const bool started = BeginTraversal(*soldier, value.kind);
				if (value.origin == TacticalTraversalOrigin::AiAction &&
					(value.kind == TacticalTraversalKind::ClimbUpRoof ||
					 value.kind == TacticalTraversalKind::ClimbDownRoof))
				{
					const UINT16 roofAnimation =
						value.kind == TacticalTraversalKind::ClimbUpRoof
							? CLIMBUPROOF
							: JUMPDOWNWALL;
					const bool roofAnimationPending = started &&
						(soldier->animationPlayback().state() == roofAnimation ||
						 soldier->animationIntent().pendingAnimation() ==
							roofAnimation);
					soldier->runtime().traversal.
						setRoofCompletionReplication(
							!roofAnimationPending ||
							ShouldReplicateTraversalContinuation(
								value.source, value.eventPolicy));
				}
				if (value.continuation ==
					TacticalTraversalContinuation::CompleteAiAction)
				{
					ActionDone(
						soldier,
						ShouldReplicateTraversalContinuation(
							value.source, value.eventPolicy)
							? TRUE
							: FALSE);
					return CommandDisposition::Applied;
				}
				return started
					? CommandDisposition::Applied
					: CommandDisposition::Discard;
			}
			else if constexpr (
				std::is_same<Command, AuthoritativeThrowCommand>::value)
			{
				TacticalActor* const soldier = ResolveAuthoritativeThrow(value);
				if (!soldier) return CommandDisposition::Discard;
				(void)TacticalActorRouteExecution::endHaltedRoute(*soldier);
				const INT8 previousAimTime = soldier->aiPlanning().aimTime();
				soldier->aiPlanning().aimTime() = 0;
				const INT32 result = HandleItemFromWeaponConfigurationCommand(
					soldier, value.targetGrid, value.targetLevel, value.expectedHandItem,
					value.source, TacticalEventPolicy::LocalOnly);
				if (result != ITEM_HANDLE_OK)
				{
					soldier->aiPlanning().aimTime() = previousAimTime;
					return CommandDisposition::Discard;
				}
				return CommandDisposition::Applied;
			}
			else if constexpr (
				std::is_same<Command, AuthoritativeUnloadGunCommand>::value)
			{
				TacticalActor* const soldier = ResolveAuthoritativeUnloadGun(value);
				if (!soldier) return CommandDisposition::Discard;
				// The stock box puts the magazine on the cursor, or (cursor busy)
				// into the merc's inventory, else at its feet; the server has no
				// cursor, so it takes the busy-cursor placement.
				OBJECTTYPE magazine;
				if (!EmptyWeaponMagazine(&soldier->inventory()[value.slot], &magazine, 0))
					return CommandDisposition::Discard;
				if (AutoPlaceObject(soldier, &magazine, TRUE) == FALSE)
					AutoPlaceObjectToWorld(soldier, &magazine);
				return CommandDisposition::Applied;
			}
			else if constexpr (
				std::is_same<Command, AuthoritativeDepositMoneyCommand>::value)
			{
				TacticalActor* const soldier = ResolveAuthoritativeDepositMoney(value);
				if (!soldier) return CommandDisposition::Discard;
				try
				{
					OBJECTTYPE& money = soldier->inventory()[value.slot];
					const UINT16 item = money.usItem;
					const INT32 amount = static_cast<INT32>(money[0]->data.money.uiMoneyAmount);
					const INT32 before = LaptopSaveInfo.iCurrentBalance;
					// Stock's booking. Money the books did not take stays with the merc.
					if (!AddTransactionToPlayersBookChecked(MERC_DEPOSITED_MONEY_TO_PLAYER_ACCOUNT,
						static_cast<UINT8>(soldier->identity().profile()), GetWorldTotalMin(), amount).succeeded())
						return CommandDisposition::Discard;
					if (LaptopSaveInfo.iCurrentBalance != before + amount)
						throw std::runtime_error("the account does not show the money that was paid in");
					DeleteObj(&money);
					if (value.slot < 14) CompleteCoopHandEquipmentChange(*soldier, value.slot, item, NOTHING);
					if (money.exists() || ResolveJa2TacticalEntity(value.soldier) != soldier)
						throw std::runtime_error("money was paid in and is still there");
					return CommandDisposition::Applied;
				}
				catch (...)
				{
					MarkJa2TacticalWorldIntegrityFailure();
					throw;
				}
			}
			else if constexpr (
				std::is_same<Command, AuthoritativeVehicleCommand>::value)
			{
				TacticalActor* vehicle = nullptr;
				TacticalActor* const soldier = ResolveAuthoritativeVehicle(value, vehicle);
				if (!soldier) return CommandDisposition::Discard;
				bool done = false;
				if (value.use == AuthoritativeVehicleUse::Leave) done = ExitVehicle(soldier) != FALSE;
				else if (value.use == AuthoritativeVehicleUse::Seat)
					done = SwapVehicleSeat(vehicle, soldier, value.seat) != FALSE;
				else
				{
					INT32 grid = NOWHERE;
					UINT8 direction = NORTH;
					UINT16 mode = WALKING;
					if (FindVehicleDoor(*soldier, *vehicle, grid, direction, mode))
						done = grid == soldier->position().gridNo() ? EnterVehicle(vehicle, soldier, value.seat) != FALSE
							: WalkToVehicle(*soldier, value, grid, direction, mode);
				}
				return done ? CommandDisposition::Applied : CommandDisposition::Discard;
			}
			else if constexpr (
				std::is_same<Command, AuthoritativeTakeMoneyCommand>::value)
			{
				TacticalActor* const soldier = ResolveAuthoritativeTakeMoney(value);
				if (!soldier) return CommandDisposition::Discard;
				try
				{
					OBJECTTYPE taken;
					if (!CreateMoney(value.amount, &taken)) return CommandDisposition::Discard;
					const std::uint64_t pile = CaptureOrdinaryInventoryObject(taken);
					if (value.sourceSlot == AuthoritativeMoneyAccount)
					{
						const INT32 before = LaptopSaveInfo.iCurrentBalance, amount = static_cast<INT32>(value.amount);
						// Stock's booking first: what the books do not give out, nobody gets.
						if (!AddTransactionToPlayersBookChecked(TRANSFER_FUNDS_TO_MERC,
							static_cast<UINT8>(soldier->identity().profile()), GetWorldTotalMin(), -amount).succeeded())
							return CommandDisposition::Discard;
						if (LaptopSaveInfo.iCurrentBalance != before - amount)
							throw std::runtime_error("the account does not show the money that was taken out");
					}
					else soldier->inventory()[value.sourceSlot][0]->data.money.uiMoneyAmount -= value.amount;
					std::swap(taken, soldier->inventory()[value.destinationSlot]);
					if (value.destinationSlot < 14)
						CompleteCoopHandEquipmentChange(*soldier, value.destinationSlot, NOTHING, MONEY);
					if (pile == 0 || CaptureOrdinaryInventoryObject(soldier->inventory()[value.destinationSlot]) != pile ||
						ResolveJa2TacticalEntity(value.soldier) != soldier)
						throw std::runtime_error("money was taken and did not arrive");
					return CommandDisposition::Applied;
				}
				catch (...)
				{
					MarkJa2TacticalWorldIntegrityFailure();
					throw;
				}
			}
			else if constexpr (
				std::is_same<Command, AuthoritativeTrapAnswerCommand>::value)
			{
				bool tooFewPoints = false;
				TacticalActor* const soldier = ResolveAuthoritativeTrapAnswer(value, tooFewPoints);
				if (!soldier) return CommandDisposition::Discard;
				try
				{
					const std::array<UINT16, 2> hands = CoopHandItems(*soldier);
					const INT32 item = static_cast<INT32>(value.item.slot);
					const bool owned = !value.mine && BelongsToSomebody(gWorldItems[item]);
					if (value.answer == AuthoritativeTrapTouch) (void)ReachForBoobyTrap(soldier, item);
					else if (!AnswerTrapForPlayer(soldier, item, value.mine, value.answer))
						return CommandDisposition::Discard;
					// An explosion does its harm in later frames; the merc is still here.
					if (ResolveJa2TacticalEntity(value.soldier) == soldier)
					{
						CompleteAutoPlacedHands(*soldier, hands);
						// Stock's pickup ends with this, whatever became of the item.
						if (owned) AwaitOwnerReaction(*soldier, value.grid);
					}
					if (!IsJa2TacticalWorldIntegrityValid() || gpItemPointer != nullptr)
						throw std::runtime_error("trap answer failed after mutation");
					return CommandDisposition::Applied;
				}
				catch (...)
				{
					MarkJa2TacticalWorldIntegrityFailure();
					throw;
				}
			}
			else if constexpr (
				std::is_same<Command, AuthoritativeFireAtTileCommand>::value)
			{
				TacticalActor* const soldier = ResolveAuthoritativeFireAtTile(value);
				if (!soldier || !BeginDedicatedCoopAttack(sequence, *soldier))
					return CommandDisposition::Discard;
				(void)TacticalActorRouteExecution::endHaltedRoute(*soldier);
				const INT8 previousAimTime = soldier->aiPlanning().aimTime();
				const INT8 previousShownAimTime = soldier->aiPlanning().shownAimTime();
				soldier->aiPlanning().aimTime() = ShotAimTime(*soldier, value.targetGrid, value.aimTime);
				soldier->aiPlanning().shownAimTime() = static_cast<INT8>(value.aimTime);
				OrderedFireControl control(*soldier, value.rounds, AIM_SHOT_RANDOM);
				// Stock's PickBurstLocations: a tile for each round, along the drag.
				std::array<std::int32_t, TacticalMaximumSpreadTiles> tiles{};
				if (FireControlModel::PickSpreadTiles(value.spread.data(), value.spreadCount,
						RepeatingRounds(*soldier, value.rounds), tiles) != 0)
					control.spreadOver(tiles);
				const INT32 result = HandleItemFromWeaponConfigurationCommand(
					soldier, value.targetGrid, value.targetLevel,
					StockAttackItem(*soldier), value.source, TacticalEventPolicy::LocalOnly);
				if (result != ITEM_HANDLE_OK)
				{
					AbandonDedicatedCoopAttack(sequence);
					soldier->aiPlanning().aimTime() = previousAimTime;
					soldier->aiPlanning().shownAimTime() = previousShownAimTime;
					return CommandDisposition::Discard;
				}
				control.keep();
				return CommandDisposition::Applied;
			}
			else if constexpr (
				std::is_same<Command, AuthoritativeUseHandItemCommand>::value)
			{
				HandItemUsePlan plan;
				TacticalActor* const soldier = ResolveAuthoritativeUseHandItem(value, plan);
				if (!soldier) return CommandDisposition::Discard;
				(void)TacticalActorRouteExecution::endHaltedRoute(*soldier);
				if (plan.kind == HandItemUseKind::DisarmWire)
				{
					// The wire goes to the merc at once, or blows up in later frames, as
					// after the answer to a trapped item.
					const std::array<UINT16, 2> hands = CoopHandItems(*soldier);
					if (!BeginHandItemUse(*soldier, plan, value.answer)) return CommandDisposition::Discard;
					try
					{
						if (ResolveJa2TacticalEntity(value.soldier) == soldier) CompleteAutoPlacedHands(*soldier, hands);
						if (!IsJa2TacticalWorldIntegrityValid() || gpItemPointer != nullptr)
							throw std::runtime_error("a disarmed wire failed after mutation");
					}
					catch (...)
					{
						MarkJa2TacticalWorldIntegrityFailure();
						throw;
					}
					return CommandDisposition::Applied;
				}
				return BeginHandItemUse(*soldier, plan, value.answer)
					? CommandDisposition::Applied : CommandDisposition::Discard;
			}
			else if constexpr (
				std::is_same<Command, AuthoritativeUseItemCommand>::value)
			{
				TacticalActor* const soldier = ResolveAuthoritativeUseItem(value);
				if (!soldier) return CommandDisposition::Discard;
				// The stock portrait drop. 2 is "not enough points" before any
				// change; a refusal (a merc who will not eat, a non-smoker) is the
				// stock outcome of the action and may have spoken a line.
				const BOOLEAN used = ApplyConsumable(soldier, &soldier->inventory()[value.slot], FALSE, TRUE);
				return used == 2 ? CommandDisposition::Discard : CommandDisposition::Applied;
			}
			else if constexpr (
				std::is_same<Command, AuthoritativeMeleeAttackCommand>::value)
			{
				TacticalActor* soldier = nullptr;
				TacticalActor* target = nullptr;
				MeleeStrikePlan plan;
				if (!ResolveAuthoritativeMeleeAttack(value, soldier, target, plan))
					return CommandDisposition::Discard;
				(void)target;
				const UINT16 weapon = DedicatedCoopMeleeWeapon(*soldier);
				const bool blade = Item[weapon].usItemClass == IC_BLADE;
				// Stock's walk-up: HandleItem gives the merc a pending strike and a
				// route to the action tile; the strike starts on arrival (Overhead),
				// where the attack tracker takes the native chain.
				const bool walkUp = plan.actionGrid != soldier->position().gridNo();
				if (walkUp ? !BeginDedicatedCoopMeleeApproach(sequence, *soldier, plan.strikeGrid, plan.direction)
					: !BeginDedicatedCoopAttack(sequence, *soldier))
					return CommandDisposition::Discard;
				(void)TacticalActorRouteExecution::endHaltedRoute(*soldier);
				const INT8 previousAimTime = soldier->aiPlanning().aimTime();
				const INT8 previousShownAimTime = soldier->aiPlanning().shownAimTime();
				const UINT8 previousAction = soldier->pendingAction().action();
				const UINT8 previousAnimCount = soldier->pendingAction().animationCount();
				const INT32 previousData2 = soldier->pendingAction().secondaryData();
				const INT8 previousData3 = soldier->pendingAction().tertiaryData();
				// The blow counts the whole aim and is charged for half of it. In real
				// time stock's click gives all the aim there is.
				const INT16 aim = static_cast<INT16>(2 * MeleeAimTime(value.aimed, blade));
				soldier->aiPlanning().aimTime() = IsJa2TacticalTurnBasedCombat() ? aim
					: static_cast<INT16>(AllowedAimingLevels(soldier, value.expectedTargetGrid));
				soldier->aiPlanning().shownAimTime() = static_cast<INT8>(aim);
				OrderedFireControl control(*soldier, 0, value.bodyPart);
				const INT32 result = HandleItemFromWeaponConfigurationCommand(
					soldier, value.expectedTargetGrid, value.expectedTargetLevel,
					weapon, value.source, TacticalEventPolicy::LocalOnly);
				const auto& pending = soldier->pendingAction();
				const bool routeStarted = soldier->pathing().pathIndex() < soldier->pathing().pathSize();
				const bool walking = result == ITEM_HANDLE_OK && routeStarted &&
					soldier->pathing().finalDestinationGrid() == plan.actionGrid &&
					pending.action() == (blade ? UINT8(MERC_KNIFEATTACK) : UINT8(MERC_PUNCH)) &&
					pending.secondaryData() == plan.strikeGrid && UINT8(pending.tertiaryData()) == plan.direction;
				if (result != ITEM_HANDLE_OK || (walkUp && !walking))
				{
					// HandleItem ignores a route that did not start; nothing moved
					// then, and stock's pending strike is put back as it was.
					if (walkUp && routeStarted)
					{
						MarkJa2TacticalWorldIntegrityFailure();
						throw std::runtime_error("authoritative melee walk-up started an unexpected route");
					}
					if (walkUp)
					{
						soldier->pendingAction().action() = previousAction;
						soldier->pendingAction().animationCount() = previousAnimCount;
						soldier->pendingAction().secondaryData() = previousData2;
						soldier->pendingAction().tertiaryData() = previousData3;
					}
					AbandonDedicatedCoopAttack(sequence);
					soldier->aiPlanning().aimTime() = previousAimTime;
					soldier->aiPlanning().shownAimTime() = previousShownAimTime;
					return CommandDisposition::Discard;
				}
				control.keep();
				return CommandDisposition::Applied;
			}
			else if constexpr (
				std::is_same<Command, AuthoritativeTraverseCommand>::value)
			{
				TacticalActorTraversal::PlayerTraversalChoice choice;
				TacticalActor* const soldier = ResolveAuthoritativeTraverse(value, choice);
				if (!soldier) return CommandDisposition::Discard;
				(void)TacticalActorRouteExecution::endHaltedRoute(*soldier);
				// The stock key dispatches its options in order until one starts.
				for (std::uint8_t option = 0; option < choice.count; ++option)
					if (BeginTraversal(*soldier, choice.kinds[option])) return CommandDisposition::Applied;
				return CommandDisposition::Discard;
			}
			else if constexpr (
				std::is_same<Command, AuthoritativeStealthCommand>::value)
			{
				TacticalActor* const soldier = ResolveAuthoritativeStealth(value);
				if (!soldier) return CommandDisposition::Discard;
				// What the stock ToggleStealthMode changes in the game; its panel
				// redraw and screen message are interface work.
				soldier->movement().setStealth(!value.expectedStealth);
				return CommandDisposition::Applied;
			}
			else if constexpr (std::is_same<Command, AuthoritativeMoveStackCommand>::value)
				return ExecuteStackMove(value);
			else if constexpr (std::is_same<Command, AuthoritativePickupPileCommand>::value)
				return ExecutePilePickup(value);
			else if constexpr (std::is_same<Command, AuthoritativeDetachItemCommand>::value)
				return ExecuteDetach(value);
			else if constexpr (std::is_same<Command, AuthoritativeReloadRobotCommand>::value)
				return ExecuteRobotReload(value);
			else if constexpr (std::is_same<Command, AuthoritativeItemBoxCommand>::value)
				return ExecuteItemBox(value);
			else if constexpr (
				std::is_same<Command, AuthoritativeAttachItemCommand>::value)
			{
				TacticalActor* const soldier = ResolveAuthoritativeAttachItem(value);
				if (!soldier) return CommandDisposition::Discard;
				OBJECTTYPE& source = soldier->inventory()[value.sourceSlot];
				OBJECTTYPE& target = soldier->inventory()[value.targetSlot];
				if (value.object != AnyStackObject && source.ubNumberOfObjects > 1) return AttachOneOfStack(value, *soldier);
				// Stock's reload charges its own points and leaves the old magazine in
				// the pocket the new one came from, or wherever it fits.
				if (OBJECTTYPE* const loaded = WeaponLoadedWith(*soldier, source, target))
					return ReloadGun(soldier, loaded, &source) ? CommandDisposition::Applied : CommandDisposition::Discard;
				// The stock attach either fits the object (the item box then charges
				// its AP) or fails its skill check and damages both: both are the
				// action. A refusal that changed nothing is a discard. No sound on a
				// dedicated server.
				if (target.AttachObject(soldier, &source, FALSE, 0, -1))
				{
					DeductPoints(soldier, value.expectedActionPointCost, 0);
					return CommandDisposition::Applied;
				}
				return CaptureOrdinaryInventoryObject(source) == value.sourceStateFingerprint &&
					CaptureOrdinaryInventoryObject(target) == value.targetStateFingerprint
					? CommandDisposition::Discard : CommandDisposition::Applied;
			}
			else if constexpr (
				std::is_same<Command, AuthoritativeWeaponModeCommand>::value)
			{
				TacticalActor* const soldier = ResolveAuthoritativeWeaponMode(value);
				if (!soldier) return CommandDisposition::Discard;
				ChangeWeaponMode(soldier);
				return CommandDisposition::Applied;
			}
			else if constexpr (
				std::is_same<Command, AuthoritativeScopeModeCommand>::value)
			{
				TacticalActor* const soldier = ResolveAuthoritativeScopeMode(value);
				if (!soldier) return CommandDisposition::Discard;
				ChangeScopeMode(soldier, NOWHERE);
				return CommandDisposition::Applied;
			}
			else if constexpr (
				std::is_same<Command, AuthoritativeDoorActionCommand>::value)
			{
				TacticalActor* soldier = nullptr;
				STRUCTURE* structure = nullptr;
				if (!ResolveAuthoritativeDoorAction(value, soldier, structure))
					return CommandDisposition::Discard;
				// Ending the walk clears the pending action, so it comes first.
				(void)TacticalActorRouteExecution::endHaltedRoute(*soldier);
				if (!StartInteractiveObject(value.object.grid, value.object.structureId, soldier, value.direction))
					return CommandDisposition::Discard;
				// Peer work is not reflected again (the co-op world snapshot carries it).
				soldier->runtime().worldObject.begin(false, soldier->identity().incarnation(),
					value.object.grid, value.object.structureId);
				switch (BeginDedicatedCoopDoorAction(*soldier, *structure, value.direction, value.handleCode))
				{
					case DedicatedCoopDoorActionStart::Started:
					case DedicatedCoopDoorActionStart::TrapNoticed:
						return CommandDisposition::Applied;
					case DedicatedCoopDoorActionStart::Refused:
						break;
				}
				soldier->runtime().worldObject.reset();
				soldier->pendingAction().reset();
				return CommandDisposition::Discard;
			}
			else if constexpr (
				std::is_same<Command,
					AuthoritativeDoorOpenCloseCommand>::value)
			{
				TacticalActor* soldier = nullptr;
				STRUCTURE* structure = nullptr;
				INT16 actionPointCost = 0;
				INT16 breathPointCost = 0;
				if (!ResolveAuthoritativeDoorOpenClose(
						value, soldier, structure, actionPointCost,
						breathPointCost))
					return CommandDisposition::Discard;
				(void)TacticalActorRouteExecution::endHaltedRoute(*soldier);
				STRUCTURE* resultingBase = nullptr;
				const bool desiredOpen = value.operation ==
					TacticalWorldObjectOperation::Open;
				// The noise belongs to the door as it was, so it is computed before
				// the partner swap. A sneaking merc rolls for a quiet door here,
				// after every check on the order has passed. Every observable noise
				// side effect waits until the mutation and its point cost have both
				// committed.
				const UINT8 doorNoise =
					DoorOpeningNoise(soldier, value.object.grid);
				const bool container = IsWorkingContainer(structure) || IsWorkingSwitch(structure);
				const ImmediateDoorOpenCloseResult changed = container ?
					TryHandleContainerOpenCloseImmediately(
						*soldier, value.object.grid,
						value.object.structureId, desiredOpen,
						resultingBase) :
					TryHandleDoorOpenCloseImmediately(
						*soldier, value.object.grid,
						value.object.structureId, desiredOpen,
						resultingBase);
				if (changed != ImmediateDoorOpenCloseResult::Applied ||
					!resultingBase)
					return CommandDisposition::Discard;

				DeductPoints(
					soldier, actionPointCost, breathPointCost);
				// A quiet door is no noise at all, as in stock; nobody interrupts it.
				if (doorNoise != 0)
					OurNoise(
						soldier->identity().id(), value.object.grid,
						soldier->position().level(),
						GetMapElement(soldier->position().gridNo()).ubTerrainID,
						doorNoise, NOISE_CREAKING);
				// Stock looks around after any door and after opening a container,
				// not after closing one (Soldier Ani.cpp, codes 494 and 495).
				if (container && !desiredOpen) return CommandDisposition::Applied;
				HandleSight(
					soldier,
					SIGHT_LOOK | SIGHT_RADIO | SIGHT_INTERRUPT);
				InitOpplistForDoorOpening();
				gubInterruptProvoker = soldier->identity().id();
				AllTeamsLookForAll(TRUE);
				HandleSystemNewAISituation(soldier, TRUE);
				return CommandDisposition::Applied;
			}
			else if constexpr (
				std::is_same<Command,
					SystemWorldObjectInteractionCommand>::value)
			{
				TacticalActor* soldier = ResolveLiveCommandActor(value.soldier);
				if (!soldier) return CommandDisposition::Discard;
				STRUCTURE* structure = ResolveLiveWorldObject(value.object);
				if (!structure ||
					!WorldObjectExpectationMatches(*soldier, *structure, value))
					return CommandDisposition::Discard;

				STRUCTURE* base = FindBaseStructure(structure);
				if (!base) return CommandDisposition::Discard;
				if (DOOR_STATUS* status = GetDoorStatus(base->sGridNo))
					if ((status->ubFlags & DOOR_BUSY) != 0)
						return CommandDisposition::Discard;
				DOOR* door = FindDoorInfoAtGridNo(base->sGridNo);
				if (value.origin == TacticalWorldObjectOrigin::Dialogue &&
					value.unlockBeforeInteraction != (door != nullptr))
					return CommandDisposition::Discard;
				if (value.operation == TacticalWorldObjectOperation::Unlock ||
					value.operation == TacticalWorldObjectOperation::Lock ||
					value.unlockBeforeInteraction)
				{
					if (!door) return CommandDisposition::Discard;
				}
				SoldierWorldObjectContinuationOwner continuationOwner =
					SoldierWorldObjectContinuationOwner::None;
				if (value.origin == TacticalWorldObjectOrigin::PendingAction)
					continuationOwner =
						soldier->runtime().worldObject.owner();
				else if (value.origin == TacticalWorldObjectOrigin::AiAction ||
					value.origin == TacticalWorldObjectOrigin::Dialogue)
					continuationOwner =
						SoldierWorldObjectContinuationOwner::ActorAction;
				else if (value.continuation ==
					TacticalWorldObjectContinuation::ResumePathAndCloseDoor)
					continuationOwner =
						SoldierWorldObjectContinuationOwner::PathRoute;

				// Every lookup, identity, route, point-cost and selected operation
				// check is complete before the first legacy mutation.
				if (value.origin != TacticalWorldObjectOrigin::PendingAction &&
					!StartInteractiveObject(
						value.object.grid, value.object.structureId,
						soldier, value.direction))
					return CommandDisposition::Discard;
				if (value.operation == TacticalWorldObjectOperation::Unlock ||
					value.operation == TacticalWorldObjectOperation::Lock)
					door->fLocked =
						value.operation == TacticalWorldObjectOperation::Lock
							? TRUE
							: FALSE;
				else if (value.unlockBeforeInteraction && door)
					door->fLocked = FALSE;

				soldier->runtime().worldObject.begin(
					ShouldReplicateWorldObjectCompletion(
						value.source, value.eventPolicy),
					soldier->identity().incarnation(), value.object.grid,
					value.object.structureId, continuationOwner);

				if (value.continuation ==
					TacticalWorldObjectContinuation::
						MarkDialogueApproachPending)
				{
					if (!TacticalActorRouteExecution::requestPath(
						*soldier, value.expectedDestinationGrid,
						value.movementMode,
						TacticalActorRouteExecution::PathOrigin::System,
						true,
						ShouldReplicateWorldObjectCompletion(
							value.source, value.eventPolicy)))
					{
						soldier->runtime().worldObject.reset();
						return CommandDisposition::Discard;
					}
					soldier->aiPlanning().action() =
						AI_ACTION_PENDING_ACTION;
					return CommandDisposition::Applied;
				}

				if (!InteractWithInteractiveObject(
						soldier, structure, value.direction))
				{
					soldier->runtime().worldObject.reset();
					return CommandDisposition::Discard;
				}
				if (value.origin ==
					TacticalWorldObjectOrigin::PendingAction)
					TacticalActorLongActions::cancel(*soldier, FALSE);
				if (value.continuation ==
					TacticalWorldObjectContinuation::
						ResumePathAndCloseDoor)
					soldier->schedule().beginDoorContinuation(
						value.object.grid);
				else if (value.continuation ==
					TacticalWorldObjectContinuation::
						MarkDialogueActionPending)
					soldier->aiPlanning().action() =
						AI_ACTION_PENDING_ACTION;
				return CommandDisposition::Applied;
			}
			else if constexpr (
				std::is_same<Command, ActivateWorldObjectCommand>::value)
			{
				TacticalActor* soldier = ResolveLiveCommandActor(value.soldier);
				if (!soldier || !CanBeginWorldObjectInteraction(*soldier))
					return CommandDisposition::Discard;
				STRUCTURE* structure = ResolveLiveWorldObject(value.object);
				if (!structure) return CommandDisposition::Discard;
				if (!StartInteractiveObject(
						value.object.grid, value.object.structureId,
						soldier, value.direction))
					return CommandDisposition::Discard;
				soldier->runtime().worldObject.begin(
					ShouldReplicateWorldObjectCompletion(
						value.source, TacticalEventPolicy::Replicated),
					soldier->identity().incarnation(), value.object.grid,
					value.object.structureId);
				if (!InteractWithInteractiveObject(
						soldier, structure, value.direction))
				{
					soldier->runtime().worldObject.reset();
					return CommandDisposition::Discard;
				}
				return CommandDisposition::Applied;
			}
			else if constexpr (
				std::is_same<Command, ApproachWorldObjectCommand>::value)
			{
				TacticalActor* soldier = ResolveLiveCommandActor(value.soldier);
				if (!soldier || !CanBeginWorldObjectInteraction(*soldier) ||
					!TacticalActorMobility::isValidMoveOrder(*soldier, value.movementMode))
					return CommandDisposition::Discard;
				STRUCTURE* structure = ResolveLiveWorldObject(value.object);
				if (!structure) return CommandDisposition::Discard;

				soldier->movement().mode() = value.movementMode;
				soldier->movement().setReverse(value.reverse);
				soldier->pendingAction().clearAction();
				if (!TacticalActorRouteExecution::requestPath(*soldier,
						value.destinationGrid, value.movementMode,
						TacticalActorRouteExecution::PathOrigin::PlayerUi,
						value.forceRestart,
						ShouldReplicateWorldObjectCompletion(
							value.source,
							TacticalEventPolicy::Replicated)))
					return CommandDisposition::Discard;
				if (!StartInteractiveObject(
						value.object.grid, value.object.structureId,
						soldier, value.direction))
					return CommandDisposition::Discard;
				soldier->runtime().worldObject.begin(
					ShouldReplicateWorldObjectCompletion(
						value.source, TacticalEventPolicy::Replicated),
					soldier->identity().incarnation(), value.object.grid,
					value.object.structureId);
				return CommandDisposition::Applied;
			}
			else if constexpr (
				std::is_same<Command, StartConversationCommand>::value)
			{
				TacticalActor* soldier = ResolveLiveCommandActor(value.soldier);
				TacticalActor* target = ResolveLiveCommandActor(value.target);
				if (!soldier || !target ||
					!IsValidConversationPair(*soldier, *target))
					return CommandDisposition::Discard;
				(void)TacticalActorInteractions::startConversation(
					*soldier,
					*target,
					false);
				return CommandDisposition::Applied;
			}
			else if constexpr (
				std::is_same<Command, ApproachConversationCommand>::value)
			{
				TacticalActor* soldier = ResolveLiveCommandActor(value.soldier);
				TacticalActor* target = ResolveLiveCommandActor(value.target);
				if (!soldier || !target ||
					!IsValidConversationPair(*soldier, *target) ||
					!TacticalActorMobility::isValidMoveOrder(*soldier, value.movementMode))
					return CommandDisposition::Discard;

				const UINT8 previousAction = soldier->pendingAction().action();
				const UINT32 previousData1 =
					soldier->pendingAction().primaryData();
				const INT32 previousData2 =
					soldier->pendingAction().secondaryData();
				const INT8 previousData3 =
					soldier->pendingAction().tertiaryData();
				const UINT32 previousData4 =
					soldier->pendingAction().quaternaryData();
				const UINT32 previousTargetIncarnation =
					soldier->runtime().pendingAction.targetIncarnation;
				const UINT8 previousAnimCount =
					soldier->pendingAction().animationCount();
				const UINT16 previousMovementMode =
					soldier->movement().mode();

				soldier->movement().mode() = value.movementMode;
				soldier->pendingAction().begin(MERC_TALK);
				soldier->pendingAction().primaryData() = value.target.slot;
				soldier->pendingAction().secondaryData() = 0;
				soldier->pendingAction().tertiaryData() = 0;
				soldier->pendingAction().quaternaryData() = 0;
				soldier->runtime().pendingAction.targetIncarnation =
					value.target.incarnation;
				soldier->pendingAction().resetAnimationCount();
				if (TacticalActorRouteExecution::requestPath(*soldier,
						value.destinationGrid, value.movementMode,
						TacticalActorRouteExecution::PathOrigin::PlayerUi,
						value.forceRestart))
					return CommandDisposition::Applied;

				soldier->pendingAction().action() = previousAction;
				soldier->pendingAction().primaryData() = previousData1;
				soldier->pendingAction().secondaryData() = previousData2;
				soldier->pendingAction().tertiaryData() = previousData3;
				soldier->pendingAction().quaternaryData() = previousData4;
				soldier->runtime().pendingAction.targetIncarnation =
					previousTargetIncarnation;
				soldier->pendingAction().animationCount() =
					previousAnimCount;
				soldier->movement().mode() = previousMovementMode;
				return CommandDisposition::Discard;
			}
			else if constexpr (
				std::is_same<Command, EnterVehicleCommand>::value)
			{
				TacticalActor* soldier = ResolveLiveCommandActor(value.soldier);
				TacticalActor* vehicle = ResolveLiveCommandActor(value.vehicle);
				if (!soldier || !vehicle ||
					!CanEnterCommandVehicle(
						*soldier, *vehicle, value.seatIndex))
					return CommandDisposition::Discard;
				const BOOLEAN entered =
					EnterVehicle(vehicle, soldier, value.seatIndex);
				UnSetUIBusy(soldier->identity().id());
				return entered
					? CommandDisposition::Applied
					: CommandDisposition::Discard;
			}
			else if constexpr (
				std::is_same<Command, ApproachVehicleCommand>::value)
			{
				TacticalActor* soldier = ResolveLiveCommandActor(value.soldier);
				TacticalActor* vehicle = ResolveLiveCommandActor(value.vehicle);
				if (!soldier || !vehicle ||
					!CanEnterCommandVehicle(
						*soldier, *vehicle, value.seatIndex) ||
					!TacticalActorMobility::isValidMoveOrder(*soldier, value.movementMode))
					return CommandDisposition::Discard;

				const UINT8 previousAction = soldier->pendingAction().action();
				const UINT32 previousData1 =
					soldier->pendingAction().primaryData();
				const INT32 previousData2 =
					soldier->pendingAction().secondaryData();
				const INT8 previousData3 =
					soldier->pendingAction().tertiaryData();
				const UINT32 previousData4 =
					soldier->pendingAction().quaternaryData();
				const UINT32 previousTargetIncarnation =
					soldier->runtime().pendingAction.targetIncarnation;
				const UINT8 previousAnimCount =
					soldier->pendingAction().animationCount();
				const UINT16 previousMovementMode =
					soldier->movement().mode();

				soldier->movement().mode() = value.movementMode;
				soldier->pendingAction().begin(MERC_ENTER_VEHICLE);
				soldier->pendingAction().primaryData() = 0;
				soldier->runtime().pendingAction.targetIncarnation =
					value.vehicle.incarnation;
				// The old field held a grid. All production scheduling now
				// stores the vehicle slot so completion can resolve the exact
				// incarnation even if the target moves.
				soldier->pendingAction().secondaryData() = value.vehicle.slot;
				soldier->pendingAction().tertiaryData() = value.direction;
				soldier->pendingAction().quaternaryData() = value.seatIndex;
				soldier->pendingAction().resetAnimationCount();
				if (TacticalActorRouteExecution::requestPath(*soldier,
						value.destinationGrid, value.movementMode,
						TacticalActorRouteExecution::PathOrigin::TeamAwareUi,
						value.forceRestart))
					return CommandDisposition::Applied;

				soldier->pendingAction().action() = previousAction;
				soldier->pendingAction().primaryData() = previousData1;
				soldier->pendingAction().secondaryData() = previousData2;
				soldier->pendingAction().tertiaryData() = previousData3;
				soldier->pendingAction().quaternaryData() = previousData4;
				soldier->runtime().pendingAction.targetIncarnation =
					previousTargetIncarnation;
				soldier->pendingAction().animationCount() =
					previousAnimCount;
				soldier->movement().mode() = previousMovementMode;
				return CommandDisposition::Discard;
			}
			else if constexpr (
				std::is_same<Command, PickupWorldItemCommand>::value)
			{
				TacticalActor* soldier = ResolveLiveCommandActor(value.soldier);
				if (!soldier) return CommandDisposition::Discard;

				INT32 itemIndex = NOTHING;
				std::uint32_t targetIncarnation = 0;
				if (value.kind ==
					TacticalWorldItemPickupKind::SpecificItem)
				{
					WORLDITEM* item =
						ResolveJa2TacticalWorldItem(value.item);
					if (!item || item->sGridNo != value.grid ||
						item->ubLevel != soldier->position().level() ||
						item->bRenderZHeightAboveLevel !=
							value.renderHeight)
						return CommandDisposition::Discard;
					itemIndex = static_cast<INT32>(value.item.slot);
					targetIncarnation = value.item.incarnation;
				}

				SoldierPickupItem(
					soldier, itemIndex, value.grid, value.renderHeight,
					targetIncarnation);
				return CommandDisposition::Applied;
			}
			else if constexpr (
				std::is_same<Command, StealFromActorCommand>::value)
			{
				TacticalActor* soldier = ResolveLiveCommandActor(value.soldier);
				TacticalActor* target = ResolveLiveCommandActor(value.target);
				if (!soldier || !target ||
					!IsAtIssuedTacticalPosition(
						*target, value.targetGrid, value.targetLevel))
					return CommandDisposition::Discard;
				return MercStealFromMerc(soldier, target)
					? CommandDisposition::Applied
					: CommandDisposition::Discard;
			}
			else if constexpr (
				std::is_same<Command, ExchangePositionsCommand>::value)
			{
				TacticalActor* soldier = ResolveLiveCommandActor(value.soldier);
				TacticalActor* target = ResolveLiveCommandActor(value.target);
				if (!soldier || !target ||
					!CanExecutePositionExchange(*soldier, *target, value) ||
					!SwapMercPositions(soldier, target))
					return CommandDisposition::Discard;
				DeductPoints(
					soldier, APBPConstants[AP_EXCHANGE_PLACES], 0);
				DeductPoints(
					target, APBPConstants[AP_EXCHANGE_PLACES], 0);
				return CommandDisposition::Applied;
			}
			else
			{
				return CommandDisposition::Discard;
			}
		}, command);
	}

	void SynchronizeExecutedCommandActors(
		const SimulationCommand& command,
		CommandDisposition disposition) noexcept
	{
		if (disposition != CommandDisposition::Applied ||
			command.valueless_by_exception())
			return;
		std::visit([](const auto& value) noexcept {
			using Command = typename std::decay<decltype(value)>::type;
			if constexpr (
				std::is_same<Command, BulkReloadWeaponsCommand>::value)
			{
				if (value.soldierCount > TacticalBulkReloadActorCapacity) return;
				for (std::size_t index = 0; index < value.soldierCount; ++index)
					if (TacticalActor* soldier =
						ResolveLiveCommandActor(value.soldiers[index]))
						(void)SynchronizeJa2TacticalEntityState(*soldier);
			}
			else if constexpr (
				std::is_same<Command, ApplyWeaponConfigurationCommand>::value)
			{
				if (TacticalActor* soldier =
					ResolveWeaponConfigurationActor(value.soldier))
					(void)SynchronizeJa2TacticalEntityState(*soldier);
				if (value.continuation ==
						TacticalWeaponConfigurationContinuation::
							BeginFriendlyRetaliation)
					if (TacticalActor* target =
						ResolveLiveCommandActor(value.target))
						(void)SynchronizeJa2TacticalEntityState(*target);
			}
			else if constexpr (
				!std::is_same<Command, EndTurnCommand>::value &&
				!std::is_same<Command, SynchronizeTurnCommand>::value)
			{
				if (TacticalActor* soldier =
					ResolveLiveCommandActor(value.soldier))
					(void)SynchronizeJa2TacticalEntityState(*soldier);

				if constexpr (
					std::is_same<Command, StartConversationCommand>::value ||
					std::is_same<Command, ApproachConversationCommand>::value ||
					std::is_same<Command, StealFromActorCommand>::value ||
					std::is_same<Command, ExchangePositionsCommand>::value ||
					std::is_same<Command, TransferInventoryItemCommand>::value)
				{
					if (TacticalActor* target =
						ResolveLiveCommandActor(value.target))
						(void)SynchronizeJa2TacticalEntityState(*target);
				}
				else if constexpr (
					std::is_same<Command, EnterVehicleCommand>::value ||
					std::is_same<Command, ApproachVehicleCommand>::value)
				{
					if (TacticalActor* vehicle =
						ResolveLiveCommandActor(value.vehicle))
						(void)SynchronizeJa2TacticalEntityState(*vehicle);
				}
			}
		}, command);
	}

	class Ja2SimulationCommandExecutor final
		: public SimulationCommandExecutor
	{
	public:
		CommandDisposition execute(
			const SimulationCommand& command,
			std::uint64_t,
			std::uint64_t sequence) override
		{
			const SimulationCommandSource source = std::visit(
				[](const auto& value) noexcept { return value.source; },
				command);
			const ScopedSimulationCommandExecutionContext executionContext{
				source};
			const CommandDisposition disposition =
				ExecuteSimulationCommand(command, sequence);
			SynchronizeExecutedCommandActors(command, disposition);
			return disposition;
		}
	};

	SimulationCommandExecutor& ApplicationSimulationCommandExecutor()
	{
		static Ja2SimulationCommandExecutor executor;
		return executor;
	}

	class FanOutSimulationCommandExecutionSink final
		: public SimulationCommandExecutionSink
	{
	public:
		FanOutSimulationCommandExecutionSink(
			SimulationCommandExecutionSink* first,
			SimulationCommandExecutionSink* second) noexcept
			: first_(first),
			  second_(second != first ? second : nullptr)
		{
		}

		explicit operator bool() const noexcept
		{
			return first_ || second_;
		}

		void commandProcessed(
			const SimulationCommand& command,
			std::uint64_t tick,
			std::uint64_t sequence,
			CommandDisposition disposition) noexcept override
		{
			if (first_)
			{
				try
				{
					first_->commandProcessed(
						command, tick, sequence, disposition);
				}
				catch (...)
				{
				}
			}
			if (second_)
			{
				try
				{
					second_->commandProcessed(
						command, tick, sequence, disposition);
				}
				catch (...)
				{
				}
			}
		}

	private:
		SimulationCommandExecutionSink* first_;
		SimulationCommandExecutionSink* second_;
	};

	template<typename Process>
	auto ExecuteSimulationCommands(
		Process&& process, SimulationCommandExecutionSink* sink = nullptr)
	{
		GameContext& game = GetGameContext();
		FanOutSimulationCommandExecutionSink observer{
			ApplicationExecutionSink(), sink};
		return process(game.runtime(), observer ? &observer : nullptr);
	}

	ExpectedCommandProcessingResult ExecuteExpectedSimulationCommand(
		std::uint64_t tick, std::uint64_t sequence)
	{
		return ExecuteSimulationCommands(
			[tick, sequence](
				auto& runtime,
				SimulationCommandExecutionSink* observer) {
				return runtime.executeExpectedCommandThrough(
					tick, sequence, observer);
			});
	}
}

bool IsReplaySimulationCommandExecutionActive() noexcept
{
	const SimulationCommandExecutionContext& context =
		CurrentExecutionContext();
	return context.active &&
		context.source == SimulationCommandSource::Replay;
}

bool HasPendingReplayPathTraversalCommand(
	TacticalEntityId actor) noexcept
{
	if (!actor.valid()) return false;
	return GetGameContext().commands().containsIf(
		[actor](const ScheduledCommand<SimulationCommand>& entry) noexcept {
			const TraverseObstacleCommand* traversal =
				std::get_if<TraverseObstacleCommand>(&entry.command);
			return traversal && traversal->soldier == actor &&
				traversal->source == SimulationCommandSource::Replay &&
				traversal->origin ==
					TacticalTraversalOrigin::PathCompletion;
		});
}

bool HasPendingReplayWorldObjectInteractionCommand(
	TacticalEntityId actor,
	TacticalWorldObjectOrigin origin) noexcept
{
	if (!actor.valid() || !IsValidTacticalWorldObjectOrigin(origin))
		return false;
	return GetGameContext().commands().containsIf(
		[actor, origin](
			const ScheduledCommand<SimulationCommand>& entry) noexcept {
			const SystemWorldObjectInteractionCommand* interaction =
				std::get_if<SystemWorldObjectInteractionCommand>(
					&entry.command);
			return interaction && interaction->soldier == actor &&
				interaction->source == SimulationCommandSource::Replay &&
				interaction->origin == origin;
		});
}

bool BindJa2SimulationCommandExecutor(GameContext& game) noexcept
{
	return game.runtime().bindSimulationCommandExecutor(
		ApplicationSimulationCommandExecutor());
}

bool PrepareAimedFirearmAttackCommand(
	TacticalEntityId actor,
	TacticalEntityId target,
	std::uint8_t aimTime,
	AimedFirearmAttackCommand& output,
	std::uint8_t rounds,
	std::uint8_t bodyPart) noexcept
{
	if (!actor.valid() || !target.valid() || actor == target ||
		aimTime > TacticalMaximumAimedFirearmAimTime ||
		rounds > TacticalMaximumAutofireRounds || bodyPart > TacticalMaximumAimedBodyPart)
		return false;
	TacticalActor* const liveTarget = ResolveLiveCommandActor(target);
	TacticalActor* const liveActor = ResolveLiveCommandActor(actor);
	if (!liveActor || !liveTarget) return false;

	AimedFirearmAttackCommand prepared{
		actor,
		target,
		liveTarget->position().gridNo(),
		liveTarget->position().level(),
		aimTime,
		liveActor->inventory()[HANDPOS].usItem,
		SimulationCommandSource::NetworkPeer,
		rounds != 0 ? rounds : ProposedAutofireRounds(*liveActor, liveTarget->position().gridNo(), aimTime),
		bodyPart};
	TacticalActor* checkedActor = nullptr;
	TacticalActor* checkedTarget = nullptr;
	if (!ResolveAimedFirearmAttack(
			prepared, checkedActor, checkedTarget) ||
		checkedActor != liveActor || checkedTarget != liveTarget)
		return false;
	output = prepared;
	return true;
}

bool PreviewTacticalMove(TacticalEntityId actor, std::int32_t destination, std::uint16_t movementMode,
	TacticalMovePreview& output) noexcept
{
	output = {};
	if (!actor.valid() || destination < 0 || !IsJa2TacticalWorldLoaded()) return false;
	// A preview never moves the campaign's random numbers.
	ScopedReconstructionRandom privateRandom;
	if (!privateRandom.active()) return false;
	TacticalActor* const mover = ResolveLiveCommandActor(actor);
	if (!mover || TileIsOutOfBounds(destination) || destination == mover->position().gridNo() ||
		!TacticalActorMobility::isValidMoveOrder(*mover, movementMode))
		return true;
	INT16 cost = 0;
	if (!PreviewPlotPathCost(*mover, destination, movementMode, cost)) return true;
	output.computed = true;
	output.actionPointCost = cost;
	output.actionPointsAvailable = mover->actionPoints().current();
	output.possible = cost <= output.actionPointsAvailable;
	return true;
}

bool PreviewTacticalDoorMenu(TacticalEntityId actor, std::int32_t doorGrid,
	TacticalDoorMenuPreview& output) noexcept
{
	output = {};
	if (!actor.valid() || doorGrid < 0 || !IsJa2TacticalWorldLoaded()) return false;
	TacticalActor* const merc = ResolveLiveCommandActor(actor);
	if (!merc || TileIsOutOfBounds(doorGrid)) return true;
	try
	{
		std::uint8_t available = 0;
		for (UINT8 code = HANDLE_DOOR_EXAMINE; code <= HANDLE_DOOR_CROWBAR; ++code)
			if (DoorMenuActionAvailable(merc, code, FALSE))
				available = static_cast<std::uint8_t>(available | (1u << (code - HANDLE_DOOR_EXAMINE)));
		output.computed = true;
		output.available = available;
		output.actionPointsAvailable = merc->actionPoints().current();
	}
	catch (...) { output = {}; }
	return true;
}

TacticalFirstAidRefusal TacticalFirstAidClickRefusal(TacticalEntityId medic, TacticalEntityId patient,
	bool& surgery) noexcept
{
	surgery = false;
	TacticalActor* const liveMedic = ResolveLiveCommandActor(medic);
	const TacticalActor* const livePatient = ResolveLiveCommandActor(patient);
	return liveMedic && livePatient ? StockFirstAidClickRefusal(*liveMedic, *livePatient, surgery)
		: TacticalFirstAidRefusal::CannotTreat;
}

bool PreviewTacticalFirstAid(TacticalEntityId medic, TacticalEntityId patient,
	TacticalFirstAidPreview& output) noexcept
{
	output = {};
	if (!medic.valid() || !patient.valid() || !IsJa2TacticalWorldLoaded()) return false;
	// A preview never moves the campaign's random numbers.
	ScopedReconstructionRandom privateRandom;
	if (!privateRandom.active()) return false;
	TacticalActor* const liveMedic = ResolveLiveCommandActor(medic);
	TacticalActor* const livePatient = ResolveLiveCommandActor(patient);
	if (!liveMedic || !livePatient || !gubWorldMovementCosts ||
		!liveMedic->roster().active() || !liveMedic->roster().inSector() ||
		!livePatient->roster().active() || !livePatient->roster().inSector() ||
		livePatient->vitals().health() <= 0 ||
		liveMedic->roster().team() != gbPlayerNum || livePatient->roster().team() != gbPlayerNum ||
		liveMedic->inventory().size() <= HANDPOS ||
		TileIsOutOfBounds(liveMedic->position().gridNo()) || TileIsOutOfBounds(livePatient->position().gridNo()) ||
		liveMedic->position().level() < FIRST_LEVEL || liveMedic->position().level() > SECOND_LEVEL ||
		livePatient->position().level() != liveMedic->position().level())
		return true;
	// Stock's click refuses first in UIMouseOnValidAttackLocation; what only
	// the authority refuses is left to it (computed stays false).
	bool surgery = false;
	const TacticalFirstAidRefusal refusal = StockFirstAidClickRefusal(*liveMedic, *livePatient, surgery);
	if (refusal == TacticalFirstAidRefusal::None &&
		(surgery || !FirstAidPairAdmissible(*liveMedic, *livePatient) ||
			CaptureFirstAidKitStateFingerprint(*liveMedic) == 0))
		return true;
	// Stock's cursor (DrawUIMovementPath, MOVEUI_TARGET_MERCSFORAID): its
	// action tile, the begin, the walk there and the turn to the patient.
	UINT8 direction = 0;
	INT32 treated = NOWHERE;
	INT16 walk = 0, turn = 0;
	const INT32 actionGrid =
		FindFirstAidActionGrid(*liveMedic, livePatient->position().gridNo(), direction, treated, walk, &turn);
	output.computed = true;
	output.refusal = refusal;
	output.actionPointsAvailable = liveMedic->actionPoints().current();
	if (TileIsOutOfBounds(actionGrid) ||
		WhoIsThere2(treated, livePatient->position().level()) != livePatient->identity().id())
	{
		// HandleItem: no tile, no first aid, and nothing said.
		if (refusal == TacticalFirstAidRefusal::None) output.refusal = TacticalFirstAidRefusal::NoWay;
		return true;
	}
	// Nobody kneels in water; stock's line for a patient who can't be treated here.
	if (refusal == TacticalFirstAidRefusal::None &&
		(actionGrid == liveMedic->position().gridNo() ? !FirstAidStancePossible(*liveMedic, *livePatient, direction) :
			Water(actionGrid, liveMedic->position().level()) != FALSE))
	{
		output.refusal = TacticalFirstAidRefusal::CannotTreat;
		return true;
	}
	const INT32 begin = TacticalActorMedicalSession::beginActionPointCost(*liveMedic);
	const INT32 cost = begin + walk + turn;
	if (begin < 0 || turn < 0 || cost > INT16_MAX)
	{
		output = {};
		return true;
	}
	output.priced = true;
	output.actionPointCost = static_cast<INT16>(cost);
	// HandleItem's check before the walk: the begin and the walk, no turn.
	if (refusal == TacticalFirstAidRefusal::None &&
		!EnoughPoints(liveMedic, static_cast<INT16>(begin + walk), 0, FALSE))
		output.refusal = TacticalFirstAidRefusal::TooFewPoints;
	return true;
}

bool PreviewTacticalHandItem(TacticalEntityId actor, std::int32_t grid, std::int8_t level,
	TacticalHandItemPreview& output) noexcept
{
	output = {};
	if (!actor.valid() || grid < 0 || level < FIRST_LEVEL || level > SECOND_LEVEL || !IsJa2TacticalWorldLoaded())
		return false;
	// A preview never moves the campaign's random numbers.
	ScopedReconstructionRandom privateRandom;
	if (!privateRandom.active()) return false;
	TacticalActor* const merc = ResolveLiveCommandActor(actor);
	if (!merc || !gubWorldMovementCosts || !merc->roster().active() || !merc->roster().inSector() ||
		merc->roster().team() != gbPlayerNum || merc->inventory().size() <= HANDPOS ||
		TileIsOutOfBounds(merc->position().gridNo()) || TileIsOutOfBounds(grid) ||
		merc->position().level() < FIRST_LEVEL || merc->position().level() > SECOND_LEVEL)
		return true;
	const HandItemUsePlan plan = PlanHandItemUse(*merc, grid, level);
	output.computed = true;
	output.useful = plan.result == HandItemUseResult::Ready || plan.result == HandItemUseResult::Walk ||
		plan.result == HandItemUseResult::TooFewPoints;
	output.actionPointCost = output.useful ? plan.cost : 0;
	output.actionPointsAvailable = static_cast<std::int16_t>(std::max<INT32>(0, merc->actionPoints().current()));
	return true;
}

bool PreviewAimedFirearmAttack(
	TacticalEntityId actor,
	TacticalEntityId target,
	std::uint8_t aimTime,
	AimedFirearmAttackPreview& output,
	const TacticalShotDetails& details) noexcept
{
	output = {};
	const bool atTile = !target.valid();
	const bool highestAim = aimTime == TacticalHighestPayableAim;
	if (highestAim) aimTime = 0;
	if (!actor.valid() || actor == target || aimTime > TacticalMaximumAimedFirearmAimTime ||
		details.rounds > TacticalMaximumAutofireRounds || details.bodyPart > TacticalMaximumAimedBodyPart ||
		(atTile && (details.tile < 0 || (details.level != 0 && details.level != 1))) || !IsJa2TacticalWorldLoaded())
		return false;
	// A preview never moves the campaign's random numbers.
	ScopedReconstructionRandom privateRandom;
	if (!privateRandom.active()) return false;
	TacticalActor* const shooter = ResolveLiveCommandActor(actor);
	TacticalActor* const aimed = atTile ? nullptr : ResolveLiveCommandActor(target);
	if (!shooter || (!atTile && !aimed) || shooter->inventory().size() <= HANDPOS ||
		shooter->attackSelection().hand() != HANDPOS) return true;
	if (aimed && LostFromSight(*shooter, *aimed)) return true;
	const OBJECTTYPE& hand = shooter->inventory()[HANDPOS];
	const INT32 grid = atTile ? details.tile : aimed->position().gridNo();
	const INT8 level = atTile ? details.level : aimed->position().level();
	if (!hand.exists() || !IsDedicatedCoopAimedWeapon(hand.usItem) || TileIsOutOfBounds(grid) ||
		(atTile && grid == shooter->position().gridNo())) return true;
	aimTime = ShotAimTime(*shooter, grid, aimTime);
	AimedFirearmAttackPreview preview;
	const INT8 mode = shooter->attackSelection().weaponMode();
	const bool fullAuto = FireControlModel::FullAutoMode(mode);
	const std::uint8_t wanted = !fullAuto ? 0 : details.rounds != 0 ? details.rounds
		: ProposedAutofireRounds(*shooter, grid, aimTime);
	OrderedFireControl control(*shooter, wanted, details.bodyPart);
	const UINT8 allowedAim = AllowedAimingLevels(shooter, grid);
	if (highestAim && IsJa2TacticalTurnBasedCombat())
	{
		// HandleActivatedTargetCursor (TOPTION_ALT_START_AIM): the rounds of full auto are
		// counted without aim, and the aim comes down until the merc can pay it with them.
		const auto enough = CanPay(*shooter);
		if (fullAuto) shooter->fireControl().autofireShots() = static_cast<UINT8>(FireControlModel::AffordedRounds(
			wanted, LoadedAutofireRounds(*shooter), AutofirePrice(*shooter, grid, 0), enough));
		aimTime = (std::min)(allowedAim, TacticalMaximumAimedFirearmAimTime);
		while (aimTime > 0 && !enough(CalcTotalAPsToAttack(shooter, grid, TRUE, static_cast<INT16>(aimTime)))) --aimTime;
	}
	preview.rounds = 1;
	if (fullAuto)
	{
		// Stock's cursor lowers the count to what the merc can pay, and steps by
		// what one more point buys.
		const int loaded = LoadedAutofireRounds(*shooter);
		const auto price = AutofirePrice(*shooter, grid, static_cast<INT16>(aimTime));
		const auto enough = CanPay(*shooter);
		const int rounds = FireControlModel::AffordedRounds(wanted, loaded, price, enough);
		const FireControlModel::RoundsStep more = FireControlModel::MoreRounds(rounds, loaded, price, enough);
		preview.rounds = static_cast<std::uint8_t>(rounds);
		preview.moreRounds = static_cast<std::uint8_t>(more.rounds);
		preview.moreIsLast = more.last;
		preview.fewerRounds = static_cast<std::uint8_t>(FireControlModel::FewerRounds(rounds, price));
		preview.loadedRounds = static_cast<std::uint8_t>(loaded);
		shooter->fireControl().autofireShots() = preview.rounds;
	}
	else if (FireControlModel::BurstMode(mode))
		preview.rounds = static_cast<std::uint8_t>((std::min)(RepeatingRounds(*shooter, 0),
			std::size_t{TacticalMaximumAutofireRounds}));
	// The cost exactly as the shot's own checks compute it.
	const INT16 cost = CalcTotalAPsToAttack(shooter, grid, TRUE, static_cast<INT16>(aimTime));
	if (cost < 0) return true;
	// The chance as stock's own readout computes it (DisplayCover.cpp): the
	// weapon actually used and the target's level set, restored afterwards,
	// and the approximation a player sees when INACCURATE_CTH_READOUT is on.
	const INT8 previousLevel = shooter->targeting().level();
	const UINT16 previousWeapon = shooter->attackSelection().weapon();
	OBJECTTYPE* const used = TacticalActorEquipment::usedWeapon(*shooter, &shooter->inventory()[HANDPOS]);
	shooter->attackSelection().weapon() = used != nullptr ? used->usItem : hand.usItem;
	shooter->targeting().level() = level;
	const auto chanceNow = [shooter, grid, aimTime, mode]() noexcept {
		// UseLauncher rolls for a grenade as for a throw, at the torso.
		UINT32 chance = IsAttachedLauncherWeaponMode(mode)
			? CalcThrownChanceToHit(shooter, grid, static_cast<INT16>(aimTime), AIM_SHOT_TORSO)
			: Item[shooter->attackSelection().weapon()].usItemClass == IC_THROWING_KNIFE
			? CalcThrownChanceToHit(shooter, grid, static_cast<INT16>(aimTime), shooter->attackSelection().shotLocation())
			: CalcChanceToHitGun(shooter, grid, static_cast<INT16>(aimTime), shooter->attackSelection().shotLocation());
		if (gGameExternalOptions.fApproximateCTH) chance = ChanceToHitApproximation(shooter, chance);
		return static_cast<std::uint8_t>(chance > 100 ? 100 : chance);
	};
	preview.chanceToHit = chanceNow();
	preview.chances[0] = preview.chanceToHit;
	preview.chanceCount = 1;
	// Stock's bars for the later rounds count the burst on for the penalty each
	// round adds: every round of a burst, or the last one of full auto.
	const INT8 burst = shooter->fireControl().burstCounter();
	const UINT8 bars = gGameExternalOptions.ubNewCTHBars;
	if (fullAuto)
	{
		preview.chanceCount = bars == 1 || bars == 3 ? 2 : 0;
		if (preview.chanceCount == 2)
		{
			shooter->fireControl().burstCounter() = static_cast<INT8>(preview.rounds);
			preview.chances[1] = chanceNow();
		}
		else preview.chances[0] = 0;
	}
	else if (bars == 1 || bars == 2)
		for (; preview.chanceCount < preview.rounds && preview.chanceCount < preview.chances.size(); ++preview.chanceCount)
		{
			shooter->fireControl().burstCounter()++;
			preview.chances[preview.chanceCount] = chanceNow();
		}
	shooter->fireControl().burstCounter() = burst;
	shooter->targeting().level() = previousLevel;
	shooter->attackSelection().weapon() = previousWeapon;
	const std::uint8_t ordered = fullAuto ? preview.rounds : 0;
	if (atTile)
	{
		AuthoritativeFireAtTileCommand prepared;
		preview.possible = PrepareAuthoritativeFireAtTileCommand(actor, grid, level, aimTime, prepared, ordered);
	}
	else
	{
		AimedFirearmAttackCommand prepared;
		preview.possible = PrepareAimedFirearmAttackCommand(actor, target, aimTime, prepared, ordered, details.bodyPart);
	}
	preview.computed = true;
	preview.actionPointCost = cost;
	preview.actionPointsAvailable = static_cast<std::int16_t>(std::max<INT32>(0, shooter->actionPoints().current()));
	preview.maximumAim = (std::min)(allowedAim, TacticalMaximumAimedFirearmAimTime);
	preview.aim = aimTime;
	output = preview;
	return true;
}

bool PreviewMeleeAttack(
	TacticalEntityId actor,
	TacticalEntityId target,
	bool aimed,
	std::uint8_t bodyPart,
	AimedFirearmAttackPreview& output) noexcept
{
	output = {};
	if (!actor.valid() || !target.valid() || actor == target || bodyPart > TacticalMaximumAimedBodyPart ||
		!IsJa2TacticalWorldLoaded())
		return false;
	// A preview never moves the campaign's random numbers.
	ScopedReconstructionRandom privateRandom;
	if (!privateRandom.active()) return false;
	TacticalActor* const attacker = ResolveLiveCommandActor(actor);
	TacticalActor* const victim = ResolveLiveCommandActor(target);
	if (!attacker || !victim || attacker->inventory().size() <= HANDPOS || LostFromSight(*attacker, *victim)) return true;
	const UINT16 item = DedicatedCoopMeleeWeapon(*attacker);
	if (item >= MAXITEMS) return true;
	const bool blade = Item[item].usItemClass == IC_BLADE;
	UINT8 direction = 0;
	INT32 strikeGrid = NOWHERE;
	INT16 cost = 0;
	if (TileIsOutOfBounds(FindMeleeActionGrid(*attacker, victim->position().gridNo(), blade, direction, strikeGrid,
			cost, MeleeAimTime(aimed, blade))) || cost <= 0)
		return true;
	AuthoritativeMeleeAttackCommand prepared;
	output.possible = PrepareAuthoritativeMeleeAttackCommand(actor, target, prepared, aimed, bodyPart);
	output.computed = true;
	output.actionPointCost = cost;
	output.actionPointsAvailable = static_cast<std::int16_t>(std::max<INT32>(0, attacker->actionPoints().current()));
	output.maximumAim = 1;
	output.aim = aimed ? 1 : 0;
	return true;
}

std::uint64_t CaptureInventorySwapObjectState(TacticalEntityId actor, std::uint8_t slot) noexcept
{
	const TacticalActor* const live = ResolveJa2TacticalEntity(actor);
	return live && slot < live->inventory().size()
		? CaptureOrdinaryInventoryObject(live->inventory()[slot]) : 0;
}

bool PrepareReloadWeaponCommand(
	TacticalEntityId actor,
	ReloadWeaponCommand& output) noexcept
{
	if (!actor.valid()) return false;
	ReloadWeaponCommand prepared{
		actor, true, SimulationCommandSource::NetworkPeer,
		TacticalCommandAuthorityPolicy::DedicatedCoop};
	TacticalActor* checkedActor = nullptr;
	if (!ResolveAuthoritativeReload(prepared, checkedActor) ||
		checkedActor == nullptr)
		return false;
	output = prepared;
	return true;
}

bool PrepareBeginFirstAidCommand(TacticalEntityId actor,
	TacticalEntityId target, BeginFirstAidCommand& output) noexcept
{
	if (!actor.valid() || !target.valid()) return false;
	TacticalActor* const medic = ResolveLiveCommandActor(actor);
	TacticalActor* const patient = ResolveLiveCommandActor(target);
	const Ja2TacticalTurnIdentity identity =
		GetJa2TacticalWorldAdapter().liveTurnIdentity();
	if (!medic || !patient || !identity ||
		medic->identity().bodyType() > REGFEMALE ||
		medic->inventory().size() <= HANDPOS || !gubWorldMovementCosts ||
		TileIsOutOfBounds(medic->position().gridNo()) ||
		TileIsOutOfBounds(patient->position().gridNo()) ||
		medic->position().level() < FIRST_LEVEL ||
		medic->position().level() > SECOND_LEVEL ||
		patient->position().level() != medic->position().level() ||
		!FirstAidStartPoseReady(*medic) || !FirstAidPatientReady(*patient)) return false;
	BeginFirstAidCommand prepared;
	prepared.soldier = actor;
	prepared.target = target;
	prepared.expectedWorldGeneration = identity.worldGeneration;
	prepared.expectedTurnSerial = identity.serial;
	prepared.expectedActorGrid = medic->position().gridNo();
	prepared.expectedTargetGrid = patient->position().gridNo();
	prepared.expectedLevel = medic->position().level();
	prepared.expectedAnimationState = medic->animationPlayback().state();
	prepared.expectedTargetAnimationState = patient->animationPlayback().state();
	prepared.expectedHandItem = medic->inventory()[HANDPOS].usItem;
	prepared.expectedKitStateFingerprint = CaptureFirstAidKitStateFingerprint(*medic);
	if (prepared.expectedKitStateFingerprint == 0) return false;
	prepared.expectedActionPointCost = TacticalActorMedicalSession::beginActionPointCost(*medic);
	if (!ResolveFirstAidActionTile(*medic, *patient, prepared.direction))
		return false;
	TacticalActor* checkedMedic = nullptr;
	TacticalActor* checkedPatient = nullptr;
	if (!ResolveBeginFirstAid(prepared, checkedMedic, checkedPatient)) return false;
	output = prepared;
	return true;
}

bool PrepareSwapInventorySlotsCommand(TacticalEntityId actor,
	std::uint8_t sourceSlot, std::uint8_t destinationSlot,
	SwapInventorySlotsCommand& output) noexcept
{
	SwapInventorySlotsCommand prepared;
	prepared.soldier = actor; prepared.sourceSlot = sourceSlot; prepared.destinationSlot = destinationSlot;
	try
	{
		TacticalActor* const live = ResolveLiveCommandActor(actor);
		const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!live || !identity || live->inventory().size() != NUM_INV_SLOTS ||
			!IsSupportedInventorySwapSlot(sourceSlot) || !IsSupportedInventorySwapSlot(destinationSlot) ||
			sourceSlot == destinationSlot)
		{
			TraceInventorySwapFailure("prepare.input", prepared, live);
			return false;
		}
		prepared.soldier = actor;
		prepared.sourceSlot = sourceSlot;
		prepared.destinationSlot = destinationSlot;
		prepared.expectedWorldGeneration = identity.worldGeneration;
		prepared.expectedTurnSerial = identity.serial;
		prepared.expectedActorGrid = live->position().gridNo();
		prepared.expectedActorLevel = live->position().level();
		prepared.expectedAnimationState = live->animationPlayback().state();
		prepared.expectedDirection = live->position().direction();
		prepared.expectedActorStateFingerprint = CaptureInventorySwapCommandActorState(*live, sourceSlot, destinationSlot);
		prepared.sourceStateFingerprint = CaptureOrdinaryInventoryObject(live->inventory()[sourceSlot]);
		prepared.destinationStateFingerprint = CaptureOrdinaryInventoryObject(live->inventory()[destinationSlot]);
		prepared.handStateFingerprint = CaptureOrdinaryInventoryObject(live->inventory()[HANDPOS]);
		prepared.offhandStateFingerprint = CaptureOrdinaryInventoryObject(live->inventory()[SECONDHANDPOS]);
		const auto reject = [&](const char* stage) {
			TraceInventorySwapFailure(stage, prepared, live);
			return false;
		};
		if (prepared.sourceStateFingerprint == 0) return reject("prepare.source_object");
		if (prepared.destinationStateFingerprint == 0) return reject("prepare.destination_object");
		if (prepared.handStateFingerprint == 0) return reject("prepare.hand_object");
		if (prepared.offhandStateFingerprint == 0) return reject("prepare.offhand_object");
		if (!InventorySwapCost(*live, sourceSlot, destinationSlot, prepared.expectedActionPointCost))
			return reject("prepare.cost");
		if (ResolveInventorySwap(prepared) != live) return false;
		output = prepared;
		return true;
	}
	catch (...)
	{
		TraceInventorySwapFailure("prepare.exception", prepared);
		return false; // Preparation has not mutated the actor or copied objects.
	}
}

bool PrepareTransferInventoryItemCommand(TacticalEntityId actor, TacticalEntityId target,
	std::uint8_t sourceSlot, std::uint8_t destinationSlot,
	TransferInventoryItemCommand& output) noexcept
{
	try
	{
		TacticalActor* const from = ResolveLiveCommandActor(actor);
		TacticalActor* const to = ResolveLiveCommandActor(target);
		const auto identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		const bool pass = destinationSlot == TransferInventoryAutoPlaceSlot;
		if (!from || !to || !identity || from->inventory().size() != NUM_INV_SLOTS ||
			to->inventory().size() != NUM_INV_SLOTS ||
			!(pass ? IsSupportedInventorySwapSlot(sourceSlot) :
				IsSupportedInventoryTransferSlot(sourceSlot) && IsSupportedInventoryTransferSlot(destinationSlot)))
			return false;
		TransferInventoryItemCommand prepared;
		prepared.soldier = actor;
		prepared.target = target;
		prepared.sourceSlot = sourceSlot;
		prepared.destinationSlot = destinationSlot;
		prepared.expectedWorldGeneration = identity.worldGeneration;
		prepared.expectedTurnSerial = identity.serial;
		prepared.expectedActorGrid = from->position().gridNo();
		prepared.expectedTargetGrid = to->position().gridNo();
		prepared.expectedLevel = from->position().level();
		prepared.expectedAnimationState = from->animationPlayback().state();
		prepared.expectedTargetAnimationState = to->animationPlayback().state();
		prepared.expectedDirection = from->position().direction();
		prepared.expectedTargetDirection = to->position().direction();
		prepared.expectedActorStateFingerprint = CaptureInventorySwapActorState(*from);
		prepared.expectedTargetStateFingerprint = CaptureInventorySwapActorState(*to);
		prepared.sourceStateFingerprint = CaptureOrdinaryInventoryObject(from->inventory()[sourceSlot]);
		prepared.destinationStateFingerprint = pass ? CaptureAutoPlaceInventoryState(*to) :
			CaptureOrdinaryInventoryObject(to->inventory()[destinationSlot]);
		if (!pass && (sourceSlot < 14 || destinationSlot < 14))
		{
			prepared.handStateFingerprint = CaptureOrdinaryInventoryObject(from->inventory()[HANDPOS]);
			prepared.offhandStateFingerprint = CaptureOrdinaryInventoryObject(from->inventory()[SECONDHANDPOS]);
			prepared.targetHandStateFingerprint = CaptureOrdinaryInventoryObject(to->inventory()[HANDPOS]);
			prepared.targetOffhandStateFingerprint = CaptureOrdinaryInventoryObject(to->inventory()[SECONDHANDPOS]);
		}
		prepared.expectedActionPointCost = pass ? 3 : 2;
		TacticalActor* checkedActor = nullptr;
		TacticalActor* checkedTarget = nullptr;
		if (!ResolveInventoryTransfer(prepared, checkedActor, checkedTarget)) return false;
		output = prepared;
		return true;
	}
	catch (...) { return false; }
}

bool CaptureCoopPickupGroundItem(TacticalEntityId actor, TacticalWorldItemId item,
	TacticalCoopGroundItemCandidate& output) noexcept
{
	TacticalActor* const live = ResolveLiveCommandActor(actor);
	if (!live) return false;
	WORLDITEM* selected = nullptr;
	std::uint64_t objectState = 0, poolState = 0;
	if (!CaptureGroundPickupPool(*live, item, selected, objectState, poolState, GroundTraps::Shown)) return false;
	output = TacticalCoopGroundItemCandidate{item, selected->sGridNo,
		static_cast<std::int8_t>(selected->ubLevel), objectState,
		(selected->object.fFlags & OBJECT_KNOWN_TO_BE_TRAPPED) != 0};
	return true;
}

bool CaptureCoopNearbyLootItem(TacticalEntityId actor, TacticalWorldItemId item,
	TacticalCoopGroundItemCandidate& output) noexcept
{
	const TacticalActor* const live = ResolveLiveCommandActor(actor);
	const WORLDITEM* const selected = ResolveJa2TacticalWorldItem(item);
	if (!live || !CoopGroundProjectionActorReady(*live) || !selected ||
		TileIsOutOfBounds(selected->sGridNo) ||
		static_cast<UINT32>(selected->sGridNo) >= GetWorldTileMapSize() ||
		selected->ubLevel != live->position().level()) return false;
	const auto actorGrid = live->position().gridNo();
	if (std::abs(selected->sGridNo / WORLD_COLS - actorGrid / WORLD_COLS) > TacticalCoopNearbyLootRadius ||
		std::abs(selected->sGridNo % WORLD_COLS - actorGrid % WORLD_COLS) > TacticalCoopNearbyLootRadius) return false;
	WORLDITEM* checkedItem = nullptr;
	ITEM_POOL* selectedPool = nullptr;
	std::uint64_t objectState = 0, poolState = 0;
	if (!CaptureOrdinaryGroundItemPool(item, checkedItem, selectedPool, objectState, poolState, GroundTraps::Shown) ||
		((selectedPool->usFlags & WORLD_ITEM_DONTRENDER) != 0 &&
			ContainerOnTile(checkedItem->sGridNo, checkedItem->ubLevel) != ItemTileContainer::Open)) return false;
	output = TacticalCoopGroundItemCandidate{item, checkedItem->sGridNo,
		static_cast<std::int8_t>(checkedItem->ubLevel), objectState};
	return true;
}

TacticalContainerContents CaptureCoopContainerContents(std::int32_t grid) noexcept
{
	ITEM_POOL* pool = nullptr;
	if (TileIsOutOfBounds(grid) || static_cast<UINT32>(grid) >= GetWorldTileMapSize() ||
		ContainerOnTile(grid, FIRST_LEVEL) != ItemTileContainer::Open ||
		!GetItemPool(grid, &pool, FIRST_LEVEL)) return TacticalContainerContents::None;
	const std::size_t maximum = std::min<std::size_t>(guiNumWorldItems, gWorldItems.size());
	TacticalContainerContents contents = TacticalContainerContents::None;
	for (std::size_t count = 0; pool != nullptr && ++count <= maximum; pool = pool->pNext)
	{
		if (pool->iItemIndex < 0 || static_cast<std::size_t>(pool->iItemIndex) >= maximum) break;
		const WORLDITEM& lying = gWorldItems[pool->iItemIndex];
		if (!lying.fExists || lying.bVisible != VISIBLE || lying.object.usItem == OWNERSHIP) continue;
		WORLDITEM* item = nullptr;
		ITEM_POOL* itemPool = nullptr;
		std::uint64_t objectState = 0, poolState = 0;
		if (CaptureOrdinaryGroundItemPool(GetJa2TacticalWorldItemDirectory().identity(
				static_cast<std::uint32_t>(pool->iItemIndex)), item, itemPool, objectState, poolState, GroundTraps::Shown))
			return TacticalContainerContents::Takeable;
		contents = TacticalContainerContents::NotForCoop;
	}
	return contents;
}

bool PrepareAuthoritativePickupWorldItemCommand(TacticalEntityId actor,
	TacticalWorldItemId item, std::uint8_t destinationSlot,
	AuthoritativePickupWorldItemCommand& output) noexcept
{
	try
	{
		TacticalActor* const live = ResolveLiveCommandActor(actor);
		const auto identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		const bool autoPlace = destinationSlot == AuthoritativePickupAutoPlaceSlot;
		if (!live || !identity || live->inventory().size() != NUM_INV_SLOTS ||
			(!autoPlace && !IsSupportedAuthoritativePickupPocket(destinationSlot))) return false;
		WORLDITEM* selected = nullptr;
		std::uint64_t objectState = 0, poolState = 0;
		UINT16 cost = 0;
		if (!CaptureGroundPickupPool(*live, item, selected, objectState, poolState) ||
			!PickupFromHere(*live, selected->sGridNo, cost) ||
			cost == 0 || cost > INT16_MAX) return false;
		AuthoritativePickupWorldItemCommand prepared;
		prepared.soldier = actor;
		prepared.item = item;
		prepared.destinationSlot = destinationSlot;
		prepared.expectedWorldGeneration = identity.worldGeneration;
		prepared.expectedTurnSerial = identity.serial;
		prepared.expectedActorGrid = live->position().gridNo();
		prepared.expectedActorLevel = live->position().level();
		prepared.expectedAnimationState = live->animationPlayback().state();
		prepared.expectedDirection = live->position().direction();
		prepared.expectedActorStateFingerprint = CaptureInventorySwapActorState(*live);
		prepared.sourceStateFingerprint = objectState;
		prepared.destinationStateFingerprint = autoPlace ? CaptureAutoPlaceInventoryState(*live) :
			CaptureOrdinaryInventoryObject(live->inventory()[destinationSlot]);
		prepared.expectedPoolStateFingerprint = poolState;
		prepared.expectedActionPointCost = static_cast<INT16>(cost);
		TacticalActor* checkedActor = nullptr;
		WORLDITEM* checkedItem = nullptr;
		if (!ResolveAuthoritativeGroundPickup(prepared, checkedActor, checkedItem)) return false;
		output = prepared;
		return true;
	}
	catch (...) { return false; }
}

bool PrepareAuthoritativeDropInventoryItemCommand(TacticalEntityId actor,
	std::uint8_t sourceSlot, AuthoritativeDropInventoryItemCommand& output) noexcept
{
	try
	{
		TacticalActor* const live = ResolveLiveCommandActor(actor);
		const auto identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!live || !identity || live->identity().bodyType() > REGFEMALE ||
			(live->identity().profile() != NO_PROFILE && live->identity().profile() >= NUM_PROFILES) ||
			live->inventory().size() != NUM_INV_SLOTS ||
			!IsSupportedInventorySwapSlot(sourceSlot)) return false;
		const UINT16 cost = GetBasicAPsToPickupItem(live);
		if (cost == 0 || cost > INT16_MAX) return false;
		AuthoritativeDropInventoryItemCommand prepared;
		prepared.soldier = actor;
		prepared.sourceSlot = sourceSlot;
		prepared.expectedWorldGeneration = identity.worldGeneration;
		prepared.expectedTurnSerial = identity.serial;
		prepared.expectedActorGrid = live->position().gridNo();
		prepared.expectedActorLevel = live->position().level();
		prepared.expectedAnimationState = live->animationPlayback().state();
		prepared.expectedDirection = live->position().direction();
		prepared.expectedActorStateFingerprint = CaptureInventorySwapActorState(*live);
		prepared.sourceStateFingerprint = CaptureOrdinaryInventoryObject(live->inventory()[sourceSlot]);
		prepared.expectedActionPointCost = static_cast<INT16>(cost);
		TacticalActor* checked = nullptr;
		std::optional<CoopOrdinaryGroundDropPlacement> placement;
		if (!ResolveAuthoritativeInventoryDrop(prepared, checked, placement)) return false;
		output = prepared;
		return true;
	}
	catch (...) { return false; }
}

static_assert(HANDLE_DOOR_EXAMINE == 2 && HANDLE_DOOR_LOCKPICK == 3 && HANDLE_DOOR_FORCE == 4 &&
	HANDLE_DOOR_UNLOCK == 6 && HANDLE_DOOR_EXPLODE == 7 && HANDLE_DOOR_UNTRAP == 8 && HANDLE_DOOR_CROWBAR == 9,
	"the co-op door-action codes are the stock HANDLE_DOOR_* menu codes");

bool PrepareAuthoritativeThrowCommand(TacticalEntityId actor, std::int32_t targetGrid, std::int8_t targetLevel,
	AuthoritativeThrowCommand& output, DedicatedCoopThrowRefusal* refusal) noexcept
{
	if (refusal) *refusal = DedicatedCoopThrowRefusal::NotNow;
	TacticalActor* const live = ResolveLiveCommandActor(actor);
	const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
	if (!live || !identity || !live->inventory()[HANDPOS].exists()) return false;
	AuthoritativeThrowCommand prepared;
	prepared.soldier = actor;
	prepared.targetGrid = targetGrid;
	prepared.targetLevel = targetLevel;
	prepared.expectedHandItem = live->inventory()[HANDPOS].usItem;
	prepared.expectedWorldGeneration = identity.worldGeneration;
	prepared.expectedTurnSerial = identity.serial;
	if (ResolveAuthoritativeThrow(prepared, refusal) != live) return false;
	output = prepared;
	return true;
}

DedicatedCoopStanceAnswer AnswerDedicatedCoopStance(TacticalEntityId actor, std::uint8_t stance) noexcept
{
	TacticalActor* const soldier = IsJa2TacticalWorldLoaded() ? ResolveLiveCommandActor(actor) : nullptr;
	return soldier ? AnswerStance(*soldier, stance) : DedicatedCoopStanceAnswer::NotNow;
}

bool PrepareAuthoritativeStealthCommand(TacticalEntityId actor, bool expectedStealth,
	AuthoritativeStealthCommand& output) noexcept
{
	TacticalActor* const live = ResolveLiveCommandActor(actor);
	const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
	if (!live || !identity) return false;
	AuthoritativeStealthCommand prepared;
	prepared.soldier = actor;
	prepared.expectedWorldGeneration = identity.worldGeneration;
	prepared.expectedTurnSerial = identity.serial;
	prepared.expectedStealth = expectedStealth;
	if (ResolveAuthoritativeStealth(prepared) != live) return false;
	output = prepared;
	return true;
}

bool PrepareAuthoritativeUnloadGunCommand(TacticalEntityId actor, std::uint8_t slot,
	AuthoritativeUnloadGunCommand& output) noexcept
{
	TacticalActor* const live = ResolveLiveCommandActor(actor);
	const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
	if (!live || !identity || live->inventory().size() != NUM_INV_SLOTS || !IsSupportedInventorySwapSlot(slot) ||
		!live->inventory()[slot].exists())
		return false;
	AuthoritativeUnloadGunCommand prepared;
	prepared.soldier = actor;
	prepared.slot = slot;
	prepared.objectStateFingerprint = CaptureOrdinaryInventoryObject(live->inventory()[slot]);
	prepared.expectedWorldGeneration = identity.worldGeneration;
	prepared.expectedTurnSerial = identity.serial;
	if (ResolveAuthoritativeUnloadGun(prepared) != live) return false;
	output = prepared;
	return true;
}

bool PrepareAuthoritativeDepositMoneyCommand(TacticalEntityId actor, std::uint8_t slot,
	AuthoritativeDepositMoneyCommand& output) noexcept
{
	TacticalActor* const live = ResolveLiveCommandActor(actor);
	const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
	if (!live || !identity || live->inventory().size() != NUM_INV_SLOTS || !IsSupportedInventorySwapSlot(slot) ||
		!live->inventory()[slot].exists())
		return false;
	AuthoritativeDepositMoneyCommand prepared;
	prepared.soldier = actor;
	prepared.slot = slot;
	prepared.objectStateFingerprint = CaptureOrdinaryInventoryObject(live->inventory()[slot]);
	prepared.expectedWorldGeneration = identity.worldGeneration;
	prepared.expectedTurnSerial = identity.serial;
	if (ResolveAuthoritativeDepositMoney(prepared) != live) return false;
	output = prepared;
	return true;
}

bool PrepareAuthoritativeTakeMoneyCommand(TacticalEntityId actor, std::uint8_t sourceSlot, std::uint32_t amount,
	AuthoritativeTakeMoneyCommand& output) noexcept
{
	try
	{
		TacticalActor* const live = ResolveLiveCommandActor(actor);
		const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		const bool account = sourceSlot == AuthoritativeMoneyAccount;
		if (!live || !identity || live->inventory().size() != NUM_INV_SLOTS ||
			(!account && (!IsSupportedInventorySwapSlot(sourceSlot) || !live->inventory()[sourceSlot].exists())))
			return false;
		AuthoritativeTakeMoneyCommand prepared;
		prepared.soldier = actor;
		prepared.sourceSlot = sourceSlot;
		prepared.amount = amount;
		prepared.sourceStateFingerprint = account ? 0 : CaptureOrdinaryInventoryObject(live->inventory()[sourceSlot]);
		prepared.expectedWorldGeneration = identity.worldGeneration;
		prepared.expectedTurnSerial = identity.serial;
		// Never onto money the merc already has: on stock's cursor it is apart, too.
		OBJECTTYPE taken;
		if (!CreateMoney(amount, &taken)) return false;
		const auto place = [&](int first, int last) {
			for (int slot = first; slot <= last; ++slot)
				if (slot != sourceSlot && MoneyFits(*live, static_cast<std::uint8_t>(slot), taken))
				{
					prepared.destinationSlot = static_cast<std::uint8_t>(slot);
					return true;
				}
			return false;
		};
		// The small pockets first, a hand last.
		if (!place(SMALLPOCK1POS, NUM_INV_SLOTS - 1) && !place(BIGPOCK1POS, SMALLPOCK1POS - 1) &&
			!place(SECONDHANDPOS, SECONDHANDPOS) && !place(HANDPOS, HANDPOS)) return false;
		if (ResolveAuthoritativeTakeMoney(prepared) != live) return false;
		output = prepared;
		return true;
	}
	catch (...) { return false; }
}

DedicatedCoopApproach PrepareAuthoritativeTrapAnswerCommand(TacticalEntityId actor, std::int32_t grid,
	TacticalWorldItemId item, std::uint8_t answer, AuthoritativeTrapAnswerCommand& output) noexcept
{
	try
	{
		TacticalActor* const live = ResolveLiveCommandActor(actor);
		const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!live || !identity) return DedicatedCoopApproach::Refused;
		AuthoritativeTrapAnswerCommand prepared;
		prepared.soldier = actor;
		prepared.answer = answer;
		prepared.mine = !item.valid();
		const WORLDITEM* const target = prepared.mine
			? FlaggedMine(grid, live->position().level()) : ResolveJa2TacticalWorldItem(item);
		if (!target) return DedicatedCoopApproach::Refused;
		prepared.item = prepared.mine ? GetJa2TacticalWorldItemDirectory().identity(
			static_cast<std::uint32_t>(target - gWorldItems.data())) : item;
		prepared.grid = target->sGridNo;
		prepared.itemStateFingerprint = prepared.mine
			? CaptureMineState(*target) : CaptureTrappedInventoryObject(target->object);
		prepared.expectedWorldGeneration = identity.worldGeneration;
		prepared.expectedTurnSerial = identity.serial;
		bool tooFewPoints = false;
		if (ResolveAuthoritativeTrapAnswer(prepared, tooFewPoints) != live)
			return tooFewPoints ? DedicatedCoopApproach::TooFewPoints : DedicatedCoopApproach::Refused;
		output = prepared;
		return DedicatedCoopApproach::Ready;
	}
	catch (...) { return DedicatedCoopApproach::Refused; }
}

bool PrepareAuthoritativeFireAtTileCommand(TacticalEntityId actor, std::int32_t grid, std::int8_t level,
	std::uint8_t aimTime, AuthoritativeFireAtTileCommand& output, std::uint8_t rounds,
	const std::array<std::int32_t, TacticalMaximumSpreadTiles>& spread, std::uint8_t spreadCount) noexcept
{
	TacticalActor* const live = ResolveLiveCommandActor(actor);
	const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
	if (!live || !identity || live->inventory().size() <= HANDPOS || !live->inventory()[HANDPOS].exists())
		return false;
	AuthoritativeFireAtTileCommand prepared;
	prepared.soldier = actor;
	prepared.expectedWorldGeneration = identity.worldGeneration;
	prepared.expectedTurnSerial = identity.serial;
	prepared.targetGrid = grid;
	prepared.targetLevel = level;
	prepared.aimTime = aimTime;
	prepared.expectedHandItem = live->inventory()[HANDPOS].usItem;
	prepared.rounds = rounds != 0 ? rounds : ProposedAutofireRounds(*live, grid, aimTime, spreadCount);
	prepared.spreadCount = spreadCount;
	prepared.spread = spread;
	if (ResolveAuthoritativeFireAtTile(prepared) != live) return false;
	output = prepared;
	return true;
}

DedicatedCoopHandItemAnswer PrepareDedicatedCoopUseHandItem(TacticalEntityId actor, std::int32_t grid,
	std::int8_t level, std::uint16_t expectedHandItem, HandItemQuestion question, std::uint8_t answer,
	AuthoritativeUseHandItemCommand& use, MoveToGridCommand& walk, HandItemQuestion& asked) noexcept
{
	using Answer = DedicatedCoopHandItemAnswer;
	asked = HandItemQuestion::None;
	const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
	TacticalActor* const live = identity ? ResolveHandItemUser(actor, expectedHandItem,
		SimulationCommandSource::NetworkPeer, TacticalCommandAuthorityPolicy::DedicatedCoop) : nullptr;
	if (!live || !gubWorldMovementCosts || TileIsOutOfBounds(grid) || TileIsOutOfBounds(live->position().gridNo()))
		return Answer::NotNow;
	const HandItemUsePlan plan = PlanHandItemUse(*live, grid, level);
	switch (plan.result)
	{
		case HandItemUseResult::NothingThere: return Answer::NothingThere;
		case HandItemUseResult::Refused: return Answer::Refused;
		case HandItemUseResult::Broken: return Answer::Broken;
		case HandItemUseResult::NoDetonator: return Answer::NoDetonator;
		case HandItemUseResult::AlreadyArmed: return Answer::AlreadyArmed;
		case HandItemUseResult::NoBuilding: return Answer::NoBuilding;
		case HandItemUseResult::TooFewPoints: return Answer::TooFewPoints;
		case HandItemUseResult::NoPath: return Answer::NoPath;
		case HandItemUseResult::Ready:
		case HandItemUseResult::Walk: break;
	}
	// Stock asks when the merc is there; the player is asked before the walk, so
	// that nothing waits for them on the server.
	if (plan.question != HandItemQuestion::None && question != plan.question)
	{
		asked = plan.question;
		return Answer::Asks;
	}
	// A yes to the wire never cuts the fence it lay under.
	if (question == HandItemQuestion::DisarmTripwire && plan.kind != HandItemUseKind::DisarmWire) return Answer::NothingThere;
	const std::uint8_t chosen = plan.question == HandItemQuestion::None ? 0 : answer;
	if (!HandItemAnswerPossible(plan, chosen)) return Answer::Refused;
	if (plan.result == HandItemUseResult::Walk)
	{
		walk = MoveToGridCommand{actor, plan.actionGrid, static_cast<std::uint16_t>(live->movement().mode()), false, false,
			SimulationCommandSource::NetworkPeer, TacticalMoveOrigin::TeamAwareUi,
			TacticalPendingActionPolicy::Clear, TacticalCommandAuthorityPolicy::DedicatedCoop};
		return Answer::Walk;
	}
	AuthoritativeUseHandItemCommand prepared;
	prepared.soldier = actor;
	prepared.expectedWorldGeneration = identity.worldGeneration;
	prepared.expectedTurnSerial = identity.serial;
	prepared.expectedActorGrid = live->position().gridNo();
	prepared.targetGrid = grid;
	prepared.targetLevel = level;
	prepared.expectedHandItem = expectedHandItem;
	prepared.question = plan.question;
	prepared.answer = chosen;
	HandItemUsePlan checked;
	if (ResolveAuthoritativeUseHandItem(prepared, checked) != live) return Answer::NotNow;
	use = prepared;
	return Answer::Use;
}

bool PrepareAuthoritativeUseItemCommand(TacticalEntityId actor, std::uint8_t slot,
	AuthoritativeUseItemCommand& output) noexcept
{
	TacticalActor* const live = ResolveLiveCommandActor(actor);
	const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
	if (!live || !identity || live->inventory().size() != NUM_INV_SLOTS || !IsSupportedInventorySwapSlot(slot) ||
		!live->inventory()[slot].exists())
		return false;
	AuthoritativeUseItemCommand prepared;
	prepared.soldier = actor;
	prepared.slot = slot;
	prepared.objectStateFingerprint = CaptureOrdinaryInventoryObject(live->inventory()[slot]);
	prepared.expectedWorldGeneration = identity.worldGeneration;
	prepared.expectedTurnSerial = identity.serial;
	if (ResolveAuthoritativeUseItem(prepared) != live) return false;
	output = prepared;
	return true;
}

bool PrepareAuthoritativeMeleeAttackCommand(TacticalEntityId actor, TacticalEntityId target,
	AuthoritativeMeleeAttackCommand& output, bool aimed, std::uint8_t bodyPart) noexcept
{
	TacticalActor* const live = ResolveLiveCommandActor(actor);
	TacticalActor* const liveTarget = ResolveLiveCommandActor(target);
	const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
	if (!live || !liveTarget || !identity) return false;
	AuthoritativeMeleeAttackCommand prepared;
	prepared.soldier = actor;
	prepared.target = target;
	prepared.expectedWorldGeneration = identity.worldGeneration;
	prepared.expectedTurnSerial = identity.serial;
	prepared.expectedActorGrid = live->position().gridNo();
	prepared.expectedTargetGrid = liveTarget->position().gridNo();
	prepared.expectedTargetLevel = static_cast<std::int8_t>(liveTarget->position().level());
	const OBJECTTYPE& hand = live->inventory()[HANDPOS];
	prepared.expectedHandItem = hand.exists() ? hand.usItem : NOTHING;
	prepared.aimed = aimed;
	prepared.bodyPart = bodyPart;
	TacticalActor* checked = nullptr;
	TacticalActor* checkedTarget = nullptr;
	MeleeStrikePlan plan;
	if (!ResolveAuthoritativeMeleeAttack(prepared, checked, checkedTarget, plan) || checked != live ||
		checkedTarget != liveTarget)
		return false;
	output = prepared;
	return true;
}

bool PrepareAuthoritativeTraverseCommand(TacticalEntityId actor, bool window,
	AuthoritativeTraverseCommand& output) noexcept
{
	TacticalActor* const live = ResolveLiveCommandActor(actor);
	const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
	if (!live || !identity) return false;
	AuthoritativeTraverseCommand prepared;
	prepared.soldier = actor;
	prepared.expectedWorldGeneration = identity.worldGeneration;
	prepared.expectedTurnSerial = identity.serial;
	prepared.expectedGrid = live->position().gridNo();
	prepared.expectedLevel = static_cast<std::int8_t>(live->position().level());
	prepared.expectedDirection = static_cast<std::uint8_t>(live->position().direction());
	prepared.window = window;
	TacticalActorTraversal::PlayerTraversalChoice choice;
	if (ResolveAuthoritativeTraverse(prepared, choice) != live) return false;
	output = prepared;
	return true;
}

bool PrepareAuthoritativeVehicleCommand(TacticalEntityId actor, TacticalEntityId vehicle, AuthoritativeVehicleUse use,
	std::uint8_t seat, AuthoritativeVehicleCommand& output) noexcept
{
	const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
	if (!identity) return false;
	AuthoritativeVehicleCommand prepared;
	prepared.soldier = actor;
	prepared.vehicle = vehicle;
	prepared.use = use;
	prepared.seat = seat;
	prepared.expectedWorldGeneration = identity.worldGeneration;
	prepared.expectedTurnSerial = identity.serial;
	TacticalActor* body = nullptr;
	TacticalActor* const soldier = ResolveAuthoritativeVehicle(prepared, body);
	if (!soldier) return false;
	if (use == AuthoritativeVehicleUse::Enter)
	{
		INT32 grid = NOWHERE;
		UINT8 direction = NORTH;
		UINT16 mode = WALKING;
		if (!FindVehicleDoor(*soldier, *body, grid, direction, mode)) return false;
	}
	output = prepared;
	return true;
}

bool TacticalMoverFor(TacticalEntityId actor, TacticalEntityId& body, std::uint16_t& movementMode) noexcept
{
	const TacticalActor* const soldier = ResolveJa2TacticalEntity(actor);
	if (!soldier || (soldier->status().flags() & (SOLDIER_DRIVER | SOLDIER_PASSENGER)) == 0)
	{
		body = actor;
		return true;
	}
	TacticalActor* const vehicle = GetSoldierStructureForVehicle(soldier->deployment().vehicleId());
	if (!vehicle || (soldier->status().flags() & SOLDIER_DRIVER) == 0 || !DrivenByOwnMerc(*vehicle)) return false;
	body = GetJa2TacticalEntityId(*vehicle);
	// A driver sits; the vehicle knows only stock's two speeds.
	if (movementMode != RUNNING) movementMode = WALKING;
	return body.valid();
}

bool PrepareAuthoritativeAttachItemCommand(TacticalEntityId actor, std::uint8_t sourceSlot, std::uint8_t targetSlot,
	AuthoritativeAttachItemCommand& output, std::uint8_t object) noexcept
{
	TacticalActor* const live = ResolveLiveCommandActor(actor);
	const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
	if (!live || !identity || live->inventory().size() != NUM_INV_SLOTS || !IsSupportedInventorySwapSlot(sourceSlot) ||
		!IsSupportedInventorySwapSlot(targetSlot) || sourceSlot == targetSlot ||
		!live->inventory()[sourceSlot].exists() || !live->inventory()[targetSlot].exists())
		return false;
	AuthoritativeAttachItemCommand prepared;
	prepared.soldier = actor;
	prepared.object = object;
	prepared.sourceSlot = sourceSlot;
	prepared.targetSlot = targetSlot;
	prepared.sourceStateFingerprint = CaptureOrdinaryInventoryObject(live->inventory()[sourceSlot]);
	prepared.targetStateFingerprint = CaptureOrdinaryInventoryObject(live->inventory()[targetSlot]);
	prepared.expectedActionPointCost = AttachItemCost(*live, live->inventory()[sourceSlot], live->inventory()[targetSlot]);
	prepared.expectedWorldGeneration = identity.worldGeneration;
	prepared.expectedTurnSerial = identity.serial;
	if (ResolveAuthoritativeAttachItem(prepared) != live) return false;
	output = prepared;
	return true;
}

DedicatedCoopItemAnswer PrepareAuthoritativeMoveStackCommand(TacticalEntityId actor, TacticalEntityId target,
	std::uint8_t sourceSlot, std::uint8_t destinationSlot, std::uint8_t count, std::uint8_t object,
	AuthoritativeMoveStackCommand& output) noexcept
{
	using Answer = DedicatedCoopItemAnswer;
	try
	{
		TacticalActor* const from = ResolveLiveCommandActor(actor);
		TacticalActor* const to = ResolveLiveCommandActor(target);
		const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		const bool freePlace = destinationSlot == AuthoritativeStackFreePlace;
		const bool ground = destinationSlot == AuthoritativeStackGround;
		if (!from || !to || !identity || from->inventory().size() != NUM_INV_SLOTS ||
			to->inventory().size() != NUM_INV_SLOTS || !IsSupportedInventorySwapSlot(sourceSlot) ||
			!from->inventory()[sourceSlot].exists() ||
			(!freePlace && !ground && !IsSupportedInventorySwapSlot(destinationSlot))) return Answer::NotNow;
		AuthoritativeMoveStackCommand prepared;
		prepared.soldier = actor;
		prepared.target = target;
		prepared.sourceSlot = sourceSlot;
		prepared.destinationSlot = destinationSlot;
		prepared.count = count;
		prepared.object = object;
		prepared.expectedActionPointCost = 0;
		prepared.sourceStateFingerprint = CaptureOrdinaryInventoryObject(from->inventory()[sourceSlot]);
		prepared.destinationStateFingerprint = ground ? 0 : freePlace ? CaptureAutoPlaceInventoryState(*to) :
			CaptureOrdinaryInventoryObject(to->inventory()[destinationSlot]);
		prepared.expectedWorldGeneration = identity.worldGeneration;
		prepared.expectedTurnSerial = identity.serial;
		if (from == to && !freePlace && !ground && to->inventory()[destinationSlot].exists() &&
			to->inventory()[destinationSlot].usItem != from->inventory()[sourceSlot].usItem)
		{
			OBJECTTYPE away(to->inventory()[destinationSlot]);
			prepared.displacedSlot = FreePlaceFor(*from, away, sourceSlot, destinationSlot, false);
		}
		StackMovePlan plan;
		const Answer answer = PlanStackMove(prepared, plan);
		if (answer != Answer::Ready) return answer;
		prepared.expectedActionPointCost = plan.cost;
		output = prepared;
		return answer;
	}
	catch (...) { return Answer::NotNow; }
}

DedicatedCoopItemAnswer PrepareAuthoritativePickupPileCommand(TacticalEntityId actor,
	const TacticalWorldItemId* items, std::size_t count, AuthoritativePickupPileCommand& output) noexcept
{
	using Answer = DedicatedCoopItemAnswer;
	try
	{
		TacticalActor* const live = ResolveLiveCommandActor(actor);
		const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!live || !identity || live->inventory().size() != NUM_INV_SLOTS || !items || count == 0) return Answer::NotNow;
		const WORLDITEM* const first = ResolveJa2TacticalWorldItem(items[0]);
		CoopPile pile;
		if (!first || !CaptureCoopPile(*live, first->sGridNo, pile)) return Answer::NotNow;
		AuthoritativePickupPileCommand prepared;
		prepared.soldier = actor;
		prepared.grid = first->sGridNo;
		prepared.level = live->position().level();
		for (std::size_t index = 0; index < count; ++index)
		{
			const auto end = pile.items.begin() + pile.count;
			const auto entry = std::find(pile.items.begin(), end, items[index]);
			// Taken by somebody meanwhile, or on another tile: the player's list is old.
			if (entry == end) return Answer::NotNow;
			prepared.chosen |= std::uint64_t{1} << (entry - pile.items.begin());
		}
		UINT16 cost = 0;
		if (!PickupFromHere(*live, prepared.grid, cost) || cost == 0 || cost > INT16_MAX) return Answer::NotNow;
		prepared.expectedActionPointCost = static_cast<std::int16_t>(cost);
		prepared.pileStateFingerprint = pile.fingerprint;
		prepared.inventoryStateFingerprint = CaptureAutoPlaceInventoryState(*live);
		prepared.expectedWorldGeneration = identity.worldGeneration;
		prepared.expectedTurnSerial = identity.serial;
		TacticalActor* checked = nullptr;
		const Answer answer = PlanPilePickup(prepared, checked, pile);
		if (answer == Answer::Ready) output = prepared;
		return answer;
	}
	catch (...) { return Answer::NotNow; }
}

DedicatedCoopItemAnswer PrepareAuthoritativeDetachItemCommand(TacticalEntityId actor, std::uint8_t slot,
	std::uint8_t object, std::uint8_t attachment, std::uint16_t item, std::uint8_t destinationSlot,
	AuthoritativeDetachItemCommand& output) noexcept
{
	using Answer = DedicatedCoopItemAnswer;
	try
	{
		TacticalActor* const live = ResolveLiveCommandActor(actor);
		const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!live || !identity || live->inventory().size() != NUM_INV_SLOTS || !IsSupportedInventorySwapSlot(slot))
			return Answer::NotNow;
		OBJECTTYPE& carried = live->inventory()[slot];
		OBJECTTYPE* const found = DetachableAttachment(carried, object, attachment, item);
		if (!found) return Answer::NotNow;
		if (destinationSlot == 255)
		{
			OBJECTTYPE off(*found);
			destinationSlot = FreePlaceFor(*live, off, slot, slot, true);
			if (destinationSlot == 255) return Answer::NoRoom;
		}
		if (!IsSupportedInventorySwapSlot(destinationSlot)) return Answer::NotNow;
		AuthoritativeDetachItemCommand prepared;
		prepared.soldier = actor;
		prepared.slot = slot;
		prepared.object = object;
		prepared.attachment = attachment;
		prepared.destinationSlot = destinationSlot;
		prepared.item = item;
		prepared.expectedActionPointCost = AttachmentAPCost(found->usItem, &carried, live);
		prepared.objectStateFingerprint = CaptureOrdinaryInventoryObject(carried);
		prepared.expectedWorldGeneration = identity.worldGeneration;
		prepared.expectedTurnSerial = identity.serial;
		TacticalActor* checked = nullptr;
		const Answer answer = PlanDetach(prepared, checked);
		if (answer == Answer::Ready) output = prepared;
		return answer;
	}
	catch (...) { return Answer::NotNow; }
}

std::uint8_t FreeCoopPlaceFor(TacticalActor& merc, OBJECTTYPE& object)
{
	return FreePlaceFor(merc, object, 255, 255, true);
}

DedicatedCoopItemAnswer PrepareAuthoritativeItemBoxCommand(TacticalEntityId actor, const ItemBoxOrder& order,
	AuthoritativeItemBoxCommand& output) noexcept
{
	using Answer = DedicatedCoopItemAnswer;
	try
	{
		TacticalActor* const live = ResolveLiveCommandActor(actor);
		const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!live || !identity || live->inventory().size() != NUM_INV_SLOTS) return Answer::NotNow;
		AuthoritativeItemBoxCommand prepared;
		prepared.soldier = actor;
		prepared.order = order;
		prepared.carriedStateFingerprint = CaptureItemBoxCarriedState(*live);
		prepared.expectedWorldGeneration = identity.worldGeneration;
		prepared.expectedTurnSerial = identity.serial;
		TacticalActor* checked = nullptr;
		INT16 cost = 0;
		const Answer answer = PlanItemBox(prepared, checked, cost);
		if (answer != Answer::Ready) return answer;
		prepared.expectedActionPointCost = cost;
		if (!IsStructurallyValidAuthoritativeItemBoxCommand(prepared)) return Answer::NotNow;
		output = prepared;
		return answer;
	}
	catch (...) { return Answer::NotNow; }
}

DedicatedCoopItemAnswer PrepareAuthoritativeReloadRobotCommand(TacticalEntityId actor, TacticalEntityId robot,
	std::uint8_t sourceSlot, std::uint8_t object, AuthoritativeReloadRobotCommand& output,
	MoveToGridCommand& walk) noexcept
{
	using Answer = DedicatedCoopItemAnswer;
	try
	{
		TacticalActor* const live = ResolveLiveCommandActor(actor);
		TacticalActor* const target = ResolveLiveCommandActor(robot);
		const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!live || !target || !identity || live->inventory().size() != NUM_INV_SLOTS ||
			target->inventory().size() <= HANDPOS || !IsSupportedInventorySwapSlot(sourceSlot)) return Answer::NotNow;
		AuthoritativeReloadRobotCommand prepared;
		prepared.soldier = actor;
		prepared.robot = robot;
		prepared.sourceSlot = sourceSlot;
		prepared.object = object;
		prepared.expectedActorGrid = live->position().gridNo();
		prepared.expectedRobotGrid = target->position().gridNo();
		prepared.sourceStateFingerprint = CaptureOrdinaryInventoryObject(live->inventory()[sourceSlot]);
		prepared.gunStateFingerprint = CaptureOrdinaryInventoryObject(target->inventory()[HANDPOS]);
		prepared.expectedWorldGeneration = identity.worldGeneration;
		prepared.expectedTurnSerial = identity.serial;
		TacticalActor* checkedMerc = nullptr;
		TacticalActor* checkedRobot = nullptr;
		const Answer answer = PlanRobotReload(prepared, checkedMerc, checkedRobot, &walk);
		if (answer == Answer::Ready) output = prepared;
		return answer;
	}
	catch (...) { return Answer::NotNow; }
}

bool CoopMercHasRoomFor(TacticalEntityId actor, TacticalWorldItemId item) noexcept
{
	try
	{
		TacticalActor* const live = ResolveLiveCommandActor(actor);
		WORLDITEM* const lying = ResolveJa2TacticalWorldItem(item);
		return !live || live->inventory().size() != NUM_INV_SLOTS || !lying || !lying->object.exists() ||
			HasRoomFor(*live, lying->object);
	}
	catch (...) { return true; }
}

bool CoopMercHasRoomFor(TacticalEntityId taker, TacticalEntityId giver, std::uint8_t sourceSlot) noexcept
{
	try
	{
		TacticalActor* const to = ResolveLiveCommandActor(taker);
		TacticalActor* const from = ResolveLiveCommandActor(giver);
		if (!to || !from || to->inventory().size() != NUM_INV_SLOTS || from->inventory().size() != NUM_INV_SLOTS ||
			!IsSupportedInventorySwapSlot(sourceSlot) || !from->inventory()[sourceSlot].exists()) return true;
		return HasRoomFor(*to, from->inventory()[sourceSlot]);
	}
	catch (...) { return true; }
}

bool PrepareAuthoritativeWeaponModeCommand(TacticalEntityId actor, std::uint8_t expectedWeaponMode,
	AuthoritativeWeaponModeCommand& output) noexcept
{
	TacticalActor* const live = ResolveLiveCommandActor(actor);
	const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
	if (!live || !identity || !live->inventory()[HANDPOS].exists()) return false;
	AuthoritativeWeaponModeCommand prepared;
	prepared.soldier = actor;
	prepared.expectedWorldGeneration = identity.worldGeneration;
	prepared.expectedTurnSerial = identity.serial;
	prepared.expectedHandItem = live->inventory()[HANDPOS].usItem;
	prepared.expectedWeaponMode = expectedWeaponMode;
	if (ResolveAuthoritativeWeaponMode(prepared) != live) return false;
	output = prepared;
	return true;
}

bool PrepareAuthoritativeScopeModeCommand(TacticalEntityId actor, std::uint16_t expectedHandItem,
	std::uint8_t expectedSight, AuthoritativeScopeModeCommand& output) noexcept
{
	TacticalActor* const live = ResolveLiveCommandActor(actor);
	const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
	if (!live || !identity || !live->inventory()[HANDPOS].exists() ||
		live->inventory()[HANDPOS].usItem != expectedHandItem ||
		TacticalActorWeaponHandling::gunSight(*live) != expectedSight)
		return false;
	AuthoritativeScopeModeCommand prepared;
	prepared.soldier = actor;
	prepared.expectedWorldGeneration = identity.worldGeneration;
	prepared.expectedTurnSerial = identity.serial;
	prepared.expectedHandItem = expectedHandItem;
	prepared.expectedScopeMode = live->attackSelection().scopeMode();
	if (ResolveAuthoritativeScopeMode(prepared) != live) return false;
	output = prepared;
	return true;
}

bool PrepareAuthoritativeDoorActionCommand(TacticalEntityId actor, TacticalWorldObjectId object,
	std::uint8_t handleCode, AuthoritativeDoorActionCommand& output) noexcept
{
	if (!actor.valid() || object.grid < 0 || object.structureId == 0 || !IsSupportedAuthoritativeDoorAction(handleCode))
		return false;
	TacticalActor* const liveActor = ResolveLiveCommandActor(actor);
	STRUCTURE* const liveStructure = ResolveLiveWorldObject(object);
	const Ja2TacticalTurnIdentity identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
	if (!liveActor || !liveStructure || !identity) return false;
	UINT8 direction = 0;
	if (FindAdjacentGridEx(liveActor, object.grid, &direction, nullptr, FALSE, TRUE) != liveActor->position().gridNo())
		return false;
	AuthoritativeDoorActionCommand prepared;
	prepared.soldier = actor;
	prepared.object = object;
	prepared.handleCode = handleCode;
	prepared.direction = direction;
	prepared.expectedWorldGeneration = identity.worldGeneration;
	prepared.expectedTurnSerial = identity.serial;
	prepared.expectedActorGrid = liveActor->position().gridNo();
	prepared.expectedActorLevel = liveActor->position().level();
	prepared.expectedAnimationState = liveActor->animationPlayback().state();
	prepared.expectedActorStateFingerprint = CaptureWorldObjectActorStateFingerprint(*liveActor);
	prepared.expectedObjectFingerprint = CaptureWorldObjectFingerprint(*liveStructure);
	TacticalActor* checkedActor = nullptr;
	STRUCTURE* checkedStructure = nullptr;
	if (!ResolveAuthoritativeDoorAction(prepared, checkedActor, checkedStructure) ||
		checkedActor != liveActor || checkedStructure != liveStructure)
		return false;
	output = prepared;
	return true;
}

bool PrepareAuthoritativeGiveItemCommand(TacticalEntityId actor, TacticalEntityId target,
	std::uint8_t sourceSlot, AuthoritativeGiveItemCommand& output, std::uint8_t count, std::uint8_t object) noexcept
{
	try
	{
		TacticalActor* const live = ResolveLiveCommandActor(actor);
		TacticalActor* const npc = ResolveLiveCommandActor(target);
		const auto identity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
		if (!live || !npc || !identity || live->inventory().size() != NUM_INV_SLOTS ||
			!IsSupportedAuthoritativeGiveSlot(sourceSlot)) return false;
		AuthoritativeGiveItemCommand prepared;
		prepared.soldier = actor;
		prepared.target = target;
		prepared.sourceSlot = sourceSlot;
		prepared.count = count;
		prepared.object = object;
		prepared.expectedWorldGeneration = identity.worldGeneration;
		prepared.expectedTurnSerial = identity.serial;
		prepared.expectedActorGrid = live->position().gridNo();
		prepared.expectedTargetGrid = npc->position().gridNo();
		prepared.expectedActorLevel = live->position().level();
		prepared.expectedAnimationState = live->animationPlayback().state();
		prepared.expectedDirection = live->position().direction();
		prepared.expectedActorStateFingerprint = CaptureInventorySwapActorState(*live);
		prepared.sourceStateFingerprint = CaptureOrdinaryInventoryObject(live->inventory()[sourceSlot]);
		TacticalActor* checkedActor = nullptr;
		TacticalActor* checkedNpc = nullptr;
		if (!ResolveAuthoritativeGiveItem(prepared, checkedActor, checkedNpc) ||
			checkedActor != live || checkedNpc != npc) return false;
		output = prepared;
		return true;
	}
	catch (...) { return false; }
}

bool PrepareAuthoritativeDoorOpenCloseCommand(
	TacticalEntityId actor,
	TacticalWorldObjectId object,
	bool desiredOpen,
	AuthoritativeDoorOpenCloseCommand& output) noexcept
{
	if (!actor.valid() || object.grid < 0 || object.structureId == 0)
		return false;
	TacticalActor* const liveActor = ResolveLiveCommandActor(actor);
	STRUCTURE* const liveStructure = ResolveLiveWorldObject(object);
	const Ja2TacticalTurnIdentity identity =
		GetJa2TacticalWorldAdapter().liveTurnIdentity();
	if (!liveActor || !liveStructure || !identity) return false;
	UINT8 direction = 0;
	if (FindAdjacentGridEx(
			liveActor, object.grid, &direction, nullptr, FALSE, TRUE) !=
			liveActor->position().gridNo())
		return false;

	AuthoritativeDoorOpenCloseCommand prepared;
	prepared.soldier = actor;
	prepared.object = object;
	prepared.operation = desiredOpen
		? TacticalWorldObjectOperation::Open
		: TacticalWorldObjectOperation::Close;
	prepared.direction = direction;
	prepared.source = SimulationCommandSource::NetworkPeer;
	prepared.authority = TacticalCommandAuthorityPolicy::DedicatedCoop;
	prepared.expectedWorldGeneration = identity.worldGeneration;
	prepared.expectedTurnSerial = identity.serial;
	prepared.expectedActorGrid = liveActor->position().gridNo();
	prepared.expectedActorLevel = liveActor->position().level();
	prepared.expectedAnimationState =
		liveActor->animationPlayback().state();
	prepared.expectedActorStateFingerprint =
		CaptureWorldObjectActorStateFingerprint(*liveActor);
	prepared.expectedObjectFingerprint =
		CaptureWorldObjectFingerprint(*liveStructure);
	prepared.expectedActionPointCost = GetAPsToOpenDoor(liveActor);
	prepared.expectedBreathPointCost = APBPConstants[BP_OPEN_DOOR];

	TacticalActor* checkedActor = nullptr;
	STRUCTURE* checkedStructure = nullptr;
	INT16 checkedActionPoints = 0;
	INT16 checkedBreathPoints = 0;
	if (!ResolveAuthoritativeDoorOpenClose(
			prepared, checkedActor, checkedStructure,
			checkedActionPoints, checkedBreathPoints) ||
		checkedActor != liveActor || checkedStructure != liveStructure ||
		checkedActionPoints != prepared.expectedActionPointCost ||
		checkedBreathPoints != prepared.expectedBreathPointCost)
		return false;
	output = prepared;
	return true;
}

DedicatedCoopApproach PrepareDedicatedCoopDoorApproach(
	TacticalEntityId actor,
	TacticalWorldObjectId object,
	bool desiredOpen,
	MoveToGridCommand& output) noexcept
{
	if (!actor.valid() || object.grid < 0 || object.structureId == 0)
		return DedicatedCoopApproach::Refused;
	TacticalActor* const liveActor = ResolveLiveCommandActor(actor);
	STRUCTURE* const liveStructure = ResolveLiveWorldObject(object);
	if (!liveActor || !liveStructure || (StructureStandsOpen(liveStructure) != FALSE) == desiredOpen ||
		((liveStructure->fFlags & STRUCTURE_ANYDOOR) == 0 &&
			!((IsWorkingContainer(liveStructure) || IsWorkingSwitch(liveStructure)) &&
				IsContainerVisibleToPlayerTeam(*liveStructure))))
		return DedicatedCoopApproach::Refused;
	UINT8 direction = 0;
	INT32 walk = 0;
	const INT32 actionGrid = FindDoorActionGrid(*liveActor, object.grid, direction, walk);
	if (TileIsOutOfBounds(actionGrid)) return DedicatedCoopApproach::Refused;
	// Stock's check before the walk: the walk and the opening together
	// (EnoughPoints is always true outside turn-based combat).
	const INT32 cost = walk + GetAPsToOpenDoor(liveActor);
	if (cost < 0 || cost > INT16_MAX || !EnoughPoints(liveActor, static_cast<INT16>(cost), 0, FALSE))
		return DedicatedCoopApproach::TooFewPoints;
	if (actionGrid == liveActor->position().gridNo()) return DedicatedCoopApproach::Refused;
	output = MoveToGridCommand{actor, actionGrid, static_cast<std::uint16_t>(liveActor->movement().mode()), false, false,
		SimulationCommandSource::NetworkPeer, TacticalMoveOrigin::TeamAwareUi,
		TacticalPendingActionPolicy::Clear, TacticalCommandAuthorityPolicy::DedicatedCoop};
	return DedicatedCoopApproach::Ready;
}

bool PrepareDedicatedCoopFirstAidApproach(
	TacticalEntityId actor,
	TacticalEntityId target,
	MoveToGridCommand& output) noexcept
{
	if (!actor.valid() || !target.valid() || actor == target) return false;
	TacticalActor* const medic = ResolveLiveCommandActor(actor);
	TacticalActor* const patient = ResolveLiveCommandActor(target);
	if (!medic || !patient || medic == patient || !gubWorldMovementCosts ||
		TileIsOutOfBounds(medic->position().gridNo()) || TileIsOutOfBounds(patient->position().gridNo()) ||
		medic->position().level() < FIRST_LEVEL || medic->position().level() > SECOND_LEVEL ||
		patient->position().level() != medic->position().level() ||
		!FirstAidPairAdmissible(*medic, *patient) || CaptureFirstAidKitStateFingerprint(*medic) == 0)
		return false;
	UINT8 direction = 0;
	INT32 treated = NOWHERE;
	INT16 walk = 0;
	const INT32 actionGrid = FindFirstAidActionGrid(*medic, patient->position().gridNo(), direction, treated, walk);
	if (TileIsOutOfBounds(actionGrid) || actionGrid == medic->position().gridNo() ||
		WhoIsThere2(treated, patient->position().level()) != patient->identity().id() ||
		Water(actionGrid, medic->position().level())) // nobody kneels there, so no walk to it either
		return false;
	// Stock's check before the walk: the begin and the walk together
	// (EnoughPoints is always true outside turn-based combat).
	const INT32 cost = TacticalActorMedicalSession::beginActionPointCost(*medic) + walk;
	if (cost < 0 || cost > INT16_MAX || !EnoughPoints(medic, static_cast<INT16>(cost), 0, FALSE)) return false;
	output = MoveToGridCommand{actor, actionGrid, static_cast<std::uint16_t>(medic->movement().mode()), false, false,
		SimulationCommandSource::NetworkPeer, TacticalMoveOrigin::TeamAwareUi,
		TacticalPendingActionPolicy::Clear, TacticalCommandAuthorityPolicy::DedicatedCoop};
	return true;
}

DedicatedCoopApproach PrepareDedicatedCoopLootApproach(
	TacticalEntityId actor,
	std::int32_t lootGrid,
	std::uint16_t movementMode,
	MoveToGridCommand& output) noexcept
{
	TacticalActor* const merc = ResolveLiveCommandActor(actor);
	if (!merc || !CoopGroundProjectionActorReady(*merc) || !gubWorldMovementCosts || AM_AN_EPC(merc) ||
		TileIsOutOfBounds(lootGrid) || static_cast<UINT32>(lootGrid) >= GetWorldTileMapSize() ||
		ItemPoolWithinReach(merc, lootGrid)) return DedicatedCoopApproach::Refused;
	// Only to something this merc could take there, or to a mine under its flag:
	// the tile itself stays blocked for every other walk.
	ITEM_POOL* pool = nullptr;
	GetItemPool(lootGrid, &pool, static_cast<UINT8>(merc->position().level()));
	const std::size_t maximum = std::min<std::size_t>(guiNumWorldItems, gWorldItems.size());
	bool offered = FlaggedMine(lootGrid, merc->position().level()) != nullptr;
	for (std::size_t count = 0; pool && !offered; pool = pool->pNext)
	{
		if (++count > maximum || pool->iItemIndex < 0 || static_cast<std::size_t>(pool->iItemIndex) >= maximum)
			return DedicatedCoopApproach::Refused;
		TacticalCoopGroundItemCandidate candidate;
		offered = CaptureCoopNearbyLootItem(actor,
			GetJa2TacticalWorldItemDirectory().identity(static_cast<std::uint32_t>(pool->iItemIndex)), candidate);
	}
	if (!offered) return DedicatedCoopApproach::Refused;
	INT32 actionGrid = NOWHERE;
	UINT16 cost = 0;
	if (!FindItemPickupAction(*merc, lootGrid, actionGrid, cost) || actionGrid == merc->position().gridNo())
		return DedicatedCoopApproach::Refused;
	// Stock's check before the walk: the walk and the pickup together
	// (EnoughPoints is always true outside turn-based combat).
	if (cost > INT16_MAX || !EnoughPoints(merc, static_cast<INT16>(cost), 0, FALSE))
		return DedicatedCoopApproach::TooFewPoints;
	output = MoveToGridCommand{actor, actionGrid, movementMode, false, false,
		SimulationCommandSource::NetworkPeer, TacticalMoveOrigin::TeamAwareUi,
		TacticalPendingActionPolicy::Clear, TacticalCommandAuthorityPolicy::DedicatedCoop};
	return DedicatedCoopApproach::Ready;
}

SimulationCommandDomainError ValidateSimulationCommandDomain(
	const SimulationCommand& command) noexcept
{
	if (command.valueless_by_exception())
		return SimulationCommandDomainError::ValuelessCommand;
	return std::visit([](const auto& value) noexcept {
		using Command = typename std::decay<decltype(value)>::type;
		if (!IsValidSimulationCommandSource(value.source))
			return SimulationCommandDomainError::InvalidSource;
		if constexpr (
			std::is_same<Command, EndTurnCommand>::value ||
			std::is_same<Command, ChangeStanceCommand>::value ||
			std::is_same<Command, MoveToGridCommand>::value ||
			std::is_same<Command, SetFacingCommand>::value ||
			std::is_same<Command, StopMovementCommand>::value ||
			std::is_same<Command, ReloadWeaponCommand>::value ||
			std::is_same<Command,
				AuthoritativeDoorOpenCloseCommand>::value ||
			std::is_same<Command, BeginFirstAidCommand>::value ||
			std::is_same<Command, SwapInventorySlotsCommand>::value ||
			std::is_same<Command, TransferInventoryItemCommand>::value ||
			std::is_same<Command, AuthoritativePickupWorldItemCommand>::value ||
			std::is_same<Command, AuthoritativeDropInventoryItemCommand>::value ||
			std::is_same<Command, AuthoritativeConverseCommand>::value ||
			std::is_same<Command, AuthoritativeGiveItemCommand>::value ||
			std::is_same<Command, AuthoritativeDoorActionCommand>::value ||
			std::is_same<Command, AuthoritativeWeaponModeCommand>::value ||
			std::is_same<Command, AuthoritativeThrowCommand>::value ||
			std::is_same<Command, AuthoritativeAttachItemCommand>::value ||
			std::is_same<Command, AuthoritativeStealthCommand>::value ||
			std::is_same<Command, AuthoritativeTraverseCommand>::value ||
			std::is_same<Command, AuthoritativeMeleeAttackCommand>::value ||
			std::is_same<Command, AuthoritativeUseItemCommand>::value ||
			std::is_same<Command, AuthoritativeUseHandItemCommand>::value ||
			std::is_same<Command, AuthoritativeFireAtTileCommand>::value ||
			std::is_same<Command, AuthoritativeUnloadGunCommand>::value ||
			std::is_same<Command, AuthoritativeDepositMoneyCommand>::value ||
			std::is_same<Command, AuthoritativeTakeMoneyCommand>::value ||
			std::is_same<Command, AuthoritativeTrapAnswerCommand>::value ||
			std::is_same<Command, AuthoritativeScopeModeCommand>::value ||
			std::is_same<Command, AuthoritativeMoveStackCommand>::value ||
			std::is_same<Command, AuthoritativePickupPileCommand>::value ||
			std::is_same<Command, AuthoritativeDetachItemCommand>::value ||
			std::is_same<Command, AuthoritativeReloadRobotCommand>::value ||
			std::is_same<Command, AuthoritativeVehicleCommand>::value ||
			std::is_same<Command, AuthoritativeItemBoxCommand>::value)
		{
			if (!IsValidTacticalCommandAuthorityPolicyForSource(
					value.authority, value.source))
				return SimulationCommandDomainError::InvalidSource;
		}
		if constexpr (
			std::is_same<Command, EndTurnCommand>::value ||
			std::is_same<Command, SynchronizeTurnCommand>::value)
		{
			if (value.nextTeam >= MAXTEAMS)
				return SimulationCommandDomainError::InvalidTeam;
			if constexpr (
				std::is_same<Command, SynchronizeTurnCommand>::value)
				if (!IsSimulationSynchronizationSource(value.source))
					return SimulationCommandDomainError::InvalidSource;
			return SimulationCommandDomainError::None;
		}
		else if constexpr (
			std::is_same<Command, BulkReloadWeaponsCommand>::value)
		{
			if (!IsValidTacticalBulkReloadMode(value.mode))
				return SimulationCommandDomainError::InvalidBulkReloadMode;
			if (value.squad >= NUMBER_OF_SQUADS)
				return SimulationCommandDomainError::InvalidBulkReloadSquad;
			if (value.soldierCount == 0 ||
				value.soldierCount > TacticalBulkReloadActorCapacity)
				return SimulationCommandDomainError::InvalidBulkReloadRoster;
			if (value.source != SimulationCommandSource::LocalPlayer &&
				value.source != SimulationCommandSource::Replay)
				return SimulationCommandDomainError::InvalidSource;
			for (std::size_t index = 0; index < value.soldierCount; ++index)
			{
				if (!value.soldiers[index].valid() ||
					value.soldiers[index].slot >= TOTAL_SOLDIERS ||
					(index != 0 &&
						value.soldiers[index - 1].slot >=
							value.soldiers[index].slot))
					return SimulationCommandDomainError::InvalidBulkReloadRoster;
			}
			for (std::size_t index = value.soldierCount;
				index < TacticalBulkReloadActorCapacity; ++index)
				if (value.soldiers[index] != TacticalEntityId{})
					return SimulationCommandDomainError::InvalidBulkReloadRoster;
			return SimulationCommandDomainError::None;
		}
		else if constexpr (
			std::is_same<Command, ApplyWeaponConfigurationCommand>::value)
		{
			if (!value.soldier.valid() || value.soldier.slot >= TOTAL_SOLDIERS)
				return SimulationCommandDomainError::InvalidActor;
			if (!IsSimulationSystemSource(value.source))
				return SimulationCommandDomainError::InvalidSource;
			if (!IsValidTacticalWeaponConfigurationResult(value.result))
				return SimulationCommandDomainError::
					InvalidWeaponConfigurationResult;
			if (!IsValidTacticalWeaponConfigurationCause(value.cause))
				return SimulationCommandDomainError::
					InvalidWeaponConfigurationCause;
			if (!IsValidTacticalWeaponConfigurationPostApplyPolicy(
					value.postApplyPolicy))
				return SimulationCommandDomainError::
					InvalidWeaponConfigurationPostApplyPolicy;
			if (!IsValidTacticalWeaponConfigurationContinuation(
					value.continuation) ||
				!IsValidTacticalWeaponConfigurationPolicyForCause(
					value.cause, value.postApplyPolicy,
					value.continuation))
				return SimulationCommandDomainError::
					InvalidWeaponConfigurationContinuation;
			if (!IsValidTacticalEventPolicy(value.eventPolicy))
				return SimulationCommandDomainError::InvalidEventPolicy;
			if (value.handItem >= MAXITEMS)
				return SimulationCommandDomainError::InvalidAttackingWeapon;
			if (value.continuation ==
				TacticalWeaponConfigurationContinuation::
					BeginFriendlyRetaliation)
			{
				if (value.eventPolicy != TacticalEventPolicy::Replicated)
					return SimulationCommandDomainError::InvalidEventPolicy;
				if (!value.target.valid() ||
					value.target.slot >= TOTAL_SOLDIERS ||
					value.target == value.soldier)
					return SimulationCommandDomainError::InvalidTargetActor;
				if (value.targetGrid < 0 || value.targetGrid >= WORLD_MAX)
					return SimulationCommandDomainError::InvalidTargetGrid;
				if (value.targetLevel != FIRST_LEVEL &&
					value.targetLevel != SECOND_LEVEL)
					return SimulationCommandDomainError::InvalidTargetLevel;
				if (value.previousItem != 0 || value.changedItem != 0 ||
					value.inventoryPosition != TacticalNoInventoryPosition)
					return SimulationCommandDomainError::
						InvalidWeaponConfigurationContinuation;
			}
			else
			{
				if (value.target != TacticalEntityId{} ||
					value.targetGrid != TacticalNoTargetGrid ||
					value.targetLevel != 0 ||
					value.eventPolicy != TacticalEventPolicy::LocalOnly)
					return SimulationCommandDomainError::
						InvalidWeaponConfigurationContinuation;
				const bool completesHandItemChange =
					value.continuation ==
						TacticalWeaponConfigurationContinuation::
							CompleteHandItemChange;
				const bool completesEquipmentChange =
					value.continuation ==
						TacticalWeaponConfigurationContinuation::
							CompleteEquipmentChange;
				if (completesHandItemChange || completesEquipmentChange)
				{
					if (value.previousItem >= MAXITEMS ||
						value.changedItem >= MAXITEMS ||
						value.inventoryPosition >= NUM_INV_SLOTS)
						return SimulationCommandDomainError::
							InvalidWeaponConfigurationContinuation;
				}
				else if (value.previousItem != 0 ||
					value.changedItem != 0 ||
					value.inventoryPosition != TacticalNoInventoryPosition)
					return SimulationCommandDomainError::
						InvalidWeaponConfigurationContinuation;
			}
			return SimulationCommandDomainError::None;
		}
		else
		{
			if (!value.soldier.valid() || value.soldier.slot >= TOTAL_SOLDIERS)
				return SimulationCommandDomainError::InvalidActor;
			if constexpr (
				std::is_same<Command, PassInterruptCommand>::value)
			{
				// It has its own rule for who may send it: the server itself passes
				// for a merc whose owner is offline or idle.
				return IsStructurallyValidPassInterruptCommand(value)
					? SimulationCommandDomainError::None
					: SimulationCommandDomainError::InvalidInterruptPrecondition;
			}
			else if constexpr (std::is_same<Command, SwapInventorySlotsCommand>::value)
			{
				if (!IsStructurallyValidSwapInventorySlotsCommand(value) ||
					value.expectedAnimationState >= NUMANIMATIONSTATES)
					return SimulationCommandDomainError::InvalidInventorySwapPrecondition;
				return TileIsOutOfBounds(value.expectedActorGrid)
					? SimulationCommandDomainError::InvalidActorGrid : SimulationCommandDomainError::None;
			}
			else if constexpr (std::is_same<Command, TransferInventoryItemCommand>::value)
			{
				if (!IsStructurallyValidTransferInventoryItemCommand(value) ||
					value.expectedAnimationState >= NUMANIMATIONSTATES ||
					value.expectedTargetAnimationState >= NUMANIMATIONSTATES)
					return SimulationCommandDomainError::InvalidInventoryTransferPrecondition;
				if (value.target.slot >= TOTAL_SOLDIERS) return SimulationCommandDomainError::InvalidTargetActor;
				if (TileIsOutOfBounds(value.expectedActorGrid)) return SimulationCommandDomainError::InvalidActorGrid;
				return TileIsOutOfBounds(value.expectedTargetGrid)
					? SimulationCommandDomainError::InvalidTargetGrid : SimulationCommandDomainError::None;
			}
			else if constexpr (std::is_same<Command, AuthoritativePickupWorldItemCommand>::value)
			{
				if (!IsStructurallyValidAuthoritativePickupWorldItemCommand(value) ||
					value.expectedAnimationState >= NUMANIMATIONSTATES)
					return SimulationCommandDomainError::InvalidAuthoritativePickupPrecondition;
				return TileIsOutOfBounds(value.expectedActorGrid)
					? SimulationCommandDomainError::InvalidActorGrid : SimulationCommandDomainError::None;
			}
			else if constexpr (std::is_same<Command, AuthoritativeGiveItemCommand>::value)
			{
				if (!IsStructurallyValidAuthoritativeGiveItemCommand(value) ||
					value.expectedAnimationState >= NUMANIMATIONSTATES)
					return SimulationCommandDomainError::InvalidGivePrecondition;
				if (value.target.slot >= TOTAL_SOLDIERS) return SimulationCommandDomainError::InvalidTargetActor;
				if (TileIsOutOfBounds(value.expectedActorGrid)) return SimulationCommandDomainError::InvalidActorGrid;
				return TileIsOutOfBounds(value.expectedTargetGrid)
					? SimulationCommandDomainError::InvalidTargetGrid : SimulationCommandDomainError::None;
			}
			else if constexpr (std::is_same<Command, AuthoritativeStealthCommand>::value)
			{
				return IsStructurallyValidAuthoritativeStealthCommand(value)
					? SimulationCommandDomainError::None : SimulationCommandDomainError::InvalidActor;
			}
			else if constexpr (std::is_same<Command, AuthoritativeUnloadGunCommand>::value)
			{
				return IsStructurallyValidAuthoritativeUnloadGunCommand(value) && value.soldier.slot < TOTAL_SOLDIERS
					? SimulationCommandDomainError::None : SimulationCommandDomainError::InvalidActor;
			}
			else if constexpr (std::is_same<Command, AuthoritativeDepositMoneyCommand>::value)
			{
				return IsStructurallyValidAuthoritativeDepositMoneyCommand(value) && value.soldier.slot < TOTAL_SOLDIERS
					? SimulationCommandDomainError::None : SimulationCommandDomainError::InvalidActor;
			}
			else if constexpr (std::is_same<Command, AuthoritativeVehicleCommand>::value)
			{
				if (!IsStructurallyValidAuthoritativeVehicleCommand(value) || value.soldier.slot >= TOTAL_SOLDIERS)
					return SimulationCommandDomainError::InvalidActor;
				return value.vehicle.slot < TOTAL_SOLDIERS
					? SimulationCommandDomainError::None : SimulationCommandDomainError::InvalidTargetActor;
			}
			else if constexpr (std::is_same<Command, AuthoritativeTakeMoneyCommand>::value)
			{
				return IsStructurallyValidAuthoritativeTakeMoneyCommand(value) && value.soldier.slot < TOTAL_SOLDIERS
					? SimulationCommandDomainError::None : SimulationCommandDomainError::InvalidActor;
			}
			else if constexpr (std::is_same<Command, AuthoritativeTrapAnswerCommand>::value)
			{
				if (!IsStructurallyValidAuthoritativeTrapAnswerCommand(value) || value.soldier.slot >= TOTAL_SOLDIERS)
					return SimulationCommandDomainError::InvalidActor;
				return TileIsOutOfBounds(value.grid)
					? SimulationCommandDomainError::InvalidTargetGrid : SimulationCommandDomainError::None;
			}
			else if constexpr (std::is_same<Command, AuthoritativeMoveStackCommand>::value)
			{
				return IsStructurallyValidAuthoritativeMoveStackCommand(value) && value.soldier.slot < TOTAL_SOLDIERS &&
					value.target.slot < TOTAL_SOLDIERS
					? SimulationCommandDomainError::None : SimulationCommandDomainError::InvalidActor;
			}
			else if constexpr (std::is_same<Command, AuthoritativePickupPileCommand>::value)
			{
				if (!IsStructurallyValidAuthoritativePickupPileCommand(value) || value.soldier.slot >= TOTAL_SOLDIERS)
					return SimulationCommandDomainError::InvalidActor;
				return TileIsOutOfBounds(value.grid)
					? SimulationCommandDomainError::InvalidTargetGrid : SimulationCommandDomainError::None;
			}
			else if constexpr (std::is_same<Command, AuthoritativeDetachItemCommand>::value)
			{
				return IsStructurallyValidAuthoritativeDetachItemCommand(value) && value.soldier.slot < TOTAL_SOLDIERS &&
					value.item < MAXITEMS
					? SimulationCommandDomainError::None : SimulationCommandDomainError::InvalidActor;
			}
			else if constexpr (std::is_same<Command, AuthoritativeItemBoxCommand>::value)
			{
				return IsStructurallyValidAuthoritativeItemBoxCommand(value) && value.soldier.slot < TOTAL_SOLDIERS &&
					value.order.item < MAXITEMS
					? SimulationCommandDomainError::None : SimulationCommandDomainError::InvalidActor;
			}
			else if constexpr (std::is_same<Command, AuthoritativeReloadRobotCommand>::value)
			{
				if (!IsStructurallyValidAuthoritativeReloadRobotCommand(value) || value.soldier.slot >= TOTAL_SOLDIERS)
					return SimulationCommandDomainError::InvalidActor;
				if (value.robot.slot >= TOTAL_SOLDIERS) return SimulationCommandDomainError::InvalidTargetActor;
				if (TileIsOutOfBounds(value.expectedActorGrid)) return SimulationCommandDomainError::InvalidActorGrid;
				return TileIsOutOfBounds(value.expectedRobotGrid)
					? SimulationCommandDomainError::InvalidTargetGrid : SimulationCommandDomainError::None;
			}
			else if constexpr (std::is_same<Command, AuthoritativeFireAtTileCommand>::value)
			{
				if (!IsStructurallyValidAuthoritativeFireAtTileCommand(value) || value.soldier.slot >= TOTAL_SOLDIERS)
					return SimulationCommandDomainError::InvalidActor;
				for (std::size_t tile = 0; tile < value.spreadCount; ++tile)
					if (TileIsOutOfBounds(value.spread[tile])) return SimulationCommandDomainError::InvalidTargetGrid;
				return TileIsOutOfBounds(value.targetGrid)
					? SimulationCommandDomainError::InvalidTargetGrid : SimulationCommandDomainError::None;
			}
			else if constexpr (std::is_same<Command, AuthoritativeUseHandItemCommand>::value)
			{
				if (!IsStructurallyValidAuthoritativeUseHandItemCommand(value) || value.soldier.slot >= TOTAL_SOLDIERS)
					return SimulationCommandDomainError::InvalidActor;
				if (TileIsOutOfBounds(value.expectedActorGrid)) return SimulationCommandDomainError::InvalidActorGrid;
				return TileIsOutOfBounds(value.targetGrid)
					? SimulationCommandDomainError::InvalidTargetGrid : SimulationCommandDomainError::None;
			}
			else if constexpr (std::is_same<Command, AuthoritativeUseItemCommand>::value)
			{
				return IsStructurallyValidAuthoritativeUseItemCommand(value) && value.soldier.slot < TOTAL_SOLDIERS
					? SimulationCommandDomainError::None : SimulationCommandDomainError::InvalidActor;
			}
			else if constexpr (std::is_same<Command, AuthoritativeMeleeAttackCommand>::value)
			{
				if (!IsStructurallyValidAuthoritativeMeleeAttackCommand(value) || value.soldier.slot >= TOTAL_SOLDIERS)
					return SimulationCommandDomainError::InvalidActor;
				if (value.target.slot >= TOTAL_SOLDIERS) return SimulationCommandDomainError::InvalidTargetActor;
				if (TileIsOutOfBounds(value.expectedActorGrid)) return SimulationCommandDomainError::InvalidActorGrid;
				return TileIsOutOfBounds(value.expectedTargetGrid)
					? SimulationCommandDomainError::InvalidTargetGrid : SimulationCommandDomainError::None;
			}
			else if constexpr (std::is_same<Command, AuthoritativeTraverseCommand>::value)
			{
				if (!IsStructurallyValidAuthoritativeTraverseCommand(value)) return SimulationCommandDomainError::InvalidActor;
				return TileIsOutOfBounds(value.expectedGrid)
					? SimulationCommandDomainError::InvalidActorGrid : SimulationCommandDomainError::None;
			}
			else if constexpr (std::is_same<Command, AuthoritativeAttachItemCommand>::value)
			{
				return IsStructurallyValidAuthoritativeAttachItemCommand(value)
					? SimulationCommandDomainError::None : SimulationCommandDomainError::InvalidInventorySwapPrecondition;
			}
			else if constexpr (std::is_same<Command, AuthoritativeThrowCommand>::value)
			{
				if (!IsStructurallyValidAuthoritativeThrowCommand(value) || value.expectedHandItem >= MAXITEMS)
					return SimulationCommandDomainError::InvalidAttackingWeapon;
				return value.targetGrid >= WORLD_MAX ? SimulationCommandDomainError::InvalidTargetGrid
					: SimulationCommandDomainError::None;
			}
			else if constexpr (std::is_same<Command, AuthoritativeWeaponModeCommand>::value)
			{
				return IsStructurallyValidAuthoritativeWeaponModeCommand(value) && value.expectedHandItem < MAXITEMS
					? SimulationCommandDomainError::None : SimulationCommandDomainError::InvalidAttackingWeapon;
			}
			else if constexpr (std::is_same<Command, AuthoritativeScopeModeCommand>::value)
			{
				return IsStructurallyValidAuthoritativeScopeModeCommand(value) && value.expectedHandItem < MAXITEMS
					? SimulationCommandDomainError::None : SimulationCommandDomainError::InvalidAttackingWeapon;
			}
			else if constexpr (std::is_same<Command, AuthoritativeDoorActionCommand>::value)
			{
				if (!IsStructurallyValidAuthoritativeDoorActionCommand(value) ||
					value.expectedAnimationState >= NUMANIMATIONSTATES)
					return SimulationCommandDomainError::InvalidWorldObjectPrecondition;
				if (value.object.grid >= WORLD_MAX) return SimulationCommandDomainError::InvalidObjectGrid;
				return value.expectedActorGrid >= WORLD_MAX
					? SimulationCommandDomainError::InvalidActorGrid : SimulationCommandDomainError::None;
			}
			else if constexpr (std::is_same<Command, AuthoritativeConverseCommand>::value)
			{
				return IsStructurallyValidAuthoritativeConverseCommand(value)
					? SimulationCommandDomainError::None
					: SimulationCommandDomainError::InvalidConversationPrecondition;
			}
			else if constexpr (std::is_same<Command, AuthoritativeDropInventoryItemCommand>::value)
			{
				if (!IsStructurallyValidAuthoritativeDropInventoryItemCommand(value) ||
					value.expectedAnimationState >= NUMANIMATIONSTATES)
					return SimulationCommandDomainError::InvalidAuthoritativeDropPrecondition;
				return TileIsOutOfBounds(value.expectedActorGrid)
					? SimulationCommandDomainError::InvalidActorGrid : SimulationCommandDomainError::None;
			}
			else if constexpr (std::is_same<Command, BeginFirstAidCommand>::value)
			{
				if (!IsStructurallyValidBeginFirstAidCommand(value) ||
					value.expectedAnimationState >= NUMANIMATIONSTATES ||
					value.expectedTargetAnimationState >= NUMANIMATIONSTATES)
					return SimulationCommandDomainError::InvalidFirstAidPrecondition;
				if (value.target.slot >= TOTAL_SOLDIERS)
					return SimulationCommandDomainError::InvalidTargetActor;
				if (TileIsOutOfBounds(value.expectedActorGrid))
					return SimulationCommandDomainError::InvalidActorGrid;
				if (TileIsOutOfBounds(value.expectedTargetGrid))
					return SimulationCommandDomainError::InvalidTargetGrid;
				if (value.expectedHandItem >= MAXITEMS)
					return SimulationCommandDomainError::InvalidAttackingWeapon;
				return SimulationCommandDomainError::None;
			}
			else if constexpr (
				std::is_same<Command,
					AuthoritativeDoorOpenCloseCommand>::value)
			{
				if (!IsStructurallyValidAuthoritativeDoorOpenCloseCommand(
						value))
					return SimulationCommandDomainError::
						InvalidWorldObjectPrecondition;
				if (value.object.grid < 0 || value.object.grid >= WORLD_MAX)
					return SimulationCommandDomainError::InvalidObjectGrid;
				if (value.expectedActorGrid < 0 ||
					value.expectedActorGrid >= WORLD_MAX)
					return SimulationCommandDomainError::InvalidActorGrid;
				if (value.expectedActorLevel != FIRST_LEVEL)
					return SimulationCommandDomainError::InvalidActorLevel;
				if (value.expectedAnimationState >= NUMANIMATIONSTATES)
					return SimulationCommandDomainError::
						InvalidWorldObjectPrecondition;
				if (!IsValidTacticalDirection(value.direction))
					return SimulationCommandDomainError::InvalidDirection;
				if (value.operation != TacticalWorldObjectOperation::Open &&
					value.operation != TacticalWorldObjectOperation::Close)
					return SimulationCommandDomainError::
						InvalidWorldObjectOperation;
				return SimulationCommandDomainError::None;
			}
			else if constexpr (
				std::is_same<Command,
					SystemWorldObjectInteractionCommand>::value)
			{
				if (!IsSimulationSystemSource(value.source))
					return SimulationCommandDomainError::InvalidSource;
				if (!IsValidTacticalWorldObjectOperation(value.operation))
					return SimulationCommandDomainError::
						InvalidWorldObjectOperation;
				if (!IsValidTacticalWorldObjectOrigin(value.origin))
					return SimulationCommandDomainError::
						InvalidWorldObjectOrigin;
				if (!IsValidTacticalWorldObjectContinuation(
						value.continuation))
					return SimulationCommandDomainError::
						InvalidWorldObjectContinuation;
				if (!IsValidTacticalEventPolicy(value.eventPolicy))
					return SimulationCommandDomainError::InvalidEventPolicy;
				if (!IsStructurallyValidSystemWorldObjectInteractionCommand(
						value))
					return SimulationCommandDomainError::
						InvalidWorldObjectPrecondition;
				if (value.object.grid < 0 || value.object.grid >= WORLD_MAX)
					return SimulationCommandDomainError::InvalidObjectGrid;
				if (value.expectedGrid >= WORLD_MAX)
					return SimulationCommandDomainError::InvalidActorGrid;
				if (value.expectedAnimationState >= NUMANIMATIONSTATES)
					return SimulationCommandDomainError::
						InvalidWorldObjectPrecondition;
				if (value.expectedDestinationGrid !=
						TacticalWorldObjectNoExpectedGrid &&
					value.expectedDestinationGrid >= WORLD_MAX)
					return SimulationCommandDomainError::InvalidDestinationGrid;
				if (value.movementMode !=
						TacticalWorldObjectNoExpectedAnimation &&
					(value.movementMode >= NUMANIMATIONSTATES ||
					 (gAnimControl[value.movementMode].uiFlags &
						 ANIM_MOVING) == 0))
					return SimulationCommandDomainError::InvalidMovementMode;
				return SimulationCommandDomainError::None;
			}
			else if constexpr (std::is_same<Command, ChangeStanceCommand>::value)
			{
				if (!IsValidTacticalEventPolicy(value.eventPolicy))
					return SimulationCommandDomainError::InvalidEventPolicy;
				if ((value.source == SimulationCommandSource::NetworkPeer ||
					 value.authority ==
						 TacticalCommandAuthorityPolicy::DedicatedCoop) &&
					value.eventPolicy != TacticalEventPolicy::LocalOnly)
					return SimulationCommandDomainError::InvalidEventPolicy;
				return value.stance == ANIM_STAND ||
					value.stance == ANIM_CROUCH ||
					value.stance == ANIM_PRONE
						? SimulationCommandDomainError::None
						: SimulationCommandDomainError::InvalidStance;
			}
			else if constexpr (std::is_same<Command, BeginFireWeaponCommand>::value)
			{
				if (value.targetGrid < 0 || value.targetGrid >= WORLD_MAX)
					return SimulationCommandDomainError::InvalidTargetGrid;
				if (value.targetLevel != FIRST_LEVEL &&
					value.targetLevel != SECOND_LEVEL)
					return SimulationCommandDomainError::InvalidTargetLevel;
				if (value.targetCubeLevel < 0 ||
					value.targetCubeLevel > PROFILE_Z_SIZE)
					return SimulationCommandDomainError::InvalidTargetCubeLevel;
			return SimulationCommandDomainError::None;
		}
		else if constexpr (
			std::is_same<Command, AimedFirearmAttackCommand>::value)
		{
			if (!value.soldier.valid() ||
				value.soldier.slot >= TOTAL_SOLDIERS)
				return SimulationCommandDomainError::InvalidActor;
			if (!value.target.valid() || value.target == value.soldier ||
				value.target.slot >= TOTAL_SOLDIERS)
				return SimulationCommandDomainError::InvalidTargetActor;
			if (value.expectedTargetGrid < 0 ||
				value.expectedTargetGrid >= WORLD_MAX)
				return SimulationCommandDomainError::InvalidTargetGrid;
			if (value.expectedTargetLevel != FIRST_LEVEL &&
				value.expectedTargetLevel != SECOND_LEVEL)
				return SimulationCommandDomainError::InvalidTargetLevel;
			if (value.aimTime > TacticalMaximumAimedFirearmAimTime)
				return SimulationCommandDomainError::InvalidAimTime;
			if (value.expectedHandItem == 0 ||
				value.expectedHandItem >= MAXITEMS)
				return SimulationCommandDomainError::InvalidAttackingWeapon;
			if (!IsSimulationSynchronizationSource(value.source))
				return SimulationCommandDomainError::InvalidSource;
			return SimulationCommandDomainError::None;
		}
		else if constexpr (
				std::is_same<Command, BeginSelectedFireWeaponCommand>::value)
			{
				if (!IsSimulationSystemSource(value.source))
					return SimulationCommandDomainError::InvalidSource;
				if (value.targetGrid < 0 || value.targetGrid >= WORLD_MAX)
					return SimulationCommandDomainError::InvalidTargetGrid;
				if (value.targetLevel != FIRST_LEVEL &&
					value.targetLevel != SECOND_LEVEL)
					return SimulationCommandDomainError::InvalidTargetLevel;
				if (value.targetCubeLevel < 0 ||
					value.targetCubeLevel > PROFILE_Z_SIZE)
					return SimulationCommandDomainError::InvalidTargetCubeLevel;
				if (value.attackingHand >= NUM_INV_SLOTS)
					return SimulationCommandDomainError::InvalidAttackingHand;
				if (value.attackingWeapon >= MAXITEMS)
					return SimulationCommandDomainError::InvalidAttackingWeapon;
				return SimulationCommandDomainError::None;
			}
			else if constexpr (
				std::is_same<Command, SynchronizeActorFireCommand>::value)
			{
				if (!IsSimulationSynchronizationSource(value.source))
					return SimulationCommandDomainError::InvalidSource;
				if (value.targetGrid < 0 || value.targetGrid >= WORLD_MAX)
					return SimulationCommandDomainError::InvalidTargetGrid;
				if (value.targetLevel != FIRST_LEVEL &&
					value.targetLevel != SECOND_LEVEL)
					return SimulationCommandDomainError::InvalidTargetLevel;
				if (value.targetCubeLevel < 0 ||
					value.targetCubeLevel > PROFILE_Z_SIZE)
					return SimulationCommandDomainError::InvalidTargetCubeLevel;
				if (value.attackingWeapon >= MAXITEMS)
					return SimulationCommandDomainError::InvalidAttackingWeapon;
				return SimulationCommandDomainError::None;
			}
			else if constexpr (std::is_same<Command, MoveToGridCommand>::value)
			{
				if (value.destinationGrid < 0 || value.destinationGrid >= WORLD_MAX)
					return SimulationCommandDomainError::InvalidDestinationGrid;
				if (value.movementMode >= NUMANIMATIONSTATES ||
					(gAnimControl[value.movementMode].uiFlags & ANIM_MOVING) == 0)
					return SimulationCommandDomainError::InvalidMovementMode;
				if (!IsValidTacticalMoveOrigin(value.origin))
					return SimulationCommandDomainError::InvalidMoveOrigin;
				if (!IsValidTacticalPendingActionPolicy(value.pendingAction))
					return SimulationCommandDomainError::InvalidPendingActionPolicy;
				return SimulationCommandDomainError::None;
			}
			else if constexpr (
				std::is_same<Command, SynchronizeActorPathCommand>::value)
			{
				if (!IsSimulationSynchronizationSource(value.source))
					return SimulationCommandDomainError::InvalidSource;
				if (value.reportedGrid < 0 ||
					value.reportedGrid >= WORLD_MAX)
					return SimulationCommandDomainError::InvalidReportedGrid;
				if (value.destinationGrid < 0 ||
					value.destinationGrid >= WORLD_MAX)
					return SimulationCommandDomainError::InvalidDestinationGrid;
				if (value.movementState >= NUMANIMATIONSTATES)
					return SimulationCommandDomainError::InvalidMovementMode;
				if (value.pathSize > TacticalReplicatedPathCapacity ||
					value.currentPathIndex > value.pathSize)
					return SimulationCommandDomainError::InvalidReplicatedPath;
				return SimulationCommandDomainError::None;
			}
			else if constexpr (std::is_same<Command, SetFacingCommand>::value)
			{
				if (!IsValidTacticalEventPolicy(value.eventPolicy))
					return SimulationCommandDomainError::InvalidEventPolicy;
				if ((value.source == SimulationCommandSource::NetworkPeer ||
					 value.authority ==
						 TacticalCommandAuthorityPolicy::DedicatedCoop) &&
					value.eventPolicy != TacticalEventPolicy::LocalOnly)
					return SimulationCommandDomainError::InvalidEventPolicy;
				return IsValidTacticalDirection(value.direction)
					? SimulationCommandDomainError::None
					: SimulationCommandDomainError::InvalidDirection;
			}
			else if constexpr (
				std::is_same<Command, SetStealthModeCommand>::value ||
				std::is_same<Command, StopMovementCommand>::value ||
				std::is_same<Command, CancelDragCommand>::value ||
				std::is_same<Command, CycleWeaponModeCommand>::value ||
				std::is_same<Command, ReloadWeaponCommand>::value)
			{
				return SimulationCommandDomainError::None;
			}
			else if constexpr (
				std::is_same<Command, SynchronizeActorStopCommand>::value)
			{
				if (!IsSimulationSynchronizationSource(value.source))
					return SimulationCommandDomainError::InvalidSource;
				if (value.reportedGrid < 0 ||
					value.reportedGrid >= WORLD_MAX)
					return SimulationCommandDomainError::InvalidReportedGrid;
				if (value.positionX < 0 || value.positionY < 0 ||
					value.positionX >= WORLD_COORD_COLS ||
					value.positionY >= WORLD_COORD_ROWS)
					return SimulationCommandDomainError::
						InvalidReplicatedPosition;
				if (GETWORLDINDEXFROMWORLDCOORDS(
						value.positionY, value.positionX) != value.reportedGrid)
					return SimulationCommandDomainError::
						InvalidReplicatedPosition;
				return IsValidTacticalDirection(value.direction)
					? SimulationCommandDomainError::None
					: SimulationCommandDomainError::InvalidDirection;
			}
			else if constexpr (
				std::is_same<Command, SynchronizeActorVitalsCommand>::value)
			{
				return IsSimulationSynchronizationSource(value.source)
					? SimulationCommandDomainError::None
					: SimulationCommandDomainError::InvalidSource;
			}
			else if constexpr (
				std::is_same<Command, SetWeaponReadyCommand>::value)
			{
				return IsValidTacticalDirection(value.direction)
					? SimulationCommandDomainError::None
					: SimulationCommandDomainError::InvalidDirection;
			}
			else if constexpr (std::is_same<Command, CycleScopeModeCommand>::value)
			{
				return value.targetGrid == TacticalNoTargetGrid ||
					(value.targetGrid >= 0 && value.targetGrid < WORLD_MAX)
					? SimulationCommandDomainError::None
					: SimulationCommandDomainError::InvalidTargetGrid;
			}
			else if constexpr (std::is_same<Command, TraverseObstacleCommand>::value)
			{
				if (!IsValidTacticalTraversalKind(value.kind))
					return SimulationCommandDomainError::InvalidTraversalKind;
				if (!IsValidTacticalTraversalOrigin(value.origin))
					return SimulationCommandDomainError::InvalidTraversalOrigin;
				if (!IsValidTacticalTraversalContinuation(
						value.continuation))
					return SimulationCommandDomainError::
						InvalidTraversalContinuation;
				if (!IsValidTacticalEventPolicy(value.eventPolicy))
					return SimulationCommandDomainError::InvalidEventPolicy;
				if (!IsStructurallyValidTacticalTraversalCommand(value))
					return SimulationCommandDomainError::
						InvalidTraversalPrecondition;
				if (value.origin == TacticalTraversalOrigin::PlayerIntent)
					return SimulationCommandDomainError::None;
				if (value.expectedGrid >= WORLD_MAX)
					return SimulationCommandDomainError::InvalidActorGrid;
				if (value.expectedAnimationState >= NUMANIMATIONSTATES)
					return SimulationCommandDomainError::
						InvalidTraversalPrecondition;
				if (value.origin ==
					TacticalTraversalOrigin::PathCompletion)
				{
					if (value.expectedFinalDestination >= WORLD_MAX)
						return SimulationCommandDomainError::
							InvalidDestinationGrid;
					if (value.movementAnimationState >= NUMANIMATIONSTATES)
						return SimulationCommandDomainError::
							InvalidMovementMode;
					if ((gAnimControl[value.movementAnimationState].uiFlags &
						ANIM_MOVING) == 0)
						return SimulationCommandDomainError::
							InvalidMovementMode;
				}
				return SimulationCommandDomainError::None;
			}
			else if constexpr (
				std::is_same<Command, ActivateWorldObjectCommand>::value ||
				std::is_same<Command, ApproachWorldObjectCommand>::value)
			{
				if (value.object.grid < 0 || value.object.grid >= WORLD_MAX)
					return SimulationCommandDomainError::InvalidObjectGrid;
				if (!IsValidTacticalDirection(value.direction))
					return SimulationCommandDomainError::InvalidDirection;
				if constexpr (
					std::is_same<Command, ApproachWorldObjectCommand>::value)
				{
					if (value.destinationGrid < 0 ||
						value.destinationGrid >= WORLD_MAX)
						return SimulationCommandDomainError::InvalidDestinationGrid;
					if (value.movementMode >= NUMANIMATIONSTATES ||
						(gAnimControl[value.movementMode].uiFlags &
							ANIM_MOVING) == 0)
						return SimulationCommandDomainError::InvalidMovementMode;
				}
				return SimulationCommandDomainError::None;
			}
			else if constexpr (
				std::is_same<Command, StartConversationCommand>::value ||
				std::is_same<Command, ApproachConversationCommand>::value)
			{
				if (!value.target.valid() ||
					value.target.slot >= TOTAL_SOLDIERS ||
					value.target == value.soldier)
					return SimulationCommandDomainError::InvalidTargetActor;
				if constexpr (
					std::is_same<Command, ApproachConversationCommand>::value)
				{
					if (value.destinationGrid < 0 ||
						value.destinationGrid >= WORLD_MAX)
						return SimulationCommandDomainError::InvalidDestinationGrid;
					if (value.movementMode >= NUMANIMATIONSTATES ||
						(gAnimControl[value.movementMode].uiFlags &
							ANIM_MOVING) == 0)
						return SimulationCommandDomainError::InvalidMovementMode;
				}
				return SimulationCommandDomainError::None;
			}
			else if constexpr (
				std::is_same<Command, EnterVehicleCommand>::value ||
				std::is_same<Command, ApproachVehicleCommand>::value)
			{
				if (!value.vehicle.valid() ||
					value.vehicle.slot >= TOTAL_SOLDIERS ||
					value.vehicle == value.soldier)
					return SimulationCommandDomainError::InvalidTargetActor;
				if (!IsValidTacticalDirection(value.direction))
					return SimulationCommandDomainError::InvalidDirection;
				if (value.seatIndex >= TacticalMaximumVehicleSeats)
					return SimulationCommandDomainError::InvalidVehicleSeat;
				if constexpr (
					std::is_same<Command, ApproachVehicleCommand>::value)
				{
					if (value.destinationGrid < 0 ||
						value.destinationGrid >= WORLD_MAX)
						return SimulationCommandDomainError::InvalidDestinationGrid;
					if (value.movementMode >= NUMANIMATIONSTATES ||
						(gAnimControl[value.movementMode].uiFlags &
							ANIM_MOVING) == 0)
						return SimulationCommandDomainError::InvalidMovementMode;
				}
				return SimulationCommandDomainError::None;
			}
			else if constexpr (
				std::is_same<Command, PickupWorldItemCommand>::value)
			{
				if (!IsValidTacticalWorldItemPickupKind(value.kind))
					return SimulationCommandDomainError::InvalidWorldItemPickupKind;
				if (value.grid < 0 || value.grid >= WORLD_MAX)
					return SimulationCommandDomainError::InvalidObjectGrid;
				if (value.renderHeight < 0)
					return SimulationCommandDomainError::
						InvalidWorldItemRenderHeight;
				if (value.kind ==
						TacticalWorldItemPickupKind::SpecificItem
					? !value.item.valid() ||
						value.item.slot > TacticalMaximumWorldItemSlot
					: value.item != TacticalWorldItemId{})
					return SimulationCommandDomainError::InvalidWorldItem;
				return SimulationCommandDomainError::None;
			}
			else if constexpr (
				std::is_same<Command, StealFromActorCommand>::value)
			{
				if (!value.target.valid() ||
					value.target.slot >= TOTAL_SOLDIERS ||
					value.target == value.soldier)
					return SimulationCommandDomainError::InvalidTargetActor;
				if (value.targetGrid < 0 || value.targetGrid >= WORLD_MAX)
					return SimulationCommandDomainError::InvalidTargetGrid;
				if (value.targetLevel != FIRST_LEVEL &&
					value.targetLevel != SECOND_LEVEL)
					return SimulationCommandDomainError::InvalidTargetLevel;
				return SimulationCommandDomainError::None;
			}
			else if constexpr (
				std::is_same<Command, ExchangePositionsCommand>::value)
			{
				if (!value.target.valid() ||
					value.target.slot >= TOTAL_SOLDIERS ||
					value.target == value.soldier)
					return SimulationCommandDomainError::InvalidTargetActor;
				if (value.soldierGrid < 0 || value.soldierGrid >= WORLD_MAX)
					return SimulationCommandDomainError::InvalidActorGrid;
				if (value.targetGrid < 0 || value.targetGrid >= WORLD_MAX)
					return SimulationCommandDomainError::InvalidTargetGrid;
				if (value.level != FIRST_LEVEL &&
					value.level != SECOND_LEVEL)
					return SimulationCommandDomainError::InvalidActorLevel;
				return SimulationCommandDomainError::None;
			}
		}
		return SimulationCommandDomainError::ValuelessCommand;
	}, command);
}

bool BindSimulationCommandExecutionSink(
	SimulationCommandExecutionSink& sink) noexcept
{
	SimulationCommandExecutionSink*& bound = ApplicationExecutionSink();
	if (bound && bound != &sink) return false;
	bound = &sink;
	return true;
}

void BeginSimulationCommandFrameBudget(
	std::uint64_t frameSequence, std::size_t maximumCommands) noexcept
{
	SimulationCommandFrameBudget& budget = FrameBudget();
	if (budget.initialized && budget.frameSequence == frameSequence) return;
	budget.frameSequence = frameSequence;
	budget.maximumCommands = maximumCommands;
	budget.consumedCommands = 0;
	budget.initialized = true;
}

std::size_t RemainingSimulationCommandFrameBudget(
	std::size_t requestedMaximum) noexcept
{
	const SimulationCommandFrameBudget& budget = FrameBudget();
	const std::size_t remaining = budget.consumedCommands < budget.maximumCommands
		? budget.maximumCommands - budget.consumedCommands : 0;
	return requestedMaximum < remaining ? requestedMaximum : remaining;
}

void ConsumeSimulationCommandFrameBudget(std::size_t commands) noexcept
{
	SimulationCommandFrameBudget& budget = FrameBudget();
	const std::size_t remaining = budget.consumedCommands < budget.maximumCommands
		? budget.maximumCommands - budget.consumedCommands : 0;
	budget.consumedCommands += commands < remaining ? commands : remaining;
}

CommandProcessingResult ExecuteSimulationCommandsThrough(std::uint64_t tick)
{
	return ExecuteSimulationCommands(
		[tick](
			auto& runtime,
			SimulationCommandExecutionSink* observer) {
			return runtime.executeCommandsThrough(tick, observer);
		});
}

CommandProcessingResult ExecuteSimulationCommandsThrough(
	std::uint64_t tick, std::size_t maximumCommands)
{
	return ExecuteSimulationCommands(
		[tick, maximumCommands](
			auto& runtime,
			SimulationCommandExecutionSink* observer) {
			return runtime.executeCommandsThrough(
				tick, maximumCommands, observer);
		});
}

CommandProcessingResult ExecuteSimulationCommandsThrough(
	std::uint64_t tick, std::size_t maximumCommands,
	SimulationCommandExecutionSink& sink)
{
	return ExecuteSimulationCommands(
		[tick, maximumCommands](
			auto& runtime,
			SimulationCommandExecutionSink* observer) {
			return runtime.executeCommandsThrough(
				tick, maximumCommands, observer);
		}, &sink);
}

SimulationCommandDispatchResult TryDispatchSimulationCommandNow(
	SimulationCommand command) noexcept
{
	GameContext& game = GetGameContext();
	SimulationCommandDispatchResult result;
	result.tick = game.runtime().simulationTicks().completedTickSequence();
	if (RemainingSimulationCommandFrameBudget(1) == 0)
	{
		result.status = SimulationCommandDispatchStatus::FrameBudgetExhausted;
		return result;
	}
	if (game.commands().hasReadyThrough(result.tick))
	{
		result.status =
			SimulationCommandDispatchStatus::AuthoritativeBackpressure;
		return result;
	}
	if (game.commands().sequenceExhausted())
	{
		result.status = SimulationCommandDispatchStatus::SequenceExhausted;
		return result;
	}

	try
	{
		result.sequence = game.submitCommand(result.tick, std::move(command));
		result.submitted = true;
	}
	catch (const std::overflow_error&)
	{
		result.status = SimulationCommandDispatchStatus::SequenceExhausted;
		return result;
	}
	catch (...)
	{
		result.status = SimulationCommandDispatchStatus::SubmissionFailure;
		return result;
	}

	ConsumeSimulationCommandFrameBudget(1);
	try
	{
		const ExpectedCommandProcessingResult processed =
			ExecuteExpectedSimulationCommand(result.tick, result.sequence);
		switch (processed.status)
		{
			case ExpectedCommandProcessStatus::Processed:
				result.status = processed.processing.applied == 1
					? SimulationCommandDispatchStatus::Applied
					: SimulationCommandDispatchStatus::Discarded;
				break;
			case ExpectedCommandProcessStatus::Retry:
				result.status = SimulationCommandDispatchStatus::RetryDeferred;
				break;
			case ExpectedCommandProcessStatus::NoCommandReady:
			case ExpectedCommandProcessStatus::DifferentCommandReady:
			case ExpectedCommandProcessStatus::QueueChanged:
				result.status = SimulationCommandDispatchStatus::QueueChanged;
				break;
		}
	}
	catch (...)
	{
		result.status = SimulationCommandDispatchStatus::RetryDeferred;
	}
	return result;
}

namespace
{
	SimulationCommandDispatchResult TryDispatchRetainedSimulationCommand(
		SimulationCommand command,
		SimulationCommandSource requiredSource) noexcept
	{
		SimulationCommandDispatchResult invalid;
		invalid.tick =
			GetGameContext().runtime().simulationTicks().completedTickSequence();
		const bool ownedByRequiredSource =
			!command.valueless_by_exception() &&
			std::visit([requiredSource](const auto& value) noexcept {
				return value.source == requiredSource;
			}, command);
		if (!ownedByRequiredSource ||
			ValidateSimulationCommandDomain(command) !=
				SimulationCommandDomainError::None)
		{
			invalid.status = SimulationCommandDispatchStatus::InvalidDomain;
			return invalid;
		}

		SimulationCommandDispatchResult result =
			TryDispatchSimulationCommandNow(command);
		if (result.submitted ||
			(result.status !=
					SimulationCommandDispatchStatus::AuthoritativeBackpressure &&
				result.status !=
					SimulationCommandDispatchStatus::FrameBudgetExhausted))
			return result;

		GameContext& game = GetGameContext();
		if (game.commands().sequenceExhausted())
		{
			result.status = SimulationCommandDispatchStatus::SequenceExhausted;
			return result;
		}
		try
		{
			result.sequence =
				game.submitCommand(result.tick, std::move(command));
			result.submitted = true;
			result.status = SimulationCommandDispatchStatus::RetryDeferred;
		}
		catch (const std::overflow_error&)
		{
			result.status = SimulationCommandDispatchStatus::SequenceExhausted;
		}
		catch (...)
		{
			result.status = SimulationCommandDispatchStatus::SubmissionFailure;
		}
		return result;
	}
}

SimulationCommandDispatchResult TryDispatchNetworkSimulationCommand(
	SimulationCommand command) noexcept
{
	return TryDispatchRetainedSimulationCommand(
		std::move(command), SimulationCommandSource::NetworkPeer);
}

SimulationCommandDispatchResult TryDispatchSystemSimulationCommand(
	SimulationCommand command) noexcept
{
	return TryDispatchRetainedSimulationCommand(
		std::move(command), SimulationCommandSource::System);
}

SimulationCommandDispatchResult TryDispatchNetworkChangeStanceCommand(
	TacticalEntityId actor, std::uint8_t stance) noexcept
{
	return DispatchNetworkActorCommand(
		actor, [stance](TacticalEntityId actor) {
			return ChangeStanceCommand{
				actor, stance, SimulationCommandSource::NetworkPeer,
				TacticalEventPolicy::LocalOnly};
		});
}

SimulationCommandDispatchResult TryDispatchNetworkSetFacingCommand(
	TacticalEntityId actor, std::uint8_t direction) noexcept
{
	return DispatchNetworkActorCommand(
		actor, [direction](TacticalEntityId actor) {
			return SetFacingCommand{
				actor, direction, SimulationCommandSource::NetworkPeer,
				TacticalEventPolicy::LocalOnly};
		});
}

SimulationCommandDispatchResult TryDispatchNetworkActorPathCommand(
	TacticalEntityId actor,
	std::int32_t reportedGrid,
	std::int32_t destinationGrid,
	std::uint16_t movementState,
	std::uint16_t currentPathIndex,
	const std::uint16_t* path,
	std::uint16_t pathSize) noexcept
{
	if (pathSize > TacticalReplicatedPathCapacity ||
		currentPathIndex > pathSize || (!path && pathSize != 0))
	{
		SimulationCommandDispatchResult result;
		result.status = SimulationCommandDispatchStatus::InvalidDomain;
		result.tick =
			GetGameContext().runtime().simulationTicks().completedTickSequence();
		return result;
	}
	std::array<std::uint16_t, TacticalReplicatedPathCapacity> captured{};
	for (std::size_t index = 0; index < pathSize; ++index)
		captured[index] = path[index];
	return DispatchNetworkActorCommand(
		actor,
		[reportedGrid, destinationGrid, movementState, currentPathIndex,
			pathSize, captured](TacticalEntityId actor) {
			return SynchronizeActorPathCommand{
				actor, reportedGrid, destinationGrid, movementState,
				currentPathIndex, pathSize, captured,
				SimulationCommandSource::NetworkPeer};
		});
}

SimulationCommandDispatchResult TryDispatchNetworkActorFireCommand(
	TacticalEntityId actor,
	std::int32_t targetGrid,
	std::int8_t targetLevel,
	std::int8_t targetCubeLevel,
	std::uint32_t attackingWeapon) noexcept
{
	return DispatchNetworkActorCommand(
		actor,
		[targetGrid, targetLevel, targetCubeLevel, attackingWeapon](
			TacticalEntityId actor) {
			return SynchronizeActorFireCommand{
				actor, targetGrid, targetLevel, targetCubeLevel,
				attackingWeapon, SimulationCommandSource::NetworkPeer};
		});
}

SimulationCommandDispatchResult TryDispatchNetworkActorStopCommand(
	TacticalEntityId actor,
	std::int32_t reportedGrid,
	std::int16_t positionX,
	std::int16_t positionY,
	std::uint8_t direction,
	bool stop) noexcept
{
	return DispatchNetworkActorCommand(
		actor,
		[reportedGrid, positionX, positionY, direction, stop](
			TacticalEntityId actor) {
			return SynchronizeActorStopCommand{
				actor, reportedGrid, positionX, positionY, direction, stop,
				SimulationCommandSource::NetworkPeer};
		});
}

SimulationCommandDispatchResult TryDispatchNetworkActorVitalsCommand(
	TacticalEntityId actor,
	std::int8_t health,
	std::int8_t bleeding) noexcept
{
	return DispatchNetworkActorCommand(
		actor,
		[health, bleeding](TacticalEntityId actor) {
			return SynchronizeActorVitalsCommand{
				actor, health, bleeding,
				SimulationCommandSource::NetworkPeer};
		});
}

SimulationCommandDispatchResult TryDispatchNetworkTurnCommand(
	std::uint8_t nextTeam,
	bool enterCombat,
	bool endClientTurn) noexcept
{
	return TryDispatchNetworkSimulationCommand(
		SimulationCommand{SynchronizeTurnCommand{
			nextTeam, enterCombat, endClientTurn,
			SimulationCommandSource::NetworkPeer}});
}

SimulationCommandDispatchResult TryDispatchSystemChangeStanceCommand(
	TacticalEntityId actor,
	std::uint8_t stance,
	TacticalEventPolicy eventPolicy) noexcept
{
	return DispatchSystemActorCommand(
		actor, [stance, eventPolicy](TacticalEntityId actor) {
			return ChangeStanceCommand{
				actor, stance, SimulationCommandSource::System, eventPolicy};
		});
}

SimulationCommandDispatchResult TryDispatchSystemSetFacingCommand(
	TacticalEntityId actor,
	std::uint8_t direction,
	TacticalEventPolicy eventPolicy) noexcept
{
	return DispatchSystemActorCommand(
		actor, [direction, eventPolicy](TacticalEntityId actor) {
			return SetFacingCommand{
				actor, direction, SimulationCommandSource::System, eventPolicy};
		});
}

SimulationCommandDispatchResult TryDispatchSystemMoveToGridCommand(
	TacticalEntityId actor,
	std::int32_t destinationGrid,
	std::uint16_t movementMode,
	bool reverse,
	bool forceRestart) noexcept
{
	return DispatchSystemActorCommand(
		actor,
		[destinationGrid, movementMode, reverse, forceRestart](
			TacticalEntityId actor) {
			return MoveToGridCommand{
				actor, destinationGrid, movementMode, reverse, forceRestart,
				SimulationCommandSource::System,
				TacticalMoveOrigin::System,
				TacticalPendingActionPolicy::Preserve};
		});
}

SimulationCommandDispatchResult
TryDispatchSystemBeginSelectedFireWeaponCommand(
	TacticalEntityId actor,
	std::int32_t targetGrid,
	std::int8_t targetLevel,
	std::int8_t targetCubeLevel,
	std::uint8_t attackingHand,
	std::uint32_t attackingWeapon) noexcept
{
	return DispatchSystemActorCommand(
		actor,
		[targetGrid, targetLevel, targetCubeLevel, attackingHand,
			attackingWeapon](TacticalEntityId actor) {
			return BeginSelectedFireWeaponCommand{
				actor, targetGrid, targetLevel, targetCubeLevel,
				attackingHand, attackingWeapon,
				SimulationCommandSource::System};
		});
}

SimulationCommandDispatchResult
TryDispatchSystemApplyWeaponConfigurationCommand(
	TacticalEntityId actor,
	TacticalWeaponConfigurationResult result,
	TacticalWeaponConfigurationCause cause,
	TacticalWeaponConfigurationPostApplyPolicy postApplyPolicy,
	TacticalWeaponConfigurationContinuation continuation,
	TacticalEntityId target,
	std::int32_t targetGrid,
	std::int8_t targetLevel,
	std::uint32_t handItem,
	std::uint32_t previousItem,
	std::uint32_t changedItem,
	std::uint32_t inventoryPosition,
	TacticalEventPolicy eventPolicy) noexcept
{
	return DispatchSystemActorCommand(
		actor,
		[result, cause, postApplyPolicy, continuation, target,
			targetGrid, targetLevel, handItem, previousItem, changedItem,
			inventoryPosition, eventPolicy](
			TacticalEntityId actor) {
			return ApplyWeaponConfigurationCommand{
				actor, result, cause, postApplyPolicy, continuation,
				eventPolicy, target, targetGrid, targetLevel, handItem,
				previousItem, changedItem, inventoryPosition,
				SimulationCommandSource::System};
		});
}

SimulationCommandDispatchResult
TryDispatchSystemAiTraverseObstacleCommandNow(
	TacticalEntityId actorId,
	TacticalTraversalKind kind) noexcept
{
	if (!actorId.valid()) return InvalidCommandActorResult();
	TacticalActor* liveActor = ResolveLiveCommandActor(actorId);
	if (!liveActor) return InvalidCommandActorResult();
	TacticalActor& actor = *liveActor;
	if (kind != TacticalTraversalKind::ClimbUpRoof &&
		kind != TacticalTraversalKind::ClimbDownRoof &&
		kind != TacticalTraversalKind::JumpWindow)
		return InvalidCommandDomainResult();
	if (kind == TacticalTraversalKind::JumpWindow &&
		(actor.pathing().pathSize() > MAX_PATH_LIST_SIZE ||
		 actor.pathing().pathIndex() > actor.pathing().pathSize()))
		return InvalidCommandDomainResult();

	TraverseObstacleCommand command{
		actorId, kind, SimulationCommandSource::System};
	command.origin = TacticalTraversalOrigin::AiAction;
	command.continuation = kind == TacticalTraversalKind::JumpWindow
		? TacticalTraversalContinuation::CompleteAiAction
		: TacticalTraversalContinuation::None;
	command.eventPolicy = TacticalEventPolicy::Replicated;
	command.expectedGrid = actor.position().gridNo();
	command.expectedLevel = actor.position().level();
	command.expectedDirection = actor.position().direction();
	command.expectedAnimationState = actor.animationPlayback().state();
	command.expectedStateFingerprint =
		CaptureTraversalStateFingerprint(actor);
	if (kind == TacticalTraversalKind::JumpWindow)
	{
		command.expectedPathIndex = actor.pathing().pathIndex();
		command.expectedPathSize = actor.pathing().pathSize();
		if (command.expectedPathIndex < command.expectedPathSize)
		{
			const std::uint16_t rawPathDirection =
				actor.pathing().path()[command.expectedPathIndex];
			if (rawPathDirection >= TacticalDirectionCount)
				return InvalidCommandDomainResult();
			command.expectedPathDirection =
				static_cast<std::uint8_t>(rawPathDirection);
		}
	}
	else
	{
		command.expectedActionPointCost = GetAPsToClimbRoof(
			&actor,
			kind == TacticalTraversalKind::ClimbDownRoof
				? TRUE
				: FALSE);
		command.expectedBreathPointCost = 0;
	}
	return TryDispatchSystemSimulationCommand(
		SimulationCommand{std::move(command)});
}

SimulationCommandDispatchResult
TryDispatchSystemPathTraverseObstacleCommandNow(
	TacticalEntityId actorId,
	std::uint16_t movementAnimationState) noexcept
{
	if (!actorId.valid()) return InvalidCommandActorResult();
	TacticalActor* liveActor = ResolveLiveCommandActor(actorId);
	if (!liveActor) return InvalidCommandActorResult();
	TacticalActor& actor = *liveActor;
	if (movementAnimationState >= NUMANIMATIONSTATES ||
		(gAnimControl[movementAnimationState].uiFlags & ANIM_MOVING) == 0)
		return InvalidCommandDomainResult();
	if (actor.pathing().pathSize() > MAX_PATH_LIST_SIZE ||
		actor.pathing().pathIndex() >= actor.pathing().pathSize() ||
		actor.pathing().pathIndex() + 1 >= actor.pathing().pathSize())
		return InvalidCommandDomainResult();

	const std::uint16_t rawPathDirection =
		actor.pathing().path()[actor.pathing().pathIndex()];
	const std::uint16_t rawNextPathDirection =
		actor.pathing().path()[actor.pathing().pathIndex() + 1];
	if (rawPathDirection >= TacticalDirectionCount ||
		rawNextPathDirection >= TacticalDirectionCount)
		return InvalidCommandDomainResult();
	const std::uint8_t pathDirection =
		static_cast<std::uint8_t>(rawPathDirection);
	const std::uint8_t nextPathDirection =
		static_cast<std::uint8_t>(rawNextPathDirection);
	const std::int32_t fenceGrid = NewGridNo(
		actor.position().gridNo(), DirectionInc(pathDirection));
	if (TileIsOutOfBounds(fenceGrid) ||
		fenceGrid == actor.position().gridNo() ||
		!gubWorldMovementCosts)
		return InvalidCommandDomainResult();

	TraverseObstacleCommand command{
		actorId,
		TacticalTraversalKind::JumpFence,
		SimulationCommandSource::System};
	command.origin = TacticalTraversalOrigin::PathCompletion;
	command.continuation =
		TacticalTraversalContinuation::ContinuePathAfterStance;
	command.eventPolicy = TacticalEventPolicy::Replicated;
	command.expectedGrid = actor.position().gridNo();
	command.expectedFinalDestination =
		actor.pathing().finalDestinationGrid();
	command.expectedLevel = actor.position().level();
	command.expectedDirection = actor.position().direction();
	command.expectedAnimationState = actor.animationPlayback().state();
	command.movementAnimationState = movementAnimationState;
	command.expectedPathIndex = actor.pathing().pathIndex();
	command.expectedPathSize = actor.pathing().pathSize();
	command.expectedPathDirection = pathDirection;
	command.expectedNextPathDirection = nextPathDirection;
	command.expectedStateFingerprint =
		CaptureTraversalStateFingerprint(actor);
	command.expectedActionPointCost = ActionPointCost(
		&actor,
		fenceGrid,
		static_cast<INT8>(pathDirection),
		movementAnimationState);
	command.expectedBreathPointCost = TerrainBreathPoints(
		&actor,
		fenceGrid,
		static_cast<INT8>(pathDirection),
		movementAnimationState);
	return TryDispatchSystemSimulationCommand(
		SimulationCommand{std::move(command)});
}

namespace
{
	bool InitializeSystemWorldObjectInteractionCommand(
		TacticalEntityId actorId,
		std::int32_t objectGrid,
		std::uint16_t structureId,
		std::uint8_t direction,
		TacticalWorldObjectOperation operation,
		TacticalWorldObjectOrigin origin,
		SystemWorldObjectInteractionCommand& command) noexcept
	{
		TacticalActor* actor = ResolveLiveCommandActor(actorId);
		if (!actor || !IsValidTacticalDirection(direction) ||
			!IsValidTacticalWorldObjectOperation(operation) ||
			!CanBeginWorldObjectInteraction(*actor))
			return false;
		if ((origin != TacticalWorldObjectOrigin::PendingAction &&
			 actor->runtime().worldObject.active()) ||
			(origin == TacticalWorldObjectOrigin::PendingAction &&
			 !actor->runtime().worldObject.matches(
				actor->identity().incarnation(), objectGrid, structureId)))
			return false;
		STRUCTURE* structure = ResolveLiveWorldObject(
			TacticalWorldObjectId{objectGrid, structureId});
		if (!structure || !FindBaseStructure(structure) ||
			!WorldObjectKindMatchesOrigin(*structure, origin) ||
			!IsWorldObjectOperationCurrent(*structure, operation))
			return false;
		if (DOOR_STATUS* status = GetDoorStatus(
				FindBaseStructure(structure)->sGridNo))
			if ((status->ubFlags & DOOR_BUSY) != 0) return false;

		command = SystemWorldObjectInteractionCommand{};
		command.soldier = actorId;
		command.object = TacticalWorldObjectId{objectGrid, structureId};
		command.direction = direction;
		command.operation = operation;
		command.source = SimulationCommandSource::System;
		command.origin = origin;
		command.continuation =
			TacticalWorldObjectContinuation::None;
		command.eventPolicy = TacticalEventPolicy::Replicated;
		command.expectedGrid = actor->position().gridNo();
		command.expectedLevel = actor->position().level();
		command.expectedAnimationState =
			actor->animationPlayback().state();
		command.expectedStateFingerprint =
			CaptureWorldObjectActorStateFingerprint(*actor);
		command.expectedObjectFingerprint =
			CaptureWorldObjectFingerprint(*structure);
		return command.expectedStateFingerprint !=
				TacticalWorldObjectNoExpectedFingerprint &&
			command.expectedObjectFingerprint !=
				TacticalWorldObjectNoExpectedFingerprint;
	}
}

SimulationCommandDispatchResult
TryDispatchSystemAiWorldObjectInteractionCommandNow(
	TacticalEntityId actorId,
	std::int32_t objectGrid,
	std::uint16_t structureId,
	std::uint8_t direction,
	TacticalWorldObjectOperation operation) noexcept
{
	if (!actorId.valid()) return InvalidCommandActorResult();
	TacticalActor* actor = ResolveLiveCommandActor(actorId);
	if (!actor) return InvalidCommandActorResult();
	if (!IsSelectedAiWorldObjectInteraction(
			*actor, objectGrid, direction, operation))
		return InvalidCommandDomainResult();

	SystemWorldObjectInteractionCommand command{};
	if (!InitializeSystemWorldObjectInteractionCommand(
			actorId, objectGrid, structureId, direction, operation,
			TacticalWorldObjectOrigin::AiAction, command))
		return InvalidCommandDomainResult();
	return TryDispatchSystemSimulationCommand(
		SimulationCommand{std::move(command)});
}

SimulationCommandDispatchResult
TryDispatchSystemPathWorldObjectInteractionCommandNow(
	TacticalEntityId actorId,
	std::int32_t objectGrid,
	std::uint16_t structureId,
	std::uint8_t direction) noexcept
{
	if (!actorId.valid()) return InvalidCommandActorResult();
	TacticalActor* actor = ResolveLiveCommandActor(actorId);
	if (!actor) return InvalidCommandActorResult();
	if (actor->pathing().pathSize() == 0 ||
		actor->pathing().pathSize() > MAX_PATH_LIST_SIZE ||
		actor->pathing().pathIndex() >= actor->pathing().pathSize() ||
		actor->pathing().path()[actor->pathing().pathIndex()] != direction ||
		actor->movement().mode() >= NUMANIMATIONSTATES ||
		(gAnimControl[actor->movement().mode()].uiFlags & ANIM_MOVING) == 0 ||
		TileIsOutOfBounds(actor->pathing().finalDestinationGrid()))
		return InvalidCommandDomainResult();
	if ((direction != NORTH && direction != EAST &&
		 direction != SOUTH && direction != WEST) ||
		objectGrid !=
			(direction == NORTH || direction == WEST
				? NewGridNo(
					actor->position().gridNo(), DirectionInc(direction))
				: actor->position().gridNo()))
		return InvalidCommandDomainResult();
	STRUCTURE* structure = ResolveLiveWorldObject(
		TacticalWorldObjectId{objectGrid, structureId});
	if (!structure) return InvalidCommandDomainResult();
	const TacticalWorldObjectOperation operation =
		StructureStandsOpen(structure)
			? TacticalWorldObjectOperation::Close
			: TacticalWorldObjectOperation::Open;
	SystemWorldObjectInteractionCommand command{};
	if (!InitializeSystemWorldObjectInteractionCommand(
			actorId, objectGrid, structureId, direction, operation,
			TacticalWorldObjectOrigin::PathTraversal, command))
		return InvalidCommandDomainResult();
	command.expectedDestinationGrid =
		actor->pathing().finalDestinationGrid();
	command.movementMode = actor->movement().mode();
	command.expectedPathIndex = actor->pathing().pathIndex();
	command.expectedPathSize = actor->pathing().pathSize();
	command.expectedPathDirection = direction;
	if (actor->roster().team() != gbPlayerNum ||
		gTacticalStatus.fAutoBandageMode ||
		(actor->status().flags() & SOLDIER_PCUNDERAICONTROL) != 0)
		command.continuation =
			TacticalWorldObjectContinuation::ResumePathAndCloseDoor;
	return TryDispatchSystemSimulationCommand(
		SimulationCommand{std::move(command)});
}

SimulationCommandDispatchResult
TryDispatchSystemPendingWorldObjectInteractionCommandNow(
	TacticalEntityId actorId) noexcept
{
	if (!actorId.valid()) return InvalidCommandActorResult();
	TacticalActor* actor = ResolveLiveCommandActor(actorId);
	if (!actor) return InvalidCommandActorResult();
	if (actor->pendingAction().action() != MERC_OPENDOOR &&
		actor->pendingAction().action() != MERC_OPENSTRUCT)
		return InvalidCommandDomainResult();
	const std::int32_t objectGrid =
		actor->pendingAction().secondaryData();
	const std::uint32_t rawStructureId =
		actor->pendingAction().primaryData();
	const std::int8_t rawDirection =
		actor->pendingAction().tertiaryData();
	if (rawStructureId > std::numeric_limits<std::uint16_t>::max() ||
		rawDirection < 0 || rawDirection >= TacticalDirectionCount)
		return InvalidCommandDomainResult();
	const auto structureId = static_cast<std::uint16_t>(rawStructureId);
	const auto direction = static_cast<std::uint8_t>(rawDirection);
	STRUCTURE* structure = ResolveLiveWorldObject(
		TacticalWorldObjectId{objectGrid, structureId});
	if (!structure) return InvalidCommandDomainResult();
	const TacticalWorldObjectOperation operation =
		StructureStandsOpen(structure)
			? TacticalWorldObjectOperation::Close
			: TacticalWorldObjectOperation::Open;
	SystemWorldObjectInteractionCommand command{};
	if (!InitializeSystemWorldObjectInteractionCommand(
			actorId, objectGrid, structureId, direction, operation,
			TacticalWorldObjectOrigin::PendingAction, command))
		return InvalidCommandDomainResult();
	INT16 actionPointCost = 0;
	INT16 breathPointCost = 0;
	if (!CalcInteractiveObjectAPs(
			actor, objectGrid, structure,
			&actionPointCost, &breathPointCost) ||
		!EnoughPoints(
			actor, actionPointCost, breathPointCost, TRUE))
		return InvalidCommandDomainResult();
	command.expectedActionPointCost = actionPointCost;
	command.expectedBreathPointCost = breathPointCost;
	return TryDispatchSystemSimulationCommand(
		SimulationCommand{std::move(command)});
}

SimulationCommandDispatchResult
TryDispatchSystemDialogueWorldObjectInteractionCommandNow(
	TacticalEntityId actorId,
	std::int32_t objectGrid,
	std::uint16_t structureId,
	std::uint8_t direction,
	std::int32_t actionGrid,
	std::uint16_t movementMode) noexcept
{
	if (!actorId.valid()) return InvalidCommandActorResult();
	TacticalActor* actor = ResolveLiveCommandActor(actorId);
	if (!actor) return InvalidCommandActorResult();
	if (TileIsOutOfBounds(actionGrid)) return InvalidCommandDomainResult();
	const bool atActionGrid = actor->position().gridNo() == actionGrid;
	if (!atActionGrid &&
		(movementMode >= NUMANIMATIONSTATES ||
		 (gAnimControl[movementMode].uiFlags & ANIM_MOVING) == 0))
		return InvalidCommandDomainResult();
	SystemWorldObjectInteractionCommand command{};
	if (!InitializeSystemWorldObjectInteractionCommand(
			actorId, objectGrid, structureId, direction,
			TacticalWorldObjectOperation::Open,
			TacticalWorldObjectOrigin::Dialogue, command))
		return InvalidCommandDomainResult();
	command.expectedDestinationGrid = actionGrid;
	command.continuation = atActionGrid
		? TacticalWorldObjectContinuation::MarkDialogueActionPending
		: TacticalWorldObjectContinuation::MarkDialogueApproachPending;
	command.movementMode = atActionGrid
		? TacticalWorldObjectNoExpectedAnimation
		: movementMode;
	STRUCTURE* structure = ResolveLiveWorldObject(command.object);
	STRUCTURE* base = structure ? FindBaseStructure(structure) : nullptr;
	command.unlockBeforeInteraction =
		base && FindDoorInfoAtGridNo(base->sGridNo);
	return TryDispatchSystemSimulationCommand(
		SimulationCommand{std::move(command)});
}

SimulationCommandDispatchResult TryDispatchEndTurnCommandNow(
	std::uint8_t nextTeam, SimulationCommandSource source) noexcept
{
	return TryDispatchSimulationCommandNow(
		SimulationCommand{EndTurnCommand{nextTeam, source}});
}

SimulationCommandDispatchResult TryDispatchChangeStanceCommandNow(
	TacticalEntityId actor,
	std::uint8_t stance,
	SimulationCommandSource source) noexcept
{
	return DispatchActorCommand(
		actor, [stance, source](TacticalEntityId actor) {
			return ChangeStanceCommand{actor, stance, source};
		});
}

SimulationCommandDispatchResult TryDispatchBeginFireWeaponCommandNow(
	TacticalEntityId actor,
	std::int32_t targetGrid,
	std::int8_t targetLevel,
	std::int8_t targetCubeLevel,
	SimulationCommandSource source) noexcept
{
	return DispatchActorCommand(
		actor,
		[targetGrid, targetLevel, targetCubeLevel, source](
			TacticalEntityId actor) {
			return BeginFireWeaponCommand{
				actor, targetGrid, targetLevel, targetCubeLevel, source};
		});
}

SimulationCommandDispatchResult TryDispatchMoveToGridCommandNow(
	TacticalEntityId actor,
	std::int32_t destinationGrid,
	std::uint16_t movementMode,
	bool reverse,
	bool forceRestart,
	SimulationCommandSource source) noexcept
{
	return DispatchActorCommand(
		actor,
		[destinationGrid, movementMode, reverse, forceRestart, source](
			TacticalEntityId actor) {
			return MoveToGridCommand{
				actor, destinationGrid, movementMode,
				reverse, forceRestart, source};
		});
}

SimulationCommandDispatchResult TryDispatchSetFacingCommandNow(
	TacticalEntityId actor,
	std::uint8_t direction,
	SimulationCommandSource source) noexcept
{
	return DispatchActorCommand(
		actor, [direction, source](TacticalEntityId actor) {
			return SetFacingCommand{actor, direction, source};
		});
}

SimulationCommandDispatchResult TryDispatchSetStealthModeCommandNow(
	TacticalEntityId actor,
	bool enabled,
	SimulationCommandSource source) noexcept
{
	return DispatchActorCommand(
		actor, [enabled, source](TacticalEntityId actor) {
			return SetStealthModeCommand{actor, enabled, source};
		});
}

SimulationCommandDispatchResult TryDispatchStopMovementCommandNow(
	TacticalEntityId actor,
	SimulationCommandSource source) noexcept
{
	return DispatchActorCommand(
		actor, [source](TacticalEntityId actor) {
			return StopMovementCommand{actor, source};
		});
}

SimulationCommandDispatchResult TryDispatchCancelDragCommandNow(
	TacticalEntityId actor,
	SimulationCommandSource source) noexcept
{
	return DispatchActorCommand(
		actor, [source](TacticalEntityId actor) {
			return CancelDragCommand{actor, source};
		});
}

SimulationCommandDispatchResult TryDispatchCycleWeaponModeCommandNow(
	TacticalEntityId actor,
	SimulationCommandSource source) noexcept
{
	return DispatchActorCommand(
		actor, [source](TacticalEntityId actor) {
			return CycleWeaponModeCommand{actor, source};
		});
}

SimulationCommandDispatchResult TryDispatchCycleScopeModeCommandNow(
	TacticalEntityId actor,
	std::int32_t targetGrid,
	SimulationCommandSource source) noexcept
{
	return DispatchActorCommand(
		actor, [targetGrid, source](TacticalEntityId actor) {
			return CycleScopeModeCommand{actor, targetGrid, source};
		});
}

SimulationCommandDispatchResult TryDispatchReloadWeaponCommandNow(
	TacticalEntityId actor,
	bool reloadEvenIfNotEmpty,
	SimulationCommandSource source) noexcept
{
	return DispatchActorCommand(
		actor, [reloadEvenIfNotEmpty, source](TacticalEntityId actor) {
			return ReloadWeaponCommand{
				actor, reloadEvenIfNotEmpty, source};
		});
}

SimulationCommandDispatchResult TryDispatchBulkReloadWeaponsCommandNow(
	const TacticalEntityId* soldiers,
	std::uint16_t soldierCount,
	std::uint8_t squad,
	TacticalBulkReloadMode mode,
	SimulationCommandSource source) noexcept
{
	BulkReloadWeaponsCommand command{};
	command.soldierCount = soldierCount;
	command.squad = squad;
	command.mode = mode;
	command.source = source;
	if (soldiers && soldierCount <= TacticalBulkReloadActorCapacity)
		for (std::size_t index = 0; index < soldierCount; ++index)
			command.soldiers[index] = soldiers[index];

	if (!soldiers ||
		ValidateSimulationCommandDomain(SimulationCommand{command}) !=
			SimulationCommandDomainError::None)
	{
		SimulationCommandDispatchResult invalid;
		invalid.status = SimulationCommandDispatchStatus::InvalidDomain;
		invalid.tick =
			GetGameContext().runtime().simulationTicks().completedTickSequence();
		return invalid;
	}
	return TryDispatchSimulationCommandNow(SimulationCommand{std::move(command)});
}

SimulationCommandDispatchResult TryDispatchSetWeaponReadyCommandNow(
	TacticalEntityId actor,
	std::uint8_t direction,
	bool ready,
	bool alternativeHold,
	SimulationCommandSource source) noexcept
{
	return DispatchActorCommand(
		actor,
		[direction, ready, alternativeHold, source](
			TacticalEntityId actor) {
			return SetWeaponReadyCommand{
				actor, direction, ready, alternativeHold, source};
		});
}

SimulationCommandDispatchResult TryDispatchTraverseObstacleCommandNow(
	TacticalEntityId actor,
	TacticalTraversalKind kind,
	SimulationCommandSource source) noexcept
{
	return DispatchActorCommand(
		actor, [kind, source](TacticalEntityId actor) {
			return TraverseObstacleCommand{actor, kind, source};
		});
}

SimulationCommandDispatchResult TryDispatchActivateWorldObjectCommandNow(
	TacticalEntityId actor,
	std::int32_t objectGrid,
	std::uint16_t structureId,
	std::uint8_t direction,
	SimulationCommandSource source) noexcept
{
	return DispatchActorCommand(
		actor,
		[objectGrid, structureId, direction, source](
			TacticalEntityId actor) {
			return ActivateWorldObjectCommand{
				actor, TacticalWorldObjectId{objectGrid, structureId},
				direction, source};
		});
}

SimulationCommandDispatchResult TryDispatchApproachWorldObjectCommandNow(
	TacticalEntityId actor,
	std::int32_t objectGrid,
	std::uint16_t structureId,
	std::uint8_t direction,
	std::int32_t destinationGrid,
	std::uint16_t movementMode,
	bool reverse,
	bool forceRestart,
	SimulationCommandSource source) noexcept
{
	return DispatchActorCommand(
		actor,
		[objectGrid, structureId, direction, destinationGrid, movementMode,
		 reverse, forceRestart, source](TacticalEntityId actor) {
			return ApproachWorldObjectCommand{
				actor, TacticalWorldObjectId{objectGrid, structureId},
				direction, destinationGrid, movementMode,
				reverse, forceRestart, source};
		});
}

SimulationCommandDispatchResult TryDispatchStartConversationCommandNow(
	TacticalEntityId actor,
	TacticalEntityId target,
	SimulationCommandSource source) noexcept
{
	return DispatchActorPairCommand(
		actor, target,
		[source](TacticalEntityId commandActor, TacticalEntityId commandTarget) {
			return StartConversationCommand{commandActor, commandTarget, source};
		});
}

SimulationCommandDispatchResult TryDispatchApproachConversationCommandNow(
	TacticalEntityId actor,
	TacticalEntityId target,
	std::int32_t destinationGrid,
	std::uint16_t movementMode,
	bool forceRestart,
	SimulationCommandSource source) noexcept
{
	return DispatchActorPairCommand(
		actor, target,
		[destinationGrid, movementMode, forceRestart, source](
			TacticalEntityId actor, TacticalEntityId targetActor) {
			return ApproachConversationCommand{
				actor, targetActor, destinationGrid, movementMode,
				forceRestart, source};
		});
}

SimulationCommandDispatchResult TryDispatchEnterVehicleCommandNow(
	TacticalEntityId actor,
	TacticalEntityId vehicle,
	std::uint8_t direction,
	std::uint8_t seatIndex,
	SimulationCommandSource source) noexcept
{
	return DispatchActorPairCommand(
		actor, vehicle,
		[direction, seatIndex, source](
			TacticalEntityId actor, TacticalEntityId vehicleActor) {
			return EnterVehicleCommand{
				actor, vehicleActor, direction, seatIndex, source};
		});
}

SimulationCommandDispatchResult TryDispatchApproachVehicleCommandNow(
	TacticalEntityId actor,
	TacticalEntityId vehicle,
	std::uint8_t direction,
	std::uint8_t seatIndex,
	std::int32_t destinationGrid,
	std::uint16_t movementMode,
	bool forceRestart,
	SimulationCommandSource source) noexcept
{
	return DispatchActorPairCommand(
		actor, vehicle,
		[direction, seatIndex, destinationGrid, movementMode,
		 forceRestart, source](
			TacticalEntityId actor, TacticalEntityId vehicleActor) {
			return ApproachVehicleCommand{
				actor, vehicleActor, direction, seatIndex,
				destinationGrid, movementMode, forceRestart, source};
		});
}

SimulationCommandDispatchResult TryDispatchPickupWorldItemCommandNow(
	TacticalEntityId actor,
	TacticalWorldItemId item,
	std::int32_t grid,
	std::int8_t renderHeight,
	TacticalWorldItemPickupKind kind,
	SimulationCommandSource source) noexcept
{
	return DispatchActorCommand(
		actor, [item, grid, renderHeight, kind, source](
			TacticalEntityId actor) {
			return PickupWorldItemCommand{
				actor, item, grid, renderHeight, kind, source};
		});
}

SimulationCommandDispatchResult TryDispatchStealFromActorCommandNow(
	TacticalEntityId actor,
	TacticalEntityId target,
	std::int32_t targetGrid,
	std::int8_t targetLevel,
	SimulationCommandSource source) noexcept
{
	return DispatchActorPairCommand(
		actor, target,
		[targetGrid, targetLevel, source](
			TacticalEntityId actor, TacticalEntityId targetActor) {
			return StealFromActorCommand{
				actor, targetActor, targetGrid, targetLevel, source};
		});
}

SimulationCommandDispatchResult TryDispatchExchangePositionsCommandNow(
	TacticalEntityId actor,
	TacticalEntityId target,
	std::int32_t soldierGrid,
	std::int32_t targetGrid,
	std::int8_t level,
	SimulationCommandSource source) noexcept
{
	return DispatchActorPairCommand(
		actor, target,
		[soldierGrid, targetGrid, level, source](
			TacticalEntityId actor, TacticalEntityId targetActor) {
			return ExchangePositionsCommand{
				actor, targetActor, soldierGrid, targetGrid, level, source};
		});
}

bool TryCompletePendingConversationCommand(TacticalActor& soldier) noexcept
{
	if (soldier.pendingAction().action() != MERC_TALK) return false;
	const UINT32 targetSlot = soldier.pendingAction().primaryData();
	const TacticalEntityId targetId{
		targetSlot < TOTAL_SOLDIERS
			? static_cast<std::uint16_t>(targetSlot)
			: static_cast<std::uint16_t>(TOTAL_SOLDIERS),
		soldier.runtime().pendingAction.targetIncarnation};

	soldier.pendingAction().clearAction();
	soldier.pendingAction().primaryData() = 0;
	soldier.pendingAction().quaternaryData() = 0;
	soldier.runtime().pendingAction.targetIncarnation = 0;

	TacticalActor* target = ResolveLiveCommandActor(targetId);
	if (!target || !IsValidConversationPair(soldier, *target)) return false;
	// Stock holds the interface while somebody talks, so nobody arrives then. In
	// co-op another player's merc may have walked on; that talk goes on, and whoever
	// sent this one reads why nothing happens.
	if (gfDedicatedServer && !is_networked && (gfInTalkPanel || DedicatedCoopConversationStarting()))
	{
		ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE,
			L"%s does not talk now: another talk is still going on.", soldier.GetName());
		(void)TacticalActorRouteExecution::settleIntoStationaryStance(soldier);
		return true;
	}
	(void)TacticalActorInteractions::startConversation(
		soldier,
		*target,
		true);
	return true;
}

bool TryCompletePendingVehicleCommand(TacticalActor& soldier) noexcept
{
	if (soldier.pendingAction().action() != MERC_ENTER_VEHICLE) return false;
	const INT32 targetSlot = soldier.pendingAction().secondaryData();
	const INT32 rawDirection = soldier.pendingAction().tertiaryData();
	const UINT32 rawSeatIndex = soldier.pendingAction().quaternaryData();
	const TacticalEntityId vehicleId{
		targetSlot >= 0 && targetSlot < TOTAL_SOLDIERS
			? static_cast<std::uint16_t>(targetSlot)
			: static_cast<std::uint16_t>(TOTAL_SOLDIERS),
		soldier.runtime().pendingAction.targetIncarnation};

	soldier.pendingAction().clearAction();
	soldier.pendingAction().primaryData() = 0;
	soldier.pendingAction().secondaryData() = 0;
	soldier.pendingAction().tertiaryData() = 0;
	soldier.pendingAction().quaternaryData() = 0;
	soldier.runtime().pendingAction.targetIncarnation = 0;

	TacticalActor* vehicle = ResolveLiveCommandActor(vehicleId);
	if (!vehicle || rawDirection < 0 ||
		!IsValidTacticalDirection(static_cast<std::uint8_t>(rawDirection)) ||
		rawSeatIndex >= TacticalMaximumVehicleSeats ||
		!CanEnterCommandVehicle(
			soldier, *vehicle, static_cast<std::uint8_t>(rawSeatIndex)))
	{
		UnSetUIBusy(soldier.identity().id());
		return false;
	}

	const BOOLEAN entered = EnterVehicle(
		vehicle, &soldier, static_cast<std::uint8_t>(rawSeatIndex));
	UnSetUIBusy(soldier.identity().id());
	return entered == TRUE;
}

bool TryCompletePendingStealCommand(TacticalActor& soldier) noexcept
{
	if (soldier.pendingAction().action() != MERC_STEAL) return false;

	TacticalActor* target = nullptr;
	if (soldier.runtime().pendingAction.targetIncarnation != 0)
	{
		target = ResolveStablePendingStealTarget(soldier);
	}
	else
	{
		SoldierID targetId = WhoIsThere2(
			soldier.pendingAction().secondaryData(),
			soldier.targeting().level());
		if (targetId != NOBODY)
		{
			target = GetJa2SoldierRepository().resolve(targetId.i);
		}
	}

	const INT32 rawDirection = soldier.pendingAction().tertiaryData();
	if (!target ||
		target->position().gridNo() != soldier.pendingAction().secondaryData() ||
		target->position().level() != soldier.targeting().level() ||
		soldier.position().level() != target->position().level() ||
		PythSpacesAway(soldier.position().gridNo(), target->position().gridNo()) != 1 ||
		rawDirection < 0 ||
		!IsValidTacticalDirection(
			static_cast<std::uint8_t>(rawDirection)))
	{
		ClearPendingSteal(soldier);
		return false;
	}

	(void)TacticalActorOrientation::setDesiredDirection(soldier,
		static_cast<UINT8>(rawDirection));
	if (gAnimControl[soldier.animationPlayback().state()].ubEndHeight == ANIM_PRONE ||
		gAnimControl[soldier.animationPlayback().state()].ubEndHeight == ANIM_CROUCH ||
		gAnimControl[target->animationPlayback().state()].ubEndHeight == ANIM_PRONE)
	{
		TacticalActorAnimationTransitions::initializeAnimation(soldier,
			STEAL_ITEM_CROUCHED, 0, FALSE);
	}
	else
	{
		TacticalActorAnimationTransitions::initializeAnimation(soldier, STEAL_ITEM, 0, FALSE);
	}
	soldier.pendingAction().clearAction();
	return true;
}

TacticalActor* ResolveAndConsumePendingStealTarget(
	TacticalActor& soldier,
	std::int32_t targetGrid,
	std::int8_t targetLevel) noexcept
{
	TacticalActor* target = nullptr;
	if (soldier.runtime().pendingAction.targetIncarnation != 0)
	{
		target = ResolveStablePendingStealTarget(soldier);
	}
	else
	{
		target = SimpleFindSoldier(targetGrid, targetLevel);
	}

	soldier.pendingAction().primaryData() = 0;
	soldier.pendingAction().secondaryData() = 0;
	soldier.pendingAction().tertiaryData() = 0;
	soldier.pendingAction().quaternaryData() = 0;
	soldier.runtime().pendingAction.targetIncarnation = 0;

	if (!target || target->position().gridNo() != targetGrid ||
		target->position().level() != targetLevel ||
		soldier.position().level() != target->position().level() ||
		PythSpacesAway(soldier.position().gridNo(), target->position().gridNo()) != 1)
	{
		UnSetUIBusy(soldier.identity().id());
		return nullptr;
	}
	return target;
}

bool TryValidatePendingWorldItemPickup(TacticalActor& soldier) noexcept
{
	if (soldier.pendingAction().action() != MERC_PICKUPITEM)
		return true;
	if (PendingWorldItemMatches(
			soldier,
			static_cast<INT32>(soldier.pendingAction().primaryData()),
			static_cast<INT32>(soldier.pendingAction().quaternaryData()),
			soldier.pendingAction().tertiaryData()))
		return true;
	ClearPendingWorldItemPickup(soldier);
	return false;
}

bool TryConsumePendingWorldItemPickup(
	TacticalActor& soldier,
	std::int32_t itemIndex,
	std::int32_t grid,
	std::int8_t level) noexcept
{
	if (soldier.pendingAction().action() != MERC_PICKUPITEM)
	{
		soldier.runtime().pendingAction.targetIncarnation = 0;
		return true;
	}
	if (!PendingWorldItemMatches(soldier, itemIndex, grid, level))
	{
		ClearPendingWorldItemPickup(soldier);
		return false;
	}
	soldier.runtime().pendingAction.targetIncarnation = 0;
	return true;
}

std::uint64_t DispatchEndTurnCommandNow(
	std::uint8_t nextTeam, SimulationCommandSource source)
{
	return TryDispatchEndTurnCommandNow(nextTeam, source).sequence;
}

std::uint64_t DispatchChangeStanceCommandNow(
	TacticalEntityId actor, std::uint8_t stance, SimulationCommandSource source)
{
	return TryDispatchChangeStanceCommandNow(actor, stance, source).sequence;
}

std::uint64_t DispatchBeginFireWeaponCommandNow(
	TacticalEntityId actor,
	std::int32_t targetGrid,
	std::int8_t targetLevel,
	std::int8_t targetCubeLevel,
	SimulationCommandSource source)
{
	return TryDispatchBeginFireWeaponCommandNow(
		actor, targetGrid, targetLevel, targetCubeLevel, source).sequence;
}

std::uint64_t DispatchMoveToGridCommandNow(
	TacticalEntityId actor,
	std::int32_t destinationGrid,
	std::uint16_t movementMode,
	bool reverse,
	bool forceRestart,
	SimulationCommandSource source)
{
	return TryDispatchMoveToGridCommandNow(
		actor, destinationGrid, movementMode,
		reverse, forceRestart, source).sequence;
}
