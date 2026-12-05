#ifndef _AUTO_BANDAGE_H
#define _AUTO_BANDAGE_H

//#define VISIBLE_AUTO_BANDAGE

void AutoBandage( BOOLEAN fStart );
void BeginAutoBandage( );

// The checks stock BeginAutoBandage makes before it asks, without its boxes.
enum
{
	AUTOBANDAGE_MAY_START = 0,
	AUTOBANDAGE_REFUSED_NOT_CLEARED,	// in combat or enemies in the sector
	AUTOBANDAGE_REFUSED_NOT_NEEDED,		// nobody needs first aid
	AUTOBANDAGE_REFUSED_NO_KIT,			// no medical kit
	AUTOBANDAGE_REFUSED_CANNOT,			// CanAutoBandage( FALSE ) fails
};
UINT8 AutoBandageStartRefusal( );

// Dedicated co-op server (5.6): stock auto-bandage without its panel, popup,
// mouse mask, keys or message boxes. Begin enters stock AutoBandage( TRUE ); the
// game screen then runs HandleAutoBandage each frame as in stock; End leaves
// through stock AutoBandage( FALSE ) (stand up, kits back, the time warp). A
// failure to bandage everyone becomes a message line instead of a box.
void BeginHeadlessAutoBandage( );
void EndHeadlessAutoBandage( );
BOOLEAN AutoBandageComplete( );

BOOLEAN HandleAutoBandage( );

void ShouldBeginAutoBandage( );

void SetAutoBandagePending( BOOLEAN fSet );
void HandleAutoBandagePending( );

// ste the autobandage as complete
void SetAutoBandageComplete( void );

// Flugente: bandaging during retreat
void SetRetreatBandaging( BOOLEAN aVal );
BOOLEAN RetreatBandagingPending( );

// return the ID of best doctor that has a medkit and is travelling with pPatient
SoldierID GetBestRetreatingMercDoctor( TacticalActor* pPatient );

void HandleRetreatBandaging( );

#endif
