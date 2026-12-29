#ifndef JA2_COOP_WAITING_WINDOW_H
#define JA2_COOP_WAITING_WINDOW_H

// The picture of a co-op client that has no game yet: it waits for the server, which may
// still be starting or going back to an older save. Shown after a moment, gone as soon
// as the server answers; Esc or closing it gives up.

// Call often while waiting. False when the player gave up.
bool ServeCoopWaitingWindow() noexcept;
void CloseCoopWaitingWindow() noexcept;

#endif
