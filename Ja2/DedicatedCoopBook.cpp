#include "DedicatedCoopBook.h"
#include "DedicatedCoopMineFlags.h"

#include "DedicatedCoopSectorPicture.h"

#include "DedicatedCoopCampaignKnowledge.h"
#include "DedicatedCoopLandingZone.h"
#include "DedicatedCoopOptions.h"
#include "DedicatedCoopPlayers.h"
#include "DedicatedCoopSaves.h"

#include <Multiplayer/CoopOptions.h>
#include <Multiplayer/CoopPlayers.h>
#include <Multiplayer/CoopSaves.h>

const std::vector<CoopSession::CoopBookChapterRow>& DedicatedCoopBookChapters()
{
	static const std::vector<CoopSession::CoopBookChapterRow> rows{
		{CoopSession::CoopBookChapter::MineFlags, 200, &WriteDedicatedCoopMineFlags},
		{CoopSession::CoopBookChapter::SectorTerrain, 500, &WriteDedicatedCoopSectorPicture},
		{CoopSession::CoopBookChapter::Country, 300, WriteDedicatedCoopCountry},
		{CoopSession::CoopBookChapter::Saves, 500, &WriteDedicatedCoopSaves},
		{CoopSession::CoopBookChapter::Chat, 200, &WriteDedicatedCoopChat},
		{CoopSession::CoopBookChapter::Players, 500, &WriteDedicatedCoopPlayers},
		{CoopSession::CoopBookChapter::Options, 200, &WriteDedicatedCoopOptions},
	};
	return rows;
}

const std::vector<CoopSession::CoopBookOrderRow>& DedicatedCoopBookOrders()
{
	static const std::vector<CoopSession::CoopBookOrderRow> rows{
		{CoopSession::CoopCampaignLandingOrder, RunDedicatedCoopLandingZoneOrder},
		{CoopSession::CoopSaveOrder, &RunDedicatedCoopSave},
		{CoopSession::CoopLoadOrder, &RunDedicatedCoopLoad},
		{CoopSession::CoopLoadAnswerOrder, &RunDedicatedCoopLoadAnswer},
		{CoopSession::CoopChatSayOrder, &RunDedicatedCoopChatSay},
		{CoopSession::CoopPlayerNameOrder, &RunDedicatedCoopPlayerName},
		{CoopSession::CoopSharedOptionOrder, &RunDedicatedCoopSharedOption},
	};
	return rows;
}
