#include "BobbyRayCart.h"

#include "BobbyRGuns.h"
#include "BobbyRMailOrder.h"
#include "finances.h"
#include "Game Clock.h"
#include "LaptopSave.h"
#include "PostalService.h"

#include <cstring>
#include <vector>

// BobbyRGuns.cpp
UINT32 CalculateTotalPurchasePrice();
// BobbyRMailOrder.cpp
extern std::vector<PDestinationStruct> gDestinationTable;
extern INT32 gbSelectedCity;
extern CPostalService gPostalService;
UINT32 CalcCostFromWeightOfPackage(UINT8 ubTypeOfService);
UINT32 CalcPackageTotalWeight();
void RemovePurchasedItemsFromBobbyRayInventory();

namespace
{
// Every item of the cart where the page showed it, and enough of it.
bool StillThere()
{
	bool any = false;
	for (const BobbyRayPurchaseStruct& purchase : BobbyRayPurchases)
	{
		if (!purchase.ubNumberPurchased) continue;
		any = true;
		const std::size_t place = purchase.usBobbyItemIndex;
		const STORE_INVENTORY* const shop = purchase.fUsed ? LaptopSaveInfo.BobbyRayUsedInventory : LaptopSaveInfo.BobbyRayInventory;
		if (!BobbyRayCommerceModel::IsIndexInBoundedList(place,
				LaptopSaveInfo.usInventoryListLength[purchase.fUsed ? BOBBY_RAY_USED : BOBBY_RAY_NEW], MAXITEMS) ||
			!purchase.usItemIndex || shop[place].usItemIndex != purchase.usItemIndex) return false;
		unsigned wanted = 0;
		for (const BobbyRayPurchaseStruct& other : BobbyRayPurchases)
			if (other.usBobbyItemIndex == purchase.usBobbyItemIndex && !other.fUsed == !purchase.fUsed)
				wanted += other.ubNumberPurchased;
		if (wanted > shop[place].ubQtyOnHand) return false;
	}
	return any;
}

BobbyRaySale Sell(UINT16 destination, UINT8 service, INT32 price)
{
	if (service >= 3) return BobbyRaySale::Invalid;
	RefreshBobbyRayDestinationSnapshot();
	gbSelectedCity = -1;
	for (std::size_t i = 0; i < gDestinationTable.size(); ++i)
		if (gDestinationTable[i] && gDestinationTable[i]->usID == destination) gbSelectedCity = static_cast<INT32>(i);
	if (gbSelectedCity < 0) return BobbyRaySale::Invalid;
	if (!StillThere()) return BobbyRaySale::Changed;
	for (BobbyRayPurchaseStruct& purchase : BobbyRayPurchases)
		if (purchase.ubNumberPurchased)
			purchase.bItemQuality = purchase.fUsed
				? static_cast<INT8>(LaptopSaveInfo.BobbyRayUsedInventory[purchase.usBobbyItemIndex].ubItemQuality) : 100;
	const INT32 total = static_cast<INT32>(CalculateTotalPurchasePrice() + CalcCostFromWeightOfPackage(service));
	if (total > price) return BobbyRaySale::Changed;
	if (total > LaptopSaveInfo.iCurrentBalance) return BobbyRaySale::NoMoney;
	if (gPostalService.LookupShipmentList().size() >= MAX_SHIPMENTS) return BobbyRaySale::TooMany;
	if (!AddNewBobbyRShipment(BobbyRayPurchases, destination, service, TRUE, CalcPackageTotalWeight()))
		return BobbyRaySale::Failed;
	AddTransactionToPlayersBook(BOBBYR_PURCHASE, 0, GetWorldTotalMin(), -total);
	RemovePurchasedItemsFromBobbyRayInventory();
	return BobbyRaySale::Done;
}
}

BobbyRaySale SellBobbyRayCart(UINT16 destination, UINT8 service, INT32 price)
{
	const BobbyRaySale sale = Sell(destination, service, price);
	gbSelectedCity = -1;
	std::memset(BobbyRayPurchases, 0, sizeof(BobbyRayPurchases));
	return sale;
}

bool KeepWhatBobbyRayHas()
{
	bool allThere = true;
	for (BobbyRayPurchaseStruct& purchase : BobbyRayPurchases)
	{
		if (!purchase.ubNumberPurchased) continue;
		const STORE_INVENTORY* const shop = purchase.fUsed ? LaptopSaveInfo.BobbyRayUsedInventory : LaptopSaveInfo.BobbyRayInventory;
		const bool sameItem = BobbyRayCommerceModel::IsIndexInBoundedList(purchase.usBobbyItemIndex,
			LaptopSaveInfo.usInventoryListLength[purchase.fUsed ? BOBBY_RAY_USED : BOBBY_RAY_NEW], MAXITEMS) &&
			shop[purchase.usBobbyItemIndex].usItemIndex == purchase.usItemIndex;
		const UINT8 left = sameItem ? shop[purchase.usBobbyItemIndex].ubQtyOnHand : 0;
		if (purchase.ubNumberPurchased <= left) continue;
		allThere = false;
		if (left) purchase.ubNumberPurchased = left;
		else purchase = {};
	}
	return allThere;
}

void TakeSoldCartOut(const std::vector<BobbyRayPurchaseStruct>& sold)
{
	for (const BobbyRayPurchaseStruct& gone : sold)
		for (BobbyRayPurchaseStruct& purchase : BobbyRayPurchases)
		{
			if (!purchase.ubNumberPurchased || purchase.usItemIndex != gone.usItemIndex ||
				purchase.usBobbyItemIndex != gone.usBobbyItemIndex || !purchase.fUsed != !gone.fUsed) continue;
			if (purchase.ubNumberPurchased > gone.ubNumberPurchased) purchase.ubNumberPurchased -= gone.ubNumberPurchased;
			else purchase = {};
			break;
		}
}
