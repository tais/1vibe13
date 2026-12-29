#include "FullEngineCoopClientMapKnowledgeLayers.h"

#include "Campaign Types.h"
#include "FileMan.h"
#include "Font Control.h"
#include "Font.h"
#include "GameSettings.h"
#include "Map Screen Interface Border.h"
#include "Map Screen Interface Map.h"
#include "Utilities.h"
#include "language.hpp"
#include "line.h"
#include "local.h"
#include "mapscreen.h"
#include "strategic.h"
#include "strategicmap.h"
#include "video.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "vsurface.h"

#include <cstdio>
#include <cwchar>

extern UILayout_Map UI_MAP;
// Stock's shaded palettes of the map picture (Map Screen Interface Map.cpp), not in a header.
extern PIXEL* pMapPalette[MAP_SHADE_MAX];

namespace
{
using View = FullEngineCoopClientMapKnowledgeView;
using Knowledge = FullEngineCoopClientMapKnowledge;
using CoopSession::CoopCampaignMapSectors;

// Pictures of the client's own, so stock's handles stay stock's.
struct Picture
{
	UINT32 handle = 0;
	bool loaded = false;
	HVOBJECT object() const noexcept
	{
		HVOBJECT found = nullptr;
		return loaded && GetVideoObject(&found, handle) ? found : nullptr;
	}
};
Picture Arrows, Sam, Mine, Bullseye, Helicopter, EnemyHelicopter, IntelSymbols;
std::array<Picture, MAX_TOWNS> TownIcons;
bool Palettes = false, Large = false, Medium = false;
FullEngineCoopClientMapKnowledgeDrawn Drawn;

void LoadPicture(const char* file, Picture& picture) noexcept
{
	VOBJECT_DESC desc{};
	desc.fCreateFlags = VOBJECT_CREATE_FROMFILE;
	FilenameForBPP(const_cast<STR>(file), desc.ImageFile);
	try { picture.loaded = AddVideoObject(&desc, &picture.handle) != FALSE; }
	catch (...) { picture.loaded = false; }
	if (picture.loaded) return;
	std::fprintf(stderr, "[co-op client] stock's %s could not be loaded; the map leaves it out\n", file);
	std::fflush(stderr);
}

bool Has(HVOBJECT object, UINT16 frame) noexcept
{
	return object != nullptr && object->pETRLEObject != nullptr && frame < object->usNumberOfObjects;
}

void Blit(HVOBJECT object, UINT16 frame, int x, int y) noexcept
{
	BltVideoObject(FRAME_BUFFER, object, frame, x, y, VO_BLT_SRCTRANSPARENCY, nullptr);
}

INT16 MapX(std::size_t sector) noexcept { return static_cast<INT16>(sector % 16 + 1); }
INT16 MapY(std::size_t sector) noexcept { return static_cast<INT16>(sector / 16 + 1); }
void Corner(std::size_t sector, int& x, int& y) noexcept
{
	INT16 left = 0, top = 0;
	GetScreenXYFromMapXY(MapX(sector), MapY(sector), &left, &top);
	x = left;
	y = top;
}

// The palette of each shade the map can have (fillMapColoursFor...). Unvisited
// and an unwatched sector on the SAM map are stock's black, which it blends
// over the picture instead.
INT32 MapShade(std::uint8_t shade) noexcept
{
	switch (shade)
	{
		case Knowledge::Unvisited:
			return gGameSettings.fOptions[TOPTION_ALT_MAP_COLOR] ? MAP_SHADE_DK_GREY : MAP_SHADE_BLACK;
		case Knowledge::Blue: return MAP_SHADE_LT_BLUE;
		case Knowledge::Yellow: return MAP_SHADE_LT_YELLOW;
		case Knowledge::Red: return MAP_SHADE_LT_RED;
		case Knowledge::ContestedVisited: return MAP_SHADE_LT_YELLOW;
		case Knowledge::Contested: return MAP_SHADE_DK_YELLOW;
		case Knowledge::OursVisited: return MAP_SHADE_LT_GREEN;
		case Knowledge::Ours: return MAP_SHADE_DK_GREEN;
		case Knowledge::TheirsVisited: return MAP_SHADE_LT_RED;
		case Knowledge::Theirs: return MAP_SHADE_DK_RED;
		default: break;
	}
	if (shade < Knowledge::Sams || shade >= Knowledge::Shades) return MAP_SHADE_MAX;
	// By the sites that cover the sector: the first is red, the second green,
	// the third blue, the fourth yellow.
	constexpr INT32 mixed[16] = {MAP_SHADE_BLACK, MAP_SHADE_MIX_RED, MAP_SHADE_MIX_GREEN, MAP_SHADE_MIX_RED_GREEN,
		MAP_SHADE_MIX_BLUE, MAP_SHADE_MIX_RED_BLUE, MAP_SHADE_MIX_GREEN_BLUE, MAP_SHADE_MIX_RED_GREEN_BLUE,
		MAP_SHADE_MIX_YELLOW, MAP_SHADE_MIX_RED_YELLOW, MAP_SHADE_MIX_GREEN_YELLOW, MAP_SHADE_MIX_RED_GREEN_YELLOW,
		MAP_SHADE_MIX_BLUE_YELLOW, MAP_SHADE_MIX_RED_BLUE_YELLOW, MAP_SHADE_MIX_GREEN_BLUE_YELLOW,
		MAP_SHADE_MIX_RED_GREEN_BLUE_YELLOW};
	return mixed[shade - Knowledge::Sams];
}

// GetMapColourForWeather: the sun is stock's dark shade, as is what nobody knows.
INT32 WeatherShade(const CoopSession::CoopWeatherMap* weather, std::size_t sector) noexcept
{
	constexpr INT32 shades[CoopSession::CoopWeatherKinds] = {MAP_SHADE_BLACK, MAP_SHADE_LT_CYAN, MAP_SHADE_LT_BLUE,
		MAP_SHADE_ORANGE, MAP_SHADE_LT_GREY};
	return weather == nullptr ? INT32(MAP_SHADE_BLACK) : shades[weather->kinds[sector]];
}

// The shades of the whole map in this frame's colours.
void MapShades(const View& view, std::array<INT32, CoopCampaignMapSectors>& shades) noexcept
{
	using Colour = FullEngineCoopClientMapFilters::Colour;
	shades.fill(MAP_SHADE_BLACK);
	if (view.colour == Colour::Intel)
	{
		if (view.intel == nullptr) return;
		for (const auto& known : view.intel->sectors)
		{
			shades[known.sector] = known.colour;
			if (known.colour != MAP_SHADE_BLACK) ++Drawn.intelColours;
		}
		return;
	}
	for (std::size_t sector = 0; sector < shades.size(); ++sector)
	{
		if (view.colour == Colour::Weather)
		{
			shades[sector] = WeatherShade(view.weather, sector);
			if (shades[sector] != MAP_SHADE_BLACK) ++Drawn.weather;
			continue;
		}
		const std::uint8_t shade = Knowledge::shade(view.knowledge->sectors[sector], view.colour);
		++Drawn.shades[shade];
		shades[sector] = MapShade(shade);
	}
}

INT32 LabelFont() noexcept { return iResolution <= _800x600 ? MAP_FONT : FONT14ARIAL; }

// The map's own text settings while it lives, and the frame's again after.
class MapText
{
public:
	MapText(INT32 font, UINT8 foreground, UINT8 background, bool overBorder = false) noexcept : font_(font)
	{
		// BlitMineText writes over the whole view region, the other labels only
		// inside the map's rectangle.
		if (overBorder)
			SetFontDestBuffer(FRAME_BUFFER, UI_MAP.ViewRegion.x, UI_MAP.ViewRegion.y,
				UI_MAP.ViewRegion.x + UI_MAP.ViewRegion.width + UI_MAP.GridSize.iX,
				UI_MAP.ViewRegion.y + UI_MAP.ViewRegion.height + 7, FALSE);
		else
			SetFontDestBuffer(FRAME_BUFFER, MapScreenRect.iLeft + 2, MapScreenRect.iTop, MapScreenRect.iRight,
				MapScreenRect.iBottom, FALSE);
		ClipBlitsToMapViewRegion();
		SetFont(font);
		SetFontForeground(foreground);
		SetFontBackground(background);
	}
	~MapText()
	{
		RestoreClipRegionToFullScreen();
		SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	}
	MapText(const MapText&) = delete;
	MapText& operator=(const MapText&) = delete;
	int width(const std::wstring& text) const noexcept
	{
		CHAR16 copy[80];
		return StringPixLength(copyOf(text, copy), font_);
	}
	void draw(int x, int y, const std::wstring& text) const noexcept
	{
		CHAR16 copy[80];
		mprintf(x, y, L"%s", copyOf(text, copy));
	}

private:
	static CHAR16* copyOf(const std::wstring& text, CHAR16 (&copy)[80]) noexcept
	{
		const std::size_t length = (std::min)(text.size(), std::size_t(79));
		std::copy(text.begin(), text.begin() + static_cast<std::ptrdiff_t>(length), copy);
		copy[length] = L'\0';
		return copy;
	}
	INT32 font_;
};

std::wstring Word(const wchar_t* text) { return text != nullptr ? std::wstring(text) : std::wstring(); }
std::wstring TownName(const View& view, std::size_t town)
{
	return view.texts.towns != nullptr && town < view.texts.townCount ? Word(view.texts.towns[town]) : std::wstring();
}

// BlitSAMGridMarkers, BlitMineGridMarkers: a sector's grey border.
template <class Each> void Borders(Each&& each) noexcept
{
	UINT32 pitch = 0;
	UINT8* const buffer = LockVideoSurface(FRAME_BUFFER, &pitch);
	if (buffer == nullptr) return;
	const PIXEL grey = Get16BPPColor(FROMRGB(100, 100, 100));
	ClipBlitsToMapViewRegionForRectangleAndABit(pitch);
	each([&](std::size_t sector) {
		int x = 0, y = 0;
		Corner(sector, x, y);
		RectangleDraw(TRUE, x, y - 1, x + UI_MAP.GridSize.iX, y + UI_MAP.GridSize.iY - 1, grey, buffer);
	});
	RestoreClipRegionToFullScreenForRectangle(pitch);
	UnLockVideoSurface(FRAME_BUFFER);
}

// ShowSAMSitesOnStrategicMap's label under a site, left out where it would
// start outside the map.
void DrawSiteName(std::size_t sector, const std::wstring& name, UINT8 colour, int below) noexcept
{
	if (name.empty()) return;
	int x = 0, y = 0;
	Corner(sector, x, y);
	const MapText text(LabelFont(), colour, FONT_MCOLOR_BLACK);
	x += 5 + UI_MAP.GridSize.iX / 2 - text.width(name) / 2;
	y += 3 + UI_MAP.GridSize.iY + below;
	if (x > UI_MAP.ViewRegion.x + UI_MAP.ViewRegion.width || x < UI_MAP.ViewRegion.x ||
		y > UI_MAP.ViewRegion.y + UI_MAP.ViewRegion.height || y < UI_MAP.ViewRegion.y) return;
	text.draw(x, y, name);
	++Drawn.siteNames;
}

// BlitMineText: the mine's name, its trouble if it has any, and what it earns
// us, one under the other and kept off the map's left edge.
void DrawMineText(const View& view, const CoopSession::CoopCampaignKnowledgeMine& mine)
{
	int middle = 0, y = 0;
	Corner(mine.sector, middle, y);
	middle += UI_MAP.GridSize.iX / 2;
	y += UI_MAP.GridSize.iY + 1;
	const MapText text(LabelFont(), FONT_LTGREEN, FONT_BLACK, true);
	const auto line = [&](const std::wstring& words) {
		if (words.empty()) return;
		const int half = text.width(words) / 2;
		const int past = UI_MAP.ViewRegion.x + 23 - (middle - half);
		if (past > 0) middle += past;
		text.draw(middle - half, y, words);
		y += GetFontHeight(LabelFont());
	};
	line(TownName(view, mine.town) + L" " + (mine.type < 255 ? Word(MineralsName[mine.type].sType) : std::wstring()));
	if (mine.empty) line(Word(view.texts.mineEmpty));
	else if (mine.shutDown) line(Word(view.texts.mineShutDown));
	else if (mine.runningOut) line(Word(view.texts.mineRunningOut));
	if (mine.ours && !mine.empty && view.texts.money != nullptr)
	{
		std::wstring money = view.texts.money(static_cast<std::int32_t>((std::min<std::uint32_t>)(mine.income, INT32_MAX)));
		if (mine.productive)
			money += L" (" + std::to_wstring(Knowledge::rate(mine)) + (g_lang == i18n::Lang::zh ? L"\uff05)" : L"%)");
		line(money);
		if (mine.mostWorkers)
			line(std::to_wstring(mine.workers) + L"/" + std::to_wstring(mine.mostWorkers) + L" workers");
	}
	++Drawn.mineTexts;
}

// DrawMapBoxIcon: one of the sector's thirty small places.
void DrawBox(HVOBJECT icons, UINT16 frame, std::size_t sector, unsigned place) noexcept
{
	const int size = Large ? 6 : Medium ? 4 : 3;
	int x = 0, y = 0;
	Corner(sector, x, y);
	Blit(icons, frame, x + 2 + size * static_cast<int>(place % Knowledge::PerLine),
		y + 1 + size * static_cast<int>(place / Knowledge::PerLine));
}

// ShowNonPlayerGroupsInMotion: the arrow over the edge the group will cross.
void DrawArrows(std::size_t sector, std::uint8_t heading, bool militia) noexcept
{
	HVOBJECT arrows = Arrows.object();
	Knowledge::Arrows frames{};
	const std::size_t count = Knowledge::arrows(heading, militia, frames);
	for (std::size_t index = 0; index < count; ++index)
	{
		const UINT16 frame = frames[index];
		if (!Has(arrows, frame)) continue;
		const int width = arrows->pETRLEObject[frame].usWidth, height = arrows->pETRLEObject[frame].usHeight;
		int x = 0, y = 0;
		Corner(sector, x, y);
		switch (frame % 4)
		{
			case 0: x += UI_MAP.GridSize.iX / 2 - width / 2; y -= height; break;
			case 1: x += UI_MAP.GridSize.iX; y += UI_MAP.GridSize.iY / 2 - height / 2; break;
			case 2: x += UI_MAP.GridSize.iX / 2 - width / 2; y += UI_MAP.GridSize.iY; break;
			default: x -= width; y += UI_MAP.GridSize.iY / 2 - height / 2; break;
		}
		if (iResolution >= _1024x768) --y;
		Blit(arrows, frame, x, y);
		++Drawn.arrows;
	}
}
}

const FullEngineCoopClientMapKnowledgeDrawn& GetFullEngineCoopClientMapKnowledgeDrawn() noexcept { return Drawn; }

void LoadFullEngineCoopClientMapKnowledgePictures(bool large, bool medium) noexcept
{
	static bool tried = false;
	if (tried) return;
	tried = true;
	Large = large;
	Medium = medium;
	try { Palettes = InitializePalettesForMap() != FALSE; }
	catch (...) { Palettes = false; }
	if (!Palettes)
	{
		std::fputs("[co-op client] stock's map shading could not be prepared; the map is not coloured\n", stderr);
		std::fflush(stderr);
	}
	LoadPicture(large ? "INTERFACE\\enemy_between_sector_icons_1024.sti"
		: medium ? "INTERFACE\\enemy_between_sector_icons_800.sti" : "INTERFACE\\enemy_between_sector_icons_640.sti", Arrows);
	LoadPicture("INTERFACE\\SAM.sti", Sam);
	LoadPicture("INTERFACE\\mine.sti", Mine);
	LoadPicture("INTERFACE\\BullsEye.sti", Bullseye);
	LoadPicture("INTERFACE\\IntelMapSymbols.sti", IntelSymbols);
	LoadPicture(large ? "INTERFACE\\Helicopter_Map_Icon_1024.sti" : medium ? "INTERFACE\\Helicopter_Map_Icon_800.sti"
		: "INTERFACE\\Helicopter_Map_Icon_640.sti", Helicopter);
	LoadPicture(large ? "INTERFACE\\Helicopter_Map_Icon_Enemy_1024.sti"
		: medium ? "INTERFACE\\Helicopter_Map_Icon_Enemy_800.sti" : "INTERFACE\\Helicopter_Map_Icon_Enemy_640.sti",
		EnemyHelicopter);
	// MapScreenHandle's town pictures (guiIcon2): the town's own, or the prison.
	for (std::size_t town = 1; town < TownIcons.size(); ++town)
	{
		if (!gfIconTown[town] || gHiddenIcon[town].IconSti[0] == '\0') continue;
		const bool own = GraphicFileExists(gHiddenIcon[town].IconSti) != FALSE;
		LoadPicture(own ? gHiddenIcon[town].IconSti : "INTERFACE\\PRISON.sti", TownIcons[town]);
	}
}

void DrawFullEngineCoopClientMapShades(const View& view) noexcept
{
	Drawn = {};
	using Colour = FullEngineCoopClientMapFilters::Colour;
	if ((!view.known() && view.colour != Colour::Weather && view.colour != Colour::Intel) || !Palettes) return;
	std::array<INT32, CoopCampaignMapSectors> shades;
	MapShades(view, shades);
	HVSURFACE source = nullptr;
	if (!GetVideoSurface(&source, guiBIGMAP) || source == nullptr) return;
	PIXEL* const original = source->p16BPPPalette;
	UINT32 destinationPitch = 0, sourcePitch = 0;
	PIXEL* const destination = reinterpret_cast<PIXEL*>(LockVideoSurface(FRAME_BUFFER, &destinationPitch));
	UINT8* const pixels = LockVideoSurface(guiBIGMAP, &sourcePitch);
	if (destination != nullptr && pixels != nullptr)
		for (std::size_t sector = 0; sector < CoopCampaignMapSectors; ++sector)
		{
			const INT32 colour = shades[sector];
			int x = 0, y = 0;
			Corner(sector, x, y);
			// The map picture stands one pixel right of the view region (DrawMap).
			++x;
			if (colour == MAP_SHADE_BLACK)
			{
				SGPRect area;
				area.iLeft = x;
				area.iTop = y - 1;
				area.iRight = x + UI_MAP.GridSize.iX - 1;
				area.iBottom = y - 1 + UI_MAP.GridSize.iY - 1;
				Blt16BPPBufferShadowRect(destination, destinationPitch, &area);
			}
			else if (colour < MAP_SHADE_MAX && pMapPalette[colour] != nullptr)
			{
				// The sector's part of the picture, which is twice the map's size.
				SGPRect part;
				part.iLeft = 2 * (x - (UI_MAP.ViewRegion.x + 1));
				part.iTop = 2 * (y - UI_MAP.ViewRegion.y);
				part.iRight = part.iLeft + 2 * UI_MAP.GridSize.iX;
				part.iBottom = part.iTop + 2 * UI_MAP.GridSize.iY;
				source->p16BPPPalette = pMapPalette[colour];
				Blt8BPPDataTo16BPPBufferHalfRect(destination, destinationPitch, source, pixels, sourcePitch, x, y, &part);
			}
		}
	source->p16BPPPalette = original;
	UnLockVideoSurface(guiBIGMAP);
	UnLockVideoSurface(FRAME_BUFFER);
}

void DrawFullEngineCoopClientMapSites(const View& view) noexcept
{
	if (!view.known()) return;
	const auto& record = *view.knowledge;
	// DrawIconL: the found towns that have a picture.
	for (std::size_t town = 1; town < record.towns.size() && town < TownIcons.size(); ++town)
	{
		HVOBJECT icon = record.towns[town].icon ? TownIcons[town].object() : nullptr;
		if (!Has(icon, 1)) continue;
		Blit(icon, 1, UI_MAP.ViewRegion.x + UI_MAP.GridSize.iX + (gHiddenIcon[town].IconX * UI_MAP.GridSize.iX) / 10,
			UI_MAP.ViewRegion.y + UI_MAP.GridSize.iY + (gHiddenIcon[town].IconY * UI_MAP.GridSize.iY) / 10 + 1);
		++Drawn.townIcons;
	}
	try
	{
		// ShowSAMSitesOnStrategicMap.
		if (view.airspace())
			Borders([&](const auto& border) {
				for (std::size_t sam = 0; sam < record.samCount; ++sam) border(record.sams[sam].sector);
				for (std::size_t site = 0; site < record.refuelCount; ++site) border(record.refuels[site].sector);
			});
		HVOBJECT sams = Sam.object();
		for (std::size_t sam = 0; sam < record.samCount; ++sam)
		{
			int x = 0, y = 0;
			Corner(record.sams[sam].sector, x, y);
			if (Has(sams, 1))
			{
				Blit(sams, 1, x + 10, y + 6);
				++Drawn.samIcons;
			}
			if (view.airspace()) DrawSiteName(record.sams[sam].sector, Word(view.texts.samSite), FONT_MCOLOR_LTYELLOW, 2);
		}
		for (std::size_t site = 0; site < record.refuelCount && view.airspace(); ++site)
			// Under the other label where a found SAM site stands in the same sector.
			DrawSiteName(record.refuels[site].sector, Word(view.texts.refuelSite),
				record.refuels[site].available ? FONT_MCOLOR_LTYELLOW : FONT_MCOLOR_LTGRAY,
				!Knowledge::samAt(record, record.refuels[site].sector) ? 2 : iResolution <= _800x600 ? 10 : 16);
		// BlitMineIcon, and with Mines on BlitMineText.
		HVOBJECT mines = Mine.object();
		ClipBlitsToMapViewRegion();
		for (std::size_t mine = 0; mine < record.mineCount && Has(mines, 1); ++mine)
		{
			int x = 0, y = 0;
			Corner(record.mines[mine].sector, x, y);
			Blit(mines, 1, x + UI_MAP.GridSize.iX / 4, y + UI_MAP.GridSize.iY / 4);
			++Drawn.mineIcons;
		}
		RestoreClipRegionToFullScreen();
		for (std::size_t mine = 0; mine < record.mineCount && view.mines; ++mine) DrawMineText(view, record.mines[mine]);
	}
	catch (...) {}
}

void DrawFullEngineCoopClientMapLanding(const View& view) noexcept
{
	if (!view.known()) return;
	const auto& record = *view.knowledge;
	// DrawBullseye: with airspace on, but not while the landing zone is moved.
	HVOBJECT bullseye = view.airspace() && !view.movingLanding ? Bullseye.object() : nullptr;
	if (Has(bullseye, 0))
	{
		int x = 0, y = 0;
		Corner(CoopSession::CoopCampaignMapSector(record.landingX, record.landingY), x, y);
		y -= 2;
		if (iResolution >= _800x600)
		{
			x += UI_MAP.GridSize.iX / 2 - 10;
			y += 1 + UI_MAP.GridSize.iY / 2 - 10;
		}
		Blit(bullseye, 0, x, y);
		Drawn.landing = true;
		Drawn.landingX = record.landingX;
		Drawn.landingY = record.landingY;
	}
	if (view.mines)
		Borders([&](const auto& border) {
			for (std::size_t mine = 0; mine < record.mineCount; ++mine)
			{
				border(record.mines[mine].sector);
				++Drawn.mineBorders;
			}
		});
}

void DrawFullEngineCoopClientMapForces(const View& view, const FullEngineCoopClientMapPlaces& places) noexcept
{
	if (!view.known()) return;
	const auto& record = *view.knowledge;
	HVOBJECT icons = nullptr;
	if (Knowledge::forcesShown(record, view.teams, view.militia) && GetVideoObject(&icons, guiCHARICONS) && icons != nullptr)
		for (std::size_t sector = 0; sector < CoopCampaignMapSectors; ++sector)
		{
			const auto& known = record.sectors[sector];
			DrawArrows(sector, known.militiaHeading, true);
			if (known.enemies == CoopSession::CoopCampaignEnemyKnowledge::Somebody && Has(icons, Knowledge::UnknownFrame))
			{
				// ShowUncertainNumberEnemiesInSector.
				int x = 0, y = 0;
				Corner(sector, x, y);
				Blit(icons, Knowledge::UnknownFrame, x + (Large ? 12 : Medium ? 8 : 2), y + (Large ? 3 : Medium ? 12 : 9) - 1);
				++Drawn.unknownEnemies;
			}
			Knowledge::Boxes boxes{};
			const std::size_t count = Knowledge::enemies(known, places[sector], Large || Medium, boxes);
			for (std::size_t box = 0; box < count; ++box)
			{
				if (!Has(icons, boxes[box].frame)) continue;
				DrawBox(icons, boxes[box].frame, sector, boxes[box].place);
				++(boxes[box].frame == Knowledge::TankFrame ? Drawn.enemyTanks : Drawn.enemyBoxes);
			}
			DrawArrows(sector, known.enemyHeading, false);
		}
	// ShowItemsOnMap: only where the team has been.
	if (!view.items) return;
	const MapText text(LabelFont(), FONT_MCOLOR_LTGREEN, FONT_MCOLOR_BLACK);
	for (std::size_t sector = 0; sector < CoopCampaignMapSectors; ++sector)
	{
		const auto& known = record.sectors[sector];
		if (!known.visited || !known.items) continue;
		int x = 0, y = 0;
		Corner(sector, x, y);
		CHAR16 number[10] = {};
		(std::swprintf)(number, 10, L"%u", static_cast<unsigned>(known.items));
		INT16 left = 0, top = 0;
		FindFontCenterCoordinates(static_cast<INT16>(x), static_cast<INT16>(y), static_cast<INT16>(UI_MAP.GridSize.iX),
			static_cast<INT16>(UI_MAP.GridSize.iY), number, LabelFont(), &left, &top);
		mprintf(left, top, L"%s", number);
		++Drawn.items;
	}
}

void DrawFullEngineCoopClientMapHelicopters(const View& view) noexcept
{
	if (!view.known()) return;
	const auto& record = *view.knowledge;
	HVOBJECT ours = record.helicopter && (view.airspace() || view.teams) ? Helicopter.object() : nullptr;
	if (Has(ours, 0))
	{
		// DisplayPositionOfHelicopter: on its way between two sectors.
		INT16 fromX = 0, fromY = 0, toX = 0, toY = 0;
		GetScreenXYFromMapXY(record.helicopterX, record.helicopterY, &fromX, &fromY);
		GetScreenXYFromMapXY(record.helicopterNextX, record.helicopterNextY, &toX, &toY);
		const int step = record.helicopterStep, steps = CoopSession::CoopCampaignHelicopterSteps;
		const int x = fromX + (toX - fromX) * step / steps, y = fromY + (toY - fromY) * step / steps;
		const MapText text(TINYFONT1, FONT_WHITE, FONT_BLACK);
		Blit(ours, 0, x, y);
		SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
		mprintf(x + UI_MAP.GridSize.iX / 2 - 4, y + UI_MAP.GridSize.iY / 2 - 4, L"%d",
			static_cast<int>(record.helicopterPassengers));
		Drawn.helicopter = true;
	}
	HVOBJECT theirs = view.airspace() ? EnemyHelicopter.object() : nullptr;
	if (!Has(theirs, 0)) return;
	ClipBlitsToMapViewRegion();
	for (std::size_t sector = 0; sector < CoopCampaignMapSectors; ++sector)
	{
		if (!record.sectors[sector].enemyHelicopter) continue;
		int x = 0, y = 0;
		Corner(sector, x, y);
		Blit(theirs, 0, x, y);
		++Drawn.enemyHelicopters;
	}
	RestoreClipRegionToFullScreen();
}

void DrawFullEngineCoopClientMapIntel(const View& view) noexcept
{
	if (view.colour != FullEngineCoopClientMapFilters::Colour::Intel || view.intel == nullptr) return;
	HVOBJECT symbols = IntelSymbols.object();
	const INT32 font = iResolution <= _800x600 ? MAP_FONT : FONT12ARIAL;
	const MapText text(font, FONT_MCOLOR_WHITE, FONT_MCOLOR_BLACK);
	// Stock writes these words over the whole screen, not only inside the map.
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	for (const auto& known : view.intel->sectors)
	{
		int left = 0, top = 0;
		Corner(known.sector, left, top);
		int x = left, y = top;
		ClipBlitsToMapViewRegion();
		for (const std::uint8_t symbol : known.symbols)
		{
			if (!Has(symbols, symbol)) continue;
			Blit(symbols, symbol, x, y);
			++Drawn.intelSymbols;
			// Several stand a little over each other.
			UINT16 width = 0, height = 0;
			GetVideoObjectDimensions(symbols, symbol, width, height);
			x += static_cast<int>(width * 0.6);
			y += static_cast<int>(height * 0.6);
		}
		RestoreClipRegionToFullScreen();
		if (known.word.empty()) continue;
		CHAR16 word[CoopSession::MaximumCoopIntelWord + 1] = {};
		known.word.copy(word, CoopSession::MaximumCoopIntelWord);
		INT16 wordX = 0, wordY = 0;
		FindFontCenterCoordinates(static_cast<INT16>(left), static_cast<INT16>(top), static_cast<INT16>(UI_MAP.GridSize.iX),
			static_cast<INT16>(UI_MAP.GridSize.iY), word, font, &wordX, &wordY);
		mprintf(wordX, wordY, L"%s", word);
		++Drawn.intelWords;
	}
}
