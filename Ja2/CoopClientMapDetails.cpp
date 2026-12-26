#include "CoopClientMapDetails.h"

#include "CoopClientBook.h"
#include "CoopClientPlaceNames.h"
#include "CoopClientRadar.h"
#include "CoopClientRadarPolicy.h"

#include "types.h"
#include "mousesystem.h"
#include "Campaign Types.h"
#include "Font Control.h"
#include "Font.h"
#include "Map Screen Interface Bottom.h"
#include "Radar Screen.h"
#include "Tactical Save.h"
#include "WCheck.h"
#include "WordWrap.h"
#include "local.h"
#include "strategicmap.h"
#include "video.h"
#include "vobject.h"

#include <cstdio>
#include <string>
#include <utility>

using CoopSession::CoopBookChapter;

namespace
{
CoopSession::CoopMapDetails Details;
std::uint64_t DetailsChanges = 0;
bool DetailsKnown = false;

CoopClientMapBottomDrawn Drawn;

// DisplayCurrentBalanceTitleForMapBottom's colour, and the figures'.
constexpr UINT8 TitleColour = 32 * 4 - 9, FigureColour = 183;

std::wstring Centred(const SGPRectangle& box, std::wstring text, UINT8 colour, INT32 longest = 0)
{
	if (text.empty()) return text;
	CHAR16 line[128] = {};
	text.copy(line, 127);
	if (longest) ReduceStringLength(line, longest, COMPFONT);
	SetFont(COMPFONT);
	SetFontForeground(colour);
	SetFontBackground(FONT_BLACK);
	INT16 x = 0, y = 0;
	FindFontCenterCoordinates(static_cast<INT16>(box.x), static_cast<INT16>(box.y), static_cast<INT16>(box.width),
		static_cast<INT16>(box.height), line, COMPFONT, &x, &y);
	mprintf(x, y, L"%s", line);
	return line;
}

// The picture stock's panel shows of a sector the team has been in: the same as in the
// sector itself, for the map the campaign uses there. Loaded once for each sector; the
// radar of the battlefield loads its own, so the handle is compared too.
bool DrawPicture(const CoopClientMapBottomView& view)
{
	static std::string shown;
	static UINT32 picture = 0;
	static bool missing = false;
	if (!GetSectorFlagStatus(view.x, view.y, view.z, SF_ALREADY_VISITED)) return false;
	const bool other = GetSectorFlagStatus(view.x, view.y, view.z, SF_USE_ALTERNATE_MAP) != FALSE;
	const std::string key = std::to_string(view.x) + "," + std::to_string(view.y) + "," + std::to_string(view.z) +
		(other ? "a" : "");
	if (key != shown || (!missing && GetRadarScreenBitmap() != picture))
	{
		CHAR8 file[64] = {};
		GetMapFileName(view.x, view.y, static_cast<INT8>(view.z), file, sizeof(file), FALSE, TRUE);
		missing = !LoadRadarScreenBitmap(file);
		picture = GetRadarScreenBitmap();
		shown = key;
		if (missing)
		{
			std::fprintf(stderr, "[co-op client] no radar picture for %s; the map shows none\n", file);
			std::fflush(stderr);
		}
	}
	if (missing || !picture) return false;
	SetObjectHandleShade(picture, CoopClientRadarNight(CoopClientNight(), view.z) ? 1 : 0);
	return BltVideoObjectFromIndex(FRAME_BUFFER, picture, 0, RADAR_WINDOW_STRAT_X, RADAR_WINDOW_STRAT_Y,
		VO_BLT_SRCTRANSPARENCY, nullptr) != FALSE;
}
}

const CoopSession::CoopMapDetails* CoopClientMapDetails() noexcept
{
	try
	{
		const CoopSession::CoopBookPage* const page = CoopClientBookPage(CoopBookChapter::Country, CoopSession::CoopMapDetailsPage);
		const std::uint64_t changes = CoopClientBookChanges(CoopBookChapter::Country);
		if (DetailsChanges != changes)
		{
			DetailsChanges = changes;
			// Read once for each page; one that cannot be read tells nothing.
			CoopSession::CoopMapDetails read;
			DetailsKnown = page != nullptr && CoopSession::ReadCoopMapDetails(page->bytes, read);
			Details = DetailsKnown ? std::move(read) : CoopSession::CoopMapDetails{};
			TellStockWhatLiesBelow(Details);
		}
	}
	catch (...) { DetailsKnown = false; }
	return DetailsKnown ? &Details : nullptr;
}

void RenderCoopClientMapBottom(const CoopClientMapBottomView& view) noexcept
{
	Drawn = {};
	try
	{
		const CoopSession::CoopMapDetails* const details = CoopClientMapDetails();
		SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
		if (view.incomeTitle) (void)Centred(UI_BOTTOM.Text.IncomeTitle, view.incomeTitle, TitleColour);
		if (view.expensesTitle) (void)Centred(UI_BOTTOM.Text.ExpensesTitle, view.expensesTitle, TitleColour);
		if (details && view.money)
		{
			Drawn.income = Centred(UI_BOTTOM.Text.CurrentIncome, view.money(details->dailyIncome), FigureColour);
			// Stock paints what the day costs red.
			Drawn.expenses = Centred(UI_BOTTOM.Text.CurrentExpenses, view.money(details->dailyExpenses),
				details->dailyExpenses ? FONT_MCOLOR_LTRED : FigureColour);
		}
		if (view.x < 1 || view.x > 16 || view.y < 1 || view.y > 16 || view.z > CoopSession::CoopMapDeepestLevel) return;
		Drawn.picture = DrawPicture(view);
		CHAR16 name[128] = {};
		GetSectorIDString(view.x, view.y, static_cast<INT8>(view.z), name, 128, TRUE);
		Drawn.sector = Centred(UI_BOTTOM.Text.LoadedSector, name, FigureColour, 80);
	}
	catch (...) {}
}

const CoopClientMapBottomDrawn& GetCoopClientMapBottomDrawn() noexcept { return Drawn; }
