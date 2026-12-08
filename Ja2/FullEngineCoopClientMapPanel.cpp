#include "FullEngineCoopClientMapPanel.h"

#include "Font Control.h"
#include "Game Clock.h"
#include "Map Screen Interface Bottom.h"
#include "TextCatalog.h"
#include "Utilities.h"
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


namespace
{
enum class Load : std::uint8_t { NotTried, Ready, Failed };
Load PanelLoad = Load::NotTried;
UINT32 Panel = 0, Arrows = 0;
FullEngineCoopClientMapPanelDrawn Drawn;

// Stock's time-compression arrow frames (LoadMapScreenInterfaceBottom's
// LoadButtonImage calls on map_screen_bottom_arrows.sti): grayed, normal, pressed.
constexpr UINT16 FasterGrayed = 10, FasterNormal = 1, FasterPressed = 3;
constexpr UINT16 SlowerGrayed = 9, SlowerNormal = 0, SlowerPressed = 2;
// Stock's balance colours (DisplayCurrentBalanceTitleForMapBottom, DisplayCurrentBalanceForMapBottom).
constexpr UINT8 TitleColour = 32 * 4 - 9, BalanceColour = 183;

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
	// Pure coordinate set-up, as InitializeJA2 runs it.
	InitMapScreenInterfaceBottomCoords();
	return LoadObject(PanelFile(), Panel) && LoadObject("INTERFACE\\map_screen_bottom_arrows.sti", Arrows);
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

void Copy(std::array<wchar_t, 64>& to, const wchar_t* from) noexcept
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
		case FullEngineCoopClientMapPanelHit::Faster:
			rect.x = UI_BOTTOM.Button.CompressTime.iX;
			rect.y = UI_BOTTOM.Button.CompressTime.iY;
			return FrameSize(FasterNormal, rect.width, rect.height);
		case FullEngineCoopClientMapPanelHit::Slower:
			rect.x = UI_BOTTOM.Button.CompressLess.iX;
			rect.y = UI_BOTTOM.Button.CompressLess.iY;
			return FrameSize(SlowerNormal, rect.width, rect.height);
		case FullEngineCoopClientMapPanelHit::None:
			break;
	}
	return false;
}

FullEngineCoopClientMapPanelHit FullEngineCoopClientMapPanelAt(std::int32_t x, std::int32_t y) noexcept
{
	FullEngineCoopClientMapPanelRect rect;
	for (const auto part : {FullEngineCoopClientMapPanelHit::Faster, FullEngineCoopClientMapPanelHit::Slower,
			FullEngineCoopClientMapPanelHit::Speed, FullEngineCoopClientMapPanelHit::Panel})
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
	HVOBJECT panel = nullptr, arrows = nullptr;
	if (!GetVideoObject(&panel, Panel) || !GetVideoObject(&arrows, Arrows)) return;
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	BltVideoObject(FRAME_BUFFER, panel, 0, UI_BOTTOM.Region.x, UI_BOTTOM.Region.y, VO_BLT_SRCTRANSPARENCY, nullptr);

	// The arrows, as stock's buttons draw them.
	const UINT16 faster = !view.fasterEnabled ? FasterGrayed : view.fasterPressed ? FasterPressed : FasterNormal;
	const UINT16 slower = !view.slowerEnabled ? SlowerGrayed : view.slowerPressed ? SlowerPressed : SlowerNormal;
	BltVideoObject(FRAME_BUFFER, arrows, faster, UI_BOTTOM.Button.CompressTime.iX, UI_BOTTOM.Button.CompressTime.iY,
		VO_BLT_SRCTRANSPARENCY, nullptr);
	BltVideoObject(FRAME_BUFFER, arrows, slower, UI_BOTTOM.Button.CompressLess.iX, UI_BOTTOM.Button.CompressLess.iY,
		VO_BLT_SRCTRANSPARENCY, nullptr);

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
	Centred(ClockBox(), clock, FONT_LTGREEN, FONT_MCOLOR_BLACK);

	// The balance and its title. Income and expenses are not replicated, so
	// their boxes stay empty.
	if (view.balanceTitle != nullptr)
		Centred(Rect(UI_BOTTOM.Text.BalanceTitle), view.balanceTitle, TitleColour, FONT_BLACK);
	if (view.balance != nullptr && view.balance[0] != L'\0')
		Centred(Rect(UI_BOTTOM.Text.CurrentBalance), view.balance, BalanceColour, FONT_BLACK);

	++Drawn.frames;
	Copy(Drawn.clock, clock);
	Copy(Drawn.speed, speed.c_str());
	Copy(Drawn.balance, view.balance);
	Drawn.fasterFrame = faster;
	Drawn.slowerFrame = slower;
}
