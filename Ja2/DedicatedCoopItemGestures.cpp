#include "DedicatedCoopItemGestures.h"

#include "CoopItemRecords.h"
#include "DedicatedCoopPlayerPause.h"
#include "DedicatedCoopShop.h"
#include "DedicatedCoopTacticalHost.h"
#include "GameContext.h"
#include "SoldierRepository.h"

#include "Animation Control.h"
#include "Animation Data.h"
#include "Assignments.h"
#include "Dialogue Control.h"
#include "Disease.h"
#include "Font Control.h"
#include "Game Clock.h"
#include "GameSettings.h"
#include "Grid Direction.h"
#include "Handle Items.h"
#include "Handle UI.h"
#include "Interface Panels.h"
#include "Isometric Utils.h"
#include "Item Types.h"
#include "Items.h"
#include "LOS.h"
#include "Map Information.h"
#include "Morale.h"
#include "Overhead.h"
#include "PATHAI.H"
#include "Points.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "Soldier macros.h"
#include "Tactical Save.h"
#include "TacticalActor.h"
#include "TacticalActorAnimationTransitions.h"
#include "TacticalActorConsumables.h"
#include "TacticalActorDisease.h"
#include "TacticalActorEquipment.h"
#include "TacticalActorMobility.h"
#include "TacticalActorModifiers.h"
#include "TacticalActorOrientation.h"
#include "TacticalActorRangedActions.h"
#include "TacticalActorRobotics.h"
#include "TacticalActorRouteExecution.h"
#include "TacticalActorPendingActionTypes.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "Weapons.h"
#include "World Items.h"
#include "ai.h"
#include "interface Dialogue.h"
#include "message.h"
#include "opplist.h"
#include "physics.h"
#include "strategicmap.h"
#include "worlddef.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>

using namespace CoopSession;

// Stock's own, without a header.
BOOLEAN HandleNailsVestFetish(TacticalActor* soldier, UINT32 slot, UINT16 replacement);
BOOLEAN ChangeZipperStatus(TacticalActor* soldier, BOOLEAN open);
BOOLEAN SoldierCanSeeCatchComing(TacticalActor* soldier, INT32 source);
void SwapGoggles(TacticalActor* soldier);
void SwapGogglesUniformly(TacticalActor* soldier, BOOLEAN toNightVision);
void HandleTBSwapHands();
void HandleTacticalStoreInvItem();
void HandleTacticalTakeInvItem(INT32 type);
void HandleTacticalMoveItems();
void HandleTacticalAmmoCrates(UINT8 magazineType);
void SeperateItems();
void StackAndSort(BOOLEAN onlyAmmunition);

// Stock's words, by the lines of the text files.
extern CHAR16 TacticalStr[][80];
extern CHAR16 Message[][255];
extern CHAR16 ItemNames[MAXITEMS][80];
extern CHAR16 ShortItemNames[MAXITEMS][80];
extern STR16 NewInvMessage[];
extern STR16 pMessageStrings[];
extern STR16 pImpButtonText[];
extern STR16 szRobotText[];
extern STR16 pMapInventoryErrorString[];

namespace
{
enum TacticalLine : std::size_t
{
	PlacedOnGround = 25, CantThrowThere = 53, CantDoThat = 70, NotEnoughPoints = 95, TooFarAway = 113, PathBlocked = 125,
	OnlyNewInventory = 200, NoFreeHand = 204
};
constexpr std::size_t CantUseTwoItems = 44;                                       // Message
constexpr std::size_t PassedToMerc = 48, NoRoomToPass = 49;                       // pMessageStrings
constexpr std::size_t ZipperOnlyInCombat = 3, DropsBackpack = 10, PicksUpBackpack = 11; // NewInvMessage
constexpr std::size_t DoneWord = 11;                                              // pImpButtonText
constexpr std::size_t NoCrateInCombat = 6;                                        // pMapInventoryErrorString

constexpr const wchar_t* PackIsClosed = L"The backpack is closed.";
constexpr const wchar_t* DoesNotFit = L"That does not fit there.";
constexpr const wchar_t* SinksThere = L"It would sink there.";
constexpr const wchar_t* EnemiesHere = L"Not while there are enemies in the sector.";

// The first words for each %s in turn.
std::wstring Filled(const wchar_t* line, const wchar_t* first, const wchar_t* second = L"")
{
	std::wstring text(line ? line : L"");
	std::size_t from = 0;
	for (const wchar_t* words : {first, second})
	{
		const std::size_t place = text.find(L"%s", from);
		if (place == std::wstring::npos) break;
		text.replace(place, 2, words ? words : L"");
		from = place + std::wstring(words ? words : L"").size();
	}
	return text;
}

CoopBookAnswer Refused(const wchar_t* text = nullptr) { return MakeCoopBookAnswer(CoopBookOutcome::Refused, text); }
CoopBookAnswer Refused(const std::wstring& text) { return Refused(text.c_str()); }
// Stock has said why in the message lines, or has said what came of it.
CoopBookAnswer Said(bool worked)
{
	return MakeCoopBookAnswer(worked ? CoopBookOutcome::Applied : CoopBookOutcome::Refused, nullptr, CoopItemSaidIt);
}
CoopBookAnswer Stale() { return MakeCoopBookAnswer(CoopBookOutcome::Stale); }
CoopBookAnswer NotNow() { return MakeCoopBookAnswer(CoopBookOutcome::NotNow); }

template <class Run>
CoopBookAnswer Guarded(Run&& run)
{
	try { return run(); }
	catch (...) { return NotNow(); }
}

// Somebody of the team who lies or stands in the sector, with pockets of stock's layout.
TacticalActor* OfTheTeam(const TacticalEntityId& id) noexcept
{
	TacticalActor* const actor = ResolveJa2TacticalEntity(id);
	return actor && actor->roster().active() && actor->roster().inSector() && actor->roster().team() == gbPlayerNum &&
		actor->vitals().health() > 0 && !TileIsOutOfBounds(actor->position().gridNo()) &&
		actor->inventory().size() == NUM_INV_SLOTS && !(actor->status().flags() & SOLDIER_VEHICLE) ? actor : nullptr;
}

// One of this player's mercs who takes an order now; else what the player hears. The
// moment and the merc are the ones every other tactical order asks for
// (DedicatedCoopTacticalHost): their turn, nothing under way, no question open to both
// players, no auto-bandage, a game that runs, and nobody who is on an assignment.
TacticalActor* Ready(const CoopBookView& view, const TacticalEntityId& id, CoopBookAnswer& answer)
{
	answer = NotNow();
	const DedicatedCoopTacticalJa2LiveState live(GetGameContext());
	DedicatedCoopTacticalTurnState turn;
	if (!view.tactical || DedicatedCoopPlayersPaused() || !live.captureTurn(turn) || !turn.worldLoaded ||
		turn.sharedDecisionPending || turn.pendingCombatActions != 0 || turn.interruptPending ||
		(turn.turnBased && turn.inCombat && turn.currentTeam != turn.playerTeam)) return nullptr;
	TacticalActor* const merc = view.controls(id) ? OfTheTeam(id) : nullptr;
	DedicatedCoopTacticalActorState state;
	if (!merc || merc->vitals().health() < OKLIFE || merc->collapseState().tactical() || AM_AN_EPC(merc) ||
		!live.captureActor(id, state) || !state.exactIdentity || !state.controllable)
	{
		answer = Refused();
		return nullptr;
	}
	if (turn.interruptPhase == TacticalInterruptPhase::Active && !state.interruptActionEligible) return nullptr;
	return merc;
}

// As every other order wakes whoever sleeps (DedicatedCoopTacticalJa2LiveState::wakeForOrder).
void Wake(TacticalActor& merc)
{
	if (!merc.assignment().isAsleep()) return;
	const UINT16 animation = merc.animationPlayback().state();
	if (animation == SLEEPING || animation == GOTO_SLEEP)
		TacticalActorAnimationTransitions::changeState(merc, STANDING, 1, TRUE);
	WakeMercForOrders(merc);
}

// Stock's functions about the selected merc and the level in view, for one who is not
// selected on the server.
class SelectedMerc
{
public:
	SelectedMerc(TacticalActor& merc, std::uint8_t level) noexcept : before_(gusSelectedSoldier), level_(gsInterfaceLevel),
		event_(guiPendingOverrideEvent)
	{
		gusSelectedSoldier = merc.identity().id();
		gsInterfaceLevel = level;
	}
	explicit SelectedMerc(TacticalActor& merc) noexcept : SelectedMerc(merc, static_cast<std::uint8_t>(merc.position().level())) {}
	~SelectedMerc()
	{
		gusSelectedSoldier = before_;
		gsInterfaceLevel = level_;
		guiPendingOverrideEvent = event_;
	}
	SelectedMerc(const SelectedMerc&) = delete;
	SelectedMerc& operator=(const SelectedMerc&) = delete;
private:
	SoldierID before_;
	INT16 level_;
	UINT32 event_;
};

std::uint32_t MarkOf(const OBJECTTYPE& object, bool shallow)
{
	return object.exists() ? CoopItemMark(CaptureCoopItem(object), shallow) : 0;
}
// What lies there is what the player saw.
bool Seen(const OBJECTTYPE& object, std::uint32_t mark) { return MarkOf(object, (mark & CoopItemMarkShallow) != 0) == mark; }

// Stock's inventory leaves a click on a pocket of the backpack alone in a fight, unless
// its zipper is open and the merc is down beside it.
bool PackClosed(TacticalActor& merc, int slot) noexcept
{
	if (!UsingNewInventorySystem() || !IsJa2TacticalCombatActive() || AM_A_ROBOT((&merc)) || icLBE[slot] != BPACKPOCKPOS) return false;
	const UINT16 animation = merc.animationPlayback().state();
	return !merc.inventory().zipperFlag() ||
		(animation < NUMANIMATIONSTATES && gAnimControl[animation].ubEndHeight == ANIM_STAND);
}

// CheckForDisabledForGiveItem: the panel of a teammate takes something from this one.
bool Reaches(TacticalActor& giver, TacticalActor& taker)
{
	if (&giver == &taker) return true;
	const auto sees = [&](TacticalActor& from) {
		return SoldierTo3DLocationLineOfSightTest(&from, taker.position().gridNo(), taker.position().level(), 3, TRUE, CALC_FROM_ALL_DIRS) != 0;
	};
	const auto away = [&](TacticalActor& from) { return PythSpacesAway(from.position().gridNo(), taker.position().gridNo()); };
	// Somebody down is reached by whoever of the squad is beside them.
	if (taker.vitals().health() < OKLIFE)
	{
		Ja2SoldierRepository& soldiers = GetJa2SoldierRepository();
		for (int id = gTacticalStatus.Team[gbPlayerNum].bFirstID; id <= gTacticalStatus.Team[gbPlayerNum].bLastID; ++id)
		{
			TacticalActor* const merc = soldiers.resolve(static_cast<UINT16>(id));
			if (merc && merc != &taker && merc->roster().active() && merc->roster().inSector() && merc->vitals().health() >= OKLIFE &&
				!(merc->status().flags() & SOLDIER_VEHICLE) && !AM_A_ROBOT(merc) &&
				merc->assignment().current() == giver.assignment().current() &&
				away(*merc) <= PASSING_ITEM_DISTANCE_NOTOKLIFE && sees(*merc)) return true;
		}
		return false;
	}
	if (sees(giver))
		return away(giver) <= (taker.vitals().health() < CONSCIOUSNESS ? PASSING_ITEM_DISTANCE_NOTOKLIFE : PASSING_ITEM_DISTANCE_OKLIFE);
	return giver.deployment().vehicleId() != -1 && giver.deployment().vehicleId() == taker.deployment().vehicleId();
}

// ---- places for things ----

bool LbePlace(int slot) { return UsingNewInventorySystem() && IsSlotAnLBESlot(slot); }

// The slot is free, and all of it goes in.
bool Fits(TacticalActor& merc, OBJECTTYPE& object, int slot, bool willBeFree = false)
{
	if (slot < 0 || slot >= NUM_INV_SLOTS || (merc.inventory()[slot].exists() && !willBeFree) || PackClosed(merc, slot)) return false;
	if (slot == SECONDHANDPOS && ItemIsTwoHanded(object.usItem)) return false;
	if (slot == HANDPOS && ItemIsTwoHanded(object.usItem) && merc.inventory()[SECONDHANDPOS].exists()) return false;
	if (slot == HEAD1POS || slot == HEAD2POS)
	{
		const OBJECTTYPE& other = merc.inventory()[slot == HEAD1POS ? HEAD2POS : HEAD1POS];
		if (other.exists() && !CompatibleFaceItem(object.usItem, other.usItem)) return false;
	}
	return CanItemFitInPosition(&merc, &object, static_cast<INT8>(slot), FALSE) != FALSE &&
		ItemSlotLimit(&object, static_cast<INT16>(slot), &merc, slot != GUNSLINGPOCKPOS) >= object.ubNumberOfObjects;
}
// Any pocket, the small ones first; the hands and what hangs over the shoulder last.
int FreePlace(TacticalActor& merc, OBJECTTYPE& object, int notThere, bool hands = true)
{
	const auto among = [&](int first, int last) {
		for (int slot = first; slot <= last; ++slot)
			if (slot != notThere && Fits(merc, object, slot)) return slot;
		return static_cast<int>(NO_SLOT);
	};
	int slot = among(SMALLPOCK1POS, NUM_INV_SLOTS - 1);
	if (slot == NO_SLOT) slot = among(BIGPOCK1POS, SMALLPOCK1POS - 1);
	if (slot == NO_SLOT && UsingNewInventorySystem()) slot = among(GUNSLINGPOCKPOS, KNIFEPOCKPOS);
	if (slot == NO_SLOT && hands) slot = among(HANDPOS, SECONDHANDPOS);
	return slot;
}
// Down on a tile. What sinks in water there stays with the merc, where stock loses it.
bool ToGround(const TacticalActor& merc, OBJECTTYPE& object, INT32 tile)
{
	const UINT16 item = object.usItem;
	// A body becomes a body again, and stock then gives nothing back.
	if (!AddItemToPool(tile, &object, VISIBLE, static_cast<UINT8>(merc.position().level()), 0, -1) && !HasItemFlag(item, CORPSE)) return false;
	object.initialize();
	return true;
}
// Into a free slot; a pack or a vest is put on, with what it holds.
void Lay(TacticalActor& merc, OBJECTTYPE& object, int slot)
{
	OBJECTTYPE& there = merc.inventory()[slot];
	if (LbePlace(slot)) (void)object.MoveThisObjectTo(there, ALL_OBJECTS, &merc, slot);
	else std::swap(there, object);
}

// What a gesture has lifted out of a pocket. Whatever is left of it goes back when the
// gesture ends, however it ends: to where it came from, else into a free pocket, else to
// the ground. It is never lost.
class Lifted
{
public:
	Lifted(TacticalActor& merc, const CoopHeldItem& held) noexcept : merc_(merc), slot_(held.place), count_(held.count), index_(held.object) {}
	~Lifted()
	{
		try { (void)putBack(); }
		catch (...) {}
	}
	Lifted(const Lifted&) = delete;
	Lifted& operator=(const Lifted&) = delete;

	bool lift()
	{
		OBJECTTYPE& stack = merc_.inventory()[slot_];
		if (!stack.exists() || count_ > stack.ubNumberOfObjects || stack.objectStack.size() != stack.ubNumberOfObjects) return false;
		if (index_ != AnyCoopItemOfStack)
		{
			// Stock's functions take from the front; the order in a stack means nothing else.
			if (index_ >= stack.ubNumberOfObjects) return false;
			stack.objectStack.splice(stack.objectStack.begin(), stack.objectStack, std::next(stack.objectStack.begin(), index_));
		}
		if (LbePlace(slot_)) (void)stack.MoveThisObjectTo(object, count_, &merc_, slot_);
		if (!object.exists()) (void)stack.MoveThisObjectTo(object, count_, nullptr, STACK_SIZE_LIMIT, MAX_OBJECTS_PER_SLOT);
		return object.exists();
	}
	// It is with somebody else now: stock has copied it.
	void gone() { object.initialize(); }

	// The rest of what was lifted, to the front of its old pocket.
	CoopItemNextHeld putBack()
	{
		if (!object.exists()) return {};
		OBJECTTYPE& stack = merc_.inventory()[slot_];
		const std::uint8_t count = object.ubNumberOfObjects;
		if (!stack.exists()) Lay(merc_, object, slot_);
		else if (stack.usItem == object.usItem && !(Item[object.usItem].usItemClass & IC_MONEY) && !LbePlace(slot_))
		{
			std::swap(stack, object);
			(void)stack.AddObjectsToStack(object, ALL_OBJECTS, nullptr, STACK_SIZE_LIMIT, MAX_OBJECTS_PER_SLOT);
		}
		if (!object.exists()) return {true, false, static_cast<std::uint8_t>(slot_), count};
		if (stack.usItem == object.usItem && (Item[object.usItem].usItemClass & IC_MONEY))
			(void)stack.AddObjectsToStack(object, ALL_OBJECTS, nullptr, STACK_SIZE_LIMIT, MAX_OBJECTS_PER_SLOT);
		return object.exists() ? stow(merc_, false) : CoopItemNextHeld{};
	}
	// Something else, which was exchanged for it: into the pocket that is empty now, or a
	// free one of the merc who had it.
	CoopItemNextHeld putAway(TacticalActor& owner)
	{
		if (!object.exists()) return {};
		if (!Fits(merc_, object, slot_)) return stow(owner, &owner != &merc_);
		const std::uint8_t count = object.ubNumberOfObjects;
		Lay(merc_, object, slot_);
		return {true, false, static_cast<std::uint8_t>(slot_), count};
	}

	OBJECTTYPE object;
	bool onGround = false;

private:
	CoopItemNextHeld stow(TacticalActor& owner, bool other)
	{
		const std::uint8_t count = object.ubNumberOfObjects;
		const int slot = FreePlace(owner, object, NO_SLOT);
		if (slot != NO_SLOT)
		{
			Lay(owner, object, slot);
			if (!object.exists()) return {true, other, static_cast<std::uint8_t>(slot), count};
		}
		onGround = ToGround(owner, object, owner.position().gridNo());
		return {};
	}

	TacticalActor& merc_;
	int slot_;
	std::uint8_t count_, index_;
};

// The part of a stack a gesture takes, for stock's questions about it.
OBJECTTYPE PartOf(const OBJECTTYPE& stack, const CoopHeldItem& held)
{
	OBJECTTYPE rest(stack), part;
	if (held.object != AnyCoopItemOfStack && held.object < rest.ubNumberOfObjects)
		rest.objectStack.splice(rest.objectStack.begin(), rest.objectStack, std::next(rest.objectStack.begin(), held.object));
	(void)rest.MoveThisObjectTo(part, held.count, nullptr, STACK_SIZE_LIMIT, MAX_OBJECTS_PER_SLOT);
	return part;
}

// What is worn or in the hands, before a gesture, so that stock's effects of a change can
// follow it.
class Worn
{
public:
	explicit Worn(TacticalActor& merc) : merc_(merc)
	{
		for (std::size_t slot = 0; slot < items_.size(); ++slot) items_[slot] = itemIn(slot);
		remote_ = remotes();
	}
	void complete()
	{
		for (std::size_t slot = 0; slot < items_.size(); ++slot)
		{
			const UINT16 now = itemIn(slot);
			if (now == items_[slot]) continue;
			HandleTacticalEffectsOfEquipmentChange(&merc_, static_cast<UINT32>(slot), items_[slot], now);
			items_[slot] = now;
		}
		if (remotes() != remote_) TacticalActorRobotics::refreshRobotsForController(merc_);
		ApplyEquipmentBonuses(&merc_);
		TacticalActorEquipment::refreshFlashlights(merc_);
		RefreshSoldierMorale(&merc_);
		// Whoever repairs may have something to do now, or no longer.
		gfReEvaluateEveryonesNothingToDo = TRUE;
	}
private:
	UINT16 itemIn(std::size_t slot) const
	{
		const OBJECTTYPE& object = merc_.inventory()[static_cast<int>(slot)];
		return object.exists() ? object.usItem : static_cast<UINT16>(NOTHING);
	}
	int remotes() const
	{
		int count = 0;
		for (int slot = 0; slot < NUM_INV_SLOTS; ++slot)
			if (merc_.inventory()[slot].exists() && ItemIsRobotRemote(merc_.inventory()[slot].usItem)) ++count;
		return count;
	}
	TacticalActor& merc_;
	std::array<UINT16, BIGPOCK1POS> items_{};
	int remote_ = 0;
};

// ---- what a click with the item costs and may do ----

// Stock's points for a move in the own inventory, where the options ask for any.
INT32 MoveCost(TacticalActor& merc, OBJECTTYPE& object, int from, int to)
{
	if (!UsingInventoryCostsAPSystem()) return 0;
	const INT32 share = 100 + TacticalActorModifiers::backgroundValue(merc, BG_INVENTORY);
	return (std::max)(INT32(0), GetInvMovementCost(&object, static_cast<INT16>(from), static_cast<INT16>(to)) * share / 100);
}
// Both who are awake need three points to pass something, and pay two (SMInvClickCallback).
bool BothMayPass(TacticalActor& giver, TacticalActor& taker)
{
	const auto may = [](TacticalActor& merc) { return merc.vitals().health() < CONSCIOUSNESS || EnoughPoints(&merc, 3, 0, FALSE); };
	return may(giver) && may(taker);
}
void ChargePass(TacticalActor& giver, TacticalActor& taker, INT16 points)
{
	if (giver.vitals().health() >= CONSCIOUSNESS) DeductPoints(&giver, points, 0, UNTRIGGERED_INTERRUPT);
	if (taker.vitals().health() >= CONSCIOUSNESS) DeductPoints(&taker, points, 0, UNTRIGGERED_INTERRUPT);
}

bool Ammunition(const OBJECTTYPE& object) { return Item[object.usItem].usItemClass == IC_AMMO; }
const MAGTYPE& MagazineOf(const OBJECTTYPE& object) { return Magazine[Item[object.usItem].ubClassIndex]; }

// The gun, or what hangs under it, that stock's PlaceObject would load with it; null for none.
OBJECTTYPE* LoadedWith(TacticalActor& merc, OBJECTTYPE& held, int slot)
{
	OBJECTTYPE& there = merc.inventory()[slot];
	if (!there.exists() || Item[there.usItem].usItemClass != IC_GUN || !Ammunition(held)) return nullptr;
	OBJECTTYPE* const gun = TacticalActorEquipment::usedWeapon(merc, &there);
	return gun && Weapon[gun->usItem].ubCalibre == MagazineOf(held).ubCalibre ? gun : nullptr;
}

// The thing stock's PlaceObject would hang on the cursor instead of `held`; null for none.
OBJECTTYPE* ExchangedFor(TacticalActor& merc, OBJECTTYPE& held, int slot)
{
	OBJECTTYPE& there = merc.inventory()[slot];
	OBJECTTYPE& second = merc.inventory()[SECONDHANDPOS];
	if (!there.exists()) return slot == HANDPOS && ItemIsTwoHanded(held.usItem) && second.exists() ? &second : nullptr;
	const UINT32 itemClass = Item[there.usItem].usItemClass;
	if (LoadedWith(merc, held, slot)) return nullptr;
	if (itemClass == IC_LAUNCHER && ValidLaunchable(held.usItem, there.usItem)) return nullptr;
	// Magazines are poured into a box of the same rounds.
	if (Ammunition(there) && Ammunition(held) && MagazineOf(there).ubMagType >= AMMO_BOX && MagazineOf(held).ubMagType < AMMO_BOX &&
		MagazineOf(there).ubCalibre == MagazineOf(held).ubCalibre && MagazineOf(there).ubAmmoType == MagazineOf(held).ubAmmoType) return nullptr;
	const UINT8 most = ItemSlotLimit(&held, static_cast<INT16>(slot), &merc);
	// Too many for the slot: stock itself finds another place for what lies there, or refuses.
	if (most == 0 || (held.usItem != there.usItem && most < held.ubNumberOfObjects)) return nullptr;
	if (held.usItem == there.usItem && most > 1 && !IsSlotAnLBESlot(slot)) return nullptr;
	return &there;
}

// The robot's weapon is built in, and stock's box that says so would stop the server. What it
// fires goes in before stock asks; magazines out of a box would end in pockets it has not got.
bool LoadsRobot(TacticalActor& robot, OBJECTTYPE& held)
{
	const OBJECTTYPE& weapon = robot.inventory()[HANDPOS];
	if (LoadedWith(robot, held, HANDPOS)) return MagazineOf(held).ubMagType < AMMO_BOX;
	return Item[weapon.usItem].usItemClass == IC_LAUNCHER && ValidLaunchable(held.usItem, weapon.usItem);
}

// Stock asks about a merge only on what is worn or in the hands, and only where its table
// makes something of the two (SMInvClickCallback).
bool Merges(const OBJECTTYPE& held, const OBJECTTYPE& there, int slot)
{
	return (slot == HELMETPOS || slot == VESTPOS || slot == LEGPOS || slot == HANDPOS || slot == SECONDHANDPOS) &&
		ValidMerge(held.usItem, there.usItem);
}

// Why stock would not put it there, in words where it is silent; null when it would. In the
// own pockets stock asks for room whatever the click means, and else where something is put
// down.
const wchar_t* WhyNot(TacticalActor& merc, OBJECTTYPE& held, int slot, CoopItemPutMode mode, bool own, std::wstring& words)
{
	OBJECTTYPE& there = merc.inventory()[slot];
	const bool place = mode == CoopItemPutMode::Place;
	if (mode == CoopItemPutMode::Merge && !Merges(held, there, slot)) return DoesNotFit;
	if (place && AM_A_ROBOT((&merc)) && slot == HANDPOS && there.exists() && !LoadsRobot(merc, held)) return szRobotText[0];
	if ((own || place) && !CanItemFitInPosition(&merc, &held, static_cast<INT8>(slot), FALSE)) return DoesNotFit;
	if (slot == HEAD1POS || slot == HEAD2POS)
	{
		const OBJECTTYPE& other = merc.inventory()[slot == HEAD1POS ? HEAD2POS : HEAD1POS];
		if (!CompatibleFaceItem(held.usItem, other.usItem))
		{
			words = Filled(Message[CantUseTwoItems], ItemNames[held.usItem], ItemNames[other.usItem]);
			return words.c_str();
		}
	}
	if (OBJECTTYPE* const gun = LoadedWith(merc, held, slot); gun && IsJa2TacticalCombatActive())
	{
		if (MagazineOf(held).ubMagType >= AMMO_BOX) return pMapInventoryErrorString[NoCrateInCombat];
		if (!EnoughPoints(&merc, GetAPsToReloadGunWithAmmo(&merc, gun, &held), 0, FALSE)) return TacticalStr[NotEnoughPoints];
	}
	// Stock counts amounts with their condition in 32 bits.
	if ((Item[held.usItem].usItemClass & IC_MONEY) && there.exists() && there.usItem == held.usItem &&
		std::uint64_t{there[0]->data.money.uiMoneyAmount} + held[0]->data.money.uiMoneyAmount >
			static_cast<std::uint64_t>((std::numeric_limits<INT32>::max)() / 100)) return DoesNotFit;
	return nullptr;
}

// The backpack comes off or goes on: its zipper is closed first, and a pack left on the
// ground is remembered, or forgotten, as by a click on the panel.
bool BackpackMoves(TacticalActor& merc, bool comesOff)
{
	if (merc.inventory().zipperFlag() && !ChangeZipperStatus(&merc, FALSE)) return false;
	if (!comesOff) merc.inventory().dropPackFlag() = FALSE;
	else
		for (UINT32 index = 0; index < guiNumWorldItems; ++index)
			if (gWorldItems[index].fExists && gWorldItems[index].soldierID == merc.identity().id() && gWorldItems[index].object.exists())
			{
				merc.inventory().dropPackFlag() = TRUE;
				break;
			}
	return true;
}

// Stock's button and its B key work on a pack that is worn or on one that was left behind.
// However a gesture ends, a merc with a pack on the back has left none behind.
class PackButton
{
public:
	explicit PackButton(TacticalActor& merc) noexcept : merc_(merc) {}
	~PackButton()
	{
		if (UsingNewInventorySystem() && merc_.inventory()[BPACKPOCKPOS].exists()) merc_.inventory().dropPackFlag() = FALSE;
	}
	PackButton(const PackButton&) = delete;
	PackButton& operator=(const PackButton&) = delete;
private:
	TacticalActor& merc_;
};

// Ctrl on another item: one of the held ones to each in the stack, and in a fight each
// costs what the item box would ask (SMInvClickCallback).
void AttachToEach(TacticalActor& merc, OBJECTTYPE& target, OBJECTTYPE& held, bool& outOfPoints)
{
	const UINT8 count = (std::min)(target.ubNumberOfObjects, held.ubNumberOfObjects);
	for (UINT8 index = 0; index < count && held.exists() && index < target.ubNumberOfObjects; ++index)
	{
		if (IsJa2TacticalCombatActive())
		{
			const INT16 cost = static_cast<INT16>(AttachmentAPCost(held.usItem, target.usItem, &merc) *
				(100 + TacticalActorModifiers::backgroundValue(merc, BG_INVENTORY)) / 100);
			if (!EnoughPoints(&merc, cost, 0, FALSE))
			{
				outOfPoints = true;
				return;
			}
			merc.actionPoints().current() -= cost;
		}
		(void)target.AttachObject(&merc, &held, TRUE, index);
	}
}

CoopBookAnswer Put(const CoopBookView& view, const CoopItemPut& put)
{
	CoopBookAnswer answer;
	TacticalActor* const giver = Ready(view, put.held.merc, answer);
	if (!giver) return answer;
	const bool own = put.merc == put.held.merc;
	TacticalActor* const taker = own ? giver : view.controls(put.merc) ? OfTheTeam(put.merc) : nullptr;
	if (!taker || AM_AN_EPC(taker)) return Refused();
	const int from = put.held.place, to = put.place;
	OBJECTTYPE& source = giver->inventory()[from];
	OBJECTTYPE& target = taker->inventory()[to];
	if (!Seen(source, put.held.mark) || !Seen(target, put.mark) || put.held.count > source.ubNumberOfObjects) return Stale();
	if (PackClosed(*giver, from) || PackClosed(*taker, to)) return Refused(PackIsClosed);
	if (!Reaches(*giver, *taker)) return Refused(Filled(TacticalStr[TooFarAway], taker->identity().name()));
	// Nails keeps his vest on, and says so.
	if (HandleNailsVestFetish(giver, static_cast<UINT32>(from), NOTHING) ||
		HandleNailsVestFetish(taker, static_cast<UINT32>(to), source.usItem)) return Said(false);

	OBJECTTYPE part = PartOf(source, put.held);
	if (!part.exists()) return Stale();
	const UINT16 item = part.usItem;
	std::wstring words;
	if (const wchar_t* const why = WhyNot(*taker, part, to, put.mode, own, words)) return Refused(why);
	const INT32 cost = own ? MoveCost(*giver, part, from, to) : 0;
	if (own ? giver->actionPoints().current() < cost : !BothMayPass(*giver, *taker)) return Refused(TacticalStr[NotEnoughPoints]);
	bool packs = false; // one pack or vest for another, which may be of the same kind
	if (put.mode == CoopItemPutMode::Place)
	{
		// Nothing is exchanged that would have no place afterwards.
		if (OBJECTTYPE* const exchanged = ExchangedFor(*taker, part, to))
		{
			packs = LbePlace(to);
			const bool emptied = put.held.count >= source.ubNumberOfObjects;
			const bool bothHands = ItemIsTwoHanded(item) && to == HANDPOS;
			const bool home = emptied && Fits(*giver, *exchanged, from, true) && !(own && bothHands && from == SECONDHANDPOS);
			// How big a pack is with all it holds only shows once it is off: that one may end
			// on the ground.
			if (!home && !(emptied && LbePlace(to)) && FreePlace(*taker, *exchanged, to, !bothHands) == NO_SLOT)
				return Refused(L"There is no room for what you would take out.");
		}
	}

	Wake(*giver);
	SelectedMerc selected(*giver);
	Worn givers(*giver), takers(*taker);
	const PackButton giversPack(*giver), takersPack(*taker);
	if (from == BPACKPOCKPOS && UsingNewInventorySystem() && !BackpackMoves(*giver, true)) return Said(false);
	const std::uint32_t before = MarkOf(target, false);
	CoopItemNextHeld next;
	bool onGround = false, changed = false, outOfPoints = false;
	{
		Lifted held(*giver, put.held);
		if (!held.lift()) return Stale();
		const std::uint32_t lifted = MarkOf(held.object, false);
		switch (put.mode)
		{
			case CoopItemPutMode::Place:
				if (to == BPACKPOCKPOS && UsingNewInventorySystem() && !BackpackMoves(*taker, false)) outOfPoints = true;
				else (void)PlaceObject(taker, static_cast<INT8>(to), &held.object);
				break;
			case CoopItemPutMode::Join: CleanUpStack(&target, &held.object); break;
			case CoopItemPutMode::Attach: AttachToEach(*taker, target, held.object, outOfPoints); break;
			case CoopItemPutMode::Merge: (void)target.AttachObject(giver, &held.object, FALSE); break;
			case CoopItemPutMode::Count: break;
		}
		changed = MarkOf(target, false) != before || MarkOf(held.object, false) != lifted;
		// The rest goes back; whatever else is on the cursor now came out of the slot.
		next = (held.object.usItem == item && !packs) || !changed ? held.putBack() : held.putAway(*taker);
		onGround = held.onGround;
	}
	if (changed)
	{
		if (own && put.mode == CoopItemPutMode::Place) giver->actionPoints().current() -= static_cast<INT16>(cost);
		else if (!own && put.mode == CoopItemPutMode::Place)
		{
			ChargePass(*giver, *taker, 2);
			ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, pMessageStrings[PassedToMerc], ShortItemNames[item], taker->identity().name());
		}
	}
	givers.complete();
	if (!own) takers.complete();
	if (!changed) return outOfPoints ? Refused(TacticalStr[NotEnoughPoints]) : Refused(put.mode == CoopItemPutMode::Place ? DoesNotFit : nullptr);
	return MakeCoopBookAnswer(CoopBookOutcome::Applied, onGround ? L"Something found no room, and lies on the ground." :
		outOfPoints ? TacticalStr[NotEnoughPoints] : nullptr, CoopItemHolds(next) | (onGround ? CoopItemOnGround : 0));
}

// ---- into the world ----

bool Busy(TacticalActor& merc)
{
	return SelectedGuyInBusyAnimation() || merc.pendingItem().hasObject() || merc.pendingAction().active() ||
		(merc.status().flags() & SOLDIER_ENGAGEDINACTION) != 0;
}

INT16 CatchHeight(const TacticalActor& person)
{
	if (person.position().level() > 0) return 0;
	switch (gAnimControl[person.animationPlayback().state()].ubHeight)
	{
		case ANIM_STAND: return 150;
		case ANIM_CROUCH: return 80;
		default: return 10;
	}
}

// Stock turns the two to each other, and they hand it over.
void FaceEachOther(TacticalActor& giver, TacticalActor& taker)
{
	const UINT8 towards = static_cast<UINT8>(GetDirectionFromGridNo(giver.position().gridNo(), &taker));
	(void)TacticalActorRouteExecution::stopAt(taker, taker.position().gridNo(), taker.position().direction());
	const auto turn = [](TacticalActor& merc, UINT8 direction) {
		if (TacticalActorMobility::inWater(merc)) return;
		(void)TacticalActorOrientation::setDesiredDirection(merc, direction);
		merc.animationActivity().turningUntilDone() = TRUE;
		if (gAnimControl[merc.animationPlayback().state()].ubEndHeight == ANIM_STAND)
			merc.animationIntent().pendingAnimation() = PASS_OBJECT;
	};
	turn(taker, towards);
	turn(giver, gOppositeDirection[towards]);
}

CoopBookAnswer Give(TacticalActor& giver, TacticalActor& person, const CoopHeldItem& part)
{
	if (IsJa2TacticalCombatActive()) return Refused(L"Not in the middle of a fight.");
	if (gfInTalkPanel || DedicatedCoopConversationStarting() || (person.status().flags() & SOLDIER_ENGAGEDINACTION) != 0) return NotNow();
	if (person.roster().team() == gbPlayerNum || person.position().level() != giver.position().level()) return Refused();
	// Handed to a dealer, it lies on the table of their shop, which has one customer at a time.
	if (DedicatedCoopShopKeeps(GetJa2TacticalEntityId(person))) return Refused(L"They are busy with a customer.");
	if (!EnoughPoints(&giver, static_cast<INT16>(GetAPsToGiveItem(&giver, person.position().gridNo())), 0, FALSE))
		return Refused(TacticalStr[NotEnoughPoints]);
	Worn worn(giver);
	{
		Lifted held(giver, part);
		if (!held.lift()) return Stale();
		// The merc walks there with it. A walk that ends early brings it back
		// (EndInterruptedDedicatedCoopGifts), and so does an answer of no.
		SoldierGiveItem(&giver, &person, &held.object, NO_SLOT);
		if (giver.pendingAction().action() != MERC_GIVEITEM || !giver.pendingItem().hasObject())
		{
			giver.pendingAction().clearAction();
			giver.status().flags() &= ~SOLDIER_ENGAGEDINACTION;
			person.status().flags() &= ~SOLDIER_ENGAGEDINACTION;
			return Refused(TacticalStr[PathBlocked]);
		}
		held.gone();
	}
	worn.complete();
	return MakeCoopBookAnswer(CoopBookOutcome::Applied);
}

CoopBookAnswer Pass(TacticalActor& giver, TacticalActor& taker, const CoopHeldItem& part)
{
	if (!EnoughPoints(&taker, 3, 0, FALSE) || !EnoughPoints(&giver, 3, 0, FALSE)) return Refused(TacticalStr[NotEnoughPoints]);
	if (!SoldierTo3DLocationLineOfSightTest(&taker, giver.position().gridNo(), giver.position().level(), 3, TRUE, CALC_FROM_ALL_DIRS))
		return Refused(TacticalStr[PathBlocked]);
	Worn givers(giver), takers(taker);
	bool passed = false, onGround = false;
	CoopItemNextHeld next;
	UINT16 item = NOTHING;
	{
		Lifted held(giver, part);
		if (!held.lift()) return Stale();
		item = held.object.usItem;
		const std::uint32_t lifted = MarkOf(held.object, false);
		(void)AutoPlaceObject(&taker, &held.object, TRUE);
		passed = MarkOf(held.object, false) != lifted;
		next = held.putBack();
		onGround = held.onGround;
	}
	givers.complete();
	takers.complete();
	if (!passed) return Refused(Filled(pMessageStrings[NoRoomToPass], ShortItemNames[item], taker.identity().name()));
	DeductPoints(&taker, 3, 0, UNTRIGGERED_INTERRUPT);
	DeductPoints(&giver, 3, 0, UNTRIGGERED_INTERRUPT);
	ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, pMessageStrings[PassedToMerc], ShortItemNames[item], taker.identity().name());
	FaceEachOther(giver, taker);
	return MakeCoopBookAnswer(CoopBookOutcome::Applied, nullptr, CoopItemHolds(next) | (onGround ? CoopItemOnGround : 0));
}

CoopBookAnswer LayDown(TacticalActor& giver, const CoopHeldItem& part, INT32 tile)
{
	const INT16 cost = GetBasicAPsToPickupItem(&giver);
	if (!EnoughPoints(&giver, cost, 0, FALSE)) return Refused(TacticalStr[NotEnoughPoints]);
	const INT8 level = static_cast<INT8>(giver.position().level());
	// Stock puts it on the tile beside when nobody could stand there (a table, a crate) or
	// when it is one step away, else at the merc's feet.
	if (tile != giver.position().gridNo() && NewOKDestination(&giver, tile, FALSE, level) &&
		FindBestPath(&giver, tile, level, WALKING, NO_COPYROUTE, 0) != 1) tile = giver.position().gridNo();
	Worn worn(giver);
	{
		Lifted held(giver, part);
		if (!held.lift()) return Stale();
		if (!ToGround(giver, held.object, tile)) return Refused(SinksThere);
	}
	NotifySoldiersToLookforItems();
	DeductPoints(&giver, cost, 0);
	worn.complete();
	return MakeCoopBookAnswer(CoopBookOutcome::Applied);
}

CoopBookAnswer Throw(TacticalActor& giver, TacticalActor* catcher, const CoopHeldItem& part, INT32 tile, UINT8 level)
{
	if (!EnoughPoints(&giver, APBPConstants[AP_TOSS_ITEM], 0, FALSE)) return Refused(TacticalStr[NotEnoughPoints]);
	if (catcher && !SoldierCanSeeCatchComing(catcher, giver.position().gridNo())) catcher = nullptr;
	const INT16 height = static_cast<INT16>(level * 256 + (catcher ? CatchHeight(*catcher) : 0));
	OBJECTTYPE copy = PartOf(giver.inventory()[part.place], part);
	INT32 lands = NOWHERE;
	INT8 landsLevel = 0;
	if (!CalculateLaunchItemChanceToGetThrough(&giver, &copy, tile, level, height, &lands, FALSE, &landsLevel, TRUE))
		return Refused(TacticalStr[CantThrowThere]);
	Worn worn(giver);
	{
		Lifted held(giver, part);
		if (!held.lift()) return Stale();
		giver.animationActivity().turningCostWaived() = TRUE;
		if (catcher)
		{
			(void)TacticalActorRouteExecution::settleIntoStationaryStance(*catcher);
			(void)TacticalActorOrientation::setDesiredDirection(*catcher,
				static_cast<UINT8>(GetDirectionFromGridNo(giver.position().gridNo(), catcher)));
		}
		(void)TacticalActorOrientation::setDesiredDirection(giver, static_cast<UINT8>(GetDirectionFromGridNo(tile, &giver)));
		giver.animationActivity().turningUntilDone() = TRUE;
		CalculateLaunchItemParamsForThrow(&giver, tile, level, height, &held.object, 100,
			catcher ? THROW_TARGET_MERC_CATCH : NO_THROW_ACTION, catcher ? static_cast<UINT32>(catcher->identity().id().i) : 0,
			held.object.usItem);
		if (!giver.pendingItem().readyToThrow())
		{
			giver.pendingItem().clearThrowTransaction();
			return Refused(TacticalStr[CantThrowThere]);
		}
		held.gone();
	}
	giver.runtime().pendingAction.grenadeItem = 0;
	HandleSoldierThrowItem(&giver, tile);
	worn.complete();
	return MakeCoopBookAnswer(CoopBookOutcome::Applied);
}

// HandleItemPointerClick, for whom and where the player clicked.
CoopBookAnswer Hand(const CoopBookView& view, const CoopItemHand& hand)
{
	CoopBookAnswer answer;
	TacticalActor* const giver = Ready(view, hand.held.merc, answer);
	if (!giver) return answer;
	if (AM_A_ROBOT(giver) || TacticalActorMobility::inDeepWater(*giver)) return Refused();
	Wake(*giver);
	SelectedMerc selected(*giver, hand.level);
	if (Busy(*giver)) return NotNow();
	const int from = hand.held.place;
	const OBJECTTYPE& source = giver->inventory()[from];
	if (!Seen(source, hand.held.mark) || hand.held.count > source.ubNumberOfObjects) return Stale();
	if (PackClosed(*giver, from)) return Refused(PackIsClosed);
	if (HandleNailsVestFetish(giver, static_cast<UINT32>(from), NOTHING)) return Said(false);

	INT32 tile = hand.tile;
	UINT8 level = hand.level;
	TacticalActor* person = nullptr;
	if (hand.person.valid())
	{
		person = ResolveJa2TacticalEntity(hand.person);
		if (!person || !person->roster().active() || !person->roster().inSector() || person->vitals().health() <= 0 ||
			(person->roster().team() != gbPlayerNum && person->awareness().visibility() == -1)) return Stale();
		if (person->animationPlayback().state() < NUMANIMATIONSTATES &&
			(gAnimControl[person->animationPlayback().state()].uiFlags & ANIM_MOVING) != 0) return NotNow();
		tile = person->position().gridNo();
		level = static_cast<UINT8>(person->position().level());
	}
	if (TileIsOutOfBounds(tile)) return Refused(TacticalStr[PathBlocked]);
	const PackButton pack(*giver);
	if (from == BPACKPOCKPOS && UsingNewInventorySystem() && !BackpackMoves(*giver, true)) return Said(false);

	const bool ours = person && person->roster().team() == gbPlayerNum && !AM_AN_EPC(person) &&
		(gGameExternalOptions.fVehicleInventory || !(person->status().flags() & SOLDIER_VEHICLE));
	if (person && !ours && IsValidTalkableNPC(person->identity().id(), TRUE, FALSE, TRUE))
	{
		// The robot takes ammunition and parts by an order of its own.
		if (AM_A_ROBOT(person)) return Refused();
		return Give(*giver, *person, hand.held);
	}
	const INT16 away = PythSpacesAway(giver->position().gridNo(), tile);
	if (ours && person != giver && away <= PASSING_ITEM_DISTANCE_OKLIFE) return Pass(*giver, *person, hand.held);
	// Beside the merc it is laid down on the merc's own level, whichever one the player looks at.
	if (away <= 1 && (!person || person == giver)) return LayDown(*giver, hand.held, tile);
	return Throw(*giver, ours && person->vitals().health() >= OKLIFE && !(person->status().flags() & SOLDIER_VEHICLE) ? person : nullptr,
		hand.held, tile, level);
}

// SMInvClickCamoCallback: the merc of the panel eats it, puts it on or is treated with it.
CoopBookAnswer Use(const CoopBookView& view, const CoopItemUse& use)
{
	CoopBookAnswer answer;
	TacticalActor* const giver = Ready(view, use.held.merc, answer);
	if (!giver) return answer;
	TacticalActor* const taker = use.on == use.held.merc ? giver : view.controls(use.on) ? OfTheTeam(use.on) : nullptr;
	if (!taker || AM_A_ROBOT(taker) || taker->vitals().health() < CONSCIOUSNESS) return Refused(TacticalStr[CantDoThat]);
	const int from = use.held.place;
	const OBJECTTYPE& source = giver->inventory()[from];
	if (!Seen(source, use.held.mark) || use.held.count > source.ubNumberOfObjects) return Stale();
	if (PackClosed(*giver, from)) return Refused(PackIsClosed);
	if (!Reaches(*giver, *taker)) return Refused(Filled(TacticalStr[TooFarAway], taker->identity().name()));
	Wake(*giver);
	SelectedMerc selected(*taker);
	Worn givers(*giver);
	CoopItemNextHeld next;
	bool onGround = false;
	int used = FALSE;
	{
		Lifted held(*giver, use.held);
		if (!held.lift()) return Stale();
		used = ApplyConsumable(taker, &held.object, FALSE, TRUE);
		// An empty tube or jar may be left, which is another item.
		next = held.putBack();
		onGround = held.onGround;
	}
	givers.complete();
	// 2: too few points, which stock says itself.
	if (used == FALSE) return Refused(TacticalStr[CantDoThat]);
	if (used == 2) return Said(false);
	return MakeCoopBookAnswer(CoopBookOutcome::Applied, nullptr, CoopItemHolds(next) | (onGround ? CoopItemOnGround : 0));
}

// ---- keys ----

// The mercs of this player stock's team keys reach.
template <class Run>
void ForMercs(const CoopBookView& view, Run&& run)
{
	for (const TacticalEntityId& id : view.mercs)
	{
		TacticalActor* const merc = OfTheTeam(id);
		if (merc && OK_CONTROLLABLE_MERC(merc) && !AM_A_ROBOT(merc)) run(*merc);
	}
}

void SwapEverybodysGoggles(const CoopBookView& view, const TacticalActor& leader, bool sameWay)
{
	const bool everybody = gGameExternalOptions.fGoggleSwapAffectsAllMercsInSector != FALSE;
	const auto squad = [&](const TacticalActor& merc) { return merc.assignment().current() == leader.assignment().current(); };
	bool found = false;
	BOOLEAN toNight = NightTime();
	if (sameWay)
		// The first of the squad who wears any decides for all.
		ForMercs(view, [&](TacticalActor& merc) {
			const OBJECTTYPE& first = merc.inventory()[HEAD1POS];
			const OBJECTTYPE& second = merc.inventory()[HEAD2POS];
			if (found || !squad(merc) || (!first.exists() && !second.exists())) return;
			found = true;
			toNight = Item[first.usItem].brightlightvisionrangebonus > 0 || Item[second.usItem].brightlightvisionrangebonus > 0;
		});
	ForMercs(view, [&](TacticalActor& merc) {
		if (!everybody && !squad(merc)) return;
		if (sameWay) SwapGogglesUniformly(&merc, toNight);
		else SwapGoggles(&merc);
		RefreshSoldierMorale(&merc);
	});
}

CoopBookAnswer DropHand(TacticalActor& merc)
{
	OBJECTTYPE& hand = merc.inventory()[HANDPOS];
	if (!hand.exists()) return Refused();
	if (Busy(merc)) return NotNow();
	const INT16 cost = UsingInventoryCostsAPSystem()
		? static_cast<INT16>(GetInvMovementCost(&hand, HANDPOS, HANDPOS) + GetBasicAPsToPickupItem(&merc)) : INT16(0);
	if (cost && !EnoughPoints(&merc, cost, 0, FALSE)) return Refused(TacticalStr[NotEnoughPoints]);
	Worn worn(merc);
	if (!ToGround(merc, hand, merc.position().gridNo())) return Refused(SinksThere);
	if (cost) DeductPoints(&merc, cost, 0);
	NotifySoldiersToLookforItems();
	worn.complete();
	return MakeCoopBookAnswer(CoopBookOutcome::Applied);
}

CoopBookAnswer DropAll(TacticalActor& merc)
{
	if (gTacticalStatus.fEnemyInSector) return Refused(EnemiesHere);
	if (Busy(merc)) return NotNow();
	Worn worn(merc);
	for (int slot = BODYPOSFINAL; slot < NUM_INV_SLOTS; ++slot)
	{
		OBJECTTYPE& object = merc.inventory()[slot];
		if (!object.exists()) continue;
		(void)ToGround(merc, object, merc.position().gridNo());
	}
	NotifySoldiersToLookforItems();
	worn.complete();
	return MakeCoopBookAnswer(CoopBookOutcome::Applied);
}

CoopBookAnswer Press(const CoopBookView& view, const CoopItemKeyOrder& order)
{
	CoopBookAnswer answer;
	TacticalActor* const merc = Ready(view, order.merc, answer);
	if (!merc) return answer;
	if (AM_A_ROBOT(merc)) return Refused();
	Wake(*merc);
	SelectedMerc selected(*merc);
	switch (order.key)
	{
		case CoopItemKey::DropHand: return DropHand(*merc);
		case CoopItemKey::DropAll: return DropAll(*merc);
		case CoopItemKey::Hands:
			HandleTBSwapHands();
			return MakeCoopBookAnswer(CoopBookOutcome::Applied);
		case CoopItemKey::Sling:
		case CoopItemKey::Knife:
		case CoopItemKey::Sidearm:
			// Stock says itself how many points are missing, and nothing when there is no weapon.
			return Said(TacticalActorEquipment::switchWeapon(*merc, order.key == CoopItemKey::Knife, order.key == CoopItemKey::Sidearm));
		case CoopItemKey::Stow:
		case CoopItemKey::Draw:
		{
			if (!UsingNewInventorySystem()) return Refused(TacticalStr[OnlyNewInventory]);
			if (order.what >= static_cast<std::int32_t>(MAXITEMS)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
			// Whoever has only one good arm keeps in it what finds no pocket, and stock would
			// lay the new thing over it.
			if (order.key == CoopItemKey::Draw && merc->inventory()[HANDPOS].exists() && gGameExternalOptions.fDisease &&
				gGameExternalOptions.fDiseaseSevereLimitations &&
				TacticalActorDisease::hasOutbreakProperty(*merc, DISEASE_PROPERTY_LIMITED_USE_ARMS))
				return Refused(TacticalStr[NoFreeHand]);
			Worn worn(*merc);
			if (order.key == CoopItemKey::Stow) HandleTacticalStoreInvItem();
			else HandleTacticalTakeInvItem(order.what);
			worn.complete();
			return Said(true);
		}
		case CoopItemKey::Goggles:
		case CoopItemKey::DayNight:
			SwapEverybodysGoggles(view, *merc, order.key == CoopItemKey::DayNight);
			return MakeCoopBookAnswer(CoopBookOutcome::Applied);
		case CoopItemKey::GasMasks:
			ForMercs(view, [](TacticalActor& each) { if (each.vitals().health() >= OKLIFE) (void)WearGasMaskIfAvailable(&each); });
			return MakeCoopBookAnswer(CoopBookOutcome::Applied);
		case CoopItemKey::Count: break;
	}
	return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
}

// ---- the backpack ----

bool HasPack(TacticalActor& merc) { return merc.inventory()[BPACKPOCKPOS].exists(); }

// BtnDropPackCallback for one merc.
bool PressPackButton(TacticalActor& merc)
{
	Worn worn(merc);
	bool done = false;
	if (HasPack(merc) && !merc.inventory().dropPackFlag()) done = ChangeDropPackStatus(&merc, TRUE) != FALSE;
	else if (!HasPack(merc) && merc.inventory().dropPackFlag()) done = ChangeDropPackStatus(&merc, FALSE) != FALSE;
	worn.complete();
	return done;
}

// HandleTBDropBackpacks and HandleTBPickUpBackpacks, for this player's mercs.
bool MoveAllPacks(const CoopBookView& view, bool drop)
{
	bool any = false;
	ForMercs(view, [&](TacticalActor& merc) {
		if (!OK_INTERRUPT_MERC((&merc)) || !EnoughPoints(&merc, APBPConstants[AP_BACK_PACK], APBPConstants[BP_BACK_PACK], FALSE) ||
			merc.assignment().current() >= ON_DUTY || HasPack(merc) != drop || (merc.inventory().dropPackFlag() != FALSE) == drop) return;
		Worn worn(merc);
		if (ChangeDropPackStatus(&merc, drop ? TRUE : FALSE))
		{
			any = true;
			ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, NewInvMessage[drop ? DropsBackpack : PicksUpBackpack], merc.GetName());
		}
		worn.complete();
	});
	return any;
}

CoopBookAnswer Pack(const CoopBookView& view, const CoopPackOrder& order)
{
	CoopBookAnswer answer;
	TacticalActor* const merc = Ready(view, order.merc, answer);
	if (!merc) return answer;
	if (!UsingNewInventorySystem()) return Refused(TacticalStr[OnlyNewInventory]);
	Wake(*merc);
	SelectedMerc selected(*merc);
	switch (order.act)
	{
		case CoopPackAct::Button:
		{
			if (!order.squad) return AM_A_ROBOT(merc) ? Refused() : Said(PressPackButton(*merc));
			bool any = false;
			ForMercs(view, [&](TacticalActor& each) {
				if (each.assignment().current() == merc->assignment().current()) any = PressPackButton(each) || any;
			});
			return Said(any);
		}
		case CoopPackAct::Zipper:
			// BtnZipperCallback.
			if (merc->inventory().zipperFlag()) return Said(ChangeZipperStatus(merc, FALSE) != FALSE);
			if (!IsJa2TacticalCombatActive()) return Refused(NewInvMessage[ZipperOnlyInCombat]);
			if (!HasPack(*merc)) return Refused();
			return Said(ChangeZipperStatus(merc, TRUE) != FALSE);
		case CoopPackAct::Everyone:
		{
			bool onGround = false;
			ForMercs(view, [&](TacticalActor& each) { onGround = onGround || each.inventory().dropPackFlag(); });
			return Said(MoveAllPacks(view, !onGround));
		}
		case CoopPackAct::AllDrop: return Said(MoveAllPacks(view, true));
		case CoopPackAct::AllTake: return Said(MoveAllPacks(view, false));
		case CoopPackAct::Count: break;
	}
	return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
}

// ---- everything in the sector ----

// HandleAllReachAbleItemsInTheSector looks from one of these, and stops the game without.
bool MapHasAnEntrance()
{
	return gMapInformation.sCenterGridNo != -1 || gMapInformation.sNorthGridNo != -1 || gMapInformation.sEastGridNo != -1 ||
		gMapInformation.sSouthGridNo != -1 || gMapInformation.sWestGridNo != -1;
}

CoopBookAnswer Arrange(const CoopBookView& view, const CoopSectorItemsOrder& order)
{
	CoopBookAnswer answer;
	TacticalActor* const merc = Ready(view, order.merc, answer);
	if (!merc) return answer;
	if (gTacticalStatus.fEnemyInSector || IsJa2TacticalCombatActive()) return Refused(EnemiesHere);
	if (!MapHasAnEntrance()) return Refused();
	SelectedMerc selected(*merc);
	const auto done = [] {
		ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, pImpButtonText[DoneWord]);
		return Said(true);
	};
	switch (order.act)
	{
		case CoopSectorItemsAct::Gather:
			HandleTacticalMoveItems();
			return MakeCoopBookAnswer(CoopBookOutcome::Applied);
		case CoopSectorItemsAct::SortAmmo:
			StackAndSort(TRUE);
			return done();
		case CoopSectorItemsAct::Merge:
			StackAndSort(FALSE);
			return MakeCoopBookAnswer(CoopBookOutcome::Applied);
		// Stock says Done itself at the end of the next ones.
		case CoopSectorItemsAct::Separate:
			SeperateItems();
			return Said(true);
		case CoopSectorItemsAct::SeparateSort:
			if (UsingNewInventorySystem()) (void)MoveAllPacks(view, false);
			SeperateItems();
			StackAndSort(TRUE);
			return Said(true);
		case CoopSectorItemsAct::Organize:
			SeperateItems();
			StackAndSort(FALSE);
			return Said(true);
		case CoopSectorItemsAct::Crates:
		case CoopSectorItemsAct::Boxes:
			HandleAllReachAbleItemsInTheSector(gWorldSectorX, gWorldSectorY, gbWorldSectorZ);
			HandleTacticalAmmoCrates(order.act == CoopSectorItemsAct::Crates ? AMMO_CRATE : AMMO_BOX);
			return Said(true);
		case CoopSectorItemsAct::Count: break;
	}
	return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
}

template <class Order, bool (*Read)(const std::vector<std::uint8_t>&, Order&) noexcept,
	CoopBookAnswer (*Run)(const CoopBookView&, const Order&)>
CoopBookAnswer Handle(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded([&] {
		Order wanted;
		if (!Read(order.bytes, wanted)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		return Run(view, wanted);
	});
}
}

CoopBookAnswer PutDedicatedCoopItem(const CoopBookView& view, const CoopBookOrder& order)
{
	return Handle<CoopItemPut, &ReadCoopItemPut, &Put>(view, order);
}
CoopBookAnswer HandDedicatedCoopItem(const CoopBookView& view, const CoopBookOrder& order)
{
	return Handle<CoopItemHand, &ReadCoopItemHand, &Hand>(view, order);
}
CoopBookAnswer UseDedicatedCoopItem(const CoopBookView& view, const CoopBookOrder& order)
{
	return Handle<CoopItemUse, &ReadCoopItemUse, &Use>(view, order);
}
CoopBookAnswer PressDedicatedCoopItemKey(const CoopBookView& view, const CoopBookOrder& order)
{
	return Handle<CoopItemKeyOrder, &ReadCoopItemKey, &Press>(view, order);
}
CoopBookAnswer HandleDedicatedCoopPacks(const CoopBookView& view, const CoopBookOrder& order)
{
	return Handle<CoopPackOrder, &ReadCoopPackOrder, &Pack>(view, order);
}
CoopBookAnswer ArrangeDedicatedCoopSectorItems(const CoopBookView& view, const CoopBookOrder& order)
{
	return Handle<CoopSectorItemsOrder, &ReadCoopSectorItemsOrder, &Arrange>(view, order);
}

// Ctrl on a pocket with nothing in hand: the stack in order, the fuller ones first.
CoopBookAnswer TidyDedicatedCoopItem(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded([&] {
		CoopItemTidy tidy;
		if (!ReadCoopItemTidy(order.bytes, tidy)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		CoopBookAnswer answer;
		TacticalActor* const merc = Ready(view, tidy.merc, answer);
		if (!merc) return answer;
		OBJECTTYPE& stack = merc->inventory()[tidy.place];
		if (!Seen(stack, tidy.mark)) return Stale();
		if (PackClosed(*merc, tidy.place)) return Refused(PackIsClosed);
		if (HandleNailsVestFetish(merc, tidy.place, NOTHING)) return Said(false);
		CleanUpStack(&stack, nullptr);
		return MakeCoopBookAnswer(CoopBookOutcome::Applied);
	});
}
