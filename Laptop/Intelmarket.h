#ifndef __INTELMARKET_H
#define __INTELMARKET_H

#include "LaptopGate.h"

/**
* @file
* @author Flugente (bears-pit.com)
*/

// displays a few quotes of customers
void EnterIntelmarket();
void ExitIntelmarket();
void HandleIntelmarket();
void RenderIntelmarket();

void EnterIntelmarket_About();
void ExitIntelmarket_About();
void HandleIntelmarket_About();
void RenderIntelmarket_About();

// The lines of the list to buy from, as they are now.
void ReadIntelOffers( LaptopIntelOffer (&offers)[LaptopIntelOffers] );
// Pays with intel. Nothing happens when it was sold already or there is not enough intel.
BOOLEAN BuyIntelOffer( const LaptopIntelOffer& offer );
INT32 IntelMapScanPrice( BOOLEAN advanced );
BOOLEAN BuyIntelMapScan( UINT8 region, BOOLEAN advanced );
// Hands in a photo. It is judged some hours later. Nothing happens when it was not taken.
BOOLEAN HandInIntelPhoto( INT16 photo );

void EnterIntelmarket_Sell();
void ExitIntelmarket_Sell();
void HandleIntelmarket_Sell();
void RenderIntelmarket_Sell();

enum
{
	PHOTOFACT_NONE = 0,
	PHOTOFACT_TAKEN,
	PHOTOFACT_UPLOADED,
	PHOTOFACT_VERIFIED,
};

#endif //__INTELMARKET_H
