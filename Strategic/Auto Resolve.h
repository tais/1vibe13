#ifndef __AUTO_RESOLVE_H
#define __AUTO_RESOLVE_H

#include "types.h"

//generic face images
enum
{
	ADMIN_FACE,
	TROOP_FACE,
	ELITE_FACE,
	TANK_FACE,
	MILITIA1_FACE,
	MILITIA2_FACE,
	MILITIA3_FACE,
	YM_CREATURE_FACE,
	AM_CREATURE_FACE,
	YF_CREATURE_FACE,
	AF_CREATURE_FACE,
	HUMAN_SKULL,
	TANK_WRECK,
	CREATURE_SKULL,
	ADMINF_FACE,
	TROOPF_FACE,
	ELITEF_FACE,
	MILITIA1F_FACE,
	MILITIA2F_FACE,
	MILITIA3F_FACE,
	JEEP_FACE,
	JEEP_WRECK,
	ZOMBIE_FACE,
	BANDIT1_FACE,
	BANDIT1_F_FACE = BANDIT1_FACE + 4,
	BLOODCAT_FACE = BANDIT1_F_FACE + 4,
	BLOODCAT_SKULL,

	AUTORESOLVEFACES_MAX
};

void EnterAutoResolveMode( UINT8 ubSectorX, UINT8 ubSectorY );

struct GROUP;
enum class NativeHeadlessAutoResolveResult : unsigned char
{
	Victory, Defeat, Captured, Retreat, InvalidContext, UnsupportedContext, Stalled
};
struct NativeHeadlessAutoResolveSummary
{
	unsigned short militia = 0, militiaLost = 0, enemies = 0, enemiesKilled = 0;
	unsigned short mercs = 0, mercsKilled = 0; // the unconscious ones in the sector
	unsigned int battleSeconds = 0;
	bool sectorLost = false; // the enemy gains the sector (applied separately)
};
// Dedicated co-op: the stock autoresolve of an army attack on a sector that
// only militia defend, or where all our mercs lie unconscious (the two stock
// sends straight there), run to completion without the screen (as the stock
// Finish and Done buttons would) and applied. The group that arrived can also
// be our own squad, with nobody in it conscious. Refuses (no side effects) a
// sector where a merc can fight, a loaded sector, or any other attacker.
// Captured: the enemy took the unconscious mercs prisoner.
NativeHeadlessAutoResolveResult RunHeadlessMilitiaAutoResolve( GROUP& attacker,
	NativeHeadlessAutoResolveSummary& summary );
// The same for creatures (or a raid) that attack such a sector; they come without a group. If they win, they
// eat civilians, and the sector stays the players'. The attack is over in any case.
NativeHeadlessAutoResolveResult RunHeadlessCreatureAutoResolve( UINT8 ubSectorX, UINT8 ubSectorY,
	NativeHeadlessAutoResolveSummary& summary );
// After the caller has published its outcome notice: the change of control a
// lost autoresolve leaves pending (stock applies it on the map screen).
void ApplyHeadlessAutoResolveSectorLoss();

// is the autoresolve active?
BOOLEAN IsAutoResolveActive( void );

void EliminateAllEnemies( UINT8 ubSectorX, UINT8 ubSectorY );

void ConvertTacticalBattleIntoStrategicAutoResolveBattle();

UINT8 GetAutoResolveSectorID();

extern BOOLEAN gfTransferTacticalOppositionToAutoResolve;

//Returns TRUE if autoresolve is active or a sector is loaded.
BOOLEAN GetCurrentBattleSectorXYZ( INT16 *psSectorX, INT16 *psSectorY, INT16 *psSectorZ );
BOOLEAN GetCurrentBattleSectorXYZAndReturnTRUEIfThereIsABattle( INT16 *psSectorX, INT16 *psSectorY, INT16 *psSectorZ );

void CheckForSoldiersWhoRetreatedIntoMilitiaHeldSectors();

// Flugente: have all militia in autoresolve drop their gear and be promoted in necessary
void AutoResolveMilitiaDropAndPromote();

BOOLEAN IndividualMilitiaInUse_AutoResolve( UINT32 aMilitiaId );

#endif
