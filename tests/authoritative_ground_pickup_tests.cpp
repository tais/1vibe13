// Real pool insertion/removal, retained native pickup and private ledger. All
// fixture objects/map/animation metadata live only in this isolated process.
#include "Animation Cache.h"
#include "Animation Control.h"
#include "Animation Data.h"
#include "CoopInventoryAuthority.h"
#include "Explosion Control.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "Game Clock.h"
#include "CampaignClockAdapter.h"
#include "CampaignLedger.h"
#include "Handle Items.h"
#include "Interface Items.h"
#include "Items.h"
#include "LaptopSave.h"
#include "Overhead.h"
#include "PATHAI.H"
#include "Points.h"
#include "random.h"
#include "renderworld.h"
#include "Simulation Commands.h"
#include "Soldier Profile Constants.h"
#include "SoldierRepository.h"
#include "Squads.h"
#include "TacticalActor.h"
#include "TacticalActorPendingActionTypes.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"
#include "TacticalActorVisibility.h"
#include "TacticalInterruptHost.h"
#include "TacticalWorldAdapter.h"
#include "TacticalWorldItemHost.h"
#include "Timer Control.h"
#include "Weapons.h"
#include "World Items.h"
#include "structure.h"
#include "TacticalActorStateFlags.h"
#include "TileDat.h"
#include "worldman.h"
#include "MemMan.h"
#include "FileMan.h"
#include "World Tile Map.h"
#include "connect.h"
#include "finances.h"
#include "worlddef.h"

#include <vfs/Core/vfs.h>
#include <vfs/Core/Location/vfs_directory_tree.h>

#include <Engine/Adapters/JA2/MemoryTacticalSimulation.h>
#include <Engine/Adapters/JA2/SimulationCommandCodec.h>
#include <Engine/Core/SimulationRandom.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <filesystem>
#include <new>
#include <string>
#include <utility>
#include <vector>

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

// Who becomes hostile or says something once the dialogue queue is empty (opplist.cpp).
extern SoldierID gubShouldBecomeHostileOrSayQuote[];
extern UINT8 gubNumShouldBecomeHostileOrSayQuote;
// Stock's messages; the one line this test needs is no reason to read Text.h.
extern CHAR16 Message[][255];
constexpr std::size_t PlayerReloadsLine = 12; // STR_PLAYER_RELOADS

namespace
{
int failures = 0;
unsigned removalFailures = 0;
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

void FailNativeLocatorRemoval()
{
	++removalFailures;
	throw std::bad_alloc();
}
}

int main(int argc, char** argv)
{
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	const bool removalFailure = argc == 2 && std::strcmp(argv[1], "--removal-failure") == 0;
	CHECK(InstallGameSimulationRandom(0x67726f756e646c6fULL) == GameSimulationRandomInstallError::None,
		"ground fixture installs the authoritative random stream before observing it");
	SimulationRandom* const simulationRandom = GetGameSimulationRandomSource();
	if (!simulationRandom) return 1;
	GameContext& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) &&
		game.markRunning(), "native runtime starts");
	if (failures) return 1;
	auto& repository = GetJa2SoldierRepository();
	repository.initializeSlots();
	ResetJa2TacticalActorRosters();
	ResetJa2TacticalInterruptForNewWorld();
	ResetJa2TacticalWorldItemDirectory();
	CHECK(AllocateWorldTileMap(static_cast<std::uint32_t>(WORLD_MAX)), "logical world exists");
	InitRenderParams(0);
	NotifyJa2TacticalWorldLoaded(1);
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
	gbPlayerNum = OUR_TEAM;
	is_networked = is_client = is_server = false;
	gGameOptions.ubInventorySystem = INVENTORY_OLD;
	gGameOptions.fNewTraitSystem = FALSE;
	APBPConstants[AP_PICKUP_ITEM] = 4;
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0};
	gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{1};
	TacticalActor& actor = *repository.resolve(0);
	TacticalActor& competitor = *repository.resolve(1);
	const INT32 origin = (WORLD_ROWS / 2) * WORLD_COLS + WORLD_COLS / 2;
	for (TacticalActor* merc : {&actor, &competitor})
	{
		const UINT16 slot = merc == &actor ? 0 : 1;
		merc->identity().id() = SoldierID{slot};
		merc->identity().incarnation() = 101 + slot;
		merc->identity().profile() = NO_PROFILE;
		merc->identity().bodyType() = REGMALE;
		merc->roster().active() = merc->roster().inSector() = TRUE;
		merc->roster().team() = OUR_TEAM;
		merc->assignment().current() = FIRST_SQUAD;
		merc->position().gridNo() = origin;
		merc->position().level() = FIRST_LEVEL;
		merc->position().direction() = SOUTH;
		merc->pathing().desiredDirection() = SOUTH;
		merc->animationPlayback().state() = CROUCHING;
		merc->animationPlayback().surface() = 0;
		merc->animationIntent().clearPendingAnimations();
		merc->pendingAction().clearAction();
		merc->vitals().health() = merc->vitals().maximumHealth() = 100;
		merc->vitals().breath() = merc->vitals().maximumBreath() = 100;
		merc->actionPoints().current() = 20;
		merc->fireControl().selectBarrelMode(1);
		CHECK(AdoptJa2TacticalEntity(*merc), "exact actor identity adopted");
	}
	const auto actorId = GetJa2TacticalEntityId(actor);
	const auto competitorId = GetJa2TacticalEntityId(competitor);
	gMAXITEMS_READ = DEFAULT_BPACK + 1;
	Item[FIRSTAIDKIT].usItemClass = IC_MEDKIT;
	Item[FIRSTAIDKIT].ubPerPocket = 4;
	Item[COMBAT_KNIFE].usItemClass = IC_BLADE;
	Item[COMBAT_KNIFE].ubPerPocket = 4;
	Item[KEY_1].usItemClass = IC_KEY;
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
	const auto insertAt = [&](INT32 grid, UINT16 kind, UINT8 quantity, INT16 condition) {
		OBJECTTYPE object;
		MakeObject(object, kind, quantity, condition);
		INT32 slot = -1;
		CHECK(AddItemToPoolAndGetIndex(grid, &object, VISIBLE, FIRST_LEVEL,
			WORLD_ITEM_REACHABLE, 0, NOBODY, &slot) != nullptr && slot >= 0,
			"native pool insertion creates item and renderer links");
		return slot >= 0 ? GetJa2TacticalWorldItemId(static_cast<UINT32>(slot)) : TacticalWorldItemId{};
	};
	const auto insert = [&](UINT16 kind, UINT8 quantity, INT16 condition) {
		return insertAt(origin, kind, quantity, condition);
	};
	const auto cleanup = [&] {
		for (std::size_t slot = 0; slot < gWorldItems.size(); ++slot)
			if (gWorldItems[slot].fExists)
				(void)RemoveItemFromPool(gWorldItems[slot].sGridNo, static_cast<INT32>(slot), gWorldItems[slot].ubLevel);
		for (auto* merc : {&actor, &competitor}) { merc->palette().reset(); merc->animationCache().reset(); }
		gAnimSurfaceDatabase[0] = retainedSurface;
		ReleaseWorldTileMap();
	};
	const TacticalWorldItemId itemId = insert(FIRSTAIDKIT, 2, 73);
	if (!itemId.valid()) { cleanup(); return 1; }
	const auto worldObject = [&]() -> OBJECTTYPE& { return ResolveJa2TacticalWorldItem(itemId)->object; };
	worldObject().ubMission = 7;
	worldObject().fFlags = OBJECT_MODIFIED;
	worldObject()[0]->data.sRepairThreshold = 79;
	worldObject()[0]->data.sObjectFlag = 0x1020304050607080ULL;
	worldObject()[0]->data.bTemperature = 12.5f;
	worldObject()[0]->attachments.resize(4);
	const auto* originalNode = &worldObject().objectStack.front();
	OBJECTTYPE& destination = actor.inventory()[BIGPOCK2POS];
	std::uint64_t frame = 0;
	const auto dispatch = [&](const AuthoritativePickupWorldItemCommand& command) {
		BeginSimulationCommandFrameBudget(++frame, 1);
		return TryDispatchSimulationCommandNow(SimulationCommand{command});
	};
	AuthoritativePickupWorldItemCommand command;
	CHECK(PrepareAuthoritativePickupWorldItemCommand(actorId, itemId, BIGPOCK2POS, command),
		"server prepares exact stable item, whole object, pool, empty slot, actor and native AP proofs");
	if (!command.expectedWorldGeneration) { cleanup(); return 1; }
	CHECK(command.expectedActionPointCost == 4, "same-tile pickup uses native AP_PICKUP_ITEM");
	const auto objectFingerprint = command.sourceStateFingerprint;
	TacticalCoopGroundItemCandidate candidate;
	CHECK(CaptureCoopPickupGroundItem(actorId, itemId, candidate) && candidate.item == itemId &&
		candidate.grid == origin && candidate.level == FIRST_LEVEL && candidate.objectStateFingerprint == objectFingerprint,
		"projection captures exact authority identity and ordinary object state");
	if (removalFailure)
	{
		ITEM_POOL* pool = nullptr;
		CHECK(GetItemPool(origin, &pool, FIRST_LEVEL) && pool, "real item pool exists for callback fault");
		SetItemPoolLocatorWithCallback(pool, FailNativeLocatorRemoval);
		const auto result = dispatch(command);
		CHECK(removalFailures == 1 && result.status == SimulationCommandDispatchStatus::RetryDeferred &&
			!IsJa2TacticalWorldIntegrityValid() && game.commands().size() == 1 &&
			CaptureInventorySwapObjectState(actorId, BIGPOCK2POS) == objectFingerprint &&
			&destination.objectStack.front() == originalNode && actor.actionPoints().current() == 20,
			"native removal callback failure after object move poisons world without Applied or AP charge");
		BeginSimulationCommandFrameBudget(++frame, 8);
		const auto retry = ExecuteSimulationCommandsThrough(game.runtime().simulationTicks().completedTickSequence(), 8);
		CHECK(retry.discarded == 1 && retry.applied == 0 && game.commands().empty() &&
			CaptureInventorySwapObjectState(actorId, BIGPOCK2POS) == objectFingerprint && actor.actionPoints().current() == 20,
			"failed parent cannot replay the mutation or charge AP");
		for (const auto& record : game.commandJournal().snapshot())
			if (record.sequence == result.sequence)
				CHECK(record.status != CommandJournalStatus::Applied, "failed pickup never journals Applied");
		cleanup();
		return failures ? 1 : 0;
	}

	ITEM_POOL* discoveryPool = nullptr;
	CHECK(GetItemPool(origin, &discoveryPool, FIRST_LEVEL) && discoveryPool, "discovery fixture has real pool links");
	if (!discoveryPool) { cleanup(); return 1; }
	const auto inspectNearby = [&](TacticalEntityId requestedActor, TacticalWorldItemId requestedItem,
		bool expected, const char* reason) {
		const auto beforeAP = actor.actionPoints().current();
		const auto beforeCompetitorAP = competitor.actionPoints().current();
		const auto beforeActorGrid = actor.position().gridNo();
		const auto beforeActorLevel = actor.position().level();
		const auto beforeWorldFlags = GetMapElement(origin).uiFlags;
		const auto beforeRenderFlags = GetRenderFlags();
		const auto beforePoolFlags = discoveryPool->usFlags;
		const auto beforePoolVisibility = discoveryPool->bVisible;
		const auto beforeItemFlags = gWorldItems[itemId.slot].usFlags;
		const auto beforeItemVisibility = gWorldItems[itemId.slot].bVisible;
		const auto beforeItemMirror = gWorldItems[itemId.slot].uiUniqueWorldItemIdValue;
		const auto beforeDirectorySequence = GetJa2TacticalWorldItemDirectory().nextIncarnation();
		const auto beforeDirectoryCount = GetJa2TacticalWorldItemDirectory().activeCount();
		const auto beforeRandom = simulationRandom->checkpoint();
		const auto beforeRandomEpoch = simulationRandom->consumptionEpoch();
		const auto beforeTick = game.runtime().simulationTicks().completedTickSequence();
		const auto beforeCommands = game.commands().size();
		const auto* beforeNode = &worldObject().objectStack.front();
		TacticalCoopGroundItemCandidate nearby{TacticalWorldItemId{99, 999}, 123, 1, 42};
		const bool captured = CaptureCoopNearbyLootItem(requestedActor, requestedItem, nearby);
		CHECK(captured == expected, reason);
		if (captured)
		{
			const WORLDITEM* selected = ResolveJa2TacticalWorldItem(requestedItem);
			CHECK(selected && nearby.item == requestedItem && nearby.grid == selected->sGridNo &&
				nearby.level == selected->ubLevel && nearby.objectStateFingerprint == objectFingerprint,
				"nearby discovery preserves exact identity, location and whole-object proof");
		}
		else
			CHECK(nearby.item == (TacticalWorldItemId{99, 999}) && nearby.grid == 123 && nearby.level == 1 &&
				nearby.objectStateFingerprint == 42, "failed nearby discovery preserves every output field");
		CHECK(actor.actionPoints().current() == beforeAP && competitor.actionPoints().current() == beforeCompetitorAP &&
			actor.position().gridNo() == beforeActorGrid && actor.position().level() == beforeActorLevel &&
			GetMapElement(origin).uiFlags == beforeWorldFlags && GetRenderFlags() == beforeRenderFlags &&
			discoveryPool->usFlags == beforePoolFlags && discoveryPool->bVisible == beforePoolVisibility &&
			gWorldItems[itemId.slot].usFlags == beforeItemFlags && gWorldItems[itemId.slot].bVisible == beforeItemVisibility &&
			gWorldItems[itemId.slot].uiUniqueWorldItemIdValue == beforeItemMirror &&
			GetJa2TacticalWorldItemDirectory().nextIncarnation() == beforeDirectorySequence &&
			GetJa2TacticalWorldItemDirectory().activeCount() == beforeDirectoryCount &&
			simulationRandom->checkpoint() == beforeRandom && simulationRandom->consumptionEpoch() == beforeRandomEpoch &&
			game.runtime().simulationTicks().completedTickSequence() == beforeTick && game.commands().size() == beforeCommands &&
			&worldObject().objectStack.front() == beforeNode && !destination.exists() && gpItemPointer == nullptr,
			"nearby discovery never changes AP, pose, world/pool/reveal flags, identity, RNG, clocks, commands or object storage");
	};
	inspectNearby(actorId, itemId, true, "same-tile ordinary loot is also a nearby candidate");
	actor.position().gridNo() = origin + 1;
	inspectNearby(actorId, itemId, true, "adjacent discovered loot is available without moving the actor");
	CHECK(!CaptureCoopPickupGroundItem(actorId, itemId, candidate), "nearby discovery does not widen exact-tile pickup projection");
	AuthoritativePickupWorldItemCommand nearbyPickup;
	CHECK(!PrepareAuthoritativePickupWorldItemCommand(actorId, itemId, BIGPOCK2POS, nearbyPickup),
		"nearby discovery does not prepare an adjacent automatic pickup or walking continuation");
	actor.actionPoints().current() = 0;
	actor.animationActivity().nonInterruptible() = TRUE;
	inspectNearby(actorId, itemId, true, "busy zero-AP actor can see already-discovered nearby loot");
	actor.actionPoints().current() = 20;
	actor.animationActivity().nonInterruptible() = FALSE;
	for (const INT32 sign : {-1, 1})
	{
		actor.position().gridNo() = origin + sign * TacticalCoopNearbyLootRadius * (WORLD_COLS + 1);
		inspectNearby(actorId, itemId, true, "diagonal radius-12 edge is inside the bounded Chebyshev search");
		actor.position().gridNo() += sign;
		inspectNearby(actorId, itemId, false, "radius-13 column is outside nearby discovery");
		actor.position().gridNo() = origin + sign * (TacticalCoopNearbyLootRadius + 1) * WORLD_COLS;
		inspectNearby(actorId, itemId, false, "radius-13 row is outside nearby discovery");
	}
	const INT32 edgeGrid = (WORLD_ROWS / 2) * WORLD_COLS + WORLD_COLS - 1;
	const auto edgeItem = insertAt(edgeGrid, FIRSTAIDKIT, 1, 50);
	if (!edgeItem.valid()) { cleanup(); return 1; }
	actor.position().gridNo() = edgeGrid + 1;
	inspectNearby(actorId, edgeItem, false, "consecutive native grid numbers cannot wrap the map row into a nearby tile");
	CHECK(RemoveItemFromPool(edgeGrid, static_cast<INT32>(edgeItem.slot), FIRST_LEVEL), "row-edge fixture removes its real pool");
	actor.position().gridNo() = origin;
	actor.position().level() = SECOND_LEVEL;
	inspectNearby(actorId, itemId, false, "nearby discovery cannot cross floors");
	actor.position().level() = FIRST_LEVEL;
	actor.roster().active() = FALSE;
	inspectNearby(actorId, itemId, false, "inactive actor cannot discover nearby loot");
	actor.roster().active() = TRUE;
	actor.roster().inSector() = FALSE;
	inspectNearby(actorId, itemId, false, "out-of-sector actor cannot discover nearby loot");
	actor.roster().inSector() = TRUE;
	actor.roster().team() = ENEMY_TEAM;
	inspectNearby(actorId, itemId, false, "enemy actor cannot use owner loot projection");
	actor.roster().team() = OUR_TEAM;
	inspectNearby(TacticalEntityId{actorId.slot, actorId.incarnation + 1}, itemId, false, "stale actor identity rejects discovery");
	inspectNearby(actorId, TacticalWorldItemId{itemId.slot, itemId.incarnation + 1}, false, "stale item identity rejects discovery");
	for (const INT32 invalidGrid : {-1, WORLD_MAX})
	{
		actor.position().gridNo() = invalidGrid;
		inspectNearby(actorId, itemId, false, "invalid actor tile is rejected before native tile access");
	}
	actor.position().gridNo() = origin;
	for (const INT32 invalidGrid : {-1, WORLD_MAX})
	{
		gWorldItems[itemId.slot].sGridNo = invalidGrid;
		inspectNearby(actorId, itemId, false, "invalid item's own tile is rejected before native tile access");
	}
	gWorldItems[itemId.slot].sGridNo = origin + 1;
	inspectNearby(actorId, itemId, false, "item location without matching real pool membership cannot become a marker");
	gWorldItems[itemId.slot].sGridNo = origin;
	const auto retainedTacticalFlags = gTacticalStatus.uiFlags;
	gTacticalStatus.uiFlags |= SHOW_ALL_ITEMS;
	CHECK(discoveryPool->bVisible == VISIBLE, "native pool aggregate is visible for individual hidden-item checks");
	for (const INT8 hidden : {INT8(HIDDEN_ITEM), INT8(BURIED), INT8(HIDDEN_IN_OBJECT), INT8(INVISIBLE)})
	{
		gWorldItems[itemId.slot].bVisible = hidden;
		inspectNearby(actorId, itemId, false, "aggregate pool visibility and debug reveal never expose an undiscovered item");
	}
	gWorldItems[itemId.slot].bVisible = VISIBLE;
	gTacticalStatus.uiFlags = retainedTacticalFlags;
	gWorldItems[itemId.slot].usFlags |= WORLD_ITEM_DONTRENDER;
	inspectNearby(actorId, itemId, false, "world do-not-render flag excludes nearby markers");
	gWorldItems[itemId.slot].usFlags &= ~WORLD_ITEM_DONTRENDER;
	discoveryPool->usFlags |= WORLD_ITEM_DONTRENDER;
	inspectNearby(actorId, itemId, false, "native renderer pool-node do-not-render flag also excludes nearby markers");
	CHECK(CaptureCoopPickupGroundItem(actorId, itemId, candidate),
		"nearby-only pool render restriction leaves the existing exact-tile pickup predicate unchanged");
	discoveryPool->usFlags &= ~WORLD_ITEM_DONTRENDER;
	inspectNearby(actorId, itemId, true, "restoring fixture flags restores unchanged nearby proof");

	Ja2CoopInventoryAuthority authority;
	CoopSession::CoopOwnerInventorySnapshot ledger, next;
	CHECK(authority.capture(actorId, command.expectedWorldGeneration, ledger) && ledger.groundGrid == origin &&
		ledger.groundLevel == FIRST_LEVEL && !ledger.groundItemsTruncated && ledger.groundItems.size() == 1 &&
		ledger.groundItems[0].id == itemId && ledger.groundItems[0].summary.item == FIRSTAIDKIT &&
		ledger.groundItems[0].summary.statusKind == CoopSession::CoopInventoryStatusKind::MedicalKitPoints &&
		ledger.groundItems[0].summary.resourceTotal == 146,
		"private ledger lists exact same-tile item and whole-stack medical supply points");
	CHECK(ledger.nearbyLoot == (std::vector<CoopSession::CoopNearbyLootMarker>{{origin, FIRST_LEVEL, true}}) &&
		!ledger.nearbyLootTruncated, "private nearby ledger marks the original usable medical pile once");
	CHECK(authority.capture(actorId, command.expectedWorldGeneration, next) && next.inventoryRevision == ledger.inventoryRevision,
		"unchanged ground/item capture retains private revision");
	worldObject()[0]->data.sObjectFlag ^= 1;
	CHECK(authority.capture(actorId, command.expectedWorldGeneration, next) && next.inventoryRevision > ledger.inventoryRevision &&
		next.groundItems == ledger.groundItems, "private ground fingerprint catches same-display metadata changes");
	worldObject()[0]->data.sObjectFlag ^= 1;
	CHECK(authority.capture(actorId, command.expectedWorldGeneration, ledger), "ledger observes restored metadata");
	const auto singleGround = ledger.groundItems;
	// Every class the ordinary-object proof admits can lie under a merc's feet
	// (a fallen merc's belongings, a can, a letter). A capture that refuses one
	// stops the whole server, so each is listed and none fails the merc.
	{
		const UINT32 retainedClass = Item[COMBAT_KNIFE].usItemClass;
		for (const UINT32 itemClass : {UINT32(IC_GUN), UINT32(IC_AMMO), UINT32(IC_BLADE), UINT32(IC_THROWING_KNIFE),
			UINT32(IC_ARMOUR), UINT32(IC_MEDKIT), UINT32(IC_KIT), UINT32(IC_FACE), UINT32(IC_MISC), UINT32(IC_LAUNCHER),
			UINT32(IC_THROWN), UINT32(IC_GRENADE), UINT32(IC_BOMB), UINT32(IC_APPLIABLE), UINT32(IC_KEY),
			UINT32(IC_MONEY), UINT32(IC_LBEGEAR)})
		{
			const auto dropped = insert(COMBAT_KNIFE, 1, 70);
			if (!dropped.valid()) { cleanup(); return 1; }
			Item[COMBAT_KNIFE].usItemClass = itemClass;
			const bool listed = itemClass != IC_MONEY;
			CoopSession::CoopOwnerInventorySnapshot standing;
			CHECK(authority.capture(actorId, command.expectedWorldGeneration, standing) &&
				standing.groundItems.size() == (listed ? 2u : 1u),
				"standing on an item of any class never fails the merc's inventory");
			if (itemClass == IC_MISC || itemClass == IC_APPLIABLE)
				CHECK(std::any_of(standing.groundItems.begin(), standing.groundItems.end(), [&](const auto& item) {
						return item.id == dropped && item.summary.firstCondition == 70 && item.summary.resourceTotal == 0 &&
							item.summary.statusKind == CoopSession::CoopInventoryStatusKind::Unknown; }),
					"a plain misc item is listed with its raw status and no invented meaning");
			Item[COMBAT_KNIFE].usItemClass = retainedClass;
			CHECK(RemoveItemFromPool(origin, static_cast<INT32>(dropped.slot), FIRST_LEVEL), "class fixture cleanup");
		}
		CHECK(authority.capture(actorId, command.expectedWorldGeneration, ledger) && ledger.groundItems == singleGround,
			"the original stack is listed alone again");
	}
	std::vector<TacticalWorldItemId> extraItems;
	extraItems.reserve(65);
	for (unsigned index = 0; index < 65; ++index)
		extraItems.push_back(insert(FIRSTAIDKIT, 1, 40 + index % 30));
	CoopSession::CoopOwnerInventorySnapshot crowded, crowdedAgain;
	const auto readOnlySequence = GetJa2TacticalWorldItemDirectory().nextIncarnation();
	CHECK(authority.capture(actorId, command.expectedWorldGeneration, crowded) && crowded.groundItemsTruncated &&
		crowded.groundItems.size() == CoopSession::MaximumCoopGroundItems && crowded.groundGrid == origin &&
		crowded.groundLevel == FIRST_LEVEL, "66 real native ground items yield a bounded 64-entry truncated projection");
	std::vector<TacticalWorldItemId> expectedIds = extraItems;
	expectedIds.push_back(itemId);
	std::sort(expectedIds.begin(), expectedIds.end());
	for (std::size_t index = 0; index < crowded.groundItems.size(); ++index)
		CHECK(crowded.groundItems[index].id == expectedIds[index] && crowded.groundItems[index].summary.slot == index &&
			ResolveJa2TacticalWorldItem(crowded.groundItems[index].id) != nullptr,
			"bounded ground list uses sorted exact native IDs and dense private indices");
	CHECK(authority.capture(actorId, command.expectedWorldGeneration, crowdedAgain) && crowdedAgain == crowded &&
		GetJa2TacticalWorldItemDirectory().nextIncarnation() == readOnlySequence,
		"separate unchanged crowded capture retains revision and never issues an item identity");
	const auto tailOwnership = insert(OWNERSHIP, 1, 100);
	if (!tailOwnership.valid()) { cleanup(); return 1; }
	ResolveJa2TacticalWorldItem(tailOwnership)->bVisible = HIDDEN_ITEM;
	CHECK(authority.capture(actorId, command.expectedWorldGeneration, crowdedAgain) && crowdedAgain == crowded,
		"a hidden ownership marker after 66 real items is not listed and hides none of them");
	CHECK(RemoveItemFromPool(origin, static_cast<INT32>(tailOwnership.slot), FIRST_LEVEL),
		"native cleanup removes large-pool ownership marker");
	for (const auto extra : extraItems)
		CHECK(RemoveItemFromPool(origin, static_cast<INT32>(extra.slot), FIRST_LEVEL),
			"native cleanup retires each extra ground item");
	CHECK(authority.capture(actorId, command.expectedWorldGeneration, ledger) && ledger.groundItems == singleGround &&
		!ledger.groundItemsTruncated, "large-pool fixture cleanup restores the exact original visible stack");
	{
		using CoopSession::CoopNearbyLootMarker;
		const auto hasMarker = [](const CoopSession::CoopOwnerInventorySnapshot& snapshot, INT32 grid, bool medical) {
			return std::find(snapshot.nearbyLoot.begin(), snapshot.nearbyLoot.end(),
				CoopNearbyLootMarker{grid, FIRST_LEVEL, medical}) != snapshot.nearbyLoot.end();
		};
		CoopSession::CoopOwnerInventorySnapshot markers = ledger, changed, repeated;
		const INT32 nearbyGrid = origin + 2;
		const auto emptyKit = insertAt(nearbyGrid, FIRSTAIDKIT, 1, 0);
		const auto knife = insertAt(nearbyGrid, COMBAT_KNIFE, 1, 80);
		if (!emptyKit.valid() || !knife.valid()) { cleanup(); return 1; }
		CHECK(authority.capture(actorId, command.expectedWorldGeneration, changed) &&
			changed.inventoryRevision == markers.inventoryRevision && changed.groundItems == singleGround &&
			changed.nearbyLoot.size() == 2 && hasMarker(changed, nearbyGrid, false),
			"actual nearby multi-item tile has one marker, no pickup token, and no medical flag for a zero-point kit");
		markers = changed;
		CHECK(authority.capture(actorId, command.expectedWorldGeneration, repeated) && repeated == markers,
			"independent unchanged nearby marker capture retains the entire private snapshot and revision");
		ResolveJa2TacticalWorldItem(emptyKit)->object[0]->data.objectStatus = 1;
		CHECK(authority.capture(actorId, command.expectedWorldGeneration, changed) &&
			changed.inventoryRevision == markers.inventoryRevision && changed.groundItems == singleGround &&
			hasMarker(changed, nearbyGrid, true), "positive medical points change the nearby flag alone: the revision is what the merc has and reaches");
		markers = changed;
		ResolveJa2TacticalWorldItem(emptyKit)->object[0]->data.objectStatus = 2;
		CHECK(authority.capture(actorId, command.expectedWorldGeneration, repeated) && repeated == markers,
			"marker-only projection does not leak or revise unexposed nearby item quantity details");
		ResolveJa2TacticalWorldItem(emptyKit)->bVisible = HIDDEN_ITEM;
		const auto retainedFlags = gTacticalStatus.uiFlags;
		gTacticalStatus.uiFlags |= SHOW_ALL_ITEMS;
		CHECK(authority.capture(actorId, command.expectedWorldGeneration, changed) &&
			changed.inventoryRevision == markers.inventoryRevision && hasMarker(changed, nearbyGrid, false),
			"visible knife cannot reveal a hidden kit through aggregate pool visibility or debug reveal");
		gTacticalStatus.uiFlags = retainedFlags;
		ResolveJa2TacticalWorldItem(emptyKit)->bVisible = VISIBLE;
		CHECK(authority.capture(actorId, command.expectedWorldGeneration, markers) && hasMarker(markers, nearbyGrid, true),
			"restored native discovery restores the nearby medical marker");
		const auto nearbyOwner = insertAt(nearbyGrid, OWNERSHIP, 1, 100);
		if (!nearbyOwner.valid()) { cleanup(); return 1; }
		ResolveJa2TacticalWorldItem(nearbyOwner)->bVisible = HIDDEN_ITEM;
		CHECK(authority.capture(actorId, command.expectedWorldGeneration, changed) && changed == markers,
			"nobody hears from the loot marker that a nearby pile belongs to somebody, as in stock");
		CHECK(RemoveItemFromPool(nearbyGrid, static_cast<INT32>(nearbyOwner.slot), FIRST_LEVEL), "nearby ownership cleanup");
		CHECK(RemoveItemFromPool(nearbyGrid, static_cast<INT32>(emptyKit.slot), FIRST_LEVEL) &&
			RemoveItemFromPool(nearbyGrid, static_cast<INT32>(knife.slot), FIRST_LEVEL), "nearby fixture items removed natively");
		CHECK(authority.capture(actorId, command.expectedWorldGeneration, changed) &&
			changed.inventoryRevision == markers.inventoryRevision && changed.nearbyLoot.size() == 1,
			"removing the last nearby loot object removes its marker under the same revision");
		for (auto& stack : worldObject().objectStack) stack.data.objectStatus = 0;
		CHECK(authority.capture(actorId, command.expectedWorldGeneration, changed) &&
			changed.nearbyLoot.size() == 1 && hasMarker(changed, origin, false) &&
			changed.groundItems.size() == 1 && changed.groundItems[0].summary.resourceTotal == 0,
			"an ordinary zero-point medkit is still loot but cannot advertise usable medical supplies");
		for (auto& stack : worldObject().objectStack) stack.data.objectStatus = 73;
		const INT32 radiusGrid = origin + TacticalCoopNearbyLootRadius * (WORLD_COLS + 1);
		const auto edge = insertAt(radiusGrid, COMBAT_KNIFE, 1, 80);
		const auto beyond = insertAt(radiusGrid + 1, COMBAT_KNIFE, 1, 80);
		if (!edge.valid() || !beyond.valid()) { cleanup(); return 1; }
		CHECK(authority.capture(actorId, command.expectedWorldGeneration, changed) && changed.nearbyLoot.size() == 2 &&
			hasMarker(changed, radiusGrid, false) && !hasMarker(changed, radiusGrid + 1, false) &&
			changed.groundItems == singleGround, "private marker search includes radius 12 but excludes radius 13");
		actor.position().level() = SECOND_LEVEL;
		CHECK(authority.capture(actorId, command.expectedWorldGeneration, changed) &&
			changed.nearbyLoot.empty() && changed.groundItems.empty() && changed.groundLevel == SECOND_LEVEL,
			"owner inventory never exposes nearby ground-floor loot on the actor's other floor");
		actor.position().level() = FIRST_LEVEL;
		CHECK(RemoveItemFromPool(radiusGrid, static_cast<INT32>(edge.slot), FIRST_LEVEL) &&
			RemoveItemFromPool(radiusGrid + 1, static_cast<INT32>(beyond.slot), FIRST_LEVEL), "radius fixture cleanup");

		std::vector<TacticalWorldItemId> pileItems;
		std::vector<INT32> nearestGrids{origin};
		for (INT32 row = 6; row >= -6; --row)
			for (INT32 column = 6; column >= -6; --column)
			{
				if (row == 0 && column == 0) continue;
				const INT32 grid = origin + row * WORLD_COLS + column;
				pileItems.push_back(insertAt(grid, COMBAT_KNIFE, 1, 80));
				nearestGrids.push_back(grid);
			}
		const auto distanceSquared = [&](INT32 grid) {
			const auto row = grid / WORLD_COLS - origin / WORLD_COLS;
			const auto column = grid % WORLD_COLS - origin % WORLD_COLS;
			return row * row + column * column;
		};
		std::sort(nearestGrids.begin(), nearestGrids.end(), [&](INT32 left, INT32 right) {
			return distanceSquared(left) != distanceSquared(right) ? distanceSquared(left) < distanceSquared(right) : left < right;
		});
		nearestGrids.resize(CoopSession::MaximumCoopNearbyLootMarkers);
		std::sort(nearestGrids.begin(), nearestGrids.end());
		const auto beforeMarkerSequence = GetJa2TacticalWorldItemDirectory().nextIncarnation();
		CHECK(authority.capture(actorId, command.expectedWorldGeneration, markers) && markers.nearbyLootTruncated &&
			markers.nearbyLoot.size() == CoopSession::MaximumCoopNearbyLootMarkers && markers.groundItems == singleGround,
			"169 distinct native loot tiles produce the nearest 128 markers without widening exact pickup inventory");
		for (std::size_t index = 0; index < markers.nearbyLoot.size(); ++index)
			CHECK(markers.nearbyLoot[index].grid == nearestGrids[index] && markers.nearbyLoot[index].level == FIRST_LEVEL &&
				markers.nearbyLoot[index].hasMedicalKit == (nearestGrids[index] == origin),
				"capped markers select nearest tiles with stable tie-breaking then serialize canonical grid order");
		CHECK(authority.capture(actorId, command.expectedWorldGeneration, repeated) && repeated == markers &&
			GetJa2TacticalWorldItemDirectory().nextIncarnation() == beforeMarkerSequence,
			"repeated capped marker capture is identical and never repairs or issues item identities");
		const auto duplicate = insertAt(origin + 1, COMBAT_KNIFE, 1, 70);
		if (!duplicate.valid()) { cleanup(); return 1; }
		CHECK(authority.capture(actorId, command.expectedWorldGeneration, repeated) && repeated == markers,
			"additional nonmedical objects on a marked nearby tile neither duplicate markers nor change private revision");
		CHECK(RemoveItemFromPool(origin + 1, static_cast<INT32>(duplicate.slot), FIRST_LEVEL), "duplicate marker item cleanup");
		for (const auto id : pileItems)
		{
			const WORLDITEM* item = ResolveJa2TacticalWorldItem(id);
			CHECK(item && RemoveItemFromPool(item->sGridNo, static_cast<INT32>(id.slot), FIRST_LEVEL), "bounded marker pile cleanup");
		}
		CHECK(authority.capture(actorId, command.expectedWorldGeneration, ledger) && ledger.groundItems == singleGround &&
			ledger.nearbyLoot == (std::vector<CoopNearbyLootMarker>{{origin, FIRST_LEVEL, true}}) &&
			!ledger.nearbyLootTruncated, "all discovery fixtures restore the original exact native ground stack and marker");
	}
	// Growing native gWorldItems can copy its storage during fixture setup.
	// Retain the post-setup node; the actual authority transfer must not copy it.
	originalNode = &worldObject().objectStack.front();
	const auto preservedLedger = ledger;
	next = ledger;
	const auto noRepairSequence = GetJa2TacticalWorldItemDirectory().nextIncarnation();
	const auto noRepairActive = GetJa2TacticalWorldItemDirectory().activeCount();
	gWorldItems[itemId.slot].uiUniqueWorldItemIdValue = 0;
	TacticalCoopGroundItemCandidate preservedCandidate{TacticalWorldItemId{99, 999}, 123, 1, 42};
	CHECK(!CaptureCoopPickupGroundItem(actorId, itemId, preservedCandidate) &&
		preservedCandidate.item == (TacticalWorldItemId{99, 999}) && preservedCandidate.grid == 123 &&
		preservedCandidate.level == 1 && preservedCandidate.objectStateFingerprint == 42,
		"read-only candidate rejects native mirror divergence without replacing prior output");
	CHECK(!CaptureCoopNearbyLootItem(actorId, itemId, preservedCandidate) &&
		preservedCandidate.item == (TacticalWorldItemId{99, 999}) && preservedCandidate.grid == 123 &&
		preservedCandidate.level == 1 && preservedCandidate.objectStateFingerprint == 42,
		"nearby candidate also rejects mirror divergence without repairing identity or replacing output");
	CHECK(!authority.capture(actorId, command.expectedWorldGeneration, next) && next == preservedLedger &&
		authority.refusedActor() == actorId && authority.refusedGrid() == origin &&
		std::strcmp(authority.refusedStep(), "items on the tile") == 0 &&
		gWorldItems[itemId.slot].uiUniqueWorldItemIdValue == 0 &&
		GetJa2TacticalWorldItemDirectory().identity(itemId.slot) == itemId &&
		GetJa2TacticalWorldItemDirectory().nextIncarnation() == noRepairSequence &&
		GetJa2TacticalWorldItemDirectory().activeCount() == noRepairActive,
		"failed ledger capture preserves all output and neither repairs, adopts, nor issues an identity");
	gWorldItems[itemId.slot].uiUniqueWorldItemIdValue = itemId.incarnation;
	CHECK(authority.capture(actorId, command.expectedWorldGeneration, next) && next == preservedLedger,
		"repairing only fixture mirror restores unchanged ledger revision after failed read-only capture");
	actor.position().gridNo() = origin + 1;
	CHECK(authority.capture(actorId, command.expectedWorldGeneration, next) && next.groundGrid == origin + 1 &&
		next.groundItems.empty() && next.inventoryRevision > ledger.inventoryRevision,
		"actor tile change replaces private ground context and advances revision");
	actor.position().gridNo() = origin;

	AuthoritativePickupWorldItemCommand sentinel;
	sentinel.expectedWorldGeneration = 999;
	const auto rejected = [&](const char* reason) {
		const auto beforeAP = actor.actionPoints().current();
		const auto beforeCompetitorAP = competitor.actionPoints().current();
		CHECK(!PrepareAuthoritativePickupWorldItemCommand(actorId, itemId, BIGPOCK2POS, sentinel) &&
			sentinel.expectedWorldGeneration == 999 && dispatch(command).status == SimulationCommandDispatchStatus::Discarded &&
			!destination.exists() && ResolveJa2TacticalWorldItem(itemId) != nullptr && IsJa2TacticalWorldIntegrityValid() &&
			gpItemPointer == nullptr && actor.actionPoints().current() == beforeAP &&
			competitor.actionPoints().current() == beforeCompetitorAP, reason);
	};
	actor.actionPoints().current() = 3;
	CHECK(CaptureCoopPickupGroundItem(actorId, itemId, candidate), "display remains available without sufficient AP");
	rejected("insufficient native pickup AP rejects before mutation");
	actor.actionPoints().current() = 20;
	actor.animationActivity().nonInterruptible() = TRUE;
	CHECK(CaptureCoopPickupGroundItem(actorId, itemId, candidate), "display remains available while actor is busy");
	rejected("busy actor rejects retained execution");
	actor.animationActivity().nonInterruptible() = FALSE;
	// Armed mercs settle into stationary aim poses after combat movement; the
	// animation-free pickup accepts them at the same-height idle cost.
	{
		const struct { UINT16 aim; UINT16 idle; } aimPoses[] = {
			{AIM_RIFLE_STAND, STANDING}, {AIM_RIFLE_CROUCH, CROUCHING}, {AIM_RIFLE_PRONE, PRONE},
			{AIM_DUAL_STAND, STANDING}, {AIM_DUAL_CROUCH, CROUCHING}, {AIM_DUAL_PRONE, PRONE},
			{AIM_ALTERNATIVE_STAND, STANDING}, {PUNCH_BREATH, STANDING}, {NINJA_BREATH, STANDING}, {KNIFE_BREATH, STANDING}};
		for (const auto& pose : aimPoses)
		{
			AuthoritativePickupWorldItemCommand idleCommand, aimCommand;
			actor.animationPlayback().state() = pose.idle;
			const bool idleReady = PrepareAuthoritativePickupWorldItemCommand(actorId, itemId, BIGPOCK2POS, idleCommand);
			actor.animationPlayback().state() = pose.aim;
			const bool aimReady = PrepareAuthoritativePickupWorldItemCommand(actorId, itemId, BIGPOCK2POS, aimCommand);
			CHECK(idleReady && aimReady && aimCommand.expectedAnimationState == pose.aim &&
				aimCommand.expectedActionPointCost == idleCommand.expectedActionPointCost &&
				!destination.exists() && ResolveJa2TacticalWorldItem(itemId) != nullptr &&
				actor.actionPoints().current() == 20 && gpItemPointer == nullptr,
				"settled aim pose prepares a ground pickup at the same-height idle cost without effects");
		}
		for (const UINT16 busy : {UINT16(KNIFE_GOTOBREATH), UINT16(KNIFE_ENDBREATH), UINT16(SHOOT_RIFLE_STAND)})
		{
			actor.animationPlayback().state() = busy;
			rejected("unsettled fire-ready and firing poses cannot pick up");
		}
		const auto movement = actor.movement(); const auto pathing = actor.pathing();
		actor.animationPlayback().state() = WALKING;
		actor.pathing().pathSize() = 4; actor.pathing().pathIndex() = 1;
		actor.pathing().finalDestinationGrid() = actor.position().gridNo() + 3;
		rejected("a merc who still walks cannot pick up");
		actor.movement().setOutOfActionPoints(true);
		AuthoritativePickupWorldItemCommand halfway;
		CHECK(PrepareAuthoritativePickupWorldItemCommand(actorId, itemId, BIGPOCK2POS, halfway) &&
			halfway.expectedAnimationState == WALKING && !destination.exists(),
			"a merc halted on the way prepares a pickup from their own tile");
		actor.movement() = movement; actor.pathing() = pathing;
		actor.animationPlayback().state() = CROUCHING;
	}
	actor.position().gridNo() = origin + 1;
	rejected("adjacent tile is outside same-tile pickup scope");
	actor.position().gridNo() = origin;
	actor.position().level() = SECOND_LEVEL;
	rejected("different floor rejects");
	actor.position().level() = FIRST_LEVEL;
	actor.roster().team() = ENEMY_TEAM;
	rejected("non-player actor rejects");
	actor.roster().team() = OUR_TEAM;
	is_client = true;
	rejected("legacy networking cannot execute authoritative pickup");
	is_client = false;
	ResolveJa2TacticalWorldItem(itemId)->bVisible = HIDDEN_ITEM;
	gTacticalStatus.uiFlags |= SHOW_ALL_ITEMS;
	rejected("debug reveal cannot authorize a hidden item");
	CHECK(authority.capture(actorId, command.expectedWorldGeneration, next) && next.groundItems.empty(),
		"owner ledger omits hidden items even with debug reveal enabled");
	gTacticalStatus.uiFlags &= ~SHOW_ALL_ITEMS;
	ResolveJa2TacticalWorldItem(itemId)->bVisible = VISIBLE;
	ResolveJa2TacticalWorldItem(itemId)->bRenderZHeightAboveLevel = 5;
	inspectNearby(actorId, itemId, true, "stock's pickup asks the pool for the height, not the world item");
	ResolveJa2TacticalWorldItem(itemId)->bRenderZHeightAboveLevel = 0;
	ResolveJa2TacticalWorldItem(itemId)->usFlags |= WORLD_ITEM_ARMED_BOMB;
	inspectNearby(actorId, itemId, false, "armed world item is not exposed as nearby loot");
	rejected("world bomb flag rejects");
	ResolveJa2TacticalWorldItem(itemId)->usFlags &= ~WORLD_ITEM_ARMED_BOMB;
	gpWorldLevelData[origin].uiFlags |= MAPELEMENT_PLAYER_MINE_PRESENT;
	inspectNearby(actorId, itemId, false, "marked mine tile cannot advertise ordinary loot");
	rejected("marked mine tile cannot bypass the native disarm branch");
	gpWorldLevelData[origin].uiFlags &= ~MAPELEMENT_PLAYER_MINE_PRESENT;
	worldObject()[0]->data.bTrap = 1;
	{
		// Stock shows it like anything else, and nobody hears of the trap yet.
		TacticalCoopGroundItemCandidate nearby, atFeet;
		CHECK(CaptureCoopNearbyLootItem(actorId, itemId, nearby) && CaptureCoopPickupGroundItem(actorId, itemId, atFeet) &&
			nearby.item == itemId && atFeet.item == itemId && !nearby.knownTrapped && !atFeet.knownTrapped,
			"an item with a trap nobody has noticed shows like any other");
	}
	rejected("a pickup does not take a trapped object");
	worldObject()[0]->data.bTrap = 0;
	worldObject().fFlags |= OBJECT_ARMED_BOMB;
	inspectNearby(actorId, itemId, false, "armed object payload is not exposed as nearby loot");
	rejected("object armed-bomb flag rejects");
	worldObject().fFlags &= ~OBJECT_ARMED_BOMB;
	MakeObject(worldObject()[0]->attachments.front(), DEFAULT_VEST, 1, 80);
	worldObject()[0]->attachments.front()[0]->data.bTrap = 1;
	inspectNearby(actorId, itemId, false, "unsupported attachment graph is not exposed as nearby loot");
	rejected("attachment-bearing graph is not an ordinary world pickup");
	CHECK(authority.capture(actorId, command.expectedWorldGeneration, next) && next.groundItems.empty(),
		"owner ledger omits unsupported ground graphs");
	worldObject()[0]->attachments.front().initialize();
	worldObject()[0]->data.sObjectFlag ^= 1;
	CHECK(dispatch(command).status == SimulationCommandDispatchStatus::Discarded && !destination.exists(),
		"same stable ID with altered hidden object metadata rejects stale retained proof");
	worldObject()[0]->data.sObjectFlag ^= 1;
	const TacticalWorldItemId ownership = insert(OWNERSHIP, 1, 100);
	CHECK(ownership.valid(), "separate ownership pool marker inserted");
	ResolveJa2TacticalWorldItem(ownership)->bVisible = HIDDEN_ITEM;
	inspectNearby(actorId, itemId, true, "what lies on a tile that belongs to somebody shows like anything else");
	inspectNearby(actorId, ownership, false, "the ownership marker itself never does");
	CHECK(dispatch(command).status == SimulationCommandDispatchStatus::Discarded && !destination.exists(),
		"an order from before the pile belonged to somebody is out of date");
	CHECK(!PrepareAuthoritativePickupWorldItemCommand(actorId, ownership, BIGPOCK2POS, sentinel),
		"nobody can take the ownership marker");
	CHECK(RemoveItemFromPool(origin, static_cast<INT32>(ownership.slot), FIRST_LEVEL), "native ownership marker cleanup");
	destination.ubMission = 1;
	rejected("noncanonical empty pocket rejects");
	destination.initialize();
	MakeObject(destination, COMBAT_KNIFE, 1, 90);
	CHECK(!PrepareAuthoritativePickupWorldItemCommand(actorId, itemId, BIGPOCK2POS, sentinel) &&
		dispatch(command).status == SimulationCommandDispatchStatus::Discarded && destination.usItem == COMBAT_KNIFE,
		"occupied destination cannot merge/swap/drop any object");
	destination.initialize();
	CHECK(!PrepareAuthoritativePickupWorldItemCommand(actorId, itemId, HANDPOS, sentinel) &&
		!PrepareAuthoritativePickupWorldItemCommand(actorId, itemId, VESTPOCKPOS, sentinel),
		"hands and worn LBE slots are outside this pocket-only pickup slice");
	for (int kind = 0; kind < 4; ++kind)
	{
		auto stale = command;
		if (kind == 0) ++stale.soldier.incarnation;
		if (kind == 1) ++stale.item.incarnation;
		if (kind == 2) ++stale.expectedWorldGeneration;
		if (kind == 3) ++stale.expectedTurnSerial;
		CHECK(dispatch(stale).status == SimulationCommandDispatchStatus::Discarded && !destination.exists(),
			"stale actor/item/world/turn identity rejects retained pickup");
	}
	// Native new-inventory pocket admission is shared with the existing safe
	// inventory path; test bad data and combat backpack accessibility explicitly.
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
	CHECK(PrepareAuthoritativePickupWorldItemCommand(actorId, itemId, BIGPOCK2POS, command),
		"native default LBE pocket accepts complete fitting stack");
	LBEPocketType[1].ItemCapacityPerSize.assign(2, 1);
	rejected("whole stack cannot be partially stuffed into undersized pocket");
	LBEPocketType[1].ItemCapacityPerSize.assign(2, 4);
	LoadBearingEquipment[0].lbePocketIndex.assign(12, 0);
	rejected("disabled native LBE pocket rejects before placement helper indexing");
	LoadBearingEquipment[0].lbePocketIndex.assign(12, 1);
	CHECK(!PrepareAuthoritativePickupWorldItemCommand(actorId, itemId, BIGPOCK4POS, sentinel),
		"closed backpack pocket inaccessible in combat");
	actor.inventory().zipperFlag() = TRUE;
	CHECK(PrepareAuthoritativePickupWorldItemCommand(actorId, itemId, BIGPOCK4POS, command),
		"open crouched backpack ordinary pocket can be selected");
	actor.animationPlayback().state() = STANDING;
	CHECK(!PrepareAuthoritativePickupWorldItemCommand(actorId, itemId, BIGPOCK4POS, sentinel) &&
		dispatch(command).status == SimulationCommandDispatchStatus::Discarded, "standing blocks combat backpack pickup");
	actor.animationPlayback().state() = CROUCHING;
	gGameOptions.ubInventorySystem = INVENTORY_OLD;
	// A trapped object stays opaque.
	MakeObject(actor.inventory()[SECONDHANDPOS], DEFAULT_VEST, 1, 97);
	actor.inventory()[SECONDHANDPOS][0]->data.bTrap = 1;
	const auto* opaqueNode = &actor.inventory()[SECONDHANDPOS].objectStack.front();
	CHECK(CaptureInventorySwapObjectState(actorId, SECONDHANDPOS) == 0 &&
		PrepareAuthoritativePickupWorldItemCommand(actorId, itemId, BIGPOCK2POS, command),
		"opaque untouched offhand does not block an ordinary pocket pickup");
	AuthoritativePickupWorldItemCommand competing;
	CHECK(PrepareAuthoritativePickupWorldItemCommand(competitorId, itemId, BIGPOCK2POS, competing),
		"competing actor can capture the same live item before the first execution");
	CHECK(authority.capture(actorId, command.expectedWorldGeneration, ledger), "private ledger captures final pre-pickup state");
	std::vector<RecordedSimulationCommand> records{{7, 9, CommandJournalStatus::Queued, SimulationCommand{command}}};
	std::vector<std::uint8_t> encoded;
	CHECK(EncodeSimulationCommandJournal(records, 0, encoded), "retained ground pickup has explicit journal tag encoding");
	// Persistence header is 6 bytes (U32 magic, U16 version), followed by
	// U64 dropped + U32 count (12), and U64 tick + U64 sequence + U8 status (17).
	CHECK(encoded.size() == 111 && encoded[35] == 38,
		"ground pickup uses fixed explicit tag 38 and 76-byte command payload");
	if (encoded.size() != 111) { cleanup(); return 1; }
	MemoryTacticalSimulation memory;
	TacticalSimulationSnapshot memoryState;
	memoryState.actors.push_back(TacticalSimulationActorState{actorId, origin});
	CHECK(memory.reset(memoryState) == TacticalSimulationResetError::None &&
		memory.execute(SimulationCommand{command}, 7, 9) == CommandDisposition::Discard &&
		memory.snapshot() == memoryState, "portable memory executor cannot invent native ground pickup semantics");
	for (int kind = 0; kind < 8; ++kind)
	{
		auto invalid = command;
		if (kind == 0) invalid.destinationSlot = HANDPOS;
		if (kind == 1) invalid.item.incarnation = 0;
		if (kind == 2) invalid.sourceStateFingerprint = 0;
		if (kind == 3) invalid.expectedActionPointCost = 0;
		if (kind == 4) invalid.expectedActorLevel = 2;
		if (kind == 5) invalid.source = SimulationCommandSource::System;
		if (kind == 6) invalid.authority = TacticalCommandAuthorityPolicy::Legacy;
		if (kind == 7) invalid.expectedPoolStateFingerprint = 0;
		std::vector<std::uint8_t> preserved{0x91};
		CHECK(!IsStructurallyValidSimulationCommand(SimulationCommand{invalid}) &&
			ValidateSimulationCommandDomain(SimulationCommand{invalid}) != SimulationCommandDomainError::None &&
			!EncodeSimulationCommandJournal({RecordedSimulationCommand{7, 9, CommandJournalStatus::Queued,
				SimulationCommand{invalid}}}, 0, preserved) && preserved == std::vector<std::uint8_t>{0x91},
			"malformed pickup command domain cannot enter journal or execute");
	}
	std::vector<RecordedSimulationCommand> decoded;
	std::uint64_t dropped = 999;
	CHECK(DecodeSimulationCommandJournal(encoded, decoded, dropped) == SimulationCommandJournalDecodeResult::Success &&
		decoded.size() == 1 && dropped == 0 && std::holds_alternative<AuthoritativePickupWorldItemCommand>(decoded[0].command),
		"ground pickup journal round trips the exact command variant");
	std::vector<std::uint8_t> reencoded;
	CHECK(EncodeSimulationCommandJournal(decoded, dropped, reencoded) && reencoded == encoded,
		"ground pickup journal preserves every captured proof byte");
	for (const auto offset : {std::size_t{35}, std::size_t{50}, std::size_t{71}, std::size_t{109}, std::size_t{110}})
	{
		auto malformed = encoded;
		// 255 in the pocket byte (offset 50) is stock's auto placement (11.16).
		malformed[offset] = offset == 50 ? 254 : 255;
		dropped = 42;
		CHECK(DecodeSimulationCommandJournal(malformed, decoded, dropped) == SimulationCommandJournalDecodeResult::Invalid &&
			dropped == 42 && decoded.size() == 1, "malformed pickup wire tag/pocket/floor/source/authority rejects transactionally");
		CHECK(EncodeSimulationCommandJournal(decoded, 0, reencoded) && reencoded == encoded,
			"malformed decode preserves every field of the previous output command");
	}
	for (std::size_t length = 0; length < encoded.size(); ++length)
	{
		const std::vector<std::uint8_t> truncated(encoded.begin(), encoded.begin() + length);
		dropped = 42;
		CHECK(DecodeSimulationCommandJournal(truncated, decoded, dropped) != SimulationCommandJournalDecodeResult::Success &&
			dropped == 42 && decoded.size() == 1, "truncated pickup journal rejects transactionally");
	}
	const auto applied = dispatch(command);
	CHECK(applied.status == SimulationCommandDispatchStatus::Applied && game.commands().empty() &&
		ResolveJa2TacticalWorldItem(itemId) == nullptr && !ItemExistsAtLocation(origin, itemId.slot, FIRST_LEVEL) &&
		CaptureInventorySwapObjectState(actorId, BIGPOCK2POS) == objectFingerprint &&
		&destination.objectStack.front() == originalNode && destination.ubNumberOfObjects == 2 &&
		destination[0]->data.objectStatus + destination[1]->data.objectStatus == 146 &&
		actor.actionPoints().current() == 16 && competitor.actionPoints().current() == 20 && gpItemPointer == nullptr,
		"one retained native pickup conserves kit points/list storage, retires exact ID and charges 4 AP once");
	CHECK(&actor.inventory()[SECONDHANDPOS].objectStack.front() == opaqueNode &&
		actor.inventory()[SECONDHANDPOS][0]->data.objectStatus == 97,
		"unrelated unsupported offhand retains exact object storage and data");
	const auto* immediateActor = GetJa2TacticalEntityDirectory().state(actorId);
	CHECK(immediateActor && immediateActor->actionPoints == 16, "entity-directory AP updates before observer reconciliation");
	CHECK(authority.capture(actorId, command.expectedWorldGeneration, next) &&
		next.inventoryRevision > ledger.inventoryRevision && next.groundItems.empty() &&
		next.slots[BIGPOCK2POS].item == FIRSTAIDKIT && next.slots[BIGPOCK2POS].resourceTotal == 146,
		"one private replacement removes ground object and exposes carried medical supply stack");
	CHECK(dispatch(command).status == SimulationCommandDispatchStatus::Discarded &&
		dispatch(competing).status == SimulationCommandDispatchStatus::Discarded &&
		actor.actionPoints().current() == 16 && competitor.actionPoints().current() == 20 &&
		!competitor.inventory()[BIGPOCK2POS].exists(), "duplicate and competing pickup cannot duplicate resources or AP cost");
	const auto replacement = insert(FIRSTAIDKIT, 1, 49);
	CHECK(replacement.slot == itemId.slot && replacement.incarnation != itemId.incarnation &&
		!PrepareAuthoritativePickupWorldItemCommand(competitorId, itemId, BIGPOCK2POS, sentinel) &&
		dispatch(competing).status == SimulationCommandDispatchStatus::Discarded &&
		ResolveJa2TacticalWorldItem(replacement)->object[0]->data.objectStatus == 49,
		"reused native world slot never retargets a stale item incarnation");
	RestoreJa2TacticalTurnState(ACTIVE | REALTIME, OUR_TEAM, 0);
	competitor.actionPoints().current() = 0;
	CHECK(PrepareAuthoritativePickupWorldItemCommand(competitorId, replacement, BIGPOCK2POS, competing) &&
		dispatch(competing).status == SimulationCommandDispatchStatus::Applied &&
		competitor.actionPoints().current() == 0 && competitor.inventory()[BIGPOCK2POS][0]->data.objectStatus == 49,
		"native real-time pickup needs no combat AP and still moves the exact object once");
	// 11.16: stock's single-item pickup (Handle Items.cpp, SoldierGetItemFromWorld)
	// when the client names no pocket: the ground object goes through stock's
	// AutoPlaceObject; the whole inventory is pinned instead of one pocket.
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
	actor.actionPoints().current() = 20;
	const auto kitsCarried = [&] {
		unsigned total = 0;
		for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot)
			if (actor.inventory()[slot].exists() && actor.inventory()[slot].usItem == FIRSTAIDKIT)
				total += actor.inventory()[slot].ubNumberOfObjects;
		return total;
	};
	const unsigned carriedBefore = kitsCarried();
	const auto autoItem = insert(FIRSTAIDKIT, 1, 61);
	AuthoritativePickupWorldItemCommand autoPick;
	CHECK(autoItem.valid() &&
		PrepareAuthoritativePickupWorldItemCommand(actorId, autoItem, AuthoritativePickupAutoPlaceSlot, autoPick) &&
		autoPick.destinationSlot == AuthoritativePickupAutoPlaceSlot && autoPick.destinationStateFingerprint != 0 &&
		IsStructurallyValidSimulationCommand(SimulationCommand{autoPick}),
		"the server prepares stock's auto placement with the whole inventory pinned");
	std::vector<std::uint8_t> autoEncoded, autoReencoded;
	std::vector<RecordedSimulationCommand> autoDecoded;
	std::uint64_t autoDropped = 7;
	CHECK(EncodeSimulationCommandJournal({RecordedSimulationCommand{7, 10, CommandJournalStatus::Queued,
			SimulationCommand{autoPick}}}, 0, autoEncoded) && autoEncoded.size() == 111 && autoEncoded[50] == 255 &&
		DecodeSimulationCommandJournal(autoEncoded, autoDecoded, autoDropped) == SimulationCommandJournalDecodeResult::Success &&
		EncodeSimulationCommandJournal(autoDecoded, autoDropped, autoReencoded) && autoReencoded == autoEncoded,
		"the auto placement journals as the same tag-38 command with pocket 255");
	AuthoritativePickupWorldItemCommand staleAuto;
	CHECK(PrepareAuthoritativePickupWorldItemCommand(actorId, autoItem, AuthoritativePickupAutoPlaceSlot, staleAuto),
		"a second auto placement of the same object is prepared");
	MakeObject(actor.inventory()[SMALLPOCK8POS], KEY_1, 1, 100);
	CHECK(dispatch(staleAuto).status == SimulationCommandDispatchStatus::Discarded &&
		ResolveJa2TacticalWorldItem(autoItem) != nullptr && actor.actionPoints().current() == 20,
		"an inventory that changed after preparation refuses the auto placement");
	actor.inventory()[SMALLPOCK8POS].initialize();
	// Something lies hidden beside it.
	const auto besideIt = insert(COMBAT_KNIFE, 1, 64);
	ResolveJa2TacticalWorldItem(besideIt)->bVisible = HIDDEN_ITEM;
	CHECK(PrepareAuthoritativePickupWorldItemCommand(actorId, autoItem, AuthoritativePickupAutoPlaceSlot, autoPick) &&
		dispatch(autoPick).status == SimulationCommandDispatchStatus::Applied &&
		ResolveJa2TacticalWorldItem(autoItem) == nullptr && !ItemExistsAtLocation(origin, autoItem.slot, FIRST_LEVEL) &&
		kitsCarried() == carriedBefore + 1 && actor.actionPoints().current() == 16 && gpItemPointer == nullptr,
		"stock's auto placement takes the whole object, retires the ground item and charges stock's 4 AP once");
	CHECK(ResolveJa2TacticalWorldItem(besideIt) != nullptr && ResolveJa2TacticalWorldItem(besideIt)->bVisible == VISIBLE,
		"and the merc finds what lay hidden beside it, as after stock's own pickup");
	CHECK(RemoveItemFromPool(origin, static_cast<INT32>(besideIt.slot), FIRST_LEVEL), "the found thing is out of the way again");
	CHECK(dispatch(autoPick).status == SimulationCommandDispatchStatus::Discarded && kitsCarried() == carriedBefore + 1 &&
		actor.actionPoints().current() == 16, "a replayed auto placement cannot pick the object up twice");
	// No room: every slot holds a knife a kit cannot stack with.
	std::vector<OBJECTTYPE> kept;
	for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot) kept.push_back(actor.inventory()[slot]);
	for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot)
		MakeObject(actor.inventory()[slot], COMBAT_KNIFE, 1, 90);
	const auto noRoom = insert(FIRSTAIDKIT, 1, 55);
	CHECK(PrepareAuthoritativePickupWorldItemCommand(actorId, noRoom, AuthoritativePickupAutoPlaceSlot, autoPick) &&
		dispatch(autoPick).status == SimulationCommandDispatchStatus::Discarded &&
		ResolveJa2TacticalWorldItem(noRoom) != nullptr &&
		ResolveJa2TacticalWorldItem(noRoom)->object.ubNumberOfObjects == 1 &&
		actor.actionPoints().current() == 16 && IsJa2TacticalWorldIntegrityValid(),
		"with no room nothing moves, nothing is charged and the world stays valid");
	// Room for part of a stack: stock stacks what fits and leaves the rest.
	MakeObject(actor.inventory()[BIGPOCK1POS], FIRSTAIDKIT, 2, 70);
	const auto partial = insert(FIRSTAIDKIT, 4, 66);
	CHECK(PrepareAuthoritativePickupWorldItemCommand(actorId, partial, AuthoritativePickupAutoPlaceSlot, autoPick) &&
		dispatch(autoPick).status == SimulationCommandDispatchStatus::Applied &&
		actor.inventory()[BIGPOCK1POS].ubNumberOfObjects == 4 && ResolveJa2TacticalWorldItem(partial) != nullptr &&
		ResolveJa2TacticalWorldItem(partial)->object.ubNumberOfObjects == 2 &&
		actor.actionPoints().current() == 16 && IsJa2TacticalWorldIntegrityValid(),
		"a partly placed stack leaves the rest on the ground and, as in stock, charges nothing");
	for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot) actor.inventory()[slot] = kept[slot];
	// A vest from the ground goes on; what no longer fits where it was drops at
	// the merc's feet, which can grow the list the vest itself lay in.
	{
		constexpr UINT16 Vest = 435;
		gGameOptions.ubInventorySystem = INVENTORY_NEW;
		LoadBearingEquipment.resize(2); LoadBearingEquipment[1] = LoadBearingEquipment[0];
		LoadBearingEquipment[1].lbeClass = VEST_PACK; LoadBearingEquipment[1].lbePocketIndex.assign(12, 0);
		Item[Vest].usItemClass = IC_LBEGEAR; Item[Vest].ubClassIndex = 1; Item[Vest].ubPerPocket = 1;
		Item[Vest].ubGraphicType = 0; Item[Vest].ubGraphicNum = 0;
		LBEPocketType.resize(4);
		for (auto& type : LBEPocketType) if (type.ItemCapacityPerSize.size() < 2) type.ItemCapacityPerSize.assign(2, 4);
		auto& carried = actor.inventory();
		for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot)
			if (slot == HANDPOS || slot == SECONDHANDPOS || slot >= BODYPOSFINAL) MakeObject(carried[slot], COMBAT_KNIFE, 4, 90);
			else carried[slot].initialize();
		for (std::size_t slot : {std::size_t(GUNSLINGPOCKPOS), std::size_t(KNIFEPOCKPOS)}) carried[slot].initialize();
		const auto blades = [&] {
			unsigned total = 0;
			for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot)
				if (carried[slot].exists() && carried[slot].usItem == COMBAT_KNIFE) total += carried[slot].ubNumberOfObjects;
			for (const auto& item : gWorldItems)
				if (item.fExists && item.object.usItem == COMBAT_KNIFE) total += item.object.ubNumberOfObjects;
			return total;
		};
		actor.actionPoints().current() = 20;
		const unsigned bladesBefore = blades();
		const auto vest = insert(Vest, 1, 77);
		std::size_t used = gWorldItems.size();
		while (used > 0 && !gWorldItems[used - 1].fExists) --used;
		gWorldItems.resize(used);
		gWorldItems.shrink_to_fit();
		guiNumWorldItems = static_cast<UINT32>(used);
		CHECK(PrepareAuthoritativePickupWorldItemCommand(actorId, vest, AuthoritativePickupAutoPlaceSlot, autoPick) &&
			dispatch(autoPick).status == SimulationCommandDispatchStatus::Applied && carried[VESTPOCKPOS].usItem == Vest &&
			carried[VESTPOCKPOS][0]->data.objectStatus == 77 && ResolveJa2TacticalWorldItem(vest) == nullptr &&
			!carried[SMALLPOCK1POS].exists() && gWorldItems.size() > used && blades() == bladesBefore &&
			actor.actionPoints().current() == 16 && IsJa2TacticalWorldIntegrityValid(),
			"a vest without pockets goes on and every knife it has no place for lies on the ground");
		for (std::size_t slot = 0; slot < gWorldItems.size(); ++slot)
			if (gWorldItems[slot].fExists && gWorldItems[slot].object.usItem == COMBAT_KNIFE)
				CHECK(RemoveItemFromPool(gWorldItems[slot].sGridNo, static_cast<INT32>(slot), gWorldItems[slot].ubLevel), "knife cleared");
		actor.actionPoints().current() = 16;
		gGameOptions.ubInventorySystem = INVENTORY_OLD;
		for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot) actor.inventory()[slot] = kept[slot];
	}

	// Loot on something nobody can stand on (a table, an open crate): stock
	// takes it from one of the four tiles beside it.
	{
		CHECK(RemoveItemFromPool(origin, static_cast<INT32>(noRoom.slot), FIRST_LEVEL) &&
			RemoveItemFromPool(origin, static_cast<INT32>(partial.slot), FIRST_LEVEL), "the floor is clear again");
		gubWorldMovementCosts = static_cast<UINT8 (*)[MAXDIR][2]>(
			MemAlloc(static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2));
		CHECK(gubWorldMovementCosts != nullptr && InitPathAI(), "real native pathfinder initializes");
		if (!gubWorldMovementCosts) { cleanup(); return 1; }
		std::memset(gubWorldMovementCosts, TRAVELCOST_FLAT, static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2);
		APBPConstants[AP_MAXIMUM] = 100;
		APBPConstants[AP_MOVEMENT_FLAT] = 2;
		actor.movement().mode() = WALKING;
		actor.animationPlayback().state() = STANDING;
		for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot) actor.inventory()[slot].initialize();
		// Full hands: a new hand item loads an animation this fixture lacks.
		for (const UINT8 hand : {UINT8(HANDPOS), UINT8(SECONDHANDPOS)}) MakeObject(actor.inventory()[hand], COMBAT_KNIFE, 4, 90);
		const INT32 table = origin + 6 * WORLD_COLS + 6;
		constexpr UINT8 Sides[] = {NORTH, EAST, SOUTH, WEST};
		const auto beside = [&](UINT8 side) { return NewGridNo(table, DirectionInc(side)); };
		DB_STRUCTURE shape{};
		shape.ubNumberOfTiles = 1;
		DB_STRUCTURE_REF shapeRef{&shape, nullptr};
		STRUCTURE furniture{};
		const auto furnish = [&](UINT32 flags) {
			furniture = STRUCTURE{};
			furniture.pDBStructureRef = &shapeRef;
			furniture.fFlags = flags;
			furniture.sGridNo = table;
			furniture.usStructureID = INVALID_STRUCTURE_ID;
			furniture.sCubeOffset = STRUCTURE_ON_GROUND;
			GetMapElement(table).pStructureHead = GetMapElement(table).pStructureTail = flags ? &furniture : nullptr;
		};
		constexpr UINT32 Table = STRUCTURE_BASE_TILE | STRUCTURE_GENERIC | STRUCTURE_HASITEMONTOP;
		constexpr UINT32 Crate = STRUCTURE_BASE_TILE | STRUCTURE_GENERIC | STRUCTURE_OPENABLE;
		// Laid down before the furniture is there, so the height is the given one.
		const auto lay = [&](UINT16 kind, INT8 pixels, UINT16 flags, INT16 condition) {
			STRUCTURE* const there = GetMapElement(table).pStructureHead;
			GetMapElement(table).pStructureHead = nullptr;
			OBJECTTYPE object;
			MakeObject(object, kind, 1, condition);
			INT32 slot = -1;
			CHECK(AddItemToPoolAndGetIndex(table, &object, VISIBLE, FIRST_LEVEL, WORLD_ITEM_REACHABLE | flags, pixels,
				NOBODY, &slot) != nullptr && slot >= 0, "an item lies on the furniture");
			GetMapElement(table).pStructureHead = there;
			return slot >= 0 ? GetJa2TacticalWorldItemId(static_cast<UINT32>(slot)) : TacticalWorldItemId{};
		};
		const auto stand = [&](INT32 grid) {
			actor.position().gridNo() = actor.pathing().destinationGrid() = actor.pathing().finalDestinationGrid() = grid;
			actor.actionPoints().current() = 20;
		};
		const auto prepared = [&](TacticalWorldItemId id, std::uint16_t slot = AuthoritativePickupAutoPlaceSlot) {
			return PrepareAuthoritativePickupWorldItemCommand(actorId, id, slot, autoPick);
		};
		const auto gone = [&](TacticalWorldItemId id) {
			return ResolveJa2TacticalWorldItem(id) == nullptr &&
				!ItemExistsAtLocation(table, static_cast<INT32>(id.slot), FIRST_LEVEL) && IsJa2TacticalWorldIntegrityValid();
		};
		const auto remove = [&](TacticalWorldItemId id) {
			CHECK(RemoveItemFromPool(table, static_cast<INT32>(id.slot), FIRST_LEVEL), "furniture fixture cleanup");
		};
		for (const UINT8 side : Sides)
		{
			furnish(Table);
			const auto item = lay(FIRSTAIDKIT, 25, 0, 40 + side);
			stand(beside(side));
			const unsigned carried = kitsCarried();
			CHECK(prepared(item) && autoPick.expectedActorGrid == beside(side) && autoPick.expectedActionPointCost == 4 &&
				dispatch(autoPick).status == SimulationCommandDispatchStatus::Applied && gone(item) &&
				kitsCarried() == carried + 1 && actor.actionPoints().current() == 16 &&
				actor.position().gridNo() == beside(side),
				"an item on a table is taken from each side of it, for the pickup's points alone");
		}
		{
			const auto item = lay(COMBAT_KNIFE, 25, 0, 77);
			stand(beside(EAST));
			CHECK(prepared(item, BIGPOCK2POS) && dispatch(autoPick).status == SimulationCommandDispatchStatus::Applied &&
				gone(item) && actor.inventory()[BIGPOCK2POS].exists() && actor.inventory()[BIGPOCK2POS].usItem == COMBAT_KNIFE,
				"and into a pocket the player names");
			actor.inventory()[BIGPOCK2POS].initialize();
		}
		// What stays out of reach.
		{
			const auto item = lay(FIRSTAIDKIT, 25, 0, 60);
			const auto refusedHere = [&](const char* reason) {
				CHECK(!prepared(item) && ResolveJa2TacticalWorldItem(item) != nullptr, reason);
			};
			stand(beside(NORTH) + 1);
			refusedHere("nobody reaches over the corner of a table");
			stand(beside(EAST) + 1);
			refusedHere("nor from two tiles away");
			stand(beside(WEST));
			CHECK(prepared(item), "the west side is free");
			gubWorldMovementCosts[beside(WEST)][WEST][FIRST_LEVEL] = TRAVELCOST_WALL;
			refusedHere("nobody reaches through a wall");
			CHECK(dispatch(autoPick).status == SimulationCommandDispatchStatus::Discarded &&
				ResolveJa2TacticalWorldItem(item) != nullptr, "nor when the wall came after the click");
			gubWorldMovementCosts[beside(WEST)][WEST][FIRST_LEVEL] = TRAVELCOST_FLAT;
			ResolveJa2TacticalWorldItem(item)->object[0]->data.bTrap = 1;
			refusedHere("a trapped item on a table is left alone");
			ResolveJa2TacticalWorldItem(item)->object[0]->data.bTrap = 0;
			furnish(0);
			refusedHere("on a bare tile the merc has to stand on it");
			furnish(Table);
			remove(item);
		}
		// Containers: open ones show and give what they hold, closed ones neither.
		Ja2CoopInventoryAuthority looting;
		CoopSession::CoopOwnerInventorySnapshot seen;
		const auto look = [&] { return looting.capture(actorId, autoPick.expectedWorldGeneration, seen); };
		{
			furnish(Crate);
			const auto item = lay(FIRSTAIDKIT, 25, WORLD_ITEM_DONTRENDER, 61);
			stand(beside(SOUTH));
			CHECK(!prepared(item) && look() && seen.groundItems.empty() && seen.nearbyLoot.empty(),
				"a closed crate neither shows nor gives what it holds");
			furnish(Crate | STRUCTURE_OPEN | STRUCTURE_SWITCH);
			CHECK(!prepared(item) && look() && seen.nearbyLoot.empty(), "a switch is no container");
			furnish(Table);
			CHECK(!prepared(item) && look() && seen.nearbyLoot.empty(), "what stock hides needs an open container");
			furnish(Crate | STRUCTURE_OPEN);
			CHECK(look() && seen.groundGrid == beside(SOUTH) && seen.groundItems.size() == 1 &&
				seen.groundItems[0].id == item && seen.groundItems[0].reach == CoopSession::CoopGroundReach::North &&
				seen.nearbyLoot == (std::vector<CoopSession::CoopNearbyLootMarker>{{table, FIRST_LEVEL, true, 2, true}}),
				"an open crate shows what it holds, and that it is north of the merc");
			using Contents = TacticalContainerContents;
			const auto holds = [&] { return CaptureCoopContainerContents(table); };
			CHECK(holds() == Contents::Takeable, "everybody hears that something in it can be taken");
			ResolveJa2TacticalWorldItem(item)->object[0]->data.bTrap = 1;
			CHECK(holds() == Contents::Takeable, "a trap on it is nobody's news");
			ResolveJa2TacticalWorldItem(item)->object[0]->data.bTrap = 0;
			ResolveJa2TacticalWorldItem(item)->object.fFlags |= OBJECT_ARMED_BOMB;
			CHECK(holds() == Contents::NotForCoop, "or that nothing can be");
			ResolveJa2TacticalWorldItem(item)->object.fFlags &= ~OBJECT_ARMED_BOMB;
			ResolveJa2TacticalWorldItem(item)->bVisible = HIDDEN_IN_OBJECT;
			CHECK(holds() == Contents::None, "nobody hears of what the team has not seen");
			ResolveJa2TacticalWorldItem(item)->bVisible = VISIBLE;
			furnish(Crate);
			CHECK(holds() == Contents::None, "nor of anything in a closed one");
			furnish(Table);
			CHECK(holds() == Contents::None, "and a table is no crate");
			// Neither picture of a few crates has the open flag: the second is the open one.
			{
				DB_STRUCTURE pictures[] = {*shapeRef.pDBStructure, *shapeRef.pDBStructure};
				DB_STRUCTURE_REF pair[] = {shapeRef, shapeRef};
				for (int open = 0; open < 2; ++open)
				{
					pictures[open].fFlags = STRUCTURE_GENERIC | STRUCTURE_OPENABLE;
					pictures[open].bPartnerDelta = open ? -1 : 1;
					pair[open].pDBStructure = &pictures[open];
				}
				furnish(Crate);
				furniture.pDBStructureRef = &pair[0];
				CHECK(!prepared(item) && holds() == Contents::None, "a closed one of those keeps its secret too");
				furniture.pDBStructureRef = &pair[1];
				CHECK(prepared(item) && holds() == Contents::Takeable, "and shows it once it stands open");
			}
			furnish(Crate | STRUCTURE_OPEN);
			CHECK(prepared(item) && dispatch(autoPick).status == SimulationCommandDispatchStatus::Applied && gone(item),
				"and gives it");
			// Blown up: what a closed crate held lies on the floor.
			furnish(Crate);
			const auto freed = lay(FIRSTAIDKIT, 25, WORLD_ITEM_DONTRENDER, 62);
			ResolveJa2TacticalWorldItem(freed)->bVisible = HIDDEN_IN_OBJECT;
			furnish(0);
			RevealAllUnburiedItems(table, FIRST_LEVEL);
			ITEM_POOL* pool = nullptr;
			CHECK(GetItemPool(table, &pool, FIRST_LEVEL) && pool && pool->bRenderZHeightAboveLevel == 0 &&
				pool->bVisible == VISIBLE && (pool->usFlags & WORLD_ITEM_DONTRENDER) == 0,
				"a destroyed crate leaves its loot on the ground, in the picture");
			stand(table);
			CHECK(look() && seen.groundItems.size() == 1 && seen.groundItems[0].reach == CoopSession::CoopGroundReach::OwnTile &&
				prepared(freed) && dispatch(autoPick).status == SimulationCommandDispatchStatus::Applied && gone(freed),
				"and a merc standing there takes it");
		}
		// What belongs to somebody is taken like anything else, and an owner who
		// sees it reacts, as in stock. Nobody is told beforehand.
		{
			constexpr UINT8 Owner = 90;
			const auto took = [&](TacticalWorldItemId id) {
				return dispatch(autoPick).status == SimulationCommandDispatchStatus::Applied && gone(id);
			};
			const auto noticed = [&] {
				if (gpCustomizableTimerCallback == nullptr) return false;
				gubNumShouldBecomeHostileOrSayQuote = 0;
				std::exchange(gpCustomizableTimerCallback, nullptr)();
				return gubNumShouldBecomeHostileOrSayQuote == 1 &&
					gubShouldBecomeHostileOrSayQuote[0] == competitor.identity().id();
			};
			// The look of the owner asks how light it is where the two stand.
			LEVELNODE land{};
			for (const INT32 grid : {competitor.position().gridNo(), beside(NORTH)}) GetMapElement(grid).pLandHead = &land;
			gpCustomizableTimerCallback = nullptr;
			competitor.identity().profile() = Owner;
			furnish(Table);
			stand(beside(NORTH));
			for (TacticalActor* merc : {&actor, &competitor})
			{
				INT16 x = 0, y = 0;
				ConvertGridNoToCenterCellXY(merc->position().gridNo(), &x, &y);
				merc->position().setWorldCoordinates(x, y);
			}
			gGameExternalOptions.ubStraightSightRange = 13;
			std::fill(std::begin(gGameExternalOptions.ubBrightnessVisionMod),
				std::end(gGameExternalOptions.ubBrightnessVisionMod), 100);
			TacticalActorVisibility::initializeRanges();
			const auto nobodys = lay(COMBAT_KNIFE, 25, 0, 71);
			CHECK(prepared(nobodys) && took(nobodys) && gpCustomizableTimerCallback == nullptr, "nobody minds what is nobody's");

			const auto kit = lay(FIRSTAIDKIT, 25, 0, 72), knife = lay(COMBAT_KNIFE, 25, 0, 73), third = lay(COMBAT_KNIFE, 25, 0, 74);
			const auto mark = lay(OWNERSHIP, 25, 0, 100);
			ResolveJa2TacticalWorldItem(mark)->bVisible = HIDDEN_ITEM;
			ResolveJa2TacticalWorldItem(mark)->object[0]->data.owner.ubOwnerProfile = Owner;
			ResolveJa2TacticalWorldItem(mark)->object[0]->data.owner.ubOwnerCivGroup = NON_CIV_GROUP;
			CHECK(look() && seen.groundItems.size() == 3 && std::none_of(seen.groundItems.begin(), seen.groundItems.end(),
				[&](const auto& ground) { return ground.id == mark; }) && !prepared(mark), "the marker is not among what a merc can take");
			// The game has one timer for this, and something else may be waiting on it.
			const CUSTOMIZABLE_TIMER_CALLBACK other = [] {};
			CHECK(prepared(kit), "somebody's kit can be taken");
			gpCustomizableTimerCallback = other;
			CHECK(!prepared(kit) && dispatch(autoPick).status == SimulationCommandDispatchStatus::Discarded &&
				gpCustomizableTimerCallback == other && ResolveJa2TacticalWorldItem(kit) != nullptr,
				"not while something else waits on the timer, which it leaves alone");
			gpCustomizableTimerCallback = nullptr;
			CHECK(prepared(kit) && took(kit) && noticed(), "the owner sees the kit go");
			CHECK(prepared(knife, BIGPOCK2POS) && took(knife) && noticed(), "and a knife that goes into a named pocket");
			actor.inventory()[BIGPOCK2POS].initialize();
			competitor.roster().inSector() = FALSE;
			CHECK(prepared(third) && took(third) && gpCustomizableTimerCallback != nullptr && !noticed() &&
				gubNumShouldBecomeHostileOrSayQuote == 0, "an owner who is not there does not");
			competitor.roster().inSector() = TRUE;
			competitor.identity().profile() = NO_PROFILE;
			for (const INT32 grid : {competitor.position().gridNo(), beside(NORTH)}) GetMapElement(grid).pLandHead = nullptr;
			remove(mark);
		}
		// Money is picked up like anything else, joins what the merc already has,
		// and goes from there into the players' account, whole and once.
		{
			const std::filesystem::path books = std::filesystem::temp_directory_path() /
				("ja2-money-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
			std::filesystem::create_directories(books / "TEMP");
			auto* const profile = new vfs::CVirtualProfile(L"_MONEY_TEST", vfs::Path(books.c_str()), true);
			getVFS()->getProfileStack()->pushProfile(profile);
			auto* const tree = new vfs::CDirectoryTree(vfs::Path(""), vfs::Path(books.c_str()));
			CHECK(tree->init(), "the books have a folder");
			profile->addLocation(tree);
			CHECK(getVFS()->addLocation(tree, profile), "the game can write there");
			InitializeJa2CampaignClock(86400 + 8 * 3600);
			LaptopSaveInfo.iCurrentBalance = 1000;

			Item[MONEY].usItemClass = IC_MONEY;
			Item[MONEY].ubPerPocket = 1;
			const auto cash = [&](INT16 condition, UINT32 amount) {
				const auto id = lay(MONEY, 25, 0, condition);
				ResolveJa2TacticalWorldItem(id)->object[0]->data.money.uiMoneyAmount = amount;
				return id;
			};
			const auto wallet = [&] {
				INT32 found = -1;
				for (INT32 slot = 0; slot < static_cast<INT32>(actor.inventory().size()); ++slot)
					if (actor.inventory()[slot].exists() && actor.inventory()[slot].usItem == MONEY)
						found = found < 0 ? slot : 1000;
				return found;
			};
			const auto pay = [&](const AuthoritativeDepositMoneyCommand& order) {
				BeginSimulationCommandFrameBudget(++frame, 1);
				return TryDispatchSimulationCommandNow(SimulationCommand{order}).status;
			};
			const UINT8 merc = actor.identity().profile();
			actor.identity().profile() = 7;
			CHECK(wallet() < 0, "the merc has no money yet");
			furnish(Table);
			stand(beside(NORTH));
			const auto nothing = cash(100, 0);
			CHECK(look() && seen.groundItems.empty() && !prepared(nothing), "money without an amount is no money");
			remove(nothing);
			const auto first = cash(100, 70300);
			CHECK(look() && seen.groundItems.size() == 1 && seen.groundItems[0].id == first &&
				seen.groundItems[0].summary.statusKind == CoopSession::CoopInventoryStatusKind::Money &&
				seen.groundItems[0].summary.resourceTotal == 70300, "the players read how much lies there");
			CHECK(prepared(first), "and a merc can take it");
			ResolveJa2TacticalWorldItem(first)->object[0]->data.money.uiMoneyAmount += 65536;
			CHECK(dispatch(autoPick).status == SimulationCommandDispatchStatus::Discarded, "not when the amount has changed meanwhile");
			ResolveJa2TacticalWorldItem(first)->object[0]->data.money.uiMoneyAmount -= 65536;
			CHECK(prepared(first) && dispatch(autoPick).status == SimulationCommandDispatchStatus::Applied && gone(first),
				"it goes into a pocket");
			const auto second = cash(100, 450);
			stand(beside(NORTH));
			CHECK(prepared(second) && dispatch(autoPick).status == SimulationCommandDispatchStatus::Applied && gone(second),
				"and more of it to the rest");
			const INT32 slot = wallet();
			CHECK(slot >= 0 && slot < NUM_INV_SLOTS, "in one pocket");
			if (slot >= 0 && slot < NUM_INV_SLOTS)
			{
				OBJECTTYPE& money = actor.inventory()[slot];
				CHECK(money.ubNumberOfObjects == 1 && money[0]->data.money.uiMoneyAmount == 70750, "all of it");
				CHECK(look() && seen.slots[slot].support == CoopSession::CoopInventorySlotSupport::OrdinarySwappable &&
					seen.slots[slot].statusKind == CoopSession::CoopInventoryStatusKind::Money &&
					seen.slots[slot].resourceTotal == 70750, "which the panel shows");
				AuthoritativeDepositMoneyCommand order;
				const auto ready = [&](INT32 from) {
					return PrepareAuthoritativeDepositMoneyCommand(actorId, static_cast<UINT8>(from), order);
				};
				const auto kept = [&](INT32 balance) {
					return money.exists() && money[0]->data.money.uiMoneyAmount == 70750 &&
						LaptopSaveInfo.iCurrentBalance == balance && IsJa2TacticalWorldIntegrityValid();
				};
				INT32 other = -1;
				for (INT32 at = BIGPOCK1POS; other < 0 && at < static_cast<INT32>(actor.inventory().size()); ++at)
					if (!actor.inventory()[at].exists()) other = at;
				CHECK(other >= 0 && !ready(other), "an empty pocket pays nothing in");
				MakeObject(actor.inventory()[other], COMBAT_KNIFE, 1, 90);
				CHECK(!ready(other), "nor does a knife");
				actor.inventory()[other].initialize();
				LaptopSaveInfo.iCurrentBalance = INT32_MAX - 70749;
				CHECK(!ready(slot) && kept(INT32_MAX - 70749), "an account that cannot hold it stays as it is");
				LaptopSaveInfo.iCurrentBalance = 1000;
				CHECK(ready(slot), "the money can be paid in");
				money[0]->data.money.uiMoneyAmount = 70751;
				CHECK(pay(order) == SimulationCommandDispatchStatus::Discarded && LaptopSaveInfo.iCurrentBalance == 1000,
					"not after the amount has changed");
				money[0]->data.money.uiMoneyAmount = 70750;
				// Something else has the books open: nothing is booked and nothing is lost.
				CHECK(AddTransactionToPlayersBookChecked(ANONYMOUS_DEPOSIT, 0, GetWorldTotalMin(), 500).succeeded() &&
					LaptopSaveInfo.iCurrentBalance == 1500, "the books have a page");
				{
					const auto held = FileOpen(FINANCES_DATA_FILE, FILE_ACCESS_READ, FALSE);
					CHECK(held && ready(slot) && pay(order) == SimulationCommandDispatchStatus::Discarded && kept(1500),
						"money the books do not take stays with the merc");
					if (held) FileClose(held);
				}
				const INT16 points = actor.actionPoints().current();
				CHECK(ready(slot) && pay(order) == SimulationCommandDispatchStatus::Applied && !money.exists() &&
					LaptopSaveInfo.iCurrentBalance == 72250 && actor.actionPoints().current() == points &&
					IsJa2TacticalWorldIntegrityValid(), "the account has it, the merc does not, and it costs no points");
				CampaignLedgerSnapshot written;
				CHECK(InspectFinanceLedger(written) == CampaignLedgerError::None && written.balance == 72250, "it stands in the books");
				CHECK(pay(order) == SimulationCommandDispatchStatus::Discarded && LaptopSaveInfo.iCurrentBalance == 72250,
					"the same order cannot pay twice");
			}
			// Stock's money boxes: out of the account, or a part of what the merc has.
			{
				AuthoritativeTakeMoneyCommand order;
				const auto ready = [&](std::uint8_t from, UINT32 amount) {
					return PrepareAuthoritativeTakeMoneyCommand(actorId, from, amount, order);
				};
				const auto take = [&] {
					BeginSimulationCommandFrameBudget(++frame, 1);
					return TryDispatchSimulationCommandNow(SimulationCommand{order}).status;
				};
				const auto holds = [&](INT32 slot, UINT32 amount) {
					const OBJECTTYPE& money = actor.inventory()[slot];
					return money.exists() && money.usItem == MONEY && money.ubNumberOfObjects == 1 &&
						money[0]->data.money.uiMoneyAmount == amount;
				};
				constexpr std::uint8_t account = AuthoritativeMoneyAccount;
				LaptopSaveInfo.iCurrentBalance = 400;
				CHECK(!ready(account, 410) && ready(account, 400), "no more than the account has");
				LaptopSaveInfo.iCurrentBalance = 72250;
				CHECK(!ready(account, 20010) && !ready(account, 0) && ready(account, 20000), "stock's most at once");
				CHECK(wallet() < 0, "nothing is taken yet");
				LaptopSaveInfo.iCurrentBalance = 19990;
				CHECK(take() == SimulationCommandDispatchStatus::Discarded && wallet() < 0 &&
					LaptopSaveInfo.iCurrentBalance == 19990, "not once somebody else has spent it");
				LaptopSaveInfo.iCurrentBalance = 72250;
				{
					const auto held = FileOpen(FINANCES_DATA_FILE, FILE_ACCESS_READ, FALSE);
					CHECK(held && ready(account, 1230) && take() == SimulationCommandDispatchStatus::Discarded && wallet() < 0 &&
						LaptopSaveInfo.iCurrentBalance == 72250, "what the books do not give out, nobody gets");
					if (held) FileClose(held);
				}
				const INT16 points = actor.actionPoints().current();
				CHECK(ready(account, 1230) && take() == SimulationCommandDispatchStatus::Applied &&
					LaptopSaveInfo.iCurrentBalance == 71020 && actor.actionPoints().current() == points &&
					IsJa2TacticalWorldIntegrityValid(), "the account pays, and it costs no points");
				const INT32 purse = order.destinationSlot;
				CHECK(wallet() == purse && holds(purse, 1230), "the merc has it in the pocket the order names");
				CampaignLedgerSnapshot written;
				CHECK(InspectFinanceLedger(written) == CampaignLedgerError::None && written.balance == 71020, "it stands in the books");
				CHECK(take() == SimulationCommandDispatchStatus::Discarded && LaptopSaveInfo.iCurrentBalance == 71020,
					"the same order cannot take twice");
				const auto from = static_cast<std::uint8_t>(purse);
				CHECK(!ready(from, 1230) && !ready(from, 1240) && ready(from, 230), "a part is less than the whole");
				actor.inventory()[purse][0]->data.money.uiMoneyAmount = 1240;
				CHECK(take() == SimulationCommandDispatchStatus::Discarded && holds(purse, 1240), "not after the amount has changed");
				actor.inventory()[purse][0]->data.money.uiMoneyAmount = 1230;
				CHECK(ready(from, 230) && take() == SimulationCommandDispatchStatus::Applied && order.destinationSlot != purse &&
					holds(purse, 1000) && holds(order.destinationSlot, 230) && LaptopSaveInfo.iCurrentBalance == 71020,
					"two piles, and the account has no part in it");
				actor.inventory()[order.destinationSlot].initialize();
				// Every place taken: nothing is booked.
				std::vector<INT32> filled;
				for (INT32 slot = HANDPOS; slot < static_cast<INT32>(actor.inventory().size()); ++slot)
					if (!actor.inventory()[slot].exists())
					{
						MakeObject(actor.inventory()[slot], COMBAT_KNIFE, 1, 90);
						filled.push_back(slot);
					}
				CHECK(!filled.empty() && !ready(account, 100) && !ready(from, 100) && LaptopSaveInfo.iCurrentBalance == 71020,
					"without a free place there is nowhere to put it");
				// Money from the ground still joins money: stock adds the amounts up.
				{
					const auto third = cash(100, 450);
					const auto pile = [&](AuthoritativePickupPileCommand& output) {
						return PrepareAuthoritativePickupPileCommand(actorId, &third, 1, output);
					};
					stand(beside(NORTH));
					AuthoritativePickupPileCommand take;
					OBJECTTYPE& money = actor.inventory()[purse];
					const OBJECTTYPE saved(money);
					MakeObject(money, COMBAT_KNIFE, 1, 90);
					CHECK(!CoopMercHasRoomFor(actorId, third) && pile(take) == DedicatedCoopItemAnswer::NoRoom,
						"full pockets without money take none");
					money = saved;
					CHECK(CoopMercHasRoomFor(actorId, third) && pile(take) == DedicatedCoopItemAnswer::Ready,
						"full pockets with money take more of it");
					BeginSimulationCommandFrameBudget(++frame, 1);
					CHECK(TryDispatchSimulationCommandNow(SimulationCommand{take}).status == SimulationCommandDispatchStatus::Applied &&
						gone(third) && holds(purse, 1450), "and it is all there");
					money = saved;
				}
				for (const INT32 slot : filled) actor.inventory()[slot].initialize();
				MakeObject(actor.inventory()[BIGPOCK1POS + 1], COMBAT_KNIFE, 1, 90);
				CHECK(!ready(BIGPOCK1POS + 1, 10), "a knife has no change");
				actor.inventory()[BIGPOCK1POS + 1].initialize();
				actor.inventory()[purse].initialize();
			}
			// A booby trap on an item, and a mine: the merc who reaches for the item sees
			// the trap or sets it off, and what is known is asked about on the client; the
			// order brings the answer, and stock does the rest.
			{
				const auto flags = actor.status().flags();
				const auto face = actor.renderBindings().faceIndex();
				const auto skills = actor.statistics();
				const auto disarm = APBPConstants[AP_DISARM_MINE];
				const auto morale = actor.morale().morale();
				// Nobody to practise or to speak here, and skills that leave stock's roll no way to fail.
				actor.identity().profile() = NO_PROFILE;
				actor.morale().morale() = 100;
				actor.status().flags() |= SOLDIER_MUTE;
				actor.renderBindings().faceIndex() = -1;
				actor.statistics().explosives() = actor.statistics().wisdom() = actor.statistics().dexterity() = 100;
				actor.statistics().experienceLevel() = 9;
				APBPConstants[AP_DISARM_MINE] = 6;
				AuthoritativeTrapAnswerCommand order;
				using Ready = DedicatedCoopApproach;
				const auto ready = [&](INT32 grid, TacticalWorldItemId id, std::uint8_t answer) {
					return PrepareAuthoritativeTrapAnswerCommand(actorId, grid, id, answer, order);
				};
				const auto dispatchAnswer = [&] {
					BeginSimulationCommandFrameBudget(++frame, 1);
					return TryDispatchSimulationCommandNow(SimulationCommand{order}).status;
				};
				using Status = SimulationCommandDispatchStatus;
				furnish(Table);
				stand(beside(NORTH));
				const auto kit = lay(FIRSTAIDKIT, 25, 0, 81);
				const auto onTable = [&]() -> OBJECTTYPE& { return ResolveJa2TacticalWorldItem(kit)->object; };
				onTable()[0]->data.bTrap = 1;
				CHECK(look() && seen.groundItems.size() == 1 && seen.groundItems[0].id == kit &&
					!seen.groundItems[0].knownTrapped && seen.disarmPoints == 6 && seen.minesInReach == 0 && !prepared(kit),
					"the client learns the price of a disarm, and nothing of a trap nobody has noticed");
				CHECK(ready(-1, kit, AuthoritativeTrapDisarm) == Ready::Refused, "nor can the client find out by asking");
				CHECK(ready(-1, kit, AuthoritativeTrapTouch) == Ready::Ready && dispatchAnswer() == Status::Applied &&
					(onTable().fFlags & OBJECT_KNOWN_TO_BE_TRAPPED) != 0 && actor.actionPoints().current() == 20 &&
					IsJa2TacticalWorldIntegrityValid(), "a merc who knows about traps sees it in time, for no points");
				CHECK(look() && seen.groundItems.size() == 1 && seen.groundItems[0].knownTrapped && !prepared(kit),
					"now the client can ask");
				CHECK(dispatchAnswer() == Status::Discarded && ready(-1, kit, AuthoritativeTrapTouch) == Ready::Refused,
					"and nobody reaches for it without the question");
				APBPConstants[AP_DISARM_MINE] = 21;
				CHECK(ready(-1, kit, AuthoritativeTrapDisarm) == Ready::TooFewPoints, "a disarm takes stock's points");
				APBPConstants[AP_DISARM_MINE] = 6;
				stand(beside(NORTH) + 1);
				CHECK(ready(-1, kit, AuthoritativeTrapDisarm) == Ready::Refused, "and a merc who stands at it");
				stand(beside(NORTH));
				CHECK(ready(-1, kit, AuthoritativeTrapDisarm) == Ready::Ready, "the answer is yes");
				onTable()[0]->data.bTrap = 2;
				CHECK(dispatchAnswer() == Status::Discarded && (onTable().fFlags & OBJECT_KNOWN_TO_BE_TRAPPED) != 0,
					"about this very trap");
				onTable()[0]->data.bTrap = 1;
				const unsigned kits = kitsCarried();
				CHECK(ready(-1, kit, AuthoritativeTrapDisarm) == Ready::Ready && dispatchAnswer() == Status::Applied && gone(kit) &&
					kitsCarried() == kits + 1 && actor.actionPoints().current() == 14 && gpItemPointer == nullptr,
					"the trap is off, and the merc has the item");

				const auto flat = [&] {
					std::memset(gubWorldMovementCosts, TRAVELCOST_FLAT, static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2);
				};
				const auto flagged = [&] {
					for (const LEVELNODE* node = GetMapElement(table).pStructHead; node != nullptr; node = node->pNext)
						if (node->usIndex == BLUEFLAG_GRAPHIC) return true;
					return false;
				};
				const auto flag = [&] {
					GetMapElement(table).uiFlags |= MAPELEMENT_PLAYER_MINE_PRESENT;
					CHECK(AddStructToTailForStaticPresentation(table, BLUEFLAG_GRAPHIC) != nullptr, "the flag stands");
				};
				const auto bury = [&] {
					const auto id = lay(COMBAT_KNIFE, 0, WORLD_ITEM_ARMED_BOMB, 100);
					WORLDITEM& mine = *ResolveJa2TacticalWorldItem(id);
					mine.bVisible = BURIED;
					mine.object.fFlags |= OBJECT_ARMED_BOMB;
					mine.object[0]->data.misc.usBombItem = COMBAT_KNIFE;
					mine.object[0]->data.misc.bBombStatus = 100;
					return id;
				};
				furnish(Table);
				stand(beside(NORTH));
				const auto mine = bury();
				MoveToGridCommand walk{};
				stand(table - 4);
				CHECK(PrepareDedicatedCoopLootApproach(actorId, table, WALKING, walk) == Ready::Refused,
					"nobody walks up to a mine nobody has found");
				stand(beside(NORTH));
				CHECK(FindWorldItemForBombInGridNo(table, FIRST_LEVEL) == static_cast<INT32>(mine.slot) &&
					ready(table, {}, AuthoritativeTrapDisarm) == Ready::Refused && look() && seen.minesInReach == 0 &&
					seen.nearbyLoot.empty(), "a mine nobody has found is on no client and cannot be asked for");
				GetMapElement(table).uiFlags |= MAPELEMENT_PLAYER_MINE_PRESENT;
				CHECK(look() && seen.minesInReach == 0 && ready(table, {}, AuthoritativeTrapDisarm) == Ready::Refused,
					"stock's mark without its flag says nothing either");
				flag();
				CHECK(look() && seen.minesInReach == (1u << static_cast<unsigned>(CoopSession::CoopGroundReach::South)),
					"the flag does, and the merc north of it can work on it");
				stand(table - 4);
				CHECK(PrepareDedicatedCoopLootApproach(actorId, table, WALKING, walk) == Ready::Ready &&
					walk.destinationGrid == beside(WEST) && ready(table, {}, AuthoritativeTrapDisarm) == Ready::Refused,
					"from farther away they walk up beside it first");
				stand(beside(NORTH));
				CHECK(ready(table, mine, AuthoritativeTrapDisarm) == Ready::Refused, "a mine is no item that lies there");
				CHECK(ready(table, {}, AuthoritativeTrapInspect) == Ready::Ready && order.item == mine && order.mine &&
					ready(table, {}, AuthoritativeTrapBlowUp) == Ready::Ready, "stock's other answers are there too");
				CHECK(ready(table, {}, AuthoritativeTrapRemoveFlag) == Ready::Ready && dispatchAnswer() == Status::Applied &&
					!flagged() && (GetMapElement(table).uiFlags & MAPELEMENT_PLAYER_MINE_PRESENT) != 0 &&
					ResolveJa2TacticalWorldItem(mine) != nullptr && actor.actionPoints().current() == 17,
					"without its flag the mine is still there and still marked, for half the points of a disarm");
				flat();
				CHECK(look() && seen.minesInReach == 0 && dispatchAnswer() == Status::Discarded, "for nobody to see");
				flag();
				stand(beside(NORTH));
				INT32 room = -1;
				for (INT32 at = BIGPOCK1POS; room < 0 && at < static_cast<INT32>(actor.inventory().size()); ++at)
					if (!actor.inventory()[at].exists()) room = at;
				CHECK(room >= 0 && ready(table, {}, AuthoritativeTrapDisarm) == Ready::Ready &&
					dispatchAnswer() == Status::Applied && gone(mine) && !flagged() &&
					FindWorldItemForBombInGridNo(table, FIRST_LEVEL) < 0 && gpItemPointer == nullptr,
					"a disarmed mine is gone, its flag with it");
				flat();
				// The palace basement: a mine in a doorway, on the same tile a device that
				// only the lever works, and the lever switches the mine off.
				{
					const auto off = bury(), device = bury();
					ResolveJa2TacticalWorldItem(off)->object[0]->data.misc.bDetonatorType = BOMB_PRESSURE;
					ResolveJa2TacticalWorldItem(device)->object.usItem = ACTION_ITEM;
					ResolveJa2TacticalWorldItem(device)->object[0]->data.misc.bDetonatorType = BOMB_REMOTE;
					const auto marked = [&] { return (GetMapElement(table).uiFlags & MAPELEMENT_PLAYER_MINE_PRESENT) != 0; };
					flag();
					CheckForBuriedBombsAndRemoveFlags(table, FIRST_LEVEL);
					CHECK(flagged() && marked(), "a mine that still goes off keeps its flag");
					TogglePressureActionItemsInGridNo(table);
					flat();
					CHECK(!flagged() && !marked() && (ResolveJa2TacticalWorldItem(off)->object.fFlags & OBJECT_DISABLED_BOMB) != 0,
						"one that is switched off loses it, and its tile is free");
					flag();
					TogglePressureActionItemsInGridNo(table);
					CHECK(flagged() && marked(), "switched on again it keeps the flag it gets");
					remove(off);
					CheckForBuriedBombsAndRemoveFlags(table, FIRST_LEVEL);
					flat();
					CHECK(!flagged() && !marked(), "and what only the lever works needs none");
					remove(device);
				}
				GetMapElement(table).uiFlags &= ~MAPELEMENT_PLAYER_MINE_PRESENT;

				// A mine that was set off blows up a moment later, once. Until then nobody
				// takes it away or sets it off again.
				const auto tactical = gTacticalStatus.uiFlags;
				const auto calm = [&] {
					gubElementsOnExplosionQueue = 0; gfExplosionQueueActive = FALSE;
					gTacticalStatus.uiFlags = tactical;
				};
				const auto goesOff = [&](TacticalWorldItemId id) {
					return gfExplosionQueueActive && gubElementsOnExplosionQueue == 1 && flagged() &&
						ResolveJa2TacticalWorldItem(id) != nullptr && IsJa2TacticalWorldIntegrityValid();
				};
				furnish(Table);
				const auto doomed = bury();
				flag();
				stand(beside(NORTH));
				CHECK(!gfExplosionQueueActive && ready(table, {}, AuthoritativeTrapBlowUp) == Ready::Ready &&
					dispatchAnswer() == Status::Applied && goesOff(doomed) && actor.actionPoints().current() == 19,
					"the merc sets the mine off, for a quarter of the points of a disarm");
				CHECK(dispatchAnswer() == Status::Discarded && goesOff(doomed), "the same order sets nothing off twice");
				for (const std::uint8_t answer : {AuthoritativeTrapDisarm, AuthoritativeTrapInspect,
					AuthoritativeTrapRemoveFlag, AuthoritativeTrapBlowUp})
					CHECK(ready(table, {}, answer) == Ready::Refused, "nobody touches a mine that is about to blow up");
				calm();
				actor.statistics().explosives() = 0;
				CHECK(ready(table, {}, AuthoritativeTrapDisarm) == Ready::Ready, "they may try it all the same");
				// A roll of nought is luck: stock lets even them do it then.
				for (auto roll = simulationRandom->checkpoint(); ; roll = simulationRandom->checkpoint())
					if (PreRandom(115) != 0)
					{
						CHECK(simulationRandom->restoreCheckpoint(roll) == SimulationRandomCheckpointError::None, "the roll is still to come");
						break;
					}
				CHECK(dispatchAnswer() == Status::Applied &&
					goesOff(doomed) && gpItemPointer == nullptr && actor.actionPoints().current() == 13,
					"a merc who knows nothing of explosives sets it off while they try to disarm it");
				calm();
				RemoveStructForStaticPresentation(table, BLUEFLAG_GRAPHIC);
				GetMapElement(table).uiFlags &= ~MAPELEMENT_PLAYER_MINE_PRESENT;
				remove(doomed);
				flat();
				CHECK(!flagged(), "the flag is gone, too");

				// Nor do they see a trap that is too good for them.
				const auto trapped = [&](TacticalWorldItemId id, INT8 level, bool noticed) {
					OBJECTTYPE& object = ResolveJa2TacticalWorldItem(id)->object;
					object[0]->data.bTrap = level;
					if (noticed) object.fFlags |= OBJECT_KNOWN_TO_BE_TRAPPED;
					return id;
				};
				furnish(Table);
				actor.statistics().experienceLevel() = 1;
				const unsigned before = kitsCarried();
				const auto bait = trapped(lay(FIRSTAIDKIT, 25, 0, 82), 9, false);
				stand(beside(NORTH));
				CHECK(ready(-1, bait, AuthoritativeTrapTouch) == Ready::Ready && dispatchAnswer() == Status::Applied &&
					gone(bait) && kitsCarried() == before && actor.actionPoints().current() == 20,
					"a trap the merc does not see goes off, and the item with it");
				actor.statistics().explosives() = 100;
				actor.statistics().experienceLevel() = 9;

				// A disarm changes nothing else about the thing: the bytes of a bomb's
				// detonator are part of an amount of money.
				const auto rigged = trapped(cash(100, 70300), 1, true);
				stand(beside(NORTH));
				CHECK(wallet() < 0 && ready(-1, rigged, AuthoritativeTrapDisarm) == Ready::Ready &&
					dispatchAnswer() == Status::Applied && gone(rigged), "money with a trap can be disarmed");
				const INT32 found = wallet();
				CHECK(found >= 0 && found < NUM_INV_SLOTS, "the merc has it");
				if (found >= 0 && found < NUM_INV_SLOTS)
				{
					CHECK(actor.inventory()[found][0]->data.money.uiMoneyAmount == 70300 &&
						actor.inventory()[found][0]->data.bTrap == 0, "all of it");
					actor.inventory()[found].initialize();
				}

				// A bomb somebody put down and a grenade that did not go off lie in the open,
				// armed. Stock asks about them as about a trap, and so does a pickup here.
				{
					Item[TNT].usItemClass = IC_BOMB;
					Item[TNT].ubPerPocket = 4;
					const auto bomb = lay(TNT, 25, WORLD_ITEM_ARMED_BOMB, 90);
					const auto lying = [&]() -> OBJECTTYPE& { return ResolveJa2TacticalWorldItem(bomb)->object; };
					lying().fFlags |= OBJECT_ARMED_BOMB;
					auto& set = lying()[0]->data.misc;
					set.bDetonatorType = BOMB_TIMED; set.bDelay = 3; set.usBombItem = TNT; set.ubBombOwner = 1;
					stand(beside(NORTH));
					CHECK(!prepared(bomb) && look() && seen.groundItems.size() == 1 && seen.groundItems[0].id == bomb &&
						!seen.groundItems[0].knownTrapped, "an armed bomb is seen like anything else, and no pickup takes it");
					CHECK(ready(-1, bomb, AuthoritativeTrapDisarm) == Ready::Refused &&
						ready(-1, bomb, AuthoritativeTrapTouch) == Ready::Ready && dispatchAnswer() == Status::Applied && look() &&
						seen.groundItems.size() == 1 && seen.groundItems[0].knownTrapped && !gone(bomb),
						"the merc who reaches for it notices that it is armed");
					trapped(bomb, 1, true);
					CHECK(ready(-1, bomb, AuthoritativeTrapDisarm) == Ready::Ready, "the player says yes");
					lying()[0]->data.misc.bDelay = 2;
					CHECK(dispatchAnswer() == Status::Discarded && !gone(bomb), "its clock ran on, and the question was about another one");
					CHECK(ready(-1, bomb, AuthoritativeTrapDisarm) == Ready::Ready && dispatchAnswer() == Status::Applied &&
						gone(bomb), "a disarm takes it");
					INT32 at = HANDPOS;
					while (at < static_cast<INT32>(actor.inventory().size()) && actor.inventory()[at].usItem != TNT) ++at;
					CHECK(at < static_cast<INT32>(actor.inventory().size()), "the merc has it");
					if (at < static_cast<INT32>(actor.inventory().size()))
					{
						OBJECTTYPE& had = actor.inventory()[at];
						CHECK((had.fFlags & (OBJECT_ARMED_BOMB | OBJECT_KNOWN_TO_BE_TRAPPED)) == 0 && had[0]->data.bTrap == 0 &&
							had[0]->data.misc.bDetonatorType == 0 && had[0]->data.misc.bDelay == 0 && had[0]->data.objectStatus == 90,
							"and it is harmless");
						CHECK(CaptureInventorySwapObjectState(actorId, static_cast<UINT8>(at)) > 1,
							"what it was set to before keeps nobody from moving it");
						had.initialize();
					}
					Item[TNT] = INVTYPE{};
				}

				// Hands and pockets full: it lies at the merc's feet, without its trap.
				std::vector<INT32> stuffed;
				for (INT32 at = HANDPOS; at < static_cast<INT32>(actor.inventory().size()); ++at)
					if (!actor.inventory()[at].exists() || actor.inventory()[at].usItem == FIRSTAIDKIT)
					{
						MakeObject(actor.inventory()[at], COMBAT_KNIFE, 1, 90);
						stuffed.push_back(at);
					}
				const auto spare = trapped(lay(FIRSTAIDKIT, 25, 0, 83), 1, true);
				stand(beside(NORTH));
				CHECK(ready(-1, spare, AuthoritativeTrapDisarm) == Ready::Ready && dispatchAnswer() == Status::Applied &&
					gone(spare) && kitsCarried() == 0 && gpItemPointer == nullptr, "no room for what was disarmed");
				ITEM_POOL* feet = nullptr;
				CHECK(GetItemPool(beside(NORTH), &feet, FIRST_LEVEL) && feet, "it is still there");
				if (feet)
				{
					OBJECTTYPE& object = gWorldItems[feet->iItemIndex].object;
					CHECK(feet->pNext == nullptr && object.usItem == FIRSTAIDKIT && object[0]->data.objectStatus == 83 &&
						object[0]->data.bTrap == 0 && (object.fFlags & OBJECT_KNOWN_TO_BE_TRAPPED) == 0,
						"at the merc's feet, and harmless");
					CHECK(RemoveItemFromPool(beside(NORTH), feet->iItemIndex, FIRST_LEVEL), "the floor is clear again");
				}
				for (const INT32 at : stuffed) actor.inventory()[at].initialize();

				// Whose it is minds, as with any other item: when the merc reaches for it
				// and when they take it.
				const auto minded = [&] {
					if (gpCustomizableTimerCallback == nullptr) return false;
					std::exchange(gpCustomizableTimerCallback, nullptr)();
					return true;
				};
				const auto mark = lay(OWNERSHIP, 25, 0, 100);
				ResolveJa2TacticalWorldItem(mark)->bVisible = HIDDEN_ITEM;
				ResolveJa2TacticalWorldItem(mark)->object[0]->data.owner.ubOwnerProfile = NO_PROFILE;
				ResolveJa2TacticalWorldItem(mark)->object[0]->data.owner.ubOwnerCivGroup = NON_CIV_GROUP;
				const auto theirs = trapped(lay(FIRSTAIDKIT, 25, 0, 84), 1, false);
				const CUSTOMIZABLE_TIMER_CALLBACK other = [] {};
				gpCustomizableTimerCallback = other;
				CHECK(ready(-1, theirs, AuthoritativeTrapTouch) == Ready::Refused && gpCustomizableTimerCallback == other,
					"not while something else waits on the timer");
				gpCustomizableTimerCallback = nullptr;
				CHECK(ready(-1, theirs, AuthoritativeTrapTouch) == Ready::Ready && dispatchAnswer() == Status::Applied && minded(),
					"the owner may see the merc reach for it");
				CHECK(ready(-1, theirs, AuthoritativeTrapDisarm) == Ready::Ready && dispatchAnswer() == Status::Applied &&
					gone(theirs) && minded(), "and take it");
				remove(mark);

				actor.status().flags() = flags;
				actor.renderBindings().faceIndex() = face;
				actor.statistics() = skills;
				actor.morale().morale() = morale;
				APBPConstants[AP_DISARM_MINE] = disarm;
				for (INT32 at = BIGPOCK1POS; at < static_cast<INT32>(actor.inventory().size()); ++at) actor.inventory()[at].initialize();
			}
			actor.identity().profile() = merc;
			vfs::CVirtualFileSystem::shutdownVFS();
			std::error_code ignored;
			std::filesystem::remove_all(books, ignored);
		}
		// Stock's pickup list with some of it chosen, part of a stack put down, and a
		// magazine for a gun or a robot. Whatever is repeated, stale or refused, the
		// same things are there afterwards.
		{
			using Answer = DedicatedCoopItemAnswer;
			using Status = SimulationCommandDispatchStatus;
			std::vector<OBJECTTYPE> kept;
			for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot)
			{
				kept.push_back(actor.inventory()[slot]);
				if (slot != HANDPOS && slot != SECONDHANDPOS) actor.inventory()[slot].initialize();
			}
			const auto send = [&](const auto& order) {
				BeginSimulationCommandFrameBudget(++frame, 1);
				return TryDispatchSimulationCommandNow(SimulationCommand{order}).status;
			};
			const auto lying = [&](UINT16 kind) {
				unsigned found = 0;
				for (const WORLDITEM& item : gWorldItems)
					if (item.fExists && item.object.usItem == kind) found += item.object.ubNumberOfObjects;
				return found;
			};
			const unsigned elsewhere = lying(FIRSTAIDKIT);
			const auto kits = [&] { return kitsCarried() + lying(FIRSTAIDKIT) - elsewhere; };
			AuthoritativePickupPileCommand take;
			const auto choose = [&](const std::vector<TacticalWorldItemId>& chosen) {
				return PrepareAuthoritativePickupPileCommand(actorId, chosen.data(), chosen.size(), take);
			};
			furnish(Table);
			stand(beside(NORTH));
			const auto one = lay(FIRSTAIDKIT, 25, 0, 81), two = lay(COMBAT_KNIFE, 25, 0, 82), three = lay(FIRSTAIDKIT, 25, 0, 83);
			CHECK(kits() == 2 && choose({one, three}) == Answer::Ready && take.expectedActionPointCost == 4 &&
				send(take) == Status::Applied && gone(one) && gone(three) && ResolveJa2TacticalWorldItem(two) != nullptr &&
				kitsCarried() == 2 && kits() == 2 && actor.actionPoints().current() == 16,
				"two of the three things come up for the points of one pickup, and the third stays");
			CHECK(send(take) == Status::Discarded && kits() == 2 && actor.actionPoints().current() == 16 &&
				choose({one}) == Answer::NotNow && choose({two, three}) == Answer::NotNow,
				"the same order takes nothing more, nor is there a second time for what is gone");
			CHECK(choose({two}) == Answer::Ready, "the knife can be taken");
			const auto four = lay(FIRSTAIDKIT, 25, 0, 84);
			CHECK(send(take) == Status::Discarded && ResolveJa2TacticalWorldItem(two) != nullptr,
				"not once the pile is another one than the player saw");
			stand(beside(NORTH));
			actor.actionPoints().current() = 3;
			CHECK(choose({two, four}) == Answer::TooFewPoints, "nor without the points");
			stand(beside(NORTH) + 1);
			CHECK(choose({two, four}) == Answer::NotNow, "nor out of reach");
			stand(beside(NORTH));
			// Room for one kit, and then for none.
			const auto five = lay(FIRSTAIDKIT, 25, 0, 85);
			std::vector<std::size_t> filled;
			for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot)
				if (!actor.inventory()[slot].exists())
				{
					MakeObject(actor.inventory()[slot], KEY_1, 1, 100);
					filled.push_back(slot);
				}
			for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot)
				if (actor.inventory()[slot].usItem == FIRSTAIDKIT) { MakeObject(actor.inventory()[slot], KEY_1, 1, 100); filled.push_back(slot); }
			MakeObject(actor.inventory()[BIGPOCK2POS], FIRSTAIDKIT, 3, 70);
			const unsigned before = kits();
			CHECK(choose({four, five}) == Answer::Ready && send(take) == Status::Applied && kitsCarried() == 4 &&
				kits() == before && lying(FIRSTAIDKIT) - elsewhere == 1, "what finds no place stays on the table");
			CHECK((choose({four}) == Answer::NoRoom || choose({five}) == Answer::NoRoom) && kits() == before,
				"and with no place at all nothing is ordered");
			for (const std::size_t slot : filled) actor.inventory()[slot].initialize();
			for (const auto id : {two, four, five})
				if (ResolveJa2TacticalWorldItem(id) != nullptr) remove(id);
			furnish(0);

			// Two of three kits go down where the merc stands.
			stand(beside(EAST) + 3);
			MakeObject(actor.inventory()[BIGPOCK2POS], FIRSTAIDKIT, 3, 70);
			AuthoritativeMoveStackCommand down;
			CHECK(PrepareAuthoritativeMoveStackCommand(actorId, actorId, BIGPOCK2POS, AuthoritativeStackGround, 2,
					AnyStackObject, down) == Answer::Ready && down.expectedActionPointCost == 4 && send(down) == Status::Applied &&
				kitsCarried() == 1 && kits() == 3 && actor.actionPoints().current() == 16, "part of a stack lies on the ground");
			CHECK(send(down) == Status::Discarded && kits() == 3 && kitsCarried() == 1, "and the order works once");
			for (std::size_t slot = 0; slot < gWorldItems.size(); ++slot)
				if (gWorldItems[slot].fExists && gWorldItems[slot].sGridNo == actor.position().gridNo())
					CHECK(gWorldItems[slot].object.ubNumberOfObjects == 2 &&
						RemoveItemFromPool(gWorldItems[slot].sGridNo, static_cast<INT32>(slot), FIRST_LEVEL), "in one heap");

			// Magazines: one of a stack onto the merc's own gun, then the robot's.
			const auto pistol = Item[SW38], clip = Item[CLIP38_6], other = Item[CLIP9_15];
			const auto pistolData = Weapon[SW38];
			const auto smallMagazine = Magazine[1], otherMagazine = Magazine[2];
			Item[SW38].usItemClass = IC_GUN;
			Item[SW38].ubPerPocket = 1;
			Weapon[SW38].ubCalibre = 1;
			Weapon[SW38].ubMagSize = 6;
			Weapon[SW38].swapClips = 1;
			Item[CLIP38_6].usItemClass = Item[CLIP9_15].usItemClass = IC_AMMO;
			Item[CLIP38_6].ubPerPocket = Item[CLIP9_15].ubPerPocket = 4;
			Item[CLIP38_6].ubClassIndex = 1;
			Item[CLIP9_15].ubClassIndex = 2;
			Magazine[1].ubCalibre = 1;
			Magazine[2].ubCalibre = 2;
			Magazine[1].ubMagSize = Magazine[2].ubMagSize = 6;
			Magazine[1].ubAmmoType = Magazine[2].ubAmmoType = 0;
			Magazine[1].ubMagType = Magazine[2].ubMagType = 0;
			// Stock's line about the reload needs fonts: too long a text is not shown.
			CHAR16 reloads[255];
			CHECK(std::wcsstr(Message[PlayerReloadsLine], L"reloads") != nullptr, "this is stock's line");
			std::copy(std::begin(Message[PlayerReloadsLine]), std::end(Message[PlayerReloadsLine]), reloads);
			constexpr CHAR16 tooLong[] = L"%600ls";
			std::copy(std::begin(tooLong), std::end(tooLong), Message[PlayerReloadsLine]);
			OBJECTTYPE& magazines = actor.inventory()[BIGPOCK1POS];
			OBJECTTYPE& ownGun = actor.inventory()[BIGPOCK3POS];
			actor.inventory()[BIGPOCK2POS].initialize();
			MakeObject(magazines, CLIP38_6, 2, 6);
			magazines[1]->data.ubShotsLeft = 3;
			MakeObject(ownGun, SW38, 1, 94);
			ownGun[0]->data.gun.ubGunShotsLeft = 2;
			ownGun[0]->data.gun.usGunAmmoItem = CLIP38_6;
			ownGun[0]->data.gun.bGunAmmoStatus = 100;
			const auto rounds = [&] {
				unsigned found = 0;
				for (TacticalActor* merc : {&actor, &competitor})
					for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot)
					{
						OBJECTTYPE& object = merc->inventory()[slot];
						for (UINT8 index = 0; object.exists() && index < object.ubNumberOfObjects; ++index)
							found += object.usItem == SW38 ? object[index]->data.gun.ubGunShotsLeft :
								object.usItem == CLIP38_6 ? object[index]->data.ubShotsLeft : 0;
					}
				return found;
			};
			const auto rested = [&] { actor.actionPoints().current() = competitor.actionPoints().current() = 100; };
			rested();
			AuthoritativeAttachItemCommand load;
			CHECK(rounds() == 11 && PrepareAuthoritativeAttachItemCommand(actorId, BIGPOCK1POS, BIGPOCK3POS, load, 1) &&
				send(load) == Status::Applied && ownGun[0]->data.gun.ubGunShotsLeft == 3 && rounds() == 11 &&
				magazines.ubNumberOfObjects == 2 && magazines[0]->data.ubShotsLeft + magazines[1]->data.ubShotsLeft == 8,
				"the magazine the player chose goes in, and the old one comes back to the stack");
			CHECK(send(load) == Status::Discarded && rounds() == 11, "once");
			ownGun.initialize();

			std::vector<OBJECTTYPE> robotKept;
			for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot)
			{
				robotKept.push_back(competitor.inventory()[slot]);
				competitor.inventory()[slot].initialize();
			}
			const INT32 robotGrid = competitor.position().gridNo();
			const INT32 post = beside(EAST) + 3;
			competitor.position().gridNo() = post;
			stand(post - 1);
			rested();
			MakeObject(magazines, CLIP38_6, 2, 6);
			magazines[1]->data.ubShotsLeft = 4;
			OBJECTTYPE& robotGun = competitor.inventory()[HANDPOS];
			MakeObject(robotGun, SW38, 1, 94);
			AuthoritativeReloadRobotCommand feed;
			MoveToGridCommand walk{};
			const auto ready = [&](std::uint8_t object) {
				return PrepareAuthoritativeReloadRobotCommand(actorId, competitorId, BIGPOCK1POS, object, feed, walk);
			};
			CHECK(ready(1) == Answer::NotNow, "a merc is no robot");
			competitor.status().flags() |= SOLDIER_ROBOT;
			// From afar stock walks the merc beside it, for the points of both together.
			stand(post - 3);
			CHECK(ready(1) == Answer::Walk && walk.soldier == actorId && walk.destinationGrid == post - 1 &&
				walk.movementMode == WALKING && !walk.reverse &&
				walk.authority == TacticalCommandAuthorityPolicy::DedicatedCoop && rounds() == 10,
				"the merc walks to the nearest tile beside it");
			const UINT16 points = GetAPsToReloadRobot(&actor, &competitor);
			CHECK(points > 4, "stock counts the walk");
			actor.actionPoints().current() = static_cast<INT16>(points - 1);
			CHECK(ready(1) == Answer::TooFewPoints, "one point short of the walk and the loading is too few");
			actor.actionPoints().current() = static_cast<INT16>(points);
			CHECK(ready(1) == Answer::Walk, "and exactly enough is enough");
			// Its body, without which its own tile is free to stand on.
			STRUCTURE robotBody{};
			robotBody.pDBStructureRef = &shapeRef;
			robotBody.fFlags = STRUCTURE_PERSON | STRUCTURE_BASE_TILE;
			robotBody.usStructureID = competitor.identity().id();
			robotBody.sGridNo = post;
			GetMapElement(post).pStructureHead = GetMapElement(post).pStructureTail = &robotBody;
			CHECK(ready(1) == Answer::Walk && walk.destinationGrid == post - 1, "nor does anybody stand on it");
			for (const UINT8 side : Sides)
				gubWorldMovementCosts[NewGridNo(post, DirectionInc(side))][side][FIRST_LEVEL] = TRAVELCOST_WALL;
			CHECK(ready(1) == Answer::NoPath, "nobody gets to a robot walled in on every side");
			for (const UINT8 side : Sides)
				gubWorldMovementCosts[NewGridNo(post, DirectionInc(side))][side][FIRST_LEVEL] = TRAVELCOST_FLAT;
			GetMapElement(post).pStructureHead = GetMapElement(post).pStructureTail = nullptr;
			MakeObject(magazines, CLIP9_15, 1, 6);
			CHECK(ready(AnyStackObject) == Answer::WrongAmmunition, "nor does anybody walk with the wrong calibre");
			MakeObject(magazines, CLIP38_6, 2, 6);
			magazines[1]->data.ubShotsLeft = 4;
			stand(post - 1);
			rested();
			CHECK(rounds() == 10 && ready(1) == Answer::Ready, "beside it they can load it");
			robotGun[0]->data.gun.bGunStatus = 93;
			CHECK(send(feed) == Status::Discarded && rounds() == 10 && magazines.ubNumberOfObjects == 2,
				"not once its gun is another one than they saw");
			CHECK(ready(1) == Answer::Ready && send(feed) == Status::Applied && robotGun[0]->data.gun.ubGunShotsLeft == 4 &&
				magazines.ubNumberOfObjects == 1 && magazines[0]->data.ubShotsLeft == 6 && rounds() == 10,
				"the magazine the player held goes in and leaves the stack");
			CHECK(send(feed) == Status::Discarded && rounds() == 10, "the order works once");
			rested();
			CHECK(ready(AnyStackObject) == Answer::Ready && send(feed) == Status::Applied &&
				robotGun[0]->data.gun.ubGunShotsLeft == 6 && magazines.usItem == CLIP38_6 && magazines.ubNumberOfObjects == 1 &&
				magazines[0]->data.ubShotsLeft == 4 && rounds() == 10, "the magazine that comes out goes to the merc, once");
			CHECK(ready(AnyStackObject) == Answer::NoRoom && rounds() == 10, "a full gun takes no more");
			// A bigger magazine of another kind: stock leaves the old one with the robot,
			// where no player gets it back.
			{
				const UINT8 end = Magazine[0].ubCalibre;
				Magazine[0].ubCalibre = 3;
				Magazine[2].ubCalibre = 1;
				Magazine[2].ubMagSize = 30;
				Magazine[2].ubAmmoType = 1;
				rested();
				robotGun[0]->data.gun.ubGunShotsLeft = 5;
				MakeObject(magazines, CLIP9_15, 1, 6);
				magazines[0]->data.ubShotsLeft = 20;
				const auto carried = [&](TacticalActor& merc, UINT16 kind) {
					unsigned found = 0;
					for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot)
					{
						OBJECTTYPE& object = merc.inventory()[slot];
						for (UINT8 index = 0; object.exists() && object.usItem == kind && index < object.ubNumberOfObjects; ++index)
							found += object[index]->data.ubShotsLeft;
					}
					return found;
				};
				const unsigned already = carried(actor, CLIP38_6);
				CHECK(ready(AnyStackObject) == Answer::Ready && send(feed) == Status::Applied &&
					robotGun[0]->data.gun.ubGunShotsLeft == 6 && robotGun[0]->data.gun.ubGunAmmoType == 1 &&
					carried(actor, CLIP9_15) == 14 && carried(actor, CLIP38_6) == already + 5 &&
					carried(competitor, CLIP38_6) == 0 && carried(competitor, CLIP9_15) == 0,
					"the old magazine of another size goes to the merc and not to the robot");
				CHECK(send(feed) == Status::Discarded && carried(actor, CLIP38_6) == already + 5, "once");
				for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot)
					if (&actor.inventory()[slot] != &magazines && actor.inventory()[slot].usItem == CLIP38_6)
						actor.inventory()[slot].initialize();
				Magazine[0].ubCalibre = end;
				Magazine[2].ubCalibre = 2;
				Magazine[2].ubMagSize = 6;
				Magazine[2].ubAmmoType = 0;
			}
			robotGun[0]->data.gun.ubGunShotsLeft = 1;
			MakeObject(magazines, CLIP9_15, 1, 6);
			CHECK(ready(AnyStackObject) == Answer::WrongAmmunition && magazines.exists(), "the wrong calibre is told");
			MakeObject(magazines, FIRSTAIDKIT, 1, 6);
			CHECK(ready(AnyStackObject) == Answer::WrongAmmunition && IsJa2TacticalWorldIntegrityValid(), "and so is a first aid kit");

			competitor.status().flags() &= ~SOLDIER_ROBOT;
			competitor.position().gridNo() = robotGrid;
			std::copy(std::begin(reloads), std::end(reloads), Message[PlayerReloadsLine]);
			Item[SW38] = pistol; Item[CLIP38_6] = clip; Item[CLIP9_15] = other;
			Weapon[SW38] = pistolData;
			Magazine[1] = smallMagazine; Magazine[2] = otherMagazine;
			for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot)
			{
				actor.inventory()[slot] = kept[slot];
				competitor.inventory()[slot] = robotKept[slot];
			}
		}
		// Items on top of a table and under it: stock gives the raised ones first,
		// at the first raised height in the pile (GetLargestZLevelOfItemPool).
		{
			furnish(Table);
			const auto below = lay(COMBAT_KNIFE, 0, 0, 63);
			const auto top = lay(FIRSTAIDKIT, 25, 0, 64);
			const auto other = lay(COMBAT_KNIFE, 12, 0, 65);
			stand(beside(WEST));
			CHECK(look() && seen.groundItems.size() == 1 && seen.groundItems[0].id == top &&
				seen.nearbyLoot.size() == 1 && seen.nearbyLoot[0].height == 2 && !seen.nearbyLoot[0].inContainer &&
				!prepared(other), "the top of the table comes first, and nothing from another height");
			CHECK(prepared(top) && dispatch(autoPick).status == SimulationCommandDispatchStatus::Applied && gone(top) &&
				look() && seen.groundItems.size() == 1 && seen.groundItems[0].id == other &&
				seen.nearbyLoot[0].height == 1, "then the next height");
			ResolveJa2TacticalWorldItem(other)->object.fFlags |= OBJECT_ARMED_BOMB;
			CHECK(look() && seen.groundItems.size() == 1 && seen.groundItems[0].id == below &&
				seen.nearbyLoot[0].height == 0 && prepared(below),
				"something on top that nobody can take does not block what lies under it");
			ResolveJa2TacticalWorldItem(other)->object.fFlags &= ~OBJECT_ARMED_BOMB;
			remove(other);
			remove(below);
		}
		// A map file can hold any height; the merc's inventory must survive it.
		for (const auto& [pixels, level] : {std::pair<INT8, int>{0, 0}, {12, 1}, {25, 2}, {37, 3}, {50, 4},
			{5, 0}, {7, 1}, {31, 2}, {-9, 0}, {-128, 0}, {127, 4}})
		{
			const auto item = lay(FIRSTAIDKIT, 0, 0, 66);
			ITEM_POOL* pool = nullptr;
			CHECK(GetItemPool(table, &pool, FIRST_LEVEL) && pool != nullptr, "one item");
			if (pool) pool->bRenderZHeightAboveLevel = pixels;
			// Stock counts a height below the floor as none.
			const bool shown = pixels >= 0;
			CHECK(look() && seen.nearbyLoot.size() == (shown ? 1u : 0u) &&
				(!shown || seen.nearbyLoot[0].height == level), "every height a map can hold has a level");
			remove(item);
		}
		// The cheap answer for every merc on every frame is stock's own answer.
		{
			STRUCTURE body{};
			body.fFlags = STRUCTURE_PERSON | STRUCTURE_BASE_TILE;
			body.usStructureID = 1;
			body.sGridNo = table;
			unsigned compared = 0, reached = 0;
			for (const UINT32 flags : {UINT32(0), Table, Crate, Crate | STRUCTURE_OPEN, Table | STRUCTURE_PASSABLE})
				for (const bool walled : {false, true})
				{
					furnish(flags);
					const auto item = lay(FIRSTAIDKIT, 25, 0, 67);
					if (walled) gubWorldMovementCosts[beside(NORTH)][NORTH][FIRST_LEVEL] = TRAVELCOST_WALL;
					for (INT32 row = -2; row <= 2; ++row)
						for (INT32 column = -2; column <= 2; ++column)
						{
							stand(table + row * WORLD_COLS + column);
							INT32 actionGrid = NOWHERE;
							UINT16 cost = 0;
							const bool stock = FindItemPickupAction(actor, table, actionGrid, cost) &&
								actionGrid == actor.position().gridNo();
							const bool cheap = ItemPoolWithinReach(&actor, table) != FALSE;
							CHECK(stock == cheap, "reach without a path search is stock's reach");
							++compared;
							reached += cheap;
						}
					gubWorldMovementCosts[beside(NORTH)][NORTH][FIRST_LEVEL] = TRAVELCOST_FLAT;
					remove(item);
				}
			// Two bare kinds of tile: only the tile itself. Three blocked kinds:
			// four sides (three with the wall), and the tile itself.
			CHECK(compared == 250 && reached == 4 + 3 * (5 + 4), "the comparison met both answers");
		}
		// The walk to it.
		{
			furnish(Table);
			const auto item = lay(FIRSTAIDKIT, 25, 0, 68);
			stand(table - 4);
			MoveToGridCommand walk{};
			CHECK(PrepareDedicatedCoopLootApproach(actorId, table, WALKING, walk) == DedicatedCoopApproach::Ready &&
				walk.soldier == actorId && walk.destinationGrid == beside(WEST) && walk.movementMode == WALKING &&
				walk.authority == TacticalCommandAuthorityPolicy::DedicatedCoop, "a click on a table walks the merc beside it");
			INT32 actionGrid = NOWHERE;
			UINT16 cost = 0;
			CHECK(FindItemPickupAction(actor, table, actionGrid, cost) && actionGrid == beside(WEST) && cost > 4,
				"for the walk and the pickup together");
			actor.actionPoints().current() = static_cast<INT16>(cost - 1);
			CHECK(PrepareDedicatedCoopLootApproach(actorId, table, WALKING, walk) == DedicatedCoopApproach::TooFewPoints,
				"one point short of both is too few");
			actor.actionPoints().current() = static_cast<INT16>(cost);
			CHECK(PrepareDedicatedCoopLootApproach(actorId, table, WALKING, walk) == DedicatedCoopApproach::Ready,
				"and exactly enough is enough");
			stand(table - 4);
			for (const UINT8 side : Sides) gubWorldMovementCosts[beside(side)][side][FIRST_LEVEL] = TRAVELCOST_WALL;
			CHECK(PrepareDedicatedCoopLootApproach(actorId, table, WALKING, walk) == DedicatedCoopApproach::Refused,
				"walled in on every side it cannot be reached");
			for (const UINT8 side : Sides) gubWorldMovementCosts[beside(side)][side][FIRST_LEVEL] = TRAVELCOST_FLAT;
			furnish(Crate);
			CHECK(PrepareDedicatedCoopLootApproach(actorId, table, WALKING, walk) == DedicatedCoopApproach::Refused,
				"nobody walks to what a closed crate holds");
			furnish(Table);
			stand(beside(EAST));
			CHECK(PrepareDedicatedCoopLootApproach(actorId, table, WALKING, walk) == DedicatedCoopApproach::Refused,
				"nor to what is already in reach");
			remove(item);
			stand(table - 4);
			CHECK(PrepareDedicatedCoopLootApproach(actorId, table, WALKING, walk) == DedicatedCoopApproach::Refused,
				"nor to an empty table");
		}
		furnish(0);
		ShutDownPathAI();
		MemFree(gubWorldMovementCosts);
		gubWorldMovementCosts = nullptr;
	}
	cleanup();
	std::printf("authoritative ground pickup: %d failure(s)\n", failures);
	return failures ? 1 : 0;
}
