#ifndef JA2_FULL_ENGINE_COOP_CLIENT_MAP_BOXES_H
#define JA2_FULL_ENGINE_COOP_CLIENT_MAP_BOXES_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Stock's strategic-map menus and message box on the co-op client's map, for
// the team list's contract (S2b) and assignment (S2c) menus:
// - a menu is stock's popup box (PopUpBox.cpp, popup.sti's borders over
//   popupbackground.pcx, MAP_SCREEN_FONT, stock's colours, margins and line
//   space: Assignments.cpp CreateContractBox, CreateAssignmentsBox);
// - a message is stock's basic message box (MessageBoxScreen.cpp DoMessageBox
//   for DoMapMessageBox: a dialog merc popup box centred over the map, with
//   popupbuttons.sti's OK, or YES and NO).
// Each draws the view its owner built into the frame buffer every frame;
// nothing here reads game state or decides anything.

// Loads stock's pictures once; false (logged once) leaves the menus off.
bool FullEngineCoopClientMapBoxesReady() noexcept;

struct FullEngineCoopClientMapPopupView
{
	const wchar_t* const* lines = nullptr;  // the texts, null-terminated
	std::size_t lineCount = 0;
	bool centred = false;                   // POPUP_BOX_FLAG_CENTER_TEXT
	std::int32_t titleLine = -1;            // a line drawn in FONT_YELLOW (SetBoxLineForeground)
	std::int32_t whiteLine = -1;            // a line drawn in FONT_WHITE (the move box's title)
	std::uint64_t shaded = 0;               // a bit per line: FONT_GRAY7 (ShadeStringInBox)
	std::uint64_t secondary = 0;            // a bit per line: FONT_YELLOW (SecondaryShadeStringInBox)
	std::int32_t highlight = -1;            // the line in FONT_WHITE
	std::int32_t x = 0, y = 0;              // where the box opens (stock's DrawBox clamps it)
};

// Where the last frame drew a box: its line regions.
struct FullEngineCoopClientMapPopupDrawn
{
	bool shown = false;
	std::int32_t x = 0, y = 0, width = 0, height = 0, lineTop = 0, lineHeight = 0;
	std::size_t lineCount = 0;
};

class FullEngineCoopClientMapPopup
{
public:
	static constexpr std::size_t MostLines = 64;  // a bit per line

	// Draws the box (null: none, and its box is released).
	void render(const FullEngineCoopClientMapPopupView* view) noexcept;
	// The line under a screen point as stock's line regions place it (-1: none,
	// the box's margins included).
	std::int32_t lineAt(std::int32_t x, std::int32_t y) const noexcept;
	const FullEngineCoopClientMapPopupDrawn& drawn() const noexcept { return drawn_; }
	// A line's text as the box was built.
	const wchar_t* text(std::size_t line) const noexcept
	{
		return line < texts_.size() ? texts_[line].c_str() : L"";
	}

private:
	bool build(const FullEngineCoopClientMapPopupView& view);
	bool same(const FullEngineCoopClientMapPopupView& view) const noexcept;
	void release() noexcept;

	std::int32_t box_ = -1;
	std::vector<std::wstring> texts_;
	bool centred_ = false;
	std::int32_t titleLine_ = -1, whiteLine_ = -1, x_ = 0, y_ = 0;
	FullEngineCoopClientMapPopupDrawn drawn_;
};

inline constexpr std::size_t FullEngineCoopClientMapMessageButtons = 3;
struct FullEngineCoopClientMapMessageView
{
	const wchar_t* text = nullptr;               // the message
	// OK alone, YES and NO, YES, NO and LIE, or two places and Rehire (MSG_BOX_FLAG_GENERICCONTRACT)
	std::array<const wchar_t*, FullEngineCoopClientMapMessageButtons> buttons{};
	std::size_t buttonCount = 1;
	std::int32_t pressed = -1;                   // the button held down
	// DoMessageBox without a centring rect, as tactical asks (11.24): centred
	// on the whole screen rather than over the map.
	bool wholeScreen = false;
};

// MessageBoxScreen.cpp: the buttons' size and gap, and where DoMessageBox puts them from
// the box's left side: one or two in its middle. Three begin at a third of what two leave.
inline constexpr std::int32_t FullEngineCoopClientMapMessageButtonWidth = 61, FullEngineCoopClientMapMessageButtonHeight = 20,
	FullEngineCoopClientMapMessageButtonGap = 15;
constexpr std::int32_t FullEngineCoopClientMapMessageButtonX(std::int32_t boxWidth, std::int32_t count, std::int32_t button) noexcept
{
	const std::int32_t step = FullEngineCoopClientMapMessageButtonWidth + FullEngineCoopClientMapMessageButtonGap;
	const std::int32_t left = count >= 3 ? (boxWidth - (step + FullEngineCoopClientMapMessageButtonWidth)) / 3
		: (boxWidth - ((count - 1) * step + FullEngineCoopClientMapMessageButtonWidth)) / 2;
	return left + button * step;
}

struct FullEngineCoopClientMapMessageDrawn
{
	bool shown = false;
	std::int32_t x = 0, y = 0, width = 0, height = 0;
	std::size_t buttonCount = 0;
	std::array<std::int32_t, FullEngineCoopClientMapMessageButtons> buttonX{}, buttonY{};
	std::int32_t buttonWidth = 0, buttonHeight = 0, pressed = -1;
};

class FullEngineCoopClientMapMessage
{
public:
	// Draws the message (null: none, and its box is released).
	void render(const FullEngineCoopClientMapMessageView* view) noexcept;
	// The button under a screen point (-1: none).
	std::int32_t buttonAt(std::int32_t x, std::int32_t y) const noexcept;
	const FullEngineCoopClientMapMessageDrawn& drawn() const noexcept { return drawn_; }

private:
	void release() noexcept;

	std::int32_t box_ = -1;
	std::wstring text_;
	std::uint16_t width_ = 0, height_ = 0;
	FullEngineCoopClientMapMessageDrawn drawn_;
};

// Stock's message box with four choices one under the other (DoMessageBox with
// MSG_BOX_BASIC_MEDIUM_BUTTONS and MSG_BOX_FLAG_GENERIC_FOUR_BUTTONS), centred on
// the whole screen: what a merc does with a mine (ExtendedDisarmMessageBox).
inline constexpr std::size_t FullEngineCoopClientMapChoices = 4;
struct FullEngineCoopClientMapChoiceView
{
	const wchar_t* text = nullptr;
	std::array<const wchar_t*, FullEngineCoopClientMapChoices> buttons{};
	std::int32_t pressed = -1;                   // the button held down
};
struct FullEngineCoopClientMapChoiceDrawn
{
	bool shown = false;
	std::int32_t buttonX = 0, buttonWidth = 0, buttonHeight = 0;
	std::array<std::int32_t, FullEngineCoopClientMapChoices> buttonY{};
};
class FullEngineCoopClientMapChoice
{
public:
	// Draws the box (null: none, and its box is released).
	void render(const FullEngineCoopClientMapChoiceView* view) noexcept;
	// The button under a screen point (-1: none).
	std::int32_t buttonAt(std::int32_t x, std::int32_t y) const noexcept;
	const FullEngineCoopClientMapChoiceDrawn& drawn() const noexcept { return drawn_; }
private:
	void release() noexcept;
	std::int32_t box_ = -1;
	std::wstring text_;
	std::uint16_t width_ = 0, height_ = 0;
	FullEngineCoopClientMapChoiceDrawn drawn_;
};

// Stock's "Exiting Sector" menu (Strategic Exit GUI.cpp: InternalInitSectorExitMenu,
// UpdateSectorExitMenu, RenderSectorExitMenu; 11.26): a dialog merc popup box
// with the title (100 wide, margins 85, 2 and 75) centred over the tactical
// view above the panel's line, popupradiobuttons.sti's radio buttons for the
// selected merc and the whole squad, popupcheck.sti's check box for loading
// the sector across (or going to the map), each option's words in FONT12ARIAL
// (dark grey when disabled, light yellow while the mouse is in an enabled
// one's region, else white), and popupbuttons.sti's OK and Cancel. A disabled
// button shows its hilite frame under stock's hatch.
inline constexpr std::size_t FullEngineCoopClientSectorExitOptions = 3;  // single, squad, load
struct FullEngineCoopClientSectorExitMenuView
{
	const wchar_t* title = nullptr;
	std::array<const wchar_t*, FullEngineCoopClientSectorExitOptions> options{};
	std::array<bool, FullEngineCoopClientSectorExitOptions> on{}, enabled{};
	std::int32_t highlight = -1;                  // the option the mouse is in
	std::array<const wchar_t*, 2> buttons{};      // OK and Cancel
	std::int32_t pressed = -1;                    // the button held down
};
struct FullEngineCoopClientSectorExitMenuDrawn
{
	bool shown = false;
	std::int32_t x = 0, y = 0, width = 0, height = 0;
	std::array<std::int32_t, 2> buttonX{}, buttonY{};
	std::int32_t buttonWidth = 0, buttonHeight = 0, pressed = -1;
};
class FullEngineCoopClientSectorExitMenu
{
public:
	// Draws the menu (null: none, and its box is released).
	void render(const FullEngineCoopClientSectorExitMenuView* view) noexcept;
	// The button under a screen point: 0 OK, 1 Cancel, -1 none.
	std::int32_t buttonAt(std::int32_t x, std::int32_t y) const noexcept;
	// The option whose stock region holds the point (-1: none).
	std::int32_t optionAt(std::int32_t x, std::int32_t y) const noexcept;
	const FullEngineCoopClientSectorExitMenuDrawn& drawn() const noexcept { return drawn_; }
private:
	void release() noexcept;
	std::int32_t box_ = -1;
	std::wstring title_;
	std::uint16_t width_ = 0, height_ = 0;
	FullEngineCoopClientSectorExitMenuDrawn drawn_;
};

#endif
