#ifndef COOP_CLIENT_BOOK_H
#define COOP_CLIENT_BOOK_H

#include <Multiplayer/CoopBook.h>

#include <cstdint>
#include <vector>

// The client's side of the shared book (Multiplayer/CoopBook.h): a screen reads its
// pages here, sends its orders here, and may take the answer to its own chapter's
// orders with one row in CoopClientBook.cpp.

// The chapter's page as the server last sent it, or null: nothing to show.
const CoopSession::CoopBookPage* CoopClientBookPage(CoopSession::CoopBookChapter chapter, std::uint8_t number = 0) noexcept;
// Goes up with every page of the chapter, also when a lost connection takes them away.
std::uint64_t CoopClientBookChanges(CoopSession::CoopBookChapter chapter) noexcept;

// One order at a time: false when another is still under way or there is no session, so
// the click does nothing, as while the game is busy. `seen` is the page's revision when
// the player's choice depends on what that page shows.
bool SendCoopClientBookOrder(std::uint16_t kind, const CoopSession::CoopBookWriter& order, std::uint64_t seen = 0) noexcept;
bool CoopClientBookOrderPending() noexcept;

// What a chapter does itself with the answer to one of its orders; false = say the usual.
struct CoopClientBookAnswerRow
{
	CoopSession::CoopBookChapter chapter;
	bool (*take)(const CoopSession::CoopBookAnswer& answer);
};
const std::vector<CoopClientBookAnswerRow>& CoopClientBookAnswers();

// The words for an answer nobody else says; null when it needs none.
const wchar_t* CoopClientBookAnswerText(const CoopSession::CoopBookAnswer& answer) noexcept;

// Once a frame, on every co-op screen. `tell` shows one line the way stock does.
void ServeCoopClientBook(void (*tell)(const wchar_t* text)) noexcept;

#endif
