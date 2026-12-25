#include "DedicatedCoopBook.h"

#include "DedicatedCoopCampaignStart.h"

#include <Multiplayer/CoopCampaignStart.h>

const std::vector<CoopSession::CoopBookChapterRow>& DedicatedCoopBookChapters()
{
	static const std::vector<CoopSession::CoopBookChapterRow> rows{
		{CoopSession::CoopBookChapter::CampaignStart, 0, WriteDedicatedCoopCampaignStart},
		{CoopSession::CoopBookChapter::CampaignStart, 5000, WriteDedicatedCoopCampaignSettings},
	};
	return rows;
}

const std::vector<CoopSession::CoopBookOrderRow>& DedicatedCoopBookOrders()
{
	static const std::vector<CoopSession::CoopBookOrderRow> rows{
		{CoopSession::CoopCampaignStartReadyOrder, RunDedicatedCoopReadyToLand},
	};
	return rows;
}
