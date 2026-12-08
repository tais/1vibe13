#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_PANEL_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_PANEL_H

#include <array>
#include <cstddef>
#include <cstdint>

// Stock's strategic-map bottom panel on the co-op client (S3): the panel art,
// the clock, the time-compression arrows with the speed text between them,
// and the balance. Drawn into the frame buffer from replicated state only;
// the client never runs the native map screen or its clock.
struct FullEngineCoopClientMapPanelView
{
	std::uint32_t worldSeconds = 0;
	std::size_t speedText = 0;  // row of stock's TimeCompression text table
	bool speedWhite = false;    // the flashing "Paused" text's current colour
	bool fasterEnabled = false, slowerEnabled = false;
	bool fasterPressed = false, slowerPressed = false;
	// Stock's localized balance title and the formatted balance (empty when
	// the economy is not known); the Screen supplies stock's texts.
	const wchar_t* balanceTitle = nullptr;
	const wchar_t* balance = nullptr;
};

enum class FullEngineCoopClientMapPanelHit : std::uint8_t { None, Panel, Faster, Slower, Speed };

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
};

// Loads the panel's stock pictures once; false (logged) leaves it off.
bool FullEngineCoopClientMapPanelReady() noexcept;
void RenderFullEngineCoopClientMapPanel(const FullEngineCoopClientMapPanelView& view) noexcept;
// What a screen point is over: one of the controls, elsewhere on the panel, or off it.
FullEngineCoopClientMapPanelHit FullEngineCoopClientMapPanelAt(std::int32_t x, std::int32_t y) noexcept;
bool FullEngineCoopClientMapPanelRegion(FullEngineCoopClientMapPanelHit part, FullEngineCoopClientMapPanelRect& rect) noexcept;
const FullEngineCoopClientMapPanelDrawn& GetFullEngineCoopClientMapPanelDrawn() noexcept;

#endif
