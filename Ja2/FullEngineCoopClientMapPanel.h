#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_PANEL_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_PANEL_H

#include "FullEngineCoopClientMapFilters.h"

#include <array>
#include <cstddef>
#include <cstdint>

// Stock's strategic-map bottom panel on the co-op client (S3): the panel art,
// the clock, the time-compression arrows with the speed text between them,
// the balance, the message list with its arrows and slider (S3d), the
// Laptop, Tactical and Options exit buttons (S3e), and the map's six filter
// buttons (S6a; on the map's frame, or in the panel in the 1280x720 layout,
// drawn after the panel so it never covers them). Drawn into the frame
// buffer from replicated state only; the client never runs the native map
// screen, its clock or its message list.
inline constexpr std::size_t FullEngineCoopClientMapPanelMessageRows = 16;

// Stock's exit buttons, in its MAP_EXIT_TO_* order.
enum class FullEngineCoopClientMapExit : std::uint8_t { Laptop, Tactical, Options, Count };
inline constexpr std::size_t FullEngineCoopClientMapExitCount =
	static_cast<std::size_t>(FullEngineCoopClientMapExit::Count);

struct FullEngineCoopClientMapPanelMessage
{
	const wchar_t* text = nullptr;  // one wrapped row, null-terminated
	std::uint8_t color = 0;         // stock font colour
};

struct FullEngineCoopClientMapPanelView
{
	std::uint32_t worldSeconds = 0;
	bool playerPaused = false;  // the player's pause (S5c): the clock reads stock's "Game Paused"
	std::size_t speedText = 0;  // row of stock's TimeCompression text table
	bool speedWhite = false;    // the flashing "Paused" text's current colour
	bool fasterEnabled = false, slowerEnabled = false;
	bool fasterPressed = false, slowerPressed = false;
	// Stock's localized balance title and the formatted balance (empty when
	// the economy is not known); the Screen supplies stock's texts.
	const wchar_t* balanceTitle = nullptr;
	const wchar_t* balance = nullptr;
	// The message list's rows shown, top first; the arrows' state and the
	// slider's offset down its bar (-1: no slider).
	std::array<FullEngineCoopClientMapPanelMessage, FullEngineCoopClientMapPanelMessageRows> messages{};
	std::size_t messageCount = 0;
	bool upEnabled = false, downEnabled = false, upPressed = false, downPressed = false;
	std::int32_t sliderOffset = -1;
	// The exit buttons (S3e), by FullEngineCoopClientMapExit: whether each
	// works now (a disabled one is hatched, as stock's) and whether it is held.
	std::array<bool, FullEngineCoopClientMapExitCount> exitEnabled{}, exitPressed{};
	// Stock's letter on the Laptop button while there is new mail; it blinks, so not in every frame.
	bool newMail = false;
	// The filter buttons (S6a), by FullEngineCoopClientMapFilter: whether each
	// filter is on (its frame) and whether the button works (a disabled one is
	// hatched, as stock's).
	std::array<bool, FullEngineCoopClientMapFilterCount> filterOn{}, filterEnabled{};
	// Stock has the weather's button only where the weather changes, and its
	// disease button stands before it: both move the buttons behind them.
	bool weatherButton = false, diseaseButton = false;
};

// What a point is over. MessageList is stock's message region (the wheel
// scrolls there); MessageBar is the slider's bar; Clock is stock's pause
// region around the clock (CreateMouseRegionForPauseOfClock).
enum class FullEngineCoopClientMapPanelHit : std::uint8_t
{
	None, Panel, Faster, Slower, Speed, MessageUp, MessageDown, MessageBar, MessageList, Laptop, Tactical, Options, Clock,
	// The filter buttons (S6a), in FullEngineCoopClientMapFilter's order.
	Towns, Mines, Teams, Militia, Airspace, Items, Weather, Intel
};
// A filter button's hit, and the filter a hit is (false for any other part).
inline FullEngineCoopClientMapPanelHit FullEngineCoopClientMapPanelFilterHit(FullEngineCoopClientMapFilter filter) noexcept
{
	return static_cast<FullEngineCoopClientMapPanelHit>(
		static_cast<std::uint8_t>(FullEngineCoopClientMapPanelHit::Towns) + static_cast<std::uint8_t>(filter));
}
inline bool FullEngineCoopClientMapPanelFilterOf(FullEngineCoopClientMapPanelHit hit,
	FullEngineCoopClientMapFilter& filter) noexcept
{
	const auto first = static_cast<std::uint8_t>(FullEngineCoopClientMapPanelHit::Towns);
	const auto value = static_cast<std::uint8_t>(hit);
	if (value < first || value - first >= FullEngineCoopClientMapFilterCount) return false;
	filter = static_cast<FullEngineCoopClientMapFilter>(value - first);
	return true;
}

struct FullEngineCoopClientMapPanelRect
{
	std::int32_t x = 0, y = 0, width = 0, height = 0;
};

// What the last frame drew, for the test client.
struct FullEngineCoopClientMapPanelDrawn
{
	std::uint64_t frames = 0;  // frames the panel was drawn
	std::array<wchar_t, 64> clock{}, speed{}, balance{};
	std::uint16_t fasterFrame = 0, slowerFrame = 0;  // stock arrow frames: grayed, normal or pressed
	std::uint16_t upFrame = 0, downFrame = 0;        // the message arrows' frames
	std::size_t messageCount = 0;                    // rows drawn
	std::int32_t sliderY = -1;                       // the slider's top, or -1
	// The exit buttons' frames (normal or pressed) and whether each was hatched.
	std::array<std::uint16_t, FullEngineCoopClientMapExitCount> exitFrames{};
	std::array<bool, FullEngineCoopClientMapExitCount> exitHatched{};
	// The filter buttons' frames and whether each was hatched (S6a).
	std::array<std::uint16_t, FullEngineCoopClientMapFilterCount> filterFrames{};
	std::array<bool, FullEngineCoopClientMapFilterCount> filterHatched{};
	// The rows drawn, cut at 191 characters (wider than any row at stock's widths).
	std::array<std::array<wchar_t, 192>, FullEngineCoopClientMapPanelMessageRows> messages{};
};

// Stock's message list geometry for the Screen: how many rows it shows
// (MAX_MESSAGES_ON_MAP_BOTTOM, at most FullEngineCoopClientMapPanelMessageRows),
// the width a row shows in (stock's MAP_LINE_WIDTH in the wide layout; 20 px
// less in the others, where stock's rows run 20 px past its clip), a text's
// width in the list's font, and the slider bar (its height and the slider's).
std::size_t FullEngineCoopClientMapPanelMessageShown() noexcept;
std::int32_t FullEngineCoopClientMapPanelMessageWidth() noexcept;
std::int32_t FullEngineCoopClientMapPanelTextWidth(const wchar_t* text, std::size_t length) noexcept;
bool FullEngineCoopClientMapPanelMessageBar(std::int32_t& top, std::int32_t& height, std::int32_t& slider) noexcept;

// Loads the panel's stock pictures once; false (logged) leaves it off.
bool FullEngineCoopClientMapPanelReady() noexcept;
void RenderFullEngineCoopClientMapPanel(const FullEngineCoopClientMapPanelView& view) noexcept;
// What a screen point is over: one of the controls, elsewhere on the panel, or off it.
FullEngineCoopClientMapPanelHit FullEngineCoopClientMapPanelAt(std::int32_t x, std::int32_t y) noexcept;
bool FullEngineCoopClientMapPanelRegion(FullEngineCoopClientMapPanelHit part, FullEngineCoopClientMapPanelRect& rect) noexcept;
const FullEngineCoopClientMapPanelDrawn& GetFullEngineCoopClientMapPanelDrawn() noexcept;

#endif
