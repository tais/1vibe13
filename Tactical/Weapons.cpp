#include "DedicatedCoopAttack.h"
#include "TacticalActorBattleSounds.h"
#include "TacticalActorDamageResolution.h"
	#include "CampaignApplicationPolicy.h"
	#include "TacticalActor.h"
	#include "TacticalActorPendingActionTypes.h"
	#include "Grid Direction.h"
	#include "Disease.h"
	#include "Soldier Stat Types.h"
#include "Soldier Profile Constants.h"
#include "TacticalActorSkills.h"
#include "TacticalActorStateFlags.h"
#include "TacticalActorOrientation.h"
#include "TacticalActorWeaponHandling.h"
#include "TacticalActorLighting.h"
#include "TacticalActorMobility.h"
#include "TacticalActorEquipment.h"
#include "TacticalActorRobotics.h"
#include "TacticalActorRecovery.h"
#include "TacticalActorSpotting.h"
#include "TacticalActorRangedActions.h"
#include "TacticalActorVisibility.h"
#include <Engine/Adapters/Legacy/LegacyXmlDocument.h>
#include "TacticalActorModifiers.h"
#include "TacticalActorConditions.h"
#include "TacticalActorCovertOps.h"
#include "SoldierRepository.h"
#include "TacticalWorldAdapter.h"

	#include "sgp.h"
	#include "Overhead Types.h"
	#include "Sound Control.h"
	#include "Overhead.h"
	#include "Event Pump.h"
	#include "Weapons.h"
	#include "Animation Control.h"
	#include "Handle UI.h"
	#include "Isometric Utils.h"
	#include "worldman.h"
	#include "math.h"
	#include "Points.h"
	#include "ai.h"
	#include "LOS.h"
	#include "renderworld.h"
	#include "opplist.h"
	#include "Interface.h"
	#include "message.h"
	#include "Campaign.h"
	#include "Items.h"
	#include "Text.h"
	#include "Soldier Profile.h"
	#include "Tile Animation.h"
	#include "Dialogue Control.h"
	#include "SkillCheck.h"
	#include "Render Fun.h"
	#include "Explosion Control.h"
	#include "strategicmap.h"
	#include "physics.h"
	#include "random.h"
	#include "Vehicles.h"
	#include "Bullets.h"
	#include "Morale.h"
	#include "Meanwhile.h"
	#include "GameSettings.h"
	#include "GameContext.h"
	#include "SaveLoadMap.h"
	#include "Debug Control.h"
	#include "expat.h"
	#include "XML.h"
	#include "Soldier macros.h"
	#include "SmokeEffects.h"
	#include "lighting.h"
	#include "Auto Resolve.h"
	#include "Soldier Functions.h" // added by SANDRO
	#include "Simulation Command Legacy.h"
	#include "Simulation Commands.h"
	#include "Drugs And Alcohol.h" // HEADROCK HAM 4: Get drunk level
	#include "Campaign Types.h"	// added by Flugente
	#include "CampaignStats.h"	// added by Flugente
	#include "environment.h"	// added by silversurfer
	// sevenfm
	#include "Buildings.h"		// SameBuilding
#include "connect.h"
// anv: for taunts on miss
#include "Civ Quotes.h"
#include "GameInitOptionsScreen.h"


//forward declarations of common classes to eliminate includes
class OBJECTTYPE;
class TacticalActor;


// sevenfm: this global variable is needed to correctly set default number of bullets for autofire
extern BOOLEAN gfAutofireInitBulletNum;

extern SECTOR_EXT_DATA	SectorExternalData[256][4];	// added by Flugente

// HEADROCK HAM B1: Externalized both values to INI
//#define MINCHANCETOHIT          1
//#define MAXCHANCETOHIT          99

#define NORMAL_RANGE            90      // # world units considered an 'avg' shot
#define MIN_SCOPE_RANGE         60     // # world units after which scope's useful

#define MIN_TANK_RANGE         120      // range at which tank starts really having trouble aiming

// percent reduction in sight range per point of aiming
#define SNIPERSCOPE_AIM_BONUS   20
// bonus to hit with working laser scope
#define LASERSCOPE_BONUS				20
// percent reduction in sight range per point of aiming
#define REFLEXSCOPE_AIM_BONUS   10

#define MANDATORY_WEAPON_DELAY		1200
#define NO_WEAPON_SOUND						0

#define HEAD_DAMAGE_ADJUSTMENT( x ) ((x * 3) / 2)
#define LEGS_DAMAGE_ADJUSTMENT( x ) (x / 2)

#define CRITICAL_HIT_THRESHOLD 30

#define HTH_MODE_PUNCH 1
#define HTH_MODE_STAB 2
#define HTH_MODE_STEAL 3

extern void TeamChangesSides( UINT8 ubTeam, INT8 bSide );

extern BOOLEAN	gfNextFireJam;

BOOLEAN WillExplosiveWeaponFail( TacticalActor *pSoldier, OBJECTTYPE *pObj );

// sevenfm NWSS names for calibers
char NWSSCaliber[MAXITEMS][255];

// Flugente: this function calls UseGun and handles the firing of several shots at once
BOOLEAN UseGunWrapper( TacticalActor *pSoldier, INT32 sTargetGridNo );
BOOLEAN UseGun( TacticalActor *pSoldier , INT32 sTargetGridNo );
BOOLEAN UseGunNCTH( TacticalActor *pSoldier , INT32 sTargetGridNo );
BOOLEAN UseBlade( TacticalActor *pSoldier , INT32 sTargetGridNo );
BOOLEAN UseThrown( TacticalActor *pSoldier , INT32 sTargetGridNo );

// Flugente: this function calls UseLauncher and handles the firing of several shots at once
BOOLEAN UseLauncherWrapper( TacticalActor *pSoldier, INT32 sTargetGridNo );
BOOLEAN UseLauncher( TacticalActor *pSoldier , INT32 sTargetGridNo );

// new subroutines for NCTH calculation
FLOAT CalcNewChanceToHitBaseAttributeBonus(TacticalActor *pSoldier);
FLOAT CalcNewChanceToHitBaseEffectBonus(TacticalActor *pSoldier);
FLOAT CalcNewChanceToHitBaseWeaponBonus(TacticalActor *pSoldier, INT32 sGridNo, INT16 ubAimTime, FLOAT fGunBaseDifficulty, UINT8 stance);
FLOAT CalcNewChanceToHitBaseSpecialBonus(TacticalActor *pSoldier);
FLOAT CalcNewChanceToHitBaseTargetBonus(TacticalActor *pSoldier, TacticalActor *pTarget, INT32 sGridNo, INT32 iRange, UINT8 ubAimPos, BOOLEAN fCantSeeTarget);
FLOAT CalcNewChanceToHitAimAttributeBonus(TacticalActor *pSoldier);
FLOAT CalcNewChanceToHitAimEffectBonus(TacticalActor *pSoldier);
FLOAT CalcNewChanceToHitAimWeaponBonus(TacticalActor *pSoldier, INT32 sGridNo, INT16 ubAimTime, FLOAT fGunAimDifficulty, UINT8 stance);
FLOAT CalcNewChanceToHitAimSpecialBonus(TacticalActor *pSoldier);
FLOAT CalcNewChanceToHitAimTargetBonus(TacticalActor *pSoldier, TacticalActor *pTarget, INT32 sGridNo, INT32 iRange, UINT8 ubAimPos, BOOLEAN fCantSeeTarget);
FLOAT CalcNewChanceToHitAimTraitBonus(TacticalActor *pSoldier, FLOAT fAimCap, FLOAT fDifference, INT32 sGridNo, INT16 ubAimTime, FLOAT fScopeMagFactor, UINT32 uiBestScopeRange);

INT32 HTHImpact( TacticalActor * pSoldier, TacticalActor * pTarget, INT32 iHitBy, BOOLEAN fBladeAttack );

BOOLEAN gfNextShotKills = FALSE;
BOOLEAN gfReportHitChances = FALSE;

// HEADROCK HAM B2.5:Using this boolean to tell the CTH formula that it is being called by UseGun(), rather than
// by other functions. This is mostly to assist the new Tracer Fire system...
BOOLEAN fCalculateCTHDuringGunfire = FALSE;

//GLOBALS

// TODO: Move strings to extern file


#define PISTOL( ammo, update, impact, rt, rof, burstrof, burstpenal, deadl, acc, clip, range, av, hv, sd, bsd)		{ HANDGUNCLASS, GUN_PISTOL,		ammo,				rt,								rof, burstrof, burstpenal, update, (UINT8) (impact), deadl, acc, clip, range, 200, av, hv, sd, bsd, S_RELOAD_PISTOL, S_LNL_PISTOL }
#define M_PISTOL( ammo, update, impact, rt, rof, burstrof, burstpenal, deadl, acc, clip, range, av, hv, sd, bsd)	{ HANDGUNCLASS, GUN_M_PISTOL,	ammo,				rt,								rof, burstrof, burstpenal, update, (UINT8) (impact), deadl, acc, clip, range, 200, av, hv, sd, bsd, S_RELOAD_PISTOL, S_LNL_PISTOL }
#define SMG( ammo, update, impact, rt, rof, burstrof, burstpenal, deadl, acc, clip, range, av, hv, sd, bsd )			{ SMGCLASS,			GUN_SMG,			ammo,				rt,								rof, burstrof, burstpenal, update, (UINT8) (impact), deadl, acc, clip, range, 200, av, hv, sd, bsd, S_RELOAD_SMG, S_LNL_SMG }
#define SN_RIFLE( ammo, update, impact, rt, rof, burstrof, deadl, acc, clip, range, av, hv, sd, bsd )							{ RIFLECLASS,		GUN_SN_RIFLE,	ammo,				rt,								rof, burstrof, 0,					 update, (UINT8) (impact), deadl, acc, clip, range, 200, av, hv, sd, bsd, S_RELOAD_RIFLE, S_LNL_RIFLE }
#define RIFLE( ammo, update, impact, rt, rof, burstrof, deadl, acc, clip, range, av, hv, sd, bsd )								{ RIFLECLASS,		GUN_RIFLE,		ammo,				rt,								rof, burstrof, 0,					 update, (UINT8) (impact), deadl, acc, clip, range, 200, av, hv, sd, bsd, S_RELOAD_RIFLE, S_LNL_RIFLE }
#define ASRIFLE( ammo, update, impact, rt, rof, burstrof, burstpenal, deadl, acc, clip, range, av, hv, sd, bsd )	{ RIFLECLASS,		GUN_AS_RIFLE,	ammo,				rt,								rof, burstrof, burstpenal, update, (UINT8) (impact), deadl, acc, clip, range, 200, av, hv, sd, bsd, S_RELOAD_RIFLE, S_LNL_RIFLE }
#define SHOTGUN( ammo, update, impact, rt, rof, burstrof, burstpenal, deadl, acc, clip, range, av, hv, sd, bsd )	{ SHOTGUNCLASS,	GUN_SHOTGUN,	ammo,				rt,								rof, burstrof, burstpenal, update, (UINT8) (impact), deadl, acc, clip, range, 200, av, hv, sd, bsd, S_RELOAD_SHOTGUN, S_LNL_SHOTGUN }
#define LMG( ammo, update, impact, rt, rof, burstrof, burstpenal, deadl, acc, clip, range, av, hv, sd, bsd )			{ MGCLASS,			GUN_LMG,			ammo,				rt,								rof, burstrof, burstpenal, update, (UINT8) (impact), deadl, acc, clip, range, 200, av, hv, sd, bsd, S_RELOAD_LMG, S_LNL_LMG }
#define BLADE( impact, rof, deadl, range, av, sd )																																{ KNIFECLASS,		NOT_GUN,			0,					APBPConstants[AP_READY_KNIFE],		rof, 0,				 0,					 0,			 (UINT8) (impact), deadl, 0,	 0,		 range, 200, av, 0,  sd, NO_WEAPON_SOUND, NO_WEAPON_SOUND, NO_WEAPON_SOUND }
#define THROWINGBLADE( impact, rof, deadl, range, av, sd )																												{ KNIFECLASS,		NOT_GUN,			0,					APBPConstants[AP_READY_KNIFE],		rof, 0,				 0,					 0,			 (UINT8) (impact), deadl, 0,	 0,		 range, 200, av, 0,  sd, NO_WEAPON_SOUND, NO_WEAPON_SOUND, NO_WEAPON_SOUND }
#define PUNCHWEAPON( impact, rof, deadl, av, sd )																																	{ KNIFECLASS,		NOT_GUN,			0,					0,								rof, 0,				 0,					 0,			 (UINT8) (impact), deadl, 0,	 0,		 10,		200, av, 0,  sd, NO_WEAPON_SOUND, NO_WEAPON_SOUND, NO_WEAPON_SOUND }
#define LAUNCHER( update, rt, rof, deadl, acc, range, av, hv, sd)																									{ RIFLECLASS,		NOT_GUN,			NOAMMO,			rt,								rof, 0,				 0,					 update, 1,								 deadl, acc, 0,		 range, 200, av, hv, sd, NO_WEAPON_SOUND, NO_WEAPON_SOUND, NO_WEAPON_SOUND }
#define LAW( update, rt, rof, deadl, acc, range, av, hv, sd)																											{ RIFLECLASS,		NOT_GUN,			NOAMMO,			rt,								rof, 0,				 0,					 update, 80,							 deadl, acc, 1,		 range, 200, av, hv, sd, NO_WEAPON_SOUND, NO_WEAPON_SOUND, NO_WEAPON_SOUND }
#define CANNON( update, rt, rof, deadl, acc, range, av, hv, sd)																										{ RIFLECLASS,		NOT_GUN,			NOAMMO,			rt,								rof, 0,				 0,					 update, 80,							 deadl, acc, 1,		 range, 200, av, hv, sd, NO_WEAPON_SOUND, NO_WEAPON_SOUND, NO_WEAPON_SOUND }
#define MONSTSPIT( impact, rof, deadl, clip, range, av, hv, sd)																										{ MONSTERCLASS, NOT_GUN,			AMMOMONST,	APBPConstants[AP_READY_KNIFE],		rof, 0,				 0,					 250,		 (UINT8) (impact), deadl, 0,	 clip, range, 200, av, hv, sd, NO_WEAPON_SOUND, NO_WEAPON_SOUND, NO_WEAPON_SOUND }

// ranges are in world units, calculated by:
// 100 + real-range-in-metres/10
// then I scaled them down... I forget how much by!

// Accuracy is based on probability of shot being within 10cm of bullseye target on chest at 25m
// from Compendium of Modern Firearms (Edge of the Sword Vol 1)

// JA2 GOLD: reduced pistol ready time to 0, tweaked sniper rifle values and G11 range
WEAPONTYPE Weapon[ MAXITEMS ];

// MADD MARKER

MAGTYPE Magazine[MAXITEMS+1];

ARMOURTYPE Armour[MAXITEMS+1];

EXPLOSIVETYPE Explosive[MAXITEMS+1];


CHAR8 gzBurstSndStrings[MAXITEMS*2][128];

AMMOTYPE AmmoTypes[MAXITEMS];

// the amount of momentum reduction for the head, torso, and legs
// used to determine whether the bullet will go through someone
UINT8 BodyImpactReduction[5] = { 0, 15, 30, 23, 0 };

bool gbForceWeaponNotReady = false;
bool gbForceWeaponReady = false;


enum
{
	WEAPON_ELEMENT_NONE = 0,
	WEAPON_ELEMENT_WEAPONLIST,
	WEAPON_ELEMENT_WEAPON,
	WEAPON_ELEMENT_WEAPON_PROPERY,
}
typedef WEP_PARSE_STAGE;

struct
{
	WEP_PARSE_STAGE	curElement;

	CHAR8			szCharData[MAX_CHAR_DATA_LENGTH+1];
	WEAPONTYPE		curWeapon;
	WEAPONTYPE *	curWeaponList;
	UINT32			maxWeapons;

	UINT32			currentDepth;
	UINT32			maxReadDepth;
}
typedef weaponParseData;

// for compliation reasons, this may not be a part of weaponParseData
std::vector<UINT8> barrelconfigurationvector;

static void XMLCALL
weaponStartElementHandle(void *userData, const XML_Char *name, const XML_Char **atts)
{
	weaponParseData * pData = (weaponParseData *)userData;

	if(pData->currentDepth <= pData->maxReadDepth) //are we reading this element?
	{
		if(strcmp(name, "WEAPONLIST") == 0 && pData->curElement == WEAPON_ELEMENT_NONE)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPONLIST;

			memset(pData->curWeaponList,0,sizeof(WEAPONTYPE)*pData->maxWeapons);

			pData->maxReadDepth++; //we are not skipping this element
		}
		else if(strcmp(name, "WEAPON") == 0 && pData->curElement == WEAPON_ELEMENT_WEAPONLIST)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;

			memset(&pData->curWeapon,0,sizeof(WEAPONTYPE));

			pData->maxReadDepth++; //we are not skipping this element
		}
		else if(pData->curElement == WEAPON_ELEMENT_WEAPON &&
				(strcmp(name, "uiIndex") == 0 ||
				strcmp(name, "szWeaponName") == 0 ||
				strcmp(name, "ubWeaponClass") == 0 ||
				strcmp(name, "ubWeaponType") == 0 ||
				strcmp(name, "ubCalibre") == 0 ||
				strcmp(name, "ubReadyTime") == 0 ||
				strcmp(name, "ubShotsPer4Turns") == 0 ||
				strcmp(name, "ubShotsPerBurst") == 0 ||
				strcmp(name, "ubBurstPenalty") == 0 ||
				strcmp(name, "ubBulletSpeed") == 0 ||
				strcmp(name, "ubImpact") == 0 ||
				strcmp(name, "ubDeadliness") == 0 ||
				strcmp(name, "bAccuracy") == 0 ||
				strcmp(name, "nAccuracy") == 0 ||
				strcmp(name, "ubMagSize") == 0 ||
				strcmp(name, "usRange")	 == 0 ||
				strcmp(name, "usReloadDelay") == 0 ||
				strcmp(name, "ubAttackVolume") == 0 ||
				strcmp(name, "ubHitVolume") == 0 ||
				strcmp(name, "sSound") == 0 ||
				strcmp(name, "sBurstSound") == 0 ||
				strcmp(name, "sSilencedBurstSound") == 0 ||
				strcmp(name, "sReloadSound") == 0 ||
				strcmp(name, "sLocknLoadSound") == 0 ||
				strcmp(name, "bBurstAP") == 0 ||
				strcmp(name, "bAutofireShotsPerFiveAP") == 0 ||
				strcmp(name, "APsToReload") == 0 ||
				strcmp(name, "SwapClips") == 0 ||
				strcmp(name, "AutoPenalty") == 0 ||
				strcmp(name, "NoSemiAuto") == 0 ||
				strcmp(name, "EasyUnjam") == 0 ||
				strcmp(name, "MaxDistForMessyDeath") == 0 ||
				strcmp(name, "SilencedSound") == 0 || // Lesh: add new field (OR operand)
                strcmp(name, "BurstAniDelay") == 0 || // Lesh: add new field (field itself)
				strcmp(name, "APsToReloadManually") == 0 ||
				strcmp(name, "ManualReloadSound") == 0 ||
				strcmp(name, "ubAimLevels") == 0  ||// HEADROCK HAM 4: Allowed aiming levels for this gun.
				strcmp(name, "bRecoilX") == 0 || // HEADROCK HAM 4:
				strcmp(name, "bRecoilY") == 0 || // HEADROCK HAM 4:
				strcmp(name, "ubRecoilDelay") == 0 || // HEADROCK HAM 4:
				strcmp(name, "Handling") == 0 || // CHRISL HAM 4
				strcmp(name, "usOverheatingJamThreshold") == 0 || // Flugente
				strcmp(name, "usOverheatingDamageThreshold") == 0 || // Flugente
				strcmp(name, "usOverheatingSingleShotTemperature") == 0 || // Flugente
				strcmp(name, "HeavyGun") == 0 || // SANDRO - cannot be shouldered while standing
				strcmp(name, "fBurstOnlyByFanTheHammer" ) == 0 ||
				strcmp(name, "BarrelConfiguration" ) == 0 ||
				strcmp(name, "ubNWSSCase") == 0 ||
				strcmp(name, "ubNWSSLast") == 0 ||
				strcmp(name, "szNWSSSound") == 0))
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON_PROPERY;

			pData->maxReadDepth++; //we are not skipping this element
		}

		pData->szCharData[0] = '\0';
	}

	pData->currentDepth++;

}

static void XMLCALL
weaponCharacterDataHandle(void *userData, const XML_Char *str, int len)
{
	weaponParseData * pData = (weaponParseData *)userData;

	if( (pData->currentDepth <= pData->maxReadDepth) &&
		(strlen(pData->szCharData) < MAX_CHAR_DATA_LENGTH)
	  ){
		strncat(pData->szCharData,str,__min((unsigned int)len,MAX_CHAR_DATA_LENGTH-strlen(pData->szCharData)));
	}
}


static void XMLCALL
weaponEndElementHandle(void *userData, const XML_Char *name)
{
	weaponParseData * pData = (weaponParseData *)userData;

	if(pData->currentDepth <= pData->maxReadDepth) //we're at the end of an element that we've been reading
	{
		if(strcmp(name, "WEAPONLIST") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_NONE;
		}
		else if(strcmp(name, "WEAPON") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPONLIST;

			if(pData->curWeapon.uiIndex < pData->maxWeapons)
			{
				pData->curWeaponList[pData->curWeapon.uiIndex] = pData->curWeapon; //write the weapon into the table

				if ( !barrelconfigurationvector.empty() )
				{
					for ( std::vector<UINT8>::iterator it = barrelconfigurationvector.begin(), itend = barrelconfigurationvector.end(); it != itend; ++it )
					{
						pData->curWeaponList[pData->curWeapon.uiIndex].barrelconfigurations.push_back( (*it) );
					}

					barrelconfigurationvector.clear();
				}
				// if no configuration is set, assume one barrel is possible
				else
				{
					pData->curWeaponList[pData->curWeapon.uiIndex].barrelconfigurations.push_back( 1 );
				}
			}
		}
		else if(strcmp(name, "uiIndex") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.uiIndex = atol(pData->szCharData);
		}
		else if(strcmp(name, "szWeaponName") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;

			if(MAX_WEAPON_NAME_LENGTH >= strlen(pData->szCharData))
				strcpy(pData->curWeapon.szWeaponName,pData->szCharData);
			else
			{
				strncpy(pData->curWeapon.szWeaponName,pData->szCharData,MAX_WEAPON_NAME_LENGTH);
				pData->curWeapon.szWeaponName[MAX_WEAPON_NAME_LENGTH] = '\0';
			}
		}
		else if(strcmp(name, "ubWeaponClass") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.ubWeaponClass = (UINT8) atol(pData->szCharData);
		}
		else if(strcmp(name, "ubWeaponType") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.ubWeaponType = (UINT8) atol(pData->szCharData);
		}
		else if(strcmp(name, "ubCalibre") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.ubCalibre = (UINT8) atol(pData->szCharData);
		}
		else if(strcmp(name, "ubReadyTime") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.ubReadyTime = (UINT8) atol(pData->szCharData);
			pData->curWeapon.ubReadyTime = (UINT8)DynamicAdjustAPConstants(pData->curWeapon.ubReadyTime, pData->curWeapon.ubReadyTime);
		}
		else if(strcmp(name, "ubShotsPer4Turns") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.ubShotsPer4Turns = (FLOAT) atof(pData->szCharData);
		}
		else if(strcmp(name, "ubShotsPerBurst") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.ubShotsPerBurst = (UINT8) atol(pData->szCharData);
		}
		else if(strcmp(name, "ubBurstPenalty") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.ubBurstPenalty = (UINT8) atol(pData->szCharData);
		}
		else if(strcmp(name, "ubBulletSpeed") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.ubBulletSpeed = (UINT8) atol(pData->szCharData);
		}
		else if(strcmp(name, "ubImpact") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.ubImpact = (UINT8) atol(pData->szCharData);
		}
		else if(strcmp(name, "ubDeadliness") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.ubDeadliness = (UINT8) atol(pData->szCharData);
		}
		else if(strcmp(name, "bAccuracy") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.bAccuracy = (INT8) atol(pData->szCharData);
		}
		else if(strcmp(name, "nAccuracy") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.nAccuracy = (INT8) atol(pData->szCharData);
		}
		else if(strcmp(name, "ubMagSize") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.ubMagSize = (UINT16) atol(pData->szCharData);
		}
		else if(strcmp(name, "usRange")	 == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.usRange = (UINT16) atol(pData->szCharData);
		}
		else if(strcmp(name, "usReloadDelay") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.usReloadDelay = (UINT16) atol(pData->szCharData);
		}
		else if(strcmp(name, "ubAttackVolume") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.ubAttackVolume = (UINT8) atol(pData->szCharData);
		}
		else if(strcmp(name, "ubHitVolume") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.ubHitVolume = (UINT8) atol(pData->szCharData);
		}
		else if(strcmp(name, "sSound") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.sSound = (UINT16) atol(pData->szCharData);
		}
		else if(strcmp(name, "sBurstSound") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.sBurstSound = (UINT16) atol(pData->szCharData);
		}
		else if(strcmp(name, "sSilencedBurstSound") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.sSilencedBurstSound = (UINT16) atol(pData->szCharData);
		}
		else if(strcmp(name, "sReloadSound") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.sReloadSound = (UINT16) atol(pData->szCharData);
		}
		else if(strcmp(name, "sLocknLoadSound") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.sLocknLoadSound = (UINT16) atol(pData->szCharData);
		}
		else if(strcmp(name, "bBurstAP") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.bBurstAP = (UINT8) atol(pData->szCharData);
			pData->curWeapon.bBurstAP = (UINT8)DynamicAdjustAPConstants(pData->curWeapon.bBurstAP, pData->curWeapon.bBurstAP);
		}
		else if(strcmp(name, "bAutofireShotsPerFiveAP") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.bAutofireShotsPerFiveAP = (UINT8) atol(pData->szCharData);
		}
		else if(strcmp(name, "APsToReload") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.APsToReload = (UINT8) atol(pData->szCharData);
			pData->curWeapon.APsToReload = (UINT8)DynamicAdjustAPConstants(pData->curWeapon.APsToReload, pData->curWeapon.APsToReload);
		}
		else if(strcmp(name, "SilencedSound") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.silencedSound = (UINT16) atol(pData->szCharData);
		}
		else if(strcmp(name, "SwapClips") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.swapClips = (BOOLEAN) atol(pData->szCharData);
		}
		else if(strcmp(name, "MaxDistForMessyDeath") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.maxdistformessydeath = (UINT8) atol(pData->szCharData);
		}
		else if(strcmp(name, "AutoPenalty") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.AutoPenalty = (UINT8) atol(pData->szCharData);
		}
		else if(strcmp(name, "NoSemiAuto") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.NoSemiAuto = (BOOLEAN) atol(pData->szCharData);
		}
        // Lesh: xmlreader must handle new field
   		else if(strcmp(name, "BurstAniDelay") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
            pData->curWeapon.sAniDelay = (INT16) atol(pData->szCharData);
		}
        // Lesh: end
   		else if(strcmp(name, "APsToReloadManually") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
            pData->curWeapon.APsToReloadManually = (UINT8) atol(pData->szCharData);
			pData->curWeapon.APsToReloadManually = (UINT8)DynamicAdjustAPConstants(pData->curWeapon.APsToReloadManually, pData->curWeapon.APsToReloadManually);
		}
   		else if(strcmp(name, "ManualReloadSound") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
            pData->curWeapon.ManualReloadSound = (UINT16) atol(pData->szCharData);
		}
   		else if(strcmp(name, "EasyUnjam") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.EasyUnjam = (BOOLEAN) atol(pData->szCharData);
		}
		else if(strcmp(name, "ubAimLevels") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.ubAimLevels = (UINT8) atol(pData->szCharData);
		}
		else if(strcmp(name, "bRecoilX") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.bRecoilX = (FLOAT) atof(pData->szCharData);
		}
		else if(strcmp(name, "bRecoilY") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.bRecoilY = (FLOAT) atof(pData->szCharData);
		}
		else if(strcmp(name, "ubRecoilDelay") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.ubRecoilDelay = (INT8) atol(pData->szCharData);
		}
		else if(strcmp(name, "Handling") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.ubHandling = (UINT8) atol(pData->szCharData);
		}
		else if(strcmp(name, "usOverheatingJamThreshold") == 0)			// Flugente FTW 1
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.usOverheatingJamThreshold = (FLOAT) atof(pData->szCharData);
		}
		else if(strcmp(name, "usOverheatingDamageThreshold") == 0)			// Flugente FTW 1
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.usOverheatingDamageThreshold = (FLOAT) atof(pData->szCharData);
		}
		else if(strcmp(name, "usOverheatingSingleShotTemperature") == 0)			// Flugente FTW 1
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.usOverheatingSingleShotTemperature = (FLOAT) atof(pData->szCharData);
		}
		else if(strcmp(name, "HeavyGun") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.HeavyGun = (BOOLEAN) atof(pData->szCharData);
		}
		else if ( strcmp( name, "fBurstOnlyByFanTheHammer" ) == 0 )
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.fBurstOnlyByFanTheHammer = (BOOLEAN)atof( pData->szCharData );
		}
		else if ( strcmp( name, "BarrelConfiguration" ) == 0 )
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;

			UINT8 barrelmode = (UINT8)atol( pData->szCharData );
			if ( barrelmode )
				barrelconfigurationvector.push_back( barrelmode );
		}
		else if (strcmp(name, "ubNWSSCase") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.ubNWSSCase = (INT8)atol(pData->szCharData);
		}
		else if (strcmp(name, "ubNWSSLast") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;
			pData->curWeapon.ubNWSSLast = (INT8)atol(pData->szCharData);
		}
		else if (strcmp(name, "szNWSSSound") == 0)
		{
			pData->curElement = WEAPON_ELEMENT_WEAPON;

			if (MAX_WEAPON_NAME_LENGTH >= strlen(pData->szCharData))
			{
				strcpy(pData->curWeapon.szNWSSSound, pData->szCharData);
			}
			else
			{
				strncpy(pData->curWeapon.szNWSSSound, pData->szCharData, MAX_WEAPON_NAME_LENGTH);
				pData->curWeapon.szNWSSSound[MAX_WEAPON_NAME_LENGTH] = '\0';
			}
		}
		
		pData->maxReadDepth--;
	}

	pData->currentDepth--;
}




BOOLEAN ReadInWeaponStats(STR fileName)
{
	weaponParseData pData;

	DebugMsg(TOPIC_JA2, DBG_LEVEL_3, "Loading weapons.xml" );

	memset(&pData,0,sizeof(pData));
	pData.curWeaponList = Weapon;
	pData.maxWeapons = MAXITEMS;

	const LegacyXmlCallbacks callbacks{
		&pData, weaponStartElementHandle, weaponEndElementHandle,
		weaponCharacterDataHandle};
	const LegacyXmlResult result =
		ParseLegacyXmlFile(fileName, callbacks);
	if (!result)
	{
		if (result.status != LegacyXmlStatus::NotFound &&
			result.status != LegacyXmlStatus::ReadError)
		{
			const auto message = FormatLegacyXmlFailure(fileName, result);
			LiveMessage(message.data());
		}
		return FALSE;
	}

	return( TRUE );
}

BOOLEAN WriteWeaponStats()
{
	HWFILE		hFile;

	//Debug code; make sure that what we got from the file is the same as what's there
	// Open a new file
	hFile = FileOpen( "TABLEDATA\\Weapons out.xml", FILE_ACCESS_WRITE | FILE_CREATE_ALWAYS, FALSE );
	if ( !hFile )
		return( FALSE );

	{
		UINT32 cnt;

		FilePrintf(hFile,"<WEAPONLIST>\r\n");
		for(cnt = 0;cnt < MAXITEMS; ++cnt)
		{
			CHAR8 * szRemainder = Weapon[cnt].szWeaponName; //the remaining string to be output (for making valid XML)

			FilePrintf(hFile,"\t<WEAPON>\r\n");
			FilePrintf(hFile,"\t\t<uiIndex>%d</uiIndex>\r\n",									cnt);//Weapon[cnt].uiIndex);

			FilePrintf(hFile,"\t\t<szWeaponName>");
			while(szRemainder[0] != '\0')
			{
				UINT32 uiCharLoc = strcspn(szRemainder,"&<>\'\"\0");
				INT8 invChar = szRemainder[uiCharLoc];

				if(uiCharLoc)
				{
					szRemainder[uiCharLoc] = '\0';
					FilePrintf(hFile,"%s",szRemainder);
					szRemainder[uiCharLoc] = invChar;
				}

				szRemainder += uiCharLoc;

				switch(invChar)
				{
					case '&':
						FilePrintf(hFile,"&amp;");
						szRemainder++;
					break;

					case '<':
						FilePrintf(hFile,"&lt;");
						szRemainder++;
					break;

					case '>':
						FilePrintf(hFile,"&gt;");
						szRemainder++;
					break;

					case '\'':
						FilePrintf(hFile,"&apos;");
						szRemainder++;
					break;

					case '\"':
						FilePrintf(hFile,"&quot;");
						szRemainder++;
					break;
				}
			}
			FilePrintf(hFile,"</szWeaponName>\r\n");

			FilePrintf(hFile,"\t\t<ubWeaponClass>%d</ubWeaponClass>\r\n",						Weapon[cnt].ubWeaponClass);
			FilePrintf(hFile,"\t\t<ubWeaponType>%d</ubWeaponType>\r\n",							Weapon[cnt].ubWeaponType);
			FilePrintf(hFile,"\t\t<ubCalibre>%d</ubCalibre>\r\n",								Weapon[cnt].ubCalibre);
			FilePrintf(hFile,"\t\t<ubReadyTime>%d</ubReadyTime>\r\n",							Weapon[cnt].ubReadyTime);
			FilePrintf(hFile,"\t\t<ubShotsPer4Turns>%d</ubShotsPer4Turns>\r\n",					Weapon[cnt].ubShotsPer4Turns);
			FilePrintf(hFile,"\t\t<ubShotsPerBurst>%d</ubShotsPerBurst>\r\n",					Weapon[cnt].ubShotsPerBurst);
			FilePrintf(hFile,"\t\t<ubBurstPenalty>%d</ubBurstPenalty>\r\n",						Weapon[cnt].ubBurstPenalty);
			FilePrintf(hFile,"\t\t<bRecoilX>%d<\bRecoilX>",										Weapon[cnt].bRecoilX);
			FilePrintf(hFile,"\t\t<bRecoilY>%d<\bRecoilY>",										Weapon[cnt].bRecoilY);
			FilePrintf(hFile,"\t\t<ubBulletSpeed>%d</ubBulletSpeed>\r\n",						Weapon[cnt].ubBulletSpeed);
			FilePrintf(hFile,"\t\t<ubImpact>%d</ubImpact>\r\n",									Weapon[cnt].ubImpact);
			FilePrintf(hFile,"\t\t<ubDeadliness>%d</ubDeadliness>\r\n",							Weapon[cnt].ubDeadliness);
			FilePrintf(hFile,"\t\t<bAccuracy>%d</bAccuracy>\r\n",								Weapon[cnt].bAccuracy);
			FilePrintf(hFile,"\t\t<nAccuracy>%d</nAccuracy>\r\n",								Weapon[cnt].nAccuracy);
			FilePrintf(hFile,"\t\t<ubMagSize>%d</ubMagSize>\r\n",								Weapon[cnt].ubMagSize);
			FilePrintf(hFile,"\t\t<usRange>%d</usRange>\r\n",									Weapon[cnt].usRange);
			FilePrintf(hFile,"\t\t<usReloadDelay>%d</usReloadDelay>\r\n",						Weapon[cnt].usReloadDelay);
			FilePrintf(hFile,"\t\t<BurstAniDelay>%d</BurstAniDelay>\r\n",						Weapon[cnt].sAniDelay);
			FilePrintf(hFile,"\t\t<ubAttackVolume>%d</ubAttackVolume>\r\n",						Weapon[cnt].ubAttackVolume);
			FilePrintf(hFile,"\t\t<ubHitVolume>%d</ubHitVolume>\r\n",							Weapon[cnt].ubHitVolume);
			FilePrintf(hFile,"\t\t<sSound>%d</sSound>\r\n",										Weapon[cnt].sSound);
			FilePrintf(hFile,"\t\t<sBurstSound>%d</sBurstSound>\r\n",							Weapon[cnt].sBurstSound);
			FilePrintf(hFile,"\t\t<sSilencedBurstSound>%d</sSilencedBurstSound>\r\n",							Weapon[cnt].sSilencedBurstSound);
			FilePrintf(hFile,"\t\t<sReloadSound>%d</sReloadSound>\r\n",							Weapon[cnt].sReloadSound);
			FilePrintf(hFile,"\t\t<sLocknLoadSound>%d</sLocknLoadSound>\r\n",					Weapon[cnt].sLocknLoadSound);
			FilePrintf(hFile,"\t\t<SilencedSound>%d</SilencedSound>\r\n",						Weapon[cnt].silencedSound  );
			FilePrintf(hFile,"\t\t<bBurstAP>%d</bBurstAP>\r\n",				Weapon[cnt].bBurstAP);
			FilePrintf(hFile,"\t\t<bAutofireShotsPerFiveAP>%d</bAutofireShotsPerFiveAP>\r\n",	Weapon[cnt].bAutofireShotsPerFiveAP);
			FilePrintf(hFile,"\t\t<APsToReload>%d</APsToReload>\r\n",							Weapon[cnt].APsToReload);
			FilePrintf(hFile,"\t\t<SwapClips>%d</SwapClips>\r\n",								Weapon[cnt].swapClips );
			FilePrintf(hFile,"\t\t<MaxDistForMessyDeath>%d</MaxDistForMessyDeath>\r\n",			Weapon[cnt].maxdistformessydeath);
			FilePrintf(hFile,"\t\t<AutoPenalty>%d</AutoPenalty>\r\n",							Weapon[cnt].AutoPenalty);
			FilePrintf(hFile,"\t\t<NoSemiAuto>%d</NoSemiAuto>\r\n",								Weapon[cnt].NoSemiAuto);
			FilePrintf(hFile,"\t\t<ubAimLevels>%d</ubAimLevels>\r\n",							Weapon[cnt].ubAimLevels );
			FilePrintf(hFile,"\t\t<EasyUnjam>%d</EasyUnjam>\r\n",								Weapon[cnt].EasyUnjam);
			FilePrintf(hFile,"\t\t<Handling>%d</Handling>\r\n",									Weapon[cnt].ubHandling);
			FilePrintf(hFile,"\t\t<usOverheatingJamThreshold>%4.2f</usOverheatingJamThreshold>\r\n",			Weapon[cnt].usOverheatingJamThreshold);
			FilePrintf(hFile,"\t\t<usOverheatingDamageThreshold>%4.2f</usOverheatingDamageThreshold>\r\n",			Weapon[cnt].usOverheatingDamageThreshold);
			FilePrintf(hFile,"\t\t<usOverheatingSingleShotTemperature>%4.2f</usOverheatingSingleShotTemperature>\r\n",			Weapon[cnt].usOverheatingSingleShotTemperature);
			FilePrintf(hFile,"\t\t<HeavyGun>%d</HeavyGun>\r\n",									Weapon[cnt].HeavyGun);
			FilePrintf(hFile,"\t\t<fBurstOnlyByFanTheHammer>%d</fBurstOnlyByFanTheHammer>\r\n",	Weapon[cnt].fBurstOnlyByFanTheHammer );
			FilePrintf(hFile, "\t\t<ubNWSSCase>%d</ubNWSSCase>\r\n", Weapon[cnt].ubNWSSCase);
			FilePrintf(hFile, "\t\t<ubNWSSLast>%d</ubNWSSLast>\r\n", Weapon[cnt].ubNWSSLast);
			FilePrintf(hFile, "\t\t<szNWSSSound>%s</szNWSSSound>\r\n", Weapon[cnt].szNWSSSound);

			for ( std::vector<UINT8>::iterator it = Weapon[cnt].barrelconfigurations.begin(), itend = Weapon[cnt].barrelconfigurations.end(); it != itend; ++it )
			{
				FilePrintf( hFile, "\t\t<BarrelConfiguration>%d</BarrelConfiguration>\r\n", (*it) );
			}
			
			FilePrintf(hFile,"\t</WEAPON>\r\n");
		}
		FilePrintf(hFile,"</WEAPONLIST>\r\n");
	}
	FileClose( hFile );

	return( TRUE );
}

UINT16 GunRange( OBJECTTYPE * pObj, TacticalActor * pSoldier ) // SANDRO - added argument
{
	UINT16 rng;

	if ( Item[ pObj->usItem ].usItemClass & IC_WEAPON )
	{
		UINT16 usRange = GetModifiedGunRange(pObj->usItem);

		// Snap: attachment status is factored into the range bonus calculation
		rng = (usRange * GetPercentRangeBonus(pObj))/10000; 
		rng += GetRangeBonus(pObj);

		// SANDRO - STOMP traits
		if ( pSoldier != NULL && Item[ pObj->usItem ].usItemClass & IC_GUN )
		{
			//  Gunslinger bonus range with pistols
			if ((Weapon[ pObj->usItem ].ubWeaponType == GUN_PISTOL || Weapon[ pObj->usItem ].ubWeaponType == GUN_M_PISTOL) &&
				gGameOptions.fNewTraitSystem && HAS_SKILL_TRAIT( pSoldier, GUNSLINGER_NT ) )
			{
				rng += (rng * gSkillTraitValues.ubGSEffectiveRangeBonusPistols * NUM_SKILL_TRAITS( pSoldier, GUNSLINGER_NT ) / 100 );
			}
			// Ranger bonus range with shotguns
			else if ( Weapon[ pObj->usItem ].ubWeaponType == GUN_SHOTGUN &&
				gGameOptions.fNewTraitSystem && HAS_SKILL_TRAIT( pSoldier, RANGER_NT ) )
			{
				rng += (rng * gSkillTraitValues.ubRAEffectiveRangeBonusShotguns * NUM_SKILL_TRAITS( pSoldier, RANGER_NT ) / 100 );
			}
		}

		return rng;
	}
	else
	{
		// return a minimal value of 1 tile
		return( CELL_X_SIZE );
	}
}

INT32 EffectiveArmour( OBJECTTYPE * pObj )
{
	INT32		iValue;

	if (pObj == NULL || Item[pObj->usItem].usItemClass != IC_ARMOUR)
	{
		return( 0 );
	}
	iValue = Armour[ Item[pObj->usItem].ubClassIndex ].ubProtection;
	iValue = iValue * (*pObj)[0]->data.objectStatus * Armour[ Item[pObj->usItem].ubClassIndex ].ubCoverage / 10000;

	for (attachmentList::iterator iter = (*pObj)[0]->attachments.begin(); iter != (*pObj)[0]->attachments.end(); ++iter) {
		if (Item[iter->usItem].usItemClass == IC_ARMOUR && (*iter)[0]->data.objectStatus > 0 && iter->exists())
		{
			INT32 iValue2;

			iValue2 = Armour[ Item[ iter->usItem ].ubClassIndex ].ubProtection;
			iValue2 = iValue2 * (*iter)[0]->data.objectStatus * Armour[ Item[ iter->usItem ].ubClassIndex ].ubCoverage / 10000;

			iValue += iValue2;
		}
	}
	return( max(iValue,0) );
}

//zwwooooo - IoV: Lbe can be bulletproof after adding bulletproof plate into it.(Like CRIAS, MBSS, HSGI WASATCH...)
INT32 EffectiveArmourLBE( OBJECTTYPE * pObj )
{
	INT32		iValue;

	if (pObj == NULL || Item[pObj->usItem].usItemClass != IC_LBEGEAR)
	{
		return( 0 );
	}
	
	iValue = 0;
	
	for (attachmentList::iterator iter = (*pObj)[0]->attachments.begin(); iter != (*pObj)[0]->attachments.end(); ++iter) {
		if (Item[iter->usItem].usItemClass == IC_ARMOUR && (*iter)[0]->data.objectStatus > 0 )
		{
			INT32 iValue2;

			iValue2 = Armour[ Item[ iter->usItem ].ubClassIndex ].ubProtection;
			iValue2 = iValue2 * (*iter)[0]->data.objectStatus * Armour[ Item[ iter->usItem ].ubClassIndex ].ubCoverage / 10000;

			iValue += iValue2;
		}
	}
	return( max(iValue,0) );
}

//zwwooooo - IoV: Lbe can be bulletproof after adding bulletproof plate into it.(Like CRIAS, MBSS, HSGI WASATCH...)
INT32 ExplosiveEffectiveArmourLBE( OBJECTTYPE * pObj )
{
	INT32		iValue;

	if (pObj == NULL || Item[pObj->usItem].usItemClass != IC_LBEGEAR)
	{
		return( 0 );
	}
	
	iValue = 0;
	
	for (attachmentList::iterator iter = (*pObj)[0]->attachments.begin(); iter != (*pObj)[0]->attachments.end(); ++iter) {
		if (Item[iter->usItem].usItemClass == IC_ARMOUR && (*iter)[0]->data.objectStatus > 0 )
		{
			INT32 iValue2;

			iValue2 = Armour[ Item[ iter->usItem ].ubClassIndex ].ubProtection;
			iValue2 *= (*iter)[0]->data.objectStatus * Armour[ Item[ iter->usItem ].ubClassIndex ].ubCoverage / 10000;

			iValue += iValue2;
		}
	}
	return( max(iValue,0) );
}

INT32 ArmourPercent( TacticalActor * pSoldier )
{
	INT32 iVest, iHelmet, iLeg;
	INT32 iDivideValue;

	if (pSoldier->inventory()[VESTPOS].exists() == true)
	{
		iVest = EffectiveArmour( &(pSoldier->inventory()[VESTPOS]) );
		iDivideValue = ( ( Armour[ Item[ SPECTRA_VEST_18 ].ubClassIndex ].ubProtection * Armour[ Item[ SPECTRA_VEST_18 ].ubClassIndex ].ubCoverage ) + ( Armour[ Item[ CERAMIC_PLATES ].ubClassIndex ].ubProtection * Armour[ Item[ CERAMIC_PLATES ].ubClassIndex ].ubCoverage ) );

		// WANNE: Just to be on the save side
		if (iDivideValue > 0)
		{
			// convert to % of best; ignoring bug-treated stuff
			iVest = 6500 * iVest / iDivideValue;
		}
		else
		{
			iVest = 65 * iVest / ( Armour[ Item[ SPECTRA_VEST_18 ].ubClassIndex ].ubProtection + Armour[ Item[ CERAMIC_PLATES ].ubClassIndex ].ubProtection );
		}
	}
	else
	{
		iVest = 0;
	}

	if (pSoldier->inventory()[HELMETPOS].exists() == true)
	{
		iHelmet = EffectiveArmour( &(pSoldier->inventory()[HELMETPOS]) );
		iDivideValue = ( Armour[ Item[ SPECTRA_HELMET_18 ].ubClassIndex ].ubProtection * Armour[ Item[ SPECTRA_HELMET_18 ].ubClassIndex ].ubCoverage );

		// WANNE: Just to be on the save side
		if (iDivideValue > 0)
		{
			// convert to % of best; ignoring bug-treated stuff
			iHelmet = 1500 * iHelmet / iDivideValue;
		}
		else
		{
			iHelmet = 15 * iHelmet / Armour[ Item[ SPECTRA_HELMET_18 ].ubClassIndex ].ubProtection;
		}
	}
	else
	{
		iHelmet = 0;
	}

	if (pSoldier->inventory()[LEGPOS].exists() == true)
	{
		iLeg = EffectiveArmour( &(pSoldier->inventory()[LEGPOS]) );
		iDivideValue = ( Armour[ Item[ SPECTRA_LEGGINGS_18 ].ubClassIndex ].ubProtection * Armour[ Item[ SPECTRA_LEGGINGS_18 ].ubClassIndex ].ubCoverage );

		// WANNE: Just to be on the save side
		if (iDivideValue > 0)
		{
			// convert to % of best; ignoring bug-treated stuff
			iLeg = 2500 * iLeg / iDivideValue;
		}
		else
		{
			iLeg = 25 * iLeg / Armour[ Item[ SPECTRA_LEGGINGS_18 ].ubClassIndex ].ubProtection;
		}
	}
	else
	{
		iLeg = 0;
	}

	//zwwooooo - IoV: Add iVestPack
	INT32 iVestPack;
	if (pSoldier->inventory()[VESTPOCKPOS].exists() == true)
	{
		iVestPack = EffectiveArmourLBE( &(pSoldier->inventory()[VESTPOCKPOS]) );
		iDivideValue = ( ( Armour[ Item[ SPECTRA_VEST_18 ].ubClassIndex ].ubProtection * Armour[ Item[ SPECTRA_VEST_18 ].ubClassIndex ].ubCoverage ) + ( Armour[ Item[ CERAMIC_PLATES ].ubClassIndex ].ubProtection * Armour[ Item[ CERAMIC_PLATES ].ubClassIndex ].ubCoverage ) );

		// WANNE: Just to be on the save side
		if (iDivideValue > 0)
		{
			// convert to % of best; ignoring bug-treated stuff
			iVestPack = 6500 * iVestPack / iDivideValue;
}
		else
		{
			iVestPack = 65 * iVestPack / ( Armour[ Item[ SPECTRA_VEST_18 ].ubClassIndex ].ubProtection + Armour[ Item[ CERAMIC_PLATES ].ubClassIndex ].ubProtection );
		}
	}
	else
	{
		iVestPack = 0;
	}

	//return( (iHelmet + iVest + iLeg) );
	//zwwooooo - IoV: Add iVestPack
	return( (iHelmet + iVest + iLeg + iVestPack) );
}

INT32 ExplosiveEffectiveArmour( OBJECTTYPE * pObj )
{
	INT32		iValue;

	if (pObj == NULL || Item[pObj->usItem].usItemClass != IC_ARMOUR)
	{
		return( 0 );
	}
	iValue = Armour[ Item[pObj->usItem].ubClassIndex ].ubProtection;
	iValue = iValue * (*pObj)[0]->data.objectStatus * Armour[ Item[pObj->usItem].ubClassIndex ].ubCoverage / 10000;
	if (ItemIsFlakJacket(pObj->usItem))
	{
		// increase value for flak jackets!
		iValue *= 3;
	}

	for (attachmentList::iterator iter = (*pObj)[0]->attachments.begin(); iter != (*pObj)[0]->attachments.end(); ++iter) {
		if (Item[iter->usItem].usItemClass == IC_ARMOUR && (*iter)[0]->data.objectStatus > 0 && iter->exists())
		{
			INT32 iValue2;

			iValue2 = Armour[ Item[ iter->usItem ].ubClassIndex ].ubProtection;
			iValue2 *= (*iter)[0]->data.objectStatus * Armour[ Item[ iter->usItem ].ubClassIndex ].ubCoverage / 10000;

			iValue += iValue2;
		}
	}
	return( max(iValue,1) );
}

INT8 ArmourVersusExplosivesPercent( TacticalActor * pSoldier )
{
	// returns the % damage reduction from grenades
	INT32 iVest, iHelmet, iLeg;

	if (pSoldier->inventory()[VESTPOS].exists() == true)
	{
		iVest = ExplosiveEffectiveArmour( &(pSoldier->inventory()[VESTPOS]) );
		// convert to % of best; ignoring bug-treated stuff
		iVest = __min( 65, 6500 * iVest / ( ( Armour[ Item[ SPECTRA_VEST_18 ].ubClassIndex ].ubProtection * Armour[ Item[ SPECTRA_VEST_18 ].ubClassIndex ].ubCoverage ) + ( Armour[ Item[ CERAMIC_PLATES ].ubClassIndex ].ubProtection * Armour[ Item[ CERAMIC_PLATES ].ubClassIndex ].ubCoverage ) ) );
	}
	else
	{
		iVest = 0;
	}

	if (pSoldier->inventory()[HELMETPOS].exists() == true)
	{
		iHelmet = ExplosiveEffectiveArmour( &(pSoldier->inventory()[HELMETPOS]) );
		// convert to % of best; ignoring bug-treated stuff
		iHelmet = __min( 15, 1500 * iHelmet / ( Armour[ Item[ SPECTRA_HELMET_18 ].ubClassIndex ].ubProtection * Armour[ Item[ SPECTRA_HELMET_18 ].ubClassIndex ].ubCoverage ) );
	}
	else
	{
		iHelmet = 0;
	}

	if (pSoldier->inventory()[LEGPOS].exists() == true)
	{
		iLeg = ExplosiveEffectiveArmour( &(pSoldier->inventory()[LEGPOS]) );
		// convert to % of best; ignoring bug-treated stuff
		iLeg = __min( 25, 2500 * iLeg / ( Armour[ Item[ SPECTRA_LEGGINGS_18 ].ubClassIndex ].ubProtection * Armour[ Item[ SPECTRA_LEGGINGS_18 ].ubClassIndex ].ubCoverage ) );
	}
	else
	{
		iLeg = 0;
	}

	//zwwooooo - IoV: Add iVestPack
	INT32 iVestPack;
	if (pSoldier->inventory()[VESTPOCKPOS].exists() == true)
	{
		iVestPack = ExplosiveEffectiveArmourLBE( &(pSoldier->inventory()[VESTPOCKPOS]) );
		// convert to % of best; ignoring bug-treated stuff
		iVestPack = __min( 65, 6500 * iVestPack / ( ( Armour[ Item[ SPECTRA_VEST_18 ].ubClassIndex ].ubProtection * Armour[ Item[ SPECTRA_VEST_18 ].ubClassIndex ].ubCoverage ) + ( Armour[ Item[ CERAMIC_PLATES ].ubClassIndex ].ubProtection * Armour[ Item[ CERAMIC_PLATES ].ubClassIndex ].ubCoverage ) ) );
}
	else
	{
		iVestPack = 0;
	}

	//return( (INT8) (iHelmet + iVest + iLeg) );
	//zwwooooo - IoV: Add iVestPack
	return( (INT8) (iHelmet + iVest + iLeg + iVestPack) );
}

// Flugente: fire resistance
INT16 FireEffectiveArmour( OBJECTTYPE * pObj )
{
	if ( pObj == NULL || Item[pObj->usItem].usItemClass != IC_ARMOUR )
	{
		return( 0 );
	}

	INT32 iValue = Item[pObj->usItem].sFireResistance * ( *pObj )[0]->data.objectStatus / 100;
	
	for ( attachmentList::iterator iter = ( *pObj )[0]->attachments.begin(); iter != ( *pObj )[0]->attachments.end(); ++iter )
	{
		if ( Item[iter->usItem].usItemClass == IC_ARMOUR && ( *iter )[0]->data.objectStatus > 0 && iter->exists() )
		{
			iValue += Item[iter->usItem].sFireResistance * ( *iter )[0]->data.objectStatus / 100;
		}
	}

	return iValue;
}

INT16 ArmourVersusFirePercent( TacticalActor * pSoldier )
{
	INT16 val = 0;

	for ( int i = BODYPOSSTART; i < BODYPOSFINAL; ++i )
	{
		if ( pSoldier->inventory()[i].exists() == true )
		{
			val += FireEffectiveArmour( &( pSoldier->inventory()[i] ) );
		}
	}

	// resistance can't be higher than 100%. No, we don't allow healing by fire (yet?) ;-)
	return min(100, val);
}

void AdjustImpactByHitLocation( INT32 iImpact, UINT8 ubHitLocation, INT32 * piNewImpact, INT32 * piImpactForCrits )
{
	switch( ubHitLocation )
	{
		case AIM_SHOT_HEAD:
			// 1.5x damage from successful hits to the head!
			//*piImpactForCrits = HEAD_DAMAGE_ADJUSTMENT( iImpact ); //comm by ddd
			*piImpactForCrits = INT32(gGameExternalOptions.fShotHeadMultiplier*iImpact);
			*piNewImpact = *piImpactForCrits;
			break;
		case AIM_SHOT_LEGS:
			// half damage for determining critical hits
			// quarter actual damage
			*piImpactForCrits = LEGS_DAMAGE_ADJUSTMENT( iImpact );
			*piNewImpact = LEGS_DAMAGE_ADJUSTMENT( *piImpactForCrits );
			break;
		default:
			*piImpactForCrits = iImpact;
			*piNewImpact = iImpact;
			break;
	}
}


// #define	TESTGUNJAM

BOOLEAN CheckForGunJam( TacticalActor * pSoldier )
{ 
	OBJECTTYPE * pObj; 
	// INT32 iChance, iResult; 
 
	// should jams apply to enemies? 
	if (pSoldier->status().flags() & SOLDIER_PC || gGameExternalOptions.fEnemyJams)
	{ 
		if( Item[pSoldier->attackSelection().weapon()].usItemClass == IC_GUN &&
			!EXPLOSIVE_GUN( pSoldier->attackSelection().weapon() ) &&
			!(pSoldier->attackSelection().weaponMode() == WM_ATTACHED_GL || pSoldier->attackSelection().weaponMode() == WM_ATTACHED_GL_BURST || pSoldier->attackSelection().weaponMode() == WM_ATTACHED_GL_AUTO) )
		{ 
			pObj = TacticalActorEquipment::usedWeapon(*pSoldier, &pSoldier->inventory()[pSoldier->attackSelection().hand()]);

			if ((*pObj)[0]->data.gun.bGunAmmoStatus > 0) 
			{ 
				// Algorithm for jamming 
				
				// sevenfm: max chance depends on weapon reliability
				int maxJamChance = 30 - 4 * GetReliability( pObj );
				maxJamChance = __max( 10, maxJamChance );
				maxJamChance = __min( 50, maxJamChance );

				int reliability =  GetReliability( pObj ); 
				int condition = (*pObj)[0]->data.gun.bGunStatus; 

				int weatherpenalty = 0;
				if ( !pSoldier->deployment().sectorZ() )
					weatherpenalty = gGameExternalOptions.ubWeaponReliabilityReduction[SectorInfo[SECTOR( pSoldier->deployment().sectorX(), pSoldier->deployment().sectorY() )].usWeather];

				int invertedBaseJamChance = condition + (reliability * 2) - weatherpenalty;

				// Flugente: If overheating is allowed, a gun will be prone to more overheating if its temperature is high
				if ( gGameExternalOptions.fWeaponOverheating )
				{
					FLOAT overheatjampercentage = GetGunOverheatJamPercentage( pObj );	// how much above the gun's usOverheatingJamThreshold are we? ...

					int overheatjamfactor = (int)(100* overheatjampercentage);			// We need an integer value and rough percentages

					overheatjamfactor = max(0, overheatjamfactor - 100);				// If we haven't reached the OverheatJamThreshold, no increased chance of jamming because of overheating

					invertedBaseJamChance -= overheatjamfactor;							// lower invertedBaseJamChance	(thereby increasing jamChance later on)
				}

				if (invertedBaseJamChance < 0) 
					invertedBaseJamChance = 0; 
				else if (invertedBaseJamChance > 100) 
					invertedBaseJamChance = 100;

				int jamChance = 100;
				if ( pSoldier->attackSelection().hand() == SECONDHANDPOS && TacticalActorWeaponHandling::isValidSecondHandBurst(*pSoldier) )
					jamChance -= (int)sqrt((double)invertedBaseJamChance * ((75.0-(int)((pSoldier->fireControl().burstCounter()/2)>1)*15) + (double)invertedBaseJamChance / 2.0));
				else
					jamChance -= (int)sqrt((double)invertedBaseJamChance * ((75.0-(int)(pSoldier->fireControl().burstCounter()>1)*15) + (double)invertedBaseJamChance / 2.0));

				if (jamChance < 0) 
					jamChance = 0; 
				else if (jamChance > maxJamChance - reliability) 
					jamChance = maxJamChance - reliability; 
			 
#ifdef TESTGUNJAM 
				if ( 1 ) 
#else 
				if ((INT32) PreRandom( 100 ) < jamChance || gfNextFireJam ) 
#endif 
				{ 
					gfNextFireJam = FALSE; 
				 
					// jam! negate the gun ammo status. 
					(*pObj)[0]->data.gun.bGunAmmoStatus *= -1; 
				 
					// Deduct AMMO! 
					DeductAmmo( pSoldier, pSoldier->attackSelection().hand() );

					// silversurfer: Our gun can now take damage when it jams but only if the gun is below the jam damage threshold
					if ( condition < gItemSettings.usJamDamageThresholdGun[Weapon[(*pObj).usItem].ubWeaponType] )
					{
						if ( PreRandom( 100 ) < ( Item[(*pObj).usItem].usDamageChance + ( 100 - condition ) / 5 ) )
						{
							// damage depends on gun status. The better the status the less damage it takes.
							UINT32 uiJamDamage = 1 + PreRandom( 5 - UINT32(condition / 30.0f) );

							(*pObj)[0]->data.objectStatus -= __min( uiJamDamage, (*pObj)[0]->data.objectStatus );
							(*pObj)[0]->data.sRepairThreshold -= __min( uiJamDamage, (*pObj)[0]->data.sRepairThreshold );
						}
					}
				 
					// sevenfm: use curse battlesound for AI soldiers
					if (pSoldier->status().flags() & SOLDIER_PC)
					{
						TacticalCharacterDialogue( pSoldier, QUOTE_JAMMED_GUN ); 
					}
					else
					{
						TacticalActorBattleSounds::play(*pSoldier,  BATTLE_SOUND_CURSE1 );
					}

					return( TRUE ); 
				} 
			} 
			else if ((*pObj)[0]->data.gun.bGunAmmoStatus < 0) 
			{ 
				// try to unjam gun 
				if(EnoughPoints(pSoldier, APBPConstants[AP_UNJAM], APBPConstants[BP_UNJAM], FALSE))
				{
					DeductPoints(pSoldier, APBPConstants[AP_UNJAM], APBPConstants[BP_UNJAM] );

					INT8 bChanceMod;
					
					if ( Weapon[pSoldier->inventory()[pSoldier->attackSelection().hand()].usItem].EasyUnjam )
						bChanceMod = 100;
					else
						bChanceMod = (INT8) (GetReliability( pObj )* 4);

					int iResult = SkillCheck( pSoldier, UNJAM_GUN_CHECK, bChanceMod); 
					
					// sevenfm: AI always unjams successfully
					if (iResult > 0 || !(pSoldier->status().flags() & SOLDIER_PC))
					{ 
						// yay! unjammed the gun 
						(*pObj)[0]->data.gun.bGunAmmoStatus *= -1;
					 
						// MECHANICAL/DEXTERITY GAIN: Unjammed a gun 
						
						if (bChanceMod < 100) // don't give exp for unjamming an easily unjammable gun
						{
							StatChange( pSoldier, MECHANAMT, 5, FALSE ); 
							StatChange( pSoldier, DEXTAMT, 5, FALSE ); 
						}
					 
						DirtyMercPanelInterface( pSoldier, DIRTYLEVEL2 ); 
					 
						// We unjammed gun, return appropriate value! 
						return( 255 ); 
					} 
					else 
					{ 
						return( TRUE ); 
					} 
				}
				else
					return( TRUE );
			} 
		} 
	} 
	return( FALSE ); 
} 


BOOLEAN	OKFireWeapon( TacticalActor *pSoldier )
{
	BOOLEAN bGunJamVal;

	// 1) Are we attacking with our second hand?
	if ( pSoldier->attackSelection().hand() == SECONDHANDPOS )
	{
		//if ( Weapon[pSoldier->inventory()[pSoldier->attackSelection().hand()].usItem].NoSemiAuto ) // Madd: no autofire w/second hand (yet)
		//{
		//	return( FALSE );
		//}

		if ( !EnoughAmmo( pSoldier, FALSE, pSoldier->attackSelection().hand() ) )
		{
			if ( pSoldier->roster().team() == gbPlayerNum	 )
			{
				ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, Message[ STR_2ND_CLIP_DEPLETED ] );
				return( FALSE );
			}

		}
	}

	bGunJamVal = CheckForGunJam( pSoldier );

	if ( bGunJamVal == 255 )
	{
		return( 255 );
	}

	if ( bGunJamVal )
	{
		return( FALSE );
	}

	return( TRUE );
}


// Flugente: Get percentage: temperature/damagethreshold
FLOAT   GetGunOverheatDamagePercentage( FLOAT usTemperature, UINT16 usIndx )
{
	FLOAT damagethreshold = Weapon[Item[ usIndx ].ubClassIndex].usOverheatingDamageThreshold;

	if ( Item[usIndx].usItemClass & IC_GUN )
		damagethreshold *= gItemSettings.fOverheatDamageThresholdModifierGun[Weapon[Item[ usIndx ].uiIndex].ubWeaponType];
	else if ( Item[usIndx].usItemClass & IC_LAUNCHER )
		damagethreshold *= gItemSettings.fOverheatDamageThresholdModifierLauncher;

	return usTemperature/ damagethreshold ;
}

// Flugente: Get percentage: temperature/jamthreshold
FLOAT   GetGunOverheatJamPercentage( FLOAT usTemperature, UINT16 usIndx )
{
	FLOAT jamthreshold = Weapon[Item[ usIndx ].ubClassIndex].usOverheatingJamThreshold;

	if ( Item[usIndx].usItemClass & IC_GUN )
		jamthreshold *= gItemSettings.fOverheatJamThresholdModifierGun[Weapon[Item[ usIndx ].uiIndex].ubWeaponType];
	else if ( Item[usIndx].usItemClass & IC_LAUNCHER )
		jamthreshold *= gItemSettings.fOverheatJamThresholdModifierLauncher;

	return usTemperature/ jamthreshold ;
}

BOOLEAN FireWeapon( TacticalActor *pSoldier , INT32 sTargetGridNo )
{
	// ignore passed in target gridno for now
	DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("FireWeapon"));
	// If realtime and we are reloading - do not fire until counter is done!
	if ( ( ( gTacticalStatus.uiFlags & REALTIME ) || !( IsJa2TacticalCombatActive() ) ) && !pSoldier->fireControl().burstCounter() )
	{
		if ( pSoldier->fireControl().reloading() )
		{
			return( FALSE );
		}
	}

	// if target gridno is the same as ours, do not fire!
	if (sTargetGridNo == pSoldier->position().gridNo())
	{
		// FREE UP NPC!
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("@@@@@@@ Freeing up attacker - attack on own gridno!") );
		FreeUpAttacker( );
		return( FALSE );
	}

	// SET ATTACKER TO NOBODY, WILL GET SET EVENTUALLY
	pSoldier->targeting().clearEngagedOpponent();

	UINT32 usItemClass = Item[ pSoldier->attackSelection().weapon() ].usItemClass;
	if ( pSoldier->attackSelection().weaponMode() == WM_ATTACHED_GL || pSoldier->attackSelection().weaponMode() == WM_ATTACHED_GL_BURST || pSoldier->attackSelection().weaponMode() == WM_ATTACHED_GL_AUTO )
		usItemClass = IC_LAUNCHER;
	if ( pSoldier->attackSelection().weaponMode() == WM_ATTACHED_BAYONET )
		usItemClass = IC_BLADE;

	if ( usItemClass == IC_THROWING_KNIFE || usItemClass == IC_LAUNCHER )
		RecordDedicatedCoopAttackLaunch( *pSoldier, pSoldier->attackSelection().weapon() );

	switch( usItemClass )
	{
		case IC_THROWING_KNIFE:
		case IC_GUN:

			if ( pSoldier->attackSelection().weaponMode() == WM_ATTACHED_GL )
				UseLauncherWrapper ( pSoldier, sTargetGridNo );
			else
			{
				// ATE: PAtch up - bookkeeping for spreading done out of whak
				if ( pSoldier->fireControl().spreadIndex())
				{

					// 0verhaul:  This check does not work!  All auto-fire has bDoBurst turned on.  And only allowing a spread
					// for a single-shot mode is useless.
					//if (pSoldier->flags.fDoBurst )
					//{
					//	pSoldier->fireControl().spreadIndex() = FALSE;
					//}
					//else 
					// 0verhaul:  The original code seemed brain damaged:  If the current spread target was 0 it would shoot at the
					// non-spread target grid # instead.  Also fDoSpread is used as a counter from 1 to MAX_BURST_SPREAD_TARGETS,
					// but was actually reset before it got there.  So the final spread target would never be shot at.  Hopefully this
					// will work better.
					if (pSoldier->fireControl().spreadIndex() > SoldierFireControlComponent::SpreadTargetCapacity ||
						pSoldier->fireControl().spreadLocations()[ pSoldier->fireControl().spreadIndex() - 1 ] == 0)
					{
						if (pSoldier->fireControl().spreadIndex() == 1)
						{
							// If no spread locations are defined, don't spread
							pSoldier->fireControl().spreadIndex() = 0;
						}
						else
						{
							// If we hit the end of the array, either by finding a 0 or by exceeding its size, reset
							pSoldier->fireControl().spreadIndex() = 1;
						}
					}
				}

				if ( pSoldier->fireControl().spreadIndex() )
				{
					UseGunWrapper( pSoldier, pSoldier->fireControl().spreadLocations()[pSoldier->fireControl().spreadIndex() - 1] );
					pSoldier->fireControl().spreadIndex()++;
				}
				else
				{
					UseGunWrapper( pSoldier, sTargetGridNo );
				}
			}
			break;
		case IC_BLADE:

			RecordDedicatedCoopAttackStrike( *pSoldier, pSoldier->attackSelection().weapon() );
			UseBlade( pSoldier, sTargetGridNo );
			break;
		case IC_PUNCH:
			RecordDedicatedCoopAttackStrike( *pSoldier, pSoldier->attackSelection().weapon() );
			UseHandToHand( pSoldier, sTargetGridNo, FALSE );
			break;

		case IC_LAUNCHER:
			if (ItemIsRocketLauncher(pSoldier->attackSelection().weapon())){
				UseGunWrapper( pSoldier, sTargetGridNo );
			} else {
				// ATE: PAtch up - bookkeeping for spreading done out of whak
				if ( pSoldier->fireControl().spreadIndex())
				{
					if (!pSoldier->fireControl().burstCounter() )
					{
						pSoldier->fireControl().spreadIndex() = FALSE;
					}

					// 0verhaul:  The original code seemed brain damaged:  If the current spread target was 0 it would shoot at the
					// non-spread target grid # instead.  Also fDoSpread is used as a counter from 1 to MAX_BURST_SPREAD_TARGETS,
					// but was actually reset before it got there.  So the final spread target would never be shot at.  Hopefully this
					// will work better.
					else if ( pSoldier->fireControl().spreadIndex() > SoldierFireControlComponent::SpreadTargetCapacity ||
						pSoldier->fireControl().spreadLocations()[ pSoldier->fireControl().spreadIndex() - 1 ] == 0)
					{
						if (pSoldier->fireControl().spreadIndex() == 1)
						{
							// If no spread locations are defined, don't spread
							pSoldier->fireControl().spreadIndex() = 0;
						}
						else
						{
							// If we hit the end of the array, either by finding a 0 or by exceeding its size, reset
							pSoldier->fireControl().spreadIndex() = 1;
						}
					}
				}

				if ( pSoldier->fireControl().spreadIndex() )
				{
					UseLauncherWrapper( pSoldier, pSoldier->fireControl().spreadLocations()[ pSoldier->fireControl().spreadIndex() - 1 ] );
					pSoldier->fireControl().spreadIndex()++;
				}
				else
				{
					UseLauncherWrapper( pSoldier, sTargetGridNo );
				}
			}

			break;

		default:
			// attempt to throw
			UseThrown( pSoldier, sTargetGridNo );
			break;
	}
	return( TRUE );
}


void GetTargetWorldPositions( TacticalActor *pSoldier, INT32 sTargetGridNo, FLOAT *pdXPos, FLOAT *pdYPos, FLOAT *pdZPos )
{
	FLOAT								dTargetX;
	FLOAT								dTargetY;
	FLOAT								dTargetZ;
	TacticalActor*						pTargetSoldier = NULL;
	INT8								bStructHeight;
	INT16								sXMapPos, sYMapPos, sX, sY;
	UINT32							uiRoll;
	INT8								bTargetCubeLevel = 0;
	INT8								bTargetLevel = 0;

	if ( pSoldier )
	{
		pTargetSoldier = SimpleFindSoldier( sTargetGridNo, pSoldier->targeting().level() );

		bTargetCubeLevel = pSoldier->targeting().cubeLevel();
		bTargetLevel = pSoldier->targeting().level();
	}

	if ( pTargetSoldier )
	{
		// SAVE OPP ID
		pSoldier->targeting().engageOpponent( pTargetSoldier->identity().id() );
		ConvertGridNoToCenterCellXY(pTargetSoldier->position().gridNo(), &sX, &sY);
		dTargetX = (FLOAT) sX;
		dTargetY = (FLOAT) sY;
		if (pSoldier->attackSelection().shotLocation() == AIM_SHOT_RANDOM)
		{
			uiRoll = PreRandom( 100 );
			if (uiRoll < 15)
			{
				pSoldier->attackSelection().shotLocation() = AIM_SHOT_LEGS;
			}
			else if (uiRoll > 94)
			{
				pSoldier->attackSelection().shotLocation() = AIM_SHOT_HEAD;
			}
			else
			{
				pSoldier->attackSelection().shotLocation() = AIM_SHOT_TORSO;
			}
			if ( pSoldier->attackSelection().shotLocation() != AIM_SHOT_HEAD )
			{
				UINT32 uiChanceToGetThrough = SoldierToSoldierBodyPartChanceToGetThrough( pSoldier, pTargetSoldier, pSoldier->attackSelection().shotLocation() );

				if ( uiChanceToGetThrough < 25 )
				{
					if ( SoldierToSoldierBodyPartChanceToGetThrough( pSoldier, pTargetSoldier, AIM_SHOT_HEAD ) > uiChanceToGetThrough * 2 )
					{
						// try for a head shot then
						pSoldier->attackSelection().shotLocation() = AIM_SHOT_HEAD;
					}
				}
			}

		}

		switch( pSoldier->attackSelection().shotLocation() )
		{
			case AIM_SHOT_HEAD:
				{
					CalculateSoldierZPos( pTargetSoldier, HEAD_TARGET_POS, &dTargetZ );

					if ( gGameExternalOptions.fAllowTargetHeadAndLegIfProne && gAnimControl[pTargetSoldier->animationPlayback().state()].ubHeight == ANIM_PRONE )
					{
						INT32 viewdirectiongridno = NewGridNo( pTargetSoldier->position().gridNo(), DirectionInc( pTargetSoldier->position().direction() ) );
						INT16 sX, sY;
						ConvertGridNoToCenterCellXY(viewdirectiongridno, &sX, &sY);

						dTargetX = (0.3f * dTargetX + 0.7f * (FLOAT)sX) / 1.0f;
						dTargetY = (0.3f * dTargetY + 0.7f * (FLOAT)sY) / 1.0f;
					}
				}
				break;
			case AIM_SHOT_TORSO:
				CalculateSoldierZPos( pTargetSoldier, TORSO_TARGET_POS, &dTargetZ );
				break;
			case AIM_SHOT_LEGS:
				{
					CalculateSoldierZPos( pTargetSoldier, LEGS_TARGET_POS, &dTargetZ );

					if ( gGameExternalOptions.fAllowTargetHeadAndLegIfProne && gAnimControl[pTargetSoldier->animationPlayback().state()].ubHeight == ANIM_PRONE )
					{
						INT32 viewdirectiongridno = NewGridNo( pTargetSoldier->position().gridNo(), DirectionInc( gOppositeDirection[pTargetSoldier->position().direction()] ) );
						INT16 sX, sY;
						ConvertGridNoToCenterCellXY(viewdirectiongridno, &sX, &sY);

						dTargetX = (0.3f * dTargetX + 0.7f * (FLOAT)sX) / 1.0f;
						dTargetY = (0.3f * dTargetY + 0.7f * (FLOAT)sY) / 1.0f;
					}
				}
				break;
			default:
				// %)@#&(%?
				CalculateSoldierZPos( pTargetSoldier, TARGET_POS, &dTargetZ );
				break;
		}
	}
	else
	{
		// GET TARGET XY VALUES
		ConvertGridNoToCenterCellXY( sTargetGridNo, &sXMapPos, &sYMapPos );

		// fire at centre of tile
		dTargetX = (FLOAT) sXMapPos;
		dTargetY = (FLOAT) sYMapPos;
		if ( bTargetCubeLevel )
		{
			// fire at the centre of the cube specified
			dTargetZ = ( (FLOAT) (bTargetCubeLevel + bTargetLevel * PROFILE_Z_SIZE) - 0.5f) * HEIGHT_UNITS_PER_INDEX;
		}
		else
		{
			bStructHeight = GetStructureTargetHeight( sTargetGridNo, (BOOLEAN) (bTargetLevel == 1) );
			if (bStructHeight > 0)
			{
				// fire at the centre of the cube *one below* the tallest of the tallest structure
				if (bStructHeight > 1)
				{
					// reduce target level by 1
					bStructHeight--;
				}
				dTargetZ = ((FLOAT) (bStructHeight + bTargetLevel * PROFILE_Z_SIZE) - 0.5f) * HEIGHT_UNITS_PER_INDEX;
			}
			else
			{
				// fire at 1 unit above the level of the ground
				dTargetZ = (FLOAT) (bTargetLevel * PROFILE_Z_SIZE) * HEIGHT_UNITS_PER_INDEX + 1;
			}
		}

		// adjust for terrain height
		dTargetZ += CONVERT_PIXELS_TO_HEIGHTUNITS( gpWorldLevelData[sTargetGridNo].sHeight );
	}

	// rftr: unactivated turncoats intentionally try to miss - aim high
	if (gSkillTraitValues.fCOTurncoats && pSoldier && (pSoldier->featureFlags().secondaryFlags() & SOLDIER_TURNCOAT))
	{
		dTargetZ += 100.f;
	}

	*pdXPos = dTargetX;
	*pdYPos = dTargetY;
	*pdZPos = dTargetZ;
}

// -1 means "needs initialization"
INT32 gCommonEcho = -1;
INT32 gCommonEchoDense = -1;
INT32 gCommonEchoHills = -1;
INT32 gCommonEchoTown = -1;
INT32 gCommonEchoBuilding = -1;
INT32 gCommonEchoUnderground = -1;
INT32 gCommonCase = -1;

void PrepareCommonWeaponSoundData(void)
{
	CHAR8	zFilename[512];
	INT32	cnt;
	CHAR8	zCommonName[512];

	sprintf(zCommonName, "AltSounds\\Common");

	// initialize echo sounds
	if (gCommonEcho < 0)
	{
		gCommonEcho = 0;
		for (cnt = 1; cnt <= 10; cnt++)
		{
			sprintf(zFilename, "%s\\%s%d.ogg", zCommonName, "echo", cnt);
			if (FileExists(zFilename))
			{
				gCommonEcho = cnt;
			}
			else
			{
				break;
			}
		}
	}
	if (gCommonEchoDense < 0)
	{
		gCommonEchoDense = 0;
		for (cnt = 1; cnt <= 10; cnt++)
		{
			sprintf(zFilename, "%s\\%s%d.ogg", zCommonName, "echo_dense", cnt);
			if (FileExists(zFilename))
			{
				gCommonEchoDense = cnt;
			}
			else
			{
				break;
			}
		}
	}
	if (gCommonEchoHills < 0)
	{
		gCommonEchoHills = 0;
		for (cnt = 1; cnt <= 10; cnt++)
		{
			sprintf(zFilename, "%s\\%s%d.ogg", zCommonName, "echo_hills", cnt);
			if (FileExists(zFilename))
			{
				gCommonEchoHills = cnt;
			}
			else
			{
				break;
			}
		}
	}
	if (gCommonEchoTown < 0)
	{
		gCommonEchoTown = 0;
		for (cnt = 1; cnt <= 10; cnt++)
		{
			sprintf(zFilename, "%s\\%s%d.ogg", zCommonName, "echo_town", cnt);
			if (FileExists(zFilename))
			{
				gCommonEchoTown = cnt;
			}
			else
			{
				break;
			}
		}
	}
	if (gCommonEchoBuilding < 0)
	{
		gCommonEchoBuilding = 0;
		for (cnt = 1; cnt <= 10; cnt++)
		{
			sprintf(zFilename, "%s\\%s%d.ogg", zCommonName, "echo_building", cnt);
			if (FileExists(zFilename))
			{
				gCommonEchoBuilding = cnt;
			}
			else
			{
				break;
			}
		}
	}
	if (gCommonEchoUnderground < 0)
	{
		gCommonEchoUnderground = 0;
		for (cnt = 1; cnt <= 10; cnt++)
		{
			sprintf(zFilename, "%s\\%s%d.ogg", zCommonName, "echo_underground", cnt);
			if (FileExists(zFilename))
			{
				gCommonEchoUnderground = cnt;
			}
			else
			{
				break;
			}
		}
	}
	if (gCommonCase < 0)
	{
		gCommonCase = 0;
		for (cnt = 1; cnt <= 10; cnt++)
		{
			sprintf(zFilename, "%s\\case%d.ogg", zCommonName, cnt);
			if (FileExists(zFilename))
			{
				gCommonCase = cnt;
			}
			else
			{
				break;
			}
		}
	}
}

void PlayWeaponSound(TacticalActor *pSoldier, OBJECTTYPE *pObjHand, OBJECTTYPE *pObjAttHand, UINT16 usUBItem)
{
	CHAR8	zFilename[512];
	BOOLEAN fSilenced = FALSE;
	BOOLEAN fSuppressed = FALSE;
	UINT16	usShotsLeft = (*pObjAttHand)[0]->data.gun.ubGunShotsLeft;
	UINT16	usNoisefactor = GetPercentNoiseVolume(pObjAttHand);
	INT8	bVolume = HIGHVOLUME;
	INT8	bShotsToFire = pSoldier->fireControl().autofireShots() ? pSoldier->fireControl().autofireShots() : GetShotsPerBurst(pObjHand);
	UINT32	uiResult = SOUND_ERROR;
	BOOLEAN fSkipSound = FALSE;

	//shadooow: fixes playing full burst sound with just one or two bullets in chamber
	if ((*pObjHand)[0]->data.gun.ubGunShotsLeft < bShotsToFire)
	{
		bShotsToFire = (*pObjHand)[0]->data.gun.ubGunShotsLeft;
	}
	if (usNoisefactor < gGameExternalOptions.gubMaxPercentNoiseSilencedSound || Weapon[usUBItem].ubAttackVolume <= 10)
	{
		fSilenced = TRUE;
		bVolume = HIGHVOLUME;
	}
	else if (usNoisefactor < 100)
	{
		fSuppressed = TRUE;
		// for suppressed, play at 80% volume
		//bVolume = (INT8)((bVolume * usNoisefactor) / 100);
		bVolume = bVolume * 80 / 100;
	}

	// for throwing knives, use original system
	if (gGameExternalOptions.fNWSS && Item[usUBItem].usItemClass != IC_THROWING_KNIFE)
	{
		UINT8	ubSectorID = SECTOR(gWorldSectorX, gWorldSectorY);
		SECTORINFO *pSector = &SectorInfo[ubSectorID];
		UINT8	ubSectorType = PLAINS;
		BOOLEAN fRoom = FALSE;
		BOOLEAN fUnderground = FALSE;
		BOOLEAN fMainHand = FALSE;
		INT8	bTerrainType = GetTerrainType(pSoldier->position().gridNo());
		BOOLEAN fGround = FALSE;
		BOOLEAN fEasyUnjam = FALSE;
		BOOLEAN fManual = FALSE;
		BOOLEAN fSingle = FALSE;
		BOOLEAN fNoEcho = FALSE;
		BOOLEAN fNoRoom = FALSE;
		UINT16 Room1 = NO_ROOM, Room2 = NO_ROOM;

		// roof check
		if (pSoldier->position().level() > 0)
			bTerrainType = FLAT_FLOOR;
		if (pSector)
			ubSectorType = pSector->ubTraversability[THROUGH_STRATEGIC_MOVE];
		if (InARoom(pSoldier->position().gridNo(), NULL) &&
			pSoldier->position().level() == 0 &&
			bTerrainType == FLAT_FLOOR && 
			CheckRoof(pSoldier->position().gridNo()) &&
			pSoldier->fireControl().burstCounter() <= 1)
			fRoom = TRUE;
		if (pSoldier->attackSelection().hand() == HANDPOS)
			fMainHand = TRUE;
		if (bTerrainType == FLAT_FLOOR || bTerrainType == PAVED_ROAD)
			fGround = TRUE;
		if (Weapon[usUBItem].EasyUnjam)
			fEasyUnjam = TRUE;
		if (Weapon[usUBItem].APsToReloadManually > 0)
			fManual = TRUE;
		if (gbWorldSectorZ > 0)
		{
			fUnderground = TRUE;
		}

		CHAR8 zEcho[256];
		CHAR8 zCaliber[512];
		CHAR8 zCaliberName[512];
		CHAR8 zCommonName[512];
		CHAR8 zWeaponType[512];
		CHAR8 zLoop[512];
		CHAR8 zSingle[512];
		CHAR8 zRoom[512];
		CHAR8 zUnderground[512];

		INT32 iCommonEcho = 0;
		INT32 iCaliberCase = 0;

		memset(zCaliber, 0, 512 * sizeof(char));

		strcpy(zCaliber, NWSSCaliber[Weapon[usUBItem].ubCalibre]);
		sprintf(zCaliberName, "AltSounds\\Caliber\\%s", zCaliber);
		sprintf(zCommonName, "AltSounds\\Common");

		PrepareCommonWeaponSoundData();		

		// find number of case sounds for selected caliber
		iCaliberCase = 0;
		for (INT32 cnt = 1; cnt <= 10; cnt++)
		{
			sprintf(zFilename, "%s\\case%d.ogg", zCaliberName, cnt);
			if (FileExists(zFilename))
			{
				iCaliberCase = cnt;
			}
			else
			{
				break;
			}
		}

		// prepare echo name
		if (gbWorldSectorZ > 0)
		{
			strcpy(zEcho, "echo_underground");
			iCommonEcho = gCommonEchoUnderground;
		}
		else if (InARoom(pSoldier->position().gridNo(), &Room1) &&
			pSoldier->position().level() == 0 &&
			!TileIsOutOfBounds(pSoldier->targeting().gridNo()) &&
			InARoom(pSoldier->targeting().gridNo(), &Room2) &&
			(SameBuilding(pSoldier->position().gridNo(), pSoldier->targeting().gridNo()) || Room1 == Room2))
		{
			strcpy(zEcho, "echo_building");
			iCommonEcho = gCommonEchoBuilding;
		}
		else if (GetTownIdForSector(gWorldSectorX, gWorldSectorY) != BLANK_SECTOR)
		{
			strcpy(zEcho, "echo_town");
			iCommonEcho = gCommonEchoTown;
		}
		else if (ubSectorType == HILLS || ubSectorType == HILLS_ROAD)
		{
			strcpy(zEcho, "echo_hills");
			iCommonEcho = gCommonEchoHills;
		}
		else if (ubSectorType == DENSE || ubSectorType == DENSE_ROAD || ubSectorType == SWAMP || ubSectorType == SWAMP_ROAD)
		{
			strcpy(zEcho, "echo_dense");
			iCommonEcho = gCommonEchoDense;
		}
		else
		{
			strcpy(zEcho, "echo");
			iCommonEcho = gCommonEcho;
		}

		// decide weapon type
		switch (Weapon[Item[usUBItem].ubClassIndex].ubWeaponType)
		{
		case GUN_PISTOL:
			strcpy(zWeaponType, "pistol");
			break;
		case GUN_M_PISTOL:
			strcpy(zWeaponType, "MP");
			break;
		case GUN_SMG:
			strcpy(zWeaponType, "SMG");
			break;
		case GUN_RIFLE:
			strcpy(zWeaponType, "rifle");
			break;
		case GUN_SN_RIFLE:
			strcpy(zWeaponType, "sniper");
			break;
		case GUN_AS_RIFLE:
			strcpy(zWeaponType, "AR");
			break;
		case GUN_LMG:
			strcpy(zWeaponType, "LMG");
			break;
		case GUN_SHOTGUN:
			strcpy(zWeaponType, "shotgun");
			break;
		default:
			strcpy(zWeaponType, "default");
		}

		// prepare base sound name
		if (fSilenced)
		{
			strcpy(zLoop, "loop_s");
			strcpy(zSingle, "single_s");
		}
		else
		{
			strcpy(zLoop, "loop");
			strcpy(zSingle, "single");
		}

		strcpy(zRoom, "room");
		strcpy(zUnderground, "underground");

		if (pSoldier->fireControl().burstCounter())
		{
			// auto fire
			if (pSoldier->attackSelection().hand() == SECONDHANDPOS)
			{
				sprintf(zFilename, "%s\\dummy.ogg", zCommonName);
				fSkipSound = TRUE;
			}
			else
			{
				sprintf(zFilename, "%s\\%s_%s.ogg", zCaliberName, Weapon[usUBItem].szNWSSSound, zLoop);
				if (strlen(Weapon[usUBItem].szNWSSSound) == 0 || !FileExists(zFilename))
				{
					sprintf(zFilename, "%s\\%s_%s.ogg", zCaliberName, zWeaponType, zLoop);
				}				
				if (!FileExists(zFilename))
				{
					sprintf(zFilename, "%s\\%s.ogg", zCaliberName, zLoop);
				}
			}
		}
		else
		{
			// single shot
			if (Weapon[Item[usUBItem].ubClassIndex].bAutofireShotsPerFiveAP == 0 && Weapon[Item[usUBItem].ubClassIndex].ubShotsPerBurst == 0)
			{				
				if (!fSilenced)
				{
					// check for noecho
					sprintf(zFilename, "%s\\%s_%s_noecho.ogg", zCaliberName, Weapon[usUBItem].szNWSSSound, zSingle);
					if (strlen(Weapon[usUBItem].szNWSSSound) == 0 || !FileExists(zFilename))
					{
						sprintf(zFilename, "%s\\%s_%s_noecho.ogg", zCaliberName, zWeaponType, zSingle);
					}					
					if (!FileExists(zFilename))
					{
						sprintf(zFilename, "%s\\%s_noecho.ogg", zCaliberName, zSingle);

						if (FileExists(zFilename))
						{
							fNoEcho = TRUE;
							fSingle = TRUE;
						}
					}

					// check for noroom
					sprintf(zFilename, "%s\\%s_%s_noroom.ogg", zCaliberName, Weapon[usUBItem].szNWSSSound, zSingle);
					if (strlen(Weapon[usUBItem].szNWSSSound) == 0 || !FileExists(zFilename))
					{
						sprintf(zFilename, "%s\\%s_%s_noroom.ogg", zCaliberName, zWeaponType, zSingle);
					}
					if (!FileExists(zFilename))
					{
						sprintf(zFilename, "%s\\%s_noroom.ogg", zCaliberName, zSingle);

						if (FileExists(zFilename))
						{
							fNoRoom = TRUE;
							fSingle = TRUE;
						}
					}
				}

				// use default single
				if (!fSingle)
				{
					sprintf(zFilename, "%s\\%s_%s.ogg", zCaliberName, Weapon[usUBItem].szNWSSSound, zSingle);
					if (strlen(Weapon[usUBItem].szNWSSSound) == 0 || !FileExists(zFilename))
					{
						sprintf(zFilename, "%s\\%s_%s.ogg", zCaliberName, zWeaponType, zSingle);
					}					
					if (!FileExists(zFilename))
					{
						sprintf(zFilename, "%s\\%s.ogg", zCaliberName, zSingle);
					}
					if (FileExists(zFilename))
					{
						fSingle = TRUE;
					}
				}
			}

			// try to play loop as first sound
			if (!fSingle)
			{
				sprintf(zFilename, "%s\\%s_%s.ogg", zCaliberName, Weapon[usUBItem].szNWSSSound, zLoop);
				if (strlen(Weapon[usUBItem].szNWSSSound) == 0 || !FileExists(zFilename))
				{
					sprintf(zFilename, "%s\\%s_%s.ogg", zCaliberName, zWeaponType, zLoop);
				}				
				if (!FileExists(zFilename))
				{
					sprintf(zFilename, "%s\\%s.ogg", zCaliberName, zLoop);
				}
			}
		}

		// Try playing sound...
		if (FileExists(zFilename) && !fSkipSound)
		{
			uiResult = PlayWeaponSound(zFilename, SoundVolume(bVolume, pSoldier->position().gridNo()), SoundDir(pSoldier->position().gridNo()));

			if (uiResult != SOUND_ERROR)
			{
				// room echo
				if (!fNoEcho && !fNoRoom && !fSilenced)
				{
					if (fRoom)
					{
						sprintf(zFilename, "%s\\%s.ogg", zCaliberName, zRoom);
						// use common effect
						if (!FileExists(zFilename))
						{
							sprintf(zFilename, "%s\\%s.ogg", zCommonName, zRoom);
						}
						if (FileExists(zFilename))
						{
							PlayWeaponSound(zFilename, SoundVolume(bVolume, pSoldier->position().gridNo()), SoundDir(pSoldier->position().gridNo()));
						}
					}
					else if (fUnderground)
					{
						sprintf(zFilename, "%s\\%s.ogg", zCaliberName, zUnderground);
						// use common effect
						if (!FileExists(zFilename))
						{
							sprintf(zFilename, "%s\\%s.ogg", zCommonName, zUnderground);
						}
						if (FileExists(zFilename))
						{
							PlayWeaponSound(zFilename, SoundVolume(bVolume, pSoldier->position().gridNo()), SoundDir(pSoldier->position().gridNo()));
						}
					}
				}

				// sector echo (single or last shot)
				if (!fNoEcho && !fSilenced && (!pSoldier->fireControl().burstCounter() || pSoldier->fireControl().burstCounter() == bShotsToFire))
				{
					if (iCommonEcho > 0)
					{
						sprintf(zFilename, "%s\\%s%d.ogg", zCommonName, zEcho, Random(iCommonEcho) + 1);
					}
					else if (gCommonEcho > 0)
					{
						sprintf(zFilename, "%s\\echo%d.ogg", zCommonName, Random(gCommonEcho) + 1);
					}
					else
					{
						sprintf(zFilename, "%s\\echo.ogg", zCommonName);
					}
					if (FileExists(zFilename))
					{
						PlayWeaponSound(zFilename, SoundVolume(bVolume, pSoldier->position().gridNo()), SoundDir(pSoldier->position().gridNo()));
					}
				}

				// randomly play case sound
				if (fGround && 
					Weapon[usUBItem].ubNWSSCase != 2 &&
					(Weapon[usUBItem].ubNWSSCase == 1 || !fEasyUnjam && !fManual) && 
					Random(50))
				{
					if (iCaliberCase > 0)
					{
						sprintf(zFilename, "%s\\case%d.ogg", zCaliberName, Random(iCaliberCase) + 1);
					}
					else if (gCommonCase > 0)
					{
						printf(zFilename, "%s\\case%d.ogg", zCommonName, Random(gCommonCase) + 1);
					}
					else
					{
						sprintf(zFilename, "%s\\case.ogg", zCommonName);
					}
					if (FileExists(zFilename))
					{
						PlayWeaponSound(zFilename, SoundVolume(Random(3) == 0 ? MIDVOLUME : LOWVOLUME, pSoldier->position().gridNo()), SoundDir(pSoldier->position().gridNo()));
					}
				}

				// play custom sound for empty magazine
				if (usShotsLeft == 1 && 
					Weapon[usUBItem].ubNWSSLast != 2 &&
					(Weapon[usUBItem].ubNWSSLast == 1 || !fManual))
				{
					sprintf(zFilename, "%s\\empty.ogg", zCaliberName);
					if (!FileExists(zFilename))
					{
						sprintf(zFilename, "%s\\empty.ogg", zCommonName);
					}
					if (FileExists(zFilename))
					{
						PlayWeaponSound(zFilename, SoundVolume(HIGHVOLUME, pSoldier->position().gridNo()), SoundDir(pSoldier->position().gridNo()));
					}
				}
			}
		}
	}

	// if using original system or could not play caliber based sound or playing knife throwing sound
	if (!gGameExternalOptions.fNWSS || uiResult == SOUND_ERROR && !fSkipSound)
	{
		// original sound system
		if (pSoldier->fireControl().burstCounter())
		{
			if (Weapon[usUBItem].sBurstSound != NO_WEAPON_SOUND)
			{
				if (pSoldier->fireControl().burstCounter() == 1)
				{
					// playing first sound
					if (fSilenced)
					{
						// Pick sound file based on how many bullets we are going to fire...
						sprintf(zFilename, gzBurstSndStrings[Weapon[usUBItem].sSilencedBurstSound], bShotsToFire);

						// Try playing sound...
						pSoldier->audio().startBurstSound(
							PlayJA2SampleFromFile(zFilename, RATE_11025,
								SoundVolume(HIGHVOLUME, pSoldier->position().gridNo()),
								1, SoundDir(pSoldier->position().gridNo())));
					}
					else
					{
						// Pick sound file based on how many bullets we are going to fire...
						sprintf(zFilename, gzBurstSndStrings[Weapon[usUBItem].sBurstSound], bShotsToFire);

						// Try playing sound...
						pSoldier->audio().startBurstSound(
							PlayJA2SampleFromFile(zFilename, RATE_11025,
								SoundVolume((INT8)bVolume, pSoldier->position().gridNo()),
								1, SoundDir(pSoldier->position().gridNo())));
					}
				}
			}
		}
		else
		{
			// For throwing knife.. it's earlier in the animation
			if (Weapon[usUBItem].sSound != NO_WEAPON_SOUND && Item[usUBItem].usItemClass != IC_THROWING_KNIFE)
			{
				if (fSilenced)
				{
					PlayJA2Sample(Weapon[usUBItem].silencedSound, RATE_11025, SoundVolume(HIGHVOLUME, pSoldier->position().gridNo()), 1, SoundDir(pSoldier->position().gridNo()));
				}
				else
				{
					PlayJA2Sample(Weapon[usUBItem].sSound, RATE_11025, SoundVolume(bVolume, pSoldier->position().gridNo()), 1, SoundDir(pSoldier->position().gridNo()));
				}
			}
		}
	}
}

// HEADROCK HAM 4: The CTH formula has been radically altered, and the value it returns is used very differently.
// This function now no longer rolls any random variables - that is relegated to other functions. However, this
// function is now responsible for altering the "center point" for the attack, given target movement and previous
// bullets fired in a volley.
BOOLEAN UseGunNCTH( TacticalActor *pSoldier , INT32 sTargetGridNo )
{
	// CTH is now used as a Muzzle Sway value. That is, it determines how wide our shot can go off the "center point"
	// of the attack. Later on, we'll randomize just how far the shot actually goes within that sway radius.
	UINT32		uiMuzzleSway;
	INT16		sXMapPos, sYMapPos;
	INT16		sAPCost;
	INT32		iBPCost;
	FLOAT		dTargetX;
	FLOAT		dTargetY;
	FLOAT		dTargetZ;
	UINT16		usItemNum;
	BOOLEAN		fBuckshot = FALSE;
	UINT8		ubVolume;
	//CHAR8		zBurstString[512];
	UINT8		ubDirection;
	INT32		sNewGridNo;
	SoldierID	ubMerc;
	BOOLEAN		fGonnaHit = FALSE;
	FLOAT		dExpGain = 0;
	UINT32		uiDepreciateTest;

	DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("UseGun") );
	
	// Calculate total APs required to complete the entire attack, including all relevant weapon AP costs
	// with possible turning and gun-raising costs as well.
	sAPCost = CalcTotalAPsToAttack( pSoldier, sTargetGridNo, FALSE, pSoldier->aiPlanning().aimTime() );
	// SANDRO - get BP cost for weapon manipulating
	if ( gGameExternalOptions.ubEnergyCostForWeaponWeight && !IsAutoResolveActive() ) // rather not in atuoresolve, since we can't choose stance there
		iBPCost = sAPCost * GetBPCostPer10APsForGunHolding( pSoldier ) / 10;
	else 
		iBPCost = 0;

	usItemNum = pSoldier->attackSelection().weapon();

	// Flugente: check for underbarrel weapons and use that object if necessary
	OBJECTTYPE* pObjHand = TacticalActorEquipment::usedWeapon(*pSoldier, &(pSoldier->inventory()[HANDPOS]) );
	OBJECTTYPE* pObjAttHand = TacticalActorEquipment::usedWeapon(*pSoldier, &pSoldier->inventory()[ pSoldier->attackSelection().hand() ] );
	UINT16 usUBItem = TacticalActorEquipment::usedWeaponNumber(*pSoldier, &pSoldier->inventory()[ pSoldier->attackSelection().hand() ] );
	TacticalActor* pAttackTarget =
		GetJa2SoldierRepository().resolve(pSoldier->targeting().targetId().i);

	// sevenfm: reduce shock when firing gun, for autofire shots - apply once
	TacticalActor* pTarget = SimpleFindSoldier(sTargetGridNo, pSoldier->targeting().level());
	if (gGameExternalOptions.fNewSuppressionCode &&
		Item[usUBItem].usItemClass == IC_GUN && 
		pTarget && 
		(pSoldier->fireControl().burstCounter() == 1 || pSoldier->fireControl().burstCounter() == 0))
	{
		UINT16 noisefactor = GetPercentNoiseVolume(pObjHand);
		UINT8 ubDamage = Weapon[usUBItem].ubImpact;

		INT8 bShotsToFire = 1;
		if (pSoldier->fireControl().burstCounter())
		{
			bShotsToFire = pSoldier->fireControl().autofireShots() ? pSoldier->fireControl().autofireShots() : GetShotsPerBurst(pObjHand);
		}
		// calculate shock reduction value 0-50%
		UINT8 ubShockReductPercent = (50 - 400 / (bShotsToFire + 8)) * noisefactor * Weapon[usUBItem].ubAttackVolume / (50 * 100);
		if (TacticalActorWeaponHandling::isValidSecondHandShot(*pSoldier))
			ubShockReductPercent = ubShockReductPercent * 3 / 2;
		ubShockReductPercent = __min(50, ubShockReductPercent);

		pSoldier->suppression().shock() -= pSoldier->suppression().shock() * ubShockReductPercent / 100;
	}

	// CALC MUZZLE SWAY
	if ( Item[ usUBItem ].usItemClass == IC_THROWING_KNIFE )
	{
	    uiMuzzleSway = 100 - CalcThrownChanceToHit( pSoldier, sTargetGridNo, pSoldier->aiPlanning().aimTime(), pSoldier->attackSelection().shotLocation() );
	}
	else
	{
		uiMuzzleSway = 100 - CalcChanceToHitGun( pSoldier, sTargetGridNo, pSoldier->aiPlanning().aimTime(), pSoldier->attackSelection().shotLocation() );
	}

	//ATE: Added if we are in meanwhile, we always hit...
	if ( AreInMeanwhile( ) )
	{
		uiMuzzleSway = 0; // HEADROCK HAM 4: This ensures a direct shot at the target.
	}

	#ifdef JA2BETAVERSION
	if ( gfReportHitChances )
	{
		//ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"Hit chance was %ld, roll %ld (range %d)", uiHitChance, uiDiceRoll, PythSpacesAway( pSoldier->sGridNo, pSoldier->targeting().gridNo() ) );
	}
	#endif

	if (pSoldier->fireControl().burstCounter())
	{
		// auto fire
		INT8 bShotsToFire = pSoldier->fireControl().autofireShots() ? pSoldier->fireControl().autofireShots() : GetShotsPerBurst(pObjHand);

		PlayWeaponSound(pSoldier, pObjHand, pObjAttHand, usUBItem);

		// Only deduct points once for Burst and Autofire (on firing the first bullet).
		if (pSoldier->fireControl().burstCounter() == 1)
		{
			DeductPoints(pSoldier, sAPCost, iBPCost, AFTERSHOT_INTERRUPT);
		}
	}
	else
	{
		// single shot
		PlayWeaponSound(pSoldier, pObjHand, pObjAttHand, usUBItem);

		// ONLY DEDUCT FOR THE FIRST HAND when doing two-pistol attacks
		if ( !pSoldier->fireControl().barrelCounter() )
		{
			if ( TacticalActorWeaponHandling::isValidSecondHandShot(*pSoldier) && ( *pObjHand )[0]->data.gun.bGunStatus >= USABLE && ( *pObjHand )[0]->data.gun.bGunAmmoStatus > 0 )
			{
				// only deduct APs when the main gun fires
				if ( pSoldier->attackSelection().hand() == HANDPOS )
				{
					DeductPoints( pSoldier, sAPCost, iBPCost, AFTERSHOT_INTERRUPT );
				}
			}
			else
			{
				DeductPoints( pSoldier, sAPCost, iBPCost, AFTERSHOT_INTERRUPT );
			}
		}
	}

	// SANDRO - pay BP cost for weapon recoil kick
	if ( gGameExternalOptions.ubEnergyCostForWeaponRecoilKick && !IsAutoResolveActive() ) // rather not in atuoresolve, since we can't choose stance there
	{
		iBPCost = GetBPCostForRecoilkick( pSoldier ); 
		DeductPoints( pSoldier, 0, iBPCost );
	}
	
	if ( (Item[ usUBItem ].usItemClass == IC_GUN) && gGameExternalOptions.bAllowWearSuppressor )
	{
		if ( IsFlashSuppressor(pObjAttHand, pSoldier ) )
		{
			for (attachmentList::iterator iter = (*pObjAttHand)[0]->attachments.begin(); iter != (*pObjAttHand)[0]->attachments.end(); ++iter) 
			{
				if (ItemHasHiddenMuzzleFlash(iter->usItem))
				{
					OBJECTTYPE* pA=	&(*iter);
					if ( (*pA)[0]->data.objectStatus >=USABLE)
					{
						INT16 ammoReliability = Item[(*pObjAttHand)[0]->data.gun.usGunAmmoItem].bReliability;
						// HEADROCK HAM 5: Variable base chance
						INT32 depreciatetest = 0;
						if ( UsingNewCTHSystem() == true )
						{
							UINT16 usBaseChance = gGameCTHConstants.BASIC_RELIABILITY_ODDS;
							FLOAT dReliabilityRatio = 3.0f * ( (FLOAT)usBaseChance / (FLOAT)gItemSettings.usBasicDeprecateChance ); // Compare original odds to new odds.
							depreciatetest = usBaseChance + (INT16)( dReliabilityRatio * ( Item[iter->usItem].bReliability + ammoReliability ) );
						}
						else
						{
							depreciatetest = gItemSettings.usBasicDeprecateChance + 3 * ( Item[iter->usItem].bReliability + ammoReliability );
						}

						uiDepreciateTest = min( 100, max( 0, depreciatetest ) );

						if ( !PreRandom( uiDepreciateTest ) && ( (*pObjAttHand)[0]->data.objectStatus > 1) )
						{
							(*pA)[0]->data.objectStatus--;
							//ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"rel =%d ",Item[ iter->usItem ].bReliability );

							if ( Random(100) < Item[pA->usItem].usDamageChance )
							{
								(*pA)[0]->data.sRepairThreshold--;
							}
						}
					}
				}
			}
		}
	} //if ( Item[ usItemNum ].usItemClass == IC_GUN )
//ddd}

	//DIGICRAB: Barrel extender wear code
	// Relocated from CalcChanceToHitGun
	if ( Item[ usUBItem ].usItemClass == IC_GUN )
	{
		// lalien: search for barrel extender not for any item with range bonus. (else barrel extender will fall off even when none is attached)
		// silversurfer: Instead of searching for one single item we can also search for attachment class "AC_EXTENDER". 
		// With this a barrel extender doesn't need to have item ID 310 anymore.
		//OBJECTTYPE* pAttachment = FindAttachment( pObjHand, GUN_BARREL_EXTENDER );
		OBJECTTYPE* pAttachment = FindAttachmentByAttachmentClass( pObjHand, AC_EXTENDER );

		if ( pAttachment )
		{
			// reduce status and see if it falls off
			INT8 reduction = (INT8) Random( 2 );
			(*pAttachment)[0]->data.objectStatus -= reduction;

			// Flugente: reduce repair threshold
			if ( reduction > 0 && Random(100) < Item[pAttachment->usItem].usDamageChance )
			{
				(*pAttachment)[0]->data.sRepairThreshold--;
			}

			if ( (*pAttachment)[0]->data.objectStatus - Random( 35 ) - Random( 35 ) < USABLE )
			{
				//CHRISL: This setup assumes that remove() will work successfully, but if it doesn't we'll duplicate the item.
				// barrel extender falls off!
				// drop it to ground
				//AddItemToPool( pSoldier->sGridNo, pAttachment, 1, pSoldier->position().level(), 0, -1 );

				// since barrel extenders are not removable we cannot call RemoveAttachment here
				// and must create the item by hand
				//(*pInHand)[0]->attachments.remove(*pAttachment);
				//ADB ubWeight has been removed, see comments in OBJECTTYPE
				//pInHand->ubWeight = CalculateObjectWeight( pInHand );

				//CHRISL: Instead of the above, use this function which is basially redundant to what remove() does, but includes
				//	a failsafe so we don't cause an item duplication.
				for(std::list<OBJECTTYPE>::iterator iter = (*pObjHand)[0]->attachments.begin();
					iter != (*pObjHand)[0]->attachments.end(); ++iter){
						if(*iter == *pAttachment)
						{
							AddItemToPool( pSoldier->position().gridNo(), pAttachment, 1, pSoldier->position().level(), 0, -1 );

							iter = (*pObjHand)[0]->RemoveAttachmentAtIter(iter);

							break;
						}
				}

				// big penalty to hit
				// HEADROCK HAM 4: Muzzle sway INCREASES when a barrel extender falls off.
				if(uiMuzzleSway > 70)
				{
					uiMuzzleSway = 100;
				}
				else
				{
					uiMuzzleSway += 30;
				}

				// curse!
				if ( pSoldier->roster().team() == OUR_TEAM )
				{
					TacticalActorBattleSounds::play(*pSoldier,  BATTLE_SOUND_CURSE1 );

					ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, gzLateLocalizedString[ 46 ], pSoldier->GetName() );
				}
			}
		}
	}

	// Some things we don't do for knives...
	if ( Item[ usUBItem ].usItemClass != IC_THROWING_KNIFE )
	{
		// If realtime - set counter to freeup from attacking once done
		if ( ( ( gTacticalStatus.uiFlags & REALTIME ) || !( IsJa2TacticalCombatActive() ) ) )
		{

			// Set delay based on stats, weapon type, etc
			pSoldier->timing().reloadDelay()	= (INT16)( Weapon[ usUBItem ].usReloadDelay + MANDATORY_WEAPON_DELAY );

			// If a bad guy, double the delay!
			if ( (pSoldier->status().flags() & SOLDIER_ENEMY ) )
			{
				pSoldier->timing().reloadDelay()	= ( pSoldier->timing().reloadDelay() * 2 );
			}


			// slow down demo mode!
			if ( gTacticalStatus.uiFlags & DEMOMODE )
			{
				pSoldier->timing().reloadDelay() *= 2;
			}

			//pSoldier->fireControl().reloading()		= TRUE;
			//pSoldier->timing().start(SoldierTimingComponent::Timer::Reload, pSoldier->timing().reloadDelay());
		}

		// Deduct AMMO!
		DeductAmmo( pSoldier, pSoldier->attackSelection().hand() );

		// ATE: Check if we should say quote...
		if ( (*pObjHand)[0]->data.gun.ubGunShotsLeft == 0 && 
			!ItemIsRocketLauncher(usUBItem) &&
			pSoldier->roster().team() == gbPlayerNum &&
			(Chance(gGameExternalOptions.iChanceSayAnnoyingPhrase) || GetMagSize(pObjHand) > 4))
		{
			pSoldier->dialogue().queueAmmoQuote();
		}
	}
	else	//  throwing knife
	{
		fBuckshot = FALSE;
		pSoldier->renderState().hideMuzzleFlash();

		// Deduct knife from inv! (not here, later?)
	}

	if (ItemIsRocketLauncher(usUBItem))
	{
		if ( WillExplosiveWeaponFail( pSoldier, pObjHand ) )
		{
			INT16 sX, sY;
			ConvertGridNoToCenterCellXY(pSoldier->position().gridNo(), &sX, &sY);

			if ( ItemIsSingleShotRocketLauncher(usUBItem)  )
			{
				CreateItem( Item[usItemNum].discardedlauncheritem , (*pObjHand)[0]->data.objectStatus, pObjHand );
				
				// Flugente: why would we keep a piece of scrap in our hands in the first place? just drop it to the ground
				AddItemToPool( pSoldier->position().gridNo(), pObjHand, 1, pSoldier->position().level(), 0, -1 );

				// Delete object
				DeleteObj( pObjHand );

				DirtyMercPanelInterface( pSoldier, DIRTYLEVEL2 );


				if ( Item[usUBItem].usBuddyItem != 0 && Item[Item[usUBItem].usBuddyItem].usItemClass & IC_EXPLOSV )
				{
					IgniteExplosion( pSoldier->identity().id(), sX, sY, 0, pSoldier->position().gridNo(), Item[usUBItem].usBuddyItem, pSoldier->position().level() );
				}
				else
				{
					IgniteExplosion( pSoldier->identity().id(), sX, sY, 0, pSoldier->position().gridNo(), C1, pSoldier->position().level() );
				}
			}
			else
			{
				DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("StructureHit: RPG7 item: %d, Ammo: %d", usUBItem , (*pObjHand)[0]->data.gun.usGunAmmoItem ) );

				IgniteExplosion( pSoldier->identity().id(), sX, sY, 0, pSoldier->position().gridNo(), (*pObjHand)[0]->data.gun.usGunAmmoItem, pSoldier->position().level() );
				pSoldier->inventory()[pSoldier->attackSelection().hand() ][0]->data.gun.usGunAmmoItem = NONE;
			}
		  // Reduce again for attack end 'cause it has been incremented for a normal attack
		  //
			// Not anymore.  Only the attack animation was increased, and it will decrease itself.
			  DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("@@@@@@@ Freeing up attacker - ATTACK ANIMATION %s ENDED BY BAD EXPLOSIVE CHECK, Now %d", gAnimControl[ pSoldier->animationPlayback().state() ].zAnimStr, GetJa2PendingTacticalCombatActions() ) );
			  DebugAttackBusy( String("@@@@@@@ Freeing up attacker - ATTACK ANIMATION %s ENDED BY BAD EXPLOSIVE CHECK\n", gAnimControl[ pSoldier->animationPlayback().state() ].zAnimStr ) );
	//		  ReduceAttackBusyCount( pSoldier->identity().id(), FALSE );

		return( FALSE );
		}
	}

	// GET TARGET XY VALUES
	ConvertGridNoToCenterCellXY( sTargetGridNo, &sXMapPos, &sYMapPos );

	// ATE; Moved a whole blotch if logic code for finding target positions to a function
	// so other places can use it
	// If the target contains a soldier, this function determines the x,y,z coordinates of the center of the
	// targeted bodypart.
	GetTargetWorldPositions( pSoldier, sTargetGridNo, &dTargetX, &dTargetY, &dTargetZ );
	
	//////////////////////////////////////////////////////////////////////////////////////////////
	// HEADROCK HAM 4: New Shooting Mechanism
	//
	// This single function is now responsible for determining the point where the bullet will go. It adjusts
	// the target x/y/z coordinates autonomously, based on the various effects of the new shooting mechanism.
	//
	// Therefore, once we reach FireBulletGivenTarget, the coordinates passed to that function are the ABSOLUTE
	// final coordinates of the bullet, so FireBullet doesn't actually need to calculate anything beyond that except
	// the angle increments required to put the bullet through those coordinates.
	
	INT16 sApertureRatio = 0;
	if ( !AreInMeanwhile() )
	{
		AdjustTargetCenterPoint( pSoldier, sTargetGridNo, &dTargetX, &dTargetY, &dTargetZ, pObjAttHand, uiMuzzleSway, &sApertureRatio );
	}

	//////////////////////////////////////////////////////////////////////////////////////////////
	// HEADROCK HAM 4: Basic Experience Gain
	//
	// This part gives out basic experience gain for taking a shot or throwing a knife. It gives a few number of
	// "free" points for any attack, and then an additional number of points based on how difficult the shot is,
	// and how well the gun is being aimed.
	// All points given here are FAILURE type, and cannot cause level gain.
	// In addition, once the target is HIT, the shooter receives an additional number of points.

	if ( Item[ usUBItem ].usItemClass != IC_THROWING_KNIFE )
	{
		// NB bDoBurst will be 2 at this point for the first shot since it was incremented
		// above
		// HEADROCK: Actually, it's 1 for the first shot. Works fine regardless though.
		// HEADROCK HAM 4: Extra experience gain now given when the target is hit. This part only gives basic points
		// for the attack (FAILURE type).
		if ( PTR_OURTEAM && pSoldier->targeting().targetId() != NOBODY &&
			(!pSoldier->fireControl().burstCounter() || pSoldier->fireControl().burstCounter() == 2 ) &&
			(IsJa2TacticalCombatActive() ) &&
			( SoldierToSoldierBodyPartChanceToGetThrough(
				pSoldier, pAttackTarget,
				pSoldier->attackSelection().shotLocation() ) > 0 ) )
		{
			// add base pts for taking a shot, whether it hits or misses
			dExpGain = 2.0f;

			if ( TacticalActorWeaponHandling::isValidSecondHandShot(*pSoldier) && (*pObjHand)[0]->data.gun.bGunStatus >= USABLE && (*pObjHand)[0]->data.gun.bGunAmmoStatus > 0 )
			{
				// reduce exp gain for two pistol shooting since both shots give xp
				dExpGain = (dExpGain * 2) / 3;
			}

			if ( pAttackTarget->identity().bodyType() == COW ||
				pAttackTarget->identity().bodyType() == CROW )
			{
				dExpGain /= 2;
			}
			else if ( pAttackTarget->status().flags() &
					SOLDIER_VEHICLE ||
				AM_A_ROBOT( pAttackTarget ) ||
				TANK( pAttackTarget ) )
			{
				// no exp from shooting a vehicle that you can't damage and can't move!
				dExpGain = 0;
			}

			UINT16 usDextGain = (UINT16)(dExpGain / 2);
			UINT16 usAgilGain = (UINT16)(dExpGain / 2);
			UINT16 usMrksGain = 0;

			// Extra marksmanship/dexterity bonus for aiming.
			if (pSoldier->aiPlanning().aimTime())
			{
				dExpGain += 3.0f * (FLOAT)sApertureRatio / 100.0f; // At this point, usExpGain could equal up to 5.
				usDextGain += (UINT16)(dExpGain / 3);
				usMrksGain += (UINT16)((dExpGain * 2) / 3);
			}

			// DEXTERITY/AGILITY/MARKSMANSHIP GAIN: gun attack
			StatChange( pSoldier, AGILAMT, usAgilGain, FROM_FAILURE );
			StatChange( pSoldier, DEXTAMT, usDextGain, FROM_FAILURE );
			StatChange( pSoldier, MARKAMT, usMrksGain, FROM_FAILURE );
		}
	}
	else
	{
		// HEADROCK HAM 4: Extra experience gain now done when the bullet hits the target. This part only
		// gives basic experience for the attack (FAILURE type).
		// Improve for using a throwing knife....
		if (PTR_OURTEAM && pSoldier->targeting().targetId() != NOBODY)
		{
			// add base pts for taking a shot, whether it hits or misses
			dExpGain = 5.0f;

			if ( pAttackTarget->identity().bodyType() == COW ||
				pAttackTarget->identity().bodyType() == CROW )
			{
				dExpGain /= 2;
			}
			else if ( pAttackTarget->status().flags() &
					SOLDIER_VEHICLE ||
				AM_A_ROBOT( pAttackTarget ) ||
				TANK( pAttackTarget ) )
			{
				// no exp from shooting a vehicle that you can't damage and can't move!
				dExpGain = 0;
			}

			UINT16 usDextGain = (UINT16)(dExpGain / 2);
			UINT16 usAgilGain = (UINT16)(dExpGain / 2);
			UINT16 usMrksGain = 0;

			// Extra marksmanship/dexterity bonus for aiming.
			if (pSoldier->aiPlanning().aimTime())
			{
				dExpGain += 5.0f * (FLOAT)sApertureRatio / 100.0f; // At this point, usExpGain could equal up to 10.
				usDextGain += (UINT16)(dExpGain / 3);
				usMrksGain += (UINT16)((dExpGain * 2) / 3);
			}

			// DEXTERITY/AGILITY/MARKSMANSHIP GAIN: gun attack
			StatChange( pSoldier, AGILAMT, usAgilGain, FROM_FAILURE );
			StatChange( pSoldier, DEXTAMT, usDextGain, FROM_FAILURE );
			StatChange( pSoldier, MARKAMT, usMrksGain, FROM_FAILURE );
		}
	}	

	//ScreenMsg(FONT_ORANGE, MSG_INTERFACE, L"ammotype %d", Magazine[Item[(*pObjAttHand)[0]->data.gun.usGunAmmoItem].ubClassIndex].ubAmmoType);	
	if (IS_MERC_BODY_TYPE(pSoldier) &&
		pSoldier->awareness().visibility() == TRUE &&
		Item[usUBItem].usItemClass == IC_GUN &&
		!ItemIsRocketLauncher(usUBItem) &&
		strlen(AmmoTypes[Magazine[Item[(*pObjAttHand)[0]->data.gun.usGunAmmoItem].ubClassIndex].ubAmmoType].shotAnimation) > 0)
	{
		ANITILE_PARAMS	AniParams;

		FLOAT dStartZ;
		CalculateSoldierZPos(pSoldier, FIRING_POS, &dStartZ);

		INT32 sTempGridNo = NewGridNo(pSoldier->position().gridNo(), DirectionInc(pSoldier->position().direction()));
		if (gAnimControl[pSoldier->animationPlayback().state()].ubEndHeight == ANIM_PRONE && pSoldier->position().direction() % 2 == 0)
		{
			sTempGridNo = NewGridNo(sTempGridNo, DirectionInc(pSoldier->position().direction()));
		}
		INT16 sX, sY;
		ConvertGridNoToCenterCellXY(sTempGridNo, &sX, &sY);

		AniParams.sGridNo = pSoldier->position().gridNo();
		AniParams.ubLevelID = ANI_TOPMOST_LEVEL;
		AniParams.sDelay = (INT16)(100);
		AniParams.sStartFrame = 0;
		AniParams.uiFlags = ANITILE_CACHEDTILE | ANITILE_FORWARD | ANITILE_ALWAYS_TRANSLUCENT;
		AniParams.sX = sX + Random(3) - 1;
		AniParams.sY = sY + Random(3) - 1;
		AniParams.sZ = CONVERT_HEIGHTUNITS_TO_PIXELS(dStartZ);

		strncpy(AniParams.zCachedFile, AmmoTypes[Magazine[Item[(*pObjAttHand)[0]->data.gun.usGunAmmoItem].ubClassIndex].ubAmmoType].shotAnimation, MAX_ANIMATION_FILENAME_LEN);
		CreateAnimationTile(&AniParams);
	}

	/////////////////////////////// Fire bullet at the target coordinates.
	//hayden
	if((is_server && pSoldier->identity().id()<120) || (!is_server && is_client && pSoldier->identity().id()<20) || (!is_server && !is_client) )
	{
		FireBulletGivenTarget( pSoldier, dTargetX, dTargetY, dTargetZ, usUBItem, sApertureRatio, fBuckshot, FALSE );
	}
	else
	{
		FireBulletGivenTarget( pSoldier, dTargetX, dTargetY, dTargetZ, usUBItem, sApertureRatio, fBuckshot, TRUE );
	}
	//bottom one is fake (ie not in my control)

	ubVolume = Weapon[ usUBItem ].ubAttackVolume;

	if ( Item[ usItemNum ].usItemClass == IC_THROWING_KNIFE )
	{
		// Here, remove the knife...	or (for now) rocket launcher
		pSoldier->inventory()[ HANDPOS ].RemoveObjectsFromStack(1);
		//shadooow: if we have another throwing knife in second hand, move it to main hand
		if (pSoldier->inventory()[SECONDHANDPOS].exists() && (Item[pSoldier->inventory()[SECONDHANDPOS].usItem].usItemClass & IC_THROWING_KNIFE))
		{
			SwapObjs(pSoldier, SECONDHANDPOS, HANDPOS, TRUE);
		}
		DirtyMercPanelInterface( pSoldier, DIRTYLEVEL2 );
	}
	else if (ItemIsRocketLauncher(usUBItem))
	{
		if ( ItemIsSingleShotRocketLauncher(usUBItem) )
		{
			CreateItem( Item[usUBItem].discardedlauncheritem, (*pObjHand)[0]->data.objectStatus, pObjHand );
			
			// Flugente: why would we keep a piece of scrap in our ahnds in the first place? just drop it to the ground
			AddItemToPool( pSoldier->position().gridNo(), pObjHand, 1, pSoldier->position().level(), 0, -1 );

			// Delete object
			DeleteObj( pObjHand );

			DirtyMercPanelInterface( pSoldier, DIRTYLEVEL2 );
		}

		// Direction to center of explosion
		ubDirection = gOppositeDirection[ pSoldier->position().direction() ];
		sNewGridNo  = NewGridNo( pSoldier->position().gridNo(), (UINT16)(1 * DirectionInc( ubDirection ) ) );

		// Check if a person exists here and is not prone....
		ubMerc = WhoIsThere2( sNewGridNo, pSoldier->position().level() );

		if ( ubMerc != NOBODY )
		{
			TacticalActor* exhaustTarget =
				GetJa2SoldierRepository().resolve(ubMerc.i);
			if ( gAnimControl[ exhaustTarget->animationPlayback().state() ].ubHeight !=
				ANIM_PRONE )
			{
				// Increment attack counter...
//				GetJa2PendingTacticalCombatActions()++;
				DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("Incrementing Attack: Exaust from LAW", GetJa2PendingTacticalCombatActions() ) );
				DebugAttackBusy( "Incrementing Attack: Exaust from LAW\n" );

				TacticalActorDamageResolution::applyHit(*exhaustTarget,
					MINI_GRENADE, 10, 200,
					pSoldier->position().direction(), 0,
					pSoldier->identity().id(), 0, ANIM_CROUCH, 0,
					sNewGridNo);
			}
		}
	}
	else
	{
		// Snap: get cumulative noise reduction from the weapon and its attachments
		UINT16 noisefactor = GetPercentNoiseVolume( pObjAttHand );
		if ( ubVolume * noisefactor > 25000 )
		{ // Snap: hack this to prevent overflow (damn miserly programmers!)
			ubVolume = 250;
		}
		else
		{
			ubVolume = __max( 1, ( ubVolume * GetPercentNoiseVolume( pObjAttHand ) ) / 100 );
		}
	}

	MakeNoise( pSoldier->identity().id(), pSoldier->position().gridNo(), pSoldier->position().level(), pSoldier->position().terrainType(), ubVolume, NOISE_GUNFIRE );

	// Flugente: if we fire multiple barrels, only do this on first one
	if ( pSoldier->fireControl().burstCounter() && !pSoldier->fireControl().barrelCounter() )
	{
		// done, if bursting, increment
		pSoldier->fireControl().burstCounter()++;
	}

	INT16 iOverheatReliabilityMalus = 0;
	// Flugente: Increase Weapon Temperature
	if ( gGameExternalOptions.fWeaponOverheating )
	{
		FLOAT overheatjampercentage = GetGunOverheatDamagePercentage( pObjAttHand );		// ... how much above the gun's usOverheatingDamageThreshold are we? ...

		if ( overheatjampercentage > 1.0 )
			iOverheatReliabilityMalus = (INT16)floor(overheatjampercentage*overheatjampercentage);
	}

	GunIncreaseHeat( pObjAttHand, pSoldier );

	// Flugente: campaign stats
	gCurrentIncident.AddStat( pSoldier, CAMPAIGNHISTORY_TYPE_SHOT );

	if ( Weapon[Item[(pObjAttHand)->usItem].ubClassIndex].ubWeaponType == GUN_SN_RIFLE )
	{
		if ( pSoldier->roster().team() == OUR_TEAM || pSoldier->roster().team() == MILITIA_TEAM )
			gCurrentIncident.usIncidentFlags |= INCIDENT_SNIPERS_PLAYERSIDE;
		else
			gCurrentIncident.usIncidentFlags |= INCIDENT_SNIPERS_ENEMY;
	}

	// CJC: since jamming is no longer affected by reliability, increase chance of status going down for really unreliabile guns
 	//INT16 ammoReliability = 0; // Madd: ammo reliability affects gun

	//if ( Item[usItemNum].usItemClass == IC_GUN )
	//{
	//	OBJECTTYPE *pGun = &(pSoldier->inventory()[pSoldier->attackSelection().hand()]);
	//	ammoReliability = Item[(*pGun)[0]->data.gun.usGunAmmoItem].bReliability;
	//}

	// silversurfer: Gun status now represents dirt. Shots can increase dirt level.
	// Some guns are more susceptible to dirt than others.
	FLOAT dirtincreasefactor = GetItemDirtIncreaseFactor( pObjAttHand, TRUE );			// ... get dirt increase factor ...

	// get sector-specific dirt threshold
	UINT16 sectormod = 0;
	UINT8 ubSectorId = SECTOR(gWorldSectorX, gWorldSectorY);	
	if ( gbWorldSectorZ > 0 )
		sectormod = 100;
	else if ( ubSectorId >= 0 && ubSectorId < 256  )
	{
		sectormod = SectorExternalData[ubSectorId][gbWorldSectorZ].usNaturalDirt;
		// half dirt value if we are in a building (room)
		if ( InARoom( pSoldier->position().gridNo(), NULL ) )
			sectormod /= 2;
	}

	// the current sector determines how likely it is that dirt increases
	dirtincreasefactor = __max( 1.0f, (dirtincreasefactor * (FLOAT)sectormod / 5000.0f) );

	// weather also plays a role. A sand storm doesn't help keep our guns clean.
	switch ( SectorInfo[SECTOR( pSoldier->deployment().sectorX(), pSoldier->deployment().sectorY() )].usWeather )
	{
		case WEATHER_FORECAST_NORMAL:
			break;

		case WEATHER_FORECAST_RAIN:
			break;

		case WEATHER_FORECAST_THUNDERSHOWERS:
			dirtincreasefactor *= 1.2f;
			break;

		case WEATHER_FORECAST_SNOW:
			dirtincreasefactor *= 1.1f;
			break;

		case WEATHER_FORECAST_SANDSTORM:
			dirtincreasefactor *= 2.0f;
			break;

		default:
			break;
	}

	// Flugente: Added a malus to reliability for overheated guns
	// HEADROCK HAM 5: Variable NCTH base change
	INT32 depreciatetest = 0;
	if ( UsingNewCTHSystem() == true )
	{
		UINT16 usBaseChance = gGameCTHConstants.BASIC_RELIABILITY_ODDS;
		FLOAT dReliabilityRatio = 3.0f * ( (FLOAT)usBaseChance / (FLOAT)gItemSettings.usBasicDeprecateChance ); // Compare original odds to new odds.
		depreciatetest = ( usBaseChance + (INT16)( dReliabilityRatio * GetReliability( &( pSoldier->inventory()[pSoldier->attackSelection().hand()] ) ) - iOverheatReliabilityMalus ) ) / dirtincreasefactor;
	}
	else
	{
		depreciatetest = ( gItemSettings.usBasicDeprecateChance + 3 * GetReliability( pObjAttHand ) - iOverheatReliabilityMalus ) / dirtincreasefactor;
	}

	uiDepreciateTest = min( 100, max( 0, depreciatetest ) );

	if ( !PreRandom( uiDepreciateTest ) && ( (*pObjAttHand)[0]->data.objectStatus > 1) )
	{
		if (AM_A_ROBOT(pSoldier) && HasItemFlag(pSoldier->inventory()[ROBOT_UTILITY_SLOT].usItem, CLEANING_KIT))
		{
			OBJECTTYPE* pRobotCleaningKit = &pSoldier->inventory()[ROBOT_UTILITY_SLOT];
			if ((*pRobotCleaningKit)[0]->data.objectStatus > 0)
			{
				(*pRobotCleaningKit)[0]->data.objectStatus--;
				if ((*pRobotCleaningKit)[0]->data.objectStatus <= 0)
				{
					ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, szRobotText[ROBOT_TEXT_CLEANING_KIT_DEPLETED] );
					pRobotCleaningKit->RemoveObjectsFromStack(1);
				}
			}
			else
			{
				(*pObjAttHand)[0]->data.objectStatus--;
			}
		}
		else
		{
			(*pObjAttHand)[0]->data.objectStatus--;
		}
	}

	// reduce monster smell (gunpowder smell)
	if ( pSoldier->perception().monsterSmell() > 0 && Random( 2 ) == 0 )
	{
		pSoldier->perception().monsterSmell()--;
	}

//<SB> manual recharge
	if (Weapon[Item[usUBItem].ubClassIndex].APsToReloadManually > 0)
		(*pObjAttHand)[0]->data.gun.ubGunState &= ~GS_CARTRIDGE_IN_CHAMBER;
//<SB>
	DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("UseGun: done"));
	return( TRUE );
}

// Flugente: functions for using several barrels at once
UINT8 GetNextBarrelMode( UINT16 usItem, UINT8 aBarrelMode )
{
	if ( ( Item[usItem].usItemClass & IC_BOBBY_GUN ) )
	{
		std::vector<UINT8> tmp = Weapon[Item[usItem].ubClassIndex].barrelconfigurations;

		for ( std::vector<UINT8>::iterator it = tmp.begin(); it != tmp.end(); ++it )
		{
			if ( ( *it ) > aBarrelMode )
				return ( *it );
		}

		// if nothing was found, take the first result
		if ( !tmp.empty() )
			return tmp[0];
	}

	return 1;
}

// Flugente: return a number of barrels this gun can fire, equal or below aBarrelMode 
UINT8 GetFittingBarrelMode( UINT16 usItem, UINT8 aBarrelMode )
{
	UINT8 bestfound = 1;

	if ( ( Item[usItem].usItemClass & IC_BOBBY_GUN ) )
	{
		std::vector<UINT8> tmp = Weapon[Item[usItem].ubClassIndex].barrelconfigurations;

		for ( std::vector<UINT8>::reverse_iterator it = tmp.rbegin(); it != tmp.rend(); ++it )
		{
			if ( ( *it ) == aBarrelMode )
				return ( *it );

			if ( ( *it ) < aBarrelMode )
			{
				if ( ( *it ) > bestfound )
					bestfound = ( *it );
			}
		}
	}

	return bestfound;
}

bool HasSeveralBarrelConfigurations( UINT16 usItem )
{
	if ( ( Item[usItem].usItemClass & IC_BOBBY_GUN ) )
	{
		return (Weapon[Item[usItem].ubClassIndex].barrelconfigurations.size() > 1);
	}

	return false;
}

// Flugente: this function calls UseGun and handles the firing of severeal shots at once
BOOLEAN UseGunWrapper( TacticalActor *pSoldier, INT32 sTargetGridNo )
{
	// determine how many barrels to fire - if we want more than 1, check whether the gun supports this, if not, adjust
	UINT8 barrelstofire = 1;
	pSoldier->fireControl().selectBarrelMode( max( 1, pSoldier->fireControl().barrelMode() ) );
	if ( pSoldier->fireControl().barrelMode() > barrelstofire )
	{
		// determine how many barrels the gun can fire in the first place (we need this check in case the weapon changed in our hands or we firing a different weapon from the second hand)
		OBJECTTYPE* pObjUsed = TacticalActorEquipment::usedWeapon(*pSoldier, &pSoldier->inventory()[pSoldier->attackSelection().hand()] );
		
		barrelstofire = GetFittingBarrelMode( pObjUsed->usItem, pSoldier->fireControl().barrelMode() );

		// limit shots by ammo
		barrelstofire = min( barrelstofire, ( *pObjUsed )[0]->data.gun.ubGunShotsLeft );
	}
	
	for ( pSoldier->fireControl().barrelCounter() = 0; pSoldier->fireControl().barrelCounter() < barrelstofire; ++pSoldier->fireControl().barrelCounter() )
	{
		UseGun( pSoldier, sTargetGridNo );		
	}

	return TRUE;
}

BOOLEAN UseGun( TacticalActor *pSoldier , INT32 sTargetGridNo )
{
	if(UsingNewCTHSystem() == true)
		return UseGunNCTH(pSoldier, sTargetGridNo);

	UINT32		uiHitChance, uiDiceRoll;
	INT16		sXMapPos, sYMapPos;
	INT16		sAPCost;
	INT32		iBPCost;
	FLOAT		dTargetX;
	FLOAT		dTargetY;
	FLOAT		dTargetZ;
	UINT16		usItemNum;
	BOOLEAN		fBuckshot;
	UINT8		ubVolume;
//	CHAR8		zBurstString[512];
	UINT8		ubDirection;
	INT32		sNewGridNo;
	SoldierID	ubMerc;
	BOOLEAN		fGonnaHit = FALSE;
	UINT16		usExpGain = 0;
	UINT32		uiDepreciateTest;

	DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("UseGun") );
	// Deduct points!
	sAPCost = CalcTotalAPsToAttack( pSoldier, sTargetGridNo, FALSE, pSoldier->aiPlanning().aimTime() );
	// SANDRO: get BP cost for weapon manipulating
	if ( gGameExternalOptions.ubEnergyCostForWeaponWeight && !IsAutoResolveActive() ) // rather not in atuoresolve, since we can't choose stance there
		iBPCost = sAPCost * GetBPCostPer10APsForGunHolding( pSoldier ) / 10;
	else 
		iBPCost = 0;

	// Flugente: check for underbarrel weapons and use that object if necessary
	OBJECTTYPE* pObjUsed = TacticalActorEquipment::usedWeapon(*pSoldier, &pSoldier->inventory()[pSoldier->attackSelection().hand()] );
	UINT16 usUBItem = TacticalActorEquipment::usedWeaponNumber(*pSoldier, &pSoldier->inventory()[pSoldier->attackSelection().hand()] );

	// sevenfm:for PlayWeaponSound
	OBJECTTYPE* pObjHand = TacticalActorEquipment::usedWeapon(*pSoldier, &(pSoldier->inventory()[HANDPOS]));
	OBJECTTYPE* pObjAttHand = TacticalActorEquipment::usedWeapon(*pSoldier, &pSoldier->inventory()[pSoldier->attackSelection().hand()]);
	TacticalActor* pAttackTarget =
		GetJa2SoldierRepository().resolve(pSoldier->targeting().targetId().i);

	usItemNum = pSoldier->attackSelection().weapon();

	// sevenfm: reduce shock when firing gun, for autofire shots - apply once
	TacticalActor* pTarget = SimpleFindSoldier(sTargetGridNo, pSoldier->targeting().level());
	if (gGameExternalOptions.fNewSuppressionCode &&
		Item[usUBItem].usItemClass == IC_GUN && 
		pTarget && 
		(pSoldier->fireControl().burstCounter() == 1 || pSoldier->fireControl().burstCounter() == 0))
	{
		UINT16 noisefactor = GetPercentNoiseVolume(pObjUsed);
		UINT8 ubDamage = Weapon[usUBItem].ubImpact;

		INT8 bShotsToFire = 1;
		if (pSoldier->fireControl().burstCounter())
		{
			bShotsToFire = pSoldier->fireControl().autofireShots() ? pSoldier->fireControl().autofireShots() : GetShotsPerBurst(pObjUsed);
		}
		// calculate shock reduction value 0-50%
		UINT8 ubShockReductPercent = (50 - 400 / (bShotsToFire + 8)) * noisefactor * Weapon[usUBItem].ubAttackVolume / (50 * 100);
		if (TacticalActorWeaponHandling::isValidSecondHandShot(*pSoldier))
			ubShockReductPercent = ubShockReductPercent * 3 / 2;
		ubShockReductPercent = __min(50, ubShockReductPercent);

		pSoldier->suppression().shock() -= pSoldier->suppression().shock() * ubShockReductPercent / 100;
	}

	// DEDUCT APs
	if (pSoldier->fireControl().burstCounter())
	{
		// auto fire
		INT8 bShotsToFire = pSoldier->fireControl().autofireShots() ? pSoldier->fireControl().autofireShots() : GetShotsPerBurst(pObjUsed);

		PlayWeaponSound(pSoldier, pObjHand, pObjAttHand, usUBItem);

		// ONly deduct points once
		if (pSoldier->fireControl().burstCounter() == 1)
		{
			DeductPoints(pSoldier, sAPCost, iBPCost, AFTERSHOT_INTERRUPT);
		}

	}
	else
	{
		// single shot

		PlayWeaponSound(pSoldier, pObjHand, pObjAttHand, usUBItem);

		// ONLY DEDUCT FOR THE FIRST HAND when doing two-pistol attacks
		if ( !pSoldier->fireControl().barrelCounter() )
		{
			if ( TacticalActorWeaponHandling::isValidSecondHandShot(*pSoldier) && ( *pObjUsed )[0]->data.gun.bGunStatus >= USABLE && ( *pObjUsed )[0]->data.gun.bGunAmmoStatus > 0 )
			{
				// only deduct APs when the main gun fires
				if ( pSoldier->attackSelection().hand() == HANDPOS )
				{
					DeductPoints( pSoldier, sAPCost, iBPCost, AFTERSHOT_INTERRUPT );
				}
			}
			else
			{
				DeductPoints( pSoldier, sAPCost, iBPCost, AFTERSHOT_INTERRUPT );
			}
		}
	}

	// SANDRO: pay BP cost for weapon recoil kick
	if ( gGameExternalOptions.ubEnergyCostForWeaponRecoilKick && !IsAutoResolveActive() ) // rather not in atuoresolve, since we can't choose stance there
	{
		iBPCost = GetBPCostForRecoilkick( pSoldier ); 
		DeductPoints( pSoldier, 0, iBPCost );
	}		

	// CALC CHANCE TO HIT
	if ( Item[ usUBItem ].usItemClass == IC_THROWING_KNIFE )
	{
	  uiHitChance = CalcThrownChanceToHit( pSoldier, sTargetGridNo, pSoldier->aiPlanning().aimTime(), pSoldier->attackSelection().shotLocation() );
	}
	else
	{
		fCalculateCTHDuringGunfire = TRUE;
		uiHitChance = CalcChanceToHitGun( pSoldier, sTargetGridNo, pSoldier->aiPlanning().aimTime(), pSoldier->attackSelection().shotLocation() );
		//CHRISL:
		//pSoldier->CTH.push_back(uiHitChance);
		//if(pSoldier->fireControl().autofireShots() == pSoldier->fireControl().burstCounter() && pSoldier->CTH.size() > 0)
		//	pSoldier->CTH.clear();
	}
	fCalculateCTHDuringGunfire = FALSE;

//ddd{ muzzle flash objects wearing. silencer
	if ( (Item[ usUBItem ].usItemClass == IC_GUN) && gGameExternalOptions.bAllowWearSuppressor )
	{
		if ( IsFlashSuppressor(pObjUsed, pSoldier ) )
		{
			for (attachmentList::iterator iter = (*pObjUsed)[0]->attachments.begin(); iter != (*pObjUsed)[0]->attachments.end(); ++iter) 
			{
				if (ItemHasHiddenMuzzleFlash(iter->usItem))
				{
					OBJECTTYPE* pA=	&(*iter);
					if ( (*pA)[0]->data.objectStatus >=USABLE)
					{
						INT16 ammoReliability = Item[(*pObjUsed)[0]->data.gun.usGunAmmoItem].bReliability;
						// HEADROCK HAM 5: Variable base chance
						INT32 depreciatetest = 0;
						if ( UsingNewCTHSystem() == true )
						{
							UINT16 usBaseChance = gGameCTHConstants.BASIC_RELIABILITY_ODDS;
							FLOAT dReliabilityRatio = 3.0f * ( (FLOAT)usBaseChance / (FLOAT)gItemSettings.usBasicDeprecateChance ); // Compare original odds to new odds.
							depreciatetest = usBaseChance + (INT16)( dReliabilityRatio * ( Item[iter->usItem].bReliability + ammoReliability ) );
						}
						else
						{
							depreciatetest = gItemSettings.usBasicDeprecateChance + 3 * ( Item[iter->usItem].bReliability + ammoReliability );
						}

						uiDepreciateTest = min( 100, max( 0, depreciatetest ) );

						if ( !PreRandom( uiDepreciateTest ) && ( (*pObjUsed)[0]->data.objectStatus > 1) )
						{
							(*pA)[0]->data.objectStatus--;
							//ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"rel =%d ",Item[ iter->usItem ].bReliability );

							// Flugente: reduce repair threshold
							if ( Random(100) < Item[pA->usItem].usDamageChance )
							{
								(*pA)[0]->data.sRepairThreshold--;
							}
						}
					}
				}
			}
		}
	} //if ( Item[ usItemNum ].usItemClass == IC_GUN )
//ddd}

	//DIGICRAB: Barrel extender wear code
	// Relocated from CalcChanceToHitGun
	if ( Item[ usUBItem ].usItemClass == IC_GUN )
	{
		// lalien: search for barrel extender not for any item with range bonus. (else barrel extender will fall off even when none is attached)
		// silversurfer: Instead of searching for one single item we can also search for attachment class "AC_EXTENDER". 
		// With this a barrel extender doesn't need to have item ID 310 anymore.
		//OBJECTTYPE* pAttachment = FindAttachment( pObjUsed, GUN_BARREL_EXTENDER );
		OBJECTTYPE* pAttachment = FindAttachmentByAttachmentClass( pObjUsed, AC_EXTENDER );

		// FindAttachmentByAttachmentClass returns NULL when the gun has no such
		// attachment (here: no barrel extender) -- guard before dereferencing.
		if ( pAttachment && pAttachment->exists() )
		{
			// reduce status and see if it falls off
			INT8 reduction = (INT8) Random( 2 );
			(*pAttachment)[0]->data.objectStatus -= reduction;

			// Flugente: reduce repair threshold
			if ( reduction > 0 && Random(100) < Item[pAttachment->usItem].usDamageChance )
			{
				(*pAttachment)[0]->data.sRepairThreshold--;
			}

			if ( (*pAttachment)[0]->data.objectStatus - Random( 35 ) - Random( 35 ) < USABLE )
			{
				//CHRISL: This setup assumes that remove() will work successfully, but if it doesn't we'll duplicate the item.
				// barrel extender falls off!
				// drop it to ground
				//AddItemToPool( pSoldier->sGridNo, pAttachment, 1, pSoldier->position().level(), 0, -1 );

				// since barrel extenders are not removable we cannot call RemoveAttachment here
				// and must create the item by hand
				//(*pInHand)[0]->attachments.remove(*pAttachment);
				//ADB ubWeight has been removed, see comments in OBJECTTYPE
				//pInHand->ubWeight = CalculateObjectWeight( pInHand );

				//CHRISL: Instead of the above, use this function which is basially redundant to what remove() does, but includes
				//	a failsafe so we don't cause an item duplication.
				for(std::list<OBJECTTYPE>::iterator iter = (*pObjUsed)[0]->attachments.begin();
					iter != (*pObjUsed)[0]->attachments.end(); ++iter){
						if(*iter == *pAttachment)
						{
							AddItemToPool( pSoldier->position().gridNo(), pAttachment, 1, pSoldier->position().level(), 0, -1 );

							iter = (*pObjUsed)[0]->RemoveAttachmentAtIter(iter);

							break;
						}
				}

				// big penalty to hit
				// WDS 07/06/2008 fix randoms
				//if(uiHitChance < 30)
				// HEADROCK: Altered formula to accept variable MINIMUM CTH.
				//if(uiHitChance <= 30)
				//	uiHitChance = MINCHANCETOHIT;
				//else
				//	uiHitChance -= 30;
				if(uiHitChance <= (UINT16)(__max(30, gGameExternalOptions.ubMinimumCTH + 30)))
				{
					uiHitChance = gGameExternalOptions.ubMinimumCTH ;
				}
				else
				{
					uiHitChance -= 30;
				}

				// curse!
				if ( pSoldier->roster().team() == OUR_TEAM )
				{
					TacticalActorBattleSounds::play(*pSoldier,  BATTLE_SOUND_CURSE1 );

					ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, gzLateLocalizedString[ 46 ], pSoldier->GetName() );
				}
			}
		}
	}


	//ATE: Added if we are in meanwhile, we always hit...
	if ( AreInMeanwhile( ) )
	{
		uiHitChance = 100;
	}

	// ROLL DICE
	uiDiceRoll = PreRandom( 100 );

	#ifdef JA2BETAVERSION
	if ( gfReportHitChances )
	{
		ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"Hit chance was %ld, roll %ld (range %d)", uiHitChance, uiDiceRoll, PythSpacesAway( pSoldier->position().gridNo(), pSoldier->targeting().gridNo() ) );
	}
	#endif

	// WDS 07/06/2008 fix randoms
	//fGonnaHit = uiDiceRoll <= uiHitChance;
	fGonnaHit = uiDiceRoll < uiHitChance;
	if(uiDiceRoll == uiHitChance)//dnl ch60 011109 Fix uiDiceRoll==uiHitChance which always result in hit regard fGonnaHit is FALSE
		++uiDiceRoll;

	// GET TARGET XY VALUES
    ConvertGridNoToCenterCellXY( sTargetGridNo, &sXMapPos, &sYMapPos );

	// ATE; Moved a whole blotch if logic code for finding target positions to a function
	// so other places can use it
	GetTargetWorldPositions( pSoldier, sTargetGridNo, &dTargetX, &dTargetY, &dTargetZ );

	// Some things we don't do for knives...
	if ( Item[ usUBItem ].usItemClass != IC_THROWING_KNIFE )
	{
		// If realtime - set counter to freeup from attacking once done
		if ( ( ( gTacticalStatus.uiFlags & REALTIME ) || !( IsJa2TacticalCombatActive() ) ) )
		{

			// Set delay based on stats, weapon type, etc
			pSoldier->timing().reloadDelay()	= (INT16)( Weapon[ usUBItem ].usReloadDelay + MANDATORY_WEAPON_DELAY );

			// If a bad guy, double the delay!
			if ( (pSoldier->status().flags() & SOLDIER_ENEMY ) )
			{
				pSoldier->timing().reloadDelay()	= ( pSoldier->timing().reloadDelay() * 2 );
			}


			// slow down demo mode!
			if ( gTacticalStatus.uiFlags & DEMOMODE )
			{
				pSoldier->timing().reloadDelay() *= 2;
			}

			//pSoldier->fireControl().reloading()		= TRUE;
			//pSoldier->timing().start(SoldierTimingComponent::Timer::Reload, pSoldier->timing().reloadDelay());
		}

		// Deduct AMMO!
		DeductAmmo( pSoldier, pSoldier->attackSelection().hand() );

		// ATE: Check if we should say quote...		
		if ( (*pObjUsed)[0]->data.gun.ubGunShotsLeft == 0 && 
			!ItemIsRocketLauncher(usUBItem) &&
			pSoldier->roster().team() == gbPlayerNum &&
			(Chance(gGameExternalOptions.iChanceSayAnnoyingPhrase) || GetMagSize(pObjUsed) > 4))
		{
			pSoldier->dialogue().queueAmmoQuote();
		}
		// NB bDoBurst will be 2 at this point for the first shot since it was incremented
		// above
		if ( PTR_OURTEAM && pSoldier->targeting().targetId() != NOBODY &&
			(!pSoldier->fireControl().burstCounter() || pSoldier->fireControl().burstCounter() == 2 ) &&
			(IsJa2TacticalCombatActive() ) &&
			( SoldierToSoldierBodyPartChanceToGetThrough(
				pSoldier, pAttackTarget,
				pSoldier->attackSelection().shotLocation() ) > 0 ) )
		{
			if ( fGonnaHit )
			{
				// grant extra exp for hitting a difficult target
				usExpGain += (UINT8) (100 - uiHitChance) / 25;

				if ( pSoldier->aiPlanning().aimTime() && !pSoldier->fireControl().burstCounter() )
				{
					// gain extra exp for aiming, up to the amount from
					// the difficulty of the shot
					usExpGain += __min( pSoldier->aiPlanning().aimTime(), usExpGain );
				}

				// base pts extra for hitting
				usExpGain	+= 3;
			}

			// add base pts for taking a shot, whether it hits or misses
			usExpGain += 3;

			if ( TacticalActorWeaponHandling::isValidSecondHandShot(*pSoldier) && pSoldier->inventory()[ HANDPOS ][0]->data.gun.bGunStatus >= USABLE && (*pObjUsed)[0]->data.gun.bGunAmmoStatus > 0 )
			{
				// reduce exp gain for two pistol shooting since both shots give xp
				usExpGain = (usExpGain * 2) / 3;
			}

			if ( pAttackTarget->identity().bodyType() == COW ||
				pAttackTarget->identity().bodyType() == CROW )
			{
				usExpGain /= 2;
			}
			else if ( pAttackTarget->status().flags() &
					SOLDIER_VEHICLE ||
				AM_A_ROBOT( pAttackTarget ) ||
				TANK( pAttackTarget ) )
			{
				// no exp from shooting a vehicle that you can't damage and can't move!
				usExpGain = 0;
			}

			// MARKSMANSHIP GAIN: gun attack
			StatChange( pSoldier, MARKAMT, usExpGain, ( UINT8 )( fGonnaHit ? FALSE : FROM_FAILURE ) );
		}

		// set buckshot and muzzle flash
		fBuckshot = FALSE;
		if (!CREATURE_OR_BLOODCAT( pSoldier ) )
		{
			if ( IsFlashSuppressor( pObjUsed, pSoldier ) )
				pSoldier->renderState().hideMuzzleFlash();
			else
				pSoldier->renderState().showMuzzleFlash();

			DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("UseGun: Muzzle flash = %d",pSoldier->renderState().muzzleFlashVisible()));
						
			if ( AmmoTypes[(*pObjUsed)[0]->data.gun.ubGunAmmoType].numberOfBullets > 1 )
				fBuckshot = TRUE;

			//switch ( pSoldier->inventory()[ pSoldier->attackSelection().hand() ][0]->data.gun.ubGunAmmoType )
			//{
			//	case AMMO_BUCKSHOT:
			//		fBuckshot = TRUE;
			//		break;
			//	case AMMO_SLEEP_DART:
			//		pSoldier->renderState().hideMuzzleFlash();
			//		break;
			//	default:
			//		break;
			//}
		}
	}
	else	//  throwing knife
	{
		fBuckshot = FALSE;
		pSoldier->renderState().hideMuzzleFlash();

		// Deduct knife from inv! (not here, later?)

		// Improve for using a throwing knife....
		if (PTR_OURTEAM && pSoldier->targeting().targetId() != NOBODY)
		{
			if ( fGonnaHit )
			{
				// grant extra exp for hitting a difficult target
				usExpGain += (UINT8) (100 - uiHitChance) / 10;

				if (pSoldier->aiPlanning().aimTime())
				{
					// gain extra exp for aiming, up to the amount from
					// the difficulty of the throw
					usExpGain += ( 2 * __min( pSoldier->aiPlanning().aimTime(), usExpGain ) );
				}

				// base pts extra for hitting
				usExpGain	+= 10;
			}

			// add base pts for taking a shot, whether it hits or misses
			usExpGain += 10;

			if ( pAttackTarget->identity().bodyType() == COW ||
				pAttackTarget->identity().bodyType() == CROW )
			{
				usExpGain /= 2;
			}
			else if ( pAttackTarget->status().flags() &
					SOLDIER_VEHICLE ||
				AM_A_ROBOT( pAttackTarget ) ||
				TANK( pAttackTarget ) )
			{
				// no exp from shooting a vehicle that you can't damage and can't move!
				usExpGain = 0;
			}

			// MARKSMANSHIP/DEXTERITY GAIN: throwing knife attack
			StatChange( pSoldier, MARKAMT, ( UINT16 )( usExpGain / 2 ), ( UINT8 )( fGonnaHit ? FALSE : FROM_FAILURE ) );
			StatChange( pSoldier, DEXTAMT, ( UINT16 )( usExpGain / 2 ), ( UINT8 )( fGonnaHit ? FALSE : FROM_FAILURE ) );
		}
	}

	if (ItemIsRocketLauncher(usUBItem))
	{
		if ( WillExplosiveWeaponFail( pSoldier, pObjUsed ) )
		{
			INT16 sX, sY;
			ConvertGridNoToCenterCellXY(pSoldier->position().gridNo(), &sX, &sY);

			if ( ItemIsSingleShotRocketLauncher(usUBItem)  )
			{
				CreateItem( Item[usUBItem].discardedlauncheritem , (*pObjUsed)[0]->data.objectStatus, pObjUsed );
				
				// Flugente: why would we keep a piece of scrap in our ahnds in the first place? just drop it to the ground
				AddItemToPool( pSoldier->position().gridNo(), pObjUsed, 1, pSoldier->position().level(), 0, -1 );

				// Delete object
				DeleteObj( pObjUsed );

				DirtyMercPanelInterface( pSoldier, DIRTYLEVEL2 );


				if ( Item[usUBItem].usBuddyItem != 0 && Item[Item[usUBItem].usBuddyItem].usItemClass & IC_EXPLOSV )
				{
					IgniteExplosion( pSoldier->identity().id(), sX, sY, 0, pSoldier->position().gridNo(), C1, pSoldier->position().level() );
				}
				else
				{
					IgniteExplosion( pSoldier->identity().id(), sX, sY, 0, pSoldier->position().gridNo(), C1, pSoldier->position().level() );
				}
			}
			else
			{
				DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("StructureHit: RPG7 item: %d, Ammo: %d", usUBItem , (*pObjUsed)[0]->data.gun.usGunAmmoItem ) );

				IgniteExplosion( pSoldier->identity().id(), sX, sY, 0, pSoldier->position().gridNo(), (*pObjUsed)[0]->data.gun.usGunAmmoItem, pSoldier->position().level() );
			
				OBJECTTYPE * pLaunchable = FindLaunchableAttachment( pObjUsed, usUBItem );
				if(pLaunchable)
				{
					(*pObjUsed)[0]->data.gun.usGunAmmoItem = pLaunchable->usItem;
				} 
				else 
				{
					(*pObjUsed)[0]->data.gun.usGunAmmoItem = NONE;
				}
			}
		    // Reduce again for attack end 'cause it has been incremented for a normal attack
		    //
			// Not anymore.  Only the attack animation was increased, and it will decrease itself.
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("@@@@@@@ Freeing up attacker - ATTACK ANIMATION %s ENDED BY BAD EXPLOSIVE CHECK, Now %d", gAnimControl[ pSoldier->animationPlayback().state() ].zAnimStr, GetJa2PendingTacticalCombatActions() ) );
			DebugAttackBusy( String("@@@@@@@ Freeing up attacker - ATTACK ANIMATION %s ENDED BY BAD EXPLOSIVE CHECK\n", gAnimControl[ pSoldier->animationPlayback().state() ].zAnimStr ) );
			//ReduceAttackBusyCount( pSoldier->identity().id(), FALSE );

		  return( FALSE );
		}
	}

	//ScreenMsg(FONT_ORANGE, MSG_INTERFACE, L"ammotype %d", Magazine[Item[(*pObjAttHand)[0]->data.gun.usGunAmmoItem].ubClassIndex].ubAmmoType);
	if (IS_MERC_BODY_TYPE(pSoldier) &&
		pSoldier->awareness().visibility() == TRUE &&
		Item[usUBItem].usItemClass == IC_GUN &&
		!ItemIsRocketLauncher(usUBItem) &&
		strlen(AmmoTypes[Magazine[Item[(*pObjAttHand)[0]->data.gun.usGunAmmoItem].ubClassIndex].ubAmmoType].shotAnimation) > 0)
	{
		ANITILE_PARAMS	AniParams;

		FLOAT dStartZ;
		CalculateSoldierZPos(pSoldier, FIRING_POS, &dStartZ);

		INT32 sTempGridNo = NewGridNo(pSoldier->position().gridNo(), DirectionInc(pSoldier->position().direction()));
		if (gAnimControl[pSoldier->animationPlayback().state()].ubEndHeight == ANIM_PRONE && pSoldier->position().direction() % 2 == 0)
		{
			sTempGridNo = NewGridNo(sTempGridNo, DirectionInc(pSoldier->position().direction()));
		}
		INT16 sX, sY;
		ConvertGridNoToCenterCellXY(sTempGridNo, &sX, &sY);

		AniParams.sGridNo = pSoldier->position().gridNo();
		AniParams.ubLevelID = ANI_TOPMOST_LEVEL;
		AniParams.sDelay = (INT16)(100);
		AniParams.sStartFrame = 0;
		AniParams.uiFlags = ANITILE_CACHEDTILE | ANITILE_FORWARD | ANITILE_ALWAYS_TRANSLUCENT;
		AniParams.sX = sX + Random(3) - 1;
		AniParams.sY = sY + Random(3) - 1;
		AniParams.sZ = CONVERT_HEIGHTUNITS_TO_PIXELS(dStartZ);

		strncpy(AniParams.zCachedFile, AmmoTypes[Magazine[Item[(*pObjAttHand)[0]->data.gun.usGunAmmoItem].ubClassIndex].ubAmmoType].shotAnimation, MAX_ANIMATION_FILENAME_LEN);
		CreateAnimationTile(&AniParams);
	}

	//hayden
	if((is_server && pSoldier->identity().id()<120) || (!is_server && is_client && pSoldier->identity().id()<20) || (!is_server && !is_client) )
	{
		FireBulletGivenTarget( pSoldier, dTargetX, dTargetY, dTargetZ, usUBItem, (UINT16) (uiHitChance - uiDiceRoll), fBuckshot, FALSE );
	}
	else
	{
		FireBulletGivenTarget( pSoldier, dTargetX, dTargetY, dTargetZ, usUBItem, (UINT16) (uiHitChance - uiDiceRoll), fBuckshot, TRUE );
	}
	//bottom one is fake (ie not in my control)

	ubVolume = Weapon[ usUBItem ].ubAttackVolume;

	if ( Item[ usUBItem ].usItemClass == IC_THROWING_KNIFE )
	{
		// Here, remove the knife...	or (for now) rocket launcher
		pSoldier->inventory()[ HANDPOS ].RemoveObjectsFromStack(1);
		//shadooow: if we have another throwing knife in second hand, move it to main hand
		if (pSoldier->inventory()[SECONDHANDPOS].exists() && (Item[pSoldier->inventory()[SECONDHANDPOS].usItem].usItemClass & IC_THROWING_KNIFE))
		{
			SwapObjs(pSoldier, SECONDHANDPOS, HANDPOS, TRUE);
		}
		DirtyMercPanelInterface( pSoldier, DIRTYLEVEL2 );
	}
	else if (ItemIsRocketLauncher(usUBItem))
	{
		if ( ItemIsSingleShotRocketLauncher(usUBItem) )
		{
			CreateItem( Item[usUBItem].discardedlauncheritem, (*pObjUsed)[0]->data.objectStatus, pObjUsed );

			// Flugente: why would we keep a piece of scrap in our ahnds in the first place? just drop it to the ground
			AddItemToPool( pSoldier->position().gridNo(), pObjUsed, 1, pSoldier->position().level(), 0, -1 );

			// Delete object
			DeleteObj( pObjUsed );

			DirtyMercPanelInterface( pSoldier, DIRTYLEVEL2 );
		}

		// Direction to center of explosion
		ubDirection = gOppositeDirection[ pSoldier->position().direction() ];
		sNewGridNo  = NewGridNo( pSoldier->position().gridNo(), (UINT16)(1 * DirectionInc( ubDirection ) ) );

		// Check if a person exists here and is not prone....
		ubMerc = WhoIsThere2( sNewGridNo, pSoldier->position().level() );

		if ( ubMerc != NOBODY )
		{
			TacticalActor* exhaustTarget =
				GetJa2SoldierRepository().resolve(ubMerc.i);
			if ( gAnimControl[ exhaustTarget->animationPlayback().state() ].ubHeight !=
				ANIM_PRONE )
			{
				// Increment attack counter...
//				GetJa2PendingTacticalCombatActions()++;
				DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("Incrementing Attack: Exaust from LAW", GetJa2PendingTacticalCombatActions() ) );
				DebugAttackBusy( "Incrementing Attack: Exaust from LAW\n" );

				TacticalActorDamageResolution::applyHit(*exhaustTarget,
					MINI_GRENADE, 10, 200,
					pSoldier->position().direction(), 0,
					pSoldier->identity().id(), 0, ANIM_CROUCH, 0,
					sNewGridNo);
			}
		}
	}
	else
	{
		// Snap: get cumulative noise reduction from the weapon and its attachments
		UINT16 noisefactor = GetPercentNoiseVolume( pObjUsed );
		if ( ubVolume * noisefactor > 25000 )
		{ // Snap: hack this to prevent overflow (damn miserly programmers!)
			ubVolume = 250;
		}
		else
		{
			ubVolume = __max( 1, ( ubVolume * noisefactor ) / 100 );
		}				
	}

	MakeNoise( pSoldier->identity().id(), pSoldier->position().gridNo(), pSoldier->position().level(), pSoldier->position().terrainType(), ubVolume, NOISE_GUNFIRE );

	// Flugente: if we fire multiple barrels, only do this on first one
	if ( pSoldier->fireControl().burstCounter() && !pSoldier->fireControl().barrelCounter() )
	{
		// done, if bursting, increment
		pSoldier->fireControl().burstCounter()++;
	}

	INT16 iOverheatReliabilityMalus = 0;
	// Flugente: Increase Weapon Temperature
	if ( gGameExternalOptions.fWeaponOverheating )
	{
		FLOAT overheatjampercentage = GetGunOverheatDamagePercentage( pObjUsed );		// ... how much above the gun's usOverheatingDamageThreshold are we? ...

		if ( overheatjampercentage > 1.0 )
			iOverheatReliabilityMalus = (INT16)floor(overheatjampercentage*overheatjampercentage);
	}

	GunIncreaseHeat( pObjUsed, pSoldier );

	// Flugente: campaign stats
	gCurrentIncident.AddStat( pSoldier, CAMPAIGNHISTORY_TYPE_SHOT );

	if ( Weapon[Item[(pObjUsed)->usItem].ubClassIndex].ubWeaponType == GUN_SN_RIFLE )
	{
		if ( pSoldier->roster().team() == OUR_TEAM || pSoldier->roster().team() == MILITIA_TEAM )
			gCurrentIncident.usIncidentFlags |= INCIDENT_SNIPERS_PLAYERSIDE;
		else
			gCurrentIncident.usIncidentFlags |= INCIDENT_SNIPERS_ENEMY;
	}

	/* //WarmSteel - Replaced with GetReliability( pObj )
	// CJC: since jamming is no longer affected by reliability, increase chance of status going down for really unreliabile guns
 	INT16 ammoReliability = 0; // Madd: ammo reliability affects gun


	if ( Item[usItemNum].usItemClass == IC_GUN )
	{
		OBJECTTYPE *pGun = &(pSoldier->inventory()[pSoldier->attackSelection().hand()]);
		ammoReliability = Item[(*pGun)[0]->data.gun.usGunAmmoItem].bReliability;
	}
	*/

	// silversurfer: Gun status now represents dirt. Shots can increase dirt level.
	// Some guns are more susceptible to dirt than others.
	FLOAT dirtincreasefactor = GetItemDirtIncreaseFactor( pObjUsed, TRUE );			// ... get dirt increase factor ...

	// get sector-specific dirt threshold
	UINT16 sectormod = 0;
	UINT8 ubSectorId = SECTOR(gWorldSectorX, gWorldSectorY);	
	if ( gbWorldSectorZ > 0 )
		sectormod = 100;
	else if ( ubSectorId >= 0 && ubSectorId < 256  )
	{
		sectormod = SectorExternalData[ubSectorId][gbWorldSectorZ].usNaturalDirt;
		// half dirt value if we are in a building (room)
		if ( InARoom( pSoldier->position().gridNo(), NULL ) )
			sectormod /= 2;
	}

	// the current sector determines how likely it is that dirt increases
	dirtincreasefactor = __max( 1.0f, (dirtincreasefactor * (FLOAT)sectormod / 5000.0f) );

	// weather also plays a role. A sand storm doesn't help keep our guns clean.
	switch ( SectorInfo[SECTOR( pSoldier->deployment().sectorX(), pSoldier->deployment().sectorY() )].usWeather )
	{
		case WEATHER_FORECAST_NORMAL:
			break;

		case WEATHER_FORECAST_RAIN:
			break;

		case WEATHER_FORECAST_THUNDERSHOWERS:
			dirtincreasefactor *= 1.2f;
			break;

		case WEATHER_FORECAST_SNOW:
			dirtincreasefactor *= 1.1f;
			break;

		case WEATHER_FORECAST_SANDSTORM:
			dirtincreasefactor *= 2.0f;
			break;

		default:
			break;
	}

	// Flugente: Added a malus to reliability for overheated guns
	INT32 depreciatetest = 0;
	if ( UsingNewCTHSystem() == true )
	{
		UINT16 usBaseChance = gGameCTHConstants.BASIC_RELIABILITY_ODDS;
		FLOAT dReliabilityRatio = 3.0f * ( (FLOAT)usBaseChance / (FLOAT)gItemSettings.usBasicDeprecateChance ); // Compare original odds to new odds.
		depreciatetest = usBaseChance + (INT16)( dReliabilityRatio * GetReliability( &( pSoldier->inventory()[pSoldier->attackSelection().hand()] ) ) - iOverheatReliabilityMalus ) / dirtincreasefactor;
	}
	else
	{
		depreciatetest = ( gItemSettings.usBasicDeprecateChance + 3 * ( GetReliability( pObjUsed ) ) - iOverheatReliabilityMalus ) / dirtincreasefactor;
	}

	uiDepreciateTest = min( 100, max( 0, depreciatetest ) );

	if ( !PreRandom( uiDepreciateTest ) && ( (*pObjUsed)[0]->data.objectStatus > 1) )
	{
		if (AM_A_ROBOT(pSoldier) && HasItemFlag(pSoldier->inventory()[ROBOT_UTILITY_SLOT].usItem, CLEANING_KIT))
		{
			OBJECTTYPE* pRobotCleaningKit = &pSoldier->inventory()[ROBOT_UTILITY_SLOT];
			if ((*pRobotCleaningKit)[0]->data.objectStatus > 0)
			{
				(*pRobotCleaningKit)[0]->data.objectStatus--;
				if ((*pRobotCleaningKit)[0]->data.objectStatus <= 0)
				{
					ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, szRobotText[ROBOT_TEXT_CLEANING_KIT_DEPLETED] );
					pRobotCleaningKit->RemoveObjectsFromStack(1);
				}
			}
			else
			{
				(*pObjUsed)[0]->data.objectStatus--;
			}
		}
		else
		{
			(*pObjUsed)[0]->data.objectStatus--;
		}
	}

	// reduce monster smell (gunpowder smell)
	if ( pSoldier->perception().monsterSmell() > 0 && Random( 2 ) == 0 )
	{
		pSoldier->perception().monsterSmell()--;
	}

//<SB> manual recharge
	if (Weapon[Item[usUBItem].ubClassIndex].APsToReloadManually > 0)
	{
		(*pObjUsed)[0]->data.gun.ubGunState &= ~GS_CARTRIDGE_IN_CHAMBER;
	}
//<SB>
	DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("UseGun: done"));
	return( TRUE );
}

BOOLEAN UseBlade( TacticalActor *pSoldier , INT32 sTargetGridNo )
{
	TacticalActor *				pTargetSoldier;
	INT32								iHitChance, iDiceRoll;
	INT16								sXMapPos, sYMapPos;
	INT16								sAPCost;
	EV_S_WEAPONHIT			SWeaponHit;
	INT32								iImpact, iImpactForCrits;
	BOOLEAN							fGonnaHit = FALSE;
	UINT16							usExpGain = 0;
	INT8								bMaxDrop;
	BOOLEAN							fSurpriseAttack;

	// Deduct points!
	sAPCost = CalcTotalAPsToAttack( pSoldier, sTargetGridNo, FALSE, (pSoldier->aiPlanning().aimTime() / 2) );

	DeductPoints( pSoldier, sAPCost, 0, AFTERACTION_INTERRUPT );

	// GET TARGET XY VALUES
	ConvertGridNoToCenterCellXY( sTargetGridNo, &sXMapPos, &sYMapPos );

	// See if a guy is here!
	pTargetSoldier = SimpleFindSoldier( sTargetGridNo, pSoldier->targeting().level() );
	if ( pTargetSoldier )
	{
		// set target as noticed attack
		pSoldier->status().flags() |= SOLDIER_ATTACK_NOTICED;
		pTargetSoldier->targeting().intendedTarget() = TRUE;

		// SAVE OPP ID
		pSoldier->targeting().engageOpponent( pTargetSoldier->identity().id() );

		// CHECK IF BUDDY KNOWS ABOUT US
		if ( pTargetSoldier->awareness().opponentKnowledge()[ pSoldier->identity().id() ] == NOT_HEARD_OR_SEEN || pTargetSoldier->vitals().health() < OKLIFE || pTargetSoldier->collapseState().tactical() )
		{
			iHitChance = 100;
			fSurpriseAttack = TRUE;
		}
		else
		{
			iHitChance = CalcChanceToStab( pSoldier, pTargetSoldier, pSoldier->aiPlanning().aimTime() );
			fSurpriseAttack = FALSE;
		}

		// ROLL DICE
		iDiceRoll = (INT32) PreRandom( 100 );
		//sprintf( gDebugStr, "Hit Chance: %d %d", (int)uiHitChance, uiDiceRoll );

		// SANDRO - new mercs' records 
		if ( pSoldier->roster().team() == gbPlayerNum && pSoldier->identity().profile() != NO_PROFILE )
		{
			gMercProfiles[ pSoldier->identity().profile() ].records.usBladeAttacks++;
			if ( iDiceRoll < iHitChance )
			{
				gMercProfiles[ pSoldier->identity().profile() ].records.usShotsHit++;
			}
		}

		// anv: taunt on attack
		PossiblyStartEnemyTaunt( pSoldier, TAUNT_ATTACK_BLADE, pTargetSoldier->identity().id() );

		// WDS 07/19/2008 - Random number use fix
		if ( iDiceRoll < iHitChance )
		{
			fGonnaHit = TRUE;

			// anv: taunts on hit
			PossiblyStartEnemyTaunt( pSoldier, TAUNT_HIT_BLADE, pTargetSoldier->identity().id() );
			PossiblyStartEnemyTaunt( pTargetSoldier, TAUNT_GOT_HIT_BLADE, pSoldier->identity().id() );

			// CALCULATE DAMAGE!
			// attack HITS, calculate damage (base damage is 1-maximum knife sImpact)
			iImpact = HTHImpact( pSoldier, pTargetSoldier, (iHitChance - iDiceRoll), TRUE );

			// Flugente: check for underbarrel weapons and use that object if necessary (think of bayonets)
			OBJECTTYPE* pObj = TacticalActorEquipment::usedWeapon(*pSoldier, &pSoldier->inventory()[pSoldier->attackSelection().hand()] );

			// modify this by the knife's condition (if it's dull, not much good)
			iImpact = ( iImpact * WEAPON_STATUS_MOD( (*pObj)[0]->data.objectStatus) ) / 100;
			
			// modify by hit location
			AdjustImpactByHitLocation( iImpact, pSoldier->attackSelection().meleeLocation(), &iImpact, &iImpactForCrits );

			// bonus for surprise
			if ( fSurpriseAttack )
			{
				iImpact = (iImpact * 3) / 2;
			}

			// any successful hit does at LEAST 1 pt minimum damage
			if (iImpact < 1)
			{
				iImpact = 1;
			}
			
			if ( (*pObj)[0]->data.objectStatus > USABLE )
			{
				bMaxDrop = (iImpact / 20);

				// the duller they get, the slower they get any worse...
				bMaxDrop = __min( bMaxDrop, (*pObj)[0]->data.objectStatus / 10 );

				// as long as its still > USABLE, it drops another point 1/2 the time
				bMaxDrop = __max( bMaxDrop, 2 );

				(*pObj)[0]->data.objectStatus -= (INT8) Random( bMaxDrop );     // 0 to (maxDrop - 1)

				// Flugente: reduce repair threshold
				if ( bMaxDrop > 0 && Random(100) < Item[pObj->usItem].usDamageChance )
				{
					(*pObj)[0]->data.sRepairThreshold = max((*pObj)[0]->data.objectStatus, (*pObj)[0]->data.sRepairThreshold - 1);
				}
			}

			// SANDRO - new merc records - times wounded (stabbed)
			if ( pTargetSoldier->identity().profile() != NO_PROFILE )
				gMercProfiles[ pTargetSoldier->identity().profile() ].records.usTimesWoundedStabbed++;

			// Send event for getting hit
			memset( &(SWeaponHit), 0, sizeof( SWeaponHit ) );
			SWeaponHit.usSoldierID			= pTargetSoldier->identity().id();
			SWeaponHit.uiUniqueId       = pTargetSoldier->identity().incarnation();
			SWeaponHit.usWeaponIndex		= pSoldier->attackSelection().weapon();
			SWeaponHit.sDamage					= (INT16) iImpact;
			SWeaponHit.usDirection			= (UINT8)GetDirectionFromGridNo( pSoldier->position().gridNo(), pTargetSoldier );
			SWeaponHit.sXPos						= (INT16)pTargetSoldier->position().worldX();
			SWeaponHit.sYPos						= (INT16)pTargetSoldier->position().worldY();
			SWeaponHit.sZPos						= 20;
			SWeaponHit.sRange						= 1;
			SWeaponHit.ubAttackerID			= pSoldier->identity().id();
			SWeaponHit.fHit							= TRUE;
			SWeaponHit.ubSpecial				= FIRE_WEAPON_NO_SPECIAL;
			AddGameEvent( S_WEAPONHIT, (UINT16) 20, &SWeaponHit );
		}
		else
		{
			// anv: taunts on miss
			PossiblyStartEnemyTaunt( pSoldier, TAUNT_MISS_BLADE, pTargetSoldier->identity().id() );
			if( pTargetSoldier->awareness().opponentKnowledge()[ pSoldier->identity().id() ] == SEEN_CURRENTLY )
				PossiblyStartEnemyTaunt( pTargetSoldier, TAUNT_GOT_MISSED_BLADE, pSoldier->identity().id() );

			// if it was another team shooting at someone under our control
			if ( pSoldier->roster().team() != pTargetSoldier->roster().team() )
			{
				if (pTargetSoldier->roster().team() == gbPlayerNum)
				{
				 // AGILITY GAIN (10):  Target avoids a knife attack
				 // Snap: stat gains should match stat requirements
				 StatChange( pTargetSoldier, DEXTAMT, 15, FALSE);
				 StatChange( pTargetSoldier, AGILAMT, 5, FALSE);
				 StatChange( pTargetSoldier, STRAMT, 5, FALSE);
				}
			}
			// 0verhaul:  Another case that is handled by the animation transition system.
			// DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("@@@@@@@ Freeing up attacker - missed in knife attack") );
			// FreeUpAttacker( (UINT8) pSoldier->identity().id() );
		}

		if ( PTR_OURTEAM && pSoldier->targeting().targetId() != NOBODY)
		{
			if ( fGonnaHit )
			{
				// grant extra exp for hitting a difficult target
				usExpGain += (UINT8) (100 - iHitChance) / 10;

				if (pSoldier->aiPlanning().aimTime())
				{
					// gain extra exp for aiming, up to the amount from
					// the difficulty of the attack
					usExpGain += ( 2 * __min( pSoldier->aiPlanning().aimTime(), usExpGain ) );
				}

				// base pts extra for hitting
				usExpGain	+= 10;
			}

			// add base pts for taking a shot, whether it hits or misses
			usExpGain += 10;

			if ( pTargetSoldier->identity().bodyType() == COW ||
				pTargetSoldier->identity().bodyType() == CROW )
			{
				usExpGain /= 2;
			}
			else if ( pTargetSoldier->status().flags() &
					SOLDIER_VEHICLE ||
				AM_A_ROBOT( pTargetSoldier ) ||
				TANK( pTargetSoldier ) )
			{
				// no exp from shooting a vehicle that you can't damage and can't move!
				usExpGain = 0;
			}

			// DEXTERITY GAIN:  Made a knife attack, successful or not
			StatChange( pSoldier, DEXTAMT, usExpGain, ( UINT8 )( fGonnaHit ? FALSE : FROM_FAILURE ) );
			StatChange( pSoldier, AGILAMT, usExpGain/3, ( UINT8 )( fGonnaHit ? FALSE : FROM_FAILURE ) );
			StatChange( pSoldier, STRAMT, usExpGain/3, ( UINT8 )( fGonnaHit ? FALSE : FROM_FAILURE ) );
		}
	}
	// 0verhaul:  This case is also handled by the animation translations
	// else
	// {
	//	DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("@@@@@@@ Freeing up attacker - missed in knife attack") );
	//	FreeUpAttacker( (UINT8) pSoldier->identity().id() );
	// }

	// anv: melee attack noise
	UINT16 usUBItem = TacticalActorEquipment::usedWeaponNumber(*pSoldier, &pSoldier->inventory()[ pSoldier->attackSelection().hand() ] );
	UINT8 ubVolume = Weapon[ usUBItem ].ubAttackVolume;
	// sevenfm: better make it NOISE_BULLET_IMPACT instead of NOISE_UNKNOWN so AI can associate it with enemy presence
	MakeNoise(pSoldier->identity().id(), pSoldier->position().gridNo(), pSoldier->position().level(), pSoldier->position().terrainType(), ubVolume, NOISE_BULLET_IMPACT);

	// possibly reduce monster smell
	if ( pSoldier->perception().monsterSmell() > 0 && Random( 5 ) == 0 )
	{
		pSoldier->perception().monsterSmell()--;
	}


	return( TRUE );
}


BOOLEAN UseHandToHand( TacticalActor *pSoldier, INT32 sTargetGridNo, BOOLEAN fStealing )
{
	TacticalActor				*	pTargetSoldier;
	INT32								iHitChance, iDiceRoll;
	INT16								sXMapPos, sYMapPos;
	INT16								sAPCost;
	EV_S_WEAPONHIT			SWeaponHit;
	INT32								iImpact;
	UINT16							usOldItem, usNewItem;
	UINT8								ubExpGain;
	UINT8					ubIndexRet;
	BOOLEAN					fFailure;		// no stealing occured
	BOOLEAN					fNoMoreItems = FALSE;	// The enemy has no more items to steal!
	BOOLEAN					fNoMoreItemInHand = FALSE;
	BOOLEAN					fSoldierCollapsed = FALSE;
	BOOLEAN					fStealAttempt = FALSE; // added - SANDRO
	// Deduct points!
	// August 13 2002: unless stealing - APs already deducted elsewhere

	// Punch the enemy
	if (!fStealing)
	{
		sAPCost = CalcTotalAPsToAttack( pSoldier, sTargetGridNo, FALSE, (pSoldier->aiPlanning().aimTime() / 2));
		DeductPoints( pSoldier, sAPCost, 0, AFTERACTION_INTERRUPT );
	}
	// Steal from the enemy
	else
	{
		// APs were already reduced!
		//SANDRO - actually we will redure them here, but lower and based on number of items stolen.
	}

	// Stable player/AI steal scheduling captures the exact target incarnation.
	// Consume it only at the animation event so a moved or reused slot cannot
	// turn the delayed action into a steal from a different actor.
	pTargetSoldier = fStealing
		? ResolveAndConsumePendingStealTarget(
			*pSoldier, sTargetGridNo, pSoldier->targeting().level())
		: SimpleFindSoldier( sTargetGridNo, pSoldier->targeting().level() );
	if ( fStealing && pTargetSoldier == NULL )
	{
		return FALSE;
	}
	if ( pTargetSoldier )
	{
		// set target as noticed attack
		pSoldier->status().flags() |= SOLDIER_ATTACK_NOTICED;
		pTargetSoldier->targeting().intendedTarget() = TRUE;

		// SAVE OPP ID
		pSoldier->targeting().engageOpponent( pTargetSoldier->identity().id() );

		if (fStealing)
		{
			// Calculate the possible chance to steal!
			// Flugente: if we are on the same team, allow guaranteed full access
			if ( AllowedToStealFromTeamMate(pSoldier->identity().id(), pTargetSoldier->identity().id()) )
			{
				iHitChance = 100;
			}
			else if ( AM_A_ROBOT( pTargetSoldier ) || ENEMYROBOT( pTargetSoldier ) || ARMED_VEHICLE( pTargetSoldier ) || CREATURE_OR_BLOODCAT( pTargetSoldier ) || (SOLDIER_CLASS_MILITIA( pTargetSoldier->roster().soldierClass() ) && (gGameExternalOptions.ubMilitiaDropEquipment != 2)) ) // added militia here - SANDRO
			{
				iHitChance = 0;
			}
			// sevenfm: use sneak attack code
			//else if ( pTargetSoldier->awareness().opponentKnowledge()[ pSoldier->identity().id() ] == NOT_HEARD_OR_SEEN )
			else if (pTargetSoldier->featureFlags().secondaryFlags() & SOLDIER_SNEAK_ATTACK)
			{
				// give bonus for surprise, but not so much as struggle would still occur
				iHitChance = CalcChanceToSteal( pSoldier, pTargetSoldier, pSoldier->aiPlanning().aimTime() ) + 20;
			}
			else if ( pTargetSoldier->vitals().health() < OKLIFE || pTargetSoldier->collapseState().tactical() )
			{
				iHitChance = 100;
				fSoldierCollapsed = TRUE;
			}
			else
			{
				iHitChance = CalcChanceToSteal( pSoldier, pTargetSoldier, pSoldier->aiPlanning().aimTime() );
			}
		}
		else
		{
			// sevenfm: use sneak attack code
			//if ( pTargetSoldier->awareness().opponentKnowledge()[ pSoldier->identity().id() ] == NOT_HEARD_OR_SEEN || pTargetSoldier->vitals().health() < OKLIFE || pTargetSoldier->collapseState().tactical() )
			if (pTargetSoldier->featureFlags().secondaryFlags() & SOLDIER_SNEAK_ATTACK || pTargetSoldier->vitals().health() < OKLIFE || pTargetSoldier->collapseState().tactical())
			{
				iHitChance = 100;
			}
			else
			{
				iHitChance = CalcChanceToPunch( pSoldier, pTargetSoldier, pSoldier->aiPlanning().aimTime() );

				// sevenfm: bonus for boxers for attack from the back
				if (iHitChance < 100 &&
					(pSoldier->status().flags() & SOLDIER_BOXER) &&
					!pSoldier->perception().blindnessTurns() &&
					gAnimControl[pTargetSoldier->animationPlayback().state()].ubEndHeight > ANIM_PRONE &&
					(pTargetSoldier->status().flags() & SOLDIER_BOXER) &&
					pTargetSoldier->featureFlags().secondaryFlags() & SOLDIER_BACK_ATTACK)
				{
					iHitChance += (100 - iHitChance) / 2;
				}
			}
		}

		// ROLL DICE
		iDiceRoll = (INT32) PreRandom( 100 );
		//sprintf( gDebugStr, "Hit Chance: %d %d", (int)uiHitChance, uiDiceRoll );

		#ifdef JA2BETAVERSION
		if ( gfReportHitChances )
		{
			ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"Hit chance was %ld, roll %ld", iHitChance, iDiceRoll );
		}
		#endif

		// GET TARGET XY VALUES
		ConvertGridNoToCenterCellXY( sTargetGridNo, &sXMapPos, &sYMapPos );

		// -----------------------------------
		// Steal from the Enemy
		// -----------------------------------
		if (fStealing )
		{
			// SANDRO - unable to steal from militia if they are not allowed to drop equipment
			if (SOLDIER_CLASS_MILITIA(pTargetSoldier->roster().soldierClass()) && (gGameExternalOptions.ubMilitiaDropEquipment != 2) )
			{
				DeductPoints( pSoldier, (APBPConstants[AP_STEAL_ITEM] / 5), 0, AFTERACTION_INTERRUPT );
				TacticalActorBattleSounds::play(*pSoldier,  BATTLE_SOUND_CURSE1 );
				return ( TRUE );
			}

			fFailure=FALSE;

			// does the other guy notice us?
			BOOLEAN fNoticed = FALSE;

			if ( fSoldierCollapsed )
				;
			// if he sees us, he'l notice
			else if ( pTargetSoldier->awareness().opponentKnowledge()[pSoldier->identity().id()] == SEEN_CURRENTLY )
				fNoticed = TRUE;
			else
			{
				UINT8 chance = 10;

				if ( pTargetSoldier->awareness().opponentKnowledge()[pSoldier->identity().id()] == SEEN_LAST_TURN )
					chance += 40;

				chance += pSoldier->aiBehavior().alertStatus() * 10;

				if ( Chance( chance ) )
					fNoticed = TRUE;
			}

			// Flugente: if we are disguised and try to steal from a conscious enemy, there is a chance that he notices us and we lose our disguise. If he can see us this always happens
			if ( fNoticed && pSoldier->featureFlags().primaryFlags() & (SOLDIER_COVERT_CIV|SOLDIER_COVERT_SOLDIER) )
			{
				TacticalActorCovertOps::loseDisguise(*pSoldier);
				
				if ( gSkillTraitValues.fCOStripIfUncovered )
					TacticalActorCovertOps::strip(*pSoldier);

				ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, szCovertTextStr[STR_COVERT_STEAL_FAIL], pSoldier->GetName()  );
				ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, szCovertTextStr[STR_COVERT_UNCOVERED], pTargetSoldier->GetName(), pSoldier->GetName()  );
			}

						// WDS 07/19/2008 - Random number use fix
			// Do we have the chance to steal more than 1 item?
			// SANDRO - taking items from collapsed soldiers is treated differently
			// Flugente: if we are on the same team, allow guaranteed full access
			// otherwise, if we are the player, we can steal multiple items if the other guy is collapsed, or we are succesful, and
			// if using fEnhancedCloseCombatSystem, only allow this if the other guy is not alerted
			if ( AllowedToStealFromTeamMate(pSoldier->identity().id(), pTargetSoldier->identity().id()) ||
				( pSoldier->roster().team() == gbPlayerNum &&
				( fSoldierCollapsed || 
				( iDiceRoll < ( iHitChance * 2 / 3 ) && 
				( !gGameExternalOptions.fEnhancedCloseCombatSystem ||
				pTargetSoldier->aiBehavior().alertStatus() < STATUS_RED ) ) ) ) )
			{
				fStealAttempt = TRUE;

				// first, charge extra Aps, because it's difficlut to pickup from other soldier
				if (gGameExternalOptions.fEnhancedCloseCombatSystem)
					DeductPoints( pSoldier, (GetBasicAPsToPickupItem( pSoldier ) * 2), 0, AFTERACTION_INTERRUPT );

				// The item that the enemy holds in his hand before the stealing
				usOldItem = pTargetSoldier->inventory()[HANDPOS].usItem;

				INT16 sNumStolenItems = StealItems(pSoldier, pTargetSoldier,&ubIndexRet);

				// We have only stolen 1 item, because the enemy has not more than one item.
				if ( sNumStolenItems == 1)
				{
					// charge Aps
					if (gGameExternalOptions.fEnhancedCloseCombatSystem)
						DeductPoints( pSoldier, GetBasicAPsToPickupItem( pSoldier ), 0, AFTERACTION_INTERRUPT );

					ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, Message[ STR_STOLE_SOMETHING ], pSoldier->GetName(), ShortItemNames[ pTargetSoldier->inventory()[ubIndexRet].usItem ] );
					if (pTargetSoldier->inventory()[ubIndexRet].MoveThisObjectTo(gTempObject, 1) == 0) {

						// Try to place the item in the merc inventory
						if (!AutoPlaceObject( pSoldier, &gTempObject, TRUE ))
						{
							// Place the item on the ground
							AddItemToPool( pSoldier->position().gridNo(), &gTempObject, 1, pSoldier->position().level(), 0, -1 );
						}
					}

					// The item that the enemy holds in his hand before the stealing
					usNewItem = pTargetSoldier->inventory()[HANDPOS].usItem;

					if (usOldItem != usNewItem)
					{
						(void)TacticalActorRangedActions::refreshAfterHandItemChange(
							*pTargetSoldier,
							usOldItem,
							usNewItem);
					}
				}
				// The enemy has no more items to steal
				else if (sNumStolenItems == 0)
				{
					fNoMoreItems = TRUE;
				}
			}
			// WDS 07/19/2008 - Random number use fix
			// Do we have luck on stealing?
			else if ( iDiceRoll < iHitChance && iHitChance > 0 )
			{
				if ( pTargetSoldier->inventory()[HANDPOS].exists() == true )
				{
					UINT16 usOldItemTarget = pTargetSoldier->inventory()[HANDPOS].usItem;

					fStealAttempt = TRUE; // added for check

					ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, Message[ STR_STOLE_SOMETHING ], pSoldier->GetName(), ShortItemNames[ pTargetSoldier->inventory()[HANDPOS].usItem ] );

					// if successful - place the item to our hands
					if (iDiceRoll < (iHitChance * 2 / 3) && gGameExternalOptions.fEnhancedCloseCombatSystem)
					{
						usOldItem = pSoldier->inventory()[HANDPOS].usItem;
						OBJECTTYPE oTempObjectSecondHand;
						INT8 bEmptySl;
						oTempObjectSecondHand.usItem = 0;

						// if we have something in main hand, place it into inventory or on the ground
						if (pSoldier->inventory()[HANDPOS].exists() == true )
						{
							if( pSoldier->roster().team() != gbPlayerNum )  // for enemies, ignore rules and place it anywhere
							{
								bEmptySl = FindEmptySlotWithin( pSoldier, BIGPOCKSTART, NUM_INV_SLOTS );
								SwapObjs( pSoldier, HANDPOS, bEmptySl, TRUE );
							}
							else if (!PlaceInAnyPocket( pSoldier, &pSoldier->inventory()[HANDPOS], FALSE, 5))
							{
								if (!AutoPlaceObject( pSoldier, &pSoldier->inventory()[HANDPOS], FALSE, 5))
									AddItemToPool( pSoldier->position().gridNo(), &pSoldier->inventory()[HANDPOS], 1, pSoldier->position().level(), 0, -1 );
							}
						}
						// if twohanded item, place the secondhand item if any to temp space
						if (pSoldier->inventory()[SECONDHANDPOS].exists() == true && ItemIsTwoHanded(pTargetSoldier->inventory()[HANDPOS].usItem))
						{
							if( pSoldier->roster().team() != gbPlayerNum )  // for enemies, ignore rules and place it anywhere
							{
								bEmptySl = FindEmptySlotWithin( pSoldier, BIGPOCKSTART, NUM_INV_SLOTS );
								SwapObjs( pSoldier, SECONDHANDPOS, bEmptySl, TRUE );
							}
							else
							{
								pSoldier->inventory()[SECONDHANDPOS].MoveThisObjectTo(oTempObjectSecondHand, 1);
							}
						}
						// now take the item
						if (pTargetSoldier->inventory()[HANDPOS].MoveThisObjectTo(gTempObject, 1) == 0)
						{
							if (PlaceObject( pSoldier, HANDPOS, &gTempObject ))
							{
								(void)TacticalActorRangedActions::refreshAfterHandItemChange(
									*pSoldier,
									usOldItem,
									gTempObject.usItem);
								if( pSoldier->roster().team() != gbPlayerNum )  // make sure item is droppable now, so we don't lose our gun if killed this enemy
								{
									pSoldier->inventory()[HANDPOS].fFlags &= ~OBJECT_UNDROPPABLE;
								}
							}
							else
							{
								AddItemToPool( pSoldier->position().gridNo(), &gTempObject, 1, pSoldier->position().level(), 0, -1 );
							}
						}
						// if second hand item was removed place it now somewhere
						if (oTempObjectSecondHand.usItem != 0 )
						{
							if (!PlaceInAnyPocket( pSoldier, &oTempObjectSecondHand, FALSE, 5))
							{
								if (!AutoPlaceObject( pSoldier, &oTempObjectSecondHand, FALSE ))
								{
									AddItemToPool( pSoldier->position().gridNo(), &oTempObjectSecondHand, 1, pSoldier->position().level(), 0, -1 );
								}
							}
						}
						// add to merc records
						if ( pSoldier->identity().profile() != NO_PROFILE )
							gMercProfiles[ pSoldier->identity().profile() ].records.usItemsStolen++;

					}
					// Item dropped somewhere... roll based on the same chance to determine where!
					else
					{
						if ( pSoldier->roster().team() == gbPlayerNum )
						{
							TacticalActorBattleSounds::play(*pSoldier,  BATTLE_SOUND_CURSE1 );
						}
						if (pTargetSoldier->inventory()[HANDPOS].MoveThisObjectTo(gTempObject, 1) == 0)
						{
							iDiceRoll = (INT32) PreRandom( 100 );
							if (iDiceRoll < iHitChance)
							{
								// Drop item in the our tile
								AddItemToPool( pSoldier->position().gridNo(), &gTempObject, 1, pSoldier->position().level(), 0, -1 );
							}
							else
							{
								// Drop item in the target's tile
								AddItemToPool( pTargetSoldier->position().gridNo(), &gTempObject, 1, pSoldier->position().level(), 0, -1 );
							}
						}
						// add to merc records
						if ( pSoldier->identity().profile() != NO_PROFILE )
							gMercProfiles[ pSoldier->identity().profile() ].records.usItemsStolen++;
					}
					// Reload buddy's animation...
					(void)TacticalActorRangedActions::refreshAfterHandItemChange(
						*pTargetSoldier,
						usOldItemTarget,
						NOTHING);
				}
				// Enemy has no item in his hand.
				else
				{
					fNoMoreItemInHand = TRUE;
				}
				// Reload buddy's animation...
			}
			// We could not steal from the enemy, we had no luck
			else
			{
				fFailure=TRUE;
			}

			// SANDRO - Enhanced Close Combat System 
			// Deduct APs for stealing now (moved from Soldier Control.cpp) - SANDRO
			// If stolen something or fail to steal, reduce APs by the full amount
			if (gGameExternalOptions.fEnhancedCloseCombatSystem)
			{
				if (fSoldierCollapsed)
				{
					// APs are reduced in Handle Items.cpp in "SoldierStealItemFromSoldier"
				}
				else if ( fStealAttempt || fFailure )
				{
					if (HAS_SKILL_TRAIT( pSoldier, MARTIAL_ARTS_NT ) && ( gGameOptions.fNewTraitSystem ))
					{
						DeductPoints( pSoldier, max( 1, (INT16)(APBPConstants[AP_STEAL_ITEM] * (100 - gSkillTraitValues.ubMAReducedAPsToSteal * NUM_SKILL_TRAITS( pSoldier, MARTIAL_ARTS_NT )) / 100.0f + 0.5f)), 200, AFTERACTION_INTERRUPT );
					}
					else
					{
						DeductPoints( pSoldier, APBPConstants[AP_STEAL_ITEM], 200, AFTERACTION_INTERRUPT );
					}
				}
				// Only 1/7 of original AP cost, if the enemy has nothing to steal
				else if ((fNoMoreItems == TRUE) || (fNoMoreItemInHand == TRUE))
				{
					DeductPoints( pSoldier, (APBPConstants[AP_STEAL_ITEM] / 7), 0, AFTERACTION_INTERRUPT );
				}
			}
			else
			{
				if (HAS_SKILL_TRAIT( pSoldier, MARTIAL_ARTS_NT ) && ( gGameOptions.fNewTraitSystem ))
				{
					DeductPoints( pSoldier, max( 1, (INT16)(APBPConstants[AP_STEAL_ITEM] * (100 - gSkillTraitValues.ubMAReducedAPsToSteal * NUM_SKILL_TRAITS( pSoldier, MARTIAL_ARTS_NT )) / 100.0f + 0.5f)), 0, AFTERACTION_INTERRUPT );
				}
				else
				{
					DeductPoints( pSoldier, APBPConstants[AP_STEAL_ITEM], 0, AFTERACTION_INTERRUPT );
				}
			}
						
			// We failed to steal something!
			if (fFailure)
			{
				// Only report if it was not the Nada item!
				if (pTargetSoldier->inventory()[HANDPOS].exists() == true)
				{
					ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE,
						Message[ STR_FAILED_TO_STEAL_SOMETHING ],
						pSoldier->GetName(), ShortItemNames[ pTargetSoldier->inventory()[HANDPOS].usItem ] );

					if ( pSoldier->roster().team() == gbPlayerNum )
					{
						TacticalActorBattleSounds::play(*pSoldier,  BATTLE_SOUND_CURSE1 );
					}
				}
				else
				{
					ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE,
					Message[ STR_NO_MORE_ITEM_IN_HAND ]);
				}
			}
			// Enemy had no item in its hand
			else if (fNoMoreItemInHand == TRUE)
			{
				ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE,
					Message[ STR_NO_MORE_ITEM_IN_HAND ]);
			}

			// The enemy has no more items to steal
			else if (fNoMoreItems == TRUE)
			{
				ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE,
					Message[ STR_NO_MORE_ITEMS_TO_STEAL ]);
			}

			// Give some experience
			if ( iHitChance > 0 && pSoldier->roster().team() == gbPlayerNum && pTargetSoldier->roster().team() != gbPlayerNum && !(pTargetSoldier->status().flags() & SOLDIER_VEHICLE) && !AM_A_ROBOT( pTargetSoldier ) && !ARMED_VEHICLE( pTargetSoldier ) && !ENEMYROBOT( pTargetSoldier ) )
			{
				if (fFailure == FALSE)
				{
					// SANDRO - Enhanced Close Combat System - experience for stealing changed
					if (gGameExternalOptions.fEnhancedCloseCombatSystem)
					{
						// stealing from unconsious opponents is not rewarded much
						if (fSoldierCollapsed)
						{
							StatChange( pSoldier, DEXTAMT, 1, FALSE );
						}
						else
						{
							// We were successfull in stealing. Give some experience
							StatChange( pSoldier, STRAMT, 6, FALSE );
							StatChange( pSoldier, DEXTAMT, 10, FALSE );
							StatChange( pSoldier, AGILAMT, 10, FALSE );
						}
					}
					else
					{
						// We were successfull in stealing. Give some experience
						StatChange( pSoldier, STRAMT, 8, FALSE );
						StatChange( pSoldier, DEXTAMT, 3, FALSE );
						StatChange( pSoldier, AGILAMT, 3, FALSE );
					}

					if ( fNoticed )
					{
						// anv: enemy taunt on getting robbed
						PossiblyStartEnemyTaunt( pTargetSoldier, TAUNT_GOT_ROBBED, pSoldier->identity().id() );
					}
				}
				else
				{
					// SANDRO - Enhanced Close Combat System - experience for stealing changed
					if (gGameExternalOptions.fEnhancedCloseCombatSystem)
					{
						// failed a steal; give some experience - slightly changed by SANDRO
						StatChange( pSoldier, STRAMT, 2, FROM_FAILURE );
						StatChange( pSoldier, DEXTAMT, 4, FROM_FAILURE );
						StatChange( pSoldier, AGILAMT, 4, FROM_FAILURE );
					}
					else
					{
						// failed a steal; give some experience
						StatChange( pSoldier, STRAMT, 4, FROM_FAILURE );
						StatChange( pSoldier, DEXTAMT, 1, FROM_FAILURE );
						StatChange( pSoldier, AGILAMT, 1, FROM_FAILURE );
					}
				}
			}

			// Flugente: no turning if the other guy doesn't notice us...
			if ( fNoticed )
			{
				// SANDRO - Enhanced Close Combat System - Notice merc after stealing
				// sevenfm: don't turn when lying prone
				if ( gGameExternalOptions.fEnhancedCloseCombatSystem && gAnimControl[pTargetSoldier->animationPlayback().state()].ubEndHeight != ANIM_PRONE )
					(void)TacticalActorOrientation::setDesiredDirection(*pTargetSoldier, GetDirectionFromGridNo( pSoldier->position().gridNo(), pTargetSoldier ) );

				// 0verhaul:  Also handled in the animation transition
				// #ifdef JA2BETAVERSION
				//	DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("@@@@@@@ Freeing up attacker - steal") );
				// #endif
				// FreeUpAttacker( (UINT8) pSoldier->identity().id() );

				// anv: enemy taunt on steal
				PossiblyStartEnemyTaunt( pSoldier, TAUNT_STEAL, pTargetSoldier->identity().id() );
			}
		}

		// -----------------------------------
		// Punch, Kick the Enemy
		// -----------------------------------
		else
		{
			// anv: enemy taunt on attack
			PossiblyStartEnemyTaunt( pSoldier, TAUNT_ATTACK_HTH, pTargetSoldier->identity().id() );

			// SANDRO - new mercs' records 
			if ( pSoldier->roster().team() == gbPlayerNum && pSoldier->identity().profile() != NO_PROFILE )
			{
				gMercProfiles[ pSoldier->identity().profile() ].records.usHtHAttacks++;
				if ( iDiceRoll < iHitChance )
				{
					gMercProfiles[ pSoldier->identity().profile() ].records.usShotsHit++;
				}
			}

			// SANDRO - Enhanced Close Combat System - spinning kick is not automatic but just more damaging
			if (!gGameExternalOptions.fEnhancedCloseCombatSystem)
			{
				// ATE/CC: if doing ninja spin kick (only), automatically make it a hit 
				if ( pSoldier->animationPlayback().state() == NINJA_SPINKICK)
				{
					// Let him to succeed by a random amount
					iDiceRoll = PreRandom( iHitChance );				
				}
			}

			if ( pSoldier->roster().team() == gbPlayerNum && pTargetSoldier->roster().team() != gbPlayerNum )
			{
				// WDS 07/19/2008 - Random number use fix
				// made an HTH attack; give experience
				if ( iDiceRoll < iHitChance )
				{
					ubExpGain = 8;

					// SANDRO - Enhanced Close Combat System - EXP given based on type of attack
					if (gGameExternalOptions.fEnhancedCloseCombatSystem)
					{ 
						// Increased EXP for head strike
						if (pSoldier->attackSelection().meleeLocation() == AIM_SHOT_HEAD)
						{
							ubExpGain += 2;
						}
						// Decreased EXP for leg strike
						else if (pSoldier->attackSelection().meleeLocation() == AIM_SHOT_LEGS)
						{
							ubExpGain -= 4;
						}
						
						// Double EXP for focused attack
						if ( (pSoldier->animationPlayback().state() == NINJA_SPINKICK || pSoldier->aiPlanning().aimTime() >= (gGameExternalOptions.fEnhancedCloseCombatSystem ? gSkillTraitValues.ubModifierForAPsAddedOnAimedPunches : 6)) &&
							((HAS_SKILL_TRAIT( pSoldier, MARTIAL_ARTS_NT)) && gGameOptions.fNewTraitSystem ))
						{
							ubExpGain *= 2;
						}
					}

					if ( pTargetSoldier->status().flags() & SOLDIER_VEHICLE || AM_A_ROBOT( pTargetSoldier ) || ARMED_VEHICLE( pTargetSoldier ) || ENEMYROBOT( pTargetSoldier ) )
					{
						ubExpGain = 0;
					}
					else if ( pTargetSoldier->identity().bodyType() == COW || pTargetSoldier->identity().bodyType() == CROW )
					{
						ubExpGain /= 2;
					}

					// SANDRO - Enhanced Close Combat System
					if ( gGameExternalOptions.fEnhancedCloseCombatSystem && pTargetSoldier->collapseState().tactical())
					{
						// beating unconscious enemy is a matter of brute strength, so give exp mostly to Stregnth 
						StatChange( pSoldier, DEXTAMT, (ubExpGain+1)/3, FALSE );
						StatChange( pSoldier, STRAMT,  ubExpGain + 1, FALSE );
						StatChange( pSoldier, AGILAMT, (ubExpGain+1)/3, FALSE );
					}
					else
					{
						StatChange( pSoldier, DEXTAMT, ubExpGain, FALSE );
						StatChange( pSoldier, STRAMT,  (ubExpGain+1)/3, FALSE );
						StatChange( pSoldier, AGILAMT, (ubExpGain+1)/3, FALSE );
					}
				}
				else
				{
					ubExpGain = 4;

					// SANDRO - Enhanced Close Combat System - EXP given based on type of attack
					if (gGameExternalOptions.fEnhancedCloseCombatSystem)
					{ 
						// Increased EXP for head strike
						if (pSoldier->attackSelection().meleeLocation() == AIM_SHOT_HEAD)
						{
							ubExpGain += 1;
						}
						// Decreased EXP for leg strike
						else if (pSoldier->attackSelection().meleeLocation() == AIM_SHOT_LEGS)
						{
							ubExpGain -= 2;
						}
						
						// Double EXP for focused attack
						if ( (pSoldier->animationPlayback().state() == NINJA_SPINKICK || pSoldier->aiPlanning().aimTime() >= (gGameExternalOptions.fEnhancedCloseCombatSystem ? gSkillTraitValues.ubModifierForAPsAddedOnAimedPunches : 6)) &&
							((HAS_SKILL_TRAIT( pSoldier, MARTIAL_ARTS_NT)) && gGameOptions.fNewTraitSystem ) )
						{
							ubExpGain *= 2;
						}
					}

					if ( pTargetSoldier->status().flags() & SOLDIER_VEHICLE || AM_A_ROBOT( pTargetSoldier ) || ARMED_VEHICLE( pTargetSoldier ) || ENEMYROBOT( pTargetSoldier ) )
					{
						ubExpGain = 0;
					}
					else if ( pTargetSoldier->identity().bodyType() == COW || pTargetSoldier->identity().bodyType() == CROW )
					{
						ubExpGain /= 2;
					}

					StatChange( pSoldier, DEXTAMT, ubExpGain, FALSE );
					StatChange( pSoldier, STRAMT,  (ubExpGain+1)/3, FALSE );
					StatChange( pSoldier, AGILAMT, (ubExpGain+1)/3, FALSE );
				}
			}
			else if ( pSoldier->roster().team() != gbPlayerNum && pTargetSoldier->roster().team() == gbPlayerNum )
			{
				// being attacked... if successfully dodged, give experience
				if ( iDiceRoll > iHitChance )
				{
					// SANDRO - Enhanced Close Combat System - More logical - give EXP for dodging to Agility most 
					if (gGameExternalOptions.fEnhancedCloseCombatSystem)
					{ 
						StatChange( pTargetSoldier, DEXTAMT, 5, FALSE ); // 4 istead of 8
						StatChange( pTargetSoldier, STRAMT, 2, FALSE ); // 2 instead of 3
						StatChange( pTargetSoldier, AGILAMT, 8, FALSE ); // 8 instead of 3
					}
					else
					{
						StatChange( pTargetSoldier, DEXTAMT, 8, FALSE );
						StatChange( pTargetSoldier, STRAMT, 3, FALSE );
						StatChange( pTargetSoldier, AGILAMT, 3, FALSE );
					}
				}
			}

			// WDS 07/19/2008 - Random number use fix
			const CampaignApplicationPolicy campaignPolicy(
				GetGameContext().capabilities());
			if ( iDiceRoll < iHitChance ||
				( campaignPolicy.hasMeanwhileScenes() && AreInMeanwhile( ) ) )
			{
				// CALCULATE DAMAGE!
				iImpact = HTHImpact( pSoldier, pTargetSoldier, (iHitChance - iDiceRoll), FALSE );

				// SANDRO - new merc records - times wounded (punched)
				if ( pTargetSoldier->identity().profile() != NO_PROFILE )
					gMercProfiles[ pTargetSoldier->identity().profile() ].records.usTimesWoundedPunched++;

				// Send event for getting hit
				memset( &(SWeaponHit), 0, sizeof( SWeaponHit ) );
				SWeaponHit.usSoldierID			= pTargetSoldier->identity().id();
				SWeaponHit.usWeaponIndex		= pSoldier->attackSelection().weapon();
				SWeaponHit.sDamage					= (INT16) iImpact;
				SWeaponHit.usDirection			= (UINT8)GetDirectionFromGridNo( pSoldier->position().gridNo(), pTargetSoldier );
				SWeaponHit.sXPos						= (INT16)pTargetSoldier->position().worldX();
				SWeaponHit.sYPos						= (INT16)pTargetSoldier->position().worldY();
				SWeaponHit.sZPos						= 20;
				SWeaponHit.sRange						= 1;
				SWeaponHit.ubAttackerID			= pSoldier->identity().id();
				SWeaponHit.fHit							= TRUE;
				SWeaponHit.ubSpecial				= FIRE_WEAPON_NO_SPECIAL;
				AddGameEvent( S_WEAPONHIT, (UINT16) 20, &SWeaponHit );

				// anv: enemy taunts on hit
				PossiblyStartEnemyTaunt( pSoldier, TAUNT_HIT_HTH, pTargetSoldier->identity().id() );
				PossiblyStartEnemyTaunt( pTargetSoldier, TAUNT_GOT_HIT_HTH, pSoldier->identity().id() );
			}
			else
			{
				// anv: enemy taunts on miss
				PossiblyStartEnemyTaunt( pSoldier, TAUNT_MISS_HTH, pTargetSoldier->identity().id() );
				if( pTargetSoldier->awareness().opponentKnowledge()[ pSoldier->identity().id() ] == SEEN_CURRENTLY )
					PossiblyStartEnemyTaunt( pTargetSoldier, TAUNT_GOT_MISSED_HTH, pSoldier->identity().id() );

				//INT16 sMinAPCost = MinAPsToAttack(pTargetSoldier, pSoldier->sGridNo, TRUE, 0, 0);
				UINT8 ubCounterattackChance = EffectiveDexterity(pTargetSoldier, FALSE) * (100 + pTargetSoldier->vitals().breath()) / 200;

				// halve chance for counterattack if boxer was hit recently
				if (TacticalActorConditions::hasTakenLargeHit(*pTargetSoldier))
					ubCounterattackChance /= 2;

				// sevenfm: possibly counterattack when boxing
				if (pTargetSoldier->actionPoints().current() > 0 &&
					gGameOptions.fNewTraitSystem &&
					gTacticalStatus.bBoxingState == BOXING &&
					(pTargetSoldier->status().flags() & SOLDIER_BOXER) &&
					Chance(ubCounterattackChance) &&
					IS_MERC_BODY_TYPE(pSoldier) &&
					IS_MERC_BODY_TYPE(pTargetSoldier) &&
					gAnimControl[pTargetSoldier->animationPlayback().state()].ubEndHeight == ANIM_STAND &&
					!(pTargetSoldier->featureFlags().secondaryFlags() & SOLDIER_BACK_ATTACK) &&
					(!pTargetSoldier->inventory()[HANDPOS].exists() || Item[pTargetSoldier->inventory()[HANDPOS].usItem].usItemClass & (IC_BLADE | IC_THROWING_KNIFE | IC_PUNCH) || !pTargetSoldier->inventory()[SECONDHANDPOS].exists()))
				{
					if (!(Item[pTargetSoldier->inventory()[HANDPOS].usItem].usItemClass & (IC_BLADE | IC_THROWING_KNIFE | IC_PUNCH)) &&
						!pTargetSoldier->inventory()[SECONDHANDPOS].exists())
					{
						UINT16 usOldHandItem = pTargetSoldier->inventory()[HANDPOS].usItem;
						SwapHandItems(pTargetSoldier);
						(void)TacticalActorRangedActions::refreshAfterHandItemChange(
							*pTargetSoldier,
							usOldHandItem,
							pTargetSoldier->inventory()[HANDPOS].usItem);
						HandleSight(pTargetSoldier, SIGHT_LOOK);

						if (pTargetSoldier->roster().team() == gbPlayerNum)
						{
							fCharacterInfoPanelDirty = TRUE;
							fInterfacePanelDirty = DIRTYLEVEL2;
						}
					}

					pTargetSoldier->aiPlanning().aimTime() = 0;
					if (pTargetSoldier->actionPoints().current() >= MinAPsToAttack(pTargetSoldier, pSoldier->position().gridNo(), TRUE, 1, 0) && Chance(EffectiveStrength(pTargetSoldier, FALSE) / 4))
						pTargetSoldier->aiPlanning().aimTime() = 1;

					pTargetSoldier->attackSelection().meleeLocation() = AIM_SHOT_RANDOM;
					if (gAnimControl[pSoldier->animationPlayback().state()].ubEndHeight > ANIM_PRONE)
					{
						if (Chance((6 + EffectiveDexterity(pTargetSoldier, FALSE) / 10 + 5 * NUM_SKILL_TRAITS(pTargetSoldier, MARTIAL_ARTS_NT)) * 100 / (100 + pSoldier->vitals().breath())))
							pTargetSoldier->attackSelection().meleeLocation() = AIM_SHOT_HEAD;
						else if (Chance(pSoldier->vitals().breath() * EffectiveWisdom(pTargetSoldier) / (100 + EffectiveDexterity(pTargetSoldier, FALSE))))
							pTargetSoldier->attackSelection().meleeLocation() = AIM_SHOT_LEGS;
						else
							pTargetSoldier->attackSelection().meleeLocation() = AIM_SHOT_TORSO;
					}

					HandleItem(pTargetSoldier, pSoldier->position().gridNo(), pTargetSoldier->position().level(), pTargetSoldier->inventory()[HANDPOS].usItem, FALSE);
				}
			}
		}
	}

	// anv: hth (inluding blunt weapons) attack noise
	UINT16 usUBItem = TacticalActorEquipment::usedWeaponNumber(*pSoldier, &pSoldier->inventory()[ pSoldier->attackSelection().hand() ] );
	UINT8 ubVolume = Weapon[ usUBItem ].ubAttackVolume;
	// sevenfm: better make it NOISE_BULLET_IMPACT instead of NOISE_UNKNOWN so AI can associate it with enemy presence
	MakeNoise(pSoldier->identity().id(), pSoldier->position().gridNo(), pSoldier->position().level(), pSoldier->position().terrainType(), ubVolume, NOISE_BULLET_IMPACT);

	// possibly reduce monster smell (gunpowder smell)
	if ( pSoldier->perception().monsterSmell() > 0 && Random( 5 ) == 0 )
	{
		pSoldier->perception().monsterSmell()--;
	}
	
	return( TRUE );
}

BOOLEAN UseThrown( TacticalActor *pSoldier, INT32 sTargetGridNo )
{
	UINT32		uiHitChance;
	INT8			bLoop;
	SoldierID	ubTargetID;
	TacticalActor	*pTargetSoldier;
	//INT16			sAPCost = 0;//dnl ch72 180913

	uiHitChance = CalcThrownChanceToHit( pSoldier, sTargetGridNo, pSoldier->aiPlanning().aimTime(), AIM_SHOT_TORSO );

	#ifdef JA2BETAVERSION
	if ( gfReportHitChances )
	{
		ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"Hit chance was %ld, (range %d)", uiHitChance, PythSpacesAway( pSoldier->position().gridNo(), sTargetGridNo ) );
	}
	#endif

	if ( pSoldier->roster().team() == gbPlayerNum && IsJa2TacticalCombatActive() )
	{
		// check target gridno
		ubTargetID = WhoIsThere2( pSoldier->targeting().gridNo(), pSoldier->targeting().level() );
		if ( ubTargetID == NOBODY )
		{
			pTargetSoldier = NULL;
		}
		else
		{
			pTargetSoldier =
				GetJa2SoldierRepository().resolve(ubTargetID.i);
		}

		if ( pTargetSoldier && pTargetSoldier->roster().team() == pSoldier->roster().team() )
		{
			// ignore!
			pTargetSoldier = NULL;
		}

		// Snap: Find the number of real targets for grenade attack
		UINT16 usNumTargets = 0;
		if ( pTargetSoldier != NULL )
		{
			usNumTargets++;
		}
		// search for an opponent near the target gridno
		for ( bLoop = 0; bLoop < NUM_WORLD_DIRECTIONS; bLoop++ )
		{
			ubTargetID = WhoIsThere2( NewGridNo( pSoldier->targeting().gridNo(), DirectionInc( bLoop ) ), pSoldier->targeting().level() );
			pTargetSoldier = NULL;
			if ( ubTargetID != NOBODY )
			{
				pTargetSoldier =
					GetJa2SoldierRepository().resolve(
						ubTargetID.i);
				if ( pTargetSoldier->roster().team() != pSoldier->roster().team() )
				{
					usNumTargets++;
				}
			}
		}

		if ( usNumTargets )
		{
			// ok this is a real attack on someone, grant experience
			// Snap: calculate experience points for strength: weight x distance
			UINT16 usHandItem = pSoldier->inventory()[HANDPOS].usItem;
			// calculate actual range (in world units)
			INT32 iRange = GetRangeInCellCoordsFromGridNoDiff( pSoldier->position().gridNo(), sTargetGridNo );
			// 10 points for a regular grenade thrown at 100 units (1 cell = 10 units)
			UINT16 usExpGain = ( Item[usHandItem].ubWeight * iRange + 30) / 60;
			StatChange( pSoldier, STRAMT, usExpGain, FALSE );

			// Snap: calculate experience points for dexterity and marksmanship
			usExpGain = 5     // For at least one target
				+ 2*(usNumTargets-1);   // For every additional target
			// how likely is it that we hit the target?
			BOOLEAN fGonnaHit = PreRandom(100) < uiHitChance;
			if ( fGonnaHit ) usExpGain *= 2;   // For actually hitting the target :)
			usExpGain += (UINT16) (100 - uiHitChance) / 10; // Extra exp for a difficult target
			StatChange( pSoldier, DEXTAMT, usExpGain / 2, ( fGonnaHit ? FALSE : FROM_FAILURE ) );
			StatChange( pSoldier, MARKAMT, usExpGain / 2, ( fGonnaHit ? FALSE : FROM_FAILURE ) );

			/*if ( uiDiceRoll < uiHitChance )
			{
				usExpGain *= 2;
				usExpGain += (UINT16) ( 100 - uiHitChance ) / 10;
				StatChange( pSoldier, DEXTAMT, usExpGain / 2, FALSE );
				StatChange( pSoldier, MARKAMT, usExpGain / 2, FALSE );
			}
			else
			{
				StatChange( pSoldier, DEXTAMT, usExpGain / 2, FROM_FAILURE );
				StatChange( pSoldier, MARKAMT, usExpGain / 2, FROM_FAILURE );
			}*/
		}
	}


	/////////////////////////////////////////////////////////////////////////////////////
	// SANDRO - new mercs' records
	if ( Item[ pSoldier->inventory()[HANDPOS].usItem ].usItemClass == IC_GRENADE || Item[ pSoldier->inventory()[HANDPOS].usItem ].usItemClass == IC_BOMB || Item[ pSoldier->inventory()[HANDPOS].usItem ].usItemClass == IC_THROWN)
	{
		gMercProfiles[ pSoldier->identity().profile() ].records.usGrenadesThrown++;
	}
	/////////////////////////////////////////////////////////////////////////////////////

	CalculateLaunchItemParamsForThrow( pSoldier, sTargetGridNo, pSoldier->targeting().level(), (INT16)(pSoldier->targeting().level() * 256 ), &(pSoldier->inventory()[ HANDPOS ] ), uiHitChance, THROW_ARM_ITEM, 0, pSoldier->inventory()[HANDPOS].usItem );

	// anv: knife throw attack noise
	UINT16 usItem = TacticalActorEquipment::usedWeaponNumber(*pSoldier, &pSoldier->inventory()[pSoldier->attackSelection().hand()]);
	UINT8 ubVolume = Weapon[usItem].ubAttackVolume;

	pSoldier->runtime().pendingAction.grenadeItem = 0;

	// grenade pin sound
	if (usItem && Item[usItem].usItemClass != IC_THROWING_KNIFE)
	{
		pSoldier->runtime().pendingAction.grenadeItem = usItem;
		ubVolume = 10;
	}

	if (ubVolume > 0)
	{
		// sevenfm: better make it NOISE_GRENADE_IMPACT instead of NOISE_UNKNOWN so AI can associate it with enemy presence
		MakeNoise(pSoldier->identity().id(), pSoldier->position().gridNo(), pSoldier->position().level(), pSoldier->position().terrainType(), ubVolume, NOISE_GRENADE_IMPACT);
	}

	HandleSoldierThrowItem(pSoldier, pSoldier->targeting().gridNo());
	pSoldier->inventory()[HANDPOS].RemoveObjectsFromStack(1);
	// The pending throw is one item: the copy taken for the ballistics holds the
	// whole hand stack, and a throw halted before launch returns that copy to the
	// inventory, which already lost the thrown item above.
	if (OBJECTTYPE* thrown = pSoldier->pendingItem().object())
		if (thrown->ubNumberOfObjects > 1)
			thrown->RemoveObjectsFromStack(thrown->ubNumberOfObjects - 1);

	return( TRUE );
}

// Flugente: this function calls UseLauncher and handles the firing of severeal shots at once
BOOLEAN UseLauncherWrapper( TacticalActor *pSoldier, INT32 sTargetGridNo )
{
	// determine how many barrels to fire - if we want more than 1, check whether the gun supports this, if not, adjust
	UINT8 barrelstofire = 1;
	pSoldier->fireControl().selectBarrelMode( max( 1, pSoldier->fireControl().barrelMode() ) );
	if ( pSoldier->fireControl().barrelMode() > barrelstofire )
	{
		// determine how many barrels the gun can fire in the first place (we need this check in case the weapon changed in our hands or we firing a different weapon from the second hand)
		OBJECTTYPE* pObjUsed = TacticalActorEquipment::usedWeapon(*pSoldier, &pSoldier->inventory()[pSoldier->attackSelection().hand()] );

		barrelstofire = GetFittingBarrelMode( pObjUsed->usItem, pSoldier->fireControl().barrelMode() );

		// limit shots by ammo
		//barrelstofire = min( barrelstofire, ( *pObjUsed )[0]->data.gun.ubGunShotsLeft );
	}

	for ( pSoldier->fireControl().barrelCounter() = 0; pSoldier->fireControl().barrelCounter() < barrelstofire; ++pSoldier->fireControl().barrelCounter() )
	{
		UseLauncher( pSoldier, sTargetGridNo );
	}

	return TRUE;
}

BOOLEAN UseLauncher( TacticalActor *pSoldier, INT32 sTargetGridNo )
{
	UINT32			uiHitChance;
	INT16				sAPCost = 0;
	INT32				iBPCost = 0;
	OBJECTTYPE	Launchable;
	OBJECTTYPE * pObj;
	UINT16			usItemNum;
	INT32       iID;
	REAL_OBJECT *pObject;

	DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("UseLauncher, target = %d", sTargetGridNo) );
	usItemNum = pSoldier->attackSelection().weapon();

	if ( !EnoughAmmo( pSoldier, TRUE, pSoldier->attackSelection().hand() ) )
	{
		return( FALSE );
	}

	pObj = &(pSoldier->inventory()[HANDPOS]);
	attachmentList::iterator iter;
	for (iter = (*pObj)[0]->attachments.begin(); iter != (*pObj)[0]->attachments.end(); ++iter) {
		if ( Item[ iter->usItem ].usItemClass & IC_EXPLOSV && iter->exists())
		{
			break;
		}
	}
	if (iter == (*pObj)[0]->attachments.end())
	{
		// this should not happen!!
		return( FALSE );
	}

	//CHRISL: Added a magsize value to Explosives.xml which is checked by GetExpMagSize.  This will allow OAS to load individual grenades into
	//	multi-launch grenades and fire correctly
	//if ( Weapon[GetAttachedGrenadeLauncher(pObj)].ubMagSize > 1 || ( Item[pObj->usItem].grenadelauncher && GetMagSize(pObj) > 1 ))
	if(GetExpMagSize(&(*iter)) > 1)
		CreateItem( iter->usItem, 100, &Launchable );
	else
		CreateItem( iter->usItem, (*iter)[0]->data.objectStatus, &Launchable );
	//if ( pSoldier->attackSelection().weapon() == pObj->usItem )
	//{
		DeductAmmo( pSoldier, HANDPOS );
	//}
	//else
	//{
	//	// Firing an attached grenade launcher... the attachment we found above
	//	// is the one to remove!
	//	RemoveAttachment( pObj, bAttachPos);
	//}

	// Flugente fix: until now, pobj was always used to determine wether the explosive weapon will fail - but in the case of underbarrel weapons that wasn't the gun fired
	// we now determine the real weapon being fired
	OBJECTTYPE* pgunobj = pObj;
	if ( pSoldier->attackSelection().weaponMode() & (WM_ATTACHED_GL|WM_ATTACHED_GL_BURST|WM_ATTACHED_GL_AUTO) )
	{
		// firing an attached weapon 
		attachmentList::iterator iterend = (*pObj)[0]->attachments.end();
		for (attachmentList::iterator iter = (*pObj)[0]->attachments.begin(); iter != iterend; ++iter) 
		{
			if ( iter->exists() && Item[ iter->usItem ].usItemClass & IC_LAUNCHER )
			{
				pgunobj = &(*iter);
				break;
			}
		}
	}
	
	// Flugente: campaign stats
	gCurrentIncident.AddStat( pSoldier, CAMPAIGNHISTORY_TYPE_SHOT );

	if ( Weapon[Item[(pgunobj)->usItem].ubClassIndex].ubWeaponType == GUN_SN_RIFLE )
	{
		if ( pSoldier->roster().team() == OUR_TEAM || pSoldier->roster().team() == MILITIA_TEAM )
			gCurrentIncident.usIncidentFlags |= INCIDENT_SNIPERS_PLAYERSIDE;
		else
			gCurrentIncident.usIncidentFlags |= INCIDENT_SNIPERS_ENEMY;
	}

	// ATE: Check here if the launcher should fail 'cause of bad status.....
	if ( WillExplosiveWeaponFail( pSoldier, pgunobj ) )
	{
		GunIncreaseHeat( pgunobj, pSoldier );

		// Explode dude!

		// So we still should have ABC > 0
		// Begin explosion due to failure...
		INT16 sX, sY;
		ConvertGridNoToCenterCellXY(pSoldier->position().gridNo(), &sX, &sY);
		IgniteExplosion( pSoldier->identity().id(), sX, sY, 0, pSoldier->position().gridNo(), Launchable.usItem, pSoldier->position().level() );

		// Reduce again for attack end 'cause it has been incremented for a normal attack
		// Nope, not anymore.
		DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("@@@@@@@ Freeing up attacker - ATTACK ANIMATION %s ENDED BY BAD EXPLOSIVE CHECK, Now %d", gAnimControl[ pSoldier->animationPlayback().state() ].zAnimStr, GetJa2PendingTacticalCombatActions() ) );
		DebugAttackBusy( String("@@@@@@@ Freeing up attacker - ATTACK ANIMATION %s ENDED BY BAD EXPLOSIVE CHECK\n", gAnimControl[ pSoldier->animationPlayback().state() ].zAnimStr ) );
		// ReduceAttackBusyCount( pSoldier->identity().id(), FALSE );

		// So all's well, should be good from here....
		return( FALSE );
	}

	GunIncreaseHeat( pgunobj, pSoldier );

	// Flugente: if we are using a rifle grenade, we also use up one of the gun's bullets
	if ( IsAttachmentClass(pgunobj->usItem, AC_RIFLEGRENADE) )
	{
		if ( (*pObj)[0]->data.gun.ubGunShotsLeft> 0 )
			(*pObj)[0]->data.gun.ubGunShotsLeft--;

		// increase heat, as we 'fired' a bullet
		GunIncreaseHeat( pObj, pSoldier );
	}

	if ( Weapon[ usItemNum ].sSound != NO_WEAPON_SOUND  )
	{
		if (Item[ usItemNum ].usItemClass == IC_GUN  )
			PlayJA2Sample( Weapon[ UNDER_GLAUNCHER ].sSound, RATE_11025, SoundVolume( HIGHVOLUME, pSoldier->position().gridNo() ), 1, SoundDir( pSoldier->position().gridNo() ) );
		else
			PlayJA2Sample( Weapon[ usItemNum ].sSound, RATE_11025, SoundVolume( HIGHVOLUME, pSoldier->position().gridNo() ), 1, SoundDir( pSoldier->position().gridNo() ) );
	}

	uiHitChance = CalcThrownChanceToHit( pSoldier, sTargetGridNo, pSoldier->aiPlanning().aimTime(), AIM_SHOT_TORSO );

	#ifdef JA2BETAVERSION
	if ( gfReportHitChances )
	{
		ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"Hit chance was %ld, (range %d)", uiHitChance, PythSpacesAway( pSoldier->position().gridNo(), sTargetGridNo ) );
	}
	#endif
	
	if ( Item[ usItemNum ].usItemClass == IC_LAUNCHER )
	{
		// Preserve gridno!
		//pSoldier->targeting().lastGridNo() = sTargetGridNo;

		//sAPCost = MinAPsToAttack( pSoldier, sTargetGridNo, TRUE );

		sAPCost = CalcTotalAPsToAttack( pSoldier, sTargetGridNo, FALSE, pSoldier->aiPlanning().shownAimTime() );
		// SANDRO: get BP cost for weapon manipulating
		if ( gGameExternalOptions.ubEnergyCostForWeaponWeight )
			iBPCost = sAPCost * GetBPCostPer10APsForGunHolding( pSoldier ) / 10;
		else 
			iBPCost = 0;
	}
	else
	{
		// Throw....
		sAPCost = MinAPsToThrow( pSoldier, sTargetGridNo, FALSE );
		// SANDRO: get BP cost for weapon manipulating
		if ( gGameExternalOptions.ubEnergyCostForWeaponWeight )
			iBPCost = sAPCost * GetBPCostPer10APsForGunHolding( pSoldier ) / 10;
		else 
			iBPCost = 0;
	}

	if ( !pSoldier->fireControl().barrelCounter() )
	{
		if ( pSoldier->fireControl().burstCounter() )
		{
			// ONly deduct points once
			if ( pSoldier->fireControl().burstCounter() == 1 )
			{
				DeductPoints( pSoldier, sAPCost, iBPCost, AFTERSHOT_INTERRUPT );
			}
		}
		else
		{
			DeductPoints( pSoldier, sAPCost, iBPCost, AFTERSHOT_INTERRUPT );
		}
	}

	/////////////////////////////////////////////////////////////////////////////////////
	// SANDRO - new mercs' records
	if ( Item[ usItemNum ].usItemClass == IC_LAUNCHER || ItemIsGrenadeLauncher(usItemNum) ||
		ItemIsRocketLauncher(usItemNum) || ItemIsSingleShotRocketLauncher(usItemNum) || ItemIsMortar(usItemNum) )
	{
		gMercProfiles[ pSoldier->identity().profile() ].records.usMissilesLaunched++;
	}
	/////////////////////////////////////////////////////////////////////////////////////

	CalculateLaunchItemParamsForThrow( pSoldier, sTargetGridNo, pSoldier->targeting().level(), 0, &Launchable, uiHitChance, THROW_ARM_ITEM, 0, usItemNum );

	// Flugente: depending on fire mode, delay explosion
	if ( pSoldier->fireControl().delaysGrenadeLauncherExplosion() )
	{
		( *pSoldier->pendingItem().object() )[0]->data.sObjectFlag |= DELAYED_GRENADE_EXPLOSION;
	}

	iID = CreatePhysicalObject( pSoldier->pendingItem().object(), pSoldier->pendingItem().throwParameters()->dLifeSpan,  pSoldier->pendingItem().throwParameters()->dX, pSoldier->pendingItem().throwParameters()->dY, pSoldier->pendingItem().throwParameters()->dZ, pSoldier->pendingItem().throwParameters()->dForceX, pSoldier->pendingItem().throwParameters()->dForceY, pSoldier->pendingItem().throwParameters()->dForceZ, pSoldier->identity().id(), pSoldier->pendingItem().throwParameters()->ubActionCode, pSoldier->pendingItem().throwParameters()->uiActionData, FALSE );

	// OJW - 20091002 - Explosives
	if (is_networked && is_client)
	{
		if (IsLocallyControlledMultiplayerActor(pSoldier))
		{
			send_grenade( pSoldier->pendingItem().object(), pSoldier->pendingItem().throwParameters()->dLifeSpan,	pSoldier->pendingItem().throwParameters()->dX, pSoldier->pendingItem().throwParameters()->dY, pSoldier->pendingItem().throwParameters()->dZ, pSoldier->pendingItem().throwParameters()->dForceX, pSoldier->pendingItem().throwParameters()->dForceY, pSoldier->pendingItem().throwParameters()->dForceZ, sTargetGridNo, pSoldier->identity().id(), pSoldier->pendingItem().throwParameters()->ubActionCode, pSoldier->pendingItem().throwParameters()->uiActionData, iID, false);
		}
	}

	pObject = &( ObjectSlots[ iID ] );
  //pObject->fPotentialForDebug = TRUE;

	pSoldier->pendingItem().clearThrowTransaction();

	if ( pSoldier->fireControl().burstCounter() && !pSoldier->fireControl().barrelCounter() )
	{
		// done, if bursting, increment
		pSoldier->fireControl().burstCounter()++;
	}
	
	// anv: launcher attack noise
	UINT16 usUBItem = TacticalActorEquipment::usedWeaponNumber(*pSoldier, &pSoldier->inventory()[ pSoldier->attackSelection().hand() ] );
	UINT8 ubVolume = Weapon[ usUBItem ].ubAttackVolume;
	// sevenfm: better make it NOISE_GUNFIRE instead of NOISE_UNKNOWN so AI can associate it with enemy presence
	MakeNoise(pSoldier->identity().id(), pSoldier->position().gridNo(), pSoldier->position().level(), pSoldier->position().terrainType(), ubVolume, NOISE_GUNFIRE);

	return( TRUE );
}

BOOLEAN DoSpecialEffectAmmoMiss( SoldierID ubAttackerID, UINT16 usWeaponIndex, INT32 sGridNo, INT16 sXPos, INT16 sYPos, INT16 sZPos, BOOLEAN fSoundOnly, BOOLEAN fFreeupAttacker, INT32 iBullet )
{
	ANITILE_PARAMS	AniParams;
	UINT8			ubAmmoType = 0;
	UINT16          usItem = usWeaponIndex;

	// Flugente: check for underbarrel weapons and use that object if necessary
	if ( ubAttackerID != NOBODY )
	{
		TacticalActor* attacker =
			GetJa2SoldierRepository().resolve(ubAttackerID.i);
		OBJECTTYPE* pObj = TacticalActorEquipment::usedWeapon(
			*attacker,
			&attacker->inventory()[attacker->attackSelection().hand()]);

		ubAmmoType = (*pObj)[0]->data.gun.ubGunAmmoType;
		usItem     = (*pObj).usItem;
	}

	memset( &AniParams, 0, sizeof( ANITILE_PARAMS ) );

	if ( AmmoTypes[ubAmmoType].explosionSize == 1 )
	{
		if ( !fSoundOnly )
		{
			AniParams.sGridNo						= sGridNo;
			AniParams.ubLevelID						= ANI_TOPMOST_LEVEL;
			AniParams.sDelay						= (INT16)( 100 );
			AniParams.sStartFrame					= 0;
			AniParams.uiFlags						= ANITILE_CACHEDTILE | ANITILE_FORWARD | ANITILE_ALWAYS_TRANSLUCENT;
			AniParams.sX							= sXPos;
			AniParams.sY							= sYPos;
			AniParams.sZ							= sZPos;

			strcpy( AniParams.zCachedFile, "TILECACHE\\MINIBOOM.STI" );

			CreateAnimationTile( &AniParams );

			if ( fFreeupAttacker )
			{
				RemoveBullet( iBullet );
				// 0verhaul:  No longer necessary
				// DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("@@@@@@@ Freeing up attacker - bullet hit structure - explosive ammo") );
				// FreeUpAttacker( (UINT8) ubAttackerID );
			}
		}
		
		if (!TileIsOutOfBounds(sGridNo))
		{
			PlayJA2Sample( SMALL_EXPLODE_1 , RATE_11025, SoundVolume( (INT8)HIGHVOLUME, sGridNo ), 1, SoundDir( sGridNo ) );
		}
		else
		{
			PlayJA2Sample( SMALL_EXPLODE_1 , RATE_11025, MIDVOLUME, 1, MIDDLE );
		}

		return( TRUE );
	}
	else if ( AmmoTypes[ubAmmoType].explosionSize == 2 )
	{
		if ( !fSoundOnly )
		{
			AniParams.sGridNo						= sGridNo;
			AniParams.ubLevelID						= ANI_TOPMOST_LEVEL;
			AniParams.sDelay						= (INT16)( 100 );
			AniParams.sStartFrame					= 0;
			AniParams.uiFlags						= ANITILE_CACHEDTILE | ANITILE_FORWARD | ANITILE_ALWAYS_TRANSLUCENT;
			AniParams.sX							= sXPos;
			AniParams.sY							= sYPos;
			AniParams.sZ							= sZPos;

			strcpy( AniParams.zCachedFile, "TILECACHE\\ZGRAV_D.STI" );

			CreateAnimationTile( &AniParams );

			if ( fFreeupAttacker )
			{
				RemoveBullet( iBullet );
				// 0verhaul:  No longer necessary.
				// DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("@@@@@@@ Freeing up attacker - bullet hit structure - explosive ammo") );
				// FreeUpAttacker( (UINT8) ubAttackerID );
			}
		}
		
		if (!TileIsOutOfBounds(sGridNo))
		{
			PlayJA2Sample( EXPLOSION_1 , RATE_11025, SoundVolume( (INT8)HIGHVOLUME, sGridNo ), 1, SoundDir( sGridNo ) );
		}
		else
		{
			PlayJA2Sample( EXPLOSION_1 , RATE_11025, MIDVOLUME, 1, MIDDLE );
		}

		return( TRUE );
	}
	else if ( AmmoTypes[ubAmmoType].explosionSize == 3 )
	{
		if ( !fSoundOnly )
		{
			AniParams.sGridNo						= sGridNo;
			AniParams.ubLevelID						= ANI_TOPMOST_LEVEL;
			AniParams.sDelay						= (INT16)( 100 );
			AniParams.sStartFrame					= 0;
			AniParams.uiFlags						= ANITILE_CACHEDTILE | ANITILE_FORWARD | ANITILE_ALWAYS_TRANSLUCENT;
			AniParams.sX							= sXPos;
			AniParams.sY							= sYPos;
			AniParams.sZ							= sZPos;

			strcpy( AniParams.zCachedFile, "TILECACHE\\ZGRAV_C.STI" );

			CreateAnimationTile( &AniParams );

			if ( fFreeupAttacker )
			{
				RemoveBullet( iBullet );
				// 0verhaul:  No longer necessary.
				// DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("@@@@@@@ Freeing up attacker - bullet hit structure - explosive ammo") );
				// FreeUpAttacker( (UINT8) ubAttackerID );
			}
		}
		
		if (!TileIsOutOfBounds(sGridNo))
		{
			PlayJA2Sample( EXPLOSION_BLAST_2 , RATE_11025, SoundVolume( (INT8)HIGHVOLUME, sGridNo ), 1, SoundDir( sGridNo ) );
		}
		else
		{
			PlayJA2Sample( EXPLOSION_BLAST_2 , RATE_11025, MIDVOLUME, 1, MIDDLE );
		}

		return( TRUE );
	}
	else if ( AmmoTypes[ubAmmoType].monsterSpit )
	{
    // Increment attack busy...
	  // GetJa2PendingTacticalCombatActions()++;
	  // DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("Incrementing Attack: Explosion gone off, COunt now %d", GetJa2PendingTacticalCombatActions() ) );

		PlayJA2Sample( CREATURE_GAS_NOISE, RATE_11025, SoundVolume( HIGHVOLUME, sGridNo ), 1, SoundDir( sGridNo ) );
		// 0verhaul:  Not ready to simplify this to a single call yet.  What we need in order to
		// fix this correctly is to detach 'alien spit' as a special caliber and instead add 3 new calibers for actual "ammo":
		// very small spit, small spit, and large spit.  Then we need to add a special effect miss index to point to the
		// appropriate smoke effect to disperse.
		//NewSmokeEffect( sGridNo, usItem, 0, ubAttackerID);

	    // Do Spread effect.......
		switch( usItem )
	    {
  			case CREATURE_YOUNG_MALE_SPIT:
			case CREATURE_INFANT_SPIT:

		  	NewSmokeEffect( sGridNo, VERY_SMALL_CREATURE_GAS, 0, ubAttackerID );
	        break;
	      case CREATURE_OLD_MALE_SPIT:
		  	NewSmokeEffect( sGridNo, SMALL_CREATURE_GAS, 0, ubAttackerID );
			break;

	      case CREATURE_QUEEN_SPIT:
		  	NewSmokeEffect( sGridNo, LARGE_CREATURE_GAS, 0, ubAttackerID );
			break;
	    }
	}

	return( FALSE );
}


void WeaponHit( SoldierID usSoldierID, UINT16 usWeaponIndex, INT16 sDamage, INT16 sBreathLoss, UINT16 usDirection, INT16 sXPos, INT16 sYPos, INT16 sZPos, INT16 sRange, SoldierID ubAttackerID, BOOLEAN fHit, UINT8 ubSpecial, UINT8 ubHitLocation )
{
	TacticalActor*			pTargetSoldier = NULL;
	TacticalActor*			pSoldier = NULL;
	OBJECTTYPE*			pObj = NULL;

	// Get attacker
	if ( ubAttackerID != NOBODY )
	{
		pSoldier =
			GetJa2SoldierRepository().resolve(ubAttackerID.i);

		// Flugente: check for underbarrel weapons and use that object if necessary
		pObj			= TacticalActorEquipment::usedWeapon(*pSoldier, &pSoldier->inventory()[pSoldier->attackSelection().hand()] );
	}

	// Get Target
	pTargetSoldier =
		GetJa2SoldierRepository().resolve(usSoldierID.i);

	MakeNoise( ubAttackerID, pTargetSoldier->position().gridNo(), pTargetSoldier->position().level(), gpWorldLevelData[pTargetSoldier->position().gridNo()].ubTerrainID, Weapon[ usWeaponIndex ].ubHitVolume, NOISE_BULLET_IMPACT );

	// CALLAHAN START BUGFIX
	// Provisions for Fragments, which are resulting from a different weapon than the one we are holding in our hand.
	UINT8 ubAmmoType = 0;
	if ( pObj && (pObj->usItem == usWeaponIndex || EXPLOSIVE_GUN( usWeaponIndex ) ) )	// WANNE: This fixes the bug, that ONE shot LAWs do not explode on a direct target hit!
	{
		ubAmmoType = (*pObj)[0]->data.gun.ubGunAmmoType;
	}
	else
	{
		// Must be a fragment.
		ubAmmoType = Explosive[Item[usWeaponIndex].ubClassIndex].ubFragType;
		usWeaponIndex = 1; // Set to default gun.
	}
	
	if ( EXPLOSIVE_GUN( usWeaponIndex ) || AmmoTypes[ubAmmoType].explosionSize > 1)
	// CALLAHAN END BUGFIX
	{
		// Reduce attacker count!
		//TODO: Madd --- I don't think this code will ever get called for the HE ammo -- the EXPLOSIVE_GUN check filters out regular guns
		// marke test mag ammo type: pSoldier->inventory()[pSoldier->attackSelection().hand() ][0]->data.gun.ubGunAmmoType
                // 2cond 'or' added
		if (ItemIsRocketLauncher(usWeaponIndex) || AmmoTypes[ubAmmoType].explosionSize > 1 )
		{
			if (ItemIsSingleShotRocketLauncher(usWeaponIndex))
			{	
				if ( Item[usWeaponIndex].usBuddyItem != 0 && Item[Item[usWeaponIndex].usBuddyItem].usItemClass & IC_EXPLOSV )
				{
					IgniteExplosion( ubAttackerID, sXPos, sYPos, 0, GETWORLDINDEXFROMWORLDCOORDS( sYPos, sXPos ), Item[usWeaponIndex].usBuddyItem, pTargetSoldier->position().level() );
				}
				else
				{
					IgniteExplosion( ubAttackerID, sXPos, sYPos, 0, GETWORLDINDEXFROMWORLDCOORDS( sYPos, sXPos ), C1, pTargetSoldier->position().level() );
				}
			}
			// changed rpg type to work only with two flags matching
			else if ( pSoldier && !ItemIsSingleShotRocketLauncher(usWeaponIndex) && ItemIsRocketLauncher(usWeaponIndex))
				//we shouldn't be able to have an underbarrel firing mode in this step, so we keep the original code :JMich
			{
				DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("WeaponHit: RPG7 item: %d, Ammo: %d",pSoldier->inventory()[HANDPOS].usItem , pSoldier->inventory()[HANDPOS][0]->data.gun.usGunAmmoItem ) );

				IgniteExplosion( ubAttackerID, sXPos, sYPos, 0, GETWORLDINDEXFROMWORLDCOORDS( sYPos, sXPos ), pSoldier->inventory()[pSoldier->attackSelection().hand() ][0]->data.gun.usGunAmmoItem, pTargetSoldier->position().level() );
				
				//This is just to make multishot launchers work in semi auto. It's not really a permanent solution because it still doesn't allow autofire, but it will do for now.
				OBJECTTYPE * pLaunchable = FindLaunchableAttachment( &(pSoldier->inventory()[pSoldier->attackSelection().hand() ]), pSoldier->inventory()[pSoldier->attackSelection().hand() ].usItem );
				if(pLaunchable)
				{
					pSoldier->inventory()[pSoldier->attackSelection().hand() ][0]->data.gun.usGunAmmoItem = pLaunchable->usItem;
				}
				else
				{
					pSoldier->inventory()[pSoldier->attackSelection().hand() ][0]->data.gun.usGunAmmoItem = NONE;
				}
			}
		    else if ( AmmoTypes[ubAmmoType].explosionSize > 1)
			{
				// re-routed the Highexplosive value to define exposion type
				IgniteExplosion( ubAttackerID, sXPos, sYPos, 0, GETWORLDINDEXFROMWORLDCOORDS( sYPos, sXPos ), AmmoTypes[ubAmmoType].highExplosive, pTargetSoldier->position().level() );
				// pSoldier->inventory()[pSoldier->attackSelection().hand() ][0]->data.gun.usGunAmmoItem = NONE;
			}
		}
		else // tank cannon
		{
			// HEADROCK HAM 5 TODO: TANK_SHELL!
			IgniteExplosion( ubAttackerID, sXPos, sYPos, 0, GETWORLDINDEXFROMWORLDCOORDS( sYPos, sXPos ), TANK_SHELL, pTargetSoldier->position().level() );
		}

		// 0verhaul:  No longer necessary
		// DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("@@@@@@@ Freeing up attacker - end of LAW fire") );
		// FreeUpAttacker( ubAttackerID );
		return;
	}

	DoSpecialEffectAmmoMiss( ubAttackerID, usWeaponIndex, pTargetSoldier->position().gridNo(), sXPos, sYPos, sZPos, FALSE, FALSE, 0 );

	// OK, SHOT HAS HIT, DO THINGS APPROPRIATELY
	// ATE: This is 'cause of that darn smoke effect that could potentially kill
	// the poor bastard .. so check
	if ( !pTargetSoldier->animationActivity().externalDeath() )
	{
		TacticalActorDamageResolution::applyHit(*pTargetSoldier,  usWeaponIndex, sDamage, sBreathLoss, usDirection, sRange, ubAttackerID, ubSpecial, ubHitLocation, 0, NOWHERE );
	}
	// else
	// {
	//	Buddy had died from additional damage - free up attacker here...
	//	ReduceAttackBusyCount( pTargetSoldier->ubAttackerID, FALSE );
	//	DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("Special effect killed before bullet impact, attack count now %d", GetJa2PendingTacticalCombatActions()) );
	//	OutputDebugString( "Special effect killed before bullet impact\n" );
	// }
}


void StructureHit( INT32 iBullet, UINT16 usWeaponIndex, INT16 bWeaponStatus, SoldierID ubAttackerID, UINT16 sXPos, INT16 sYPos, INT16 sZPos, UINT16 usStructureID, INT32 iImpact, BOOLEAN fStopped )
{
	BOOLEAN			fDoMissForGun = FALSE;
	ANITILE			*pNode;
	INT32			sGridNo;
	INT8				bLevel;
	ANITILE_PARAMS	AniParams;
	UINT16			usMissTileIndex, usMissTileType;
	STRUCTURE		*pStructure = NULL;
	UINT32			uiMissVolume = MIDVOLUME;
	BOOLEAN			fHitSameStructureAsBefore;
	BULLET			*pBullet;
	TacticalActor		*pAttacker = NULL;
	OBJECTTYPE		*pObj = NULL;

	pBullet = GetBulletPtr( iBullet );
    Assert(pBullet);

	// Flugente: check for underbarrel weapons and use that object if necessary
	if ( ubAttackerID != NOBODY )
	{
		pAttacker =
			GetJa2SoldierRepository().resolve(ubAttackerID.i);
		pObj = TacticalActorEquipment::usedWeapon(
			*pAttacker,
			&pAttacker->inventory()[pAttacker->attackSelection().hand()]);
	}

	// HEADROCK HAM 5: Define differently for fragments
	UINT8 ubHitVolume = 0;
	UINT8 ubAmmoType = 0;

	if (pBullet->fFragment)
	{
		ubHitVolume = 1;
		ubAmmoType = Explosive[Item[pBullet->fromItem].ubClassIndex].ubFragType;
	}
	else
	{
		ubHitVolume = Weapon[usWeaponIndex].ubHitVolume;
		ubAmmoType = (*pObj)[0]->data.gun.ubGunAmmoType;
	}

	if ( fStopped && ubAttackerID != NOBODY )
	{
		if ( pAttacker->targeting().hasEngagedOpponent() )
		{
			TacticalActor* opponent =
				GetJa2SoldierRepository().resolve(
					pAttacker->targeting().engagedOpponent().i);
			// if it was another team shooting at someone under our control
			if ( pAttacker->roster().team() != opponent->roster().team() )
			{
				// if OPPONENT is under our control
				if ( opponent->roster().team() == gbPlayerNum )
				{
					// AGILITY GAIN: Opponent "dodged" a bullet shot at him (it missed)
					StatChange(
						opponent, AGILAMT, 5, FROM_FAILURE);
				}
			}
		}
	}

	if ( pBullet )
	{
		fHitSameStructureAsBefore = ( usStructureID == pBullet->usLastStructureHit );
	}
	else
	{
		// WTF?
		fHitSameStructureAsBefore = FALSE;
	}

	sGridNo = MAPROWCOLTOPOS( (sYPos/CELL_Y_SIZE), (sXPos/CELL_X_SIZE) );

	if (sZPos >= WALL_HEIGHT)
		bLevel = 1;
	else
		bLevel = 0;

	if ( !fHitSameStructureAsBefore )
	{
		MakeNoise(ubAttackerID, sGridNo, bLevel, gpWorldLevelData[sGridNo].ubTerrainID, ubHitVolume, NOISE_BULLET_IMPACT);
	}

	if (fStopped)
	{
		// marke need another attacker id assignment
		TacticalActor				*pSoldier = NULL;

		// Get attacker
		if ( ubAttackerID != NOBODY )
			pSoldier =
				GetJa2SoldierRepository().resolve(
					ubAttackerID.i);

		UINT8 usDirection = DIRECTION_IRRELEVANT;
		if ( pSoldier )
			usDirection = (UINT8)GetDirectionToGridNoFromGridNo( pSoldier->position().gridNo(), sGridNo );

                 // marke added one 'or' to get this working with HE ammo
		if (ItemIsRocketLauncher(usWeaponIndex) || (pObj && AmmoTypes[ (*pObj)[0]->data.gun.ubGunAmmoType].explosionSize > 1 ))
		{
			// Reduce attacker count!
			DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("@@@@@@@ Freeing up attacker - end of LAW fire") );
			// FreeUpAttacker( ubAttackerID );
			// HEADROCK HAM 5: Fragments fired by such weapons should not explode. 
			if ( pBullet->fFragment == false)
			{
				INT16 sX, sY;
				ConvertGridNoToCenterCellXY(sGridNo, &sX, &sY);

				if (ItemIsSingleShotRocketLauncher(usWeaponIndex))
				{
					if ( Item[usWeaponIndex].usBuddyItem != 0 && Item[Item[usWeaponIndex].usBuddyItem].usItemClass & IC_EXPLOSV )
					{
						IgniteExplosion( ubAttackerID, sX, sY, 0, sGridNo, Item[usWeaponIndex].usBuddyItem, bLevel, usDirection );
					}
					else
					{
						IgniteExplosion( ubAttackerID, sX, sY, 0, sGridNo, C1, bLevel, usDirection );
					}
				}
				// changed too to use 2 flag to determine
				else if ( ubAttackerID != NOBODY && !ItemIsSingleShotRocketLauncher(usWeaponIndex) && ItemIsRocketLauncher(usWeaponIndex) )
					//there shouldn't be a way to enter here with an UnderBarrel weapon, so retaining original code :JMich
				{
					DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("StructureHit: RPG7 item: %d, Ammo: %d",pAttacker->inventory()[HANDPOS].usItem , pAttacker->inventory()[HANDPOS][0]->data.gun.usGunAmmoItem ) );
					IgniteExplosion( ubAttackerID, sX, sY, 0, sGridNo, pAttacker->inventory()[pAttacker->attackSelection().hand()][0]->data.gun.usGunAmmoItem, bLevel, usDirection );
					
					//This is just to make multishot launchers work in semi auto. It's not really a permanent solution because it still doesn't allow autofire, but it will do for now.
					OBJECTTYPE * pLaunchable = FindLaunchableAttachment( &(pAttacker->inventory()[pAttacker->attackSelection().hand() ]), pAttacker->inventory()[pAttacker->attackSelection().hand() ].usItem );
					if(pLaunchable)
					{
						pAttacker->inventory()[pAttacker->attackSelection().hand() ][0]->data.gun.usGunAmmoItem = pLaunchable->usItem;
					}
					else
					{
						pAttacker->inventory()[pAttacker->attackSelection().hand() ][0]->data.gun.usGunAmmoItem = NONE;
					}
				}
				else if ( AmmoTypes[(*pObj)[0]->data.gun.ubGunAmmoType].explosionSize > 1)
				{
					// re-routed the Highexplosive value to define exposion type
					IgniteExplosion( ubAttackerID, sX, sY, 0, sGridNo, AmmoTypes[(*pObj)[0]->data.gun.ubGunAmmoType].highExplosive, bLevel, usDirection );
					// pSoldier->inventory()[pSoldier->attackSelection().hand() ][0]->data.gun.usGunAmmoItem = NONE;
				}
			}

			// Moved here to make sure ABC stays >0 until everything done
			RemoveBullet( iBullet );

			return;
		}

		if (ItemIsCannon(usWeaponIndex))
		{
			// Reduce attacker count!
			//DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("@@@@@@@ Freeing up attacker - end of TANK fire") );
			//FreeUpAttacker( ubAttackerID );

			// HEADROCK HAM 5 TODO: Tank shell!!
			INT16 sX, sY;
			ConvertGridNoToCenterCellXY(sGridNo, &sX, &sY);
			IgniteExplosion( ubAttackerID, sX, sY, 0, sGridNo, TANK_SHELL, bLevel, usDirection );
			//FreeUpAttacker( (UINT8) ubAttackerID );

			// Moved here to keep ABC >0 as long as possible
			RemoveBullet( iBullet );

			return;
		}
	}

	// Get Structure pointer and damage it!
	if ( usStructureID != INVALID_STRUCTURE_ID )
	{
		// Flugente: if possible, take the gridno of the bullet. Otherwise we often get the issue that the calculated gridno is not the one where the structure is, leading to the structure being undamaged
		pStructure = FindStructureByID( pBullet ? pBullet->sGridNo : sGridNo, usStructureID );

		DamageStructure( pStructure, (UINT8)iImpact, STRUCTURE_DAMAGE_GUNFIRE, sGridNo, sXPos, sYPos, ubAttackerID, pBullet->usFlags & BULLET_FLAG_ANTIMATERIEL ? pBullet->iImpact - pBullet->iImpactReduction : 0 );
	}

	// HEADROCK HAM 5: Fragments are not fired from guns, so they need a special case.
	if (pBullet->fFragment == false)
	{
		switch(  Weapon[ usWeaponIndex ].ubWeaponClass )
		{
			case HANDGUNCLASS:
			case RIFLECLASS:
			case SHOTGUNCLASS:
			case SMGCLASS:
			case MGCLASS:

				// Guy has missed, play random sound
				if ( ubAttackerID != NOBODY &&
					pAttacker->roster().team() == gbPlayerNum )
				{
					if ( !pAttacker->fireControl().burstCounter() )
					{
						if ( Random( 40 ) == 0 )
						{
							TacticalActorBattleSounds::play(*pAttacker,
								BATTLE_SOUND_CURSE1);
						}
					}
				}
				//fDoMissForGun = TRUE;
				//break;
				fDoMissForGun = TRUE;
				break;

			case MONSTERCLASS:

				DoSpecialEffectAmmoMiss( ubAttackerID, usWeaponIndex, sGridNo, sXPos, sYPos, sZPos, FALSE, TRUE, iBullet );

				RemoveBullet( iBullet );
				// DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("@@@@@@@ Freeing up attacker - monster attack hit structure") );
				// FreeUpAttacker( (UINT8) ubAttackerID );

				//PlayJA2Sample( SPIT_RICOCHET , RATE_11025, uiMissVolume, 1, SoundDir( sGridNo ) );
				break;

			case KNIFECLASS:

				// When it hits the ground, leave on map...
				if ( Item[ usWeaponIndex ].usItemClass == IC_THROWING_KNIFE )
				{
					// silversurfer: We better don't do this randomly. It looks strange when the knife suddenly appears at the other side of a wall 
					// or other structure that it can't pass. We want the knife on that side of the structure where it hit.
					//dnl ch67 080913
/*					INT8 bMaxLeft, bMaxRight, bMaxUp, bMaxDown, bXOffset, bYOffset, ubSearchRange;
					INT32 iGridNo = NOWHERE;
					for(ubSearchRange = 0; ubSearchRange < 4 && iGridNo == NOWHERE; ubSearchRange++)
					{
						bMaxLeft = bMaxRight = ubSearchRange;// determine maximum horizontal limits
						bMaxUp = bMaxDown = ubSearchRange;// determine maximum vertical limits
						for(bYOffset = -bMaxUp; bYOffset <= bMaxDown && iGridNo == NOWHERE; bYOffset++)// evaluate every tile until find first reachable one
							for(bXOffset = -bMaxLeft; bXOffset <= bMaxRight; bXOffset++)
							{
								iGridNo = pBullet->sGridNo + bXOffset + (MAXCOL * bYOffset);// calculate the next potential gridno near this opponent
								if(!TileIsOutOfBounds(iGridNo) && !FindStructure(iGridNo, STRUCTURE_BLOCKSMOVES))
									break;
								iGridNo = NOWHERE;
							}
					}*/

					// by default knife at same tile as structure
					INT32 iGridNo = sGridNo;

					// we hit a wall structure
					if ( pStructure != NULL )
					{
						if (pStructure->ubWallOrientation == INSIDE_TOP_RIGHT || pStructure->ubWallOrientation == OUTSIDE_TOP_RIGHT)
						{
							if ( pBullet->qIncrX > 0)
							{
								// heading east so place knife on west, in same tile
							}
							else
							{
								// place to east of structure
								iGridNo += 1;
							}
						}
						else
						{
							if (pBullet->qIncrY > 0)
							{
								// heading south so place knife to north, in same tile of structure
							}
							else
							{
								iGridNo += WORLD_ROWS;
							}
						}
					}
					// something else that blocks our way
					else if ( FindStructure(iGridNo, STRUCTURE_BLOCKSMOVES) )
					{
						if ( pBullet->qIncrX > 0)
						{
							// heading east
						}
						else
						{
							// heading west, place to east of structure
							iGridNo += 1;
						}
						if (pBullet->qIncrY > 0)
						{
							// heading south
						}
						else
						{
							// heading north, place to south of structure
							iGridNo += WORLD_ROWS;
						}
					}

					if(iGridNo != NOWHERE)
					{
						UINT16 usItem = pBullet->fromItem;
						if(usStructureID == INVALID_STRUCTURE_ID)
						{
							for(int i=0; i<MAXITEMS; ++i)
								if(Item[i].bloodieditem == pBullet->fromItem)
								{
									usItem = Item[i].uiIndex;// clean the blood from knife, actually this should be done during repair
									break;
								}
						}
						CreateItem(usItem, (pBullet->ubItemStatus>1 ? pBullet->ubItemStatus-Random(2) : pBullet->ubItemStatus), &gTempObject);

						if ( pBullet->bEndCubesAboveLevelZ >= 3 )
						{
							// roof
							AddItemToPool( iGridNo, &gTempObject, -1, 1, 0, -1 );
						}
						else
						{
							// ground level
							AddItemToPool( iGridNo, &gTempObject, -1, 0, 0, -1 );
						}

//						AddItemToPool(iGridNo, &gTempObject, -1, 0, 0, -1);
						NotifySoldiersToLookforItems();
					}
/*
					// OK, have we hit ground?
					if ( usStructureID == INVALID_STRUCTURE_ID )
					{
						// Add item
						CreateItem( usWeaponIndex, bWeaponStatus, &gTempObject );

						AddItemToPool( sGridNo, &gTempObject, -1 , 0, 0, -1 );

						// Make team look for items
						NotifySoldiersToLookforItems( );
					}
*/
					if ( !fHitSameStructureAsBefore )
					{
						PlayJA2Sample( MISS_KNIFE, RATE_11025, uiMissVolume, 1, SoundDir( sGridNo ) );
					}

					RemoveBullet( iBullet );
					// DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("@@@@@@@ Freeing up attacker - knife attack hit structure") );
					// FreeUpAttacker( (UINT8) ubAttackerID );
				}
		}
	}
	else
	{
		if (Water(sGridNo, bLevel))
			PlayJA2Sample(S_WATER_IMPACT1, RATE_11025, uiMissVolume, 1, SoundDir(sGridNo));
		else if ( sZPos == 0 )
			PlayJA2Sample( MISS_G2 , RATE_11025, 5, 1, SoundDir( sGridNo ) );
		else
			PlayJA2Sample( MISS_1 + Random(8), RATE_11025, 5, 1, SoundDir( sGridNo ) );

		RemoveBullet( iBullet );
	}

	if ( fDoMissForGun )
	{
		// OK, are we a shotgun, if so , make sounds lower...
		if ( Weapon[ usWeaponIndex ].ubWeaponClass == SHOTGUNCLASS )
		{
			uiMissVolume = LOWVOLUME;
		}

		// Free guy!
		//DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("@@@@@@@ Freeing up attacker - bullet hit structure") );
		//FreeUpAttacker( (UINT8) ubAttackerID );


		// PLAY SOUND AND FLING DEBRIS
		// RANDOMIZE SOUND SYSTEM

		// IF WE HIT THE GROUND

		if ( fHitSameStructureAsBefore )
		{
			if ( fStopped )
			{
				RemoveBullet( iBullet );
				// DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("@@@@@@@ Freeing up attacker - bullet hit same structure twice") );
				// FreeUpAttacker( (UINT8) ubAttackerID );
			}
		}
		else
		{

			if ( !fStopped || !DoSpecialEffectAmmoMiss( ubAttackerID, usWeaponIndex, sGridNo, sXPos, sYPos, sZPos, FALSE, TRUE, iBullet ) )
			{
				if (Water(sGridNo, bLevel))
					PlayJA2Sample(S_WATER_IMPACT1, RATE_11025, uiMissVolume, 1, SoundDir(sGridNo));
				else if ( sZPos == 0 )
					PlayJA2Sample( MISS_G2 , RATE_11025, uiMissVolume, 1, SoundDir( sGridNo ) );
				else
					PlayJA2Sample( MISS_1 + Random(8), RATE_11025, uiMissVolume, 1, SoundDir( sGridNo ) );

				// Default hit is the ground
				usMissTileIndex = FIRSTMISS1;
				usMissTileType	= FIRSTMISS;

				// Check if we are in water...
				// sevenfm: check level
				if (Water(sGridNo, bLevel))
				//if ( TERRAIN_IS_WATER( gpWorldLevelData[ sGridNo ].ubTerrainID) )
				{
					usMissTileIndex = SECONDMISS1;
					usMissTileType	= SECONDMISS;

					// Add ripple
					memset( &AniParams, 0, sizeof( ANITILE_PARAMS ) );
					AniParams.sGridNo					= sGridNo;
					AniParams.ubLevelID					= ANI_STRUCT_LEVEL;
					AniParams.usTileType				 = THIRDMISS;
					AniParams.usTileIndex				= THIRDMISS1;
					AniParams.sDelay					= 50;
					AniParams.sStartFrame				= 0;
					AniParams.uiFlags					= ANITILE_FORWARD;

					pNode = CreateAnimationTile( &AniParams );

					// Adjust for absolute positioning
					pNode->pLevelNode->uiFlags |= LEVELNODE_USEABSOLUTEPOS;
					pNode->pLevelNode->sRelativeX	= sXPos;
					pNode->pLevelNode->sRelativeY	= sYPos;
					pNode->pLevelNode->sRelativeZ = sZPos;
				}

				memset( &AniParams, 0, sizeof( ANITILE_PARAMS ) );
				AniParams.sGridNo						= sGridNo;
				AniParams.ubLevelID						= ANI_STRUCT_LEVEL;
				AniParams.usTileType				    = usMissTileType;
				AniParams.usTileIndex					= usMissTileIndex;
				AniParams.sDelay						= 80;
				AniParams.sStartFrame					= 0;
				if (fStopped)
				{
					AniParams.uiFlags							= ANITILE_FORWARD | ANITILE_RELEASE_ATTACKER_WHEN_DONE;
				}
				else
				{
					AniParams.uiFlags							= ANITILE_FORWARD;
				}
				// Save bullet ID!
				AniParams.uiUserData3					= iBullet;

				pNode = CreateAnimationTile( &AniParams );

				// Set attacker ID
				pNode->usMissAnimationPlayed = usMissTileType;
				pNode->ubAttackerMissed = ubAttackerID;
				// Adjust for absolute positioning
				pNode->pLevelNode->uiFlags |= LEVELNODE_USEABSOLUTEPOS;
				pNode->pLevelNode->sRelativeX	= sXPos;
				pNode->pLevelNode->sRelativeY	= sYPos;
				pNode->pLevelNode->sRelativeZ = sZPos;

				// ATE: Show misses...( if our team )
				if ( gGameSettings.fOptions[ TOPTION_SHOW_MISSES ] )
				{
					if ( ubAttackerID != NOBODY &&
						pAttacker->roster().team() == gbPlayerNum )
					{
						LocateGridNo( sGridNo );
					}
				}
			}

			pBullet->usLastStructureHit = usStructureID;
			// anv: enemy taunt on miss
			if( pBullet->pFirer != NULL && pBullet->pFirer->targeting().hasEngagedOpponent() )
			{
				SoldierID OpponentID = pBullet->pFirer->targeting().engagedOpponent();
				TacticalActor* opponent =
					GetJa2SoldierRepository().resolve(
						OpponentID.i);
				INT8 Team = opponent->roster().team();
				SoldierID ShooterID = pBullet->pFirer->identity().id();

				if( Item[ pBullet->pFirer->attackSelection().weapon() ].usItemClass & IC_GUN )
				{
					if (gTauntsSettings.fTauntVoice)
					{
						// say taunt only to inform others
						if (gbPublicOpplist[Team][ShooterID] != SEEN_CURRENTLY &&
							gbPublicOpplist[Team][ShooterID] != SEEN_THIS_TURN &&
							GetTacticalTeamMenInSector( Team ) > 1)
						{
							PossiblyStartEnemyTaunt(
								opponent,
								TAUNT_GOT_MISSED_GUNFIRE,
								ShooterID);
						}
					}
					else if (opponent->awareness().opponentKnowledge()[ShooterID] ==
						SEEN_CURRENTLY)
					{
						PossiblyStartEnemyTaunt(
							opponent,
							TAUNT_GOT_MISSED_GUNFIRE,
							ShooterID);
					}

					PossiblyStartEnemyTaunt( pBullet->pFirer, TAUNT_MISS_GUNFIRE, OpponentID);
				}
				else if( Item[ pBullet->pFirer->attackSelection().weapon() ].usItemClass & IC_THROWING_KNIFE )
				{
					if( opponent->awareness().opponentKnowledge()[ShooterID] ==
						SEEN_CURRENTLY )
						PossiblyStartEnemyTaunt(
							opponent,
							TAUNT_GOT_MISSED_THROWING_KNIFE,
							ShooterID);

					PossiblyStartEnemyTaunt( pBullet->pFirer, TAUNT_MISS_THROWING_KNIFE, OpponentID);
				}
			}
		}
	}
}

void WindowHit( INT32 sGridNo, UINT16 usStructureID, BOOLEAN fBlowWindowSouth, BOOLEAN fLargeForce )
{
	STRUCTURE *			pWallAndWindow;
	DB_STRUCTURE *	pWallAndWindowInDB;
	INT32						sShatterGridNo;
	UINT16					usTileIndex;
	ANITILE *			pNode;
	ANITILE_PARAMS	AniParams;


	// ATE: Make large force always for now ( feel thing )
	fLargeForce = TRUE;

	// we have to do two things here: swap the window structure
	// (right now just using the partner stuff in a chain from
	// intact to cracked to shattered) and display the
	// animation if we've reached shattered

	// find the wall structure, and go one length along the chain
	pWallAndWindow = FindStructureByID( sGridNo, usStructureID );
	if (pWallAndWindow == NULL)
	{
		return;
	}

	pWallAndWindow = SwapStructureForPartner( sGridNo, pWallAndWindow);
	if (pWallAndWindow == NULL)
	{
		return;
	}

	// record window smash
	AddWindowHitToMapTempFile( sGridNo );

	pWallAndWindowInDB = pWallAndWindow->pDBStructureRef->pDBStructure;

	if ( fLargeForce )
	{
		// Force to destruction animation!
		if (pWallAndWindowInDB->bPartnerDelta != NO_PARTNER_STRUCTURE  )
		{
			pWallAndWindow = SwapStructureForPartner( sGridNo, pWallAndWindow);
			if ( pWallAndWindow )
			{
				// record 2nd window smash
				AddWindowHitToMapTempFile( sGridNo );

				pWallAndWindowInDB = pWallAndWindow->pDBStructureRef->pDBStructure;
			}
		}
	}

	SetRenderFlags( RENDER_FLAG_FULL );

	if (pWallAndWindowInDB->ubArmour == MATERIAL_THICKER_METAL_WITH_SCREEN_WINDOWS)
	{
		// don't play any sort of animation or sound
		return;
	}

	if (pWallAndWindowInDB->bPartnerDelta != NO_PARTNER_STRUCTURE  )
	{ // just cracked; don't display the animation
		MakeNoise( NOBODY, sGridNo, 0, gpWorldLevelData[sGridNo].ubTerrainID, WINDOW_CRACK_VOLUME, NOISE_BULLET_IMPACT );
		return;
	}
	MakeNoise( NOBODY, sGridNo, 0, gpWorldLevelData[sGridNo].ubTerrainID, WINDOW_SMASH_VOLUME, NOISE_BULLET_IMPACT );
	if (pWallAndWindowInDB->ubWallOrientation == INSIDE_TOP_RIGHT || pWallAndWindowInDB->ubWallOrientation == OUTSIDE_TOP_RIGHT)
	{
	/*
		sShatterGridNo = sGridNo + 1;
		// check for wrapping around edge of map
		if (sShatterGridNo % WORLD_COLS == 0)
		{
			// in which case we don't play the animation!
			return;
		}*/
		if (fBlowWindowSouth)
		{
			usTileIndex = WINDOWSHATTER1;
			sShatterGridNo = sGridNo + 1;
		}
		else
		{
			usTileIndex = WINDOWSHATTER11;
			sShatterGridNo = sGridNo;
		}

	}
	else
	{
	/*
		sShatterGridNo = sGridNo + WORLD_COLS;
		// check for wrapping around edge of map
		if (sShatterGridNo % WORLD_ROWS == 0)
		{
			// in which case we don't play the animation!
			return;
		}*/
		if (fBlowWindowSouth)
		{
			usTileIndex = WINDOWSHATTER6;
			sShatterGridNo = sGridNo + WORLD_COLS;
		}
		else
		{
			usTileIndex = WINDOWSHATTER16;
			sShatterGridNo = sGridNo;
		}
	}

	memset( &AniParams, 0, sizeof( ANITILE_PARAMS ) );
	AniParams.sGridNo							= sShatterGridNo;
	AniParams.ubLevelID						= ANI_STRUCT_LEVEL;
	AniParams.usTileType				  = WINDOWSHATTER;
	AniParams.usTileIndex					= usTileIndex;
	AniParams.sDelay							= 50;
	AniParams.sStartFrame					= 0;
	AniParams.uiFlags							= ANITILE_FORWARD;

	pNode = CreateAnimationTile( &AniParams );
	//ddd window{
CompileWorldMovementCosts();
//ddd window}
	PlayJA2Sample( GLASS_SHATTER1 + Random(2), RATE_11025, MIDVOLUME, 1, SoundDir( sGridNo ) );

}


BOOLEAN InRange( TacticalActor *pSoldier, INT32 sGridNo )
{
	 INT32								sRange;	
	 OBJECTTYPE							*pObj;
	 DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("InRange"));

	 if ( !pSoldier )
		 return FALSE;

	 // Flugente: check for underbarrel weapons and use that object if necessary
	 pObj = TacticalActorEquipment::usedWeapon(*pSoldier, &pSoldier->inventory()[HANDPOS] );

	 if ( Item[pObj->usItem].usItemClass & (IC_GUN | IC_THROWING_KNIFE | IC_LAUNCHER) )
	 {
		 // Determine range
		 sRange = GetRangeInCellCoordsFromGridNoDiff( pSoldier->position().gridNo(), sGridNo );

		 if ( Item[pObj->usItem].usItemClass & (IC_THROWING_KNIFE) )
		 {
			 // NB CalcMaxTossRange returns range in tiles, not in world units
			 if ( sRange <= CalcMaxTossRange( pSoldier, pObj->usItem, TRUE ) * CELL_X_SIZE )
			 {
				 return( TRUE );
			 }
		 }
		 else
		 {
			 // For given weapon, check range
			 if ( sRange <= GunRange( pObj, pSoldier ) ) // SANDRO - added argument
			 {
				return( TRUE );
			 }
		 }
	 }

	 return( FALSE );
}

UINT32 CalcNewChanceToHitGun(TacticalActor *pSoldier, INT32 sGridNo, INT16 ubAimTime, UINT8 ubAimPos )
{

	//////////////////////////////////////////////////////////////////////////////////
	// HEADROCK HAM 4: 
	//
	// The CTH/Firing system has been completely revamped. CTH is now the result of
	// two completely separate calculations. One takes into account skill and conditions,
	// the other relies on gun accuracy.
	// See also UseGun() for further notes.
	//
	//////////////////////////////////////////////////////////////////////////////////

	// Basic defines
	TacticalActor * pTarget;
	INT32 iRange, iSightRange; //, minRange;
	INT16 sX, sY, sX2, sY2;
	UINT16	usInHand;
	OBJECTTYPE * pInHand;
	INT16	sDistVis, sDistVisNoScope;
	SoldierID ubTargetID;
	bool	fCantSeeTarget = false;
	FLOAT	scopeRangeMod = 0.0f;
	
	// make sure the guy's actually got a weapon in his hand!
	pInHand = &(pSoldier->inventory()[pSoldier->attackSelection().hand()]);

	// Flugente: check for underbarrel weapons and use that object if necessary
	OBJECTTYPE* pObjAttHand = TacticalActorEquipment::usedWeapon(*pSoldier, &(pSoldier->inventory()[pSoldier->attackSelection().hand()]) );
	UINT16 usItemAttHand    = TacticalActorEquipment::usedWeaponNumber(*pSoldier, &(pSoldier->inventory()[pSoldier->attackSelection().hand()]) );

	usInHand = pSoldier->attackSelection().weapon();
	gCTHDisplay.fMaxAimReached = FALSE;

	// calculate actual range (in units, 10 units = 1 tile)
	iRange = GetRangeInCellCoordsFromGridNoDiff( pSoldier->position().gridNo(), sGridNo );

	ConvertGridNoToCenterCellXY(pSoldier->position().gridNo(), &sX, &sY);
	ConvertGridNoToCenterCellXY(sGridNo, &sX2, &sY2);
	FLOAT dDeltaX = (FLOAT)( sX - sX2 );
	FLOAT dDeltaY = (FLOAT)( sY - sY2 );
	FLOAT d2DDistance = sqrt((dDeltaX*dDeltaX)+(dDeltaY*dDeltaY));

	// Find a target in the tile
	ubTargetID = WhoIsThere2( sGridNo, pSoldier->targeting().level() ); // Target ubID
	TacticalActor* targetSoldier =
		GetJa2SoldierRepository().resolve(ubTargetID.i);
	pTarget = SimpleFindSoldier( sGridNo, pSoldier->targeting().level() ); // Target Pointer

	UINT8 stance = gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight;

	// Flugente: new feature: if the next tile in our sight direction has a height so that we could rest our weapon on it, we do that, thereby gaining the prone boni instead. This includes bipods
	if ( gGameExternalOptions.fWeaponResting && TacticalActorWeaponHandling::isWeaponMounted(*pSoldier) )
		stance = ANIM_PRONE;

	/////////////////////////////////////////////////////////////////////////////////////////////////////
	// 
	// CALCULATE LINE OF SIGHT
	//
	/////////////////////////////////////////////////////////////////////////////////////////////////////

	//CHRISL: We have a new way to do this using a global variable
	if ( !TacticalActorWeaponHandling::isValidAlternativeFireMode(*pSoldier,  ubAimTime, sGridNo ) ) // ignore scopes when firing from hip or on fast shot with pistol
		gbForceWeaponReady = true;

	sDistVis = TacticalActorVisibility::maximumDistance(*pSoldier, sGridNo, pSoldier->targeting().level(), CALC_FROM_ALL_DIRS ) * CELL_X_SIZE;

	iSightRange = 0;

	if (ubTargetID != NOBODY && (pSoldier->awareness().opponentKnowledge()[ubTargetID] == SEEN_CURRENTLY || gbPublicOpplist[pSoldier->roster().team()][ubTargetID] == SEEN_CURRENTLY))
	{
		iSightRange = SoldierToSoldierLineOfSightTest(
			pSoldier, targetSoldier, TRUE, NO_DISTANCE_LIMIT,
			pSoldier->attackSelection().shotLocation(), false );
	}
	if (iSightRange == 0) 
	{	
		// didn't do a bodypart-based test or can't see specific body part aimed at
		iSightRange = SoldierTo3DLocationLineOfSightTest( pSoldier, sGridNo, pSoldier->targeting().level(), pSoldier->targeting().cubeLevel(), TRUE, NO_DISTANCE_LIMIT, false );
	}
	if (iSightRange == 0) 
	{	
		// Can't see the target but we still need to know what the sight range would be if we could so we can deal with cover penalties
		if (ubTargetID != NOBODY)
			iSightRange = SoldierToSoldierLineOfSightTest(
				pSoldier, targetSoldier, TRUE, NO_DISTANCE_LIMIT,
				pSoldier->attackSelection().shotLocation(), false, true );
		fCantSeeTarget = true;
	}

	gbForceWeaponReady = false;

	//CHRIS: This next value needs to be determined with no vision modifiers from our weapon
	gbForceWeaponNotReady = true;
	sDistVisNoScope = TacticalActorVisibility::maximumDistance(*pSoldier, sGridNo, pSoldier->targeting().level(), CALC_FROM_ALL_DIRS ) * CELL_X_SIZE;
	gbForceWeaponNotReady = false;

	// Flugente: blind soldiers have sDistVisNoScope = 0...
	if ( sDistVisNoScope )
		scopeRangeMod = (float)sDistVis / (float)sDistVisNoScope;	// percentage DistVis has been enhanced due to an attached scope

	if ( scopeRangeMod )
		iSightRange = (INT32)(iSightRange / scopeRangeMod);

	if(iSightRange > 0){
		//CHRISL: The LOS system, which determines whether to display an enemy unit, does not factor in the AimBonus tag during it's calculations.  So having
		//	the CTH system use that tag to adjust iSightRange for AimBonus applied from armor might not be the best option.  Especially as it can sometimes
		//	result in 0% CTH when everything looks like you could actually hit the target.  Let's try applying this penalty to CTH at the same point we would
		//	apply the "invisible target" penalty.
		//iSightRange -= GetGearAimBonus ( pSoldier, iSightRange, ubAimTime ) * iSightRange / 100;
		if ( gGameOptions.fNewTraitSystem ) {
			if ( HAS_SKILL_TRAIT( pSoldier, SNIPER_NT ) ) {
				iSightRange -= ((gSkillTraitValues.ubSNEffRangeToTargetReduction * NUM_SKILL_TRAITS( pSoldier, SNIPER_NT )) * iSightRange) /100;
			}
		}
		else if ( HAS_SKILL_TRAIT( pSoldier, PROF_SNIPER_OT ) ) {
			iSightRange -= ((gbSkillTraitBonus[ PROF_SNIPER_OT ] * NUM_SKILL_TRAITS( pSoldier, PROF_SNIPER_OT )) * iSightRange) /100;
		}
		if (iSightRange < 1) {
			iSightRange = 1;
		}
	}
	// CHRISL: There are conditions where iSightRange can still return 0.  If that happens, the result is that "impossible" shots are actually easier then
	//	simply "really hard" shots.  As a result, if we can't see the target and we have a 0 sight range, we need to create an iSightRange based on iRange
	if(iSightRange == 0)
		iSightRange = __max((INT16)(sDistVis*1.5), iRange*2);
	if(iSightRange > sDistVis)
		fCantSeeTarget = true;

	FLOAT fBaseChance = 0, fBaseModifier = 0, fAimChance = 0, fAimModifier = 0, fFinalChance = 0;

	//////////////////////////////////////////////////////////////////////////////////
	// First step: Calculate a base CTH value
	//
	// This "Base" CTH is a percentage value describing how well our gun's muzzle is aimed
	// when not spending any extra effort on aiming. In other words, it's the most basic state,
	// where the shooter only brings up the gun into the general direction of the target, and
	// pulls the trigger.
	//
	// This is calculated first by factoring in skills, and later by adding up various conditional
	// factors into a percentage which is then applied to those skills.
	//
	// First calculate the basic value for BASE CTH by factoring in all the character's skills.
	// The most important skill here is EXPERIENCE.
	fBaseChance = CalcNewChanceToHitBaseAttributeBonus(pSoldier);

	// this shooter will never hit anything
	if ( fBaseChance <= gGameExternalOptions.ubMinimumCTH )
		return gGameExternalOptions.ubMinimumCTH;

	// Add a flat Base bonus from the item and its attachments.
	INT32 imoda = GetObjectModifier( pSoldier, pInHand, stance, ITEMMODIFIER_FLATBASE );
	INT32 imodb = GetObjectModifier( pSoldier, pInHand, gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight, ITEMMODIFIER_FLATBASE );
	fBaseChance += (FLOAT)((gGameExternalOptions.ubProneModifierPercentage * imoda + (100 - gGameExternalOptions.ubProneModifierPercentage) * imodb)/100); 

	// get bonus from effects lasting on the shooter (morale, injury, shock etc.)
	fBaseModifier += CalcNewChanceToHitBaseEffectBonus(pSoldier);

	// Handling value modified by ini
	UINT8 ubModifiedHandling = Weapon[ usInHand ].ubHandling;
	if ( Item[ usInHand ].usItemClass == IC_GUN )
		ubModifiedHandling *= gItemSettings.fHandlingModifierGun[ Weapon[ usInHand ].ubWeaponType ];
	else if ( Item[ usInHand ].usItemClass == IC_LAUNCHER )
		ubModifiedHandling *= gItemSettings.fHandlingModifierLauncher;

	// Calculate how easy it is to handle the weapon
	FLOAT fGunDifficulty = (FLOAT)(( ubModifiedHandling * (100 - GetPercentReadyTimeAPReduction(pInHand) )) / 100);
	fGunDifficulty *= (FLOAT)(100 / APBPConstants[AP_MAXIMUM]); // Adjust for 100AP/25AP
	FLOAT fGunBaseDifficulty = fGunDifficulty;
	FLOAT fGunAimDifficulty = fGunDifficulty;
	
	// get bonus from weapon handling
	fBaseModifier += CalcNewChanceToHitBaseWeaponBonus(pSoldier, sGridNo, ubAimTime, fGunBaseDifficulty, stance);

	// get special bonus (enemy/militia bonus, special characters, game difficulty bonus etc.)
	fBaseModifier += CalcNewChanceToHitBaseSpecialBonus(pSoldier);

	// get target specific bonus
	fBaseModifier += CalcNewChanceToHitBaseTargetBonus(pSoldier, pTarget, sGridNo, iRange, ubAimPos, fCantSeeTarget);

	//CHRISL: Applying the Gear AimBonus (penalty) here, and directly to fBaseModifier as a flat penalty, instead of altering iSightRange above.  For now
	//	I'm just applying this to the BaseModifier which means that aiming can overcome the Gear AimBonus (penalty).
	fBaseModifier += GetGearAimBonus ( pSoldier, iSightRange, ubAimTime );

	////////////////////////////////////
	// Finish BASE CTH calculation:
	fBaseChance = (fBaseChance * (100+fBaseModifier) / 100);
	fBaseChance = __max( fBaseChance, 0 );
	fBaseChance = __min( fBaseChance, 100 );

	fFinalChance = fBaseChance;
	//////////////////////////////////////////////////////////////////////////////////
	// Second step: Calculate bonuses from aiming
	//
	// In this step, we figure out how much CTH we get from aiming. Naturally, we
	// need extra aiming (bAimTime) to be applied.
	//
	// CTH is capped by a value determined by the shooter's skills. The better
	// your skills, the higher CTH can go. A steady hand (DEX) and training
	// (MRK) are paramount here.
	// After that, the cap is raised or lowered by other factors, like fatigue
	// or the size of the gun.
	//
	// Finally, we determine how much each Aim Click will give us. Returns are
	// diminishing, so the more clicks we put in, the less CTH for each additional
	// click. However, the last few points can be absolutely crucial for long-range
	// shooting.
	//
	// Scope magnification can be important here, but only if the target is closer
	// than the scope's minimum aiming range. If it is closer, the shooter begins
	// to suffer aiming penalties which can render aiming almost useless.

	if (ubAimTime > 0)
	{
		// Are we using a scope? If so, what's the range factor?
		FLOAT fScopeMagFactor, fRangeModifier;
		//CHRISL: This does make sense but it effectively makes high powered scopes worthless if a target is actually visible.  As an example, a Battle Scope
		//	is going to have a iScopeMagFactor of 7.  With a "NORMAL_SHOOTING_DISTANCE" also of 7, we're going to end up with uiBestScopeRange of 49.  That's
		//	effectilvey saying that any target within 490m is "too close" for the scope to be effective.  That by itself isn't realistic.  But in JA2 it's also
		//	a big drawback.  Consider that normally (excluding terrain, lighting and environment) you can see 26 tiles.  The Battle Scope increases that by 50%
		//	in bright light, meaning you can see up to 39 tiles away.  A target standing 49 tiles is considered "invisible" to you because the target is beyond
		//	your 39 tile vision range.  Sniper scopes (10 iScopeMagFactor) are even worse (uiBestScopeRange = 70 but visible range limited to 49 tiles).  So the
		//	only way to get the full benefit of a higher powered scope is to have a spotter AND to suffer the various "TARGET_INVISIBLE" penalties.  This makes
		//	no sense.  Admittedly, higher powered scopes should be less efficienct at "close range" but is 490m (700m for sniper scope) really "close range"?
		//	Also, we can't simply change NORMAL_SHOOTING_DISTANCE because this value also effects shooting without a scope.  We don't want ot make it harder for
		//	"scopeless" shooting.  So to try and counter some of this, while still showing that scopes are less effecient at "close range", I'm going to cut the
		//	uiBestScopeRange value in half.  This should allow a Battle Scope to reach full effeciency at 24 tiles and a Sniper scope will be fully effecient at
		//	35 tiles.  ACOG becomes fully effecient at 14 tiles and 2x is fully effeciency at 7 tiles (compared to 28 and 14 respectively).  This does mean that a
		//	2x scope reaches full effeciency at the same point as "scopeless" shooting, but I don't think this will be a serious problem.

		if ( !TacticalActorWeaponHandling::isValidAlternativeFireMode(*pSoldier,  ubAimTime, sGridNo ) ) // ignore scopes when firing from hip/fast shot from pistol
		{
			fScopeMagFactor = GetBestScopeMagnificationFactor( pSoldier, &(pSoldier->inventory()[pSoldier->attackSelection().hand()]), d2DDistance );
			fRangeModifier = GetScopeRangeMultiplier(pSoldier, &(pSoldier->inventory()[pSoldier->attackSelection().hand()]), (FLOAT)iRange);
		}
		else
		{
			fScopeMagFactor = 1.0f;
			// we are shooting from hip so SCOPE_RANGE_MULTIPLIER cannot be applied
			fRangeModifier = 1.0f;
		}

		UINT32 uiBestScopeRange = (UINT32)(fScopeMagFactor * gGameCTHConstants.NORMAL_SHOOTING_DISTANCE * fRangeModifier);

		// get attribute based aiming value. 
		// This is also the CTH cap, the absolute maximum CTH a shooter can get.
		fAimChance = CalcNewChanceToHitAimAttributeBonus(pSoldier);		

		// get direct AimChance bonus for traits (throwing, sniper etc.)
		FLOAT fDifference = 99 - fAimChance;
		fAimChance += CalcNewChanceToHitAimTraitBonus(pSoldier, fAimChance, fDifference, sGridNo, ubAimTime, fScopeMagFactor, uiBestScopeRange);

		// Add percent-based modifier from the gun and its attachments
		FLOAT moda = (FLOAT)(fAimChance * GetObjectModifier( pSoldier, pInHand, stance, ITEMMODIFIER_PERCENTCAP ) / 100);
		FLOAT modb = (FLOAT)(fAimChance * GetObjectModifier( pSoldier, pInHand, gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight, ITEMMODIFIER_PERCENTCAP ) / 100);
		fAimChance += (FLOAT)((gGameExternalOptions.ubProneModifierPercentage * moda + (100 - gGameExternalOptions.ubProneModifierPercentage) * modb)/100);

		// get aimbonus from effects lasting on the shooter
		fAimModifier += CalcNewChanceToHitAimEffectBonus(pSoldier);

		// get aimbonus from weapon handling
		fAimModifier += CalcNewChanceToHitAimWeaponBonus(pSoldier, sGridNo, ubAimTime, fGunAimDifficulty, stance);

		// get special aimbonus (game difficulty etc.)
		fAimModifier += CalcNewChanceToHitAimSpecialBonus(pSoldier);

		// apply bonus from traits
		// Flugente: moved trait modifiers into a member function
		UINT8 targetprofile = NO_PROFILE;
		if ( pTarget && pTarget->identity().profile() != NO_PROFILE )
			targetprofile = pTarget->identity().profile();

		fAimModifier +=
			TacticalActorModifiers::traitChanceToHitModifier(
				*pSoldier,
				usInHand,
				ubAimTime,
				targetprofile);

		// Flugente: backgrounds
		if ( pTarget && pTarget->roster().team() == CREATURE_TEAM )
			fAimModifier += TacticalActorModifiers::backgroundValue(*pSoldier, BG_PERC_CTH_CREATURE);

		// Flugente: if we are a sniper and a spotter from our team spots the targetted location, we receive a powerful cth bonus
		if ( gGameOptions.fNewTraitSystem && Weapon[usInHand].ubWeaponType == GUN_SN_RIFLE || Weapon[usInHand].ubWeaponType == GUN_RIFLE )
		{
			fAimModifier += TacticalActorSpotting::chanceToHitBonus(
				pSoldier,
				sGridNo,
				pSoldier->roster().team());
		}

		// get aimbonus from target
		fAimModifier += CalcNewChanceToHitAimTargetBonus(pSoldier, pTarget, sGridNo, iRange, ubAimPos, fCantSeeTarget);

		// apply a penalty if target cannot clearly be seen
		// if target is clearly visible iSightRange == iRange otherwise it is higher
		if (iRange > 0 && iSightRange > iRange && !fCantSeeTarget)
		{
			FLOAT fTempPenalty = (FLOAT)((FLOAT)iSightRange / (FLOAT)iRange);
			fTempPenalty = (FLOAT)(100 / fTempPenalty);
			fAimModifier += ((100-fTempPenalty) * gGameCTHConstants.AIM_VISIBILITY)/100;
			fAimModifier = __max( gGameCTHConstants.AIM_TARGET_INVISIBLE, fAimModifier );
		}

		// factor in scopes under their range
		if ( !TacticalActorWeaponHandling::isValidAlternativeFireMode(*pSoldier,  ubAimTime, sGridNo ) )
		{
			// opt: the attacking-hand object isn't mutated here, so the highest-scope
			// magnification is identical for the test and the penalty -- scan it once.
			const FLOAT fHighestScope = GetHighestScopeMagnificationFactor( &(pSoldier->inventory()[pSoldier->attackSelection().hand()]) );
			if (fScopeMagFactor > 1.0 && iRange < (INT32)(uiBestScopeRange * gGameCTHConstants.AIM_TOO_CLOSE_THRESHOLD))
			{
				// Calculate how much penalty this scope should give at this range
				FLOAT dScopePenaltyRatio = ((FLOAT)uiBestScopeRange * gGameCTHConstants.AIM_TOO_CLOSE_THRESHOLD / (FLOAT)iRange);
				FLOAT iScopePenalty = (FLOAT)(dScopePenaltyRatio * gGameCTHConstants.AIM_TOO_CLOSE_SCOPE * (fScopeMagFactor /2));
				fAimModifier += iScopePenalty;
			}
			else if (fScopeMagFactor == 1.0f && fHighestScope > 1.0f )
			{
				// Not using a scope, but it's still there. Give half the penalty based on the size of the scope.
				FLOAT iScopePenalty = (FLOAT)(((fHighestScope/2) * gGameCTHConstants.AIM_TOO_CLOSE_SCOPE)/2);
				fAimModifier += iScopePenalty;
			}
		}

		// Make sure cap is within limits
		fAimChance = __max(fAimChance, __max(0,(UINT32)fBaseChance));
		fAimChance = __min(fAimChance, gGameExternalOptions.ubMaximumCTH);

		// Now figure out the distance between the Base CTH and the CTH Cap. This is the distance we'll potentially
		// cover when applying the maximum number of aiming clicks for this gun.
		FLOAT fMaxAimBonus = (FLOAT)(fAimChance - fBaseChance);

		fMaxAimBonus = (FLOAT)((fMaxAimBonus * (100+fAimModifier)) / 100);
		fMaxAimBonus = __max(0, fMaxAimBonus); // can't get less than 0 points for aiming...
		
		// Now let's find out how many CTH points we get per aiming level.
		UINT8 ubAllowedAimingLevels = AllowedAimingLevels( pSoldier, sGridNo );
		if(ubAimTime == ubAllowedAimingLevels)
			gCTHDisplay.fMaxAimReached = TRUE;
		FLOAT dAimFractionsDivisor = 0.0;
		for (UINT8 cnt = 0; cnt < ubAllowedAimingLevels; cnt++)
		{
			dAimFractionsDivisor += (cnt+1);
		}			

		FLOAT fAimPoints = 0;
		FLOAT fAimPointFraction = (FLOAT)((FLOAT)fMaxAimBonus / dAimFractionsDivisor);
		// opt: the flat aim modifier is invariant across the aim-level loop -- none of its
		// args depend on x. Compute it once; the per-iteration add stays in the same order
		// (identical value each iteration -> bit-identical float accumulation).
		INT32 flatModa = GetObjectModifier( pSoldier, pInHand, stance, ITEMMODIFIER_FLATAIM );
		INT32 flatModb = GetObjectModifier( pSoldier, pInHand, gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight, ITEMMODIFIER_FLATAIM );
		FLOAT flatTerm = (FLOAT)((gGameExternalOptions.ubProneModifierPercentage * flatModa + (100 - gGameExternalOptions.ubProneModifierPercentage) * flatModb)/100);
		for (UINT8 x = 0; x < ubAimTime; x++)
		{
			fAimPoints += fAimPointFraction * (ubAllowedAimingLevels-x);
			// Add Flat Modifier from the weapon and its attachments
			fAimPoints += flatTerm;
		}

		// Finally, add the appropriate number of CTH points to our chance-to-hit, and limit it into good values.
		fFinalChance = __max(fBaseChance + (INT32)fAimPoints, fBaseChance);
		fFinalChance = __min(fFinalChance, (INT32)fAimChance);
	}
		
	// Impose global limits.	
	// Flugente: backgrounds
	fFinalChance = __min(fFinalChance, min(100, gGameExternalOptions.ubMaximumCTH + (UINT8)(TacticalActorModifiers::backgroundValue(*pSoldier, BG_PERC_CTH_MAX))) );
	fFinalChance = __max(fFinalChance, gGameExternalOptions.ubMinimumCTH);
	

	return ((INT32)fFinalChance);
}


UINT32 CalcChanceToHitGun(TacticalActor *pSoldier, INT32 sGridNo, INT16 ubAimTime, UINT8 ubAimPos )
{
	if(UsingNewCTHSystem() == true)
		return CalcNewChanceToHitGun(pSoldier, sGridNo, ubAimTime, ubAimPos);

	//CHRISL: I've tried to sort and reorganize this function to make it a little easier to follow.  I've removed most of the unused code fragments and removed
	//	alot of the notes.  I've also tried to sort the various portions of the function so that similar actions orrucr at the same place in the code.  The
	//	following is the newly written function
	TacticalActor * pTarget;
	OBJECTTYPE * pInHand;
	INT32	iChance;	//CTH
	INT32	iRange;		//Actual range to target
	INT32	iSightRange = 0;	//LOS range
	INT32	iCoverRange;	//Amount sight range is modified due to cover
	INT32	iMaxRange;	//Weapon maximum range
	INT32	iMinRange;	//Minimum effective range
	INT32	iGunCondition;	//Weapons effective condition
	INT32	iMarksmanship;	//Mercs effective marksmanship
	INT32	iAccRangeMod;	//Range modifier granted from weapon accuracy
	INT32	iBonus, iPenalty;
	INT16	sDistVis, sDistVisNoScope, iMaxNormRange, iScopeVisionRangeBonus, sCoweringPenalty = 0, sTotalAutofirePenalty = 0;
	INT16	bonusProgression[8] = {500,500,600,600,750,750,750,1000};	//Aiming progression
	UINT16	usInHand, usShockPenalty, MIN_RANGE_FOR_FULL_COWER, MAX_TARGET_COWERING_PENALTY;
	UINT16	iBulletsLeft, iTracersFired = 0, iBulletsPerTracer, iBulletsSinceLastTracer=0, iRoundsFiredPreviously;
	INT8		bBandaged, maxClickBonus = 10, AIM_PENALTY_PER_TARGET_SHOCK;
	SoldierID	ubTargetID;
	UINT8 bLightLevel, ubCoweringDivisor, ubAutoPenaltySinceLastTracer = 0;
	FLOAT	maxBonus, aimTimeBonus, scopeRangeMod = 0.0f, iAimBonus;
	bool	fCantSeeTarget = false, fCoverObscured = false;

	DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("CalcChanceToHitGun"));
	if ( pSoldier->statistics().marksmanship() == 0 ) {
		return( gGameExternalOptions.ubMinimumCTH );
	}

	/////////////////////////////////////////////////////////////////////////////////////
	// Assign basic variables
	// Flugente: check for underbarrel weapons and use that object if necessary
	pInHand = TacticalActorEquipment::usedWeapon(*pSoldier, &(pSoldier->inventory()[pSoldier->attackSelection().hand()]) );
	UINT16 usItemUsed =  TacticalActorEquipment::usedWeaponNumber(*pSoldier, &(pSoldier->inventory()[pSoldier->attackSelection().hand()]) );

	pTarget = SimpleFindSoldier( sGridNo, pSoldier->targeting().level() );
	iGunCondition = WEAPON_STATUS_MOD( (*pInHand)[0]->data.gun.bGunStatus );
	usInHand = pSoldier->attackSelection().weapon();
	ubTargetID = WhoIsThere2( sGridNo, pSoldier->targeting().level() );
	TacticalActor* targetSoldier =
		GetJa2SoldierRepository().resolve(ubTargetID.i);
	bLightLevel = LightTrueLevel(sGridNo, pSoldier->targeting().level());
	usShockPenalty = pSoldier->suppression().shock() * AIM_PENALTY_PER_SHOCK;
	iBulletsPerTracer = gGameExternalOptions.ubNumBulletsPerTracer;
	AIM_PENALTY_PER_TARGET_SHOCK = gGameExternalOptions.ubAimPenaltyPerTargetShock;
	MIN_RANGE_FOR_FULL_COWER = gGameExternalOptions.usMinRangeForFullCoweringPenalty; 
	MAX_TARGET_COWERING_PENALTY = gGameExternalOptions.usMaxTargetCoweringPenalty;
	/////////////////////////////////////////////////////////////////////////////////////

	UINT8 stance = gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight;

	// Flugente: new feature: if the next tile in our sight direction has a height so that we could rest our weapon on it, we do that, thereby gaining the prone boni instead. This includes bipods
	if ( gGameExternalOptions.fWeaponResting && TacticalActorWeaponHandling::isWeaponMounted(*pSoldier) )
		stance = ANIM_PRONE;

	/////////////////////////////////////////////////////////////////////////////////////
	// Assign range variables -- all range values are in units (10 units = 1 tile)
	iRange = GetRangeInCellCoordsFromGridNoDiff( pSoldier->position().gridNo(), sGridNo );	// calculate actual range

	if ( !TacticalActorWeaponHandling::isValidAlternativeFireMode(*pSoldier,  ubAimTime, sGridNo ) ) // ignore scopes when firing from hip
		gbForceWeaponReady = true;

	sDistVis = TacticalActorVisibility::maximumDistance(*pSoldier, sGridNo, pSoldier->targeting().level(), CALC_FROM_ALL_DIRS ) * CELL_X_SIZE;
	iScopeVisionRangeBonus = GetTotalVisionRangeBonus(pSoldier, bLightLevel);	// not an actual range value, simply a modifier for range calculations

	if (ubTargetID != NOBODY && ( pSoldier->awareness().opponentKnowledge()[ubTargetID] == SEEN_CURRENTLY || gbPublicOpplist[pSoldier->roster().team()][ubTargetID] == SEEN_CURRENTLY ) )
		iSightRange = SoldierToSoldierLineOfSightTest(
			pSoldier, targetSoldier, TRUE, NO_DISTANCE_LIMIT,
			pSoldier->attackSelection().shotLocation(), false );

	if (iSightRange == 0)
	{
		// didn't do a bodypart-based test or can't see specific body part aimed at
		iSightRange = SoldierTo3DLocationLineOfSightTest( pSoldier, sGridNo, pSoldier->targeting().level(), pSoldier->targeting().cubeLevel(), TRUE, NO_DISTANCE_LIMIT, false );
		fCoverObscured = true;
	}

	if (iSightRange == 0 )
	{	
		// Can't see the target but we still need to know what the sight range would be if we could so we can deal with cover penalties
		if (ubTargetID != NOBODY)
			iSightRange = SoldierToSoldierLineOfSightTest(
				pSoldier, targetSoldier, TRUE, NO_DISTANCE_LIMIT,
				pSoldier->attackSelection().shotLocation(), false, true );
		fCantSeeTarget = true;
		fCoverObscured = false;
	}

	gbForceWeaponReady = false;
	gbForceWeaponNotReady = true;
	sDistVisNoScope = TacticalActorVisibility::maximumDistance(*pSoldier, sGridNo, pSoldier->targeting().level(), CALC_FROM_ALL_DIRS ) * CELL_X_SIZE;
	gbForceWeaponNotReady = false;

	// Flugente: blind soldiers have sDistVisNoScope = 0...
	if ( sDistVisNoScope )
		scopeRangeMod = (float)sDistVis / (float)sDistVisNoScope;	// percentage DistVis has been enhanced due to an attached scope

	iMaxNormRange = TacticalActorVisibility::normalMaximumDistance() * CELL_X_SIZE;
	if ( Item[ usItemUsed ].usItemClass == IC_GUN || Item[ usItemUsed ].usItemClass == IC_LAUNCHER)
		iMaxRange = GunRange( pInHand, pSoldier ); // SANDRO - added argument
	else
		iMaxRange = CELL_X_SIZE; // one tile
	iCoverRange = __max(0,iSightRange - iRange);
	iMinRange = iMaxRange / 10;

	// Flugente: If overheating is allowed, an overheated gun receives a slight malus to accuracy
	FLOAT accuracyheatmultiplicator = 1.0;
	if ( gGameExternalOptions.fWeaponOverheating )
	{
		FLOAT overheatjampercentage = GetGunOverheatJamPercentage( pInHand );
		FLOAT accuracymalus = (FLOAT)((max(1.0, overheatjampercentage) - 1.0) * 0.1);
		accuracyheatmultiplicator = (FLOAT)max(0.0, 1.0 - accuracymalus);
	}

	iAccRangeMod = (INT32)(iRange * accuracyheatmultiplicator * Weapon[usItemUsed].bAccuracy / 100);
	/////////////////////////////////////////////////////////////////////////////////////

	/////////////////////////////////////////////////////////////////////////////////////
	// Modify Sight and Physical Range

	if ( scopeRangeMod )
		iSightRange = (INT32)(iSightRange / scopeRangeMod);

	if(iSightRange > 0 && !TacticalActorWeaponHandling::isValidAlternativeFireMode(*pSoldier,  ubAimTime, sGridNo ) ){
		//CHRISL: The LOS system, which determines whether to display an enemy unit, does not factor in the AimBonus tag during it's calculations.  So having
		//	the CTH system use that tag to adjust iSightRange for AimBonus applied from armor might not be the best option.  Especially as it can sometimes
		//	result in 0% CTH when everything looks like you could actually hit the target.  Let's try applying this penalty to CTH at the same point we would
		//	apply the "invisible target" penalty.
		//iSightRange -= GetGearAimBonus ( pSoldier, iSightRange, ubAimTime ) * iSightRange / 100;
		if ( gGameOptions.fNewTraitSystem ) {
			if ( HAS_SKILL_TRAIT( pSoldier, SNIPER_NT ) ) {
				iSightRange -= ((gSkillTraitValues.ubSNEffRangeToTargetReduction * NUM_SKILL_TRAITS( pSoldier, SNIPER_NT )) * iSightRange) /100;
			}
		}
		else if ( HAS_SKILL_TRAIT( pSoldier, PROF_SNIPER_OT ) ) {
			iSightRange -= ((gbSkillTraitBonus[ PROF_SNIPER_OT ] * NUM_SKILL_TRAITS( pSoldier, PROF_SNIPER_OT )) * iSightRange) /100;
		}
		if (iRange < GetMinRangeForAimBonus(pSoldier, &(pSoldier->inventory()[pSoldier->attackSelection().hand()])) && iScopeVisionRangeBonus > 50){	// iSightRange penalty for using a high power scope within min range due to poor focus
			iPenalty = 0;
			for(UINT8 loop = 0; loop < ((GetMinRangeForAimBonus(pSoldier, &(pSoldier->inventory()[pSoldier->attackSelection().hand()])) - iRange)/CELL_X_SIZE); loop++){
				iPenalty += iSightRange * iScopeVisionRangeBonus / 100;
			}
			iSightRange += iPenalty;
		}
		if (iSightRange < 1) {
			iSightRange = 1;
		}
	}
	if(iSightRange > sDistVis)
		fCantSeeTarget = true;
	/////////////////////////////////////////////////////////////////////////////////////
	
	/////////////////////////////////////////////////////////////////////////////////////
	// Determine iMarksmanship and Base CTH
	if (ItemIsRocketLauncher(usItemUsed)){
		// use the same calculation as for mechanical thrown weapons
		iMarksmanship = ( EffectiveDexterity( pSoldier, FALSE ) + EffectiveMarksmanship( pSoldier ) + EffectiveWisdom( pSoldier ) + (10 * EffectiveExpLevel( pSoldier ) )) / 4;
		// heavy weapons trait helps out
		if (HAS_SKILL_TRAIT( pSoldier, HEAVY_WEAPS_OT ) && !( gGameOptions.fNewTraitSystem )) // SANDRO - old/new traits
			iMarksmanship += gbSkillTraitBonus[HEAVY_WEAPS_OT] * NUM_SKILL_TRAITS( pSoldier, HEAVY_WEAPS_OT );
	} else {
		iMarksmanship = EffectiveMarksmanship( pSoldier );
		if ( AM_A_ROBOT( pSoldier ) ) {
			TacticalActor * pSoldier2;
			pSoldier2 = TacticalActorRobotics::controller(*pSoldier);
			if ( pSoldier2 )
				iMarksmanship = __max( iMarksmanship, EffectiveMarksmanship( pSoldier2 ) );
		}
	}
	// modify chance to hit by morale
	iMarksmanship += GetMoraleModifier( pSoldier );
	// penalize marksmanship for fatigue
	iMarksmanship -= GetSkillCheckPenaltyForFatigue( pSoldier, iMarksmanship );
	if (iGunCondition >= iMarksmanship)	// base chance is equal to the shooter's marksmanship skill
		iChance = iMarksmanship;
	else	// base chance is equal to the average of marksmanship & gun's condition!
		iChance = (iMarksmanship + iGunCondition) / 2;
	// if shooting same target as the last shot
	if (sGridNo == pSoldier->targeting().lastGridNo() )	// give a bonus to hit
		iChance += AIM_BONUS_SAME_TARGET;
	// if shooting from alternative weapon holding, apply the preset penalty
	if ( TacticalActorWeaponHandling::isValidAlternativeFireMode(*pSoldier,  ubAimTime, sGridNo ) )
		iChance -= gGameExternalOptions.ubAltWeaponHoldingCtHPenaly;
		
	/////////////////////////////////////////////////////////////////////////////////////
	
	/////////////////////////////////////////////////////////////////////////////////////
	// Range and Size modifiers
	
	// Effects of actual gun max range... the numbers are based on wanting -40%
	// at range 26for a pistol with range 13, and -0 for a sniper rifle with range 80
	// The result is about 1.5% penalty per tile but only after about 30% of max range.  Within 30% max range, there is no modifier
	iPenalty = ((iMaxRange - (iRange-iAccRangeMod) * 3) * 10) / (17 * CELL_X_SIZE);
	if ( iPenalty < 0 )
		iChance += iPenalty;
	if ( ARMED_VEHICLE( pSoldier ) && (iRange / CELL_X_SIZE < TacticalActorVisibility::normalMaximumDistance()) )
		iChance -= 2 * ( TacticalActorVisibility::normalMaximumDistance() - (iRange / CELL_X_SIZE) );
	// Like the above modifier, only this applies to long range weapons trying to be used in close quater.  Penalty will result when within 10% of max range
	iPenalty = (((iRange - iMinRange - iAccRangeMod) * 12) * 10) / (17 * CELL_X_SIZE);
	if ( iPenalty < 0 )
		iChance += iPenalty;
	
	// Effects of visual range
	// From for JA2.5:  3% bonus/penalty for each tile different from range NORMAL_RANGE.
	if ( !ARMED_VEHICLE( pSoldier ) )	// WANNE: No penalty on the tank
		iPenalty = 3 * ( NORMAL_RANGE - iSightRange ) / CELL_X_SIZE;
	if ( fCantSeeTarget ){
		// CHRISL: There are conditions where iSightRange can still return 0.  If that happens, the result is that "impossible" shots are actually easier then
		//	simply "really hard" shots.  As a result, if we can't see the target and we have a 0 sight range, we should reevaluate the above penalty but use
		//	iRange instead of iSightRange, then include the unseen penalty.
		if(iSightRange == 0)
			iPenalty = (3 * ( NORMAL_RANGE - iRange ) / CELL_X_SIZE) - gGameExternalOptions.iPenaltyShootUnSeen;
		iPenalty = min(iPenalty, -gGameExternalOptions.iPenaltyShootUnSeen);
	}
	iChance += iPenalty;
	//CHRISL: Applying the Gear AimBonus (penalty) here, and directly to iChance as a flat penalty, instead of altering iSightRange above.
	if ( !TacticalActorWeaponHandling::isValidAlternativeFireMode(*pSoldier,  ubAimTime, sGridNo ) )
		iChance += GetGearAimBonus ( pSoldier, iSightRange, ubAimTime );

	//CHRISL: We should probably include these target size penalties even if we can't see the target so that shooting a "hidden" head is harder then a "hidden" body
	// if aiming at the head, reduce chance to hit
	if (ubAimPos == AIM_SHOT_HEAD)
	{
		// penalty of 3% per tile
		//iPenalty = 3 * iSightRange / 10; //comm by ddd
		iPenalty = INT32(gGameExternalOptions.uShotHeadPenalty * iSightRange / 10);
		iChance -= iPenalty;
	}
	else if (ubAimPos == AIM_SHOT_LEGS)
	{
		// penalty of 1% per tile
		iPenalty = iSightRange / 10;
		iChance -= iPenalty;
	}
	//CHRISL: A target's stance should have no impact on an aimed, headshot.  The head doesn't get any smaller just because the target is crouching down.
	if (pTarget != NULL && ubAimPos != AIM_SHOT_HEAD)
	{
		// targeting a merc
		// adjust for crouched/prone target
		switch( gAnimControl[ pTarget->animationPlayback().state() ].ubHeight )
		{
			case ANIM_CROUCH:
				if ( ARMED_VEHICLE( pSoldier ) && iRange < MIN_TANK_RANGE )
				{
					// 13% penalty per tile closer than min range
					iChance -= (INT32)(13 * ( ( MIN_TANK_RANGE - iRange ) / CELL_X_SIZE ));
				}
				else
				{
					// at anything other than point-blank range
					if (iRange > POINT_BLANK_RANGE + 10 * (AIM_PENALTY_TARGET_CROUCHED / 3) )
					{
						iChance -= (INT32)(AIM_PENALTY_TARGET_CROUCHED);
					}
					else if (iRange > POINT_BLANK_RANGE)
					{
						// at close range give same bonus as prone, up to maximum of AIM_PENALTY_TARGET_CROUCHED
						iChance -= (INT32)(3 * ((iRange - POINT_BLANK_RANGE) / CELL_X_SIZE));	 // penalty -3%/tile
					}
				}
				break;
			case ANIM_PRONE:
				if ( ARMED_VEHICLE( pSoldier ) && iRange < MIN_TANK_RANGE )
				{
					// 25% penalty per tile closer than min range
					iChance -= (INT32)(25 * ( ( MIN_TANK_RANGE - iRange ) / CELL_X_SIZE ) * iPenalty);
				}
				else
				{
					// at anything other than point-blank range
					if (iRange > POINT_BLANK_RANGE)
					{
						// reduce chance to hit with distance to the prone/immersed target
						iPenalty = 3 * ((iRange - POINT_BLANK_RANGE) / CELL_X_SIZE); // penalty -3%/tile
						iPenalty = __min( iPenalty, AIM_PENALTY_TARGET_PRONE );

						iChance -= iPenalty;
					}
				}
				break;
				// silversurfer: this doesn't make any sense at all. iPenalty is defined nowhere and for 3 to 5 tiles range
				// we actually get a bonus to iChance most of the time because the formula produces a negative value. 
				// Headshots are not considered at all because of the above if statement. So we will consider shooting upwards separately below.
/*			case ANIM_STAND:
				// if we are prone and at close range, then penalize shots to the torso or head!
				if ( iRange <= MIN_PRONE_RANGE && stance == ANIM_PRONE )
				{
					if ( ubAimPos == AIM_SHOT_RANDOM || ubAimPos == AIM_SHOT_GLAND )
					{
						ubAdjAimPos = AIM_SHOT_TORSO;
					}
					else
					{
						ubAdjAimPos = ubAimPos;
					}
					// lose 10% per height difference, lessened by distance
					// e.g. 30% to aim at head at range 1, only 10% at range 3
					// or 20% to aim at torso at range 1, no penalty at range 3
					// NB torso aim position is 2, so (5-aimpos) is 3, for legs it's 2, for head 4
					iChance -= (INT32)((5 - ubAdjAimPos - iRange / CELL_X_SIZE) * 10 * iPenalty);
				}
				break;*/
			default:
				break;
		}
	}
	// start of new functionality for shooting upwards (thanks to NCTH)
	INT32 iHeightDifference = 0;

	// SHOOTING AT A TARGET AT DIFFERENT HEIGHT?
	if ( pTarget == NULL )
	{
		// Shooting to roof.
		if ( pSoldier->targeting().level() > pSoldier->position().level() )
		{
			iHeightDifference = 3 * pSoldier->targeting().level();
		}
	}
	else
	{
		// HEIGHT DIFFERENCE
		UINT32 uiShooterHeight = 0;
		UINT32 uiTargetHeight = 0;

		if ( pSoldier->position().level() > 0 )
		{
			uiShooterHeight += 3 * pSoldier->position().level();
		}
		
		switch ( gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight )
		{
			case ANIM_STAND:
				uiShooterHeight += 2;
				break;
			case ANIM_CROUCH:
				uiShooterHeight += 1;
				break;
		}

		if (pTarget->position().level() > 0)
		{
			uiTargetHeight += 3 * pTarget->position().level();
		}

		switch ( gAnimControl[ pTarget->animationPlayback().state() ].ubEndHeight )
		{
			case ANIM_STAND:
				switch (ubAimPos)
				{
					case AIM_SHOT_HEAD:
						uiTargetHeight += 2;
						break;
					case AIM_SHOT_TORSO:
					case AIM_SHOT_RANDOM:
					case AIM_SHOT_GLAND:
						uiTargetHeight += 1;
						break;
				}
				break;
			case ANIM_CROUCH:
				switch (ubAimPos)
				{
					case AIM_SHOT_HEAD:
						uiTargetHeight += 1;
						break;
				}
				break;
		}

		iHeightDifference = uiShooterHeight - uiTargetHeight;
		if (iHeightDifference < 0)
		{
			iHeightDifference *= -1;
		}
		else
		{
			iHeightDifference = 0;
		}
	}

	// Height difference is mitigated by range. A LONGER range reduces this penalty!
	if (iRange > 0 && iHeightDifference > 0)
	{
		FLOAT fTempPenalty = -100 * iHeightDifference;
		fTempPenalty /= iRange;
		iChance += fTempPenalty;
	}
	// end of new functionality for shooting upwards

	if (pTarget != NULL)
	{
		// penalty for amount that enemy has moved
		// HEADROCK HAM B2.6: Externalized the value
		iPenalty = __min(
			(UINT16)((float)pTarget->movementMetrics().tilesMoved() *
				(float)gGameExternalOptions.iMovementEffectOnAiming),
			gGameExternalOptions.usMaxCTHPenaltyForMovingTarget );
		///////////////////////////////////////////////////////////////////////////////////
		// SANDRO - fearless characters do not even take their head down no matter what		
		if ( DoesMercHavePersonality( pTarget, CHAR_TRAIT_DAUNTLESS ) )
			iPenalty -= (iPenalty * 2 / 3);	// two thirds only
		///////////////////////////////////////////////////////////////////////////////////
		iChance -= iPenalty;

		// if target sees us, he may have a chance to dodge before the gun goes off
		// but ability to dodge is reduced if crouched or prone!
		if ( pTarget->awareness().opponentKnowledge()[pSoldier->identity().id()] == SEEN_CURRENTLY && !ARMED_VEHICLE( pTarget ) && !ENEMYROBOT( pTarget ) && !(pSoldier->identity().bodyType() != QUEENMONSTER) )
		{
			iPenalty = ( EffectiveAgility( pTarget, FALSE ) / 5 + EffectiveExpLevel( pTarget ) * 2);
			switch( gAnimControl[ pTarget->animationPlayback().state() ].ubHeight )
			{
				case ANIM_CROUCH:
					iPenalty = iPenalty * 2 / 3;
					break;
				case ANIM_PRONE:
					iPenalty /= 3;
					break;
			}

			// reduce dodge ability by the attacker's stats
			iBonus = ( EffectiveDexterity( pSoldier, FALSE ) / 5 + EffectiveExpLevel( pSoldier ) * 2);
			if ( ARMED_VEHICLE( pTarget ) || ENEMYROBOT( pTarget ) || (pSoldier->identity().bodyType() != QUEENMONSTER) )
			{
				// reduce ability to track shots
				iBonus = iBonus / 2;
			}

			if ( iPenalty > iBonus )
			{
				iChance -= (iPenalty - iBonus);
			}
		}
		if(fCoverObscured){	// If we can't see the body part but can see the tile include a -1%/tile penalty
			iPenalty = iCoverRange / CELL_X_SIZE;
			iChance -= iPenalty;
		}
	}
	else if ( ARMED_VEHICLE( pSoldier ) && iRange < MIN_TANK_RANGE )
	{
		// 25% penalty per tile closer than min range
		iChance -= 25 * ( ( MIN_TANK_RANGE - iRange ) / CELL_X_SIZE );
	}

	attachmentList::iterator iter_end = (*&(pSoldier->inventory()[pSoldier->attackSelection().hand()]))[0]->attachments.end();
	for(attachmentList::iterator iter = (*&(pSoldier->inventory()[pSoldier->attackSelection().hand()]))[0]->attachments.begin(); iter != iter_end; ++iter)
	{
		if(iter->exists() && !IsAttachmentClass(iter->usItem, AC_SCOPE|AC_SIGHT|AC_IRONSIGHT ) && Item[iter->usItem].aimbonus >= gGameExternalOptions.sHighPowerScope && iRange > Item[iter->usItem].minrangeforaimbonus)
		{
			iPenalty = (Item[iter->usItem].aimbonus * (iRange - Item[iter->usItem].minrangeforaimbonus)) / 1000;
			iPenalty = min(AIM_BONUS_PRONE, iPenalty);
			iChance -= iPenalty;
		}
	}

	// Flugente: backgrounds
	if ( pTarget && TacticalActorModifiers::backgroundValue(*pTarget, BG_CROUCHEDDEFENSE ) )
	{
		if ( TacticalActorMobility::isCrouchedAgainstCover(*pTarget,  GetDirectionFromGridNo( pSoldier->position().gridNo(), pTarget ) ) )
		{
			iChance += TacticalActorModifiers::backgroundValue(*pTarget, BG_CROUCHEDDEFENSE );
		}
	}

	// Flugente: check for scope mode
	if ( Item[(&(pSoldier->inventory()[pSoldier->attackSelection().hand()]))->usItem].usItemClass == IC_GUN && !TacticalActorWeaponHandling::isValidAlternativeFireMode(*pSoldier,  ubAimTime, sGridNo ) )
	{
		std::map<INT8, OBJECTTYPE*> ObjList;
		GetScopeLists(pSoldier, (&(pSoldier->inventory()[pSoldier->attackSelection().hand()])), ObjList);
		
		if ( ObjList[pSoldier->attackSelection().scopeMode()] != NULL )
		{
			iPenalty = (Item[ObjList[pSoldier->attackSelection().scopeMode()]->usItem].aimbonus * (iRange - Item[ObjList[pSoldier->attackSelection().scopeMode()]->usItem].minrangeforaimbonus)) / 1000;
			iPenalty = min(AIM_BONUS_PRONE, iPenalty);
			iChance -= iPenalty;
		}
	}
	/////////////////////////////////////////////////////////////////////////////////////
	
	/////////////////////////////////////////////////////////////////////////////////////
	// Modify for traits
	// Flugente: moved trait modifiers into a member function
	UINT8 targetprofile = NO_PROFILE;
	if ( pTarget && pTarget->identity().profile() != NO_PROFILE )
		targetprofile = pTarget->identity().profile();

	iChance +=
		TacticalActorModifiers::traitChanceToHitModifier(
			*pSoldier,
			usInHand,
			ubAimTime,
			targetprofile);
		
	// Flugente: backgrounds
	if ( pTarget && pTarget->roster().team() == CREATURE_TEAM )
		iChance += TacticalActorModifiers::backgroundValue(*pSoldier, BG_PERC_CTH_CREATURE);

	// Flugente: if we are a sniper and a spotter from our team spots the targetted location, we receive a powerful cth bonus
	if ( gGameOptions.fNewTraitSystem && Weapon[usInHand].ubWeaponType == GUN_SN_RIFLE || Weapon[usInHand].ubWeaponType == GUN_RIFLE )
	{
		iChance += static_cast<INT32>(
			TacticalActorSpotting::chanceToHitBonus(
				pSoldier,
				sGridNo,
				pSoldier->roster().team()));
	}
		
	/////////////////////////////////////////////////////////////////////////////////////
	
	/////////////////////////////////////////////////////////////////////////////////////
	// Modify for stance and weapon
	// if shooter is crouched, he aims slightly better (to max of AIM_BONUS_CROUCHING)
	if ( gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight == ANIM_CROUCH )
	{
		iBonus = iRange / 10;
		if (iBonus > AIM_BONUS_CROUCHING)
		{
			iBonus = AIM_BONUS_CROUCHING;
		}

		// if our weapon is rested, factor in the prone position
		if ( gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight != stance )
		{
			INT32 pronebonus = iRange / 10;
			if (pronebonus > AIM_BONUS_PRONE)
			{
				pronebonus = AIM_BONUS_PRONE;
			}

			iBonus = (INT32)((gGameExternalOptions.ubProneModifierPercentage * pronebonus + (100 - gGameExternalOptions.ubProneModifierPercentage) * iBonus)/100); 
		}

		iChance += iBonus;
	}
	else if ( gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight == ANIM_STAND )
	{
		// if our weapon is rested, factor in the prone position
		if ( gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight != stance )
		{
			iBonus = iRange / 10;
			if (iBonus > AIM_BONUS_PRONE)
			{
				iBonus = AIM_BONUS_PRONE;
			}

			iChance += (INT32)((gGameExternalOptions.ubProneModifierPercentage * iBonus )/100); 
		}
	}
	// if shooter is prone, he aims even better, except at really close range
	else if ( gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight == ANIM_PRONE )
	{
		if (iRange > MIN_PRONE_RANGE)
		{
			iBonus = iRange / 10;
			if (iBonus > AIM_BONUS_PRONE)
			{
				iBonus = AIM_BONUS_PRONE;
			}
			iChance += iBonus;
		}
	}
	
	//Madd: inherent weapon accuracy bonus
	//iChance += Weapon[usInHand].bAccuracy;
	/////////////////////////////////////////////////////////////////////////////////////
	
	/////////////////////////////////////////////////////////////////////////////////////
	// Modify for using one hand
	if ( !ItemIsTwoHanded(usInHand) )
		//check for 2weapon, retaining original code :JMich
	{
		if (pSoldier->inventory()[SECONDHANDPOS].exists() == false)
		{
			// firing with gun in right hand, and second hand empty (ie: no grenade, med kit or anything there)
			// Madd: easier to fire pistol/smg w/one hand free, essentially this will make pistols a little bit more accurate, and hopefully still useful later in the game
			if (Weapon[usInHand].ubWeaponClass == HANDGUNCLASS)
				iChance += AIM_BONUS_TWO_HANDED_PISTOL;
		}
		else
		{
			// Madd: harder to fire smgs w/something in other hand
			// SMGs are treated as pistols for these purpose except there is a -5 penalty;
			if (Weapon[usInHand].ubWeaponClass == SMGCLASS)
			{
				iChance -= AIM_PENALTY_SMG;
			}

			// Flugente: ambidextrous reduces penalty for any second item, regardless whether it is a gun or not
			if (gGameOptions.fNewTraitSystem)
			{
				iChance -= (INT32)(gSkillTraitValues.ubCtHPenaltyDualShot * (HAS_SKILL_TRAIT( pSoldier, AMBIDEXTROUS_NT ) ? ((100 - gSkillTraitValues.ubAMPenaltyDoubleReduction) / 100) : 1));
			}
			else // original code
			{
				if ( !HAS_SKILL_TRAIT( pSoldier, AMBIDEXT_OT ) )
				{
					// penalty to aim when firing two pistols
					iChance -= AIM_PENALTY_DUAL_PISTOLS;
				}
			}
		}
	}
	/////////////////////////////////////////////////////////////////////////////////////
	
	/////////////////////////////////////////////////////////////////////////////////////
	// Modify for Recoil and Tracer effects
	if ( pSoldier->fireControl().burstCounter() && pSoldier->fireControl().autofireShots() == 0 )
	{
		/*CHRISL: At this point in the calculation, Bipods, Foregrips and other "recoil stabalizing" bonuses should reduce the weapons "recoil penalty"
			(BurstPenalty) by a percentage.  This reduction should apply to the recoil per shot and not as a "flat" initial reduction.  Later in the code,
			Bipods also grant their flat CTH bonus so we don't need to mess this that here*/
		if(gGameExternalOptions.ubFlatAFTHBtoPrecentMultiplier)
		{
			INT16 moda = GetBurstToHitBonus(pInHand, stance == ANIM_PRONE) * gGameExternalOptions.ubFlatAFTHBtoPrecentMultiplier;
			INT16 modb = GetBurstToHitBonus(pInHand, gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight == ANIM_PRONE) * gGameExternalOptions.ubFlatAFTHBtoPrecentMultiplier;
			iBonus = (INT32)((gGameExternalOptions.ubProneModifierPercentage * moda + (100 - gGameExternalOptions.ubProneModifierPercentage) * modb)/100); 
			
			iPenalty = Weapon[pInHand->usItem].ubBurstPenalty * (pSoldier->fireControl().burstCounter() - 1) * (gGameExternalOptions.bAimedBurstEnabled?gGameExternalOptions.uAimedBurstPenalty:1);
			iPenalty = max(0, (iPenalty * (100 - iBonus))/100 );
		}
		else
		{
			// Snap: bipod may reduce burst penalty
			INT16 moda = GetBurstPenalty(pInHand, stance == ANIM_PRONE) * (pSoldier->fireControl().burstCounter() - 1);
			INT16 modb = GetBurstPenalty(pInHand, gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight == ANIM_PRONE) * (pSoldier->fireControl().burstCounter() - 1);
			iPenalty = (INT32)((gGameExternalOptions.ubProneModifierPercentage * moda + (100 - gGameExternalOptions.ubProneModifierPercentage) * modb)/100); 

			if(gGameExternalOptions.bAimedBurstEnabled)
				iPenalty += Weapon[usInHand].ubBurstPenalty * (pSoldier->fireControl().burstCounter() - 1) * gGameExternalOptions.uAimedBurstPenalty;
		}

		// SAMDRO - shooting dual bursts is somehow harder to control
		if ( TacticalActorWeaponHandling::isValidSecondHandBurst(*pSoldier) )
		{
			iPenalty = iPenalty*6/5; // +10% 
		}

		// halve the penalty for people with the autofire trait
		if ( gGameOptions.fNewTraitSystem ) // old/new traits - SANDRO
		{
			if ( HAS_SKILL_TRAIT( pSoldier, AUTO_WEAPONS_NT ) )
			{
				iPenalty = max(0, ((iPenalty * (100 - gSkillTraitValues.ubAWAutoFirePenaltyReduction * NUM_SKILL_TRAITS( pSoldier, AUTO_WEAPONS_NT )))/100));
			}
		}
		else
		{
			if ( HAS_SKILL_TRAIT( pSoldier, AUTO_WEAPS_OT ) )
			{
				iPenalty /= 2 * NUM_SKILL_TRAITS( pSoldier, AUTO_WEAPS_OT );
			}
		}
		iChance -= iPenalty;
	}
	else if ( pSoldier->fireControl().autofireShots() > 0 )
	{
		/*CHRISL: At this point in the calculation, Bipods, Foregrips and other "recoil stabalizing" bonuses should reduce the weapons "recoil penalty"
			(AutoPenalty) by a percentage.  This reduction should apply the the recoil per shot and not as a "flat" initial reduction.  Later in the code,
			Bipods also grant their flat CTH bonus so we don't need to mess this that here*/
		if(gGameExternalOptions.ubFlatAFTHBtoPrecentMultiplier)
		{
			INT16 moda = GetAutoToHitBonus(pInHand, stance == ANIM_PRONE) * gGameExternalOptions.ubFlatAFTHBtoPrecentMultiplier;
			INT16 modb = GetAutoToHitBonus(pInHand, gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight == ANIM_PRONE) * gGameExternalOptions.ubFlatAFTHBtoPrecentMultiplier;
			iBonus = (INT32)((gGameExternalOptions.ubProneModifierPercentage * moda + (100 - gGameExternalOptions.ubProneModifierPercentage) * modb)/100); 

			iPenalty = Weapon[pInHand->usItem].AutoPenalty * (pSoldier->fireControl().burstCounter() - 1) * (gGameExternalOptions.bAimedBurstEnabled?gGameExternalOptions.uAimedBurstPenalty:1);
			iPenalty = max(0, (iPenalty * (100 - iBonus))/100 );
		}
		else
		{
			// Snap: bipod may reduce auto penalty
			INT16 moda = GetAutoPenalty(pInHand, stance == ANIM_PRONE) * (pSoldier->fireControl().burstCounter() - 1);
			INT16 modb = GetAutoPenalty(pInHand, gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight == ANIM_PRONE) * (pSoldier->fireControl().burstCounter() - 1);
			iPenalty = (INT32)((gGameExternalOptions.ubProneModifierPercentage * moda + (100 - gGameExternalOptions.ubProneModifierPercentage) * modb)/100); 

			if(gGameExternalOptions.bAimedBurstEnabled)
				iPenalty += Weapon[usInHand].AutoPenalty * (pSoldier->fireControl().burstCounter() - 1) * gGameExternalOptions.uAimedBurstPenalty;
		}

		// SAMDRO - shooting dual bursts is somehow harder to control
		if ( TacticalActorWeaponHandling::isValidSecondHandBurst(*pSoldier) )
		{
			iPenalty = iPenalty*6/5; // +10% 
		}

		// halve the penalty for people with the autofire trait
		if ( gGameOptions.fNewTraitSystem ) // old/new traits - SANDRO
		{
			if ( HAS_SKILL_TRAIT( pSoldier, AUTO_WEAPONS_NT ) )
			{
				iPenalty = max(0, ((iPenalty * (100 - gSkillTraitValues.ubAWAutoFirePenaltyReduction * NUM_SKILL_TRAITS( pSoldier, AUTO_WEAPONS_NT )))/100));
			}
		}
		else
		{
			if ( HAS_SKILL_TRAIT( pSoldier, AUTO_WEAPS_OT ) )
			{
				iPenalty /= 2 * NUM_SKILL_TRAITS( pSoldier, AUTO_WEAPS_OT );
			}
		}
		iChance -= iPenalty;
		// HEADROCK HAM 3.5: Store the penalty
		sTotalAutofirePenalty = iPenalty;
	}
	if (AmmoTypes[(*pInHand)[0]->data.gun.ubGunAmmoType].tracerEffect == 1 && gGameExternalOptions.ubRealisticTracers > 0 )
	{
		/*CHRISL: We want to know here is how many tracers have been fired during this autofire sequence.  But we also want to figure that based on how
			much ammo we've used from the current mag.  If every 3rd round is a tracer, and we previously fired 5 rounds from our "mag", then the first
			round of this burst is a tracer, the 2nd & 3rd are normal, the 4th is a tracer, 5th & 6th are normal, etc.*/
		if (fCalculateCTHDuringGunfire)	// Calculate number of bullets left right before firing this burst
			iBulletsLeft = (*pInHand)[0]->data.gun.ubGunShotsLeft + (pSoldier->fireControl().burstCounter() - 1);
		else
			iBulletsLeft = (*pInHand)[0]->data.gun.ubGunShotsLeft;
		iRoundsFiredPreviously = GetMagSize(pInHand) - iBulletsLeft;	//How many rounds had been fired before this autofire sequence
		for( UINT8 cnt = 1; cnt <= pSoldier->fireControl().burstCounter(); cnt++ ){	//How many tracers have been fired prior to this bullet in this autofire sequence
			if((iRoundsFiredPreviously+cnt)%iBulletsPerTracer == 0)
				iTracersFired++;
		}
		if ( iTracersFired > 0 ) {
			if(sTotalAutofirePenalty > 0){
				INT16 sChanceLimit = min(gGameExternalOptions.ubCTHBumpPerTracer, ((iRange-(gGameExternalOptions.ubMinRangeTracerEffect*CELL_X_SIZE)) / CELL_X_SIZE) * gGameExternalOptions.ubRangeDifficultyAimingWithTracers);
				sChanceLimit = max(0, sChanceLimit);
				iBonus = sChanceLimit * iTracersFired;
				iBonus = min(iBonus, sTotalAutofirePenalty);
			}

			iChance += iBonus;
		}
	}
	/////////////////////////////////////////////////////////////////////////////////////
	
	/////////////////////////////////////////////////////////////////////////////////////
	// Modify for Aim
	if(ubAimTime)
	{
		// CHRISL: Rather then a flat +10/click bonus, we're going to try a bonus that's based on MRK and Lvl which gets
		//	progressivly less the more we aim.  Everything is based on the maxBonus that a merc can possibly get which
		//	uses the equation: 20+(MRK/20*LVL)+Accuracy+(Sniper trait * 10).  This value is then split between the 8
		//	possible AimTime's using a max aimTime bonus of 10.

		// Flugente: If overheating is allowed, an overheated gun receives a slight malus to accuracy
		FLOAT accuracyheatmultiplicator = 1.0;
		if ( gGameExternalOptions.fWeaponOverheating )
		{
			FLOAT overheatdamagepercentage = GetGunOverheatDamagePercentage( pInHand );
			FLOAT accuracymalus = (FLOAT)((max(1.0, overheatdamagepercentage) - 1.0) * 0.1);
			accuracyheatmultiplicator = (FLOAT)max(0.0, 1.0 - accuracymalus);
		}

		if ( gGameOptions.fNewTraitSystem ) 
		{
			// bonus to snipers and gunslingers
			if ( Weapon[usInHand].ubWeaponType == GUN_PISTOL || Weapon[usInHand].ubWeaponType == GUN_M_PISTOL )
				maxBonus = 20+((FLOAT)iMarksmanship/20*(EffectiveExpLevel(pSoldier)))+(accuracyheatmultiplicator * Weapon[Item[pInHand->usItem].ubClassIndex].bAccuracy*2)+(NUM_SKILL_TRAITS( pSoldier, GUNSLINGER_NT )*gSkillTraitValues.ubGSAimingBonusPerClick);
			else
				maxBonus = 20+((FLOAT)iMarksmanship/20*(EffectiveExpLevel(pSoldier)))+(accuracyheatmultiplicator * Weapon[Item[pInHand->usItem].ubClassIndex].bAccuracy*2)+(NUM_SKILL_TRAITS( pSoldier, SNIPER_NT )*gSkillTraitValues.ubSNAimingBonusPerClick);
		} 
		else 
		{			
			if(gGameExternalOptions.bAltAimEnabled) 
				maxBonus = (FLOAT)(20 * iMarksmanship / 100) + ((FLOAT)iMarksmanship / 20 * pSoldier->statistics().experienceLevel()) + (accuracyheatmultiplicator * Weapon[Item[pInHand->usItem].ubClassIndex].bAccuracy * 2) + (NUM_SKILL_TRAITS(pSoldier, PROF_SNIPER_OT) * 10);
			else 
				maxBonus = 20 + ((FLOAT)iMarksmanship / 20 * pSoldier->statistics().experienceLevel()) + (accuracyheatmultiplicator * Weapon[Item[pInHand->usItem].ubClassIndex].bAccuracy * 2) + (NUM_SKILL_TRAITS(pSoldier, PROF_SNIPER_OT) * 10);
		}
		iAimBonus = (float)GetAimBonus( pSoldier, pInHand, 100, 1 );

		// penalty when aiming from alternative weapon holding
		if ( TacticalActorWeaponHandling::isValidAlternativeFireMode(*pSoldier,  ubAimTime, sGridNo ) )
			iAimBonus = iAimBonus * (100 - gGameExternalOptions.ubAltWeaponHoldingAimingPenaly) / 100;

		for(int i = 0; i < ubAimTime; i++) {
			aimTimeBonus = __min((maxBonus*bonusProgression[i]/1000),maxClickBonus);
			maxBonus -= aimTimeBonus;
			iChance += (INT32)floor(aimTimeBonus+.5);
			//CHRISL: This is a slight extra bonus granted from a scopes AimBonus score
			aimTimeBonus = __min(ceil((float)(iAimBonus * bonusProgression[i] / 1000)), 3);
			iAimBonus -= aimTimeBonus;
			iChance+= (INT32)floor(aimTimeBonus+.5);
		}
	}
	/////////////////////////////////////////////////////////////////////////////////////
	
	/////////////////////////////////////////////////////////////////////////////////////
	// AI Modifiers
	if ( !(pSoldier->status().flags() & SOLDIER_PC ) )	// if this is a computer AI controlled enemy
	{
		if ( gGameOptions.ubDifficultyLevel == DIF_LEVEL_EASY )
		{
			// On easy, penalize all enemies by 5%
			iChance -= 5;
		}
		else
		{
			iChance += __min( 0, gbDiff[ DIFF_ENEMY_TO_HIT_MOD ][ SoldierDifficultyLevel( pSoldier ) ] );
		}
	}
	// SANDRO - Bonus CtH for Militia
	if (pSoldier->roster().soldierClass() == SOLDIER_CLASS_GREEN_MILITIA && gGameExternalOptions.sGreenMilitiaCtHBonusPercent != 0)
		iChance += ((iChance * gGameExternalOptions.sGreenMilitiaCtHBonusPercent) /100);
	else if (pSoldier->roster().soldierClass() == SOLDIER_CLASS_REG_MILITIA && gGameExternalOptions.sRegularMilitiaCtHBonusPercent != 0)
		iChance += ((iChance * gGameExternalOptions.sRegularMilitiaCtHBonusPercent) /100);
	else if (pSoldier->roster().soldierClass() == SOLDIER_CLASS_ELITE_MILITIA && gGameExternalOptions.sVeteranMilitiaCtHBonusPercent != 0)
		iChance += ((iChance * gGameExternalOptions.sVeteranMilitiaCtHBonusPercent) /100);
	// bonus for enemy
	else if ( (pSoldier->roster().soldierClass() == SOLDIER_CLASS_ADMINISTRATOR || pSoldier->roster().soldierClass() == SOLDIER_CLASS_BANDIT) && gGameExternalOptions.sEnemyAdminCtHBonusPercent != 0)
		iChance += ((iChance * gGameExternalOptions.sEnemyAdminCtHBonusPercent) /100);
	else if (pSoldier->roster().soldierClass() == SOLDIER_CLASS_ARMY && gGameExternalOptions.sEnemyRegularCtHBonusPercent != 0)
		iChance += ((iChance * gGameExternalOptions.sEnemyRegularCtHBonusPercent) /100);
	else if (pSoldier->roster().soldierClass() == SOLDIER_CLASS_ELITE && gGameExternalOptions.sEnemyEliteCtHBonusPercent != 0)
		iChance += ((iChance * gGameExternalOptions.sEnemyEliteCtHBonusPercent) /100);
	// SANDRO - option to make special NPCs stronger - chance to hit
	if (gGameExternalOptions.usSpecialNPCStronger > 0)
	{
		switch( pSoldier->identity().profile() )
		{
			case CARMEN:
			case QUEEN:
			case JOE:
			case ANNIE:
			case CHRIS:
			case KINGPIN:
			case TIFFANY:
			case T_REX:
			case DRUGGIST:
			case GENERAL:
			case JIM:
			case JACK:
			case OLAF:
			case RAY:
			case OLGA:
			case TYRONE:
			case MIKE:
				iChance += (iChance * gGameExternalOptions.usSpecialNPCStronger / 100);
				break;
		}
	}
	/////////////////////////////////////////////////////////////////////////////////////
	
	/////////////////////////////////////////////////////////////////////////////////////
	// Situational modifiers
	if ( pSoldier->status().flags() & SOLDIER_GASSED )
	  iChance -= AIM_PENALTY_GASSED;
	if (pSoldier->service().hasProviders())
	  iChance -= AIM_PENALTY_GETTINGAID;
	if (pSoldier->suppression().shock())
	{
		if (gGameExternalOptions.usMaxShooterCoweringPenalty > 0)
		{
			if ( usShockPenalty > gGameExternalOptions.usMaxShooterCoweringPenalty )
				usShockPenalty = gGameExternalOptions.usMaxShooterCoweringPenalty;
		}
		if ( usShockPenalty < 1 )
			usShockPenalty = 1;

		iChance -= usShockPenalty;
	}
	// adjust for roof/not on roof
	if ( pSoldier->position().level() == 0 )
	{
		if ( pSoldier->targeting().level() > 0 )
		{
			// penalty for firing up
			iChance -= AIM_PENALTY_FIRING_UP;
		}
	}
	else // pSoldier->position().level() > 0 )
	{
		if ( pSoldier->targeting().level() == 0 )
		{
			iChance += AIM_BONUS_FIRING_DOWN;
		}
	}
	// IF CHANCE EXISTS, BUT SHOOTER IS INJURED
	if ((iChance > 0) && (pSoldier->vitals().health() < pSoldier->vitals().maximumHealth()))
	{
		// if bandaged, give 1/2 of the bandaged life points back into equation
		bBandaged = pSoldier->vitals().maximumHealth() - pSoldier->vitals().health() - pSoldier->vitals().bleeding();

		// injury penalty is based on % damage taken (max 2/3rds chance)
		iPenalty = (iChance * 2 * (pSoldier->vitals().maximumHealth() - pSoldier->vitals().health() + (bBandaged / 2))) /
						(3 * pSoldier->vitals().maximumHealth());

		// reduce injury penalty due to merc's experience level (he can take it!)
		iChance -= (iPenalty * (100 - (10 * ( EffectiveExpLevel( pSoldier ) - 1)))) / 100;
	}

	// IF CHANCE EXISTS, BUT SHOOTER IS LOW ON BREATH
	if ((iChance > 0) && (pSoldier->vitals().breath() < 100))
	{
		// breath penalty is based on % breath missing (max 1/2 chance)
		iPenalty = (iChance * (100 - pSoldier->vitals().breath())) / 200;
		// reduce breath penalty due to merc's dexterity (he can compensate!)
		iChance -= (iPenalty * (100 - ( EffectiveDexterity( pSoldier, FALSE ) - 10))) / 100;
	}
	/////////////////////////////////////////////////////////////////////////////////////
	
	/////////////////////////////////////////////////////////////////////////////////////
	// Equipment Modifiers
	iChance += GetGearToHitBonus ( pSoldier );

	if (AM_A_ROBOT(pSoldier) && ItemProvidesRobotLaserBonus(pSoldier->inventory()[ROBOT_TARGETING_SLOT].usItem))
	{
		iChance += GetToHitBonus(&(pSoldier->inventory()[ROBOT_TARGETING_SLOT]), iRange, bLightLevel, FALSE);
	}
	else
	{
		INT16 moda = GetToHitBonus(pInHand, iRange, bLightLevel, stance == ANIM_PRONE && iRange > MIN_PRONE_RANGE);
		INT16 modb = GetToHitBonus(pInHand, iRange, bLightLevel, gAnimControl[pSoldier->animationPlayback().state()].ubEndHeight == ANIM_PRONE && iRange > MIN_PRONE_RANGE);
		iChance += (INT32)((gGameExternalOptions.ubProneModifierPercentage * moda + (100 - gGameExternalOptions.ubProneModifierPercentage) * modb) / 100);
	}

	/////////////////////////////////////////////////////////////////////////////////////
	
	/////////////////////////////////////////////////////////////////////////////////////
	// Suppression modifiers
	if ( gGameExternalOptions.ubAimPenaltyPerTargetShock > 0 )
	{
		if (pTarget != NULL)
		{
			if (pTarget->suppression().shock() )
			{
				if (gAnimControl[ pTarget->animationPlayback().state() ].ubHeight == ANIM_PRONE)
				{
					ubCoweringDivisor = gGameExternalOptions.ubCoweringPenaltyDivisorProne;

					sCoweringPenalty = (pTarget->suppression().shock() * AIM_PENALTY_PER_TARGET_SHOCK);
					sCoweringPenalty = sCoweringPenalty / ubCoweringDivisor;
					sCoweringPenalty = (sCoweringPenalty * __min(iSightRange,MIN_RANGE_FOR_FULL_COWER)) / MIN_RANGE_FOR_FULL_COWER;

					if (gGameExternalOptions.usMaxTargetCoweringPenalty > 0)
					{
						if ( sCoweringPenalty > gGameExternalOptions.usMaxTargetCoweringPenalty )
							sCoweringPenalty = gGameExternalOptions.usMaxTargetCoweringPenalty;
					}
					if ( sCoweringPenalty < 1 )
						sCoweringPenalty = 1;

					iChance -= sCoweringPenalty;
				}
				else if (gAnimControl[ pTarget->animationPlayback().state() ].ubHeight == ANIM_CROUCH)
				{
					switch ( ubAimPos )
					{
						case AIM_SHOT_HEAD:
							ubCoweringDivisor = gGameExternalOptions.ubCoweringPenaltyDivisorCrouchedHead;
							break;
						case AIM_SHOT_TORSO:
						case AIM_SHOT_RANDOM:
						case AIM_SHOT_GLAND:
							ubCoweringDivisor = gGameExternalOptions.ubCoweringPenaltyDivisorCrouchedTorso;
							break;
						case AIM_SHOT_LEGS:
							ubCoweringDivisor = gGameExternalOptions.ubCoweringPenaltyDivisorCrouchedLegs;
							break;
					}

					sCoweringPenalty = (pTarget->suppression().shock() * AIM_PENALTY_PER_TARGET_SHOCK);
					sCoweringPenalty = sCoweringPenalty / ubCoweringDivisor;
					sCoweringPenalty = (sCoweringPenalty * __min(iSightRange,MIN_RANGE_FOR_FULL_COWER)) / MIN_RANGE_FOR_FULL_COWER;

					if (gGameExternalOptions.usMaxTargetCoweringPenalty > 0)
					{
						if ( sCoweringPenalty > gGameExternalOptions.usMaxTargetCoweringPenalty )
							sCoweringPenalty = gGameExternalOptions.usMaxTargetCoweringPenalty;
					}
					if ( sCoweringPenalty < 1 )
						sCoweringPenalty = 1;

					// HEADROCK HAM B2.8.1: Added formula to make sure that cowering target penalties
					// are not given when on the roof.

					if (pSoldier->position().level() == pTarget->position().level() && pSoldier->position().level() > 0)
						sCoweringPenalty = 0; // No cowering penalties when both are on the roof!
					else if (pSoldier->position().level() < pTarget->position().level() && gAnimControl[ pTarget->animationPlayback().state() ].ubHeight == ANIM_PRONE)
						sCoweringPenalty *= 2; // Much harder to shoot at anyone cowering above you.
					else if (pSoldier->position().level() > pTarget->position().level())
						sCoweringPenalty /= 2; // Much easier to shoot at cowerers below you.
					iChance -= sCoweringPenalty;
				}
			}
		}
	}
	/////////////////////////////////////////////////////////////////////////////////////
	
	/////////////////////////////////////////////////////////////////////////////////////
	// Max range modifier.  This needs to be here, near the end of the function to
	// guarantee that the max range penalty is properly calculated.
	/////////////////////////////////////////////////////////////////////////////////////
	if ( iRange > iMaxRange )
	{
		// a bullet WILL travel that far if not blocked, but it's NOT accurate,
		// because beyond maximum range, the bullet drops rapidly

		// This won't cause the bullet to be off to the left or right, only make it
		// drop in flight.
		//iChance /= 2; //ddd
		iChance = (INT32)(iChance / gGameExternalOptions.fOutOfGunRangeOrSight);
	}
	/////////////////////////////////////////////////////////////////////////////////////

	/////////////////////////////////////////////////////////////////////////////////////
	// Adjust for Max and Min values
	// HEADROCK: (HAM) Altered so called "Defined Limits" to accept external arguments.
	// The divisor argument only works when the minimum is set to 0. It has a chance of 1 in X to
	// bump the minimum back to 1, where X = the Divisor value. So a divisor value of 50 gives a 1/50
	// chance of getting some actual chance to hit despite the 0 minimum. The overall total would then
	// be an effective CTH of only 1/5000 (50 chances to get a 1 out of 100 CTH, hehehe)
	if (iChance <= gGameExternalOptions.ubMinimumCTH)
	{
		if ( ARMED_VEHICLE( pSoldier ) || ENEMYROBOT( pSoldier ) )
		{
			// allow absolute minimums
			iChance = 0;
		}
		else
		{
			iChance = gGameExternalOptions.ubMinimumCTH;
			if ( gGameExternalOptions.ubMinimumCTH == 0 )
			{
				if ( PreRandom( gGameExternalOptions.usMinimumCTHDivisor ) == (gGameExternalOptions.usMinimumCTHDivisor - 1) && fCalculateCTHDuringGunfire == TRUE )//dnl ch58 271009 Any Random function must not be used during calculation, only allow when you actually FireGun because AI became confused and sometimes do nothing
				{
					iChance = 1;
				}
			}
		}
	}
	else
	{
		// HEADROCK (HAM): Externalized maximum to JA2_OPTIONS.INI
		// if (iChance > MAXCHANCETOHIT)
		// iChance = MAXCHANCETOHIT;

		// Flugente: backgrounds
		iChance =  min(iChance, min(100, gGameExternalOptions.ubMaximumCTH + (UINT8)(TacticalActorModifiers::backgroundValue(*pSoldier, BG_PERC_CTH_MAX))) );
	}
	/////////////////////////////////////////////////////////////////////////////////////
	
   DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("CalcChanceToHitGun: ichance = %d",iChance));
   return (iChance);
}

UINT32 AICalcChanceToHitGun(TacticalActor *pSoldier, INT32 sGridNo, INT16 ubAimTime, UINT8 ubAimPos, INT8 bTargetLevel, UINT16 usAnimState)//dnl ch59 180813
{
	INT8 bTrueLevel;//dnl ch59 180813 if target is above ground CalcChanceToHitGun will return 0 because pSoldier->targeting().level() contains some old values from previous target which was on ground level
	UINT16 usTrueState;
	UINT32 uiChance;

	// same as CCTHG but fakes the attacker always standing
	usTrueState = pSoldier->animationPlayback().state();
	bTrueLevel = pSoldier->targeting().level();

	pSoldier->targeting().level() = bTargetLevel;
	pSoldier->animationPlayback().state() = usAnimState;
	if(Item[pSoldier->attackSelection().weapon()].usItemClass & IC_THROWING_KNIFE)//dnl ch70 160913
	{
		uiChance = CalcThrownChanceToHit(pSoldier, sGridNo, ubAimTime, ubAimPos);
	}
	else
	{
		uiChance = CalcChanceToHitGun(pSoldier, sGridNo, ubAimTime, ubAimPos);
	}
	pSoldier->animationPlayback().state() = usTrueState;
	pSoldier->targeting().level() = bTrueLevel;

	if(UsingNewCTHSystem() && !(Item[pSoldier->attackSelection().weapon()].usItemClass & IC_THROWING_KNIFE))//dnl ch70 160913
	{
		////////////////////////////////////////////////////////////////////////////////////
		// HEADROCK HAM 4: NCTH calculation
		//
		// In the new CTH system, the value returned by CalcChanceToHitGun is not an actual
		// chance to hit the target. In fact, it is simply a measure of how well the gun is
		// aimed. To get a good idea of whether or not a shot is likely to hit the target,
		// we need to take other factors into consideration.

		// distance to target
		FLOAT d2DDistance = (FLOAT) PythSpacesAway( pSoldier->position().gridNo(), sGridNo ) * (FLOAT) CELL_X_SIZE;

		// magnification (1.0 or higher if scope is used)
		FLOAT dMagFactor = CalcMagFactor( pSoldier, &(pSoldier->inventory()[pSoldier->attackSelection().hand()]), d2DDistance, sGridNo, (UINT8)ubAimTime );

		// basic aperture that is equal for everyone
		FLOAT dBasicAperture = CalcBasicAperture( );

		// silversurfer: New functionality for iron sights - There have been many complaints that iron sights lose their usefulness
		// very fast the farther the target is away. Setting IRON_SIGHT_PERFORMANCE_BONUS too high makes them overly powerful at
		// close range. This experimental formula implements a curve that lowers dBasicAperture the farther the target is away.
		// At 1 tile distance iBasicAperture will be the same as before. That's the common start.
		if ( gGameCTHConstants.IRON_SIGHTS_MAX_APERTURE_USE_GRADIENT && dMagFactor <= 1.0 && !TacticalActorWeaponHandling::isValidAlternativeFireMode(*pSoldier,  ubAimTime, sGridNo ) )

			dBasicAperture = dBasicAperture * ( 1 / sqrt( d2DDistance / FLOAT(CELL_X_SIZE) ) / gGameCTHConstants.IRON_SIGHTS_MAX_APERTURE_MODIFIER
						+ (gGameCTHConstants.IRON_SIGHTS_MAX_APERTURE_MODIFIER - 1) / gGameCTHConstants.IRON_SIGHTS_MAX_APERTURE_MODIFIER );

		// iron sights can get a percentage bonus to make them overall better but only when not shooting from hip
		if ( dMagFactor <= 1.0 && !TacticalActorWeaponHandling::isValidAlternativeFireMode(*pSoldier,  ubAimTime, sGridNo ) )

			dBasicAperture = dBasicAperture * (FLOAT)( (100 - gGameCTHConstants.IRON_SIGHT_PERFORMANCE_BONUS) / 100);

		// laser pointers can provide a percentage bonus to base aperture
		INT16 sLaserRange = GetBestLaserRange( &(pSoldier->inventory()[pSoldier->attackSelection().hand()]) );
		if (sLaserRange > 0 
			&& ( gGameCTHConstants.LASER_PERFORMANCE_BONUS_HIP + gGameCTHConstants.LASER_PERFORMANCE_BONUS_IRON + gGameCTHConstants.LASER_PERFORMANCE_BONUS_SCOPE != 0))
		{
			INT8 bLightLevel = LightTrueLevel(sGridNo, bTargetLevel);
			INT32 iMaxLaserRange = ( sLaserRange*( 2*bLightLevel + 3*NORMAL_LIGHTLEVEL_NIGHT - 5*NORMAL_LIGHTLEVEL_DAY ) ) / ( 2 * ( NORMAL_LIGHTLEVEL_NIGHT - NORMAL_LIGHTLEVEL_DAY ) );

			// laser only has effect when in range
			if ( iMaxLaserRange > d2DDistance )
			{
				FLOAT fLaserBonus = 0;
				// which bonus do we want to apply?
				if ( TacticalActorWeaponHandling::isValidAlternativeFireMode(*pSoldier,  ubAimTime, sGridNo ) )
					// shooting from hip
					fLaserBonus = gGameCTHConstants.LASER_PERFORMANCE_BONUS_HIP;
				else if ( dMagFactor <= 1.0 )
					// using iron sights or other 1x sights
					fLaserBonus = gGameCTHConstants.LASER_PERFORMANCE_BONUS_IRON;
				else
					// must be using a scope
					fLaserBonus = gGameCTHConstants.LASER_PERFORMANCE_BONUS_SCOPE;

				// light level influences how easy it is to spot the laser dot on the target
				FLOAT fBrightnessModifier = (FLOAT)(bLightLevel) / (FLOAT)(NORMAL_LIGHTLEVEL_NIGHT);

				// laser fully efficient
				if ( sLaserRange > d2DDistance )
					// apply full bonus
					dBasicAperture = dBasicAperture * (FLOAT)( (100 - (fLaserBonus * fBrightnessModifier)) / 100);
				else
				{
					// beyond BestLaserRange laser bonus drops linearly to 0
					FLOAT fEffectiveLaserRatio = (FLOAT)(iMaxLaserRange - d2DDistance) / (FLOAT)(iMaxLaserRange - sLaserRange);
					// apply partial bonus
					dBasicAperture = dBasicAperture * (FLOAT)( (100 - (fLaserBonus * fBrightnessModifier * fEffectiveLaserRatio)) / 100);
				}
			}
		}

		// aperture at target distance without magnification
		FLOAT dAperture = dBasicAperture * (d2DDistance / gGameCTHConstants.NORMAL_SHOOTING_DISTANCE);

		// Get effective mag factor for this shooter. This represents his ability to use scopes.
		FLOAT fEffectiveMagFactor = CalcEffectiveMagFactor( pSoldier, dMagFactor );
		// modify aperture with magnification
		dAperture = dAperture / fEffectiveMagFactor;

		// real aperture for shooter based on CTH calculation
		dAperture = dAperture * ( 100 - uiChance ) / 100.0f;

		if(dAperture > 0)
		{
			// silversurfer: This cannot be correct. An aperture of 10 already gives a very good chance to hit. If we take this value and
			// calculate the target area it's PI * 10 * 10 which results in ~300 (rounded down) and not 28.26. This low number was the reason why AI
			// was so reluctant to fire their weapons from farther away. It just never got any useful uiChance.
			//FLOAT dTargetArea = 28.26f; // Calculated area of a target given known human body size.
			FLOAT dTargetArea = 300.0f; // new definition

			// Aiming at the head is much harder. Assume aperture 5 for this.
			if ( ubAimPos == AIM_SHOT_HEAD )
				dTargetArea = 80.0f;

			FLOAT dApertureArea = (FLOAT)(PI * (dAperture * dAperture));

			uiChance = (UINT32)__min(100, (dTargetArea / dApertureArea) * 100);
		}
		else
		{
			uiChance = 100;
		}

		// Flugente: check for underbarrel weapons and use that object if necessary
		OBJECTTYPE* pObjAttHand = TacticalActorEquipment::usedWeapon(*pSoldier, &(pSoldier->inventory()[pSoldier->attackSelection().hand()]) );
		FLOAT dGunRange = (FLOAT)(GunRange(pObjAttHand, pSoldier));

		FLOAT dMaxGunRange = dGunRange * gGameCTHConstants.MAX_EFFECTIVE_RANGE_MULTIPLIER;
		if ( dMaxGunRange < d2DDistance)
		{
			uiChance = 1;	// sevenfm: set min CTH to 1% for AI
		}
		else if ( dGunRange < d2DDistance)
		{
			FLOAT dChance = (FLOAT)uiChance;
			FLOAT dMaxChanceReduction = (dChance * gGameCTHConstants.MAX_EFFECTIVE_RANGE_REDUCTION);
			if (gGameCTHConstants.MAX_EFFECTIVE_USE_GRADIENT)
			{
				// Just outside range. Reduce considerably!
				uiChance = min(uiChance, (UINT32)(dChance - (dMaxChanceReduction * ((d2DDistance - dGunRange) / (dMaxGunRange - dGunRange)))));
			}
			else
			{
				uiChance = (UINT32)(dChance - dMaxChanceReduction);
			}
		}

		// sevenfm: take into account target facing
		TacticalActor* pTarget = SimpleFindSoldier(sGridNo, bTargetLevel);

		if (pTarget &&
			gGameCTHConstants.SIDE_FACING_DIVISOR <= 1.0f &&
			(IS_MERC_BODY_TYPE(pTarget) || IS_CIV_BODY_TYPE(pTarget)) &&
			gAnimControl[pTarget->animationPlayback().state()].ubEndHeight > ANIM_PRONE &&
			pSoldier->attackSelection().shotLocation() != AIM_SHOT_HEAD &&
			pSoldier->position().direction() != pTarget->position().direction() &&
			pSoldier->position().direction() != gOppositeDirection[pTarget->position().direction()])
		{
			FLOAT iDivisor = 1.0f;

			if (pSoldier->position().direction() == gOneCDirection[pTarget->position().direction()] ||
				pSoldier->position().direction() == gOneCCDirection[pTarget->position().direction()] ||
				pSoldier->position().direction() == gOneCDirection[gOppositeDirection[pTarget->position().direction()]] ||
				pSoldier->position().direction() == gOneCCDirection[gOppositeDirection[pTarget->position().direction()]] ||
				gAnimControl[pTarget->animationPlayback().state()].ubEndHeight == ANIM_CROUCH)
			{
				iDivisor = 1.5f;
			}
			else if (pSoldier->position().direction() == gTwoCDirection[pTarget->position().direction()] ||
				pSoldier->position().direction() == gTwoCCDirection[gOppositeDirection[pTarget->position().direction()]])
			{
				iDivisor = 2.0f;
			}

			uiChance = (UINT32)(uiChance / iDivisor);
		}
	}

	if (gGameExternalOptions.fAIExtraSuppression)
	{
		// sevenfm: always min 1% for AI to shoot
		return max(1, uiChance);
	}
	else
	{
		return uiChance;
	}
}

INT32 CalcBodyImpactReduction( UINT8 ubAmmoType, UINT8 ubHitLocation )
{
	// calculate how much bullets are slowed by passing through someone
	INT32 iReduction = BodyImpactReduction[ubHitLocation];

	iReduction = (INT32)(iReduction * AmmoTypes[ubAmmoType].armourImpactReductionMultiplier / max(1,AmmoTypes[ubAmmoType].armourImpactReductionDivisor));
	return( iReduction );
}

INT32 ArmourProtection( TacticalActor * pTarget, UINT16 ubArmourType, INT16 * pbStatus, INT32 iImpact, UINT8 ubAmmoType, BOOLEAN *plateHit)
{
	INT32		iProtection, iAppliedProtection, iFailure, iCoverage;

	iProtection = Armour[ ubArmourType ].ubProtection;
	iCoverage = Armour [ ubArmourType ].ubCoverage;
	if ( *plateHit ) iCoverage = 100;

	if ( !(AM_A_ROBOT( pTarget ) || ENEMYROBOT( pTarget )) )
	{
		// check for the bullet missing armor due to coverage
		iFailure = PreRandom( 100 ) + 1 - iCoverage;
		if (iFailure > 0 )
		{
			if (Armour[ ubArmourType ].ubArmourClass == ARMOURCLASS_VEST && !AmmoTypes[ubAmmoType].ignoreArmour)
			{
			 	return ( iImpact/2 );
			}
			else return ( 0 );
		}
		// check for the bullet hitting a weak spot in the armour
		iFailure = PreRandom( 100 ) + 1 - *pbStatus;
		if (iFailure > 0)
		{
			iProtection -= iFailure;
			if (iProtection < 0)
			{
				if (Armour[ ubArmourType ].ubArmourClass == ARMOURCLASS_PLATE ) *plateHit=true;
				return( 0 );
			}
		}
	}

	// adjust protection of armour due to different ammo types
	iProtection = (INT32)(iProtection * AmmoTypes[ubAmmoType].armourImpactReductionMultiplier / max(1,AmmoTypes[ubAmmoType].armourImpactReductionDivisor) );


	// figure out how much of the armour's protection value is necessary
	// in defending against this bullet
	if (iProtection > iImpact )
	{
		iAppliedProtection = iImpact;
	}
	else
	{
		// applied protection is the full strength of the armour, before AP/HP changes
		iAppliedProtection = Armour[ ubArmourType ].ubProtection;
	}

	// reduce armour condition

	if ( AmmoTypes[ubAmmoType].acidic )
	{
		// creature spit damages armour a lot! an extra 3x for a total of 4x normal
		*pbStatus -= 3 * (iAppliedProtection * Armour[ubArmourType].ubDegradePercent) / 100;

		// reduce amount of protection from armour
		iProtection /= 2;
	}
	else if ( AmmoTypes[ubAmmoType].ignoreArmour )
	{
		// knives and darts damage armour but are not stopped by kevlar
		if ( Armour[ ubArmourType ].ubArmourClass == ARMOURCLASS_VEST || Armour[ ubArmourType ].ubArmourClass == ARMOURCLASS_LEGGINGS )
		{
			iProtection = 0;
		}
	}

	if ( !(AM_A_ROBOT( pTarget ) || ENEMYROBOT( pTarget )) )
	{
		*pbStatus -= (iAppliedProtection * Armour[ubArmourType].ubDegradePercent) / 100;
	}

	// return armour protection
	if (Armour[ ubArmourType ].ubArmourClass == ARMOURCLASS_PLATE ) *plateHit=true;
	return( iProtection );
}


INT32 TotalArmourProtection( TacticalActor * pTarget, UINT8 ubHitLocation, INT32 iImpact, UINT8 ubAmmoType, BOOLEAN fConsiderFlak )
{
	INT32					iTotalProtection = 0, iSlot;
	OBJECTTYPE *	pArmour;
	BOOLEAN					plateHit = false;

	if (pTarget->status().flags() & SOLDIER_VEHICLE)
	{
		INT16 bDummyStatus = 100;
		BOOLEAN dummyCoverage = true;

		//bDummyStatus = pVehicleList[ pTarget->vehicleState().tacticalVehicleId() ].sExternalArmorLocationsStatus[ ubHitLocation ];

		iTotalProtection += ArmourProtection( pTarget, (UINT8) pVehicleList[ pTarget->vehicleState().tacticalVehicleId() ].sArmourType, &bDummyStatus, iImpact, ubAmmoType, &dummyCoverage );
		
		//pVehicleList[ pTarget->vehicleState().tacticalVehicleId() ].sExternalArmorLocationsStatus[ ubHitLocation ] = bDummyStatus;
	}
	else
	{
		switch( ubHitLocation )
		{
			case AIM_SHOT_GLAND:
				// creature hit in the glands!!! no armour there!
				return( 0 );
			case AIM_SHOT_HEAD:
				iSlot = HELMETPOS;
				break;
			case AIM_SHOT_LEGS:
				iSlot = LEGPOS;
				break;
			case AIM_SHOT_TORSO:
			default:
				iSlot = VESTPOS;
				break;
		}

		//zwwooooo - IoV: It can plates for the LBE bulletproof. Like CRIAS, MBSS, HSGI WASATCH...
		OBJECTTYPE *	pVestPack;
		pVestPack = &(pTarget->inventory()[VESTPOCKPOS]);
		if (iSlot == VESTPOS && pVestPack->exists() == true)
		{
			for (attachmentList::iterator iter = (*pVestPack)[0]->attachments.begin(); iter != (*pVestPack)[0]->attachments.end(); ++iter) {
				if (Item[iter->usItem].usItemClass == IC_ARMOUR && (*iter)[0]->data.objectStatus > 0 )
				{
					INT32 protection = ArmourProtection( pTarget, Item[iter->usItem].ubClassIndex, &((*iter)[0]->data.objectStatus), iImpact, ubAmmoType, &plateHit );

					if ( fConsiderFlak && ItemIsFlakJacket(iter->usItem) )
					{
						// increase value for flak jackets!
						protection *= 3;
					}

					iTotalProtection += protection;

					if ( (*iter)[0]->data.objectStatus < USABLE )
					{
						pVestPack->RemoveAttachment(&(*iter));
						DirtyMercPanelInterface( pTarget, DIRTYLEVEL2 );
						if ( pTarget->roster().team() == gbPlayerNum )
						{
							ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, gzLateLocalizedString[61], pTarget->identity().name() );
						}
					}
					break;
				}
			}
		}
				
		if ( iImpact > iTotalProtection )
		{
			pArmour = &(pTarget->inventory()[ iSlot ]);
			if (pArmour->exists() == true)
			{
				for (attachmentList::iterator iter = (*pArmour)[0]->attachments.begin(); iter != (*pArmour)[0]->attachments.end(); ++iter) {
					if (Item[iter->usItem].usItemClass == IC_ARMOUR && (*iter)[0]->data.objectStatus > 0 && iter->exists())
					{
						// bullet got through jacket; apply ceramic plate armour
						INT32 protection = ArmourProtection( pTarget, Item[iter->usItem].ubClassIndex, &((*iter)[0]->data.objectStatus), iImpact, ubAmmoType, &plateHit );

						if ( fConsiderFlak && ItemIsFlakJacket(iter->usItem) )
						{
							// increase value for flak jackets!
							protection *= 3;
						}

						iTotalProtection += protection;

						if ( (*iter)[0]->data.objectStatus < USABLE )
						{
							// destroy plates!
							pArmour->RemoveAttachment(&(*iter));
							DirtyMercPanelInterface( pTarget, DIRTYLEVEL2 );

							if ( pTarget->roster().team() == gbPlayerNum )
							{
								// report plates destroyed!
								ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, gzLateLocalizedString[61], pTarget->identity().name() );
							}
						}
						break;//original code only used the first ceramic plate
					}
				}

				// if the plate didn't stop the bullet...
				if ( iImpact > iTotalProtection )
				{
					INT32 protection = ArmourProtection( pTarget, Item[pArmour->usItem].ubClassIndex, &((*pArmour)[0]->data.objectStatus), iImpact, ubAmmoType, &plateHit );

					if ( fConsiderFlak && ItemIsFlakJacket(pArmour->usItem) )
					{
						// increase value for flak jackets!
						protection *= 3;
					}

					iTotalProtection += protection;

					if ( (*pArmour)[0]->data.objectStatus < USABLE )
					{
						//Madd: put any attachments that someone might have added to the armour in the merc's inventory
						for (attachmentList::iterator iter = (*pArmour)[0]->attachments.begin(); iter != (*pArmour)[0]->attachments.end(); ++iter) {
							if ( !AutoPlaceObject( pTarget, &(*iter), FALSE ) && iter->exists())
							{   // put it on the ground
								AddItemToPool( pTarget->position().gridNo(), &(*iter), 1, pTarget->position().level(), 0 , -1 );
							}
						}

						DeleteObj( pArmour );//takes care of attachments, no need to remove() or erase()
						DirtyMercPanelInterface( pTarget, DIRTYLEVEL2 );
					}
				}
			}
		}
	}

	return( iTotalProtection );
}

// HEADROCK HAM 5: Added argument the bullet!
INT32 BulletImpact( TacticalActor *pFirer, BULLET *pBullet, TacticalActor * pTarget, UINT8 ubHitLocation, INT32 iOrigImpact, INT16 sHitBy, UINT8 * pubSpecial )
{
	UINT16 usAttackingWeapon = 0;
	INT32 sOrigGridNo = 0;
	BOOLEAN fFragment = FALSE;
	INT32 iTotalArmourProtection=0;
	UINT16 ammoitem = NOTHING;

	if (pBullet == NULL && pFirer )
	{
		usAttackingWeapon = pFirer->inventory()[pFirer->attackSelection().hand()][0]->data.gun.ubGunAmmoType;
		sOrigGridNo = pFirer->position().gridNo();

		ammoitem = pFirer->inventory()[pFirer->attackSelection().hand()][0]->data.gun.usGunAmmoItem;
	}
	else
	{
		usAttackingWeapon = pBullet->fromItem;
		sOrigGridNo = pBullet->sOrigGridNo;
		fFragment = pBullet->fFragment;
	}

	INT32					iImpact, iFluke, iBonus, iImpactForCrits = 0;
	INT8					bStatLoss = 0;
	UINT8					ubAmmoType;

	if ( TacticalActorConditions::isZombie(*pTarget) )
	{
		// if bullet does not hits anything other than the head, it doesn't do any damage
		if ( gGameExternalOptions.fZombieOnlyHeadshotsWork && ubHitLocation != AIM_SHOT_HEAD )
			return 0;

		// set a flag if this was a headshot, unset if it wasn't. Thus we can determine if this was a headshot kill (only if life > 0, ignore if already dead)
		if ( gGameExternalOptions.fZombieOnlyHeadShotsPermanentlyKill && pTarget->vitals().health() > 0 )
		{
			if ( ubHitLocation == AIM_SHOT_HEAD  )
				pTarget->featureFlags().primaryFlags() |= SOLDIER_HEADSHOT;
			else
				pTarget->featureFlags().primaryFlags() &= ~SOLDIER_HEADSHOT;
		}
	}

	// NOTE: reduction of bullet impact due to range and obstacles is handled
	// in MoveBullet.

	// Set a few things up:
	if ( Item[ usAttackingWeapon ].usItemClass == IC_THROWING_KNIFE )
	{
		ubAmmoType = AMMO_KNIFE;
	}
	// HEADROCK HAM 5: Added provisions for fragments, which are not fired from the weapon in your hand.
	else if ( !fFragment && pFirer )
	{
		// Flugente: check for underbarrel weapons and use that object if necessary
		OBJECTTYPE* pObj = TacticalActorEquipment::usedWeapon(*pFirer, &pFirer->inventory()[pFirer->attackSelection().hand()] );
		ubAmmoType = (*pObj)[0]->data.gun.ubGunAmmoType;

		ammoitem = (*pObj)[0]->data.gun.usGunAmmoItem;
	}
	else
	{
		ubAmmoType = Explosive[Item[usAttackingWeapon].ubClassIndex].ubFragType;
	}

	// Flugente: ammotype can alter the damage dealt
	FLOAT damagefactor = AmmoTypes[ubAmmoType].dDamageModifierLife;

	if ( TacticalActorConditions::isZombie(*pTarget) )
	{
		damagefactor *= AmmoTypes[ubAmmoType].dDamageModifierZombie;
	}
	else if ( pTarget->status().flags() & SOLDIER_VEHICLE || pTarget->status().flags() & SOLDIER_ROBOT )
	{
		if ( COMBAT_JEEP( pTarget ) || AM_A_ROBOT( pTarget ) || ENEMYROBOT( pTarget ))
		{
			damagefactor *= AmmoTypes[ubAmmoType].dDamageModifierArmouredVehicle;
		}
		else if ( TANK( pTarget ) )
		{
			damagefactor *= AmmoTypes[ubAmmoType].dDamageModifierTank;
		}
		else
		{
			damagefactor *= AmmoTypes[ubAmmoType].dDamageModifierCivilianVehicle;
		}
	}

	// robot plating damage resistance
	if (AM_A_ROBOT(pTarget))
	{
		FLOAT robotDamageReduction = Item[pTarget->inventory()[ROBOT_CHASSIS_SLOT].usItem].fRobotDamageReductionModifier;
		if (robotDamageReduction > 0.0f && robotDamageReduction < 1.0f)
		{
			// apply damage reduction, then degrade armour plate based on original damage
			damagefactor *= Item[pTarget->inventory()[ROBOT_CHASSIS_SLOT].usItem].fRobotDamageReductionModifier;
			OBJECTTYPE* pRobotPlate = &(pTarget->inventory()[ROBOT_CHASSIS_SLOT]);
			(*pRobotPlate)[0]->data.objectStatus -= max(1, iOrigImpact/12);
			if((*pRobotPlate)[0]->data.objectStatus <= 0)
			{
				ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, szRobotText[ROBOT_TEXT_PLATE_DESTROYED]);
				pRobotPlate->RemoveObjectsFromStack(1);
			}
		}
	}

	iOrigImpact = iOrigImpact * damagefactor;
		
	// plus/minus up to 25% due to "random" factors (major organs hit or missed,
	// lucky lighter in breast pocket, divine intervention on behalf of "Rev"...)
	iFluke = PreRandom(51) - 25;		// gives (0 to 50 -25)->-25% to +25%
	//NumMessage("Fluke = ",fluke);

	// up to 50% extra impact for making particularly accurate successful shots
	iBonus = sHitBy / 2;
	//NumMessage("Bonus = ",bonus);	

	iOrigImpact = iOrigImpact * (100 + iFluke + iBonus) / 100;

	// at very long ranges (1.5x maxRange and beyond) impact could go negative
	if (iOrigImpact < 1)
	{
		iOrigImpact = 1;		// raise impact to a minimum of 1 for any hit
	}

	// adjust for HE rounds
	if ( AmmoTypes[ubAmmoType].highExplosive )
	{
//		iOrigImpact = AMMO_DAMAGE_ADJUSTMENT_HE( iOrigImpact );
		iOrigImpact = (INT32)(iOrigImpact * AmmoTypes[ubAmmoType].beforeArmourDamageMultiplier / max(1,AmmoTypes[ubAmmoType].beforeArmourDamageDivisor) );

		if ( TANK( pTarget ) )
		{
			// HEAT round on tank, divide by 3 for damage
			iOrigImpact /= 2;
		}
	}

	// sevenfm: store original impact
	pTarget->runtime().combatFeedback.lastBulletImpact += iOrigImpact;

	if (pubSpecial && (*pubSpecial == FIRE_WEAPON_BLINDED_BY_SPIT_SPECIAL || *pubSpecial == FIRE_WEAPON_BLINDED_SPECIAL) )
	{
		iImpact = iOrigImpact;
	}
	else
	{
		iTotalArmourProtection = TotalArmourProtection( pTarget, ubHitLocation, iOrigImpact, ubAmmoType, (pBullet && pBullet->fFragment) );
		iImpact = iOrigImpact - iTotalArmourProtection;
		
		// sevenfm: store armour protection
		pTarget->runtime().combatFeedback.lastArmourProtection += iTotalArmourProtection;
	}

	// calc minimum damage
	if ( AmmoTypes[ubAmmoType].zeroMinimumDamage )
	{
		if (iImpact < 0)
		{
			iImpact = 0;
		}
	}
	else
	{
		if (iImpact < ((iOrigImpact + 5) / 10) )
		{
			iImpact = (iOrigImpact + 5) / 10;
		}

		if ( (AmmoTypes[ubAmmoType].numberOfBullets > 1 ) && (pTarget->combatResult().pelletsHitBy() > 0) )
		{
			iImpact += (pTarget->combatResult().pelletsHitBy() - 1)  / 2;
		}
	}

	if (gfNextShotKills)
	{
		// big time cheat key effect!
		iImpact = 100;
		gfNextShotKills = FALSE;
	}

	// Flugente: if this is cryo ammo, freeze target.
	if ( !ARMED_VEHICLE( pTarget ) && !(pTarget->status().flags() & SOLDIER_VEHICLE) && AmmoTypes[ubAmmoType].ammoflag & AMMO_CRYO )
	{
		pTarget->skillState().cooldown(SOLDIER_COOLDOWN_CRYO) += 2;

		ShutupaYoFace( pTarget->renderBindings().faceIndex() );
	}
			
	if ( iImpact > 0 && !ARMED_VEHICLE( pTarget ) && !ENEMYROBOT( pTarget ) )
	{
		// Flugente: any bullet can have drug effects it set so in the magazine item
		if ( ammoitem != NOTHING )
		{
			ApplyDrugs_New( pTarget, ammoitem, 100 );
		}
				
		if ( AmmoTypes[ubAmmoType].dart && sHitBy > 20 )
		{
			if (pubSpecial)
			{
				*pubSpecial = FIRE_WEAPON_SLEEP_DART_SPECIAL;
			}

			return( iImpact );
		}

		iImpact = (INT32)(iImpact * AmmoTypes[ubAmmoType].afterArmourDamageMultiplier / max(1,AmmoTypes[ubAmmoType].afterArmourDamageDivisor) ) ;
		//if (ubAmmoType == AMMO_HP)
		//{ // good solid hit with a hollow-point bullet, which got through armour!
		//	iImpact = AMMO_DAMAGE_ADJUSTMENT_HP( iImpact );
		//}

		////////////////////////////////////////////////////////////////////////////////////
		if ( gGameOptions.fNewTraitSystem && pFirer ) // new traits bonuses - SANDRO
		{
			// Throwing skill increases damage of knives here
			if ( (ubAmmoType == AMMO_KNIFE) && HAS_SKILL_TRAIT( pFirer, THROWING_NT ))
			{
				iImpact += (INT32)(iImpact * (gSkillTraitValues.ubTHBladesDamageBonus + (gSkillTraitValues.ubTHBladesDamageBonusPerClick * pFirer->aiPlanning().aimTime()))/100);
			}
	
			// Sniper trait adds bonus damage per aim click
			if (HAS_SKILL_TRAIT( pFirer, SNIPER_NT ) && (pFirer->aiPlanning().aimTime() >= gSkillTraitValues.ubSNDamageBonusFromNumClicks) && !fFragment)
			{	
				iImpact += (INT32)(iImpact * (pFirer->aiPlanning().aimTime() - gSkillTraitValues.ubSNDamageBonusFromNumClicks + 1) * gSkillTraitValues.ubSNDamageBonusPerClick * NUM_SKILL_TRAITS( pFirer, SNIPER_NT ))/100; // +5% per trait
			}
		}
				
		// Flugente: moved the damage calculation into a separate function
		BOOLEAN autoresolve = IsAutoResolveActive();	
		// HEADROCK HAM 5.1: Oh sandro, you rendered zerominimumdamage moot...
		if ( AmmoTypes[ubAmmoType].zeroMinimumDamage )
		{
			iImpact = __max( 0, (INT32)(iImpact * (100 - TacticalActorModifiers::damageResistance(*pTarget, autoresolve, false)) / 100 ) );
		}
		else
		{
			iImpact = __max( 1, (INT32)(iImpact * (100 - TacticalActorModifiers::damageResistance(*pTarget, autoresolve, false)) / 100 ) );
		}


		AdjustImpactByHitLocation( iImpact, ubHitLocation, &iImpact, &iImpactForCrits );

		UINT8 ubDistMessy = Weapon[ usAttackingWeapon ].maxdistformessydeath;
		// modify by ini values
		if ( Item[ usAttackingWeapon ].usItemClass == IC_GUN )
			ubDistMessy *= gItemSettings.fDistMessyModifierGun[ Weapon[ usAttackingWeapon ].ubWeaponType ];

		switch( ubHitLocation )
		{
			case AIM_SHOT_HEAD:
				// is the blow deadly enough for an instant kill?
				// HEADROCK HAM 3.6: Reattached "Max Distance For Messy Death" tag from the XML! God knows why it wasn't attached when they MADE THAT TAG.
				//if ( PythSpacesAway( pFirer->sGridNo, pTarget->sGridNo ) <= MAX_DISTANCE_FOR_MESSY_DEATH || (PythSpacesAway( pFirer->sGridNo, pTarget->sGridNo ) <= MAX_BARRETT_DISTANCE_FOR_MESSY_DEATH && pFirer->attackSelection().weapon()  == BARRETT ))
				// HEADROCK HAM 5.1: Using usAttackingWeapon
				if ( PythSpacesAway( sOrigGridNo, pTarget->position().gridNo() ) <= ubDistMessy )
				{
					if (iImpactForCrits > MIN_DAMAGE_FOR_INSTANT_KILL && iImpactForCrits < pTarget->vitals().health())
					{
						// blow to the head is so deadly that it causes instant death;
						// the target has more life than iImpact so we increase it
						if( iImpact < pTarget->vitals().health() ) // Added check here to see the real impact in game if bigger than life - SANDRO
							iImpact = pTarget->vitals().health() + Random( 10 );
						else
							iImpact += Random( 10 );

						iImpactForCrits = iImpact;
					}

					if (pubSpecial)
					{
						// is the blow deadly enough to cause a head explosion?
						if ( iImpactForCrits >= pTarget->vitals().health() )
						{
							if (iImpactForCrits > MIN_DAMAGE_FOR_HEAD_EXPLOSION )
							{
								*pubSpecial = FIRE_WEAPON_HEAD_EXPLODE_SPECIAL;
							}
							else if ( iImpactForCrits > (MIN_DAMAGE_FOR_HEAD_EXPLOSION / 2) && ( PreRandom( MIN_DAMAGE_FOR_HEAD_EXPLOSION / 2 ) < (UINT32)(iImpactForCrits - MIN_DAMAGE_FOR_HEAD_EXPLOSION / 2) ) )
							{
								*pubSpecial = FIRE_WEAPON_HEAD_EXPLODE_SPECIAL;
							}
						}

					}
				}
				break;
			case AIM_SHOT_LEGS:
				// is the damage enough to make us fall over?
				if ( pubSpecial && IS_MERC_BODY_TYPE( pTarget ) && gAnimControl[ pTarget->animationPlayback().state() ].ubEndHeight == ANIM_STAND && !TacticalActorMobility::inWater(*pTarget) )
				{
					if (iImpactForCrits > MIN_DAMAGE_FOR_AUTO_FALL_OVER )
					{
						*pubSpecial = FIRE_WEAPON_LEG_FALLDOWN_SPECIAL;
					}
					// else ramping up chance from 1/2 the automatic value onwards
					else if ( iImpactForCrits > (MIN_DAMAGE_FOR_AUTO_FALL_OVER / 2) && ( PreRandom( MIN_DAMAGE_FOR_AUTO_FALL_OVER / 2 ) < (UINT32)(iImpactForCrits - MIN_DAMAGE_FOR_AUTO_FALL_OVER / 2) ) )
					{
						*pubSpecial = FIRE_WEAPON_LEG_FALLDOWN_SPECIAL;
					}
				}
				break;
			case AIM_SHOT_TORSO:
				// normal damage to torso
				// is the blow deadly enough for an instant kill?
				// since this value is much lower than the others, it only applies at short range...
				// HEADROCK HAM 3.6: Reattached "Max Distance For Messy Death" tag from the XML! God knows why it wasn't attached when they MADE THAT TAG.
				//if ( PythSpacesAway( pFirer->sGridNo, pTarget->sGridNo ) <= MAX_DISTANCE_FOR_MESSY_DEATH || (PythSpacesAway( pFirer->sGridNo, pTarget->sGridNo ) <= MAX_BARRETT_DISTANCE_FOR_MESSY_DEATH && pFirer->attackSelection().weapon()  == BARRETT ))
				// HEADROCK HAM 5.1: Using usAttackingWeapon
				if ( PythSpacesAway( sOrigGridNo, pTarget->position().gridNo() ) <= ubDistMessy )
				{
					if (iImpact > MIN_DAMAGE_FOR_INSTANT_KILL && iImpact < pTarget->vitals().health())
					{
						// blow to the chest is so deadly that it causes instant death;
						// the target has more life than iImpact so we increase it
						if( iImpact < pTarget->vitals().health() ) // Added check here to see the real impact in game if bigger than life - SANDRO
							iImpact = pTarget->vitals().health() + Random( 10 );
						else
							iImpact += Random( 10 );

						iImpactForCrits = iImpact;
					}
					// special thing for hitting chest - allow cumulative damage to count
					else if ( (iImpact + pTarget->combatResult().accumulatedDamage()) > (MIN_DAMAGE_FOR_BLOWN_AWAY + MIN_DAMAGE_FOR_INSTANT_KILL) )
					{
						if( iImpact < pTarget->vitals().health() ) // Added check here to see the real impact in game if bigger than life - SANDRO
							iImpact = pTarget->vitals().health() + Random( 10 );
						else
							iImpact += Random( 10 );

						iImpactForCrits = iImpact;
					}

					// is the blow deadly enough to cause a chest explosion?
					if (pubSpecial)
					{
						if (iImpact > MIN_DAMAGE_FOR_BLOWN_AWAY && iImpact >= pTarget->vitals().health())
						{
							*pubSpecial = FIRE_WEAPON_CHEST_EXPLODE_SPECIAL;
						}
					}
				}
				break;
		}
	}

	if ( AM_A_ROBOT( pTarget ) || ENEMYROBOT( pTarget ) )
	{
		iImpactForCrits = 0;
	}

	// don't do critical hits against people who are gonna die!
	if( !IsAutoResolveActive() )
	{
		if ( AmmoTypes[ubAmmoType].knife && pFirer && pFirer->awareness().opponentKnowledge()[ pTarget->identity().id() ] == SEEN_CURRENTLY && !fFragment )
		{
			// is this a stealth attack?
			if ( pTarget->awareness().opponentKnowledge()[ pFirer->identity().id() ] == NOT_HEARD_OR_SEEN && !CREATURE_OR_BLOODCAT( pTarget )
				&& (ubHitLocation == AIM_SHOT_HEAD || ubHitLocation == AIM_SHOT_TORSO ) && (pTarget->aiBehavior().alertStatus() < STATUS_RED || !gGameExternalOptions.fEnhancedCloseCombatSystem) ) // Added check if enemy is alerted - SANDRO
			{
				// HEADROCK HAM 4: With the original CTH system, the HitBy value represented a randomal margin by
				// which the shooter surpassed his CTH value. Therefore, only a high CTH shot which randomly succeeded
				// by a wide margin could reach values of 80 and above, and even then they were rare.
				// In the new system, HitBy represents a shooter's effort to make his shot more accurate, so shots
				// done with large amounts of aiming and skill would always result in high HitBy values (up to ~70-80%
				// regularly for the average shooting using maximum aiming). This means that high HitBy values are now
				// somewhat more common.
				// With regards to this bit of code, an increase in average HitBy means that its effect on the formula
				// should be lessened a little to maintain the same ratio of instant-deaths as in JA2. However, I am
				// reluctant to make any changes, mainly because I think there's no problem with stealth knife hits
				// being deadlier. If, however, it is discovered that stealth insta-kills are too common and too powerful,
				// reduce the effect of this sHitBy, possibly by dividing it here.

				//////////////////////////////////////////////////////////////////////////////////
				// SANDRO - old/new traits
				if( !gGameOptions.fNewTraitSystem )
				{
					if ( PreRandom( 100 ) < (UINT32)(sHitBy + 10 * NUM_SKILL_TRAITS( pFirer, THROWING_OT )) )
					{
						// instant death!
						if( iImpact < pTarget->vitals().health() ) // Added check here to see the real impact in game if bigger than life - SANDRO
							iImpact = pTarget->vitals().health() + Random( 10 );
						else
							iImpact += Random( 10 );

						iImpactForCrits = iImpact;
					}
				}
				else
				{
					// Throwing trait increases chance to silent critical hit
					if ( PreRandom( 100 ) < (UINT32)(sHitBy + (HAS_SKILL_TRAIT( pFirer, THROWING_NT ) ? gSkillTraitValues.ubTHBladesSilentCriticalHitChance : 0)) )
					{
						// No no no, we don't want instant kill in this case, 
						// but rather tripled damage, so it also always matters what knife we use - SANDRO
						iImpact *= ( 3 + gSkillTraitValues.ubTHBladesCriticalHitMultiplierBonus);

						iImpactForCrits = iImpact;
					}
				}
				//////////////////////////////////////////////////////////////////////////////////
			}
		}

		if (iImpactForCrits > 0 && iImpactForCrits < pTarget->vitals().health() && !(pTarget->status().flags() & SOLDIER_MONSTER) && !(pTarget->status().flags() & SOLDIER_VEHICLE) && (!(gTacticalStatus.uiFlags & GODMODE) || pTarget->roster().team() != OUR_TEAM))
		{
			UINT32 uiCritChance = 0;
			if (fFragment)
			{
				uiCritChance = (iImpactForCrits / 2);
			}
			else
			{
				uiCritChance = (iImpactForCrits / 2) + (pFirer->aiPlanning().aimTime() * 5);
			}
			BOOLEAN fMaliciousHit = FALSE;
			// SANDRO - Malicious characters inflict stat loss more often
			if ( pFirer && !fFragment)
			{
				if ( DoesMercHavePersonality( pFirer, CHAR_TRAIT_MALICIOUS ) )
				{
					uiCritChance += 8;
					fMaliciousHit = TRUE;
				}
			}

			// SANDRO - with new traits, the chance for stat loss is higher as we are now able to repair it
			if ((PreRandom( uiCritChance ) + 1) > (UINT8)(gGameOptions.fNewTraitSystem ? gSkillTraitValues.ubDamageNeededToLoseStats : CRITICAL_HIT_THRESHOLD))
			{
				bStatLoss = (INT8) PreRandom( iImpactForCrits / 2 ) + 1;
				// SANDRO - malicious hit
				if ( fMaliciousHit && Chance( max( 15, uiCritChance )) && ( ubHitLocation == AIM_SHOT_TORSO || ubHitLocation == AIM_SHOT_LEGS ) && 
					( sHitBy >= 20 ) && ( pTarget->identity().bodyType() <= STOCKYMALE ) && ( gAnimControl[ pTarget->animationPlayback().state() ].ubHeight != ANIM_PRONE ) )
				{
					// no stats to lose, but drain breath a lot
					DeductPoints( pTarget, 0, (5 * APBPConstants[BP_GET_HIT]) );
					(void)TacticalActorRecovery::collapse(*pTarget);

					if (pTarget->identity().name()[0] && pTarget->awareness().visibility() == TRUE)
					{
						ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, New113Message[MSG113_SOLDIER_HIT_TO_GROIN], pTarget->GetName() );
					}

					if ( pFirer )
						// Gain morale for inflicting critical hit
						HandleMoraleEvent( pFirer, MORALE_MALICIOUS_HIT, pFirer->deployment().sectorX(), pFirer->deployment().sectorY(), pFirer->deployment().sectorZ() );
				}
				else
				{
					switch( ubHitLocation )
					{
						case AIM_SHOT_HEAD:
							if (bStatLoss >= pTarget->statistics().wisdom())
							{
								bStatLoss = pTarget->statistics().wisdom() - 1;
							}
							if ( bStatLoss > 0 )
							{
								pTarget->statistics().wisdom() -= bStatLoss;
								// SANDRO - added this for healing lost stats feature
								pTarget->vitals().criticalStatDamage()[DAMAGED_STAT_WISDOM] += bStatLoss;

								if (pTarget->identity().profile() != NO_PROFILE)
								{
									gMercProfiles[ pTarget->identity().profile() ].bWisdom = pTarget->statistics().wisdom();
								}

								// Flugente: disease
								HandlePossibleInfection( pTarget, pFirer, INFECTION_TYPE_WOUND_WIS );

								if (pTarget->identity().name()[0] && pTarget->awareness().visibility() == TRUE)
								{
									// make stat RED for a while...
									pTarget->statProgress().recordChange(SoldierStatProgressComponent::Stat::Wisdom, GetJA2Clock());
									pTarget->statProgress().clearIncreased(WIS_INCREASE);

									if (bStatLoss == 1)
									{
										ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, Message[STR_LOSES_1_WISDOM], pTarget->GetName() );
									}
									else
									{
										ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, Message[STR_LOSES_WISDOM], pTarget->GetName(), bStatLoss );
									}
								}
							}
							else if ( pTarget->combatResult().pelletsHitBy() == 0 )
							{
								ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, Message[STR_HEAD_HIT], pTarget->GetName() );
							}

							// HEADROCK HAM 3.2: Critical headshots may now cause blindness, based on shot damage.
							if (gGameExternalOptions.ubChanceBlindedByHeadshot)
							{
								if (PreRandom(gGameExternalOptions.ubChanceBlindedByHeadshot) == 0)
								{
									pTarget->perception().extendBlindnessToAtLeast(iImpact / 10);
								}
							}

							break;
						case AIM_SHOT_TORSO:
							// SANDRO - added a 20% chance to loose maximum health
							if ( PreRandom( 5 ) == 0 )
							{
								if (bStatLoss >= (pTarget->vitals().maximumHealth() - OKLIFE))
								{
									bStatLoss = pTarget->vitals().maximumHealth() - OKLIFE - 1;
								}
								if ( bStatLoss > iImpact)
								{
									bStatLoss = iImpact;
								}
								if ( bStatLoss > 0 )
								{
									pTarget->vitals().maximumHealth() -= bStatLoss;
									pTarget->vitals().bleeding() -= bStatLoss;
									// SANDRO - added this for healing lost stats feature
									pTarget->vitals().criticalStatDamage()[DAMAGED_STAT_HEALTH] += bStatLoss;

									if (pTarget->identity().profile() != NO_PROFILE)
									{
										gMercProfiles[ pTarget->identity().profile() ].bLifeMax = pTarget->vitals().maximumHealth();
									}

									if (pTarget->identity().name()[0] && pTarget->awareness().visibility() == TRUE)
									{
										// make stat RED for a while...
										pTarget->statProgress().recordChange(SoldierStatProgressComponent::Stat::Health, GetJA2Clock());
										pTarget->statProgress().clearIncreased(HEALTH_INCREASE);

										if (bStatLoss == 1)
										{
											ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, New113Message[MSG113_LOSES_ONE_POINT_MAX_HEALTH], pTarget->GetName() );
										}
										else
										{
											ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, New113Message[MSG113_LOSES_X_POINTS_MAX_HEALTH], pTarget->GetName(), bStatLoss );
										}
									}
								}
							}
							else
							{
								// 50:50 to lose strength or dexterity
								if ( Chance(50) )
								{
									if (bStatLoss >= pTarget->statistics().dexterity())
									{
										bStatLoss = pTarget->statistics().dexterity() - 1;
									}
									if ( bStatLoss > 0 )
									{
										pTarget->statistics().dexterity() -= bStatLoss;
										// SANDRO - added this for healing lost stats feature
										pTarget->vitals().criticalStatDamage()[DAMAGED_STAT_DEXTERITY] += bStatLoss;

										if (pTarget->identity().profile() != NO_PROFILE)
										{
											gMercProfiles[ pTarget->identity().profile() ].bDexterity = pTarget->statistics().dexterity();
										}

										// Flugente: disease
										HandlePossibleInfection( pTarget, pFirer, INFECTION_TYPE_WOUND_DEX );

										if (pTarget->identity().name()[0] && pTarget->awareness().visibility() == TRUE)
										{
											// make stat RED for a while...
											pTarget->statProgress().recordChange(SoldierStatProgressComponent::Stat::Dexterity, GetJA2Clock());
											pTarget->statProgress().clearIncreased(DEX_INCREASE);

											if (bStatLoss == 1)
											{
												ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, Message[STR_LOSES_1_DEX], pTarget->GetName() );
											}
											else
											{
												ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, Message[STR_LOSES_DEX], pTarget->GetName(), bStatLoss );
											}
										}
									}
								}
								else
								{
									if (bStatLoss >= pTarget->statistics().strength())
									{
										bStatLoss = pTarget->statistics().strength() - 1;
									}
									if ( bStatLoss > 0 )
									{
										pTarget->statistics().strength() -= bStatLoss;
										// SANDRO - added this for healing lost stats feature
										pTarget->vitals().criticalStatDamage()[DAMAGED_STAT_STRENGTH] += bStatLoss;

										if (pTarget->identity().profile() != NO_PROFILE)
										{
											gMercProfiles[ pTarget->identity().profile() ].bStrength = pTarget->statistics().strength();
										}

										// Flugente: disease
										HandlePossibleInfection( pTarget, pFirer, INFECTION_TYPE_WOUND_STR );

										if (pTarget->identity().name()[0] && pTarget->awareness().visibility() == TRUE)
										{
											// make stat RED for a while...
											pTarget->statProgress().recordChange(SoldierStatProgressComponent::Stat::Strength, GetJA2Clock());
											pTarget->statProgress().clearIncreased(STRENGTH_INCREASE);

											if (bStatLoss == 1)
											{
												ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, Message[STR_LOSES_1_STRENGTH], pTarget->GetName() );
											}
											else
											{
												ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, Message[STR_LOSES_STRENGTH], pTarget->GetName(), bStatLoss );
											}
										}
									}
								}
							}
							break;
						case AIM_SHOT_LEGS:
							if (bStatLoss >= pTarget->statistics().agility())
							{
								bStatLoss = pTarget->statistics().agility() - 1;
							}
							if ( bStatLoss > 0 )
							{
								pTarget->statistics().agility() -= bStatLoss;
								// SANDRO - added this for healing lost stats feature
								pTarget->vitals().criticalStatDamage()[DAMAGED_STAT_AGILITY] += bStatLoss;

								if (pTarget->identity().profile() != NO_PROFILE)
								{
									gMercProfiles[ pTarget->identity().profile() ].bAgility = pTarget->statistics().agility();
								}

								// Flugente: disease
								HandlePossibleInfection( pTarget, pFirer, INFECTION_TYPE_WOUND_AGI );

								if (pTarget->identity().name()[0] && pTarget->awareness().visibility() == TRUE)
								{
									// make stat RED for a while...
									pTarget->statProgress().recordChange(SoldierStatProgressComponent::Stat::Agility, GetJA2Clock());
									pTarget->statProgress().clearIncreased(AGIL_INCREASE);

									if (bStatLoss == 1)
									{
										ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, Message[STR_LOSES_1_AGIL], pTarget->GetName() );
									}
									else
									{
										ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, Message[STR_LOSES_AGIL], pTarget->GetName(), bStatLoss );
									}
								}
							}
							break;
					}

					// SANDRO - Gain morale for inflicting critical hit if malicious character
					if ( fMaliciousHit && pFirer )
					{
						HandleMoraleEvent( pFirer, MORALE_MALICIOUS_HIT, pFirer->deployment().sectorX(), pFirer->deployment().sectorY(), pFirer->deployment().sectorZ() );
					}

					// SANDRO - new merc records - times stat damaged
					if ( bStatLoss > 0 && pTarget->identity().profile() != NO_PROFILE )
						gMercProfiles[ pTarget->identity().profile() ].records.usTimesStatDamaged++;
				}
			}
			else if ( ubHitLocation == AIM_SHOT_HEAD && pTarget->combatResult().pelletsHitBy() == 0 )
			{
				ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, Message[STR_HEAD_HIT], pTarget->GetName() );
			}
		}
	}

	return( iImpact );
}

INT32 HTHImpact( TacticalActor * pSoldier, TacticalActor * pTarget, INT32 iHitBy, BOOLEAN fBladeAttack )
{
	////////////////////////////////////////////
	// SANDRO - this all was somehow messed up
	////////////////////////////////////////////

	INT32 iImpact, iFluke, iBonus;

	BOOLEAN autoresolve = IsAutoResolveActive();

	// Flugente: check for underbarrel weapons and use that object if necessary (think of bayonets)
	OBJECTTYPE* pObj = TacticalActorEquipment::usedWeapon(*pSoldier, &(pSoldier->inventory()[HANDPOS]) );

	if (fBladeAttack)
	{
		iImpact = ( EffectiveExpLevel( pSoldier ) / 2); // 0 to 4 for level
				
		iImpact += GetDamage(pObj);
		
		iImpact += EffectiveStrength( pSoldier, FALSE ) / 20; // 0 to 5 for strength, adjusted by damage taken

		if ( AM_A_ROBOT( pTarget ) || ENEMYROBOT( pTarget) )
		{
			iImpact /= 4;
		}
	}
	else
	{
		iImpact = ( EffectiveExpLevel( pSoldier ) / 2); // 0 to 4 for level
		iImpact += EffectiveStrength( pSoldier, FALSE ) / 5; // 0 to 20 for strength, adjusted by damage taken

		// NB martial artists don't get a bonus for using brass knuckles! - oh, they do in STOMP - SANDRO
		if (pSoldier->attackSelection().weapon() )
		{
			if ( gGameOptions.fNewTraitSystem )
			{
				iImpact += GetDamage(&pSoldier->inventory()[HANDPOS]);

				if ( AM_A_ROBOT( pTarget ) || ENEMYROBOT( pTarget ) )
				{
					iImpact /= 2;
				}
			}
			else
			{
				if (!HAS_SKILL_TRAIT( pSoldier, MARTIALARTS_OT ))
				{
					iImpact += GetDamage(&pSoldier->inventory()[HANDPOS]);
				}
				if ( AM_A_ROBOT( pTarget ) || ENEMYROBOT( pTarget ) )
				{
					iImpact /= 2;
				}
			}
		}
		else
		{
			// base HTH damage
			// Enhanced Close Combat System - Slightly reduced for we can now attack to head for bigger damage
			if (gGameExternalOptions.fEnhancedCloseCombatSystem)
			{
				iImpact += 4;
			}
			else
			{
				iImpact += 5;
			}

			// Add melee damage multiplier to HtH attacks as well - SANDRO
			// actually I make the influence a little lesser, because to the blades and so,
			// only the item impact is multiplied, not the level and strength bonus, but here it does
			iImpact = (INT32)(iImpact * gGameExternalOptions.iMeleeDamageModifier / 100 ); 

			if ( AM_A_ROBOT( pTarget ) || ENEMYROBOT( pTarget ) )
			{
				iImpact = 0;
			}
		}
	}

	iFluke = PreRandom( 51 ) - 25; // +/-25% bonus due to random factors
	iBonus = iHitBy / 2;				// up to 50% extra impact for accurate attacks

	iImpact = iImpact * (100 + iFluke + iBonus) / 100;

	iBonus = 0; 

	if (!fBladeAttack)
	{
		if ( gGameOptions.fNewTraitSystem )
		{
			if (!pSoldier->attackSelection().weapon() || ItemIsBrassKnuckles(pSoldier->inventory()[HANDPOS].usItem))
			{
				if ( gGameExternalOptions.fEnhancedCloseCombatSystem )
				{
					// add bonus for martial arts
					if ( HAS_SKILL_TRAIT( pSoldier, MARTIAL_ARTS_NT ) )
					{
						iBonus += ( gSkillTraitValues.ubMABonusDamageHandToHand * NUM_SKILL_TRAITS( pSoldier, MARTIAL_ARTS_NT ) );
					}

					// add bonus for focused punch
					if ( !autoresolve && (pSoldier->animationPlayback().state() == NINJA_SPINKICK || pSoldier->animationPlayback().state() == FOCUSED_PUNCH || pSoldier->animationPlayback().state() == FOCUSED_HTH_KICK) )
					{
						iBonus += 50;

						// ...and martial arts
						if ( HAS_SKILL_TRAIT( pSoldier, MARTIAL_ARTS_NT ) )
						{
							//iImpact = (INT32)((iImpact * (100 + gSkillTraitValues.usMAAimedPunchDamageBonus * NUM_SKILL_TRAITS( pSoldier, MARTIAL_ARTS_NT ) ) / 100) + 0.5); // +75% damage per trait
							iBonus += ( gSkillTraitValues.usMAAimedPunchDamageBonus * NUM_SKILL_TRAITS( pSoldier, MARTIAL_ARTS_NT ) );
						}
					}
				}
				else
				{
					// add bonuses for martial arts
					if ( HAS_SKILL_TRAIT( pSoldier, MARTIAL_ARTS_NT ) )
					{
						iBonus += ( gSkillTraitValues.ubMABonusDamageHandToHand * NUM_SKILL_TRAITS( pSoldier, MARTIAL_ARTS_NT ) );

						// The Spinning kicks or aimed punch bonus - SANDRO
						if ( !autoresolve &&
							(pSoldier->animationPlayback().state() == NINJA_SPINKICK || (pSoldier->aiPlanning().aimTime() >= (gGameExternalOptions.fEnhancedCloseCombatSystem ? gSkillTraitValues.ubModifierForAPsAddedOnAimedPunches : 6)) ))
						{
							//iImpact = (INT32)((iImpact * (100 + gSkillTraitValues.usMAAimedPunchDamageBonus * NUM_SKILL_TRAITS( pSoldier, MARTIAL_ARTS_NT ) ) / 100) + 0.5); // +75% damage per trait
							iBonus += ( (gSkillTraitValues.ubMABonusDamageHandToHand + 25 )* NUM_SKILL_TRAITS( pSoldier, MARTIAL_ARTS_NT ) );
						}
					}
				}
			}
			else
			{
				// bonus damage of blunt weapons for melee character
				if (HAS_SKILL_TRAIT( pSoldier, MELEE_NT ))
				{
					iBonus += gSkillTraitValues.ubMEDamageBonusBlunt;

					// bonus for aimed attack
					if ( !autoresolve && pSoldier->aiPlanning().aimTime() >= (gGameExternalOptions.fEnhancedCloseCombatSystem ? gSkillTraitValues.ubModifierForAPsAddedOnAimedBladedAttackes : 6) )
					{
						iBonus += gSkillTraitValues.usMEAimedMeleeAttackDamageBonus;  // incresed damage if focused melee attack
					}
				}
			}
		}
		else // original code
		{
			if ( !autoresolve && gGameExternalOptions.fEnhancedCloseCombatSystem && (pSoldier->animationPlayback().state() == NINJA_SPINKICK || pSoldier->animationPlayback().state() == FOCUSED_PUNCH || pSoldier->animationPlayback().state() == FOCUSED_HTH_KICK ))
			{
				iBonus += 50;
			}

			// add bonuses for hand-to-hand and martial arts
			if ( HAS_SKILL_TRAIT( pSoldier, MARTIALARTS_OT ) )
			{
				iBonus += gbSkillTraitBonus[MARTIALARTS_OT] * NUM_SKILL_TRAITS( pSoldier, MARTIALARTS_OT );

				if ( !autoresolve && pSoldier->animationPlayback().state() == NINJA_SPINKICK)
				{
					iBonus += 100;
				}
			}

			if ( HAS_SKILL_TRAIT( pSoldier, HANDTOHAND_OT ) )
			{
				// SPECIAL  - give TRIPLE bonus for damage for hand-to-hand trait
				// because the HTH bonus is half that of martial arts, and gets only 1x for to-hit bonus
				iBonus += 3 * gbSkillTraitBonus[HANDTOHAND_OT] * NUM_SKILL_TRAITS( pSoldier, HANDTOHAND_OT );
			}
		}

		// Enhanced Close Combat System - aiming at body parts makes difference
		if ( !autoresolve && gGameExternalOptions.fEnhancedCloseCombatSystem)
		{
			if ( pSoldier->attackSelection().meleeLocation() == AIM_SHOT_HEAD )
			{
				iBonus += 25; // Punch or kick to head deal more damage (vs -20% accuracy)
			}
			else if	( pSoldier->attackSelection().meleeLocation() == AIM_SHOT_LEGS )
			{
				// Punch or kick to legs deal less damage but takes some AP per damage out of target adjusted by AP_MAXIMUM
				// NO, better to make hit to legs have a much better chance to hit, while only 50% damage is dealt
				iBonus -= 50; 
				//DeductPoints( pTarget, (APBPConstants[AP_MAXIMUM] / 10), 0 );
			}
			else if (gAnimControl[ pTarget->animationPlayback().state() ].ubEndHeight == ANIM_PRONE)
			{
				iBonus += 30; // 30% incresed damage to lying characters
			}

			// Surprising attack deals more damage
			if (pTarget->awareness().opponentKnowledge()[ pSoldier->identity().id() ] == NOT_HEARD_OR_SEEN && !CREATURE_OR_BLOODCAT( pTarget ) )
			{
				iBonus += 50; // 50% incresed damage on suprising attacks
			}						
		}
	}
	// DAMAGE BONUS TO KNIFE ATTACK WITH MELEE SKILL
	else 
	{
		// sevenfm: always give MELEE bonus when using bayonet
		if( pSoldier->attackSelection().weaponMode() == WM_ATTACHED_BAYONET )
		{
			iBonus += gSkillTraitValues.ubMEDamageBonusBlades; // +30% damage

			// if this attack happens directly after running, the attack is slightly more powerful due to extra force
			if ( !autoresolve && pSoldier->featureFlags().secondaryFlags() & SOLDIER_BAYONET_RUNBONUS)
				iBonus += 20;
		}
		else if ( HAS_SKILL_TRAIT( pSoldier, MELEE_NT ) && ( gGameOptions.fNewTraitSystem ))
		{
			iBonus += gSkillTraitValues.ubMEDamageBonusBlades; // +30% damage

			if ( !autoresolve && pSoldier->animationPlayback().state() == FOCUSED_STAB)
			{
				iBonus += gSkillTraitValues.usMEAimedMeleeAttackDamageBonus;  // 50% increased damage if focused melee attack
			}
		}

		// Enhanced Close Combat System
		if ( !autoresolve && gGameExternalOptions.fEnhancedCloseCombatSystem)
		{
			if (gAnimControl[ pTarget->animationPlayback().state() ].ubEndHeight == ANIM_PRONE)
			{
				iBonus += 30;  // incresed damage to lying characters
			}
		}
	}

	// remove flag, regardless of whether it was used
	pSoldier->featureFlags().secondaryFlags() &= ~SOLDIER_BAYONET_RUNBONUS;

	// bonus damage for aggressive characters
	if ( DoesMercHavePersonality( pSoldier, CHAR_TRAIT_AGGRESSIVE ) )
	{
		iBonus += 10; // +10%
	}

	// Flugente: if we are using a garotte, there is a chance that we score an instakill
	// our level in covert ops and wether the target is aware of us has a huge impact
	if ( !autoresolve && pObj && HasItemFlag(pObj->usItem, GAROTTE) )
	{
		INT32 instakillchance = 0;
		INT32 resistchance = 20;

		if ( !SoldierTo3DLocationLineOfSightTest( pSoldier, pTarget->position().gridNo(), pTarget->position().level(), 3, TRUE, CALC_FROM_WANTED_DIR ) )
			instakillchance += 30;

		UINT8 skilllevel = NUM_SKILL_TRAITS( pSoldier, COVERT_NT );
		instakillchance += skilllevel * gSkillTraitValues.sCoMeleeInstakillBonus;

		if ( pTarget->aiBehavior().alertStatus() == STATUS_YELLOW )
			resistchance += 20;
		else if ( pTarget->aiBehavior().alertStatus() >= STATUS_RED )
			resistchance += 50;

		if ( pTarget->collapseState().tactical() )
			resistchance = 0;

		// killchance gets lowered if garotte is in bad shape
		instakillchance = instakillchance * (*pObj)[0]->data.objectStatus / 100;   // was *= (status/100) which integer-truncates to 0 for any garotte below 100% status

		if ( Random(instakillchance) >= Random(resistchance) )
			iImpact += 500;
	}

	// apply all bonuses
	iImpact = (iImpact * (100 + iBonus) + 50) / 100; // round it properly

	// Flugente: moved the damage calculation into a separate function
	iImpact = max( 1, (INT32)(iImpact * (100 - TacticalActorModifiers::damageResistance(*pTarget, autoresolve, false)) / 100 ) );

	// Flugente: if the target is a zombie, any melee attack, regardless of hit location, will set the headshot flag. Thus any zombie killed in melee will stay dead (if you play with that option)
	if ( TacticalActorConditions::isZombie(*pTarget) )
	{
		// set a flag if this was a headshot, unset if it wasn't. Thus we can determine if this was a headshot kill (only if life > 0, ignore if already dead)
		if ( gGameExternalOptions.fZombieOnlyHeadShotsPermanentlyKill && pTarget->vitals().health() > 0 )
		{
			pTarget->featureFlags().primaryFlags() |= SOLDIER_HEADSHOT;
		}
	}

	return( iImpact );
}

void ShotMiss( SoldierID ubAttackerID, INT32 iBullet )
{
	BOOLEAN			fDoMissForGun = FALSE;
	TacticalActor*		pAttacker = NULL;
	BULLET*			pBullet;

	if ( ubAttackerID == NOBODY )
		return;

	pAttacker =
		GetJa2SoldierRepository().resolve(ubAttackerID.i);

	if ( pAttacker->targeting().hasEngagedOpponent() )
	{
		TacticalActor* opponent =
			GetJa2SoldierRepository().resolve(
				pAttacker->targeting().engagedOpponent().i);
		// if it was another team shooting at someone under our control
		if ( pAttacker->roster().team() != opponent->roster().team() )
		{
			// if OPPONENT is under our control
			if ( opponent->roster().team() == gbPlayerNum )
			{
				// AGILITY GAIN: Opponent "dodged" a bullet shot at him (it missed)
				StatChange(
					opponent, AGILAMT, 5, FROM_FAILURE);
			}
		}
	}

	switch( Weapon[pAttacker->attackSelection().weapon()].ubWeaponClass )
	{
		case HANDGUNCLASS:
		case RIFLECLASS:
		case SHOTGUNCLASS:
		case SMGCLASS:
		case MGCLASS:

			// Guy has missed, play random sound
			if ( pAttacker->roster().team() == gbPlayerNum )
			{
				if ( Random(40) == 0 )
				{
					TacticalActorBattleSounds::play(*pAttacker,
						BATTLE_SOUND_CURSE1);
				}
			}
			fDoMissForGun = TRUE;
			break;

		case MONSTERCLASS:
			PlayJA2Sample( SPIT_RICOCHET, RATE_11025, HIGHVOLUME, 1, MIDDLEPAN );
			break;

		case KNIFECLASS://dnl ch67 080913
			if((pBullet=GetBulletPtr(iBullet)) != NULL)
			{
				INT8 bMaxLeft, bMaxRight, bMaxUp, bMaxDown, bXOffset, bYOffset, ubSearchRange;
				INT32 iGridNo = NOWHERE;
				for(ubSearchRange = 0; ubSearchRange < 4 && iGridNo == NOWHERE; ubSearchRange++)
				{
					bMaxLeft = bMaxRight = ubSearchRange;// determine maximum horizontal limits
					bMaxUp = bMaxDown = ubSearchRange;// determine maximum vertical limits
					for(bYOffset = -bMaxUp; bYOffset <= bMaxDown && iGridNo == NOWHERE; bYOffset++)// evaluate every tile until find first reachable one
						for(bXOffset = -bMaxLeft; bXOffset <= bMaxRight; bXOffset++)
						{
							iGridNo = pBullet->sGridNo + bXOffset + (MAXCOL * bYOffset);// calculate the next potential gridno near this opponent
							if(!TileIsOutOfBounds(iGridNo) && !FindStructure(iGridNo, STRUCTURE_BLOCKSMOVES))
								break;
							iGridNo = NOWHERE;
						}
				}
				if(iGridNo != NOWHERE)
				{
					CreateItem(pBullet->fromItem, (pBullet->ubItemStatus>1 ? pBullet->ubItemStatus-Random(2) : pBullet->ubItemStatus), &gTempObject);
					AddItemToPool(iGridNo, &gTempObject, -1, 0, 0, -1);
					NotifySoldiersToLookforItems();
				}
			}
			break;
	}

	if ( fDoMissForGun )
	{
		// PLAY SOUND AND FLING DEBRIS
		// RANDOMIZE SOUND SYSTEM

		if ( !DoSpecialEffectAmmoMiss(
				ubAttackerID, pAttacker->attackSelection().weapon(),
				NOWHERE, 0, 0, 0, TRUE, TRUE, 0 ) )
		{
			PlayJA2Sample( MISS_1 + Random(8), RATE_11025, HIGHVOLUME, 1, MIDDLEPAN );
		}

		// ATE: Show misses...( if our team )
		if ( gGameSettings.fOptions[ TOPTION_SHOW_MISSES ] )
		{
			pBullet = GetBulletPtr( iBullet );

			if ( pAttacker->roster().team() == gbPlayerNum )
			{
				LocateGridNo( pBullet->sGridNo );
			}
		}
	}

	// DebugMsg( TOPIC_JA2, DBG_LEVEL_3, String("@@@@@@@ Freeing up attacker - bullet missed") );
	// FreeUpAttacker( ubAttackerID );

	// anv: enemy taunt on miss
	if ( pAttacker != NULL && pAttacker->targeting().hasEngagedOpponent() )
	{
		SoldierID OpponentID = pAttacker->targeting().engagedOpponent();
		TacticalActor* opponent =
			GetJa2SoldierRepository().resolve(OpponentID.i);

		if( Item[ pAttacker->attackSelection().weapon() ].usItemClass & IC_GUN )
		{
			if(opponent->awareness().opponentKnowledge()[ pAttacker->identity().id() ] ==
				SEEN_CURRENTLY )
				PossiblyStartEnemyTaunt(
					opponent, TAUNT_GOT_MISSED_GUNFIRE,
					pAttacker->identity().id());
			PossiblyStartEnemyTaunt( pAttacker, TAUNT_MISS_GUNFIRE, OpponentID );
		}
		else if( Item[ pAttacker->attackSelection().weapon() ].usItemClass & IC_THROWING_KNIFE )
		{
			if( opponent->awareness().opponentKnowledge()[ pAttacker->identity().id() ] ==
				SEEN_CURRENTLY )
				PossiblyStartEnemyTaunt(
					opponent,
					TAUNT_GOT_MISSED_THROWING_KNIFE,
					pAttacker->identity().id());
			PossiblyStartEnemyTaunt( pAttacker, TAUNT_MISS_THROWING_KNIFE, OpponentID );
		}
	}
}

UINT32 CalcChanceHTH( TacticalActor * pAttacker,TacticalActor *pDefender, INT16 ubAimTime, UINT8 ubMode )
{
	// rftr: unactivated turncoats intentionally try to miss
	if (gSkillTraitValues.fCOTurncoats && pAttacker && (pAttacker->featureFlags().secondaryFlags() & SOLDIER_TURNCOAT))
		return gGameExternalOptions.ubMinimumCTH;

	UINT16 usInHand;
	UINT8 ubBandaged;
	INT32 iAttRating, iDefRating;
	INT32 iChance;

	usInHand = pAttacker->attackSelection().weapon();

	// Flugente: we might be using a bayonet, we should check that
	if ( pAttacker->attackSelection().weaponMode() == WM_ATTACHED_BAYONET )
		usInHand =  TacticalActorEquipment::usedWeaponNumber(*pAttacker, &(pAttacker->inventory()[HANDPOS]) );

	if ( (usInHand != CREATURE_QUEEN_TENTACLES ) && (pDefender->vitals().health() < OKLIFE || pDefender->vitals().breath() < OKBREATH) )
	{
		// there is NO way to miss
		return( 100 );
	}

	if (ubMode == HTH_MODE_STAB)
	{
		// safety check
		if (Weapon[usInHand].ubWeaponClass != KNIFECLASS)
		 {
			#ifdef BETAVERSION
			NumMessage("CalcChanceToStab: ERROR - Attacker isn't holding a knife, usInHand = ",usInHand);
			#endif
			return(0);
		 }
	}
	else
	{
		if ( Item[ usInHand ].usItemClass != IC_PUNCH )
		{
			return(0);
		}
	}

	// CALCULATE ATTACKER'S CLOSE COMBAT RATING (1-100)
	if (ubMode == HTH_MODE_STEAL)
	{
		///////////////////////////////////////////////////////////////////////////////////////
		// SANDRO - Enhanced Close Combat System - different calculation for stealing
		if (gGameExternalOptions.fEnhancedCloseCombatSystem)
		{
			// We need to be agile and dexterous
			iAttRating = ( 2 * EffectiveDexterity( pAttacker, FALSE ) + // coordination, accuracy  *
					 2 * EffectiveAgility( pAttacker, FALSE ) +    // speed & reflexes
				     pAttacker->statistics().strength() +    // physical strength
					 pAttacker->condition().extraStrength() +    // additional strength from power armour
					 (10 * EffectiveExpLevel( pAttacker ) ) );  // experience, knowledge
		}
		else
		{
					// this is more of a brute force strength-vs-strength check
			iAttRating = ( EffectiveDexterity( pAttacker, FALSE ) + // coordination, accuracy
					 EffectiveAgility( pAttacker, FALSE ) +    // speed & reflexes
					 3 * pAttacker->statistics().strength() +    // physical strength (TRIPLED!)
					 3 * pAttacker->condition().extraStrength() +    // additional strength from power armour
					 (10 * EffectiveExpLevel( pAttacker ) ) );  // experience, knowledge
		}
		///////////////////////////////////////////////////////////////////////////////////////
	}
	else
	{
		iAttRating = (3 * EffectiveDexterity( pAttacker, FALSE ) + // coordination, accuracy (TRIPLED!)
				 EffectiveAgility( pAttacker, FALSE ) +    // speed & reflexes
				 pAttacker->statistics().strength() +    // physical strength
				 pAttacker->condition().extraStrength() +    // additional strength from power armour
				 (10 * EffectiveExpLevel( pAttacker ) ) );  // experience, knowledge
	}

	iAttRating /= 6;  // convert from 6-600 to 1-100

	// psycho bonus - only with old traits - SANDRO
	// Flugente: drugs can temporarily cause a merc to go psycho
	if ( !(gGameOptions.fNewTraitSystem) && DoesMercHaveDisability( pAttacker, PSYCHO ) )
	{
		iAttRating += AIM_BONUS_PSYCHO;
	}

	// modify chance to hit by morale
	iAttRating += GetMoraleModifier( pAttacker );

	// modify for fatigue
	iAttRating -= GetSkillCheckPenaltyForFatigue( pAttacker, iAttRating );

	// if attacker spent some extra time aiming
	if (ubAimTime)
	{
		// use only HALF of the normal aiming bonus for knife aiming.
		// since there's no range penalty, the bonus is otherwise too generous
		// SANDRO - Enhanced Close Combat System - Because you can only aim once, I've rather put here a flat number
		// SANDRO again - changed this to behave differenty... on focused punches we go for DAMAGE, but the hit may be more predictable, so don't add any CtH
		// if we want more CtH, just use the APs to try to punch again, while the focused punch is good either on weakened or unaware enemies
		// on focused stabs however, we go for the opposite, we want to hit at all cost, since the knife deals good damage always
		if (gGameExternalOptions.fEnhancedCloseCombatSystem)
		{
			if (ubMode == HTH_MODE_STAB)
				iAttRating += 30;
			//else
				//iAttRating += 20;
		}
		else
		{
			iAttRating += ((AIM_BONUS_PER_AP * ubAimTime) / 2);    //bonus for aiming
		}
	}

	if (! (pAttacker->status().flags() & SOLDIER_PC) )   // if attacker is a computer AI controlled enemy
	{
		iAttRating += gbDiff[ DIFF_ENEMY_TO_HIT_MOD ][ SoldierDifficultyLevel( pAttacker ) ];
	}

	// if attacker is being affected by gas
	if ( pAttacker->status().flags() & SOLDIER_GASSED )
		iAttRating -= AIM_PENALTY_GASSED;

	// if attacker is being bandaged at the same time, his concentration is off
	if (pAttacker->service().hasProviders())
		iAttRating -= AIM_PENALTY_GETTINGAID;

	// if attacker is still in shock
	if (pAttacker->suppression().shock())
		iAttRating -= (pAttacker->suppression().shock() * AIM_PENALTY_PER_SHOCK);

	// if the attacker is an A.I.M. mercenary
	//if (pAttacker->characternum < MAX_AIM_MERCS)	// exclude Gus
	//	iAttRating += AdjustChanceForProfile(pAttacker,pDefender);

	// If attacker injured, reduce chance accordingly (by up to 2/3rds)
	if ((iAttRating > 0) && (pAttacker->vitals().health() < pAttacker->vitals().maximumHealth()))
	{
		// if bandaged, give 1/2 of the bandaged life points back into equation
		ubBandaged = pAttacker->vitals().maximumHealth() - pAttacker->vitals().health() - pAttacker->vitals().bleeding();

		iAttRating -= (2 * iAttRating * (pAttacker->vitals().maximumHealth() - pAttacker->vitals().health() + (ubBandaged / 2))) / (3 * pAttacker->vitals().maximumHealth());
	}

	// If attacker tired, reduce chance accordingly (by up to 1/2)
	if ((iAttRating > 0) && (pAttacker->vitals().breath() < 100))
		iAttRating -= (iAttRating * (100 - pAttacker->vitals().breath())) / 200;

	////////////////////////////////////////////////////////////////////////////////////
	// SANDRO - old/new traits
	if (ubMode == HTH_MODE_STAB)
	{
		// add bonus for melee/knifing
		if ( gGameOptions.fNewTraitSystem )
		{
			iAttRating += gSkillTraitValues.bCtHModifierKnifeAttack; // Make melee attacks a little more problematic for untrained mercs

			if (HAS_SKILL_TRAIT( pAttacker, MELEE_NT ))
			{
				iAttRating += gSkillTraitValues.ubMECtHBladesBonus;
			}
		}
		else if (HAS_SKILL_TRAIT( pAttacker, KNIFING_OT ))
		{
			iAttRating += gbSkillTraitBonus[KNIFING_OT] * NUM_SKILL_TRAITS( pAttacker, KNIFING_OT );
		}
	}
	else
	{
		// add bonus for martial arts/melee
		if ( gGameOptions.fNewTraitSystem )
		{
			iAttRating += gSkillTraitValues.bCtHModifierHtHAttack; // Make HtH attacks a little more problematic for untrained mercs

			// Flugente: if we are using a garotte, alter the attack rating on wether we are used in to this weapon, and wether our target can see us
			if ( HasItemFlag(usInHand, GAROTTE) )
			{
				// using a garotte is pretty hard, we get a malus as default value
				INT32 garottemodifier = -30;

				UINT8 skilllevel = NUM_SKILL_TRAITS( pAttacker, COVERT_NT );
				garottemodifier += skilllevel * gSkillTraitValues.sCOMeleeCTHBonus;

				if ( pDefender->collapseState().tactical() )
					garottemodifier += 80;

				// if this guy can see us, get a big malus!
				else if ( SoldierTo3DLocationLineOfSightTest( pAttacker, pDefender->position().gridNo(), pDefender->position().level(), 3, TRUE, CALC_FROM_WANTED_DIR ) )
					garottemodifier -= 80;

				iAttRating += garottemodifier;
			}

			// bare hands - bonus for Martial arts
			if (!pAttacker->attackSelection().weapon() && HAS_SKILL_TRAIT( pAttacker, MARTIAL_ARTS_NT ))
			{
				iAttRating += gSkillTraitValues.ubMABonusCtHBareHands * NUM_SKILL_TRAITS( pAttacker, MARTIAL_ARTS_NT );
			}
			// brass knuckles - bonus for Martial Arts (but a little lesser)
			else if (ItemIsBrassKnuckles(pAttacker->inventory()[HANDPOS].usItem) && HAS_SKILL_TRAIT( pAttacker, MARTIAL_ARTS_NT ))
			{
				iAttRating += gSkillTraitValues.ubMABonusCtHBrassKnuckles * NUM_SKILL_TRAITS( pAttacker, MARTIAL_ARTS_NT );
			}
			// blunt melee weapons - bonus for Melee
			else if (HAS_SKILL_TRAIT( pAttacker, MELEE_NT ))
			{
				iAttRating += gSkillTraitValues.ubMECtHBluntBonus;
			}
		}
		else // original code
		{
			if (HAS_SKILL_TRAIT( pAttacker, MARTIALARTS_OT ))
			{
				iAttRating += gbSkillTraitBonus[MARTIALARTS_OT] * NUM_SKILL_TRAITS( pAttacker, MARTIALARTS_OT );
			}
			if ( HAS_SKILL_TRAIT( pAttacker, HANDTOHAND_OT ) )
			{
				iAttRating += gbSkillTraitBonus[HANDTOHAND_OT] * NUM_SKILL_TRAITS( pAttacker, HANDTOHAND_OT );
			}
		}
	}
	
	// Added character traits influence
	if ( gGameOptions.fNewTraitSystem && pAttacker->identity().profile() != NO_PROFILE )
	{
		// Sociable - better performance in groups
		if ( DoesMercHavePersonality( pAttacker, CHAR_TRAIT_SOCIABLE ) )
		{	
			INT8 bNumMercs = CheckMercsNearForCharTraits( pAttacker->identity().profile(), CHAR_TRAIT_SOCIABLE );
			if ( bNumMercs > 2 )
				iAttRating += 5;
			else if ( bNumMercs > 0 )
				iAttRating += 2;
		}
		// Loner - better performance when alone
		else if ( DoesMercHavePersonality( pAttacker, CHAR_TRAIT_LONER ) )
		{	
			INT8 bNumMercs = CheckMercsNearForCharTraits( pAttacker->identity().profile(), CHAR_TRAIT_LONER );
			if ( bNumMercs == 0 )
				iAttRating += 5;
			else if ( bNumMercs <= 1 )
				iAttRating += 2;
		}
		// Show-off - better performance if some babes around to impress
		else if ( DoesMercHavePersonality( pAttacker, CHAR_TRAIT_SHOWOFF ) )
		{	
			INT8 bNumMercs = CheckMercsNearForCharTraits( pAttacker->identity().profile(), CHAR_TRAIT_SHOWOFF );
			if ( bNumMercs > 1 )
				iAttRating += 5;
			else if ( bNumMercs > 0 )
				iAttRating += 2;
		}
	}		

	// Flugente: backgrounds
	if (ubMode == HTH_MODE_STAB)
	{
		iAttRating = (iAttRating * (100 + TacticalActorModifiers::backgroundValue(*pAttacker, BG_PERC_CTH_BLADE))) / 100;
	}
	////////////////////////////////////////////////////////////////////////////////////

	if (iAttRating < 1)
		iAttRating = 1;


	// CALCULATE DEFENDER'S CLOSE COMBAT RATING (0-100)
	if (ubMode == HTH_MODE_STEAL)
	{
		// SANDRO - Enhanced Close Combat System - stealing defence based on dexterity and strength
		if (gGameExternalOptions.fEnhancedCloseCombatSystem)
		{
			iDefRating = ( EffectiveAgility( pDefender, FALSE )) +   // speed & reflexes
			   2 * EffectiveDexterity( pDefender, FALSE ) +  // coordination, accuracy
			   2 * pDefender->statistics().strength() +    // physical strength
			   2 * pDefender->condition().extraStrength() +    // additional strength from power armour
			   (10 * EffectiveExpLevel( pDefender ) );  // experience, knowledge
		}
		else
		{
			iDefRating = (EffectiveAgility( pDefender, FALSE )) +   // speed & reflexes
			   EffectiveDexterity( pDefender, FALSE ) +  // coordination, accuracy
			   3 * pDefender->statistics().strength() +    // physical strength (TRIPLED!)
			   3 * pDefender->condition().extraStrength() +    // additional strength from power armour
			   (10 * EffectiveExpLevel( pDefender ) );  // experience, knowledge
		}
	}
	else
	{
		iDefRating = (3 * EffectiveAgility( pDefender, FALSE ) ) +   // speed & reflexes (TRIPLED!)
		   EffectiveDexterity( pDefender, FALSE ) +  // coordination, accuracy
		   pDefender->statistics().strength() +    // physical strength
		   pDefender->condition().extraStrength() +    // additional strength from power armour
	     (10 * EffectiveExpLevel( pDefender ) );  // experience, knowledge
	}

	iDefRating /= 6;  // convert from 6-600 to 1-100

	// modify chance to dodge by morale
	iDefRating += GetMoraleModifier( pDefender );

	// modify for fatigue
	iDefRating -= GetSkillCheckPenaltyForFatigue( pDefender, iDefRating );

	// if attacker is being affected by gas
	if ( pDefender->status().flags() & SOLDIER_GASSED )
		iDefRating -= AIM_PENALTY_GASSED;

	// if defender is being bandaged at the same time, his concentration is off
	if (pDefender->service().hasProviders())
		iDefRating -= AIM_PENALTY_GETTINGAID;

	// if defender is still in shock
	if (pDefender->suppression().shock())
		iDefRating -= (pDefender->suppression().shock() * AIM_PENALTY_PER_SHOCK);

	// If defender injured, reduce chance accordingly (by up to 2/3rds)
	if ((iDefRating > 0) && (pDefender->vitals().health() < pDefender->vitals().maximumHealth()))
	{
		// if bandaged, give 1/2 of the bandaged life points back into equation
		ubBandaged = pDefender->vitals().maximumHealth() - pDefender->vitals().health() - pDefender->vitals().bleeding();

		iDefRating -= (2 * iDefRating * (pDefender->vitals().maximumHealth() - pDefender->vitals().health() + (ubBandaged / 2))) / (3 * pDefender->vitals().maximumHealth());
	}

	// If defender tired, reduce chance accordingly (by up to 1/2)
	if ((iDefRating > 0) && (pDefender->vitals().breath() < 100))
		iDefRating -= (iDefRating * (100 - pDefender->vitals().breath())) / 200;

	if ( usInHand == CREATURE_QUEEN_TENTACLES && (pDefender->identity().bodyType() == LARVAE_MONSTER || pDefender->identity().bodyType() == INFANT_MONSTER) )   // && binds tighter than || -> was protecting ALL infants regardless of weapon
	{
		// try to prevent queen from killing the kids, ever!
		iDefRating += 10000;
	}

	if (gAnimControl[ pDefender->animationPlayback().state() ].ubEndHeight < ANIM_STAND)
	{
		if (usInHand == CREATURE_QUEEN_TENTACLES)
		{
			if ( gAnimControl[ pDefender->animationPlayback().state() ].ubEndHeight == ANIM_PRONE )
			{
				// make it well-nigh impossible to hit someone who is prone!
				iDefRating += 1000;
			}
			else
			{
				iDefRating += BAD_DODGE_POSITION_PENALTY * 2;
			}
		}
		else
		{
			// if defender crouched, reduce chance accordingly (harder to dodge)
			iDefRating -= BAD_DODGE_POSITION_PENALTY;
			// If our target is prone, double the penalty!
			if ( gAnimControl[ pDefender->animationPlayback().state() ].ubEndHeight == ANIM_PRONE )
			{
				iDefRating -= BAD_DODGE_POSITION_PENALTY;
			}
		}
	}

	//////////////////////////////////////////////////////////////////////////////////////////////////////
	// SANDRO - old/new traits
	if (ubMode == HTH_MODE_STAB)
	{
		if ( gGameOptions.fNewTraitSystem )
		{
			iDefRating += gSkillTraitValues.bModifierDodgeKnifeChance; // Make HtH dodging a little more problematic for untrained mercs

			// Give bonus to dodge melee blade to MA and/or Melee trait - SANDRO
			// Note that it is no longer dependant on what you have in hands
			if (HAS_SKILL_TRAIT( pDefender, MARTIAL_ARTS_NT ))
			{
				iDefRating += ( gSkillTraitValues.ubMAChanceToDodgeMelee * NUM_SKILL_TRAITS( pDefender, MARTIAL_ARTS_NT ) );
			}
			if (HAS_SKILL_TRAIT( pDefender, MELEE_NT ))
			{
				iDefRating += gSkillTraitValues.ubMEDodgeBladesBonus;

				if (Item[pDefender->inventory()[HANDPOS].usItem].usItemClass == IC_BLADE)
				{
					// knife-to-knife combat, we are the best around at this
					iDefRating += gSkillTraitValues.ubMECtDBladesOnTopWithBladeInHands;
				}
			}
		}
		else
		{
			if ( HAS_SKILL_TRAIT( pDefender, KNIFING_OT ) )
			{
				if (Item[pDefender->inventory()[HANDPOS].usItem].usItemClass == IC_BLADE)
				{
					// good with knives, got one, so we're good at parrying
					iDefRating += gbSkillTraitBonus[KNIFING_OT] * NUM_SKILL_TRAITS( pDefender, KNIFING_OT );
				}
				else
				{
					// good with knives, don't have one, but we know a bit about dodging
					iDefRating += ( gbSkillTraitBonus[KNIFING_OT] * NUM_SKILL_TRAITS( pDefender, KNIFING_OT ) ) / 3;
				}
			}
			if (HAS_SKILL_TRAIT( pDefender, MARTIALARTS_OT ))
			{
				// bonus for dodging knives
				iDefRating += ( gbSkillTraitBonus[MARTIALARTS_OT] * NUM_SKILL_TRAITS( pDefender, MARTIALARTS_OT ) )/ 2;
			}
		}
	}
	else
	{	// punch/hand-to-hand/martial arts attack/steal
		if ( gGameOptions.fNewTraitSystem )
		{
			iDefRating += gSkillTraitValues.bModifierDodgeHtHChance; // Make HtH dodging a little more problematic for untrained mercs

			if ( !pAttacker->attackSelection().weapon() || ItemIsBrassKnuckles(pAttacker->inventory()[HANDPOS].usItem) )
			{
				if (HAS_SKILL_TRAIT( pDefender, MARTIAL_ARTS_NT ))
				{
					// Bonus to dodge to MA trait - SANDRO
					// Note that it no longer depends on whatever having in hands, because before 
					// you would have unlogicaly lesser chance to dodge with a knife in hands than with a gun
					iDefRating += gSkillTraitValues.ubMAChanceToDodgeHtH * NUM_SKILL_TRAITS( pDefender, MARTIAL_ARTS_NT ); // +35% per trait

					if ( !pDefender->inventory()[HANDPOS].exists() )
					{
						iDefRating += ( gSkillTraitValues.ubMAOnTopCTDHtHBareHanded * NUM_SKILL_TRAITS( pDefender, MARTIAL_ARTS_NT ) );
					}
					else if (ItemIsBrassKnuckles(pDefender->inventory()[HANDPOS].usItem))
					{
						iDefRating += ( gSkillTraitValues.ubMAOnTopCTDHtHBrassKnuckles * NUM_SKILL_TRAITS( pDefender, MARTIAL_ARTS_NT ) );
					}
				}
			}
			else
			{
				if (HAS_SKILL_TRAIT( pDefender, MARTIAL_ARTS_NT ))
				{
					iDefRating += gSkillTraitValues.ubMAChanceToDodgeMelee * NUM_SKILL_TRAITS( pDefender, MARTIAL_ARTS_NT ); // +35% per trait
				}
				if (HAS_SKILL_TRAIT( pDefender, MELEE_NT ))
				{
					iDefRating += gSkillTraitValues.ubMEDodgeBluntBonus;

					if (Item[pDefender->inventory()[HANDPOS].usItem].usItemClass == IC_BLADE)
					{
						// bonus, when we have our knife in hands
						iDefRating += gSkillTraitValues.ubMECtDBluntOnTopWithBladeInHands;
					}
				}
			}
		}
		else
		{
			// SANDRO - this is so idiotic, it actually means, that martial artists and HtH 
			// soldiers do not get their dodging bonus if they have a knife in hands, but do
			// have it if having anything else! I just had to change it, for it is a bug more
			// than an intended feature
			if (HAS_SKILL_TRAIT( pDefender, KNIFING_OT ) && Item[pDefender->inventory()[HANDPOS].usItem].usItemClass == IC_BLADE && ubMode != HTH_MODE_STEAL)
			{
				// with our knife, we get some bonus at defending from HTH attacks
				iDefRating += ( gbSkillTraitBonus[KNIFING_OT] * NUM_SKILL_TRAITS( pDefender, KNIFING_OT ) ) / 2;

			}
			if (HAS_SKILL_TRAIT( pDefender, MARTIALARTS_OT ))
			{
				// now the bonus depends on what we have in hands
				if ( pDefender->inventory()[HANDPOS].exists() )
				{
					// if we have something in hands, the chance is reduced
					iDefRating += gbSkillTraitBonus[MARTIALARTS_OT] * NUM_SKILL_TRAITS( pDefender, MARTIALARTS_OT )*2/3;
				}
				else
				{
					// else we are unbeatable
					iDefRating += gbSkillTraitBonus[MARTIALARTS_OT] * NUM_SKILL_TRAITS( pDefender, MARTIALARTS_OT );
				}
			}
			if (HAS_SKILL_TRAIT( pDefender, HANDTOHAND_OT ))
			{
				iDefRating += gbSkillTraitBonus[HANDTOHAND_OT] * NUM_SKILL_TRAITS( pDefender, HANDTOHAND_OT );
			}
		}
	}

	// Added character traits influence
	if ( gGameOptions.fNewTraitSystem && pDefender->identity().profile() != NO_PROFILE )
	{
		// Sociable - better performance in groups
		if ( DoesMercHavePersonality( pDefender, CHAR_TRAIT_SOCIABLE ) )
		{	
			INT8 bNumMercs = CheckMercsNearForCharTraits( pDefender->identity().profile(), CHAR_TRAIT_SOCIABLE );
			if ( bNumMercs > 2 )
				iDefRating += 5;
			else if ( bNumMercs > 0 )
				iDefRating += 2;
		}
		// Loner - better performance when alone
		else if ( DoesMercHavePersonality( pDefender, CHAR_TRAIT_LONER ) )
		{	
			INT8 bNumMercs = CheckMercsNearForCharTraits( pDefender->identity().profile(), CHAR_TRAIT_LONER );
			if ( bNumMercs == 0 )
				iDefRating += 5;
			else if ( bNumMercs <= 1 )
				iDefRating += 2;
		}
		// Show-off - better performance if some babes around to impress
		else if ( DoesMercHavePersonality( pDefender, CHAR_TRAIT_SHOWOFF ) )
		{	
			INT8 bNumMercs = CheckMercsNearForCharTraits( pDefender->identity().profile(), CHAR_TRAIT_SHOWOFF );
			if ( bNumMercs > 1 )
				iDefRating += 5;
			else if ( bNumMercs > 0 )
				iDefRating += 2;
		}
		else if ( DoesMercHavePersonality( pDefender, CHAR_TRAIT_DAUNTLESS ) )
		{
			iDefRating -= 5;
		}
	}
	//////////////////////////////////////////////////////////////////////////////////////////////////////

	// sevenfm: reduce chance if defender is blind
	if ((IS_MERC_BODY_TYPE(pDefender) || IS_CIV_BODY_TYPE(pDefender)) && (pDefender->perception().blindnessTurns() || !SoldierToSoldierLineOfSightTest(pDefender, pAttacker, TRUE, CALC_FROM_ALL_DIRS)))
	{
		iDefRating = iDefRating / 4;
	}

	if (iDefRating < 1)
		iDefRating = 1;

	//NumMessage("CalcChanceToStab - Attacker's Rating = ",iAttRating);
	//NumMessage("CalcChanceToStab - Defender's Rating = ",iDefRating);

	// calculate chance to hit by comparing the 2 opponent's ratings
	// iChance = (100 * iAttRating) / (iAttRating + iDefRating);


	if (ubMode == HTH_MODE_STEAL)
	{
		// make this more extreme so that weak people have a harder time stealing from
		// the stronger
		iChance = 50 * iAttRating / iDefRating;
	}
	else
	{
		// Changed from DG by CJC to give higher chances of hitting with a stab or punch
		// sevenfm: lowered chance for boxers
		if (pAttacker->status().flags() & SOLDIER_BOXER)
			iChance = 50 + (iAttRating - iDefRating) / 3;
		else
			iChance = 67 + (iAttRating - iDefRating) / 3;

		// SANDRO - Enhanced Close Combat System - chances to hit for punches aimed at body parts
		if (gGameExternalOptions.fEnhancedCloseCombatSystem)
		{
			if( gGameOptions.fNewTraitSystem  && HAS_SKILL_TRAIT( pAttacker, MARTIAL_ARTS_NT ) && 
				((pAttacker->animationPlayback().state() == NINJA_SPINKICK) || (pAttacker->aiPlanning().aimTime() >= (gGameExternalOptions.fEnhancedCloseCombatSystem ? gSkillTraitValues.ubModifierForAPsAddedOnAimedPunches : 6))) )
			{
				// spinning kick or focused punch modifier
				iChance += gSkillTraitValues.bMAAimedPunchCtHModifier * NUM_SKILL_TRAITS( pAttacker, MARTIAL_ARTS_NT );
			}

			if ( pAttacker->attackSelection().meleeLocation() == AIM_SHOT_HEAD )
			{
				// Harder to hit head (but higher damage there)
				iChance -= 20;
			}
			else if( pAttacker->attackSelection().meleeLocation() == AIM_SHOT_LEGS )
			{
				// easy to hit legs (but low damage there)
				iChance += 25;
			}
		}
		else
		{
			if ( pAttacker->attackSelection().meleeLocation() == AIM_SHOT_HEAD )
			{
				// make this harder!
				iChance -= 20;
			}
		}
	}

	////////////////////////////////////////////////////////////////////////////////////
	// SANDRO - Bonus CtH for Militia
	if (pAttacker->roster().soldierClass() == SOLDIER_CLASS_GREEN_MILITIA && gGameExternalOptions.sGreenMilitiaCtHBonusPercent != 0)
		iChance += ((iChance * gGameExternalOptions.sGreenMilitiaCtHBonusPercent) /100);
	else if (pAttacker->roster().soldierClass() == SOLDIER_CLASS_REG_MILITIA && gGameExternalOptions.sRegularMilitiaCtHBonusPercent != 0)
		iChance += ((iChance * gGameExternalOptions.sRegularMilitiaCtHBonusPercent) /100);
	else if (pAttacker->roster().soldierClass() == SOLDIER_CLASS_ELITE_MILITIA && gGameExternalOptions.sVeteranMilitiaCtHBonusPercent != 0)
		iChance += ((iChance * gGameExternalOptions.sVeteranMilitiaCtHBonusPercent) /100);
	// bonus for enemy
	else if ( ( pAttacker->roster().soldierClass() == SOLDIER_CLASS_ADMINISTRATOR || pAttacker->roster().soldierClass() == SOLDIER_CLASS_BANDIT ) && gGameExternalOptions.sEnemyAdminCtHBonusPercent != 0)
		iChance += ((iChance * gGameExternalOptions.sEnemyAdminCtHBonusPercent) /100);
	else if (pAttacker->roster().soldierClass() == SOLDIER_CLASS_ARMY && gGameExternalOptions.sEnemyRegularCtHBonusPercent != 0)
		iChance += ((iChance * gGameExternalOptions.sEnemyRegularCtHBonusPercent) /100);
	else if (pAttacker->roster().soldierClass() == SOLDIER_CLASS_ELITE && gGameExternalOptions.sEnemyEliteCtHBonusPercent != 0)
		iChance += ((iChance * gGameExternalOptions.sEnemyEliteCtHBonusPercent) /100);
	//////////////////////////////////////////////////////////////////////////////////////

	// sevenfm: bonus for boxers for attacking from the back
	if (ubMode == HTH_MODE_PUNCH &&
		(pAttacker->status().flags() & SOLDIER_BOXER) &&
		(pDefender->status().flags() & SOLDIER_BOXER) &&
		iChance < 100 &&
		!pAttacker->perception().blindnessTurns() &&
		gAnimControl[pDefender->animationPlayback().state()].ubEndHeight > ANIM_PRONE &&
		(AIDirection(pAttacker->position().gridNo(), pDefender->position().gridNo()) == pDefender->position().direction() ||
		AIDirection(pAttacker->position().gridNo(), pDefender->position().gridNo()) == gOneCDirection[pDefender->position().direction()] ||
		AIDirection(pAttacker->position().gridNo(), pDefender->position().gridNo()) == gOneCCDirection[pDefender->position().direction()]))
	{
		iChance += (100 - iChance) / 2;
	}

	// sevenfm: reduce chance if attacker is blind
	if (IS_MERC_BODY_TYPE(pDefender) && (pAttacker->perception().blindnessTurns() || !SoldierToSoldierLineOfSightTest(pAttacker, pDefender, TRUE, CALC_FROM_ALL_DIRS)))
	{
		iChance = iChance / 4;
	}

	// MAKE SURE CHANCE TO HIT IS WITHIN DEFINED LIMITS
	// HEADROCK: I urinate on your Defined Limits! Power Rangers, Externalize!
	// Disclaimer: No offense meant, all in good fun ;)
	iChance = max(iChance, gGameExternalOptions.ubMinimumCTH);
	iChance = min(iChance, gGameExternalOptions.ubMaximumCTH);

	//NumMessage("ChanceToStab = ",chance);

	return (iChance);
}

UINT32 CalcChanceToStab(TacticalActor * pAttacker,TacticalActor *pDefender, INT16 ubAimTime)
{
	return( CalcChanceHTH( pAttacker, pDefender, ubAimTime, HTH_MODE_STAB ) );
}

UINT32 CalcChanceToPunch(TacticalActor *pAttacker, TacticalActor * pDefender, INT16 ubAimTime)
{
	return( CalcChanceHTH( pAttacker, pDefender, ubAimTime, HTH_MODE_PUNCH ) );
}

UINT32 CalcChanceToSteal(TacticalActor *pAttacker, TacticalActor * pDefender, INT16 ubAimTime)
{
	return( CalcChanceHTH( pAttacker, pDefender, ubAimTime, HTH_MODE_STEAL ) );
}


void ReloadWeapon( TacticalActor *pSoldier, UINT8 ubHandPos )
{
	// NB this is a cheat function, don't award experience

	if ( pSoldier->inventory()[ ubHandPos ].exists() == true )
	{
		pSoldier->inventory()[ ubHandPos ][0]->data.gun.ubGunShotsLeft = GetMagSize(&pSoldier->inventory()[ ubHandPos ]);
		// Dirty Bars
		if ( IsWeaponAttached(&pSoldier->inventory()[ ubHandPos ], IC_GUN) )
		{
			(*FindAttachedWeapon(&pSoldier->inventory()[ ubHandPos ], IC_GUN))[0]->data.gun.ubGunShotsLeft = GetMagSize(FindAttachedWeapon(&pSoldier->inventory()[ ubHandPos ], IC_GUN));
		}
		DirtyMercPanelInterface( pSoldier, DIRTYLEVEL1 );
	}
}

// Changed by ADB, rev 1513
//BOOLEAN IsGunWeaponModeCapable( TacticalActor *pSoldier, UINT8 ubHandPos , UINT8 bWpnMode)
BOOLEAN IsGunWeaponModeCapable( OBJECTTYPE* pObject, WeaponMode bWpnMode, TacticalActor *pSoldier )
{
	DebugMsg(TOPIC_JA2, DBG_LEVEL_3, String("IsGunWeaponModeCapable: weapon mode=%d",bWpnMode));

	// Flugente: if have a riflegrenade device attached, and that thing has a launchable grenade, block all other firing modes
	if ( HasAttachmentOfClass(pObject, AC_RIFLEGRENADE) )
	{
		OBJECTTYPE* pRifleGrenadeDeviceObj = FindAttachment_GrenadeLauncher(pObject);

		if ( pRifleGrenadeDeviceObj && FindLaunchableAttachment( pObject, pRifleGrenadeDeviceObj->usItem) )
		{
			if ( bWpnMode == WM_ATTACHED_GL )
			{				
				return TRUE;
			}
			else
				return FALSE;
		}
	}

	switch(bWpnMode)
	{
		case WM_NORMAL:
		//return (pSoldier->inventory()[ ubHandPos ].exists() == true && Item[ pSoldier->inventory()[ ubHandPos ].usItem ].usItemClass & IC_WEAPON && !Weapon[ pSoldier->inventory()[ ubHandPos ].usItem ].NoSemiAuto );  // Check for being a weapon....
		return (pObject->exists() == true && Item[ pObject->usItem ].usItemClass & IC_WEAPON && !Weapon[ pObject->usItem ].NoSemiAuto );  // Check for being a weapon....

		case WM_BURST:
		//return IsGunBurstCapable(pSoldier, ubHandPos, FALSE);
		return IsGunBurstCapable(pObject, FALSE, pSoldier);

		case WM_AUTOFIRE:
		//return ((IsGunAutofireCapable(pSoldier, ubHandPos) || Weapon[ pSoldier->inventory()[ ubHandPos ].usItem ].NoSemiAuto )&& !Item[pSoldier->inventory()[ubHandPos].usItem].grenadelauncher );
		return ((IsGunAutofireCapable(pObject) || Weapon[ pObject->usItem ].NoSemiAuto )&& !ItemIsGrenadeLauncher(pObject->usItem));

		case WM_ATTACHED_GL:
//		return (FindAttachment( &(pSoldier->inventory()[ubHandPos]), UNDER_GLAUNCHER ) != 0 && FindLaunchableAttachment( &(pSoldier->inventory()[ubHandPos]), UNDER_GLAUNCHER ) != 0 );

		//return (!Item[pSoldier->inventory()[ubHandPos].usItem].grenadelauncher &&  IsGrenadeLauncherAttached( &(pSoldier->inventory()[ubHandPos]) ) && FindLaunchableAttachment( &(pSoldier->inventory()[ubHandPos]), GetAttachedGrenadeLauncher( &(pSoldier->inventory()[ubHandPos]) )) != 0 );
		return ( (!ItemIsGrenadeLauncher(pObject->usItem) && !IsAttachmentClass(pObject->usItem, AC_RIFLEGRENADE) ) &&  IsGrenadeLauncherAttached( pObject ) && FindLaunchableAttachment( pObject, GetAttachedGrenadeLauncher( pObject )) != 0 );

		case WM_ATTACHED_GL_BURST:
			//return (!Item[pSoldier->inventory()[ubHandPos].usItem].grenadelauncher && IsGrenadeLauncherAttached( &(pSoldier->inventory()[ubHandPos]) ) && Weapon[GetAttachedGrenadeLauncher(&pSoldier->inventory()[ubHandPos])].ubShotsPerBurst > 0 && FindLaunchableAttachment( &(pSoldier->inventory()[ubHandPos]), GetAttachedGrenadeLauncher( &(pSoldier->inventory()[ubHandPos]))) != 0 );
			return ( (!ItemIsGrenadeLauncher(pObject->usItem) && !HasAttachmentOfClass( pObject, AC_RIFLEGRENADE ) ) && IsGrenadeLauncherAttached( pObject ) && Weapon[GetAttachedGrenadeLauncher(pObject)].ubShotsPerBurst > 0 && FindLaunchableAttachment( pObject, GetAttachedGrenadeLauncher( pObject)) != 0 );

		case WM_ATTACHED_GL_AUTO:
			return FALSE;
//			return (!Item[pSoldier->inventory()[ubHandPos].usItem].grenadelauncher && Weapon[GetAttachedGrenadeLauncher(&pSoldier->inventory()[ubHandPos])].bAutofireShotsPerFiveAP > 0 && FindLaunchableAttachment( &(pSoldier->inventory()[ubHandPos]), GetAttachedGrenadeLauncher( &(pSoldier->inventory()[ubHandPos]) ) != ITEM_NOT_FOUND );

		case WM_ATTACHED_UB:
			return (IsWeaponAttached( pObject, IC_GUN ) && !Weapon[FindAttachedWeapon(pObject, IC_GUN)->usItem].NoSemiAuto );

		case WM_ATTACHED_UB_BURST:
			return (IsWeaponAttached( pObject, IC_GUN ) && IsGunBurstCapable(FindAttachedWeapon(pObject, IC_GUN), FALSE, pSoldier));

		case WM_ATTACHED_UB_AUTO:
			return (IsWeaponAttached( pObject, IC_GUN ) && (IsGunAutofireCapable(FindAttachedWeapon(pObject, IC_GUN)) || Weapon[FindAttachedWeapon(pObject, IC_GUN)->usItem].NoSemiAuto));

		case WM_ATTACHED_BAYONET:
			return IsWeaponAttached( pObject, IC_BLADE );

		default:
		return FALSE;
	}
}

// Changed by ADB, rev 1513
//BOOLEAN IsGunAutofireCapable( TacticalActor *pSoldier, UINT8 ubHandPos )
BOOLEAN IsGunAutofireCapable( OBJECTTYPE* pObject )
{
	BOOLEAN fCapable = FALSE;

	//if ( pSoldier->inventory()[ ubHandPos ].exists() == true )
	if ( pObject->exists() == true )
	{
		// ATE: Check for being a weapon....
		//if ( Item[ pSoldier->inventory()[ ubHandPos ].usItem ].usItemClass & IC_WEAPON )
		if ( Item[ pObject->usItem ].usItemClass & IC_WEAPON )
		{
			//if ( GetAutofireShotsPerFiveAPs(&pSoldier->inventory()[ ubHandPos ]) > 0 )
			if ( GetAutofireShotsPerFiveAPs(pObject) > 0 )
			{
				fCapable = TRUE;
			}
		}
	}

	return( fCapable );
}

// Changed by ADB, rev 1513
//BOOLEAN IsGunBurstCapable( TacticalActor *pSoldier, UINT8 ubHandPos , BOOLEAN fNotify )
BOOLEAN IsGunBurstCapable(OBJECTTYPE* pObject, BOOLEAN fNotify, TacticalActor* pSoldier )
{
	BOOLEAN fCapable = FALSE;

	//if ( pSoldier->inventory()[ ubHandPos ].exists() == true )
	if ( pObject->exists() == true )
	{
		// ATE: Check for being a weapon....
		//if ( Item[ pSoldier->inventory()[ ubHandPos ].usItem ].usItemClass & IC_WEAPON )
		if ( Item[ pObject->usItem ].usItemClass & IC_WEAPON )
		{
			//if ( GetShotsPerBurst(&pSoldier->inventory()[ ubHandPos ]) > 0 )
			if ( GetShotsPerBurst(pObject) > 0 )
			{
				fCapable = TRUE;

				// Flugente: if we only get burst capability by fanning the hammer, check whether we can use that in the first place
				if ( gGameOptions.fNewTraitSystem && gSkillTraitValues.fCanFanTheHammer && Weapon[pObject->usItem].fBurstOnlyByFanTheHammer )
				{
					fCapable = FALSE;

					if ( pSoldier && 
						pSoldier->attackSelection().scopeMode() == USE_ALT_WEAPON_HOLD &&
						NUM_SKILL_TRAITS( pSoldier, GUNSLINGER_NT ) > 0 &&
						!pSoldier->inventory()[SECONDHANDPOS].exists() )
					{
						fCapable = TRUE;
					}
				}
			}
		}
	}

	//ADB fNotify is always false, so notify and pSoldier are not necessary parameters
	if ( fNotify && !fCapable && pSoldier != NULL )
	{
			//ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, Message[ STR_NOT_BURST_CAPABLE ], pSoldier->GetName() );
		ScreenMsg( FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, Message[ STR_NOT_BURST_CAPABLE ], pSoldier->GetName() );
	}

	return( fCapable );
}

void HandleTacticalEffectsOfEquipmentChange( TacticalActor *pSoldier, UINT32 uiInvPos, UINT16 usOldItem, UINT16 usNewItem )
{
	(void)TryHandleTacticalEffectsOfEquipmentChange(
		pSoldier, uiInvPos, usOldItem, usNewItem);
}

SimulationCommandDispatchResult TryHandleTacticalEffectsOfEquipmentChange(
	TacticalActor *pSoldier, UINT32 uiInvPos, UINT16 usOldItem, UINT16 usNewItem)
{
#ifdef ADB_TODO
	SetBurstAndAutoFireMode(pSoldier, GetWeaponMode(&pSoldier->inventory()[uiInvPos]));
#endif
	TacticalWeaponConfigurationResult configuration{};
	bool completesHandItemChange = false;
	(void)ResolveEquipmentTacticalWeaponConfiguration(
		*pSoldier, uiInvPos, usOldItem, usNewItem,
		configuration, completesHandItemChange);
	return TryDispatchSystemApplyWeaponConfigurationCommand(
		GetJa2TacticalEntityId(*pSoldier), configuration,
		TacticalWeaponConfigurationCause::EquipmentChanged,
		TacticalWeaponConfigurationPostApplyPolicy::None,
		completesHandItemChange
			? TacticalWeaponConfigurationContinuation::
				CompleteHandItemChange
			: TacticalWeaponConfigurationContinuation::
				CompleteEquipmentChange,
		{}, TacticalNoTargetGrid, 0,
		pSoldier->inventory()[HANDPOS].usItem,
		usOldItem, usNewItem, uiInvPos);
}

void CompleteEquipmentTacticalEffects(
	TacticalActor& soldier,
	UINT32 inventoryPosition,
	UINT16 oldItem,
	UINT16 newItem,
	bool refreshHandItem)
{
	if (refreshHandItem)
		(void)TacticalActorRangedActions::refreshAfterHandItemChange(
			soldier, oldItem, newItem);
	// if he is loaded tactically
	if ( soldier.roster().inSector() )
	{
		// if this is head gear
		if ( inventoryPosition == HEAD1POS ||
			inventoryPosition == HEAD2POS )
		{
			// Could be because of GOGGLES change...	Re-create light...
			(void)TacticalActorLighting::destroyPersonalLight(
				soldier);
			(void)TacticalActorLighting::positionPersonalLight(
				soldier);
		}
	}
	if (AM_A_ROBOT((&soldier)) && gGameOptions.fNewTraitSystem )
	{
		const INT8 targetingSkill = Item[oldItem].bRobotTargetingSkillGrant;
		const INT8 chassisSkill = Item[oldItem].bRobotChassisSkillGrant;
		const INT8 utilitySkill = Item[oldItem].bRobotUtilitySkillGrant;
		for (int a = 0; a < 30; ++a)
		{
			if (targetingSkill > 0)
			{
				if (soldier.statistics().skillTrait(a) == targetingSkill)
					soldier.statistics().skillTrait(a) = 0;

				if (gMercProfiles[soldier.identity().profile()].bSkillTraits[a] == targetingSkill)
					gMercProfiles[soldier.identity().profile()].bSkillTraits[a] = 0;
			}

			if (chassisSkill > 0)
			{
				if (soldier.statistics().skillTrait(a) == chassisSkill)
					soldier.statistics().skillTrait(a) = 0;

				if (gMercProfiles[soldier.identity().profile()].bSkillTraits[a] == chassisSkill)
					gMercProfiles[soldier.identity().profile()].bSkillTraits[a] = 0;
			}

			if (utilitySkill > 0)
			{
				if (soldier.statistics().skillTrait(a) == utilitySkill)
					soldier.statistics().skillTrait(a) = 0;

				if (gMercProfiles[soldier.identity().profile()].bSkillTraits[a] == utilitySkill)
					gMercProfiles[soldier.identity().profile()].bSkillTraits[a] = 0;
			}
		}
	}
}


INT32 CalcMaxTossRange( TacticalActor * pSoldier, UINT16 usItem, BOOLEAN fArmed, OBJECTTYPE* pObject)
{
	DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"calcmaxtossrange");
	INT32 iRange = 0;
	UINT16	usSubItem = NOTHING;
	UINT16 itemWeight;

	if ( EXPLOSIVE_GUN( usItem ) )
	{
		// oops! return value in weapons table
		return( GetModifiedGunRange(usItem) / CELL_X_SIZE );
	}

	// if item's fired mechanically
	// ATE: If we are sent in a LAUNCHABLE, get the LAUCNHER, and sub ONLY if we are armed...
	//MM: this only works if every launcher for a given launchable has the same range!!
	//usSubItem = GetLauncherFromLaunchable( usItem );
	//MM: So instead, let's look at the soldier's hand, and check his gun for an underbarrel GL
	if ( fArmed )
	{
		OBJECTTYPE *pObj = TacticalActorEquipment::usedWeapon(*pSoldier, &pSoldier->inventory()[pSoldier->attackSelection().hand()] );
		if ( pObj != NULL )
		{
			if ( Item[pObj->usItem].usItemClass & IC_LAUNCHER )
			{
				usSubItem = pObj->usItem;
			}
			else if ( Item[pObj->usItem].usItemClass & IC_GUN )
			{
				usSubItem = GetAttachedGrenadeLauncher(pObj);
			}
		}
	}

	if ( fArmed && usSubItem != NOTHING )
	{
		usItem = usSubItem;
	}

	if ( (Item[ usItem ].usItemClass & IC_LAUNCHER) && fArmed )
	{
		// this function returns range in tiles so, stupidly, we have to divide by 10 here
		iRange = GetModifiedGunRange(usItem) / CELL_X_SIZE;
	}
	else
	{
		// sevenfm: calculate total weight of object with all attachments
		if ( pObject )
			itemWeight = CalculateObjectWeight(pObject);
		else
			itemWeight=Item[usItem].ubWeight;

		if (ItemIsUnaerodynamic(usItem))
		{
			DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"calcmaxtossrange: not aerodynamic");
			iRange = 1;
		}
		// sevenfm: this formula should be used only for hand grenades and not launched grenades
		else if ( (Item[ usItem ].usItemClass & IC_GRENADE) && Item[usItem].ubCursor == TOSSCURS)
		{		
			DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"calcmaxtossrange: grenade");
			// start with the range based on the soldier's strength and the item's weight
			// Altered by Digicrab on 14 March, 2004
			// Reversed a Ja2Gold change that made grenades of weight 3 or more have the same throw distance as those of weight 3.
			INT32 iThrowingStrength = ( EffectiveStrength( pSoldier, FALSE ) * 2 + 100 ) / 3;
			// sevenfm: changed weight ratio from 3 to 2.5, also new formula will give more steps of range
			//iRange = 2 + ( iThrowingStrength / (3 + itemWeight / 3 ));
			iRange = 2 + ( iThrowingStrength * 5 ) / ( 15 + itemWeight * 2 );
		}
		else
		{	// not as aerodynamic!
			// start with the range based on the soldier's strength and the item's weight
			iRange = 2 + ( ( EffectiveStrength( pSoldier, FALSE ) / ( 5 + itemWeight) ) );
		}

		// sevenfm: for grenades and aerodynamic items - apply modifier
		if ( !ItemIsUnaerodynamic(usItem))
			iRange = (INT32)( iRange * gItemSettings.fRangeModifierGrenade );

		// adjust for thrower's remaining breath (lose up to 1/2 of range)
		// sevenfm changed max breath value to pSoldier->vitals().maximumBreath()
		//iRange -= (iRange * (100 - pSoldier->vitals().breath())) / 200;
		iRange -= (iRange * ( pSoldier->vitals().maximumBreath() - pSoldier->vitals().breath())) / 200;

		////////////////////////////////////////////////////////////////////////////////////////////////
		// SANDRO - old/new traits
		if( gGameOptions.fNewTraitSystem ) 
		{
			if ( (Item[ usItem ].usItemClass & IC_THROWING_KNIFE) && (HAS_SKILL_TRAIT( pSoldier, THROWING_NT )) )
			{
				// better max range due to expertise
				iRange += ((iRange * gSkillTraitValues.ubTHBladesMaxRange ) / 100);
			}
			// sevenfm: add range only for hand grenades and not launched grenades
			else if ( (Item[ usItem ].usItemClass == IC_GRENADE) && Item[usItem].ubCursor == TOSSCURS && HAS_SKILL_TRAIT( pSoldier, THROWING_NT ) )
			{
				// better max range due to expertise
				iRange += ((iRange * gSkillTraitValues.ubTHMaxRangeToThrowGrenades) / 100);
			}
		}
		else
		{
			if ( HAS_SKILL_TRAIT( pSoldier, THROWING_OT ) )
			{
				// better max range due to expertise
				iRange = iRange * (100 + gbSkillTraitBonus[THROWING_OT] * NUM_SKILL_TRAITS( pSoldier, THROWING_OT ) ) / 100;
			}		
		}
		////////////////////////////////////////////////////////////////////////////////////////////////

		// Adjust for thrower's stance
		if (gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight < ANIM_STAND)
		{
			// For now we just assume the thrower is crouched since we don't allow prone tossing at the moment
			// So dock 30% from the distance
			iRange = (iRange * 70) / 100;
		}
	}

	if (iRange < 1)
	{
		iRange = 1;
	}

	DebugMsg (TOPIC_JA2,DBG_LEVEL_3,"calcmaxtossrange done");
	return( iRange );
}


UINT32 CalcThrownChanceToHit(TacticalActor *pSoldier, INT32 sGridNo, INT16 ubAimTime, UINT8 ubAimPos )
{
	// rftr: unactivated turncoats intentionally try to miss
	if (gSkillTraitValues.fCOTurncoats && pSoldier && (pSoldier->featureFlags().secondaryFlags() & SOLDIER_TURNCOAT))
		return gGameExternalOptions.ubMinimumCTH;

	INT32 iChance, iMaxRange, iRange;
	UINT16	usHandItem;
	INT8 bPenalty, bBandaged;

	if ( pSoldier->attackSelection().weaponMode() == WM_ATTACHED_GL || pSoldier->attackSelection().weaponMode() == WM_ATTACHED_GL_BURST || pSoldier->attackSelection().weaponMode() == WM_ATTACHED_GL_AUTO )
	{
		usHandItem = GetAttachedGrenadeLauncher (&pSoldier->inventory()[HANDPOS]);// UNDER_GLAUNCHER;
	}
	else
	{
		usHandItem = pSoldier->inventory()[HANDPOS].usItem;
	}

/*
	// CJC: Grenade Launchers don't fire in a straight line!
	#ifdef BETAVERSION
	if (usHandItem == GLAUNCHER)
	{
		PopMessage("CalcThrownChanceToHit: DOESN'T WORK ON GLAUNCHERs!");
		return(0);
	}
	#endif
*/

	if ( Item[ usHandItem ].usItemClass != IC_LAUNCHER && pSoldier->attackSelection().weaponMode() != WM_ATTACHED_GL && pSoldier->attackSelection().weaponMode() != WM_ATTACHED_GL_BURST && pSoldier->attackSelection().weaponMode() != WM_ATTACHED_GL_AUTO )
	{
		// PHYSICALLY THROWN arced projectile (ie. grenade)
		// for lack of anything better, base throwing accuracy on dex & marskmanship
		iChance = ( EffectiveDexterity( pSoldier, FALSE ) + EffectiveMarksmanship( pSoldier ) ) / 2;
		////////////////////////////////////////////////////////////////////////////////////////////////
		// SANDRO - old/new traits
		if ( gGameOptions.fNewTraitSystem )
		{
			// throwing trait helps out on grenades and knives
			if ( Item[ usHandItem ].usItemClass == IC_THROWING_KNIFE )
			{
				iChance += gSkillTraitValues.bCtHModifierThrowingKnives; // -15% for untrained mercs

				if ( HAS_SKILL_TRAIT( pSoldier, THROWING_NT ) )
					iChance += (gSkillTraitValues.ubTHBladesCtHBonus + (gSkillTraitValues.ubTHBladesCtHBonusPerClick * pSoldier->aiPlanning().aimTime()) );
			}
			else
			{
				iChance += gSkillTraitValues.bCtHModifierThrowingGrenades; // -10% for untrained mercs
				if ( HAS_SKILL_TRAIT( pSoldier, THROWING_NT ) )
					iChance += gSkillTraitValues.ubTHCtHWhenThrowingGrenades;
			}
		}
		else
		{
			if ( HAS_SKILL_TRAIT( pSoldier, THROWING_OT ) )
				iChance += gbSkillTraitBonus[THROWING_OT] * NUM_SKILL_TRAITS( pSoldier, THROWING_OT );
		}
		////////////////////////////////////////////////////////////////////////////////////////////////
	}
	else
	{

		// MECHANICALLY FIRED arced projectile (ie. mortar), need brains & know-how
		iChance = ( EffectiveDexterity( pSoldier, FALSE ) + EffectiveMarksmanship( pSoldier ) + EffectiveWisdom( pSoldier ) + (pSoldier->statistics().experienceLevel() * 10) ) / 4;

		////////////////////////////////////////////////////////////////////////////////////////////////
		// sevenfm: apply penalty to enemy/militia only if traits can be assigned to compensate
		// otherwise AI will not be able to shoot because of extremely low CTH
		if (pSoldier->roster().team() == OUR_TEAM ||
			pSoldier->roster().team() == ENEMY_TEAM && gGameExternalOptions.fAssignTraitsToEnemy ||
			pSoldier->roster().team() == MILITIA_TEAM && gGameExternalOptions.fAssignTraitsToMilitia)
		{
			// SANDRO - old/new traits
			if (gGameOptions.fNewTraitSystem)
			{
				if (ItemIsMortar(usHandItem))
				{
					if (HAS_SKILL_TRAIT(pSoldier, HEAVY_WEAPONS_NT))
						iChance += gSkillTraitValues.sCtHModifierMortar * max(0, 100 - gSkillTraitValues.ubHWMortarCtHPenaltyReduction * NUM_SKILL_TRAITS(pSoldier, HEAVY_WEAPONS_NT)) / 100;
					else
						iChance += gSkillTraitValues.sCtHModifierMortar; // -60% for untrained mercs
				}
				else
				{
					iChance += gSkillTraitValues.bCtHModifierGrenadeLaunchers; // -25% for untrained mercs

					if (HAS_SKILL_TRAIT(pSoldier, HEAVY_WEAPONS_NT))
						iChance += gSkillTraitValues.ubHWBonusCtHGrenadeLaunchers * NUM_SKILL_TRAITS(pSoldier, HEAVY_WEAPONS_NT); // +25% per trait - SANDRO
				}
			}
			else
			{
				// This feature is available only if not having new traits on - SANDRO
				// Also.. this was moved here before the Heavy Weapons bonus
				// HEADROCK HAM 3.2: External divisor for CTH with mortars, now that they are more prevalent in the battlefield.
				if (ItemIsMortar(usHandItem))
				{
					iChance = iChance / gGameExternalOptions.ubMortarCTHDivisor;
				}

				// heavy weapons trait helps out
				if (HAS_SKILL_TRAIT(pSoldier, HEAVY_WEAPS_OT))
				{
					iChance += gbSkillTraitBonus[HEAVY_WEAPS_OT] * NUM_SKILL_TRAITS(pSoldier, HEAVY_WEAPS_OT);
				}
			}
		}
		////////////////////////////////////////////////////////////////////////////////////////////////
	}

	if ( UsingNewCTHSystem() == false && pSoldier->fireControl().burstCounter() )
	{
		int iPenalty = ( Weapon[usHandItem].ubBurstPenalty
			- GetBurstToHitBonus(&pSoldier->inventory()[HANDPOS], gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight == ANIM_PRONE) )
			* (pSoldier->fireControl().burstCounter() - 1);

		// SAMDRO - shooting dual bursts is somehow harder to control
		if ( TacticalActorWeaponHandling::isValidSecondHandBurst(*pSoldier) )
		{
			iPenalty = iPenalty*6/5; // +10% 
		}
		// halve the penalty for people with the autofire trait
		/////////////////////////////////////////////////////////////////////////
		// SANDRO - old/new traits
		if ( gGameOptions.fNewTraitSystem ) 
		{
			if ( HAS_SKILL_TRAIT( pSoldier, AUTO_WEAPONS_NT ) )
			{
				iPenalty = max(0, ((iPenalty * (100 - gSkillTraitValues.ubAWAutoFirePenaltyReduction * NUM_SKILL_TRAITS( pSoldier, AUTO_WEAPONS_NT )))/100));
			}
		}
		else
		{
			if ( HAS_SKILL_TRAIT( pSoldier, AUTO_WEAPS_OT ) )
			{
				iPenalty /= 2 * NUM_SKILL_TRAITS( pSoldier, AUTO_WEAPS_OT );
			}
		}
		/////////////////////////////////////////////////////////////////////////
		iChance -= iPenalty;
	}

	// modify based on morale
	iChance += GetMoraleModifier( pSoldier );

	// modify by fatigue
	iChance -= GetSkillCheckPenaltyForFatigue( pSoldier, iChance );

	// if shooting same target from same position as the last shot
	if (sGridNo == pSoldier->targeting().lastGridNo())
	{
		iChance += AIM_BONUS_SAME_TARGET;		// give a bonus to hit
	}

	// ADJUST FOR EXTRA AIMING TIME
	if (ubAimTime)
	{
		iChance += (AIM_BONUS_PER_AP * ubAimTime); // bonus for every pt of aiming
	}

/*
	if (!pSoldier->human)	// if this is a computer AI controlled enemy
	{
		iChance += Diff[DIFF_ENEMY_TO_HIT_MOD][GameOption[ENEMYDIFFICULTY]];
	}
*/

	// if shooter is being affected by gas
	if ( pSoldier->status().flags() & SOLDIER_GASSED )
	{
		iChance -= AIM_PENALTY_GASSED;
	}

	// if shooter is being bandaged at the same time, his concentration is off
	if (pSoldier->service().hasProviders())
	{
	  iChance -= AIM_PENALTY_GETTINGAID;
	}

	// if shooter is still in shock
	if (pSoldier->suppression().shock())
	{
		iChance -= (pSoldier->suppression().shock() * AIM_PENALTY_PER_SHOCK);
	}

	// calculate actual range (in world units)
	iRange = GetRangeInCellCoordsFromGridNoDiff( pSoldier->position().gridNo(), sGridNo );

	//NumMessage("ACTUAL RANGE = ",range);

	// Snap: Use tohitbonus or aimbonus instead
	/*if ( GetDayVisionRangeBonus (pSoldier) >0) // pSoldier->inventory()[HEAD1POS].usItem == SUNGOGGLES || pSoldier->inventory()[HEAD2POS].usItem == SUNGOGGLES)
	{
		// decrease effective range by 10% when using sungoggles (w or w/o scope)
		iRange -= iRange / 10;	//basically, +1% to hit per every 2 squares
	}*/

	//NumMessage("EFFECTIVE RANGE = ",range);

	// ADJUST FOR RANGE

	if (ItemIsMortar(usHandItem) && iRange < MIN_MORTAR_RANGE)
	{
		return(0);
	}
	else
	{
		iMaxRange = CalcMaxTossRange( pSoldier, usHandItem , TRUE , &pSoldier->inventory()[HANDPOS]) * CELL_X_SIZE;

		//NumMessage("MAX RANGE = ",maxRange);

		// bonus if range is less than 1/2 maximum range, penalty if it's more

		// bonus is 50% at range 0, -50% at maximum range

		iChance += 50 * 2 * ( (iMaxRange / 2) - iRange ) / iMaxRange;
		//iChance += ((iMaxRange / 2) - iRange);		// increments of 1% per pixel

		// IF TARGET IS BEYOND MAXIMUM THROWING RANGE
		if (iRange > iMaxRange)
		{
			// the object CAN travel that far if not blocked, but it's NOT accurate!
			iChance /= 2;
		}
	}

	// IF CHANCE EXISTS, BUT ATTACKER IS INJURED
	if ((iChance > 0) && (pSoldier->vitals().health() < pSoldier->vitals().maximumHealth()))
	{
		// if bandaged, give 1/2 of the bandaged life points back into equation
		bBandaged = pSoldier->vitals().maximumHealth() - pSoldier->vitals().health() - pSoldier->vitals().bleeding();

		// injury penalty is based on % damage taken (max 2/3rds iChance)
		bPenalty = (2 * iChance * (pSoldier->vitals().maximumHealth() - pSoldier->vitals().health() + (bBandaged / 2))) /
			 (3 * pSoldier->vitals().maximumHealth());

		// for mechanically-fired projectiles, reduce penalty in half
		if ( Item[ usHandItem ].usItemClass == IC_LAUNCHER )
		{
			bPenalty /= 2;
		}

		// reduce injury penalty due to merc's experience level (he can take it!)
		iChance -= (bPenalty * (100 - (10 * ( EffectiveExpLevel( pSoldier ) - 1)))) / 100;
	}

	// IF CHANCE EXISTS, BUT ATTACKER IS LOW ON BREATH
	if ((iChance > 0) && (pSoldier->vitals().breath() < 100))
	{
		// breath penalty is based on % breath missing (max 1/2 iChance)
		bPenalty = (iChance * (100 - pSoldier->vitals().breath())) / 200;

		// for mechanically-fired projectiles, reduce penalty in half
		if ( Item[ usHandItem ].usItemClass == IC_LAUNCHER )
			bPenalty /= 2;

		// reduce breath penalty due to merc's dexterity (he can compensate!)
		iChance -= (bPenalty * (100 - ( EffectiveDexterity( pSoldier, FALSE ) - 10))) / 100;
	}

	// if iChance exists, but it's a mechanical item being used
	if ((iChance > 0) && (Item[ usHandItem ].usItemClass == IC_LAUNCHER ))
		// reduce iChance to hit DIRECTLY by the item's working condition
		iChance = (iChance * WEAPON_STATUS_MOD(pSoldier->inventory()[HANDPOS][0]->data.objectStatus)) / 100;

	// HEADROCK HAM 3.2: External divisor for CTH with mortars, now that they are more prevalent in the battlefield.
	// SANDRO - moved this up
	//if ( Item[ usHandItem ].mortar )
	//{
	//	iChance = iChance / gGameExternalOptions.ubMortarCTHDivisor;
	//}

	////////////////////////////////////////////////////////////////////////////////////
	// SANDRO - Bonus CtH for Militia
	if (pSoldier->roster().soldierClass() == SOLDIER_CLASS_GREEN_MILITIA && gGameExternalOptions.sGreenMilitiaCtHBonusPercent != 0)
		iChance += ((iChance * gGameExternalOptions.sGreenMilitiaCtHBonusPercent) /100);
	else if (pSoldier->roster().soldierClass() == SOLDIER_CLASS_REG_MILITIA && gGameExternalOptions.sRegularMilitiaCtHBonusPercent != 0)
		iChance += ((iChance * gGameExternalOptions.sRegularMilitiaCtHBonusPercent) /100);
	else if (pSoldier->roster().soldierClass() == SOLDIER_CLASS_ELITE_MILITIA && gGameExternalOptions.sVeteranMilitiaCtHBonusPercent != 0)
		iChance += ((iChance * gGameExternalOptions.sVeteranMilitiaCtHBonusPercent) /100);
	// bonus for enemy
	else if ( ( pSoldier->roster().soldierClass() == SOLDIER_CLASS_ADMINISTRATOR || pSoldier->roster().soldierClass() == SOLDIER_CLASS_BANDIT ) && gGameExternalOptions.sEnemyAdminCtHBonusPercent != 0)
		iChance += ((iChance * gGameExternalOptions.sEnemyAdminCtHBonusPercent) /100);
	else if (pSoldier->roster().soldierClass() == SOLDIER_CLASS_ARMY && gGameExternalOptions.sEnemyRegularCtHBonusPercent != 0)
		iChance += ((iChance * gGameExternalOptions.sEnemyRegularCtHBonusPercent) /100);
	else if (pSoldier->roster().soldierClass() == SOLDIER_CLASS_ELITE && gGameExternalOptions.sEnemyEliteCtHBonusPercent != 0)
		iChance += ((iChance * gGameExternalOptions.sEnemyEliteCtHBonusPercent) /100);
	//////////////////////////////////////////////////////////////////////////////////////

	// What's with all these defined limits? Let's think out of the box for a minute, shall we?
	// HEADROCK (HAM): externalized, effective immediately.
	if (iChance < gGameExternalOptions.ubMinimumCTH)
		iChance = gGameExternalOptions.ubMinimumCTH;
	else
	{
		// HEADROCK (HAM): Externalized maximum to JA2_OPTIONS.INI
		//if (iChance > MAXCHANCETOHIT)
		//	iChance = MAXCHANCETOHIT;
		if (iChance > gGameExternalOptions.ubMaximumCTH)
			iChance = gGameExternalOptions.ubMaximumCTH;
	}


	//NumMessage("ThrownChanceToHit = ",iChance);
	return (iChance);
}

TacticalWeaponConfigurationResult CaptureTacticalWeaponConfiguration(
	const TacticalActor& soldier) noexcept
{
	return TacticalWeaponConfigurationResult{
		soldier.attackSelection().weaponMode(),
		soldier.attackSelection().scopeMode(),
		soldier.fireControl().burstCounter(),
		soldier.fireControl().autofireShots(),
		soldier.fireControl().barrelMode(),
		soldier.aiPlanning().shownAimTime(),
		soldier.fireControl().delaysGrenadeLauncherExplosion(),
		false};
}

namespace
{
void SelectSingleShot(TacticalWeaponConfigurationResult& result) noexcept
{
	result.burstCounter = 0;
	result.autofireShots = 0;
	result.resetAutofireBulletInitialization = false;
}

void SelectBurst(TacticalWeaponConfigurationResult& result) noexcept
{
	result.burstCounter = 1;
	result.autofireShots = 0;
	result.resetAutofireBulletInitialization = false;
}

void SelectAutofire(
	TacticalWeaponConfigurationResult& result,
	bool resetInitialization) noexcept
{
	result.burstCounter = 1;
	result.autofireShots = 1;
	result.resetAutofireBulletInitialization = resetInitialization;
}

bool IsBurstCapableAtScope(
	OBJECTTYPE* object,
	TacticalActor& soldier,
	INT8 scopeMode)
{
	if (!object || !object->exists() ||
		!(Item[object->usItem].usItemClass & IC_WEAPON) ||
		GetShotsPerBurst(object) == 0)
		return false;
	if (!gGameOptions.fNewTraitSystem ||
		!gSkillTraitValues.fCanFanTheHammer ||
		!Weapon[object->usItem].fBurstOnlyByFanTheHammer)
		return true;
	return scopeMode == USE_ALT_WEAPON_HOLD &&
		NUM_SKILL_TRAITS(&soldier, GUNSLINGER_NT) > 0 &&
		!soldier.inventory()[SECONDHANDPOS].exists();
}

bool IsWeaponModeCapableAtScope(
	OBJECTTYPE* object,
	WeaponMode mode,
	TacticalActor& soldier,
	INT8 scopeMode)
{
	if (!object) return false;
	if (HasAttachmentOfClass(object, AC_RIFLEGRENADE))
	{
		OBJECTTYPE* device = FindAttachment_GrenadeLauncher(object);
		if (device && FindLaunchableAttachment(object, device->usItem))
			return mode == WM_ATTACHED_GL;
	}
	switch (mode)
	{
		case WM_NORMAL:
			return object->exists() &&
				(Item[object->usItem].usItemClass & IC_WEAPON) &&
				!Weapon[object->usItem].NoSemiAuto;
		case WM_BURST:
			return IsBurstCapableAtScope(
				object, soldier, scopeMode);
		case WM_AUTOFIRE:
			return (IsGunAutofireCapable(object) ||
					Weapon[object->usItem].NoSemiAuto) &&
				!ItemIsGrenadeLauncher(object->usItem);
		case WM_ATTACHED_GL:
			return !ItemIsGrenadeLauncher(object->usItem) &&
				!IsAttachmentClass(object->usItem, AC_RIFLEGRENADE) &&
				IsGrenadeLauncherAttached(object) &&
				FindLaunchableAttachment(
					object, GetAttachedGrenadeLauncher(object));
		case WM_ATTACHED_GL_BURST:
			return !ItemIsGrenadeLauncher(object->usItem) &&
				!HasAttachmentOfClass(object, AC_RIFLEGRENADE) &&
				IsGrenadeLauncherAttached(object) &&
				Weapon[GetAttachedGrenadeLauncher(object)].ubShotsPerBurst > 0 &&
				FindLaunchableAttachment(
					object, GetAttachedGrenadeLauncher(object));
		case WM_ATTACHED_GL_AUTO:
			return false;
		case WM_ATTACHED_UB:
			return IsWeaponAttached(object, IC_GUN) &&
				!Weapon[FindAttachedWeapon(object, IC_GUN)->usItem].NoSemiAuto;
		case WM_ATTACHED_UB_BURST:
			return IsWeaponAttached(object, IC_GUN) &&
				IsBurstCapableAtScope(
					FindAttachedWeapon(object, IC_GUN), soldier, scopeMode);
		case WM_ATTACHED_UB_AUTO:
			return IsWeaponAttached(object, IC_GUN) &&
				(IsGunAutofireCapable(
					FindAttachedWeapon(object, IC_GUN)) ||
					Weapon[FindAttachedWeapon(
						object, IC_GUN)->usItem].NoSemiAuto);
		case WM_ATTACHED_BAYONET:
			return IsWeaponAttached(object, IC_BLADE);
		case NUM_WEAPON_MODES:
			return false;
	}
	return false;
}

void SelectFireControlForMode(
	TacticalWeaponConfigurationResult& result,
	bool resetAutofireInitialization) noexcept
{
	if (result.weaponMode == WM_AUTOFIRE ||
		result.weaponMode == WM_ATTACHED_GL_AUTO ||
		result.weaponMode == WM_ATTACHED_UB_AUTO)
		SelectAutofire(result, resetAutofireInitialization);
	else if (result.weaponMode == WM_BURST ||
		result.weaponMode == WM_ATTACHED_GL_BURST ||
		result.weaponMode == WM_ATTACHED_UB_BURST)
		SelectBurst(result);
	else
		SelectSingleShot(result);
}

bool ResolveNextWeaponConfigurationFrom(
	TacticalActor& soldier,
	TacticalWeaponConfigurationResult& result)
{
	if (!soldier.inventory()[HANDPOS].exists() ||
		(gAnimControl[soldier.animationPlayback().state()].uiFlags &
			ANIM_FIRE) != 0)
		return false;
	OBJECTTYPE& hand = soldier.inventory()[HANDPOS];
	if (((result.weaponMode == WM_ATTACHED_GL ||
			result.weaponMode == WM_ATTACHED_GL_BURST ||
			result.weaponMode == WM_ATTACHED_GL_AUTO) ||
			(Item[hand.usItem].usItemClass & IC_LAUNCHER &&
				!ItemIsRocketLauncher(hand.usItem))) &&
		!result.grenadeLauncherDelay &&
		!gGameExternalOptions.fDelayedGrenadeExplosion)
	{
		result.grenadeLauncherDelay = true;
	}
	else
	{
		result.grenadeLauncherDelay = false;
		result.barrelMode = max(1, result.barrelMode);
		const UINT8 nextBarrel =
			GetNextBarrelMode(hand.usItem, result.barrelMode);
		if (nextBarrel > result.barrelMode)
		{
			result.barrelMode = nextBarrel;
		}
		else
		{
			result.barrelMode = nextBarrel;
			do
			{
				++result.weaponMode;
				if (result.weaponMode == NUM_WEAPON_MODES)
				{
					result.weaponMode = Weapon[hand.usItem].NoSemiAuto
						? WM_AUTOFIRE : WM_NORMAL;
					if (HasAttachmentOfClass(&hand, AC_RIFLEGRENADE))
					{
						OBJECTTYPE* device =
							FindAttachment_GrenadeLauncher(&hand);
						if (device && FindLaunchableAttachment(
								&hand, device->usItem))
							result.weaponMode = WM_ATTACHED_GL;
					}
				}
			}
			while (!IsWeaponModeCapableAtScope(
				&hand, static_cast<WeaponMode>(result.weaponMode),
				soldier, result.scopeMode) &&
				result.weaponMode != WM_NORMAL);
		}
	}
	SelectFireControlForMode(result, true);
	return true;
}

bool HasInvalidAttachedMode(const TacticalActor& soldier)
{
	const INT8 mode = soldier.attackSelection().weaponMode();
	OBJECTTYPE* hand = const_cast<OBJECTTYPE*>(
		&soldier.inventory()[HANDPOS]);
	return ((mode == WM_ATTACHED_GL || mode == WM_ATTACHED_GL_BURST ||
			mode == WM_ATTACHED_GL_AUTO) &&
			!IsGrenadeLauncherAttached(hand)) ||
		((mode == WM_ATTACHED_UB || mode == WM_ATTACHED_UB_BURST ||
			mode == WM_ATTACHED_UB_AUTO) &&
			!IsWeaponAttached(hand, IC_GUN)) ||
		(mode == WM_ATTACHED_BAYONET &&
			!IsWeaponAttached(hand, IC_BLADE));
}

void SelectDualWeaponScope(
	TacticalActor& soldier,
	TacticalWeaponConfigurationResult& result)
{
	std::map<INT8, OBJECTTYPE*> scopes;
	GetScopeLists(&soldier, &soldier.inventory()[HANDPOS], scopes);
	for (const auto& entry : scopes)
	{
		if (!entry.second) break;
		result.scopeMode = entry.first;
	}
}
}

TacticalWeaponConfigurationResult ResolveDefaultTacticalWeaponConfiguration(
	const TacticalActor& soldier,
	UINT16 handItem) noexcept
{
	TacticalWeaponConfigurationResult result =
		CaptureTacticalWeaponConfiguration(soldier);
	if (!Weapon[handItem].NoSemiAuto)
	{
		result.weaponMode = WM_NORMAL;
		SelectSingleShot(result);
	}
	else
	{
		result.weaponMode = WM_AUTOFIRE;
		SelectAutofire(result, false);
	}
	result.scopeMode =
		ItemIsTwoHanded(handItem) && Weapon[handItem].HeavyGun &&
			gGameExternalOptions.ubAllowAlternativeWeaponHolding == 3
		? USE_ALT_WEAPON_HOLD
		: USE_BEST_SCOPE;
	return result;
}

bool ResolveNextTacticalWeaponConfiguration(
	TacticalActor& soldier,
	TacticalWeaponConfigurationResult& result)
{
	result = CaptureTacticalWeaponConfiguration(soldier);
	return ResolveNextWeaponConfigurationFrom(soldier, result);
}

bool ResolveNextTacticalScopeConfiguration(
	TacticalActor& soldier,
	INT32 targetGrid,
	TacticalWeaponConfigurationResult& result)
{
	if (targetGrid != NOWHERE ||
		!soldier.inventory()[HANDPOS].exists() ||
		(gAnimControl[soldier.animationPlayback().state()].uiFlags &
			ANIM_FIRE) != 0)
		return false;
	result = CaptureTacticalWeaponConfiguration(soldier);
	if (HasInvalidAttachedMode(soldier))
		result = ResolveDefaultTacticalWeaponConfiguration(
			soldier, soldier.inventory()[HANDPOS].usItem);
	if (ItemIsTwoHanded(soldier.inventory()[HANDPOS].usItem) &&
		Weapon[soldier.inventory()[HANDPOS].usItem].HeavyGun &&
		gGameExternalOptions.ubAllowAlternativeWeaponHolding == 3)
	{
		result.scopeMode = USE_ALT_WEAPON_HOLD;
	}
	else
	{
		std::map<INT8, OBJECTTYPE*> scopes;
		GetScopeLists(&soldier, &soldier.inventory()[HANDPOS], scopes);
		do
		{
			++result.scopeMode;
			if (result.scopeMode == NUM_SCOPE_MODES)
				result.scopeMode = USE_ALT_WEAPON_HOLD;
		}
		while (scopes[result.scopeMode] == nullptr &&
			result.scopeMode != USE_ALT_WEAPON_HOLD);
		if (result.scopeMode == USE_ALT_WEAPON_HOLD &&
			(gGameExternalOptions.ubAllowAlternativeWeaponHolding != 3 ||
				gAnimControl[soldier.animationPlayback().state()].ubEndHeight !=
					ANIM_STAND ||
				AM_A_ROBOT((&soldier)) ||
				ItemIsRocketLauncher(soldier.inventory()[HANDPOS].usItem) ||
				ItemIsSingleShotRocketLauncher(
					soldier.inventory()[HANDPOS].usItem)))
			result.scopeMode = USE_BEST_SCOPE;
	}
	result.shownAimTime = 0;
	const bool burstModeMayBeInvalid =
		(Weapon[soldier.inventory()[HANDPOS].usItem].fBurstOnlyByFanTheHammer &&
			result.weaponMode == WM_BURST) ||
		result.weaponMode == WM_ATTACHED_GL_BURST ||
		result.weaponMode == WM_ATTACHED_UB_BURST;
	if (burstModeMayBeInvalid &&
		!IsWeaponModeCapableAtScope(
			&soldier.inventory()[HANDPOS],
			static_cast<WeaponMode>(result.weaponMode), soldier,
			result.scopeMode))
		return ResolveNextWeaponConfigurationFrom(soldier, result);
	return true;
}

bool ResolveEquipmentTacticalWeaponConfiguration(
	TacticalActor& soldier,
	UINT32 inventoryPosition,
	UINT16 oldItem,
	UINT16 newItem,
	TacticalWeaponConfigurationResult& result,
	bool& completesHandItemChange)
{
	result = CaptureTacticalWeaponConfiguration(soldier);
	bool changed = false;
	completesHandItemChange = false;
	const UINT16 handItem = soldier.inventory()[HANDPOS].usItem;
	if (HasInvalidAttachedMode(soldier))
	{
		result = ResolveDefaultTacticalWeaponConfiguration(
			soldier, handItem);
		changed = true;
	}
	if (soldier.roster().inSector())
	{
		if ((inventoryPosition == HANDPOS ||
				inventoryPosition == SECONDHANDPOS) &&
			TacticalActorRangedActions::canRefreshAfterHandItemChange(
				soldier, oldItem, newItem))
		{
			if (Weapon[newItem].ubShotsPerBurst == 0 &&
				!Weapon[handItem].NoSemiAuto)
			{
				result.weaponMode = WM_NORMAL;
				SelectSingleShot(result);
			}
			else if (Weapon[newItem].NoSemiAuto)
			{
				result.weaponMode = WM_AUTOFIRE;
				SelectAutofire(result, false);
			}
			OBJECTTYPE& hand = soldier.inventory()[HANDPOS];
			if (HasAttachmentOfClass(&hand, AC_RIFLEGRENADE))
			{
				OBJECTTYPE* device = FindAttachment_GrenadeLauncher(&hand);
				if (device && device->usItem < MAXITEMS &&
					FindLaunchableAttachment(&hand, device->usItem))
					result.weaponMode = WM_ATTACHED_GL;
			}
			result.scopeMode =
				ItemIsTwoHanded(newItem) && Weapon[newItem].HeavyGun &&
					gGameExternalOptions.ubAllowAlternativeWeaponHolding == 3
				? USE_ALT_WEAPON_HOLD : USE_BEST_SCOPE;
			result.barrelMode = GetNextBarrelMode(newItem, 1);
			if (newItem != NOTHING && Item[newItem].usItemClass == IC_GUN &&
				(Item[hand.usItem].usItemClass & IC_WEAPON) &&
				(Item[soldier.inventory()[SECONDHANDPOS].usItem].usItemClass &
					IC_WEAPON))
				SelectDualWeaponScope(soldier, result);
			changed = true;
			completesHandItemChange = true;
		}
	}
	else if ((Item[handItem].usItemClass & IC_WEAPON) &&
		GetShotsPerBurst(&soldier.inventory()[HANDPOS]) == 0)
	{
		result = ResolveDefaultTacticalWeaponConfiguration(
			soldier, handItem);
		changed = true;
	}
	if ((inventoryPosition == HANDPOS ||
		inventoryPosition == SECONDHANDPOS) &&
		(Item[handItem].usItemClass & IC_WEAPON) &&
		(Item[soldier.inventory()[SECONDHANDPOS].usItem].usItemClass &
			IC_WEAPON))
	{
		SelectDualWeaponScope(soldier, result);
		changed = true;
	}
	return changed;
}

void ChangeWeaponMode( TacticalActor * pSoldier )
{
	// ATE: Don't do this if in a fire animation.....
	if ( gAnimControl[ pSoldier->animationPlayback().state() ].uiFlags & ANIM_FIRE )
	{
		return;
	}

	// Flugente: if we are in a GL fire mode, switch between impact/delayed mode
	if (((pSoldier->attackSelection().weaponMode() == WM_ATTACHED_GL || pSoldier->attackSelection().weaponMode() == WM_ATTACHED_GL_BURST || pSoldier->attackSelection().weaponMode() == WM_ATTACHED_GL_AUTO) ||
		(Item[pSoldier->inventory()[HANDPOS].usItem].usItemClass & IC_LAUNCHER && !ItemIsRocketLauncher(pSoldier->inventory()[HANDPOS].usItem))) &&
		!pSoldier->fireControl().delaysGrenadeLauncherExplosion() &&
		!gGameExternalOptions.fDelayedGrenadeExplosion)
	{
		pSoldier->fireControl().setGrenadeLauncherDelay( true );
	}
	else
	{
		pSoldier->fireControl().setGrenadeLauncherDelay( false );

		// Flugente: if there is a higher barrel configuration, use that
		// otherwise, go back to one barrel and try next mode
		pSoldier->fireControl().selectBarrelMode( max( 1, pSoldier->fireControl().barrelMode() ) );
		UINT8 nextbarrelmode = GetNextBarrelMode( pSoldier->inventory()[HANDPOS].usItem, pSoldier->fireControl().barrelMode() );
		if ( nextbarrelmode > pSoldier->fireControl().barrelMode() )
		{
			pSoldier->fireControl().selectBarrelMode( nextbarrelmode );
		}
		else
		{
			// start again with the first barrel configuration
			pSoldier->fireControl().selectBarrelMode( nextbarrelmode );

			do
			{
				pSoldier->attackSelection().weaponMode()++;

				if ( pSoldier->attackSelection().weaponMode() == NUM_WEAPON_MODES )
				{
					if ( Weapon[pSoldier->inventory()[HANDPOS].usItem].NoSemiAuto )
						pSoldier->attackSelection().weaponMode() = WM_AUTOFIRE;
					else
						pSoldier->attackSelection().weaponMode() = WM_NORMAL;

					if ( HasAttachmentOfClass( &( pSoldier->inventory()[HANDPOS] ), AC_RIFLEGRENADE ) )
					{
						OBJECTTYPE* pRifleGrenadeDeviceObj = FindAttachment_GrenadeLauncher( &( pSoldier->inventory()[HANDPOS] ) );

						if ( pRifleGrenadeDeviceObj && FindLaunchableAttachment( &( pSoldier->inventory()[HANDPOS] ), pRifleGrenadeDeviceObj->usItem ) )
						{
							pSoldier->attackSelection().weaponMode() = WM_ATTACHED_GL;
						}
					}
				}
			}
			// Changed by ADB, rev 1513
			//while(IsGunWeaponModeCapable( pSoldier, HANDPOS, pSoldier->attackSelection().weaponMode() ) == FALSE && pSoldier->attackSelection().weaponMode() != WM_NORMAL);
			while ( IsGunWeaponModeCapable( &pSoldier->inventory()[HANDPOS], static_cast<WeaponMode>( pSoldier->attackSelection().weaponMode() ), pSoldier ) == FALSE && pSoldier->attackSelection().weaponMode() != WM_NORMAL );
		}
	}
	
	if (pSoldier->attackSelection().weaponMode() == WM_AUTOFIRE || pSoldier->attackSelection().weaponMode() == WM_ATTACHED_GL_AUTO || pSoldier->attackSelection().weaponMode() == WM_ATTACHED_UB_AUTO)
	{
		// sevenfm: this flag means that we'll need to initialize number of bullets for autofire
		gfAutofireInitBulletNum = FALSE;

		pSoldier->fireControl().selectAutofire();
	}
	else if(pSoldier->attackSelection().weaponMode() == WM_BURST || pSoldier->attackSelection().weaponMode() == WM_ATTACHED_GL_BURST || pSoldier->attackSelection().weaponMode() == WM_ATTACHED_UB_BURST)
	{
		pSoldier->fireControl().selectBurst();
	}
	else
	{
		pSoldier->fireControl().selectSingleShot();
	}

	// Changed by ADB, rev 1513
	//pSoldier->fireControl().spreadIndex() = 0;
	
	DirtyMercPanelInterface( pSoldier, DIRTYLEVEL2 );
	gfUIForceReExamineCursorData = TRUE;
}

// Flugente: use a different scope
void ChangeScopeMode( TacticalActor * pSoldier, INT32 iTrgGridNo )
{
	// just to be safe...
	if ( !pSoldier )
		return;

	// ATE: Don't do this if in a fire animation.....
	if ( gAnimControl[ pSoldier->animationPlayback().state() ].uiFlags & ANIM_FIRE )
		return;

	if ( (&pSoldier->inventory()[HANDPOS])->exists() != true )
		return;

	INT8 bOldAimTime = pSoldier->aiPlanning().shownAimTime();

	// SANDRO - if the gun is flagged as HeavyGun, then we can only fire it from hip, thus no scopes to use at all, not even iron sights
	if (ItemIsTwoHanded(pSoldier->inventory()[HANDPOS].usItem) && Weapon[pSoldier->inventory()[HANDPOS].usItem].HeavyGun && gGameExternalOptions.ubAllowAlternativeWeaponHolding == 3 )
	{
		pSoldier->attackSelection().scopeMode() = USE_ALT_WEAPON_HOLD;
	}
	else
	{
		std::map<INT8, OBJECTTYPE*> ObjList;
		GetScopeLists(pSoldier, &pSoldier->inventory()[HANDPOS], ObjList);

		do
		{
			pSoldier->attackSelection().scopeMode()++;
			if(pSoldier->attackSelection().scopeMode() == NUM_SCOPE_MODES)
			{
				// SANDRO - this is where we offer firing from alternative weapon hold
				pSoldier->attackSelection().scopeMode() = USE_ALT_WEAPON_HOLD; // USE_BEST_SCOPE;
			}
		}
		while( ObjList[pSoldier->attackSelection().scopeMode()] == NULL && pSoldier->attackSelection().scopeMode() != USE_ALT_WEAPON_HOLD); //USE_BEST_SCOPE);
		
		// If this mode is not allowed, or we are not standing, or holding something weird, skip it
		if ( pSoldier->attackSelection().scopeMode() == USE_ALT_WEAPON_HOLD && ( gGameExternalOptions.ubAllowAlternativeWeaponHolding != 3 || gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight != ANIM_STAND || AM_A_ROBOT(pSoldier) || ItemIsRocketLauncher(pSoldier->inventory()[HANDPOS].usItem) || ItemIsSingleShotRocketLauncher(pSoldier->inventory()[HANDPOS].usItem)) )
			pSoldier->attackSelection().scopeMode() = USE_BEST_SCOPE;
	}
	// changing scope mode can change number of aiming levels, we should reset the aiming variable here
	// for the luxury of the payer, I've made it so if he had aiming set to a higher value, we give him the maximum value for the new scope mode,
	// assuming he wants to go for the most accurate shot
	if ( iTrgGridNo != NOWHERE )
	{
		if ( bOldAimTime > AllowedAimingLevels(pSoldier, iTrgGridNo) )
		{
			pSoldier->aiPlanning().shownAimTime() = AllowedAimingLevels(pSoldier, iTrgGridNo);
		}
	}
	else // wtf, reset to zero just to be sure
	{
		pSoldier->aiPlanning().shownAimTime() = 0;
	}

	// Flugente: test whether the change to scope mode invalidates our firing mode
	if ( Weapon[pSoldier->inventory()[HANDPOS].usItem].fBurstOnlyByFanTheHammer && pSoldier->attackSelection().weaponMode() == WM_BURST || pSoldier->attackSelection().weaponMode() == WM_ATTACHED_GL_BURST || pSoldier->attackSelection().weaponMode() == WM_ATTACHED_UB_BURST )
	{
		if ( !IsGunWeaponModeCapable( &pSoldier->inventory()[HANDPOS], static_cast<WeaponMode>( pSoldier->attackSelection().weaponMode() ), pSoldier ) )
		{
			ChangeWeaponMode( pSoldier  );
		}
	}

	DirtyMercPanelInterface( pSoldier, DIRTYLEVEL2 );
	gfUIForceReExamineCursorData = TRUE;
}

void DishoutQueenSwipeDamage( TacticalActor *pQueenSoldier )
{
	INT8 bValidDishoutDirs[3][3] = { NORTH, NORTHEAST, -1,
																	EAST, SOUTHEAST, -1,
																	SOUTH, -1, -1 };

	UINT32                  cnt, cnt2;
	TacticalActor							*pSoldier;
	INT8										bDir;
	INT32										iChance;
	INT32										iImpact;
	INT32										iHitBy;

	// Loop through all mercs and make go
	for ( cnt = 0; cnt < Ja2ActiveTacticalActorSlotCount(); cnt++ )
	{
		pSoldier = ResolveJa2ActiveTacticalActorSlot(cnt);

		if (pSoldier != NULL )
		{
			if ( pSoldier->identity().id() != pQueenSoldier->identity().id() )
			{
				// ATE: Ok, lets check for some basic things here!				
				if ( pSoldier->vitals().health() >= OKLIFE && !TileIsOutOfBounds(pSoldier->position().gridNo()) && pSoldier->roster().active() && pSoldier->roster().inSector() )
				{
					UINT16 usRange = GetModifiedGunRange(CREATURE_QUEEN_TENTACLES);

					// Get Pyth spaces away....
					if ( GetRangeInCellCoordsFromGridNoDiff( pQueenSoldier->position().gridNo(), pSoldier->position().gridNo() ) <= usRange )
					{
						// get direction
						bDir = (INT8)GetDirectionFromGridNo( pSoldier->position().gridNo(), pQueenSoldier );

						//
						for ( cnt2 = 0; cnt2 < 2; cnt2++ )
						{
							if ( bValidDishoutDirs[ pQueenSoldier->pendingAction().primaryData() ][ cnt2 ] == bDir )
							{
								iChance = CalcChanceToStab( pQueenSoldier, pSoldier, 0 );

								// CC: Look here for chance to hit, damage, etc...
								// May want to not hit if target is prone, etc....
								iHitBy = iChance - (INT32) PreRandom( 100 );
								if ( iHitBy > 0 )
								{
									// Hit!
									iImpact = HTHImpact( pQueenSoldier, pSoldier, iHitBy, TRUE );
									// SANDRO - new merc records - well, crepitus queen's tentackles are brutal, count them as "stabbed"
									if ( pSoldier->identity().profile() != NO_PROFILE )
										gMercProfiles[ pSoldier->identity().profile() ].records.usTimesWoundedStabbed++;

									TacticalActorDamageResolution::applyHit(*pSoldier,  CREATURE_QUEEN_TENTACLES, (INT16) iImpact, (INT16) iImpact, gOppositeDirection[ bDir ], 50, pQueenSoldier->identity().id(), 0, ANIM_CROUCH, 0, 0 );
								}
							}
						}
					}
				}
			}
		}
	}

	pQueenSoldier->pendingAction().primaryData()++;
}


BOOLEAN WillExplosiveWeaponFail( TacticalActor *pSoldier, OBJECTTYPE *pObj )
{
  if ( pSoldier->roster().team() == gbPlayerNum || pSoldier->awareness().visibility() == 1 )
  {
	// malus for overheating
	INT16 iOverheatMalus = 0;	
	if ( gGameExternalOptions.fWeaponOverheating )
	{
		FLOAT overheatjampercentage = GetGunOverheatDamagePercentage( pObj);

		if ( overheatjampercentage > 1.0 )
			iOverheatMalus = (INT16)floor(5*overheatjampercentage*overheatjampercentage);

		iOverheatMalus = max(0, iOverheatMalus - 1);
	}

    if ( (INT8)(PreRandom( 40 ) + PreRandom( 40 ) + iOverheatMalus) > (*pObj)[0]->data.objectStatus )
    {
      // Do second dice roll
      if ( PreRandom( 2 ) == 1 )
      {
        // Fail
        return( TRUE );
      }
    }
  }
  return( FALSE );
}


BOOLEAN IsWeapon ( UINT16 itemIndex )
{
	UINT32 usItemClass = Item[itemIndex].usItemClass;
	return (usItemClass == IC_GUN || usItemClass == IC_PUNCH  || usItemClass == IC_BLADE   ||
		usItemClass == IC_LAUNCHER  || usItemClass == IC_THROWING_KNIFE  || usItemClass == IC_THROWN  ||
		usItemClass == IC_GRENADE  || usItemClass == IC_TENTACLES);
}

UINT8 GetDamage ( OBJECTTYPE *pObj )
{
//	 DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("GetDamage"));

	if ( Item[pObj->usItem].usItemClass == IC_BLADE || Item[pObj->usItem].usItemClass == IC_PUNCH || Item[pObj->usItem].usItemClass == IC_TENTACLES )
	{
		UINT8 ubDamage;
		// HEADROCK HAM 3.6: Can now take a negative modifier 
		if(UsingNewCTHSystem() == true)
		{
			ubDamage = Weapon[ pObj->usItem ].ubImpact;
			// modify by ini values
			if ( Item[pObj->usItem].usItemClass == IC_BLADE )
				ubDamage *= gItemSettings.fDamageModifierBlade;
			else if ( Item[pObj->usItem].usItemClass == IC_PUNCH )
				ubDamage *= gItemSettings.fDamageModifierPunch;
			else
				ubDamage *= gItemSettings.fDamageModifierTentacle;

			ubDamage += GetMeleeDamageBonus(pObj);
			ubDamage = (UINT8)GetModifiedMeleeDamage( ubDamage );
		}
		else
		{
			ubDamage = (UINT8)GetModifiedMeleeDamage( Weapon[ pObj->usItem ].ubImpact );
			// modify by ini values
			if ( Item[pObj->usItem].usItemClass == IC_BLADE )
				ubDamage *= gItemSettings.fDamageModifierBlade;
			else if ( Item[pObj->usItem].usItemClass == IC_PUNCH )
				ubDamage *= gItemSettings.fDamageModifierPunch;
			else
				ubDamage *= gItemSettings.fDamageModifierTentacle;

			ubDamage += GetMeleeDamageBonus(pObj);
		}
		//return min(255, (UINT8)( (ubDamage) + ( (double)ubDamage / 100) * gGameExternalOptions.iMeleeDamageModifier ) );
		return min(255, (UINT8)ubDamage);
	}
	else
	{
		UINT8 ubDamage;
		// HEADROCK HAM 3.6: Can now take a negative modifier 
		if(UsingNewCTHSystem() == true)
		{
			ubDamage = Weapon[ pObj->usItem ].ubImpact;
			// modify by ini values
			if ( Item[pObj->usItem].usItemClass == IC_GUN )
				ubDamage *= gItemSettings.fDamageModifierGun[ Weapon[ pObj->usItem ].ubWeaponType ];
			
			ubDamage += GetDamageBonus( pObj );

			ubDamage = (UINT8)GetModifiedGunDamage( ubDamage );
		}
		else
		{
			ubDamage = (UINT8)GetModifiedGunDamage( Weapon[ pObj->usItem ].ubImpact );
			// modify by ini values
			if ( Item[pObj->usItem].usItemClass == IC_GUN )
				ubDamage *= gItemSettings.fDamageModifierGun[ Weapon[ pObj->usItem ].ubWeaponType ];

			ubDamage += GetDamageBonus( pObj );
		}
		return min(255, (UINT8)ubDamage );
	}
}

// HEADROCK HAM 4: Same function as above, but without modifiers from attached items.
UINT8 GetBasicDamage ( OBJECTTYPE *pObj )
{
	if ( Item[pObj->usItem].usItemClass == IC_BLADE || Item[pObj->usItem].usItemClass == IC_PUNCH || Item[pObj->usItem].usItemClass == IC_TENTACLES )
	{
		// HEADROCK HAM 3.6: Can now take a negative modifier 
		UINT8 ubDamage = (UINT8)GetModifiedMeleeDamage( Weapon[ pObj->usItem ].ubImpact );
		// modify by ini values
		if ( Item[pObj->usItem].usItemClass == IC_BLADE )
			ubDamage *= gItemSettings.fDamageModifierBlade;
		else if ( Item[pObj->usItem].usItemClass == IC_PUNCH )
			ubDamage *= gItemSettings.fDamageModifierPunch;
		else
			ubDamage *= gItemSettings.fDamageModifierTentacle;

		return ubDamage;
	}
	else
	{
		// HEADROCK HAM 3.6: Can now take a negative modifier 
		UINT8 ubDamage = (UINT8)GetModifiedGunDamage( Weapon[ pObj->usItem ].ubImpact );
		// modify by ini values
		if ( Item[pObj->usItem].usItemClass == IC_GUN )
			ubDamage *= gItemSettings.fDamageModifierGun[ Weapon[ pObj->usItem ].ubWeaponType ];

		return ubDamage;
	}
}

UINT8 GetShotsPerBurst( OBJECTTYPE *pObj )
{
//	 DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("GetShotsPerBurst"));

	return Weapon[ pObj->usItem ].ubShotsPerBurst  + GetBurstSizeBonus(pObj);

}
UINT8 GetBurstPenalty( OBJECTTYPE *pObj, BOOLEAN fProneStance )
{
	// Snap: Make sure burst bonus does not exceed burst penalty!
	INT16 bns = GetBurstToHitBonus(pObj, fProneStance);

	if ( bns > Weapon[ pObj->usItem ].ubBurstPenalty ) {
		return 0;
	}

	return Weapon[ pObj->usItem ].ubBurstPenalty - bns;
}
UINT8 GetAutoPenalty( OBJECTTYPE *pObj, BOOLEAN fProneStance )
{
	// Snap: Make sure burst bonus does not exceed burst penalty!
	INT16 bns = GetAutoToHitBonus(pObj, fProneStance);

	if ( bns > Weapon[ pObj->usItem ].AutoPenalty ) {
		return 0;
	}

	return Weapon[ pObj->usItem ].AutoPenalty - bns;
}

// HEADROCK HAM 4: This determines whether the previous bullet in a volley was a tracer bullet.
BOOLEAN WasPrevBulletATracer( TacticalActor *pSoldier, OBJECTTYPE *pWeapon )
{

	if (!AmmoTypes[ (*pWeapon)[0]->data.gun.ubGunAmmoType ].tracerEffect)
	{
		// Not a tracer magazine
		return (FALSE);
	}
	if (pSoldier->fireControl().burstCounter() == 0)
	{
		// No volley? Tracers are irrelevant
		return (FALSE);
	}

	if (gGameExternalOptions.ubRealisticTracers == 0 || gGameExternalOptions.ubNumBulletsPerTracer == 1)
	{
		// All bullets are tracers anyway.
		return (TRUE);
	}

	UINT16 usShotsLeft = (*pWeapon)[0]->data.gun.ubGunShotsLeft;
	UINT16 usMagSize = GetMagSize(pWeapon);
	UINT16 usBulletsFired = usMagSize-usShotsLeft;
	UINT16 usBulletsSinceTracer = (usBulletsFired+1)%gGameExternalOptions.ubNumBulletsPerTracer;
	if (usBulletsSinceTracer == 1)
	{
		return (TRUE);
	}
	else
	{
		return (FALSE);
	}
 }

UINT8 GetAutofireShotsPerFiveAPs( UINT16 usItem )
{
//	 DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("GetAutofireShotsPerFiveAPs"));

//	HEADROCK HAM B2.6: Added overall modifier
	if (Weapon[ usItem ].bAutofireShotsPerFiveAP > 0)
	{
		UINT8 usAutoFireShots = Weapon[ usItem ].bAutofireShotsPerFiveAP;

		// modify by ini values
		if ( Item[ usItem ].usItemClass == IC_GUN )
			usAutoFireShots *= gItemSettings.fAFShotsPer5APModifierGun[ Weapon[ usItem ].ubWeaponType ];

		// WANNE: Fix by Headrock
		// Weapons shouldn't ever lose their Bp5AP due to this modifier.
		return __max((usAutoFireShots + gGameExternalOptions.bAutofireBulletsPer5APModifier), 1);
		
		//return __max((Weapon[ pObj->usItem ].bAutofireShotsPerFiveAP + gGameExternalOptions.bAutofireBulletsPer5APModifier), 0);
	}

	return 0;
}

UINT8 GetAutofireShotsPerFiveAPs( OBJECTTYPE *pObj )
{
	return GetAutofireShotsPerFiveAPs( pObj->usItem );
}

UINT16 GetMagSize( OBJECTTYPE *pObj, UINT8 subObject )
{
//	 DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("GetMagSize"));

	return Weapon[ pObj->usItem ].ubMagSize + GetMagSizeBonus(pObj, subObject);
}

UINT16 GetExpMagSize( OBJECTTYPE *pObj )
{
//	 DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("GetMagSize"));
	UINT16	magSize = 0;
	if(Item[pObj->usItem].usItemClass & IC_EXPLOSV)
		magSize = Explosive[Item[pObj->usItem].ubClassIndex].ubMagSize;
	else
		magSize = Weapon[pObj->usItem].ubMagSize;

	//return Weapon[ pObj->usItem ].ubMagSize + GetMagSizeBonus(pObj);
	return magSize;
}

// HEADROCK HAM 3.3: Function to get a weapon's current ammotype.
UINT8 GetAmmoType( OBJECTTYPE *pObj )
{
	return (*pObj)[0]->data.gun.ubGunAmmoType;
}

bool WeaponReady(TacticalActor * pSoldier)
{
	if (!pSoldier ||
		pSoldier->animationPlayback().state() >=
			NUMANIMATIONSTATES)
	{
		return false;
	}

#ifdef ROBOT_ALWAYS_READY
	const auto profile = pSoldier->identity().profile();
	if (pSoldier->identity().bodyType() == ROBOTNOWEAPON ||
		(profile != NO_PROFILE &&
		 profile < NUM_PROFILES &&
		 gMercProfiles[profile].ubBodyType == ROBOTNOWEAPON))
		return true;
#endif
	if (gbForceWeaponNotReady)
		return false;
	if (gbForceWeaponReady)
		return true;
	if (( (gAnimControl[ pSoldier->animationPlayback().state() ].uiFlags & ANIM_FIREREADY ) ||
		(gAnimControl[ pSoldier->animationPlayback().state() ].uiFlags & ANIM_FIRE ) ) &&
		!(gAnimControl[ pSoldier->animationPlayback().state() ].uiFlags & ANIM_ALT_WEAPON_HOLDING ) )
		return true;
	else
		return false;
}

INT16 GetAPsToReload( OBJECTTYPE *pObj )
{
//	 DebugMsg(TOPIC_JA2,DBG_LEVEL_3,String("GetAPsToReload"));
	// modify by ini values
	FLOAT fModifier = 1.0;
	if ( Item[ pObj->usItem ].usItemClass == IC_GUN )
		fModifier = gItemSettings.fAPtoReloadModifierGun[ Weapon[ pObj->usItem ].ubWeaponType ];
	else if ( Item[ pObj->usItem ].usItemClass == IC_LAUNCHER )
		fModifier = gItemSettings.fAPtoReloadModifierLauncher;

	return (INT16)(Weapon[pObj->usItem].APsToReload * fModifier * (100 - GetPercentReloadTimeAPReduction(pObj)) / 100);
}

// HEADROCK HAM 3.4: Estimates the number of bullets left in the gun. For use during combat.
CHAR16 gBulletCount[10]; // This is a global containing the bullet count string
void EstimateBulletsLeft( TacticalActor *pSoldier, OBJECTTYPE *pObj )
{
	UINT16 usExpLevel;
	UINT32 usDexterity;
	UINT32 usWisdom;
	UINT16 ubMagSize = Weapon[pObj->usItem].ubMagSize;
	UINT16 usRealBulletCount = (*pObj)[0]->data.gun.ubGunShotsLeft;
	UINT16 i = 0;
	INT16 sEffectiveSkill;
	INT8 bDeviation = 0;

	// HEADROCK HAM 3.5: Bugfix, failsafe
	if ( pSoldier == NULL )
	{
		// No soldier... Return true count.
		swprintf(gBulletCount, L"%d", usRealBulletCount);
		return;
	}

	if ( gGameExternalOptions.usBulletHideIntensity <= 0 )
	{
		// Feature is disabled. Print the real bullet count.
		swprintf( gBulletCount, L"%d", usRealBulletCount );
		return;
	}

	usExpLevel = EffectiveExpLevel(pSoldier);
	usDexterity = EffectiveDexterity(pSoldier, FALSE);
	usWisdom = EffectiveWisdom(pSoldier);
				
	// High EXP Level, Wisdom and Dexterity required for any estimation to be possible.
	// When Experience goes up, the required WIS+DEX goes down. 
	// At ExpLevel 1 -> WIS+DEX must be > 180. A high requirement!
	// At ExpLevel 2 -> WIS+DEX must be > 160.
	// ...
	// At ExpLevel 5 -> WIS+DEX must be > 100. Most characters have already attained estimation ability by now.
	// At ExpLevel 10 -> WIS+DEX must be > 0, which is always.
	if ( (usWisdom + usDexterity) < (200 - (usExpLevel * 20)) )
	{
		// Soldier is not skilled enough to know how many bullets are left in the gun. Print a "??" indicating that
		// the real bullet count may be anywhere between empty and full.
		swprintf(gBulletCount, L"%s", L"??");
		return;
	}
	else // Soldier good enough for at least a rough estimate.
	{
		// HEADROCK HAM 3.5: Moved this here. If the character fails the above requirement, he shouldn't even know if the
		// gun is empty or full.
		//-------------------------
		// If the magazine is empty or full, he knows it automatically.
		if (usRealBulletCount == ubMagSize)
		{
			// Magazine is fresh. Let the soldier know this.
			swprintf(gBulletCount, L"%d", usRealBulletCount);
			return;
		}

		if (usRealBulletCount == 0)
		{
			// Magazine is empty, so it will also show as empty.
			swprintf(gBulletCount, L"%d", usRealBulletCount);
			return;
		}
		//-------------------------

		// Let's see by how much we've beaten the requirement!
		sEffectiveSkill = ( (usWisdom + usDexterity) - (200 - (usExpLevel * 20)) ) / 2;
	}
	// So from now on we've got the sEffectiveSkill value, which can go from 0 to 100
	// This value represents getting better in all three stats (WIS,DEX,EXP), because as
	// they go up the result of the calculation above also goes up. Having a particularly high
	// value in any of the three stats, in fact, reduces the need to have high values in others.
	//
	// The higher your EXP level, the less WIS+DEX you need for an accurate estimate, so even
	// inept characters will eventually be able to make a fair estimate, provided the EXP
	// level goes high enough.
	//
	// On the other hand, WIS and DEX work together. In fact, it is the average of these
	// skills that determines how soon you can start estimating, and how good your estimation gets
	// as you gain levels. So while one high skill can bring better estimates sooner, it requires 
	// both skills to be improved for a really good estimate.
	//
	// The range of sEffectiveSkill is 0 to 100
	//``````````````````````````````````````````

	// Psychos are eligible for an estimate just the same as any other character. But the trait reduces 
	// effective skill by 10, so It'll take them longer before they can get a good estimate.
	// Is this Soldier a psycho?
	// Flugente: drugs can temporarily cause a merc to go psycho
	if ( DoesMercHaveDisability( pSoldier, PSYCHO ) )
	{
		sEffectiveSkill -= 10;
	}
	
	sEffectiveSkill = __max(0, sEffectiveSkill);
	sEffectiveSkill = __min(100, sEffectiveSkill);
	
	// Now, we invert the effective skill
	bDeviation = 100-sEffectiveSkill; // range is still 0-100, but lower is better
	// Use this as a percentage, and figure out the deviation based on magazine size and current bullet. The nearer
	// you get to the bottom of a magazine, the harder it is to accurately estimate how many bullets are in there.
	bDeviation = ((ubMagSize - usRealBulletCount) * (bDeviation * bDeviation)) / 10000;

	// Add externalized difficulty modifier
	bDeviation = (bDeviation * gGameExternalOptions.usBulletHideIntensity) / 100;

	// If the deviation surpasses the character's EXP level, then he/she is not able to know how many bullets are
	// left in the gun, but can still give a rough estimate. There are currently three estimate stages - High, Mid, 
	// and Low.
	if (bDeviation > usExpLevel)
	{
		if (usRealBulletCount >= (ubMagSize*2)/3)
		{
			swprintf(gBulletCount, L"%s", L"?H");
		}
		else if (usRealBulletCount < (ubMagSize*2)/3 && usRealBulletCount >= ubMagSize/3)
		{
			swprintf(gBulletCount, L"%s", L"?M");
		}
		else// if (usRealBulletCount < ubMagSize/3)
		{
			swprintf(gBulletCount, L"%s", L"?L");
		}

		return;
	}

	// Default - return true count.
	swprintf(gBulletCount, L"%d", usRealBulletCount);
}

// HEADROCK HAM 4: Calculate the ratio between current Mag Factor and Target Factor. Used for the CTH bars.
void CalcMagFactorSimple( TacticalActor *pSoldier, FLOAT d2DDistance, INT16 bAimTime, INT32 iGridNo )
{
	OBJECTTYPE *pWeapon = &(pSoldier->inventory()[pSoldier->attackSelection().hand()]);
		
	FLOAT iActualMagFactor = 0;
	FLOAT iHighestMagFactor = 0;
	FLOAT iScopeFactor = 0;
	FLOAT iProjectionFactor = 0;
		
	FLOAT iTargetMagFactor = d2DDistance / gGameCTHConstants.NORMAL_SHOOTING_DISTANCE;
	FLOAT	 rangeModifier = GetScopeRangeMultiplier(pSoldier, pWeapon, d2DDistance);

	// Flugente: when using scope modes, use scopes
	if ( gGameExternalOptions.fScopeModes || bAimTime > 0 )
	{
		if ( !TacticalActorWeaponHandling::isValidAlternativeFireMode(*pSoldier,  bAimTime, iGridNo ) )
			iScopeFactor = GetBestScopeMagnificationFactor( pSoldier, pWeapon, d2DDistance );
		else			
			iScopeFactor = 1.0f;
		// Set a display variable
		gCTHDisplay.ScopeMagFactor = iScopeFactor;

		iScopeFactor = __min(iScopeFactor, __max(1.0f, iTargetMagFactor/rangeModifier));

		// With the reworked NCTH code we don't want to use iProjectionFactor anymore. 
		// Instead we use the performance bonus if at least one bonus is != 0. Otherwise -> continue using Projection Factor.
		if ( (gGameCTHConstants.LASER_PERFORMANCE_BONUS_HIP + gGameCTHConstants.LASER_PERFORMANCE_BONUS_IRON + gGameCTHConstants.LASER_PERFORMANCE_BONUS_SCOPE) != 0 )
			iProjectionFactor = 1.0;
		else
			iProjectionFactor = CalcProjectionFactor(pSoldier, pWeapon, d2DDistance, (UINT8)bAimTime);

		// Set a display variable
		gCTHDisplay.ProjectionFactor = iProjectionFactor;

		// Set a display variable
		gCTHDisplay.iBestLaserRange = GetBestLaserRange( pWeapon );

		// The final factor is the largest of the two.
		iHighestMagFactor = __max( iScopeFactor, iProjectionFactor );
	}
	else
	{
		gCTHDisplay.ScopeMagFactor = 1.0;
		gCTHDisplay.ProjectionFactor = 1.0;
		gCTHDisplay.iBestLaserRange = GetBestLaserRange( pWeapon );
		iHighestMagFactor = 1.0;
	}

	if (AM_A_ROBOT(pSoldier) && ItemProvidesRobotLaserBonus(pSoldier->inventory()[ROBOT_TARGETING_SLOT].usItem))
	{
		gCTHDisplay.iBestLaserRange = max(gCTHDisplay.iBestLaserRange, GetBestLaserRange(&pSoldier->inventory()[ROBOT_TARGETING_SLOT]));
	}

	gCTHDisplay.FinalMagFactor = iHighestMagFactor;

}

// Flugente: Increase temperature of gun in ubAttackingHand due to firing a shot
void GunIncreaseHeat( OBJECTTYPE *pObj, TacticalActor* pSoldier )
{
	if ( gGameExternalOptions.fWeaponOverheating )
	{
		if ( Item[pObj->usItem].usItemClass & (IC_GUN|IC_LAUNCHER) )							// if item is a gun or launcher...
		{
		  FLOAT guntemperature = (*pObj)[0]->data.bTemperature;									// ... get current temperature ...

		  FLOAT singleshottemperature = GetSingleShotTemperature( pObj );						// ... get temperature rise ...

		  FLOAT newguntemperature = min(guntemperature + singleshottemperature, OVERHEATING_MAX_TEMPERATURE );					// ... calculate new temperature ...

		  (*pObj)[0]->data.bTemperature = newguntemperature;									// ... apply new temperature
		}
	}
}

// Flugente: Overheating Weapons
FLOAT GetTemperatureModifier( OBJECTTYPE *pObj )
{
	// determine modificator according to attachments
	FLOAT modificator = Item[pObj->usItem].overheatTemperatureModificator;

	attachmentList::iterator iterend = (*pObj)[0]->attachments.end();
	for (attachmentList::iterator iter = (*pObj)[0]->attachments.begin(); iter != iterend; ++iter) 
	{
		if (iter->exists())
		{
			modificator += Item[iter->usItem].overheatTemperatureModificator;
		}
	}

	return modificator;
}

FLOAT GetSingleShotTemperature( OBJECTTYPE *pObj )
{
	FLOAT singleshottemperature = 0.0;

	if ( Item[pObj->usItem].usItemClass & (IC_GUN|IC_LAUNCHER) )
	{
		singleshottemperature = Weapon[ pObj->usItem ].usOverheatingSingleShotTemperature;

		if ( Item[pObj->usItem].usItemClass & IC_GUN )
			singleshottemperature *= gItemSettings.fOverheatTemperatureModifierGun[ Weapon[ pObj->usItem ].ubWeaponType ];
		else if ( Item[pObj->usItem].usItemClass & IC_LAUNCHER )
			singleshottemperature *= gItemSettings.fOverheatTemperatureModifierLauncher;

		// determine modificator according to attachments
		FLOAT modificator = 1.0f + GetTemperatureModifier(pObj);

		// determine modificator according to ammo
		modificator += AmmoTypes[(*pObj)[0]->data.gun.ubGunAmmoType].temperatureModificator;

		singleshottemperature *= modificator;
	}

	return singleshottemperature;
}

// Flugente: Get percentage: temperature/damagethreshold
FLOAT   GetGunOverheatDamagePercentage( OBJECTTYPE * pObj )
{
	FLOAT damagethreshold = GetOverheatDamageThreshold(pObj);

	FLOAT temperature = (*pObj)[0]->data.bTemperature;

	// to avert nonsense...
	damagethreshold = max( (FLOAT)(1.0), damagethreshold);

	return temperature/ damagethreshold ;
}

// Flugente: Get percentage: temperature/jamthreshold
FLOAT   GetGunOverheatJamPercentage( OBJECTTYPE * pObj )
{
	FLOAT jamthreshold = GetOverheatJamThreshold(pObj);

	FLOAT temperature = (*pObj)[0]->data.bTemperature;

	// to avert nonsense...
	jamthreshold = max( (FLOAT)(1.0), jamthreshold);

	return temperature/ jamthreshold ;
}

// Flugente: Get displyed overheat percentage - either GetGunOverheatDamagePercentage or GetGunOverheatJamPercentage
FLOAT GetGunOverheatDisplayPercentage( OBJECTTYPE * pObj )
{
	if ( !gGameExternalOptions.fDisplayOverheatJamPercentage )
		return GetGunOverheatDamagePercentage(pObj);

	return GetGunOverheatJamPercentage(pObj);
}

FLOAT GetOverheatJamThresholdModifier( OBJECTTYPE *pObj )
{
	// determine modificator according to attachments
	FLOAT modificator = Item[pObj->usItem].overheatJamThresholdModificator;

	attachmentList::iterator iterend = (*pObj)[0]->attachments.end();
	for (attachmentList::iterator iter = (*pObj)[0]->attachments.begin(); iter != iterend; ++iter) 
	{
		if (iter->exists())
		{
			modificator += Item[iter->usItem].overheatJamThresholdModificator;
		}
	}

	return modificator;
}

FLOAT GetOverheatJamThreshold( OBJECTTYPE *pObj )
{
	FLOAT jamthreshold = OVERHEATING_MAX_TEMPERATURE / 4.0f;

	if ( Item[pObj->usItem].usItemClass & (IC_GUN|IC_LAUNCHER) )
	{
		jamthreshold = Weapon[ pObj->usItem ].usOverheatingJamThreshold;

		if ( Item[pObj->usItem].usItemClass & IC_GUN )
			jamthreshold *= gItemSettings.fOverheatJamThresholdModifierGun[ Weapon[ pObj->usItem ].ubWeaponType ];
		else if ( Item[pObj->usItem].usItemClass & IC_LAUNCHER )
			jamthreshold *= gItemSettings.fOverheatJamThresholdModifierLauncher;

		// determine modificator according to attachments
		FLOAT modificator = 1.0f + GetOverheatJamThresholdModifier(pObj);

		jamthreshold *= modificator;
	}

	return jamthreshold;
}

FLOAT GetOverheatDamageThresholdModifier( OBJECTTYPE *pObj )
{
	// determine modificator according to attachments
	FLOAT modificator = Item[pObj->usItem].overheatDamageThresholdModificator;

	attachmentList::iterator iterend = (*pObj)[0]->attachments.end();
	for (attachmentList::iterator iter = (*pObj)[0]->attachments.begin(); iter != iterend; ++iter) 
	{
		if (iter->exists())
		{
			modificator += Item[iter->usItem].overheatDamageThresholdModificator;
		}
	}

	return modificator;
}

FLOAT GetOverheatDamageThreshold( OBJECTTYPE *pObj )
{
	FLOAT damagethreshold = OVERHEATING_MAX_TEMPERATURE / 4.0f;

	if ( Item[pObj->usItem].usItemClass & (IC_GUN|IC_LAUNCHER) )
	{
		damagethreshold = Weapon[ pObj->usItem ].usOverheatingDamageThreshold;

		if ( Item[pObj->usItem].usItemClass & IC_GUN )
			damagethreshold *= gItemSettings.fOverheatDamageThresholdModifierGun[ Weapon[ pObj->usItem ].ubWeaponType ];
		else if ( Item[pObj->usItem].usItemClass & IC_LAUNCHER )
			damagethreshold *= gItemSettings.fOverheatDamageThresholdModifierLauncher;

		// determine modificator according to attachments
		FLOAT modificator = 1.0f + GetOverheatDamageThresholdModifier(pObj);

		damagethreshold *= modificator;
	}

	return damagethreshold;
}

FLOAT CalcNewChanceToHitBaseAttributeBonus(TacticalActor *pSoldier)
{
	INT8 bExperience = EffectiveExpLevel( pSoldier );
	INT8 bMarksmanship = EffectiveMarksmanship( pSoldier );
	INT16 bDexterity = EffectiveDexterity( pSoldier, FALSE );
	INT16 bWisdom = EffectiveWisdom( pSoldier );

	// this shooter will never hit anything
	if ( bMarksmanship == 0 || bDexterity == 0 )
	{
		return( gGameExternalOptions.ubMinimumCTH );
	}
	
	FLOAT fCombinedSkill = (FLOAT)(gGameCTHConstants.BASE_EXP*(bExperience*10));
	fCombinedSkill += (FLOAT)(gGameCTHConstants.BASE_MARKS * bMarksmanship);
	fCombinedSkill += (FLOAT)(gGameCTHConstants.BASE_DEX * bDexterity);
	fCombinedSkill += (FLOAT)(gGameCTHConstants.BASE_WIS * bWisdom);

	// Divide by the total coefficient value.
    fCombinedSkill /= (FLOAT)(gGameCTHConstants.BASE_EXP + gGameCTHConstants.BASE_MARKS + gGameCTHConstants.BASE_DEX + gGameCTHConstants.BASE_WIS);

	// At this point we have a value of 1 to 100. Divide by 3.
	fCombinedSkill /= 3;

	return fCombinedSkill;
}

FLOAT CalcNewChanceToHitBaseEffectBonus(TacticalActor *pSoldier)
{
	FLOAT fBaseModifier = 0;
	
	// MORALE
	INT8 iCurrentMorale = GetMoraleModifier(pSoldier);
	if (iCurrentMorale > 0)
	{
		fBaseModifier += (FLOAT)(iCurrentMorale * gGameCTHConstants.BASE_HIGH_MORALE);
	}
	else if (iCurrentMorale < 0)
	{
		fBaseModifier += (FLOAT)(iCurrentMorale * gGameCTHConstants.BASE_LOW_MORALE);
	}

	// INJURY
	if (pSoldier->vitals().health() < pSoldier->vitals().maximumHealth())
	{
		FLOAT fTempPenalty = gGameCTHConstants.BASE_INJURY;

		// Bleeding damage is used as a percentage off the Max Life, giving a penalty of up to BASE_INJURY.
		fBaseModifier += (FLOAT)(pSoldier->vitals().bleeding() * fTempPenalty) / pSoldier->vitals().maximumHealth();

		// Bandage damage is used similarly, but is only 1/3 as bad.
		INT8 bBandaged = pSoldier->vitals().maximumHealth() - pSoldier->vitals().health() - pSoldier->vitals().bleeding();
		fBaseModifier += ((bBandaged * fTempPenalty) / pSoldier->vitals().maximumHealth()) / 3;
	}

	// FATIGUE
	fBaseModifier += (gGameCTHConstants.BASE_FATIGUE * (100 - pSoldier->vitals().breath())) / 100;

	// DRUNKNESS
	INT8 iDrunkness = GetDrunkLevel(pSoldier);
	if (iDrunkness > 0)
	{
		iDrunkness -= 1;
		fBaseModifier += gGameCTHConstants.BASE_DRUNK[iDrunkness];
	}

	// GASSED
	if ( pSoldier->status().flags() & SOLDIER_GASSED )
	{
		fBaseModifier += gGameCTHConstants.BASE_GASSED;
	}

	// BEING BANDAGED
	if (pSoldier->service().hasProviders())
	{
		fBaseModifier += gGameCTHConstants.BASE_BEING_BANDAGED;
	}

	// SHOCK (SHOOTER)
	if (pSoldier->suppression().shock())
	{
		FLOAT fTempPenalty = gGameCTHConstants.BASE_SHOCK;
		FLOAT fShockPercentage = (FLOAT)(pSoldier->suppression().shock() * 100) / gGameExternalOptions.ubMaxSuppressionShock;

		fBaseModifier += (fTempPenalty * fShockPercentage) / 100;
	}

	return fBaseModifier;
}

FLOAT CalcNewChanceToHitBaseWeaponBonus(TacticalActor *pSoldier, INT32 sGridNo, INT16 ubAimTime, FLOAT fGunBaseDifficulty, UINT8 stance)
{
	FLOAT fBaseModifier = 0;
	UINT16 usInHand = pSoldier->attackSelection().weapon();
	OBJECTTYPE * pInHand = &(pSoldier->inventory()[pSoldier->attackSelection().hand()]);

	// FIRING FROM ALTERNATIVE WEAPON HOLDING (faster shot, less accuracy)
	if ( TacticalActorWeaponHandling::isValidAlternativeFireMode(*pSoldier,  ubAimTime, sGridNo ) )
	{
		fBaseModifier -= gGameExternalOptions.ubAltWeaponHoldingCtHPenaly;
	}
		
	// FIRING 1-HANDED WEAPONS
	if ( !ItemIsTwoHanded(usInHand) )	//JMich todo: underbarrel
	{
		if (pSoldier->inventory()[SECONDHANDPOS].exists() != false)
		{
			if ( TacticalActorWeaponHandling::isValidSecondHandShot(*pSoldier) )
			{
				// Penalty for shooting two pistols. Ambidextrous trait halves this.
				FLOAT fTempPenalty = (gGameCTHConstants.BASE_TWO_GUNS * fGunBaseDifficulty) - fGunBaseDifficulty;
				if (gGameOptions.fNewTraitSystem && HAS_SKILL_TRAIT( pSoldier, AMBIDEXTROUS_NT ))
				{
					fTempPenalty = fTempPenalty * (100 - gSkillTraitValues.ubAMPenaltyDoubleReduction) / 100;
				}
				else if (!gGameOptions.fNewTraitSystem && HAS_SKILL_TRAIT( pSoldier, AMBIDEXT_OT ))
				{
					fTempPenalty = 0;
				}
				
				fGunBaseDifficulty += fTempPenalty;
			}
			else
			{
				// Penalty for shooting a pistol with just one hand
				// Flugente: Ambidextrous trait lowers penalty
				FLOAT fTempPenalty = (gGameCTHConstants.BASE_ONE_HANDED * fGunBaseDifficulty) - fGunBaseDifficulty;
				if ( gGameOptions.fNewTraitSystem && HAS_SKILL_TRAIT( pSoldier, AMBIDEXTROUS_NT ) )
				{
					fTempPenalty = fTempPenalty * (100 - gSkillTraitValues.ubAMPenaltyDoubleReduction) / 100;
				}
				else if ( !gGameOptions.fNewTraitSystem && HAS_SKILL_TRAIT( pSoldier, AMBIDEXT_OT ) )
				{
					fTempPenalty = 0;
				}

				fGunBaseDifficulty += fTempPenalty;
			}
		}
	}

	// HEAVY WEAPON in OLD trait system
	if (ItemIsRocketLauncher(usInHand) && !(gGameOptions.fNewTraitSystem) )
	{
		// Penalty for shooting heavy weapons (launchers). Heavy Weapons skill halves this, once per skill level.
		FLOAT fTempPenalty = (gGameCTHConstants.BASE_HEAVY_WEAPON * fGunBaseDifficulty) - fGunBaseDifficulty;

		for (INT32 x=0; x < NUM_SKILL_TRAITS( pSoldier, HEAVY_WEAPS_OT ); x++)
		{
			fTempPenalty /= 2;
		}

		fGunBaseDifficulty += fTempPenalty;
	}

	// STANCE
	switch ( stance )
	{
		case ANIM_STAND:
			fGunBaseDifficulty *= gGameCTHConstants.BASE_STANDING_STANCE;
			break;

		case ANIM_CROUCH:
			fGunBaseDifficulty *= gGameCTHConstants.BASE_CROUCHING_STANCE;
			break;

		case ANIM_PRONE:
			fGunBaseDifficulty *= gGameCTHConstants.BASE_PRONE_STANCE;
			break;
	}

	// Percentage based handling modifier from the gun and its attachments
	FLOAT moda = (fGunBaseDifficulty * GetObjectModifier( pSoldier, pInHand, stance, ITEMMODIFIER_PERCENTHANDLING )) / 100;
	FLOAT modb = (fGunBaseDifficulty * GetObjectModifier( pSoldier, pInHand, gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight, ITEMMODIFIER_PERCENTHANDLING )) / 100;
	fGunBaseDifficulty += ((gGameExternalOptions.ubProneModifierPercentage * moda + (100 - gGameExternalOptions.ubProneModifierPercentage) * modb)/100); 
	
	// Now apply Gun Difficulty to the Base Modifier.
	fBaseModifier -= fGunBaseDifficulty * gGameCTHConstants.BASE_DRAW_COST;

	// Percentage based modifier from the weapon and its attachments
	moda = (fGunBaseDifficulty * GetObjectModifier( pSoldier, pInHand, stance, ITEMMODIFIER_PERCENTBASE )) / 100;
	modb = (fGunBaseDifficulty * GetObjectModifier( pSoldier, pInHand, gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight, ITEMMODIFIER_PERCENTBASE )) / 100;
	fBaseModifier += ((gGameExternalOptions.ubProneModifierPercentage * moda + (100 - gGameExternalOptions.ubProneModifierPercentage) * modb)/100); 

	return fBaseModifier;
}

FLOAT CalcNewChanceToHitBaseSpecialBonus(TacticalActor *pSoldier)
{
	FLOAT fBaseModifier = 0;
	
		/////////////////////////////////////////////////////////////////////////////////////
	// SANDRO - Bonus CtH for Militia
	if (pSoldier->roster().soldierClass() == SOLDIER_CLASS_GREEN_MILITIA && gGameExternalOptions.sGreenMilitiaCtHBonusPercent != 0)
		fBaseModifier += gGameExternalOptions.sGreenMilitiaCtHBonusPercent;
	else if (pSoldier->roster().soldierClass() == SOLDIER_CLASS_REG_MILITIA && gGameExternalOptions.sRegularMilitiaCtHBonusPercent != 0)
		fBaseModifier += gGameExternalOptions.sRegularMilitiaCtHBonusPercent;
	else if (pSoldier->roster().soldierClass() == SOLDIER_CLASS_ELITE_MILITIA && gGameExternalOptions.sVeteranMilitiaCtHBonusPercent != 0)
		fBaseModifier += gGameExternalOptions.sVeteranMilitiaCtHBonusPercent;
	// bonus for enemy
	else if ( ( pSoldier->roster().soldierClass() == SOLDIER_CLASS_ADMINISTRATOR || pSoldier->roster().soldierClass() == SOLDIER_CLASS_BANDIT ) && gGameExternalOptions.sEnemyAdminCtHBonusPercent != 0)
		fBaseModifier += gGameExternalOptions.sEnemyAdminCtHBonusPercent;
	else if (pSoldier->roster().soldierClass() == SOLDIER_CLASS_ARMY && gGameExternalOptions.sEnemyRegularCtHBonusPercent != 0)
		fBaseModifier += gGameExternalOptions.sEnemyRegularCtHBonusPercent;
	else if (pSoldier->roster().soldierClass() == SOLDIER_CLASS_ELITE && gGameExternalOptions.sEnemyEliteCtHBonusPercent != 0)
		fBaseModifier += gGameExternalOptions.sEnemyEliteCtHBonusPercent;
		
	// SANDRO - option to make special NPCs stronger - chance to hit
	if (gGameExternalOptions.usSpecialNPCStronger > 0)
	{
		switch( pSoldier->identity().profile() )
		{
			case CARMEN:
			case QUEEN:
			case JOE:
			case ANNIE:
			case CHRIS:
			case KINGPIN:
			case TIFFANY:
			case T_REX:
			case DRUGGIST:
			case GENERAL:
			case JIM:
			case JACK:
			case OLAF:
			case RAY:
			case OLGA:
			case TYRONE:
			case MIKE:
				fBaseModifier += (fBaseModifier * gGameExternalOptions.usSpecialNPCStronger / 100);
				break;
		}
	}

	// GAME DIFFICULTY
	if ( !(pSoldier->status().flags() & SOLDIER_PC ) && (pSoldier->roster().side() != gbPlayerNum) )
	{
		fBaseModifier += zDiffSetting[gGameOptions.ubDifficultyLevel].fCTHSettingsBaseDifficultyEnemy;
	}
	else if ( pSoldier->roster().team() == MILITIA_TEAM )
	{
		fBaseModifier += zDiffSetting[gGameOptions.ubDifficultyLevel].fCTHSettingsBaseDifficultyMilitia;
	}
	else
		fBaseModifier += __max( 0, ( 30 - CurrentPlayerProgressPercentage() ) ) * zDiffSetting[gGameOptions.ubDifficultyLevel].fCTHSettingsBaseDifficultyPlayer / 30;
	
	return fBaseModifier;
}

FLOAT CalcNewChanceToHitBaseTargetBonus(TacticalActor *pSoldier, TacticalActor *pTarget, INT32 sGridNo, INT32 iRange, UINT8 ubAimPos, BOOLEAN fCantSeeTarget)
{
	FLOAT fBaseModifier = 0;
	INT32 iHeightDifference = 0;

	// SHOOTING AT SAME TARGET AGAIN
	if (sGridNo == pSoldier->targeting().lastGridNo() )
		fBaseModifier += (FLOAT)gGameCTHConstants.BASE_SAME_TARGET;

	// SHOOTING AT A TARGET AT DIFFERENT HEIGHT?
	if ( pTarget == NULL )
	{
		// Shooting to roof.
		if ( pSoldier->targeting().level() > pSoldier->position().level() )
		{
			iHeightDifference = 3 * pSoldier->targeting().level();
		}
	}
	else
	{
		// HEIGHT DIFFERENCE

		UINT32 uiShooterHeight = 0;
		UINT32 uiTargetHeight = 0;

		if ( pSoldier->position().level() > 0 )
		{
			uiShooterHeight += 3 * pSoldier->position().level();
		}
		
		switch ( gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight )
		{
			case ANIM_STAND:
				uiShooterHeight += 2;
				break;
			case ANIM_CROUCH:
				uiShooterHeight += 1;
				break;
		}

		if (pTarget->position().level() > 0)
		{
			uiTargetHeight += 3 * pTarget->position().level();
		}

		switch ( gAnimControl[ pTarget->animationPlayback().state() ].ubEndHeight )
		{
			case ANIM_STAND:
				switch (ubAimPos)
				{
					case AIM_SHOT_HEAD:
						uiTargetHeight += 2;
						break;
					case AIM_SHOT_TORSO:
					case AIM_SHOT_RANDOM:
					case AIM_SHOT_GLAND:
						uiTargetHeight += 1;
						break;
				}
				break;
			case ANIM_CROUCH:
				switch (ubAimPos)
				{
					case AIM_SHOT_HEAD:
						uiTargetHeight += 1;
						break;
				}
				break;
		}

		iHeightDifference = uiShooterHeight - uiTargetHeight;
		if (iHeightDifference < 0)
		{
			iHeightDifference *= -1;
		}
		else
		{
			iHeightDifference = 0;
		}
	}

	// Height difference is mitigated by range. A LONGER range reduces this penalty!
	if (iRange > 0 && iHeightDifference > 0)
	{
		FLOAT fTempPenalty = gGameCTHConstants.BASE_SHOOTING_UPWARDS * iHeightDifference;
		fTempPenalty = fTempPenalty * CELL_X_SIZE / iRange;

		fBaseModifier += fTempPenalty;
	}
	
	// Flugente: there needs to be a target...
	if ( pTarget )
	{
		// Target has high Agility or Experience and is therefore harder to hit
		FLOAT fTempPenalty = (FLOAT)__max((pTarget->statistics().experienceLevel()*10), pTarget->statistics().agility());
		fBaseModifier += (fTempPenalty * gGameCTHConstants.BASE_AGILE_TARGET) / 100;

		// Flugente: backgrounds
		if ( TacticalActorModifiers::backgroundValue(*pTarget, BG_CROUCHEDDEFENSE ) )
		{
			if ( TacticalActorMobility::isCrouchedAgainstCover(*pTarget,  GetDirectionFromGridNo( pSoldier->position().gridNo(), pTarget ) ) )
			{
				fBaseModifier += TacticalActorModifiers::backgroundValue(*pTarget, BG_CROUCHEDDEFENSE );
			}
		}
	}

	// INVIS TARGET
	if (fCantSeeTarget)
	{
		fBaseModifier += gGameCTHConstants.BASE_TARGET_INVISIBLE;
	}

	return fBaseModifier;
}

FLOAT CalcNewChanceToHitAimAttributeBonus(TacticalActor *pSoldier)
{
	INT8 bExperience = EffectiveExpLevel( pSoldier );
	INT8 bMarksmanship = EffectiveMarksmanship( pSoldier );
	INT16 bDexterity = EffectiveDexterity( pSoldier, FALSE );
	INT16 bWisdom = EffectiveWisdom( pSoldier );

	// Start by calculating the CTH cap, the absolute maximum CTH a shooter can get.
	FLOAT fCombinedSkill = (FLOAT)( gGameCTHConstants.AIM_EXP * bExperience * 10 );
	fCombinedSkill += (FLOAT)( gGameCTHConstants.AIM_MARKS * bMarksmanship );
	fCombinedSkill += (FLOAT)( gGameCTHConstants.AIM_DEX * bDexterity );
	fCombinedSkill += (FLOAT)( gGameCTHConstants.AIM_WIS * bWisdom );

	// Divide by the total coefficient value.
	fCombinedSkill /= (FLOAT)(gGameCTHConstants.AIM_EXP + gGameCTHConstants.AIM_MARKS + gGameCTHConstants.AIM_DEX + gGameCTHConstants.AIM_WIS);
	
	return fCombinedSkill;
}

FLOAT CalcNewChanceToHitAimEffectBonus(TacticalActor *pSoldier)
{
	FLOAT fAimModifier = 0;
	
	// MORALE
	INT32 iTempModifier = GetMoraleModifier( pSoldier );
	if ( iTempModifier > 0 )
	{
		fAimModifier += gGameCTHConstants.AIM_HIGH_MORALE * iTempModifier;
	}
	else if ( iTempModifier < 0 )
	{
		fAimModifier += gGameCTHConstants.AIM_LOW_MORALE * iTempModifier;
	}

	// Flugente: drugs can temporarily cause a merc to go psycho
	if ( DoesMercHaveDisability( pSoldier, PSYCHO ) )
	{
		fAimModifier += gGameCTHConstants.AIM_PSYCHO;
	}
	
	// INJURY
	if (pSoldier->vitals().health() < pSoldier->vitals().maximumHealth())
	{
		FLOAT fTempPenalty = gGameCTHConstants.AIM_INJURY;

		// Bleeding damage is used as a percentage off the Max Life, giving a penalty of up to BASE_INJURY.
		fAimModifier += (pSoldier->vitals().bleeding() * fTempPenalty) / pSoldier->vitals().maximumHealth();

		// Bandage damage is used similarly, but is only 1/3 as bad.
		INT8 bBandaged = pSoldier->vitals().maximumHealth() - pSoldier->vitals().health() - pSoldier->vitals().bleeding();
		fAimModifier += ((bBandaged * fTempPenalty) / pSoldier->vitals().maximumHealth()) / 3;
	}

	// FATIGUE
	fAimModifier += (gGameCTHConstants.AIM_FATIGUE * (100 - pSoldier->vitals().breath())) / 100;

	// DRUNKNESS
	INT8 iDrunkness = GetDrunkLevel(pSoldier);
	if (iDrunkness > 0)
	{
		iDrunkness -= 1;
		fAimModifier += gGameCTHConstants.AIM_DRUNK[iDrunkness];
	}

	// GASSED
	if ( pSoldier->status().flags() & SOLDIER_GASSED )
	{
		fAimModifier += gGameCTHConstants.AIM_GASSED;
	}

	// BEING BANDAGED
	if (pSoldier->service().hasProviders())
	{
		fAimModifier += gGameCTHConstants.AIM_BEING_BANDAGED;
	}

	// SHOCK (SHOOTER)
	if (pSoldier->suppression().shock())
	{
		FLOAT fTempPenalty = gGameCTHConstants.AIM_SHOCK;
		FLOAT fShockPercentage = (FLOAT)(pSoldier->suppression().shock() * 100) / gGameExternalOptions.ubMaxSuppressionShock;
			fAimModifier += (fTempPenalty * fShockPercentage) / 100;
	}
		
	return fAimModifier;
}

FLOAT CalcNewChanceToHitAimWeaponBonus(TacticalActor *pSoldier, INT32 sGridNo, INT16 ubAimTime, FLOAT fGunAimDifficulty, UINT8 stance)
{
	FLOAT fAimModifier = 0;
	UINT16 usInHand = pSoldier->attackSelection().weapon();
	OBJECTTYPE * pInHand = &(pSoldier->inventory()[pSoldier->attackSelection().hand()]);

	// "AIMING" FROM ALTERNATIVE WEAPON HOLDING (faster shots, no scopes, less accuracy)
	if ( TacticalActorWeaponHandling::isValidAlternativeFireMode(*pSoldier,  ubAimTime, sGridNo ))
	{
		//due to the way aiming levels are handled in NCTH, this penalty is increased here by 1/3 (it is harmonized by reduced aiming clicks)
		fAimModifier -= (FLOAT)gGameExternalOptions.ubAltWeaponHoldingAimingPenaly * 4 / 3;
	}
		
	// WEAPON CONDITION
	if ( (*pInHand)[0]->data.objectStatus < 50 )
	{
		fAimModifier += gGameCTHConstants.AIM_GUN_CONDITION * (50 - (*pInHand)[0]->data.objectStatus);
	}

	// FIRING 1-HANDED WEAPONS
	if ( !ItemIsTwoHanded(usInHand) ) //JMich Todo: fix for UnderBarrel firing
	{
		if (pSoldier->inventory()[SECONDHANDPOS].exists() != false)
		{
			if ( TacticalActorWeaponHandling::isValidSecondHandShot(*pSoldier) )
			{
				// Penalty for shooting two pistols. Ambidextrous trait halves this.
				FLOAT fTempPenalty = (gGameCTHConstants.AIM_TWO_GUNS * fGunAimDifficulty) - fGunAimDifficulty;
				if (gGameOptions.fNewTraitSystem && HAS_SKILL_TRAIT( pSoldier, AMBIDEXTROUS_NT ))
				{
					fTempPenalty = fTempPenalty * (100 - gSkillTraitValues.ubAMPenaltyDoubleReduction) / 100;
				}
				else if (!gGameOptions.fNewTraitSystem && HAS_SKILL_TRAIT( pSoldier, AMBIDEXT_OT ))
				{
					fTempPenalty = 0;
				}
				
				fGunAimDifficulty += fTempPenalty;
			}
			else
			{
				// Penalty for shooting a pistol with just one hand
				// Flugente: Ambidextrous trait lowers penalty
				FLOAT fTempPenalty = (gGameCTHConstants.AIM_ONE_HANDED * fGunAimDifficulty) - fGunAimDifficulty;
				if ( gGameOptions.fNewTraitSystem && HAS_SKILL_TRAIT( pSoldier, AMBIDEXTROUS_NT ) )
				{
					fTempPenalty = fTempPenalty * (100 - gSkillTraitValues.ubAMPenaltyDoubleReduction) / 100;
				}
				else if ( !gGameOptions.fNewTraitSystem && HAS_SKILL_TRAIT( pSoldier, AMBIDEXT_OT ) )
				{
					fTempPenalty = 0;
				}

				fGunAimDifficulty += fTempPenalty;
			}
		}
	}

	// HEAVY WEAPON in OLD trait system
	if (ItemIsRocketLauncher(usInHand) && !(gGameOptions.fNewTraitSystem) )
	{
		// Penalty for shooting heavy weapons (launchers). Heavy Weapons skill halves this, once per skill level.
		FLOAT fTempPenalty = (gGameCTHConstants.AIM_HEAVY_WEAPON * fGunAimDifficulty) - fGunAimDifficulty;
			for (INT32 x=0; x < NUM_SKILL_TRAITS( pSoldier, HEAVY_WEAPS_OT ); x++)
		{
			fTempPenalty /= 2;
		}
			fGunAimDifficulty += fTempPenalty;
	}

	// STANCE
	switch (stance)
	{
		case ANIM_STAND:
			fGunAimDifficulty *= gGameCTHConstants.AIM_STANDING_STANCE;
			break;

		case ANIM_CROUCH:
			fGunAimDifficulty *= gGameCTHConstants.AIM_CROUCHING_STANCE;
			break;

		case ANIM_PRONE:
			fGunAimDifficulty *= gGameCTHConstants.AIM_PRONE_STANCE;
			break;
	}

	// Percentage based handling modifier from the gun and its attachments
	FLOAT moda = (fGunAimDifficulty * GetObjectModifier( pSoldier, pInHand, stance, ITEMMODIFIER_PERCENTHANDLING )) / 100;
	FLOAT modb = (fGunAimDifficulty * GetObjectModifier( pSoldier, pInHand, gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight, ITEMMODIFIER_PERCENTHANDLING )) / 100;
	fGunAimDifficulty += (gGameExternalOptions.ubProneModifierPercentage * moda + (100 - gGameExternalOptions.ubProneModifierPercentage) * modb)/100; 

	// Now apply Gun Difficulty to the Aim Modifier
	fAimModifier -= gGameCTHConstants.AIM_DRAW_COST * fGunAimDifficulty;

	// Percent modifier from the weapon and its attachments
	INT32 imoda = GetObjectModifier( pSoldier, pInHand, stance, ITEMMODIFIER_PERCENTAIM );
	INT32 imodb = GetObjectModifier( pSoldier, pInHand, gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight, ITEMMODIFIER_PERCENTAIM );
	fAimModifier += (FLOAT)(gGameExternalOptions.ubProneModifierPercentage * imoda + (100 - gGameExternalOptions.ubProneModifierPercentage) * imodb)/100; 
	
	return fAimModifier;
}

FLOAT CalcNewChanceToHitAimSpecialBonus(TacticalActor *pSoldier)
{
	FLOAT fAimModifier = 0;

	// GAME DIFFICULTY
	if ( !(pSoldier->status().flags() & SOLDIER_PC ) && (pSoldier->roster().side() != gbPlayerNum) )
	{
		fAimModifier += zDiffSetting[gGameOptions.ubDifficultyLevel].fCTHSettingsAimDifficultyEnemy;
	}
	else if ( pSoldier->roster().team() == MILITIA_TEAM )
	{
		fAimModifier += zDiffSetting[gGameOptions.ubDifficultyLevel].fCTHSettingsAimDifficultyMilitia;
	}
	else
		fAimModifier += __max( 0, ( 30 - CurrentPlayerProgressPercentage() ) ) * zDiffSetting[gGameOptions.ubDifficultyLevel].fCTHSettingsAimDifficultyPlayer / 30;
	
	return fAimModifier;
}

FLOAT CalcNewChanceToHitAimTargetBonus(TacticalActor *pSoldier, TacticalActor *pTarget, INT32 sGridNo, INT32 iRange, UINT8 ubAimPos, BOOLEAN fCantSeeTarget)
{
	FLOAT fAimModifier = 0;
	INT32 iHeightDifference = 0;

	// SHOOTING AT A TARGET AT DIFFERENT HEIGHT?
	if ( pTarget == NULL )
	{
		// Shooting to roof.
		if ( pSoldier->targeting().level() > pSoldier->position().level() )
		{
			iHeightDifference = 3 * pSoldier->targeting().level();
		}
	}
	else
	{
		// HEIGHT DIFFERENCE
		UINT32 uiShooterHeight = 0;
		UINT32 uiTargetHeight = 0;

		if ( pSoldier->position().level() > 0 )
		{
			uiShooterHeight += 3 * pSoldier->position().level();
		}
		
		switch ( gAnimControl[ pSoldier->animationPlayback().state() ].ubEndHeight )
		{
			case ANIM_STAND:
				uiShooterHeight += 2;
				break;
			case ANIM_CROUCH:
				uiShooterHeight += 1;
				break;
		}

		if (pTarget->position().level() > 0)
		{
			uiTargetHeight += 3 * pTarget->position().level();
		}

		switch ( gAnimControl[ pTarget->animationPlayback().state() ].ubEndHeight )
		{
			case ANIM_STAND:
				switch (ubAimPos)
				{
					case AIM_SHOT_HEAD:
						uiTargetHeight += 2;
						break;
					case AIM_SHOT_TORSO:
					case AIM_SHOT_RANDOM:
					case AIM_SHOT_GLAND:
						uiTargetHeight += 1;
						break;
				}
				break;
			case ANIM_CROUCH:
				switch (ubAimPos)
				{
					case AIM_SHOT_HEAD:
						uiTargetHeight += 1;
						break;
				}
				break;
		}

		iHeightDifference = uiShooterHeight - uiTargetHeight;
		if (iHeightDifference < 0)
		{
			iHeightDifference *= -1;
		}
		else
		{
			iHeightDifference = 0;
		}
	}

	// Height difference is mitigated by range. A LONGER range reduces this penalty!
	if (iRange > 0 && iHeightDifference > 0)
	{
		FLOAT fTempPenalty = gGameCTHConstants.AIM_SHOOTING_UPWARDS * iHeightDifference;
		fTempPenalty = fTempPenalty * CELL_X_SIZE / iRange;
		fAimModifier += fTempPenalty;
	}

	// target is invisible to the shooter
	if(fCantSeeTarget)
	{
		fAimModifier += gGameCTHConstants.AIM_TARGET_INVISIBLE;
	}

	return fAimModifier;
}

FLOAT CalcNewChanceToHitAimTraitBonus(TacticalActor *pSoldier, FLOAT fAimCap, FLOAT fDifference, INT32 sGridNo, INT16 ubAimTime, FLOAT fScopeMagFactor, UINT32 uiBestScopeRange)
{
	FLOAT fAimChance = 0;
	FLOAT fSniperSkillBonus = 0;
	UINT16 usInHand = pSoldier->attackSelection().weapon();
	INT32 iRange = GetRangeInCellCoordsFromGridNoDiff( pSoldier->position().gridNo(), sGridNo );

	// SANDRO - added support to Throwing trait
	if ( fAimCap < gGameExternalOptions.ubMaximumCTH && Item[ usInHand ].usItemClass == IC_THROWING_KNIFE )
	{
		if( gGameOptions.fNewTraitSystem && HAS_SKILL_TRAIT( pSoldier, THROWING_NT ) )
		{
			fAimChance += (FLOAT)((fDifference * gSkillTraitValues.ubTHBladesCtHBonusPerClick*3) / gGameExternalOptions.ubMaximumCTH);
		}
	}
	// Add bonuses from Sniper Skill. Applies only when using a scope at or above its "best" range.
	else if ( !TacticalActorWeaponHandling::isValidAlternativeFireMode(*pSoldier,  ubAimTime, sGridNo ) )
	{
		if (fAimCap < gGameExternalOptions.ubMaximumCTH && fScopeMagFactor > 1.0 && iRange >= (INT32)uiBestScopeRange )
		{
			INT8	loop;
			if(gGameOptions.fNewTraitSystem)
			{
				if ( Weapon[usInHand].ubWeaponType == GUN_PISTOL || Weapon[usInHand].ubWeaponType == GUN_M_PISTOL )
					loop = NUM_SKILL_TRAITS( pSoldier, GUNSLINGER_NT );
				else
					loop = NUM_SKILL_TRAITS( pSoldier, SNIPER_NT );
			}
			else
				loop = NUM_SKILL_TRAITS( pSoldier, PROF_SNIPER_OT );

			for (INT8 cnt = 0; cnt < loop; cnt++)
			{
				// For each level of the sniper skill, cover a defined distance between the current CTH Cap and 99 (the
				// maximum...
				// SANDRO - this results in giving us total bonus on fAimChance of lame 3-8%... compared to 10-20% bonus *PER AIM CLICK* in OCTH
				// ..as an artificial solution multiply the bonus by at least 2 to achieve some meaningful results
				if(gGameOptions.fNewTraitSystem)
				{
					if ( Weapon[usInHand].ubWeaponType == GUN_PISTOL || Weapon[usInHand].ubWeaponType == GUN_M_PISTOL )
						fSniperSkillBonus += (FLOAT)((fDifference * gSkillTraitValues.ubGSAimingBonusPerClick * 2) / gGameExternalOptions.ubMaximumCTH);
					else
						fSniperSkillBonus += (FLOAT)((fDifference * gSkillTraitValues.ubSNAimingBonusPerClick * 2) / gGameExternalOptions.ubMaximumCTH);
				}
				else
					fSniperSkillBonus += (FLOAT)((fDifference * gGameCTHConstants.AIM_SNIPER_SKILL * 2) / gGameExternalOptions.ubMaximumCTH);
				fDifference -= fSniperSkillBonus;
			}

			fAimChance += fSniperSkillBonus;
		}
	}
	
	return fAimChance;
}

extern BOOLEAN	IsRoofPresentAtGridNo( INT32 sGridNo );

// Flugente: fire item from A to B (intended for mortarshells and launchable grenades)
BOOLEAN ArtilleryStrike( UINT16 usItem, SoldierID ubOwnerID, UINT32 usStartingGridNo, UINT32 usTargetMapPos )
{
	// Delayed artillery waves do not have a legacy multiplayer action ID or
	// replay/continuation protocol. Refuse the low-level path as a final guard so
	// scripted and chain-triggered callers cannot create peer-local shells.
	if (is_networked)
		return FALSE;

	FLOAT				dForce, dDegrees;
	INT16				sDestX, sDestY, sSrcX, sSrcY;
	vector_3			vForce, vDirNormal;	
	INT16				sStartZ = ( 1 * 256 ) + 50;
	INT16				sEndZ	= 0;

	// radius is way smaller for signal shells, otherwise the inaccuraccy would increase too much
	INT8				bRadius	= gSkillTraitValues.usVOMortarRadius;
	if ( HasItemFlag(usItem, SIGNAL_SHELL) )
		bRadius = gSkillTraitValues.usVOMortarSignalShellRadius;

	INT32 sTargetGridNo = GetArtilleryTargetGridNo( usTargetMapPos, bRadius );

	if ( TileIsOutOfBounds(sTargetGridNo) )
		return FALSE;

	UINT8 ubLevel		= 0;
	if ( IsRoofPresentAtGridNo( sTargetGridNo ) )
		ubLevel = 1;
	
	// create shell
	OBJECTTYPE shellobj;
	CreateItem( usItem, 100, &shellobj );

	// sevenfm: find launcher for usItem
	UINT16 usLauncher = GetLauncherFromLaunchable(usItem);
	if (usLauncher == NOTHING)
		return FALSE;

	// Get basic launch params...		
	// sevenfm: we need to supply GetArtilleryLaunchParams with launcher item and not just mortar shell, as it will check it's range later
	if (!GetArtilleryLaunchParams(usStartingGridNo, sTargetGridNo, ubLevel, sStartZ, sEndZ, usLauncher, &shellobj, &dForce, &dDegrees))
		return FALSE;

	// Get XY from gridno
	ConvertGridNoToCenterCellXY( sTargetGridNo,   &sDestX, &sDestY );
	ConvertGridNoToCenterCellXY( usStartingGridNo, &sSrcX,  &sSrcY );

	// OK, get direction normal
	vDirNormal.x = (float)(sDestX - sSrcX);
	vDirNormal.y = (float)(sDestY - sSrcY);
	vDirNormal.z = 0;

	// NOmralize
	vDirNormal = VGetNormal( &vDirNormal );

	// From degrees, calculate Z portion of normal
	vDirNormal.z	= (float)sin( dDegrees );

	// Do force....
	vForce.x = dForce * vDirNormal.x;
	vForce.y = dForce * vDirNormal.y;
	vForce.z = dForce * vDirNormal.z;
			
	float				dX			= (float)sSrcX;
	float				dY			= (float)sSrcY;
	float				dZ			= (float)sStartZ;
	float				dForceX		= vForce.x;
	float				dForceY		= vForce.y;
	float				dForceZ		= vForce.z;
	
	if ( Weapon[ usItem ].sSound != NO_WEAPON_SOUND  )
	{
		PlayJA2Sample( Weapon[ usItem ].sSound, RATE_11025, SoundVolume( HIGHVOLUME, usStartingGridNo ), 1, SoundDir( usStartingGridNo ) );
	}
		
	INT32 iID = CreatePhysicalObject( &shellobj, -1, dX, dY, dZ, dForceX, dForceY, dForceZ, ubOwnerID, THROW_ARM_ITEM, 0, FALSE );

	// OJW - 20091002 - Explosives
	/*if (is_networked && is_client)
	{
		if (pSoldier->roster().team() == 0 || (pSoldier->roster().team() == 1 && is_server))
		{
			send_grenade( &shellobj , dLifeSpan,dX, dY, dZ, dForceX, dForceY, dForceZ, sTargetGridNo, pSoldier->identity().id(), ubActionCode, uiActionData, iID , false);
		}
	}*/

	//REAL_OBJECT* pObject = &( ObjectSlots[ iID ] );
	
	return TRUE;
}
