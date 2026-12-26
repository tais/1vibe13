#include "FullEngineCoopClientHandItemBox.h"

#include "Font Control.h"
#include "MercTextBox.h"
#include "Utilities.h"
#include "local.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "video.h"
#include "vsurface.h"

#include <algorithm>
#include <cstdio>
#include <cwchar>

namespace
{
enum class Load : std::uint8_t { NotTried, Ready, Failed };
Load PictureLoad = Load::NotTried;
UINT32 SmallButtons = 0, WordButtons = 0;
INT32 Box = -1;
UINT16 BoxWidth = 0, BoxHeight = 0;
std::wstring BoxText;
FullEngineCoopClientHandItemBoxDrawn Drawn;

// LoadButtonImage's frames: popupbuttons.sti's small pair, and
// PreferencesButtons.sti for the buttons with words.
bool PicturesReady() noexcept
{
	if (PictureLoad != Load::NotTried) return PictureLoad == Load::Ready;
	PictureLoad = Load::Failed;
	try
	{
		VOBJECT_DESC digits{};
		digits.fCreateFlags = VOBJECT_CREATE_FROMFILE;
		FilenameForBPP(const_cast<STR>("INTERFACE\\popupbuttons.sti"), digits.ImageFile);
		VOBJECT_DESC words{};
		words.fCreateFlags = VOBJECT_CREATE_FROMFILE;
		FilenameForBPP(const_cast<STR>("INTERFACE\\PreferencesButtons.sti"), words.ImageFile);
		if (AddVideoObject(&digits, &SmallButtons) != FALSE && AddVideoObject(&words, &WordButtons) != FALSE)
			PictureLoad = Load::Ready;
	}
	catch (...) {}
	if (PictureLoad != Load::Ready)
	{
		std::fputs("[co-op client] stock's button pictures could not be loaded; bombs and bodies ask nothing on this client\n",
			stderr);
		std::fflush(stderr);
	}
	return PictureLoad == Load::Ready;
}

bool FrameSize(UINT32 picture, UINT16 frame, std::int32_t& width, std::int32_t& height) noexcept
{
	HVOBJECT object = nullptr;
	if (!GetVideoObject(&object, picture) || object == nullptr || object->pETRLEObject == nullptr ||
		object->usNumberOfObjects <= frame) return false;
	width = object->pETRLEObject[frame].usWidth;
	height = object->pETRLEObject[frame].usHeight;
	return width > 0 && height > 0;
}

// DrawTextOnButton for a centred text button, one pixel down and right while
// it is held down.
void DrawButton(UINT32 picture, UINT16 frame, std::int32_t x, std::int32_t y, std::int32_t width, std::int32_t height,
	const wchar_t* text, bool pressed) noexcept
{
	BltVideoObjectFromIndex(FRAME_BUFFER, picture, static_cast<UINT16>(frame + (pressed ? 1 : 0)), x, y,
		VO_BLT_SRCTRANSPARENCY, nullptr);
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
	const std::int32_t down = pressed ? 1 : 0;
	mprintf(((width - 6) - StringPixLength(label, FONT12ARIAL)) / 2 + x + 3 + down,
		(height - GetFontHeight(FONT12ARIAL)) / 2 + y + 1 + down, label);
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
}

void Release() noexcept
{
	if (Box != -1) RemoveMercPopupBoxFromIndex(static_cast<UINT32>(Box));
	Box = -1;
	BoxText.clear();
	Drawn = {};
}
}

bool RenderFullEngineCoopClientHandItemBox(const FullEngineCoopClientHandItemBoxView* view) noexcept
{
	const std::size_t count = view != nullptr ? HandItemQuestionButtons(view->question) : 0;
	if (count == 0 || view->text == nullptr || !PicturesReady())
	{
		Release();
		return false;
	}
	try
	{
		if (Box == -1 || Drawn.question != view->question || BoxText != view->text)
		{
			Release();
			CHAR16 text[256];
			const std::size_t length = (std::min)(std::wcslen(view->text), std::size_t(255));
			std::copy(view->text, view->text + length, text);
			text[length] = L'\0';
			// DoMessageBox's default width and margins, and its extra height.
			const INT32 box = PrepareMercPopupBox(-1, DIALOG_MERC_POPUP_BACKGROUND, DIALOG_MERC_POPUP_BORDER, text, 300,
				40, 10, static_cast<UINT16>(30 + FullEngineCoopClientHandItemBoxExtraHeight(view->question)),
				&BoxWidth, &BoxHeight);
			if (box == -1) return false;
			Box = box;
			BoxText = view->text;
			Drawn.question = view->question;
		}
		const std::int32_t x = (SCREEN_WIDTH - BoxWidth) / 2, y = (SCREEN_HEIGHT - BoxHeight) / 2;
		if (!RenderMercPopUpBoxFromIndex(Box, static_cast<INT16>(x), static_cast<INT16>(y), FRAME_BUFFER))
		{
			// Another screen released the popup boxes: prepare it again next frame.
			Box = -1;
			return Drawn.shown;
		}
		const bool words = view->question == HandItemQuestion::CorpseUse;
		const UINT32 picture = words ? WordButtons : SmallButtons;
		const UINT16 frame = words ? 0 : 2;
		if (!FrameSize(picture, frame, Drawn.buttonWidth, Drawn.buttonHeight))
		{
			Release();
			return false;
		}
		for (std::size_t button = 0; button < count; ++button)
		{
			const FullEngineCoopClientHandItemBoxPlace place =
				FullEngineCoopClientHandItemBoxButtonPlace(view->question, button, BoxWidth, BoxHeight);
			Drawn.buttons[button] = {x + place.x, y + place.y};
			DrawButton(picture, frame, x + place.x, y + place.y, Drawn.buttonWidth, Drawn.buttonHeight,
				view->buttons[button], view->pressed == static_cast<std::int32_t>(button));
		}
		Drawn.shown = true;
		Drawn.x = x;
		Drawn.y = y;
		Drawn.width = BoxWidth;
		Drawn.height = BoxHeight;
		Drawn.buttonCount = count;
		Drawn.pressed = view->pressed;
		return true;
	}
	catch (...)
	{
		Release();
		return false;
	}
}

std::int32_t FullEngineCoopClientHandItemBoxButtonAt(std::int32_t x, std::int32_t y) noexcept
{
	if (!Drawn.shown) return -1;
	for (std::size_t button = 0; button < Drawn.buttonCount; ++button)
		if (x >= Drawn.buttons[button].x && x < Drawn.buttons[button].x + Drawn.buttonWidth &&
			y >= Drawn.buttons[button].y && y < Drawn.buttons[button].y + Drawn.buttonHeight)
			return static_cast<std::int32_t>(button);
	return -1;
}

const FullEngineCoopClientHandItemBoxDrawn& GetFullEngineCoopClientHandItemBoxDrawn() noexcept
{
	return Drawn;
}
