#include "DedicatedCoopBook.h"

#include "DedicatedCoopRoutes.h"

const std::vector<CoopSession::CoopBookChapterRow>& DedicatedCoopBookChapters()
{
	static const std::vector<CoopSession::CoopBookChapterRow> rows{
		{CoopSession::CoopBookChapter::Routes, 100, &WriteDedicatedCoopRoutes},
		{CoopSession::CoopBookChapter::Routes, 100, &WriteDedicatedCoopTownsMilitia},
	};
	return rows;
}

const std::vector<CoopSession::CoopBookOrderRow>& DedicatedCoopBookOrders()
{
	static const std::vector<CoopSession::CoopBookOrderRow> rows{
		{CoopSession::CoopRouteOrderKind, &RunDedicatedCoopRouteOrder},
		{CoopSession::CoopSquadSplitOrderKind, &RunDedicatedCoopSquadSplitOrder},
		{CoopSession::CoopTownMilitiaOrderKind, &RunDedicatedCoopTownMilitiaOrder},
	};
	return rows;
}
