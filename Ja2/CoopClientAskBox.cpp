#include "CoopClientAskBox.h"

#include "Font Control.h"
#include "Interface.h"
#include "Map Screen Interface.h"
#include "MercTextBox.h"
#include "Utilities.h"
#include "WordWrap.h"
#include "line.h"
#include "local.h"
#include "renderworld.h"
#include "video.h"
#include "vobject.h"
#include "vsurface.h"

#include <algorithm>
#include <cstdio>
#include <cwchar>

// Laptop/DropDown.cpp and sgp/mousesystem.cpp keep these out of their headers.
extern void Display2Line2ShadowHorizontal(UINT16 usStartX, UINT16 usStartY, UINT16 EndX, PIXEL usColor1, PIXEL usColor2);
extern void Display2Line2ShadowVertical(UINT16 usStartX, UINT16 usStartY, UINT16 EndY, PIXEL usColor1, PIXEL usColor2);
extern INT16 GetWidthOfString(const STR16);
extern INT16 GetNumberOfLinesInHeight(const STR16);
extern void DisplayHelpTokenizedString(const STR16, INT16, INT16);
extern UINT16 GetScaledFontHeight();

namespace
{
// MessageBoxScreen.cpp's sizes.
constexpr UINT16 DefaultWidth = 300, BottomMargin = 30;
constexpr std::int32_t ButtonWidth = 61, ButtonHeight = 20, ButtonGap = 15;
constexpr UINT16 FourButtonsMargin = 120, DropDownMargin = 130;
// Of the box with eight buttons, whatever the question is.
constexpr UINT16 GridWidth = ButtonWidth * 4;
// DropDown.cpp's.
constexpr std::int32_t HeadHeight = 24, ArrowWidth = 22, NameOffset = 6;
constexpr UINT8 PlainEntry = 145;
constexpr std::size_t MostText = 400;

enum class Load : std::uint8_t { NotTried, Ready, Failed };
struct Picture
{
	const char* file;
	Load state = Load::NotTried;
	UINT32 object = 0;

	bool ready() noexcept
	{
		if (state != Load::NotTried) return state == Load::Ready;
		state = Load::Failed;
		try
		{
			VOBJECT_DESC wanted{};
			wanted.fCreateFlags = VOBJECT_CREATE_FROMFILE;
			FilenameForBPP(const_cast<STR>(file), wanted.ImageFile);
			if (AddVideoObject(&wanted, &object)) state = Load::Ready;
		}
		catch (...) {}
		if (state != Load::Ready)
		{
			std::fprintf(stderr, "[co-op client] stock's picture %s could not be loaded\n", file);
			std::fflush(stderr);
		}
		return state == Load::Ready;
	}
};
Picture SmallButtons{"INTERFACE\\popupbuttons.sti"};
// MSG_BOX_BASIC_MEDIUM_BUTTONS: the OK under a drop-down.
Picture MediumButtons{"INTERFACE\\PreferencesButtons.sti"};
Picture GoldArrows{"LAPTOP\\GoldArrows.sti"};

std::vector<CHAR16> Copy(const wchar_t* text, std::size_t most)
{
	const std::size_t length = text ? (std::min)(std::wcslen(text), most) : 0;
	std::vector<CHAR16> copy(text, text + length);
	copy.push_back(L'\0');
	return copy;
}

std::size_t ButtonsOf(CoopClientAskShape shape, std::size_t buttons) noexcept
{
	switch (shape)
	{
		case CoopClientAskShape::Row: return buttons == 1 || buttons == 2 || buttons == 4 ? buttons : 0;
		case CoopClientAskShape::SmallRow:
		case CoopClientAskShape::Column: return 4;
		case CoopClientAskShape::Eight: return 8;
	}
	return 0;
}
// DoMessageBox's place of a button inside the box.
void PlaceOf(CoopClientAskShape shape, std::int32_t button, std::int32_t buttons, std::int32_t wide, std::int32_t width,
	std::int32_t height, std::int32_t& x, std::int32_t& y) noexcept
{
	switch (shape)
	{
		case CoopClientAskShape::Column:
			x = (width - 115) / 2;
			y = height - 154 + 35 * button;
			return;
		case CoopClientAskShape::Eight:
			x = (width - GridWidth + 8) / 2 + button % 2 * 2 * ButtonWidth;
			y = height - 154 + 36 * (button / 2);
			return;
		default:
			// Four: stock starts them 8 from the edge and 60 apart, 129 above the bottom.
			x = buttons == 4 ? 8 + 60 * (button + 1) :
				(width - (buttons * wide + (buttons - 1) * ButtonGap)) / 2 + button * (wide + ButtonGap);
			y = height - (buttons == 4 ? 129 : ButtonHeight + 10);
	}
}

void DrawButton(Picture& picture, std::int32_t x, std::int32_t y, std::int32_t width, const std::wstring& words, bool pressed,
	UINT16 first = 0)
{
	(void)BltVideoObjectFromIndex(FRAME_BUFFER, picture.object, static_cast<UINT16>(first + (pressed ? 1 : 0)), x, y,
		VO_BLT_SRCTRANSPARENCY, nullptr);
	std::vector<CHAR16> label = Copy(words.c_str(), 63);
	SetFontDestBuffer(FRAME_BUFFER, x + 3, y + 2, x + width - 3, y + ButtonHeight - 2, FALSE);
	SetFont(FONT12ARIAL);
	SetFontBackground(FONT_MCOLOR_BLACK);
	SetFontForeground(FONT_MCOLOR_WHITE);
	SetFontShadow(DEFAULT_SHADOW);
	const std::int32_t down = pressed ? 1 : 0;
	mprintf((width - 6 - StringPixLength(label.data(), FONT12ARIAL)) / 2 + x + 3 + down,
		(ButtonHeight - GetFontHeight(FONT12ARIAL)) / 2 + y + 1 + down, L"%s", label.data());
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
}

void Fill(std::int32_t left, std::int32_t top, std::int32_t right, std::int32_t bottom, PIXEL colour)
{
	(void)ColorFillVideoSurfaceArea(FRAME_BUFFER, left, top, right, bottom, colour);
}

// DropDownBase::Display and Display_Drop, both a frame of two bright and two dark lines.
void Frame(std::int32_t x, std::int32_t top, std::int32_t bottom, std::int32_t width)
{
	const PIXEL line = Get16BPPColor(FROMRGB(231, 199, 90)), shadow = Get16BPPColor(FROMRGB(33, 24, 8));
	const std::int32_t right = x + width + ArrowWidth;
	Display2Line2ShadowHorizontal(x, top, right - 1, line, shadow);
	Display2Line2ShadowVertical(x, top + 2, bottom - 1, line, shadow);
	Display2Line2ShadowVertical(x + width - 4, top + 2, bottom - 1, line, shadow);
	Display2Line2ShadowHorizontal(x, bottom - 4, right - 1, line, shadow);
	Display2Line2ShadowVertical(right - 4, top, bottom - 3, line, shadow);
}

void Entry(const std::wstring& words, std::int32_t x, std::int32_t y, bool marked)
{
	std::vector<CHAR16> text = Copy(words.c_str(), MostText);
	SetFontShadow(marked ? NO_SHADOW : DEFAULT_SHADOW);
	(void)DrawTextToScreen(text.data(), static_cast<UINT16>(x), static_cast<UINT16>(y), 0, FONT12ARIAL,
		marked ? FONT_BLACK : PlainEntry, FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED);
	SetFontShadow(DEFAULT_SHADOW);
}
}

bool CoopClientAskBox::ready() noexcept { return SmallButtons.ready() && MediumButtons.ready(); }

void CoopClientAskBox::release() noexcept
{
	if (box_ != -1) RemoveMercPopupBoxFromIndex(static_cast<UINT32>(box_));
	box_ = -1;
	text_.clear();
	drawn_ = {};
}

void CoopClientAskBox::render(const CoopClientAskView* view) noexcept
{
	try
	{
		const std::size_t buttons = view ? view->buttons.size() : 0;
		const bool list = view && !view->choices.empty();
		const CoopClientAskShape form = view ? view->shape : CoopClientAskShape::Row;
		const bool medium = list || form == CoopClientAskShape::Column || form == CoopClientAskShape::Eight;
		const bool grid = form == CoopClientAskShape::Eight;
		Picture& picture = medium ? MediumButtons : SmallButtons;
		// A box to type in has no buttons, any other as many as its shape.
		const bool complete = view && (view->entry ? !buttons && !list : buttons && buttons == ButtonsOf(form, buttons));
		if (!view || !view->text || !complete || (list && buttons != 1) || !picture.ready())
		{
			release();
			return;
		}
		const std::size_t shape = (list ? 20 : buttons) + 32 * static_cast<std::size_t>(form);
		if (box_ == -1 || text_ != view->text || shape_ != shape)
		{
			release();
			std::vector<CHAR16> message = Copy(view->text, MostText);
			UINT16 width = 0, height = 0;
			const INT32 box = PrepareMercPopupBox(-1, DIALOG_MERC_POPUP_BACKGROUND, DIALOG_MERC_POPUP_BORDER, message.data(),
				grid ? GridWidth : DefaultWidth, 40, 10, static_cast<UINT16>(BottomMargin + (list ? DropDownMargin : buttons >= 4 ? FourButtonsMargin : 0)),
				&width, &height, grid ? TRUE : FALSE);
			if (box == -1) return;
			box_ = box;
			width_ = width;
			height_ = height;
			text_ = view->text;
			shape_ = shape;
		}
		const std::int32_t left = view->wholeScreen ? 0 : xResOffset;
		const std::int32_t right = view->wholeScreen ? SCREEN_WIDTH : SCREEN_WIDTH - xResOffset;
		const std::int32_t top = view->wholeScreen ? 0 : yResOffset;
		const std::int32_t bottom = view->wholeScreen ? SCREEN_HEIGHT : INV_INTERFACE_START_Y > top ? INV_INTERFACE_START_Y : SCREEN_HEIGHT;
		const std::int32_t x = (right - left - width_) / 2 + left, y = (bottom - top - height_) / 2 + top;
		if (!RenderMercPopUpBoxFromIndex(box_, static_cast<INT16>(x), static_cast<INT16>(y), FRAME_BUFFER))
		{
			// Another screen released the popup boxes: prepare it again next frame.
			box_ = -1;
			drawn_ = {};
			return;
		}
		CoopClientAskDrawn drawn;
		drawn.shown = true;
		drawn.x = x; drawn.y = y; drawn.width = width_; drawn.height = height_;
		drawn.buttons = buttons;
		drawn.buttonWidth = ButtonWidth;
		drawn.buttonHeight = ButtonHeight;
		const UINT16 first = form == CoopClientAskShape::SmallRow ? 2 : 0;
		UINT16 pictureWidth = 0, pictureHeight = 0;
		if ((medium || first) && GetVideoObjectETRLESubregionProperties(picture.object, first, &pictureWidth, &pictureHeight) && pictureWidth)
			drawn.buttonWidth = pictureWidth;
		const auto count = static_cast<std::int32_t>(buttons);
		for (std::int32_t button = 0; button < count; ++button)
		{
			const auto at = static_cast<std::size_t>(button);
			std::int32_t inX = 0, inY = 0;
			PlaceOf(form, button, count, drawn.buttonWidth, width_, height_, inX, inY);
			drawn.buttonX[at] = x + inX;
			drawn.buttonTop[at] = y + inY;
			DrawButton(picture, drawn.buttonX[at], drawn.buttonTop[at], drawn.buttonWidth, view->buttons[at], view->pressed == button,
				first);
		}
		drawn.buttonY = drawn.buttonTop[0];
		if (list)
		{
			const PIXEL black = Get16BPPColor(FROMRGB(0, 0, 0)), marked = Get16BPPColor(FROMRGB(200, 169, 87));
			const std::int32_t fontHeight = GetFontHeight(FONT12ARIAL);
			std::int32_t width = 0;
			for (const std::wstring& choice : view->choices)
			{
				std::vector<CHAR16> words = Copy(choice.c_str(), MostText);
				width = (std::max)(width, static_cast<std::int32_t>(StringPixLength(words.data(), FONT12ARIAL)));
			}
			width += 2 * NameOffset;
			const std::size_t chosen = (std::min)(view->choice, view->choices.size() - 1);
			drawn.list = true;
			drawn.listX = x + 15;
			drawn.listY = y + 35;
			drawn.listWidth = width;
			Fill(drawn.listX, drawn.listY, drawn.listX + width + ArrowWidth, drawn.listY + HeadHeight, black);
			Frame(drawn.listX, drawn.listY, drawn.listY + HeadHeight, width);
			Fill(drawn.listX + 4, drawn.listY + 4, drawn.listX + width - 4, drawn.listY + fontHeight + 8, marked);
			Entry(view->choices[chosen], drawn.listX + NameOffset, drawn.listY + 7, true);
			if (view->dropped)
			{
				drawn.rows = view->choices.size();
				drawn.rowHeight = fontHeight + 4;
				drawn.rowTop = drawn.listY + HeadHeight;
				const std::int32_t area = static_cast<std::int32_t>(drawn.rows) * drawn.rowHeight;
				Fill(drawn.listX, drawn.rowTop, drawn.listX + width + ArrowWidth, drawn.rowTop + area, black);
				Frame(drawn.listX, drawn.rowTop - 4, drawn.rowTop + area, width);
				for (std::size_t row = 0; row < drawn.rows; ++row)
				{
					const std::int32_t rowY = drawn.rowTop + static_cast<std::int32_t>(row) * drawn.rowHeight;
					if (row == chosen)
						Fill(drawn.listX + NameOffset - 2, (std::max)(rowY - 3, drawn.rowTop), drawn.listX + width - NameOffset + 2,
							(std::min)(rowY + fontHeight + 1, drawn.rowTop + area - 4), marked);
					Entry(view->choices[row], drawn.listX + NameOffset, rowY, row == chosen);
				}
			}
			if (GoldArrows.ready())
			{
				(void)BltVideoObjectFromIndex(FRAME_BUFFER, GoldArrows.object, view->dropped ? 1 : 0, drawn.listX + width, drawn.listY + 2,
					VO_BLT_SRCTRANSPARENCY, nullptr);
				if (view->dropped)
					(void)BltVideoObjectFromIndex(FRAME_BUFFER, GoldArrows.object, 0, drawn.listX + width,
						drawn.listY + static_cast<std::int32_t>(drawn.rows) * drawn.rowHeight + 2, VO_BLT_SRCTRANSPARENCY, nullptr);
			}
		}
		drawn_ = drawn;
	}
	catch (...)
	{
		release();
	}
}

std::int32_t CoopClientAskBox::buttonAt(std::int32_t x, std::int32_t y) const noexcept
{
	if (!drawn_.shown) return -1;
	for (std::size_t button = 0; button < drawn_.buttons && button < drawn_.buttonX.size(); ++button)
		if (x >= drawn_.buttonX[button] && x < drawn_.buttonX[button] + drawn_.buttonWidth && y >= drawn_.buttonTop[button] &&
			y < drawn_.buttonTop[button] + drawn_.buttonHeight) return static_cast<std::int32_t>(button);
	return -1;
}

bool CoopClientAskBox::headAt(std::int32_t x, std::int32_t y) const noexcept
{
	return drawn_.list && x >= drawn_.listX && x < drawn_.listX + drawn_.listWidth + ArrowWidth && y >= drawn_.listY &&
		y < drawn_.listY + HeadHeight;
}

std::int32_t CoopClientAskBox::rowAt(std::int32_t x, std::int32_t y) const noexcept
{
	if (!drawn_.list || !drawn_.rows || drawn_.rowHeight <= 0 || x < drawn_.listX || x >= drawn_.listX + drawn_.listWidth ||
		y < drawn_.rowTop) return -1;
	const std::int32_t row = (y - drawn_.rowTop) / drawn_.rowHeight;
	return row < static_cast<std::int32_t>(drawn_.rows) ? row : -1;
}

void DrawCoopClientTip(const wchar_t* text, std::int32_t lineX, std::int32_t lineY) noexcept
{
	if (!text || !*text) return;
	try
	{
		// Stock wraps the words at 250 pixels (CreateDestroyMouseRegionsForFacilityAssignmentMenu).
		constexpr INT16 MostWidth = 250;
		std::wstring wrapped, line;
		const auto fits = [](const std::wstring& words) {
			std::vector<CHAR16> copy = Copy(words.c_str(), 200);
			return words.size() <= 200 && StringPixLength(copy.data(), FONT10ARIAL) <= MostWidth;
		};
		for (const wchar_t* at = text; *at;)
		{
			const wchar_t* end = at;
			while (*end && *end != L' ' && *end != L'\n') ++end;
			const std::wstring word(at, end);
			const std::wstring longer = line.empty() ? word : line + L' ' + word;
			if (line.empty() || fits(longer)) line = longer;
			else
			{
				wrapped += line + L'\n';
				line = word;
			}
			at = *end ? end + 1 : end;
		}
		wrapped += line + L'\n';
		std::vector<CHAR16> words = Copy(wrapped.c_str(), 800);
		const std::int32_t width = static_cast<std::int32_t>(GetWidthOfString(words.data()) + 10 * fTooltipScaleFactor);
		const std::int32_t height = static_cast<std::int32_t>(
			GetNumberOfLinesInHeight(words.data()) * (GetScaledFontHeight() + 1) + 8 * fTooltipScaleFactor);
		std::int32_t x = (std::max)(static_cast<std::int32_t>(lineX + 10 * fTooltipScaleFactor), 0);
		if (x + width >= SCREEN_WIDTH) x = SCREEN_WIDTH - width - 4;
		std::int32_t y = (std::max)(lineY - height, 0);
		if (y + height >= SCREEN_HEIGHT) y = SCREEN_HEIGHT - height - 10;
		UINT32 pitch = 0;
		UINT8* const buffer = LockVideoSurface(FRAME_BUFFER, &pitch);
		if (!buffer) return;
		SetClippingRegionAndImageWidth(pitch, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
		RectangleDraw(TRUE, x + 1, y + 1, x + width - 1, y + height - 1, Get16BPPColor(FROMRGB(65, 57, 15)), buffer);
		RectangleDraw(TRUE, x, y, x + width - 2, y + height - 2, Get16BPPColor(FROMRGB(227, 198, 88)), buffer);
		UnLockVideoSurface(FRAME_BUFFER);
		(void)ShadowVideoSurfaceRect(FRAME_BUFFER, x + 2, y + 2, x + width - 3, y + height - 3);
		(void)ShadowVideoSurfaceRect(FRAME_BUFFER, x + 2, y + 2, x + width - 3, y + height - 3);
		SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
		DisplayHelpTokenizedString(words.data(), static_cast<INT16>(x + 5 * fTooltipScaleFactor), static_cast<INT16>(y + 5 * fTooltipScaleFactor));
	}
	catch (...) {}
}
