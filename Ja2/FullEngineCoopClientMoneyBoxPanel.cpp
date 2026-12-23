#include "FullEngineCoopClientMoneyBoxPanel.h"

#include "Font Control.h"
#include "Interface Items.h"
#include "Interface.h"
#include "Items.h"
#include "Utilities.h"
#include "WordWrap.h"
#include "local.h"
#include "renderworld.h"
#include "video.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "vsurface.h"

#include <algorithm>
#include <cstdio>
#include <cwchar>

namespace
{
enum class Load : std::uint8_t { NotTried, Ready, Failed };
Load Pictures = Load::NotTried;
UINT32 Box = 0, Buttons = 0;
FullEngineCoopClientMoneyBoxDrawn Drawn;

bool LoadPicture(const char* path, UINT16 frames, UINT32& picture)
{
	VOBJECT_DESC description{};
	description.fCreateFlags = VOBJECT_CREATE_FROMFILE;
	FilenameForBPP(const_cast<STR>(path), description.ImageFile);
	HVOBJECT object = nullptr;
	return AddVideoObject(&description, &picture) != FALSE && GetVideoObject(&object, picture) && object != nullptr &&
		object->pETRLEObject != nullptr && object->usNumberOfObjects >= frames;
}

template <std::size_t Units>
void Copy(const wchar_t* text, CHAR16 (&output)[Units]) noexcept
{
	const std::size_t length = text != nullptr ? (std::min)(std::wcslen(text), Units - 1) : 0;
	if (length) std::copy(text, text + length, output);
	output[length] = L'\0';
}

void Words(std::int32_t x, std::int32_t y, const wchar_t* text) noexcept
{
	CHAR16 words[64];
	Copy(text, words);
	mprintf(x, y, L"%ls", words);
}

// FindFontRightCoordinates over stock's ITEM_STATS_WIDTH column, moved 5 right.
void Amount(std::int32_t x, std::int32_t y, const wchar_t* text) noexcept
{
	CHAR16 words[64];
	Copy(text, words);
	mprintf(x + 5 + ITEM_STATS_WIDTH - StringPixLength(words, BLOCKFONT2), y, L"%ls", words);
}

// CreateIconAndTextButton over info_bil.sti: the amounts show frame 1 (2 while
// held), Done frame 3 (4), with the word centred, a pixel down and right while held.
void Button(const FullEngineCoopClientMoneyBoxLayout& layout, std::size_t index, const wchar_t* word, bool held) noexcept
{
	const auto at = layout.button(index);
	BltVideoObjectFromIndex(FRAME_BUFFER, Buttons, static_cast<UINT16>((index == 3 ? 3 : 1) + (held ? 1 : 0)), at.x, at.y,
		VO_BLT_SRCTRANSPARENCY, nullptr);
	CHAR16 words[64];
	Copy(word, words);
	SetFont(BLOCKFONT2);
	SetFontBackground(FONT_MCOLOR_BLACK);
	SetFontForeground(5);
	SetFontShadow(DEFAULT_SHADOW);
	mprintf(at.x + (layout.ButtonWidth - StringPixLength(words, BLOCKFONT2)) / 2 + (held ? 1 : 0),
		at.y + (layout.ButtonHeight - GetFontHeight(BLOCKFONT2)) / 2 + (held ? 1 : 0), L"%ls", words);
}

// The item's big picture in the middle of its field (RenderItemDescriptionBox).
void Picture(const FullEngineCoopClientMoneyBoxLayout& layout) noexcept
{
	UINT32 picture = 0;
	if (!LoadTileGraphicForItem(&Item[MONEY], &picture)) return;
	HVOBJECT object = nullptr;
	if (GetVideoObject(&object, picture) && object != nullptr && object->pETRLEObject != nullptr)
	{
		const ETRLEObject& image = object->pETRLEObject[0];
		BltVideoObjectFromIndex(FRAME_BUFFER, picture, 0, layout.left + 8 + (117 - image.usWidth) / 2 - image.sOffsetX,
			layout.top + 11 + (54 - image.usHeight) / 2 - image.sOffsetY, VO_BLT_SRCTRANSPARENCY, nullptr);
	}
	(void)DeleteVideoObjectFromIndex(picture);
}
}

bool FullEngineCoopClientMoneyBoxReady() noexcept
{
	if (Pictures == Load::NotTried)
	{
		Pictures = Load::Failed;
		try
		{
			if (LoadPicture("INTERFACE\\infobox_interface.sti", 1, Box) && LoadPicture("INTERFACE\\info_bil.sti", 5, Buttons))
				Pictures = Load::Ready;
		}
		catch (...) {}
		if (Pictures != Load::Ready)
		{
			std::fputs("[co-op client] stock's money box pictures could not be loaded; no money can be taken or split on "
				"this client\n", stderr);
			std::fflush(stderr);
		}
	}
	return Pictures == Load::Ready;
}

void RenderFullEngineCoopClientMoneyBox(const FullEngineCoopClientMoneyBoxView* view) noexcept
{
	const FullEngineCoopClientMoneyBoxDrawn before = Drawn;
	Drawn.shown = false;
	Drawn.pressed = -1;
	try
	{
		if (view != nullptr && FullEngineCoopClientMoneyBoxReady())
		{
			const auto& layout = view->layout;
			BltVideoObjectFromIndex(FRAME_BUFFER, Box, 0, layout.left, layout.top, VO_BLT_SRCTRANSPARENCY, nullptr);
			BltVideoObjectFromIndex(FRAME_BUFFER, Buttons, 0, layout.frame().x, layout.frame().y, VO_BLT_SRCTRANSPARENCY, nullptr);
			Picture(layout);
			// Stock's name and description of the money, or of the account.
			SetFont(ITEMDESC_FONT);
			SetFontBackground(FONT_MCOLOR_BLACK);
			SetFontForeground(FONT_FCOLOR_WHITE);
			SetFontShadow(34);
			Words(layout.left + 16, layout.top + 67, view->name);
			if (view->description != nullptr && view->description[0] != L'\0')
			{
				CHAR16 text[400];
				Copy(view->description, text);
				SetFontShadow(32);
				DisplayWrappedString(static_cast<UINT16>(layout.left + 11), static_cast<UINT16>(layout.top + 80), 289, 2,
					ITEMDESC_FONT, FONT_MCOLOR_BLACK, text, FONT_MCOLOR_BLACK, FALSE, LEFT_JUSTIFIED);
			}
			for (std::size_t index = 0; index < view->buttons.size(); ++index)
				Button(layout, index, view->buttons[index], view->pressed == static_cast<std::int32_t>(index));
			SetFont(BLOCKFONT2);
			SetFontBackground(FONT_MCOLOR_BLACK);
			SetFontShadow(DEFAULT_SHADOW);
			SetFontForeground(6);
			Words(layout.label().x, layout.label().y, view->label);
			constexpr std::array<FullEngineCoopClientMoneyBoxLayout::Point, 4> words{{{204, 14}, {212, 24}, {204, 41}, {212, 51}}};
			for (std::size_t index = 0; index < words.size(); ++index)
				Words(layout.left + words[index].x, layout.top + words[index].y, view->words[index]);
			SetFontForeground(5);
			Amount(layout.left + 282, layout.top + 24, view->remaining);
			Amount(layout.left + 282, layout.top + 51, view->removing);
			SetFontShadow(DEFAULT_SHADOW);
			Drawn.shown = true;
			Drawn.layout = layout;
			Drawn.pressed = view->pressed;
			++Drawn.frames;
		}
	}
	catch (...) { Drawn.shown = false; }
	if (before.shown && !Drawn.shown) SetRenderFlags(RENDER_FLAG_FULL);
}

const FullEngineCoopClientMoneyBoxDrawn& GetFullEngineCoopClientMoneyBoxDrawn() noexcept
{
	return Drawn;
}
