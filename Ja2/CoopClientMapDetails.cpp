#include "CoopClientMapDetails.h"

#include "CoopClientBook.h"
#include "CoopClientPlaceNames.h"

#include "types.h"
#include "mousesystem.h"
#include "Font Control.h"
#include "Font.h"
#include "Map Screen Interface Bottom.h"
#include "local.h"
#include "video.h"

#include <Multiplayer/CoopUnderground.h>

#include <string>
#include <vector>

using CoopSession::CoopBookChapter;

namespace
{
CoopSession::CoopMapDetails Details;
std::uint64_t DetailsChanges = 0;
bool DetailsKnown = false;

CoopClientMapMoneyDrawn Drawn;

// DisplayCurrentBalanceTitleForMapBottom's colour, and the figures'.
constexpr UINT8 TitleColour = 32 * 4 - 9, FigureColour = 183;

std::wstring Centred(const SGPRectangle& box, std::wstring text, UINT8 colour)
{
	CHAR16 line[128] = {};
	text.copy(line, 127);
	SetFont(COMPFONT);
	SetFontForeground(colour);
	SetFontBackground(FONT_BLACK);
	INT16 x = 0, y = 0;
	FindFontCenterCoordinates(static_cast<INT16>(box.x), static_cast<INT16>(box.y), static_cast<INT16>(box.width),
		static_cast<INT16>(box.height), line, COMPFONT, &x, &y);
	mprintf(x, y, L"%s", line);
	return text;
}
}

const CoopSession::CoopMapDetails* CoopClientMapDetails() noexcept
{
	try
	{
		const std::uint64_t changes = CoopClientBookChanges(CoopBookChapter::Country);
		if (DetailsChanges != changes)
		{
			DetailsChanges = changes;
			// Read once for each page; one that cannot be read tells nothing.
			CoopSession::CoopMapDetails read;
			const CoopSession::CoopBookPage* page = CoopClientBookPage(CoopBookChapter::Country, CoopSession::CoopMapDetailsPage);
			DetailsKnown = page != nullptr && CoopSession::ReadCoopMapDetails(page->bytes, read);
			Details = DetailsKnown ? read : CoopSession::CoopMapDetails{};
			std::vector<CoopSession::CoopUndergroundSector> below;
			page = CoopClientBookPage(CoopBookChapter::Country, CoopSession::CoopUndergroundPage);
			if (page != nullptr && !CoopSession::ReadCoopUnderground(page->bytes, below)) below.clear();
			TellStockWhatLiesBelow(below, Details);
		}
	}
	catch (...) { DetailsKnown = false; }
	return DetailsKnown ? &Details : nullptr;
}

void RenderCoopClientMapMoney(const CoopClientMapMoneyView& view) noexcept
{
	Drawn = {};
	try
	{
		const CoopSession::CoopMapDetails* const details = CoopClientMapDetails();
		SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
		if (view.incomeTitle) (void)Centred(UI_BOTTOM.Text.IncomeTitle, view.incomeTitle, TitleColour);
		if (view.expensesTitle) (void)Centred(UI_BOTTOM.Text.ExpensesTitle, view.expensesTitle, TitleColour);
		if (!details || !view.money) return;
		Drawn.income = Centred(UI_BOTTOM.Text.CurrentIncome, view.money(details->dailyIncome), FigureColour);
		// Stock paints what the day costs red.
		Drawn.expenses = Centred(UI_BOTTOM.Text.CurrentExpenses, view.money(details->dailyExpenses),
			details->dailyExpenses ? FONT_MCOLOR_LTRED : FigureColour);
	}
	catch (...) {}
}

const CoopClientMapMoneyDrawn& GetCoopClientMapMoneyDrawn() noexcept { return Drawn; }
