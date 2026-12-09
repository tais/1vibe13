#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_CONTRACT_PANEL_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_CONTRACT_PANEL_H

#include <array>
#include <cstddef>
#include <cstdint>

// Stock's contract menu and its "Are you sure?" question on the co-op client's
// map (S2b). The menu is stock's popup box (PopUpBox.cpp, with popup.sti's
// borders over popupbackground.pcx, in MAP_SCREEN_FONT and stock's colours:
// Assignments.cpp CreateContractBox); the question is stock's basic message
// box (MessageBoxScreen.cpp DoMessageBox for DoMapMessageBox: a dialog merc
// popup box centred over the map, with popupbuttons.sti's YES and NO). Both are
// drawn into the frame buffer every frame from the view the Screen builds.
inline constexpr std::size_t FullEngineCoopClientMapContractLines = 7;  // stock's MAX_CONTRACT_MENU_STRING_COUNT

struct FullEngineCoopClientMapContractMenuView
{
	// Stock's line texts, the prices already in them (the Screen's stock strings).
	std::array<const wchar_t*, FullEngineCoopClientMapContractLines> lines{};
	std::uint8_t shaded = 0;       // a bit per line
	std::int32_t highlight = -1;   // the highlighted line
	std::int32_t x = 0, y = 0;     // where the menu opens (stock clamps it onto the screen)
};

struct FullEngineCoopClientMapContractQuestionView
{
	const wchar_t* text = nullptr;  // the question
	const wchar_t* yes = nullptr;   // the buttons' texts
	const wchar_t* no = nullptr;
	std::int32_t pressed = -1;      // the button held down: 0 YES, 1 NO
};

// What the last frame drew, for the test client.
struct FullEngineCoopClientMapContractDrawn
{
	std::uint64_t frames = 0;
	bool menu = false;
	std::int32_t menuX = 0, menuY = 0, menuWidth = 0, menuHeight = 0, lineTop = 0, lineHeight = 0;
	std::uint8_t shaded = 0;
	std::int32_t highlight = -1;
	std::array<std::array<wchar_t, 48>, FullEngineCoopClientMapContractLines> lines{};
	bool question = false;
	std::int32_t questionX = 0, questionY = 0, questionWidth = 0, questionHeight = 0;
	std::array<std::int32_t, 2> buttonX{}, buttonY{};
	std::int32_t buttonWidth = 0, buttonHeight = 0, pressed = -1;
};

// Loads stock's pictures once; false (logged) leaves the menu off.
bool FullEngineCoopClientMapContractReady() noexcept;
// Draws the menu (null: none, and its box is released).
void RenderFullEngineCoopClientMapContractMenu(const FullEngineCoopClientMapContractMenuView* view) noexcept;
// The menu line under a screen point as stock's line regions place it (-1: none).
std::int32_t FullEngineCoopClientMapContractMenuLineAt(std::int32_t x, std::int32_t y) noexcept;
// Draws the question (null: none, and its box is released).
void RenderFullEngineCoopClientMapContractQuestion(const FullEngineCoopClientMapContractQuestionView* view) noexcept;
// The question's button under a screen point: 0 YES, 1 NO, -1 none.
std::int32_t FullEngineCoopClientMapContractQuestionButtonAt(std::int32_t x, std::int32_t y) noexcept;
const FullEngineCoopClientMapContractDrawn& GetFullEngineCoopClientMapContractDrawn() noexcept;

#endif
