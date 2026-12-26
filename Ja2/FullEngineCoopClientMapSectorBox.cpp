#include "FullEngineCoopClientMapSectorBox.h"

#include "Campaign Types.h"
#include "Font Control.h"
#include "Font.h"
#include "GameSettings.h"
#include "Map Screen Interface Map.h"
#include "PopUpBox.h"
#include "Utilities.h"
#include "line.h"
#include "local.h"
#include "mapscreen.h"
#include "strategic.h"
#include "strategicmap.h"
#include "video.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "vsurface.h"

#include <algorithm>
#include <cstdio>
#include <cwchar>

// Stock's sector names (strategicmap.cpp), not in a header.
extern CHAR16 gzSectorNames[256][4][MAX_SECTOR_NAME_LENGTH];

namespace
{
using View = FullEngineCoopClientMapSectorBoxView;
using Knowledge = FullEngineCoopClientMapKnowledge;
using Builder = FullEngineCoopClientMapSectorLines;

// BOX_BUTTON_WIDTH, BOX_BUTTON_HEIGHT (Map Screen Interface TownMine Info.cpp).
constexpr std::int32_t ButtonRoomWidth = 100, ButtonRoomHeight = 20;

enum class Load : std::uint8_t { NotTried, Ready, Failed };
Load PictureLoad = Load::NotTried;
UINT32 Borders = 0, Texture = 0, Buttons = 0;

INT32 Box = -1;
Builder::Lines Lines;
FullEngineCoopClientMapSectorBoxDrawn Drawn;

bool LoadPictures()
{
	VOBJECT_DESC borders{}, buttons{};
	borders.fCreateFlags = buttons.fCreateFlags = VOBJECT_CREATE_FROMFILE;
	FilenameForBPP(const_cast<STR>("INTERFACE\\popup.sti"), borders.ImageFile);
	FilenameForBPP(const_cast<STR>("INTERFACE\\mapinvbtns.sti"), buttons.ImageFile);
	VSURFACE_DESC texture{};
	texture.fCreateFlags = VSURFACE_CREATE_FROMFILE | VSURFACE_SYSTEM_MEM_USAGE;
	std::snprintf(texture.ImageFile, sizeof(texture.ImageFile), "%s", "INTERFACE\\popupbackground.pcx");
	return AddVideoObject(&borders, &Borders) != FALSE && AddVideoObject(&buttons, &Buttons) != FALSE &&
		AddVideoSurface(&texture, &Texture) != FALSE;
}

bool PicturesReady() noexcept
{
	if (PictureLoad == Load::NotTried)
	{
		PictureLoad = Load::Failed;
		try { if (LoadPictures()) PictureLoad = Load::Ready; }
		catch (...) {}
		if (PictureLoad != Load::Ready)
		{
			std::fputs("[co-op client] stock's sector information box could not be loaded; a right click opens nothing on this client\n",
				stderr);
			std::fflush(stderr);
		}
	}
	return PictureLoad == Load::Ready;
}

void Release() noexcept
{
	if (Box != -1) RemoveBox(Box);
	Box = -1;
	Lines.clear();
	Drawn = {};
}

std::wstring ShortName(std::size_t sector)
{
	CHAR16 name[16] = {};
	GetShortSectorString(static_cast<INT16>(sector % 16 + 1), static_cast<INT16>(sector / 16 + 1), name);
	return name;
}

// The title of AddTextToTownBox and AddTextToBlankSectorBox: the sector's name
// from the data files, by whether the team has been there or found its SAM
// site, else stock's own name for a few places, the town or the country.
std::wstring TitleOf(const View& view, std::size_t sector, std::uint8_t town)
{
	const auto& record = *view.knowledge;
	const auto* const land = view.texts.land;
	const auto townName = [&](std::size_t id) {
		return id < view.texts.townCount && view.texts.towns[id] ? std::wstring(view.texts.towns[id]) : std::wstring();
	};
	const bool samFound = Knowledge::samAt(record, sector) != nullptr;
	if (gzSectorNames[sector][0][0] != L'\0' && gzSectorNames[sector][2][0] != L'\0')
		return gzSectorNames[sector][record.sectors[sector].visited || samFound ? 2 : 0];
	if (town != 0)
	{
		switch (sector)
		{
			case SEC_B13: return land[DRASSEN_AIRPORT_SITE];
			case SEC_F8: return land[CAMBRIA_HOSPITAL_SITE];
			case SEC_J9: return record.towns[TIXA].known ? townName(TIXA) : std::wstring(land[SAND]);
			case SEC_K4: return record.towns[ORTA].known ? townName(ORTA) : std::wstring(land[SWAMP]);
			case SEC_N3: return land[MEDUNA_AIRPORT_SITE];
			default: return sector == SEC_N4 && samFound ? std::wstring(land[MEDUNA_SAM_SITE]) : townName(town);
		}
	}
	switch (sector)
	{
		case SEC_D2: return land[samFound ? TROPICS_SAM_SITE : TROPICS];
		case SEC_D15: return land[samFound ? SPARSE_SAM_SITE : SPARSE];
		case SEC_I8: return land[samFound ? SAND_SAM_SITE : SAND];
		default: break;
	}
	const std::size_t landform = record.sectors[sector].landform;
	return landform < NUM_TRAVTERRAIN_TYPES ? std::wstring(land[landform]) : std::wstring();
}

// The facilities AddFacilitiesToBox shows, and what they can do.
void AddFacilities(const View& view, std::size_t sector, FullEngineCoopClientMapSectorPlace& place)
{
	for (std::size_t type = 0; type < NUM_FACILITY_TYPES && type < MAX_NUM_FACILITY_TYPES; ++type)
	{
		const auto& here = gFacilityLocations[sector][type];
		if (!here.fFacilityHere) continue;
		const auto& facility = gFacilityTypes[type];
		if (facility.ubMilitiaTrainersAllowed) place.trainsMilitia = true;
		const unsigned prison = facility.AssignmentData[FAC_INTERROGATE_PRISONERS].usPrisonBaseLimit;
		if (prison && !place.prisonCapacity) place.prisonCapacity = prison;
		// One that is hidden shows once the team has held the sector.
		if (here.ubHidden != 0 && !(here.ubHidden == 1 && view.knowledge->sectors[sector].onceOurs)) continue;
		place.facilities.emplace_back(facility.szFacilityName);
		if (gGameExternalOptions.fFactories)
			for (const auto& production : facility.ProductionData)
				if (production.szAdditionalRequirementTips[0] != L'\0')
					place.facilities.emplace_back(production.szAdditionalRequirementTips);
	}
}

FullEngineCoopClientMapSectorPlace PlaceOf(const View& view, std::size_t sector)
{
	const auto& record = *view.knowledge;
	FullEngineCoopClientMapSectorPlace place;
	place.town = GetTownIdForSector(static_cast<INT16>(sector % 16 + 1), static_cast<INT16>(sector / 16 + 1));
	if (place.town >= record.towns.size()) place.town = 0;
	place.title = TitleOf(view, sector, place.town);
	place.name = ShortName(sector);
	AddFacilities(view, sector, place);
	// GetMineSectorForTown: the town's first mine.
	for (std::size_t mine = 0; mine < record.mineCount && place.town != 0 && place.townMine.empty(); ++mine)
		if (record.mines[mine].town == place.town) place.townMine = ShortName(record.mines[mine].sector);
	if (const auto* const mine = Knowledge::mineAt(record, sector))
	{
		if (mine->town < view.texts.townCount && view.texts.towns[mine->town]) place.mineName = view.texts.towns[mine->town];
		if (mine->type < 255)
		{
			place.mineName += std::wstring(L" ") + MineralsName[mine->type].sType;
			place.mineral = MineralsName[mine->type].sMinerals;
		}
	}
	return place;
}

// The popup box draws each text as a format: a percent sign stands doubled.
std::wstring Printable(const std::wstring& text)
{
	std::wstring out;
	for (const wchar_t letter : text)
	{
		out += letter;
		if (letter == L'%') out += letter;
	}
	return out;
}

bool ButtonSize(UINT16 frame, std::int32_t& width, std::int32_t& height) noexcept
{
	HVOBJECT picture = nullptr;
	if (!GetVideoObject(&picture, Buttons) || picture == nullptr || picture->pETRLEObject == nullptr ||
		frame >= picture->usNumberOfObjects) return false;
	width = picture->pETRLEObject[frame].usWidth;
	height = picture->pETRLEObject[frame].usHeight;
	return true;
}

// CreateDestroyTownInfoBox and CreateTownInfoBox.
bool Build(const View& view, std::size_t sector, std::int32_t buttonsWidth)
{
	SGPRect dimensions{0, 0, 200, 60};
	SGPPoint position{0, 0};
	INT32 box = -1;
	if (!CreatePopUpBox(&box, dimensions, position, POPUP_BOX_FLAG_CLIP_TEXT) || box < 0) return false;
	Box = box;
	SetBoxBuffer(box, FRAME_BUFFER);
	SetBorderType(box, static_cast<INT32>(Borders));
	SetBackGroundSurface(box, static_cast<INT32>(Texture));
	SetMargins(box, 6, 6, 8, 6);
	SetLineSpace(box, 2);
	SetCurrentBox(box);
	for (std::size_t line = 0; line < Lines.size() && line + 1 < MAX_POPUP_BOX_STRING_COUNT; ++line)
	{
		UINT32 handle = 0;
		std::wstring text = Printable(Lines[line].label);
		AddMonoString(&handle, text.data());
		if (Lines[line].value.empty()) continue;
		text = Printable(Lines[line].value);
		AddSecondColumnMonoString(&handle, text.data());
	}
	SetBoxFont(box, BLOCKFONT2);
	SetBoxHighLight(box, FONT_WHITE);
	SetBoxColumnForeground(box, FONT_WHITE, 1);
	SetBoxColumnBackground(box, FONT_BLACK, 1);
	SetBoxColumnHighLight(box, FONT_WHITE, 1);
	SetBoxColumnShade(box, FONT_BLACK, 1);
	SetBoxColumnFont(box, BLOCKFONT2, 1);
	SetBoxSecondColumnMinimumOffset(box, 20);
	SetBoxForeground(box, FONT_YELLOW);
	SetBoxBackground(box, FONT_BLACK);
	SetBoxShade(box, FONT_BLACK);
	SetBoxLineForeground(box, 0, FONT_LTGREEN);
	ResizeBoxToText(box);
	SGPRect size{};
	GetBoxSize(box, &size);
	if (size.iRight < ButtonRoomWidth) size.iRight += ButtonRoomWidth;
	size.iRight = (std::max<std::int32_t>)(size.iRight, buttonsWidth + 30);
	// Room for the buttons, and stock's extra line for a SAM site.
	size.iBottom += ButtonRoomHeight;
	if (!view.level && Knowledge::samAt(*view.knowledge, sector) != nullptr) size.iBottom += ButtonRoomHeight;
	SetBoxSize(box, size);
	ShowBox(box);
	return true;
}

// PositionTownMineInfoBox: at the sector's corner, pushed back inside the map.
SGPPoint PlaceBox(const View& view, const SGPRect& size) noexcept
{
	INT16 x = 0, y = 0;
	GetScreenXYFromMapXY(view.sector.x, view.sector.y, &x, &y);
	SGPPoint position{x, y};
	if (position.iX < MapScreenRect.iLeft) position.iX = MapScreenRect.iLeft + 5;
	if (position.iX + size.iRight > MapScreenRect.iRight) position.iX = MapScreenRect.iRight - size.iRight - 5;
	if (position.iY < MapScreenRect.iTop) position.iY = MapScreenRect.iTop + 5;
	if (position.iY + size.iBottom > MapScreenRect.iBottom) position.iY = MapScreenRect.iBottom - size.iBottom - 8;
	return position;
}

// One of the box's two buttons, its word centred as DrawTextOnButton centres it.
void DrawButton(UINT16 frame, const wchar_t* text, std::int32_t x, std::int32_t y, std::int32_t width, std::int32_t height,
	bool pressed, bool enabled) noexcept
{
	BltVideoObjectFromIndex(FRAME_BUFFER, Buttons, frame, x, y, VO_BLT_SRCTRANSPARENCY, nullptr);
	CHAR16 label[64];
	const std::size_t length = (std::min)(std::wcslen(text), std::size_t(63));
	std::copy(text, text + length, label);
	label[length] = L'\0';
	SetFontDestBuffer(FRAME_BUFFER, x + 3, y + 2, x + width - 3, y + height - 2, FALSE);
	SetFont(BLOCKFONT2);
	SetFontForeground(FONT_WHITE);
	SetFontBackground(FONT_BLACK);
	const std::int32_t down = pressed ? 1 : 0;
	mprintf(x + 3 + ((width - 6) - StringPixLength(label, BLOCKFONT2)) / 2 + down,
		y + 1 + (height - GetFontHeight(BLOCKFONT2)) / 2 + down, L"%s", label);
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	if (enabled) return;
	// DrawHatchOnButton.
	UINT32 pitch = 0;
	UINT8* const buffer = LockVideoSurface(FRAME_BUFFER, &pitch);
	if (buffer == nullptr) return;
	SetClippingRegionAndImageWidth(pitch, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
	SGPRect clip;
	clip.iLeft = x;
	clip.iTop = y;
	clip.iRight = x + width - 1;
	clip.iBottom = y + height - 1;
	Blt16BPPBufferHatchRect(reinterpret_cast<PIXEL*>(buffer), pitch, &clip);
	UnLockVideoSurface(FRAME_BUFFER);
}
}

const FullEngineCoopClientMapSectorBoxDrawn& GetFullEngineCoopClientMapSectorBoxDrawn() noexcept { return Drawn; }
const FullEngineCoopClientMapSectorLines::Lines& GetFullEngineCoopClientMapSectorBoxLines() noexcept { return Lines; }

void RenderFullEngineCoopClientMapSectorBox(const View& view) noexcept
{
	if (!view.sector.valid() || view.knowledge == nullptr || !view.knowledge->available || !view.texts.complete() ||
		!PicturesReady())
	{
		Release();
		return;
	}
	try
	{
		// AddInventoryButtonForMapPopUpBox: the two buttons a third of the free width apart.
		std::int32_t inventoryWidth = 0, inventoryHeight = 0, exitWidth = 0, exitHeight = 0;
		if (!ButtonSize(0, inventoryWidth, inventoryHeight) || !ButtonSize(1, exitWidth, exitHeight))
		{
			Release();
			return;
		}
		const std::size_t sector = CoopSession::CoopCampaignMapSector(view.sector.x, view.sector.y);
		// The box follows the record while it is open; it is built again only
		// when a line changes, or another screen removed the popup boxes.
		auto lines = view.level ? Builder::below(view.level, view.items, ShortName(sector), view.texts)
			: Builder::build(*view.knowledge, view.campaignMap, sector, view.mines, PlaceOf(view, sector), view.texts);
		Builder::addIntel(lines, view.intel, view.texts);
		if (Box == -1 || !IsBoxShown(static_cast<UINT32>(Box)) || !(lines == Lines) || Drawn.sectorX != view.sector.x ||
			Drawn.sectorY != view.sector.y)
		{
			Release();
			Lines = std::move(lines);
			if (Lines.empty() || !Build(view, sector, inventoryWidth + exitWidth))
			{
				Release();
				return;
			}
		}
		SGPRect size{};
		GetBoxSize(Box, &size);
		SetBoxPosition(Box, PlaceBox(view, size));
		ForceUpDateOfBox(static_cast<UINT32>(Box));
		DisplayOnePopupBox(static_cast<UINT32>(Box), FRAME_BUFFER);
		SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
		SGPPoint placed{};
		GetBoxPosition(Box, &placed);
		Drawn.shown = true;
		Drawn.sectorX = view.sector.x;
		Drawn.sectorY = view.sector.y;
		Drawn.x = placed.iX;
		Drawn.y = placed.iY;
		Drawn.width = size.iRight;
		Drawn.height = size.iBottom;
		const std::int32_t gap = (size.iRight - (inventoryWidth + exitWidth)) / 3;
		const std::int32_t top = placed.iY + size.iBottom - (ButtonRoomHeight + 5);
		DrawButton(0, view.texts.inventory, placed.iX + gap, top, inventoryWidth, inventoryHeight, false, false);
		Drawn.exitX = placed.iX + gap + inventoryWidth + gap;
		Drawn.exitY = top;
		Drawn.exitWidth = exitWidth;
		Drawn.exitHeight = exitHeight;
		DrawButton(view.exitPressed ? 3 : 1, view.texts.exit, Drawn.exitX, top, exitWidth, exitHeight, view.exitPressed, true);
	}
	catch (...)
	{
		Release();
	}
}
