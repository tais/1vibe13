// Stock's own shop screen on the co-op client, over stock's own merc panel and without an
// installed game: what the server tells is on it, every click that would move something comes
// out as an order and changes nothing here, stock's boxes ask what the server asks, and a
// screen that goes down leaves nothing behind.
// Run as `640` (the old inventory and attachments), `1024` or `1280`.

// The pictures, the screen, the book, the mercs and their things are those of the item box's test.
#define COOP_ITEM_BOX_MAIN ItemBoxMain
#include "native_coop_item_box_tests.cpp"

#include "CoopClientShop.h"

#include "Arms Dealer Init.h"
#include "LaptopSave.h"
#include "Interface Control.h"
#include "MessageBoxScreen.h"
#include "ShopHost.h"
#include "ShopKeeper Interface.h"
#include "Soldier Profile Constants.h"

#include <Multiplayer/CoopShop.h>

extern MOUSE_REGION gDealersInventoryMouseRegions[], gDealersOfferSlotsMouseRegions[], gPlayersOfferSlotsMouseRegions[];
extern MOUSE_REGION gArmsDealersFaceMouseRegions;
extern UINT32 guiSKI_TransactionButton, guiSKI_DoneButton;
extern INT8 gbSelectedArmsDealerID;
extern BOOLEAN gfInMsgBox;
extern UINT16 gfAltState;
void QueuePureEvent(UINT16 ubInputEvent, UINT32 usParam, UINT32 uiParam);

namespace
{
constexpr UINT8 FranzId = 124, ArnieId = 128, FranzFace = 41;
constexpr UINT8 FranzShop = ARMS_DEALER_FRANZ, ArnieShop = 14;
constexpr UINT32 BigFaceColour = FROMRGB(20, 160, 90);

// ---- The server ---------------------------------------------------------------------

CoopShopState Trade;
std::uint64_t Changes = 1;
struct Sent
{
	CoopShopOrder what{};
	std::vector<std::uint8_t> bytes;
};
std::vector<Sent> Orders_;
std::wstring Told_;
int Left = 0;
bool Under_way = false; // the server has not answered the last order yet

std::uint64_t ShopChanges(CoopBookChapter) { return Changes; }
bool ShopPending() { return Under_way; }
bool ShopSend(std::uint16_t kind, const CoopBookWriter& order, std::uint64_t)
{
	for (unsigned number = 0; number < 16; ++number)
		if (CoopShopOrderKind(static_cast<CoopShopOrder>(number)) == kind) Orders_.push_back({static_cast<CoopShopOrder>(number), order.bytes()});
	return true;
}
bool ShopPanels(CoopClientStockPanelsView& output)
{
	output = View;
	return true;
}
constexpr CoopClientShopSource Server{&PageOf, &ShopChanges, &ShopPending, &ShopSend, &ShopPanels};

void Say()
{
	CoopBookWriter page;
	WriteCoopShopState(page, Trade);
	Put(CoopBookChapter::Shop, CoopShopStatePage, page.bytes());
	++Changes;
}
void Lay(std::uint8_t number, const std::vector<CoopShopSlot>& slots)
{
	CoopBookWriter page;
	WriteCoopShopPage(page, Trade.shop, slots);
	Put(CoopBookChapter::Shop, number, page.bytes());
	++Changes;
}
CoopShopSlot Lies(std::uint8_t place, const OBJECTTYPE& object, std::uint32_t price, std::uint8_t flags = 0, std::int16_t pocket = -1)
{
	CoopShopSlot slot;
	slot.place = place;
	slot.item = object.usItem;
	slot.flags = flags;
	slot.price = price;
	slot.pocket = pocket;
	if (pocket >= 0) slot.owner = 12;
	slot.object = CaptureCoopItem(object);
	slot.count = static_cast<std::uint8_t>(slot.object.units.size());
	return slot;
}

// ---- The player ---------------------------------------------------------------------

bool Turn(bool clear = true)
{
	++guiGameCycleCounter;
	gfRenderFullThisFrame = FALSE;
	const CoopClientShopTurn turn;
	return ServeCoopClientShop(clear, [](const wchar_t* text) { Told_ = text ? text : L""; }, [] { ++Left; });
}
// Whatever is asked for is sent in the frame after it.
bool Turns(int count = 2)
{
	bool served = true;
	for (int turn = 0; turn < count; ++turn) served = Turn() && served;
	return served;
}
// The battle has the screen for two frames before the shop stands there again.
bool Back()
{
	(void)Turns(4);
	return Turns();
}
void Tap(Point at, bool right = false)
{
	const UINT32 where = static_cast<UINT32>(at.y) << 16 | static_cast<UINT32>(at.x);
	BOOLEAN& button = right ? gfRightButtonState : gfLeftButtonState;
	button = TRUE;
	QueuePureEvent(right ? RIGHT_BUTTON_DOWN : LEFT_BUTTON_DOWN, 0, where);
	(void)Turn();
	button = FALSE;
	QueuePureEvent(right ? RIGHT_BUTTON_UP : LEFT_BUTTON_UP, 0, where);
	(void)Turns(2);
}
void Tap(const MOUSE_REGION& region, bool right = false) { Tap(Middle(region), right); }
void Type(UINT32 key)
{
	QueuePureEvent(KEY_DOWN, key, 0);
	(void)Turns(2);
}
class Holding
{
public:
	explicit Holding(int key) : key_(key) { gfKeyState[key_] = TRUE; }
	~Holding() { gfKeyState[key_] = FALSE; }
	Holding(const Holding&) = delete;
	Holding& operator=(const Holding&) = delete;

private:
	int key_;
};

bool Silent()
{
	if (Orders_.empty()) return true;
	for (const Sent& order : Orders_) std::printf("     order %u of %zu bytes\n", static_cast<unsigned>(order.what), order.bytes.size());
	Orders_.clear();
	return false;
}
// The one order that was sent since the last look.
Sent Asked(CoopShopOrder what)
{
	Sent order;
	if (Orders_.size() == 1 && Orders_[0].what == what) order = Orders_[0];
	else
	{
		std::printf("     not the one order %u\n", static_cast<unsigned>(what));
		(void)Silent();
	}
	Orders_.clear();
	return order;
}
bool AskedClick(CoopShopPlace place, std::uint16_t slot, std::uint16_t item, bool all = false)
{
	CoopShopClick click;
	return ReadCoopShopClick(Asked(CoopShopOrder::Click).bytes, click) && click.shop == Trade.shop && click.place == place && click.slot == slot &&
		click.item == item && click.all == all && !click.right;
}
bool AskedPocket(CoopShopOrder what, int slot, std::uint16_t item, bool all = false, bool offer = false)
{
	CoopShopPocket pocket;
	return ReadCoopShopPocket(Asked(what).bytes, pocket) && pocket.shop == Trade.shop && pocket.pocket == slot && pocket.item == item &&
		pocket.all == all && pocket.offer == offer && pocket.object == AnyItemBoxObject;
}

// Whether a picture of this colour is anywhere in there.
bool Somewhere(const MOUSE_REGION& region, UINT32 colour)
{
	const auto wanted = static_cast<UINT32>(Get16BPPColor(colour));
	for (int y = region.RegionTopLeftY; y <= region.RegionBottomRightY; ++y)
		for (int x = region.RegionTopLeftX; x <= region.RegionBottomRightX; ++x)
		{
			const auto there = static_cast<UINT32>(At(x, y));
			bool same = true;
			for (unsigned part = 0; part < 32; part += 8)
				same = same && std::abs(static_cast<int>(there >> part & 255) - static_cast<int>(wanted >> part & 255)) <= 1;
			if (same) return true;
		}
	return false;
}

// What stock's screen would touch in the game itself.
std::vector<std::uint8_t> Everything()
{
	std::vector<std::uint8_t> bytes = Campaign();
	Put32(bytes, static_cast<std::size_t>(LaptopSaveInfo.iCurrentBalance));
	Put32(bytes, gArmsDealersInventory.size() > FranzShop ? gArmsDealersInventory[FranzShop].size() : 0);
	return bytes;
}

void DrawShopFiles(const std::filesystem::path& root)
{
	std::filesystem::create_directories(root / "FACES" / "33FACE");
	const std::filesystem::path pictures = root / "INTERFACE";
	for (const char* const name : {"itemcrossout", "TradeScrollArrows", "TradeButtons", "msgboxbuttons"})
		Picture(pictures / (std::string(name) + ".sti"), 16, 16, 16, OtherColour);
	Picture(root / "FACES" / ("b" + std::to_string(FranzFace) + ".sti"), 8, 90, 100, BigFaceColour);
	for (const char* const name : {"12", "13", "14", "15"})
		Picture(root / "FACES" / "33FACE" / (std::string(name) + ".sti"), 1, 20, 20, FaceColour);
}

void Dealers()
{
	gArmsDealersInventory.resize(NUM_ARMS_DEALERS);
	for (ARMS_DEALER_INFO& dealer : armsDealerInfo) dealer.ubShopKeeperID = NO_PROFILE;
	armsDealerInfo[FranzShop].ubShopKeeperID = FranzId;
	armsDealerInfo[FranzShop].ubTypeOfArmsDealer = ARMS_DEALER_BUYS_SELLS;
	armsDealerInfo[FranzShop].dBuyModifier = 0.7f;
	armsDealerInfo[FranzShop].dSellModifier = 1.1f;
	armsDealerInfo[FranzShop].uiFlags = ARMS_DEALER_GIVES_CHANGE;
	armsDealerInfo[ArnieShop].ubShopKeeperID = ArnieId;
	armsDealerInfo[ArnieShop].ubTypeOfArmsDealer = ARMS_DEALER_REPAIRS;
	armsDealerInfo[ArnieShop].uiFlags = ARMS_DEALER_GIVES_CHANGE | ARMS_DEALER_HAS_NO_INVENTORY;
}

bool ShopIsUp() { return CaptureCoopClientShop().shown && CoopClientShopOpen() && (guiTacticalInterfaceFlags & INTERFACE_SHOPKEEP_INTERFACE); }

// The first picture, the counted boxes, and nothing asked for beyond that.
bool OpenIt(std::uint8_t dealer)
{
	++Trade.shop;
	Trade.dealer = dealer;
	Trade.mine = Trade.inReach = true;
	Trade.trader = {200, 9};
	Trade.customer = Id(0);
	Trade.face = {};
	Trade.face.family = 1;
	Trade.face.index = FranzFace;
	Trade.name = L"Franz";
	Trade.dealersCash = 4000;
	Trade.money = 5000;
	Trade.goods = 0;
	Trade.question = Trade.noRoom = 0;
	Trade.leaving = Trade.handFromDealer = false;
	Trade.dealersBoxes = Trade.playersBoxes = 0;
	for (const std::uint8_t page : {CoopShopHandPage, CoopShopDealersOfferPages, CoopShopPlayersOfferPages, CoopShopGoodsPages}) Lay(page, {});
	if (dealer == FranzShop)
	{
		Trade.goods = 2;
		Lay(CoopShopGoodsPages, {Lies(0, Gun(), 700), Lies(1, Thing(FIRSTAIDKIT, 3), 60)});
	}
	Say();
	(void)Turns(6);
	const Sent boxes = Asked(CoopShopOrder::Boxes);
	CHECK(boxes.bytes.size() == 6 && boxes.bytes[4] > 0 && boxes.bytes[5] > 0, "the server learns how many boxes the screen has");
	if (boxes.bytes.size() == 6)
	{
		Trade.dealersBoxes = boxes.bytes[4];
		Trade.playersBoxes = boxes.bytes[5];
		Say();
	}
	return Turns() && ShopIsUp() && GetCurrentScreen() == GAME_SCREEN && Silent();
}
void ShutIt(int buttons)
{
	const std::uint32_t number = Trade.shop;
	Trade = {};
	Say();
	CHECK(!Turn() && !CaptureCoopClientShop().shown && !(guiTacticalInterfaceFlags & INTERFACE_SHOPKEEP_INTERFACE) && !gpItemPointer &&
		!gfInMsgBox, "the server closes the shop, and the screen goes");
	CHECK(!Turn() && !CoopClientShopOpen() && Silent(), "for good");
	CHECK(Frame() && Buttons() == buttons, "nothing of it stays");
	Trade.shop = number;
}

void Table(int buttons)
{
	std::puts("the table");
	Carry(Pocket, Thing(FIRSTAIDKIT, 2));
	Carry(Other, Gun());
	(void)Frame();
	const std::vector<std::uint8_t> before = Everything();
	CHECK(!Turn(false) && Silent(), "without a shop there is none");
	CHECK(OpenIt(FranzShop), "stock's shop screen opens");
	if (!ShopIsUp()) return;
	CHECK(CaptureCoopClientShop().goods == 2 && Somewhere(gDealersInventoryMouseRegions[0], GunColour) &&
		Somewhere(gDealersInventoryMouseRegions[1], KitColour), "the goods lie there");
	CHECK(Somewhere(gArmsDealersFaceMouseRegions, BigFaceColour) && gbSelectedArmsDealerID == FranzShop, "with their dealer's face");
	CHECK(CoopClientShopCustomer() == Id(0) && CoopClientMercPanelShown() && CoopClientTrades(), "over the panel of whoever trades");

	Tap(gDealersInventoryMouseRegions[1]);
	CHECK(AskedClick(CoopShopPlace::Goods, 1, FIRSTAIDKIT), "a click on the goods is an order");
	{
		const Holding shift(SHIFT);
		Tap(gDealersInventoryMouseRegions[0]);
	}
	CHECK(AskedClick(CoopShopPlace::Goods, 0, SW38, true), "with Shift for all of it");
	CHECK(CaptureCoopClientShop().dealersOffer == 0 && Everything() == before, "and nothing moves here");

	// The server moved one of the bandages, and a bundle of the merc's is on offer for it.
	Lay(CoopShopGoodsPages, {Lies(0, Gun(), 700), Lies(1, Thing(FIRSTAIDKIT, 2), 60)});
	Lay(CoopShopDealersOfferPages, {Lies(0, Thing(FIRSTAIDKIT), 60)});
	Lay(CoopShopPlayersOfferPages, {Lies(0, Thing(FIRSTAIDKIT, 2), 90, ARMS_INV_PLAYERS_ITEM_HAS_VALUE, Pocket)});
	Trade.table = 12;
	Say();
	CHECK(Turns() && CaptureCoopClientShop().dealersOffer == 1 && CaptureCoopClientShop().playersOffer == 1 &&
		Somewhere(gDealersOfferSlotsMouseRegions[0], KitColour) && Somewhere(gPlayersOfferSlotsMouseRegions[0], KitColour), "then both offers show it");
	Tap(gDealersOfferSlotsMouseRegions[0]);
	CHECK(AskedClick(CoopShopPlace::DealersOffer, 0, FIRSTAIDKIT), "it can go back");
	Tap(gPlayersOfferSlotsMouseRegions[0]);
	CHECK(AskedClick(CoopShopPlace::PlayersOffer, 0, FIRSTAIDKIT), "from both sides");
	Tap(gSMInvRegion[Pocket]);
	Tap(gSMInvRegion[Pocket], true);
	CHECK(Silent() && !CoopClientItemBoxOpen(), "but its pocket is hatched out until then");
	CHECK(ButtonList[guiSKI_TransactionButton] != nullptr, "stock's button for the deal");
	if (ButtonList[guiSKI_TransactionButton]) Tap(ButtonList[guiSKI_TransactionButton]->Area);
	const Sent deal = Asked(CoopShopOrder::Deal);
	CHECK(deal.bytes.size() == 8 && deal.bytes[4] == 12, "asks for this table and no other");

	// Stock's question, answered with stock's keys; a double-click or a turn of the wheel blocks nothing.
	for (const bool yes : {false, true})
	{
		Trade.question += 1;
		Trade.asks = static_cast<std::uint8_t>(ShopTableQuestion::PayFromAccount);
		Trade.amount = 60;
		Say();
		CHECK(Turns() && CaptureCoopClientShop().box, "the server's question is stock's box");
		QueuePureEvent(LEFT_BUTTON_DBL_CLK, 0, 0);
		QueuePureEvent(MOUSE_WHEEL_UP, 0, 0);
		Type(yes ? ENTER : ESC);
		(void)Turns();
		const Sent answer = Asked(CoopShopOrder::Answer);
		CHECK(answer.bytes.size() == 9 && answer.bytes[4] == Trade.question && answer.bytes[8] == (yes ? 1 : 0) &&
			!CaptureCoopClientShop().box, "and the player's answer the order");
	}
	Trade.question += 1;
	Say();
	CHECK(Turns() && CaptureCoopClientShop().box && CoopClientShopBoxUp(), "one more");
	{
		const CoopClientShopTurn away;
	}
	CHECK(!CaptureCoopClientShop().box && !CoopClientShopBoxUp() && !gfInMsgBox && Silent(), "goes with the screen when something else needs it");
	CHECK(Back() && CaptureCoopClientShop().box && Silent(), "and stands there again when the shop is back");
	Trade.question = 0;
	Say();
	CHECK(Turns() && !CaptureCoopClientShop().box && Silent(), "that nobody has to answer any more");
	Trade.noRoom = 1;
	Say();
	CHECK(Turns() && CaptureCoopClientShop().box, "stock's word that there is no room");
	Type(ENTER);
	CHECK(Turns() && !CaptureCoopClientShop().box && Silent(), "is only read");

	// A shared question or a page over the battle: the screen goes, and comes back.
	{
		const CoopClientShopTurn away;
	}
	CHECK(!CaptureCoopClientShop().shown && !(guiTacticalInterfaceFlags & INTERFACE_SHOPKEEP_INTERFACE), "something else needs the screen");
	CHECK(Back() && ShopIsUp() && CaptureCoopClientShop().dealersOffer == 1 && Silent(), "then it is back with the same table");
	CHECK(Everything() == before, "all that without a change here");
	ShutIt(buttons);
}

void Pockets(int buttons)
{
	std::puts("the pockets");
	Carry(Pocket, Thing(FIRSTAIDKIT, 2));
	Carry(Other, Gun());
	(void)Frame();
	CHECK(OpenIt(FranzShop), "the shop is open");
	if (!ShopIsUp()) return;
	Tap(gSMInvRegion[Pocket]);
	CHECK(AskedPocket(CoopShopOrder::Take, Pocket, FIRSTAIDKIT, false, true), "a click offers one of the stack");
	{
		const Holding shift(SHIFT);
		Tap(gSMInvRegion[Pocket]);
	}
	CHECK(AskedPocket(CoopShopOrder::Take, Pocket, FIRSTAIDKIT, true, true), "with Shift all");
	{
		const Holding ctrl(CTRL);
		Tap(gSMInvRegion[Pocket]);
	}
	CHECK(AskedPocket(CoopShopOrder::Tidy, Pocket, FIRSTAIDKIT), "Ctrl tidies them");

	// Stock's popup of a stack, and stock's box of a single thing.
	Tap(gSMInvRegion[Pocket], true);
	Controls box = Seen();
	CHECK(box.kind == Controls::Kind::Stack && box.cells.size() >= 2 && Silent(), "a right-click spreads the stack out");
	if (box.cells.size() >= 2)
	{
		Tap(box.cells[1]);
		CoopShopPocket one;
		CHECK(ReadCoopShopPocket(Asked(CoopShopOrder::Take).bytes, one) && one.pocket == Pocket && one.object == 1 && one.offer && !one.all,
			"and each of them can be offered");
	}
	CloseCoopClientItemBox();
	CHECK(Turns() && Silent(), "closed");
	Tap(gSMInvRegion[Other], true);
	box = Seen();
	CHECK(box.kind == Controls::Kind::Box && box.item == SW38 && box.slot == Other && ShopIsUp() && Silent(), "the gun's box opens over the shop");
	if (box.ammunition.x >= 0)
	{
		Tap(box.ammunition);
		CoopShopThing out;
		CHECK(ReadCoopShopThing(Asked(CoopShopOrder::Thing).bytes, out) && !out.hand && out.order.act == ItemBoxAct::Ammunition &&
			out.order.slot == Other && out.order.item == SW38 && out.order.there == 5, "its magazine comes out by order");
	}
	Tap(Corner(), true);
	CHECK(!CoopClientItemBoxOpen() && Silent(), "a right-click closes it");

	// Something in hand, that lies in no pocket.
	Lay(CoopShopHandPage, {Lies(0, Thing(SILENCER), 0)});
	Say();
	CHECK(Turns() && CaptureCoopClientShop().held == SILENCER && gpItemPointer && gpItemPointer->usItem == SILENCER, "the server puts a silencer in hand");
	Tap(gSMInvRegion[SMALLPOCK3POS]);
	CHECK(AskedPocket(CoopShopOrder::Put, SMALLPOCK3POS, SILENCER), "a click puts it into a pocket");
	Tap(gSMInvRegion[Other]);
	box = Seen();
	CHECK(box.kind == Controls::Kind::Box && box.item == SW38 && !box.places.empty() && Silent(), "over the gun it opens the gun's box");
	if (!box.places.empty())
	{
		Tap(box.places[0]);
		CoopShopThing on;
		CHECK(ReadCoopShopThing(Asked(CoopShopOrder::Thing).bytes, on) && on.hand && on.order.act == ItemBoxAct::Attach && on.order.slot == Other &&
			on.order.place == 0 && on.order.item == SW38, "where it can be fitted");
	}
	Tap(Corner(), true);
	{
		const Holding alt(ALT);
		Tap(gSMInvRegion[Other]);
	}
	CHECK(AskedPocket(CoopShopOrder::Put, Other, SILENCER), "with Alt the two change places");
	OBJECTTYPE money = Thing(MONEY);
	money[0]->data.money.uiMoneyAmount = 300;
	Lay(CoopShopHandPage, {Lies(0, money, 300)});
	Say();
	CHECK(Turns() && CaptureCoopClientShop().held == MONEY, "money in hand");
	Tap(gSM_SELMERCMoneyRegion);
	CHECK(CaptureCoopClientShop().box, "stock asks before it goes to the account");
	Type('y');
	(void)Turns();
	CHECK(Asked(CoopShopOrder::Deposit).bytes.size() == 4, "yes");
	Lay(CoopShopHandPage, {});
	Say();
	CHECK(Turns() && !CaptureCoopClientShop().held && !gpItemPointer, "the hand is empty again");
	Tap(gSM_SELMERCMoneyRegion);
	box = Seen();
	CHECK(box.money && box.remaining == 5000 && box.moneyButtons.size() == 4, "the account's money box");
	if (box.moneyButtons.size() == 4)
	{
		Tap(box.moneyButtons[1]);
		Tap(box.moneyButtons[3]);
		CoopShopMoney taken;
		CHECK(ReadCoopShopMoney(Asked(CoopShopOrder::Money).bytes, taken) && taken.pocket == CoopShopAccount && taken.amount == 100, "a hundred out of it");
	}

	// The keys of stock's shop.
	Type(SPACE);
	Sent next = Asked(CoopShopOrder::Customer);
	CHECK(next.bytes.size() == 10 && next.bytes[4] != Id(0).slot, "Space is the next merc");
	Type(ESC);
	CHECK(Asked(CoopShopOrder::Leave).bytes.size() == 4, "Esc says goodbye");
	if (ButtonList[guiSKI_DoneButton]) Tap(ButtonList[guiSKI_DoneButton]->Area);
	CHECK(Asked(CoopShopOrder::Leave).bytes.size() == 4, "as stock's button does");
	gfAltState = ALT_DOWN;
	Type('x');
	gfAltState = 0;
	CHECK(Turns() && CaptureCoopClientShop().box && Left == 0, "Alt+X asks first");
	Type('y');
	CHECK(Turns() && Left == 1 && Silent(), "and then this player leaves the game");
	ShutIt(buttons);
	Drop(Pocket);
	Drop(Other);
}

void Others(int buttons)
{
	std::puts("other dealers");
	CHECK(OpenIt(ArnieShop), "a repairman's screen");
	OBJECTTYPE broken = Gun();
	broken[0]->data.gun.bGunStatus = 40;
	CoopShopSlot job = Lies(0, broken, 200, ARMS_INV_ITEM_NOT_REPAIRED_YET);
	job.owner = 12;
	job.repairDone = View.worldSeconds / 60 + 90;
	Trade.goods = 1;
	Lay(CoopShopGoodsPages, {job});
	Say();
	CHECK(Turns(3) && CaptureCoopClientShop().goods == 1 && Somewhere(gDealersInventoryMouseRegions[0], GunColour), "with what he works on");
	ShutIt(buttons);

	// The other player's: nothing opens here.
	Trade = {};
	Trade.shop = 90;
	Trade.dealer = FranzShop;
	Trade.trader = {200, 9};
	Trade.customer = Id(2);
	Say();
	CHECK(!Turn() && !CoopClientTrades() && CoopClientDealerBusy({200, 9}) && !CoopClientDealerBusy({201, 9}) && Silent(), "the dealer is busy with them");
	CoopBookWriter keepers;
	WriteCoopShopKeepers(keepers, {{{200, 9}, ARMS_DEALER_BUYS_SELLS}, {{201, 9}, ARMS_DEALER_REPAIRS}});
	Put(CoopBookChapter::Shop, CoopShopKeepersPage, keepers.bytes());
	++Changes;
	const wchar_t* const sells = CoopClientShopWord({200, 9});
	const wchar_t* const repairs = CoopClientShopWord({201, 9});
	CHECK(sells && repairs && std::wcscmp(sells, repairs) != 0 && !CoopClientShopWord({202, 9}), "stock's words for who trades and who repairs");
	ShutIt(buttons);
}

// The server's table changes under the player's hand, and an order may get lost on the way.
void Late(int buttons)
{
	std::puts("late");
	CHECK(OpenIt(FranzShop), "the shop is open");
	if (!ShopIsUp()) return;
	const auto shows = [](std::uint32_t table, std::uint32_t price) {
		Lay(CoopShopDealersOfferPages, {Lies(0, Thing(FIRSTAIDKIT), price)});
		Trade.table = table;
		Say();
	};
	shows(20, 60);
	CHECK(Turns() && CaptureCoopClientShop().dealersOffer == 1 && ButtonList[guiSKI_TransactionButton], "a bandage on the table");
	if (!ButtonList[guiSKI_TransactionButton]) return;
	const Point deal = Middle(ButtonList[guiSKI_TransactionButton]->Area);
	const UINT32 where = static_cast<UINT32>(deal.y) << 16 | static_cast<UINT32>(deal.x);
	const auto agree = [&] {
		gfLeftButtonState = TRUE;
		QueuePureEvent(LEFT_BUTTON_DOWN, 0, where);
		(void)Turn();
		gfLeftButtonState = FALSE;
		QueuePureEvent(LEFT_BUTTON_UP, 0, where);
		(void)Turn();
	};
	agree();
	CHECK(Orders_.empty() && CaptureCoopClientShop().waiting == 1, "a deal goes out in the next frame");
	shows(21, 90);
	(void)Turn();
	Sent order = Asked(CoopShopOrder::Deal);
	CHECK(order.bytes.size() == 8 && order.bytes[4] == 20, "about the table the player saw, not the one that came meanwhile");

	// Behind a click that is still on its way it is about what that click makes of the table.
	(void)Turns();
	Under_way = true;
	Tap(gDealersInventoryMouseRegions[1]);
	agree();
	CHECK(Orders_.empty() && CaptureCoopClientShop().waiting == 2, "one order after the other");
	shows(22, 120);
	Under_way = false;
	(void)Turns(3);
	CHECK(Orders_.size() == 2 && Orders_[0].what == CoopShopOrder::Click && Orders_[1].what == CoopShopOrder::Deal &&
		Orders_[1].bytes.size() == 8 && Orders_[1].bytes[4] == 22, "and the deal is about the table after the click");
	Orders_.clear();

	const auto answers = [](CoopShopOrder what, CoopBookOutcome outcome) {
		CoopBookAnswer answer;
		answer.kind = CoopShopOrderKind(what);
		answer.outcome = outcome;
		return TakeCoopClientShopAnswer(answer);
	};
	CHECK(answers(CoopShopOrder::Click, CoopBookOutcome::Stale) && Turns() && !CaptureCoopClientShop().box, "a click that came too late says nothing, as stock's");
	for (const CoopShopOrder what : {CoopShopOrder::Deal, CoopShopOrder::Answer})
	{
		CHECK(answers(what, CoopBookOutcome::Stale) && Turns() && CaptureCoopClientShop().box, "whoever agreed is told that there was no deal");
		Type(ENTER);
		CHECK(Turns() && !CaptureCoopClientShop().box && Silent(), "and has read it");
	}
	Trade.question = 5;
	Trade.asks = static_cast<std::uint8_t>(ShopTableQuestion::PayFromAccount);
	Trade.amount = 60;
	Say();
	CHECK(Turns() && CaptureCoopClientShop().box, "a question");
	Type(ENTER);
	(void)Turns();
	order = Asked(CoopShopOrder::Answer);
	CHECK(order.bytes.size() == 9 && order.bytes[4] == 5 && order.bytes[8] == 1, "is answered");
	CHECK(answers(CoopShopOrder::Answer, CoopBookOutcome::Lost) && Turns() && CaptureCoopClientShop().box, "and asked again when the answer got lost");
	Trade.question = 0;
	Say();
	(void)Turns();
	Type(ENTER);
	CHECK(Turns() && !CaptureCoopClientShop().box && Silent(), "until it is settled");

	// Nobody clicked for the number of boxes: it is told again without a word.
	Trade.dealersBoxes = Trade.playersBoxes = 0;
	Say();
	CHECK(answers(CoopShopOrder::Boxes, CoopBookOutcome::Lost) && Turns() && !CaptureCoopClientShop().box &&
		Asked(CoopShopOrder::Boxes).bytes.size() == 6, "the server learns the number of boxes in the end");
	ShutIt(buttons);
}

int RunShop(int argc, char** argv)
{
	const int width = argc > 1 ? std::atoi(argv[1]) : 1024;
	NewInventory = width != 640;
	GameContext& game = GetGameContext();
	const bool running = game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning();
	CHECK(running, "the runtime starts");
	if (!running) return 1;
	Folder folder;
	DrawFiles(folder.root);
	DrawBoxFiles(folder.root);
	DrawShopFiles(folder.root);
	if (!InitializeMemoryManager() || !InitializeFileManager(NULL) || !Mount(folder.root))
	{
		std::puts("FAIL: no files");
		return 1;
	}
	if (width == 640) Screen(_640x480, 640, 480, 640);
	else if (width == 1280) Screen(_1280x720, 1280, 720, 800);
	else Screen(_1024x768, 1024, 768, 1024);
	is_networked = is_client = is_server = false;
	gGameOptions.ubInventorySystem = NewInventory ? INVENTORY_NEW : INVENTORY_OLD;
	gGameOptions.ubAttachmentSystem = NewInventory ? ATTACHMENT_NEW : ATTACHMENT_OLD;
	gGameOptions.ubSquadSize = 6;
	gGameSettings.fOptions[TOPTION_ENHANCED_DESC_BOX] = TRUE;
	gGameExternalOptions.iEnhancedDescriptionBox = 0;
	gGameExternalOptions.ubNumPItems = 3;
	gGameExternalOptions.iStrengthToLiftHalfKilo = 1.0f;
	MakeItems();
	MakeMoreItems();
	Dealers();
	if (!Start() || !InitMercPopupBox()) return 1;
	SetCurrentScreen(GAME_SCREEN);

	auto& repository = GetJa2SoldierRepository();
	repository.initializeSlots();
	ResetJa2TacticalActorRosters();
	ResetJa2TacticalInterruptForNewWorld();
	CHECK(AllocateWorldTileMap(static_cast<std::uint32_t>(WORLD_MAX)), "a world");
	gubWorldMovementCosts = static_cast<UINT8 (*)[MAXDIR][2]>(MemAlloc(static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2));
	if (!gubWorldMovementCosts) return 1;
	std::memset(gubWorldMovementCosts, 0, static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2);
	InitRenderParams(0);
	NotifyJa2TacticalWorldLoaded(1);
	gbPlayerNum = OUR_TEAM;
	const INT32 grid = (WORLD_ROWS / 2) * WORLD_COLS + WORLD_COLS / 2;
	for (std::size_t merc = 0; merc < Mercs; ++merc)
	{
		TacticalActor& soldier = *repository.resolve(merc);
		Dress(soldier, merc, grid + static_cast<INT32>(merc));
		CHECK(AdoptJa2TacticalEntity(soldier), "a merc of the campaign");
		gMercProfiles[12 + merc].ubFaceIndex = static_cast<UINT8>(12 + merc);
		CoopMercSheet sheet = CaptureCoopMercSheet(soldier, merc != 2, true);
		sheet.name = L"Merc";
		Put(CoopBookChapter::MercSheets, static_cast<unsigned>(merc), WriteCoopMercSheet(sheet));
		auto pages = WriteCoopMercItems(CaptureCoopMercItems(soldier, merc != 2), BIGPOCK1POS);
		for (unsigned part = 0; part < pages.size(); ++part)
			Put(CoopBookChapter::MercItems, static_cast<unsigned>(merc) * CoopItemPagesPerMerc + part, std::move(pages[part]));
	}
	CHECK(GetCoopClientMercRecords().take(&PageOf), "the client knows the team");
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0};
	gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{3};
	Told.merc = Id(0);
	Told.full = true;

	const TacticalWorldSnapshot battle = Battle(grid, OUR_TEAM);
	View.snapshot = &battle;
	View.world = View.revision = 1;
	View.own = Mine.data();
	View.ownCount = Mine.size();
	View.selected = View.merc = Id(0);
	View.worldSeconds = 86400 + 8 * 3600;
	View.turnWords = TurnWords;
	gusSelectedSoldier = SoldierID{0};
	CHECK(Frame() && CoopClientMercPanelShown(), "stock's merc panel");
	const int buttons = Buttons();

	UseCoopClientShopSource(&Server);
	Table(buttons);
	Pockets(buttons);
	Late(buttons);
	Others(buttons);
	UseCoopClientShopSource(nullptr);
	CHECK(gusSelectedSoldier == SoldierID{0} && GetCurrentScreen() == GAME_SCREEN && Told_.empty(), "the battle is as it was");

	CloseCoopClientStockPanels();
	GetCoopClientMercRecords().clear();
	CHECK(game.commands().empty() && game.commandJournal().size() == 0, "the shop itself gives no order");
	std::printf("co-op client in stock's shop, %d wide: %s\n", width, failures ? "FAIL" : "PASS");
	return failures ? 1 : 0;
}
}

int main(int argc, char** argv)
{
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	int result = 1;
	try { result = RunShop(argc, argv); }
	catch (const std::exception& error) { std::printf("FAIL: %s\n", error.what()); }
	catch (...) { std::puts("FAIL: an exception"); }
	// Without the game's own end, which takes its window and its tables down in another order.
	std::_Exit(result);
}
