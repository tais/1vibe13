	#include "laptop.h"
	#include "florist.h"
	#include "florist Order Form.h"
	#include "Utilities.h"
	#include "WordWrap.h"
	#include "Cursors.h"
	#include "florist Gallery.h"
	#include "stdio.h"
	#include "Encrypted File.h"
	#include "florist Cards.h"
	#include "Text Input.h"
	#include "finances.h"
	#include "Game Clock.h"
	#include "english.h"
	#include "Text.h"
	#include "LaptopSave.h"
	#include "random.h"
	#include "PostalService.h"
	#include "CampaignLaptopCommunicationsPolicy.h"
	#include "FloristSiteModel.h"
	#include "GameContext.h"
	#include "LaptopPageResourceOwner.h"

#include "Meanwhile.h"
#include "LaptopGate.h"

#include <iterator>
#include <utility>
#include <vector>


#define		FLOWER_ORDER_TINY_FONT					FONT10ARIAL
#define		FLOWER_ORDER_SMALL_FONT				FONT12ARIAL
#define		FLOWER_ORDER_BIG_FONT					FONT12ARIAL
#define		FLOWER_ORDER_SMALL_COLOR				FONT_MCOLOR_WHITE
#define		FLOWER_ORDER_LINK_COLOR				FONT_MCOLOR_LTYELLOW
#define		FLOWER_ORDER_DROP_DOWN_FONT		FONT12ARIAL
#define		FLOWER_ORDER_DROP_DOWN_COLOR		FONT_MCOLOR_WHITE

#define		FLOWER_ORDER_STATIC_TEXT_COLOR		76

#define		FLOWER_ORDER_FLOWER_BOX_X					LAPTOP_SCREEN_UL_X + 7
#define		FLOWER_ORDER_FLOWER_BOX_Y					LAPTOP_SCREEN_WEB_UL_Y + 63
#define		FLOWER_ORDER_FLOWER_BOX_WIDTH		75
#define		FLOWER_ORDER_FLOWER_BOX_HEIGHT		100


#define		FLOWER_ORDER_SENTIMENT_BOX_X			LAPTOP_SCREEN_UL_X + 14
#define		FLOWER_ORDER_SENTIMENT_BOX_Y			LAPTOP_SCREEN_WEB_UL_Y + 226
#define		FLOWER_ORDER_NAME_BOX_X						LAPTOP_SCREEN_UL_X + 60
#define		FLOWER_ORDER_NAME_BOX_Y						LAPTOP_SCREEN_WEB_UL_Y + 314 - FLOWER_ORDER_SMALLER_PS_OFFSET_Y

#define		FLOWER_ORDER_SMALLER_PS_OFFSET_Y		27


#define		FLOWER_ORDER_DELIVERY_LOCATION_X	LAPTOP_SCREEN_UL_X + 205
#define		FLOWER_ORDER_DELIVERY_LOCATION_Y	LAPTOP_SCREEN_WEB_UL_Y + 143
#define		FLOWER_ORDER_DELIVERY_LOCATION_WIDTH	252
#define		FLOWER_ORDER_DELIVERY_LOCATION_HEIGHT	20

#define		FLOWER_ORDER_BACK_BUTTON_X				LAPTOP_SCREEN_UL_X + 8
#define		FLOWER_ORDER_BACK_BUTTON_Y				LAPTOP_SCREEN_WEB_UL_Y + 12

#define		FLOWER_ORDER_SEND_BUTTON_X				LAPTOP_SCREEN_UL_X + 124
#define		FLOWER_ORDER_SEND_BUTTON_Y				LAPTOP_SCREEN_WEB_UL_Y + 364

#define		FLOWER_ORDER_CLEAR_BUTTON_X				LAPTOP_SCREEN_UL_X + 215
#define		FLOWER_ORDER_CLEAR_BUTTON_Y				FLOWER_ORDER_SEND_BUTTON_Y

#define		FLOWER_ORDER_GALLERY_BUTTON_X			LAPTOP_SCREEN_UL_X + 305
#define		FLOWER_ORDER_GALLERY_BUTTON_Y			FLOWER_ORDER_SEND_BUTTON_Y

#define		FLOWER_ORDER_FLOWER_NAME_X				LAPTOP_SCREEN_UL_X + 94
#define		FLOWER_ORDER_FLOWER_NAME_Y				LAPTOP_SCREEN_WEB_UL_Y + 68

#define		FLOWER_ORDER_BOUQUET_NAME_X				FLOWER_ORDER_FLOWER_NAME_X
#define		FLOWER_ORDER_BOUQUET_NAME_Y				FLOWER_ORDER_ORDER_NUM_NAME_Y + 15//FLOWER_ORDER_FLOWER_NAME_Y + 15

#define		FLOWER_ORDER_ORDER_NUM_NAME_X			FLOWER_ORDER_BOUQUET_NAME_X
#define		FLOWER_ORDER_ORDER_NUM_NAME_Y			FLOWER_ORDER_FLOWER_NAME_Y + 15//FLOWER_ORDER_BOUQUET_NAME_Y + 15

#define		FLOWER_ORDER_DATE_Y								LAPTOP_SCREEN_WEB_UL_Y + 126

#define		FLOWER_ORDER_LOCATION_Y						FLOWER_ORDER_DELIVERY_LOCATION_Y + 4

#define		FLOWER_ORDER_ADDITIONAL_SERVICES_X	FLOWER_ORDER_FLOWER_BOX_X
#define		FLOWER_ORDER_ADDITIONAL_SERVICES_Y	LAPTOP_SCREEN_WEB_UL_Y + 167

#define		FLOWER_ORDER_PERSONAL_SENT_TEXT_X		FLOWER_ORDER_ADDITIONAL_SERVICES_X
#define		FLOWER_ORDER_PERSONAL_SENT_TEXT_Y		LAPTOP_SCREEN_WEB_UL_Y + 212

#define		FLOWER_ORDER_PERSONAL_SENT_BOX_X		FLOWER_ORDER_SENTIMENT_BOX_X + 5
#define		FLOWER_ORDER_PERSONAL_SENT_BOX_Y		FLOWER_ORDER_SENTIMENT_BOX_Y + 5
#define		FLOWER_ORDER_PERSONAL_SENT_TEXT_WIDTH		457
#define		FLOWER_ORDER_PERSONAL_SENT_TEXT_HEIGHT		17//44

#define		FLOWER_ORDER_BILLING_INFO_X					FLOWER_ORDER_ADDITIONAL_SERVICES_X
#define		FLOWER_ORDER_BILLING_INFO_Y					LAPTOP_SCREEN_WEB_UL_Y + 296 - FLOWER_ORDER_SMALLER_PS_OFFSET_Y

#define		FLOWER_ORDER_NAME_TEXT_X						FLOWER_ORDER_ADDITIONAL_SERVICES_X
#define		FLOWER_ORDER_NAME_TEXT_Y						FLOWER_ORDER_NAME_BOX_Y+4
#define		FLOWER_ORDER_NAME_TEXT_WIDTH				50

#define		FLOWER_ORDER_NAME_TEXT_BOX_X							FLOWER_ORDER_NAME_BOX_X + 3
#define		FLOWER_ORDER_NAME_TEXT_BOX_Y							FLOWER_ORDER_NAME_BOX_Y + 3
#define		FLOWER_ORDER_NAME_TEXT_BOX_WIDTH					257
#define		FLOWER_ORDER_NAME_TEXT_BOX_HEIGHT				15

#define		FLOWER_ORDER_CHECK_WIDTH						20
#define		FLOWER_ORDER_CHECK_HEIGHT						17

#define		FLOWER_ORDER_CHECK_BOX_0_X					LAPTOP_SCREEN_UL_X + 186
#define		FLOWER_ORDER_CHECK_BOX_0_Y					FLOWER_ORDER_DATE_Y	- 3

#define		FLOWER_ORDER_CHECK_BOX_1_X					LAPTOP_SCREEN_UL_X + 270
#define		FLOWER_ORDER_CHECK_BOX_1_Y					FLOWER_ORDER_CHECK_BOX_0_Y

#define		FLOWER_ORDER_CHECK_BOX_2_X					LAPTOP_SCREEN_UL_X + 123
#define		FLOWER_ORDER_CHECK_BOX_2_Y					FLOWER_ORDER_ADDITIONAL_SERVICES_Y

#define		FLOWER_ORDER_CHECK_BOX_3_X					LAPTOP_SCREEN_UL_X + 269
#define		FLOWER_ORDER_CHECK_BOX_3_Y					FLOWER_ORDER_CHECK_BOX_2_Y

#define		FLOWER_ORDER_CHECK_BOX_4_X					FLOWER_ORDER_CHECK_BOX_2_X
#define		FLOWER_ORDER_CHECK_BOX_4_Y					FLOWER_ORDER_CHECK_BOX_2_Y + 25

#define		FLOWER_ORDER_CHECK_BOX_5_X					FLOWER_ORDER_CHECK_BOX_3_X
#define		FLOWER_ORDER_CHECK_BOX_5_Y					FLOWER_ORDER_CHECK_BOX_4_Y

#define		FLOWER_ORDER_LINK_TO_CARD_GALLERY_X	LAPTOP_SCREEN_UL_X + 190
#define		FLOWER_ORDER_LINK_TO_CARD_GALLERY_Y	LAPTOP_SCREEN_WEB_UL_Y + 284 - FLOWER_ORDER_SMALLER_PS_OFFSET_Y

#define		FLOWER_ORDER_DROP_DOWN_LOCATION_X							FLOWER_ORDER_DELIVERY_LOCATION_X
#define		FLOWER_ORDER_DROP_DOWN_LOCATION_Y							FLOWER_ORDER_DELIVERY_LOCATION_Y + 19
#define		FLOWER_ORDER_DROP_DOWN_LOCATION_WIDTH					230

#define		FLOWER_ORDER_DROP_DOWN_CITY_START_X						FLOWER_ORDER_DROP_DOWN_LOCATION_X + 5
#define		FLOWER_ORDER_DROP_DOWN_CITY_START_Y						FLOWER_ORDER_DROP_DOWN_LOCATION_Y + 3

#define		FLOWER_ORDER_PERSONEL_SENTIMENT_NUM_CHARS			75
#define		FLOWER_ORDER_NAME_FIELD_NUM_CHARS							35

UINT32		guiDeliveryLocation;
UINT32		guiFlowerFrame;
UINT32		guiCurrentlySelectedFlowerImage;
UINT32		guiNameBox;
UINT32		guiPersonalSentiments;
UINT32		guiFlowerOrderCheckBoxButtonImage;
extern UINT32		guiDropDownBorder; // symbol already defined in BobbyRMailOrder.cpp (jonathanl)


BOOLEAN		gfFLoristCheckBox0Down = FALSE;			// next day delviery
BOOLEAN		gfFLoristCheckBox1Down = TRUE;			// when it gets there delivery
BOOLEAN		gfFLoristCheckBox2Down = FALSE;
BOOLEAN		gfFLoristCheckBox3Down = FALSE;
BOOLEAN		gfFLoristCheckBox4Down = FALSE;
BOOLEAN		gfFLoristCheckBox5Down = FALSE;

UINT32		guiFlowerPrice;

//drop down menu
enum
{
	FLOWER_ORDER_DROP_DOWN_NO_ACTION,
	FLOWER_ORDER_DROP_DOWN_CREATE,
	FLOWER_ORDER_DROP_DOWN_DESTROY,
	FLOWER_ORDER_DROP_DOWN_DISPLAY,
};
//the current mode of the drop down display
UINT8	gubFlowerDestDropDownMode;
std::size_t gCurrentlySelectedFlowerLocation;


CHAR16		gsSentimentTextField[ FLOWER_ORDER_PERSONEL_SENTIMENT_NUM_CHARS ] = {0} ;
CHAR16		gsNameTextField[ FLOWER_ORDER_NAME_FIELD_NUM_CHARS ] = {0};


//buttons
INT32		guiFlowerOrderButtonImage;

UINT8		gubFlowerOrder_AdditioanalServicePrices[] = {10, 20, 10, 10};

void		BtnFlowerOrderBackButtonCallback(GUI_BUTTON *btn,INT32 reason);
UINT32	guiFlowerOrderBackButton;

void		BtnFlowerOrderSendButtonCallback(GUI_BUTTON *btn,INT32 reason);
UINT32	guiFlowerOrderSendButton;

void		BtnFlowerOrderClearButtonCallback(GUI_BUTTON *btn,INT32 reason);
UINT32	guiFlowerOrderClearButton;

void		BtnFlowerOrderGalleryButtonCallback(GUI_BUTTON *btn,INT32 reason);
UINT32	guiFlowerOrderGalleryButton;


//Clicking on OrderCheckBox
MOUSE_REGION	gSelectedFloristCheckBoxRegion[ 6 ];
void SelectFlorsitCheckBoxRegionCallBack(MOUSE_REGION * pRegion, INT32 iReason );

//link to the card gallery
MOUSE_REGION	gSelectedFloristCardGalleryLinkRegion;
void SelectFloristCardGalleryLinkRegionCallBack(MOUSE_REGION * pRegion, INT32 iReason );

//link to the flower gallery by clicking on the flower
MOUSE_REGION	gSelectedFloristGalleryLinkRegion;
void SelectFloristGalleryLinkRegionCallBack(MOUSE_REGION * pRegion, INT32 iReason );


//the drop down for the city
MOUSE_REGION	gSelectedFloristDropDownRegion;
void SelectFloristDropDownRegionCallBack(MOUSE_REGION * pRegion, INT32 iReason );

//to disable the drop down window
MOUSE_REGION	gSelectedFloristDisableDropDownRegion;
void SelectFloristDisableDropDownRegionCallBack(MOUSE_REGION * pRegion, INT32 iReason );


// Mouse regions for the current XML-sized destination list.
std::vector<MOUSE_REGION> gSelectedFlowerDropDownRegion;
void SelectFlowerDropDownRegionCallBack(MOUSE_REGION * pRegion, INT32 iReason );
void SelectFlowerDropDownMovementCallBack(MOUSE_REGION * pRegion, INT32 iReason );

//Dealtar's Airport Externalization.
extern std::vector<PDestinationStruct> gDestinationTable;
extern CPostalService gPostalService;

namespace
{
	LaptopPageResourceOwner gFloristOrderResources;
	LaptopPageResourceOwner gFloristDropDownResources;
	bool gFlowerOrderTextInputActive = false;
}

void DisplayFloristCheckBox();
void DisplayFlowerDynamicItems();
BOOLEAN CreateDestroyFlowerOrderDestDropDown( UINT8 ubDropDownMode );
void FlowerOrderDrawSelectedCity(std::size_t number);
void FlowerOrderDisplayShippingLocationCity();
void InitFlowerOrderTextInputBoxes();
void DestroyFlowerOrderTextInputBoxes();
void CaptureFlowerOrderTextInputBoxes();
void RefreshFloristDestinations();
void HandleFloristOrderKeyBoardInput();
void FlowerOrderUserTextFieldCallBack( UINT8 ubID, BOOLEAN fEntering);




void GameInitFloristOrderForm()
{

}

BOOLEAN EnterFloristOrderForm()
{
	VOBJECT_DESC	VObjectDesc;
	UINT8	i;
	char sTemp[40];
	UINT16 usPosX, usWidth, usHeight;
	LaptopPageResourceOwner staged;

	gFloristDropDownResources.clear();
	gFloristOrderResources.clear();
	DestroyFlowerOrderTextInputBoxes();
	RefreshFloristDestinations();
	guiCurrentlySelectedFlower = static_cast<UINT32>(ClampFloristIndex(
		guiCurrentlySelectedFlower, kFloristGalleryFlowerCount));
	gCurrentlySelectedFlowerLocation = ClampFloristIndex(
		gCurrentlySelectedFlowerLocation, gDestinationTable.size());
	if (!AddFloristDefaults(staged)) return FALSE;


	// load the DeliveryLocation graphic and add it
	VObjectDesc.fCreateFlags=VOBJECT_CREATE_FROMFILE;
	FilenameForBPP("LAPTOP\\DeliveryLocation.sti", VObjectDesc.ImageFile);
	if (!staged.addVideoObject(&VObjectDesc, guiDeliveryLocation)) return FALSE;

	// load the Flower frame graphic and add it
	VObjectDesc.fCreateFlags=VOBJECT_CREATE_FROMFILE;
	FilenameForBPP("LAPTOP\\FlowerFrame.sti", VObjectDesc.ImageFile);
	if (!staged.addVideoObject(&VObjectDesc, guiFlowerFrame)) return FALSE;

	// load the Personel sentiments graphic and add it
	VObjectDesc.fCreateFlags=VOBJECT_CREATE_FROMFILE;
	FilenameForBPP("LAPTOP\\PersonalSentiments.sti", VObjectDesc.ImageFile);
	if (!staged.addVideoObject(&VObjectDesc,
		guiPersonalSentiments)) return FALSE;

	// load the Name Box graphic and add it
	VObjectDesc.fCreateFlags=VOBJECT_CREATE_FROMFILE;
	FilenameForBPP("LAPTOP\\NameBox.sti", VObjectDesc.ImageFile);
	if (!staged.addVideoObject(&VObjectDesc, guiNameBox)) return FALSE;

	// load the Check Box graphic and add it
	VObjectDesc.fCreateFlags=VOBJECT_CREATE_FROMFILE;
	FilenameForBPP("LAPTOP\\OrderCheckBox.sti", VObjectDesc.ImageFile);
	if (!staged.addVideoObject(&VObjectDesc,
		guiFlowerOrderCheckBoxButtonImage)) return FALSE;

	// load the currently selected flower bouquet
	snprintf(sTemp, sizeof(sTemp), "LAPTOP\\Flower_%u.sti",
		guiCurrentlySelectedFlower);
	VObjectDesc.fCreateFlags=VOBJECT_CREATE_FROMFILE;
	FilenameForBPP( sTemp, VObjectDesc.ImageFile);
	if (!staged.addVideoObject(&VObjectDesc,
		guiCurrentlySelectedFlowerImage)) return FALSE;


	// border
	VObjectDesc.fCreateFlags = VOBJECT_CREATE_FROMFILE;
	FilenameForBPP( "INTERFACE\\TactPopUp.sti", VObjectDesc.ImageFile );
	if (!staged.addVideoObject(&VObjectDesc, guiDropDownBorder)) return FALSE;


	if (!staged.addButtonImage(LoadButtonImageOwned(
		"LAPTOP\\FloristButtons.sti", -1, 0, -1, 1, -1),
		guiFlowerOrderButtonImage)) return FALSE;

	if (!staged.addButton(CreateIconAndTextButton( guiFlowerOrderButtonImage, sOrderFormText[FLORIST_ORDER_BACK], FLORIST_BUTTON_TEXT_FONT,
													FLORIST_BUTTON_TEXT_UP_COLOR, FLORIST_BUTTON_TEXT_SHADOW_COLOR,
													FLORIST_BUTTON_TEXT_DOWN_COLOR, FLORIST_BUTTON_TEXT_SHADOW_COLOR,
													TEXT_CJUSTIFIED,
													FLOWER_ORDER_BACK_BUTTON_X, FLOWER_ORDER_BACK_BUTTON_Y, BUTTON_TOGGLE, MSYS_PRIORITY_HIGH,
													DEFAULT_MOVE_CALLBACK, BtnFlowerOrderBackButtonCallback),
		guiFlowerOrderBackButton)) return FALSE;
	SetButtonCursor(guiFlowerOrderBackButton, CURSOR_WWW );

	if (!staged.addButton(CreateIconAndTextButton( guiFlowerOrderButtonImage, sOrderFormText[FLORIST_ORDER_SEND], FLORIST_BUTTON_TEXT_FONT,
													FLORIST_BUTTON_TEXT_UP_COLOR, FLORIST_BUTTON_TEXT_SHADOW_COLOR,
													FLORIST_BUTTON_TEXT_DOWN_COLOR, FLORIST_BUTTON_TEXT_SHADOW_COLOR,
													TEXT_CJUSTIFIED,
													FLOWER_ORDER_SEND_BUTTON_X, FLOWER_ORDER_SEND_BUTTON_Y, BUTTON_TOGGLE, MSYS_PRIORITY_HIGH,
													DEFAULT_MOVE_CALLBACK, BtnFlowerOrderSendButtonCallback),
		guiFlowerOrderSendButton)) return FALSE;
	SetButtonCursor(guiFlowerOrderSendButton, CURSOR_WWW );

	if (!staged.addButton(CreateIconAndTextButton( guiFlowerOrderButtonImage, sOrderFormText[FLORIST_ORDER_CLEAR], FLORIST_BUTTON_TEXT_FONT,
													FLORIST_BUTTON_TEXT_UP_COLOR, FLORIST_BUTTON_TEXT_SHADOW_COLOR,
													FLORIST_BUTTON_TEXT_DOWN_COLOR, FLORIST_BUTTON_TEXT_SHADOW_COLOR,
													TEXT_CJUSTIFIED,
													FLOWER_ORDER_CLEAR_BUTTON_X, FLOWER_ORDER_CLEAR_BUTTON_Y, BUTTON_TOGGLE, MSYS_PRIORITY_HIGH,
													DEFAULT_MOVE_CALLBACK, BtnFlowerOrderClearButtonCallback),
		guiFlowerOrderClearButton)) return FALSE;
	SetButtonCursor(guiFlowerOrderClearButton, CURSOR_WWW );

	if (!staged.addButton(CreateIconAndTextButton( guiFlowerOrderButtonImage, sOrderFormText[FLORIST_ORDER_GALLERY], FLORIST_BUTTON_TEXT_FONT,
													FLORIST_BUTTON_TEXT_UP_COLOR, FLORIST_BUTTON_TEXT_SHADOW_COLOR,
													FLORIST_BUTTON_TEXT_DOWN_COLOR, FLORIST_BUTTON_TEXT_SHADOW_COLOR,
													TEXT_CJUSTIFIED,
													FLOWER_ORDER_GALLERY_BUTTON_X, FLOWER_ORDER_GALLERY_BUTTON_Y, BUTTON_TOGGLE, MSYS_PRIORITY_HIGH,
													DEFAULT_MOVE_CALLBACK, BtnFlowerOrderGalleryButtonCallback),
		guiFlowerOrderGalleryButton)) return FALSE;
	SetButtonCursor(guiFlowerOrderGalleryButton, CURSOR_WWW );


	//
	//	The check box mouse regions
	//
	i=0;
	MSYS_DefineRegion( &gSelectedFloristCheckBoxRegion[i], FLOWER_ORDER_CHECK_BOX_0_X, FLOWER_ORDER_CHECK_BOX_0_Y, (UINT16)(FLOWER_ORDER_CHECK_BOX_0_X + FLOWER_ORDER_CHECK_WIDTH), (UINT16)(FLOWER_ORDER_CHECK_BOX_0_Y + FLOWER_ORDER_CHECK_HEIGHT), MSYS_PRIORITY_HIGH,
						CURSOR_WWW, MSYS_NO_CALLBACK, SelectFlorsitCheckBoxRegionCallBack );
	if (!staged.addRegion(gSelectedFloristCheckBoxRegion[i])) return FALSE;
	MSYS_SetRegionUserData( &gSelectedFloristCheckBoxRegion[i], 0, i );
	i++;

	MSYS_DefineRegion( &gSelectedFloristCheckBoxRegion[i], FLOWER_ORDER_CHECK_BOX_1_X, FLOWER_ORDER_CHECK_BOX_1_Y, (UINT16)(FLOWER_ORDER_CHECK_BOX_1_X + FLOWER_ORDER_CHECK_WIDTH), (UINT16)(FLOWER_ORDER_CHECK_BOX_1_Y + FLOWER_ORDER_CHECK_HEIGHT), MSYS_PRIORITY_HIGH,
						CURSOR_WWW, MSYS_NO_CALLBACK, SelectFlorsitCheckBoxRegionCallBack );
	if (!staged.addRegion(gSelectedFloristCheckBoxRegion[i])) return FALSE;
	MSYS_SetRegionUserData( &gSelectedFloristCheckBoxRegion[i], 0, i );
	i++;

	MSYS_DefineRegion( &gSelectedFloristCheckBoxRegion[i], FLOWER_ORDER_CHECK_BOX_2_X, FLOWER_ORDER_CHECK_BOX_2_Y, (UINT16)(FLOWER_ORDER_CHECK_BOX_2_X + FLOWER_ORDER_CHECK_WIDTH), (UINT16)(FLOWER_ORDER_CHECK_BOX_2_Y + FLOWER_ORDER_CHECK_HEIGHT), MSYS_PRIORITY_HIGH,
						CURSOR_WWW, MSYS_NO_CALLBACK, SelectFlorsitCheckBoxRegionCallBack );
	if (!staged.addRegion(gSelectedFloristCheckBoxRegion[i])) return FALSE;
	MSYS_SetRegionUserData( &gSelectedFloristCheckBoxRegion[i], 0, i );
	i++;

	MSYS_DefineRegion( &gSelectedFloristCheckBoxRegion[i], FLOWER_ORDER_CHECK_BOX_3_X, FLOWER_ORDER_CHECK_BOX_3_Y, (UINT16)(FLOWER_ORDER_CHECK_BOX_3_X + FLOWER_ORDER_CHECK_WIDTH), (UINT16)(FLOWER_ORDER_CHECK_BOX_3_Y + FLOWER_ORDER_CHECK_HEIGHT), MSYS_PRIORITY_HIGH,
						CURSOR_WWW, MSYS_NO_CALLBACK, SelectFlorsitCheckBoxRegionCallBack );
	if (!staged.addRegion(gSelectedFloristCheckBoxRegion[i])) return FALSE;
	MSYS_SetRegionUserData( &gSelectedFloristCheckBoxRegion[i], 0, i );
	i++;

	MSYS_DefineRegion( &gSelectedFloristCheckBoxRegion[i], FLOWER_ORDER_CHECK_BOX_4_X, FLOWER_ORDER_CHECK_BOX_4_Y, (UINT16)(FLOWER_ORDER_CHECK_BOX_4_X + FLOWER_ORDER_CHECK_WIDTH), (UINT16)(FLOWER_ORDER_CHECK_BOX_4_Y + FLOWER_ORDER_CHECK_HEIGHT), MSYS_PRIORITY_HIGH,
						CURSOR_WWW, MSYS_NO_CALLBACK, SelectFlorsitCheckBoxRegionCallBack );
	if (!staged.addRegion(gSelectedFloristCheckBoxRegion[i])) return FALSE;
	MSYS_SetRegionUserData( &gSelectedFloristCheckBoxRegion[i], 0, i );
	i++;

	MSYS_DefineRegion( &gSelectedFloristCheckBoxRegion[i], FLOWER_ORDER_CHECK_BOX_5_X, FLOWER_ORDER_CHECK_BOX_5_Y, (UINT16)(FLOWER_ORDER_CHECK_BOX_5_X + FLOWER_ORDER_CHECK_WIDTH), (UINT16)(FLOWER_ORDER_CHECK_BOX_5_Y + FLOWER_ORDER_CHECK_HEIGHT), MSYS_PRIORITY_HIGH,
						CURSOR_WWW, MSYS_NO_CALLBACK, SelectFlorsitCheckBoxRegionCallBack );
	if (!staged.addRegion(gSelectedFloristCheckBoxRegion[i])) return FALSE;
	MSYS_SetRegionUserData( &gSelectedFloristCheckBoxRegion[i], 0, i );
	i++;

	usPosX = StringPixLength( sOrderFormText[FLORIST_ORDER_SELECT_FROM_OURS], FLOWER_ORDER_SMALL_FONT) + 2 + FLOWER_ORDER_LINK_TO_CARD_GALLERY_X;
	usWidth = StringPixLength( sOrderFormText[FLORIST_ORDER_STANDARDIZED_CARDS], FLOWER_ORDER_SMALL_FONT);
	usHeight = GetFontHeight(FLOWER_ORDER_SMALL_FONT);
	MSYS_DefineRegion( &gSelectedFloristCardGalleryLinkRegion, usPosX, FLOWER_ORDER_LINK_TO_CARD_GALLERY_Y, (UINT16)(usPosX + usWidth), (UINT16)(FLOWER_ORDER_LINK_TO_CARD_GALLERY_Y + usHeight), MSYS_PRIORITY_HIGH,
						CURSOR_WWW, MSYS_NO_CALLBACK, SelectFloristCardGalleryLinkRegionCallBack );
	if (!staged.addRegion(gSelectedFloristCardGalleryLinkRegion)) return FALSE;


	//flower link
	MSYS_DefineRegion( &gSelectedFloristGalleryLinkRegion, FLOWER_ORDER_FLOWER_BOX_X, FLOWER_ORDER_FLOWER_BOX_Y, (UINT16)(FLOWER_ORDER_FLOWER_BOX_X + FLOWER_ORDER_FLOWER_BOX_WIDTH), (UINT16)(FLOWER_ORDER_FLOWER_BOX_Y + FLOWER_ORDER_FLOWER_BOX_HEIGHT), MSYS_PRIORITY_HIGH,
					CURSOR_WWW, MSYS_NO_CALLBACK, SelectFloristGalleryLinkRegionCallBack );
	if (!staged.addRegion(gSelectedFloristGalleryLinkRegion)) return FALSE;

	//drop down city location
	MSYS_DefineRegion( &gSelectedFloristDropDownRegion, FLOWER_ORDER_DELIVERY_LOCATION_X, FLOWER_ORDER_DELIVERY_LOCATION_Y, (UINT16)(FLOWER_ORDER_DELIVERY_LOCATION_X + FLOWER_ORDER_DELIVERY_LOCATION_WIDTH), (UINT16)(FLOWER_ORDER_DELIVERY_LOCATION_Y + FLOWER_ORDER_DELIVERY_LOCATION_HEIGHT), MSYS_PRIORITY_HIGH,
					CURSOR_WWW, MSYS_NO_CALLBACK, SelectFloristDropDownRegionCallBack);
	if (!staged.addRegion(gSelectedFloristDropDownRegion)) return FALSE;

		//to disable the drop down city location
	MSYS_DefineRegion( &gSelectedFloristDisableDropDownRegion, LAPTOP_SCREEN_UL_X, LAPTOP_SCREEN_WEB_UL_Y, LAPTOP_SCREEN_LR_X, LAPTOP_SCREEN_WEB_LR_Y, MSYS_PRIORITY_HIGH+2,
					CURSOR_LAPTOP_SCREEN, MSYS_NO_CALLBACK, SelectFloristDisableDropDownRegionCallBack);
	if (!staged.addRegion(gSelectedFloristDisableDropDownRegion)) return FALSE;
	MSYS_DisableRegion(&gSelectedFloristDisableDropDownRegion);
	if (gDestinationTable.empty())
	{
		DisableButton(guiFlowerOrderSendButton);
		MSYS_DisableRegion(&gSelectedFloristDropDownRegion);
	}

	gFloristOrderResources = std::move(staged);
	InitFlowerOrderTextInputBoxes();

	if( !gLaptopGate.mirror )
		LaptopSaveInfo.uiFlowerOrderNumber += Random( 5 ) + 1;

	RenderFloristOrderForm();
	return(TRUE);
}

void InitFloristOrderFormVariables()
{
	guiFlowerPrice = 0;
	gubFlowerDestDropDownMode = FLOWER_ORDER_DROP_DOWN_NO_ACTION;
	gCurrentlySelectedFlowerLocation = 0;
}


void ExitFloristOrderForm()
{
	CaptureFlowerOrderTextInputBoxes();
	DestroyFlowerOrderTextInputBoxes();
	gFloristDropDownResources.clear();
	gubFlowerDestDropDownMode = FLOWER_ORDER_DROP_DOWN_NO_ACTION;
	gFloristOrderResources.clear();
	gbCurrentlySelectedCard = -1;
}

void HandleFloristOrderForm()
{
	if( gubFlowerDestDropDownMode != FLOWER_ORDER_DROP_DOWN_NO_ACTION )
	{
		CreateDestroyFlowerOrderDestDropDown( gubFlowerDestDropDownMode );
	}
	HandleFloristOrderKeyBoardInput();

	RenderAllTextFields();
}

void RenderFloristOrderForm()
{
	HVOBJECT hPixHandle;
	UINT16 usPosX;
	CHAR16		sTemp[ 640 ];
	UINT32	uiStartLoc=0;

	DisplayFloristDefaults();

	//The flowe Delivery location
	GetVideoObject(&hPixHandle, guiDeliveryLocation);
	BltVideoObject(FRAME_BUFFER, hPixHandle, 0,FLOWER_ORDER_DELIVERY_LOCATION_X, FLOWER_ORDER_DELIVERY_LOCATION_Y, VO_BLT_SRCTRANSPARENCY,NULL);

	//The flowe Flower Frame
	GetVideoObject(&hPixHandle, guiFlowerFrame);
	BltVideoObject(FRAME_BUFFER, hPixHandle, 0,FLOWER_ORDER_FLOWER_BOX_X, FLOWER_ORDER_FLOWER_BOX_Y, VO_BLT_SRCTRANSPARENCY,NULL);

	//The currenltly selected flwoer
	GetVideoObject(&hPixHandle, guiCurrentlySelectedFlowerImage);
	BltVideoObject(FRAME_BUFFER, hPixHandle, 0,FLOWER_ORDER_FLOWER_BOX_X+5, FLOWER_ORDER_FLOWER_BOX_Y+5, VO_BLT_SRCTRANSPARENCY,NULL);

	//The flowe Name Box
	GetVideoObject(&hPixHandle, guiNameBox);
	BltVideoObject(FRAME_BUFFER, hPixHandle, 0,FLOWER_ORDER_NAME_BOX_X, FLOWER_ORDER_NAME_BOX_Y, VO_BLT_SRCTRANSPARENCY,NULL);


	//The flowe Personel sentiments
	GetVideoObject(&hPixHandle, guiPersonalSentiments);
	BltVideoObject(FRAME_BUFFER, hPixHandle, 0,FLOWER_ORDER_SENTIMENT_BOX_X, FLOWER_ORDER_SENTIMENT_BOX_Y, VO_BLT_SRCTRANSPARENCY,NULL);

	//Bouquet name, price and order number,text
	DrawTextToScreen(sOrderFormText[FLORIST_ORDER_NAME_BOUQUET], FLOWER_ORDER_FLOWER_NAME_X, FLOWER_ORDER_FLOWER_NAME_Y, 0, FLOWER_ORDER_SMALL_FONT, FLOWER_ORDER_STATIC_TEXT_COLOR, FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED );
	DrawTextToScreen(sOrderFormText[FLORIST_ORDER_PRICE], FLOWER_ORDER_BOUQUET_NAME_X, FLOWER_ORDER_BOUQUET_NAME_Y, 0, FLOWER_ORDER_SMALL_FONT, FLOWER_ORDER_STATIC_TEXT_COLOR, FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED );
	DrawTextToScreen(sOrderFormText[FLORIST_ORDER_ORDER_NUMBER], FLOWER_ORDER_ORDER_NUM_NAME_X, FLOWER_ORDER_ORDER_NUM_NAME_Y, 0, FLOWER_ORDER_SMALL_FONT, FLOWER_ORDER_STATIC_TEXT_COLOR, FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED );

	//The flower name
	usPosX = StringPixLength( sOrderFormText[FLORIST_ORDER_NAME_BOUQUET], FLOWER_ORDER_SMALL_FONT) + 5 + FLOWER_ORDER_FLOWER_NAME_X;
	uiStartLoc = FLOR_GALLERY_TEXT_TOTAL_SIZE * guiCurrentlySelectedFlower;
	LoadEncryptedDataFromFile(FLOR_GALLERY_TEXT_FILE, sTemp, uiStartLoc, FLOR_GALLERY_TEXT_TITLE_SIZE);
	DrawTextToScreen( sTemp, usPosX, FLOWER_ORDER_FLOWER_NAME_Y, 0, FLOWER_ORDER_SMALL_FONT, FLOWER_ORDER_SMALL_COLOR, FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED );

	//Delivery Date
	DrawTextToScreen(sOrderFormText[FLORIST_ORDER_DELIVERY_DATE], FLOWER_ORDER_ORDER_NUM_NAME_X, FLOWER_ORDER_DATE_Y, 0, FLOWER_ORDER_BIG_FONT, FLOWER_ORDER_STATIC_TEXT_COLOR, FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED );

	//Next day
	DrawTextToScreen(sOrderFormText[FLORIST_ORDER_NEXT_DAY], FLOWER_ORDER_CHECK_BOX_0_X+FLOWER_ORDER_CHECK_WIDTH+3, FLOWER_ORDER_CHECK_BOX_0_Y+2, 0, FLOWER_ORDER_SMALL_FONT, FLOWER_ORDER_SMALL_COLOR, FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED );

	//When it get there
	DrawTextToScreen(sOrderFormText[FLORIST_ORDER_GETS_THERE], FLOWER_ORDER_CHECK_BOX_1_X+FLOWER_ORDER_CHECK_WIDTH+3, FLOWER_ORDER_CHECK_BOX_1_Y+2, 0, FLOWER_ORDER_SMALL_FONT, FLOWER_ORDER_SMALL_COLOR, FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED );

	//Deliverry locatiuon
	DrawTextToScreen(sOrderFormText[FLORIST_ORDER_DELIVERY_LOCATION], FLOWER_ORDER_ORDER_NUM_NAME_X, FLOWER_ORDER_LOCATION_Y, 0, FLOWER_ORDER_BIG_FONT, FLOWER_ORDER_STATIC_TEXT_COLOR, FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED );

	//Additional services
	DrawTextToScreen(sOrderFormText[FLORIST_ORDER_ADDITIONAL_CHARGES], FLOWER_ORDER_ADDITIONAL_SERVICES_X, FLOWER_ORDER_ADDITIONAL_SERVICES_Y, 0, FLOWER_ORDER_BIG_FONT, FLOWER_ORDER_STATIC_TEXT_COLOR, FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED );

	//crushed bouquet
	DrawTextToScreen(sOrderFormText[FLORIST_ORDER_CRUSHED], FLOWER_ORDER_CHECK_BOX_2_X+FLOWER_ORDER_CHECK_WIDTH+3, FLOWER_ORDER_CHECK_BOX_2_Y+2, 0, FLOWER_ORDER_SMALL_FONT, FLOWER_ORDER_SMALL_COLOR, FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED );

	//black roses
	DrawTextToScreen(sOrderFormText[FLORIST_ORDER_BLACK_ROSES], FLOWER_ORDER_CHECK_BOX_3_X+FLOWER_ORDER_CHECK_WIDTH+3, FLOWER_ORDER_CHECK_BOX_3_Y+2, 0, FLOWER_ORDER_SMALL_FONT, FLOWER_ORDER_SMALL_COLOR, FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED );

	//wilted bouquet
	DrawTextToScreen(sOrderFormText[FLORIST_ORDER_WILTED], FLOWER_ORDER_CHECK_BOX_4_X+FLOWER_ORDER_CHECK_WIDTH+3, FLOWER_ORDER_CHECK_BOX_4_Y+2, 0, FLOWER_ORDER_SMALL_FONT, FLOWER_ORDER_SMALL_COLOR, FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED );

	//fruit cake
	DrawTextToScreen(sOrderFormText[FLORIST_ORDER_FRUIT_CAKE], FLOWER_ORDER_CHECK_BOX_5_X+FLOWER_ORDER_CHECK_WIDTH+3, FLOWER_ORDER_CHECK_BOX_5_Y+2, 0, FLOWER_ORDER_SMALL_FONT, FLOWER_ORDER_SMALL_COLOR, FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED );


	//Personal sentiment
	usPosX = FLOWER_ORDER_PERSONAL_SENT_TEXT_X + StringPixLength( sOrderFormText[FLORIST_ORDER_PERSONAL_SENTIMENTS], FLOWER_ORDER_BIG_FONT) + 5;
	DrawTextToScreen(sOrderFormText[FLORIST_ORDER_PERSONAL_SENTIMENTS], FLOWER_ORDER_PERSONAL_SENT_TEXT_X, FLOWER_ORDER_PERSONAL_SENT_TEXT_Y, 0, FLOWER_ORDER_BIG_FONT, FLOWER_ORDER_STATIC_TEXT_COLOR, FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED );
	DrawTextToScreen(sOrderFormText[FLORIST_ORDER_CARD_LENGTH], usPosX, FLOWER_ORDER_PERSONAL_SENT_TEXT_Y+2, 0, FLOWER_ORDER_TINY_FONT, FLOWER_ORDER_SMALL_COLOR, FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED );

	//Billing information
	DrawTextToScreen(sOrderFormText[FLORIST_ORDER_BILLING_INFO], FLOWER_ORDER_BILLING_INFO_X, FLOWER_ORDER_BILLING_INFO_Y, 0, FLOWER_ORDER_BIG_FONT, FLOWER_ORDER_STATIC_TEXT_COLOR, FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED );

	//Billing Name
	DrawTextToScreen(sOrderFormText[FLORIST_ORDER_NAME], FLOWER_ORDER_NAME_TEXT_X, FLOWER_ORDER_NAME_TEXT_Y, FLOWER_ORDER_NAME_TEXT_WIDTH, FLOWER_ORDER_BIG_FONT, FLOWER_ORDER_STATIC_TEXT_COLOR, FONT_MCOLOR_BLACK, FALSE, RIGHT_JUSTIFIED );

	//the text to link to the card gallery
	DrawTextToScreen(sOrderFormText[FLORIST_ORDER_SELECT_FROM_OURS], FLOWER_ORDER_LINK_TO_CARD_GALLERY_X, FLOWER_ORDER_LINK_TO_CARD_GALLERY_Y, 0, FLOWER_ORDER_BIG_FONT, FLOWER_ORDER_STATIC_TEXT_COLOR, FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED );
	usPosX = StringPixLength( sOrderFormText[FLORIST_ORDER_SELECT_FROM_OURS], FLOWER_ORDER_SMALL_FONT) + 5 + FLOWER_ORDER_LINK_TO_CARD_GALLERY_X;
	DrawTextToScreen(sOrderFormText[FLORIST_ORDER_STANDARDIZED_CARDS], usPosX, FLOWER_ORDER_LINK_TO_CARD_GALLERY_Y, 0, FLOWER_ORDER_BIG_FONT, FLOWER_ORDER_LINK_COLOR, FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED );

	DisplayFloristCheckBox();

	//display all the things that change for the different bouquet collections
	DisplayFlowerDynamicItems();

	//Display the currently selected city
	FlowerOrderDisplayShippingLocationCity();

	MarkButtonsDirty( );
	RenderWWWProgramTitleBar( );
	InvalidateRegion(LAPTOP_SCREEN_UL_X,LAPTOP_SCREEN_WEB_UL_Y,LAPTOP_SCREEN_LR_X,LAPTOP_SCREEN_WEB_LR_Y);
}



void BtnFlowerOrderBackButtonCallback(GUI_BUTTON *btn,INT32 reason)
{
	if(reason & MSYS_CALLBACK_REASON_LBUTTON_DWN )
	{
		btn->uiFlags |= BUTTON_CLICKED_ON;
		InvalidateRegion(btn->Area.RegionTopLeftX, btn->Area.RegionTopLeftY, btn->Area.RegionBottomRightX, btn->Area.RegionBottomRightY);
	}
	if(reason & MSYS_CALLBACK_REASON_LBUTTON_UP )
	{
		if (btn->uiFlags & BUTTON_CLICKED_ON)
		{
			btn->uiFlags &= (~BUTTON_CLICKED_ON );

			guiCurrentLaptopMode = LAPTOP_MODE_FLORIST_FLOWER_GALLERY;

			InvalidateRegion(btn->Area.RegionTopLeftX, btn->Area.RegionTopLeftY, btn->Area.RegionBottomRightX, btn->Area.RegionBottomRightY);
		}
	}
	if(reason & MSYS_CALLBACK_REASON_LOST_MOUSE)
	{
		btn->uiFlags &= (~BUTTON_CLICKED_ON );
		InvalidateRegion(btn->Area.RegionTopLeftX, btn->Area.RegionTopLeftY, btn->Area.RegionBottomRightX, btn->Area.RegionBottomRightY);
	}
}

// What the form says now.
static LaptopFlowers FlowersOnForm()
{
	LaptopFlowers flowers;
	flowers.bouquet = static_cast<UINT8>( guiCurrentlySelectedFlower );
	flowers.extras = static_cast<UINT8>( ( gfFLoristCheckBox2Down ? 1 : 0 ) | ( gfFLoristCheckBox3Down ? 2 : 0 ) |
		( gfFLoristCheckBox4Down ? 4 : 0 ) | ( gfFLoristCheckBox5Down ? 8 : 0 ) );
	flowers.nextDay = gfFLoristCheckBox0Down != FALSE;
	flowers.destination = static_cast<UINT16>( gCurrentlySelectedFlowerLocation );
	flowers.price = static_cast<INT32>( guiFlowerPrice );
	return flowers;
}

INT32 FlowersPrice( const LaptopFlowers& flowers )
{
	const auto& destinations = gPostalService.LookupDestinationList();
	if ( flowers.bouquet >= kFloristGalleryFlowerCount || flowers.destination >= destinations.size() )
		return -1;

	INT32 price = 0;
	for ( std::size_t extra = 0; extra < std::size( gubFlowerOrder_AdditioanalServicePrices ); ++extra )
	{
		// crushed bouquet, black roses, wilted bouquet, fruit cake
		if ( flowers.extras & ( 1 << extra ) )
			price += gubFlowerOrder_AdditioanalServicePrices[extra];
	}

	CHAR16	sTemp[ 640 ];
	UINT16	usPrice = 0;
	LoadEncryptedDataFromFile(FLOR_GALLERY_TEXT_FILE, sTemp, FLOR_GALLERY_TEXT_TOTAL_SIZE * flowers.bouquet + FLOR_GALLERY_TEXT_TITLE_SIZE,
		FLOR_GALLERY_TEXT_PRICE_SIZE);
	if (swscanf(sTemp, L"%hu", &usPrice) != 1) usPrice = 0;

	// the next day, or when it gets there
	return price + usPrice + gPostalService.GetDestinationFee( flowers.nextDay ? 0 : 1,
		std::next( destinations.begin(), flowers.destination )->usID ) / 2;
}

void SendFlowers( const LaptopFlowers& flowers, INT32 price )
{
	//add an entry in the finacial page for the medical deposit
	AddTransactionToPlayersBook(	PURCHASED_FLOWERS, 0, GetWorldTotalMin(), -price );

	if ( flowers.destination == 7 )
	{
		const CampaignLaptopCommunicationsPolicy policy(
			GetGameContext().capabilities());
		if (policy.flowerDeliveryMeanwhileAvailable())
		{
			// sent to Meduna
			HandleFlowersMeanwhileScene(
				flowers.nextDay ? 0 : 1);
		}
	}

	//increment the order number
	LaptopSaveInfo.uiFlowerOrderNumber += ( 1 + Random( 2 ) );
}

static void FlowersAnswered( LaptopAnswer answer, INT32 )
{
	if( answer != LaptopAnswer::Done )
		gLaptopGate.orders->explain( answer );
	else if( guiCurrentLaptopMode == LAPTOP_MODE_FLORIST_ORDERFORM )
	{
		guiCurrentLaptopMode = LAPTOP_MODE_FLORIST;
		InitFloristOrderForm();
	}
}

void BtnFlowerOrderSendButtonCallback(GUI_BUTTON *btn,INT32 reason)
{
	if(reason & MSYS_CALLBACK_REASON_LBUTTON_DWN )
	{
		btn->uiFlags |= BUTTON_CLICKED_ON;
		InvalidateRegion(btn->Area.RegionTopLeftX, btn->Area.RegionTopLeftY, btn->Area.RegionBottomRightX, btn->Area.RegionBottomRightY);
	}
	if(reason & MSYS_CALLBACK_REASON_LBUTTON_UP )
	{
		if (btn->uiFlags & BUTTON_CLICKED_ON)
		{
			btn->uiFlags &= (~BUTTON_CLICKED_ON );
			if (gDestinationTable.empty() ||
				gCurrentlySelectedFlowerLocation >= gDestinationTable.size() ||
				!gDestinationTable[gCurrentlySelectedFlowerLocation])
			{
				return;
			}

			if( gLaptopGate.mirror )
			{
				gLaptopGate.orders->sendFlowers( FlowersOnForm(), FlowersAnswered );
				return;
			}

			SendFlowers( FlowersOnForm(), static_cast<INT32>( guiFlowerPrice ) );

			guiCurrentLaptopMode = LAPTOP_MODE_FLORIST;
			InitFloristOrderForm();

			InvalidateRegion(btn->Area.RegionTopLeftX, btn->Area.RegionTopLeftY, btn->Area.RegionBottomRightX, btn->Area.RegionBottomRightY);
		}
	}
	if(reason & MSYS_CALLBACK_REASON_LOST_MOUSE)
	{
		btn->uiFlags &= (~BUTTON_CLICKED_ON );
		InvalidateRegion(btn->Area.RegionTopLeftX, btn->Area.RegionTopLeftY, btn->Area.RegionBottomRightX, btn->Area.RegionBottomRightY);
	}
}

void BtnFlowerOrderClearButtonCallback(GUI_BUTTON *btn,INT32 reason)
{
	if(reason & MSYS_CALLBACK_REASON_LBUTTON_DWN )
	{
		btn->uiFlags |= BUTTON_CLICKED_ON;
		InvalidateRegion(btn->Area.RegionTopLeftX, btn->Area.RegionTopLeftY, btn->Area.RegionBottomRightX, btn->Area.RegionBottomRightY);
	}
	if(reason & MSYS_CALLBACK_REASON_LBUTTON_UP )
	{
		if (btn->uiFlags & BUTTON_CLICKED_ON)
		{
			btn->uiFlags &= (~BUTTON_CLICKED_ON );

			guiCurrentLaptopMode = LAPTOP_MODE_FLORIST;
			InitFloristOrderForm();

			InvalidateRegion(btn->Area.RegionTopLeftX, btn->Area.RegionTopLeftY, btn->Area.RegionBottomRightX, btn->Area.RegionBottomRightY);
		}
	}
	if(reason & MSYS_CALLBACK_REASON_LOST_MOUSE)
	{
		btn->uiFlags &= (~BUTTON_CLICKED_ON );
		InvalidateRegion(btn->Area.RegionTopLeftX, btn->Area.RegionTopLeftY, btn->Area.RegionBottomRightX, btn->Area.RegionBottomRightY);
	}
}

void BtnFlowerOrderGalleryButtonCallback(GUI_BUTTON *btn,INT32 reason)
{
	if(reason & MSYS_CALLBACK_REASON_LBUTTON_DWN )
	{
		btn->uiFlags |= BUTTON_CLICKED_ON;
		InvalidateRegion(btn->Area.RegionTopLeftX, btn->Area.RegionTopLeftY, btn->Area.RegionBottomRightX, btn->Area.RegionBottomRightY);
	}
	if(reason & MSYS_CALLBACK_REASON_LBUTTON_UP )
	{
		if (btn->uiFlags & BUTTON_CLICKED_ON)
		{
			btn->uiFlags &= (~BUTTON_CLICKED_ON );

			guiCurrentLaptopMode = LAPTOP_MODE_FLORIST_FLOWER_GALLERY;

			//reset the gallery back to page 0
			gubCurFlowerIndex = 0;

			InvalidateRegion(btn->Area.RegionTopLeftX, btn->Area.RegionTopLeftY, btn->Area.RegionBottomRightX, btn->Area.RegionBottomRightY);
		}
	}
	if(reason & MSYS_CALLBACK_REASON_LOST_MOUSE)
	{
		btn->uiFlags &= (~BUTTON_CLICKED_ON );
		InvalidateRegion(btn->Area.RegionTopLeftX, btn->Area.RegionTopLeftY, btn->Area.RegionBottomRightX, btn->Area.RegionBottomRightY);
	}
}


void SelectFlorsitCheckBoxRegionCallBack(MOUSE_REGION * pRegion, INT32 iReason )
{
	if (iReason & MSYS_CALLBACK_REASON_INIT)
	{
	}
	else if(iReason & MSYS_CALLBACK_REASON_LBUTTON_UP)
	{
		UINT32	uiUserData;

		uiUserData = MSYS_GetRegionUserData( pRegion, 0 );

		switch( uiUserData )
		{
			case 0:
				if( gfFLoristCheckBox0Down )
				{
					gfFLoristCheckBox0Down = FALSE;
					gfFLoristCheckBox1Down = TRUE;
				}
				else
				{
					gfFLoristCheckBox0Down = TRUE;
					gfFLoristCheckBox1Down = FALSE;
				}
				break;
			case 1:
				if( gfFLoristCheckBox1Down )
				{
					gfFLoristCheckBox1Down = FALSE;
					gfFLoristCheckBox0Down = TRUE;
				}
				else
				{
					gfFLoristCheckBox1Down = TRUE;
					gfFLoristCheckBox0Down = FALSE;
				}
				break;
			case 2:
				if( gfFLoristCheckBox2Down )
					gfFLoristCheckBox2Down = FALSE;
				else
					gfFLoristCheckBox2Down = TRUE;
				break;
			case 3:
				if( gfFLoristCheckBox3Down )
					gfFLoristCheckBox3Down = FALSE;
				else
					gfFLoristCheckBox3Down = TRUE;
				break;
			case 4:
				if( gfFLoristCheckBox4Down )
					gfFLoristCheckBox4Down = FALSE;
				else
					gfFLoristCheckBox4Down = TRUE;
				break;
			case 5:
				if( gfFLoristCheckBox5Down )
					gfFLoristCheckBox5Down = FALSE;
				else
					gfFLoristCheckBox5Down = TRUE;
				break;
		}
		DisplayFloristCheckBox();
		fPausedReDrawScreenFlag = TRUE;
	}
	else if (iReason & MSYS_CALLBACK_REASON_RBUTTON_UP)
	{
	}
}

void DisplayFloristCheckBox()
{
	HVOBJECT hPixHandle;

	//check box
	GetVideoObject(&hPixHandle, guiFlowerOrderCheckBoxButtonImage);
	if( gfFLoristCheckBox0Down )
		BltVideoObject(FRAME_BUFFER, hPixHandle, 1,	FLOWER_ORDER_CHECK_BOX_0_X, FLOWER_ORDER_CHECK_BOX_0_Y, VO_BLT_SRCTRANSPARENCY,NULL);
	else
		BltVideoObject(FRAME_BUFFER, hPixHandle, 0,	FLOWER_ORDER_CHECK_BOX_0_X, FLOWER_ORDER_CHECK_BOX_0_Y, VO_BLT_SRCTRANSPARENCY,NULL);

	//first check box
	GetVideoObject(&hPixHandle, guiFlowerOrderCheckBoxButtonImage);
	if( gfFLoristCheckBox1Down )
		BltVideoObject(FRAME_BUFFER, hPixHandle, 1,	FLOWER_ORDER_CHECK_BOX_1_X, FLOWER_ORDER_CHECK_BOX_1_Y, VO_BLT_SRCTRANSPARENCY,NULL);
	else
		BltVideoObject(FRAME_BUFFER, hPixHandle, 0,	FLOWER_ORDER_CHECK_BOX_1_X,	FLOWER_ORDER_CHECK_BOX_1_Y, VO_BLT_SRCTRANSPARENCY,NULL);

	//second check box
	GetVideoObject(&hPixHandle, guiFlowerOrderCheckBoxButtonImage);
	if( gfFLoristCheckBox2Down )
		BltVideoObject(FRAME_BUFFER, hPixHandle, 1,	FLOWER_ORDER_CHECK_BOX_2_X,	FLOWER_ORDER_CHECK_BOX_2_Y, VO_BLT_SRCTRANSPARENCY,NULL);
	else
		BltVideoObject(FRAME_BUFFER, hPixHandle, 0,	FLOWER_ORDER_CHECK_BOX_2_X,	FLOWER_ORDER_CHECK_BOX_2_Y, VO_BLT_SRCTRANSPARENCY,NULL);

	//third check box
	GetVideoObject(&hPixHandle, guiFlowerOrderCheckBoxButtonImage);
	if( gfFLoristCheckBox3Down )
		BltVideoObject(FRAME_BUFFER, hPixHandle, 1,	FLOWER_ORDER_CHECK_BOX_3_X,	FLOWER_ORDER_CHECK_BOX_3_Y, VO_BLT_SRCTRANSPARENCY,NULL);
	else
		BltVideoObject(FRAME_BUFFER, hPixHandle, 0,	FLOWER_ORDER_CHECK_BOX_3_X,	FLOWER_ORDER_CHECK_BOX_3_Y, VO_BLT_SRCTRANSPARENCY,NULL);

	//fourth check box
	GetVideoObject(&hPixHandle, guiFlowerOrderCheckBoxButtonImage);
	if( gfFLoristCheckBox4Down )
		BltVideoObject(FRAME_BUFFER, hPixHandle, 1,	FLOWER_ORDER_CHECK_BOX_4_X,	FLOWER_ORDER_CHECK_BOX_4_Y, VO_BLT_SRCTRANSPARENCY,NULL);
	else
		BltVideoObject(FRAME_BUFFER, hPixHandle, 0,	FLOWER_ORDER_CHECK_BOX_4_X,	FLOWER_ORDER_CHECK_BOX_4_Y, VO_BLT_SRCTRANSPARENCY,NULL);

	//fifth check box
	GetVideoObject(&hPixHandle, guiFlowerOrderCheckBoxButtonImage);
	if( gfFLoristCheckBox5Down )
		BltVideoObject(FRAME_BUFFER, hPixHandle, 1,	FLOWER_ORDER_CHECK_BOX_5_X,	FLOWER_ORDER_CHECK_BOX_5_Y, VO_BLT_SRCTRANSPARENCY,NULL);
	else
		BltVideoObject(FRAME_BUFFER, hPixHandle, 0,	FLOWER_ORDER_CHECK_BOX_5_X,	FLOWER_ORDER_CHECK_BOX_5_Y, VO_BLT_SRCTRANSPARENCY,NULL);

	InvalidateRegion(LAPTOP_SCREEN_UL_X,LAPTOP_SCREEN_WEB_UL_Y,LAPTOP_SCREEN_LR_X,LAPTOP_SCREEN_WEB_LR_Y);
}




void SelectFloristCardGalleryLinkRegionCallBack(MOUSE_REGION * pRegion, INT32 iReason )
{
	if (iReason & MSYS_CALLBACK_REASON_INIT)
	{
	}
	else if(iReason & MSYS_CALLBACK_REASON_LBUTTON_UP)
	{
		guiCurrentLaptopMode = LAPTOP_MODE_FLORIST_CARD_GALLERY;
	}
	else if (iReason & MSYS_CALLBACK_REASON_RBUTTON_UP)
	{
	}
}


//display the things that change on the screen
void DisplayFlowerDynamicItems()
{
	UINT16	usPosX;
	CHAR16	sTemp[ 640 ];
	//order number
	usPosX = StringPixLength( sOrderFormText[FLORIST_ORDER_ORDER_NUMBER], FLOWER_ORDER_SMALL_FONT) + 5 + FLOWER_ORDER_ORDER_NUM_NAME_X;
	swprintf(sTemp, L"%d", LaptopSaveInfo.uiFlowerOrderNumber );
	DrawTextToScreen( sTemp, usPosX, FLOWER_ORDER_ORDER_NUM_NAME_Y, 0, FLOWER_ORDER_SMALL_FONT, FLOWER_ORDER_SMALL_COLOR, FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED );

	guiFlowerPrice = 0;

	//price
	usPosX = StringPixLength( sOrderFormText[FLORIST_ORDER_PRICE], FLOWER_ORDER_SMALL_FONT) + 5 + FLOWER_ORDER_BOUQUET_NAME_X;
	const INT32 price = FlowersPrice( FlowersOnForm() );

	if (price < 0 || gDestinationTable.empty() ||
		gCurrentlySelectedFlowerLocation >= gDestinationTable.size() ||
		!gDestinationTable[gCurrentlySelectedFlowerLocation])
	{
		return;
	}

	guiFlowerPrice = price;

	swprintf( sTemp, L"$%d.00 %s", guiFlowerPrice, pMessageStrings[ MSG_USDOLLAR_ABBREVIATION ] );
	DrawTextToScreen( sTemp, usPosX, FLOWER_ORDER_BOUQUET_NAME_Y, 0, FLOWER_ORDER_SMALL_FONT, FLOWER_ORDER_SMALL_COLOR, FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED );
}


void SelectFloristGalleryLinkRegionCallBack(MOUSE_REGION * pRegion, INT32 iReason )
{
	if (iReason & MSYS_CALLBACK_REASON_INIT)
	{
	}
	else if(iReason & MSYS_CALLBACK_REASON_LBUTTON_UP)
	{
		guiCurrentLaptopMode = LAPTOP_MODE_FLORIST_FLOWER_GALLERY;
	}
	else if (iReason & MSYS_CALLBACK_REASON_RBUTTON_UP)
	{
	}
}


void SelectFloristDropDownRegionCallBack(MOUSE_REGION * pRegion, INT32 iReason )
{
	if (iReason & MSYS_CALLBACK_REASON_INIT)
	{
	}
	else if (iReason & MSYS_CALLBACK_REASON_LBUTTON_UP)
	{
		gubFlowerDestDropDownMode = FLOWER_ORDER_DROP_DOWN_CREATE;
	}
}

void SelectFloristDisableDropDownRegionCallBack(MOUSE_REGION * pRegion, INT32 iReason )
{
	if (iReason & MSYS_CALLBACK_REASON_INIT)
	{
	}
	else if (iReason & MSYS_CALLBACK_REASON_LBUTTON_UP)
	{
		gubFlowerDestDropDownMode = FLOWER_ORDER_DROP_DOWN_DESTROY;
	}
}


void SelectFlowerDropDownRegionCallBack(MOUSE_REGION * pRegion, INT32 iReason )
{
	if (iReason & MSYS_CALLBACK_REASON_INIT)
	{
	}
	else if (iReason & MSYS_CALLBACK_REASON_LBUTTON_UP)
	{
		const INT32 selected = MSYS_GetRegionUserData(pRegion, 0);
		if (selected < 0 ||
			static_cast<std::size_t>(selected) >= gDestinationTable.size())
			return;
		gCurrentlySelectedFlowerLocation =
			static_cast<std::size_t>(selected);
		FlowerOrderDrawSelectedCity(gCurrentlySelectedFlowerLocation);
		gubFlowerDestDropDownMode = FLOWER_ORDER_DROP_DOWN_DESTROY;
	}
}

void SelectFlowerDropDownMovementCallBack(MOUSE_REGION * pRegion, INT32 reason )
{
	if( reason & MSYS_CALLBACK_REASON_LOST_MOUSE )
	{
		pRegion->uiFlags &= (~BUTTON_CLICKED_ON );
		InvalidateRegion(pRegion->RegionTopLeftX, pRegion->RegionTopLeftY, pRegion->RegionBottomRightX, pRegion->RegionBottomRightY);
	}
	else if( reason & MSYS_CALLBACK_REASON_GAIN_MOUSE )
	{
		const INT32 selected = MSYS_GetRegionUserData(pRegion, 0);
		if (selected < 0 ||
			static_cast<std::size_t>(selected) >= gDestinationTable.size())
			return;
		pRegion->uiFlags |= BUTTON_CLICKED_ON ;
		gCurrentlySelectedFlowerLocation =
			static_cast<std::size_t>(selected);
		FlowerOrderDrawSelectedCity(gCurrentlySelectedFlowerLocation);

		InvalidateRegion(pRegion->RegionTopLeftX, pRegion->RegionTopLeftY, pRegion->RegionBottomRightX, pRegion->RegionBottomRightY);
	}
}




BOOLEAN CreateDestroyFlowerOrderDestDropDown( UINT8 ubDropDownMode )
{
	static UINT16 usHeight;

	switch( ubDropDownMode )
	{
		case 	FLOWER_ORDER_DROP_DOWN_NO_ACTION:
		{

		}
		break;

		case 	FLOWER_ORDER_DROP_DOWN_CREATE:
		{
			std::size_t i;
			UINT16 usPosX, usPosY;
			UINT16 usTemp;
			UINT16 usFontHeight = GetFontHeight( FLOWER_ORDER_DROP_DOWN_FONT );
			LaptopPageResourceOwner staged;

			if (!gFloristDropDownResources.empty())
			{
				gubFlowerDestDropDownMode = FLOWER_ORDER_DROP_DOWN_DISPLAY;
				return TRUE;
			}
			if (gDestinationTable.empty() ||
				gSelectedFlowerDropDownRegion.size() !=
					gDestinationTable.size())
			{
				gubFlowerDestDropDownMode = FLOWER_ORDER_DROP_DOWN_NO_ACTION;
				return FALSE;
			}

			CaptureFlowerOrderTextInputBoxes();
			DestroyFlowerOrderTextInputBoxes();

			usPosX = FLOWER_ORDER_DROP_DOWN_CITY_START_X;
			usPosY = FLOWER_ORDER_DROP_DOWN_CITY_START_Y;
			for (i = 0; i < gDestinationTable.size(); ++i)
			{
				MSYS_DefineRegion( &gSelectedFlowerDropDownRegion[i], usPosX, (UINT16)(usPosY+4), (UINT16)(usPosX+FLOWER_ORDER_DROP_DOWN_LOCATION_WIDTH), (UINT16)(usPosY+usFontHeight), MSYS_PRIORITY_HIGH+3,
										CURSOR_WWW, SelectFlowerDropDownMovementCallBack, SelectFlowerDropDownRegionCallBack);
				if (!staged.addRegion(gSelectedFlowerDropDownRegion[i]))
					return FALSE;
				MSYS_SetRegionUserData(&gSelectedFlowerDropDownRegion[i],
					0, static_cast<INT32>(i));

				usPosY += usFontHeight + 2;
			}
			usTemp = FLOWER_ORDER_DROP_DOWN_CITY_START_Y;
			usHeight = usPosY - usTemp + 10;

			gFloristDropDownResources = std::move(staged);
			gubFlowerDestDropDownMode = FLOWER_ORDER_DROP_DOWN_DISPLAY;
			MSYS_EnableRegion(&gSelectedFloristDisableDropDownRegion);

			//disable the clear order and accept order buttons, (their rendering interferes with the drop down graphics)
		}
		break;

		case 	FLOWER_ORDER_DROP_DOWN_DESTROY:
		{
			if (gFloristDropDownResources.empty())
			{
				gubFlowerDestDropDownMode = FLOWER_ORDER_DROP_DOWN_NO_ACTION;
				break;
			}

			gFloristDropDownResources.clear();

			//display the name on the title bar
			ColorFillVideoSurfaceArea( FRAME_BUFFER, FLOWER_ORDER_DROP_DOWN_LOCATION_X+3, FLOWER_ORDER_DELIVERY_LOCATION_Y+3, FLOWER_ORDER_DROP_DOWN_LOCATION_X+FLOWER_ORDER_DROP_DOWN_LOCATION_WIDTH,	FLOWER_ORDER_DELIVERY_LOCATION_Y+FLOWER_ORDER_DELIVERY_LOCATION_HEIGHT-2, Get16BPPColor( FROMRGB( 0, 0, 0 ) ) );
			FlowerOrderDisplayShippingLocationCity();

			//enable the drop down region
			MSYS_DisableRegion(&gSelectedFloristDisableDropDownRegion);

			fPausedReDrawScreenFlag = TRUE;
			gubFlowerDestDropDownMode = FLOWER_ORDER_DROP_DOWN_NO_ACTION;

			//enable the text entry fields
			InitFlowerOrderTextInputBoxes();
		}
		break;

		case 	FLOWER_ORDER_DROP_DOWN_DISPLAY:
		{
			UINT16 i;
			UINT16 usPosY, usPosX;
			UINT16 usFontHeight = GetFontHeight( FLOWER_ORDER_DROP_DOWN_FONT );
			HVOBJECT	hImageHandle;

			//Display the background for the drop down window
			ColorFillVideoSurfaceArea( FRAME_BUFFER, FLOWER_ORDER_DROP_DOWN_LOCATION_X, FLOWER_ORDER_DROP_DOWN_LOCATION_Y, FLOWER_ORDER_DROP_DOWN_LOCATION_X+FLOWER_ORDER_DROP_DOWN_LOCATION_WIDTH,	FLOWER_ORDER_DROP_DOWN_LOCATION_Y+usHeight, Get16BPPColor( FROMRGB( 0, 0, 0 ) ) );

			//
			// Place the border around the background
			//

			GetVideoObject(&hImageHandle, guiDropDownBorder);

			usPosY = 0;
			//blit top row of images
			for(i=10; i< FLOWER_ORDER_DROP_DOWN_LOCATION_WIDTH-10; i+=10)
			{
				//TOP ROW
				BltVideoObject(FRAME_BUFFER, hImageHandle, 1,i+FLOWER_ORDER_DROP_DOWN_LOCATION_X, usPosY+FLOWER_ORDER_DROP_DOWN_LOCATION_Y, VO_BLT_SRCTRANSPARENCY,NULL);

				//BOTTOM ROW
				BltVideoObject(FRAME_BUFFER, hImageHandle, 6,i+FLOWER_ORDER_DROP_DOWN_LOCATION_X, usHeight-10+6+FLOWER_ORDER_DROP_DOWN_LOCATION_Y, VO_BLT_SRCTRANSPARENCY,NULL);
			}

			//blit the left and right row of images
			usPosX = 0;
			for(i=10; i< usHeight-10; i+=10)
			{
				BltVideoObject(FRAME_BUFFER, hImageHandle, 3,usPosX+FLOWER_ORDER_DROP_DOWN_LOCATION_X, i+FLOWER_ORDER_DROP_DOWN_LOCATION_Y, VO_BLT_SRCTRANSPARENCY,NULL);
				BltVideoObject(FRAME_BUFFER, hImageHandle, 4,usPosX+FLOWER_ORDER_DROP_DOWN_LOCATION_WIDTH-4+FLOWER_ORDER_DROP_DOWN_LOCATION_X, i+FLOWER_ORDER_DROP_DOWN_LOCATION_Y, VO_BLT_SRCTRANSPARENCY,NULL);
			}

			//blt the corner images for the row
			//top left
			BltVideoObject(FRAME_BUFFER, hImageHandle, 0, 0+FLOWER_ORDER_DROP_DOWN_LOCATION_X, usPosY+FLOWER_ORDER_DROP_DOWN_LOCATION_Y, VO_BLT_SRCTRANSPARENCY,NULL);
			//top right
			BltVideoObject(FRAME_BUFFER, hImageHandle, 2, FLOWER_ORDER_DROP_DOWN_LOCATION_WIDTH-10+FLOWER_ORDER_DROP_DOWN_LOCATION_X, usPosY+FLOWER_ORDER_DROP_DOWN_LOCATION_Y, VO_BLT_SRCTRANSPARENCY,NULL);
			//bottom left
			BltVideoObject(FRAME_BUFFER, hImageHandle, 5, 0+FLOWER_ORDER_DROP_DOWN_LOCATION_X, usHeight-10+FLOWER_ORDER_DROP_DOWN_LOCATION_Y, VO_BLT_SRCTRANSPARENCY,NULL);
			//bottom right
			BltVideoObject(FRAME_BUFFER, hImageHandle, 7, FLOWER_ORDER_DROP_DOWN_LOCATION_WIDTH-10+FLOWER_ORDER_DROP_DOWN_LOCATION_X, usHeight-10+FLOWER_ORDER_DROP_DOWN_LOCATION_Y, VO_BLT_SRCTRANSPARENCY,NULL);


			//Display the list of cities
			usPosY = FLOWER_ORDER_DROP_DOWN_CITY_START_Y + 3;
			for (std::size_t destinationIndex = 0;
				destinationIndex < gDestinationTable.size();
				++destinationIndex)
			{
				if (gDestinationTable[destinationIndex])
				{
					DrawTextToScreen((STR16)gDestinationTable[
						destinationIndex]->wstrName.c_str(),
						FLOWER_ORDER_DROP_DOWN_CITY_START_X + 6, usPosY,
						0, FLOWER_ORDER_DROP_DOWN_FONT,
						FLOWER_ORDER_DROP_DOWN_COLOR, FONT_MCOLOR_BLACK,
						FALSE, LEFT_JUSTIFIED);
				}
				usPosY += usFontHeight + 2;
			}

			FlowerOrderDrawSelectedCity(gCurrentlySelectedFlowerLocation);

		InvalidateRegion(LAPTOP_SCREEN_UL_X,LAPTOP_SCREEN_WEB_UL_Y,LAPTOP_SCREEN_LR_X,LAPTOP_SCREEN_WEB_LR_Y);
		}
		break;
	}
	return(TRUE);
}


void FlowerOrderDrawSelectedCity(std::size_t number)
{
	if (number >= gDestinationTable.size() ||
		!gDestinationTable[number]) return;
	UINT16 usPosY;
	UINT16 usFontHeight = GetFontHeight( FLOWER_ORDER_DROP_DOWN_FONT );

	usPosY = static_cast<UINT16>((usFontHeight + 2) * number +
		FLOWER_ORDER_DROP_DOWN_CITY_START_Y);

	//display the name in the list
	ColorFillVideoSurfaceArea( FRAME_BUFFER, FLOWER_ORDER_DROP_DOWN_CITY_START_X, usPosY+2, FLOWER_ORDER_DROP_DOWN_CITY_START_X+FLOWER_ORDER_DROP_DOWN_LOCATION_WIDTH-9,	usPosY+usFontHeight+4, Get16BPPColor( FROMRGB( 255, 255, 255 ) ) );

	SetFontShadow(NO_SHADOW);
	DrawTextToScreen((STR16)gDestinationTable[number]->wstrName.c_str(),
		FLOWER_ORDER_DROP_DOWN_CITY_START_X + 6,
		static_cast<UINT16>(usPosY + 3), 0,
		FLOWER_ORDER_DROP_DOWN_FONT, 2, FONT_MCOLOR_BLACK,
		FALSE, LEFT_JUSTIFIED);
	SetFontShadow(DEFAULT_SHADOW);

	FlowerOrderDisplayShippingLocationCity();
	SetFontShadow(DEFAULT_SHADOW);

}


void FlowerOrderDisplayShippingLocationCity()
{
	//display the name on the title bar
	ColorFillVideoSurfaceArea( FRAME_BUFFER, FLOWER_ORDER_DROP_DOWN_LOCATION_X+3, FLOWER_ORDER_DELIVERY_LOCATION_Y+3, FLOWER_ORDER_DROP_DOWN_LOCATION_X+FLOWER_ORDER_DROP_DOWN_LOCATION_WIDTH,	FLOWER_ORDER_DELIVERY_LOCATION_Y+FLOWER_ORDER_DELIVERY_LOCATION_HEIGHT-2, Get16BPPColor( FROMRGB( 0, 0, 0 ) ) );
	if (gCurrentlySelectedFlowerLocation >= gDestinationTable.size() ||
		!gDestinationTable[gCurrentlySelectedFlowerLocation]) return;
	DrawTextToScreen((STR16)gDestinationTable[
		gCurrentlySelectedFlowerLocation]->wstrName.c_str(),
		FLOWER_ORDER_DELIVERY_LOCATION_X + 5,
		FLOWER_ORDER_DELIVERY_LOCATION_Y + 5, 0,
		FLOWER_ORDER_SMALL_FONT, FLOWER_ORDER_SMALL_COLOR,
		FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED);
}


void InitFlowerOrderTextInputBoxes()
{
	UINT32	uiStartLoc=0;
	CHAR16	sTemp[ 640 ];
	CHAR16	sText[ 640 ];


	if (gFlowerOrderTextInputActive) return;
	InitTextInputMode();
	gFlowerOrderTextInputActive = true;
	SetTextInputFont( (UINT16)FONT12ARIAL );
	Set16BPPTextFieldColor( Get16BPPColor(FROMRGB( 255, 255, 255) ) );
	SetBevelColors( Get16BPPColor(FROMRGB(136, 138, 135)), Get16BPPColor(FROMRGB(24, 61, 81)) );
	SetTextInputRegularColors( 2, FONT_WHITE );
	SetTextInputHilitedColors( FONT_WHITE, 2, 141	);
	SetCursorColor( Get16BPPColor(FROMRGB(0, 0, 0) ) );

	AddUserInputField( FlowerOrderUserTextFieldCallBack );

	if( gbCurrentlySelectedCard != -1 )
	{
		//Get and display the card saying
		//Display Flower Desc

		uiStartLoc = FLOR_CARD_TEXT_TITLE_SIZE * + gbCurrentlySelectedCard;
		LoadEncryptedDataFromFile( FLOR_CARD_TEXT_FILE, sTemp, uiStartLoc, FLOR_CARD_TEXT_TITLE_SIZE);
		CleanOutControlCodesFromString(sTemp, sText);

		wcsncpy( gsSentimentTextField, sText, FLOWER_ORDER_PERSONEL_SENTIMENT_NUM_CHARS - 1 );
		gsSentimentTextField[
			FLOWER_ORDER_PERSONEL_SENTIMENT_NUM_CHARS - 1] = L'\0';

		gbCurrentlySelectedCard = -1;

	}

	if( wcslen( gsSentimentTextField ) >= FLOWER_ORDER_PERSONEL_SENTIMENT_NUM_CHARS - 2 )
	{
		gsSentimentTextField[ FLOWER_ORDER_PERSONEL_SENTIMENT_NUM_CHARS - 1] = L'\0';
	}

	//personal sentiment box
	AddTextInputField( FLOWER_ORDER_PERSONAL_SENT_BOX_X, FLOWER_ORDER_PERSONAL_SENT_BOX_Y, FLOWER_ORDER_PERSONAL_SENT_TEXT_WIDTH, FLOWER_ORDER_PERSONAL_SENT_TEXT_HEIGHT, MSYS_PRIORITY_HIGH+2, gsSentimentTextField, FLOWER_ORDER_PERSONEL_SENTIMENT_NUM_CHARS, INPUTTYPE_ASCII );

	//Name box
	AddTextInputField( FLOWER_ORDER_NAME_TEXT_BOX_X, FLOWER_ORDER_NAME_TEXT_BOX_Y, FLOWER_ORDER_NAME_TEXT_BOX_WIDTH, FLOWER_ORDER_NAME_TEXT_BOX_HEIGHT, MSYS_PRIORITY_HIGH+2, gsNameTextField, FLOWER_ORDER_NAME_FIELD_NUM_CHARS, INPUTTYPE_ASCII );
}

void DestroyFlowerOrderTextInputBoxes()
{
	if (!gFlowerOrderTextInputActive) return;
	KillTextInputMode();
	gFlowerOrderTextInputActive = false;
}

void CaptureFlowerOrderTextInputBoxes()
{
	if (!gFlowerOrderTextInputActive) return;
	Get16BitStringFromField(1, gsSentimentTextField,
		FLOWER_ORDER_PERSONEL_SENTIMENT_NUM_CHARS);
	Get16BitStringFromField(2, gsNameTextField,
		FLOWER_ORDER_NAME_FIELD_NUM_CHARS);
	SetActiveField(0);
}


void HandleFloristOrderKeyBoardInput()
{
	InputAtom					InputEvent;

	while (DequeueSpecificEvent(&InputEvent, KEY_DOWN|KEY_UP|KEY_REPEAT))
	{
		if( !HandleTextInput( &InputEvent ) && InputEvent.usEvent == KEY_DOWN )
		{
			UINT8 ubTextFieldID;
			switch (InputEvent.usParam)
			{
				case ENTER:
				case 'e':

					ubTextFieldID = (UINT8) GetActiveFieldID();

					//if its the personel sentiment field
					if( ubTextFieldID == 1 )
					{
						Get16BitStringFromField( ubTextFieldID, gsSentimentTextField, 75 );
					}
					else if( ubTextFieldID == 2 )
					{
						//else its the name field
						Get16BitStringFromField( ubTextFieldID, gsNameTextField, 35 );
					}

					SetActiveField(0);
					break;
				default:
					HandleKeyBoardShortCutsForLapTop( InputEvent.usEvent, InputEvent.usParam, InputEvent.usKeyState );
					break;
			}
		}
	}
}



void FlowerOrderUserTextFieldCallBack( UINT8 ubID, BOOLEAN fEntering )
{
	if( fEntering )
	{
//		SetActiveField(1);
 	}
}


//Initialize the Florsit Order Page (reset some variables)
void InitFloristOrderForm()
{
	gsSentimentTextField[0] = 0;

	gfFLoristCheckBox0Down = FALSE;			// next day delviery
	gfFLoristCheckBox1Down = TRUE;			// when it gets there delivery
	gfFLoristCheckBox2Down = FALSE;
	gfFLoristCheckBox3Down = FALSE;
	gfFLoristCheckBox4Down = FALSE;
	gfFLoristCheckBox5Down = FALSE;

	guiFlowerPrice = 0;

	gCurrentlySelectedFlowerLocation = 0;
	gbCurrentlySelectedCard = -1;

	gsSentimentTextField[0] = 0;
	gsNameTextField[0] = 0;
	RefreshFloristDestinations();
}

void RefreshFloristDestinations()
{
	gFloristDropDownResources.clear();
	gubFlowerDestDropDownMode = FLOWER_ORDER_DROP_DOWN_NO_ACTION;

	//Dealtar's Airport Externalization.
	// Update the destination and shipment tables upon entering Bobby R
	gDestinationTable.clear();

	auto& destinations = gPostalService.LookupDestinationList();
	gDestinationTable.reserve(destinations.size());
	for (auto& destination : destinations)
		gDestinationTable.push_back(&destination);

	gSelectedFlowerDropDownRegion.clear();
	gSelectedFlowerDropDownRegion.resize(gDestinationTable.size());
	gCurrentlySelectedFlowerLocation = ClampFloristIndex(
		gCurrentlySelectedFlowerLocation, gDestinationTable.size());
}
