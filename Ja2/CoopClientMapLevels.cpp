#include "CoopClientMapLevels.h"

#include "CoopClientBook.h"

#include "Campaign Types.h"
#include "Font Control.h"
#include "Font.h"
#include "GameSettings.h"
#include "Map Screen Interface Bottom.h"
#include "Map Screen Interface Map.h"
#include "Radar Screen.h"
#include "UndergroundInit.h"
#include "Utilities.h"
#include "WordWrap.h"
#include "line.h"
#include "local.h"
#include "mapscreen.h"
#include "strategicmap.h"
#include "video.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "vsurface.h"

#include <Multiplayer/CoopCampaignMap.h>

#include <array>
#include <cstdio>
#include <cwchar>
#include <string>

extern UILayout_Map UI_MAP;
// Stock's sector names (strategicmap.cpp), not in a header.
extern CHAR16 gzSectorNames[256][4][MAX_SECTOR_NAME_LENGTH];

namespace
{
using CoopSession::CoopBookChapter;
using CoopSession::CoopUndergroundLevels;
using CoopSession::CoopUndergroundSector;

std::vector<CoopUndergroundSector> Known;
std::uint64_t KnownChanges = 0;
bool KnownRead = false;

struct Picture
{
	UINT32 handle = 0;
	bool loaded = false;
	void load(const char* file) noexcept
	{
		VOBJECT_DESC desc{};
		desc.fCreateFlags = VOBJECT_CREATE_FROMFILE;
		FilenameForBPP(const_cast<STR>(file), desc.ImageFile);
		try { loaded = AddVideoObject(&desc, &handle) != FALSE; }
		catch (...) { loaded = false; }
		if (loaded) return;
		std::fprintf(stderr, "[co-op client] stock's %s could not be loaded; the map leaves it out\n", file);
		std::fflush(stderr);
	}
	HVOBJECT object(UINT16 frame) const noexcept
	{
		HVOBJECT found = nullptr;
		return loaded && GetVideoObject(&found, handle) && found != nullptr && found->pETRLEObject != nullptr &&
			frame < found->usNumberOfObjects ? found : nullptr;
	}
};
std::array<Picture, CoopUndergroundLevels> Levels;
Picture Mark;

CoopClientMapPlace Shown;
std::wstring Name;
UINT32 Radar = 0, Held = 0;   // the picture for this sector, and stock's holder after it was loaded
bool RadarRead = false;

bool OnTheMap(const CoopClientMapPlace& place) noexcept
{
	return place.x >= 1 && place.x <= 16 && place.y >= 1 && place.y <= 16 && place.z <= CoopUndergroundLevels;
}

// GetSectorIDString asks the campaign's tables whether the team knows the place, and this
// process has no campaign: the server's word takes their place.
std::wstring NameOf(const CoopClientMapPlace& place)
{
	CHAR16 name[128] = {};
	if (place.z)
	{
		UNDERGROUND_SECTORINFO sector{};
		sector.fVisited = place.visited;
		sector.ubNumCreatures = place.lair;
		// Where the team has not been, stock's script says nothing.
		g_luaUnderground.GetSectorName(place.x, place.y, place.z, &sector, name, 128, TRUE);
		return name;
	}
	const auto& names = gzSectorNames[CoopSession::CoopCampaignMapSector(place.x, place.y)];
	if (names[0][0] && names[1][0] && names[2][0] && names[3][0])
	{
		GetShortSectorString(place.x, place.y, name);
		return std::wstring(name) + L": " + names[place.visited || place.samFound ? 3 : 1];
	}
	GetSectorIDString(place.x, place.y, 0, name, 128, TRUE);
	return name;
}

void LoadRadar(const CoopClientMapPlace& place)
{
	if (!place.visited)
	{
		ClearOutRadarMapImage();
		Radar = Held = 0;
		return;
	}
	CHAR8 file[64] = {};
	GetMapFileName(place.x, place.y, static_cast<INT8>(place.z), file, sizeof(file), TRUE, TRUE);
	Radar = LoadRadarScreenBitmap(file) ? GetRadarScreenBitmap() : 0;
	Held = GetRadarScreenBitmap();
}
}

const std::vector<CoopUndergroundSector>* CoopClientUnderground() noexcept
{
	try
	{
		const std::uint64_t changes = CoopClientBookChanges(CoopBookChapter::Country);
		if (KnownRead && changes == KnownChanges) return Known.empty() ? nullptr : &Known;
		KnownRead = true;
		KnownChanges = changes;
		const CoopSession::CoopBookPage* const page =
			CoopClientBookPage(CoopBookChapter::Country, CoopSession::CoopUndergroundPage);
		if (page == nullptr || !CoopSession::ReadCoopUnderground(page->bytes, Known)) Known.clear();
	}
	catch (...) { Known.clear(); }
	return Known.empty() ? nullptr : &Known;
}

void LoadCoopClientMapLevels() noexcept
{
	Levels[0].load("INTERFACE\\Mine_1.sti");
	Levels[1].load("INTERFACE\\Mine_2.sti");
	Levels[2].load("INTERFACE\\Mine_3.sti");
	Mark.load("INTERFACE\\GreenArr.sti");
}

void DrawCoopClientMapLevel(const CoopClientMapLevelsView& view) noexcept
{
	if (view.level < 1 || view.level > Levels.size()) return;
	// HandleLowerLevelMapBlit's three pictures and their places.
	const bool large = isWidescreenUI() || iResolution >= _1024x768, medium = !large && iResolution >= _800x600;
	const UINT16 frame = large ? 2 : medium ? 1 : 0;
	const int x = 21 + (large ? 21 : medium ? 8 : 0), y = 17 + (large ? 17 : medium ? 7 : 0);
	if (HVOBJECT picture = Levels[view.level - 1u].object(frame))
		BltVideoObject(FRAME_BUFFER, picture, frame, UI_MAP.ViewRegion.x + x, UI_MAP.ViewRegion.y + y, VO_BLT_SRCTRANSPARENCY, nullptr);
	// Stock blackens the places of its list the team has not been in. This client does not
	// know that list, only where the team was, and everywhere else the picture is that black.
	const PIXEL black = Get16BPPColor(FROMRGB(2, 2, 0));
	for (std::size_t sector = 0; sector < CoopSession::CoopCampaignMapSectors; ++sector)
	{
		if (view.known && CoopSession::FindCoopUnderground(*view.known, view.level, sector)) continue;
		INT16 left = 0, top = 0;
		GetScreenXYFromMapXY(static_cast<INT16>(sector % 16 + 1), static_cast<INT16>(sector / 16 + 1), &left, &top);
		ColorFillVideoSurfaceArea(FRAME_BUFFER, left + 1, top, left + UI_MAP.GridSize.iX, top + UI_MAP.GridSize.iY - 1, black);
	}
}

void DrawCoopClientMapLevelMark(std::uint8_t level) noexcept
{
	HVOBJECT mark = Mark.object(0);
	if (mark == nullptr || level > CoopUndergroundLevels) return;
	BltVideoObject(FRAME_BUFFER, mark, 0, UI_MAP.LevelMarkerArea.x + 1,
		UI_MAP.LevelMarkerArea.y + UI_MAP.LevelMarkerArea.height * level, VO_BLT_SRCTRANSPARENCY, nullptr);
}

void DrawCoopClientMapLevelTexts(const CoopClientMapLevelsView& view) noexcept
{
	if (view.level < 1 || view.level > Levels.size()) return;
	// ShowItemsOnMap.
	if (view.items && view.known)
	{
		const INT32 font = iResolution <= _800x600 ? MAP_FONT : FONT14ARIAL;
		ClipBlitsToMapViewRegion();
		SetFontDestBuffer(FRAME_BUFFER, MapScreenRect.iLeft + 2, MapScreenRect.iTop, MapScreenRect.iRight, MapScreenRect.iBottom, FALSE);
		SetFont(font);
		SetFontForeground(FONT_MCOLOR_LTGREEN);
		SetFontBackground(FONT_MCOLOR_BLACK);
		for (const CoopUndergroundSector& row : *view.known)
		{
			if (row.level != view.level || !row.items) continue;
			CHAR16 number[10] = {};
			(std::swprintf)(number, 10, L"%u", static_cast<unsigned>(row.items));
			INT16 left = 0, top = 0;
			FindFontCenterCoordinates(static_cast<INT16>(UI_MAP.ViewRegion.x + (row.sector % 16 + 1) * UI_MAP.GridSize.iX),
				static_cast<INT16>(UI_MAP.ViewRegion.y + (row.sector / 16 + 1) * UI_MAP.GridSize.iY),
				static_cast<INT16>(UI_MAP.GridSize.iX), static_cast<INT16>(UI_MAP.GridSize.iY), number, font, &left, &top);
			mprintf(left, top, L"%s", number);
		}
		RestoreClipRegionToFullScreen();
	}
	// DisplayLevelString, in the colour of the map's index (MAP_INDEX_COLOR).
	if (view.word)
	{
		SetFontDestBuffer(FRAME_BUFFER, UI_MAP.ViewRegion.x, UI_MAP.ViewRegion.y,
			UI_MAP.ViewRegion.x + UI_MAP.ViewRegion.width + UI_MAP.GridSize.iX, UI_MAP.ViewRegion.y + UI_MAP.ViewRegion.height + 7, FALSE);
		SetFont(MAP_FONT);
		SetFontForeground(32 * 4 - 9);
		SetFontBackground(FONT_BLACK);
		mprintf(UI_MAP.LevelString.iX, UI_MAP.LevelString.iY, L"%s %d", view.word, static_cast<int>(view.level));
	}
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
}

std::int32_t CoopClientMapLevelAt(std::int32_t x, std::int32_t y) noexcept
{
	const SGPRectangle& area = UI_MAP.LevelMarkerArea;
	if (area.width <= 0 || area.height <= 0 || x < area.x || x > area.x + area.width || y < area.y) return -1;
	const std::int32_t level = (y - area.y) / area.height;
	return level <= CoopUndergroundLevels ? level : -1;
}

bool CoopClientMapLevelPlace(std::int32_t level, std::int32_t& left, std::int32_t& top) noexcept
{
	if (level < 0 || level > CoopUndergroundLevels) return false;
	left = UI_MAP.LevelMarkerArea.x;
	top = UI_MAP.LevelMarkerArea.y + UI_MAP.LevelMarkerArea.height * level;
	return true;
}

void DrawCoopClientMapPlace(const CoopClientMapPlace& place) noexcept
{
	if (!OnTheMap(place)) return;
	try
	{
		// The battle's radar loads a picture of its own, so the handle is compared too.
		if (!RadarRead || !Shown.same(place) || Held != GetRadarScreenBitmap())
		{
			RadarRead = true;
			LoadRadar(place);
			// Stock's words may throw in the script that has them.
			const bool named = Shown.same(place);
			Shown = place;
			if (!named) { Name.clear(); Name = NameOf(place); }
		}
	}
	catch (...) {}
	if (Radar != 0)
	{
		SetObjectHandleShade(Radar, place.night && !place.z ? 1 : 0);
		BltVideoObjectFromIndex(FRAME_BUFFER, Radar, 0, RADAR_WINDOW_STRAT_X, RADAR_WINDOW_STRAT_Y, VO_BLT_SRCTRANSPARENCY, nullptr);
	}
	// DrawNameOfLoadedSector.
	CHAR16 name[128] = {};
	for (std::size_t at = 0; at < Name.size() && at + 1 < 128; ++at) name[at] = static_cast<CHAR16>(Name[at]);
	ReduceStringLength(name, 80, COMPFONT);
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	SetFont(COMPFONT);
	SetFontForeground(183);
	SetFontBackground(FONT_BLACK);
	INT16 left = 0, top = 0;
	VarFindFontCenterCoordinates(static_cast<INT16>(UI_BOTTOM.Text.LoadedSector.x), static_cast<INT16>(UI_BOTTOM.Text.LoadedSector.y),
		static_cast<INT16>(UI_BOTTOM.Text.LoadedSector.width), static_cast<INT16>(UI_BOTTOM.Text.LoadedSector.height), COMPFONT, &left, &top, name);
	mprintf(left, top, L"%s", name);
}

const wchar_t* CoopClientMapPlaceName() noexcept { return Name.c_str(); }
