#include "DedicatedCoopAttack.h"
#include "DedicatedServerOptions.h"
#include "TacticalActorRouteExecution.h"
// Regression for off-turn hit recovery stranding a remote player's shot.
// Exercise the real hit-recovery READY transition. Animation pixels
// are inert memory fixtures, while AP accounting, interrupt resolution and the
// native animation/combat-action completion callbacks remain production code.
#include "Animation Cache.h"
#include "Animation Control.h"
#include "Animation Data.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "Handle UI.h"
#include "Game Clock.h"
#include "Items.h"
#include "MemMan.h"
#include "Overhead.h"
#include "PATHAI.H"
#include "Points.h"
#include "renderworld.h"
#include "Soldier Profile Constants.h"
#include "Soldier Ani.h"
#include "SoldierRepository.h"
#include "Simulation Commands.h"
#include "Squads.h"
#include "TacticalActor.h"
#include "TacticalActorAnimationTransitions.h"
#include "TacticalActorAnimationState.h"
#include "TacticalActorInterrupts.h"
#include "TacticalActorOrientation.h"
#include "TacticalActorPendingActionTypes.h"
#include "TacticalActorStateFlags.h"
#include "TacticalActorWorldPlacement.h"
#include "TacticalBattleCheckpointPolicy.h"
#include "TacticalEntityHost.h"
#include "TacticalInterruptHost.h"
#include "TacticalWorldAdapter.h"
#include "TeamTurns.h"
#include "Weapons.h"
#include "ai.h"
#include "World Tile Map.h"
#include "connect.h"
#include "opplist.h"
#include "random.h"
#include "sgp.h"
#include "worlddef.h"
#include <Engine/Core/SimulationRandom.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

extern UINT16 gubAnimSurfaceIndex[TOTALBODYTYPES][NUMANIMATIONSTATES];
extern UINT16 gubAnimSurfaceItemSubIndex[TOTALBODYTYPES][NUMANIMATIONSTATES];
int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{ std::fprintf(stderr, "ShutdownWithErrorBox: %s\n", message ? message : ""); std::exit(1); }

namespace
{
int failures = 0;
#define CHECK(condition, message) do { if (!(condition)) { \
    ++failures; std::printf("FAIL %d: %s\n", __LINE__, message); } } while (false)
}

int main(int argc, char** argv)
{
    const bool pointsOnly = argc == 2 && std::strcmp(argv[1], "--points-only") == 0;
    const bool attackLifecycle = argc == 2 && std::strcmp(argv[1], "--attack-lifecycle") == 0;
    const bool suppressionStance = argc == 2 && std::strcmp(argv[1], "--suppression-stance") == 0;
    const bool stanceCommand = argc == 2 && std::strcmp(argv[1], "--stance-command") == 0;
    const bool meleeApproach = argc == 2 && std::strcmp(argv[1], "--melee-approach") == 0;
    const bool launch = argc == 2 && std::strcmp(argv[1], "--launch") == 0;
    if (argc > 2 || (argc == 2 && !pointsOnly && !attackLifecycle && !suppressionStance && !stanceCommand &&
        !meleeApproach && !launch)) return 2;
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    CHECK(InstallGameSimulationRandom(20260922) == GameSimulationRandomInstallError::None,
        "native deterministic RNG installed");
    GameContext& game = GetGameContext();
    CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(),
        "native interrupt regression runtime starts");
    if (failures) return 1;
    auto& repository = GetJa2SoldierRepository();
    repository.initializeSlots(); ResetJa2TacticalActorRosters(); ResetJa2TacticalInterruptForNewWorld();
    CHECK(AllocateWorldTileMap(static_cast<std::uint32_t>(WORLD_MAX)), "real logical world allocated");
    gubWorldMovementCosts = static_cast<UINT8 (*)[MAXDIR][2]>(
        MemAlloc(static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2));
    if (!gubWorldMovementCosts || !GetWorldTileMapSize()) return 1;
    std::memset(gubWorldMovementCosts, TRAVELCOST_BLOCKED, static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2);
    InitRenderParams(0); NotifyJa2TacticalWorldLoaded(1);
    RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
    gbPlayerNum = OUR_TEAM; gusSelectedSoldier = SoldierID{0};
    is_networked = is_client = is_server = false;
    gGameOptions.fNewTraitSystem = FALSE;
    gGameExternalOptions.fImprovedInterruptSystem = TRUE;
    gGameExternalOptions.ubBasicPercentRegisterValueIIS = 100;
    gGameExternalOptions.ubPercentRegisterValuePerLevelIIS = 0;
    gGameExternalOptions.ubBasicReactionTimeLengthIIS = 100;
    gGameExternalOptions.ubEnergyCostForWeaponWeight = 0;
    gGameExternalOptions.fBackGround = FALSE;
    gGameExternalOptions.fDisease = FALSE;
    gGameExternalOptions.ubAllowAlternativeWeaponHolding = 0;
    // A turn's morale asks for the campaign's progress, which divides by these;
    // x86 traps on a missing divisor where ARM gives zero.
    gGameOptions.ubDifficultyLevel = DIF_LEVEL_EASY;
    zDiffSetting[DIF_LEVEL_EASY].iNumKillsPerProgressPoint = 10;
    NUMBER_OF_SAMS = 1; gpSamSectorX[0] = 2; gpSamSectorY[0] = 4;
    SectorInfo[SECTOR(2, 4)].ubTraversability[THROUGH_STRATEGIC_MOVE] = ROAD;
    for (auto& team : gTacticalStatus.Team)
    {
        team.bFirstID = SoldierID{1}; team.bLastID = SoldierID{0};
    }
    gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0};
    gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{3};
    gTacticalStatus.Team[ENEMY_TEAM].bFirstID = SoldierID{263};
    gTacticalStatus.Team[ENEMY_TEAM].bLastID = SoldierID{263};
    gTacticalStatus.fEnemyInSector = TRUE;
    APBPConstants[AP_MAXIMUM] = 100;
    APBPConstants[AP_MIN_LIMIT] = -100;
    APBPConstants[BP_RATIO_RED_PTS_TO_NORMAL] = 100;

    TacticalActor& selected = *repository.resolve(0);
    TacticalActor& shooter = *repository.resolve(3);
    TacticalActor& target = *repository.resolve(263);
    for (TacticalActor* actor : {&selected, &shooter, &target})
    {
        const UINT16 slot = actor == &selected ? 0 : actor == &shooter ? 3 : 263;
        actor->identity().id() = SoldierID{slot}; actor->identity().incarnation() = slot + 1;
        actor->identity().profile() = NO_PROFILE; actor->identity().bodyType() = REGMALE;
        actor->roster().active() = actor->roster().inSector() = TRUE;
        actor->roster().team() = actor == &target ? ENEMY_TEAM : OUR_TEAM;
        actor->roster().side() = actor == &target ? 1 : 0;
        actor->aiBehavior().neutral() = FALSE; actor->assignment().current() = FIRST_SQUAD;
        actor->position().gridNo() = 7963 + (actor == &target ? 1 : actor == &shooter ? 160 : 0);
        actor->position().level() = 0; actor->position().direction() = SOUTH;
        actor->pathing().desiredDirection() = SOUTH;
        actor->animationPlayback().state() = STANDING; actor->animationPlayback().surface() = 0;
        actor->animationIntent().clearPendingAnimations(); actor->pendingAction().clearAction();
        actor->movement().mode() = WALKING;
        actor->vitals().health() = actor->vitals().maximumHealth() = 100;
        actor->vitals().breath() = actor->vitals().maximumBreath() = 100;
        actor->actionPoints().current() = actor == &target ? -30 : 100;
        actor->statistics().experienceLevel() = 5;
        actor->statistics().agility() = actor->statistics().dexterity() = 80;
        CHECK(AdoptJa2TacticalEntity(*actor), "exact native actor identity adopted");
    }
    target.awareness().opponentKnowledge()[shooter.identity().id()] = SEEN_CURRENTLY;
    selected.awareness().opponentKnowledge()[target.identity().id()] = SEEN_CURRENTLY;
    shooter.awareness().opponentKnowledge()[target.identity().id()] = SEEN_CURRENTLY;
    CHECK(UsingImprovedInterruptSystem(), "installed-style native IIS is active");
    gMAXITEMS_READ = 8;
    Item[5].usItemClass = IC_GUN; Weapon[5].ubWeaponType = GUN_RIFLE; Weapon[5].ubReadyTime = 6;
    Weapon[5].ubWeaponClass = RIFLECLASS; Weapon[5].ubCalibre = 1; Weapon[5].ubMagSize = 30;
    Item[6].usItemClass = IC_AMMO; Item[6].ubClassIndex = 0;
    Magazine[0].ubCalibre = 1; Magazine[0].ubMagSize = 30; Magazine[0].ubAmmoType = 0;
    Magazine[1].ubCalibre = NOAMMO; AmmoTypes[0].standardIssue = TRUE;
    CHECK(CreateItem(5, 100, &target.inventory()[HANDPOS]), "target carries a real native ordinary gun object");
    const INT16 readyCost = GetAPsToReadyWeapon(&target, READY_RIFLE_STAND);
    CHECK(readyCost > 0, "native ready-weapon rule computes a positive AP cost");

    if (suppressionStance || stanceCommand)
    {
        const AnimationSurfaceType retainedSurface = gAnimSurfaceDatabase[0];
        ETRLEObject frames[8]{}; SGPVObject video{};
        video.usNumberOfObjects = 8; video.pETRLEObject = frames;
        gAnimSurfaceDatabase[0].hVideoObject = &video;
        gAnimSurfaceDatabase[0].uiNumDirections = 8; gAnimSurfaceDatabase[0].uiNumFramesPerDir = 1;
        gAnimSurfaceDatabase[0].bStructDataType = NO_STRUCT; gAnimSurfaceDatabase[0].bProfile = -1;
        for (UINT16 animation : {UINT16(STANDING), UINT16(CROUCHING), UINT16(PRONE),
            UINT16(KNEEL_DOWN), UINT16(KNEEL_UP), UINT16(PRONE_DOWN), UINT16(PRONE_UP)})
        {
            gubAnimSurfaceIndex[REGMALE][animation] = 0;
            gubAnimSurfaceItemSubIndex[REGMALE][animation] = INVALID_ANIMATION;
        }
        APBPConstants[AP_CROUCH] = 6; APBPConstants[AP_PRONE] = 8;
        if (stanceCommand)
        {
            CHECK(BindJa2SimulationCommandExecutor(game), "real native command executor binds");
            shooter.status().flags() |= SOLDIER_PC;
            target.awareness().opponentKnowledge()[shooter.identity().id()] = NOT_HEARD_OR_SEEN;
            const auto id = GetJa2TacticalEntityId(shooter);
            std::uint64_t frame = 0;
            const auto dispatch = [&](UINT8 height, bool dedicated = true) {
                BeginSimulationCommandFrameBudget(++frame, 1);
                const auto result = TryDispatchSimulationCommandNow(SimulationCommand{ChangeStanceCommand{
                    id, height, dedicated ? SimulationCommandSource::NetworkPeer : SimulationCommandSource::System,
                    TacticalEventPolicy::LocalOnly, dedicated ? TacticalCommandAuthorityPolicy::DedicatedCoop :
                        TacticalCommandAuthorityPolicy::Legacy}});
                std::printf("Stance command: frame=%llu dedicated=%u height=%u status=%u animation=%u AP=%d\n",
                    static_cast<unsigned long long>(frame), dedicated ? 1u : 0u, unsigned(height),
                    unsigned(result.status), unsigned(shooter.animationPlayback().state()), int(shooter.actionPoints().current()));
                return result;
            };
            const auto unchanged = [&](UINT16 animation, INT16 ap) {
                return shooter.animationPlayback().state() == animation && shooter.actionPoints().current() == ap;
            };
            shooter.actionPoints().current() = 5;
            CHECK(dispatch(ANIM_CROUCH).status == SimulationCommandDispatchStatus::Discarded && unchanged(STANDING, 5),
                "server rejects a stance change the actor cannot afford before native mutation");
            shooter.animationPlayback().state() = STANDING;
            shooter.animationActivity().clearInterruptibility();
            shooter.actionPoints().current() = 6;
            CHECK(dispatch(ANIM_CROUCH).status == SimulationCommandDispatchStatus::Applied && unchanged(KNEEL_DOWN, 0),
                "exact native stance cost is affordable and spent once");
            CHECK(TacticalActorAnimationTransitions::initializeAnimation(shooter, CROUCHING, 0, FALSE),
                "accepted crouch reaches its native stationary transition");
            shooter.actionPoints().current() = 5;
            CHECK(dispatch(ANIM_STAND).status == SimulationCommandDispatchStatus::Discarded && unchanged(CROUCHING, 5),
                "server rechecks the new AP balance before a later stand request");
            shooter.animationPlayback().state() = PRONE;
            shooter.animationActivity().clearInterruptibility();
            shooter.actionPoints().current() = 13;
            CHECK(dispatch(ANIM_STAND).status == SimulationCommandDispatchStatus::Discarded && unchanged(PRONE, 13),
                "multi-stage rise requires the complete native cost before its first transition");
            shooter.animationPlayback().state() = PRONE;
            shooter.animationActivity().clearInterruptibility();
            shooter.animationActivity().turningFromProneMode() = TURNING_FROM_PRONE_START_UP_FROM_MOVE;
            shooter.actionPoints().current() = 8;
            CHECK(dispatch(ANIM_CROUCH).status == SimulationCommandDispatchStatus::Applied && unchanged(PRONE_UP, 0) &&
                shooter.animationActivity().turningFromProneMode() == TURNING_FROM_PRONE_OFF,
                "explicit player stance clears the native movement-turn exemption and charges AP");
            shooter.animationPlayback().state() = STANDING;
            shooter.actionPoints().current() = 100;
            shooter.animationActivity().nonInterruptible() = TRUE;
            CHECK(dispatch(ANIM_CROUCH).status == SimulationCommandDispatchStatus::Discarded && unchanged(STANDING, 100),
                "a noninterruptible native animation cannot be acknowledged as a changed stance");
            shooter.animationPlayback().state() = STANDING;
            shooter.animationActivity().clearInterruptibility();
            shooter.actionPoints().current() = 5;
            CHECK(dispatch(ANIM_CROUCH, false).status == SimulationCommandDispatchStatus::Applied && unchanged(KNEEL_DOWN, -1),
                "ordinary forced system stance retains its existing AP policy");
            shooter.animationCache().reset();
            gAnimSurfaceDatabase[0] = retainedSurface;
            MemFree(gubWorldMovementCosts); gubWorldMovementCosts = nullptr; ReleaseWorldTileMap();
            std::printf("Native server stance admission: %s\n", failures ? "FAIL" : "PASS");
            return failures ? 1 : 0;
        }
        APBPConstants[AP_SUPPRESSION_MOD] = 100;
        APBPConstants[AP_MAX_SUPPRESSED] = 20;
        APBPConstants[AP_MAX_TURN_SUPPRESSED] = 100;
        APBPConstants[AP_LOST_PER_MORALE_DROP] = 0;
        gGameExternalOptions.sSuppressionEffectiveness = 100;
        gGameExternalOptions.usSuppressionEffectivenessPlayer = 100;
        gGameExternalOptions.fNewSuppressionCode = FALSE;
        gGameExternalOptions.ubMaxSuppressionShock = 0;
        gGameExternalOptions.usSuppressionShockEffect = 0;
        gGameExternalOptions.ubSuppressionToleranceMin = 0;
        gGameExternalOptions.ubSuppressionToleranceMax = 20;
        gGameExternalOptions.fFriendliesAffectTolerance = FALSE;
        shooter.status().flags() |= SOLDIER_PC;
        shooter.awareness().visibility() = -1;
        for (auto& knowledge : shooter.awareness().opponentKnowledge()) knowledge = NOT_HEARD_OR_SEEN;
        selected.targeting().targetId() = NOBODY;
        CHECK(AddJa2ActiveTacticalActor(GetJa2TacticalEntityId(shooter)) >= 0,
            "suppressed actor is in the real active roster");
        for (const UINT16 initial : {UINT16(STANDING), UINT16(CROUCHING)})
        {
            shooter.animationPlayback().state() = initial;
            shooter.animationActivity().clearInterruptibility();
            shooter.actionPoints().current() = 100;
            shooter.suppression().beginTurn();
            shooter.suppression().points() = 8;
            CHECK(BeginJa2TacticalCombatAction(), "real attack completion owns the suppression calculation");
            (void)ReduceAttackBusyCount();
            const bool crouching = initial == STANDING;
            CHECK(shooter.animationPlayback().state() == (crouching ? KNEEL_DOWN : PRONE_DOWN),
                "native suppression selects and starts its ordinary stance transition");
            CHECK(shooter.actionPoints().current() == 80,
                "native suppression includes the transition in its 20 AP penalty exactly once");
            CHECK(GetJa2PendingTacticalCombatActions() == 1 && shooter.animationActivity().suppressionStanceChange(),
                "suppression holds the native action until its animation finishes");
            CHECK(TacticalActorAnimationTransitions::initializeAnimation(shooter, crouching ? CROUCHING : PRONE, 0, FALSE),
                "native transition to stationary stance completes suppression");
            CHECK(GetJa2PendingTacticalCombatActions() == 0 && !shooter.animationActivity().suppressionStanceChange(),
                "ordinary animation completion releases the suppression action");
            CHECK(!shooter.animationActivity().stanceCostWaived(),
                "completed suppression cannot leave a waiver for a later player action");
            const INT16 cost = crouching ? GetAPsCrouch(&shooter, TRUE * 2) : GetAPsProne(&shooter, TRUE * 2);
            const INT16 before = shooter.actionPoints().current();
            CHECK(TacticalActorOrientation::changeStance(shooter, crouching ? ANIM_STAND : ANIM_CROUCH),
                "player-requested rise uses the native stance service");
            CHECK(cost > 0 && shooter.actionPoints().current() == before - cost,
                "later player stance change spends its complete native AP cost");
            CHECK(shooter.animationPlayback().state() == (crouching ? KNEEL_UP : PRONE_UP),
                "player action starts the actual rise animation");
        }
        shooter.animationCache().reset();
        gAnimSurfaceDatabase[0] = retainedSurface;
        MemFree(gubWorldMovementCosts); gubWorldMovementCosts = nullptr; ReleaseWorldTileMap();
        std::printf("Native suppression stance cost: %s\n", failures ? "FAIL" : "PASS");
        return failures ? 1 : 0;
    }

    if (launch)
    {
        // A throwing knife and a rocket are aimed and fired like a gun, but the
        // weapon leaves the hand: real stock objects and attack ends, with the
        // dispatch's report (FireWeapon) made here.
        using Outcome = DedicatedCoopAttackOutcome;
        DedicatedServerOptions options; options.enabled = true; options.mode = DedicatedServerMode::Coop;
        InstallDedicatedServerOptions(options);
        Item[3].usItemClass = IC_THROWING_KNIFE; Item[3].ubPerPocket = 4;
        Item[4].usItemClass = IC_LAUNCHER; Item[4].usItemFlag = ITEM_rocketlauncher;
        Item[7].usItemClass = IC_LAUNCHER;
        CHECK(IsDedicatedCoopAimedWeapon(3) && IsDedicatedCoopAimedWeapon(4) && IsDedicatedCoopAimedWeapon(5) &&
            !IsDedicatedCoopAimedWeapon(7) && !IsDedicatedCoopAimedWeapon(6) && !IsDedicatedCoopAimedWeapon(NOTHING) &&
            !IsDedicatedCoopAimedWeapon(MAXITEMS), "stock aims a gun, a throwing knife and a rocket launcher");
        const auto id = GetJa2TacticalEntityId(shooter);
        auto& hand = shooter.inventory()[HANDPOS];
        std::uint64_t sequence = 20;
        DedicatedCoopAttackState state;
        CHECK(BindDedicatedCoopAttackState(state), "the attack tracker binds");
        const auto fire = [&](UINT16 item, auto&& leave) {
            CHECK(BeginDedicatedCoopAttack(++sequence, shooter), "the attack starts its record");
            CHECK(BeginJa2TacticalCombatAction(), "the throw or launch starts");
            if (item != NOTHING) RecordDedicatedCoopAttackLaunch(shooter, item);
            leave();
            (void)ReduceAttackBusyCount();
            const Outcome outcome = CaptureDedicatedCoopAttackOutcome(sequence, 1, id);
            CHECK(!state.failure() && ReleaseDedicatedCoopAttack(sequence, 1, id), "the attack ends and retires");
            return outcome;
        };
        CHECK(CreateItems(3, 100, 2, &hand), "the merc holds two throwing knives");
        CHECK(fire(3, [&] { hand.RemoveObjectsFromStack(1); }) == Outcome::Completed && hand.ubNumberOfObjects == 1,
            "a thrown knife is a completed attack with one knife left");
        CHECK(fire(3, [&] { hand.RemoveObjectsFromStack(1); }) == Outcome::Completed && !hand.exists(),
            "so is the last one, which leaves an empty hand");
        CHECK(CreateItem(4, 100, &hand), "the merc holds a rocket launcher");
        CHECK(fire(NOTHING, [] {}) == Outcome::Interrupted && hand.usItem == 4,
            "a launch that did not come is an interrupted attack");
        CHECK(fire(4, [&] { DeleteObj(&hand); }) == Outcome::Completed, "a launcher of one shot is gone after it");
        CHECK(CreateItem(4, 100, &hand) && BeginDedicatedCoopAttack(++sequence, shooter), "another launch starts");
        RecordDedicatedCoopAttackLaunch(selected, 4);
        CHECK(!state.failure(), "somebody else's rocket is not this attack's");
        RecordDedicatedCoopAttackLaunch(shooter, 3);
        CHECK(state.failure() != nullptr, "a launch of another weapon fails closed");
        state.reset();
        CHECK(CreateItem(7, 100, &hand) && !BeginDedicatedCoopAttack(++sequence, shooter),
            "a grenade launcher is a throw, not an aimed attack");
        // The rifle stays in the hand when its attached launcher fires; afterwards
        // nothing is attached to ask whether it exists.
        shooter.attackSelection().weaponMode() = WM_ATTACHED_GL;
        CHECK(CreateItem(5, 100, &hand) && fire(5, [] {}) == Outcome::Completed && hand.usItem == 5,
            "an attached launcher's grenade is a completed attack");
        shooter.attackSelection().weaponMode() = WM_ATTACHED_GL;
        CHECK(fire(7, [] {}) == Outcome::Completed && hand.usItem == 5,
            "also when the launch names the launcher itself, as that of stock's own click does");
        for (const bool under : {true, false})
        {
            shooter.attackSelection().weaponMode() = under ? WM_ATTACHED_GL : WM_NORMAL;
            CHECK(BeginDedicatedCoopAttack(++sequence, shooter), "another attack with the rifle starts");
            RecordDedicatedCoopAttackLaunch(shooter, under ? 3 : 7);
            CHECK(state.failure() != nullptr, "a knife from under the barrel, or a grenade from the rifle itself, still fails closed");
            state.reset();
        }
        shooter.attackSelection().weaponMode() = WM_ATTACHED_GL; // stock has gone back to the rifle by now
        CHECK(!EnoughAmmo(&shooter, FALSE, HANDPOS), "an empty attached launcher has nothing to fire");
        OBJECTTYPE* volatile nothing = nullptr;
        CHECK(!nothing->exists(), "stock asks a missing object whether it exists");
        shooter.attackSelection().weaponMode() = WM_NORMAL;
        DeleteObj(&hand);
        MemFree(gubWorldMovementCosts); gubWorldMovementCosts = nullptr; ReleaseWorldTileMap();
        std::printf("Native launch and thrown knife: %s\n", failures ? "FAIL" : "PASS");
        return failures ? 1 : 0;
    }

    if (meleeApproach)
    {
        // A stab or punch that walks up first (stock's pending strike): the
        // attack is pending while the merc walks but owns no native chain until
        // stock's arrival begins the strike; a walk that stops short ends it as
        // interrupted and drops the leftover strike. Real native halts, attack
        // ends and the merc's own state; the route itself is staged.
        using Outcome = DedicatedCoopAttackOutcome;
        DedicatedServerOptions options; options.enabled = true; options.mode = DedicatedServerMode::Coop;
        InstallDedicatedServerOptions(options);
        Item[NOTHING].usItemClass = IC_PUNCH; // an empty hand punches
        Item[4].usItemClass = IC_BLADE;
        const auto id = GetJa2TacticalEntityId(shooter);
        const INT32 strike = target.position().gridNo();
        const INT32 actionTile = strike + 160;
        const auto walk = [&](UINT8 action) {
            shooter.position().gridNo() = 8123;
            shooter.vitals().health() = 100;
            shooter.pendingAction().begin(action);
            shooter.pendingAction().secondaryData() = strike;
            shooter.pendingAction().tertiaryData() = NORTHEAST;
            shooter.pathing().finalDestinationGrid() = actionTile;
            shooter.pathing().pathIndex() = 0; shooter.pathing().pathSize() = 2;
            shooter.animationPlayback().state() = WALKING;
            shooter.animationIntent().clearPendingAnimations();
            shooter.movement().setOutOfActionPoints(false);
            shooter.movement().clearDelay();
        };
        std::uint64_t sequence = 10;
        const auto begin = [&](UINT8 action) {
            walk(action);
            return BeginDedicatedCoopMeleeApproach(++sequence, shooter, strike, NORTHEAST);
        };
        DedicatedCoopAttackState state;
        CHECK(begin(MERC_PUNCH) && !DedicatedCoopAttackPending() && !UpdateDedicatedCoopMeleeApproach(),
            "an unbound seam leaves a stock walk-up untracked");
        CHECK(BindDedicatedCoopAttackState(state), "the co-op tracker binds");

        CHECK(begin(MERC_PUNCH) && DedicatedCoopAttackPending() &&
            CaptureDedicatedCoopAttackOutcome(sequence, 1, id) == Outcome::Pending,
            "a walk-up is a pending attack: orders wait while the merc walks");
        TacticalActor* owner = &selected;
        CHECK(!ResolveDedicatedCoopAttackOwner(owner) && owner == nullptr && !BeginDedicatedCoopAttack(99, selected),
            "a merc still walking up owns no native chain, and no second attack starts");
        CHECK(!UpdateDedicatedCoopMeleeApproach(), "a moving merc with its route ahead keeps walking");
        shooter.animationPlayback().state() = STANDING;
        shooter.animationIntent().pendingAnimation() = WALKING;
        CHECK(!UpdateDedicatedCoopMeleeApproach(), "a merc readying before its first step keeps walking");
        shooter.animationIntent().clearPendingAnimations();
        shooter.pathing().pathIndex() = shooter.pathing().pathSize();
        shooter.movement().waitForGrid(actionTile, 3);
        CHECK(!UpdateDedicatedCoopMeleeApproach(), "a merc waiting for a tile to clear keeps walking");
        shooter.movement().clearDelay();
        shooter.pathing().pathIndex() = 0;
        selected.targeting().lastGridNo() = 42;
        CHECK(BeginJa2TacticalCombatAction(), "an unrelated native attack starts during the walk");
        (void)ReduceAttackBusyCount();
        CHECK(CaptureDedicatedCoopAttackOutcome(sequence, 1, id) == Outcome::Pending && !state.failure(),
            "an unrelated attack ending during the walk is not this attack's");

        CHECK(TacticalActorRouteExecution::haltForSighting(shooter, true) && shooter.movement().outOfActionPoints(),
            "stock's turn-based sighting halt stops the walk");
        const char* why = UpdateDedicatedCoopMeleeApproach();
        CHECK(why && std::strcmp(why, "stopped") == 0 && !shooter.pendingAction().active() &&
            CaptureDedicatedCoopAttackOutcome(sequence, 1, id) == Outcome::Interrupted && !DedicatedCoopAttackPending(),
            "a halted walk-up ends as interrupted and its leftover pending strike is dropped");
        CHECK(ReleaseDedicatedCoopAttack(sequence, 1, id), "the interrupted walk-up's receipt retires it");

        CHECK(begin(MERC_PUNCH), "a second walk-up starts");
        CHECK(TacticalActorRouteExecution::stopAt(shooter, shooter.position().gridNo(), NORTH),
            "stock's stop drops a real-time walk and its pending strike");
        why = UpdateDedicatedCoopMeleeApproach();
        CHECK(why && std::strcmp(why, "cancelled") == 0 &&
            CaptureDedicatedCoopAttackOutcome(sequence, 1, id) == Outcome::Interrupted,
            "a walk-up whose stock pending strike is gone ends as interrupted");
        CHECK(ReleaseDedicatedCoopAttack(sequence, 1, id), "the cancelled walk-up retires");

        CHECK(begin(MERC_PUNCH), "a third walk-up starts");
        shooter.pendingAction().begin(MERC_TALK);
        why = UpdateDedicatedCoopMeleeApproach();
        CHECK(why && std::strcmp(why, "cancelled") == 0 && shooter.pendingAction().action() == MERC_TALK,
            "another pending action ends the walk-up without being touched");
        CHECK(ReleaseDedicatedCoopAttack(sequence, 1, id), "the replaced walk-up retires");

        CHECK(begin(MERC_PUNCH), "a fourth walk-up starts");
        shooter.vitals().health() = OKLIFE - 1;
        why = UpdateDedicatedCoopMeleeApproach();
        CHECK(why && std::strcmp(why, "merc down") == 0 && !shooter.pendingAction().active(),
            "a merc going down ends its walk-up and drops its strike");
        shooter.vitals().health() = 100;
        CHECK(ReleaseDedicatedCoopAttack(sequence, 1, id), "the downed walk-up retires");

        CHECK(begin(MERC_PUNCH), "a fifth walk-up starts");
        for (int frame = 0; frame < 3000; ++frame)
            if (UpdateDedicatedCoopMeleeApproach()) { why = "early"; break; }
        why = UpdateDedicatedCoopMeleeApproach();
        CHECK(why && std::strcmp(why, "stalled") == 0 && !shooter.pendingAction().active(),
            "a walk-up that never arrives stalls out after its frame limit");
        CHECK(ReleaseDedicatedCoopAttack(sequence, 1, id), "the stalled walk-up retires");

        CHECK(begin(MERC_PUNCH), "a refused walk-up starts its record");
        AbandonDedicatedCoopAttack(sequence);
        CHECK(!DedicatedCoopAttackPending() && !state.failure() && begin(MERC_PUNCH),
            "a walk-up refused before its route started leaves nothing behind");

        NoteDedicatedCoopMeleeArrival(selected, true);
        CHECK(!ResolveDedicatedCoopAttackOwner(owner), "another merc's arrival is not this walk-up's");
        NoteDedicatedCoopMeleeArrival(shooter, true);
        shooter.pendingAction().clearAction();
        shooter.position().gridNo() = actionTile;
        CHECK(!UpdateDedicatedCoopMeleeApproach() && ResolveDedicatedCoopAttackOwner(owner) && owner == &shooter,
            "on stock's arrival the strike's native chain is this attack's");
        CHECK(BeginJa2TacticalCombatAction(), "the strike's native action starts");
        RecordDedicatedCoopAttackStrike(shooter, NOTHING);
        (void)ReduceAttackBusyCount();
        CHECK(CaptureDedicatedCoopAttackOutcome(sequence, 1, id) == Outcome::Completed && !state.failure(),
            "the walked-up punch completes like an adjacent one");
        CHECK(ReleaseDedicatedCoopAttack(sequence, 1, id), "the completed walk-up retires");

        CHECK(begin(MERC_PUNCH), "a walk-up whose strike cannot begin starts");
        NoteDedicatedCoopMeleeArrival(shooter, false);
        CHECK(CaptureDedicatedCoopAttackOutcome(sequence, 1, id) == Outcome::Interrupted && !DedicatedCoopAttackPending(),
            "an arrival whose stock strike does not begin ends as interrupted");
        CHECK(ReleaseDedicatedCoopAttack(sequence, 1, id), "the strikeless arrival retires");

        CHECK(CreateItem(4, 100, &shooter.inventory()[HANDPOS]), "the merc holds a knife");
        CHECK(begin(MERC_PUNCH) && UpdateDedicatedCoopMeleeApproach() && shooter.pendingAction().action() == MERC_PUNCH,
            "a knife walks up to stab: a pending punch is not its strike");
        CHECK(ReleaseDedicatedCoopAttack(sequence, 1, id), "the mismatched walk-up retires");
        CHECK(begin(MERC_KNIFEATTACK) && !UpdateDedicatedCoopMeleeApproach(), "a knife walk-up keeps its stab");
        RecordDedicatedCoopAttackStrike(shooter, 4);
        CHECK(state.failure() != nullptr, "a strike before the walk-up arrives fails closed");
        state.reset();

        // A gun set to the bayonet under it stabs with that: it walks up like a
        // knife, and an empty magazine does not matter.
        OBJECTTYPE& armed = shooter.inventory()[HANDPOS];
        const auto fixBayonet = [&] {
            Item[4].uiIndex = 4;
            OBJECTTYPE bayonet;
            CHECK(CreateItem(5, 100, &armed) && CreateItem(4, 100, &bayonet), "a gun and the blade for it");
            armed[0]->data.gun.ubGunShotsLeft = 0;
            armed[0]->attachments.push_back(bayonet);
        };
        fixBayonet();
        CHECK(DedicatedCoopMeleeWeapon(shooter) == MAXITEMS && !begin(MERC_KNIFEATTACK), "set to fire it stabs nobody");
        shooter.attackSelection().weaponMode() = WM_ATTACHED_BAYONET;
        CHECK(DedicatedCoopMeleeWeapon(shooter) == 4, "set to the bayonet that is what strikes");
        CHECK(begin(MERC_PUNCH) && UpdateDedicatedCoopMeleeApproach(), "a bayonet does not punch");
        CHECK(ReleaseDedicatedCoopAttack(sequence, 1, id), "the mismatched bayonet walk-up retires");
        CHECK(begin(MERC_KNIFEATTACK) && !UpdateDedicatedCoopMeleeApproach(), "it walks up to stab");
        NoteDedicatedCoopMeleeArrival(shooter, true);
        shooter.pendingAction().clearAction();
        CHECK(BeginJa2TacticalCombatAction(), "the stab's native action starts");
        RecordDedicatedCoopAttackStrike(shooter, 4);
        (void)ReduceAttackBusyCount();
        CHECK(CaptureDedicatedCoopAttackOutcome(sequence, 1, id) == Outcome::Completed && !state.failure() &&
            ReleaseDedicatedCoopAttack(sequence, 1, id), "and the stab completes the attack");
        CHECK(BeginDedicatedCoopAttack(++sequence, shooter), "an adjacent stab starts at once");
        RecordDedicatedCoopAttackStrike(shooter, 5);
        CHECK(state.failure() != nullptr, "a blow with the gun itself is not this attack's");
        state.reset();
        armed[0]->attachments.clear();
        CHECK(DedicatedCoopMeleeWeapon(shooter) == MAXITEMS && !BeginDedicatedCoopAttack(++sequence, shooter),
            "without its bayonet it strikes nobody");
        shooter.attackSelection().weaponMode() = WM_NORMAL;
        DeleteObj(&armed);

        // Someone lying down covers more than their own tile. Stock strikes at the one
        // beside the attacker, so a punch from there is real and has to start.
        CHECK(BindJa2SimulationCommandExecutor(game) && InitPathAI(), "the native executor and path search start");
        std::memset(gubWorldMovementCosts, TRAVELCOST_FLAT, static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2);
        const AnimationSurfaceType retainedSurface = gAnimSurfaceDatabase[0];
        const AnimationSurfaceType retainedUnarmed = gAnimSurfaceDatabase[RGMNOTHING_STD];
        ETRLEObject frames[8]{}; SGPVObject video{};
        video.usNumberOfObjects = 8; video.pETRLEObject = frames;
        gAnimSurfaceDatabase[0].hVideoObject = &video;
        gAnimSurfaceDatabase[0].uiNumDirections = 8; gAnimSurfaceDatabase[0].uiNumFramesPerDir = 1;
        gAnimSurfaceDatabase[0].bStructDataType = NO_STRUCT; gAnimSurfaceDatabase[0].bProfile = -1;
        gAnimSurfaceDatabase[RGMNOTHING_STD] = gAnimSurfaceDatabase[0];
        for (UINT16 animation : {UINT16(STANDING), UINT16(CROUCHING), UINT16(KNEEL_DOWN), UINT16(PUNCH_LOW),
            UINT16(CROUCH_STAB), UINT16(STAND_FALLFORWARD_STOP)})
        {
            gubAnimSurfaceIndex[REGMALE][animation] = 0;
            gubAnimSurfaceItemSubIndex[REGMALE][animation] = INVALID_ANIMATION;
        }
        target.animationPlayback().state() = STAND_FALLFORWARD_STOP;
        target.collapseState().collapse(); target.vitals().breath() = 4;
        target.awareness().visibility() = 1;
        CHECK(AddJa2ActiveTacticalActor(GetJa2TacticalEntityId(target)) >= 0, "the fallen enemy is in the active roster");
        // The fallen pose, facing south: the base tile and two to the south.
        STRUCTURE body[3]{};
        for (INT32 tile = 0; tile < 3; ++tile)
        {
            body[tile].fFlags = STRUCTURE_PERSON; body[tile].usStructureID = target.identity().id().i;
            body[tile].sGridNo = strike + tile * WORLD_COLS;
            gpWorldLevelData[body[tile].sGridNo].pStructureHead = &body[tile];
        }
        shooter.status().flags() |= SOLDIER_PC;
        APBPConstants[AP_PUNCH] = 8; APBPConstants[AP_CROUCH] = 6;
        // Once plainly, once aimed, and once in real time, where stock's click aims by itself.
        enum class Blow { Plain, Aimed, RealTime };
        std::uint64_t blows = 0;
        for (const Blow blow : {Blow::Plain, Blow::Aimed, Blow::RealTime})
        {
            RestoreJa2TacticalTurnState(blow == Blow::RealTime ? ACTIVE | TURNBASED : ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
            shooter.position().gridNo() = shooter.pathing().finalDestinationGrid() = strike + WORLD_COLS - 1;
            shooter.position().direction() = shooter.pathing().desiredDirection() = EAST;
            shooter.pathing().pathIndex() = shooter.pathing().pathSize() = 0;
            shooter.animationPlayback().state() = CROUCHING;
            shooter.animationIntent().clearPendingAnimations(); shooter.animationActivity().clearInterruptibility();
            shooter.pendingAction().clearAction(); shooter.attackSelection().hand() = HANDPOS;
            shooter.actionPoints().current() = 100; target.roster().active() = TRUE;
            AuthoritativeMeleeAttackCommand punch;
            CHECK(PrepareAuthoritativeMeleeAttackCommand(id, GetJa2TacticalEntityId(target), punch, blow == Blow::Aimed) &&
                punch.expectedTargetGrid == strike, "a lying enemy can be struck from beside their second tile");
            BeginSimulationCommandFrameBudget(++blows, 1);
            const auto struck = TryDispatchSimulationCommandNow(SimulationCommand{punch});
            CHECK(struck.status == SimulationCommandDispatchStatus::Applied &&
                shooter.animationPlayback().state() == PUNCH_LOW &&
                shooter.targeting().gridNo() == strike + WORLD_COLS &&
                shooter.targeting().targetId() == target.identity().id() && DedicatedCoopAttackPending(),
                "the punch starts at the tile beside the attacker and is aimed at whoever lies there");
            // UseHandToHand takes half of the aim in points and hits with the whole of it.
            CHECK(shooter.aiPlanning().aimTime() == (blow == Blow::Plain ? 0 : blow == Blow::Aimed ? 6 // REFINE_PUNCH_2
                : static_cast<int>(AllowedAimingLevels(&shooter, strike))) && (blow == Blow::Plain || shooter.aiPlanning().aimTime() > 0),
                "an aimed punch has the aim that stock's click gives it");
            state.reset(); ResetJa2TacticalCombatActions();
        }
        {
            // The same enemy and a bayonet: stock's stab with the blade, for a stab's
            // price, and the gun stays what the client expects in the hand.
            fixBayonet();
            APBPConstants[AP_MIN_AIM_ATTACK] = 10;
            Weapon[4].ubShotsPer4Turns = 20;
            gItemSettings.fShotsPer4TurnsModifierBlade = 1.0f;
            RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
            shooter.attackSelection().weaponMode() = WM_ATTACHED_BAYONET;
            shooter.position().gridNo() = shooter.pathing().finalDestinationGrid() = strike + WORLD_COLS - 1;
            shooter.position().direction() = shooter.pathing().desiredDirection() = EAST;
            shooter.pathing().pathIndex() = shooter.pathing().pathSize() = 0;
            shooter.animationPlayback().state() = CROUCHING;
            shooter.animationIntent().clearPendingAnimations(); shooter.animationActivity().clearInterruptibility();
            shooter.pendingAction().clearAction(); shooter.attackSelection().hand() = HANDPOS;
            shooter.actionPoints().current() = 100; target.roster().active() = TRUE;
            AimedFirearmAttackPreview price;
            AuthoritativeMeleeAttackCommand stab;
            CHECK(PreviewMeleeAttack(id, GetJa2TacticalEntityId(target), true, AIM_SHOT_RANDOM, price) && price.computed &&
                price.possible && price.actionPointCost > 0, "a bayonet has a stab's price");
            std::printf("the stab: computed=%d possible=%d price=%d of %d\n", price.computed, price.possible, price.actionPointCost,
                price.actionPointsAvailable);
            CHECK(PrepareAuthoritativeMeleeAttackCommand(id, GetJa2TacticalEntityId(target), stab, true) &&
                stab.expectedHandItem == 5, "and an order that names the gun");
            BeginSimulationCommandFrameBudget(++blows, 1);
            CHECK(TryDispatchSimulationCommandNow(SimulationCommand{stab}).status == SimulationCommandDispatchStatus::Applied &&
                shooter.animationPlayback().state() == CROUCH_STAB && shooter.attackSelection().weapon() == 4 &&
                shooter.targeting().targetId() == target.identity().id() && DedicatedCoopAttackPending(),
                "the merc stabs with it");
            state.reset(); ResetJa2TacticalCombatActions();
            shooter.attackSelection().weaponMode() = WM_NORMAL;
            DeleteObj(&armed);
        }
        for (const STRUCTURE& part : body) gpWorldLevelData[part.sGridNo].pStructureHead = nullptr;
        for (TacticalActor* actor : {&selected, &shooter, &target}) actor->animationCache().reset();
        gAnimSurfaceDatabase[0] = retainedSurface; gAnimSurfaceDatabase[RGMNOTHING_STD] = retainedUnarmed;
        ShutDownPathAI();
        MemFree(gubWorldMovementCosts); gubWorldMovementCosts = nullptr; ReleaseWorldTileMap();
        std::printf("Native melee walk-up: %s\n", failures ? "FAIL" : "PASS");
        return failures ? 1 : 0;
    }

    if (attackLifecycle)
    {
        using Outcome = DedicatedCoopAttackOutcome;
        DedicatedServerOptions options; options.enabled = true; options.mode = DedicatedServerMode::Coop;
        InstallDedicatedServerOptions(options);
        CHECK(CreateItem(5, 100, &shooter.inventory()[HANDPOS]), "actual native shooter gun created");
        shooter.inventory()[HANDPOS][0]->data.gun.ubGunShotsLeft = 3;
        shooter.targeting().targetId() = target.identity().id();
        shooter.targeting().gridNo() = target.position().gridNo();
        shooter.targeting().lastGridNo() = NOWHERE;
        selected.targeting().lastGridNo() = 42;
        const auto id = GetJa2TacticalEntityId(shooter);
        DedicatedCoopAttackState state, other;
        CHECK(BeginDedicatedCoopAttack(0, shooter) && !DedicatedCoopAttackPending(), "unbound seam leaves normal gameplay untracked");
        CHECK(BindDedicatedCoopAttackState(state) && !BindDedicatedCoopAttackState(other), "only one owner can bind the native chain");
        CHECK(BeginJa2TacticalCombatAction(), "unrelated native action owns its existing counter");
        CHECK(!BeginDedicatedCoopAttack(0, shooter) && !DedicatedCoopAttackPending(), "remote attack cannot take ownership of an existing native chain");
        CHECK(CompleteJa2TacticalCombatAction(), "fixture drains the unrelated action");
        CHECK(BeginDedicatedCoopAttack(0, shooter) && DedicatedCoopAttackPending(), "sequence zero starts the exact native attack");
        CHECK(!BeginDedicatedCoopAttack(1, selected), "another actor cannot overlap the native attack");
        shooter.animationActivity().turningToShoot() = TRUE;
        CHECK(TacticalActorRouteExecution::haltForSighting(shooter, true), "real native sighting cancels the pending fire turn");
        CHECK(CaptureDedicatedCoopAttackOutcome(0, 1, id) == Outcome::Interrupted && !DedicatedCoopAttackPending(),
            "native cancellation drains without manufacturing a shot");
        CHECK(!shooter.animationActivity().turningToShoot() && shooter.inventory()[HANDPOS][0]->data.gun.ubGunShotsLeft == 3,
            "sighting cancellation leaves ammunition unchanged");
        CHECK(shooter.targeting().lastGridNo() == target.position().gridNo() && selected.targeting().lastGridNo() == 42 && gusSelectedSoldier == SoldierID{0},
            "ordinary completion belongs to actor 3 while selected actor 0 stays untouched");
        CHECK(!ReleaseDedicatedCoopAttack(1, 1, id) && !ReleaseDedicatedCoopAttack(0, 2, id) &&
            !ReleaseDedicatedCoopAttack(0, 1, TacticalEntityId{id.slot, id.incarnation + 1}), "foreign acknowledgements cannot retire a native outcome");
        CHECK(!BeginDedicatedCoopAttack(1, shooter), "terminal outcome remains retained until its receipt is acknowledged");
        UnbindDedicatedCoopAttackState(other);
        CHECK(ReleaseDedicatedCoopAttack(0, 1, id), "exact native cancellation can be acknowledged once");
        CHECK(BeginDedicatedCoopAttack(1, shooter) && BeginJa2TacticalCombatAction(), "next fresh native attack owns a real combat action");
        DeductAmmo(&shooter, HANDPOS);
        CHECK(shooter.inventory()[HANDPOS][0]->data.gun.ubGunShotsLeft == 2, "native ammunition accounting consumes the actual round");
        (void)ReduceAttackBusyCount();
        CHECK(CaptureDedicatedCoopAttackOutcome(1, 1, id) == Outcome::Completed && !state.failure(),
            "native action drain follows the actual shooter's ammunition use");
        CHECK(ReleaseDedicatedCoopAttack(1, 1, id) && !ReleaseDedicatedCoopAttack(1, 1, id), "a terminal acknowledgement is consumed once");
        // The launcher or the gun under the barrel fires its own rounds: the rifle that holds
        // it may be empty. A shot that does not come leaves nothing of its order behind.
        {
            const auto loaded = shooter.inventory()[HANDPOS][0]->data.gun.ubGunShotsLeft;
            shooter.inventory()[HANDPOS][0]->data.gun.ubGunShotsLeft = 0;
            CHECK(!BeginDedicatedCoopAttack(2, shooter) && !DedicatedCoopAttackPending(), "an empty rifle starts no attack of its own");
            for (const INT8 mode : {INT8(WM_ATTACHED_GL), INT8(WM_ATTACHED_GL_BURST), INT8(WM_ATTACHED_UB), INT8(WM_ATTACHED_UB_BURST), INT8(WM_ATTACHED_UB_AUTO)})
            {
                shooter.attackSelection().weaponMode() = mode;
                CHECK(BeginDedicatedCoopAttack(2, shooter) && DedicatedCoopAttackPending(), "what is under its barrel does");
                state.reset();
            }
            shooter.fireControl().burstCounter() = 1; shooter.fireControl().autofireShots() = 6;
            shooter.fireControl().spreadIndex() = TRUE; shooter.attackSelection().shotLocation() = AIM_SHOT_HEAD;
            CHECK(BeginDedicatedCoopAttack(3, shooter), "six rounds from under the barrel are ordered");
            shooter.animationActivity().turningToShoot() = TRUE;
            CHECK(TacticalActorRouteExecution::haltForSighting(shooter, true), "and a sighting stops them");
            CHECK(CaptureDedicatedCoopAttackOutcome(3, 1, id) == Outcome::Interrupted && ReleaseDedicatedCoopAttack(3, 1, id) &&
                shooter.fireControl().autofireShots() == 1 && shooter.fireControl().spreadIndex() == FALSE &&
                shooter.attackSelection().shotLocation() == AIM_SHOT_RANDOM,
                "the rounds, the spread and the body part of the lost order are forgotten");
            shooter.attackSelection().weaponMode() = WM_NORMAL;
            shooter.fireControl().burstCounter() = 0; shooter.fireControl().autofireShots() = 0;
            shooter.inventory()[HANDPOS][0]->data.gun.ubGunShotsLeft = loaded;
        }
        // The last bullets of someone else's burst land while the merc still turns to shoot.
        CHECK(BeginDedicatedCoopAttack(4, shooter), "a shot that still has to be turned for starts");
        shooter.animationActivity().turningToShoot() = TRUE;
        NoteDedicatedCoopChainStarter(target);
        CHECK(BeginJa2TacticalCombatAction(), "someone else's bullets are in the air");
        (void)ReduceAttackBusyCount();
        CHECK(DedicatedCoopAttackPending() && shooter.animationActivity().turningToShoot() && !state.failure(),
            "their landing does not end this shot");
        shooter.animationActivity().turningToShoot() = FALSE;
        shooter.animationIntent().pendingAnimation() = STAB;
        NoteDedicatedCoopChainStarter(target);
        CHECK(BeginJa2TacticalCombatAction(), "the same while a strike waits for its stance");
        (void)ReduceAttackBusyCount();
        CHECK(DedicatedCoopAttackPending() && !state.failure(), "nor does it end a strike that has yet to come");
        shooter.animationIntent().clearPendingAnimation();
        CHECK(BeginJa2TacticalCombatAction(), "the merc's own shot is in the air");
        DeductAmmo(&shooter, HANDPOS);
        (void)ReduceAttackBusyCount();
        CHECK(CaptureDedicatedCoopAttackOutcome(4, 1, id) == Outcome::Completed && ReleaseDedicatedCoopAttack(4, 1, id) &&
            !state.failure(), "the merc's own shot does");
        // A throw is no tracked attack. Its end belongs to the thrower all the same, not to
        // whomever the server once selected (stock's fallback in the players' turn).
        selected.targeting().gridNo() = 43; selected.targeting().lastGridNo() = 42;
        target.targeting().gridNo() = 44; target.targeting().lastGridNo() = NOWHERE;
        NoteDedicatedCoopChainStarter(target);
        CHECK(BeginJa2TacticalCombatAction(), "someone throws");
        (void)ReduceAttackBusyCount();
        CHECK(target.targeting().lastGridNo() == 44 && selected.targeting().lastGridNo() == 42 &&
            ResolveDedicatedCoopChainStarter() == nullptr, "the end of a throw belongs to the thrower, once");
        // A prone merc who has to turn raises the weapon in READY_RIFLE_PRONE, the one such
        // script in which stock never resolves the interrupt it raises. The shot replaces it
        // only when an enemy still sees the merc; left pending, it holds up both players.
        {
            struct Raised { TacticalActor* by; UINT16 pose; bool shotPaid, server, dropped; const char* what; };
            const Raised cases[] = {
                {&shooter, AIM_RIFLE_PRONE, true, true, true, "a prone shot nobody sees leaves no interrupt pending"},
                {&shooter, AIM_RIFLE_PRONE, false, true, true, "nor does a gun that jams before an enemy who still sees the merc"},
                {&selected, READY_RIFLE_PRONE, true, true, true, "nor does a prone merc the shot hit, who aims again"},
                {&selected, READY_RIFLE_STAND, true, true, false, "another merc's, standing, is left for their own script to resolve"},
                {&shooter, READY_RIFLE_CROUCH, true, true, false, "so is the shooter's, hit by their own blast and aiming again"},
                {&shooter, AIM_RIFLE_PRONE, true, false, false, "single player keeps stock's"}};
            auto& knows = target.awareness().opponentKnowledge();
            const UINT16 shooterSlot = shooter.identity().id(), selectedSlot = selected.identity().id();
            const INT8 knewShooter = knows[shooterSlot], knewSelected = knows[selectedSlot];
            // This enemy has the points and has seen enough: resolving would grant the interrupt.
            const INT16 enemyPoints = target.actionPoints().current();
            const INT16 enemyMaximum = gubMaxActionPoints[REGMALE];
            target.actionPoints().current() = 100; gubMaxActionPoints[REGMALE] = 100;
            std::uint64_t order = 30;
            for (const Raised& raised : cases)
            {
                const UINT16 slot = raised.by->identity().id();
                UINT8& noticed = target.turnState().interruptCounters()[slot];
                RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
                shooter.actionPoints().current() = selected.actionPoints().current() = 100;
                SetJa2PendingInterrupt(DISABLED_INTERRUPT);
                CHECK(BeginDedicatedCoopAttack(order, shooter), "a prone shot starts");
                knows[slot] = SEEN_CURRENTLY; noticed = 200;
                DeductPoints(raised.by, 10, 0, BEFORESHOT_INTERRUPT);
                raised.by->animationPlayback().state() = raised.pose;
                const UINT8 credit = noticed;
                CHECK(BeginJa2TacticalCombatAction(), "the shot's native action starts");
                if (raised.shotPaid)
                {
                    knows[shooterSlot] = knows[selectedSlot] = SEEN_THIS_TURN;
                    DeductPoints(&shooter, 20, 0, AFTERSHOT_INTERRUPT);
                }
                CHECK(credit > 200 && GetJa2PendingInterrupt() == BEFORESHOT_INTERRUPT &&
                    GetJa2PendingInterruptActor() == GetJa2TacticalEntityId(*raised.by),
                    "what the raised weapon raised is still pending at the end of the attack");
                gfDedicatedServer = raised.server ? TRUE : FALSE;
                (void)ReduceAttackBusyCount();
                gfDedicatedServer = TRUE;
                CHECK(GetJa2PendingInterrupt() == (raised.dropped ? DISABLED_INTERRUPT : BEFORESHOT_INTERRUPT) &&
                    CaptureJa2TacticalInterruptProjection().phase == (raised.dropped ?
                        Ja2TacticalInterruptPhase::None : Ja2TacticalInterruptPhase::Resolving), raised.what);
                CHECK(noticed == credit && GetJa2TacticalCurrentTeam() == OUR_TEAM,
                    "nobody is granted an interrupt, and what the enemy saw stays counted");
                CHECK(!DedicatedCoopAttackPending() && ReleaseDedicatedCoopAttack(order, 1, id) && !state.failure(),
                    "the attack itself ends as before");
                raised.by->animationPlayback().state() = STANDING;
                noticed = 0;
                ++order;
            }
            knows[shooterSlot] = knewShooter; knows[selectedSlot] = knewSelected;
            gubMaxActionPoints[REGMALE] = enemyMaximum; target.actionPoints().current() = enemyPoints;
            selected.actionPoints().current() = 100;
            SetJa2PendingInterrupt(DISABLED_INTERRUPT);
        }
        // A prone merc gets up to shoot another way, and an enemy who saw enough of it
        // gets the interrupt. Stock forgets the shot there (StartInterrupt); the attack
        // has to end with it, or every later order of both players waits for it.
        const AnimationSurfaceType retainedSurface = gAnimSurfaceDatabase[0];
        ETRLEObject frames[8]{}; SGPVObject video{};
        video.usNumberOfObjects = 8; video.pETRLEObject = frames;
        gAnimSurfaceDatabase[0].hVideoObject = &video;
        gAnimSurfaceDatabase[0].uiNumDirections = 8; gAnimSurfaceDatabase[0].uiNumFramesPerDir = 1;
        gAnimSurfaceDatabase[0].bStructDataType = NO_STRUCT; gAnimSurfaceDatabase[0].bProfile = -1;
        for (UINT16 animation : {UINT16(STANDING), UINT16(CROUCHING), UINT16(READY_RIFLE_CROUCH)})
        {
            gubAnimSurfaceIndex[REGMALE][animation] = 0;
            gubAnimSurfaceItemSubIndex[REGMALE][animation] = INVALID_ANIMATION;
        }
        const auto maximumPoints = gubMaxActionPoints[REGMALE];
        gubMaxActionPoints[REGMALE] = 100; // an enemy with a turn of their own can interrupt
        enum class Stopped { Rising, Raising, Waiting, Standing, Aiming };
        std::uint64_t sequence = 20;
        for (const Stopped stopped : {Stopped::Rising, Stopped::Raising, Stopped::Waiting, Stopped::Standing, Stopped::Aiming})
        {
            const bool raising = stopped == Stopped::Raising;
            ++sequence;
            RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
            shooter.actionPoints().current() = target.actionPoints().current() = 100;
            target.turnState().interruptCounters()[shooter.identity().id()] = 1000;
            SetJa2PendingInterrupt(DISABLED_INTERRUPT);
            CHECK(BeginDedicatedCoopAttack(sequence, shooter), "an attack that is interrupted halfway starts");
            shooter.animationActivity().turningToShoot() = TRUE;
            if (raising)
            {
                // Animation code 498: raising the weapon is stock's last chance to interrupt.
                shooter.animationPlayback().state() = READY_RIFLE_CROUCH; shooter.animationPlayback().code() = 0;
                const auto instruction = gusAnimInst[READY_RIFLE_CROUCH][0];
                gusAnimInst[READY_RIFLE_CROUCH][0] = 498;
                DeductPoints(&shooter, 5, 0, BEFORESHOT_INTERRUPT);
                CHECK(AdjustToNextAnimationFrame(&shooter), "the weapon-raising script runs");
                gusAnimInst[READY_RIFLE_CROUCH][0] = instruction;
            }
            else
            {
                // Getting up from prone, or a pose that has to come first (out of a cower, down to a strike).
                if (stopped == Stopped::Rising) shooter.animationActivity().turningFromProneMode() = TURNING_FROM_PRONE_ON;
                if (stopped == Stopped::Waiting || stopped == Stopped::Aiming)
                    shooter.animationIntent().pendingAnimation() = READY_RIFLE_CROUCH;
                shooter.animationPlayback().state() = stopped == Stopped::Aiming ? AIM_RIFLE_CROUCH : CROUCHING;
                DeductPoints(&shooter, 5, 0);
                giTimerCounters[TOVERHEAD] = 0;
                CHECK(ExecuteOverhead(), "the frame after getting up runs");
            }
            CHECK(target.turnState().interruptCounters()[shooter.identity().id()] == 0 &&
                GetJa2PendingInterrupt() == DISABLED_INTERRUPT, "the enemy who saw it gets the interrupt");
            if (stopped == Stopped::Standing || stopped == Stopped::Aiming)
            {
                CHECK(shooter.animationActivity().turningToShoot() && DedicatedCoopAttackPending(),
                    "a merc who only turns still fires after the interrupt, as in stock");
                DropDedicatedCoopAttack(shooter);
                CHECK(!DedicatedCoopAttackPending(), "the control ends its attack");
            }
            CHECK(!shooter.animationActivity().turningToShoot() && !DedicatedCoopAttackPending() &&
                CaptureDedicatedCoopAttackOutcome(sequence, 1, id) == Outcome::Interrupted,
                "the shot stock drops ends the attack too");
            (void)ReleaseDedicatedCoopAttack(sequence, 1, id);
            if (DedicatedCoopAttackPending()) state.reset();
            shooter.animationActivity().turningFromProneMode() = TURNING_FROM_PRONE_OFF;
            shooter.animationActivity().turningToShoot() = FALSE;
        }
        // Six tiles of a spread have had their round, and the next round is for the first
        // one again. Until then the burst script turns to no tile behind the last.
        {
            RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
            auto& fire = shooter.fireControl();
            auto& script = gusAnimInst[READY_RIFLE_CROUCH];
            const auto first = script[0], second = script[1];
            script[0] = 448; script[1] = 1;
            auto& gun = shooter.inventory()[HANDPOS][0]->data.gun;
            const auto loaded = gun.ubGunShotsLeft;
            gun.ubGunShotsLeft = 10; gun.ubGunState |= GS_CARTRIDGE_IN_CHAMBER;
            shooter.attackSelection().weaponMode() = WM_AUTOFIRE;
            fire.autofireShots() = 10; fire.burstCounter() = 7;
            const INT32 here = shooter.position().gridNo(), behind = here - 5 * WORLD_COLS;
            for (INT32& tile : fire.spreadLocations()) tile = here + 5;
            std::memcpy(&fire.previousMuzzleOffsetX()[0], &behind, sizeof(behind)); // what lies after the tiles
            for (const UINT8 next : {UINT8(6), UINT8(7)})
            {
                shooter.position().direction() = SOUTH; shooter.pathing().desiredDirection() = SOUTH;
                shooter.animationPlayback().state() = READY_RIFLE_CROUCH; shooter.animationPlayback().code() = 0;
                fire.spreadIndex() = next;
                CHECK(AdjustToNextAnimationFrame(&shooter) && fire.spreadIndex() == next, "the burst script runs");
                CHECK(shooter.position().direction() == (next == 6 ? EAST : SOUTH),
                    "the merc turns to the tile of the next round, and to nothing past the last tile");
            }
            fire.previousMuzzleOffsetX()[0] = 0.0f;
            fire.clearSpreadTargets(); fire.spreadIndex() = FALSE; fire.autofireShots() = 0; fire.burstCounter() = 0;
            shooter.attackSelection().weaponMode() = WM_NORMAL;
            shooter.position().direction() = SOUTH; shooter.pathing().desiredDirection() = SOUTH;
            gun.ubGunShotsLeft = loaded; script[0] = first; script[1] = second;
        }
        constexpr UINT16 GrenadeItem = 7;
        Item[GrenadeItem].usItemClass = IC_GRENADE; Item[GrenadeItem].ubPerPocket = 4;
        // A throw stopped while the merc still turns for it: stock took the grenade out of
        // the hand with the order. Once with an empty hand, once with more of them in it.
        for (const bool more : {false, true})
        {
            RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
            shooter.actionPoints().current() = target.actionPoints().current() = 100;
            target.turnState().interruptCounters()[shooter.identity().id()] = 1000;
            SetJa2PendingInterrupt(DISABLED_INTERRUPT);
            OBJECTTYPE grenade; CHECK(CreateItem(GrenadeItem, 100, &grenade), "a grenade exists");
            OBJECTTYPE held(shooter.inventory()[HANDPOS]);
            for (UINT32 slot = 0; slot < shooter.inventory().size(); ++slot) DeleteObj(&shooter.inventory()[slot]);
            if (more) shooter.inventory()[HANDPOS] = grenade;
            shooter.pendingItem().prepareThrow(grenade).ubActionCode = THROW_ARM_ITEM;
            shooter.animationPlayback().state() = STANDING;
            shooter.animationIntent().pendingAnimation() = THROW_ITEM;
            shooter.animationActivity().turningUntilDone() = TRUE;
            const auto facing = shooter.position().direction();
            DeductPoints(&shooter, 5, 0);
            giTimerCounters[TOVERHEAD] = 0;
            CHECK(ExecuteOverhead(), "the frame after the turn began runs");
            unsigned grenades = 0;
            for (UINT32 slot = 0; slot < shooter.inventory().size(); ++slot)
                if (shooter.inventory()[slot].exists() && shooter.inventory()[slot].usItem == GrenadeItem)
                    grenades += shooter.inventory()[slot].ubNumberOfObjects;
            CHECK(!shooter.pendingItem().hasObject() && !shooter.animationIntent().hasPendingAnimation() && grenades == (more ? 2u : 1u),
                "the interrupted merc has the grenade back");
            shooter.position().direction() = facing; shooter.pathing().desiredDirection() = facing;
            CHECK(TacticalActorOrientation::advanceTurn(shooter) && !shooter.animationActivity().turningUntilDone(),
                "and is done turning once they face that way");
            for (UINT32 slot = 0; slot < shooter.inventory().size(); ++slot) DeleteObj(&shooter.inventory()[slot]);
            shooter.inventory()[HANDPOS] = held;
            shooter.animationActivity().turningUntilDone() = FALSE;
        }
        // An enemy's hit in their interrupt can take the weapon before the first round.
        CHECK(BeginDedicatedCoopAttack(13, shooter), "a shot starts");
        OBJECTTYPE lost(shooter.inventory()[HANDPOS]);
        DeleteObj(&shooter.inventory()[HANDPOS]);
        DropDedicatedCoopAttack(shooter);
        CHECK(CaptureDedicatedCoopAttackOutcome(13, 1, id) == Outcome::Interrupted && !state.failure() &&
            ReleaseDedicatedCoopAttack(13, 1, id), "a weapon lost before the first round is an interrupted attack, not a failure");
        shooter.inventory()[HANDPOS] = lost;
        // Or the shooter's own blast takes it after the round has left.
        CHECK(BeginDedicatedCoopAttack(14, shooter), "another shot starts");
        RecordDedicatedCoopAttackAmmunitionUse(shooter, 5);
        DeleteObj(&shooter.inventory()[HANDPOS]);
        CHECK(BeginJa2TacticalCombatAction(), "its round is in the air");
        (void)ReduceAttackBusyCount();
        CHECK(CaptureDedicatedCoopAttackOutcome(14, 1, id) == Outcome::Completed && !state.failure() &&
            ReleaseDedicatedCoopAttack(14, 1, id), "a weapon lost after the round is a completed attack, not a failure");
        shooter.inventory()[HANDPOS] = lost;
        RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
        target.actionPoints().current() = -30;
        SetJa2PendingInterrupt(DISABLED_INTERRUPT);
        shooter.animationPlayback().state() = CROUCHING;
        gubMaxActionPoints[REGMALE] = maximumPoints;
        // The safety net: an attack with the attacker at rest will never come.
        CHECK(!ObserveDedicatedCoopAttackAtRest(), "without an attack nobody is watched");
        CHECK(BeginDedicatedCoopAttack(12, shooter), "an attack that never comes starts");
        shooter.animationActivity().turningToShoot() = TRUE;
        CHECK(!ObserveDedicatedCoopAttackAtRest() && ObserveDedicatedCoopAttackAtRest(),
            "an attacker who does not stir is at rest from the second look on");
        shooter.position().direction() = shooter.position().direction() == NORTH ? EAST : NORTH;
        CHECK(!ObserveDedicatedCoopAttackAtRest() && ObserveDedicatedCoopAttackAtRest(), "one who turns is still at it");
        CHECK(BeginJa2TacticalCombatAction() && !ObserveDedicatedCoopAttackAtRest() && DedicatedCoopAttackPending(),
            "nor is an attack at rest while its shot is in the air");
        CHECK(CompleteJa2TacticalCombatAction() && DedicatedCoopAttackPending() &&
            SettleDedicatedCoopStalledAttack() == id, "ending it names the attacker");
        CHECK(!DedicatedCoopAttackPending() && !state.failure() && !shooter.animationActivity().turningToShoot() &&
            CaptureDedicatedCoopAttackOutcome(12, 1, id) == Outcome::Interrupted && ReleaseDedicatedCoopAttack(12, 1, id),
            "an ended attack frees the players and leaves the merc ready for another order");
        for (TacticalActor* actor : {&selected, &shooter, &target}) actor->animationCache().reset();
        gAnimSurfaceDatabase[0] = retainedSurface;

        CHECK(BeginDedicatedCoopAttack(2, shooter), "stale-actor control starts a third native chain");
        ++shooter.identity().incarnation();
        CHECK(BeginJa2TacticalCombatAction(), "stale-actor control reaches ordinary completion");
        (void)ReduceAttackBusyCount();
        CHECK(state.failure() && CaptureDedicatedCoopAttackOutcome(2, 1, id) == Outcome::Invalid &&
            selected.targeting().lastGridNo() == 42 && !BeginDedicatedCoopAttack(3, selected),
            "reused native actor slot fails closed without fallback or a second attack");
        --shooter.identity().incarnation();
        state.reset();
        // A recruit whose own blast hurts their group leaves the team with it, mid-attack.
        for (const bool fired : {false, true})
        {
            CHECK(BeginDedicatedCoopAttack(30, shooter), "a recruit's attack starts");
            if (fired) RecordDedicatedCoopAttackAmmunitionUse(shooter, 5);
            shooter.roster().active() = FALSE;
            gusSelectedSoldier = NOBODY;
            CHECK(BeginJa2TacticalCombatAction(), "their round is out");
            (void)ReduceAttackBusyCount();
            CHECK(!state.failure() && !DedicatedCoopAttackPending() && CaptureDedicatedCoopAttackOutcome(30, 1, id) ==
                (fired ? Outcome::Completed : Outcome::Interrupted) && ReleaseDedicatedCoopAttack(30, 1, id),
                "a merc who is taken off the team ends the attack, not the server");
            shooter.roster().active() = TRUE;
            gusSelectedSoldier = SoldierID{0};
        }
        CHECK(BeginDedicatedCoopAttack(3, shooter), "fresh test context starts the stale-world control");
        NotifyJa2TacticalWorldLoaded(2);
        CHECK(BeginJa2TacticalCombatAction(), "stale-world control owns the completion callback");
        (void)ReduceAttackBusyCount();
        CHECK(state.failure() && CaptureDedicatedCoopAttackOutcome(3, 1, id) == Outcome::Invalid &&
            selected.targeting().lastGridNo() == 42, "lost native origin fails closed without UI-selection fallback");
        MemFree(gubWorldMovementCosts); gubWorldMovementCosts = nullptr; ReleaseWorldTileMap();
        std::printf("Native attack lifecycle: %s\n", failures ? "FAIL" : "PASS");
        return failures ? 1 : 0;
    }

    // Control: selected/shooter mismatch alone does not strand AFTERSHOT when
    // no opposing actor currently has enough AP to receive an interrupt.
    DeductPoints(&shooter, 32, 0, AFTERSHOT_INTERRUPT);
    CHECK(GetJa2PendingInterrupt() == AFTERSHOT_INTERRUPT, "actual shooter AP expenditure registers AFTERSHOT");
    CHECK(!ResolvePendingInterrupt(&selected, AFTERSHOT_INTERRUPT) && GetJa2PendingInterrupt() == DISABLED_INTERRUPT,
        "legacy selected actor completion alone consumes the pending type in the no-grant control");

    DeductPoints(&shooter, 32, 0, AFTERSHOT_INTERRUPT);
    const UINT8 beforeReady = GetJa2PendingInterrupt();
    const INT16 targetAp = target.actionPoints().current();
    const auto selectedCounter = selected.turnState().interruptCounters()[target.identity().id()];
    const auto shooterCounter = shooter.turnState().interruptCounters()[target.identity().id()];
    CHECK(beforeReady == AFTERSHOT_INTERRUPT, "fresh actual remote-shot cost is pending before target recovery");
    const AnimationSurfaceType retainedSurface = gAnimSurfaceDatabase[0];
    ETRLEObject frames[8]{}; SGPVObject video{};
    video.usNumberOfObjects = 8; video.pETRLEObject = frames;
    gAnimSurfaceDatabase[0].hVideoObject = &video;
    gAnimSurfaceDatabase[0].uiNumDirections = 8; gAnimSurfaceDatabase[0].uiNumFramesPerDir = 1;
    gAnimSurfaceDatabase[0].bStructDataType = NO_STRUCT; gAnimSurfaceDatabase[0].bProfile = -1;
    for (UINT16 animation : {UINT16(STANDING), UINT16(RIFLE_STAND_HIT), UINT16(READY_RIFLE_STAND), UINT16(AIM_RIFLE_STAND)})
    {
        gubAnimSurfaceIndex[REGMALE][animation] = 0;
        gubAnimSurfaceItemSubIndex[REGMALE][animation] = INVALID_ANIMATION;
    }
    target.animationActivity().readyCostWaived() = FALSE;
    bool transitioned = false;
    if (pointsOnly)
    {
        // Exact call made by READY_RIFLE_STAND's native initializer. This mode
        // isolates the interrupt accounting independently of animation assets.
        DeductPoints(&target, readyCost, 0, BEFORESHOT_INTERRUPT);
    }
    else
    {
        target.animationPlayback().state() = RIFLE_STAND_HIT;
        target.animationActivity().beginHit();
        target.animationActivity().postHitStance() = GO_TO_AIM_AFTER_HIT;
        target.animationPlayback().code() = 14;
        // Installed Ja2bin.dat hit script index14=472. This is the production
        // hit-recovery handler, which calls ordinary readyFacing; no driver
        // shortcut directly invokes the READY initializer in this mode.
        gusAnimInst[RIFLE_STAND_HIT][14] = 472;
        CHECK(BeginJa2TacticalCombatAction(), "hit animation owns one actual pending combat effect");
        CHECK(AdjustToNextAnimationFrame(&target), "actual hit script recovery handler runs");
        transitioned = target.animationPlayback().state() == READY_RIFLE_STAND;
    }
    const UINT8 afterReady = GetJa2PendingInterrupt();
    CHECK(target.actionPoints().current() == targetAp - readyCost, "off-turn native hit recovery charges its actual ready cost");
    CHECK(selected.turnState().interruptCounters()[target.identity().id()] == selectedCounter &&
        shooter.turnState().interruptCounters()[target.identity().id()] == shooterCounter,
        "off-turn recovery cannot accumulate interrupt credit for either player actor");
    CHECK(afterReady == (pointsOnly ? AFTERSHOT_INTERRUPT : DISABLED_INTERRUPT),
        "hit recovery preserves AFTERSHOT until ordinary completion consumes it");
    CHECK(pointsOnly || (transitioned && GetJa2PendingTacticalCombatActions() == 0),
        "native hit script transitions and drains the real combat action");
    CHECK(!ResolvePendingInterrupt(&shooter, AFTERSHOT_INTERRUPT), "ordinary completion finds no eligible interrupt recipient");
    CHECK(GetJa2PendingInterrupt() == DISABLED_INTERRUPT &&
        CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::None &&
        gusSelectedSoldier == SoldierID{0} && GetJa2TacticalCurrentTeam() == OUR_TEAM,
        "native completion releases the gate without manufactured clears or selection changes");
    std::printf("Native remote completion regression: mode=%s selected=%u shooter=%u target=%u before=%u after=%u final=%u readyCost=%d targetAP=%d->%d transition=%u pendingCombat=%u\n",
        pointsOnly ? "points" : "animation", unsigned(gusSelectedSoldier.i), unsigned(shooter.identity().id().i),
        unsigned(target.identity().id().i), unsigned(beforeReady), unsigned(afterReady), unsigned(GetJa2PendingInterrupt()),
        int(readyCost), int(targetAp), int(target.actionPoints().current()), transitioned ? 1u : 0u,
        unsigned(GetJa2PendingTacticalCombatActions()));

    // Positive controls cover both ordinary teams. The same current-team rule
    // applies after an interrupt grant hands control to the granted team.
    for (TacticalActor* active : {&shooter, &target})
    {
        TacticalActor& watcher = active == &shooter ? target : shooter;
        RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, active->roster().team(), 0);
        active->actionPoints().current() = 100;
        const auto before = watcher.turnState().interruptCounters()[active->identity().id()];
        SetJa2PendingInterrupt(DISABLED_INTERRUPT);
        DeductPoints(active, 10, 0, BEFORESHOT_INTERRUPT);
        CHECK(active->actionPoints().current() == 90 &&
            watcher.turnState().interruptCounters()[active->identity().id()] > before &&
            GetJa2PendingInterrupt() == BEFORESHOT_INTERRUPT,
            "either current team's genuine action still spends AP and registers interrupt credit");
        const auto retained = watcher.turnState().interruptCounters()[active->identity().id()];
        SetJa2PendingInterrupt(AFTERSHOT_INTERRUPT);
        DeductPoints(active, 5, 0, DISABLED_INTERRUPT);
        CHECK(active->actionPoints().current() == 85 &&
            watcher.turnState().interruptCounters()[active->identity().id()] == retained &&
            GetJa2PendingInterrupt() == AFTERSHOT_INTERRUPT,
            "disabled interrupt accounting preserves AP spending and the unrelated pending action");
        is_networked = true;
        DeductPoints(active, 5, 0, BEFORESHOT_INTERRUPT);
        CHECK(active->actionPoints().current() == 80 &&
            watcher.turnState().interruptCounters()[active->identity().id()] == retained &&
            GetJa2PendingInterrupt() == AFTERSHOT_INTERRUPT,
            "legacy network mode keeps IIS disabled without changing its AP cost");
        is_networked = false;
    }

    // A turn, a stance change or a reload raises an interrupt without a resolve
    // point of its own. Stock resolves it each frame for the selected merc; a
    // dedicated server has no selection and resolves it for the merc who paid.
    {
        const BOOLEAN dedicated = gfDedicatedServer;
        const SoldierID retainedSelection = gusSelectedSoldier;
        RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
        target.actionPoints().current() = -30;
        for (const SoldierID selection : {SoldierID{0}, SoldierID{NOBODY}})
        {
            gfDedicatedServer = TRUE; gusSelectedSoldier = selection;
            shooter.actionPoints().current() = 100;
            SetJa2PendingInterrupt(DISABLED_INTERRUPT);
            DeductPoints(&shooter, 10, 0);
            CHECK(GetJa2PendingInterrupt() == UNDEFINED_INTERRUPT &&
                GetJa2PendingInterruptActor() == GetJa2TacticalEntityId(shooter) &&
                ResolveJa2PendingInterruptPlayerActor() == &shooter &&
                CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::Resolving,
                "a merc's own turn or stance change raises an interrupt in their name");
            giTimerCounters[TOVERHEAD] = 0;
            CHECK(ExecuteOverhead() && GetJa2PendingInterrupt() == DISABLED_INTERRUPT &&
                CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::None,
                "the server's next frame resolves it, whoever is selected");
        }
        // Stock's own rule stays: nobody selected, nothing resolved.
        gfDedicatedServer = FALSE; gusSelectedSoldier = NOBODY;
        DeductPoints(&shooter, 10, 0);
        giTimerCounters[TOVERHEAD] = 0;
        (void)ExecuteOverhead();
        CHECK(GetJa2PendingInterrupt() == UNDEFINED_INTERRUPT, "without a selection stock leaves it pending");
        gfDedicatedServer = TRUE;
        // An enemy's is not the server's to resolve here, as in stock.
        RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, ENEMY_TEAM, 0);
        target.actionPoints().current() = 100;
        SetJa2PendingInterrupt(DISABLED_INTERRUPT);
        DeductPoints(&target, 10, 0);
        CHECK(GetJa2PendingInterrupt() == UNDEFINED_INTERRUPT && ResolveJa2PendingInterruptPlayerActor() == nullptr,
            "an enemy's own turn is never resolved for a player's merc");
        // Raised during their interrupt it ends with that interrupt.
        ClearIntList();
        AddToIntList(shooter.identity().id(), FALSE, FALSE);
        EndInterrupt(TRUE, FALSE);
        CHECK(GetJa2TacticalCurrentTeam() == OUR_TEAM && GetJa2PendingInterrupt() == DISABLED_INTERRUPT &&
            CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::None,
            "what an enemy's last step raised does not hold up the players");
        // The safety net: any kind left behind on the players' turn is settled.
        RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
        target.actionPoints().current() = -30;
        for (const UINT8 kind : {UINT8(MOVEMENT_INTERRUPT), UINT8(AFTERACTION_INTERRUPT)})
        {
            SetJa2PendingInterrupt(DISABLED_INTERRUPT);
            DeductPoints(&shooter, 5, 0, kind);
            giTimerCounters[TOVERHEAD] = 0;
            (void)ExecuteOverhead();
            CHECK(GetJa2PendingInterrupt() == kind, "an interrupt whose action never ended stays pending");
            (void)ObserveJa2PendingInterruptActorBusy();
            CHECK(!ObserveJa2PendingInterruptActorBusy(),
                "a merc who stands still is not about the action any more");
            shooter.position().direction() = shooter.position().direction() == NORTH ? EAST : NORTH;
            CHECK(ObserveJa2PendingInterruptActorBusy() && !ObserveJa2PendingInterruptActorBusy(),
                "a merc who turns is still about it");
            CHECK(!IsJa2PendingInterruptActorOut(), "a merc on their feet may still finish the action");
            const auto standing = shooter.collapseState();
            shooter.collapseState().collapse();
            CHECK(IsJa2PendingInterruptActorOut(), "a merc who collapsed in mid-step will not finish it");
            shooter.collapseState() = standing;
            SettleJa2AbandonedInterrupt();
            CHECK(GetJa2PendingInterrupt() == DISABLED_INTERRUPT &&
                CaptureJa2TacticalInterruptProjection().phase == Ja2TacticalInterruptPhase::None,
                "settling an abandoned interrupt frees the players");
        }
        // The players' turn begins. Stock's StartPlayerTeamTurn counts the turns
        // without contact and drops back to real time after two; the server does
        // that part, and clears an interrupt raised by the turn start itself.
        gTacticalStatus.Team[OUR_TEAM].bSide = 0; gTacticalStatus.Team[ENEMY_TEAM].bSide = 1;
        for (TacticalActor* actor : {&selected, &shooter, &target})
            CHECK(AddJa2ActiveTacticalActor(GetJa2TacticalEntityId(*actor)) >= 0, "actor enters the real active roster");
        const auto knows = [&](INT8 knowledge) {
            for (TacticalActor* actor : {&selected, &shooter, &target})
                for (TacticalActor* other : {&selected, &shooter, &target})
                    actor->awareness().opponentKnowledge()[other->identity().id()] = knowledge;
        };
        target.aiBehavior().alertStatus() = STATUS_RED;
        knows(SEEN_CURRENTLY);
        SetJa2PendingInterrupt(UNDEFINED_INTERRUPT);
        gTacticalStatus.bConsNumTurnsNotSeen = 1;
        // Stock locks the player's interface for an enemy's turn or interrupt and
        // the campaign clock with it. The server has no such interface in a battle.
        UnPauseGame();
        (void)UIHandleLUIBeginLock(nullptr);
        CHECK(!PauseStateLocked() && !GamePaused(), "the server takes no interface lock in turn-based combat");
        // A lock from before the battle (a conversation) is stock's.
        gfDedicatedServer = FALSE;
        (void)UIHandleLUIBeginLock(nullptr);
        gfDedicatedServer = TRUE;
        CHECK(PauseStateLocked() && GamePaused(), "stock's interface lock holds the clock");
        // EndTurn queues the lock once more on the way to the players' turn.
        guiPendingOverrideEvent = LU_BEGINUILOCK;
        BeginTeamTurn(OUR_TEAM);
        CHECK(!PauseStateLocked() && !GamePaused(), "the players' turn releases stock's interface lock and the clock");
        // A theft or a search locks the interface of the merc it makes the selected
        // one, for as long as the order takes. Nobody would release that here.
        CHECK(IsJa2TacticalTurnBasedCombat() && GetJa2TacticalCurrentTeam() == gbPlayerNum, "it is the players' own turn");
        (void)UIHandleLABeginLockOurTurn(nullptr);
        CHECK(!PauseStateLocked() && !GamePaused(), "an order on the players' own turn takes no interface lock on the server");
        CHECK(guiPendingOverrideEvent != LU_BEGINUILOCK, "the lock queued at the turn change does not come back a frame later");
        CHECK(GetJa2PendingInterrupt() == DISABLED_INTERRUPT && IsJa2TacticalCombatActive() &&
            gTacticalStatus.bConsNumTurnsNotSeen == 0,
            "a new players' turn starts without a pending interrupt, and contact keeps the battle turn-based");
        knows(NOT_HEARD_OR_SEEN);
        target.aiBehavior().alertStatus() = STATUS_RED;
        BeginTeamTurn(OUR_TEAM);
        CHECK(IsJa2TacticalCombatActive() && gTacticalStatus.bConsNumTurnsNotSeen == 1,
            "one quiet turn with an alerted enemy about is counted, and the battle goes on");
        BeginTeamTurn(OUR_TEAM);
        CHECK(!IsJa2TacticalCombatActive() && gTacticalStatus.bConsNumTurnsNotSeen == 0,
            "after two quiet turns the battle drops back to real time, as in stock");
        // A server stopped now would lose the battle: only a players' turn can be
        // saved. The stop starts stock's combat once no attack is under way. Nobody
        // has to be seen for it, and patrols need not stop first.
        const TacticalActor before[] = {selected, shooter, target};
        LEVELNODE land[3]{}; // whoever is placed on a tile takes its light
        LEVELNODE* landBefore[3]{};
        {
            std::size_t index = 0;
            for (TacticalActor* actor : {&selected, &shooter, &target})
            {
                auto& head = GetMapElement(actor->position().gridNo()).pLandHead;
                landBefore[index] = head; head = &land[index++];
                actor->animationPlayback().state() = STANDING;
                actor->animationActivity().reset();
                actor->animationIntent().clearPendingAnimations();
                actor->pathing().desiredDirection() = actor->position().direction();
                actor->movement().reservedGrid() = NOWHERE;
            }
        }
        SetJa2TacticalWorldSector(9, 1, 0);
        CHECK(CaptureJa2TacticalCheckpointReadiness().actors.busyActors == 0, "nobody is busy before the patrol");
        target.pathing().pathSize() = 4; target.pathing().pathIndex() = 1;
        target.aiPlanning().action() = AI_ACTION_SEEK_OPPONENT; target.aiPlanning().actionInProgress() = TRUE;
        const auto realTime = CaptureJa2TacticalCheckpointReadiness();
        CHECK(EvaluateJa2TacticalBattleCheckpoint(realTime) == Ja2TacticalBattleCheckpointReason::NotTurnBasedCombat &&
            realTime.actors.busyActors != 0, "a battle in real time is not savable, with an enemy on patrol");
        CHECK(Ja2TacticalCombatMayStartForSave(realTime), "the enemy's patrol does not hold the players' turn up");
        CHECK(BeginJa2TacticalCombatAction(), "an attack is under way");
        CHECK(!Ja2TacticalCombatMayStartForSave(CaptureJa2TacticalCheckpointReadiness()), "an attack ends first");
        CompleteJa2TacticalCombatAction();
        const INT8 health = target.vitals().health();
        target.vitals().health() = 10;
        EnterCombatMode(gbPlayerNum);
        CHECK(NumCapableEnemyInSector() == 0 && !IsJa2TacticalCombatActive(), "without an enemy who can fight stock starts no combat");
        target.vitals().health() = health;
        EnterCombatMode(gbPlayerNum);
        CHECK(IsJa2TacticalCombatActive() && IsJa2TacticalTurnBased() && GetJa2TacticalCurrentTeam() == OUR_TEAM &&
            GetJa2PendingInterrupt() == DISABLED_INTERRUPT && !PauseStateLocked() && guiPendingOverrideEvent == I_DO_NOTHING,
            "stock's start of combat gives the players the turn, with no lock or interrupt left");
        CHECK(target.pathing().pathSize() == 0 && target.aiPlanning().action() == AI_ACTION_NONE &&
            !target.aiPlanning().actionInProgress(), "and halts the patrol, with the enemy's move");
        CHECK(EvaluateJa2TacticalBattleCheckpoint(CaptureJa2TacticalCheckpointReadiness()) == Ja2TacticalBattleCheckpointReason::None,
            "the players' turn that begins can be saved at once");
        {
            std::size_t index = 0;
            for (TacticalActor* actor : {&selected, &shooter, &target})
            {
                (void)TacticalActorWorldPlacement::removeFromGrid(*actor);
                *actor = before[index];
                GetMapElement(actor->position().gridNo()).pLandHead = landBefore[index++];
            }
        }
        RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
        gfDedicatedServer = dedicated; gusSelectedSoldier = retainedSelection;
        SetJa2PendingInterrupt(DISABLED_INTERRUPT);
    }

    for (TacticalActor* actor : {&selected, &shooter, &target}) actor->animationCache().reset();
    gAnimSurfaceDatabase[0] = retainedSurface;
    MemFree(gubWorldMovementCosts); gubWorldMovementCosts = nullptr; ReleaseWorldTileMap();
    std::printf("Native remote completion regression: %s\n", failures ? "FAIL" : "PASS");
    return failures ? 1 : 0;
}
