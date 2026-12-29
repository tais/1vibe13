#ifndef COOP_CLIENT_STOCK_SCREENS_H
#define COOP_CLIENT_STOCK_SCREENS_H

// Stock's own laptop, with stock's message boxes over it, on a co-op client: the same
// pictures, regions, sounds and keys as in single player, on the copy of the campaign that
// the server keeps up to date (CoopClientMirror.h). What a page would change goes to the
// server as an order (LaptopGate.h); nothing is applied here.
//
// The game loop of a client runs no stock screen by itself (gameloop.cpp), so this file does
// for these two what GameLoop does for all of them, once a frame, and nothing more: no
// campaign time, no events, no saves. The network is served between the frames as always.

// From the next frame on the laptop is on the screen. False while the campaign's records
// are still on their way.
bool OpenCoopClientLaptop() noexcept;
bool CoopClientStockScreenOpen() noexcept;
// One frame. False: the player left, and the map is shown again.
bool RunCoopClientStockScreen() noexcept;
// At once, whatever is open: something needs the player now.
void CloseCoopClientStockScreen() noexcept;

#endif
