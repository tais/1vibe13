#include "MercGearKit.h"

#include "GameSettings.h"
#include "Item Types.h"
#include "Soldier Profile.h"
#include "Weapons.h"

#include <algorithm>

void GiveMercGearKit(UINT8 profileId, UINT8 kitNumber)
{
	if (profileId >= NUM_PROFILES || kitNumber >= NUM_MERCSTARTINGGEAR_KITS) return;
	MERCPROFILESTRUCT& profile = gMercProfiles[profileId];
	const MERCPROFILEGEAR& kit = gMercProfileGear[profileId][kitNumber];
	if (UsingNewInventorySystem() == true)
	{
		profile.clearInventory();
		profile.ubInvUndroppable = 0;
		// Everything but the load bearing gear, which has its own list.
		for (UINT32 slot = INV_START_POS; slot < NUM_INV_SLOTS; ++slot)
		{
			if (kit.inv[slot] == NONE) continue;
			profile.inv[slot] = kit.inv[slot];
			profile.bInvStatus[slot] = kit.iStatus[slot];
			profile.bInvNumber[slot] = slot > 5 ? kit.iNumber[slot] : 1;
		}
		for (UINT32 i = 0; i < 5; ++i)
		{
			if (kit.lbe[i] == NONE) continue;
			profile.inv[i + VESTPOCKPOS] = kit.lbe[i];
			profile.bInvStatus[i + VESTPOCKPOS] = kit.lStatus[i];
			profile.bInvNumber[i + VESTPOCKPOS] = 1;
		}
	}
	profile.bMainGunAttractiveness = -1;
	profile.bArmourAttractiveness = -1;
	for (std::size_t slot = 0; slot < profile.inv.size(); ++slot)
	{
		const INT32 item = profile.inv[slot];
		if (item == NOTHING) continue;
		if (Item[item].usItemClass & IC_GUN) profile.bMainGunAttractiveness = Weapon[item].ubDeadliness;
		if (Item[item].usItemClass & IC_ARMOUR)
			profile.bArmourAttractiveness = std::min<int>(128, Armour[Item[item].ubClassIndex].ubProtection);
	}

	//tais: a kit may have a price of its own, or a change in percent to that of its items
	if (kit.AbsolutePrice >= 0 && kit.AbsolutePrice <= 32000)
	{
		profile.usOptionalGearCost = kit.AbsolutePrice;
		return;
	}
	UINT16 cost = 0;
	for (std::size_t slot = 0; slot < profile.inv.size(); ++slot)
	{
		const INT32 item = profile.inv[slot];
		if (item == NOTHING) continue;
		// The number is not always set for a single item.
		const int number = slot < kit.iNumber.size() ? std::max<int>(1, kit.iNumber[slot]) : 1;
		cost += number * Item[item].usPrice;
	}
	if (kit.PriceModifier != 0 && kit.PriceModifier <= 200 && kit.PriceModifier >= -100)
		profile.usOptionalGearCost = (UINT16)(cost * ((FLOAT)(kit.PriceModifier + 100) / 100));
	else
		profile.usOptionalGearCost = cost;
}
