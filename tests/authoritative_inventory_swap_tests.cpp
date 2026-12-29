// Real retained native inventory execution with data-free item/map/animation
// fixtures. Fault injection is confined to this standalone test process.
#include "Animation Cache.h"
#include "DedicatedCoopTacticalHost.h"
#include "move_diagnostic_capture.h"
#include "random.h"
#include <Engine/Core/SimulationRandom.h>
#include "Animation Control.h"
#include "Animation Data.h"
#include "CoopInventoryAuthority.h"
#include "DedicatedCoopTacticalHost.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "Items.h"
#include "Interface Panels.h"
#include "Isometric Utils.h"
#include "Overhead.h"
#include "Points.h"
#include "renderworld.h"
#include "Simulation Commands.h"
#include "Soldier Profile Constants.h"
#include "SoldierRepository.h"
#include "Squads.h"
#include "TacticalActor.h"
#include "TacticalActorStateFlags.h"
#include "TacticalActorLighting.h"
#include "TacticalActorPendingActionTypes.h"
#include "TacticalEntityHost.h"
#include "TacticalInterruptHost.h"
#include "TacticalWorldAdapter.h"
#include "Weapons.h"
#include "World Tile Map.h"
#include "connect.h"
#include "worlddef.h"
#include "lighting.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <tuple>
#include <array>
#include <algorithm>
#include <memory>
#include <thread>

extern UINT16 gubAnimSurfaceIndex[TOTALBODYTYPES][NUMANIMATIONSTATES];
extern UINT16 gubAnimSurfaceItemSubIndex[TOTALBODYTYPES][NUMANIMATIONSTATES];
extern UINT16 gusNothingBreath[];
int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE;
BOOLEAN gfDedicatedServer = FALSE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE;
BOOLEAN gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{
	std::fprintf(stderr, "ShutdownWithErrorBox: %s\n", message ? message : "");
	std::exit(1);
}

namespace
{
int failures = 0;
TacticalActor* faultActor = nullptr;
bool faultArmed = false;
unsigned injectedFailures = 0;
bool FailPartiallyCopiedSwap() noexcept
{
	if (!faultArmed || !faultActor) return false;
	const OBJECTTYPE& left = faultActor->inventory()[BIGPOCK1POS];
	const OBJECTTYPE& right = faultActor->inventory()[BIGPOCK2POS];
	if (left.usItem != COMBAT_KNIFE || right.usItem != FIRSTAIDKIT ||
		right.ubNumberOfObjects != 2 || right.objectStack.size() != 1) return false;
	faultArmed = false;
	++injectedFailures;
	return true;
}
#define CHECK(condition, message) do { if (!(condition)) { \
	std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, message); ++failures; } } while (false)

void MakeObject(OBJECTTYPE& object, UINT16 item, UINT8 quantity, INT16 condition)
{
	object.initialize();
	object.usItem = item;
	object.ubNumberOfObjects = quantity;
	object.objectStack.resize(quantity);
	for (StackedObjectData& stack : object.objectStack) stack.data.objectStatus = condition;
}
}

void* operator new(std::size_t size)
{
	if (FailPartiallyCopiedSwap()) throw std::bad_alloc();
	if (void* memory = std::malloc(size == 0 ? 1 : size)) return memory;
	throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }

int main(int argc, char** argv)
{
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	const bool copyFailure = argc == 2 && std::strcmp(argv[1], "--copy-failure") == 0;
	const bool missingAnimation = argc == 2 && std::strcmp(argv[1], "--missing-animation") == 0;
	const bool missingLight = argc == 2 && std::strcmp(argv[1], "--missing-light") == 0;
	CHECK(InstallGameSimulationRandom(20260929) == GameSimulationRandomInstallError::None, "native inventory RNG installed");
	auto* campaignRandom = GetGameSimulationRandomSource();
	CHECK(campaignRandom != nullptr, "native inventory RNG available");
	if (!campaignRandom) return 1;
	GameContext& game = GetGameContext();
	const bool running = game.beginInitialization() &&
		game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning();
	CHECK(running, "native inventory fixture starts the bound runtime");
	if (!running) return 1;
	Ja2SoldierRepository& repository = GetJa2SoldierRepository();
	repository.initializeSlots();
	ResetJa2TacticalActorRosters();
	ResetJa2TacticalInterruptForNewWorld();
	CHECK(AllocateWorldTileMap(static_cast<std::uint32_t>(WORLD_MAX)), "logical map exists");
	InitRenderParams(0);
	NotifyJa2TacticalWorldLoaded(1);
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
	gbPlayerNum = OUR_TEAM;
	is_networked = is_client = is_server = false;
	gGameOptions.ubInventorySystem = INVENTORY_OLD;
	gGameExternalOptions.fInventoryCostsAP = TRUE;
	gGameExternalOptions.uWeightDivisor = 0;
	APBPConstants[AP_INV_FROM_BIG_POCKET] = 2;
	APBPConstants[AP_INV_TO_HANDS] = 3;
	APBPConstants[AP_INV_FROM_HANDS] = 3;
	APBPConstants[AP_INV_TO_BIG_POCKET] = 2;
	APBPConstants[AP_INV_MAX_COST] = 20;
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0};
	gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{0};
	TacticalActor& actor = *repository.resolve(0);
	actor.identity().id() = SoldierID{0};
	actor.identity().incarnation() = 101;
	actor.identity().profile() = NO_PROFILE;
	actor.identity().bodyType() = REGMALE;
	actor.roster().active() = actor.roster().inSector() = TRUE;
	actor.roster().team() = OUR_TEAM;
	actor.assignment().current() = FIRST_SQUAD;
	actor.position().gridNo() = (WORLD_ROWS / 2) * WORLD_COLS + WORLD_COLS / 2;
	actor.position().level() = FIRST_LEVEL;
	actor.position().direction() = SOUTH;
	actor.pathing().desiredDirection() = SOUTH;
	actor.animationPlayback().state() = CROUCHING;
	actor.animationPlayback().surface() = 0;
	actor.animationIntent().clearPendingAnimations();
	actor.pendingAction().clearAction();
	actor.vitals().health() = actor.vitals().maximumHealth() = 100;
	actor.vitals().breath() = actor.vitals().maximumBreath() = 100;
	actor.actionPoints().current() = 20;
	actor.fireControl().selectBarrelMode(1);
	CHECK(AdoptJa2TacticalEntity(actor), "exact native actor adopted");
	const TacticalEntityId id = GetJa2TacticalEntityId(actor);
	gMAXITEMS_READ = DEFAULT_BPACK + 1;
	Item[FIRSTAIDKIT].usItemClass = IC_MEDKIT;
	Item[FIRSTAIDKIT].ubPerPocket = 4;
	Item[COMBAT_KNIFE].usItemClass = IC_BLADE;
	Item[COMBAT_KNIFE].ubPerPocket = 4;
	OBJECTTYPE& pocket = actor.inventory()[BIGPOCK1POS];
	OBJECTTYPE& hand = actor.inventory()[HANDPOS];
	MakeObject(pocket, FIRSTAIDKIT, copyFailure ? 2 : 1, 73);
	pocket.ubMission = 7;
	pocket.fFlags = OBJECT_MODIFIED;
	pocket[0]->data.sRepairThreshold = 79;
	pocket[0]->data.sObjectFlag = 0x1020304050607080ULL;
	pocket[0]->data.bTemperature = 12.5f;
	pocket[0]->attachments.resize(4); // Native NAS empty placeholders, not attachments.
	if (copyFailure) MakeObject(actor.inventory()[BIGPOCK2POS], COMBAT_KNIFE, 1, 88);

	ETRLEObject frames[8]{};
	SGPVObject video{};
	video.usNumberOfObjects = 8;
	video.pETRLEObject = frames;
	const AnimationSurfaceType retainedSurface = gAnimSurfaceDatabase[0];
	gAnimSurfaceDatabase[0].hVideoObject = &video;
	gAnimSurfaceDatabase[0].uiNumDirections = 8;
	gAnimSurfaceDatabase[0].uiNumFramesPerDir = 1;
	gAnimSurfaceDatabase[0].bStructDataType = NO_STRUCT;
	gAnimSurfaceDatabase[0].bProfile = -1;
	gubAnimSurfaceIndex[REGMALE][CROUCHING] = 0;
	gubAnimSurfaceItemSubIndex[REGMALE][CROUCHING] = INVALID_ANIMATION;
	const auto cleanup = [&] {
		faultArmed = false; faultActor = nullptr;
		// Release fixture-owned registered shades while their registry is alive,
		// before the repository's process-global actors begin static teardown.
		actor.palette().reset();
		actor.animationCache().reset();
		gAnimSurfaceDatabase[0] = retainedSurface;
		ReleaseWorldTileMap();
	};
	std::uint64_t frame = 0;
	const auto dispatch = [&](const SwapInventorySlotsCommand& command) {
		BeginSimulationCommandFrameBudget(++frame, 1);
		return TryDispatchSimulationCommandNow(SimulationCommand{command});
	};
	SwapInventorySlotsCommand command;
	Ja2CoopInventoryAuthority inventoryAuthority;
	CoopSession::CoopOwnerInventorySnapshot inventoryView;
	const auto worldIdentity = GetJa2TacticalWorldAdapter().liveTurnIdentity();
	CHECK(inventoryAuthority.capture(id, worldIdentity.worldGeneration, inventoryView) &&
		inventoryView.inventoryRevision == 1 && inventoryView.slots.size() == NUM_INV_SLOTS &&
		inventoryView.slots[BIGPOCK1POS].item == FIRSTAIDKIT &&
		inventoryView.slots[BIGPOCK1POS].support == CoopSession::CoopInventorySlotSupport::OrdinarySwappable &&
		inventoryView.slots[BIGPOCK1POS].statusKind == CoopSession::CoopInventoryStatusKind::MedicalKitPoints &&
		inventoryView.slots[BIGPOCK1POS].resourceTotal == (copyFailure ? 146u : 73u),
		"native owner inventory ledger captures the complete dense ordinary-slot summary");
	CHECK(inventoryAuthority.capture(id, worldIdentity.worldGeneration, inventoryView) &&
		inventoryView.inventoryRevision == 1, "unchanged native capture retains its private inventory revision");
	pocket[0]->data.sObjectFlag ^= 1;
	CHECK(inventoryAuthority.capture(id, worldIdentity.worldGeneration, inventoryView) &&
		inventoryView.inventoryRevision == 2 && inventoryView.slots[BIGPOCK1POS].item == FIRSTAIDKIT &&
		inventoryView.slots[BIGPOCK1POS].firstCondition == 73,
		"private ordinary metadata changes advance revision despite identical public item summary");
	pocket[0]->data.sObjectFlag ^= 1;
	CHECK(inventoryAuthority.capture(id, worldIdentity.worldGeneration, inventoryView) &&
		inventoryView.inventoryRevision == 3, "observed value restoration advances revision rather than reusing an old view token");
	const auto retainedInventoryView = inventoryView;
	CHECK(!inventoryAuthority.capture(id, worldIdentity.worldGeneration + 1, inventoryView) &&
		inventoryView == retainedInventoryView, "wrong-world inventory capture preserves previous caller output");
	actor.inventory()[BIGPOCK3POS].ubMission = 1;
	CHECK(!inventoryAuthority.capture(id, worldIdentity.worldGeneration, inventoryView) &&
		inventoryView == retainedInventoryView, "noncanonical empty storage is never advertised as a usable empty slot");
	actor.inventory()[BIGPOCK3POS].initialize();
	pocket.ubNumberOfObjects += 1;
	CHECK(!inventoryAuthority.capture(id, worldIdentity.worldGeneration, inventoryView) &&
		inventoryView == retainedInventoryView, "malformed stack count cannot manufacture a new inventory revision");
	pocket.ubNumberOfObjects -= 1;
	CHECK(inventoryAuthority.capture(id, worldIdentity.worldGeneration, inventoryView) &&
		inventoryView.inventoryRevision == 3, "rejected native captures did not commit hidden revision changes");
	const UINT8 destination = copyFailure ? BIGPOCK2POS : HANDPOS;
	auto live = std::make_unique<DedicatedCoopTacticalJa2LiveState>(game);
	CoopSession::CoopOwnerInventorySnapshot displayed;
	CHECK(live->captureInventory(id, worldIdentity.worldGeneration, displayed) &&
		live->prepareSwapInventorySlots(id, BIGPOCK1POS, destination, displayed.inventoryRevision, command),
		"native host prepares the complete stack against its captured owner revision");
	const auto shownSlots = displayed.slots;
	SwapInventorySlotsCommand rejectedPreparation;
	rejectedPreparation.expectedWorldGeneration = 999;
	pocket[0]->data.sObjectFlag ^= 1;
	CHECK(!live->prepareSwapInventorySlots(id, BIGPOCK1POS, destination, displayed.inventoryRevision, rejectedPreparation) &&
		rejectedPreparation.expectedWorldGeneration == 999 && actor.actionPoints().current() == 20 &&
		live->captureInventory(id, worldIdentity.worldGeneration, displayed) && displayed.inventoryRevision == 2 &&
		displayed.slots == shownSlots,
		"unpublished private metadata drift rejects preparation despite identical displayed summary and preserves output/AP");
	pocket[0]->data.sObjectFlag ^= 1;
	CHECK(live->captureInventory(id, worldIdentity.worldGeneration, displayed) && displayed.inventoryRevision == 3,
		"restored native objects receive a new revision after stale host preparation observed drift");
	CHECK(!live->prepareSwapInventorySlots(id, 256, destination, displayed.inventoryRevision, rejectedPreparation) &&
		!live->prepareSwapInventorySlots(id, BIGPOCK1POS, 256, displayed.inventoryRevision, rejectedPreparation) &&
		!live->prepareSwapInventorySlots(id, BIGPOCK1POS, destination, 0, rejectedPreparation) &&
		!live->prepareSwapInventorySlots({id.slot, id.incarnation + 1}, BIGPOCK1POS, destination,
			displayed.inventoryRevision, rejectedPreparation) && rejectedPreparation.expectedWorldGeneration == 999,
		"native host rejects wide slots, absent revision and stale actor identity transactionally");
	bool offThreadAccepted = true;
	std::thread other([&] {
		offThreadAccepted = live->prepareSwapInventorySlots(id, BIGPOCK1POS, destination,
			displayed.inventoryRevision, rejectedPreparation);
	});
	other.join();
	CHECK(!offThreadAccepted && rejectedPreparation.expectedWorldGeneration == 999,
		"native inventory preparation refuses another thread before ledger or object access");
	CHECK(live->prepareSwapInventorySlots(id, BIGPOCK1POS, destination, displayed.inventoryRevision, command),
		"fresh native revision prepares the exact command used by retained execution below");
	if (!command.expectedWorldGeneration) { cleanup(); return 1; }
	CHECK(command.expectedActionPointCost == (copyFailure ? 0 : 5), "native inventory AP cost captured");
	if (missingAnimation)
	{
		// The current pose remains loaded, but the native equipment refresh
		// cannot resolve its new pose. Pre-mark the failed mapping to avoid a
		// VFS lookup or evicting the externally owned fixture pixel object.
		gubAnimSurfaceIndex[REGMALE][CROUCHING] = FOUND_INVALID_ANIMATION;
	}
	if (copyFailure || missingAnimation)
	{
		faultActor = &actor;
		faultArmed = copyFailure;
		const auto attempted = dispatch(command);
		faultArmed = false;
		CHECK(attempted.status == SimulationCommandDispatchStatus::RetryDeferred &&
			game.commands().size() == 1 && !IsJa2TacticalWorldIntegrityValid(),
			"post-mutation failure poisons the world and never reports Applied");
		CHECK(copyFailure ? injectedFailures == 1 && pocket.usItem == COMBAT_KNIFE :
			hand.usItem == FIRSTAIDKIT && actor.animationPlayback().surface() == INVALID_ANIMATION_SURFACE,
			"fault occurred inside a genuinely mutating native swap or equipment continuation");
		const INT16 remainingAP = actor.actionPoints().current();
		BeginSimulationCommandFrameBudget(++frame, 8);
		const auto retried = ExecuteSimulationCommandsThrough(game.runtime().simulationTicks().completedTickSequence(), 8);
		bool foundDiscarded = false;
		for (const auto& record : game.commandJournal().snapshot())
			if (record.sequence == attempted.sequence)
			{
				CHECK(record.status != CommandJournalStatus::Applied, "failed parent has no Applied journal entry");
				foundDiscarded |= record.status == CommandJournalStatus::Discarded;
			}
		CHECK(retried.discarded == 1 && retried.applied == 0 && game.commands().empty() &&
			foundDiscarded && actor.actionPoints().current() == remainingAP,
			"invalid-integrity retry discards without repeating the copy or AP charge");
		cleanup();
		return failures == 0 ? 0 : 1;
	}

	if (missingLight)
	{
		Item[NIGHTGOGGLES].usItemClass = IC_FACE;
		MakeObject(pocket, NIGHTGOGGLES, 1, 83);
		actor.position().worldXInt() = static_cast<INT16>((actor.position().gridNo() % WORLD_COLS) * CELL_X_SIZE);
		actor.position().worldYInt() = static_cast<INT16>((actor.position().gridNo() / WORLD_COLS) * CELL_Y_SIZE);
		ubAmbientLightLevel = MIN_AMB_LEVEL_FOR_MERC_LIGHTS;
		gGameSettings.fOptions[TOPTION_MERC_CASTS_LIGHT] = TRUE;
		// Exhaust the real native sprite allocator before it can load a light
		// template. No fabricated production hook or installed assets needed.
		for (auto& light : LightSprites) light.uiFlags = LIGHT_SPR_ACTIVE;
		const auto faceObject = CaptureInventorySwapObjectState(id, BIGPOCK1POS);
		CHECK(PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HEAD1POS, command),
			"face swap can prepare before a genuinely exhausted native light allocation");
		const auto beforeAP = actor.actionPoints().current();
		const auto attempted = dispatch(command);
		CHECK(attempted.status == SimulationCommandDispatchStatus::RetryDeferred &&
			!IsJa2TacticalWorldIntegrityValid() && game.commands().size() == 1 &&
			CaptureInventorySwapObjectState(id, HEAD1POS) == faceObject && !pocket.exists() &&
			actor.actionPoints().current() == beforeAP && !actor.renderState().hasLightSprite(),
			"required-light allocation failure after an exact face swap poisons instead of reporting Applied or charging AP");
		BeginSimulationCommandFrameBudget(++frame, 8);
		const auto retry = ExecuteSimulationCommandsThrough(game.runtime().simulationTicks().completedTickSequence(), 8);
		CHECK(retry.discarded == 1 && retry.applied == 0 && game.commands().empty() &&
			CaptureInventorySwapObjectState(id, HEAD1POS) == faceObject && !pocket.exists() &&
			actor.actionPoints().current() == beforeAP,
			"failed light continuation cannot replay the swap or spend AP on retry");
		for (const auto& record : game.commandJournal().snapshot())
			if (record.sequence == attempted.sequence)
				CHECK(record.status == CommandJournalStatus::Discarded, "failed lighting parent has no Applied journal record");
		for (auto& light : LightSprites) light.uiFlags = 0;
		cleanup(); return failures ? 1 : 0;
	}

	// Equipment effects must never replace an active traversal or queued native
	// continuation, including work that appears after a command was prepared.
	const auto idleIntent = actor.animationIntent();
	const auto idleActivity = actor.animationActivity();
	const auto idleMovement = actor.movement();
	const auto idlePath = actor.pathing();
	const auto idleSchedule = actor.schedule();
	const auto idlePending = actor.pendingAction();
	const auto idleFire = actor.fireControl();
	const auto idleFlags = actor.status().flags();
	const auto idleDelayedDamage = actor.runtime().pendingAction.delayedDamage;
	const auto pendingState = [&] {
		std::array<UINT16, MAX_PATH_LIST_SIZE> path{};
		std::copy_n(actor.pathing().path(), path.size(), path.begin());
		return std::make_tuple(actor.animationPlayback().state(), actor.animationIntent().pendingAnimation(),
			actor.animationIntent().secondaryPendingAnimation(), actor.animationIntent().pendingStance(),
			actor.animationIntent().pendingDirection(), actor.pathing().desiredDirection(), actor.animationIntent().continuationMode(),
			actor.animationIntent().stopPendingNextTile(), actor.animationActivity().turningToShoot(),
			actor.animationActivity().turningUntilDone(), actor.animationActivity().turningFromProneMode(),
			actor.animationActivity().hitPhase(), actor.animationActivity().paused(),
			actor.schedule().id(), actor.schedule().doorOpenPhase(), actor.schedule().doorGrid(),
			actor.movement().delayCounter(), actor.movement().continuedPathValid(), actor.movement().paused(),
			actor.pathing().pathIndex(), actor.pathing().pathSize(), actor.pathing().finalDestinationGrid(), path,
			actor.pendingAction().action(), actor.status().flags(), actor.fireControl().bulletsLeft(),
			static_cast<bool>(actor.runtime().pendingAction.delayedDamage));
	};
	// The same real admission is observed both with diagnostics absent and enabled.
	// Faults remain test-only; neither path may mutate inventory, AP, native pending
	// work, the authority ledger, the journal, or the simulation RNG/epoch.
	DedicatedCoopTacticalJa2LiveState liveState(game);
	const auto diagnosticState = [&] {
		std::array<std::uint64_t, NUM_INV_SLOTS> objects{};
		for (std::size_t slot = 0; slot < objects.size(); ++slot)
			objects[slot] = CaptureInventorySwapObjectState(id, static_cast<std::uint8_t>(slot));
		CoopSession::CoopOwnerInventorySnapshot privateView;
		const bool captured = liveState.captureInventory(id, worldIdentity.worldGeneration, privateView);
		return std::make_tuple(objects, captured, privateView, pendingState(),
			actor.position().gridNo(), actor.position().level(), actor.position().direction(),
			actor.animationPlayback().surface(), actor.actionPoints().current(), actor.vitals().health(),
			actor.vitals().breath(), actor.service().hasPartner(), actor.service().hasProviders(),
			game.commands().size(), game.commandJournal().size(), IsJa2TacticalWorldIntegrityValid(),
			campaignRandom->checkpoint(), campaignRandom->consumptionEpoch());
	};
	const auto commandState = [](const SwapInventorySlotsCommand& value) {
		return std::make_tuple(value.soldier, value.sourceSlot, value.destinationSlot,
			value.expectedWorldGeneration, value.expectedTurnSerial, value.expectedActorGrid,
			value.expectedActorLevel, value.expectedAnimationState, value.expectedDirection,
			value.expectedActorStateFingerprint, value.sourceStateFingerprint,
			value.destinationStateFingerprint, value.handStateFingerprint,
			value.offhandStateFingerprint, value.expectedActionPointCost, value.source, value.authority);
	};
	const auto checkDiagnostic = [&](auto prepare, bool expectedReady, const char* expectedStage, const char* traceDetail = nullptr) {
		const auto before = diagnosticState();
		SwapInventorySlotsCommand outputs[2];
		outputs[0].expectedWorldGeneration = outputs[1].expectedWorldGeneration = 999;
		const auto sentinel = commandState(outputs[0]);
		for (unsigned enabled = 0; enabled != 2; ++enabled)
		{
			MoveDiagnosticCapture trace(enabled != 0, "JA2_COOP_INVENTORY_DIAGNOSTIC");
			const bool traceValid = trace.valid();
			const bool ready = prepare(outputs[enabled]);
			const std::string output = trace.finish();
			CHECK(traceValid && ready == expectedReady, "diagnostic does not change native admission outcome");
			CHECK(!enabled || !expectedStage ? output.empty() :
				output.find(std::string("[coop-inventory] stage=") + expectedStage + " actor=0:101 ") == 0,
				"default-off trace is silent; enabled trace identifies the actual first failed preflight stage");
			CHECK(!enabled || !traceDetail || output.find(traceDetail) != std::string::npos,
				"multi-valued native modes occupy only their named diagnostic bit");
			CHECK(expectedReady || commandState(outputs[enabled]) == sentinel,
				"rejected traced and untraced preparation leave the complete output sentinel intact");
			CHECK(diagnosticState() == before,
				"traced and untraced preparation preserve all inventory proofs, private ledger, AP, pose, pending work, journal and RNG/epoch");
		}
		CHECK(commandState(outputs[0]) == commandState(outputs[1]),
			"enabled and disabled traces produce identical complete prepared commands");
	};
	const auto prepareNative = [&](SwapInventorySlotsCommand& output) {
		return PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HANDPOS, output);
	};
	checkDiagnostic(prepareNative, true, nullptr);
	actor.pathing().desiredDirection() = EAST;
	checkDiagnostic(prepareNative, false, "resolve.desired_direction");
	actor.pathing().desiredDirection() = SOUTH;
	actor.animationIntent().queueAnimation(HOPFENCE);
	checkDiagnostic(prepareNative, false, "resolve.pose");
	actor.animationIntent().clearPendingAnimations();
	actor.animationActivity().turningFromProneMode() = 2;
	checkDiagnostic(prepareNative, false, "resolve.pose", " activity=8 ");
	actor.animationActivity().turningFromProneMode() = 0;
	actor.fireControl().reloading() = 2;
	checkDiagnostic(prepareNative, false, "resolve.pose", " other=64\n");
	actor.fireControl().reloading() = FALSE;
	gAnimSurfaceDatabase[0].hVideoObject = nullptr;
	checkDiagnostic(prepareNative, false, "resolve.surface_unloaded");
	gAnimSurfaceDatabase[0].hVideoObject = &video;
	pocket.ubNumberOfObjects += 1;
	checkDiagnostic(prepareNative, false, "prepare.source_object");
	pocket.ubNumberOfObjects -= 1;
	checkDiagnostic([&](SwapInventorySlotsCommand& output) {
		return PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HELMETPOS, output);
	}, false, "resolve.placement");
	actor.actionPoints().current() = 0;
	checkDiagnostic(prepareNative, false, "prepare.cost");
	actor.actionPoints().current() = 20;
	CoopSession::CoopOwnerInventorySnapshot diagnosticPrivate;
	CHECK(liveState.captureInventory(id, worldIdentity.worldGeneration, diagnosticPrivate), "real adapter private revision available");
	checkDiagnostic([&](SwapInventorySlotsCommand& output) {
		return liveState.prepareSwapInventorySlots(id, BIGPOCK1POS, HANDPOS,
			diagnosticPrivate.inventoryRevision + 1, output);
	}, false, "admission.revision");
	actor.pathing().desiredDirection() = EAST;
	checkDiagnostic([&](SwapInventorySlotsCommand& output) {
		return liveState.prepareSwapInventorySlots(id, BIGPOCK1POS, HANDPOS,
			diagnosticPrivate.inventoryRevision, output);
	}, false, "resolve.desired_direction");
	actor.pathing().desiredDirection() = SOUTH;
	checkDiagnostic([&](SwapInventorySlotsCommand& output) {
		return liveState.prepareSwapInventorySlots(id, BIGPOCK1POS, HANDPOS,
			diagnosticPrivate.inventoryRevision, output);
	}, true, nullptr);

	const auto rejectsBusyState = [&](auto makeBusy, const char* message) {
		SwapInventorySlotsCommand retained;
		if (!PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HANDPOS, retained))
		{
			CHECK(false, "ordinary idle state prepares before pending-work regression");
			return false;
		}
		makeBusy();
		const auto pending = pendingState();
		const auto sourceObject = CaptureInventorySwapObjectState(id, BIGPOCK1POS);
		const auto destinationObject = CaptureInventorySwapObjectState(id, HANDPOS);
		const INT16 beforeAP = actor.actionPoints().current();
		SwapInventorySlotsCommand unchanged; unchanged.expectedWorldGeneration = 999;
		const bool rejected = !PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HANDPOS, unchanged);
		const auto executed = dispatch(retained);
		const bool intact = rejected && unchanged.expectedWorldGeneration == 999 &&
			executed.status == SimulationCommandDispatchStatus::Discarded && game.commands().empty() &&
			pendingState() == pending && actor.actionPoints().current() == beforeAP &&
			CaptureInventorySwapObjectState(id, BIGPOCK1POS) == sourceObject &&
			CaptureInventorySwapObjectState(id, HANDPOS) == destinationObject && IsJa2TacticalWorldIntegrityValid();
		CHECK(intact, message);
		actor.animationPlayback().state() = CROUCHING;
		actor.animationIntent() = idleIntent; actor.animationActivity() = idleActivity;
		actor.movement() = idleMovement; actor.pathing() = idlePath; actor.schedule() = idleSchedule;
		actor.pendingAction() = idlePending; actor.fireControl() = idleFire;
		actor.status().flags() = idleFlags; actor.runtime().pendingAction.delayedDamage = idleDelayedDamage;
		return intact;
	};
	CHECK((gAnimControl[HOPFENCE].uiFlags & ANIM_STATIONARY) != 0,
		"actual native HOPFENCE is stationary and requires an explicit idle-pose whitelist");
	if (!rejectsBusyState([&] { actor.animationPlayback().state() = HOPFENCE; },
			"active native HOPFENCE rejects preparation and retained execution without changing objects/AP") ||
		!rejectsBusyState([&] { actor.animationIntent().queueAnimation(HOPFENCE); }, "pending HOPFENCE is preserved") ||
		!rejectsBusyState([&] { actor.animationIntent().queueSecondaryAnimation(HOPFENCE); }, "secondary traversal is preserved") ||
		!rejectsBusyState([&] { actor.animationIntent().queueStance(ANIM_PRONE); }, "pending stance is preserved") ||
		!rejectsBusyState([&] { actor.animationIntent().queueDirection(EAST); }, "pending direction is preserved") ||
		!rejectsBusyState([&] { actor.pathing().desiredDirection() = EAST; }, "native desired facing is preserved without queued direction") ||
		!rejectsBusyState([&] { actor.animationIntent().continueAfterStance(); }, "stance continuation is preserved") ||
		!rejectsBusyState([&] { actor.animationIntent().requestStopAtNextTile(); }, "pending tile stop is preserved") ||
		!rejectsBusyState([&] { actor.animationActivity().turningToShoot() = TRUE; }, "pending shooting turn is preserved") ||
		!rejectsBusyState([&] { actor.animationActivity().turningUntilDone() = TRUE; }, "native turn is preserved") ||
		!rejectsBusyState([&] { actor.animationActivity().turningFromProneMode() = 1; }, "prone turn is preserved") ||
		!rejectsBusyState([&] { actor.animationActivity().hitPhase() = 1; }, "hit recovery is preserved") ||
		!rejectsBusyState([&] { actor.animationActivity().paused() = TRUE; }, "paused native animation is preserved") ||
		!rejectsBusyState([&] { actor.schedule().id() = 1; }, "assigned native schedule is preserved") ||
		!rejectsBusyState([&] { actor.schedule().beginDoorContinuation(actor.position().gridNo()+1); }, "scheduled door continuation is preserved") ||
		!rejectsBusyState([&] { actor.animationPlayback().state() = WALKING; actor.pathing().pathSize() = 1; actor.pathing().pathIndex() = 0; },
			"the route of a merc who walks is preserved") ||
		!rejectsBusyState([&] { actor.animationPlayback().state() = WALKING; actor.pathing().pathSize() = actor.pathing().pathIndex() = 1;
			actor.pathing().finalDestinationGrid() = actor.position().gridNo()+1; }, "a walk between two parts of its route is preserved") ||
		!rejectsBusyState([&] { actor.movement().waitForGrid(actor.position().gridNo()+1, 1); actor.animationIntent().queueAnimation(WALKING); },
			"a merc who walks on after a wait is not held") ||
		!rejectsBusyState([&] { actor.movement().waitForGrid(actor.position().gridNo()+1, 1); actor.animationPlayback().state() = WALKING; },
			"nor one who waits in a stride") ||
		!rejectsBusyState([&] { actor.movement().setContinuedPath(actor.position().gridNo()+1); }, "continued route is preserved") ||
		!rejectsBusyState([&] { actor.animationPlayback().state() = WALKING; actor.movement().paused() = TRUE; actor.pathing().pathSize() = 1; actor.pathing().pathIndex() = 0; },
			"paused movement with route left is preserved") ||
		!rejectsBusyState([&] { actor.pendingAction().begin(1); }, "pending native action is preserved") ||
		!rejectsBusyState([&] { actor.status().flags() |= SOLDIER_LOCKPENDINGACTIONCOUNTER; }, "pending-action lock is preserved") ||
		!rejectsBusyState([&] { actor.fireControl().bulletsLeft() = 1; }, "pending bullets are preserved") ||
		!rejectsBusyState([&] { actor.runtime().pendingAction.delayedDamage = [] {}; }, "delayed native damage is preserved"))
	{
		cleanup(); return 1;
	}
	// A pause left from a finished route is stale (stock's next walk lifts it
	// before its first step): the swap still prepares.
	{
		actor.movement().paused() = TRUE;
		SwapInventorySlotsCommand stale;
		CHECK(PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HANDPOS, stale),
			"a stale movement pause from a finished route does not hold the swap");
		actor.movement() = idleMovement;
	}

	// So does one who stands and waits until the next tile of their way is free, and the
	// way stays theirs.
	{
		actor.movement().waitForGrid(actor.position().gridNo()+1, 1);
		actor.pathing().pathSize() = 3; actor.pathing().pathIndex() = 1;
		actor.pathing().finalDestinationGrid() = actor.position().gridNo()+2;
		SwapInventorySlotsCommand waiting;
		CHECK(PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HANDPOS, waiting) && actor.movement().delayed() &&
			actor.pathing().pathSize() == 3, "a wait for the next tile does not hold the swap");
		actor.movement() = idleMovement; actor.pathing() = idlePath;
	}

	const auto original = CaptureInventorySwapObjectState(id, BIGPOCK1POS);
	const std::size_t recordsBefore = game.commandJournal().size();
	const auto equipped = dispatch(command);
	CHECK(equipped.status == SimulationCommandDispatchStatus::Applied && game.commands().empty() &&
		game.commandJournal().size() == recordsBefore + 1 && actor.actionPoints().current() == 15 &&
		CaptureInventorySwapObjectState(id, HANDPOS) == original && !pocket.exists() &&
		IsJa2TacticalWorldIntegrityValid(), "one retained parent equips kit, preserves object and charges AP once, with no child commands");
	CHECK(hand[0]->data.sRepairThreshold == 79 && hand[0]->data.sObjectFlag == 0x1020304050607080ULL &&
		hand[0]->data.bTemperature == 12.5f && hand[0]->attachments.size() == 4 && hand.ubMission == 7,
		"complete moved object retains common fields and empty NAS layout");
	SwapInventorySlotsCommand unequip;
	CHECK(PrepareSwapInventorySlotsCommand(id, HANDPOS, BIGPOCK1POS, unequip), "kit can be unequipped");
	CHECK(dispatch(unequip).status == SimulationCommandDispatchStatus::Applied &&
		actor.actionPoints().current() == 10 && CaptureInventorySwapObjectState(id, BIGPOCK1POS) == original,
		"reverse operation moves exactly the original kit back");

	CHECK(PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HANDPOS, command), "prepare stale-object case");
	pocket[0]->data.sObjectFlag ^= 1;
	CHECK(dispatch(command).status == SimulationCommandDispatchStatus::Discarded && !hand.exists() &&
		actor.actionPoints().current() == 10 && IsJa2TacticalWorldIntegrityValid(), "same item/count but changed metadata rejects without effects");
	pocket[0]->data.sObjectFlag ^= 1;
	CHECK(PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HANDPOS, command), "prepare AP-drift case");
	actor.actionPoints().current() = 9;
	CHECK(dispatch(command).status == SimulationCommandDispatchStatus::Discarded && !hand.exists() &&
		actor.actionPoints().current() == 9, "exact actor AP drift rejects without deduction");
	actor.actionPoints().current() = 20;
	SwapInventorySlotsCommand sentinel; sentinel.expectedWorldGeneration = 999;
	pocket[0]->data.bTrap = 1;
	CHECK(!PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HANDPOS, sentinel) &&
		sentinel.expectedWorldGeneration == 999 && CaptureInventorySwapObjectState(id, BIGPOCK1POS) == 0,
		"trapped state is unsupported and rejection leaves output untouched");
	pocket[0]->data.bTrap = 0;
	MakeObject(pocket[0]->attachments.front(), COMBAT_KNIFE, 1, 80);
	CHECK(CaptureInventorySwapObjectState(id, BIGPOCK1POS) != 0, "an ordinary attachment travels with an ordinary stack");
	MakeObject(pocket[0]->attachments.front(), DEFAULT_VEST, 1, 80);
	pocket[0]->attachments.front()[0]->data.bTrap = 1;
	CHECK(!PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HANDPOS, sentinel),
		"an attachment that is not ordinary itself rejects without implicit graph operations");
	pocket[0]->attachments.front().initialize();
	// As with stock's cursor: the hand takes what it holds of a stack, the rest stays.
	const OBJECTTYPE oneKit = pocket;
	pocket.ubNumberOfObjects = 3; pocket.objectStack.resize(3);
	for (int kit = 0; kit < 3; ++kit) pocket[kit]->data.objectStatus = static_cast<INT16>(90 - kit);
	CHECK(PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HANDPOS, command) &&
		dispatch(command).status == SimulationCommandDispatchStatus::Applied &&
		hand.usItem == FIRSTAIDKIT && hand.ubNumberOfObjects == 1 && hand.objectStack.size() == 1 && hand[0]->data.objectStatus == 90 &&
		pocket.usItem == FIRSTAIDKIT && pocket.ubNumberOfObjects == 2 && pocket.objectStack.size() == 2 &&
		pocket[0]->data.objectStatus == 89 && IsJa2TacticalWorldIntegrityValid(), "one of three kits goes to the hand");
	CHECK(!PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HANDPOS, sentinel), "a hand that holds one takes no part of a stack");
	hand.initialize(); pocket = oneKit; actor.actionPoints().current() = 20;
	actor.service().beginProvidingTo(SoldierID{1});
	CHECK(!PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HANDPOS, sentinel), "active medical service cannot be silently cancelled by inventory");
	actor.service().finishProviding();
	CHECK(!PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, BIGPOCK1POS, sentinel) &&
		!PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, VESTPOCKPOS, sentinel), "same slot and worn LBE editing are unsupported");
	CHECK(PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HANDPOS, command), "prepare exact identity rejection");
	command.soldier.incarnation += 1;
	CHECK(dispatch(command).status != SimulationCommandDispatchStatus::Applied && !hand.exists() &&
		actor.actionPoints().current() == 20, "reused slot incarnation cannot mutate the live actor");
	MakeObject(actor.inventory()[SECONDHANDPOS], COMBAT_KNIFE, 1, 80);
	Item[FIRSTAIDKIT].usItemFlag |= ITEM_twohanded;
	CHECK(!PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HANDPOS, sentinel) &&
		actor.inventory()[SECONDHANDPOS].usItem == COMBAT_KNIFE && !hand.exists(),
		"two-handed result cannot silently relocate an occupied offhand");
	Item[FIRSTAIDKIT].usItemFlag &= ~ITEM_twohanded;
	actor.inventory()[SECONDHANDPOS].initialize();
	actor.actionPoints().current() = 4;
	CHECK(!PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HANDPOS, sentinel) && !hand.exists(),
		"insufficient native inventory AP fails before copying");
	actor.actionPoints().current() = 20;
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, ENEMY_TEAM, 0);
	CHECK(!PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HANDPOS, sentinel) &&
		CaptureInventorySwapObjectState(id, BIGPOCK1POS) == original,
		"object capture remains readable during enemy turn but authority swap is gated");
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);

	// Armed mercs settle into stationary aim poses after combat movement and
	// Stop. Stock inventory accepts them and its hand refresh handles the
	// raised weapon; raise, fire and lower transitions stay rejected.
	{
		for (UINT16 aim : {UINT16(AIM_RIFLE_STAND), UINT16(AIM_RIFLE_CROUCH), UINT16(LOWER_RIFLE)})
		{
			gubAnimSurfaceIndex[REGMALE][aim] = 0;
			gubAnimSurfaceItemSubIndex[REGMALE][aim] = INVALID_ANIMATION;
		}
		CHECK((gAnimControl[AIM_RIFLE_CROUCH].uiFlags & (ANIM_FIREREADY | ANIM_STATIONARY)) ==
				(ANIM_FIREREADY | ANIM_STATIONARY) &&
			(gAnimControl[AIM_RIFLE_STAND].uiFlags & (ANIM_FIREREADY | ANIM_STATIONARY)) ==
				(ANIM_FIREREADY | ANIM_STATIONARY),
			"native aim poses are stationary and fire-ready");
		actor.animationPlayback().state() = AIM_RIFLE_CROUCH;
		SwapInventorySlotsCommand aimed;
		const bool crouchedReady = PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HANDPOS, aimed);
		CHECK(crouchedReady && aimed.expectedAnimationState == AIM_RIFLE_CROUCH && aimed.expectedActionPointCost == 5,
			"crouched aim pose prepares the kit equip with the stock inventory cost");
		CHECK(crouchedReady && dispatch(aimed).status == SimulationCommandDispatchStatus::Applied &&
			CaptureInventorySwapObjectState(id, HANDPOS) == original && !pocket.exists() &&
			actor.actionPoints().current() == 15 &&
			gAnimControl[actor.animationPlayback().state()].ubEndHeight == ANIM_CROUCH &&
			IsJa2TacticalWorldIntegrityValid(),
			"kit equips from crouched aim, keeps the crouch height and charges AP once");
		actor.animationPlayback().state() = AIM_RIFLE_CROUCH;
		actor.animationIntent() = idleIntent; actor.animationActivity() = idleActivity;
		CHECK(PrepareSwapInventorySlotsCommand(id, HANDPOS, BIGPOCK1POS, aimed) &&
			dispatch(aimed).status == SimulationCommandDispatchStatus::Applied &&
			CaptureInventorySwapObjectState(id, BIGPOCK1POS) == original && !hand.exists() &&
			actor.actionPoints().current() == 10,
			"kit unequips from crouched aim back to the original pocket");

		// Spider's case: a raised rifle is replaced by the kit while standing.
		// The stock hand refresh lowers the rifle natively.
		Item[AK74].usItemClass = IC_GUN;
		Item[AK74].ubPerPocket = 1;
		Item[AK74].usItemFlag |= ITEM_twohanded;
		MakeObject(hand, AK74, 1, 90);
		const auto rifle = CaptureInventorySwapObjectState(id, HANDPOS);
		actor.animationPlayback().state() = AIM_RIFLE_STAND;
		actor.animationIntent() = idleIntent; actor.animationActivity() = idleActivity;
		actor.actionPoints().current() = 20;
		const bool standingReady = rifle != 0 && PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HANDPOS, aimed);
		CHECK(standingReady && aimed.expectedAnimationState == AIM_RIFLE_STAND,
			"standing rifle aim prepares a rifle-for-kit swap");
		CHECK(standingReady && dispatch(aimed).status == SimulationCommandDispatchStatus::Applied &&
			CaptureInventorySwapObjectState(id, HANDPOS) == original &&
			CaptureInventorySwapObjectState(id, BIGPOCK1POS) == rifle &&
			actor.animationPlayback().state() == LOWER_RIFLE && IsJa2TacticalWorldIntegrityValid(),
			"rifle-for-kit swap from standing aim lowers the rifle through the native hand refresh");

		// After a punch, a kick or a stab, or with a weapon at the hip: the hand
		// refresh lowers that pose too when the hand's item changes.
		const UINT16 heldUp[] = {PUNCH_BREATH, NINJA_BREATH, KNIFE_BREATH, AIM_ALTERNATIVE_STAND};
		for (UINT16 pose : heldUp)
		{
			gubAnimSurfaceIndex[REGMALE][pose] = 0;
			gubAnimSurfaceItemSubIndex[REGMALE][pose] = INVALID_ANIMATION;
		}
		const UINT16 retainedEmptyHandStand = gusNothingBreath[REGMALE];
		gusNothingBreath[REGMALE] = 0; // what stands at ease without a gun in the hand
		for (UINT16 pose : heldUp)
			for (const auto [from, into] : {std::pair{HANDPOS, BIGPOCK2POS}, std::pair{BIGPOCK2POS, HANDPOS}})
			{
				actor.animationPlayback().state() = pose;
				actor.animationIntent() = idleIntent; actor.animationActivity() = idleActivity;
				actor.actionPoints().current() = 20;
				CHECK(PrepareSwapInventorySlotsCommand(id, from, into, aimed) && aimed.expectedAnimationState == pose &&
					dispatch(aimed).status == SimulationCommandDispatchStatus::Applied &&
					CaptureInventorySwapObjectState(id, into) == original && IsJa2TacticalWorldIntegrityValid(),
					"a merc who just struck takes an item out of the hand and into it");
				CHECK(actor.animationPlayback().state() == STANDING && !actor.animationIntent().hasPendingAnimation(),
					"and stands at ease with the other item in the hand");
			}

		// A merc halted on the way in a battle (an enemy came into sight, the
		// points ran out) may change what they hold, in the moving pose or an
		// idle one. What is left of the walk stays as it was.
		gubAnimSurfaceIndex[REGMALE][WALKING] = 0;
		gubAnimSurfaceItemSubIndex[REGMALE][WALKING] = INVALID_ANIMATION;
		const UINT32 retainedTacticalFlags = gTacticalStatus.uiFlags;
		gTacticalStatus.uiFlags |= TURNBASED | INCOMBAT;
		for (const UINT16 pose : {UINT16(WALKING), UINT16(STANDING)})
			for (const auto [from, into] : {std::pair{HANDPOS, BIGPOCK2POS}, std::pair{BIGPOCK2POS, HANDPOS}})
			{
				const auto onTheWay = [&](bool halted) {
					actor.animationPlayback().state() = pose;
					actor.animationIntent() = idleIntent; actor.animationActivity() = idleActivity;
					actor.actionPoints().current() = 20;
					actor.movement() = idleMovement; actor.pathing() = idlePath;
					actor.pathing().pathSize() = 4; actor.pathing().pathIndex() = 1;
					actor.pathing().finalDestinationGrid() = actor.position().gridNo() + 3;
					actor.movement().setOutOfActionPoints(halted);
				};
				SwapInventorySlotsCommand halfway;
				onTheWay(false);
				CHECK(pose == STANDING || !PrepareSwapInventorySlotsCommand(id, from, into, halfway),
					"a merc who still walks finishes the walk first");
				onTheWay(true);
				CHECK(PrepareSwapInventorySlotsCommand(id, from, into, halfway) && halfway.expectedAnimationState == pose &&
					dispatch(halfway).status == SimulationCommandDispatchStatus::Applied &&
					CaptureInventorySwapObjectState(id, into) == original && IsJa2TacticalWorldIntegrityValid(),
					"a merc halted on the way takes an item out of the hand and into it");
				CHECK(actor.pathing().pathIndex() == 1 && actor.pathing().pathSize() == 4 &&
					actor.pathing().finalDestinationGrid() == actor.position().gridNo() + 3,
					"and what is left of the walk is as it was");
			}
		gTacticalStatus.uiFlags = retainedTacticalFlags;
		actor.movement() = idleMovement; actor.pathing() = idlePath;
		gusNothingBreath[REGMALE] = retainedEmptyHandStand;

		// Unsettled fire-ready and weapon transitions are still not idle.
		SwapInventorySlotsCommand transitional; transitional.expectedWorldGeneration = 999;
		for (UINT16 busy : {UINT16(READY_RIFLE_STAND), UINT16(SHOOT_RIFLE_STAND), UINT16(END_RIFLE_STAND),
				UINT16(LOWER_RIFLE), UINT16(RAISE_RIFLE)})
		{
			actor.animationPlayback().state() = busy;
			actor.animationIntent() = idleIntent; actor.animationActivity() = idleActivity;
			CHECK(!PrepareSwapInventorySlotsCommand(id, HANDPOS, BIGPOCK1POS, transitional) &&
				transitional.expectedWorldGeneration == 999 &&
				CaptureInventorySwapObjectState(id, HANDPOS) == original,
				"weapon raise, fire, end and lower transitions reject without effects");
		}
		std::swap(hand, pocket);
		hand.initialize();
		actor.animationPlayback().state() = CROUCHING;
		actor.animationIntent() = idleIntent; actor.animationActivity() = idleActivity;
		actor.movement() = idleMovement; actor.pathing() = idlePath;
		actor.actionPoints().current() = 20;
		CHECK(CaptureInventorySwapObjectState(id, BIGPOCK1POS) == original && !hand.exists(),
			"aim-pose regression restores the original kit pocket and empty hand");
	}

	// Spider's purchased kit arrives beside an ordinary offhand canteen. The
	// unchanged canteen must have an exact native proof without inventing water
	// points or treating its first-status union as equipment condition.
	{
		OBJECTTYPE& offhand = actor.inventory()[SECONDHANDPOS];
		OBJECTTYPE& spare = actor.inventory()[BIGPOCK2POS];
		Item[CANTEEN].usItemClass = IC_MISC;
		Item[CANTEEN].ubPerPocket = 2;
		MakeObject(offhand, CANTEEN, 1, 63);
		offhand.ubMission = 9;
		offhand.fFlags = OBJECT_MODIFIED;
		offhand[0]->data.bTemperature = 31.25f;
		offhand[0]->data.sObjectFlag = 0x123456789ABCDEF0ULL;
		offhand[0]->attachments.resize(2);
		const auto canteen = CaptureInventorySwapObjectState(id, SECONDHANDPOS);
		CoopSession::CoopOwnerInventorySnapshot miscView;
		CHECK(canteen != 0 && inventoryAuthority.capture(id, worldIdentity.worldGeneration, miscView) &&
			miscView.slots[SECONDHANDPOS].item == CANTEEN &&
			miscView.slots[SECONDHANDPOS].support == CoopSession::CoopInventorySlotSupport::OrdinarySwappable &&
			miscView.slots[SECONDHANDPOS].statusKind == CoopSession::CoopInventoryStatusKind::Unknown &&
			miscView.slots[SECONDHANDPOS].firstCondition == 63 && miscView.slots[SECONDHANDPOS].resourceTotal == 0,
			"plain canteen has an exact swappable owner summary with no invented resource metric");
		const bool ready = PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HANDPOS, command);
		CHECK(ready, "medical kit equips with an unchanged ordinary canteen in offhand");
		if (!ready) { cleanup(); return 1; }
		CHECK(dispatch(command).status == SimulationCommandDispatchStatus::Applied &&
			CaptureInventorySwapObjectState(id, HANDPOS) == original && !pocket.exists() &&
			CaptureInventorySwapObjectState(id, SECONDHANDPOS) == canteen && actor.actionPoints().current() == 15,
			"medical equip preserves the entire unrelated canteen and charges AP once");
		CHECK(PrepareSwapInventorySlotsCommand(id, HANDPOS, BIGPOCK1POS, command) &&
			dispatch(command).status == SimulationCommandDispatchStatus::Applied &&
			CaptureInventorySwapObjectState(id, BIGPOCK1POS) == original && !hand.exists() &&
			CaptureInventorySwapObjectState(id, SECONDHANDPOS) == canteen && actor.actionPoints().current() == 10,
			"medical unequip also preserves the exact canteen");
		CHECK(PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HANDPOS, command), "prepare unchanged-misc proof drift");
		offhand[0]->data.sObjectFlag ^= 1;
		CHECK(dispatch(command).status == SimulationCommandDispatchStatus::Discarded && !hand.exists() &&
			CaptureInventorySwapObjectState(id, BIGPOCK1POS) == original && actor.actionPoints().current() == 10,
			"changed offhand misc metadata rejects the retained medical equip without effects");
		offhand[0]->data.sObjectFlag ^= 1;
		CHECK(PrepareSwapInventorySlotsCommand(id, SECONDHANDPOS, BIGPOCK2POS, command) &&
			dispatch(command).status == SimulationCommandDispatchStatus::Applied && !offhand.exists() &&
			CaptureInventorySwapObjectState(id, BIGPOCK2POS) == canteen && actor.actionPoints().current() == 5,
			"ordinary canteen can be stowed through the same checked native equipment path");
		CHECK(PrepareSwapInventorySlotsCommand(id, BIGPOCK2POS, SECONDHANDPOS, command) &&
			dispatch(command).status == SimulationCommandDispatchStatus::Applied && !spare.exists() &&
			CaptureInventorySwapObjectState(id, SECONDHANDPOS) == canteen && actor.actionPoints().current() == 0,
			"canteen stow and restore conserve exact metadata and native AP");
		actor.actionPoints().current() = 20;
		offhand[0]->data.bTrap = 1;
		CHECK(!PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HANDPOS, sentinel) &&
			CaptureInventorySwapObjectState(id, SECONDHANDPOS) == 0, "trapped misc remains unsupported");
		offhand[0]->data.bTrap = 0;
		offhand.fFlags |= OBJECT_ARMED_BOMB;
		CHECK(CaptureInventorySwapObjectState(id, SECONDHANDPOS) == 0, "armed misc remains unsupported");
		offhand.fFlags &= ~OBJECT_ARMED_BOMB;
		MakeObject(offhand[0]->attachments.front(), COMBAT_KNIFE, 1, 80);
		CHECK(CaptureInventorySwapObjectState(id, SECONDHANDPOS) != 0, "misc with an ordinary attachment is ordinary");
		MakeObject(offhand[0]->attachments.front(), DEFAULT_VEST, 1, 80);
		offhand[0]->attachments.front()[0]->data.bTrap = 1;
		CHECK(CaptureInventorySwapObjectState(id, SECONDHANDPOS) == 0, "misc with an unsupported attachment remains unsupported");
		offhand[0]->attachments.front().initialize();
		offhand[0]->data.gun.ubGunAmmoType = UINT8_MAX;
		CHECK(CaptureInventorySwapObjectState(id, SECONDHANDPOS) == 0, "active-LBE alias cannot masquerade as misc");
		offhand[0]->data.gun.ubGunAmmoType = 0;
		offhand[0]->data.gun.usGunAmmoItem = 1;
		CHECK(CaptureInventorySwapObjectState(id, SECONDHANDPOS) == 0, "alternate union payload cannot masquerade as misc");
		offhand[0]->data.gun.usGunAmmoItem = 0;
		CHECK(CaptureInventorySwapObjectState(id, SECONDHANDPOS) == canteen, "negative misc cases restore exact unchanged storage");
		for (UINT16 marker : {UINT16(SWITCH), UINT16(ACTION_ITEM), UINT16(OWNERSHIP)})
		{
			const auto oldClass = Item[marker].usItemClass;
			Item[marker].usItemClass = IC_MISC;
			MakeObject(offhand, marker, 1, 100);
			CHECK(CaptureInventorySwapObjectState(id, SECONDHANDPOS) == 0,
				"world control markers are never ordinary inventory even with a misc class and empty payload");
			Item[marker].usItemClass = oldClass;
		}
		offhand.initialize();
		CHECK(!hand.exists() && !spare.exists() && CaptureInventorySwapObjectState(id, BIGPOCK1POS) == original,
			"misc regression leaves the original kit and other slots intact");
	}

	// Ordinary armour and face gear reuse the same retained swap and native
	// placement/AP rules. Only the two named slots may exchange objects.
	{
		OBJECTTYPE retainedPocket;
		std::swap(pocket, retainedPocket);
		APBPConstants[AP_INV_TO_EQUIPMENT] = 7; APBPConstants[AP_INV_FROM_EQUIPMENT] = 6;
		APBPConstants[AP_INV_TO_FACE] = 5; APBPConstants[AP_INV_FROM_FACE] = 4;
		const auto oldAmbient = ubAmbientLightLevel;
		const auto oldCastsLight = gGameSettings.fOptions[TOPTION_MERC_CASTS_LIGHT];
		ubAmbientLightLevel = 0; gGameSettings.fOptions[TOPTION_MERC_CASTS_LIGHT] = TRUE;
		const UINT16 armourItems[] = {STEEL_HELMET, FLAK_JACKET, KEVLAR_LEGGINGS};
		const UINT8 armourSlots[] = {HELMETPOS, VESTPOS, LEGPOS};
		const UINT8 armourClasses[] = {ARMOURCLASS_HELMET, ARMOURCLASS_VEST, ARMOURCLASS_LEGGINGS};
		for (UINT8 index = 0; index < 3; ++index)
		{
			Item[armourItems[index]].usItemClass = IC_ARMOUR;
			Item[armourItems[index]].ubClassIndex = index;
			Item[armourItems[index]].ubPerPocket = 2;
			Armour[index].ubArmourClass = armourClasses[index];
			Armour[index].uiIndex = index;
		}
		for (UINT16 item : {UINT16(NIGHTGOGGLES), UINT16(SUNGOGGLES), UINT16(GASMASK)})
		{ Item[item].usItemClass = IC_FACE; Item[item].ubPerPocket = 2; }
		const auto swapGear = [&](UINT8 from, UINT8 to, const char* message) {
			SwapInventorySlotsCommand prepared;
			const auto fromState = CaptureInventorySwapObjectState(id, from);
			const auto toState = CaptureInventorySwapObjectState(id, to);
			const INT16 expectedCost = static_cast<INT16>(
				(actor.inventory()[from].exists() ? GetInvMovementCost(&actor.inventory()[from], from, to) : 0) +
				(actor.inventory()[to].exists() ? GetInvMovementCost(&actor.inventory()[to], to, from) : 0));
			actor.actionPoints().current() = 100;
			const auto previousRecords = game.commandJournal().size();
			const bool ready = PrepareSwapInventorySlotsCommand(id, from, to, prepared);
			CHECK(ready && prepared.expectedActionPointCost == expectedCost, "equipment cost uses the stock source/destination categories");
			const bool applied = ready && dispatch(prepared).status == SimulationCommandDispatchStatus::Applied;
			CHECK(applied && CaptureInventorySwapObjectState(id, from) == toState &&
				CaptureInventorySwapObjectState(id, to) == fromState && actor.actionPoints().current() == 100 - expectedCost &&
				game.commands().empty() && game.commandJournal().size() == previousRecords + 1 &&
				IsJa2TacticalWorldIntegrityValid(), message);
			return applied;
		};
		for (UINT8 index = 0; index < 3; ++index)
		{
			MakeObject(pocket, armourItems[index], 1, 83);
			pocket[0]->data.sObjectFlag = 0x2000000000000000ULL;
			const auto armourState = CaptureInventorySwapObjectState(id, BIGPOCK1POS);
			CHECK(swapGear(BIGPOCK1POS, armourSlots[index], "native ordinary armour equips into its matching body slot") &&
				swapGear(armourSlots[index], BIGPOCK1POS, "native ordinary armour unequips without autostowing other objects") &&
				CaptureInventorySwapObjectState(id, BIGPOCK1POS) == armourState, "every ordinary armour slot roundtrips exact metadata");
			for (UINT8 wrong : armourSlots)
				if (wrong != armourSlots[index])
					CHECK(!PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, wrong, sentinel), "native armour-class mismatch rejects");
			pocket.ubNumberOfObjects = 2; pocket.objectStack.resize(2);
			CHECK(!PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, armourSlots[index], sentinel),
				"a worn armour slot never splits a multi-object source stack");
			pocket.ubNumberOfObjects = 1; pocket.objectStack.resize(1);
		}
		Item[KEVLAR_LEGGINGS].ubClassIndex = UINT16_MAX;
		CHECK(!PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, LEGPOS, sentinel), "invalid armour table index fails before native lookup");
		Item[KEVLAR_LEGGINGS].ubClassIndex = MAXITEMS;
		CHECK(!PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, LEGPOS, sentinel), "unloaded armour sentinel index cannot masquerade as a body definition");
		Item[KEVLAR_LEGGINGS].ubClassIndex = 2;
		Armour[2].uiIndex = 0;
		CHECK(!PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, LEGPOS, sentinel), "missing native armour definition cannot be inferred from a default class byte");
		Armour[2].uiIndex = 2;
		MakeObject(pocket, FIRSTAIDKIT, 1, 80);
		for (UINT8 slot : {HELMETPOS, VESTPOS, LEGPOS, HEAD1POS, HEAD2POS})
			CHECK(!PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, slot, sentinel), "non-equipment item cannot occupy a worn slot");

		MakeObject(pocket, NIGHTGOGGLES, 1, 84);
		CHECK(swapGear(BIGPOCK1POS, HEAD1POS, "daylight face equip is successful with no unnecessary light allocation") &&
			!actor.renderState().hasLightSprite(), "daylight face continuation is a valid no-op");
		MakeObject(pocket, SUNGOGGLES, 1, 85);
		std::memset(CompatibleFaceItems, 0, sizeof(CompatibleFaceItems));
		const auto firstFace = CaptureInventorySwapObjectState(id, HEAD1POS);
		const auto facePocket = CaptureInventorySwapObjectState(id, BIGPOCK1POS);
		const auto rejectedAP = actor.actionPoints().current();
		CHECK(!PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HEAD2POS, sentinel) &&
			CaptureInventorySwapObjectState(id, HEAD1POS) == firstFace &&
			CaptureInventorySwapObjectState(id, BIGPOCK1POS) == facePocket && actor.actionPoints().current() == rejectedAP,
			"native face compatibility rejects incompatible pair without changing either object or AP");
		CompatibleFaceItems[0][0] = SUNGOGGLES; CompatibleFaceItems[0][1] = NIGHTGOGGLES;
		CompatibleFaceItems[1][0] = NIGHTGOGGLES; CompatibleFaceItems[1][1] = SUNGOGGLES;
		CHECK(PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HEAD2POS, command), "compatible pair prepares");
		actor.inventory()[HEAD1POS][0]->data.sObjectFlag ^= 1;
		CHECK(dispatch(command).status == SimulationCommandDispatchStatus::Discarded && !actor.inventory()[HEAD2POS].exists() &&
			actor.actionPoints().current() == rejectedAP, "changed untouched face metadata invalidates retained pair proof");
		actor.inventory()[HEAD1POS][0]->data.sObjectFlag ^= 1;
		CHECK(swapGear(BIGPOCK1POS, HEAD2POS, "second face slot obeys native compatible-pair admission") &&
			swapGear(HEAD1POS, HEAD2POS, "two occupied face slots are validated as their projected final pair"),
			"compatible face objects swap exactly without an intermediate self-pair or autostow");
		// No light is required when the option is disabled, even at night and
		// even if no native sprite is available to allocate.
		ubAmbientLightLevel = MIN_AMB_LEVEL_FOR_MERC_LIGHTS;
		gGameSettings.fOptions[TOPTION_MERC_CASTS_LIGHT] = FALSE;
		for (auto& light : LightSprites) light.uiFlags = LIGHT_SPR_ACTIVE;
		CHECK(swapGear(HEAD1POS, BIGPOCK1POS, "disabled nighttime personal lighting is a successful equipment no-op") &&
			!actor.renderState().hasLightSprite(), "disabled lighting does not report a false resource failure");
		for (auto& light : LightSprites) light.uiFlags = 0;
		pocket.initialize();
		CHECK(swapGear(HEAD2POS, BIGPOCK1POS, "last face item can be removed with exact AP and metadata"), "face slots return empty");
		pocket.ubNumberOfObjects = 2; pocket.objectStack.resize(2);
		CHECK(!PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HEAD1POS, sentinel), "face slots also require exactly one object");
		pocket.ubNumberOfObjects = 1; pocket.objectStack.resize(1);
		MakeObject(actor.inventory()[HEAD1POS], SUNGOGGLES, 1, 85);
		for (auto& row : CompatibleFaceItems) { row[0] = SUNGOGGLES; row[1] = GASMASK; }
		CHECK(!PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HEAD2POS, sentinel),
			"unterminated native face compatibility data rejects without an unbounded table walk");
		std::memset(CompatibleFaceItems, 0, sizeof(CompatibleFaceItems));
		actor.inventory()[HEAD1POS].initialize(); pocket.initialize();

		// The stock Nails vest preference is preserved without running dialogue.
		actor.identity().profile() = 34;
		MakeObject(actor.inventory()[VESTPOS], LEATHER_JACKET, 1, 86);
		Item[LEATHER_JACKET].usItemClass = IC_ARMOUR; Item[LEATHER_JACKET].ubClassIndex = 1;
		Item[LEATHER_JACKET].usItemFlag2 |= ITEM_leatherjacket;
		CHECK(!PrepareSwapInventorySlotsCommand(id, VESTPOS, BIGPOCK1POS, sentinel), "Nails will not remove his vest");
		MakeObject(pocket, FLAK_JACKET, 1, 87);
		CHECK(!PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, VESTPOS, sentinel), "Nails refuses a non-leather replacement vest");
		MakeObject(pocket, LEATHER_JACKET, 1, 88);
		CHECK(swapGear(BIGPOCK1POS, VESTPOS, "Nails accepts a native leather-jacket replacement without dialogue"),
			"Nails ordinary replacement preserves the stock leather rule");
		actor.identity().profile() = NO_PROFILE;
		actor.inventory()[VESTPOS].initialize(); pocket.initialize();
		for (UINT8 slot : {HELMETPOS, VESTPOS, LEGPOS, HEAD1POS, HEAD2POS})
		{
			CHECK(IsSupportedInventorySwapSlot(slot) && !IsSupportedInventoryTransferSlot(slot) &&
				!IsSupportedAuthoritativePickupPocket(slot) && !IsWornGearSlot(slot),
				"equipment slots broaden neither the exact transfer nor the exact ground pickup");
		}
		std::swap(pocket, retainedPocket);
		actor.actionPoints().current() = 20;
		ubAmbientLightLevel = oldAmbient; gGameSettings.fOptions[TOPTION_MERC_CASTS_LIGHT] = oldCastsLight;
		CHECK(CaptureInventorySwapObjectState(id, BIGPOCK1POS) == original,
			"equipment fixture restores the original ordinary pocket before remaining regressions");
	}

	// Exercise native NIV slot policy with bounded in-memory pocket metadata.
	gGameOptions.ubInventorySystem = INVENTORY_NEW;
	gGameExternalOptions.fInventoryCostsAP = FALSE;
	gGameExternalOptions.guiMaxItemSize = 1;
	LoadBearingEquipment.resize(1);
	LoadBearingEquipment[0].lbePocketIndex.assign(12, 1);
	LBEPocketType.resize(2);
	LBEPocketType[1].ItemCapacityPerSize.assign(2, 4);
	for (UINT16 gear : {UINT16(DEFAULT_CPACK), UINT16(DEFAULT_BPACK), UINT16(DEFAULT_VEST), UINT16(DEFAULT_THIGH)})
	{
		Item[gear].usItemClass = IC_LBEGEAR;
		Item[gear].ubClassIndex = 0;
	}
	MakeObject(actor.inventory()[BIGPOCK3POS], STEEL_HELMET, 1, 91);
	const auto nivHelmet = CaptureInventorySwapObjectState(id, BIGPOCK3POS);
	const auto nivEquipmentAP = actor.actionPoints().current();
	CHECK(PrepareSwapInventorySlotsCommand(id, BIGPOCK3POS, HELMETPOS, command) &&
		command.expectedActionPointCost == 0 && dispatch(command).status == SimulationCommandDispatchStatus::Applied &&
		CaptureInventorySwapObjectState(id, HELMETPOS) == nivHelmet &&
		PrepareSwapInventorySlotsCommand(id, HELMETPOS, BIGPOCK3POS, command) &&
		dispatch(command).status == SimulationCommandDispatchStatus::Applied &&
		CaptureInventorySwapObjectState(id, BIGPOCK3POS) == nivHelmet && actor.actionPoints().current() == nivEquipmentAP,
		"NIV worn body slots bypass pocket metadata while preserving native source access and disabled AP costs");
	actor.inventory()[BIGPOCK3POS].initialize();
	CHECK(PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HANDPOS, command) &&
		command.expectedActionPointCost == 0, "ordinary NIV pocket resolves its native default gear and capacity");
	LBEPocketType[1].ItemCapacityPerSize[0] = 0;
	CHECK(!PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, BIGPOCK2POS, sentinel),
		"zero destination capacity rejects even when the destination is empty");
	LBEPocketType[1].ItemCapacityPerSize[0] = 4;
	MakeObject(actor.inventory()[BIGPOCK4POS], FIRSTAIDKIT, 1, 90);
	actor.inventory().zipperFlag() = FALSE;
	CHECK(!PrepareSwapInventorySlotsCommand(id, BIGPOCK4POS, HANDPOS, sentinel),
		"closed backpack cannot be accessed in combat through read-only CanItemFit shortcut");
	actor.inventory().zipperFlag() = TRUE;
	CHECK(PrepareSwapInventorySlotsCommand(id, BIGPOCK4POS, HANDPOS, command),
		"open backpack is accessible while crouched");
	actor.animationPlayback().state() = STANDING;
	CHECK(!PrepareSwapInventorySlotsCommand(id, BIGPOCK4POS, HANDPOS, sentinel),
		"standing actor cannot use even an open backpack in combat");
	actor.animationPlayback().state() = CROUCHING;
	actor.inventory()[BIGPOCK4POS].initialize();
	MakeObject(actor.inventory()[CPACKPOCKPOS], DEFAULT_CPACK, 1, 100);
	actor.inventory()[CPACKPOCKPOS][0]->data.lbe.bLBE = -1;
	CHECK(!PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HANDPOS, sentinel),
		"active LBE graphs cannot become an implicit inventory continuation");
	actor.inventory()[CPACKPOCKPOS].initialize();
	LoadBearingEquipment[0].lbePocketIndex[icPocket[BIGPOCK1POS]] = 0;
	CHECK(!PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HANDPOS, sentinel),
		"disabled or attachment-supplied NIV pockets are outside the bounded swap slice");
	LoadBearingEquipment[0].lbePocketIndex[icPocket[BIGPOCK1POS]] = 1;
	CHECK(PrepareSwapInventorySlotsCommand(id, BIGPOCK1POS, HANDPOS, command) &&
		dispatch(command).status == SimulationCommandDispatchStatus::Applied &&
		CaptureInventorySwapObjectState(id, HANDPOS) == original && actor.actionPoints().current() == 20,
		"actual retained NIV equip works with the native no-inventory-AP option");

	// Match the installed candidate's occupied-hand and two-loader shapes, but
	// use explicitly synthetic definitions and the in-memory crouching surface.
	// These are native command regressions, not installed item/animation proof.
	gGameExternalOptions.fInventoryCostsAP = TRUE;
	gGameExternalOptions.guiMaxItemSize = 14;
	LBEPocketType[1].ItemCapacityPerSize.assign(15, 3);
	APBPConstants[AP_INV_FROM_VEST] = 4;
	APBPConstants[AP_INV_TO_VEST] = 6;
	Item[SW38].usItemClass = IC_GUN;
	Item[SW38].ubPerPocket = 1;
	Item[SW38].usItemFlag &= ~ITEM_twohanded;
	Weapon[SW38].ubShotsPerBurst = 0;
	Weapon[SW38].NoSemiAuto = FALSE;
	Item[LOCKSMITHKIT].usItemClass = IC_KIT;
	Item[LOCKSMITHKIT].ubPerPocket = 1;
	Item[LOCKSMITHKIT].usItemFlag &= ~ITEM_twohanded;
	Item[CLIP38_6].usItemClass = IC_AMMO;
	Item[CLIP38_6].ItemSize = 14;
	Item[CLIP38_6].ubPerPocket = 8;
	OBJECTTYPE& offhand = actor.inventory()[SECONDHANDPOS];
	MakeObject(hand, SW38, 1, 94);
	hand.ubMission = 3;
	hand.fFlags = OBJECT_MODIFIED;
	hand[0]->data.gun.ubGunAmmoType = 1;
	hand[0]->data.gun.ubGunShotsLeft = 6;
	hand[0]->data.gun.usGunAmmoItem = CLIP38_6;
	hand[0]->data.gun.bGunAmmoStatus = 100;
	hand[0]->data.gun.ubGunState = GS_CARTRIDGE_IN_CHAMBER;
	hand[0]->data.sRepairThreshold = 98;
	hand[0]->data.sObjectFlag = 0x1122334455667788ULL;
	hand[0]->data.bTemperature = 3.5f;
	hand[0]->attachments.resize(3);
	MakeObject(offhand, LOCKSMITHKIT, 1, 99);
	offhand.ubMission = 4;
	offhand[0]->data.sObjectFlag = 0x8877665544332211ULL;
	offhand[0]->data.sRepairThreshold = 100;
	offhand[0]->attachments.resize(2);
	const auto originalGun = CaptureInventorySwapObjectState(id, HANDPOS);
	const auto originalKit = CaptureInventorySwapObjectState(id, SECONDHANDPOS);
	CHECK(originalGun != 0 && originalKit != 0 && originalGun != originalKit,
		"loaded gun and kit have distinct complete ordinary-state fingerprints");
	const auto swapAtZeroCost = [&](UINT8 source, UINT8 target) {
		SwapInventorySlotsCommand prepared;
		const bool ready = PrepareSwapInventorySlotsCommand(id, source, target, prepared);
		CHECK(ready, "same-type occupied-hand or vest-pocket swap prepares natively");
		if (!ready) return false;
		CHECK(prepared.expectedActionPointCost == 0,
			"same native slot type costs zero AP even with inventory AP enabled in combat");
		if (prepared.expectedActionPointCost != 0) return false;
		const INT16 previousAP = actor.actionPoints().current();
		const auto previousRecords = game.commandJournal().size();
		const auto result = dispatch(prepared);
		CHECK(result.status == SimulationCommandDispatchStatus::Applied && game.commands().empty() &&
			game.commandJournal().size() == previousRecords + 1 &&
			actor.actionPoints().current() == previousAP && IsJa2TacticalWorldIntegrityValid(),
			"one retained parent applies without nested commands or charging zero-cost inventory AP");
		return result.status == SimulationCommandDispatchStatus::Applied;
	};
	CHECK(swapAtZeroCost(SECONDHANDPOS, HANDPOS) &&
		CaptureInventorySwapObjectState(id, HANDPOS) == originalKit &&
		CaptureInventorySwapObjectState(id, SECONDHANDPOS) == originalGun,
		"occupied hand swap moves the entire loaded gun and kit in both directions");
	CHECK(swapAtZeroCost(HANDPOS, SECONDHANDPOS) &&
		CaptureInventorySwapObjectState(id, HANDPOS) == originalGun &&
		CaptureInventorySwapObjectState(id, SECONDHANDPOS) == originalKit &&
		hand[0]->data.gun.ubGunShotsLeft == 6 && hand[0]->data.gun.usGunAmmoItem == CLIP38_6 &&
		hand[0]->data.gun.ubGunState == GS_CARTRIDGE_IN_CHAMBER &&
		hand[0]->data.sObjectFlag == 0x1122334455667788ULL && hand[0]->attachments.size() == 3 &&
		offhand[0]->data.objectStatus == 99 && offhand[0]->attachments.size() == 2,
		"occupied hand roundtrip restores both complete fingerprints and loaded gun/kit metadata");

	// Slots 25/26 are vest pockets 0/1, not backpack pockets. Wearing a plain
	// inactive fixture LBE also exercises the worn-gear access path, rather than
	// only the default-gear fallback used above.
	static_assert(SMALLPOCK1POS == 25 && SMALLPOCK2POS == 26, "native vest slot mapping");
	MakeObject(actor.inventory()[VESTPOCKPOS], DEFAULT_VEST, 1, 97);
	OBJECTTYPE& ammunition = actor.inventory()[SMALLPOCK1POS];
	OBJECTTYPE& emptyVestPocket = actor.inventory()[SMALLPOCK2POS];
	MakeObject(ammunition, CLIP38_6, 2, 6);
	ammunition.ubMission = 5;
	ammunition.fFlags = OBJECT_MODIFIED;
	ammunition[0]->data.sObjectFlag = 0x1234567890abcdefULL;
	ammunition[0]->attachments.resize(1);
	ammunition[1]->data.ubShotsLeft = 3;
	ammunition[1]->data.sObjectFlag = 0xfedcba0987654321ULL;
	ammunition[1]->data.bTemperature = 1.25f;
	ammunition[1]->attachments.resize(2);
	emptyVestPocket.initialize();
	const auto originalAmmunition = CaptureInventorySwapObjectState(id, SMALLPOCK1POS);
	const auto originalEmpty = CaptureInventorySwapObjectState(id, SMALLPOCK2POS);
	CHECK(originalAmmunition != 0 && originalEmpty != 0 && originalAmmunition != originalEmpty,
		"two distinct loader objects and canonical empty pocket are supported");
	CHECK(swapAtZeroCost(SMALLPOCK1POS, SMALLPOCK2POS) &&
		CaptureInventorySwapObjectState(id, SMALLPOCK1POS) == originalEmpty &&
		CaptureInventorySwapObjectState(id, SMALLPOCK2POS) == originalAmmunition &&
		emptyVestPocket.ubNumberOfObjects == 2 && emptyVestPocket[0]->data.ubShotsLeft == 6 &&
		emptyVestPocket[1]->data.ubShotsLeft == 3,
		"vest move preserves the entire two-loader stack and each object's distinct round count");
	CHECK(swapAtZeroCost(SMALLPOCK2POS, SMALLPOCK1POS) &&
		CaptureInventorySwapObjectState(id, SMALLPOCK1POS) == originalAmmunition &&
		CaptureInventorySwapObjectState(id, SMALLPOCK2POS) == originalEmpty &&
		CaptureInventorySwapObjectState(id, HANDPOS) == originalGun &&
		CaptureInventorySwapObjectState(id, SECONDHANDPOS) == originalKit &&
		ammunition.ubNumberOfObjects == 2 && ammunition.objectStack.size() == 2 &&
		ammunition[0]->data.ubShotsLeft == 6 && ammunition[1]->data.ubShotsLeft == 3 &&
		ammunition[0]->attachments.size() == 1 && ammunition[1]->attachments.size() == 2 &&
		actor.inventory()[VESTPOCKPOS][0]->data.lbe.bLBE == 0,
		"vest roundtrip restores both object fingerprints, preserves hands and creates no LBE graph");

	// What a merc wears on vest, thighs and back, and the sling and the sheath.
	// What the pockets hold comes off and goes on with it, as with stock's item
	// cursor over the inventory panel.
	{
		std::vector<OBJECTTYPE> kept;
		for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot) kept.push_back(actor.inventory()[slot]);
		const auto oldGear = LoadBearingEquipment; const auto oldPockets = LBEPocketType;
		const INT16 oldAP = actor.actionPoints().current();
		const auto contentsAtRest = LBEArray.size();
		actor.actionPoints().current() = 20;
		constexpr UINT16 Vest = 435, SmallVest = 436, Rig = 429, Pack = 447;
		// Pocket 1 takes everything of size 0 or 1, pocket 2 is the sheath's type,
		// pocket 3 stays disabled; only what is bigger than 1 fits nowhere but in a hand.
		LBEPocketType.resize(4);
		for (auto& type : LBEPocketType) { type.ItemCapacityPerSize.assign(15, 0); type.pType = 1; }
		for (std::size_t type : {std::size_t{1}, std::size_t{2}})
			LBEPocketType[type].ItemCapacityPerSize[0] = LBEPocketType[type].ItemCapacityPerSize[1] = 4;
		LoadBearingEquipment.assign(5, oldGear[0]);
		const auto define = [&](UINT16 item, UINT8 index, UINT32 kind, UINT8 pockets) {
			Item[item].usItemClass = IC_LBEGEAR; Item[item].ubClassIndex = index; Item[item].ubPerPocket = 1;
			Item[item].ItemSize = 1;
			LoadBearingEquipment[index].lbeClass = kind; LoadBearingEquipment[index].lbeFilledSize = 13;
			LoadBearingEquipment[index].lbePocketIndex.assign(12, 0);
			for (UINT8 pocketIndex = 0; pocketIndex < pockets; ++pocketIndex)
				LoadBearingEquipment[index].lbePocketIndex[pocketIndex] = 1;
		};
		define(Vest, 1, VEST_PACK, 12); define(SmallVest, 2, VEST_PACK, 1);
		define(Rig, 3, THIGH_PACK, 5); define(Pack, 4, BACKPACK, 12);
		for (UINT16 item : {UINT16(FIRSTAIDKIT), UINT16(COMBAT_KNIFE), UINT16(CLIP38_6)}) Item[item].ItemSize = 0;
		Item[SW38].ItemSize = 1;
		auto& carried = actor.inventory();
		const auto state = [&](std::uint8_t slot) { return CaptureInventorySwapObjectState(id, slot); };
		const auto clear = [&] { for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot) carried[slot].initialize(); };
		const auto prepared = [&](std::uint8_t sourceSlot, std::uint8_t destinationSlot) {
			return PrepareSwapInventorySlotsCommand(id, sourceSlot, destinationSlot, command);
		};
		const auto move = [&](std::uint8_t sourceSlot, std::uint8_t destinationSlot) {
			actor.actionPoints().current() = 20;
			return prepared(sourceSlot, destinationSlot) &&
				dispatch(command).status == SimulationCommandDispatchStatus::Applied && IsJa2TacticalWorldIntegrityValid();
		};
		clear();
		MakeObject(carried[VESTPOCKPOS], Vest, 1, 80);
		MakeObject(carried[SMALLPOCK1POS], CLIP38_6, 2, 6);
		MakeObject(carried[MEDPOCK1POS], FIRSTAIDKIT, 1, 61);
		MakeObject(carried[SMALLPOCK11POS], COMBAT_KNIFE, 1, 44);
		const auto clips = state(SMALLPOCK1POS), kit = state(MEDPOCK1POS), empty = state(HANDPOS), blade = state(SMALLPOCK11POS);
		CHECK(move(VESTPOCKPOS, HANDPOS) && carried[HANDPOS].usItem == Vest && carried[HANDPOS].IsActiveLBE(0) &&
			state(HANDPOS) != 0 && state(VESTPOCKPOS) == empty && state(SMALLPOCK1POS) == empty && state(MEDPOCK1POS) == empty &&
			state(SMALLPOCK11POS) == blade && LBEArray.size() == contentsAtRest + 1,
			"a vest comes off with everything in its own pockets and nothing else");
		CHECK(!prepared(HANDPOS, BIGPOCK1POS) && !prepared(HANDPOS, LTHIGHPOCKPOS) && !prepared(HANDPOS, CPACKPOCKPOS),
			"filled it is too big for a pocket, and a vest is no thigh rig or pack");
		CHECK(move(HANDPOS, VESTPOCKPOS) && state(HANDPOS) == empty && carried[VESTPOCKPOS].usItem == Vest &&
			!carried[VESTPOCKPOS].IsActiveLBE(0) && state(SMALLPOCK1POS) == clips && state(MEDPOCK1POS) == kit &&
			LBEArray.size() == contentsAtRest,
			"put on again, everything is back in its pocket");
		CHECK(!prepared(VESTPOCKPOS, BIGPOCK1POS) && state(SMALLPOCK1POS) == clips && LBEArray.size() == contentsAtRest,
			"worn, its size with the contents counts before it moves, and asking changes nothing");
		carried[SMALLPOCK1POS].initialize(); carried[MEDPOCK1POS].initialize();
		CHECK(move(VESTPOCKPOS, BIGPOCK1POS) && carried[BIGPOCK1POS].usItem == Vest && !carried[BIGPOCK1POS].IsActiveLBE(0) &&
			LBEArray.size() == contentsAtRest, "an empty vest fits a big pocket and holds nothing");
		// Two vests change places: the old one keeps what it held.
		CHECK(move(BIGPOCK1POS, VESTPOCKPOS), "the empty vest goes on again");
		CHECK(!prepared(VESTPOCKPOS, MEDPOCK2POS) && prepared(VESTPOCKPOS, MEDPOCK3POS),
			"it goes into a pocket of the thigh rig, never into its own");
		MakeObject(carried[SMALLPOCK3POS], FIRSTAIDKIT, 1, 61);
		MakeObject(carried[HANDPOS], SmallVest, 1, 70);
		CHECK(move(HANDPOS, VESTPOCKPOS) && carried[VESTPOCKPOS].usItem == SmallVest && carried[HANDPOS].usItem == Vest &&
			carried[HANDPOS].IsActiveLBE(0) && state(SMALLPOCK3POS) == empty && state(SMALLPOCK1POS) == empty &&
			LBEArray.size() == contentsAtRest + 1, "the worn vest comes off into the hand with its kit");
		CHECK(move(VESTPOCKPOS, HANDPOS) && carried[VESTPOCKPOS].usItem == Vest && carried[HANDPOS].usItem == SmallVest &&
			state(SMALLPOCK3POS) == kit && LBEArray.size() == contentsAtRest, "and goes on again with it");
		// Without a vest the default pockets hold things: they go into the new one.
		clear();
		MakeObject(carried[SMALLPOCK5POS], FIRSTAIDKIT, 1, 61);
		MakeObject(carried[HANDPOS], SmallVest, 1, 70);
		CHECK(move(HANDPOS, VESTPOCKPOS) && state(SMALLPOCK1POS) == kit && state(SMALLPOCK5POS) == empty &&
			LBEArray.size() == contentsAtRest, "what lay in a pocket the new vest lacks moves to one it has");
		// Left thigh to right thigh, with contents.
		clear();
		MakeObject(carried[LTHIGHPOCKPOS], Rig, 1, 90);
		MakeObject(carried[SMALLPOCK12POS], CLIP38_6, 2, 6);
		CHECK(move(LTHIGHPOCKPOS, RTHIGHPOCKPOS) && carried[RTHIGHPOCKPOS].usItem == Rig && state(LTHIGHPOCKPOS) == empty &&
			state(SMALLPOCK12POS) == empty && state(SMALLPOCK16POS) == clips && LBEArray.size() == contentsAtRest,
			"a thigh rig changes sides with what it holds");
		CHECK(!prepared(RTHIGHPOCKPOS, VESTPOCKPOS), "a thigh rig is no vest");
		// The backpack's zipper costs points to close in combat.
		clear();
		MakeObject(carried[BPACKPOCKPOS], Pack, 1, 90);
		MakeObject(carried[BIGPOCK4POS], FIRSTAIDKIT, 1, 61);
		const bool zipper = carried.zipperFlag() != FALSE;
		carried.zipperFlag() = TRUE;
		CHECK(!prepared(BPACKPOCKPOS, HANDPOS), "an open backpack stays on in combat");
		carried.zipperFlag() = FALSE;
		CHECK(move(BPACKPOCKPOS, HANDPOS) && carried[HANDPOS].usItem == Pack && carried[HANDPOS].IsActiveLBE(0) &&
			state(BIGPOCK4POS) == empty, "a closed one comes off with what it holds");
		CHECK(move(HANDPOS, BPACKPOCKPOS) && state(BIGPOCK4POS) == kit && LBEArray.size() == contentsAtRest,
			"and goes on again");
		carried.zipperFlag() = zipper ? TRUE : FALSE;
		// Gear whose contents stock would throw away, or lost track of.
		clear();
		MakeObject(carried[VESTPOCKPOS], Vest, 1, 80);
		carried[VESTPOCKPOS][0]->data.lbe.bLBE = -1;
		carried[VESTPOCKPOS][0]->data.lbe.uniqueID = 987654;
		CHECK(!prepared(VESTPOCKPOS, HANDPOS) && carried[VESTPOCKPOS].IsActiveLBE(0) && state(VESTPOCKPOS) == 0,
			"a vest whose contents are missing stays where it is and is not repaired");
		clear();
		MakeObject(carried[VESTPOCKPOS], Vest, 1, 80);
		MakeObject(carried[SMALLPOCK1POS], FIRSTAIDKIT, 1, 61);
		carried[SMALLPOCK1POS][0]->data.bTrap = 1;
		CHECK(!prepared(VESTPOCKPOS, HANDPOS) && LBEArray.size() == contentsAtRest,
			"a vest that holds something no order can move stays on");
		carried[SMALLPOCK1POS][0]->data.bTrap = 0;
		CHECK(prepared(VESTPOCKPOS, HANDPOS) && LBEArray.size() == contentsAtRest, "and comes off without it");
		// The sling and the sheath.
		clear();
		MakeObject(carried[HANDPOS], SW38, 1, 94);
		MakeObject(carried[SMALLPOCK1POS], CLIP38_6, 1, 6);
		MakeObject(carried[SMALLPOCK2POS], COMBAT_KNIFE, 1, 77);
		const auto gun = state(HANDPOS), knife = state(SMALLPOCK2POS);
		CHECK(move(HANDPOS, GUNSLINGPOCKPOS) && state(GUNSLINGPOCKPOS) == gun && state(HANDPOS) == empty, "a gun hangs on the sling");
		CHECK(!prepared(SMALLPOCK1POS, GUNSLINGPOCKPOS), "a magazine on the slung gun is loading, no swap");
		CHECK(move(GUNSLINGPOCKPOS, HANDPOS) && state(HANDPOS) == gun, "and comes back into the hand");
		CHECK(move(SMALLPOCK2POS, KNIFEPOCKPOS) && state(KNIFEPOCKPOS) == knife && !prepared(HANDPOS, KNIFEPOCKPOS) &&
			!prepared(SMALLPOCK1POS, KNIFEPOCKPOS), "the sheath takes a knife and nothing else");
		clear();
		LoadBearingEquipment = oldGear; LBEPocketType = oldPockets;
		Item[SW38].ItemSize = 0; Item[CLIP38_6].ItemSize = 14;
		for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot) carried[slot] = kept[slot];
		actor.actionPoints().current() = oldAP;
	}

	// Owner metrics describe all ordinary stack members, independently of which
	// object appears first. No native items or injuries are injected by the
	// installed probe; these edge cases belong only to this data-free fixture.
	using Status = CoopSession::CoopInventoryStatusKind;
	using Support = CoopSession::CoopInventorySlotSupport;
	Ja2CoopInventoryAuthority metricsAuthority;
	MakeObject(emptyVestPocket, FIRSTAIDKIT, 3, 0);
	emptyVestPocket[0]->data.objectStatus = 73;
	emptyVestPocket[1]->data.objectStatus = 40;
	CoopSession::CoopOwnerInventorySnapshot metrics;
	CHECK(metricsAuthority.capture(id, worldIdentity.worldGeneration, metrics) &&
		metrics.inventoryRevision == 1 &&
		metrics.slots[HANDPOS].statusKind == Status::Condition &&
		metrics.slots[HANDPOS].firstCondition == 94 && metrics.slots[HANDPOS].resourceTotal == 0 &&
		metrics.slots[SECONDHANDPOS].statusKind == Status::ToolKitPoints &&
		metrics.slots[SECONDHANDPOS].resourceTotal == 99 &&
		metrics.slots[SMALLPOCK1POS].statusKind == Status::AmmoRounds &&
		metrics.slots[SMALLPOCK1POS].resourceTotal == 9 &&
		metrics.slots[SMALLPOCK2POS].statusKind == Status::MedicalKitPoints &&
		metrics.slots[SMALLPOCK2POS].resourceTotal == 113 &&
		metrics.slots[VESTPOCKPOS].support == Support::OrdinarySwappable &&
		metrics.slots[VESTPOCKPOS].statusKind == Status::Condition && metrics.slots[VESTPOCKPOS].firstCondition == 97 &&
		metrics.slots[VESTPOCKPOS].resourceTotal == 0,
		"owner metrics distinguish gun and vest condition, tool points, total reserve rounds and total medical points");
	ammunition[1]->data.ubShotsLeft = 2;
	CHECK(metricsAuthority.capture(id, worldIdentity.worldGeneration, metrics) &&
		metrics.inventoryRevision == 2 && metrics.slots[SMALLPOCK1POS].firstCondition == 6 &&
		metrics.slots[SMALLPOCK1POS].resourceTotal == 8,
		"non-first ammunition use updates both exact aggregate and private revision");
	emptyVestPocket[2]->data.objectStatus = 1;
	CHECK(metricsAuthority.capture(id, worldIdentity.worldGeneration, metrics) &&
		metrics.inventoryRevision == 3 && metrics.slots[SMALLPOCK2POS].firstCondition == 73 &&
		metrics.slots[SMALLPOCK2POS].resourceTotal == 114,
		"non-first kit change is visible without changing first kit points or object count");
	emptyVestPocket[0]->data.objectStatus = 0;
	CHECK(metricsAuthority.capture(id, worldIdentity.worldGeneration, metrics) &&
		metrics.slots[SMALLPOCK2POS].firstCondition == 0 && metrics.slots[SMALLPOCK2POS].resourceTotal == 41,
		"a depleted first kit remains visibly distinct from remaining points in the rest of its stack");
	ammunition[0]->data.ubShotsLeft = 40000;
	ammunition[1]->data.ubShotsLeft = 65535;
	CHECK(metricsAuthority.capture(id, worldIdentity.worldGeneration, metrics) &&
		metrics.slots[SMALLPOCK1POS].firstCondition < 0 &&
		static_cast<UINT16>(metrics.slots[SMALLPOCK1POS].firstCondition) == 40000 &&
		metrics.slots[SMALLPOCK1POS].resourceTotal == 105535,
		"unsigned native ammunition quantities do not turn into negative resource totals");
	MakeObject(ammunition[0]->attachments.front(), DEFAULT_VEST, 1, 80);
	ammunition[0]->attachments.front()[0]->data.bTrap = 1;
	CHECK(metricsAuthority.capture(id, worldIdentity.worldGeneration, metrics) &&
		metrics.slots[SMALLPOCK1POS].support == Support::UnsupportedComplex &&
		metrics.slots[SMALLPOCK1POS].statusKind == Status::Unknown &&
		metrics.slots[SMALLPOCK1POS].resourceTotal == 0,
		"actual attachment graphs suppress formerly known metrics rather than advertising partial totals");
	MakeObject(ammunition, CLIP38_6, 255, 0);
	for (auto& object : ammunition.objectStack) object.data.ubShotsLeft = 65535;
	CHECK(metricsAuthority.capture(id, worldIdentity.worldGeneration, metrics) &&
		metrics.slots[SMALLPOCK1POS].statusKind == Status::AmmoRounds &&
		metrics.slots[SMALLPOCK1POS].resourceTotal == 16711425 &&
		metrics.slots[SMALLPOCK1POS].count == 255,
		"largest representable native stack is summed exactly without narrowing or truncation");
	const auto revisionBeforeSemanticChange = metrics.inventoryRevision;
	Item[LOCKSMITHKIT].usItemClass = IC_MEDKIT;
	CHECK(metricsAuthority.capture(id, worldIdentity.worldGeneration, metrics) &&
		metrics.inventoryRevision == revisionBeforeSemanticChange + 1 &&
		metrics.slots[SECONDHANDPOS].statusKind == Status::MedicalKitPoints &&
		metrics.slots[SECONDHANDPOS].resourceTotal == 99,
		"authority-selected semantic changes advance revision even with identical native object bytes");
	Item[LOCKSMITHKIT].usItemClass = IC_KIT;

	// Ordinary held weapons also contribute native worn camouflage. The item
	// object itself is unchanged by moving it between hands and pockets; these
	// derived values must nevertheless follow the committed equipment layout.
	// Keep the totals below the palette-substitution threshold so the fixture
	// uses only this real in-memory standing palette, never installed files.
	SGPPaletteEntry equipmentPalette[256]{};
	equipmentPalette[17].peRed = 87;
	equipmentPalette[17].peGreen = 43;
	equipmentPalette[17].peBlue = 19;
	video.pPaletteEntry = equipmentPalette;
	gubAnimSurfaceIndex[REGMALE][STANDING] = 0;
	gubAnimSurfaceItemSubIndex[REGMALE][STANDING] = INVALID_ANIMATION;
	gGameExternalOptions.bCamoKitArea = 90;
	Item[SW38].camobonus = 5;
	Item[SW38].urbanCamobonus = 7;
	Item[SW38].desertCamobonus = 9;
	Item[SW38].snowCamobonus = 11; // Native worn bonus cap is 100 - kit area.
	actor.camouflage().jungleApplied() = 1;
	actor.camouflage().urbanApplied() = 2;
	actor.camouflage().desertApplied() = 3;
	actor.camouflage().snowApplied() = 4;
	actor.actionPoints().current() = 100;
	const auto wornCamoIs = [&](INT8 jungle, INT8 urban, INT8 desert, INT8 snow) {
		return actor.camouflage().jungleWorn() == jungle &&
			actor.camouflage().urbanWorn() == urban &&
			actor.camouflage().desertWorn() == desert &&
			actor.camouflage().snowWorn() == snow;
	};
	const auto appliedCamoUnchanged = [&] {
		return actor.camouflage().jungleApplied() == 1 &&
			actor.camouflage().urbanApplied() == 2 &&
			actor.camouflage().desertApplied() == 3 &&
			actor.camouflage().snowApplied() == 4;
	};
	CHECK(ApplyEquipmentBonusesChecked(actor) && wornCamoIs(5, 7, 9, 10) &&
		actor.palette().base8() && actor.palette().base16() &&
		actor.palette().base8()[17].peRed == 87,
		"checked native bonus refresh applies all four held-weapon bonuses and cap with a real actor palette");
	const auto swapWithBonuses = [&](UINT8 source, UINT8 target, bool held) {
		SwapInventorySlotsCommand prepared;
		const auto sourceObject = CaptureInventorySwapObjectState(id, source);
		const auto targetObject = CaptureInventorySwapObjectState(id, target);
		const INT16 previousAP = actor.actionPoints().current();
		const auto previousRecords = game.commandJournal().size();
		const bool ready = PrepareSwapInventorySlotsCommand(id, source, target, prepared);
		CHECK(ready && sourceObject != 0 && targetObject != 0,
			"ordinary camouflaged gun hand/pocket swap prepares without native object mutation");
		if (!ready) return false;
		const auto result = dispatch(prepared);
		CHECK(result.status == SimulationCommandDispatchStatus::Applied && game.commands().empty() &&
			game.commandJournal().size() == previousRecords + 1 &&
			actor.actionPoints().current() == previousAP - prepared.expectedActionPointCost &&
			CaptureInventorySwapObjectState(id, source) == targetObject &&
			CaptureInventorySwapObjectState(id, target) == sourceObject &&
			(held ? wornCamoIs(5, 7, 9, 10) : wornCamoIs(0, 0, 0, 0)) &&
			appliedCamoUnchanged() && IsJa2TacticalWorldIntegrityValid(),
			"one retained swap updates native worn bonuses, preserves applied camouflage and exact objects, and charges AP once");
		return result.status == SimulationCommandDispatchStatus::Applied;
	};
	CHECK(!pocket.exists() && swapWithBonuses(HANDPOS, BIGPOCK1POS, false) &&
		swapWithBonuses(BIGPOCK1POS, HANDPOS, true) &&
		CaptureInventorySwapObjectState(id, HANDPOS) == originalGun,
		"main-hand gun roundtrip removes and restores all worn camouflage without losing gun metadata");
	CHECK(swapWithBonuses(HANDPOS, SECONDHANDPOS, true) &&
		swapWithBonuses(SECONDHANDPOS, BIGPOCK1POS, false) &&
		swapWithBonuses(BIGPOCK1POS, SECONDHANDPOS, true) &&
		swapWithBonuses(SECONDHANDPOS, HANDPOS, true) &&
		CaptureInventorySwapObjectState(id, HANDPOS) == originalGun &&
		CaptureInventorySwapObjectState(id, SECONDHANDPOS) == originalKit,
		"offhand gun roundtrip also follows native held-weapon rules and restores both hands");
	{
		OBJECTTYPE retainedPocket2;
		std::swap(actor.inventory()[BIGPOCK2POS], retainedPocket2);
		MakeObject(actor.inventory()[BIGPOCK2POS], STEEL_HELMET, 1, 95);
		const auto helmetObject = CaptureInventorySwapObjectState(id, BIGPOCK2POS);
		Item[STEEL_HELMET].camobonus = 2;
		SwapInventorySlotsCommand helmetCommand;
		CHECK(PrepareSwapInventorySlotsCommand(id, BIGPOCK2POS, HELMETPOS, helmetCommand) &&
			dispatch(helmetCommand).status == SimulationCommandDispatchStatus::Applied &&
			CaptureInventorySwapObjectState(id, HELMETPOS) == helmetObject &&
			wornCamoIs(7, 7, 9, 10) && appliedCamoUnchanged() && actor.palette().base8() && actor.palette().base16(),
			"equipping ordinary armour refreshes native worn bonuses through the checked real palette continuation");
		CHECK(PrepareSwapInventorySlotsCommand(id, HELMETPOS, BIGPOCK2POS, helmetCommand) &&
			dispatch(helmetCommand).status == SimulationCommandDispatchStatus::Applied &&
			CaptureInventorySwapObjectState(id, BIGPOCK2POS) == helmetObject &&
			wornCamoIs(5, 7, 9, 10) && appliedCamoUnchanged(),
			"unequipping armour restores original worn bonuses without consuming applied camouflage");
		Item[STEEL_HELMET].camobonus = 0;
		std::swap(actor.inventory()[BIGPOCK2POS], retainedPocket2);
	}
	// Preserve the old-inventory rule: held guns do not add these bonuses there.
	gGameOptions.ubInventorySystem = INVENTORY_OLD;
	ApplyEquipmentBonuses(&actor);
	CHECK(wornCamoIs(0, 0, 0, 0) && appliedCamoUnchanged(),
		"legacy equipment wrapper preserves old-inventory camouflage rules");
	const auto* legacyPalette = actor.palette().base8();
	ApplyEquipmentBonuses(nullptr);
	ApplyEquipmentBonuses(&actor);
	CHECK(actor.palette().base8() == legacyPalette && wornCamoIs(0, 0, 0, 0),
		"legacy null and unchanged-bonus refreshes remain harmless and do not rebuild the palette");
	gGameOptions.ubInventorySystem = INVENTORY_NEW;
	CHECK(ApplyEquipmentBonusesChecked(actor) && wornCamoIs(5, 7, 9, 10),
		"new-inventory held bonuses are restored before the genuine palette-failure regression");

	// The animation remains valid and loaded but its palette is unavailable.
	// A native swap really commits before the checked palette rebuild fails;
	// that parent must poison the world, not publish success or replay mutation.
	// Applied jungle camo selects the substitution path, whose native preflight
	// requires this loaded surface's palette before any COL-file lookup. This
	// avoids the legitimate non-substitution fallback to a blank base palette.
	actor.camouflage().jungleApplied() = 50;
	SwapInventorySlotsCommand missingPaletteCommand;
	CHECK(PrepareSwapInventorySlotsCommand(id, HANDPOS, BIGPOCK1POS, missingPaletteCommand),
		"prepare the loaded-animation missing-equipment-palette continuation");
	const auto* retainedPalette = actor.palette().base8();
	const auto* retainedPalette16 = actor.palette().base16();
	const INT16 paletteFailureAP = actor.actionPoints().current();
	video.pPaletteEntry = nullptr;
	const auto failedPaletteSwap = dispatch(missingPaletteCommand);
	CHECK(failedPaletteSwap.status == SimulationCommandDispatchStatus::RetryDeferred &&
		game.commands().size() == 1 && !IsJa2TacticalWorldIntegrityValid() &&
		!hand.exists() && CaptureInventorySwapObjectState(id, BIGPOCK1POS) == originalGun &&
		actor.animationPlayback().surface() == 0 && wornCamoIs(0, 0, 0, 0) &&
		actor.palette().base8() == retainedPalette && actor.palette().base16() == retainedPalette16 &&
		actor.actionPoints().current() == paletteFailureAP,
		"failed palette continuation after a real equipment swap preserves the old palette, poisons integrity and never reports Applied");
	video.pPaletteEntry = equipmentPalette;
	BeginSimulationCommandFrameBudget(++frame, 8);
	const auto paletteRetry = ExecuteSimulationCommandsThrough(game.runtime().simulationTicks().completedTickSequence(), 8);
	bool paletteFailureDiscarded = false;
	for (const auto& record : game.commandJournal().snapshot())
		if (record.sequence == failedPaletteSwap.sequence)
		{
			CHECK(record.status != CommandJournalStatus::Applied,
				"failed equipment-bonus parent has no Applied journal entry");
			paletteFailureDiscarded |= record.status == CommandJournalStatus::Discarded;
		}
	CHECK(paletteRetry.discarded == 1 && paletteRetry.applied == 0 && game.commands().empty() &&
		paletteFailureDiscarded && !hand.exists() &&
		CaptureInventorySwapObjectState(id, BIGPOCK1POS) == originalGun &&
		actor.actionPoints().current() == paletteFailureAP &&
		actor.camouflage().jungleApplied() == 50 && actor.camouflage().urbanApplied() == 2 &&
		actor.camouflage().desertApplied() == 3 && actor.camouflage().snowApplied() == 4,
		"invalid-integrity palette retry discards without swapping items back or charging AP");
	cleanup();
	std::printf("authoritative inventory swap: %s\n", failures == 0 ? "PASS" : "FAIL");
	return failures == 0 ? 0 : 1;
}
