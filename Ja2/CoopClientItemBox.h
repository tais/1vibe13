#ifndef COOP_CLIENT_ITEM_BOX_H
#define COOP_CLIENT_ITEM_BOX_H

#include <Engine/Adapters/JA2/HandItemQuestion.h>
#include <Engine/Adapters/JA2/ItemBoxOrder.h>
#include <Engine/Adapters/JA2/TacticalEntity.h>
#include <Multiplayer/CoopItemRecord.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

struct InputAtom;
class OBJECTTYPE;

// The host of stock's item description box on the co-op client, with everything that opens
// from it: its three tabs and tooltips, an attachment's own box, the transformation menu,
// the money box, the stack popup and the key ring (Tactical/Interface Items.cpp).
//
// Stock draws and stock runs the mouse. What it works on is a private copy of the item as
// the server last told it, and every click that would change the item stops at
// Tactical/ItemBoxHost.h and comes out here as a wish: an order for the server, or something
// the screen has to do itself. The box then follows the item's next record, and closes when
// the item is gone or has become another one that this player did not ask for.
//
// A screen that shows it (the battle, the inventory on the map, a shop):
//   Open...                       with what is under the mouse.
//   FollowCoopClientItemBox       once a frame, after the records and before the mouse.
//   CoopClientItemBoxTakes        asked with every mouse event, before stock gets it.
//   CoopClientItemBoxHands        a scope around stock's mouse and around stock's drawing.
//   DrawCoopClientItemBox         after the panel and its buttons.
//   TakeCoopClientItemBoxWish     after every event, until there is none left.
//   HandleCoopClientItemBoxInput  before all other input of the screen: the box's own
//     questions take everything while one stands; Esc and Ctrl+Tab.
//   RenderCoopClientItemBoxQuestion  with the screen's other boxes.
//   CloseCoopClientItemBox        before the merc's panel or the soldiers go.
// The merc must be a soldier that stock finds (ResolveJa2TacticalEntity). On the map the
// box sees to that itself: the list of them goes with the panel of the battle.
//
// Under a shop stands the same merc panel as in the battle, and so does the box: the shop
// makes these calls while SHOPKEEPER_SCREEN is the current screen (OverrideCurrentScreen),
// and the wishes are the battle's. The dealer's own goods need nothing of this: stock's shop
// has a box for them in which nothing can be changed.

enum class CoopClientItemBoxScreen : std::uint8_t
{
	Battle,  // where stock puts it over the merc panel, in the battle or under a shop
	Map,     // at the place the screen gives, as stock's map screen does
};

struct CoopClientItemBoxThing
{
	// Whose skills and points the box reckons with, and whose the item is.
	TacticalEntityId merc{};
	// The merc's slot. NoItemBoxSlot: the item lies somewhere else, and `find` has its
	// newest record whenever it is asked, null once it is gone.
	std::uint8_t slot = NoItemBoxSlot;
	std::uint8_t object = 0;  // of the stack
	std::function<const CoopSession::CoopItem*()> find;
	// False: a look and no more, as at the goods of a dealer.
	bool mayChange = true;
	CoopClientItemBoxScreen screen = CoopClientItemBoxScreen::Battle;
	std::int16_t x = 0, y = 0;
};

// What hangs on the player's cursor: a slot of the merc, one object of its stack or all.
struct CoopClientItemBoxHeld
{
	std::uint8_t slot = NoItemBoxSlot;
	std::uint8_t object = AnyItemBoxObject;
	std::uint8_t count = 0;  // how many of the stack, 0 for all
	// On the map it may come from a sector's pile or from another merc, and in a shop it is in
	// no pocket either: exactly what is held, only read during the call. The wish then has for
	// it what `slot` says, NoItemBoxSlot unless the screen has a number of its own for that.
	const CoopSession::CoopItem* item = nullptr;
	// It is of the very pile the box or the popup is on.
	bool ofTheBox = false;
};

struct CoopClientItemBoxWish
{
	enum class Kind : std::uint8_t
	{
		None,
		Order,      // `order` goes to the server; an item elsewhere has no slot in it
		TakeMoney,  // `amount` off the account (slot NoItemBoxSlot) or off the money there
		Lift,       // one object of the stack in `slot` onto the cursor, or all of it
		Place,      // an ordinary click with what is held on `slot`
		Tell,       // `words` alone
	};
	Kind kind = Kind::None;
	TacticalEntityId merc{};
	ItemBoxOrder order{};
	// What comes off with the order and then hangs on the cursor, 0 for nothing.
	std::uint16_t arrives = 0;
	std::uint8_t arriving = 0;
	std::uint32_t amount = 0;
	std::uint8_t slot = NoItemBoxSlot, object = AnyItemBoxObject;
	// A line stock says about it, for the message lines.
	std::wstring words;
};

// Stock's words, which the screen has at hand.
struct CoopClientItemBoxWords
{
	const wchar_t* permanent = nullptr;     // an attachment that never comes off again
	const wchar_t* merge = nullptr;
	const wchar_t* wholeStack = nullptr;    // with %d for how many
	const wchar_t* disarm = nullptr;
	const wchar_t* tooMuchMoney = nullptr;
	const wchar_t* moneyWithHeld = nullptr; // no splitting with something on the cursor
	const wchar_t* yes = nullptr;
	const wchar_t* no = nullptr;
	const wchar_t* ok = nullptr;
	const wchar_t* (*bomb)(HandItemQuestion question) = nullptr;
};
void AttachCoopClientItemBox(const CoopClientItemBoxWords& words) noexcept;

// False: it did not open, because the item is gone, a picture is missing here, or stock
// refuses (which a wish then says in words).
bool OpenCoopClientItemBox(const CoopClientItemBoxThing& thing) noexcept;
// Stock's popup of a stack on the map, in a pocket or in the sector (`object` counts for
// nothing). A click in it is a wish to lift that one, or an ordinary click with what is held.
bool OpenCoopClientItemStack(const CoopClientItemBoxThing& thing) noexcept;
// Stock's right-click on a pocket in a battle: a stack opens its popup, anything else its
// box, and a stack too with `box` (Ctrl).
// `mayChange`: false for a teammate's pocket, seen with the selected merc's thing on the cursor.
bool OpenCoopClientItemPocket(TacticalEntityId merc, std::uint8_t slot, bool box, bool mayChange = true) noexcept;
// Stock's Shift+right-click empties this one: a single gun with rounds in it.
bool CoopClientPocketGunLoaded(TacticalEntityId merc, std::uint8_t slot) noexcept;
// Stock's left click on a pocket with something held (without Ctrl and Alt): the box of a
// thing it can be attached to, or stock's question whether the two shall become one. False:
// it is an ordinary click.
bool OfferCoopClientItemBox(TacticalEntityId merc, std::uint8_t slot) noexcept;
// Whether stock lets what is held be put down in that slot at all, with whatever lies in
// it: no plates into a worn vest, which has to be opened first. True when nobody knows.
bool CoopClientHeldItemMayLieIn(TacticalEntityId merc, std::uint8_t slot) noexcept;
bool OpenCoopClientKeyRing(TacticalEntityId merc, CoopClientItemBoxScreen screen = CoopClientItemBoxScreen::Battle) noexcept;
// Stock's money button with nothing held: `money` is the account's balance, now.
bool OpenCoopClientMoneyBox(TacticalEntityId merc, std::uint32_t (*money)()) noexcept;
void CloseCoopClientItemBox() noexcept;

// Anything of it is up; and whether it holds the whole mouse, wherever it is.
bool CoopClientItemBoxOpen() noexcept;
bool CoopClientItemBoxTakes(std::int32_t x, std::int32_t y) noexcept;
// Something here changed what the panel under it has to show since the last call.
bool CoopClientItemBoxChanged() noexcept;

// `merc`: whose panel is open. Closes the box of anybody else.
void FollowCoopClientItemBox(TacticalEntityId merc, const CoopClientItemBoxHeld& held) noexcept;
void DrawCoopClientItemBox(bool whole) noexcept;

// While it lives stock finds the held item on its own cursor, and the screen the box is for.
class CoopClientItemBoxHands
{
public:
	CoopClientItemBoxHands() noexcept;
	~CoopClientItemBoxHands();
	CoopClientItemBoxHands(const CoopClientItemBoxHands&) = delete;
	CoopClientItemBoxHands& operator=(const CoopClientItemBoxHands&) = delete;

private:
	struct Screen;
	std::unique_ptr<Screen> screen_;
	OBJECTTYPE* pointer_ = nullptr;
};
// After stock's mouse: opens and closes what a click asked for. Outside the scope above.
void SettleCoopClientItemBox() noexcept;

bool TakeCoopClientItemBoxWish(CoopClientItemBoxWish& wish) noexcept;

// Stock's keys for what the merc has in hand (Turn Based Input.cpp): the scope, the stock,
// the light, the laser and the thing itself. The wish says it in stock's words, too.
enum class CoopClientHandChange : std::uint8_t { Item, Scope, Stock, Light, Laser };
void ChangeCoopClientHandItem(TacticalEntityId merc, CoopClientHandChange change) noexcept;

// A question of the box stands: it takes every event.
bool CoopClientItemBoxAsks() noexcept;
bool HandleCoopClientItemBoxInput(const InputAtom& event) noexcept;
void RenderCoopClientItemBoxQuestion(bool wholeScreen) noexcept;
// The button of the question that is held down, -1 for none.
std::int32_t CoopClientItemBoxPressed() noexcept;

// What is on the screen, with the middle of everything that takes a click. For probes and
// the tests.
struct CoopClientItemBoxControls
{
	enum class Kind : std::uint8_t { None, Box, Stack, Ring };
	struct Point { std::int32_t x = -1, y = -1; };
	Kind kind = Kind::None;
	TacticalEntityId merc{};
	std::uint8_t slot = NoItemBoxSlot, object = 0;
	// The box: the item in it, and the place of the attachment it is about, 255 for none.
	std::uint16_t item = 0;
	std::uint8_t inside = NoItemBoxPlace, tab = 0;
	bool menu = false;  // stock's menu of transformations is open
	std::int32_t left = 0, top = 0, width = 0, height = 0;
	std::vector<Point> places;  // of the attachments
	Point ammunition{};
	std::vector<Point> tabs;
	// The money box: 1000, 100, 10 and done.
	bool money = false;
	std::uint32_t remaining = 0, removing = 0;
	std::vector<Point> moneyButtons;
	std::vector<Point> cells;   // of the stack popup or the ring
	// The question over it.
	bool asks = false;
	std::vector<Point> answers;
	std::wstring question;
};
CoopClientItemBoxControls CaptureCoopClientItemBoxControls();

#endif
