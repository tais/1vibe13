#include "FullEngineCoopClientMapBoxes.h"

#include "Font Control.h"
#include "Interface.h"
#include "Map Screen Interface.h"
#include "MercTextBox.h"
#include "PopUpBox.h"
#include "Utilities.h"
#include "local.h"
#include "vobject.h"
#include "vsurface.h"
#include "video.h"

#include <algorithm>
#include <cstdio>
#include <cwchar>

namespace
{
enum class Load : std::uint8_t { NotTried, Ready, Failed };
Load PictureLoad = Load::NotTried;
UINT32 Borders = 0, Buttons = 0, Texture = 0;

// MessageBoxScreen.cpp: the default width, the buttons' size and gap.
constexpr UINT16 MessageDefaultWidth = 300;
constexpr std::int32_t ButtonWidth = 61, ButtonHeight = 20, ButtonGap = 15;

bool LoadPictures()
{
	VOBJECT_DESC borders{};
	borders.fCreateFlags = VOBJECT_CREATE_FROMFILE;
	FilenameForBPP(const_cast<STR>("INTERFACE\\popup.sti"), borders.ImageFile);
	VOBJECT_DESC buttons{};
	buttons.fCreateFlags = VOBJECT_CREATE_FROMFILE;
	FilenameForBPP(const_cast<STR>("INTERFACE\\popupbuttons.sti"), buttons.ImageFile);
	VSURFACE_DESC texture{};
	texture.fCreateFlags = VSURFACE_CREATE_FROMFILE | VSURFACE_SYSTEM_MEM_USAGE;
	std::snprintf(texture.ImageFile, sizeof(texture.ImageFile), "%s", "INTERFACE\\popupbackground.pcx");
	return AddVideoObject(&borders, &Borders) != FALSE && AddVideoObject(&buttons, &Buttons) != FALSE &&
		AddVideoSurface(&texture, &Texture) != FALSE;
}

// DrawTextOnButton for a centred text button: the text inside a 3-pixel
// side and 2-pixel top margin, one pixel down and right while pressed.
void DrawButton(std::int32_t x, std::int32_t y, const wchar_t* text, bool pressed) noexcept
{
	BltVideoObjectFromIndex(FRAME_BUFFER, Buttons, pressed ? 1 : 0, x, y, VO_BLT_SRCTRANSPARENCY, nullptr);
	if (text == nullptr) return;
	CHAR16 label[64];
	const std::size_t length = (std::min)(std::wcslen(text), std::size_t(63));
	std::copy(text, text + length, label);
	label[length] = L'\0';
	SetFontDestBuffer(FRAME_BUFFER, x + 3, y + 2, x + ButtonWidth - 3, y + ButtonHeight - 2, FALSE);
	SetFont(FONT12ARIAL);
	SetFontBackground(FONT_MCOLOR_BLACK);
	SetFontForeground(FONT_MCOLOR_WHITE);
	SetFontShadow(DEFAULT_SHADOW);
	std::int32_t textX = ((ButtonWidth - 6) - StringPixLength(label, FONT12ARIAL)) / 2 + x + 3;
	std::int32_t textY = (ButtonHeight - GetFontHeight(FONT12ARIAL)) / 2 + y + 2 - 1;
	if (pressed)
	{
		++textX;
		++textY;
	}
	mprintf(textX, textY, label);
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
}

const wchar_t* LineText(const FullEngineCoopClientMapPopupView& view, std::size_t line) noexcept
{
	return view.lines != nullptr && view.lines[line] != nullptr ? view.lines[line] : L"";
}
}

bool FullEngineCoopClientMapBoxesReady() noexcept
{
	if (PictureLoad == Load::NotTried)
	{
		PictureLoad = Load::Failed;
		try
		{
			if (LoadPictures()) PictureLoad = Load::Ready;
		}
		catch (...) {}
		if (PictureLoad != Load::Ready)
		{
			std::fputs("[co-op client] stock's popup boxes could not be loaded; the team list's menus open nothing on this client\n",
				stderr);
			std::fflush(stderr);
		}
	}
	return PictureLoad == Load::Ready;
}

void FullEngineCoopClientMapPopup::release() noexcept
{
	if (box_ != -1) RemoveBox(box_);
	box_ = -1;
	texts_.clear();
	drawn_ = {};
}

// The settings stock's map menus share (CreateContractBox, CreateAssignmentsBox):
// the box, its margins and line space, its font and colours.
bool FullEngineCoopClientMapPopup::build(const FullEngineCoopClientMapPopupView& view)
{
	release();
	SGPRect dimensions{0, 0, 140, 60};
	SGPPoint position{view.x, view.y};
	INT32 box = -1;
	const UINT32 flags = POPUP_BOX_FLAG_CLIP_TEXT | POPUP_BOX_FLAG_RESIZE | (view.centred ? POPUP_BOX_FLAG_CENTER_TEXT : 0u);
	if (!CreatePopUpBox(&box, dimensions, position, flags) || box < 0) return false;
	box_ = box;
	SetBoxBuffer(box, FRAME_BUFFER);
	SetBorderType(box, static_cast<INT32>(Borders));
	SetBackGroundSurface(box, static_cast<INT32>(Texture));
	SetMargins(box, 6, 6, 4, 4);
	SetLineSpace(box, 2);
	SetCurrentBox(box);
	texts_.reserve(view.lineCount);
	for (std::size_t line = 0; line < view.lineCount; ++line)
	{
		texts_.emplace_back(LineText(view, line));
		std::wstring copy = texts_.back();
		UINT32 handle = 0;
		AddMonoString(&handle, copy.data());
		UnHighLightLine(static_cast<INT32>(handle));
	}
	SetBoxFont(box, MAP_SCREEN_FONT);
	SetBoxHighLight(box, FONT_WHITE);
	SetBoxForeground(box, FONT_LTGREEN);
	SetBoxBackground(box, FONT_BLACK);
	SetBoxShade(box, FONT_GRAY7);
	SetBoxSecondaryShade(box, FONT_YELLOW);
	if (view.titleLine >= 0 && static_cast<std::size_t>(view.titleLine) < view.lineCount)
		SetBoxLineForeground(box, view.titleLine, FONT_YELLOW);
	ResizeBoxToText(box);
	ShowBox(box);
	centred_ = view.centred;
	titleLine_ = view.titleLine;
	x_ = view.x;
	y_ = view.y;
	return true;
}

bool FullEngineCoopClientMapPopup::same(const FullEngineCoopClientMapPopupView& view) const noexcept
{
	if (view.lineCount != texts_.size() || view.centred != centred_ || view.titleLine != titleLine_ || view.x != x_ ||
		view.y != y_) return false;
	for (std::size_t line = 0; line < view.lineCount; ++line)
		if (texts_[line] != LineText(view, line)) return false;
	return true;
}

void FullEngineCoopClientMapPopup::render(const FullEngineCoopClientMapPopupView* view) noexcept
{
	if (view == nullptr || view->lineCount == 0 || view->lineCount > MostLines || PictureLoad != Load::Ready)
	{
		release();
		return;
	}
	try
	{
		// Built once; again when its texts or place change, or another screen
		// released the popup boxes.
		if (box_ == -1 || !IsBoxShown(static_cast<UINT32>(box_)) || !same(*view))
		{
			if (!build(*view)) { release(); return; }
		}
		for (std::size_t line = 0; line < view->lineCount; ++line)
		{
			const auto at = static_cast<INT32>(line);
			if (view->shaded & (std::uint64_t{1} << line)) ShadeStringInBox(box_, at);
			else UnShadeStringInBox(box_, at);
			if (view->secondary & (std::uint64_t{1} << line)) SecondaryShadeStringInBox(box_, at);
			else UnSecondaryShadeStringInBox(box_, at);
		}
		UnHighLightBox(box_);
		if (view->highlight >= 0 && static_cast<std::size_t>(view->highlight) < view->lineCount)
			HighLightBoxLine(box_, view->highlight);
		// The box stays where it opened; the frame is drawn again each frame.
		SGPPoint position{view->x, view->y};
		SetBoxPosition(box_, position);
		ForceUpDateOfBox(static_cast<UINT32>(box_));
		DisplayOnePopupBox(static_cast<UINT32>(box_), FRAME_BUFFER);
		SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
		// Where stock's DrawBox placed it (clamped onto the screen): its line regions.
		SGPPoint placed{};
		SGPRect size{};
		GetBoxPosition(box_, &placed);
		GetBoxSize(box_, &size);
		drawn_.shown = true;
		drawn_.x = placed.iX;
		drawn_.y = placed.iY;
		drawn_.width = size.iRight;
		drawn_.height = size.iBottom;
		drawn_.lineTop = placed.iY + static_cast<std::int32_t>(GetTopMarginSize(box_));
		drawn_.lineHeight = static_cast<std::int32_t>(GetLineSpace(box_)) + GetFontHeight(GetBoxFont(box_));
		drawn_.lineCount = view->lineCount;
	}
	catch (...)
	{
		release();
	}
}

std::int32_t FullEngineCoopClientMapPopup::lineAt(std::int32_t x, std::int32_t y) const noexcept
{
	// The menus' line regions: a region per line, the box's width, from the top margin.
	if (!drawn_.shown || drawn_.lineHeight <= 0 || x < drawn_.x || x > drawn_.x + drawn_.width || y < drawn_.lineTop)
		return -1;
	const std::int32_t line = (y - drawn_.lineTop) / drawn_.lineHeight;
	return line < static_cast<std::int32_t>(drawn_.lineCount) ? line : -1;
}

void FullEngineCoopClientMapMessage::release() noexcept
{
	if (box_ != -1) RemoveMercPopupBoxFromIndex(static_cast<UINT32>(box_));
	box_ = -1;
	text_.clear();
	drawn_ = {};
}

void FullEngineCoopClientMapMessage::render(const FullEngineCoopClientMapMessageView* view) noexcept
{
	if (view == nullptr || view->text == nullptr || view->buttonCount < 1 || view->buttonCount > view->buttons.size() ||
		PictureLoad != Load::Ready)
	{
		release();
		return;
	}
	try
	{
		if (box_ == -1 || text_ != view->text)
		{
			release();
			CHAR16 message[256];
			const std::size_t length = (std::min)(std::wcslen(view->text), std::size_t(255));
			std::copy(view->text, view->text + length, message);
			message[length] = L'\0';
			// DoMessageBox's basic style: no width increase, no fixed width.
			UINT16 width = 0, height = 0;
			const INT32 box = PrepareMercPopupBox(-1, DIALOG_MERC_POPUP_BACKGROUND, DIALOG_MERC_POPUP_BORDER, message,
				MessageDefaultWidth, 40, 10, 30, &width, &height);
			if (box == -1) return;
			box_ = box;
			width_ = width;
			height_ = height;
			text_ = view->text;
		}
		// DoMapMessageBox centres the box over the map, above the tactical
		// panel's line; DoMessageBox without a centring rect on the whole screen.
		const std::int32_t left = view->wholeScreen ? 0 : xResOffset;
		const std::int32_t right = view->wholeScreen ? SCREEN_WIDTH : SCREEN_WIDTH - xResOffset;
		const std::int32_t top = view->wholeScreen ? 0 : yResOffset;
		const std::int32_t bottom = view->wholeScreen ? SCREEN_HEIGHT :
			INV_INTERFACE_START_Y > top ? INV_INTERFACE_START_Y : SCREEN_HEIGHT;
		const std::int32_t x = ((right - left) - width_) / 2 + left;
		const std::int32_t y = ((bottom - top) - height_) / 2 + top;
		if (!RenderMercPopUpBoxFromIndex(box_, static_cast<INT16>(x), static_cast<INT16>(y), FRAME_BUFFER))
		{
			// The box is gone (another screen released the popup boxes): prepare it again next frame.
			box_ = -1;
			text_.clear();
			drawn_ = {};
			return;
		}
		// DoMessageBox: OK centred, or YES and NO side by side, above the box's bottom.
		const auto count = static_cast<std::int32_t>(view->buttonCount);
		const std::int32_t row = count * ButtonWidth + (count - 1) * ButtonGap;
		const std::int32_t buttonX = (width_ - row) / 2;
		const std::int32_t buttonY = height_ - ButtonHeight - 10;
		drawn_.buttonCount = view->buttonCount;
		for (std::int32_t button = 0; button < count; ++button)
		{
			drawn_.buttonX[button] = x + buttonX + button * (ButtonWidth + ButtonGap);
			drawn_.buttonY[button] = y + buttonY;
			DrawButton(drawn_.buttonX[button], drawn_.buttonY[button], view->buttons[button], view->pressed == button);
		}
		drawn_.shown = true;
		drawn_.x = x;
		drawn_.y = y;
		drawn_.width = width_;
		drawn_.height = height_;
		drawn_.buttonWidth = ButtonWidth;
		drawn_.buttonHeight = ButtonHeight;
		drawn_.pressed = view->pressed;
	}
	catch (...)
	{
		release();
	}
}

std::int32_t FullEngineCoopClientMapMessage::buttonAt(std::int32_t x, std::int32_t y) const noexcept
{
	if (!drawn_.shown) return -1;
	for (std::size_t button = 0; button < drawn_.buttonCount; ++button)
		if (x >= drawn_.buttonX[button] && x < drawn_.buttonX[button] + ButtonWidth && y >= drawn_.buttonY[button] &&
			y < drawn_.buttonY[button] + ButtonHeight) return static_cast<std::int32_t>(button);
	return -1;
}
