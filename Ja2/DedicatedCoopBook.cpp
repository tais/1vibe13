#include "DedicatedCoopBook.h"

#include "DedicatedCoopSectorExit.h"

const std::vector<CoopSession::CoopBookChapterRow>& DedicatedCoopBookChapters()
{
	static const std::vector<CoopSession::CoopBookChapterRow> rows{
	};
	return rows;
}

const std::vector<CoopSession::CoopBookOrderRow>& DedicatedCoopBookOrders()
{
	static const std::vector<CoopSession::CoopBookOrderRow> rows{
		{CoopSession::CoopSectorExitAskOrder, &AskDedicatedCoopSectorExit},
		{CoopSession::CoopSectorExitLeaveOrder, &LeaveDedicatedCoopSector},
	};
	return rows;
}
