#ifndef LAPTOP_GATE_H
#define LAPTOP_GATE_H

#include "types.h"

// Stock's laptop on a co-op client. The campaign it shows there is a copy of the
// server's (Ja2/CoopClientMirror.h): it may be read freely, but what a page would change
// in it has to be ordered from the server. Everywhere else `mirror` is false and stock's
// laptop works as it always did.
struct LaptopGate
{
	bool mirror = false;
	// What the finances page works out from sectors, towns and mines, which a client
	// does not have: the server's numbers.
	INT32 projectedIncome = 0;
	INT32 projectedExpenses = 0;
};
extern LaptopGate gLaptopGate;

#endif
