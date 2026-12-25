#ifndef JA2_COOP_CLIENT_MESSAGES_H
#define JA2_COOP_CLIENT_MESSAGES_H

// Stock's tactical message lines on the co-op client. The server's lines and
// the client's own go into stock's queue (Utils/message.cpp), which shows them
// its own way: rows and gaps, one line a frame, place, age and beep.

struct FullEngineCoopClientMessageView;

// Every tactical frame, after the world and the panels. While talking, and
// under the overhead map, stock's lines are hidden and their time stands still.
void RenderCoopClientMessages(bool talking, bool overheadMap, bool newInventory) noexcept;
// The tactical view is gone: stock starts the next one with no lines.
void CloseCoopClientMessages() noexcept;
// Stock's F12 takes away the lines on the screen, and Ctrl+F12 also those that
// still wait for a free row.
void ClearCoopClientMessages(bool waitingToo) noexcept;
// Every frame: stock's beep for a new line on the map screen.
void BeepForCoopClientMapMessages(bool mapShown) noexcept;
// The lines on the screen now, for read-only diagnostics.
bool CaptureCoopClientMessages(FullEngineCoopClientMessageView& output) noexcept;

#endif
