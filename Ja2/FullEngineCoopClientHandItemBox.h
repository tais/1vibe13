#ifndef JA2_FULL_ENGINE_COOP_CLIENT_HAND_ITEM_BOX_H
#define JA2_FULL_ENGINE_COOP_CLIENT_HAND_ITEM_BOX_H

#include "Engine/Adapters/JA2/HandItemQuestion.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

// Stock's boxes for the item in hand (MessageBoxScreen.cpp, DoMessageBox): what
// to do with a body (MSG_BOX_BASIC_MEDIUM_BUTTONS, four buttons under each
// other) and a bomb's delay, frequency or network (MSG_BOX_BASIC_SMALL_BUTTONS,
// one, two or four rows of four), centred on the screen, with stock's places,
// pictures and words. Draws the view its owner built into the frame buffer
// every frame; nothing here reads game state or decides anything.
inline constexpr std::size_t FullEngineCoopClientHandItemBoxMostButtons = 16;

struct FullEngineCoopClientHandItemBoxPlace
{
	std::int32_t x = 0, y = 0;
};

// How much taller than its text and one row DoMessageBox makes the box.
constexpr std::int32_t FullEngineCoopClientHandItemBoxExtraHeight(HandItemQuestion question) noexcept
{
	switch (HandItemQuestionButtons(question))
	{
		case 8: return 50;
		case 16: return 90;
		default: return question == HandItemQuestion::CorpseUse ? 120 : 0;
	}
}

// Where DoMessageBox puts a button (0 the first) in a box of that size.
constexpr FullEngineCoopClientHandItemBoxPlace FullEngineCoopClientHandItemBoxButtonPlace(
	HandItemQuestion question, std::size_t button, std::int32_t width, std::int32_t height) noexcept
{
	const std::int32_t at = static_cast<std::int32_t>(button);
	const std::int32_t smallWidth = 31, rowHeight = 20, gap = 8;
	if (question == HandItemQuestion::CorpseUse)
		return {(width - 115) / 2, height - rowHeight - 130 - smallWidth - gap + 35 * (at + 1)};
	const std::int32_t left = (width - smallWidth * 4 - gap * 3) / 2 + (at % 4) * (smallWidth + gap);
	switch (HandItemQuestionButtons(question))
	{
		case 8: return {left, height - rowHeight - 10 - 50 - (smallWidth - gap) + smallWidth * (at / 4 + 1)};
		case 16: return {left, height - rowHeight - 10 - 90 - 6 - (smallWidth - gap) + (smallWidth - 2) * (at / 4 + 1)};
		default: return {left, height - rowHeight - 10};
	}
}

// Stock's button texts for a bomb: 1-4, 1-4 with A-D under them, or 1-A to 4-D.
// Empty for a body, whose buttons are words from the string tables.
inline std::array<wchar_t, 4> FullEngineCoopClientHandItemBoxLabel(HandItemQuestion question, std::size_t button) noexcept
{
	std::array<wchar_t, 4> label{};
	const std::size_t buttons = HandItemQuestionButtons(question);
	if (question == HandItemQuestion::CorpseUse || button >= buttons) return label;
	if (buttons == 16)
	{
		label[0] = static_cast<wchar_t>(L'1' + button / 4);
		label[1] = L'-';
		label[2] = static_cast<wchar_t>(L'A' + button % 4);
	}
	else label[0] = static_cast<wchar_t>(button < 4 ? L'1' + button : L'A' + (button - 4));
	return label;
}

// The button (from 1) a key stands for, 0 for none: the number or the letter on
// it. The sixteen have two each, and a body's are words: no key.
constexpr std::uint8_t FullEngineCoopClientHandItemBoxKey(HandItemQuestion question, std::uint32_t key) noexcept
{
	const std::uint8_t buttons = HandItemQuestionButtons(question);
	if (question == HandItemQuestion::CorpseUse || buttons == 0 || buttons == 16) return 0;
	if (key >= '1' && key <= '4') return static_cast<std::uint8_t>(key - '1' + 1);
	if (buttons != 8) return 0;
	if (key >= 'a' && key <= 'd') return static_cast<std::uint8_t>(key - 'a' + 5);
	return key >= 'A' && key <= 'D' ? static_cast<std::uint8_t>(key - 'A' + 5) : std::uint8_t{0};
}

struct FullEngineCoopClientHandItemBoxView
{
	HandItemQuestion question = HandItemQuestion::None;
	const wchar_t* text = nullptr;
	std::array<const wchar_t*, FullEngineCoopClientHandItemBoxMostButtons> buttons{};
	std::int32_t pressed = -1;  // the button held down, 0 the first
};

// What the last frame drew, for the clicks and the test client.
struct FullEngineCoopClientHandItemBoxDrawn
{
	bool shown = false;
	HandItemQuestion question = HandItemQuestion::None;
	std::int32_t x = 0, y = 0, width = 0, height = 0;
	std::int32_t buttonWidth = 0, buttonHeight = 0, pressed = -1;
	std::size_t buttonCount = 0;
	std::array<FullEngineCoopClientHandItemBoxPlace, FullEngineCoopClientHandItemBoxMostButtons> buttons{};
};

// Draws the box (null: none, and its box is released). False when it could not.
bool RenderFullEngineCoopClientHandItemBox(const FullEngineCoopClientHandItemBoxView* view) noexcept;
// The button under a screen point, 0 the first (-1: none).
std::int32_t FullEngineCoopClientHandItemBoxButtonAt(std::int32_t x, std::int32_t y) noexcept;
const FullEngineCoopClientHandItemBoxDrawn& GetFullEngineCoopClientHandItemBoxDrawn() noexcept;

#endif
