#ifndef COOP_CLIENT_STOCK_BOX_H
#define COOP_CLIENT_STOCK_BOX_H

#include "Font Control.h"
#include "Font.h"
#include "MercTextBox.h"
#include "local.h"
#include "types.h"
#include "video.h"
#include "vobject.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>

// What stock's message boxes with many small buttons are made of (DoMessageBox), for the
// co-op client's boxes that keep their own lines and answers: the frame with its text, and
// a button. Main thread only.
namespace CoopClientStockBox
{
struct Picture
{
	std::string file;
	UINT32 object = 0;
	bool loaded = false;

	bool load(const char* name)
	{
		VOBJECT_DESC description{};
		description.fCreateFlags = VOBJECT_CREATE_FROMFILE;
		std::snprintf(description.ImageFile, sizeof(description.ImageFile), "%s", name);
		loaded = AddVideoObject(&description, &object) != FALSE;
		file = name;
		return loaded;
	}
	void release() noexcept
	{
		if (loaded) (void)DeleteVideoObjectFromIndex(object);
		loaded = false;
		file.clear();
	}
	void draw(std::uint16_t frame, std::int32_t x, std::int32_t y) const noexcept
	{
		HVOBJECT picture = nullptr;
		if (loaded && GetVideoObject(&picture, object) && picture && frame < picture->usNumberOfObjects)
			(void)BltVideoObject(FRAME_BUFFER, picture, frame, x, y, VO_BLT_SRCTRANSPARENCY, nullptr);
	}
};
inline Picture buttonPicture;

// Stock keeps these for as long as a box is up; here they are read once.
inline void LoadOnce(Picture& picture, const char* file)
{
	if (picture.file.empty()) (void)picture.load(file);
}

constexpr std::int32_t ButtonWidth = 61, ButtonHeight = 20, ButtonGap = 15; // MessageBoxScreen.cpp

inline void DrawButton(std::int32_t x, std::int32_t y, const wchar_t* text, bool pressed, UINT8 colour = FONT_MCOLOR_WHITE)
{
	LoadOnce(buttonPicture, "INTERFACE\\popupbuttons.sti");
	buttonPicture.draw(pressed ? 1 : 0, x, y);
	CHAR16 label[64] = {};
	for (std::size_t i = 0; text && text[i] && i + 1 < 64; ++i) label[i] = text[i];
	SetFontDestBuffer(FRAME_BUFFER, x + 3, y + 2, x + ButtonWidth - 3, y + ButtonHeight - 2, FALSE);
	SetFont(FONT12ARIAL);
	SetFontBackground(FONT_MCOLOR_BLACK);
	SetFontForeground(colour);
	SetFontShadow(DEFAULT_SHADOW);
	mprintf(x + 3 + (ButtonWidth - 6 - StringPixLength(label, FONT12ARIAL)) / 2 + pressed,
		y + 1 + (ButtonHeight - GetFontHeight(FONT12ARIAL)) / 2 + pressed, L"%ls", label);
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
}

// The frame and the text of DoMessageBox, in the middle of the screen.
struct Frame
{
	std::int32_t box = -1, x = 0, y = 0;
	UINT16 width = 0, height = 0;
	std::wstring text;

	void release() noexcept
	{
		if (box != -1) (void)RemoveMercPopupBoxFromIndex(static_cast<UINT32>(box));
		box = -1;
	}
	bool draw(const std::wstring& words, UINT16 wide, UINT16 room, bool fixedWidth)
	{
		if (box != -1 && text != words) release();
		if (box == -1)
		{
			CHAR16 message[256] = {};
			std::copy_n(words.begin(), (std::min)(words.size(), std::size_t(255)), message);
			box = PrepareMercPopupBox(-1, DIALOG_MERC_POPUP_BACKGROUND, DIALOG_MERC_POPUP_BORDER, message, wide, 40, 10,
				static_cast<UINT16>(30 + room), &width, &height, fixedWidth ? TRUE : FALSE);
			if (box == -1) return false;
			text = words;
		}
		x = (static_cast<std::int32_t>(SCREEN_WIDTH) - width) / 2;
		y = (static_cast<std::int32_t>(SCREEN_HEIGHT) - height) / 2;
		// Another screen may have cleared the popup boxes: made again in the next frame.
		if (RenderMercPopUpBoxFromIndex(box, static_cast<INT16>(x), static_cast<INT16>(y), FRAME_BUFFER)) return true;
		box = -1;
		return false;
	}
};
}

#endif
