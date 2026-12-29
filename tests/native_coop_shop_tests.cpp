// The co-op server's shop, with stock's own dealers, prices and deals in a data-free
// loaded world: buying, selling, paying, change, a gift, a repair, and a customer who
// drops out in the middle. Whatever happens, no item and no coin is lost or made.
#include "DedicatedCoopShop.h"

#include "Animation Control.h"
#include "Animation Data.h"
#include "Arms Dealer Init.h"
#include "Button System.h"
#include "Campaign Types.h"
#include "CoopItemRecords.h"
#include "CampaignClockAdapter.h"
#include "DedicatedCoopConversation.h"
#include "DedicatedCoopItemGestures.h"
#include "DedicatedCoopMessageLog.h"
#include "DedicatedServerOptions.h"
#include "Dialogue Control.h"
#include "FileMan.h"
#include "Font Control.h"
#include "Font.h"
#include "Game Clock.h"
#include "GameContext.h"
#include "GameInitOptionsScreen.h"
#include "GameSettings.h"
#include "Handle Items.h"
#include "Item Types.h"
#include "Items.h"
#include "LaptopSave.h"
#include "MemMan.h"
#include "mousesystem.h"
#include "NPC.h"
#include "Overhead.h"
#include "Points.h"
#include "Quests.h"
#include "ShopHost.h"
#include "ShopKeeper Interface.h"
#include "ShopTable.h"
#include "Simulation Commands.h"
#include "Soldier Profile Constants.h"
#include "Soldier Profile.h"
#include "SoldierRepository.h"
#include "Squads.h"
#include "Structure Internals.h"
#include "TacticalActor.h"
#include "TacticalActorPendingActionTypes.h"
#include "TacticalActorStateFlags.h"
#include "TacticalActorVisibility.h"
#include "TacticalEntityHost.h"
#include "TacticalInterruptHost.h"
#include "TacticalWorldAdapter.h"
#include "TacticalWorldItemHost.h"
#include "World Items.h"
#include "World Tile Map.h"
#include "connect.h"
#include "faces.h"
#include "finances.h"
#include "interface Dialogue.h"
#include "message.h"
#include "random.h"
#include "renderworld.h"
#include "tiledef.h"
#include "strategic.h"
#include "worlddef.h"

#include <Engine/Core/SimulationRandom.h>
#include <vfs/Core/vfs.h>
#include <vfs/Core/vfs_init.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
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

extern INT8 gbSelectedArmsDealerID;
extern NPCQuoteInfo* gpNPCQuoteInfoArray[NUM_PROFILES];
extern HVOBJECT FontObjs[MAX_FONTS];
extern UINT8 CalcTotalImportantSectors();
extern UINT16 TotalVisitableSurfaceSectors();

using namespace CoopSession;
namespace
{
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)

constexpr UINT16 Rag = 900, Lamp = 901, Knife = 902;
constexpr UINT8 Pocket = 1;
constexpr UINT8 FranzId = 124, ArnieId = 128, IvanId = 7, FoxId = 8, GuestId = 9;
constexpr INT8 FranzShop = ARMS_DEALER_FRANZ, ArnieShop = 14, StoreShop = 45;
constexpr INT32 Balance = 10000, Cash = 5000;

// Stock measures every line it writes for the players.
class Letters
{
public:
	Letters()
	{
		FontTranslationTable* const table = CreateEnglishTransTable();
		CHECK(table && InitializeFontManager(8, table), "a font for stock's messages");
		if (!table) return;
		sizes_.resize(table->usNumberOfSymbols);
		MemFree(table);
		for (ETRLEObject& size : sizes_) { size.usWidth = 6; size.usHeight = 10; }
		font_.usNumberOfObjects = static_cast<UINT16>(sizes_.size());
		font_.pETRLEObject = sizes_.data();
		FontObjs[0] = &font_;
		TINYFONT1 = 0;
	}
	~Letters()
	{
		ClearTacticalMessageQueue();
		FreeGlobalMessageList();
		FontObjs[0] = nullptr;
		TINYFONT1 = before_;
		ShutdownFontManager();
	}
	Letters(const Letters&) = delete;
	Letters& operator=(const Letters&) = delete;

private:
	std::vector<ETRLEObject> sizes_;
	SGPVObject font_{};
	decltype(TINYFONT1) before_ = TINYFONT1;
};

INT32 Middle() { return (WORLD_ROWS / 2) * WORLD_COLS + WORLD_COLS / 2; }

TacticalActor& Person(std::uint16_t slot, UINT8 profile, INT32 grid, INT8 team)
{
	TacticalActor& actor = *GetJa2SoldierRepository().resolve(slot);
	actor.identity().id() = SoldierID{slot};
	actor.identity().incarnation() = 101u + slot;
	actor.identity().profile() = profile;
	actor.identity().bodyType() = REGMALE;
	actor.roster().active() = actor.roster().inSector() = TRUE;
	actor.roster().team() = team;
	actor.roster().side() = 0;
	actor.aiBehavior().neutral() = team == CIV_TEAM;
	actor.assignment().current() = FIRST_SQUAD;
	// Underground no weather is asked for.
	actor.deployment().sectorX() = 9;
	actor.deployment().sectorY() = 9;
	actor.deployment().sectorZ() = 1;
	actor.deployment().vehicleId() = -1;
	actor.position().gridNo() = grid;
	actor.position().level() = FIRST_LEVEL;
	actor.position().direction() = SOUTH;
	actor.pathing().desiredDirection() = SOUTH;
	actor.animationPlayback().state() = STANDING;
	actor.animationPlayback().surface() = 0;
	actor.vitals().health() = actor.vitals().maximumHealth() = 100;
	actor.vitals().breath() = actor.vitals().maximumBreath() = 100;
	actor.actionPoints().current() = actor.actionPoints().initial() = 100;
	actor.renderBindings().faceIndex() = -1;
	gMercProfiles[profile].bLife = gMercProfiles[profile].bLifeMax = 100;
	CHECK(AdoptJa2TacticalEntity(actor), "a person of the fixture is known");
	return actor;
}

void Give(OBJECTTYPE& object, UINT16 item, std::vector<INT16> states)
{
	object.initialize();
	object.usItem = item;
	object.ubNumberOfObjects = static_cast<UINT8>(states.size());
	object.objectStack.resize(states.size());
	for (std::size_t index = 0; index < states.size(); ++index) object[index]->data.objectStatus = states[index];
}

void MakeItems()
{
	gMAXITEMS_READ = Knife + 1;
	const auto item = [](UINT16 number, UINT32 itemClass, UINT16 price) {
		Item[number].usItemClass = itemClass;
		Item[number].ubPerPocket = 4;
		Item[number].ItemSize = 0;
		Item[number].usPrice = price;
	};
	item(Rag, IC_MISC, 400);
	item(Lamp, IC_MISC, 700);
	item(Knife, IC_MISC, 500);
	Item[Knife].usItemFlag |= ITEM_repairable;
	// A gun, what goes on it and what goes into it.
	item(SW38, IC_GUN, 300);
	item(SILENCER, IC_MISC, 200);
	item(CLIP38_6, IC_AMMO, 20);
	Item[SW38].ubPerPocket = 1;
	Item[SW38].ubClassIndex = SW38;
	Item[SW38].ulAvailableAttachmentPoint = 1;
	Item[SILENCER].ulAttachmentPoint = 1;
	Item[SILENCER].usItemFlag |= ITEM_attachment;
	Item[CLIP38_6].ubClassIndex = 1;
	Weapon[SW38].ubCalibre = Magazine[1].ubCalibre = 1;
	Weapon[SW38].ubMagSize = Magazine[1].ubMagSize = 6;
	Weapon[SW38].ubShotsPer4Turns = 10;
	Item[MONEY].usItemClass = IC_MONEY;
	Item[MONEY].ubPerPocket = 1;
	Item[MONEY].ItemSize = 0;
	gGameExternalOptions.guiMaxItemSize = 1;
	LoadBearingEquipment.resize(1);
	LoadBearingEquipment[0].lbePocketIndex.assign(12, Pocket);
	LBEPocketType.resize(VEHICLE_POCKET_TYPE + 1);
	for (POCKETTYPE& pocket : LBEPocketType)
	{
		pocket.pType = 1;
		pocket.ItemCapacityPerSize.assign(2, 4);
	}
	for (const UINT16 gear : {UINT16(DEFAULT_CPACK), UINT16(DEFAULT_BPACK), UINT16(DEFAULT_VEST), UINT16(DEFAULT_THIGH)})
	{
		Item[gear].usItemClass = IC_LBEGEAR;
		Item[gear].ubClassIndex = 0;
	}
}

// Everything there is, wherever it lies: things by number, and money.
using Totals = std::map<unsigned, std::int64_t>;
constexpr unsigned Money = 100000;
void Add(Totals& totals, const OBJECTTYPE& object)
{
	if (!object.exists()) return;
	if (object.usItem == MONEY) totals[Money] += const_cast<OBJECTTYPE&>(object)[0]->data.money.uiMoneyAmount;
	else totals[object.usItem] += object.ubNumberOfObjects;
	for (const StackedObjectData& one : object.objectStack)
		for (const OBJECTTYPE& attachment : one.attachments) Add(totals, attachment);
}
Totals Count()
{
	Totals totals;
	totals[Money] = LaptopSaveInfo.iCurrentBalance;
	for (std::uint16_t slot = 0; slot < 3; ++slot)
	{
		TacticalActor& merc = *GetJa2SoldierRepository().resolve(slot);
		if (merc.roster().active())
			for (int place = 0; place < NUM_INV_SLOTS; ++place) Add(totals, merc.inventory()[place]);
	}
	for (std::size_t index = 0; index < gWorldItems.size(); ++index)
		if (gWorldItems[index].fExists) Add(totals, gWorldItems[index].object);
	for (const INT8 dealer : {FranzShop, ArnieShop, StoreShop})
	{
		totals[Money] += gArmsDealerStatus[dealer].uiArmsDealersCash;
		for (DEALER_SPECIAL_ITEM& item : gArmsDealersInventory[dealer])
			if (item.ItemIsInInventory()) Add(totals, item.object);
	}
	if (!ShopTableIsOpen()) return totals;
	// What is still in its pocket was counted there, and what a seller offers in their list.
	int boxes = 0;
	const INVENTORY_IN_SLOT* area = ShopTablePlayersOffer(boxes);
	for (int slot = 0; slot < boxes; ++slot)
		if (area[slot].fActive && area[slot].bSlotIdInOtherLocation < 0) Add(totals, area[slot].ItemObject);
	area = ShopTableDealersOffer(boxes);
	for (int slot = 0; slot < boxes && gbSelectedArmsDealerID == ArnieShop; ++slot)
		if (area[slot].fActive && area[slot].bSlotIdInOtherLocation < 0) Add(totals, area[slot].ItemObject);
	if (const INVENTORY_IN_SLOT* const held = ShopTableHand()) Add(totals, held->ItemObject);
	return totals;
}

// One player: what the server shows them, and what they order.
struct Player
{
	explicit Player(std::uint8_t number)
	{
		view.player[0] = number;
		view.tactical = true;
		view.worldGeneration = 1;
	}
	void look()
	{
		WriteDedicatedCoopShop(view, book);
		TransportPeer line;
		line.value = 1;
		book.flush(line, 1, [this](const std::uint8_t* bytes, std::size_t size) {
			CoopBookPage page;
			if (DecodeCoopBookPage(bytes, size, page)) pages[page.number] = page.bytes;
			return true;
		});
		state = {};
		if (const auto found = pages.find(CoopShopStatePage); found != pages.end() && !found->second.empty())
			CHECK(ReadCoopShopState(found->second, state), "the state can be read");
	}
	std::vector<CoopShopSlot> slots(std::uint8_t first, std::size_t count)
	{
		std::vector<CoopShopSlot> all;
		for (std::size_t number = 0; number < count; ++number)
			if (const auto found = pages.find(static_cast<std::uint8_t>(first + number)); found != pages.end() && !found->second.empty())
			{
				CoopShopPage page;
				CHECK(ReadCoopShopPage(found->second, page) && page.shop == state.shop, "a page of slots can be read");
				for (CoopShopSlot& slot : page.slots)
				{
					// `place` counts within its page, and these tests need no second one.
					CHECK(number == 0, "one page is enough here");
					all.push_back(slot);
				}
			}
		return all;
	}
	std::vector<CoopShopSlot> goods() { return slots(CoopShopGoodsPages, 64); }
	std::vector<CoopShopSlot> dealersOffer() { return slots(CoopShopDealersOfferPages, 4); }
	std::vector<CoopShopSlot> playersOffer() { return slots(CoopShopPlayersOfferPages, 4); }

	using Run = CoopBookAnswer (*)(const CoopBookView&, const CoopBookOrder&);
	CoopBookOutcome send(Run run, const CoopBookWriter& bytes)
	{
		// As CoopBookServer does: the chapter is written afresh before the order and after it.
		WriteDedicatedCoopShop(view, book);
		CoopBookOrder order;
		order.bytes = bytes.bytes();
		const CoopBookOutcome outcome = run(view, order).outcome;
		look();
		return outcome;
	}
	CoopBookOutcome plain(Run run)
	{
		CoopBookWriter bytes;
		bytes.u32(state.shop);
		return send(run, bytes);
	}
	CoopBookOutcome click(CoopShopPlace place, std::uint16_t slot, std::uint16_t item, bool right = false, bool all = false)
	{
		CoopBookWriter bytes;
		WriteCoopShopClick(bytes, {state.shop, place, slot, right, all, item});
		return send(&ClickDedicatedCoopShop, bytes);
	}
	CoopBookOutcome pocket(Run run, int place, std::uint16_t item, bool all, bool offer)
	{
		CoopBookWriter bytes;
		WriteCoopShopPocket(bytes, {state.shop, static_cast<std::uint8_t>(place), all, offer, item});
		return send(run, bytes);
	}
	CoopBookOutcome takeOne(int place, std::uint16_t item, std::uint8_t object, bool offer)
	{
		CoopBookWriter bytes;
		WriteCoopShopPocket(bytes, {state.shop, static_cast<std::uint8_t>(place), false, offer, item, object});
		return send(&TakeForDedicatedCoopShop, bytes);
	}
	CoopBookOutcome change(ItemBoxOrder order, bool hand)
	{
		CoopBookWriter bytes;
		WriteCoopShopThing(bytes, {state.shop, hand, order});
		return send(&ChangeAtDedicatedCoopShop, bytes);
	}
	CoopBookOutcome money(int place, std::uint32_t amount)
	{
		CoopBookWriter bytes;
		WriteCoopShopMoney(bytes, {state.shop, static_cast<std::uint8_t>(place), amount});
		return send(&TakeMoneyAtDedicatedCoopShop, bytes);
	}
	CoopBookOutcome deal(std::uint32_t table)
	{
		CoopBookWriter bytes;
		bytes.u32(state.shop);
		bytes.u32(table);
		return send(&DealAtDedicatedCoopShop, bytes);
	}
	CoopBookOutcome answer(std::uint32_t question, bool yes)
	{
		CoopBookWriter bytes;
		bytes.u32(state.shop);
		bytes.u32(question);
		bytes.flag(yes);
		return send(&AnswerDedicatedCoopShop, bytes);
	}
	CoopBookOutcome boxes(std::uint8_t dealers, std::uint8_t players)
	{
		CoopBookWriter bytes;
		bytes.u32(state.shop);
		bytes.u8(dealers);
		bytes.u8(players);
		return send(&SizeDedicatedCoopShop, bytes);
	}
	CoopBookOutcome customer(const TacticalActor& merc)
	{
		CoopBookWriter bytes;
		const TacticalEntityId id = GetJa2TacticalEntityId(merc);
		bytes.u32(state.shop);
		bytes.u16(id.slot);
		bytes.u32(id.incarnation);
		return send(&ChangeDedicatedCoopShopCustomer, bytes);
	}

	CoopBookView view;
	CoopBookPublisher book;
	std::map<std::uint8_t, std::vector<std::uint8_t>> pages;
	CoopShopState state;
};

const CoopShopSlot* Find(const std::vector<CoopShopSlot>& slots, std::uint16_t item)
{
	const auto found = std::find_if(slots.begin(), slots.end(), [&](const CoopShopSlot& slot) { return slot.item == item; });
	return found == slots.end() ? nullptr : &*found;
}

void Serve(Player& one, Player& two, bool stays = true)
{
	ServeDedicatedCoopShop({one.view, two.view}, stays);
	one.look();
	two.look();
}

void Strip(TacticalActor& merc)
{
	for (int place = 0; place < NUM_INV_SLOTS; ++place) merc.inventory()[place].initialize();
}
void ClearGround()
{
	for (std::size_t slot = 0; slot < gWorldItems.size(); ++slot)
		if (gWorldItems[slot].fExists) (void)RemoveItemFromPool(gWorldItems[slot].sGridNo, static_cast<INT32>(slot), gWorldItems[slot].ubLevel);
}

void Restock()
{
	for (const INT8 dealer : {FranzShop, ArnieShop, StoreShop})
	{
		gArmsDealersInventory[dealer].clear();
		gArmsDealerStatus[dealer].initialize();
		gArmsDealerStatus[dealer].uiArmsDealersCash = Cash;
	}
	OBJECTTYPE object;
	Give(object, Rag, {100, 100, 100});
	AddObjectToArmsDealerInventory(FranzShop, &object);
	Give(object, Lamp, {60});
	AddObjectToArmsDealerInventory(FranzShop, &object);
}

// The tests before may have spent it all: the books say what there is, so they get the rest.
void RefillAccount()
{
	if (const INT32 missing = Balance - LaptopSaveInfo.iCurrentBalance)
		(void)AddTransactionToPlayersBook(ANONYMOUS_DEPOSIT, 0, GetWorldTotalMin(), missing);
	CHECK(LaptopSaveInfo.iCurrentBalance == Balance, "the account is full again");
}

void Talk(const Player& player, const TacticalActor& merc, UINT8 dealer)
{
	DedicatedCoopConversationState talk;
	talk.conversation = 1;
	talk.initiator = player.view.player;
	talk.merc = GetJa2TacticalEntityId(merc);
	talk.npcProfile = dealer;
	talk.mercProfile = merc.identity().profile();
	SetDedicatedCoopConversationState(talk);
	EnterShopKeeperInterfaceScreen(dealer);
	SetDedicatedCoopConversationState({});
}

void BuyAndSell(Player& one, Player& two, TacticalActor& ivan, TacticalActor& fox)
{
	Restock();
	Strip(ivan);
	const Totals before = Count();
	Talk(one, ivan, FranzId);
	CHECK(DedicatedCoopShopOpen() && GetCurrentScreen() != SHOPKEEPER_SCREEN, "stock's way in opens the shop without a screen");
	Serve(one, two);
	CHECK(one.state.shop && one.state.mine && one.state.dealer == FranzShop && one.state.customer == GetJa2TacticalEntityId(ivan) &&
		one.state.money == Balance && one.state.dealersCash == Cash, "whoever talked to the dealer trades");
	CHECK(two.state.shop == one.state.shop && !two.state.mine && two.goods().empty(), "the other player sees only that the dealer is busy");
	CHECK(one.state.inReach && one.state.face.family == 1 && one.state.name == L"Franz",
		"the customer's player learns how the dealer looks and that the merc can trade");
	std::vector<CoopShopKeeper> keepers;
	CHECK(ReadCoopShopKeepers(two.pages[CoopShopKeepersPage], keepers) && keepers.size() == 2 && keepers[0].person.slot == 200 &&
		keepers[0].kind == ARMS_DEALER_BUYS_SELLS && keepers[1].kind == ARMS_DEALER_REPAIRS, "both learn who is a dealer, and of what kind");
	const auto goods = one.goods();
	const CoopShopSlot* const rags = Find(goods, Rag);
	const CoopShopSlot* const lamp = Find(goods, Lamp);
	CHECK(goods.size() == 2 && rags && lamp && rags->count == 3 && rags->price > 0 && lamp->price > 0, "the goods lie there with their prices");
	if (!rags || !lamp) return;

	const std::uint16_t place = rags->place;
	CHECK(two.click(CoopShopPlace::Goods, place, Rag) == CoopBookOutcome::Stale && one.dealersOffer().empty(),
		"nobody else takes anything off the shelf");
	CHECK(one.click(CoopShopPlace::Goods, place, Lamp) == CoopBookOutcome::Stale, "a click on something else than the player saw does nothing");
	CHECK(one.click(CoopShopPlace::Goods, place, Rag) == CoopBookOutcome::Applied, "one rag is chosen");
	auto offer = one.dealersOffer();
	CHECK(offer.size() == 1 && offer[0].item == Rag && offer[0].count == 1 && offer[0].price == rags->price && Count() == before,
		"it lies in the dealer's offer with its price");
	// Stock's right click also opens the item box, which only the customer's screen has.
	CHECK(one.click(CoopShopPlace::Goods, place, Rag, true) == CoopBookOutcome::Applied && one.dealersOffer().empty() && Count() == before &&
		ivan.inventory().size() == NUM_INV_SLOTS, "a right click puts it back");
	CHECK(one.click(CoopShopPlace::Goods, place, Rag) == CoopBookOutcome::Applied && one.dealersOffer().size() == 1, "and it is chosen again");
	const std::uint32_t old = one.state.table;
	CHECK(one.click(CoopShopPlace::Goods, place, Rag) == CoopBookOutcome::Applied && one.state.table != old, "and another one");
	CHECK(one.deal(old) == CoopBookOutcome::Stale && !one.state.question, "a deal about what lay there before is none");
	const std::uint32_t price = one.dealersOffer().empty() ? 0 : one.dealersOffer()[0].price;

	// Nothing of the player's lies there: the account pays, if they say so.
	CHECK(one.deal(one.state.table) == CoopBookOutcome::Applied && one.state.question &&
		one.state.asks == static_cast<std::uint8_t>(ShopTableQuestion::PayFromAccount) && one.state.amount == price && Count() == before,
		"the player is asked before their account pays");
	const std::uint32_t question = one.state.question;
	CHECK(one.answer(question + 1, true) == CoopBookOutcome::Stale && one.state.question == question, "another question's answer is none");
	CHECK(one.answer(question, false) == CoopBookOutcome::Applied && !one.state.question && LaptopSaveInfo.iCurrentBalance == Balance &&
		one.dealersOffer().size() == 1, "no is no");
	CHECK(one.deal(one.state.table) == CoopBookOutcome::Applied && one.state.question > question, "and the button asks again");
	CHECK(one.answer(one.state.question, true) == CoopBookOutcome::Applied && one.state.deals == 1 && one.dealersOffer().empty() &&
		LaptopSaveInfo.iCurrentBalance == Balance - static_cast<INT32>(price), "yes pays from the account");
	offer = one.playersOffer();
	CHECK(offer.size() == 1 && offer[0].item == Rag && offer[0].count == 2 && Count() == before, "what was bought lies on the player's side");
	if (offer.empty()) return;
	CHECK(one.click(CoopShopPlace::PlayersOffer, offer[0].place, Rag) == CoopBookOutcome::Applied && ShopTableHand(), "it comes into the hand");
	CHECK(!one.slots(CoopShopHandPage, 1).empty(), "where the player sees it");
	CHECK(one.pocket(&PutFromDedicatedCoopShop, SMALLPOCK1POS, Rag, false, false) == CoopBookOutcome::Applied &&
		ivan.inventory()[SMALLPOCK1POS].usItem == Rag && ivan.inventory()[SMALLPOCK1POS].ubNumberOfObjects == 2 && Count() == before,
		"and into a pocket");

	// The lamp for a knife and what is left in money.
	Give(ivan.inventory()[SMALLPOCK2POS], Knife, {100});
	const Totals withKnife = Count();
	CHECK(one.pocket(&TakeForDedicatedCoopShop, SMALLPOCK2POS, Knife, false, true) == CoopBookOutcome::Applied, "the knife is offered");
	offer = one.playersOffer();
	CHECK(offer.size() == 1 && offer[0].item == Knife && offer[0].price > 0 && offer[0].pocket == SMALLPOCK2POS &&
		offer[0].owner == IvanId && ivan.inventory()[SMALLPOCK2POS].exists() && Count() == withKnife,
		"the dealer names a price, and until the deal it stays in its pocket");
	const std::uint32_t worth = offer.empty() ? 0 : offer[0].price;
	CHECK(one.deal(one.state.table) == CoopBookOutcome::Applied && !one.state.question && one.state.deals == 2 &&
		!ivan.inventory()[SMALLPOCK2POS].exists() && Count() == withKnife, "the knife is sold");
	offer = one.playersOffer();
	CHECK(offer.size() == 1 && offer[0].item == MONEY && offer[0].price == worth && one.state.dealersCash == Cash + price - worth,
		"for the price that was named, out of the dealer's cash");
	if (offer.empty()) return;
	CHECK(one.click(CoopShopPlace::PlayersOffer, offer[0].place, MONEY) == CoopBookOutcome::Applied &&
		one.plain(&DepositAtDedicatedCoopShop) == CoopBookOutcome::Applied && !ShopTableHand() &&
		LaptopSaveInfo.iCurrentBalance == Balance - static_cast<INT32>(price) + static_cast<INT32>(worth) && Count() == withKnife,
		"and the money goes to the account");

	// Another merc of the same player, one who stands too far away, and the other player's.
	CHECK(one.customer(fox) == CoopBookOutcome::Applied && one.state.customer == GetJa2TacticalEntityId(fox), "another merc trades");
	CHECK(one.customer(*GetJa2SoldierRepository().resolve(2)) == CoopBookOutcome::Refused &&
		one.state.customer == GetJa2TacticalEntityId(fox), "but nobody else's");
	const INT32 stood = fox.position().gridNo();
	Serve(one, two);
	fox.position().gridNo() = Middle() + 40;
	CHECK(one.customer(ivan) == CoopBookOutcome::Applied && one.customer(fox) == CoopBookOutcome::Applied, "a merc far off may be looked at");
	Serve(one, two);
	// As on stock's screen they may choose, and that is all.
	CHECK(DedicatedCoopShopOpen() && !one.state.inReach && one.click(CoopShopPlace::Goods, place, Rag) == CoopBookOutcome::Applied &&
		one.deal(one.state.table) == CoopBookOutcome::Refused && !one.state.question, "but does not trade from there");
	fox.position().gridNo() = stood;
	EndDedicatedCoopShop("done");
	Serve(one, two);
	CHECK(!one.state.shop && !two.state.shop && one.goods().empty() && Count() == withKnife, "a closed shop leaves nothing behind");
	Strip(ivan);
}

const OBJECTTYPE* Hand()
{
	const INVENTORY_IN_SLOT* const held = ShopTableHand();
	return held ? &held->ItemObject : nullptr;
}
ItemBoxOrder On(ItemBoxAct act, int slot, UINT16 item)
{
	ItemBoxOrder order;
	order.act = act;
	order.slot = static_cast<std::uint8_t>(slot);
	order.item = item;
	return order;
}

// Stock's item box, its stack popup, its money box and its Ctrl-click, over the merc's pockets.
void Pockets(Player& one, Player& two, TacticalActor& ivan, TacticalActor& fox)
{
	Restock();
	Strip(ivan);
	auto& pockets = ivan.inventory();
	Give(pockets[SMALLPOCK1POS], SW38, {80});
	Give(pockets[SMALLPOCK2POS], SILENCER, {70, 60});
	Give(pockets[SMALLPOCK3POS], Knife, {80, 70, 60});
	Talk(one, ivan, FranzId);
	Serve(one, two);
	const Totals before = Count();

	CHECK(one.takeOne(SMALLPOCK3POS, Knife, 3, false) != CoopBookOutcome::Applied && !Hand(), "there is no fourth of three knives");
	CHECK(one.takeOne(SMALLPOCK3POS, Knife, 1, false) == CoopBookOutcome::Applied && Hand() && Hand()->usItem == Knife &&
		(*const_cast<OBJECTTYPE*>(Hand()))[0]->data.objectStatus == 70 && pockets[SMALLPOCK3POS].ubNumberOfObjects == 2 && Count() == before,
		"the one that was clicked comes off the stack");
	CHECK(one.pocket(&PutFromDedicatedCoopShop, SMALLPOCK3POS, Knife, false, false) == CoopBookOutcome::Applied && !Hand() &&
		pockets[SMALLPOCK3POS].ubNumberOfObjects == 3 && Count() == before, "and goes back on it");

	// A silencer onto the gun, and off again.
	ItemBoxOrder on = On(ItemBoxAct::Attach, SMALLPOCK1POS, SW38);
	on.place = 0;
	CHECK(one.change(on, true) != CoopBookOutcome::Applied, "nothing in hand is nothing to put on");
	CHECK(one.pocket(&TakeForDedicatedCoopShop, SMALLPOCK2POS, SILENCER, false, false) == CoopBookOutcome::Applied && Hand(), "a silencer in hand");
	on.item = Knife;
	CHECK(one.change(on, true) == CoopBookOutcome::Stale && Hand(), "not onto something else than the player saw");
	on.item = SW38;
	CHECK(one.change(on, true) == CoopBookOutcome::Applied && !Hand() && !pockets[SMALLPOCK1POS][0]->attachments.empty() &&
		pockets[SMALLPOCK1POS][0]->attachments.front().usItem == SILENCER && Count() == before, "goes onto the gun");
	CHECK(one.pocket(&TakeForDedicatedCoopShop, SMALLPOCK3POS, Knife, false, false) == CoopBookOutcome::Applied, "a knife in hand");
	CHECK(one.change(on, true) != CoopBookOutcome::Applied && Hand() && Hand()->usItem == Knife && Count() == before, "goes onto no gun and stays in hand");
	ItemBoxOrder off = On(ItemBoxAct::Detach, SMALLPOCK1POS, SW38);
	off.place = 0;
	off.there = SILENCER;
	CHECK(one.change(off, false) == CoopBookOutcome::Stale && Count() == before, "stock takes nothing off with a full hand");
	CHECK(one.pocket(&PutFromDedicatedCoopShop, SMALLPOCK3POS, Knife, false, false) == CoopBookOutcome::Applied && !Hand(), "without it");
	CHECK(one.change(off, false) == CoopBookOutcome::Applied && Hand() && Hand()->usItem == SILENCER && Hand()->ubNumberOfObjects == 1 &&
		Count() == before, "it comes off, and into the hand");
	CHECK(one.pocket(&PutFromDedicatedCoopShop, SMALLPOCK2POS, SILENCER, false, false) == CoopBookOutcome::Applied &&
		pockets[SMALLPOCK2POS].ubNumberOfObjects == 2 && Count() == before, "to the other one");

	// The magazine out of the gun.
	pockets[SMALLPOCK1POS][0]->data.gun.ubGunShotsLeft = 5;
	pockets[SMALLPOCK1POS][0]->data.gun.usGunAmmoItem = CLIP38_6;
	ItemBoxOrder rounds = On(ItemBoxAct::Ammunition, SMALLPOCK1POS, SW38);
	rounds.there = 5;
	CHECK(one.change(rounds, false) == CoopBookOutcome::Applied && Hand() && Hand()->usItem == CLIP38_6 &&
		(*const_cast<OBJECTTYPE*>(Hand()))[0]->data.ubShotsLeft == 5 && pockets[SMALLPOCK1POS][0]->data.gun.ubGunShotsLeft == 0,
		"the rounds come into the hand");
	CHECK(one.pocket(&PutFromDedicatedCoopShop, SMALLPOCK4POS, CLIP38_6, false, false) == CoopBookOutcome::Applied, "and into a pocket");
	Give(pockets[SMALLPOCK5POS], CLIP38_6, {4, 3});
	CHECK(one.pocket(&TidyAtDedicatedCoopShop, SMALLPOCK5POS, Knife, false, false) == CoopBookOutcome::Stale, "nothing is tidied that is not there");
	CHECK(one.pocket(&TidyAtDedicatedCoopShop, SMALLPOCK5POS, CLIP38_6, false, false) == CoopBookOutcome::Applied, "a stack is tidied");
	int full = 0, shots = 0;
	for (StackedObjectData& clip : pockets[SMALLPOCK5POS].objectStack)
	{
		full += clip.data.ubShotsLeft == 6;
		shots += clip.data.ubShotsLeft;
	}
	CHECK(full == 1 && shots == 7, "one magazine is full, and no round is lost");
	CHECK(one.pocket(&TakeForDedicatedCoopShop, SMALLPOCK4POS, CLIP38_6, false, false) == CoopBookOutcome::Applied &&
		one.pocket(&TidyAtDedicatedCoopShop, SMALLPOCK5POS, CLIP38_6, false, false) == CoopBookOutcome::Applied, "from what is in hand, too");
	shots = 0;
	for (StackedObjectData& clip : pockets[SMALLPOCK5POS].objectStack) shots += clip.data.ubShotsLeft;
	if (Hand()) shots += (*const_cast<OBJECTTYPE*>(Hand()))[0]->data.ubShotsLeft;
	CHECK(shots == 12, "again without a loss");
	if (Hand())
		CHECK(one.pocket(&PutFromDedicatedCoopShop, SMALLPOCK4POS, CLIP38_6, false, false) == CoopBookOutcome::Applied, "the rest goes back");

	// A bomb is not set in a shop, and what lies on the table is in no box.
	ItemBoxOrder arm = On(ItemBoxAct::Arm, SMALLPOCK1POS, SW38);
	arm.choice = 1;
	CHECK(one.change(arm, false) == CoopBookOutcome::Stale, "nothing is set to go off");
	CHECK(one.pocket(&TakeForDedicatedCoopShop, SMALLPOCK2POS, SILENCER, true, true) == CoopBookOutcome::Applied &&
		one.playersOffer().size() == 1, "the silencers are offered");
	const Totals offered = Count();
	CHECK(one.takeOne(SMALLPOCK2POS, SILENCER, 0, false) != CoopBookOutcome::Applied &&
		one.pocket(&TidyAtDedicatedCoopShop, SMALLPOCK2POS, SILENCER, false, false) != CoopBookOutcome::Applied &&
		Count() == offered, "and their pocket is hatched out");
	EndDedicatedCoopShop("done");
	CHECK(Count() == offered, "they stay where they are when the shop closes");

	// Money out of a pocket and out of the account.
	Strip(ivan);
	CreateMoney(900, &pockets[SMALLPOCK3POS]);
	Talk(one, ivan, FranzId);
	Serve(one, two);
	const Totals rich = Count();
	const INT32 account = LaptopSaveInfo.iCurrentBalance;
	const auto held = [] { return Hand() && Hand()->usItem == MONEY ? (*const_cast<OBJECTTYPE*>(Hand()))[0]->data.money.uiMoneyAmount : 0u; };
	CHECK(one.money(SMALLPOCK3POS, 300) == CoopBookOutcome::Applied && held() == 300 && Count() == rich, "300 out of 900");
	CHECK(one.money(SMALLPOCK3POS, 100) == CoopBookOutcome::Applied && held() == 400 && Count() == rich, "and 100 more");
	CHECK(one.money(SMALLPOCK3POS, 600) != CoopBookOutcome::Applied && held() == 400 && Count() == rich, "never more than there is");
	CHECK(one.money(CoopShopAccount, 500) == CoopBookOutcome::Applied && held() == 900 && LaptopSaveInfo.iCurrentBalance == account - 500 &&
		Count() == rich, "the account gives, too");
	CHECK(one.money(CoopShopAccount, static_cast<std::uint32_t>(account)) == CoopBookOutcome::Refused &&
		one.money(CoopShopAccount, 30000) == CoopBookOutcome::Refused && held() == 900 && Count() == rich,
		"but not what it has not, nor more than one can hold");
	CHECK(two.money(CoopShopAccount, 5) == CoopBookOutcome::Stale && Count() == rich, "and to nobody but the customer");
	CHECK(one.pocket(&PutFromDedicatedCoopShop, SMALLPOCK4POS, MONEY, false, false) == CoopBookOutcome::Applied && Count() == rich, "it goes into a pocket");

	// Somebody the players only escort has no pockets to trade out of.
	const auto flags = gMercProfiles[FoxId].ubMiscFlags;
	gMercProfiles[FoxId].ubMiscFlags |= PROFILE_MISC_FLAG_EPCACTIVE;
	CHECK(one.customer(fox) != CoopBookOutcome::Applied && one.state.customer == GetJa2TacticalEntityId(ivan), "an escorted person does not trade");
	gMercProfiles[FoxId].ubMiscFlags = flags;

	// The lamp, paid with more than it costs: a fitting dealer gives the rest back.
	const auto goods = one.goods();
	const CoopShopSlot* const lamp = Find(goods, Lamp);
	CHECK(lamp && one.click(CoopShopPlace::Goods, lamp->place, Lamp) == CoopBookOutcome::Applied, "the lamp is chosen");
	const std::uint32_t price = one.dealersOffer().empty() ? 0 : one.dealersOffer()[0].price;
	CHECK(price > 0 && price < 900 && one.pocket(&TakeForDedicatedCoopShop, SMALLPOCK4POS, MONEY, true, true) == CoopBookOutcome::Applied &&
		one.playersOffer().size() == 1 && one.playersOffer()[0].price == 900, "900 for it");
	CHECK(one.deal(one.state.table) == CoopBookOutcome::Applied && !one.state.question && Count() == rich, "nobody has to ask anything");
	const auto got = one.playersOffer();
	const CoopShopSlot* const change = Find(got, MONEY);
	CHECK(got.size() == 2 && Find(got, Lamp) && change && change->price == 900 - price && one.state.dealersCash == Cash + price,
		"the lamp and the change");
	EndDedicatedCoopShop("done");
	CHECK(Count() == rich, "both are the merc's");

	// Money for nothing: this one keeps it, and the other sort gives it back.
	const UINT32 kind = armsDealerInfo[FranzShop].uiFlags;
	for (const bool takes : {true, false})
	{
		Strip(ivan);
		CreateMoney(200, &pockets[SMALLPOCK3POS]);
		armsDealerInfo[FranzShop].uiFlags = takes ? kind | ARMS_DEALER_ACCEPTS_GIFTS : kind & ~static_cast<UINT32>(ARMS_DEALER_ACCEPTS_GIFTS);
		Talk(one, ivan, FranzId);
		Serve(one, two);
		const Totals bribe = Count();
		const std::uint32_t cash = one.state.dealersCash;
		CHECK(one.pocket(&TakeForDedicatedCoopShop, SMALLPOCK3POS, MONEY, true, true) == CoopBookOutcome::Applied, "200 on the table");
		(void)one.deal(one.state.table);
		CHECK(one.playersOffer().size() == (takes ? 0u : 1u) && one.state.dealersCash == cash + (takes ? 200u : 0u) && Count() == bribe,
			takes ? "a bribe is kept" : "or refused");
		EndDedicatedCoopShop("done");
		CHECK(Count() == bribe, "and no coin is lost");
	}
	armsDealerInfo[FranzShop].uiFlags = kind;
	Strip(ivan);
	ClearGround();
}

void DropOut(Player& one, Player& two, TacticalActor& ivan)
{
	Restock();
	Strip(ivan);
	Give(ivan.inventory()[SMALLPOCK1POS], Knife, {80, 70});
	Give(ivan.inventory()[SMALLPOCK2POS], Rag, {90});
	Talk(one, ivan, FranzId);
	Serve(one, two);
	const Totals before = Count();
	const auto goods = one.goods();
	const CoopShopSlot* const lamp = Find(goods, Lamp);
	CHECK(lamp && one.click(CoopShopPlace::Goods, lamp->place, Lamp) == CoopBookOutcome::Applied, "a lamp in the dealer's offer");
	CHECK(one.pocket(&TakeForDedicatedCoopShop, SMALLPOCK2POS, Rag, false, true) == CoopBookOutcome::Applied, "a rag in the player's");
	CHECK(one.pocket(&TakeForDedicatedCoopShop, SMALLPOCK1POS, Knife, false, false) == CoopBookOutcome::Applied && ShopTableHand() &&
		ivan.inventory()[SMALLPOCK1POS].ubNumberOfObjects == 1 && Count() == before, "and one of two knives in hand");
	// The other player's game alone: the line of the customer's is gone.
	ServeDedicatedCoopShop({two.view}, true);
	two.look();
	int knives = 0;
	for (int place = 0; place < NUM_INV_SLOTS; ++place)
		if (ivan.inventory()[place].exists() && ivan.inventory()[place].usItem == Knife) knives += ivan.inventory()[place].ubNumberOfObjects;
	CHECK(!DedicatedCoopShopOpen() && !two.state.shop && knives == 2 && ivan.inventory()[SMALLPOCK2POS].usItem == Rag && Count() == before,
		"a customer who loses the line has everything back");

	// Somebody else used the rag while it was on offer: there is no second one.
	Talk(one, ivan, FranzId);
	Serve(one, two);
	CHECK(one.pocket(&TakeForDedicatedCoopShop, SMALLPOCK2POS, Rag, false, true) == CoopBookOutcome::Applied, "the rag is offered again");
	ivan.inventory()[SMALLPOCK2POS].initialize();
	const Totals used = Count();
	Serve(one, two);
	CHECK(one.playersOffer().empty() && Count() == used, "what left its pocket is no longer offered");

	// A shot falls, the merc falls.
	CHECK(one.pocket(&TakeForDedicatedCoopShop, SMALLPOCK1POS, Knife, true, false) == CoopBookOutcome::Applied, "the knives are in hand");
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
	Serve(one, two);
	CHECK(!DedicatedCoopShopOpen() && Count() == used, "a fight ends the trade");
	Talk(one, ivan, FranzId);
	CHECK(!DedicatedCoopShopOpen(), "and none begins in a fight");
	RestoreJa2TacticalTurnState(ACTIVE | REALTIME, OUR_TEAM, 0);
	Talk(one, ivan, FranzId);
	Serve(one, two);
	const auto knife = [&] {
		for (int place = 0; place < NUM_INV_SLOTS; ++place)
			if (ivan.inventory()[place].exists() && ivan.inventory()[place].usItem == Knife) return place;
		return -1;
	}();
	CHECK(knife >= 0 && one.pocket(&TakeForDedicatedCoopShop, knife, Knife, false, false) == CoopBookOutcome::Applied, "a knife in hand");
	ivan.vitals().health() = 0;
	Serve(one, two);
	CHECK(!DedicatedCoopShopOpen() && Count() == used, "what a merc held who died lies at their feet");
	ivan.vitals().health() = 100;
	ClearGround();
}

void Gifts(Player& one, Player& two, TacticalActor& ivan, TacticalActor& guest, TacticalActor& franz)
{
	Restock();
	Strip(ivan);
	Strip(guest);
	OBJECTTYPE gift;
	Give(gift, Knife, {100});
	Totals before = Count();
	CHECK(ShopTableHostGets(ivan, franz, gift) && !gift.exists() && DedicatedCoopShopOpen(), "a gift opens the shop");
	Serve(one, two);
	CHECK(one.state.mine && one.playersOffer().size() == 1 && one.playersOffer()[0].item == Knife, "and lies on the giver's side");
	++before[Knife];
	CHECK(Count() == before, "once");
	OBJECTTYPE other;
	Give(other, Rag, {100});
	CHECK(ShopTableHostGets(guest, franz, other) && other.exists() && two.playersOffer().empty(), "the other player keeps theirs: the dealer is busy");
	CHECK(DedicatedCoopShopKeeps(GetJa2TacticalEntityId(franz)), "nobody else gets a word with the dealer");
	EndDedicatedCoopShop("done");
	CHECK(Count() == before && !DedicatedCoopShopKeeps(GetJa2TacticalEntityId(franz)), "the gift goes back to its giver");
	Strip(ivan);

	// From the merc's hand into the dealer's, as at the end of stock's walk to them. Stock
	// looks for the dealer on the map first.
	PROFILE nothing{};
	DB_STRUCTURE kind{};
	DB_STRUCTURE_REF reference{};
	reference.pDBStructure = &kind;
	STRUCTURE body{};
	body.pDBStructureRef = &reference;
	body.pShape = &nothing;
	body.fFlags = STRUCTURE_PERSON;
	body.sGridNo = franz.position().gridNo();
	body.usStructureID = franz.identity().id().i;
	STRUCTURE*& there = GetMapElement(franz.position().gridNo()).pStructureHead;
	STRUCTURE* const was = std::exchange(there, &body);
	const auto hands = [&franz](TacticalActor& giver) {
		giver.pendingAction().begin(MERC_GIVEITEM);
		giver.pendingAction().inventorySlot() = NO_SLOT;
		giver.pendingAction().secondaryData() = franz.position().gridNo();
		giver.pendingAction().tertiaryData() = WEST;
		giver.pendingAction().quaternaryData() = franz.identity().id().i;
		OBJECTTYPE held;
		Give(held, Knife, {100});
		giver.pendingItem().copyObject(held);
		giver.status().flags() |= SOLDIER_ENGAGEDINACTION;
		franz.status().flags() |= SOLDIER_ENGAGEDINACTION;
		SoldierGiveItemFromAnimation(&giver);
		return !giver.pendingItem().hasObject() && !giver.pendingAction().active() &&
			((giver.status().flags() | franz.status().flags()) & SOLDIER_ENGAGEDINACTION) == 0;
	};
	Strip(ivan);
	Strip(guest);
	before = Count();
	CHECK(hands(ivan) && DedicatedCoopShopKeeps(GetJa2TacticalEntityId(franz)), "handed to a dealer, it opens the shop, and nobody stays engaged");
	Serve(one, two);
	++before[Knife];
	CHECK(one.state.mine && one.playersOffer().size() == 1 && one.playersOffer()[0].item == Knife && Count() == before, "with it on the table");
	CHECK(hands(guest), "whoever comes while the dealer is busy is free again too");
	Serve(one, two);
	++before[Knife];
	CHECK(one.playersOffer().size() == 1 && two.playersOffer().empty() && Count() == before, "and has theirs back");
	there = was;

	// Nobody sets out for a dealer who is busy.
	Strip(guest);
	Give(guest.inventory()[HANDPOS], Knife, {100});
	before = Count();
	const CoopHeldItem knife{GetJa2TacticalEntityId(guest), HANDPOS, CoopItemMark(CaptureCoopItem(guest.inventory()[HANDPOS])), 1, AnyCoopItemOfStack};
	CoopBookWriter bytes;
	WriteCoopItemHand(bytes, {knife, GetJa2TacticalEntityId(franz), franz.position().gridNo(), 0});
	CoopBookOrder order;
	order.bytes = bytes.bytes();
	const CoopBookAnswer answer = HandDedicatedCoopItem(two.view, order);
	CHECK(answer.outcome == CoopBookOutcome::Refused && answer.text.find(L"busy") != std::wstring::npos &&
		guest.inventory()[HANDPOS].exists() && !guest.pendingAction().active() && Count() == before, "a busy dealer takes nothing, and the player reads why");
	EndDedicatedCoopShop("done");
	CHECK(Count() == before, "and the first one goes back too");
	Strip(ivan);
	Strip(guest);
}

void Repair(Player& one, Player& two, TacticalActor& ivan)
{
	Restock();
	Strip(ivan);
	Give(ivan.inventory()[SMALLPOCK1POS], Knife, {40});
	Give(ivan.inventory()[SMALLPOCK2POS], Rag, {40});
	const Totals before = Count();
	Talk(one, ivan, ArnieId);
	Serve(one, two);
	CHECK(one.state.mine && one.state.dealer == ArnieShop && one.goods().empty(), "the repairman's shop is open");
	CHECK(one.pocket(&TakeForDedicatedCoopShop, SMALLPOCK1POS, Knife, false, true) == CoopBookOutcome::Applied, "a broken knife for him");
	const auto offer = one.dealersOffer();
	CHECK(offer.size() == 1 && offer[0].item == Knife && offer[0].price > 0 && Count() == before, "he says what it costs");
	if (offer.empty()) return;
	const std::uint32_t price = offer[0].price;
	CHECK(one.deal(one.state.table) == CoopBookOutcome::Applied && one.state.question && one.state.amount == price &&
		one.answer(one.state.question, true) == CoopBookOutcome::Applied, "paid from the account");
	CHECK(!ivan.inventory()[SMALLPOCK1POS].exists() && Count() == before && one.goods().size() == 1 &&
		(one.goods()[0].flags & ARMS_INV_ITEM_NOT_REPAIRED_YET) && one.goods()[0].repairDone > GetWorldTotalMin() &&
		one.goods()[0].owner == IvanId, "he keeps the knife and says until when");
	EndDedicatedCoopShop("later");
	CHECK(Count() == before, "it stays there when the shop closes");
	RestoreJa2CampaignClock(40 * 86400, 1 * 86400);
	Talk(one, ivan, ArnieId);
	Serve(one, two);
	const auto done = one.playersOffer();
	CHECK(done.size() == 1 && done[0].item == Knife && done[0].object.units.size() == 1 && done[0].object.units[0].status == 100,
		"the knife is ready");
	EndDedicatedCoopShop("done");
	CHECK(Count() == before, "and back with its owner");
	Strip(ivan);
}

void Goodbye(Player& one, Player& two, TacticalActor& ivan)
{
	Restock();
	Talk(one, ivan, FranzId);
	Serve(one, two);
	CHECK(one.plain(&LeaveDedicatedCoopShop) == CoopBookOutcome::Applied, "the player leaves");
	for (int frame = 0; frame < 300 && DedicatedCoopShopOpen(); ++frame)
	{
		HandleDialogue();
		Serve(one, two);
	}
	CHECK(!DedicatedCoopShopOpen() && !one.state.shop, "and the dealer lets them go");
	Talk(one, ivan, FranzId);
	Serve(one, two);
	CHECK(one.state.shop, "a new shop");
	Serve(one, two, false);
	CHECK(!DedicatedCoopShopOpen(), "closes with the sector");
}

// What the players read, as the server sends it to them.
bool Read(const CoopMessageLogLedger& log, const wchar_t* words)
{
	const CoopMessageLog& all = log.value();
	for (std::size_t number = 0; number < all.count; ++number)
	{
		std::wstring line;
		for (std::size_t unit = 0; unit < all.lines[number].length; ++unit) line.push_back(static_cast<wchar_t>(all.lines[number].text[unit]));
		if (line.find(words) != std::wstring::npos) return true;
	}
	return false;
}

// Stock's "Buy/Sell" and "Repair" in the talk panel, by the order a player's click gives. The
// panel has only what closing it takes down: its button and that one's picture.
void TalkPanel(Player& one, Player& two, TacticalActor& fox, SGPVObject& picture)
{
	Restock();
	EmptyDialogueQueue();
	std::uint64_t frame = 1000;
	const auto open = [&](UINT8 person) {
		gTalkPanel = NPC_DIALOGUE_TYPE{};
		gTalkPanel.iFaceIndex = NUM_FACE_SLOTS - 1;
		gTalkPanel.ubCharNum = person;
		gTalkPanel.iButtonImages = UseVObjAsButtonImage(&picture, BUTTON_NO_IMAGE, 0, BUTTON_NO_IMAGE, BUTTON_NO_IMAGE, BUTTON_NO_IMAGE);
		gTalkPanel.uiCancelButton = static_cast<UINT32>(CreateHotSpot(0, 0, 1, 1, MSYS_PRIORITY_HIGHEST, BUTTON_NO_CALLBACK, BUTTON_NO_CALLBACK));
		gubSrcSoldierProfile = FoxId;
		gfInTalkPanel = TRUE;
		DedicatedCoopConversationState talk;
		talk.conversation = 1;
		talk.initiator = one.view.player;
		talk.merc = GetJa2TacticalEntityId(fox);
		talk.npcProfile = person;
		talk.mercProfile = FoxId;
		SetDedicatedCoopConversationState(talk);
	};
	const auto trade = [&] {
		AuthoritativeConverseCommand command;
		command.soldier = GetJa2TacticalEntityId(fox);
		command.expectedWorldGeneration = GetJa2TacticalWorldAdapter().liveTurnIdentity().worldGeneration;
		command.npcProfile = gTalkPanel.ubCharNum;
		command.sourceProfile = FoxId;
		command.approach = APPROACH_BUYSELL;
		BeginSimulationCommandFrameBudget(++frame, 1);
		const bool applied = TryDispatchSimulationCommandNow(SimulationCommand{command}).status == SimulationCommandDispatchStatus::Applied;
		SetDedicatedCoopConversationState({});
		return applied;
	};
	for (const bool repairs : {false, true})
	{
		open(repairs ? ArnieId : FranzId);
		CHECK(trade() && !gfInTalkPanel && DedicatedCoopShopOpen(), "the dealer's word in the talk panel opens the shop");
		Serve(one, two);
		CHECK(one.state.mine && one.state.dealer == (repairs ? ArnieShop : FranzShop) && one.state.customer == GetJa2TacticalEntityId(fox),
			"for the merc who talked");
		EndDedicatedCoopShop("done");
	}
	// A dealer with a word of their own says that first; its action opens the shop.
	const auto records = std::make_unique<NPCQuoteInfo[]>(NUM_NPC_QUOTE_RECORDS);
	std::fill_n(reinterpret_cast<std::uint8_t*>(records.get()), sizeof(NPCQuoteInfo) * NUM_NPC_QUOTE_RECORDS, std::uint8_t{0});
	records[0].ubQuest = records[0].ubLastDay = records[0].ubOpinionRequired = 255;
	records[0].usFactMustBeTrue = records[0].usFactMustBeFalse = MAX_FACTS - 1;
	records[0].ubApproachRequired = APPROACH_BUYSELL;
	records[0].ubQuoteNum = 3;
	records[1].ubNumQuotes = 1;
	NPCQuoteInfo* const before = std::exchange(gpNPCQuoteInfoArray[FranzId], records.get());
	open(FranzId);
	CHECK(trade() && gfInTalkPanel && !DedicatedCoopShopOpen() && !DialogueQueueIsEmpty(), "a word for it comes first, in the open panel");
	EmptyDialogueQueue();
	gpNPCQuoteInfoArray[FranzId] = before;
	// The other player's order finds the dealer busy, and reads so.
	DeleteTalkingMenu();
	CHECK(!gfInTalkPanel, "the panel is closed");
	Talk(one, fox, FranzId);
	Serve(one, two);
	CoopMessageLogLedger log;
	CHECK(log.beginSession(1), "the players' messages");
	BindDedicatedCoopMessageLog(log);
	EnterShopKeeperInterfaceScreen(ArnieId);
	CHECK(DedicatedCoopShopOpen() && Read(log, L"when the other trade in this sector is over"), "one shop at a time, and the player reads why");
	fox.position().gridNo() += 40;
	std::this_thread::sleep_for(std::chrono::milliseconds(300));
	Serve(one, two);
	CHECK(!DedicatedCoopShopOpen() && Read(log, L"walked away from the dealer"), "a customer who walks away ends the trade, in words");
	fox.position().gridNo() -= 40;
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
	const auto lines = log.value().revision;
	Talk(one, fox, FranzId);
	CHECK(!DedicatedCoopShopOpen() && log.value().revision > lines, "and a fight none, in stock's words");
	RestoreJa2TacticalTurnState(ACTIVE | REALTIME, OUR_TEAM, 0);
	UnbindDedicatedCoopMessageLog(log);
	gTalkPanel = NPC_DIALOGUE_TYPE{};
	gubSrcSoldierProfile = NO_PROFILE;
}

// The game goes on around the table: whoever put something on it walks off, the goods and the
// prices change under the player's hand.
void Meanwhile(Player& one, Player& two, TacticalActor& ivan, TacticalActor& fox, TacticalActor& franz)
{
	const INT32 stood = fox.position().gridNo();
	const auto walksOff = [&](bool away) { fox.position().gridNo() = away ? stood + 40 : stood; };
	auto& pockets = fox.inventory();
	for (const bool inHand : {false, true})
	{
		Restock();
		Strip(ivan);
		Strip(fox);
		Give(pockets[SMALLPOCK1POS], Knife, {90});
		Give(ivan.inventory()[SMALLPOCK1POS], Rag, {80});
		const Totals before = Count();
		Talk(one, fox, FranzId);
		Serve(one, two);
		CHECK(one.state.customer == GetJa2TacticalEntityId(fox) &&
			one.pocket(&TakeForDedicatedCoopShop, SMALLPOCK1POS, Knife, false, !inHand) == CoopBookOutcome::Applied, "one merc offers a knife");
		CHECK(one.customer(ivan) == CoopBookOutcome::Applied, "another one trades");
		Serve(one, two);
		walksOff(true);
		if (inHand)
			CHECK(one.click(CoopShopPlace::PlayersOffer, 0, 0) == CoopBookOutcome::Applied && one.playersOffer().size() == 1 && !Hand() &&
				one.playersOffer()[0].pocket < 0, "what was in hand can still be put down");
		else
			CHECK(one.click(CoopShopPlace::PlayersOffer, 0, Knife) != CoopBookOutcome::Applied && one.playersOffer().empty() &&
				pockets[SMALLPOCK1POS].usItem == Knife, "a knife that walked away is offered no more");
		CHECK(Count() == before, "and there is one of it");
		CHECK(one.pocket(&TakeForDedicatedCoopShop, SMALLPOCK1POS, Rag, false, true) == CoopBookOutcome::Applied, "the other merc sells a rag");
		CHECK(one.deal(one.state.table) == CoopBookOutcome::Applied && Count() == before, "without a stop");
		EndDedicatedCoopShop("done");
		CHECK(Count() == before, "everything is somewhere");
		walksOff(false);
	}

	// A repaired knife is its owner's when they stand there, else it goes to who fetches it.
	for (const bool away : {false, true})
	{
		Restock();
		Strip(ivan);
		Strip(fox);
		Give(pockets[SMALLPOCK1POS], Knife, {40});
		RefillAccount();
		Talk(one, fox, ArnieId);
		Serve(one, two);
		CHECK(one.pocket(&TakeForDedicatedCoopShop, SMALLPOCK1POS, Knife, false, true) == CoopBookOutcome::Applied &&
			one.deal(one.state.table) == CoopBookOutcome::Applied && one.answer(one.state.question, true) == CoopBookOutcome::Applied &&
			!pockets[SMALLPOCK1POS].exists(), "a knife to be repaired");
		EndDedicatedCoopShop("later");
		RestoreJa2CampaignClock(GetWorldTotalSeconds() + 20 * 86400, 1 * 86400);
		walksOff(away);
		Talk(one, ivan, ArnieId);
		Serve(one, two);
		CHECK(one.playersOffer().size() == 1 && one.playersOffer()[0].item == Knife, "is ready");
		EndDedicatedCoopShop("done");
		const auto has = [](TacticalActor& merc) {
			for (int place = 0; place < NUM_INV_SLOTS; ++place)
				if (merc.inventory()[place].exists() && merc.inventory()[place].usItem == Knife) return true;
			return false;
		};
		CHECK(has(fox) == !away && has(ivan) == away, away ? "and goes to who fetches it" : "and goes to its owner");
		walksOff(false);
	}

	// The dealer sells it to nobody else, but midnight or a delivery lays the goods out anew.
	Restock();
	Strip(ivan);
	Strip(fox);
	Give(ivan.inventory()[SMALLPOCK1POS], Knife, {100});
	Talk(one, ivan, FranzId);
	Serve(one, two);
	const auto choose = [&](std::uint16_t item) {
		const auto goods = one.goods();
		const CoopShopSlot* const slot = Find(goods, item);
		return slot && one.click(CoopShopPlace::Goods, slot->place, item) == CoopBookOutcome::Applied;
	};
	CHECK(choose(Rag) && one.pocket(&TakeForDedicatedCoopShop, SMALLPOCK1POS, Knife, false, true) == CoopBookOutcome::Applied, "a knife for a rag");
	OBJECTTYPE delivery;
	Give(delivery, Lamp, {100});
	AddObjectToArmsDealerInventory(FranzShop, &delivery);
	const Totals before = Count();
	CHECK(one.deal(one.state.table) == CoopBookOutcome::Stale && one.state.deals == 0 && ivan.inventory()[SMALLPOCK1POS].usItem == Knife &&
		one.dealersOffer().empty() && Count() == before, "nobody gives their knife for goods that are gone from the table");

	// And a dealer who changes their mind while the question stands asks for the new sum.
	const FLOAT modifier = armsDealerInfo[FranzShop].dSellModifier;
	CHECK(one.click(CoopShopPlace::PlayersOffer, 0, Knife, true) == CoopBookOutcome::Applied && one.playersOffer().empty() && choose(Rag) &&
		one.deal(one.state.table) == CoopBookOutcome::Applied && one.state.question, "a rag from the account");
	const std::uint32_t amount = one.state.amount;
	armsDealerInfo[FranzShop].dSellModifier = modifier * 2;
	const INT32 account = LaptopSaveInfo.iCurrentBalance;
	CHECK(one.answer(one.state.question, true) == CoopBookOutcome::Stale && !one.state.question && LaptopSaveInfo.iCurrentBalance == account &&
		one.dealersOffer().size() == 1 && Count() == before, "yes was said to another price");
	CHECK(one.deal(one.state.table) == CoopBookOutcome::Applied && one.state.amount > amount &&
		one.answer(one.state.question, true) == CoopBookOutcome::Applied && one.state.deals == 1 && Count() == before, "the new one is asked for");
	armsDealerInfo[FranzShop].dSellModifier = modifier;
	EndDedicatedCoopShop("done");

	// A client that says it has hardly any boxes, before a repairman who takes things apart.
	Restock();
	Strip(ivan);
	Give(ivan.inventory()[SMALLPOCK1POS], Knife, {40, 50, 60});
	const Totals whole = Count();
	Talk(one, ivan, ArnieId);
	Serve(one, two);
	CHECK(one.boxes(1, 1) == CoopBookOutcome::Applied && one.state.dealersBoxes >= 5 && one.state.playersBoxes >= 5, "stock needs more boxes than that");
	CHECK(one.pocket(&TakeForDedicatedCoopShop, SMALLPOCK1POS, Knife, true, true) == CoopBookOutcome::Applied && one.dealersOffer().size() == 3 &&
		Count() == whole, "three knives for him");
	// The player's picture goes for a moment, and the table is there again at once.
	one.view.tactical = false;
	one.look();
	CHECK(!one.state.mine && one.dealersOffer().empty(), "without the sector there is no table");
	one.view.tactical = true;
	one.look();
	CHECK(one.state.mine && one.dealersOffer().size() == 3, "and then there is");
	EndDedicatedCoopShop("done");
	CHECK(Count() == whole, "and none is lost");

	// A save while everybody plays on waits for what lies in no pocket, and a minute at the most.
	Restock();
	Strip(ivan);
	Give(ivan.inventory()[SMALLPOCK1POS], Knife, {90});
	const Totals saved = Count();
	const auto now = std::chrono::steady_clock::now();
	const auto after = [&](int seconds) { return DedicatedCoopShopLetsSave(now + std::chrono::seconds(seconds)); };
	CHECK(after(-9000), "without a shop the game can be saved");
	Talk(one, ivan, FranzId);
	Serve(one, two);
	CHECK(one.pocket(&TakeForDedicatedCoopShop, SMALLPOCK1POS, Knife, false, true) == CoopBookOutcome::Applied &&
		one.playersOffer().size() == 1 && after(-9000), "a knife that is only offered lies in its pocket, and the save has it");
	CHECK(one.click(CoopShopPlace::PlayersOffer, 0, Knife, true) == CoopBookOutcome::Applied && one.playersOffer().empty() &&
		one.pocket(&TakeForDedicatedCoopShop, SMALLPOCK1POS, Knife, false, false) == CoopBookOutcome::Applied && Hand(), "in hand it is in no pocket");
	CHECK(!after(-3600), "so an earlier save had to wait");
	bool waits = true;
	for (int seconds = 0; seconds < 60; seconds += 5) waits = waits && !after(seconds) && DedicatedCoopShopOpen();
	CHECK(waits, "and so has this one, for a minute of its own");
	CHECK(!after(60) && !DedicatedCoopShopOpen() && after(61), "then the trade ends for it");
	CHECK(Count() == saved && ivan.inventory()[SMALLPOCK1POS].usItem == Knife, "with the knife where the save finds it");

	// Who is a dealer is told of people the players have seen.
	const auto known = [&] {
		one.look();
		std::vector<CoopShopKeeper> keepers;
		CHECK(ReadCoopShopKeepers(one.pages[CoopShopKeepersPage], keepers), "the dealers can be read");
		return keepers.size();
	};
	const std::size_t all = known();
	const INT8 seen = franz.awareness().visibility();
	franz.awareness().visibility() = -1;
	CHECK(all == 2 && known() == 1, "nobody learns of a dealer who stands somewhere unseen");
	franz.awareness().visibility() = seen;
	Strip(ivan);
	Strip(fox);
	ClearGround();
}

// Somebody in a store without a name of their own, once for money and once for intel.
void Store(Player& one, Player& two, TacticalActor& ivan)
{
	TacticalActor& keeper = Person(202, NO_PROFILE, Middle() - 1 - WORLD_COLS, CIV_TEAM);
	const UINT32 kind = armsDealerInfo[StoreShop].uiFlags;
	for (const bool intel : {false, true})
	{
		Restock();
		RefillAccount();
		Strip(ivan);
		OBJECTTYPE object;
		Give(object, Rag, {100, 100});
		AddObjectToArmsDealerInventory(StoreShop, &object);
		armsDealerInfo[StoreShop].uiFlags = intel ? kind | ARMS_DEALER_DEALWITHINTEL : kind;
		LaptopSaveInfo.dIntelPool = 10;
		const Totals before = Count();
		EnterShopKeeperInterfaceScreen_NonNPC(StoreShop, keeper.identity().id());
		Serve(one, two);
		CHECK(one.state.mine && one.state.dealer == StoreShop && one.state.trader == GetJa2TacticalEntityId(keeper) && !one.state.face.family &&
			one.state.customer == GetJa2TacticalEntityId(ivan) && one.state.intel == 10, "whoever stands nearest trades in a store");
		CHECK(DedicatedCoopShopKeeps(GetJa2TacticalEntityId(keeper)), "and its keeper has no time for others");
		const auto goods = one.goods();
		const CoopShopSlot* const rags = Find(goods, Rag);
		CHECK(rags && rags->price > 0 && (!intel || rags->price == 3), intel ? "the script says what a rag costs in intel" : "a rag has its price");
		if (!rags) return;
		const auto price = static_cast<INT32>(rags->price);
		CHECK(one.click(CoopShopPlace::Goods, rags->place, Rag) == CoopBookOutcome::Applied && one.deal(one.state.table) == CoopBookOutcome::Applied &&
			one.state.question && one.state.asks == static_cast<std::uint8_t>(intel ? ShopTableQuestion::PayIntel : ShopTableQuestion::PayFromAccount) &&
			one.state.amount == static_cast<std::uint32_t>(price), "it is asked for");
		if (failures) std::printf("  question %u, kind %u, amount %u, price %d, account %d\n", unsigned(one.state.question),
			unsigned(one.state.asks), unsigned(one.state.amount), int(price), int(LaptopSaveInfo.iCurrentBalance));
		const INT32 balance = LaptopSaveInfo.iCurrentBalance;
		CHECK(one.answer(one.state.question, true) == CoopBookOutcome::Applied && one.playersOffer().size() == 1 &&
			LaptopSaveInfo.iCurrentBalance == balance - (intel ? 0 : price) && one.state.intel == 10 - (intel ? price : 0), "and paid with what they take");
		EndDedicatedCoopShop("done");
		Totals after = Count();
		// Intel is no money: what the dealer was given is nowhere.
		if (intel) after[Money] = before.at(Money);
		bool has = false;
		for (int place = 0; place < NUM_INV_SLOTS; ++place)
			has = has || (ivan.inventory()[place].exists() && ivan.inventory()[place].usItem == Rag);
		CHECK(after == before && has, "the rag is the merc's");
	}
	armsDealerInfo[StoreShop].uiFlags = kind;
	keeper.roster().active() = keeper.roster().inSector() = FALSE;
	Strip(ivan);
	ClearGround();
}

// What lies where, for a step that went wrong.
void Tell(const char* where, const INVENTORY_IN_SLOT& slot)
{
	if (slot.fActive || slot.sItemIndex)
		std::printf("  %s: item %d of %u, pocket %d, flags %x, active %d\n", where, slot.sItemIndex, unsigned(slot.ubIdOfMercWhoOwnsTheItem),
			slot.bSlotIdInOtherLocation, unsigned(slot.uiFlags), int(slot.fActive));
}
void TellTable()
{
	Tell("in hand", gMoveingItem);
	int boxes = 0;
	const INVENTORY_IN_SLOT* area = ShopTablePlayersOffer(boxes);
	for (int slot = 0; slot < boxes; ++slot) Tell("the player's offer", area[slot]);
	area = ShopTableDealersOffer(boxes);
	for (int slot = 0; slot < boxes; ++slot) Tell("the dealer's offer", area[slot]);
	for (std::uint16_t slot = 0; slot < 3; ++slot)
		std::printf("  merc %u has %u pockets\n", unsigned(slot), unsigned(GetJa2SoldierRepository().resolve(slot)->inventory().size()));
}

// Whatever two players order, from old pictures too, and wherever it ends.
void AtRandom(Player& one, Player& two, TacticalActor& ivan, TacticalActor& fox, unsigned seed)
{
	Restock();
	RefillAccount();
	Strip(ivan);
	Strip(fox);
	Give(ivan.inventory()[SMALLPOCK1POS], Knife, {80, 70, 60});
	Give(ivan.inventory()[SMALLPOCK2POS], Rag, {90, 100});
	Give(fox.inventory()[SMALLPOCK1POS], Knife, {30});
	CreateMoney(900, &fox.inventory()[SMALLPOCK3POS]);
	Give(ivan.inventory()[SMALLPOCK3POS], SW38, {80});
	Give(ivan.inventory()[SMALLPOCK4POS], SILENCER, {70, 60});
	const Totals before = Count();
	std::mt19937 dice(seed);
	const auto roll = [&](unsigned below) { return static_cast<unsigned>(dice() % below); };
	int applied = 0, others = 0;
	bool whole = true;
	const INT32 stood = fox.position().gridNo();
	for (int step = 0; step < 900 && whole; ++step)
	{
		unsigned what = 99;
		try
		{
			if (!DedicatedCoopShopOpen()) Talk(one, ivan, roll(3) ? FranzId : ArnieId);
			if (!roll(4)) Serve(one, two);
			if (IsZero(one.view.player) || !one.state.shop) Serve(one, two);
			CoopBookOutcome outcome = CoopBookOutcome::None;
			const auto any = [&](CoopShopPlace place, const std::vector<CoopShopSlot>& slots) {
				const std::uint16_t slot = !slots.empty() && roll(5) ? slots[roll(static_cast<unsigned>(slots.size()))].place : static_cast<std::uint16_t>(roll(12));
				std::uint16_t item = 0;
				for (const CoopShopSlot& candidate : slots) if (candidate.place == slot) item = candidate.item;
				return one.click(place, slot, item, roll(4) == 0, roll(3) == 0);
			};
			TacticalActor& customer = one.state.customer == GetJa2TacticalEntityId(fox) ? fox : ivan;
			switch (what = roll(16))
			{
				case 0: case 1: outcome = any(CoopShopPlace::Goods, one.goods()); break;
				case 2: outcome = any(CoopShopPlace::DealersOffer, one.dealersOffer()); break;
				case 3: case 4: outcome = any(CoopShopPlace::PlayersOffer, one.playersOffer()); break;
				case 5: case 6:
				{
					const int place = roll(2) ? SMALLPOCK1POS + static_cast<int>(roll(4)) : static_cast<int>(roll(NUM_INV_SLOTS));
					const std::uint16_t item = customer.inventory()[place].exists() ? customer.inventory()[place].usItem : 0;
					const INVENTORY_IN_SLOT* const held = ShopTableHand();
					outcome = held ? one.pocket(&PutFromDedicatedCoopShop, place, static_cast<std::uint16_t>(held->sItemIndex), false, false) :
						one.pocket(&TakeForDedicatedCoopShop, place, item, roll(2) != 0, roll(3) != 0);
					break;
				}
				case 7: case 8: outcome = one.deal(one.state.table); break;
				case 9:
					if (one.state.question) outcome = one.answer(one.state.question, roll(4) != 0);
					else outcome = one.plain(&DepositAtDedicatedCoopShop);
					break;
				case 10: outcome = one.customer(roll(2) ? ivan : fox); break;
				case 11: outcome = one.money(roll(2) ? CoopShopAccount : SMALLPOCK1POS + static_cast<int>(roll(4)), 1 + roll(400)); break;
				case 12:
				{
					const int place = SMALLPOCK1POS + static_cast<int>(roll(4));
					const std::uint16_t item = customer.inventory()[place].exists() ? customer.inventory()[place].usItem : 0;
					if (roll(3)) outcome = one.takeOne(place, item, static_cast<std::uint8_t>(roll(4)), roll(2) != 0);
					else
					{
						ItemBoxOrder order = On(roll(2) ? ItemBoxAct::Attach : ItemBoxAct::Detach, place, item);
						order.place = 0;
						if (order.act == ItemBoxAct::Detach) order.there = SILENCER;
						else if (roll(2) && item && customer.inventory()[place][0]->attachments.size()) order.there = customer.inventory()[place][0]->attachments.front().usItem;
						outcome = one.change(order, order.act == ItemBoxAct::Attach);
					}
					break;
				}
				case 13:
					// Mercs come and go, and so do things.
					fox.position().gridNo() = roll(3) ? stood : stood + 40;
					outcome = one.customer(roll(3) ? ivan : fox);
					break;
				case 14: outcome = one.boxes(static_cast<std::uint8_t>(1 + roll(14)), static_cast<std::uint8_t>(1 + roll(14))); break;
				default:
					if (!roll(6)) EndDedicatedCoopShop("the dice say so");
					else outcome = one.plain(&QuietDedicatedCoopShop);
					break;
			}
			++(outcome == CoopBookOutcome::Applied ? applied : others);
		}
		catch (const std::exception& error)
		{
			std::printf("step %d of seed %u, order %u: %s\n", step, seed, what, error.what());
			TellTable();
			CHECK(false, "stock's shop takes every order");
			EndDedicatedCoopShop("done");
			return;
		}
		if (ivan.inventory().size() != NUM_INV_SLOTS || fox.inventory().size() != NUM_INV_SLOTS)
		{
			std::printf("step %d of seed %u, order %u\n", step, seed, what);
			TellTable();
			CHECK(false, "nobody gets pockets they do not have");
			EndDedicatedCoopShop("done");
			return;
		}
		const Totals now = Count();
		if (now == before) continue;
		whole = false;
		for (const auto& [what, count] : before)
			std::printf("step %d of seed %u: %u was %lld, is %lld\n", step, seed, what, static_cast<long long>(count),
				static_cast<long long>(now.count(what) ? now.at(what) : 0));
	}
	EndDedicatedCoopShop("done");
	CHECK(whole && Count() == before, "no order loses or makes anything");
	CHECK(applied > 100 && others > 20, "and all kinds of answers came");
	std::printf("at random %u: %d done, %d not\n", seed, applied, others);
	fox.position().gridNo() = stood;
	ClearGround();
	Strip(ivan);
	Strip(fox);
}
}

int main()
{
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	CHECK(InstallGameSimulationRandom(20261226) == GameSimulationRandomInstallError::None, "the fixture has its random numbers");
	GameContext& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(), "the runtime starts");
	CHECK(InitializeMemoryManager(), "native allocator starts");
	// The books are real files: stock reads the balance from them.
	const std::filesystem::path books = std::filesystem::temp_directory_path() /
		("ja2-native-coop-shop-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
	std::filesystem::create_directories(books / "TEMP");
	{
		std::ofstream file(books / "TEMP" / "finances.dat", std::ios::binary);
		file.write(reinterpret_cast<const char*>(&Balance), sizeof(Balance));
	}
	// Stock asks this script which dealers trade in intel each time a table is laid out.
	std::filesystem::create_directories(books / "scripts");
	{
		std::ofstream script(books / "scripts" / "Overhead.lua");
		script << "function AddArmsDealerAdditionalIntelData() AddArmsDealerAdditionalIntelDataItem(" << int(StoreShop) << ", " << Rag
			<< ", 3, 5) end\n"
			// What a keeper without a name says, and a merc to them: nothing here, as in the game's own script.
			<< "function HandleNPCMerchantQuote() end\nfunction HandleAdditionalDialogue() end\n";
		CHECK(script.good(), "the dealers' script is written");
	}
	vfs_init::VfsConfig config;
	auto* profile = new vfs_init::Profile();
	profile->m_name = L"native-coop-shop-books";
	profile->m_root = vfs::Path(books.generic_u8string());
	profile->m_writable = true;
	auto* location = new vfs_init::Location();
	location->m_type = L"DIRECTORY";
	profile->addLocation(location, true);
	config.addProfile(profile, true);
	CHECK(vfs_init::initVirtualFileSystem(config, false) && InitializeFileManager(nullptr), "the books are there");
	if (failures) return 1;
	DedicatedServerOptions options;
	options.enabled = true;
	options.mode = DedicatedServerMode::Coop;
	InstallDedicatedServerOptions(options);

	GetJa2SoldierRepository().initializeSlots();
	ResetJa2TacticalActorRosters();
	ResetJa2TacticalInterruptForNewWorld();
	ResetJa2TacticalWorldItemDirectory();
	CHECK(AllocateWorldTileMap(static_cast<std::uint32_t>(WORLD_MAX)), "the map exists");
	InitRenderParams(0);
	NotifyJa2TacticalWorldLoaded(1);
	RestoreJa2TacticalTurnState(ACTIVE | REALTIME, OUR_TEAM, 0);
	RestoreJa2CampaignClock(3 * 86400, 1 * 86400);
	gbPlayerNum = OUR_TEAM;
	is_networked = is_client = is_server = false;
	gusSelectedSoldier = NOBODY;
	gGameOptions.ubInventorySystem = INVENTORY_NEW;
	gGameOptions.fNewTraitSystem = FALSE;
	// What goes into a pocket moves the merc's morale, and that asks how far the campaign is:
	// x86 stops at a missing divisor, while ARM makes it a zero.
	gGameOptions.ubDifficultyLevel = DIF_LEVEL_EASY;
	zDiffSetting[DIF_LEVEL_EASY].iNumKillsPerProgressPoint = 10;
	NUMBER_OF_SAMS = 1;
	gpSamSectorX[0] = 2;
	gpSamSectorY[0] = 4;
	SectorInfo[SECTOR(2, 4)].ubTraversability[THROUGH_STRATEGIC_MOVE] = ROAD;
	CHECK(CalcTotalImportantSectors() > 0 && TotalVisitableSurfaceSectors() > 0, "the campaign's progress can be counted");
	gGameExternalOptions.ubStraightSightRange = 14;
	for (auto& level : gGameExternalOptions.ubBrightnessVisionMod) level = 100;
	TacticalActorVisibility::initializeRanges();
	for (int tile = -4; tile <= 4; ++tile)
		for (int row = -4; row <= 4; ++row) GetMapElement(Middle() + tile + row * WORLD_COLS).ubTerrainID = FLAT_GROUND;
	for (auto& team : gTacticalStatus.Team) { team.bFirstID = SoldierID{1}; team.bLastID = SoldierID{0}; }
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0};
	gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{2};
	gTacticalStatus.Team[CIV_TEAM].bFirstID = SoldierID{200};
	gTacticalStatus.Team[CIV_TEAM].bLastID = SoldierID{202};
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

	gArmsDealersInventory.resize(NUM_ARMS_DEALERS);
	for (ARMS_DEALER_INFO& dealer : armsDealerInfo) dealer.ubShopKeeperID = NO_PROFILE;
	armsDealerInfo[FranzShop].ubShopKeeperID = FranzId;
	armsDealerInfo[FranzShop].ubTypeOfArmsDealer = ARMS_DEALER_BUYS_SELLS;
	armsDealerInfo[FranzShop].dBuyModifier = 0.7f;
	armsDealerInfo[FranzShop].dSellModifier = 1.1f;
	armsDealerInfo[FranzShop].uiFlags = ARMS_DEALER_GIVES_CHANGE | ARMS_DEALER_ACCEPTS_GIFTS;
	armsDealerInfo[ArnieShop].ubShopKeeperID = ArnieId;
	armsDealerInfo[ArnieShop].ubTypeOfArmsDealer = ARMS_DEALER_REPAIRS;
	armsDealerInfo[ArnieShop].dRepairSpeed = 1.0f;
	armsDealerInfo[ArnieShop].dRepairCost = 0.8f;
	armsDealerInfo[ArnieShop].uiFlags = ARMS_DEALER_GIVES_CHANGE | ARMS_DEALER_HAS_NO_INVENTORY;
	armsDealerInfo[StoreShop].ubTypeOfArmsDealer = ARMS_DEALER_BUYS_SELLS;
	armsDealerInfo[StoreShop].dBuyModifier = armsDealerInfo[StoreShop].dSellModifier = 1.0f;
	armsDealerInfo[StoreShop].uiFlags = ARMS_DEALER_GIVES_CHANGE;
	gMercProfiles[FranzId].Type = PROFILETYPE_NPC;
	wcscpy(gMercProfiles[FranzId].zNickname, L"Franz");
	LaptopSaveInfo.iCurrentBalance = Balance;

	TacticalActor& ivan = Person(0, IvanId, Middle(), OUR_TEAM);
	TacticalActor& fox = Person(1, FoxId, Middle() + 2, OUR_TEAM);
	TacticalActor& guest = Person(2, GuestId, Middle() + 2 * WORLD_COLS, OUR_TEAM);
	TacticalActor& franz = Person(200, FranzId, Middle() - 2, CIV_TEAM);
	(void)Person(201, ArnieId, Middle() - 2 * WORLD_COLS, CIV_TEAM);
	const auto letters = std::make_unique<Letters>();
	if (failures) return 1;
	Player one{1}, two{2};
	one.view.mercs = {GetJa2TacticalEntityId(ivan), GetJa2TacticalEntityId(fox)};
	two.view.mercs = {GetJa2TacticalEntityId(guest)};
	HostDedicatedCoopShops();
	CHECK(CanTradeAtShopTable(ivan, FranzShop, NOBODY) && CanTradeAtShopTable(ivan, ArnieShop, NOBODY), "the merc stands at the counter");
	if (failures) return 1;

	std::puts("buying and selling");
	BuyAndSell(one, two, ivan, fox);
	std::puts("the pockets");
	Pockets(one, two, ivan, fox);
	// The first deals changed the account; the later ones only compare.
	std::puts("dropping out");
	DropOut(one, two, ivan);
	std::puts("gifts");
	Gifts(one, two, ivan, guest, franz);
	std::puts("repair");
	Repair(one, two, ivan);
	std::puts("goodbye");
	Goodbye(one, two, ivan);
	std::puts("the talk panel");
	TalkPanel(one, two, fox, video);
	std::puts("meanwhile");
	Meanwhile(one, two, ivan, fox, franz);
	std::puts("at random");
	for (const unsigned seed : {3u, 5u, 8u}) AtRandom(one, two, ivan, fox, seed);
	std::puts("a store");
	Store(one, two, ivan);
	UnhostDedicatedCoopShops();
	CHECK(!ShopTableOnly(), "without the server stock has its screen again");

	for (TacticalActor* merc : {&ivan, &fox, &guest}) Strip(*merc);
	ClearGround();
	gAnimSurfaceDatabase[0] = surface;
	ReleaseWorldTileMap();
	vfs::CVirtualFileSystem::shutdownVFS();
	std::error_code ignored;
	std::filesystem::remove_all(books, ignored);
	std::puts(failures ? "native co-op shop: FAIL" : "native co-op shop: PASS");
	return failures ? 1 : 0;
}
