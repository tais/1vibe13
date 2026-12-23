#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MONEY_BOX_PANEL_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MONEY_BOX_PANEL_H

#include "FullEngineCoopClientMoneyBox.h"

#include <array>
#include <cstdint>

// Stock's money box, drawn only. The Screen builds the view (the words come
// from Text.h, which this file does not include) and decides what a click does.
struct FullEngineCoopClientMoneyBoxView
{
	FullEngineCoopClientMoneyBoxLayout layout{};
	std::array<const wchar_t*, 4> buttons{};  // gzMoneyAmounts: $1000, $100, $10, Done
	const wchar_t* label = nullptr;           // gzMoneyAmounts 4 (split) or 5 (from the account)
	std::array<const wchar_t*, 4> words{};    // gMoneyStatsDesc 0..3 or 4..7
	const wchar_t* remaining = nullptr;       // FormatMoney's amounts
	const wchar_t* removing = nullptr;
	const wchar_t* name = nullptr;            // LoadItemInfo: the money's, or the account's
	const wchar_t* description = nullptr;
	std::int32_t pressed = -1;                // the button held down
};

struct FullEngineCoopClientMoneyBoxDrawn
{
	bool shown = false;
	FullEngineCoopClientMoneyBoxLayout layout{};
	std::int32_t pressed = -1;
	std::uint64_t frames = 0;
};

// False when stock's pictures cannot be loaded (logged once): then the box may
// not open, and nothing waits on a click in it.
bool FullEngineCoopClientMoneyBoxReady() noexcept;
// Draws the box (null: none; the world and the panel under it are redrawn).
void RenderFullEngineCoopClientMoneyBox(const FullEngineCoopClientMoneyBoxView* view) noexcept;
const FullEngineCoopClientMoneyBoxDrawn& GetFullEngineCoopClientMoneyBoxDrawn() noexcept;

#endif
