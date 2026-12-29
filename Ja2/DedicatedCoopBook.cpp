#include "DedicatedCoopBook.h"
#include "DedicatedCoopMercRecords.h"
#include "DedicatedCoopVehicles.h"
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
#include "DedicatedCoopSectorExit.h"
#include "DedicatedCoopSquadOrders.h"
#include "DedicatedCoopCampaignStart.h"
#include <Multiplayer/CoopCampaignStart.h>
#include "DedicatedCoopAtmosphere.h"
#include "DedicatedCoopAssignments.h"
#include <Multiplayer/CoopAssignments.h>
#include "DedicatedCoopSkills.h"
#include "DedicatedCoopItemGestures.h"
#include "DedicatedCoopBattleView.h"
#include "DedicatedCoopScenes.h"
#include <Multiplayer/CoopScenes.h>
#include "DedicatedCoopRoutes.h"
#include "DedicatedCoopShop.h"
#include "DedicatedCoopSpeech.h"
#include "DedicatedCoopBattleMenus.h"
#include "DedicatedCoopMapBoxes.h"
#include "DedicatedCoopMapDetails.h"
#include "DedicatedCoopWorldUse.h"
#include "DedicatedCoopMapCharacter.h"
#include "DedicatedCoopMapColours.h"
#include "DedicatedCoopUnderground.h"
#include <Multiplayer/CoopMapBoxes.h>
#include "DedicatedCoopMapInventory.h"
#include <Multiplayer/CoopMapInventory.h>

#include "DedicatedCoopLaptopOrders.h"
#include "DedicatedCoopSections.h"
#include <Multiplayer/CoopCampaignSections.h>
#include <Multiplayer/CoopLaptopOrders.h>

#include "DedicatedCoopAutoResolve.h"
#include "DedicatedCoopPlacement.h"
#include <Multiplayer/CoopAutoResolve.h>
#include <Multiplayer/CoopPlacement.h>

using CoopSession::CoopAutoResolveOrder;
using CoopSession::CoopAutoResolveOrderKind;
using CoopSession::CoopBookChapter;
using CoopSession::CoopPlacementOrder;
using CoopSession::CoopPlacementOrderKind;

bool DedicatedCoopOrderGoesWith(CoopBookChapter window, std::uint16_t kind) noexcept
{
	using CoopSession::CoopLaptopOrder;
	const CoopBookChapter chapter = CoopSession::CoopBookOrderChapter(kind);
	return chapter == window || chapter == CoopBookChapter::Chat || chapter == CoopBookChapter::Players ||
		chapter == CoopBookChapter::Options || kind == CoopSession::CoopLoadAnswerOrder ||
		chapter == CoopBookChapter::Campaign || kind == CoopLaptopOrderKind(CoopLaptopOrder::Seen) ||
		kind == CoopLaptopOrderKind(CoopLaptopOrder::Mail) || kind == CoopLaptopOrderKind(CoopLaptopOrder::ReadFile);
}

const std::vector<CoopSession::CoopBookChapterRow>& DedicatedCoopBookChapters()
{
	static const std::vector<CoopSession::CoopBookChapterRow> rows{
		{CoopSession::CoopBookChapter::CampaignRules, 1000, &WriteDedicatedCoopCampaignRules},
		{CoopSession::CoopBookChapter::MercSheets, 100, &WriteDedicatedCoopMercSheets},
		{CoopSession::CoopBookChapter::MercItems, 100, &WriteDedicatedCoopMercItems},
		{CoopSession::CoopBookChapter::TurnBar, 100, &WriteDedicatedCoopTurnBar},
		{CoopBookChapter::AutoResolve, 0, WriteDedicatedCoopAutoResolve},
		{CoopBookChapter::Placement, 0, WriteDedicatedCoopPlacement},
		{CoopSession::CoopBookChapter::Scenes, 250, &WriteDedicatedCoopScenes},
		{CoopSession::CoopBookChapter::Vehicles, 500, WriteDedicatedCoopVehicles},
		{CoopSession::CoopBookChapter::CampaignStart, 0, WriteDedicatedCoopCampaignStart},
		{CoopSession::CoopBookChapter::CampaignStart, 5000, WriteDedicatedCoopCampaignSettings},
		{CoopSession::CoopBookChapter::SquadOrders, 0, &WriteDedicatedCoopSquadOrders},
		{CoopSession::CoopBookChapter::BattleEvents, 50, &WriteDedicatedCoopBattleEvents},
		{CoopSession::CoopBookChapter::MineFlags, 200, &WriteDedicatedCoopMineFlags},
		{CoopSession::CoopBookChapter::SectorTerrain, 500, &WriteDedicatedCoopSectorPicture},
		{CoopSession::CoopBookChapter::Country, 300, WriteDedicatedCoopCountry},
		{CoopSession::CoopBookChapter::Country, 300, WriteDedicatedCoopUnderground},
		{CoopSession::CoopBookChapter::Country, 500, WriteDedicatedCoopMapDetails},
		{CoopSession::CoopBookChapter::Country, 5000, WriteDedicatedCoopMapColours},
		{CoopSession::CoopBookChapter::Saves, 500, &WriteDedicatedCoopSaves},
		{CoopSession::CoopBookChapter::Chat, 200, &WriteDedicatedCoopChat},
		{CoopSession::CoopBookChapter::Players, 500, &WriteDedicatedCoopPlayers},
		{CoopSession::CoopBookChapter::Options, 200, &WriteDedicatedCoopOptions},
		{CoopSession::CoopBookChapter::Atmosphere, 100, WriteDedicatedCoopAtmosphere},
		{CoopSession::CoopBookChapter::Assignments, 250, WriteDedicatedCoopAssignments},
		{CoopSession::CoopBookChapter::Skills, 0, &WriteDedicatedCoopSkills},
		{CoopSession::CoopBookChapter::BattleView, 100, &WriteDedicatedCoopBattlePeople},
		{CoopSession::CoopBookChapter::BattleView, 0, &WriteDedicatedCoopBattlePointer},
		{CoopSession::CoopBookChapter::Routes, 100, &WriteDedicatedCoopRoutes},
		{CoopSession::CoopBookChapter::Routes, 100, &WriteDedicatedCoopTownsMilitia},
		{CoopSession::CoopBookChapter::Speech, 0, &WriteDedicatedCoopSpeech},
		{CoopSession::CoopBookChapter::Shop, 0, &WriteDedicatedCoopShop},
		{CoopSession::CoopBookChapter::BattleMenus, 200, WriteDedicatedCoopBattleMenus},
		{CoopSession::CoopBookChapter::MapBoxes, 250, &WriteDedicatedCoopMapBoxes},
		{CoopSession::CoopBookChapter::MapInventory, 250, &WriteDedicatedCoopMapInventory},
		{CoopSession::CoopBookChapter::WorldUse, 100, &WriteDedicatedCoopWorldUse},
		{CoopSession::CoopBookChapter::MapCharacter, 250, &WriteDedicatedCoopMapCharacter},
		{CoopSession::CoopBookChapter::Campaign, 0, &WriteDedicatedCoopSections},
	};
	return rows;
}

namespace
{
// The laptop's orders are a list of their own (DedicatedCoopLaptopOrders.cpp).
std::vector<CoopSession::CoopBookOrderRow> WithLaptopOrders(std::vector<CoopSession::CoopBookOrderRow> rows)
{
	const auto& laptop = DedicatedCoopLaptopOrders();
	rows.insert(rows.end(), laptop.begin(), laptop.end());
	return rows;
}
}

const std::vector<CoopSession::CoopBookOrderRow>& DedicatedCoopBookOrders()
{
	static const std::vector<CoopSession::CoopBookOrderRow> rows = WithLaptopOrders({
		{CoopSession::CoopCampaignHaveOrder, &RunDedicatedCoopSectionsHave},
		{CoopAutoResolveOrderKind(CoopAutoResolveOrder::Start), OrderDedicatedCoopAutoResolve},
		{CoopAutoResolveOrderKind(CoopAutoResolveOrder::Pause), OrderDedicatedCoopAutoResolve},
		{CoopAutoResolveOrderKind(CoopAutoResolveOrder::Play), OrderDedicatedCoopAutoResolve},
		{CoopAutoResolveOrderKind(CoopAutoResolveOrder::Fast), OrderDedicatedCoopAutoResolve},
		{CoopAutoResolveOrderKind(CoopAutoResolveOrder::Finish), OrderDedicatedCoopAutoResolve},
		{CoopAutoResolveOrderKind(CoopAutoResolveOrder::RetreatAll), OrderDedicatedCoopAutoResolve},
		{CoopAutoResolveOrderKind(CoopAutoResolveOrder::RetreatMerc), OrderDedicatedCoopAutoResolve},
		{CoopAutoResolveOrderKind(CoopAutoResolveOrder::Surrender), OrderDedicatedCoopAutoResolve},
		{CoopAutoResolveOrderKind(CoopAutoResolveOrder::Bandage), OrderDedicatedCoopAutoResolve},
		{CoopAutoResolveOrderKind(CoopAutoResolveOrder::Done), OrderDedicatedCoopAutoResolve},
		{CoopPlacementOrderKind(CoopPlacementOrder::Begin), OrderDedicatedCoopPlacement},
		{CoopPlacementOrderKind(CoopPlacementOrder::Place), OrderDedicatedCoopPlacement},
		{CoopPlacementOrderKind(CoopPlacementOrder::PlaceGroup), OrderDedicatedCoopPlacement},
		{CoopPlacementOrderKind(CoopPlacementOrder::Spread), OrderDedicatedCoopPlacement},
		{CoopPlacementOrderKind(CoopPlacementOrder::Clear), OrderDedicatedCoopPlacement},
		{CoopPlacementOrderKind(CoopPlacementOrder::Done), OrderDedicatedCoopPlacement},
		{CoopSession::CoopSectorExitAskOrder, &AskDedicatedCoopSectorExit},
		{CoopSession::CoopSectorExitLeaveOrder, &LeaveDedicatedCoopSector},
		{CoopSession::CoopScenePlayOrder, &PlayDedicatedCoopScene},
		{CoopSession::CoopSceneSeenOrder, &SeenDedicatedCoopScene},
		{CoopSession::CoopSceneAnswerOrder, &AnswerDedicatedCoopScene},
		{CoopSession::CoopHelicopterFlyOrder, RunDedicatedCoopHelicopterFlight},
		{CoopSession::CoopVehicleAnswerOrder, RunDedicatedCoopVehicleAnswer},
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
		{CoopSession::CoopRouteOrderKind, &RunDedicatedCoopRouteOrder},
		{CoopSession::CoopSquadSplitOrderKind, &RunDedicatedCoopSquadSplitOrder},
		{CoopSession::CoopTownMilitiaOrderKind, &RunDedicatedCoopTownMilitiaOrder},
		{CoopSession::CoopEndLineOrder, &RunDedicatedCoopEndLine},
		{CoopSession::CoopMuteMercOrder, &RunDedicatedCoopMuteMerc},
		{CoopSession::CoopTalkToTeammateOrder, &RunDedicatedCoopTalkToTeammate},
		{CoopSession::CoopPersonLookOrder, RunDedicatedCoopPersonLook},
		{CoopSession::CoopSectorAssignOrder, RunDedicatedCoopSectorAssign},
		{CoopSession::CoopMapBoxesAnswerUpdate, &AnswerDedicatedCoopUpdateBox},
		{CoopSession::CoopMapBoxesAskToDismiss, &AskDedicatedCoopDismissal},
		{CoopSession::CoopMapBoxesAnswerGear, &AnswerDedicatedCoopLeavingGear},
		{CoopSession::CoopMapInventoryOrder::Open, &OpenDedicatedCoopSectorPool},
		{CoopSession::CoopMapInventoryOrder::Move, &MoveDedicatedCoopMapItem},
		{CoopSession::CoopMapInventoryOrder::Discard, &DiscardDedicatedCoopMapItem},
		{CoopSession::CoopMapInventoryOrder::Sell, &SellDedicatedCoopMapItem},
		{CoopSession::CoopMapInventoryOrder::Convert, &ConvertDedicatedCoopMapItem},
		{CoopSession::CoopMapInventoryOrder::Tidy, &TidyDedicatedCoopSectorPool},
		{CoopSession::CoopMapInventoryOrder::Mark, &MarkDedicatedCoopPoolItem},
		{CoopSession::CoopMapInventoryOrder::Hands, &UseDedicatedCoopHandsKey},
		{CoopSession::CoopMapInventoryOrder::Unload, &UnloadDedicatedCoopMapItem},
		{CoopSession::CoopMapInventoryOrder::All, &MoveAllDedicatedCoopMapItems},
		{CoopSession::CoopMapInventoryOrder::Apply, &ApplyDedicatedCoopMapItem},
		{CoopSession::CoopMapInventoryOrder::Box, &ChangeDedicatedCoopMapItem},
		{CoopSession::CoopMapInventoryOrder::Money, &SplitDedicatedCoopMapMoney},
		{CoopSession::CoopMapInventoryOrder::Gear, &EquipDedicatedCoopMapMerc},
		{CoopSession::CoopMapInventoryOrder::Magazines, &FillDedicatedCoopMagazines},
		{CoopSession::CoopShopOrderKind(CoopSession::CoopShopOrder::Boxes), &SizeDedicatedCoopShop},
		{CoopSession::CoopShopOrderKind(CoopSession::CoopShopOrder::Click), &ClickDedicatedCoopShop},
		{CoopSession::CoopShopOrderKind(CoopSession::CoopShopOrder::Take), &TakeForDedicatedCoopShop},
		{CoopSession::CoopShopOrderKind(CoopSession::CoopShopOrder::Put), &PutFromDedicatedCoopShop},
		{CoopSession::CoopShopOrderKind(CoopSession::CoopShopOrder::Deal), &DealAtDedicatedCoopShop},
		{CoopSession::CoopShopOrderKind(CoopSession::CoopShopOrder::Answer), &AnswerDedicatedCoopShop},
		{CoopSession::CoopShopOrderKind(CoopSession::CoopShopOrder::Quiet), &QuietDedicatedCoopShop},
		{CoopSession::CoopShopOrderKind(CoopSession::CoopShopOrder::Leave), &LeaveDedicatedCoopShop},
		{CoopSession::CoopShopOrderKind(CoopSession::CoopShopOrder::Customer), &ChangeDedicatedCoopShopCustomer},
		{CoopSession::CoopShopOrderKind(CoopSession::CoopShopOrder::Deposit), &DepositAtDedicatedCoopShop},
		{CoopSession::CoopShopOrderKind(CoopSession::CoopShopOrder::Thing), &ChangeAtDedicatedCoopShop},
		{CoopSession::CoopShopOrderKind(CoopSession::CoopShopOrder::Money), &TakeMoneyAtDedicatedCoopShop},
		{CoopSession::CoopShopOrderKind(CoopSession::CoopShopOrder::Tidy), &TidyAtDedicatedCoopShop},
		{CoopSession::CoopItemOrder::Put, &PutDedicatedCoopItem},
		{CoopSession::CoopItemOrder::Tidy, &TidyDedicatedCoopItem},
		{CoopSession::CoopItemOrder::Hand, &HandDedicatedCoopItem},
		{CoopSession::CoopItemOrder::Use, &UseDedicatedCoopItem},
		{CoopSession::CoopItemOrder::Key, &PressDedicatedCoopItemKey},
		{CoopSession::CoopItemOrder::Pack, &HandleDedicatedCoopPacks},
		{CoopSession::CoopItemOrder::Sector, &ArrangeDedicatedCoopSectorItems},
		{CoopSession::CoopWorldUseOrder::Place, &UseDedicatedCoopPlace},
		{CoopSession::CoopWorldUseOrder::Steal, &RunDedicatedCoopSteal},
		{CoopSession::CoopWorldUseOrder::TakeStolen, &TakeDedicatedCoopStolen},
		{CoopSession::CoopWorldUseOrder::Search, &SearchDedicatedCoopTile},
		{CoopSession::CoopWorldUseOrder::Jump, &RunDedicatedCoopJump},
		{CoopSession::CoopWorldUseOrder::Function, &RunDedicatedCoopFunction},
		{CoopSession::CoopWorldUseOrder::Parley, &AnswerDedicatedCoopParley},
		{CoopSession::CoopWorldUseOrder::Aid, &RunDedicatedCoopAid},
		{CoopSession::CoopWorldUseOrder::PutAway, &PutDedicatedCoopAway},
		{CoopSession::CoopWorldUseOrder::Range, &AskDedicatedCoopRange},
		{CoopSession::CoopMapGroupOrderKind, &RunDedicatedCoopMapGroup},
	});
	return rows;
}
