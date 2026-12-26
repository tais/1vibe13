#include "FullEngineCoopClientMapBoxes.h"

#include "Font Control.h"
#include "Interface.h"
#include "Map Screen Interface.h"
#include "MercTextBox.h"
#include "line.h"
#include "PopUpBox.h"
#include "Utilities.h"
#include "local.h"
#include "vobject.h"
#include "vobject_blitters.h"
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
// MSG_BOX_FLAG_GENERIC_FOUR_BUTTONS: a column of buttons 35 apart, the first 154
// above the box's bottom, as wide as DoMessageBox takes them to be.
constexpr std::int32_t ChoiceColumn = 115, ChoiceFirst = 154, ChoiceStep = 35;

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
void DrawTextButton(UINT32 picture, std::int32_t width, std::int32_t height, std::int32_t x, std::int32_t y,
	const wchar_t* text, bool pressed) noexcept
{
	BltVideoObjectFromIndex(FRAME_BUFFER, picture, pressed ? 1 : 0, x, y, VO_BLT_SRCTRANSPARENCY, nullptr);
	if (text == nullptr) return;
	CHAR16 label[64];
	const std::size_t length = (std::min)(std::wcslen(text), std::size_t(63));
	std::copy(text, text + length, label);
	label[length] = L'\0';
	SetFontDestBuffer(FRAME_BUFFER, x + 3, y + 2, x + width - 3, y + height - 2, FALSE);
	SetFont(FONT12ARIAL);
	SetFontBackground(FONT_MCOLOR_BLACK);
	SetFontForeground(FONT_MCOLOR_WHITE);
	SetFontShadow(DEFAULT_SHADOW);
	std::int32_t textX = ((width - 6) - StringPixLength(label, FONT12ARIAL)) / 2 + x + 3;
	std::int32_t textY = (height - GetFontHeight(FONT12ARIAL)) / 2 + y + 2 - 1;
	if (pressed)
	{
		++textX;
		++textY;
	}
	mprintf(textX, textY, label);
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
}

void DrawButton(std::int32_t x, std::int32_t y, const wchar_t* text, bool pressed) noexcept
{
	DrawTextButton(Buttons, ButtonWidth, ButtonHeight, x, y, text, pressed);
}

// The wide buttons of stock's box with four choices (MSG_BOX_BASIC_MEDIUM_BUTTONS),
// loaded apart so a missing picture leaves only that box off.
Load ChoicePictureLoad = Load::NotTried;
UINT32 ChoiceButtons = 0;
std::int32_t ChoiceWidth = 0, ChoiceHeight = 0;

bool ChoicePicturesReady() noexcept
{
	if (ChoicePictureLoad == Load::NotTried)
	{
		ChoicePictureLoad = Load::Failed;
		try
		{
			VOBJECT_DESC buttons{};
			buttons.fCreateFlags = VOBJECT_CREATE_FROMFILE;
			FilenameForBPP(const_cast<STR>("INTERFACE\\PreferencesButtons.sti"), buttons.ImageFile);
			HVOBJECT object = nullptr;
			// A button is as big as its first frame.
			if (AddVideoObject(&buttons, &ChoiceButtons) != FALSE && GetVideoObject(&object, ChoiceButtons) &&
				object != nullptr && object->pETRLEObject != nullptr && object->usNumberOfObjects >= 2)
			{
				ChoiceWidth = object->pETRLEObject[0].usWidth;
				ChoiceHeight = object->pETRLEObject[0].usHeight;
				if (ChoiceWidth > 6 && ChoiceHeight > 4) ChoicePictureLoad = Load::Ready;
			}
		}
		catch (...) {}
		if (ChoicePictureLoad != Load::Ready)
		{
			std::fputs("[co-op client] stock's wide buttons could not be loaded; nobody can choose what to do with a mine on this client\n",
				stderr);
			std::fflush(stderr);
		}
	}
	return ChoicePictureLoad == Load::Ready;
}

// Stock's exit menu's radio buttons and check box (11.26), loaded apart from
// the map boxes' pictures so a missing one leaves only that menu off.
Load ExitPictureLoad = Load::NotTried;
UINT32 Radio = 0, Check = 0;

bool ExitPicturesReady() noexcept
{
	if (ExitPictureLoad == Load::NotTried)
	{
		ExitPictureLoad = Load::Failed;
		try
		{
			VOBJECT_DESC radio{};
			radio.fCreateFlags = VOBJECT_CREATE_FROMFILE;
			FilenameForBPP(const_cast<STR>("INTERFACE\\popupradiobuttons.sti"), radio.ImageFile);
			VOBJECT_DESC check{};
			check.fCreateFlags = VOBJECT_CREATE_FROMFILE;
			FilenameForBPP(const_cast<STR>("INTERFACE\\popupcheck.sti"), check.ImageFile);
			if (AddVideoObject(&radio, &Radio) != FALSE && AddVideoObject(&check, &Check) != FALSE)
				ExitPictureLoad = Load::Ready;
		}
		catch (...) {}
		if (ExitPictureLoad != Load::Ready)
		{
			std::fputs("[co-op client] stock's exit menu pictures could not be loaded; the exit menu opens nothing on this client\n",
				stderr);
			std::fflush(stderr);
		}
	}
	return ExitPictureLoad == Load::Ready;
}

// CreateCheckBoxButton's picture (LoadButtonImage(file, -1, 0, 1, 2, 3)): the
// largest of its four frames, offsets included (MaxWidth, MaxHeight).
bool CheckBoxSize(UINT32 picture, std::int32_t& width, std::int32_t& height) noexcept
{
	HVOBJECT object = nullptr;
	if (!GetVideoObject(&object, picture) || object == nullptr || object->pETRLEObject == nullptr ||
		object->usNumberOfObjects < 4) return false;
	width = height = 0;
	for (UINT16 frame = 0; frame < 4; ++frame)
	{
		const ETRLEObject& image = object->pETRLEObject[frame];
		width = (std::max)(width, static_cast<std::int32_t>(image.usWidth + image.sOffsetX));
		height = (std::max)(height, static_cast<std::int32_t>(image.usHeight + image.sOffsetY));
	}
	return width > 0 && height > 0;
}

// DrawCheckBoxButton: an enabled button shows OnNormal (2) when on, else
// OffNormal (0); a disabled one (no Grayed frame) its hilite frame, OnHilite
// (3) or OffHilite (1), under DrawHatchOnButton's hatch over its region less
// the region's last column and row.
void DrawCheckBox(UINT32 picture, std::int32_t x, std::int32_t y, bool on, bool enabled) noexcept
{
	const UINT16 frame = enabled ? (on ? 2 : 0) : (on ? 3 : 1);
	BltVideoObjectFromIndex(FRAME_BUFFER, picture, frame, x, y, VO_BLT_SRCTRANSPARENCY, nullptr);
	std::int32_t width = 0, height = 0;
	if (enabled || !CheckBoxSize(picture, width, height)) return;
	UINT32 pitch = 0;
	UINT8* const buffer = LockVideoSurface(FRAME_BUFFER, &pitch);
	if (buffer == nullptr) return;
	SetClippingRegionAndImageWidth(pitch, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
	SGPRect clip;
	clip.iLeft = x;
	clip.iTop = y;
	clip.iRight = x + width - 1;
	clip.iBottom = y + height - 1;
	Blt16BPPBufferHatchRect(reinterpret_cast<PIXEL*>(buffer), pitch, &clip);
	UnLockVideoSurface(FRAME_BUFFER);
}

// InternalInitSectorExitMenu's places, from the box's corner: the options'
// regions (MSYS regions include their last column and row: the selected
// merc's, the squad's and the load's), their words, their buttons, and OK and
// Cancel.
struct ExitRegion { std::int32_t left, top, right, bottom; };
constexpr ExitRegion ExitOptionRegions[FullEngineCoopClientSectorExitOptions] = {
	{20, 37, 45 + 120, 37 + 12}, {20, 57, 45 + 120, 57 + 12}, {155, 45, 180 + 85, 45 + 15}};
constexpr std::int32_t ExitWordsX[FullEngineCoopClientSectorExitOptions] = {45, 45, 180};
constexpr std::int32_t ExitWordsY[FullEngineCoopClientSectorExitOptions] = {37, 57, 45};
constexpr std::int32_t ExitBoxX[FullEngineCoopClientSectorExitOptions] = {20, 20, 155};
constexpr std::int32_t ExitBoxY[FullEngineCoopClientSectorExitOptions] = {35, 55, 43};
constexpr std::int32_t ExitButtonX[2] = {65, 135};
constexpr std::int32_t ExitButtonY = 78;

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
	if (view.whiteLine >= 0 && static_cast<std::size_t>(view.whiteLine) < view.lineCount)
		SetBoxLineForeground(box, view.whiteLine, FONT_WHITE);
	ResizeBoxToText(box);
	ShowBox(box);
	centred_ = view.centred;
	titleLine_ = view.titleLine;
	whiteLine_ = view.whiteLine;
	x_ = view.x;
	y_ = view.y;
	return true;
}

bool FullEngineCoopClientMapPopup::same(const FullEngineCoopClientMapPopupView& view) const noexcept
{
	if (view.lineCount != texts_.size() || view.centred != centred_ || view.titleLine != titleLine_ ||
		view.whiteLine != whiteLine_ || view.x != x_ || view.y != y_) return false;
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

void FullEngineCoopClientMapChoice::release() noexcept
{
	if (box_ != -1) RemoveMercPopupBoxFromIndex(static_cast<UINT32>(box_));
	box_ = -1;
	text_.clear();
	drawn_ = {};
}

void FullEngineCoopClientMapChoice::render(const FullEngineCoopClientMapChoiceView* view) noexcept
{
	if (view == nullptr || view->text == nullptr || PictureLoad != Load::Ready || !ChoicePicturesReady())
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
			// DoMessageBox adds 120 to the bottom margin for the four buttons.
			UINT16 width = 0, height = 0;
			const INT32 box = PrepareMercPopupBox(-1, DIALOG_MERC_POPUP_BACKGROUND, DIALOG_MERC_POPUP_BORDER, message,
				MessageDefaultWidth, 40, 10, 30 + 120, &width, &height);
			if (box == -1) return;
			box_ = box;
			width_ = width;
			height_ = height;
			text_ = view->text;
		}
		const std::int32_t x = (static_cast<std::int32_t>(SCREEN_WIDTH) - width_) / 2;
		const std::int32_t y = (static_cast<std::int32_t>(SCREEN_HEIGHT) - height_) / 2;
		if (!RenderMercPopUpBoxFromIndex(box_, static_cast<INT16>(x), static_cast<INT16>(y), FRAME_BUFFER))
		{
			// The box is gone (another screen released the popup boxes): prepare it again next frame.
			box_ = -1;
			text_.clear();
			drawn_ = {};
			return;
		}
		drawn_.buttonX = x + (width_ - ChoiceColumn) / 2;
		drawn_.buttonWidth = ChoiceWidth;
		drawn_.buttonHeight = ChoiceHeight;
		for (std::size_t button = 0; button < drawn_.buttonY.size(); ++button)
		{
			drawn_.buttonY[button] = y + height_ - ChoiceFirst + static_cast<std::int32_t>(button) * ChoiceStep;
			DrawTextButton(ChoiceButtons, ChoiceWidth, ChoiceHeight, drawn_.buttonX, drawn_.buttonY[button],
				view->buttons[button], view->pressed == static_cast<std::int32_t>(button));
		}
		drawn_.shown = true;
	}
	catch (...)
	{
		release();
	}
}

std::int32_t FullEngineCoopClientMapChoice::buttonAt(std::int32_t x, std::int32_t y) const noexcept
{
	if (!drawn_.shown || x < drawn_.buttonX || x >= drawn_.buttonX + drawn_.buttonWidth) return -1;
	for (std::size_t button = 0; button < drawn_.buttonY.size(); ++button)
		if (y >= drawn_.buttonY[button] && y < drawn_.buttonY[button] + drawn_.buttonHeight)
			return static_cast<std::int32_t>(button);
	return -1;
}

void FullEngineCoopClientSectorExitMenu::release() noexcept
{
	if (box_ != -1) RemoveMercPopupBoxFromIndex(static_cast<UINT32>(box_));
	box_ = -1;
	title_.clear();
	drawn_ = {};
}

void FullEngineCoopClientSectorExitMenu::render(const FullEngineCoopClientSectorExitMenuView* view) noexcept
{
	if (view == nullptr || view->title == nullptr || PictureLoad != Load::Ready || !ExitPicturesReady())
	{
		release();
		return;
	}
	try
	{
		if (box_ == -1 || title_ != view->title)
		{
			release();
			CHAR16 title[128];
			const std::size_t length = (std::min)(std::wcslen(view->title), std::size_t(127));
			std::copy(view->title, view->title + length, title);
			title[length] = L'\0';
			UINT16 width = 0, height = 0;
			const INT32 box = PrepareMercPopupBox(-1, DIALOG_MERC_POPUP_BACKGROUND, DIALOG_MERC_POPUP_BORDER, title,
				100, 85, 2, 75, &width, &height);
			if (box == -1) return;
			box_ = box;
			width_ = width;
			height_ = height;
			title_ = view->title;
		}
		// Centred in the tactical view above the panel's line (0, 0 to
		// SCREEN_WIDTH, INV_INTERFACE_START_Y).
		const std::int32_t bottom = INV_INTERFACE_START_Y > 0 ? INV_INTERFACE_START_Y : SCREEN_HEIGHT;
		const std::int32_t x = (static_cast<std::int32_t>(SCREEN_WIDTH) - width_) / 2;
		const std::int32_t y = (bottom - height_) / 2;
		if (!RenderMercPopUpBoxFromIndex(box_, static_cast<INT16>(x), static_cast<INT16>(y), FRAME_BUFFER))
		{
			// The box is gone (another screen released the popup boxes): prepare it again next frame.
			box_ = -1;
			title_.clear();
			drawn_ = {};
			return;
		}
		// RenderSectorExitMenu's words, then the buttons over them as the
		// button system draws them later in stock's frame.
		SetFont(FONT12ARIAL);
		SetFontBackground(FONT_MCOLOR_BLACK);
		SetFontShadow(DEFAULT_SHADOW);
		for (std::size_t option = 0; option < FullEngineCoopClientSectorExitOptions; ++option)
		{
			if (view->options[option] == nullptr) continue;
			SetFontForeground(!view->enabled[option] ? FONT_MCOLOR_DKGRAY :
				view->highlight == static_cast<std::int32_t>(option) ? FONT_MCOLOR_LTYELLOW : FONT_MCOLOR_WHITE);
			CHAR16 words[64];
			const std::size_t length = (std::min)(std::wcslen(view->options[option]), std::size_t(63));
			std::copy(view->options[option], view->options[option] + length, words);
			words[length] = L'\0';
			mprintf(x + ExitWordsX[option], y + ExitWordsY[option], L"%ls", words);
		}
		// Created in this order: the load's check box, then the radio buttons.
		DrawCheckBox(Check, x + ExitBoxX[2], y + ExitBoxY[2], view->on[2], view->enabled[2]);
		DrawCheckBox(Radio, x + ExitBoxX[0], y + ExitBoxY[0], view->on[0], view->enabled[0]);
		DrawCheckBox(Radio, x + ExitBoxX[1], y + ExitBoxY[1], view->on[1], view->enabled[1]);
		for (std::size_t button = 0; button < drawn_.buttonX.size(); ++button)
		{
			drawn_.buttonX[button] = x + ExitButtonX[button];
			drawn_.buttonY[button] = y + ExitButtonY;
			DrawButton(drawn_.buttonX[button], drawn_.buttonY[button], view->buttons[button],
				view->pressed == static_cast<std::int32_t>(button));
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

std::int32_t FullEngineCoopClientSectorExitMenu::buttonAt(std::int32_t x, std::int32_t y) const noexcept
{
	if (!drawn_.shown) return -1;
	for (std::size_t button = 0; button < drawn_.buttonX.size(); ++button)
		if (x >= drawn_.buttonX[button] && x < drawn_.buttonX[button] + ButtonWidth && y >= drawn_.buttonY[button] &&
			y < drawn_.buttonY[button] + ButtonHeight) return static_cast<std::int32_t>(button);
	return -1;
}

std::int32_t FullEngineCoopClientSectorExitMenu::optionAt(std::int32_t x, std::int32_t y) const noexcept
{
	if (!drawn_.shown) return -1;
	for (std::size_t option = 0; option < FullEngineCoopClientSectorExitOptions; ++option)
	{
		const ExitRegion& region = ExitOptionRegions[option];
		if (x >= drawn_.x + region.left && x <= drawn_.x + region.right && y >= drawn_.y + region.top &&
			y <= drawn_.y + region.bottom) return static_cast<std::int32_t>(option);
	}
	return -1;
}
