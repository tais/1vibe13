#include "types.h"
#include "CoopClientShop.h"

#include "Arms Dealer Init.h"
#include "CoopClientBook.h"
#include "CoopClientItemBox.h"
#include "CoopClientRadar.h"
#include "CoopClientSpeech.h"
#include "CoopClientStockPanels.h"
#include "CoopItemRecords.h"
#include "Cursor Control.h"
#include "Cursors.h"
#include "FullEngineCoopClientPresentationInventory.h"
#include "FullEngineCoopClientScreen.h"
#include "gameloop.h"
#include "english.h"
#include "input.h"
#include "Interface Control.h"
#include "Interface Items.h"
#include "Interface.h"
#include "Item Types.h"
#include "MessageBoxScreen.h"
#include "mousesystem.h"
#include "Overhead.h"
#include "Render Dirty.h"
#include "renderworld.h"
#include "screenids.h"
#include "ShopHost.h"
#include "ShopKeeper Interface.h"
#include "Soldier Profile Constants.h"
#include "Soldier Profile.h"
#include "sysutil.h"
#include "TacticalActor.h"
#include "TacticalEntityHost.h"
#include "Timer Control.h"
#include "video.h"
#include "vsurface.h"

#include <Multiplayer/CoopShop.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <deque>
#include <exception>
#include <string>
#include <utility>
#include <vector>

extern BOOLEAN gfInMsgBox, gfRenderScreenOnNextLoop, gfUserHasRequestedToLeave, gfSMDisableForItems;
extern MOUSE_REGION gSMInvRegion[NUM_INV_SLOTS];
extern MOUSE_REGION gSM_SELMERCMoneyRegion;
extern BOOLEAN gfItemDescTransformPopupVisible;
// Stock's table, of which this program only has a copy.
extern std::vector<INVENTORY_IN_SLOT> gpTempDealersInventory;
extern INVENTORY_IN_SLOT ArmsDealerOfferArea[];
extern INVENTORY_IN_SLOT PlayersOfferArea[];
extern int gDealersOfferActiveRegions, gPlayersOfferActiveRegions;

using namespace CoopSession;

namespace
{
using Clock = std::chrono::steady_clock;
// So long the shop waits for a picture of the battle without a box on it, then for stock's
// merc panel, and so long an order for the one before it.
constexpr std::chrono::seconds PicturePatience{3}, PanelPatience{6}, OrderPatience{10};
// More clicks than this nobody makes while the server answers one.
constexpr std::size_t MostWaiting = 8;

constexpr CoopClientShopSource Own{&CoopClientBookPage, &CoopClientBookChanges, &CoopClientBookOrderPending,
	&SendCoopClientBookOrder, &CaptureCoopClientStockPanelsView};
const CoopClientShopSource* source = &Own;

struct Order
{
	CoopShopOrder what = CoopShopOrder::Leave;
	CoopBookWriter bytes;
	Clock::time_point asked{};
	std::uint32_t table = 0; // a deal: the one the player looked at
};

enum class Box : std::uint8_t { None, Notice, Question, Deposit, LeaveGame };

struct Shop
{
	// What the server says.
	CoopShopState state;
	std::vector<CoopShopKeeper> keepers;
	std::uint64_t changes = 0;
	bool read = false;

	// Of this shop, also while its screen is down.
	std::uint32_t noRoom = 0;    // the last one the player was told of
	std::uint32_t asked = 0;     // the last question the player was shown
	std::uint32_t gaveUp = 0;    // the shop this machine cannot show
	std::deque<Order> orders;
	std::wstring notice;
	bool deposit = false, leaveGame = false;

	// The way to the screen.
	std::uint32_t waitsFor = 0;
	Clock::time_point since{}, panelGone{};
	int clear = 0;

	// The screen.
	bool shown = false, drew = false, served = false, closing = false;
	bool stale = true; // the pages have more than the picture
	std::uint32_t table = 0; // the picture's
	std::uint64_t handSeen = 0, goodsSeen = 0;
	std::vector<INVENTORY_IN_SLOT> goods;
	std::size_t dealersOffer = 0, playersOffer = 0;
	INVENTORY_IN_SLOT hand;
	CoopItem handItem;
	std::wstring words;
	bool talks = false;
	Box box = Box::None;
	std::uint32_t boxAsks = 0;
	std::uint32_t worldSeconds = 0;
	int dealersBoxes = 0, playersBoxes = 0;
	// Stock's item box over the merc panel: what of it was up in the last frame, and where the
	// mouse with something on it has to stay when no question of the box stands any more.
	int itemBox = 0;
	bool mouseFreed = false;
	SGPRect mouseArea{};

	void (*tell)(const wchar_t* text) = nullptr;
	void (*leave)() = nullptr;
};

Shop& TheShop()
{
	static Shop* const shop = new Shop;
	return *shop;
}

bool Mine(const Shop& shop) noexcept { return shop.state.shop != 0 && shop.state.mine; }

// ---- What the server says ------------------------------------------------------------

void ReadState(Shop& shop)
{
	const std::uint64_t changes = source->changes(CoopBookChapter::Shop);
	if (shop.read && changes == shop.changes) return;
	shop.read = true;
	shop.changes = changes;
	shop.stale = true;
	CoopShopState state;
	if (const CoopBookPage* const page = source->page(CoopBookChapter::Shop, CoopShopStatePage);
		!page || !ReadCoopShopState(page->bytes, state)) state = {};
	if (const CoopBookPage* const page = source->page(CoopBookChapter::Shop, CoopShopKeepersPage);
		!page || !ReadCoopShopKeepers(page->bytes, shop.keepers)) shop.keepers.clear();
	if (state.shop != shop.state.shop)
	{
		shop.noRoom = shop.asked = 0;
		shop.orders.clear();
		shop.notice.clear();
		shop.deposit = shop.leaveGame = false;
	}
	shop.state = std::move(state);
}

std::uint64_t Revision(std::uint8_t number)
{
	const CoopBookPage* const page = source->page(CoopBookChapter::Shop, number);
	return page ? page->revision : 0;
}

constexpr std::size_t PagesFor(std::size_t slots) { return (slots + CoopShopSlotsPerPage - 1) / CoopShopSlotsPerPage; }

// `visit(slot, what lies there)` for everything on the pages from `first` on.
template <class Visit> void ReadSlots(const Shop& shop, std::uint8_t first, std::size_t slots, Visit&& visit)
{
	for (std::size_t number = 0; number < PagesFor(slots); ++number)
	{
		const CoopBookPage* const bytes = source->page(CoopBookChapter::Shop, static_cast<std::uint8_t>(first + number));
		CoopShopPage page;
		if (!bytes || bytes->bytes.empty() || !ReadCoopShopPage(bytes->bytes, page) || page.shop != shop.state.shop) continue;
		for (const CoopShopSlot& slot : page.slots)
			if (const std::size_t at = number * CoopShopSlotsPerPage + slot.place; at < slots) visit(at, slot);
	}
}

INVENTORY_IN_SLOT Build(const Shop& shop, const CoopShopSlot& from, UINT8 area)
{
	INVENTORY_IN_SLOT slot;
	if (from.item >= MAXITEMS) return slot;
	slot.fActive = TRUE;
	slot.sItemIndex = static_cast<INT16>(from.item);
	slot.uiFlags = from.flags;
	slot.ubLocationOfObject = area;
	slot.bSlotIdInOtherLocation = from.pocket;
	slot.ubIdOfMercWhoOwnsTheItem = from.owner;
	slot.uiItemPrice = from.price;
	slot.uiRepairDoneTime = from.repairDone;
	if (from.count) (void)BuildCoopItem(WholeCoopShopItem(from), slot.ItemObject, SoldierID{shop.state.customer.slot});
	return slot;
}

void Release(INVENTORY_IN_SLOT& slot)
{
	ReleaseCoopItem(slot.ItemObject);
	slot.initialize();
}

// One of the two offers as the pages have it now. What lay there before is released last,
// so that a pack that stays has its pockets all the time.
std::size_t TakeOffer(const Shop& shop, INVENTORY_IN_SLOT* area, int boxes, std::uint8_t first, UINT8 place)
{
	std::vector<INVENTORY_IN_SLOT> now(static_cast<std::size_t>((std::max)(boxes, 0)));
	std::size_t count = 0;
	ReadSlots(shop, first, (std::min)(now.size(), MaximumCoopShopBoxes), [&](std::size_t at, const CoopShopSlot& slot) {
		now[at] = Build(shop, slot, place);
		++count;
	});
	for (std::size_t at = 0; at < now.size(); ++at) std::swap(area[at], now[at]);
	for (INVENTORY_IN_SLOT& before : now) Release(before);
	return count;
}

void TakeGoods(Shop& shop)
{
	std::uint64_t seen = shop.state.goods + 1u;
	for (std::size_t number = 0; number < PagesFor(shop.state.goods); ++number)
		seen = (seen ^ Revision(static_cast<std::uint8_t>(CoopShopGoodsPages + number))) * 1099511628211ull;
	if (seen == shop.goodsSeen) return;
	shop.goodsSeen = seen;
	std::vector<INVENTORY_IN_SLOT> before(shop.state.goods);
	std::swap(before, shop.goods);
	ReadSlots(shop, CoopShopGoodsPages, shop.goods.size(), [&](std::size_t at, const CoopShopSlot& slot) {
		shop.goods[at] = Build(shop, slot, ARMS_DEALER_INVENTORY);
	});
	if (shop.shown) RefreshShopScreenGoods();
	for (INVENTORY_IN_SLOT& slot : before) Release(slot);
}

void TakeHand(Shop& shop)
{
	const std::uint64_t seen = Revision(CoopShopHandPage) + 1;
	if (seen == shop.handSeen) return;
	shop.handSeen = seen;
	DropShopScreenHand();
	INVENTORY_IN_SLOT before = std::move(shop.hand);
	shop.hand.initialize();
	shop.handItem = {};
	ReadSlots(shop, CoopShopHandPage, 1, [&](std::size_t, const CoopShopSlot& slot) {
		shop.hand = Build(shop, slot, PLAYERS_INVENTORY);
		if (slot.count) shop.handItem = WholeCoopShopItem(slot);
	});
	if (shop.hand.sItemIndex && shop.hand.ItemObject.exists())
	{
		gMoveingItem = shop.hand;
		HoldShopScreenHand(shop.state.handFromDealer ? TRUE : FALSE);
	}
	Release(before);
}

bool LooksAtGoods() { return InItemDescriptionBox() && pShopKeeperItemDescObject != nullptr; }

// The table as the pages have it. Stock's description box points into it: it waits for that.
void TakeTable(Shop& shop)
{
	if (!shop.stale || LooksAtGoods()) return;
	shop.stale = false;
	const CoopShopState& state = shop.state;
	shop.table = state.table;
	gArmsDealerStatus[state.dealer].uiArmsDealersCash = state.dealersCash;
	gfUserHasRequestedToLeave = state.leaving ? TRUE : FALSE;
	shop.dealersOffer = TakeOffer(shop, ArmsDealerOfferArea, gDealersOfferActiveRegions, CoopShopDealersOfferPages, ARMS_DEALER_OFFER_AREA);
	shop.playersOffer = TakeOffer(shop, PlayersOfferArea, gPlayersOfferActiveRegions, CoopShopPlayersOfferPages, PLAYERS_OFFER_AREA);
	TakeGoods(shop);
	TakeHand(shop);
	gubSkiDirtyLevel = SKI_DIRTY_LEVEL2;
}

// The client knows no more of the dealer than the server tells: stock's loader of the
// profiles also starts a campaign.
void PutDealer(const CoopShopState& state)
{
	const UINT8 profile = armsDealerInfo[state.dealer].ubShopKeeperID;
	if (profile == NO_PROFILE || profile >= NUM_PROFILES || !state.face.family) return;
	MERCPROFILESTRUCT& person = gMercProfiles[profile];
	person.Type = state.face.family == 2 ? PROFILETYPE_IMP : PROFILETYPE_NPC;
	person.ubFaceIndex = state.face.index;
	person.usEyesX = state.face.bigSpots.eyesX;
	person.usEyesY = state.face.bigSpots.eyesY;
	person.usMouthX = state.face.bigSpots.mouthX;
	person.usMouthY = state.face.bigSpots.mouthY;
	// InitFace takes up to two seconds off.
	person.uiBlinkFrequency = state.face.blinkEvery < 2000 ? 3000 : state.face.blinkEvery;
	person.uiExpressionFrequency = state.face.expressionEvery ? state.face.expressionEvery : 2000;
	std::size_t at = 0;
	for (; at + 1 < std::size(person.zNickname) && at < state.name.size(); ++at) person.zNickname[at] = static_cast<CHAR16>(state.name[at]);
	person.zNickname[at] = 0;
}

// ---- What the player orders ----------------------------------------------------------

void Ask(CoopShopOrder what, CoopBookWriter bytes)
{
	Shop& shop = TheShop();
	if (shop.orders.size() < MostWaiting) shop.orders.push_back({what, std::move(bytes), Clock::now()});
}

CoopBookWriter ForShop()
{
	CoopBookWriter order;
	order.u32(TheShop().state.shop);
	return order;
}

void SendOrders(Shop& shop)
{
	if (shop.orders.empty() || source->pending()) return;
	Order& first = shop.orders.front();
	if (Clock::now() - first.asked > OrderPatience)
	{
		// What was asked for so long ago was meant for another picture.
		if (first.what == CoopShopOrder::Answer) shop.asked = 0;
		shop.orders.clear();
		shop.dealersBoxes = shop.playersBoxes = 0;
		shop.notice = L"The server cannot be reached at the moment. That was not sent.";
		return;
	}
	CoopBookWriter bytes = first.bytes;
	// Behind other clicks a deal names the table as it is when those are done.
	if (first.what == CoopShopOrder::Deal) bytes.u32(first.table ? first.table : shop.state.table);
	if (source->send(CoopShopOrderKind(first.what), bytes, 0)) shop.orders.pop_front();
}

void Click(CoopShopPlace place, UINT16 slot, bool right)
{
	const Shop& shop = TheShop();
	const INVENTORY_IN_SLOT* there = nullptr;
	switch (place)
	{
		case CoopShopPlace::Goods: if (slot < shop.goods.size()) there = &shop.goods[slot]; break;
		case CoopShopPlace::DealersOffer: if (slot < gDealersOfferActiveRegions) there = &ArmsDealerOfferArea[slot]; break;
		case CoopShopPlace::PlayersOffer: if (slot < gPlayersOfferActiveRegions) there = &PlayersOfferArea[slot]; break;
	}
	if (!there) return;
	CoopShopClick click;
	click.shop = shop.state.shop;
	click.place = place;
	click.slot = slot;
	click.right = right;
	click.all = _KeyDown(SHIFT) != FALSE;
	click.item = static_cast<std::uint16_t>(there->sItemIndex);
	CoopBookWriter order;
	WriteCoopShopClick(order, click);
	Ask(CoopShopOrder::Click, std::move(order));
}

// What stock's callbacks tell instead of doing it.
void Pressed(ShopScreenPart part, UINT16 slot, BOOLEAN right)
{
	const Shop& shop = TheShop();
	if (shop.closing) return;
	switch (part)
	{
		case ShopScreenPart::Goods: Click(CoopShopPlace::Goods, slot, right != FALSE); break;
		case ShopScreenPart::DealersOffer: Click(CoopShopPlace::DealersOffer, slot, right != FALSE); break;
		case ShopScreenPart::PlayersOffer: Click(CoopShopPlace::PlayersOffer, slot, right != FALSE); break;
		case ShopScreenPart::Transaction:
		{
			const bool first = shop.orders.empty() && !source->pending();
			Ask(CoopShopOrder::Deal, ForShop());
			if (first) TheShop().orders.back().table = shop.table;
			break;
		}
		case ShopScreenPart::Leave: Ask(CoopShopOrder::Leave, ForShop()); break;
		case ShopScreenPart::Quiet:
			// Ending the line here also ends it there.
			if (!shop.talks || !EndCoopClientLine()) Ask(CoopShopOrder::Quiet, ForShop());
			break;
	}
}

void Fill() { gpTempDealersInventory = TheShop().goods; }

INT32 Money(BOOLEAN intel)
{
	const CoopShopState& state = TheShop().state;
	return intel ? state.intel : state.money;
}

BOOLEAN Reaches(const TacticalActor& merc)
{
	const CoopShopState& state = TheShop().state;
	return state.inReach && state.customer == GetJa2TacticalEntityId(merc) ? TRUE : FALSE;
}

UINT32 Minute() { return TheShop().worldSeconds / 60; }

constexpr ShopScreenHost Host{&Pressed, &Fill, &Money, &Reaches, &Minute};

// ---- Stock's boxes over the shop -----------------------------------------------------

void QuestionAnswered(UINT8 answer)
{
	Shop& shop = TheShop();
	CoopBookWriter order = ForShop();
	order.u32(shop.boxAsks);
	order.flag(answer == MSG_BOX_RETURN_YES || answer == MSG_BOX_RETURN_OK);
	Ask(CoopShopOrder::Answer, std::move(order));
}

void DepositAnswered(UINT8 answer)
{
	if (answer == MSG_BOX_RETURN_YES) Ask(CoopShopOrder::Deposit, ForShop());
}

void LeaveGameAnswered(UINT8 answer)
{
	if (answer == MSG_BOX_RETURN_YES && TheShop().leave) TheShop().leave();
}

// Stock captures what lies under a box when it is made: only over a finished picture.
void OpenBox(Shop& shop)
{
	if (gfInMsgBox) return;
	const CoopShopState& state = shop.state;
	shop.box = Box::None;
	if (state.question && state.question != shop.asked)
	{
		shop.asked = shop.boxAsks = state.question;
		shop.box = Box::Question;
		AskShopScreenQuestion(static_cast<ShopTableQuestion>(state.asks), state.amount, &QuestionAnswered);
	}
	else if (state.noRoom != shop.noRoom)
	{
		shop.noRoom = state.noRoom;
		shop.box = Box::Notice;
		TellShopScreenNoRoom();
	}
	else if (!shop.notice.empty())
	{
		shop.box = Box::Notice;
		TellShopScreen(shop.notice.c_str());
		shop.notice.clear();
	}
	else if (std::exchange(shop.deposit, false) && gMoveingItem.sItemIndex && gMoveingItem.ItemObject.exists() &&
		Item[gMoveingItem.sItemIndex].usItemClass == IC_MONEY)
	{
		shop.box = Box::Deposit;
		AskShopScreenDeposit(gMoveingItem.ItemObject[0]->data.money.uiMoneyAmount, &DepositAnswered);
	}
	else if (std::exchange(shop.leaveGame, false))
	{
		shop.box = Box::LeaveGame;
		AskShopScreenToLeaveGame(&LeaveGameAnswered);
	}
	SetPendingNewScreen(NO_PENDING_SCREEN);
}

void BoxGone(Shop& shop)
{
	shop.box = Box::None;
	SetPendingNewScreen(NO_PENDING_SCREEN);
	CoopClientStockPanelsDirty();
	gubSkiDirtyLevel = SKI_DIRTY_LEVEL2;
}

// Nobody answers it: the server's question comes again with the next picture, as long as it stands.
void CloseBox(Shop& shop)
{
	if (!gfInMsgBox) return;
	if (shop.box == Box::Question) shop.asked = 0;
	const auto screen = OverrideCurrentScreen(MSG_BOX_SCREEN);
	gMsgBox.ExitCallback = nullptr;
	gMsgBox.bHandled = MSG_BOX_RETURN_NO;
	for (int frame = 0; gfInMsgBox && frame < 3; ++frame) (void)MessageBoxScreenHandle();
	BoxGone(shop);
}

void BoxFrame(Shop& shop)
{
	const auto screen = OverrideCurrentScreen(MSG_BOX_SCREEN);
	PumpJA2Clock();
	const auto x = static_cast<UINT16>(gusMouseXPos), y = static_cast<UINT16>(gusMouseYPos);
	MouseSystemHook(MOUSE_POS, x, y, _LeftButtonDown, _RightButtonDown);
	InputAtom event;
	// Everything but the keys, which the box reads itself: whatever nobody takes, a turn of
	// the wheel or the second half of a double-click, would keep all that comes after it.
	constexpr UINT32 Keys = KEY_DOWN | KEY_UP | KEY_REPEAT;
	while (DequeueSpecificEvent(&event, 0xffffu & ~Keys) == TRUE)
		MouseSystemHook(event.usEvent, x, y, _LeftButtonDown, _RightButtonDown);
	(void)MessageBoxScreenHandle();
	if (!gfInMsgBox) BoxGone(shop);
	SetPendingNewScreen(NO_PENDING_SCREEN);
}

// ---- The mouse and the keys ----------------------------------------------------------

bool Under(const MOUSE_REGION& region, std::int32_t x, std::int32_t y) noexcept
{
	return (region.uiFlags & MSYS_REGION_EXISTS) && (region.uiFlags & MSYS_REGION_ENABLED) &&
		x >= region.RegionTopLeftX && x <= region.RegionBottomRightX && y >= region.RegionTopLeftY && y <= region.RegionBottomRightY;
}

// A pocket of the customer, and what lies in it. Null when stock takes no click on it.
const OBJECTTYPE* PocketAt(const Shop& shop, std::size_t slot)
{
	const TacticalActor* const merc = ResolveJa2TacticalEntity(shop.state.customer);
	// Hatched out: the thing is on the player's side of the table, and this is where it came from.
	return !merc || slot >= merc->inventory().size() ||
		ShouldSoldierDisplayHatchOnItem(merc->identity().profile(), static_cast<INT16>(slot)) ? nullptr : &merc->inventory()[slot];
}

void AskAboutPocket(CoopShopOrder what, const CoopShopPocket& pocket)
{
	CoopBookWriter order;
	WriteCoopShopPocket(order, pocket);
	Ask(what, std::move(order));
}

CoopShopPocket Pocket(const Shop& shop, std::size_t slot, std::uint16_t item)
{
	CoopShopPocket pocket;
	pocket.shop = shop.state.shop;
	pocket.pocket = static_cast<std::uint8_t>(slot);
	pocket.item = item;
	return pocket;
}

// What the player did in stock's item box, its stack popup and its money box.
void ServeItemBox(Shop& shop)
{
	using Kind = CoopClientItemBoxWish::Kind;
	for (CoopClientItemBoxWish wish; TakeCoopClientItemBoxWish(wish);)
	{
		if (wish.merc != shop.state.customer) continue;
		const OBJECTTYPE* const lies = wish.slot == NoItemBoxSlot ? nullptr : PocketAt(shop, wish.slot);
		CoopBookWriter order;
		switch (wish.kind)
		{
			case Kind::None: break;
			case Kind::Order:
				WriteCoopShopThing(order, {shop.state.shop, wish.order.heldSlot == CoopShopHandSlot, wish.order});
				Ask(CoopShopOrder::Thing, std::move(order));
				break;
			case Kind::TakeMoney:
				WriteCoopShopMoney(order, {shop.state.shop, wish.slot, wish.amount});
				Ask(CoopShopOrder::Money, std::move(order));
				break;
			case Kind::Lift:
				if (lies && lies->exists())
				{
					CoopShopPocket pocket = Pocket(shop, wish.slot, lies->usItem);
					// All of the money in the box is no part of a stack, and stock offers it to nobody.
					pocket.all = wish.object == AnyItemBoxObject;
					pocket.object = wish.object;
					pocket.offer = !pocket.all && !_KeyDown(CTRL);
					AskAboutPocket(CoopShopOrder::Take, pocket);
				}
				break;
			case Kind::Place:
				if (lies && gMoveingItem.sItemIndex)
					AskAboutPocket(CoopShopOrder::Put, Pocket(shop, wish.slot, static_cast<std::uint16_t>(gMoveingItem.sItemIndex)));
				break;
			case Kind::Tell: shop.notice = wish.words; break;
		}
	}
}

// SMInvClickCallback: what a press on a pocket of the merc does while stock's shop is open.
void PressPocket(Shop& shop, std::size_t slot)
{
	const OBJECTTYPE* const lies = PocketAt(shop, slot);
	if (!lies) return;
	if (_KeyDown(CTRL))
	{
		if (lies->exists()) AskAboutPocket(CoopShopOrder::Tidy, Pocket(shop, slot, lies->usItem));
	}
	else if (gMoveingItem.sItemIndex)
	{
		// Onto a thing it belongs to: stock opens that one's box, or asks whether the two
		// shall become one. With Alt they change places all the same.
		if (_KeyDown(ALT) || !OfferCoopClientItemBox(shop.state.customer, static_cast<std::uint8_t>(slot)))
			AskAboutPocket(CoopShopOrder::Put, Pocket(shop, slot, static_cast<std::uint16_t>(gMoveingItem.sItemIndex)));
	}
	else if (lies->exists())
	{
		CoopShopPocket pocket = Pocket(shop, slot, lies->usItem);
		pocket.all = _KeyDown(SHIFT) != FALSE;
		pocket.offer = true;
		AskAboutPocket(CoopShopOrder::Take, pocket);
	}
}

std::uint32_t AccountMoney() { return static_cast<std::uint32_t>((std::max)(TheShop().state.money, 0)); }

void ChangeCustomer(const Shop& shop, TacticalEntityId merc)
{
	if (!merc.valid() || merc == shop.state.customer) return;
	CoopBookWriter order = ForShop();
	order.u16(merc.slot);
	order.u32(merc.incarnation);
	Ask(CoopShopOrder::Customer, std::move(order));
}

// Whoever trades next has other things.
void CloseItemBoxes()
{
	if (LooksAtGoods()) DeleteItemDescriptionBox();
	else CloseCoopClientItemBox();
}

void Mouse(Shop& shop, const InputAtom& event)
{
	CoopClientPanelPress press;
	const bool button = HandleCoopClientStockPanelsInput(event, press);
	if (press.action == TacticalPanelAction::PreviousMerc || press.action == TacticalPanelAction::NextMerc)
	{
		CloseItemBoxes();
		ChangeCustomer(shop, press.target);
	}
	ServeItemBox(shop);
	const bool right = event.usEvent == RIGHT_BUTTON_UP;
	if (button || (event.usEvent != LEFT_BUTTON_DOWN && !right) || LooksAtGoods() || gfSMDisableForItems) return;
	const auto x = static_cast<std::int32_t>(_EvMouseX(&event)), y = static_cast<std::int32_t>(_EvMouseY(&event));
	if (!right && Under(gSM_SELMERCMoneyRegion, x, y))
	{
		if (gMoveingItem.sItemIndex) shop.deposit = true;
		else (void)OpenCoopClientMoneyBox(shop.state.customer, AccountMoney);
		return;
	}
	for (std::size_t slot = 0; slot < std::size(gSMInvRegion); ++slot)
		if (Under(gSMInvRegion[slot], x, y))
		{
			if (!right) PressPocket(shop, slot);
			else if (PocketAt(shop, slot)) (void)OpenCoopClientItemPocket(shop.state.customer, static_cast<std::uint8_t>(slot), _KeyDown(CTRL) != FALSE);
			ServeItemBox(shop);
			return;
		}
}

// Stock's Space passes over whoever has no merc panel.
TacticalEntityId NextCustomer(const Shop& shop)
{
	TacticalEntityId next = shop.state.customer;
	for (int step = 0; step < CODE_MAXIMUM_NUMBER_OF_PLAYER_SLOTS; ++step)
	{
		next = CoopClientStockPanelsStep(next, true, false);
		if (!next.valid() || next == shop.state.customer) return {};
		if (!CoopClientMercPanelRefused(next)) return next;
	}
	return {};
}

// GetShopKeeperInterfaceUserInput.
void Key(Shop& shop, const InputAtom& event)
{
	switch (event.usParam)
	{
		case ESC: Pressed(ShopScreenPart::Leave, 0, FALSE); break;
		case SPACE:
			CloseItemBoxes();
			ChangeCustomer(shop, NextCustomer(shop));
			gubSkiDirtyLevel = SKI_DIRTY_LEVEL2;
			break;
		case 'x':
			if ((event.usKeyState & ALT_DOWN) != 0) shop.leaveGame = true;
			break;
		default: break;
	}
}

void Input(Shop& shop)
{
	ServeItemBox(shop);
	for (InputAtom event; DequeueEvent(&event);)
	{
		if (CoopClientItemBoxAsks())
		{
			// A question of the item box takes everything; a button of the panel that was down
			// when it came is not down any more.
			CoopClientPanelPress press;
			(void)HandleCoopClientItemBoxInput(event);
			if (event.usEvent == LEFT_BUTTON_UP || event.usEvent == RIGHT_BUTTON_UP) (void)HandleCoopClientStockPanelsInput(event, press);
			ServeItemBox(shop);
		}
		else if (event.usEvent == KEY_DOWN) Key(shop, event);
		else if (event.usEvent != KEY_UP && event.usEvent != KEY_REPEAT) Mouse(shop, event);
	}
}

// Stock lets the mouse go before it asks something: a question stands where a mouse with
// something on it may not go.
void FreeMouse(Shop& shop)
{
	if (CoopClientItemBoxAsks())
	{
		if (!IsCursorRestricted()) return;
		GetRestrictedClipCursor(&shop.mouseArea);
		FreeMouseCursor(FALSE);
		shop.mouseFreed = true;
	}
	else if (std::exchange(shop.mouseFreed, false) && gMoveingItem.sItemIndex) RestrictMouseCursor(&shop.mouseArea);
}

// The item box reaches over stock's table where the screen is low, and its menu always may.
void FollowItemBox(Shop& shop)
{
	const int now = (CoopClientItemBoxOpen() ? 1 : 0) + (gfItemDescTransformPopupVisible ? 2 : 0) + (CoopClientItemBoxAsks() ? 4 : 0);
	if (std::exchange(shop.itemBox, now) != now) gubSkiDirtyLevel = SKI_DIRTY_LEVEL2;
}

// ---- The screen ----------------------------------------------------------------------

// Stock's shop asks for the selected merc: the customer, while it runs.
class Customer
{
public:
	explicit Customer(TacticalEntityId merc) noexcept : before_(gusSelectedSoldier) { gusSelectedSoldier = SoldierID{merc.slot}; }
	~Customer() { gusSelectedSoldier = before_; }
	Customer(const Customer&) = delete;
	Customer& operator=(const Customer&) = delete;

private:
	SoldierID before_;
};

// The dealer's words, as long as they are heard, and their mouth.
void Talk(Shop& shop)
{
	const CoopClientShopSpeech line = CoopClientShopLine();
	std::wstring words = line.text ? line.text : L"";
	// Stock puts its own quote marks around them.
	if (words.size() > 1 && words.front() == L'"' && words.back() == L'"') words = words.substr(1, words.size() - 2);
	shop.talks = line.talking;
	ShowShopScreenTalks(line.talks ? TRUE : FALSE, line.pauses ? TRUE : FALSE);
	if (words == shop.words || LooksAtGoods()) return;
	shop.words = std::move(words);
	ShowShopScreenWords(shop.words.c_str());
	gubSkiDirtyLevel = SKI_DIRTY_LEVEL2;
}

// Where stock's screen has its boxes depends on how large it is; the server counts them.
void TellBoxes(Shop& shop)
{
	const int most = static_cast<int>(MaximumCoopShopBoxes);
	const int dealers = (std::min)(gDealersOfferActiveRegions, most), players = (std::min)(gPlayersOfferActiveRegions, most);
	if (dealers <= 0 || players <= 0 || (shop.dealersBoxes == dealers && shop.playersBoxes == players)) return;
	shop.dealersBoxes = dealers;
	shop.playersBoxes = players;
	if (shop.state.dealersBoxes == dealers && shop.state.playersBoxes == players) return;
	CoopBookWriter order = ForShop();
	order.u8(static_cast<std::uint8_t>(dealers));
	order.u8(static_cast<std::uint8_t>(players));
	Ask(CoopShopOrder::Boxes, std::move(order));
}

void Suspend(Shop& shop) noexcept
{
	if (!shop.shown) return;
	shop.shown = shop.drew = false;
	shop.closing = true;
	try
	{
		const auto screen = OverrideCurrentScreen(SHOPKEEPER_SCREEN);
		const Customer customer(shop.state.customer);
		CloseBox(shop);
		CloseCoopClientItemBox();
		RenderCoopClientItemBoxQuestion(true);
		for (INVENTORY_IN_SLOT* const area : {ArmsDealerOfferArea, PlayersOfferArea})
			for (int box = 0; box < (std::max)(gDealersOfferActiveRegions, gPlayersOfferActiveRegions); ++box) Release(area[box]);
		CloseShopScreen();
		for (INVENTORY_IN_SLOT& slot : shop.goods) Release(slot);
		Release(shop.hand);
	}
	catch (...) {}
	shop.goods.clear();
	shop.handItem = {};
	shop.itemBox = 0;
	shop.mouseFreed = false;
	shop.dealersOffer = shop.playersOffer = 0;
	shop.words.clear();
	shop.talks = false;
	shop.stale = true;
	shop.handSeen = shop.goodsSeen = 0;
	shop.waitsFor = 0;
	gfUserHasRequestedToLeave = FALSE;
	BindShopScreenHost(nullptr);
	shop.closing = false;
	SetPendingNewScreen(NO_PENDING_SCREEN);
	EmptyBackgroundRects();
	SetRenderFlags(RENDER_FLAG_FULL);
	fInterfacePanelDirty = DIRTYLEVEL2;
	CoopClientStockPanelsDirty();
	MarkButtonsDirty();
	InvalidateScreen();
}

// This machine cannot show the shop: the merc says goodbye, and the player learns why.
void GiveUp(Shop& shop)
{
	std::fprintf(stderr, "[co-op client] stock's shop screen cannot be shown here\n");
	const std::uint32_t number = shop.state.shop;
	Suspend(shop);
	shop.gaveUp = number;
	shop.orders.clear();
	Ask(CoopShopOrder::Leave, ForShop());
	if (shop.tell) shop.tell(L"The shop cannot be shown on this computer. Your merc leaves it.");
}

// Stock's panel of the customer for this frame. False: there is none.
bool PreparePanel(Shop& shop, CoopClientStockPanelsView& view)
{
	if (!source->panels(view)) return false;
	shop.worldSeconds = view.worldSeconds;
	view.merc = view.selected = shop.state.customer;
	view.heldSlot = 65535;
	view.heldElsewhere = shop.shown && shop.handItem.exists() ? &shop.handItem : nullptr;
	view.heldElsewhereSlot = CoopShopHandSlot;
	view.cursor = TacticalPanelAction::None;
	view.goesOn = {};
	view.covered = false;
	PrepareCoopClientStockPanels(view);
	return CoopClientMercPanelShown() && ResolveJa2TacticalEntity(shop.state.customer);
}

void DrawPanel(const CoopClientStockPanelsView& view)
{
	(void)RenderCoopClientStockPanels();
	RenderCoopClientRadar(*view.snapshot);
}

bool Open(Shop& shop, bool clear)
{
	const auto now = Clock::now();
	if (shop.waitsFor != shop.state.shop)
	{
		shop.waitsFor = shop.state.shop;
		shop.since = now;
		shop.clear = 0;
	}
	// The battle's last picture stays behind stock's screen: one without a talk panel on it.
	shop.clear = clear ? shop.clear + 1 : 0;
	if (shop.clear < 2 && now - shop.since < PicturePatience) return false;
	// The battle's item box is none of the shop's.
	CloseCoopClientItemBox();
	CoopClientStockPanelsView view;
	if (!PreparePanel(shop, view))
	{
		if (now - shop.since > PanelPatience) GiveUp(shop);
		return false;
	}
	const Customer customer(shop.state.customer);
	const auto screen = OverrideCurrentScreen(SHOPKEEPER_SCREEN);
	PutDealer(shop.state);
	BindShopScreenHost(&Host);
	// The merc panel is higher than the team panel that was there.
	ColorFillVideoSurfaceArea(FRAME_BUFFER, 0, SCREEN_HEIGHT - INV_INTERFACE_HEIGHT, SCREEN_WIDTH, SCREEN_HEIGHT, 0);
	CoopClientStockPanelsDirty();
	DrawPanel(view);
	shop.handSeen = shop.goodsSeen = 0;
	TakeGoods(shop);
	const bool trader = armsDealerInfo[shop.state.dealer].ubShopKeeperID == NO_PROFILE;
	OpenShopScreen(static_cast<INT8>(shop.state.dealer), trader ? shop.state.trader.slot : static_cast<UINT16>(NOBODY.i));
	(void)ShopKeeperScreenHandle();
	SetPendingNewScreen(NO_PENDING_SCREEN);
	if (!ShopScreenIsUp())
	{
		BindShopScreenHost(nullptr);
		GiveUp(shop);
		return false;
	}
	shop.shown = true;
	shop.stale = true;
	shop.dealersBoxes = shop.playersBoxes = 0;
	shop.panelGone = {};
	// The offers and the hand come with the next picture.
	gubSkiDirtyLevel = SKI_DIRTY_LEVEL2;
	return true;
}

void Frame(Shop& shop)
{
	const Customer customer(shop.state.customer);
	// Somebody else answered it, or what it asked about is gone.
	if (gfInMsgBox && shop.box == Box::Question && shop.state.question != shop.boxAsks) CloseBox(shop);
	if (gfInMsgBox)
	{
		BoxFrame(shop);
		return;
	}
	const auto screen = OverrideCurrentScreen(SHOPKEEPER_SCREEN);
	CoopClientStockPanelsView view;
	if (!PreparePanel(shop, view))
	{
		// A picture of the battle may lie between two soldiers; the shop does not wait long.
		const auto now = Clock::now();
		if (shop.panelGone == Clock::time_point{}) shop.panelGone = now;
		else if (now - shop.panelGone > PanelPatience) GiveUp(shop);
		for (InputAtom event; DequeueEvent(&event);) {}
		return;
	}
	shop.panelGone = {};
	if (!shop.shown) return;
	TellBoxes(shop);
	TakeTable(shop);
	Input(shop);
	TakeTable(shop);
	Talk(shop);
	FreeMouse(shop);
	FollowItemBox(shop);
	RestoreBackgroundRects();
	const bool whole = gubSkiDirtyLevel == SKI_DIRTY_LEVEL2 || gfRenderScreenOnNextLoop;
	if (!LooksAtGoods())
	{
		// Stock keeps the whole picture as its background: the panel is whole on it, too.
		if (whole) CoopClientStockPanelsDirty();
		DrawPanel(view);
	}
	(void)ShopKeeperScreenHandle();
	SetPendingNewScreen(NO_PENDING_SCREEN);
	// The table may have been drawn over the upper edge of the item box.
	if (whole && CoopClientItemBoxOpen()) CoopClientStockPanelsDirty();
	RenderCoopClientItemBoxQuestion(true);
	if (!LooksAtGoods() && !CoopClientItemBoxAsks()) OpenBox(shop);
}

bool Serve(Shop& shop, bool clear)
{
	ReadState(shop);
	if (!Mine(shop))
	{
		Suspend(shop);
		return false;
	}
	SendOrders(shop);
	if (shop.gaveUp == shop.state.shop) return false;
	if (!shop.shown && !Open(shop, clear)) return false;
	if (shop.drew) Frame(shop);
	shop.drew = shop.shown;
	return shop.shown;
}
}

CoopClientShopTurn::CoopClientShopTurn() noexcept { TheShop().served = false; }

CoopClientShopTurn::~CoopClientShopTurn()
{
	if (!TheShop().served) Suspend(TheShop());
}

bool ServeCoopClientShop(bool clear, void (*tell)(const wchar_t* text), void (*leave)()) noexcept
{
	Shop& shop = TheShop();
	// Only the battle can stand behind a shop.
	if (GetCurrentScreen() != GAME_SCREEN) return false;
	try
	{
		shop.tell = tell;
		shop.leave = leave;
		shop.served = Serve(shop, clear);
		return shop.served;
	}
	catch (const std::exception& error)
	{
		std::fprintf(stderr, "[co-op client] the shop was closed: %s\n", error.what());
	}
	catch (...) {}
	// The dealer would wait for this merc for ever.
	try
	{
		if (Mine(shop) && shop.gaveUp != shop.state.shop) GiveUp(shop);
	}
	catch (...) {}
	Suspend(shop);
	shop.gaveUp = shop.state.shop;
	return false;
}

bool CoopClientShopOpen() noexcept { return TheShop().drew; }
bool CoopClientShopBoxUp() noexcept { return TheShop().shown && gfInMsgBox; }

TacticalEntityId CoopClientShopCustomer() noexcept
{
	return TheShop().shown ? TheShop().state.customer : TacticalEntityId{};
}

bool RefreshCoopClientShopCursor() noexcept
{
	const Shop& shop = TheShop();
	std::uint32_t picture = 0;
	std::uint16_t frame = 0;
	if (!gfInMsgBox && !CoopClientItemBoxAsks() && shop.hand.sItemIndex &&
		FullEngineCoopClientItemCursorGraphic(static_cast<std::uint16_t>(shop.hand.sItemIndex), picture, frame) &&
		SetPresentationItemCursor(picture, frame)) return true;
	return SetPresentationCursorFromDatabase(CURSOR_NORMAL) != FALSE;
}

void SuspendCoopClientShop() noexcept { Suspend(TheShop()); }

bool CoopClientTrades() noexcept
{
	try
	{
		ReadState(TheShop());
		return Mine(TheShop());
	}
	catch (...) { return false; }
}

const wchar_t* CoopClientShopWord(TacticalEntityId person) noexcept
{
	try
	{
		Shop& shop = TheShop();
		ReadState(shop);
		for (const CoopShopKeeper& keeper : shop.keepers)
			if (keeper.person == person) return ShopWordFor(keeper.kind);
	}
	catch (...) {}
	return nullptr;
}

bool CoopClientDealerBusy(TacticalEntityId person) noexcept
{
	try
	{
		Shop& shop = TheShop();
		ReadState(shop);
		return shop.state.shop && !shop.state.mine && person.valid() && shop.state.trader == person;
	}
	catch (...) { return false; }
}

bool TakeCoopClientShopAnswer(const CoopBookAnswer& answer)
{
	Shop& shop = TheShop();
	switch (answer.outcome)
	{
		case CoopBookOutcome::Applied: return true;
		case CoopBookOutcome::Stale:
			// The table changed in the meantime, and the new one is on the screen already. Whoever
			// agreed to a deal has to know that there was none.
			if (answer.kind != CoopShopOrderKind(CoopShopOrder::Deal) && answer.kind != CoopShopOrderKind(CoopShopOrder::Answer)) return true;
			break;
		case CoopBookOutcome::Refused:
			// Stock says nothing when a click leads nowhere, and the dealer speaks for themselves.
			if (answer.text.empty()) return true;
			break;
		case CoopBookOutcome::NotNow:
		case CoopBookOutcome::Lost:
			// The question still stands there.
			if (answer.kind == CoopShopOrderKind(CoopShopOrder::Answer)) shop.asked = 0;
			// Nobody clicked for that one: it is told again.
			if (answer.kind == CoopShopOrderKind(CoopShopOrder::Boxes))
			{
				shop.dealersBoxes = shop.playersBoxes = 0;
				return true;
			}
			break;
		default: break;
	}
	const wchar_t* const text = CoopClientBookAnswerText(answer);
	if (!shop.shown || !text) return false;
	shop.notice = text;
	return true;
}

void UseCoopClientShopSource(const CoopClientShopSource* other) noexcept
{
	Suspend(TheShop());
	source = other ? other : &Own;
	TheShop().read = false;
}

CoopClientShopView CaptureCoopClientShop() noexcept
{
	const Shop& shop = TheShop();
	CoopClientShopView view;
	view.shop = shop.state.mine ? shop.state.shop : 0;
	view.shown = shop.shown;
	view.box = CoopClientShopBoxUp();
	view.words = !shop.words.empty();
	view.talks = shop.talks;
	view.goods = shop.goods.size();
	view.dealersOffer = shop.dealersOffer;
	view.playersOffer = shop.playersOffer;
	view.held = static_cast<std::uint16_t>(shop.hand.sItemIndex);
	view.waiting = shop.orders.size();
	return view;
}
