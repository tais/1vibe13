// Stock's item description box on the co-op client, with everything that opens from it, over
// stock's own merc panel and without an installed game. Every class of item on every tab,
// every click that would change an item (it comes out as an order and changes nothing here),
// both answers to every question, and an item that changes while its box is open.
// Run as `640` (the old inventory and attachments), `1024` or `1280`.

// The pictures, the screen, the book and the four mercs are those of the panel's own test.
#define main StockPanelsMain
#include "native_coop_stock_panels_tests.cpp"
#undef main

#include "CoopClientItemBox.h"

#include "english.h"
#include "Interface Enhanced.h"
#include "ItemBoxHost.h"
#include "Keys.h"
#include "LaptopGate.h"
#include "Map Screen Interface.h"
#include "MercTextBox.h"
#include "popup_class.h"
#include "Quests.h"

extern OBJECTTYPE* gpItemDescObject;
extern MOUSE_REGION gInvDesc, gInvDescTransformRegion;
extern MOUSE_REGION gItemDescAttachmentRegions[];
extern POPUP* gItemDescTransformPopup;
extern UINT32 gINCOMPATIBLEATTACHMENTS_READ;
// Stock's messages about attachments, which are no reason to read the whole of its texts.
extern CHAR16 Message[][255];

namespace
{
using Controls = CoopClientItemBoxControls;
using Point = Controls::Point;
using Wish = CoopClientItemBoxWish;
using Act = ItemBoxAct;

constexpr UINT8 InHand = HANDPOS, Pocket = SMALLPOCK1POS, Other = SMALLPOCK2POS;
constexpr std::size_t NotBoth = 44, AlreadyAttached = 38, NotInThisSlot = 78;
bool NewInventory = false;

// A picture as stock keeps the backgrounds of its boxes.
void Pcx(const std::filesystem::path& file, int width, int height)
{
	std::vector<UINT8> bytes{10, 5, 1, 8};
	for (const int value : {0, 0, width - 1, height - 1, width, height}) Put16(bytes, static_cast<unsigned>(value));
	bytes.resize(65, 0);
	bytes.push_back(1);
	Put16(bytes, static_cast<unsigned>(width));
	bytes.resize(128, 0);
	for (std::size_t left = static_cast<std::size_t>(width) * static_cast<std::size_t>(height); left > 0;)
	{
		const std::size_t run = (std::min)(left, std::size_t{63});
		bytes.push_back(static_cast<UINT8>(0xc0 | run));
		bytes.push_back(2);
		left -= run;
	}
	bytes.resize(bytes.size() + 768, 60);
	std::ofstream output(file, std::ios::binary | std::ios::trunc);
	output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
	output.close();
	CHECK(output, "a background is written");
}

void DrawBoxFiles(const std::filesystem::path& root)
{
	const std::filesystem::path pictures = root / "INTERFACE";
	std::filesystem::create_directories(root / "BIGITEMS");
	for (const char* const name : {"gun00", "p1item00"}) Picture(root / "BIGITEMS" / (std::string(name) + ".sti"), 1, 60, 30, KitColour);
	for (const char* const name : {"infobox_interface", "infobox_background", "iteminfoc", "bullet", "ATTACHMENT_SLOT",
		"INFOBOX_Transform_Icon", "infobox", "info_bil", "popup", "itemdescdonebutton", "iteminfotabbutton",
		"iteminfotacticaltabbutton", "iteminfoadvancedbutton", "ItemInfoWeaponIcons", "ItemInfoAmmoIcons",
		"ItemInfoExplosiveIcons", "ItemInfoArmorIcons", "ItemInfoSecondaryIcons", "ItemInfoAdvancedIcons", "ItemInfoWH40KIcons",
		"popupbuttons", "PreferencesButtons", "msgboxicons", "msgboxiconskull"})
		Picture(pictures / (std::string(name) + ".sti"), 160, 16, 16, OtherColour);
	// The border of stock's questions, which it draws up to four from the edge.
	for (const char* const name : {"TactPopUp", "TactPopUpMain"}) Picture(pictures / (std::string(name) + ".sti"), 8, 4, 4, OtherColour);
	Picture(pictures / "extra_inventory.sti", 4, 60, 30, PanelColour);
	Pcx(pictures / "popupbackground.pcx", 640, 480);
	for (const char* const name : {"TactPopupBackground.pcx", "TactPopupBackgroundMain.pcx"}) Pcx(pictures / name, 350, 200);
}

struct Kind
{
	UINT16 item;
	UINT32 itemClass;
	const wchar_t* name;
};
constexpr std::array<Kind, 17> Kinds{{{SW38, IC_GUN, L"Revolver"}, {MORTAR, IC_LAUNCHER, L"Mortar"}, {COMBAT_KNIFE, IC_BLADE, L"Knife"},
	{THROWING_KNIFE, IC_THROWING_KNIFE, L"Dart"}, {BRASS_KNUCKLES, IC_PUNCH, L"Knuckles"}, {CLIP38_6, IC_AMMO, L"Rounds"},
	{HAND_GRENADE, IC_GRENADE, L"Grenade"}, {TNT, IC_BOMB, L"Charge"}, {SPECTRA_HELMET, IC_ARMOUR, L"Helmet"},
	{FIRSTAIDKIT, IC_MEDKIT, L"Bandages"}, {TOOLKIT, IC_KIT, L"Tools"}, {NIGHTGOGGLES, IC_FACE, L"Goggles"}, {KEY_1, IC_KEY, L"Key"},
	{SILENCER, IC_MISC, L"Silencer"}, {LOCKSMITHKIT, IC_KIT, L"Picks"}, {DETONATOR, IC_MISC, L"Timer"},
	{DEFAULT_VEST, IC_LBEGEAR, L"Vest"}}};

template<std::size_t Size>
void Write(CHAR16 (&place)[Size], const wchar_t* words)
{
	std::size_t at = 0;
	for (; at + 1 < Size && words[at]; ++at) place[at] = words[at];
	place[at] = 0;
}

void MakeMoreItems()
{
	Item[NOTHING].usItemClass = IC_NONE;
	for (const Kind& kind : Kinds)
	{
		INVTYPE& item = Item[kind.item];
		item.usItemClass = kind.itemClass;
		item.ubGraphicType = kind.itemClass == IC_GUN ? 0 : 1;
		item.ubPerPocket = 4;
		item.ubCoolness = 1;
		item.ubWeight = 5;
		Write(ItemNames[kind.item], kind.name);
	}
	// A size nothing here has: stock calls items of it illegal in the new inventory.
	gGameExternalOptions.guiOIVSizeNumber = 99;
	Item[MONEY].usItemClass = IC_MONEY;
	Item[MONEY].ubGraphicType = 1;
	Item[MONEY].ubCoolness = 1;
	Write(ItemNames[MONEY], L"Money");
	for (const UINT16 weapon : {SW38, MORTAR, COMBAT_KNIFE, THROWING_KNIFE, BRASS_KNUCKLES})
	{
		Item[weapon].ubClassIndex = weapon;
		Weapon[weapon].ubShotsPer4Turns = 10;
		Weapon[weapon].usRange = 150;
		Weapon[weapon].ubImpact = 20;
	}
	Weapon[SW38].ubCalibre = Magazine[0].ubCalibre = 1;
	Magazine[0].ubMagSize = 6;
	Weapon[MORTAR].ubMagSize = 1;
	// Without these a shot costs less than nothing, and stock's box takes that for a weapon
	// that was just thrown and shuts itself.
	for (FLOAT& pace : gItemSettings.fShotsPer4TurnsModifierGun) pace = 1.0f;
	gItemSettings.fShotsPer4TurnsModifierLauncher = gItemSettings.fShotsPer4TurnsModifierBlade =
		gItemSettings.fShotsPer4TurnsModifierPunch = gItemSettings.fShotsPer4TurnsModifierTentacle =
		gItemSettings.fShotsPer4TurnsModifierThrowKnife = 1.0f;
	// Stock reads past the end of a list that has nothing in it.
	Launchable[0][0] = MORTAR_SHELL;
	Launchable[0][1] = MORTAR;
	// The best of each kind of armour is what stock's tooltip compares with.
	for (const UINT16 best : {SPECTRA_HELMET, SPECTRA_HELMET_18, SPECTRA_VEST_18, SPECTRA_LEGGINGS_18, CERAMIC_PLATES})
		Item[best].ubClassIndex = 1;
	Armour[1].ubArmourClass = ARMOURCLASS_HELMET;
	Armour[1].ubProtection = 20;

	// A silencer, legs in its place and a laser for the gun, a timer for the charge.
	Item[LASERSCOPE] = Item[BIPOD] = Item[SILENCER];
	Write(ItemNames[LASERSCOPE], L"Laser");
	Write(ItemNames[BIPOD], L"Bipod");
	// A box of rounds; a test says of which kind.
	Item[CLIP9_30] = Item[CLIP38_6];
	Item[CLIP9_30].ubClassIndex = 2;
	Magazine[2].ubMagSize = 30;
	for (const UINT16 attachment : {SILENCER, BIPOD, LASERSCOPE, DETONATOR}) Item[attachment].usItemFlag |= ITEM_attachment;
	Item[SW38].ulAvailableAttachmentPoint = 3;
	Item[TNT].ulAvailableAttachmentPoint = 4;
	Item[SILENCER].ulAttachmentPoint = Item[BIPOD].ulAttachmentPoint = 1;
	Item[LASERSCOPE].ulAttachmentPoint = 2;
	Item[DETONATOR].ulAttachmentPoint = 4;
	Item[DETONATOR].attachmentclass = AC_DETONATOR;
	Item[SILENCER].nasAttachmentClass = Item[BIPOD].nasAttachmentClass = 2;
	Item[LASERSCOPE].nasAttachmentClass = 4;
	Item[DETONATOR].nasAttachmentClass = 8;
	Item[SW38].nasLayoutClass = Item[TNT].nasLayoutClass = 1;
	// The fourth takes nothing here; every item without places of its own has it, too.
	for (UINT16 slot = 1; slot <= 4; ++slot)
	{
		AttachmentSlots[slot].uiSlotIndex = slot;
		AttachmentSlots[slot].nasAttachmentClass = UINT64{1} << slot;
		AttachmentSlots[slot].nasLayoutClass = 1;
		AttachmentSlots[slot].usDescPanelPosX = static_cast<UINT16>(slot * 50 - 30);
		AttachmentSlots[slot].usDescPanelPosY = 10;
	}
	// The tools can be made into the picks, and that is all.
	Transform[0].usItem = TOOLKIT;
	Transform[0].usResult[0] = LOCKSMITHKIT;
	Write(Transform[0].szMenuRowText, L"Sort them");
	Transform[1].usItem = 0xffff;
	KeyTable[4].usItem = KEY_1;
	LockTable[3].usKeyItem = 4;

	Item[DEFAULT_VEST].ubClassIndex = 1;
	LBETYPE vest = LoadBearingEquipment[0];
	vest.lbeIndex = 1;
	vest.lbeClass = VEST_PACK;
	if (LoadBearingEquipment.size() < 2) LoadBearingEquipment.resize(2);
	LoadBearingEquipment[1] = vest;
}

// What the first merc carries, as the server tells it.
CoopMercItems Told;
void Tell()
{
	auto pages = WriteCoopMercItems(Told, BIGPOCK1POS);
	for (unsigned part = 0; part < pages.size(); ++part) Put(CoopBookChapter::MercItems, part, std::move(pages[part]));
	(void)GetCoopClientMercRecords().take(&PageOf);
	++View.revision;
}
void Carry(UINT8 slot, const OBJECTTYPE& object)
{
	auto place = std::find_if(Told.slots.begin(), Told.slots.end(), [&](const CoopItemPocket& pocket) { return pocket.place >= slot; });
	if (place == Told.slots.end() || place->place != slot) place = Told.slots.insert(place, CoopItemPocket{slot, {}});
	place->item = CaptureCoopItem(object);
	Tell();
}
void Drop(UINT8 slot) { Carry(slot, OBJECTTYPE{}); }

OBJECTTYPE Thing(UINT16 item, UINT8 count = 1, INT16 condition = 80)
{
	OBJECTTYPE object;
	MakeObject(object, item, count, condition);
	return object;
}
OBJECTTYPE Gun(UINT16 rounds = 5)
{
	OBJECTTYPE gun = Thing(SW38);
	gun[0]->data.gun.ubGunShotsLeft = rounds;
	gun[0]->data.gun.usGunAmmoItem = CLIP38_6;
	return gun;
}
void Fit(OBJECTTYPE& object, std::size_t place, UINT16 attachment)
{
	attachmentList& places = object[0]->attachments;
	// The gun has two places in the new system, and an empty one counts.
	const std::size_t most = NewInventory && object.usItem == SW38 ? 2 : place + 1;
	if (places.size() < most) places.resize(most);
	MakeObject(*std::next(places.begin(), static_cast<std::ptrdiff_t>(place)), attachment, 1, 90);
}

void Hold(UINT8 slot, UINT8 object = AnyItemBoxObject)
{
	View.heldSlot = slot;
	View.heldObject = object;
	CHECK(Frame(), "with something on the cursor");
}
void HoldNothing()
{
	View.heldSlot = 65535;
	View.heldObject = 255;
	CHECK(Frame(), "with nothing on the cursor");
}

Controls Seen()
{
	RenderCoopClientItemBoxQuestion(true);
	return CaptureCoopClientItemBoxControls();
}
bool Nothing()
{
	Wish wish;
	return !TakeCoopClientItemBoxWish(wish);
}
Wish Wanted()
{
	Wish wish;
	CHECK(TakeCoopClientItemBoxWish(wish) && Nothing(), "one wish, and no other");
	return wish;
}
bool Orders(const ItemBoxOrder& order, UINT16 arrives = 0, UINT8 arriving = 0)
{
	const Wish wish = Wanted();
	const bool same = wish.kind == Wish::Kind::Order && wish.merc == Id(0) && wish.order == order && wish.arrives == arrives &&
		wish.arriving == arriving && IsStructurallyValidItemBoxOrder(wish.order);
	if (!same)
	{
		const ItemBoxOrder& got = wish.order;
		std::printf("     wish %u: act %u slot %u object %u inside %u place %u held %u/%u choice %u item %u there %u, arrives %u of %u\n",
			static_cast<unsigned>(wish.kind), static_cast<unsigned>(got.act), got.slot, got.object, got.inside, got.place, got.heldSlot,
			got.heldObject, got.choice, got.item, got.there, wish.arriving, wish.arrives);
	}
	return same;
}

bool Press(Point point, bool right = false)
{
	if (point.x < 0) return false;
	(void)Click(point.x, point.y, right);
	return Frame();
}
Point Middle(const MOUSE_REGION& region)
{
	return {(region.RegionTopLeftX + region.RegionBottomRightX) / 2, (region.RegionTopLeftY + region.RegionBottomRightY) / 2};
}
Point Corner() { return {gInvDesc.RegionTopLeftX + 1, gInvDesc.RegionTopLeftY + 1}; }

void Answer(std::size_t which)
{
	const Controls box = Seen();
	CHECK(box.asks && which < box.answers.size(), "the question is on the screen");
	if (!box.asks || which >= box.answers.size()) return;
	InputAtom event{};
	event.uiParam = static_cast<UINT32>(box.answers[which].y) << 16 | static_cast<UINT32>(box.answers[which].x);
	event.usEvent = LEFT_BUTTON_DOWN;
	CHECK(HandleCoopClientItemBoxInput(event) && CoopClientItemBoxAsks(), "it takes the mouse");
	event.usEvent = LEFT_BUTTON_UP;
	CHECK(HandleCoopClientItemBoxInput(event) && !CoopClientItemBoxAsks(), "and has its answer when the button goes up");
	CHECK(!Seen().asks && Frame(), "then it is gone");
}
bool Key(UINT32 key, UINT16 with = 0)
{
	InputAtom event{};
	event.usEvent = KEY_DOWN;
	event.usParam = key;
	event.usKeyState = with;
	return HandleCoopClientItemBoxInput(event);
}

void Shut()
{
	CloseCoopClientItemBox();
	CHECK(Frame() && !CoopClientItemBoxOpen(), "nothing is open");
}

// Every class of item: the box opens, all its tabs are drawn, and it closes with a right-click.
void EveryClass()
{
	std::puts("every class of item");
	Carry(InHand, Thing(COMBAT_KNIFE));
	for (const Kind& kind : Kinds)
	{
		if (kind.itemClass == IC_LBEGEAR && !NewInventory) continue;
		std::printf("     item %u\n", kind.item);
		Carry(Pocket, kind.item == SW38 ? Gun() : Thing(kind.item));
		CHECK(Frame(), "the merc has it");
		const std::vector<std::uint8_t> before = Campaign();
		CHECK(OpenCoopClientItemPocket(Id(0), Pocket, false) && Frame(), "its box opens");
		const Controls box = Seen();
		CHECK(box.kind == Controls::Kind::Box && box.merc == Id(0) && box.slot == Pocket && box.item == kind.item && box.tab == 0 &&
			box.inside == NoItemBoxPlace && !box.asks, "on the thing itself");
		CHECK(gpItemDescObject && gpItemDescObject != &GetJa2SoldierRepository().resolve(0)->inventory()[Pocket], "which is a copy");
		CHECK(CoopClientItemBoxTakes(Corner().x, Corner().y) && !CoopClientItemBoxTakes(2, 2), "the mouse is the box's own over it");
		CHECK(box.tabs.size() == (NewInventory ? 3u : 0u), "stock's three tabs, but never on the smallest screen");
		for (std::size_t tab = 1; tab < box.tabs.size(); ++tab)
			CHECK(Press(box.tabs[tab]) && Seen().tab == tab, "each of them opens");
		if (NewInventory)
		{
			CHECK(Key(TAB, CTRL_DOWN) && Frame() && Seen().tab == 0, "Ctrl+Tab goes round");
			for (int steps = 0; steps < 4 && (steps == 0 || Seen().tab != 0); ++steps)
				CHECK(Key(TAB, CTRL_DOWN) && Frame(), "through all pages");
		}
		// Stock's box stays with its item: another pocket does nothing until it is closed.
		CHECK(OpenCoopClientItemPocket(Id(0), InHand, false) && Seen().slot == Pocket, "one box at a time");
		CHECK(Press(Corner(), true) && Seen().kind == Controls::Kind::None && !CoopClientItemBoxOpen(), "a right-click closes it");
		CHECK(Nothing() && Campaign() == before, "looking orders nothing and changes nothing");
	}
	CHECK(OpenCoopClientItemPocket(Id(0), Pocket, false) && Frame() && Key(ESC) && Frame() && !CoopClientItemBoxOpen(), "Esc closes it, too");
	Drop(Pocket);
	Drop(InHand);
	CHECK(!OpenCoopClientItemPocket(Id(0), Pocket, false), "an empty pocket has none");
}

void Attachments()
{
	std::puts("attachments");
	Carry(InHand, Gun());
	Carry(Other, Thing(SILENCER));
	Hold(Other);
	const std::vector<std::uint8_t> before = Campaign();
	CHECK(!OfferCoopClientItemBox(Id(0), Pocket), "over an empty pocket it is an ordinary click");
	CHECK(OfferCoopClientItemBox(Id(0), InHand) && Frame(), "with an attachment on the cursor the gun's box opens");
	Controls box = Seen();
	CHECK(box.kind == Controls::Kind::Box && box.item == SW38 && box.slot == InHand && box.places.size() >= 1 &&
		(!NewInventory || box.places.size() == 2), "with a place for each attachment");
	if (box.places.empty()) return Shut();

	ItemBoxOrder order;
	order.act = Act::Attach;
	order.slot = InHand;
	order.place = 0;
	order.item = SW38;
	order.heldSlot = Other;
	CHECK(Press(box.places[0]) && Orders(order), "a click on a place is the order to fit it");
	CHECK(Campaign() == before && CoopClientItemBoxOpen(), "and nothing more");

	// An attachment that never comes off again is asked about first.
	Item[SILENCER].inseparable = 1;
	CHECK(Press(box.places[0]) && Nothing(), "no order without the answer");
	CHECK(Seen().question == L"For ever?" && Seen().answers.size() == 2, "stock's question");
	Answer(1);
	CHECK(Nothing(), "No: nothing");
	CHECK(Press(box.places[0]), "again");
	Answer(0);
	ItemBoxOrder forever = order;
	forever.choice = 1;
	CHECK(Orders(forever), "Yes: the order says that the player knows");
	Item[SILENCER].inseparable = 0;

	// The server did it.
	OBJECTTYPE gun = Gun();
	Fit(gun, 0, SILENCER);
	Carry(InHand, gun);
	Drop(Other);
	HoldNothing();
	box = Seen();
	CHECK(box.kind == Controls::Kind::Box && box.item == SW38 && gpItemDescObject && (*gpItemDescObject)[0]->GetAttachmentAtIndex(0)->usItem == SILENCER,
		"the open box follows what the server says");
	CHECK(gItemDescAttachmentRegions[0].FastHelpText && std::wcsstr(gItemDescAttachmentRegions[0].FastHelpText, L"Silencer"),
		"with stock's tooltip on the place");

	order = {};
	order.act = Act::Detach;
	order.slot = InHand;
	order.place = 0;
	order.item = SW38;
	order.there = SILENCER;
	CHECK(Press(box.places[0]) && Orders(order, SILENCER, 1), "a click on it with an empty cursor takes it off");
	if (NewInventory) CHECK(Press(box.places[1]) && Nothing(), "and on an empty place nothing");

	// Its own box, and back.
	CHECK(Press(box.places[0], true), "a right-click on it");
	box = Seen();
	CHECK(box.kind == Controls::Kind::Box && box.item == SILENCER && box.inside == 0 && box.slot == InHand, "opens its own box");
	gun[0]->data.objectStatus = 70;
	Carry(InHand, gun);
	CHECK(Frame() && Seen().item == SILENCER && Seen().inside == 0, "which stays when the gun wears off");
	CHECK(Press(Corner(), true) && Seen().item == SW38 && Seen().inside == NoItemBoxPlace, "and a right-click there leads back to the gun");

	// Another attachment on the same place.
	Carry(Other, Thing(BIPOD));
	Hold(Other);
	order = {};
	order.act = Act::Attach;
	order.slot = InHand;
	order.place = 0;
	order.item = SW38;
	order.there = SILENCER;
	order.heldSlot = Other;
	CHECK(Press(Seen().places[0]) && Orders(order, SILENCER, 1), "an exchange says what the player saw there");
	Carry(Other, Thing(BIPOD, 3));
	Hold(Other);
	CHECK(Press(Seen().places[0]) && Orders(order), "with three of them two stay on the cursor, and the old one goes to a pocket");

	// What does not go there stock says itself, and there is nothing to order.
	const auto refused = [&](std::size_t place, std::size_t message) {
		CHECK(Press(Seen().places[place]), "a click with something that does not fit");
		const Wish wish = Wanted();
		std::wstring words = Message[message];
		words.resize((std::min)(words.size(), words.find(L'%')));
		CHECK(wish.kind == Wish::Kind::Tell && words.size() > 10 && wish.words.compare(0, words.size(), words) == 0, "stock says why");
	};
	Carry(Other, Thing(SILENCER));
	Hold(Other);
	refused(0, AlreadyAttached);
	if (NewInventory)
	{
		Carry(Other, Thing(LASERSCOPE));
		Hold(Other);
		refused(0, NotInThisSlot);
		order.place = 1;
		order.there = 0;
		CHECK(Press(Seen().places[1]) && Orders(order), "and beside it the laser goes on");
	}
	IncompatibleAttachments[0][0] = LASERSCOPE;
	IncompatibleAttachments[0][1] = SILENCER;
	gINCOMPATIBLEATTACHMENTS_READ = 1;
	Carry(Other, Thing(LASERSCOPE));
	Hold(Other);
	refused(Seen().places.size() - 1, NotBoth);
	gINCOMPATIBLEATTACHMENTS_READ = 0;
	IncompatibleAttachments[0][0] = IncompatibleAttachments[0][1] = 0;
	// A slot the held thing cannot lie in is no way to attach it, either: stock's gear.
	CHECK(CoopClientHeldItemMayLieIn(Id(0), InHand) && !CoopClientHeldItemMayLieIn(Id(0), HELMETPOS) &&
		CoopClientHeldItemMayLieIn(Id(1), HELMETPOS), "a laser lies in a hand and on no head");
	Drop(Other);
	HoldNothing();
	Shut();
}

void ItemChanges()
{
	std::puts("an item changes while its box is open");
	OBJECTTYPE gun = Gun();
	Carry(Pocket, gun);
	CHECK(Frame() && OpenCoopClientItemPocket(Id(0), Pocket, false) && Frame(), "a gun's box");
	if (NewInventory) CHECK(Press(Seen().tabs[1]) && Seen().tab == 1, "on its second tab");
	gun[0]->data.objectStatus = 40;
	Carry(Pocket, gun);
	CHECK(Frame() && CoopClientItemBoxOpen() && (*gpItemDescObject)[0]->data.objectStatus == 40, "it shows the new state");
	CHECK(Seen().tab == (NewInventory ? 1 : 0), "on the same tab");
	Carry(Other, Thing(FIRSTAIDKIT));
	CHECK(Frame() && CoopClientItemBoxOpen(), "something else changes: it stays");
	Carry(Pocket, Thing(COMBAT_KNIFE));
	CHECK(Frame() && !CoopClientItemBoxOpen() && Nothing(), "another thing in that pocket: it closes");
	CHECK(OpenCoopClientItemPocket(Id(0), Pocket, false) && Frame() && CoopClientItemBoxOpen(), "the knife's");
	Drop(Pocket);
	CHECK(Frame() && !CoopClientItemBoxOpen(), "gone: it closes");
	Drop(Other);

	// A question about a thing that is no longer there is no question.
	Carry(InHand, Thing(CLIP38_6, 1, 3));
	Carry(Other, Thing(CLIP38_6, 1, 2));
	Hold(Other);
	CHECK(OfferCoopClientItemBox(Id(0), InHand) && Seen().asks, "stock asks whether two shall become one");
	Carry(InHand, Thing(COMBAT_KNIFE));
	CHECK(Frame() && !Seen().asks && Nothing(), "one of them is another thing now: nobody has to answer");
	Drop(Other);
	HoldNothing();
	CHECK(OpenCoopClientItemPocket(Id(0), InHand, false) && Frame() && CoopClientItemBoxOpen(), "a box");
	View.merc = Id(1);
	CHECK(Frame() && !CoopClientItemBoxOpen(), "goes with the panel of its merc");
	View.merc = Id(0);
	CHECK(Frame(), "and back");
}

void Merging()
{
	std::puts("two things become one");
	Carry(InHand, Thing(CLIP38_6, 1, 3));
	Carry(Other, Thing(CLIP38_6, 1, 2));
	Hold(Other);
	const std::vector<std::uint8_t> before = Campaign();
	ItemBoxOrder order;
	order.act = Act::Merge;
	order.slot = InHand;
	order.item = CLIP38_6;
	order.heldSlot = Other;
	CHECK(OfferCoopClientItemBox(Id(0), InHand) && Seen().asks && Seen().question == L"Make one?" && Nothing(), "stock's question");
	CHECK(Key('x') && CoopClientItemBoxAsks(), "it takes every key");
	CHECK(Key('y') && !CoopClientItemBoxAsks() && Orders(order), "Yes is the order");
	CHECK(OfferCoopClientItemBox(Id(0), InHand), "again");
	Answer(1);
	const Wish wish = Wanted();
	CHECK(wish.kind == Wish::Kind::Place && wish.slot == InHand && wish.merc == Id(0), "No is stock's ordinary click");
	CHECK(OfferCoopClientItemBox(Id(0), InHand) && Key(ENTER) && Orders(order), "Enter is yes");
	CHECK(OfferCoopClientItemBox(Id(0), InHand) && Key(ESC) && Wanted().kind == Wish::Kind::Place, "and Esc no");
	CHECK(Campaign() == before, "nothing here became one");
	Carry(Pocket, Thing(CLIP38_6, 1, 3));
	CHECK(Frame() && !OfferCoopClientItemBox(Id(0), Pocket) && Nothing(), "in a pocket stock does not ask");
	Drop(Pocket);
	Drop(Other);
	Drop(InHand);
	HoldNothing();
}

void Ammunition()
{
	std::puts("the ammunition button");
	Carry(Pocket, Gun(5));
	Carry(Other, Thing(CLIP38_6, 1, 6));
	CHECK(Frame() && CoopClientPocketGunLoaded(Id(0), Pocket) && !CoopClientPocketGunLoaded(Id(0), Other), "a loaded gun");
	CHECK(OpenCoopClientItemPocket(Id(0), Pocket, false) && Frame(), "its box");
	ItemBoxOrder order;
	order.act = Act::Ammunition;
	order.slot = Pocket;
	order.item = SW38;
	order.there = 5;
	CHECK(Press(Seen().ammunition) && Orders(order, CLIP38_6, 1), "with an empty cursor the rounds come out");
	CHECK(!CoopClientItemBoxOpen(), "and in a battle the box closes, as stock's does");
	Hold(Other);
	CHECK(OpenCoopClientItemPocket(Id(0), Pocket, false) && Frame(), "with a magazine on the cursor");
	order.heldSlot = Other;
	CHECK(Press(Seen().ammunition) && Orders(order, CLIP38_6, 1), "it goes in, and the old one comes out");
	Carry(Other, Thing(FIRSTAIDKIT));
	Hold(Other);
	order.heldSlot = NoItemBoxSlot;
	CHECK(OpenCoopClientItemPocket(Id(0), Pocket, false) && Frame() && Press(Seen().ammunition) && Orders(order, CLIP38_6, 1),
		"bandages do not go in: they stay on the cursor, and the rounds come out all the same");
	Magazine[2].ubCalibre = 2;
	Carry(Other, Thing(CLIP9_30));
	Hold(Other);
	CHECK(OpenCoopClientItemPocket(Id(0), Pocket, false) && Frame() && Press(Seen().ammunition) && Orders(order, CLIP38_6, 1),
		"nor do the rounds of another gun");
	Carry(Other, Thing(CLIP38_6, 3, 6));
	Hold(Other);
	order.heldSlot = Other;
	CHECK(OpenCoopClientItemPocket(Id(0), Pocket, false) && Frame() && Press(Seen().ammunition) && Orders(order),
		"of three magazines two stay on the cursor, and the old one goes to a pocket");
	// Stock fills no gun out of a box of rounds, and its own box stays open.
	Magazine[2].ubCalibre = 1;
	Magazine[2].ubMagType = AMMO_BOX;
	Carry(Other, Thing(CLIP9_30));
	Hold(Other);
	CHECK(OpenCoopClientItemPocket(Id(0), Pocket, false) && Frame() && Press(Seen().ammunition) && Orders(order) && CoopClientItemBoxOpen(),
		"a box of rounds is for the server to refuse, in words");
	Magazine[2].ubMagType = 0;
	Drop(Other);
	HoldNothing();
	Shut();
	Carry(Pocket, Gun(0));
	CHECK(Frame() && OpenCoopClientItemPocket(Id(0), Pocket, false) && Frame() && Press(Seen().ammunition) && Nothing(), "an empty gun has nothing");
	Shut();
	Drop(Pocket);
}

void Stack()
{
	std::puts("the stack popup");
	Carry(Pocket, Thing(FIRSTAIDKIT, 3));
	CHECK(Frame(), "three in a pocket");
	const std::vector<std::uint8_t> before = Campaign();
	CHECK(OpenCoopClientItemPocket(Id(0), Pocket, false) && Frame(), "a right-click on them");
	Controls stack = Seen();
	CHECK(stack.kind == Controls::Kind::Stack && stack.cells.size() == 3 && stack.slot == Pocket && CoopClientItemBoxTakes(2, 2),
		"opens stock's popup, which has the whole mouse");
	CHECK(Press(stack.cells[1]), "a click on the second");
	Wish wish = Wanted();
	CHECK(wish.kind == Wish::Kind::Lift && wish.slot == Pocket && wish.object == 1 && CoopClientItemBoxOpen(), "lifts that one");
	Hold(Pocket, 1);
	stack = Seen();
	CHECK(stack.kind == Controls::Kind::Stack && stack.cells.size() == 2, "it hangs on the cursor and is gone from the popup");
	CHECK(Press(stack.cells[0]), "a click with it");
	wish = Wanted();
	CHECK(wish.kind == Wish::Kind::Place && wish.slot == Pocket, "puts it back");
	CHECK(Campaign() == before, "nothing of this changed the stack");
	HoldNothing();
	Carry(Pocket, Thing(FIRSTAIDKIT, 2));
	CHECK(Frame() && Seen().kind == Controls::Kind::Stack && Seen().cells.size() == 2, "one is used up: the popup follows");
	CHECK(Press(Seen().cells[1], true), "a right-click on the second");
	const Controls box = Seen();
	CHECK(box.kind == Controls::Kind::Box && box.item == FIRSTAIDKIT && box.object == 1, "opens the box of that one");
	Shut();
	CHECK(OpenCoopClientItemPocket(Id(0), Pocket, true) && Frame() && Seen().kind == Controls::Kind::Box && Seen().object == 0,
		"with Ctrl the box opens at once");
	Shut();
	Drop(Pocket);
}

void Money()
{
	std::puts("the money box");
	OBJECTTYPE money = Thing(MONEY);
	money[0]->data.money.uiMoneyAmount = 1550;
	Carry(Pocket, money);
	CHECK(Frame() && OpenCoopClientItemPocket(Id(0), Pocket, false) && Frame(), "a bundle of money");
	Controls box = Seen();
	CHECK(box.money && box.remaining == 1550 && box.removing == 0 && box.moneyButtons.size() == 4, "all of it is there");
	if (box.moneyButtons.size() != 4) return Shut();
	CHECK(Press(box.moneyButtons[0]) && Press(box.moneyButtons[1]) && Press(box.moneyButtons[2]) && Seen().removing == 1110 &&
		Seen().remaining == 440, "a thousand, a hundred, ten");
	CHECK(Press(box.moneyButtons[0]) && Seen().removing == 1110, "no more than there is");
	CHECK(Press(box.moneyButtons[2], true) && Seen().removing == 1100, "a right-click puts it back");
	CHECK(Press(box.moneyButtons[3]), "done");
	Wish wish = Wanted();
	CHECK(wish.kind == Wish::Kind::TakeMoney && wish.slot == Pocket && wish.amount == 1100 && !CoopClientItemBoxOpen(), "is what it asks for");
	Carry(Other, Thing(SILENCER));
	Hold(Other);
	CHECK(OpenCoopClientItemPocket(Id(0), Pocket, false), "with something on the cursor");
	wish = Wanted();
	CHECK(wish.kind == Wish::Kind::Tell && wish.words == L"Hands full" && !CoopClientItemBoxOpen(), "stock says why not");
	Drop(Other);
	HoldNothing();
	Drop(Pocket);

	static std::uint32_t balance;
	balance = 21000;
	CHECK(OpenCoopClientMoneyBox(Id(0), []() -> std::uint32_t { return balance; }) && Frame(), "the money of the account");
	box = Seen();
	CHECK(box.money && box.remaining == 21000 && box.slot == NoItemBoxSlot, "all of it");
	for (int thousand = 0; thousand < 20; ++thousand) CHECK(Press(box.moneyButtons[0]), "a thousand");
	CHECK(Seen().removing == 20000 && !Seen().asks, "as much as fits into a pocket");
	CHECK(Press(box.moneyButtons[0]) && Seen().asks && Seen().question == L"Too much" && Seen().answers.size() == 1, "and no more: stock says so");
	Answer(0);
	balance = 5000;
	CHECK(Frame() && Seen().removing == 5000 && Seen().remaining == 0, "the other player spent it: there is less to take");
	CHECK(Press(box.moneyButtons[3]), "done");
	wish = Wanted();
	CHECK(wish.kind == Wish::Kind::TakeMoney && wish.slot == NoItemBoxSlot && wish.amount == 5000, "off the account");
	Shut();
}

void KeyRing()
{
	std::puts("the key ring");
	CoopMercSheet sheet;
	CHECK(ReadCoopMercSheet(PageOf(CoopBookChapter::MercSheets, 0)->bytes, sheet), "the merc's sheet");
	sheet.keys = {{3, 2}};
	Put(CoopBookChapter::MercSheets, 0, WriteCoopMercSheet(sheet));
	Tell();
	CHECK(Frame() && OpenCoopClientKeyRing(Id(0)) && Frame(), "the ring opens");
	Controls ring = Seen();
	CHECK(ring.kind == Controls::Kind::Ring && ring.cells.size() == 28 && CoopClientItemBoxTakes(2, 2), "with all its places");
	if (ring.cells.size() < 2) return Shut();
	ItemBoxOrder order;
	order.act = Act::KeysOff;
	order.place = 0;
	order.choice = 1;
	order.item = 4;
	CHECK(Press(ring.cells[0]) && Orders(order, KEY_1, 1), "a click takes one key off");
	CHECK(Press(ring.cells[1]) && Nothing(), "where none is, nothing");
	CHECK(Press(ring.cells[0], true) && Seen().kind == Controls::Kind::Box && Seen().item == KEY_1, "a right-click opens the key's box");
	CHECK(Key(ESC) && Frame() && Seen().kind == Controls::Kind::Ring, "Esc leads back to the ring");
	OBJECTTYPE key = Thing(KEY_1);
	key[0]->data.key.ubKeyID = 3;
	Carry(Other, key);
	Hold(Other);
	order = {};
	order.act = Act::KeysOn;
	order.place = 1;
	order.heldSlot = Other;
	order.item = 4;
	CHECK(Press(Seen().cells[1]) && Orders(order), "a key on the cursor goes on");
	Drop(Other);
	HoldNothing();
	CHECK(Key(ESC) && Frame() && !CoopClientItemBoxOpen(), "and Esc closes the ring");
}

// Stock's menu on the picture of the item.
bool Menu(std::size_t line = 0)
{
	if (!Press(Middle(gInvDescTransformRegion)) || !Seen().menu || !gItemDescTransformPopup) return false;
	return Press(Middle(gItemDescTransformPopup->MenuRegion[line]));
}

void Transformations()
{
	std::puts("the transformation menu");
	Carry(Pocket, Thing(TOOLKIT));
	CHECK(Frame() && OpenCoopClientItemPocket(Id(0), Pocket, false) && Frame(), "a box");
	CHECK(Press(Middle(gInvDescTransformRegion)) && Seen().menu && CoopClientItemBoxTakes(2, 2), "a click on the picture opens the menu");
	CHECK(Click(2, 2).action == Action::None && Frame() && !Seen().menu && Nothing(), "beside it: it goes");
	ItemBoxOrder order;
	order.act = Act::Transform;
	order.slot = Pocket;
	order.item = TOOLKIT;
	order.there = LOCKSMITHKIT;
	CHECK(Menu() && !Seen().menu && Orders(order), "its line is the order");
	Carry(Pocket, Thing(LOCKSMITHKIT));
	CHECK(Frame() && Seen().kind == Controls::Kind::Box && Seen().item == LOCKSMITHKIT, "this player's own change keeps the box open");
	Shut();

	Carry(Pocket, Thing(TOOLKIT, 2));
	CHECK(Frame() && OpenCoopClientItemPocket(Id(0), Pocket, true) && Frame() && Menu() && Nothing(), "two of them");
	CHECK(Seen().asks && Seen().question == L"All 2?", "stock asks whether all");
	Answer(1);
	CHECK(Nothing() && Menu(), "No: nothing");
	Answer(0);
	CHECK(Orders(order), "Yes: the order");
	Shut();

	std::puts("bombs");
	OBJECTTYPE charge = Thing(TNT);
	Fit(charge, 0, DETONATOR);
	Carry(Pocket, charge);
	order = {};
	order.act = Act::Arm;
	order.slot = Pocket;
	order.item = TNT;
	order.choice = 2;
	CHECK(Frame() && OpenCoopClientItemPocket(Id(0), Pocket, false) && Frame() && Menu() && Nothing(), "a charge with a timer");
	CHECK(Seen().asks && Seen().question == L"When?" && Seen().answers.size() == 4, "stock's four buttons");
	Answer(1);
	CHECK(Orders(order), "the second one");
	CHECK(Menu() && Seen().asks && Key(ESC) && !Seen().asks && Nothing(), "Esc arms nothing");
	charge[0]->data.misc.bDetonatorType = BOMB_TIMED;
	Carry(Pocket, charge);
	CHECK(Frame() && Menu() && Seen().question == L"Disarm?", "now it is armed");
	Answer(0);
	order.act = Act::Disarm;
	order.choice = 0;
	CHECK(Orders(order), "and can be disarmed");
	Shut();
	Carry(Pocket, Thing(HAND_GRENADE));
	order.act = Act::SetOff;
	order.item = HAND_GRENADE;
	CHECK(Frame() && OpenCoopClientItemPocket(Id(0), Pocket, false) && Frame() && Menu() && Orders(order), "a grenade goes off in the hand");
	Shut();
	Item[HAND_GRENADE].ubCursor = TOSSCURS;
	Explosive[Item[HAND_GRENADE].ubClassIndex].ubType = EXPLOSV_NORMAL;
	order.act = Act::GrenadeMode;
	order.choice = 1;
	CHECK(OpenCoopClientItemPocket(Id(0), Pocket, false) && Frame() && Menu(1) && Orders(order), "or is told to wait");
	OBJECTTYPE grenade = Thing(HAND_GRENADE);
	grenade[0]->data.sObjectFlag |= DELAYED_GRENADE_EXPLOSION;
	Carry(Pocket, grenade);
	order.choice = 0;
	CHECK(Frame() && Menu(1) && Orders(order), "and the same line takes it back");
	Shut();

	std::puts("a box of rounds");
	Magazine[2].ubMagType = AMMO_BOX;
	Carry(Pocket, Thing(CLIP9_30));
	order = {};
	order.act = Act::SplitCrate;
	order.slot = Pocket;
	order.item = CLIP9_30;
	CHECK(Frame() && OpenCoopClientItemPocket(Id(0), Pocket, false) && Frame() && Menu() && Nothing(), "is not split in a battle");
	Shut();
	const TacticalWorldSnapshot* const battle = View.snapshot;
	const TacticalWorldSnapshot peace = Battle((WORLD_ROWS / 2) * WORLD_COLS + WORLD_COLS / 2, OUR_TEAM, 80, false);
	View.snapshot = &peace;
	++View.revision;
	CHECK(Frame() && OpenCoopClientItemPocket(Id(0), Pocket, false) && Frame() && Menu() && Orders(order), "but when it is quiet");
	Shut();
	View.snapshot = battle;
	++View.revision;
	CHECK(Frame(), "the battle again");
	Magazine[2].ubMagType = 0;
	Drop(Pocket);
}

void HandKeys()
{
	std::puts("the keys for the thing in hand");
	Carry(InHand, Thing(TOOLKIT));
	CHECK(Frame(), "tools in hand");
	ItemBoxOrder order;
	order.act = Act::Transform;
	order.slot = InHand;
	order.item = TOOLKIT;
	order.there = LOCKSMITHKIT;
	ChangeCoopClientHandItem(Id(0), CoopClientHandChange::Item);
	Wish wish = Wanted();
	CHECK(wish.kind == Wish::Kind::Order && wish.order == order && wish.words == L"Sort them", "the order, and stock's line about it");
	ChangeCoopClientHandItem(Id(0), CoopClientHandChange::Scope);
	CHECK(Nothing(), "tools have no scope");
	Hold(InHand);
	ChangeCoopClientHandItem(Id(0), CoopClientHandChange::Item);
	CHECK(Nothing(), "what hangs on the cursor is not in hand");
	Drop(InHand);
	HoldNothing();
}

// After the first visit to the laptop stock's functions tell the client's copy of the campaign
// nothing any more, not even that this player knows how attaching works.
void AfterTheLaptop()
{
	std::puts("after a visit to the laptop");
	Carry(InHand, Gun());
	Carry(Other, Thing(SILENCER));
	Hold(Other);
	gLaptopGate.mirror = true;
	gubFact[FACT_ATTACHED_ITEM_BEFORE] = FALSE;
	CHECK(OfferCoopClientItemBox(Id(0), InHand) && Frame() && Seen().kind == Controls::Kind::Box, "the gun's box, with an attachment held");
	CHECK(!IsTheInterfaceFastHelpTextActive(), "and stock's first words about attachments, which stop its clock, stay away");
	Shut();
	gLaptopGate.mirror = false;
	Drop(Other);
	Drop(InHand);
	HoldNothing();
}

// A click on another screen, which has its own mouse.
void Poke(Point point)
{
	{
		const CoopClientItemBoxHands hands;
		for (const UINT16 event : {LEFT_BUTTON_DOWN, LEFT_BUTTON_UP})
		{
			gfLeftButtonState = event == LEFT_BUTTON_DOWN;
			MouseSystemHook(event, static_cast<UINT16>(point.x), static_cast<UINT16>(point.y), gfLeftButtonState, FALSE);
		}
	}
	SettleCoopClientItemBox();
}

// Another screen: the thing lies anywhere, and the box stands where that screen says.
void Elsewhere()
{
	std::puts("on another screen");
	static CoopItem pile;
	pile = CaptureCoopItem(Gun());
	CoopClientItemBoxThing thing;
	thing.merc = Id(0);
	thing.find = []() -> const CoopItem* { return &pile; };
	thing.screen = CoopClientItemBoxScreen::Map;
	thing.x = thing.y = 20;
	CloseCoopClientStockPanels();
	FollowCoopClientItemBox(Id(0), {});
	const int buttons = Buttons();
	CHECK(OpenCoopClientItemBox(thing), "it opens");
	DrawCoopClientItemBox(true);
	Controls box = Seen();
	CHECK(box.kind == Controls::Kind::Box && box.slot == NoItemBoxSlot && box.item == SW38 && box.left == 20 && box.top == 20 &&
		CoopClientItemBoxTakes(25, 25), "where it was asked to");
	CHECK(GetCurrentScreen() == GAME_SCREEN, "and the game's own screen is what it was");
	pile.units.front().status = 33;
	FollowCoopClientItemBox(Id(0), {});
	DrawCoopClientItemBox(false);
	CHECK(CoopClientItemBoxOpen() && (*gpItemDescObject)[0]->data.objectStatus == 33, "it follows the thing there");
	// Something else of the sector hangs on the cursor, in no pocket of the merc either.
	static CoopItem loose;
	loose = CaptureCoopItem(Thing(SILENCER));
	CoopClientItemBoxHeld held;
	held.item = &loose;
	FollowCoopClientItemBox(Id(0), held);
	loose = {};
	DrawCoopClientItemBox(true);
	box = Seen();
	CHECK(!box.places.empty(), "the gun has its places");
	if (box.places.empty()) return CloseCoopClientItemBox();
	Poke(box.places[0]);
	const Wish wish = Wanted();
	CHECK(wish.kind == Wish::Kind::Order && wish.order.act == Act::Attach && wish.order.slot == NoItemBoxSlot && wish.order.place == 0 &&
		wish.order.item == SW38 && wish.order.heldSlot == NoItemBoxSlot, "it is to go onto the gun; the screen knows where both are");
	pile = {};
	FollowCoopClientItemBox(Id(0), {});
	CHECK(!CoopClientItemBoxOpen() && Nothing(), "until it is gone");
	pile = CaptureCoopItem(Gun());
	thing.mayChange = false;
	CHECK(OpenCoopClientItemBox(thing), "a dealer's thing");
	Poke(Seen().ammunition);
	CHECK(CoopClientItemBoxOpen() && Nothing(), "is only to look at");
	CloseCoopClientItemBox();
	CHECK(!CoopClientItemBoxOpen() && Buttons() == buttons, "and nothing of it stays");
	// The laptop takes stock's soldiers and the contents of all packs for its own copy.
	CHECK(OpenCoopClientItemBox(thing), "a box with no panel under it");
	FollowCoopClientItemBox(Id(0), held);
	CHECK(CoopClientItemBoxOpen() && ItemBoxHosted(), "is up");
	ReleaseCoopClientStockPanels();
	CHECK(!CoopClientItemBoxOpen() && !gpItemDescObject && !ItemBoxHosted() && Buttons() == buttons,
		"and goes when the laptop comes, before its records do");
}

const wchar_t* BombWords(HandItemQuestion question) { return question == HandItemQuestion::Timer ? L"When?" : L"Which?"; }

int RunBox(int argc, char** argv)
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
	Told.merc = Id(0);
	Told.full = true;

	CoopClientItemBoxWords words;
	words.permanent = L"For ever?";
	words.merge = L"Make one?";
	words.wholeStack = L"All %d?";
	words.disarm = L"Disarm?";
	words.tooMuchMoney = L"Too much";
	words.moneyWithHeld = L"Hands full";
	words.yes = L"YES";
	words.no = L"NO";
	words.ok = L"OK";
	words.bomb = BombWords;
	AttachCoopClientItemBox(words);

	const TacticalWorldSnapshot battle = Battle(grid, OUR_TEAM);
	View.snapshot = &battle;
	View.world = View.revision = 1;
	View.own = Mine.data();
	View.ownCount = Mine.size();
	View.selected = View.merc = Id(0);
	View.worldSeconds = 86400 + 8 * 3600;
	View.turnWords = TurnWords;
	gusSelectedSoldier = SoldierID{0};
	CHECK(Frame() && CoopClientMercPanelShown() && !CoopClientItemBoxOpen(), "stock's merc panel");
	const int buttons = Buttons();
	const std::size_t packs = LBEArray.size();

	EveryClass();
	Attachments();
	ItemChanges();
	Merging();
	Ammunition();
	Stack();
	Money();
	KeyRing();
	Transformations();
	HandKeys();
	AfterTheLaptop();
	CHECK(Frame() && Buttons() == buttons && LBEArray.size() == packs && !gpItemPointer, "nothing of all the boxes stays");
	Elsewhere();

	CloseCoopClientStockPanels();
	GetCoopClientMercRecords().clear();
	CHECK(game.commands().empty() && game.commandJournal().size() == 0, "the box itself gives no order");
	std::printf("co-op client in stock's item box, %d wide: %s\n", width, failures ? "FAIL" : "PASS");
	return failures ? 1 : 0;
}
}

// The shop's test has all of this and a main of its own (native_coop_client_shop_tests.cpp).
#ifndef COOP_ITEM_BOX_MAIN
#define COOP_ITEM_BOX_MAIN main
#endif
int COOP_ITEM_BOX_MAIN(int argc, char** argv)
{
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	int result = 1;
	try { result = RunBox(argc, argv); }
	catch (const std::exception& error) { std::printf("FAIL: %s\n", error.what()); }
	catch (...) { std::puts("FAIL: an exception"); }
	// Without the game's own end, which takes its window and its tables down in another order.
	std::_Exit(result);
}
