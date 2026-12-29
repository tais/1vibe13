#include "CoopClientMapInventory.h"

#include "CoopClientAskBox.h"
#include "CoopClientBook.h"
#include "CoopClientGearTemplates.h"
#include "CoopClientItemBox.h"
#include "CoopClientMapBoxes.h"
#include "CoopClientMapCharacter.h"
#include "CoopClientMapInventoryPlan.h"
#include "CoopClientMapPeople.h"
#include "CoopClientMercRecords.h"
#include "CoopClientStockPanels.h"
#include "CoopItemRecords.h"
#include "FullEngineCoopClientRuntime.h"

#include "Assignments.h"
#include "Button System.h"
#include "Cursor Control.h"
#include "Font Control.h"
#include "FileMan.h"
#include "Font.h"
#include "GameSettings.h"
#include "GearTemplates.h"
#include "Handle Items.h"
#include "Interface Control.h"
#include "Interface Items.h"
#include "Interface Panels.h"
#include "Interface Utils.h"
#include "Isometric Utils.h"
#include "Items.h"
#include "Map Screen Interface Map Inventory.h"
#include "Map Screen Interface Map.h"
#include "Map Screen Interface.h"
#include "PocketPopupHost.h"
#include "PopUpBox.h"
#include "Radar Screen.h"
#include "Render Dirty.h"
#include "SoldierRepository.h"
#include "Soldier Profile.h"
#include "Soldier Profile Constants.h"
#include "Soldier macros.h"
#include "Sound Control.h"
#include "Sys Globals.h"
#include "TacticalActor.h"
#include "TacticalActorStateFlags.h"
#include "Utilities.h"
#include "Vehicles.h"
#include "World Items.h"
#include "english.h"
#include "gameloop.h"
#include "himage.h"
#include "input.h"
#include "line.h"
#include "local.h"
#include "mapscreen.h"
#include "mousesystem.h"
#include "renderworld.h"
#include "screenids.h"
#include "strategic.h"
#include "sysutil.h"
#include "video.h"
#include "vobject.h"
#include "vsurface.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

// Stock keeps these to its own files.
extern UILayout_Map UI_MAP;
extern int UI_CHARINV_REGION_X;
extern int UI_CHARINV_REGION_Y;
extern int UI_CHARINV_REGION_W;
extern int UI_CHARINV_REGION_H;
extern int MAP_ITEMDESC_START_X;
extern int MAP_ITEMDESC_START_Y;
extern UINT32 guiMAPINV;
extern UINT32 guiMapInvSecondHandBlockout;
extern UINT32 guiMapScreenAttachmentSlot;
extern MOUSE_REGION gMPanelRegion;
extern MOUSE_REGION gTrashCanRegion;
extern MOUSE_REGION gMapMercWeightRegion;
extern MOUSE_REGION gMapMercCamoRegion;
extern MOUSE_REGION gKeyRingPanel;
extern MOUSE_REGION gSMInvCamoRegion;
extern MOUSE_REGION gSMInvRegion[];
extern MOUSE_REGION MapInventoryPoolSlots[];
extern BOOLEAN fShowInventoryFlag;
extern BOOLEAN fResetMapCoords;
extern INT32 giMapInvDoneButton;
extern INT32 MAP_INV_SLOT_COLS;
extern UINT32 guiMapInvenArrowButton[2];
extern UINT32 guiMapInvenZoomButton;
extern UINT32 guiMapInvenSortButton[4];
extern UINT32 guiMapInvenFilterButton[MAP_INVENTORY_FILTER_BUTTONS];
extern BOOLEAN guiMapInvenFilterButtonDefined[MAP_INVENTORY_FILTER_BUTTONS];
extern UINT32 guiMapInvenDoneButton;
extern BOOLEAN fMapInventoryZoom;
extern BOOLEAN fWaitingForZoomInput;
extern INT32 giDesiredNumMapInventorySlots;
extern UINT32 guiMapInventoryFilter;
extern std::vector<WORLDITEM> pUnSeenItems;
extern INT16 gsFastHelpDelay;
extern UINT32 guiCurrentItemDescriptionScreen;
void CreateMapInventoryPoolSlots(void);
void DestroyMapInventoryPoolSlots(void);
void CreateMapInventoryButtons(void);
void DestroyMapInventoryButtons(void);
void CreateMapInventoryPoolDoneButton(void);
void DestroyInventoryPoolDoneButton(void);
void ResetMapSectorInventoryPoolHighLights(void);
BOOLEAN InternalHandleCompatibleAmmoUI(TacticalActor* pSoldier, OBJECTTYPE* pTestObject, BOOLEAN fOn);
void ResizeInventoryList(void);
void UnloadAllMapInventoryBigItemGraphics();
void ResetAllMapInventoryBigItemGraphics();
void HandleMapInventoryZoom(UINT32 iPage, INT32 iCounter);
void HandleMapInventoryUnzoom(UINT32 iPage);
UINT16 GetInventorySlotCount(BOOLEAN fZoomed);
void CancelInventoryZoomInput(BOOLEAN fButtonOff);
void HandleSetFilterButtons();
void ToggleShowMoveItem();
BOOLEAN IsShowMoveItem();
INT32 MapScreenSectorInventoryCompare(const void* pNum1, const void* pNum2);
void BltCharInvPanel();
void CreateDestroyTrashCanRegion(void);
void CreateDestroyMapInvButton();
void CreateMapCharInvIOregions();
BOOLEAN CanPlayerUseSectorInventory(TacticalActor* pSelectedSoldier);

namespace
{
using CoopSession::CoopBookChapter;
using CoopSession::CoopBookOutcome;
using CoopSession::CoopItem;
using CoopSession::CoopItemPlace;
using CoopSession::CoopItemPlaceKind;
using CoopSession::CoopItemScope;
using CoopSession::CoopPoolSector;
using CoopSession::CoopPoolTool;
using Act = CoopClientMapAct;
using Words = CoopClientMapWords;
using View = CoopClientMapInventoryView;
using Wish = CoopClientItemBoxWish;
namespace Orders = CoopSession::CoopMapInventoryOrder;

constexpr std::uint64_t OpenAgainMs = 1000;
// Weapons cool while they lie there: looked at again after so much time of the game's, and
// not more often than that of ours.
constexpr std::uint32_t CoolingSeconds = 600;
constexpr std::uint64_t CoolingMs = 2000;
constexpr std::size_t PoolButtons = 20;

enum class Pictures : std::uint8_t { NotTried, Ready, Missing };
enum class Asks : std::uint8_t { Nothing, Trash, SellAll, DeleteAll };

// What is under the mouse.
enum class What : std::uint8_t
{
	Nothing, PoolSlot, PoolButton, Pool,
	MercSlot, Body, Trash, MercDone, KeyRing, Weight, Camouflage, Merc
};
struct Spot
{
	What what = What::Nothing;
	int which = 0;
	friend bool operator==(const Spot& a, const Spot& b) noexcept { return a.what == b.what && a.which == b.which; }
	friend bool operator!=(const Spot& a, const Spot& b) noexcept { return !(a == b); }
};

struct Rect { INT32 x = 0, y = 0, width = 0, height = 0; };

struct Pile
{
	CoopSession::CoopPoolItem told;
	OBJECTTYPE object;
	~Pile() { ReleaseCoopItem(object); }
};

// The order under way: whose slots its answer means, and whether it says what the cursor
// holds from then on.
struct Sent
{
	std::uint16_t kind = 0;
	TacticalEntityId merc{}, giver{};
	bool hand = false;
};

struct Host
{
	CoopClientMapInventoryWords words;
	View view;
	UINT32 frame = 0;
	bool stale = true;

	Pictures poolPictures = Pictures::NotTried, mercPictures = Pictures::NotTried;

	// The sector this player looks into, and what the server last told of it.
	CoopPoolSector sector;
	bool pool = false, known = false, sorted = false, listStale = true;
	std::uint64_t asked = 0, poolChanges = 0, cooledMs = 0;
	std::uint32_t cooledAt = 0;
	CoopSession::CoopSectorPool head;
	std::map<std::uint32_t, std::unique_ptr<Pile>> piles;
	CoopClientPoolPlaces places;
	int zoomAt = -1;
	// For when the sector's inventory is known.
	std::function<void(Host&)> later;

	bool merc = false, wide = false;
	TacticalEntityId whose{};
	std::array<int, 6> layout{};

	CoopClientMapHand hand;
	std::uint64_t handChanges = 0;
	CoopItem heldRecord, restRecord;
	OBJECTTYPE held, rest;
	bool arrives = false;
	CoopSession::CoopMapHeldItem arriving;
	Sent sent;

	CoopItemPlace boxed;
	bool boxMouse = false;

	// Stock's menu over an empty pocket, and which pile each of its lines was made of. The
	// addresses may lead nowhere any more: they are only compared.
	bool menu = false;
	struct MenuPile { const OBJECTTYPE* object = nullptr; std::uint32_t handle = 0; std::uint16_t item = 0; };
	std::vector<MenuPile> menuPiles;

	Spot leftDown, rightDown;
	std::array<std::uint64_t, 6> look{};
	std::vector<PIXEL> poolKept, mercKept, under;
	CoopClientTipClock tip;
	std::uint64_t trashSince = 0;

	Asks asks = Asks::Nothing;
	CoopClientAskBox box;
	bool boxDrawn = false;
	std::int32_t boxPressed = -1;
	CoopClientGearTemplates gear;
};

// The shared book, or a test's.
CoopClientMapInventoryBook Book{&CoopClientBookPage, &CoopClientBookChanges, &CoopClientBookOrderPending,
	[](std::uint16_t kind, const CoopSession::CoopBookWriter& order) { return SendCoopClientBookOrder(kind, order); }};

Host& Inventory()
{
	static Host* const host = new Host;
	return *host;
}

TacticalActor* Soldier(const Host& host) noexcept { return CoopClientMapPerson(host.view.merc); }

CoopPoolSector SectorOf(const TacticalActor* merc) noexcept
{
	CoopPoolSector sector;
	if (!merc || merc->deployment().isBetweenSectors()) return sector;
	const int x = merc->deployment().sectorX(), y = merc->deployment().sectorY(), z = merc->deployment().sectorZ();
	if (x < 1 || x > 16 || y < 1 || y > 16 || z < 0 || z > 3) return sector;
	sector.x = static_cast<std::uint8_t>(x);
	sector.y = static_cast<std::uint8_t>(y);
	sector.z = static_cast<std::uint8_t>(z);
	return sector;
}

bool Here(const Host& host, const TacticalActor* merc) noexcept
{
	if (!merc) return false;
	const int work = merc->assignment().current();
	return SectorOf(merc) == host.sector && host.sector.any() && work != IN_TRANSIT && work != ASSIGNMENT_POW &&
		work != ASSIGNMENT_MINIEVENT && work != ASSIGNMENT_REBELCOMMAND;
}

INT16 RowOf(TacticalEntityId merc) noexcept
{
	for (INT16 row = 0; row < giMAXIMUM_NUMBER_OF_PLAYER_SLOTS; ++row)
		if (gCharactersList[row].fValid && static_cast<std::uint16_t>(gCharactersList[row].usSolID) == merc.slot) return row;
	return -1;
}
bool Accessible(TacticalEntityId merc)
{
	return CoopClientMapPerson(merc) && MapCharacterHasAccessibleInventory(RowOf(merc)) != FALSE;
}

const CoopItem* PocketOf(TacticalEntityId merc, std::uint8_t slot) noexcept
{
	const CoopSession::CoopMercItems* const items = CoopClientMercItems(merc);
	if (!items) return nullptr;
	for (const CoopSession::CoopItemPocket& pocket : items->slots)
		if (pocket.place == slot) return pocket.item.exists() ? &pocket.item : nullptr;
	return nullptr;
}

const Pile* PileOf(const Host& host, std::uint32_t handle) noexcept
{
	const auto found = host.piles.find(handle);
	return found == host.piles.end() ? nullptr : found->second.get();
}

const CoopItem* RecordAt(const Host& host, const CoopItemPlace& place) noexcept
{
	if (place.kind == CoopItemPlaceKind::Slot) return PocketOf(place.merc, place.slot);
	if (place.kind != CoopItemPlaceKind::Sector) return nullptr;
	const Pile* const pile = PileOf(host, place.handle);
	return pile ? &pile->told.item : nullptr;
}

bool Load(const char* file, UINT32& handle)
{
	VOBJECT_DESC desc{};
	desc.fCreateFlags = VOBJECT_CREATE_FROMFILE;
	FilenameForBPP(const_cast<STR>(file), desc.ImageFile);
	return GraphicFileExists(desc.ImageFile) != FALSE && AddVideoObject(&desc, &handle) != FALSE;
}
bool ExistsHere(const char* file)
{
	SGPFILENAME name{};
	std::snprintf(name, sizeof(name), "%s", file);
	if (GraphicFileExists(name) != FALSE) return true;
	std::fprintf(stderr, "[co-op client] stock's picture %s is missing: no inventory on the map\n", file);
	return false;
}

bool PoolPictures(Host& host)
{
	if (host.poolPictures == Pictures::NotTried)
	{
		const char* const background = isWidescreenUI() ? "INTERFACE\\sector_inventory_1280x720.sti" :
			iResolution < _800x600 ? "INTERFACE\\sector_inventory.sti" :
			iResolution < _1024x768 ? "INTERFACE\\sector_inventory_800x600.sti" : "INTERFACE\\sector_inventory_1024x768.sti";
		host.poolPictures = ExistsHere(background) && ExistsHere("INTERFACE\\sector_inventory_slot.sti") &&
			ExistsHere("INTERFACE\\Attachment_Asterisks.sti") && ExistsHere("INTERFACE\\sector_inventory_buttons.sti") &&
			ExistsHere("INTERFACE\\map_screen_bottom_arrows.sti") && ExistsHere("INTERFACE\\done_button.sti")
			? Pictures::Ready : Pictures::Missing;
	}
	return host.poolPictures == Pictures::Ready;
}
bool MercPictures(Host& host)
{
	if (host.mercPictures == Pictures::NotTried)
	{
		host.mercPictures = Pictures::Missing;
		const char* const panel = isWidescreenUI() || iResolution >= _1024x768 ? "INTERFACE\\mapinv_1024x768.sti" :
			iResolution >= _800x600 ? "INTERFACE\\mapinv_800x600.sti" : "INTERFACE\\mapinv.sti";
		if ((Load(panel, guiMAPINV) || Load("INTERFACE\\mapinv.sti", guiMAPINV)) &&
			Load("INTERFACE\\map_inv_2nd_gun_cover.sti", guiMapInvSecondHandBlockout) &&
			Load("INTERFACE\\ATTACHMENT_SLOT.STI", guiMapScreenAttachmentSlot) && ExistsHere("INTERFACE\\done_button2.sti") &&
			ExistsHere("INTERFACE\\inventory_figure_large_male.sti") && ExistsHere("INTERFACE\\inventory_normal_male.sti") &&
			ExistsHere("INTERFACE\\inventory_figure_female.sti") && ExistsHere("INTERFACE\\gold_key_button.sti"))
			host.mercPictures = Pictures::Ready;
		else std::fprintf(stderr, "[co-op client] a picture of stock's inventory on the map is missing: a merc's does not open\n");
	}
	return host.mercPictures == Pictures::Ready;
}

// Stock's regions keep the words over them and their places. The mouse is read here.
void Quiet(MOUSE_REGION& region) noexcept
{
	if (region.uiFlags & MSYS_REGION_EXISTS) MSYS_DisableRegion(&region);
}

INT32 PoolButton(int which) noexcept
{
	if (which < 2) return static_cast<INT32>(guiMapInvenArrowButton[which]);
	if (which == 2) return iResolution >= _800x600 ? static_cast<INT32>(guiMapInvenZoomButton) : -1;
	if (which < 7) return static_cast<INT32>(guiMapInvenSortButton[which - 3]);
	if (which < 19) return guiMapInvenFilterButtonDefined[which - 7] ? static_cast<INT32>(guiMapInvenFilterButton[which - 7]) : -1;
	return static_cast<INT32>(guiMapInvenDoneButton);
}
constexpr int ZoomButton = 2, FirstSortButton = 3, FirstFilterButton = 7, SaveGearButton = 17, LoadGearButton = 18, DoneButton = 19;

GUI_BUTTON* ButtonOf(INT32 number) noexcept
{
	return number >= 0 && static_cast<std::size_t>(number) < ButtonList.size() ? ButtonList[static_cast<std::size_t>(number)] : nullptr;
}

void QuietPool()
{
	for (INT32 slot = 0; slot < MAP_INVENTORY_POOL_SLOT_COUNT; ++slot) Quiet(MapInventoryPoolSlots[slot]);
	for (std::size_t which = 0; which < PoolButtons; ++which)
		if (GUI_BUTTON* const button = ButtonOf(PoolButton(static_cast<int>(which)))) Quiet(button->Area);
}
void QuietMerc()
{
	for (int slot = 0; slot < NUM_INV_SLOTS; ++slot) Quiet(gSMInvRegion[slot]);
	for (MOUSE_REGION* const region : {&gMPanelRegion, &gTrashCanRegion, &gMapMercWeightRegion, &gMapMercCamoRegion, &gKeyRingPanel,
		&gSMInvCamoRegion}) Quiet(*region);
	if (GUI_BUTTON* const button = ButtonOf(giMapInvDoneButton)) Quiet(button->Area);
}

Rect PoolRect() noexcept
{
	const auto& at = UI_MAP.BorderRegion;
	Rect rect;
	rect.x = (std::max)(at.x, 0);
	rect.y = (std::max)(at.y, 0);
	rect.width = (std::min)(at.x + at.width, static_cast<int>(SCREEN_WIDTH)) - rect.x;
	// Stock's bottom panel lies over the foot of it.
	rect.height = (std::min)(at.y + at.height, static_cast<int>(SCREEN_HEIGHT) - 121) - rect.y;
	return rect;
}
Rect MercRect() noexcept
{
	Rect rect;
	rect.x = (std::max)(UI_CHARINV_REGION_X, 0);
	rect.y = (std::max)(UI_CHARINV_REGION_Y, 0);
	rect.width = (std::min)(UI_CHARINV_REGION_X + UI_CHARINV_REGION_W, static_cast<int>(SCREEN_WIDTH)) - rect.x;
	rect.height = (std::min)(UI_CHARINV_REGION_Y + UI_CHARINV_REGION_H, static_cast<int>(SCREEN_HEIGHT)) - rect.y;
	return rect;
}
bool In(const Rect& rect, std::int32_t x, std::int32_t y) noexcept
{
	return x >= rect.x && y >= rect.y && x < rect.x + rect.width && y < rect.y + rect.height;
}
bool In(const MOUSE_REGION& region, std::int32_t x, std::int32_t y) noexcept
{
	return (region.uiFlags & MSYS_REGION_EXISTS) != 0 && x >= region.RegionTopLeftX && x <= region.RegionBottomRightX &&
		y >= region.RegionTopLeftY && y <= region.RegionBottomRightY;
}

bool HasSlot(const TacticalActor& merc, int slot) noexcept
{
	if (!UsingNewInventorySystem()) return true;
	if (merc.status().flags() & SOLDIER_VEHICLE) return vehicleInv[slot] != 0;
	if (AM_A_ROBOT((&merc))) return robotInv[slot] != 0 || slot == HANDPOS;
	return true;
}

Spot SpotAt(const Host& host, std::int32_t x, std::int32_t y) noexcept
{
	if (host.pool && In(PoolRect(), x, y))
	{
		for (std::size_t which = 0; which < PoolButtons; ++which)
			if (const GUI_BUTTON* const button = ButtonOf(PoolButton(static_cast<int>(which))); button && In(button->Area, x, y))
				return {What::PoolButton, static_cast<int>(which)};
		for (INT32 slot = 0; slot < MAP_INVENTORY_POOL_SLOT_COUNT; ++slot)
			if (In(MapInventoryPoolSlots[slot], x, y)) return {What::PoolSlot, slot};
		return {What::Pool, 0};
	}
	if (!host.merc || !In(MercRect(), x, y)) return {};
	if (In(gTrashCanRegion, x, y)) return {What::Trash, 0};
	if (const GUI_BUTTON* const button = ButtonOf(giMapInvDoneButton); !host.wide && button && In(button->Area, x, y))
		return {What::MercDone, 0};
	const TacticalActor* const merc = Soldier(host);
	for (int slot = 0; merc && slot < NUM_INV_SLOTS; ++slot)
		if (HasSlot(*merc, slot) && In(gSMInvRegion[slot], x, y)) return {What::MercSlot, slot};
	// A car's places may lie over the key ring of the mercs, and it has none.
	if (merc && !(merc->status().flags() & SOLDIER_VEHICLE) && In(gKeyRingPanel, x, y)) return {What::KeyRing, 0};
	if (In(gMapMercWeightRegion, x, y)) return {What::Weight, 0};
	if (In(gMapMercCamoRegion, x, y)) return {What::Camouflage, 0};
	if (In(gSMInvCamoRegion, x, y)) return {What::Body, 0};
	return {What::Merc, 0};
}

std::size_t PlaceOfSlot(int slot) noexcept
{
	return static_cast<std::size_t>(iCurrentInventoryPoolPage) * static_cast<std::size_t>(MAP_INVENTORY_POOL_SLOT_COUNT) +
		static_cast<std::size_t>(slot);
}

void DropHand(Host& host)
{
	if (!host.hand.any() && !host.heldRecord.exists()) return;
	if (host.hand.place.kind == CoopItemPlaceKind::Sector) host.listStale = true;
	host.hand = {};
	host.heldRecord = host.restRecord = {};
	ReleaseCoopItem(host.held);
	ReleaseCoopItem(host.rest);
	++host.handChanges;
}

// Whose item it is, for the words stock puts on a pack.
SoldierID OwnerOf(const CoopItemPlace& place)
{
	return place.kind == CoopItemPlaceKind::Slot ? SoldierID{place.merc.slot} : SoldierID{NOBODY};
}

// Everything the cursor holds lies where the server has it. Another player may take it from
// there, and then it is not on the cursor any more.
void FollowHand(Host& host)
{
	if (host.arrives)
	{
		host.arrives = false;
		const CoopSession::CoopMapHeldItem now = host.arriving;
		DropHand(host);
		if (const CoopItem* const there = RecordAt(host, now.place))
		{
			host.hand.place = now.place;
			host.hand.item = there->item;
			const std::size_t all = there->count();
			host.hand.count = static_cast<std::uint8_t>((std::min)(now.count ? static_cast<std::size_t>(now.count) : all, all));
		}
	}
	if (!host.hand.any()) return;
	const CoopItem* const there = RecordAt(host, host.hand.place);
	const std::size_t first = host.hand.place.object;
	const bool gone = !there || there->item != host.hand.item || there->count() < first + host.hand.count ||
		(host.hand.place.kind == CoopItemPlaceKind::Sector && !host.pool) || !host.hand.count;
	if (gone) return DropHand(host);
	CoopItem held = *there, rest = *there;
	const auto unit = there->units.begin() + static_cast<std::ptrdiff_t>(first);
	held.units.assign(unit, unit + host.hand.count);
	const auto lifted = rest.units.begin() + static_cast<std::ptrdiff_t>(first);
	rest.units.erase(lifted, lifted + host.hand.count);
	if (CoopSession::SameCoopItem(held, host.heldRecord) && CoopSession::SameCoopItem(rest, host.restRecord)) return;
	const SoldierID owner = OwnerOf(host.hand.place);
	if (!BuildCoopItem(held, host.held, owner)) return DropHand(host);
	if (rest.exists()) (void)BuildCoopItem(rest, host.rest, owner);
	else ReleaseCoopItem(host.rest);
	host.heldRecord = std::move(held);
	host.restRecord = std::move(rest);
	if (host.hand.place.kind == CoopItemPlaceKind::Sector) host.listStale = true;
	++host.handChanges;
}

void Lift(Host& host, const CoopItemPlace& from, std::size_t count, std::uint8_t object = 0)
{
	const CoopItemPlace place = from;
	const CoopItem* const there = RecordAt(host, place);
	if (!there || object >= there->count()) return;
	DropHand(host);
	host.hand.place = place;
	host.hand.place.object = count == 1 ? object : std::uint8_t{0};
	host.hand.item = there->item;
	host.hand.count = static_cast<std::uint8_t>(count ? (std::min)(count, there->count()) : there->count());
	FollowHand(host);
}

bool FromHand(const Host& host, const CoopItemPlace& place) noexcept { return host.hand.any() && host.hand.place == place; }

bool Send(Host& host, std::uint16_t kind, const CoopSession::CoopBookWriter& order, bool hand = false, TacticalEntityId merc = {},
	TacticalEntityId giver = {})
{
	if (!Book.send(kind, order)) return false;
	host.sent = {kind, merc, giver, hand};
	return true;
}

void Tell(Host& host, Words which)
{
	const CoopClientMapInventoryWords& words = host.words;
	const wchar_t* text = nullptr;
	switch (which)
	{
		case Words::None: return;
		case Words::NotReachable: text = words.notReachable; break;
		case Words::NotThatMerc: text = words.notThatMerc; break;
		case Words::NotThereToTake: text = words.notThereToTake; break;
		case Words::NotThereToDrop: text = words.notThereToDrop; break;
		case Words::BattleTake: text = words.battleTake; break;
		case Words::BattleDrop: text = words.battleDrop; break;
		case Words::BattleBox: text = words.battleBox; break;
		case Words::BattleAttach: text = words.battleAttach; break;
		case Words::BattleMerge: text = words.battleMerge; break;
		case Words::RobotWeaponStays: text = words.robotWeaponStays; break;
		case Words::RobotAttachments: text = words.robotAttachments; break;
	}
	if (!text) return;
	std::array<CHAR16, 256> told{};
	if (which == Words::NotThereToTake || which == Words::NotThereToDrop)
	{
		const TacticalActor* const merc = Soldier(host);
		(void)sgp_swprintf(told.data(), told.size(), text, merc ? merc->identity().name() : L"");
		text = told.data();
	}
	TellCoopClientMapBox(text);
}

void Ask(Host& host, Asks question)
{
	// Without stock's pictures for it nobody can be asked, and nothing happens.
	if (!CoopClientAskBox::ready()) return;
	host.asks = question;
	host.boxPressed = -1;
}

// Stock's menu runs as on its map, but it may not draw stock's team list when it closes.
class MenuStage
{
public:
	MenuStage() : over_(OverrideCurrentScreen(GAME_SCREEN)), row_(giBoxY), map_(guiTacticalInterfaceFlags & INTERFACE_MAPSCREEN)
	{
		giBoxY = 0;
		guiTacticalInterfaceFlags |= INTERFACE_MAPSCREEN;
	}
	~MenuStage()
	{
		giBoxY = row_;
		if (!map_) guiTacticalInterfaceFlags &= ~static_cast<UINT32>(INTERFACE_MAPSCREEN);
	}
	MenuStage(const MenuStage&) = delete;
	MenuStage& operator=(const MenuStage&) = delete;

private:
	ScopedCurrentScreenOverride over_;
	INT32 row_;
	UINT32 map_;
};

void CloseMenu(Host& host)
{
	if (!host.menu) return;
	host.menu = false;
	host.menuPiles.clear();
	host.stale = true;
	{
		const MenuStage stage;
		HidePocketPopup();
	}
	BindPocketPopupHost(nullptr);
}

// The one item somebody means, or all the player sees.
CoopSession::CoopItemScopeOrder Scope(const Host& host, const CoopItemPlace& place, std::uint16_t item, CoopItemScope scope, std::uint8_t count = 1)
{
	CoopSession::CoopItemScopeOrder order;
	order.sector = host.sector;
	order.merc = host.view.merc;
	order.from = place;
	order.item = item;
	order.scope = scope;
	order.count = count;
	order.filter = guiMapInventoryFilter;
	return order;
}

void ClosePool(Host& host)
{
	host.sector = {};
	host.later = nullptr;
	host.gear.close();
	CloseMenu(host);
	if (!host.pool) return;
	if (host.hand.any() && host.hand.place.kind == CoopItemPlaceKind::Sector) DropHand(host);
	if (CoopClientItemBoxOpen() && host.boxed.kind == CoopItemPlaceKind::Sector) CloseCoopClientItemBox();
	host.pool = false;
	host.stale = true;
	DestroyMapInventoryPoolSlots();
	if (fWaitingForZoomInput) CancelInventoryZoomInput(FALSE);
	DestroyMapInventoryButtons();
	DestroyInventoryPoolDoneButton();
	if (fMapInventoryZoom) UnloadAllMapInventoryBigItemGraphics();
	fMapInventoryZoom = FALSE;
	RemoveInventoryPoolGraphic();
	giDesiredNumMapInventorySlots = -1;
	guiMapInventoryFilter = IC_MAPFILTER_ALL;
	iCurrentlyHighLightedItem = -1;
	iCurrentInventoryPoolPage = 0;
	fShowMapInventoryPool = FALSE;
	pInventoryPoolList.clear();
	pUnSeenItems.clear();
	host.places.clear();
	host.piles.clear();
	host.known = host.sorted = false;
	host.poolChanges = 0;
	host.zoomAt = -1;
	host.poolKept.clear();
	if (host.asks == Asks::SellAll || host.asks == Asks::DeleteAll) host.asks = Asks::Nothing;
}

bool OpenPool(Host& host, const CoopPoolSector& sector)
{
	if (host.pool || !host.view.shown || host.view.covered || !ValidCoopPoolSector(sector) || !PoolPictures(host)) return false;
	host.sector = sector;
	sSelMapX = sector.x;
	sSelMapY = sector.y;
	iCurrentMapSectorZ = sector.z;
	fMapInventoryZoom = FALSE;
	fWaitingForZoomInput = FALSE;
	giDesiredNumMapInventorySlots = -1;
	guiMapInventoryFilter = IC_MAPFILTER_ALL;
	pInventoryPoolList.clear();
	if (!LoadInventoryPoolGraphic()) { host.sector = {}; return false; }
	const auto shown = OverrideCurrentScreen(MAP_SCREEN);
	CreateMapInventoryPoolSlots();
	CreateMapInventoryButtons();
	ResetAllMapInventoryBigItemGraphics();
	CreateMapInventoryPoolDoneButton();
	fShowMapInventoryPool = TRUE;
	host.pool = host.stale = host.listStale = true;
	host.known = host.sorted = false;
	host.asked = 0;
	QuietPool();
	return true;
}

void CloseMerc(Host& host)
{
	if (!host.merc) return;
	CloseMenu(host);
	if (CoopClientItemBoxOpen()) CloseCoopClientItemBox();
	if (host.hand.any() && host.hand.place.kind == CoopItemPlaceKind::Slot && !host.wide) DropHand(host);
	host.merc = false;
	host.stale = true;
	fShowInventoryFlag = FALSE;
	if (host.wide) ShutdownInvSlotInterface();
	CreateDestroyTrashCanRegion();
	if (!host.wide) CreateDestroyMapInvButton();
	MSYS_RemoveRegion(&gMPanelRegion);
	host.mercKept.clear();
	if (host.asks == Asks::Trash) host.asks = Asks::Nothing;
	CoopClientMapCharacterDirty();
}

bool OpenMerc(Host& host)
{
	if (host.merc) return true;
	if (!host.view.shown || host.view.covered || !Accessible(host.view.merc) || !MercPictures(host)) return false;
	// Stock's slots are there once: the panel of a sector had them last.
	CloseCoopClientStockPanels();
	const auto shown = OverrideCurrentScreen(MAP_SCREEN);
	host.merc = host.stale = true;
	host.wide = isWidescreenUI();
	const Rect rect = MercRect();
	MSYS_DefineRegion(&gMPanelRegion, static_cast<UINT16>(rect.x), static_cast<UINT16>(rect.y), static_cast<UINT16>(rect.x + rect.width),
		static_cast<UINT16>(rect.y + rect.height), MSYS_PRIORITY_HIGH, MSYS_NO_CURSOR, MSYS_NO_CALLBACK, MSYS_NO_CALLBACK);
	if (host.wide) CreateMapCharInvIOregions();
	else
	{
		fShowInventoryFlag = TRUE;
		CreateDestroyTrashCanRegion();
		CreateDestroyMapInvButton();
	}
	fResetMapCoords = TRUE;
	QuietMerc();
	CoopClientMapCharacterDirty();
	return true;
}

void CloseAll(Host& host)
{
	host.asks = Asks::Nothing;
	host.arrives = false;
	DropHand(host);
	ClosePool(host);
	CloseMerc(host);
	if (host.view.shown) CloseCoopClientItemBox();
	host.leftDown = host.rightDown = {};
	host.boxMouse = false;
}

// The key and the clicks that open the merc's inventory, and close it (RequestToggleMercInventoryPanel).
void Toggle(Host& host)
{
	const TacticalActor* const merc = Soldier(host);
	if (host.view.covered || !merc || !Accessible(host.view.merc)) return;
	if (host.hand.any() && (host.merc || (host.hand.place.kind == CoopItemPlaceKind::Sector && !Here(host, merc)))) return;
	if (CoopClientItemBoxOpen()) CloseCoopClientItemBox();
	else if (host.wide && host.merc) return;
	else if (host.merc) CloseMerc(host);
	else (void)OpenMerc(host);
}
void Toggled(TacticalEntityId merc)
{
	Host& host = Inventory();
	// The merc may have been selected by the same click.
	if (host.view.shown) host.view.merc = merc;
	Toggle(host);
}

void Cool(const Host& host, Pile& pile)
{
	const std::uint32_t cooled = CoopClientPoolCooledSeconds(host.view.worldSeconds, host.head.lookedAfter);
	if (cooled) HandleItemCooldownFunctions(&pile.object, static_cast<INT32>(cooled), host.sector.z != 0);
}

bool Sees(const Pile& pile) noexcept { return (Item[pile.told.item.item].usItemClass & guiMapInventoryFilter) != 0; }

// Every pile the player sees through the filter, as it lies in the server's list.
std::vector<std::uint32_t> Seen(const Host& host)
{
	std::vector<std::uint32_t> seen;
	seen.reserve(host.piles.size());
	for (const auto& [handle, pile] : host.piles)
		if (Sees(*pile)) seen.push_back(handle);
	return seen;
}

void SortPlaces(Host& host)
{
	std::vector<std::uint32_t> seen = Seen(host);
	std::vector<std::pair<std::uint32_t, WORLDITEM>> items(seen.size());
	for (std::size_t at = 0; at < seen.size(); ++at)
	{
		items[at].first = seen[at];
		items[at].second.fExists = TRUE;
		items[at].second.object = PileOf(host, seen[at])->object;
	}
	std::stable_sort(items.begin(), items.end(), [](const auto& a, const auto& b) {
		return MapScreenSectorInventoryCompare(&a.second, &b.second) < 0;
	});
	std::transform(items.begin(), items.end(), seen.begin(), [](const auto& item) { return item.first; });
	host.places.open(std::move(seen));
	host.sorted = host.listStale = true;
}

void ReadPiles(Host& host)
{
	std::map<std::uint32_t, std::unique_ptr<Pile>> now;
	const std::size_t pages = (host.head.places + CoopSession::CoopPoolPlacesPerPage - 1) / CoopSession::CoopPoolPlacesPerPage;
	for (std::size_t number = 0; number < pages && number < CoopSession::MaximumCoopPoolItemPages; ++number)
	{
		const CoopSession::CoopBookPage* const page = Book.page(CoopBookChapter::MapInventory,
			static_cast<std::uint8_t>(CoopSession::FirstCoopPoolItemPage + number));
		std::vector<CoopSession::CoopPoolItem> places;
		if (!page || !CoopSession::ReadCoopPoolItems(page->bytes, places)) continue;
		for (CoopSession::CoopPoolItem& place : places)
		{
			if (!place.handle || place.item.item >= MAXITEMS || now.count(place.handle)) continue;
			auto before = host.piles.find(place.handle);
			std::unique_ptr<Pile> pile;
			if (before != host.piles.end()) pile = std::move(before->second);
			if (!pile || !CoopSession::SameCoopItem(pile->told.item, place.item))
			{
				pile = std::make_unique<Pile>();
				if (!BuildCoopItem(place.item, pile->object, OwnerOf(CoopItemPlace{}))) continue;
				Cool(host, *pile);
			}
			pile->told = std::move(place);
			now.emplace(pile->told.handle, std::move(pile));
		}
	}
	host.piles = std::move(now);
	host.listStale = true;
	if (!host.sorted) SortPlaces(host);
	else (void)host.places.follow(Seen(host));
}

void AskForSector(Host& host, const CoopPoolSector& sector)
{
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	if ((host.asked && now - host.asked < OpenAgainMs) || Book.pending()) return;
	if (Send(host, Orders::Open, CoopSession::WriteCoopPoolOpenOrder({sector}))) host.asked = now ? now : 1;
}

void FollowPool(Host& host)
{
	const CoopSession::CoopBookPage* const page = Book.page(CoopBookChapter::MapInventory, CoopSession::CoopPoolHeadPage);
	CoopSession::CoopSectorPool head;
	const bool open = page && !page->bytes.empty() && ReadCoopSectorPool(page->bytes, head);
	// What the server keeps open for this player is what they look into.
	if (host.pool ? !open || head.sector != host.sector : open) AskForSector(host, host.pool ? host.sector : CoopPoolSector{});
	else host.asked = 0;
	if (!host.pool) return;
	const bool known = open && head.sector == host.sector;
	if (!known)
	{
		// A lost connection: the same sector comes again.
		if (host.known) { host.piles.clear(); host.places.clear(); host.sorted = false; host.listStale = true; }
		host.known = false;
		return;
	}
	const std::uint64_t changes = Book.changes(CoopBookChapter::MapInventory), now = FullEngineCoopClientMessageClock();
	const bool cools = host.known && host.view.worldSeconds - host.cooledAt >= CoolingSeconds && now - host.cooledMs >= CoolingMs &&
		(gGameExternalOptions.fWeaponOverheating || UsingFoodSystem());
	if (!host.known || changes != host.poolChanges || cools)
	{
		host.poolChanges = changes;
		host.head = head;
		if (cools || !host.known) { host.piles.clear(); host.cooledAt = host.view.worldSeconds; host.cooledMs = now; }
		ReadPiles(host);
	}
	host.known = true;
	if (host.later && !Book.pending())
	{
		const auto later = std::exchange(host.later, nullptr);
		later(host);
	}
}

void FollowMerc(Host& host)
{
	const std::array<int, 6> layout{UI_CHARINV_REGION_X, UI_CHARINV_REGION_Y, UI_CHARINV_REGION_W, UI_CHARINV_REGION_H,
		UsingNewInventorySystem() ? 1 : 0, isWidescreenUI() ? 1 : 0};
	// The campaign's rules came, and with them another inventory.
	if (layout != host.layout) CloseMerc(host);
	host.layout = layout;
	if (host.view.merc != host.whose)
	{
		host.whose = host.view.merc;
		host.stale = true;
		CloseMenu(host);
		fResetMapCoords = TRUE;
		if (host.hand.any() && !CoopClientMapInventoryMayPass(host.whose)) DropHand(host);
	}
	if (host.merc && !Accessible(host.view.merc)) CloseMerc(host);
	if (isWidescreenUI() && !host.merc && !host.view.covered) (void)OpenMerc(host);
}

// Stock's mouse for the item's box alone; everything else here is quiet, and the cursor is
// the client's own.
class QuietCursors
{
public:
	QuietCursors() noexcept
	{
		for (MOUSE_REGION* region = get_first_entry_in_MSYS_RegList(); region; region = get_next_entry_in_MSYS_RegList(region))
			if (region->IDNumber == MSYS_ID_SYSTEM)
			{
				base_ = region;
				cursor_ = region->Cursor;
				region->Cursor = MSYS_NO_CURSOR;
			}
			else region->Cursor = MSYS_NO_CURSOR;
	}
	~QuietCursors()
	{
		if (base_) base_->Cursor = cursor_;
	}
	QuietCursors(const QuietCursors&) = delete;
	QuietCursors& operator=(const QuietCursors&) = delete;

private:
	MOUSE_REGION* base_ = nullptr;
	decltype(MOUSE_REGION::Cursor) cursor_ = 0;
};

void RunBoxMouse(std::uint16_t event, std::int32_t x, std::int32_t y)
{
	{
		const QuietCursors quiet;
		const CoopClientItemBoxHands hands;
		MouseSystemHook(event, static_cast<UINT16>(x), static_cast<UINT16>(y), _LeftButtonDown, _RightButtonDown);
	}
	SettleCoopClientItemBox();
}

void SlotClick(Host& host, std::uint8_t slot, bool right, const CoopClientMapKeys& keys);
void PoolClick(Host& host, int slot, bool right, const CoopClientMapKeys& keys);

void SendBoxOrder(Host& host, const Wish& wish)
{
	using Box = ItemBoxAct;
	CoopSession::CoopItemBoxMapOrder order;
	order.sector = host.sector;
	order.merc = host.view.merc;
	order.change = wish.order;
	const Box act = wish.order.act;
	const bool ring = act == Box::KeysOff || act == Box::KeysOn;
	order.from = ring ? CoopItemPlace::OnMerc(host.view.merc) : act == Box::Merge
		? CoopItemPlace::InSlot(host.view.merc, wish.order.slot) : host.boxed;
	const bool holds = act == Box::Attach || act == Box::KeysOn || act == Box::Merge || (act == Box::Ammunition && host.hand.any());
	if (holds)
	{
		if (!host.hand.any() || host.hand.place == order.from) return;
		// The other merc's things are given first, then used.
		if (host.hand.place.kind == CoopItemPlaceKind::Slot && host.hand.place.merc != host.view.merc) return Tell(host, Words::NotThatMerc);
		order.held = host.hand.place;
		order.heldItem = host.hand.item;
	}
	CoopSession::NameCoopBoxSlots(order.from, order.held, holds, order.change);
	(void)Send(host, Orders::Box, CoopSession::WriteCoopItemBoxMapOrder(order), holds || act == Box::Detach || act == Box::Ammunition ||
		act == Box::KeysOff, host.view.merc);
}

void ServeBox(Host& host)
{
	Wish wish;
	while (TakeCoopClientItemBoxWish(wish))
	{
		if (wish.merc != host.view.merc) continue;
		switch (wish.kind)
		{
			case Wish::Kind::None: break;
			case Wish::Kind::Order: SendBoxOrder(host, wish); break;
			case Wish::Kind::TakeMoney:
			{
				const CoopItem* const money = RecordAt(host, host.boxed);
				if (!money || !money->exists() || !wish.amount) break;
				if (static_cast<std::uint64_t>(wish.amount) >= static_cast<std::uint64_t>(money->units.front().amount))
				{
					Lift(host, host.boxed, 0);
					CloseCoopClientItemBox();
					break;
				}
				(void)Send(host, Orders::Money, CoopSession::WriteCoopMoneyOrder({host.sector, host.view.merc, host.boxed, wish.amount}), true,
					host.view.merc);
				break;
			}
			case Wish::Kind::Lift:
			{
				const bool all = wish.object == AnyItemBoxObject;
				Lift(host, wish.slot == NoItemBoxSlot ? host.boxed : CoopItemPlace::InSlot(host.view.merc, wish.slot), all ? 0 : 1,
					all ? std::uint8_t{0} : wish.object);
				break;
			}
			case Wish::Kind::Place:
				if (wish.slot != NoItemBoxSlot) SlotClick(host, wish.slot, false, {});
				else if (const std::size_t place = host.places.placeOf(host.boxed.handle); place != CoopClientPoolPlaces::Nowhere)
					PoolClick(host, static_cast<int>(place) - static_cast<int>(PlaceOfSlot(0)), false, {});
				break;
			case Wish::Kind::Tell: TellCoopClientMapBox(wish.words.c_str()); break;
		}
	}
}

void FeedBox(Host& host)
{
	CoopClientItemBoxHeld held;
	if (host.hand.any())
	{
		const CoopItem* const there = RecordAt(host, host.hand.place);
		held.item = &host.heldRecord;
		held.object = there && host.hand.count == 1 && there->count() > 1 ? host.hand.place.object : AnyItemBoxObject;
		held.ofTheBox = host.hand.place == host.boxed;
		if (host.hand.place.kind == CoopItemPlaceKind::Slot && host.hand.place.merc == host.view.merc) held.slot = host.hand.place.slot;
	}
	FollowCoopClientItemBox(Accessible(host.view.merc) && !host.view.covered ? host.view.merc : TacticalEntityId{}, held);
	if (!CoopClientItemBoxOpen()) host.boxMouse = false;
	else if (!host.menu && !host.view.mouseElsewhere && host.asks == Asks::Nothing && !CoopClientItemBoxAsks())
		RunBoxMouse(MOUSE_POS, host.view.mouseX, host.view.mouseY);
	ServeBox(host);
	if (CoopClientItemBoxChanged()) host.stale = true;
}

// Stock's popup of a stack; else, and with `box` for a stack too, the item's box.
void OpenBox(Host& host, const CoopItemPlace& place, bool box)
{
	const CoopItem* const item = RecordAt(host, place);
	TacticalActor* const merc = Soldier(host);
	if (!item || !merc) return;
	const bool lifted = FromHand(host, place);
	const std::size_t there = item->count() - (lifted ? host.hand.count : 0);
	if (!there) return;
	CoopClientItemBoxThing thing;
	thing.merc = host.view.merc;
	thing.screen = CoopClientItemBoxScreen::Map;
	thing.x = static_cast<std::int16_t>(MAP_ITEMDESC_START_X);
	thing.y = static_cast<std::int16_t>(MAP_ITEMDESC_START_Y);
	if (lifted && !host.hand.place.object) thing.object = host.hand.count;
	if (place.kind == CoopItemPlaceKind::Slot) thing.slot = place.slot;
	else
	{
		const std::uint32_t handle = place.handle;
		thing.find = [handle]() -> const CoopItem* {
			const Pile* const pile = PileOf(Inventory(), handle);
			return pile ? &pile->told.item : nullptr;
		};
		// Stock shows the box over the merc's inventory.
		if (!isWidescreenUI()) (void)OpenMerc(host);
	}
	host.boxed = place;
	FeedBox(host);
	const bool stack = !box && there > 1 && (place.kind == CoopItemPlaceKind::Sector ||
		ItemSlotLimit(&merc->inventory()[place.slot], place.slot, merc) > 0);
	(void)(stack ? OpenCoopClientItemStack(thing) : OpenCoopClientItemBox(thing));
	host.stale = true;
}

void FillList(Host& host);
bool SendMove(Host& host, const CoopSession::CoopItemMoveOrder& order, bool hand);

// What the player chose in stock's menu goes to the server, which does it as stock would.
void ChoosePile(const OBJECTTYPE* chosen, UINT16 pocket)
{
	Host& host = Inventory();
	const auto pile = std::find_if(host.menuPiles.begin(), host.menuPiles.end(), [&](const Host::MenuPile& one) { return one.object == chosen; });
	if (pile == host.menuPiles.end() || pocket >= NUM_INV_SLOTS) return;
	CoopSession::CoopItemMoveOrder order;
	order.sector = host.sector;
	order.merc = host.view.merc;
	order.from = CoopItemPlace::InSector(pile->handle);
	order.item = pile->item;
	order.to = CoopItemPlace::InSlot(host.view.merc, static_cast<std::uint8_t>(pocket));
	order.best = true;
	(void)SendMove(host, order, false);
}
void ChooseMagazines(const OBJECTTYPE* box, UINT16 magazine, UINT16 pocket)
{
	Host& host = Inventory();
	for (std::size_t at = 0; at < pInventoryPoolList.size() && pocket < NUM_INV_SLOTS; ++at)
		if (&pInventoryPoolList[at].object == box)
			(void)Send(host, Orders::Magazines, CoopSession::WriteCoopMagazinesOrder({host.sector, host.view.merc, host.places.at(at), box->usItem,
				magazine, static_cast<std::uint8_t>(pocket)}));
}
constexpr PocketPopupHost MenuHost{&ChoosePile, &ChooseMagazines};

// Stock's own code finds what goes in there, in the list as it is shown.
void OpenMenu(Host& host, TacticalActor& merc, std::uint8_t slot, bool all)
{
	CloseMenu(host);
	if (host.listStale) FillList(host);
	host.stale = true;
	for (std::size_t at = 0; at < pInventoryPoolList.size(); ++at)
		if (const OBJECTTYPE& object = pInventoryPoolList[at].object; object.exists()) host.menuPiles.push_back({&object, host.places.at(at), object.usItem});
	const MenuStage stage;
	BindPocketPopupHost(&MenuHost);
	guiCurrentItemDescriptionScreen = MAP_SCREEN;
	if (all) PocketPopupFull(&merc, slot);
	else PocketPopupDefault(&merc, slot);
	host.menu = PocketPopupShown() != FALSE;
	if (host.menu) return;
	host.menuPiles.clear();
	BindPocketPopupHost(nullptr);
}

void RunMenuMouse(Host& host, std::uint16_t event, std::int32_t x, std::int32_t y)
{
	// The magazines come out of the list as it is now.
	if (host.listStale)
	{
		FillList(host);
		host.stale = true;
	}
	{
		const QuietCursors quiet;
		const MenuStage stage;
		MouseSystemHook(event, static_cast<UINT16>(x), static_cast<UINT16>(y), _LeftButtonDown, _RightButtonDown);
	}
	if (PocketPopupShown()) return;
	host.menu = false;
	host.menuPiles.clear();
	host.stale = true;
	BindPocketPopupHost(nullptr);
}

// It stays as long as the merc could take something, and lies over everything else.
void FollowMenu(Host& host)
{
	if (!host.menu) return;
	if (!host.known || host.head.battle || !Here(host, Soldier(host))) CloseMenu(host);
	else if (!host.view.mouseElsewhere) RunMenuMouse(host, MOUSE_POS, host.view.mouseX, host.view.mouseY);
}

CoopClientMapKeys KeysNow(const InputAtom& event)
{
	CoopClientMapKeys keys;
	keys.shift = (event.usKeyState & SHIFT_DOWN) != 0;
	keys.ctrl = (event.usKeyState & CTRL_DOWN) != 0;
	keys.alt = (event.usKeyState & ALT_DOWN) != 0;
	keys.tab = _KeyDown(TAB) != FALSE;
	keys.del = _KeyDown(DEL) != FALSE;
	keys.y = _KeyDown('Y') != FALSE;
	return keys;
}

bool GunLoaded(const OBJECTTYPE& gun)
{
	return gun.exists() && gun.ubNumberOfObjects == 1 && Item[gun.usItem].usItemClass == IC_GUN && gun[0]->data.gun.ubGunShotsLeft > 0 &&
		!ItemIsSingleShotRocketLauncher(gun.usItem);
}

CoopSession::CoopItemMoveOrder MoveOrder(const Host& host, const CoopItemPlace& to, std::uint16_t onto, bool merge)
{
	CoopSession::CoopItemMoveOrder order;
	order.sector = host.sector;
	order.merc = host.view.merc;
	order.from = host.hand.place;
	order.item = host.hand.item;
	const CoopItem* const there = RecordAt(host, host.hand.place);
	order.count = there && there->count() > host.hand.count ? host.hand.count : std::uint8_t{0};
	order.to = to;
	order.onto = onto;
	order.merge = merge;
	return order;
}
bool SendMove(Host& host, const CoopSession::CoopItemMoveOrder& order, bool hand)
{
	const auto mercOf = [](const CoopItemPlace& place) { return place.kind == CoopItemPlaceKind::Sector ? TacticalEntityId{} : place.merc; };
	return Send(host, Orders::Move, CoopSession::WriteCoopItemMoveOrder(order), hand, mercOf(order.to), mercOf(order.from));
}

void PoolClick(Host& host, int slot, bool right, const CoopClientMapKeys& keys)
{
	const std::size_t place = PlaceOfSlot(slot);
	const std::uint32_t handle = host.places.at(place);
	const Pile* const pile = PileOf(host, handle);
	const CoopItemPlace here = CoopItemPlace::InSector(handle);
	const bool own = pile && FromHand(host, here);
	TacticalActor* const merc = Soldier(host);
	CoopClientPoolClick click;
	click.right = right;
	click.keys = keys;
	click.zooms = fWaitingForZoomInput != FALSE;
	click.there = pile ? pile->told.item.count() - (own ? host.hand.count : 0) : 0;
	click.reachable = pile && (pile->told.flags & WORLD_ITEM_REACHABLE) != 0;
	click.gunLoaded = pile && GunLoaded(pile->object);
	click.held = host.hand.count;
	click.ownPlace = own;
	if (host.hand.any())
	{
		const CoopItem* const source = RecordAt(host, host.hand.place);
		click.wholePile = host.hand.place.kind == CoopItemPlaceKind::Sector && source && source->count() == host.hand.count;
		click.sameItem = pile && pile->told.item.item == host.hand.item;
		click.fits = pile && (ValidAttachment(host.hand.item, &const_cast<OBJECTTYPE&>(pile->object)) ||
			ValidAmmoType(pile->told.item.item, host.hand.item));
	}
	click.merc = merc && Accessible(host.view.merc) && CoopClientMapMine(host.view.merc);
	click.here = Here(host, merc);
	click.battle = host.known && host.head.battle;
	click.itemBox = host.head.itemBox;
	click.resources = host.head.resources;
	click.militia = host.head.militiaTakes;
	click.sells = host.head.priceDivisor != 0;
	click.movers = IsShowMoveItem() != FALSE;
	const CoopClientMapDeed deed = PlanCoopClientPoolClick(click);
	const std::uint16_t item = pile ? pile->told.item.item : std::uint16_t{0};
	switch (deed.act)
	{
		case Act::None: case Act::Fit: case Act::Menu: break;
		case Act::Tell: Tell(host, deed.words); break;
		case Act::EndZoom: CancelInventoryZoomInput(TRUE); host.stale = true; break;
		case Act::Zoom: host.zoomAt = slot; break;
		case Act::Close: ClosePool(host); break;
		case Act::Lift: Lift(host, here, deed.count); break;
		case Act::PutBack: DropHand(host); break;
		case Act::Shift:
			host.places.move(host.hand.place.handle, place);
			DropHand(host);
			host.listStale = true;
			break;
		case Act::Exchange:
			host.places.move(host.hand.place.handle, place);
			DropHand(host);
			Lift(host, here, 0);
			host.listStale = true;
			break;
		case Act::Place: case Act::Merge:
		{
			const bool there = pile && click.there != 0;
			const auto order = MoveOrder(host, CoopItemPlace::InSector(there ? handle : 0), there ? item : std::uint16_t{0}, deed.act == Act::Merge);
			if (SendMove(host, order, true) && deed.act == Act::Place && !click.sameItem) host.places.wish(place);
			break;
		}
		case Act::Across:
		{
			CoopSession::CoopItemMoveOrder order;
			order.sector = host.sector;
			order.merc = host.view.merc;
			order.from = here;
			order.item = item;
			order.count = deed.count;
			order.to = CoopItemPlace::OnMerc(host.view.merc);
			(void)SendMove(host, order, false);
			break;
		}
		case Act::Discard: (void)Send(host, Orders::Discard, CoopSession::WriteCoopItemScopeOrder(Scope(host, here, item, deed.scope))); break;
		case Act::Sell: (void)Send(host, Orders::Sell, CoopSession::WriteCoopItemScopeOrder(Scope(host, here, item, deed.scope))); break;
		case Act::Convert: (void)Send(host, Orders::Convert, CoopSession::WriteCoopItemScopeOrder(Scope(host, here, item, deed.scope))); break;
		case Act::MarkMilitia: case Act::MarkMovers:
			(void)Send(host, Orders::Mark, CoopSession::WriteCoopPoolMarkOrder({host.sector, handle, item, deed.act == Act::MarkMovers}));
			break;
		case Act::Unload:
			(void)Send(host, Orders::Unload, CoopSession::WriteCoopItemUseOrder({host.sector, host.view.merc, here, item, 0}), true, host.view.merc);
			break;
		case Act::Box: OpenBox(host, here, keys.ctrl); break;
	}
}

void SlotClick(Host& host, std::uint8_t slot, bool right, const CoopClientMapKeys& keys)
{
	TacticalActor* const merc = Soldier(host);
	if (!merc || slot >= merc->inventory().size()) return;
	const TacticalEntityId who = host.view.merc;
	const CoopItemPlace here = CoopItemPlace::InSlot(who, slot);
	const CoopItem* const record = PocketOf(who, slot);
	OBJECTTYPE& object = merc->inventory()[slot];
	const bool own = record && FromHand(host, here);
	CoopClientSlotClick click;
	click.right = right;
	click.keys = keys;
	click.there = record ? record->count() - (own ? host.hand.count : 0) : 0;
	click.gunLoaded = record && GunLoaded(object);
	click.held = host.hand.count;
	click.ownPlace = own;
	click.mine = CoopClientMapMine(who);
	click.robotWeapon = AM_A_ROBOT(merc) && slot == HANDPOS;
	click.battle = host.known && host.head.battle && Here(host, merc);
	// createPopupForPocket.
	click.menu = !record && host.pool && host.known && !host.head.battle && Here(host, merc) && !IsVehicle(merc) && !AM_A_ROBOT(merc) &&
		gGameSettings.fOptions[TOPTION_ENABLE_INVENTORY_POPUPS] != FALSE && CanPlayerUseSectorInventory(merc);
	if (host.hand.any() && click.there != 0)
	{
		click.attaches = ValidAttachment(host.hand.item, &object) != FALSE;
		click.merges = !click.attaches && (slot == HANDPOS || slot == SECONDHANDPOS || slot == HELMETPOS || slot == VESTPOS ||
			slot == LEGPOS) && ValidMerge(host.hand.item, object.usItem) != FALSE;
	}
	const CoopClientMapDeed deed = PlanCoopClientSlotClick(click);
	switch (deed.act)
	{
		case Act::Tell: Tell(host, deed.words); break;
		case Act::Lift: Lift(host, here, deed.count); break;
		case Act::PutBack: DropHand(host); break;
		case Act::Box: OpenBox(host, here, keys.ctrl); break;
		case Act::Menu: OpenMenu(host, *merc, slot, keys.ctrl); break;
		case Act::Unload:
			(void)Send(host, Orders::Unload, CoopSession::WriteCoopItemUseOrder({host.sector, who, here, record->item, 0}), true, who);
			break;
		case Act::Fit:
			if (click.attaches) OpenBox(host, here, true);
			else
			{
				FeedBox(host);
				(void)OfferCoopClientItemBox(who, slot);
			}
			break;
		case Act::Place: case Act::Merge:
			(void)SendMove(host, MoveOrder(host, here, click.there ? record->item : std::uint16_t{0}, deed.act == Act::Merge), true);
			break;
		case Act::Across:
		{
			// Stock's Ctrl+click drops into the sector, whose inventory opens for it.
			const CoopPoolSector sector = SectorOf(merc);
			if (host.pool && host.sector != sector) ClosePool(host);
			if (!host.pool && !OpenPool(host, sector)) break;
			CoopSession::CoopItemMoveOrder order;
			order.sector = sector;
			order.merc = who;
			order.from = here;
			order.item = record->item;
			order.count = deed.count;
			order.to = CoopItemPlace::InSector();
			if (host.known) (void)SendMove(host, order, false);
			else host.later = [order](Host& now) { (void)SendMove(now, order, false); };
			break;
		}
		default: break;
	}
}

void SetFilter(Host& host, std::uint32_t filter)
{
	guiMapInventoryFilter = filter;
	SortPlaces(host);
	HandleSetFilterButtons();
}

void Tidy(Host& host, CoopPoolTool tool)
{
	if (host.known) (void)Send(host, Orders::Tidy, CoopSession::WriteCoopPoolToolOrder({host.sector, host.view.merc, tool, guiMapInventoryFilter}));
}

void Page(Host& host, int by)
{
	const INT32 page = iCurrentInventoryPoolPage + by;
	if (page < 0 || page > iLastInventoryPoolPage) return;
	iCurrentInventoryPoolPage = page;
	host.stale = true;
}

// Stock's checks before it lists the gear templates, and before it uses one.
bool MayEquip(const Host& host)
{
	const TacticalActor* const merc = Soldier(host);
	const wchar_t* words = nullptr;
	if (!merc || SectorOf(merc) != host.sector) words = host.words.gearElsewhere;
	else if (host.head.battle) words = host.words.gearBattle;
	else if (!CoopClientMapMine(host.view.merc)) words = host.words.notThatMerc;
	if (words) TellCoopClientMapBox(words);
	return !words;
}

// A file of this computer; what the merc has is copied from the server's record.
void SaveGear(const Host& host, std::wstring name)
{
	TacticalActor* const merc = Soldier(host);
	if (!merc) return;
	try { WriteEquipmentTemplate(merc, name.data()); }
	catch (...) { std::fprintf(stderr, "[co-op client] a gear template could not be written\n"); }
}

void EquipFrom(Host& host, const std::string& file)
{
	if (!host.known || host.hand.any() || !MayEquip(host)) return;
	std::vector<GEAR_NODE> gear;
	try { gear = LoadEquipmentTemplate(file); }
	catch (...)
	{
		std::fprintf(stderr, "[co-op client] a gear template could not be read\n");
		return;
	}
	CoopSession::CoopGearOrder order;
	order.sector = host.sector;
	order.merc = host.view.merc;
	for (const GEAR_NODE& node : gear)
		if (node.slot >= 0) order.pieces.push_back({static_cast<std::uint8_t>(node.slot), node.item, node.ammoitem, node.attachments});
	if (order.pieces.size() > CoopSession::MaximumCoopGearPieces) order.pieces.resize(CoopSession::MaximumCoopGearPieces);
	// Of a file longer than any merc's things only the beginning counts.
	while (!order.pieces.empty() && CoopSession::WriteCoopGearOrder(order).bytes().size() > CoopSession::MaximumCoopBookOrderBytes) order.pieces.pop_back();
	(void)Send(host, Orders::Gear, CoopSession::WriteCoopGearOrder(order));
}

void PoolButtonClick(Host& host, int which, bool right)
{
	const GUI_BUTTON* const button = ButtonOf(PoolButton(which));
	if (!button || !(button->uiFlags & BUTTON_ENABLED)) return;
	if (which < 2)
	{
		if (!right) Page(host, which == 0 ? 1 : -1);
	}
	else if (which == ZoomButton)
	{
		if (right) return;
		host.stale = true;
		if (fWaitingForZoomInput) CancelInventoryZoomInput(TRUE);
		else if (!fMapInventoryZoom) fWaitingForZoomInput = TRUE;
		else
		{
			const INT32 first = iCurrentInventoryPoolPage * MAP_INVENTORY_POOL_SLOT_COUNT;
			HandleMapInventoryUnzoom(static_cast<UINT32>(first / GetInventorySlotCount(FALSE)));
			QuietPool();
			host.listStale = true;
		}
	}
	else if (which < FirstFilterButton)
	{
		const int tool = which - FirstSortButton;
		if (tool == 0) { if (!right) Tidy(host, CoopPoolTool::StackAndMerge); }
		else if (tool == 1) Tidy(host, right ? CoopPoolTool::AmmoToBoxes : CoopPoolTool::AmmoToCrates);
		else if (tool == 2) Tidy(host, right ? CoopPoolTool::EmptyPacks : CoopPoolTool::SeparateAttachments);
		else if (!right) Tidy(host, CoopPoolTool::EjectAmmo);
	}
	else if (which == SaveGearButton) { if (!right) (void)host.gear.ask(); }
	else if (which == LoadGearButton) { if (!right && MayEquip(host)) (void)host.gear.open(); }
	else if (which < DoneButton)
	{
		const int filter = which - FirstFilterButton;
		if (filter == 0) SetFilter(host, right ? 0u : static_cast<std::uint32_t>(IC_MAPFILTER_ALL));
		else if (filter <= 8)
		{
			const auto mask = static_cast<std::uint32_t>(button->UserData[1]);
			SetFilter(host, right ? mask : guiMapInventoryFilter ^ mask);
		}
		else if (filter == 9 && !right)
		{
			ToggleShowMoveItem();
			HandleSetFilterButtons();
			host.stale = true;
		}
	}
	else if (!right)
	{
		if (CoopClientItemBoxOpen()) TellCoopClientMapBox(host.words.boxOpen);
		else ClosePool(host);
	}
}

void ApplyToBody(Host& host)
{
	const TacticalActor* const merc = Soldier(host);
	if (!host.hand.any() || !merc || merc->vitals().health() < CONSCIOUSNESS) return;
	const TacticalEntityId giver = host.hand.place.kind == CoopItemPlaceKind::Slot ? host.hand.place.merc : TacticalEntityId{};
	(void)Send(host, Orders::Apply, CoopSession::WriteCoopItemUseOrder({host.sector, host.view.merc, host.hand.place, host.hand.item, host.hand.count}),
		true, host.view.merc, giver);
}

// A press let go over the place it began on.
void Click(Host& host, const Spot& spot, bool right, const CoopClientMapKeys& keys)
{
	switch (spot.what)
	{
		case What::PoolSlot: PoolClick(host, spot.which, right, keys); break;
		case What::PoolButton: PoolButtonClick(host, spot.which, right); break;
		case What::MercSlot: SlotClick(host, static_cast<std::uint8_t>(spot.which), right, keys); break;
		case What::Trash: if (!right && host.hand.any()) Ask(host, Asks::Trash); break;
		case What::MercDone: if (!right && !host.hand.any()) CloseMerc(host); break;
		case What::KeyRing: if (!right) (void)OpenCoopClientKeyRing(host.view.merc, CoopClientItemBoxScreen::Map); break;
		default: break;
	}
}

bool HandleMouse(Host& host, const InputAtom& event)
{
	const std::uint16_t kind = event.usEvent;
	const auto x = static_cast<std::int32_t>(_EvMouseX(&event)), y = static_cast<std::int32_t>(_EvMouseY(&event));
	if (host.menu)
	{
		// Stock's menu has the whole screen: a click beside it closes it.
		if (kind == LEFT_BUTTON_DOWN || kind == LEFT_BUTTON_UP || kind == RIGHT_BUTTON_DOWN || kind == RIGHT_BUTTON_UP) RunMenuMouse(host, kind, x, y);
		return kind != KEY_UP;
	}
	if (kind == MOUSE_WHEEL_UP || kind == MOUSE_WHEEL_DOWN)
	{
		if (!host.pool || !In(PoolRect(), x, y)) return false;
		const bool back = (kind == MOUSE_WHEEL_UP) != (gGameSettings.fOptions[TOPTION_INVERT_WHEEL] != FALSE);
		Page(host, back ? -1 : 1);
		return true;
	}
	const bool left = kind == LEFT_BUTTON_DOWN || kind == LEFT_BUTTON_UP, right = kind == RIGHT_BUTTON_DOWN || kind == RIGHT_BUTTON_UP;
	if (!left && !right) return CoopClientMapInventoryCovers(x, y) && kind != KEY_DOWN && kind != KEY_UP && kind != KEY_REPEAT;
	const bool down = kind == LEFT_BUTTON_DOWN || kind == RIGHT_BUTTON_DOWN;
	if (CoopClientItemBoxOpen() && (host.boxMouse || CoopClientItemBoxTakes(x, y)))
	{
		host.boxMouse = down;
		RunBoxMouse(kind, x, y);
		ServeBox(host);
		return true;
	}
	const Spot spot = SpotAt(host, x, y);
	Spot& pressed = left ? host.leftDown : host.rightDown;
	if (down)
	{
		pressed = spot;
		if (left && spot.what == What::Body) ApplyToBody(host);
		return spot.what != What::Nothing;
	}
	const Spot before = std::exchange(pressed, Spot{});
	if (spot.what != What::Nothing && spot == before) Click(host, spot, right, KeysNow(event));
	return spot.what != What::Nothing || before.what != What::Nothing;
}

void SendAll(Host& host, CoopSession::CoopAllItems what)
{
	(void)Send(host, Orders::All, CoopSession::WriteCoopAllItemsOrder({host.sector, host.view.merc, what}));
}

// W and E: with the selected merc in the sector both inventories open for it.
void MoveAll(Host& host, CoopSession::CoopAllItems what)
{
	const CoopPoolSector sector = host.sector.any() ? host.sector : host.view.sector;
	const TacticalActor* const merc = Soldier(host);
	if (!merc || !sector.any() || SectorOf(merc) != sector || !Accessible(host.view.merc)) return;
	if (!host.pool && !OpenPool(host, sector)) return;
	(void)OpenMerc(host);
	if (host.known) SendAll(host, what);
	else host.later = [what](Host& now) { SendAll(now, what); };
}

void Hands(Host& host, CoopSession::CoopHandsKey key)
{
	if (!host.merc || !Soldier(host)) return;
	(void)Send(host, Orders::Hands, CoopSession::WriteCoopHandsOrder({host.view.merc, key}));
}

bool HandleKey(Host& host, const InputAtom& event)
{
	const bool shift = (event.usKeyState & SHIFT_DOWN) != 0, ctrl = (event.usKeyState & CTRL_DOWN) != 0, alt = (event.usKeyState & ALT_DOWN) != 0;
	(void)shift;
	const UINT32 key = event.usParam;
	if (host.pool && (key == ',' || key == '.') && !ctrl && !alt)
	{
		Page(host, key == ',' ? -1 : 1);
		return true;
	}
	if (event.usEvent != KEY_DOWN) return false;
	using All = CoopSession::CoopAllItems;
	using Key = CoopSession::CoopHandsKey;
	const bool open = CoopClientItemBoxOpen();
	if (host.menu)
	{
		CloseMenu(host);
		if (key == ESC) return true;
	}
	switch (key)
	{
		case ESC:
			if (host.hand.any()) return true;
			if (host.pool) { ClosePool(host); return true; }
			if (host.merc && !host.wide) { CloseMerc(host); return true; }
			return false;
		case ENTER: case '`':
			if (alt || ctrl) return false;
			Toggle(host);
			return true;
		case 'u':
			if (alt || ctrl) return false;
			if (!host.pool) (void)OpenPool(host, host.view.sector);
			return true;
		case 'E': MoveAll(host, ctrl ? All::TakeAll : alt ? All::DropPack : All::DropPockets); return true;
		case 'W':
			if (alt) return false;
			MoveAll(host, All::DropAll);
			return true;
		case 'H': Hands(host, Key::SwapHands); return host.merc;
		case 'K': if (UsingNewInventorySystem()) Hands(host, alt ? Key::Knife : ctrl ? Key::Sidearm : Key::Sling); return host.merc;
		case 'N': Hands(host, Key::Goggles); return host.merc;
		case 'S':
			if (!ctrl) return false;
			if (open || !gGameExternalOptions.fSellAll || (!host.pool && !OpenPool(host, host.view.sector))) return true;
			Ask(host, Asks::SellAll);
			return true;
		case 'D': case DEL:
			if (ctrl && host.pool && !open && !host.hand.any()) Ask(host, Asks::DeleteAll);
			return host.pool || (key == 'D' && ctrl);
		// Stock's keys for the map's layers and levels rest while the map is covered.
		case 't': case 'w': case 'm': case 'z': case 'a': case 'i': case 'q': case 'r': case 'd': case INSERT:
			return host.pool && !alt && !ctrl;
		default: return false;
	}
}

void Answer(Host& host, bool yes)
{
	const Asks question = std::exchange(host.asks, Asks::Nothing);
	host.boxPressed = -1;
	if (!yes) return;
	if (question == Asks::Trash)
	{
		if (!host.hand.any()) return;
		const CoopItem* const there = RecordAt(host, host.hand.place);
		const bool all = there && there->count() == host.hand.count;
		(void)Send(host, Orders::Discard, CoopSession::WriteCoopItemScopeOrder(Scope(host, host.hand.place, host.hand.item,
			all ? CoopItemScope::Stack : CoopItemScope::Some, host.hand.count)), true, host.view.merc);
		return;
	}
	const std::uint16_t kind = question == Asks::SellAll ? Orders::Sell : Orders::Discard;
	const auto all = [kind](Host& now) {
		(void)Send(now, kind, CoopSession::WriteCoopItemScopeOrder(Scope(now, CoopItemPlace{}, 0, CoopItemScope::Everything)));
	};
	if (host.known) all(host);
	else host.later = all;
}

void HandleQuestion(Host& host, const InputAtom& event)
{
	if (event.usEvent == KEY_DOWN)
	{
		if (event.usParam == ENTER || event.usParam == 'y') Answer(host, true);
		else if (event.usParam == ESC || event.usParam == 'n') Answer(host, false);
		return;
	}
	if (event.usEvent != LEFT_BUTTON_DOWN && event.usEvent != LEFT_BUTTON_UP) return;
	const std::int32_t button = host.box.buttonAt(static_cast<std::int32_t>(_EvMouseX(&event)), static_cast<std::int32_t>(_EvMouseY(&event)));
	if (event.usEvent == LEFT_BUTTON_DOWN)
	{
		host.boxPressed = button;
		return;
	}
	if (const std::int32_t pressed = std::exchange(host.boxPressed, -1); button >= 0 && button == pressed) Answer(host, button == 0);
}

template <typename Copy>
bool EachRow(UINT32 surface, const Rect& place, Copy copy) noexcept
{
	UINT32 pitch = 0;
	UINT8* const buffer = LockVideoSurface(surface, &pitch);
	if (!buffer) return false;
	for (INT32 row = 0; row < place.height; ++row)
		copy(reinterpret_cast<PIXEL*>(buffer + static_cast<std::size_t>(place.y + row) * pitch) + place.x,
			static_cast<std::ptrdiff_t>(row) * place.width);
	UnLockVideoSurface(surface);
	return true;
}
bool Keep(std::vector<PIXEL>& kept, UINT32 surface, const Rect& place)
{
	if (place.width <= 0 || place.height <= 0) return false;
	kept.resize(static_cast<std::size_t>(place.width) * static_cast<std::size_t>(place.height));
	return EachRow(surface, place, [&](const PIXEL* row, std::ptrdiff_t at) { std::copy(row, row + place.width, kept.begin() + at); });
}
bool PutBack(const std::vector<PIXEL>& kept, UINT32 surface, const Rect& place) noexcept
{
	if (kept.size() != static_cast<std::size_t>(place.width) * static_cast<std::size_t>(place.height)) return false;
	return EachRow(surface, place, [&](PIXEL* row, std::ptrdiff_t at) {
		std::copy(kept.begin() + at, kept.begin() + at + place.width, row);
	});
}

// What stock's drawing asks its globals for, only while it draws: the item on the cursor,
// and the place it was lifted from without it.
class Drawing
{
public:
	explicit Drawing(Host& host)
		: pointer_(gpItemPointer), cursor_(gMPanelRegion.Cursor), sells_(gGameExternalOptions.fSellAll),
		  price_(gGameExternalOptions.iPriceModifier), resources_(gGameExternalOptions.fMilitiaResources),
		  militia_(gGameExternalOptions.fMilitiaUseSectorInventory)
	{
		gfKeepSameFastHelpText = TRUE;
		if (host.hand.any())
		{
			gpItemPointer = &host.held;
			gMPanelRegion.Cursor = EXTERN_CURSOR;
			TacticalActor* const merc = host.hand.place.kind == CoopItemPlaceKind::Slot ? CoopClientMapPerson(host.hand.place.merc) : nullptr;
			if (merc && host.hand.place.slot < merc->inventory().size())
			{
				slot_ = &merc->inventory()[host.hand.place.slot];
				rest_ = &host.rest;
				std::swap(*slot_, *rest_);
			}
		}
		else gpItemPointer = nullptr;
		if (!host.pool || !host.known) return;
		gGameExternalOptions.fSellAll = host.head.priceDivisor != 0;
		gGameExternalOptions.iPriceModifier = static_cast<INT16>((std::max)(host.head.priceDivisor, std::uint16_t{1}));
		gGameExternalOptions.fMilitiaResources = host.head.resources || (resources_ && host.head.militiaTakes);
		gGameExternalOptions.fMilitiaUseSectorInventory = host.head.militiaTakes;
	}
	~Drawing()
	{
		if (slot_) std::swap(*slot_, *rest_);
		gfKeepSameFastHelpText = FALSE;
		gpItemPointer = pointer_;
		gMPanelRegion.Cursor = cursor_;
		gGameExternalOptions.fSellAll = sells_;
		gGameExternalOptions.iPriceModifier = price_;
		gGameExternalOptions.fMilitiaResources = resources_;
		gGameExternalOptions.fMilitiaUseSectorInventory = militia_;
	}
	Drawing(const Drawing&) = delete;
	Drawing& operator=(const Drawing&) = delete;

private:
	OBJECTTYPE* pointer_;
	decltype(MOUSE_REGION::Cursor) cursor_;
	decltype(GAME_EXTERNAL_OPTIONS::fSellAll) sells_;
	decltype(GAME_EXTERNAL_OPTIONS::iPriceModifier) price_;
	decltype(GAME_EXTERNAL_OPTIONS::fMilitiaResources) resources_;
	decltype(GAME_EXTERNAL_OPTIONS::fMilitiaUseSectorInventory) militia_;
	OBJECTTYPE* slot_ = nullptr;
	OBJECTTYPE* rest_ = nullptr;
};

void FillList(Host& host)
{
	std::vector<WORLDITEM>& list = pInventoryPoolList;
	list.clear();
	list.resize(host.places.size());
	for (std::size_t at = 0; at < list.size(); ++at)
	{
		const std::uint32_t handle = host.places.at(at);
		const Pile* const pile = PileOf(host, handle);
		if (!pile) continue;
		const bool lifted = FromHand(host, CoopItemPlace::InSector(handle));
		if (lifted && !host.rest.exists()) continue;
		WORLDITEM& item = list[at];
		item.fExists = TRUE;
		item.bVisible = TRUE;
		item.usFlags = pile->told.flags;
		item.sGridNo = static_cast<INT32>((std::min)(pile->told.gridNo, static_cast<std::uint32_t>(WORLD_MAX)));
		item.object = lifted ? host.rest : pile->object;
	}
	giDesiredNumMapInventorySlots = -1;
	// Stock makes one page for nothing, and would look for the page shown before in it.
	if (list.empty()) iCurrentInventoryPoolPage = 0;
	host.listStale = false;
}

// Stock lights what belongs together: what the item under the mouse or on the cursor is
// for, in both inventories, and hatches the pockets it does not go into.
void Light(Host& host, const Spot& over)
{
	ResetCompatibleItemArray();
	if (host.pool) ResetMapSectorInventoryPoolHighLights();
	iCurrentlyHighLightedItem = -1;
	TacticalActor* const merc = Soldier(host);
	if (!merc || (!host.merc && !host.pool)) return;
	(void)InternalHandleCompatibleAmmoUI(merc, nullptr, FALSE);
	ReevaluateItemHatches(merc, FALSE);
	const INT32 first = iCurrentInventoryPoolPage * MAP_INVENTORY_POOL_SLOT_COUNT;
	if (host.hand.any())
	{
		(void)InternalHandleCompatibleAmmoUI(merc, &host.held, TRUE);
		if (host.pool) (void)HandleCompatibleAmmoUIForMapInventory(merc, 0, first, TRUE, FALSE);
	}
	else if (over.what == What::MercSlot && merc->inventory()[over.which].exists())
	{
		(void)HandleCompatibleAmmoUI(merc, static_cast<INT8>(over.which), TRUE);
		if (host.pool) (void)HandleCompatibleAmmoUIForMapInventory(merc, over.which, first, TRUE, TRUE);
	}
	else if (over.what == What::PoolSlot && pInventoryPoolList[static_cast<std::size_t>(first + over.which)].object.exists())
	{
		iCurrentlyHighLightedItem = over.which;
		(void)HandleCompatibleAmmoUIForMapScreen(merc, first + over.which, TRUE, FALSE);
		(void)HandleCompatibleAmmoUIForMapInventory(merc, over.which, first, TRUE, FALSE);
	}
}

// The items of the page a click would zoom in on.
void LightZoom(const Spot& over)
{
	const INT32 zoomed = GetInventorySlotCount(TRUE), first = iCurrentInventoryPoolPage * MAP_INVENTORY_POOL_SLOT_COUNT;
	const bool lit = fWaitingForZoomInput && over.what == What::PoolSlot && zoomed > 0;
	const INT32 page = lit ? (first + over.which) / zoomed : -1;
	for (INT32 slot = 0; slot < MAP_INVENTORY_POOL_SLOT_COUNT; ++slot)
		gfMapInventoryItemToZoom[slot] = lit && (first + slot) / zoomed == page ? TRUE : FALSE;
}

void Paint(Host& host, const Spot& over)
{
	const Drawing drawing(host);
	SetFontShadow(DEFAULT_SHADOW);
	if (host.pool)
	{
		sSelMapX = host.sector.x;
		sSelMapY = host.sector.y;
		iCurrentMapSectorZ = host.sector.z;
		if (host.listStale) FillList(host);
		ResizeInventoryList();
		LightZoom(over);
	}
	Light(host, over);
	if (host.merc)
	{
		// The panel lies over what the Screen has there.
		const Rect rect = MercRect();
		(void)(Keep(host.mercKept, FRAME_BUFFER, rect) && PutBack(host.mercKept, guiSAVEBUFFER, rect));
		fCharacterInfoPanelDirty = TRUE;
		BltCharInvPanel();
		CoopClientMapCharacterDirty();
		(void)Keep(host.mercKept, guiSAVEBUFFER, rect);
		QuietMerc();
	}
	if (host.pool)
	{
		// Stock copies more to the frame than it drew.
		const Rect rect = PoolRect();
		const Rect all{rect.x, rect.y, SCREEN_WIDTH - rect.x, SCREEN_HEIGHT - rect.y};
		(void)Keep(host.under, FRAME_BUFFER, all);
		fShowMapInventoryPool = bSelectedInfoChar >= 0 ? TRUE : FALSE;
		BlitInventoryPoolGraphic();
		fShowMapInventoryPool = TRUE;
		(void)PutBack(host.under, FRAME_BUFFER, all);
		(void)Keep(host.poolKept, guiSAVEBUFFER, rect);
		HandleSetFilterButtons();
	}
	host.stale = false;
}

void DrawOneButton(INT32 number, bool enabled, bool pressed)
{
	GUI_BUTTON* const button = ButtonOf(number);
	if (!button) return;
	if (enabled) EnableButton(number); else DisableButton(number);
	if (enabled && pressed) button->uiFlags |= BUTTON_CLICKED_ON;
	else button->uiFlags &= ~BUTTON_CLICKED_ON;
	// Stock draws none whose place does not take the mouse.
	button->Area.uiFlags |= MSYS_REGION_ENABLED;
	DrawButton(number);
	MSYS_DisableRegion(&button->Area);
}

void DrawButtons(const Host& host, const Spot& over)
{
	const auto down = [&](const Spot& spot) { return over == spot && (host.leftDown == spot || host.rightDown == spot); };
	if (host.pool)
	{
		TacticalActor* const merc = Soldier(host);
		const bool free = !host.hand.any(), tools = free && host.known && !host.head.battle && Here(host, merc) &&
			CanPlayerUseSectorInventory(merc) && CoopClientMapMine(host.view.merc);
		for (std::size_t at = 0; at < PoolButtons; ++at)
		{
			const int which = static_cast<int>(at);
			bool enabled = true, pressed = down({What::PoolButton, which});
			if (which == 0) enabled = iCurrentInventoryPoolPage < iLastInventoryPoolPage;
			else if (which == 1) enabled = iCurrentInventoryPoolPage > 0;
			else if (which == ZoomButton) pressed = pressed || fWaitingForZoomInput || fMapInventoryZoom;
			else if (which < FirstFilterButton) enabled = tools;
			else if (which == DoneButton) enabled = free;
			else if (which > FirstFilterButton && which < FirstFilterButton + 10)
			{
				const GUI_BUTTON* const button = ButtonOf(PoolButton(which));
				pressed = button && (button->uiFlags & BUTTON_CLICKED_ON) != 0;
			}
			else if (which == SaveGearButton || which == LoadGearButton) enabled = free && merc;
			DrawOneButton(PoolButton(which), enabled, pressed);
		}
	}
	if (host.merc && !host.wide) DrawOneButton(giMapInvDoneButton, true, down({What::MercDone, 0}));
}

// GlowTrashCan.
void DrawTrashGlow(Host& host, const Spot& over)
{
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	if (!host.merc || !host.hand.any() || over.what != What::Trash) { host.trashSince = now; return; }
	UINT32 pitch = 0;
	UINT8* const buffer = LockVideoSurface(FRAME_BUFFER, &pitch);
	if (!buffer) return;
	SetClippingRegionAndImageWidth(pitch, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
	RectangleDraw(TRUE, gTrashCanRegion.RegionTopLeftX, gTrashCanRegion.RegionTopLeftY, gTrashCanRegion.RegionBottomRightX,
		gTrashCanRegion.RegionBottomRightY,
		Get16BPPColor(FROMRGB(static_cast<UINT8>(25 * CoopClientMapGlowShade(now - host.trashSince)), 0, 0)), buffer);
	UnLockVideoSurface(FRAME_BUFFER);
}

// Where the item under the mouse lies, on the sector's radar picture (RenderRadarScreen),
// changing its colour as HandleFlashForHighLightedItem does.
void DrawOnRadar(const Host& host)
{
	if (!host.pool || iCurrentlyHighLightedItem < 0) return;
	const auto at = static_cast<std::size_t>(iCurrentInventoryPoolPage) * static_cast<std::size_t>(MAP_INVENTORY_POOL_SLOT_COUNT) +
		static_cast<std::size_t>(iCurrentlyHighLightedItem);
	if (at >= pInventoryPoolList.size()) return;
	const WORLDITEM& item = pInventoryPoolList[at];
	if (!item.object.exists() || item.sGridNo <= 0 || item.sGridNo >= WORLD_MAX) return;
	INT16 x = 0, y = 0, left = 0, top = 0;
	ConvertGridNoToXY(item.sGridNo, &x, &y);
	GetWorldXYAbsoluteScreenXY(x, y, &left, &top);
	left = static_cast<INT16>(static_cast<INT16>(left * gdScaleX) + RADAR_WINDOW_STRAT_X);
	top = static_cast<INT16>(static_cast<INT16>(top * gdScaleY) + RADAR_WINDOW_STRAT_Y);
	UINT32 pitch = 0;
	UINT8* const buffer = LockVideoSurface(FRAME_BUFFER, &pitch);
	if (!buffer) return;
	SetClippingRegionAndImageWidth(pitch, RADAR_WINDOW_STRAT_X, RADAR_WINDOW_STRAT_Y, RADAR_WINDOW_STRAT_X + RADAR_WINDOW_WIDTH - 1,
		RADAR_WINDOW_STRAT_Y + RADAR_WINDOW_HEIGHT - 1);
	const bool green = FullEngineCoopClientMessageClock() / 200 % 2 != 0;
	RectangleDraw(TRUE, left, top, left + 1, top + 1, Get16BPPColor(green ? FROMRGB(0, 255, 0) : FROMRGB(255, 255, 255)), buffer);
	SetClippingRegionAndImageWidth(pitch, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
	UnLockVideoSurface(FRAME_BUFFER);
}

// The item's box, and stock's buttons in it: nobody else draws those on the map.
void DrawBox()
{
	if (!CoopClientItemBoxOpen()) return;
	DrawCoopClientItemBox(true);
	for (std::size_t number = 0; number < ButtonList.size(); ++number)
	{
		const GUI_BUTTON* const button = ButtonList[number];
		if (button && (button->Area.uiFlags & MSYS_REGION_ENABLED) != 0 && InItemDescriptionBox() &&
			CoopClientItemBoxTakes((button->Area.RegionTopLeftX + button->Area.RegionBottomRightX) / 2,
				(button->Area.RegionTopLeftY + button->Area.RegionBottomRightY) / 2))
			DrawButton(static_cast<INT32>(number));
	}
}

const MOUSE_REGION* RegionOf(const Host& host, const Spot& spot) noexcept
{
	const auto button = [](INT32 number) -> const MOUSE_REGION* {
		const GUI_BUTTON* const found = ButtonOf(number);
		return found ? &found->Area : nullptr;
	};
	switch (spot.what)
	{
		case What::PoolSlot: return &MapInventoryPoolSlots[spot.which];
		case What::PoolButton: return button(PoolButton(spot.which));
		case What::MercSlot: return &gSMInvRegion[spot.which];
		case What::Trash: return &gTrashCanRegion;
		case What::MercDone: return button(giMapInvDoneButton);
		case What::KeyRing: return &gKeyRingPanel;
		case What::Weight: return &gMapMercWeightRegion;
		case What::Camouflage: return &gMapMercCamoRegion;
		case What::Body: return &gSMInvCamoRegion;
		default: return nullptr;
	}
	(void)host;
}

void DrawTip(Host& host, const Spot& over)
{
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	if (CoopClientItemBoxOpen() && CoopClientItemBoxTakes(host.view.mouseX, host.view.mouseY))
	{
		(void)host.tip.over(-1, now, 0);
		if (!host.view.mouseElsewhere) RenderButtonsFastHelp();
		return;
	}
	const MOUSE_REGION* const region = host.leftDown.what == What::Nothing && host.rightDown.what == What::Nothing ? RegionOf(host, over) : nullptr;
	const bool words = region && region->FastHelpText && region->FastHelpText[0];
	if (!host.tip.over(words ? static_cast<std::int32_t>(over.what) * 1000 + over.which : -1, now,
			static_cast<std::uint64_t>((std::max)(gsFastHelpDelay, INT16{0})))) return;
	// Stock hangs it on a region; on a copy nothing of it stays there.
	MOUSE_REGION tip = *region;
	tip.uiFlags |= MSYS_FASTHELP | MSYS_GOT_BACKGROUND;
	DisplayFastHelp(&tip);
}

void Zoom(Host& host)
{
	const int slot = std::exchange(host.zoomAt, -1);
	if (slot < 0 || !host.pool || fMapInventoryZoom || !fWaitingForZoomInput) return;
	const INT32 zoomed = GetInventorySlotCount(TRUE);
	if (zoomed <= 0) return;
	const INT32 page = (iCurrentInventoryPoolPage * MAP_INVENTORY_POOL_SLOT_COUNT + slot) / zoomed;
	CancelInventoryZoomInput(FALSE);
	giDesiredNumMapInventorySlots = (std::max)((page + 1) * zoomed, static_cast<INT32>(pInventoryPoolList.size() / zoomed + 1) * zoomed);
	{
		const Drawing drawing(host);
		HandleMapInventoryZoom(static_cast<UINT32>(page), slot);
	}
	QuietPool();
	host.listStale = host.stale = true;
}

std::uint64_t Bits(bool a, bool b, bool c, bool d) noexcept { return (a ? 1u : 0u) | (b ? 2u : 0u) | (c ? 4u : 0u) | (d ? 8u : 0u); }

void Draw(Host& host)
{
	if (!host.pool && !host.merc) return;
	const auto shown = OverrideCurrentScreen(MAP_SCREEN);
	// The frames of another screen lay between.
	if (host.frame + 1 != guiGameCycleCounter) host.stale = true;
	host.frame = guiGameCycleCounter;
	const bool away = host.view.mouseElsewhere || host.menu || host.asks != Asks::Nothing || CoopClientItemBoxAsks() || host.gear.asks() ||
		host.gear.covers(host.view.mouseX, host.view.mouseY) ||
		(CoopClientItemBoxOpen() && CoopClientItemBoxTakes(host.view.mouseX, host.view.mouseY));
	const Spot over = away ? Spot{} : SpotAt(host, host.view.mouseX, host.view.mouseY);
	const bool lights = over.what == What::PoolSlot || over.what == What::MercSlot;
	const std::array<std::uint64_t, 6> look{lights ? static_cast<std::uint64_t>(over.what) * 1000 + static_cast<std::uint64_t>(over.which) : 0,
		host.handChanges, static_cast<std::uint64_t>(iCurrentInventoryPoolPage),
		Bits(host.pool && _KeyDown(ALT), host.pool && _KeyDown(ALT) && _KeyDown(SHIFT), fWaitingForZoomInput != FALSE, fMapInventoryZoom != FALSE),
		Bits(host.pool, host.merc, host.known, InKeyRingPopup() != FALSE), Book.changes(CoopBookChapter::MercItems)};
	if (host.stale || host.listStale || host.view.changed || look != host.look) Paint(host, over);
	host.look = look;
	if (host.merc && PutBack(host.mercKept, guiSAVEBUFFER, MercRect())) (void)PutBack(host.mercKept, FRAME_BUFFER, MercRect());
	if (host.pool && PutBack(host.poolKept, guiSAVEBUFFER, PoolRect())) (void)PutBack(host.poolKept, FRAME_BUFFER, PoolRect());
	DrawButtons(host, over);
	DrawTrashGlow(host, over);
	DrawOnRadar(host);
	DrawBox();
	if (host.menu)
	{
		MarkAllBoxesAsAltered();
		DisplayBoxes(FRAME_BUFFER);
	}
	host.gear.renderList(host.view.mouseX, host.view.mouseY, host.words.gearMore, host.words.gearCancel);
	if (!away || (CoopClientItemBoxOpen() && !host.menu)) DrawTip(host, over);
	Zoom(host);
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	// As the Screen has it.
	SetFontShadow(FONT_MCOLOR_BLACK);
	SetFontBackground(FONT_MCOLOR_BLACK);
}

const wchar_t* QuestionOf(const Host& host) noexcept
{
	switch (host.asks)
	{
		case Asks::Nothing: return nullptr;
		case Asks::Trash: return host.words.trash;
		case Asks::SellAll: return host.words.sellAll;
		case Asks::DeleteAll: return host.words.deleteAll;
	}
	return nullptr;
}

CoopClientMapWhereabouts WhereaboutsOf(TacticalEntityId merc)
{
	CoopClientMapWhereabouts where;
	const TacticalActor* const soldier = CoopClientMapPerson(merc);
	if (!soldier) return where;
	where.sector = {static_cast<std::uint8_t>(soldier->deployment().sectorX()), static_cast<std::uint8_t>(soldier->deployment().sectorY()),
		static_cast<std::uint8_t>(soldier->deployment().sectorZ())};
	where.between = soldier->deployment().isBetweenSectors();
	where.assignment = soldier->assignment().current();
	where.vehicle = soldier->deployment().vehicleId();
	where.inVehicle = where.assignment == VEHICLE;
	where.accessible = Accessible(merc);
	return where;
}

// Whatever goes wrong here, the map itself goes on.
template <typename Work>
void Guarded(Work work) noexcept
{
	try { work(); }
	catch (...) { CloseCoopClientMapInventory(); }
}
}

void AttachCoopClientMapInventory(const CoopClientMapInventoryWords& words) noexcept
{
	Inventory().words = words;
	BindCoopClientMapInventory(&Toggled);
}

void SetCoopClientMapInventoryBook(const CoopClientMapInventoryBook& book) noexcept { Book = book; }

void FollowCoopClientMapInventory(const CoopClientMapInventoryView& view) noexcept
{
	Host& host = Inventory();
	Guarded([&] {
		if (!view.shown || view.session != host.view.session || !CoopClientMapPeopleShown()) CloseAll(host);
		host.view = view;
		if (!CoopClientMapPeopleShown()) host.view.shown = false;
		if (view.covered)
		{
			DropHand(host);
			ClosePool(host);
			CloseMerc(host);
		}
		FollowPool(host);
		if (!host.view.shown) return;
		FollowMerc(host);
		FollowHand(host);
		FollowMenu(host);
		FeedBox(host);
	});
}

void RenderCoopClientMapInventory() noexcept
{
	Host& host = Inventory();
	if (host.view.shown) Guarded([&] { Draw(host); });
}

void RenderCoopClientMapInventoryQuestion() noexcept
{
	Host& host = Inventory();
	if (host.view.shown) RenderCoopClientItemBoxQuestion(false);
	Guarded([&] {
		host.gear.renderBox(host.words.gearName);
		const wchar_t* const text = host.view.shown ? QuestionOf(host) : nullptr;
		if (!text)
		{
			host.asks = Asks::Nothing;
			if (std::exchange(host.boxDrawn, false)) host.box.render(nullptr);
			return;
		}
		CoopClientAskView ask;
		ask.text = text;
		ask.buttons = {host.words.yes ? host.words.yes : L"", host.words.no ? host.words.no : L""};
		ask.pressed = host.boxPressed;
		host.box.render(&ask);
		host.boxDrawn = true;
		// A question nobody can see may not hold back all input.
		if (!host.box.drawn().shown) host.asks = Asks::Nothing;
	});
}

bool HandleCoopClientMapInventoryInput(const InputAtom& event) noexcept
{
	Host& host = Inventory();
	if (!host.view.shown || host.view.covered) return false;
	bool taken = false;
	Guarded([&] {
		if (host.asks != Asks::Nothing)
		{
			HandleQuestion(host, event);
			taken = true;
			return;
		}
		using Did = CoopClientGearTemplates::Did;
		if (const Did did = host.gear.handle(event); did != Did::Nothing)
		{
			if (did == Did::Named) SaveGear(host, host.gear.name());
			else if (did == Did::Chosen) EquipFrom(host, host.gear.file());
			taken = true;
			return;
		}
		if (!host.menu && HandleCoopClientItemBoxInput(event))
		{
			ServeBox(host);
			taken = true;
			return;
		}
		taken = event.usEvent == KEY_DOWN || event.usEvent == KEY_REPEAT ? HandleKey(host, event) : HandleMouse(host, event);
	});
	return taken;
}

void CloseCoopClientMapInventory() noexcept
{
	Host& host = Inventory();
	try { CloseAll(host); }
	catch (...) {}
	host.view.shown = false;
}

bool OpenCoopClientSectorInventory(const CoopPoolSector& sector) noexcept
{
	bool open = false;
	Guarded([&] { open = OpenPool(Inventory(), sector); });
	return open;
}

CoopPoolSector CoopClientMapInventoryHeldFrom() noexcept
{
	const Host& host = Inventory();
	if (!host.hand.any()) return {};
	return host.hand.place.kind == CoopItemPlaceKind::Sector ? host.sector : SectorOf(CoopClientMapPerson(host.hand.place.merc));
}

bool CoopClientSectorInventoryShown() noexcept { return Inventory().pool; }
bool CoopClientMercInventoryShown() noexcept { return Inventory().merc; }
bool CoopClientMapInventoryAsks() noexcept
{
	const Host& host = Inventory();
	return host.view.shown && (host.asks != Asks::Nothing || host.gear.asks() || CoopClientItemBoxAsks());
}

bool CoopClientMapInventoryCovers(std::int32_t x, std::int32_t y) noexcept
{
	const Host& host = Inventory();
	return host.menu || (host.pool && In(PoolRect(), x, y)) || (host.merc && In(MercRect(), x, y)) || host.gear.covers(x, y) ||
		(host.view.shown && CoopClientItemBoxOpen() && CoopClientItemBoxTakes(x, y));
}

std::uint16_t CoopClientMapInventoryHeld() noexcept
{
	const Host& host = Inventory();
	return host.view.shown ? host.hand.item : std::uint16_t{0};
}

bool CoopClientMapInventoryMayPass(TacticalEntityId merc) noexcept
{
	const Host& host = Inventory();
	if (!host.hand.any()) return true;
	bool may = false;
	try
	{
		const CoopClientMapWhereabouts to = WhereaboutsOf(merc);
		if (host.hand.place.kind == CoopItemPlaceKind::Slot) may = CoopClientMapMayPass(WhereaboutsOf(host.hand.place.merc), to);
		else may = to.accessible && !to.between && to.sector == host.sector;
	}
	catch (...) {}
	return may;
}

bool CoopClientMapInventoryMayShow(TacticalEntityId merc) noexcept
{
	const Host& host = Inventory();
	if (!host.view.shown) return true;
	bool may = CoopClientMapInventoryMayPass(merc);
	try { may = may && (!host.merc || host.wide || Accessible(merc)) && (!CoopClientItemBoxOpen() || InItemDescriptionBox()); }
	catch (...) {}
	return may;
}

bool CoopClientMapInventoryHoldsTime() noexcept
{
	const Host& host = Inventory();
	if (!host.pool) return false;
	TellCoopClientMapBox(host.words.timeStands);
	return true;
}

bool TakeCoopClientMapInventoryAnswer(const CoopSession::CoopBookAnswer& answer)
{
	Host& host = Inventory();
	const Sent sent = std::exchange(host.sent, Sent{});
	const bool applied = answer.outcome == CoopBookOutcome::Applied;
	if (answer.kind == Orders::Open)
	{
		if (applied || answer.outcome == CoopBookOutcome::NotNow || answer.outcome == CoopBookOutcome::Lost) return true;
		Guarded([&] { ClosePool(host); });
		return false;
	}
	if (!applied) host.places.wish(CoopClientPoolPlaces::Nowhere);
	if (!applied || sent.kind != answer.kind) return false;
	if (sent.hand)
	{
		host.arriving = {};
		// Nothing on the cursor any more: that is said by a place where nothing lies.
		if (!ReadCoopMapHeldItem(answer.detail, sent.merc, sent.giver, host.arriving)) host.arriving.place = CoopItemPlace{};
		host.arrives = true;
	}
	// Stock sorts what its tools made of the items.
	if (answer.kind == Orders::Tidy) host.sorted = false;
	if (answer.kind == Orders::Sell || answer.kind == Orders::Convert) PlayJA2Sample(COMPUTER_BEEP2_IN, RATE_11025, 15, 1, MIDDLEPAN);
	// The sound of what was loaded or fixed on.
	if (answer.kind == Orders::Gear && answer.detail && answer.detail < NUM_SAMPLES)
		PlayJA2Sample(answer.detail, RATE_11025, HIGHVOLUME, 1, MIDDLEPAN);
	return false;
}

CoopClientMapInventoryControls CaptureCoopClientMapInventoryControls() noexcept
{
	const Host& host = Inventory();
	CoopClientMapInventoryControls controls;
	controls.sector = host.pool;
	controls.known = host.known;
	controls.merc = host.merc;
	controls.zoomed = fMapInventoryZoom != FALSE;
	controls.asks = host.asks != Asks::Nothing;
	controls.gearAsks = host.gear.asks();
	controls.gearListed = host.gear.listed();
	controls.menu = host.menu;
	controls.where = host.sector;
	controls.held = host.hand.item;
	controls.heldCount = host.hand.count;
	controls.page = iCurrentInventoryPoolPage;
	controls.lastPage = iLastInventoryPoolPage;
	controls.slots = MAP_INVENTORY_POOL_SLOT_COUNT;
	controls.filter = guiMapInventoryFilter;
	return controls;
}

namespace
{
bool PlaceOfRegion(const MOUSE_REGION& region, CoopClientMapInventoryControls::Place& place) noexcept
{
	if (!(region.uiFlags & MSYS_REGION_EXISTS)) return false;
	place = {region.RegionTopLeftX, region.RegionTopLeftY, region.RegionBottomRightX, region.RegionBottomRightY};
	return true;
}
}

bool CoopClientPoolPlaceOf(std::uint32_t handle, CoopClientMapInventoryControls::Place& place) noexcept
{
	const Host& host = Inventory();
	const std::size_t at = host.places.placeOf(handle), first = PlaceOfSlot(0);
	return host.pool && at != CoopClientPoolPlaces::Nowhere && at >= first &&
		at - first < static_cast<std::size_t>(MAP_INVENTORY_POOL_SLOT_COUNT) && PlaceOfRegion(MapInventoryPoolSlots[at - first], place);
}

bool CoopClientMercSlotPlaceOf(std::uint8_t slot, CoopClientMapInventoryControls::Place& place) noexcept
{
	return Inventory().merc && slot < NUM_INV_SLOTS && PlaceOfRegion(gSMInvRegion[slot], place);
}

bool CoopClientGearLineOf(std::size_t line, CoopClientMapInventoryControls::Place& place) noexcept
{
	const Host& host = Inventory();
	const FullEngineCoopClientMapPopupDrawn& drawn = host.gear.drawn();
	if (!host.gear.listed() || !drawn.shown || line >= drawn.lineCount) return false;
	const std::int32_t top = drawn.lineTop + static_cast<std::int32_t>(line) * drawn.lineHeight;
	place = {drawn.x, top, drawn.x + drawn.width - 1, top + drawn.lineHeight - 1};
	return true;
}
