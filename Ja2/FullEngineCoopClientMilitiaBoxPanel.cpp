#include "FullEngineCoopClientMilitiaBoxPanel.h"

#include "Campaign Types.h"
#include "Font Control.h"
#include "Font.h"
#include "Utilities.h"
#include "line.h"
#include "local.h"
#include "mapscreen.h"
#include "mousesystem.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "vsurface.h"
#include "video.h"

#include <algorithm>
#include <cstdio>
#include <cwchar>
#include <iterator>

extern CHAR16 pTownNames[MAX_TOWNS][MAX_TOWN_NAME_LENGHT];
extern STR16 pMilitiaString[];
extern STR16 pMilitiaButtonString[];
extern STR16 pMilitiaButtonsHelpText[];
extern INT16 gsFastHelpDelay;
// Stock places the box by the resolution (InitializeMilitiaPopup).
extern UINT16 MAP_MILITIA_BOX_POS_X, MAP_MILITIA_BOX_POS_Y;
void InitializeMilitiaPopup(void);
// The sheet of the boxes on the map, which the map loads itself.
extern UINT32 guiMilitia;

namespace
{
using Box = FullEngineCoopClientMilitiaBox;
using Hit = FullEngineCoopClientMilitiaBoxHit;
using Part = Hit::Part;

enum class Load : std::uint8_t { NotTried, Ready, Failed };
Load PictureLoad = Load::NotTried;
UINT32 Maps = 0, SelectedOutline = 0, HoverOutline = 0;

// Map Screen Interface Map.cpp's own numbers.
constexpr std::int32_t MapX = 4, MapY = 20, RegionWidth = 42, RegionHeight = 36, BoxWidth = 266;
constexpr std::int32_t TitleY = 4, TitleHeight = 13, UnassignedY = 240, CursorRowY = 250, BottomButtonsY = 275;
constexpr std::int32_t IconSpacing = 5, IconsPerRow = 5, CursorIconsPerRow = 50;
constexpr std::int32_t RankButtonX = 26, RankButtonHeight = 11, RankButtonY = 2;
constexpr UINT16 Border = 0, BigUp = 1, BigDown = 2, SmallUp = 3, SmallDown = 4;
constexpr UINT16 RankIcon[Box::Ranks] = {8, 9, 10}, RankIconTen[Box::Ranks] = {17, 18, 19};
constexpr UINT8 RankColour[Box::Ranks] = {FONT_LTGREEN, FONT_LTBLUE, 16};

struct Rect { std::int32_t x = 0, y = 0, width = 0, height = 0; };
bool Holds(const Rect& rect, std::int32_t x, std::int32_t y) noexcept
{
	return x >= rect.x && x < rect.x + rect.width && y >= rect.y && y < rect.y + rect.height;
}

bool LoadObject(const char* file, UINT32& handle)
{
	VOBJECT_DESC desc{};
	desc.fCreateFlags = VOBJECT_CREATE_FROMFILE;
	FilenameForBPP(const_cast<STR>(file), desc.ImageFile);
	return AddVideoObject(&desc, &handle) != FALSE;
}

Rect Size(UINT16 frame) noexcept
{
	HVOBJECT sheet = nullptr;
	Rect size;
	if (!GetVideoObject(&sheet, guiMilitia) || !sheet || !sheet->pETRLEObject || frame >= sheet->usNumberOfObjects) return size;
	size.width = sheet->pETRLEObject[frame].usWidth;
	size.height = sheet->pETRLEObject[frame].usHeight;
	return size;
}

Rect Panel() noexcept
{
	Rect rect = Size(Border);
	rect.x = MAP_MILITIA_BOX_POS_X;
	rect.y = MAP_MILITIA_BOX_POS_Y;
	return rect;
}
Rect Region(std::int32_t region) noexcept
{
	return {MAP_MILITIA_BOX_POS_X + MapX + region % Box::Wide * RegionWidth,
		MAP_MILITIA_BOX_POS_Y + MapY + region / Box::Wide * RegionHeight, RegionWidth, RegionHeight};
}
Rect Button(const Box& box, Hit hit) noexcept
{
	if (hit.part == Part::Rank)
	{
		if (box.selected() < 0 || hit.index < 0 || hit.index >= static_cast<std::int32_t>(Box::Ranks)) return {};
		const Rect at = Region(box.selected());
		Rect rect = Size(SmallUp);
		rect.x = at.x + RankButtonX;
		rect.y = at.y + hit.index * RankButtonHeight + RankButtonY;
		return rect;
	}
	Rect rect = Size(BigUp);
	rect.x = MAP_MILITIA_BOX_POS_X + (hit.part == Part::UnassignAll ? 38 : hit.part == Part::Auto ? 101 : 164);
	rect.y = MAP_MILITIA_BOX_POS_Y + BottomButtonsY;
	return rect;
}
bool Enabled(const Box& box, Hit hit) noexcept
{
	return hit.part == Part::Rank ? box.buttonEnabled(static_cast<std::size_t>(hit.index))
		: hit.part == Part::Auto ? box.mayEvenOut() : true;
}

void Print(std::int32_t x, std::int32_t y, const wchar_t* text) noexcept
{
	CHAR16 copy[64];
	const std::size_t length = (std::min)(std::wcslen(text), std::size_t(63));
	std::copy(text, text + length, copy);
	copy[length] = L'\0';
	mprintf(x, y, L"%ls", copy);
}
std::int32_t Width(const wchar_t* text) noexcept
{
	CHAR16 copy[64];
	const std::size_t length = (std::min)(std::wcslen(text), std::size_t(63));
	std::copy(text, text + length, copy);
	copy[length] = L'\0';
	return StringPixLength(copy, FONT10ARIAL);
}

// A stock text button, hatched when it does nothing.
void DrawButton(const Box& box, Hit hit, const wchar_t* text, UINT8 colour, bool pressed) noexcept
{
	const Rect rect = Button(box, hit);
	if (rect.width <= 0) return;
	const bool small = hit.part == Part::Rank;
	pressed = pressed && Enabled(box, hit);
	BltVideoObjectFromIndex(FRAME_BUFFER, guiMilitia, small ? (pressed ? SmallDown : SmallUp) : (pressed ? BigDown : BigUp),
		rect.x, rect.y, VO_BLT_SRCTRANSPARENCY, nullptr);
	SetFontForeground(colour);
	SetFontShadow(FONT_BLACK);
	Print(rect.x + (rect.width - Width(text)) / 2 + (pressed ? 1 : 0),
		rect.y + (rect.height - GetFontHeight(FONT10ARIAL)) / 2 + (pressed ? 2 : 1), text);
	SetFontShadow(DEFAULT_SHADOW);
	if (Enabled(box, hit)) return;
	UINT32 pitch = 0;
	UINT8* const buffer = LockVideoSurface(FRAME_BUFFER, &pitch);
	if (!buffer) return;
	SetClippingRegionAndImageWidth(pitch, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
	SGPRect clip;
	clip.iLeft = rect.x;
	clip.iTop = rect.y;
	clip.iRight = rect.x + rect.width - 1;
	clip.iBottom = rect.y + rect.height - 1;
	Blt16BPPBufferHatchRect(reinterpret_cast<PIXEL*>(buffer), pitch, &clip);
	UnLockVideoSurface(FRAME_BUFFER);
}

void Icon(UINT16 frame, std::int32_t x, std::int32_t y) noexcept
{
	BltVideoObjectFromIndex(FRAME_BUFFER, guiMilitia, frame, x, y, VO_BLT_SRCTRANSPARENCY, nullptr);
}

// RenderIconsPerSectorForSelectedTown: elites first, in tens and ones, and the number.
void DrawSector(const Box& box, std::int32_t region, std::size_t index) noexcept
{
	const Rect at = Region(region);
	const Box::Counts& counts = box.counts(index);
	const auto& sector = box.sector(index);
	wchar_t text[16];
	if ((std::swprintf)(text, std::size(text), L"%u", counts[0] + counts[1] + counts[2]) > 0 && sector.controlled)
		Print(at.x + at.width - Width(text) - (box.selected() == region ? 15 : 0), at.y + RegionHeight - 5 - GetFontHeight(FONT10ARIAL) / 2,
			text);
	std::int32_t place = 0;
	const auto draw = [&](UINT16 frame, unsigned number) {
		for (unsigned i = 0; i < number; ++i, ++place)
			Icon(frame, at.x + 3 + place % IconsPerRow * IconSpacing, at.y + 3 + place / IconsPerRow * IconSpacing);
	};
	for (std::size_t rank = Box::Ranks; rank-- > 0;)
	{
		draw(RankIconTen[rank], counts[rank] / 10);
		draw(RankIcon[rank], counts[rank] % 10);
	}
}

// DisplayUnallocatedMilitia: a row for each rank under the map.
void DrawCursorPeople(const Box& box) noexcept
{
	std::int32_t row = 0;
	for (std::size_t rank = 0; rank < Box::Ranks; ++rank)
	{
		const auto tens = static_cast<std::int32_t>(box.cursor()[rank] / 10);
		const std::int32_t icons = tens + static_cast<std::int32_t>(box.cursor()[rank] % 10);
		for (std::int32_t i = 0; i < icons; ++i)
			Icon(i < tens ? RankIconTen[rank] : RankIcon[rank], MAP_MILITIA_BOX_POS_X + MapX + 1 + i % CursorIconsPerRow * IconSpacing,
				MAP_MILITIA_BOX_POS_Y + CursorRowY + (row + i / CursorIconsPerRow) * IconSpacing);
		row += icons / CursorIconsPerRow + 1;
	}
}

// Stock's help text after its delay, drawn at once instead of through a mouse region.
void DrawHelp(const Box& box, Hit over, std::uint64_t nowMs) noexcept
{
	static Hit last;
	static std::uint64_t since = 0;
	if (!(over == last))
	{
		last = over;
		since = nowMs;
	}
	const wchar_t* const text = over.part == Part::Rank ? pMilitiaButtonsHelpText[over.index] : over.part == Part::Auto ? pMilitiaButtonsHelpText[3] : nullptr;
	if (!text || !Enabled(box, over) || nowMs - since < static_cast<std::uint64_t>((std::max)(static_cast<int>(gsFastHelpDelay), 0))) return;
	const Rect rect = Button(box, over);
	MOUSE_REGION help{};
	help.uiFlags = MSYS_FASTHELP | MSYS_GOT_BACKGROUND;
	help.RegionTopLeftX = static_cast<INT16>(rect.x);
	help.RegionTopLeftY = static_cast<INT16>(rect.y);
	// Only read while it is drawn.
	help.FastHelpText = const_cast<CHAR16*>(text);
	DisplayFastHelp(&help);
}
}

bool FullEngineCoopClientMilitiaBoxReady() noexcept
{
	if (PictureLoad == Load::NotTried)
	{
		PictureLoad = Load::Failed;
		try
		{
			InitializeMilitiaPopup();
			if (Size(Border).width > 0 && LoadObject("INTERFACE\\Militiamaps.sti", Maps) &&
				LoadObject("INTERFACE\\MilitiamapsectorOutline2.sti", SelectedOutline) &&
				LoadObject("INTERFACE\\MilitiamapsectorOutline.sti", HoverOutline))
				PictureLoad = Load::Ready;
		}
		catch (...) {}
		if (PictureLoad != Load::Ready)
		{
			std::fputs("[co-op client] stock's militia box pictures could not be loaded; the militia of a town cannot be spread on this client\n",
				stderr);
			std::fflush(stderr);
		}
	}
	return PictureLoad == Load::Ready;
}

void RenderFullEngineCoopClientMilitiaBox(const Box& box, Hit pressed, std::int32_t mouseX, std::int32_t mouseY,
	std::uint64_t nowMs) noexcept
{
	if (!box.isOpen() || PictureLoad != Load::Ready) return;
	Icon(Border, MAP_MILITIA_BOX_POS_X, MAP_MILITIA_BOX_POS_Y);
	HVOBJECT maps = nullptr;
	if (GetVideoObject(&maps, Maps) && maps && box.town() - 1 < maps->usNumberOfObjects)
		BltVideoObject(FRAME_BUFFER, maps, static_cast<UINT16>(box.town() - 1), MAP_MILITIA_BOX_POS_X + MapX,
			MAP_MILITIA_BOX_POS_Y + MapY, VO_BLT_SRCTRANSPARENCY, nullptr);
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	SetFont(FONT10ARIAL);
	SetFontBackground(FONT_BLACK);
	SetFontForeground(FONT_WHITE);
	// DrawTownMilitiaName.
	wchar_t text[64];
	if (box.town() < MAX_TOWNS && (std::swprintf)(text, std::size(text), L"%ls %ls", pTownNames[box.town()], pMilitiaString[0]) > 0)
		Print(MAP_MILITIA_BOX_POS_X + (BoxWidth - Width(text)) / 2,
			MAP_MILITIA_BOX_POS_Y + TitleY + (TitleHeight - GetFontHeight(FONT10ARIAL)) / 2, text);
	Print(MAP_MILITIA_BOX_POS_X + (BoxWidth - Width(pMilitiaString[1])) / 2, MAP_MILITIA_BOX_POS_Y + UnassignedY, pMilitiaString[1]);
	if ((std::swprintf)(text, std::size(text), L"(%u/%u/%u/%u)", box.cursor()[0], box.cursor()[1], box.cursor()[2], box.onCursor()) > 0)
		Print(MAP_MILITIA_BOX_POS_X + MapX, MAP_MILITIA_BOX_POS_Y + UnassignedY, text);
	for (std::int32_t region = 0; region < Box::Regions; ++region)
		if (const std::int32_t index = box.indexAt(region); index >= 0) DrawSector(box, region, static_cast<std::size_t>(index));
	for (std::int32_t region = 0; region < Box::Regions; ++region)
		if (const std::int32_t index = box.indexAt(region); index >= 0 && !box.sector(static_cast<std::size_t>(index)).controlled)
		{
			const Rect at = Region(region);
			ShadowVideoSurfaceRect(FRAME_BUFFER, at.x, at.y, at.x + RegionWidth - 1, at.y + RegionHeight - 1);
		}
	DrawCursorPeople(box);
	const Hit over = FullEngineCoopClientMilitiaBoxAt(box, mouseX, mouseY);
	if (box.selected() >= 0)
	{
		const Rect at = Region(box.selected());
		BltVideoObjectFromIndex(FRAME_BUFFER, SelectedOutline, 0, at.x, at.y, VO_BLT_SRCTRANSPARENCY, nullptr);
	}
	if (over.part == Part::Region && box.mayClick(over.index))
	{
		const Rect at = Region(over.index);
		BltVideoObjectFromIndex(FRAME_BUFFER, HoverOutline, 0, at.x, at.y, VO_BLT_SRCTRANSPARENCY, nullptr);
	}
	if (const std::int32_t index = box.indexAt(box.selected()); index >= 0)
		for (std::size_t rank = 0; rank < Box::Ranks; ++rank)
		{
			const Hit hit{Part::Rank, static_cast<std::int32_t>(rank)};
			if ((std::swprintf)(text, std::size(text), L"%u", box.counts(static_cast<std::size_t>(index))[rank]) > 0)
				DrawButton(box, hit, text, RankColour[rank], pressed == hit);
		}
	for (const Part part : {Part::Auto, Part::Done, Part::UnassignAll})
		DrawButton(box, {part, -1}, pMilitiaButtonString[part == Part::Auto ? 0 : part == Part::UnassignAll ? 3 : box.onCursor() ? 2 : 1],
			FONT_BLACK, pressed == Hit{part, -1});
	DrawHelp(box, over, nowMs);
}

Hit FullEngineCoopClientMilitiaBoxAt(const Box& box, std::int32_t x, std::int32_t y) noexcept
{
	if (!box.isOpen() || PictureLoad != Load::Ready) return {};
	for (std::int32_t rank = 0; box.selected() >= 0 && rank < static_cast<std::int32_t>(Box::Ranks); ++rank)
		if (Holds(Button(box, {Part::Rank, rank}), x, y)) return {Part::Rank, rank};
	for (const Part part : {Part::Auto, Part::Done, Part::UnassignAll})
		if (Holds(Button(box, {part, -1}), x, y)) return {part, -1};
	for (std::int32_t region = 0; region < Box::Regions; ++region)
		if (Holds(Region(region), x, y)) return {Part::Region, region};
	return {Holds(Panel(), x, y) ? Part::Panel : Part::Outside, -1};
}

bool FullEngineCoopClientMilitiaBoxPlace(const Box& box, Hit part, std::int32_t& x, std::int32_t& y) noexcept
{
	if (!box.isOpen() || PictureLoad != Load::Ready || part.part == Part::Outside || part.part == Part::Panel) return false;
	if (part.part == Part::Region && (part.index < 0 || part.index >= Box::Regions)) return false;
	const Rect rect = part.part == Part::Region ? Region(part.index) : Button(box, part);
	if (rect.width <= 0) return false;
	// Left of a selected sector's own buttons.
	x = rect.x + rect.width / 2 - (part.part == Part::Region ? 4 : 0);
	y = rect.y + rect.height / 2;
	return true;
}
