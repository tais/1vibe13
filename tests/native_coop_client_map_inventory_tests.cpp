// Stock's two inventories on the strategic map on the co-op client (Ja2/CoopClientMapInventory.h),
// without an installed game and without a server: a merc's and a sector's, drawn by stock's own
// code from the book's pages. Every click and key that would move an item comes out as an order
// and changes nothing here; the answers and the next pages do.
// Run as `640` (the old inventory), `1024` or `1280` (the wide layout).

// The pictures, the screen, the campaign and its book are those of the character panel's test.
#define main MapCharacterMain
#include "native_coop_map_character_tests.cpp"
#undef main

#include "CoopClientItemBox.h"
#include "CoopClientMapBoxes.h"
#include "CoopClientMapInventory.h"
#include "CoopItemRecords.h"

#include "english.h"
#include "Interface Items.h"
#include "Map Screen Interface Map Inventory.h"
#include "MercTextBox.h"
#include "PocketPopupHost.h"
#include "Radar Screen.h"
#include "World Items.h"

#include <Multiplayer/CoopMapInventory.h>

#include <map>

extern int UI_CHARINV_REGION_X, UI_CHARINV_REGION_Y;
extern INT32 giMapInvDoneButton;
extern UINT32 guiMapInvenArrowButton[2];
extern UINT32 guiMapInvenZoomButton;
extern UINT32 guiMapInvenSortButton[4];
extern UINT32 guiMapInvenFilterButton[];
extern UINT32 guiMapInvenDoneButton;
extern MOUSE_REGION gTrashCanRegion;

namespace
{
using Controls = CoopClientMapInventoryControls;
using Box = CoopClientItemBoxControls;
using Place = Controls::Place;
using Boxes = CoopClientMapBoxesDrawn;
namespace Kinds = CoopMapInventoryOrder;

constexpr CoopPoolSector Drassen{9, 1, 0};
constexpr std::uint8_t InHand = HANDPOS, Pocket = SMALLPOCK1POS, Second = SMALLPOCK2POS;
constexpr std::uint32_t TheGun = 1, TheKits = 2, TheRounds = 3, TheSilencer = 4, FarKnife = 5, FirstKnife = 6, TheCrate = 7, Piles = 200;
constexpr UINT16 Crate = CLIP38_6_AP; // made a crate of rounds below
constexpr UINT32 GroundColour = FROMRGB(10, 10, 60);

int Width = 0;
bool Wide = false;
std::filesystem::path Templates;

// The server's side: its pages, and what it was asked.
std::map<std::pair<CoopBookChapter, std::uint8_t>, CoopBookPage> Told;
std::map<CoopBookChapter, std::uint64_t> Changes;
std::uint64_t Revision = 100;
CoopSectorPool Head;
std::vector<CoopPoolItem> Lying;
std::map<std::size_t, CoopMercItems> Worn;
struct Post
{
	std::uint16_t kind = 0;
	std::vector<std::uint8_t> bytes;
};
std::vector<Post> Posted;

const CoopBookPage* PageNow(CoopBookChapter chapter, std::uint8_t number)
{
	const auto found = Told.find({chapter, number});
	if (found == Told.end()) return PageOf(chapter, number);
	return found->second.bytes.empty() ? nullptr : &found->second;
}
void Say(CoopBookChapter chapter, std::size_t number, std::vector<std::uint8_t> bytes)
{
	CoopBookPage& page = Told[{chapter, static_cast<std::uint8_t>(number)}];
	if (page.revision && page.bytes == bytes) return;
	page.sessionEpoch = 7;
	page.revision = ++Revision;
	page.chapter = chapter;
	page.number = static_cast<std::uint8_t>(number);
	page.bytes = std::move(bytes);
	++Changes[chapter];
}
void TellSector()
{
	Head.places = static_cast<std::uint16_t>(Lying.size());
	Say(CoopBookChapter::MapInventory, CoopPoolHeadPage, Head.sector.any() ? WriteCoopSectorPool(Head) : std::vector<std::uint8_t>{});
	for (std::size_t at = 0; at < Lying.size(); at += CoopPoolPlacesPerPage)
		Say(CoopBookChapter::MapInventory, FirstCoopPoolItemPage + at / CoopPoolPlacesPerPage, Head.sector.any()
			? WriteCoopPoolItems(&Lying[at], (std::min)(CoopPoolPlacesPerPage, Lying.size() - at)) : std::vector<std::uint8_t>{});
}
void TellMerc(std::size_t person)
{
	auto pages = WriteCoopMercItems(Worn[person], BIGPOCK1POS);
	for (std::size_t part = 0; part < pages.size(); ++part)
		Say(CoopBookChapter::MercItems, person * CoopItemPagesPerMerc + part, std::move(pages[part]));
	(void)GetCoopClientMercRecords().take(&PageNow);
}
void Wear(std::size_t person, std::uint8_t slot, const CoopItem& item)
{
	std::vector<CoopItemPocket>& slots = Worn[person].slots;
	auto place = std::find_if(slots.begin(), slots.end(), [&](const CoopItemPocket& pocket) { return pocket.place >= slot; });
	if (place == slots.end() || place->place != slot) place = slots.insert(place, CoopItemPocket{slot, {}});
	place->item = item;
	TellMerc(person);
}
CoopItem Thing(UINT16 item, UINT8 count = 1, INT16 condition = 80)
{
	OBJECTTYPE object;
	MakeObject(object, item, count, condition);
	if (item == SW38) object[0]->data.gun.ubGunShotsLeft = 5;
	return CaptureCoopItem(object);
}
void Answer(std::uint16_t kind, std::uint32_t detail = 0, CoopBookOutcome outcome = CoopBookOutcome::Applied)
{
	CoopBookAnswer answer;
	answer.kind = kind;
	answer.outcome = outcome;
	answer.detail = detail;
	(void)TakeCoopClientMapInventoryAnswer(answer);
}
// The one order since the last look.
template <typename Order>
bool Asked(std::uint16_t kind, bool (*read)(const std::vector<std::uint8_t>&, Order&), Order& order)
{
	const std::vector<Post> posted = std::exchange(Posted, {});
	const bool right = posted.size() == 1 && posted.front().kind == kind && read(posted.front().bytes, order);
	if (!right)
	{
		std::printf("     %u orders:", static_cast<unsigned>(posted.size()));
		for (const Post& post : posted) std::printf(" %u of %u bytes", post.kind & 0xffu, static_cast<unsigned>(post.bytes.size()));
		std::puts("");
	}
	return right;
}

// The client's side.
std::unique_ptr<CoopCampaignTeam> Team;
std::unique_ptr<FullEngineCoopClientMapTeam> List;
std::vector<CoopMapCharacter> Characters;
CoopClientMapInventoryView Shown;
CoopClientMapBoxTexts BoxTexts;
std::size_t Selected = Healthy;

TacticalEntityId Id(std::size_t person) { return Team->members[person].actor; }

// As the Screen does it, over a map of one colour.
bool Frame()
{
	++guiGameCycleCounter;
	ColorFillVideoSurfaceArea(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Get16BPPColor(GroundColour));
	for (std::size_t row = 0; row < List->count(); ++row)
		if (List->actor(row) == Id(Selected)) List->choose(static_cast<std::int32_t>(row));
	const bool first = !std::exchange(Shown.shown, true);
	Shown.changed = ShowCoopClientMapPeople({Team.get(), List.get(), Now, first ? &Characters : nullptr});
	Shown.session = 7;
	Shown.worldSeconds = Now;
	Shown.merc = Id(Selected);
	Shown.sector = Drassen;
	FollowCoopClientMapInventory(Shown);
	CoopClientMapCharacterView panel;
	panel.changed = Shown.changed;
	panel.covered = Shown.covered;
	const bool drawn = RenderCoopClientMapCharacter(panel);
	RenderCoopClientMapInventory();
	RenderCoopClientMapInventoryQuestion();
	RenderCoopClientMapBoxes(CoopClientBoxPlace::Map, BoxTexts);
	return drawn;
}
Controls State() { return CaptureCoopClientMapInventoryControls(); }

Place Middle(const Place& place)
{
	const std::int32_t x = (place.left + place.right) / 2, y = (place.top + place.bottom) / 2;
	return {x, y, x, y};
}
Place Middle(const MOUSE_REGION& region)
{
	return Middle(Place{region.RegionTopLeftX, region.RegionTopLeftY, region.RegionBottomRightX, region.RegionBottomRightY});
}
Place OfButton(INT32 button) { return Middle(ButtonList[static_cast<std::size_t>(button)]->Area); }
Place Spot(const Box::Point& point) { return {point.x, point.y, point.x, point.y}; }
Place AtPile(std::uint32_t handle)
{
	Place place{-1, -1, -1, -1};
	CHECK(CoopClientPoolPlaceOf(handle, place), "the pile is on the shown page");
	return Middle(place);
}
Place AtSlot(std::uint8_t slot)
{
	Place place{-1, -1, -1, -1};
	CHECK(CoopClientMercSlotPlaceOf(slot, place), "the merc's slot is there");
	return Middle(place);
}

bool Over(const Place& at)
{
	Shown.mouseX = at.left;
	Shown.mouseY = at.top;
	return Frame();
}
bool Event(UINT16 kind, const Place& at, UINT16 with = 0)
{
	InputAtom event{};
	event.usEvent = kind;
	event.usKeyState = with;
	event.uiParam = static_cast<UINT32>(at.top) << 16 | static_cast<UINT32>(at.left);
	return HandleCoopClientMapInventoryInput(event);
}
bool Click(const Place& at, bool right = false, UINT16 with = 0)
{
	if (at.left < 0 || !Over(at)) return false;
	BOOLEAN& button = right ? gfRightButtonState : gfLeftButtonState;
	button = TRUE;
	const bool taken = Event(right ? RIGHT_BUTTON_DOWN : LEFT_BUTTON_DOWN, at, with);
	button = FALSE;
	(void)Event(right ? RIGHT_BUTTON_UP : LEFT_BUTTON_UP, at, with);
	return Frame() && taken;
}
bool Key(UINT32 key, UINT16 with = 0)
{
	InputAtom event{};
	event.usEvent = KEY_DOWN;
	event.usParam = key;
	event.usKeyState = with;
	const bool taken = HandleCoopClientMapInventoryInput(event);
	return Frame() && taken;
}
struct Down
{
	explicit Down(UINT32 key) : key_(key) { gfKeyState[key] = TRUE; }
	~Down() { gfKeyState[key_] = FALSE; }
	UINT32 key_;
};

bool Drawn(const Place& place, UINT32 colour)
{
	return Shows(Look({place.left, place.top, place.right - place.left + 1, place.bottom - place.top + 1}), colour);
}
bool GunIn(std::uint8_t slot)
{
	Place place;
	return CoopClientMercSlotPlaceOf(slot, place) && Drawn(place, GunColour);
}
bool GunAt(std::uint32_t handle)
{
	Place place;
	return CoopClientPoolPlaceOf(handle, place) && Drawn(place, GunColour);
}
bool There(std::uint32_t handle)
{
	Place place;
	return CoopClientPoolPlaceOf(handle, place);
}
// To the page of a pile, with stock's keys.
bool PageWith(std::uint32_t handle)
{
	while (State().page > 0) if (!Key(',')) return false;
	while (!There(handle) && State().page < State().lastPage) if (!Key('.')) return false;
	return There(handle);
}
// What one of stock's boxes says; then it is answered.
std::wstring BoxSays()
{
	CHECK(Frame(), "a frame");
	const std::wstring text = GetCoopClientMapBoxesDrawn().kind == Boxes::Kind::Told ? GetCoopClientMapBoxesDrawn().text : std::wstring{};
	if (!text.empty())
	{
		InputAtom event{};
		event.usEvent = KEY_DOWN;
		event.usParam = ENTER;
		CHECK(HandleCoopClientMapBoxInput(event) && Frame() && GetCoopClientMapBoxesDrawn().kind == Boxes::Kind::None, "OK closes the box");
	}
	return text;
}
void Quiet(const char* what)
{
	CHECK(Posted.empty() && !State().held && !State().asks && !CoopClientItemBoxOpen(), what);
	Posted.clear();
}

void DrawInventoryFiles(const std::filesystem::path& root)
{
	const std::filesystem::path pictures = root / "INTERFACE";
	std::filesystem::create_directories(root / "BIGITEMS");
	for (const char* const name : {"gun00", "p1item00"}) Picture(root / "BIGITEMS" / (std::string(name) + ".sti"), 1, 60, 30, GunColour);
	for (const char* const name : {"sector_inventory", "sector_inventory_800x600", "sector_inventory_1024x768",
		"sector_inventory_1280x720", "Attachment_Asterisks", "sector_inventory_buttons", "done_button", "done_button2",
		"map_inv_2nd_gun_cover", "ATTACHMENT_SLOT", "inventory_figure_large_male", "inventory_figure_large_male_H",
		"inventory_normal_male", "inventory_normal_male_H", "inventory_figure_female", "inventory_figure_female_H",
		"inventory_figure_Vehicle", "inventory_figure_Vehicle_h", "gold_key_button", "itembox",
		"infobox_interface", "infobox_background", "iteminfoc", "bullet", "INFOBOX_Transform_Icon", "infobox", "info_bil", "popup",
		"itemdescdonebutton", "iteminfotabbutton", "iteminfotacticaltabbutton", "iteminfoadvancedbutton", "ItemInfoWeaponIcons",
		"ItemInfoAmmoIcons", "ItemInfoExplosiveIcons", "ItemInfoArmorIcons", "ItemInfoSecondaryIcons", "ItemInfoWH40KIcons",
		"popupbuttons", "PreferencesButtons", "msgboxicons", "msgboxiconskull"})
		Picture(pictures / (std::string(name) + ".sti"), 160, 16, 16, OtherColour);
	// The border of stock's questions, which it draws up to four from the edge.
	for (const char* const name : {"TactPopUp", "TactPopUpMain"}) Picture(pictures / (std::string(name) + ".sti"), 8, 4, 4, OtherColour);
	Picture(pictures / "sector_inventory_slot.sti", 2, 65, 28, PanelColour);
	Picture(pictures / "extra_inventory.sti", 4, 60, 30, PanelColour);
	for (const char* const name : {"mapinv", "mapinv_800x600", "mapinv_1024x768"})
		Picture(pictures / (std::string(name) + ".sti"), 4, 260, 250, PanelColour, true, 260);
	// The backgrounds of stock's boxes, one row after the other in runs of one colour.
	for (const char* const name : {"popupbackground.pcx", "TactPopupBackground.pcx", "TactPopupBackgroundMain.pcx"})
	{
		constexpr unsigned wide = 640, high = 480;
		std::vector<UINT8> bytes{10, 5, 1, 8};
		for (const unsigned value : {0u, 0u, wide - 1, high - 1, wide, high}) Put16(bytes, value);
		bytes.resize(65, 0);
		bytes.push_back(1);
		Put16(bytes, wide);
		bytes.resize(128, 0);
		for (std::size_t left = std::size_t{wide} * high; left > 0;)
		{
			const std::size_t run = (std::min)(left, std::size_t{63});
			bytes.push_back(static_cast<UINT8>(0xc0 | run));
			bytes.push_back(2);
			left -= run;
		}
		bytes.resize(bytes.size() + 768, 60);
		std::ofstream output(pictures / name, std::ios::binary | std::ios::trunc);
		output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
		output.close();
		CHECK(output, "a background is written");
	}
}

void MakeKit()
{
	struct Kind { UINT16 item; UINT32 itemClass; const wchar_t* name; };
	for (const Kind& kind : {Kind{SW38, IC_GUN, L"Revolver"}, Kind{CLIP38_6, IC_AMMO, L"Rounds"}, Kind{FIRSTAIDKIT, IC_MEDKIT, L"Bandages"},
		Kind{COMBAT_KNIFE, IC_BLADE, L"Knife"}, Kind{SILENCER, IC_MISC, L"Silencer"}, Kind{Crate, IC_AMMO, L"Crate"}})
	{
		INVTYPE& item = Item[kind.item];
		item.usItemClass = kind.itemClass;
		item.ubGraphicType = kind.itemClass == IC_GUN ? 0 : 1;
		item.ubPerPocket = 4;
		item.ubCoolness = 1;
		item.ubWeight = 5;
		item.usPrice = 300;
		Name(ItemNames[kind.item], kind.name);
	}
	gGameExternalOptions.guiOIVSizeNumber = 99;
	for (const UINT16 weapon : {SW38, COMBAT_KNIFE})
	{
		Item[weapon].ubClassIndex = weapon;
		Weapon[weapon].ubShotsPer4Turns = 10;
		Weapon[weapon].usRange = 150;
		Weapon[weapon].ubImpact = 20;
	}
	// Without these a shot costs less than nothing, and stock's plain box takes that for a
	// weapon that was just thrown and shuts itself.
	for (FLOAT& pace : gItemSettings.fShotsPer4TurnsModifierGun) pace = 1.0f;
	gItemSettings.fShotsPer4TurnsModifierBlade = 1.0f;
	Weapon[SW38].ubMagSize = 6;
	Weapon[SW38].ubCalibre = Magazine[0].ubCalibre = 1;
	Magazine[0].ubMagSize = 6;
	Item[Crate].ubClassIndex = 1;
	Magazine[1].ubCalibre = 1;
	Magazine[1].ubMagSize = 200;
	Magazine[1].ubMagType = AMMO_CRATE;
	Weapon[COMBAT_KNIFE].ubWeaponClass = KNIFECLASS;
	Item[SILENCER].usItemFlag |= ITEM_attachment;
	Item[SW38].ulAvailableAttachmentPoint = Item[SILENCER].ulAttachmentPoint = 1;
	Item[SILENCER].nasAttachmentClass = 2;
	Item[SW38].nasLayoutClass = 1;
	// Stock reads past the end of a list that has nothing in it.
	Launchable[0][0] = MORTAR_SHELL;
	Launchable[0][1] = MORTAR;
	AttachmentSlots[1].uiSlotIndex = 1;
	AttachmentSlots[1].nasAttachmentClass = 2;
	AttachmentSlots[1].nasLayoutClass = 1;
	AttachmentSlots[1].usDescPanelPosX = 20;
	AttachmentSlots[1].usDescPanelPosY = 10;
}

void Fill()
{
	Lying.assign(Piles, {});
	for (std::uint32_t handle = 1; handle <= Piles; ++handle)
	{
		CoopPoolItem& pile = Lying[handle - 1];
		pile.handle = handle;
		pile.flags = handle == FarKnife ? 0 : WORLD_ITEM_REACHABLE;
		pile.gridNo = 1000 + handle;
		pile.item = handle == TheGun ? Thing(SW38) : handle == TheKits ? Thing(FIRSTAIDKIT, 3) : handle == TheRounds ? Thing(CLIP38_6, 2, 6)
			: handle == TheSilencer ? Thing(SILENCER) : handle == TheCrate ? Thing(Crate, 1, 20) : Thing(COMBAT_KNIFE, 1, static_cast<INT16>(10 + handle % 90));
	}
}
CoopItem& Pile(std::uint32_t handle) { return Lying[handle - 1].item; }

// The merc's own: over the team list, and in the wide layout always.
void OneMerc()
{
	std::puts("a merc's inventory");
	CHECK(Frame() && State().merc == Wide && !State().sector, "in the wide layout it is there at once");
	if (!Wide)
	{
		CHECK(Key(ENTER) && State().merc, "Enter opens it");
		CHECK(Key(ENTER) && !State().merc && Key('`') && State().merc, "and closes it, and the key beside the 1 does the same");
		CHECK(Click(OfButton(giMapInvDoneButton)) && !State().merc, "stock's Done button closes it");
		CHECK(ToggleCoopClientMapInventory(Id(Healthy)) && Frame() && State().merc, "a click on the hand opens it");
		CHECK(Key(ESC) && !State().merc && !Key(ESC), "Esc closes it, and is then the map's again");
		CHECK(Key(ENTER) && State().merc, "open");
	}
	CHECK(GunIn(InHand) && !GunIn(Pocket), "stock draws what the merc has");
	CHECK(CoopClientMapInventoryCovers(AtSlot(InHand).left, AtSlot(InHand).top) && !CoopClientMapInventoryCovers(-5, -5), "and it has the mouse");
	Quiet("looking asks for nothing");

	// Another merc's things.
	Wear(Healthy, Pocket, Thing(SW38));
	CHECK(Frame() && GunIn(Pocket), "a new page is drawn at once");
	Selected = Mechanic;
	CHECK(Frame() && State().merc && GunIn(InHand) && !GunIn(Pocket), "who is selected is who is shown");
	Selected = Healthy;
	CHECK(Frame() && GunIn(Pocket), "and back");

	// Lifted, and put back.
	CHECK(Click(AtSlot(Pocket)) && State().held == SW38 && !GunIn(Pocket) && GunIn(InHand), "a click takes it onto the cursor");
	CHECK(Posted.empty() && CoopClientMapInventoryHeld() == SW38, "which nobody else needs to know");
	CHECK(Click(AtSlot(Pocket)) && !State().held && GunIn(Pocket), "a click there puts it back");

	// To another slot, by the server.
	CoopItemMoveOrder move;
	CHECK(Click(AtSlot(Pocket)) && Click(AtSlot(Second)) && Asked(Kinds::Move, &ReadCoopItemMoveOrder, move), "a click on another slot is an order");
	CHECK(move.from == CoopItemPlace::InSlot(Id(Healthy), Pocket) && move.to == CoopItemPlace::InSlot(Id(Healthy), Second) &&
		move.item == SW38 && !move.onto && !move.count && !move.merge && move.merc == Id(Healthy), "with all it needs");
	CHECK(State().held == SW38 && !GunIn(Second), "and nothing has moved yet");
	Answer(Kinds::Move, 0, CoopBookOutcome::Refused);
	CHECK(Frame() && State().held == SW38, "refused: it stays on the cursor");
	CHECK(Click(AtSlot(Second)) && Asked(Kinds::Move, &ReadCoopItemMoveOrder, move), "again");
	Wear(Healthy, Pocket, {});
	Wear(Healthy, Second, Thing(SW38));
	Answer(Kinds::Move);
	CHECK(Frame() && !State().held && !GunIn(Pocket) && GunIn(Second), "done: the cursor is empty");

	// An exchange: what was there hangs on the cursor.
	Wear(Healthy, Pocket, Thing(COMBAT_KNIFE));
	CHECK(Frame() && Click(AtSlot(Pocket)) && State().held == COMBAT_KNIFE && Click(AtSlot(Second)) &&
		Asked(Kinds::Move, &ReadCoopItemMoveOrder, move) && move.onto == SW38, "a knife onto the gun");
	Wear(Healthy, Pocket, Thing(SW38));
	Wear(Healthy, Second, Thing(COMBAT_KNIFE));
	Answer(Kinds::Move, CoopHeldAtSlot(Pocket));
	CHECK(Frame() && State().held == SW38 && !GunIn(Pocket), "they change places, and the gun is on the cursor");
	CHECK(!CoopClientMapInventoryMayPass(Id(OnTheRoad)) && CoopClientMapInventoryMayPass(Id(Mechanic)), "it can only be given to somebody beside them");

	// Given to somebody else: their panel comes, the item stays on the cursor.
	Selected = Mechanic;
	CHECK(Frame() && State().held == SW38 && Click(AtSlot(Pocket)) && Asked(Kinds::Move, &ReadCoopItemMoveOrder, move) &&
		move.from == CoopItemPlace::InSlot(Id(Healthy), Pocket) && move.to == CoopItemPlace::InSlot(Id(Mechanic), Pocket) &&
		move.merc == Id(Mechanic), "from one merc to another");
	Wear(Healthy, Pocket, {});
	Wear(Mechanic, Pocket, Thing(SW38));
	Answer(Kinds::Move);
	CHECK(Frame() && !State().held && GunIn(Pocket), "and there it is");
	Selected = Healthy;
	CHECK(Frame(), "back");

	// The trash can.
	CHECK(Click(AtSlot(Second)) && State().held == COMBAT_KNIFE && Click(Middle(gTrashCanRegion)) && State().asks && CoopClientMapInventoryAsks(),
		"the trash can asks first");
	CHECK(Key('n') && !State().asks && Posted.empty() && State().held == COMBAT_KNIFE, "No: nothing");
	CoopItemScopeOrder scope;
	CHECK(Click(Middle(gTrashCanRegion)) && State().asks && Key('y') && Asked(Kinds::Discard, &ReadCoopItemScopeOrder, scope) &&
		scope.from == CoopItemPlace::InSlot(Id(Healthy), Second) && scope.item == COMBAT_KNIFE && scope.scope == CoopItemScope::Stack, "Yes: the order");
	Wear(Healthy, Second, {});
	Answer(Kinds::Discard);
	CHECK(Frame(), "it is gone");
	Quiet("nothing is left of it");

	// Stock's keys for the hands.
	CoopHandsOrder hands;
	CHECK(Key('H') && Asked(Kinds::Hands, &ReadCoopHandsOrder, hands) && hands.key == CoopHandsKey::SwapHands && hands.merc == Id(Healthy), "H");
	CHECK(Key('N') && Asked(Kinds::Hands, &ReadCoopHandsOrder, hands) && hands.key == CoopHandsKey::Goggles, "N");
	CHECK(Key('K') && (UsingNewInventorySystem() ? Asked(Kinds::Hands, &ReadCoopHandsOrder, hands) && hands.key == CoopHandsKey::Sling : Posted.empty()),
		"K, but not in the old inventory");
	Quiet("no more than that");
}

// The trunk of a car: a merc's inventory with other places.
void OneTrunk()
{
	std::puts("a car's trunk");
	constexpr std::uint8_t Boot = BIGPOCK1POS;
	const bool open = State().merc;
	gGameExternalOptions.fVehicleInventory = FALSE;
	Selected = Car;
	CHECK(Frame() && !State().merc && Key(ENTER) && !State().merc, "without the setting for it a car has none");
	gGameExternalOptions.fVehicleInventory = TRUE;
	CHECK(Frame() && (Wide || Key(ENTER)) && State().merc && !GunIn(Boot), "with it it opens as a merc's does");
	Wear(Car, Boot, Thing(SW38));
	CHECK(Frame() && GunIn(Boot), "stock draws what lies in it");
	CHECK(Click(AtSlot(Boot)) && State().held == SW38 && !GunIn(Boot), "and lets the player take it");
	Selected = Healthy;
	CoopItemMoveOrder move;
	CHECK(Frame() && Click(AtSlot(Pocket)) && Asked(Kinds::Move, &ReadCoopItemMoveOrder, move) &&
		move.from == CoopItemPlace::InSlot(Id(Car), Boot) && move.to == CoopItemPlace::InSlot(Id(Healthy), Pocket), "for a merc beside the car");
	Wear(Car, Boot, {});
	Wear(Healthy, Pocket, Thing(SW38));
	Answer(Kinds::Move);
	CHECK(Frame() && !State().held && GunIn(Pocket), "who has it then");
	if (!Wide)
	{
		// Opened on the car, and then the merc is selected: the panel has all that a merc's needs.
		const SGPRectangle panel{UI_CHARINV_REGION_X, UI_CHARINV_REGION_Y, 262, 250};
		CHECK(Key(ESC) && !State().merc && Key(ENTER) && State().merc, "opened on the merc");
		const Seen before = Look(panel);
		Selected = Car;
		CHECK(Key(ESC) && !State().merc && Frame() && Key(ENTER) && State().merc, "opened on the car");
		Selected = Healthy;
		CHECK(Frame() && GunIn(Pocket) && Look(panel).dots == before.dots, "the merc's is the same after it");
	}
	Wear(Healthy, Pocket, {});
	if (State().merc != open) (void)Key(ENTER);
	CHECK(Frame() && State().merc == open, "as before");
	Quiet("nothing else was asked");
}

void OneSector()
{
	std::puts("a sector's inventory");
	Fill();
	CoopPoolOpenOrder open;
	CHECK(!CoopClientMapInventoryHoldsTime() && Key('u') && State().sector && !State().known, "the key opens it, still empty");
	CHECK(Asked(Kinds::Open, &ReadCoopPoolOpenOrder, open) && open.sector == Drassen, "and asks for that sector");
	Head.sector = Drassen;
	Head.priceDivisor = 10;
	Head.itemBox = Head.militiaTakes = true;
	TellSector();
	Answer(Kinds::Open);
	CHECK(Frame() && State().known && State().where == Drassen && State().lastPage > 0 && Posted.empty(), "then everything is there");
	CHECK(State().slots == (Width == 640 ? 40 : 170), "as many places as stock has");
	CHECK(CoopClientMapInventoryHoldsTime() && BoxSays() == L"Time stands", "stock lets no time go by meanwhile, and says so");

	std::map<std::uint32_t, unsigned> seen;
	const std::int32_t last = State().lastPage;
	for (std::int32_t page = 0;; ++page)
	{
		CHECK(State().page == page, "page by page");
		for (std::uint32_t handle = 1; handle <= Piles; ++handle) if (There(handle)) ++seen[handle];
		if (page >= last || !Key('.')) break;
	}
	CHECK(seen.size() == Piles && std::all_of(seen.begin(), seen.end(), [](const auto& one) { return one.second == 1; }), "everything lies once in it");
	CHECK(!Key('.') || State().page == last, "after the last page there is none");
	CHECK(Click(OfButton(static_cast<INT32>(guiMapInvenArrowButton[1]))) && State().page == last - 1, "stock's arrow goes back");
	CHECK(Click(OfButton(static_cast<INT32>(guiMapInvenArrowButton[0]))) && State().page == last, "and on");
	CHECK(PageWith(TheGun) && GunAt(TheGun), "the gun is drawn");
	const Place gun = AtPile(TheGun);
	const std::int32_t page = State().page;
	CHECK(Event(MOUSE_WHEEL_DOWN, gun) && State().page == (std::min)(page + 1, last) && Event(MOUSE_WHEEL_UP, gun) && Frame(), "the wheel turns the pages, too");
	CHECK(PageWith(TheGun) && Over(AtPile(TheGun)), "the mouse over the gun");
	const Place radar{RADAR_WINDOW_STRAT_X, RADAR_WINDOW_STRAT_Y, RADAR_WINDOW_STRAT_X + RADAR_WINDOW_WIDTH - 1, RADAR_WINDOW_STRAT_Y + RADAR_WINDOW_HEIGHT - 1};
	CHECK(Drawn(radar, FROMRGB(0, 255, 0)) || Drawn(radar, FROMRGB(255, 255, 255)), "shows where it lies, on the sector's little picture");
	Quiet("looking asks for nothing");

	// Lifting, and what the others do.
	CHECK(Click(AtPile(TheGun)) && State().held == SW38 && !GunAt(TheGun) && Posted.empty(), "a click takes it onto the cursor");
	CHECK(Click(AtPile(TheGun)) && !State().held && GunAt(TheGun), "and puts it back");
	CHECK(Click(AtPile(TheGun)) && State().held == SW38, "again");
	Lying[TheGun - 1] = {};
	TellSector();
	CHECK(Frame() && !State().held && !There(TheGun), "the other player was faster: it is gone, from the cursor as well");
	Fill();
	TellSector();
	CHECK(Frame() && PageWith(TheGun), "and lies there again");

	// To the merc and back.
	CoopItemMoveOrder move;
	CHECK(Click(AtPile(TheGun)) && Click(AtSlot(Pocket)) && Asked(Kinds::Move, &ReadCoopItemMoveOrder, move) &&
		move.sector == Drassen && move.from == CoopItemPlace::InSector(TheGun) && move.to == CoopItemPlace::InSlot(Id(Healthy), Pocket) &&
		move.item == SW38, "from the sector to a merc");
	Wear(Healthy, Pocket, Pile(TheGun));
	Lying[TheGun - 1] = {};
	TellSector();
	Answer(Kinds::Move);
	CHECK(Frame() && !State().held && GunIn(Pocket) && !There(TheGun), "there it is, and here no more");
	CHECK(Click(AtSlot(Pocket), false, CTRL_DOWN) && Asked(Kinds::Move, &ReadCoopItemMoveOrder, move) && move.from == CoopItemPlace::InSlot(Id(Healthy), Pocket) &&
		move.to == CoopItemPlace::InSector() && move.count == 1, "Ctrl and a click puts it back into the sector");
	Wear(Healthy, Pocket, {});
	Fill();
	TellSector();
	Answer(Kinds::Move);
	CHECK(Frame() && PageWith(TheGun) && Click(AtPile(TheGun), false, CTRL_DOWN) && Asked(Kinds::Move, &ReadCoopItemMoveOrder, move) &&
		move.to == CoopItemPlace::OnMerc(Id(Healthy)), "and the other way");
	Answer(Kinds::Move, 0, CoopBookOutcome::Refused);
	Quiet("no more than that");

	std::puts("a stack");
	CHECK(PageWith(TheKits) && Click(AtPile(TheKits)) && State().held == FIRSTAIDKIT && State().heldCount == 1, "a click takes one");
	CHECK(Click(AtPile(TheKits)) && Click(AtPile(TheKits), false, SHIFT_DOWN) && State().heldCount == 3 && Click(AtPile(TheKits)) && !State().held,
		"and with Shift all three");
	CHECK(Click(AtPile(TheKits), true), "a right-click");
	Box box = CaptureCoopClientItemBoxControls();
	CHECK(box.kind == Box::Kind::Stack && box.cells.size() == 3, "opens stock's popup with all of them");
	if (box.cells.size() == 3)
	{
		CHECK(Click(Spot(box.cells[1])) && State().held == FIRSTAIDKIT && State().heldCount == 1 && Posted.empty(), "the second one of them");
		CHECK(CaptureCoopClientItemBoxControls().cells.size() == 2, "hangs on the cursor and not in the popup any more");
		CHECK(Key(ESC) && !CoopClientItemBoxOpen() && State().held == FIRSTAIDKIT, "closed");
		CHECK(Click(AtSlot(Pocket)) && Asked(Kinds::Move, &ReadCoopItemMoveOrder, move) && move.from.handle == TheKits &&
			move.from.object == 1 && move.count == 1, "that very one goes to the merc");
		Answer(Kinds::Move);
		CHECK(Frame(), "done");
	}
	Quiet("no more than that");

	std::puts("filters, zoom and tools");
	const auto filter = [](std::size_t which) { return OfButton(static_cast<INT32>(guiMapInvenFilterButton[which])); };
	CHECK(Click(filter(1), true) && State().filter == IC_MAPFILTER_GUN && There(TheGun) && !There(FirstKnife) && !There(TheKits), "only guns");
	CHECK(Click(filter(2)) && There(TheGun) && There(TheRounds) && !There(FirstKnife), "and what goes into them");
	CHECK(Click(filter(1)) && !There(TheGun) && There(TheRounds), "without the guns");
	CHECK(Click(filter(0)) && State().filter == IC_MAPFILTER_ALL, "everything");
	for (std::int32_t page = 0; page < last; ++page) (void)Key('.');
	CHECK(Click(filter(0), true) && !State().filter && !There(TheRounds) && State().page == 0 && Click(filter(0)) &&
		State().filter == IC_MAPFILTER_ALL && PageWith(TheRounds), "nothing at all from the last page on, and everything again");
	if (Width != 640)
	{
		CHECK(PageWith(TheGun) && Click(OfButton(static_cast<INT32>(guiMapInvenZoomButton))) && !State().zoomed && Click(AtPile(TheGun)) && Frame() &&
			State().zoomed, "the magnifier, and a place");
		CHECK(State().slots == 40 && There(TheGun) && GunAt(TheGun) && !State().held, "shows that part of the page larger");
		CHECK(Click(OfButton(static_cast<INT32>(guiMapInvenZoomButton))) && !State().zoomed && State().slots == 170 && There(TheGun), "and back");
	}
	CoopPoolToolOrder tool;
	const auto tools = [](std::size_t which) { return OfButton(static_cast<INT32>(guiMapInvenSortButton[which])); };
	CHECK(Click(tools(0)) && Asked(Kinds::Tidy, &ReadCoopPoolToolOrder, tool) && tool.tool == CoopPoolTool::StackAndMerge && tool.sector == Drassen &&
		tool.merc == Id(Healthy), "stock's button for stacks");
	Answer(Kinds::Tidy);
	CHECK(Click(tools(1), true) && Asked(Kinds::Tidy, &ReadCoopPoolToolOrder, tool) && tool.tool == CoopPoolTool::AmmoToBoxes, "for boxes of rounds");
	Answer(Kinds::Tidy);
	Quiet("no more than that");

	std::puts("selling, throwing away, and who may");
	CoopItemScopeOrder scope;
	CHECK(PageWith(TheKits) && Click(AtPile(TheKits), false, ALT_DOWN) && Asked(Kinds::Sell, &ReadCoopItemScopeOrder, scope) &&
		scope.scope == CoopItemScope::Some && scope.from == CoopItemPlace::InSector(TheKits), "Alt sells one");
	Answer(Kinds::Sell);
	{
		const Down del(DEL);
		CHECK(Click(AtPile(TheKits), false, SHIFT_DOWN) && Asked(Kinds::Discard, &ReadCoopItemScopeOrder, scope) && scope.scope == CoopItemScope::Stack,
			"Shift and Del throw the stack away");
		Answer(Kinds::Discard);
	}
	{
		const Seen without = Look({0, 0, SCREEN_WIDTH, SCREEN_HEIGHT});
		const Down alt(ALT);
		CHECK(Frame() && without.dots != Look({0, 0, SCREEN_WIDTH, SCREEN_HEIGHT}).dots, "with Alt down the prices are there");
	}
	CHECK(PageWith(FarKnife) && Click(AtPile(FarKnife)) && !State().held && BoxSays() == L"Not reachable", "what nobody can reach stays there");
	Selected = OnTheRoad;
	CHECK(Frame() && PageWith(TheGun) && Click(AtPile(TheGun)) && !State().held && BoxSays() == L"Nick3 is not there", "nor can somebody on the road take it");
	Selected = Wounded;
	CHECK(Frame() && State().merc && Click(AtSlot(InHand)) && !State().held && BoxSays() == L"Not that one", "nor does the other player's merc give anything");
	Selected = Healthy;
	Head.battle = true;
	TellSector();
	CHECK(Frame() && PageWith(TheGun) && Click(AtPile(TheGun)) && !State().held && BoxSays() == L"No taking in battle", "nor anybody in a battle");
	Head.battle = false;
	TellSector();
	CHECK(Frame(), "it is over");
	Quiet("nothing of this was an order");
}

// Stock's menu over an empty pocket, which chooses out of the open sector.
struct MenuLine { std::uint32_t id = 0; Place at; };
std::vector<MenuLine> MenuLines()
{
	std::vector<MenuLine> lines;
	for (MOUSE_REGION* region = get_first_entry_in_MSYS_RegList(); region; region = get_next_entry_in_MSYS_RegList(region))
		if (region->PriorityLevel == POPUP_OPTION_PRIORITY && region->MovementCallback == &popupMouseMoveCallback)
			lines.push_back({region->IDNumber, Middle(*region)});
	std::sort(lines.begin(), lines.end(), [](const MenuLine& a, const MenuLine& b) { return a.id < b.id; });
	return lines;
}
void Menu()
{
	std::puts("stock's menu over an empty pocket");
	CHECK(!GunIn(Pocket) && Click(AtSlot(Pocket)) && State().menu && Posted.empty(), "a click on an empty pocket opens it");
	std::vector<MenuLine> lines = MenuLines();
	// The grenades, then the gun in the hand, and the magazines for it.
	CHECK(lines.size() == 3 && CoopClientMapInventoryCovers(1, 1), "with what goes in there, and it has the mouse");
	if (lines.size() == 3)
	{
		CHECK(Click(lines[1].at) && State().menu && Posted.empty(), "the gun's name is only a title");
		CHECK(Click(lines[2].at) && !State().menu, "a choice closes it");
		CoopMagazinesOrder magazines;
		CHECK(Asked(Kinds::Magazines, &ReadCoopMagazinesOrder, magazines) && magazines.sector == Drassen && magazines.merc == Id(Healthy) &&
			magazines.handle == TheCrate && magazines.box == Crate && magazines.magazine == CLIP38_6 && magazines.slot == Pocket, "and is the order");
		Answer(Kinds::Magazines);
	}
	CHECK(Frame() && Click(AtSlot(Pocket)) && State().menu && Key(ESC) && !State().menu && State().sector, "Esc closes the menu and nothing else");
	CHECK(Click(AtSlot(Pocket)) && State().menu && Click({1, 1, 1, 1}) && !State().menu && State().sector, "and so does a click beside it");
	Quiet("without an order");

	// The other hand: a menu of menus. The best knife is taken, even after somebody took it.
	CHECK(Click(AtSlot(SECONDHANDPOS)) && State().menu, "the empty hand has another");
	lines = MenuLines();
	CHECK(lines.size() == 4 && Click(lines[3].at) && State().menu && MenuLines().size() == 5, "a line of it opens the next");
	if (const std::vector<MenuLine> all = MenuLines(); all.size() == 5)
	{
		std::uint32_t bestKnife = 0;
		for (std::uint32_t handle = FirstKnife; handle <= Piles; ++handle)
			if (Pile(handle).item == COMBAT_KNIFE && (!bestKnife || Pile(handle).units.front().status > Pile(bestKnife).units.front().status)) bestKnife = handle;
		const INT16 best = Pile(bestKnife).units.front().status;
		for (CoopPoolItem& pile : Lying) if (pile.item.item == COMBAT_KNIFE && pile.item.units.front().status == best) pile = {};
		TellSector();
		CHECK(Frame() && State().menu, "it stays while the others go on");
		CoopItemMoveOrder move;
		CHECK(Click(all.back().at) && !State().menu && Asked(Kinds::Move, &ReadCoopItemMoveOrder, move) && move.best && move.item == COMBAT_KNIFE &&
			move.from.kind == CoopItemPlaceKind::Sector && (move.from.handle - bestKnife) % 90 == 0 &&
			move.to == CoopItemPlace::InSlot(Id(Healthy), SECONDHANDPOS) && !move.onto && !move.count, "the order names the one the player saw");
		Answer(Kinds::Move, 0, CoopBookOutcome::Stale);
		Fill();
		TellSector();
	}

	// Whatever takes the merc or the sector away takes the menu, too.
	CHECK(Frame() && Click(AtSlot(Pocket), false, CTRL_DOWN) && State().menu && MenuLines().size() == 7, "with Ctrl it has everything");
	Selected = Mechanic;
	CHECK(Frame() && !State().menu && MenuLines().empty(), "another merc: it is gone");
	Selected = Healthy;
	CHECK(Frame() && Click(AtSlot(Pocket)) && State().menu, "again");
	Head.battle = true;
	TellSector();
	CHECK(Frame() && !State().menu && Click(AtSlot(Pocket)) && !State().menu, "and none in a battle");
	Head.battle = false;
	TellSector();
	gGameSettings.fOptions[TOPTION_ENABLE_INVENTORY_POPUPS] = FALSE;
	CHECK(Frame() && Click(AtSlot(Pocket)) && !State().menu, "nor where the player does not want it");
	gGameSettings.fOptions[TOPTION_ENABLE_INVENTORY_POPUPS] = TRUE;
	Quiet("nothing else was asked");
	CHECK(!gpPocketPopupHost, "stock has its menu back");
}

// The two buttons for stock's gear templates, which are files of this computer.
void Gear()
{
	if (Width == 640) return;
	std::puts("gear templates");
	const auto button = [](std::size_t which) { return OfButton(static_cast<INT32>(guiMapInvenFilterButton[which])); };
	CHECK(Click(button(10)) && State().gearAsks && CoopClientMapInventoryAsks(), "the first asks for a name");
	for (const char letter : {'d', '/', 'u', 'y'}) CHECK(Key(static_cast<UINT32>(letter)) && State().gearAsks && Posted.empty(), "which takes all keys");
	CHECK(Key(ENTER) && !State().gearAsks && std::filesystem::exists(Templates / "duy.txt"), "and writes the file, by a name a file may have");
	CHECK(Click(button(10)) && Key('x') && Key(ESC) && !State().gearAsks && !std::filesystem::exists(Templates / "x.txt"), "Esc writes none");
	std::ofstream(Templates / ".hidden") << "1 2 3";
	CHECK(Click(button(11)) && State().gearListed, "the second lists them, but not what the computer hides");
	Place line;
	CoopGearOrder gear;
	CHECK(CoopClientGearLineOf(1, line) && CoopClientMapInventoryCovers(Middle(line).left, Middle(line).top) && Click(Middle(line)) &&
		Asked(Kinds::Gear, &ReadCoopGearOrder, gear), "a click on one is the order");
	CHECK(gear.sector == Drassen && gear.merc == Id(Healthy) && std::any_of(gear.pieces.begin(), gear.pieces.end(),
		[](const CoopGearPiece& piece) { return piece.slot == InHand && piece.item == SW38; }), "with what the merc had");
	Answer(Kinds::Gear);
	CHECK(Frame() && State().gearListed && CoopClientGearLineOf(0, line) && Click(Middle(line)) && Asked(Kinds::Gear, &ReadCoopGearOrder, gear) &&
		gear.pieces.empty(), "it stays for another, and stock's own is empty: only better things of the same kind");
	Answer(Kinds::Gear);
	CHECK(CoopClientGearLineOf(2, line) && !CoopClientGearLineOf(3, line) && CoopClientGearLineOf(2, line) && Click(Middle(line)) &&
		!State().gearListed, "Cancel closes it");
	Selected = OnTheRoad;
	CHECK(Frame() && Click(button(11)) && !State().gearListed && BoxSays() == L"Nobody here", "it is only for somebody who is there");
	Selected = Healthy;
	CHECK(Frame() && Click(button(11)) && State().gearListed && Key(ESC) && !State().gearListed && State().sector, "Esc closes the list first");
	Quiet("and no more");
}

void Boxed()
{
	std::puts("the item's box over them");
	CHECK(PageWith(TheGun) && Click(AtPile(TheGun), true), "a right-click on the gun in the sector");
	Box box = CaptureCoopClientItemBoxControls();
	CHECK(box.kind == Box::Kind::Box && box.item == SW38 && box.slot == NoItemBoxSlot && State().merc, "opens its box, over the merc's inventory");
	CHECK(Click(OfButton(static_cast<INT32>(guiMapInvenDoneButton))) && State().sector && BoxSays() == L"Box open", "which has to be closed first");
	Pile(TheGun).units.front().status = 33;
	TellSector();
	CHECK(Frame() && CoopClientItemBoxOpen(), "it follows the gun");
	Lying[TheGun - 1] = {};
	TellSector();
	CHECK(Frame() && !CoopClientItemBoxOpen(), "and closes when somebody takes it away");
	Fill();
	TellSector();
	CHECK(Frame(), "there again");

	// A silencer out of the sector onto the gun in a merc's hand.
	CHECK(PageWith(TheSilencer) && Click(AtPile(TheSilencer)) && State().held == SILENCER && Click(AtSlot(InHand)), "an attachment onto a gun");
	box = CaptureCoopClientItemBoxControls();
	CHECK(box.kind == Box::Kind::Box && box.item == SW38 && box.slot == InHand && !box.places.empty() && Posted.empty(), "opens the gun's box first");
	if (!box.places.empty())
	{
		CoopItemBoxMapOrder change;
		CHECK(Click(Spot(box.places[0])) && Asked(Kinds::Box, &ReadCoopItemBoxMapOrder, change) && change.change.act == ItemBoxAct::Attach &&
			change.from == CoopItemPlace::InSlot(Id(Healthy), InHand) && change.held == CoopItemPlace::InSector(TheSilencer) &&
			change.heldItem == SILENCER && change.change.place == 0, "a click on the place is the order");
		Answer(Kinds::Box, 0, CoopBookOutcome::Refused);
	}
	CHECK(Key(ESC) && !CoopClientItemBoxOpen() && PageWith(TheSilencer) && Click(AtPile(TheSilencer)) && !State().held, "closed, and the silencer put back");
	Quiet("nothing is left");
}

void Closing()
{
	std::puts("closing them");
	CoopAllItemsOrder all;
	CHECK(Key('E') && Asked(Kinds::All, &ReadCoopAllItemsOrder, all) && all.what == CoopAllItems::DropPockets && all.sector == Drassen, "E puts all down");
	Answer(Kinds::All);
	CHECK(Key('E', CTRL_DOWN) && Asked(Kinds::All, &ReadCoopAllItemsOrder, all) && all.what == CoopAllItems::TakeAll, "Ctrl+E");
	Answer(Kinds::All);
	CHECK(PageWith(TheGun) && Click(AtPile(TheGun)) && State().held == SW38, "something from the sector on the cursor");
	CHECK(Key(ESC) && State().sector && State().held == SW38, "keeps it open");
	CHECK(Click(AtPile(TheGun)) && Key(ESC) && !State().sector && !State().held, "then Esc closes it");
	CoopPoolOpenOrder open;
	CHECK(Asked(Kinds::Open, &ReadCoopPoolOpenOrder, open) && !open.sector.any(), "and the server hears that nobody looks any more");
	Head.sector = {};
	TellSector();
	Answer(Kinds::Open);
	CHECK(Frame() && Posted.empty() && !CoopClientMapInventoryHoldsTime(), "it sends nothing more");

	// Stock's Ctrl and a click in the merc's pocket opens the sector for it.
	Wear(Healthy, Pocket, Thing(COMBAT_KNIFE));
	CHECK(Frame() && State().merc && Click(AtSlot(Pocket), false, CTRL_DOWN) && State().sector && Asked(Kinds::Open, &ReadCoopPoolOpenOrder, open) &&
		open.sector == Drassen, "Ctrl and a click in a pocket opens the sector");
	Head.sector = Drassen;
	TellSector();
	Answer(Kinds::Open);
	CoopItemMoveOrder move;
	CHECK(Frame() && Asked(Kinds::Move, &ReadCoopItemMoveOrder, move) && move.to == CoopItemPlace::InSector() && move.item == COMBAT_KNIFE,
		"and when it is known the knife goes there");
	Answer(Kinds::Move);

	// A battle's panel closes everything.
	CHECK(Frame() && Click(AtSlot(InHand)) && State().held == SW38, "something of the merc's on the cursor");
	Shown.covered = true;
	CHECK(Frame() && !State().sector && !State().merc && !State().held, "stock's pre-battle panel closes both");
	Shown.covered = false;
	Posted.clear();
	Head.sector = {};
	TellSector();
	CHECK(Frame() && State().merc == Wide, "after it all is as at the beginning");
}

std::size_t Regions()
{
	std::size_t count = 0;
	for (MOUSE_REGION* region = get_first_entry_in_MSYS_RegList(); region; region = get_next_entry_in_MSYS_RegList(region)) ++count;
	return count;
}

int RunInventories(int argc, char** argv)
{
	Width = argc > 1 ? std::atoi(argv[1]) : 1024;
	Wide = Width == 1280;
	// Once and before anybody asks for a number.
	CHECK(InstallGameSimulationRandom(20261229) == GameSimulationRandomInstallError::None, "the game's own chance");
	GameContext& game = GetGameContext();
	const bool running = game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning();
	CHECK(running, "the runtime starts");
	if (!running) return 1;
	is_networked = is_client = is_server = false;
	gbPlayerNum = OUR_TEAM;
	Folder folder;
	DrawFiles(folder.root);
	DrawInventoryFiles(folder.root);
	Templates = folder.root / "GearTemplate";
	std::filesystem::create_directories(Templates);
	if (!InitializeMemoryManager() || !InitializeFileManager(NULL) || !Mount(folder.root))
	{
		std::puts("FAIL: no files");
		return 1;
	}
	if (Width == 640) Screen(_640x480, 640, 480, 640);
	else if (Width == 1280) Screen(_1280x720, 1280, 720, 800);
	else Screen(_1024x768, 1024, 768, 1024);
	gGameOptions.ubInventorySystem = Width == 640 ? INVENTORY_OLD : INVENTORY_NEW;
	gGameOptions.ubAttachmentSystem = Width == 640 ? ATTACHMENT_OLD : ATTACHMENT_NEW;
	gGameOptions.ubSquadSize = 6;
	gGameSettings.fOptions[TOPTION_ENHANCED_DESC_BOX] = TRUE;
	gGameSettings.fOptions[TOPTION_ENABLE_INVENTORY_POPUPS] = TRUE;
	gGameExternalOptions.iEnhancedDescriptionBox = 0;
	gGameExternalOptions.ubNumPItems = 3;
	gGameExternalOptions.iStrengthToLiftHalfKilo = 1.0f;
	// Stock divides by these, and no game has a 0 there.
	gGameExternalOptions.usHealthSubpointsToImprove = gGameExternalOptions.usStrengthSubpointsToImprove =
		gGameExternalOptions.usDexteritySubpointsToImprove = gGameExternalOptions.usAgilitySubpointsToImprove =
		gGameExternalOptions.usWisdomSubpointsToImprove = 50;
	gGameExternalOptions.usMarksmanshipSubpointsToImprove = gGameExternalOptions.usMedicalSubpointsToImprove =
		gGameExternalOptions.usMechanicalSubpointsToImprove = gGameExternalOptions.usLeadershipSubpointsToImprove =
		gGameExternalOptions.usExplosivesSubpointsToImprove = 25;
	gGameExternalOptions.usLevelSubpointsToImprove = 350;
	gGameExternalOptions.ubAssignmentUnitsPerDay = 24;
	gGameExternalOptions.ubTrainingSkillMax = 100;
	gGameExternalOptions.ubSelfTrainingDivisor = 1000;
	gGameExternalOptions.ubInstructedTrainingDivisor = 3000;
	gGameExternalOptions.ubDoctoringRateDivisor = 2400;
	gGameExternalOptions.ubRepairRateDivisor = 2500;
	gGameExternalOptions.ubCleaningRateDivisor = 500;
	APBPConstants[AP_MAXIMUM] = APBPConstants[BP_RATIO_RED_PTS_TO_NORMAL] = 100;
	MakeItems();
	MakeKit();
	if (!Start() || !InitMercPopupBox()) return 1;
	[[maybe_unused]] const auto screen = OverrideCurrentScreen(MAP_SCREEN);
	GetJa2SoldierRepository().initializeSlots();
	ResetJa2TacticalActorRosters();
	InitSquads();
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0};
	gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{static_cast<UINT16>(People - 1)};
	Campaign();

	// What the server says of its campaign to the first of two players: Wounded is the other's.
	Team = std::make_unique<CoopCampaignTeam>();
	const char* const wrong = CaptureDedicatedCoopCampaignTeam(*Team);
	if (wrong) std::printf("     %s\n", wrong);
	CHECK(!wrong && Team->memberCount == People, "the team list");
	Team->sessionEpoch = Team->revision = 1;
	CoopBookView view;
	view.player = Player(1);
	view.strategic = true;
	view.owners = {{Id(Wounded), Player(2)}};
	Publish(view, Characters);

	// From here on it is another computer.
	for (std::size_t person = 0; person < People; ++person)
	{
		TacticalActor& merc = Soldier(person);
		merc.inventory()[HANDPOS].initialize();
		merc.initialize();
		merc.identity().incarnation() = 0;
		merc.roster().active() = FALSE;
		gMercProfiles[FirstProfile + person] = MERCPROFILESTRUCT();
	}
	pVehicleList = nullptr;
	ubNumberOfVehicles = 0;
	bSelectedInfoChar = -1;
	RestoreJa2CampaignClock(86400, 86400);
	CHECK(GetCoopClientMercRecords().take(&PageNow), "the client reads the pages");
	for (const std::size_t person : {std::size_t{Healthy}, std::size_t{Mechanic}, std::size_t{Car}})
		if (const CoopMercItems* const items = CoopClientMercItems(Id(person))) Worn[person] = *items;
		else CHECK(false, "and has what the mercs wear");
	List = std::make_unique<FullEngineCoopClientMapTeam>();
	auto names = std::make_unique<FullEngineCoopClientMapTeam::Names>();
	List->show(22);
	List->synchronize(Team.get(), *names, true);
	CHECK(List->count() == People, "everybody is in the list");

	CoopClientItemBoxWords boxWords;
	boxWords.permanent = boxWords.merge = boxWords.wholeStack = boxWords.disarm = L"?";
	boxWords.tooMuchMoney = boxWords.moneyWithHeld = L"!";
	boxWords.yes = L"YES";
	boxWords.no = L"NO";
	boxWords.ok = L"OK";
	AttachCoopClientItemBox(boxWords);
	CoopClientMapInventoryWords words;
	words.notReachable = L"Not reachable";
	words.notThatMerc = L"Not that one";
	words.notThereToTake = L"%s is not there";
	words.notThereToDrop = L"%s cannot drop it there";
	words.battleTake = L"No taking in battle";
	words.battleDrop = words.battleBox = words.battleAttach = words.battleMerge = L"Not in battle";
	words.robotWeaponStays = words.robotAttachments = L"The robot keeps it";
	words.trash = L"Throw it away?";
	words.sellAll = L"Sell all?";
	words.deleteAll = L"Throw all away?";
	words.boxOpen = L"Box open";
	words.timeStands = L"Time stands";
	words.yes = L"YES";
	words.no = L"NO";
	words.gearName = L"Its name?";
	words.gearBattle = L"Not in battle";
	words.gearElsewhere = L"Nobody here";
	words.gearMore = L"More";
	words.gearCancel = L"Cancel";
	AttachCoopClientMapInventory(words);
	BoxTexts.ok = L"OK";
	SetCoopClientMapInventoryBook({&PageNow, [](CoopBookChapter chapter) { return Changes[chapter]; }, []() { return false; },
		[](std::uint16_t kind, const CoopBookWriter& order) {
			Posted.push_back({kind, order.bytes()});
			return true;
		}});

	const int buttons = Buttons();
	const std::size_t regions = Regions();
	OneMerc();
	OneTrunk();
	OneSector();
	Menu();
	Gear();
	Boxed();
	Closing();

	CloseCoopClientMapPeople();
	CHECK(!State().merc && !State().sector && Buttons() == buttons && Regions() == regions && !gpItemPointer && pInventoryPoolList.empty(),
		"at the end nothing of them stays");
	GetCoopClientMercRecords().clear();
	CHECK(game.commands().empty() && game.commandJournal().size() == 0, "and none of it was an order of the game's own");
	std::printf("co-op client in stock's inventories on the map, %d wide: %s\n", Width, failures ? "FAIL" : "PASS");
	return failures ? 1 : 0;
}
}

int main(int argc, char** argv)
{
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	int result = 1;
	try { result = RunInventories(argc, argv); }
	catch (const std::exception& error) { std::printf("FAIL: %s\n", error.what()); }
	catch (...) { std::puts("FAIL: an exception"); }
	// Without the game's own end, which takes its window and its tables down in another order.
	std::_Exit(result);
}
