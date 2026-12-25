#include "DedicatedCoopBook.h"
#include "DedicatedCoopBattleView.h"

const std::vector<CoopSession::CoopBookChapterRow>& DedicatedCoopBookChapters()
{
	static const std::vector<CoopSession::CoopBookChapterRow> rows{
		{CoopSession::CoopBookChapter::BattleView, 100, &WriteDedicatedCoopBattlePeople},
		{CoopSession::CoopBookChapter::BattleView, 0, &WriteDedicatedCoopBattlePointer},
	};
	return rows;
}

const std::vector<CoopSession::CoopBookOrderRow>& DedicatedCoopBookOrders()
{
	static const std::vector<CoopSession::CoopBookOrderRow> rows{
	};
	return rows;
}
