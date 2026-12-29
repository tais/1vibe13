#ifndef DEDICATED_COOP_LAPTOP_ORDERS_H
#define DEDICATED_COOP_LAPTOP_ORDERS_H

#include <Multiplayer/CoopBookServer.h>

#include <vector>

// What a player orders on stock's laptop (Multiplayer/CoopLaptopOrders.h), checked again
// and carried out with stock's own functions. One row per order for DedicatedCoopBook.cpp.
const std::vector<CoopSession::CoopBookOrderRow>& DedicatedCoopLaptopOrders();

#endif
