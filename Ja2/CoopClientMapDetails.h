#ifndef COOP_CLIENT_MAP_DETAILS_H
#define COOP_CLIENT_MAP_DETAILS_H

#include <Multiplayer/CoopMapDetails.h>

#include <cstdint>
#include <string>

// Page 1 of the shared book's chapter Country on the client (Multiplayer/CoopMapDetails.h),
// and what stock's panel under the map shows of it.

// As the server last sent it, or null: nothing is known. The pointer holds until the next
// call. Stock's own tables of the lower sectors follow it (CoopClientPlaceNames.h).
const CoopSession::CoopMapDetails* CoopClientMapDetails() noexcept;

// DrawNameOfLoadedSector, DisplayProjectedDailyMineIncome, DisplayProjectedDailyExpenses
// and the small picture of the selected sector, over the panel as it was just drawn.
struct CoopClientMapBottomView
{
	std::uint8_t x = 0, y = 0, z = 0;      // the selected sector
	const wchar_t* incomeTitle = nullptr;
	const wchar_t* expensesTitle = nullptr;
	std::wstring (*money)(std::int32_t) = nullptr;   // FormatMoney
};
void RenderCoopClientMapBottom(const CoopClientMapBottomView& view) noexcept;

// What the last frame drew, for the probes.
struct CoopClientMapBottomDrawn
{
	std::wstring sector, income, expenses;
	bool picture = false;
};
const CoopClientMapBottomDrawn& GetCoopClientMapBottomDrawn() noexcept;

#endif
