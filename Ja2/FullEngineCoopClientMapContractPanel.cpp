#include "FullEngineCoopClientMapContractPanel.h"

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
#include <string>

namespace
{
enum class Load : std::uint8_t { NotTried, Ready, Failed };
Load PictureLoad = Load::NotTried;
UINT32 Borders = 0, Buttons = 0, Texture = 0;
FullEngineCoopClientMapContractDrawn Drawn;

// The menu's box and the texts it was built with.
INT32 MenuBox = -1;
std::array<std::wstring, FullEngineCoopClientMapContractLines> MenuTexts;
std::int32_t MenuX = 0, MenuY = 0;

// The question's box and its place.
INT32 QuestionBox = -1;
std::wstring QuestionText;
UINT16 QuestionWidth = 0, QuestionHeight = 0;

// MessageBoxScreen.cpp: the default width, the buttons' size and gap.
constexpr UINT16 QuestionDefaultWidth = 300;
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

void RemoveMenu() noexcept
{
	if (MenuBox != -1) RemoveBox(MenuBox);
	MenuBox = -1;
	for (auto& text : MenuTexts) text.clear();
	Drawn.menu = false;
}

void RemoveQuestion() noexcept
{
	if (QuestionBox != -1) RemoveMercPopupBoxFromIndex(static_cast<UINT32>(QuestionBox));
	QuestionBox = -1;
	QuestionText.clear();
	Drawn.question = false;
}

// CreateContractBox: stock's box, margins, line space, font and colours, the
// title in yellow.
bool BuildMenu(const FullEngineCoopClientMapContractMenuView& view)
{
	RemoveMenu();
	SGPRect dimensions{0, 0, 140, 60};
	SGPPoint position{view.x, view.y};
	INT32 box = -1;
	if (!CreatePopUpBox(&box, dimensions, position, POPUP_BOX_FLAG_CLIP_TEXT | POPUP_BOX_FLAG_RESIZE) || box < 0)
		return false;
	MenuBox = box;
	SetBoxBuffer(box, FRAME_BUFFER);
	SetBorderType(box, static_cast<INT32>(Borders));
	SetBackGroundSurface(box, static_cast<INT32>(Texture));
	SetMargins(box, 6, 6, 4, 4);
	SetLineSpace(box, 2);
	SetCurrentBox(box);
	for (std::size_t line = 0; line < view.lines.size(); ++line)
	{
		MenuTexts[line] = view.lines[line] != nullptr ? view.lines[line] : L"";
		std::wstring copy = MenuTexts[line];
		UINT32 handle = 0;
		AddMonoString(&handle, copy.data());
		UnHighLightLine(static_cast<INT32>(handle));
	}
	SetBoxFont(box, MAP_SCREEN_FONT);
	SetBoxHighLight(box, FONT_WHITE);
	SetBoxForeground(box, FONT_LTGREEN);
	SetBoxBackground(box, FONT_BLACK);
	SetBoxShade(box, FONT_GRAY7);
	SetBoxLineForeground(box, 0, FONT_YELLOW);
	ResizeBoxToText(box);
	ShowBox(box);
	MenuX = view.x;
	MenuY = view.y;
	return true;
}

bool SameTexts(const FullEngineCoopClientMapContractMenuView& view) noexcept
{
	for (std::size_t line = 0; line < view.lines.size(); ++line)
		if (MenuTexts[line] != (view.lines[line] != nullptr ? view.lines[line] : L"")) return false;
	return true;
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
}

bool FullEngineCoopClientMapContractReady() noexcept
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
			std::fputs("[co-op client] stock's contract menu could not be loaded; the contract column opens nothing on this client\n", stderr);
			std::fflush(stderr);
		}
	}
	return PictureLoad == Load::Ready;
}

void RenderFullEngineCoopClientMapContractMenu(const FullEngineCoopClientMapContractMenuView* view) noexcept
{
	if (view == nullptr || PictureLoad != Load::Ready)
	{
		RemoveMenu();
		return;
	}
	try
	{
		// Built once for its merc; again if a price changes or another
		// screen released the popup boxes.
		if (MenuBox == -1 || !IsBoxShown(static_cast<UINT32>(MenuBox)) || view->x != MenuX || view->y != MenuY ||
			!SameTexts(*view))
		{
			if (!BuildMenu(*view)) { RemoveMenu(); return; }
		}
		for (std::size_t line = 0; line < view->lines.size(); ++line)
		{
			if (view->shaded & (1u << line)) ShadeStringInBox(MenuBox, static_cast<INT32>(line));
			else UnShadeStringInBox(MenuBox, static_cast<INT32>(line));
		}
		UnHighLightBox(MenuBox);
		if (view->highlight >= 0 && view->highlight < static_cast<std::int32_t>(view->lines.size()))
			HighLightBoxLine(MenuBox, view->highlight);
		// The box stays where it opened; the frame is drawn again each frame.
		SGPPoint position{view->x, view->y};
		SetBoxPosition(MenuBox, position);
		ForceUpDateOfBox(static_cast<UINT32>(MenuBox));
		DisplayOnePopupBox(static_cast<UINT32>(MenuBox), FRAME_BUFFER);
		SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
		// Where stock's DrawBox placed it (clamped onto the screen): its line regions.
		SGPPoint placed{};
		SGPRect size{};
		GetBoxPosition(MenuBox, &placed);
		GetBoxSize(MenuBox, &size);
		Drawn.menu = true;
		Drawn.menuX = placed.iX;
		Drawn.menuY = placed.iY;
		Drawn.menuWidth = size.iRight;
		Drawn.menuHeight = size.iBottom;
		Drawn.lineTop = placed.iY + static_cast<std::int32_t>(GetTopMarginSize(MenuBox));
		Drawn.lineHeight = static_cast<std::int32_t>(GetLineSpace(MenuBox)) + GetFontHeight(GetBoxFont(MenuBox));
		Drawn.shaded = view->shaded;
		Drawn.highlight = view->highlight;
		for (std::size_t line = 0; line < view->lines.size(); ++line)
		{
			Drawn.lines[line].fill(L'\0');
			const std::wstring& text = MenuTexts[line];
			std::copy(text.begin(), text.begin() + (std::min)(text.size(), Drawn.lines[line].size() - 1),
				Drawn.lines[line].begin());
		}
		++Drawn.frames;
	}
	catch (...)
	{
		RemoveMenu();
	}
}

std::int32_t FullEngineCoopClientMapContractMenuLineAt(std::int32_t x, std::int32_t y) noexcept
{
	// CreateDestroyMouseRegionsForContractMenu: a region per line, the box's width.
	if (!Drawn.menu || Drawn.lineHeight <= 0 || x < Drawn.menuX || x > Drawn.menuX + Drawn.menuWidth || y < Drawn.lineTop)
		return -1;
	const std::int32_t line = (y - Drawn.lineTop) / Drawn.lineHeight;
	return line < static_cast<std::int32_t>(FullEngineCoopClientMapContractLines) ? line : -1;
}

void RenderFullEngineCoopClientMapContractQuestion(const FullEngineCoopClientMapContractQuestionView* view) noexcept
{
	if (view == nullptr || view->text == nullptr || PictureLoad != Load::Ready)
	{
		RemoveQuestion();
		return;
	}
	try
	{
		if (QuestionBox == -1 || QuestionText != view->text)
		{
			RemoveQuestion();
			CHAR16 message[256];
			const std::size_t length = (std::min)(std::wcslen(view->text), std::size_t(255));
			std::copy(view->text, view->text + length, message);
			message[length] = L'\0';
			// DoMessageBox's basic style: no width increase, no fixed width.
			QuestionBox = PrepareMercPopupBox(-1, DIALOG_MERC_POPUP_BACKGROUND, DIALOG_MERC_POPUP_BORDER, message,
				QuestionDefaultWidth, 40, 10, 30, &QuestionWidth, &QuestionHeight);
			if (QuestionBox == -1) return;
			QuestionText = view->text;
		}
		// DoMapMessageBox centres the box over the map, above the tactical panel's line.
		const std::int32_t left = xResOffset, right = SCREEN_WIDTH - xResOffset, top = yResOffset;
		const std::int32_t bottom = INV_INTERFACE_START_Y > top ? INV_INTERFACE_START_Y : SCREEN_HEIGHT;
		const std::int32_t x = ((right - left) - QuestionWidth) / 2 + left;
		const std::int32_t y = ((bottom - top) - QuestionHeight) / 2 + top;
		if (!RenderMercPopUpBoxFromIndex(QuestionBox, static_cast<INT16>(x), static_cast<INT16>(y), FRAME_BUFFER))
		{
			// The box is gone (another screen released the popup boxes): prepare it again next frame.
			QuestionBox = -1;
			QuestionText.clear();
			Drawn.question = false;
			return;
		}
		const std::int32_t buttonX = (QuestionWidth - (ButtonWidth + ButtonWidth + ButtonGap)) / 2;
		const std::int32_t buttonY = QuestionHeight - ButtonHeight - 10;
		Drawn.buttonX = {x + buttonX, x + buttonX + ButtonWidth + ButtonGap};
		Drawn.buttonY = {y + buttonY, y + buttonY};
		DrawButton(Drawn.buttonX[0], Drawn.buttonY[0], view->yes, view->pressed == 0);
		DrawButton(Drawn.buttonX[1], Drawn.buttonY[1], view->no, view->pressed == 1);
		Drawn.question = true;
		Drawn.questionX = x;
		Drawn.questionY = y;
		Drawn.questionWidth = QuestionWidth;
		Drawn.questionHeight = QuestionHeight;
		Drawn.buttonWidth = ButtonWidth;
		Drawn.buttonHeight = ButtonHeight;
		Drawn.pressed = view->pressed;
		++Drawn.frames;
	}
	catch (...)
	{
		RemoveQuestion();
	}
}

std::int32_t FullEngineCoopClientMapContractQuestionButtonAt(std::int32_t x, std::int32_t y) noexcept
{
	if (!Drawn.question) return -1;
	for (std::int32_t button = 0; button < 2; ++button)
		if (x >= Drawn.buttonX[button] && x < Drawn.buttonX[button] + ButtonWidth && y >= Drawn.buttonY[button] &&
			y < Drawn.buttonY[button] + ButtonHeight) return button;
	return -1;
}

const FullEngineCoopClientMapContractDrawn& GetFullEngineCoopClientMapContractDrawn() noexcept
{
	return Drawn;
}
