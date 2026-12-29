#include "CoopClientItemBox.h"

#include "CoopClientAskBox.h"
#include "CoopClientMercRecords.h"
#include "CoopItemRecords.h"
#include "FullEngineCoopClientHandItemBox.h"

#include "Animation Control.h"
#include "english.h"
#include "FileMan.h"
#include "gameloop.h"
#include "GameSettings.h"
#include "input.h"
#include "Interface Items.h"
#include "Interface Panels.h"
#include "Interface.h"
// It needs the types of Interface Items.h.
#include "Interface Enhanced.h"
#include "Item Types.h"
#include "ItemBoxActions.h"
#include "ItemBoxHost.h"
#include "Items.h"
#include "Keys.h"
#include "Map Screen Interface.h"
#include "message.h"
#include "mousesystem.h"
#include "Overhead.h"
#include "Points.h"
#include "PopUpBox.h"
#include "popup_class.h"
#include "Quests.h"
#include "renderworld.h"
#include "screenids.h"
#include "ScreenMessageObserver.h"
#include "SoldierRepository.h"
#include "TacticalActor.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "Weapons.h"
#include "World Items.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <deque>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

// Stock keeps these to its own files.
extern BOOLEAN gfAddingMoneyToMercFromPlayersAccount;
extern BOOLEAN gfItemDescObjectIsAttachment;
extern BOOLEAN gfItemDescTransformPopupVisible;
extern INT32 giInvDescTabButton[3];
extern INT32 giItemDescAmmoButton;
extern UINT32 guiMoneyButtonBtn[];
extern INT16 ITEMDESC_HEIGHT;
extern INT16 ITEMDESC_START_X;
extern INT16 ITEMDESC_START_Y;
extern INT16 ITEMDESC_WIDTH;
extern MOUSE_REGION gInvDesc;
extern MOUSE_REGION gItemDescAttachmentRegions[];
extern MOUSE_REGION gItemPopupRegions[];
extern MOUSE_REGION gKeyRingRegions[];
constexpr int KeyRingCells = 28; // NUMBER_KEYS_ON_KEYRING there
extern OBJECTTYPE* gpItemDescObject;
extern OBJECTTYPE* gpItemDescOrigAttachmentObject;
extern OBJECTTYPE* gpItemDescPrevObject;
extern OBJECTTYPE* gpItemPopupObject;
extern POPUP* gItemDescTransformPopup;
extern REMOVE_MONEY gRemoveMoney;
extern int SM_ITEMDESC_START_X;
extern int SM_ITEMDESC_START_Y;
extern int INV_REGION_Y;
extern int PLAYER_INFO_Y;
extern BOOLEAN FindTransformation(UINT16 usItem, TransformInfoStruct** pTransformation, BOOLEAN fTactical);
extern BOOLEAN FindFlashlightTransformation(UINT16 usItem, TransformInfoStruct** pTransformation);
extern BOOLEAN FindLaserTransformation(UINT16 usItem, TransformInfoStruct** pTransformation);
extern BOOLEAN FindScopeTransformation(UINT16 usItem, TransformInfoStruct** pTransformation);
extern BOOLEAN FindStockTransformation(UINT16 usItem, TransformInfoStruct** pTransformation);

namespace
{
using CoopSession::CoopItem;
using CoopSession::CoopItemPocket;
using CoopSession::CoopMercItems;
using Act = ItemBoxAct;
using Wish = CoopClientItemBoxWish;
using Place = CoopClientItemBoxScreen;

enum class Shows : std::uint8_t { Nothing, Box, Stack, Ring };
enum class Asks : std::uint8_t { Nothing, Permanent, Merge, WholeStack, Disarm, TooMuchMoney, Bomb };
// What a click asked for, done when stock's mouse is through: it goes on with the region
// it is in.
enum class Later : std::uint8_t { Nothing, Close, StackCellBox, KeyBox, Ring };

struct State
{
	CoopClientItemBoxWords words;
	Shows shows = Shows::Nothing;
	CoopClientItemBoxThing thing;
	// What the server told, and what stock works on.
	CoopItem record;
	OBJECTTYPE copy;
	// The one of the stack in the popup that hangs on the cursor.
	int lifted = -1;
	// This player asked for a change: the item may be another one after it.
	bool asked = false;
	// The money box of the account: how much is in it.
	std::uint32_t (*account)() = nullptr;
	std::uint32_t balance = 0;
	// The place of the ring whose key has its box open.
	int keyPlace = -1;
	KEY_ON_RING key{};

	TacticalEntityId panel{};
	CoopClientItemBoxHeld held;
	CoopItem heldRecord;
	OBJECTTYPE heldCopy;

	std::deque<Wish> wishes;
	Later later = Later::Nothing;
	UINT32 which = 0;
	bool shift = false;

	Asks asks = Asks::Nothing;
	Wish answer;
	HandItemQuestion bomb = HandItemQuestion::None;
	std::int32_t pressed = -1;
	CoopClientAskBox box;
	bool boxDrawn = false, bombDrawn = false;

	bool menu = false;
	bool changed = false;
};

State& Box()
{
	static State* const state = new State;
	return *state;
}

bool Exists(const char* file)
{
	SGPFILENAME name{};
	std::snprintf(name, sizeof(name), "%s", file);
	return GraphicFileExists(name) != FALSE;
}

// Stock asks for no permission: a picture that is missing would leave its box half made.
bool PicturesExist(Place place)
{
	static std::array<signed char, 2> known{-1, -1};
	signed char& here = known[static_cast<std::size_t>(place)];
	if (here >= 0) return here != 0;
	here = 0;
	const auto all = [](std::initializer_list<const char*> files) {
		for (const char* const file : files)
			if (!Exists((std::string("INTERFACE\\") + file).c_str()))
			{
				std::fprintf(stderr, "[co-op client] stock's picture %s is missing: no item box\n", file);
				return false;
			}
		return true;
	};
	if (!all({"infobox_interface.sti", "iteminfoc.STI", "bullet.STI", "ATTACHMENT_SLOT.STI", "INFOBOX_Transform_Icon.STI",
			"infobox.sti", "info_bil.sti", "extra_inventory.STI", "popup.sti", "popupbackground.pcx"}) ||
		(UsingNewInventorySystem() && !all({"infobox_background.sti"})) ||
		(place == Place::Map && !all({"itemdescdonebutton.sti"}))) return false;
	if (UsingEDBSystem() > 0 &&
		(!all({"ItemInfoWeaponIcons.STI", "ItemInfoAmmoIcons.STI", "ItemInfoExplosiveIcons.STI", "ItemInfoArmorIcons.STI",
			"ItemInfoSecondaryIcons.STI", "ItemInfoAdvancedIcons.STI", "ItemInfoWH40KIcons.STI", "iteminfoadvancedbutton.sti"}) ||
		!all({place == Place::Map ? "iteminfotabbutton.sti" : "iteminfotacticaltabbutton.sti"}))) return false;
	here = 1;
	return true;
}

const CoopItem* PocketOf(TacticalEntityId merc, std::uint8_t slot) noexcept
{
	const CoopMercItems* const items = CoopClientMercItems(merc);
	if (!items) return nullptr;
	for (const CoopItemPocket& pocket : items->slots)
		if (pocket.place == slot) return pocket.item.exists() ? &pocket.item : nullptr;
	return nullptr;
}

const CoopItem* Newest(const State& state)
{
	if (state.thing.slot != NoItemBoxSlot) return PocketOf(state.thing.merc, state.thing.slot);
	const CoopItem* const item = state.thing.find ? state.thing.find() : nullptr;
	return item && item->exists() ? item : nullptr;
}

SoldierID OwnerOf(TacticalEntityId merc) { return SoldierID{merc.slot}; }

// The panel of the battle keeps the list stock finds its mercs in, and takes it away
// with it. Another screen's box puts its own merc there.
void PutIntoDirectory(TacticalEntityId merc, Place place)
{
	auto& repository = GetJa2SoldierRepository();
	if (place != Place::Map || !merc.valid() || merc.slot >= repository.capacity() || ResolveJa2TacticalEntity(merc)) return;
	const TacticalActor* const soldier = repository.resolve(merc.slot);
	if (soldier && soldier->roster().active() && soldier->identity().incarnation() == merc.incarnation)
		(void)GetJa2TacticalEntityDirectory().activate(merc);
}

// The place of the attachment whose own box is open, -1 for the item itself.
int Inside(State& state)
{
	if (!gfItemDescObjectIsAttachment || !state.copy.exists() || state.thing.object >= state.copy.ubNumberOfObjects) return -1;
	int place = 0;
	for (const OBJECTTYPE& attachment : state.copy[state.thing.object]->attachments)
	{
		if (&attachment == gpItemDescObject) return place;
		++place;
	}
	return -1;
}

OBJECTTYPE* AttachmentAt(OBJECTTYPE& object, std::uint8_t unit, int place)
{
	if (place < 0 || !object.exists() || unit >= object.ubNumberOfObjects) return nullptr;
	attachmentList& places = object[unit]->attachments;
	if (static_cast<std::size_t>(place) >= places.size()) return nullptr;
	OBJECTTYPE& there = *std::next(places.begin(), place);
	return there.exists() ? &there : nullptr;
}

void Send(State& state, Wish wish)
{
	wish.merc = state.shows == Shows::Nothing && !wish.merc.valid() ? state.panel : wish.merc.valid() ? wish.merc : state.thing.merc;
	if (wish.kind == Wish::Kind::Order) state.asked = true;
	if (state.wishes.size() < 8) state.wishes.push_back(std::move(wish));
}

void Tell(State& state, const wchar_t* words)
{
	Wish wish;
	wish.kind = Wish::Kind::Tell;
	if (words) wish.words = words;
	if (!wish.words.empty()) Send(state, std::move(wish));
}

Wish OrderFor(ItemBoxOrder order, std::uint16_t arrives = 0, std::uint8_t arriving = 0)
{
	Wish wish;
	wish.kind = Wish::Kind::Order;
	wish.order = order;
	wish.arrives = arrives;
	wish.arriving = arrives ? arriving : std::uint8_t{0};
	return wish;
}

// Without stock's pictures for the question nobody can be asked, and nothing happens.
void Ask(State& state, Asks question, Wish answer = {}, HandItemQuestion bomb = HandItemQuestion::None)
{
	if (question != Asks::Bomb && !CoopClientAskBox::ready()) return;
	if (!answer.merc.valid()) answer.merc = state.thing.merc;
	state.asks = question;
	state.answer = std::move(answer);
	state.bomb = bomb;
	state.pressed = -1;
}

void DropQuestion(State& state) noexcept
{
	state.asks = Asks::Nothing;
	state.answer = {};
	state.bomb = HandItemQuestion::None;
	state.pressed = -1;
}

// The box is gone from the screen: nothing of it stays.
void Forget(State& state) noexcept
{
	if (state.shows == Shows::Nothing) return;
	state.shows = Shows::Nothing;
	ReleaseCoopItem(state.copy);
	state.record = {};
	state.thing = {};
	state.lifted = -1;
	state.asked = false;
	state.account = nullptr;
	state.balance = 0;
	state.keyPlace = -1;
	state.later = Later::Nothing;
	state.changed = true;
	if (state.asks != Asks::Merge) DropQuestion(state);
}

// Stock's popup of a pocket, or of a pile in a sector.
bool StackUp() noexcept { return InItemStackPopup() || InSectorStackPopup(); }

void Close(State& state)
{
	if (state.shows == Shows::Nothing)
	{
		// One that did not open leaves nothing for the next one.
		state.thing = {};
		return;
	}
	{
		const CoopClientItemBoxHands hands;
		if (InItemDescriptionBox()) DeleteItemDescriptionBox();
		if (StackUp()) DeleteItemStackPopup();
		if (InKeyRingPopup()) DeleteKeyRingPopup();
	}
	Forget(state);
}

// Stock closes its boxes itself, too.
void NoticeClosed(State& state)
{
	switch (state.shows)
	{
		case Shows::Nothing: return;
		case Shows::Box: if (!InItemDescriptionBox()) Forget(state); return;
		case Shows::Stack: if (!StackUp()) Forget(state); return;
		case Shows::Ring:
			if (!InItemDescriptionBox()) state.keyPlace = -1;
			if (!InKeyRingPopup()) Close(state);
			return;
	}
}

// The copy is in its place: stock's box on it, or on the attachment in the place `inside`.
bool ShowBox(State& state, int inside = -1)
{
	TacticalActor* const soldier = ResolveJa2TacticalEntity(state.thing.merc);
	if (!soldier || !state.copy.exists() || !PicturesExist(state.thing.screen)) return false;
	state.shows = Shows::Box;
	const CoopClientItemBoxHands hands;
	// Stock's first words about attachments stop the game's clock, which is not ours. After a
	// visit to the laptop SetFactTrue leaves the client's copy of the facts alone.
	if (gpItemPointer) gubFact[FACT_ATTACHED_ITEM_BEFORE] = TRUE;
	OBJECTTYPE* const attachment = AttachmentAt(state.copy, state.thing.object, inside);
	if (attachment)
	{
		gpItemDescPrevObject = &state.copy;
		gpItemDescOrigAttachmentObject = attachment;
		gfItemDescObjectIsAttachment = TRUE;
	}
	const bool map = state.thing.screen == Place::Map;
	if (InternalInitItemDescriptionBox(attachment ? attachment : &state.copy, map ? state.thing.x : ITEMDESC_START_X,
			map ? state.thing.y : ITEMDESC_START_Y, attachment ? UINT8{0} : state.thing.object, soldier,
			state.thing.slot == NoItemBoxSlot ? static_cast<UINT8>(NUM_INV_SLOTS) : state.thing.slot))
	{
		state.changed = true;
		return true;
	}
	if (InItemDescriptionBox()) DeleteItemDescriptionBox();
	gpItemDescPrevObject = gpItemDescOrigAttachmentObject = nullptr;
	gfItemDescObjectIsAttachment = FALSE;
	return false;
}

bool OpenBox(State& state, const CoopClientItemBoxThing& thing)
{
	Close(state);
	state.thing = thing;
	PutIntoDirectory(thing.merc, thing.screen);
	const CoopItem* const item = Newest(state);
	if (!item || thing.object >= item->count()) return false;
	if (item->item == MONEY && state.heldCopy.exists() && state.heldCopy.usItem != MONEY)
	{
		Tell(state, state.words.moneyWithHeld);
		return false;
	}
	state.record = *item;
	if (BuildCoopItem(*item, state.copy, OwnerOf(thing.merc)) && ShowBox(state)) return true;
	state.shows = Shows::Box;
	Forget(state);
	return false;
}

// The server told something new about the item: the same box on the new one, on the same
// tab, the same line and the same attachment.
void Renew(State& state, const CoopItem& item)
{
	const int inside = Inside(state);
	const UINT16 before = inside >= 0 && gpItemDescObject ? gpItemDescObject->usItem : UINT16{0};
	const UINT8 page = gubDescBoxPage, general = gubDescGenPage, line = gubDescBoxLine;
	if (state.asks != Asks::Merge) DropQuestion(state);
	{
		const CoopClientItemBoxHands hands;
		DeleteItemDescriptionBox();
	}
	const bool asked = std::exchange(state.asked, false);
	state.record = item;
	if (state.thing.object >= item.count()) state.thing.object = 0;
	if (!BuildCoopItem(item, state.copy, OwnerOf(state.thing.merc))) return Forget(state);
	// An attachment that is another one now has its own box only when this player changed it.
	const OBJECTTYPE* const there = AttachmentAt(state.copy, state.thing.object, inside);
	const bool same = there && (there->usItem == before || asked);
	gubDescBoxPage = page;
	gubDescGenPage = general;
	if (!ShowBox(state, same ? inside : -1)) return Forget(state);
	if (item.item != MONEY) gubDescBoxLine = line;
}

// The stack as the player sees it: without the one that hangs on the cursor.
CoopItem WithoutLifted(const CoopItem& item, int lifted)
{
	CoopItem rest = item;
	if (lifted >= 0 && static_cast<std::size_t>(lifted) < rest.units.size())
		rest.units.erase(rest.units.begin() + lifted);
	return rest;
}

int LiftedFrom(const State& state) noexcept
{
	const bool ours = state.thing.slot == NoItemBoxSlot ? state.held.ofTheBox
		: state.thing.merc == state.panel && state.held.slot == state.thing.slot;
	return ours && state.held.object != AnyItemBoxObject ? state.held.object : -1;
}

bool ShowStack(State& state)
{
	TacticalActor* const soldier = ResolveJa2TacticalEntity(state.thing.merc);
	const CoopItem* const item = Newest(state);
	const bool map = state.thing.screen == Place::Map, pile = state.thing.slot == NoItemBoxSlot;
	if (!soldier || !item || !PicturesExist(state.thing.screen) || (pile && !map)) return false;
	const std::uint8_t slot = state.thing.slot;
	state.record = *item;
	state.lifted = LiftedFrom(state);
	if (!BuildCoopItem(WithoutLifted(*item, state.lifted), state.copy, OwnerOf(state.thing.merc))) return false;
	state.shows = Shows::Stack;
	const CoopClientItemBoxHands hands;
	const auto mapHeight = static_cast<INT16>(SCREEN_HEIGHT - PLAYER_INFO_Y);
	if (pile)
	{
		// MapInvenPoolSlots. The words over the cells come from the same item.
		WORLDITEM there;
		there.object = state.copy;
		if (!InitSectorStackPopup(soldier, &there, 0, static_cast<INT16>(xResOffset), static_cast<INT16>(yResOffset - 10), 261, mapHeight))
			return false;
		gpItemPopupObject = &state.copy;
		state.changed = true;
		return true;
	}
	// Interface Panels.cpp, SMInvClickCallback; on the map MAPInvClickCallback.
	const INT16 width = slot >= BIGPOCKSTART && slot < BIGPOCKFINAL ? 531 : slot >= MEDPOCKSTART && slot < MEDPOCKFINAL ? 412 : 314;
	const INT16 left = static_cast<INT16>((UsingNewInventorySystem() ? 248 : 213) + xResOffset);
	if (!(map ? InitItemStackPopup(soldier, slot, static_cast<INT16>(xResOffset), static_cast<INT16>(INV_REGION_Y), 261, mapHeight)
			: InitItemStackPopup(soldier, slot, left, static_cast<INT16>(INV_INTERFACE_START_Y), width,
				static_cast<INT16>(SCREEN_HEIGHT - INV_INTERFACE_START_Y)))) return false;
	// The popup is on the copy, and so are the words over its cells.
	gpItemPopupObject = &state.copy;
	const int cells = ItemSlotLimit(&soldier->inventory()[slot], slot, soldier);
	for (int cell = 0; cell < cells && cell < state.copy.ubNumberOfObjects; ++cell)
	{
		std::array<CHAR16, 1000> help{};
		GetHelpTextForItem(help.data(), &state.copy, soldier, cell);
		SetRegionFastHelpText(&gItemPopupRegions[cell], help.data());
	}
	state.changed = true;
	return true;
}

bool OpenStack(State& state, CoopClientItemBoxThing thing)
{
	Close(state);
	state.thing = std::move(thing);
	if (ShowStack(state)) return true;
	state.shows = Shows::Stack;
	Forget(state);
	return false;
}

const KEY_ON_RING* RingPlace(const State& state, UINT32 place)
{
	const TacticalActor* const soldier = ResolveJa2TacticalEntity(state.thing.merc);
	return soldier && place < MaximumItemBoxKeyPlaces ? &soldier->keyRing()[static_cast<UINT16>(place)] : nullptr;
}

bool Filled(const KEY_ON_RING* key) noexcept { return key && key->ubNumber != 0 && key->ubKeyID != INVALID_KEY_NUMBER; }

UINT16 ItemOfKey(UINT8 key)
{
	OBJECTTYPE object;
	return CreateKeyObject(&object, 1, key) ? object.usItem : UINT16{0};
}

// What the server hears about the thing in the box.
ItemBoxOrder Order(State& state, Act act)
{
	ItemBoxOrder order;
	const int inside = Inside(state);
	order.act = act;
	order.slot = state.thing.slot;
	order.object = state.thing.object;
	order.inside = inside < 0 ? NoItemBoxPlace : static_cast<std::uint8_t>(inside);
	order.item = gpItemDescObject ? gpItemDescObject->usItem : UINT16{0};
	return order;
}

// What is held is of the very stack the box is on.
bool OutOfTheBox(const State& state) noexcept
{
	return state.held.ofTheBox || (state.held.slot != NoItemBoxSlot && state.held.slot == state.thing.slot);
}

// What stock says while this lives comes to the box, which has it told where the client
// tells everything; stock's own lines would show it a second time.
class StockSays
{
public:
	StockSays()
	{
		Words().clear();
		// None of its answers to a click has this mark.
		SetTacticalMessageFilter(MSG_DIALOG);
		SetScreenFeedbackObserver(&Take);
	}
	~StockSays()
	{
		SetScreenFeedbackObserver(nullptr);
		RemoveTacticalMessageFilter();
	}
	StockSays(const StockSays&) = delete;
	StockSays& operator=(const StockSays&) = delete;
	static const std::wstring& words() { return Words(); }

private:
	static std::wstring& Words()
	{
		static std::wstring* const words = new std::wstring;
		return *words;
	}
	static void Take(const CHAR16* text) { if (text && Words().empty()) Words() = text; }
};

// Stock's own answer whether the held thing goes there, and the two may still become one.
// Where it does not stock says why, and there is nothing to order.
bool GoesThere(State& state, std::uint8_t place)
{
	const UINT16 held = state.heldCopy.usItem;
	std::wstring why;
	bool fits;
	{
		const StockSays stock;
		fits = ItemBoxPlaceTakes(state.copy, state.thing.object, held, place, TRUE) != FALSE;
		why = stock.words();
	}
	if (!why.empty()) Tell(state, why.c_str());
	return fits || why.empty() || ValidMerge(held, state.copy.usItem);
}

void PressAttachment(State& state, UINT32 place)
{
	// Stock takes no click on the places of an attachment's own box.
	if (Inside(state) >= 0 || place >= MaximumItemBoxPlaces) return;
	const OBJECTTYPE* const there = AttachmentAt(state.copy, state.thing.object, static_cast<int>(place));
	const std::uint16_t was = there ? there->usItem : UINT16{0};
	if (!state.heldCopy.exists())
	{
		if (!was) return;
		ItemBoxOrder order = Order(state, Act::Detach);
		order.place = static_cast<std::uint8_t>(place);
		order.there = was;
		return Send(state, OrderFor(order, was, 1));
	}
	if (!GoesThere(state, static_cast<std::uint8_t>(place)) || OutOfTheBox(state)) return;
	// The rest of a held stack stays on the cursor, and what was there goes to a pocket.
	const std::uint16_t arrives = state.heldCopy.ubNumberOfObjects > 1 ? std::uint16_t{0} : was;
	ItemBoxOrder order = Order(state, Act::Attach);
	order.place = static_cast<std::uint8_t>(place);
	order.there = was;
	order.heldSlot = state.held.slot;
	order.heldObject = state.held.object;
	if (Item[state.heldCopy.usItem].inseparable == 1 && ValidAttachment(state.heldCopy.usItem, &state.copy))
	{
		order.choice = 1;
		return Ask(state, Asks::Permanent, OrderFor(order, arrives, 1));
	}
	Send(state, OrderFor(order, arrives, 1));
}

void PressAmmunition(State& state, OBJECTTYPE& gun, UINT8 unit)
{
	if (unit >= gun.ubNumberOfObjects) return;
	const auto& loaded = gun[unit]->data.gun;
	ItemBoxOrder order = Order(state, Act::Ammunition);
	order.there = loaded.ubGunShotsLeft;
	const UINT16 held = state.heldCopy.exists() ? state.heldCopy.usItem : UINT16{0};
	const MAGTYPE* const magazine = (Item[held].usItemClass & IC_AMMO) != 0 ? &Magazine[Item[held].ubClassIndex] : nullptr;
	// Stock loads no gun out of a crate and leaves its box open; the server says so.
	const bool crate = magazine && magazine->ubMagType >= AMMO_BOX;
	// Whatever else hangs on the cursor stays there, and the rounds come out all the same.
	const bool loads = crate || (magazine && magazine->ubCalibre == Weapon[Item[gun.usItem].ubClassIndex].ubCalibre);
	if (loads)
	{
		order.heldSlot = state.held.slot;
		order.heldObject = state.held.object;
	}
	// With more magazines on the cursor the old one goes to a pocket.
	const bool arrives = loaded.ubGunShotsLeft != 0 && !crate && !(loads && state.heldCopy.ubNumberOfObjects > 1);
	if (loads || loaded.ubGunShotsLeft != 0) Send(state, OrderFor(order, arrives ? loaded.usGunAmmoItem : UINT16{0}, 1));
	TacticalActor* const soldier = ResolveJa2TacticalEntity(state.thing.merc);
	// In a battle the box goes with it, on the map it stays.
	if (state.shows == Shows::Box && state.thing.screen == Place::Battle && !crate && soldier &&
		EnoughPoints(soldier, APBPConstants[AP_RELOAD_GUN], 0, FALSE)) state.later = Later::Close;
}

void PressTransform(State& state, UINT32 which)
{
	if (which >= MAXITEMS || !gpItemDescObject || Transform[which].usItem != gpItemDescObject->usItem) return;
	unsigned choice = 0;
	for (UINT32 at = 0; at < which; ++at)
		if (Transform[at].usItem == Transform[which].usItem) ++choice;
	if (choice > 255 || Transform[which].usResult[0] == 0) return;
	ItemBoxOrder order = Order(state, Act::Transform);
	order.choice = static_cast<std::uint8_t>(choice);
	order.there = Transform[which].usResult[0];
	if (gpItemDescObject->ubNumberOfObjects > 1) Ask(state, Asks::WholeStack, OrderFor(order));
	else Send(state, OrderFor(order));
}

void PressArm(State& state)
{
	if (!gpItemDescObject || gpItemDescObject->ubNumberOfObjects > 1) return;
	OBJECTTYPE& bomb = *gpItemDescObject;
	if (Item[bomb.usItem].usItemClass == IC_GRENADE) return Send(state, OrderFor(Order(state, Act::SetOff)));
	const INT8 armed = bomb[0]->data.misc.bDetonatorType;
	if (armed == BOMB_TIMED || armed == BOMB_REMOTE) return Ask(state, Asks::Disarm, OrderFor(Order(state, Act::Disarm)));
	const bool timer = HasAttachmentOfClass(&bomb, AC_DETONATOR), remote = HasAttachmentOfClass(&bomb, AC_REMOTEDET);
	if (!timer && !remote) return;
	const bool defuse = HasAttachmentOfClass(&bomb, AC_DEFUSE);
	Ask(state, Asks::Bomb, OrderFor(Order(state, Act::Arm)), timer
		? (defuse ? HandItemQuestion::TimerAndDefuse : HandItemQuestion::Timer)
		: (defuse ? HandItemQuestion::RemoteAndDefuse : HandItemQuestion::RemoteFrequency));
}

void PressStackCell(State& state, UINT32 cell)
{
	Wish wish;
	wish.slot = state.thing.slot;
	if (state.heldCopy.exists()) wish.kind = Wish::Kind::Place;
	else if (cell < state.copy.ubNumberOfObjects)
	{
		wish.kind = Wish::Kind::Lift;
		wish.object = static_cast<std::uint8_t>(cell);
	}
	else return;
	Send(state, std::move(wish));
}

void PressKeyCell(State& state, UINT32 place)
{
	const KEY_ON_RING* const there = RingPlace(state, place);
	if (!there) return;
	ItemBoxOrder order;
	order.place = static_cast<std::uint8_t>(place);
	if (!state.heldCopy.exists())
	{
		if (!Filled(there)) return;
		const bool all = _KeyDown(SHIFT) != FALSE;
		order.act = Act::KeysOff;
		order.choice = all ? 2 : 1;
		order.item = static_cast<std::uint16_t>(there->ubKeyID + 1);
		return Send(state, OrderFor(order, ItemOfKey(there->ubKeyID), all ? there->ubNumber : UINT8{1}));
	}
	if (Item[state.heldCopy.usItem].usItemClass != IC_KEY) return;
	const UINT8 key = state.heldCopy[0]->data.key.ubKeyID;
	order.act = Act::KeysOn;
	order.heldSlot = state.held.slot;
	order.heldObject = state.held.object;
	order.item = static_cast<std::uint16_t>(key + 1);
	const bool other = Filled(there) && there->ubKeyID != key;
	if (Filled(there)) order.there = static_cast<std::uint16_t>(there->ubKeyID + 1);
	Send(state, OrderFor(order, other ? ItemOfKey(there->ubKeyID) : UINT16{0}, there->ubNumber));
}

void PressMoney(State& state, std::uint32_t amount)
{
	Wish wish;
	wish.slot = state.thing.slot;
	wish.amount = amount;
	// All of it is no splitting: the money itself hangs on the cursor.
	const bool all = !state.account && !state.record.units.empty() && amount >= state.record.units.front().amount;
	wish.kind = all ? Wish::Kind::Lift : Wish::Kind::TakeMoney;
	Send(state, std::move(wish));
}

void Press(State& state, ItemBoxPress press, UINT32 which)
{
	if (press == ItemBoxPress::KeyRing)
	{
		state.later = Later::Ring;
		return;
	}
	if (state.shows == Shows::Nothing || state.asks != Asks::Nothing) return;
	state.which = which;
	state.shift = _KeyDown(SHIFT) != FALSE;
	switch (press)
	{
		case ItemBoxPress::StackCell: if (state.shows == Shows::Stack) PressStackCell(state, which); return;
		case ItemBoxPress::StackCellBox: if (state.shows == Shows::Stack) state.later = Later::StackCellBox; return;
		case ItemBoxPress::KeyCell: if (state.shows == Shows::Ring) PressKeyCell(state, which); return;
		case ItemBoxPress::KeyCellBox: if (state.shows == Shows::Ring) state.later = Later::KeyBox; return;
		case ItemBoxPress::TakeMoney: if (state.shows == Shows::Box) PressMoney(state, which); return;
		case ItemBoxPress::TooMuchMoney: Ask(state, Asks::TooMuchMoney); return;
		default: break;
	}
	// The rest changes the item in the box. A second one of a stack has its attachments'
	// boxes only to look at: the server knows the first one's.
	if (state.shows != Shows::Box || state.account || !state.thing.mayChange || !gpItemDescObject) return;
	const int inside = Inside(state);
	if (inside >= 0 && state.thing.object != 0) return;
	switch (press)
	{
		case ItemBoxPress::Attachment: PressAttachment(state, which); return;
		case ItemBoxPress::Ammunition:
			PressAmmunition(state, *gpItemDescObject, inside >= 0 ? UINT8{0} : state.thing.object);
			return;
		case ItemBoxPress::Transform: PressTransform(state, which); return;
		// Stock sets no bomb in a shop.
		case ItemBoxPress::Arm: if (GetCurrentScreen() != SHOPKEEPER_SCREEN) PressArm(state); return;
		case ItemBoxPress::SplitCrate: if (inside < 0) Send(state, OrderFor(Order(state, Act::SplitCrate))); return;
		case ItemBoxPress::GrenadeMode:
		{
			ItemBoxOrder order = Order(state, Act::GrenadeMode);
			order.choice = ((*gpItemDescObject)[0]->data.sObjectFlag & DELAYED_GRENADE_EXPLOSION) != 0 ? 0 : 1;
			return Send(state, OrderFor(order));
		}
		default: return;
	}
}

void Pressed(ItemBoxPress press, UINT32 which)
{
	try { Press(Box(), press, which); }
	catch (...) {}
}

// The pockets of a pack that is worn are the merc's own, and stock knows it by its address.
OBJECTTYPE* Original(const OBJECTTYPE* object)
{
	State& state = Box();
	if (state.shows != Shows::Box || object != &state.copy || state.thing.slot >= NUM_INV_SLOTS) return nullptr;
	TacticalActor* const soldier = ResolveJa2TacticalEntity(state.thing.merc);
	if (!soldier) return nullptr;
	OBJECTTYPE& worn = soldier->inventory()[state.thing.slot];
	return worn.exists() && worn.usItem == object->usItem ? &worn : nullptr;
}

const ItemBoxHost StockHost{Pressed, Original};

void TakeHeld(State& state, TacticalEntityId merc, const CoopClientItemBoxHeld& held)
{
	const CoopItem* const stack = held.item || held.slot == NoItemBoxSlot ? nullptr : PocketOf(merc, held.slot);
	CoopItem now;
	if (held.item) now = *held.item;
	else if (stack)
	{
		now = *stack;
		if (held.object != AnyItemBoxObject)
		{
			if (held.object >= now.units.size()) now = {};
			else now.units = {stack->units[held.object]};
		}
		else if (held.count != 0 && held.count < now.units.size()) now.units.resize(held.count);
	}
	const bool same = held.slot == state.held.slot && held.object == state.held.object && SameCoopItem(now, state.heldRecord);
	state.held = held;
	state.held.item = nullptr;
	if (same) return;
	state.changed = state.changed || state.shows != Shows::Nothing;
	if (!BuildCoopItem(now, state.heldCopy, OwnerOf(merc))) now = {};
	state.heldRecord = std::move(now);
}

void FollowMoney(State& state)
{
	const std::uint32_t now = state.account();
	if (now == state.balance || !state.copy.exists()) return;
	state.balance = now;
	state.copy[0]->data.money.uiMoneyAmount = now;
	gRemoveMoney.uiTotalAmount = now;
	gRemoveMoney.uiMoneyRemoving = (std::min)(gRemoveMoney.uiMoneyRemoving, now);
	gRemoveMoney.uiMoneyRemaining = now - gRemoveMoney.uiMoneyRemoving;
	state.changed = true;
}

void Follow(State& state)
{
	NoticeClosed(state);
	if (state.asks == Asks::Merge)
	{
		const ItemBoxOrder& order = state.answer.order;
		const CoopItem* const target = PocketOf(state.answer.merc, order.slot);
		if (!target || target->item != order.item || order.heldSlot != state.held.slot || order.heldObject != state.held.object ||
			!state.heldCopy.exists()) DropQuestion(state);
	}
	if (state.shows == Shows::Nothing) return;
	PutIntoDirectory(state.thing.merc, state.thing.screen);
	if (!ResolveJa2TacticalEntity(state.thing.merc)) return Close(state);
	if (state.shows == Shows::Ring)
	{
		const KEY_ON_RING* const key = state.keyPlace < 0 ? nullptr : RingPlace(state, static_cast<UINT32>(state.keyPlace));
		if (!key || (key->ubKeyID == state.key.ubKeyID && key->ubNumber == state.key.ubNumber)) return;
		if (InItemDescriptionBox()) DeleteItemDescriptionBox();
		state.keyPlace = -1;
		state.changed = true;
		return;
	}
	if (state.account) return FollowMoney(state);
	const CoopItem* const now = Newest(state);
	if (!now) return Close(state);
	const bool lifted = state.shows == Shows::Stack && state.lifted != LiftedFrom(state);
	if (!lifted && SameCoopItem(*now, state.record)) return;
	if (now->item != state.record.item && !state.asked) return Close(state);
	if (state.shows == Shows::Box) return Renew(state, *now);
	{
		const CoopClientItemBoxHands hands;
		if (StackUp()) DeleteItemStackPopup();
	}
	if (!ShowStack(state))
	{
		state.shows = Shows::Stack;
		Forget(state);
	}
}

void OpenStackCell(State& state, UINT32 cell)
{
	const TacticalEntityId merc = state.thing.merc;
	const std::uint8_t slot = state.thing.slot;
	// The one on the cursor is not in the popup, but the server still counts it.
	const UINT32 object = state.lifted >= 0 && cell >= static_cast<UINT32>(state.lifted) ? cell + 1 : cell;
	if (cell >= state.copy.ubNumberOfObjects || object >= AnyItemBoxObject) return Close(state);
	const auto& gun = state.copy[static_cast<UINT8>(cell)]->data.gun;
	if (state.shift && !state.heldCopy.exists() && Item[state.copy.usItem].usItemClass == IC_GUN && gun.ubGunShotsLeft > 0 &&
		!ItemIsSingleShotRocketLauncher(state.copy.usItem))
	{
		ItemBoxOrder order;
		order.act = Act::Ammunition;
		order.slot = slot;
		order.object = static_cast<std::uint8_t>(object);
		order.item = state.copy.usItem;
		order.there = gun.ubGunShotsLeft;
		Wish wish = OrderFor(order, gun.usGunAmmoItem, 1);
		wish.merc = merc;
		Close(state);
		return Send(state, std::move(wish));
	}
	CoopClientItemBoxThing thing = state.thing;
	thing.object = static_cast<std::uint8_t>(object);
	(void)OpenBox(state, thing);
}

void OpenKeyCell(State& state, UINT32 place)
{
	const KEY_ON_RING* const key = RingPlace(state, place);
	TacticalActor* const soldier = ResolveJa2TacticalEntity(state.thing.merc);
	if (!Filled(key) || !soldier) return Close(state);
	// Stock's map screen has no box for a key.
	if (InItemDescriptionBox() || state.thing.screen == Place::Map || !PicturesExist(state.thing.screen)) return;
	const CoopClientItemBoxHands hands;
	if (!InitKeyItemDescriptionBox(soldier, static_cast<UINT8>(place), static_cast<INT16>(SM_ITEMDESC_START_X),
			static_cast<INT16>(SM_ITEMDESC_START_Y), 0)) return;
	state.keyPlace = static_cast<int>(place);
	state.key = *key;
	state.changed = true;
}

bool OpenRing(State& state, TacticalEntityId merc, Place screen)
{
	Close(state);
	PutIntoDirectory(merc, screen);
	TacticalActor* const soldier = ResolveJa2TacticalEntity(merc);
	if (!soldier || !PicturesExist(screen)) return false;
	state.thing.merc = merc;
	state.thing.screen = screen;
	state.shows = Shows::Ring;
	const CoopClientItemBoxHands hands;
	// KeyRingItemPanelButtonCallback.
	const INT16 left = UsingNewInventorySystem() ? 35 : 0;
	const bool map = screen == Place::Map;
	(void)InitKeyRingPopup(soldier, left, static_cast<INT16>(map ? MAP_START_KEYRING_Y : INV_INTERFACE_START_Y),
		static_cast<INT16>(map ? 261 : SCREEN_WIDTH), static_cast<INT16>(map ? 359 - 107 : SCREEN_HEIGHT - INV_INTERFACE_START_Y));
	if (!InKeyRingPopup()) Forget(state);
	state.changed = true;
	return state.shows == Shows::Ring;
}

void Settle(State& state)
{
	const Later later = std::exchange(state.later, Later::Nothing);
	NoticeClosed(state);
	switch (later)
	{
		case Later::Nothing: break;
		case Later::Close: Close(state); break;
		case Later::StackCellBox: if (state.shows == Shows::Stack) OpenStackCell(state, state.which); break;
		case Later::KeyBox: if (state.shows == Shows::Ring) OpenKeyCell(state, state.which); break;
		case Later::Ring: if (state.panel.valid()) (void)OpenRing(state, state.panel, Place::Battle); break;
	}
	// The menu lies over the world, which nobody would draw anew there.
	const bool menu = state.shows == Shows::Box && gfItemDescTransformPopupVisible;
	if (menu != state.menu) state.changed = true;
	if (state.menu && !menu) SetRenderFlags(RENDER_FLAG_FULL);
	state.menu = menu;
}

void Answer(State& state, bool yes, std::uint8_t button = 0)
{
	const Asks question = state.asks;
	Wish answer = std::move(state.answer);
	DropQuestion(state);
	switch (question)
	{
		case Asks::Nothing:
		case Asks::TooMuchMoney: return;
		case Asks::Bomb:
			if (button == 0) return;
			answer.order.choice = button;
			break;
		case Asks::Merge:
			// No: then it is an ordinary click after all (MergeMessageBoxCallBack).
			if (!yes)
			{
				answer.kind = Wish::Kind::Place;
				answer.slot = answer.order.slot;
				yes = true;
			}
			break;
		default: break;
	}
	if (yes) Send(state, std::move(answer));
}

const wchar_t* Words(const State& state, std::array<CHAR16, 500>& text)
{
	const CoopClientItemBoxWords& words = state.words;
	switch (state.asks)
	{
		case Asks::Permanent: return words.permanent;
		case Asks::Merge: return words.merge;
		case Asks::Disarm: return words.disarm;
		case Asks::TooMuchMoney: return words.tooMuchMoney;
		case Asks::WholeStack:
			if (words.wholeStack && gpItemDescObject)
				(void)sgp_swprintf(text.data(), text.size(), words.wholeStack, gpItemDescObject->ubNumberOfObjects);
			return text.data();
		default: return nullptr;
	}
}

void ReleaseQuestion(State& state) noexcept
{
	if (!state.boxDrawn && !state.bombDrawn) return;
	if (state.boxDrawn) state.box.render(nullptr);
	if (state.bombDrawn) (void)RenderFullEngineCoopClientHandItemBox(nullptr);
	state.boxDrawn = state.bombDrawn = false;
	state.changed = true;
	SetRenderFlags(RENDER_FLAG_FULL);
}

bool RenderBombQuestion(State& state)
{
	FullEngineCoopClientHandItemBoxView view;
	view.question = state.bomb;
	view.text = state.words.bomb ? state.words.bomb(state.bomb) : L"";
	view.pressed = state.pressed;
	std::array<std::array<wchar_t, 4>, FullEngineCoopClientHandItemBoxMostButtons> labels{};
	for (std::size_t button = 0; button < HandItemQuestionButtons(state.bomb) && button < labels.size(); ++button)
	{
		labels[button] = FullEngineCoopClientHandItemBoxLabel(state.bomb, button);
		view.buttons[button] = labels[button].data();
	}
	return state.bombDrawn = RenderFullEngineCoopClientHandItemBox(&view);
}

bool RenderQuestion(State& state, bool wholeScreen)
{
	if (state.asks == Asks::Bomb) return RenderBombQuestion(state);
	std::array<CHAR16, 500> text{};
	CoopClientAskView view;
	view.text = Words(state, text);
	const auto word = [](const wchar_t* words) { return std::wstring(words ? words : L""); };
	if (state.asks == Asks::TooMuchMoney) view.buttons = {word(state.words.ok)};
	else view.buttons = {word(state.words.yes), word(state.words.no)};
	view.pressed = state.pressed;
	view.wholeScreen = wholeScreen;
	state.boxDrawn = true;
	state.box.render(&view);
	return state.box.drawn().shown;
}

// As every box of stock's: it takes all input, a button answers when it is let go where it
// was pressed, Enter and Y are yes, Esc and N no.
void HandleQuestion(State& state, const InputAtom& event)
{
	const bool bomb = state.asks == Asks::Bomb, one = state.asks == Asks::TooMuchMoney;
	if (event.usEvent == KEY_DOWN)
	{
		const UINT32 key = event.usParam;
		if (bomb)
		{
			const std::uint8_t button = FullEngineCoopClientHandItemBoxKey(state.bomb, key);
			if (button != 0 || key == ESC) Answer(state, button != 0, button);
		}
		else if (key == ENTER || key == 'y' || (one && key == 'o')) Answer(state, true);
		else if (key == ESC || key == 'n') Answer(state, false);
		return;
	}
	if (event.usEvent != LEFT_BUTTON_DOWN && event.usEvent != LEFT_BUTTON_UP) return;
	const std::int32_t x = _EvMouseX(&event), y = _EvMouseY(&event);
	const std::int32_t button = bomb ? FullEngineCoopClientHandItemBoxButtonAt(x, y) : state.box.buttonAt(x, y);
	if (event.usEvent == LEFT_BUTTON_DOWN)
	{
		state.pressed = button;
		return;
	}
	const std::int32_t pressed = std::exchange(state.pressed, -1);
	if (button < 0 || button != pressed) return;
	if (bomb) Answer(state, true, static_cast<std::uint8_t>(button + 1));
	else Answer(state, button == 0);
}

// Stock's Ctrl+Tab (Turn Based Input.cpp).
void NextTab()
{
	const UINT32 itemClass = Item[gpItemDescObject->usItem].usItemClass;
	if ((itemClass & (IC_WEAPON | IC_PUNCH)) != 0 && gubDescGenPage == 0 && gubDescBoxPage == 1) gubDescGenPage = 1;
	else if (gubDescBoxPage < 2)
	{
		gubDescGenPage = 0;
		++gubDescBoxPage;
	}
	else gubDescBoxPage = 0;
	HandleItemDescTabButton();
}

bool HandleKey(State& state, const InputAtom& event)
{
	if (event.usEvent != KEY_DOWN) return false;
	if (event.usParam == ESC)
	{
		if (state.shows == Shows::Ring && InItemDescriptionBox())
		{
			const CoopClientItemBoxHands hands;
			DeleteItemDescriptionBox();
		}
		else Close(state);
		Settle(state);
		state.changed = true;
		return true;
	}
	if (event.usParam == TAB && (event.usKeyState & CTRL_DOWN) != 0 && InItemDescriptionBox() && gpItemDescObject &&
		gGameSettings.fOptions[TOPTION_ENHANCED_DESC_BOX])
	{
		const CoopClientItemBoxHands hands;
		NextTab();
		state.changed = true;
		return true;
	}
	return false;
}

bool ChangeByKey(UINT16 item, CoopClientHandChange change, bool attached, TransformInfoStruct*& found)
{
	const bool misc = Item[item].usItemClass == IC_MISC;
	const auto differs = [&](auto field) { return Item[item].*field != Item[found->usResult[0]].*field; };
	switch (change)
	{
		case CoopClientHandChange::Item: return !attached && FindTransformation(item, &found, TRUE);
		case CoopClientHandChange::Stock:
			return (!attached || (misc && (Item[item].attachmentclass & AC_STOCK) != 0)) && FindStockTransformation(item, &found);
		case CoopClientHandChange::Light: return (!attached || misc) && FindFlashlightTransformation(item, &found);
		case CoopClientHandChange::Scope:
			return attached && misc && (Item[item].attachmentclass & AC_SCOPE) != 0 && FindScopeTransformation(item, &found) &&
				differs(&INVTYPE::scopemagfactor);
		case CoopClientHandChange::Laser:
			return attached && misc && (Item[item].attachmentclass & AC_LASER) != 0 && FindLaserTransformation(item, &found) &&
				differs(&INVTYPE::bestlaserrange);
	}
	return false;
}

void ChangeHand(State& state, TacticalEntityId merc, CoopClientHandChange change)
{
	TacticalActor* const soldier = ResolveJa2TacticalEntity(merc);
	if (!soldier || InItemDescriptionBox() || state.asks != Asks::Nothing || (merc == state.panel && state.held.slot == HANDPOS) ||
		(gAnimControl[soldier->animationPlayback().state()].uiFlags & ANIM_FIRE) != 0) return;
	OBJECTTYPE& hand = soldier->inventory()[HANDPOS];
	if (!hand.exists()) return;
	TransformInfoStruct* found = nullptr;
	int inside = -1;
	UINT16 item = hand.usItem;
	if (!ChangeByKey(item, change, false, found))
	{
		int place = 0;
		for (const OBJECTTYPE& attachment : hand[0]->attachments)
		{
			if (attachment.exists() && ChangeByKey(attachment.usItem, change, true, found) && found->usResult[0] != 0)
			{
				inside = place;
				item = attachment.usItem;
				break;
			}
			++place;
		}
		if (inside < 0) return;
	}
	if (!found || found->usResult[0] == 0 || inside >= MaximumItemBoxPlaces) return;
	unsigned choice = 0;
	for (const TransformInfoStruct* at = &Transform[0]; at != found; ++at)
		if (at->usItem == item) ++choice;
	if (choice > 255) return;
	ItemBoxOrder order;
	order.act = Act::Transform;
	order.slot = HANDPOS;
	order.inside = inside < 0 ? NoItemBoxPlace : static_cast<std::uint8_t>(inside);
	order.choice = static_cast<std::uint8_t>(choice);
	order.item = item;
	order.there = found->usResult[0];
	Wish wish = OrderFor(order);
	wish.merc = merc;
	std::array<CHAR16, 300> words{};
	if (found->usAPCost > 0 && IsJa2TacticalTurnBasedCombat())
		(void)sgp_swprintf(words.data(), words.size(), L"%ls (%d AP)", found->szMenuRowText, found->usAPCost);
	else (void)sgp_swprintf(words.data(), words.size(), L"%ls", found->szMenuRowText);
	wish.words = words.data();
	Send(state, std::move(wish));
}

bool Offer(State& state, TacticalEntityId merc, std::uint8_t slot)
{
	TacticalActor* const soldier = ResolveJa2TacticalEntity(merc);
	if (!soldier || merc != state.panel || !state.heldCopy.exists() || slot >= NUM_INV_SLOTS || slot == state.held.slot) return false;
	OBJECTTYPE& target = soldier->inventory()[slot];
	// Where the thing could not lie stock does not ask either: no plates into a worn vest.
	if (!target.exists() || !CanItemFitInPosition(soldier, &state.heldCopy, static_cast<INT8>(slot), FALSE)) return false;
	const UINT16 held = state.heldCopy.usItem;
	if (ValidAttachment(held, &target))
	{
		if (InItemDescriptionBox()) return true;
		CoopClientItemBoxThing thing;
		thing.merc = merc;
		thing.slot = slot;
		return OpenBox(state, thing);
	}
	if ((slot != HANDPOS && slot != SECONDHANDPOS && slot != HELMETPOS && slot != VESTPOS && slot != LEGPOS) ||
		!ValidMerge(held, target.usItem)) return false;
	ItemBoxOrder order;
	order.act = Act::Merge;
	order.slot = slot;
	order.heldSlot = state.held.slot;
	order.heldObject = state.held.object;
	order.item = target.usItem;
	Wish answer = OrderFor(order);
	answer.merc = merc;
	Ask(state, Asks::Merge, std::move(answer));
	return state.asks == Asks::Merge;
}

// Whether stock lets the held thing be put down in that slot at all, with whatever lies in
// it: no plates into a worn vest, which has to be opened first.
bool MayLieIn(const State& state, TacticalEntityId merc, std::uint8_t slot)
{
	TacticalActor* const soldier = ResolveJa2TacticalEntity(merc);
	if (!soldier || merc != state.panel || !state.heldCopy.exists() || slot >= NUM_INV_SLOTS) return true;
	OBJECTTYPE held(state.heldCopy);
	return CanItemFitInPosition(soldier, &held, static_cast<INT8>(slot), FALSE) != FALSE;
}

bool OpenPocket(State& state, TacticalEntityId merc, std::uint8_t slot, bool box, bool mayChange)
{
	TacticalActor* const soldier = ResolveJa2TacticalEntity(merc);
	const CoopItem* const item = PocketOf(merc, slot);
	if (!soldier || !item || slot >= NUM_INV_SLOTS) return false;
	// What hangs on the cursor is not in the pocket any more.
	const bool lifted = merc == state.panel && state.held.slot == slot;
	const std::size_t count = item->count() - (lifted ? state.heldRecord.count() : 0);
	if (count == 0 || count > item->count()) return false;
	CoopClientItemBoxThing thing;
	thing.merc = merc;
	thing.slot = slot;
	if (!box && count > 1 && ItemSlotLimit(&soldier->inventory()[slot], slot, soldier) > 0) return OpenStack(state, std::move(thing));
	// Stock's box stays with its item until it is closed.
	if (InItemDescriptionBox()) return true;
	if (lifted && state.held.object == 0) thing.object = 1;
	thing.mayChange = mayChange;
	// Stock's own refusal is an answer, too.
	const std::size_t before = state.wishes.size();
	return OpenBox(state, thing) || state.wishes.size() != before;
}

bool OpenAccount(State& state, TacticalEntityId merc, std::uint32_t (*money)())
{
	Close(state);
	if (!money || (state.heldCopy.exists() && state.heldCopy.usItem != MONEY)) return false;
	state.thing.merc = merc;
	state.account = money;
	state.balance = money();
	gfAddingMoneyToMercFromPlayersAccount = TRUE;
	if (CreateMoney(state.balance, &state.copy) && ShowBox(state)) return true;
	gfAddingMoneyToMercFromPlayersAccount = FALSE;
	state.shows = Shows::Box;
	Forget(state);
	return false;
}
}

struct CoopClientItemBoxHands::Screen
{
	Screen() : over(OverrideCurrentScreen(MAP_SCREEN)) {}
	ScopedCurrentScreenOverride over;
};

CoopClientItemBoxHands::CoopClientItemBoxHands() noexcept : pointer_(gpItemPointer)
{
	State& state = Box();
	if (state.shows == Shows::Nothing) return;
	if (state.heldCopy.exists()) gpItemPointer = &state.heldCopy;
	if (state.thing.screen != Place::Map) return;
	try { screen_ = std::make_unique<Screen>(); }
	catch (...) {}
}

CoopClientItemBoxHands::~CoopClientItemBoxHands() { gpItemPointer = pointer_; }

void AttachCoopClientItemBox(const CoopClientItemBoxWords& words) noexcept { Box().words = words; }

bool OpenCoopClientItemBox(const CoopClientItemBoxThing& thing) noexcept
{
	try { return OpenBox(Box(), thing); }
	catch (...) { CloseCoopClientItemBox(); return false; }
}

bool OpenCoopClientItemStack(const CoopClientItemBoxThing& thing) noexcept
{
	try { return OpenStack(Box(), thing); }
	catch (...) { CloseCoopClientItemBox(); return false; }
}

bool OpenCoopClientItemPocket(TacticalEntityId merc, std::uint8_t slot, bool box, bool mayChange) noexcept
{
	try { return OpenPocket(Box(), merc, slot, box, mayChange); }
	catch (...) { CloseCoopClientItemBox(); return false; }
}

bool OfferCoopClientItemBox(TacticalEntityId merc, std::uint8_t slot) noexcept
{
	try { return Offer(Box(), merc, slot); }
	catch (...) { CloseCoopClientItemBox(); return false; }
}

bool CoopClientHeldItemMayLieIn(TacticalEntityId merc, std::uint8_t slot) noexcept
{
	try { return MayLieIn(Box(), merc, slot); }
	catch (...) { return true; }
}

bool OpenCoopClientKeyRing(TacticalEntityId merc, CoopClientItemBoxScreen screen) noexcept
{
	try { return OpenRing(Box(), merc, screen); }
	catch (...) { CloseCoopClientItemBox(); return false; }
}

bool OpenCoopClientMoneyBox(TacticalEntityId merc, std::uint32_t (*money)()) noexcept
{
	try { return OpenAccount(Box(), merc, money); }
	catch (...) { CloseCoopClientItemBox(); return false; }
}

void CloseCoopClientItemBox() noexcept
{
	State& state = Box();
	try { Close(state); }
	catch (...) { Forget(state); }
	DropQuestion(state);
	state.wishes.clear();
	state.later = Later::Nothing;
	if (state.menu) SetRenderFlags(RENDER_FLAG_FULL);
	state.menu = false;
	state.panel = {};
	state.held = {};
	state.heldRecord = {};
	ReleaseCoopItem(state.heldCopy);
	if (gpItemBoxHost == &StockHost) BindItemBoxHost(nullptr);
}

bool CoopClientItemBoxOpen() noexcept { return Box().shows != Shows::Nothing; }

bool CoopClientItemBoxTakes(std::int32_t x, std::int32_t y) noexcept
{
	const State& state = Box();
	if (state.shows == Shows::Nothing) return false;
	// Stock keeps the mouse inside its popups, and its menu lies under a mask.
	if (StackUp() || InKeyRingPopup() || state.menu) return true;
	if (!InItemDescriptionBox()) return false;
	return (x >= gsInvDescX && x < gsInvDescX + ITEMDESC_WIDTH && y >= gsInvDescY && y < gsInvDescY + ITEMDESC_HEIGHT) ||
		(x >= gInvDesc.RegionTopLeftX && x <= gInvDesc.RegionBottomRightX && y >= gInvDesc.RegionTopLeftY &&
			y <= gInvDesc.RegionBottomRightY);
}

bool CoopClientItemBoxChanged() noexcept { return std::exchange(Box().changed, false); }

void FollowCoopClientItemBox(TacticalEntityId merc, const CoopClientItemBoxHeld& held) noexcept
{
	State& state = Box();
	try
	{
		if (!merc.valid() || (state.panel.valid() && state.panel != merc)) CloseCoopClientItemBox();
		if (!merc.valid()) return;
		BindItemBoxHost(&StockHost);
		state.panel = merc;
		TakeHeld(state, merc, held);
		Follow(state);
		Settle(state);
	}
	catch (...) { CloseCoopClientItemBox(); }
}

void DrawCoopClientItemBox(bool whole) noexcept
{
	State& state = Box();
	if (state.shows == Shows::Nothing) return;
	try
	{
		const CoopClientItemBoxHands hands;
		// In a battle stock's merc panel draws the box (RenderSMPanel).
		if (state.thing.screen == Place::Map && InItemDescriptionBox())
		{
			if (gfItemDescTransformPopupVisible) gItemDescTransformPopup->show();
			else RenderItemDescriptionBox();
		}
		if (StackUp()) RenderItemStackPopup(whole ? TRUE : FALSE);
		if (InKeyRingPopup() && !InItemDescriptionBox()) RenderKeyRingPopup(whole ? TRUE : FALSE);
		if (InItemDescriptionBox() && gfItemDescTransformPopupVisible)
		{
			MarkAllBoxesAsAltered();
			DisplayBoxes(FRAME_BUFFER);
		}
	}
	catch (...) { CloseCoopClientItemBox(); }
}

void SettleCoopClientItemBox() noexcept
{
	try { Settle(Box()); }
	catch (...) { CloseCoopClientItemBox(); }
}

bool TakeCoopClientItemBoxWish(CoopClientItemBoxWish& wish) noexcept
{
	State& state = Box();
	if (state.wishes.empty()) return false;
	wish = std::move(state.wishes.front());
	state.wishes.pop_front();
	return true;
}

void ChangeCoopClientHandItem(TacticalEntityId merc, CoopClientHandChange change) noexcept
{
	try { ChangeHand(Box(), merc, change); }
	catch (...) {}
}

bool CoopClientItemBoxAsks() noexcept { return Box().asks != Asks::Nothing; }

bool HandleCoopClientItemBoxInput(const InputAtom& event) noexcept
{
	State& state = Box();
	try
	{
		if (state.asks != Asks::Nothing)
		{
			HandleQuestion(state, event);
			return true;
		}
		return state.shows != Shows::Nothing && HandleKey(state, event);
	}
	catch (...) { CloseCoopClientItemBox(); }
	return false;
}

void RenderCoopClientItemBoxQuestion(bool wholeScreen) noexcept
{
	State& state = Box();
	try
	{
		if (state.asks != Asks::Nothing)
		{
			if (RenderQuestion(state, wholeScreen)) return;
			// A question nobody can see may not hold back all input.
			DropQuestion(state);
		}
		ReleaseQuestion(state);
	}
	catch (...) { DropQuestion(state); }
}

std::int32_t CoopClientItemBoxPressed() noexcept { return Box().asks == Asks::Nothing ? -1 : Box().pressed; }

bool CoopClientPocketGunLoaded(TacticalEntityId merc, std::uint8_t slot) noexcept
{
	const TacticalActor* const soldier = ResolveJa2TacticalEntity(merc);
	if (!soldier || slot >= NUM_INV_SLOTS) return false;
	const OBJECTTYPE& gun = soldier->inventory()[slot];
	return gun.exists() && gun.ubNumberOfObjects == 1 && Item[gun.usItem].usItemClass == IC_GUN &&
		gun[0]->data.gun.ubGunShotsLeft > 0 && !ItemIsSingleShotRocketLauncher(gun.usItem);
}

CoopClientItemBoxControls CaptureCoopClientItemBoxControls()
{
	using Controls = CoopClientItemBoxControls;
	using Point = Controls::Point;
	State& state = Box();
	Controls controls;
	const auto middle = [](const MOUSE_REGION& region) {
		return Point{(region.RegionTopLeftX + region.RegionBottomRightX) / 2, (region.RegionTopLeftY + region.RegionBottomRightY) / 2};
	};
	const auto button = [&](INT32 which) {
		return which >= 0 && which < MAX_BUTTONS && ButtonList[which] ? middle(ButtonList[which]->Area) : Point{};
	};
	if (state.asks != Asks::Nothing && (state.boxDrawn || state.bombDrawn))
	{
		std::array<CHAR16, 500> text{};
		controls.asks = true;
		if (state.asks == Asks::Bomb)
		{
			if (state.words.bomb) controls.question = state.words.bomb(state.bomb);
			const FullEngineCoopClientHandItemBoxDrawn& drawn = GetFullEngineCoopClientHandItemBoxDrawn();
			for (std::size_t at = 0; at < drawn.buttonCount; ++at)
				controls.answers.push_back({drawn.buttons[at].x + drawn.buttonWidth / 2, drawn.buttons[at].y + drawn.buttonHeight / 2});
		}
		else
		{
			if (const wchar_t* const words = Words(state, text)) controls.question = words;
			const CoopClientAskDrawn& drawn = state.box.drawn();
			for (std::size_t at = 0; at < drawn.buttons; ++at)
				controls.answers.push_back({drawn.buttonX[at] + drawn.buttonWidth / 2, drawn.buttonY + drawn.buttonHeight / 2});
		}
	}
	if (state.shows == Shows::Nothing) return controls;
	controls.merc = state.thing.merc;
	controls.slot = state.thing.slot;
	controls.object = state.thing.object;
	if (InItemDescriptionBox() && gpItemDescObject)
	{
		controls.kind = Controls::Kind::Box;
		controls.item = gpItemDescObject->usItem;
		if (const int inside = Inside(state); inside >= 0) controls.inside = static_cast<std::uint8_t>(inside);
		controls.tab = static_cast<std::uint8_t>(gubDescBoxPage);
		controls.menu = gfItemDescTransformPopupVisible != FALSE;
		controls.left = gsInvDescX;
		controls.top = gsInvDescY;
		controls.width = ITEMDESC_WIDTH;
		controls.height = ITEMDESC_HEIGHT;
		if (gpItemDescObject->usItem == MONEY)
		{
			controls.money = true;
			controls.remaining = gRemoveMoney.uiMoneyRemaining;
			controls.removing = gRemoveMoney.uiMoneyRemoving;
			for (int at = 0; at < 4; ++at) controls.moneyButtons.push_back(button(static_cast<INT32>(guiMoneyButtonBtn[at])));
			return controls;
		}
		if (state.shows == Shows::Box && controls.inside == NoItemBoxPlace)
		{
			// Stock's old attachments have four places on every item.
			const std::size_t places = UsingNewAttachmentSystem() ? state.copy[state.thing.object]->attachments.size() : OLD_MAX_ATTACHMENTS_101;
			for (std::size_t at = 0; at < places && at < MAX_ATTACHMENTS; ++at)
				controls.places.push_back(gItemDescAttachmentRegions[at].IDNumber != 0 ? middle(gItemDescAttachmentRegions[at]) : Point{});
		}
		if ((Item[gpItemDescObject->usItem].usItemClass & IC_GUN) != 0) controls.ammunition = button(giItemDescAmmoButton);
		for (const INT32 tab : giInvDescTabButton)
			if (tab >= 0) controls.tabs.push_back(button(tab));
		return controls;
	}
	if (StackUp())
	{
		controls.kind = Controls::Kind::Stack;
		controls.item = state.copy.usItem;
		for (int at = 0; at < state.copy.ubNumberOfObjects; ++at) controls.cells.push_back(middle(gItemPopupRegions[at]));
	}
	else if (InKeyRingPopup())
	{
		controls.kind = Controls::Kind::Ring;
		for (int at = 0; at < KeyRingCells; ++at) controls.cells.push_back(middle(gKeyRingRegions[at]));
	}
	return controls;
}
