#include "builddefines.h"
#include "types.h"
#include "ShopTable.h"
#include "ShopKeeper Interface.h"
#include "Arms Dealer Init.h"
#include "Animation Data.h"
#include "Cursor Control.h"
#include "Cursors.h"
#include "Dialogue Control.h"
#include "faces.h"
#include "finances.h"
#include "Game Clock.h"
#include "Handle Items.h"
#include "GameSettings.h"
#include "input.h"
#include "english.h"
#include "Interface Items.h"
#include "Interface Panels.h"
#include "InterfaceItemImages.h"
#include "Isometric Utils.h"
#include "Items.h"
#include "ItemBoxActions.h"
#include "Item Types.h"
#include "LaptopSave.h"
#include "MessageBoxScreen.h"
#include "Morale.h"
#include "mousesystem.h"
#include "ShopKeeper Quotes.h"
#include "Soldier Add.h"
#include "Soldier macros.h"
#include "Soldier Profile Constants.h"
#include "SoldierRepository.h"
#include "TacticalActor.h"
#include "TacticalActorEquipment.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"
#include "TacticalInventoryUiLegacy.h"
#include "TacticalWorldAdapter.h"
#include "Overhead.h"
#include "Town Militia.h"
#include "Weapons.h"
#include "World Items.h"
#include "worldman.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <exception>
#include <memory>
#include <utility>

// Stock's table, all of it in ShopKeeper Interface.cpp.
extern INT8 gbSelectedArmsDealerID;
extern SoldierID gusIDOfCivTrader;
extern std::vector<INVENTORY_IN_SLOT> gpTempDealersInventory;
extern INVENTORY_IN_SLOT ArmsDealerOfferArea[];
extern INVENTORY_IN_SLOT PlayersOfferArea[];
extern int gDealersInventoryActiveRegions;
extern int gDealersOfferActiveRegions;
extern int gPlayersOfferActiveRegions;
extern BOOLEAN gfSKIScreenExit;
extern BOOLEAN gfUserHasRequestedToLeave;
extern BOOLEAN gfRemindedPlayerToPickUpHisStuff;
extern BOOLEAN gfDoneBusinessThisSession;
extern BOOLEAN gfDealerHasSaidTheEvaluateQuoteOnceThisSession;
extern BOOLEAN gfAlreadySaidTooMuchToRepair;
extern BOOLEAN gfPerformTransactionInProgress;
extern BOOLEAN gfDisplayNoRoomMsg;
extern BOOLEAN gfDoEvaluationAfterOpening;
extern BOOLEAN gfResetShopKeepIdleQuote;
extern BOOLEAN gfIsTheShopKeeperTalking;
extern BOOLEAN gfCommonQuoteUsedThisSession[];
extern BOOLEAN gfSMDisableForItems;
extern INT32 giShopKeeperFaceIndex;
extern UINT32 guiRandomQuoteDelayTime;
extern OBJECTTYPE* gpItemPointer;

void SelectDealersInventoryRegionCallBack( MOUSE_REGION* pRegion, INT32 iReason );
void SelectDealersOfferSlotsRegionCallBack( MOUSE_REGION* pRegion, INT32 iReason );
void SelectPlayersOfferSlotsRegionCallBack( MOUSE_REGION* pRegion, INT32 iReason );
void InitializeShopKeeper( BOOLEAN fResetPage );
BOOLEAN InitShopKeepersFace( UINT8 usProfileID );
void HandleShopKeeperDialog( UINT8 ubInit );
void HandleCheckIfEnoughOnTheTable( void );
void HandlePossibleRepairDelays( );
void ResetAllQuoteSaidFlags( );
void ShutUpShopKeeper( );
void ExitSKIRequested( );
void PerformTransaction( UINT32 uiMoneyFromPlayersAccount );
UINT32 CalculateTotalArmsDealerCost( );
UINT32 CalculateTotalPlayersValue( );
UINT32 CalcShopKeeperItemPrice( BOOLEAN fDealerSelling, BOOLEAN fUnitPriceOnly, UINT16 usItemID, FLOAT dModifier, OBJECTTYPE* pItemObject );
UINT32 EvaluateInvSlot( INVENTORY_IN_SLOT* pInvSlot );
BOOLEAN WillShopKeeperRejectObjectsFromPlayer( INT8 bDealerId, INT8 bSlotId );
BOOLEAN OfferObjectToDealer( OBJECTTYPE* pComplexObject, UINT8 ubOwnerProfileId, INT16 bOwnerSlotId );
BOOLEAN SKITryToAddInvToMercsInventory( INVENTORY_IN_SLOT* pInv, TacticalActor* pSoldier );
void ShopkeeperAddItemToPool( INT32 sGridNo, OBJECTTYPE* pObject, INT8 bVisible, UINT8 ubLevel, UINT16 usFlags, INT8 bRenderZHeightAboveLevel );
void ClearPlayersOfferSlot( INT32 ubSlotToClear );
void ClearArmsDealerOfferSlot( INT32 ubSlotToClear );

// Interface Panels.cpp and Items.cpp
BOOLEAN HandleNailsVestFetish( TacticalActor* pSoldier, UINT32 uiHandPos, UINT16 usReplaceItem );
BOOLEAN ChangeZipperStatus( TacticalActor* pSoldier, BOOLEAN newStatus );
void SetNewItem( TacticalActor* pSoldier, UINT8 ubInvPos, BOOLEAN fNewItem );

namespace
{
	// Stock's numbers (ShopKeeper Interface.cpp).
	constexpr int SLOTS_IN_AN_OFFER = 500;
	constexpr UINT32 FIRST_IDLE_QUOTE_DELAY = 15000;
	// What a screen of 640 by 480 has, until the customer's screen has said its own.
	constexpr int USUAL_BOXES = 12;
	// Stock counts on more boxes than a repairman takes things at once (OfferObjectToDealer).
	constexpr int FEWEST_BOXES = 5;

	bool gfTableOpen = false;
	UINT32 guiTableRevision = 0;
	bool gfHandFromDealer = false;
	// The dealer's list as it was when the goods were laid out.
	UINT64 guiListLaidOut = 0;

	void Changed( ) { ++guiTableRevision; }

	bool Repairs( ) { return armsDealerInfo[ gbSelectedArmsDealerID ].ubTypeOfArmsDealer == ARMS_DEALER_REPAIRS; }
	bool WantsIntel( ) { return ( armsDealerInfo[ gbSelectedArmsDealerID ].uiFlags & ARMS_DEALER_DEALWITHINTEL ) != 0; }
	bool HandFull( ) { return gMoveingItem.sItemIndex != 0 && gMoveingItem.ItemObject.exists( ); }

	// Stock's shop trades with the merc whose panel is open, puts what is picked up on the
	// item cursor and asks which keys are held down. The server has none of these: for one
	// call they are what the player's order says, and afterwards what they were.
	class Turn
	{
	public:
		explicit Turn( TacticalActor& customer, bool fAll = false )
			: merc_( GetJa2TacticalInventoryActor( TacticalInventoryActorRole::SelectedMerc ) ),
			  pointer_( gpItemPointer ), disabled_( gfSMDisableForItems ), shift_( gfKeyState[ SHIFT ] )
		{
			(void)SetSMCurrentMerc( GetJa2TacticalEntityId( customer ) );
			gfKeyState[ SHIFT ] = fAll ? TRUE : FALSE;
			gpItemPointer = HandFull( ) ? &gMoveingItem.ItemObject : NULL;
			gfSMDisableForItems = !CanMercInteractWithSelectedShopkeeper( &customer );
		}
		~Turn( )
		{
			gfKeyState[ SHIFT ] = shift_;
			gfSMDisableForItems = disabled_;
			// Nothing on the server may take this for an item cursor of its own.
			gpItemPointer = pointer_ == &gMoveingItem.ItemObject ? NULL : pointer_;
			ClearItemPointerSoldier( );
			if ( merc_ != TacticalEntityId{} ) (void)SetSMCurrentMerc( merc_ );
			else ClearSMCurrentMerc( );
		}
		Turn( const Turn& ) = delete;
		Turn& operator=( const Turn& ) = delete;

	private:
		TacticalEntityId merc_;
		OBJECTTYPE* pointer_;
		BOOLEAN disabled_;
		BOOLEAN shift_;
	};

	// What is worn or in the hands changes what the merc sees, hears and can do.
	class HandsBefore
	{
	public:
		explicit HandsBefore( TacticalActor& merc ) : merc_( merc )
		{
			for ( UINT8 slot = 0; slot <= SECONDHANDPOS; ++slot ) items_[ slot ] = ItemIn( slot );
		}
		~HandsBefore( )
		{
			for ( UINT8 slot = 0; slot <= SECONDHANDPOS; ++slot )
				if ( IsJa2TacticalWorldLoaded( ) && ItemIn( slot ) != items_[ slot ] )
					HandleTacticalEffectsOfEquipmentChange( &merc_, slot, items_[ slot ], ItemIn( slot ) );
		}

	private:
		UINT16 ItemIn( UINT8 slot ) const
		{
			return merc_.inventory( )[ slot ].exists( ) ? merc_.inventory( )[ slot ].usItem : NOTHING;
		}
		TacticalActor& merc_;
		UINT16 items_[ SECONDHANDPOS + 1 ];
	};

	TacticalActor* OwnerOf( const INVENTORY_IN_SLOT& slot )
	{
		if ( slot.ubIdOfMercWhoOwnsTheItem == NO_PROFILE ) return NULL;
		const SoldierID id = GetSoldierIDFromMercID( slot.ubIdOfMercWhoOwnsTheItem );
		return id < NOBODY ? GetJa2SoldierRepository( ).resolve( id.i ) : NULL;
	}

	// The pocket an item on the table still lies in, hatched out, until the deal is done.
	OBJECTTYPE* PocketOf( const INVENTORY_IN_SLOT& slot )
	{
		if ( slot.bSlotIdInOtherLocation < 0 ) return NULL;
		TacticalActor* const owner = OwnerOf( slot );
		if ( !owner || slot.bSlotIdInOtherLocation >= (INT16)owner->inventory( ).size( ) ) return NULL;
		return &owner->inventory( )[ slot.bSlotIdInOtherLocation ];
	}

	// Stock takes things only out of the pockets of who stands at the counter, and stops the
	// program over anybody else.
	bool StandsHere( const INVENTORY_IN_SLOT& slot )
	{
		TacticalActor* const owner = OwnerOf( slot );
		return owner && CanMercInteractWithSelectedShopkeeper( owner );
	}

	bool SameThing( const OBJECTTYPE& left, const OBJECTTYPE& right )
	{
		return left.exists( ) && right.exists( ) && left.usItem == right.usItem &&
			left.ubNumberOfObjects == right.ubNumberOfObjects;
	}

	bool IsMoney( const INVENTORY_IN_SLOT& slot ) { return Item[ slot.sItemIndex ].usItemClass == IC_MONEY; }

	// The game goes on around the table: whoever owns an item may have used it, handed it
	// on or lost it since, or have walked away with it. What is no longer in its pocket is no
	// longer offered, or there would be two of it; what changed in there is offered as it is now.
	void LookIntoPockets( )
	{
		UINT8 owner = NO_PROFILE;
		bool here = false;
		const auto standsHere = [ & ]( const INVENTORY_IN_SLOT& slot ) {
			if ( slot.ubIdOfMercWhoOwnsTheItem != owner )
			{
				owner = slot.ubIdOfMercWhoOwnsTheItem;
				here = StandsHere( slot );
			}
			return here;
		};
		for ( int cnt = 0; cnt < gPlayersOfferActiveRegions; ++cnt )
		{
			INVENTORY_IN_SLOT& slot = PlayersOfferArea[ cnt ];
			if ( !slot.fActive || slot.bSlotIdInOtherLocation < 0 ) continue;
			OBJECTTYPE* const pocket = PocketOf( slot );
			// A purse that was emptied is still an object of nothing.
			if ( !pocket || !SameThing( *pocket, slot.ItemObject ) || !standsHere( slot ) ||
				( pocket->usItem == MONEY && !(*pocket)[ 0 ]->data.money.uiMoneyAmount ) )
			{
				ClearPlayersOfferSlot( cnt );
				Changed( );
			}
			else if ( !( *pocket == slot.ItemObject ) )
			{
				slot.ItemObject = *pocket;
				if ( IsMoney( slot ) && ( slot.uiFlags & ARMS_INV_PLAYERS_ITEM_HAS_VALUE ) )
					slot.uiItemPrice = slot.ItemObject[ 0 ]->data.money.uiMoneyAmount;
				Changed( );
			}
		}
		if ( !Repairs( ) ) return;
		for ( int cnt = 0; cnt < gDealersOfferActiveRegions; ++cnt )
		{
			INVENTORY_IN_SLOT& slot = ArmsDealerOfferArea[ cnt ];
			if ( !slot.fActive || slot.bSlotIdInOtherLocation < 0 ) continue;
			const OBJECTTYPE* const pocket = PocketOf( slot );
			// Somebody else may have repaired it meanwhile.
			if ( !pocket || !SameThing( *pocket, slot.ItemObject ) || !standsHere( slot ) ||
				( (*pocket)[ 0 ]->data.objectStatus >= 100 && slot.ItemObject[ 0 ]->data.objectStatus < 100 ) )
			{
				ClearArmsDealerOfferSlot( cnt );
				Changed( );
			}
			else if ( !( *pocket == slot.ItemObject ) )
			{
				slot.ItemObject = *pocket;
				Changed( );
			}
		}
	}

	// The same for everybody whose things are on the table: a click or a deal takes them
	// out of a pocket, and the pocket may be what the merc wears.
	class OwnersBefore
	{
	public:
		explicit OwnersBefore( TacticalActor& customer )
		{
			Add( &customer );
			for ( int cnt = 0; cnt < gPlayersOfferActiveRegions; ++cnt ) Add( PlayersOfferArea[ cnt ] );
			if ( Repairs( ) )
				for ( int cnt = 0; cnt < gDealersOfferActiveRegions; ++cnt ) Add( ArmsDealerOfferArea[ cnt ] );
		}

	private:
		void Add( const INVENTORY_IN_SLOT& slot )
		{
			if ( slot.fActive && slot.bSlotIdInOtherLocation >= 0 ) Add( OwnerOf( slot ) );
		}
		void Add( TacticalActor* merc )
		{
			if ( !merc || std::find( mercs_.begin( ), mercs_.end( ), merc ) != mercs_.end( ) ) return;
			mercs_.push_back( merc );
			hands_.push_back( std::make_unique<HandsBefore>( *merc ) );
		}
		std::vector<TacticalActor*> mercs_;
		std::vector<std::unique_ptr<HandsBefore>> hands_;
	};

	// The item in hand belongs into a pocket: somebody may have filled that since, or walked
	// away with it.
	void LoosenHand( )
	{
		if ( gMoveingItem.bSlotIdInOtherLocation < 0 ) return;
		const OBJECTTYPE* const pocket = PocketOf( gMoveingItem );
		if ( !pocket || pocket->exists( ) || !StandsHere( gMoveingItem ) ) gMoveingItem.bSlotIdInOtherLocation = -1;
	}

	// After something was done with what is in hand: it may be gone, or another thing now,
	// which belongs to no pocket.
	void KeepInHand( )
	{
		if ( gMoveingItem.sItemIndex == 0 ) return;
		if ( !gMoveingItem.ItemObject.exists( ) )
		{
			SetSkiCursor( CURSOR_NORMAL );
			gfHandFromDealer = false;
		}
		else if ( gMoveingItem.ItemObject.usItem != gMoveingItem.sItemIndex )
		{
			gpItemPointer = &gMoveingItem.ItemObject;
			BeginSkiItemPointer( PLAYERS_INVENTORY, -1, FALSE );
			gfHandFromDealer = false;
		}
	}

	// What the screen does each time it draws the player's offer: worth depends on who trades.
	void ValueOffer( )
	{
		if ( Repairs( ) ) return;
		for ( int cnt = 0; cnt < gPlayersOfferActiveRegions; ++cnt )
		{
			INVENTORY_IN_SLOT& slot = PlayersOfferArea[ cnt ];
			if ( !slot.fActive || IsMoney( slot ) || ( slot.uiFlags & ARMS_INV_JUST_PURCHASED ) ||
				WillShopKeeperRejectObjectsFromPlayer( gbSelectedArmsDealerID, (INT8)cnt ) ) continue;
			const UINT32 price = slot.uiItemPrice, flags = slot.uiFlags;
			EvaluateInvSlot( &slot );
			if ( slot.uiItemPrice != price || slot.uiFlags != flags ) Changed( );
		}
	}

	// Enough of the dealer's own list to see that somebody else changed it: new goods at
	// midnight, an ordered item that came in, a repair that is done.
	UINT64 DealersList( )
	{
		UINT64 sum = 14695981039346656037ull;
		const auto add = [ &sum ]( UINT64 value ) { sum = ( sum ^ value ) * 1099511628211ull; };
		const UINT32 now = GetWorldTotalMin( );
		for ( DEALER_SPECIAL_ITEM& item : gArmsDealersInventory[ gbSelectedArmsDealerID ] )
		{
			if ( !item.ItemIsInInventory( ) ) continue;
			add( item.object.usItem );
			add( item.object.ubNumberOfObjects );
			add( (UINT16)item.bItemCondition );
			if ( !item.IsUnderRepair( ) ) continue;
			add( item.uiRepairDoneTime );
			add( item.uiRepairDoneTime <= now ? 1 : 2 );
		}
		return sum;
	}

	void LayOutGoods( BOOLEAN fFirst )
	{
		InitializeShopKeeper( fFirst );
		guiListLaidOut = DealersList( );
		Changed( );
	}

	void LookAtGoods( )
	{
		if ( DealersList( ) == guiListLaidOut ) return;
		// The dealer's offer counts slots of the list that is laid out anew.
		if ( !Repairs( ) )
			for ( int cnt = 0; cnt < gDealersOfferActiveRegions; ++cnt )
				if ( ArmsDealerOfferArea[ cnt ].fActive ) ClearArmsDealerOfferSlot( cnt );
		LayOutGoods( FALSE );
	}

	void ForgetTable( )
	{
		for ( int cnt = 0; cnt < SLOTS_IN_AN_OFFER; ++cnt )
		{
			ArmsDealerOfferArea[ cnt ].initialize( );
			PlayersOfferArea[ cnt ].initialize( );
		}
		gMoveingItem.initialize( );
		gfHandFromDealer = false;
		gpTempDealersInventory.clear( );
		gfSKIScreenExit = FALSE;
		gfUserHasRequestedToLeave = FALSE;
		gfRemindedPlayerToPickUpHisStuff = FALSE;
		gfDoneBusinessThisSession = FALSE;
		gfDealerHasSaidTheEvaluateQuoteOnceThisSession = FALSE;
		gfAlreadySaidTooMuchToRepair = FALSE;
		gfPerformTransactionInProgress = FALSE;
		gfDisplayNoRoomMsg = FALSE;
		gfDoEvaluationAfterOpening = FALSE;
		gfResetShopKeepIdleQuote = TRUE;
		gfIsTheShopKeeperTalking = FALSE;
		giShopKeepDialogueEventinProgress = -1;
		guiRandomQuoteDelayTime = FIRST_IDLE_QUOTE_DELAY;
		std::memset( gfCommonQuoteUsedThisSession, FALSE, NUM_COMMON_SK_QUOTES * sizeof( BOOLEAN ) );
	}

	// Another question or click takes the place of one that was not answered.
	void DropQuestion( ) { gfPerformTransactionInProgress = FALSE; }

	void Click( ShopTablePlace place, UINT16 usSlot, bool fRight )
	{
		MOUSE_REGION region{};
		MSYS_SetRegionUserData( &region, 0, usSlot );
		const INT32 reason = fRight ? MSYS_CALLBACK_REASON_RBUTTON_UP : MSYS_CALLBACK_REASON_LBUTTON_UP;
		if ( place == ShopTablePlace::Goods ) SelectDealersInventoryRegionCallBack( &region, reason );
		else if ( place == ShopTablePlace::DealersOffer ) SelectDealersOfferSlotsRegionCallBack( &region, reason );
		else SelectPlayersOfferSlotsRegionCallBack( &region, reason );
	}

	bool CanTakeBack( TacticalActor* merc )
	{
		// Once the sector is gone everybody still has their pockets.
		return merc && merc->roster( ).active( ) && merc->vitals( ).health( ) > 0 &&
			!( merc->status( ).flags( ) & SOLDIER_VEHICLE ) && !AM_A_ROBOT( merc ) &&
			( !IsJa2TacticalWorldLoaded( ) || ( merc->roster( ).inSector( ) && !TileIsOutOfBounds( merc->position( ).gridNo( ) ) ) );
	}

	void GiveTo( INVENTORY_IN_SLOT& slot, TacticalActor* merc )
	{
		if ( !slot.ItemObject.exists( ) || !CanTakeBack( merc ) ) return;
		const HandsBefore hands( *merc );
		// Money that went into a pocket with room for all of it is still an object of nothing.
		if ( SKITryToAddInvToMercsInventory( &slot, merc ) ) slot.ItemObject.initialize( );
	}

	void GiveBack( INVENTORY_IN_SLOT& slot, bool fInHand, TacticalActor* customer, INT32 sGridNo, INT8 bLevel )
	{
		if ( !slot.fActive || !slot.ItemObject.exists( ) ) { slot.initialize( ); return; }
		if ( slot.bSlotIdInOtherLocation >= 0 && !fInHand )
		{
			// Never left its pocket. When it is not there any more, its owner used it up,
			// and giving it back would make a second one.
			slot.initialize( );
			return;
		}
		if ( fInHand && slot.bSlotIdInOtherLocation >= 0 )
		{
			OBJECTTYPE* const pocket = PocketOf( slot );
			if ( pocket && !pocket->exists( ) && CanTakeBack( OwnerOf( slot ) ) )
			{
				const HandsBefore hands( *OwnerOf( slot ) );
				*pocket = slot.ItemObject;
				slot.initialize( );
				return;
			}
			slot.bSlotIdInOtherLocation = -1;
		}
		// What was repaired may belong to somebody far away: as in stock, who trades fetches it.
		if ( ( slot.uiFlags & ARMS_INV_ITEM_REPAIRED ) && IsJa2TacticalWorldLoaded( ) && !StandsHere( slot ) ) GiveTo( slot, customer );
		GiveTo( slot, OwnerOf( slot ) );
		GiveTo( slot, customer );
		if ( slot.ItemObject.exists( ) && IsJa2TacticalWorldLoaded( ) && !TileIsOutOfBounds( sGridNo ) )
			ShopkeeperAddItemToPool( sGridNo, &slot.ItemObject, VISIBLE, bLevel, 0, 0 );
		slot.initialize( );
	}
}

bool ShopTableIsOpen( ) noexcept { return gfTableOpen; }
UINT32 ShopTableRevision( ) noexcept { return guiTableRevision; }
bool ShopTableLeaving( ) noexcept { return gfTableOpen && gfUserHasRequestedToLeave; }
bool ShopTableHandFromDealer( ) noexcept { return gfHandFromDealer; }
bool ShopTableWaitsForAnswer( ) noexcept { return gfTableOpen && gfPerformTransactionInProgress; }

TacticalActor* FindShopTableTrader( INT8 bArmsDealer, SoldierID usTrader )
{
	if ( bArmsDealer < 0 || bArmsDealer >= NUM_ARMS_DEALERS ) return NULL;
	const UINT8 profile = armsDealerInfo[ bArmsDealer ].ubShopKeeperID;
	TacticalActor* const trader = usTrader != NOBODY ? GetJa2SoldierRepository( ).resolve( usTrader.i ) :
		profile < NUM_PROFILES ? FindSoldierByProfileID( profile, FALSE ) : NULL;
	return trader && trader->roster( ).active( ) && trader->roster( ).inSector( ) ? trader : NULL;
}

bool CanTradeAtShopTable( TacticalActor& merc, INT8 bArmsDealer, SoldierID usTrader )
{
	if ( !FindShopTableTrader( bArmsDealer, usTrader ) ) return false;
	const INT8 dealer = gbSelectedArmsDealerID;
	const SoldierID trader = gusIDOfCivTrader;
	gbSelectedArmsDealerID = bArmsDealer;
	gusIDOfCivTrader = usTrader;
	const bool can = CanMercInteractWithSelectedShopkeeper( &merc ) != FALSE;
	gbSelectedArmsDealerID = dealer;
	gusIDOfCivTrader = trader;
	return can;
}

bool OpenShopTable( INT8 bArmsDealer, SoldierID usTrader, TacticalActor& customer )
{
	if ( gfTableOpen || !ShopTableOnly( ) || bArmsDealer < 0 || bArmsDealer >= NUM_ARMS_DEALERS ||
		(std::size_t)bArmsDealer >= gArmsDealersInventory.size( ) ) return false;
	const UINT8 profile = armsDealerInfo[ bArmsDealer ].ubShopKeeperID;
	if ( usTrader == NOBODY && profile == NO_PROFILE ) return false;

	gbSelectedArmsDealerID = bArmsDealer;
	gusIDOfCivTrader = usTrader;
	DropDialogueForUI( DIALOGUE_SHOPKEEPER_UI );
	ForgetTable( );
	gDealersInventoryActiveRegions = 0;
	gDealersOfferActiveRegions = USUAL_BOXES;
	gPlayersOfferActiveRegions = USUAL_BOXES;
	gfTableOpen = true;

	// From here on in the order of EnterShopKeeperInterface.
	const Turn turn( customer );
	if ( Repairs( ) ) HandlePossibleRepairDelays( );
	LayOutGoods( TRUE );
	giShopKeeperFaceIndex = -1;
	if ( profile != NO_PROFILE ) InitShopKeepersFace( profile );
	HandleShopKeeperDialog( 1 );
	ResetAllQuoteSaidFlags( );
	return true;
}

void SetShopTableBoxes( int iDealersOffer, int iPlayersOffer )
{
	if ( !gfTableOpen ) return;
	const auto boxes = []( int wanted, const INVENTORY_IN_SLOT* area ) {
		int count = (std::max)( FEWEST_BOXES, (std::min)( wanted, MAXIMUM_SHOP_TABLE_BOXES ) );
		for ( int cnt = count; cnt < MAXIMUM_SHOP_TABLE_BOXES; ++cnt )
			if ( area[ cnt ].fActive ) count = cnt + 1;
		return count;
	};
	const int dealers = boxes( iDealersOffer, ArmsDealerOfferArea ), players = boxes( iPlayersOffer, PlayersOfferArea );
	if ( dealers == gDealersOfferActiveRegions && players == gPlayersOfferActiveRegions ) return;
	gDealersOfferActiveRegions = dealers;
	gPlayersOfferActiveRegions = players;
	Changed( );
}

bool ClickShopTable( TacticalActor& customer, ShopTablePlace place, UINT16 usSlot, bool fRight, bool fAll )
{
	if ( !gfTableOpen || gfUserHasRequestedToLeave ) return false;
	const Turn turn( customer, fAll );
	LookIntoPockets( );
	LoosenHand( );
	const bool full = HandFull( );
	switch ( place )
	{
		case ShopTablePlace::Goods:
			// Stock hatches these out while something is in hand.
			if ( full || Repairs( ) || usSlot >= gpTempDealersInventory.size( ) ||
				!gpTempDealersInventory[ usSlot ].ItemObject.exists( ) &&
				!( fRight && ( gpTempDealersInventory[ usSlot ].uiFlags & ARMS_INV_ITEM_SELECTED ) ) ) return false;
			break;
		case ShopTablePlace::DealersOffer:
			if ( usSlot >= gDealersOfferActiveRegions || ( !full && !ArmsDealerOfferArea[ usSlot ].fActive ) ||
				( full && ( !Repairs( ) || !gfHandFromDealer ) ) ) return false;
			if ( fRight && ( !Repairs( ) || !ArmsDealerOfferArea[ usSlot ].fActive ) ) return false;
			break;
		case ShopTablePlace::PlayersOffer:
			if ( usSlot >= gPlayersOfferActiveRegions ||
				( !PlayersOfferArea[ usSlot ].fActive && ( fRight || !full ) ) ) return false;
			break;
	}
	DropQuestion( );

	const INVENTORY_IN_SLOT held = gMoveingItem;
	const bool swapped = full && !fRight &&
		( place == ShopTablePlace::DealersOffer ? ArmsDealerOfferArea[ usSlot ].fActive : PlayersOfferArea[ usSlot ].fActive );
	const OwnersBefore owners( customer );
	// The player has not heard yet of an earlier click that found no room.
	const BOOLEAN untold = gfDisplayNoRoomMsg;
	gfDisplayNoRoomMsg = FALSE;
	Click( place, usSlot, fRight );

	if ( full && !HandFull( ) && gfDisplayNoRoomMsg )
	{
		// Stock takes a thing apart for the repairman, finds no room for the parts and has
		// nothing left to put back. Here it stays in hand.
		gMoveingItem = held;
	}
	else if ( HandFull( ) && ( !full || swapped ) ) gfHandFromDealer = place == ShopTablePlace::DealersOffer;
	if ( untold ) gfDisplayNoRoomMsg = TRUE;
	if ( !HandFull( ) ) gfHandFromDealer = false;
	ValueOffer( );
	Changed( );
	return true;
}

bool TakeFromShopPocket( TacticalActor& customer, UINT8 ubPocket, bool fAll, bool fOffer, UINT8 ubObject )
{
	if ( !gfTableOpen || gfUserHasRequestedToLeave || HandFull( ) || ubPocket >= customer.inventory( ).size( ) ) return false;
	const Turn turn( customer, fAll );
	const UINT8 profile = customer.identity( ).profile( );
	OBJECTTYPE& pocket = customer.inventory( )[ ubPocket ];
	if ( gfSMDisableForItems || !pocket.exists( ) || ShouldSoldierDisplayHatchOnItem( profile, ubPocket ) ||
		( ubObject != AnyItemBoxObject && ubObject >= pocket.ubNumberOfObjects ) ||
		HandleNailsVestFetish( &customer, ubPocket, NOTHING ) ) return false;
	const bool pack = UsingNewInventorySystem( ) && Item[ pocket.usItem ].usItemClass == IC_LBEGEAR;
	if ( UsingNewInventorySystem( ) && ubPocket == BPACKPOCKPOS )
	{
		if ( customer.inventory( ).zipperFlag( ) && !ChangeZipperStatus( &customer, FALSE ) ) return false;
		// Their other pack lies somewhere: they may drop this one for it again.
		for ( UINT32 item = 0; item < guiNumWorldItems; ++item )
			if ( gWorldItems[ item ].soldierID == customer.identity( ).id( ) && gWorldItems[ item ].object.exists( ) )
			{
				customer.inventory( ).dropPackFlag( ) = TRUE;
				break;
			}
	}
	DropQuestion( );
	customer.inventory( ).newItemCount( ubPocket ) = 0;

	const UINT16 before = pocket.usItem;
	OBJECTTYPE taken;
	const int count = fAll ? ALL_OBJECTS : 1;
	// Stock's popup of a stack gives the one that was clicked.
	if ( ubObject != AnyItemBoxObject && pocket.ubNumberOfObjects > 1 ) pocket.RemoveObjectAtIndex( ubObject, &taken );
	else pocket.MoveThisObjectTo( taken, count, &customer, ubPocket );
	if ( !taken.exists( ) ) pocket.MoveThisObjectTo( taken, count );
	if ( !taken.exists( ) ) return false;

	// A pack's own pockets cannot stay on the merc while it lies on the table: it leaves for good.
	const INT16 link = pocket.exists( ) || pack ? -1 : ubPocket;
	const OBJECTTYPE whole( taken );
	if ( !fOffer || !OfferObjectToDealer( &taken, profile, link ) )
	{
		taken = whole;
		gpItemPointer = &taken;
		BeginSkiItemPointer( PLAYERS_INVENTORY, link, FALSE );
		gfHandFromDealer = false;
	}
	const UINT16 after = pocket.exists( ) ? pocket.usItem : NOTHING;
	if ( after != before ) HandleTacticalEffectsOfEquipmentChange( &customer, ubPocket, before, after );
	ValueOffer( );
	Changed( );
	return true;
}

bool PutIntoShopPocket( TacticalActor& customer, UINT8 ubPocket )
{
	if ( !gfTableOpen || !HandFull( ) || ubPocket >= customer.inventory( ).size( ) ) return false;
	const Turn turn( customer );
	LoosenHand( );
	OBJECTTYPE& pocket = customer.inventory( )[ ubPocket ];
	OBJECTTYPE& held = gMoveingItem.ItemObject;
	if ( gfSMDisableForItems || ShouldSoldierDisplayHatchOnItem( customer.identity( ).profile( ), ubPocket ) ||
		!CanItemFitInPosition( &customer, &held, ubPocket, FALSE ) ||
		HandleNailsVestFetish( &customer, ubPocket, held.usItem ) ) return false;
	if ( UsingNewInventorySystem( ) && ubPocket == BPACKPOCKPOS )
	{
		if ( customer.inventory( ).zipperFlag( ) && !ChangeZipperStatus( &customer, FALSE ) ) return false;
		customer.inventory( ).dropPackFlag( ) = FALSE;
	}
	DropQuestion( );
	const BOOLEAN bought = ( gMoveingItem.uiFlags & ( ARMS_INV_JUST_PURCHASED | ARMS_INV_ITEM_REPAIRED ) ) ? TRUE : FALSE;
	const UINT16 before = pocket.exists( ) ? pocket.usItem : NOTHING, item = held.usItem;
	const bool placed = PlaceObject( &customer, ubPocket, &held ) != FALSE;
	if ( placed )
	{
		HandleTacticalEffectsOfEquipmentChange( &customer, ubPocket, before, pocket.exists( ) ? pocket.usItem : NOTHING );
		SetNewItem( &customer, ubPocket, bought );
	}
	if ( !held.exists( ) )
	{
		SetSkiCursor( CURSOR_NORMAL );
		gfHandFromDealer = false;
	}
	else if ( held.usItem != item )
	{
		// What lay there is in hand now, and belongs to no pocket.
		gpItemPointer = &held;
		BeginSkiItemPointer( PLAYERS_INVENTORY, -1, FALSE );
		gfHandFromDealer = false;
	}
	TacticalActorEquipment::refreshFlashlights( customer );
	RefreshSoldierMorale( &customer );
	Changed( );
	return placed;
}

bool OfferToShopTable( TacticalActor& customer, OBJECTTYPE& object )
{
	if ( !gfTableOpen || !object.exists( ) ) return false;
	const Turn turn( customer );
	OBJECTTYPE offered( object );
	if ( !OfferObjectToDealer( &offered, customer.identity( ).profile( ), -1 ) ) return false;
	object.initialize( );
	Changed( );
	return true;
}

bool DepositShopMoney( TacticalActor& customer )
{
	if ( !gfTableOpen || !HandFull( ) || gMoveingItem.ItemObject.usItem != MONEY ) return false;
	const Turn turn( customer );
	AddTransactionToPlayersBook( MERC_DEPOSITED_MONEY_TO_PLAYER_ACCOUNT, customer.identity( ).profile( ), GetWorldTotalMin( ),
		gMoveingItem.ItemObject[ 0 ]->data.money.uiMoneyAmount );
	SetSkiCursor( CURSOR_NORMAL );
	gfHandFromDealer = false;
	Changed( );
	return true;
}

bool TakeShopMoney( TacticalActor& customer, UINT8 ubPocket, UINT32 uiAmount )
{
	const bool account = ubPocket == NoItemBoxSlot;
	if ( !gfTableOpen || gfUserHasRequestedToLeave || uiAmount == 0 || ( !account && ubPocket >= customer.inventory( ).size( ) ) ) return false;
	const Turn turn( customer );
	const UINT32 held = !HandFull( ) ? 0 : gMoveingItem.ItemObject.usItem == MONEY ? gMoveingItem.ItemObject[ 0 ]->data.money.uiMoneyAmount : 0;
	if ( gfSMDisableForItems || ( HandFull( ) && !held ) || uiAmount > MAX_MONEY_PER_SLOT || held > MAX_MONEY_PER_SLOT - uiAmount ) return false;
	const UINT8 profile = customer.identity( ).profile( );
	if ( account )
	{
		if ( LaptopSaveInfo.iCurrentBalance < (INT32)uiAmount ) return false;
	}
	else
	{
		OBJECTTYPE& purse = customer.inventory( )[ ubPocket ];
		// All of it is no splitting: that one is taken out of its pocket.
		if ( !purse.exists( ) || purse.usItem != MONEY || ShouldSoldierDisplayHatchOnItem( profile, ubPocket ) ||
			purse[ 0 ]->data.money.uiMoneyAmount <= uiAmount ) return false;
	}
	OBJECTTYPE taken;
	if ( !CreateMoney( held + uiAmount, &taken ) ) return false;
	DropQuestion( );
	if ( account ) AddTransactionToPlayersBook( TRANSFER_FUNDS_TO_MERC, profile, GetWorldTotalMin( ), -(INT32)uiAmount );
	else customer.inventory( )[ ubPocket ][ 0 ]->data.money.uiMoneyAmount -= uiAmount;
	gpItemPointer = &taken;
	BeginSkiItemPointer( PLAYERS_INVENTORY, -1, FALSE );
	gfHandFromDealer = false;
	Changed( );
	return true;
}

bool TidyShopPocket( TacticalActor& customer, UINT8 ubPocket )
{
	if ( !gfTableOpen || gfUserHasRequestedToLeave || ubPocket >= customer.inventory( ).size( ) ) return false;
	const Turn turn( customer );
	LoosenHand( );
	OBJECTTYPE& pocket = customer.inventory( )[ ubPocket ];
	OBJECTTYPE& held = gMoveingItem.ItemObject;
	if ( gfSMDisableForItems || !pocket.exists( ) || ShouldSoldierDisplayHatchOnItem( customer.identity( ).profile( ), ubPocket ) ||
		HandleNailsVestFetish( &customer, ubPocket, HandFull( ) ? held.usItem : NOTHING ) ) return false;
	DropQuestion( );
	const OwnersBefore owners( customer );
	if ( !HandFull( ) ) CleanUpStack( &pocket, NULL );
	else if ( held.usItem == pocket.usItem ) CleanUpStack( &pocket, &held );
	else
	{
		const UINT8 count = (std::min)( pocket.ubNumberOfObjects, held.ubNumberOfObjects );
		for ( UINT8 cnt = 0; cnt < count && held.exists( ) && pocket.exists( ); ++cnt )
			pocket.AttachObject( &customer, &held, TRUE, cnt );
	}
	KeepInHand( );
	Changed( );
	return true;
}

DedicatedCoopItemAnswer ChangeShopPocket( TacticalActor& customer, ItemBoxOrder order, bool fHand )
{
	using Answer = DedicatedCoopItemAnswer;
	if ( !gfTableOpen || gfUserHasRequestedToLeave || order.slot >= customer.inventory( ).size( ) ||
		order.act == ItemBoxAct::Arm || order.act == ItemBoxAct::Disarm || order.act == ItemBoxAct::SetOff ) return Answer::NotNow;
	const Turn turn( customer );
	LookIntoPockets( );
	LoosenHand( );
	auto& pockets = customer.inventory( );
	// What is held in a shop is in hand, and what lies on the table is not in the box.
	if ( gfSMDisableForItems || fHand != HandFull( ) || ( !fHand && order.heldSlot != NoItemBoxSlot ) ||
		ShouldSoldierDisplayHatchOnItem( customer.identity( ).profile( ), order.slot ) ) return Answer::NotNow;
	// Stock's detonator takes the whole bomb with it here. Nobody would want that.
	if ( order.act == ItemBoxAct::Detach && pockets[ order.slot ].exists( ) &&
		( Item[ pockets[ order.slot ].usItem ].usItemClass & IC_BOMB ) && order.object < pockets[ order.slot ].ubNumberOfObjects &&
		( pockets[ order.slot ][ order.object ]->data.misc.bDetonatorType == BOMB_TIMED ||
			pockets[ order.slot ][ order.object ]->data.misc.bDetonatorType == BOMB_REMOTE ) ) return Answer::DoesNotFit;

	// The order knows pockets only: for as long as it is carried out the hand is one of them.
	UINT8 hand = NoItemBoxSlot;
	if ( fHand )
	{
		for ( int slot = NUM_INV_SLOTS; slot-- > BODYPOSFINAL && hand == NoItemBoxSlot; )
			if ( slot != order.slot && !pockets[ slot ].exists( ) ) hand = (UINT8)slot;
		if ( hand == NoItemBoxSlot ) return Answer::NoRoom;
		order.heldSlot = hand;
		order.heldObject = AnyItemBoxObject;
		std::swap( pockets[ hand ], gMoveingItem.ItemObject );
	}
	const auto letGo = [ & ] { if ( fHand ) std::swap( pockets[ hand ], gMoveingItem.ItemObject ); };
	// Nothing may take the hand for a cursor: it is empty now.
	gpItemPointer = NULL;
	INT16 cost = 0;
	const Answer answer = PlanItemBoxOrder( customer, order, true, cost );
	if ( answer != Answer::Ready ) { letGo( ); return answer; }

	DropQuestion( );
	std::vector<bool> empty( NUM_INV_SLOTS );
	for ( int slot = 0; slot < NUM_INV_SLOTS; ++slot ) empty[ slot ] = !pockets[ slot ].exists( );
	bool changed = false;
	{
		const OwnersBefore owners( customer );
		// Whatever goes wrong in there, what was in hand comes back into it.
		try { changed = CarryOutItemBoxOrder( customer, order, true ); }
		catch ( const std::exception& error ) { std::fprintf( stderr, "[dedicated] the shop's item box: %s\n", error.what( ) ); }
		letGo( );
		KeepInHand( );
		// What came off hangs on stock's cursor, and lies in a pocket that was free here.
		if ( changed && !HandFull( ) && ( order.act == ItemBoxAct::Detach || order.act == ItemBoxAct::Ammunition ) )
			for ( int slot = 0; slot < NUM_INV_SLOTS; ++slot )
			{
				if ( !empty[ slot ] || !pockets[ slot ].exists( ) || ( order.act == ItemBoxAct::Detach
						? pockets[ slot ].usItem != order.there : !( Item[ pockets[ slot ].usItem ].usItemClass & IC_AMMO ) ) ) continue;
				OBJECTTYPE arrived;
				std::swap( arrived, pockets[ slot ] );
				gpItemPointer = &arrived;
				BeginSkiItemPointer( PLAYERS_INVENTORY, -1, FALSE );
				gfHandFromDealer = false;
				break;
			}
	}
	ApplyEquipmentBonuses( &customer );
	TacticalActorEquipment::refreshFlashlights( customer );
	RefreshSoldierMorale( &customer );
	ValueOffer( );
	Changed( );
	return changed ? Answer::Ready : Answer::NotNow;
}

namespace
{
	// Stock's Transaction button is only there when one of these is so.
	bool SomethingToDeal( )
	{
		for ( int cnt = 0; cnt < gDealersOfferActiveRegions; ++cnt )
			if ( ArmsDealerOfferArea[ cnt ].fActive ) return true;
		if ( Repairs( ) )
		{
			// Money alone is a gift; anything else has to be in the dealer's offer.
			bool money = false;
			for ( int cnt = 0; cnt < gPlayersOfferActiveRegions; ++cnt )
				if ( PlayersOfferArea[ cnt ].fActive )
				{
					if ( !IsMoney( PlayersOfferArea[ cnt ] ) ) return false;
					money = true;
				}
			return money;
		}
		for ( int cnt = 0; cnt < gPlayersOfferActiveRegions; ++cnt )
			if ( PlayersOfferArea[ cnt ].fActive && ( PlayersOfferArea[ cnt ].uiFlags & ARMS_INV_PLAYERS_ITEM_HAS_VALUE ) ) return true;
		return false;
	}

	void AfterDeal( )
	{
		// The deal lays the goods out itself.
		guiListLaidOut = DealersList( );
		Changed( );
	}
}

bool DealAtShopTable( TacticalActor& customer )
{
	if ( !gfTableOpen || HandFull( ) || gfUserHasRequestedToLeave ) return false;
	const Turn turn( customer );
	if ( gfSMDisableForItems ) return false;
	LookAtGoods( );
	LookIntoPockets( );
	ValueOffer( );
	if ( !SomethingToDeal( ) ) return false;
	DropQuestion( );
	const OwnersBefore owners( customer );
	ShutUpShopKeeper( );
	giShopKeepDialogueEventinProgress = -1;
	PerformTransaction( 0 );
	AfterDeal( );
	return true;
}

bool AnswerShopTable( TacticalActor& customer, ShopTableQuestion question, bool fYes, UINT32 uiAsked )
{
	if ( !gfTableOpen || !gfPerformTransactionInProgress ) return false;
	const Turn turn( customer );
	if ( question == ShopTableQuestion::TooPoor )
	{
		ConfirmDontHaveEnoughForTheDealerMessageBoxCallBack( MSG_BOX_RETURN_OK );
		return true;
	}
	const bool intel = question == ShopTableQuestion::TopUpIntel || question == ShopTableQuestion::PayIntel;
	const auto answer = intel ? &ConfirmToDeductIntelFromPlayersAccountMessageBoxCallBack
		: &ConfirmToDeductMoneyFromPlayersAccountMessageBoxCallBack;
	if ( !fYes || gfSMDisableForItems || gfUserHasRequestedToLeave || intel != WantsIntel( ) )
	{
		answer( MSG_BOX_RETURN_NO );
		return true;
	}
	LookAtGoods( );
	LookIntoPockets( );
	ValueOffer( );
	// Yes was said to this sum: a dealer who thinks better or worse of the merc by now asks again.
	const INT64 missing = (INT64)CalculateTotalArmsDealerCost( ) - CalculateTotalPlayersValue( );
	if ( missing != (INT64)uiAsked )
	{
		answer( MSG_BOX_RETURN_NO );
		Changed( );
		return false;
	}
	// While the box was open the other player may have spent the money.
	const INT64 money = intel ? (INT64)GetIntel( ) : LaptopSaveInfo.iCurrentBalance;
	if ( missing > money )
	{
		ShopTableHostAsks( ShopTableQuestion::TooPoor, (UINT32)( missing - money ) );
		return true;
	}
	const OwnersBefore owners( customer );
	answer( MSG_BOX_RETURN_YES );
	AfterDeal( );
	return true;
}

void QuietShopTable( )
{
	if ( gfTableOpen ) ShutUpShopKeeper( );
}

void LeaveShopTable( TacticalActor& customer )
{
	if ( !gfTableOpen ) return;
	const Turn turn( customer );
	DropQuestion( );
	if ( HandFull( ) )
	{
		GiveBack( gMoveingItem, true, &customer, customer.position( ).gridNo( ), customer.position( ).level( ) );
		gfHandFromDealer = false;
	}
	ExitSKIRequested( );
	Changed( );
}

void LookAtShopTable( TacticalActor& customer )
{
	if ( !gfTableOpen ) return;
	const Turn turn( customer );
	LookAtGoods( );
	LookIntoPockets( );
	LoosenHand( );
	ValueOffer( );
}

bool ServeShopTable( TacticalActor& customer )
{
	if ( !gfTableOpen ) return false;
	if ( gfSKIScreenExit ) return false;
	LookAtShopTable( customer );
	const Turn turn( customer );
	HandleCheckIfEnoughOnTheTable( );
	HandleShopKeeperDialog( 0 );
	gfIsTheShopKeeperTalking = giShopKeeperFaceIndex > -1 && gFacesData[ giShopKeeperFaceIndex ].fTalking;
	return true;
}

bool TakeShopTableNoRoom( )
{
	const bool noRoom = gfDisplayNoRoomMsg != FALSE;
	gfDisplayNoRoomMsg = FALSE;
	return gfTableOpen && noRoom;
}

bool ShopTableHoldsThings( )
{
	const auto alone = []( const INVENTORY_IN_SLOT& slot ) { return slot.fActive && slot.ItemObject.exists( ) && slot.bSlotIdInOtherLocation < 0; };
	if ( !gfTableOpen ) return false;
	if ( HandFull( ) ) return true;
	for ( int cnt = 0; cnt < SLOTS_IN_AN_OFFER; ++cnt )
		if ( alone( PlayersOfferArea[ cnt ] ) || ( Repairs( ) && alone( ArmsDealerOfferArea[ cnt ] ) ) ) return true;
	return false;
}

void CloseShopTable( TacticalActor* customer, INT32 sFallbackGridNo, INT8 bFallbackLevel )
{
	if ( !gfTableOpen ) return;
	if ( customer && !TileIsOutOfBounds( customer->position( ).gridNo( ) ) && customer->roster( ).inSector( ) )
	{
		sFallbackGridNo = customer->position( ).gridNo( );
		bFallbackLevel = customer->position( ).level( );
	}
	// First what is in hand: its pocket is free now.
	LoosenHand( );
	if ( HandFull( ) ) gMoveingItem.fActive = TRUE;
	GiveBack( gMoveingItem, true, customer, sFallbackGridNo, bFallbackLevel );
	for ( int cnt = 0; cnt < SLOTS_IN_AN_OFFER; ++cnt )
	{
		GiveBack( PlayersOfferArea[ cnt ], false, customer, sFallbackGridNo, bFallbackLevel );
		// Only what is to be repaired is the players'; the rest never left the dealer.
		if ( Repairs( ) ) GiveBack( ArmsDealerOfferArea[ cnt ], false, customer, sFallbackGridNo, bFallbackLevel );
	}
	if ( giShopKeeperFaceIndex > -1 )
	{
		ShutUpShopKeeper( );
		DeleteFace( giShopKeeperFaceIndex );
		giShopKeeperFaceIndex = -1;
	}
	// A line or a goodbye still waiting would speak in the next shop.
	DropDialogueForUI( DIALOGUE_SHOPKEEPER_UI );
	ForgetTable( );
	gusIDOfCivTrader = NOBODY;
	gfTableOpen = false;
	Changed( );
}

const std::vector<INVENTORY_IN_SLOT>& ShopTableGoods( ) { return gpTempDealersInventory; }
const INVENTORY_IN_SLOT* ShopTableDealersOffer( int& iBoxes ) { iBoxes = gDealersOfferActiveRegions; return ArmsDealerOfferArea; }
const INVENTORY_IN_SLOT* ShopTablePlayersOffer( int& iBoxes ) { iBoxes = gPlayersOfferActiveRegions; return PlayersOfferArea; }
const INVENTORY_IN_SLOT* ShopTableHand( ) { return HandFull( ) ? &gMoveingItem : NULL; }

void PriceShopTable( TacticalActor& customer, std::vector<UINT32>& goods, std::vector<UINT32>& dealersOffer )
{
	goods.assign( gpTempDealersInventory.size( ), 0 );
	dealersOffer.assign( gDealersOfferActiveRegions, 0 );
	if ( !gfTableOpen ) return;
	const Turn turn( customer );
	const FLOAT modifier = armsDealerInfo[ gbSelectedArmsDealerID ].dSellModifier;
	if ( !Repairs( ) )
		for ( std::size_t slot = 0; slot < goods.size( ); ++slot )
		{
			INVENTORY_IN_SLOT& item = gpTempDealersInventory[ slot ];
			if ( item.ItemObject.exists( ) )
				goods[ slot ] = CalcShopKeeperItemPrice( TRUE, TRUE, item.sItemIndex, modifier, &item.ItemObject );
		}
	for ( std::size_t slot = 0; slot < dealersOffer.size( ); ++slot )
	{
		INVENTORY_IN_SLOT& item = ArmsDealerOfferArea[ slot ];
		if ( !item.fActive || !item.ItemObject.exists( ) ) continue;
		dealersOffer[ slot ] = Repairs( ) ? CalculateObjectItemRepairCost( gbSelectedArmsDealerID, &item.ItemObject )
			: CalcShopKeeperItemPrice( TRUE, FALSE, item.sItemIndex, modifier, &item.ItemObject );
	}
}
