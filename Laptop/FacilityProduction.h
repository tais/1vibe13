#pragma once
#ifndef __FACILITY_PRODUCTION_WEBSITE_H
#define __FACILITY_PRODUCTION_WEBSITE_H

/**
* @file
* @author Flugente (bears-pit.com)
*/

// Whether a production line runs, and whether the players can switch it on at all: loyalty and
// the quests of the script decide that too.
struct FactoryLineState
{
	bool active = false;
	bool can_turnon = false;
	INT32 progress = -1;
};
bool HasFactoryLine( UINT8 sector, UINT16 facilitytype, UINT16 productionline );
FactoryLineState ReadFactoryLine( UINT8 sector, UINT16 facilitytype, UINT16 productionline );
void SwitchFactoryLine( UINT8 sector, UINT16 facilitytype, UINT16 productionline, bool on );

// main page (explains what this is all about)
BOOLEAN EnterFacilityProduction();
void ExitFacilityProduction();
void HandleFacilityProduction();
void RenderFacilityProduction();

#endif //__FACILITY_PRODUCTION_WEBSITE_H
