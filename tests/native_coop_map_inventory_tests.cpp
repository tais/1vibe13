// The sector inventory and the mercs' own on the co-op server's map
// (Ja2/DedicatedCoopMapInventory.h) with real mercs and stock's real item lists: what each
// player is shown, that nothing is lost or doubled whatever they do, that two of them never
// get the same item, and that a refused order leaves everything as it was. No installed game.
#include "DedicatedCoopMapInventory.h"

#include "Animation Data.h"
#include "Assignments.h"
#include "CampaignClockAdapter.h"
#include "CoopItemRecords.h"
#include "Campaign Types.h"
#include "GameContext.h"
#include "Game Clock.h"
#include "GameInitOptionsScreen.h"
#include "GameSettings.h"
#include "Handle Items.h"
#include "Interface Items.h"
#include "Isometric Utils.h"
#include "Item Types.h"
#include "Items.h"
#include "LaptopSave.h"
#include "Map Information.h"
#include "Map Screen Interface.h"
#include "Map Screen Interface Map.h"
#include "Map Screen Interface Map Inventory.h"
#include "MemMan.h"
#include "Overhead.h"
#include "PATHAI.H"
#include "Points.h"
#include "SectorInventoryHost.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "SoldierRepository.h"
#include "TacticalActor.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"
#include "TacticalInterruptHost.h"
#include "TacticalWorldAdapter.h"
#include "TacticalWorldItemHost.h"
#include "Weapons.h"
#include "World Items.h"
#include "World Tile Map.h"
#include "connect.h"
#include "renderworld.h"
#include "strategicmap.h"
#include "tiledef.h"
#include "worlddef.h"

#include <Multiplayer/CoopMapInventory.h>
#include <vfs/Core/vfs.h>
#include <vfs/Core/Location/vfs_directory_tree.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <system_error>
#include <vector>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{ std::fprintf(stderr, "ShutdownWithErrorBox: %s\n", message ? message : ""); std::exit(1); }
extern WorldItems gAllWorldItems;
extern CHAR16 TacticalStr[][80];
extern CHAR16 ItemNames[MAXITEMS][80];
extern CHAR16 ShortItemNames[MAXITEMS][80];
extern STR16 pMessageStrings[];
extern STR16 gzLateLocalizedString[];
extern STR16 pMapInventoryErrorString[];
void RefreshItemPools(std::vector<WORLDITEM>& items, INT32 count);

namespace Words = DedicatedCoopPoolWords;

using namespace CoopSession;
namespace
{
int failures = 0;
void Check(int line, bool passed, const char* what)
{
	if (passed) return;
	++failures;
	std::printf("FAIL %d: %s\n", line, what);
}
#define CHECK(...) Check(__LINE__, __VA_ARGS__)
using Outcome = CoopBookOutcome;

constexpr CoopPoolSector Drassen{9, 1, 0};
constexpr UINT16 Crate = CLIP38_6 + 1; // made an ammo crate below

// A finance book of its own, for what is sold.
struct Files
{
	std::filesystem::path root = std::filesystem::temp_directory_path() /
		("ja2-map-inventory-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
	Files()
	{
		std::filesystem::create_directories(root / "TEMP");
		auto* profile = new vfs::CVirtualProfile(L"_MAP_INVENTORY_TEST", vfs::Path(root.c_str()), true);
		getVFS()->getProfileStack()->pushProfile(profile);
		auto* tree = new vfs::CDirectoryTree(vfs::Path(""), vfs::Path(root.c_str()));
		CHECK(tree->init(), "a folder of its own");
		profile->addLocation(tree);
		CHECK(getVFS()->addLocation(tree, profile), "mounted");
	}
	~Files()
	{
		vfs::CVirtualFileSystem::shutdownVFS();
		std::error_code ignored;
		std::filesystem::remove_all(root, ignored);
	}
};

template<std::size_t N> void SetText(CHAR16 (&name)[N], const CHAR16* text)
{
	std::size_t i = 0;
	for (; text[i] && i + 1 < N; ++i) name[i] = text[i];
	name[i] = 0;
}

void MakeObject(OBJECTTYPE& object, UINT16 item, UINT8 quantity, INT16 condition)
{
	object.initialize();
	object.usItem = item;
	object.ubNumberOfObjects = quantity;
	object.objectStack.resize(quantity);
	for (StackedObjectData& stack : object.objectStack) stack.data.objectStatus = condition;
}

void MakeItemTable()
{
	gMAXITEMS_READ = DEFAULT_BPACK + 1;
	const auto item = [](UINT16 number, UINT32 kind, UINT8 perPocket, const CHAR16* name) {
		Item[number].usItemClass = kind;
		Item[number].ubPerPocket = perPocket;
		SetText(Item[number].szItemName, name);
		SetText(ItemNames[number], name);
		SetText(ShortItemNames[number], name);
	};
	item(SW38, IC_GUN, 1, L"Revolver");
	item(CLIP38_6, IC_AMMO, 8, L"Speed loader");
	item(Crate, IC_AMMO, 0, L"Crate");
	item(FIRSTAIDKIT, IC_MEDKIT, 4, L"First aid kit");
	item(COMBAT_KNIFE, IC_BLADE, 2, L"Knife");
	item(SILENCER, IC_MISC, 4, L"Silencer");
	item(DEFAULT_BPACK, IC_LBEGEAR, 0, L"Backpack");
	item(MONEY, IC_MONEY, 1, L"Money");
	item(CHALICE, IC_MISC, 0, L"Chalice");
	item(CANTEEN, IC_MISC, 0, L"Canteen"); // too large for a small pocket
	Item[CANTEEN].usItemFlag2 |= ITEM_canteen;
	Item[CANTEEN].usPortionSize = 10;
	Item[SW38].ubClassIndex = SW38;
	Item[SW38].usPrice = 300;
	Item[FIRSTAIDKIT].usPrice = 100;
	Weapon[SW38].ubCalibre = 1;
	Weapon[SW38].ubMagSize = 6;
	Item[CLIP38_6].ubClassIndex = 1;
	Item[Crate].ubClassIndex = 2;
	Magazine[1].ubCalibre = Magazine[2].ubCalibre = 1;
	Magazine[1].ubMagSize = 6;
	Magazine[2].ubMagSize = 200;
	Magazine[2].ubMagType = AMMO_CRATE;
}

TacticalActor& Merc(unsigned slot, const CHAR16* name, INT16 x)
{
	TacticalActor& actor = *GetJa2SoldierRepository().resolve(slot);
	actor.identity().id() = SoldierID{static_cast<UINT16>(slot)};
	actor.identity().incarnation() = 101 + slot;
	actor.identity().profile() = static_cast<UINT8>(21 + slot);
	actor.identity().bodyType() = REGMALE;
	actor.roster().active() = TRUE;
	actor.roster().team() = OUR_TEAM;
	actor.roster().inSector() = FALSE;
	actor.deployment().setSector(x, 1, 0);
	actor.vitals().health() = 60;
	actor.vitals().maximumHealth() = 80;
	actor.vitals().breath() = actor.vitals().maximumBreath() = 100;
	actor.statistics().strength() = 80;
	actor.assignment().current() = FIRST_SQUAD;
	SetText(gMercProfiles[21 + slot].zNickname, name);
	SetText(actor.identity().name(), name);
	CHECK(AdoptJa2TacticalEntity(actor), "a merc of the campaign");
	return actor;
}

WORLDITEM Lying(UINT16 item, UINT8 quantity, INT16 condition, INT32 grid = 1000)
{
	WORLDITEM lying;
	MakeObject(lying.object, item, quantity, condition);
	lying.fExists = TRUE;
	lying.bVisible = VISIBLE;
	lying.sGridNo = grid;
	lying.usFlags = WORLD_ITEM_REACHABLE;
	return lying;
}

// Every single thing there is, wherever it is: by kind, how many and how much of them.
using Totals = std::map<UINT16, std::pair<unsigned, long>>;
void Count(Totals& totals, OBJECTTYPE& object)
{
	if (!object.exists()) return;
	auto& [number, state] = totals[object.usItem];
	number += object.ubNumberOfObjects;
	for (int i = 0; i < object.ubNumberOfObjects; ++i)
	{
		state += object[i]->data.objectStatus;
		for (OBJECTTYPE& attached : object[i]->attachments) Count(totals, attached);
		if (LBENODE* const pack = object.IsActiveLBE(i) ? object.GetLBEPointer(i) : nullptr)
			for (OBJECTTYPE& pocket : pack->inv) Count(totals, pocket);
	}
}
Totals Everything()
{
	Totals totals;
	if (IsJa2TacticalWorldLoaded())
	{
		for (UINT32 i = 0; i < guiNumWorldItems; ++i) if (gWorldItems[i].fExists) Count(totals, gWorldItems[i].object);
	}
	else
		for (std::size_t row = 0; row < gAllWorldItems.Items.size(); ++row)
			for (int i = 0; i < static_cast<int>(gAllWorldItems.NumItems[row]); ++i)
				if (gAllWorldItems.Items[row][i].fExists) Count(totals, gAllWorldItems.Items[row][i].object);
	for (unsigned slot = 0; slot < 4; ++slot)
		if (TacticalActor* const merc = GetJa2SoldierRepository().resolve(slot))
			for (std::size_t i = 0; i < merc->inventory().size(); ++i) Count(totals, merc->inventory()[i]);
	return totals;
}

struct Player
{
	CoopBookView view;
	CoopBookPublisher book;
	CoopSectorPool head;
	std::vector<CoopPoolItem> items;
	bool open = false;

	// The chapter as this player has it now.
	void look()
	{
		WriteDedicatedCoopMapInventory(view, book);
		TransportPeer line;
		line.value = ++lines;
		std::map<std::uint8_t, std::vector<std::uint8_t>> pages;
		std::size_t before = 0;
		do
		{
			before = pages.size();
			book.flush(line, 7, [&](const std::uint8_t* bytes, std::size_t size) {
				CoopBookPage page;
				CHECK(DecodeCoopBookPage(bytes, size, page) && page.chapter == CoopBookChapter::MapInventory, "a page of this chapter");
				if (!page.bytes.empty()) pages[page.number] = page.bytes;
				return true;
			});
		} while (pages.size() != before);
		items.clear();
		open = pages.count(CoopPoolHeadPage) != 0;
		if (!open) { CHECK(pages.empty(), "nothing is sent of a sector nobody looks into"); return; }
		CHECK(ReadCoopSectorPool(pages[CoopPoolHeadPage], head), "the first page can be read");
		for (unsigned page = FirstCoopPoolItemPage; pages.count(static_cast<std::uint8_t>(page)); ++page)
		{
			std::vector<CoopPoolItem> places;
			CHECK(ReadCoopPoolItems(pages[static_cast<std::uint8_t>(page)], places), "the items can be read");
			items.insert(items.end(), places.begin(), places.end());
		}
		CHECK(items.size() == head.places, "as many places as were announced");
	}
	const CoopPoolItem* find(UINT16 item)
	{
		look();
		for (const CoopPoolItem& place : items) if (place.handle && place.item.item == item) return &place;
		return nullptr;
	}
	std::uint32_t handle(UINT16 item) { const CoopPoolItem* const found = find(item); return found ? found->handle : 0; }
	unsigned number(UINT16 item)
	{
		look();
		unsigned count = 0;
		for (const CoopPoolItem& place : items) if (place.item.item == item) count += static_cast<unsigned>(place.item.count());
		return count;
	}
	static std::uint64_t lines;
};
std::uint64_t Player::lines = 0;

CoopBookOrder Wire(std::uint16_t kind, const CoopBookWriter& bytes)
{
	CoopBookOrder order;
	order.kind = kind;
	order.sessionEpoch = 7;
	order.number = 1;
	order.bytes = bytes.bytes();
	return order;
}
void Open(Player& player, const CoopPoolSector& sector)
{
	CHECK(OpenDedicatedCoopSectorPool(player.view, Wire(CoopMapInventoryOrder::Open, WriteCoopPoolOpenOrder({sector}))).outcome == Outcome::Applied,
		"a player looks into a sector");
	player.look();
}
CoopBookAnswer Move(Player& player, TacticalEntityId selected, CoopItemPlace from, UINT16 item, CoopItemPlace to, UINT16 onto = 0,
	std::uint8_t count = 0, bool merge = false)
{
	CoopItemMoveOrder order;
	order.sector = player.open ? player.head.sector : CoopPoolSector{};
	order.merc = selected;
	order.from = from;
	order.item = item;
	order.to = to;
	order.onto = onto;
	order.count = count;
	order.merge = merge;
	return MoveDedicatedCoopMapItem(player.view, Wire(CoopMapInventoryOrder::Move, WriteCoopItemMoveOrder(order)));
}
CoopItemScopeOrder Scope(Player& player, TacticalEntityId merc, CoopItemPlace from, UINT16 item, CoopItemScope scope)
{
	CoopItemScopeOrder order;
	order.sector = player.head.sector;
	order.merc = merc;
	order.from = from;
	order.item = item;
	order.scope = scope;
	return order;
}
CoopBookAnswer Tidy(Player& player, TacticalEntityId merc, CoopPoolTool tool, std::uint32_t filter = 0xFFFFFFFFu)
{
	CoopPoolToolOrder order;
	order.sector = player.head.sector;
	order.merc = merc;
	order.tool = tool;
	order.filter = filter;
	return TidyDedicatedCoopSectorPool(player.view, Wire(CoopMapInventoryOrder::Tidy, WriteCoopPoolToolOrder(order)));
}
CoopBookAnswer All(Player& player, TacticalEntityId merc, CoopAllItems what)
{
	CoopAllItemsOrder order;
	order.sector = player.head.sector;
	order.merc = merc;
	order.what = what;
	return MoveAllDedicatedCoopMapItems(player.view, Wire(CoopMapInventoryOrder::All, WriteCoopAllItemsOrder(order)));
}
std::wstring Line(const CHAR16* words, const CHAR16* first, const CHAR16* second = L"")
{
	CHAR16 text[256] = {};
	(void)sgp_swprintf(text, std::size(text), words, first, second);
	return text;
}
void Strip(TacticalActor& merc)
{
	for (std::size_t slot = 0; slot < merc.inventory().size(); ++slot) ReleaseCoopItem(merc.inventory()[slot]);
}
void Fill(std::vector<WORLDITEM> items)
{
	if (IsJa2TacticalWorldLoaded()) { RefreshItemPools(items, static_cast<INT32>(items.size())); return; }
	UpdateWorldItems(Drassen.x, Drassen.y, Drassen.z, static_cast<UINT32>(items.size()), items);
}

// What a player sees and does, the same for a sector that is loaded and one that is not.
void Exercise(Player& one, Player& two, TacticalActor& fox, TacticalActor& wolf, TacticalActor& raven)
{
	const TacticalEntityId foxId = GetJa2TacticalEntityId(fox), wolfId = GetJa2TacticalEntityId(wolf), ravenId = GetJa2TacticalEntityId(raven);
	const auto hand = [](TacticalEntityId merc) { return CoopItemPlace::InSlot(merc, HANDPOS); };
	for (TacticalActor* const merc : {&fox, &wolf, &raven}) Strip(*merc);
	const INT32 grid = fox.position().gridNo();
	std::vector<WORLDITEM> lying{Lying(SW38, 1, 77, grid), Lying(FIRSTAIDKIT, 3, 90, grid), Lying(COMBAT_KNIFE, 1, 60, grid), Lying(SW38, 1, 55, grid),
		Lying(SILENCER, 1, 80, grid), Lying(FIRSTAIDKIT, 2, 40, grid)};
	lying[2].usFlags &= ~WORLD_ITEM_REACHABLE;
	lying[4].bVisible = HIDDEN_ITEM;
	Fill(lying);
	Open(one, Drassen);
	Open(two, Drassen);
	const Totals all = Everything();
	CHECK(one.head.places == 5 && !one.head.more && !one.head.battle, "five of the six can be seen");
	CHECK(std::all_of(one.items.begin(), one.items.end(), [&](const CoopPoolItem& place) { return place.gridNo == static_cast<std::uint32_t>(grid); }),
		"each with the tile it lies on");
	CHECK(!one.find(SILENCER) && one.number(SW38) == 2 && one.number(FIRSTAIDKIT) == 5 && one.find(COMBAT_KNIFE), "the hidden one is not told");
	CHECK(!(one.find(COMBAT_KNIFE)->flags & WORLD_ITEM_REACHABLE) && (one.find(SW38)->flags & WORLD_ITEM_REACHABLE), "nor how to get to the other");
	two.look();
	CHECK(two.items.size() == one.items.size() && two.items[0].handle == one.items[0].handle, "both players speak of the same things");

	// Both want the revolver.
	const std::uint32_t revolver = one.items[0].handle;
	const std::uint32_t kits = one.handle(FIRSTAIDKIT);
	CHECK(one.items[0].item.item == SW38 && Move(one, foxId, CoopItemPlace::InSector(revolver), SW38, hand(foxId)).outcome == Outcome::Applied,
		"the first one gets it");
	const CoopBookAnswer late = Move(two, wolfId, CoopItemPlace::InSector(revolver), SW38, hand(wolfId));
	CHECK(late.outcome == Outcome::Stale && late.text == Line(TacticalStr[Words::TacticalPickedUp], L"Fox", L"Revolver"),
		"the other one hears who was faster");
	CHECK(fox.inventory()[HANDPOS].usItem == SW38 && fox.inventory()[HANDPOS][0]->data.objectStatus == 77 && !wolf.inventory()[HANDPOS].exists() &&
		Everything() == all, "one of them has it, and nothing was lost or doubled");
	two.look();
	CHECK(two.handle(FIRSTAIDKIT) == kits && two.items.size() == 5 && !two.items[0].handle, "what stays keeps its place and its handle");

	// Stock's swap: the revolver comes back to where the kits were taken from.
	CoopBookAnswer answer = Move(one, foxId, CoopItemPlace::InSector(kits), FIRSTAIDKIT, hand(foxId), SW38, 1);
	CoopMapHeldItem held;
	CHECK(answer.outcome == Outcome::Applied && ReadCoopMapHeldItem(answer.detail, foxId, {}, held) && held.place.kind == CoopItemPlaceKind::Sector &&
		held.place.handle != revolver, "the revolver lies in the sector, as a new thing, for the cursor to take");
	one.look();
	bool there = false;
	for (const CoopPoolItem& place : one.items) there = there || (place.handle == held.place.handle && place.item.item == SW38 && place.item.units[0].status == 77);
	CHECK(there && one.number(FIRSTAIDKIT) == 4 && one.handle(FIRSTAIDKIT) == kits && Everything() == all, "and the rest of the kits is the same pile");
	answer = Move(one, foxId, hand(foxId), FIRSTAIDKIT, CoopItemPlace::InSector(kits), FIRSTAIDKIT);
	CHECK(answer.outcome == Outcome::Applied && !answer.detail && one.number(FIRSTAIDKIT) == 5 && !fox.inventory()[HANDPOS].exists() &&
		Everything() == all, "put back on their pile");
	CHECK(Move(one, foxId, CoopItemPlace::InSector(held.place.handle), SW38, CoopItemPlace::OnMerc(foxId)).outcome == Outcome::Applied &&
		fox.inventory()[HANDPOS].usItem == SW38 && Everything() == all, "wherever stock finds room, a gun goes into the hand");

	// Who may not.
	answer = Move(one, ravenId, CoopItemPlace::InSector(kits), FIRSTAIDKIT, hand(ravenId));
	CHECK(answer.outcome == Outcome::Refused && answer.text == Line(pMapInventoryErrorString[2], L"Raven"), "a merc somewhere else takes nothing");
	answer = Move(one, wolfId, CoopItemPlace::InSector(kits), FIRSTAIDKIT, hand(wolfId));
	CHECK(answer.outcome == Outcome::Refused && answer.text == pMapInventoryErrorString[1], "nor one who is the other player's");
	answer = Move(one, foxId, CoopItemPlace::InSector(one.handle(COMBAT_KNIFE)), COMBAT_KNIFE, CoopItemPlace::OnMerc(foxId));
	CHECK(answer.outcome == Outcome::Refused && answer.text == gzLateLocalizedString[38], "and nobody gets where there is no way");
	CHECK(Move(one, foxId, CoopItemPlace::InSector(kits), SW38, hand(foxId)).outcome == Outcome::Stale && Everything() == all, "nothing else than was seen");

	// From merc to merc.
	CHECK(Move(one, foxId, hand(foxId), SW38, hand(wolfId)).outcome == Outcome::Applied && wolf.inventory()[HANDPOS].usItem == SW38 &&
		!fox.inventory()[HANDPOS].exists(), "a gift to a team mate");
	answer = Move(one, foxId, hand(wolfId), SW38, hand(foxId));
	CHECK(answer.outcome == Outcome::Refused && wolf.inventory()[HANDPOS].usItem == SW38, "who alone gives it away again");
	CHECK(Move(one, foxId, CoopItemPlace::InSector(kits), FIRSTAIDKIT, hand(wolfId), SW38).outcome == Outcome::Refused && Everything() == all,
		"and whose hands are not emptied for a gift");
	CHECK(Move(two, wolfId, hand(wolfId), SW38, hand(ravenId)).outcome == Outcome::Refused && Everything() == all, "nobody throws across the country");

	// Down, up, and a handful that does not fit.
	CHECK(Move(two, wolfId, hand(wolfId), SW38, CoopItemPlace::InSector()).outcome == Outcome::Applied && two.number(SW38) == 2 &&
		!wolf.inventory()[HANDPOS].exists() && Everything() == all, "laid down");
	answer = Move(two, wolfId, CoopItemPlace::InSector(kits), FIRSTAIDKIT, CoopItemPlace::InSlot(wolfId, SMALLPOCK1POS));
	CHECK(answer.outcome == Outcome::Applied && ReadCoopMapHeldItem(answer.detail, wolfId, {}, held) && held.place == CoopItemPlace::InSector(kits) &&
		held.count == 1 && wolf.inventory()[SMALLPOCK1POS].ubNumberOfObjects == 2 && Everything() == all,
		"two of three in a small pocket, one still on the cursor and on its pile");
	CHECK(Move(two, wolfId, CoopItemPlace::InSlot(wolfId, SMALLPOCK1POS), FIRSTAIDKIT, CoopItemPlace::InSector(), 0, 0, true).outcome == Outcome::Applied &&
		two.number(FIRSTAIDKIT) == 5 && Everything() == all, "and all of them away on the first pile of their kind");

	// All at once.
	CHECK(All(two, wolfId, CoopAllItems::DropAll).outcome == Outcome::Applied && Everything() == all, "nothing to drop is no harm");
	CHECK(Move(two, wolfId, CoopItemPlace::InSector(two.handle(SW38)), SW38, hand(wolfId)).outcome == Outcome::Applied &&
		Move(two, wolfId, CoopItemPlace::InSector(two.handle(FIRSTAIDKIT)), FIRSTAIDKIT, CoopItemPlace::InSlot(wolfId, SMALLPOCK1POS), 0, 1).outcome == Outcome::Applied,
		"dressed again");
	CHECK(All(two, wolfId, CoopAllItems::DropPockets).outcome == Outcome::Applied && wolf.inventory()[HANDPOS].exists() && two.number(FIRSTAIDKIT) == 5 &&
		Everything() == all, "the pockets, not the hands");
	CHECK(All(two, wolfId, CoopAllItems::DropAll).outcome == Outcome::Applied && !wolf.inventory()[HANDPOS].exists() && Everything() == all, "and those too");
}

// Out of stock's stack popup: the very one that was clicked.
void TestStack(Player& one, TacticalActor& fox)
{
	const TacticalEntityId id = GetJa2TacticalEntityId(fox);
	Strip(fox);
	WORLDITEM kits = Lying(FIRSTAIDKIT, 3, 10);
	kits.object[1]->data.objectStatus = 50;
	kits.object[2]->data.objectStatus = 90;
	Fill({kits});
	Open(one, Drassen);
	const Totals all = Everything();
	const auto states = [](const CoopItem& item) {
		std::vector<int> state;
		for (const CoopItemUnit& unit : item.units) state.push_back(unit.status);
		return state;
	};
	CoopItemPlace from = CoopItemPlace::InSector(one.handle(FIRSTAIDKIT));
	const CoopItemPlace pocket = CoopItemPlace::InSlot(id, SMALLPOCK1POS);
	from.object = 2;
	CHECK(Move(one, id, from, FIRSTAIDKIT, pocket, 0, 1).outcome == Outcome::Applied && fox.inventory()[SMALLPOCK1POS].exists() &&
		fox.inventory()[SMALLPOCK1POS][0]->data.objectStatus == 90 && Everything() == all, "the third of a pile");
	CHECK(states(one.find(FIRSTAIDKIT)->item) == std::vector<int>{10, 50}, "and the others stay");
	from.object = 1;
	CHECK(Move(one, id, from, FIRSTAIDKIT, pocket, FIRSTAIDKIT, 1).outcome == Outcome::Applied && fox.inventory()[SMALLPOCK1POS].ubNumberOfObjects == 2 &&
		states(one.find(FIRSTAIDKIT)->item) == std::vector<int>{10} && Everything() == all, "then the second");
	CoopItemPlace back = pocket;
	std::uint8_t worse = 0;
	while (worse < 2 && fox.inventory()[SMALLPOCK1POS][worse]->data.objectStatus != 50) ++worse;
	back.object = worse;
	CHECK(worse < 2 && Move(one, id, back, FIRSTAIDKIT, CoopItemPlace::InSector(one.handle(FIRSTAIDKIT)), FIRSTAIDKIT, 1).outcome == Outcome::Applied &&
		fox.inventory()[SMALLPOCK1POS].ubNumberOfObjects == 1 && fox.inventory()[SMALLPOCK1POS][0]->data.objectStatus == 90 &&
		one.number(FIRSTAIDKIT) == 2 && Everything() == all, "and one of a pocket back");
	back.object = 7;
	CHECK(Move(one, id, back, FIRSTAIDKIT, CoopItemPlace::InSector(), 0, 1).outcome == Outcome::Stale && Everything() == all, "but not one that is not there");
}

// Stock's menu over an empty pocket: the best of a pile, and magazines out of a box.
void TestMenu(Player& one, Player& two, TacticalActor& fox)
{
	const TacticalEntityId id = GetJa2TacticalEntityId(fox);
	Strip(fox);
	LoadBearingEquipment.assign(1, LBETYPE());
	LoadBearingEquipment[0].lbePocketIndex.assign(12, 1);
	LBEPocketType.assign(2, POCKETTYPE());
	LBEPocketType[1].ItemCapacityPerSize.assign(2, 2);
	const INT32 grid = IsJa2TacticalWorldLoaded() ? fox.position().gridNo() : 1000;
	WORLDITEM kits = Lying(FIRSTAIDKIT, 4, 10, grid);
	kits.object[1]->data.objectStatus = 90;
	kits.object[2]->data.objectStatus = 50;
	kits.object[3]->data.objectStatus = 70;
	WORLDITEM knives = Lying(COMBAT_KNIFE, 2, 40, grid);
	knives.object[1]->data.objectStatus = 60;
	WORLDITEM away = Lying(SILENCER, 1, 80, grid);
	away.usFlags = 0;
	Fill({kits, knives, away, Lying(Crate, 1, 20, grid), Lying(SW38, 1, 77, grid)});
	Open(one, Drassen);
	Open(two, Drassen);
	const Totals all = Everything();
	const auto best = [&](Player& player, UINT16 item, UINT8 slot) {
		CoopItemMoveOrder order;
		order.sector = Drassen;
		order.merc = id;
		order.from = CoopItemPlace::InSector(player.handle(item));
		order.item = item;
		order.to = CoopItemPlace::InSlot(id, slot);
		order.best = true;
		return MoveDedicatedCoopMapItem(player.view, Wire(CoopMapInventoryOrder::Move, WriteCoopItemMoveOrder(order))).outcome;
	};
	CHECK(best(two, FIRSTAIDKIT, SMALLPOCK1POS) == Outcome::Refused && Everything() == all, "not for the other player's merc");
	CHECK(best(one, SILENCER, SMALLPOCK1POS) == Outcome::Refused && !fox.inventory()[SMALLPOCK1POS].exists() && Everything() == all, "nor what nobody can reach");
	CHECK(best(one, FIRSTAIDKIT, SMALLPOCK1POS) == Outcome::Applied && fox.inventory()[SMALLPOCK1POS].ubNumberOfObjects == 2 &&
		fox.inventory()[SMALLPOCK1POS][0]->data.objectStatus >= 70 && fox.inventory()[SMALLPOCK1POS][1]->data.objectStatus >= 70 &&
		Everything() == all, "the two best, for so many go in there");
	const CoopPoolItem* const rest = one.find(FIRSTAIDKIT);
	CHECK(rest && rest->item.count() == 2 && rest->item.units[0].status == 10 && rest->item.units[1].status == 50, "and the others stay");
	CHECK(best(one, COMBAT_KNIFE, SMALLPOCK1POS) == Outcome::Stale && Everything() == all, "nothing goes onto something else");
	CHECK(best(one, COMBAT_KNIFE, HANDPOS) == Outcome::Applied && fox.inventory()[HANDPOS].ubNumberOfObjects == 1 &&
		fox.inventory()[HANDPOS][0]->data.objectStatus == 60 && one.number(COMBAT_KNIFE) == 1 && Everything() == all, "one, and the better, into a hand");

	CoopMagazinesOrder order;
	order.sector = Drassen;
	order.merc = id;
	order.handle = one.handle(Crate);
	order.box = Crate;
	order.magazine = CLIP38_6;
	order.slot = SMALLPOCK2POS;
	const auto fill = [&](Player& player) {
		return FillDedicatedCoopMagazines(player.view, Wire(CoopMapInventoryOrder::Magazines, WriteCoopMagazinesOrder(order)));
	};
	CHECK(fill(one).outcome == Outcome::Stale && Everything() == all, "no magazines for a gun nobody has");
	CHECK(best(one, SW38, SECONDHANDPOS) == Outcome::Applied, "the gun");
	CHECK(fill(two).outcome == Outcome::Refused, "not for the other player's merc");
	order.magazine = Crate;
	CHECK(fill(one).outcome == Outcome::Invalid, "a crate is no magazine");
	order.magazine = CLIP38_6;
	order.box = CLIP38_6;
	CHECK(fill(one).outcome == Outcome::Invalid && Everything() == all, "nor a magazine a crate");
	order.box = Crate;
	const auto rounds = [&] {
		long left = 0;
		const Totals now = Everything();
		for (const auto& [item, state] : now) if (item == CLIP38_6 || item == Crate) left += state.second;
		return left;
	};
	CHECK(rounds() == 20 && fill(one).outcome == Outcome::Applied && fox.inventory()[SMALLPOCK2POS].usItem == CLIP38_6 &&
		fox.inventory()[SMALLPOCK2POS].ubNumberOfObjects == 2 && fox.inventory()[SMALLPOCK2POS][0]->data.ubShotsLeft == 6 && rounds() == 20,
		"two full ones, and no round is lost");
	CHECK(one.find(Crate) && one.find(Crate)->item.units[0].status == 8 && one.find(Crate)->handle == order.handle, "the rest stays in the same crate");
	CHECK(fill(one).outcome == Outcome::Stale && rounds() == 20, "once for one pocket");
	order.slot = SMALLPOCK3POS;
	CHECK(fill(one).outcome == Outcome::Applied && fox.inventory()[SMALLPOCK3POS].ubNumberOfObjects == 2 && !one.find(Crate) && rounds() == 20,
		"a full one and the rest, and the empty crate is gone");
	order.slot = SMALLPOCK4POS;
	const CoopBookAnswer late = fill(one);
	CHECK(late.outcome == Outcome::Stale && !fox.inventory()[SMALLPOCK4POS].exists() && rounds() == 20, "nothing comes out of it any more");
	order.slot = static_cast<std::uint8_t>(NUM_INV_SLOTS);
	CHECK(fill(one).outcome == Outcome::Invalid, "no pocket there is");
	Strip(fox);
	LoadBearingEquipment.clear();
	LBEPocketType.clear();
}

// A car is nobody's merc: whoever stands beside it opens its trunk.
void TestTrunk(Player& one, Player& two, TacticalActor& fox, TacticalActor& wolf, TacticalActor& car)
{
	const TacticalEntityId id = GetJa2TacticalEntityId(fox), trunk = GetJa2TacticalEntityId(car);
	const BOOLEAN before = gGameExternalOptions.fVehicleInventory;
	gGameExternalOptions.fVehicleInventory = TRUE;
	Strip(fox);
	Strip(wolf);
	Strip(car);
	Fill({Lying(FIRSTAIDKIT, 3, 90), Lying(COMBAT_KNIFE, 1, 60)});
	Open(one, Drassen);
	Open(two, Drassen);
	const Totals all = Everything();
	CHECK(Move(one, trunk, CoopItemPlace::InSector(one.handle(FIRSTAIDKIT)), FIRSTAIDKIT, CoopItemPlace::OnMerc(trunk)).outcome == Outcome::Applied &&
		one.number(FIRSTAIDKIT) == 0 && Everything() == all, "into the trunk");
	std::uint8_t slot = 0;
	while (slot < NUM_INV_SLOTS && !car.inventory()[slot].exists()) ++slot;
	CHECK(slot < NUM_INV_SLOTS && vehicleInv[slot] && oldInv[slot] && car.inventory()[slot].usItem == FIRSTAIDKIT, "in a place that stock shows");
	if (slot >= NUM_INV_SLOTS) return;
	const CoopItemPlace there = CoopItemPlace::InSlot(trunk, slot);
	CHECK(Move(one, id, there, FIRSTAIDKIT, CoopItemPlace::InSlot(id, SMALLPOCK1POS), 0, 1).outcome == Outcome::Applied &&
		fox.inventory()[SMALLPOCK1POS].usItem == FIRSTAIDKIT && Everything() == all, "and out of it, to a merc beside it");
	CHECK(Move(two, trunk, there, FIRSTAIDKIT, CoopItemPlace::InSector(), 0, 1).outcome == Outcome::Applied && two.number(FIRSTAIDKIT) == 1 &&
		Everything() == all, "by the other player as well");
	CHECK(Move(two, trunk, CoopItemPlace::InSlot(id, SMALLPOCK1POS), FIRSTAIDKIT, there, FIRSTAIDKIT).outcome == Outcome::Refused && Everything() == all,
		"but nobody fills it from somebody else's pockets");
	CHECK(All(one, trunk, CoopAllItems::DropPockets).outcome == Outcome::Applied && one.number(FIRSTAIDKIT) == 2 && Everything() == all, "emptied beside it");
	car.deployment().setSector(10, 1, 0);
	CHECK(Move(one, trunk, CoopItemPlace::InSector(one.handle(COMBAT_KNIFE)), COMBAT_KNIFE, CoopItemPlace::OnMerc(trunk)).outcome == Outcome::Refused,
		"a car somewhere else takes nothing");
	car.deployment().setSector(9, 1, 0);
	gGameExternalOptions.fVehicleInventory = FALSE;
	CHECK(Move(one, id, CoopItemPlace::InSector(one.handle(COMBAT_KNIFE)), COMBAT_KNIFE, CoopItemPlace::InSlot(trunk, slot)).outcome == Outcome::Refused &&
		Everything() == all, "and without the setting for it there is no trunk");
	gGameExternalOptions.fVehicleInventory = before;
}

void TestTools(Player& one, TacticalActor& fox)
{
	const TacticalEntityId id = GetJa2TacticalEntityId(fox);
	Strip(fox);
	std::vector<WORLDITEM> lying{Lying(FIRSTAIDKIT, 1, 100), Lying(SW38, 1, 77), Lying(FIRSTAIDKIT, 2, 100), Lying(CLIP38_6, 2, 6), Lying(DEFAULT_BPACK, 1, 100)};
	lying[1].object[0]->data.gun.ubGunShotsLeft = 5;
	lying[1].object[0]->data.gun.usGunAmmoItem = CLIP38_6;
	lying[1].object[0]->attachments.resize(1);
	MakeObject(lying[1].object[0]->attachments.front(), SILENCER, 1, 60);
	LBENODE pockets;
	pockets.uniqueID = 41;
	pockets.lbeClass = 4;
	pockets.lbeIndex = 0;
	pockets.ubID = fox.identity().id();
	pockets.ZipperFlag = FALSE;
	pockets.uiNodeChecksum = 0;
	pockets.inv.resize(12);
	MakeObject(pockets.inv[3], COMBAT_KNIFE, 1, 50);
	LBEArray.push_back(pockets);
	lying[4].object[0]->data.lbe.bLBE = -1;
	lying[4].object[0]->data.lbe.uniqueID = 41;
	Fill(lying);
	Open(one, Drassen);
	const Totals all = Everything();
	CHECK(all.at(COMBAT_KNIFE).first == 1 && one.head.places == 5, "a pack with a knife in it");

	CHECK(Tidy(one, id, CoopPoolTool::StackAndMerge, IC_GUN).outcome == Outcome::Applied && one.head.places == 5 && one.number(FIRSTAIDKIT) == 3 && one.items.size() == 5,
		"what the player's filter hides is left alone");
	CHECK(Tidy(one, id, CoopPoolTool::StackAndMerge).outcome == Outcome::Applied && Everything().at(FIRSTAIDKIT) == all.at(FIRSTAIDKIT), "sorted");
	one.look();
	unsigned piles = 0;
	for (const CoopPoolItem& place : one.items) piles += place.item.item == FIRSTAIDKIT;
	CHECK(piles == 1 && one.number(FIRSTAIDKIT) == 3, "into one pile");
	CHECK(one.handle(SW38) != 0, "the gun is still there");
	CHECK(Tidy(one, id, CoopPoolTool::EmptyPacks).outcome == Outcome::Applied && one.number(COMBAT_KNIFE) == 1 && Everything().at(COMBAT_KNIFE).first == 1,
		"the pack is empty, the knife lies beside it");
	CHECK(Tidy(one, id, CoopPoolTool::SeparateAttachments).outcome == Outcome::Applied && one.number(SILENCER) == 1 && Everything().at(SILENCER) == all.at(SILENCER),
		"the silencer is off");
	CHECK(Tidy(one, id, CoopPoolTool::EjectAmmo).outcome == Outcome::Applied && one.number(CLIP38_6) == 3, "the revolver is empty");
	CHECK(one.find(SW38)->item.units[0].rounds == 0, "and shows it");
	const auto rounds = [&] {
		unsigned count = 0;
		one.look();
		for (const CoopPoolItem& place : one.items)
			if (place.item.item == CLIP38_6 || place.item.item == Crate) for (const CoopItemUnit& unit : place.item.units) count += static_cast<unsigned>(unit.status);
		return count;
	};
	CHECK(rounds() == 17, "seventeen rounds");
	CHECK(Tidy(one, id, CoopPoolTool::AmmoToCrates).outcome == Outcome::Applied && one.number(Crate) == 1 && !one.find(CLIP38_6) && rounds() == 17,
		"all of them in one crate");
	CHECK(gSectorInventoryHost == nullptr && pInventoryPoolList.empty() && bSelectedInfoChar == -1, "nothing of the map screen stays behind");
}

void TestTrashAndSale(Player& one, Player& two, TacticalActor& fox)
{
	const TacticalEntityId id = GetJa2TacticalEntityId(fox);
	Strip(fox);
	Fill({Lying(SW38, 1, 50), Lying(FIRSTAIDKIT, 3, 100), Lying(FIRSTAIDKIT, 1, 100), Lying(COMBAT_KNIFE, 1, 100), Lying(SILENCER, 2, 100)});
	Open(one, Drassen);
	const auto trash = [&](Player& player, CoopItemPlace from, UINT16 item, CoopItemScope scope) {
		return DiscardDedicatedCoopMapItem(player.view, Wire(CoopMapInventoryOrder::Discard, WriteCoopItemScopeOrder(Scope(player, {}, from, item, scope))));
	};
	const auto sell = [&](TacticalEntityId merc, CoopItemPlace from, UINT16 item, CoopItemScope scope, std::uint32_t filter = 0xFFFFFFFFu) {
		CoopItemScopeOrder order = Scope(one, merc, from, item, scope);
		order.filter = filter;
		return SellDedicatedCoopMapItem(one.view, Wire(CoopMapInventoryOrder::Sell, WriteCoopItemScopeOrder(order)));
	};
	CHECK(trash(one, CoopItemPlace::InSector(one.handle(SILENCER)), SILENCER, CoopItemScope::Some).outcome == Outcome::Applied && one.number(SILENCER) == 1,
		"one of two into the trash, with nobody there");
	CHECK(trash(one, CoopItemPlace::InSector(one.handle(SILENCER)), SILENCER, CoopItemScope::Stack).outcome == Outcome::Applied && !one.find(SILENCER), "and the pile");
	gGameExternalOptions.fSellAll = FALSE;
	one.look();
	CHECK(!one.head.priceDivisor && sell(id, CoopItemPlace::InSector(one.handle(SW38)), SW38, CoopItemScope::Stack).outcome == Outcome::Refused && one.find(SW38),
		"no sale where the campaign has none");
	gGameExternalOptions.fSellAll = TRUE;
	gGameExternalOptions.iPriceModifier = 10;
	one.look();
	const INT32 before = LaptopSaveInfo.iCurrentBalance;
	CHECK(one.head.priceDivisor == 10 && sell(id, CoopItemPlace::InSector(one.handle(SW38)), SW38, CoopItemScope::Stack).outcome == Outcome::Applied &&
		!one.find(SW38) && LaptopSaveInfo.iCurrentBalance == before + 15, "half a revolver for a tenth of its price");
	CHECK(sell(id, CoopItemPlace::InSector(one.handle(FIRSTAIDKIT)), FIRSTAIDKIT, CoopItemScope::Kind).outcome == Outcome::Applied && !one.find(FIRSTAIDKIT) &&
		LaptopSaveInfo.iCurrentBalance == before + 15 + 40, "all four kits, from both piles");
	CHECK(sell({}, CoopItemPlace::InSector(one.handle(COMBAT_KNIFE)), COMBAT_KNIFE, CoopItemScope::Stack).outcome == Outcome::Refused && one.find(COMBAT_KNIFE),
		"a sale needs somebody there");
	CHECK(sell(id, CoopItemPlace::InSector(), 0, CoopItemScope::Everything, IC_GUN).outcome == Outcome::Applied && one.find(COMBAT_KNIFE), "guns only: there is none");
	const std::uint32_t knife = one.handle(COMBAT_KNIFE);
	Open(two, {10, 1, 0});
	CoopItemScopeOrder elsewhere = Scope(two, {}, CoopItemPlace::InSector(knife), COMBAT_KNIFE, CoopItemScope::Stack);
	elsewhere.sector = Drassen;
	CHECK(DiscardDedicatedCoopMapItem(two.view, Wire(CoopMapInventoryOrder::Discard, WriteCoopItemScopeOrder(elsewhere))).outcome == Outcome::Stale &&
		one.find(COMBAT_KNIFE), "only what the player looks at");
	MakeObject(fox.inventory()[HANDPOS], SILENCER, 1, 100);
	CHECK(trash(one, CoopItemPlace::InSlot(id, HANDPOS), SILENCER, CoopItemScope::Stack).outcome == Outcome::Applied && !fox.inventory()[HANDPOS].exists(),
		"the trash can takes what a merc held");
	CHECK(trash(one, CoopItemPlace::InSector(), 0, CoopItemScope::Everything).outcome == Outcome::Applied && !one.find(COMBAT_KNIFE) &&
		FindWorldItemSector(Drassen.x, Drassen.y, Drassen.z) == -1, "and everything at once");
}

void TestMarks(Player& one)
{
	Fill({Lying(SW38, 1, 50)});
	Open(one, Drassen);
	const auto mark = [&](bool movers) {
		CoopPoolMarkOrder order;
		order.sector = Drassen;
		order.handle = one.handle(SW38);
		order.item = SW38;
		order.movers = movers;
		return MarkDedicatedCoopPoolItem(one.view, Wire(CoopMapInventoryOrder::Mark, WriteCoopPoolMarkOrder(order))).outcome;
	};
	gGameExternalOptions.fMilitiaUseSectorInventory = FALSE;
	CHECK(mark(false) == Outcome::Refused && mark(true) == Outcome::Applied && one.find(SW38)->flags & WORLD_ITEM_MOVE_ASSIGNMENT_IGNORE, "movers leave it");
	const std::uint32_t handle = one.handle(SW38);
	CHECK(mark(true) == Outcome::Applied && !(one.find(SW38)->flags & WORLD_ITEM_MOVE_ASSIGNMENT_IGNORE) && one.handle(SW38) == handle, "or take it again");
	gGameExternalOptions.fMilitiaUseSectorInventory = gGameExternalOptions.fMilitiaUseSectorClassSpecificTaboos = TRUE;
	unsigned round = 0;
	for (const UINT16 flags : {static_cast<UINT16>(WORLD_ITEM_TABOO_FOR_MILITIA_EQ_GREEN),
		static_cast<UINT16>(WORLD_ITEM_TABOO_FOR_MILITIA_EQ_GREEN | WORLD_ITEM_TABOO_FOR_MILITIA_EQ_BLUE),
		static_cast<UINT16>(WORLD_ITEM_TABOO_FOR_MILITIA_EQ_ALL), UINT16{0}})
	{
		CHECK(mark(false) == Outcome::Applied && (one.find(SW38)->flags & WORLD_ITEM_TABOO_FOR_MILITIA_EQ_ALL) == flags, "stock's round of the militia");
		++round;
	}
	CHECK(round == 4, "green, blue, elite, nobody");
	gGameExternalOptions.fMilitiaUseSectorInventory = FALSE;
}

// Two on the road have no ground to put anything on.
void TestRoad(Player& one, TacticalActor& fox, TacticalActor& raven)
{
	const TacticalEntityId id = GetJa2TacticalEntityId(fox), other = GetJa2TacticalEntityId(raven);
	Fill({});
	Open(one, {});
	Strip(fox);
	Strip(raven);
	MakeObject(fox.inventory()[HANDPOS], SW38, 1, 70);
	MakeObject(raven.inventory()[HANDPOS], COMBAT_KNIFE, 1, 80);
	for (std::size_t slot = BODYPOSFINAL; slot < raven.inventory().size(); ++slot)
		if (oldInv[slot]) MakeObject(raven.inventory()[slot], CLIP38_6, 8, 6);
	MakeObject(raven.inventory()[SECONDHANDPOS], SILENCER, 1, 90);
	raven.deployment().setSector(9, 1, 0);
	CHECK(!one.open, "no sector is open");
	fox.deployment().betweenSectors() = raven.deployment().betweenSectors() = TRUE;
	const Totals all = Everything();
	const CoopBookAnswer answer = Move(one, id, CoopItemPlace::InSlot(id, HANDPOS), SW38, CoopItemPlace::InSlot(other, HANDPOS), COMBAT_KNIFE);
	CHECK(answer.outcome == Outcome::Refused && answer.text == Line(pMessageStrings[Words::MessageNoRoom], L"Knife", L"Raven"),
		"the knife would have nowhere to go");
	CHECK(fox.inventory()[HANDPOS].usItem == SW38 && raven.inventory()[HANDPOS].usItem == COMBAT_KNIFE && Everything() == all, "so all is as it was");
	raven.inventory()[SMALLPOCK3POS].initialize();
	const Totals less = Everything();
	const CoopBookAnswer second = Move(one, id, CoopItemPlace::InSlot(id, HANDPOS), SW38, CoopItemPlace::InSlot(other, HANDPOS), COMBAT_KNIFE);
	CoopMapHeldItem held;
	CHECK(second.outcome == Outcome::Applied && ReadCoopMapHeldItem(second.detail, other, id, held) && held.place == CoopItemPlace::InSlot(other, SMALLPOCK3POS) &&
		raven.inventory()[HANDPOS].usItem == SW38 && raven.inventory()[SMALLPOCK3POS].usItem == COMBAT_KNIFE && Everything() == less,
		"with a pocket free it goes there, and the cursor knows");
	raven.assignment().current() = SECOND_SQUAD;
	CHECK(Move(one, other, CoopItemPlace::InSlot(other, HANDPOS), SW38, CoopItemPlace::InSlot(id, HANDPOS)).outcome == Outcome::Refused &&
		Everything() == less, "another squad on the road is too far");
	fox.deployment().betweenSectors() = raven.deployment().betweenSectors() = FALSE;
	raven.assignment().current() = FIRST_SQUAD;
}

// A drink on the road, with the canteen in a pocket it does not belong in and no other
// one free: what the merc has had cannot be taken back, so the order holds.
void TestCanteen(Player& one, TacticalActor& fox)
{
	const TacticalEntityId id = GetJa2TacticalEntityId(fox);
	Fill({});
	Open(one, {});
	Strip(fox);
	for (std::size_t slot = 0; slot < fox.inventory().size(); ++slot)
		if (oldInv[slot] && slot >= BODYPOSFINAL) MakeObject(fox.inventory()[slot], CLIP38_6, 8, 6);
	MakeObject(fox.inventory()[HANDPOS], SW38, 1, 70);
	MakeObject(fox.inventory()[SECONDHANDPOS], SILENCER, 1, 90);
	MakeObject(fox.inventory()[SMALLPOCK3POS], CANTEEN, 1, 50);
	fox.deployment().betweenSectors() = TRUE;
	const UINT8 profile = fox.identity().profile();
	fox.identity().profile() = NO_PROFILE;
	fox.vitals().breath() = 40;
	fox.vitals().breathReduction() = 6000;
	CoopItemUseOrder use;
	use.merc = id;
	use.from = CoopItemPlace::InSlot(id, SMALLPOCK3POS);
	use.item = CANTEEN;
	const CoopBookAnswer answer = ApplyDedicatedCoopMapItem(one.view, Wire(CoopMapInventoryOrder::Apply, WriteCoopItemUseOrder(use)));
	CoopMapHeldItem held;
	CHECK(answer.outcome == Outcome::Applied && ReadCoopMapHeldItem(answer.detail, id, {}, held) && held.place == use.from && held.count == 1,
		"a drink, and the canteen is still on the cursor");
	CHECK(fox.inventory()[SMALLPOCK3POS].usItem == CANTEEN && fox.inventory()[SMALLPOCK3POS][0]->data.objectStatus == 40 && fox.vitals().breath() > 40,
		"with less in it, and the merc has it");
	fox.identity().profile() = profile;
	fox.vitals().breath() = 100;
	fox.vitals().breathReduction() = 0;
	fox.deployment().betweenSectors() = FALSE;
	Strip(fox);
}

// What an order does not touch stays the very same thing in the loaded sector: somebody
// may be on the way to it, or have shut the box it lies in.
void TestSameThings(Player& one, Player& two, TacticalActor& fox)
{
	const TacticalEntityId id = GetJa2TacticalEntityId(fox);
	const INT32 grid = fox.position().gridNo();
	Strip(fox);
	WORLDITEM hidden = Lying(SILENCER, 1, 80, grid + 2);
	hidden.bVisible = HIDDEN_ITEM;
	WORLDITEM pack = Lying(DEFAULT_BPACK, 1, 100, grid + 1);
	pack.soldierID = fox.identity().id();
	Fill({Lying(SW38, 1, 77, grid + 1), Lying(FIRSTAIDKIT, 3, 90, grid + 2), hidden, Lying(COMBAT_KNIFE, 1, 60, grid + 3), pack});
	Open(one, Drassen);
	Open(two, Drassen);
	const Totals all = Everything();
	const auto where = [](UINT16 item) {
		for (UINT32 i = 0; i < guiNumWorldItems; ++i)
			if (gWorldItems[i].fExists && gWorldItems[i].object.usItem == item) return GetJa2TacticalWorldItemDirectory().identity(i);
		return TacticalWorldItemId{};
	};
	const TacticalWorldItemId revolver = where(SW38), kits = where(FIRSTAIDKIT), silencer = where(SILENCER), knife = where(COMBAT_KNIFE);
	const std::uint32_t kitHandle = one.handle(FIRSTAIDKIT), knifeHandle = one.handle(COMBAT_KNIFE);
	CHECK(kits.valid() && silencer.valid() && knife.valid(), "things of the sector");
	CHECK(Move(one, id, CoopItemPlace::InSector(one.handle(SW38)), SW38, CoopItemPlace::InSlot(id, HANDPOS)).outcome == Outcome::Applied &&
		!ResolveJa2TacticalWorldItem(revolver) && where(FIRSTAIDKIT) == kits && where(SILENCER) == silencer && where(COMBAT_KNIFE) == knife,
		"a revolver is taken, and nothing else in the sector was touched");
	CHECK(Move(one, id, CoopItemPlace::InSector(kitHandle), FIRSTAIDKIT, CoopItemPlace::InSlot(id, SMALLPOCK1POS), 0, 1).outcome == Outcome::Applied &&
		where(FIRSTAIDKIT) == kits && ResolveJa2TacticalWorldItem(kits)->object.ubNumberOfObjects == 2 && one.handle(FIRSTAIDKIT) == kitHandle,
		"one of a pile: the pile is still that one");
	// The knife lies in a box that somebody shuts.
	gWorldItems[knife.slot].bVisible = -2;
	CHECK(Move(one, id, CoopItemPlace::InSlot(id, HANDPOS), SW38, CoopItemPlace::InSector()).outcome == Outcome::Applied && where(COMBAT_KNIFE) == knife &&
		gWorldItems[knife.slot].bVisible == -2 && !one.find(COMBAT_KNIFE) && one.find(SW38) && one.find(SW38)->gridNo == static_cast<std::uint32_t>(grid),
		"what nobody sees stays as it is; the revolver lies at the merc's feet");
	gWorldItems[knife.slot].bVisible = VISIBLE;
	CHECK(Tidy(one, id, CoopPoolTool::StackAndMerge, IC_MEDKIT).outcome == Outcome::Applied && where(COMBAT_KNIFE) == knife && where(SILENCER) == silencer &&
		one.number(FIRSTAIDKIT) == 2, "stock's tools leave alone what is not theirs");
	CHECK(Move(two, {}, CoopItemPlace::InSector(knifeHandle), COMBAT_KNIFE, CoopItemPlace::OnMerc({})).outcome != Outcome::Applied && Everything() == all,
		"an order for nobody takes nothing");
	// Fox took the backpack off: it is still theirs when somebody puts it elsewhere.
	CHECK(Move(one, id, CoopItemPlace::InSector(one.handle(DEFAULT_BPACK)), DEFAULT_BPACK, CoopItemPlace::InSector()).outcome == Outcome::Applied,
		"the backpack to another place");
	const TacticalWorldItemId moved = where(DEFAULT_BPACK);
	CHECK(moved.valid() && gWorldItems[moved.slot].sGridNo == grid && gWorldItems[moved.slot].soldierID == fox.identity().id() && Everything() == all,
		"and whose it is, is not forgotten");
	Strip(fox);
}

// Things are put down where they stay.
void TestGround(Player& one, TacticalActor& fox, TacticalActor& wolf)
{
	const TacticalEntityId id = GetJa2TacticalEntityId(fox);
	const INT32 grid = fox.position().gridNo(), dry = grid + 5;
	Strip(fox);
	Fill({Lying(SW38, 1, 77, grid + 3)});
	Open(one, Drassen);
	const UINT8 ground = gpWorldLevelData[grid].ubTerrainID;
	gpWorldLevelData[grid].ubTerrainID = DEEP_WATER;
	Item[COMBAT_KNIFE].usItemFlag |= ITEM_sinks;
	wolf.position().gridNo() = dry;
	MakeObject(fox.inventory()[HANDPOS], COMBAT_KNIFE, 1, 60);
	const Totals all = Everything();
	const auto drop = [&] { return Move(one, id, CoopItemPlace::InSlot(id, HANDPOS), COMBAT_KNIFE, CoopItemPlace::InSector()).outcome; };
	CHECK(drop() == Outcome::Applied && Everything() == all && one.find(COMBAT_KNIFE) && one.find(COMBAT_KNIFE)->gridNo == static_cast<std::uint32_t>(dry),
		"not into the water: beside somebody who stands on dry ground");
	MakeObject(fox.inventory()[HANDPOS], COMBAT_KNIFE, 1, 50);
	const Totals more = Everything();
	wolf.roster().inSector() = FALSE;
	CHECK(drop() == Outcome::Refused && fox.inventory()[HANDPOS].usItem == COMBAT_KNIFE && Everything() == more, "nowhere: then the merc keeps it");
	gMapInformation.sCenterGridNo = grid + 7;
	CHECK(drop() == Outcome::Applied && Everything() == more, "else where one gets into the map");
	gMapInformation.sCenterGridNo = 0;
	wolf.roster().inSector() = TRUE;
	wolf.position().gridNo() = grid;
	gpWorldLevelData[grid].ubTerrainID = ground;
	Item[COMBAT_KNIFE].usItemFlag &= ~ITEM_sinks;
	Strip(fox);
}

// A fight leaves things nobody has looked for a way to yet. Stock does it when its map
// opens the sector, and so does the server; else nobody could take them.
void TestWays(Player& one, TacticalActor& fox)
{
	const TacticalEntityId id = GetJa2TacticalEntityId(fox);
	const INT32 grid = fox.position().gridNo(), beyond = grid + 40;
	Strip(fox);
	const std::size_t costs = static_cast<std::size_t>(WORLD_MAX) * MAXDIR * 2;
	gubWorldMovementCosts = static_cast<UINT8 (*)[MAXDIR][2]>(MemAlloc(costs));
	CHECK(gubWorldMovementCosts != nullptr && InitPathAI(), "stock's search");
	if (!gubWorldMovementCosts) return;
	std::memset(gubWorldMovementCosts, TRAVELCOST_OBSTACLE, costs);
	for (INT32 row = -8; row <= 8; ++row)
		for (INT32 column = -8; column <= 8; ++column)
			std::memset(gubWorldMovementCosts[grid + row * WORLD_COLS + column], TRAVELCOST_FLAT, MAXDIR * 2);
	// Stock's search starts only on a tile inside the picture's edges, which a loaded map sets.
	InitRenderParams(0);
	const MAPCREATE_STRUCT before = gMapInformation;
	gMapInformation.sCenterGridNo = grid;
	gMapInformation.sNorthGridNo = gMapInformation.sEastGridNo = gMapInformation.sSouthGridNo = gMapInformation.sWestGridNo = gMapInformation.sIsolatedGridNo = -1;
	std::vector<WORLDITEM> left{Lying(SW38, 1, 77, grid + 4), Lying(FIRSTAIDKIT, 3, 90, beyond), Lying(CHALICE, 1, 100, grid + 1)};
	for (WORLDITEM& item : left) item.usFlags = 0;
	Fill(left);
	Open(one, Drassen);
	const auto reachable = [&](UINT16 item) { const CoopPoolItem* const found = one.find(item); return found && (found->flags & WORLD_ITEM_REACHABLE) != 0; };
	CHECK(reachable(SW38) && one.find(FIRSTAIDKIT) && !reachable(FIRSTAIDKIT) && one.find(CHALICE) && !reachable(CHALICE), "the way to each, or none");
	CHECK(Move(one, id, CoopItemPlace::InSector(one.handle(SW38)), SW38, CoopItemPlace::InSlot(id, HANDPOS)).outcome == Outcome::Applied &&
		fox.inventory()[HANDPOS].usItem == SW38, "and what a fight has left can be taken");
	// Once for each thing: the search goes over the whole map.
	gpWorldLevelData[grid].uiFlags &= ~MAPELEMENT_REACHABLE;
	one.look();
	CHECK(!(gpWorldLevelData[grid].uiFlags & MAPELEMENT_REACHABLE), "nothing new, nothing to look for");
	OBJECTTYPE knife;
	MakeObject(knife, COMBAT_KNIFE, 1, 60);
	SetJa2TacticalCombatMode(true);
	CHECK(AddItemToPool(grid + 6, &knife, VISIBLE, 0, 0, 0) != nullptr && !reachable(COMBAT_KNIFE), "not in the middle of a fight");
	SetJa2TacticalCombatMode(false);
	CHECK(reachable(COMBAT_KNIFE) && (gpWorldLevelData[grid].uiFlags & MAPELEMENT_REACHABLE), "but after it, with the inventory open all the while");
	gMapInformation = before;
	ShutDownPathAI();
	MemFree(gubWorldMovementCosts);
	gubWorldMovementCosts = nullptr;
	Strip(fox);
}

void TestHandsAndGun(Player& one, TacticalActor& fox)
{
	const TacticalEntityId id = GetJa2TacticalEntityId(fox);
	Strip(fox);
	Fill({Lying(COMBAT_KNIFE, 1, 60)});
	Open(one, Drassen);
	MakeObject(fox.inventory()[HANDPOS], SW38, 1, 70);
	fox.inventory()[HANDPOS][0]->data.gun.ubGunShotsLeft = 4;
	fox.inventory()[HANDPOS][0]->data.gun.usGunAmmoItem = CLIP38_6;
	const auto hands = [&](CoopHandsKey key) {
		CoopHandsOrder order;
		order.merc = id;
		order.key = key;
		return UseDedicatedCoopHandsKey(one.view, Wire(CoopMapInventoryOrder::Hands, WriteCoopHandsOrder(order))).outcome;
	};
	CHECK(hands(CoopHandsKey::SwapHands) == Outcome::Applied && !fox.inventory()[HANDPOS].exists() && fox.inventory()[SECONDHANDPOS].usItem == SW38, "H");
	CHECK(hands(CoopHandsKey::SwapHands) == Outcome::Applied && fox.inventory()[HANDPOS].usItem == SW38, "and back");
	CHECK(hands(CoopHandsKey::Sling) == Outcome::Refused, "no sling with stock's old inventory");
	CoopItemUseOrder use;
	use.merc = id;
	use.from = CoopItemPlace::InSlot(id, HANDPOS);
	use.item = SW38;
	const CoopBookAnswer answer = UnloadDedicatedCoopMapItem(one.view, Wire(CoopMapInventoryOrder::Unload, WriteCoopItemUseOrder(use)));
	CoopMapHeldItem held;
	CHECK(answer.outcome == Outcome::Applied && ReadCoopMapHeldItem(answer.detail, id, {}, held) && held.place.kind == CoopItemPlaceKind::Slot &&
		fox.inventory()[held.place.slot].usItem == CLIP38_6 && fox.inventory()[held.place.slot][0]->data.ubShotsLeft == 4 &&
		!fox.inventory()[HANDPOS][0]->data.gun.ubGunShotsLeft, "the rounds are out, in a pocket, for the cursor");
	CHECK(UnloadDedicatedCoopMapItem(one.view, Wire(CoopMapInventoryOrder::Unload, WriteCoopItemUseOrder(use))).outcome == Outcome::Refused, "once");
	CoopBookOrder broken = Wire(CoopMapInventoryOrder::Unload, WriteCoopItemUseOrder(use));
	broken.bytes.pop_back();
	CHECK(UnloadDedicatedCoopMapItem(one.view, broken).outcome == Outcome::Invalid, "no order that is not one");
	one.view.strategic = false;
	CHECK(hands(CoopHandsKey::SwapHands) == Outcome::NotNow, "nor one while a sector loads");
	one.view.strategic = true;
}

// Stock's gear templates: the player's own computer has the file, the server the things.
void TestGear(Player& one, Player& two, TacticalActor& fox)
{
	const TacticalEntityId id = GetJa2TacticalEntityId(fox);
	Strip(fox);
	MakeObject(fox.inventory()[HANDPOS], COMBAT_KNIFE, 1, 60);
	WORLDITEM loaders = Lying(CLIP38_6, 3, 6);
	Fill({Lying(SW38, 1, 90), loaders, Lying(FIRSTAIDKIT, 3, 90), Lying(SILENCER, 1, 80)});
	Open(one, Drassen);
	Open(two, Drassen);
	Weapon[SW38].sReloadSound = 5;
	const auto rounds = [&]() {
		unsigned count = 0;
		one.look();
		for (const CoopPoolItem& place : one.items)
			if (place.item.item == CLIP38_6) count += static_cast<unsigned>(place.item.count()) * 6;
		for (std::size_t slot = 0; slot < fox.inventory().size(); ++slot)
			if (fox.inventory()[slot].usItem == SW38) count += fox.inventory()[slot][0]->data.gun.ubGunShotsLeft;
		return count;
	};
	const auto things = []() {
		Totals totals = Everything();
		totals.erase(CLIP38_6);
		return totals;
	};
	const Totals all = things();
	CHECK(rounds() == 18, "three loaders");
	CoopGearOrder order;
	order.sector = Drassen;
	order.merc = id;
	// A line nobody can follow does no harm: no such slot, no such item, and one that is not there.
	order.pieces = {{HANDPOS, SW38, CLIP38_6, {}}, {BIGPOCK1POS, FIRSTAIDKIT, 0, {}}, {200, SW38, 0, {}}, {SMALLPOCK2POS, 60000, 60000, {60000}},
		{SMALLPOCK3POS, DEFAULT_BPACK, 0, {}}};
	const auto equip = [&](Player& player) {
		return EquipDedicatedCoopMapMerc(player.view, Wire(CoopMapInventoryOrder::Gear, WriteCoopGearOrder(order)));
	};
	CHECK(equip(two).outcome == Outcome::Refused && fox.inventory()[HANDPOS].usItem == COMBAT_KNIFE && things() == all, "nobody dresses another player's merc");
	const std::uint32_t silencer = one.handle(SILENCER);
	const CoopBookAnswer answer = equip(one);
	CHECK(answer.outcome == Outcome::Applied && answer.detail == 5, "the merc is equipped, with the sound of it");
	CHECK(fox.inventory()[HANDPOS].usItem == SW38 && fox.inventory()[HANDPOS][0]->data.gun.ubGunShotsLeft == 6 &&
		fox.inventory()[HANDPOS][0]->data.gun.usGunAmmoItem == CLIP38_6, "the revolver, loaded");
	CHECK(fox.inventory()[BIGPOCK1POS].usItem == FIRSTAIDKIT && fox.inventory()[BIGPOCK1POS].ubNumberOfObjects == 3, "and a pocket full of bandages");
	CHECK(one.number(COMBAT_KNIFE) == 1 && one.number(SW38) == 0 && one.number(FIRSTAIDKIT) == 0 && rounds() == 18, "what was in the hand lies there now");
	CHECK(things() == all && !gItemPointer.exists(), "and nothing is lost");
	CHECK(silencer && one.handle(SILENCER) == silencer, "what stays there keeps its number");
	const Totals dressed = Everything();
	order.pieces = {{HANDPOS, DEFAULT_BPACK, 0, {}}};
	CHECK(equip(one).outcome == Outcome::Applied && fox.inventory()[HANDPOS].usItem == SW38 && Everything() == dressed, "what the sector does not have changes nothing");
	order.sector = {10, 1, 0};
	CHECK(equip(one).outcome == Outcome::Stale && Everything() == dressed, "and only out of the sector the player looks into");
	Weapon[SW38].sReloadSound = 0;
	Strip(fox);
}

// Stock's item box, open on something in the sector.
void TestBox(Player& one, Player& two, TacticalActor& fox)
{
	const TacticalEntityId id = GetJa2TacticalEntityId(fox);
	Strip(fox);
	WORLDITEM gun = Lying(SW38, 1, 70);
	gun.object[0]->data.gun.ubGunShotsLeft = 4;
	gun.object[0]->data.gun.usGunAmmoItem = CLIP38_6;
	WORLDITEM loaders = Lying(CLIP38_6, 1, 100);
	loaders.object[0]->data.ubShotsLeft = 6;
	WORLDITEM purse = Lying(MONEY, 1, 100);
	purse.object[0]->data.money.uiMoneyAmount = 5000;
	Fill({gun, loaders, purse});
	Open(one, Drassen);
	Open(two, Drassen);
	MakeObject(fox.inventory()[HANDPOS], COMBAT_KNIFE, 1, 60);

	CoopItemBoxMapOrder box;
	box.sector = Drassen;
	box.merc = id;
	box.from = CoopItemPlace::InSector(one.handle(SW38));
	box.change.act = ItemBoxAct::Ammunition;
	box.change.item = SW38;
	box.change.there = 4;
	const auto send = [&](Player& player) {
		CoopItemBoxMapOrder order = box;
		NameCoopBoxSlots(order.from, order.held, order.heldItem != 0, order.change);
		return ChangeDedicatedCoopMapItem(player.view, Wire(CoopMapInventoryOrder::Box, WriteCoopItemBoxMapOrder(order)));
	};
	CHECK(send(two).outcome == Outcome::Refused, "a team mate has nothing to say to this merc");
	const std::uint32_t before = one.handle(SW38);
	CoopBookAnswer answer = send(one);
	CoopMapHeldItem held;
	CHECK(answer.outcome == Outcome::Applied && ReadCoopMapHeldItem(answer.detail, id, {}, held) && held.place.kind == CoopItemPlaceKind::Slot &&
		held.place.slot != HANDPOS && fox.inventory()[held.place.slot].usItem == CLIP38_6 &&
		fox.inventory()[held.place.slot][0]->data.ubShotsLeft == 4, "the rounds of a gun on the ground come onto the cursor");
	CHECK(fox.inventory()[HANDPOS].usItem == COMBAT_KNIFE && one.handle(SW38) == before && one.find(SW38)->item.units.front().rounds == 0,
		"the gun is where it was, and so is what the merc had in hand");
	CHECK(send(one).outcome == Outcome::Stale, "they are out once");

	// A full speed loader from beside it.
	box.change.there = 0;
	box.held = CoopItemPlace::InSector(one.handle(CLIP38_6));
	box.heldItem = CLIP38_6;
	answer = send(one);
	CHECK(answer.outcome == Outcome::Applied && one.find(SW38) && one.find(SW38)->item.units.front().rounds == 6 && one.number(CLIP38_6) == 0 &&
		!answer.detail, "and that goes in; nothing is left on the cursor");
	CHECK(fox.inventory()[HANDPOS].usItem == COMBAT_KNIFE && !fox.inventory()[SECONDHANDPOS].exists() && !fox.inventory()[HEAD1POS].exists(),
		"the merc's own things stay out of it");
	CHECK(send(one).outcome == Outcome::Stale, "the loader is gone");

	CoopMoneyOrder money;
	money.sector = Drassen;
	money.merc = id;
	money.from = CoopItemPlace::InSector(one.handle(MONEY));
	money.amount = 1500;
	const auto take = [&] { return SplitDedicatedCoopMapMoney(one.view, Wire(CoopMapInventoryOrder::Money, WriteCoopMoneyOrder(money))); };
	answer = take();
	one.look();
	std::vector<std::uint32_t> purses;
	for (const CoopPoolItem& place : one.items) if (place.item.item == MONEY) purses.push_back(place.item.units.front().amount);
	std::sort(purses.begin(), purses.end());
	CHECK(answer.outcome == Outcome::Applied && ReadCoopMapHeldItem(answer.detail, id, {}, held) && held.place.kind == CoopItemPlaceKind::Sector &&
		purses == std::vector<std::uint32_t>{1500, 3500}, "some of the money is on the cursor, none is lost");
	money.amount = 3500;
	CHECK(take().outcome == Outcome::Stale, "all of it is an ordinary click");
	Strip(fox);
}

void TestManyPages(Player& one, Player& two, TacticalActor& fox)
{
	Strip(fox);
	std::vector<WORLDITEM> lying;
	for (unsigned i = 0; i < 300; ++i) lying.push_back(Lying(i % 3 ? SW38 : COMBAT_KNIFE, 1, static_cast<INT16>(1 + i % 100)));
	Fill(lying);
	Open(one, Drassen);
	Open(two, Drassen);
	CHECK(one.head.places == 300 && one.items.size() == 300 && !one.head.more, "a large sector on nineteen pages");
	std::map<std::uint32_t, unsigned> handles;
	for (const CoopPoolItem& place : one.items) ++handles[place.handle];
	CHECK(handles.size() == 300 && !handles.count(0), "every item with a handle of its own");
	WriteDedicatedCoopMapInventory(two.view, two.book);
	std::vector<std::uint64_t> before;
	for (unsigned page = 0; page <= 19; ++page) before.push_back(two.book.revision(CoopBookChapter::MapInventory, static_cast<std::uint8_t>(page)));
	const CoopPoolItem taken = one.items[160];
	const TacticalEntityId id = GetJa2TacticalEntityId(fox);
	CHECK(Move(one, id, CoopItemPlace::InSector(taken.handle), taken.item.item, CoopItemPlace::InSlot(id, HANDPOS)).outcome == Outcome::Applied, "one is taken");
	WriteDedicatedCoopMapInventory(two.view, two.book);
	unsigned changed = 0;
	for (unsigned page = 1; page <= 19; ++page)
		changed += before[page] != two.book.revision(CoopBookChapter::MapInventory, static_cast<std::uint8_t>(page));
	CHECK(changed == 1, "and the other player is sent one page, not nineteen");
	Open(two, {});
	CHECK(!two.open, "a closed sector is gone from the book");
}
}

int main()
{
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	GameContext& game = GetGameContext();
	const bool running = game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning();
	CHECK(running, "the runtime starts");
	if (!running) return 1;
	{
		Files files;
		auto& repository = GetJa2SoldierRepository();
		repository.initializeSlots();
		ResetJa2TacticalActorRosters();
		ResetJa2TacticalInterruptForNewWorld();
		gbPlayerNum = OUR_TEAM;
		is_networked = is_client = is_server = false;
		gGameOptions.ubInventorySystem = INVENTORY_OLD;
		gGameOptions.ubAttachmentSystem = ATTACHMENT_OLD;
		gGameExternalOptions.iStrengthToLiftHalfKilo = 1.0f;
		// Stock divides by it.
		APBPConstants[AP_MAXIMUM] = APBPConstants[BP_RATIO_RED_PTS_TO_NORMAL] = 100;
		gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0};
		gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{3};
		gTacticalStatus.fDidGameJustStart = FALSE;
		InitInventoryOld();
		// A merc's morale counts how far the campaign is: that needs a site that matters, and land to walk on.
		gGameOptions.ubDifficultyLevel = DIF_LEVEL_EASY;
		zDiffSetting[DIF_LEVEL_EASY].iNumKillsPerProgressPoint = 10;
		NUMBER_OF_SAMS = 1;
		gpSamSectorX[0] = 2;
		gpSamSectorY[0] = 4;
		for (const auto sector : {SECTOR(2, 4), SECTOR(9, 1), SECTOR(10, 1)})
			SectorInfo[sector].ubTraversability[THROUGH_STRATEGIC_MOVE] = ROAD;
		InitializeJa2CampaignClock(86400 + 8 * 3600);
		LaptopSaveInfo.iCurrentBalance = 1000;
		bSelectedInfoChar = -1;
		MakeItemTable();
		TacticalActor& fox = Merc(0, L"Fox", 9);
		TacticalActor& wolf = Merc(1, L"Wolf", 9);
		TacticalActor& raven = Merc(2, L"Raven", 10);
		auto one = std::make_unique<Player>(), two = std::make_unique<Player>();
		one->view.player[0] = 1;
		two->view.player[0] = 2;
		for (Player* const player : {one.get(), two.get()})
		{
			player->view.strategic = true;
			player->view.owners = {{GetJa2TacticalEntityId(fox), one->view.player}, {GetJa2TacticalEntityId(wolf), two->view.player},
				{GetJa2TacticalEntityId(raven), one->view.player}};
			player->look();
			CHECK(!player->open, "no sector, no pages");
		}

		// On the map no sector is loaded: stock keeps the items in its list.
		Exercise(*one, *two, fox, wolf, raven);
		const Totals kept = Everything();
		TestStack(*one, fox);
		TestMenu(*one, *two, fox);
		TestTools(*one, fox);
		TestTrashAndSale(*one, *two, fox);
		TestMarks(*one);
		TestRoad(*one, fox, raven);
		raven.deployment().setSector(10, 1, 0);
		TestCanteen(*one, fox);
		TestHandsAndGun(*one, fox);
		TestBox(*one, *two, fox);
		TestManyPages(*one, *two, fox);
		TacticalActor& car = Merc(3, L"Car", 9);
		car.status().set(SOLDIER_VEHICLE);
		TestTrunk(*one, *two, fox, wolf, car);
		TestGear(*one, *two, fox);
		Fill({});

		// The same things and the same deeds in a loaded one.
		CHECK(AllocateWorldTileMap(static_cast<std::uint32_t>(WORLD_MAX)), "a sector");
		SetJa2TacticalWorldSector(Drassen.x, Drassen.y, Drassen.z);
		NotifyJa2TacticalWorldLoaded(41);
		SetJa2TacticalCombatMode(false);
		const INT32 middle = (WORLD_ROWS / 2) * WORLD_COLS + WORLD_COLS / 2;
		for (TacticalActor* const merc : {&fox, &wolf})
		{
			merc->position().gridNo() = middle;
			merc->roster().inSector() = TRUE;
		}
		for (Player* const player : {one.get(), two.get()})
		{
			player->view.strategic = false;
			player->view.tactical = true;
			player->view.securedSector = 1;
		}
		one->view.mercs = {GetJa2TacticalEntityId(fox), GetJa2TacticalEntityId(raven)};
		two->view.mercs = {GetJa2TacticalEntityId(wolf)};
		Exercise(*one, *two, fox, wolf, raven);
		CHECK(Everything() == kept, "a loaded sector and one that is not count the same");
		ITEM_POOL* pool = nullptr;
		CHECK(GetItemPool(middle, &pool, 0) && pool, "and what was put down lies on its tile");
		car.roster().inSector() = TRUE;
		car.position().gridNo() = middle;
		TestTrunk(*one, *two, fox, wolf, car);
		TestGear(*one, *two, fox);
		TestMenu(*one, *two, fox);
		TestSameThings(*one, *two, fox);
		TestGround(*one, fox, wolf);
		TestWays(*one, fox);
		Fill({Lying(COMBAT_KNIFE, 1, 60, middle)});
		one->view.securedSector = 0;
		CHECK(Move(*one, GetJa2TacticalEntityId(fox), CoopItemPlace::InSector(one->handle(COMBAT_KNIFE)), COMBAT_KNIFE,
			CoopItemPlace::OnMerc(GetJa2TacticalEntityId(fox))).outcome == Outcome::NotNow, "nobody empties a sector that is not won");

		TrashWorldItems();
		for (TacticalActor* const merc : {&fox, &wolf, &raven, &car}) Strip(*merc);
		NotifyJa2TacticalWorldUnloaded();
		ReleaseWorldTileMap();
		ForgetDedicatedCoopSectorPools();
		LBEArray.clear();
	}
	if (failures) return 1;
	std::printf("native coop map inventory: passed\n");
	return 0;
}
