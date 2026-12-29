#include "FullEngineCoopClientMapPanel.h"

#include "Font Control.h"
#include "Game Clock.h"
#include "Interface.h"
#include "Map Screen Interface Bottom.h"
#include "Map Screen Interface Border.h"
#include "TextCatalog.h"
#include "Utilities.h"
#include "line.h"
#include "local.h"
#include "mapscreen.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "video.h"

#include <language.hpp>

#include <algorithm>
#include <cstdio>
#include <cwchar>
#include <string>

// The map's layout (mapscreen.cpp); the filter buttons' places live in it.
extern UILayout_Map UI_MAP;

namespace
{
enum class Load : std::uint8_t { NotTried, Ready, Failed };
Load PanelLoad = Load::NotTried;
UINT32 Panel = 0, Arrows = 0, Borders = 0, Letter = 0;
bool LetterLoaded = false;
FullEngineCoopClientMapPanelDrawn Drawn;

// Stock's time-compression arrow frames (LoadMapScreenInterfaceBottom's
// LoadButtonImage calls on map_screen_bottom_arrows.sti): grayed, normal, pressed.
constexpr UINT16 FasterGrayed = 10, FasterNormal = 1, FasterPressed = 3;
constexpr UINT16 SlowerGrayed = 9, SlowerNormal = 0, SlowerPressed = 2;
// Stock's message-scroll arrow frames (the same LoadButtonImage calls): grayed, normal, pressed.
constexpr UINT16 UpGrayed = 11, UpNormal = 4, UpPressed = 6;
constexpr UINT16 DownGrayed = 12, DownNormal = 5, DownPressed = 7;
constexpr UINT16 SliderFrame = 8;
// Stock's exit buttons (CreateButtonsForMapScreenInterfaceBottom's
// LoadButtonImage calls on map_border_buttons.sti), by
// FullEngineCoopClientMapExit: normal and pressed. None has a grayed frame,
// so stock's button system draws a disabled one normal and hatched.
constexpr std::array<UINT16, FullEngineCoopClientMapExitCount> ExitNormal{{6, 7, 18}}, ExitPressed{{15, 16, 19}};
// Stock's balance colours (DisplayCurrentBalanceTitleForMapBottom, DisplayCurrentBalanceForMapBottom).
constexpr UINT8 TitleColour = 32 * 4 - 9, BalanceColour = 183;
// The message list's font (Utils/Message.cpp MAP_SCREEN_MESSAGE_FONT) and the
// slider bar's rows and slider (MESSAGE_SCROLL_AREA_START_Y/END_Y, SLIDER_HEIGHT
// in Map Screen Interface Bottom.cpp; its columns are the exported
// MESSAGE_SCROLL_AREA_START_X/END_X).
#define COOP_MAP_MESSAGE_FONT TINYFONT1
constexpr std::int32_t MessageBarTopFromBottom = 90, MessageBarEndFromBottom = 32, MessageSlider = 11;
// The rows' text column, right of the list's left edge (DisplayStringsInMapScreenMessageList).
constexpr std::int32_t MessageTextIndent = 20;

// DisplayStringsInMapScreenMessageList's columns: the list's left edge and
// its clip's right edge; false before the interface width is known.
bool MessageColumns(std::int32_t& start, std::int32_t& end) noexcept
{
	if (isWidescreenUI()) { start = 0; end = 705; return true; }
	if (INTERFACE_WIDTH <= 330 || INTERFACE_WIDTH > SCREEN_WIDTH) return false;
	start = (SCREEN_WIDTH - INTERFACE_WIDTH) / 2;
	end = start + (INTERFACE_WIDTH - 330);
	return true;
}

bool LoadObject(const char* file, UINT32& handle) noexcept
{
	VOBJECT_DESC desc{};
	desc.fCreateFlags = VOBJECT_CREATE_FROMFILE;
	FilenameForBPP(const_cast<STR>(file), desc.ImageFile);
	return AddVideoObject(&desc, &handle) != FALSE;
}

// HandleLoadOfMapBottomGraphics's picture for each screen resolution.
const char* PanelFile() noexcept
{
	if (iResolution >= _640x480 && iResolution < _800x600) return "INTERFACE\\map_screen_bottom.sti";
	if (isWidescreenUI()) return "INTERFACE\\map_screen_bottom_1280x720.sti";
	if (iResolution < _1024x768) return "INTERFACE\\map_screen_bottom_800x600.sti";
	return "INTERFACE\\map_screen_bottom_1024x768.sti";
}

bool LoadPanel()
{
	// Pure coordinate set-up, as InitializeJA2 runs it. The filter buttons'
	// places (S6a) come from the map's frame (UI_MAP.BorderRegion, set when the
	// map loads, which the panel waits for) and, in the 1280x720 layout, from
	// the panel's.
	InitMapScreenInterfaceBottomCoords();
	InitMapBorderButtonCoordinates();
	LetterLoaded = LoadObject("INTERFACE\\newemail.sti", Letter);
	return LoadObject(PanelFile(), Panel) && LoadObject("INTERFACE\\map_screen_bottom_arrows.sti", Arrows) &&
		LoadObject("INTERFACE\\map_border_buttons.sti", Borders);
}

bool FrameSize(UINT16 frame, std::int32_t& width, std::int32_t& height) noexcept
{
	HVOBJECT object = nullptr;
	if (!GetVideoObject(&object, Arrows) || object == nullptr || object->pETRLEObject == nullptr ||
		frame >= object->usNumberOfObjects) return false;
	width = object->pETRLEObject[frame].usWidth;
	height = object->pETRLEObject[frame].usHeight;
	return true;
}

// An exit button's place (UI_BOTTOM.Button.Laptop, .Tactical, .Options).
const SGPPoint& ExitOrigin(std::size_t exit) noexcept
{
	return exit == 0 ? UI_BOTTOM.Button.Laptop : exit == 1 ? UI_BOTTOM.Button.Tactical : UI_BOTTOM.Button.Options;
}

// An exit button's region, as stock's QuickCreateButton defines it: from its
// place to the place plus the largest of its frames (LoadButtonImage's
// MaxWidth and MaxHeight, offsets included); MSYS regions include their last
// column and row.
bool ExitRegion(std::size_t exit, FullEngineCoopClientMapPanelRect& rect) noexcept
{
	HVOBJECT object = nullptr;
	if (exit >= FullEngineCoopClientMapExitCount || !GetVideoObject(&object, Borders) || object == nullptr ||
		object->pETRLEObject == nullptr) return false;
	std::int32_t width = 0, height = 0;
	for (const UINT16 frame : {ExitNormal[exit], ExitPressed[exit]})
	{
		if (frame >= object->usNumberOfObjects) return false;
		const ETRLEObject& picture = object->pETRLEObject[frame];
		width = std::max(width, static_cast<std::int32_t>(picture.usWidth + picture.sOffsetX));
		height = std::max(height, static_cast<std::int32_t>(picture.usHeight + picture.sOffsetY));
	}
	rect.x = ExitOrigin(exit).iX;
	rect.y = ExitOrigin(exit).iY;
	rect.width = width + 1;
	rect.height = height + 1;
	return width > 0 && height > 0;
}

// The buttons of the last frame that stock does not always have.
bool WeatherButton = false, DiseaseButton = false;

// A filter button's place (InitMapBorderButtonCoordinates). The weather's and
// the intel's stand in the row that begins at the disease button's, as many as
// there are (CreateButtonsForMapBorder).
SGPPoint FilterOrigin(FullEngineCoopClientMapFilter filter) noexcept
{
	constexpr INT32 Step = 43;
	const INT32 row = UI_MAP.Button.Disease.iX + (DiseaseButton ? Step : 0);
	switch (filter)
	{
		case FullEngineCoopClientMapFilter::Towns: return UI_MAP.Button.Town;
		case FullEngineCoopClientMapFilter::Mines: return UI_MAP.Button.Mine;
		case FullEngineCoopClientMapFilter::Teams: return UI_MAP.Button.Teams;
		case FullEngineCoopClientMapFilter::Militia: return UI_MAP.Button.Militia;
		case FullEngineCoopClientMapFilter::Airspace: return UI_MAP.Button.Airspace;
		case FullEngineCoopClientMapFilter::Weather: return {row, UI_MAP.Button.Weather_Y};
		case FullEngineCoopClientMapFilter::Intel: return {row + (WeatherButton ? Step : 0), UI_MAP.Button.Intel_Y};
		default: return UI_MAP.Button.Inventory;
	}
}

// A filter button's picture: an older sheet has none for the weather and intel,
// and stock then shows the airspace button's.
UINT16 FilterFrame(HVOBJECT borders, FullEngineCoopClientMapFilter filter, bool on) noexcept
{
	const UINT16 frame = FullEngineCoopClientMapFilters::frame(filter, on);
	return frame < borders->usNumberOfObjects ? frame
		: FullEngineCoopClientMapFilters::frame(FullEngineCoopClientMapFilter::Airspace, on);
}

// A filter button's region, as stock's QuickCreateButton defines it (see
// ExitRegion): from its place to the place plus the larger of its off and on
// frames.
bool FilterRegion(FullEngineCoopClientMapFilter filter, FullEngineCoopClientMapPanelRect& rect) noexcept
{
	HVOBJECT object = nullptr;
	if (filter >= FullEngineCoopClientMapFilter::Count || !GetVideoObject(&object, Borders) || object == nullptr ||
		object->pETRLEObject == nullptr || (filter == FullEngineCoopClientMapFilter::Weather && !WeatherButton)) return false;
	std::int32_t width = 0, height = 0;
	for (const bool on : {false, true})
	{
		const UINT16 frame = FilterFrame(object, filter, on);
		if (frame >= object->usNumberOfObjects) return false;
		const ETRLEObject& picture = object->pETRLEObject[frame];
		width = (std::max)(width, static_cast<std::int32_t>(picture.usWidth + picture.sOffsetX));
		height = (std::max)(height, static_cast<std::int32_t>(picture.usHeight + picture.sOffsetY));
	}
	rect.x = FilterOrigin(filter).iX;
	rect.y = FilterOrigin(filter).iY;
	rect.width = width + 1;
	rect.height = height + 1;
	return width > 0 && height > 0;
}

// DrawHatchOnButton: stock's black hatch over a disabled button's region,
// less the region's last column and row.
void Hatch(const FullEngineCoopClientMapPanelRect& rect) noexcept
{
	UINT32 pitch = 0;
	UINT8* const buffer = LockVideoSurface(FRAME_BUFFER, &pitch);
	if (buffer == nullptr) return;
	SetClippingRegionAndImageWidth(pitch, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
	SGPRect clip;
	clip.iLeft = rect.x;
	clip.iTop = rect.y;
	clip.iRight = rect.x + rect.width - 2;
	clip.iBottom = rect.y + rect.height - 2;
	Blt16BPPBufferHatchRect(reinterpret_cast<PIXEL*>(buffer), pitch, &clip);
	UnLockVideoSurface(FRAME_BUFFER);
}

// Stock's map clock box (INTERFACE_CLOCK_X/Y as InitializeSMPanelCoords sets
// them, CLOCK_AREA_WIDTH x CLOCK_AREA_HEIGHT).
FullEngineCoopClientMapPanelRect ClockBox() noexcept
{
	FullEngineCoopClientMapPanelRect box;
	box.x = isWidescreenUI() ? SCREEN_WIDTH - 86 : SCREEN_WIDTH - xResOffset - 86;
	box.y = SCREEN_HEIGHT - 24;
	box.width = CLOCK_AREA_WIDTH;
	box.height = CLOCK_AREA_HEIGHT;
	return box;
}

template <std::size_t Size>
void Copy(std::array<wchar_t, Size>& to, const wchar_t* from) noexcept
{
	to.fill(L'\0');
	if (from == nullptr) return;
	const std::size_t length = std::min(std::wcslen(from), to.size() - 1);
	std::copy(from, from + length, to.begin());
}

// Centred text in a box, as stock's FindFontCenterCoordinates + mprintf.
void Centred(const FullEngineCoopClientMapPanelRect& box, const wchar_t* text, UINT8 colour, UINT8 background) noexcept
{
	CHAR16 line[64];
	line[0] = L'\0';
	const std::size_t length = std::min(std::wcslen(text), std::size_t(63));
	std::copy(text, text + length, line);
	line[length] = L'\0';
	SetFont(COMPFONT);
	SetFontForeground(colour);
	SetFontBackground(background);
	INT16 x = 0, y = 0;
	FindFontCenterCoordinates(static_cast<INT16>(box.x), static_cast<INT16>(box.y), static_cast<INT16>(box.width),
		static_cast<INT16>(box.height), line, COMPFONT, &x, &y);
	mprintf(x, y, L"%s", line);
}

FullEngineCoopClientMapPanelRect Rect(const SGPRectangle& rectangle) noexcept
{
	FullEngineCoopClientMapPanelRect rect;
	rect.x = rectangle.x;
	rect.y = rectangle.y;
	rect.width = rectangle.width;
	rect.height = rectangle.height;
	return rect;
}

bool Inside(const FullEngineCoopClientMapPanelRect& rect, std::int32_t x, std::int32_t y) noexcept
{
	return rect.width > 0 && rect.height > 0 && x >= rect.x && y >= rect.y && x < rect.x + rect.width &&
		y < rect.y + rect.height;
}
}

bool FullEngineCoopClientMapPanelReady() noexcept
{
	if (PanelLoad == Load::NotTried)
	{
		PanelLoad = Load::Failed;
		try
		{
			if (LoadPanel()) PanelLoad = Load::Ready;
		}
		catch (...) {}
		if (PanelLoad != Load::Ready)
		{
			std::fputs("[co-op client] the stock map panel could not be loaded; time stays on the text screen's keys\n",
				stderr);
			std::fflush(stderr);
		}
	}
	return PanelLoad == Load::Ready;
}

bool FullEngineCoopClientMapPanelRegion(FullEngineCoopClientMapPanelHit part, FullEngineCoopClientMapPanelRect& rect) noexcept
{
	if (PanelLoad != Load::Ready) return false;
	switch (part)
	{
		case FullEngineCoopClientMapPanelHit::Panel:
			rect = Rect(UI_BOTTOM.Region);
			return true;
		case FullEngineCoopClientMapPanelHit::Speed:
			rect = Rect(UI_BOTTOM.Text.CompressTime);
			return true;
		case FullEngineCoopClientMapPanelHit::Clock:
			// CreateMouseRegionForPauseOfClock: the clock box grown by
			// CLOCK_REGION_OFFSET_X/Y on each side; MSYS regions include
			// their last column and row.
			rect = ClockBox();
			rect.x -= CLOCK_REGION_OFFSET_X;
			rect.y -= CLOCK_REGION_OFFSET_Y;
			rect.width += 2 * CLOCK_REGION_OFFSET_X + 1;
			rect.height += 2 * CLOCK_REGION_OFFSET_Y + 1;
			return true;
		case FullEngineCoopClientMapPanelHit::Faster:
			rect.x = UI_BOTTOM.Button.CompressTime.iX;
			rect.y = UI_BOTTOM.Button.CompressTime.iY;
			return FrameSize(FasterNormal, rect.width, rect.height);
		case FullEngineCoopClientMapPanelHit::Slower:
			rect.x = UI_BOTTOM.Button.CompressLess.iX;
			rect.y = UI_BOTTOM.Button.CompressLess.iY;
			return FrameSize(SlowerNormal, rect.width, rect.height);
		case FullEngineCoopClientMapPanelHit::MessageUp:
			rect.x = UI_BOTTOM.Button.ScrollUp.iX;
			rect.y = UI_BOTTOM.Button.ScrollUp.iY;
			return FrameSize(UpNormal, rect.width, rect.height);
		case FullEngineCoopClientMapPanelHit::MessageDown:
			rect.x = UI_BOTTOM.Button.ScrollDown.iX;
			rect.y = UI_BOTTOM.Button.ScrollDown.iY;
			return FrameSize(DownNormal, rect.width, rect.height);
		case FullEngineCoopClientMapPanelHit::MessageBar:
			// gMapMessageScrollBarRegion.
			// MSYS regions include their last column and row.
			rect.x = MESSAGE_SCROLL_AREA_START_X;
			rect.y = SCREEN_HEIGHT - MessageBarTopFromBottom;
			rect.width = MESSAGE_SCROLL_AREA_END_X - MESSAGE_SCROLL_AREA_START_X + 1;
			rect.height = MessageBarTopFromBottom - MessageBarEndFromBottom + 1;
			return rect.width > 0;
		case FullEngineCoopClientMapPanelHit::MessageList:
			// gMapMessageRegion.
			rect.x = UI_BOTTOM.Region.x + 16;
			rect.y = SCREEN_HEIGHT - MessageBarTopFromBottom - 16;
			rect.width = MESSAGE_SCROLL_AREA_END_X - 22 - rect.x + 1;
			rect.height = MessageBarTopFromBottom - MessageBarEndFromBottom + 28 + 1;
			return rect.width > 0;
		case FullEngineCoopClientMapPanelHit::Laptop:
			return ExitRegion(0, rect);
		case FullEngineCoopClientMapPanelHit::Tactical:
			return ExitRegion(1, rect);
		case FullEngineCoopClientMapPanelHit::Options:
			return ExitRegion(2, rect);
		case FullEngineCoopClientMapPanelHit::Towns:
		case FullEngineCoopClientMapPanelHit::Mines:
		case FullEngineCoopClientMapPanelHit::Teams:
		case FullEngineCoopClientMapPanelHit::Militia:
		case FullEngineCoopClientMapPanelHit::Airspace:
		case FullEngineCoopClientMapPanelHit::Items:
		case FullEngineCoopClientMapPanelHit::Weather:
		case FullEngineCoopClientMapPanelHit::Intel:
		{
			FullEngineCoopClientMapFilter filter = FullEngineCoopClientMapFilter::Count;
			return FullEngineCoopClientMapPanelFilterOf(part, filter) && FilterRegion(filter, rect);
		}
		case FullEngineCoopClientMapPanelHit::None:
			break;
	}
	return false;
}

std::size_t FullEngineCoopClientMapPanelMessageShown() noexcept
{
	return static_cast<std::size_t>(std::clamp(MAX_MESSAGES_ON_MAP_BOTTOM, 0,
		static_cast<int>(FullEngineCoopClientMapPanelMessageRows)));
}

std::int32_t FullEngineCoopClientMapPanelMessageWidth() noexcept
{
	// The width a row shows in: from the text column to the list's clip.
	// That is stock's MAP_LINE_WIDTH in the wide layout (685); in the others
	// stock wraps 20 px wider than its clip and cuts off a full row's end.
	std::int32_t start = 0, end = 0;
	return MessageColumns(start, end) ? end - (start + MessageTextIndent) : 0;
}

std::int32_t FullEngineCoopClientMapPanelTextWidth(const wchar_t* text, std::size_t length) noexcept
{
	CHAR16 line[256];
	length = text == nullptr ? 0 : std::min(length, std::size_t(255));
	std::copy(text, text + length, line);
	line[length] = L'\0';
	return StringPixLength(line, COOP_MAP_MESSAGE_FONT);
}

bool FullEngineCoopClientMapPanelMessageBar(std::int32_t& top, std::int32_t& height, std::int32_t& slider) noexcept
{
	if (PanelLoad != Load::Ready) return false;
	top = SCREEN_HEIGHT - MessageBarTopFromBottom;
	height = MessageBarTopFromBottom - MessageBarEndFromBottom + 1;  // MESSAGE_SCROLL_AREA_HEIGHT
	slider = MessageSlider;
	return true;
}

FullEngineCoopClientMapPanelHit FullEngineCoopClientMapPanelAt(std::int32_t x, std::int32_t y) noexcept
{
	FullEngineCoopClientMapPanelRect rect;
	// The filter buttons first: on the map's frame they lie outside the panel,
	// in the 1280x720 layout inside it.
	for (std::size_t index = 0; index < FullEngineCoopClientMapFilterCount; ++index)
	{
		const auto part = FullEngineCoopClientMapPanelFilterHit(static_cast<FullEngineCoopClientMapFilter>(index));
		if (FullEngineCoopClientMapPanelRegion(part, rect) && Inside(rect, x, y)) return part;
	}
	for (const auto part : {FullEngineCoopClientMapPanelHit::Faster, FullEngineCoopClientMapPanelHit::Slower,
			FullEngineCoopClientMapPanelHit::Speed, FullEngineCoopClientMapPanelHit::Clock, FullEngineCoopClientMapPanelHit::Laptop,
			FullEngineCoopClientMapPanelHit::Tactical, FullEngineCoopClientMapPanelHit::Options,
			FullEngineCoopClientMapPanelHit::MessageUp,
			FullEngineCoopClientMapPanelHit::MessageDown, FullEngineCoopClientMapPanelHit::MessageBar,
			FullEngineCoopClientMapPanelHit::MessageList, FullEngineCoopClientMapPanelHit::Panel})
		if (FullEngineCoopClientMapPanelRegion(part, rect) && Inside(rect, x, y)) return part;
	return FullEngineCoopClientMapPanelHit::None;
}

const FullEngineCoopClientMapPanelDrawn& GetFullEngineCoopClientMapPanelDrawn() noexcept
{
	return Drawn;
}

void RenderFullEngineCoopClientMapPanel(const FullEngineCoopClientMapPanelView& view) noexcept
{
	if (!FullEngineCoopClientMapPanelReady()) return;
	HVOBJECT panel = nullptr, arrows = nullptr, borders = nullptr;
	if (!GetVideoObject(&panel, Panel) || !GetVideoObject(&arrows, Arrows) || !GetVideoObject(&borders, Borders)) return;
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	BltVideoObject(FRAME_BUFFER, panel, 0, UI_BOTTOM.Region.x, UI_BOTTOM.Region.y, VO_BLT_SRCTRANSPARENCY, nullptr);

	// The arrows, as stock's buttons draw them.
	const UINT16 faster = !view.fasterEnabled ? FasterGrayed : view.fasterPressed ? FasterPressed : FasterNormal;
	const UINT16 slower = !view.slowerEnabled ? SlowerGrayed : view.slowerPressed ? SlowerPressed : SlowerNormal;
	BltVideoObject(FRAME_BUFFER, arrows, faster, UI_BOTTOM.Button.CompressTime.iX, UI_BOTTOM.Button.CompressTime.iY,
		VO_BLT_SRCTRANSPARENCY, nullptr);
	BltVideoObject(FRAME_BUFFER, arrows, slower, UI_BOTTOM.Button.CompressLess.iX, UI_BOTTOM.Button.CompressLess.iY,
		VO_BLT_SRCTRANSPARENCY, nullptr);

	// The exit buttons (S3e), as stock's buttons draw them: pressed while
	// held, and a disabled one normal with stock's hatch over it.
	std::array<UINT16, FullEngineCoopClientMapExitCount> exitFrames{};
	std::array<bool, FullEngineCoopClientMapExitCount> exitHatched{};
	for (std::size_t exit = 0; exit < FullEngineCoopClientMapExitCount; ++exit)
	{
		exitFrames[exit] = view.exitEnabled[exit] && view.exitPressed[exit] ? ExitPressed[exit] : ExitNormal[exit];
		BltVideoObject(FRAME_BUFFER, borders, exitFrames[exit], ExitOrigin(exit).iX, ExitOrigin(exit).iY,
			VO_BLT_SRCTRANSPARENCY, nullptr);
		FullEngineCoopClientMapPanelRect region;
		if (!view.exitEnabled[exit] && ExitRegion(exit, region))
		{
			Hatch(region);
			exitHatched[exit] = true;
		}
	}
	// Stock's letter (CheckForAndRenderNewMailOverlay): it goes down with the button and is
	// hatched like it.
	HVOBJECT letter = nullptr;
	if (view.newMail && LetterLoaded && GetVideoObject(&letter, Letter))
	{
		const std::int32_t x = ExitOrigin(0).iX + 7, y = ExitOrigin(0).iY + 6;
		const UINT16 down = exitFrames[0] == ExitPressed[0] ? 1 : 0;
		BltVideoObject(FRAME_BUFFER, letter, down, x + 1 + down, y + 1 + down, VO_BLT_SRCTRANSPARENCY, nullptr);
		if (!view.exitEnabled[0]) Hatch({x + 2, y + 1, 18, 10});
	}

	// The speed text between them (DisplayCompressMode), in a 33 x 13 box.
	const auto speedRow = i18n::GetCompiledTextPack().text(i18n::TextTableKey::TimeCompression, view.speedText);
	const std::wstring speed(speedRow.data(), speedRow.size());
	FullEngineCoopClientMapPanelRect speedBox = Rect(UI_BOTTOM.Text.CompressTime);
	speedBox.width = 33;
	speedBox.height = 13;
	Centred(speedBox, speed.c_str(), view.speedWhite ? FONT_WHITE : FONT_LTGREEN, FONT_BLACK);

	// The clock, "Day N, HH:MM", from the server's world time, with the label
	// stock's AdvanceClock writes into WORLDTIMESTR whenever time moves.
	const auto dayRow = i18n::GetCompiledTextPack().text(i18n::TextKey::GameClockDay);
	const std::wstring day(dayRow.data(), dayRow.size());
	CHAR16 clock[64];
	swprintf(clock, L"%s %u, %02u:%02u", day.c_str(), view.worldSeconds / NUM_SEC_IN_DAY,
		(view.worldSeconds / NUM_SEC_IN_HOUR) % 24u, (view.worldSeconds / NUM_SEC_IN_MIN) % 60u);
	// While the player's pause stands, stock's RenderClock writes "Game Paused" there (S5c).
	if (view.playerPaused)
	{
		const auto paused = i18n::GetCompiledTextPack().text(i18n::TextTableKey::PausedGame, 0);
		const std::size_t length = (std::min)(paused.size(), std::size_t(63));
		std::copy(paused.data(), paused.data() + length, clock);
		clock[length] = L'\0';
	}
	Centred(ClockBox(), clock, FONT_LTGREEN, FONT_MCOLOR_BLACK);

	// The balance and its title; the day's income and expenses are on another
	// page (CoopClientMapDetails.cpp).
	if (view.balanceTitle != nullptr)
		Centred(Rect(UI_BOTTOM.Text.BalanceTitle), view.balanceTitle, TitleColour, FONT_BLACK);
	if (view.balance != nullptr && view.balance[0] != L'\0')
		Centred(Rect(UI_BOTTOM.Text.CurrentBalance), view.balance, BalanceColour, FONT_BLACK);

	// The message list (DisplayStringsInMapScreenMessageList), its arrows as
	// stock's buttons draw them, and the slider (DisplayScrollBarSlider).
	// The filter buttons (S6a), as stock's buttons draw them: the filter's off
	// or on picture (BUTTON_NO_TOGGLE buttons show no pressed state), a
	// disabled one hatched.
	std::array<UINT16, FullEngineCoopClientMapFilterCount> filterFrames{};
	std::array<bool, FullEngineCoopClientMapFilterCount> filterHatched{};
	WeatherButton = view.weatherButton;
	DiseaseButton = view.diseaseButton;
	for (std::size_t index = 0; index < FullEngineCoopClientMapFilterCount; ++index)
	{
		const auto filter = static_cast<FullEngineCoopClientMapFilter>(index);
		if (filter == FullEngineCoopClientMapFilter::Weather && !WeatherButton) continue;
		filterFrames[index] = FilterFrame(borders, filter, view.filterOn[index]);
		BltVideoObject(FRAME_BUFFER, borders, filterFrames[index], FilterOrigin(filter).iX, FilterOrigin(filter).iY,
			VO_BLT_SRCTRANSPARENCY, nullptr);
		FullEngineCoopClientMapPanelRect region;
		if (!view.filterEnabled[index] && FilterRegion(filter, region))
		{
			Hatch(region);
			filterHatched[index] = true;
		}
	}

	std::int32_t messageStart = 0, messageEnd = 0;
	const bool columns = MessageColumns(messageStart, messageEnd);
	std::size_t drawn = 0;
	if (columns)
	{
		SetFontDestBuffer(FRAME_BUFFER, messageStart + 17, SCREEN_HEIGHT - 114, messageEnd, SCREEN_HEIGHT - 114 + 101, FALSE);
		SetFont(COOP_MAP_MESSAGE_FONT);
		SetFontBackground(FONT_BLACK);
		SetFontShadow(DEFAULT_SHADOW);
		std::int32_t y = SCREEN_HEIGHT - 103;
		const std::int32_t spacing = GetFontHeight(COOP_MAP_MESSAGE_FONT);
		for (; drawn < view.messageCount && drawn < view.messages.size(); ++drawn)
		{
			const FullEngineCoopClientMapPanelMessage& row = view.messages[drawn];
			if (row.text == nullptr) break;
			SetFontForeground(row.color);
			// The row as an argument, not as the format (a '%' in a message stays text).
			mprintf_coded(messageStart + MessageTextIndent, y, L"%ls", row.text);
			y += spacing;
		}
		SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	}
	const UINT16 up = !view.upEnabled ? UpGrayed : view.upPressed ? UpPressed : UpNormal;
	const UINT16 down = !view.downEnabled ? DownGrayed : view.downPressed ? DownPressed : DownNormal;
	BltVideoObject(FRAME_BUFFER, arrows, up, UI_BOTTOM.Button.ScrollUp.iX, UI_BOTTOM.Button.ScrollUp.iY,
		VO_BLT_SRCTRANSPARENCY, nullptr);
	BltVideoObject(FRAME_BUFFER, arrows, down, UI_BOTTOM.Button.ScrollDown.iX, UI_BOTTOM.Button.ScrollDown.iY,
		VO_BLT_SRCTRANSPARENCY, nullptr);
	std::int32_t sliderY = -1;
	if (view.sliderOffset >= 0)
	{
		sliderY = SCREEN_HEIGHT - MessageBarTopFromBottom + view.sliderOffset;
		BltVideoObject(FRAME_BUFFER, arrows, SliderFrame, MESSAGE_SCROLL_AREA_START_X + 2, sliderY,
			VO_BLT_SRCTRANSPARENCY, nullptr);
	}

	++Drawn.frames;
	Copy(Drawn.clock, clock);
	Copy(Drawn.speed, speed.c_str());
	Copy(Drawn.balance, view.balance);
	Drawn.fasterFrame = faster;
	Drawn.slowerFrame = slower;
	Drawn.upFrame = up;
	Drawn.downFrame = down;
	Drawn.sliderY = sliderY;
	for (std::size_t exit = 0; exit < FullEngineCoopClientMapExitCount; ++exit)
	{
		Drawn.exitFrames[exit] = exitFrames[exit];
		Drawn.exitHatched[exit] = exitHatched[exit];
	}
	for (std::size_t index = 0; index < FullEngineCoopClientMapFilterCount; ++index)
	{
		Drawn.filterFrames[index] = filterFrames[index];
		Drawn.filterHatched[index] = filterHatched[index];
	}
	Drawn.messageCount = drawn;
	for (std::size_t index = 0; index < Drawn.messages.size(); ++index)
		Copy(Drawn.messages[index], index < drawn ? view.messages[index].text : nullptr);
}
