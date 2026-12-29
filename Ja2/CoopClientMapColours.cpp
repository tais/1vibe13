#include "CoopClientMapColours.h"

#include "CoopClientBook.h"

#include "Font Control.h"
#include "Font.h"
#include "Map Screen Interface Map.h"
#include "Utilities.h"
#include "local.h"
#include "mapscreen.h"
#include "strategicmap.h"
#include "video.h"
#include "vobject.h"
#include "vobject_blitters.h"

#include <cstdio>
#include <cwchar>
#include <string>

extern UILayout_Map UI_MAP;

namespace
{
using CoopSession::CoopBookChapter;
using CoopSession::CoopMapColours;
using CoopSession::CoopMapDisease;
using CoopSession::CoopMapIntel;
using Filter = FullEngineCoopClientMapFilter;

CoopMapColours Page;
std::uint64_t PageChanges = 0;
bool PageRead = false, PageKnown = false;

UINT32 Symbols = 0;
bool SymbolsLoaded = false;
std::uint32_t MarksDrawn = 0;

bool Shows(const CHAR16* text) noexcept { return text != nullptr && text[0] != L'\0'; }

// A line in the middle of a sector's square, `down` pixels lower.
void Centred(std::size_t sector, CHAR16* text, INT32 font, int down) noexcept
{
	if (!Shows(text)) return;
	INT16 x = 0, y = 0;
	FindFontCenterCoordinates(static_cast<INT16>(UI_MAP.ViewRegion.x + (sector % 16 + 1) * UI_MAP.GridSize.iX),
		static_cast<INT16>(UI_MAP.ViewRegion.y + (sector / 16 + 1) * UI_MAP.GridSize.iY + down),
		static_cast<INT16>(UI_MAP.GridSize.iX), static_cast<INT16>(UI_MAP.GridSize.iY), text, font, &x, &y);
	mprintf(x, y, L"%s", text);
}
}

const CoopMapColours* CoopClientMapColours() noexcept
{
	try
	{
		const std::uint64_t changes = CoopClientBookChanges(CoopBookChapter::Country);
		if (!PageRead || changes != PageChanges)
		{
			PageRead = true;
			PageChanges = changes;
			const CoopSession::CoopBookPage* const page =
				CoopClientBookPage(CoopBookChapter::Country, CoopSession::CoopMapColoursPage);
			PageKnown = page != nullptr && CoopSession::ReadCoopMapColours(page->bytes, Page);
		}
	}
	catch (...) { PageKnown = false; }
	return PageKnown ? &Page : nullptr;
}

bool CoopClientMapFilterOffered(Filter filter) noexcept
{
	const CoopMapColours* const page = CoopClientMapColours();
	switch (filter)
	{
		case Filter::Disease: return page != nullptr && page->diseaseMap;
		case Filter::Weather: return page != nullptr && page->weatherMap;
		default: return filter < Filter::Count;
	}
}

std::int32_t CoopClientMapFilterPlace(Filter filter) noexcept
{
	std::int32_t place = 0;
	for (const Filter before : {Filter::Disease, Filter::Weather})
		if (before < filter && CoopClientMapFilterOffered(before)) ++place;
	return place;
}

std::int32_t CoopClientMapColourOf(FullEngineCoopClientMapFilters::Colour colour, std::size_t sector) noexcept
{
	using Colour = FullEngineCoopClientMapFilters::Colour;
	const CoopMapColours* const page = CoopClientMapColours();
	if (page == nullptr || sector >= page->weather.size()) return MAP_SHADE_BLACK;
	if (colour == Colour::Weather) return page->weather[sector];
	if (colour == Colour::Disease)
	{
		for (const CoopMapDisease& row : page->disease) if (row.sector == sector) return row.colour;
		return MAP_SHADE_BLACK;
	}
	const CoopMapIntel* const known = CoopSession::FindCoopMapIntel(*page, sector);
	return known != nullptr ? known->colour : MAP_SHADE_BLACK;
}

void LoadCoopClientMapColours() noexcept
{
	VOBJECT_DESC desc{};
	desc.fCreateFlags = VOBJECT_CREATE_FROMFILE;
	FilenameForBPP(const_cast<STR>("INTERFACE\\IntelMapSymbols.sti"), desc.ImageFile);
	try { SymbolsLoaded = AddVideoObject(&desc, &Symbols) != FALSE; }
	catch (...) { SymbolsLoaded = false; }
	if (SymbolsLoaded) return;
	std::fputs("[co-op client] stock's IntelMapSymbols.sti could not be loaded; the Intel map has no marks\n", stderr);
	std::fflush(stderr);
}

void DrawCoopClientMapDisease() noexcept
{
	const CoopMapColours* const page = CoopClientMapColours();
	if (page == nullptr) return;
	const INT32 font = iResolution <= _800x600 ? MAP_FONT : FONT14ARIAL;
	ClipBlitsToMapViewRegion();
	SetFontDestBuffer(FRAME_BUFFER, MapScreenRect.iLeft + 2, MapScreenRect.iTop, MapScreenRect.iRight, MapScreenRect.iBottom, FALSE);
	SetFont(font);
	SetFontBackground(FONT_MCOLOR_BLACK);
	for (const CoopMapDisease& row : page->disease)
	{
		CHAR16 text[24] = {};
		if (row.corpses)
		{
			SetFontForeground(FONT_MCOLOR_WHITE);
			(std::swprintf)(text, 24, L"%u", static_cast<unsigned>(row.corpses));
			Centred(row.sector, text, font, 0);
		}
		if (row.points)
		{
			// Stock divides its points by ten here, as beside a merc's face.
			SetFontForeground(FONT_MCOLOR_LTGREEN);
			(std::swprintf)(text, 24, L"%6.1f", row.points / 1000.0);
			Centred(row.sector, text, font, GetFontHeight(font));
		}
	}
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	RestoreClipRegionToFullScreen();
}

std::uint32_t CoopClientMapIntelMarks() noexcept { return MarksDrawn; }

void DrawCoopClientMapIntel() noexcept
{
	MarksDrawn = 0;
	const CoopMapColours* const page = CoopClientMapColours();
	if (page == nullptr) return;
	const INT32 font = iResolution <= _800x600 ? MAP_FONT : FONT12ARIAL;
	HVOBJECT marks = nullptr;
	if (!SymbolsLoaded || !GetVideoObject(&marks, Symbols)) marks = nullptr;
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	for (const CoopMapIntel& row : page->intel)
	{
		INT32 x = UI_MAP.ViewRegion.x + UI_MAP.GridSize.iX * (row.sector % 16 + 1);
		INT32 y = UI_MAP.ViewRegion.y + UI_MAP.GridSize.iY * (row.sector / 16 + 1);
		ClipBlitsToMapViewRegion();
		for (const std::uint8_t mark : row.symbols)
		{
			if (marks == nullptr || marks->pETRLEObject == nullptr || mark >= marks->usNumberOfObjects) continue;
			BltVideoObject(FRAME_BUFFER, marks, mark, x, y, VO_BLT_SRCTRANSPARENCY, nullptr);
			++MarksDrawn;
			// The marks of one sector overlap a bit.
			x += static_cast<INT32>(marks->pETRLEObject[mark].usWidth * 0.6);
			y += static_cast<INT32>(marks->pETRLEObject[mark].usHeight * 0.6);
		}
		RestoreClipRegionToFullScreen();
		SetFont(font);
		SetFontForeground(FONT_MCOLOR_WHITE);
		SetFontBackground(FONT_MCOLOR_BLACK);
		CHAR16 text[CoopSession::MaximumCoopMapIntelShortText * 2 + 1] = {};
		for (std::size_t at = 0; at < row.shortText.size() && at + 1 < std::size(text); ++at) text[at] = static_cast<CHAR16>(row.shortText[at]);
		Centred(row.sector, text, font, 0);
	}
}

std::vector<std::wstring> CoopClientMapIntelLines(std::size_t sector)
{
	std::vector<std::wstring> lines;
	const CoopMapColours* const page = CoopClientMapColours();
	const CoopMapIntel* const known = page != nullptr ? CoopSession::FindCoopMapIntel(*page, sector) : nullptr;
	if (known == nullptr) return lines;
	std::wstring line;
	for (const wchar_t letter : known->text + L"\n")
	{
		if (letter != L'\n') { line.push_back(letter); continue; }
		if (!line.empty()) lines.push_back(std::move(line));
		line.clear();
	}
	return lines;
}
