// Bobby Ray in a co-op campaign, on stock's own shop, post and ledger: two players buy from
// one shelf, an order is paid once, and a parcel arrives while nobody is there.
#include "types.h"
#include "BobbyRGuns.h"
#include "BobbyRMailOrder.h"
#include "BobbyRShipments.h"
#include "BobbyRayCart.h"
#include "CampaignClockAdapter.h"
#include "CampaignEventAdapter.h"
#include "CoopCampaignSectionData.h"
#include "DedicatedCoopLaptopOrders.h"
#include "email.h"
#include "FileMan.h"
#include "Game Event Hook.h"
#include "Game Events.h"
#include "GameContext.h"
#include "GameSettings.h"
#include "Item Types.h"
#include "Items.h"
#include "laptop.h"
#include "LaptopGate.h"
#include "LaptopSave.h"
#include "MemMan.h"
#include "mousesystem.h"
#include "PostalService.h"
#include "Quests.h"
#include "strategic.h"
#include "strategicmap.h"
#include "World Items.h"
#include "World Tile Map.h"
#include "worlddef.h"

#include <Multiplayer/CoopLaptopOrders.h>

#include <vfs/Core/vfs.h>
#include <vfs/Core/Location/vfs_directory_tree.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{
	std::fprintf(stderr, "unexpected shutdown: %s\n", message ? message : ""); std::exit(1);
}

// The shop's pages.
extern CPostalService gPostalService;
extern std::vector<PDestinationStruct> gDestinationTable;
extern std::vector<PShipmentStruct> gShipmentTable;
extern INT32 gbSelectedCity, giGrandTotal;
extern UINT8 gubSelectedLight, gubDropDownAction;
extern BOOLEAN gfCanAcceptOrder, gfBobbyRDropDownRegionsCreated;
extern UINT32 guiPreviousLaptopMode;
extern UINT16 gubCurPage, gubNumPages, gusFirstItemIndex;
void PurchaseBobbyOrder();
void KeepBobbyRDropDownShown();
void SelectConfirmOrderRegionCallBack(MOUSE_REGION*, INT32);
extern WorldItems gAllWorldItems;

namespace
{
using namespace CoopSession;
using Bytes = std::vector<std::uint8_t>;
int failures = 0;
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); std::fflush(stdout); } } while (0)

constexpr std::int32_t Money = 50000;
// Items: 1 to 9 fill the miscellaneous shelf, the last one is a kit.
constexpr std::uint16_t Rope = 1, Lamp = 2, Kit = 10;
// Next-day delivery costs this much for a kilogram to every place, and a parcel is charged as
// two kilograms at least.
constexpr std::int32_t Fee = 50, SmallParcel = 2 * Fee;
constexpr INT32 Crate = 10112, PablosPlace = 1;

struct Fixture
{
	std::filesystem::path root = std::filesystem::temp_directory_path() /
		("ja2-coop-bobby-ray-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
	std::uint16_t drassen = 0, austin = 0, meduna = 0;

	Fixture()
	{
		std::filesystem::create_directories(root / "TEMP");
		ledgers();
		CHECK(InitializeMemoryManager(), "memory starts");
		auto* profile = new vfs::CVirtualProfile(L"_COOP_BOBBY_RAY", vfs::Path(root.c_str()), true);
		getVFS()->getProfileStack()->pushProfile(profile);
		auto* tree = new vfs::CDirectoryTree(vfs::Path(""), vfs::Path(root.c_str()));
		CHECK(tree->init(), "the private files are there");
		profile->addLocation(tree);
		CHECK(getVFS()->addLocation(tree, profile), "and mounted");
		CHECK(InitializeFileManager(nullptr), "the reader starts");
		CHECK(AllocateWorldTileMap(WORLD_MAX), "a world without a map");
		goods();
		post();
	}
	~Fixture()
	{
		clear();
		gPostalService.Clear(false);
		ReleaseWorldTileMap(); ShutdownFileManager();
		vfs::CVirtualFileSystem::shutdownVFS(); ShutdownMemoryManager();
		std::error_code ignored; std::filesystem::remove_all(root, ignored);
	}
	void ledgers() const
	{
		std::ofstream finance(root / "TEMP/finances.dat", std::ios::binary | std::ios::trunc);
		finance.write(reinterpret_cast<const char*>(&Money), sizeof(Money));
		std::ofstream history(root / "TEMP/History.dat", std::ios::binary | std::ios::trunc);
	}
	std::size_t booked() const { return static_cast<std::size_t>(std::filesystem::file_size(root / "TEMP/finances.dat")); }
	static void goods()
	{
		gMAXITEMS_READ = Kit + 1;
		for (std::uint16_t i = Rope; i <= Kit; ++i)
		{
			Item[i].uiIndex = i;
			Item[i].usItemClass = i == Kit ? IC_KIT : IC_MISC;
			Item[i].usPrice = i * 100;
			Item[i].ubWeight = 10;
			Item[i].ubPerPocket = 1;
		}
	}
	// Without the callback of the laptop's start-up, as on a server that goes on with a campaign.
	void post()
	{
		gPostalService.Clear(false);
		std::wstring place = L"Drassen", abroad = L"Austin", capital = L"Meduna", speed = L"fast";
		drassen = gPostalService.AddDestination(1, 13, 2, 0, Crate, place.data());
		austin = gPostalService.AddDestination(2, 0, 0, 0, 0, abroad.data());
		meduna = gPostalService.AddDestination(3, 3, 14, 0, 10959, capital.data());
		for (std::int8_t days = 1; days <= 3; ++days)
		{
			const UINT8 service = gPostalService.AddDeliveryMethod(speed.data());
			for (UINT32 index = 1; index <= 3; ++index)
				(void)gPostalService.SetDestinationDeliveryInfo(service, index, static_cast<UINT16>(Fee / days), days);
		}
	}
	static void clear()
	{
		GetJa2CampaignEventQueue().clear();
		ShutDownEmailList();
		gAllWorldItems = {};
		gLaptopGate = {};
	}
	// A campaign with money, an open shop with five of everything, and an honest airport.
	void campaign()
	{
		clear();
		ledgers();
		gPostalService.Clear(true);
		std::memset(BobbyRayPurchases, 0, sizeof(BobbyRayPurchases));
		std::fill(std::begin(gubFact), std::end(gubFact), UINT8{0});
		InitializeJa2CampaignClock(86400 + 8 * 3600);
		LaptopSaveInfo.iCurrentBalance = Money;
		LaptopSaveInfo.fBobbyRSiteCanBeAccessed = TRUE;
		std::memset(LaptopSaveInfo.BobbyRayInventory, 0, sizeof(LaptopSaveInfo.BobbyRayInventory));
		std::memset(LaptopSaveInfo.BobbyRayUsedInventory, 0, sizeof(LaptopSaveInfo.BobbyRayUsedInventory));
		for (std::uint16_t i = Rope; i <= Kit; ++i) stock(i) = {i, 5, 0, 100, TRUE, 0};
		LaptopSaveInfo.usInventoryListLength[BOBBY_RAY_NEW] = Kit;
		LaptopSaveInfo.BobbyRayUsedInventory[0] = {Lamp, 1, 0, 60, TRUE, 0};
		LaptopSaveInfo.usInventoryListLength[BOBBY_RAY_USED] = 1;
		gGameExternalOptions.fStealingDisabled = TRUE;
		gGameExternalOptions.gubChanceOfShipmentLost = 0;
		StrategicMap[CALCULATE_STRATEGIC_INDEX(13, 2)].fEnemyControlled = FALSE;
		StrategicMap[CALCULATE_STRATEGIC_INDEX(3, 14)].fEnemyControlled = TRUE;
		StrategicMap[CALCULATE_STRATEGIC_INDEX(0, 0)].fEnemyControlled = TRUE;
	}
	// Where the item stands on the shelf.
	static std::uint16_t place(std::uint16_t item) { return static_cast<std::uint16_t>(item - 1); }
	static STORE_INVENTORY& stock(std::uint16_t item) { return LaptopSaveInfo.BobbyRayInventory[place(item)]; }

	CoopBobbyRayOrder cart(std::uint16_t item, std::uint8_t count, std::int32_t price) const
	{
		CoopBobbyRayOrder order;
		order.destination = drassen; order.price = price;
		order.items.push_back({item, place(item), count, false});
		return order;
	}
};

enum class Where { Map, Won, Battle };
CoopBookAnswer Buy(const CoopBobbyRayOrder& cart, std::uint8_t player = 1, Where where = Where::Map)
{
	CoopBookView view;
	view.player[0] = player;
	view.strategic = where == Where::Map; view.tactical = !view.strategic; view.securedSector = where == Where::Won;
	CoopBookOrder order;
	order.sessionEpoch = order.number = 1;
	order.kind = CoopLaptopOrderKind(CoopLaptopOrder::BuyFromBobbyRay);
	order.bytes = WriteCoopLaptopOrder(cart).bytes();
	for (const CoopBookOrderRow& row : DedicatedCoopLaptopOrders())
		if (row.kind == order.kind) return row.run(view, order);
	CHECK(false, "the server knows the order");
	return {};
}

std::size_t Parcels() { return gPostalService.LookupShipmentList().size(); }
std::vector<std::uint32_t> Arrivals()
{
	std::vector<std::uint32_t> parcels;
	for (const STRATEGICEVENT* event = GetStrategicEventListHead(); event; event = event->next)
		if (event->ubCallbackID == EVENT_POSTAL_SERVICE_SHIPMENT) parcels.push_back(event->uiParam);
	return parcels;
}
// The only parcel arrives, as its event says.
void Arrive()
{
	const std::vector<std::uint32_t> parcels = Arrivals();
	CHECK(parcels.size() == 1, "one parcel is on its way");
	if (parcels.empty()) return;
	CHECK(gPostalService.DeliverShipment(static_cast<UINT16>(parcels.front())), "the parcel arrives");
	GetJa2CampaignEventQueue().clear();
	CHECK(Parcels() == 0, "and is off the list");
}
// How many of the item lie there, or of any item.
unsigned Lying(INT32 grid, std::uint16_t item = 0)
{
	const INT32 sector = FindWorldItemSector(13, 2, 0);
	unsigned count = 0;
	if (sector >= 0)
		for (const WORLDITEM& lying : gAllWorldItems.Items[static_cast<std::size_t>(sector)])
			if (lying.fExists && lying.sGridNo == grid && (!item || lying.object.usItem == item)) count += lying.object.ubNumberOfObjects;
	return count;
}
unsigned Mails()
{
	unsigned count = 0;
	for (EmailPtr mail = pEmailList; mail; mail = mail->Next) ++count;
	return count;
}

void OneOrder(Fixture& fixture)
{
	fixture.campaign();
	const std::size_t before = fixture.booked();
	CoopBobbyRayOrder cart = fixture.cart(Rope, 2, 400 + SmallParcel + Fee);
	cart.items.push_back({Lamp, Fixture::place(Lamp), 1, false});
	// Three pieces of a kilogram each.
	CHECK(Buy(cart).outcome == CoopBookOutcome::Applied, "a cart is sold");
	const std::int32_t price = 2 * 100 + 200 + 3 * Fee;
	CHECK(LaptopSaveInfo.iCurrentBalance == Money - price, "for the price of the form");
	const std::size_t entry = fixture.booked() - before;
	CHECK(entry > 0, "which is in the finances");
	CHECK(Fixture::stock(Rope).ubQtyOnHand == 3 && Fixture::stock(Lamp).ubQtyOnHand == 4 && Fixture::stock(3).ubQtyOnHand == 5,
		"the shop has less of it");
	CHECK(Parcels() == 1 && Arrivals().size() == 1, "one parcel is on its way");
	const ShipmentStruct& parcel = gPostalService.LookupShipmentList().front();
	CHECK(parcel.ShipmentPackages.size() == 2 && parcel.ShipmentStatus == SHIPMENT_INTRANSIT && parcel.pDestination &&
		parcel.pDestination->usID == fixture.drassen, "with both things, to Drassen");
	CHECK(Buy(fixture.cart(Rope, 1, 100 + SmallParcel), 2, Where::Won).outcome == CoopBookOutcome::Applied &&
		fixture.booked() - before == 2 * entry, "and every order is one entry, also beside a sector that is won");
}

void TheLastOne(Fixture& fixture)
{
	fixture.campaign();
	Fixture::stock(Lamp).ubQtyOnHand = 1;
	const CoopBobbyRayOrder cart = fixture.cart(Lamp, 1, 200 + SmallParcel);
	CHECK(Buy(cart, 1).outcome == CoopBookOutcome::Applied, "one player gets the last one");
	const std::size_t booked = fixture.booked();
	CHECK(Buy(cart, 2).outcome == CoopBookOutcome::Stale, "the other one comes too late");
	CHECK(LaptopSaveInfo.iCurrentBalance == Money - 200 - SmallParcel && fixture.booked() == booked && Parcels() == 1 &&
		Fixture::stock(Lamp).ubQtyOnHand == 0, "and it is paid once");
	CHECK(Buy(fixture.cart(Rope, 3, 1000), 1).outcome == CoopBookOutcome::Applied &&
		Buy(fixture.cart(Rope, 3, 1000), 2).outcome == CoopBookOutcome::Stale && Fixture::stock(Rope).ubQtyOnHand == 2 && Parcels() == 2,
		"of a cart that is not all there nothing is sold");
}

void Refusals(Fixture& fixture)
{
	fixture.campaign();
	const auto nothing = [&] {
		return LaptopSaveInfo.iCurrentBalance == Money && !Parcels() && Arrivals().empty() && Fixture::stock(Rope).ubQtyOnHand == 5;
	};
	const CoopBobbyRayOrder cart = fixture.cart(Rope, 1, 100 + SmallParcel);
	CoopBobbyRayOrder wrong = cart;
	--wrong.price;
	CHECK(Buy(wrong).outcome == CoopBookOutcome::Stale && nothing(), "not for more than the player agreed to");
	wrong = cart; wrong.items.push_back({Rope, Fixture::place(Rope), 5, false}); wrong.price = Money;
	CHECK(Buy(wrong).outcome == CoopBookOutcome::Stale && nothing(), "two lines of one item count together");
	wrong = cart; wrong.items[0].place = Fixture::place(Lamp);
	CHECK(Buy(wrong).outcome == CoopBookOutcome::Stale && nothing(), "another item stands there now");
	wrong = cart; wrong.items[0].place = MAXITEMS;
	CHECK(Buy(wrong).outcome == CoopBookOutcome::Stale && nothing(), "nothing stands behind the shelf");
	wrong = cart; wrong.items.clear();
	CHECK(Buy(wrong).outcome == CoopBookOutcome::Stale && nothing(), "an empty cart is no order");
	wrong = cart; wrong.items.assign(11, {Rope, Fixture::place(Rope), 0, false});
	const CoopBookAnswer longer = Buy(wrong);
	CHECK(longer.outcome == CoopBookOutcome::Refused && longer.text.find(L" 10 ") != std::wstring::npos && nothing(),
		"nor one that is too long, and the player hears how long it may be");
	wrong = cart; wrong.service = 3;
	CHECK(Buy(wrong).outcome == CoopBookOutcome::Invalid && nothing(), "nor one with an unknown speed");
	wrong = cart; wrong.destination = 77;
	CHECK(Buy(wrong).outcome == CoopBookOutcome::Invalid && nothing(), "nor one to an unknown place");
	CHECK(Buy(cart, 1, Where::Battle).outcome == CoopBookOutcome::NotNow && nothing(), "nor one during a battle");
	LaptopSaveInfo.fBobbyRSiteCanBeAccessed = FALSE;
	CHECK(Buy(cart).outcome == CoopBookOutcome::Invalid && nothing(), "a closed shop sells nothing");
	LaptopSaveInfo.fBobbyRSiteCanBeAccessed = TRUE;
	LaptopSaveInfo.iCurrentBalance = 100 + SmallParcel - 1;
	const CoopBookAnswer poor = Buy(cart);
	CHECK(poor.outcome == CoopBookOutcome::Refused && poor.detail == static_cast<std::uint32_t>(CoopLaptopRefusal::NoMoney) && !Parcels(),
		"nor one without the money");
	LaptopSaveInfo.iCurrentBalance = Money;
	while (Parcels() < MAX_SHIPMENTS)
	{
		const UINT16 parcel = gPostalService.CreateNewShipment(fixture.drassen, 2, BOBBYR_SENDER_ID);
		if (!parcel || !gPostalService.AddPackageToShipment(parcel, Rope, 1, 100) || !gPostalService.SendShipment(parcel)) break;
	}
	CHECK(Parcels() == MAX_SHIPMENTS, "the post has all the parcels it can carry");
	CHECK(Buy(cart).outcome == CoopBookOutcome::NotNow && LaptopSaveInfo.iCurrentBalance == Money && Parcels() == MAX_SHIPMENTS &&
		Fixture::stock(Rope).ubQtyOnHand == 5, "then the shop waits, and nobody pays");
	CHECK(gPostalService.DeliverShipment(MAX_SHIPMENTS) && Buy(cart).outcome == CoopBookOutcome::Applied &&
		gPostalService.LookupShipmentList().back().usID == MAX_SHIPMENTS, "until a parcel arrived, whose number is free again");
	Bytes records;
	CHECK(CaptureCoopCampaignSection(CoopCampaignSection::Shipments, records), "and the campaign can still be saved");
}

void NobodyIsThere(Fixture& fixture)
{
	fixture.campaign();
	CoopBobbyRayOrder cart = fixture.cart(Rope, 3, Money);
	cart.items.push_back({Lamp, 0, 1, true});
	CHECK(Buy(cart).outcome == CoopBookOutcome::Applied, "new and second-hand goods in one cart");
	// The used lamp has 60 of 100 left: a fifth off its price.
	CHECK(LaptopSaveInfo.iCurrentBalance == Money - 300 - 160 - 4 * Fee, "at the price of its state");
	CHECK(LaptopSaveInfo.BobbyRayUsedInventory[0].ubQtyOnHand == 0 && Fixture::stock(Lamp).ubQtyOnHand == 5, "from its own shelf");
	Arrive();
	CHECK(Lying(Crate, Rope) == 3 && Lying(Crate, Lamp) == 1 && Lying(Crate) == 4, "everything lies at the airport");
	bool worn = false;
	const INT32 sector = FindWorldItemSector(13, 2, 0);
	if (sector >= 0)
		for (WORLDITEM& lying : gAllWorldItems.Items[static_cast<std::size_t>(sector)])
			worn = worn || (lying.fExists && lying.object.usItem == Lamp && lying.object[0]->data.objectStatus == 60);
	CHECK(worn, "the lamp as worn as it was sold");
	CHECK(Mails() == 1 && pEmailList->ubSender == BOBBY_R && pEmailList->iCurrentShipmentDestinationID == fixture.drassen &&
		!pEmailList->fRead, "and a mail tells where");
	CHECK(Buy(fixture.cart(Rope, 1, Money)).outcome == CoopBookOutcome::Applied, "a second order");
	Arrive();
	CHECK(Lying(Crate, Rope) == 4 && Mails() == 2, "lies with the first one");
}

// The numbers of parcels that arrived are used again.
void Restart(Fixture& fixture)
{
	fixture.campaign();
	const CoopBobbyRayOrder cart = fixture.cart(Rope, 1, Money);
	CHECK(Buy(cart).outcome == CoopBookOutcome::Applied && Buy(cart).outcome == CoopBookOutcome::Applied, "two orders");
	const UINT16 first = gPostalService.LookupShipmentList().front().usID, second = gPostalService.LookupShipmentList().back().usID;
	CHECK(gPostalService.DeliverShipment(first), "one parcel arrives");
	// The list stands in the order of the numbers, which its loader needs.
	CHECK(Buy(cart).outcome == CoopBookOutcome::Applied && gPostalService.LookupShipmentList().front().usID == first &&
		gPostalService.LookupShipmentList().back().usID == second, "another one gets its number");
	// The same records are in a saved campaign.
	Bytes records;
	CHECK(CaptureCoopCampaignSection(CoopCampaignSection::Shipments, records), "the campaign is saved");
	gPostalService.Clear(true);
	CHECK(LoadCoopCampaignSection(CoopCampaignSection::Shipments, records) && Parcels() == 2, "and goes on");
	CHECK(gPostalService.DeliverShipment(second) && gPostalService.DeliverShipment(first) && !Parcels() &&
		Lying(Crate, Rope) == 3 && Mails() == 3, "every parcel arrives");
}

void Pablo(Fixture& fixture)
{
	fixture.campaign();
	gGameExternalOptions.fStealingDisabled = FALSE;
	Fixture::stock(Rope).ubQtyOnHand = 100;
	CHECK(Buy(fixture.cart(Rope, 100, Money)).outcome == CoopBookOutcome::Applied, "a large order");
	Arrive();
	const unsigned stolen = Lying(PablosPlace, Rope), left = Lying(Crate, Rope);
	CHECK(stolen > 0 && stolen <= 50 && stolen + left == 100, "Pablo takes some of it");
	CHECK(Lying(PablosPlace) == stolen && Lying(Crate) == left, "and only what was in it");
	CHECK(gubFact[FACT_PABLOS_STOLE_FROM_LATEST_SHIPMENT] && Mails() == 1, "which the campaign knows");

	fixture.campaign();
	gGameExternalOptions.fStealingDisabled = FALSE;
	gubFact[FACT_PABLO_WONT_STEAL] = TRUE;
	Fixture::stock(Rope).ubQtyOnHand = 100;
	CHECK(Buy(fixture.cart(Rope, 100, Money)).outcome == CoopBookOutcome::Applied, "the same order");
	Arrive();
	CHECK(Lying(Crate, Rope) == 100 && !Lying(PablosPlace) && !gubFact[FACT_PABLOS_STOLE_FROM_LATEST_SHIPMENT],
		"an honest Pablo takes nothing");
}

void LostParcels(Fixture& fixture)
{
	fixture.campaign();
	gGameExternalOptions.gubChanceOfShipmentLost = 100;
	CHECK(Buy(fixture.cart(Rope, 1, Money)).outcome == CoopBookOutcome::Applied, "an order that will be lost");
	Arrive();
	CHECK(!Lying(Crate) && !Mails() && gubFact[FACT_LAST_SHIPMENT_CRASHED], "the plane came down");

	fixture.campaign();
	CoopBobbyRayOrder cart = fixture.cart(Rope, 1, Money);
	cart.destination = fixture.meduna;
	CHECK(Buy(cart).outcome == CoopBookOutcome::Applied, "an order to the enemy");
	Arrive();
	CHECK(gAllWorldItems.sectors.empty() && !Mails(), "who keeps it");

	// Stock's list has fifteen places abroad.
	fixture.campaign();
	StrategicMap[CALCULATE_STRATEGIC_INDEX(0, 0)].fEnemyControlled = FALSE;
	cart.destination = fixture.austin;
	CHECK(Buy(cart).outcome == CoopBookOutcome::Applied, "an order to Austin");
	Arrive();
	CHECK(gAllWorldItems.sectors.empty() && !Mails(), "stays there, and the campaign goes on");
}

// A page of a client asks the server. The other player's order changes what it shows.
class Asked final : public LaptopOrders
{
public:
	unsigned orders = 0, others = 0;
	UINT16 destination = 0;
	INT32 price = 0;
	LaptopReply reply = nullptr;
	void readMail(INT32, UINT32) override { ++others; }
	void deleteMail(INT32, UINT32) override { ++others; }
	void readFile(UINT8, UINT32) override { ++others; }
	void leaveAimMessage(UINT8) override { ++others; }
	void annoyAimMerc(UINT8) override { ++others; }
	bool hireAim(const LaptopAimHire&, LaptopReply) override { return other(); }
	bool openMercAccount(LaptopReply) override { return other(); }
	bool payMercs(LaptopReply) override { return other(); }
	bool hireMerc(UINT8, bool, UINT8, LaptopReply) override { return other(); }
	bool hireImp(const ImpCharacter&, INT32, LaptopReply) override { return other(); }
	bool insure(UINT8, INT32, INT32, LaptopReply) override { return other(); }
	bool orderFromBobbyRay(UINT16 to, UINT8, INT32 most, LaptopReply then) override
	{
		++orders; destination = to; price = most; reply = then;
		return true;
	}
	bool sendFlowers(const LaptopFlowers&, LaptopReply) override { return other(); }
	bool hirePmcTeam(UINT8, UINT8, UINT8, INT32, LaptopReply) override { return other(); }
	bool buyIntelScan(UINT8, bool, INT32, LaptopReply) override { return other(); }
	bool buyIntelOffer(const LaptopIntelOffer&, LaptopReply) override { return other(); }
	bool handInPhoto(UINT8, LaptopReply) override { return other(); }
	bool subscribeWho(bool, INT32, LaptopReply) override { return other(); }
	void switchFactories(const std::vector<LaptopFactorySwitch>&) override { ++others; }
	bool dismissMilitia(UINT32, LaptopReply) override { return other(); }
	void explain(LaptopAnswer) override { ++others; }

private:
	bool other() { ++others; return false; }
};

void PutInCart(std::size_t row, std::uint16_t item, std::uint16_t place, UINT8 count, bool used = false)
{
	BobbyRayPurchases[row] = {};
	BobbyRayPurchases[row].usItemIndex = item;
	BobbyRayPurchases[row].usBobbyItemIndex = place;
	BobbyRayPurchases[row].ubNumberPurchased = count;
	BobbyRayPurchases[row].fUsed = used;
}

// The server's answer finds the player on the form, or somewhere else.
void OrderForm(Fixture& fixture)
{
	fixture.campaign();
	Asked asked;
	gLaptopGate.mirror = true;
	gLaptopGate.orders = &asked;
	const auto order = [&] {
		std::memset(BobbyRayPurchases, 0, sizeof(BobbyRayPurchases));
		PutInCart(0, Rope, Fixture::place(Rope), 2);
		PutInCart(1, Lamp, 0, 1, true);
		RefreshBobbyRayDestinationSnapshot();
		for (std::size_t i = 0; i < gDestinationTable.size(); ++i)
			if (gDestinationTable[i] && gDestinationTable[i]->usID == fixture.drassen) gbSelectedCity = static_cast<INT32>(i);
		gfCanAcceptOrder = TRUE;
		asked.reply = nullptr;
		PurchaseBobbyOrder();
		CHECK(asked.reply, "the form waits for an answer");
	};
	const auto answer = [&](UINT32 shown, UINT32 wanted) {
		guiPreviousLaptopMode = shown; guiCurrentLaptopMode = wanted;
		if (asked.reply) asked.reply(LaptopAnswer::Done, 0);
	};
	order();
	answer(LAPTOP_MODE_BOBBY_R_MAILORDER, LAPTOP_MODE_BOBBY_R_MAILORDER);
	CHECK(!gfCanAcceptOrder && gbSelectedCity == -1 && BobbyRayPurchases[0].ubNumberPurchased == 2,
		"the form gets its stamp, over what was ordered");
	SelectConfirmOrderRegionCallBack(nullptr, MSYS_CALLBACK_REASON_RBUTTON_UP);
	CHECK(!BobbyRayPurchases[0].ubNumberPurchased && !BobbyRayPurchases[1].ubNumberPurchased, "which leaves the cart with the stamp");
	order();
	PutInCart(2, Kit, Fixture::place(Kit), 1);
	answer(LAPTOP_MODE_BOBBY_R_MAILORDER, LAPTOP_MODE_BOBBY_R_MAILORDER);
	SelectConfirmOrderRegionCallBack(nullptr, MSYS_CALLBACK_REASON_LBUTTON_UP);
	CHECK(guiCurrentLaptopMode == LAPTOP_MODE_BOBBY_R && BobbyRayPurchases[0].usItemIndex == Kit &&
		BobbyRayPurchases[0].ubNumberPurchased == 1 && !BobbyRayPurchases[1].ubNumberPurchased && !BobbyRayPurchases[2].ubNumberPurchased,
		"alone, when more was put in since");
	for (const bool client : {true, false})
	{
		order();
		answer(LAPTOP_MODE_BOBBY_R_MAILORDER, LAPTOP_MODE_BOBBY_R_MAILORDER);
		gLaptopGate.mirror = client;
		ExitBobbyRMailOrder();
		CHECK(!BobbyRayPurchases[0].ubNumberPurchased && !BobbyRayPurchases[1].ubNumberPurchased,
			"whoever leaves the stamp by another way cannot pay for the same goods again");
	}
	// Alone the player's own shop packed it.
	CHECK(Fixture::stock(Rope).ubQtyOnHand == 3 && !LaptopSaveInfo.BobbyRayUsedInventory[0].ubQtyOnHand, "in single player from the shelf");
	Fixture::stock(Rope).ubQtyOnHand = 5; LaptopSaveInfo.BobbyRayUsedInventory[0].ubQtyOnHand = 1;
	gLaptopGate.mirror = true;
	order();
	answer(LAPTOP_MODE_BOBBY_R_GUNS, LAPTOP_MODE_BOBBY_R_MAILORDER);
	CHECK(gfCanAcceptOrder && !BobbyRayPurchases[0].ubNumberPurchased && !BobbyRayPurchases[1].ubNumberPurchased,
		"a form that still loads shows no stamp, and what was sold cannot be ordered again");
	order();
	BobbyRayPurchases[0].ubNumberPurchased = 3;
	PutInCart(2, Kit, Fixture::place(Kit), 1);
	PutInCart(3, Lamp, Fixture::place(Lamp), 1);
	answer(LAPTOP_MODE_BOBBY_R_MISC, LAPTOP_MODE_BOBBY_R_MISC);
	CHECK(gfCanAcceptOrder && BobbyRayPurchases[0].usItemIndex == Rope && BobbyRayPurchases[0].ubNumberPurchased == 1 &&
		BobbyRayPurchases[1].usItemIndex == Kit && BobbyRayPurchases[1].ubNumberPurchased == 1 &&
		BobbyRayPurchases[2].usItemIndex == Lamp && !BobbyRayPurchases[2].fUsed && BobbyRayPurchases[2].ubNumberPurchased == 1 &&
		!BobbyRayPurchases[3].ubNumberPurchased, "what the player put in since the order stays in the cart");

	// Records come in while the list of places is open.
	constexpr UINT8 Nothing = 0, Close = 2, Draw = 3;
	gubDropDownAction = Nothing;
	KeepBobbyRDropDownShown();
	CHECK(gubDropDownAction == Nothing, "a closed list stays closed");
	gfBobbyRDropDownRegionsCreated = TRUE;
	KeepBobbyRDropDownShown();
	CHECK(gubDropDownAction == Draw, "an open one is drawn over the new page");
	gubDropDownAction = Close;
	KeepBobbyRDropDownShown();
	CHECK(gubDropDownAction == Close, "and one that the player closes is closed");
	gfBobbyRDropDownRegionsCreated = FALSE;
	gubDropDownAction = Nothing;
	gbSelectedCity = -1; gfCanAcceptOrder = TRUE;
	guiPreviousLaptopMode = guiCurrentLaptopMode = LAPTOP_MODE_NONE;
	std::memset(BobbyRayPurchases, 0, sizeof(BobbyRayPurchases));
	gLaptopGate = {};
}

void Pages(Fixture& fixture)
{
	fixture.campaign();
	Asked asked;
	gLaptopGate.mirror = true;
	gLaptopGate.orders = &asked;
	PutInCart(0, Rope, Fixture::place(Rope), 4);
	PutInCart(1, Lamp, 0, 1, true);
	RefreshBobbyRayDestinationSnapshot();
	for (std::size_t i = 0; i < gDestinationTable.size(); ++i)
		if (gDestinationTable[i] && gDestinationTable[i]->usID == fixture.drassen) gbSelectedCity = static_cast<INT32>(i);
	gubSelectedLight = 0; giGrandTotal = 810;
	PurchaseBobbyOrder();
	CHECK(asked.orders == 1 && !asked.others && asked.destination == fixture.drassen && asked.price == 810,
		"the form is sent to the server");
	CHECK(LaptopSaveInfo.iCurrentBalance == Money && !Parcels() && Arrivals().empty() && Fixture::stock(Rope).ubQtyOnHand == 5 &&
		BobbyRayPurchases[0].ubNumberPurchased == 4, "and changes nothing on the client");
	gbSelectedCity = -1;

	CHECK(KeepWhatBobbyRayHas(), "all of the cart is there");
	Fixture::stock(Rope).ubQtyOnHand = 3;
	LaptopSaveInfo.BobbyRayUsedInventory[0].ubQtyOnHand = 0;
	CHECK(!KeepWhatBobbyRayHas() && BobbyRayPurchases[0].ubNumberPurchased == 3 && !BobbyRayPurchases[1].ubNumberPurchased,
		"the cart keeps what is left in the shop");
	CHECK(KeepWhatBobbyRayHas(), "which can be ordered");
	std::memset(BobbyRayPurchases, 0, sizeof(BobbyRayPurchases));
	gLaptopGate = {};

	// Nine of the ten things are miscellaneous ones: three pages, one thing on the last.
	fixture.campaign();
	guiPreviousLaptopMode = guiCurrentLaptopMode = LAPTOP_MODE_BOBBY_R_MISC;
	guiCurrentMiscFilterMode = IC_MISC; guiCurrentMiscSubFilterMode = -1;
	SetFirstLastPagesForNew(IC_BOBBY_MISC, guiCurrentMiscFilterMode, guiCurrentMiscSubFilterMode);
	CHECK(gubNumPages == 3 && gubCurPage == 0, "the shelf has three pages");
	gubCurPage = 2;
	RecountBobbyRayShelf();
	CHECK(gubNumPages == 3 && gubCurPage == 2, "the player stays on the page");
	Fixture::stock(Rope).ubQtyOnHand = 0;
	guiPreviousLaptopMode = LAPTOP_MODE_BOBBY_R;
	RecountBobbyRayShelf();
	CHECK(gubNumPages == 3, "a page that still loads is left alone");
	guiPreviousLaptopMode = LAPTOP_MODE_BOBBY_R_MISC;
	RecountBobbyRayShelf();
	CHECK(gubNumPages == 2 && gubCurPage == 1 && gusFirstItemIndex == Fixture::place(Lamp), "a page that sold out is gone");
	for (std::uint16_t i = Rope; i <= Kit; ++i) Fixture::stock(i).ubQtyOnHand = i == Kit ? 1 : 0;
	RecountBobbyRayShelf();
	CHECK(gubNumPages == 0 && gubCurPage == 0 && gusFirstItemIndex == BOBBYR_NO_ITEMS, "with the filter the player chose");
	guiCurrentMiscFilterMode = -1;
	guiPreviousLaptopMode = guiCurrentLaptopMode = LAPTOP_MODE_NONE;
}

// The records of the server replace the client's, and no page keeps a parcel that is gone.
void Records(Fixture& fixture)
{
	fixture.campaign();
	CHECK(Buy(fixture.cart(Rope, 1, Money)).outcome == CoopBookOutcome::Applied &&
		Buy(fixture.cart(Lamp, 1, Money)).outcome == CoopBookOutcome::Applied, "two orders");
	Bytes shipments, laptop, world;
	CHECK(CaptureCoopCampaignSection(CoopCampaignSection::Shipments, shipments) &&
		CaptureCoopCampaignSection(CoopCampaignSection::Laptop, laptop) &&
		CaptureCoopCampaignSection(CoopCampaignSection::World, world), "the server's records");
	fixture.campaign();
	StrategicMap[CALCULATE_STRATEGIC_INDEX(0, 0)].fEnemyControlled = FALSE;
	gLaptopGate.mirror = true;
	CHECK(LoadCoopCampaignSection(CoopCampaignSection::Shipments, shipments) &&
		LoadCoopCampaignSection(CoopCampaignSection::Laptop, laptop) &&
		LoadCoopCampaignSection(CoopCampaignSection::World, world), "are the client's");
	RefreshBobbyRShipments();
	CHECK(Parcels() == 2 && gShipmentTable.size() == 2 && LaptopSaveInfo.iCurrentBalance == Money - 300 - 2 * SmallParcel &&
		Fixture::stock(Rope).ubQtyOnHand == 4 && Fixture::stock(Lamp).ubQtyOnHand == 4, "with parcels, money and stock");
	CHECK(StrategicMap[CALCULATE_STRATEGIC_INDEX(0, 0)].fEnemyControlled, "and the form asks before it sends something abroad");
	CHECK(LoadCoopCampaignSection(CoopCampaignSection::Shipments, shipments), "they come again");
	RefreshBobbyRShipments();
	std::size_t row = 0;
	for (ShipmentStruct& parcel : gPostalService.LookupShipmentList())
	{
		CHECK(row < gShipmentTable.size() && gShipmentTable[row] == &parcel, "the page has the new list");
		++row;
	}
	gLaptopGate = {};
}
}

int main()
{
	auto& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(), "the game starts");
	if (failures) return 1;
	Fixture fixture;
	gGameOptions.ubInventorySystem = 0; gGameOptions.ubAttachmentSystem = 0;
	gGameExternalOptions.autoSaveOnAssertionFailure = FALSE;
	gGameExternalOptions.fBobbyRayFastShipments = FALSE;
	gGameExternalOptions.ubBobbyRayMaxPurchaseAmount = 10;
	gModSettings.iPablosStolenDestGridNo = PablosPlace;
	OneOrder(fixture);
	TheLastOne(fixture);
	Refusals(fixture);
	NobodyIsThere(fixture);
	Restart(fixture);
	Pablo(fixture);
	LostParcels(fixture);
	OrderForm(fixture);
	Pages(fixture);
	Records(fixture);
	if (!failures) std::puts("native co-op Bobby Ray: all right");
	return failures ? 1 : 0;
}
