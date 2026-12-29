#ifndef TACTICAL_SHOP_HOST_H
#define TACTICAL_SHOP_HOST_H

#include "types.h"

class OBJECTTYPE;
class TacticalActor;

// Stock's trade screen (ShopKeeper Interface.cpp) in the two programs of a co-op game,
// where the shop itself and what is seen of it are apart.
//
// The table is the server's half: the dealer, the goods, both offers and the deal, all in
// stock's own variables and moved by stock's own functions, and nothing on a screen. While
// a table host is bound
//   - stock opens no screen: it tells the host who wants to trade with whom (opens);
//   - no boxes, buttons, help texts or cursors are touched;
//   - a question of the deal goes to the host (asks), who puts it to the player.
//
// The screen is the client's half: stock's pictures and buttons over a copy of that table.
// While a screen host is bound
//   - a click that would move something tells the host what was clicked and stops there;
//   - prices, goods and money are the server's (uiItemPrice, fill, money);
//   - the game is not paused and the screen is not left by itself: the client draws it as
//     one frame of its own.
//
// Neither is ever bound in the game itself: there every line below is a test that fails,
// and stock goes on as it always did.

// The deal's questions, with the numbers of stock's shopkeeper events (Dialogue Control.cpp).
enum class ShopTableQuestion : UINT8
{
	TooPoor = 0,          // a notice: the player cannot pay
	TopUpDifference = 1,  // the rest of a trade from the account?
	PayFromAccount = 2,   // all of it from the account?
	TopUpIntel = 8,
	PayIntel = 9,
};

struct ShopTableHost
{
	// Somebody wants to trade: bArmsDealer as in Arms Dealer Init.h, usTrader a merchant
	// without a profile or NOBODY.
	void (*opens)( INT8 bArmsDealer, UINT16 usTrader ) = nullptr;
	void (*asks)( ShopTableQuestion question, UINT32 uiAmount ) = nullptr;
	// Somebody hands the dealer something: it goes onto the table, or stays as it is.
	void (*gets)( TacticalActor& giver, TacticalActor& dealer, OBJECTTYPE& gift ) = nullptr;
};

inline const ShopTableHost* gpShopTableHost = nullptr;

// Null takes it away again. The host must outlive its being bound.
inline void BindShopTableHost( const ShopTableHost* pHost ) { gpShopTableHost = pHost; }

inline BOOLEAN ShopTableOnly( ) { return gpShopTableHost != nullptr; }

// TRUE when stock must not open the screen itself.
inline BOOLEAN ShopTableHostOpens( INT8 bArmsDealer, UINT16 usTrader )
{
	if ( !gpShopTableHost ) return FALSE;
	if ( gpShopTableHost->opens ) gpShopTableHost->opens( bArmsDealer, usTrader );
	return TRUE;
}

inline BOOLEAN ShopTableHostAsks( ShopTableQuestion question, UINT32 uiAmount )
{
	if ( !gpShopTableHost ) return FALSE;
	if ( gpShopTableHost->asks ) gpShopTableHost->asks( question, uiAmount );
	return TRUE;
}

// TRUE when stock must not open the screen for a gift. What is left of it is still the giver's.
inline BOOLEAN ShopTableHostGets( TacticalActor& giver, TacticalActor& dealer, OBJECTTYPE& gift )
{
	if ( !gpShopTableHost ) return FALSE;
	if ( gpShopTableHost->gets ) gpShopTableHost->gets( giver, dealer, gift );
	return TRUE;
}

enum class ShopScreenPart : UINT8
{
	Goods,         // a slot of the dealer's goods, counted from the first page on
	DealersOffer,
	PlayersOffer,
	Transaction,
	Leave,
	Quiet,         // a click on the dealer's face or words
};

struct ShopScreenHost
{
	void (*press)( ShopScreenPart part, UINT16 usSlot, BOOLEAN fRight ) = nullptr;
	// Puts the dealer's goods into gpTempDealersInventory.
	void (*fill)( ) = nullptr;
	// What the players have to pay with: money, or intel for who deals in that.
	INT32 (*money)( BOOLEAN fIntel ) = nullptr;
	// Whether this merc stands where they can trade; stock shuts the pockets of one who does not.
	BOOLEAN (*reaches)( const TacticalActor& merc ) = nullptr;
	// The campaign's clock in minutes: when a repair is done is told by it.
	UINT32 (*minute)( ) = nullptr;
};

inline const ShopScreenHost* gpShopScreenHost = nullptr;

inline void BindShopScreenHost( const ShopScreenHost* pHost ) { gpShopScreenHost = pHost; }

inline BOOLEAN ShopScreenHosted( ) { return gpShopScreenHost != nullptr; }

// TRUE when stock must leave it at that, also when the host has no use for the click.
inline BOOLEAN ShopScreenHostTakes( ShopScreenPart part, UINT16 usSlot = 0, BOOLEAN fRight = FALSE )
{
	if ( !gpShopScreenHost ) return FALSE;
	if ( gpShopScreenHost->press ) gpShopScreenHost->press( part, usSlot, fRight );
	return TRUE;
}

// What the screen's host does with the screen itself (ShopKeeper Interface.cpp). Between
// these, ShopKeeperScreenHandle draws one frame. A host is bound, and the merc panel is the
// customer's.

// The next frame puts the screen up. ShopScreenIsUp says after it whether that worked.
void OpenShopScreen( INT8 bArmsDealer, UINT16 usTrader );
BOOLEAN ShopScreenIsUp( );
void CloseShopScreen( );
// The goods are others now: fill is asked again, and the page stays the one it was.
void RefreshShopScreenGoods( );
// The mouse lets go of what hung on it: before gMoveingItem gets something else.
void DropShopScreenHand( );
// gMoveingItem hangs on the mouse, which stays where the thing may go to.
void HoldShopScreenHand( BOOLEAN fFromDealersOffer );
// The dealer's words beside their face, without quote marks; NULL when there are none.
void ShowShopScreenWords( const CHAR16* pWords );
// The dealer's mouth moves, unless the voice pauses just now.
void ShowShopScreenTalks( BOOLEAN fTalks, BOOLEAN fPauses );
// Stock's boxes. `answer` gets MSG_BOX_RETURN_YES, _NO or _OK.
void AskShopScreenQuestion( ShopTableQuestion question, UINT32 uiAmount, void (*answer)( UINT8 ubAnswer ) );
void AskShopScreenDeposit( UINT32 uiAmount, void (*answer)( UINT8 ubAnswer ) );
// Stock's Alt+X.
void AskShopScreenToLeaveGame( void (*answer)( UINT8 ubAnswer ) );
void TellShopScreenNoRoom( );
void TellShopScreen( const CHAR16* pWords );
// Stock's word for the talk panel's row "Give" with a dealer: Buy/Sell, Buy, Sell or
// Repair. The kind is ubTypeOfArmsDealer (Arms Dealer Init.h); NULL for another number.
const CHAR16* ShopWordFor( UINT8 ubKindOfDealer );

#endif
