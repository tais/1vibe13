#ifndef BOBBY_RAY_CART_H
#define BOBBY_RAY_CART_H

#include "types.h"
#include "LaptopSave.h"

#include <vector>

// The server's side of Bobby Ray's order form: what stock does when the player accepts it,
// with the cart in BobbyRayPurchases and nothing of a page.
// TooMany: the post carries no more parcels at a time.
enum class BobbyRaySale : UINT8 { Done, Invalid, Changed, NoMoney, TooMany, Failed };

// Sends the cart to the destination (its number, PostalService.h), takes it out of the
// shop and pays, when all of it is still there and costs no more than the price. Only
// `Failed` may have changed something already. The cart is empty afterwards.
BobbyRaySale SellBobbyRayCart(UINT16 destination, UINT8 service, INT32 price);

// A client's page: takes out of BobbyRayPurchases what the shop does not have any more.
// True when all of it is there.
bool KeepWhatBobbyRayHas();

// A client's page: `sold`, the cart it ordered, belongs to the team now. What the player put
// into BobbyRayPurchases since then stays there.
void TakeSoldCartOut(const std::vector<BobbyRayPurchaseStruct>& sold);

#endif
