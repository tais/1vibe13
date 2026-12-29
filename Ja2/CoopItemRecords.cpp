#include "CoopItemRecords.h"

#include "GameSettings.h"
#include "Item Types.h"
#include "Items.h"
#include "Keys.h"
#include "Overhead Types.h"
#include "Weapons.h"

#include <algorithm>
#include <list>
#include <utility>

using CoopSession::CoopItem;
using CoopSession::CoopItemKind;
using CoopSession::CoopItemPocket;
using CoopSession::CoopItemUnit;

namespace
{
// Which part of stock's union an item of this number uses.
CoopItemKind KindOf(UINT16 item) noexcept
{
	if (item == OWNERSHIP) return CoopItemKind::Owner;
	if (item == ACTION_ITEM || item == SWITCH) return CoopItemKind::Bomb;
	const UINT32 itemClass = Item[item].usItemClass;
	if (itemClass & (IC_GUN | IC_LAUNCHER)) return CoopItemKind::Gun;
	if (itemClass & IC_AMMO) return CoopItemKind::Ammo;
	if (itemClass & IC_MONEY) return CoopItemKind::Money;
	if (itemClass & IC_KEY) return CoopItemKind::Key;
	if (itemClass & (IC_GRENADE | IC_BOMB)) return CoopItemKind::Bomb;
	if (itemClass & IC_LBEGEAR) return CoopItemKind::Pack;
	return CoopItemKind::Plain;
}

bool KnownItem(UINT32 item) noexcept
{
	// A test without the item table knows them all.
	return item < MAXITEMS && (gMAXITEMS_READ == 0 || item < gMAXITEMS_READ);
}

LBENODE* PocketsOf(const ObjectData& data) noexcept
{
	if (data.lbe.bLBE != -1) return nullptr;
	const auto found = std::find_if(LBEArray.begin(), LBEArray.end(),
		[&](const LBENODE& node) { return node.uniqueID == data.lbe.uniqueID; });
	return found == LBEArray.end() ? nullptr : &*found;
}

CoopItem Capture(const OBJECTTYPE& object, unsigned depth)
{
	CoopItem record;
	if (!object.exists() || object.usItem >= MAXITEMS || depth >= CoopSession::MaximumCoopItemDepth) return record;
	record.item = object.usItem;
	record.flags = object.fFlags;
	record.mission = object.ubMission;
	const CoopItemKind kind = KindOf(object.usItem);
	std::size_t left = object.ubNumberOfObjects;
	for (const StackedObjectData& one : object.objectStack)
	{
		if (!left) break;
		--left;
		const ObjectData& data = one.data;
		CoopItemUnit unit;
		unit.kind = kind;
		unit.status = data.objectStatus;
		switch (kind)
		{
			case CoopItemKind::Gun:
				unit.ammoType = data.gun.ubGunAmmoType;
				unit.gunState = data.gun.ubGunState;
				unit.rounds = data.gun.ubGunShotsLeft;
				unit.ammoItem = data.gun.usGunAmmoItem;
				unit.ammoStatus = data.gun.bGunAmmoStatus;
				break;
			case CoopItemKind::Ammo: unit.status = static_cast<std::int16_t>(data.ubShotsLeft); break;
			case CoopItemKind::Money: unit.amount = data.money.uiMoneyAmount; break;
			case CoopItemKind::Key: unit.key = data.key.ubKeyID; break;
			case CoopItemKind::Bomb:
				unit.detonator = data.misc.bDetonatorType;
				unit.delay = data.misc.bDelay;
				unit.bombItem = data.misc.usBombItem;
				unit.action = data.misc.bActionValue;
				unit.tolerance = data.misc.ubTolerance;
				break;
			case CoopItemKind::Owner:
				unit.ownerProfile = data.owner.ubOwnerProfile;
				unit.ownerGroup = data.owner.ubOwnerCivGroup;
				break;
			case CoopItemKind::Pack:
				if (const LBENODE* const pockets = PocketsOf(data))
				{
					unit.active = true;
					unit.zipped = pockets->ZipperFlag != FALSE;
					unit.packClass = pockets->lbeClass;
					const std::size_t count = (std::min)(pockets->inv.size(), CoopSession::MaximumCoopItemPockets);
					unit.pocketCount = static_cast<std::uint8_t>(count);
					for (std::size_t i = 0; i < count; ++i)
					{
						CoopItemPocket pocket;
						pocket.place = static_cast<std::uint8_t>(i);
						pocket.item = Capture(pockets->inv[i], depth + 1);
						if (pocket.item.exists()) unit.pockets.push_back(std::move(pocket));
					}
				}
				break;
			case CoopItemKind::Plain: break;
		}
		if (object.fFlags & OBJECT_KNOWN_TO_BE_TRAPPED) unit.trap = data.bTrap;
		unit.used = data.fUsed;
		unit.imprint = data.ubImprintID;
		unit.temperature = data.bTemperature;
		unit.direction = data.ubDirection;
		unit.wires = data.ubWireNetworkFlag;
		unit.defuse = data.bDefuseFrequency;
		unit.repairThreshold = data.sRepairThreshold;
		unit.objectFlags = data.sObjectFlag;
		for (const OBJECTTYPE& attachment : one.attachments)
		{
			if (unit.attachments.size() == CoopSession::MaximumCoopItemAttachments) break;
			unit.attachments.push_back(Capture(attachment, depth + 1));
		}
		// Empty places behind the last attachment say nothing.
		while (!unit.attachments.empty() && !unit.attachments.back().exists() && !UsingNewAttachmentSystem())
			unit.attachments.pop_back();
		record.units.push_back(std::move(unit));
	}
	return record;
}

bool Build(const CoopItem& record, OBJECTTYPE& object, SoldierID owner, unsigned depth)
{
	object.initialize();
	if (!record.exists() || depth >= CoopSession::MaximumCoopItemDepth) return true;
	if (!KnownItem(record.item) || record.units.size() > 255) return false;
	const CoopItemKind kind = KindOf(record.item);
	object.usItem = record.item;
	object.fFlags = record.flags;
	object.ubMission = record.mission;
	object.ubNumberOfObjects = static_cast<UINT8>(record.units.size());
	object.objectStack.resize(record.units.size());
	auto place = object.objectStack.begin();
	for (const CoopItemUnit& unit : record.units)
	{
		StackedObjectData& one = *place++;
		ObjectData& data = one.data;
		data.initialize();
		data.objectStatus = unit.status;
		// By this installation's own item table: a record that says otherwise is only a status.
		switch (unit.kind == kind ? kind : CoopItemKind::Plain)
		{
			case CoopItemKind::Gun:
				data.gun.bGunStatus = unit.status;
				data.gun.ubGunAmmoType = gMAXAMMOTYPES_READ == 0 || unit.ammoType < gMAXAMMOTYPES_READ ? unit.ammoType : 0;
				data.gun.ubGunShotsLeft = unit.rounds;
				data.gun.usGunAmmoItem = KnownItem(unit.ammoItem) ? unit.ammoItem : 0;
				data.gun.bGunAmmoStatus = unit.ammoStatus;
				data.gun.ubGunState = unit.gunState;
				break;
			case CoopItemKind::Ammo: data.ubShotsLeft = static_cast<UINT16>(unit.status); break;
			case CoopItemKind::Money:
				data.money.bMoneyStatus = unit.status;
				data.money.uiMoneyAmount = unit.amount;
				break;
			case CoopItemKind::Key:
				data.key.bKeyStatus = unit.status;
				data.key.ubKeyID = unit.key < NUM_KEYS ? unit.key : 0;
				break;
			case CoopItemKind::Bomb:
				data.misc.bBombStatus = unit.status;
				data.misc.bDetonatorType = unit.detonator;
				data.misc.bDelay = unit.delay;
				data.misc.usBombItem = KnownItem(unit.bombItem) ? unit.bombItem : 0;
				data.misc.ubBombOwner = NOBODY;
				data.misc.bActionValue = unit.action;
				data.misc.ubTolerance = unit.tolerance;
				break;
			case CoopItemKind::Owner:
				data.owner.ubOwnerProfile = unit.ownerProfile;
				data.owner.ubOwnerCivGroup = unit.ownerGroup;
				break;
			case CoopItemKind::Pack:
				data.lbe.bLBEStatus = unit.status;
				if (unit.active)
				{
					int number = 1;
					for (const LBENODE& node : LBEArray) number = (std::max)(number, node.uniqueID + 1);
					LBENODE pockets;
					pockets.uniqueID = number;
					pockets.lbeIndex = Item[record.item].ubClassIndex;
					pockets.lbeClass = unit.packClass;
					pockets.ubID = owner;
					pockets.ZipperFlag = unit.zipped;
					pockets.uiNodeChecksum = 0;
					pockets.inv.resize(unit.pocketCount);
					LBEArray.push_back(std::move(pockets));
					// The list may grow while the contents are made: this node stays where it is.
					LBENODE& node = LBEArray.back();
					data.lbe.bLBE = -1;
					data.lbe.uniqueID = number;
					for (const CoopItemPocket& pocket : unit.pockets)
						if (pocket.place < node.inv.size() && !Build(pocket.item, node.inv[pocket.place], owner, depth + 1))
							node.inv[pocket.place].initialize();
				}
				break;
			case CoopItemKind::Plain: break;
		}
		data.bTrap = unit.trap;
		data.fUsed = unit.used;
		data.ubImprintID = unit.imprint;
		data.bTemperature = unit.temperature;
		data.ubDirection = unit.direction;
		data.ubWireNetworkFlag = unit.wires;
		data.bDefuseFrequency = unit.defuse;
		data.sRepairThreshold = unit.repairThreshold;
		data.sObjectFlag = unit.objectFlags;
		for (const CoopItem& attachment : unit.attachments)
		{
			one.attachments.emplace_back();
			if (!Build(attachment, one.attachments.back(), owner, depth + 1)) one.attachments.back().initialize();
		}
	}
	return true;
}

void Release(OBJECTTYPE& object, unsigned depth) noexcept
{
	if (!object.exists()) return;
	const bool pack = object.usItem < MAXITEMS && KindOf(object.usItem) == CoopItemKind::Pack;
	for (StackedObjectData& one : object.objectStack)
	{
		if (depth < CoopSession::MaximumCoopItemDepth)
			for (OBJECTTYPE& attachment : one.attachments) Release(attachment, depth + 1);
		if (!pack || one.data.lbe.bLBE != -1) continue;
		const int number = one.data.lbe.uniqueID;
		const auto node = std::find_if(LBEArray.begin(), LBEArray.end(),
			[&](const LBENODE& candidate) { return candidate.uniqueID == number; });
		if (node == LBEArray.end()) continue;
		if (depth < CoopSession::MaximumCoopItemDepth)
			for (OBJECTTYPE& inside : node->inv) Release(inside, depth + 1);
		LBEArray.erase(node);
	}
	object.initialize();
}
}

CoopItem CaptureCoopItem(const OBJECTTYPE& object) { return Capture(object, 0); }

bool BuildCoopItem(const CoopItem& record, OBJECTTYPE& object, SoldierID owner)
{
	Release(object, 0);
	if (Build(record, object, owner, 0)) return true;
	object.initialize();
	return false;
}

void ReleaseCoopItem(OBJECTTYPE& object) noexcept { Release(object, 0); }
