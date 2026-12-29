#include "DedicatedCoopOptions.h"

#include "CoopSharedOptions.h"
#include "DedicatedCoopPlayers.h"
#include "Font Control.h"
#include "message.h"

#include <string>

using CoopSession::CoopBookOutcome;
using CoopSession::MakeCoopBookAnswer;

void WriteDedicatedCoopOptions(const CoopSession::CoopBookView&, CoopSession::CoopBookPublisher& book)
{
	CoopSession::CoopBookWriter page;
	CoopSession::WriteCoopSharedOptions(CoopSharedOptionsNow(), page);
	book.write(CoopSession::CoopBookChapter::Options, 0, page.bytes());
}

CoopSession::CoopBookAnswer RunDedicatedCoopSharedOption(const CoopSession::CoopBookView& view,
	const CoopSession::CoopBookOrder& order)
{
	CoopSession::CoopSharedOption option{};
	bool on = false;
	if (!CoopSession::ReadCoopSharedOptionOrder(order.bytes, option, on)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
	const CoopSharedOptionRow& row = CoopSharedOptionRows[static_cast<std::size_t>(option)];
	if ((gGameSettings.fOptions[row.option] != FALSE) == on) return MakeCoopBookAnswer(CoopBookOutcome::Applied);
	gGameSettings.fOptions[row.option] = on ? TRUE : FALSE;
	// So that it is still so the next evening.
	(void)SaveGameSettings();
	const std::wstring line = DedicatedCoopPlayerName(view.player) + (on ? L" turned on " : L" turned off ") + row.name + L".";
	PrivateScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, line.c_str());
	return MakeCoopBookAnswer(CoopBookOutcome::Applied);
}
