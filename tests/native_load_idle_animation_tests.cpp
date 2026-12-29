// Reconstructing a saved animation at opcode 491 must not choose a new idle
// action. Exercise the real interpreter, including a live-play positive control.
#include "TacticalActorAnimationTransitions.h"
#include "TacticalActorLifecycle.h"
#include "TacticalActorRouteExecution.h"
#include "TacticalActorAnimationState.h"
#include "TacticalActorStateFlags.h"
#include "TacticalCheckpointReadiness.h"
#include "TacticalWorldAdapter.h"
#include "Dialogue Control.h"
#include "Strategic Status.h"
#include "Soldier Create.h"
#include "TacticalEntityHost.h"
#include "SaveLoadGame.h"
#include "GameVersion.h"
#include "FileMan.h"
#include "vobject.h"
#include "Isometric Utils.h"
#include "Soldier Profile Constants.h"
#include <vfs/Core/vfs_init.h>
#include <chrono>
#include <filesystem>
#include "GameContext.h"
#include "RuntimeSaveState.h"
#include "TacticalActor.h"
#include "SoldierRepository.h"
#include "Soldier Ani.h"
#include "Animation Control.h"
#include "Animation Data.h"
#include "Overhead.h"
#include "Items.h"
#include "Item Types.h"
#include "GameSettings.h"
#include "random.h"
#include <Engine/Core/SimulationRandom.h>
#include <cstdio>
#include <cstdlib>
#include <vector>

extern BOOLEAN SaveTacticalStatusToSavedGame(HWFILE hFile); // SaveLoadGame.cpp
extern BOOLEAN LoadTacticalStatusFromSavedGame(HWFILE hFile);
extern UINT16 gubAnimSurfaceIndex[TOTALBODYTYPES][NUMANIMATIONSTATES];
extern UINT16 gubAnimSurfaceItemSubIndex[TOTALBODYTYPES][NUMANIMATIONSTATES];

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{ std::fprintf(stderr, "unexpected shutdown: %s\n", message ? message : ""); std::exit(1); }

int main()
{
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::fprintf(stderr, "FAIL %d: %s\n", __LINE__, m); } } while (0)
	CHECK(InstallGameSimulationRandom(20260928) == GameSimulationRandomInstallError::None, "native RNG installed");
	auto& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(),
		"native runtime starts");
	auto* random = GetGameSimulationRandomSource(); if (!random || failures) return 1;
	auto& repository = GetJa2SoldierRepository(); repository.initializeSlots();
	auto& actor = *repository.resolve(0);
	actor.identity().id() = SoldierID{0}; actor.identity().bodyType() = REGMALE;
	actor.vitals().health() = actor.vitals().maximumHealth() = 80;
	actor.animationPlayback().state() = STANDING;
	gusSelectedSoldier = NOBODY;
	// The idle opcode is followed by the native return opcode, so the fixture
	// uses no renderer or animation assets and cannot run unrelated actions.
	gusAnimInst[STANDING][0] = 491;
	gusAnimInst[STANDING][1] = 405;
	const auto before = random->checkpoint(); const auto epoch = random->consumptionEpoch();
	{
		auto guard = BeginRuntimeLoadExecution(game, RuntimeSavePolicy::DedicatedDeterministic);
		CHECK(static_cast<bool>(guard), "strict native load guard armed");
		gTacticalStatus.uiFlags |= LOADING_SAVED_GAME;
		for (UINT32 savedCounter : {0u, 100000u})
		{
			actor.animationPlayback().code() = 0;
			actor.animationActivity().randomActionCheckCounter() = savedCounter;
			CHECK(AdjustToNextAnimationFrame(&actor), "native saved animation reconstruction advances past idle opcode");
			CHECK(actor.animationPlayback().state() == STANDING && actor.animationPlayback().code() == 1 &&
				actor.animationActivity().randomActionCheckCounter() == savedCounter,
				"loading preserves the saved idle counter and does not choose another animation");
		}
		CHECK(random->checkpoint() == before && random->consumptionEpoch() == epoch,
			"animation reconstruction preserves both RNG state and nonrewindable consumption evidence");
		CHECK(static_cast<bool>(guard.rollback()), "native load guard cleans up");
		gTacticalStatus.uiFlags &= ~LOADING_SAVED_GAME;
	}
	actor.animationPlayback().code() = 0;
	actor.animationActivity().randomActionCheckCounter() = 100000;
	CHECK(AdjustToNextAnimationFrame(&actor), "ordinary animation interpreter still runs");
	CHECK(actor.animationActivity().randomActionCheckCounter() == 0 && random->consumptionEpoch() > epoch,
		"live play still performs the due native random idle check");

	// Reproduce the later load step, after the actual native actor bytes have
	// round-tripped. The inert two-frame surface needs no installed assets.
	const auto fixtureRoot = std::filesystem::temp_directory_path() /
		("ja2-idle-load-clock-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
	std::filesystem::create_directory(fixtureRoot);
	vfs_init::VfsConfig config;
	auto* profile = new vfs_init::Profile();
	profile->m_name = L"idle-load-clock";
	profile->m_root = vfs::Path(fixtureRoot.generic_u8string());
	profile->m_writable = true;
	config.addProfile(profile, true);
	CHECK(vfs_init::initVirtualFileSystem(config) && InitializeFileManager(nullptr),
		"native actor fixture opens a real writable disk profile");
	ETRLEObject frames[16]{};
	for (auto& frame : frames) { frame.usWidth = 17; frame.usHeight = 19; frame.sOffsetX = -2; frame.sOffsetY = -3; }
	SGPPaletteEntry palette[256]{};
	SGPVObject video{};
	video.usNumberOfObjects = 16;
	video.pETRLEObject = frames;
	video.pPaletteEntry = palette;
	gAnimSurfaceDatabase[RGMNOTHING_STD].hVideoObject = &video;
	gAnimSurfaceDatabase[RGMNOTHING_STD].uiNumDirections = 8;
	gAnimSurfaceDatabase[RGMNOTHING_STD].uiNumFramesPerDir = 2;
	gAnimSurfaceDatabase[RGMNOTHING_STD].bStructDataType = NO_STRUCT;
	gAnimSurfaceDatabase[RGMNOTHING_STD].bProfile = -1;
	gAnimSurfaceDatabase[RGMNOTHING_STD].bUsageCount = 1; // Fixture owns the inert video object.
	gubAnimSurfaceIndex[REGMALE][STANDING] = RGMNOTHING_STD;
	gubAnimSurfaceItemSubIndex[REGMALE][STANDING] = INVALID_ANIMATION;
	actor.initialize();
	actor.identity().id() = SoldierID{0};
	actor.identity().incarnation() = 31;
	actor.identity().bodyType() = REGMALE;
	actor.identity().profile() = NO_PROFILE;
	actor.position().gridNo() = NOWHERE;
	actor.movement().reservedGrid() = NOWHERE;
	actor.renderBindings().faceIndex() = -1;
	actor.renderState().lightSprite() = -1;
	actor.roster().team() = OUR_TEAM;
	actor.roster().active() = TRUE;
	actor.vitals().health() = actor.vitals().maximumHealth() = 80;
	actor.vitals().breath() = actor.vitals().maximumBreath() = 90;
	actor.actionPoints().current() = 37;
	actor.animationPlayback().state() = STANDING;
	actor.animationPlayback().surface() = RGMNOTHING_STD;
	actor.animationPlayback().code() = 0;
	gusAnimInst[STANDING][0] = 1;
	gusAnimInst[STANDING][1] = 491;
	gusAnimInst[STANDING][2] = 2;
	gusAnimInst[STANDING][3] = 405;
	CHECK(AdjustToNextAnimationFrame(&actor) && actor.animationPlayback().code() == 1,
		"ordinary interpreter establishes a valid saved frame and next-instruction cursor");
	actor.animationActivity().randomActionCheckCounter() = 100000;
	actor.animationPlayback().delay() = 200;
	actor.timing().start(SoldierTimingComponent::Timer::AnimationUpdate, 7);
	const UINT16 savedFrame = actor.animationPlayback().frame();
	TacticalActor uninterrupted = actor;
	guiCurrentSaveGameVersion = SAVE_GAME_VERSION;
	HWFILE output = FileOpen("actor.bin", FILE_ACCESS_WRITE | FILE_CREATE_ALWAYS);
	CHECK(output && SaveTacticalActor(output, actor), "native actor serializer writes the real payload");
	if (output) FileClose(output);
	HWFILE input = FileOpen("actor.bin", FILE_ACCESS_READ | FILE_OPEN_EXISTING);
	CHECK(input && LoadTacticalActor(input, actor), "native actor deserializer reads the real payload");
	if (input) FileClose(input);
	CHECK(actor.animationPlayback().code() == 1 && actor.animationPlayback().frame() == savedFrame &&
		actor.timing().counter(SoldierTimingComponent::Timer::AnimationUpdate) == 7,
		"disk decoding itself preserves the exact idle clock and cursor");
	const auto reconstructedRandom = random->checkpoint();
	const auto reconstructedEpoch = random->consumptionEpoch();
	{
		auto guard = BeginRuntimeLoadExecution(game, RuntimeSavePolicy::DedicatedDeterministic);
		CHECK(static_cast<bool>(guard), "strict reconstruction load guard armed");
		gTacticalStatus.uiFlags |= LOADING_SAVED_GAME;
		actor.animationCache().initialize(actor.identity().id());
		TacticalActor savedActor = actor;
		SOLDIERCREATE_STRUCT create{};
		create.fUseExistingSoldier = TRUE;
		create.pExistingSoldier = &savedActor;
		create.bTeam = actor.roster().team();
		SoldierID restoredId = NOBODY;
		CHECK(TacticalCreateSoldier(&create, &restoredId) == &actor &&
			restoredId == actor.identity().id() && GetJa2TacticalEntityId(actor).valid(),
			"actual copied-existing actor caller reconstructs and adopts the saved native record");
		std::printf("reconstructed idle clock: code=%u frame=%u remaining=%d delay=%d\n",
			actor.animationPlayback().code(), actor.animationPlayback().frame(),
			actor.timing().counter(SoldierTimingComponent::Timer::AnimationUpdate), actor.animationPlayback().delay());
		CHECK(actor.animationPlayback().code() == 1 && actor.animationPlayback().frame() == savedFrame,
			"loading does not execute the next saved idle instruction");
		CHECK(actor.timing().counter(SoldierTimingComponent::Timer::AnimationUpdate) == 7,
			"loading preserves the saved time until the next native frame");
		CHECK(random->checkpoint() == reconstructedRandom && random->consumptionEpoch() == reconstructedEpoch,
			"reconstruction preserves simulation random state and consumption epoch");
		CHECK(static_cast<bool>(guard.rollback()), "reconstruction guard cleans up");
		gTacticalStatus.uiFlags &= ~LOADING_SAVED_GAME;
	}
	// Compare the next live instruction with an uninterrupted saved-state
	// control. Rewind only the test oracle's random state; epochs stay monotonic.
	const auto controlStart = random->checkpoint();
	const auto controlEpoch = random->consumptionEpoch();
	CHECK(AdjustToNextAnimationFrame(&uninterrupted), "uninterrupted actor executes its due next idle instruction");
	const auto controlResult = random->checkpoint();
	const auto controlDraws = random->consumptionEpoch() - controlEpoch;
	CHECK(controlDraws > 0 && uninterrupted.animationActivity().randomActionCheckCounter() == 0,
		"positive control performs the saved due idle random check");
	CHECK(random->restoreCheckpoint(controlStart) == SimulationRandomCheckpointError::None,
		"reset only the test oracle random state for resumed comparison");
	const auto resumedEpoch = random->consumptionEpoch();
	CHECK(AdjustToNextAnimationFrame(&actor), "resumed actor executes its next live instruction");
	CHECK(random->checkpoint() == controlResult && random->consumptionEpoch() - resumedEpoch == controlDraws &&
		actor.animationActivity().randomActionCheckCounter() == uninterrupted.animationActivity().randomActionCheckCounter(),
		"the first live frame after load matches uninterrupted idle RNG work");

	const auto clearPresentation = [&]()
	{
		actor.palette().reset();
		actor.animationCache().release(actor.identity().id());
	};
	const auto seedPose = [&](UINT16 pose)
	{
		clearPresentation();
		actor.initialize();
		actor.identity().id() = SoldierID{0};
		actor.identity().incarnation() = 41;
		actor.position().gridNo() = NOWHERE;
		actor.movement().reservedGrid() = NOWHERE;
		actor.renderBindings().faceIndex() = -1;
		actor.renderState().lightSprite() = -1;
		actor.identity().bodyType() = REGMALE;
		actor.identity().profile() = NO_PROFILE;
		actor.roster().team() = OUR_TEAM;
		actor.vitals().health() = actor.vitals().maximumHealth() = 80;
		actor.vitals().breath() = actor.vitals().maximumBreath() = 90;
		actor.actionPoints().current() = 37;
		actor.animationPlayback().state() = pose;
		actor.animationPlayback().surface() = RGMNOTHING_STD;
		actor.animationPlayback().code() = 0;
		gubAnimSurfaceIndex[REGMALE][pose] = RGMNOTHING_STD;
		gubAnimSurfaceItemSubIndex[REGMALE][pose] = INVALID_ANIMATION;
		gusAnimInst[pose][0] = 1;
		gusAnimInst[pose][1] = 2;
		gusAnimInst[pose][2] = 405;
		CHECK(AdjustToNextAnimationFrame(&actor), "ordinary interpreter establishes another saved idle pose");
		actor.animationPlayback().delay() = 200;
		actor.timing().start(SoldierTimingComponent::Timer::AnimationUpdate, 7);
	};
	const auto diskRoundtrip = [&]()
	{
		HWFILE saved = FileOpen("actor.bin", FILE_ACCESS_WRITE | FILE_CREATE_ALWAYS);
		const bool wrote = saved && SaveTacticalActor(saved, actor);
		if (saved) FileClose(saved);
		HWFILE loaded = FileOpen("actor.bin", FILE_ACCESS_READ | FILE_OPEN_EXISTING);
		const bool read = loaded && LoadTacticalActor(loaded, actor);
		if (loaded) FileClose(loaded);
		return wrote && read;
	};
	for (UINT16 pose : {UINT16(STANDING), UINT16(CROUCHING), UINT16(PRONE)})
	{
		std::printf("idle pose/control %u\n", pose);
		seedPose(pose);
		const auto frame = actor.animationPlayback().frame();
		CHECK(diskRoundtrip(), "each ordinary idle pose round-trips through the native disk format");
		const auto rng = random->checkpoint();
		const auto rngEpoch = random->consumptionEpoch();
		auto guard = BeginRuntimeLoadExecution(game, RuntimeSavePolicy::DedicatedDeterministic);
		gTacticalStatus.uiFlags |= LOADING_SAVED_GAME;
		CHECK(TacticalActorLifecycle::create(actor, REGMALE, SoldierID{0}, pose, true),
			"actual saved actor lifecycle binds each ordinary idle pose");
		CHECK(actor.animationPlayback().state() == pose && actor.animationPlayback().code() == 1 &&
			actor.animationPlayback().frame() == frame && actor.animationPlayback().delay() == 200 &&
			actor.timing().counter(SoldierTimingComponent::Timer::AnimationUpdate) == 7 &&
			actor.identity().id() == SoldierID{0} && actor.identity().incarnation() == 41 &&
			actor.actionPoints().current() == 37 && actor.vitals().breath() == 90 && !actor.palette().empty() &&
			actor.renderState().boundingBoxWidth() == 17 && actor.renderState().boundingBoxHeight() == 19 &&
			actor.renderState().boundingBoxOffsetX() == -2 && actor.renderState().boundingBoxOffsetY() == -3,
			"all three saved idle poses retain identity, gameplay clock and AP while rebuilding palettes");
		CHECK(random->checkpoint() == rng && random->consumptionEpoch() == rngEpoch && guard.rollback(),
			"each idle pose reconstruction leaves RNG state and epoch unchanged");
		gTacticalStatus.uiFlags &= ~LOADING_SAVED_GAME;
	}
	for (unsigned fault = 0; fault < 3; ++fault)
	{
		std::printf("invalid idle fixture %u\n", fault);
		seedPose(STANDING);
		if (fault == 0) actor.animationPlayback().code() = MAX_FRAMES_PER_ANIM;
		if (fault == 1) actor.animationPlayback().frame() = video.usNumberOfObjects;
		CHECK(diskRoundtrip(), "malformed saved cursor/frame fixture uses real native decoding");
		if (fault == 2) gubAnimSurfaceIndex[REGMALE][STANDING] = FOUND_INVALID_ANIMATION;
		const auto rng = random->checkpoint();
		const auto rngEpoch = random->consumptionEpoch();
		auto guard = BeginRuntimeLoadExecution(game, RuntimeSavePolicy::DedicatedDeterministic);
		gTacticalStatus.uiFlags |= LOADING_SAVED_GAME;
		CHECK(!TacticalActorLifecycle::create(actor, REGMALE, SoldierID{0}, STANDING, true),
			"invalid saved cursor, frame or unavailable native surface fails actor reconstruction");
		CHECK(random->checkpoint() == rng && random->consumptionEpoch() == rngEpoch && guard.rollback(),
			"failed saved-idle reconstruction never executes an animation instruction or draws RNG");
		gTacticalStatus.uiFlags &= ~LOADING_SAVED_GAME;
		gubAnimSurfaceIndex[REGMALE][STANDING] = RGMNOTHING_STD;
	}
	// A player's own game is never refused for such a record: the pose begins anew.
	gfDedicatedServer = FALSE;
	for (UINT16 pose : {UINT16(STANDING), UINT16(WALKING), UINT16(COWERING)})
	for (unsigned fault = 0; fault < 2; ++fault)
	{
		std::printf("odd record in an ordinary game: pose %u fault %u\n", pose, fault);
		seedPose(pose);
		actor.movement().setOutOfActionPoints(pose == WALKING);
		if (pose == COWERING) actor.status().flags() |= SOLDIER_COWERING;
		if (fault == 0) actor.animationPlayback().code() = MAX_FRAMES_PER_ANIM;
		if (fault == 1) actor.animationPlayback().frame() = video.usNumberOfObjects;
		CHECK(diskRoundtrip(), "the odd record round-trips through the native disk format");
		gTacticalStatus.uiFlags |= LOADING_SAVED_GAME;
		CHECK(TacticalActorLifecycle::create(actor, REGMALE, SoldierID{0}, pose, true),
			"one odd frame does not cost a player the save");
		CHECK(actor.animationPlayback().state() == pose && actor.animationPlayback().code() == 1 &&
			actor.animationPlayback().frame() < video.usNumberOfObjects,
			"the pose begins anew on a frame that exists");
		gTacticalStatus.uiFlags &= ~LOADING_SAVED_GAME;
	}
	gfDedicatedServer = TRUE;
	// A merc halted mid-stride (stock no-AP-to-finish flag, no route left) is
	// frozen on one moving frame like an idle pose: a load must not execute its
	// next instruction either. The same walk without the flag keeps the
	// ordinary transition path.
	for (const bool halted : {true, false})
	{
		std::printf("walking record, halted=%d\n", int(halted));
		seedPose(WALKING);
		actor.movement().setOutOfActionPoints(halted);
		const auto frame = actor.animationPlayback().frame();
		CHECK(diskRoundtrip() && actor.movement().outOfActionPoints() == halted,
			"a walking record and its halt flag round-trip through the native disk format");
		CHECK(TacticalActorRouteExecution::haltedMidStride(actor) == halted, "the shared predicate reads the record");
		auto guard = BeginRuntimeLoadExecution(game, RuntimeSavePolicy::DedicatedDeterministic);
		gTacticalStatus.uiFlags |= LOADING_SAVED_GAME;
		CHECK(TacticalActorLifecycle::create(actor, REGMALE, SoldierID{0}, WALKING, true),
			"actual saved actor lifecycle binds a walking record");
		if (halted)
			CHECK(actor.animationPlayback().code() == 1 && actor.animationPlayback().frame() == frame &&
				actor.timing().counter(SoldierTimingComponent::Timer::AnimationUpdate) == 7,
				"a merc halted mid-stride keeps its saved cursor, frame and clock");
		else
			CHECK(actor.animationPlayback().code() == 2, "an unhalted walk keeps the transition path");
		CHECK(static_cast<bool>(guard.rollback()), "walking reconstruction guard cleans up");
		gTacticalStatus.uiFlags &= ~LOADING_SAVED_GAME;
	}
	// A battle may be saved while mercs cower or lie where they fell. The battle
	// is loaded by the same rule, so the merc must come back in the same pose, on
	// the same frame, and still count as at rest. The fixture's actor is no
	// adopted entity; everything else about them is observed.
	const auto busyWith = []
	{
		return CaptureJa2TacticalCheckpointReadiness().actors.hazards & Ja2TacticalCheckpointBlockingActorHazards &
			~static_cast<std::uint32_t>(Ja2TacticalCheckpointActorHazard::InvalidBinding);
	};
	for (const bool lies : {false, true})
	for (UINT16 pose : lies ? std::vector<UINT16>{STAND_FALLFORWARD_STOP, PRONE_LAYFROMHIT_STOP, FALLBACKHIT_STOP}
		: std::vector<UINT16>{COWERING, COWERING_PRONE})
	{
		std::printf("lasting pose %u\n", pose);
		seedPose(pose);
		actor.roster().active() = actor.roster().inSector() = TRUE;
		actor.pathing().desiredDirection() = actor.position().direction();
		if (lies) { actor.collapseState().collapse(); actor.vitals().health() = 12; actor.vitals().breath() = 0; }
		else actor.status().flags() |= SOLDIER_COWERING;
		actor.animationActivity().postHitStance() = GO_TO_AIM_AFTER_HIT; // an earlier hit's choice
		const auto frame = actor.animationPlayback().frame();
		CHECK(busyWith() == 0, "a merc who cowers or lies still does not hold the save up");
		CHECK(diskRoundtrip(), "the pose round-trips through the native disk format");
		const auto rng = random->checkpoint();
		const auto rngEpoch = random->consumptionEpoch();
		auto guard = BeginRuntimeLoadExecution(game, RuntimeSavePolicy::DedicatedDeterministic);
		gTacticalStatus.uiFlags |= LOADING_SAVED_GAME;
		CHECK(TacticalActorLifecycle::create(actor, REGMALE, SoldierID{0}, pose, true),
			"actual saved actor lifecycle binds a cowering or lying merc");
		CHECK(actor.animationPlayback().state() == pose && actor.animationPlayback().code() == 1 &&
			actor.animationPlayback().frame() == frame && actor.animationPlayback().delay() == 200 &&
			actor.timing().counter(SoldierTimingComponent::Timer::AnimationUpdate) == 7,
			"the pose keeps its saved cursor, frame and clock");
		CHECK(actor.collapseState().collapsed() == lies && actor.vitals().health() == (lies ? 12 : 80) &&
			((actor.status().flags() & SOLDIER_COWERING) != 0) != lies &&
			actor.animationActivity().postHitStance() == GO_TO_AIM_AFTER_HIT,
			"what makes the merc cower or lie there is loaded with it");
		CHECK(busyWith() == 0, "the loaded merc is at rest by the same rule");
		CHECK(random->checkpoint() == rng && random->consumptionEpoch() == rngEpoch && guard.rollback(),
			"reconstructing the pose draws no random numbers");
		gTacticalStatus.uiFlags &= ~LOADING_SAVED_GAME;
	}
	// The poses that loop until somebody is needed: the next instruction of a crow
	// at a corpse or a merc in deep water makes a sound picked at random, which a
	// strict load refuses. The loop goes on after the load, not during it.
	for (UINT16 pose : {UINT16(SLEEPING), UINT16(BEING_DOCTOR), UINT16(BEING_PATIENT), UINT16(DEEP_WATER_TRED), UINT16(CROW_EAT),
		UINT16(LARVAE_BREATH), UINT16(QUEEN_MONSTER_BREATHING), UINT16(QUEEN_READY), UINT16(BEING_REPAIRMAN), UINT16(ROBOT_CAMERA_NOT_MOVING),
		UINT16(GIVING_AID), UINT16(GIVING_AID_PRN)})
	{
		std::printf("looping pose %u\n", pose);
		seedPose(pose);
		if (pose == CROW_EAT) gusAnimInst[pose][1] = 785;
		if (pose == DEEP_WATER_TRED) gusAnimInst[pose][1] = 703;
		actor.roster().active() = actor.roster().inSector() = TRUE;
		actor.pathing().desiredDirection() = actor.position().direction();
		const auto frame = actor.animationPlayback().frame();
		CHECK(busyWith() == 0 && diskRoundtrip(), "a looping pose does not hold the save up and round-trips");
		const auto rng = random->checkpoint();
		const auto rngEpoch = random->consumptionEpoch();
		auto guard = BeginRuntimeLoadExecution(game, RuntimeSavePolicy::DedicatedDeterministic);
		gTacticalStatus.uiFlags |= LOADING_SAVED_GAME;
		CHECK(TacticalActorLifecycle::create(actor, REGMALE, SoldierID{0}, pose, true),
			"actual saved actor lifecycle binds a looping pose");
		CHECK(actor.animationPlayback().state() == pose && actor.animationPlayback().code() == 1 &&
			actor.animationPlayback().frame() == frame &&
			actor.timing().counter(SoldierTimingComponent::Timer::AnimationUpdate) == 7,
			"the loop keeps its saved cursor, frame and clock");
		CHECK(random->checkpoint() == rng && random->consumptionEpoch() == rngEpoch && guard.rollback(),
			"loading it draws no random numbers");
		gTacticalStatus.uiFlags &= ~LOADING_SAVED_GAME;
	}
	// A dead merc keeps the slot for the rest of the battle. The saved cursor
	// still points at the instruction that made the corpse; it must do nothing again.
	{
		seedPose(GENERIC_HIT_DEATH);
		gusAnimInst[GENERIC_HIT_DEATH][1] = 440;
		actor.roster().active() = actor.roster().inSector() = TRUE;
		actor.pathing().desiredDirection() = actor.position().direction();
		actor.vitals().health() = 0;
		actor.status().flags() |= SOLDIER_DEAD;
		actor.animationActivity().setInterruptibility(TRUE, FALSE);
		const auto deaths = gStrategicStatus.ubMercDeaths;
		CHECK(busyWith() == 0 && diskRoundtrip(), "a dead merc does not hold the save up and round-trips");
		auto guard = BeginRuntimeLoadExecution(game, RuntimeSavePolicy::DedicatedDeterministic);
		gTacticalStatus.uiFlags |= LOADING_SAVED_GAME;
		CHECK(TacticalActorLifecycle::create(actor, REGMALE, SoldierID{0}, GENERIC_HIT_DEATH, true),
			"actual saved actor lifecycle binds a dead merc");
		CHECK(actor.roster().active() && actor.vitals().health() == 0 && (actor.status().flags() & SOLDIER_DEAD) != 0 &&
			actor.position().gridNo() == NOWHERE && GetJa2PendingTacticalCombatActions() == 0 &&
			gStrategicStatus.ubMercDeaths == deaths && DialogueQueueIsEmpty(),
			"the loaded merc is dead, off the map, and does not die a second time");
		CHECK(busyWith() == 0, "the loaded dead merc holds nothing up either");
		CHECK(static_cast<bool>(guard.rollback()), "dead merc reconstruction guard cleans up");
		gTacticalStatus.uiFlags &= ~LOADING_SAVED_GAME;
	}
	// Opt-in applies only to actual saved idle records. Fresh creation during
	// native loading and other poses keep the established transition path.
	for (UINT16 pose : {UINT16(STANDING), UINT16(AIM_RIFLE_STAND)})
	{
		seedPose(pose);
		gTacticalStatus.uiFlags |= LOADING_SAVED_GAME;
		CHECK(TacticalActorLifecycle::create(actor, REGMALE, SoldierID{0}, pose, pose != STANDING),
			"fresh-loading and other-pose controls retain their original construction path");
		CHECK(actor.animationPlayback().code() == 2 &&
			actor.timing().counter(SoldierTimingComponent::Timer::AnimationUpdate) == actor.animationPlayback().delay(),
			"non-opted-in reconstruction still advances and starts its animation normally");
		gTacticalStatus.uiFlags &= ~LOADING_SAVED_GAME;
	}
	{
		// A stack of kits: whatever is used up leaves the list with the count, or the
		// rest of the game refuses the stack.
		constexpr UINT16 Kit = 5;
		gMAXITEMS_READ = Kit + 1;
		Item[Kit].usItemClass = IC_MEDKIT; Item[Kit].ubPerPocket = 4; Item[Kit].usItemFlag2 |= ITEM_medicalkit;
		const auto even = [](const OBJECTTYPE& object) { return object.objectStack.size() == object.ubNumberOfObjects; };
		OBJECTTYPE kits;
		CHECK(CreateItems(Kit, 100, 3, &kits) && even(kits), "three kits in one stack");
		kits[2]->data.objectStatus = 10;
		CHECK(UseKitPoints(&kits, 30, &actor) == 30 && kits.ubNumberOfObjects == 2 && even(kits) &&
			kits[0]->data.objectStatus == 100 && kits[1]->data.objectStatus == 80,
			"the last kit is used up and gone, and the next one is begun");
		CHECK(UseKitPoints(&kits, 200, &actor) == 180 && !kits.exists(), "a stack that is used up whole is gone");

		clearPresentation();
		actor.initialize();
		actor.identity().id() = SoldierID{0}; actor.identity().profile() = NO_PROFILE;
		auto& hand = actor.inventory()[HANDPOS];
		CHECK(CreateItems(Kit, 100, 2, &hand), "two kits in the hand");
		hand[1]->data.objectStatus = 5;
		CHECK(UseTotalMedicalKitPoints(&actor, 15) && hand.ubNumberOfObjects == 1 && even(hand) && hand[0]->data.objectStatus == 90,
			"a doctor's work of an hour uses them the same way");

		// A save from before that rule still holds the used-up kit behind the counted ones.
		const auto reload = [&](OBJECTTYPE& object) {
			HWFILE saved = FileOpen("kits.bin", FILE_ACCESS_WRITE | FILE_CREATE_ALWAYS);
			const bool wrote = saved && object.Save(saved, false);
			if (saved) FileClose(saved);
			object.initialize();
			HWFILE loaded = FileOpen("kits.bin", FILE_ACCESS_READ | FILE_OPEN_EXISTING);
			const bool read = loaded && object.Load(loaded);
			if (loaded) FileClose(loaded);
			return wrote && read;
		};
		CHECK(CreateItems(Kit, 100, 3, &kits), "three kits again");
		kits[2]->data.objectStatus = 0; kits.ubNumberOfObjects = 2;
		CHECK(reload(kits) && kits.ubNumberOfObjects == 2 && even(kits) && kits[1]->data.objectStatus == 100,
			"loading drops what no longer counts");
		CHECK(reload(kits) && kits.usItem == Kit && kits.ubNumberOfObjects == 2 && even(kits), "a whole stack comes back whole");
		FileDelete("kits.bin");
	}
	{
		// Whether a group of townspeople is hostile has more than two answers.
		for (int team = 0; team < MAXTEAMS; ++team)
		{
			gTacticalStatus.Team[team].bFirstID = SoldierID{team}; gTacticalStatus.Team[team].bLastID = SoldierID{team};
		}
		auto& sizes = gGameExternalOptions;
		sizes.ubGameMaximumNumberOfPlayerMercs = 1; sizes.ubGameMaximumNumberOfPlayerVehicles = 0;
		sizes.ubGameMaximumNumberOfEnemies = sizes.ubGameMaximumNumberOfCreatures = 1;
		sizes.ubGameMaximumNumberOfRebels = sizes.ubGameMaximumNumberOfCivilians = 1;
		for (int group = 0; group < NUM_CIV_GROUPS; ++group) gTacticalStatus.fCivGroupHostile[group] = static_cast<UINT8>(group % 4);
		HWFILE saved = FileOpen("status.bin", FILE_ACCESS_WRITE | FILE_CREATE_ALWAYS);
		CHECK(saved && SaveTacticalStatusToSavedGame(saved), "the state of the sector is written");
		if (saved) FileClose(saved);
		for (auto& hostile : gTacticalStatus.fCivGroupHostile) hostile = 0;
		HWFILE loaded = FileOpen("status.bin", FILE_ACCESS_READ | FILE_OPEN_EXISTING);
		CHECK(loaded && LoadTacticalStatusFromSavedGame(loaded), "and read again");
		if (loaded) FileClose(loaded);
		bool same = true;
		for (int group = 0; group < NUM_CIV_GROUPS; ++group) same = same && gTacticalStatus.fCivGroupHostile[group] == group % 4;
		CHECK(same, "a group that is about to turn hostile, or has, stays so over a save");
		FileDelete("status.bin");
	}
	actor.palette().reset();
	actor.animationCache().release(actor.identity().id());
	gAnimSurfaceDatabase[RGMNOTHING_STD].hVideoObject = nullptr;
	FileDelete("actor.bin");
	ShutdownFileManager();
	std::error_code ignored; std::filesystem::remove_all(fixtureRoot, ignored);
	std::printf("native saved idle animation: %d failures\n", failures);
	return failures ? 1 : 0;
}
