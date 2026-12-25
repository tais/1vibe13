#include "DedicatedCoopBook.h"
#include "DedicatedCoopMineFlags.h"

#include "DedicatedCoopSectorPicture.h"

#include "DedicatedCoopCampaignKnowledge.h"
#include "DedicatedCoopLandingZone.h"
#include "DedicatedCoopBattleEvents.h"

const std::vector<CoopSession::CoopBookChapterRow>& DedicatedCoopBookChapters()
{
	static const std::vector<CoopSession::CoopBookChapterRow> rows{
		{CoopSession::CoopBookChapter::BattleEvents, 50, &WriteDedicatedCoopBattleEvents},
		{CoopSession::CoopBookChapter::MineFlags, 200, &WriteDedicatedCoopMineFlags},
		{CoopSession::CoopBookChapter::SectorTerrain, 500, &WriteDedicatedCoopSectorPicture},
		{CoopSession::CoopBookChapter::Country, 300, WriteDedicatedCoopCountry},
	};
	return rows;
}

const std::vector<CoopSession::CoopBookOrderRow>& DedicatedCoopBookOrders()
{
	static const std::vector<CoopSession::CoopBookOrderRow> rows{
		{CoopSession::CoopCampaignLandingOrder, RunDedicatedCoopLandingZoneOrder},
	};
	return rows;
}
