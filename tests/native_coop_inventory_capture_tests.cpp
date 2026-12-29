// Actual native carried inventory projection; no installed assets or client simulation.
#include "CoopInventoryAuthority.h"
#include "Ja2/FullEngineCoopClientPresentationInventory.h"
#include "Weapons.h"
#include "Cursors.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "Handle Items.h"
#include "Isometric Utils.h"
#include "Items.h"
#include "Overhead.h"
#include "Simulation Commands.h"
#include "SoldierRepository.h"
#include "TacticalActor.h"
#include "TacticalEntityHost.h"
#include "TacticalInterruptHost.h"
#include "TacticalWorldAdapter.h"
#include "connect.h"

#include <cstdio>
#include <cstdlib>
#include <limits>
#include <new>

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

// No header declares it (Rotting Corpses.cpp).
extern void ReduceAmmoDroppedByNonPlayerSoldiers(TacticalActor* pSoldier, INT32 iInvSlot);

namespace
{
int failures = 0;
int allocationsUntilFailure = -1;
unsigned injectedFailures = 0;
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
	if (allocationsUntilFailure == 0)
	{
		allocationsUntilFailure = -1;
		++injectedFailures;
		throw std::bad_alloc();
	}
	if (allocationsUntilFailure > 0) --allocationsUntilFailure;
	if (void* memory = std::malloc(size == 0 ? 1 : size)) return memory;
	throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }

// The co-op client's action cursor for a hand item: stock's GetActionModeCursor
// (the weapon mode, then Item[].ubCursor) as far as a co-op action takes it.
void CheckHandActionCursor()
{
	constexpr UINT16 first = MAXITEMS - 40, used = 28;
	static INVTYPE saved[used];
	for (UINT16 index = 0; index < used; ++index) saved[index] = Item[first + index];
	const auto make = [](UINT16 item, UINT32 itemClass, UINT8 cursor) {
		Item[item] = INVTYPE{};
		Item[item].usItemClass = itemClass;
		Item[item].ubCursor = cursor;
	};
	const UINT16 rifle = first, throwingKnife = first + 1, rocket = first + 2, launcher = first + 3,
		grenade = first + 4, thrown = first + 5, knife = first + 6, knuckles = first + 7, kit = first + 8,
		splint = first + 9, drugKit = first + 10, canteen = first + 11, bomb = first + 12, oddToss = first + 13;
	make(rifle, IC_GUN, TARGETCURS);
	make(throwingKnife, IC_THROWING_KNIFE, TARGETCURS);
	make(rocket, IC_LAUNCHER, TARGETCURS);
	Item[rocket].usItemFlag = ITEM_rocketlauncher;
	make(launcher, IC_LAUNCHER, TRAJECTORYCURS);
	make(grenade, IC_GRENADE, TOSSCURS);
	make(thrown, IC_THROWN, TOSSCURS);
	make(knife, IC_BLADE, KNIFECURS);
	make(knuckles, IC_PUNCH, PUNCHCURS);
	make(kit, IC_MEDKIT, AIDCURS);
	make(splint, IC_MEDKIT, AIDCURS);
	Item[splint].usItemFlag = MEDICAL_SPLINT;
	make(drugKit, IC_MEDKIT, AIDCURS);
	Item[drugKit].drugtype = 1;
	make(canteen, IC_MISC, TOSSCURS);
	Item[canteen].drugtype = 1;
	make(bomb, IC_BOMB, INVALIDCURS);
	make(oddToss, IC_MISC, TOSSCURS);
	CHECK(FullEngineCoopClientHandActionKind(rifle, WM_NORMAL) == 1 &&
		FullEngineCoopClientHandActionKind(rifle, WM_AUTOFIRE) == 1, "a gun is stock's target cursor");
	CHECK(FullEngineCoopClientHandActionKind(rifle, WM_ATTACHED_GL) == 1 &&
		FullEngineCoopClientHandActionKind(rifle, WM_ATTACHED_GL_AUTO) == 1 &&
		FullEngineCoopClientHandActionKind(rifle, WM_ATTACHED_UB_BURST) == 1,
		"an attached launcher or underbarrel gun fires through the gun's cursor");
	CHECK(FullEngineCoopClientHandActionKind(rifle, WM_ATTACHED_BAYONET) == 2 &&
		FullEngineCoopClientHandActionKind(kit, WM_ATTACHED_BAYONET) == 0, "a gun set to its bayonet is stock's knife");
	CHECK(FullEngineCoopClientHandActionKind(throwingKnife, WM_NORMAL) == 1 &&
		FullEngineCoopClientHandActionKind(rocket, WM_NORMAL) == 1,
		"a throwing knife and a rocket launcher are stock's target cursor, like a gun");
	CHECK(FullEngineCoopClientHandActionKind(launcher, WM_NORMAL) == 3 &&
		FullEngineCoopClientHandActionKind(grenade, WM_NORMAL) == 3 &&
		FullEngineCoopClientHandActionKind(thrown, WM_NORMAL) == 3,
		"a trajectory launcher, a grenade and a thrown item are stock's throw cursors");
	CHECK(FullEngineCoopClientHandActionKind(knife, WM_NORMAL) == 2 &&
		FullEngineCoopClientHandActionKind(knuckles, WM_NORMAL) == 2, "a blade and a fist strike");
	CHECK(FullEngineCoopClientHandActionKind(kit, WM_NORMAL) == 4 &&
		FullEngineCoopClientHandActionKind(drugKit, WM_NORMAL) == 4,
		"a medical kit is stock's aid cursor, drug effects or not");
	CHECK(FullEngineCoopClientHandActionKind(splint, WM_NORMAL) == 0, "a splint is stock's own cursor: none here");
	CHECK(FullEngineCoopClientHandActionKind(canteen, WM_NORMAL) == 5 &&
		FullEngineCoopClientHandActionKind(bomb, WM_NORMAL) == 5,
		"an item applied to others and a bomb are used on a person or a tile");
	{
		// Every other item stock has a cursor for (GetActionModeCursor), with
		// its good and its bad picture.
		const UINT16 cutters = first + 14, tools = first + 15, remote = first + 16, xray = first + 17, jar = first + 18,
			can = first + 19, fuel = first + 20, looseSplint = first + 21, bag = first + 22, camera = first + 23,
			cuffs = first + 24, shovel = first + 25, mine = first + 26, plain = first + 27;
		make(cutters, IC_MISC, WIRECUTCURS);
		Item[cutters].usItemFlag2 = ITEM_wirecutters;
		make(tools, IC_KIT, REPAIRCURS);
		make(remote, IC_MISC, REMOTECURS);
		make(xray, IC_MISC, REMOTECURS);
		Item[xray].usItemFlag2 = ITEM_xray;
		make(jar, IC_MISC, JARCURS);
		make(can, IC_MISC, TINCANCURS);
		make(fuel, IC_MISC, REFUELCURS);
		make(looseSplint, IC_MISC, INVALIDCURS);
		Item[looseSplint].usItemFlag = MEDICAL_SPLINT;
		make(bag, IC_MISC, INVALIDCURS);
		Item[bag].usItemFlag = EMPTY_BLOOD_BAG;
		make(camera, IC_MISC, INVALIDCURS);
		Item[camera].usItemFlag = CAMERA;
		make(cuffs, IC_MISC, INVALIDCURS);
		Item[cuffs].usItemFlag = HANDCUFFS;
		make(shovel, IC_PUNCH, PUNCHCURS);
		make(mine, IC_BOMB, BOMBCURS);
		make(plain, IC_MISC, INVALIDCURS);
		const BOOLEAN prisoners = gGameExternalOptions.fAllowPrisonerSystem;
		const UINT16 built = gStructureConstruct[0].usCreationItem;
		gGameExternalOptions.fAllowPrisonerSystem = TRUE;
		const auto cursors = [](UINT16 item, UINT32 good, UINT32 bad) {
			return FullEngineCoopClientHandActionKind(item, WM_NORMAL) == 5 &&
				FullEngineCoopClientHandItemCursor(item, true, false) == good &&
				FullEngineCoopClientHandItemCursor(item, false, false) == bad;
		};
		CHECK(cursors(cutters, CURSOR_GOOD_WIRECUT, CURSOR_BAD_WIRECUT) && cursors(tools, CURSOR_REPAIR, CURSOR_REPAIRRED) &&
			cursors(remote, CURSOR_REMOTE_GRAY, CURSOR_REMOTE_GRAY) && cursors(jar, CURSOR_JARRED, CURSOR_JAR) &&
			cursors(can, CURSOR_CAN, CURSOR_CANRED) && cursors(fuel, CURSOR_FUEL_RED, CURSOR_FUEL),
			"cutters, tools, a detonator, a jar, a can and a gas can have stock's cursors");
		CHECK(cursors(looseSplint, CURSOR_SPLINT, CURSOR_SPLINT_RED) && cursors(bag, CURSOR_BLOODBAG, CURSOR_BLOODBAG_RED) &&
			cursors(camera, CURSOR_CAMERA, CURSOR_CAMERA_RED) && cursors(cuffs, CURSOR_HANDCUFF, CURSOR_HANDCUFF_RED) &&
			cursors(canteen, CURSOR_APPLYITEM, CURSOR_APPLYITEM_RED), "and so has what is used on a person");
		CHECK(cursors(mine, CURSOR_BOMB_GRAY, CURSOR_BOMB_GRAY) && cursors(bomb, CURSOR_BOMB_GRAY, CURSOR_BOMB_GRAY),
			"a bomb is planted, and stock's cursor is the same everywhere");
		CHECK(FullEngineCoopClientHandActionKind(shovel, WM_NORMAL) == 2, "a tool that builds nothing strikes");
		if (!TileIsOutOfBounds(1))
		{
			gStructureConstruct[0].usCreationItem = shovel;
			CHECK(cursors(shovel, CURSOR_FORTIFICATION, CURSOR_FORTIFICATION_RED), "sandbags and shovels build");
		}
		CHECK(cursors(xray, CURSOR_REMOTE_GRAY, CURSOR_REMOTE_GRAY), "the X-ray device is used under the detonator's cursor");
		CHECK(FullEngineCoopClientHandActionKind(plain, WM_NORMAL) == 0 &&
			FullEngineCoopClientHandItemCursor(plain, true, false) == CURSOR_NORMAL &&
			FullEngineCoopClientHandItemCursor(MAXITEMS, true, false) == CURSOR_NORMAL,
			"an item stock uses on nothing keeps the arrow");
		gGameExternalOptions.fAllowPrisonerSystem = FALSE;
		CHECK(FullEngineCoopClientHandActionKind(cuffs, WM_NORMAL) == 0, "no handcuffs without the prisoner rules");
		gGameExternalOptions.fAllowPrisonerSystem = prisoners;
		gStructureConstruct[0].usCreationItem = built;
	}
	CHECK(FullEngineCoopClientHandActionKind(oddToss, WM_NORMAL) == 0,
		"a toss cursor on an item the throw command refuses (not a grenade or thrown item) is none");
	CHECK(FullEngineCoopClientHandActionKind(MAXITEMS, WM_NORMAL) == 0, "no item, no cursor");
	CHECK(FullEngineCoopClientItemIsGun(rifle) && !FullEngineCoopClientItemIsGun(rocket) &&
		!FullEngineCoopClientItemIsGun(MAXITEMS), "the unload's gun test is stock's IC_GUN");
	for (UINT16 index = 0; index < used; ++index) Item[first + index] = saved[index];
}

// What the client takes for "this goes onto that" when a player clicks a gun with a
// magazine on the cursor: the server loads it, or answers why not.
void CheckMagazineOntoGun()
{
	constexpr UINT16 rifle = MAXITEMS - 20, clip = MAXITEMS - 19;
	const INVTYPE savedRifle = Item[rifle], savedClip = Item[clip];
	const auto savedWeapon = Weapon[rifle];
	const auto savedMagazine = Magazine[3];
	Item[rifle] = INVTYPE{}; Item[rifle].usItemClass = IC_GUN;
	Item[clip] = INVTYPE{}; Item[clip].usItemClass = IC_AMMO; Item[clip].ubClassIndex = 3;
	Weapon[rifle].ubCalibre = 7;
	Magazine[3].ubCalibre = 7; Magazine[3].ubMagType = AMMO_MAGAZINE;
	CHECK(FullEngineCoopClientItemFitsOnto(clip, rifle), "a magazine goes onto a gun of its calibre");
	CHECK(!FullEngineCoopClientItemFitsOnto(rifle, clip), "the gun does not go onto the magazine");
	Magazine[3].ubMagType = AMMO_BOX;
	CHECK(!FullEngineCoopClientItemFitsOnto(clip, rifle), "a box of ammunition fills magazines, not guns");
	Magazine[3].ubMagType = AMMO_BULLET; Magazine[3].ubCalibre = 8;
	CHECK(!FullEngineCoopClientItemFitsOnto(clip, rifle), "another calibre does not fit");
	Magazine[3].ubCalibre = 7;
	CHECK(FullEngineCoopClientItemFitsOnto(clip, rifle), "loose rounds of its calibre load the gun too");
	Item[rifle] = savedRifle; Item[clip] = savedClip;
	Weapon[rifle] = savedWeapon; Magazine[3] = savedMagazine;
}

int main()
{
	CheckHandActionCursor();
	CheckMagazineOntoGun();
	using Status = CoopSession::CoopInventoryStatusKind;
	using Support = CoopSession::CoopInventorySlotSupport;
	GameContext& game = GetGameContext();
	const bool running = game.beginInitialization() &&
		game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning();
	CHECK(running, "native inventory fixture starts the bound runtime");
	if (!running) return 1;
	auto& repository = GetJa2SoldierRepository();
	repository.initializeSlots();
	ResetJa2TacticalActorRosters();
	ResetJa2TacticalInterruptForNewWorld();
	NotifyJa2TacticalWorldLoaded(1);
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
	gbPlayerNum = OUR_TEAM;
	is_networked = is_client = is_server = false;
	gGameOptions.ubInventorySystem = INVENTORY_OLD;
	TacticalActor& actor = *repository.resolve(0);
	actor.identity().id() = SoldierID{0};
	actor.identity().incarnation() = 101;
	actor.roster().active() = actor.roster().inSector() = TRUE;
	actor.roster().team() = OUR_TEAM;
	actor.actionPoints().current() = 0; // Projection does not require action admission.
	CHECK(AdoptJa2TacticalEntity(actor), "exact native actor adopted");
	const TacticalEntityId id = GetJa2TacticalEntityId(actor);
	const auto world = GetJa2TacticalWorldAdapter().liveTurnIdentity();
	gMAXITEMS_READ = DEFAULT_BPACK + 1;
	Item[FIRSTAIDKIT].usItemClass = IC_MEDKIT;
	Item[COMBAT_KNIFE].usItemClass = IC_BLADE;
	Item[LOCKSMITHKIT].usItemClass = IC_KIT;
	Item[SW38].usItemClass = IC_GUN;
	Item[CLIP38_6].usItemClass = IC_AMMO;
	Item[DEFAULT_VEST].usItemClass = IC_LBEGEAR;
	Item[CANTEEN].usItemClass = IC_MISC;
	OBJECTTYPE& pocket = actor.inventory()[BIGPOCK1POS];
	MakeObject(pocket, FIRSTAIDKIT, 1, 73);
	pocket.ubMission = 7;
	pocket.fFlags = OBJECT_MODIFIED;
	pocket[0]->data.sRepairThreshold = 79;
	pocket[0]->data.sObjectFlag = 0x1020304050607080ULL;
	pocket[0]->data.bTemperature = 12.5f;
	pocket[0]->attachments.resize(4); // Native NAS empty placeholders.

	Ja2CoopInventoryAuthority authority;
	CoopSession::CoopOwnerInventorySnapshot view;
	CHECK(authority.capture(id, world.worldGeneration, view) &&
		view.inventoryRevision == 1 && view.slots.size() == NUM_INV_SLOTS &&
		view.actor == id && view.worldGeneration == world.worldGeneration &&
		view.slots[BIGPOCK1POS].item == FIRSTAIDKIT &&
		view.slots[BIGPOCK1POS].support == Support::OrdinarySwappable &&
		view.slots[BIGPOCK1POS].statusKind == Status::MedicalKitPoints &&
		view.slots[BIGPOCK1POS].resourceTotal == 73 &&
		view.groundGrid == -1 && view.groundLevel == -1 && view.groundItems.empty() && view.nearbyLoot.empty(),
		"capture projects dense carried slots while leaving unavailable ground context explicit");
	CHECK(authority.capture(id, world.worldGeneration, view) && view.inventoryRevision == 1,
		"unchanged capture retains its private inventory revision");
	pocket[0]->data.sObjectFlag ^= 1;
	CHECK(authority.capture(id, world.worldGeneration, view) && view.inventoryRevision == 2 &&
		view.slots[BIGPOCK1POS].firstCondition == 73,
		"private metadata changes advance revision despite identical display summary");
	pocket[0]->data.sObjectFlag ^= 1;
	CHECK(authority.capture(id, world.worldGeneration, view) && view.inventoryRevision == 3,
		"value restoration advances revision instead of reusing a previous token");
	const auto retained = view;
	CHECK(!authority.capture(id, world.worldGeneration + 1, view) && view == retained,
		"wrong-world capture preserves previous caller output");
	actor.inventory()[BIGPOCK3POS].ubMission = 1;
	CHECK(!authority.capture(id, world.worldGeneration, view) && view == retained,
		"noncanonical empty storage is never advertised as a usable empty slot");
	actor.inventory()[BIGPOCK3POS].initialize();
	pocket.ubNumberOfObjects += 1;
	CHECK(!authority.capture(id, world.worldGeneration, view) && view == retained,
		"malformed stack count cannot manufacture a new inventory revision");
	pocket.ubNumberOfObjects -= 1;
	CHECK(authority.capture(id, world.worldGeneration, view) && view.inventoryRevision == 3,
		"rejected captures did not commit hidden revision changes");


	// Fail both initial candidate storage and the return-copy allocation. No
	// committed token may change until a complete replacement can be returned.
	pocket[0]->data.sObjectFlag ^= 1;
	for (int failurePoint : {0, 1})
	{
		allocationsUntilFailure = failurePoint;
		const bool captured = authority.capture(id, world.worldGeneration, view);
		allocationsUntilFailure = -1;
		CHECK(!captured && view == retained, "allocation failure leaves caller output intact");
	}
	CHECK(injectedFailures == 2, "both capture allocations fail inside native projection");
	pocket[0]->data.sObjectFlag ^= 1;
	CHECK(authority.capture(id, world.worldGeneration, view) && view.inventoryRevision == 3,
		"failed changed-state captures never commit an unseen revision");

	const auto ordinary = CaptureInventorySwapObjectState(id, BIGPOCK1POS);
	CHECK(ordinary != 0 && CaptureInventorySwapObjectState({id.slot, id.incarnation + 1}, BIGPOCK1POS) == 0 &&
		CaptureInventorySwapObjectState(id, UINT8_MAX) == 0,
		"object proof requires exact actor identity and an existing slot");
	pocket[0]->data.bFiller = 19.5f;
	CHECK(CaptureInventorySwapObjectState(id, BIGPOCK1POS) == ordinary,
		"unused native filler does not cause stale-state changes");
	pocket[0]->data.bTrap = 1;
	CHECK(CaptureInventorySwapObjectState(id, BIGPOCK1POS) == 0 &&
		authority.capture(id, world.worldGeneration, view) &&
		view.slots[BIGPOCK1POS].support == Support::UnsupportedComplex &&
		view.slots[BIGPOCK1POS].statusKind == Status::Unknown && view.slots[BIGPOCK1POS].resourceTotal == 0,
		"trapped stacks stay visible as unsupported without invented metrics");
	pocket[0]->data.bTrap = 0;
	pocket[0]->data.bTemperature = std::numeric_limits<float>::quiet_NaN();
	CHECK(CaptureInventorySwapObjectState(id, BIGPOCK1POS) == 0, "nonfinite object state is unsupported");
	pocket[0]->data.bTemperature = 12.5f;
	MakeObject(pocket[0]->attachments.front(), COMBAT_KNIFE, 1, 80);
	const auto attachedState = CaptureInventorySwapObjectState(id, BIGPOCK1POS);
	CHECK(attachedState != 0 && attachedState != ordinary, "an ordinary attachment is part of an ordinary graph's state");
	pocket[0]->attachments.front()[0]->data.objectStatus = 70;
	CHECK(CaptureInventorySwapObjectState(id, BIGPOCK1POS) != attachedState, "the attachment's own state is fingerprinted");
	MakeObject(pocket[0]->attachments.front(), DEFAULT_VEST, 1, 80);
	pocket[0]->attachments.front()[0]->data.bTrap = 1;
	CHECK(CaptureInventorySwapObjectState(id, BIGPOCK1POS) == 0,
		"an attachment that is not ordinary itself (a trapped one) keeps the graph unsupported");
	pocket[0]->attachments.front().initialize();
	{
		// Campaign loot classes: keys (their ID is state), grenades, a launcher
		// with its grenade attached, appliables, load-bearing gear.
		Item[KEY_1].usItemClass = IC_KEY;
		Item[GL_HE_GRENADE].usItemClass = IC_GRENADE;
		Item[GLAUNCHER].usItemClass = IC_LAUNCHER;
		Item[ADRENALINE_BOOSTER].usItemClass = IC_APPLIABLE;
		OBJECTTYPE& loot = actor.inventory()[BIGPOCK3POS];
		const OBJECTTYPE saved = loot;
		MakeObject(loot, KEY_1, 1, 100);
		loot[0]->data.key.ubKeyID = 7;
		const auto key7 = CaptureInventorySwapObjectState(id, BIGPOCK3POS);
		loot[0]->data.key.ubKeyID = 8;
		CHECK(key7 != 0 && CaptureInventorySwapObjectState(id, BIGPOCK3POS) != key7,
			"a key is ordinary and its ID is part of its state");
		MakeObject(loot, GL_HE_GRENADE, 2, 90);
		CHECK(CaptureInventorySwapObjectState(id, BIGPOCK3POS) != 0, "a grenade stack is ordinary");
		MakeObject(loot, GLAUNCHER, 1, 95);
		loot[0]->attachments.resize(1);
		MakeObject(loot[0]->attachments.front(), GL_HE_GRENADE, 1, 100);
		CHECK(CaptureInventorySwapObjectState(id, BIGPOCK3POS) != 0, "a launcher with its grenade attached is ordinary");
		MakeObject(loot, ADRENALINE_BOOSTER, 1, 100);
		CHECK(CaptureInventorySwapObjectState(id, BIGPOCK3POS) != 0, "an appliable is ordinary");
		// What a dead enemy leaves of a stack of magazines can be picked up.
		const auto team = actor.roster().team();
		Magazine[Item[CLIP38_6].ubClassIndex].ubMagType = AMMO_MAGAZINE;
		bool fewer = false;
		for (int fallen = 0; fallen < 40; ++fallen)
		{
			MakeObject(loot, CLIP38_6, 5, 6);
			actor.roster().team() = ENEMY_TEAM;
			ReduceAmmoDroppedByNonPlayerSoldiers(&actor, BIGPOCK3POS);
			actor.roster().team() = team;
			fewer = fewer || loot.ubNumberOfObjects < 5;
			CHECK(loot.ubNumberOfObjects >= 1 && loot.objectStack.size() == loot.ubNumberOfObjects &&
				CaptureInventorySwapObjectState(id, BIGPOCK3POS) != 0, "a dead enemy's magazines are as many as they say");
		}
		CHECK(fewer, "some of the magazines are lost, as in stock");
		MakeObject(loot, DEFAULT_VEST, 1, 100);
		const auto emptyVest = CaptureInventorySwapObjectState(id, BIGPOCK3POS);
		CHECK(emptyVest != 0, "an empty vest is ordinary");
		// What a taken-off vest holds lies in LBEArray and is part of its state.
		const auto contentsAtRest = LBEArray.size();
		if (LoadBearingEquipment.empty()) LoadBearingEquipment.resize(1);
		CreateLBE(&loot, actor.identity().id(), 12);
		OBJECTTYPE& held = LBEArray.back().inv[3];
		CHECK(CaptureInventorySwapObjectState(id, BIGPOCK3POS) != 0, "a vest with empty contents is ordinary");
		MakeObject(held, KEY_1, 1, 100);
		held[0]->data.key.ubKeyID = 7;
		const auto filledVest = CaptureInventorySwapObjectState(id, BIGPOCK3POS);
		held[0]->data.key.ubKeyID = 8;
		CHECK(filledVest != 0 && filledVest != emptyVest && CaptureInventorySwapObjectState(id, BIGPOCK3POS) != filledVest,
			"a filled vest is ordinary and what it holds is part of its state");
		held[0]->data.bTrap = 1;
		CHECK(CaptureInventorySwapObjectState(id, BIGPOCK3POS) == 0, "a vest is as opaque as what it holds");
		// A vest in a vest in a vest: two levels are followed.
		MakeObject(held, DEFAULT_VEST, 1, 90);
		CreateLBE(&held, actor.identity().id(), 12);
		MakeObject(LBEArray.back().inv[0], DEFAULT_VEST, 1, 70);
		CHECK(CaptureInventorySwapObjectState(id, BIGPOCK3POS) != 0, "an empty vest in a vest in a vest is ordinary");
		OBJECTTYPE& deepest = LBEArray.back().inv[0];
		CreateLBE(&deepest, actor.identity().id(), 12);
		CHECK(CaptureInventorySwapObjectState(id, BIGPOCK3POS) == 0, "deeper contents stay outside");
		DestroyLBE(&deepest); DestroyLBE(&held); DestroyLBE(&loot);
		CHECK(LBEArray.size() == contentsAtRest && CaptureInventorySwapObjectState(id, BIGPOCK3POS) == emptyVest,
			"the emptied vest is ordinary again");
		loot[0]->data.lbe.bLBE = -1; loot[0]->data.lbe.uniqueID = 987654;
		CHECK(CaptureInventorySwapObjectState(id, BIGPOCK3POS) == 0 && loot[0]->data.lbe.bLBE == -1,
			"missing contents make it opaque; looking repairs nothing");
		loot = saved;
	}
	pocket[0]->data.gun.ubGunAmmoType = UINT8_MAX;
	CHECK(CaptureInventorySwapObjectState(id, BIGPOCK1POS) == 0, "active LBE union alias is unsupported");
	pocket[0]->data.gun.ubGunAmmoType = 0;
	CHECK(CaptureInventorySwapObjectState(id, BIGPOCK1POS) == ordinary,
		"ordinary proof restores after all unsupported fields are restored");

	OBJECTTYPE& misc = actor.inventory()[BIGPOCK2POS];
	MakeObject(misc, CANTEEN, 1, 80);
	CHECK(authority.capture(id, world.worldGeneration, view) &&
		view.slots[BIGPOCK2POS].support == Support::OrdinarySwappable &&
		view.slots[BIGPOCK2POS].statusKind == Status::Unknown && view.slots[BIGPOCK2POS].resourceTotal == 0,
		"ordinary canteen is movable without claiming its status represents condition or known resource points");
	for (UINT16 special : {UINT16(SWITCH), UINT16(ACTION_ITEM), UINT16(OWNERSHIP)})
	{
		Item[special].usItemClass = IC_MISC;
		MakeObject(misc, special, 1, 80);
		CHECK(CaptureInventorySwapObjectState(id, BIGPOCK2POS) == 0,
			"native control/ownership objects never become ordinary movable misc items");
	}
	misc.initialize();

	OBJECTTYPE& hand = actor.inventory()[HANDPOS];
	OBJECTTYPE& offhand = actor.inventory()[SECONDHANDPOS];
	OBJECTTYPE& ammunition = actor.inventory()[SMALLPOCK1POS];
	OBJECTTYPE& medical = actor.inventory()[SMALLPOCK2POS];
	MakeObject(hand, SW38, 1, 94);
	hand[0]->data.gun.ubGunAmmoType = 1;
	hand[0]->data.gun.ubGunShotsLeft = 6;
	hand[0]->data.gun.usGunAmmoItem = CLIP38_6;
	hand[0]->data.gun.bGunAmmoStatus = 100;
	MakeObject(offhand, LOCKSMITHKIT, 1, 99);
	MakeObject(ammunition, CLIP38_6, 2, 6);
	ammunition[1]->data.ubShotsLeft = 3;
	ammunition[0]->attachments.resize(1);
	MakeObject(medical, FIRSTAIDKIT, 3, 0);
	medical[0]->data.objectStatus = 73;
	medical[1]->data.objectStatus = 40;
	MakeObject(actor.inventory()[VESTPOCKPOS], DEFAULT_VEST, 1, 97);
	Ja2CoopInventoryAuthority metricsAuthority;
	CoopSession::CoopOwnerInventorySnapshot metrics;
	CHECK(metricsAuthority.capture(id, world.worldGeneration, metrics) && metrics.inventoryRevision == 1 &&
		metrics.slots[HANDPOS].statusKind == Status::Condition && metrics.slots[HANDPOS].firstCondition == 94 &&
		metrics.slots[HANDPOS].resourceTotal == 0 &&
		metrics.slots[SECONDHANDPOS].statusKind == Status::ToolKitPoints && metrics.slots[SECONDHANDPOS].resourceTotal == 99 &&
		metrics.slots[SMALLPOCK1POS].statusKind == Status::AmmoRounds && metrics.slots[SMALLPOCK1POS].resourceTotal == 9 &&
		metrics.slots[SMALLPOCK2POS].statusKind == Status::MedicalKitPoints && metrics.slots[SMALLPOCK2POS].resourceTotal == 113 &&
		metrics.slots[VESTPOCKPOS].support == Support::OrdinarySwappable &&
		metrics.slots[VESTPOCKPOS].statusKind == Status::Condition && metrics.slots[VESTPOCKPOS].firstCondition == 97 &&
		metrics.slots[VESTPOCKPOS].resourceTotal == 0,
		"metrics distinguish gun and vest condition, tool points and full stack rounds/medical points");
	ammunition[1]->data.ubShotsLeft = 2;
	CHECK(metricsAuthority.capture(id, world.worldGeneration, metrics) && metrics.inventoryRevision == 2 &&
		metrics.slots[SMALLPOCK1POS].firstCondition == 6 && metrics.slots[SMALLPOCK1POS].resourceTotal == 8,
		"non-first ammunition use updates aggregate and private revision");
	medical[2]->data.objectStatus = 1;
	CHECK(metricsAuthority.capture(id, world.worldGeneration, metrics) && metrics.inventoryRevision == 3 &&
		metrics.slots[SMALLPOCK2POS].firstCondition == 73 && metrics.slots[SMALLPOCK2POS].resourceTotal == 114,
		"non-first medical points change is visible without changing the first item or object count");
	medical[0]->data.objectStatus = 0;
	CHECK(metricsAuthority.capture(id, world.worldGeneration, metrics) &&
		metrics.slots[SMALLPOCK2POS].firstCondition == 0 && metrics.slots[SMALLPOCK2POS].resourceTotal == 41,
		"a depleted first kit remains distinct from remaining points in the stack");
	ammunition[0]->data.ubShotsLeft = 40000;
	ammunition[1]->data.ubShotsLeft = 65535;
	CHECK(metricsAuthority.capture(id, world.worldGeneration, metrics) &&
		static_cast<UINT16>(metrics.slots[SMALLPOCK1POS].firstCondition) == 40000 &&
		metrics.slots[SMALLPOCK1POS].resourceTotal == 105535,
		"unsigned native ammunition quantities do not turn into negative totals");
	MakeObject(ammunition[0]->attachments.front(), DEFAULT_VEST, 1, 80);
	ammunition[0]->attachments.front()[0]->data.bTrap = 1;
	CHECK(metricsAuthority.capture(id, world.worldGeneration, metrics) &&
		metrics.slots[SMALLPOCK1POS].support == Support::UnsupportedComplex &&
		metrics.slots[SMALLPOCK1POS].statusKind == Status::Unknown && metrics.slots[SMALLPOCK1POS].resourceTotal == 0,
		"attachment graphs suppress formerly known metrics instead of publishing partial totals");
	MakeObject(ammunition, CLIP38_6, 255, 0);
	for (auto& object : ammunition.objectStack) object.data.ubShotsLeft = 65535;
	CHECK(metricsAuthority.capture(id, world.worldGeneration, metrics) &&
		metrics.slots[SMALLPOCK1POS].resourceTotal == 16711425 && metrics.slots[SMALLPOCK1POS].count == 255,
		"largest native stack sums exactly without narrowing or truncation");
	const auto priorRevision = metrics.inventoryRevision;
	Item[LOCKSMITHKIT].usItemClass = IC_MEDKIT;
	CHECK(metricsAuthority.capture(id, world.worldGeneration, metrics) && metrics.inventoryRevision == priorRevision + 1 &&
		metrics.slots[SECONDHANDPOS].statusKind == Status::MedicalKitPoints,
		"authority-selected semantic changes advance revision even with identical object bytes");
	gGameOptions.ubInventorySystem = INVENTORY_NEW;
	CHECK(metricsAuthority.capture(id, world.worldGeneration, metrics) && metrics.inventoryRevision == priorRevision + 2 &&
		metrics.usesNewInventory, "inventory mode is included in the replacement revision");
	const auto gunFingerprint = CaptureInventorySwapObjectState(id, HANDPOS);
	hand[0]->data.gun.ubGunShotsLeft -= 1;
	CHECK(CaptureInventorySwapObjectState(id, HANDPOS) != gunFingerprint &&
		metricsAuthority.capture(id, world.worldGeneration, metrics) && metrics.inventoryRevision == priorRevision + 3,
		"loaded gun ammunition changes invalidate the inventory token even when display condition is unchanged");


	// The authority produces native values only. Session/baseline/owner fields
	// remain for the authenticated transport to stamp before the merged codec.
	CHECK(metrics.sessionEpoch == 0 && metrics.baselineId == 0 && metrics.owner == CoopSession::PeerIdentity{},
		"native projection does not claim transport or ownership identity");
	const auto nativeMetrics = metrics;
	metrics.sessionEpoch = 17;
	metrics.baselineId = 23;
	metrics.owner[0] = 9;
	std::vector<std::uint8_t> bytes;
	CoopSession::CoopOwnerInventorySnapshot decoded;
	CHECK(CoopSession::EncodeCoopOwnerInventorySnapshot(metrics, bytes) == CoopSession::CoopInventoryCodecResult::Success &&
		CoopSession::DecodeCoopOwnerInventorySnapshot(bytes.data(), bytes.size(), decoded) == CoopSession::CoopInventoryCodecResult::Success &&
		decoded == metrics, "actual native carried projection survives the bounded owner codec unchanged");
	CHECK(metricsAuthority.capture(id, world.worldGeneration, metrics) && metrics == nativeMetrics,
		"recapture replaces prior caller transport stamps with native-only contents");

	const auto beforeRejectedActor = metrics;
	actor.roster().inSector() = FALSE;
	CHECK(!metricsAuthority.capture(id, world.worldGeneration, metrics) && metrics == beforeRejectedActor,
		"departed actors cannot publish new carried inventory");
	actor.roster().inSector() = TRUE;
	actor.roster().team() = ENEMY_TEAM;
	CHECK(!metricsAuthority.capture(id, world.worldGeneration, metrics) && metrics == beforeRejectedActor,
		"non-player actors cannot publish owner inventory");
	actor.roster().team() = OUR_TEAM;
	CHECK(ReleaseJa2TacticalEntity(actor), "retire original actor identity");
	actor.identity().incarnation() = 102;
	CHECK(AdoptJa2TacticalEntity(actor), "adopt replacement actor in the same native slot");
	const auto replacement = GetJa2TacticalEntityId(actor);
	CHECK(!metricsAuthority.capture(id, world.worldGeneration, metrics) && metrics == beforeRejectedActor &&
		metricsAuthority.capture(replacement, world.worldGeneration, metrics) && metrics.inventoryRevision == 1 &&
		metrics.actor == replacement, "replacement actor resets its ledger without reviving stale identity");
	NotifyJa2TacticalWorldLoaded(2);
	CHECK(metricsAuthority.capture(replacement, 2, metrics) && metrics.inventoryRevision == 1 && metrics.worldGeneration == 2,
		"new world resets all carried inventory revision ledgers");
	MarkJa2TacticalWorldIntegrityFailure();
	const auto beforeIntegrityFailure = metrics;
	CHECK(!metricsAuthority.capture(replacement, 2, metrics) && metrics == beforeIntegrityFailure,
		"failed native world integrity blocks owner publication");
	const auto beforeUnload = metrics;
	NotifyJa2TacticalWorldUnloaded();
	CHECK(!metricsAuthority.capture(replacement, 2, metrics) && metrics == beforeUnload,
		"unloaded worlds reject capture without changing caller output");
	CHECK(game.commands().empty() && game.commandJournal().size() == 0 && actor.actionPoints().current() == 0,
		"observation creates no command, journal entry or AP mutation");
	std::printf("native owner inventory capture: %s\n", failures == 0 ? "PASS" : "FAIL");
	return failures ? 1 : 0;
}
