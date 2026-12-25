#ifndef JA2_COOP_CLIENT_MESSAGES_H
#define JA2_COOP_CLIENT_MESSAGES_H

// Stock's tactical message lines on the co-op client. The server's lines and
// the client's own go into stock's queue (Utils/message.cpp), which shows them
// its own way: rows and gaps, one line a frame, place, age and beep.

#include <cstdint>

struct FullEngineCoopClientMessageView;

// Every tactical frame of a loaded sector (the server's world generation),
// after the world and the panels. While talking, and under the overhead map,
// stock's lines are hidden and their time stands still.
void RenderCoopClientMessages(std::uint64_t world, bool talking, bool overheadMap, bool newInventory) noexcept;
// The tactical view is gone. As stock, the next one starts with no lines, but
// for the same sector a moment later they stand as they stood.
void CloseCoopClientMessages() noexcept;
// Stock's F12 takes away the lines on the screen, and Ctrl+F12 also those that
// still wait for a free row.
void ClearCoopClientMessages(bool waitingToo) noexcept;
// Every frame: stock's beep for a new line on the map screen.
void BeepForCoopClientMapMessages(bool mapShown) noexcept;
// The lines on the screen now, for read-only diagnostics.
bool CaptureCoopClientMessages(FullEngineCoopClientMessageView& output) noexcept;

#endif
