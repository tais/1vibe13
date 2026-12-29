#include "CoopClientItemGestures.h"

#include "CoopClientBook.h"
#include "CoopClientItemBox.h"
#include "CoopClientItemGesturePlan.h"
#include "CoopClientMercRecords.h"
#include "CoopClientStockBox.h"
#include "CoopClientStockPanels.h"
#include "FullEngineCoopClientRuntime.h"
#include "FullEngineCoopClientPresentationInput.h"
#include "FullEngineCoopClientPresentationInventory.h"
#include "FullEngineCoopClientPresentationRuntime.h"

#include "Animation Data.h"
#include "Cursor Control.h"
#include "Cursors.h"
#include "Font Control.h"
#include "Font.h"
#include "GameSettings.h"
#include "Interface Items.h"
#include "Isometric Utils.h"
#include "Item Types.h"
#include "Items.h"
#include "Map Information.h"
#include "Points.h"
#include "TacticalActor.h"
#include "TacticalEntityHost.h"
#include "english.h"
#include "input.h"
#include "local.h"
#include "physics.h"
#include "renderworld.h"
#include "tiledef.h"
#include "worlddef.h"

#include <array>
#include <cstdio>
#include <string>
#include <utility>

using namespace CoopSession;
using namespace CoopClientItemPlan;
using namespace CoopClientStockBox;

extern STR16 szTacticalInventoryDialogString[];

namespace
{
CoopClientItemHands hands;
std::uint64_t world = 0;

void Tell(const wchar_t* text) noexcept
{
	if (hands.tell && text && *text) hands.tell(text);
}

// ---- what the mercs carry ----

const CoopItem* ItemAt(TacticalEntityId merc, std::uint16_t place) noexcept
{
	const CoopMercItems* const items = merc.valid() ? CoopClientMercItems(merc) : nullptr;
	if (!items || !items->full) return nullptr;
	for (const CoopItemPocket& pocket : items->slots)
		if (pocket.place == place) return pocket.item.exists() ? &pocket.item : nullptr;
	return nullptr;
}
std::uint32_t MarkAt(TacticalEntityId merc, std::uint16_t place) noexcept
{
	const CoopItem* const item = ItemAt(merc, place);
	return item ? CoopItemMark(*item) : 0;
}
// A merc nobody told of yet has no empty pockets, only unknown ones.
bool Known(TacticalEntityId merc) noexcept
{
	const CoopMercItems* const items = merc.valid() ? CoopClientMercItems(merc) : nullptr;
	return items && items->full;
}

bool Holding(const CoopClientItemView& view) noexcept { return view.heldSlot < MaximumCoopItemPlaces && view.selected.valid(); }

bool Held(const CoopClientItemView& view, CoopHeldItem& held) noexcept
{
	const CoopItem* const item = Holding(view) ? ItemAt(view.selected, view.heldSlot) : nullptr;
	if (!item)
	{
		Tell(hands.notYet);
		return false;
	}
	const std::size_t there = item->count();
	held.merc = view.selected;
	held.place = static_cast<std::uint8_t>(view.heldSlot);
	held.mark = CoopItemMark(*item);
	held.count = static_cast<std::uint8_t>(view.heldCount && view.heldCount < there ? view.heldCount : there);
	held.object = held.count == 1 && view.heldObject < there ? view.heldObject : AnyCoopItemOfStack;
	return true;
}

// The selected merc takes an order now; else the player hears why not.
bool TakesOrders(const CoopClientItemView& view) noexcept
{
	if (!view.mayAct && hands.whyNoOrder) hands.whyNoOrder();
	return view.mayAct;
}

// ---- one order at a time ----

constexpr std::uint64_t OrderWaits = 3000;  // for the line
constexpr std::uint64_t HoldingWaits = 3000; // for the pocket the next item comes from
constexpr std::uint64_t LooksTheSame = 600;  // two alike changed places: nothing will ever look new

struct Place
{
	TacticalEntityId merc;
	std::uint16_t slot = 65535;
	std::uint32_t mark = 0;
};
// What one order was about: a click ignored meanwhile, and its answer understood.
struct
{
	bool waiting = false, sent = false;
	std::uint16_t kind = 0;
	CoopBookWriter order;
	std::uint64_t since = 0;
	bool cursor = false;                 // it was about the item on the cursor
	TacticalEntityId holder, taker;      // the taker only for a pocket of another merc
	Place from, to;
} asked;
// What the answer hangs on the cursor, as soon as the pocket shows it.
struct
{
	bool set = false;
	TacticalEntityId merc, shown;
	std::uint16_t place = 65535;
	std::uint8_t count = 0;
	std::uint32_t before = 0;            // what lay there when the order went
	std::uint64_t since = 0;
} next;

bool Busy() noexcept { return asked.waiting || asked.sent || next.set; }

void Forget() noexcept
{
	asked = {};
	next = {};
}

void Order(std::uint16_t kind, const CoopBookWriter& order)
{
	asked.kind = kind;
	asked.sent = SendCoopClientBookOrder(kind, order);
	asked.waiting = !asked.sent;
	if (asked.waiting) asked.order = order;
	asked.since = FullEngineCoopClientMessageClock();
}
// An order about the cursor, and where it takes from and puts to.
void OrderHeld(std::uint16_t kind, const CoopBookWriter& order, const CoopHeldItem& held, TacticalEntityId taker = {},
	std::uint16_t slot = 65535, std::uint32_t mark = 0)
{
	asked = {};
	asked.cursor = true;
	asked.holder = held.merc;
	if (taker != held.merc) asked.taker = taker;
	asked.from = {held.merc, held.place, held.mark};
	asked.to = {taker, slot, mark};
	Order(kind, order);
}
void OrderAlone(std::uint16_t kind, const CoopBookWriter& order)
{
	asked = {};
	Order(kind, order);
}

void ServeOrder()
{
	// Every order is answered, if only by the broken line. Should one not be, the cursor is
	// free again all the same.
	if (asked.sent && !CoopClientBookOrderPending() && FullEngineCoopClientMessageClock() - asked.since > OrderWaits) asked = {};
	if (!asked.waiting) return;
	if (SendCoopClientBookOrder(asked.kind, asked.order))
	{
		asked.waiting = false;
		asked.sent = true;
	}
	else if (FullEngineCoopClientMessageClock() - asked.since > OrderWaits) asked = {};
}

void ServeNext()
{
	if (!next.set) return;
	const std::uint64_t waited = FullEngineCoopClientMessageClock() - next.since;
	const CoopItem* const item = ItemAt(next.merc, next.place);
	const bool fresh = item && (CoopItemMark(*item) != next.before || waited > LooksTheSame);
	if (fresh && next.count <= item->count())
	{
		CoopClientItemHold held;
		held.merc = next.merc;
		held.shown = next.shown;
		held.place = next.place;
		held.count = next.count;
		held.item = item->item;
		held.there = static_cast<std::uint8_t>(item->count());
		if (hands.hold && hands.hold(held)) next = {};
	}
	if (next.set && waited > HoldingWaits) next = {};
}

// ---- a pocket ----

void Put(const CoopClientItemView& view, std::uint16_t slot, CoopItemPutMode mode)
{
	CoopItemPut put;
	if (!Held(view, put.held)) return;
	if (!Known(view.shown)) return Tell(hands.notYet);
	put.merc = view.shown;
	put.place = static_cast<std::uint8_t>(slot);
	put.mark = MarkAt(view.shown, slot);
	put.mode = mode;
	CoopBookWriter order;
	WriteCoopItemPut(order, put);
	OrderHeld(CoopItemOrder::Put, order, put.held, put.merc, slot, put.mark);
}

// A pocket of a pack whose zipper is shut, or whose merc stands: stock hatches it in a fight.
bool PackShut(const CoopClientItemView& view, std::uint16_t slot) noexcept
{
	if (!view.turnBased || !UsingNewInventorySystem() || slot >= NUM_INV_SLOTS || icLBE[slot] != BPACKPOCKPOS) return false;
	const TacticalActor* const merc = ResolveJa2TacticalEntity(view.shown);
	const TacticalActorSnapshot* const seen = view.snapshot ? view.snapshot->find(view.shown) : nullptr;
	return !merc || !seen || !merc->inventory().zipperFlag() || seen->stance == TacticalStance::Standing;
}

CoopClientPocketClick ClickPocket(const CoopClientItemView& view, std::uint16_t slot, bool ctrl, bool alt, bool shift)
{
	if (Busy() || slot >= MaximumCoopItemPlaces || !view.shown.valid()) return CoopClientPocketClick::Nothing;
	if (!Known(view.shown))
	{
		Tell(hands.notYet);
		return CoopClientPocketClick::Nothing;
	}
	PocketClick click;
	const CoopItem* const there = ItemAt(view.shown, slot);
	click.slot = static_cast<std::uint8_t>(slot);
	click.there = there ? there->item : 0;
	click.holding = Holding(view);
	click.own = view.shown == view.selected;
	click.closed = PackShut(view, slot);
	click.ctrl = ctrl;
	click.alt = alt;
	click.shift = shift;
	if (click.holding)
	{
		const CoopItem* const held = ItemAt(view.selected, view.heldSlot);
		if (!held)
		{
			Tell(hands.notYet);
			return CoopClientPocketClick::Nothing;
		}
		click.reach = click.own || CoopClientMercPanelInReach();
		click.heldSlot = static_cast<std::uint8_t>(view.heldSlot);
		click.held = held->item;
		click.ammunition = held->item < gMAXITEMS_READ && (Item[held->item].usItemClass & IC_AMMO) != 0;
		// No plates into a worn vest: that takes the vest's own box.
		click.fits = there && FullEngineCoopClientItemFitsOnto(held->item, there->item) && slot < NoItemBoxSlot &&
			CoopClientHeldItemMayLieIn(view.shown, static_cast<std::uint8_t>(slot));
		click.merges = there && ValidMerge(held->item, there->item) != FALSE;
	}
	const PocketAct act = ChoosePocketAct(click);
	if (act == PocketAct::Nothing) return CoopClientPocketClick::Nothing;
	if (act == PocketAct::LetGo)
	{
		if (hands.letGo) hands.letGo();
		return CoopClientPocketClick::Done;
	}
	if (!view.mayAct) return CoopClientPocketClick::NoOrder;
	switch (act)
	{
		case PocketAct::TakeOne:
		case PocketAct::TakeAll:
		{
			CoopClientItemHold take;
			take.merc = take.shown = view.shown;
			take.place = slot;
			take.count = static_cast<std::uint8_t>(act == PocketAct::TakeAll ? there->count() : 1);
			take.item = there->item;
			take.there = static_cast<std::uint8_t>(there->count());
			if (hands.hold && !hands.hold(take)) Tell(hands.notYet);
			break;
		}
		case PocketAct::Tidy:
		{
			CoopBookWriter order;
			WriteCoopItemTidy(order, {view.shown, static_cast<std::uint8_t>(slot), CoopItemMark(*there)});
			OrderAlone(CoopItemOrder::Tidy, order);
			break;
		}
		case PocketAct::Join: Put(view, slot, CoopItemPutMode::Join); break;
		case PocketAct::AttachEach: Put(view, slot, CoopItemPutMode::Attach); break;
		case PocketAct::FitOnto: return CoopClientPocketClick::FitOnto;
		case PocketAct::AskMerge:
			if (hands.askMerge) hands.askMerge(slot);
			break;
		case PocketAct::Place: Put(view, slot, CoopItemPutMode::Place); break;
		case PocketAct::Nothing:
		case PocketAct::LetGo: break;
	}
	return CoopClientPocketClick::Done;
}

// ---- into the world ----

Aim AimAt(const CoopClientItemView& view, TacticalEntityId target, bool talkable, std::int32_t tile) noexcept
{
	Aim aim;
	const TacticalActorSnapshot* const holder = view.snapshot ? view.snapshot->find(view.selected) : nullptr;
	const TacticalActorSnapshot* const person = view.snapshot && target.valid() ? view.snapshot->find(target) : nullptr;
	if (!holder) return aim;
	aim.person = person != nullptr;
	aim.self = person == holder;
	if (person)
	{
		const bool vehicle = person->presentation.bodyType >= HUMVEE && person->presentation.bodyType <= COMBAT_JEEP;
		const bool team = person->team == holder->team && !person->hostileToPlayerTeam;
		aim.robot = team && person->presentation.bodyType == ROBOTNOWEAPON;
		aim.ours = team && !vehicle && !aim.robot && !(hands.escorted && hands.escorted(person->id));
		aim.talkable = talkable;
	}
	aim.away = TilesAway(holder->grid, person ? person->grid : tile, view.snapshot->dimensions().columns);
	return aim;
}

void Hand(const CoopClientItemView& view, TacticalEntityId target, std::int32_t tile)
{
	const TacticalActorSnapshot* const person = view.snapshot && target.valid() ? view.snapshot->find(target) : nullptr;
	if (Busy() || !view.snapshot || !view.snapshot->dimensions().contains(person ? person->grid : tile)) return;
	CoopItemHand hand;
	if (!Held(view, hand.held)) return;
	if (person && person->id != view.selected) hand.person = person->id;
	hand.tile = person ? person->grid : tile;
	hand.level = static_cast<std::uint8_t>((person ? person->level : view.level) > 0 ? 1 : 0);
	CoopBookWriter order;
	WriteCoopItemHand(order, hand);
	OrderHeld(CoopItemOrder::Hand, order, hand.held);
}

// Stock works the flight out while the mouse rests (DrawItemTileCursor). The server does
// so again: this only colours the cursor.
bool FliesThere(const CoopClientItemView& view, const Aim& aim, const TacticalActorSnapshot* person, std::int32_t tile)
{
	static struct
	{
		std::uint64_t world = 0;
		TacticalEntityId merc;
		std::int32_t from = -1, to = -1, height = 0;
		std::uint16_t item = 0;
		bool good = true;
	} last;
	TacticalActor* const holder = ResolveJa2TacticalEntity(view.selected);
	if (!holder || view.heldSlot >= holder->inventory().size() || !holder->inventory()[view.heldSlot].exists()) return true;
	OBJECTTYPE& object = holder->inventory()[view.heldSlot];
	const std::int32_t from = holder->position().gridNo();
	const std::int8_t level = person ? person->level : view.level;
	// Stock aims at the hands of who can catch it.
	std::int32_t height = level > 0 ? 256 : 0;
	if (OfferOf(AimAct::Throw, aim) == Offer::Catch && level <= 0)
		height = person->stance == TacticalStance::Prone ? 10 : person->stance == TacticalStance::Crouched ? 80 : 150;
	if (TileIsOutOfBounds(from) || TileIsOutOfBounds(tile) || from == tile || TileIsOutOfBounds(gMapInformation.sCenterGridNo)) return true;
	if (last.world != view.world || last.merc != view.selected || last.from != from || last.to != tile || last.height != height ||
		last.item != object.usItem)
	{
		INT32 lands = NOWHERE;
		INT8 landsLevel = 0;
		last = {view.world, view.selected, from, tile, height, object.usItem, true};
		last.good = CalculateLaunchItemChanceToGetThrough(holder, &object, tile, static_cast<UINT8>(level > 0 ? 1 : 0),
			static_cast<INT16>(height), &lands, FALSE, &landsLevel, TRUE) != FALSE;
	}
	return last.good;
}

bool ShowCursor(const CoopClientItemView& view, TacticalEntityId target, bool talkable, std::int32_t tile)
{
	const CoopItem* const item = Holding(view) ? ItemAt(view.selected, view.heldSlot) : nullptr;
	const TacticalActorSnapshot* const person = view.snapshot && target.valid() ? view.snapshot->find(target) : nullptr;
	if (!item || item->item >= gMAXITEMS_READ || !view.snapshot || !view.snapshot->dimensions().contains(person ? person->grid : tile)) return false;
	const Aim aim = AimAt(view, target, talkable, tile);
	const AimAct act = ChooseAimAct(aim);
	const std::int32_t to = person ? person->grid : tile;
	const UINT32 cursor = act == AimAct::Give || act == AimAct::Reload ? CURSOR_ITEM_GIVE :
		act == AimAct::Throw && !FliesThere(view, aim, person, to) ? CURSOR_ITEM_BAD_THROW : CURSOR_ITEM_GOOD_THROW;
	const UINT16 picture = GetTileGraphicForItem(&Item[item->item]);
	if (picture >= NUMBEROFTILES || !gTileDatabase[picture].hTileSurface ||
		!SetExternVOData(cursor, gTileDatabase[picture].hTileSurface, gTileDatabase[picture].usRegionIndex) ||
		!SetPresentationCursorFromDatabase(cursor)) return false;

	PresentationCursorDecoration decoration;
	const auto write = [](PresentationCursorText& line, const wchar_t* text) {
		line.font = TINYFONT1;
		line.foreground = FONT_MCOLOR_WHITE;
		line.background = FONT_MCOLOR_BLACK;
		line.shadow = DEFAULT_SHADOW;
		for (std::size_t i = 0; text[i] && i + 1 < std::size(line.text); ++i) line.text[i] = text[i];
	};
	const wchar_t* const word = act == AimAct::Drop ? hands.drop :
		act == AimAct::Throw && OfferOf(act, aim) == Offer::None ? hands.throwIt : nullptr;
	if (word)
	{
		write(decoration.notes[0], word);
		decoration.notes[0].centred = TRUE;
		decoration.notes[0].shiftY = 6;
	}
	// The price of a gift depends on the way there, which only the server knows.
	TacticalActor* const holder = ResolveJa2TacticalEntity(view.selected);
	if (view.turnBased && holder && act != AimAct::Give && act != AimAct::Reload)
	{
		const std::wstring price = std::to_wstring(act == AimAct::Throw ? APBPConstants[AP_TOSS_ITEM] : GetBasicAPsToPickupItem(holder));
		write(decoration.text, price.c_str());
		decoration.text.x = decoration.text.y = 15;
	}
	if (word || decoration.text.text[0]) (void)DecoratePresentationCursor(decoration, nullptr);
	return true;
}

// ---- keys, buttons and the menu ----

struct
{
	bool up = false;
	std::int32_t pressed = -1; // the button held down
	Frame frame;
} menu;

void CloseMenu() noexcept
{
	menu.up = false;
	menu.pressed = -1;
	menu.frame.release();
}

void PressKey(TacticalEntityId merc, CoopItemKey key, std::int32_t what = 0)
{
	CoopBookWriter order;
	WriteCoopItemKey(order, {merc, key, what});
	OrderAlone(CoopItemOrder::Key, order);
}
void PressPack(TacticalEntityId merc, CoopPackAct act, bool squad)
{
	CoopBookWriter order;
	WriteCoopPackOrder(order, {merc, act, squad});
	OrderAlone(CoopItemOrder::Pack, order);
}

// The player's own quick items (Alt+1 to Alt+0, Ja2_Options.INI).
std::int32_t QuickItem(std::uint8_t digit) noexcept
{
	const auto& options = gGameExternalOptions;
	const INT32 items[10] = {options.iQuickItem0, options.iQuickItem1, options.iQuickItem2, options.iQuickItem3, options.iQuickItem4,
		options.iQuickItem5, options.iQuickItem6, options.iQuickItem7, options.iQuickItem8, options.iQuickItem9};
	return digit < 10 ? items[digit] : 0;
}

void Do(const KeyChoice& choice, const CoopClientItemView& view)
{
	switch (choice.does)
	{
		case KeyDoes::Nothing: return;
		case KeyDoes::Menu:
			CloseMenu();
			menu.up = true;
			return;
		case KeyDoes::NextUnderMouse:
			if (hands.nextUnderMouse) hands.nextUnderMouse();
			return;
		case KeyDoes::ReloadSquad:
			if (hands.reloadSquad) hands.reloadSquad();
			return;
		case KeyDoes::Item:
		case KeyDoes::Pack:
		case KeyDoes::Sector: break;
	}
	if (Busy() || !view.selected.valid()) return;
	if (choice.newInventory && !UsingNewInventorySystem()) return;
	if (!TakesOrders(view)) return;
	if (choice.does == KeyDoes::Item)
		PressKey(view.selected, choice.key, choice.key == CoopItemKey::Draw ? QuickItem(choice.quick) : 0);
	else if (choice.does == KeyDoes::Pack) PressPack(view.selected, choice.pack, false);
	else
	{
		CoopBookWriter order;
		WriteCoopSectorItemsOrder(order, {view.selected, choice.sector});
		OrderAlone(CoopItemOrder::Sector, order);
	}
}

std::pair<std::int32_t, std::int32_t> ButtonSpot(std::size_t button) noexcept
{
	const Frame& frame = menu.frame;
	const std::int32_t column = static_cast<std::int32_t>(button % 4), row = static_cast<std::int32_t>(button / 4);
	return {frame.x + (frame.width - 4 * ButtonWidth) / 2 + column * ButtonWidth,
		frame.y + frame.height - 2 * ButtonHeight - 100 + (row + 1) * (ButtonHeight + 5)};
}
std::int32_t ButtonAt(std::int32_t x, std::int32_t y) noexcept
{
	if (menu.frame.box != -1)
		for (std::size_t button = 0; button < MenuButtons; ++button)
		{
			const auto spot = ButtonSpot(button);
			if (x >= spot.first && x < spot.first + ButtonWidth && y >= spot.second && y < spot.second + ButtonHeight)
				return static_cast<std::int32_t>(button);
		}
	return -1;
}

void MenuInput(const InputAtom& event, const CoopClientItemView& view)
{
	if (event.usEvent == KEY_DOWN)
	{
		if (event.usParam == ESC || event.usParam == 'n') CloseMenu();
		return;
	}
	const std::int32_t button = ButtonAt(static_cast<std::int32_t>(_EvMouseX(&event)), static_cast<std::int32_t>(_EvMouseY(&event)));
	if (event.usEvent == LEFT_BUTTON_DOWN) menu.pressed = button;
	if (event.usEvent != LEFT_BUTTON_UP) return;
	const bool chosen = button >= 0 && button == menu.pressed;
	menu.pressed = -1;
	if (!chosen) return;
	CloseMenu();
	Do(ChooseMenuButton(static_cast<std::size_t>(button)), view);
}

bool Input(const InputAtom& event, const CoopClientItemView& view)
{
	// A key that comes up is everybody's: nothing begins with it.
	if (event.usEvent == KEY_UP) return false;
	if (menu.up)
	{
		MenuInput(event, view);
		return true;
	}
	if (!view.keys || event.usEvent != KEY_DOWN) return false;
	const KeyChoice choice = ChooseKey(event.usParam, (event.usKeyState & CTRL_DOWN) != 0, (event.usKeyState & ALT_DOWN) != 0);
	if (choice.does == KeyDoes::Nothing) return false;
	Do(choice, view);
	return true;
}

// HandleTacticalInventoryMenu's colours.
UINT8 ButtonColour(std::size_t button) noexcept
{
	return static_cast<UINT8>(button < 4 ? FONT_MCOLOR_LTGRAY : button < 8 ? FONT_ORANGE : button < 10 ? FONT_MCOLOR_LTGREEN :
		button < 12 ? FONT_MCOLOR_LTYELLOW : FONT_MCOLOR_WHITE);
}

bool drewOverWorld = false;
void Render()
{
	if (menu.up && menu.frame.draw(szTacticalInventoryDialogString[0], 4 * ButtonWidth, 90, true))
	{
		const std::int32_t under = ButtonAt(gusMouseXPos, gusMouseYPos);
		for (std::size_t button = 0; button < MenuButtons; ++button)
		{
			const auto spot = ButtonSpot(button);
			DrawButton(spot.first, spot.second, szTacticalInventoryDialogString[button + 1],
				menu.pressed == static_cast<std::int32_t>(button) && under == menu.pressed && _LeftButtonDown, ButtonColour(button));
		}
	}
	// What stood over the world last frame is painted over in the next one.
	if (menu.up || drewOverWorld) SetRenderFlags(RENDER_FLAG_FULL);
	drewOverWorld = menu.up;
}

void Serve(const CoopClientItemView* view)
{
	if (!view || view->world != world)
	{
		world = view ? view->world : 0;
		CloseMenu();
		Forget();
	}
	if (!view) return;
	ServeOrder();
	ServeNext();
	// Another question came up.
	if (menu.up && !view->keys) CloseMenu();
}

bool TakeAnswer(const CoopBookAnswer& answer)
{
	// The numbers from 8 on are the item box's.
	if (answer.kind < CoopItemOrder::Put || answer.kind > CoopItemOrder::Sector) return false;
	const auto was = asked;
	asked = {};
	if (was.sent && was.kind == answer.kind && was.cursor && answer.outcome == CoopBookOutcome::Applied)
	{
		if (hands.letGo) hands.letGo();
		const CoopItemNextHeld held = ReadCoopItemHolds(answer.detail);
		// Stock's cursor belongs to the merc of the panel after the click.
		if (was.taker.valid() && hands.show && (!held.holds || held.other)) hands.show(was.taker);
		if (held.holds)
		{
			next = {};
			next.set = true;
			next.merc = held.other ? was.to.merc : was.holder;
			next.shown = was.taker.valid() ? was.taker : next.merc;
			next.place = held.place;
			next.count = held.count;
			next.before = next.merc == was.from.merc && next.place == was.from.slot ? was.from.mark :
				next.merc == was.to.merc && next.place == was.to.slot ? was.to.mark : 0;
			next.since = FullEngineCoopClientMessageClock();
		}
	}
	return (answer.detail & CoopItemSaidIt) != 0;
}
}

void AttachCoopClientItemGestures(const CoopClientItemHands& screen) noexcept { hands = screen; }

void ServeCoopClientItemGestures(const CoopClientItemView* view) noexcept
{
	try { Serve(view); }
	catch (...) {}
}

bool HandleCoopClientItemInput(const InputAtom& event, const CoopClientItemView& view) noexcept
{
	try { return Input(event, view); }
	catch (...) { return false; }
}

CoopClientPocketClick ClickCoopClientPocket(const CoopClientItemView& view, std::uint16_t slot,
	bool ctrl, bool alt, bool shift) noexcept
{
	try { return ClickPocket(view, slot, ctrl, alt, shift); }
	catch (...) { return CoopClientPocketClick::Nothing; }
}

void AttachCoopClientHeldItem(const CoopClientItemView& view, std::uint16_t slot) noexcept
{
	try { if (!Busy() && TakesOrders(view)) Put(view, slot, CoopItemPutMode::Attach); }
	catch (...) {}
}

void MergeCoopClientHeldItem(const CoopClientItemView& view, std::uint16_t slot, bool merge) noexcept
{
	try { if (!Busy() && TakesOrders(view)) Put(view, slot, merge ? CoopItemPutMode::Merge : CoopItemPutMode::Place); }
	catch (...) {}
}

void UseCoopClientHeldItem(const CoopClientItemView& view) noexcept
{
	try
	{
		CoopItemUse use;
		if (Busy() || !view.shown.valid() || !CoopClientMercPanelInReach() || !TakesOrders(view) || !Held(view, use.held)) return;
		use.on = view.shown;
		CoopBookWriter order;
		WriteCoopItemUse(order, use);
		OrderHeld(CoopItemOrder::Use, order, use.held);
	}
	catch (...) {}
}

void HandCoopClientHeldItem(const CoopClientItemView& view, TacticalEntityId person, std::int32_t tile) noexcept
{
	try { if (TakesOrders(view)) Hand(view, person, tile); }
	catch (...) {}
}

void PressCoopClientPack(const CoopClientItemView& view, bool zipper, bool squad) noexcept
{
	try
	{
		if (!Busy() && view.shown.valid() && !Holding(view) && TakesOrders(view))
			PressPack(view.shown, zipper ? CoopPackAct::Zipper : CoopPackAct::Button, squad);
	}
	catch (...) {}
}

void SwapCoopClientSling(const CoopClientItemView& view, TacticalEntityId merc) noexcept
{
	try { if (!Busy() && merc.valid() && !Holding(view) && UsingNewInventorySystem()) PressKey(merc, CoopItemKey::Sling); }
	catch (...) {}
}

bool CoopClientItemsBusy() noexcept { return Busy(); }

bool CoopClientPackHoldsTheMerc(const TacticalWorldSnapshot& snapshot, TacticalEntityId merc) noexcept
{
	const TacticalActor* const walks = snapshot.turn().inCombat && UsingNewInventorySystem() ? ResolveJa2TacticalEntity(merc) : nullptr;
	if (!walks || !walks->inventory().zipperFlag()) return false;
	Tell(hands.packOpen);
	return true;
}

bool ShowCoopClientItemCursor(const CoopClientItemView& view, TacticalEntityId person, bool talkable, std::int32_t tile) noexcept
{
	try { return ShowCursor(view, person, talkable, tile); }
	catch (...) { return false; }
}

std::uint8_t CoopClientItemOffer(const CoopClientItemView& view, TacticalEntityId person, bool talkable) noexcept
{
	if (!Holding(view) || !person.valid()) return 0;
	const Aim aim = AimAt(view, person, talkable, -1);
	return static_cast<std::uint8_t>(OfferOf(ChooseAimAct(aim), aim));
}

void RenderCoopClientItemGestures() noexcept
{
	try { Render(); }
	catch (...) {}
}

bool CoopClientItemMenuUp() noexcept { return menu.up; }

bool TakeCoopClientItemAnswer(const CoopBookAnswer& answer) { return TakeAnswer(answer); }
