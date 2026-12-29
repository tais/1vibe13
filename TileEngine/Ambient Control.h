#ifndef __AMBIENT_CONTROL
#define __AMBIENT_CONTROL


#include "sgp.h"
#include "Ambient Types.h"

BOOLEAN LoadAmbientControlFile( UINT8 ubAmbientID );

void HandleNewSectorAmbience( UINT8 ubAmbientID );
UINT32 SetupNewAmbientSound( UINT32 uiAmbientID );

void StopAmbients( );
void DeleteAllAmbients();

extern AMBIENTDATA_STRUCT		gAmbData[ MAX_AMBIENT_SOUNDS ];
extern INT16								gsNumAmbData;

BOOLEAN SetSteadyStateAmbience( UINT8 ubAmbience );
void SetSSA(void);
// The steady sound of a sector, as SetSSA() starts it for the loaded one: a co-op client
// has the server's sector and hour.
void StartSSA(INT16 sSectorX, INT16 sSectorY, INT8 bSectorZ, BOOLEAN fNight, UINT32 uiHour);
void StopSSA(void);

void UpdateFireAmbient(void);
// The same for a co-op client, which knows the server's fires and has another clock.
void UpdateFireAmbientFor(BOOLEAN fFireInView, UINT32 uiClock);
void StopFireAmbient(void);
void StartFireAmbient(void);

#define				SOUND_NAME_SIZE			256
#define				NUM_SOUNDS_PER_TIMEFRAME	8

enum
{
	SSA_NONE,
	SSA_COUNTRYSIZE,
	SSA_NEAR_WATER,
	SSA_IN_WATER,
	SSA_HEAVY_FOREST,
	SSA_PINE_FOREST,
	SSA_ABANDONED,
	SSA_AIRPORT,
	SSA_WASTELAND,
	SSA_UNDERGROUND,
	SSA_OCEAN,
	NUM_STEADY_STATE_AMBIENCES
};


typedef struct
{
	CHAR8 zSoundNames[ NUM_SOUNDS_PER_TIMEFRAME ][ SOUND_NAME_SIZE ];
	
} STEADY_STATE_AMBIENCE;



#endif
