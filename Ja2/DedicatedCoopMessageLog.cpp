#include "DedicatedCoopMessageLog.h"
#include "ScreenMessageObserver.h"

namespace
{
CoopSession::CoopMessageLogLedger* bound = nullptr;

using CoopSession::CoopMessageRoute;
static_assert(static_cast<UINT8>(CoopMessageRoute::MapList) == SCREEN_MESSAGE_MAP_LIST &&
	static_cast<UINT8>(CoopMessageRoute::MapListWithBeep) == SCREEN_MESSAGE_MAP_LIST_BEEP &&
	static_cast<UINT8>(CoopMessageRoute::TacticalAndMapList) == SCREEN_MESSAGE_TACTICAL_AND_MAP_LIST,
	"a line keeps the way stock got it");

void ObserveStockMessage(UINT16 color, UINT8 priority, const CHAR16* text)
{
	CoopSession::CoopMessageLine line;
	if (!bound || !MakeDedicatedCoopMessageLine(color, priority, text, line)) return;
	line.route = static_cast<CoopMessageRoute>(GetScreenMessageRoute());
	(void)bound->append(line);
}
}

bool MakeDedicatedCoopMessageLine(std::uint16_t color, std::uint8_t priority, const wchar_t* text,
	CoopSession::CoopMessageLine& output) noexcept
{
	if (!text || priority > CoopSession::MaximumCoopMessagePriority) return false;
	CoopSession::CoopMessageLine line;
	// Stock colours are font palette indices; anything wider is not one.
	line.color = color <= 0xFF ? static_cast<std::uint8_t>(color) : 0;
	line.priority = priority;
	for (std::size_t i = 0; text[i] && line.length < line.text.size(); ++i)
	{
		const auto unit = static_cast<std::uint32_t>(text[i]);
		line.text[line.length++] = unit > 0xFFFF || (unit >= 0xD800 && unit <= 0xDFFF) ? std::uint16_t('?')
			: static_cast<std::uint16_t>(unit);
	}
	if (!line.length) return false;
	output = line;
	return true;
}

void BindDedicatedCoopMessageLog(CoopSession::CoopMessageLogLedger& ledger) noexcept
{
	bound = &ledger;
	SetScreenMessageObserver(&ObserveStockMessage);
}

void UnbindDedicatedCoopMessageLog(CoopSession::CoopMessageLogLedger& ledger) noexcept
{
	if (bound != &ledger) return;
	SetScreenMessageObserver(nullptr);
	bound = nullptr;
}
