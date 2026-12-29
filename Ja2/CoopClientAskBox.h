#ifndef COOP_CLIENT_ASK_BOX_H
#define COOP_CLIENT_ASK_BOX_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Stock's basic message box (MessageBoxScreen.cpp DoMessageBox) on the co-op client, with
// what FullEngineCoopClientMapMessage does not have: buttons with words of their own, and the
// drop-down list with OK. It draws what its owner gives it, every frame.
enum class CoopClientAskShape : std::uint8_t
{
	Row,      // MSG_BOX_BASIC_STYLE: one OK, YES and NO, or four in a row
	SmallRow, // MSG_BOX_BASIC_SMALL_BUTTONS: four in a row
	Column,   // MSG_BOX_BASIC_MEDIUM_BUTTONS: four below one another
	Eight     // the same buttons, four rows of two
};
struct CoopClientAskView
{
	const wchar_t* text = nullptr;
	CoopClientAskShape shape = CoopClientAskShape::Row;
	// As many as the shape has.
	std::vector<std::wstring> buttons;
	std::int32_t pressed = -1;
	// The drop-down's entries (LAPTOP DropDown.cpp), none for a box without one.
	std::vector<std::wstring> choices;
	std::size_t choice = 0;
	bool dropped = false;
	// Without buttons: room for a line to type in at the foot (MSG_BOX_FLAG_INPUTBOX), which
	// the owner draws.
	bool entry = false;
	// Tactical centres on the whole screen, the map above the panel's line.
	bool wholeScreen = false;
};

struct CoopClientAskDrawn
{
	bool shown = false;
	std::int32_t x = 0, y = 0, width = 0, height = 0;
	std::size_t buttons = 0;
	std::array<std::int32_t, 8> buttonX{}, buttonTop{};
	std::int32_t buttonY = 0, buttonWidth = 0, buttonHeight = 0; // buttonY: the first row's
	// The drop-down: its head, and the entries below it while it is open.
	bool list = false;
	std::int32_t listX = 0, listY = 0, listWidth = 0, rowTop = 0, rowHeight = 0;
	std::size_t rows = 0;
};

class CoopClientAskBox
{
public:
	// False when stock's buttons are missing from the install: nobody may be asked then,
	// for the box takes all input until it is answered.
	static bool ready() noexcept;
	// Draws the box; null releases it.
	void render(const CoopClientAskView* view) noexcept;
	std::int32_t buttonAt(std::int32_t x, std::int32_t y) const noexcept;
	// The head of the drop-down list, and the entry under a point while it is open.
	bool headAt(std::int32_t x, std::int32_t y) const noexcept;
	std::int32_t rowAt(std::int32_t x, std::int32_t y) const noexcept;
	const CoopClientAskDrawn& drawn() const noexcept { return drawn_; }

private:
	void release() noexcept;
	std::int32_t box_ = -1;
	std::wstring text_;
	std::size_t shape_ = 0;
	std::uint16_t width_ = 0, height_ = 0;
	CoopClientAskDrawn drawn_;
};

// Stock's fast help (mousesystem.cpp DisplayFastHelp) above a line of a menu.
void DrawCoopClientTip(const wchar_t* text, std::int32_t lineX, std::int32_t lineY) noexcept;

#endif
