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
// The merc must be a soldier that stock finds (ResolveJa2TacticalEntity).

enum class CoopClientItemBoxScreen : std::uint8_t
{
	Battle,  // where stock puts it over the merc panel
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
// Stock's right-click on a pocket in a battle: a stack opens its popup, anything else its
// box, and a stack too with `box` (Ctrl).
bool OpenCoopClientItemPocket(TacticalEntityId merc, std::uint8_t slot, bool box) noexcept;
// Stock's left click on a pocket with something held (without Ctrl and Alt): the box of a
// thing it can be attached to, or stock's question whether the two shall become one. False:
// it is an ordinary click.
bool OfferCoopClientItemBox(TacticalEntityId merc, std::uint8_t slot) noexcept;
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

#endif
