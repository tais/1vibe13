#ifndef DEDICATED_COOP_BOOK_H
#define DEDICATED_COOP_BOOK_H

#include <Multiplayer/CoopBookServer.h>

#include <vector>

// The chapters and orders of the shared book (Multiplayer/CoopBook.h) that this server
// knows. A subject adds one row to each table it needs; its functions live in its own file.
const std::vector<CoopSession::CoopBookChapterRow>& DedicatedCoopBookChapters();
const std::vector<CoopSession::CoopBookOrderRow>& DedicatedCoopBookOrders();

// An autoresolved battle and the placement before one each hold the whole campaign: beside
// `window`, the chapter of its own screen, only what the players do around the game goes
// on. That is their chat, their names, the shared options, what somebody who comes back still
// has of the campaign, and the answer to a question about an older save that was asked before
// the battle.
bool DedicatedCoopOrderGoesWith(CoopSession::CoopBookChapter window, std::uint16_t kind) noexcept;

#endif
