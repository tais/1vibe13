#ifndef DEDICATED_COOP_BOOK_H
#define DEDICATED_COOP_BOOK_H

#include <Multiplayer/CoopBookServer.h>

#include <vector>

// The chapters and orders of the shared book (Multiplayer/CoopBook.h) that this server
// knows. A subject adds one row to each table it needs; its functions live in its own file.
const std::vector<CoopSession::CoopBookChapterRow>& DedicatedCoopBookChapters();
const std::vector<CoopSession::CoopBookOrderRow>& DedicatedCoopBookOrders();

#endif
