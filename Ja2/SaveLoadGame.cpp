#include <optional>
#include "types.h"
#include "TacticalActorAiBehavior.h"
#include "faces.h"
#include "TacticalWorldAdapter.h"
#include "TacticalActorCovertOps.h"
#include "TacticalActorEmploymentTypes.h"
#include "TacticalActorLighting.h"
#include "TacticalActorStateFlags.h"
#include "Soldier Profile.h"
#include "FileMan.h"
#include "SaveSerializer.h"
#include <cstddef>      // offsetof
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <type_traits>
#include <string.h>
#include <stdio.h>
#include "DEBUG.H"
#include "Overhead.h"
#include "Keys.h"
#include "finances.h"
#include "history.h"
#include "files.h"
#include "Font.h"
#include "Font Control.h"
#include "email.h"
#include "LaptopEmailListModel.h"
#include "LaptopRecordFile.h"
#include "strategicmap.h"
#include "Game Events.h"
#include "Game Clock.h"
#include "Soldier Create.h"
#include "worlddef.h"
#include "LaptopSave.h"
#include "Queen Command.h"
#include "Reinforcement.h"
#include "SaveLoadGame.h"
#include "DedicatedCampaignSaveBridge.h"
#include "DedicatedServerOptions.h"
#include "GameContext.h"
#include "CampaignMercenaryPolicy.h"
#include "CampaignStrategicAiScenarioPolicy.h"
#include "RuntimeSaveState.h"
#include "DedicatedCoopArrival.h"
#include "DedicatedCoopMercOwners.h"
#include "DedicatedCoopQuestions.h"
#include "SoldierRepository.h"
#include "TacticalEntityHost.h"
#include "Tactical Save.h"
#include "Squads.h"
#include "environment.h"
#include "lighting.h"
#include "Strategic Movement.h"
#include "strategic.h"
#include "Isometric Utils.h"
#include "Quests.h"
#include "opplist.h"
#include "message.h"
#include "NPC.h"
#include "Merc Hiring.h"
#include "SaveLoadScreen.h"
#include "GameVersion.h"
#include "GameSettings.h"
#include "CampaignFeatures.h"
#include "Music Control.h"
#include "Options Screen.h"
#include "ai.h"
#include "renderworld.h"
#include "SmokeEffects.h"
#include "random.h"
#include "Map Screen Interface.h"
#include "Map Screen Interface Border.h"
#include "Map Screen Interface Bottom.h"
#include "Interface.h"
#include "Map Screen Helicopter.h"
#include "Arms Dealer Init.h"
#include "Tactical Placement GUI.h"
#include "Strategic Mines.h"
#include "Strategic Town Loyalty.h"
#include "Vehicles.h"
#include "Merc Contract.h"
#include "Bullets.h"
#include "Air Raid.h"
#include "physics.h"
#include "Strategic Pathing.h"
#include "TeamTurns.h"
#include "Explosion Control.h"
#include "Creature Spreading.h"
#include "Strategic Status.h"
#include "PreBattle Interface.h"
#include "Boxing.h"
#include "Strategic AI.h"
#include "Map Screen Interface Map.h"
#include "Meanwhile.h"
#include "Dialogue Control.h"
#include "Text.h"
#include "LightEffects.h"
#include "HelpScreen.h"
#include "Animated ProgressBar.h"
#include "MercTextBox.h"
#include "Render Dirty.h"
#include "Map Information.h"
#include "Interface Items.h"
#include "Civ Quotes.h"
#include "Scheduling.h"
#include "Animation Data.h"
#include "Game Init.h"
#include "Cheats.h"
#include "Strategic Event Handler.h"
#include "Interface Panels.h"
#include "interface Dialogue.h"
#include "Assignments.h"
#include "ShopKeeper Interface.h"
#include "PostalService.h"
#include "MilitiaSquads.h"
#include "Facilities.h"
#include "Town Militia.h"
#include "Items.h"
#include "Encyclopedia_new.h"
#include "CampaignStats.h"		// added by Flugente
#include "DynamicDialogue.h"	// added by Flugente
#include "PMC.h"				// added by Flugente
#include "ASD.h"				// added by Flugente
#include "MilitiaIndividual.h"	// added by Flugente
#include "Rebel Command.h"
#include	 "BobbyR.h"
#include	 "IMP Portraits.h"
#include	 "Loading Screen.h"
#include	 "Interface Utils.h"
#include "Enemy Soldier Save.h"
#include "BobbyRMailOrder.h"
#include "mercs.h"
#include "LuaInitNPCs.h"
#include "BriefingRoom_Data.h"
#include "connect.h"
#include "Map Screen Interface Map Inventory.h"//dnl ch51 081009
#include "Ambient Control.h"		// added by Flugente for HandleNewSectorAmbience(...)
#include "WorldDat.h"
/////////////////////////////////////////////////////
//
// Local Defines
//
/////////////////////////////////////////////////////
#include <language.hpp>

#include "Ja25 Strategic Ai.h"
#include "Ja25_Tactical.h"
#include "ub_config.h"
#include "Ja25Update.h"
#include "LaptopGate.h"

extern void MakeBadSectorListFromMapsOnHardDrive( BOOLEAN fDisplayMessages ); // ja25 UB

static bool IsUnfinishedBusinessCampaign()
{
	return GetGameContext().capabilities().isUnfinishedBusiness();
}

void GetBestPossibleSectorXYZValues( INT16 *psSectorX, INT16 *psSectorY, INT8 *pbSectorZ );
extern void NextLoopCheckForEnoughFreeHardDriveSpace();
extern void UpdatePersistantGroupsFromOldSave( UINT32 uiSavedGameVersion );
extern void TrashAllSoldiers( );
extern void ResetJA2ClockGlobalTimers( void );

extern void BeginLoadScreen( void );
extern void EndLoadScreen();

extern		CPostalService		gPostalService;
extern void initMapViewAndBorderCoordinates(void);

//Global variable used
#ifdef JA2BETAVERSION
UINT32		guiNumberOfMapTempFiles;		//Test purposes
UINT32		guiSizeOfTempFiles;
CHAR			gzNameOfMapTempFile[128];
#endif

//#define LOADSAVEGAME_LOGTIME 1
#ifdef LOADSAVEGAME_LOGTIME
#include "TimeLogging.h"
#endif

extern		INT32					giSortStateForMapScreenList;
extern		INT16					sDeadMercs[ NUMBER_OF_SQUADS ][ NUMBER_OF_SOLDIERS_PER_SQUAD ];
extern		INT32					giRTAILastUpdateTime;
extern		BOOLEAN				gfRedrawSaveLoadScreen;
extern		UINT8					gubScreenCount;
extern		INT16					sWorldSectorLocationOfFirstBattle;
extern		BOOLEAN				gfGamePaused;
extern		BOOLEAN				gfLockPauseState;
extern		BOOLEAN				gfLoadedGame;
extern		HELP_SCREEN_STRUCT gHelpScreen;
extern		UINT8					gubDesertTemperature;
extern		UINT8					gubGlobalTemperature;
extern		BOOLEAN				gfCreatureMeanwhileScenePlayed;
#ifdef JA2BETAVERSION
	extern		UINT8					gubReportMapscreenLock;
#endif

BOOLEAN				gMusicModeToPlay = FALSE;


#ifdef JA2BETAVERSION
BOOLEAN		gfDisplaySaveGamesNowInvalidatedMsg = FALSE;
#endif

BOOLEAN	gfUseConsecutiveQuickSaveSlots = FALSE;
UINT32	guiCurrentQuickSaveNumber = 0;
UINT32	guiLastSaveGameNum = 1;

UINT32	guiJA2EncryptionSet = 0;
UINT32 CalcJA2EncryptionSet( SAVED_GAME_HEADER * pSaveGameHeader );

typedef struct
{
	//The screen that the game was saved from
	UINT32	uiCurrentScreen;

	UINT32	uiCurrentUniqueSoldierId;

	//The music that was playing when the game was saved
	UINT8		ubMusicMode;

	//Flag indicating that we have purchased something from Tony
	BOOLEAN	fHavePurchasedItemsFromTony;

	//The selected soldier in tactical
	SoldierID	usSelectedSoldier;

	// The x and y scroll position
	INT16		sRenderCenterX;
	INT16		sRenderCenterY;

	BOOLEAN	fAtLeastOneMercWasHired;

	//General Map screen state flags
	BOOLEAN	fShowItemsFlag;
	BOOLEAN	fShowTownFlag;
	BOOLEAN	fShowTeamFlag;
	BOOLEAN	fShowMineFlag;
	UINT8 usMapDisplayColourMode;
	BOOLEAN filler1; // Flugente: unused

	// is the helicopter available to player?
	BOOLEAN fHelicopterAvailable;

	// helicopter vehicle id
	INT32 iHelicopterVehicleId;

	// total distance travelled
	INT32 iTotalHeliDistanceSinceRefuel;

	// total owed to player
	INT32 iTotalAccumulatedCostByPlayer;

	// whether or not skyrider is alive and well? and on our side yet?
	BOOLEAN fSkyRiderAvailable;

	// skyrider engaging in a monologue
	BOOLEAN UNUSEDfSkyriderMonologue;

	// list of sector locations
	INT16 UNUSED[ 2 ][ 2 ];

	// is the heli in the air?
	BOOLEAN fHelicopterIsAirBorne;

	// is the pilot returning straight to base?
	BOOLEAN fHeliReturnStraightToBase;

	// heli hovering
	BOOLEAN fHoveringHelicopter;

	// time started hovering
	UINT32 uiStartHoverTime;

	// what state is skyrider's dialogue in in?
	UINT32 uiHelicopterSkyriderTalkState;

	// the flags for skyrider events
	BOOLEAN fShowEstoniRefuelHighLight;
	BOOLEAN fShowOtherSAMHighLight;
	BOOLEAN fShowDrassenSAMHighLight;

	UINT32	uiEnvWeather;				// Flugente: unused

	UINT8		ubDefaultButton;




	BOOLEAN		fSkyriderEmptyHelpGiven;
	BOOLEAN		fEnterMapDueToContract;
	UINT8		ubHelicopterHitsTaken;
	UINT8		ubQuitType;
	BOOLEAN		fSkyriderSaidCongratsOnTakingSAM;
	SoldierID	sContractRehireSoldierID;


	GAME_OPTIONS		GameOptions;

	UINT32	uiSeedNumber;

	//The GetJA2Clock() value
	UINT32	uiBaseJA2Clock;

	INT16		sCurInterfacePanel;

	SoldierID	ubSMCurrentMercID;

	BOOLEAN	fFirstTimeInMapScreen;

	BOOLEAN	fDisableDueToBattleRoster;

	BOOLEAN fDisableMapInterfaceDueToBattle;

	INT32		sBoxerGridNo[ NUM_BOXERS ];
	SoldierID	ubBoxerID[ NUM_BOXERS ];
	BOOLEAN		fBoxerFought[ NUM_BOXERS ];

	BOOLEAN	fHelicopterDestroyed;								//if the chopper is destroyed
	BOOLEAN	fShowMapScreenHelpText;							//If true, displays help in mapscreen

	INT32		iSortStateForMapScreenList;
	BOOLEAN	fFoundTixa;

	UINT32	uiTimeOfLastSkyriderMonologue;
	BOOLEAN fShowCambriaHospitalHighLight;
	BOOLEAN fSkyRiderSetUp;
	BOOLEAN fRefuelingSiteAvailable[ MAX_NUMBER_OF_REFUEL_SITES ];

	//Meanwhile stuff
	MEANWHILE_DEFINITION	gCurrentMeanwhileDef;

	BOOLEAN ubPlayerProgressSkyriderLastCommentedOn;

	BOOLEAN gfMeanwhileTryingToStart;
	BOOLEAN gfInMeanwhile;

	// list of dead guys for squads...in id values->-1 means no one home 
	INT16 sDeadMercs[ NUMBER_OF_SQUADS ][ NUMBER_OF_SOLDIERS_PER_SQUAD ];

	// levels of publicly known noises
	INT8	gbPublicNoiseLevel[MAXTEAMS];

	UINT8		gubScreenCount;

	UINT16	usOldMeanWhileFlags;

	INT32		iPortraitNumber;

	INT16		sWorldSectorLocationOfFirstBattle;

	BOOLEAN	fUnReadMailFlag;
	BOOLEAN fNewMailFlag;
	BOOLEAN	fOldUnReadFlag;
	BOOLEAN	fOldNewMailFlag;

	BOOLEAN	fShowMilitia;

	BOOLEAN	fNewFilesInFileViewer;

	BOOLEAN	fLastBoxingMatchWonByPlayer;

	UINT32	uiUNUSED;

	BOOLEAN fSamSiteFound[ MAX_NUMBER_OF_SAMS ];

	UINT8		ubNumTerrorists;
	UINT8		ubCambriaMedicalObjects;

	BOOLEAN	fDisableTacticalPanelButtons;

	INT16		sSelMapX;
	INT16		sSelMapY;
	INT32		iCurrentMapSectorZ;

	UINT16	usHasPlayerSeenHelpScreenInCurrentScreen;
	BOOLEAN	fHideHelpInAllScreens;
	UINT8		ubBoxingMatchesWon;

	UINT8		ubBoxersRests;
	BOOLEAN	fBoxersResting;
	UINT8		ubDesertTemperature;
	UINT8		ubGlobalTemperature;

	INT16		sMercArriveSectorX;
	INT16		sMercArriveSectorY;

	BOOLEAN fCreatureMeanwhileScenePlayed;
	UINT8		ubPlayerNum;
	//New stuff for the Prebattle interface / autoresolve
	BOOLEAN fPersistantPBI;
	UINT8 ubEnemyEncounterCode;

	BOOLEAN ubExplicitEnemyEncounterCode;
	BOOLEAN fBlitBattleSectorLocator;
	UINT8 ubPBSectorX;
	UINT8 ubPBSectorY;

	UINT8 ubPBSectorZ;
	BOOLEAN fCantRetreatInPBI;
	BOOLEAN fExplosionQueueActive;
	UINT8	ubUnused[1];

	UINT32	uiMeanWhileFlags;

	INT16 bSelectedInfoChar;
	INT8 bHospitalPriceModifier;
	INT8 bUnused2[ 2 ];

	INT32 iHospitalTempBalance;
	INT32 iHospitalRefund;

	INT8	fPlayerTeamSawJoey;
	INT8	fMikeShouldSayHi;

	// HEADROCK HAM 3.6: New global variable that tracks money owed for facility use.
	INT32 iTotalOwedForFacilityOperationsToday;

	// HEADROCK HAM 3.6: Now saving Skyrider Cost Modifier variable;
	INT16 sSkyriderCostModifier;

	// HEADROCK HAM 3.6: New global variable indicating whether we owe cash for facility work.
	BOOLEAN fOutstandingFacilityDebt;

	// HEADROCK HAM 3.6: Global variable keeping track of Militia Upkeep Costs at last midnight.
	UINT32 uiTotalUpkeepForMilitia;
	
	UINT32 	sMercArrivalGridNo;

	// Runtime-selected JA25 state. Every host keeps one general-save schema so
	// campaign selection can no longer alter the bytes that follow this point.
	INT8		fMorrisShouldSayHi;
	BOOLEAN		fFirstTimeInGameHeliCrash;
	UINT32	sINITIALHELIGRIDNO[ 7 ];
	UINT32	sLOCATEGRIDNO;
	UINT32  sLOCATEGRIDNO2;
	UINT32  sJerryGridNo;
	
	BOOLEAN sJerryQuotes;
	BOOLEAN sInJerry;
	BOOLEAN sInGameHeliCrash;
	BOOLEAN sLaptopQuestEnabled;
	BOOLEAN sTEX_AND_JOHN;
	BOOLEAN sRandom_Manuel_Text;
	
	BOOLEAN sEVENT_ATTACK_INITIAL_SECTOR_IF_PLAYER_STILL_THERE_UB;
	BOOLEAN sHandleAddingEnemiesToTunnelMaps_UB;
	
	BOOLEAN sInGameHeli;
	BOOLEAN spJA2UB;
	
	BOOLEAN sfDeadMerc;
	
	UINT8 subEndDefaultSectorX;
	UINT8 subEndDefaultSectorY;
	UINT8 subEndDefaultSectorZ;
	
	BOOLEAN sTestUB;
	
	BOOLEAN sLaptopLinkInsurance;
	BOOLEAN sLaptopLinkFuneral;
	BOOLEAN sLaptopLinkBobby;
	
	BOOLEAN ubFiller2[255];
	UINT32 ubFiller3[255];
	INT8 ubFiller4[255];

	// Flugente: was mobile restriction, now it's just a filler
	UINT8		ubFiller1[256];

	BOOLEAN HiddenNames[500]; //legion by Jazz

	// anv: amount of hours to repair completion
	UINT8		ubHelicopterHoursToRepair;
	UINT8		ubHelicopterBasicRepairsSoFar;
	UINT8		ubHelicopterSeriousRepairsSoFar;
	UINT8		ubHelicopterHoverTime;
	UINT8		ubHelicopterTimeToFullRefuel;

	// Buggler: New global variable that tracks money earned for facility use.
	INT32 iTotalEarnedForFacilityOperationsToday;

	UINT8		filler2;	// Flugente: unused

	UINT8		ubFiller[265];		//This structure should be 1588 bytes

} GENERAL_SAVE_INFO;



UINT32 guiCurrentSaveGameVersion = SAVE_GAME_VERSION;

/////////////////////////////////////////////////////
//
// Global Variables
//
/////////////////////////////////////////////////////

//CHAR8		gsSaveGameNameWithPath[ 512 ];

CHAR8			gSaveDir[ MAX_PATH ];	// Snap: Initilized by InitSaveDir

UINT8			gubSaveGameLoc=0;

UINT32		guiScreenToGotoAfterLoadingSavedGame = 0;

extern		EmailPtr	pEmailList;
extern		BOOLEAN		gfHavePurchasedItemsFromTony;

/////////////////////////////////////////////////////
//
// Function Prototypes
//
/////////////////////////////////////////////////////

BOOLEAN		SaveMercProfiles( HWFILE hFile );
BOOLEAN		LoadSavedMercProfiles( HWFILE hwFile );

BOOLEAN		SaveSoldierStructure( HWFILE hFile );
BOOLEAN		LoadSoldierStructure( HWFILE hFile );

//BOOLEAN		SavePtrInfo( PTR *pData, UINT32 uiSizeOfObject, HWFILE hFile );
//BOOLEAN		LoadPtrInfo( PTR *pData, UINT32 uiSizeOfObject, HWFILE hFile );

BOOLEAN		SaveEmailToSavedGame( HWFILE hFile );
BOOLEAN		LoadEmailFromSavedGame( HWFILE hFile );

BOOLEAN		SaveTacticalStatusToSavedGame( HWFILE hFile );
BOOLEAN		LoadTacticalStatusFromSavedGame( HWFILE hFile );


BOOLEAN		SetMercsInsertionGridNo( );

BOOLEAN		LoadOppListInfoFromSavedGame( HWFILE hFile );
BOOLEAN		SaveOppListInfoToSavedGame( HWFILE hFile );

BOOLEAN		LoadGeneralInfo( HWFILE hFile );
BOOLEAN		SaveGeneralInfo( HWFILE hFile, UINT32 uiResumeScreen );
BOOLEAN		SavePreRandomNumbersToSaveGameFile( HWFILE hFile );
BOOLEAN		LoadPreRandomNumbersFromSaveGameFile( HWFILE hFile );

BOOLEAN SaveWatchedLocsToSavedGame( HWFILE hFile );
BOOLEAN LoadWatchedLocsFromSavedGame( HWFILE hFile );

BOOLEAN LoadMeanwhileDefsFromSaveGameFile( HWFILE hFile );
BOOLEAN SaveMeanwhileDefsFromSaveGameFile( HWFILE hFile );

void	PauseBeforeSaveGame( void );
void	UnPauseAfterSaveGame( void );
void	UpdateMercMercContractInfo();
void	HandleOldBobbyRMailOrders();
//ppp


#ifdef JA2BETAVERSION
	void			InitSaveGameFilePosition();
	void			InitLoadGameFilePosition();
	void			SaveGameFilePosition( INT32 iPos, STR pMsg );
	void			LoadGameFilePosition( INT32 iPos, STR pMsg );


	void WriteTempFileNameToFile( STR pFileName, UINT32 uiSizeOfFile, HWFILE hSaveFile );
	void InitShutDownMapTempFileTest( BOOLEAN fInit, STR pNameOfFile, UINT8 ubSaveGameID	);
#endif

#ifdef JA2BETAVERSION
	extern BOOLEAN ValidateSoldierInitLinks( UINT8 ubCode );
#endif
void ValidateStrategicGroups();

/////////////////////////////////////////////////////
//
// Functions
//
/////////////////////////////////////////////////////

//ADB
//Some notes on saving and loading functions:
//some of these classes are saved in 2 places, in the savegame and in the sector file
//when this happens, the class data saved to the sector file is not encrypted,
//while the savegame may or may not be, this is why there is a bool for save.

//to load from a sector, the data is first loaded in one fell swoop and put in a buffer
//then, each class's data is read from the buffer, so it needs a function that takes a buffer not a file
//this function can automatically assume it is reading non encrypted data
//the regular loading function may or may not be reading encrypted data
//but that is determined on a class by class basis

//when saving encrypted data there is only one new function,
//but there are 2 loading functions to support really old versions

//the encryption set is determined by the savegame header, so make sure
//that saving and loading are logically mirrors, or when changing
//savegame versions you'll try decrypting it differently

//some class's structure have changed.	for these, there is a conversion that needs to take place
//the savegame version is read and the data loaded accordingly, then converted
//load once, convert as many times as necessary

//when changing the structure of some class, check if it is someplace in
//LoadWorld, if it is, you've got to rebuild the maps

//if all that sounds compilcated, it is

extern int gLastLBEUniqueID;

BOOLEAN LBENODE::Load( HWFILE hFile )
{
	// Portable save-format v2 (savegame path; maps use Load(INT8**) below).
	SaveReader r(hFile);
	lbeClass       = r.u32();
	lbeIndex       = r.u16();
	ubID           = r.u16();
	ZipperFlag     = r.boolean();
	uniqueID       = r.i32();
	uiNodeChecksum = r.u32();
	if (uniqueID >= gLastLBEUniqueID) {
		//can happen because of the order things are saved and loaded,
		//when combined with copy assignment which makes a new LBENODE
		gLastLBEUniqueID = uniqueID + 1;
	}
	int size = r.i32();
	if (!r.good() || size < 0 || size >= 512) return FALSE;

	inv.resize(size);
	for (std::vector<OBJECTTYPE>::iterator iter = inv.begin(); iter != inv.end(); ++iter) {
		if (! iter->Load(hFile)) {
			return FALSE;
		}
	}
	return TRUE;
}

BOOLEAN	LBENODE::Load( INT8** hBuffer, float dMajorMapVersion, UINT8 ubMinorMapVersion )
{
	if (dMajorMapVersion >= 6.0 && ubMinorMapVersion > 26 ) {
		LOADDATA( this, *hBuffer, SIZEOF_LBENODE_POD );
		if (uniqueID >= gLastLBEUniqueID) {
			//can happen because of the order things are saved and loaded,
			//when combined with copy assignment which makes a new LBENODE
			gLastLBEUniqueID = uniqueID + 1;
		}
		int size;
		LOADDATA( &size, *hBuffer, sizeof(int) );
		if (size < 0 || size >= 512) return FALSE;   // reject a corrupt/oversized count (matches sibling loaders) before resize
		inv.resize(size);
		for (std::vector<OBJECTTYPE>::iterator iter = inv.begin(); iter != inv.end(); ++iter) {
			iter->Load(hBuffer, dMajorMapVersion, ubMinorMapVersion);
		}
	}
	else {
		AssertGE(guiCurrentSaveGameVersion, NIV_SAVEGAME_DATATYPE_CHANGE);
	}
	return TRUE;
}

BOOLEAN LBENODE::Save( HWFILE hFile, bool fSavingMap )
{
	int size = inv.size();

	if (fSavingMap)
	{
		// Map files keep the legacy raw-blob layout (read back via Load(INT8**)).
		UINT32 uiNumBytesWritten;
		if ( !FileWrite( hFile, this, SIZEOF_LBENODE_POD, &uiNumBytesWritten ) )
		{
			return(FALSE);
		}
		if ( !FileWrite( hFile, &size, sizeof(int), &uiNumBytesWritten ) )
		{
			return(FALSE);
		}
	}
	else
	{
		SaveWriter w(hFile);
		w.u32(lbeClass);
		w.u16(lbeIndex);
		w.u16(ubID);
		w.boolean(ZipperFlag);
		w.i32(uniqueID);
		w.u32(uiNodeChecksum);
		w.i32(size);
		if (!w.good()) return FALSE;
	}
	for (std::vector<OBJECTTYPE>::iterator iter = inv.begin(); iter != inv.end(); ++iter) {
		//we are not saving to a map, at least not yet
		if (! iter->Save(hFile, false)) {
			return FALSE;
		}
	}
	return TRUE;
}

static BOOLEAN LoadArmsDealerInventoryFromSavedGameFile( HWFILE hFile )
{
	UINT32	uiNumBytesRead;
	UINT8	ubArmsDealer;
	UINT16	usItemIndex;

	//Free all the dealers special inventory arrays
	ShutDownArmsDealers();

	if (guiCurrentSaveGameVersion >= NIV_SAVEGAME_DATATYPE_CHANGE)
	{
		int dealers = 0;
		if (!FileRead( hFile, &dealers, sizeof( int ), &uiNumBytesRead ))
		{
			return( FALSE );
		}

		// dealers is read straight from the save; a corrupt/forward-version value would
		// index gArmsDealersInventory (resized to NUM_ARMS_DEALERS) out of bounds below.
		if ( dealers < 0 || dealers > NUM_ARMS_DEALERS )
		{
			return( FALSE );
		}

		// Flugente: regardless of the number of dealers in the old save, we need this to have the proper size from now on
		gArmsDealersInventory.resize( NUM_ARMS_DEALERS );

		if ( guiCurrentSaveGameVersion >= NONPROFILE_MERCHANTS )
		{
			if ( !FileRead( hFile, gArmsDealerStatus, sizeof(gArmsDealerStatus), &uiNumBytesRead ) )
			{
				return(FALSE);
			}
		}
		else
		{
			// Flugente: as we increased the number of dealers, we can only read part of the array
			if ( !FileRead( hFile, gArmsDealerStatus, sizeof(ARMS_DEALER_STATUS) * 40, &uiNumBytesRead ) )
			{
				return(FALSE);
			}
		}

		//loop through all the dealers inventories
		for( ubArmsDealer=0; ubArmsDealer<dealers; ++ubArmsDealer )
		{
			int size = 0;
			if (!FileRead( hFile, &size, sizeof( int ), &uiNumBytesRead ))
			{
				return( FALSE );
			}

			if (size < 0 || size >= MAXITEMS) return( FALSE );   // reject a corrupt/oversized dealer-inventory count before resize
			gArmsDealersInventory[ubArmsDealer].resize(size);

			//loop through this dealer's individual items
			DealerItemList::iterator iterend = gArmsDealersInventory[ubArmsDealer].end( );
			for (DealerItemList::iterator iter = gArmsDealersInventory[ubArmsDealer].begin(); iter != iterend; ++iter )
			{
				if (! iter->Load(hFile) )
				{
					return FALSE;
				}

				//CHRISL: Because of the "100rnd" bug that Tony is experiencing, lets look at each item as we create it.  If the
				//	item is ammo, reset the bItemCondition value to equal the number of rounds.  Hopefully this will be unneccessary
				//	but for the time being, it may help to alleviate the "100rnd" bug.
				if(Item[iter->object.usItem].usItemClass == IC_AMMO)
				{
					// Flugente: this condition is unnecessary, as we afterwards make sure that iter->bItemCondition = iter->object[0]->data.ubShotsLeft anyway
					//This condition should catch any dealer ammo items that have both invalid bItemCondition and ubShotsLeft values.
					//	We'll only make bItemCondition valid at this point.  Let the next condition correct ubShotsLeft.
					/*if( iter->bItemCondition > Magazine[Item[iter->object.usItem].ubClassIndex].ubMagSize)
					{
						iter->bItemCondition = Magazine[Item[iter->object.usItem].ubClassIndex].ubMagSize;
					}*/

					//This condition should catch any dealer ammo items that have an invalid bItemCondition assuming ubShotsLeft is valid
					if(iter->bItemCondition != iter->object[0]->data.ubShotsLeft)
					{
						iter->bItemCondition = iter->object[0]->data.ubShotsLeft;
					}
				}
			}
		}
	}
	else
	{
		//the format has changed and needs to be updated
		OLD_ARMS_DEALER_STATUS_101 gOldArmsDealerStatus[NUM_ARMS_DEALERS];
		//OLD_DEALER_ITEM_HEADER_101 gOldArmsDealersInventory[NUM_ARMS_DEALERS][MAXITEMS];

		auto oldArmsDealersInventory =
			std::make_unique<OLD_DEALER_ITEM_HEADER_101[]>(
				NUM_ARMS_DEALERS * MAXITEMS);


		// Elgin was added to the dealers list in Game Version #54, enlarging these 2 tables...
		// Manny was added to the dealers list in Game Version #55, enlarging these 2 tables...
		bool fIncludesElgin = guiCurrentSaveGameVersion >= 54;
		bool fIncludesManny = guiCurrentSaveGameVersion >= 55;
		UINT32	uiDealersSaved;
		if (fIncludesElgin && fIncludesManny ){
			uiDealersSaved = NUM_ORIGINAL_ARMS_DEALERS;
		}
		else if ( !fIncludesElgin ) {
			// read 2 fewer element without Elgin or Manny in there...
			uiDealersSaved = NUM_ORIGINAL_ARMS_DEALERS - 2;
		}
		else {
			// read one fewer element without Elgin in there...
			uiDealersSaved = NUM_ORIGINAL_ARMS_DEALERS - 1;
		}
		gArmsDealersInventory.resize(uiDealersSaved);

		if (!FileRead( hFile, gOldArmsDealerStatus, uiDealersSaved * sizeof( OLD_ARMS_DEALER_STATUS_101 ), &uiNumBytesRead ))
		{
			return( FALSE );
		}
		if (!FileRead(hFile, oldArmsDealersInventory.get(),
			uiDealersSaved * sizeof(OLD_DEALER_ITEM_HEADER_101) * MAXITEMS,
			&uiNumBytesRead))
		{
			return( FALSE );
		}

		if ( !fIncludesElgin ) {
			// initialize Elgin now...
			InitializeOneArmsDealer(
				GetCampaignArmsDealerID(CampaignDealer::Elgin));
		}
		if ( !fIncludesManny ) {
			// initialize Manny now...
			InitializeOneArmsDealer(
				GetCampaignArmsDealerID(CampaignDealer::Manny));
		}

		OLD_DEALER_SPECIAL_ITEM_101 oldSpecial;
		DEALER_SPECIAL_ITEM loadedSpecial;
		//loop through all the dealers inventories
		for( ubArmsDealer=0; ubArmsDealer<uiDealersSaved; ++ubArmsDealer )
		{
			gArmsDealerStatus[ubArmsDealer] = gOldArmsDealerStatus[ubArmsDealer];

			//loop through this dealer's individual items
			for ( usItemIndex = 1; usItemIndex < gMAXITEMS_READ; ++usItemIndex )
			{
				//some things are much much better stored in status now
				OLD_DEALER_ITEM_HEADER_101& oldInventory =
					oldArmsDealersInventory[
						ubArmsDealer * MAXITEMS + usItemIndex];
				gArmsDealerStatus[ubArmsDealer].fPreviouslyEligible[usItemIndex] = oldInventory.fPreviouslyEligible;
				gArmsDealerStatus[ubArmsDealer].ubStrayAmmo[usItemIndex] = oldInventory.ubStrayAmmo;

				//if there are any perfect items, insert them immediately
				if (oldInventory.ubPerfectItems)
				{
					gArmsDealersInventory[ubArmsDealer].push_back(DEALER_SPECIAL_ITEM());
					DEALER_SPECIAL_ITEM* pPerfectItem = &gArmsDealersInventory[ubArmsDealer].back();
					CreateObjectForDealer(usItemIndex, 100, oldInventory.ubPerfectItems, &pPerfectItem->object);
					//cannot set to 100, could be ammo
					pPerfectItem->bItemCondition = pPerfectItem->object[0]->data.objectStatus;
				}

				//if there are any items on order, order them
				if (oldInventory.ubQtyOnOrder)
				{
					OrderDealerItems(ubArmsDealer, usItemIndex,
						oldInventory.ubQtyOnOrder,
						oldInventory.uiOrderArrivalTime);
				}

				//if there are any special elements allocated for this item, load them
				for ( int x = 0; x < oldInventory.ubElementsAlloced; ++x)
				{
					if (!FileRead( hFile, &oldSpecial, sizeof( OLD_DEALER_SPECIAL_ITEM_101 ), &uiNumBytesRead ))
					{
						return( FALSE );
					}
					//not all elements alloced are full, some are empty!
					//convert and add to arms dealer list (if applicable)
					loadedSpecial.ConvertFrom101(oldInventory, oldSpecial, ubArmsDealer, usItemIndex);
				}
			}
		}
	}

	// we need to refresh our selection at this point, as lua data may depend on campaign specifics
	HandlePossibleArmsDealerIntelRefresh( TRUE );

	return( TRUE );
}


BOOLEAN DEALER_SPECIAL_ITEM::Save(HWFILE hFile)
{
	SaveWriter w(hFile);
	w.i16(bItemCondition);
	w.u32(uiRepairDoneTime);
	w.u8 (ubOwnerProfileId);
	w.u32(uiOrderArrivalTime);
	w.u8 (ubQtyOnOrder);
	if (!w.good()) return FALSE;

	if ( !this->object.Save(hFile, FALSE) )
	{
		return FALSE;
	}
	return TRUE;
}

BOOLEAN DEALER_SPECIAL_ITEM::Load(HWFILE hFile)
{
	SaveReader r(hFile);
	bItemCondition    = r.i16();
	uiRepairDoneTime  = r.u32();
	ubOwnerProfileId  = r.u8();
	uiOrderArrivalTime= r.u32();
	ubQtyOnOrder      = r.u8();
	if (!r.good()) return FALSE;

	if ( !this->object.Load(hFile) )
	{
		return FALSE;
	}
	return TRUE;
}

static void SaveVec3( SaveWriter& w, const vector_3& v ) { w.f32(v.x); w.f32(v.y); w.f32(v.z); }
static void LoadVec3( SaveReader& r, vector_3& v ) { v.x = r.f32(); v.y = r.f32(); v.z = r.f32(); }

BOOLEAN REAL_OBJECT::Save(HWFILE hFile)
{
	SaveWriter w(hFile);
	w.boolean(fAllocated); w.boolean(fAlive); w.boolean(fApplyFriction);
	w.boolean(fColliding); w.boolean(fZOnRest); w.boolean(fVisible);
	w.boolean(fInWater); w.boolean(fTestObject); w.boolean(fTestEndedWithCollision);
	w.boolean(fTestPositionNotSet);
	w.f32(TestZTarget); w.f32(OneOverMass); w.f32(AppliedMu);
	SaveVec3(w, Position); SaveVec3(w, TestTargetPosition); SaveVec3(w, OldPosition);
	SaveVec3(w, Velocity); SaveVec3(w, OldVelocity); SaveVec3(w, InitialForce);
	SaveVec3(w, Force); SaveVec3(w, CollisionNormal); SaveVec3(w, CollisionVelocity);
	w.f32(CollisionElasticity);
	w.i32(sGridNo); w.i32(iID);
	// pNode/pShadow are runtime LEVELNODE pointers - never persisted; rebuilt on load.
	w.i16(sConsecutiveCollisions); w.i16(sConsecutiveZeroVelocityCollisions); w.i32(iOldCollisionCode);
	w.f32(dLifeLength); w.f32(dLifeSpan);
	w.boolean(fFirstTimeMoved);
	w.i32(sFirstGridNo);
	w.u16(ubOwner);
	w.u8(ubActionCode);
	w.u32(uiActionData);
	w.boolean(fDropItem);
	w.u32(uiNumTilesMoved);
	w.boolean(fCatchGood); w.boolean(fAttemptedCatch); w.boolean(fCatchAnimOn); w.boolean(fCatchCheckDone);
	w.boolean(fEndedWithCollisionPositionSet);
	SaveVec3(w, EndedWithCollisionPosition);
	w.boolean(fHaveHitGround); w.boolean(fPotentialForDebug);
	w.i32(sLevelNodeGridNo); w.i32(iSoundID);
	w.u16(ubLastTargetTakenDamage);
	w.u8(mpTeam);
	w.i32(mpRealObjectID);
	w.boolean(mpIsFromRemoteClient); w.boolean(mpHaveClientResult); w.boolean(mpWasDud);
	if (!w.good()) return FALSE;

	if ( !this->Obj.Save(hFile, FALSE) )
	{
		return FALSE;
	}
	return TRUE;
}

BOOLEAN REAL_OBJECT::Load(HWFILE hFile)
{
	SaveReader r(hFile);
	fAllocated = r.boolean(); fAlive = r.boolean(); fApplyFriction = r.boolean();
	fColliding = r.boolean(); fZOnRest = r.boolean(); fVisible = r.boolean();
	fInWater = r.boolean(); fTestObject = r.boolean(); fTestEndedWithCollision = r.boolean();
	fTestPositionNotSet = r.boolean();
	TestZTarget = r.f32(); OneOverMass = r.f32(); AppliedMu = r.f32();
	LoadVec3(r, Position); LoadVec3(r, TestTargetPosition); LoadVec3(r, OldPosition);
	LoadVec3(r, Velocity); LoadVec3(r, OldVelocity); LoadVec3(r, InitialForce);
	LoadVec3(r, Force); LoadVec3(r, CollisionNormal); LoadVec3(r, CollisionVelocity);
	CollisionElasticity = r.f32();
	sGridNo = r.i32(); iID = r.i32();
	pNode = NULL; pShadow = NULL; // runtime pointers - rebuilt by the physics update
	sConsecutiveCollisions = r.i16(); sConsecutiveZeroVelocityCollisions = r.i16(); iOldCollisionCode = r.i32();
	dLifeLength = r.f32(); dLifeSpan = r.f32();
	fFirstTimeMoved = r.boolean();
	sFirstGridNo = r.i32();
	ubOwner = r.u16();
	ubActionCode = r.u8();
	uiActionData = r.u32();
	fDropItem = r.boolean();
	uiNumTilesMoved = r.u32();
	fCatchGood = r.boolean(); fAttemptedCatch = r.boolean(); fCatchAnimOn = r.boolean(); fCatchCheckDone = r.boolean();
	fEndedWithCollisionPositionSet = r.boolean();
	LoadVec3(r, EndedWithCollisionPosition);
	fHaveHitGround = r.boolean(); fPotentialForDebug = r.boolean();
	sLevelNodeGridNo = r.i32(); iSoundID = r.i32();
	ubLastTargetTakenDamage = r.u16();
	mpTeam = r.u8();
	mpRealObjectID = r.i32();
	mpIsFromRemoteClient = r.boolean(); mpHaveClientResult = r.boolean(); mpWasDud = r.boolean();
	if (!r.good()) return FALSE;

	if ( !this->Obj.Load(hFile) )
	{
		return FALSE;
	}
	return TRUE;
}

BOOLEAN INVENTORY_IN_SLOT::Save(HWFILE hFile)
{
	SaveWriter w(hFile);
	w.boolean(fActive);
	w.i16(sItemIndex);
	w.u32(uiFlags);
	w.u8 (ubLocationOfObject);
	w.i16(bSlotIdInOtherLocation);
	w.u8 (ubIdOfMercWhoOwnsTheItem);
	w.u32(uiItemPrice);
	w.u32(uiRepairDoneTime);
	if (!w.good()) return FALSE;

	if ( !this->ItemObject.Save(hFile, FALSE) )
	{
		return FALSE;
	}
	return TRUE;
}

BOOLEAN INVENTORY_IN_SLOT::Load(HWFILE hFile)
{
	SaveReader r(hFile);
	fActive                = r.boolean();
	sItemIndex             = r.i16();
	uiFlags                = r.u32();
	ubLocationOfObject     = r.u8();
	bSlotIdInOtherLocation = r.i16();
	ubIdOfMercWhoOwnsTheItem = r.u8();
	uiItemPrice            = r.u32();
	uiRepairDoneTime       = r.u32();
	if (!r.good()) return FALSE;

	if ( !this->ItemObject.Load(hFile) )
	{
		return FALSE;
	}
	return TRUE;
}

BOOLEAN MERC_LEAVE_ITEM::Save(HWFILE hFile)
{
	if ( !this->object.Save(hFile, FALSE) )
	{
		return FALSE;
	}
	return TRUE;
}

BOOLEAN MERC_LEAVE_ITEM::Load(HWFILE hFile)
{
	// Portable save-format v2: the struct is just the embedded OBJECTTYPE.
	if ( !this->object.Load(hFile) )
	{
		return FALSE;
	}
	return TRUE;
}

BOOLEAN ITEM_CURSOR_SAVE_INFO::Load(HWFILE hFile)
{
	SaveReader r(hFile);
	ubSoldierID  = r.u16();
	ubInvSlot    = r.u8();
	fCursorActive= r.boolean();
	if (!r.good()) return FALSE;

	if ( !this->ItemPointerInfo.Load(hFile) )
	{
		return FALSE;
	}
	return TRUE;
}

BOOLEAN ITEM_CURSOR_SAVE_INFO::Save(HWFILE hFile)
{
	SaveWriter w(hFile);
	w.u16(ubSoldierID);
	w.u8 (ubInvSlot);
	w.boolean(fCursorActive);
	if (!w.good()) return FALSE;

	if ( !this->ItemPointerInfo.Save(hFile, FALSE) )
	{
		return FALSE;
	}
	return TRUE;
}

//dnl ch42 250909
// Platform-identical scalar fields shared by SOLDIERCREATE_STRUCT and its
// on-disk mirror MAPDISK_SOLDIERCREATE_STRUCT. name (CHAR16<->UINT16),
// pExistingSoldier (pointer) and the char-array palettes / sPatrolGrid are
// copied separately by the converters in Load/Save.
#define MAPDISK_SC_SCALARS(X) \
	X(fStatic) X(ubProfile) X(fPlayerMerc) X(fPlayerPlan) X(fCopyProfileItemsOver) \
	X(sSectorX) X(sSectorY) X(ubDirection) X(sInsertionGridNo) \
	X(bTeam) X(ubBodyType) X(bAttitude) X(bOrders) \
	X(bLifeMax) X(bLife) X(bAgility) X(bDexterity) X(bExpLevel) X(bMarksmanship) \
	X(bMedical) X(bMechanical) X(bExplosive) X(bLeadership) X(bStrength) X(bWisdom) \
	X(bMorale) X(bAIMorale) \
	X(bPatrolCnt) X(fVisible) X(ubSoldierClass) X(fOnRoof) X(bSectorZ) \
	X(fUseExistingSoldier) X(ubCivilianGroup) X(fKillSlotIfOwnerDies) X(ubScheduleID) \
	X(fUseGivenVehicle) X(bUseGivenVehicleID) X(fHasKeys)

BOOLEAN SOLDIERCREATE_STRUCT::Save(HWFILE hFile, bool fSavingMap, FLOAT dMajorMapVersion, UINT8 ubMinorMapVersion)
{
	if (fSavingMap)
	{
		// Map files keep the legacy on-disk layout. Vanilla maps use the
		// OLD_..._101 record; everything else uses the on-disk mirror with
		// 16-bit name + 4-byte pointer slot so 64-bit CHAR16/pointer widths
		// don't corrupt the format (symmetric with Load above).
		if(dMajorMapVersion == VANILLA_MAJOR_MAP_VERSION && ubMinorMapVersion == VANILLA_MINOR_MAP_VERSION)
		{
			OLD_SOLDIERCREATE_STRUCT_101 OldSoldierCreateStruct;
			OldSoldierCreateStruct = *this;
			UINT32 uiBytesWritten = 0;
			FileWrite(hFile, &OldSoldierCreateStruct, SIZEOF_OLD_SOLDIERCREATE_STRUCT_101_POD, &uiBytesWritten);
			return (uiBytesWritten == SIZEOF_OLD_SOLDIERCREATE_STRUCT_101_POD) ? TRUE : FALSE;
		}
		MAPDISK_SOLDIERCREATE_STRUCT disk;
		memset(&disk, 0, sizeof(disk));
		#define X(f) disk.f = this->f;
		MAPDISK_SC_SCALARS(X)
		#undef X
		memcpy(disk.HeadPal,  this->HeadPal,  sizeof(disk.HeadPal));
		memcpy(disk.PantsPal, this->PantsPal, sizeof(disk.PantsPal));
		memcpy(disk.VestPal,  this->VestPal,  sizeof(disk.VestPal));
		memcpy(disk.SkinPal,  this->SkinPal,  sizeof(disk.SkinPal));
		memcpy(disk.MiscPal,  this->MiscPal,  sizeof(disk.MiscPal));
		for(int i=0; i<MAXPATROLGRIDS; ++i) disk.sPatrolGrid[i] = this->sPatrolGrid[i];
		for(int i=0; i<10; ++i) disk.name[i] = (UINT16)this->name[i];
		disk.pExistingSoldier = 0;
		UINT32 uiBytesWritten = 0;
		FileWrite(hFile, &disk, SIZEOF_MAPDISK_SOLDIERCREATE_STRUCT_POD, &uiBytesWritten);
		if(uiBytesWritten == SIZEOF_MAPDISK_SOLDIERCREATE_STRUCT_POD)
		{
			if(Inv.Save(hFile, fSavingMap))
				return(TRUE);
		}
		return(FALSE);
	}

	// Portable save-format v2 (savegame path).
	SaveWriter w(hFile);
	w.boolean(fStatic);
	w.u8 (ubProfile);
	w.boolean(fPlayerMerc); w.boolean(fPlayerPlan); w.boolean(fCopyProfileItemsOver);
	w.i16(sSectorX); w.i16(sSectorY);
	w.u8 (ubDirection);
	w.i32(sInsertionGridNo);
	w.i8 (bTeam); w.i8(ubBodyType);
	w.i8 (bAttitude); w.i8(bOrders);
	w.i8 (bLifeMax); w.i8(bLife); w.i8(bAgility); w.i8(bDexterity); w.i8(bExpLevel);
	w.i8 (bMarksmanship); w.i8(bMedical); w.i8(bMechanical); w.i8(bExplosive);
	w.i8 (bLeadership); w.i8(bStrength); w.i8(bWisdom); w.i8(bMorale); w.i8(bAIMorale);
	w.str8(HeadPal, 30); w.str8(PantsPal, 30); w.str8(VestPal, 30); w.str8(SkinPal, 30); w.str8(MiscPal, 30);
	for (int i = 0; i < MAXPATROLGRIDS; ++i) w.i32(sPatrolGrid[i]);
	w.i8 (bPatrolCnt);
	w.boolean(fVisible);
	w.wstr(name, 10);
	w.u8 (ubSoldierClass);
	w.boolean(fOnRoof);
	w.i8 (bSectorZ);
	// pExistingSoldier is a runtime pointer - not persisted (NULL on load).
	w.boolean(fUseExistingSoldier);
	w.u8 (ubCivilianGroup);
	w.boolean(fKillSlotIfOwnerDies);
	w.u8 (ubScheduleID);
	w.boolean(fUseGivenVehicle);
	w.i8 (bUseGivenVehicleID);
	w.boolean(fHasKeys);
	if (!w.good()) return FALSE;

	return Inv.Save(hFile, FALSE) ? TRUE : FALSE;
}

BOOLEAN SOLDIERCREATE_STRUCT::Load(INT8 **hBuffer, FLOAT dMajorMapVersion, UINT8 ubMinorMapVersion)
{
	if(dMajorMapVersion >= 6.0 && ubMinorMapVersion > 26)
	{
		if(dMajorMapVersion < 7.0)
		{
			_OLD_SOLDIERCREATE_STRUCT OldSoldierCreateStruct;
			LOADDATA(&OldSoldierCreateStruct, *hBuffer, _OLD_SIZEOF_SOLDIERCREATE_STRUCT_POD);
			*this = OldSoldierCreateStruct;
		}
		else
		{
			// Read the on-disk mirror (16-bit name, 4-byte pointer slot) and
			// widen into the in-memory struct. A raw blob LOADDATA into `this`
			// scrambled every field after `name` on 64-bit/non-Windows builds
			// (CHAR16 is 4 bytes, the pointer 8), which lost editor-placed
			// NPCs. The on-disk map format is unchanged.
			MAPDISK_SOLDIERCREATE_STRUCT disk;
			LOADDATA(&disk, *hBuffer, SIZEOF_MAPDISK_SOLDIERCREATE_STRUCT_POD);
			#define X(f) this->f = disk.f;
			MAPDISK_SC_SCALARS(X)
			#undef X
			memcpy(this->HeadPal,  disk.HeadPal,  sizeof(this->HeadPal));
			memcpy(this->PantsPal, disk.PantsPal, sizeof(this->PantsPal));
			memcpy(this->VestPal,  disk.VestPal,  sizeof(this->VestPal));
			memcpy(this->SkinPal,  disk.SkinPal,  sizeof(this->SkinPal));
			memcpy(this->MiscPal,  disk.MiscPal,  sizeof(this->MiscPal));
			for(int i=0; i<MAXPATROLGRIDS; ++i) this->sPatrolGrid[i] = disk.sPatrolGrid[i];
			for(int i=0; i<10; ++i) this->name[i] = (CHAR16)disk.name[i];
			this->pExistingSoldier = NULL;
		}
		this->Inv.Load(hBuffer, dMajorMapVersion, ubMinorMapVersion);
	}
	else 
	{
		//ADB checksum was not saved under these circumstances!
		OLD_SOLDIERCREATE_STRUCT_101 OldSavedSoldierInfo101;
		LOADDATA(&OldSavedSoldierInfo101, *hBuffer, SIZEOF_OLD_SOLDIERCREATE_STRUCT_101_POD);
		OldSavedSoldierInfo101.CopyOldInventoryToNew();
		*this = OldSavedSoldierInfo101;
	}
	return(TRUE);
}

BOOLEAN SOLDIERCREATE_STRUCT::Load(HWFILE hFile, int versionToLoad, bool loadChecksum)
{
	UINT32 uiNumBytesRead;

	//ADB need to overwrite guiCurrentSaveGameVersion so that the other things loaded (like inv) are loaded ok
	int tempVersion = guiCurrentSaveGameVersion;
	guiCurrentSaveGameVersion = versionToLoad;

	//if we are at the most current version, then fine
	if ( guiCurrentSaveGameVersion >= NIV_SAVEGAME_DATATYPE_CHANGE)
	{
		// Portable save-format v2 (savegame path).
		SaveReader r(hFile);
		fStatic               = r.boolean();
		ubProfile             = r.u8();
		fPlayerMerc           = r.boolean(); fPlayerPlan = r.boolean(); fCopyProfileItemsOver = r.boolean();
		sSectorX              = r.i16(); sSectorY = r.i16();
		ubDirection           = r.u8();
		sInsertionGridNo      = r.i32();
		bTeam                 = r.i8(); ubBodyType = r.i8();
		bAttitude             = r.i8(); bOrders = r.i8();
		bLifeMax              = r.i8(); bLife = r.i8(); bAgility = r.i8(); bDexterity = r.i8(); bExpLevel = r.i8();
		bMarksmanship         = r.i8(); bMedical = r.i8(); bMechanical = r.i8(); bExplosive = r.i8();
		bLeadership           = r.i8(); bStrength = r.i8(); bWisdom = r.i8(); bMorale = r.i8(); bAIMorale = r.i8();
		r.str8(HeadPal, 30); r.str8(PantsPal, 30); r.str8(VestPal, 30); r.str8(SkinPal, 30); r.str8(MiscPal, 30);
		for (int i = 0; i < MAXPATROLGRIDS; ++i) sPatrolGrid[i] = r.i32();
		bPatrolCnt            = r.i8();
		fVisible              = r.boolean();
		r.wstr(name, 10);
		ubSoldierClass        = r.u8();
		fOnRoof               = r.boolean();
		bSectorZ              = r.i8();
		pExistingSoldier      = NULL; // runtime pointer - not persisted
		fUseExistingSoldier   = r.boolean();
		ubCivilianGroup       = r.u8();
		fKillSlotIfOwnerDies  = r.boolean();
		ubScheduleID          = r.u8();
		fUseGivenVehicle      = r.boolean();
		bUseGivenVehicleID    = r.i8();
		fHasKeys              = r.boolean();
		if (!r.good())
		{
			guiCurrentSaveGameVersion = tempVersion;
			return(FALSE);
		}

		//load the OO inventory
		if ( !this->Inv.Load(hFile) )
		{
			guiCurrentSaveGameVersion = tempVersion;
			return(FALSE);
		}
	}
	else
	{
		OLD_SOLDIERCREATE_STRUCT_101 OldSavedSoldierInfo101;
		//we are loading an older version (only load once, so use "else if")
		//first load the data based on what version was stored
		if ( guiCurrentSaveGameVersion < NIV_SAVEGAME_DATATYPE_CHANGE )
		{
			if ( !FileRead( hFile, &OldSavedSoldierInfo101, SIZEOF_OLD_SOLDIERCREATE_STRUCT_101_POD, &uiNumBytesRead ) )
			{
				guiCurrentSaveGameVersion = tempVersion;
				return FALSE;
			}
		}
		/*
		else if ( guiCurrentSaveGameVersion < SECOND_SAVEGAME_DATATYPE_CHANGE )
			OldSavedSoldierInfo999.initialize();
			FileRead( hFile, &OldSavedSoldierInfo999, SIZEOF_OLD_SOLDIERCREATE_STRUCT_999_POD, &uiNumBytesRead );
		*/

		//now we have the data that needs to be converted (keep on converting up, so use "if")
		if ( guiCurrentSaveGameVersion < NIV_SAVEGAME_DATATYPE_CHANGE )
		{
			OldSavedSoldierInfo101.CopyOldInventoryToNew();
			*this = OldSavedSoldierInfo101;
			//OldSavedSoldierInfo999 = OldSavedSoldierInfo101;
		}
		//change this when changing the file version again
		/*
		if ( guiCurrentSaveGameVersion < SECOND_SAVEGAME_DATATYPE_CHANGE )
		{
			*this = OldSavedSoldierInfo999;
		}
		*/


		//ADB need to make sure we are loading the checksum only if the older version saved it
		if (loadChecksum == true) {
#ifdef JA2TESTVERSION
			CHAR8		zReason[256];
#endif

			UINT16 usCheckSum;
			FileRead( hFile, &usCheckSum, 2, &uiNumBytesRead );
			if( uiNumBytesRead != 2 )
			{
				#ifdef JA2TESTVERSION
					sprintf( zReason, "Load SoldierCreateStruct -- EOF while reading usCheckSum.	KM"	);
					AssertMsg( 0, zReason );
				#endif
				guiCurrentSaveGameVersion = tempVersion;
				return FALSE;
			}
			//ADB screw checksums, they suck
			/*
			//verify the checksum equation (anti-hack) -- see save 
			UINT16 usFileCheckSum = GetChecksum();
			if( usCheckSum != usFileCheckSum )
			{	//Hacker has modified the stats on the enemy placements.
				#ifdef JA2TESTVERSION
					sprintf( zReason, "EnemySoldier -- checksum for placement %d failed.	KM", usFileCheckSum );
					AssertMsg( 0, zReason );
				#endif
				guiCurrentSaveGameVersion = tempVersion;
				return FALSE;
			}
			*/
		}
	}

	guiCurrentSaveGameVersion = tempVersion;
	return TRUE;
}

// WANNE - BMP: DONE!
// Changed by ADB, rev 1513
// --- Portable (save-format v2) field lists, shared by save and load. ---
// One field list per struct, visited by SaveFieldWriter or SaveFieldReader,
// so the on-disk order can never drift between saving and loading.
template<class Ar> static void XferRecords( Ar& ar, STRUCT_Records& r )
{
	ar.u16(r.usKillsElites);   ar.u16(r.usKillsRegulars); ar.u16(r.usKillsAdmins);
	ar.u16(r.usKillsHostiles); ar.u16(r.usKillsCreatures);ar.u16(r.usKillsZombies);
	ar.u16(r.usKillsTanks);    ar.u16(r.usKillsOthers);
	ar.u16(r.usAssistsMercs);  ar.u16(r.usAssistsMilitia);ar.u16(r.usAssistsOthers);
	ar.u16(r.usShotsFired);    ar.u16(r.usMissilesLaunched);ar.u16(r.usGrenadesThrown);
	ar.u16(r.usKnivesThrown);  ar.u16(r.usBladeAttacks);  ar.u16(r.usHtHAttacks);
	ar.u16(r.usShotsHit);
	ar.u16(r.usBattlesTactical);ar.u16(r.usBattlesAutoresolve);ar.u16(r.usBattlesRetreated);
	ar.u16(r.usAmbushesExperienced);ar.u16(r.usLargestBattleFought);
	ar.u16(r.usTimesWoundedShot);ar.u16(r.usTimesWoundedStabbed);ar.u16(r.usTimesWoundedPunched);
	ar.u16(r.usTimesWoundedBlasted);ar.u16(r.usTimesStatDamaged);ar.u16(r.usTimesSurgeryUndergoed);
	ar.u16(r.usFacilityAccidents);
	ar.u16(r.usLocksPicked);   ar.u16(r.usLocksBreached); ar.u16(r.usTrapsRemoved);
	ar.u16(r.usExpDetonated);  ar.u16(r.usItemsRepaired); ar.u16(r.usItemsCombined);
	ar.u16(r.usItemsStolen);   ar.u16(r.usMercsBandaged);ar.u16(r.usSurgeriesMade);
	ar.u16(r.usMilitiaTrained);ar.u16(r.usNPCsDiscovered);ar.u16(r.usSectorsDiscovered);
	ar.u8 (r.ubQuestsHandled);
	ar.u16(r.usInterrogations);ar.u32(r.usDamageTaken);   ar.u32(r.usDamageDealt);
	ar.u16(r.usTimesInfected); ar.u16(r.zFiller7);        ar.u32(r.usPointsHealed);
}

template<class Ar> static void XferMercProfile( Ar& ar, MERCPROFILESTRUCT& p )
{
	int i, j;
	ar.wstr(p.zName, NAME_LENGTH);
	ar.wstr(p.zNickname, NICKNAME_LENGTH);
	ar.u32(p.uiAttnSound); ar.u32(p.uiCurseSound); ar.u32(p.uiDieSound); ar.u32(p.uiGoodSound);
	ar.u32(p.uiGruntSound); ar.u32(p.uiGrunt2Sound); ar.u32(p.uiOkSound);
	ar.u8 (p.ubFaceIndex);
	ar.str8(p.PANTS, sizeof(p.PANTS)); ar.str8(p.VEST, sizeof(p.VEST));
	ar.str8(p.SKIN, sizeof(p.SKIN));   ar.str8(p.HAIR, sizeof(p.HAIR));
	ar.i8 (p.bSex); ar.i8(p.bArmourAttractiveness); ar.u8(p.ubMiscFlags2);
	ar.boolean(p.fRegresses);
	ar.u8 (p.ubMiscFlags); ar.u8(p.bSexist); ar.u8(p.bLearnToHate);
	ar.i8 (p.bStealRate); ar.i8(p.bVocalVolume); ar.u8(p.ubQuoteRecord); ar.i8(p.bDeathRate); ar.i8(p.bScientific);
	ar.i16(p.sExpLevelGain); ar.i16(p.sLifeGain); ar.i16(p.sAgilityGain); ar.i16(p.sDexterityGain);
	ar.i16(p.sWisdomGain); ar.i16(p.sMarksmanshipGain); ar.i16(p.sMedicalGain); ar.i16(p.sMechanicGain);
	ar.i16(p.sExplosivesGain);
	ar.u8 (p.ubBodyType); ar.i8(p.bMedical);
	ar.u16(p.usEyesX); ar.u16(p.usEyesY); ar.u16(p.usMouthX); ar.u16(p.usMouthY);
	ar.u32(p.uiEyeDelay); ar.u32(p.uiMouthDelay); ar.u32(p.uiBlinkFrequency); ar.u32(p.uiExpressionFrequency);
	ar.u16(p.sSectorX); ar.u16(p.sSectorY);
	ar.u32(p.uiDayBecomesAvailable);
	ar.i8 (p.bStrength); ar.i8(p.bLifeMax); ar.i8(p.bExpLevelDelta); ar.i8(p.bLifeDelta);
	ar.i8 (p.bAgilityDelta); ar.i8(p.bDexterityDelta); ar.i8(p.bWisdomDelta); ar.i8(p.bMarksmanshipDelta);
	ar.i8 (p.bMedicalDelta); ar.i8(p.bMechanicDelta); ar.i8(p.bExplosivesDelta); ar.i8(p.bStrengthDelta);
	ar.i8 (p.bLeadershipDelta);
	ar.u16(p.usTotalDaysServed);
	ar.i16(p.sLeadershipGain); ar.i16(p.sStrengthGain);
	ar.u32(p.uiBodyTypeSubFlags);
	ar.i16(p.sSalary); ar.i8(p.bLife); ar.i8(p.bDexterity); ar.i8(p.bDisability);
	for (i = 0; i < 30; ++i) ar.i8(p.bSkillTraits[i]);
	ar.i8 (p.bReputationTolerance); ar.i8(p.bExplosive); ar.i8(p.bLeadership);
	for (i = 0; i < 5; ++i) ar.u8(p.bBuddy[i]);
	for (i = 0; i < 5; ++i) ar.u8(p.bHated[i]);
	ar.i8 (p.bExpLevel); ar.i8(p.bMarksmanship); ar.u8(p.bMinService); ar.i8(p.bWisdom);
	ar.u8 (p.bResigned); ar.u8(p.bActive);
	for (i = 0; i < 4; ++i) ar.u16(p.usApproachFactor[i]);
	ar.i8 (p.bMainGunAttractiveness); ar.i8(p.bAgility);
	ar.boolean(p.fUseProfileInsertionInfo);
	ar.i16(p._old_sGridNo); ar.u8(p.ubQuoteActionID); ar.i8(p.bMechanical); ar.u8(p.ubInvUndroppable);
	for (i = 0; i < 2; ++i) ar.u16(p.usRoomRangeStart[i]);
	for (i = 0; i < 20; ++i) ar.i8(p.bMercTownReputation[i]);
	for (i = 0; i < 12; ++i) ar.u16(p.usStatChangeChances[i]);
	for (i = 0; i < 12; ++i) ar.u16(p.usStatChangeSuccesses[i]);
	ar.u8 (p.ubStrategicInsertionCode);
	for (i = 0; i < 2; ++i) ar.u16(p.usRoomRangeEnd[i]);
	ar.u8 (p.ubLastQuoteSaid);
	ar.i8 (p.bRace); ar.i8(p.bNationality); ar.i8(p.bAppearance); ar.i8(p.bAppearanceCareLevel);
	ar.i8 (p.bRefinement); ar.i8(p.bRefinementCareLevel); ar.i8(p.bHatedNationality);
	ar.i8 (p.bHatedNationalityCareLevel); ar.i8(p.bRacist);
	ar.u32(p.uiWeeklySalary); ar.u32(p.uiBiWeeklySalary);
	ar.i8 (p.bMedicalDeposit); ar.i8(p.bAttitude); ar.i8(p.bCharacterTrait); ar.i8(p.bBaseMorale);
	ar.u16(p.sMedicalDepositAmount);
	ar.u8 (p.bLearnToLike);
	for (i = 0; i < 4; ++i) ar.u8(p.ubApproachVal[i]);
	for (i = 0; i < 3; ++i) for (j = 0; j < 4; ++j) ar.u8(p.ubApproachMod[i][j]);
	ar.i8 (p.bTown); ar.i8(p.bTownAttachment); ar.u16(p.usOptionalGearCost);
	for (i = 0; i < NUMBER_OF_OPINIONS; ++i) ar.i8(p.bMercOpinion[i]);
	ar.i8 (p.bApproached); ar.i8(p.bMercStatus);
	for (i = 0; i < 5; ++i) ar.i8(p.bHatedTime[i]);
	ar.i8 (p.bLearnToLikeTime); ar.i8(p.bLearnToHateTime);
	for (i = 0; i < 5; ++i) ar.i8(p.bHatedCount[i]);
	ar.i8 (p.bLearnToLikeCount); ar.i8(p.bLearnToHateCount);
	ar.u8 (p.ubLastDateSpokenTo); ar.u8(p.bLastQuoteSaidWasSpecial); ar.i8(p.bSectorZ);
	ar.u32(p.usStrategicInsertionData);
	ar.i8 (p.bFriendlyOrDirectDefaultResponseUsedRecently);
	ar.i8 (p.bRecruitDefaultResponseUsedRecently);
	ar.i8 (p.bThreatenDefaultResponseUsedRecently);
	ar.i8 (p.bNPCData);
	ar.i32(p.iBalance); ar.i16(p.sTrueSalary);
	ar.u8 (p.ubCivilianGroup); ar.u8(p.ubNeedForSleep); ar.u32(p.uiMoney); ar.i8(p.bNPCData2);
	ar.u8 (p.ubMiscFlags3); ar.u8(p.ubDaysOfMoraleHangover); ar.u8(p.ubNumTimesDrugUseInLifetime);
	ar.u32(p.uiPrecedentQuoteSaid); ar.u32(p.uiProfileChecksum);
	ar.i16(p._old_sPreCombatGridNo); ar.u8(p.ubTimeTillNextHatedComplaint); ar.u8(p.ubSuspiciousDeath);
	ar.i32(p.iMercMercContractLength); ar.u32(p.uiTotalCostToDate);
	ar.i32(p.sGridNo); ar.i32(p.sPreCombatGridNo);

	// --- post-POD (object/vector) fields, matching the legacy save order ---
	INT32 invSize = (INT32)p.inv.size();
	ar.i32(invSize);
	if (Ar::isLoading) { p.inv.resize(invSize); p.bInvStatus.resize(invSize); p.bInvNumber.resize(invSize); }
	for (INT32 x = 0; x < invSize; ++x) {
		ar.i32(p.inv[x]); ar.i32(p.bInvStatus[x]); ar.i32(p.bInvNumber[x]);
	}
	XferRecords(ar, p.records);
	ar.u16(p.usBackground);
	ar.u8 (p.ubSnitchExposedCooldown);
	for (i = 0; i < NUM_PROFILES; ++i)
		for (j = 0; j < OPINION_FLAGMASKS_NUMBER; ++j)
			ar.u32(p.usDynamicOpinionFlagmask[i][j]);
	for (i = 0; i < NUM_PROFILES; ++i) ar.i8(p.sDynamicOpinionLongTerm[i]);
	ar.u32(p.usVoiceIndex);
	ar.u32(p.Type);
	ar.i16(p.bGrowthModifierLife);        ar.i16(p.bGrowthModifierStrength);
	ar.i16(p.bGrowthModifierAgility);     ar.i16(p.bGrowthModifierDexterity);
	ar.i16(p.bGrowthModifierWisdom);      ar.i16(p.bGrowthModifierMarksmanship);
	ar.i16(p.bGrowthModifierExplosive);   ar.i16(p.bGrowthModifierLeadership);
	ar.i16(p.bGrowthModifierMedical);     ar.i16(p.bGrowthModifierMechanical);
	ar.i16(p.bGrowthModifierExpLevel);
}

//BOOLEAN MERCPROFILESTRUCT::Load(HWFILE hFile, bool forceLoadOldVersion)
BOOLEAN MERCPROFILESTRUCT::Load(HWFILE hFile, bool forceLoadOldVersion, bool forceLoadOldEncryption, bool wasSavedWithEncryption)
{
	UINT32	uiNumBytesRead;
	this->initialize();

	//if we are at the most current version, then fine
	if ( guiCurrentSaveGameVersion >= NIV_SAVEGAME_DATATYPE_CHANGE && forceLoadOldVersion == false)
	{
		// Portable save-format v2 (savegame path). The legacy/encrypted
		// Prof.dat path is the else branch below (forceLoadOldVersion).
		SaveReader rd(hFile);
		SaveFieldReader ar(rd);
		XferMercProfile(ar, *this);
		if (!rd.good())
			return(FALSE);

		if ( this->uiProfileChecksum != this->GetChecksum() )
		{
			return( FALSE );
		}
	}
	else
	{
		//we are loading an older version (only load once, so use "else if")
		//first load the data based on what version was stored
		if ( guiCurrentSaveGameVersion < NIV_SAVEGAME_DATATYPE_CHANGE || forceLoadOldVersion == true)
		{
			OLD_MERCPROFILESTRUCT_101 old;
			typedef BOOLEAN (*functionPtr) ( HWFILE hFile, PTR pDest, UINT32 uiBytesToRead, UINT32 *puiBytesRead );
			functionPtr pLoadingFunction;
			// Changed by ADB, rev 1513
			//if ( guiCurrentSaveGameVersion < 87 || forceLoadOldVersion == true)
			if (wasSavedWithEncryption == false) {
				pLoadingFunction = &FileRead;
			}
			else if ( guiCurrentSaveGameVersion < 87 || forceLoadOldEncryption == true)
			{
				pLoadingFunction = &JA2EncryptedFileRead;
			}
			else
			{
				pLoadingFunction = &NewJA2EncryptedFileRead;
			}

			if ( !(*pLoadingFunction)( hFile, &old, SIZEOF_OLD_MERCPROFILESTRUCT_101_POD, &uiNumBytesRead ) )
			{
				return(FALSE);
			}
			*this = old;
		}
		//skip checksum
	}
	return TRUE;
}

BOOLEAN MERCPROFILESTRUCT::Save(HWFILE hFile)
{
	// Portable save-format v2: one shared field list (XferMercProfile) drives
	// both save and load, so the on-disk order can never drift between them.
	this->uiProfileChecksum = this->GetChecksum();
	SaveWriter wr(hFile);
	SaveFieldWriter ar(wr);
	XferMercProfile(ar, *this);
	return wr.good() ? TRUE : FALSE;
}

// --- Portable (save-format v2) field lists for TacticalActor + its sub-structs.
// One templated list per struct, visited by SaveFieldWriter or SaveFieldReader
// so save and load can never drift. Runtime pointers use ar.ptr() (written as
// nothing, cleared to NULL on load; the game re-derives them via runtime-state
// reset and palette/world rebuild). SoldierID is serialized through
// its public UINT16 member `.i`.
template<class Ar> static void XferAIData( Ar& ar, TacticalActor& soldier )
{
	SoldierAiPlanningComponent& planning = soldier.aiPlanning();
	SoldierAiBehaviorComponent& behavior = soldier.aiBehavior();
	SoldierAiCommunicationComponent& communication = soldier.aiCommunication();
	SoldierMoraleComponent& morale = soldier.morale();
	SoldierAwarenessComponent& awareness = soldier.awareness();
	SoldierPerceptionComponent& perception = soldier.perception();
	SoldierPositionComponent& position = soldier.position();
	SoldierTurnStateComponent& turnState = soldier.turnState();
	SoldierCombatResultComponent& combatResult = soldier.combatResult();
	SoldierPendingActionComponent& pendingAction = soldier.pendingAction();
	SoldierSuppressionComponent& suppression = soldier.suppression();
	int i;
	for (i = 0; i < MAX_NUM_SOLDIERS; ++i) ar.i8(awareness.opponentKnowledge()[i]);
	ar.i8(planning.lastAction()); ar.i8(planning.action()); ar.i32(planning.actionData());
	ar.i8(planning.nextAction()); ar.i32(planning.nextActionData());
	ar.i8(planning.actionInProgress()); ar.i8(behavior.alertStatus()); ar.i8(awareness.opponentCount()); ar.i8(behavior.neutral());
	ar.i8(behavior.newSituation()); ar.i8(planning.nextTargetLevel()); ar.i8(behavior.orders()); ar.i8(behavior.attitude());
	ar.i8(suppression.underFire()); ar.i8(suppression.shock()); ar.i8(behavior.underEscort()); ar.i8(behavior.bypassToGreen());
	ar.u8(communication.lastMercToRadio());
	ar.i8(planning.dominantDirection()); ar.i8(planning.patrolCount()); ar.i8(planning.nextPatrolPoint());
	for (i = 0; i < MAXPATROLGRIDS; ++i) ar.i32(planning.patrolGrid()[i]);
	ar.i32(perception.noiseGrid()); ar.u8(perception.noiseVolume()); ar.i8(combatResult.lastAttackHit()); ar.u16(perception.xraySource().i);
	ar.f32(position.animationHeightAdjustment());
	ar.i8(morale.morale()); ar.i8(morale.teamModifier()); ar.i8(morale.tacticalModifier());
	ar.i8(morale.strategicModifier()); ar.i8(morale.aiMorale());
	ar.u8(pendingAction.action()); ar.u8(pendingAction.animationCount());
	ar.u32(pendingAction.primaryData()); ar.i32(pendingAction.secondaryData()); ar.i8(pendingAction.tertiaryData());
	ar.i8(pendingAction.doorHandleCode()); ar.u32(pendingAction.quaternaryData());
	ar.i8(turnState.interruptDuelPoints()); ar.i8(turnState.passedLastInterrupt()); ar.i16(turnState.interruptStartActionPoints());
	ar.i8(turnState.moved()); ar.i8(behavior.hunting()); ar.u8(communication.lastCall());
	ar.u16(communication.caller().i); ar.i32(communication.callerGrid()); ar.u8(communication.callPriority()); ar.i8(communication.callActedUpon());
	ar.i8(morale.frenzied()); ar.i8(perception.normalSmell()); ar.i8(perception.monsterSmell()); ar.i8(behavior.mobility());
	ar.i8(behavior.realtimeCombat()); ar.i8(behavior.flags()); ar.i16(planning.aimTime()); ar.i8(planning.shownAimTime());
	for (i = 0; i < MAX_NUM_SOLDIERS; ++i) ar.u8(turnState.interruptCounters()[i]);
}

template<class Ar> static void XferFlags( Ar& ar, TacticalActor& soldier )
{
	SoldierCollapseComponent& collapseState = soldier.collapseState();
	SoldierDeploymentComponent& deployment = soldier.deployment();
	SoldierDialogueComponent& dialogue = soldier.dialogue();
	SoldierEmploymentComponent& employment = soldier.employment();
	SoldierAssignmentComponent& assignment = soldier.assignment();
	SoldierInventory& inventory = soldier.inventory();
	SoldierStatusComponent& status = soldier.status();
	SoldierMovementComponent& movement = soldier.movement();
	SoldierReplicationComponent& replication = soldier.replication();
	SoldierAiPlanningComponent& aiPlanning = soldier.aiPlanning();
	SoldierConditionComponent& condition = soldier.condition();
	SoldierTargetingComponent& targeting = soldier.targeting();
	SoldierFireControlComponent& fireControl = soldier.fireControl();
	SoldierSuppressionComponent& suppression = soldier.suppression();
	SoldierDamageDisplayComponent& damageDisplay = soldier.damageDisplay();
	SoldierRenderStateComponent& renderState = soldier.renderState();
	SoldierUiPresentationComponent& uiPresentation = soldier.uiPresentation();
	SoldierAnimationIntentComponent& animationIntent = soldier.animationIntent();
	SoldierAnimationActivityComponent& animationActivity = soldier.animationActivity();
	ar.i8(inventory.keyAccess());
	ar.u8(movement.delayCounter()); ar.boolean(movement.turnInProgress()); ar.u8(renderState.fadeMode());
	ar.i8(animationActivity.turningFromProneMode());
	ar.boolean(animationActivity.readyCostWaived()); ar.boolean(movement.previousInWater());
	ar.i8(animationActivity.postHitStance());
	ar.boolean(renderState.forceRenderColor()); ar.boolean(renderState.forceNoPaletteCycle());
	ar.boolean(animationIntent.stopPendingNextTile()); ar.boolean(movement.uiMovementFast()); ar.boolean(renderState.forceShade());
	ar.boolean(dialogue.deadSoundPlayedState()); ar.boolean(uiPresentation.panelCloseRequested()); ar.boolean(uiPresentation.panelCloseForDeath());
	ar.boolean(uiPresentation.deadPanelActive()); ar.boolean(uiPresentation.panelOpenRequested()); ar.boolean(targeting.intendedTarget());
	ar.boolean(animationActivity.paused()); ar.u8(animationIntent.continuationMode());
	ar.boolean(animationActivity.holdAttackerUntilDone()); ar.boolean(dialogue.bleedingWarningSpokenState()); ar.boolean(dialogue.dyingCommentSpokenState());
	ar.boolean(animationActivity.turningToShoot()); ar.boolean(animationActivity.turningToFall()); ar.boolean(animationActivity.turningUntilDone());
	ar.u8(animationActivity.hitPhase()); ar.boolean(animationActivity.nonInterruptible()); ar.boolean(uiPresentation.locatorFlashCycle());
	ar.boolean(uiPresentation.locatorVisibleState()); ar.boolean(uiPresentation.portraitFlashPhase()); ar.boolean(movement.noActionPointsToFinish());
	ar.boolean(movement.paused()); ar.boolean(uiPresentation.deadMercUiPendingState()); ar.boolean(uiPresentation.newMercUiPendingState());
	ar.boolean(uiPresentation.closeMercUiPendingState()); ar.boolean(uiPresentation.firstNoActionPointsState()); ar.boolean(uiPresentation.firstUnconsciousState());
	ar.boolean(fireControl.reloading()); ar.boolean(fireControl.aimPaused()); ar.boolean(deployment.inMissionExitNode());
	ar.boolean(deployment.betweenSectors()); ar.boolean(animationActivity.reactingFromShot());
	ar.boolean(inventory.checkForNewItems()); ar.boolean(movement.blockedByAnotherMerc());
	ar.boolean(employment.contractPriceIncreasedState()); ar.boolean(assignment.fixingSamSiteState()); ar.boolean(assignment.fixingRobotState());
	ar.boolean(employment.signedAnotherContractState()); ar.boolean(animationActivity.turningCostWaived());
	ar.boolean(animationActivity.suppressionStanceChange()); ar.boolean(assignment.forcedAwakeState()); ar.boolean(fireControl.spreadIndex());
	ar.boolean(movement.movementClockActive()); ar.boolean(movement.networkDelayed()); ar.boolean(replication.updatedFromNetwork());
	ar.boolean(dialogue.ammoQuotePendingState()); ar.boolean(renderState.muzzleFlashVisible()); ar.boolean(collapseState.fatigue());
	ar.boolean(assignment.assignmentCompleteAndIdleState()); ar.boolean(assignment.asleepState());
	ar.boolean(animationActivity.stanceCostWaived()); ar.boolean(movement.wasMoving());
	ar.boolean(targeting.retainLastTargetFromTurn()); ar.boolean(movement.usesMoveSpeedOverride());
	ar.boolean(dialogue.dieSoundUsedState()); ar.boolean(deployment.useLandingZoneForArrival()); ar.boolean(assignment.tiredComplaintState());
	ar.boolean(animationActivity.realtimeNonInterruptible());
	ar.u8(condition.gasHitFlags());
	ar.i8(damageDisplay.displayFlag()); ar.i8(suppression.closeCall()); ar.i8(animationActivity.tryingToFall()); ar.i8(movement.pastXDestination()); ar.i8(movement.pastYDestination());
	ar.boolean(animationActivity.fallClockwise()); ar.boolean(animationActivity.externalDeath());
	ar.boolean(fireControl.autofireLastStep()); ar.boolean(aiPlanning.lastFlankLeft());
	ar.u32(status.flags());
	ar.boolean(inventory.zipperFlag()); ar.boolean(inventory.dropPackFlag());
}

template<class Ar> static void XferStatProgress( Ar& ar, SoldierStatProgressComponent& progress )
{
	using Stat = SoldierStatProgressComponent::Stat;
	ar.u32(progress.changedAt(Stat::Level)); ar.u32(progress.changedAt(Stat::Health)); ar.u32(progress.changedAt(Stat::Strength));
	ar.u32(progress.changedAt(Stat::Dexterity)); ar.u32(progress.changedAt(Stat::Agility)); ar.u32(progress.changedAt(Stat::Wisdom));
	ar.u32(progress.changedAt(Stat::Leadership)); ar.u32(progress.changedAt(Stat::Marksmanship)); ar.u32(progress.changedAt(Stat::Explosives));
	ar.u32(progress.changedAt(Stat::Medical)); ar.u32(progress.changedAt(Stat::Mechanical));
}

template<class Ar> static void XferTiming( Ar& ar, SoldierTimingComponent& timing )
{
	using Timer = SoldierTimingComponent::Timer;
	ar.i32(timing.counter(Timer::AnimationUpdate)); ar.i32(timing.counter(Timer::DamageDisplay));
	ar.i32(timing.counter(Timer::Reload)); ar.i32(timing.counter(Timer::LocatorFlash));
	ar.i32(timing.counter(Timer::Ai)); ar.i32(timing.counter(Timer::Fade));
	ar.i32(timing.counter(Timer::PanelAnimation)); ar.i32(timing.counter(Timer::LocatorBlink));
	ar.i32(timing.counter(Timer::PortraitFlash)); ar.i32(timing.counter(Timer::NextTile));
}

template<class Ar> static void XferDrugState(
	Ar& ar, SoldierDrugStateComponent& drugState)
{
	for (UINT8 effect = 0;
	     effect < SoldierDrugStateComponent::EffectCapacity;
	     ++effect)
	{
		ar.u16(drugState.duration(effect));
	}
	for (UINT8 effect = 0;
	     effect < SoldierDrugStateComponent::EffectCapacity;
	     ++effect)
	{
		ar.i16(drugState.magnitude(effect));
	}
	ar.u8(drugState.temporaryPersonality());
	ar.u16(drugState.temporaryPersonalityDuration());
	ar.u8(drugState.temporaryDisability());
	ar.u16(drugState.temporaryDisabilityDuration());
	ar.f32(drugState.alcoholLevel());
}

template<class Ar> static void XferStats( Ar& ar, TacticalActor& soldier )
{
	SoldierStatisticsComponent& statistics = soldier.statistics();
	SoldierVitalsComponent& vitals = soldier.vitals();
	ar.i8(statistics.experienceLevel());
	ar.i8(vitals.health());
	ar.i8(vitals.maximumHealth());
	ar.i8(statistics.strength());
	ar.i8(statistics.agility());
	ar.i8(statistics.dexterity());
	ar.i8(statistics.wisdom());
	ar.i8(statistics.leadership());
	ar.i8(statistics.marksmanship());
	ar.i8(statistics.mechanical());
	ar.i8(statistics.explosives());
	ar.i8(statistics.medical());
	ar.i8(statistics.scientific());
	for (UINT8 trait = 0;
	     trait < SoldierStatisticsComponent::SkillTraitCapacity;
	     ++trait)
	{
		ar.u8(statistics.skillTrait(trait));
	}
}

template<class Ar> static void XferPathing( Ar& ar, TacticalActor& soldier )
{
	SoldierPathingComponent& p = soldier.pathing();
	int i;
	ar.i8(p.desiredDirection()); ar.i16(p.destinationX()); ar.i16(p.destinationY());
	ar.i32(p.destinationGrid()); ar.i32(p.finalDestinationGrid());
	ar.i8(soldier.position().level()); ar.i8(p.stopped()); ar.i8(p.needsLook());
	for (i = 0; i < MAX_PATH_LIST_SIZE; ++i) ar.u16(p.path()[i]);
	ar.u16(p.pathSize()); ar.u16(p.pathIndex());
	ar.i32(p.blackListGrid()); ar.i8(p.stored());
}

template<class Ar> static void XferTacticalActor( Ar& ar, TacticalActor& s )
{
	int i;
	UINT8 retiredDelayedMovementCauseMerc = 0;
	SoldierVitalsComponent& vitals = s.vitals();
	SoldierServiceComponent& service = s.service();
	SoldierDialogueComponent& dialogue = s.dialogue();
	SoldierAudioComponent& audio = s.audio();
	SoldierReplicationComponent& replication = s.replication();
	SoldierMovementMetricsComponent& movementMetrics = s.movementMetrics();
	SoldierAiPlanningComponent& aiPlanning = s.aiPlanning();
	SoldierSkillStateComponent& skillState = s.skillState();
	SoldierConditionComponent& condition = s.condition();
	SoldierStatProgressComponent& statProgress = s.statProgress();
	SoldierTimingComponent& timing = s.timing();
	SoldierLongActionComponent& longAction = s.longAction();
	SoldierInteractionComponent& interaction = s.interaction();
	SoldierPendingActionComponent& pendingAction = s.pendingAction();
	SoldierActionPointComponent& actionPoints = s.actionPoints();
	SoldierCollapseComponent& collapseState = s.collapseState();
	SoldierPerceptionComponent& perception = s.perception();
	SoldierAwarenessComponent& awareness = s.awareness();
	SoldierCamouflageComponent& camouflage = s.camouflage();
	SoldierEmploymentComponent& employment = s.employment();
	SoldierAssignmentComponent& assignment = s.assignment();
	SoldierDeploymentComponent& deployment = s.deployment();
	SoldierScheduleComponent& schedule = s.schedule();
	SoldierPositionComponent& position = s.position();
	SoldierFrontArcComponent& frontArc = s.frontArc();
	SoldierMovementHistoryComponent& movementHistory = s.movementHistory();
	SoldierMovementComponent& movement = s.movement();
	SoldierTurnStateComponent& turnState = s.turnState();
	SoldierTargetingComponent& targeting = s.targeting();
	SoldierAttackSelectionComponent& attackSelection = s.attackSelection();
	SoldierMeleeApproachComponent& meleeApproach = s.meleeApproach();
	SoldierFireControlComponent& fireControl = s.fireControl();
	SoldierCombatResultComponent& combatResult = s.combatResult();
	SoldierCombatContributionComponent& combatContribution = s.combatContribution();
	SoldierSuppressionComponent& suppression = s.suppression();
	SoldierDamageDisplayComponent& damageDisplay = s.damageDisplay();
	SoldierRenderStateComponent& renderState = s.renderState();
	SoldierUiPresentationComponent& uiPresentation = s.uiPresentation();
	SoldierRenderBindingsComponent& renderBindings = s.renderBindings();
	ar.u16(s.identity().id().i);
	ar.wstr(s.identity().name(), 10);
	ar.u8(s.identity().bodyType());
	ar.i16(actionPoints.current()); ar.i16(actionPoints.initial());
	ar.i8(vitals.previousHealth()); ar.i8(awareness.visibility()); ar.i8(s.roster().active()); ar.i8(s.roster().team());
	if (Ar::isLoading) s.pendingItem().reset();
	ar.retiredPtr();
	if (Ar::isLoading) s.keyRing().reset();
	ar.retiredPtr();
	ar.u8(s.roster().inSector()); ar.i8(uiPresentation.portraitFlashFrame()); ar.i16(vitals.fractionalHealth());
	ar.i8(vitals.bleeding()); ar.i8(vitals.breath()); ar.i8(vitals.maximumBreath()); ar.i8(movement.stealthMode()); ar.i16(vitals.breathReduction());
	ar.u8(movement.waitAction()); ar.i8(deployment.insertionDirection()); ar.i8(fireControl.gunType()); ar.u16(targeting.engagedOpponent().i);
	ar.i8(awareness.lastRenderedVisibility()); ar.u8(attackSelection.hand()); ar.i16(movementMetrics.carriedWeightAtTurnStart());
	ar.i32(vitals.healableInjury()); ar.boolean(vitals.undergoingSurgery()); ar.slong(vitals.unregainableBreath());
	for (i = 0; i < NUM_DAMAGABLE_STATS; ++i) ar.u8(vitals.criticalStatDamage()[i]);
	ar.u8(deployment.groupId()); ar.u8(perception.movementNoiseDirections());
	ar.f32(position.worldX()); ar.f32(position.worldY()); ar.i16(position.turnStartX()); ar.i16(position.turnStartY());
	ar.i32(position.initialGrid()); ar.i32(position.gridNo()); ar.u8(position.direction());
	ar.i16(position.heightAdjustment()); ar.i16(position.desiredHeight()); ar.i32(position.temporaryGrid()); ar.i16(position.roomNo());
	ar.i8(position.terrainType()); ar.i8(position.previousTerrainType()); ar.i8(collapseState.tactical()); ar.i8(collapseState.breathTriggered());
	ar.u8(s.animationIntent().desiredHeight()); ar.u16(s.animationIntent().pendingAnimation());
	ar.u8(s.animationIntent().pendingStance()); ar.u16(s.animationPlayback().state());
	ar.u32(timing.aiDelay()); ar.i16(timing.reloadDelay()); ar.u16(combatResult.currentAttacker().i); ar.u16(combatResult.previousAttacker().i);
	ar.i32(deployment.insertionGrid());
	// The animation surface working set is runtime-only. The retired pointer
	// transfers emitted no bytes, so resetting the inline owner preserves the
	// established schema exactly.
	if (Ar::isLoading) s.animationCache().release(s.identity().id());
	ar.u8(s.roster().side()); ar.u8(perception.viewRange()); ar.i8(awareness.newOpponentCount()); ar.i8(service.activity());
	ar.u16(s.animationPlayback().code()); ar.u16(s.animationPlayback().frame()); ar.i16(s.animationPlayback().delay());
	ar.u8(retiredDelayedMovementCauseMerc); ar.i32(s.movement().delayedCauseGrid()); ar.i32(s.movement().reservedGrid());
	ar.i32(targeting.gridNo()); ar.i8(targeting.level()); ar.i8(targeting.cubeLevel()); ar.i32(targeting.lastGridNo());
	for (i = 0; i < 2; ++i) ar.f32(fireControl.previousMuzzleOffsetX()[i]);
	for (i = 0; i < 2; ++i) ar.f32(fireControl.previousMuzzleOffsetY()[i]);
	for (i = 0; i < 2; ++i) ar.f32(fireControl.previousCounterForceX()[i]);
	for (i = 0; i < 2; ++i) ar.f32(fireControl.previousCounterForceY()[i]);
	ar.f32(fireControl.initialMuzzleOffsetX()); ar.f32(fireControl.initialMuzzleOffsetY());
	ar.i8(movementMetrics.tilesMoved()); ar.f32(vitals.nextBleedAt());
	ar.u8(movementMetrics.realtimeBreathTiles()); ar.u16(movementMetrics.lastRealtimeMovementAnimation());
	ar.i16(uiPresentation.locatorFrame()); ar.i32(renderBindings.faceIndex());
	for (i = 0; i < SoldierFrontArcComponent::DirectionCount; ++i)
		ar.u16(frontArc.tileIndex(i));
	for (i = 0; i < SoldierFrontArcComponent::DirectionCount; ++i)
		ar.i32(frontArc.gridNo(i));
	ar.str8(renderState.headPalette(), sizeof(renderState.headPalette())); ar.str8(renderState.pantsPalette(), sizeof(renderState.pantsPalette()));
	ar.str8(renderState.vestPalette(), sizeof(renderState.vestPalette())); ar.str8(renderState.skinPalette(), sizeof(renderState.skinPalette()));
	ar.str8(renderState.miscPalette(), sizeof(renderState.miscPalette()));
	ar.retiredPtr(); ar.retiredPtr();
	for (i = 0; i < NUM_SOLDIER_SHADES; ++i) ar.retiredPtr();
	for (i = 0; i < 20; ++i) ar.retiredPtr();
	ar.retiredPtr();
	ar.u8(renderState.fadeLevel()); ar.u8(service.providerCount()); ar.u16(service.partner().i);
	ar.retiredPtr(); ar.i8(movement.reverse());
	ar.ptr(renderBindings.levelNode()); ar.retiredPtr(); ar.retiredPtr();
	ar.retiredPtr(); ar.retiredPtr();
	ar.u16(renderState.unblitX()); ar.u16(renderState.unblitY()); ar.u16(renderState.unblitWidth()); ar.u16(renderState.unblitHeight());
	ar.u8(deployment.strategicInsertionCode()); ar.i32(deployment.strategicInsertionData());
	ar.i32(renderState.lightSprite()); ar.i32(renderState.muzzleFlashSprite()); ar.i8(renderState.muzzleFlashFrame());
	ar.i16(position.worldXInt()); ar.i16(position.worldYInt()); ar.u16(s.animationPlayback().previousState()); ar.i16(s.animationPlayback().previousCode());
	ar.i8(fireControl.bulletsLeft()); ar.u8(suppression.points());
	ar.u32(s.animationActivity().randomActionCheckCounter()); ar.i16(s.animationActivity().lastRandomAnimation());
	ar.u16(s.animationPlayback().surface()); ar.u16(s.animationPlayback().zLevel());
	ar.i16(meleeApproach.movementMode()); ar.i32(meleeApproach.grid()); ar.i16(meleeApproach.cost());
	ar.i16(uiPresentation.locatorOffsetX()); ar.i16(uiPresentation.locatorOffsetY()); ar.retiredPtr();
	ar.i8(damageDisplay.counter()); ar.u8(meleeApproach.endDirection());
	ar.i16(combatResult.accumulatedDamage()); ar.i16(damageDisplay.offsetX()); ar.i16(damageDisplay.offsetY()); ar.i8(damageDisplay.direction()); ar.i8(fireControl.burstCounter());
	ar.i16(movement.mode()); ar.i8(uiPresentation.interfaceLevel());
	ar.u8(s.identity().profile()); ar.u8(dialogue.quoteRecord()); ar.u8(dialogue.quoteActionId()); ar.u8(dialogue.battleSoundSet());
	ar.u8(uiPresentation.closePanelFrame()); ar.u8(uiPresentation.deadPanelFrame()); ar.i8(uiPresentation.openPanelFrame());
	ar.i16(uiPresentation.panelFaceX()); ar.i16(uiPresentation.panelFaceY());
	ar.i8(combatResult.hitsThisTurn()); ar.u16(dialogue.saidFlags()); ar.i8(skillState.lastCheckReason()); ar.i8(skillState.checkAttempts());
	ar.i8(dialogue.vocalVolume()); ar.i8(s.animationActivity().fallDirection());
	ar.u8(s.animationIntent().pendingDirection()); ar.u32(s.animationPlayback().subFlags());
	ar.u8(attackSelection.shotLocation()); ar.u8(combatResult.hitLocation()); ar.u8(attackSelection.meleeLocation());
	for (i = 0; i < NUM_SOLDIER_EFFECTSHADES; ++i) ar.retiredPtr();
	ar.u8(uiPresentation.plannedActionPointCost()); ar.i16(uiPresentation.plannedTargetX()); ar.i16(uiPresentation.plannedTargetY());
	for (i = 0; i < SoldierFireControlComponent::SpreadTargetCapacity; ++i) ar.i32(fireControl.spreadLocations()[i]);
	ar.i32(fireControl.spreadDragStartGrid()); ar.i32(fireControl.spreadDragEndGrid()); ar.i32(s.animationActivity().traversalForecastGrid()); ar.i16(s.animationActivity().renderZOverride());
	ar.i8(turnState.movedBeforeInterrupt());
	ar.i32(employment.endTime()); ar.i32(employment.startTime()); ar.i32(employment.totalLength());
	ar.i32(pendingAction.nextSpecialData()); ar.u8(employment.mercenaryType());
	ar.i8(assignment.current()); ar.i8(assignment.previous()); ar.i8(assignment.trainingStat());
	ar.i16(deployment.sectorX()); ar.i16(deployment.sectorY()); ar.i8(deployment.sectorZ()); ar.i32(deployment.vehicleId());
	ar.retiredPtr();
	ar.u16(employment.medicalDeposit()); ar.u16(employment.lifeInsurance());
	ar.u32(replication.movementStartedAt()); ar.u32(replication.optimumMovementTime()); ar.u32(replication.lastUpdateAt());
	ar.u32(replication.updateSequence()); ar.u8(replication.updateType()); ar.i32(replication.scheduledStopGrid());
	ar.i32(employment.insuranceStartDay()); ar.u32(assignment.lastChangeMinute()); ar.i32(employment.insuranceLengthDays());
	ar.u8(s.roster().soldierClass()); ar.u8(suppression.actionPointsLost()); ar.u16(suppression.suppressor().i);
	ar.u8(assignment.desiredSquad()); ar.u8(assignment.mergeTraversalAllowance());
	ar.u16(s.animationIntent().secondaryPendingAnimation()); ar.u8(s.roster().civilianGroup());
	ar.u32(s.identity().incarnation()); ar.i8(schedule.doorOpenPhase());
	ar.u8(schedule.id()); ar.i32(schedule.doorGrid()); ar.i8(s.movement().blockedDirection());
	ar.u16(attackSelection.weapon()); ar.i8(attackSelection.weaponMode()); ar.u16(targeting.targetId().i); ar.i8(schedule.progress());
	ar.i32(deployment.offWorldGrid()); ar.ptr(renderBindings.animationTile()); ar.i8(camouflage.jungleApplied()); ar.i32(s.movement().absoluteDestination());
	ar.u8(movement.highResolutionDirection()); ar.u8(movement.highResolutionDesiredDirection()); ar.u8(audio.lastFootstepVariant());
	ar.i8(s.vehicleState().tacticalVehicleId()); ar.i8(movement.animationDirection()); ar.i32(movementHistory.previousGrid());
	ar.u16(movement.gridUpdatePolicy());
	ar.i16(renderState.boundingBoxWidth()); ar.i16(renderState.boundingBoxHeight()); ar.i16(renderState.boundingBoxOffsetX()); ar.i16(renderState.boundingBoxOffsetY());
	ar.u32(dialogue.repeatedBattleSoundAt()); ar.i8(dialogue.previousBattleSound()); ar.i32(audio.burstSoundId()); ar.i8(service.borrowedInventorySlot());
	ar.u16(service.autoBandagingMedic().i); ar.u16(s.vehicleState().robotRemoteHolder().i);
	ar.u32(employment.lastContractUpdateTime()); ar.i8(employment.lastContractType()); ar.i8(collapseState.turns());
	ar.i8(collapseState.sleepDrugCounter()); ar.u8(combatContribution.militiaKills()); ar.i8(perception.blindnessTurns());
	ar.u8(assignment.hours()); ar.u8(employment.justFired()); ar.u8(dialogue.heardNoiseCooldownTurns());
	ar.u16(dialogue.saidExtendedFlags()); ar.i32(s.movement().continuedPathGrid()); ar.i8(s.movement().continuedPathValid());
	ar.u8(pendingAction.interruptionMarker()); ar.i8(perception.heardNoiseLevel()); ar.i8(vitals.regenerationCounter());
	ar.i8(vitals.regenerationBoostersUsedToday()); ar.i8(combatResult.pelletsHitBy()); ar.i32(skillState.checkGrid());
	ar.u16(uiPresentation.lastEnemyCycled().i);
	ar.u8(deployment.previousSectorId()); ar.u8(awareness.tilesSinceForget()); ar.i8(s.animationActivity().turningIncrement());
	ar.u32(dialogue.activeBattleSound()); ar.u16(statProgress.increaseMask());
	ar.u8(uiPresentation.locateCycles()); ar.u8(s.movement().delayedFlags()); ar.u16(targeting.lineOfFireTarget().i);
	ar.u32(replication.checksum());
	ar.i8(dialogue.currentCivilianQuote()); ar.i8(dialogue.civilianQuoteDelta()); ar.u8(s.featureFlags().eventFlags()); ar.u8(s.movement().stopReason());
	ar.i32(renderState.fadeOriginGrid()); ar.u8(deployment.useExitGridForReentryDirection());
	ar.u32(dialogue.lastSpokeAt()); ar.u8(employment.renewalQuoteCode()); ar.i32(deployment.preTraversalGrid());
	ar.u32(perception.xrayActivatedAt()); ar.i8(s.animationIntent().turningFromUi()); ar.i8(pendingAction.inventorySlot());
	ar.i8(s.morale().delayedStrategicModifier()); ar.u8(audio.doorOpeningNoise());
	ar.retiredPtr(); ar.u8(deployment.leaveHistoryCode()); ar.u16(s.movement().moveSpeedOverride().i);
	ar.u32(deployment.arrivalTime());
	ar.i8(assignment.repairVehicleId()); ar.i32(employment.timeCanSignElsewhere()); ar.i8(employment.hospitalPriceModifier());
	ar.u32(employment.insuranceStartTime()); ar.i8(dialogue.corpseQuoteTolerance()); ar.i8(perception.deafnessTurns());
	ar.i32(audio.positionSoundId()); ar.i32(audio.turningSoundId()); ar.u8(combatResult.lastDamageReason());
	for (i = 0; i < 2; ++i) ar.i32(movementHistory.recentLocations()[i]);
	ar.i32(vitals.lastBleedGruntAt()); ar.u16(combatResult.earlierAttacker().i);
	ar.u8(fireControl.autofireShots()); ar.i8(aiPlanning.flankCount()); ar.i32(aiPlanning.flankAnchorGrid());
	ar.i8(aiPlanning.sniperPosture()); ar.i16(aiPlanning.flankOriginDirection());
	ar.i8(camouflage.jungleWorn()); ar.i8(camouflage.urbanApplied()); ar.i8(camouflage.urbanWorn()); ar.i8(camouflage.desertApplied());
	ar.i8(camouflage.desertWorn()); ar.i8(camouflage.snowApplied()); ar.i8(camouflage.snowWorn());
	ar.i16(assignment.facilityType()); ar.i8(attackSelection.scopeMode());
	ar.u8(combatContribution.militiaAssists()); ar.i8(interaction.nonNpcTraderId()); ar.u16(interaction.draggedPerson().i);
	ar.i16(interaction.draggedCorpse()); ar.u16(interaction.chatPartner().i);
	ar.i16(condition.extraStrength()); ar.i16(condition.extraDexterity()); ar.i16(condition.extraAgility()); ar.i16(condition.extraWisdom());
	ar.i8(condition.extraExperienceLevel()); ar.u32(s.featureFlags().primaryFlags());
	ar.i32(condition.foodLevel()); ar.i32(condition.drinkLevel());
	ar.u8(condition.starvationHealthDamage()); ar.u8(condition.starvationStrengthDamage());
	ar.i16(longAction.remainingActionPoints()); ar.i32(longAction.contextGrid()); ar.u8(longAction.action());
	ar.i16(aiPlanning.planIndex()); ar.u16(s.identity().dataProfile()); ar.u8(assignment.itemMoveSectorId()); ar.u8(skillState.selectedAiSkill());
	for (i = 0; i < SOLDIER_COUNTER_MAX; ++i) ar.u16(skillState.counter(i));
	for (i = 0; i < SOLDIER_COOLDOWN_MAX; ++i) ar.u32(skillState.cooldown(i));
	for (i = 0; i < NUM_DISEASES; ++i) ar.i16(condition.diseasePoints(i));
	for (i = 0; i < NUM_DISEASES; ++i) ar.u8(condition.diseaseFlags(i));
	ar.u16(assignment.miniEventHoursRemaining());
	ar.u8(fireControl.grenadeLauncherDelayMode()); ar.u8(fireControl.barrelMode()); ar.u8(fireControl.barrelCounter());
	ar.i32(skillState.focusGrid()); ar.u32(s.featureFlags().secondaryFlags()); ar.u32(s.identity().individualMilitiaId());
	ar.u32(condition.disabilityFlags()); ar.i32(interaction.draggedStructureGrid());
	ar.boolean(deployment.ignoreCollapseGetupCheck());
	ar.i32(deployment.arrivalGetupCounter());
	ar.boolean(deployment.waitingForArrivalGetup());
	for (i = 0; i < NUM_ASSIST_SLOTS; ++i) ar.u8(combatContribution.damageByTeam()[i]);
}

UINT32 ComputeTacticalActorChecksum( const TacticalActor& actor )
{
	UINT32 checksum = 1;

	checksum += actor.vitals().health() + 1;
	checksum *= actor.vitals().maximumHealth() + 1;
	checksum += actor.statistics().agility() + 1;
	checksum *= actor.statistics().dexterity() + 1;
	checksum += actor.statistics().strength() + 1;
	checksum *= actor.statistics().marksmanship() + 1;
	checksum += actor.statistics().medical() + 1;
	checksum *= actor.statistics().mechanical() + 1;
	checksum += actor.statistics().explosives() + 1;
	checksum *= actor.statistics().experienceLevel() + 1;
	checksum += actor.identity().profile() + 1;

	for ( UINT32 slot = 0; slot < actor.inventory().size(); ++slot )
	{
		checksum += actor.inventory()[slot].usItem;
		checksum += actor.inventory()[slot].ubNumberOfObjects;
	}

	return checksum;
}

BOOLEAN SaveTacticalActor( HWFILE hFile, TacticalActor& actor )
{
	actor.replication().recordChecksum( ComputeTacticalActorChecksum( actor ) );

	SaveWriter wr(hFile);
	SaveFieldWriter ar(wr);
	XferTacticalActor(ar, actor);
	if (!wr.good()) return(FALSE);

	if ( !actor.inventory().Save(hFile, FALSE) )
	{
		return(FALSE);
	}

	XferAIData(ar, actor);
	XferFlags(ar, actor);
	XferStatProgress(ar, actor.statProgress());
	XferTiming(ar, actor.timing());
	XferDrugState(ar, actor.drugState());
	XferStats(ar, actor);
	XferPathing(ar, actor);
	return wr.good() ? TRUE : FALSE;
}

/*CHRISL: This function is designed to allow reading the save game file one field at a time.  We currently save structures by saving a block of memory, 
but variables are stored in memory so that they fit neatly into a WORD resulting in the program automatically adding some padding.  This padding is saved
during the save game process and this function is designed to calculate where that padding is so that we can account for it during the load process.  The
use of this function should allow changes to be made to various structures within the designated "POD", while still allowing for save game continuity.*/
INT32 ReadFieldByField(HWFILE hFile, PTR pDest, UINT32 uiFieldSize, UINT32 uiElementSize, UINT32  uiCurByteCount)
{
	UINT32	uiNumBytesRead;
	char		padding[10];
	UINT32	uiBytesRead = uiCurByteCount;	// used to track our new byte count
	UINT32	sampleBytesRead = uiBytesRead;	// used to determine how much padding is needed

	while((sampleBytesRead % uiElementSize) > 0)	// as long as we have a remainder
		sampleBytesRead++;

	if(sampleBytesRead != uiBytesRead)	// if we need padding
	{
		FileRead(hFile, &padding, (sampleBytesRead-uiBytesRead), &uiNumBytesRead );
		uiBytesRead += uiNumBytesRead;
	}

	// the actual file read
	FileRead(hFile, pDest, uiFieldSize, &uiNumBytesRead );
	uiBytesRead += uiNumBytesRead;

	return uiBytesRead;
}

BOOLEAN LoadTacticalActor( HWFILE hFile, TacticalActor& actor )
{
	// Loading is a replacement operation. Reset every component first so fields
	// that are intentionally runtime-only cannot leak from an earlier actor.
	actor.initialize();

	SaveReader rd(hFile);
	SaveFieldReader ar(rd);
	XferTacticalActor(ar, actor);
	if (!rd.good()) return(FALSE);

	if ( !actor.inventory().Load(hFile) ) return(FALSE);

	XferAIData(ar, actor);
	XferFlags(ar, actor);
	XferStatProgress(ar, actor.statProgress());
	XferTiming(ar, actor.timing());
	XferDrugState(ar, actor.drugState());
	XferStats(ar, actor);
	XferPathing(ar, actor);
	if (!rd.good()) return(FALSE);

	if ( ComputeTacticalActorChecksum( actor ) != actor.replication().checksum() )
	{
		return(FALSE);
	}

	actor.runtime().reset();

	return TRUE;
}

BOOLEAN WORLDITEM::Save(HWFILE hFile, bool fSavingMap)
{
	if (fSavingMap)
	{
		// Map files keep the legacy raw-blob layout (read back via Load(INT8**)).
		UINT32 uiNumBytesWritten;
		if ( !FileWrite( hFile, this, SIZEOF_WORLDITEM_POD, &uiNumBytesWritten ) )
		{
			return(FALSE);
		}
	}
	else
	{
		SaveWriter w(hFile);
		w.boolean(fExists);
		w.i32(sGridNo);
		w.u8 (ubLevel);
		w.u16(usFlags);
		w.i8 (bRenderZHeightAboveLevel);
		w.i8 (bVisible);
		w.u8 (ubNonExistChance);
		w.u16(soldierID);
		if (!w.good()) return FALSE;
	}

	//save the OO OBJECTTYPE
	if ( !this->object.Save(hFile, fSavingMap) )
	{
		return FALSE;
	}
	return TRUE;
}

// WANNE - BMP: DONE!
BOOLEAN WORLDITEM::Load(INT8** hBuffer, float dMajorMapVersion, UINT8 ubMinorMapVersion)//dnl ch42 271009
{
	this->uiUniqueWorldItemIdValue = 0;
	if(dMajorMapVersion >= 6.0 && ubMinorMapVersion > 26)
	{
		if(dMajorMapVersion < 7.0)
		{
			_OLD_WORLDITEM oldWorldItem;
			LOADDATA(&oldWorldItem, *hBuffer, _OLD_SIZEOF_WORLDITEM_POD);
			*this = oldWorldItem;
		}
		else if (dMajorMapVersion < 8.0)
		{
			LOADDATA(this, *hBuffer, _SIZEOF_WORLDITEM_INT8_ID_POD);
		}
		else
		{
			LOADDATA(this, *hBuffer, SIZEOF_WORLDITEM_POD);
		}
		// Load the OO OBJECTTYPE
		this->object.Load(hBuffer, dMajorMapVersion, ubMinorMapVersion);
	}
	else
	{
		// Load the old data into a suitable structure, it's just POD
		OLD_WORLDITEM_101 oldWorldItem;
		LOADDATA(&oldWorldItem, *hBuffer, sizeof(OLD_WORLDITEM_101));
		*this = oldWorldItem;
	}
	return(TRUE);
}

BOOLEAN WORLDITEM::Load(HWFILE hFile)
{
	this->uiUniqueWorldItemIdValue = 0;
	// Portable save-format v2 (savegame path; maps use the Load(...mapVersion) overloads).
	SaveReader r(hFile);
	fExists                  = r.boolean();
	sGridNo                  = r.i32();
	ubLevel                  = r.u8();
	usFlags                  = r.u16();
	bRenderZHeightAboveLevel = r.i8();
	bVisible                 = r.i8();
	ubNonExistChance         = r.u8();
	soldierID                = r.u16();
	if (!r.good()) return FALSE;

	//now load the OO OBJECTTYPE
	if ( !this->object.Load(hFile) )
	{
		return FALSE;
	}
	return TRUE;
}

BOOLEAN WORLDITEM::Load( HWFILE hFile, float dMajorMapVersion, UINT8 ubMinorMapVersion )
{
	this->uiUniqueWorldItemIdValue = 0;
	UINT32	uiNumBytesRead;
	//if we are at the most current version, then fine
	if(dMajorMapVersion >= 6.0 && ubMinorMapVersion > 26)
	{
		if(dMajorMapVersion < 7.0)
		{
			_OLD_WORLDITEM oldWorldItem;

			//load the POD
			if ( !FileRead( hFile, this, _OLD_SIZEOF_WORLDITEM_POD, &uiNumBytesRead ) )
			{
				return(FALSE);
			}
			*this = oldWorldItem;
		}
		else
		{
			//load the POD
			if ( !FileRead( hFile, this, SIZEOF_WORLDITEM_POD, &uiNumBytesRead ) )
			{
				return(FALSE);
			}
		}

		//now load the OO OBJECTTYPE
		if ( !this->object.Load(hFile) )
		{
			return FALSE;
		}
	}
	//if we need to load an older save
	else 
	{
		//load the old data into a suitable structure, it's just POD
		OLD_WORLDITEM_101	oldWorldItem;
		if ( !FileRead( hFile, &oldWorldItem, sizeof(OLD_WORLDITEM_101), &uiNumBytesRead ) )
		{
			return(FALSE);
		}

		*this = oldWorldItem;		
	}

	return TRUE;
}

BOOLEAN StackedObjectData::Load( INT8** hBuffer, float dMajorMapVersion, UINT8 ubMinorMapVersion )
{
	//when this function is called, the file has been loaded into a buffer using FileRead
	//if we are at the most current version, then fine
	//but we can also be loading this from a map that is up to date when the savegame isn't!
	if ( guiCurrentSaveGameVersion >= NIV_SAVEGAME_DATATYPE_CHANGE
		|| (dMajorMapVersion == gdMajorMapVersion && gubMinorMapVersion == ubMinorMapVersion))
	{
		int size;

		if (dMajorMapVersion >= 8 && ubMinorMapVersion >= MINOR_MAP_VERSION)
		{
			// Deal with Increased Team Sizes data
			LOADDATA(&(this->data), *hBuffer, sizeof(ObjectData) );
		}
		else if (dMajorMapVersion >= 7 && ubMinorMapVersion >= MINOR_MAP_VERSION)
		{
			// Flugente: changed this, otherwise game would crash when reading WF maps if class ObjectData was different. this is a rough fix and by no means perfect
			ObjectData_PRE_ITS oldData{};
			LOADDATA(&(oldData), *hBuffer, sizeof(ObjectData_PRE_ITS));
			this->data = oldData;
		}
		else if (dMajorMapVersion >= 7 && ubMinorMapVersion >= MINOR_MAP_REPAIR_SYSTEM)
		{
			// sObjectFlag'  size changed			
			ObjectData_PRE_ITS oldData;
			LOADDATA(&(oldData), *hBuffer, sizeof(ObjectData_PRE_ITS) - sizeof(oldData.sObjectFlag));
			this->data = oldData;
		}
		// When saving maps with the new map editor that has weapon overheated feature included!
		else if (dMajorMapVersion >= 7 && ubMinorMapVersion >= MINOR_MAP_OVERHEATING)
		{
			// Flugente 12-09-30: ok, this will look really odd, so I'll explain. We have to account for padding of structures. Before map version 30, ObjectData had size 32 due to padding. 
			// Up to ubWireNetworkFlag the size is 28, then bDefuseFrequency adds size 1 - but due to padding, the size was 32. Now, upon adding sRepairThreshold, the size is still 32, as the padded 3 bytes
			// are now used. Due to this, we only have to reduce for the sizes of bDirtLevel and sObjectFlag, but not sRepairThreshold (sizeof(ObjectData) is now 40).
			// But of course, we now 'read' the values for sRepairThreshold, but there weren't any in older map versions, resulting in garbage values - we therefore set that manually to 100
			// Of course, once the ObjectData-Class is altered, this has to be altered as well!
			//dnl ch74 241013 We cannot change past so hardcode 32 simply because that was sizeof(ObjectData) before current and all future changes ;-)
			ObjectData_PRE_ITS oldData{};
			LOADDATA(&(oldData), *hBuffer, 32);
			this->data = oldData;
			this->data.sRepairThreshold = 100;
		}
		else
		{
			// WF Maps have old format
			// +1 because we have to account for endOfPOD itself
			ObjectData_PRE_ITS oldData{};
			LOADDATA(&(oldData), *hBuffer, SIZEOF_OBJECTDATA_POD_PRE_ITS + 1);
			this->data = oldData;
		}
		
		LOADDATA(&size, *hBuffer, sizeof(int) );
		if (size < 0 || size > 512) return FALSE;   // reject a corrupt/oversized attachment count before resize
		attachments.resize(size);
		for (attachmentList::iterator iter = attachments.begin(); iter != attachments.end(); ++iter) {
			if (! iter->Load( hBuffer, dMajorMapVersion, ubMinorMapVersion ) ) {
				return FALSE;
			}
		}
	}
	else {
		//we shouldn't be loading this
		AssertMsg(false, "we shouldn't be loading this");
	}
	return TRUE;
}


// --- Portable (save-format v2) serialization of the ObjectData POD body. ---
// The leading anonymous union (gun/money/bomb/key/owner/lbe) holds only fixed-
// width, naturally-aligned scalars whose layout is byte-identical on all our
// little-endian targets (Win32/Win64/macOS/Linux), so it is written as a
// canonical fixed-size byte block; the trailing scalars are written explicitly.
static void SaveObjectDataBody( SaveWriter& w, ObjectData& d )
{
	w.bytes(&d.objectStatus, (UINT32)offsetof(ObjectData, bTrap)); // the union
	w.i8 (d.bTrap);
	w.u8 (d.fUsed);
	w.u8 (d.ubImprintID);
	w.f32(d.bTemperature);
	w.u8 (d.ubDirection);
	w.u32(d.ubWireNetworkFlag);
	w.i8 (d.bDefuseFrequency);
	w.i16(d.sRepairThreshold);
	w.f32(d.bFiller);
	w.u64(d.sObjectFlag);
}
static void LoadObjectDataBody( SaveReader& r, ObjectData& d )
{
	r.bytes(&d.objectStatus, (UINT32)offsetof(ObjectData, bTrap)); // the union
	d.bTrap            = r.i8();
	d.fUsed            = r.u8();
	d.ubImprintID      = r.u8();
	d.bTemperature     = r.f32();
	d.ubDirection      = r.u8();
	d.ubWireNetworkFlag= r.u32();
	d.bDefuseFrequency = r.i8();
	d.sRepairThreshold = r.i16();
	d.bFiller          = r.f32();
	d.sObjectFlag      = r.u64();
}

BOOLEAN StackedObjectData::Load( HWFILE hFile )
{
	SaveReader r(hFile);
	LoadObjectDataBody(r, this->data);
	int size = r.i32();
	if (!r.good() || size < 0 || size > 512) return FALSE;
	attachments.resize(size);
	for (attachmentList::iterator iter = attachments.begin(); iter != attachments.end(); ++iter) {
		if (! iter->Load(hFile) ) {
			return FALSE;
		}
	}
	return TRUE;
}
BOOLEAN StackedObjectData::Save( HWFILE hFile, bool fSavingMap )
{
	int size = 0;
	for (attachmentList::iterator iter = attachments.begin(); iter != attachments.end(); ++iter) {
		//WarmSteel - In fact, attachments CAN be null now with NAS.
		if (iter->exists() == true || UsingNewAttachmentSystem()==true) {
			++size;
		}
		else {
			//attachments should always exist, if they didn't they should have been removed from the list
			DebugBreakpoint();
		}
	}

	if (fSavingMap)
	{
		// Map files keep the legacy raw-blob layout (read back via Load(INT8**)).
		UINT32 uiNumBytesWritten;
		if ( !FileWrite( hFile, &(this->data), sizeof(ObjectData), &uiNumBytesWritten ) )
		{
			return(FALSE);
		}
		if ( !FileWrite( hFile, &size, sizeof(int), &uiNumBytesWritten ) )
		{
			return(FALSE);
		}
	}
	else
	{
		SaveWriter w(hFile);
		SaveObjectDataBody(w, this->data);
		w.i32(size);
		if (!w.good()) return FALSE;
	}

	for (attachmentList::iterator iter = attachments.begin(); iter != attachments.end(); ++iter) {
		//WarmSteel - Can be null with NAS, sadly.
		if (iter->exists() == true || UsingNewAttachmentSystem()==true) {
			if (! iter->Save(hFile, fSavingMap)) {
				return FALSE;
			}
		}
	}
	return TRUE;
}

BOOLEAN OBJECTTYPE::Load( HWFILE hFile )
{

	// Portable save-format v2. Old (pre-port) saves are rejected at load time
	// by the save-version gate, so only the new format is read here. The map
	// loader is the separate Load(INT8**, mapVersion) overload below.
	SaveReader r(hFile);
	usItem            = r.u16();
	ubNumberOfObjects = r.u8();
	ubMission         = r.u8();
	fFlags            = r.u8();
	int size = r.i32();

	// Safety check: a corrupt/mismatched save (e.g. wrong items.xml) could yield
	// a huge size that exhausts memory in resize(). Reject implausible values.
	if (!r.good() || size < 0 || size >= 512)
	{
		return(FALSE);
	}

	objectStack.resize(size);

	int x = 0;
	for (StackedObjects::iterator iter = objectStack.begin(); iter != objectStack.end(); ++iter, ++x) {
		if (! iter->Load(hFile)) {
			return FALSE;
		}
		if (this->IsActiveLBE(x) == true) {
			LBEArray.push_back(LBENODE());
			if (! LBEArray.back().Load(hFile)) {
				return FALSE;
			}
		}
	}
	// Saves from before UseKitPoints kept count and list together hold used-up
	// objects behind the counted ones.
	if (ubNumberOfObjects != 0 && objectStack.size() > ubNumberOfObjects) objectStack.resize(ubNumberOfObjects);
	RemoveProhibitedAttachments(NULL, this, (*this).usItem);
	return TRUE;
}

BOOLEAN OBJECTTYPE::Load( INT8** hBuffer, float dMajorMapVersion, UINT8 ubMinorMapVersion )
{
	//when this function is called, the file has been loaded into a buffer using FileRead
	//if we are at the most current MAP version, 6.27, then fine
	if (dMajorMapVersion >= 6.0 && ubMinorMapVersion > 26 )
	{
		int size;
		LOADDATA(this, *hBuffer, SIZEOF_OBJECTTYPE_POD );
		LOADDATA(&size, *hBuffer, sizeof(int) );
		if (size < 0 || size >= 512) return FALSE;   // reject a corrupt/oversized objectStack count before resize
		objectStack.resize(size);
		int x = 0;
		for (StackedObjects::iterator iter = objectStack.begin(); iter != objectStack.end(); ++iter, ++x) {
			iter->Load(hBuffer, dMajorMapVersion, ubMinorMapVersion);
			if (this->IsActiveLBE(x) == true) {
				LBEArray.push_back(LBENODE());
				if (! LBEArray.back().Load(hBuffer, dMajorMapVersion, ubMinorMapVersion)) {
					return FALSE;
				}
			}
		}
#ifndef JA2EDITOR//dnl ch79 281113
		if(Item[this->usItem].randomitem > 0)
		{
			if(CreateItem(this->usItem, (*this)[0]->data.gun.bGunStatus, &gTempObject))
				*this = gTempObject;
			else
			{
				this->usItem = 0;
				this->ubNumberOfObjects = 0;
			}
		}
#endif
	}
	else
	{
		OLD_OBJECTTYPE_101 OldSavedObject101;
		LOADDATA( &OldSavedObject101, *hBuffer, sizeof(OLD_OBJECTTYPE_101) );
		(*this) = OldSavedObject101;
	}
#if 0//dnl ch74 201013 only inseparable attachments should always exist but rather at gun status instead of 100%, if default attachments is missing then problem is map which should be fixed by modders with latest mapeditor or have really old savegame but that should not be fix just by magically add missing default attachment :-)
	RemoveProhibitedAttachments(NULL, this, (*this).usItem);

	//Madd: ok, so this drives me nuts -- why bother with default attachments if the map isn't going to load them for you?  
	//this should fix that...
	for(UINT8 cnt = 0; cnt < MAX_DEFAULT_ATTACHMENTS; cnt++)
	{
		if(Item [ (*this).usItem ].defaultattachments[cnt] == 0)
			break;

		OBJECTTYPE defaultAttachment;
		CreateItem(Item [ (*this).usItem ].defaultattachments[cnt],100,&defaultAttachment);
		this->AttachObject(NULL,&defaultAttachment, FALSE);
	}
#else
	AttachDefaultAttachments(this);//dnl ch75 261013
#endif
	return TRUE;
}

BOOLEAN OBJECTTYPE::Save( HWFILE hFile, bool fSavingMap )
{
	int size = objectStack.size();
	if (fSavingMap)
	{
		// Map files keep the legacy raw-blob layout (read back via Load(INT8**)).
		UINT32 uiNumBytesWritten;
		if ( !FileWrite( hFile, this, SIZEOF_OBJECTTYPE_POD, &uiNumBytesWritten ) )
		{
			return(FALSE);
		}
		if ( !FileWrite( hFile, &size, sizeof(int), &uiNumBytesWritten ) )
		{
			return(FALSE);
		}
	}
	else
	{
		SaveWriter w(hFile);
		w.u16(usItem);
		w.u8 (ubNumberOfObjects);
		w.u8 (ubMission);
		w.u8 (fFlags);
		w.i32(size);
		if (!w.good()) return FALSE;
	}
	int x = 0;
	for (StackedObjects::iterator iter = objectStack.begin(); iter != objectStack.end(); ++iter, ++x) {
		if (! iter->Save(hFile, fSavingMap)) {
			return FALSE;
		}
		if (this->IsActiveLBE(x) == true) {
			LBENODE* pLBE = this->GetLBEPointer(x);
			if (!pLBE || !pLBE->Save(hFile, fSavingMap)) {
				return FALSE;
			}
			//CHRISL: I've remarked this to resolve a problem when the autosave option is active where LBEArray info is
			//    lost and not rebuilt until after combat is over.  This may not be the best way to resolve this, though,
			//    as ADB may well have had a valid reason to erase the LBEArray during saves.
/*
			int uniqueID = (*this)[x]->data.lbe.uniqueID;
			for (std::list<LBENODE>::iterator iter = LBEArray.begin(); iter != LBEArray.end(); ++iter) {
				if (iter->uniqueID == uniqueID) {
					LBEArray.erase(iter);
					break;
				}
			}
*/
		}
	}
	return TRUE;
}

BOOLEAN InventorySlots::Load( HWFILE hFile )
{

	UINT32 uiNumBytesRead;
	int sizeInventory;//how many items are in the stack?
	if ( !FileRead( hFile, &sizeInventory, sizeof(int), &uiNumBytesRead ) )
	{
		return FALSE;
	}

	if (sizeInventory < 0 || sizeInventory > NUM_INV_SLOTS)
	{
		return(FALSE);
	}

	resize(static_cast<size_type>(sizeInventory));
	for (int x = 0; x < sizeInventory; ++x) {
		//load the OO OBJECTTYPE
		if ( !items_[x].Load(hFile) )
		{
			return FALSE;
		}

		UINT32 uiNumBytesRead;
		if ( !FileRead( hFile, &newItemCounts_[x], sizeof(int), &uiNumBytesRead ) )
		{
			return(FALSE);
		}
		if ( !FileRead( hFile, &newItemCycleCounts_[x], sizeof(int), &uiNumBytesRead ) )
		{
			return(FALSE);
		}
	}
	return (TRUE);
}

BOOLEAN InventorySlots::Load(INT8** hBuffer, float dMajorMapVersion, UINT8 ubMinorMapVersion)
{
	int sizeInventory;
	LOADDATA(&sizeInventory, *hBuffer, sizeof(int) );
	if (sizeInventory < 0 || sizeInventory > NUM_INV_SLOTS)
	{
		return(FALSE);
	}

	resize(static_cast<size_type>(sizeInventory));

	for (int x = 0; x < sizeInventory; ++x) {
		//load the OO OBJECTTYPE
		if ( !items_[x].Load(hBuffer, dMajorMapVersion, ubMinorMapVersion) )
		{
			return FALSE;
		}

		LOADDATA( &newItemCounts_[x], *hBuffer, sizeof(int) );
		LOADDATA( &newItemCycleCounts_[x], *hBuffer, sizeof(int) );
	}
	return TRUE;
}

BOOLEAN InventorySlots::Save( HWFILE hFile, bool fSavingMap )
{
	UINT32 uiNumBytesWritten;
	int sizeInventory = size();//how many items are in the stack?
	if ( !FileWrite( hFile, &sizeInventory, sizeof(int), &uiNumBytesWritten ) )
	{
		return(FALSE);
	}

	for (int x = 0; x < sizeInventory; ++x) {
		//save the OO OBJECTTYPE
		if ( !items_[x].Save(hFile, fSavingMap) )
		{
			return (FALSE);
		}

		if ( !FileWrite( hFile, &(newItemCounts_[x]), sizeof(int), &uiNumBytesWritten ) )
		{
			return(FALSE);
		}
		if ( !FileWrite( hFile, &(newItemCycleCounts_[x]), sizeof(int), &uiNumBytesWritten ) )
		{
			return(FALSE);
		}
	}
	return TRUE;
}

// Snap: Initializes gSaveDir global, creating the save directory if necessary
// The save directory now resides in the data directory (default or custom)
BOOLEAN InitSaveDir()
{
	if(is_networked)
	{
		sprintf(	gSaveDir, "%s", vfs::String::as_utf8(pMessageStrings[ MSG_MPSAVEDIRECTORY ] + 3).c_str() );
	}
	else
	{
		sprintf(	gSaveDir, "%s", vfs::String::as_utf8(pMessageStrings[ MSG_SAVEDIRECTORY ] + 3).c_str() );
	}
	return TRUE;
}

BOOLEAN SaveSaveGameHeaderToFile( HWFILE hFile, SAVED_GAME_HEADER& h )
{
	SaveWriter w(hFile);
	SaveFieldWriter ar(w);
	XferSaveGameHeaderFields(ar, h);
	return w.good() ? TRUE : FALSE;
}

BOOLEAN LoadSaveGameHeaderFromFile( HWFILE hFile, SAVED_GAME_HEADER& h )
{
	SaveReader r(hFile);
	SaveFieldReader ar(r);
	XferSaveGameHeaderFields(ar, h);
	return r.good() ? TRUE : FALSE;
}

// Portable (save-format v2) PathSt node. struct path's pNext/pPrev are runtime
// linked-list pointers, re-linked by every loader, so only the path data
// (uiSectorId/uiEta/fSpeed) is persisted. Shared by the vehicle, militia and
// soldier merc-path save/load loops (replacing FileWrite/Read(&node, sizeof)).
BOOLEAN SavePathNodeToFile( HWFILE hFile, PathSt* p )
{
	SaveWriter w(hFile);
	SaveFieldWriter ar(w);
	XferPathNodeFields(ar, *p);
	return w.good() ? TRUE : FALSE;
}

BOOLEAN LoadPathNodeFromFile( HWFILE hFile, PathSt* p )
{
	SaveReader r(hFile);
	SaveFieldReader ar(r);
	XferPathNodeFields(ar, *p);
	return r.good() ? TRUE : FALSE;
}

// WDS - Automatically try to save when an assertion failure occurs
extern bool alreadySaving = false;
extern bool bHideTopMessage;

namespace
{
enum class LegacySaveInvocation : std::uint8_t
{
	Interactive,
	DedicatedCampaign
};

static_assert(SAVE__END_TURN_NUM_1 == 6 && SAVE__END_TURN_NUM_2 == 7,
	"Dedicated campaign A/B slots require legacy identities 6 and 7");

int DedicatedLegacySaveSlot(DedicatedCampaignSlot slot) noexcept
{
	switch (slot)
	{
		case DedicatedCampaignSlot::A: return SAVE__END_TURN_NUM_1;
		case DedicatedCampaignSlot::B: return SAVE__END_TURN_NUM_2;
	}
	return -1;
}

bool ExactDedicatedScratch(int legacySlot, const char* path) noexcept
{
	if (!path) return false;
	const DedicatedCampaignSlot slot = legacySlot == SAVE__END_TURN_NUM_1
		? DedicatedCampaignSlot::A : DedicatedCampaignSlot::B;
	return (legacySlot == SAVE__END_TURN_NUM_1 ||
		legacySlot == SAVE__END_TURN_NUM_2) &&
		std::strcmp(path, DedicatedCampaignLogicalScratch(slot)) == 0;
}
}

bool IsDedicatedCampaignPersistenceRequested() noexcept
{
	const DedicatedServerOptions& options = GetDedicatedServerOptions();
	return options.enabled && options.mode == DedicatedServerMode::Coop &&
		options.campaignAction != DedicatedCampaignAction::None;
}

static BOOLEAN SaveGameToPathImpl(int ubSaveGameID, CHAR16* pGameDesc,
	const char* logicalVfsPath, LegacySaveInvocation invocation)
{
	const bool dedicatedCampaign =
		invocation == LegacySaveInvocation::DedicatedCampaign;
	const UINT32 uiResumeScreen = dedicatedCampaign
		? MAP_SCREEN : guiPreviousOptionScreen;
	UINT32	uiNumBytesWritten=0;
	HWFILE	hFile=0;
	SAVED_GAME_HEADER SaveGameHeader;
	CHAR8		zSaveGameName[ MAX_PATH ] = {};
	//UINT8		saveDir[100];
	BOOLEAN	fPausedStateBeforeSaving = gfGamePaused;
	BOOLEAN	fLockPauseStateBeforeSaving = gfLockPauseState;
	INT32		iSaveLoadGameMessageBoxID = -1;
	UINT16	usPosX, usActualWidth, usActualHeight;
	BOOLEAN fWePausedIt = FALSE;
	BOOLEAN fSaveFileCreated = FALSE;
	PreparedRuntimeSave preparedRuntimeSave;
	
	CHAR16	zString[128];

	if( ubSaveGameID > NUM_SAVE_GAMES || ubSaveGameID == EARLIST_SPECIAL_SAVE )
		return( FALSE );
	if (dedicatedCampaign && !ExactDedicatedScratch(
		ubSaveGameID, logicalVfsPath))
		return FALSE;
	GameContext& gameContext = GetGameContext();
	RuntimeSaveExecutionGuard runtimeSaveExecution =
		BeginRuntimeSaveExecution(gameContext, dedicatedCampaign
			? RuntimeSavePolicy::DedicatedDeterministic
			: RuntimeSavePolicy::Interactive);
	if (!runtimeSaveExecution) return FALSE;
	alreadySaving = true;

#ifdef LOADSAVEGAME_LOGTIME
	TimingLogInitialize("TimeLog_LoadSavedGame.txt");
#endif
	//clear out the save game header
	memset( &SaveGameHeader, 0, sizeof( SAVED_GAME_HEADER ) );

	if ( !GamePaused() )
	{
		PauseBeforeSaveGame();
		fWePausedIt = TRUE;
	}

	#ifdef JA2BETAVERSION
		InitShutDownMapTempFileTest( TRUE, "SaveMapTempFile", ubSaveGameID );
	#endif

	if (!dedicatedCampaign)
	{
		// Place a message on the screen telling the player that we are saving.
		if ( ubSaveGameID >= SAVE__TIMED_AUTOSAVE_SLOT1 && ubSaveGameID < SAVE__TIMED_AUTOSAVE_SLOT5 + 1 )
		{
			swprintf( zString, L"%s%d",pMessageStrings[ MSG_SAVE_AUTOSAVE_SAVING_TEXT ],ubSaveGameID );
			iSaveLoadGameMessageBoxID = PrepareMercPopupBox( iSaveLoadGameMessageBoxID, BASIC_MERC_POPUP_BACKGROUND, BASIC_MERC_POPUP_BORDER, zString, 300, 0, 0, 0, &usActualWidth, &usActualHeight);
		}
		else if ( ubSaveGameID == SAVE__END_TURN_NUM )
		{
			swprintf( zString, L"%s",pMessageStrings[ MSG_SAVE_END_TURN_SAVE_SAVING_TEXT ] );
			iSaveLoadGameMessageBoxID = PrepareMercPopupBox( iSaveLoadGameMessageBoxID, BASIC_MERC_POPUP_BACKGROUND, BASIC_MERC_POPUP_BORDER, zString, 300, 0, 0, 0, &usActualWidth, &usActualHeight);
		}
		else
			iSaveLoadGameMessageBoxID = PrepareMercPopupBox( iSaveLoadGameMessageBoxID, BASIC_MERC_POPUP_BACKGROUND, BASIC_MERC_POPUP_BORDER, zSaveLoadText[ SLG_SAVING_GAME_MESSAGE ], 300, 0, 0, 0, &usActualWidth, &usActualHeight);

		usPosX = ( SCREEN_WIDTH - usActualWidth ) / 2 ;
		RenderMercPopUpBoxFromIndex( iSaveLoadGameMessageBoxID, usPosX, iScreenHeightOffset + 160, FRAME_BUFFER );
		InvalidateRegion(0,0,SCREEN_WIDTH,SCREEN_HEIGHT);
		ExecuteBaseDirtyRectQueue( );
		EndFrameBufferRender( );
		RefreshScreen( NULL );
		if( RemoveMercPopupBoxFromIndex( iSaveLoadGameMessageBoxID ) )
			iSaveLoadGameMessageBoxID = -1;

		if( GetCurrentScreen() == GAME_SCREEN )
			SetRenderFlags( RENDER_FLAG_FULL );
		else if( GetCurrentScreen() == MAP_SCREEN )
		{
			fMapPanelDirty = TRUE;
			fTeamPanelDirty = TRUE;
			fCharacterInfoPanelDirty = TRUE;
		}
		else if( GetCurrentScreen() == SAVE_LOAD_SCREEN )
			gfRedrawSaveLoadScreen = TRUE;
	}




	gubSaveGameLoc = ubSaveGameID;

#ifdef JA2BETAVERSION
	InitSaveGameFilePosition();
#endif


	//Set the fact that we are saving a game
	gTacticalStatus.uiFlags |= LOADING_SAVED_GAME;
	// Capture framework state at this single paused-game boundary. It is sealed
	// into the same file only after the domain serializer closes successfully.
	preparedRuntimeSave = PrepareRuntimeSave(
		gameContext, runtimeSaveExecution );
	if (!preparedRuntimeSave)
		goto FAILED_TO_SAVE;
	preparedRuntimeSave.reinforcementState = CaptureTacticalReinforcementState();
	preparedRuntimeSave.scheduleState.emplace();
	if (!CaptureTacticalScheduleState(*preparedRuntimeSave.scheduleState))
		goto FAILED_TO_SAVE;
	if (dedicatedCampaign)
	{
		preparedRuntimeSave.passiveView.emplace();
		if (!CapturePassiveCampaignView(*preparedRuntimeSave.passiveView))
			goto FAILED_TO_SAVE;
		// A battle or a question the players have not answered yet (6.5).
		if (!CaptureDedicatedCoopArrivals(preparedRuntimeSave.arrivalState))
			goto FAILED_TO_SAVE;
		// Whose merc is whose, for another evening (7.3).
		if (!CaptureDedicatedCoopMercOwners(preparedRuntimeSave.mercOwnerState))
			goto FAILED_TO_SAVE;
		// What stock asks on the map, as long as nobody answered.
		if (!CaptureDedicatedCoopQuestions(preparedRuntimeSave.questionState))
			goto FAILED_TO_SAVE;
	}


	//ADB this has been moved ahead of SaveCurrentSectorsInformationToTempItemFile
	//there was a problem loading savegames if the savegame version changed, because
	//the encryption algorithm uses the version of the header
	//
	// Setup the save game header
	//

	SaveGameHeader.uiSavedGameVersion = SAVE_GAME_VERSION;
	wcscpy( SaveGameHeader.sSavedGameDesc, pGameDesc );
	strcpy( SaveGameHeader.zGameVersionNumber, czVersionString );

	// (removed a no-op `SaveGameHeader.uiFlags;` statement -- the header is
	//  memset to 0 above, so uiFlags is already 0; the line did nothing.)

	//The following will be used to quickly access info to display in the save/load screen
	SaveGameHeader.uiDay = GetWorldDay();
	SaveGameHeader.ubHour = (UINT8)GetWorldHour();
	SaveGameHeader.ubMin = (UINT8)GetWorldMinutes();
	if(is_networked)
	{
		SaveGameHeader.uiDay = CLIENT_NUM;
		SaveGameHeader.ubHour = cMaxClients;
		SaveGameHeader.ubMin = cMaxMercs;
	}

	//copy over the initial game options
	memcpy( &SaveGameHeader.sInitialGameOptions, &gGameOptions, sizeof( GAME_OPTIONS ) );


	SaveGameHeader.ubNumOfMercsOnPlayersTeam = NumberOfMercsOnPlayerTeam();
	SaveGameHeader.iCurrentBalance = LaptopSaveInfo.iCurrentBalance;


	// Interactive saves are launched through the options/save UI, whose
	// previous-screen global identifies the resume destination. A service
	// checkpoint is taken directly between committed frames and therefore has
	// no such UI provenance. The cold-resume eligibility contract admits only
	// the strategic boundary, so persist that destination explicitly.
	SaveGameHeader.uiCurrentScreen = uiResumeScreen;

	SaveGameHeader.fAlternateSector = GetSectorFlagStatus( gWorldSectorX, gWorldSectorY, gbWorldSectorZ, SF_USE_ALTERNATE_MAP );

	if( IsJa2TacticalWorldLoaded() )
	{
		SaveGameHeader.fWorldLoaded = TRUE;
		// Loading-screen selection is cosmetic and can consume gameplay RNG for
		// town variants. A service checkpoint must not advance simulation after
		// PrepareRuntimeSave captured its framework state.
		SaveGameHeader.ubLoadScreenID = dedicatedCampaign
			? LOADINGSCREEN_NOTHING
			: GetLoadScreenID( gWorldSectorX, gWorldSectorY, gbWorldSectorZ );
	}
	else
	{
		SaveGameHeader.fWorldLoaded = FALSE;
		SaveGameHeader.ubLoadScreenID = 0;
	}

	// The legacy header selector need not consume simulation RNG. Persistent
	// service checkpoints use a fixed valid selector; interactive saves retain
	// their historical randomized selector.
	SaveGameHeader.uiRandom = dedicatedCampaign ? 0 : Random( RAND_MAX );

	// CHRISL: We need to know what inventory system we're using early on
	SaveGameHeader.sInitialGameOptions.ubInventorySystem = gGameOptions.ubInventorySystem;

	SaveGameHeader.sInitialGameOptions.ubAttachmentSystem = gGameOptions.ubAttachmentSystem;

	SaveGameHeader.sInitialGameOptions.ubSquadSize = gGameOptions.ubSquadSize;
	
	//
	// Save the Save Game header file
	//
	guiJA2EncryptionSet = CalcJA2EncryptionSet( &SaveGameHeader );
	
	DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("starting SaveCurrentSectorsInformationToTempItemFile" ) );
	//Save the current sectors open temp files to the disk
	if( !SaveCurrentSectorsInformationToTempItemFile() )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR in SaveCurrentSectorsInformationToTempItemFile()");
		goto FAILED_TO_SAVE;
	}
	
	//if we are saving the quick save,
	if( ubSaveGameID == 0 )
	{
#ifdef JA2BETAVERSION
		//Increment the quicksave counter
		guiCurrentQuickSaveNumber++;

		if( gfUseConsecutiveQuickSaveSlots )
			sgp_swprintf( pGameDesc, SIZE_OF_SAVE_GAME_DESC, L"%s%03d", pMessageStrings[ MSG_QUICKSAVE_NAME ], guiCurrentQuickSaveNumber );
		else
#endif
			sgp_swprintf( pGameDesc, SIZE_OF_SAVE_GAME_DESC, pMessageStrings[ MSG_QUICKSAVE_NAME ] );
		wcscpy(SaveGameHeader.sSavedGameDesc, pGameDesc);
	}

	//If there was no string, add one
	if( pGameDesc[0] == '\0' )
		wcscpy( pGameDesc, pMessageStrings[ MSG_NODESC ] );

	//Check to see if the save directory exists
	/*if( FileGetAttributes( (STR) saveDir ) ==	0xFFFFFFFF )
	{
		//ok the direcotry doesnt exist, create it
		if( !MakeFileManDirectory( (CHAR8 *)saveDir ) ) 
		{
			goto FAILED_TO_SAVE;
		}
	}*/

	if (dedicatedCampaign)
	{
		const int length = std::snprintf(zSaveGameName,
			sizeof(zSaveGameName), "%s", logicalVfsPath);
		if (length <= 0 || static_cast<std::size_t>(length) >= sizeof(zSaveGameName))
			goto FAILED_TO_SAVE;
	}
	else
	{
		CreateSavedGameFileNameFromNumber(
			ubSaveGameID, zSaveGameName, sizeof( zSaveGameName ) );
	}
#if LOADSAVEGAME_LOGTIME
	TimingLogWrite("Save ");
	TimingLogWrite(zSaveGameName);
	TimingLog("\nShutdown stuff", 10);
#endif

	// Interactive saves preserve the legacy delete-before-create behavior.
	// Dedicated scratch may intentionally shadow a same-name read-only Data or
	// package entry; FILE_CREATE_ALWAYS selects the campaign write profile.
	if( !dedicatedCampaign && FileExists( zSaveGameName ) )
	{
		if( !FileDelete( zSaveGameName ) )
		{
			ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR deleting old save");
			goto FAILED_TO_SAVE;
		}
	}

	if(!dedicatedCampaign && gGameExternalOptions.fEnableInventoryPoolQ)//dnl ch51 081009
		if(!SaveInventoryPoolQ(ubSaveGameID))
			goto FAILED_TO_SAVE;

	// create the save game file
	hFile = FileOpen( zSaveGameName, FILE_ACCESS_WRITE | FILE_CREATE_ALWAYS, FALSE );
	if( !hFile )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR creating new save");
		goto FAILED_TO_SAVE;
	}
	fSaveFileCreated = TRUE;

	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Just Opened File" );
	#endif





	//
	// If there are no enemy or civilians to save, we have to check BEFORE savinf the sector info struct because
	// the NewWayOfSavingEnemyAndCivliansToTempFile will RESET the civ or enemy flag AFTER they have been saved. 
	//
	NewWayOfSavingEnemyAndCivliansToTempFile( gWorldSectorX, gWorldSectorY, gbWorldSectorZ, TRUE, TRUE );
	NewWayOfSavingEnemyAndCivliansToTempFile( gWorldSectorX, gWorldSectorY, gbWorldSectorZ, FALSE, TRUE );







	//Get the sector value to save.
	GetBestPossibleSectorXYZValues( &SaveGameHeader.sSectorX, &SaveGameHeader.sSectorY, &SaveGameHeader.bSectorZ );

/*

	//if the current sector is valid
	if( IsJa2TacticalWorldLoaded() )
	{
		SaveGameHeader.sSectorX = gWorldSectorX;
		SaveGameHeader.sSectorY = gWorldSectorY;
		SaveGameHeader.bSectorZ = gbWorldSectorZ;
	}
	else if( ResolveSquadMember( iCurrentTacticalSquad, 0 ) && iCurrentTacticalSquad != NO_CURRENT_SQUAD )
	{
//		if( ResolveSquadMember( iCurrentTacticalSquad, 0 )->assignment().current() != IN_TRANSIT )
		{
			SaveGameHeader.sSectorX = ResolveSquadMember( iCurrentTacticalSquad, 0 )->deployment().sectorX();
			SaveGameHeader.sSectorY = ResolveSquadMember( iCurrentTacticalSquad, 0 )->deployment().sectorY();
			SaveGameHeader.bSectorZ = ResolveSquadMember( iCurrentTacticalSquad, 0 )->deployment().sectorZ();
		}
	}
	else
	{
		INT16					sSoldierCnt;
		TacticalActor		*pSoldier;
		INT16					bLastTeamID;
		INT8					bCount=0;
		BOOLEAN				fFoundAMerc=FALSE;

		// Set locator to first merc
		sSoldierCnt = gTacticalStatus.Team[ gbPlayerNum ].bFirstID;
		bLastTeamID = gTacticalStatus.Team[ gbPlayerNum ].bLastID;

		for ( ; sSoldierCnt <= bLastTeamID; sSoldierCnt++)
		{
			pSoldier = GetJa2SoldierRepository().resolve(sSoldierCnt);
			if (!pSoldier) continue;
			if( pSoldier->roster().active() )
			{
				if ( pSoldier->assignment().current() != IN_TRANSIT && !pSoldier->deployment().isBetweenSectors())
				{
					SaveGameHeader.sSectorX = pSoldier->deployment().sectorX();
					SaveGameHeader.sSectorY = pSoldier->deployment().sectorY();
					SaveGameHeader.bSectorZ = pSoldier->deployment().sectorZ();
					fFoundAMerc = TRUE;
					break;
				}
			}
		}

		if( !fFoundAMerc )
		{
			SaveGameHeader.sSectorX = gWorldSectorX;
			SaveGameHeader.sSectorY = gWorldSectorY;
			SaveGameHeader.bSectorZ = gbWorldSectorZ;
		}
	}
*/



	if( !SaveSaveGameHeaderToFile( hFile, SaveGameHeader ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing save game header");
		goto FAILED_TO_SAVE;
	}

	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Save Game Header" );
	#endif

	//CHRISL: Added here so we can get game options earlier in the load process
	FileWrite( hFile, &gGameOptions, sizeof( GAME_OPTIONS ), &uiNumBytesWritten );

	//
	//Save the gTactical Status array, plus the current sector location
	//

	// sevenfm: enable fInTopMessage if top bar is hidden, to correctly show it after loading game 
	if (bHideTopMessage)
		gTacticalStatus.combatUI.fInTopMessage = TRUE;

	if( !SaveTacticalStatusToSavedGame( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing tactical status");
		goto FAILED_TO_SAVE;
	}

	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Tactical Status" );
	#endif
#if LOADSAVEGAME_LOGTIME
	TimingLog("SaveTacticalStatusToSavedGame", 6);
#endif





	// save the game clock info
	if( !SaveGameClock( hFile, fPausedStateBeforeSaving, fLockPauseStateBeforeSaving ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing game clock");
		goto FAILED_TO_SAVE;
	}

	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Game Clock" );
	#endif




	// save the strategic events
	if( !SaveStrategicEventsToSavedGame( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing strategic events");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Strategic Events" );
	#endif



	if( !SaveLaptopInfoToSavedGame( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing laptop info");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Laptop Info" );
	#endif
#if LOADSAVEGAME_LOGTIME
	TimingLog("SaveLaptopInfoToSavedGame", 7);
#endif

	//
	// Save the merc profiles
	//
	if( !SaveMercProfiles( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing merc profiles");
		goto FAILED_TO_SAVE;
	}

	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Merc Profiles" );
	#endif




	//
	// Save the soldier structure
	//
	if( !SaveSoldierStructure( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing soldier structure");
		goto FAILED_TO_SAVE;
	}

	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Soldier Structure" );
	#endif
#if LOADSAVEGAME_LOGTIME
	TimingLog("SaveSoldierStructure", 8);
#endif


	//Save the Finaces Data file 
	if( !SaveFilesToSavedGame( FINANCES_DATA_FILE, hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing finances");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Finances Data File" );
	#endif



	//Save the history file
	if( !SaveFilesToSavedGame( HISTORY_DATA_FILE, hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing history");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "History file" );
	#endif



	//Save the Laptop File file
	if( !SaveFilesToSavedGame( FILES_DAT_FILE, hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing laptop files");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "The Laptop FILES file" );
	#endif




	//Save email stuff to save file
	if( !SaveEmailToSavedGame( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing email");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Email " );
	#endif



	//Save the strategic information
	if( !SaveStrategicInfoToSavedFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing strategic info");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Strategic Information" );
	#endif
#if LOADSAVEGAME_LOGTIME
	TimingLog("SaveStrategicInfoToSavedFile", 6);
#endif

	/*// Flugente: Save the strategic supply
	if( !SaveStrategicSupplyToSavedFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing strategic supply");
		goto FAILED_TO_SAVE;
	}
#ifdef JA2BETAVERSION
	SaveGameFilePosition( FileGetPos( hFile ), "Strategic Supply" );
#endif*/



	//save the underground information
	if( !SaveUnderGroundSectorInfoToSaveGame( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing underground info");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Underground Information" );
	#endif




	//save the squad info
	if( !SaveSquadInfoToSavedGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing squad info");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Squad Info" );
	#endif




	if( !SaveStrategicMovementGroupsToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing strategic movements");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Strategic Movement Groups" );
	#endif
#if LOADSAVEGAME_LOGTIME
	TimingLog("SaveStrategicMovementGroupsToSaveGameFile", 3);
#endif





	//Save all the map temp files from the maps\temp directory into the saved game file
	if( !SaveMapTempFilesToSavedGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing map temp files");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "All the Map Temp files" );
	#endif
#if LOADSAVEGAME_LOGTIME
	TimingLog("SaveMapTempFilesToSavedGameFile", 6);
#endif

	if( !SaveQuestInfoToSavedGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing quest info");
		goto FAILED_TO_SAVE;
	}
#ifdef JA2BETAVERSION
	SaveGameFilePosition( FileGetPos( hFile ), "Quest Info" );
#endif

	if ( !SaveLUAModderDataToSavedGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing lUA modder data" );
		goto FAILED_TO_SAVE;
	}
#ifdef JA2BETAVERSION
	SaveGameFilePosition( FileGetPos( hFile ), "LUA Modder Data" );
#endif

	if( !SaveOppListInfoToSavedGame( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing opplist");
		goto FAILED_TO_SAVE;
	}
#ifdef JA2BETAVERSION
	SaveGameFilePosition( FileGetPos( hFile ), "OppList info" );
#endif
		
	if( !SaveMapScreenMessagesToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing map screen messages");
		goto FAILED_TO_SAVE;
	}
#ifdef JA2BETAVERSION
	SaveGameFilePosition( FileGetPos( hFile ), "MapScreen Messages" );
#endif
	
	if( !SaveNPCInfoToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing NPC info");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "NPC Info" );
	#endif





	if( !SaveKeyTableToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing key table");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "KeyTable" );
	#endif




	if( !SaveTempNpcQuoteArrayToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing NPC quotes");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "NPC Temp Quote File" );
	#endif





	if( !SavePreRandomNumbersToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing pre random numbers");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "PreGenerated Random Files" );
	#endif





	if( !SaveSmokeEffectsToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing smoke effects");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Smoke Effect Structures" );
	#endif


	if( !SaveArmsDealerInventoryToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing arms dealer inventory");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Arms Dealers Inventory" );
	#endif



	if( !SaveGeneralInfo( hFile, uiResumeScreen ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR general info");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Misc. Info" );
	#endif



	if( !SaveMineStatusToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing mine status");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Mine Status" );
	#endif




	if( !SaveStrategicTownLoyaltyToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing town loyalty");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Town Loyalty" );
	#endif



	if( !SaveVehicleInformationToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing vehicle info");
		goto FAILED_TO_SAVE;
	}

#ifdef JA2BETAVERSION
	SaveGameFilePosition( FileGetPos( hFile ), "Vehicle Information" );
#endif

	// Flugente: militia movement
	if ( !SaveMilitiaMovementInformationToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing militia movement" );
		goto FAILED_TO_SAVE;
	}

#ifdef JA2BETAVERSION
	SaveGameFilePosition( FileGetPos( hFile ), "Militia Movement" );
#endif
#if LOADSAVEGAME_LOGTIME
	TimingLog("SaveMilitiaMovementInformationToSaveGameFile", 2);
#endif

	if( !SaveBulletStructureToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing bullet structure");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Bullet Information" );
	#endif



	if( !SavePhysicsTableToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing physics table");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Physics Table" );
	#endif
		

	if( !SaveAirRaidInfoToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing air raid info");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Air Raid Info" );
	#endif


	if( !SaveTeamTurnsToTheSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing team turns");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Team Turn Info" );
	#endif



	if( !SaveExplosionTableToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing explosions");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Explosion Table" );
	#endif



	if( !SaveCreatureDirectives( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing creature directives");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Creature Spreading" );
	#endif


	if( !SaveStrategicStatusToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing strategic status");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Strategic Status" );
	#endif



	if( !SaveStrategicAI( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing strategic AI");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Strategic AI" );
	#endif


	if( !SaveLightEffectsToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing light effects");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Lighting Effects" );
	#endif


	if( !SaveWatchedLocsToSavedGame( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing watched locs");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Watched Locs Info" );
	#endif

	if( !SaveItemCursorToSavedGame( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing item cursor");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "ItemCursor Info" );
	#endif

	if( !SaveCivQuotesToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing civ quotes");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Civ Quote System" );
	#endif

	if( !SaveBackupNPCInfoToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing backup NPC info");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Backed up NPC Info" );
	#endif

	if ( !SaveMeanwhileDefsFromSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing meanwhiles");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Meanwhile Definitions" );
	#endif

	// save meanwhiledefs

	if ( !SaveSchedules( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing schedules");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Schedules" );
	#endif

		// Save extra vehicle info
	if ( !NewSaveVehicleMovementInfoToSavedGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing vehicle movement info");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION

	SaveGameFilePosition( FileGetPos( hFile ), "Vehicle Movement Stuff" );
	#endif


	// Save contract renewal sequence stuff
	if ( !SaveContractRenewalDataToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing contract renewal");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
	SaveGameFilePosition( FileGetPos( hFile ), "Contract Renewal Data" );
	#endif


	// Save leave list stuff
	if ( !SaveLeaveItemList( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing leave items list");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
	SaveGameFilePosition( FileGetPos( hFile ), "leave list" );
	#endif


	//do the new way of saving bobbyr mail order items
	if( !NewWayOfSavingBobbyRMailOrdersToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing mail orders");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
	SaveGameFilePosition( FileGetPos( hFile ), "New way of saving Bobby R mailorders" );
	#endif

	// Dealtar: New shipment system data
	if(!gPostalService.SaveShipmentListToSaveGameFile(hFile))
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing mail orders");
		goto FAILED_TO_SAVE;
	}
	
	// Keep one save stream layout for every runtime campaign.
	if( !SaveJa25SaveInfoToSaveGame( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"Ja25 Save info Struct");
		goto FAILED_TO_SAVE;
	}

	//Save the tactical info
	if( !SaveJa25TacticalInfoToSaveGame( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"Ja25 Tactical info");
		goto FAILED_TO_SAVE;
	}
	//New profiles by Jazz
	if( !SaveNewMercsToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing mercs profiles");
		goto FAILED_TO_SAVE;
	}
	#ifdef JA2BETAVERSION
	SaveGameFilePosition( FileGetPos( hFile ), "New Mercs Profiles" );
	#endif
	
	//save lua global
	if( !SaveLuaGlobalToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing lua global");
		goto FAILED_TO_SAVE;
	}
	
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Lua global" );
	#endif
#if LOADSAVEGAME_LOGTIME
	TimingLog("SaveLuaGlobalToSaveGameFile", 7);
#endif

	if( !SaveDataSaveToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing save data");
		goto FAILED_TO_SAVE;

	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Save Data" );
	#endif	

	}
	
	if( !SaveNewEmailDataToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing save data");
		goto FAILED_TO_SAVE;

	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Save New Email Data" );
	#endif	

	}

	if( !SaveHiddenTownToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing hidden town");
		goto FAILED_TO_SAVE;

	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Hidden Town" );
	#endif	

	}
	
	if( !SaveBriefingRoomToSaveGameFile( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing Briefing Room");
		goto FAILED_TO_SAVE;

	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Briefing Room" );
	#endif	

	}

	if ( !SaveEncyclopediaItemVisibility( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing Encyclopedia item visibility" );
		goto FAILED_TO_SAVE;
	#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile), "Encyclopedia item visibility" );
	#endif
	}

	// Flugente: campaign stats
	if( !gCampaignStats.Save( hFile ) || !gCurrentIncident.Save( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing Campaign Stats");
		goto FAILED_TO_SAVE;
#ifdef JA2BETAVERSION
		SaveGameFilePosition( FileGetPos( hFile ), "Campaign Stats" );
#endif	
	}

	// Flugente: dynamic dialogue
	if ( !SaveDynamicDialogue( hFile  ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing Dynamic Dialogue" );
		goto FAILED_TO_SAVE;
	}

	// Flugente: PMC
	if ( !SavePMC( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing PMC data" );
		goto FAILED_TO_SAVE;
	}

	// Flugente: enemy helicopters
	if ( !SaveASDData( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing Arulco special division data" );
		goto FAILED_TO_SAVE;
	}

	// Flugente: individual militia
	if ( !SaveIndividualMilitiaData( hFile ) )
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing individual militia data" );
		goto FAILED_TO_SAVE;
	}

	if (!RebelCommand::Save(hFile))
	{
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"ERROR writing rebel command data" );
		goto FAILED_TO_SAVE;
	}
#if LOADSAVEGAME_LOGTIME
	TimingLog("File read done", 10);
#endif

	//Close the saved game file
	FileClose( hFile );
	hFile = 0;

	// Runtime/package state is part of the save contract. A file that cannot be
	// sealed as one complete container is removed and reported as a failed save.
	{
		const RuntimeSaveCommitResult runtimeSave = CommitRuntimeSave(
			gameContext, zSaveGameName, std::move( preparedRuntimeSave ),
			runtimeSaveExecution );
		// CommitRuntimeSave owns the container path from this point onward: on
		// failure it removes the incomplete container while the RNG guard is
		// still armed, and on success it publishes the sealed container.
		fSaveFileCreated = FALSE;
		if ( !runtimeSave )
		{
			try
			{
				GetGameContext().log().write( LogRecord{
					LogSeverity::Error, "runtime-save",
					"Could not seal runtime save " +
						std::string( zSaveGameName ) + " (checkpoint " +
						std::to_string( static_cast<int>( runtimeSave.checkpointError ) ) +
						", policy " + std::to_string(
							static_cast<int>( runtimeSave.policyError ) ) +
						", capture " + std::to_string(
							static_cast<int>( runtimeSave.packageCaptureError ) ) +
						", archive " + std::to_string(
							static_cast<int>( runtimeSave.packageArchiveError ) ) +
						", container " + std::to_string(
							static_cast<int>( runtimeSave.containerError ) ) +
						(runtimeSave.packageId.empty() ? ")" :
							", package " + runtimeSave.packageId + ")") } );
			}
			catch ( ... ) {}
			goto FAILED_TO_SAVE;
		}
	}

	if (!dedicatedCampaign)
	{
		if (ubSaveGameID == SAVE__END_TURN_NUM)
		{
			if (guiLastSaveGameNum == 0)
				gGameSettings.bLastSavedGameSlot = SAVE__END_TURN_NUM_1;
			else
				gGameSettings.bLastSavedGameSlot = SAVE__END_TURN_NUM_2;
		}
		else if ( ubSaveGameID >= 0 && (ubSaveGameID != SAVE__ASSERTION_FAILURE || ubSaveGameID != EARLIST_SPECIAL_SAVE))
			gGameSettings.bLastSavedGameSlot = ubSaveGameID;
		else
			gGameSettings.bLastSavedGameSlot = -1;
		SaveGameSettings();
		SaveFeatureFlags();

		if( ubSaveGameID == 0 )
			ScreenMsg( FONT_MCOLOR_WHITE, MSG_INTERFACE, pMessageStrings[ MSG_SAVESUCCESS ] );
		else if( ubSaveGameID != SAVE__END_TURN_NUM )
			ScreenMsg( FONT_MCOLOR_WHITE, MSG_INTERFACE, pMessageStrings[ MSG_SAVESLOTSUCCESS ] );

		#ifdef NEWMUSIC
		if ( GetMusicMode() == MUSIC_TACTICAL_NOTHING && MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalNothing[gbWorldSectorZ] != -1 )
			SetMusicModeID( GetMusicMode(), MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalNothing[gbWorldSectorZ] );
		else if ( GetMusicMode() == MUSIC_TACTICAL_ENEMYPRESENT && MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalTensor[gbWorldSectorZ] != -1 )
			SetMusicModeID( GetMusicMode(), MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalTensor[gbWorldSectorZ] );
		else if ( GetMusicMode() == MUSIC_TACTICAL_BATTLE && MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalBattle[gbWorldSectorZ] != -1 )
			SetMusicModeID( GetMusicMode(), MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalBattle[gbWorldSectorZ] );
		else if ( GetMusicMode() == MUSIC_TACTICAL_VICTORY && MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalVictory[gbWorldSectorZ] != -1 )
			SetMusicModeID( GetMusicMode(), MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalVictory[gbWorldSectorZ] );
		else
		#endif
		SetMusicMode( GetMusicMode() );
	}

	//Unset the fact that we are saving a game
	gTacticalStatus.uiFlags &= ~LOADING_SAVED_GAME;

	// Interactive saves retain their legacy post-save unpause behavior. A
	// service checkpoint only undoes a pause that this invocation introduced.
	if ( !dedicatedCampaign || fWePausedIt )
		UnPauseAfterSaveGame();

	#ifdef JA2BETAVERSION
		InitShutDownMapTempFileTest( FALSE, "SaveMapTempFile", ubSaveGameID );
	#endif

	#ifdef JA2BETAVERSION
		ValidateSoldierInitLinks( 2 );
	#endif

	//Check for enough free hard drive space
	if (!dedicatedCampaign)
		NextLoopCheckForEnoughFreeHardDriveSpace();

	alreadySaving = false;

#if LOADSAVEGAME_LOGTIME
	TimingLog("Update functions", 9);
	TimingLogTotalTime("SaveSavedGame total", 9);
	TimingLogStop();
#endif
	return( TRUE );

	//if there is an error saving the game
FAILED_TO_SAVE:
#ifdef JA2BETAVERSION
	if ( hFile )
		SaveGameFilePosition( FileGetPos( hFile ), "Failed to Save!!!" );
#endif
#if LOADSAVEGAME_LOGTIME
	TimingLogStop();
#endif

	if ( hFile )
	{
		FileClose( hFile );
		hFile = 0;
	}

	if ( fSaveFileCreated )
	{
		try
		{
			GetGameContext().persistence().storage().remove( zSaveGameName );
		}
		catch ( ... ) {}
	}

	// A failed save must not leave tactical input in the global load/save state.
	gTacticalStatus.uiFlags &= ~LOADING_SAVED_GAME;

	// Keep strict RNG ownership armed until the serializer file and every
	// failure-owned save artifact are closed or removed.
	{
		const auto runtimeRollback = runtimeSaveExecution.rollback();
		if (!runtimeRollback)
		{
			try
			{
				gameContext.log().write(LogRecord{
					LogSeverity::Error, "runtime-save",
					"Runtime save execution rollback failed"});
			}
			catch (...) {}
		}
	}

	if ( fWePausedIt )
	{
		UnPauseAfterSaveGame();
	}

	//Delete the failed attempt at saving
#if 0
	// 0verhaul:	Temporarily disabled to try to troubleshoot save game problems
	DeleteSaveGameNumber( ubSaveGameID );
#endif

	//Put out an error message
	if (!dedicatedCampaign)
		ScreenMsg( FONT_MCOLOR_WHITE, MSG_INTERFACE, zSaveLoadText[SLG_SAVE_GAME_ERROR] );

	#ifdef JA2BETAVERSION
		InitShutDownMapTempFileTest( FALSE, "SaveMapTempFile", ubSaveGameID );
	#endif

	//Check for enough free hard drive space
	if (!dedicatedCampaign)
		NextLoopCheckForEnoughFreeHardDriveSpace();

#ifdef JA2BETAVERSION
	if( fDisableDueToBattleRoster || fDisableMapInterfaceDueToBattle )
	{
		gubReportMapscreenLock = 2;
	}
#endif

	Assert(guiCurrentSaveGameVersion == SAVE_GAME_VERSION);
	guiCurrentSaveGameVersion = SAVE_GAME_VERSION;

	alreadySaving = false;
	return( FALSE );
}

BOOLEAN SaveGame(int ubSaveGameID, CHAR16* pGameDesc)
{
	if (IsDedicatedCampaignPersistenceRequested()) return FALSE;
	// A co-op client has a copy of the server's campaign, not one of its own.
	if (gLaptopGate.mirror) return FALSE;
	return SaveGameToPathImpl(ubSaveGameID, pGameDesc, nullptr,
		LegacySaveInvocation::Interactive);
}

bool SaveDedicatedCampaignGame(DedicatedCampaignSlot slot) noexcept
{
	try
	{
		const int legacySlot = DedicatedLegacySaveSlot(slot);
		if (legacySlot < 0) return false;
		CHAR16 description[] = L"Dedicated campaign checkpoint";
		return SaveGameToPathImpl(legacySlot, description,
			DedicatedCampaignLogicalScratch(slot),
			LegacySaveInvocation::DedicatedCampaign) == TRUE;
	}
	catch (...)
	{
		return false;
	}
}

bool ValidateDedicatedCampaignGame(DedicatedCampaignSlot slot) noexcept
{
	try
	{
		if (DedicatedLegacySaveSlot(slot) < 0) return false;
		GameContext& context = GetGameContext();
		RuntimeLoadExecutionGuard runtimeLoadExecution =
			BeginRuntimeLoadExecution(
				context, RuntimeSavePolicy::DedicatedDeterministic);
		const PreparedRuntimeLoad prepared = PrepareRuntimeLoad(
			context, DedicatedCampaignLogicalScratch(slot),
			runtimeLoadExecution);
		const auto runtimeRollback = runtimeLoadExecution.rollback();
		return static_cast<bool>(prepared) &&
			static_cast<bool>(runtimeRollback);
	}
	catch (...)
	{
		return false;
	}
}



UINT32 guiBrokenSaveGameVersion = 0;
extern int gEnemyPreservedTempFileVersion[256];
extern int gCivPreservedTempFileVersion[256];


static BOOLEAN LoadSavedGameFromPathImpl(int ubSavedGameID,
	const char* logicalVfsPath, LegacySaveInvocation invocation)
{
	const bool dedicatedCampaign =
		invocation == LegacySaveInvocation::DedicatedCampaign;
	HWFILE	hFile = 0;
	SAVED_GAME_HEADER SaveGameHeader;
	UINT32	uiNumBytesRead=0;

	INT16 sLoadSectorX;
	INT16 sLoadSectorY;
	INT8 bLoadSectorZ;
	CHAR8		zSaveGameName[ MAX_PATH ];
	UINT32 uiRelStartPerc;
	UINT32 uiRelEndPerc;
	PreparedRuntimeLoad preparedRuntimeLoad;
	// Dedicated campaign loads rebuild the world from the save, then restore the
	// campaign stream from it; the rebuild draws from a private fixed stream.
	std::optional<ScopedReconstructionRandom> reconstructionRandom;

#ifdef JA2BETAVERSION
	gfDisplaySaveGamesNowInvalidatedMsg = FALSE;
#endif

	if (dedicatedCampaign)
	{
		if (!ExactDedicatedScratch(ubSavedGameID, logicalVfsPath))
			return FALSE;
	}
	else
	{
		// Interactive loading retains the save-screen presence gate.
		if( ubSavedGameID < 0 )
			return( FALSE );
		if( ubSavedGameID >= SAVE__END_TURN_NUM )
		{
			if( ubSavedGameID != SAVE__END_TURN_NUM )
				return( FALSE );
		}
		else if( !gbSaveGameArray[ ubSavedGameID ] )
			return( FALSE );
	}

	if (dedicatedCampaign)
	{
		const int length = std::snprintf(zSaveGameName,
			sizeof(zSaveGameName), "%s", logicalVfsPath);
		if (length <= 0 || static_cast<std::size_t>(length) >= sizeof(zSaveGameName))
			return FALSE;
	}
	else
	{
		CreateSavedGameFileNameFromNumber(
			ubSavedGameID, zSaveGameName, sizeof( zSaveGameName ) );
	}
	GameContext& gameContext = GetGameContext();
	RuntimeLoadExecutionGuard runtimeLoadExecution =
		BeginRuntimeLoadExecution(gameContext, dedicatedCampaign
			? RuntimeSavePolicy::DedicatedDeterministic
			: RuntimeSavePolicy::Interactive);
	auto failRuntimeLoad = [&]() -> BOOLEAN
	{
		if (hFile)
		{
			FileClose(hFile);
			hFile = 0;
		}
		gTacticalStatus.uiFlags &= ~LOADING_SAVED_GAME;
		const auto runtimeRollback = runtimeLoadExecution.rollback();
		if (!runtimeRollback)
		{
			try
			{
				gameContext.log().write(LogRecord{
					LogSeverity::Error, "runtime-save",
					"Runtime load execution rollback failed"});
			}
			catch (...) {}
		}
		return FALSE;
	};
	if (!runtimeLoadExecution) return failRuntimeLoad();
	// Dedicated cold-load reconstruction allocates soldier and static NPC faces
	// while the runtime transaction requires the canonical simulation stream to
	// remain untouched. Face timing is presentation-only, so derive it from the
	// loaded profiles for this synchronous scope. Interactive loads retain the
	// established randomized timing.
	ScopedSavedGameFaceReconstruction faceReconstruction(dedicatedCampaign);
	preparedRuntimeLoad = PrepareRuntimeLoad(
		gameContext, zSaveGameName, runtimeLoadExecution );
	if ( !preparedRuntimeLoad )
	{
		try
		{
			GetGameContext().log().write( LogRecord{
				LogSeverity::Error, "runtime-save",
				"Runtime save preflight rejected " + std::string( zSaveGameName ) +
					" (container " + RuntimeSaveContainerLoadErrorName(
						preparedRuntimeLoad.containerError ) +
					", checkpoint " + RuntimeCheckpointLoadErrorName(
						preparedRuntimeLoad.checkpointError ) +
					", packages " + PackageSaveArchiveLoadErrorName(
						preparedRuntimeLoad.packageArchiveError ) +
					", policy " + std::to_string( static_cast<int>(
						preparedRuntimeLoad.policyError ) ) +
					", contract " + std::to_string( static_cast<int>(
						preparedRuntimeLoad.packageContractError ) ) +
					(preparedRuntimeLoad.packageId.empty() ? ")" :
						", package " + preparedRuntimeLoad.packageId + ")") } );
		}
		catch ( ... ) {}
		if (!dedicatedCampaign)
			ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR,
				L"This save is not a valid save for the active engine and package stack; see the log." );
		return failRuntimeLoad();
	}
	// After the preflight: it resolves the canonical campaign stream itself.
	if (dedicatedCampaign) reconstructionRandom.emplace();

#ifdef LOADSAVEGAME_LOGTIME
	TimingLogInitialize("TimeLog_LoadSavedGame.txt");
#endif
	
	uiRelStartPerc = uiRelEndPerc =0;

	TrashAllSoldiers( );

	//Empty the dialogue Queue cause someone could still have a quote in waiting
	EmptyDialogueQueue( );

	//Reset Jerry Quotes  JA25UB
	if ( IsUnfinishedBusinessCampaign() && gGameUBOptions.JerryQuotes == TRUE )
	{
		HandleJerryMiloQuotes( TRUE );
	}

	//If there is someone talking, stop them
	StopAnyCurrentlyTalkingSpeech( );
	
	ZeroAnimSurfaceCounts( );

	ShutdownNPCQuotes();
	
	SetFastForwardMode(FALSE); // FF can sometimes be active if quick-load during AI turn transition
	SetClockSpeedPercent(gGameExternalOptions.fClockSpeedPercent);	// sevenfm: set default clock speed

	//very small TODO
	//Bugfix = Stop the chopter sound


#ifdef JA2BETAVERSION
	//AssertMsg( uiSizeOfGeneralInfo == 1024, String( "Saved General info is NOT 1024, it is %d.	DF 1.", uiSizeOfGeneralInfo ) );
#endif

	#ifdef JA2BETAVERSION
		InitShutDownMapTempFileTest( TRUE, "LoadMapTempFile", ubSavedGameID );
	#endif


	//Used in mapescreen to disable the annoying 'swoosh' transitions
	gfDontStartTransitionFromLaptop = TRUE;

	// Reset timer callbacks
	gpCustomizableTimerCallback = NULL;

	gubSaveGameLoc = ubSavedGameID;
#ifdef JA2BETAVERSION
	InitLoadGameFilePosition();
#endif

	//Set the fact that we are loading a saved game
	gTacticalStatus.uiFlags |= LOADING_SAVED_GAME;

	//Trash the existing world.	This is done to ensure that if we are loading a game that doesn't have 
	//a world loaded, that we trash it beforehand -- else the player could theoretically enter that sector
	//where it would be in a pre-load state.	
	TrashWorld();

	// Lesh: To kill memory leaks during re-loading a saved game
	//		release strategic layer resources
	ShutdownStrategicLayer();
	FreeGlobalMessageList();

	//Deletes all the Temp files in the Maps\Temp directory
	InitTacticalSave( TRUE );

	// ATE; Added to empry dialogue q
	EmptyDialogueQueue( );

#if LOADSAVEGAME_LOGTIME
	TimingLogWrite("Load ");
	TimingLogWrite(zSaveGameName);
	TimingLog("\nShutdown stuff", 10);
#endif

	// open the save game file
	hFile = FileOpen( zSaveGameName, FILE_ACCESS_READ | FILE_OPEN_EXISTING, FALSE );
	if( !hFile )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("FileOpen failed" ) );
		return failRuntimeLoad();
	}

	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Just Opened File" );
	#endif


	//Load the Save Game header file
	if( !LoadSaveGameHeaderFromFile( hFile, SaveGameHeader ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("Loading Save Game Header failed" ) );
		return failRuntimeLoad();
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Save Game Header" );
	#endif

	guiJA2EncryptionSet = CalcJA2EncryptionSet( &SaveGameHeader );
	guiCurrentSaveGameVersion = SaveGameHeader.uiSavedGameVersion;
	guiBrokenSaveGameVersion = SaveGameHeader.uiSavedGameVersion;

	// Save-format v2 is a clean break: saves older than PORTABLE_SAVE_FORMAT were
	// written with the old raw-memory-dump layout and cannot be read by the
	// portable deserializers. Reject them here, up front, before any
	// format-dependent reads -- otherwise their bytes would be mis-read as v2 and
	// corrupt memory / crash. (uiSavedGameVersion is the first field in the file,
	// so it reads correctly regardless of the rest of the header layout.)
	if( guiCurrentSaveGameVersion < PORTABLE_SAVE_FORMAT )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("Save is older than the portable save format (v%d < %d) -- rejected", guiCurrentSaveGameVersion, PORTABLE_SAVE_FORMAT ) );
		return failRuntimeLoad();
	}

	// WANNE: Store the info
	lastLoadedSaveGameDay = SaveGameHeader.uiDay;
	lastLoadedSaveGameHour = SaveGameHeader.ubHour;

	if(guiCurrentSaveGameVersion >= MOVED_GENERAL_INFO)
	{
		FileRead(hFile, &gGameOptions, sizeof( GAME_OPTIONS ), &uiNumBytesRead );
		// A co-op campaign keeps the 1.13 features it was started with.
		if (dedicatedCampaign) RestoreCampaignFeatures();
	}
	else
	{
		// CHRISL: We need to know what inventory system we're using early on
		if(SaveGameHeader.uiSavedGameVersion < NIV_SAVEGAME_DATATYPE_CHANGE)
			SaveGameHeader.sInitialGameOptions.ubInventorySystem = 0;
		
		gGameOptions.ubInventorySystem = SaveGameHeader.sInitialGameOptions.ubInventorySystem;
		gGameOptions.ubAttachmentSystem = SaveGameHeader.sInitialGameOptions.ubAttachmentSystem;
	}

	// Have to initialize map UI Coordinates, because inventory panel layout location depends on them.
	initMapViewAndBorderCoordinates();
	if((UsingNewInventorySystem() == true))
	{
		if(IsNIVModeValid(true) == FALSE){
			// Only load NewInv in higher screen res
			return failRuntimeLoad();
		}
		InitInventoryNew();
		InitNewInventorySystem();
		InitializeSMPanelCoordsNew();
		InitializeInvPanelCoordsNew();
	}
	else
	{
		if(UsingNewAttachmentSystem()==true)
			return failRuntimeLoad();

		InitInventoryOld();
		InitOldInventorySystem();
		InitializeSMPanelCoordsOld();
		InitializeInvPanelCoordsOld();
	}

	if ((gGameOptions.ubSquadSize == 8 && iResolution < _800x600) || 
		(gGameOptions.ubSquadSize == 10 && iResolution < _1280x720))
	{
		return failRuntimeLoad();
	}

	//if the player is loading up an older version of the game, and the person DOESNT have the cheats on, 
	if( guiCurrentSaveGameVersion < 65 && !CHEATER_CHEAT_LEVEL( ) )
	{
#ifdef JA2BETAVERSION
		gfDisplaySaveGamesNowInvalidatedMsg = TRUE;
#endif
		//Fail loading the save
		return failRuntimeLoad();
	}

	//Store the loading screenID that was saved
	gubLastLoadingScreenID = SaveGameHeader.ubLoadScreenID;


/*
	if( !LoadGeneralInfo( hFile ) )
	{
		return failRuntimeLoad();
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Misc info" );
	#endif
*/



	//Load the gtactical status structure plus the current sector x,y,z
	if( !LoadTacticalStatusFromSavedGame( hFile ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadTacticalStatusFromSavedGame failed" ) );
		return failRuntimeLoad();
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Tactical Status" );
	#endif
#if LOADSAVEGAME_LOGTIME
		TimingLog("LoadTacticalStatusFromSavedGame", 6);
#endif


	//This gets reset by the above function
	gTacticalStatus.uiFlags |= LOADING_SAVED_GAME;


	//Load the game clock ingo
	if( !LoadGameClock( hFile ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadGameClock failed" ) );
		return failRuntimeLoad();
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Game Clock" );
	#endif


	//if we are suppose to use the alternate sector
	if( SaveGameHeader.fAlternateSector )
	{
		SetSectorFlag( gWorldSectorX, gWorldSectorY, gbWorldSectorZ, SF_USE_ALTERNATE_MAP );
		gfUseAlternateMap = TRUE;
	}

	//Re-init the heli gridnos and time..
	InitializeHeliGridnoAndTime( TRUE );

	for (int x = 0; x < 256; ++x) {
		gEnemyPreservedTempFileVersion[x] = guiCurrentSaveGameVersion;
		gCivPreservedTempFileVersion[x] = guiCurrentSaveGameVersion;
	}

	//if the world was loaded when saved, reload it, otherwise dont
	if( SaveGameHeader.fWorldLoaded || guiCurrentSaveGameVersion < 50 )
	{
		//Get the current world sector coordinates
		sLoadSectorX = gWorldSectorX;
		sLoadSectorY = gWorldSectorY;
		bLoadSectorZ = gbWorldSectorZ;

		// This will guarantee that the sector will be loaded
		SetJa2TacticalWorldDepth(-1);


		//if we should load a sector ( if the person didnt just start the game game )
		if( ( gWorldSectorX != 0 ) && ( gWorldSectorY != 0 ) )
		{
			//Load the sector
			SetCurrentWorldSector( sLoadSectorX, sLoadSectorY, bLoadSectorZ );
		}
	}
	else
	{ //By clearing these values, we can avoid "in sector" checks -- at least, that's the theory.
		SetJa2TacticalWorldSector(0, 0, gbWorldSectorZ);

		//Since there is no 
		if( SaveGameHeader.sSectorX == -1 || SaveGameHeader.sSectorY == -1 || SaveGameHeader.bSectorZ == -1 )
			gubLastLoadingScreenID = LOADINGSCREEN_HELI;
		else
			gubLastLoadingScreenID = GetLoadScreenID( SaveGameHeader.sSectorX, SaveGameHeader.sSectorY, SaveGameHeader.bSectorZ );

		BeginLoadScreen();
	}

	CreateLoadingScreenProgressBar(FALSE);
	SetProgressBarColor( 0, 0, 0, 150 );

#ifdef JA2BETAVERSION
	//set the font
	SetProgressBarMsgAttributes( 0, FONT12ARIAL, FONT_MCOLOR_WHITE, 0 );

	//
	// Set the tile so we don see the text come up
	//

	//if the world is unloaded, we must use the save buffer for the text
	if( SaveGameHeader.fWorldLoaded )
		SetProgressBarTextDisplayFlag( 0, TRUE, TRUE, FALSE );
	else
		SetProgressBarTextDisplayFlag( 0, TRUE, TRUE, TRUE );
#endif

	uiRelStartPerc = 0;

	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Strategic Events..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;

	//load the game events
	if( !LoadStrategicEventsFromSavedGame( hFile ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadStrategicEventsFromSavedGame failed" ) );
		return failRuntimeLoad();
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Strategic Events" );
	#endif

	// anv: we need to rebuild ambient sounds now, as those added when loading tileset are removed
	// in LoadStrategicEventsFromSavedGame
	// A cold strategic checkpoint has no tactical tileset (the ID is -1).
	// Rebuild only the ambience belonging to a world actually loaded above.
	if (IsJa2TacticalWorldLoaded())
	{
		if (giCurrentTilesetID < 0 || giCurrentTilesetID >= MAX_TILESETS)
			return failRuntimeLoad();
		HandleNewSectorAmbience(gTilesets[giCurrentTilesetID].ubAmbientID);
	}

	uiRelEndPerc += 0;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Laptop Info" );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;



	if( !LoadLaptopInfoFromSavedGame( hFile ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadLaptopInfoFromSavedGame failed" ) );
		return failRuntimeLoad();
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Laptop Info" );
	#endif

#if LOADSAVEGAME_LOGTIME
	TimingLog("LoadLaptopInfoFromSavedGame", 7);
#endif

	uiRelEndPerc += 0;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Merc Profiles..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;

	//
	// Load all the saved Merc profiles
	//
	if( !LoadSavedMercProfiles( hFile ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadSavedMercProfiles failed" ) );
		return failRuntimeLoad();
	}

	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Merc Profiles" );
	#endif



	uiRelEndPerc += 30;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Soldier Structure..." );
	uiRelStartPerc = uiRelEndPerc;


	//
	// Load the soldier structure info
	// 
	if( !LoadSoldierStructure( hFile ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadSoldierStructure failed" ) );
		return failRuntimeLoad();
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Soldier Structure" );
	#endif

#if LOADSAVEGAME_LOGTIME
	TimingLog("LoadSoldierStructure", 8);
#endif

	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Finances Data File..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;


	//
	// Load the Finances Data and write it to a new file
	//
	if( !LoadFilesFromSavedGame( FINANCES_DATA_FILE, hFile ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadFilesFromSavedGame FINANCES_DATA_FILE failed" ) );
		return failRuntimeLoad();
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Finances Data File" );
	#endif




	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"History File..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;


	//
	// Load the History Data and write it to a new file
	//
	if( !LoadFilesFromSavedGame( HISTORY_DATA_FILE, hFile ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadFilesFromSavedGame HISTORY_DATA_FILE failed" ) );
		return failRuntimeLoad();
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "History File" );
	#endif


	

	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"The Laptop FILES file..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;


	//
	// Load the Files Data and write it to a new file
	//
	if( !LoadFilesFromSavedGame( FILES_DAT_FILE, hFile ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadFilesFromSavedGame FILES_DAT_FILE failed" ) );
		return failRuntimeLoad();
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "The Laptop FILES file" );
	#endif



	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Email..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;


	// Load the data for the emails
	if( !LoadEmailFromSavedGame( hFile ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadEmailFromSavedGame failed" ) );
		return failRuntimeLoad();
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Email" );
	#endif



	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Strategic Information..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;



	//Load the strategic Information
	if( !LoadStrategicInfoFromSavedFile( hFile ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadStrategicInfoFromSavedFile failed" ) );
		return failRuntimeLoad();
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Strategic Information" );
	#endif

	/*// Flugente: Load strategic supply data
	if( !LoadStrategicSupplyFromSavedFile( hFile ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadStrategicSupplyFromSavedFile failed" ) );
		return failRuntimeLoad();
	}
#ifdef JA2BETAVERSION
	LoadGameFilePosition( FileGetPos( hFile ), "Strategic Supply" );
#endif*/

	if ( IsUnfinishedBusinessCampaign() )
	{
			MakeBadSectorListFromMapsOnHardDrive( TRUE );
			LetLuaMakeBadSectorListFromMapsOnHardDrive( 0 );
	}

#if LOADSAVEGAME_LOGTIME
	TimingLog("LoadStrategicInfoFromSavedFile", 6);
#endif

	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"UnderGround Information..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;


	//Load the underground information
	if( !LoadUnderGroundSectorInfoFromSavedGame( hFile ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadUnderGroundSectorInfoFromSavedGame failed" ) );
		return failRuntimeLoad();
	}
#ifdef JA2BETAVERSION
	LoadGameFilePosition( FileGetPos( hFile ), "UnderGround Information" );
#endif

	// Flugente: at this point we need to reevaluate the fortification costs, as the fortification plan may have changed
	UpdateFortificationPossibleAmount();

	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Squad Info..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;


	// Load all the squad info from the saved game file 
	if( !LoadSquadInfoFromSavedGameFile( hFile ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadSquadInfoFromSavedGameFile failed" ) );
		return failRuntimeLoad();
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Squad Info" );
	#endif


	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Strategic Movement Groups..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;


	//Load the group linked list
	if( !LoadStrategicMovementGroupsFromSavedGameFile( hFile ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadStrategicMovementGroupsFromSavedGameFile failed" ) );
		return failRuntimeLoad();
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Strategic Movement Groups" );
	#endif

	ValidateStrategicGroups();

#if LOADSAVEGAME_LOGTIME
	TimingLog("LoadStrategicMovementGroupsFromSavedGameFile", 2);
#endif

	uiRelEndPerc += 30;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"All the Map Temp files..." );
	uiRelStartPerc = uiRelEndPerc;


	// Load all the map temp files from the saved game file into the maps\temp directory
	if( !LoadMapTempFilesFromSavedGameFile( hFile ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadMapTempFilesFromSavedGameFile failed" ) );
		return failRuntimeLoad();
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "All the Map Temp files" );
	#endif

#if LOADSAVEGAME_LOGTIME
	TimingLog("LoadMapTempFilesFromSavedGameFile", 5);
#endif

	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Quest Info..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;

	if( guiCurrentSaveGameVersion < QUESTS_DATATYPE_CHANGE )
	{
		if( !LoadQuestInfoFromSavedGameFile( hFile, MAX_OLD_QUESTS ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadQuestInfoFromSavedGameFile failed" ) );
			return failRuntimeLoad();
		}
		#ifdef JA2BETAVERSION
			LoadGameFilePosition( FileGetPos( hFile ), "Quest Info" );
		#endif
	}
	else
	{
		if( !LoadQuestInfoFromSavedGameFile( hFile, MAX_QUESTS ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadQuestInfoFromSavedGameFile failed" ) );
			return failRuntimeLoad();
		}
		#ifdef JA2BETAVERSION
			LoadGameFilePosition( FileGetPos( hFile ), "Quest Info" );
		#endif
	}

	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"LUA Modder Data..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;

	if ( guiCurrentSaveGameVersion >= LUA_MODDERDATA )
	{
		if ( !LoadLUAModderDataFromSavedGameFile( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String( "LoadLUAModderDataFromSavedGameFile failed" ) );
			return failRuntimeLoad();
		}
#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "LUA Modder Data" );
#endif
	}
	else
	{
		//Init LUA Modder Data
		InitLUAModderData();
	}

	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"OppList Info..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;


	if( !LoadOppListInfoFromSavedGame( hFile ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadOppListInfoFromSavedGame failed" ) );
		return failRuntimeLoad();
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "OppList Info" );
	#endif




	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"MapScreen Messages..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;



	if( !LoadMapScreenMessagesFromSaveGameFile( hFile ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadMapScreenMessagesFromSaveGameFile failed" ) );
		return failRuntimeLoad();
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "MapScreen Messages" );
	#endif



	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"NPC Info..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;



	if( !LoadNPCInfoFromSavedGameFile( hFile, guiCurrentSaveGameVersion ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadNPCInfoFromSavedGameFile failed" ) );
		return failRuntimeLoad();
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "NPC Info" );
	#endif



	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"KeyTable..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;



	if( !LoadKeyTableFromSaveedGameFile( hFile, guiCurrentSaveGameVersion ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadKeyTableFromSaveedGameFile failed" ) );
		return failRuntimeLoad();
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "KeyTable" );
	#endif



	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Npc Temp Quote File..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;


	if( !LoadTempNpcQuoteArrayToSaveGameFile( hFile ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadTempNpcQuoteArrayToSaveGameFile failed" ) );
		return failRuntimeLoad();
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Npc Temp Quote File" );
	#endif




	uiRelEndPerc += 0;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"PreGenerated Random Files..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;


	if( !LoadPreRandomNumbersFromSaveGameFile( hFile ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadPreRandomNumbersFromSaveGameFile failed" ) );
		return failRuntimeLoad();
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "PreGenerated Random Files" );
	#endif




	uiRelEndPerc += 0;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Smoke Effect Structures..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;



	if( !LoadSmokeEffectsFromLoadGameFile( hFile ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadSmokeEffectsFromLoadGameFile failed" ) );
		return failRuntimeLoad();
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Smoke Effect Structures" );
	#endif



	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Arms Dealers Inventory..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;



	if( !LoadArmsDealerInventoryFromSavedGameFile( hFile ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadArmsDealerInventoryFromSavedGameFile failed" ) );
		return failRuntimeLoad();
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Arms Dealers Inventory" );
	#endif


	uiRelEndPerc += 0;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Misc info..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;

	if( !LoadGeneralInfo( hFile ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadGeneralInfo failed" ) );
		return failRuntimeLoad();
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Misc info" );
	#endif

	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Mine Status..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;


	if( !LoadMineStatusFromSavedGameFile( hFile ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadMineStatusFromSavedGameFile failed" ) );
		return failRuntimeLoad();
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Mine Status" );
	#endif




	uiRelEndPerc += 0;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Town Loyalty..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;




	if( guiCurrentSaveGameVersion	>= 21 )
	{
		if( !LoadStrategicTownLoyaltyFromSavedGameFile( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadStrategicTownLoyaltyFromSavedGameFile failed" ) );
			return failRuntimeLoad();
		}
		#ifdef JA2BETAVERSION
			LoadGameFilePosition( FileGetPos( hFile ), "Town Loyalty" );
		#endif
	}


	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Vehicle Information..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;

	if( guiCurrentSaveGameVersion	>= 22 )
	{
		if( !LoadVehicleInformationFromSavedGameFile( hFile, guiCurrentSaveGameVersion ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadVehicleInformationFromSavedGameFile failed" ) );
			return failRuntimeLoad();
		}

#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Vehicle Information" );
#endif
	}

	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Militia Movement..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;

	if ( !LoadMilitiaMovementInformationFromSavedGameFile( hFile, guiCurrentSaveGameVersion ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String( "LoadMilitiaMovementInformationFromSavedGameFile failed" ) );
		return failRuntimeLoad();
	}

#ifdef JA2BETAVERSION
	LoadGameFilePosition( FileGetPos( hFile ), "Militia Movement" );
#endif

#if LOADSAVEGAME_LOGTIME
	TimingLog("LoadMilitiaMovementInformationFromSavedGameFile", 2);
#endif

	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Bullet Information..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;

	if( guiCurrentSaveGameVersion	>= 24 )
	{
		if( !LoadBulletStructureFromSavedGameFile( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadBulletStructureFromSavedGameFile failed" ) );
			return failRuntimeLoad();
		}
		#ifdef JA2BETAVERSION
			LoadGameFilePosition( FileGetPos( hFile ), "Bullet Information" );
		#endif
	}




	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Physics table..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;




	if( guiCurrentSaveGameVersion	>= 24 )
	{
		if( !LoadPhysicsTableFromSavedGameFile( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadPhysicsTableFromSavedGameFile failed" ) );
			return failRuntimeLoad();
		}
		#ifdef JA2BETAVERSION
			LoadGameFilePosition( FileGetPos( hFile ), "Physics table" );
		#endif
	}




	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Air Raid Info..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;



	if( guiCurrentSaveGameVersion	>= 24 )
	{
		if( !LoadAirRaidInfoFromSaveGameFile( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadAirRaidInfoFromSaveGameFile failed" ) );
			return failRuntimeLoad();
		}
		#ifdef JA2BETAVERSION
			LoadGameFilePosition( FileGetPos( hFile ), "Air Raid Info" );
		#endif
	}



	uiRelEndPerc += 0;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Team Turn Info..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;



	if( guiCurrentSaveGameVersion	>= 24 )
	{
		if( !LoadTeamTurnsFromTheSavedGameFile( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadTeamTurnsFromTheSavedGameFile failed" ) );
			return failRuntimeLoad();
		}
		#ifdef JA2BETAVERSION
			LoadGameFilePosition( FileGetPos( hFile ), "Team Turn Info" );
		#endif
	}




	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Explosion Table..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;



	if( guiCurrentSaveGameVersion	>= 25 )
	{
		if( !LoadExplosionTableFromSavedGameFile( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadExplosionTableFromSavedGameFile failed" ) );
			return failRuntimeLoad();
		}
		#ifdef JA2BETAVERSION
			LoadGameFilePosition( FileGetPos( hFile ), "Explosion Table" );
		#endif
	}




	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Creature Spreading..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;




	if( guiCurrentSaveGameVersion	>= 27 )
	{
		if( !LoadCreatureDirectives( hFile, guiCurrentSaveGameVersion ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadCreatureDirectives failed" ) );
			return failRuntimeLoad();
		}
		#ifdef JA2BETAVERSION
			LoadGameFilePosition( FileGetPos( hFile ), "Creature Spreading" );
		#endif
	}




	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Strategic Status..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;




	if( guiCurrentSaveGameVersion	>= 28 )
	{
		if( !LoadStrategicStatusFromSaveGameFile( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadStrategicStatusFromSaveGameFile failed" ) );
			return failRuntimeLoad();
		}
		#ifdef JA2BETAVERSION
			LoadGameFilePosition( FileGetPos( hFile ), "Strategic Status" );
		#endif
	}



	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Strategic AI..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;



	if( guiCurrentSaveGameVersion	>= 31 )
	{
		if( !LoadStrategicAI( hFile, dedicatedCampaign
			? StrategicAILoadPolicy::DedicatedExactRestore
			: StrategicAILoadPolicy::InteractiveRepair ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadStrategicAI failed" ) );
			return failRuntimeLoad();
		}
		#ifdef JA2BETAVERSION
			LoadGameFilePosition( FileGetPos( hFile ), "Strategic AI" );
		#endif
	}



	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Lighting Effects..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;



	if( guiCurrentSaveGameVersion	>= 37 )
	{
		if( !LoadLightEffectsFromLoadGameFile( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadLightEffectsFromLoadGameFile failed" ) );
			return failRuntimeLoad();
		}
		#ifdef JA2BETAVERSION
			LoadGameFilePosition( FileGetPos( hFile ), "Lighting Effects" );
		#endif
	}



	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Watched Locs Info..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;



	if( guiCurrentSaveGameVersion	>= 38 )
	{
		if ( !LoadWatchedLocsFromSavedGame( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadWatchedLocsFromSavedGame failed" ) );
			return failRuntimeLoad();
		}
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Watched Locs Info" );
	#endif




	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Item cursor Info..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;


	if( guiCurrentSaveGameVersion	>= 39 )
	{
		if ( !LoadItemCursorFromSavedGame( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadItemCursorFromSavedGame failed" ) );
			return failRuntimeLoad();
		}
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Item cursor Info" );
	#endif



	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Civ Quote System..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;



	if( guiCurrentSaveGameVersion >= 51 )
	{
		if( !LoadCivQuotesFromLoadGameFile( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadCivQuotesFromLoadGameFile failed" ) );
			return failRuntimeLoad();
		}
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Civ Quote System" );
	#endif




	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Backed up NPC Info..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;



	if( guiCurrentSaveGameVersion >= 53 )
	{
		if( !LoadBackupNPCInfoFromSavedGameFile( hFile, guiCurrentSaveGameVersion ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadBackupNPCInfoFromSavedGameFile failed" ) );
			return failRuntimeLoad();
		}
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Backed up NPC Info" );
	#endif



	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Meanwhile definitions..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;



	if( guiCurrentSaveGameVersion >= 58 )
	{
		if( !LoadMeanwhileDefsFromSaveGameFile( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadMeanwhileDefsFromSaveGameFile failed" ) );
			return failRuntimeLoad();
		}
		#ifdef JA2BETAVERSION
			LoadGameFilePosition( FileGetPos( hFile ), "Meanwhile definitions" );
		#endif
	}
	else
	{
		memcpy( &gMeanwhileDef[gCurrentMeanwhileDef.ubMeanwhileID], &gCurrentMeanwhileDef, sizeof( MEANWHILE_DEFINITION ) );
	}




	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Schedules..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;



	if( guiCurrentSaveGameVersion >= 59 )
	{
		// trash schedules loaded from map
		DestroyAllSchedulesWithoutDestroyingEvents();
		if ( !LoadSchedulesFromSave( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadSchedulesFromSave failed" ) );
			return failRuntimeLoad();
		}
		#ifdef JA2BETAVERSION
			LoadGameFilePosition( FileGetPos( hFile ), "Schedules" );
		#endif
	}



	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Extra Vehicle Info..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;



	if( guiCurrentSaveGameVersion >= 61 )
	{
	if( guiCurrentSaveGameVersion < 84 )
	{
		if ( !LoadVehicleMovementInfoFromSavedGameFile( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadVehicleMovementInfoFromSavedGameFile failed" ) );
			return failRuntimeLoad();
		}
		#ifdef JA2BETAVERSION
			LoadGameFilePosition( FileGetPos( hFile ), "Extra Vehicle Info" );
		#endif
	}
	else
	{
		if ( !NewLoadVehicleMovementInfoFromSavedGameFile( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("NewLoadVehicleMovementInfoFromSavedGameFile failed" ) );
			return failRuntimeLoad();
		}
		#ifdef JA2BETAVERSION
			LoadGameFilePosition( FileGetPos( hFile ), "Extra Vehicle Info" );
		#endif
	}
	}

	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Contract renewal sequence stuff..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;



	if( guiCurrentSaveGameVersion < 62 )
	{
		// the older games had a bug where this flag was never being set
		gfResetAllPlayerKnowsEnemiesFlags = TRUE;
	}

	if( guiCurrentSaveGameVersion >= 67 )
	{
		if ( !LoadContractRenewalDataFromSaveGameFile( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadContractRenewalDataFromSaveGameFile failed" ) );
			return failRuntimeLoad();
		}
		#ifdef JA2BETAVERSION
			LoadGameFilePosition( FileGetPos( hFile ), "Contract renewal sequence stuff" );
		#endif
	}


	if( guiCurrentSaveGameVersion >= 70 )
	{
		if ( !LoadLeaveItemList( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadLeaveItemList failed" ) );
			return failRuntimeLoad();
		}
		#ifdef JA2BETAVERSION
			LoadGameFilePosition( FileGetPos( hFile ), "Leave List" );
		#endif
	}

	if( guiCurrentSaveGameVersion <= 73 )
	{
	// Patch vehicle fuel
	AddVehicleFuelToSave( );
	}


	if( guiCurrentSaveGameVersion >= 85 )
	{
		if ( !NewWayOfLoadingBobbyRMailOrdersToSaveGameFile( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("NewWayOfLoadingBobbyRMailOrdersToSaveGameFile failed" ) );
			return failRuntimeLoad();
		}
		#ifdef JA2BETAVERSION
			LoadGameFilePosition( FileGetPos( hFile ), "New way of loading Bobby R mailorders" );
		#endif
	}

	//If there are any old Bobby R Mail orders, tranfer them to the new system
	if( guiCurrentSaveGameVersion < 85 )
	{
		HandleOldBobbyRMailOrders();
	}

	//Dealtar's Airport Externalization
	if( SaveGameHeader.uiSavedGameVersion >= AIRPORT_SAVEGAME_DATATYPE_CHANGE )
	{
		if ( !gPostalService.LoadShipmentListFromSaveGameFile(hFile) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("gPostalService.LoadShipmentListFromSaveGameFile failed" ) );
			return failRuntimeLoad();
		}
	}



	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Ja25 Save info Struct" );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;

	if ( !LoadJa25SaveInfoFromSavedGame( hFile ) )
	{
		return failRuntimeLoad();
	}

	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Ja25 Save info Struct" );
	#endif

	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Ja25 Tactical info" );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;

	if ( !LoadJa25TacticalInfoFromSavedGame( hFile ) )
	{
		return failRuntimeLoad();
	}

	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Ja25 Tactical info" );
	#endif

	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Load New Mercs Prfiles..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;


	if( guiCurrentSaveGameVersion >= 113 )
	{
		if( !LoadNewMercsFromLoadGameFile( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadNewMercsFromLoadGameFile failed" ) );
			return failRuntimeLoad();
		}
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Load Mercs Prfiles" );
	#endif
	
	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Load New Sytem Mercs Prfiles..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;
	
	// Flugente: we don't need this data anymore, but need to account for older save files
	if ( guiCurrentSaveGameVersion >= 113 && guiCurrentSaveGameVersion < PROFILETYPE_STORED )
	{
		if( !LoadNewSystemMercsToSaveGameFile( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadNewSystemMercsToSaveGameFile failed" ) );
			return failRuntimeLoad();
		}
	}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Load New Sytem Mercs Prfiles" );
	#endif

	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Final Checks..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;

	if( guiCurrentSaveGameVersion >= 114 )
	{
	
		uiRelEndPerc += 1;
		SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Lua Global System..." );
		RenderProgressBar( 0, 100 );
		uiRelStartPerc = uiRelEndPerc;	
	
		if( !LoadLuaGlobalFromLoadGameFile( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadLuaGlobalFromLoadGameFile failed" ) );
			return failRuntimeLoad();
		}
	}

	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Lua Global System" );
	#endif

#if LOADSAVEGAME_LOGTIME
	TimingLog("LoadLuaGlobalFromLoadGameFile", 6);
#endif
	
	if( guiCurrentSaveGameVersion >= VEHICLES_DATATYPE_CHANGE && guiCurrentSaveGameVersion < NO_VEHICLE_SAVE)
	{
		uiRelEndPerc += 1;
		SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Load New Vehicles..." );
		RenderProgressBar( 0, 100 );
		uiRelStartPerc = uiRelEndPerc;

		if( !LoadNewVehiclesToSaveGameFile( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadNewVehiclesToSaveGameFile failed" ) );
			return failRuntimeLoad();
		}
	}


	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "New Vehicles" );
	#endif
	
	if( guiCurrentSaveGameVersion >= NEW_SAVE_GAME_GENERAL_SAVE_INFO_DATA)
	{
		uiRelEndPerc += 1;
		SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Load Save Data..." );
		RenderProgressBar( 0, 100 );
		uiRelStartPerc = uiRelEndPerc;

		if( !LoadDataSaveFromLoadGameFile( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadDataSaveFromLoadGameFile failed" ) );
			return failRuntimeLoad();
		}
		
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Load Save Data" );
	#endif		
		
	}
	
	if( guiCurrentSaveGameVersion >= NEW_EMAIL_SAVE_GAME)
	{
		uiRelEndPerc += 1;
		SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Load New Email Data..." );
		RenderProgressBar( 0, 100 );
		uiRelStartPerc = uiRelEndPerc;

		if( !LoadNewEmailDataFromLoadGameFile( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadNewEmailDataFromLoadGameFile failed" ) );
			return failRuntimeLoad();
		}
		
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Load New Email Data" );
	#endif		
		
	}

	if( guiCurrentSaveGameVersion >= HIDDENTOWN_DATATYPE_CHANGE)
	{
		uiRelEndPerc += 1;
		SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Load Hidden Towns..." );
		RenderProgressBar( 0, 100 );
		uiRelStartPerc = uiRelEndPerc;

		if( !LoadHiddenTownFromLoadGameFile( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadHiddenTownFromLoadGameFile failed" ) );
			return failRuntimeLoad();
		}

	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Load Hidden Towns" );
	#endif

	}

	if( guiCurrentSaveGameVersion > ENCYCLOPEDIA_SAVEGAME_CHANGE)
	{
		uiRelEndPerc += 1;
		SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Load Briefing Room..." );
		RenderProgressBar( 0, 100 );
		uiRelStartPerc = uiRelEndPerc;

		if( !LoadBriefingRoomFromLoadGameFile( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadBriefingRoomFromLoadGameFile failed" ) );
			return failRuntimeLoad();
		}

	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile ), "Briefing Room" );
	#endif

	}

	if ( guiCurrentSaveGameVersion >= ENCYCLOPEDIA_ITEM_VISIBILITY )
	{
		// no progress bar change, loads these 16k way to fast to even notice
		if ( !LoadEncyclopediaItemVisibility( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadEncyclopediaItemVisibility failed") );
			return failRuntimeLoad();
		}
	#ifdef JA2BETAVERSION
		LoadGameFilePosition( FileGetPos( hFile), "Encyclopedia item visibility" );
	#endif
	}
#ifdef ENCYCLOPEDIA_WORKS
	else
		EncyclopediaInitItemsVisibility();
#endif

	if( guiCurrentSaveGameVersion >= CAMPAIGNSTATS )
	{
		uiRelEndPerc += 1;
		SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Load Campaign Stats..." );
		RenderProgressBar( 0, 100 );
		uiRelStartPerc = uiRelEndPerc;

		if( !gCampaignStats.Load( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("gCampaignStats.Load failed" ) );
			return failRuntimeLoad();
		}

		// we also have to load the currently active incident
		if( !gCurrentIncident.Load( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("gCurrentIncident.Load failed" ) );
			return failRuntimeLoad();
		}
	}

	if ( guiCurrentSaveGameVersion >= DYNAMIC_DIALOGUE )
	{
		uiRelEndPerc += 1;
		SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Load Dynamic Dialogue..." );
		RenderProgressBar( 0, 100 );
		uiRelStartPerc = uiRelEndPerc;

		if ( !LoadDynamicDialogue( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String( "Dynamic Dialogue Load failed" ) );
			return failRuntimeLoad();
		}
	}
		
	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Load PMC data ..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;

	if ( !LoadPMC( hFile ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String( "PMC data failed" ) );
		return failRuntimeLoad();
	}

	if ( guiCurrentSaveGameVersion >= ENEMY_HELICOPTERS )
	{
		uiRelEndPerc += 1;
		SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Load Arulco special division data..." );
		RenderProgressBar( 0, 100 );
		uiRelStartPerc = uiRelEndPerc;

		if ( !LoadASDData( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String( "Arulco special division data Load failed" ) );
			return failRuntimeLoad();
		}
	}
	else
	{
		// if loading an old savegame that did not have this feature, initialise
		InitASD();
	}

	// Flugente: in campaigns started before ENEMY_HELICOPTERS, the periodic ASD update routine was not properly initialised. To be sure, we definetly set it up here
	if ( guiCurrentSaveGameVersion < ASD_INIT_FIX )
	{
		// Flugente: if this a savegame from an older version where ASD didn't exist, we have to manually add the periodic event
		DeleteAllStrategicEventsOfType( EVENT_ASD_UPDATE );

		AddPeriodStrategicEvent( EVENT_ASD_UPDATE, 90, 0 );
	}

	if ( guiCurrentSaveGameVersion >= INDIVIDUAL_MILITIA )
	{
		uiRelEndPerc += 1;
		SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Load individual militia data..." );
		RenderProgressBar( 0, 100 );
		uiRelStartPerc = uiRelEndPerc;

		if ( !LoadIndividualMilitiaData( hFile ) )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String( "Individual militia data Load failed" ) );
			return failRuntimeLoad();
		}
	}
	else
	{
		InitIndividualMilitiaData();
	}

	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Load rebel command data..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;

	if ( !RebelCommand::Load( hFile ) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String( "Rebel Command data Load failed" ) );
		return failRuntimeLoad();
	}

#if LOADSAVEGAME_LOGTIME
	TimingLog("File read done", 10);
#endif

	const INT32 loadedDomainBytes = FileGetPos( hFile );
	if ( loadedDomainBytes < 0 ||
		static_cast<std::uint64_t>( loadedDomainBytes ) !=
			preparedRuntimeLoad.domainBytes )
	{
		try
		{
			GetGameContext().log().write( LogRecord{
				LogSeverity::Error, "runtime-save",
				"Domain loader consumed " + std::to_string( loadedDomainBytes ) +
					" bytes from " + std::string( zSaveGameName ) +
					", expected " +
					std::to_string( preparedRuntimeLoad.domainBytes ) } );
		}
		catch ( ... ) {}
		return failRuntimeLoad();
	}

	//
	//Close the saved game file
	//
	FileClose( hFile );
	hFile = 0;

	//CHRISL: To correct a problem with the MERC email, at this point we want to see if the email has been sent and force it if necessary
	if(gGameExternalOptions.fAllMercsAvailable == TRUE && GetWorldDay() >= 3 )
	{
		bool fBookMark = false;
		bool fEmail = false;
		for(UINT32 cnt = 0; cnt < MAX_BOOKMARKS; cnt++){
			if(LaptopSaveInfo.iBookMarkList[cnt] == 3){
				fBookMark = true;
				break;
			}
		}
		EmailPtr pEmail=pEmailList;
		if(pEmail)
		{
			while(pEmail)
			{
				if(pEmail->ubSender == 4)
				{
					fEmail = true;
					break;
				}
				pEmail=pEmail->Next;
			}
		}
		if ( !IsUnfinishedBusinessCampaign() && !fBookMark && !fEmail )
		{
			AddEmail(JA2_EMAIL_MERC_INTRO, JA2_EMAIL_MERC_INTRO_LENGTH,
				SPECK_FROM_MERC, GetWorldTotalMin(), -1, -1,
				TYPE_EMAIL_EMAIL_EDT, XML_SPECK_INTRO);
		}
	}

	// WANNE: I disabled that for now, because I am not sure if this works like intended
	// We got some problems with the merc portraits, so if disabled we are on the safe side.
	/*
	// CHRISL: To set camo faces correctly from the start
	for( UINT16 cnt=0; cnt< CODE_MAXIMUM_NUMBER_OF_PLAYER_MERCS; cnt++)
	{
		TacticalActor* soldier = GetJa2SoldierRepository().resolve(cnt);
		if(soldier && soldier->identity().id() == cnt)
		{
			// WANNE: We should only delete the face, if there was a camo we applied.
			// This should fix the bug and crashes with missing faces
			if (SetCamoFace( soldier ))
			{
				DeleteSoldierFace( soldier );// remove face
				soldier->renderBindings().faceIndex() = InitSoldierFace( soldier );// create new face
			}
		}
	}
	*/

	// ATE: Patch? Patch up groups.....( will only do for old saves.. )
	UpdatePersistantGroupsFromOldSave( guiCurrentSaveGameVersion );


	if( guiCurrentSaveGameVersion	<= 40 )
	{
		// Cancel all pending purchase orders for BobbyRay's.	Starting with version 41, the BR orders events are 
		// posted with the usItemIndex itself as the parameter, rather than the inventory slot index.	This was
		// done to make it easier to modify BR's traded inventory lists later on without breaking saves.
		CancelAllPendingBRPurchaseOrders();
	}

	// WANNE: THis should fix the bug with initializing problem in GameInit.lua on startup, in which we could meet crepitus in Tixa underground map
	if(guiCurrentSaveGameVersion < FIXED_CREPITUS_IN_REALISTIC_GAME_MODE)
 	{
		if ( gGameOptions.ubGameStyle == STYLE_SCIFI && gGameExternalOptions.fEnableCrepitus )
		{
			// Nothing to do here
		}
		else
		{ //not scifi, so use alternate map in Tixa's b1 level that doesn't have the stairs going down to the caves.
			UNDERGROUND_SECTORINFO *pSector;
			pSector = FindUnderGroundSector( 9, 10, 1 ); //j9_b1
			if( pSector )
			{
				pSector->uiFlags |= SF_USE_ALTERNATE_MAP;
			}
		}
	}
	
	// WANNE: There were some problems in older savegames, that the MERC are not available on the merc site. Just recalculate the correct number of mercs
	// Players that have a bugged savegame and are above Day 50 get ALL Merc on the website!
	if(guiCurrentSaveGameVersion < FIXED_MERC_NOT_AVAILABLE_ON_MERC_WEBSITE)
	{
		// WORKAROUND: If player passed day 30, make merc available on MERC website!
		if (LaptopSaveInfo.gubLastMercIndex <= 6 && GetWorldDay() >= 30)
		{
			LaptopSaveInfo.gubLastMercIndex = 0;

			for(UINT8 i=0; i<NUM_PROFILES; i++)
			{
				if ( gConditionsForMercAvailability[i].ProfilId != 0 && (gConditionsForMercAvailability[i].NewMercsAvailable == TRUE || gConditionsForMercAvailability[i].StartMercsAvailable == TRUE ))
				{
					LaptopSaveInfo.gubLastMercIndex ++;
				}
			}
			
			if (LaptopSaveInfo.gubLastMercIndex > 0)
				LaptopSaveInfo.gubLastMercIndex = LaptopSaveInfo.gubLastMercIndex - 1;
		}
	}

	// ---------------------------------------------------------------------------

	//if the world is loaded, apply the temp files to the loaded map
	if( SaveGameHeader.fWorldLoaded || guiCurrentSaveGameVersion < 50 )
	{
		//the current sector has been updated, we need to temporarily change the game version we are loading!
		UINT32 tempVersion = guiCurrentSaveGameVersion;
		guiCurrentSaveGameVersion = SAVE_GAME_VERSION;

		// Load the current sectors Information From the temporary files
		if( !LoadCurrentSectorsInformationFromTempItemsFile() )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("LoadCurrentSectorsInformationFromTempItemsFile failed" ) );
			guiCurrentSaveGameVersion = tempVersion;
			if (dedicatedCampaign)
				return failRuntimeLoad();
			(void)runtimeLoadExecution.rollback();
			InitExitGameDialogBecauseFileHackDetected();
			return( TRUE );
		}
		guiCurrentSaveGameVersion = tempVersion;
	}

	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Final Checks..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;

	InitAI();

	//Update the mercs in the sector with the new soldier info
	UpdateMercsInSector( gWorldSectorX, gWorldSectorY, gbWorldSectorZ );

	if (!RestoreTacticalSchedulesAfterLoad(preparedRuntimeLoad.scheduleState
		? &*preparedRuntimeLoad.scheduleState : nullptr))
		return failRuntimeLoad();


	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Final Checks..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;


	//Reset the lighting level if we are outside
	if( gbWorldSectorZ == 0 )
		LightSetBaseLevel( GetTimeOfDayAmbientLightLevel() );

	//if we have been to this sector before
//	if( SectorInfo[ SECTOR( gWorldSectorX,gWorldSectorY) ].uiFlags & SF_ALREADY_VISITED )
	{
		//Reset the fact that we are loading a saved game
		gTacticalStatus.uiFlags &= ~LOADING_SAVED_GAME;
	}

	// CJC January 13: we can't do this because (a) it resets militia IN THE MIDDLE OF 
	// COMBAT, and (b) if we add militia to the teams while LOADING_SAVED_GAME is set,
	// the team counters will not be updated properly!!!
//	ResetMilitia();


	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Final Checks..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;

	//if the UI was locked in the saved game file
	if( GetJa2PendingTacticalCombatActions() > 1 )
	{
		//Lock the ui
		SetUIBusy( gusSelectedSoldier );
	}
	// OJW - 20090403 - Fix Tactical Interface is still locked after quick-load
	else
	{
		UIHandleLUIEndLock(NULL); // this only takes action if it needs to
	}

	//Reset the shadow 
	SetFontShadow( DEFAULT_SHADOW );

#ifdef JA2BETAVERSION
	//AssertMsg( uiSizeOfGeneralInfo == 1024, String( "Saved General info is NOT 1024, it is %d.	DF 1.", uiSizeOfGeneralInfo ) );
#endif

	if (!dedicatedCampaign)
	{
		gGameSettings.bLastSavedGameSlot = ubSavedGameID;
		SaveGameSettings();
		SaveFeatureFlags();
	}

	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Final Checks..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;


	//Reset the Ai Timer clock
	giRTAILastUpdateTime = 0;

	uiRelEndPerc += 1;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Final Checks..." );
	RenderProgressBar( 0, 100 );
	uiRelStartPerc = uiRelEndPerc;


	// init extern faces
	InitalizeStaticExternalNPCFaces( );

	// load portraits
	LoadCarPortraitValues( );

	// OK, turn OFF show all enemies....
	gTacticalStatus.uiFlags&= (~SHOW_ALL_MERCS );
	gTacticalStatus.uiFlags &= ~SHOW_ALL_ITEMS ;

	#ifdef JA2BETAVERSION
		InitShutDownMapTempFileTest( FALSE, "LoadMapTempFile", ubSavedGameID );
	#endif

	if ( (IsJa2TacticalCombatActive()) )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("Setting attack busy count to 0 from load" ) );
#ifdef DEBUG_ATTACKBUSY
		OutputDebugString( "Resetting attack busy due to load game.\n");
#endif
		ResetJa2TacticalCombatActions();
		gfPendingNonPlayerTeam[ENEMY_TEAM] = CheckPendingNonPlayerTeam( ENEMY_TEAM );
		gfPendingNonPlayerTeam[MILITIA_TEAM] = CheckPendingNonPlayerTeam( MILITIA_TEAM );
	}

	// ATE: if we are within this window where skyridder was foobared, fix!
	if ( guiCurrentSaveGameVersion >= 61 && guiCurrentSaveGameVersion <= 65 )
	{
		TacticalActor				*pSoldier;
		MERCPROFILESTRUCT *pProfile;

		if ( !fSkyRiderSetUp )
		{
			// see if we can find him and remove him if so....
			pSoldier = FindSoldierByProfileID( SKYRIDER, FALSE );

			if ( pSoldier != NULL )
			{
				TacticalRemoveSoldier( pSoldier->identity().id() );
			}

			// add the pilot at a random location!
			pProfile = &(gMercProfiles[ SKYRIDER ]);
			switch( Random( 4 ) )
			{
				case 0:
					pProfile->sSectorX = 15;
					pProfile->sSectorY = MAP_ROW_B;
					pProfile->bSectorZ = 0;
					break;
				case 1:
					pProfile->sSectorX = 14;
					pProfile->sSectorY = MAP_ROW_E;
					pProfile->bSectorZ = 0;
					break;
				case 2:
					pProfile->sSectorX = 12;
					pProfile->sSectorY = MAP_ROW_D;
					pProfile->bSectorZ = 0;
					break;
				case 3:
					pProfile->sSectorX = 16;
					pProfile->sSectorY = MAP_ROW_C;
					pProfile->bSectorZ = 0;
					break;
			}
		}
	}
	
	if ( guiCurrentSaveGameVersion < 73 )
	{
		if ( guiCurrentSaveGameVersion < 68 )
		{
			// correct bVehicleUnderRepairID for all mercs
			for ( UINT16 ubID = 0; ubID < MAXMERCS; ++ubID )
			{
				GetJa2SoldierRepository().record(
					ubID).assignment().clearRepairVehicle();
			}
		}

		if( LaptopSaveInfo.fMercSiteHasGoneDownYet )
			LaptopSaveInfo.fFirstVisitSinceServerWentDown = 2;
	}


	//Update the MERC merc contract lenght.	Before save version 77 the data was stored in the TacticalActor,
	//after 77 the data is stored in the profile
	if ( guiCurrentSaveGameVersion < 77 )
	{
		UpdateMercMercContractInfo();
	}


	if ( guiCurrentSaveGameVersion <= 89 )
	{
		// ARM: A change was made in version 89 where refuel site availability now also depends on whether the player has
		// airspace control over that sector.	To update the settings immediately, must call it here.
		UpdateRefuelSiteAvailability();
	}

	HandleHelicopterOnGroundGraphic();

	if( guiCurrentSaveGameVersion < 91 )
	{
		//update the amount of money that has been paid to speck
		CalcAproximateAmountPaidToSpeck();
	}

	// Flugente: if we load an old savegame, this event has to be added
	if ( guiCurrentSaveGameVersion < RAID_EVENTS )
	{
		AddEveryDayStrategicEvent( EVENT_DAILY_RAID_EVENTS, (7*60), 0 );
	}

	gfLoadedGame = TRUE;

	uiRelEndPerc = 100;
	SetRelativeStartAndEndPercentage( 0, uiRelStartPerc, uiRelEndPerc, L"Done!" );
	RenderProgressBar( 0, 100 );

	RemoveLoadingScreenProgressBar();

	//if we are in tactical
	if (guiScreenToGotoAfterLoadingSavedGame == GAME_SCREEN)
	{
		//Initialize the current panel
		InitializeCurrentPanel();

		SelectSoldier(gusSelectedSoldier, FALSE, TRUE);
	}

	// sevenfm: reset sound map
	ResetSoundMap();

	//if( SaveGameHeader.fWorldLoaded )
	//{
	#ifdef NEWMUSIC
		if ( gMusicModeToPlay == MUSIC_TACTICAL_NOTHING && MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalNothing[gbWorldSectorZ] != -1 )
			SetMusicModeID( gMusicModeToPlay, MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalNothing[gbWorldSectorZ] );
		else if ( gMusicModeToPlay == MUSIC_TACTICAL_ENEMYPRESENT && MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalTensor[gbWorldSectorZ] != -1 )
			SetMusicModeID( gMusicModeToPlay, MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalTensor[gbWorldSectorZ] );
		else if ( gMusicModeToPlay == MUSIC_TACTICAL_BATTLE && MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalBattle[gbWorldSectorZ] != -1 )
			SetMusicModeID( gMusicModeToPlay, MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalBattle[gbWorldSectorZ] );
		else if ( gMusicModeToPlay == MUSIC_TACTICAL_VICTORY && MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalVictory[gbWorldSectorZ] != -1 )
			SetMusicModeID( gMusicModeToPlay, MusicSoundValues[ SECTOR( gWorldSectorX, gWorldSectorY ) ].SoundTacticalVictory[gbWorldSectorZ] );
		else
	#endif
	SetMusicMode( gMusicModeToPlay );
	//}
	//else
	//{
	//	SetMusicMode( gMusicModeToPlay );
	//}

#ifndef JA2TESTVERSION
	if (gGameExternalOptions.gfCheatMode)
		ACTIVATE_CHEAT_LEVEL();
	else
		RESET_CHEAT_LEVEL();
#endif

#ifdef JA2BETAVERSION
	if( fDisableDueToBattleRoster || fDisableMapInterfaceDueToBattle )
	{
		gubReportMapscreenLock = 1;
	}
#endif

	// reset once-per-convo records for everyone in the loaded sector
	ResetOncePerConvoRecordsForAllNPCsInLoadedSector();

	if ( !(IsJa2TacticalCombatActive()) )
	{
		// fix lingering attack busy count problem on loading saved game by resetting a.b.c
		// if we're not in combat.
		ResetJa2TacticalCombatActions();
#ifdef DEBUG_ATTACKBUSY
		OutputDebugString( "Resetting attack busy due to load game.\n");
#endif
	}

	// fix squads
	CheckSquadMovementGroups();
	
	// HEADROCK HAM 3.5: Tells the rest of the program whether we've got mercs working on detecting enemy units.
	UpdateStrategicDetectionLevel( );

	// HEADROCK HAM 3.5: recalculate a modifier to Skyrider's costs, based on mercs working in certain facilities.
	UpdateSkyriderCostModifier( );

	//The above function LightSetBaseLevel adjusts ALL the level node light values including the merc node,
	//we must reset the values
	HandlePlayerTogglingLightEffects( FALSE );

	if(!dedicatedCampaign && gGameExternalOptions.fEnableInventoryPoolQ)//dnl ch51 081009
		if(!LoadInventoryPoolQ(ubSavedGameID))
			return failRuntimeLoad();
	// Restore after sector loading has reset its transient counters. Only old
	// saves without the native extension retain the legacy randomized guesses.
	RestoreTacticalReinforcementStateAfterLoad(preparedRuntimeLoad.reinforcementState
		? &*preparedRuntimeLoad.reinforcementState : nullptr);
	// The decisions the players owed when this campaign was saved wait for the
	// co-op runtime, which takes them over when it binds its own.
	if (dedicatedCampaign)
	{
		StageDedicatedCoopArrivals(std::move(preparedRuntimeLoad.arrivalState));
		StageDedicatedCoopMercOwners(std::move(preparedRuntimeLoad.mercOwnerState));
		StageDedicatedCoopQuestions(std::move(preparedRuntimeLoad.questionState));
	}

	//now change the savegame format so that temp files are saved and loaded correctly
	guiCurrentSaveGameVersion = SAVE_GAME_VERSION;

	// player team character fixes
	TacticalActor	*pTeamSoldier;
	for (SoldierID bLoop = gTacticalStatus.Team[gbPlayerNum].bFirstID; bLoop <= gTacticalStatus.Team[gbPlayerNum].bLastID; ++bLoop)
	{
		pTeamSoldier = GetJa2SoldierRepository().resolve(bLoop.i);

		// silversurfer: added additional check to only remove the flags when there is no boxing activity going on at the moment.
		// WANNE: This should fix the bug if any merc are still under PC control. This could happen after boxing in SAN MONA.
		if ( gTacticalStatus.bBoxingState == NOT_BOXING )
		{
			if (pTeamSoldier->status().flags() & SOLDIER_PCUNDERAICONTROL)
				pTeamSoldier->status().flags() &= (~SOLDIER_PCUNDERAICONTROL);

			TacticalActorAiBehavior::clearBoxerFlag(
				*pTeamSoldier);
		}

		// silversurfer: check for covert flags that shouldn't be active on a robot/vehicle and when playing with old traits
		if ( (pTeamSoldier->status().flags() & (SOLDIER_ROBOT | SOLDIER_VEHICLE) && pTeamSoldier->featureFlags().primaryFlags() & (SOLDIER_COVERT_CIV | SOLDIER_COVERT_SOLDIER | SOLDIER_COVERT_NPC_SPECIAL))
			|| (!gGameOptions.fNewTraitSystem && pTeamSoldier->featureFlags().primaryFlags() & (SOLDIER_COVERT_CIV | SOLDIER_COVERT_SOLDIER | SOLDIER_COVERT_NPC_SPECIAL)) )
			TacticalActorCovertOps::loseDisguise(*pTeamSoldier);
	}

	// Reinforcement parameter is not stored in the savegame so we have to reset it here.
	gGameExternalOptions.gfAllowReinforcements = zDiffSetting[gGameOptions.ubDifficultyLevel].bAllowReinforcements;

	// Apply package-owned state only after every domain load step succeeds.
	// Package bytes came from the already-validated in-file runtime container
	// and are consumed at most once.
	{
		reconstructionRandom.reset();
		if ( preparedRuntimeLoad.restorePending() )
		{
			const PackageSaveStateLoadResult restored = RestorePreparedRuntimeSave(
				gameContext, preparedRuntimeLoad, runtimeLoadExecution );
			if ( !restored )
			{
				try
				{
					GetGameContext().log().write( LogRecord{
						LogSeverity::Error, "runtime-save",
						"Package state restore failed for " + std::string( zSaveGameName ) +
							" at package " + restored.packageId + " (code " +
							std::to_string( static_cast<int>( restored.error ) ) + ")" } );
				}
				catch ( ... ) {}
				return failRuntimeLoad();
			}
		}
	}

#if LOADSAVEGAME_LOGTIME
	TimingLog("Update functions", 9);
	TimingLogTotalTime("LoadSavedGame total", 9);
	TimingLogStop();
#endif

	DebugQuestInfo("\n--------- Game loaded ---------");

	return( TRUE );
}


BOOLEAN SaveMercProfiles( HWFILE hFile )
{
	UINT16	cnt;
	//Loop through all the profiles to save
	for( cnt=0; cnt< NUM_PROFILES; cnt++)
	{
		if ( !gMercProfiles[ cnt ].Save(hFile) )
		{
			return FALSE;
		}
	}

	return( TRUE );
}



BOOLEAN	LoadSavedMercProfiles( HWFILE hFile )
{
	UINT16	cnt;
	MERCPROFILESTRUCT tempMercProfile;
	//Loop through all the profiles to Load
	for( cnt=0; cnt< NUM_PROFILES; cnt++)
	{
		// At some point after STOMP12_SAVEGAME_DATATYPE_CHANGE, NUM_PROFILES was changed from NUM_PROFILES_v111
		if(guiCurrentSaveGameVersion < STOMP12_SAVEGAME_DATATYPE_CHANGE && cnt >= NUM_PROFILES_v111)
			break;
		// silversurfer: What if mercs are added while we are mid game?
		// let's store the current data in a placeholder
		tempMercProfile = gMercProfiles[cnt];
		// now load the merc data from savegame
		// Changed by ADB, rev 1513
		//if ( !gMercProfiles[cnt].Load(hFile, false) )
		if ( !gMercProfiles[cnt].Load(hFile, false, false, true) )
		{
			return(FALSE);
		}
		// now check if we loaded a valid merc profile
		// if not then overwrite with the previously stored data
		if ( gMercProfiles[cnt].bLifeMax <= 0 )
			gMercProfiles[cnt] = tempMercProfile;

		// Flugente: until the introduction of a separate varriable for the voiceset, the voice was identical with the slot
		if ( guiCurrentSaveGameVersion < SEPARATE_VOICESETS )
		{
			gMercProfiles[cnt].usVoiceIndex = cnt;
		}

		// Flugente: if this is an older savefile, load from separate structure
		if ( guiCurrentSaveGameVersion < PROFILETYPE_STORED )
		{
			gMercProfiles[cnt].Type = gProfileType[cnt];
		}
	}

	return( TRUE );
}



//Not saving any of these in the soldier struct

//	struct TAG_level_node				*pLevelNode;
//	struct TAG_level_node				*pExternShadowLevelNode;
//	struct TAG_level_node				*pRoofUILevelNode;
//	UINT16											*pBackGround;
//	UINT16											*pZBackground;
//	UINT16											*pForcedShade;
//
// 	UINT16											*pEffectShades[ NUM_SOLDIER_EFFECTSHADES ]; // Shading tables for effects
//	THROW_PARAMS								*pThrowParams;
//	UINT16											*pCurrentShade;
//	UINT16											*pGlowShades[ 20 ]; // 
//	UINT16											*pShades[ NUM_SOLDIER_SHADES ]; // Shading tables
//	UINT16											*p16BPPPalette;
//	SGPPaletteEntry							*p8BPPPalette
//	OBJECTTYPE									*pTempObject;

//Not saving any of these in the soldier struct

BOOLEAN SaveSoldierStructure( HWFILE hFile )
{
	UINT16	cnt;
	UINT32	uiNumBytesWritten=0;
	UINT8		ubOne = 1;
	UINT8		ubZero = 0;
	Ja2SoldierRepository& soldiers = GetJa2SoldierRepository();

	//Loop through all the soldier structs to save
	for( cnt=0; cnt< TOTAL_SOLDIERS; ++cnt)
	{
		TacticalActor& soldier = soldiers.record(cnt);
		//if the soldier isnt active, dont add them to the saved game file.
		if( !soldier.roster().active() )
		{
			// Save the byte specifing to NOT load the soldiers 
			FileWrite( hFile, &ubZero, 1, &uiNumBytesWritten );
			if( uiNumBytesWritten != 1 )
			{
				return(FALSE);
			}
		}
		else
		{
			// Save the byte specifing to load the soldiers 
			FileWrite( hFile, &ubOne, 1, &uiNumBytesWritten );
			if( uiNumBytesWritten != 1 )
			{
				return(FALSE);
			}

			// Save the soldier structure
			if ( !SaveTacticalActor(hFile, soldier) )
			{
				return FALSE;
			}

			//
			// Save all the pointer info from the structure
			//
			//Save the pMercPath
			if( !SaveMercPathFromSoldierStruct( hFile, (UINT8)cnt ) )
				return( FALSE );

			//
			// Preserve the historical key-ring presence byte and payload.
			//

			if( soldier.keyRing().active() )
			{
				// write to the file saying we have the ....
				FileWrite( hFile, &ubOne, 1, &uiNumBytesWritten );
				if( uiNumBytesWritten != 1 )
				{
					return(FALSE);
				}

				// Now save the ....
				FileWrite( hFile, soldier.keyRing().data(), NUM_KEYS * sizeof( KEY_ON_RING ), &uiNumBytesWritten );
				if( uiNumBytesWritten != NUM_KEYS * sizeof( KEY_ON_RING ) )
				{
					return(FALSE);
				}
			}
			else
			{
				// write to the file saying we DO NOT have the Key ring
				FileWrite( hFile, &ubZero, 1, &uiNumBytesWritten );
				if( uiNumBytesWritten != 1 )
				{
					return(FALSE);
				}
			}
		}
	}

	return( TRUE );
}


BOOLEAN LoadSoldierStructure( HWFILE hFile )
{
	UINT16		cnt;
	UINT32		uiNumBytesRead=0;
	SoldierID	ubId;
	UINT8		ubOne = 1;
	UINT8		ubActive = 1;
	UINT32		uiPercentage;
	TacticalActor SavedSoldierInfo;
	Ja2SoldierRepository& soldiers = GetJa2SoldierRepository();

	//Loop through all the soldier and delete them all
	for( cnt=0; cnt< TOTAL_SOLDIERS; ++cnt)
	{
		TacticalRemoveSoldier( cnt );
	}

	//Loop through all the soldier structs to load
	for( cnt=0; cnt< TOTAL_SOLDIERS; ++cnt)
	{
		//update the progress bar
		uiPercentage = (cnt * 100) / (TOTAL_SOLDIERS-1);
		RenderProgressBar( 0, uiPercentage );

		//Read in a byte to tell us whether or not there is a soldier loaded here.
		FileRead( hFile, &ubActive, 1, &uiNumBytesRead );
		if( uiNumBytesRead != 1 )
		{
			return(FALSE);
		}

		// only continue if the soldier is active
		if( ubActive )
		{
			//Read in the saved soldier info into a Temp structure
			if ( !LoadTacticalActor(hFile, SavedSoldierInfo) )
			{
				return FALSE;
			}

			//Make sure all the pointer references are NULL'ed out.	
			SavedSoldierInfo.pendingItem().reset();
			SavedSoldierInfo.keyRing().reset();
			SavedSoldierInfo.palette().reset();
			SavedSoldierInfo.renderBindings().reset();
			SavedSoldierInfo.strategicPath().reset();
			
			//Create the new merc
			SOLDIERCREATE_STRUCT CreateStruct;
			CreateStruct.bTeam								= SavedSoldierInfo.roster().team();
			CreateStruct.ubProfile						= SavedSoldierInfo.identity().profile();
			CreateStruct.fUseExistingSoldier	= TRUE;
			CreateStruct.pExistingSoldier			= &SavedSoldierInfo;

			if( !TacticalCreateSoldier( &CreateStruct, &ubId ) )
				return( FALSE );
			TacticalActor& soldier = soldiers.record(cnt);

			// Load the pMercPath
			if( !LoadMercPathToSoldierStruct( hFile, ubId ) )
				return( FALSE );
			
			//
			// Restore the historical optional key-ring payload into its inline owner.
			//

			// Read the file to see if we have to load the keys
			FileRead( hFile, &ubOne, 1, &uiNumBytesRead );
			if( uiNumBytesRead != 1 )
			{
				return(FALSE);
			}

			if( ubOne )
			{
				// Old saves may carry a ring for a soldier that current team
				// eligibility would leave inactive. Inline storage makes that
				// restoration deterministic and allocation-free.
				soldier.keyRing().ensureActive();
				soldier.keyRing().clear();
				// WANNE - BMP: Check -> We get an assert here!
				// Now Load the ....
				if( guiCurrentSaveGameVersion < MORE_LOCKS_AND_KEYS )
				{
					FileRead( hFile, soldier.keyRing().data(), NUM_KEYS_OLD * sizeof( KEY_ON_RING ), &uiNumBytesRead );
					if( uiNumBytesRead != NUM_KEYS_OLD * sizeof( KEY_ON_RING ) )
					{
						return(FALSE);
					}
				}
				else
				{
					FileRead( hFile, soldier.keyRing().data(), NUM_KEYS * sizeof( KEY_ON_RING ), &uiNumBytesRead );
					if( uiNumBytesRead != NUM_KEYS * sizeof( KEY_ON_RING ) )
					{
						return(FALSE);
					}
				}
			}
			else
			{
				Assert( !soldier.keyRing().active() );
			}

			if ( guiCurrentSaveGameVersion < 99 )
			{
				//if the saved game version is before x, calculate the amount of money paid to mercs
				if( guiCurrentSaveGameVersion < 83 )
				{
					//if the soldier is someone
					if( soldier.identity().profile() != NO_PROFILE )
					{
						if( soldier.employment().mercenaryType() == MERC_TYPE__MERC )
						{
							gMercProfiles[ soldier.identity().profile() ].uiTotalCostToDate = gMercProfiles[ soldier.identity().profile() ].sSalary * gMercProfiles[ soldier.identity().profile() ].iMercMercContractLength;
						}
						else
						{
							gMercProfiles[ soldier.identity().profile() ].uiTotalCostToDate = gMercProfiles[ soldier.identity().profile() ].sSalary * soldier.employment().totalLength();
						}
					}
				}

if( g_lang == i18n::Lang::de ) {
				// Fix neutral flags
				if ( guiCurrentSaveGameVersion < 94 )
				{
					if ( soldier.roster().team() == OUR_TEAM && soldier.aiBehavior().neutral() && soldier.assignment().current() != ASSIGNMENT_POW )
					{
						// turn off neutral flag
						soldier.aiBehavior().neutral() = FALSE;
					}
				}
}

				// JA2Gold: fix next-to-previous attacker value
				soldier.combatResult().earlierAttacker() = NOBODY;
			}
		}
	}

	// Fix robot
	if ( guiCurrentSaveGameVersion <= 87 )
	{
		const UINT8 robot = CampaignMercenaryPolicy(
			GetGameContext().capabilities())
			.profile(CampaignProfileCode::Role::Robot);
		if ( gMercProfiles[ robot ].inv[ VESTPOS ] == SPECTRA_VEST )
		{
			// update this
			gMercProfiles[ robot ].inv[ VESTPOS ] = SPECTRA_VEST_18;
			gMercProfiles[ robot ].inv[ HELMETPOS ] = SPECTRA_HELMET_18;
			gMercProfiles[ robot ].inv[ LEGPOS ] = SPECTRA_LEGGINGS_18;
			gMercProfiles[ robot ].bAgility = 50;

			TacticalActor* pSoldier = FindSoldierByProfileID( robot, FALSE );
			if ( pSoldier )
			{
				pSoldier->inventory()[ VESTPOS ].usItem = SPECTRA_VEST_18;
				pSoldier->inventory()[ HELMETPOS ].usItem = SPECTRA_HELMET_18;
				pSoldier->inventory()[ LEGPOS ].usItem = SPECTRA_LEGGINGS_18;
				pSoldier->statistics().agility() = 50;
			}
		}
	}

	return( TRUE );
}


/*
BOOLEAN SavePtrInfo( PTR *pData, UINT32 uiSizeOfObject, HWFILE hFile )
{
	UINT8		ubOne = 1;
	UINT8		ubZero = 0;
	UINT32	uiNumBytesWritten;

	if( pData != NULL )
	{
		// write to the file saying we have the ....
		FileWrite( hFile, &ubOne, 1, &uiNumBytesWritten );
		if( uiNumBytesWritten != 1 )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("FAILED to Write Soldier Structure to File" ) );
			return(FALSE);
		}

		// Now save the ....
		FileWrite( hFile, pData, uiSizeOfObject, &uiNumBytesWritten );
		if( uiNumBytesWritten != uiSizeOfObject )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("FAILED to Write Soldier Structure to File" ) );
			return(FALSE);
		}
	}
	else
	{
		// write to the file saying we DO NOT have the ...
		FileWrite( hFile, &ubZero, 1, &uiNumBytesWritten );
		if( uiNumBytesWritten != 1 )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("FAILED to Write Soldier Structure to File" ) );
			return(FALSE);
		}
	}

	return( TRUE );
}



BOOLEAN LoadPtrInfo( PTR *pData, UINT32 uiSizeOfObject, HWFILE hFile )
{
	UINT8		ubOne = 1;
	UINT8		ubZero = 0;
	UINT32	uiNumBytesRead;

	// Read the file to see if we have to load the ....
	FileRead( hFile, &ubOne, 1, &uiNumBytesRead );
	if( uiNumBytesRead != 1 )
	{
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("FAILED to Read Soldier Structure from File" ) );
		return(FALSE);
	}

	if( ubOne )
	{
		// if there is memory already allocated, free it
		MemFree( pData );

		//Allocate space for the structure data
		*pData = MemAlloc( uiSizeOfObject );
		if( pData == NULL )
			return( FALSE );

		// Now Load the ....
		FileRead( hFile, pData, uiSizeOfObject, &uiNumBytesRead );
		if( uiNumBytesRead != uiSizeOfObject )
		{
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("FAILED to Write Soldier Structure to File" ) );
			return(FALSE);
		}
	}
	else
	{
		// if there is memory already allocated, free it
		if( pData )
		{
			MemFree( pData );
			pData = NULL;
		}
	}


	return( TRUE );
}
*/

BOOLEAN SaveFilesToSavedGame( STR pSrcFileName, HWFILE hFile )
{
	UINT32	uiFileSize=0;
	UINT32	uiNumBytesWritten=0;
	HWFILE	hSrcFile=NULL;
	UINT8	*pData=NULL;
	UINT32	uiNumBytesRead=0;
	
	if(FileExists(pSrcFileName))
	{
		//open the file
		hSrcFile = FileOpen( pSrcFileName, FILE_ACCESS_READ | FILE_OPEN_EXISTING, FALSE );
	}

	if( !hSrcFile )
	{
		// Write the the size of the file to the saved game file
		uiFileSize = 0;
		FileWrite( hFile, &uiFileSize, sizeof( UINT32 ), &uiNumBytesWritten );
		if( uiNumBytesWritten != sizeof( UINT32 ) )
		{
			return(FALSE);
		}
		return( TRUE );
	}

#ifdef JA2BETAVERSION
	++guiNumberOfMapTempFiles;		//Increment counter:	To determine where the temp files are crashing
#endif
	
	//Get the file size of the source data file
	uiFileSize = FileGetSize( hSrcFile );
	if( uiFileSize == 0 )
	{
		FileClose( hSrcFile );
		return( FALSE );
	}

	// Write the the size of the file to the saved game file
	FileWrite( hFile, &uiFileSize, sizeof( UINT32 ), &uiNumBytesWritten );
	if( uiNumBytesWritten != sizeof( UINT32 ) )
	{
		FileClose( hSrcFile );
		return(FALSE);
	}

	//Allocate a buffer to read the data into
	pData = (UINT8 *) MemAlloc( uiFileSize );
	if( pData == NULL )
	{
		FileClose( hSrcFile );
		return( FALSE );
	}
	memset( pData, 0, uiFileSize);

	// Read the saource file into the buffer
	FileRead( hSrcFile, pData, uiFileSize, &uiNumBytesRead );
	if( uiNumBytesRead != uiFileSize )
	{
		FileClose( hSrcFile );
		//Free the buffer
		MemFree( pData );

		return(FALSE);
	}

	// Write the buffer to the saved game file
	FileWrite( hFile, pData, uiFileSize, &uiNumBytesWritten );
	if( uiNumBytesWritten != uiFileSize )
	{
		FileClose( hSrcFile );
		//Free the buffer
		MemFree( pData );

		return(FALSE);
	}

	//Free the buffer
	MemFree( pData );

	//Clsoe the source data file
	FileClose( hSrcFile );

#ifdef JA2BETAVERSION
	//Write out the name of the temp file so we can track whcih ones get loaded, and saved
	WriteTempFileNameToFile( pSrcFileName, uiFileSize, hFile );
#endif

	return( TRUE );
}

BOOLEAN LoadFilesFromSavedGame( STR pSrcFileName, HWFILE hFile )
{
	UINT32	uiFileSize=0;
	UINT32	uiNumBytesWritten=0;
	HWFILE	hSrcFile=0;
	UINT8		*pData=NULL;
	UINT32	uiNumBytesRead=0;
		
	//If the source file exists, delete it
	if( FileExists( pSrcFileName ) )
	{
		if( !FileDelete( pSrcFileName ) )
		{
			//unable to delete the original file
			return( FALSE );
		}
	}

#ifdef JA2BETAVERSION
	++guiNumberOfMapTempFiles;		//Increment counter:	To determine where the temp files are crashing
#endif

	//open the destination file to write to
	hSrcFile = FileOpen( pSrcFileName, FILE_ACCESS_WRITE | FILE_CREATE_ALWAYS, FALSE );
	if( !hSrcFile )
	{
		//error, we cant open the saved game file
		return( FALSE );
	}

	// Read the size of the data 
	FileRead( hFile, &uiFileSize, sizeof( UINT32 ), &uiNumBytesRead );
	if( uiNumBytesRead != sizeof( UINT32 ) )
	{
		FileClose( hSrcFile );

		return(FALSE);
	}

	//if there is nothing in the file, return;
	if( uiFileSize == 0 )
	{
		FileClose( hSrcFile );
		return( TRUE );
	}

	//Allocate a buffer to read the data into
	pData = (UINT8 *) MemAlloc( uiFileSize );
	if( pData == NULL )
	{
		FileClose( hSrcFile );
		return( FALSE );
	}
	//ADB looks hardly necessary if there is a read right below
	//memset( pData, 0, uiFileSize);

	// Read into the buffer
	FileRead( hFile, pData, uiFileSize, &uiNumBytesRead );
	if( uiNumBytesRead != uiFileSize )
	{
		FileClose( hSrcFile );

		//Free the buffer
		MemFree( pData );

		return(FALSE);
	}

	// Write the buffer to the new file
	FileWrite( hSrcFile, pData, uiFileSize, &uiNumBytesWritten );
	if( uiNumBytesWritten != uiFileSize )
	{
		FileClose( hSrcFile );
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("FAILED to Write to the %s File", pSrcFileName ) );
		//Free the buffer
		MemFree( pData );

		return(FALSE);
	}

	//Free the buffer
	MemFree( pData );

	//Close the source data file
	FileClose( hSrcFile );

#ifdef JA2BETAVERSION
	WriteTempFileNameToFile( pSrcFileName, uiFileSize, hFile );
#endif

	return( TRUE );
}


BOOLEAN SaveEmailToSavedGame( HWFILE hFile )
{
	UINT32	uiNumOfEmails=0;
	EmailPtr	pEmail = pEmailList;
	UINT32	cnt;
	UINT32	uiStringLength=0;

	//loop through all the email to find out the total number
	while(pEmail)
	{
		if (uiNumOfEmails < EMAIL_VAL)
		{
			gEmailT[uiNumOfEmails] = {};
			gEmailT[uiNumOfEmails].EmailVersion = pEmail->EmailVersion;
			gEmailT[uiNumOfEmails].EmailType = pEmail->EmailType;
		}
		pEmail=pEmail->Next;
		uiNumOfEmails++;
		if (uiNumOfEmails > EMAIL_VAL) return FALSE;
	}

	//write the number of email messages
	if (!WriteLaptopFileExact(
			hFile, &uiNumOfEmails, sizeof(uiNumOfEmails))) return FALSE;

	//loop trhough all the emails, add each one individually
	pEmail = pEmailList;
	for( cnt=0; cnt<uiNumOfEmails; ++cnt)
	{
		std::size_t subjectLength = 0;
		if (!pEmail || !LaptopEmailListModel::BoundedLength(
				pEmail->pSubject, MAIL_STRING_SIZE - 1, subjectLength)) return FALSE;
		uiStringLength = static_cast<UINT32>(
			(subjectLength + 1) * sizeof(CHAR16));

		//write the length of the current emails subject to the saved game file
		if (!WriteLaptopFileExact(
				hFile, &uiStringLength, sizeof(uiStringLength))) return FALSE;

		//write the subject of the current email to the saved game file
		if (!WriteLaptopFileExact(
				hFile, pEmail->pSubject, uiStringLength)) return FALSE;

		//Get the current emails data and asign it to the 'Saved email' struct
		SavedEmailStruct SavedEmail{};
		SavedEmail.usOffset = pEmail->usOffset;
		SavedEmail.usLength = pEmail->usLength;
		SavedEmail.ubSender = pEmail->ubSender;
		SavedEmail.iDate = pEmail->iDate;
		SavedEmail.iId = pEmail->iId;
		SavedEmail.iFirstData = pEmail->iFirstData;
		SavedEmail.uiSecondData = pEmail->uiSecondData;
		SavedEmail.fRead = pEmail->fRead;
		SavedEmail.fNew = pEmail->fNew;
		SavedEmail.iThirdData = pEmail->iThirdData;
		SavedEmail.iFourthData = pEmail->iFourthData;
		SavedEmail.uiFifthData = pEmail->uiFifthData;
		SavedEmail.uiSixData = pEmail->uiSixData;
		SavedEmail.iCurrentIMPPosition = pEmail->iCurrentIMPPosition;

		// WANNE.MAIL: Fix
		SavedEmail.iCurrentShipmentDestinationID = pEmail->iCurrentShipmentDestinationID;

		// write the email header to the saved game file
		if (!WriteLaptopFileExact(
				hFile, &SavedEmail, sizeof(SavedEmail))) return FALSE;

		//advance to the next email
		pEmail = pEmail->Next;
	}

	return( TRUE );
}


struct SavedEmailSubjectAllocationDeleter
{
	void operator()(CHAR16 *subject) const noexcept
	{
		if (subject) MemFree(subject);
	}
};

struct LoadedEmailListDeleter
{
	void operator()(EmailPtr email) const noexcept
	{
		while (email)
		{
			EmailPtr next = email->Next;
			if (email->pSubject) MemFree(email->pSubject);
			MemFree(email);
			email = next;
		}
	}
};

BOOLEAN LoadEmailFromSavedGame( HWFILE hFile )
{
	UINT32		uiNumOfEmails=0;
	UINT32		uiSizeOfSubject=0;
	EmailPtr tail = nullptr;
	std::unique_ptr<Email, LoadedEmailListDeleter> loadedEmails;
	std::unique_ptr<CHAR16, SavedEmailSubjectAllocationDeleter> subject;
	UINT32		cnt;

	//read in the number of email messages
	if (!ReadLaptopFileExact(
			hFile, &uiNumOfEmails, sizeof(uiNumOfEmails)) ||
		uiNumOfEmails > EMAIL_VAL) return FALSE;

	//loop through all the emails, add each one individually
	for( cnt=0; cnt<uiNumOfEmails; cnt++)
	{
		//get the length of the email subject
		if (!ReadLaptopFileExact(
				hFile, &uiSizeOfSubject, sizeof(uiSizeOfSubject)) ||
			!LaptopEmailListModel::IsSerializedSubjectSizeValid(
				uiSizeOfSubject, sizeof(CHAR16), MAIL_STRING_SIZE - 1))
			return FALSE;

		//allocate space for the subject
		subject.reset(static_cast<CHAR16*>(
			MemAlloc(uiSizeOfSubject)));
		if (!subject || !ReadLaptopFileExact(
				hFile, subject.get(), uiSizeOfSubject)) return FALSE;
		const std::size_t subjectCharacters =
			uiSizeOfSubject / sizeof(CHAR16);
		if (subject.get()[subjectCharacters - 1] != L'\0') return FALSE;

		//CHRISL: Adjust this so we can change the SavedEmailStruct without hurting savegame compatability
		//get the rest of the data from the email
		SavedEmailStruct SavedEmail{};
		INT32	numBytesRead = 0, temp;
		numBytesRead = ReadFieldByField(hFile, &SavedEmail.usOffset, sizeof(SavedEmail.usOffset), sizeof(UINT16), numBytesRead);
		numBytesRead = ReadFieldByField(hFile, &SavedEmail.usLength, sizeof(SavedEmail.usLength), sizeof(UINT16), numBytesRead);
		numBytesRead = ReadFieldByField(hFile, &SavedEmail.ubSender, sizeof(SavedEmail.ubSender), sizeof(UINT8), numBytesRead);
		numBytesRead = ReadFieldByField(hFile, &SavedEmail.iDate, sizeof(SavedEmail.iDate), sizeof(UINT32), numBytesRead);
		numBytesRead = ReadFieldByField(hFile, &SavedEmail.iId, sizeof(SavedEmail.iId), sizeof(INT32), numBytesRead);
		numBytesRead = ReadFieldByField(hFile, &SavedEmail.iFirstData, sizeof(SavedEmail.iFirstData), sizeof(INT32), numBytesRead);
		numBytesRead = ReadFieldByField(hFile, &SavedEmail.uiSecondData, sizeof(SavedEmail.uiSecondData), sizeof(UINT32), numBytesRead);
		numBytesRead = ReadFieldByField(hFile, &SavedEmail.iThirdData, sizeof(SavedEmail.iThirdData), sizeof(INT32), numBytesRead);
		numBytesRead = ReadFieldByField(hFile, &SavedEmail.iFourthData, sizeof(SavedEmail.iFourthData), sizeof(INT32), numBytesRead);
		numBytesRead = ReadFieldByField(hFile, &SavedEmail.uiFifthData, sizeof(SavedEmail.uiFifthData), sizeof(UINT32), numBytesRead);
		numBytesRead = ReadFieldByField(hFile, &SavedEmail.uiSixData, sizeof(SavedEmail.uiSixData), sizeof(UINT32), numBytesRead);
		numBytesRead = ReadFieldByField(hFile, &SavedEmail.fRead, sizeof(SavedEmail.fRead), sizeof(BOOLEAN), numBytesRead);
		numBytesRead = ReadFieldByField(hFile, &SavedEmail.fNew, sizeof(SavedEmail.fNew), sizeof(BOOLEAN), numBytesRead);
		numBytesRead = ReadFieldByField(hFile, &SavedEmail.iCurrentIMPPosition, sizeof(SavedEmail.iCurrentIMPPosition), sizeof(INT32), numBytesRead);
		if(guiCurrentSaveGameVersion >= BR_EMAIL_DATA_CHANGE){
			numBytesRead = ReadFieldByField(hFile, &SavedEmail.iCurrentShipmentDestinationID, sizeof(SavedEmail.iCurrentShipmentDestinationID), sizeof(INT16), numBytesRead);
			//We need these extra 2 bytes so that the structure's total size is evenly divisible by 4
			numBytesRead = ReadFieldByField(hFile, &temp, sizeof(INT16), sizeof(INT16), numBytesRead);
		} else {
			numBytesRead += sizeof(INT16);
			numBytesRead += sizeof(INT16);
		}
		//FileRead( hFile, &SavedEmail, sizeof( SavedEmailStruct ), &uiNumBytesRead );
		//if( uiNumBytesRead != sizeof( SavedEmailStruct ) )
		if(numBytesRead != sizeof( SavedEmailStruct ))
		{
			return(FALSE);
		}
		if (!LaptopEmailListModel::IsIndexInRange(
				SavedEmail.iId, EMAIL_VAL)) return FALSE;
		for (EmailPtr existing = loadedEmails.get(); existing;
			existing = existing->Next)
		{
			if (existing->iId == SavedEmail.iId) return FALSE;
		}

		//
		//add the email
		//

		//if we havent allocated space yet
		EmailPtr loadedEmail = static_cast<EmailPtr>(MemAlloc(sizeof(Email)));
		if (!loadedEmail) return FALSE;
		std::memset(loadedEmail, 0, sizeof(Email));
		loadedEmail->usOffset = SavedEmail.usOffset;
		loadedEmail->usLength = SavedEmail.usLength;
		loadedEmail->ubSender = SavedEmail.ubSender;
		loadedEmail->iDate = SavedEmail.iDate;
		loadedEmail->iId = SavedEmail.iId;
		loadedEmail->fRead = SavedEmail.fRead;
		loadedEmail->fNew = SavedEmail.fNew;
		loadedEmail->pSubject = subject.release();
		loadedEmail->iFirstData = SavedEmail.iFirstData;
		loadedEmail->uiSecondData = SavedEmail.uiSecondData;
		loadedEmail->iThirdData = SavedEmail.iThirdData;
		loadedEmail->iFourthData = SavedEmail.iFourthData;
		loadedEmail->uiFifthData = SavedEmail.uiFifthData;
		loadedEmail->uiSixData = SavedEmail.uiSixData;
		loadedEmail->iCurrentIMPPosition = SavedEmail.iCurrentIMPPosition;

		// WANNE.MAIL: Fix
		loadedEmail->iCurrentShipmentDestinationID =
			SavedEmail.iCurrentShipmentDestinationID;

		//add the current email in
		loadedEmail->Prev = tail;
		if (tail) tail->Next = loadedEmail;
		else loadedEmails.reset(loadedEmail);
		tail = loadedEmail;
	}

	if (!ReplaceEmailListFromSavedGame(loadedEmails.get())) return FALSE;
	loadedEmails.release();
	return TRUE;
}


// Portable (save-format v2) field list for the tactical-status compatibility
// section. Runtime-owned turn, creature-quote, and interrupt-control values
// retain their exact legacy positions through TacticalStatusPersistenceFields.
// CHAR16 zTopMessageString via wstr; SoldierID fields via their UINT16 .i.
// The team block retains its exact historical 20-byte record layout while
// runtime-owned population/activity values are projected into and restored
// from their established offsets. Replaces the legacy raw-blob save /
// ReadFieldByField load pair.
struct TacticalTeamPersistenceRecord
{
	UINT16 firstId = 0;
	UINT16 lastId = 0;
	UINT32 radarColor = 0;
	INT8 side = 0;
	UINT8 paddingAfterSide = 0;
	INT16 menInSector = 0;
	UINT16 lastMercToRadio = 0;
	INT8 active = 0;
	INT8 awareOfOpposition = 0;
	INT8 human = 0;
	UINT8 trailingPadding[3] = {};
};

static_assert(std::is_standard_layout<TacticalTeamPersistenceRecord>::value,
	"Tactical team save record must remain a standard-layout byte record");
static_assert(std::is_trivially_copyable<TacticalTeamPersistenceRecord>::value,
	"Tactical team save record must remain safe for exact byte transfer");
static_assert(sizeof(TacticalTeamPersistenceRecord) == 20,
	"Tactical team save record must retain its established 20-byte layout");
static_assert(alignof(TacticalTeamPersistenceRecord) == 4,
	"Tactical team save record alignment changed");
static_assert(offsetof(TacticalTeamPersistenceRecord, firstId) == 0,
	"Tactical team first ID moved within the save record");
static_assert(offsetof(TacticalTeamPersistenceRecord, lastId) == 2,
	"Tactical team last ID moved within the save record");
static_assert(offsetof(TacticalTeamPersistenceRecord, radarColor) == 4,
	"Tactical team radar color moved within the save record");
static_assert(offsetof(TacticalTeamPersistenceRecord, side) == 8,
	"Tactical team side moved within the save record");
static_assert(offsetof(TacticalTeamPersistenceRecord, paddingAfterSide) == 9,
	"Tactical team interior padding moved within the save record");
static_assert(offsetof(TacticalTeamPersistenceRecord, menInSector) == 10,
	"Tactical team population moved within the save record");
static_assert(offsetof(TacticalTeamPersistenceRecord, lastMercToRadio) == 12,
	"Tactical team radio owner moved within the save record");
static_assert(offsetof(TacticalTeamPersistenceRecord, active) == 14,
	"Tactical team activity moved within the save record");
static_assert(offsetof(TacticalTeamPersistenceRecord, awareOfOpposition) == 15,
	"Tactical team awareness moved within the save record");
static_assert(offsetof(TacticalTeamPersistenceRecord, human) == 16,
	"Tactical team human-control flag moved within the save record");
static_assert(offsetof(TacticalTeamPersistenceRecord, trailingPadding) == 17,
	"Tactical team trailing padding moved within the save record");

struct TacticalStatusPersistenceFields
{
	UINT32 flags = 0;
	TacticalTeamPersistenceRecord teams[MAXTEAMS] = {};
	UINT8 currentTeam = 0;
	UINT8 pendingCombatActions = 0;
	BOOLEAN saidCreatureFlavourQuote = FALSE;
	BOOLEAN hasSeenCreature = FALSE;
	BOOLEAN saidCreatureSmellQuote = FALSE;
	UINT16 creatureTenseQuoteDelay = 0;
	UINT32 creatureTenseQuoteLastUpdate = 0;
	UINT8 interruptPending = 0;
	BOOLEAN playerInterruptsDisabled = FALSE;
};

static void CaptureTacticalTeamPersistence(
	TacticalStatusPersistenceFields& state )
{
	static_assert(MAXTEAMS == TacticalWorldSession::TacticalTeamCount,
		"JA2 and runtime tactical-team counts diverged");
	for (int team = 0; team < MAXTEAMS; ++team)
	{
		const TacticalTeamType& source = gTacticalStatus.Team[team];
		const TacticalWorldSession::Snapshot::TeamPopulation* population =
			CaptureJa2TacticalTeamPopulation(static_cast<std::size_t>(team));
		TacticalTeamPersistenceRecord& target = state.teams[team];
		target.firstId = source.bFirstID.i;
		target.lastId = source.bLastID.i;
		target.radarColor = source.RadarColor;
		target.side = source.bSide;
		target.menInSector = population ? population->menInSector : 0;
		target.lastMercToRadio = source.ubLastMercToRadio.i;
		target.active = population ? population->active : 0;
		target.awareOfOpposition = source.bAwareOfOpposition;
		target.human = source.bHuman;
	}
}

static void RestoreTacticalTeamPersistence(
	const TacticalStatusPersistenceFields& state )
{
	for (int team = 0; team < MAXTEAMS; ++team)
	{
		const TacticalTeamPersistenceRecord& source = state.teams[team];
		TacticalTeamType& target = gTacticalStatus.Team[team];
		target.bFirstID.i = source.firstId;
		target.bLastID.i = source.lastId;
		target.RadarColor = source.radarColor;
		target.bSide = source.side;
		target.ubLastMercToRadio.i = source.lastMercToRadio;
		target.bAwareOfOpposition = source.awareOfOpposition;
		target.bHuman = source.human;
		(void)SetJa2TacticalTeamPopulation(
			static_cast<std::size_t>(team),
			source.menInSector,
			source.active);
	}
}

template<class Ar> static void XferTacticalStatus(
	Ar& ar, TacticalStatusType& s, TacticalStatusPersistenceFields& state )
{
	int i;
	ar.u32(state.flags);
	ar.bytes(&state.teams, sizeof(state.teams));
	ar.u8 (state.currentTeam);
	ar.i32(s.sSlideTarget);
	ar.i16(s.sSlideReason_UNUSED);
	ar.u32(s.uiTimeSinceMercAIStart);
	ar.i8 (s.fPanicFlags);
	ar.i32(s.sPanicTriggerGridNoUnused);
	ar.i16(s.sHandGrid);
	ar.u16(s.ubSpottersCalledForBy.i);
	ar.u16(s.ubTheChosenOne.i);
	ar.u32(s.uiTimeOfLastInput);
	ar.u32(s.uiTimeSinceDemoOn);
	ar.u32(s.uiCountdownToRestart);
	ar.boolean(s.fGoingToEnterDemo);
	ar.boolean(s.fNOTDOLASTDEMO);
	ar.boolean(s.fMultiplayer);
	// Not a yes or no: 2 and 3 are "will be hostile" and "hostile".
	for (i = 0; i < NUM_CIV_GROUPS; ++i) ar.u8(s.fCivGroupHostile[i]);
	ar.u8 (s.ubLastBattleSectorX);
	ar.u8 (s.ubLastBattleSectorY);
	ar.boolean(s.fLastBattleWon);
	ar.i8 (s.bOriginalSizeOfEnemyForce);
	ar.i8 (s.bPanicTriggerIsAlarmUnused);
	ar.boolean(s.fVirginSector);
	ar.boolean(s.fEnemyInSector);
	ar.boolean(s.fInterruptOccurred);
	ar.i8 (s.bRealtimeSpeed);
	ar.u8 (s.ubEnemyIntention);
	ar.u8 (s.ubEnemyIntendedRetreatDirection);
	ar.u16(s.ubEnemySightingOnTheirTurnEnemyID.i);
	ar.u16(s.ubEnemySightingOnTheirTurnPlayerID.i);
	ar.boolean(s.fEnemySightingOnTheirTurn);
	ar.boolean(s.fAutoBandageMode);
	ar.u8 (state.pendingCombatActions);
	ar.i8 (s.bNumEnemiesFoughtInBattleUnused);
	ar.u16(s.ubEngagedInConvFromActionMercID);
	ar.u16(s.usTactialTurnLimitCounter);
	ar.boolean(s.combatUI.fInTopMessage);
	ar.u8 (s.combatUI.ubTopMessageType);
	ar.wstr(s.combatUI.zTopMessageString, 20);
	ar.u16(s.usTactialTurnLimitMax);
	ar.u32(s.uiTactialTurnLimitClock);
	ar.boolean(s.fTactialTurnLimitStartedBeep);
	ar.i8 (s.bBoxingState);
	ar.i8 (s.bConsNumTurnsNotSeen);
	ar.u8 (s.ubArmyGuysKilled);
	for (i = 0; i < NUM_PANIC_TRIGGERS; ++i) ar.i32(s.sPanicTriggerGridNo[i]);
	for (i = 0; i < NUM_PANIC_TRIGGERS; ++i) ar.i8 (s.bPanicTriggerIsAlarm[i]);
	for (i = 0; i < NUM_PANIC_TRIGGERS; ++i) ar.u8 (s.ubPanicTolerance[i]);
	ar.boolean(s.fAtLeastOneGuyOnMultiSelect);
	ar.boolean(state.saidCreatureFlavourQuote);
	ar.boolean(state.hasSeenCreature);
	ar.boolean(s.fKilledEnemyOnAttack);
	ar.u16(s.ubEnemyKilledOnAttack);
	ar.i8 (s.bEnemyKilledOnAttackLevel);
	ar.u16(s.ubEnemyKilledOnAttackLocation);
	ar.boolean(s.fItemsSeenOnAttack);
	ar.boolean(s.ubItemsSeenOnAttackSoldier);
	ar.boolean(s.fBeenInCombatOnce);
	ar.boolean(state.saidCreatureSmellQuote);
	ar.u32(s.usItemsSeenOnAttackGridNo);
	ar.boolean(s.fLockItemLocators);
	ar.u8 (s.ubLastQuoteSaid);
	ar.u8 (s.ubLastQuoteProfileNUm);
	ar.boolean(s.fCantGetThrough);
	ar.i32(s.sCantGetThroughGridNo);
	ar.i32(s.sCantGetThroughSoldierGridNo);
	ar.u16(s.ubCantGetThroughID.i);
	ar.boolean(s.fDidGameJustStart);
	ar.boolean(s.fStatChangeCheatOn);
	ar.u8 (s.ubLastRequesterTargetID);
	ar.boolean(s.fGoodToAllowCrows);
	ar.u8 (s.ubNumCrowsPossible);
	ar.u32(s.uiTimeCounterForGiveItemSrc);
	ar.boolean(s.fUnLockUIAfterHiddenInterrupt);
	for (i = 0; i < MAXTEAMS; ++i) ar.i8(s.bNumFoughtInBattle[i]);
	ar.u32(s.uiDecayBloodLastUpdate);
	ar.u32(s.uiTimeSinceLastInTactical);
	ar.boolean(s.fHasAGameBeenStarted);
	ar.i8 (s.bConsNumTurnsWeHaventSeenButEnemyDoes);
	ar.boolean(s.fSomeoneHit);
	ar.u32(s.uiTimeSinceLastOpplistDecay);
	ar.i8 (s.bMercArrivingQuoteBeingUsed);
	ar.u16(s.ubEnemyKilledOnAttackKiller);
	ar.boolean(s.fCountingDownForGuideDescription);
	ar.i8 (s.bGuideDescriptionCountDown);
	ar.u8 (s.ubGuideDescriptionToUse);
	ar.i8 (s.bGuideDescriptionSectorX);
	ar.i8 (s.bGuideDescriptionSectorY);
	ar.i8 (s.fEnemyFlags);
	ar.boolean(s.fAutoBandagePending);
	ar.boolean(s.fHasEnteredCombatModeSinceEntering);
	ar.boolean(s.fDontAddNewCrows);
	ar.u8 (s.ubMorePadding);
	ar.u16(state.creatureTenseQuoteDelay);
	ar.u32(state.creatureTenseQuoteLastUpdate);
	ar.u16(s.ubLastRequesterSurgeryTargetID.i);
	ar.u8 (state.interruptPending);
	ar.boolean(state.playerInterruptsDisabled);
}

BOOLEAN SaveTacticalStatusToSavedGame( HWFILE hFile )
{
	UINT32	uiNumBytesWritten;
	const INT16 savedSectorX = gWorldSectorX;
	const INT16 savedSectorY = gWorldSectorY;
	const INT8 savedSectorZ = gbWorldSectorZ;

	//write the gTacticalStatus to the saved game file (portable v2)
	{
		const TacticalWorldSession::Snapshot::CreatureQuote& creatureQuote =
			CaptureJa2TacticalCreatureQuote();
		const TacticalWorldSession::Snapshot::Interrupt& interrupt =
			CaptureJa2TacticalInterruptState();
		TacticalStatusPersistenceFields state;
		state.flags = CaptureJa2TacticalStatusFlags();
		state.currentTeam = GetJa2TacticalCurrentTeam();
		state.pendingCombatActions =
			CaptureJa2SerializedPendingCombatActions();
		state.saidCreatureFlavourQuote = static_cast<BOOLEAN>(
			creatureQuote.saidFlavourQuote ? TRUE : FALSE);
		state.hasSeenCreature = static_cast<BOOLEAN>(
			creatureQuote.hasSeenCreature ? TRUE : FALSE);
		state.saidCreatureSmellQuote = static_cast<BOOLEAN>(
			creatureQuote.saidSmellQuote ? TRUE : FALSE);
		state.creatureTenseQuoteDelay = creatureQuote.tenseDelaySeconds;
		state.creatureTenseQuoteLastUpdate =
			creatureQuote.lastTenseQuoteMilliseconds;
		state.interruptPending = interrupt.pending;
		state.playerInterruptsDisabled = static_cast<BOOLEAN>(
			interrupt.playerInterruptsDisabled ? TRUE : FALSE);
		CaptureTacticalTeamPersistence(state);
		SaveWriter w(hFile);
		SaveFieldWriter ar(w);
		XferTacticalStatus(ar, gTacticalStatus, state);
		if( !w.good() )
		{
			return(FALSE);
		}
	}

	//
	//Save the current sector location to the saved game file
	//

	// save gWorldSectorX
	FileWrite( hFile, &savedSectorX, sizeof( savedSectorX ), &uiNumBytesWritten );
	if( uiNumBytesWritten != sizeof( savedSectorX ) )
	{
		return(FALSE);
	}


	// save gWorldSectorY
	FileWrite( hFile, &savedSectorY, sizeof( savedSectorY ), &uiNumBytesWritten );
	if( uiNumBytesWritten != sizeof( savedSectorY ) )
	{
		return(FALSE);
	}


	// save gbWorldSectorZ
	FileWrite( hFile, &savedSectorZ, sizeof( savedSectorZ ), &uiNumBytesWritten );
	if( uiNumBytesWritten != sizeof( savedSectorZ ) )
	{
		return(FALSE);
	}

	return( TRUE );
}

void FailedLoadingGameCallBack( UINT8 bExitValue );


// WDS
// This was going to be used to allow for increasing the sizes of teams once a game started but it is unfinished
//TacticalTeamType savedTeamSettings[MAXTEAMS];


BOOLEAN LoadTacticalStatusFromSavedGame( HWFILE hFile )
{
	UINT32	uiNumBytesRead;
	INT16 loadedSectorX = 0;
	INT16 loadedSectorY = 0;
	INT8 loadedSectorZ = -1;

	//Read the gTacticalStatus from the saved game file (portable v2)
	TacticalStatusPersistenceFields state;
	{
		SaveReader r(hFile);
		SaveFieldReader ar(r);
		XferTacticalStatus(ar, gTacticalStatus, state);
		if( !r.good() ) {
			return(FALSE);
		}
	}
	RestoreTacticalTeamPersistence(state);
	RestoreJa2TacticalTurnState(
		state.flags, state.currentTeam, state.pendingCombatActions);
	RestoreJa2TacticalCreatureQuoteState({
		state.saidCreatureFlavourQuote != FALSE,
		state.hasSeenCreature != FALSE,
		state.saidCreatureSmellQuote != FALSE,
		state.creatureTenseQuoteDelay,
		state.creatureTenseQuoteLastUpdate});
	RestoreJa2TacticalInterruptState({
		state.interruptPending,
		state.playerInterruptsDisabled != FALSE});

//	for (unsigned idx=0; idx <= MAXTEAMS; ++idx) {
//		gTacticalStatus.Team[idx] = savedTeamSettings[idx];
//	}

	// WDS - make number of mercenaries, etc. be configurable
	// Check that the team lists match what we expect given the .ini settings

	// WANNE: In a MP game the merc counts are different than in a SP game, so disable check in a MP game
	if (!is_networked) {
		AssertEQ(OUR_TEAM,0);
		AssertEQ(OUR_TEAM+1,ENEMY_TEAM);
		AssertEQ(ENEMY_TEAM+1,CREATURE_TEAM);
		AssertEQ(CREATURE_TEAM+1,MILITIA_TEAM);
		AssertEQ(MILITIA_TEAM+1,CIV_TEAM);

		int cntFromFile[CIV_TEAM+1];
		for (int idx = OUR_TEAM; idx <= CIV_TEAM; ++idx) {
			cntFromFile[ idx ] = gTacticalStatus.Team[ idx ].bLastID - gTacticalStatus.Team[ idx ].bFirstID + 1;
		}
		int cntFromIni[5];
		cntFromIni[0] = (int)(gGameExternalOptions.ubGameMaximumNumberOfPlayerMercs + gGameExternalOptions.ubGameMaximumNumberOfPlayerVehicles);
		cntFromIni[1] = (int)gGameExternalOptions.ubGameMaximumNumberOfEnemies;
		cntFromIni[2] = (int)gGameExternalOptions.ubGameMaximumNumberOfCreatures;
		cntFromIni[3] = (int)gGameExternalOptions.ubGameMaximumNumberOfRebels;
		cntFromIni[4] = (int)gGameExternalOptions.ubGameMaximumNumberOfCivilians;
		
		const CHAR16 *errMsgTxt[] = {L"Mercenary / Vehicle", L"Enemy", L"Creature", L"Militia", L"Civilian"};
		errMsgTxt[0] = Additional113Text[ERROR_MAX_MERCSVEHICLES];
		errMsgTxt[1] = Additional113Text[ERROR_MAX_ENEMIES];
		errMsgTxt[2] = Additional113Text[ERROR_MAX_CREATURES];
		errMsgTxt[3] = Additional113Text[ERROR_MAX_MILITIA];
		errMsgTxt[4] = Additional113Text[ERROR_MAX_CIVILIANS];

		bool needToRejigger = false;
		for (int idx = OUR_TEAM; idx <= CIV_TEAM; ++idx)
		{
			// Flugente: for OUR_TEAM, from no on we use (gTacticalStatus.Team[ OUR_TEAM ].bLastID - gTacticalStatus.Team[ OUR_TEAM ].bFirstID + 1) instead of
			// gGameExternalOptions.ubGameMaximumNumberOfPlayerMercs + gGameExternalOptions.ubGameMaximumNumberOfPlayerVehicles (defined in OUR_TEAM_SIZE_NO_VEHICLE).
			// As a result, this check isn't needed anymore, as the number stays fixed (it always stayed fixed, as one couldn't continue the game if one altered it, 
			// which raises the question of why we even checked that...)
			if (idx != OUR_TEAM && cntFromFile[ idx ] < cntFromIni[ idx ])
			{
				needToRejigger = true;
			}
			else if (cntFromFile[ idx ] > cntFromIni[ idx ])
			{
				CHAR16 errorMessage[512];
				swprintf(errorMessage, Additional113Text[ADDTEXT_WRONG_TEAM_SIZE], errMsgTxt [ idx ], cntFromFile[ idx ], cntFromIni[ idx ]);
				DoScreenIndependantMessageBox(errorMessage, MSG_BOX_FLAG_OK, FailedLoadingGameCallBack );
				return FALSE;
			}
		}

		if (needToRejigger) {
			// The .ini file asked for more slots than were in the save file, so expand the slots
			for (int teamIdx = OUR_TEAM; teamIdx <= CIV_TEAM; ++teamIdx) {
				unsigned max = 0;
				switch (teamIdx) {
					case OUR_TEAM:
						max = gGameExternalOptions.ubGameMaximumNumberOfPlayerMercs + gGameExternalOptions.ubGameMaximumNumberOfPlayerVehicles;
						break;
					case ENEMY_TEAM:
						max = gGameExternalOptions.ubGameMaximumNumberOfEnemies;
						break;
					case CREATURE_TEAM:
						max = gGameExternalOptions.ubGameMaximumNumberOfCreatures;
						break;
					case MILITIA_TEAM:
						max = gGameExternalOptions.ubGameMaximumNumberOfRebels;
						break;
					case CIV_TEAM:
						max = gGameExternalOptions.ubGameMaximumNumberOfCivilians;
						break;
					// Don't worry about the others
					default:
						//
						break;
				}
				gTacticalStatus.Team[ teamIdx ].bLastID = gTacticalStatus.Team[ teamIdx ].bFirstID + max - 1;
			}
		}
	}

	//
	//Load the current sector location to the saved game file
	//

	// Stage all three coordinates before publishing the authoritative session.
	FileRead( hFile, &loadedSectorX, sizeof( loadedSectorX ), &uiNumBytesRead );
	if( uiNumBytesRead != sizeof( loadedSectorX ) )
	{
		return(FALSE);
	}


	FileRead( hFile, &loadedSectorY, sizeof( loadedSectorY ), &uiNumBytesRead );
	if( uiNumBytesRead != sizeof( loadedSectorY ) )
	{
		return(FALSE);
	}


	FileRead( hFile, &loadedSectorZ, sizeof( loadedSectorZ ), &uiNumBytesRead );
	if( uiNumBytesRead != sizeof( loadedSectorZ ) )
	{
		return(FALSE);
	}
	SetJa2TacticalWorldSector( loadedSectorX, loadedSectorY, loadedSectorZ );

	return( TRUE );
}

BOOLEAN LoadSavedGame(int ubSavedGameID)
{
	if (IsDedicatedCampaignPersistenceRequested()) return FALSE;
	return LoadSavedGameFromPathImpl(ubSavedGameID, nullptr,
		LegacySaveInvocation::Interactive);
}

bool LoadDedicatedCampaignGame(DedicatedCampaignSlot slot) noexcept
{
	try
	{
		const int legacySlot = DedicatedLegacySaveSlot(slot);
		if (legacySlot < 0) return false;
		return LoadSavedGameFromPathImpl(legacySlot,
			DedicatedCampaignLogicalScratch(slot),
			LegacySaveInvocation::DedicatedCampaign) == TRUE;
	}
	catch (...)
	{
		return false;
	}
}



BOOLEAN CopySavedSoldierInfoToNewSoldier( TacticalActor *pDestSourceInfo, TacticalActor *pSourceInfo )
{
	*pDestSourceInfo = *pSourceInfo;
	return( TRUE );
}


BOOLEAN SetMercsInsertionGridNo( )
{
	UINT16 cnt=0;
	Ja2SoldierRepository& soldiers = GetJa2SoldierRepository();

	// loop through all the mercs
	for ( cnt=0; cnt < TOTAL_SOLDIERS; cnt++ )
	{
		TacticalActor& soldier = soldiers.record(cnt);
		//if the soldier is active
		if( soldier.roster().active() )
		{
			if( !TileIsOutOfBounds(soldier.position().gridNo()))
			{
				//set the insertion type to gridno
				soldier.deployment().strategicInsertionCode() = INSERTION_CODE_GRIDNO;

				//set the insertion gridno
				soldier.deployment().strategicInsertionData() = soldier.position().gridNo();

				//set the gridno
				soldier.position().gridNo() = NOWHERE;
			}
		}
	}

	return( TRUE );
}


BOOLEAN SaveOppListInfoToSavedGame( HWFILE hFile )
{
	UINT32	uiSaveSize=0;
	UINT32	uiNumBytesWritten=0;


	// Save the Public Opplist
	uiSaveSize = MAXTEAMS * TOTAL_SOLDIERS;
	FileWrite( hFile, gbPublicOpplist, uiSaveSize, &uiNumBytesWritten );
	if( uiNumBytesWritten != uiSaveSize )
	{
		return( FALSE );
	}

	// Save the Seen Oppenents
	uiSaveSize = TOTAL_SOLDIERS * TOTAL_SOLDIERS;
	FileWrite( hFile, gbSeenOpponents, uiSaveSize, &uiNumBytesWritten );
	if( uiNumBytesWritten != uiSaveSize )
	{
		return( FALSE );
	}



	// Save the Last Known Opp Locations
	uiSaveSize = TOTAL_SOLDIERS * TOTAL_SOLDIERS;
	FileWrite( hFile, gsLastKnownOppLoc, uiSaveSize, &uiNumBytesWritten );
	if( uiNumBytesWritten != uiSaveSize )
	{
		return( FALSE );
	}

	// Save the Last Known Opp Level
	uiSaveSize = TOTAL_SOLDIERS * TOTAL_SOLDIERS;
	FileWrite( hFile, gbLastKnownOppLevel, uiSaveSize, &uiNumBytesWritten );
	if( uiNumBytesWritten != uiSaveSize )
	{
		return( FALSE );
	}


	// Save the Public Last Known Opp Locations
	uiSaveSize = MAXTEAMS * TOTAL_SOLDIERS;
	FileWrite( hFile, gsPublicLastKnownOppLoc, uiSaveSize, &uiNumBytesWritten );
	if( uiNumBytesWritten != uiSaveSize )
	{
		return( FALSE );
	}

	// Save the Public Last Known Opp Level
	uiSaveSize = MAXTEAMS * TOTAL_SOLDIERS;
	FileWrite( hFile, gbPublicLastKnownOppLevel, uiSaveSize, &uiNumBytesWritten );
	if( uiNumBytesWritten != uiSaveSize )
	{
		return( FALSE );
	}


	// Save the Public Noise Volume
	uiSaveSize = MAXTEAMS;
	FileWrite( hFile, gubPublicNoiseVolume, uiSaveSize, &uiNumBytesWritten );
	if( uiNumBytesWritten != uiSaveSize )
	{
		return( FALSE );
	}

	// Save the Public Last Noise Gridno
	uiSaveSize = MAXTEAMS;
	FileWrite( hFile, gsPublicNoiseGridNo, uiSaveSize, &uiNumBytesWritten );
	if( uiNumBytesWritten != uiSaveSize )
	{
		return( FALSE );
	}



	return( TRUE );
}


BOOLEAN LoadOppListInfoFromSavedGame( HWFILE hFile )
{
	UINT32	uiLoadSize=0;
	UINT32	uiNumBytesRead=0;

	// Load the Public Opplist
	uiLoadSize = MAXTEAMS * TOTAL_SOLDIERS;
	FileRead( hFile, gbPublicOpplist, uiLoadSize, &uiNumBytesRead );
	if( uiNumBytesRead != uiLoadSize )
	{
		return( FALSE );
	}

	// Load the Seen Oppenents
	uiLoadSize = TOTAL_SOLDIERS * TOTAL_SOLDIERS;
	FileRead( hFile, gbSeenOpponents, uiLoadSize, &uiNumBytesRead );
	if( uiNumBytesRead != uiLoadSize )
	{
		return( FALSE );
	}



	// Load the Last Known Opp Locations
	uiLoadSize = TOTAL_SOLDIERS * TOTAL_SOLDIERS;
	FileRead( hFile, gsLastKnownOppLoc, uiLoadSize, &uiNumBytesRead );
	if( uiNumBytesRead != uiLoadSize )
	{
		return( FALSE );
	}

	// Load the Last Known Opp Level
	uiLoadSize = TOTAL_SOLDIERS * TOTAL_SOLDIERS;
	FileRead( hFile, gbLastKnownOppLevel, uiLoadSize, &uiNumBytesRead );
	if( uiNumBytesRead != uiLoadSize )
	{
		return( FALSE );
	}


	// Load the Public Last Known Opp Locations
	uiLoadSize = MAXTEAMS * TOTAL_SOLDIERS;
	FileRead( hFile, gsPublicLastKnownOppLoc, uiLoadSize, &uiNumBytesRead );
	if( uiNumBytesRead != uiLoadSize )
	{
		return( FALSE );
	}

	// Load the Public Last Known Opp Level
	uiLoadSize = MAXTEAMS * TOTAL_SOLDIERS;
	FileRead( hFile, gbPublicLastKnownOppLevel, uiLoadSize, &uiNumBytesRead );
	if( uiNumBytesRead != uiLoadSize )
	{
		return( FALSE );
	}


	// Load the Public Noise Volume
	uiLoadSize = MAXTEAMS;
	FileRead( hFile, gubPublicNoiseVolume, uiLoadSize, &uiNumBytesRead );
	if( uiNumBytesRead != uiLoadSize )
	{
		return( FALSE );
	}

	// Load the Public Last Noise Gridno
	uiLoadSize = MAXTEAMS;
	FileRead( hFile, gsPublicNoiseGridNo, uiLoadSize, &uiNumBytesRead );
	if( uiNumBytesRead != uiLoadSize )
	{
		return( FALSE );
	}

	return( TRUE );
}

BOOLEAN SaveWatchedLocsToSavedGame( HWFILE hFile )
{
	UINT32	uiArraySize;
	UINT32	uiSaveSize=0;
	UINT32	uiNumBytesWritten=0;

	uiArraySize = TOTAL_SOLDIERS * NUM_WATCHED_LOCS;

	// save locations of watched points
	uiSaveSize = uiArraySize * sizeof( INT16 );
	FileWrite( hFile, gsWatchedLoc, uiSaveSize, &uiNumBytesWritten );
	if( uiNumBytesWritten != uiSaveSize )
	{
		return( FALSE );
	}

	uiSaveSize = uiArraySize * sizeof( INT8 );

	FileWrite( hFile, gbWatchedLocLevel, uiSaveSize, &uiNumBytesWritten );
	if( uiNumBytesWritten != uiSaveSize )
	{
		return( FALSE );
	}

	FileWrite( hFile, gubWatchedLocPoints, uiSaveSize, &uiNumBytesWritten );
	if( uiNumBytesWritten != uiSaveSize )
	{
		return( FALSE );
	}

	FileWrite( hFile, gfWatchedLocReset, uiSaveSize, &uiNumBytesWritten );
	if( uiNumBytesWritten != uiSaveSize )
	{
		return( FALSE );
	}

	return( TRUE );
}


BOOLEAN LoadWatchedLocsFromSavedGame( HWFILE hFile )
{
	UINT32	uiArraySize;
	UINT32	uiLoadSize=0;
	UINT32	uiNumBytesRead=0;

	uiArraySize = TOTAL_SOLDIERS * NUM_WATCHED_LOCS;

	uiLoadSize = uiArraySize * sizeof( INT16 );
	FileRead( hFile, gsWatchedLoc, uiLoadSize, &uiNumBytesRead );
	if( uiNumBytesRead != uiLoadSize )
	{
		return( FALSE );
	}

	uiLoadSize = uiArraySize * sizeof( INT8 );
	FileRead( hFile, gbWatchedLocLevel, uiLoadSize, &uiNumBytesRead );
	if( uiNumBytesRead != uiLoadSize )
	{
		return( FALSE );
	}

	FileRead( hFile, gubWatchedLocPoints, uiLoadSize, &uiNumBytesRead );
	if( uiNumBytesRead != uiLoadSize )
	{
		return( FALSE );
	}

	FileRead( hFile, gfWatchedLocReset, uiLoadSize, &uiNumBytesRead );
	if( uiNumBytesRead != uiLoadSize )
	{
		return( FALSE );
	}


	return( TRUE );
}

void CreateSavedGameFileNameFromNumber( UINT8 ubSaveGameID, CHAR8 *pzNewFileName, size_t filenameCapacity )
{
	//if we are creating the QuickSave file
	if( ubSaveGameID == 0 )
	{
#ifdef JA2BETAVERSION
		//if the user wants to have consecutive quick saves
		if( gfUseConsecutiveQuickSaveSlots )
		{
			//if we are loading a game, and the user hasnt saved any consecutinve saves, load the defualt save
			if( guiCurrentQuickSaveNumber == 0 )
				snprintf( pzNewFileName, filenameCapacity, "%s\\%S.%S", gSaveDir, pMessageStrings[ MSG_QUICKSAVE_NAME ], pMessageStrings[ MSG_SAVEEXTENSION ] );
			else
				snprintf( pzNewFileName, filenameCapacity, "%s\\%S%02d.%S", gSaveDir, pMessageStrings[ MSG_QUICKSAVE_NAME ], guiCurrentQuickSaveNumber, pMessageStrings[ MSG_SAVEEXTENSION ] );
		}
		else
#endif
			snprintf( pzNewFileName, filenameCapacity, "%s\\%S.%S", gSaveDir, pMessageStrings[ MSG_QUICKSAVE_NAME ], pMessageStrings[ MSG_SAVEEXTENSION ] );
	}
	else if( ubSaveGameID>= SAVE__TIMED_AUTOSAVE_SLOT1 && ubSaveGameID < SAVE__TIMED_AUTOSAVE_SLOT5 + 1 )
	{
		snprintf( pzNewFileName, filenameCapacity, "%s\\%S%02d.%S", gSaveDir, pMessageStrings[ MSG_SAVE_AUTOSAVE_FILENAME ], ubSaveGameID, pMessageStrings[ MSG_SAVEEXTENSION ] );
	}
	else if( ubSaveGameID == SAVE__END_TURN_NUM_1 || ubSaveGameID == SAVE__END_TURN_NUM_2 )
	{
		if ( ubSaveGameID == SAVE__END_TURN_NUM_1 ) 
			snprintf( pzNewFileName, filenameCapacity, "%s\\Auto%02d.%S", gSaveDir, 0, pMessageStrings[ MSG_SAVEEXTENSION ] );
		else if ( ubSaveGameID == SAVE__END_TURN_NUM_2 ) 
			snprintf( pzNewFileName, filenameCapacity, "%s\\Auto%02d.%S", gSaveDir, 1, pMessageStrings[ MSG_SAVEEXTENSION ] );
	}
	else if( ubSaveGameID == SAVE__END_TURN_NUM  )
	{
			//The name of the file
			snprintf( pzNewFileName, filenameCapacity, "%s\\Auto%02d.%S", gSaveDir, guiLastSaveGameNum, pMessageStrings[ MSG_SAVEEXTENSION ] );
	}
	else
		snprintf( pzNewFileName, filenameCapacity, "%s\\%S%02d.%S", gSaveDir, pMessageStrings[ MSG_SAVE_NAME ], ubSaveGameID - SAVE__END_TURN_NUM_2, pMessageStrings[ MSG_SAVEEXTENSION ] );
}




BOOLEAN SaveMercPathFromSoldierStruct( HWFILE hFile, UINT16 ubID )
{
	UINT32	uiNumOfNodes=0;
	TacticalActor& soldier = GetJa2SoldierRepository().record(ubID);
	PathStPtr	pTempPath = soldier.strategicPath().head();
	UINT32	uiNumBytesWritten=0;

	//loop through to get all the nodes
	while( pTempPath )
	{
		++uiNumOfNodes;
		pTempPath = pTempPath->pNext;
	}

	//Save the number of the nodes
	FileWrite( hFile, &uiNumOfNodes, sizeof( UINT32 ), &uiNumBytesWritten );
	if( uiNumBytesWritten != sizeof( UINT32 ) )
	{
		return(FALSE);
	}

	//loop through all the nodes and add them
	pTempPath = soldier.strategicPath().head();

		//loop through nodes and save all the nodes
	while( pTempPath )
	{
		//Save the node (path data only; links rebuilt on load)
		if( !SavePathNodeToFile( hFile, pTempPath ) )
		{
			return(FALSE);
		}

		pTempPath = pTempPath->pNext;
	}

	return( TRUE );
}



BOOLEAN LoadMercPathToSoldierStruct( HWFILE hFile, UINT16 ubID )
{
	UINT32	uiNumOfNodes=0;
	PathStPtr	pTempPath = NULL;
	PathStPtr	pTemp = NULL;
	UINT32	uiNumBytesRead=0;
	UINT32	cnt;
	TacticalActor& soldier = GetJa2SoldierRepository().record(ubID);
	SoldierStrategicPathComponent loadedPath;

	//Load the number of the nodes
	FileRead( hFile, &uiNumOfNodes, sizeof( UINT32 ), &uiNumBytesRead );
	if( uiNumBytesRead != sizeof( UINT32 ) )
	{
		return(FALSE);
	}
	// A strategic route cannot legitimately approach this size. Bound corrupt
	// input before it can drive an effectively unbounded allocation loop.
	constexpr UINT32 MaximumSavedStrategicPathNodes = 65536;
	if( uiNumOfNodes > MaximumSavedStrategicPathNodes )
	{
		return(FALSE);
	}

	//load all the nodes
	for( cnt=0; cnt<uiNumOfNodes; ++cnt )
	{
		//Allocate memory for the new node
		pTemp = (PathStPtr) MemAlloc( sizeof( PathSt ) );
		if( pTemp == NULL )
		{
			return( FALSE );
		}

		memset( pTemp, 0 , sizeof( PathSt ) );
		
		//Load the node (path data only; links rebuilt below)
		if( !LoadPathNodeFromFile( hFile, pTemp ) )
		{
			MemFree( pTemp);
			return(FALSE);
		}

		//Put the node into the list 
		if( cnt == 0 )
		{
			pTempPath = pTemp;
			pTemp->pPrev = NULL;
			loadedPath.adopt(pTemp);
		}
		else
		{
			pTempPath->pNext = pTemp;
			pTemp->pPrev = pTempPath;

			pTempPath = pTempPath->pNext;
		}

		pTemp->pNext = NULL;
	}

	// Commit only after the complete payload is valid. Swapping also lets the
	// temporary owner release any previous route held by a reused soldier.
	soldier.strategicPath().swapStorage(loadedPath);

	return( TRUE );
}


#ifdef JA2BETAVERSION
void InitSaveGameFilePosition()
{
	CHAR8		zFileName[ MAX_PATH ];

	sprintf( zFileName, "%s\\SaveGameFilePos%2d.txt", gSaveDir, gubSaveGameLoc );

	FileDelete( zFileName );
}

void SaveGameFilePosition( INT32 iPos, STR pMsg )
{
	HWFILE	hFile;
	CHAR8		zTempString[512];
	UINT32	uiNumBytesWritten;
	UINT32	uiStrLen=0;
	CHAR8		zFileName[MAX_PATH];

	sprintf( zFileName, "%s\\SaveGameFilePos%2d.txt", gSaveDir, gubSaveGameLoc );

	// create the save game file
	hFile = FileOpen( zFileName, FILE_ACCESS_WRITE | FILE_OPEN_ALWAYS, FALSE );
	if( !hFile )
	{
		FileClose( hFile );
		return;
	}

	FileSeek( hFile, 0, FILE_SEEK_FROM_END );

	sprintf( zTempString, "%8d	 %s\n", iPos, pMsg );
	uiStrLen = strlen( zTempString );

	FileWrite( hFile, zTempString, uiStrLen, &uiNumBytesWritten );
	if( uiNumBytesWritten != uiStrLen )
	{
		FileClose( hFile );
		return;
	}

	FileClose( hFile );
}



void InitLoadGameFilePosition()
{
	CHAR8		zFileName[MAX_PATH];

	sprintf( zFileName, "%s\\LoadGameFilePos%2d.txt", gSaveDir, gubSaveGameLoc );

	FileDelete( zFileName );
}
void LoadGameFilePosition( INT32 iPos, STR pMsg )
{
	HWFILE	hFile;
	CHAR8		zTempString[512];
	UINT32	uiNumBytesWritten;
	UINT32	uiStrLen=0;

	CHAR8		zFileName[MAX_PATH];

	sprintf( zFileName, "%s\\LoadGameFilePos%2d.txt", gSaveDir, gubSaveGameLoc );

	// create the save game file
	hFile = FileOpen( zFileName, FILE_ACCESS_WRITE | FILE_OPEN_ALWAYS, FALSE );
	if( !hFile )
	{
		FileClose( hFile );
		return;
	}

	FileSeek( hFile, 0, FILE_SEEK_FROM_END );

	sprintf( zTempString, "%8d	 %s\n", iPos, pMsg );
	uiStrLen = strlen( zTempString );

	FileWrite( hFile, zTempString, uiStrLen, &uiNumBytesWritten );
	if( uiNumBytesWritten != uiStrLen )
	{
		FileClose( hFile );
		return;
	}

	FileClose( hFile );


}
#endif



BOOLEAN SaveGeneralInfo( HWFILE hFile, UINT32 uiResumeScreen )
{
	UINT32	uiNumBytesWritten;

	GENERAL_SAVE_INFO sGeneralInfo;
	memset( &sGeneralInfo, 0, sizeof( GENERAL_SAVE_INFO ) );

	sGeneralInfo.ubMusicMode = GetMusicMode();
	sGeneralInfo.uiCurrentUniqueSoldierId = NextJa2TacticalEntityIncarnation();
	sGeneralInfo.uiCurrentScreen = uiResumeScreen;

	sGeneralInfo.usSelectedSoldier = gusSelectedSoldier;
	sGeneralInfo.sRenderCenterX = gsRenderCenterX;
	sGeneralInfo.sRenderCenterY = gsRenderCenterY;
	sGeneralInfo.fAtLeastOneMercWasHired = gfAtLeastOneMercWasHired;
	sGeneralInfo.fHavePurchasedItemsFromTony = gfHavePurchasedItemsFromTony;

	sGeneralInfo.fShowItemsFlag			= fShowItemsFlag;
	sGeneralInfo.fShowTownFlag			= fShowTownFlag;
	sGeneralInfo.fShowMineFlag			= fShowMineFlag;
	sGeneralInfo.usMapDisplayColourMode = gusMapDisplayColourMode;
	sGeneralInfo.fShowTeamFlag			= fShowTeamFlag;

	sGeneralInfo.fHelicopterAvailable = fHelicopterAvailable;

	// helicopter vehicle id
	sGeneralInfo.iHelicopterVehicleId = iHelicopterVehicleId;

	// total distance travelled
	sGeneralInfo.iTotalHeliDistanceSinceRefuel = iTotalHeliDistanceSinceRefuel;

	// total owed by player
	sGeneralInfo.iTotalAccumulatedCostByPlayer = iTotalAccumulatedCostByPlayer;

	// whether or not skyrider is alive and well? and on our side yet?
	sGeneralInfo.fSkyRiderAvailable = fSkyRiderAvailable;

	// is the heli in the air?
	sGeneralInfo.fHelicopterIsAirBorne = fHelicopterIsAirBorne;

	// is the pilot returning straight to base?
	sGeneralInfo.fHeliReturnStraightToBase = fHeliReturnStraightToBase;

	// heli hovering
	sGeneralInfo.fHoveringHelicopter = fHoveringHelicopter;

	// time started hovering
	sGeneralInfo.uiStartHoverTime = uiStartHoverTime;

	// what state is skyrider's dialogue in in?
	sGeneralInfo.uiHelicopterSkyriderTalkState = guiHelicopterSkyriderTalkState;

	// the flags for skyrider events
	sGeneralInfo.fShowEstoniRefuelHighLight = fShowEstoniRefuelHighLight;
	sGeneralInfo.fShowOtherSAMHighLight = fShowOtherSAMHighLight;
	sGeneralInfo.fShowDrassenSAMHighLight = fShowDrassenSAMHighLight;
	sGeneralInfo.fShowCambriaHospitalHighLight = fShowCambriaHospitalHighLight;

	//The current state of the weather
	sGeneralInfo.uiEnvWeather = 0;

	sGeneralInfo.ubDefaultButton = gubDefaultButton;

	sGeneralInfo.fSkyriderEmptyHelpGiven = gfSkyriderEmptyHelpGiven;
	sGeneralInfo.ubHelicopterHitsTaken = gubHelicopterHitsTaken;

	// anv: amount of hours to repair completion
	sGeneralInfo.ubHelicopterHoursToRepair = gubHelicopterHoursToRepair;
	// repairs so far (for dynamic cost increase)
	sGeneralInfo.ubHelicopterBasicRepairsSoFar = gubHelicopterBasicRepairsSoFar;
	sGeneralInfo.ubHelicopterSeriousRepairsSoFar = gubHelicopterSeriousRepairsSoFar;
	// hover time
	sGeneralInfo.ubHelicopterHoverTime = gubHelicopterHoverTime;
	// time to full refuel
	sGeneralInfo.ubHelicopterTimeToFullRefuel = gubHelicopterTimeToFullRefuel;

	sGeneralInfo.fSkyriderSaidCongratsOnTakingSAM = gfSkyriderSaidCongratsOnTakingSAM;
	sGeneralInfo.ubPlayerProgressSkyriderLastCommentedOn = gubPlayerProgressSkyriderLastCommentedOn;

	sGeneralInfo.fEnterMapDueToContract = fEnterMapDueToContract;
	sGeneralInfo.ubQuitType = ubQuitType;

	TacticalActor* contractRehireSoldier =
		GetContractRehireSoldier();
	if( contractRehireSoldier != NULL )
		sGeneralInfo.sContractRehireSoldierID =
			contractRehireSoldier->identity().id();
	else
		sGeneralInfo.sContractRehireSoldierID = NOBODY;

	memcpy( &sGeneralInfo.GameOptions, &gGameOptions, sizeof( GAME_OPTIONS ) );
#ifndef BMP_RANDOM//dnl ch55 111009
	#ifdef JA2BETAVERSION
	//Everytime we save get, and set a seed value, when reload, seed again
	sGeneralInfo.uiSeedNumber = GetJA2Clock();
	srand( sGeneralInfo.uiSeedNumber );
	#endif
#endif
	//Save the Ja2Clock()
	sGeneralInfo.uiBaseJA2Clock = guiBaseJA2Clock;

	// Save the current tactical panel mode
	sGeneralInfo.sCurInterfacePanel = gsCurInterfacePanel;

	// Save the selected merc
	if( GetSMCurrentMerc() )
		sGeneralInfo.ubSMCurrentMercID = GetSMCurrentMerc()->identity().id();
	else
		sGeneralInfo.ubSMCurrentMercID = NOBODY;

	//Save the fact that it is the first time in mapscreen
	sGeneralInfo.fFirstTimeInMapScreen = fFirstTimeInMapScreen;

	//save map screen disabling buttons
	sGeneralInfo.fDisableDueToBattleRoster = fDisableDueToBattleRoster;
	sGeneralInfo.fDisableMapInterfaceDueToBattle = fDisableMapInterfaceDueToBattle;

	// Save boxing info
	memcpy( &sGeneralInfo.sBoxerGridNo, &gsBoxerGridNo, NUM_BOXERS * sizeof( INT32 ) );
	memcpy( &sGeneralInfo.ubBoxerID, &gubBoxerID, NUM_BOXERS * sizeof( UINT16 ) );
	memcpy( &sGeneralInfo.fBoxerFought, &gfBoxerFought, NUM_BOXERS * sizeof( BOOLEAN ) );

	//Save the helicopter status
	sGeneralInfo.fHelicopterDestroyed = fHelicopterDestroyed;
	sGeneralInfo.fShowMapScreenHelpText = fShowMapScreenHelpText;

	sGeneralInfo.iSortStateForMapScreenList = giSortStateForMapScreenList;
	sGeneralInfo.fFoundTixa = fFoundTixa;

	sGeneralInfo.uiTimeOfLastSkyriderMonologue = guiTimeOfLastSkyriderMonologue;
	sGeneralInfo.fSkyRiderSetUp = fSkyRiderSetUp;

	memcpy( &sGeneralInfo.fRefuelingSiteAvailable, &fRefuelingSiteAvailable, MAX_NUMBER_OF_REFUEL_SITES * sizeof( BOOLEAN ) );


	//Meanwhile stuff
	memcpy( &sGeneralInfo.gCurrentMeanwhileDef, &gCurrentMeanwhileDef, sizeof( MEANWHILE_DEFINITION ) );
	//sGeneralInfo.gfMeanwhileScheduled = gfMeanwhileScheduled;
	sGeneralInfo.gfMeanwhileTryingToStart = gfMeanwhileTryingToStart;
	sGeneralInfo.gfInMeanwhile = gfInMeanwhile;


	// list of dead guys for squads...in id values->-1 means no one home 
	memcpy( &sGeneralInfo.sDeadMercs, &sDeadMercs, sizeof( INT16 ) * NUMBER_OF_SQUADS * NUMBER_OF_SOLDIERS_PER_SQUAD );

	// level of public noises
	memcpy( &sGeneralInfo.gbPublicNoiseLevel, &gbPublicNoiseLevel, sizeof( INT8 ) * MAXTEAMS );

	//The screen count for the initscreen
	sGeneralInfo.gubScreenCount = gubScreenCount;


	//used for the mean while screen
	sGeneralInfo.uiMeanWhileFlags = uiMeanWhileFlags;

	//Imp portrait number
	sGeneralInfo.iPortraitNumber = iPortraitNumber;

	// location of first enocunter with enemy
	sGeneralInfo.sWorldSectorLocationOfFirstBattle = sWorldSectorLocationOfFirstBattle;


	//State of email flags
	sGeneralInfo.fUnReadMailFlag = fUnReadMailFlag;
	sGeneralInfo.fNewMailFlag = fNewMailFlag;
	sGeneralInfo.fOldUnReadFlag = fOldUnreadFlag;
	sGeneralInfo.fOldNewMailFlag = fOldNewMailFlag;

	sGeneralInfo.fShowMilitia	= fShowMilitia;

	sGeneralInfo.fNewFilesInFileViewer = fNewFilesInFileViewer;

	sGeneralInfo.fLastBoxingMatchWonByPlayer = gfLastBoxingMatchWonByPlayer;

	memcpy( &sGeneralInfo.fSamSiteFound, &fSamSiteFound, MAX_NUMBER_OF_SAMS * sizeof( BOOLEAN ) );

	sGeneralInfo.ubNumTerrorists = gubNumTerrorists;
	sGeneralInfo.ubCambriaMedicalObjects = gubCambriaMedicalObjects;

	sGeneralInfo.fDisableTacticalPanelButtons = gfDisableTacticalPanelButtons;

	sGeneralInfo.sSelMapX						= sSelMapX;
	sGeneralInfo.sSelMapY						= sSelMapY;
	sGeneralInfo.iCurrentMapSectorZ	= iCurrentMapSectorZ;

	//Save the current status of the help screens flag that say wether or not the user has been there before
	sGeneralInfo.usHasPlayerSeenHelpScreenInCurrentScreen = gHelpScreen.usHasPlayerSeenHelpScreenInCurrentScreen;

	sGeneralInfo.ubBoxingMatchesWon = gubBoxingMatchesWon;
	sGeneralInfo.ubBoxersRests = gubBoxersRests;
	sGeneralInfo.fBoxersResting = gfBoxersResting;

	sGeneralInfo.ubDesertTemperature = gubDesertTemperature;
	sGeneralInfo.ubGlobalTemperature = gubGlobalTemperature;

	sGeneralInfo.sMercArriveSectorX	= gsMercArriveSectorX;
	sGeneralInfo.sMercArriveSectorY	= gsMercArriveSectorY;

	sGeneralInfo.fCreatureMeanwhileScenePlayed = gfCreatureMeanwhileScenePlayed;

	//save the global player num
	sGeneralInfo.ubPlayerNum = gbPlayerNum;

	//New stuff for the Prebattle interface / autoresolve
	sGeneralInfo.fPersistantPBI									= gfPersistantPBI;
	sGeneralInfo.ubEnemyEncounterCode					= GetEnemyEncounterCode();
	sGeneralInfo.ubExplicitEnemyEncounterCode			= GetExplicitEnemyEncounterCode();
	sGeneralInfo.fBlitBattleSectorLocator				= gfBlitBattleSectorLocator;
	sGeneralInfo.ubPBSectorX										= gubPBSectorX;
	sGeneralInfo.ubPBSectorY										= gubPBSectorY;
	sGeneralInfo.ubPBSectorZ										= gubPBSectorZ;
	sGeneralInfo.fCantRetreatInPBI							= gfCantRetreatInPBI;
	sGeneralInfo.fExplosionQueueActive					= gfExplosionQueueActive;

	sGeneralInfo.bSelectedInfoChar							= bSelectedInfoChar;

	sGeneralInfo.iHospitalTempBalance						= giHospitalTempBalance;
	sGeneralInfo.iHospitalRefund								= giHospitalRefund;
	sGeneralInfo.bHospitalPriceModifier					= gbHospitalPriceModifier;
	sGeneralInfo.fPlayerTeamSawJoey			 = gfPlayerTeamSawJoey;
	sGeneralInfo.fMikeShouldSayHi								= gfMikeShouldSayHi;

	// HEADROCK HAM 3.6: Save new global variable for facility costs
	sGeneralInfo.iTotalEarnedForFacilityOperationsToday = giTotalEarnedForFacilityOperationsToday;
	sGeneralInfo.iTotalOwedForFacilityOperationsToday = giTotalOwedForFacilityOperationsToday;

	// HEADROCK HAM 3.6: Save Skyrider Costs Modifier
	sGeneralInfo.sSkyriderCostModifier = gsSkyriderCostModifier;

	// HEADROCK HAM 3.6: Save new global variable for facility debt
	sGeneralInfo.fOutstandingFacilityDebt = gfOutstandingFacilityDebt;

	// HEADROCK HAM 3.6: Save new global variable for militia upkeep
	sGeneralInfo.uiTotalUpkeepForMilitia = guiTotalUpkeepForMilitia;

	// Runtime campaign state occupies a stable slot in every host.
	sGeneralInfo.fMorrisShouldSayHi					= gfMorrisShouldSayHi;
	sGeneralInfo.fFirstTimeInGameHeliCrash			= gfFirstTimeInGameHeliCrash;
		
	for (int i=0;i<500;++i)
	{
		sGeneralInfo.HiddenNames[i] = !zHiddenNames[i].Hidden; //legion2
	}
	
	sGeneralInfo.sMercArrivalGridNo	= gGameExternalOptions.iInitialMercArrivalLocation;
	
	sGeneralInfo.sINITIALHELIGRIDNO[ 0 ] = gGameUBOptions.InitialHeliGridNo[ 0 ];//14947;
	sGeneralInfo.sINITIALHELIGRIDNO[ 1 ] = gGameUBOptions.InitialHeliGridNo[ 1 ];//15584;//16067;
	sGeneralInfo.sINITIALHELIGRIDNO[ 2 ] = gGameUBOptions.InitialHeliGridNo[ 2 ];//15754;
	sGeneralInfo.sINITIALHELIGRIDNO[ 3 ] = gGameUBOptions.InitialHeliGridNo[ 3 ];//16232;
	sGeneralInfo.sINITIALHELIGRIDNO[ 4 ] = gGameUBOptions.InitialHeliGridNo[ 4 ];//16067;
	sGeneralInfo.sINITIALHELIGRIDNO[ 5 ] = gGameUBOptions.InitialHeliGridNo[ 5 ];//16230;
	sGeneralInfo.sINITIALHELIGRIDNO[ 6 ] = gGameUBOptions.InitialHeliGridNo[ 6 ];//15272;
	
	sGeneralInfo.sLOCATEGRIDNO				= gGameUBOptions.LOCATEGRIDNO;
	sGeneralInfo.sLOCATEGRIDNO2				= gGameUBOptions.LOCATEGRIDNO2;
	sGeneralInfo.sInGameHeliCrash			= gGameUBOptions.InGameHeliCrash;
	sGeneralInfo.sJerryGridNo				= gGameUBOptions.JerryGridNo;
	sGeneralInfo.sJerryQuotes				= gGameUBOptions.JerryQuotes;
	sGeneralInfo.sInJerry					= gGameUBOptions.InJerry;
	sGeneralInfo.sLaptopQuestEnabled		= gGameUBOptions.LaptopQuestEnabled;
	sGeneralInfo.sTEX_AND_JOHN				= gGameUBOptions.fTexAndJohn;
	sGeneralInfo.sRandom_Manuel_Text		= gGameUBOptions.fRandomManuelText;
	sGeneralInfo.sEVENT_ATTACK_INITIAL_SECTOR_IF_PLAYER_STILL_THERE_UB		= gGameUBOptions.EventAttackInitialSectorIfPlayerStillThere;
	sGeneralInfo.sHandleAddingEnemiesToTunnelMaps_UB						= gGameUBOptions.HandleAddingEnemiesToTunnelMaps;
	sGeneralInfo.sInGameHeli				= gGameUBOptions.InGameHeli;
	sGeneralInfo.spJA2UB = ReadCampaignScenarioOrigin().legacyByte();
	
	sGeneralInfo.sfDeadMerc					= gGameUBOptions.fDeadMerc;
	
	sGeneralInfo.subEndDefaultSectorX		= gGameUBOptions.ubEndDefaultSectorX;
	sGeneralInfo.subEndDefaultSectorY		= gGameUBOptions.ubEndDefaultSectorY;
	sGeneralInfo.subEndDefaultSectorZ		= gGameUBOptions.ubEndDefaultSectorZ;
	
	sGeneralInfo.sTestUB					= gGameUBOptions.TestUB;
	
	sGeneralInfo.sLaptopLinkInsurance		= gGameUBOptions.LaptopLinkInsurance;
	sGeneralInfo.sLaptopLinkFuneral			= gGameUBOptions.LaptopLinkFuneral;
	sGeneralInfo.sLaptopLinkBobby			= gGameUBOptions.LaptopLinkBobby;

	//Setup the
	//Save the current music mode
	FileWrite( hFile, &sGeneralInfo, sizeof( GENERAL_SAVE_INFO ), &uiNumBytesWritten );
	if( uiNumBytesWritten != sizeof( GENERAL_SAVE_INFO ) )
	{
		FileClose( hFile );
		return( FALSE );
	}

	return( TRUE );
}

//rain
extern UINT32 guiRainLoop;
//end rain

static void EnsureValidLoadScreen( UINT32* puiScreen )
{
	if (!puiScreen)
		return;
	
	switch(*puiScreen)
	{
	case GAME_SCREEN:
	case MAP_SCREEN:
	case LAPTOP_SCREEN:
		// These are valid screens
		break;

	default:
		// By default go to the strategic map if not a valid screen otherwise
		*puiScreen = MAP_SCREEN;
		break;
	}
}

BOOLEAN LoadGeneralInfo( HWFILE hFile )
{
	//UINT32	uiNumBytesRead;
	INT32	numBytesRead = 0;
	UINT8	filler = 0;

	// Message-box callbacks are not serialized. Drop their process-local actor
	// identities before restoring the one contract actor that is saved below.
	ResetMercContractActorContexts();
	ResetFacilityStaffingPromptContext();
	ResetMilitiaTrainingPromptContext();
	ResetPreBattleGroup();
	ResetStrategicMovementGroupContexts();
	ResetAdjacentStrategicGroupContext();
	ResetTacticalTraversalContext();
	ResetTacticalPlacementActorContexts();
	ResetTacticalInventoryUiActorContexts();

	GENERAL_SAVE_INFO sGeneralInfo;
	memset( &sGeneralInfo, 0, sizeof( GENERAL_SAVE_INFO ) );

	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.uiCurrentScreen, sizeof(sGeneralInfo.uiCurrentScreen), sizeof(UINT32), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.uiCurrentUniqueSoldierId, sizeof(sGeneralInfo.uiCurrentUniqueSoldierId), sizeof(UINT32), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubMusicMode, sizeof(sGeneralInfo.ubMusicMode), sizeof(UINT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fHavePurchasedItemsFromTony, sizeof(sGeneralInfo.fHavePurchasedItemsFromTony), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.usSelectedSoldier, sizeof(sGeneralInfo.usSelectedSoldier), sizeof(UINT16), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sRenderCenterX, sizeof(sGeneralInfo.sRenderCenterX), sizeof(INT16), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sRenderCenterY, sizeof(sGeneralInfo.sRenderCenterY), sizeof(INT16), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fAtLeastOneMercWasHired, sizeof(sGeneralInfo.fAtLeastOneMercWasHired), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fShowItemsFlag, sizeof(sGeneralInfo.fShowItemsFlag), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fShowTownFlag, sizeof(sGeneralInfo.fShowTownFlag), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fShowTeamFlag, sizeof(sGeneralInfo.fShowTeamFlag), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fShowMineFlag, sizeof(sGeneralInfo.fShowMineFlag), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField( hFile, &sGeneralInfo.usMapDisplayColourMode, sizeof(sGeneralInfo.usMapDisplayColourMode), sizeof(UINT8), numBytesRead );
	if ( guiCurrentSaveGameVersion >= NEW_GENERAL_SAVE_INFO_DATA )
		numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.filler1, sizeof(sGeneralInfo.filler1), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fHelicopterAvailable, sizeof(sGeneralInfo.fHelicopterAvailable), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.iHelicopterVehicleId, sizeof(sGeneralInfo.iHelicopterVehicleId), sizeof(INT32), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.iTotalHeliDistanceSinceRefuel, sizeof(sGeneralInfo.iTotalHeliDistanceSinceRefuel), sizeof(INT32), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.iTotalAccumulatedCostByPlayer, sizeof(sGeneralInfo.iTotalAccumulatedCostByPlayer), sizeof(INT32), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fSkyRiderAvailable, sizeof(sGeneralInfo.fSkyRiderAvailable), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.UNUSEDfSkyriderMonologue, sizeof(sGeneralInfo.UNUSEDfSkyriderMonologue), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.UNUSED, sizeof(sGeneralInfo.UNUSED), sizeof(INT16), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fHelicopterIsAirBorne, sizeof(sGeneralInfo.fHelicopterIsAirBorne), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fHeliReturnStraightToBase, sizeof(sGeneralInfo.fHeliReturnStraightToBase), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fHoveringHelicopter, sizeof(sGeneralInfo.fHoveringHelicopter), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.uiStartHoverTime, sizeof(sGeneralInfo.uiStartHoverTime), sizeof(UINT32), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.uiHelicopterSkyriderTalkState, sizeof(sGeneralInfo.uiHelicopterSkyriderTalkState), sizeof(UINT32), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fShowEstoniRefuelHighLight, sizeof(sGeneralInfo.fShowEstoniRefuelHighLight), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fShowOtherSAMHighLight, sizeof(sGeneralInfo.fShowOtherSAMHighLight), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fShowDrassenSAMHighLight, sizeof(sGeneralInfo.fShowDrassenSAMHighLight), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.uiEnvWeather, sizeof(sGeneralInfo.uiEnvWeather), sizeof(UINT32), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubDefaultButton, sizeof(sGeneralInfo.ubDefaultButton), sizeof(UINT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fSkyriderEmptyHelpGiven, sizeof(sGeneralInfo.fSkyriderEmptyHelpGiven), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fEnterMapDueToContract, sizeof(sGeneralInfo.fEnterMapDueToContract), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubHelicopterHitsTaken, sizeof(sGeneralInfo.ubHelicopterHitsTaken), sizeof(UINT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubQuitType, sizeof(sGeneralInfo.ubQuitType), sizeof(UINT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fSkyriderSaidCongratsOnTakingSAM, sizeof(sGeneralInfo.fSkyriderSaidCongratsOnTakingSAM), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sContractRehireSoldierID, sizeof(sGeneralInfo.sContractRehireSoldierID), sizeof(UINT16), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.GameOptions, sizeof(sGeneralInfo.GameOptions), sizeof(UINT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.uiSeedNumber, sizeof(sGeneralInfo.uiSeedNumber), sizeof(UINT32), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.uiBaseJA2Clock, sizeof(sGeneralInfo.uiBaseJA2Clock), sizeof(UINT32), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sCurInterfacePanel, sizeof(sGeneralInfo.sCurInterfacePanel), sizeof(INT16), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubSMCurrentMercID, sizeof(sGeneralInfo.ubSMCurrentMercID), sizeof(UINT16), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fFirstTimeInMapScreen, sizeof(sGeneralInfo.fFirstTimeInMapScreen), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fDisableDueToBattleRoster, sizeof(sGeneralInfo.fDisableDueToBattleRoster), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fDisableMapInterfaceDueToBattle, sizeof(sGeneralInfo.fDisableMapInterfaceDueToBattle), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sBoxerGridNo, sizeof(sGeneralInfo.sBoxerGridNo), sizeof(INT32), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubBoxerID, sizeof(sGeneralInfo.ubBoxerID), sizeof(UINT16), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fBoxerFought, sizeof(sGeneralInfo.fBoxerFought), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fHelicopterDestroyed, sizeof(sGeneralInfo.fHelicopterDestroyed), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fShowMapScreenHelpText, sizeof(sGeneralInfo.fShowMapScreenHelpText), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.iSortStateForMapScreenList, sizeof(sGeneralInfo.iSortStateForMapScreenList), sizeof(INT32), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fFoundTixa, sizeof(sGeneralInfo.fFoundTixa), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.uiTimeOfLastSkyriderMonologue, sizeof(sGeneralInfo.uiTimeOfLastSkyriderMonologue), sizeof(UINT32), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fShowCambriaHospitalHighLight, sizeof(sGeneralInfo.fShowCambriaHospitalHighLight), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fSkyRiderSetUp, sizeof(sGeneralInfo.fSkyRiderSetUp), sizeof(BOOLEAN), numBytesRead);

	if ( guiCurrentSaveGameVersion >= INCREASED_REFUEL_SITES )
	{
		numBytesRead = ReadFieldByField( hFile, &sGeneralInfo.fRefuelingSiteAvailable, sizeof(sGeneralInfo.fRefuelingSiteAvailable), sizeof(BOOLEAN), numBytesRead );
	}
	else
	{
		// Flugente: MAX_NUMBER_OF_REFUEL_SITES was 2, so we have to fill up the array
		for ( UINT16 i = 0; i < MAX_NUMBER_OF_REFUEL_SITES; ++i )
			sGeneralInfo.fRefuelingSiteAvailable[i] = FALSE;

		numBytesRead = ReadFieldByField( hFile, &sGeneralInfo.fRefuelingSiteAvailable, 2 * sizeof(BOOLEAN), sizeof(BOOLEAN), numBytesRead );

		INT32 buffer = 0;
		for ( int i = 0; i < sizeof(BOOLEAN)* (MAX_NUMBER_OF_REFUEL_SITES - 2); ++i )
			buffer++;
		while ( (buffer % 4) > 0 )
			buffer++;

		numBytesRead += buffer;
	}

	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.gCurrentMeanwhileDef, sizeof(sGeneralInfo.gCurrentMeanwhileDef), sizeof(UINT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubPlayerProgressSkyriderLastCommentedOn, sizeof(sGeneralInfo.ubPlayerProgressSkyriderLastCommentedOn), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.gfMeanwhileTryingToStart, sizeof(sGeneralInfo.gfMeanwhileTryingToStart), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.gfInMeanwhile, sizeof(sGeneralInfo.gfInMeanwhile), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sDeadMercs, sizeof(sGeneralInfo.sDeadMercs), sizeof(INT16), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.gbPublicNoiseLevel, sizeof(sGeneralInfo.gbPublicNoiseLevel), sizeof(INT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.gubScreenCount, sizeof(sGeneralInfo.gubScreenCount), sizeof(UINT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.usOldMeanWhileFlags, sizeof(sGeneralInfo.usOldMeanWhileFlags), sizeof(UINT16), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.iPortraitNumber, sizeof(sGeneralInfo.iPortraitNumber), sizeof(INT32), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sWorldSectorLocationOfFirstBattle, sizeof(sGeneralInfo.sWorldSectorLocationOfFirstBattle), sizeof(INT16), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fUnReadMailFlag, sizeof(sGeneralInfo.fUnReadMailFlag), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fNewMailFlag, sizeof(sGeneralInfo.fNewMailFlag), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fOldUnReadFlag, sizeof(sGeneralInfo.fOldUnReadFlag), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fOldNewMailFlag, sizeof(sGeneralInfo.fOldNewMailFlag), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fShowMilitia, sizeof(sGeneralInfo.fShowMilitia), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fNewFilesInFileViewer, sizeof(sGeneralInfo.fNewFilesInFileViewer), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fLastBoxingMatchWonByPlayer, sizeof(sGeneralInfo.fLastBoxingMatchWonByPlayer), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.uiUNUSED, sizeof(sGeneralInfo.uiUNUSED), sizeof(UINT32), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fSamSiteFound, sizeof(sGeneralInfo.fSamSiteFound), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubNumTerrorists, sizeof(sGeneralInfo.ubNumTerrorists), sizeof(UINT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubCambriaMedicalObjects, sizeof(sGeneralInfo.ubCambriaMedicalObjects), sizeof(UINT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fDisableTacticalPanelButtons, sizeof(sGeneralInfo.fDisableTacticalPanelButtons), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sSelMapX, sizeof(sGeneralInfo.sSelMapX), sizeof(INT16), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sSelMapY, sizeof(sGeneralInfo.sSelMapY), sizeof(INT16), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.iCurrentMapSectorZ, sizeof(sGeneralInfo.iCurrentMapSectorZ), sizeof(INT32), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.usHasPlayerSeenHelpScreenInCurrentScreen, sizeof(sGeneralInfo.usHasPlayerSeenHelpScreenInCurrentScreen), sizeof(UINT16), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fHideHelpInAllScreens, sizeof(sGeneralInfo.fHideHelpInAllScreens), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubBoxingMatchesWon, sizeof(sGeneralInfo.ubBoxingMatchesWon), sizeof(UINT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubBoxersRests, sizeof(sGeneralInfo.ubBoxersRests), sizeof(UINT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fBoxersResting, sizeof(sGeneralInfo.fBoxersResting), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubDesertTemperature, sizeof(sGeneralInfo.ubDesertTemperature), sizeof(UINT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubGlobalTemperature, sizeof(sGeneralInfo.ubGlobalTemperature), sizeof(UINT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sMercArriveSectorX, sizeof(sGeneralInfo.sMercArriveSectorX), sizeof(INT16), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sMercArriveSectorY, sizeof(sGeneralInfo.sMercArriveSectorY), sizeof(INT16), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fCreatureMeanwhileScenePlayed, sizeof(sGeneralInfo.fCreatureMeanwhileScenePlayed), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubPlayerNum, sizeof(sGeneralInfo.ubPlayerNum), sizeof(UINT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fPersistantPBI, sizeof(sGeneralInfo.fPersistantPBI), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubEnemyEncounterCode, sizeof(sGeneralInfo.ubEnemyEncounterCode), sizeof(UINT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubExplicitEnemyEncounterCode, sizeof(sGeneralInfo.ubExplicitEnemyEncounterCode), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fBlitBattleSectorLocator, sizeof(sGeneralInfo.fBlitBattleSectorLocator), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubPBSectorX, sizeof(sGeneralInfo.ubPBSectorX), sizeof(UINT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubPBSectorY, sizeof(sGeneralInfo.ubPBSectorY), sizeof(UINT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubPBSectorZ, sizeof(sGeneralInfo.ubPBSectorZ), sizeof(UINT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fCantRetreatInPBI, sizeof(sGeneralInfo.fCantRetreatInPBI), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fExplosionQueueActive, sizeof(sGeneralInfo.fExplosionQueueActive), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubUnused, sizeof(sGeneralInfo.ubUnused), sizeof(UINT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.uiMeanWhileFlags, sizeof(sGeneralInfo.uiMeanWhileFlags), sizeof(UINT32), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.bSelectedInfoChar, sizeof(sGeneralInfo.bSelectedInfoChar), sizeof(INT16), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.bHospitalPriceModifier, sizeof(sGeneralInfo.bHospitalPriceModifier), sizeof(INT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.bUnused2, sizeof(sGeneralInfo.bUnused2), sizeof(INT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.iHospitalTempBalance, sizeof(sGeneralInfo.iHospitalTempBalance), sizeof(INT32), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.iHospitalRefund, sizeof(sGeneralInfo.iHospitalRefund), sizeof(INT32), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fPlayerTeamSawJoey, sizeof(sGeneralInfo.fPlayerTeamSawJoey), sizeof(INT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fMikeShouldSayHi, sizeof(sGeneralInfo.fMikeShouldSayHi), sizeof(INT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.iTotalOwedForFacilityOperationsToday, sizeof(sGeneralInfo.iTotalOwedForFacilityOperationsToday), sizeof(INT32), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sSkyriderCostModifier, sizeof(sGeneralInfo.sSkyriderCostModifier), sizeof(INT16), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fOutstandingFacilityDebt, sizeof(sGeneralInfo.fOutstandingFacilityDebt), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.uiTotalUpkeepForMilitia, sizeof(sGeneralInfo.uiTotalUpkeepForMilitia), sizeof(UINT32), numBytesRead);
	
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sMercArrivalGridNo, sizeof(sGeneralInfo.sMercArrivalGridNo), sizeof(UINT32), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fMorrisShouldSayHi, sizeof(sGeneralInfo.fMorrisShouldSayHi), sizeof(INT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.fFirstTimeInGameHeliCrash, sizeof(sGeneralInfo.fFirstTimeInGameHeliCrash), sizeof(BOOLEAN), numBytesRead);

	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sINITIALHELIGRIDNO, sizeof(sGeneralInfo.sINITIALHELIGRIDNO), sizeof(UINT32), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sLOCATEGRIDNO, sizeof(sGeneralInfo.sLOCATEGRIDNO), sizeof(UINT32), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sLOCATEGRIDNO2, sizeof(sGeneralInfo.sLOCATEGRIDNO2), sizeof(UINT32), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sJerryGridNo, sizeof(sGeneralInfo.sJerryGridNo), sizeof(UINT32), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sJerryQuotes, sizeof(sGeneralInfo.sJerryQuotes), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sInJerry, sizeof(sGeneralInfo.sInJerry), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sInGameHeliCrash, sizeof(sGeneralInfo.sInGameHeliCrash), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sLaptopQuestEnabled, sizeof(sGeneralInfo.sLaptopQuestEnabled), sizeof(BOOLEAN), numBytesRead);

	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sTEX_AND_JOHN, sizeof(sGeneralInfo.sTEX_AND_JOHN), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sRandom_Manuel_Text, sizeof(sGeneralInfo.sRandom_Manuel_Text), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sEVENT_ATTACK_INITIAL_SECTOR_IF_PLAYER_STILL_THERE_UB, sizeof(sGeneralInfo.sEVENT_ATTACK_INITIAL_SECTOR_IF_PLAYER_STILL_THERE_UB), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sHandleAddingEnemiesToTunnelMaps_UB, sizeof(sGeneralInfo.sHandleAddingEnemiesToTunnelMaps_UB), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sInGameHeli, sizeof(sGeneralInfo.sInGameHeli), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.spJA2UB, sizeof(sGeneralInfo.spJA2UB), sizeof(BOOLEAN), numBytesRead);
	
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sfDeadMerc, sizeof(sGeneralInfo.sfDeadMerc), sizeof(BOOLEAN), numBytesRead);
	
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.subEndDefaultSectorX, sizeof(sGeneralInfo.subEndDefaultSectorX), sizeof(UINT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.subEndDefaultSectorY, sizeof(sGeneralInfo.subEndDefaultSectorY), sizeof(UINT8), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.subEndDefaultSectorZ, sizeof(sGeneralInfo.subEndDefaultSectorZ), sizeof(UINT8), numBytesRead);

	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sTestUB, sizeof(sGeneralInfo.sTestUB), sizeof(BOOLEAN), numBytesRead);

	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sLaptopLinkInsurance, sizeof(sGeneralInfo.sLaptopLinkInsurance), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sLaptopLinkFuneral, sizeof(sGeneralInfo.sLaptopLinkFuneral), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.sLaptopLinkBobby, sizeof(sGeneralInfo.sLaptopLinkBobby), sizeof(BOOLEAN), numBytesRead);
	

	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubFiller2, sizeof(sGeneralInfo.ubFiller2), sizeof(BOOLEAN), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubFiller3, sizeof(sGeneralInfo.ubFiller3), sizeof(UINT32), numBytesRead);
	numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubFiller4, sizeof(sGeneralInfo.ubFiller4), sizeof(INT8), numBytesRead);
	if ( guiCurrentSaveGameVersion >= NEW_GENERAL_SAVE_INFO_DATA )
	{
		numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubFiller1, sizeof( sGeneralInfo.ubFiller1 ), sizeof( UINT8 ), numBytesRead );
		numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.HiddenNames, sizeof(sGeneralInfo.HiddenNames), sizeof(BOOLEAN), numBytesRead);
		numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubHelicopterHoursToRepair, sizeof(sGeneralInfo.ubHelicopterHoursToRepair), sizeof(UINT8), numBytesRead);
		numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubHelicopterBasicRepairsSoFar, sizeof(sGeneralInfo.ubHelicopterBasicRepairsSoFar), sizeof(UINT8), numBytesRead);
		numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubHelicopterSeriousRepairsSoFar, sizeof(sGeneralInfo.ubHelicopterSeriousRepairsSoFar), sizeof(UINT8), numBytesRead);
		numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubHelicopterHoverTime, sizeof(sGeneralInfo.ubHelicopterHoverTime), sizeof(UINT8), numBytesRead);
		numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubHelicopterTimeToFullRefuel, sizeof(sGeneralInfo.ubHelicopterTimeToFullRefuel), sizeof(UINT8), numBytesRead);
		numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.iTotalEarnedForFacilityOperationsToday, sizeof(sGeneralInfo.iTotalEarnedForFacilityOperationsToday), sizeof(INT32), numBytesRead);
		numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubFiller, sizeof(sGeneralInfo.ubFiller), sizeof(UINT8), numBytesRead);
	} else {
		numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.HiddenNames, sizeof(sGeneralInfo.HiddenNames), sizeof(BOOLEAN), numBytesRead);
		numBytesRead = ReadFieldByField(hFile, &sGeneralInfo.ubFiller, sizeof(sGeneralInfo.ubFiller), sizeof(UINT8), numBytesRead);
		for(UINT32 count = 0; count < 256; ++count)
			numBytesRead = ReadFieldByField(hFile, &filler, sizeof(filler), sizeof(UINT8), numBytesRead);
	}
	//CHRISL: GENERAL_SAVE_INFO is only 1586 but we have to read in DWORD lengths so we need to read additional filler bits from the save game file
	for(UINT32 count = numBytesRead; count < sizeof( GENERAL_SAVE_INFO ); count++)
		numBytesRead = ReadFieldByField(hFile, &filler, sizeof(filler), sizeof(UINT8), numBytesRead);
	//Load the current music mode
	//FileRead( hFile, &sGeneralInfo, sizeof( GENERAL_SAVE_INFO ), &uiNumBytesRead );
	//if( uiNumBytesRead != sizeof( GENERAL_SAVE_INFO ) )
	if( numBytesRead != sizeof( GENERAL_SAVE_INFO ) )
	{
		FileClose( hFile );
		return( FALSE );
	}

	// Sometimes autosaves have invalid screens references esp. when generated on assert
	EnsureValidLoadScreen(&sGeneralInfo.uiCurrentScreen);

	gMusicModeToPlay = sGeneralInfo.ubMusicMode;

	RestoreJa2TacticalEntityIncarnationSequence(
		sGeneralInfo.uiCurrentUniqueSoldierId);

	guiScreenToGotoAfterLoadingSavedGame = sGeneralInfo.uiCurrentScreen;

//	gusSelectedSoldier = NOBODY;
	gusSelectedSoldier = sGeneralInfo.usSelectedSoldier;

	gsRenderCenterX = sGeneralInfo.sRenderCenterX;
	gsRenderCenterY = sGeneralInfo.sRenderCenterY;

	gfAtLeastOneMercWasHired = sGeneralInfo.fAtLeastOneMercWasHired;



	gfHavePurchasedItemsFromTony = sGeneralInfo.fHavePurchasedItemsFromTony;

	fShowItemsFlag		= sGeneralInfo.fShowItemsFlag;
	fShowTownFlag			= sGeneralInfo.fShowTownFlag;
	fShowMineFlag			= sGeneralInfo.fShowMineFlag;
	gusMapDisplayColourMode = sGeneralInfo.usMapDisplayColourMode;
	fShowTeamFlag			= sGeneralInfo.fShowTeamFlag;

	fHelicopterAvailable = sGeneralInfo.fHelicopterAvailable;

	// helicopter vehicle id
	iHelicopterVehicleId = sGeneralInfo.iHelicopterVehicleId;

	// total distance travelled
	iTotalHeliDistanceSinceRefuel = sGeneralInfo.iTotalHeliDistanceSinceRefuel;

	// total owed to player
	iTotalAccumulatedCostByPlayer = sGeneralInfo.iTotalAccumulatedCostByPlayer;

	// whether or not skyrider is alive and well? and on our side yet?
	fSkyRiderAvailable = sGeneralInfo.fSkyRiderAvailable;

	// is the heli in the air?
	fHelicopterIsAirBorne = sGeneralInfo.fHelicopterIsAirBorne;

	// is the pilot returning straight to base?
	fHeliReturnStraightToBase = sGeneralInfo.fHeliReturnStraightToBase;

	// heli hovering
	fHoveringHelicopter = sGeneralInfo.fHoveringHelicopter;

	// time started hovering
	uiStartHoverTime = sGeneralInfo.uiStartHoverTime;

	// what state is skyrider's dialogue in in?
	guiHelicopterSkyriderTalkState = sGeneralInfo.uiHelicopterSkyriderTalkState;

	// the flags for skyrider events
	fShowEstoniRefuelHighLight = sGeneralInfo.fShowEstoniRefuelHighLight;
	fShowOtherSAMHighLight = sGeneralInfo.fShowOtherSAMHighLight;
	fShowDrassenSAMHighLight = sGeneralInfo.fShowDrassenSAMHighLight;
	fShowCambriaHospitalHighLight = sGeneralInfo.fShowCambriaHospitalHighLight;
	
	//rain
	if ( guiRainLoop != NO_SAMPLE )
	{
		SoundStop( guiRainLoop );
		guiRainLoop = NO_SAMPLE;
	}
	//end rain

	gubDefaultButton = sGeneralInfo.ubDefaultButton;

	gfSkyriderEmptyHelpGiven = sGeneralInfo.fSkyriderEmptyHelpGiven;
	gubHelicopterHitsTaken = sGeneralInfo.ubHelicopterHitsTaken;

	// anv: amount of hours to repair completion
	gubHelicopterHoursToRepair = sGeneralInfo.ubHelicopterHoursToRepair;
	// repairs so far (for dynamic cost increase)
	gubHelicopterBasicRepairsSoFar = sGeneralInfo.ubHelicopterBasicRepairsSoFar;
	gubHelicopterSeriousRepairsSoFar = sGeneralInfo.ubHelicopterSeriousRepairsSoFar;
	// hover time
	gubHelicopterHoverTime = sGeneralInfo.ubHelicopterHoverTime;
	// time to full refuel
	gubHelicopterTimeToFullRefuel = sGeneralInfo.ubHelicopterTimeToFullRefuel;

	gfSkyriderSaidCongratsOnTakingSAM = sGeneralInfo.fSkyriderSaidCongratsOnTakingSAM;
	gubPlayerProgressSkyriderLastCommentedOn = sGeneralInfo.ubPlayerProgressSkyriderLastCommentedOn;

	fEnterMapDueToContract = sGeneralInfo.fEnterMapDueToContract;
	ubQuitType = sGeneralInfo.ubQuitType;

	//if the soldier id is valid
	if( sGeneralInfo.sContractRehireSoldierID == NOBODY )
		ClearContractRehireSoldier();
	else
	{
		const TacticalEntityId contractActor =
			GetJa2TacticalEntityId(
				static_cast<std::uint16_t>(
					sGeneralInfo.sContractRehireSoldierID.i));
		if (!SetContractRehireSoldier(contractActor))
			ClearContractRehireSoldier();
	}

	memcpy( &gGameOptions, &sGeneralInfo.GameOptions, sizeof( GAME_OPTIONS ) );
#ifndef BMP_RANDOM//dnl ch55 111009
	#ifdef JA2BETAVERSION
	//Reset the random 'seed' number
	srand( sGeneralInfo.uiSeedNumber );
	#endif
#endif
	//Restore the JA2 Clock
	guiBaseJA2Clock = sGeneralInfo.uiBaseJA2Clock;

	// whenever guiBaseJA2Clock changes, we must reset all the timer variables that use it as a reference
	ResetJA2ClockGlobalTimers();


	// Restore the selected merc
	if( sGeneralInfo.ubSMCurrentMercID == NOBODY)
		ClearSMCurrentMerc();
	else
	{
		const TacticalEntityId selectedMerc =
			GetJa2TacticalEntityId(
				static_cast<std::uint16_t>(
					sGeneralInfo.ubSMCurrentMercID.i));
		if (!SetSMCurrentMerc(selectedMerc))
			ClearSMCurrentMerc();
	}

	//Set the interface panel to the team panel
	ShutdownCurrentPanel( );

	//Restore the current tactical panel mode
	gsCurInterfacePanel = sGeneralInfo.sCurInterfacePanel;

	/*
	//moved to last stage in the LoadSaveGame() function
	//if we are in tactical
	if( guiScreenToGotoAfterLoadingSavedGame == GAME_SCREEN )
	{
		//Initialize the current panel
		InitializeCurrentPanel( );

		SelectSoldier( gusSelectedSoldier, FALSE, TRUE );
	}
	*/

	//Restore the fact that it is the first time in mapscreen
	fFirstTimeInMapScreen = sGeneralInfo.fFirstTimeInMapScreen;

	//Load map screen disabling buttons
	fDisableDueToBattleRoster = sGeneralInfo.fDisableDueToBattleRoster;
	fDisableMapInterfaceDueToBattle = sGeneralInfo.fDisableMapInterfaceDueToBattle;

	memcpy( &gsBoxerGridNo, &sGeneralInfo.sBoxerGridNo, NUM_BOXERS * sizeof( INT32 ) );
	memcpy( &gubBoxerID, &sGeneralInfo.ubBoxerID, NUM_BOXERS * sizeof( UINT16 ) );
	memcpy( &gfBoxerFought, &sGeneralInfo.fBoxerFought, NUM_BOXERS * sizeof( BOOLEAN ) );

	//Load the helicopter status
	fHelicopterDestroyed = sGeneralInfo.fHelicopterDestroyed;
	fShowMapScreenHelpText = sGeneralInfo.fShowMapScreenHelpText;


	giSortStateForMapScreenList = sGeneralInfo.iSortStateForMapScreenList;
	fFoundTixa = sGeneralInfo.fFoundTixa;

	guiTimeOfLastSkyriderMonologue = sGeneralInfo.uiTimeOfLastSkyriderMonologue;
	fSkyRiderSetUp = sGeneralInfo.fSkyRiderSetUp;

	memcpy( &fRefuelingSiteAvailable, &sGeneralInfo.fRefuelingSiteAvailable, MAX_NUMBER_OF_REFUEL_SITES * sizeof( BOOLEAN ) );

	//Meanwhile stuff
	memcpy( &gCurrentMeanwhileDef, &sGeneralInfo.gCurrentMeanwhileDef, sizeof( MEANWHILE_DEFINITION ) );
//	gfMeanwhileScheduled = sGeneralInfo.gfMeanwhileScheduled;
	gfMeanwhileTryingToStart = sGeneralInfo.gfMeanwhileTryingToStart;
	gfInMeanwhile = sGeneralInfo.gfInMeanwhile;

	// list of dead guys for squads...in id values->-1 means no one home 
	memcpy( &sDeadMercs, &sGeneralInfo.sDeadMercs, sizeof( INT16 ) * NUMBER_OF_SQUADS * NUMBER_OF_SOLDIERS_PER_SQUAD );

	// level of public noises
	memcpy( &gbPublicNoiseLevel, &sGeneralInfo.gbPublicNoiseLevel, sizeof( INT8 ) * MAXTEAMS );

	//the screen count for the init screen
	gubScreenCount = sGeneralInfo.gubScreenCount;

	//used for the mean while screen
	if ( guiCurrentSaveGameVersion < 71 )
	{
		uiMeanWhileFlags = sGeneralInfo.usOldMeanWhileFlags;
	}
	else
	{
		uiMeanWhileFlags = sGeneralInfo.uiMeanWhileFlags;
	}

	//Imp portrait number
	iPortraitNumber = sGeneralInfo.iPortraitNumber;

	// location of first enocunter with enemy
	sWorldSectorLocationOfFirstBattle = sGeneralInfo.sWorldSectorLocationOfFirstBattle;

	fShowMilitia	= sGeneralInfo.fShowMilitia;

	fNewFilesInFileViewer = sGeneralInfo.fNewFilesInFileViewer;

	gfLastBoxingMatchWonByPlayer = sGeneralInfo.fLastBoxingMatchWonByPlayer;

	memcpy( &fSamSiteFound, &sGeneralInfo.fSamSiteFound, MAX_NUMBER_OF_SAMS * sizeof( BOOLEAN ) );

	gubNumTerrorists = sGeneralInfo.ubNumTerrorists;
	gubCambriaMedicalObjects = sGeneralInfo.ubCambriaMedicalObjects;

	gfDisableTacticalPanelButtons = sGeneralInfo.fDisableTacticalPanelButtons;

	sSelMapX						= sGeneralInfo.sSelMapX;
	sSelMapY						= sGeneralInfo.sSelMapY;
	iCurrentMapSectorZ	= sGeneralInfo.iCurrentMapSectorZ;

	//State of email flags
	fUnReadMailFlag = sGeneralInfo.fUnReadMailFlag;
	fNewMailFlag = sGeneralInfo.fNewMailFlag;
	fOldUnreadFlag = sGeneralInfo.fOldUnReadFlag;
	fOldNewMailFlag = sGeneralInfo.fOldNewMailFlag;

	//Save the current status of the help screens flag that say wether or not the user has been there before
	gHelpScreen.usHasPlayerSeenHelpScreenInCurrentScreen = sGeneralInfo.usHasPlayerSeenHelpScreenInCurrentScreen;

	gubBoxingMatchesWon = sGeneralInfo.ubBoxingMatchesWon;
	gubBoxersRests = sGeneralInfo.ubBoxersRests;
	gfBoxersResting = sGeneralInfo.fBoxersResting;

	gubDesertTemperature = sGeneralInfo.ubDesertTemperature;
	gubGlobalTemperature = sGeneralInfo.ubGlobalTemperature;

	gsMercArriveSectorX = sGeneralInfo.sMercArriveSectorX;
	gsMercArriveSectorY = sGeneralInfo.sMercArriveSectorY;
	
	gGameExternalOptions.ubDefaultArrivalSectorX = (UINT8)gsMercArriveSectorX;
	gGameExternalOptions.ubDefaultArrivalSectorY = (UINT8)gsMercArriveSectorY;
	
	if ( IsUnfinishedBusinessCampaign() )
	{
		JA2_5_START_SECTOR_X = gGameExternalOptions.ubDefaultArrivalSectorX;
		JA2_5_START_SECTOR_Y = gGameExternalOptions.ubDefaultArrivalSectorY;
	}

	gfCreatureMeanwhileScenePlayed = sGeneralInfo.fCreatureMeanwhileScenePlayed;

	//load the global player num
	gbPlayerNum = sGeneralInfo.ubPlayerNum;

	//New stuff for the Prebattle interface / autoresolve
	gfPersistantPBI									= sGeneralInfo.fPersistantPBI;
	SetEnemyEncounterCode( sGeneralInfo.ubEnemyEncounterCode );
	SetExplicitEnemyEncounterCode( sGeneralInfo.ubExplicitEnemyEncounterCode );
	gfBlitBattleSectorLocator				= sGeneralInfo.fBlitBattleSectorLocator;
	gubPBSectorX										= sGeneralInfo.ubPBSectorX;
	gubPBSectorY										= sGeneralInfo.ubPBSectorY;
	gubPBSectorZ										= sGeneralInfo.ubPBSectorZ;
	gfCantRetreatInPBI							= sGeneralInfo.fCantRetreatInPBI;
	gfExplosionQueueActive					= sGeneralInfo.fExplosionQueueActive;

	bSelectedInfoChar	= sGeneralInfo.bSelectedInfoChar;

	giHospitalTempBalance		= sGeneralInfo.iHospitalTempBalance;
	giHospitalRefund				= sGeneralInfo.iHospitalRefund;
	gbHospitalPriceModifier = sGeneralInfo.bHospitalPriceModifier;
	gfPlayerTeamSawJoey	 = sGeneralInfo.fPlayerTeamSawJoey;
	gfMikeShouldSayHi				= sGeneralInfo.fMikeShouldSayHi;

	// HEADROCK HAM 3.6: Load new global variable for facility costs
	giTotalEarnedForFacilityOperationsToday = sGeneralInfo.iTotalEarnedForFacilityOperationsToday;
	giTotalOwedForFacilityOperationsToday = sGeneralInfo.iTotalOwedForFacilityOperationsToday;

	// HEADROCK HAM 3.6: Load Skyrider Costs Modifier
	gsSkyriderCostModifier = sGeneralInfo.sSkyriderCostModifier;

	// HEADROCK HAM 3.6: Load new global variable for facility debt
	gfOutstandingFacilityDebt = sGeneralInfo.fOutstandingFacilityDebt;

	// HEADROCK HAM 3.6: Load new global variable for militia upkeep
	guiTotalUpkeepForMilitia = sGeneralInfo.uiTotalUpkeepForMilitia;

	if ( IsUnfinishedBusinessCampaign() )
	{
		gfMorrisShouldSayHi = sGeneralInfo.fMorrisShouldSayHi;
		gfFirstTimeInGameHeliCrash = sGeneralInfo.fFirstTimeInGameHeliCrash;
	}
	
	for (int i=0;i<500;++i)
	{
		zHiddenNames[i].Hidden = !sGeneralInfo.HiddenNames[i];
	}
		
	if ( IsUnfinishedBusinessCampaign() )
	{
		gGameUBOptions.InitialHeliGridNo[ 0 ] = sGeneralInfo.sINITIALHELIGRIDNO[ 0 ];//14947;
		gGameUBOptions.InitialHeliGridNo[ 1 ] = sGeneralInfo.sINITIALHELIGRIDNO[ 1 ];//15584;//16067;
		gGameUBOptions.InitialHeliGridNo[ 2 ] = sGeneralInfo.sINITIALHELIGRIDNO[ 2 ];//15754;
		gGameUBOptions.InitialHeliGridNo[ 3 ] = sGeneralInfo.sINITIALHELIGRIDNO[ 3 ];//16232;
		gGameUBOptions.InitialHeliGridNo[ 4 ] = sGeneralInfo.sINITIALHELIGRIDNO[ 4 ];//16067;
		gGameUBOptions.InitialHeliGridNo[ 5 ] = sGeneralInfo.sINITIALHELIGRIDNO[ 5 ];//16230;
		gGameUBOptions.InitialHeliGridNo[ 6 ] = sGeneralInfo.sINITIALHELIGRIDNO[ 6 ];//15272;

		gGameUBOptions.LOCATEGRIDNO = sGeneralInfo.sLOCATEGRIDNO;
		gGameUBOptions.LOCATEGRIDNO2 = sGeneralInfo.sLOCATEGRIDNO2;
		gGameUBOptions.InGameHeliCrash = sGeneralInfo.sInGameHeliCrash;
		gGameUBOptions.JerryGridNo = sGeneralInfo.sJerryGridNo;
		gGameUBOptions.JerryQuotes = sGeneralInfo.sJerryQuotes;
		gGameUBOptions.InJerry = sGeneralInfo.sInJerry;
		gGameUBOptions.LaptopQuestEnabled = sGeneralInfo.sLaptopQuestEnabled;
		gGameUBOptions.fTexAndJohn = sGeneralInfo.sTEX_AND_JOHN;
		gGameUBOptions.fRandomManuelText = sGeneralInfo.sRandom_Manuel_Text;
		gGameUBOptions.EventAttackInitialSectorIfPlayerStillThere =
			sGeneralInfo.sEVENT_ATTACK_INITIAL_SECTOR_IF_PLAYER_STILL_THERE_UB;
		gGameUBOptions.HandleAddingEnemiesToTunnelMaps =
			sGeneralInfo.sHandleAddingEnemiesToTunnelMaps_UB;
		gGameUBOptions.InGameHeli = sGeneralInfo.sInGameHeli;
		SetCampaignScenarioOrigin(CampaignScenarioOrigin::fromLegacyByte(
			sGeneralInfo.spJA2UB));

		gGameUBOptions.fDeadMerc = sGeneralInfo.sfDeadMerc;
		gGameUBOptions.ubEndDefaultSectorX = sGeneralInfo.subEndDefaultSectorX;
		gGameUBOptions.ubEndDefaultSectorY = sGeneralInfo.subEndDefaultSectorY;
		gGameUBOptions.ubEndDefaultSectorZ = sGeneralInfo.subEndDefaultSectorZ;
		gGameUBOptions.TestUB = sGeneralInfo.sTestUB;
		gGameUBOptions.LaptopLinkInsurance = sGeneralInfo.sLaptopLinkInsurance;
		gGameUBOptions.LaptopLinkFuneral = sGeneralInfo.sLaptopLinkFuneral;
		gGameUBOptions.LaptopLinkBobby = sGeneralInfo.sLaptopLinkBobby;
	}
	
	if ( gGameExternalOptions.fShowCamouflageFaces ) 
	{
		//Camo Face by Jazz
		for (int i=0;i<NUM_PROFILES;++i)
		{
			gCamoFace[i].gCamoface = FALSE;
			gCamoFace[i].gUrbanCamoface = FALSE;
			gCamoFace[i].gDesertCamoface = FALSE;
			gCamoFace[i].gSnowCamoface = FALSE;
		}
		
		SoldierID Soldier = gTacticalStatus.Team[gbPlayerNum].bFirstID;
		SoldierID bLastTeamID = gTacticalStatus.Team[gbPlayerNum].bLastID;
		for ( ; Soldier <= bLastTeamID; ++Soldier)
		{
			TacticalActor* soldier =
				GetJa2SoldierRepository().resolve(Soldier.i);
			if ( soldier )
			{
				UINT8 profile = soldier->identity().profile();
				gCamoFace[profile].gCamoface = ( soldier->camouflage().jungleApplied() > 0 );
				gCamoFace[profile].gUrbanCamoface = ( soldier->camouflage().urbanApplied() > 0 );
				gCamoFace[profile].gDesertCamoface = ( soldier->camouflage().desertApplied() > 0 );
				gCamoFace[profile].gSnowCamoface = ( soldier->camouflage().snowApplied() > 0 );

				DeleteSoldierFace( soldier );
				soldier->renderBindings().faceIndex() = InitSoldierFace( soldier );
			}
		}
	}

	return( TRUE );
}

BOOLEAN SavePreRandomNumbersToSaveGameFile( HWFILE hFile )
{
	UINT32	uiNumBytesWritten;

	//Save the Prerandom number index
	FileWrite( hFile, &guiPreRandomIndex, sizeof( UINT32 ), &uiNumBytesWritten );
	if( uiNumBytesWritten != sizeof( UINT32 ) )
	{
		return( FALSE );
	}
#ifndef BMP_RANDOM//dnl ch55 111009
	//Save the Prerandom number index
	for (std::vector<UINT32>::iterator iter = guiPreRandomNums.begin();
			iter != guiPreRandomNums.end(); ++iter) {
		FileWrite( hFile, &*iter, sizeof( UINT32 ), &uiNumBytesWritten );
		if( uiNumBytesWritten != sizeof( UINT32 ) )
	{
		return( FALSE );
	}
	}
#else
	FileWrite( hFile, guiPreRandomNums, sizeof( UINT32 ) * MAX_PREGENERATED_NUMS, &uiNumBytesWritten );
	if( uiNumBytesWritten != sizeof( UINT32 ) * MAX_PREGENERATED_NUMS )
	{
		return( FALSE );
	}
#endif
	return( TRUE );
}

BOOLEAN LoadPreRandomNumbersFromSaveGameFile( HWFILE hFile )
{
	UINT32	uiNumBytesRead;

	//Load the Prerandom number index
	FileRead( hFile, &guiPreRandomIndex, sizeof( UINT32 ), &uiNumBytesRead );
	if( uiNumBytesRead != sizeof( UINT32 ) )
	{
		return( FALSE );
	}
#ifndef BMP_RANDOM//dnl ch55 111009
	//Load the Prerandom number index
	for (std::vector<UINT32>::iterator iter = guiPreRandomNums.begin();
			iter != guiPreRandomNums.end(); ++iter) {
		FileRead( hFile, &*iter, sizeof( UINT32 ), &uiNumBytesRead );
		if( uiNumBytesRead != sizeof( UINT32 ) )
	{
		return( FALSE );
	}
	}
#else
	FileRead( hFile, guiPreRandomNums, sizeof( UINT32 ) * MAX_PREGENERATED_NUMS, &uiNumBytesRead );
	if( uiNumBytesRead != sizeof( UINT32 ) * MAX_PREGENERATED_NUMS )
	{
		return( FALSE );
	}
#endif
	return( TRUE );
}

BOOLEAN LoadMeanwhileDefsFromSaveGameFile( HWFILE hFile )
{
	UINT32	uiNumBytesRead;

	if ( guiCurrentSaveGameVersion < 72 )
	{
		//Load the array of meanwhile defs
		FileRead( hFile, gMeanwhileDef, sizeof( MEANWHILE_DEFINITION ) * (NUM_MEANWHILES-1), &uiNumBytesRead );
		if ( uiNumBytesRead != sizeof( MEANWHILE_DEFINITION ) * (NUM_MEANWHILES-1) )
		{
			return( FALSE );
		}
		// and set the last one
		memset( &(gMeanwhileDef[ NUM_MEANWHILES - 1]), 0, sizeof( MEANWHILE_DEFINITION ) );

	}
	else
	{
		//Load the array of meanwhile defs
		FileRead( hFile, gMeanwhileDef, sizeof( MEANWHILE_DEFINITION ) * NUM_MEANWHILES, &uiNumBytesRead );
		if( uiNumBytesRead != sizeof( MEANWHILE_DEFINITION ) * NUM_MEANWHILES )
		{
			return( FALSE );
		}
	}

	return( TRUE );
}

BOOLEAN SaveMeanwhileDefsFromSaveGameFile( HWFILE hFile )
{
	UINT32	uiNumBytesWritten;

	//Save the array of meanwhile defs
	FileWrite( hFile, &gMeanwhileDef, sizeof( MEANWHILE_DEFINITION ) * NUM_MEANWHILES, &uiNumBytesWritten );
	if ( uiNumBytesWritten != sizeof( MEANWHILE_DEFINITION ) * NUM_MEANWHILES )
	{
		return( FALSE );
	}

	return( TRUE );
}

#ifdef JA2BETAVERSION

void InitShutDownMapTempFileTest( BOOLEAN fInit, STR pNameOfFile, UINT8 ubSaveGameID )
{
	CHAR8		zFileName[MAX_PATH];
	HWFILE	hFile;
	CHAR8		zTempString[512];
	UINT32	uiStrLen;
	UINT32	uiNumBytesWritten;

	//strcpy( gzNameOfMapTempFile, pNameOfFile);
	sprintf( gzNameOfMapTempFile, "%s%d", pNameOfFile, ubSaveGameID );

	sprintf( zFileName, "%s\\%s.txt", gSaveDir, gzNameOfMapTempFile );

	if( fInit )
	{
		guiNumberOfMapTempFiles = 0;		//Test:	To determine where the temp files are crashing
		guiSizeOfTempFiles = 0;

		if( FileExists( zFileName ) )
		{
			FileDelete( zFileName );
		}
	}
	else
	{
		// create the save game file
		hFile = FileOpen( zFileName, FILE_ACCESS_WRITE | FILE_OPEN_ALWAYS, FALSE );
		if( !hFile )
		{
			FileClose( hFile );
			return;
		}

		FileSeek( hFile, 0, FILE_SEEK_FROM_END );

		sprintf( zTempString, "Number Of Files: %6d.	Size of all files: %6d.\n", guiNumberOfMapTempFiles, guiSizeOfTempFiles );
		uiStrLen = strlen( zTempString );

		FileWrite( hFile, zTempString, uiStrLen, &uiNumBytesWritten );
		if( uiNumBytesWritten != uiStrLen )
		{
			FileClose( hFile );
			return;
		}

		FileClose( hFile );

	}
}

void WriteTempFileNameToFile( STR pFileName, UINT32 uiSizeOfFile, HWFILE hSaveFile )
{
	HWFILE	hFile;
	CHAR8		zTempString[512];
	UINT32	uiNumBytesWritten;
	UINT32	uiStrLen=0;

	CHAR8		zFileName[MAX_PATH];

	guiSizeOfTempFiles += uiSizeOfFile;

	sprintf( zFileName, "%s\\%s.txt", gSaveDir, gzNameOfMapTempFile );

	// create the save game file
	hFile = FileOpen( zFileName, FILE_ACCESS_WRITE | FILE_OPEN_ALWAYS, FALSE );
	if( !hFile )
	{
		FileClose( hFile );
		return;
	}

	FileSeek( hFile, 0, FILE_SEEK_FROM_END );

	sprintf( zTempString, "%8d	%6d	%s\n", FileGetPos( hSaveFile ), uiSizeOfFile, pFileName );
	uiStrLen = strlen( zTempString );

	FileWrite( hFile, zTempString, uiStrLen, &uiNumBytesWritten );
	if( uiNumBytesWritten != uiStrLen )
	{
		FileClose( hFile );
		return;
	}

	FileClose( hFile );
}

#endif

void GetBestPossibleSectorXYZValues( INT16 *psSectorX, INT16 *psSectorY, INT8 *pbSectorZ )
{
	TacticalActor* currentSquadMember =
		ResolveSquadMember( iCurrentTacticalSquad, 0 );
	//if the current sector is valid
	if( IsJa2TacticalWorldLoaded() )
	{
		*psSectorX = gWorldSectorX;
		*psSectorY = gWorldSectorY;
		*pbSectorZ = gbWorldSectorZ;
	}
	else if( iCurrentTacticalSquad != NO_CURRENT_SQUAD && currentSquadMember )
	{
		if( currentSquadMember->assignment().current() != IN_TRANSIT )
		{
			*psSectorX = currentSquadMember->deployment().sectorX();
			*psSectorY = currentSquadMember->deployment().sectorY();
			*pbSectorZ = currentSquadMember->deployment().sectorZ();
		}
	}
	else
	{
		SoldierID sSoldierCnt;
		SoldierID bLastTeamID;
		TacticalActor *pSoldier;
		BOOLEAN fFoundAMerc = FALSE;

		// Set locator to first merc
		sSoldierCnt = gTacticalStatus.Team[ gbPlayerNum ].bFirstID;
		bLastTeamID = gTacticalStatus.Team[ gbPlayerNum ].bLastID;

		//loop through all the mercs on the players team to find the one that is not moving
		for ( ; sSoldierCnt <= bLastTeamID; ++sSoldierCnt )
		{
			pSoldier = GetJa2SoldierRepository().resolve(
				static_cast<UINT16>(sSoldierCnt));
			// Test for null if tactical slot initialization failed.
			if( pSoldier && pSoldier->roster().active() )
			{
				if ( pSoldier->assignment().current() != IN_TRANSIT && !pSoldier->deployment().isBetweenSectors())
				{
					//we found an alive, merc that is not moving
					*psSectorX = pSoldier->deployment().sectorX();
					*psSectorY = pSoldier->deployment().sectorY();
					*pbSectorZ = pSoldier->deployment().sectorZ();
					fFoundAMerc = TRUE;
					break;
				}
			}
		}

		//if we didnt find a merc
		if( !fFoundAMerc )
		{
			// Set locator to first merc
			sSoldierCnt = gTacticalStatus.Team[ gbPlayerNum ].bFirstID;
			bLastTeamID = gTacticalStatus.Team[ gbPlayerNum ].bLastID;

			//loop through all the mercs and find one that is moving
			for ( ; sSoldierCnt <= bLastTeamID; ++sSoldierCnt )
			{
				pSoldier =
					GetJa2SoldierRepository().resolve(sSoldierCnt.i);
				if( pSoldier && pSoldier->roster().active() )
				{
					//we found an alive, merc that is not moving
					*psSectorX = pSoldier->deployment().sectorX();
					*psSectorY = pSoldier->deployment().sectorY();
					*pbSectorZ = pSoldier->deployment().sectorZ();
					fFoundAMerc = TRUE;
					break;
				}
			}

			//if we STILL havent found a merc, give up and use the -1, -1, -1
			if( !fFoundAMerc )
			{
				*psSectorX = gWorldSectorX;
				*psSectorY = gWorldSectorY;
				*pbSectorZ = gbWorldSectorZ;
			}
		}
	}
}


void PauseBeforeSaveGame( void )
{
	//if we are not in the save load screen
	if( GetCurrentScreen() != SAVE_LOAD_SCREEN )
	{
		//Pause the game
		PauseGame();
	}
}

void UnPauseAfterSaveGame( void )
{
	//if we are not in the save load screen
	if( GetCurrentScreen() != SAVE_LOAD_SCREEN )
	{
		//UnPause time compression
		UnPauseGame();
	}
}


void ValidateStrategicGroups()
{
	// Flugente:this function doesn't do anything, no need to loop here
	return;

	SECTORINFO *pSector;

	for ( INT32 i = SEC_A1; i < SEC_P16; ++i )
	{
		pSector = &SectorInfo[ i ];
		if( pSector->ubNumAdmins + pSector->ubNumTroops + pSector->ubNumElites + pSector->ubNumTanks > gGameExternalOptions.iMaxEnemyGroupSize )
		{
		}
		//militia
		if( pSector->ubNumberOfCivsAtLevel[0] + pSector->ubNumberOfCivsAtLevel[1] + pSector->ubNumberOfCivsAtLevel[2] > gGameExternalOptions.iMaxEnemyGroupSize )
		{
		}
	}

	GROUP *pGroup = gpGroupList;
	GROUP *next;
	while( pGroup ) {
		next = pGroup->next;
		if (pGroup->ubSectorX < MINIMUM_VALID_X_COORDINATE) {
			//ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"...");
		}
		else if (pGroup->ubSectorX > MAXIMUM_VALID_X_COORDINATE) {
			//ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"...");
//			RemoveGroupFromList( pGroup );
		}
		else if (pGroup->ubSectorY < MINIMUM_VALID_Y_COORDINATE) {
			//ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"...");
		}
		else if (pGroup->ubSectorY > MAXIMUM_VALID_Y_COORDINATE) {
			//ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"...");
//			RemoveGroupFromList( pGroup );
		}
		else if (pGroup->ubSectorZ < MINIMUM_VALID_Z_COORDINATE) {
			//ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"...");
//			RemoveGroupFromList( pGroup );
		}
		else if (pGroup->ubSectorZ > MAXIMUM_VALID_Z_COORDINATE) {
			//ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"...");
//			RemoveGroupFromList( pGroup );
		}
		else if (pGroup->ubGroupSize == 0) {
			//ScreenMsg( FONT_MCOLOR_WHITE, MSG_ERROR, L"...");
		}
		pGroup = next;
	}
}


void UpdateMercMercContractInfo()
{
	UINT8	ubCnt;
	TacticalActor				*pSoldier;

	for( ubCnt=BIFF; ubCnt<= BUBBA; ubCnt++ )
	{
		pSoldier = FindSoldierByProfileID( ubCnt, TRUE );

		//if the merc is on the team
		if( pSoldier == NULL )
			continue;

		gMercProfiles[ ubCnt ].iMercMercContractLength = pSoldier->employment().totalLength();

		pSoldier->employment().totalLength() = 0;
	}
}


void HandleOldBobbyRMailOrders()
{
	if( LaptopSaveInfo.usNumberOfBobbyRayOrderUsed != 0 )
	{
		if (!ImportOldBobbyRayOrders(
				LaptopSaveInfo.BobbyRayOrdersOnDeliveryArray,
				LaptopSaveInfo.usNumberOfBobbyRayOrderItems))
			return;

		//Clear out the old list
		LaptopSaveInfo.usNumberOfBobbyRayOrderUsed = 0;
		LaptopSaveInfo.usNumberOfBobbyRayOrderItems = 0;
		MemFree( LaptopSaveInfo.BobbyRayOrdersOnDeliveryArray );
		LaptopSaveInfo.BobbyRayOrdersOnDeliveryArray = NULL;
	}
}


UINT32 CalcJA2EncryptionSet( SAVED_GAME_HEADER * pSaveGameHeader )
{
	UINT32	uiEncryptionSet = 0;

	uiEncryptionSet = pSaveGameHeader->uiSavedGameVersion;
	uiEncryptionSet *= pSaveGameHeader->uiFlags;
	uiEncryptionSet += pSaveGameHeader->iCurrentBalance;
	uiEncryptionSet *= (pSaveGameHeader->ubNumOfMercsOnPlayersTeam + 1);
	uiEncryptionSet += pSaveGameHeader->bSectorZ * 3;
	uiEncryptionSet += pSaveGameHeader->ubLoadScreenID;

	if ( pSaveGameHeader->fAlternateSector )
	{
		uiEncryptionSet += 7;
	}

	if ( pSaveGameHeader->uiRandom % 2 == 0 )
	{
		uiEncryptionSet++;

		if ( pSaveGameHeader->uiRandom % 7 == 0)
		{
			uiEncryptionSet++;
			if ( pSaveGameHeader->uiRandom % 23 == 0 )
			{
				uiEncryptionSet++;
			}
			if ( pSaveGameHeader->uiRandom % 79 == 0 )
			{
				uiEncryptionSet += 2;
			}
		}
	}

	if( g_lang == i18n::Lang::de ) {
		uiEncryptionSet *= 11;
	}

	uiEncryptionSet = uiEncryptionSet % 10;

	uiEncryptionSet += pSaveGameHeader->uiDay / 10;

	uiEncryptionSet = uiEncryptionSet % 19;

	// now pick a different set of #s depending on what game options we've chosen
	if ( pSaveGameHeader->sInitialGameOptions.fGunNut )
	{
		uiEncryptionSet += BASE_NUMBER_OF_ROTATION_ARRAYS * 6;
	}

	if ( pSaveGameHeader->sInitialGameOptions.ubGameStyle == STYLE_SCIFI)
	{
		uiEncryptionSet += BASE_NUMBER_OF_ROTATION_ARRAYS * 3;
	}

	switch( pSaveGameHeader->sInitialGameOptions.ubDifficultyLevel )
	{
		case DIF_LEVEL_EASY:
			uiEncryptionSet += 0;
			break;
		case DIF_LEVEL_MEDIUM:
			uiEncryptionSet += BASE_NUMBER_OF_ROTATION_ARRAYS;
			break;
		case DIF_LEVEL_HARD:
			uiEncryptionSet += BASE_NUMBER_OF_ROTATION_ARRAYS * 2;
			break;
		case DIF_LEVEL_INSANE:
			uiEncryptionSet += BASE_NUMBER_OF_ROTATION_ARRAYS * 3;
			break;
	}

	return( uiEncryptionSet );
}
