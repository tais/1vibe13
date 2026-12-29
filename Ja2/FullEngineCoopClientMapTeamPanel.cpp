#include "FullEngineCoopClientMapTeamPanel.h"

#include "Assignments.h"
#include "Font Control.h"
#include "GameSettings.h"
#include "Map Screen Interface.h"
#include "Multi Language Graphic Utils.h"
#include "Overhead Types.h"
#include "Utilities.h"
#include "line.h"
#include "local.h"
#include "mapscreen.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "video.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cwchar>

extern UILayout_CharList UI_CHARLIST;
extern UILayout_Map UI_MAP;

static_assert(FullEngineCoopClientMapTeam::OnDuty == ON_DUTY && FullEngineCoopClientMapTeam::Vehicle == VEHICLE &&
	FullEngineCoopClientMapTeam::InTransit == IN_TRANSIT && FullEngineCoopClientMapTeam::Dead == ASSIGNMENT_DEAD &&
	FullEngineCoopClientMapTeam::TrainTeammate == TRAIN_TEAMMATE && FullEngineCoopClientMapTeam::TrainByOther == TRAIN_BY_OTHER &&
	FullEngineCoopClientMapTeam::Pow == ASSIGNMENT_POW && FullEngineCoopClientMapTeam::Concealed == CONCEALED &&
	FullEngineCoopClientMapTeam::GatherIntel == GATHERINTEL && FullEngineCoopClientMapTeam::MiniEvent == ASSIGNMENT_MINIEVENT &&
	FullEngineCoopClientMapTeam::RebelCommand == ASSIGNMENT_REBELCOMMAND,
	"the team list model uses stock's assignment values");

namespace
{
enum class Load : std::uint8_t { NotTried, Ready, Failed };
Load ListLoad = Load::NotTried;
UINT32 ListPicture = 0, SortButtons = 0, SleepIcon = 0, Arrow = 0;
FullEngineCoopClientMapTeamDrawn Drawn;

// Stock's team list font and colours (mapscreen.cpp MAP_SCREEN_FONT, FONT_MAP_DKYELLOW,
// DisplayCharacterList's colour for a merc elsewhere).
#define COOP_TEAM_FONT BLOCKFONT2
constexpr UINT8 DarkYellow = 170, Elsewhere = 5;
// AddTeamPanelSortButtonsForMapScreen: each button's picture (the sleep
// button's is last in the file), pressed six further on, and its place.
constexpr std::array<UINT16, FullEngineCoopClientMapTeam::SortButtons> SortFrames = {0, 1, 5, 2, 3, 4};
constexpr UINT16 SortPressed = 6;
constexpr std::array<std::int32_t, FullEngineCoopClientMapTeam::SortButtons> SortX = {5, 61, 117, 141, 178, 216};
constexpr std::int32_t SortY = 5;

bool LoadObject(const char* file, UINT32& handle) noexcept
{
	VOBJECT_DESC desc{};
	desc.fCreateFlags = VOBJECT_CREATE_FROMFILE;
	FilenameForBPP(const_cast<STR>(file), desc.ImageFile);
	return AddVideoObject(&desc, &handle) != FALSE;
}

// The list's picture for each screen resolution (mapscreen.cpp's guiCHARLIST).
const char* ListFile() noexcept
{
	if (isWidescreenUI()) return "INTERFACE\\newgoldpiece3_1280x720.sti";
	if (iResolution >= _1024x768) return "INTERFACE\\newgoldpiece3_1024x768.sti";
	if (iResolution >= _800x600) return "INTERFACE\\newgoldpiece3_800x600.sti";
	return "INTERFACE\\newgoldpiece3.sti";
}

bool LoadList()
{
	// Pure coordinate set-up, as stock's CreateMapCharInvIOregions runs it.
	initMapViewAndBorderCoordinates();
	if (UsingNewInventorySystem()) InitializeInvPanelCoordsNew();
	else InitializeInvPanelCoordsOld();
	SGPFILENAME buttons{};
	if (GetMLGFilename(buttons, MLG_GOLDPIECEBUTTONS) == FALSE) return false;
	VOBJECT_DESC desc{};
	desc.fCreateFlags = VOBJECT_CREATE_FROMFILE;
	std::strncpy(desc.ImageFile, buttons, sizeof(desc.ImageFile) - 1);
	return AddVideoObject(&desc, &SortButtons) != FALSE && LoadObject(ListFile(), ListPicture) &&
		LoadObject("INTERFACE\\sleepicon.sti", SleepIcon) && LoadObject("INTERFACE\\selectedchararrow.sti", Arrow);
}

std::int32_t RowHeight() noexcept { return static_cast<std::int32_t>(GetFontHeight(COOP_TEAM_FONT)); }

bool FrameSize(UINT32 handle, UINT16 frame, std::int32_t& width, std::int32_t& height) noexcept
{
	HVOBJECT object = nullptr;
	if (!GetVideoObject(&object, handle) || object == nullptr || object->pETRLEObject == nullptr ||
		frame >= object->usNumberOfObjects) return false;
	width = object->pETRLEObject[frame].usWidth;
	height = object->pETRLEObject[frame].usHeight;
	return true;
}

template <std::size_t Size>
void Copy(std::array<wchar_t, Size>& to, const wchar_t* from) noexcept
{
	to.fill(L'\0');
	if (from == nullptr) return;
	const std::size_t length = std::min(std::wcslen(from), to.size() - 1);
	std::copy(from, from + length, to.begin());
}

// A column's text centred in its cell on a row, as stock's DrawName and its
// siblings: centred in a Y_SIZE box at y + row * Y_SIZE, then moved down
// yOffset per row and one more. Returns the text's top.
INT16 Column(const wchar_t* text, int x, int width, std::size_t row) noexcept
{
	CHAR16 line[32];
	const std::size_t length = text == nullptr ? 0 : std::min(std::wcslen(text), std::size_t(31));
	std::copy(text, text + length, line);
	line[length] = L'\0';
	const auto r = static_cast<INT16>(row);
	INT16 cx = 0, cy = 0;
	FindFontCenterCoordinates(static_cast<INT16>(x + 1), static_cast<INT16>(UI_CHARLIST.y + r * RowHeight()),
		static_cast<INT16>(width), static_cast<INT16>(RowHeight()), line, COOP_TEAM_FONT, &cx, &cy);
	const auto top = static_cast<INT16>(cy + UI_CHARLIST.yOffset * r + 1);
	if (length) mprintf(cx, top, L"%s", line);
	return top;
}

UINT8 DepartureColour(const FullEngineCoopClientMapTeamRow& row, UINT8 rowColour) noexcept
{
	using Shade = FullEngineCoopClientMapTeam::Departure::Shade;
	// DrawTimeRemaining: the hovered row's is white.
	if (row.colour == FullEngineCoopClientMapTeam::Colour::Highlight) return FONT_WHITE;
	switch (row.departureShade)
	{
		case Shade::Green: return FONT_LTGREEN;
		case Shade::Red: return FONT_RED;
		case Shade::White: return FONT_WHITE;
		case Shade::Row: break;
	}
	return rowColour;
}

bool Inside(const FullEngineCoopClientMapTeamRect& rect, std::int32_t x, std::int32_t y) noexcept
{
	return rect.width > 0 && rect.height > 0 && x >= rect.x && y >= rect.y && x < rect.x + rect.width &&
		y < rect.y + rect.height;
}
}

bool FullEngineCoopClientMapTeamReady() noexcept
{
	if (ListLoad == Load::NotTried)
	{
		ListLoad = Load::Failed;
		try
		{
			if (LoadList()) ListLoad = Load::Ready;
		}
		catch (...) {}
		if (ListLoad != Load::Ready)
		{
			std::fputs("[co-op client] the stock team list could not be loaded; the map shows no team list\n", stderr);
			std::fflush(stderr);
		}
	}
	return ListLoad == Load::Ready;
}

std::size_t FullEngineCoopClientMapTeamShown() noexcept
{
	// maxNumberOfMercVisibleInStrategyList, as stock's map screen sets it.
	const std::size_t slots = giMAXIMUM_NUMBER_OF_PLAYER_SLOTS;
	if (isWidescreenUI()) return std::min<std::size_t>(slots, 57);
	if (iResolution >= _1024x768) return std::min<std::size_t>(slots, 51);
	if (iResolution >= _800x600) return 34;
	return 22;
}

std::uint8_t FullEngineCoopClientMapTeamFontColour(FullEngineCoopClientMapTeam::Colour colour) noexcept
{
	using Colour = FullEngineCoopClientMapTeam::Colour;
	switch (colour)
	{
		case Colour::Highlight: return FONT_WHITE;
		case Colour::Dead: return FONT_METALGRAY;
		case Colour::Plotted: return FONT_LTBLUE;
		case Colour::SectorMobile: return FONT_YELLOW;
		case Colour::SectorStatic: return DarkYellow;
		case Colour::Away: break;
	}
	return Elsewhere;
}

bool FullEngineCoopClientMapTeamRegion(FullEngineCoopClientMapTeamRect& rect) noexcept
{
	if (ListLoad != Load::Ready) return false;
	rect = {UI_CHARLIST.Region.x, UI_CHARLIST.Region.y, UI_CHARLIST.Region.width, UI_CHARLIST.Region.height};
	return true;
}

bool FullEngineCoopClientMapTeamStatusBox(FullEngineCoopClientMapTeamRect& rect) noexcept
{
	if (ListLoad != Load::Ready) return false;
	// InitializeInvPanelCoordsNew's UI_CHARPANEL, and in the wide layout its UI_CHARINV below.
	rect.x = UI_MAP.BorderRegion.x - (isWidescreenUI() ? 262 : 260);
	rect.y = UI_MAP.BorderRegion.y;
	rect.width = 262;
	rect.height = isWidescreenUI() ? 106 + 490 : 106;
	return rect.x >= 0;
}

bool FullEngineCoopClientMapTeamSortButton(std::uint8_t button, FullEngineCoopClientMapTeamRect& rect) noexcept
{
	if (ListLoad != Load::Ready || button >= FullEngineCoopClientMapTeam::SortButtons) return false;
	rect.x = UI_CHARLIST.Region.x + SortX[button];
	rect.y = UI_CHARLIST.Region.y + SortY;
	return FrameSize(SortButtons, SortFrames[button], rect.width, rect.height);
}

bool FullEngineCoopClientMapTeamCell(FullEngineCoopClientMapTeamPart part, std::size_t row,
	FullEngineCoopClientMapTeamRect& rect) noexcept
{
	if (ListLoad != Load::Ready || row >= FullEngineCoopClientMapTeamShown()) return false;
	using Part = FullEngineCoopClientMapTeamPart;
	int x = 0, width = 0;
	switch (part)
	{
		case Part::Name: x = UI_CHARLIST.xName; width = UI_CHARLIST.widthName; break;
		case Part::Assignment: x = UI_CHARLIST.xAssignment; width = UI_CHARLIST.widthAssignment; break;
		case Part::Sleep: x = UI_CHARLIST.xSleep; width = UI_CHARLIST.widthSleep; break;
		case Part::Location: x = UI_CHARLIST.xLocation; width = UI_CHARLIST.widthLocation; break;
		case Part::Destination: x = UI_CHARLIST.xETA; width = UI_CHARLIST.widthETA; break;
		case Part::Departure: x = UI_CHARLIST.xTimeRemaining; width = UI_CHARLIST.widthTimeRemaining; break;
		default: return false;
	}
	// CreateMouseRegionsForTeamList: a row is Y_SIZE + 2 high; MSYS regions
	// include their right column. Rows meet at their edge: each takes its top.
	rect.x = x;
	rect.y = UI_CHARLIST.y + static_cast<std::int32_t>(row) * (RowHeight() + 2);
	rect.width = width + 1;
	rect.height = RowHeight() + 2;
	return true;
}

FullEngineCoopClientMapTeamHit FullEngineCoopClientMapTeamAt(std::int32_t x, std::int32_t y) noexcept
{
	using Part = FullEngineCoopClientMapTeamPart;
	FullEngineCoopClientMapTeamHit hit;
	if (ListLoad != Load::Ready) return hit;
	FullEngineCoopClientMapTeamRect rect;
	for (std::uint8_t button = 0; button < FullEngineCoopClientMapTeam::SortButtons; ++button)
		if (FullEngineCoopClientMapTeamSortButton(button, rect) && Inside(rect, x, y))
		{
			hit.part = Part::Sort;
			hit.button = button;
			return hit;
		}
	const std::int32_t pitch = RowHeight() + 2;
	if (pitch > 0 && y >= UI_CHARLIST.y)
	{
		const auto row = static_cast<std::size_t>((y - UI_CHARLIST.y) / pitch);
		for (const Part part : {Part::Name, Part::Assignment, Part::Sleep, Part::Location, Part::Destination, Part::Departure})
			if (FullEngineCoopClientMapTeamCell(part, row, rect) && Inside(rect, x, y))
			{
				hit.part = part;
				hit.row = row;
				return hit;
			}
	}
	if (FullEngineCoopClientMapTeamRegion(rect) && Inside(rect, x, y)) hit.part = Part::List;
	return hit;
}

const FullEngineCoopClientMapTeamDrawn& GetFullEngineCoopClientMapTeamDrawn() noexcept
{
	return Drawn;
}

void RenderFullEngineCoopClientMapTeam(const FullEngineCoopClientMapTeamView& view) noexcept
{
	if (!FullEngineCoopClientMapTeamReady()) return;
	HVOBJECT list = nullptr, buttons = nullptr, sleep = nullptr, arrow = nullptr;
	if (!GetVideoObject(&list, ListPicture) || !GetVideoObject(&buttons, SortButtons) ||
		!GetVideoObject(&sleep, SleepIcon) || !GetVideoObject(&arrow, Arrow)) return;
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	BltVideoObject(FRAME_BUFFER, list, 0, UI_CHARLIST.Region.x, UI_CHARLIST.Region.y, VO_BLT_SRCTRANSPARENCY, nullptr);
	// The sort buttons, as stock's toggle buttons draw them.
	for (std::size_t button = 0; button < SortFrames.size(); ++button)
	{
		const UINT16 frame = static_cast<UINT16>(SortFrames[button] +
			(view.pressedSort == static_cast<std::int32_t>(button) ? SortPressed : 0));
		BltVideoObject(FRAME_BUFFER, buttons, frame, UI_CHARLIST.Region.x + SortX[button], UI_CHARLIST.Region.y + SortY,
			VO_BLT_SRCTRANSPARENCY, nullptr);
		Drawn.sortFrames[button] = frame;
	}

	// The rows (DisplayCharacterList): name, location, destination, assignment
	// (with the training bar under it) and the time left.
	const std::size_t rows = std::min({view.rowCount, view.rows.size(), FullEngineCoopClientMapTeamShown()});
	SetFont(COOP_TEAM_FONT);
	SetFontBackground(FONT_BLACK);
	SetFontShadow(DEFAULT_SHADOW);
	const PIXEL barColour = Get16BPPColor(FROMRGB(gGameExternalOptions.ubStatProgressBarsRed,
		gGameExternalOptions.ubStatProgressBarsGreen, gGameExternalOptions.ubStatProgressBarsBlue));
	for (std::size_t index = 0; index < rows; ++index)
	{
		const FullEngineCoopClientMapTeamRow& row = view.rows[index];
		auto& drawn = Drawn.rows[index];
		const UINT8 colour = FullEngineCoopClientMapTeamFontColour(row.colour);
		SetFontForeground(colour);
		(void)Column(row.name, UI_CHARLIST.xName, UI_CHARLIST.widthName, index);
		(void)Column(row.location, UI_CHARLIST.xLocation, UI_CHARLIST.widthLocation, index);
		if (row.destination != nullptr && row.destination[0] != L'\0')
			(void)Column(row.destination, UI_CHARLIST.xETA, UI_CHARLIST.widthETA, index);
		const UINT8 assignmentColour = row.assignmentRed ? FONT_RED : colour;
		SetFontForeground(assignmentColour);
		drawn.bar = -1;
		if (row.progressMax > 0)
		{
			// DrawAssignment's bar: stock's byte-wide width, hatched under the text.
			const UINT8 width = static_cast<UINT8>((UI_CHARLIST.widthAssignment * row.progress) / row.progressMax);
			const int bar = std::min<int>(width, UI_CHARLIST.widthAssignment);
			CHAR16 text[32];
			const std::size_t length = row.assignment == nullptr ? 0 : std::min(std::wcslen(row.assignment), std::size_t(31));
			std::copy(row.assignment, row.assignment + length, text);
			text[length] = L'\0';
			INT16 cx = 0, cy = 0;
			FindFontCenterCoordinates(static_cast<INT16>(UI_CHARLIST.xAssignment + 1),
				static_cast<INT16>(UI_CHARLIST.y + static_cast<INT16>(index) * RowHeight()),
				static_cast<INT16>(UI_CHARLIST.widthAssignment), static_cast<INT16>(RowHeight()), text, COOP_TEAM_FONT, &cx, &cy);
			SGPRect clip;
			clip.iTop = (cy + (UI_CHARLIST.yOffset * static_cast<int>(index) + 1)) - 1;
			clip.iBottom = clip.iTop + RowHeight();
			clip.iLeft = UI_CHARLIST.xAssignment + 2;
			clip.iRight = UI_CHARLIST.xAssignment + bar;
			UINT32 pitch = 0;
			UINT8* buffer = LockVideoSurface(FRAME_BUFFER, &pitch);
			if (buffer != nullptr)
			{
				Blt16BPPBufferHatchRectWithColor(reinterpret_cast<PIXEL*>(buffer), pitch, &clip, barColour);
				UnLockVideoSurface(FRAME_BUFFER);
			}
			drawn.bar = bar;
		}
		(void)Column(row.assignment, UI_CHARLIST.xAssignment, UI_CHARLIST.widthAssignment, index);
		const UINT8 departureColour = DepartureColour(row, colour);
		SetFontForeground(departureColour);
		(void)Column(row.departure, UI_CHARLIST.xTimeRemaining, UI_CHARLIST.widthTimeRemaining, index);

		Copy(drawn.name, row.name);
		Copy(drawn.assignment, row.assignment);
		Copy(drawn.location, row.location);
		Copy(drawn.destination, row.destination);
		Copy(drawn.departure, row.departure);
		drawn.colour = colour;
		drawn.assignmentColour = assignmentColour;
		drawn.departureColour = departureColour;
		drawn.arrow = row.arrow;
		drawn.asleep = row.asleep;
		drawn.glow = row.glow;
		drawn.sleepGlow = row.sleepGlow;
		drawn.contractGlow = row.contractGlow;
		drawn.assignGlow = row.assignGlow;
	}
	for (std::size_t index = rows; index < Drawn.rows.size(); ++index) Drawn.rows[index] = {};

	// The selected arrows (HandleDisplayOfSelectedMercArrows) and the sleep
	// icons (DisplayIconsForMercsAsleep), a row of Y_SIZE + 2 apart.
	const std::int32_t pitch = RowHeight() + 2;
	for (std::size_t index = 0; index < rows; ++index)
	{
		const std::int32_t top = UI_CHARLIST.y + static_cast<std::int32_t>(index) * pitch;
		if (view.rows[index].arrow)
			BltVideoObject(FRAME_BUFFER, arrow, 0, UI_CHARLIST.Region.x + 1, top - 1, VO_BLT_SRCTRANSPARENCY, nullptr);
		if (view.rows[index].asleep)
			BltVideoObject(FRAME_BUFFER, sleep, 0, UI_CHARLIST.xSleep + 2, top, VO_BLT_SRCTRANSPARENCY, nullptr);
	}

	// The cells' glows, a red box whose shade walks with stock's glow timer:
	// the rows getting a route plotted (HighLightDestLine), and the sleep,
	// contract and assignment cells (HighLightSleepLine,
	// ContractListRegionBoxGlow, HighLightAssignLine).
	const auto glowColumn = [&](bool FullEngineCoopClientMapTeamRow::*flag, std::int32_t shadeIndex, int x, int width)
		-> std::int32_t
	{
		bool any = false;
		for (std::size_t index = 0; index < rows; ++index) any = any || view.rows[index].*flag;
		if (!any) return -1;
		const std::int32_t shade = std::clamp(shadeIndex, 0, 10);
		const PIXEL glow = Get16BPPColor(FROMRGB(static_cast<UINT8>(25 * shade), 0, 0));
		UINT32 destPitch = 0;
		UINT8* buffer = LockVideoSurface(FRAME_BUFFER, &destPitch);
		if (buffer == nullptr) return -1;
		SetClippingRegionAndImageWidth(destPitch, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
		const int height = RowHeight() + 2;
		for (std::size_t index = 0; index < rows; ++index)
		{
			if (!(view.rows[index].*flag)) continue;
			const int r = static_cast<int>(index);
			const int y = (UI_CHARLIST.yOffset * r - 1) + (UI_CHARLIST.y + r * RowHeight());
			if (index == 0 || !(view.rows[index - 1].*flag)) LineDraw(TRUE, x, y, x + width, y, glow, buffer);
			if (index + 1 >= rows || !(view.rows[index + 1].*flag))
				LineDraw(TRUE, x, y + height, x + width, y + height, glow, buffer);
			LineDraw(TRUE, x, y, x, y + height, glow, buffer);
			LineDraw(TRUE, x + width, y, x + width, y + height, glow, buffer);
		}
		UnLockVideoSurface(FRAME_BUFFER);
		return shade;
	};
	Drawn.glow = glowColumn(&FullEngineCoopClientMapTeamRow::glow, view.glow, UI_CHARLIST.xETA, UI_CHARLIST.widthETA);
	Drawn.sleepGlow = glowColumn(&FullEngineCoopClientMapTeamRow::sleepGlow, view.sleepGlow, UI_CHARLIST.xSleep,
		UI_CHARLIST.widthSleep);
	Drawn.contractGlow = glowColumn(&FullEngineCoopClientMapTeamRow::contractGlow, view.contractGlow,
		UI_CHARLIST.xTimeRemaining, UI_CHARLIST.widthTimeRemaining);
	Drawn.assignGlow = glowColumn(&FullEngineCoopClientMapTeamRow::assignGlow, view.assignGlow,
		UI_CHARLIST.xAssignment, UI_CHARLIST.widthAssignment);
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	++Drawn.frames;
	Drawn.rowCount = rows;
}
