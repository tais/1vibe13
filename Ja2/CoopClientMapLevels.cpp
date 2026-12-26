#include "CoopClientMapLevels.h"

#include "CoopClientMapBoxes.h"

#include <Multiplayer/CoopMapDetails.h>

#include "Font Control.h"
#include "Font.h"
#include "Map Screen Interface Map.h"
#include "Utilities.h"
#include "himage.h"
#include "local.h"
#include "mapscreen.h"
#include "strategicmap.h"
#include "video.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "vsurface.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cwchar>

// The map's layout (mapscreen.cpp).
extern UILayout_Map UI_MAP;

namespace
{
using CoopSession::CoopMapDeepestLevel;

CoopClientMapLevelsDrawn Drawn;

// The map's index and level name (Map Screen Interface Map.cpp, MAP_INDEX_COLOR).
constexpr UINT8 IndexColour = 32 * 4 - 9;

// Stock's pictures of the three levels and the white frame of the level box, loaded once.
// A missing one leaves only itself out, with a line on stderr.
struct Pictures
{
	std::array<UINT32, CoopMapDeepestLevel> levels{};
	std::array<bool, CoopMapDeepestLevel> have{};
	UINT32 marker = 0;
	bool haveMarker = false;
};

bool Load(const char* file, UINT32& handle)
{
	VOBJECT_DESC desc{};
	desc.fCreateFlags = VOBJECT_CREATE_FROMFILE;
	FilenameForBPP(const_cast<STR>(file), desc.ImageFile);
	if (AddVideoObject(&desc, &handle)) return true;
	std::fprintf(stderr, "[co-op client] %s could not be loaded; the map's levels do without it\n", file);
	std::fflush(stderr);
	return false;
}

const Pictures& Loaded()
{
	static const Pictures pictures = [] {
		Pictures loaded;
		constexpr std::array<const char*, CoopMapDeepestLevel> files{{
			"INTERFACE\\Mine_1.sti", "INTERFACE\\Mine_2.sti", "INTERFACE\\Mine_3.sti"}};
		for (std::size_t level = 0; level < files.size(); ++level)
			loaded.have[level] = Load(files[level], loaded.levels[level]);
		loaded.haveMarker = Load("INTERFACE\\GreenArr.sti", loaded.marker);
		return loaded;
	}();
	return pictures;
}

// One picture for each size of the map, and where it lies in it (HandleLowerLevelMapBlit).
void PlaceOf(UINT16& frame, int& x, int& y) noexcept
{
	frame = 2; x = 42; y = 34;
	if (iResolution >= _640x480 && iResolution < _800x600) { frame = 0; x = 21; y = 17; }
	else if (!isWidescreenUI() && iResolution < _1024x768) { frame = 1; x = 29; y = 24; }
}
}

void DrawCoopClientMapLevel(std::uint8_t level, const CoopSession::CoopMapDetails* known) noexcept
{
	Drawn = {};
	if (level < 1 || level > CoopMapDeepestLevel) return;
	Drawn.level = level;
	try
	{
		// ShadeSubLevelsNotVisited: the colour of the pictures' own background.
		const PIXEL black = Get16BPPColor(FROMRGB(2, 2, 0));
		const int left = UI_MAP.ViewRegion.x + 1, top = UI_MAP.ViewRegion.y;
		const int right = (std::min)(UI_MAP.ViewRegion.x + UI_MAP.ViewRegion.width + static_cast<int>(UI_MAP.GridSize.iX),
			static_cast<int>(UI_MAP.BorderRegion.x + UI_MAP.BorderRegion.width));
		const int bottom = (std::min)(UI_MAP.ViewRegion.y + UI_MAP.ViewRegion.height + static_cast<int>(UI_MAP.GridSize.iY),
			static_cast<int>(UI_MAP.BorderRegion.y + UI_MAP.BorderRegion.height));
		ColorFillVideoSurfaceArea(FRAME_BUFFER, left, top, right, bottom, black);
		const Pictures& pictures = Loaded();
		UINT16 frame = 0;
		int x = 0, y = 0;
		PlaceOf(frame, x, y);
		if (pictures.have[level - 1u])
			Drawn.picture = BltVideoObjectFromIndex(FRAME_BUFFER, pictures.levels[level - 1u], frame,
				UI_MAP.ViewRegion.x + x, UI_MAP.ViewRegion.y + y, VO_BLT_SRCTRANSPARENCY, nullptr) != FALSE;
		for (std::size_t sector = 0; sector < CoopSession::CoopMapDetailsSectors; ++sector)
		{
			if (known && known->at(level, sector)) { ++Drawn.shown; continue; }
			// HideExistenceOfUndergroundMapSector.
			INT16 atX = 0, atY = 0;
			GetScreenXYFromMapXY(static_cast<INT16>(sector % 16 + 1), static_cast<INT16>(sector / 16 + 1), &atX, &atY);
			ColorFillVideoSurfaceArea(FRAME_BUFFER, atX + 1, atY, atX + UI_MAP.GridSize.iX, atY + UI_MAP.GridSize.iY - 1, black);
		}
	}
	catch (...) {}
}

void DrawCoopClientMapLevelItems(std::uint8_t level, const CoopSession::CoopMapDetails* known) noexcept
{
	if (!known) return;
	const INT32 font = iResolution <= _800x600 ? MAP_FONT : FONT14ARIAL;
	ClipBlitsToMapViewRegion();
	SetFontDestBuffer(FRAME_BUFFER, MapScreenRect.iLeft + 2, MapScreenRect.iTop, MapScreenRect.iRight, MapScreenRect.iBottom, FALSE);
	SetFont(font);
	SetFontForeground(FONT_MCOLOR_LTGREEN);
	SetFontBackground(FONT_MCOLOR_BLACK);
	for (const auto& sector : known->below)
	{
		if (sector.level != level || !sector.items) continue;
		const int x = UI_MAP.ViewRegion.x + (sector.sector % 16 + 1) * UI_MAP.GridSize.iX;
		const int y = UI_MAP.ViewRegion.y + (sector.sector / 16 + 1) * UI_MAP.GridSize.iY;
		CHAR16 number[10] = {};
		(std::swprintf)(number, 10, L"%u", static_cast<unsigned>(sector.items));
		INT16 left = 0, top = 0;
		FindFontCenterCoordinates(static_cast<INT16>(x), static_cast<INT16>(y), static_cast<INT16>(UI_MAP.GridSize.iX),
			static_cast<INT16>(UI_MAP.GridSize.iY), number, font, &left, &top);
		mprintf(left, top, L"%s", number);
		++Drawn.items;
	}
	RestoreClipRegionToFullScreen();
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
}

void DrawCoopClientMapLevelName(std::uint8_t level, const wchar_t* word) noexcept
{
	if (!level || !word) return;
	SetFontDestBuffer(FRAME_BUFFER, UI_MAP.ViewRegion.x, UI_MAP.ViewRegion.y,
		UI_MAP.ViewRegion.x + UI_MAP.ViewRegion.width + UI_MAP.GridSize.iX,
		UI_MAP.ViewRegion.y + UI_MAP.ViewRegion.height + 7, FALSE);
	SetFont(MAP_FONT);
	SetFontForeground(IndexColour);
	SetFontBackground(FONT_BLACK);
	CHAR16 text[32] = {};
	sgp_swprintf(text, 32, L"%s %d", word, static_cast<int>(level));
	mprintf(UI_MAP.LevelString.iX, UI_MAP.LevelString.iY, L"%s", text);
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
}

void RenderCoopClientMapLevelBox(std::uint8_t level, const wchar_t* help, std::int32_t mouseX, std::int32_t mouseY) noexcept
{
	if (!level) Drawn = {};
	Drawn.box = false;
	if (level > CoopMapDeepestLevel) return;
	try
	{
		// DisplayCurrentLevelMarker.
		const Pictures& pictures = Loaded();
		if (pictures.haveMarker)
			Drawn.box = BltVideoObjectFromIndex(FRAME_BUFFER, pictures.marker, 0, UI_MAP.LevelMarkerArea.x + 1,
				UI_MAP.LevelMarkerArea.y + UI_MAP.LevelMarkerArea.height * level, VO_BLT_SRCTRANSPARENCY, nullptr) != FALSE;
		const std::int32_t over = CoopClientMapLevelAt(mouseX, mouseY);
		if (over < 0 || !help) return;
		CHAR16 text[64] = {};
		sgp_swprintf(text, 64, L"%s %d", help, static_cast<int>(over + 1));
		WantCoopClientHelp(text, UI_MAP.LevelMarkerArea.x, UI_MAP.LevelMarkerArea.y + UI_MAP.LevelMarkerArea.height * over);
	}
	catch (...) {}
}

std::int32_t CoopClientMapLevelAt(std::int32_t x, std::int32_t y) noexcept
{
	// CreateMouseRegionsForLevelMarkers.
	const std::int32_t left = UI_MAP.LevelMarkerArea.x, top = UI_MAP.LevelMarkerArea.y;
	const std::int32_t height = UI_MAP.LevelMarkerArea.height;
	if (height <= 0 || x < left || x >= left + UI_MAP.LevelMarkerArea.width || y < top ||
		y >= top + height * (CoopMapDeepestLevel + 1)) return -1;
	return (y - top) / height;
}

const CoopClientMapLevelsDrawn& GetCoopClientMapLevelsDrawn() noexcept { return Drawn; }
