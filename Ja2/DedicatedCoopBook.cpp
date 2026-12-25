#include "DedicatedCoopBook.h"
#include "DedicatedCoopMercRecords.h"

const std::vector<CoopSession::CoopBookChapterRow>& DedicatedCoopBookChapters()
{
	static const std::vector<CoopSession::CoopBookChapterRow> rows{
		{CoopSession::CoopBookChapter::CampaignRules, 1000, &WriteDedicatedCoopCampaignRules},
		{CoopSession::CoopBookChapter::MercSheets, 100, &WriteDedicatedCoopMercSheets},
		{CoopSession::CoopBookChapter::MercItems, 100, &WriteDedicatedCoopMercItems},
	};
	return rows;
}

const std::vector<CoopSession::CoopBookOrderRow>& DedicatedCoopBookOrders()
{
	static const std::vector<CoopSession::CoopBookOrderRow> rows{
	};
	return rows;
}
