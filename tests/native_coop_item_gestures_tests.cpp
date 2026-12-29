// What the server does with the orders about carried items, in a data-free loaded world:
// every gesture whole or not at all, and no item, round or coin more or less afterwards,
// whatever two players order one after the other from old pictures.
#include "DedicatedCoopItemGestures.h"
#include "DedicatedCoopTacticalHost.h"

#include "Animation Cache.h"
#include "Animation Control.h"
#include "Animation Data.h"
#include "CoopItemRecords.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "Handle Items.h"
#include "Interface Panels.h"
#include "Item Types.h"
#include "Items.h"
#include "Map Information.h"
#include "MemMan.h"
#include "Overhead.h"
#include "PATHAI.H"
#include "Points.h"
#include "Soldier Profile Constants.h"
#include "Soldier Profile.h"
#include "SoldierRepository.h"
#include "Squads.h"
#include "TacticalActor.h"
#include "TacticalActorRouteExecution.h"
#include "TacticalActorStateFlags.h"
#include "TacticalActorVisibility.h"
#include "TacticalEntityHost.h"
#include "TacticalInterruptHost.h"
#include "TacticalWorldAdapter.h"
#include "TacticalWorldItemHost.h"
#include "Weapons.h"
#include "World Items.h"
#include "World Tile Map.h"
#include "connect.h"
#include "random.h"
#include "renderworld.h"
#include "strategicmap.h"
#include "tiledef.h"
#include "worlddef.h"

#include <Engine/Core/SimulationRandom.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{
	std::fprintf(stderr, "ShutdownWithErrorBox: %s\n", message ? message : "");
	std::exit(1);
}

using namespace CoopSession;
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)

constexpr UINT16 Rag = 900, Pistol = 901, Rifle = 902, Clip = 903, Box = 904, Kit = 905, Helmet = 906, Pack = 907, BigThing = 908, Tracer = 909,
	Scope = 910, Crate = 911, NightGoggles = 912, SunGoggles = 913, GasMask = 914, Canteen = 915, Bomb = 916;
constexpr UINT8 Here = 1, Full = 2;                  // pocket kinds
constexpr UINT8 PistolRounds = 6, BoxRounds = 20, CrateRounds = 40;
constexpr UINT8 RobotProfile = 200;

INT32 Middle() { return (WORLD_ROWS / 2) * WORLD_COLS + WORLD_COLS / 2; }

TacticalActor& Person(std::uint16_t slot, INT32 grid)
{
	TacticalActor& actor = *GetJa2SoldierRepository().resolve(slot);
	actor.identity().id() = SoldierID{slot};
	actor.identity().incarnation() = 101u + slot;
	actor.identity().profile() = NO_PROFILE;
	actor.identity().bodyType() = REGMALE;
	actor.roster().active() = actor.roster().inSector() = TRUE;
	actor.roster().team() = OUR_TEAM;
	actor.assignment().current() = FIRST_SQUAD;
	actor.deployment().sectorX() = 9;
	actor.deployment().sectorY() = 9;
	actor.deployment().sectorZ() = 0;
	actor.deployment().vehicleId() = -1;
	actor.position().gridNo() = grid;
	actor.position().level() = FIRST_LEVEL;
	actor.position().direction() = SOUTH;
	actor.pathing().desiredDirection() = SOUTH;
	actor.animationPlayback().state() = CROUCHING;
	actor.animationPlayback().surface() = 0;
	actor.vitals().health() = actor.vitals().maximumHealth() = 100;
	actor.vitals().breath() = actor.vitals().maximumBreath() = 100;
	actor.actionPoints().current() = actor.actionPoints().initial() = 100;
	actor.fireControl().selectBarrelMode(1);
	CHECK(AdoptJa2TacticalEntity(actor), "a person of the fixture is known");
	return actor;
}

void Give(OBJECTTYPE& object, UINT16 item, std::vector<INT16> states)
{
	object.initialize();
	object.usItem = item;
	object.ubNumberOfObjects = static_cast<UINT8>(states.size());
	object.objectStack.resize(states.size());
	for (std::size_t index = 0; index < states.size(); ++index)
	{
		if (Item[item].usItemClass & IC_AMMO) object[index]->data.ubShotsLeft = static_cast<UINT16>(states[index]);
		else object[index]->data.objectStatus = states[index];
	}
}
void GiveGun(OBJECTTYPE& object, UINT16 item, UINT16 rounds)
{
	Give(object, item, {90});
	object[0]->data.gun.ubGunShotsLeft = rounds;
	object[0]->data.gun.usGunAmmoItem = Clip;
	object[0]->data.gun.ubGunAmmoType = Magazine[Item[Clip].ubClassIndex].ubAmmoType;
}

// What there is in all, by what may not change: things by number, rounds, and the state of
// a kit, which joining moves from one to the other.
using Totals = std::map<unsigned, std::uint64_t>;
constexpr unsigned Rounds = 100000, Coins = 100001;
void Add(Totals& totals, const CoopItem& item)
{
	if (!item.exists()) return;
	for (const CoopItemUnit& unit : item.units)
	{
		if (Item[item.item].usItemClass & IC_AMMO) totals[Rounds] += static_cast<std::uint16_t>(unit.status);
		else if (item.item == Kit) totals[Kit] += static_cast<std::uint16_t>(unit.status);
		else if (Item[item.item].usItemClass & IC_MONEY) totals[Coins] += unit.amount;
		else ++totals[item.item];
		totals[Rounds] += unit.kind == CoopItemKind::Gun ? unit.rounds : 0;
		for (const CoopItem& attached : unit.attachments) Add(totals, attached);
		for (const CoopItemPocket& pocket : unit.pockets) Add(totals, pocket.item);
	}
}
Totals Count()
{
	Totals totals;
	for (std::uint16_t slot = 0; slot < 4; ++slot)
	{
		const TacticalActor& merc = *GetJa2SoldierRepository().resolve(slot);
		if (merc.roster().active())
		{
			for (int place = 0; place < NUM_INV_SLOTS; ++place) Add(totals, CaptureCoopItem(merc.inventory()[place]));
			// About to be thrown.
			if (merc.pendingItem().hasObject()) Add(totals, CaptureCoopItem(*merc.pendingItem().object()));
		}
	}
	for (std::size_t index = 0; index < gWorldItems.size(); ++index)
		if (gWorldItems[index].fExists) Add(totals, CaptureCoopItem(gWorldItems[index].object));
	for (auto entry = totals.begin(); entry != totals.end();)
		if (entry->second) ++entry;
		else entry = totals.erase(entry);
	return totals;
}

std::uint32_t MarkAt(const TacticalActor& merc, int place) { return CoopItemMark(CaptureCoopItem(merc.inventory()[place])); }
CoopHeldItem Held(const TacticalActor& merc, int place, std::uint8_t count)
{
	return {GetJa2TacticalEntityId(merc), static_cast<std::uint8_t>(place), MarkAt(merc, place), count, AnyCoopItemOfStack};
}
CoopItemPut Onto(const CoopHeldItem& held, const TacticalActor& merc, int place, CoopItemPutMode mode = CoopItemPutMode::Place)
{
	return {held, GetJa2TacticalEntityId(merc), static_cast<std::uint8_t>(place), MarkAt(merc, place), mode};
}

template <class Order>
CoopBookAnswer Run(const CoopBookView& view, void (*write)(CoopBookWriter&, const Order&), const Order& order,
	CoopBookAnswer (*handle)(const CoopBookView&, const CoopBookOrder&))
{
	CoopBookWriter writer;
	write(writer, order);
	CoopBookOrder sent;
	sent.bytes = writer.bytes();
	return handle(view, sent);
}
CoopBookAnswer Do(const CoopBookView& view, const CoopItemPut& put) { return Run(view, &WriteCoopItemPut, put, &PutDedicatedCoopItem); }
CoopBookAnswer Do(const CoopBookView& view, const CoopItemTidy& tidy) { return Run(view, &WriteCoopItemTidy, tidy, &TidyDedicatedCoopItem); }
CoopBookAnswer Do(const CoopBookView& view, const CoopItemHand& hand) { return Run(view, &WriteCoopItemHand, hand, &HandDedicatedCoopItem); }
CoopBookAnswer Do(const CoopBookView& view, const CoopItemUse& use) { return Run(view, &WriteCoopItemUse, use, &UseDedicatedCoopItem); }
CoopBookAnswer Do(const CoopBookView& view, const CoopItemKeyOrder& key) { return Run(view, &WriteCoopItemKey, key, &PressDedicatedCoopItemKey); }
CoopBookAnswer Do(const CoopBookView& view, const CoopPackOrder& pack) { return Run(view, &WriteCoopPackOrder, pack, &HandleDedicatedCoopPacks); }
CoopBookAnswer Do(const CoopBookView& view, const CoopSectorItemsOrder& sector)
{
	return Run(view, &WriteCoopSectorItemsOrder, sector, &ArrangeDedicatedCoopSectorItems);
}
bool Works(const CoopBookAnswer& answer) { return answer.outcome == CoopBookOutcome::Applied; }

void Strip(TacticalActor& merc)
{
	for (int place = 0; place < NUM_INV_SLOTS; ++place) merc.inventory()[place].initialize();
	merc.actionPoints().current() = 100;
	merc.inventory().zipperFlag() = merc.inventory().dropPackFlag() = FALSE;
}
void ClearGround()
{
	for (std::size_t slot = 0; slot < gWorldItems.size(); ++slot)
		if (gWorldItems[slot].fExists) (void)RemoveItemFromPool(gWorldItems[slot].sGridNo, static_cast<INT32>(slot), gWorldItems[slot].ubLevel);
}
std::size_t OnGround()
{
	std::size_t count = 0;
	for (std::size_t slot = 0; slot < gWorldItems.size(); ++slot) count += gWorldItems[slot].fExists ? 1 : 0;
	return count;
}

void MakeItems()
{
	gMAXITEMS_READ = Bomb + 1;
	const auto item = [](UINT16 number, UINT32 itemClass, UINT8 perPocket, UINT16 size) {
		Item[number].usItemClass = itemClass;
		Item[number].ubPerPocket = perPocket;
		Item[number].ItemSize = size;
		Item[number].ubGraphicType = 0;
		Item[number].ubGraphicNum = 0;
	};
	item(Rag, IC_MISC, 1, 1);
	item(Pistol, IC_GUN, 1, 1);
	item(Rifle, IC_GUN, 1, 1);
	Item[Rifle].usItemFlag |= ITEM_twohanded;
	item(Clip, IC_AMMO, 4, 0);
	item(Tracer, IC_AMMO, 4, 0);
	item(Box, IC_AMMO, 1, 1);
	item(Kit, IC_MEDKIT, 4, 0);
	item(Helmet, IC_ARMOUR, 1, 1);
	item(Pack, IC_LBEGEAR, 1, 1);
	item(BigThing, IC_MISC, 1, 2);
	item(Scope, IC_MISC, 4, 0);
	item(Crate, IC_AMMO, 1, 1);
	item(NightGoggles, IC_FACE, 4, 0);
	item(SunGoggles, IC_FACE, 4, 0);
	item(GasMask, IC_FACE, 4, 0);
	item(Canteen, IC_MISC, 4, 0);
	item(Bomb, IC_BOMB, 4, 0);
	Item[NightGoggles].nightvisionrangebonus = 10;
	Item[SunGoggles].dayvisionrangebonus = 5;
	Item[SunGoggles].brightlightvisionrangebonus = 10;
	Item[GasMask].usItemFlag |= ITEM_gasmask;
	Item[Canteen].usItemFlag2 |= ITEM_canteen;
	Item[Canteen].usPortionSize = 20;
	// A scope goes on the pistol, for five points.
	Item[Scope].usItemFlag |= ITEM_attachment;
	Item[Scope].ulAttachmentPoint = Item[Pistol].ulAvailableAttachmentPoint = 1;
	Item[Scope].ubAttachToPointAPCost = 5;
	// The class index of a gun is its own number, as in the game's tables.
	Item[Pistol].ubClassIndex = Pistol;
	Item[Rifle].ubClassIndex = Rifle;
	Item[Clip].ubClassIndex = 1;
	Item[Box].ubClassIndex = 2;
	Item[Tracer].ubClassIndex = 3;
	Item[Crate].ubClassIndex = 4;
	// The same number as the box has among the magazines: a helmet is no box for all that.
	Item[Helmet].ubClassIndex = 2;
	Armour[2].ubArmourClass = ARMOURCLASS_HELMET;
	for (const UINT16 gun : {Pistol, Rifle})
	{
		Weapon[gun].ubCalibre = gun == Pistol ? 1 : 2;
		Weapon[gun].ubMagSize = PistolRounds;
		Weapon[gun].ubWeaponClass = gun == Pistol ? HANDGUNCLASS : RIFLECLASS;
		Weapon[gun].ubWeaponType = gun == Pistol ? GUN_PISTOL : GUN_RIFLE;
		Weapon[gun].swapClips = 1;
		Weapon[gun].APsToReload = 5;
	}
	Magazine[1] = {1, PistolRounds, 0, AMMO_MAGAZINE, Clip};
	Magazine[2] = {1, BoxRounds, 0, AMMO_BOX, Box};
	Magazine[3] = {1, PistolRounds, 1, AMMO_MAGAZINE, Tracer};
	Magazine[4] = {1, CrateRounds, 0, AMMO_CRATE, Crate};
	// By daylight everybody sees across the field.
	gGameExternalOptions.ubStraightSightRange = 13;
	for (INT8& share : gGameExternalOptions.ubBrightnessVisionMod) share = 100;
	TacticalActorVisibility::initializeRanges();
	// What is worn changes a merc's morale, and that asks how far the campaign is, which
	// divides by these; x86 traps on a missing divisor where ARM gives zero.
	gGameOptions.ubDifficultyLevel = DIF_LEVEL_EASY;
	zDiffSetting[DIF_LEVEL_EASY].iNumKillsPerProgressPoint = 10;
	NUMBER_OF_SAMS = 1;
	gpSamSectorX[0] = 2;
	gpSamSectorY[0] = 4;
	SectorInfo[SECTOR(2, 4)].ubTraversability[THROUGH_STRATEGIC_MOVE] = ROAD;
	// Every pocket takes four small things or one big one, and none the biggest.
	gGameExternalOptions.guiMaxItemSize = 2;
	LoadBearingEquipment.resize(2);
	LoadBearingEquipment[0].lbePocketIndex.assign(12, Here);
	LoadBearingEquipment[1] = LoadBearingEquipment[0];
	LoadBearingEquipment[1].lbeClass = BACKPACK;
	LoadBearingEquipment[1].lbeFilledSize = 1;
	Item[Pack].ubClassIndex = 1;
	LBEPocketType.resize(VEHICLE_POCKET_TYPE + 1);
	for (POCKETTYPE& pocket : LBEPocketType)
	{
		pocket.pType = 1;
		pocket.ItemCapacityPerSize.assign(3, 0);
		pocket.ItemCapacityPerSize[0] = 4;
		pocket.ItemCapacityPerSize[1] = 1;
	}
	LBEPocketType[VEHICLE_POCKET_TYPE].ItemCapacityPerSize[2] = 1;
	for (const UINT16 gear : {UINT16(DEFAULT_CPACK), UINT16(DEFAULT_BPACK), UINT16(DEFAULT_VEST), UINT16(DEFAULT_THIGH)})
	{
		Item[gear].usItemClass = IC_LBEGEAR;
		Item[gear].ubClassIndex = 0;
	}
}

void OneAfterTheOther(CoopBookView& view, TacticalActor& ivan, TacticalActor& fox)
{
	Strip(ivan);
	Strip(fox);
	// A part of a stack, the whole of it, and the same order twice.
	Give(ivan.inventory()[SMALLPOCK1POS], Clip, {6, 4, 2});
	Totals before = Count();
	CoopItemPut put = Onto(Held(ivan, SMALLPOCK1POS, 1), ivan, SMALLPOCK2POS);
	CHECK(Works(Do(view, put)) && ivan.inventory()[SMALLPOCK1POS].ubNumberOfObjects == 2 &&
		ivan.inventory()[SMALLPOCK2POS].ubNumberOfObjects == 1 && ivan.inventory()[SMALLPOCK2POS][0]->data.ubShotsLeft == 6 &&
		Count() == before, "one of the stack goes to an empty pocket");
	CHECK(Do(view, put).outcome == CoopBookOutcome::Stale && ivan.inventory()[SMALLPOCK2POS].ubNumberOfObjects == 1 && Count() == before,
		"the same order again finds another picture and does nothing");
	put = Onto(Held(ivan, SMALLPOCK1POS, 2), ivan, SMALLPOCK2POS);
	CHECK(Works(Do(view, put)) && !ivan.inventory()[SMALLPOCK1POS].exists() && ivan.inventory()[SMALLPOCK2POS].ubNumberOfObjects == 3 &&
		Count() == before, "the whole rest goes onto the same thing");
	put = Onto(Held(ivan, SMALLPOCK2POS, 3), ivan, HANDPOS);
	CoopBookAnswer answer = Do(view, put);
	CoopItemNextHeld next = ReadCoopItemHolds(answer.detail);
	CHECK(Works(answer) && ivan.inventory()[HANDPOS].ubNumberOfObjects == 1 && ivan.inventory()[SMALLPOCK2POS].ubNumberOfObjects == 2 &&
		next.holds && !next.other && next.place == SMALLPOCK2POS && next.count == 2 && Count() == before,
		"a hand takes one, and the cursor keeps the two that are left");
	CoopItemPut certain = Onto(Held(ivan, SMALLPOCK2POS, 1), ivan, SMALLPOCK3POS);
	certain.held.object = 1;
	const UINT16 second = ivan.inventory()[SMALLPOCK2POS][1]->data.ubShotsLeft;
	CHECK(Works(Do(view, certain)) && ivan.inventory()[SMALLPOCK3POS][0]->data.ubShotsLeft == second && Count() == before,
		"a certain one of the stack");

	// In exchange, there and back.
	Strip(ivan);
	Give(ivan.inventory()[BIGPOCK1POS], Rag, {80});
	GiveGun(ivan.inventory()[HANDPOS], Pistol, 3);
	before = Count();
	answer = Do(view, Onto(Held(ivan, BIGPOCK1POS, 1), ivan, HANDPOS));
	next = ReadCoopItemHolds(answer.detail);
	CHECK(Works(answer) && ivan.inventory()[HANDPOS].usItem == Rag && ivan.inventory()[BIGPOCK1POS].usItem == Pistol &&
		next.holds && !next.other && next.place == BIGPOCK1POS && next.count == 1 && Count() == before,
		"the two change places, and the cursor holds the other one now");

	// Part of a stack in exchange: the thing goes to a free pocket, or nothing happens.
	Give(ivan.inventory()[SMALLPOCK1POS], Kit, {70, 60});
	before = Count();
	answer = Do(view, Onto(Held(ivan, SMALLPOCK1POS, 1), ivan, HANDPOS));
	next = ReadCoopItemHolds(answer.detail);
	CHECK(Works(answer) && ivan.inventory()[HANDPOS].usItem == Kit && next.holds && ivan.inventory()[next.place].usItem == Rag &&
		ivan.inventory()[SMALLPOCK1POS].ubNumberOfObjects == 1 && Count() == before, "one of two in exchange for the thing in the hand");
	Strip(ivan);
	for (int place = 0; place < NUM_INV_SLOTS; ++place)
		if (place >= GUNSLINGPOCKPOS || place == HANDPOS || place == SECONDHANDPOS) Give(ivan.inventory()[place], Rag, {50});
	Give(ivan.inventory()[SMALLPOCK1POS], Kit, {70, 60});
	before = Count();
	const std::uint32_t hand = MarkAt(ivan, HANDPOS), kits = MarkAt(ivan, SMALLPOCK1POS);
	answer = Do(view, Onto(Held(ivan, SMALLPOCK1POS, 1), ivan, HANDPOS));
	CHECK(answer.outcome == CoopBookOutcome::Refused && !answer.text.empty() && MarkAt(ivan, HANDPOS) == hand &&
		MarkAt(ivan, SMALLPOCK1POS) == kits && Count() == before && !OnGround(), "with every pocket full it is refused in words");
	Give(ivan.inventory()[SMALLPOCK1POS], Kit, {70});
	before = Count();
	CHECK(Works(Do(view, Onto(Held(ivan, SMALLPOCK1POS, 1), ivan, HANDPOS))) && ivan.inventory()[SMALLPOCK1POS].usItem == Rag && Count() == before,
		"the last of them leaves its own pocket for it");

	// Not where it does not go.
	Strip(ivan);
	Give(ivan.inventory()[BIGPOCK1POS], Rag, {80});
	answer = Do(view, Onto(Held(ivan, BIGPOCK1POS, 1), ivan, HELMETPOS));
	CHECK(answer.outcome == CoopBookOutcome::Refused && !answer.text.empty() && ivan.inventory()[BIGPOCK1POS].exists(), "a rag is no helmet");
	Give(ivan.inventory()[BIGPOCK1POS], Helmet, {80});
	CHECK(Works(Do(view, Onto(Held(ivan, BIGPOCK1POS, 1), ivan, HELMETPOS))) && ivan.inventory()[HELMETPOS].usItem == Helmet, "a helmet is");

	// Both hands for a rifle.
	Strip(ivan);
	GiveGun(ivan.inventory()[BIGPOCK1POS], Rifle, 0);
	Give(ivan.inventory()[HANDPOS], Rag, {80});
	Give(ivan.inventory()[SECONDHANDPOS], Kit, {80});
	before = Count();
	CHECK(Works(Do(view, Onto(Held(ivan, BIGPOCK1POS, 1), ivan, HANDPOS))) && ivan.inventory()[HANDPOS].usItem == Rifle &&
		!ivan.inventory()[SECONDHANDPOS].exists() && Count() == before && !OnGround(), "a rifle clears both hands");
	Give(ivan.inventory()[BIGPOCK2POS], Rag, {20});
	CHECK(Do(view, Onto(Held(ivan, BIGPOCK2POS, 1), ivan, SECONDHANDPOS)).outcome == CoopBookOutcome::Refused,
		"and leaves none free");
}

void Ammunition(CoopBookView& view, TacticalActor& ivan)
{
	Strip(ivan);
	GiveGun(ivan.inventory()[HANDPOS], Pistol, 2);
	Give(ivan.inventory()[SMALLPOCK1POS], Clip, {6, 6});
	Totals before = Count();
	CoopBookAnswer answer = Do(view, Onto(Held(ivan, SMALLPOCK1POS, 2), ivan, HANDPOS));
	CoopItemNextHeld next = ReadCoopItemHolds(answer.detail);
	CHECK(Works(answer) && ivan.inventory()[HANDPOS][0]->data.gun.ubGunShotsLeft == PistolRounds && next.holds &&
		next.place == SMALLPOCK1POS && ivan.inventory()[SMALLPOCK1POS].usItem == Clip && Count() == before, "magazines on a gun load it");

	Strip(ivan);
	Give(ivan.inventory()[BIGPOCK1POS], Box, {10});
	Give(ivan.inventory()[SMALLPOCK1POS], Clip, {6, 6, 3});
	before = Count();
	answer = Do(view, Onto(Held(ivan, SMALLPOCK1POS, 3), ivan, BIGPOCK1POS));
	next = ReadCoopItemHolds(answer.detail);
	CHECK(Works(answer) && ivan.inventory()[BIGPOCK1POS].usItem == Box && ivan.inventory()[BIGPOCK1POS][0]->data.ubShotsLeft == BoxRounds &&
		next.holds && next.place == SMALLPOCK1POS && Count() == before, "magazines are poured into a box until it is full");

	Strip(ivan);
	Give(ivan.inventory()[BIGPOCK1POS], Helmet, {40});
	Give(ivan.inventory()[SMALLPOCK1POS], Clip, {6});
	before = Count();
	CHECK(Works(Do(view, Onto(Held(ivan, SMALLPOCK1POS, 1), ivan, BIGPOCK1POS))) && ivan.inventory()[BIGPOCK1POS].usItem == Clip &&
		ivan.inventory()[SMALLPOCK1POS].usItem == Helmet && ivan.inventory()[SMALLPOCK1POS][0]->data.objectStatus == 40 && Count() == before,
		"nothing is poured into a helmet");

	Strip(ivan);
	Give(ivan.inventory()[SMALLPOCK1POS], Clip, {2, 3});
	Give(ivan.inventory()[SMALLPOCK2POS], Clip, {4, 1});
	before = Count();
	CHECK(Works(Do(view, Onto(Held(ivan, SMALLPOCK1POS, 2), ivan, SMALLPOCK2POS, CoopItemPutMode::Join))) && Count() == before &&
		!ivan.inventory()[SMALLPOCK1POS].exists() && ivan.inventory()[SMALLPOCK2POS].ubNumberOfObjects == 2, "Ctrl joins them");
	Give(ivan.inventory()[SMALLPOCK3POS], Clip, {2, 2, 2, 1});
	before = Count();
	CoopItemTidy tidy{GetJa2TacticalEntityId(ivan), SMALLPOCK3POS, MarkAt(ivan, SMALLPOCK3POS)};
	CHECK(Works(Do(view, tidy)) && Count() == before && ivan.inventory()[SMALLPOCK3POS].ubNumberOfObjects == 2, "Ctrl on a stack tidies it");
	CHECK(Do(view, tidy).outcome == CoopBookOutcome::Stale && Count() == before, "once");
}

void BetweenMercs(CoopBookView& view, CoopBookView& other, TacticalActor& ivan, TacticalActor& fox, TacticalActor& guest)
{
	Strip(ivan);
	Strip(fox);
	Strip(guest);
	Give(ivan.inventory()[BIGPOCK1POS], Rag, {80});
	Give(fox.inventory()[BIGPOCK1POS], Helmet, {70});
	Totals before = Count();
	CoopBookAnswer answer = Do(view, Onto(Held(ivan, BIGPOCK1POS, 1), fox, BIGPOCK1POS));
	CoopItemNextHeld next = ReadCoopItemHolds(answer.detail);
	CHECK(Works(answer) && fox.inventory()[BIGPOCK1POS].usItem == Rag && ivan.inventory()[BIGPOCK1POS].usItem == Helmet &&
		next.holds && !next.other && next.place == BIGPOCK1POS && Count() == before, "an exchange with a teammate");
	CHECK(ivan.actionPoints().current() == 100 && fox.actionPoints().current() == 100, "costs nothing while there is time");
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
	CHECK(Works(Do(view, Onto(Held(ivan, BIGPOCK1POS, 1), fox, BIGPOCK1POS))) && ivan.inventory()[BIGPOCK1POS].usItem == Rag && Count() == before &&
		ivan.actionPoints().current() == 98 && fox.actionPoints().current() == 98, "and both of them two points in a fight");
	fox.position().gridNo() = Middle() + 20;
	answer = Do(view, Onto(Held(ivan, BIGPOCK1POS, 1), fox, BIGPOCK2POS));
	CHECK(answer.outcome == CoopBookOutcome::Refused && !answer.text.empty() && Count() == before, "too far away is said");
	fox.position().gridNo() = Middle() + 2;
	fox.actionPoints().current() = 1;
	CHECK(Do(view, Onto(Held(ivan, BIGPOCK1POS, 1), fox, BIGPOCK2POS)).outcome == CoopBookOutcome::Refused && Count() == before,
		"and a teammate without points takes nothing");
	fox.actionPoints().current() = 100;
	RestoreJa2TacticalTurnState(ACTIVE | REALTIME, OUR_TEAM, 0);

	// The other player's merc: stock's pass finds a pocket, and nobody reaches into theirs.
	CHECK(Do(view, Onto(Held(ivan, BIGPOCK1POS, 1), guest, BIGPOCK1POS)).outcome == CoopBookOutcome::Refused && Count() == before,
		"the pockets of the other player's merc are theirs");
	const CoopItemHand pass{Held(ivan, BIGPOCK1POS, 1), GetJa2TacticalEntityId(guest), guest.position().gridNo(), 0};
	CHECK(Works(Do(view, pass)) && !ivan.inventory()[BIGPOCK1POS].exists() && Count() == before && !OnGround(), "but they are handed something");
	CHECK(Do(view, pass).outcome == CoopBookOutcome::Stale && Count() == before, "once");
	CHECK(Do(other, CoopItemHand{Held(fox, BIGPOCK1POS, 1), GetJa2TacticalEntityId(guest), guest.position().gridNo(), 0}).outcome ==
		CoopBookOutcome::Refused && Count() == before, "and the other player hands out nothing of these");
	for (int place = 0; place < NUM_INV_SLOTS; ++place)
		if (place >= GUNSLINGPOCKPOS || place == HANDPOS || place == SECONDHANDPOS) Give(guest.inventory()[place], Rag, {50});
	Give(ivan.inventory()[BIGPOCK1POS], Rag, {33});
	before = Count();
	answer = Do(view, CoopItemHand{Held(ivan, BIGPOCK1POS, 1), GetJa2TacticalEntityId(guest), guest.position().gridNo(), 0});
	CHECK(answer.outcome == CoopBookOutcome::Refused && !answer.text.empty() && ivan.inventory()[BIGPOCK1POS].exists() && Count() == before,
		"with no room there it stays");
	Strip(guest);

	// Down at the feet.
	before = Count();
	CHECK(Works(Do(view, CoopItemHand{Held(ivan, BIGPOCK1POS, 1), {}, ivan.position().gridNo(), 0})) && OnGround() == 1 && Count() == before,
		"laid down where the merc stands");
	ClearGround();
}

void Keys(CoopBookView& view, TacticalActor& ivan)
{
	Strip(ivan);
	GiveGun(ivan.inventory()[HANDPOS], Pistol, 2);
	Give(ivan.inventory()[SECONDHANDPOS], Rag, {80});
	const TacticalEntityId id = GetJa2TacticalEntityId(ivan);
	const Totals before = Count();
	CHECK(Works(Do(view, CoopItemKeyOrder{id, CoopItemKey::Hands, 0})) && ivan.inventory()[HANDPOS].usItem == Rag && Count() == before, "H");
	CHECK(Works(Do(view, CoopItemKeyOrder{id, CoopItemKey::Stow, 0})) && Count() == before && ivan.inventory()[HANDPOS].usItem == Pistol, "Alt+`");
	CHECK(Works(Do(view, CoopItemKeyOrder{id, CoopItemKey::Draw, Rag})) && Count() == before && ivan.inventory()[HANDPOS].usItem == Rag, "Alt+1");
	CHECK(Works(Do(view, CoopItemKeyOrder{id, CoopItemKey::Draw, Rag})) && Count() == before, "again changes nothing");
	CHECK(Works(Do(view, CoopItemKeyOrder{id, CoopItemKey::DropHand, 0})) && OnGround() == 1 && Count() == before, "Q");
	CHECK(Do(view, CoopItemKeyOrder{id, CoopItemKey::DropHand, 0}).outcome == CoopBookOutcome::Refused, "Q with an empty hand");
	ClearGround();
}

void Backpack(CoopBookView& view, TacticalActor& ivan)
{
	Strip(ivan);
	Give(ivan.inventory()[BPACKPOCKPOS], Pack, {90});
	Give(ivan.inventory()[BIGPOCK4POS], Rag, {50});
	const TacticalEntityId id = GetJa2TacticalEntityId(ivan);
	const Totals before = Count();
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
	CHECK(Do(view, Onto(Held(ivan, BIGPOCK4POS, 1), ivan, HANDPOS)).outcome == CoopBookOutcome::Refused && Count() == before,
		"nothing comes out of a closed backpack in a fight");
	CHECK(Works(Do(view, CoopPackOrder{id, CoopPackAct::Zipper, false})) && ivan.inventory().zipperFlag(), "its zipper opens");
	CHECK(Works(Do(view, Onto(Held(ivan, BIGPOCK4POS, 1), ivan, HANDPOS))) && ivan.inventory()[HANDPOS].usItem == Rag, "then it does");
	CHECK(Works(Do(view, Onto(Held(ivan, HANDPOS, 1), ivan, BIGPOCK4POS))) && Count() == before, "and goes back");
	const DedicatedCoopTacticalJa2LiveState live(GetGameContext());
	CHECK(!live.packLetsWalk(id) && ivan.inventory().zipperFlag(), "nobody walks with it open in a fight");
	CHECK(Works(Do(view, CoopPackOrder{id, CoopPackAct::Zipper, false})) && !ivan.inventory().zipperFlag() && live.packLetsWalk(id),
		"and closes");
	RestoreJa2TacticalTurnState(ACTIVE | REALTIME, OUR_TEAM, 0);
	ivan.inventory().zipperFlag() = TRUE;
	CHECK(live.packLetsWalk(id) && !ivan.inventory().zipperFlag(), "after the fight it closes by itself when they walk");
	ivan.actionPoints().current() = 100;
	CoopBookAnswer answer = Do(view, CoopPackOrder{id, CoopPackAct::Zipper, false});
	CHECK(answer.outcome == CoopBookOutcome::Refused && !answer.text.empty(), "out of a fight it needs no zipper, says stock");
	CHECK(Works(Do(view, CoopPackOrder{id, CoopPackAct::Button, false})) && !ivan.inventory()[BPACKPOCKPOS].exists() &&
		ivan.inventory().dropPackFlag() && OnGround() == 1 && Count() == before, "down goes the pack with what is in it");
	CHECK(Works(Do(view, CoopPackOrder{id, CoopPackAct::Button, false})) && ivan.inventory()[BPACKPOCKPOS].usItem == Pack &&
		!OnGround() && Count() == before && ivan.inventory()[BIGPOCK4POS].usItem == Rag, "and up again");
	CHECK(Works(Do(view, CoopItemHand{Held(ivan, BPACKPOCKPOS, 1), {}, ivan.position().gridNo(), 0})) &&
		!ivan.inventory()[BPACKPOCKPOS].exists() && !ivan.inventory()[BIGPOCK4POS].exists() && Count() == before,
		"laid down off the cursor it keeps its contents too");
	ClearGround();
}

// Two players with a merc or two each, who order at random from what they last saw, and
// often twice.
void AtRandom(CoopBookView& one, CoopBookView& two, std::vector<TacticalActor*> mercs, std::uint32_t seed, bool combat)
{
	std::mt19937 random(seed);
	const auto roll = [&](std::uint32_t sides) { return static_cast<int>(random() % sides); };
	for (TacticalActor* merc : mercs) Strip(*merc);
	// Where things lie at first; from there they wander into every pocket there is.
	const std::vector<int> places{HANDPOS, SECONDHANDPOS, BIGPOCK1POS, BIGPOCK2POS, SMALLPOCK1POS, SMALLPOCK2POS, SMALLPOCK3POS, HELMETPOS};
	if (UsingNewInventorySystem()) Give(mercs.front()->inventory()[BPACKPOCKPOS], Pack, {90});
	for (TacticalActor* merc : mercs)
	{
		GiveGun(merc->inventory()[HANDPOS], Pistol, 4);
		GiveGun(merc->inventory()[BIGPOCK1POS], Rifle, 0);
		Give(merc->inventory()[BIGPOCK2POS], Box, {7});
		Give(merc->inventory()[SMALLPOCK1POS], Clip, {6, 3, 5});
		Give(merc->inventory()[SMALLPOCK2POS], Kit, {90, 40});
		Give(merc->inventory()[SMALLPOCK3POS], Tracer, {6, 1});
		Give(merc->inventory()[HELMETPOS], Helmet, {90});
		merc->inventory()[SECONDHANDPOS].initialize();
		Give(merc->inventory()[SECONDHANDPOS], Rag, {60});
	}
	const Totals before = Count();
	struct Seen
	{
		std::map<std::pair<int, int>, std::uint32_t> marks;
		std::map<std::pair<int, int>, int> counts;
	} seen[2];
	const auto look = [&](Seen& picture) {
		for (std::size_t index = 0; index < mercs.size(); ++index)
			for (int place = 0; place < NUM_INV_SLOTS; ++place)
			{
				picture.marks[{static_cast<int>(index), place}] = MarkAt(*mercs[index], place);
				picture.counts[{static_cast<int>(index), place}] = mercs[index]->inventory()[place].ubNumberOfObjects;
			}
	};
	look(seen[0]);
	look(seen[1]);
	int applied = 0, refused = 0, stale = 0;
	bool constant = true;
	for (int step = 0; step < 1500 && constant; ++step)
	{
		const int player = roll(2);
		CoopBookView& view = player ? two : one;
		Seen& picture = seen[player];
		// A player who has not looked for a while orders from an old picture.
		if (roll(2)) look(picture);
		for (TacticalActor* merc : mercs)
			if (merc->actionPoints().current() < 30) merc->actionPoints().current() = 100;
		// Mostly something the player sees in a pocket, now and then an empty one.
		std::vector<std::pair<int, int>> filled;
		for (const auto& [where, count] : picture.counts)
			if (count) filled.push_back(where);
		const bool blind = filled.empty() || !roll(10);
		const std::pair<int, int> start = blind ?
			std::pair<int, int>{roll(static_cast<std::uint32_t>(mercs.size())), roll(NUM_INV_SLOTS)} :
			filled[static_cast<std::size_t>(roll(static_cast<std::uint32_t>(filled.size())))];
		const int from = start.first, source = start.second;
		const int to = roll(3) ? from : roll(static_cast<std::uint32_t>(mercs.size()));
		const int target = roll(3) ? places[static_cast<std::size_t>(roll(static_cast<std::uint32_t>(places.size())))] : roll(NUM_INV_SLOTS);
		const int there = picture.counts[{from, source}];
		CoopHeldItem held{GetJa2TacticalEntityId(*mercs[static_cast<std::size_t>(from)]), static_cast<std::uint8_t>(source),
			picture.marks[{from, source}], static_cast<std::uint8_t>(there ? 1 + roll(static_cast<std::uint32_t>(there)) : 1), AnyCoopItemOfStack};
		if (held.count == 1 && there && !roll(3)) held.object = static_cast<std::uint8_t>(roll(static_cast<std::uint32_t>(there)));
		const TacticalActor& taker = *mercs[static_cast<std::size_t>(to)];
		const int times = roll(4) ? 1 : 2;
		CoopBookAnswer answer;
		const int what = roll(20);
		for (int time = 0; time < times; ++time)
		{
			if (what < 12)
				answer = Do(view, CoopItemPut{held, GetJa2TacticalEntityId(taker), static_cast<std::uint8_t>(target), picture.marks[{to, target}],
					static_cast<CoopItemPutMode>(what < 8 ? 0 : what < 11 ? 1 : 3)});
			else if (what < 15) answer = Do(view, CoopItemTidy{held.merc, held.place, held.mark});
			else if (what < 18) answer = Do(view, CoopItemHand{held, GetJa2TacticalEntityId(taker), taker.position().gridNo(), 0});
			else if (what == 18) answer = Do(view, CoopItemKeyOrder{held.merc, roll(2) ? CoopItemKey::Hands : CoopItemKey::Stow, 0});
			else answer = Do(view, CoopPackOrder{held.merc, roll(2) ? CoopPackAct::Zipper : CoopPackAct::Button, false});
			++(answer.outcome == CoopBookOutcome::Applied ? applied : answer.outcome == CoopBookOutcome::Stale ? stale : refused);
			if (Count() != before)
			{
				constant = false;
				std::printf("step %d: what %d, from %d:%d to %d:%d, count %d, answer %d\n", step, what, from, source, to, target,
					held.count, static_cast<int>(answer.outcome));
				Totals now = Count();
				for (const auto& [what, sum] : before) std::printf("  %u: %llu, then %llu\n", what, static_cast<unsigned long long>(sum),
					static_cast<unsigned long long>(now[what]));
				break;
			}
		}
		// The gesture of passing leaves them turning; here they stand still again.
		for (TacticalActor* merc : mercs)
		{
			merc->animationActivity().turningUntilDone() = FALSE;
			merc->animationIntent().clearPendingAnimations();
			merc->animationPlayback().state() = CROUCHING;
			merc->pathing().desiredDirection() = merc->position().direction();
			merc->status().flags() &= ~SOLDIER_ENGAGEDINACTION;
		}
	}
	CHECK(constant, "no order makes or loses anything");
	CHECK(applied > 150 && stale > 20 && refused > 50, "and all kinds of answers came");
	std::printf("at random%s: %d done, %d too late, %d refused\n", combat ? " in a fight" : "", applied, stale, refused);
	ClearGround();
}
}

int main()
{
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	CHECK(InstallGameSimulationRandom(20261226) == GameSimulationRandomInstallError::None, "the fixture has its random numbers");
	GameContext& game = GetGameContext();
	if (!game.beginInitialization() || !game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) || !game.markRunning())
	{
		std::puts("FAIL the runtime starts");
		return 1;
	}
	GetJa2SoldierRepository().initializeSlots();
	ResetJa2TacticalActorRosters();
	ResetJa2TacticalInterruptForNewWorld();
	ResetJa2TacticalWorldItemDirectory();
	CHECK(AllocateWorldTileMap(static_cast<std::uint32_t>(WORLD_MAX)), "the map exists");
	InitRenderParams(0);
	NotifyJa2TacticalWorldLoaded(1);
	RestoreJa2TacticalTurnState(ACTIVE | REALTIME, OUR_TEAM, 0);
	gbPlayerNum = OUR_TEAM;
	is_networked = is_client = is_server = false;
	gGameOptions.ubInventorySystem = INVENTORY_NEW;
	gGameOptions.fNewTraitSystem = FALSE;
	APBPConstants[AP_PICKUP_ITEM] = 4;
	APBPConstants[AP_BACK_PACK] = 5;
	APBPConstants[AP_OPEN_ZIPPER] = APBPConstants[AP_CLOSE_ZIPPER] = 4;
	APBPConstants[AP_TOSS_ITEM] = 8;
	for (int tile = -4; tile <= 4; ++tile)
		for (int row = -4; row <= 4; ++row) GetMapElement(Middle() + tile + row * WORLD_COLS).ubTerrainID = FLAT_GROUND;
	for (int team = 0; team < MAXTEAMS; ++team)
	{
		gTacticalStatus.Team[team].bFirstID = SoldierID{1};
		gTacticalStatus.Team[team].bLastID = SoldierID{0};
	}
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0};
	gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{3};
	MakeItems();
	gNumTilesPerType[GUNS] = 1;
	gTileTypeStartIndex[GUNS] = 0;
	gTileDatabase[0].fType = GUNS;
	giNumberOfTiles = 1;
	giNumberOfTileTypes = NUMBEROFTILETYPES;
	ETRLEObject frames[8]{};
	SGPVObject video{};
	video.usNumberOfObjects = 8;
	video.pETRLEObject = frames;
	const auto surface = gAnimSurfaceDatabase[0];
	gAnimSurfaceDatabase[0].hVideoObject = &video;
	gAnimSurfaceDatabase[0].uiNumDirections = 8;
	gAnimSurfaceDatabase[0].uiNumFramesPerDir = 1;
	gAnimSurfaceDatabase[0].bStructDataType = NO_STRUCT;
	gAnimSurfaceDatabase[0].bProfile = -1;

	TacticalActor& ivan = Person(0, Middle());
	TacticalActor& fox = Person(1, Middle() + 2);
	TacticalActor& guest = Person(2, Middle() + 2 * WORLD_COLS);
	CoopBookView one, two;
	one.tactical = two.tactical = true;
	one.worldGeneration = two.worldGeneration = 1;
	one.mercs = {GetJa2TacticalEntityId(ivan), GetJa2TacticalEntityId(fox)};
	two.mercs = {GetJa2TacticalEntityId(guest)};

	std::puts("one after the other");
	OneAfterTheOther(one, ivan, fox);
	std::puts("ammunition");
	Ammunition(one, ivan);
	std::puts("between mercs");
	BetweenMercs(one, two, ivan, fox, guest);
	std::puts("keys");
	Keys(one, ivan);
	std::puts("backpack");
	Backpack(one, ivan);
	std::puts("at random");
	AtRandom(one, two, {&ivan, &fox, &guest}, 7, false);
	AtRandom(one, two, {&ivan, &fox, &guest}, 11, false);
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
	AtRandom(one, two, {&ivan, &fox, &guest}, 13, true);
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, ENEMY_TEAM, 0);
	Give(ivan.inventory()[BIGPOCK1POS], Rag, {80});
	CHECK(Do(one, Onto(Held(ivan, BIGPOCK1POS, 1), ivan, BIGPOCK3POS)).outcome == CoopBookOutcome::NotNow, "not in the enemy's turn");
	RestoreJa2TacticalTurnState(ACTIVE | REALTIME, OUR_TEAM, 0);
	gGameOptions.ubInventorySystem = INVENTORY_OLD;
	AtRandom(one, two, {&ivan, &fox, &guest}, 17, false);

	for (TacticalActor* merc : {&ivan, &fox, &guest})
	{
		Strip(*merc);
		merc->palette().reset();
		merc->animationCache().reset();
	}
	ClearGround();
	gAnimSurfaceDatabase[0] = surface;
	ReleaseWorldTileMap();
	if (failures) return 1;
	std::puts("coop item gestures: all good");
	return 0;
}
