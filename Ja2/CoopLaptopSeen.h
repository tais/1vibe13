#ifndef COOP_LAPTOP_SEEN_H
#define COOP_LAPTOP_SEEN_H

#include <Multiplayer/CoopLaptopOrders.h>

#include <cstdint>
#include <vector>

// What stock's laptop remembers of a visit: which words of the M.E.R.C. site were spoken,
// which bookmarks are set. The pages write it down themselves, so a client looks what
// changed and tells the server, instead of a hook at every place.
struct CoopLaptopMemory
{
	std::uint32_t told = 0, bookmarks = 0;
	std::uint8_t mercVisits = 0;
	std::vector<bool> mourned;
};
CoopLaptopMemory RememberCoopLaptop();
CoopSession::CoopLaptopSeenOrder CoopLaptopSeenSince(const CoopLaptopMemory& before);
// On the server for good, and on a client until the server's records have it too.
void ApplyCoopLaptopSeen(const CoopSession::CoopLaptopSeenOrder& seen);

#endif
