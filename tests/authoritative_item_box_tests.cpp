// What a player does in stock's item description box and on the key ring, done by the
// server: the real command queue, stock's own functions, and nothing lost or doubled.
// Every order is sent a second time, as after a lost answer, and must do nothing more.
#include "Animation Cache.h"
#include "Animation Control.h"
#include "Animation Data.h"
#include "Explosion Control.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "Interface Items.h"
#include "ItemBoxActions.h"
#include "Items.h"
#include "Keys.h"
#include "Overhead.h"
#include "Points.h"
#include "random.h"
#include "renderworld.h"
#include "Simulation Commands.h"
#include "Soldier Profile Constants.h"
#include "SoldierRepository.h"
#include "Squads.h"
#include "TacticalActor.h"
#include "TacticalActorPendingActionTypes.h"
#include "TacticalEntityHost.h"
#include "TacticalInterruptHost.h"
#include "TacticalWorldAdapter.h"
#include "TacticalWorldItemHost.h"
#include "UI Cursors.h"
#include "Weapons.h"
#include "World Items.h"
#include "World Tile Map.h"
#include "connect.h"
#include "worlddef.h"

#include <Engine/Core/SimulationRandom.h>
#include <cstdio>
#include <cstdlib>
#include <iterator>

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

// Stock's messages, which are no reason to read Text.h: they need fonts, and a text that
// is too long is not shown.
extern CHAR16 Message[][255];
extern STR16 gzTransformationMessage[];
constexpr std::size_t PlayerReloadsLine = 12; // STR_PLAYER_RELOADS

namespace
{
using Act = ItemBoxAct;
using Answer = DedicatedCoopItemAnswer;
using Status = SimulationCommandDispatchStatus;

int failures = 0;
#define CHECK(condition, message) do { if (!(condition)) { \
	std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, message); ++failures; } } while (false)

constexpr std::uint8_t First = BIGPOCK1POS, Second = BIGPOCK2POS;
CHAR16 TooLong[] = L"%600ls";

TacticalActor* Merc = nullptr;
TacticalEntityId MercId;
std::uint64_t Frame = 0;
AuthoritativeItemBoxCommand Command;

OBJECTTYPE& At(std::size_t slot) { return Merc->inventory()[slot]; }
INT16 Points() { return Merc->actionPoints().current(); }

OBJECTTYPE& Put(std::size_t slot, UINT16 item, UINT8 count = 1, INT16 condition = 80)
{
	OBJECTTYPE& object = At(slot);
	object.initialize();
	object.usItem = item;
	object.ubNumberOfObjects = count;
	object.objectStack.resize(count);
	for (StackedObjectData& one : object.objectStack) one.data.objectStatus = condition;
	return object;
}

void Empty()
{
	for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot) At(slot).initialize();
	Merc->actionPoints().current() = 100;
	Merc->vitals().breath() = Merc->vitals().maximumBreath() = 100;
}

// How many of an item there are, on the merc and on everything they carry, and the rounds.
unsigned Count(UINT16 item)
{
	unsigned found = 0;
	for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot)
	{
		const OBJECTTYPE& object = At(slot);
		if (!object.exists()) continue;
		if (object.usItem == item) found += object.ubNumberOfObjects;
		for (const StackedObjectData& one : object.objectStack)
			for (const OBJECTTYPE& attachment : one.attachments)
				if (attachment.exists() && attachment.usItem == item) found += attachment.ubNumberOfObjects;
	}
	return found;
}
unsigned Rounds()
{
	unsigned found = 0;
	for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot)
	{
		const OBJECTTYPE& object = At(slot);
		if (!object.exists()) continue;
		for (const StackedObjectData& one : object.objectStack)
			if (Item[object.usItem].usItemClass == IC_AMMO) found += one.data.ubShotsLeft;
			else if (Item[object.usItem].usItemClass == IC_GUN) found += one.data.gun.ubGunShotsLeft;
	}
	return found;
}
OBJECTTYPE* On(std::size_t slot, std::size_t place)
{
	attachmentList& places = At(slot)[0]->attachments;
	return place < places.size() ? &*std::next(places.begin(), static_cast<std::ptrdiff_t>(place)) : nullptr;
}
bool Fitted(std::size_t slot, std::size_t place, UINT16 item, INT16 condition)
{
	OBJECTTYPE* const there = On(slot, place);
	return there && there->exists() && there->usItem == item && (*there)[0]->data.objectStatus == condition;
}

ItemBoxOrder Order(Act act, std::uint8_t slot, UINT16 item)
{
	ItemBoxOrder order;
	order.act = act;
	order.slot = slot;
	order.item = item;
	return order;
}
Answer Plan(const ItemBoxOrder& order) { return PrepareAuthoritativeItemBoxCommand(MercId, order, Command); }
Status Send()
{
	BeginSimulationCommandFrameBudget(++Frame, 1);
	return TryDispatchSimulationCommandNow(SimulationCommand{Command}).status;
}
// The order is done, once: the same one again changes nothing.
bool Done(const ItemBoxOrder& order)
{
	const Answer answer = Plan(order);
	const Status status = answer == Answer::Ready ? Send() : Status::Discarded;
	const std::uint64_t after = CaptureItemBoxCarriedState(*Merc);
	const INT16 points = Points();
	const bool once = answer != Answer::Ready ||
		(Send() == Status::Discarded && CaptureItemBoxCarriedState(*Merc) == after && Points() == points);
	const bool done = answer == Answer::Ready && status == Status::Applied && once && IsJa2TacticalWorldIntegrityValid();
	if (!done) std::printf("     act %u: answer %u, status %u, once %d\n", static_cast<unsigned>(order.act),
		static_cast<unsigned>(answer), static_cast<unsigned>(status), once ? 1 : 0);
	return done;
}

void MakeItems()
{
	gMAXITEMS_READ = DEFAULT_BPACK + 1;
	APBPConstants[AP_PICKUP_ITEM] = 4;
	APBPConstants[AP_RELOAD_GUN] = 5;
	APBPConstants[AP_GRENADE_MODE] = 2;
	APBPConstants[AP_INVENTORY_ARM] = 3;
	APBPConstants[AP_GET_WOUNDED_DIVISOR] = 4;
	APBPConstants[AP_MAXIMUM] = 100;
	APBPConstants[BP_RATIO_RED_PTS_TO_NORMAL] = 100;
	// A size nothing here has: stock calls items of it illegal in the new inventory.
	gGameExternalOptions.guiOIVSizeNumber = 99;
	struct Kind { UINT16 item; UINT32 itemClass; UINT8 perPocket; };
	for (const Kind& kind : {Kind{SW38, IC_GUN, 1}, {CLIP38_6, IC_AMMO, 4}, {CLIP9_30, IC_AMMO, 1}, {SILENCER, IC_MISC, 4},
		{BIPOD, IC_MISC, 4}, {LASERSCOPE, IC_MISC, 4}, {DETONATOR, IC_MISC, 4}, {TNT, IC_BOMB, 1}, {HAND_GRENADE, IC_GRENADE, 4}, {TOOLKIT, IC_KIT, 1},
		{LOCKSMITHKIT, IC_KIT, 1}, {FIRSTAIDKIT, IC_MEDKIT, 4}, {COMBAT_KNIFE, IC_BLADE, 1}, {KEY_1, IC_KEY, 4}})
	{
		Item[kind.item].usItemClass = kind.itemClass;
		Item[kind.item].ubPerPocket = kind.perPocket;
		Item[kind.item].ubCoolness = 1;
	}
	Item[SW38].ubClassIndex = SW38;
	Weapon[SW38].ubCalibre = 1;
	Weapon[SW38].ubMagSize = 6;
	Weapon[SW38].swapClips = 1;
	Weapon[SW38].APsToReload = 5;
	Weapon[SW38].ubShotsPer4Turns = 10;
	Item[CLIP38_6].ubClassIndex = 1;
	Magazine[1].ubCalibre = 1;
	Magazine[1].ubMagSize = 6;
	Magazine[1].ubMagType = 0;
	// A crate of the same rounds.
	Item[CLIP9_30].ubClassIndex = 2;
	Magazine[2].ubCalibre = 1;
	Magazine[2].ubMagSize = 200;
	Magazine[2].ubMagType = AMMO_CRATE;

	for (const UINT16 attachment : {SILENCER, BIPOD, LASERSCOPE, DETONATOR})
	{
		Item[attachment].usItemFlag |= ITEM_attachment;
		Item[attachment].ubAttachToPointAPCost = 6;
	}
	Item[SW38].ulAvailableAttachmentPoint = 3;
	Item[TNT].ulAvailableAttachmentPoint = 4;
	Item[SILENCER].ulAttachmentPoint = Item[BIPOD].ulAttachmentPoint = 1;
	Item[LASERSCOPE].ulAttachmentPoint = 2;
	Item[DETONATOR].ulAttachmentPoint = 4;
	Item[DETONATOR].attachmentclass = AC_DETONATOR;
	Item[SILENCER].nasAttachmentClass = Item[BIPOD].nasAttachmentClass = 2;
	Item[LASERSCOPE].nasAttachmentClass = 4;
	Item[DETONATOR].nasAttachmentClass = 8;
	Item[SW38].nasLayoutClass = 1;
	for (UINT16 slot = 1; slot <= 2; ++slot)
	{
		AttachmentSlots[slot].uiSlotIndex = slot;
		AttachmentSlots[slot].nasAttachmentClass = UINT64{1} << slot;
		AttachmentSlots[slot].nasLayoutClass = 1;
	}
	Transform[0].usItem = TOOLKIT;
	Transform[0].usResult[0] = LOCKSMITHKIT;
	Transform[0].usAPCost = 3;
	Transform[1].usItem = 0xffff;
	// A bandage on a knife makes picks, as good as any.
	Merge[0][0] = FIRSTAIDKIT;
	Merge[0][1] = COMBAT_KNIFE;
	Merge[0][2] = LOCKSMITHKIT;
	Merge[0][3] = NOTHING;
	Merge[0][4] = USE_ITEM;
	Merge[0][5] = 8;
	Merge[1][0] = 0;
	Item[HAND_GRENADE].ubCursor = TOSSCURS;
	Explosive[Item[HAND_GRENADE].ubClassIndex].ubType = EXPLOSV_NORMAL;
	KeyTable[4].usItem = KEY_1;
	LockTable[3].usKeyItem = 4;
	LockTable[7].usKeyItem = 4;
	for (CHAR16& letter : Message[PlayerReloadsLine]) letter = 0;
	for (std::size_t at = 0; at < std::size(TooLong); ++at) Message[PlayerReloadsLine][at] = TooLong[at];
	gzTransformationMessage[9] = gzTransformationMessage[10] = TooLong;
}

void Attachments()
{
	std::puts("an attachment on and off");
	Empty();
	Put(First, SW38);
	OBJECTTYPE& stack = Put(Second, SILENCER, 3, 70);
	stack[1]->data.objectStatus = 71;
	ItemBoxOrder on = Order(Act::Attach, First, SW38);
	on.place = 0;
	on.heldSlot = Second;
	on.heldObject = 1;
	ItemBoxOrder other = on;
	other.there = LASERSCOPE;
	CHECK(Plan(other) == Answer::NotNow, "not where something else was than the player saw");
	other = on;
	other.item = COMBAT_KNIFE;
	CHECK(Plan(other) == Answer::NotNow, "nor onto another item");
	other = on;
	other.heldObject = 3;
	CHECK(Plan(other) == Answer::NotNow, "nor one the stack does not have");
	Item[SILENCER].inseparable = 1;
	CHECK(Plan(on) == Answer::NotNow, "one that never comes off again only for a player who said yes");
	other = on;
	other.choice = 1;
	CHECK(Plan(other) == Answer::Ready, "and then it goes on");
	Item[SILENCER].inseparable = 0;
	Merc->actionPoints().current() = 5;
	CHECK(Plan(on) == Answer::TooFewPoints, "stock's points for it");
	Merc->actionPoints().current() = 100;
	CHECK(Plan(on) == Answer::Ready, "ready");
	stack[0]->data.objectStatus = 69;
	CHECK(Send() == Status::Discarded && Count(SILENCER) == 3 && !On(First, 0), "not once one of the things is another one");
	CHECK(Done(on) && Fitted(First, 0, SILENCER, 71) && At(Second).ubNumberOfObjects == 2 && Count(SILENCER) == 3 && Points() == 94,
		"the one the player held is on the gun, the others are in their pocket, for stock's points");

	ItemBoxOrder off = Order(Act::Detach, First, SW38);
	off.place = 0;
	off.there = LASERSCOPE;
	CHECK(Plan(off) == Answer::NotNow, "another attachment than the player saw does not come off");
	off.there = SILENCER;
	Item[SILENCER].inseparable = 1;
	CHECK(Plan(off) == Answer::NotNow, "nor one that never does");
	Item[SILENCER].inseparable = 0;
	CHECK(Done(off) && (!On(First, 0) || !On(First, 0)->exists()) && Count(SILENCER) == 3 && Points() == 88 && !gpItemPointer,
		"off it comes, into a free place and on nobody's cursor");

	// The whole stack may hang on the cursor: one of it goes on.
	on.heldObject = AnyItemBoxObject;
	CHECK(Done(on) && Count(SILENCER) == 3 && On(First, 0) && On(First, 0)->ubNumberOfObjects == 1, "one of a held stack");
	CHECK(On(First, 0)->exists() && At(Second).usItem == SILENCER && At(Second).ubNumberOfObjects == 1, "and the other one where it was");
	on.there = SILENCER;
	CHECK(Plan(on) == Answer::DoesNotFit, "stock puts no second one of the same on a gun");
	// Four are the most the old system has.
	OBJECTTYPE& gun = Put(First, SW38);
	CHECK(ItemBoxPlaceTakes(gun, 0, SILENCER, 0, FALSE) && !ItemBoxPlaceTakes(gun, 1, SILENCER, 0, FALSE) &&
		!ItemBoxPlaceTakes(gun, 0, HAND_GRENADE, 0, FALSE), "an empty gun takes a silencer and no grenade");
	Launchable[0][0] = HAND_GRENADE;
	Launchable[0][1] = SW38;
	CHECK(ItemBoxPlaceTakes(gun, 0, HAND_GRENADE, 0, FALSE), "but one that fires them does");
	Launchable[0][0] = Launchable[0][1] = 0;
	gun[0]->attachments.resize(4);
	for (OBJECTTYPE& filler : gun[0]->attachments)
	{
		filler.usItem = TOOLKIT;
		filler.ubNumberOfObjects = 1;
	}
	on.there = TOOLKIT;
	CHECK(!ItemBoxPlaceTakes(gun, 0, SILENCER, 0, FALSE) && Plan(on) == Answer::DoesNotFit, "and a full one takes nothing");
	Empty();
	Put(First, SW38);
	Put(Second, FIRSTAIDKIT);
	on = Order(Act::Attach, First, SW38);
	on.place = 0;
	on.heldSlot = Second;
	CHECK(Plan(on) == Answer::DoesNotFit, "bandages are no attachment");
}

void Ammunition()
{
	std::puts("the ammunition button");
	Empty();
	OBJECTTYPE& gun = Put(First, SW38);
	gun[0]->data.gun.ubGunShotsLeft = 4;
	gun[0]->data.gun.usGunAmmoItem = CLIP38_6;
	ItemBoxOrder order = Order(Act::Ammunition, First, SW38);
	order.there = 3;
	CHECK(Plan(order) == Answer::NotNow, "not with other rounds than the player saw");
	order.there = 4;
	CHECK(Done(order) && gun[0]->data.gun.ubGunShotsLeft == 0 && Count(CLIP38_6) == 1 && Rounds() == 4, "the magazine comes out");
	order.there = 0;
	CHECK(Plan(order) == Answer::NotNow, "an empty gun has none");
	OBJECTTYPE& clips = Put(Second, CLIP38_6, 2, 6);
	clips[1]->data.ubShotsLeft = 5;
	order.heldSlot = Second;
	order.heldObject = 1;
	const unsigned rounds = Rounds();
	CHECK(Done(order) && gun[0]->data.gun.ubGunShotsLeft == 5 && At(Second).ubNumberOfObjects == 1 &&
		At(Second)[0]->data.ubShotsLeft == 6 && Rounds() == rounds, "the held one of a stack goes in");
	order.there = 5;
	order.heldObject = AnyItemBoxObject;
	CHECK(Done(order) && gun[0]->data.gun.ubGunShotsLeft == 6 && At(Second).usItem == CLIP38_6 && At(Second).ubNumberOfObjects == 1 &&
		At(Second)[0]->data.ubShotsLeft == 5 && Rounds() == rounds, "a full one goes in, and the old one takes its place");
	Put(Second, CLIP9_30, 1, 20);
	order.there = 6;
	CHECK(Plan(order) == Answer::DoesNotFit, "a crate goes into no gun");
}

void Merging()
{
	std::puts("two things become one");
	Empty();
	Put(HANDPOS, CLIP38_6, 1, 3);
	Put(Second, CLIP38_6, 1, 2);
	ItemBoxOrder order = Order(Act::Merge, HANDPOS, CLIP38_6);
	order.heldSlot = Second;
	CHECK(Done(order) && At(HANDPOS)[0]->data.ubShotsLeft == 5 && !At(Second).exists() && Rounds() == 5, "two magazines");
	Put(Second, CLIP38_6, 1, 4);
	CHECK(Done(order) && At(HANDPOS)[0]->data.ubShotsLeft == 6 && At(Second)[0]->data.ubShotsLeft == 3 && Rounds() == 9,
		"what does not fit in stays where it was");
	Put(HANDPOS, COMBAT_KNIFE);
	Put(Second, FIRSTAIDKIT, 2);
	order.item = COMBAT_KNIFE;
	Merc->actionPoints().current() = 7;
	CHECK(Plan(order) == Answer::TooFewPoints, "one point short");
	Merc->actionPoints().current() = 20;
	CHECK(Done(order) && At(HANDPOS).usItem == LOCKSMITHKIT && Count(COMBAT_KNIFE) == 0 && Points() == 12, "a merge takes its points once");
	Put(HANDPOS, TOOLKIT);
	order.item = TOOLKIT;
	CHECK(Plan(order) == Answer::DoesNotFit, "things stock does not merge");

	// A pack that has things in it: a merge would take them along.
	Item[DEFAULT_BPACK].usItemClass = IC_LBEGEAR;
	const UINT16 packs[] = {DEFAULT_BPACK, TOOLKIT, LOCKSMITHKIT, NOTHING, USE_ITEM, 0};
	for (std::size_t at = 0; at < std::size(packs); ++at) Merge[1][at] = packs[at];
	Merge[2][0] = 0;
	OBJECTTYPE& pack = Put(Second, DEFAULT_BPACK);
	CHECK(Plan(order) == Answer::Ready, "an empty pack is a thing like any other");
	pack[0]->data.lbe.bLBE = -1;
	CHECK(Plan(order) == Answer::DoesNotFit, "a filled one becomes nothing else");
	Merge[1][0] = 0;
	Item[DEFAULT_BPACK].usItemClass = 0;
	Put(Second, FIRSTAIDKIT);
}

void Changes()
{
	std::puts("transformations, crates and grenades");
	Empty();
	Put(First, TOOLKIT, 1, 66);
	ItemBoxOrder order = Order(Act::Transform, First, TOOLKIT);
	order.there = COMBAT_KNIFE;
	CHECK(Plan(order) == Answer::NotNow, "not into something else than the menu said");
	order.there = LOCKSMITHKIT;
	order.choice = 1;
	CHECK(Plan(order) == Answer::NotNow, "nor by a line the menu does not have");
	order.choice = 0;
	CHECK(Done(order) && At(First).usItem == LOCKSMITHKIT && At(First)[0]->data.objectStatus == 66 && Points() == 97, "a transformation");

	Empty();
	Put(First, CLIP9_30, 1, 20);
	order = Order(Act::SplitCrate, First, CLIP9_30);
	CHECK(Plan(order) == Answer::NotInBattle, "a crate takes too long in a battle");
	RestoreJa2TacticalTurnState(ACTIVE | REALTIME, OUR_TEAM, 0);
	CHECK(Done(order) && Count(CLIP9_30) == 0 && Rounds() == 20 && Count(CLIP38_6) == 4, "after it the rounds are in magazines");
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);

	Empty();
	Put(First, HAND_GRENADE);
	order = Order(Act::GrenadeMode, First, HAND_GRENADE);
	CHECK(Plan(order) == Answer::NotNow, "it goes off on impact already");
	order.choice = 1;
	CHECK(Done(order) && (At(First)[0]->data.sObjectFlag & DELAYED_GRENADE_EXPLOSION) != 0 && Points() == 98, "now it waits");
	CHECK(Plan(order) == Answer::NotNow, "which the same click does not undo");
	order.choice = 0;
	CHECK(Done(order) && (At(First)[0]->data.sObjectFlag & DELAYED_GRENADE_EXPLOSION) == 0, "but the other one does");
}

void Bombs()
{
	std::puts("a bomb armed and disarmed");
	Empty();
	OBJECTTYPE& charge = Put(First, TNT);
	ItemBoxOrder order = Order(Act::Arm, First, TNT);
	order.choice = 2;
	CHECK(Plan(order) == Answer::NotNow, "without a detonator there is nothing to arm");
	charge[0]->attachments.resize(1);
	OBJECTTYPE& timer = charge[0]->attachments.front();
	timer.initialize();
	timer.usItem = DETONATOR;
	timer.ubNumberOfObjects = 1;
	timer.objectStack.resize(1);
	timer[0]->data.objectStatus = 90;
	order.choice = 5;
	CHECK(Plan(order) == Answer::NotNow, "stock shows four buttons for it");
	order.choice = 2;
	CHECK(Done(order) && charge[0]->data.misc.bDetonatorType == BOMB_TIMED && charge[0]->data.misc.bDelay > 0 &&
		charge[0]->data.misc.ubBombOwner == Merc->identity().id() + 2, "it ticks in the merc's pocket");
	CHECK(Plan(order) == Answer::NotNow, "and is not armed again");
	order = Order(Act::Disarm, First, TNT);
	CHECK(Done(order) && charge.exists() && charge[0]->data.misc.bDetonatorType == 0 && Count(DETONATOR) == 1, "until somebody stops it");
	CHECK(Plan(order) == Answer::NotNow, "once");
}

void KeyRing()
{
	std::puts("the key ring");
	Empty();
	auto& ring = Merc->keyRing();
	ItemBoxOrder order = Order(Act::KeysOff, NoItemBoxSlot, 4);
	order.place = 0;
	order.choice = 1;
	CHECK(Plan(order) == Answer::NotNow, "without a ring there are no keys");
	ring.activate();
	ring[0].ubKeyID = 3;
	ring[0].ubNumber = 3;
	const auto keys = [&] { return Count(KEY_1) + ring[0].ubNumber + ring[1].ubNumber; };
	const auto pocket = [&] {
		for (std::size_t slot = 0; slot < NUM_INV_SLOTS; ++slot)
			if (At(slot).exists() && At(slot).usItem == KEY_1) return static_cast<std::uint8_t>(slot);
		return NoItemBoxSlot;
	};
	order.item = 9;
	CHECK(Plan(order) == Answer::NotNow, "another key than the player saw");
	order.item = 4;
	CHECK(Done(order) && ring[0].ubNumber == 2 && Count(KEY_1) == 1 && keys() == 3, "one key comes off");
	ItemBoxOrder on = Order(Act::KeysOn, NoItemBoxSlot, 4);
	on.place = 1;
	on.heldSlot = pocket();
	CHECK(on.heldSlot != NoItemBoxSlot && At(on.heldSlot)[0]->data.key.ubKeyID == 3, "it is still the same key");
	CHECK(Done(on) && ring[1].ubNumber == 1 && ring[1].ubKeyID == 3 && Count(KEY_1) == 0 && keys() == 3, "and goes onto an empty place");
	order.choice = 2;
	CHECK(Done(order) && ring[0].ubNumber == 0 && Count(KEY_1) == 2 && keys() == 3, "all of a place come off together");
	// Another key: the two change places.
	At(pocket())[0]->data.key.ubKeyID = 7;
	const std::uint8_t held = pocket();
	At(held).objectStack.resize(1);
	At(held).ubNumberOfObjects = 1;
	on.heldSlot = held;
	on.item = 8;
	CHECK(Plan(on) == Answer::NotNow, "not where the player saw nothing");
	on.there = 4;
	CHECK(Done(on) && ring[1].ubKeyID == 7 && ring[1].ubNumber == 1 && Count(KEY_1) == 1 && At(pocket())[0]->data.key.ubKeyID == 3,
		"an exchange on the ring");
	ring[1].ubNumber = 0;
}

void ChosenPlaces()
{
	std::puts("the places of the new attachment system");
	gGameOptions.ubInventorySystem = INVENTORY_NEW;
	gGameOptions.ubAttachmentSystem = ATTACHMENT_NEW;
	// Pockets that take four of anything, with gear and without.
	gGameExternalOptions.guiMaxItemSize = 1;
	LoadBearingEquipment.resize(1);
	LoadBearingEquipment[0].lbePocketIndex.assign(12, 1);
	LBEPocketType.resize(VEHICLE_POCKET_TYPE + 1);
	for (auto& pocket : LBEPocketType) pocket.ItemCapacityPerSize.assign(2, 4);
	Empty();
	Put(HANDPOS, SW38);
	Put(SECONDHANDPOS, SILENCER, 1, 61);
	ItemBoxOrder on = Order(Act::Attach, HANDPOS, SW38);
	on.heldSlot = SECONDHANDPOS;
	on.place = 1;
	CHECK(Plan(on) == Answer::DoesNotFit, "a silencer does not go where a laser goes");
	on.place = 0;
	CHECK(Done(on) && Fitted(HANDPOS, 0, SILENCER, 61) && On(HANDPOS, 1) && !On(HANDPOS, 1)->exists() && !At(SECONDHANDPOS).exists() &&
		Count(SILENCER) == 1, "it goes to its own");
	Put(SECONDHANDPOS, LASERSCOPE, 1, 62);
	on.place = 1;
	CHECK(Done(on) && Fitted(HANDPOS, 0, SILENCER, 61) && Fitted(HANDPOS, 1, LASERSCOPE, 62), "and the laser beside it");
	Put(SECONDHANDPOS, SILENCER, 1, 63);
	on.place = 0;
	CHECK(Plan(on) == Answer::NotNow, "a place in use is no empty place");
	on.there = SILENCER;
	CHECK(Plan(on) == Answer::DoesNotFit, "stock puts no second one of the same on a gun");
	Put(SECONDHANDPOS, BIPOD, 1, 63);
	CHECK(Done(on) && Fitted(HANDPOS, 0, BIPOD, 63) && Count(BIPOD) == 1 && Count(SILENCER) == 1 &&
		At(SECONDHANDPOS).usItem == SILENCER && At(SECONDHANDPOS)[0]->data.objectStatus == 61,
		"an exchange: the old one is where the new one was");
	At(SECONDHANDPOS).initialize();
	ItemBoxOrder off = Order(Act::Detach, HANDPOS, SW38);
	off.place = 0;
	off.there = BIPOD;
	CHECK(Done(off) && On(HANDPOS, 0) && !On(HANDPOS, 0)->exists() && Fitted(HANDPOS, 1, LASERSCOPE, 62) && Count(BIPOD) == 1,
		"one comes off, and the other stays in its place");

	// An exchange with a stack on the cursor: the old one does not push the rest away.
	Empty();
	Put(HANDPOS, SW38);
	Put(SECONDHANDPOS, SILENCER, 1, 61);
	on.there = 0;
	CHECK(Done(on) && Fitted(HANDPOS, 0, SILENCER, 61), "a silencer");
	Put(SECONDHANDPOS, BIPOD, 3, 64);
	on.there = SILENCER;
	CHECK(Done(on) && Fitted(HANDPOS, 0, BIPOD, 64) && At(SECONDHANDPOS).usItem == BIPOD && At(SECONDHANDPOS).ubNumberOfObjects == 2 &&
		Count(BIPOD) == 3 && Count(SILENCER) == 1, "one of three goes on, two stay held, and the old one has a pocket");

	// A list shorter than the places the box shows, and the second gun of a stack, which has
	// no list at all: stock lost what was put there.
	Empty();
	Put(HANDPOS, SW38)[0]->attachments.resize(1);
	Put(SECONDHANDPOS, LASERSCOPE, 1, 65);
	on.there = 0;
	on.place = 1;
	CHECK(Done(on) && Fitted(HANDPOS, 1, LASERSCOPE, 65) && Count(LASERSCOPE) == 1, "a place the gun has gained");
	Empty();
	OBJECTTYPE& guns = Put(HANDPOS, SW38, 2);
	Put(SECONDHANDPOS, LASERSCOPE, 1, 66);
	on.object = 1;
	CHECK(Done(on) && Count(LASERSCOPE) == 1 && guns[1]->attachments.size() == 2 && guns[1]->attachments.back().usItem == LASERSCOPE &&
		(guns[0]->attachments.empty() || !guns[0]->attachments.back().exists()), "it is on the second of two guns");
	Put(SECONDHANDPOS, SILENCER, 1, 67);
	on.place = 2;
	CHECK(Plan(on) == Answer::DoesNotFit, "a place no gun has");
	Empty();
	Put(HANDPOS, SW38);
	Put(SECONDHANDPOS, LASERSCOPE, 1, 62);
	on.object = 0;
	on.place = 1;
	CHECK(Done(on) && Fitted(HANDPOS, 1, LASERSCOPE, 62), "one gun with a laser again");

	// The attachment's own box: what it does there is done to the attachment.
	Put(SECONDHANDPOS, COMBAT_KNIFE);
	ItemBoxOrder inside = Order(Act::Transform, HANDPOS, LASERSCOPE);
	inside.inside = 1;
	inside.there = LOCKSMITHKIT;
	CHECK(Plan(inside) == Answer::NotNow, "an attachment stock cannot change");
	gGameOptions.ubInventorySystem = INVENTORY_OLD;
	gGameOptions.ubAttachmentSystem = ATTACHMENT_OLD;
}

// The same orders from the map or a shop, for a merc who is on no battle map.
void OnTheMap()
{
	std::puts("without a battle map");
	RestoreJa2TacticalTurnState(ACTIVE | REALTIME, OUR_TEAM, 0);
	Empty();
	Put(First, TOOLKIT);
	ItemBoxOrder order = Order(Act::Transform, First, TOOLKIT);
	order.there = LOCKSMITHKIT;
	CHECK(DoItemBoxOrderOnMap(*Merc, order) == Answer::Ready && At(First).usItem == LOCKSMITHKIT, "a transformation");
	CHECK(DoItemBoxOrderOnMap(*Merc, order) == Answer::NotNow && Count(LOCKSMITHKIT) == 1, "once");
	Put(Second, HAND_GRENADE);
	order = Order(Act::SetOff, Second, HAND_GRENADE);
	std::puts("a grenade in the pocket");
	CHECK(DoItemBoxOrderOnMap(*Merc, order) == Answer::Ready && !At(Second).exists() && Merc->vitals().health() < 100 &&
		Merc->vitals().health() > 0, "a grenade hurts the merc and is gone");
	CHECK(DoItemBoxOrderOnMap(*Merc, order) == Answer::NotNow, "once");
}
}

int main()
{
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	CHECK(InstallGameSimulationRandom(0x6974656d626f78ULL) == GameSimulationRandomInstallError::None, "the game's own random stream");
	GameContext& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(),
		"the runtime starts");
	if (failures) return 1;
	auto& repository = GetJa2SoldierRepository();
	repository.initializeSlots();
	ResetJa2TacticalActorRosters();
	ResetJa2TacticalInterruptForNewWorld();
	ResetJa2TacticalWorldItemDirectory();
	CHECK(AllocateWorldTileMap(static_cast<std::uint32_t>(WORLD_MAX)), "a world");
	InitRenderParams(0);
	NotifyJa2TacticalWorldLoaded(1);
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
	gbPlayerNum = OUR_TEAM;
	is_networked = is_client = is_server = false;
	gGameOptions.ubInventorySystem = INVENTORY_OLD;
	gGameOptions.ubAttachmentSystem = ATTACHMENT_OLD;
	gGameOptions.fNewTraitSystem = FALSE;
	gTacticalStatus.Team[OUR_TEAM].bFirstID = gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{0};
	Merc = repository.resolve(0);
	TacticalActor& actor = *Merc;
	actor.identity().id() = SoldierID{0};
	actor.identity().incarnation() = 101;
	actor.identity().profile() = NO_PROFILE;
	actor.identity().bodyType() = REGMALE;
	actor.roster().active() = actor.roster().inSector() = TRUE;
	actor.roster().team() = OUR_TEAM;
	actor.assignment().current() = FIRST_SQUAD;
	actor.position().gridNo() = (WORLD_ROWS / 2) * WORLD_COLS + WORLD_COLS / 2;
	actor.position().level() = FIRST_LEVEL;
	actor.position().direction() = actor.pathing().desiredDirection() = SOUTH;
	actor.animationPlayback().state() = STANDING;
	actor.animationPlayback().surface() = 0;
	actor.animationIntent().clearPendingAnimations();
	actor.pendingAction().clearAction();
	actor.vitals().health() = actor.vitals().maximumHealth() = 100;
	actor.statistics().strength() = actor.statistics().dexterity() = actor.statistics().wisdom() = 100;
	actor.statistics().explosives() = actor.statistics().mechanical() = 100;
	actor.statistics().experienceLevel() = 10;
	actor.fireControl().selectBarrelMode(1);
	CHECK(AdoptJa2TacticalEntity(actor), "a merc");
	MercId = GetJa2TacticalEntityId(actor);
	ETRLEObject frames[8]{};
	SGPVObject video{};
	video.usNumberOfObjects = 8;
	video.pETRLEObject = frames;
	const AnimationSurfaceType retained = gAnimSurfaceDatabase[0];
	gAnimSurfaceDatabase[0].hVideoObject = &video;
	gAnimSurfaceDatabase[0].uiNumDirections = 8;
	gAnimSurfaceDatabase[0].uiNumFramesPerDir = 1;
	gAnimSurfaceDatabase[0].bStructDataType = NO_STRUCT;
	gAnimSurfaceDatabase[0].bProfile = -1;
	// The merc stands the same with a gun and without one.
	gubAnimSurfaceIndex[REGMALE][STANDING] = 0;
	gubAnimSurfaceItemSubIndex[REGMALE][STANDING] = INVALID_ANIMATION;
	gusNothingBreath[REGMALE] = 0;
	MakeItems();

	Attachments();
	Ammunition();
	Merging();
	Changes();
	Bombs();
	KeyRing();
	ChosenPlaces();
	unsigned dropped = 0;
	for (const WORLDITEM& item : gWorldItems) dropped += item.fExists ? 1 : 0;
	CHECK(dropped == 0 && IsJa2TacticalWorldIntegrityValid(), "nothing of it lies on the ground");
	OnTheMap();

	Empty();
	actor.palette().reset();
	actor.animationCache().reset();
	gAnimSurfaceDatabase[0] = retained;
	ReleaseWorldTileMap();
	std::printf("authoritative item box: %d failure(s)\n", failures);
	return failures ? 1 : 0;
}
