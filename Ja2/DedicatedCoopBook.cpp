#include "DedicatedCoopBook.h"
#include "DedicatedCoopLaptopOrders.h"
#include "DedicatedCoopSections.h"

#include <Multiplayer/CoopCampaignSections.h>

const std::vector<CoopSession::CoopBookChapterRow>& DedicatedCoopBookChapters()
{
	static const std::vector<CoopSession::CoopBookChapterRow> rows{
		{CoopSession::CoopBookChapter::Campaign, 0, &WriteDedicatedCoopSections},
	};
	return rows;
}

const std::vector<CoopSession::CoopBookOrderRow>& DedicatedCoopBookOrders()
{
	static const std::vector<CoopSession::CoopBookOrderRow> rows = [] {
		std::vector<CoopSession::CoopBookOrderRow> all{
			{CoopSession::CoopCampaignHaveOrder, &RunDedicatedCoopSectionsHave},
		};
		for (const CoopSession::CoopBookOrderRow& order : DedicatedCoopLaptopOrders()) all.push_back(order);
		return all;
	}();
	return rows;
}
