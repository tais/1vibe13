#ifndef COOP_CLIENT_LAPTOP_ORDERS_H
#define COOP_CLIENT_LAPTOP_ORDERS_H

#include <Multiplayer/CoopBook.h>

// What the pages of stock's laptop ask for (Laptop/LaptopGate.h) goes to the server from
// here (Multiplayer/CoopLaptopOrders.h), one order after the other. Orders nobody waits for
// (a mail was read) queue up and also go out after the laptop is closed; of the others one
// is under way at a time, and the page hears the answer between two frames.

// From now on the pages order from the server.
void OpenCoopClientLaptopOrders() noexcept;
void CloseCoopClientLaptopOrders() noexcept;

// The server answered what a page asked for, and the records it changed are here: first
// they are loaded, then the page hears it.
bool CoopClientLaptopAnswered() noexcept;
void TellCoopClientLaptopAnswer();

// After the records were loaded: what the player saw a moment ago stays seen.
void CoopClientLaptopLoaded();
// After a frame: whatever the pages said for the first time goes to the server.
void LookAtCoopClientLaptop();

// Once a frame, on every co-op screen, by the shared book.
void ServeCoopClientLaptopOrders();
bool TakeCoopClientLaptopAnswer(const CoopSession::CoopBookAnswer& answer);
// A refusal that came when its page was already on its way out, once.
bool TakeUnheardCoopClientLaptopAnswer(CoopSession::CoopBookAnswer& answer);

#endif
