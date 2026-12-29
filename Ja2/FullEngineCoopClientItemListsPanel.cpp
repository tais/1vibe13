#include "FullEngineCoopClientItemListsPanel.h"

#include "Font Control.h"
#include "Interface Items.h"
#include "Interface.h"
#include "Items.h"
#include "Utilities.h"
#include "local.h"
#include "renderworld.h"
#include "tiledef.h"
#include "video.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "vsurface.h"

#include <algorithm>
#include <cstdio>
#include <cwchar>
#include <string>

namespace
{
constexpr UINT8 NameShadow = 32; // stock's ITEMDESC_FONTSHADOW2
enum class Load : std::uint8_t { NotTried, Ready, Failed };
Load MenuPictures = Load::NotTried;
UINT32 Menu = 0;
FullEngineCoopClientPickupFrames Frames;
FullEngineCoopClientItemListsDrawn Drawn;
bool HelpShown = false;
std::int32_t HelpLeft = 0, HelpTop = 0;

HVOBJECT LoadPicture(const char* path, UINT16 frames, UINT32& picture)
{
	VOBJECT_DESC description{};
	description.fCreateFlags = VOBJECT_CREATE_FROMFILE;
	FilenameForBPP(const_cast<STR>(path), description.ImageFile);
	HVOBJECT object = nullptr;
	return AddVideoObject(&description, &picture) != FALSE && GetVideoObject(&object, picture) && object != nullptr &&
		object->pETRLEObject != nullptr && object->usNumberOfObjects >= frames ? object : nullptr;
}

void Copy(const wchar_t* text, CHAR16 (&output)[100]) noexcept
{
	const std::size_t length = text != nullptr ? (std::min)(std::wcslen(text), std::size_t{99}) : 0;
	if (length) std::copy(text, text + length, output);
	output[length] = L'\0';
}

// The picture a thing has on the ground (GetTileGraphicForItem), with stock's
// yellow outline when it is chosen.
void GroundPicture(std::uint16_t item, std::int32_t x, std::int32_t y, bool chosen) noexcept
{
	if (item == 0 || item >= MAXITEMS || item >= gMAXITEMS_READ) return;
	const UINT16 tile = GetTileGraphicForItem(&Item[item]);
	if (tile >= gTileDatabaseSize) return;
	HVOBJECT const picture = gTileDatabase[tile].hTileSurface;
	if (picture == nullptr || picture->pETRLEObject == nullptr ||
		gTileDatabase[tile].usRegionIndex >= picture->usNumberOfObjects) return;
	if (picture->pShades[4] == nullptr) return;
	picture->pShadeCurrent = picture->pShades[4];
	(void)BltVideoObjectOutline(FRAME_BUFFER, picture, gTileDatabase[tile].usRegionIndex, x, y,
		Get16BPPColor(FROMRGB(255, 255, 0)), chosen ? TRUE : FALSE);
}

void Button(const FullEngineCoopClientPickupMenuView& view, FullEngineCoopClientPickupButton which) noexcept
{
	// Frames 4 to 8 are the buttons, 9 to 13 the pressed ones; 5 up, 6 all, 7 down.
	const auto index = static_cast<std::size_t>(which);
	const auto at = view.layout.button(which);
	const bool held = view.pressed == static_cast<std::int32_t>(index);
	const UINT16 frame = static_cast<UINT16>((held ? 9 : 4) + index);
	BltVideoObjectFromIndex(FRAME_BUFFER, Menu, frame, at.x, at.y, VO_BLT_SRCTRANSPARENCY, nullptr);
	// Stock hatches a button that does nothing.
	if (!view.enabled[index])
		ShadowVideoSurfaceRect(FRAME_BUFFER, at.x, at.y, at.x + view.layout.frames.buttons[index].x - 1,
			at.y + view.layout.frames.buttons[index].y - 1);
}

// DisplayFastHelp's little box, above the corner of what it tells about.
void Help(const wchar_t* text, std::int32_t left, std::int32_t top) noexcept
{
	if (text == nullptr || text[0] == L'\0') return;
	CHAR16 words[100];
	Copy(text, words);
	const std::int32_t width = StringPixLength(words, FONT10ARIAL) + 10, height = GetFontHeight(FONT10ARIAL) + 8;
	const std::int32_t x = (std::max)(0, (std::min)(left + 10, std::int32_t{SCREEN_WIDTH} - width - 4));
	const std::int32_t y = (std::max)(0, top - height);
	ColorFillVideoSurfaceArea(FRAME_BUFFER, x, y, x + width, y + height, Get16BPPColor(FROMRGB(227, 198, 88)));
	ColorFillVideoSurfaceArea(FRAME_BUFFER, x + 1, y + 1, x + width - 1, y + height - 1, Get16BPPColor(FROMRGB(65, 57, 15)));
	SetFont(FONT10ARIAL);
	SetFontBackground(FONT_MCOLOR_BLACK);
	SetFontForeground(FONT_BEIGE);
	SetFontShadow(FONT_NEARBLACK);
	mprintf(x + 5, y + 4, L"%ls", words);
	SetFontShadow(DEFAULT_SHADOW);
}

void Line(const FullEngineCoopClientPickupMenuView& view, std::size_t index) noexcept
{
	const auto& line = view.lines[index];
	const auto& layout = view.layout;
	if (line.item == 0) return;
	const std::int32_t x = layout.left + layout.PictureX;
	const std::int32_t y = layout.top + layout.PictureY + static_cast<std::int32_t>(index) * layout.LineHeight;
	GroundPicture(line.item, x, y, line.chosen);
	CHAR16 words[100];
	SetFontBackground(FONT_MCOLOR_BLACK);
	if (line.count > 1)
	{
		Copy(std::to_wstring(static_cast<int>(line.count)).c_str(), words);
		SetFont(TINYFONT1);
		SetFontForeground(FONT_GRAY4);
		SetFontShadow(DEFAULT_SHADOW);
		mprintf(x - 4 + 42 - StringPixLength(words, TINYFONT1), y + 14, L"%ls", words);
	}
	Copy(line.name, words);
	SetFont(ITEMDESC_FONT);
	const bool under = view.under == static_cast<std::int32_t>(index);
	SetFontForeground(under ? FONT_WHITE : FONT_BLACK);
	SetFontShadow(under ? DEFAULT_SHADOW : NameShadow);
	INT16 textX = 0, textY = 0;
	VarFindFontCenterCoordinates(static_cast<INT16>(layout.left + layout.TextX),
		static_cast<INT16>(layout.top + layout.TextY + static_cast<std::int32_t>(index) * layout.LineHeight),
		static_cast<INT16>(layout.TextWidth), 1, ITEMDESC_FONT, &textX, &textY, L"%ls", words);
	mprintf(textX, textY, L"%ls", words);
	SetFontShadow(DEFAULT_SHADOW);
}

void Log(const char* what) noexcept
{
	std::fprintf(stderr, "[co-op client] stock's pictures for the %s could not be loaded\n", what);
	std::fflush(stderr);
}
}

bool FullEngineCoopClientPickupMenuReady(FullEngineCoopClientPickupFrames& frames) noexcept
{
	if (MenuPictures == Load::NotTried)
	{
		MenuPictures = Load::Failed;
		try
		{
			if (HVOBJECT const picture = LoadPicture("INTERFACE\\itembox.sti", 14, Menu))
			{
				const ETRLEObject* const images = picture->pETRLEObject;
				Frames.first = images[0].usHeight;
				Frames.further = images[1].usHeight;
				Frames.bottom = images[2].usHeight;
				Frames.width = images[2].usWidth;
				for (std::size_t index = 0; index < Frames.buttons.size(); ++index)
					Frames.buttons[index] = {images[4 + index].usWidth, images[4 + index].usHeight};
				if (Frames.first > 0 && Frames.further > 0 && Frames.width > 0) MenuPictures = Load::Ready;
			}
		}
		catch (...) {}
		if (MenuPictures != Load::Ready) Log("pickup menu");
	}
	frames = Frames;
	return MenuPictures == Load::Ready;
}

void RenderFullEngineCoopClientPickupMenu(const FullEngineCoopClientPickupMenuView* view) noexcept
{
	const bool before = Drawn.menu;
	const std::int32_t topOfMenu = Drawn.menuLayout.top, linesBefore = Drawn.menuLayout.lines;
	const bool helpBefore = HelpShown;
	const std::int32_t leftBefore = HelpLeft, topBefore = HelpTop;
	Drawn.menu = false;
	HelpShown = false;
	try
	{
		if (view != nullptr && MenuPictures == Load::Ready && view->layout.lines > 0)
		{
			const auto& layout = view->layout;
			std::int32_t y = layout.top;
			for (std::int32_t line = 0; line < layout.lines; ++line)
			{
				BltVideoObjectFromIndex(FRAME_BUFFER, Menu, line == 0 ? 0 : 1, layout.left, y, VO_BLT_SRCTRANSPARENCY, nullptr);
				y += line == 0 ? layout.frames.first : layout.frames.further;
			}
			BltVideoObjectFromIndex(FRAME_BUFFER, Menu, layout.scrolls ? 2 : 3, layout.left, y, VO_BLT_SRCTRANSPARENCY, nullptr);
			for (std::size_t index = 0; index < view->lines.size(); ++index) Line(*view, index);
			using Which = FullEngineCoopClientPickupButton;
			for (const Which which : {Which::Ok, Which::Up, Which::All, Which::Down, Which::Cancel})
				if (layout.scrolls || (which != Which::Up && which != Which::Down)) Button(*view, which);
			Help(view->help, view->helpX, view->helpY);
			HelpShown = view->help != nullptr;
			HelpLeft = view->helpX;
			HelpTop = view->helpY;
			Drawn.menu = true;
			Drawn.menuLayout = layout;
			++Drawn.frames;
		}
	}
	catch (...) { Drawn.menu = false; }
	// The menu stands over the world: what it and its help covered is redrawn.
	if (before && (!Drawn.menu || Drawn.menuLayout.top != topOfMenu || Drawn.menuLayout.lines != linesBefore ||
			(helpBefore && (!HelpShown || HelpLeft != leftBefore || HelpTop != topBefore))))
		SetRenderFlags(RENDER_FLAG_FULL);
}

const FullEngineCoopClientItemListsDrawn& GetFullEngineCoopClientItemListsDrawn() noexcept { return Drawn; }
