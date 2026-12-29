#ifndef JA2_DEDICATED_COOP_MESSAGE_LOG_H
#define JA2_DEDICATED_COOP_MESSAGE_LOG_H

#include <Multiplayer/CoopMessageLog.h>
#include <cstdint>

// While bound, every line the stock message history keeps on the dedicated
// server (the map screen's list: interrupts, special hits, drinks, repairs,
// arrivals) also goes into the replicated message log, so both players read
// what stock prints, in stock's colours. Lines outside a session are dropped.
void BindDedicatedCoopMessageLog(CoopSession::CoopMessageLogLedger& ledger) noexcept;
void UnbindDedicatedCoopMessageLog(CoopSession::CoopMessageLogLedger& ledger) noexcept;
// Appends what stock's list held when the campaign was saved, for the list under the map
// only. Call it right after binding.
void AppendDedicatedCoopSavedMessages() noexcept;
// One stock line as a replicated one: UTF-16 units, anything outside the
// basic plane as '?', cut at the line capacity. False for an empty text or a
// priority outside the stock history's.
bool MakeDedicatedCoopMessageLine(std::uint16_t color, std::uint8_t priority, const wchar_t* text,
	CoopSession::CoopMessageLine& output) noexcept;
#endif
