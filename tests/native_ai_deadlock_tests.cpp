// Exercise the real AI watchdog and native actor handoff without game assets.
#include "types.h"
#include "GameContext.h"
#include "SoldierRepository.h"
#include "TacticalActor.h"
#include "TacticalActorStateFlags.h"
#include "Soldier Profile Constants.h"
#include "Animation Control.h"
#include "Animation Data.h"
#include "TacticalActorAnimationState.h"
#include "TacticalActorPendingActionTypes.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "TeamTurns.h"
#include "Overhead.h"
#include "ai.h"
#include "AIList.h"
#include "GameSettings.h"
#include "DedicatedServerOptions.h"
#include "Handle Items.h"
#include "Font.h"
#include "Font Control.h"
#include "MemMan.h"
#include "message.h"
#include "environment.h"
#include "strategicmap.h"
#include "strategic.h"
#include "Campaign Types.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <initializer_list>
#include <vector>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{ std::fprintf(stderr, "%s\n", message ? message : ""); std::exit(1); }
extern time_t gtTimeSinceMercAIStart;
extern BOOLEAN gfUIInDeadlock;
extern UINT32 guiChanceToDoLightningBetweenTurns;
extern BOOLEAN LightningEndOfTurn(UINT8 ubTeam); // environment.cpp
extern HVOBJECT FontObjs[MAX_FONTS];

int main(int argc, char** argv)
{
    const bool interactive = argc == 2 && std::strcmp(argv[1], "--interactive") == 0;
    if (argc > 2 || (argc == 2 && !interactive)) return 2;
    gfDedicatedServer = !interactive;
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    int failures = 0;
    const auto check = [&](bool condition, const char* message)
    { if (!condition) { ++failures; std::printf("FAIL: %s\n", message); } };
    auto& game = GetGameContext();
    check(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(),
        "native runtime starts");
    check(InitializeMemoryManager(), "native memory starts");
    auto* table = CreateEnglishTransTable();
    if (!table || !InitializeFontManager(8, table)) return 1;
    std::vector<ETRLEObject> glyphs(table->usNumberOfSymbols);
    MemFree(table);
    for (auto& glyph : glyphs) { glyph.usWidth = 6; glyph.usHeight = 10; }
    SGPVObject font{};
    font.usNumberOfObjects = static_cast<UINT16>(glyphs.size());
    font.pETRLEObject = glyphs.data();
    // Timeout diagnostics still go through real native message formatting.
    FontObjs[0] = &font;
    TINYFONT1 = 0;
    FONT10ARIAL = 0;

    auto& repository = GetJa2SoldierRepository();
    repository.initializeSlots();
    ResetJa2TacticalActorRosters();
    auto& stuck = *repository.resolve(10);
    auto& next = *repository.resolve(11);
    for (auto* actor : {&stuck, &next})
    {
        actor->identity().id() = SoldierID{actor == &stuck ? 10 : 11};
        actor->identity().incarnation() = 1;
        actor->identity().profile() = NO_PROFILE;
        actor->identity().bodyType() = REGMALE;
        actor->roster().active() = actor->roster().inSector() = TRUE;
        actor->roster().team() = ENEMY_TEAM;
        actor->roster().side() = 1;
        actor->vitals().health() = actor->vitals().maximumHealth() = 80;
        actor->vitals().breath() = 100;
        actor->awareness().visibility() = -1;
        actor->aiBehavior().alertStatus() = STATUS_RED;
        actor->aiBehavior().newSituation() = NOT_NEW_SITUATION;
        actor->turnState().moved() = FALSE;
        check(AdoptJa2TacticalEntity(*actor), "actor has a real native identity");
        check(AddJa2ActiveTacticalActor(GetJa2TacticalEntityId(*actor)) >= 0, "actor joins native roster");
    }
    for (auto& team : gTacticalStatus.Team)
    { team.bFirstID = SoldierID{1}; team.bLastID = SoldierID{0}; }
    gTacticalStatus.Team[ENEMY_TEAM].bFirstID = SoldierID{10};
    gTacticalStatus.Team[ENEMY_TEAM].bLastID = SoldierID{11};
    gTacticalStatus.Team[LAST_TEAM].bLastID = SoldierID{11};
    RestoreJa2TacticalTurnState(TURNBASED | INCOMBAT, ENEMY_TEAM, 1);
    stuck.status().flags() = SOLDIER_UNDERAICONTROL;
    stuck.aiPlanning().action() = AI_ACTION_MOVE_TO_CLIMB;
    stuck.aiPlanning().actionInProgress() = TRUE;
    stuck.movement().setOutOfActionPoints(true);
    ClearAIList();
    check(InsertIntoAIList(next.identity().id(), STATUS_RED), "next actor queues for native handoff");
    if (failures) return 1;

    gGameExternalOptions.gubDeadLockDelay = 30;
    gtTimeSinceMercAIStart = std::time(nullptr);
    HandleSoldierAI(&stuck);
    check(!gfUIInDeadlock && !stuck.turnState().moved() &&
        (stuck.status().flags() & SOLDIER_UNDERAICONTROL) && GetJa2PendingTacticalCombatActions() == 1,
        "unexpired watchdog preserves the active turn and pending work");
    if (!interactive)
    {
        // Someone who still turns or pays is not stuck, up to four times the limit.
        const auto start = std::time(nullptr) - 20;
        gtTimeSinceMercAIStart = start;
        HandleSoldierAI(&stuck);
        check(gtTimeSinceMercAIStart == start, "the watchdog starts with the turn");
        HandleSoldierAI(&stuck);
        check(gtTimeSinceMercAIStart == start, "someone whom nothing moves gets no more time");
        stuck.actionPoints().current() -= 4;
        HandleSoldierAI(&stuck);
        check(gtTimeSinceMercAIStart > start && !stuck.turnState().moved(), "paying for an action starts the watchdog again");
    }
    {
        // A theft: stock never told the AI that it was over.
        const INT32 pendingAttacks = GetJa2PendingTacticalCombatActions();
        RestoreJa2TacticalTurnState(TURNBASED | INCOMBAT, ENEMY_TEAM, 0);
        gtTimeSinceMercAIStart = std::time(nullptr);
        const auto look = [&](UINT16 state, UINT8 pending, UINT16 next)
        {
            stuck.aiPlanning().action() = AI_ACTION_STEAL_MOVE;
            stuck.aiPlanning().actionInProgress() = TRUE;
            stuck.animationPlayback().state() = state;
            stuck.pendingAction().action() = pending;
            stuck.animationIntent().pendingAnimation() = next;
            HandleSoldierAI(&stuck);
            return stuck.aiPlanning().action() == AI_ACTION_STEAL_MOVE;
        };
        check(look(RUNNING, MERC_STEAL, NO_PENDING_ANIMATION), "a thief still on the way goes on");
        check(look(STANDING, MERC_STEAL, RUNNING), "a thief about to run goes on");
        check(look(STEAL_ITEM, NO_PENDING_ACTION, NO_PENDING_ANIMATION) &&
            look(STEAL_ITEM_CROUCHED, NO_PENDING_ACTION, NO_PENDING_ANIMATION), "a thief who reaches out goes on");
        check(!look(CROUCHING, NO_PENDING_ACTION, NO_PENDING_ANIMATION) &&
            stuck.aiPlanning().lastAction() == AI_ACTION_STEAL_MOVE && !stuck.aiPlanning().actionInProgress() &&
            !stuck.turnState().moved() && (stuck.status().flags() & SOLDIER_UNDERAICONTROL),
            "a thief who is done goes on with their turn");
        check(!look(STANDING, MERC_STEAL, NO_PENDING_ANIMATION) && stuck.pendingAction().action() == NO_PENDING_ACTION,
            "a thief who was stopped on the way gives it up");
        stuck.aiPlanning().action() = AI_ACTION_MOVE_TO_CLIMB;
        stuck.aiPlanning().actionInProgress() = TRUE;
        stuck.animationPlayback().state() = 0;
        stuck.movement().setOutOfActionPoints(true);
        RestoreJa2TacticalTurnState(TURNBASED | INCOMBAT, ENEMY_TEAM, pendingAttacks);
    }
    const auto recoveryStartedAt = std::time(nullptr);
    gtTimeSinceMercAIStart = recoveryStartedAt - 29;
    HandleSoldierAI(&stuck);
    check(!stuck.turnState().moved(), "the limit has not been reached yet");
    // A turn of more than four times the limit ends, whatever they still do.
    stuck.actionPoints().current() -= 4;
    gGameExternalOptions.gubDeadLockDelay = 7;
    HandleSoldierAI(&stuck);
    bool expectUiHold = false;
#ifdef JA2TESTVERSION
    expectUiHold = interactive;
#endif
    if (expectUiHold)
    {
        check(gfUIInDeadlock && !stuck.turnState().moved() &&
            (stuck.status().flags() & SOLDIER_UNDERAICONTROL) &&
            !(next.status().flags() & SOLDIER_UNDERAICONTROL) &&
            GetJa2PendingTacticalCombatActions() == 1 &&
            stuck.aiPlanning().action() == AI_ACTION_MOVE_TO_CLIMB,
            "interactive Debug preserves its local deadlock inspection state");
    }
    else
    {
        check(!gfUIInDeadlock && stuck.turnState().moved() &&
            !(stuck.status().flags() & SOLDIER_UNDERAICONTROL),
            "dedicated timeout releases the stuck actor without waiting for UI");
        check(stuck.aiPlanning().action() == AI_ACTION_NONE &&
            stuck.aiPlanning().lastAction() == AI_ACTION_MOVE_TO_CLIMB &&
            !stuck.aiPlanning().actionInProgress() && GetJa2PendingTacticalCombatActions() == 0,
            "normal native recovery cancels the stuck action and clears pending work");
        check((next.status().flags() & SOLDIER_UNDERAICONTROL) && !next.turnState().moved() &&
            GetJa2TacticalCurrentTeam() == ENEMY_TEAM && gtTimeSinceMercAIStart >= recoveryStartedAt,
            "normal native handoff starts the next enemy and resets its watchdog");

        // A theft that cannot begin ends the turn at once: nothing would end it later.
        stuck.turnState().moved() = FALSE;
        check(InsertIntoAIList(stuck.identity().id(), STATUS_RED), "the first enemy queues again");
        next.aiPlanning().action() = AI_ACTION_STEAL_MOVE;
        next.aiPlanning().actionData() = NOWHERE;
        check(!ExecuteAction(&next) && next.turnState().moved() && !(next.status().flags() & SOLDIER_UNDERAICONTROL) &&
            next.aiPlanning().action() == AI_ACTION_NONE && (stuck.status().flags() & SOLDIER_UNDERAICONTROL),
            "a theft from nobody hands the turn to the next enemy");

        // Civilians see a creature as an enemy and may win an interrupt against it, but the AI has no use for one who
        // cowers out of sight. Whoever was interrupted goes on then: nobody else would end it.
        auto& civilian = *repository.resolve(12);
        civilian.identity().id() = SoldierID{12};
        civilian.identity().incarnation() = 1;
        civilian.identity().profile() = NO_PROFILE;
        civilian.identity().bodyType() = FATCIV;
        civilian.roster().active() = civilian.roster().inSector() = TRUE;
        civilian.roster().team() = CIV_TEAM;
        civilian.roster().side() = 0;
        civilian.roster().civilianGroup() = NON_CIV_GROUP;
        civilian.vitals().health() = civilian.vitals().maximumHealth() = 80;
        civilian.vitals().breath() = 100;
        civilian.awareness().visibility() = -1;
        civilian.aiBehavior().neutral() = TRUE;
        civilian.aiBehavior().alertStatus() = STATUS_BLACK;
        civilian.status().flags() = SOLDIER_COWERING;
        check(AdoptJa2TacticalEntity(civilian) && AddJa2ActiveTacticalActor(GetJa2TacticalEntityId(civilian)) >= 0,
            "a civilian joins the native roster");
        gTacticalStatus.Team[CIV_TEAM].bFirstID = gTacticalStatus.Team[CIV_TEAM].bLastID = SoldierID{12};
        gTacticalStatus.Team[LAST_TEAM].bLastID = SoldierID{12};
        stuck.status().flags() &= ~SOLDIER_UNDERAICONTROL;
        stuck.turnState().moved() = next.turnState().moved() = FALSE;
        stuck.actionPoints().current() = next.actionPoints().current() = 20;
        ClearAIList();
        ClearIntList();
        AddToIntList(stuck.identity().id(), FALSE, TRUE);
        AddToIntList(civilian.identity().id(), TRUE, TRUE);
        DoneAddingToIntList(&stuck, TRUE, 1);
        check(!INTERRUPT_QUEUED && GetJa2TacticalCurrentTeam() == ENEMY_TEAM &&
            (stuck.status().flags() & SOLDIER_UNDERAICONTROL) && !stuck.turnState().moved(),
            "an interrupt that nobody uses is over, and the interrupted goes on");
        ReleaseJa2TacticalEntity(civilian);
    }
    {
        // A gift that a shot interrupts: the walk is gone, both stayed engaged, and the AI does nothing for them.
        const DedicatedServerOptions before = GetDedicatedServerOptions();
        DedicatedServerOptions coop = before;
        coop.enabled = true; coop.mode = DedicatedServerMode::Coop;
        const auto engaged = [&] { return (stuck.status().flags() & SOLDIER_ENGAGEDINACTION) != 0 && (next.status().flags() & SOLDIER_ENGAGEDINACTION) != 0; };
        stuck.status().flags() |= SOLDIER_ENGAGEDINACTION;
        next.status().flags() |= SOLDIER_ENGAGEDINACTION;
        stuck.animationPlayback().state() = next.animationPlayback().state() = STANDING;
        stuck.animationIntent().clearPendingAnimation();
        next.animationIntent().clearPendingAnimation();
        next.pendingAction().clearAction();
        InstallDedicatedServerOptions(coop);
        stuck.pendingAction().begin(MERC_GIVEITEM);
        check(!EndInterruptedDedicatedCoopGifts() && engaged(), "a gift on its way goes on");
        stuck.pendingAction().clearAction();
        stuck.animationPlayback().state() = GIVE_ITEM;
        check(!EndInterruptedDedicatedCoopGifts() && engaged(), "a gift being handed over goes on");
        stuck.animationPlayback().state() = STANDING;
        coop.enabled = false; InstallDedicatedServerOptions(coop);
        check(!EndInterruptedDedicatedCoopGifts() && engaged(), "single player keeps stock's rule");
        coop.enabled = true; InstallDedicatedServerOptions(coop);
        check(EndInterruptedDedicatedCoopGifts() && !(stuck.status().flags() & SOLDIER_ENGAGEDINACTION) &&
            !(next.status().flags() & SOLDIER_ENGAGEDINACTION), "a gift cut short lets both of them act again");
        check(!EndInterruptedDedicatedCoopGifts(), "and that is done once");
        // Somebody of the script gives to another of the script (Fatima the letter to Miguel).
        const auto turn = CaptureJa2TacticalTurn();
        RestoreJa2TacticalTurnState(0, turn.currentTeam, turn.pendingCombatActions);
        OBJECTTYPE gift;
        gift.initialize();
        gift.usItem = 1; gift.ubNumberOfObjects = 1; gift.objectStack.resize(1); gift[0]->data.objectStatus = 100;
        stuck.identity().profile() = 101;
        stuck.position().gridNo() = 1000;
        stuck.inventory()[HANDPOS] = gift;
        stuck.pendingItem().copyObject(gift);
        stuck.pendingAction().quaternaryData() = 11;
        stuck.status().flags() |= SOLDIER_ENGAGEDINACTION;
        check(EndInterruptedDedicatedCoopGifts() && !stuck.pendingItem().hasObject() && stuck.inventory()[HANDPOS].exists(),
            "a gift between two of the script stays with the giver, so the scene can start again");
        // Whoever was to get something may be throwing by now.
        stuck.pendingItem().copyObject(gift);
        stuck.pendingItem().setThrowParameters(THROW_PARAMS{});
        stuck.status().flags() |= SOLDIER_ENGAGEDINACTION;
        check(EndInterruptedDedicatedCoopGifts() && stuck.pendingItem().readyToThrow(), "a throw is not taken back");
        stuck.pendingItem().reset();
        stuck.inventory()[HANDPOS].initialize();
        stuck.identity().profile() = NO_PROFILE;
        RestoreJa2TacticalTurnState(turn.turnBased || turn.inCombat ? (TURNBASED | INCOMBAT) : 0, turn.currentTeam, turn.pendingCombatActions);
        InstallDedicatedServerOptions(before);
    }
    {
        // Lightning between two turns begins the next one when it ends. Below ground
        // nothing would ever end it, whatever storm rages above.
        guiChanceToDoLightningBetweenTurns = 100;
        SectorInfo[SECTOR(9, 1)].usWeather = WEATHER_FORECAST_THUNDERSHOWERS;
        SetJa2TacticalWorldSector(9, 1, 1);
        check(LightningEndOfTurn(ENEMY_TEAM) == TRUE, "a turn in a mine goes on at once under a storm");
        SetJa2TacticalWorldSector(9, 1, 0);
        gfBasement = TRUE;
        check(LightningEndOfTurn(ENEMY_TEAM) == TRUE, "so it does in a cellar on the surface map");
        gfBasement = FALSE; gfCaves = TRUE;
        check(LightningEndOfTurn(ENEMY_TEAM) == TRUE, "and in a cave");
        gfCaves = FALSE;
        check(LightningEndOfTurn(ENEMY_TEAM) == FALSE, "in the open the turn waits for the lightning");
        SectorInfo[SECTOR(9, 1)].usWeather = WEATHER_FORECAST_NORMAL;
        check(LightningEndOfTurn(ENEMY_TEAM) == TRUE, "without a storm there is none");
    }
    check(stuck.vitals().health() == 80 && next.vitals().health() == 80,
        "watchdog recovery does not damage either actor");
    ClearAIList();
    ResetJa2TacticalActorRosters();
    ReleaseJa2TacticalEntity(stuck);
    ReleaseJa2TacticalEntity(next);
    ClearTacticalMessageQueue();
    FreeGlobalMessageList();
    FontObjs[0] = nullptr;
    ShutdownFontManager();
    std::printf("Native %s AI watchdog: %s\n", interactive ? "interactive" : "dedicated", failures ? "FAIL" : "PASS");
    return failures ? 1 : 0;
}
