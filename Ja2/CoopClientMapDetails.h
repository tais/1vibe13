#ifndef COOP_CLIENT_MAP_DETAILS_H
#define COOP_CLIENT_MAP_DETAILS_H

#include <Multiplayer/CoopMapDetails.h>

#include <cstdint>
#include <string>

// Page 3 of the shared book's chapter Country on the client (Multiplayer/CoopMapDetails.h),
// and what stock's panel under the map shows of it.

// As the server last sent it, or null: nothing is known. The pointer holds until the next
// call. Stock's own tables of the lower sectors follow it and page 1
// (CoopClientPlaceNames.h), so this is asked on every frame of the map and of a sector.
const CoopSession::CoopMapDetails* CoopClientMapDetails() noexcept;

// DisplayProjectedDailyMineIncome and DisplayProjectedDailyExpenses, over the panel as it
// was just drawn.
struct CoopClientMapMoneyView
{
	const wchar_t* incomeTitle = nullptr;
	const wchar_t* expensesTitle = nullptr;
	std::wstring (*money)(std::int32_t) = nullptr;   // FormatMoney
};
void RenderCoopClientMapMoney(const CoopClientMapMoneyView& view) noexcept;

// What the last frame drew, for the probes.
struct CoopClientMapMoneyDrawn
{
	std::wstring income, expenses;
};
const CoopClientMapMoneyDrawn& GetCoopClientMapMoneyDrawn() noexcept;

#endif
