#include "DedicatedCoopBattleNotice.h"
#include "DedicatedServerOptions.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "Game Clock.h"
#include "Overhead.h"
#include "Dialogue Control.h"
#include "Map Screen Interface.h"
#include "Soldier Profile.h"
#include "Strategic Mines.h"
#include "gameloop.h"
#include "screenids.h"
#include "strategicmap.h"
#include "strategic.h"
#include "SoldierRepository.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "connect.h"
#include "sgp.h"
#include "native_message_lines.h"
#include "random.h"
#include <Engine/Core/SimulationRandom.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{ std::fprintf(stderr, "%s\n", message ? message : ""); std::exit(1); }
extern void DeathTimerCallback();
extern void CaptureTimerCallback();
extern BOOLEAN gfSurrendered;
extern BOOLEAN guiTacticalLeaveScreen;
extern UINT32 guiTacticalLeaveScreenID;
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)

// A head miner's warning over a loaded sector: his words, and no trip to the map.
int TestHeadMinerWarning()
{
	CHECK(InstallGameSimulationRandom(20260928) == GameSimulationRandomInstallError::None, "native RNG installed");
	auto& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(),
		"native head miner fixture starts");
	if (failures) return 1;
	GetJa2SoldierRepository().initializeSlots(); ResetJa2TacticalActorRosters();
	gbPlayerNum = OUR_TEAM; is_networked = is_client = is_server = false;
	static constexpr INT16 warning = 17;
	HEAD_MINER_TYPE miner{}; miner.usProfileId = FRED; miner.ubExternalFaceIndex = 0;
	gHeadMinerData.assign(1, miner);
	uiExternalStaticNPCFaces.assign(1, 0);

	struct Said { bool toMap; UINT32 items; DialogueQueueSummary first; };
	const auto warn = [](bool coop, bool loaded, UINT32 screenId)
	{
		DedicatedServerOptions options; options.enabled = coop; options.mode = DedicatedServerMode::Coop;
		InstallDedicatedServerOptions(options);
		SetJa2TacticalWorldSector(9, 1, 0);
		if (loaded) NotifyJa2TacticalWorldLoaded(41); else NotifyJa2TacticalWorldUnloaded();
		EmptyDialogueQueue();
		guiTacticalLeaveScreen = FALSE;
		[[maybe_unused]] auto screen = OverrideCurrentScreen(screenId);
		HandleMinerEvent(0, 13, 4, warning, TRUE);
		Said said{};
		said.toMap = guiTacticalLeaveScreen && guiTacticalLeaveScreenID == MAP_SCREEN;
		if (SummarizeDialogueQueue(&said.first)) said.items = said.first.items;
		EmptyDialogueQueue();
		guiTacticalLeaveScreen = FALSE;
		return said;
	};
	// Stock's map form: the flashing sector goes on, his words, and off again.
	const auto mapForm = [](const Said& said)
	{ return said.items == 3 && said.first.specialFlags == DIALOGUE_SPECIAL_EVENT_MINESECTOREVENT; };

	const Said coopSector = warn(true, true, GAME_SCREEN);
	CHECK(!coopSector.toMap && coopSector.items == 1 && !coopSector.first.specialFlags &&
		coopSector.first.quote == warning && coopSector.first.character == FRED,
		"co-op in a sector stays there and queues his words alone");
	const Said coopCampaign = warn(true, false, MAP_SCREEN);
	CHECK(!coopCampaign.toMap && mapForm(coopCampaign), "co-op on the campaign map speaks there as before");
	const Said coopWorldless = warn(true, false, GAME_SCREEN);
	CHECK(coopWorldless.toMap && mapForm(coopWorldless), "co-op without a sector still goes to the map");
	const Said singlePlayer = warn(false, true, GAME_SCREEN);
	CHECK(singlePlayer.toMap && mapForm(singlePlayer), "single player keeps stock's switch to the map");
	NotifyJa2TacticalWorldUnloaded();
	std::puts(failures ? "native head miner warning: FAIL" : "native head miner warning: PASS");
	return failures ? 1 : 0;
}

// The militia lose a sector while the server is on the map. Whether stock hands it over before the battle's
// notice or after it, the players get one notice that says both.
int TestMilitiaLoseSector()
{
	using Kind = DedicatedCoopBattleNoticeKind;
	using Result = DedicatedCoopBattleNoticeResult;
	DedicatedServerOptions options; options.enabled = true; options.mode = DedicatedServerMode::Coop;
	InstallDedicatedServerOptions(options);
	is_networked = is_client = is_server = false;
	NotifyJa2TacticalWorldUnloaded();
	const TacticalWorldSession::Sector sector{8, 9, 0};
	for (const bool lossFirst : {false, true})
	{
		DedicatedCoopBattleNoticeState state;
		CHECK(BindDedicatedCoopBattleNoticeState(state), "the notice state is bound");
		std::uint64_t first = 0;
		const auto lose = [&] { CHECK(DeferDedicatedCoopWorldlessSectorLoss(8, 9, 0), "the loss becomes a notice"); };
		const auto fight = [&] { CHECK(PublishDedicatedCoopMilitiaBattleNotice(8, 9, Kind::MilitiaDefeated, 24, 6), "the battle becomes a notice"); };
		if (lossFirst) lose(); else fight();
		if (state.pending()) first = state.pending()->id;
		if (lossFirst) fight(); else lose();
		const auto* const notice = state.pending();
		CHECK(notice && !state.failure() && first && notice->id > first && notice->kind == Kind::MilitiaDefeated &&
			notice->sector == sector && notice->sectorControlLost && notice->militiaLost == 24 && notice->enemiesKilled == 6,
			"one notice tells of the battle and of the lost sector");
		CHECK(AcknowledgeDedicatedCoopBattleNotice(first) == Result::StaleNotice && notice &&
			AcknowledgeDedicatedCoopBattleNotice(notice->id) == Result::Applied && !state.pending() && !state.failure(),
			"only the whole notice is acknowledged, once");
		UnbindDedicatedCoopBattleNoticeState(state);
	}
	const auto overlaps = [](std::uint8_t y, Kind kind)
	{
		DedicatedCoopBattleNoticeState state;
		return BindDedicatedCoopBattleNoticeState(state) && DeferDedicatedCoopWorldlessSectorLoss(8, 9, 0) &&
			!PublishDedicatedCoopMilitiaBattleNotice(8, y, kind, 24, 6) && state.failure();
	};
	CHECK(overlaps(8, Kind::MilitiaDefeated), "a battle elsewhere is no part of the loss");
	CHECK(overlaps(9, Kind::MilitiaHeld), "a sector that was held was not lost");
	std::puts(failures ? "native militia notice: FAIL" : "native militia notice: PASS");
	return failures ? 1 : 0;
}
}

int main(int argc, char** argv)
{
	if (argc == 2 && std::strcmp(argv[1], "--head-miner") == 0) return TestHeadMinerWarning();
	if (argc == 2 && std::strcmp(argv[1], "--militia") == 0) return TestMilitiaLoseSector();
	const bool stale = argc == 2 && std::strcmp(argv[1], "--stale") == 0;
	const bool staleAfter = argc == 2 && std::strcmp(argv[1], "--stale-after-ack") == 0;
	const bool capture = argc == 2 && std::strcmp(argv[1], "--capture") == 0;
	const bool lateLoss = argc == 2 && std::strcmp(argv[1], "--late-sector-loss") == 0;
	const bool creatures = argc == 2 && std::strcmp(argv[1], "--creatures") == 0;
	if (argc > 2 || (argc == 2 && !stale && !staleAfter && !capture && !creatures && !lateLoss)) return 2;
	using Kind = DedicatedCoopBattleNoticeKind;
	using Result = DedicatedCoopBattleNoticeResult;
	CHECK(InstallGameSimulationRandom(20260927) == GameSimulationRandomInstallError::None, "native RNG installed");
	DedicatedServerOptions options; options.enabled = true; options.mode = DedicatedServerMode::Coop;
	InstallDedicatedServerOptions(options);
	auto& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(),
		"native battle notice fixture starts");
	if (failures) return 1;
	GetJa2SoldierRepository().initializeSlots(); ResetJa2TacticalActorRosters();
	SetJa2TacticalWorldSector(9, 1, 0); NotifyJa2TacticalWorldLoaded(41);
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED, OUR_TEAM, 0);
	gbPlayerNum = OUR_TEAM; is_networked = is_client = is_server = false;
	gTacticalStatus.fLastBattleWon = FALSE;
	ResetTacticalTeamPopulations();
	DedicatedCoopBattleNoticeState state, other;
	CHECK(!DeferDedicatedCoopBattleNotice(Kind::Defeated) && !DedicatedCoopBattleNoticePending(),
		"unbound runtime preserves ordinary native presentation");
	CHECK(BindDedicatedCoopBattleNoticeState(state) && BindDedicatedCoopBattleNoticeState(state) &&
		!BindDedicatedCoopBattleNoticeState(other), "one runtime owns the native battle continuation");
	options.enabled = false; InstallDedicatedServerOptions(options);
	CHECK(!DeferDedicatedCoopBattleNotice(Kind::Defeated) && !state.pending(), "single player retains its local dialog");
	options.enabled = true; options.mode = DedicatedServerMode::Pvp; InstallDedicatedServerOptions(options);
	CHECK(!DeferDedicatedCoopBattleNotice(Kind::Defeated) && !state.pending(), "dedicated PvP retains its local dialog");
	options.mode = DedicatedServerMode::Coop; InstallDedicatedServerOptions(options);
	is_networked = true;
	CHECK(!DeferDedicatedCoopBattleNotice(Kind::Defeated) && !state.pending(), "legacy networking cannot enter the native hold");
	is_networked = false;
	if (creatures) CHECK(SetTacticalTeamPopulation(CREATURE_TEAM, 1, TRUE), "native creature population set");
	CHECK(!DeferDedicatedCoopBattleSectorLoss(9, 1, 0), "unrelated strategic loss cannot create a tactical outcome");
	if (capture)
	{
		// The enemy took three and a fourth still stands there, with the way out closed. Stock's box closes
		// over them and the fight goes on; a notice would unload the battle under them.
		NativeMessageLines lines;
		CHECK(lines.start(), "stock's lines can be written");
		if (failures) return 1;
		auto& left = *GetJa2SoldierRepository().resolve(0);
		left.identity().id() = SoldierID{0};
		left.roster().active() = left.roster().inSector() = TRUE;
		left.roster().team() = OUR_TEAM;
		left.vitals().health() = left.vitals().maximumHealth() = 80;
		gTacticalStatus.Team[OUR_TEAM].bFirstID = gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{0};
		for (const bool fighting : {true, false})
		{
			RestoreJa2TacticalTurnState(fighting ? ACTIVE | TURNBASED | INCOMBAT : ACTIVE | TURNBASED, OUR_TEAM, 0);
			UnPauseGame();
			lines.said().clear();
			gfSurrendered = TRUE;
			CaptureTimerCallback();
			CHECK(!state.pending() && !state.failure() && !GamePaused() && !gfSurrendered,
				"with somebody left the fight goes on, and no notice waits for an answer");
			CHECK(lines.said().size() == 1 && !lines.said()[0].empty(), "the players read stock's words once");
		}
		left.roster().active() = left.roster().inSector() = FALSE;
	}
	const auto randomBefore = GetGameSimulationRandomSource()->checkpoint();
	if (capture) { gfSurrendered = TRUE; CaptureTimerCallback(); }
	else DeathTimerCallback();
	CHECK(state.pending() && !state.failure() && DedicatedCoopBattleNoticePending() && GamePaused(),
		"real native timer publishes a held notice without opening the dedicated message box");
	if (!state.pending()) return 1;
	// The rest of the timer's frame runs on: a merc's line that ends un-pauses
	// the game, as in the Meduna palace. The runtime takes the pause back.
	CHECK(!HoldDedicatedCoopBattleNoticePause() && GamePaused(), "a held pause needs nothing taken back");
	UnPauseGame();
	CHECK(!GamePaused() && HoldDedicatedCoopBattleNoticePause() && GamePaused() && !HoldDedicatedCoopBattleNoticePause(),
		"a pause given up under the unanswered notice is taken back once");
	auto notice = *state.pending();
	CHECK(notice.worldGeneration == 41 && notice.turnSerial && notice.sector == (TacticalWorldSession::Sector{9, 1, 0}) &&
		notice.kind == (capture ? Kind::Surrendered : creatures ? Kind::DefeatedByCreatures : Kind::Defeated),
		"notice retains exact native outcome, sector, world and turn");
	CHECK(GetGameSimulationRandomSource()->checkpoint() == randomBefore && IsJa2TacticalWorldLoaded(),
		"publishing the notice neither rerolls gameplay nor unloads the world");
	CHECK(DeferDedicatedCoopBattleNotice(notice.kind) && state.pending()->id == notice.id && !state.failure(),
		"duplicate native publication preserves the held identity");
	CHECK(AcknowledgeDedicatedCoopBattleNotice(notice.id + 1) == Result::StaleNotice && state.pending(),
		"foreign acknowledgement cannot consume a notice");
	if (capture)
	{
		CHECK(!gfSurrendered, "native capture timer clears its original surrender flag");
		CHECK(DeferDedicatedCoopBattleNotice(Kind::Defeated) && !state.failure() && state.pending() &&
			state.pending()->id == notice.id && state.pending()->kind == Kind::Surrendered,
			"those who lay there and died as the others gave up are part of the same end");
		state.reset();
		CaptureTimerCallback();
		CHECK(state.pending() && state.pending()->kind == Kind::Captured && state.pending()->id > notice.id,
			"unconscious capture stays distinct and teardown cannot reuse an identity");
		if (!state.pending()) return 1;
		notice = *state.pending();
	}
	CHECK(!DeferDedicatedCoopBattleSectorLoss(8, 1, 0) && !DeferDedicatedCoopBattleSectorLoss(9, 1, 1),
		"unrelated sector and underground notifications are not swallowed by a held outcome");
	StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 1)].fEnemyControlled = TRUE;
	const auto initialId = notice.id;
	CHECK(DeferDedicatedCoopBattleSectorLoss(9, 1, 0) && state.pending()->sectorControlLost &&
		state.pending()->id > initialId && state.pending()->kind == notice.kind && !state.failure(),
		"committed contested town loss is included without replacing the native capture or defeat outcome");
	notice = *state.pending();
	CHECK(DeferDedicatedCoopBattleSectorLoss(9, 1, 0) && state.pending()->id == notice.id &&
		AcknowledgeDedicatedCoopBattleNotice(initialId) == Result::StaleNotice,
		"duplicate sector loss is stable and the original acknowledgement cannot skip new information");
	CHECK(!CheckAndHandleUnloadingOfCurrentWorld() && IsJa2TacticalWorldLoaded() && state.pending(),
		"ordinary native unload cannot bypass the unacknowledged shared notice in the same frame");
	CHECK(CompleteDedicatedCoopBattleNotice(notice.id) == Result::NotPending && state.pending() && !state.acknowledged(),
		"native continuation cannot run without an explicit acknowledgement");
	if (stale)
	{
		NotifyJa2TacticalWorldLoaded(42);
		CHECK(AcknowledgeDedicatedCoopBattleNotice(notice.id) == Result::NativeContextChanged && state.pending(),
			"old acknowledgement cannot unload a replacement world");
		CHECK(DeferDedicatedCoopBattleNotice(notice.kind) && state.failure() && state.pending()->id == notice.id,
			"overlapping world fails closed without replacing the original notice");
	}
	else
	{
		CHECK(AcknowledgeDedicatedCoopBattleNotice(notice.id) == Result::Applied && state.pending() && state.acknowledged() &&
			IsJa2TacticalWorldLoaded() && DedicatedCoopBattleNoticePending(),
			"acknowledgement keeps the native world held until receipt delivery and a later committed boundary");
		UnPauseGame();
		CHECK(!HoldDedicatedCoopBattleNoticePause() && !GamePaused(), "an answered notice holds no pause");
		PauseGame();
		CHECK(!CheckAndHandleUnloadingOfCurrentWorld() && IsJa2TacticalWorldLoaded(),
			"ordinary native unload cannot bypass receipt delivery after acknowledgement");
		CHECK(AcknowledgeDedicatedCoopBattleNotice(notice.id) == Result::NotPending && state.acknowledged(),
			"duplicate acknowledgement cannot restart or complete native unloading");
		CHECK(CompleteDedicatedCoopBattleNotice(notice.id + 1) == Result::StaleNotice && state.pending(),
			"foreign completion cannot consume the acknowledged native context");
		if (lateLoss)
		{
			CHECK(DeferDedicatedCoopBattleSectorLoss(9, 1, 0) && state.failure() &&
				CompleteDedicatedCoopBattleNotice(notice.id) == Result::Failed && IsJa2TacticalWorldLoaded(),
				"a native sector notification after acknowledgement cannot change or silently complete the notice");
		}
		else if (staleAfter)
		{
			NotifyJa2TacticalWorldLoaded(42);
			CHECK(CompleteDedicatedCoopBattleNotice(notice.id) == Result::Failed && state.failure() && IsJa2TacticalWorldLoaded(),
				"context is revalidated after acknowledgement so a replacement world cannot be unloaded");
		}
		else
		{
			// Invoke the actual unload, with its ordinary starting-sector guard. No
			// callback, sector writer or unload result is replaced by a fixture hook.
			gTacticalStatus.fDidGameJustStart = TRUE;
			gGameExternalOptions.ubDefaultArrivalSectorX = 9;
			gGameExternalOptions.ubDefaultArrivalSectorY = 1;
			CHECK(CompleteDedicatedCoopBattleNotice(notice.id) == Result::Failed && !state.pending() &&
				state.failure() && IsJa2TacticalWorldLoaded(),
				"native unload refusal consumes the notice and latches failure without pretending to return to campaign");
		}
	}
	CHECK(AcknowledgeDedicatedCoopBattleNotice(notice.id) == Result::Failed && DedicatedCoopBattleNoticePending(),
		"failed or partially attempted continuation cannot be replayed");
	UnbindDedicatedCoopBattleNoticeState(other);
	CHECK(DedicatedCoopBattleNoticePending(), "foreign teardown cannot release the hold");
	UnbindDedicatedCoopBattleNoticeState(state);
	CHECK(!DedicatedCoopBattleNoticePending(), "owner teardown releases the binding without acknowledging");
	std::puts(failures ? "native battle notice: FAIL" : "native battle notice: PASS");
	return failures ? 1 : 0;
}
