#include "DedicatedCoopSurrender.h"
#include "DedicatedCoopNativePrompt.h"
#include "Animation Control.h"
#include "DedicatedServerOptions.h"
#include "GameContext.h"
#include "TacticalActor.h"
#include "TacticalActorRouteExecution.h"
#include "SoldierRepository.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "Civ Quotes.h"
#include "CampaignClockAdapter.h"
#include "Campaign Types.h"
#include "Creature Spreading.h"
#include "Overhead.h"
#include "Game Clock.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "Strategic Movement.h"
#include "StrategicGroupHost.h"
#include "ai.h"
#include "connect.h"
#include "interface Dialogue.h"
#include "ScreenMessageObserver.h"
#include "Font.h"
#include "Font Control.h"
#include "MemMan.h"
#include "message.h"
#include "PreBattle Interface.h"
#include "Simulation Command Legacy.h"
#include "TacticalActorPendingActionTypes.h"
#include "strategic.h"
#include "strategicmap.h"
#include "sgp.h"
#include "random.h"
#include "screenids.h"
#include <Engine/Core/SimulationRandom.h>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <string>
#include <vector>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{ std::fprintf(stderr, "%s\n", message ? message : ""); std::exit(1); }
void MapScreenDefaultOkBoxCallback(UINT8 bExitValue);
void MineSpottedMessageBoxCallBack(UINT8 ubExitValue);
void DialogueMessageBoxCallBack(UINT8 ubExitValue);
extern UINT16 gusDialogueMessageBoxType;
extern BOOLEAN gfInMsgBox;
extern HVOBJECT FontObjs[MAX_FONTS];
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)

struct HistoryLine { UINT16 color; UINT8 priority; std::wstring text; };
std::vector<HistoryLine> told;
void KeepHistoryLine(UINT16 color, UINT8 priority, const CHAR16* text) { told.push_back({color, priority, text}); }

template<std::size_t N> void SetProfileName(CHAR16 (&name)[N], const CHAR16* text)
{
	std::size_t i = 0;
	for (; text[i] && i + 1 < N; ++i) name[i] = text[i];
	name[i] = 0;
}

// Stock's real message history, which wraps the lines, with an observer that keeps them.
class MessageHistory final
{
public:
	bool start()
	{
		CHECK(InstallGameSimulationRandom(20260929) == GameSimulationRandomInstallError::None, "native RNG installed");
		auto& game = GetGameContext();
		CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(),
			"native message fixture starts");
		CHECK(InitializeMemoryManager(), "native memory starts");
		if (failures) return false;
		auto* table = CreateEnglishTransTable();
		if (!table || !InitializeFontManager(8, table)) return false;
		glyphs_.resize(table->usNumberOfSymbols);
		MemFree(table);
		for (auto& glyph : glyphs_) { glyph.usWidth = 6; glyph.usHeight = 10; }
		font_.usNumberOfObjects = static_cast<UINT16>(glyphs_.size());
		font_.pETRLEObject = glyphs_.data();
		FontObjs[0] = &font_; TINYFONT1 = 0; FONT10ARIAL = 0;
		SetScreenMessageObserver(&KeepHistoryLine);
		return true;
	}
	void stop()
	{
		SetScreenMessageObserver(nullptr);
		ClearTacticalMessageQueue();
		FreeGlobalMessageList();
		FontObjs[0] = nullptr;
		ShutdownFontManager();
	}
private:
	std::vector<ETRLEObject> glyphs_;
	SGPVObject font_{};
};

// Creatures attack a town the players hold while nobody has the sector open: whoever is there beats them
// off, the players read who did, and nothing of stock's battle is left to stop the clock or to put
// creatures into the next sector.
int TestCreatureAttack()
{
	MessageHistory history;
	if (!history.start()) return 1;
	DedicatedServerOptions options; options.enabled = true; options.mode = DedicatedServerMode::Coop;
	InstallDedicatedServerOptions(options);
	auto& repository = GetJa2SoldierRepository(); repository.initializeSlots(); ResetJa2TacticalActorRosters();
	RestoreJa2CampaignClock(3 * 86400, 3 * 86400);
	gTacticalStatus.fEnemyInSector = FALSE;
	auto& sector = SectorInfo[SEC_D13];
	StrategicMap[CALCULATE_STRATEGIC_INDEX(13, 4)].fEnemyControlled = FALSE;

	auto& merc = *repository.resolve(0);
	merc.identity().id() = SoldierID{0}; merc.identity().incarnation() = 101; merc.identity().profile() = 21;
	merc.roster().active() = TRUE; merc.roster().team() = OUR_TEAM;
	merc.deployment().setSector(13, 4, 0); merc.deployment().groupId() = 20;
	merc.vitals().health() = merc.vitals().maximumHealth() = 100;
	CHECK(AdoptJa2TacticalEntity(merc), "native merc adopted");
	GROUP squad{}; PLAYERGROUP member{};
	squad.ubGroupID = 20; squad.usGroupTeam = OUR_TEAM; squad.ubGroupSize = 1; squad.ubTransportationMask = FOOT;
	squad.ubSectorX = 13; squad.ubSectorY = 4; squad.pPlayerList = &member;
	member.actor = GetJa2TacticalEntityId(merc);
	CHECK(gpGroupList == nullptr, "isolated native strategic groups"); gpGroupList = &squad;
	CHECK(AdoptJa2StrategicGroup(squad), "native squad adopted");
	if (failures) return 1;

	const auto attack = [&sector](const CHAR16* text)
	{
		told.clear(); sector.ubDayOfLastCreatureAttack = 0;
		UnLockPauseState(); UnPauseGame();
		CreatureAttackTown(SEC_D13, TRUE);
		CHECK(told.size() == 1 && told[0].text.rfind(L"Creatures attacked ", 0) == 0 && told[0].priority == MSG_INTERFACE &&
			told[0].text.size() > std::wcslen(text) && told[0].text.compare(told[0].text.size() - std::wcslen(text), std::wstring::npos, text) == 0,
			"both players read once who beat the creatures off");
		CHECK(!GamePaused() && !PauseStateLocked() && !gfPreBattleInterfaceActive && !gfAutomaticallyStartAutoResolve,
			"the clock is free and no battle waits");
		CHECK(gubCreatureBattleCode == CREATURE_BATTLE_CODE_NONE && !gubNumCreaturesAttackingTown && !gubSectorIDOfCreatureAttack,
			"no creatures are left for the next sector that loads");
		CHECK(sector.ubDayOfLastCreatureAttack == GetWorldDay(), "stock's day of the attack is kept");
	};
	attack(L". Your mercs beat them off.");
	sector.ubNumberOfCivsAtLevel[REGULAR_MILITIA] = 5;
	attack(L". Your mercs beat them off.");
	squad.ubSectorX = 9; squad.ubSectorY = 1;
	attack(L". The militia beat them off.");
	CHECK(sector.ubNumberOfCivsAtLevel[REGULAR_MILITIA] == 5, "the militia lose nobody");

	gpGroupList = nullptr;
	ReleaseJa2TacticalEntity(merc);
	history.stop();
	std::puts(failures ? "native co-op creature attack: FAIL" : "native co-op creature attack: PASS");
	return failures ? 1 : 0;
}

// The co-op server's answers to what an NPC asks, and the line both players read.
int TestNativePrompts()
{
	MessageHistory history;
	if (!history.start()) return 1;

	auto& repository = GetJa2SoldierRepository(); repository.initializeSlots(); ResetJa2TacticalActorRosters();
	auto& npc = *repository.resolve(263);
	npc.identity().id() = SoldierID{263}; npc.identity().incarnation() = 72;
	npc.identity().profile() = DARYL; npc.identity().bodyType() = REGMALE;
	npc.roster().active() = npc.roster().inSector() = TRUE; npc.roster().team() = CIV_TEAM;
	npc.vitals().health() = npc.vitals().maximumHealth() = 100;
	npc.position().gridNo() = 120; npc.position().direction() = SOUTH;
	CHECK(AdoptJa2TacticalEntity(npc) && SetDialogueDestinationSoldier(GetJa2TacticalEntityId(npc)),
		"the NPC who asks is the native conversation partner");
	if (failures) return 1;
	SetProfileName(gMercProfiles[DARYL].zNickname, L"Daryl");
	SetProfileName(gMercProfiles[DARREN].zNickname, L"Darren");
	SetProfileName(gMercProfiles[SERGEANT].zNickname, L"Sergeant");
	SetProfileName(gMercProfiles[SERGEANT].zName, L"Sergeant Krott");

	const auto answerTo = [](MSGBOX_CALLBACK callback, UINT32 flags, const CHAR16* text)
	{ told.clear(); return AnswerDedicatedCoopNativePrompt(callback, flags, text); };
	const auto ask = [&answerTo](UINT16 type, const CHAR16* text)
	{ gusDialogueMessageBoxType = type; return answerTo(&DialogueMessageBoxCallBack, MSG_BOX_FLAG_YESNO, text); };
	const auto toldOnce = [](const CHAR16* text)
	{
		return told.size() == 1 && told[0].text == text && told[0].color == FONT_MCOLOR_LTYELLOW &&
			told[0].priority == MSG_INTERFACE;
	};

	CHECK(ask(NPC_ACTION_TRIGGER_MARRY_DARYL_PROMPT, L"Agree to marry Daryl?") == MSG_BOX_RETURN_NO &&
		toldOnce(L"Not possible in co-op yet, so the server said no to Daryl: \"Agree to marry Daryl?\""),
		"Daryl's proposal is declined and both players read it once");
	// What the players answer: the box stays open with the clock stopped, and the
	// answer is the value stock's own button gives it.
	npc.identity().profile() = SERGEANT;
	const UINT16 asked[] = {
		NPC_ACTION_ASK_ABOUT_ESCORTING_EPC, NPC_ACTION_ASK_ABOUT_PAYING_RPC,
		NPC_ACTION_ASK_ABOUT_PAYING_RPC_WITH_DAILY_SALARY, NPC_ACTION_REDUCE_CONRAD_SALARY_CONDITIONS,
		NPC_ACTION_BUY_LEATHER_KEVLAR_VEST, NPC_ACTION_MEDICAL_REQUESTOR, NPC_ACTION_MEDICAL_REQUESTOR_2,
		NPC_ACTION_KROTT_REQUESTOR};
	using Answer = DedicatedCoopNpcAnswerResult;
	std::uint32_t last = 0;
	for (const UINT16 type : asked)
	{
		const bool yes = (last & 1) == 0, paused = (last & 2) != 0;
		if (paused) PauseGame(); else UnPauseGame();
		gMsgBox.bHandled = 0;
		gfInMsgBox = TRUE;
		CHECK(!DedicatedCoopNpcQuestionPending() && ask(type, L"Spare Sergeant?") == 0 && told.empty() &&
			!DedicatedCoopNativePromptFailure(), "the box waits for the players and nothing is said for them");
		const auto* const question = DedicatedCoopNpcQuestion();
		CHECK(DedicatedCoopNpcQuestionPending() && question && question->question == last + 1 && question->npcProfile == SERGEANT &&
			question->npc == GetJa2TacticalEntityId(npc) && question->quoteLength == 15 && question->quote[0] == u'S' &&
			question->quote[14] == u'?' && CoopSession::ValidCoopConversation(*question),
			"both players get stock's own words and who asks");
		if (!question) return 1;
		last = question->question;
		CHECK(GamePaused() && !HoldDedicatedCoopNpcQuestionPause(), "the clock stands still");
		UnPauseGame();
		CHECK(HoldDedicatedCoopNpcQuestionPause() && GamePaused(), "also when the frame gave the pause up");
		CHECK(AnswerDedicatedCoopNpcQuestion(last + 1, yes) == Answer::StaleQuestion && gMsgBox.bHandled == 0 &&
			DedicatedCoopNpcQuestionPending(), "an answer to another question changes nothing");
		CHECK(AnswerDedicatedCoopNpcQuestion(last, yes) == Answer::Applied &&
			gMsgBox.bHandled == (yes ? MSG_BOX_RETURN_YES : MSG_BOX_RETURN_NO) && !DedicatedCoopNpcQuestionPending() && !GamePaused(),
			"an answer is the click, and the clock runs again");
		gMsgBox.bHandled = 0;
		CHECK(AnswerDedicatedCoopNpcQuestion(last, yes) == Answer::NotPending && gMsgBox.bHandled == 0, "the second player's comes too late");
	}
	PauseGame();
	CHECK(ask(NPC_ACTION_MEDICAL_REQUESTOR, L"Pay $400?") == 0 && !HoldDedicatedCoopNpcQuestionPause() &&
		AnswerDedicatedCoopNpcQuestion(++last, false) == Answer::Applied && GamePaused(), "a clock that stood still before stays so");
	UnPauseGame();
	CHECK(ask(NPC_ACTION_MEDICAL_REQUESTOR, std::wstring(400, L'x').c_str()) == 0 && DedicatedCoopNpcQuestion() &&
		DedicatedCoopNpcQuestion()->quoteLength == CoopSession::CoopConversationQuoteUnits, "a very long question is cut");
	gfInMsgBox = FALSE;
	CHECK(AnswerDedicatedCoopNpcQuestion(++last, true) == Answer::BoxGone && !DedicatedCoopNpcQuestionPending() && !GamePaused(),
		"a box that is gone holds nobody up");
	npc.identity().profile() = DARREN;
	const UINT16 declined[] = {
		NPC_ACTION_DARREN_REQUESTOR, NPC_ACTION_FIGHT_AGAIN_REQUESTOR, NPC_ACTION_BUY_VEHICLE_REQUESTOR,
		NPC_ACTION_WALDO_REPAIR_REQUESTOR, JA25_NPC_ACTION_WALDO_REPAIR_REQUESTOR};
	for (const UINT16 type : declined)
		CHECK(ask(type, L"You want to fight?") == MSG_BOX_RETURN_NO &&
			toldOnce(L"Not possible in co-op yet, so the server said no to Darren: \"You want to fight?\""),
			"every declined request names the person and what they asked, once");
	SetDialogueDestinationSoldier(TacticalEntityId{});
	CHECK(ask(NPC_ACTION_DARREN_REQUESTOR, L"You want to fight?") == MSG_BOX_RETURN_NO &&
		toldOnce(L"Not possible in co-op yet, so the server said no: \"You want to fight?\""),
		"a request from somebody unknown still gives the line");
	CHECK(ask(NPC_ACTION_ASK_ABOUT_PAYING_RPC, L"Hire somebody?") == MSG_BOX_RETURN_NO && !DedicatedCoopNpcQuestionPending(),
		"and nobody can be asked for them");

	CHECK(answerTo(nullptr, MSG_BOX_FLAG_OK, L"137 militia have disbanded, 100% sure.") == MSG_BOX_RETURN_OK &&
		toldOnce(L"137 militia have disbanded, 100% sure.") &&
		answerTo(&MapScreenDefaultOkBoxCallback, MSG_BOX_FLAG_OK, L"A notice.") == MSG_BOX_RETURN_OK && toldOnce(L"A notice."),
		"both players read a notice in its own words, once");
	CHECK(answerTo(nullptr, MSG_BOX_FLAG_OK, nullptr) == MSG_BOX_RETURN_OK && told.empty() &&
		answerTo(nullptr, MSG_BOX_FLAG_OK, L"") == MSG_BOX_RETURN_OK && told.empty(), "an empty notice gives no line");
	CHECK(answerTo(&MineSpottedMessageBoxCallBack, MSG_BOX_FLAG_YESNO, L"Place a blue flag?") == MSG_BOX_RETURN_YES &&
		told.empty(), "a box answered yes gives no line");
	CHECK(!DedicatedCoopNativePromptFailure(), "every box so far had an answer");

	gusDialogueMessageBoxType = NPC_ACTION_PROMPT_PLAYER_TO_LIE;
	CHECK(answerTo(&DialogueMessageBoxCallBack, MSG_BOX_FLAG_YESNOLIE, L"Yes, no or lie?") == MSG_BOX_RETURN_NO &&
		toldOnce(L"Not possible in co-op yet, so the server said no: \"Yes, no or lie?\""), "the queen's prisoner says no and does not lie");

	// Boxes nobody has thought of: the answer that agrees to nothing, and a line.
	const MSGBOX_CALLBACK unknown = [](UINT8) {};
	const auto saidNo = L"Not possible in co-op yet, so the server said no: \"Sell it?\"";
	for (const UINT32 flags : {UINT32(MSG_BOX_FLAG_YESNO), UINT32(MSG_BOX_FLAG_YESNOCONTRACT), UINT32(MSG_BOX_FLAG_YESNOLIE),
		UINT32(MSG_BOX_FLAG_INPUTBOX), UINT32(MSG_BOX_FLAG_GENERIC_TWO_BUTTONS), UINT32(MSG_BOX_FLAG_GENERICCONTRACT)})
		CHECK(answerTo(unknown, flags, L"Sell it?") == MSG_BOX_RETURN_NO && toldOnce(saidNo), "an unknown question is declined in words");
	for (const UINT32 flags : {UINT32(MSG_BOX_FLAG_FOUR_NUMBERED_BUTTONS), UINT32(MSG_BOX_FLAG_GENERIC_FOUR_BUTTONS),
		UINT32(MSG_BOX_FLAG_GENERIC_EIGHT_BUTTONS), UINT32(MSG_BOX_FLAG_GENERIC_SIXTEEN_BUTTONS)})
		CHECK(answerTo(unknown, flags, L"Which one?") == 99 &&
			toldOnce(L"Not possible in co-op yet, so the server chose nothing: \"Which one?\""), "a menu is left as with Escape");
	CHECK(answerTo(unknown, MSG_BOX_FLAG_OK, L"Bloodcats!") == MSG_BOX_RETURN_OK && toldOnce(L"Bloodcats!") &&
		answerTo(unknown, MSG_BOX_FLAG_CONTINUESTOP, L"You meet somebody.") == MSG_BOX_RETURN_OK && toldOnce(L"You meet somebody.") &&
		answerTo(unknown, MSG_BOX_FLAG_OKCONTRACT, L"A notice.") == MSG_BOX_RETURN_OK && toldOnce(L"A notice."),
		"what only tells something is read and closed");
	CHECK(answerTo(unknown, MSG_BOX_FLAG_OKSKIP, L"Meanwhile...") == MSG_BOX_RETURN_NO, "a scene nobody can watch is skipped");
	CHECK(answerTo(unknown, MSG_BOX_FLAG_OK | MSG_BOX_FLAG_DROPDOWN_1, L"What about the 3 prisoners?") == MSG_BOX_RETURN_OK && told.empty(),
		"a list keeps its first entry and stock says the rest");
	CHECK(!DedicatedCoopNativePromptFailure(), "none of them stops the server");

	// A box whose answer only opens it again: named, and only when the clock stands still.
	RestoreJa2CampaignClock(3 * 86400, 3 * 86400);
	for (unsigned times = 0; times < 150; ++times)
	{
		RestoreJa2CampaignClock(3 * 86400 + times, 3 * 86400);
		(void)answerTo(unknown, MSG_BOX_FLAG_YESNO, L"Again?");
	}
	CHECK(!DedicatedCoopNativePromptFailure(), "often in a campaign is no loop");
	unsigned answered = 0;
	while (answered < 200 && answerTo(unknown, MSG_BOX_FLAG_YESNO, L"Once more?") == MSG_BOX_RETURN_NO) ++answered;
	const char* const failure = DedicatedCoopNativePromptFailure();
	CHECK(answered >= 99 && answered <= 100 && failure && std::strstr(failure, "keeps coming back") && std::strstr(failure, "Once more?"),
		"a box that never goes away stops the server by name");

	// Screens nobody could leave on a server; single player opens them as ever.
	InstallDedicatedServerOptions(DedicatedServerOptions{});
	told.clear();
	CHECK(!RefuseDedicatedCoopScreen(SHOPKEEPER_SCREEN) && !RefuseDedicatedCoopScreen(SEX_SCREEN) && told.empty(),
		"single player opens every screen");
	DedicatedServerOptions coop; coop.enabled = true; coop.mode = DedicatedServerMode::Coop;
	InstallDedicatedServerOptions(coop);
	CHECK(RefuseDedicatedCoopScreen(SHOPKEEPER_SCREEN) && toldOnce(L"Trading is not possible in co-op yet."),
		"a dealer's shop stays closed and both players read why");
	const UINT32 before = GetWorldTotalSeconds();
	CHECK(RefuseDedicatedCoopScreen(SEX_SCREEN) && GetWorldTotalSeconds() >= before + 5 * 60 && GetWorldTotalSeconds() < before + 25 * 60,
		"the scene is skipped and its time passes");
	const UINT32 after = GetWorldTotalSeconds();
	CHECK(RefuseDedicatedCoopScreen(MINIGAME_SCREEN) && RefuseDedicatedCoopScreen(OPTIONS_SCREEN) &&
		RefuseDedicatedCoopScreen(SAVE_LOAD_SCREEN) && !RefuseDedicatedCoopScreen(GAME_SCREEN) &&
		!RefuseDedicatedCoopScreen(MAP_SCREEN) && !RefuseDedicatedCoopScreen(MSG_BOX_SCREEN) && GetWorldTotalSeconds() == after,
		"the campaign's own screens open as before");

	// A merc sent to talk arrives while somebody else's talk is on: that one goes
	// on, and the players read why this one does not begin.
	NotifyJa2TacticalWorldLoaded(43);
	is_networked = false;
	auto& merc = *repository.resolve(0);
	merc.identity().id() = SoldierID{0}; merc.identity().incarnation() = 101; merc.identity().profile() = 21;
	merc.identity().bodyType() = REGMALE;
	merc.roster().active() = merc.roster().inSector() = TRUE; merc.roster().team() = OUR_TEAM;
	merc.vitals().health() = merc.vitals().maximumHealth() = 100;
	merc.position().gridNo() = 121; merc.position().direction() = SOUTH;
	SetProfileName(merc.identity().name(), L"Barry");
	CHECK(AdoptJa2TacticalEntity(merc), "native merc adopted");
	merc.position().direction() = NUM_WORLD_DIRECTIONS; // no pose to settle into: there are no pictures here
	const auto arrives = [&]
	{
		merc.pendingAction().action() = MERC_TALK;
		merc.pendingAction().primaryData() = npc.identity().id().i;
		merc.runtime().pendingAction.targetIncarnation = npc.identity().incarnation();
		told.clear();
		return TryCompletePendingConversationCommand(merc) && merc.pendingAction().action() == NO_PENDING_ACTION;
	};
	gfInTalkPanel = TRUE;
	CHECK(arrives() && gfInTalkPanel && !DedicatedCoopConversationStarting() &&
		toldOnce(L"Barry does not talk now: another talk is still going on."), "an open talk goes on, and both players read why this one waits");
	gfInTalkPanel = FALSE;

	ReleaseJa2TacticalEntity(merc);
	ReleaseJa2TacticalEntity(npc);
	history.stop();
	std::puts(failures ? "native co-op prompts: FAIL" : "native co-op prompts: PASS");
	return failures ? 1 : 0;
}
}

int main(int argc, char** argv)
{
	if (argc == 2 && std::strcmp(argv[1], "--native-prompts") == 0) return TestNativePrompts();
	if (argc == 2 && std::strcmp(argv[1], "--creatures") == 0) return TestCreatureAttack();
	const bool stale = argc == 2 && std::strcmp(argv[1], "--stale") == 0;
	if (argc > 2 || (argc == 2 && !stale)) return 2;
	CHECK(InstallGameSimulationRandom(20260926) == GameSimulationRandomInstallError::None, "native quote RNG installed");
	using Result = DedicatedCoopSurrenderResult;
	using Reply = DedicatedCoopSurrenderReply;
	DedicatedServerOptions options; options.enabled = true; options.mode = DedicatedServerMode::Coop;
	InstallDedicatedServerOptions(options);
	auto& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(),
		"native surrender fixture starts");
	if (failures) return 1;
	auto& repository = GetJa2SoldierRepository(); repository.initializeSlots(); ResetJa2TacticalActorRosters();
	NotifyJa2TacticalWorldLoaded(41);
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, ENEMY_TEAM, 0);
	gbPlayerNum = OUR_TEAM; is_networked = is_client = is_server = false;
	auto& speaker = *repository.resolve(263);
	speaker.identity().id() = SoldierID{263}; speaker.identity().incarnation() = 72;
	speaker.identity().profile() = NO_PROFILE; speaker.identity().bodyType() = REGMALE;
	speaker.dialogue().clearCivilianQuote();
	speaker.roster().active() = speaker.roster().inSector() = TRUE; speaker.roster().team() = ENEMY_TEAM;
	speaker.vitals().health() = speaker.vitals().maximumHealth() = 100;
	speaker.position().gridNo() = 120; speaker.position().direction() = SOUTH;
	// Native ActionDone still executes, but this stationary fixture has no route
	// or renderer/animation assets to stop. No callback is substituted.
	(void)TacticalActorRouteExecution::setOutOfActionPoints(speaker, true, false);
	speaker.aiPlanning().action() = AI_ACTION_OFFER_SURRENDER;
	speaker.aiPlanning().actionInProgress() = TRUE;
	CHECK(AdoptJa2TacticalEntity(speaker), "exact native enemy speaker adopted");
	DedicatedCoopSurrenderState state, other;
	CHECK(!DeferDedicatedCoopSurrender(speaker) && !DedicatedCoopSurrenderPending(), "unbound host retains normal presentation");
	CHECK(BindDedicatedCoopSurrenderState(state) && BindDedicatedCoopSurrenderState(state) &&
		!BindDedicatedCoopSurrenderState(other), "only one runtime may own the native continuation");
	options.enabled = false; InstallDedicatedServerOptions(options);
	CHECK(!DeferDedicatedCoopSurrender(speaker) && !state.pending(), "single-player retains the native dialog");
	options.enabled = true; options.mode = DedicatedServerMode::Pvp; InstallDedicatedServerOptions(options);
	CHECK(!DeferDedicatedCoopSurrender(speaker) && !state.pending(), "dedicated PvP retains its legacy path");
	options.mode = DedicatedServerMode::Coop; InstallDedicatedServerOptions(options);
	is_networked = true;
	CHECK(!DeferDedicatedCoopSurrender(speaker) && !state.pending(), "legacy networking cannot enter the continuation");
	is_networked = false;
	SimulationRandom expectedQuoteRandom(20260926);
	CHECK(expectedQuoteRandom.restoreCheckpoint(GetGameSimulationRandomSource()->checkpoint()) == SimulationRandomCheckpointError::None,
		"native quote starts from the observed campaign RNG checkpoint");
	(void)expectedQuoteRandom.next(3);
	StartCivQuote(&speaker);
	CHECK(GetGameSimulationRandomSource()->checkpoint() == expectedQuoteRandom.checkpoint(),
		"deferring presentation preserves the real native surrender quote RNG draw");
	CHECK(state.pending() && !state.failure() && DedicatedCoopSurrenderPending() && GamePaused(),
		"native offer reaches an explicit held decision without a quote renderer or local message box");
	if (!state.pending()) return 1;
	CHECK(!HoldDedicatedCoopSurrenderPause() && GamePaused(), "a held pause needs nothing taken back");
	UnPauseGame();
	CHECK(!GamePaused() && HoldDedicatedCoopSurrenderPause() && GamePaused() && !HoldDedicatedCoopSurrenderPause(),
		"a pause given up under the unanswered offer is taken back once");
	const auto offer = *state.pending();
	CHECK(offer.worldGeneration == 41 && offer.speaker == (TacticalEntityId{263, 72}) && offer.turnSerial,
		"offer retains its exact world, turn and native actor incarnation");
	const auto heldRandom = GetGameSimulationRandomSource()->checkpoint();
	StartCivQuote(&speaker);
	CHECK(GetGameSimulationRandomSource()->checkpoint() == heldRandom, "duplicate offer cannot reroll a quote");
	CHECK(state.pending()->id == offer.id && speaker.aiPlanning().action() == AI_ACTION_OFFER_SURRENDER &&
		!(gTacticalStatus.fEnemyFlags & ENEMY_OFFERED_SURRENDER), "duplicate native presentation neither answers nor allocates a new offer");
	CHECK(ReplyToDedicatedCoopSurrender(offer.id + 1, Reply::ContinueFighting) == Result::StaleOffer && state.pending(),
		"wrong offer cannot consume the native action");
	CHECK(ReplyToDedicatedCoopSurrender(offer.id, static_cast<Reply>(99)) == Result::NativeContextChanged && state.pending(),
		"an invalid answer cannot become an implicit refusal");
	if (stale)
	{
		NotifyJa2TacticalWorldLoaded(42);
		RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, ENEMY_TEAM, 0);
		CHECK(ReplyToDedicatedCoopSurrender(offer.id, Reply::ContinueFighting) == Result::NativeContextChanged && state.pending(),
			"an old-world answer cannot complete a same-slot speaker");
		CHECK(DeferDedicatedCoopSurrender(speaker) && state.failure() && DedicatedCoopSurrenderPending(),
			"overlapping world context latches failure instead of replacing the offer");
		CHECK(ReplyToDedicatedCoopSurrender(offer.id, Reply::ContinueFighting) == Result::Failed,
			"failed continuation cannot retry native effects");
	}
	else
	{
		CHECK(ReplyToDedicatedCoopSurrender(offer.id, Reply::ContinueFighting) == Result::Applied && !state.pending() &&
			!DedicatedCoopSurrenderPending() && (gTacticalStatus.fEnemyFlags & ENEMY_OFFERED_SURRENDER) &&
			speaker.aiPlanning().action() == AI_ACTION_NONE && speaker.aiPlanning().lastAction() == AI_ACTION_OFFER_SURRENDER &&
			!speaker.aiPlanning().actionInProgress(), "explicit refusal executes native ActionDone once for the exact speaker");
		UnPauseGame();
		CHECK(!HoldDedicatedCoopSurrenderPause() && !GamePaused(), "an answered offer holds no pause");
		PauseGame();
		CHECK(ReplyToDedicatedCoopSurrender(offer.id, Reply::Surrender) == Result::NotPending,
			"late conflicting answer cannot reverse the consumed decision");
		state.reset(); gTacticalStatus.fEnemyFlags &= ~ENEMY_OFFERED_SURRENDER;
		speaker.aiPlanning().action() = AI_ACTION_OFFER_SURRENDER;
		StartCivQuote(&speaker);
		CHECK(state.pending() && state.pending()->id > offer.id, "runtime teardown never reuses an offer ID");
	}
	UnbindDedicatedCoopSurrenderState(other);
	CHECK(DedicatedCoopSurrenderPending(), "foreign teardown cannot release the runtime's decision");
	UnbindDedicatedCoopSurrenderState(state);
	CHECK(!DedicatedCoopSurrenderPending(), "owner teardown removes the continuation without choosing a reply");
	if (failures) return 1;
	std::puts("native co-op surrender continuation tests passed");
	return 0;
}
