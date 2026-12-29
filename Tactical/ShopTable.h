#ifndef TACTICAL_SHOP_TABLE_H
#define TACTICAL_SHOP_TABLE_H

#include <Engine/Adapters/JA2/ItemBoxOrder.h>
#include <Engine/Adapters/JA2/SimulationCommand.h>

#include "Overhead Types.h"
#include "ShopHost.h"

#include <vector>

class INVENTORY_IN_SLOT;
class OBJECTTYPE;
class TacticalActor;

// A shop without its screen: what the co-op server does with a dealer, their goods and the
// offers on both sides while a player looks at stock's trade screen on their own computer.
// Every price, quote, rule and record is stock's (ShopKeeper Interface.cpp, Arms Dealer
// Init.cpp); here is only what the screen did with them: which merc trades, what is in
// hand, and where everything goes when the shop closes. Needs a bound ShopTableHost.
//
// One table at a time. The merc who trades may change; each call says who it is now.

// Why nobody trades, in stock's words for merchants (szNonProfileMerchantText): in stock's box,
// and from the co-op server, which has no screen, in the players' messages.
enum class ShopTableRefusal : UINT8
{
	Hostile,
	NoState,
	Combat,
	Unwilling,
};
void SayShopTableRefusal( ShopTableRefusal why );

// The dealer in person, or NULL when they are not in the sector.
TacticalActor* FindShopTableTrader( INT8 bArmsDealer, SoldierID usTrader );
// Stock's test whether somebody stands where they can trade with this dealer.
bool CanTradeAtShopTable( TacticalActor& merc, INT8 bArmsDealer, SoldierID usTrader );

// The two offers never hold more: stock counts their slots in a signed byte.
constexpr int MAXIMUM_SHOP_TABLE_BOXES = 120;

enum class ShopTablePlace : UINT8
{
	Goods,
	DealersOffer,
	PlayersOffer,
};

bool ShopTableIsOpen( ) noexcept;
// Goes up with everything that changes on the table: goods, offers, the item in hand.
UINT32 ShopTableRevision( ) noexcept;

// usTrader is a merchant without a profile, or NOBODY. False: there is no such dealer.
bool OpenShopTable( INT8 bArmsDealer, SoldierID usTrader, TacticalActor& customer );
// How many boxes the customer's screen has for each offer. What lies there already stays.
void SetShopTableBoxes( int iDealersOffer, int iPlayersOffer );

// Stock's clicks. False when stock would have done nothing.
bool ClickShopTable( TacticalActor& customer, ShopTablePlace place, UINT16 usSlot, bool fRight, bool fAll );
// Out of a pocket, one or the whole stack, or the one ubObject says: onto the table, or
// into the hand when there is no room or fOffer is false.
bool TakeFromShopPocket( TacticalActor& customer, UINT8 ubPocket, bool fAll, bool fOffer, UINT8 ubObject = AnyItemBoxObject );
// What is in hand into a pocket; what was there comes into the hand.
bool PutIntoShopPocket( TacticalActor& customer, UINT8 ubPocket );
// Puts an item of the customer's on the table that is in no pocket. False: it is untouched.
bool OfferToShopTable( TacticalActor& customer, OBJECTTYPE& object );
// Money in hand goes to the players' account.
bool DepositShopMoney( TacticalActor& customer );
// Out of stock's money box into the hand: off the money in a pocket, or with NoItemBoxSlot
// off the players' account.
bool TakeShopMoney( TacticalActor& customer, UINT8 ubPocket, UINT32 uiAmount );
// Stock's Ctrl and a click on a pocket: the stack in there is filled up, from what is in
// hand too, or what is in hand goes onto the things in there.
bool TidyShopPocket( TacticalActor& customer, UINT8 ubPocket );
// What stock's item box does with a thing in the customer's pockets. fHand: what the order
// holds is in hand, and its slot says nothing. What comes off is in hand afterwards, when
// nothing else is. No bombs are set in a shop, and the key ring stays shut.
DedicatedCoopItemAnswer ChangeShopPocket( TacticalActor& customer, ItemBoxOrder order, bool fHand );

bool DealAtShopTable( TacticalActor& customer );
// The answer to what the host was asked, about the sum it was asked for. False when nothing
// was asked, or when it is another sum by now: then nothing is paid.
bool AnswerShopTable( TacticalActor& customer, ShopTableQuestion question, bool fYes, UINT32 uiAsked );
void QuietShopTable( );
// Stock's Done button: a word about what still lies there first, then goodbye.
void LeaveShopTable( TacticalActor& customer );

// Whatever went on around the table since the last look: other goods, a pocket that was
// emptied, a merc who walked away with what they offered. Changes the revision then.
void LookAtShopTable( TacticalActor& customer );
// Once a frame: the dealer talks, and all that is looked at again. False when the
// dealer has said goodbye and the shop can close.
bool ServeShopTable( TacticalActor& customer );
// TRUE once when stock had no room left for something.
bool TakeShopTableNoRoom( );
bool ShopTableLeaving( ) noexcept;
// A question of the deal stands (ShopTableHost::asks).
bool ShopTableWaitsForAnswer( ) noexcept;

// Something of the players' is in hand or on the table and in no pocket: no save has it.
bool ShopTableHoldsThings( );
// Everything of the players' goes back: to its pocket, its owner, the customer, or the
// ground at the customer's feet (sFallbackGridNo when there is no customer any more).
void CloseShopTable( TacticalActor* customer, INT32 sFallbackGridNo, INT8 bFallbackLevel );

// What lies where. The prices are those for this customer.
const std::vector<INVENTORY_IN_SLOT>& ShopTableGoods( );
const INVENTORY_IN_SLOT* ShopTableDealersOffer( int& iBoxes );
const INVENTORY_IN_SLOT* ShopTablePlayersOffer( int& iBoxes );
const INVENTORY_IN_SLOT* ShopTableHand( );
void PriceShopTable( TacticalActor& customer, std::vector<UINT32>& goods, std::vector<UINT32>& dealersOffer );
// True when the item in hand came from the dealer's offer: it may go back there.
bool ShopTableHandFromDealer( ) noexcept;

#endif
