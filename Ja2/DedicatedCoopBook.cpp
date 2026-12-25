#include "DedicatedCoopBook.h"
#include "DedicatedCoopMapBoxes.h"

#include <Multiplayer/CoopMapBoxes.h>

const std::vector<CoopSession::CoopBookChapterRow>& DedicatedCoopBookChapters()
{
	static const std::vector<CoopSession::CoopBookChapterRow> rows{
		{CoopSession::CoopBookChapter::MapBoxes, 250, &WriteDedicatedCoopMapBoxes},
	};
	return rows;
}

const std::vector<CoopSession::CoopBookOrderRow>& DedicatedCoopBookOrders()
{
	static const std::vector<CoopSession::CoopBookOrderRow> rows{
		{CoopSession::CoopMapBoxesAnswerUpdate, &AnswerDedicatedCoopUpdateBox},
		{CoopSession::CoopMapBoxesAskToDismiss, &AskDedicatedCoopDismissal},
		{CoopSession::CoopMapBoxesAnswerGear, &AnswerDedicatedCoopLeavingGear},
	};
	return rows;
}
