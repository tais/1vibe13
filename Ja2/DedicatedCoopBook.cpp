#include "DedicatedCoopBook.h"

#include "DedicatedCoopBattleMenus.h"

const std::vector<CoopSession::CoopBookChapterRow>& DedicatedCoopBookChapters()
{
	static const std::vector<CoopSession::CoopBookChapterRow> rows{
		{CoopSession::CoopBookChapter::BattleMenus, 200, WriteDedicatedCoopBattleMenus},
	};
	return rows;
}

const std::vector<CoopSession::CoopBookOrderRow>& DedicatedCoopBookOrders()
{
	static const std::vector<CoopSession::CoopBookOrderRow> rows{
		{CoopSession::CoopPersonLookOrder, RunDedicatedCoopPersonLook},
		{CoopSession::CoopSectorAssignOrder, RunDedicatedCoopSectorAssign},
	};
	return rows;
}
