#include "CoopClientMessages.h"

#include "FullEngineCoopClientMessageLogPolicy.h"
#include "FullEngineCoopClientRuntime.h"

#include "Font Control.h"
#include "Render Dirty.h"
#include "local.h"
#include "message.h"
#include "vsurface.h"

#include <algorithm>
#include <array>
#include <cwchar>
#include <iterator>

namespace
{
FullEngineCoopClientMessageFeed Feed;
FullEngineCoopClientMapBeep MapBeep;
bool Open = false;
bool Hidden = false;

// Stock's rows keep 32 bits of time. The client's clock counts from the first
// frame, past any age stock compares with.
UINT32 LineClock() noexcept
{
	static const std::uint64_t start = FullEngineCoopClientMessageClock();
	return static_cast<UINT32>(FullEngineCoopClientMessageClock() - start) + 100000;
}

void Show(const CoopSession::CoopMessageLine& line, std::uint64_t sequence) noexcept
{
	std::array<CHAR16, CoopSession::CoopMessageLogLineUnits + 1> text{};
	std::copy_n(line.text.begin(), (std::min<std::size_t>)(line.length, line.text.size()), text.begin());
	// As ScreenMsg: its lines may beep, what a person says never does.
	if (line.route != CoopSession::CoopMessageRoute::MapList) fOkToBeepNewMessage = TRUE;
	SetTacticalMessageTag(static_cast<UINT32>(sequence));
	TacticalScreenMsg(line.color, line.priority, const_cast<STR16>(L"%ls"), text.data());
	SetTacticalMessageTag(0);
}
}

void RenderCoopClientMessages(std::uint64_t world, bool talking, bool overheadMap, bool newInventory) noexcept
{
	// The map screen is not shown: what arrives now is no news when it opens.
	MapBeep.close();
	const auto& runtime = GetFullEngineCoopClientRuntime();
	const CoopSession::CoopMessageHistory* const history = runtime.messageHistory();
	const FullEngineCoopClientLocalMessages* const local = runtime.localMessages();
	if (history == nullptr || local == nullptr) return;
	const UINT32 now = LineClock();
	if (!Open)
	{
		if (!Feed.open(*history, *local, world, FullEngineCoopClientMessageClock()))
		{
			if (Hidden) UnHideMessagesForStaticPresentation(now);
			Hidden = false;
			ClearTacticalMessageQueue();
		}
		Open = true;
	}
	(void)Feed.feed(*history, *local, talking, Show);
	const bool hide = talking || overheadMap;
	if (hide != Hidden)
	{
		if (hide) HideMessagesForStaticPresentation(now);
		else UnHideMessagesForStaticPresentation(now);
		Hidden = hide;
	}
	// Stock draws the rows it has, and then moves a waiting line up.
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	ExecuteVideoOverlays();
	ScrollStringForStaticPresentation(now, newInventory ? TRUE : FALSE);
}

void CloseCoopClientMessages() noexcept
{
	if (!Open) return;
	// Whether they are still wanted is known only when a view opens again.
	if (!Hidden) HideMessagesForStaticPresentation(LineClock());
	Hidden = true;
	Open = false;
	Feed.close(FullEngineCoopClientMessageClock());
}

void ClearCoopClientMessages(bool waitingToo) noexcept
{
	if (waitingToo) ClearTacticalMessageQueue();
	else ClearDisplayedListOfTacticalStrings();
}

void BeepForCoopClientMapMessages(bool mapShown) noexcept
{
	const CoopSession::CoopMessageHistory* const history = GetFullEngineCoopClientRuntime().messageHistory();
	if (!mapShown || history == nullptr) MapBeep.close();
	else if (MapBeep.observe(*history)) PlayNewMessageSound();
}

bool CaptureCoopClientMessages(FullEngineCoopClientMessageView& output) noexcept
{
	output = {};
	if (!Open) return false;
	if (Hidden) return true;
	for (std::size_t row = FullEngineCoopClientMessageViewLines; row-- > 0;)
	{
		const ScrollStringSt* const shown = GetTacticalMessageRow(static_cast<UINT8>(row));
		if (shown == nullptr || shown->pString16 == nullptr) continue;
		// The rows a long line was wrapped into are one line again.
		if (output.count == 0 || shown->fBeginningOfNewString)
		{
			output.sequences[output.count] = shown->uiTag;
			output.lines[output.count].color = static_cast<std::uint8_t>(shown->usColor);
			output.lines[output.count].priority = static_cast<std::uint8_t>(shown->uiFlags);
			++output.count;
		}
		CoopSession::CoopMessageLine& line = output.lines[output.count - 1];
		if (line.length != 0 && line.length < line.text.size() && line.text[line.length - 1] != u' ')
			line.text[line.length++] = u' ';
		for (const CHAR16* at = shown->pString16; *at != L'\0' && line.length < line.text.size(); ++at)
			line.text[line.length++] = static_cast<std::uint16_t>(*at);
	}
	return true;
}
