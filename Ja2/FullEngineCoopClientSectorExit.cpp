#include "FullEngineCoopClientSectorExit.h"

#include "CoopClientBook.h"
#include "types.h"
#include "mousesystem.h"

#include <algorithm>
#include <array>
#include <cwchar>

FullEngineCoopClientSectorExit& CoopClientSectorExit() noexcept
{
	static FullEngineCoopClientSectorExit exit;
	return exit;
}

bool TakeCoopClientSectorExitAnswer(const CoopSession::CoopBookAnswer& answer)
{
	return CoopClientSectorExit().take(answer);
}

bool AskCoopClientSectorExit(const CoopSession::CoopSectorExitOrder& wish, FullEngineCoopClientSectorExit::Place place) noexcept
{
	try
	{
		CoopSession::CoopBookWriter order;
		CoopSession::WriteCoopSectorExitOrder(wish, false, order);
		if (!SendCoopClientBookOrder(CoopSession::CoopSectorExitAskOrder, order)) return false;
		CoopClientSectorExit().asked(wish, place);
		return true;
	}
	catch (...) { return false; }
}

bool LeaveThroughCoopClientSectorExit() noexcept
{
	try
	{
		CoopSession::CoopBookWriter order;
		CoopSession::WriteCoopSectorExitOrder(CoopClientSectorExit().choice(), true, order);
		if (!SendCoopClientBookOrder(CoopSession::CoopSectorExitLeaveOrder, order)) return false;
		CoopClientSectorExit().left();
		return true;
	}
	catch (...) { return false; }
}

void DrawCoopClientExitHelp(const wchar_t* text, std::int32_t x, std::int32_t y) noexcept
{
	if (text == nullptr || text[0] == L'\0') return;
	std::array<CHAR16, 256> words{};
	const std::size_t length = (std::min)(std::wcslen(text), words.size() - 1);
	std::copy(text, text + length, words.begin());
	MOUSE_REGION region{};
	// Drawn afresh every frame, so there is no background to keep.
	region.uiFlags = MSYS_FASTHELP | MSYS_GOT_BACKGROUND;
	region.RegionTopLeftX = static_cast<INT16>(x);
	region.RegionTopLeftY = static_cast<INT16>(y);
	region.FastHelpText = words.data();
	DisplayFastHelp(&region);
}
