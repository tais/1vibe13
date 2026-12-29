#include "ItemBoxActions.h"

#include <cstring>
#include <iterator>
#include <list>
#include <stdexcept>
#include <utility>
#include <vector>

#include "Explosion Control.h"
#include "GameSettings.h"
#include "Handle Items.h"
#include "Interface Items.h"
#include "Isometric Utils.h"
#include "Items.h"
#include "Keys.h"
#include "MessageBoxScreen.h"
#include "Overhead.h"
#include "Points.h"
#include "TacticalActor.h"
#include "TacticalActorExplosives.h"
#include "TacticalEntityHost.h"
#include "TacticalInventoryUiHost.h"
#include "TacticalWorldAdapter.h"
#include "UI Cursors.h"
#include "Weapons.h"
#include "gameloop.h"
#include "screenids.h"
#include "worlddef.h"
#include "worldman.h"

// Stock's box as its callbacks know it. They run here without one: each of them leaves
// the pictures alone when no box is open.
extern OBJECTTYPE* gpItemDescObject;
extern OBJECTTYPE* gpItemDescPrevObject;
extern OBJECTTYPE* gpItemDescOrigAttachmentObject;
extern BOOLEAN gfItemDescObjectIsAttachment;
void TransformationMenuPopup_Arm(OBJECTTYPE* pObj);
void TransformationMenuPopup_DelayedGrenadeExplosion();
void TransformationMenuPopup_SplitCrateInInventory();
void BombInventoryMessageBoxCallBack(UINT8 ubExitValue);
void BombInventoryDisArmMessageBoxCallBack(UINT8 ubExitValue);

namespace
{
using Act = ItemBoxAct;
using Answer = DedicatedCoopItemAnswer;

// The object a box shows: a merc's own, or an attachment on it.
struct Boxed
{
	OBJECTTYPE* object = nullptr;
	OBJECTTYPE* carrier = nullptr;
	UINT8 unit = 0;
};

bool FindBoxed(TacticalActor& merc, const ItemBoxOrder& order, Boxed& found)
{
	OBJECTTYPE& carried = merc.inventory()[order.slot];
	if (!carried.exists() || order.object >= carried.ubNumberOfObjects ||
		carried.objectStack.size() != carried.ubNumberOfObjects) return false;
	if (order.inside == NoItemBoxPlace) found = {&carried, nullptr, order.object};
	else
	{
		attachmentList& places = carried[order.object]->attachments;
		if (order.inside >= places.size()) return false;
		found = {&*std::next(places.begin(), order.inside), &carried, 0};
	}
	return found.object->exists() && found.object->usItem == order.item && order.item < MAXITEMS &&
		order.item < gMAXITEMS_READ;
}

bool ArmedBomb(OBJECTTYPE& object, UINT8 unit = 0)
{
	return (Item[object.usItem].usItemClass & IC_BOMB) != 0 &&
		(object[unit]->data.misc.bDetonatorType == BOMB_TIMED || object[unit]->data.misc.bDetonatorType == BOMB_REMOTE);
}

// What hangs on the player's cursor: a slot of the same merc, or one object of its stack.
bool FindHeld(TacticalActor& merc, const ItemBoxOrder& order, OBJECTTYPE& held)
{
	OBJECTTYPE& stack = merc.inventory()[order.heldSlot];
	if (!stack.exists() || stack.objectStack.size() != stack.ubNumberOfObjects ||
		(order.heldSlot >= VESTPOCKPOS && order.heldSlot <= BPACKPOCKPOS) ||
		(order.heldObject != AnyItemBoxObject && order.heldObject >= stack.ubNumberOfObjects)) return false;
	held = stack;
	return true;
}

void Lift(TacticalActor& merc, const ItemBoxOrder& order, OBJECTTYPE& held)
{
	OBJECTTYPE& stack = merc.inventory()[order.heldSlot];
	if (order.heldObject == AnyItemBoxObject || stack.ubNumberOfObjects == 1) { std::swap(stack, held); return; }
	stack.objectStack.splice(stack.objectStack.begin(), stack.objectStack,
		std::next(stack.objectStack.begin(), order.heldObject));
	(void)stack.MoveThisObjectTo(held, 1, nullptr, STACK_SIZE_LIMIT, MAX_OBJECTS_PER_SLOT);
	if (held.ubNumberOfObjects != 1) throw std::runtime_error("a held object did not leave its stack");
}

void PlaceAnywhere(TacticalActor& merc, OBJECTTYPE& object)
{
	if (object.exists() && !AutoPlaceObjectAnywhere(&merc, &object, FALSE) && !AutoPlaceObjectToWorld(&merc, &object, TRUE))
		throw std::runtime_error("an object of the item box found no place");
}

// What stock leaves on its cursor: the client then shows it held in the free place.
void PlaceFreely(TacticalActor& merc, OBJECTTYPE& object)
{
	if (!object.exists()) return;
	const std::uint8_t slot = FreeCoopPlaceFor(merc, object);
	if (slot < NUM_INV_SLOTS) std::swap(merc.inventory()[slot], object);
	else PlaceAnywhere(merc, object);
}

void PutBack(TacticalActor& merc, const ItemBoxOrder& order, OBJECTTYPE& rest)
{
	if (!rest.exists()) return;
	OBJECTTYPE& stack = merc.inventory()[order.heldSlot];
	if (!stack.exists()) std::swap(stack, rest);
	else if (stack.usItem == rest.usItem && Item[rest.usItem].usItemClass != IC_MONEY)
		(void)stack.AddObjectsToStack(rest, ALL_OBJECTS, nullptr, STACK_SIZE_LIMIT, MAX_OBJECTS_PER_SLOT);
	PlaceAnywhere(merc, rest);
}

// Stock takes the points of an attachment when its box closes (DeleteItemDescriptionBox),
// and only in a battle.
INT16 CostOfAttaching(TacticalActor& merc, OBJECTTYPE& object, UINT16 attachment)
{
	if (!IsJa2TacticalTurnBasedCombat()) return 0;
	if ((Item[object.usItem].usItemClass == IC_LAUNCHER && ValidLaunchable(attachment, object.usItem)) ||
		ItemIsCannon(object.usItem)) return GetAPsToReload(&object);
	if ((Item[object.usItem].usItemClass & IC_WEAPON) != 0 && (Item[attachment].usItemClass & IC_EXPLOSV) != 0)
		for (OBJECTTYPE& launcher : object[0]->attachments)
			if (launcher.exists() && ValidLaunchable(attachment, launcher.usItem)) return GetAPsToReload(&launcher);
	return AttachmentAPCost(attachment, &object, &merc);
}

// Stock makes the empty places when the box opens. A thing that has gained places since
// (an attachment can bring some) has fewer in its list than its box shows.
void MakePlaces(OBJECTTYPE& object, UINT8 unit)
{
	if (UsingNewAttachmentSystem() && object[unit]->attachments.size() < GetItemSlots(&object, unit).size())
		InitItemAttachments(&object, unit);
}

// Whether there is anything at `place` a thing could be put on: stock moves it there and
// loses it when there is not.
bool HasPlace(OBJECTTYPE& object, UINT8 unit, std::uint8_t place)
{
	const std::size_t places = object[unit]->attachments.size();
	return UsingNewAttachmentSystem() ? place < places : places < OLD_MAX_ATTACHMENTS_101;
}

UINT16 ItemAt(OBJECTTYPE& object, UINT8 unit, std::uint8_t place)
{
	attachmentList& places = object[unit]->attachments;
	if (place >= places.size()) return 0;
	const OBJECTTYPE& there = *std::next(places.begin(), place);
	return there.exists() ? there.usItem : 0;
}

// The held object goes onto the item: as an attachment, or the two become one.
Answer PlanJoin(TacticalActor& merc, const ItemBoxOrder& order, const Boxed& boxed, INT16& cost)
{
	OBJECTTYPE held;
	if (!FindHeld(merc, order, held)) return Answer::NotNow;
	OBJECTTYPE item(*boxed.object);
	MakePlaces(item, boxed.unit);
	if (order.act == Act::Attach)
	{
		if (ItemAt(item, boxed.unit, order.place) != order.there) return Answer::NotNow;
		// What is on a grenade launcher goes onto the gun beside it in the old system.
		const bool room = UsingNewAttachmentSystem() || !ItemIsGrenadeLauncher(held.usItem) || held[0]->attachments.empty() ||
			item[boxed.unit]->attachments.size() + 1 < OLD_MAX_ATTACHMENTS_101;
		if (room && ItemBoxPlaceTakes(item, boxed.unit, held.usItem, order.place, FALSE))
		{
			// The player has said yes to stock's question about a permanent one.
			if (Item[held.usItem].inseparable == 1 && order.choice != 1) return Answer::NotNow;
			cost = CostOfAttaching(merc, item, held.usItem);
			return EnoughPoints(&merc, cost, 0, FALSE) ? Answer::Ready : Answer::TooFewPoints;
		}
	}
	UINT16 result = NOTHING, second = NOTHING;
	UINT8 kind = 0, points = 0;
	if (!EvaluateValidMerge(held.usItem, item.usItem, &result, &second, &kind, &points) ||
		// What is in a pack would be gone with it.
		(Item[item.usItem].usItemClass == IC_LBEGEAR && item.IsActiveLBE(boxed.unit)) ||
		(Item[held.usItem].usItemClass == IC_LBEGEAR && held.IsActiveLBE(0))) return Answer::DoesNotFit;
	if (kind == COMBINE_POINTS) return Answer::Ready;
	if (item.ubNumberOfObjects > 1) return Answer::DoesNotFit;
	cost = points;
	return EnoughPoints(&merc, cost, 0, FALSE) ? Answer::Ready : Answer::TooFewPoints;
}

void Join(TacticalActor& merc, const ItemBoxOrder& order, const Boxed& boxed, INT16 cost)
{
	OBJECTTYPE held;
	OBJECTTYPE& item = *boxed.object;
	if (order.act == Act::Merge)
	{
		Lift(merc, order, held);
		(void)item.AttachObject(&merc, &held, FALSE);
	}
	else
	{
		MakePlaces(item, boxed.unit);
		const bool attached = ItemBoxPlaceTakes(item, boxed.unit, merc.inventory()[order.heldSlot].usItem, order.place, FALSE);
		// One goes on, and the rest of the stack stays where it is: what was on the item
		// before finds a pocket of its own and does not push the rest out of theirs.
		ItemBoxOrder lifted = order;
		if (attached && lifted.heldObject == AnyItemBoxObject) lifted.heldObject = 0;
		Lift(merc, lifted, held);
		// A merge takes its own points.
		if (item.AttachObject(&merc, &held, TRUE, boxed.unit, order.place) && attached && cost > 0) DeductPoints(&merc, cost, 0);
	}
	PutBack(merc, order, held);
}

void BlowUp(TacticalActor& merc, OBJECTTYPE& bomb, bool inSector)
{
	const INT32 owner = bomb[0]->data.misc.ubBombOwner;
	const INT32 grid = merc.position().gridNo();
	if (inSector && !TileIsOutOfBounds(grid))
		IgniteExplosion(owner > 1 ? SoldierID(static_cast<UINT16>(owner - 2)) : merc.identity().id(),
			merc.position().worldXInt(), merc.position().worldYInt(),
			GetMapElement(grid).sHeight, grid,
			bomb.usItem, merc.position().level(), merc.position().direction(), &bomb);
	else TacticalActorExplosives::applyInventoryExplosion(merc);
	DeleteObj(&bomb);
}

// What lies in the pouch at `place` of load-bearing gear: worn gear keeps it in the
// merc's own pocket, other gear in itself.
OBJECTTYPE* InPouch(TacticalActor& merc, std::uint8_t slot, OBJECTTYPE& gear, UINT8 unit, std::uint8_t place, bool& worn)
{
	worn = slot >= VESTPOCKPOS && slot <= BPACKPOCKPOS;
	std::vector<INT8> pockets;
	switch (LoadBearingEquipment[Item[gear.usItem].ubClassIndex].lbeClass)
	{
		case THIGH_PACK: GetLBESlots(slot == RTHIGHPOCKPOS ? RTHIGHPOCKPOS : LTHIGHPOCKPOS, pockets); break;
		case VEST_PACK: GetLBESlots(VESTPOCKPOS, pockets); break;
		case COMBAT_PACK: GetLBESlots(CPACKPOCKPOS, pockets); break;
		case BACKPACK: GetLBESlots(BPACKPOCKPOS, pockets); break;
		default: return nullptr;
	}
	const std::vector<UINT16> places = GetItemSlots(&gear);
	const std::size_t pocket = place < places.size() ? AttachmentSlots[places[place]].ubPocketMapping : 0;
	if (pocket == 0) return nullptr;
	if (worn) return pocket <= pockets.size() ? &merc.inventory()[pockets[pocket - 1]] : nullptr;
	LBENODE* const contents = gear.IsActiveLBE(unit) ? gear.GetLBEPointer(unit) : nullptr;
	return contents && pocket <= contents->inv.size() ? &contents->inv[pocket - 1] : nullptr;
}

Answer PlanDetach(TacticalActor& merc, const ItemBoxOrder& order, const Boxed& boxed, INT16& cost)
{
	OBJECTTYPE& item = *boxed.object;
	if (ItemAt(item, boxed.unit, order.place) != order.there || Item[order.there].inseparable) return Answer::NotNow;
	const INT16 points = AttachmentAPCost(order.there, &item, &merc);
	if (!EnoughPoints(&merc, points, 0, FALSE)) return Answer::TooFewPoints;
	// The box asks for the points and takes them in a battle only, when it closes.
	cost = IsJa2TacticalTurnBasedCombat() ? points : 0;
	return Answer::Ready;
}

void Detach(TacticalActor& merc, const ItemBoxOrder& order, const Boxed& boxed, bool inSector, INT16 cost)
{
	OBJECTTYPE& item = *boxed.object;
	// Whoever takes the detonator off a set bomb sets it off, as in stock.
	if (ArmedBomb(item, boxed.unit)) { BlowUp(merc, item, inSector); return; }
	OBJECTTYPE& attachment = *std::next(item[boxed.unit]->attachments.begin(), order.place);
	OBJECTTYPE inside, off;
	bool worn = false;
	if (Item[attachment.usItem].usItemClass == IC_LBEGEAR)
		if (OBJECTTYPE* const held = InPouch(merc, order.slot, item, boxed.unit, order.place, worn)) std::swap(inside, *held);
	if (!item.RemoveAttachment(&attachment, &off, boxed.unit, &merc) || !off.exists())
		throw std::runtime_error("an attachment did not come off in the item box");
	if (cost > 0) DeductPoints(&merc, cost, 0);
	PlaceFreely(merc, off);
	if (inside.exists() && (!worn || !AutoPlaceObject(&merc, &inside, FALSE)) && inside.exists() &&
		!AutoPlaceObjectToWorld(&merc, &inside, TRUE)) throw std::runtime_error("what a pouch held found no place");
}

bool AmmunitionFits(const OBJECTTYPE& held, const OBJECTTYPE& gun)
{
	return (Item[held.usItem].usItemClass & IC_AMMO) != 0 &&
		Magazine[Item[held.usItem].ubClassIndex].ubCalibre == Weapon[Item[gun.usItem].ubClassIndex].ubCalibre;
}

Answer PlanAmmunition(TacticalActor& merc, const ItemBoxOrder& order, const Boxed& boxed)
{
	OBJECTTYPE& gun = *boxed.object;
	if ((Item[gun.usItem].usItemClass & IC_GUN) == 0 || ItemIsRocketLauncher(gun.usItem) ||
		gun[boxed.unit]->data.gun.ubGunShotsLeft != order.there) return Answer::NotNow;
	if (!EnoughPoints(&merc, APBPConstants[AP_RELOAD_GUN], 0, FALSE)) return Answer::TooFewPoints;
	bool fits = false;
	if (order.heldSlot != NoItemBoxSlot)
	{
		OBJECTTYPE held;
		if (!FindHeld(merc, order, held)) return Answer::NotNow;
		if ((Item[held.usItem].usItemClass & IC_AMMO) != 0 &&
			Magazine[Item[held.usItem].ubClassIndex].ubMagType >= AMMO_BOX) return Answer::DoesNotFit;
		fits = AmmunitionFits(held, gun);
		if (fits && IsJa2TacticalTurnBasedCombat() &&
			!EnoughPoints(&merc, GetAPsToReloadGunWithAmmo(&merc, &gun, &held), 0, FALSE)) return Answer::TooFewPoints;
	}
	return fits || order.there != 0 ? Answer::Ready : Answer::NotNow;
}

void ChangeAmmunition(TacticalActor& merc, const ItemBoxOrder& order, const Boxed& boxed)
{
	OBJECTTYPE& gun = *boxed.object;
	OBJECTTYPE magazine;
	(void)EmptyWeaponMagazine(&gun, &magazine, boxed.unit);
	if (order.heldSlot != NoItemBoxSlot && AmmunitionFits(merc.inventory()[order.heldSlot], gun))
	{
		OBJECTTYPE held;
		Lift(merc, order, held);
		(void)ReloadGun(&merc, &gun, &held, boxed.unit);
		// The old one takes the place of the last one held, as on stock's cursor.
		if (!held.exists() && magazine.exists() && !merc.inventory()[order.heldSlot].exists())
			std::swap(merc.inventory()[order.heldSlot], magazine);
		PutBack(merc, order, held);
	}
	PlaceFreely(merc, magazine);
}

// The menu's entry `number` for an item, as ItemDescTransformRegionCallback counts them.
TransformInfoStruct* TransformEntry(UINT16 item, std::uint8_t number)
{
	for (UINT32 index = 0; index <= MAXITEMS && Transform[index].usItem != static_cast<UINT16>(-1); ++index)
		if (Transform[index].usItem == item && number-- == 0) return &Transform[index];
	return nullptr;
}

Answer PlanTransform(TacticalActor& merc, const ItemBoxOrder& order, const Boxed& boxed, INT16& cost)
{
	const TransformInfoStruct* const entry = TransformEntry(boxed.object->usItem, order.choice);
	if (!entry || entry->usResult[0] != order.there || ArmedBomb(*boxed.object) ||
		// A gun on another one would lose what is on and in it.
		(boxed.carrier && (Item[boxed.object->usItem].usItemClass & IC_GUN) != 0)) return Answer::NotNow;
	cost = static_cast<INT16>(entry->usAPCost);
	return EnoughPoints(&merc, cost, entry->iBPCost, FALSE) ? Answer::Ready : Answer::TooFewPoints;
}

Answer PlanBomb(TacticalActor& merc, const ItemBoxOrder& order, OBJECTTYPE& bomb, bool inSector, INT16& cost)
{
	const UINT32 itemClass = Item[bomb.usItem].usItemClass;
	if (order.act == Act::GrenadeMode)
	{
		const bool delayed = (bomb[0]->data.sObjectFlag & DELAYED_GRENADE_EXPLOSION) != 0;
		if (gGameExternalOptions.fDelayedGrenadeExplosion || !CanDelayGrenadeExplosion(bomb.usItem) ||
			Item[bomb.usItem].ubCursor != TOSSCURS || delayed == (order.choice == 1)) return Answer::NotNow;
		cost = APBPConstants[AP_GRENADE_MODE];
		return EnoughPoints(&merc, cost, 0, FALSE) ? Answer::Ready : Answer::TooFewPoints;
	}
	if (bomb.ubNumberOfObjects != 1) return Answer::NotNow;
	if (order.act == Act::SetOff)
	{
		if (itemClass != IC_GRENADE) return Answer::NotNow;
		cost = APBPConstants[AP_INVENTORY_ARM];
		return EnoughPoints(&merc, cost, APBPConstants[BP_INVENTORY_ARM], FALSE) ? Answer::Ready : Answer::TooFewPoints;
	}
	if (itemClass != IC_BOMB || !HasAttachmentOfClass(&bomb, AC_DETONATOR | AC_REMOTEDET) ||
		ArmedBomb(bomb) != (order.act == Act::Disarm)) return Answer::NotNow;
	if (order.act == Act::Arm)
	{
		// Stock asks for these and takes nothing.
		return ItemIsTripwire(bomb.usItem) || (order.choice > 4 && !HasAttachmentOfClass(&bomb, AC_DEFUSE)) ? Answer::NotNow :
			EnoughPoints(&merc, 20, 1, FALSE) ? Answer::Ready : Answer::TooFewPoints;
	}
	if (inSector && (IsJa2TacticalCombatActive() || gTacticalStatus.fEnemyInSector)) cost = GetAPsToDisarmMine(&merc);
	return EnoughPoints(&merc, cost, APBPConstants[BP_DISARM_MINE], FALSE) ? Answer::Ready : Answer::TooFewPoints;
}

Answer PlanKeys(TacticalActor& merc, const ItemBoxOrder& order)
{
	if (!merc.keyRing().active() || order.place >= std::size(merc.keyRing().slots())) return Answer::NotNow;
	const KEY_ON_RING& there = merc.keyRing().slots()[order.place];
	const int key = there.ubNumber != 0 && there.ubKeyID != INVALID_KEY_NUMBER ? there.ubKeyID + 1 : 0;
	if (order.act == Act::KeysOff) return key == order.item ? Answer::Ready : Answer::NotNow;
	OBJECTTYPE held;
	if (key != order.there || !FindHeld(merc, order, held)) return Answer::NotNow;
	if (Item[held.usItem].usItemClass != IC_KEY) return Answer::DoesNotFit;
	if (held[0]->data.key.ubKeyID + 1 != order.item) return Answer::NotNow;
	return key == order.item && ItemSlotLimit(&held, STACK_SIZE_LIMIT) <= there.ubNumber ? Answer::NoRoom : Answer::Ready;
}

void MoveKeys(TacticalActor& merc, const ItemBoxOrder& order)
{
	const INT8 place = static_cast<INT8>(order.place);
	OBJECTTYPE held;
	if (order.act == Act::KeysOff)
	{
		// More than one, less than all is a case stock counts wrong and never has.
		const UINT8 all = merc.keyRing().slots()[order.place].ubNumber;
		if (order.choice == 2 ? !RemoveKeysFromSlot(&merc, place, all, &held) : !RemoveKeyFromSlot(&merc, place, &held))
			throw std::runtime_error("a key did not come off the ring");
		PlaceFreely(merc, held);
		return;
	}
	Lift(merc, order, held);
	if (order.there == 0 || order.there == order.item) (void)held.RemoveObjectsFromStack(AddKeysToSlot(&merc, place, &held));
	else (void)SwapKeysToSlot(&merc, place, &held);
	PutBack(merc, order, held);
}

// The box stock's callbacks look for, for as long as one of them runs.
class StockBox
{
public:
	StockBox(TacticalActor& merc, const Boxed& boxed, bool inSector)
		: screen_(OverrideCurrentScreen(inSector ? GAME_SCREEN : MAP_SCREEN))
	{
		gpItemDescObject = boxed.object;
		gubItemDescStatusIndex = boxed.unit;
		gpItemDescPrevObject = boxed.carrier;
		gpItemDescOrigAttachmentObject = boxed.carrier ? boxed.object : nullptr;
		gfItemDescObjectIsAttachment = boxed.carrier ? TRUE : FALSE;
		if (!SetItemDescSoldier(GetJa2TacticalEntityId(merc)))
		{
			clear();
			throw std::runtime_error("the item box did not find its merc");
		}
	}
	~StockBox() { clear(); }
	StockBox(const StockBox&) = delete;
	StockBox& operator=(const StockBox&) = delete;

private:
	static void clear() noexcept
	{
		gpItemDescObject = gpItemDescPrevObject = gpItemDescOrigAttachmentObject = nullptr;
		gfItemDescObjectIsAttachment = FALSE;
		gubItemDescStatusIndex = 0;
		ClearItemDescSoldier();
	}

	ScopedCurrentScreenOverride screen_;
};

void Mix(std::uint64_t& state, std::uint64_t value) noexcept
{
	for (int byte = 0; byte < 8; ++byte, value >>= 8) state = (state ^ (value & 0xffu)) * 1099511628211ull;
}

void MixObject(std::uint64_t& state, const OBJECTTYPE& object) noexcept
{
	Mix(state, object.exists() ? object.usItem : 0);
	if (!object.exists()) return;
	Mix(state, object.ubNumberOfObjects);
	Mix(state, object.fFlags);
	for (const StackedObjectData& one : object.objectStack)
	{
		const ObjectData& data = one.data;
		std::uint32_t temperature = 0;
		static_assert(sizeof(temperature) == sizeof(data.bTemperature), "native temperature width");
		std::memcpy(&temperature, &data.bTemperature, sizeof(temperature));
		for (const std::uint64_t value : {std::uint64_t(data.gun.bGunStatus), std::uint64_t(data.gun.ubGunAmmoType),
				std::uint64_t(data.gun.ubGunShotsLeft), std::uint64_t(data.gun.usGunAmmoItem),
				std::uint64_t(data.gun.bGunAmmoStatus), std::uint64_t(data.gun.ubGunState), std::uint64_t(data.bTrap),
				std::uint64_t(data.fUsed), std::uint64_t(data.ubImprintID), std::uint64_t(data.ubDirection),
				std::uint64_t(data.ubWireNetworkFlag), std::uint64_t(data.bDefuseFrequency),
				std::uint64_t(data.sRepairThreshold), std::uint64_t(data.sObjectFlag), std::uint64_t(temperature)})
			Mix(state, value);
		std::uint64_t place = 0;
		for (const OBJECTTYPE& attachment : one.attachments)
		{
			++place;
			if (attachment.exists()) { Mix(state, place); MixObject(state, attachment); }
		}
	}
}
}

BOOLEAN ItemBoxPlaceTakes(OBJECTTYPE& object, UINT8 unit, UINT16 attachment, std::uint8_t place, BOOLEAN aloud)
{
	if (!object.exists() || unit >= object.ubNumberOfObjects || !HasPlace(object, unit, place)) return FALSE;
	OBJECTTYPE* there = nullptr;
	if (UsingNewAttachmentSystem())
		return ValidItemAttachmentSlot(&object, attachment, TRUE, aloud, unit, place, FALSE, &there);
	return ValidLaunchable(attachment, object.usItem) || ValidItemAttachment(&object, attachment, TRUE, aloud, unit);
}

DedicatedCoopItemAnswer PlanItemBoxOrder(TacticalActor& merc, const ItemBoxOrder& order, bool inSector, INT16& cost)
{
	cost = 0;
	if (!IsStructurallyValidItemBoxOrder(order) || merc.inventory().size() != NUM_INV_SLOTS) return Answer::NotNow;
	if (IsItemBoxKeyAct(order.act)) return PlanKeys(merc, order);
	Boxed boxed;
	if (!FindBoxed(merc, order, boxed)) return Answer::NotNow;
	OBJECTTYPE& item = *boxed.object;
	switch (order.act)
	{
		case Act::Attach:
		case Act::Merge: return PlanJoin(merc, order, boxed, cost);
		case Act::Detach: return PlanDetach(merc, order, boxed, cost);
		case Act::Ammunition: return PlanAmmunition(merc, order, boxed);
		case Act::Transform: return PlanTransform(merc, order, boxed, cost);
		case Act::SplitCrate:
			return Item[item.usItem].usItemClass != IC_AMMO || Magazine[Item[item.usItem].ubClassIndex].ubMagType < AMMO_BOX
				? Answer::NotNow : inSector && IsJa2TacticalCombatActive() ? Answer::NotInBattle : Answer::Ready;
		case Act::Arm:
		case Act::Disarm:
		case Act::SetOff:
		case Act::GrenadeMode: return PlanBomb(merc, order, item, inSector, cost);
		default: return Answer::NotNow;
	}
}

bool CarryOutItemBoxOrder(TacticalActor& merc, const ItemBoxOrder& order, bool inSector)
{
	INT16 cost = 0;
	if (PlanItemBoxOrder(merc, order, inSector, cost) != Answer::Ready) return false;
	const std::uint64_t before = CaptureItemBoxCarriedState(merc);
	const INT16 pointsBefore = merc.actionPoints().current();
	if (IsItemBoxKeyAct(order.act)) MoveKeys(merc, order);
	else
	{
		Boxed boxed;
		if (!FindBoxed(merc, order, boxed)) return false;
		const StockBox box(merc, boxed, inSector);
		switch (order.act)
		{
			case Act::Attach:
			case Act::Merge: Join(merc, order, boxed, cost); break;
			case Act::Detach: Detach(merc, order, boxed, inSector, cost); break;
			case Act::Ammunition: ChangeAmmunition(merc, order, boxed); break;
			case Act::Transform:
				(void)boxed.object->TransformObject(&merc, boxed.unit, TransformEntry(boxed.object->usItem, order.choice), boxed.carrier);
				break;
			case Act::SplitCrate: TransformationMenuPopup_SplitCrateInInventory(); break;
			case Act::Arm: BombInventoryMessageBoxCallBack(order.choice); break;
			case Act::Disarm: BombInventoryDisArmMessageBoxCallBack(MSG_BOX_RETURN_YES); break;
			case Act::SetOff: TransformationMenuPopup_Arm(boxed.object); break;
			case Act::GrenadeMode: TransformationMenuPopup_DelayedGrenadeExplosion(); break;
			default: return false;
		}
	}
	return CaptureItemBoxCarriedState(merc) != before || merc.actionPoints().current() != pointsBefore;
}

DedicatedCoopItemAnswer DoItemBoxOrderOnMap(TacticalActor& merc, const ItemBoxOrder& order)
{
	INT16 cost = 0;
	const Answer answer = PlanItemBoxOrder(merc, order, false, cost);
	if (answer != Answer::Ready) return answer;
	const bool changed = CarryOutItemBoxOrder(merc, order, false);
	ApplyEquipmentBonuses(&merc);
	return changed ? Answer::Ready : Answer::NotNow;
}

std::uint64_t CaptureItemBoxCarriedState(const TacticalActor& merc) noexcept
{
	std::uint64_t state = 1469598103934665603ull;
	for (std::size_t slot = 0; slot < merc.inventory().size(); ++slot) MixObject(state, merc.inventory()[slot]);
	if (merc.keyRing().active())
		for (const KEY_ON_RING& key : merc.keyRing().slots()) Mix(state, key.ubNumber ? key.ubKeyID * 256u + key.ubNumber : 0u);
	return state != 0 ? state : 1;
}
