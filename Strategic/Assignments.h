#ifndef _ASSIGNMENTS_H
#define _ASSIGNMENTS_H

// header for assignment manipulation/updating for characters

#include "types.h"
#include "Overhead Types.h"
#include "mousesystem.h"
#include "Strategic Movement.h"

class TacticalActor;


// this distinguishes whether we're only looking for patients healable THIS HOUR (those that have been on their assignment
// long enough), or those that will be healable EVER (regardless of whether they're getting healed during this hour)
constexpr auto HEALABLE_EVER = 0;
constexpr auto HEALABLE_THIS_HOUR = 1;


// merc collapses from fatigue if max breath drops to this.	Can't go any lower!
constexpr auto BREATHMAX_ABSOLUTE_MINIMUM = 10;
constexpr auto BREATHMAX_GOTTA_STOP_MOVING = 30;
constexpr auto BREATHMAX_PRETTY_TIRED = 50;
constexpr auto BREATHMAX_CANCEL_COLLAPSE = 60;
constexpr auto BREATHMAX_CANCEL_TIRED = 75;
constexpr auto BREATHMAX_FULLY_RESTED = 95;


constexpr auto VEHICLE_REPAIR_POINTS_DIVISOR = 10;

// controls how easily SAM sites are repaired
// NOTE: A repairman must generate a least this many points / hour to be ABLE to repair a SAM site at all!
constexpr auto SAM_SITE_REPAIR_DIVISOR = 4;			// Flugente: changed from 10 to 4;

// minimum condition at which a destroyed SAM site controller is visible in tactical again
constexpr auto MIN_CONDITION_SHOW_SAM_CONTROLLER = 20;

// Assignments Defines
enum
{
	SQUAD_1 = 0,
	SQUAD_2,
	SQUAD_3,
	SQUAD_4,
	SQUAD_5,
	SQUAD_6,
	SQUAD_7,
	SQUAD_8,
	SQUAD_9,
	SQUAD_10,
	SQUAD_11,
	SQUAD_12,
	SQUAD_13,
	SQUAD_14,
	SQUAD_15,
	SQUAD_16,
	SQUAD_17,
	SQUAD_18,
	SQUAD_19,
	SQUAD_20,
	SQUAD_21,
	SQUAD_22,
	SQUAD_23,
	SQUAD_24,
	SQUAD_25,
	SQUAD_26,
	SQUAD_27,
	SQUAD_28,
	SQUAD_29,
	SQUAD_30,
	SQUAD_31,
	SQUAD_32,
	SQUAD_33,
	SQUAD_34,
	SQUAD_35,
	SQUAD_36,
	SQUAD_37,
	SQUAD_38,
	SQUAD_39,
	SQUAD_40,
	ON_DUTY,
	DOCTOR,
	PATIENT,
	VEHICLE,
	IN_TRANSIT,
	REPAIR,
	RADIO_SCAN,						// added by Flugente: a radio operators scans for enemy patrols in nearby sectors
	TRAIN_SELF,
	TRAIN_TOWN,
	ASSIGNMENT_UNUSED,				// Flugente: this was formerly TRAIN_MOBILE
	TRAIN_TEAMMATE,
	TRAIN_BY_OTHER,
	MOVE_EQUIPMENT,					// added by Flugente: move items from one city sector to another
	FACILITY_STAFF,					// HEADROCK HAM 3.6: Operating a facility for strategic gain.
	FACILITY_EAT,					// added by Flugente
	FACILITY_REST,					// HEADROCK HAM 3.6: Facility equivalent of resting (no assignment)
	FACILITY_INTERROGATE_PRISONERS,	// added by Flugente
	ASSIGNMENT_DEAD,
	ASSIGNMENT_UNCONCIOUS,			// unused
	ASSIGNMENT_POW,
	ASSIGNMENT_HOSPITAL,
	ASSIGNMENT_EMPTY,
	FACILITY_PRISON_SNITCH,
	FACILITY_SPREAD_PROPAGANDA,
	FACILITY_SPREAD_PROPAGANDA_GLOBAL,
	FACILITY_GATHER_RUMOURS,
	SNITCH_SPREAD_PROPAGANDA,
	SNITCH_GATHER_RUMOURS,
	FACILITY_STRATEGIC_MILITIA_MOVEMENT,	// Flugente: merc staffs a military HQ, we can now control militia movement on the map
	DISEASE_DIAGNOSE,				// Flugente: check for diseases among mercs and local population
	DISEASE_DOCTOR_SECTOR,			// Flugente: treatpopulation (all non-mercs in the sector) against disease
	FACILITY_DOCTOR,
	FACILITY_PATIENT,
	FACILITY_REPAIR,
	FORTIFICATION,					// Flugente: sectors can be fortified according to external layout plans
	TRAIN_WORKERS,
	CONCEALED,						// Flugente: spy hides among the population
	GATHERINTEL,					// gathers information while disguised in enemy territory
	DOCTOR_MILITIA,					// heal militia
	DRILL_MILITIA,					// train existing militia (does not create new ones)
	BURIAL,							// merc removes corpses in this sector
	ADMINISTRATION,					// merc boosts the effectiveness of other mercs
	EXPLORATION,					// merc searches the sector for undiscovered items
	ASSIGNMENT_MINIEVENT,
	ASSIGNMENT_REBELCOMMAND,
	NUM_ASSIGNMENTS,
};

constexpr auto IS_DOCTOR(int a) -> bool { return a == DOCTOR || a == FACILITY_DOCTOR; };

// Does not include HOSPITAL since mercs are not responsible for their care
constexpr auto IS_PATIENT(int a) -> bool { return IS_DOCTOR(a) || a == PATIENT || a == FACILITY_PATIENT; };

constexpr auto IS_REPAIR(int a) -> bool { return a == REPAIR || a == FACILITY_REPAIR; };
constexpr auto SPY_LOCATION(int a) -> bool { return a == CONCEALED || a == GATHERINTEL; };

// Flugente: does this assignment benefit from other mercs being on administration assignment?
constexpr auto ADMINISTRATION_BONUS(int a) -> bool {
	return IS_DOCTOR(a)
		|| IS_REPAIR(a)
		|| a == TRAIN_SELF
		|| a == TRAIN_TOWN
		|| a == TRAIN_TEAMMATE
		|| a == TRAIN_BY_OTHER
		|| a == MOVE_EQUIPMENT
		|| a == FACILITY_STAFF
		|| a == FACILITY_INTERROGATE_PRISONERS
		|| a == FACILITY_SPREAD_PROPAGANDA
		|| a == FACILITY_SPREAD_PROPAGANDA_GLOBAL
		|| a == FACILITY_STRATEGIC_MILITIA_MOVEMENT
		|| a == DISEASE_DIAGNOSE
		|| a == DISEASE_DOCTOR_SECTOR
		|| a == FORTIFICATION
		|| a == TRAIN_WORKERS
		|| a == DOCTOR_MILITIA
		|| a == DRILL_MILITIA
		|| a == BURIAL;
};

// left the last : off so syntax is visually consistent with non-macro case statements
#define CASE_DOCTOR case DOCTOR: case FACILITY_DOCTOR

// Does not include DOCTOR types because switch cases must be unique
#define CASE_PATIENT case PATIENT: case FACILITY_PATIENT

#define CASE_REPAIR case REPAIR: case FACILITY_REPAIR

// strings for snitch exposition
enum
{
	SNITCH_PRISON_EXPOSED_FINE_WISDOM,
	SNITCH_PRISON_EXPOSED_FINE_LEADERSHIP,
	SNITCH_PRISON_EXPOSED_FINE_EXPLEVEL,
	SNITCH_PRISON_EXPOSED_FINE_GUARDS,

	SNITCH_PRISON_EXPOSED_WOUNDED_DROWN,	
	SNITCH_PRISON_EXPOSED_WOUNDED_BEATEN,
	SNITCH_PRISON_EXPOSED_WOUNDED_KNIFED,
	SNITCH_PRISON_EXPOSED_WOUNDED_STRANGLED,

	SNITCH_PRISON_EXPOSED_DEAD_DROWN,	
	SNITCH_PRISON_EXPOSED_DEAD_BEATEN,
	SNITCH_PRISON_EXPOSED_DEAD_KNIFED,
	SNITCH_PRISON_EXPOSED_DEAD_STRANGLED,

	NUM_SNITCH_PRISON_EXPOSED,
};

// strings for snitch gathering rumours
enum
{
	SNITCH_GATHERING_RUMOURS_RESULT,
	NUM_SNITCH_GATHERING_RUMOURS_RESULT,
};

constexpr auto NO_ASSIGNMENT = 127; //used when no pSoldier->ubDesiredSquad;

// Train stats defines (must match ATTRIB_MENU_ defines, and pAttributeMenuStrings )
enum
{
	HEALTH = 0,
	AGILITY,
	DEXTERITY,
	STRENGTH,
	LEADERSHIP,
	MARKSMANSHIP,
	MECHANICAL,
	EXPLOSIVE_ASSIGN,
	MEDICAL,
	NUM_TRAINABLE_STATS
	// NOTE: Wisdom isn't trainable!
};


typedef struct TOWN_TRAINER_TYPE
{
	TacticalActor *pSoldier;
	INT16	sTrainingPts;

} TOWN_TRAINER_TYPE;


// can character do this assignment?
//BOOLEAN CanSoldierAssignment( TacticalActor *pSoldier, INT8 bAssignment );

// can this character be assigned as a doctor?
BOOLEAN CanCharacterDoctor( TacticalActor *pCharacter );
// able to doctor but for a medical kit (the assignment menu's yellow Doctor line)
BOOLEAN CanCharacterDoctorButDoesntHaveMedKit( TacticalActor *pSoldier );

// can this character doctor militia (assignmentwise)?
BOOLEAN CanCharacterDoctorMilitia( TacticalActor *pSoldier );

// can this character diagnose diseases?
BOOLEAN CanCharacterDiagnoseDisease( TacticalActor *pSoldier );

// can this character treat diseases of the population (NOT mercs)?
BOOLEAN CanCharacterTreatSectorDisease( TacticalActor *pSoldier );

BOOLEAN CanCharacterFortify( TacticalActor *pSoldier );

BOOLEAN CanCharacterSpyAssignment( TacticalActor *pSoldier );

BOOLEAN CanCharacterBurial( TacticalActor *pSoldier );
BOOLEAN CanCharacterAdministration( TacticalActor *pSoldier );
BOOLEAN CanCharacterExplore( TacticalActor *pSoldier );

// can this character be assigned as a repairman?
BOOLEAN CanCharacterRepair( TacticalActor *pCharacter );
// able to repair but for a tool kit (the assignment menu's yellow Repair line)
BOOLEAN CanCharacterRepairButDoesntHaveARepairkit( TacticalActor *pSoldier );
// anything to repair in any pass (the repair menu's Items line)
BOOLEAN DoesCharacterHaveAnyItemsToRepairInAnyPass( TacticalActor *pSoldier );
// The squad box lists squads 0 to this one (S2d: the co-op server sends it).
UINT32 GetLastSquadListedInSquadMenu( void );

// can character be patient?
BOOLEAN CanCharacterPatient( TacticalActor *pCharacter );

// can character train militia?
BOOLEAN CanCharacterDrillMilitia( TacticalActor *pSoldier, BOOLEAN aErrorReport = FALSE );
BOOLEAN CanCharacterTrainMilitia( TacticalActor *pCharacter );
// The basic merc and sector checks (S2e: the co-op server shades stock's
// militia box with it).
BOOLEAN BasicCanCharacterTrainMilitia( TacticalActor *pCharacter );

BOOLEAN CanCharacterTrainWorkers( TacticalActor *pSoldier );

// can character train stat?..as train self or as trainer?
BOOLEAN CanCharacterTrainStat( TacticalActor *pSoldier, INT8 bStat, BOOLEAN fTrainSelf, BOOLEAN fTrainTeammate );

// is character capable of practising at all?
BOOLEAN CanCharacterPractise( TacticalActor *pCharacter );

// can this character train others?
BOOLEAN CanCharacterTrainTeammates( TacticalActor *pSoldier );
BOOLEAN CanCharacterFacility( TacticalActor *pSoldier, UINT8 ubFacilityType, UINT8 ubAssignmentType );

// put character on duty?
BOOLEAN CanCharacterOnDuty( TacticalActor *pCharacter );

// put character to sleep?
BOOLEAN CanCharacterSleep( TacticalActor *pCharacter, BOOLEAN fExplainWhyNot );

BOOLEAN CanCharacterBeAwakened( TacticalActor *pSoldier, BOOLEAN fExplainWhyNot );
// Eligibility queries must not mark fatigue collapse or display GUI errors.
BOOLEAN CanCharacterBeAwakenedWithoutSideEffects( const TacticalActor *pSoldier );
BOOLEAN PlayerSoldierTooTiredToTravelWithoutSideEffects( TacticalActor *pSoldier );

// put character in vehicle?
BOOLEAN CanCharacterVehicle( TacticalActor *pCharacter );

constexpr auto CHARACTER_CANT_JOIN_SQUAD_ALREADY_IN_IT = -6;
constexpr auto CHARACTER_CANT_JOIN_SQUAD_SQUAD_MOVING = -5;
constexpr auto CHARACTER_CANT_JOIN_SQUAD_MOVING = -4;
constexpr auto CHARACTER_CANT_JOIN_SQUAD_VEHICLE = -3;
constexpr auto CHARACTER_CANT_JOIN_SQUAD_TOO_FAR = -2;
constexpr auto CHARACTER_CANT_JOIN_SQUAD_FULL = -1;
constexpr auto CHARACTER_CANT_JOIN_SQUAD = 0;
constexpr auto CHARACTER_CAN_JOIN_SQUAD = 1;

// can character be added to squad
INT8 CanCharacterSquad( TacticalActor *pCharacter, INT8 bSquadValue );

// can character snitch
BOOLEAN CanCharacterSnitch( TacticalActor *pCharacter );

// if merc could train militia here, do they have sufficient loyalty?
BOOLEAN DoesSectorMercIsInHaveSufficientLoyaltyToTrainMilitia( TacticalActor *pSoldier );
BOOLEAN DoesTownHaveRatingToTrainMilitia( INT8 bTownId );

// is the character in transit?
BOOLEAN IsCharacterInTransit( TacticalActor *pCharacter );

// handler for assignments -- called once per hour via event
void UpdateAssignments();

// how many people in this secotr have this assignment?
UINT8 FindNumberInSectorWithAssignment( INT16 sX, INT16 sY, INT8 bAssignment );

void MakeSoldiersTacticalAnimationReflectAssignment( TacticalActor *pSoldier );

// build list of sectors with mercs
void BuildSectorsWithSoldiersList( void );

// init sectors with soldiers list
void InitSectorsWithSoldiersList( void );

// is there a soldier in this sector?..only use after BuildSectorsWithSoldiersList is called
BOOLEAN IsThereASoldierInThisSector( INT16 sSectorX, INT16 sSectorY, INT8 bSectorZ );

void CheckIfSoldierUnassigned( TacticalActor *pSoldier );

// figure out the assignment menu pop up box positions
void DetermineBoxPositions( void );

// set x,y position in tactical 
void SetTacticalPopUpAssignmentBoxXY( void );

// get number of pts that are being used this strategic turn
INT16 GetTownTrainPtsForCharacter( TacticalActor *pTrainer, UINT16 *pusMaxPts );


// find number of healing pts 
UINT16 CalculateHealingPointsForDoctor(TacticalActor *pSoldier, UINT16 *pusMaxPts, BOOLEAN fMakeSureKitIsInHand );

// find number of repair pts repairman has available
UINT8 CalculateRepairPointsForRepairman(TacticalActor *pSoldier, UINT16 *pusMaxPts, BOOLEAN fMakeSureKitIsInHand );

// find number of cleaning pts repairman has available
UINT8 CalculateCleaningPointsForRepairman(TacticalActor *pSoldier, UINT16 *pusMaxPts );

// Flugente: calculate interrogation and prison guard values
UINT32 CalculateInterrogationValue(TacticalActor *pSoldier, UINT16 *pusMaxPts );
UINT32 CalculatePrisonGuardValue(TacticalActor *pSoldier );

UINT32 CalculateSnitchInterrogationValue(TacticalActor *pSoldier, UINT16 *pusMaxPts );

// Flugente: Determine the best cth with SAMs in a sector, and which merc has that cth if present
FLOAT GetBestSAMOperatorCTH_Player( INT16 sSectorX, INT16 sSectorY, INT16 sSectorZ, SoldierID *pubID );

INT16 GetTrainWorkerPts(TacticalActor *pSoldier);

// Flugente: intel shenanigans
void BuildIntelInfoArray();
void CalcIntelInfoOfferings();
void GetIntelInfoOfferings( int aInfo[] );
void GetIntelInfoTextAndPrice( int aInfoNumber, CHAR16 *aString, int& arIntelCost );
// The number of its text in szIntelText.
UINT8 GetIntelInfoTextNumberAndPrice( int aInfoNumber, int& arIntelCost );
void BuyIntelInfo( int aInfoNumber );

// get bonus tarining pts due to an instructor for this student
// HEADROCK HAM 3.5: Three functions below have lost an argument which is no longer required ("uiAtGunRange", which was "uiAtFacility" in HAM 3.4)
INT16 GetBonusTrainingPtsDueToInstructor( TacticalActor *pInstructor, TacticalActor *pStudent, INT8 bTrainStat, UINT16 *pusMaxPts );

// get training pts for this soldier
INT16 GetSoldierTrainingPts( TacticalActor *pSoldier, INT8 bTrainStat, UINT16 *pusMaxPts );

// pts for being a student for this soldier
INT16 GetSoldierStudentPts( TacticalActor *pSoldier, INT8 bTrainStat, UINT16 *pusMaxPts );

// HEADROCK HAM 3.6: Completely unused.
// reset these soldiers
//void ResetAssignmentsForAllSoldiersInSectorWhoAreTrainingTown( TacticalActor *pSoldier );

// Handle assignment done
void AssignmentDone( TacticalActor *pSoldier, BOOLEAN fSayQuote, BOOLEAN fMeToo );

extern INT32 ghAssignmentBox;
extern INT32 ghEpcBox;
extern INT32 ghSquadBox;
extern INT32 ghVehicleBox;
extern INT32 ghRepairBox;
extern INT32 ghTrainingBox;
extern INT32 ghMoveItemBox;
extern INT32 ghDiseaseBox;
extern INT32 ghSpyBox;
extern INT32 ghMilitiaBox;
extern INT32 ghAttributeBox;
extern INT32 ghRemoveMercAssignBox;
extern INT32 ghContractBox;
extern INT32 ghMoveBox;
// HEADROCK HAM 3.6: Facility Menu, Submenu
extern INT32 ghFacilityBox;
extern INT32 ghFacilityAssignmentBox;
//extern INT32 ghUpdateBox;
// anv: snitch menus
extern INT32 ghSnitchBox;
extern INT32 ghSnitchToggleBox;
extern INT32 ghSnitchSectorBox;

// Flugente: prisoner menu
extern INT32 ghPrisonerBox;


extern MOUSE_REGION	gAssignmentScreenMaskRegion;

extern MOUSE_REGION	gAssignmentMenuRegion[	];
extern MOUSE_REGION	gTrainingMenuRegion[	];
extern MOUSE_REGION	gAttributeMenuRegion[	];
extern MOUSE_REGION	gSquadMenuRegion[	];
extern MOUSE_REGION	gContractMenuRegion[	];
extern MOUSE_REGION	gRemoveMercAssignRegion[	];
extern MOUSE_REGION		gVehicleMenuRegion[];
// HEADROCK HAM 3.6: Facility Menu.
extern MOUSE_REGION gFacilityMenuRegion[];
extern MOUSE_REGION gFacilityMenuRegion[];

enum
{
	ASMENU_NONE = 0,
	ASMENU_REPAIR,
	ASMENU_VEHICLE,
	ASMENU_DISEASE,
	ASMENU_SPY,
	ASMENU_MOVEITEM,
	ASMENU_FACILITY,
	ASMENU_TRAIN,
	ASMENU_SQUAD,
	ASMENU_SNITCH,
	ASMENU_MILITIA,
};

extern int gAssignMenuState;

extern BOOLEAN fShownContractMenu;
extern BOOLEAN fShownAssignmentMenu;

extern BOOLEAN fFirstClickInAssignmentScreenMask;

extern void RestorePopUpBoxes( void );

extern BOOLEAN fGlowContractRegion;

extern BOOLEAN gfReEvaluateEveryonesNothingToDo;


// pop up menu mouse regions
void CreateDestroyMouseRegionsForAssignmentMenu( void );
void AssignmentMenuMvtCallBack(MOUSE_REGION * pRegion, INT32 iReason );
void AssignmentMenuBtnCallback( MOUSE_REGION * pRegion, INT32 iReason );

void CreateDestroyMouseRegionsForTrainingMenu( void );
void TrainingMenuMvtCallBack(MOUSE_REGION * pRegion, INT32 iReason );
void TrainingMenuBtnCallback( MOUSE_REGION * pRegion, INT32 iReason );

void CreateDestroyMouseRegionsForAttributeMenu( void );
void AttributeMenuMvtCallBack(MOUSE_REGION * pRegion, INT32 iReason );
void AttributesMenuBtnCallback( MOUSE_REGION * pRegion, INT32 iReason );

void CreateDestroyMouseRegionsForSquadMenu( BOOLEAN fPositionBox );
void SquadMenuMvtCallBack(MOUSE_REGION * pRegion, INT32 iReason );
void SquadMenuBtnCallback( MOUSE_REGION * pRegion, INT32 iReason );

// vehicle menu 
void CreateDestroyMouseRegionForVehicleMenu( void );
void VehicleMenuMvtCallback(MOUSE_REGION * pRegion, INT32 iReason );
void VehicleMenuBtnCallback(MOUSE_REGION * pRegion, INT32 iReason );

// repair menu
void CreateDestroyMouseRegionForRepairMenu( void );
void RepairMenuMvtCallback(MOUSE_REGION * pRegion, INT32 iReason );
void RepairMenuBtnCallback( MOUSE_REGION * pRegion, INT32 iReason );

// Flugente: move item menu
void CreateDestroyMouseRegionForMoveItemMenu( void );
void MoveItemMenuMvtCallback(MOUSE_REGION * pRegion, INT32 iReason );
void MoveItemMenuBtnCallback( MOUSE_REGION * pRegion, INT32 iReason );

// Flugente: disease menu
void CreateDestroyMouseRegionForDiseaseMenu( void );
void DiseaseMenuMvtCallback( MOUSE_REGION * pRegion, INT32 iReason );
void DiseaseMenuBtnCallback( MOUSE_REGION * pRegion, INT32 iReason );

// Flugente: spy menu
void CreateDestroyMouseRegionForSpyMenu( void );
void SpyMenuMvtCallback( MOUSE_REGION * pRegion, INT32 iReason );
void SpyMenuBtnCallback( MOUSE_REGION * pRegion, INT32 iReason );

// Flugente: militia menu
void CreateDestroyMouseRegionForMilitiaMenu( void );
void MilitiaMenuMvtCallback( MOUSE_REGION * pRegion, INT32 iReason );
void MilitiaMenuBtnCallback( MOUSE_REGION * pRegion, INT32 iReason );

// HEADROCK HAM 3.6: Facility Menu
void CreateDestroyMouseRegionForFacilityMenu( void );
void FacilityMenuMvtCallback(MOUSE_REGION * pRegion, INT32 iReason );
void FacilityMenuBtnCallback( MOUSE_REGION * pRegion, INT32 iReason );

// HEADROCK HAM 3.6: Facility sub-menu
void CreateDestroyMouseRegionsForFacilityAssignmentMenu( void );
void FacilityAssignmentMenuMvtCallBack( MOUSE_REGION * pRegion, INT32 iReason );
void FacilityAssignmentMenuBtnCallback( MOUSE_REGION * pRegion, INT32 iReason );

// anv: snitch menus
void CreateDestroyMouseRegionsForSnitchMenu( void );
void SnitchMenuMvtCallBack(MOUSE_REGION * pRegion, INT32 iReason );
void SnitchMenuBtnCallback( MOUSE_REGION * pRegion, INT32 iReason );
void CreateDestroyMouseRegionsForSnitchToggleMenu( void );
void SnitchToggleMenuMvtCallBack(MOUSE_REGION * pRegion, INT32 iReason );
void SnitchToggleMenuBtnCallback( MOUSE_REGION * pRegion, INT32 iReason );
void CreateDestroyMouseRegionsForSnitchSectorMenu( void );
void SnitchSectorMenuMvtCallBack(MOUSE_REGION * pRegion, INT32 iReason );
void SnitchSectorMenuBtnCallback( MOUSE_REGION * pRegion, INT32 iReason );

// Flugente: prisoner menu
void CreateDestroyMouseRegionsForPrisonerMenu();
void PrisonerMenuMvtCallBack( MOUSE_REGION * pRegion, INT32 iReason );
void PrisonerMenuBtnCallback( MOUSE_REGION * pRegion, INT32 iReason );

// contract menu
void CreateDestroyMouseRegionsForContractMenu( void );
void ContractMenuBtnCallback( MOUSE_REGION * pRegion, INT32 iReason );
void ContractMenuMvtCallback( MOUSE_REGION * pRegion, INT32 iReason );
void RebuildContractBoxForMerc( TacticalActor *pCharacter );

// remove merc from team menu callback
void RemoveMercMenuBtnCallback( MOUSE_REGION * pRegion, INT32 iReason );
void RemoveMercMenuMvtCallBack(MOUSE_REGION * pRegion, INT32 iReason );
void CreateDestroyMouseRegionsForRemoveMenu( void );

// misc assignment GUI functions
void HandleShadingOfLinesForAssignmentMenus( void );
BOOLEAN IsCharacterAliveAndConscious( TacticalActor *pCharacter );
void CreateDestroyScreenMaskForAssignmentAndContractMenus( void );


BOOLEAN CreateDestroyAssignmentPopUpBoxes( void );
void SetSoldierAssignment( TacticalActor *pSoldier, INT8 bAssignment, INT32 iParam1, INT32 iParam2, INT32 iParam3 );

// set merc asleep and awake under the new sleep system implemented June 29, 1998
// if give warning is false, the function can be used as an internal function
BOOLEAN SetMercAwake( TacticalActor *pSoldier, BOOLEAN fGiveWarning, BOOLEAN fForceHim );
BOOLEAN SetMercAsleep( TacticalActor *pSoldier, BOOLEAN fGiveWarning );
BOOLEAN PutMercInAsleepState( TacticalActor *pSoldier );
BOOLEAN PutMercInAwakeState( TacticalActor *pSoldier );
// The same without a pose: the merc's own state only.
void WakeMercForOrders( TacticalActor& soldier );

BOOLEAN AssignMercToAMovementGroup( TacticalActor *pSoldier );

// set what time this merc undertook this assignment 
void SetTimeOfAssignmentChangeForMerc( TacticalActor *pSoldier );

// enough time on assignment for it to count?
BOOLEAN EnoughTimeOnAssignment( TacticalActor *pSoldier );

// check if any merc in group is too tired to keep moving
BOOLEAN AnyMercInGroupCantContinueMoving( GROUP *pGroup );

// handle selected group of mercs being put to sleep
BOOLEAN HandleSelectedMercsBeingPutAsleep( BOOLEAN fWakeUp, BOOLEAN fDisplayWarning );

// is any one on the team on this assignment?
BOOLEAN IsAnyOneOnPlayersTeamOnThisAssignment( INT8 bAssignment );

// rebuild assignments box
void RebuildAssignmentsBox( void );

void BandageBleedingDyingPatientsBeingTreated( );

void ReEvaluateEveryonesNothingToDo(BOOLEAN aDoExtensiveCheck = FALSE);

// set assignment for list of characters
void SetAssignmentForList( INT8 bAssignment, INT8 bParam );

// is this area maxed out on militia?
BOOLEAN IsMilitiaTrainableFromSoldiersSectorMaxed( TacticalActor *pSoldier, INT8 iMilitiaType );

// function where we actually set someone's assignment so we can trap certain situations
void ChangeSoldiersAssignment( TacticalActor *pSoldier, INT8 bAssignment );

void UnEscortEPC( TacticalActor *pSoldier );

TacticalActor *AnyDoctorWhoCanHealThisPatient( TacticalActor *pPatient, BOOLEAN fThisHour );

// HEADROCK HAM B2.8: A set of functions to synchronize sleeping periods of trainers and trainees
BOOLEAN SetTrainerSleepWhenTraineesSleep( TacticalActor *pTrainee);
BOOLEAN SetTraineesSleepWhenTrainerSleeps( TacticalActor *pTrainer );
BOOLEAN SetTrainerWakeWhenTraineesWake( TacticalActor *pTrainee );
BOOLEAN SetTraineesWakeWhenTrainerWakes( TacticalActor *pTrainer );
void HandleTrainingSleepSynchronize( TacticalActor *pSoldier );
void HandleTrainingWakeSynchronize( TacticalActor *pSoldier );
BOOLEAN FindAnyAwakeTrainers( TacticalActor *pTrainee );
BOOLEAN FindAnyAwakeTrainees( TacticalActor *pTrainer );

// HEADROCK HAM 3.6: Functions for testing and reporting reasons why character can't train here.
BOOLEAN CanCharacterTrainMilitiaWithErrorReport( TacticalActor *pSoldier );
// The checks CanCharacterTrainMilitiaWithErrorReport makes, in its order,
// without its boxes (S2e: the co-op server sends the reason).
enum
{
	MILITIA_TRAINING_ALLOWED = 0,
	MILITIA_TRAINING_REFUSED_ENEMIES,		// New113HAMMessage[5]
	MILITIA_TRAINING_REFUSED_NO_VOLUNTEERS,	// szSMilitiaResourceText[4]
	MILITIA_TRAINING_REFUSED_NO_GUNS,		// szSMilitiaResourceText[5]
	MILITIA_TRAINING_REFUSED_LEADERSHIP,	// New113HAMMessage[6] with the merc's name
	MILITIA_TRAINING_REFUSED_LOYALTY,		// zMarksMapScreenText[20]
	MILITIA_TRAINING_REFUSED_FULL,			// zMarksMapScreenText[21] with the town, or the SAM site's sector
	MILITIA_TRAINING_REFUSED_TRAINERS,		// gzLateLocalizedString[47] with the trainers the sector allows
};
// pubTrainersAllowed (may be NULL) gets the sector's trainer slots for the last.
UINT8 MilitiaTrainingRefusal( TacticalActor *pSoldier, UINT8 *pubTrainersAllowed );
// HEADROCK HAM 3.6: Function for testing and reporting reasons why character can't staff a facility.
BOOLEAN CanCharacterFacilityWithErrorReport( TacticalActor *pSoldier, UINT8 ubFacilityType, UINT8 ubAssignmentType );
void HandleInterfaceMessageForCostOfOperatingFacility( TacticalActor *pSoldier, UINT8 ubAssignmentType );
void PayFacilityCostsYesNoBoxCallback( UINT8 bExitValue );
void FacilityStaffingRejected( void );
void ResetFacilityStaffingPromptContext( void );
void ResetAllExpensiveFacilityAssignments();
BOOLEAN IsOutstandingFacilityDebtWithErrorReport();
extern INT8 gubFacilityInSubmenu;
extern UINT8 gubFacilityLineForSubmenu;

// SANDRO - function to award record points for militia training
void RecordNumMilitiaTrainedForMercs( INT16 sX, INT16 sY, INT8 sZ, UINT8 ubMilitiaTrained );

// anv: decrease town loyalty hits
UINT32 HandlePropagandaBlockingBadNewsInTown( INT8 bTownId, UINT32 uiLoyaltyDecrease );

void HandleGatheringInformationBySoldier( TacticalActor* pSoldier );

BOOLEAN MercStaffsMilitaryHQ();

BOOLEAN MakeSureMedKitIsInHand( TacticalActor *pSoldier, bool bAllow1stAidKit = false);

UINT8 CalcSoldierNeedForSleep( TacticalActor *pSoldier );

// Flugente: administration assignment
FLOAT GetAdministrationPercentage( INT16 sX, INT16 sY );

// What stock's menu checks for its lines, for the co-op server, which works the same
// lines out for the players (Ja2/DedicatedCoopAssignments.cpp).
BOOLEAN BasicCanCharacterAssignment( TacticalActor *pSoldier, BOOLEAN fNotInCombat );
BOOLEAN BasicCanCharacterFacility( TacticalActor *pSoldier );
BOOLEAN CanCharacterBeTrainedByOther( TacticalActor *pSoldier );
BOOLEAN CanCharacterSpreadPropaganda( TacticalActor *pSoldier );
BOOLEAN CanCharacterGatherInformation( TacticalActor *pSoldier );
BOOLEAN CanCharacterRepairVehicle( TacticalActor *pSoldier, INT32 iVehicleId );
BOOLEAN CanCharacterRepairRobot( TacticalActor *pSoldier );
BOOLEAN CanSoldierRepairSAM( TacticalActor *pSoldier );
BOOLEAN IsTheSAMSiteInSectorRepairable( INT16 sSectorX, INT16 sSectorY, INT16 sSectorZ );
BOOLEAN IsRobotInThisSector( INT16 sSectorX, INT16 sSectorY, INT8 bSectorZ );
UINT16 GetNumberofAdministratableMercs( INT16 sX, INT16 sY );
UINT8 GetNumberThatCanBeDoctored( TacticalActor *pDoctor, BOOLEAN fThisHour, BOOLEAN fSkipKitCheck, BOOLEAN fSkipSkillCheck, BOOLEAN fCheckForSurgery );
BOOLEAN MakeSureToolKitIsInHand( TacticalActor *pSoldier );
void MakeSoldierKnownAsMercInPrison( TacticalActor *pSoldier, INT16 sMapX, INT16 sMapY );
// Stock's question whether to operate before the merc doctors, or lies down as a patient,
// and what follows from the button (1 with a blood bag, MSG_BOX_RETURN_YES without).
void AskAboutSurgery( TacticalActor *pSoldier, BOOLEAN fAsPatient );
void AnswerAboutSurgery( UINT8 ubExitValue, BOOLEAN fAsPatient );

#endif
