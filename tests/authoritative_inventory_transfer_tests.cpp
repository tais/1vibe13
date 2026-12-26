// Isolated real native transfer execution; fixtures supply data, not outcomes.
#include "Animation Cache.h"
#include "Animation Control.h"
#include "Animation Data.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "Items.h"
#include "Overhead.h"
#include "Points.h"
#include "renderworld.h"
#include "Simulation Commands.h"
#include "Soldier Profile Constants.h"
#include "SoldierRepository.h"
#include "Squads.h"
#include "TacticalActor.h"
#include "TacticalActorPendingActionTypes.h"
#include "TacticalActorVisibility.h"
#include "TacticalEntityHost.h"
#include "TacticalInterruptHost.h"
#include "TacticalWorldAdapter.h"
#include "Weapons.h"
#include "World Tile Map.h"
#include "connect.h"
#include "worlddef.h"

#include <Engine/Adapters/JA2/SimulationCommandCodec.h>
#include <vector>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <iterator>

// Stock's messages; the one line this test needs is no reason to read Text.h.
extern CHAR16 Message[][255];
constexpr std::size_t PlayerReloadsLine = 12; // STR_PLAYER_RELOADS
extern UINT16 gubAnimSurfaceIndex[TOTALBODYTYPES][NUMANIMATIONSTATES];
extern UINT16 gubAnimSurfaceItemSubIndex[TOTALBODYTYPES][NUMANIMATIONSTATES];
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
#define CHECK(condition, message) do { if (!(condition)) { \
	std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, message); ++failures; } } while (false)
void MakeObject(OBJECTTYPE& object, UINT16 item, UINT8 quantity, INT16 condition)
{
	object.initialize();
	object.usItem = item;
	object.ubNumberOfObjects = quantity;
	object.objectStack.resize(quantity);
	for (auto& stack : object.objectStack) stack.data.objectStatus = condition;
}
}

int main(int argc, char** argv)
{
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	const bool failureCase = argc == 2 && std::strcmp(argv[1], "--missing-animation") == 0;
	GameContext& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) &&
		game.markRunning(), "native runtime starts");
	if (failures) return 1;
	auto& repository = GetJa2SoldierRepository();
	repository.initializeSlots();
	ResetJa2TacticalActorRosters();
	ResetJa2TacticalInterruptForNewWorld();
	CHECK(AllocateWorldTileMap(static_cast<std::uint32_t>(WORLD_MAX)), "logical world exists");
	InitRenderParams(0);
	NotifyJa2TacticalWorldLoaded(1);
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
	gbPlayerNum = OUR_TEAM;
	is_networked = is_client = is_server = false;
	gGameOptions.ubInventorySystem = INVENTORY_OLD;
	gGameExternalOptions.fInventoryCostsAP = TRUE;
	gGameExternalOptions.ubStraightSightRange = 20;
	for (auto& modifier : gGameExternalOptions.ubBrightnessVisionMod) modifier = 100;
	TacticalActorVisibility::initializeRanges();
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0};
	gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{1};
	TacticalActor& sender = *repository.resolve(0);
	TacticalActor& receiver = *repository.resolve(1);
	const INT32 origin = (WORLD_ROWS / 2) * WORLD_COLS + WORLD_COLS / 2;
	for (TacticalActor* actor : {&sender, &receiver})
	{
		const UINT16 slot = actor == &sender ? 0 : 1;
		actor->identity().id() = SoldierID{slot};
		actor->identity().incarnation() = 101 + slot;
		actor->identity().profile() = NO_PROFILE;
		actor->identity().bodyType() = REGMALE;
		actor->roster().active() = actor->roster().inSector() = TRUE;
		actor->roster().team() = OUR_TEAM;
		actor->assignment().current() = FIRST_SQUAD;
		actor->position().gridNo() = origin + slot;
		actor->position().level() = FIRST_LEVEL;
		actor->position().direction() = SOUTH;
		actor->pathing().desiredDirection() = SOUTH;
		actor->animationPlayback().state() = CROUCHING;
		actor->animationPlayback().surface() = 0;
		actor->animationIntent().clearPendingAnimations();
		actor->pendingAction().clearAction();
		actor->vitals().health() = actor->vitals().maximumHealth() = 100;
		actor->vitals().breath() = actor->vitals().maximumBreath() = 100;
		actor->actionPoints().current() = 20;
		actor->fireControl().selectBarrelMode(1);
		CHECK(AdoptJa2TacticalEntity(*actor), "exact merc identity adopted");
	}
	const auto from = GetJa2TacticalEntityId(sender);
	const auto to = GetJa2TacticalEntityId(receiver);
	gMAXITEMS_READ = DEFAULT_BPACK + 1;
	Item[FIRSTAIDKIT].usItemClass = IC_MEDKIT;
	Item[FIRSTAIDKIT].ubPerPocket = 4;
	Item[COMBAT_KNIFE].usItemClass = IC_BLADE;
	Item[COMBAT_KNIFE].ubPerPocket = 4;
	Item[KEY_1].usItemClass = IC_KEY;
	OBJECTTYPE& source = sender.inventory()[BIGPOCK1POS];
	OBJECTTYPE& destination = receiver.inventory()[BIGPOCK2POS];
	MakeObject(source, FIRSTAIDKIT, failureCase ? 1 : 2, 73);
	source.ubMission = 7;
	source.fFlags = OBJECT_MODIFIED;
	source[0]->data.sRepairThreshold = 79;
	source[0]->data.sObjectFlag = 0x1020304050607080ULL;
	source[0]->data.bTemperature = 12.5f;
	source[0]->attachments.resize(4);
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
		for (auto* actor : {&sender, &receiver}) { actor->palette().reset(); actor->animationCache().reset(); }
		gAnimSurfaceDatabase[0] = retainedSurface;
		ReleaseWorldTileMap();
	};
	std::uint64_t frame = 0;
	const auto dispatch = [&](const TransferInventoryItemCommand& command) {
		BeginSimulationCommandFrameBudget(++frame, 1);
		return TryDispatchSimulationCommandNow(SimulationCommand{command});
	};
	TransferInventoryItemCommand command;
	const UINT8 targetSlot = failureCase ? HANDPOS : BIGPOCK2POS;
	CHECK(PrepareTransferInventoryItemCommand(from, to, BIGPOCK1POS, targetSlot, command),
		"server prepares native range/LOS, placement, identities and both actor proofs");
	if (!command.expectedWorldGeneration) { cleanup(); return 1; }
	const auto objectFingerprint = CaptureInventorySwapObjectState(from, BIGPOCK1POS);
	const auto* originalNode = &source.objectStack.front();
	if (failureCase)
	{
		gubAnimSurfaceIndex[REGMALE][CROUCHING] = FOUND_INVALID_ANIMATION;
		const auto result = dispatch(command);
		CHECK(result.status == SimulationCommandDispatchStatus::RetryDeferred &&
			!IsJa2TacticalWorldIntegrityValid() && game.commands().size() == 1 && !source.exists() &&
			CaptureInventorySwapObjectState(to, HANDPOS) == objectFingerprint &&
			sender.actionPoints().current() == 20 && receiver.actionPoints().current() == 20,
			"post-transfer native animation failure poisons integrity and never reports Applied or charges AP");
		BeginSimulationCommandFrameBudget(++frame, 8);
		const auto retry = ExecuteSimulationCommandsThrough(game.runtime().simulationTicks().completedTickSequence(), 8);
		CHECK(retry.discarded == 1 && retry.applied == 0 && game.commands().empty() && !source.exists() &&
			CaptureInventorySwapObjectState(to, HANDPOS) == objectFingerprint,
			"invalid-world retry discards without duplicating or reversing transfer");
		for (const auto& record : game.commandJournal().snapshot())
			if (record.sequence == result.sequence)
				CHECK(record.status != CommandJournalStatus::Applied, "failed parent has no Applied journal record");
		cleanup();
		return failures ? 1 : 0;
	}
	CHECK(command.handStateFingerprint == 0 && command.targetOffhandStateFingerprint == 0 &&
		command.expectedActionPointCost == 2, "pocket-only proof does not interpret unrelated hands");
	const auto unchanged = [&] {
		return CaptureInventorySwapObjectState(from, BIGPOCK1POS) == objectFingerprint && !destination.exists();
	};
	TransferInventoryItemCommand sentinel; sentinel.expectedWorldGeneration = 999;
	const auto rejects = [&](const char* reason) {
		CHECK(!PrepareTransferInventoryItemCommand(from, to, BIGPOCK1POS, BIGPOCK2POS, sentinel) &&
			sentinel.expectedWorldGeneration == 999 && dispatch(command).status == SimulationCommandDispatchStatus::Discarded &&
			unchanged() && IsJa2TacticalWorldIntegrityValid(), reason);
	};
	sender.actionPoints().current() = 2;
	rejects("sender with 2 AP cannot enter native 3 AP admission gate");
	sender.actionPoints().current() = 20;
	receiver.actionPoints().current() = 2;
	rejects("receiver with 2 AP cannot spend someone else's unavailable AP");
	receiver.actionPoints().current() = 20;
	receiver.position().gridNo() = origin + 4;
	rejects("out-of-range recipient rejects without moving actors or items");
	receiver.position().gridNo() = origin + 1;
	receiver.position().level() = SECOND_LEVEL;
	rejects("different elevation rejects");
	receiver.position().level() = FIRST_LEVEL;
	sender.perception().setBlindness(1);
	rejects("native sight denial rejects even an adjacent same-level recipient");
	sender.perception().setBlindness(0);
	receiver.vitals().health() = 1;
	rejects("unconscious recipient is outside this transfer slice");
	receiver.vitals().health() = 100;
	receiver.animationActivity().nonInterruptible() = TRUE;
	rejects("busy recipient cannot be interrupted by transfer");
	receiver.animationActivity().nonInterruptible() = FALSE;
	// Armed mercs settle into stationary aim poses after combat movement. Either
	// role may be aiming; unsettled fire-ready and firing states still own the actor.
	for (TacticalActor* aiming : {&sender, &receiver})
	{
		for (const UINT16 aim : {UINT16(AIM_RIFLE_STAND), UINT16(AIM_RIFLE_CROUCH), UINT16(AIM_RIFLE_PRONE),
				UINT16(AIM_DUAL_STAND), UINT16(AIM_DUAL_CROUCH), UINT16(AIM_DUAL_PRONE), UINT16(AIM_ALTERNATIVE_STAND),
				UINT16(PUNCH_BREATH), UINT16(NINJA_BREATH), UINT16(KNIFE_BREATH)})
		{
			aiming->animationPlayback().state() = aim;
			TransferInventoryItemCommand aimed;
			CHECK(PrepareTransferInventoryItemCommand(from, to, BIGPOCK1POS, BIGPOCK2POS, aimed) &&
				(aiming == &sender ? aimed.expectedAnimationState : aimed.expectedTargetAnimationState) == aim &&
				aimed.expectedActionPointCost == command.expectedActionPointCost && unchanged() &&
				sender.actionPoints().current() == 20 && receiver.actionPoints().current() == 20,
				"settled aim pose prepares a pocket transfer for either role at the stock cost without effects");
		}
		for (const UINT16 busy : {UINT16(KNIFE_GOTOBREATH), UINT16(KNIFE_ENDBREATH), UINT16(SHOOT_RIFLE_STAND)})
		{
			aiming->animationPlayback().state() = busy;
			rejects("unsettled fire-ready and firing poses cannot transfer");
		}
		const auto movement = aiming->movement(); const auto pathing = aiming->pathing();
		aiming->animationPlayback().state() = WALKING;
		aiming->pathing().pathSize() = 4; aiming->pathing().pathIndex() = 1;
		aiming->pathing().finalDestinationGrid() = aiming->position().gridNo() + 3;
		rejects("a merc who still walks neither gives nor takes");
		aiming->movement().setOutOfActionPoints(true);
		TransferInventoryItemCommand halfway;
		CHECK(PrepareTransferInventoryItemCommand(from, to, BIGPOCK1POS, BIGPOCK2POS, halfway) && unchanged(),
			"either of the two may be halted on the way");
		aiming->movement() = movement; aiming->pathing() = pathing;
		aiming->animationPlayback().state() = CROUCHING;
	}
	receiver.roster().team() = ENEMY_TEAM;
	rejects("non-player recipient rejects");
	receiver.roster().team() = OUR_TEAM;
	is_client = true;
	rejects("legacy networking cannot execute authoritative transfer");
	is_client = false;
	destination.ubMission = 1;
	rejects("noncanonical empty destination rejects");
	destination.initialize();
	MakeObject(destination, COMBAT_KNIFE, 1, 90);
	CHECK(!PrepareTransferInventoryItemCommand(from, to, BIGPOCK1POS, BIGPOCK2POS, sentinel) &&
		dispatch(command).status == SimulationCommandDispatchStatus::Discarded && destination.usItem == COMBAT_KNIFE,
		"occupied destination cannot exchange or merge");
	destination.initialize();
	source[0]->data.sObjectFlag ^= 1;
	CHECK(dispatch(command).status == SimulationCommandDispatchStatus::Discarded && !destination.exists(),
		"stale ordinary metadata discards retained command");
	source[0]->data.sObjectFlag ^= 1;
	TransferInventoryItemCommand stale = command;
	++stale.target.incarnation;
	CHECK(dispatch(stale).status == SimulationCommandDispatchStatus::Discarded && unchanged(), "stale target incarnation rejects");
	stale = command; ++stale.expectedWorldGeneration;
	CHECK(dispatch(stale).status == SimulationCommandDispatchStatus::Discarded && unchanged(), "stale world rejects");
	stale = command; ++stale.expectedTurnSerial;
	CHECK(dispatch(stale).status == SimulationCommandDispatchStatus::Discarded && unchanged(), "stale turn rejects");
	CHECK(!PrepareTransferInventoryItemCommand(from, from, BIGPOCK1POS, BIGPOCK2POS, sentinel) &&
		!PrepareTransferInventoryItemCommand(from, to, BIGPOCK1POS, VESTPOCKPOS, sentinel),
		"same actor and worn LBE destinations are unsupported");
	MakeObject(source[0]->attachments.front(), DEFAULT_VEST, 1, 80);
	source[0]->attachments.front()[0]->data.bTrap = 1;
	CHECK(!PrepareTransferInventoryItemCommand(from, to, BIGPOCK1POS, BIGPOCK2POS, sentinel) &&
		dispatch(command).status == SimulationCommandDispatchStatus::Discarded,
		"a source graph with an unsupported attachment is not an ordinary transferable stack");
	source[0]->attachments.front().initialize();
	gGameOptions.ubInventorySystem = INVENTORY_NEW;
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
	CHECK(PrepareTransferInventoryItemCommand(from, to, BIGPOCK1POS, BIGPOCK2POS, command),
		"native default-LBE ordinary pocket transfer prepares");
	LBEPocketType[1].ItemCapacityPerSize[0] = 1;
	TransferInventoryItemCommand part;
	CHECK(PrepareTransferInventoryItemCommand(from, to, BIGPOCK1POS, BIGPOCK2POS, part) && unchanged(),
		"a pocket that holds less than the stack takes what fits, as with stock's cursor");
	LBEPocketType[1].ItemCapacityPerSize[0] = 4;
	MakeObject(receiver.inventory()[CPACKPOCKPOS], DEFAULT_CPACK, 1, 100);
	receiver.inventory()[CPACKPOCKPOS][0]->data.lbe.bLBE = 1;
	CHECK(!PrepareTransferInventoryItemCommand(from, to, BIGPOCK1POS, BIGPOCK2POS, sentinel) &&
		dispatch(command).status == SimulationCommandDispatchStatus::Discarded && unchanged(),
		"active destination LBE graph is outside ordinary pocket transfer");
	receiver.inventory()[CPACKPOCKPOS].initialize();
	receiver.inventory().zipperFlag() = FALSE;
	CHECK(!PrepareTransferInventoryItemCommand(from, to, BIGPOCK1POS, BIGPOCK4POS, sentinel),
		"closed receiver backpack is inaccessible in combat");
	receiver.inventory().zipperFlag() = TRUE;
	CHECK(PrepareTransferInventoryItemCommand(from, to, BIGPOCK1POS, BIGPOCK4POS, command),
		"crouched receiver with open backpack exposes a fitting ordinary pocket");
	receiver.animationPlayback().state() = STANDING;
	CHECK(!PrepareTransferInventoryItemCommand(from, to, BIGPOCK1POS, BIGPOCK4POS, sentinel) &&
		dispatch(command).status == SimulationCommandDispatchStatus::Discarded && unchanged(),
		"standing receiver cannot access even an open backpack in combat");
	receiver.animationPlayback().state() = CROUCHING;
	gGameOptions.ubInventorySystem = INVENTORY_OLD;
	// These exact native objects remain opaque, untouched and unreplicated as
	// transferable payloads. A pocket transfer never depends on their graph.
	// A trapped object stays opaque.
	MakeObject(sender.inventory()[SECONDHANDPOS], DEFAULT_VEST, 1, 97);
	MakeObject(receiver.inventory()[SECONDHANDPOS], DEFAULT_VEST, 1, 81);
	sender.inventory()[SECONDHANDPOS][0]->data.bTrap = receiver.inventory()[SECONDHANDPOS][0]->data.bTrap = 1;
	const auto* senderOpaqueNode = &sender.inventory()[SECONDHANDPOS].objectStack.front();
	const auto* receiverOpaqueNode = &receiver.inventory()[SECONDHANDPOS].objectStack.front();
	CHECK(CaptureInventorySwapObjectState(from, SECONDHANDPOS) == 0 &&
		CaptureInventorySwapObjectState(to, SECONDHANDPOS) == 0 &&
		PrepareTransferInventoryItemCommand(from, to, BIGPOCK1POS, BIGPOCK2POS, command),
		"normal opaque untouched offhands do not block a pocket-only transfer");
	const auto applied = dispatch(command);
	CHECK(applied.status == SimulationCommandDispatchStatus::Applied && game.commands().empty() &&
		!source.exists() && CaptureInventorySwapObjectState(from, BIGPOCK1POS) == 1 &&
		CaptureInventorySwapObjectState(to, BIGPOCK2POS) == objectFingerprint &&
		&destination.objectStack.front() == originalNode && destination.ubNumberOfObjects == 2 &&
		sender.actionPoints().current() == 18 && receiver.actionPoints().current() == 18,
		"one retained transfer preserves exact whole stack/list nodes and charges native 2 AP to each actor");
	const auto* immediateSender = GetJa2TacticalEntityDirectory().state(from);
	const auto* immediateReceiver = GetJa2TacticalEntityDirectory().state(to);
	CHECK(immediateSender && immediateReceiver && immediateSender->actionPoints == 18 &&
		immediateReceiver->actionPoints == 18,
		"both entity-directory AP states commit immediately, before any observer reconciliation");
	CHECK(&sender.inventory()[SECONDHANDPOS].objectStack.front() == senderOpaqueNode &&
		&receiver.inventory()[SECONDHANDPOS].objectStack.front() == receiverOpaqueNode &&
		sender.inventory()[SECONDHANDPOS][0]->data.objectStatus == 97 &&
		receiver.inventory()[SECONDHANDPOS][0]->data.objectStatus == 81,
		"untouched unsupported offhand objects retain exact storage and values");
	CHECK(dispatch(command).status == SimulationCommandDispatchStatus::Discarded &&
		sender.actionPoints().current() == 18 && receiver.actionPoints().current() == 18,
		"repeated retained command cannot duplicate the item or charge AP again");
	CHECK(PrepareTransferInventoryItemCommand(to, from, BIGPOCK2POS, BIGPOCK1POS, command) &&
		dispatch(command).status == SimulationCommandDispatchStatus::Applied &&
		CaptureInventorySwapObjectState(from, BIGPOCK1POS) == objectFingerprint && !destination.exists(),
		"reverse transfer restores exact original stack, charging both actors again");
	sender.inventory()[SECONDHANDPOS].initialize();
	receiver.inventory()[SECONDHANDPOS].initialize();
	const auto pocketHolds = Item[source.usItem].ubPerPocket;
	Item[source.usItem].ubPerPocket = 1;
	const UINT16 stacked = source.usItem;
	CHECK(PrepareTransferInventoryItemCommand(from, to, BIGPOCK1POS, BIGPOCK2POS, command) &&
		dispatch(command).status == SimulationCommandDispatchStatus::Applied &&
		source.usItem == stacked && source.ubNumberOfObjects == 1 && source.objectStack.size() == 1 &&
		destination.usItem == stacked && destination.ubNumberOfObjects == 1 && destination.objectStack.size() == 1 &&
		IsJa2TacticalWorldIntegrityValid(), "one of the two goes over, the other stays, and none is lost or made");
	Item[stacked].ubPerPocket = pocketHolds;
	source.initialize(); destination.initialize();
	MakeObject(source, FIRSTAIDKIT, 1, 73);
	CHECK(PrepareTransferInventoryItemCommand(from, to, BIGPOCK1POS, HANDPOS, command) &&
		command.handStateFingerprint != 0 && command.targetOffhandStateFingerprint != 0 &&
		dispatch(command).status == SimulationCommandDispatchStatus::Applied &&
		!source.exists() && receiver.inventory()[HANDPOS].usItem == FIRSTAIDKIT &&
		IsJa2TacticalWorldIntegrityValid(), "hand-involved transfer retains complete ordinary hand proofs and native equipment continuation");
	immediateReceiver = GetJa2TacticalEntityDirectory().state(to);
	CHECK(immediateReceiver && immediateReceiver->loadout.primaryHand.item == FIRSTAIDKIT &&
		immediateReceiver->handMedicalKitPoints == 73 &&
		immediateReceiver->actionPoints == receiver.actionPoints().current(),
		"receiver equipped medical loadout, kit points and AP synchronize at dispatch completion");

	// 11.21: stock's pass by a click on a teammate (Interface Items.cpp,
	// HandleItemPointerClick): AutoPlaceObject into him at stock's 3 AP each;
	// pocket 255 pins his whole inventory instead of one empty slot.
	receiver.inventory()[HANDPOS].initialize();
	MakeObject(source, FIRSTAIDKIT, 2, 66);
	sender.actionPoints().current() = 20;
	receiver.actionPoints().current() = 20;
	TransferInventoryItemCommand pass;
	CHECK(PrepareTransferInventoryItemCommand(from, to, BIGPOCK1POS, TransferInventoryAutoPlaceSlot, pass) &&
		pass.destinationSlot == TransferInventoryAutoPlaceSlot && pass.expectedActionPointCost == 3 &&
		pass.destinationStateFingerprint != 0 && pass.handStateFingerprint == 0 &&
		IsStructurallyValidSimulationCommand(SimulationCommand{pass}),
		"the world-click pass is prepared at stock's 3 AP with the teammate's whole inventory pinned");
	std::vector<std::uint8_t> passBytes, passAgain;
	std::vector<RecordedSimulationCommand> passDecoded;
	std::uint64_t passDropped = 5;
	CHECK(EncodeSimulationCommandJournal({RecordedSimulationCommand{7, 11, CommandJournalStatus::Queued,
			SimulationCommand{pass}}}, 0, passBytes) &&
		DecodeSimulationCommandJournal(passBytes, passDecoded, passDropped) == SimulationCommandJournalDecodeResult::Success &&
		EncodeSimulationCommandJournal(passDecoded, passDropped, passAgain) && passAgain == passBytes,
		"the pass journals as the same transfer command with slot 255");
	const auto kitsOf = [](const TacticalActor& merc) {
		unsigned total = 0;
		for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot)
			if (merc.inventory()[slot].exists() && merc.inventory()[slot].usItem == FIRSTAIDKIT)
				total += merc.inventory()[slot].ubNumberOfObjects;
		return total;
	};
	const unsigned receiverKits = kitsOf(receiver);
	CHECK(dispatch(pass).status == SimulationCommandDispatchStatus::Applied && !source.exists() &&
		kitsOf(receiver) == receiverKits + 2 && sender.actionPoints().current() == 17 &&
		receiver.actionPoints().current() == 17 && IsJa2TacticalWorldIntegrityValid(),
		"the whole stack goes where stock's AutoPlaceObject puts it and both pay stock's 3 AP");
	CHECK(dispatch(pass).status == SimulationCommandDispatchStatus::Discarded && sender.actionPoints().current() == 17 &&
		kitsOf(receiver) == receiverKits + 2, "a replayed pass cannot pass twice or charge again");
	MakeObject(source, FIRSTAIDKIT, 1, 50);
	CHECK(PrepareTransferInventoryItemCommand(from, to, BIGPOCK1POS, TransferInventoryAutoPlaceSlot, pass),
		"a second pass is prepared");
	MakeObject(receiver.inventory()[SMALLPOCK8POS], KEY_1, 1, 100);
	CHECK(dispatch(pass).status == SimulationCommandDispatchStatus::Discarded && source.exists() &&
		sender.actionPoints().current() == 17, "a teammate inventory changed after preparation refuses the pass");
	receiver.inventory()[SMALLPOCK8POS].initialize();
	std::vector<OBJECTTYPE> keptReceiver;
	for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot) keptReceiver.push_back(receiver.inventory()[slot]);
	for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot) MakeObject(receiver.inventory()[slot], COMBAT_KNIFE, 1, 90);
	CHECK(PrepareTransferInventoryItemCommand(from, to, BIGPOCK1POS, TransferInventoryAutoPlaceSlot, pass) &&
		dispatch(pass).status == SimulationCommandDispatchStatus::Discarded && source.exists() &&
		source.ubNumberOfObjects == 1 && sender.actionPoints().current() == 17 &&
		receiver.actionPoints().current() == 17 && IsJa2TacticalWorldIntegrityValid(),
		"with no room nothing moves and nobody pays");
	for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot) receiver.inventory()[slot] = keptReceiver[slot];
	source.initialize();
	for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot)
		if (receiver.inventory()[slot].exists() && receiver.inventory()[slot].usItem == FIRSTAIDKIT)
			receiver.inventory()[slot].initialize();

	// Stock's item cursor with part of a stack: split, joined, put down one by one
	// and handed over. Whatever is repeated, stale or refused, no kit is made or lost.
	{
		using Answer = DedicatedCoopItemAnswer;
		using Status = SimulationCommandDispatchStatus;
		std::vector<OBJECTTYPE> keptSender;
		keptReceiver.clear();
		for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot)
		{
			keptSender.push_back(sender.inventory()[slot]);
			keptReceiver.push_back(receiver.inventory()[slot]);
			sender.inventory()[slot].initialize();
			receiver.inventory()[slot].initialize();
		}
		const auto rested = [&] { sender.actionPoints().current() = receiver.actionPoints().current() = 100; };
		rested();
		OBJECTTYPE& first = sender.inventory()[BIGPOCK1POS];
		OBJECTTYPE& second = sender.inventory()[BIGPOCK2POS];
		OBJECTTYPE& narrow = sender.inventory()[SMALLPOCK1POS];
		AuthoritativeMoveStackCommand move;
		const auto plan = [&](TacticalEntityId target, std::uint8_t sourceSlot, std::uint8_t slot, std::uint8_t count,
			std::uint8_t object = AnyStackObject) {
			return PrepareAuthoritativeMoveStackCommand(from, target, sourceSlot, slot, count, object, move);
		};
		const auto send = [&](const auto& order) {
			BeginSimulationCommandFrameBudget(++frame, 1);
			return TryDispatchSimulationCommandNow(SimulationCommand{order}).status;
		};
		const auto kits = [&] { return kitsOf(sender) + kitsOf(receiver); };
		const auto holds = [](const OBJECTTYPE& object, unsigned count) {
			return count == 0 ? !object.exists() && object.objectStack.size() <= 1 : object.exists() && object.usItem == FIRSTAIDKIT &&
				object.ubNumberOfObjects == count && object.objectStack.size() == count;
		};
		MakeObject(first, FIRSTAIDKIT, 3, 73);
		first[1]->data.objectStatus = 40;
		CHECK(plan(from, BIGPOCK1POS, BIGPOCK2POS, 1, 1) == Answer::Ready && send(move) == Status::Applied &&
			holds(first, 2) && holds(second, 1) && second[0]->data.objectStatus == 40 &&
			first[0]->data.objectStatus == 73 && first[1]->data.objectStatus == 73 &&
			sender.actionPoints().current() == 100 - move.expectedActionPointCost,
			"the kit the player chose in the stack goes, and the others stay");
		CHECK(send(move) == Status::Discarded && kits() == 3 && holds(first, 2) && holds(second, 1),
			"the same order again moves nothing");
		CHECK(plan(from, BIGPOCK1POS, BIGPOCK2POS, 2) == Answer::Ready && send(move) == Status::Applied &&
			holds(first, 0) && holds(second, 3) && CaptureInventorySwapObjectState(from, BIGPOCK1POS) == 1,
			"two onto the same item make one stack, and the pocket is really empty");
		CHECK(plan(from, BIGPOCK2POS, SMALLPOCK1POS, 3) == Answer::Ready && send(move) == Status::Applied &&
			holds(second, 1) && holds(narrow, 2), "a small pocket takes what fits, the rest stays where it was");
		CHECK(plan(from, BIGPOCK2POS, SMALLPOCK1POS, 1) == Answer::NoRoom && kits() == 3, "a full pocket takes none");
		CHECK(plan(from, BIGPOCK2POS, BIGPOCK1POS, 2) == Answer::NotNow &&
			plan(from, SMALLPOCK1POS, BIGPOCK1POS, 1, 2) == Answer::NotNow &&
			plan(from, BIGPOCK3POS, BIGPOCK1POS, 1) == Answer::NotNow, "no more than there is, and nothing from nothing");
		// What changes between the click and the order.
		CHECK(plan(from, SMALLPOCK1POS, BIGPOCK1POS, 1) == Answer::Ready, "one of two is ready");
		narrow[1]->data.objectStatus = 12;
		CHECK(send(move) == Status::Discarded && holds(narrow, 2) && holds(first, 0), "another stack than the player saw stays whole");
		CHECK(plan(from, SMALLPOCK1POS, BIGPOCK1POS, 1) == Answer::Ready, "and again");
		MakeObject(first, COMBAT_KNIFE, 1, 90);
		CHECK(send(move) == Status::Discarded && holds(narrow, 2) && first.usItem == COMBAT_KNIFE, "so does another pocket");
		// Something else lies there: stock's cursor takes it, here it goes into a free pocket.
		rested();
		CHECK(plan(from, SMALLPOCK1POS, BIGPOCK1POS, 1) == Answer::Ready && move.displacedSlot != NoDisplacedSlot &&
			send(move) == Status::Applied && holds(first, 1) && holds(narrow, 1) &&
			sender.inventory()[move.displacedSlot].usItem == COMBAT_KNIFE && kits() == 3,
			"what lay there makes room and is not lost");
		sender.inventory()[move.displacedSlot].initialize();
		MakeObject(second, COMBAT_KNIFE, 1, 91);
		{
			std::vector<std::size_t> filled;
			for (std::size_t slot = HANDPOS; slot < NUM_INV_SLOTS; ++slot)
				if (!sender.inventory()[slot].exists()) { MakeObject(sender.inventory()[slot], KEY_1, 1, 100); filled.push_back(slot); }
			CHECK(plan(from, BIGPOCK1POS, BIGPOCK2POS, 1) == Answer::NoRoom && second.usItem == COMBAT_KNIFE,
				"with no free pocket for it the other item stays, and so does the kit");
			for (const std::size_t slot : filled) sender.inventory()[slot].initialize();
		}
		second.initialize();
		// Two single things of which a pocket holds one: that is stock's exchange.
		Item[FIRSTAIDKIT].ubPerPocket = 1;
		MakeObject(first, FIRSTAIDKIT, 1, 73);
		MakeObject(second, FIRSTAIDKIT, 1, 50);
		CHECK(plan(from, BIGPOCK1POS, BIGPOCK2POS, 1) == Answer::Exchange && holds(first, 1) && holds(second, 1),
			"one of a kind onto another of it changes places");
		Item[FIRSTAIDKIT].ubPerPocket = 4;
		second.initialize();
		narrow.initialize();
		// To the teammate: into a pocket, onto the same item, and with a click on them.
		OBJECTTYPE& theirs = receiver.inventory()[BIGPOCK2POS];
		MakeObject(first, FIRSTAIDKIT, 4, 73);
		rested();
		CHECK(plan(to, BIGPOCK1POS, BIGPOCK2POS, 1) == Answer::Ready && send(move) == Status::Applied &&
			holds(first, 3) && holds(theirs, 1) && sender.actionPoints().current() == 98 && receiver.actionPoints().current() == 98,
			"one of four goes into a teammate's pocket for stock's points");
		CHECK(send(move) == Status::Discarded && kits() == 4, "once");
		CHECK(plan(to, BIGPOCK1POS, BIGPOCK2POS, 1) == Answer::Ready && send(move) == Status::Applied &&
			holds(first, 2) && holds(theirs, 2), "and one more joins it");
		MakeObject(receiver.inventory()[BIGPOCK3POS], COMBAT_KNIFE, 1, 90);
		CHECK(plan(to, BIGPOCK1POS, BIGPOCK3POS, 1) == Answer::NoRoom && kits() == 4, "something else there is not exchanged");
		rested();
		CHECK(plan(to, BIGPOCK1POS, AuthoritativeStackFreePlace, 1) == Answer::Ready && send(move) == Status::Applied &&
			holds(first, 1) && kitsOf(receiver) == 3 && kits() == 4 && sender.actionPoints().current() == 97 &&
			receiver.actionPoints().current() == 97, "the click on a teammate gives them one of the two");
		CHECK(send(move) == Status::Discarded && kits() == 4, "and not a second time");
		for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot) MakeObject(receiver.inventory()[slot], COMBAT_KNIFE, 1, 90);
		CHECK(plan(to, BIGPOCK1POS, AuthoritativeStackFreePlace, 1) == Answer::NoRoom && holds(first, 1), "a full teammate takes none");
		receiver.actionPoints().current() = 2;
		receiver.inventory()[BIGPOCK2POS].initialize();
		CHECK(plan(to, BIGPOCK1POS, BIGPOCK2POS, 1) == Answer::TooFewPoints && holds(first, 1), "nor does one without the points");
		CHECK(IsJa2TacticalWorldIntegrityValid(), "the game is whole after all of it");

		// An attachment comes off and goes into a pocket.
		rested();
		first.initialize();
		MakeObject(second, COMBAT_KNIFE, 1, 80);
		second[0]->attachments.resize(3);
		MakeObject(second[0]->attachments.front(), SILENCER, 1, 66);
		const auto silencer = Item[SILENCER];
		Item[SILENCER].usItemClass = IC_MISC;
		Item[SILENCER].ubPerPocket = 4;
		const auto attached = [&] {
			unsigned found = 0;
			for (const OBJECTTYPE& attachment : second[0]->attachments) found += attachment.exists() ? 1 : 0;
			return found;
		};
		const auto silencers = [&] {
			unsigned found = 0;
			for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot)
				if (sender.inventory()[slot].exists() && sender.inventory()[slot].usItem == SILENCER)
					found += sender.inventory()[slot].ubNumberOfObjects;
			return found;
		};
		AuthoritativeDetachItemCommand detach;
		const auto off = [&](std::uint8_t object, std::uint8_t attachment, std::uint16_t item, std::uint8_t slot) {
			return PrepareAuthoritativeDetachItemCommand(from, BIGPOCK2POS, object, attachment, item, slot, detach);
		};
		CHECK(off(0, 0, FIRSTAIDKIT, 255) == Answer::NotNow && off(0, 1, SILENCER, 255) == Answer::NotNow &&
			off(1, 0, SILENCER, 255) == Answer::NotNow, "only the attachment the player saw, where it was");
		Item[SILENCER].inseparable = TRUE;
		CHECK(off(0, 0, SILENCER, 255) == Answer::NotNow, "what cannot come off stays on");
		Item[SILENCER].inseparable = FALSE;
		CHECK(off(0, 0, SILENCER, BIGPOCK2POS) != Answer::Ready && off(0, 0, SILENCER, BIGPOCK1POS) == Answer::Ready &&
			detach.destinationSlot == BIGPOCK1POS, "it goes into the pocket the player clicked");
		second[0]->data.objectStatus = 79;
		CHECK(send(detach) == Status::Discarded && attached() == 1 && silencers() == 0, "not from another thing than they saw");
		CHECK(off(0, 0, SILENCER, BIGPOCK1POS) == Answer::Ready && send(detach) == Status::Applied && attached() == 0 &&
			first.usItem == SILENCER && first.ubNumberOfObjects == 1 && first[0]->data.objectStatus == 66 &&
			second.usItem == COMBAT_KNIFE && silencers() == 1, "off it comes, as it was");
		CHECK(send(detach) == Status::Discarded && silencers() == 1, "and only once");
		MakeObject(second[0]->attachments.front(), SILENCER, 1, 67);
		CHECK(off(0, 0, SILENCER, BIGPOCK1POS) == Answer::NoRoom && attached() == 1, "a pocket in use takes no attachment");
		CHECK(off(0, 0, SILENCER, HEAD1POS) == Answer::NotNow && attached() == 1, "nor does it go straight onto the merc");
		CHECK(off(0, 0, SILENCER, 255) == Answer::Ready && detach.destinationSlot != BIGPOCK1POS &&
			send(detach) == Status::Applied && attached() == 0 && silencers() == 2 && IsJa2TacticalWorldIntegrityValid(),
			"without a pocket named it goes into a free one");
		Item[SILENCER] = silencer;

		// One magazine of a stack goes into a gun, and the old one of another kind
		// finds only the empty hand: what that means for the merc follows at once.
		{
			auto& line = Message[PlayerReloadsLine];
			const auto pistol = Item[SW38], clip = Item[CLIP38_6], other = Item[CLIP9_15];
			const auto pistolData = Weapon[SW38];
			const auto firstMagazine = Magazine[1], otherMagazine = Magazine[2];
			Item[SW38].usItemClass = IC_GUN;
			Item[SW38].ubPerPocket = 1;
			Weapon[SW38].ubCalibre = 1;
			Weapon[SW38].ubMagSize = 6;
			Weapon[SW38].swapClips = 1;
			Item[CLIP38_6].usItemClass = Item[CLIP9_15].usItemClass = IC_AMMO;
			Item[CLIP38_6].ubPerPocket = Item[CLIP9_15].ubPerPocket = 4;
			Item[CLIP38_6].ubClassIndex = 1;
			Item[CLIP9_15].ubClassIndex = 2;
			Magazine[1].ubCalibre = Magazine[2].ubCalibre = 1;
			Magazine[1].ubMagSize = Magazine[2].ubMagSize = 6;
			Magazine[1].ubAmmoType = 0;
			Magazine[2].ubAmmoType = 1;
			Magazine[1].ubMagType = Magazine[2].ubMagType = 0;
			// Stock's line about the reload needs fonts: too long a text is not shown.
			CHAR16 reloads[255];
			std::copy(std::begin(line), std::end(line), reloads);
			constexpr CHAR16 tooLong[] = L"%600ls";
			std::copy(std::begin(tooLong), std::end(tooLong), line);
			for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot) MakeObject(sender.inventory()[slot], KEY_1, 1, 100);
			OBJECTTYPE& hand = sender.inventory()[HANDPOS];
			hand.initialize();
			MakeObject(first, CLIP38_6, 2, 6);
			MakeObject(second, SW38, 1, 94);
			second[0]->data.gun.ubGunShotsLeft = 4;
			second[0]->data.gun.ubGunAmmoType = 1;
			second[0]->data.gun.usGunAmmoItem = CLIP9_15;
			second[0]->data.gun.bGunAmmoStatus = 100;
			sender.attackSelection().weaponMode() = WM_BURST;
			rested();
			AuthoritativeAttachItemCommand load;
			CHECK(PrepareAuthoritativeAttachItemCommand(from, BIGPOCK1POS, BIGPOCK2POS, load, 0) && send(load) == Status::Applied &&
				second[0]->data.gun.ubGunShotsLeft == 6 && second[0]->data.gun.ubGunAmmoType == 0 &&
				first.usItem == CLIP38_6 && first.ubNumberOfObjects == 1 && first[0]->data.ubShotsLeft == 6 &&
				hand.usItem == CLIP9_15 && hand.ubNumberOfObjects == 1 && hand[0]->data.ubShotsLeft == 4,
				"the old magazine is in the only free place, the hand");
			CHECK(sender.attackSelection().weaponMode() == WM_NORMAL && IsJa2TacticalWorldIntegrityValid(),
				"and the merc no longer aims a burst with it");
			CHECK(send(load) == Status::Discarded && first.ubNumberOfObjects == 1 && hand.ubNumberOfObjects == 1, "once");
			sender.attackSelection().weaponMode() = WM_NORMAL;
			std::copy(std::begin(reloads), std::end(reloads), line);
			Item[SW38] = pistol; Item[CLIP38_6] = clip; Item[CLIP9_15] = other;
			Weapon[SW38] = pistolData;
			Magazine[1] = firstMagazine; Magazine[2] = otherMagazine;
		}

		for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot)
		{
			sender.inventory()[slot] = keptSender[slot];
			receiver.inventory()[slot] = keptReceiver[slot];
		}
	}

	// Verify real held-equipment consequences on BOTH actors, including palette
	// updates. These bounded in-memory definitions do not touch installed data.
	receiver.inventory()[HANDPOS].initialize();
	gGameOptions.ubInventorySystem = INVENTORY_NEW;
	Item[SW38].usItemClass = IC_GUN;
	Item[SW38].ubPerPocket = 1;
	Item[SW38].usItemFlag &= ~ITEM_twohanded;
	Weapon[SW38].ubShotsPerBurst = 0;
	// Stock's placement clamps the rounds to the magazine (CleanUpItemStats).
	Weapon[SW38].ubMagSize = 6;
	Weapon[SW38].NoSemiAuto = FALSE;
	Item[SW38].camobonus = 5;
	Item[SW38].urbanCamobonus = 7;
	Item[SW38].desertCamobonus = 9;
	Item[SW38].snowCamobonus = 11;
	gGameExternalOptions.bCamoKitArea = 90;
	MakeObject(sender.inventory()[HANDPOS], SW38, 1, 94);
	sender.inventory()[HANDPOS][0]->data.gun.ubGunShotsLeft = 6;
	sender.inventory()[HANDPOS][0]->data.gun.usGunAmmoItem = CLIP38_6;
	sender.inventory()[HANDPOS][0]->data.gun.bGunAmmoStatus = 100;
	sender.inventory()[HANDPOS][0]->data.gun.ubGunState = GS_CARTRIDGE_IN_CHAMBER;
	SGPPaletteEntry palette[256]{};
	palette[17].peRed = 87;
	palette[17].peGreen = 43;
	palette[17].peBlue = 19;
	video.pPaletteEntry = palette;
	gubAnimSurfaceIndex[REGMALE][STANDING] = 0;
	gubAnimSurfaceItemSubIndex[REGMALE][STANDING] = INVALID_ANIMATION;
	for (auto* actor : {&sender, &receiver})
	{
		actor->camouflage().jungleApplied() = 1;
		actor->camouflage().urbanApplied() = 2;
		actor->camouflage().desertApplied() = 3;
		actor->camouflage().snowApplied() = 4;
		actor->actionPoints().current() = 100;
		CHECK(ApplyEquipmentBonusesChecked(*actor), "initial native held-equipment bonuses refresh");
	}
	const auto wornIs = [](const TacticalActor& actor, bool held) {
		return actor.camouflage().jungleWorn() == (held ? 5 : 0) &&
			actor.camouflage().urbanWorn() == (held ? 7 : 0) &&
			actor.camouflage().desertWorn() == (held ? 9 : 0) &&
			actor.camouflage().snowWorn() == (held ? 10 : 0) &&
			actor.camouflage().jungleApplied() == 1 && actor.camouflage().urbanApplied() == 2 &&
			actor.camouflage().desertApplied() == 3 && actor.camouflage().snowApplied() == 4;
	};
	const auto gunFingerprint = CaptureInventorySwapObjectState(from, HANDPOS);
	CHECK(wornIs(sender, true) && wornIs(receiver, false) && gunFingerprint != 0 &&
		sender.palette().base8() && sender.palette().base8()[17].peRed == 87,
		"donor's held gun contributes actual native camo and a registered palette");
	CHECK(PrepareTransferInventoryItemCommand(from, to, HANDPOS, HANDPOS, command) &&
		dispatch(command).status == SimulationCommandDispatchStatus::Applied &&
		!sender.inventory()[HANDPOS].exists() && CaptureInventorySwapObjectState(to, HANDPOS) == gunFingerprint &&
		wornIs(sender, false) && wornIs(receiver, true) &&
		sender.actionPoints().current() == 98 && receiver.actionPoints().current() == 98 &&
		receiver.palette().base8() && receiver.palette().base8()[17].peRed == 87,
		"hand-to-hand transfer removes donor and applies recipient worn camo, preserves object and charges both AP");
	CHECK(PrepareTransferInventoryItemCommand(to, from, HANDPOS, HANDPOS, command) &&
		dispatch(command).status == SimulationCommandDispatchStatus::Applied &&
		!receiver.inventory()[HANDPOS].exists() && CaptureInventorySwapObjectState(from, HANDPOS) == gunFingerprint &&
		wornIs(sender, true) && wornIs(receiver, false) &&
		sender.actionPoints().current() == 96 && receiver.actionPoints().current() == 96 &&
		IsJa2TacticalWorldIntegrityValid(),
		"hand transfer return restores exact donor gun/camo and clears recipient bonuses without changing applied camo");
	// 11.21: a gun passed with the world click lands in the teammate's empty hand
	// (stock's AutoPlaceObject); both hands' equipment continuation follows.
	TransferInventoryItemCommand gunPass;
	CHECK(PrepareTransferInventoryItemCommand(from, to, HANDPOS, TransferInventoryAutoPlaceSlot, gunPass) &&
		dispatch(gunPass).status == SimulationCommandDispatchStatus::Applied &&
		// Stock's PlaceObject adjusts a gun placed in a hand, so the same gun,
		// rounds and condition rather than the exact object fingerprint.
		!sender.inventory()[HANDPOS].exists() && receiver.inventory()[HANDPOS].usItem == SW38 &&
		receiver.inventory()[HANDPOS][0]->data.gun.ubGunShotsLeft == 6 &&
		receiver.inventory()[HANDPOS][0]->data.gun.bGunStatus == 94 &&
		wornIs(sender, false) && wornIs(receiver, true) &&
		sender.actionPoints().current() == 93 && receiver.actionPoints().current() == 93 &&
		IsJa2TacticalWorldIntegrityValid(),
		"the passed gun goes into the empty hand with its worn camo, at stock's 3 AP each");
	// Stock's pass takes the object from any slot; a worn vest goes with what its
	// pockets hold and is put on by a teammate who wears none.
	{
		constexpr UINT16 Vest = 435;
		gGameOptions.ubInventorySystem = INVENTORY_NEW;
		LoadBearingEquipment.resize(2); LoadBearingEquipment[1] = LoadBearingEquipment[0];
		LoadBearingEquipment[1].lbeClass = VEST_PACK; LoadBearingEquipment[1].lbeFilledSize = 5;
		LBEPocketType.resize(4);
		for (auto& type : LBEPocketType) { type.pType = 1; type.ItemCapacityPerSize.assign(15, 0); type.ItemCapacityPerSize[0] = 4; }
		gGameExternalOptions.guiMaxItemSize = 14;
		Item[Vest].usItemClass = IC_LBEGEAR; Item[Vest].ubClassIndex = 1; Item[Vest].ubPerPocket = 1; Item[Vest].ItemSize = 1;
		for (auto* merc : {&sender, &receiver})
		{
			for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot) merc->inventory()[slot].initialize();
			for (const UINT8 hand : {UINT8(HANDPOS), UINT8(SECONDHANDPOS)}) MakeObject(merc->inventory()[hand], FIRSTAIDKIT, 1, 50);
			merc->actionPoints().current() = 100;
		}
		MakeObject(sender.inventory()[VESTPOCKPOS], Vest, 1, 80);
		MakeObject(sender.inventory()[SMALLPOCK4POS], FIRSTAIDKIT, 2, 73);
		const auto held = CaptureInventorySwapObjectState(from, SMALLPOCK4POS);
		const auto contentsAtRest = LBEArray.size();
		TransferInventoryItemCommand vestPass;
		CHECK(PrepareTransferInventoryItemCommand(from, to, VESTPOCKPOS, TransferInventoryAutoPlaceSlot, vestPass) &&
			dispatch(vestPass).status == SimulationCommandDispatchStatus::Applied &&
			!sender.inventory()[VESTPOCKPOS].exists() && !sender.inventory()[SMALLPOCK4POS].exists() &&
			receiver.inventory()[VESTPOCKPOS].usItem == Vest && CaptureInventorySwapObjectState(to, SMALLPOCK4POS) == held &&
			LBEArray.size() == contentsAtRest && sender.actionPoints().current() == 97 &&
			receiver.actionPoints().current() == 97 && IsJa2TacticalWorldIntegrityValid(),
			"a passed vest arrives on the teammate with what it held");
		// A teammate who wears one already has no pocket for a filled one.
		MakeObject(sender.inventory()[VESTPOCKPOS], Vest, 1, 60);
		MakeObject(sender.inventory()[SMALLPOCK4POS], FIRSTAIDKIT, 2, 73);
		CHECK(PrepareTransferInventoryItemCommand(from, to, VESTPOCKPOS, TransferInventoryAutoPlaceSlot, vestPass) &&
			dispatch(vestPass).status == SimulationCommandDispatchStatus::Discarded &&
			sender.inventory()[VESTPOCKPOS].usItem == Vest && sender.inventory()[VESTPOCKPOS][0]->data.objectStatus == 60 &&
			!sender.inventory()[VESTPOCKPOS].IsActiveLBE(0) && CaptureInventorySwapObjectState(from, SMALLPOCK4POS) == held &&
			LBEArray.size() == contentsAtRest && sender.actionPoints().current() == 97 && IsJa2TacticalWorldIntegrityValid(),
			"with no room for it the vest stays on, with everything in its pockets");
		// The worn vest held onto another of its kind: they change places, which is
		// the order for whole slots. Nothing worn is parted or handed over like a stack.
		{
			using Answer = DedicatedCoopItemAnswer;
			AuthoritativeMoveStackCommand move;
			SwapInventorySlotsCommand change;
			const auto held = [&](TacticalEntityId target, std::uint8_t slot) {
				return PrepareAuthoritativeMoveStackCommand(from, target, VESTPOCKPOS, slot, 1, AnyStackObject, move);
			};
			CHECK(held(from, HANDPOS) == Answer::NotNow && held(from, AuthoritativeStackGround) == Answer::NotNow &&
				held(to, AuthoritativeStackFreePlace) == Answer::NotNow, "worn gear is no stack");
			MakeObject(sender.inventory()[HANDPOS], Vest, 1, 70);
			CHECK(held(from, HANDPOS) == Answer::Exchange && held(to, HANDPOS) == Answer::NotNow &&
				PrepareSwapInventorySlotsCommand(from, VESTPOCKPOS, HANDPOS, change), "two vests of a kind change places");
			BeginSimulationCommandFrameBudget(++frame, 1);
			CHECK(TryDispatchSimulationCommandNow(SimulationCommand{change}).status == SimulationCommandDispatchStatus::Applied &&
				sender.inventory()[VESTPOCKPOS][0]->data.objectStatus == 70 &&
				sender.inventory()[HANDPOS][0]->data.objectStatus == 60 && IsJa2TacticalWorldIntegrityValid(),
				"and both are still there");
		}
	}
	cleanup();
	std::printf("authoritative inventory transfer: %s\n", failures ? "FAIL" : "PASS");
	return failures ? 1 : 0;
}
