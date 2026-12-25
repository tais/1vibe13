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
#include "DedicatedCoopBattleEvents.h"
#include "DedicatedCoopSquadOrders.h"

#include "DedicatedCoopCampaignStart.h"

#include <Multiplayer/CoopCampaignStart.h>

#include "DedicatedCoopAtmosphere.h"

#include "DedicatedCoopAssignments.h"

#include <Multiplayer/CoopAssignments.h>

#include "DedicatedCoopSkills.h"
#include "DedicatedCoopBattleView.h"

const std::vector<CoopSession::CoopBookChapterRow>& DedicatedCoopBookChapters()
{
	static const std::vector<CoopSession::CoopBookChapterRow> rows{
		{CoopSession::CoopBookChapter::CampaignStart, 0, WriteDedicatedCoopCampaignStart},
		{CoopSession::CoopBookChapter::CampaignStart, 5000, WriteDedicatedCoopCampaignSettings},
		{CoopSession::CoopBookChapter::SquadOrders, 0, &WriteDedicatedCoopSquadOrders},
		{CoopSession::CoopBookChapter::BattleEvents, 50, &WriteDedicatedCoopBattleEvents},
		{CoopSession::CoopBookChapter::MineFlags, 200, &WriteDedicatedCoopMineFlags},
		{CoopSession::CoopBookChapter::SectorTerrain, 500, &WriteDedicatedCoopSectorPicture},
		{CoopSession::CoopBookChapter::Country, 300, WriteDedicatedCoopCountry},
		{CoopSession::CoopBookChapter::Saves, 500, &WriteDedicatedCoopSaves},
		{CoopSession::CoopBookChapter::Chat, 200, &WriteDedicatedCoopChat},
		{CoopSession::CoopBookChapter::Players, 500, &WriteDedicatedCoopPlayers},
		{CoopSession::CoopBookChapter::Options, 200, &WriteDedicatedCoopOptions},
		{CoopSession::CoopBookChapter::Atmosphere, 100, WriteDedicatedCoopAtmosphere},
		{CoopSession::CoopBookChapter::Assignments, 250, WriteDedicatedCoopAssignments},
		{CoopSession::CoopBookChapter::Skills, 0, &WriteDedicatedCoopSkills},
		{CoopSession::CoopBookChapter::BattleView, 100, &WriteDedicatedCoopBattlePeople},
		{CoopSession::CoopBookChapter::BattleView, 0, &WriteDedicatedCoopBattlePointer},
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
		{CoopSession::CoopSquadOrder::Group, &RunDedicatedCoopGroupOrder},
		{CoopSession::CoopSquadOrder::Exchange, &RunDedicatedCoopExchange},
		{CoopSession::CoopSquadOrder::MilitiaAsk, &AskDedicatedCoopMilitia},
		{CoopSession::CoopSquadOrder::Militia, &RunDedicatedCoopMilitia},
		{CoopSession::CoopSquadOrder::TurnMode, &RunDedicatedCoopTurnMode},
		{CoopSession::CoopSquadOrder::Pause, &RunDedicatedCoopPlayerPause},
		{CoopSession::CoopSquadOrder::EndTurnQuietly, &RunDedicatedCoopEndTurnQuietly},
		{CoopSession::CoopCampaignStartReadyOrder, RunDedicatedCoopReadyToLand},
		{CoopSession::CoopAssignWorkOrder, RunDedicatedCoopAssignOrder},
		{CoopSession::CoopAssignReplyOrder, RunDedicatedCoopAssignReply},
		{CoopSession::CoopSkillOrder::Look, &LookAtDedicatedCoopSkills},
		{CoopSession::CoopSkillOrder::Use, &UseDedicatedCoopSkill},
		{CoopSession::CoopSkillOrder::Display, &ShowDedicatedCoopDisplay},
		{CoopSession::CoopSkillOrder::Plan, &PlanDedicatedCoopFortification},
		{CoopSession::CoopSkillOrder::Ahead, &ActDedicatedCoopAhead},
		{CoopSession::CoopSkillOrder::Robot, &EquipDedicatedCoopRobot},
	};
	return rows;
}
