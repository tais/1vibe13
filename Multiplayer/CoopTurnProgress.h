#ifndef MULTIPLAYER_COOP_TURN_PROGRESS_H
#define MULTIPLAYER_COOP_TURN_PROGRESS_H

#include "CoopBook.h"

#include <cstdint>
#include <vector>

// How far the others are with their turn, for stock's bar at the top of the screen: one
// page, there only while somebody else than the players has the turn. The bar of a single
// player's game tells the same.
namespace CoopSession
{
struct CoopTurnProgress
{
	// Of so many this many have begun, the one who is at it now with them.
	std::uint16_t all = 0, begun = 0;

	bool valid() const noexcept { return all != 0 && begun <= all; }
	bool operator==(const CoopTurnProgress& other) const noexcept { return all == other.all && begun == other.begun; }
	bool operator!=(const CoopTurnProgress& other) const noexcept { return !(*this == other); }
};

inline std::vector<std::uint8_t> WriteCoopTurnProgress(const CoopTurnProgress& progress)
{
	CoopBookWriter page;
	page.u16(progress.all);
	page.u16(progress.begun);
	return page.bytes();
}

inline bool ReadCoopTurnProgress(const std::vector<std::uint8_t>& bytes, CoopTurnProgress& output)
{
	CoopBookReader page(bytes);
	CoopTurnProgress progress;
	progress.all = page.u16();
	progress.begun = page.u16();
	if (!page.done() || !progress.valid()) return false;
	output = progress;
	return true;
}
}

#endif
