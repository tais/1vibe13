#include "FullEngineCoopClientStrategicMap.h"

#include "CoopClientMapColours.h"

#include "FullEngineCoopClientMapSquadBoxes.h"
#include "FullEngineCoopClientMapMilitiaBoxes.h"

#include "Campaign Types.h"
#include "Font Control.h"
#include "Font.h"
#include "Map Screen Interface Border.h"
#include "Map Screen Interface Map.h"
#include "MercTextBox.h"
#include "Overhead Types.h"
#include "Strategic Movement.h"
#include "Strategic Path Types.h"
#include "Strategic Pathing.h"
#include "StrategicPathQuery.h"
#include "TextCatalog.h"
#include "Utilities.h"
#include "himage.h"
#include "language.hpp"
#include "local.h"
#include "mapscreen.h"
#include "line.h"
#include "strategic.h"
#include "strategicmap.h"
#include "Strategic Town Loyalty.h"
#include "Vehicles.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "vsurface.h"
#include "video.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <string>

extern UILayout_Map UI_MAP;
extern UINT32 guiMapBorder;
// Stock's militia sheet (Map Screen Interface Map.cpp), not in a header.
extern UINT32 guiMilitia;
extern BOOLEAN InitStrategicMovementCosts();
extern BOOLEAN fShowMapInventoryPool;
extern BOOLEAN fPlotForHelicopter;
// Stock map screen helpers (mapscreen.cpp), not in its header.
BOOLEAN GetMapXY(INT16 sX, INT16 sY, INT16* psMapWorldX, INT16* psMapWorldY);
void RenderMapHighlight(INT16 sMapX, INT16 sMapY, PIXEL usLineColor, BOOLEAN fStationary);
// Stock's ETA text helpers (mapscreen.cpp). Not SetHourAlternate: it also
// registers a one-frame dirty rect (gprintfdirty) that the client's frame
// never restores, so stock's background-rect table would fill up.
void SetClockMin(STR16 pStringA, ...);
void SetClockHour(STR16 pStringA, ...);
void SetDayAlternate(STR16 pStringA, ...);

namespace
{
using Sector = FullEngineCoopClientMapPlot::Sector;

enum class Load : std::uint8_t { NotTried, Ready, Failed };
Load MapLoad = Load::NotTried;

// Stock's resolution tiers for the map pictures (MapScreenHandle's first entry).
bool LargeMap() noexcept { return isWidescreenUI() || iResolution >= _1024x768; }
bool MediumMap() noexcept { return !LargeMap() && iResolution >= _800x600; }

bool LoadObject(const char* file, UINT32& handle) noexcept
{
	VOBJECT_DESC desc{};
	desc.fCreateFlags = VOBJECT_CREATE_FROMFILE;
	FilenameForBPP(const_cast<STR>(file), desc.ImageFile);
	return AddVideoObject(&desc, &handle) != FALSE;
}

// Stock's militia boxes (M1b): the sheet LoadMilitiaPopUpBox loads, by tier,
// without its three popup pictures, which the client never draws. Not part
// of the map's own pictures: stock's map works without it (MapScreenHandle
// ignores LoadMilitiaPopUpBox's result), so a missing sheet only leaves the
// militia boxes out.
bool LoadMilitiaSheet() noexcept
{
	return LoadObject(LargeMap() ? "INTERFACE\\Militia_1024x768.sti" : MediumMap() ? "INTERFACE\\Militia_800x600.sti"
		: "INTERFACE\\Militia.sti", guiMilitia);
}

bool LoadMap()
{
	VSURFACE_DESC surface{};
	surface.fCreateFlags = VSURFACE_CREATE_FROMFILE | VSURFACE_SYSTEM_MEM_USAGE;
	std::strcpy(surface.ImageFile, isWidescreenUI() ? "INTERFACE\\b_map_1280x720.pcx"
		: iResolution < _800x600 ? "INTERFACE\\b_map.pcx"
		: iResolution < _1024x768 ? "INTERFACE\\b_map_800x600.pcx" : "INTERFACE\\b_map_1024x768.pcx");
	initMapViewAndBorderCoordinates();
	// The route preview runs stock's path search on the client: it needs the
	// static sector-edge costs (TableData MovementCosts), as a new campaign loads them.
	return InitStrategicMovementCosts() != FALSE && LoadMapBorderGraphics() != FALSE &&
		AddVideoSurface(&surface, &guiBIGMAP) != FALSE &&
		LoadObject("INTERFACE\\mapcursr.sti", guiMAPCURSORS) &&
		LoadObject(LargeMap() ? "INTERFACE\\boxes_1024x768.sti" : MediumMap() ? "INTERFACE\\boxes_800x600.sti"
			: "INTERFACE\\boxes.sti", guiCHARICONS) &&
		LoadObject(LargeMap() ? "INTERFACE\\merc_between_sector_icons_1024.sti"
			: MediumMap() ? "INTERFACE\\merc_between_sector_icons_800.sti"
			: "INTERFACE\\merc_between_sector_icons_640.sti", guiCHARBETWEENSECTORICONS) &&
		// Stock's ETA box (map E1), which only MapScreenHandle loads.
		LoadObject("INTERFACE\\eta_pop_up.sti", guiMapBorderEtaPopUp);
}

// DrawMap's map rectangle (Map Screen Interface Map.cpp), which stock's map
// clipping (ClipBlitsToMapViewRegion) uses.
void SetMapScreenRect() noexcept
{
	MapScreenRect.iLeft = UI_MAP.ViewRegion.x + UI_MAP.GridSize.iX - 2;
	MapScreenRect.iTop = UI_MAP.ViewRegion.y + UI_MAP.GridSize.iY - 1;
	MapScreenRect.iRight = UI_MAP.ViewRegion.x + UI_MAP.ViewRegion.width - 1 + UI_MAP.GridSize.iX;
	MapScreenRect.iBottom = UI_MAP.ViewRegion.y + UI_MAP.ViewRegion.height - 10 + UI_MAP.GridSize.iY;
}

// DrawMap's half-size blit of the surface map, into the frame buffer.
void DrawMapPicture() noexcept
{
	HVSURFACE source = nullptr;
	if (!GetVideoSurface(&source, guiBIGMAP) || source == nullptr) return;
	UINT32 destinationPitch = 0, sourcePitch = 0;
	PIXEL* destination = reinterpret_cast<PIXEL*>(LockVideoSurface(FRAME_BUFFER, &destinationPitch));
	UINT8* pixels = LockVideoSurface(guiBIGMAP, &sourcePitch);
	if (destination != nullptr && pixels != nullptr)
		Blt8BPPDataTo16BPPBufferHalf(destination, destinationPitch, source, pixels, sourcePitch,
			UI_MAP.ViewRegion.x + 1, UI_MAP.ViewRegion.y);
	UnLockVideoSurface(guiBIGMAP);
	UnLockVideoSurface(FRAME_BUFFER);
}

static_assert(FullEngineCoopClientMapSquadBoxes::HelicopterType == HELICOPTER,
	"the squad boxes leave out stock's helicopter by its vehicle type");

// Stock's DrawMapBoxIcon (Map Screen Interface Map.cpp) into the frame buffer:
// the client never touches the save buffer its tactical view restores from.
void DrawSquadBox(HVOBJECT icons, UINT16 frame, Sector sector, unsigned position) noexcept
{
	constexpr unsigned perLine = 6, rows = 5;   // MERC_ICONS_PER_LINE, ROWS_PER_SECTOR
	if (position >= perLine * rows) return;
	const int size = LargeMap() ? 6 : MediumMap() ? 4 : 3;
	const int x = UI_MAP.ViewRegion.x + sector.x * UI_MAP.GridSize.iX + 2 + size * static_cast<int>(position % perLine);
	const int y = UI_MAP.ViewRegion.y + sector.y * UI_MAP.GridSize.iY + 1 + size * static_cast<int>(position / perLine);
	BltVideoObject(FRAME_BUFFER, icons, frame, x, y, VO_BLT_SRCTRANSPARENCY, nullptr);
}

// Each sector's box counts, kept out of the stack, and the places they take.
FullEngineCoopClientMapSquadBoxes::Map SquadBoxes{};
FullEngineCoopClientMapPlaces Places{};

// Stock's people-in-motion icon (ShowPeopleInMotion): the arrow for the
// direction of travel, on the edge the squad is crossing.
void DrawMovingSquad(HVOBJECT icons, const CoopSession::CoopCampaignGroup& group) noexcept
{
	const Sector from{group.x, group.y}, to{group.nextX, group.nextY};
	if (!from.valid() || !to.valid() || from == to) return;
	const UINT16 frame = to.y < from.y ? 0 : to.x > from.x ? 1 : to.y > from.y ? 2 : 3;   // N, E, S, W
	if (icons == nullptr || icons->pETRLEObject == nullptr || frame >= icons->usNumberOfObjects) return;
	INT16 fromX = 0, fromY = 0, toX = 0, toY = 0;
	GetScreenXYFromMapXY(from.x, from.y, &fromX, &fromY);
	GetScreenXYFromMapXY(to.x, to.y, &toX, &toY);
	const int x = (fromX + toX + UI_MAP.GridSize.iX) / 2 - icons->pETRLEObject[frame].usWidth / 2;
	const int y = (fromY + toY + UI_MAP.GridSize.iY) / 2 - icons->pETRLEObject[frame].usHeight / 2;
	BltVideoObject(FRAME_BUFFER, icons, frame, x, y, VO_BLT_SRCTRANSPARENCY, nullptr);
}

// Stock's route arrows (TracePathRoute) for a chain of sectors.
void DrawRoute(const std::uint32_t* indices, std::size_t count) noexcept
{
	if (count < 2) return;
	std::array<PathSt, 257> nodes{};
	if (count > nodes.size()) return;
	for (std::size_t index = 0; index < count; ++index)
	{
		nodes[index].uiSectorId = indices[index];
		nodes[index].fSpeed = NORMAL_MVT;
		nodes[index].pPrev = index ? &nodes[index - 1] : nullptr;
		nodes[index].pNext = index + 1 < count ? &nodes[index + 1] : nullptr;
	}
	TracePathRoute(FALSE, TRUE, nodes.data());
}

// Stock's town layer under the Towns filter, into the frame buffer:
// BlitTownGridMarkers' grey lines on a shown town's edges toward a sector of
// another name, then ShowTownText's names (DrawTownLabels: centred on the
// town's point, in stock's map font for the resolution) and below each its
// loyalty from the server's record, red while it is too low to train militia
// there. Which towns the team has found is the record's word; until it is here,
// the data files'. Returns the names drawn.
std::uint32_t DrawTowns(const wchar_t* const* names, std::size_t count, const FullEngineCoopClientMapKnowledgeView& country,
	std::uint32_t& loyalties) noexcept
{
	loyalties = 0;
	const auto shown = [&country](INT32 town) {
		return country.known() ? country.knowledge->towns[static_cast<std::size_t>(town)].known : gfHiddenTown[town] == TRUE;
	};
	UINT32 pitch = 0;
	UINT8* const buffer = LockVideoSurface(FRAME_BUFFER, &pitch);
	if (buffer != nullptr)
	{
		const PIXEL grey = Get16BPPColor(FROMRGB(100, 100, 100));
		ClipBlitsToMapViewRegionForRectangleAndABit(pitch);
		for (INT32 index = 0; pTownNamesList[index] != 0; ++index)
		{
			const INT32 town = pTownNamesList[index], location = pTownLocationsList[index];
			if (town <= 0 || town >= MAX_TOWNS || !shown(town) || location <= MAP_WORLD_X ||
				location + MAP_WORLD_X >= MAP_WORLD_X * MAP_WORLD_Y)
				continue;
			INT16 x = 0, y = 0;
			GetScreenXYFromMapXY(static_cast<INT16>(location % MAP_WORLD_X), static_cast<INT16>(location / MAP_WORLD_X), &x, &y);
			const int width = UI_MAP.GridSize.iX - 1, height = UI_MAP.GridSize.iY;
			x += 2;
			const auto other = [location](INT32 neighbour) {
				return StrategicMap[neighbour].bNameId != StrategicMap[location].bNameId;
			};
			if (other(location - MAP_WORLD_X)) LineDraw(TRUE, x - 1, y - 1, x + width - 1, y - 1, grey, buffer);
			if (other(location + MAP_WORLD_X))
				LineDraw(TRUE, x - 1, y + height - 1, x + width - 1, y + height - 1, grey, buffer);
			if (other(location - 1)) LineDraw(TRUE, x - 2, y - 1, x - 2, y + height - 1, grey, buffer);
			if (other(location + 1)) LineDraw(TRUE, x + width - 1, y - 1, x + width - 1, y + height - 1, grey, buffer);
		}
		RestoreClipRegionToFullScreenForRectangle(pitch);
		UnLockVideoSurface(FRAME_BUFFER);
	}
	if (names == nullptr) return 0;
	const INT32 font = iResolution <= _800x600 ? MAP_FONT : FONT14ARIAL;
	std::uint32_t drawn = 0;
	SetFontDestBuffer(FRAME_BUFFER, MapScreenRect.iLeft + 2, MapScreenRect.iTop, MapScreenRect.iRight,
		MapScreenRect.iBottom, FALSE);
	ClipBlitsToMapViewRegion();
	SetFont(font);
	SetFontBackground(FONT_MCOLOR_BLACK);
	for (INT8 town = FIRST_TOWN; town < NUM_TOWNS; ++town)
	{
		if (!shown(town) || static_cast<std::size_t>(town) >= count || names[town] == nullptr ||
			names[town][0] == L'\0')
			continue;
		const int x = UI_MAP.ViewRegion.x + UI_MAP.GridSize.iX + (pTownPoints[town].x * UI_MAP.GridSize.iX) / 10;
		const int y = UI_MAP.ViewRegion.y + UI_MAP.GridSize.iY + (pTownPoints[town].y * UI_MAP.GridSize.iY) / 10 + 1;
		if (x > UI_MAP.ViewRegion.x + UI_MAP.ViewRegion.width || x < UI_MAP.ViewRegion.x || y < UI_MAP.ViewRegion.y ||
			y > UI_MAP.ViewRegion.y + UI_MAP.ViewRegion.height)
			continue;
		CHAR16 name[64];
		std::wcsncpy(name, names[town], 63);
		name[63] = L'\0';
		const auto* const facts = country.known() ? &country.knowledge->towns[static_cast<std::size_t>(town)] : nullptr;
		SetFontForeground(facts != nullptr && facts->loyaltyTooLow ? FONT_MCOLOR_RED : FONT_MCOLOR_LTGREEN);
		// The name as an argument, not as the format.
		const int left = x - StringPixLength(name, font) / 2;
		mprintf(static_cast<INT16>(left), static_cast<INT16>(y), L"%s", name);
		++drawn;
		if (facts == nullptr || !facts->loyaltyShown || country.texts.loyalty == nullptr) continue;
		// DrawTownLabels: the loyalty centred under the name, kept off the left edge.
		CHAR16 loyalty[64];
		(std::swprintf)(loyalty, 64, g_lang == i18n::Lang::zh ? L"%u\uff05 %ls" : L"%u%% %ls",
			static_cast<unsigned>(facts->loyalty), country.texts.loyalty);
		const int below = left + (StringPixLength(name, font) - StringPixLength(loyalty, font)) / 2;
		mprintf(static_cast<INT16>((std::max)(below, static_cast<int>(UI_MAP.ViewRegion.x) + 23)),
			static_cast<INT16>(y + GetFontHeight(font)), L"%s", loyalty);
		++loyalties;
	}
	RestoreClipRegionToFullScreen();
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	return drawn;
}

// Routes cost a stock path search each: keep the last few.
struct CachedRoute
{
	Sector from, to;
	FullEngineCoopClientMapRoute route;
	bool found = false;
};
std::array<CachedRoute, 8> RouteCache{};
std::size_t RouteCacheNext = 0;
FullEngineCoopClientMapDrawn Drawn;
bool MilitiaSheet = false;

// Stock's DrawTownMilitiaForcesOnMap (M1b) into the frame buffer: per surface
// sector the server's counts in stock's militia boxes, clipped as stock clips
// them. Without the sheet nothing is drawn.
void DrawMilitia(const CoopSession::CoopCampaignMap& map) noexcept
{
	HVOBJECT boxes = nullptr;
	if (!MilitiaSheet || !GetVideoObject(&boxes, guiMilitia) || boxes == nullptr) return;
	using Militia = FullEngineCoopClientMapMilitiaBoxes;
	ClipBlitsToMapViewRegion();
	for (std::uint8_t x = 1; x <= 16; ++x)
		for (std::uint8_t y = 1; y <= 16; ++y)
		{
			const std::size_t sector = CoopSession::CoopCampaignMapSector(x, y);
			Militia::Frames frames{};
			const std::size_t count = Militia::frames(map.militia[sector], frames);
			for (std::size_t place = 0; place < count; ++place)
			{
				DrawSquadBox(boxes, frames[place], {x, y}, static_cast<unsigned>(place));
				++Drawn.militiaBoxes;
				++Drawn.militiaKinds[static_cast<std::size_t>(Militia::rankOf(frames[place]))];
			}
			Drawn.militiaPlaces[sector] = static_cast<std::uint8_t>(count);
		}
	RestoreClipRegionToFullScreen();
}
// The prompt's prepared popup box and its text, and stock's overlay state:
// whether it shows, where it appeared, and the destination and time it was
// last started for.
INT32 PromptBox = -1;
std::wstring PromptText;
UINT16 PromptWidth = 0, PromptHeight = 0;
bool PromptShown = false;
std::int32_t PromptX = 0, PromptY = 0;
FullEngineCoopClientMapPlot::Sector PromptFor;
std::uint64_t PromptStarted = 0;

// The map note's prepared popup box and text (M1b), and stock's overlay
// state: whether it shows, whether it has its place and where, and its time:
// the milliseconds counted so far, the clock at the last count and whether
// the player's pause stood then.
INT32 NoteBox = -1;
std::wstring NoteText;
UINT16 NoteWidth = 0, NoteHeight = 0;
bool NoteShown = false, NotePlaced = false, NotePaused = false;
std::int32_t NoteX = 0, NoteY = 0;
std::uint64_t NoteElapsed = 0, NoteClock = 0;

// Stock's "Game Paused" box (S5c), prepared once while it shows.
INT32 PausedBox = -1;
UINT16 PausedWidth = 0, PausedHeight = 0;

void RemovePaused() noexcept
{
	if (PausedBox != -1) RemoveMercPopupBoxFromIndex(static_cast<UINT32>(PausedBox));
	PausedBox = -1;
	Drawn.paused = false;
}

void RemoveNote() noexcept
{
	if (NoteBox != -1) RemoveMercPopupBoxFromIndex(static_cast<UINT32>(NoteBox));
	NoteBox = -1;
	NoteText.clear();
	NoteShown = NotePlaced = false;
	Drawn.note = false;
}

// CalcUIMessageDuration: 1000 ms and 50 ms per character.
std::uint64_t NoteDuration() noexcept
{
	return 1000 + 50 * static_cast<std::uint64_t>(NoteText.size());
}

// The note's time counted up to `nowMs`: it stands still while the player's pause stands.
std::uint64_t NoteTime(std::uint64_t nowMs) noexcept
{
	return NoteElapsed + (NotePaused || nowMs < NoteClock ? 0 : nowMs - NoteClock);
}

void RemovePrompt() noexcept
{
	if (PromptBox != -1) RemoveMercPopupBoxFromIndex(static_cast<UINT32>(PromptBox));
	PromptBox = -1;
	PromptText.clear();
	PromptShown = false;
	PromptFor = {};
	Drawn.prompt = false;
}

// Stock's ETA box while a route is plotted (map E1; MapScreenHandle calls
// RenderMapBorderEtaPopUp, then DisplayGroundEta): stock's picture, then
// DisplayGroundEta's text in its font and colours with the server's minutes:
// "ETA:", then hours and minutes under a day, else days and hours, with
// stock's helpers. The day form's hours are SetHourAlternate's text drawn at
// its place here (see the declarations above).
void DrawEta(std::uint32_t minutes) noexcept
{
	Drawn.etaShown = false;
	// Stock draws no box over the sector inventory, and the helicopter's
	// distances instead; the client opens neither.
	if (fShowMapInventoryPool || fPlotForHelicopter) return;
	RenderMapBorderEtaPopUp();
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	SetFont(ETA_FONT);
	SetFontForeground(FONT_LTGREEN);
	SetFontBackground(FONT_BLACK);
	const auto label = i18n::GetCompiledTextPack().text(i18n::TextTableKey::Eta, 0);
	CHAR16 text[32];
	const std::size_t length = (std::min)(label.size(), std::size_t(31));
	std::copy(label.data(), label.data() + length, text);
	text[length] = L'\0';
	mprintf(UI_MAP.ETA.Clock_X, UI_MAP.ETA.Start_Y, L"%s", text);
	CHAR16 number[] = L"%d";
	if (minutes / (60 * 24) < 1)
	{
		SetClockMin(number, static_cast<int>(minutes % 60));
		SetClockHour(number, static_cast<int>(minutes / 60));
	}
	else
	{
		// SetHourAlternate: a one-digit number after a space, then the hour letter.
		const unsigned hours = (minutes / 60) % 24;
		CHAR16 hour[5] = {L' ', static_cast<CHAR16>(L'0' + hours % 10), L' ', L' ', L'\0'};
		if (hours >= 10) hour[0] = static_cast<CHAR16>(L'0' + hours / 10);
		hour[2] = i18n::GetCompiledTextPack().text(i18n::TextTableKey::TimeUnits, 0)[0];
		mprintf(UI_MAP.ETA.Min_X - 5, UI_MAP.ETA.Start_Y, L"%s", hour);
		SetDayAlternate(number, static_cast<int>(minutes / (60 * 24)));
	}
	// The frame and place RenderMapBorderEtaPopUp blits.
	const UINT16 frame = iResolution >= _640x480 && iResolution < _800x600 ? 0 : iResolution < _1024x768 ? 1 : 2;
	Drawn.etaShown = true;
	Drawn.etaMinutes = minutes;
	Drawn.etaFrame = frame;
	Drawn.etaX = UI_MAP.ETA.Clock_X - 10;
	Drawn.etaY = UI_MAP.ETA.Start_Y - 7;
	Drawn.etaWidth = Drawn.etaHeight = 0;
	HVOBJECT picture = nullptr;
	if (GetVideoObject(&picture, guiMapBorderEtaPopUp) && picture != nullptr && picture->pETRLEObject != nullptr &&
		frame < picture->usNumberOfObjects)
	{
		Drawn.etaWidth = picture->pETRLEObject[frame].usWidth;
		Drawn.etaHeight = picture->pETRLEObject[frame].usHeight;
	}
}
}

bool FullEngineCoopClientStrategicMapReady() noexcept
{
	if (MapLoad == Load::NotTried)
	{
		MapLoad = Load::Failed;
		try
		{
			if (LoadMap()) MapLoad = Load::Ready;
		}
		catch (...) {}
		if (MapLoad != Load::Ready)
		{
			std::fputs("[co-op client] the stock strategic map could not be loaded; the map phase stays text-only\n", stderr);
			std::fflush(stderr);
		}
		// The militia sheet loads once, after the map's own pictures (M1b).
		else if (!LoadMilitiaSheet())
		{
			std::fputs("[co-op client] stock's militia sheet could not be loaded; the map draws no militia boxes\n", stderr);
			std::fflush(stderr);
		}
		else MilitiaSheet = true;
		// So do the pictures and palettes of what the team knows.
		if (MapLoad == Load::Ready)
		{
			LoadFullEngineCoopClientMapKnowledgePictures(LargeMap(), MediumMap());
			LoadCoopClientMapLevels();
			LoadCoopClientMapColours();
		}
	}
	return MapLoad == Load::Ready;
}

bool FullEngineCoopClientMapFrame(std::int32_t& left, std::int32_t& right, std::int32_t& bottom) noexcept
{
	if (MapLoad != Load::Ready) return false;
	left = UI_MAP.BorderRegion.x;
	right = UI_MAP.BorderRegion.x + UI_MAP.BorderRegion.width;
	bottom = UI_MAP.BorderRegion.y + UI_MAP.BorderRegion.height;
	return true;
}

void RenderFullEngineCoopClientMapPrompt(const wchar_t* text, FullEngineCoopClientMapPlot::Sector destination,
	std::uint64_t nowMs) noexcept
{
	if (text == nullptr || MapLoad != Load::Ready)
	{
		RemovePrompt();
		return;
	}
	if (PromptBox == -1 || PromptText != text)
	{
		RemovePrompt();
		CHAR16 message[512];
		const std::size_t length = std::min(std::wcslen(text), std::size_t(511));
		std::copy(text, text + length, message);
		message[length] = L'\0';
		// As BeginMapUIMessage prepares it.
		SetPrepareMercPopupFlags(MERC_POPUP_PREPARE_FLAGS_TRANS_BACK | MERC_POPUP_PREPARE_FLAGS_MARGINS);
		PromptBox = PrepareMercPopupBox(-1, BASIC_MERC_POPUP_BACKGROUND, BASIC_MERC_POPUP_BORDER, message, 200, 10, 0, 0,
			&PromptWidth, &PromptHeight);
		if (PromptBox == -1) return;
		PromptText = text;
	}
	// Each new destination is stock's next BeginMapUIMessage: it restarts the
	// time, and places the overlay only if none shows (MSG_MAP_UI_POSITION_LOWER
	// for rows A-G, UPPER otherwise).
	if (destination.x != PromptFor.x || destination.y != PromptFor.y)
	{
		PromptFor = destination;
		PromptStarted = nowMs;
		if (!PromptShown)
		{
			PromptShown = true;
			PromptX = 20 + UI_MAP.ViewRegion.x + (UI_MAP.ViewRegion.width - PromptWidth) / 2;
			PromptY = UI_MAP.ViewRegion.y + (UI_MAP.ViewRegion.height - PromptHeight) / 2 +
				(destination.y < 8 ? 100 : -100);
		}
	}
	// MonitorMapUIMessage: gone after CalcUIMessageDuration, even while confirming.
	if (PromptShown && nowMs - PromptStarted > 1000 + 50 * static_cast<std::uint64_t>(PromptText.size()))
		PromptShown = false;
	if (!PromptShown)
	{
		Drawn.prompt = false;
		return;
	}
	// RenderUIMessage: shade the area first, then the see-through box.
	ShadowVideoSurfaceRect(FRAME_BUFFER, PromptX, PromptY, PromptX + PromptWidth - 2, PromptY + PromptHeight - 2);
	if (!RenderMercPopUpBoxFromIndex(PromptBox, static_cast<INT16>(PromptX), static_cast<INT16>(PromptY), FRAME_BUFFER))
	{
		// The box is gone (another screen cleared the popup boxes): prepare it again next frame.
		PromptBox = -1;
		PromptText.clear();
		PromptShown = false;
		PromptFor = {};
		Drawn.prompt = false;
		return;
	}
	Drawn.prompt = true;
	Drawn.promptX = PromptX;
	Drawn.promptY = PromptY;
}

void BeginFullEngineCoopClientMapNote(const wchar_t* text, std::uint64_t nowMs) noexcept
{
	if (text == nullptr || *text == L'\0' || MapLoad != Load::Ready) return;
	const std::wstring next(text, (std::min)(std::wcslen(text), std::size_t(511)));
	// BeginMapUIMessage prepares the box again with the new text; the overlay
	// keeps its place while one shows.
	if (NoteBox != -1 && next != NoteText)
	{
		RemoveMercPopupBoxFromIndex(static_cast<UINT32>(NoteBox));
		NoteBox = -1;
	}
	if (!NoteShown) NotePlaced = false;
	NoteText = next;
	// Stock restarts the time (guiUIMessageTime, guiUIMessageTimeDelay).
	NoteElapsed = 0;
	NoteClock = nowMs;
	NoteShown = true;
	Drawn.noteEnd = FullEngineCoopClientMapNoteEnd::None;
}

void EndFullEngineCoopClientMapNote(FullEngineCoopClientMapNoteEnd why) noexcept
{
	if (NoteShown) Drawn.noteEnd = why;
	RemoveNote();
}

bool FullEngineCoopClientMapNoteShown(std::uint64_t nowMs) noexcept
{
	return NoteShown && NoteTime(nowMs) <= NoteDuration();
}

void UpdateFullEngineCoopClientMapNote(bool mapShown, bool paused, std::uint64_t nowMs) noexcept
{
	if (!mapShown || MapLoad != Load::Ready)
	{
		EndFullEngineCoopClientMapNote(FullEngineCoopClientMapNoteEnd::Hidden);
		return;
	}
	NoteElapsed = NoteShown ? NoteTime(nowMs) : 0;
	NoteClock = nowMs;
	NotePaused = paused;
	// MonitorMapUIMessage: gone after CalcUIMessageDuration.
	if (NoteShown && NoteElapsed > NoteDuration()) EndFullEngineCoopClientMapNote(FullEngineCoopClientMapNoteEnd::Timeout);
}

void RenderFullEngineCoopClientMapNote() noexcept
{
	if (!NoteShown || MapLoad != Load::Ready)
	{
		Drawn.note = false;
		return;
	}
	if (NoteBox == -1)
	{
		CHAR16 message[512];
		const std::size_t length = (std::min)(NoteText.size(), std::size_t(511));
		std::copy(NoteText.begin(), NoteText.begin() + static_cast<std::ptrdiff_t>(length), message);
		message[length] = L'\0';
		// As BeginMapUIMessage prepares it.
		SetPrepareMercPopupFlags(MERC_POPUP_PREPARE_FLAGS_TRANS_BACK | MERC_POPUP_PREPARE_FLAGS_MARGINS);
		NoteBox = PrepareMercPopupBox(-1, BASIC_MERC_POPUP_BACKGROUND, BASIC_MERC_POPUP_BORDER, message, 200, 10, 0, 0,
			&NoteWidth, &NoteHeight);
		if (NoteBox == -1)
		{
			// No popup box free: the note waits for one, as the prompt does.
			Drawn.note = false;
			return;
		}
		// MSG_MAP_UI_POSITION_MIDDLE, set as the overlay is registered: a note
		// begun while another shows keeps its place.
		if (!NotePlaced)
		{
			NoteX = 20 + UI_MAP.ViewRegion.x + (UI_MAP.ViewRegion.width - NoteWidth) / 2;
			NoteY = UI_MAP.ViewRegion.y + (UI_MAP.ViewRegion.height - NoteHeight) / 2;
			NotePlaced = true;
		}
	}
	// RenderUIMessage: shade the area first, then the see-through box.
	ShadowVideoSurfaceRect(FRAME_BUFFER, NoteX, NoteY, NoteX + NoteWidth - 2, NoteY + NoteHeight - 2);
	if (!RenderMercPopUpBoxFromIndex(NoteBox, static_cast<INT16>(NoteX), static_cast<INT16>(NoteY), FRAME_BUFFER))
	{
		// The box is gone (another screen cleared the popup boxes): prepare it again next frame.
		NoteBox = -1;
		Drawn.note = false;
		return;
	}
	Drawn.note = true;
	Drawn.noteX = NoteX;
	Drawn.noteY = NoteY;
	Drawn.noteText = {};
	std::copy(NoteText.begin(), NoteText.begin() +
		static_cast<std::ptrdiff_t>((std::min)(NoteText.size(), Drawn.noteText.size() - 1)), Drawn.noteText.begin());
}

void RenderFullEngineCoopClientMapPaused(bool shown) noexcept
{
	if (!shown || MapLoad != Load::Ready)
	{
		RemovePaused();
		return;
	}
	if (PausedBox == -1)
	{
		// As CreateDestroyScreenMaskForPauseGame prepares it: no flags, 300 px wide.
		const auto text = i18n::GetCompiledTextPack().text(i18n::TextTableKey::PausedGame, 0);
		CHAR16 message[128];
		const std::size_t length = (std::min)(text.size(), std::size_t(127));
		std::copy(text.data(), text.data() + length, message);
		message[length] = L'\0';
		PausedBox = PrepareMercPopupBox(-1, BASIC_MERC_POPUP_BACKGROUND, BASIC_MERC_POPUP_BORDER, message, 300, 0, 0, 0,
			&PausedWidth, &PausedHeight);
		if (PausedBox == -1)
		{
			Drawn.paused = false;
			return;
		}
		Drawn.pausedText = {};
		std::copy(message, message + (std::min)(length, Drawn.pausedText.size() - 1), Drawn.pausedText.begin());
	}
	// RenderPausedGameBox: centred on the screen.
	const std::int32_t x = (SCREEN_WIDTH - static_cast<std::int32_t>(PausedWidth)) / 2;
	const std::int32_t y = (SCREEN_HEIGHT - static_cast<std::int32_t>(PausedHeight)) / 2;
	if (!RenderMercPopUpBoxFromIndex(PausedBox, static_cast<INT16>(x), static_cast<INT16>(y), FRAME_BUFFER))
	{
		// The box is gone (another screen cleared the popup boxes): prepare it again next frame.
		PausedBox = -1;
		Drawn.paused = false;
		return;
	}
	Drawn.paused = true;
	Drawn.pausedX = x;
	Drawn.pausedY = y;
	Drawn.pausedWidth = PausedWidth;
	Drawn.pausedHeight = PausedHeight;
}

const FullEngineCoopClientMapDrawn& GetFullEngineCoopClientMapDrawn() noexcept
{
	return Drawn;
}

bool FullEngineCoopClientMapSectorAt(std::int32_t x, std::int32_t y, Sector& sector) noexcept
{
	if (MapLoad != Load::Ready || x < 0 || y < 0 || x > INT16_MAX || y > INT16_MAX) return false;
	INT16 mapX = 0, mapY = 0;
	if (!GetMapXY(static_cast<INT16>(x), static_cast<INT16>(y), &mapX, &mapY)) return false;
	const Sector found{static_cast<std::uint8_t>(mapX), static_cast<std::uint8_t>(mapY)};
	if (mapX < 1 || mapX > 16 || mapY < 1 || mapY > 16 || !found.valid()) return false;
	sector = found;
	return true;
}

bool FullEngineCoopClientMapSectorCentre(Sector sector, std::int32_t& x, std::int32_t& y) noexcept
{
	if (MapLoad != Load::Ready || !sector.valid()) return false;
	INT16 left = 0, top = 0;
	GetScreenXYFromMapXY(sector.x, sector.y, &left, &top);
	x = left + UI_MAP.GridSize.iX / 2;
	y = top + UI_MAP.GridSize.iY / 2;
	Sector check;
	return FullEngineCoopClientMapSectorAt(x, y, check) && check == sector;
}

bool FullEngineCoopClientMapRouteBetween(Sector from, Sector to, FullEngineCoopClientMapRoute& route) noexcept
{
	if (MapLoad != Load::Ready || !from.valid() || !to.valid() || from == to) return false;
	for (const auto& cached : RouteCache)
		if (cached.from == from && cached.to == to)
		{
			if (cached.found) route = cached.route;
			return cached.found;
		}
	CachedRoute entry;
	entry.from = from;
	entry.to = to;
	// A foot squad of no one in particular. The server's travel order plans
	// for the squad itself (DedicatedCoopTravel.cpp): encumbrance and traits
	// scale its non-town edges, so this is the route's likely shape only.
	GROUP group{};
	group.ubGroupID = 1;
	group.usGroupTeam = OUR_TEAM;
	group.ubTransportationMask = FOOT;
	group.ubSectorX = from.x;
	group.ubSectorY = from.y;
	StrategicPathDirections path;
	if (QueryStrategicPathWithoutUi(group, to.x, to.y, path))
	{
		entry.route.count = FullEngineCoopClientRouteIndices(from, path.directions.data(), path.count,
			entry.route.indices.data(), entry.route.indices.size());
		entry.found = entry.route.count > 1;
	}
	RouteCache[RouteCacheNext] = entry;
	RouteCacheNext = (RouteCacheNext + 1) % RouteCache.size();
	if (entry.found) route = entry.route;
	return entry.found;
}

void RenderFullEngineCoopClientStrategicMap(const CoopSession::CoopCampaignGroups* groups,
	const FullEngineCoopClientMapPlot& plot, Sector hovered, Sector selected, bool selectedYellow,
	const FullEngineCoopClientMapLayers& given, const FullEngineCoopClientMapEta* eta) noexcept
{
	if (!FullEngineCoopClientStrategicMapReady()) return;
	// Below the ground there is nothing of the country but the mines' borders, and nobody
	// is on the road (DrawMap).
	FullEngineCoopClientMapLayers layers = given;
	const bool below = given.levels.level != 0;
	if (below)
	{
		layers.country.knowledge = nullptr;
		layers.towns = layers.militia = false;
		layers.emptied = {};
		groups = nullptr;
	}
	SetMapScreenRect();
	DrawMapPicture();
	// What the team knows of the country colours the picture itself (DrawMap).
	DrawFullEngineCoopClientMapShades(layers.country);
	if (layers.country.colour == FullEngineCoopClientMapFilters::Colour::Disease && !below) DrawCoopClientMapDisease();
	DrawCoopClientMapLevel(layers.levels);
	HVOBJECT border = nullptr, icons = nullptr, moving = nullptr;
	if (GetVideoObject(&border, guiMapBorder) && border != nullptr)
		BltVideoObject(FRAME_BUFFER, border, 0, UI_MAP.BorderRegion.x, UI_MAP.BorderRegion.y, VO_BLT_SRCTRANSPARENCY, nullptr);
	DrawCoopClientMapLevelMark(layers.levels.level);
	// Stock's sector labels, the hovered sector's lit (DrawMapIndexBigMap),
	// the selected sector's in its box's colour; while a route is plotted
	// stock shows no selected sector (RenderMapCursorsIndexesAnims).
	const bool drawSelected = selected.valid() && !plot.plotting();
	gsHighlightSectorX = hovered.valid() ? hovered.x : -1;
	gsHighlightSectorY = hovered.valid() ? hovered.y : -1;
	sSelMapX = drawSelected ? selected.x : 0;
	sSelMapY = drawSelected ? selected.y : 0;
	DrawMapIndexBigMap(selectedYellow ? TRUE : FALSE);
	// The filters' layers (S6a), in DrawMap's order: sites and mines before
	// towns, towns before teams.
	DrawFullEngineCoopClientMapSites(layers.country);
	Drawn.loyaltyLabels = 0;
	Drawn.townLabels = layers.towns ? DrawTowns(layers.townNames, layers.townNameCount, layers.country, Drawn.loyaltyLabels) : 0;
	Drawn.militiaBoxes = 0;
	Drawn.militiaKinds = {};
	Drawn.militiaPlaces = {};
	// Stock's militia boxes with Militia on (M1b), after the towns as DrawMap draws them.
	if (layers.militia && layers.campaignMap != nullptr && layers.campaignMap->available) DrawMilitia(*layers.campaignMap);
	DrawFullEngineCoopClientMapLanding(layers.country);
	if (below) DrawFullEngineCoopClientMapLanding(given.country);
	Drawn.boxes = Drawn.arrows = Drawn.routes = 0;
	Drawn.boxKinds = {};
	Places = {};
	// Stock's ShowTeamAndVehicles (F2): per sector the team's on-duty,
	// assigned and vehicle boxes in stock's colours, from the replicated team.
	using Boxes = FullEngineCoopClientMapSquadBoxes;
	if (layers.teams && layers.team != nullptr && layers.team->available && GetVideoObject(&icons, guiCHARICONS) &&
		icons != nullptr)
	{
		Boxes::count(*layers.team, layers.levels.level, SquadBoxes);
		for (std::uint8_t x = 1; x <= 16; ++x)
			for (std::uint8_t y = 1; y <= 16; ++y)
			{
				if (layers.emptied == Sector{x, y}) continue;
				Boxes::Frames frames{};
				const std::size_t count = Boxes::frames(SquadBoxes[x + Boxes::Stride * y], frames);
				Places[CoopSession::CoopCampaignMapSector(x, y)] = static_cast<std::uint8_t>(count);
				for (std::size_t place = 0; place < count; ++place)
				{
					DrawSquadBox(icons, frames[place], {x, y}, static_cast<unsigned>(place));
					++Drawn.boxes;
					++Drawn.boxKinds[static_cast<std::size_t>(Boxes::kindOf(frames[place]))];
				}
			}
	}
	// Stock's ShowPeopleInMotion: the arrows of squads between sectors.
	if (layers.teams && groups != nullptr && groups->available && GetVideoObject(&moving, guiCHARBETWEENSECTORICONS))
		for (std::size_t index = 0; index < groups->groupCount && index < groups->groups.size(); ++index)
		{
			const auto& group = groups->groups[index];
			if (group.z != 0 || !Sector{group.x, group.y}.valid() || !group.betweenSectors) continue;
			DrawMovingSquad(moving, group);
			++Drawn.arrows;
		}
	// The enemies' boxes follow the team's in their sector, or with Teams off
	// the militia's (HandleShowingOfEnemiesWithMilitiaOn).
	DrawFullEngineCoopClientMapForces(layers.country, layers.teams ? Places : Drawn.militiaPlaces);
	DrawCoopClientMapLevelTexts(layers.levels);
	if (hovered.valid()) RenderMapHighlight(hovered.x, hovered.y, Get16BPPColor(FROMRGB(255, 255, 255)), FALSE);
	// The selected sector's box over the hovered one's, as stock draws them.
	if (drawSelected)
		RenderMapHighlight(selected.x, selected.y,
			Get16BPPColor(selectedYellow ? FROMRGB(255, 255, 0) : FROMRGB(255, 255, 255)), TRUE);
	Drawn.selected = drawSelected;
	Drawn.selectedYellow = drawSelected && selectedYellow;
	Drawn.selectedX = drawSelected ? selected.x : 0;
	Drawn.selectedY = drawSelected ? selected.y : 0;
	// Stock's arrows: the travelling squads' routes (with Teams on, as their
	// boxes), then the plot.
	ClipBlitsToMapViewRegion();
	if (layers.teams && groups != nullptr && groups->available)
		for (std::size_t index = 0; index < groups->groupCount && index < groups->groups.size(); ++index)
		{
			const auto& group = groups->groups[index];
			const Sector at{group.x, group.y}, next{group.nextX, group.nextY},
				destination{group.destinationX, group.destinationY};
			// The squad whose route is plotted: the plot shows it as it will be.
			if (plot.plotting() && plot.group() == group.id) continue;
			FullEngineCoopClientMapRoute route;
			// The server's own way of the squad, with every turn the players gave it.
			const auto* const known = layers.routes != nullptr ? layers.routes->squad(group.id) : nullptr;
			if (group.z == 0 && known != nullptr && known->way.size() > 1 && known->way.size() <= route.indices.size())
			{
				for (const CoopSession::CoopRouteLeg& leg : known->way)
					route.indices[route.count++] = leg.sector.x + 18u * leg.sector.y;
				DrawRoute(route.indices.data(), route.count);
				++Drawn.routes;
				continue;
			}
			if (group.z != 0 || !at.valid() || !destination.valid() || !group.betweenSectors || !next.valid()) continue;
			route.indices[0] = at.x + 18u * at.y;
			route.count = 1;
			FullEngineCoopClientMapRoute rest;
			if (next == destination || !FullEngineCoopClientMapRouteBetween(next, destination, rest))
			{
				route.indices[1] = next.x + 18u * next.y;
				route.count = 2;
			}
			else
			{
				for (std::size_t step = 0; step < rest.count && route.count < route.indices.size(); ++step)
					route.indices[route.count++] = rest.indices[step];
			}
			DrawRoute(route.indices.data(), route.count);
			++Drawn.routes;
		}
	// The plot's route (map E1): the way it has, then from its end the server's for the
	// real squad once it has answered, else the client's estimate, to where the ETA box's
	// route ends (it stays while the mouse is off the map).
	const bool etaPlotting = eta != nullptr && eta->plotting() && plot.plotting();
	const Sector end = etaPlotting ? eta->end() : plot.routeEnd(hovered);
	FullEngineCoopClientMapRoute preview, way;
	for (std::size_t index = 0; index < plot.wayCount(); ++index)
		way.indices[way.count++] = plot.way()[index].sector.x + 18u * plot.way()[index].sector.y;
	const bool further = end.valid() && end != plot.end();
	Drawn.plotRouteFromServer = !further && way.count > 1;
	if (further)
	{
		if (etaPlotting && eta->routeKnown() && eta->routeCount() <= preview.indices.size())
		{
			for (std::size_t index = 0; index < eta->routeCount(); ++index)
				preview.indices[index] = eta->route()[index].x + 18u * eta->route()[index].y;
			preview.count = eta->routeCount();
			Drawn.plotRouteFromServer = true;
		}
		else if (!FullEngineCoopClientMapRouteBetween(plot.end(), end, preview)) preview.count = 0;
	}
	for (std::size_t index = 1; index < preview.count && way.count < way.indices.size(); ++index)
		way.indices[way.count++] = preview.indices[index];
	preview = way;
	if (preview.count > 1) DrawRoute(preview.indices.data(), preview.count);
	else preview.count = 0;
	RestoreClipRegionToFullScreen();
	DrawFullEngineCoopClientMapHelicopters(layers.country);
	if (layers.country.colour == FullEngineCoopClientMapFilters::Colour::Intel && !below) DrawCoopClientMapIntel();
	// Stock's ETA box after the paths, as MapScreenHandle draws them.
	if (etaPlotting) DrawEta(eta->minutes());
	else Drawn.etaShown = false;
	++Drawn.frames;
	Drawn.plotRoute = preview;
}
