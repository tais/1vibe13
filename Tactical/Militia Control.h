#ifndef __MILITIA_CONTROL_H
#define __MILITIA_CONTROL_H

#include <Engine/Adapters/JA2/TacticalEntity.h>

#include "types.h"
class TacticalActor;
#include "mousesystem.h"
#include "Strategic Movement.h"

void PrepareMilitiaForTactical(BOOLEAN fPrepareAll);
void RemoveMilitiaFromTactical();
void ResetMilitia();
void HandleMilitiaPromotions();

extern BOOLEAN gfStrategicMilitiaChangesMade;

extern INT32 ghMilitiaControlBox;
//extern INT32 ghTalkToAllBox;

extern BOOLEAN fFirstClickInMilitiaControlScreenMask;

// figure out the assignment menu pop up box positions
void DetermineMilitiaControlBoxPositions( void );

// set x,y position in tactical 
void SetTacticalPopUpMilitiaControlBoxXY( TacticalActor *pSoldier );

BOOLEAN CreateDestroyMilitiaControlPopUpBoxes( void );

BOOLEAN CheckIfRadioIsEquipped( void );
// The same for any merc, not just the selected one.
BOOLEAN RadioIsEquipped( TacticalActor *pSoldier );

BOOLEAN CaptureMilitiaControlTarget( TacticalEntityId actor );
TacticalActor *ResolveMilitiaControlTarget( void );
void ClearMilitiaControlTarget( void );

#endif
