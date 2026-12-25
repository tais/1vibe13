#include "DedicatedCoopBook.h"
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
	static const std::vector<CoopSession::CoopBookOrderRow> rows{
		{CoopSession::CoopCampaignHaveOrder, &RunDedicatedCoopSectionsHave},
	};
	return rows;
}
