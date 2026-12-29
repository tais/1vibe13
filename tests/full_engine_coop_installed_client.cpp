#include <Ja2/CoopClientStockPanels.h>
#include <Ja2/CoopClientShop.h>
#include <Ja2/MessageBoxScreen.h>
#include <Ja2/CoopClientOverheadMap.h>
#include <Ja2/CoopClientRadar.h>
#include <Ja2/CoopClientCountry.h>
#include <Ja2/CoopClientMapColours.h>
#include <Ja2/CoopClientAutoResolve.h>
#include <Ja2/CoopClientPlacement.h>
#include <Ja2/FullEngineCoopClientController.h>
#include <Ja2/FullEngineCoopClientMessageLogPolicy.h>
#include <Ja2/FullEngineCoopClientCursorDecoration.h>
#include <Ja2/FullEngineCoopClientCursorPolicy.h>
#include <Ja2/FullEngineCoopClientOptions.h>
#include <Ja2/FullEngineCoopClientPresentationInput.h>
#include <Ja2/FullEngineCoopClientPresentationInteraction.h>
#include <Ja2/FullEngineCoopClientPresentationInventory.h>
#include <Ja2/FullEngineCoopClientPresentationLoot.h>
#include <Ja2/FullEngineCoopClientPresentationMap.h>
#include <Ja2/FullEngineCoopClientPresentationMapPlan.h>
#include <Ja2/FullEngineCoopClientPresentationPassiveUi.h>
#include <Ja2/FullEngineCoopClientPresentationRuntime.h>
#include <Ja2/FullEngineCoopClientPresentationStaticGeometry.h>
#include <Ja2/FullEngineCoopClientRuntime.h>
#include <Ja2/FullEngineCoopClientScreen.h>
#include <Ja2/CoopClientItemBox.h>
#include <Ja2/FullEngineCoopClientMapPanel.h>
#include <Ja2/FullEngineCoopClientMapSectorBox.h>
#include <Ja2/FullEngineCoopClientMapRoutes.h>
#include <Ja2/FullEngineCoopClientMilitiaBoxPanel.h>
#include <Ja2/FullEngineCoopClientMapMessages.h>
#include <Ja2/FullEngineCoopClientMapContract.h>
#include <Ja2/FullEngineCoopClientMapContractPanel.h>
#include <Ja2/FullEngineCoopClientMapAssign.h>
#include <Ja2/FullEngineCoopClientMapAssignPanel.h>
#include <Ja2/CoopClientAskBox.h>
#include <Ja2/CoopClientAssignments.h>
#include <Ja2/CoopClientBattleMenus.h>
#include <Ja2/FullEngineCoopClientMapBattlePanel.h>
#include <Ja2/FullEngineCoopClientMapTeamPanel.h>
#include <Ja2/FullEngineCoopClientStrategicMap.h>
#include <Ja2/FullEngineCoopClientDoorMenuPolicy.h>
#include <Ja2/CoopClientMapBoxes.h>
#include <Ja2/HelpScreen.h>
#include <Ja2/screenids.h>
#include <Ja2/gameloop.h>

#include <Tactical/Interface.h>
#include <Tactical/ShopHost.h>
#include <Tactical/TacticalActor.h>
#include <Tactical/ShopKeeper Interface.h>
#include <Tactical/Animation Control.h>
#include <sgp/mousesystem.h>
#include <TileEngine/Radar Screen.h>
#include <TileEngine/Render Fun.h>
#include <TileEngine/Isometric Utils.h>
#include <TileEngine/renderworld.h>
#include <TileEngine/structure.h>
#include <TileEngine/worlddef.h>
#include <TileEngine/worldman.h>
#include <sgp/FileMan.h>
#include <sgp/english.h>
#include <sgp/input.h>
#include <sgp/video.h>

#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>

#include <Laptop/laptop.h>
#include <Ja2/CoopClientMirror.h>
#include <Ja2/CoopClientStockScreens.h>
#include <Ja2/MessageBoxScreen.h>
#include "coop_laptop_watch.h"
#include "full_engine_coop_installed_shades.h"
#include "installed_gallery.h"

#include <algorithm>
#include <array>
#include <cerrno>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

extern UINT16 gfAltState; // sgp/input.cpp: the modifier state queued events are stamped with
extern UINT16 gfShiftState; // sgp/input.cpp: likewise for Shift (stock's Shift+right-click unload)
extern UINT16 gfAltState; // sgp/input.cpp: likewise for Alt (stock's Alt+A auto-bandage)
extern UINT16 gfCtrlState; // sgp/input.cpp: likewise for Ctrl (stock's Ctrl+F12)
// Tactical/ShopKeeper Interface.cpp and Interface Panels.cpp: where stock's shop screen takes clicks.
extern std::vector<INVENTORY_IN_SLOT> gpTempDealersInventory;
extern INVENTORY_IN_SLOT ArmsDealerOfferArea[], PlayersOfferArea[];
extern MOUSE_REGION gDealersInventoryMouseRegions[], gDealersOfferSlotsMouseRegions[], gPlayersOfferSlotsMouseRegions[], gSMInvRegion[];
extern UINT32 guiSKI_TransactionButton, guiSKI_DoneButton;
extern UINT32 guiExternVo; // sgp/Cursor Control.cpp: the picture of stock's item cursor (11.19)
extern UINT16 gusExternVoSubIndex;
extern INT16 gsRenderCenterX; // TileEngine/renderworld.cpp: the tactical view's render centre
extern INT16 gsRenderCenterY;
extern INT16 gsVIEWPORT_WINDOW_END_Y; // TileEngine/renderworld.cpp: the map view's bottom edge

extern UINT8 gbCurrentIndex, gbCurrentSoldier;
extern INT32 iCurrentProfileMode;
extern BOOLEAN gfInMsgBox;

namespace
{
constexpr std::size_t MaximumInputBytes = 1024;
constexpr unsigned MaximumCommandsPerFrame = 4;
constexpr const char* ReplyPrefix = "[co-op test] ";
static_assert(STANDING == 1, "installed stance completion must follow the native standing animation");
constexpr const char* InventoryScreenshot = "Screenshots/SCREEN00000.png";
constexpr const char* RosterAfterInventoryScreenshot = "Screenshots/SCREEN00001.png";
constexpr unsigned MaximumInventoryUiInputs = 32;
constexpr unsigned MaximumInventoryUiActorKeys = 4;
constexpr unsigned MaximumInventoryUiSwapClicks = 2;
constexpr unsigned MaximumCampaignUiInputs = 128;
constexpr unsigned MaximumAimUiInputs = 512;
using InventoryUiArguments = std::array<std::uint64_t, 8>;
using DropInputArguments = std::array<std::uint64_t, 10>;
using CampaignInputArguments = std::array<std::uint64_t, 10>;
using AimInputArguments = std::array<std::uint64_t, 10>;

// One ordered Screen-only experiment per process. Consumed steps cannot be
// replayed even if the input queue or eventual network result is ambiguous.
struct DropInputSequence
{
	unsigned step = 0;
	DropInputArguments initial{};
	CoopSession::PeerIdentity owner{};
	std::array<TacticalEntityId, CoopSession::MaximumCoopTacticalAssignedActors> assignments{};
	std::size_t assignmentCount = 0;
	CoopSession::CoopInventorySlotSummary original;
	// How many of the original item the merc carried before the drop; stock's
	// auto placement may stack the picked-up stack anywhere (11.17).
	std::uint32_t originalTotal = 0;
	TacticalWorldItemId droppedItem;
	std::uint64_t droppedRevision = 0;
};

std::uint32_t CarriedCount(const CoopSession::CoopOwnerInventorySnapshot& owner, std::uint16_t item) noexcept
{
	std::uint32_t total = 0;
	for (const auto& slot : owner.slots)
		if (slot.item == item) total += slot.count;
	return total;
}

struct TokenCursor
{
	std::string_view remaining;

	bool next(std::string_view& output) noexcept
	{
		while (!remaining.empty() && remaining.front() == ' ')
			remaining.remove_prefix(1);
		if (remaining.empty()) return false;
		const std::size_t separator = remaining.find(' ');
		if (separator == std::string_view::npos)
		{
			output = remaining;
			remaining = {};
			return true;
		}
		output = remaining.substr(0, separator);
		remaining.remove_prefix(separator + 1);
		return true;
	}

	bool exhausted() noexcept
	{
		std::string_view ignored;
		return !next(ignored);
	}
};

template <typename Integer>
bool ParseInteger(std::string_view token, Integer& output) noexcept
{
	if (token.empty()) return false;
	Integer candidate{};
	const char* const begin = token.data();
	const char* const end = begin + token.size();
	const std::from_chars_result parsed =
		std::from_chars(begin, end, candidate);
	if (parsed.ec != std::errc{} || parsed.ptr != end) return false;
	output = candidate;
	return true;
}

void FlushReply() noexcept
{
	std::fputc('\n', stdout);
	std::fflush(stdout);
}

void ReplyError(std::uint64_t request, const char* error) noexcept
{
	std::printf(
		"%s{\"request\":%llu,\"kind\":\"error\",\"error\":\"%s\"}",
		ReplyPrefix, static_cast<unsigned long long>(request), error);
	FlushReply();
}

void ReplyControllerRejected(std::uint64_t request,
	const char* kind = "move") noexcept
{
	std::printf(
		"%s{\"request\":%llu,\"kind\":\"%s\","
		"\"submitted\":false,\"result\":\"controller rejected\","
		"\"command\":0}",
		ReplyPrefix, static_cast<unsigned long long>(request), kind);
	FlushReply();
}

FullEngineCoopClientControllerView ControllerView(
	const FullEngineCoopClientPresentationView& view) noexcept
{
	return FullEngineCoopClientControllerView{
		view.snapshot, view.assignedActors.data(), view.assignedActorCount,
		view.outstandingCommandId, view.resynchronizing, view.ownerInventories.data()};
}

void ReplyState(std::uint64_t request) noexcept
{
	FullEngineCoopClientRuntime& runtime =
		GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView view;
	const bool ready = runtime.presentationView(view) &&
		view.snapshot != nullptr;
	const std::uint64_t session = runtime.descriptor().sessionEpoch;

	std::printf(
		"%s{\"request\":%llu,\"kind\":\"state\",\"ready\":%s,"
		"\"session\":%llu,",
		ReplyPrefix, static_cast<unsigned long long>(request),
		ready ? "true" : "false",
		static_cast<unsigned long long>(session));
	if (!ready)
	{
		std::printf(
			"\"world\":0,\"revision\":0,\"columns\":0,\"rows\":0,"
			"\"turn_serial\":0,\"team\":0,\"turn_based\":false,"
			"\"in_combat\":false,\"commands_blocked\":false,"
			"\"interrupt_phase\":0,\"interrupt_serial\":0,"
			"\"resynchronizing\":false,\"outstanding\":0,"
			"\"receipt\":null,\"assigned\":[],\"inventories\":[],\"actors\":[],\"doors\":[]}");
		FlushReply();
		return;
	}

	const TacticalWorldSnapshot& snapshot = *view.snapshot;
	const TacticalTurnSnapshot& turn = snapshot.turn();
	std::printf(
		"\"world\":%llu,\"revision\":%llu,\"columns\":%u,"
		"\"rows\":%u,\"turn_serial\":%llu,\"team\":%u,"
		"\"turn_based\":%s,\"in_combat\":%s,"
		"\"commands_blocked\":%s,\"resynchronizing\":%s,"
		"\"interrupt_phase\":%u,\"interrupt_serial\":%llu,"
		"\"outstanding\":%llu,\"receipt\":",
		static_cast<unsigned long long>(view.state.worldGeneration),
		static_cast<unsigned long long>(view.state.revision),
		static_cast<unsigned>(snapshot.dimensions().columns),
		static_cast<unsigned>(snapshot.dimensions().rows),
		static_cast<unsigned long long>(turn.serial),
		static_cast<unsigned>(turn.activeTeam),
		turn.turnBased ? "true" : "false",
		turn.inCombat ? "true" : "false",
		turn.commandsBlocked ? "true" : "false",
		view.resynchronizing ? "true" : "false",
		static_cast<unsigned>(turn.interruptPhase),
		static_cast<unsigned long long>(turn.interruptSerial),
		static_cast<unsigned long long>(view.outstandingCommandId));
	if (view.hasLastReceipt)
	{
		std::printf(
			"{\"command\":%llu,\"status\":%u,\"reason\":%u,"
			"\"revision\":%llu}",
			static_cast<unsigned long long>(view.lastReceipt.commandId),
			static_cast<unsigned>(view.lastReceipt.status),
			static_cast<unsigned>(view.lastReceipt.reason),
			static_cast<unsigned long long>(
				view.lastReceipt.state.revision));
	}
	else
	{
		std::fputs("null", stdout);
	}

	std::fputs(",\"assigned\":[", stdout);
	for (std::size_t index = 0; index < view.assignedActorCount; ++index)
	{
		const TacticalEntityId actor = view.assignedActors[index];
		std::printf("%s[%u,%u]", index == 0 ? "" : ",",
			static_cast<unsigned>(actor.slot),
			static_cast<unsigned>(actor.incarnation));
	}
	std::fputs("],\"inventories\":[", stdout);
	bool firstInventory = true;
	for (const auto* inventory : view.ownerInventories)
	{
		if (!inventory) continue;
		std::printf("%s{\"session\":%llu,\"world\":%llu,\"baseline\":%llu,\"revision\":%llu,"
			"\"actor\":[%u,%u],\"new_inventory\":%s,\"slots\":[",
			firstInventory ? "" : ",", static_cast<unsigned long long>(inventory->sessionEpoch),
			static_cast<unsigned long long>(inventory->worldGeneration),
			static_cast<unsigned long long>(inventory->baselineId),
			static_cast<unsigned long long>(inventory->inventoryRevision),
			static_cast<unsigned>(inventory->actor.slot), static_cast<unsigned>(inventory->actor.incarnation),
			inventory->usesNewInventory ? "true" : "false");
		firstInventory = false;
		for (std::size_t index = 0; index < inventory->slots.size(); ++index)
		{
			const auto& slot = inventory->slots[index];
			std::printf("%s{\"slot\":%u,\"item\":%u,\"count\":%u,\"condition\":%d,\"support\":%u,"
				"\"status_kind\":%u,\"resource_total\":%u}",
				index == 0 ? "" : ",", static_cast<unsigned>(slot.slot), static_cast<unsigned>(slot.item),
				static_cast<unsigned>(slot.count), static_cast<int>(slot.firstCondition), static_cast<unsigned>(slot.support),
				static_cast<unsigned>(slot.statusKind), static_cast<unsigned>(slot.resourceTotal));
		}
		std::printf("],\"ground\":{\"grid\":%d,\"level\":%d,\"truncated\":%s,\"items\":[",
			static_cast<int>(inventory->groundGrid), static_cast<int>(inventory->groundLevel),
			inventory->groundItemsTruncated ? "true" : "false");
		for (std::size_t index = 0; index < inventory->groundItems.size(); ++index)
		{
			const auto& ground = inventory->groundItems[index];
			const auto& slot = ground.summary;
			std::printf("%s{\"id\":[%u,%u],\"reach\":%u,\"summary\":{\"slot\":%u,\"item\":%u,\"count\":%u,"
				"\"condition\":%d,\"support\":%u,\"status_kind\":%u,\"resource_total\":%u}}",
				index == 0 ? "" : ",", static_cast<unsigned>(ground.id.slot), static_cast<unsigned>(ground.id.incarnation),
				static_cast<unsigned>(ground.reach),
				static_cast<unsigned>(slot.slot), static_cast<unsigned>(slot.item), static_cast<unsigned>(slot.count),
				static_cast<int>(slot.firstCondition), static_cast<unsigned>(slot.support),
				static_cast<unsigned>(slot.statusKind), static_cast<unsigned>(slot.resourceTotal));
		}
		std::printf("]},\"nearby_loot\":{\"truncated\":%s,\"markers\":[",
			inventory->nearbyLootTruncated ? "true" : "false");
		for (std::size_t index = 0; index < inventory->nearbyLoot.size(); ++index)
		{
			const auto& marker = inventory->nearbyLoot[index];
			std::printf("%s{\"grid\":%d,\"level\":%d,\"medical\":%s,\"height\":%u,\"container\":%s}", index == 0 ? "" : ",",
				static_cast<int>(marker.grid), static_cast<int>(marker.level), marker.hasMedicalKit ? "true" : "false",
				static_cast<unsigned>(marker.height), marker.inContainer ? "true" : "false");
		}
		std::fputs("]}}", stdout);
	}
	std::fputs("],\"actors\":[", stdout);
	const auto& actors = snapshot.actors();
	for (std::size_t index = 0; index < actors.size(); ++index)
	{
		const TacticalActorSnapshot& actor = actors[index];
		const TacticalHandItemSnapshot& primary = actor.loadout.primaryHand;
		const bool pose = (actor.presentation.flags &
			static_cast<std::uint8_t>(TacticalActorRenderPosePresent)) != 0;
		std::printf(
			"%s{\"slot\":%u,\"inc\":%u,\"grid\":%d,\"level\":%d,"
			"\"active\":%s,\"in_sector\":%s,\"team\":%u,\"hostile\":%s,"
			"\"interrupt_eligible\":%s,"
			"\"direction\":%u,\"stance\":%u,\"ap\":%d,\"life\":%d,"
			"\"breath\":%d,\"animation\":%u,\"pose\":%s,"
			"\"world_x\":%d,\"world_y\":%d,"
			"\"bleeding\":%d,\"hand_medical_kit_points\":%u,\"weapon_mode\":%u,\"stealth\":%s,"
			"\"medical_service\":{\"providing\":%s,\"patient_slot\":%u,\"patient_inc\":%u,\"receiving_count\":%u},"
			"\"profile\":%u,\"portrait\":{\"family\":%u,\"index\":%u,\"camouflage\":%u},"
			"\"helmet\":{\"item\":%u,\"quantity\":%u,\"condition\":%d},"
			"\"vest\":{\"item\":%u,\"quantity\":%u,\"condition\":%d},"
			"\"legs\":{\"item\":%u,\"quantity\":%u,\"condition\":%d},"
			"\"primary\":{\"item\":%u,\"quantity\":%u,\"condition\":%d,"
			"\"ammo_state\":%s,"
			"\"ammo_item\":%u,\"ammo_count\":%u,\"ammo_condition\":%d,"
			"\"chambered\":%s,\"jammed\":%s},"
			"\"secondary\":{\"item\":%u,\"quantity\":%u,\"condition\":%d,\"ammo_state\":%s,"
			"\"ammo_item\":%u,\"ammo_count\":%u,\"ammo_condition\":%d,\"chambered\":%s,\"jammed\":%s}}",
			index == 0 ? "" : ",",
			static_cast<unsigned>(actor.id.slot),
			static_cast<unsigned>(actor.id.incarnation), actor.grid,
			static_cast<int>(actor.level),
			actor.active ? "true" : "false",
			actor.inSector ? "true" : "false",
			static_cast<unsigned>(actor.team),
			actor.hostileToPlayerTeam ? "true" : "false",
			actor.interruptActionEligible ? "true" : "false",
			static_cast<unsigned>(actor.direction),
			static_cast<unsigned>(actor.stance),
			static_cast<int>(actor.actionPoints),
			static_cast<int>(actor.life),
			static_cast<int>(actor.breath),
			static_cast<unsigned>(actor.animation),
			pose ? "true" : "false", actor.presentation.worldXQ8,
			actor.presentation.worldYQ8,
			static_cast<int>(actor.bleeding),
			static_cast<unsigned>(actor.handMedicalKitPoints),
			static_cast<unsigned>(actor.weaponMode), actor.stealth ? "true" : "false",
			actor.medicalService.providing ? "true" : "false",
			static_cast<unsigned>(actor.medicalService.patient.slot),
			static_cast<unsigned>(actor.medicalService.patient.incarnation),
			static_cast<unsigned>(actor.medicalService.receivingCount),
			static_cast<unsigned>(actor.profile),
			static_cast<unsigned>(actor.presentation.portrait.family),
			static_cast<unsigned>(actor.presentation.portrait.faceIndex),
			static_cast<unsigned>(actor.presentation.portrait.camouflage),
			static_cast<unsigned>(actor.loadout.helmet.item),
			static_cast<unsigned>(actor.loadout.helmet.quantity),
			static_cast<int>(actor.loadout.helmet.condition),
			static_cast<unsigned>(actor.loadout.vest.item),
			static_cast<unsigned>(actor.loadout.vest.quantity),
			static_cast<int>(actor.loadout.vest.condition),
			static_cast<unsigned>(actor.loadout.legs.item),
			static_cast<unsigned>(actor.loadout.legs.quantity),
			static_cast<int>(actor.loadout.legs.condition),
			static_cast<unsigned>(primary.item),
			static_cast<unsigned>(primary.quantity),
			static_cast<int>(primary.condition),
			primary.ammunitionState ? "true" : "false",
			static_cast<unsigned>(primary.ammunitionItem),
			static_cast<unsigned>(primary.ammunitionCount),
			static_cast<int>(primary.ammunitionCondition),
			primary.chambered ? "true" : "false",
			primary.ammunitionState && primary.ammunitionCondition < 0
				? "true" : "false",
			static_cast<unsigned>(actor.loadout.secondaryHand.item),
			static_cast<unsigned>(actor.loadout.secondaryHand.quantity),
			static_cast<int>(actor.loadout.secondaryHand.condition),
			actor.loadout.secondaryHand.ammunitionState ? "true" : "false",
			static_cast<unsigned>(actor.loadout.secondaryHand.ammunitionItem),
			static_cast<unsigned>(actor.loadout.secondaryHand.ammunitionCount),
			static_cast<int>(actor.loadout.secondaryHand.ammunitionCondition),
			actor.loadout.secondaryHand.chambered ? "true" : "false",
			actor.loadout.secondaryHand.ammunitionState && actor.loadout.secondaryHand.ammunitionCondition < 0
				? "true" : "false");
	}
	// The replicated doors: base grid, structure, open, a container instead of a
	// door, what the team sees in it (TacticalContainerContents), and a switch
	// instead of either.
	std::fputs("],\"doors\":[", stdout);
	bool firstDoor = true;
	for (const TacticalDoorSnapshot& door : snapshot.doors())
	{
		std::printf("%s[%d,%u,%s,%s,%u,%s]", firstDoor ? "" : ",", door.baseGrid, static_cast<unsigned>(door.structureId),
			door.open ? "true" : "false", door.container ? "true" : "false", static_cast<unsigned>(door.contents),
			door.wallSwitch ? "true" : "false");
		firstDoor = false;
	}
	std::fputs("]}", stdout);
	FlushReply();
}

void ReplyCampaign(std::uint64_t request) noexcept
{
	CoopSession::CoopCampaignStatus status;
	bool localLeader = false;
	const bool ready = GetFullEngineCoopClientRuntime().campaignStatus(status, localLeader);
	std::printf("%s{\"request\":%llu,\"kind\":\"campaign\",\"ready\":%s", ReplyPrefix,
		static_cast<unsigned long long>(request), ready ? "true" : "false");
	if (ready)
	{
		std::printf(
			",\"session\":%llu,\"revision\":%llu,\"world_seconds\":%u,\"phase\":%u,"
			"\"compression_mode\":%d,\"paused\":%s,\"pause_locked\":%s,\"compression_active\":%s,"
			"\"time_interrupted\":%s,\"leader_revision\":%llu,\"leader_ready\":%s,\"ready_peers\":%u,"
			"\"local_leader\":%s,\"time_control_revision\":%llu,\"leader\":[",
			static_cast<unsigned long long>(status.sessionEpoch), static_cast<unsigned long long>(status.revision),
			static_cast<unsigned>(status.worldSeconds), static_cast<unsigned>(status.phase),
			static_cast<int>(status.compressionMode), status.gamePaused ? "true" : "false",
			status.pauseLocked ? "true" : "false", status.compressionActive ? "true" : "false",
			status.timeInterrupted ? "true" : "false", static_cast<unsigned long long>(status.leadershipRevision),
			status.timeLeaderReady ? "true" : "false", static_cast<unsigned>(status.readyPeers),
			localLeader ? "true" : "false", static_cast<unsigned long long>(status.timeControlRevision));
		for (std::size_t index = 0; index < status.timeLeader.size(); ++index)
			std::printf("%s%u", index ? "," : "", static_cast<unsigned>(status.timeLeader[index]));
		std::fputs("]", stdout);
		const auto& a = status.arrival;
		std::printf(",\"arrival\":{\"decision\":%llu,\"kind\":%u,\"stage\":%u,\"x\":%u,\"y\":%u,\"z\":%u,"
			"\"encounter\":%u,\"pending\":%u,\"involved\":%u,\"uninvolved\":%u,\"final_destination\":%s,"
			"\"native_auto\":%s,\"native_enter\":%s,\"native_retreat\":%s,\"native_placement\":%s}",
			static_cast<unsigned long long>(a.decision), static_cast<unsigned>(a.kind), static_cast<unsigned>(a.stage),
			static_cast<unsigned>(a.x), static_cast<unsigned>(a.y), static_cast<unsigned>(a.z), static_cast<unsigned>(a.encounterCode),
			static_cast<unsigned>(a.pendingCount), static_cast<unsigned>(a.involvedMercs), static_cast<unsigned>(a.uninvolvedMercs),
			a.finalDestination ? "true" : "false", a.nativeAutoResolve ? "true" : "false", a.nativeEnterSector ? "true" : "false",
			a.nativeRetreat ? "true" : "false", a.nativePlacement ? "true" : "false");
		std::printf(",\"contracts_due\":%u,\"campaign_complete\":%s,\"auto_bandage\":%s", static_cast<unsigned>(status.contractsDue),
			status.campaignComplete ? "true" : "false", status.autoBandage ? "true" : "false");
		// The player's pause (S5c): stock's "Game Paused" box stands.
		std::printf(",\"player_paused\":%s", status.playerPaused ? "true" : "false");
		// A player who is here but does nothing, as the server sees it.
		std::printf(",\"leader_idle\":%s,\"interrupt_unanswered\":%s", status.timeLeaderIdle ? "true" : "false",
			status.interruptUnanswered ? "true" : "false");
	}
	std::fputs("}", stdout);
	FlushReply();
}

void ReplyEconomy(std::uint64_t request) noexcept
{
	CoopSession::CoopCampaignEconomy value;
	const bool ready = GetFullEngineCoopClientRuntime().campaignEconomy(value);
	std::printf("%s{\"request\":%llu,\"kind\":\"economy\",\"ready\":%s",ReplyPrefix,static_cast<unsigned long long>(request),ready ? "true" : "false");
	if (ready)
	{
		std::printf(",\"session\":%llu,\"revision\":%llu,\"available\":%s,\"balance\":%d,\"mercenary_count\":%u,\"mercenary_limit\":%u,\"roster\":[",
			static_cast<unsigned long long>(value.sessionEpoch),static_cast<unsigned long long>(value.revision),value.available ? "true" : "false",
			int(value.balance),unsigned(value.mercenaryCount),unsigned(value.mercenaryLimit));
		for (std::size_t i = 0; i < value.rosterCount; ++i)
		{
			const auto& a = value.roster[i];
			std::printf("%s{\"actor\":[%u,%u],\"profile\":%u,\"assignment\":%d,\"sector\":[%u,%u,%u],\"pending_hire\":%s,\"between\":%s,"
				"\"in_sector\":%s,\"vehicle\":%s,\"arrival_minutes\":%u,\"contract_end_minutes\":%u,\"group\":[%u,%u]}",i ? "," : "",
				unsigned(a.actor.slot),unsigned(a.actor.incarnation),unsigned(a.profile),int(a.assignment),unsigned(a.x),unsigned(a.y),unsigned(a.z),
				a.pendingHire ? "true" : "false",a.betweenSectors ? "true" : "false",a.inSector ? "true" : "false",a.vehicle ? "true" : "false",
				unsigned(a.arrivalMinutes),unsigned(a.contractEndMinutes),unsigned(a.group.slot),unsigned(a.group.incarnation));
		}
		std::fputs("]",stdout);
	}
	std::fputs("}",stdout); FlushReply();
}

void ReplyAimQuotes(std::uint64_t request) noexcept
{
	CoopSession::CoopCampaignAimQuotes value;
	const bool ready = GetFullEngineCoopClientRuntime().campaignAimQuotes(value);
	std::printf("%s{\"request\":%llu,\"kind\":\"aim_quotes\",\"ready\":%s",ReplyPrefix,static_cast<unsigned long long>(request),ready ? "true" : "false");
	if (ready)
	{
		std::printf(",\"session\":%llu,\"revision\":%llu,\"economy_revision\":%llu,\"available\":%s,\"arrival_minutes\":%u,\"landing\":[%u,%u],\"quotes\":[",
			static_cast<unsigned long long>(value.sessionEpoch),static_cast<unsigned long long>(value.revision),static_cast<unsigned long long>(value.economyRevision),
			value.available ? "true" : "false",unsigned(value.arrivalMinutes),unsigned(value.landingX),unsigned(value.landingY));
		for (std::size_t i = 0; i < value.quoteCount; ++i)
		{
			const auto& q = value.quotes[i];
			std::printf("%s{\"profile\":%u,\"status\":%u,\"willingness_reason\":%u,\"gear_available\":%s,\"salary\":[%d,%d,%d],\"medical_deposit\":%d,"
				"\"gear_cost\":%d,\"total\":[%d,%d,%d,%d,%d,%d]}",i ? "," : "",unsigned(q.profile),unsigned(q.status),unsigned(q.willingnessReason),
				q.gearAvailable ? "true" : "false",int(q.salary[0]),int(q.salary[1]),int(q.salary[2]),int(q.medicalDeposit),int(q.gearCost),
				int(q.total[0]),int(q.total[1]),int(q.total[2]),int(q.total[3]),int(q.total[4]),int(q.total[5]));
		}
		std::fputs("]",stdout);
	}
	std::fputs("}",stdout); FlushReply();
}

void ReplyAimUi(std::uint64_t request) noexcept
{
	FullEngineCoopClientCampaignHireControls controls;
	const bool ready = CaptureFullEngineCoopClientCampaignHireControls(controls);
	CoopSession::CoopCampaignHireResult result; CoopSession::CoopCampaignActionResult action; CoopSession::CoopCampaignTimeResult time;
	bool pending = false, actionPending = false, timePending = false; auto& runtime = GetFullEngineCoopClientRuntime();
	const bool haveResult = runtime.campaignHireFeedback(result,pending);
	(void)runtime.campaignActionFeedback(action,actionPending); (void)runtime.campaignTimeFeedback(time,timePending);
	std::printf("%s{\"request\":%llu,\"kind\":\"aim_ui\",\"ready\":%s,\"hire_pending\":%s,\"action_pending\":%s,\"time_pending\":%s,\"hire_result\":",
		ReplyPrefix,static_cast<unsigned long long>(request),ready ? "true" : "false",pending ? "true" : "false",actionPending ? "true" : "false",timePending ? "true" : "false");
	if (haveResult)
	{
		const auto& r = result.request;
		std::printf("{\"request_id\":%llu,\"session\":%llu,\"control_revision\":%llu,\"economy_revision\":%llu,\"quote_revision\":%llu,"
			"\"profile\":%u,\"days\":%u,\"buy_gear\":%s,\"outcome\":%u,\"native_attempted\":%s,\"native_detail\":%u,\"actor\":[%u,%u],"
			"\"charged_total\":%d,\"result_control_revision\":%llu,\"result_economy_revision\":%llu,\"result_quote_revision\":%llu}",
			static_cast<unsigned long long>(r.requestId),static_cast<unsigned long long>(r.sessionEpoch),static_cast<unsigned long long>(r.controlRevision),
			static_cast<unsigned long long>(r.economyRevision),static_cast<unsigned long long>(r.quoteRevision),unsigned(r.profile),unsigned(r.days),r.buyGear ? "true" : "false",
			unsigned(result.outcome),result.nativeAttempted ? "true" : "false",unsigned(result.nativeDetail),unsigned(result.actor.slot),unsigned(result.actor.incarnation),int(result.chargedTotal),
			static_cast<unsigned long long>(result.controlRevision),static_cast<unsigned long long>(result.economyRevision),static_cast<unsigned long long>(result.quoteRevision));
	}
	else std::fputs("null",stdout);
	if (ready)
		std::printf(",\"session\":%llu,\"control_revision\":%llu,\"economy_revision\":%llu,\"quote_revision\":%llu,\"profile\":%u,\"days\":%u,"
			"\"open\":%s,\"armed\":%s,\"enabled\":%s,\"can_hire\":%s,\"buy_gear\":%s",static_cast<unsigned long long>(controls.sessionEpoch),
			static_cast<unsigned long long>(controls.controlRevision),static_cast<unsigned long long>(controls.economyRevision),static_cast<unsigned long long>(controls.quoteRevision),
			unsigned(controls.profile),unsigned(controls.days),controls.open ? "true" : "false",controls.armed ? "true" : "false",controls.enabled ? "true" : "false",controls.canHire ? "true" : "false",controls.buyGear ? "true" : "false");
	std::fputs("}",stdout); FlushReply();
}

void ReplyAimInput(std::uint64_t request, const AimInputArguments& values, unsigned& count) noexcept
{
	FullEngineCoopClientCampaignHireControls c;
	if (count >= MaximumAimUiInputs || GetCurrentScreen() != INIT_SCREEN || GetInputQueueStatistics().queued ||
		!CaptureFullEngineCoopClientCampaignHireControls(c) || !c.enabled || c.sessionEpoch != values[0] || c.controlRevision != values[1] ||
		c.economyRevision != values[2] || c.quoteRevision != values[3] || c.profile != values[4] || c.days != values[5] ||
		c.open != (values[6] != 0) || c.armed != (values[7] != 0) || c.buyGear != (values[8] != 0))
	{ ReplyError(request,"AIM input requires exact current screen choices and an idle input queue"); return; }
	// Key 1 was 'h', which opened the panel; stock's Laptop button under the
	// map opens it now (S3e, a MAP_CLICK), so the keys only work while it is
	// open. The later keys keep their numbers.
	constexpr std::array<UINT32,9> keys{{0,DNARROW,UPARROW,'1','2','3',ENTER,ESC,'g'}};
	const auto key = static_cast<unsigned>(values[9]);
	if (!key || key > keys.size() || !keys[key - 1] || !c.open) { ReplyError(request,"unknown or inactive AIM key"); return; }
	++count; const auto before = GetInputQueueStatistics();
	QueueEvent(KEY_DOWN,keys[key - 1],0); QueueEvent(KEY_UP,keys[key - 1],0);
	const auto after = GetInputQueueStatistics();
	if (after.accepted - before.accepted != 2 || after.queued != 2 || after.dropped != before.dropped || after.evictedForRelease != before.evictedForRelease)
	{ ReplyError(request,"AIM keyboard pair was not completely queued; input budget consumed"); return; }
	std::printf("%s{\"request\":%llu,\"kind\":\"aim_input\",\"queued\":true,\"key\":%u,\"queued_events\":2,\"input_count\":%u}",
		ReplyPrefix,static_cast<unsigned long long>(request),key,count); FlushReply();
}

void ReplyAimCapture(std::uint64_t request, const AimInputArguments& values, bool& captured) noexcept
{
	FullEngineCoopClientCampaignHireControls c;
	if (captured || GetCurrentScreen() != INIT_SCREEN || !CaptureFullEngineCoopClientCampaignHireControls(c) || !c.open || !c.enabled ||
		c.sessionEpoch != values[0] || c.controlRevision != values[1] || c.economyRevision != values[2] || c.quoteRevision != values[3] ||
		c.profile != values[4] || c.days != values[5] || c.open != (values[6] != 0) || c.armed != (values[7] != 0) || c.buyGear != (values[8] != 0))
	{ ReplyError(request,"AIM capture requires exact current open panel; no retry"); return; }
	struct stat info{}; const int directory = lstat("Screenshots",&info);
	if ((directory == 0 && !S_ISDIR(info.st_mode)) || (directory != 0 && errno != ENOENT) || lstat(InventoryScreenshot,&info) == 0 || errno != ENOENT)
	{ ReplyError(request,"AIM capture requires a fresh private native screenshot path"); return; }
	captured = true; PrintScreen();
	std::printf("%s{\"request\":%llu,\"kind\":\"aim_capture\",\"queued\":true,\"session\":%llu,\"profile\":%u,\"days\":%u,\"armed\":%s,\"buy_gear\":%s,\"screenshot\":\"%s\"}",
		ReplyPrefix,static_cast<unsigned long long>(request),static_cast<unsigned long long>(c.sessionEpoch),unsigned(c.profile),unsigned(c.days),c.armed ? "true" : "false",c.buyGear ? "true" : "false",InventoryScreenshot);
	FlushReply();
}

void ReplyCampaignUi(std::uint64_t request) noexcept
{
	FullEngineCoopClientCampaignControls controls;
	const bool ready = CaptureFullEngineCoopClientCampaignControls(controls);
	auto& runtime = GetFullEngineCoopClientRuntime();
	CoopSession::CoopCampaignActionResult action;
	CoopSession::CoopCampaignTimeResult time;
	bool actionPending = false, timePending = false;
	const bool haveAction = runtime.campaignActionFeedback(action, actionPending);
	const bool haveTime = runtime.campaignTimeFeedback(time, timePending);
	std::printf("%s{\"request\":%llu,\"kind\":\"campaign_ui\",\"ready\":%s,\"action_pending\":%s,\"time_pending\":%s,\"action_result\":",
		ReplyPrefix, static_cast<unsigned long long>(request), ready ? "true" : "false",
		actionPending ? "true" : "false", timePending ? "true" : "false");
	if (haveAction)
	{
		const auto& r = action.request;
		std::printf("{\"request_id\":%llu,\"action\":%u,\"session\":%llu,\"control_revision\":%llu,\"groups_revision\":%llu,"
			"\"decision\":%llu,\"group\":[%u,%u],\"destination\":[%u,%u],\"outcome\":%u,\"native_detail\":%u,"
			"\"result_control_revision\":%llu,\"result_groups_revision\":%llu}",
			static_cast<unsigned long long>(r.requestId), unsigned(r.action), static_cast<unsigned long long>(r.sessionEpoch),
			static_cast<unsigned long long>(r.controlRevision), static_cast<unsigned long long>(r.groupsRevision),
			static_cast<unsigned long long>(r.decision), unsigned(r.group.slot), unsigned(r.group.incarnation),
			unsigned(r.destinationX), unsigned(r.destinationY), unsigned(action.outcome), unsigned(action.nativeDetail),
			static_cast<unsigned long long>(action.controlRevision), static_cast<unsigned long long>(action.groupsRevision));
	}
	else std::fputs("null", stdout);
	std::fputs(",\"time_result\":", stdout);
	if (haveTime)
		std::printf("{\"request_id\":%llu,\"action\":%u,\"session\":%llu,\"control_revision\":%llu,\"result_control_revision\":%llu,\"outcome\":%u}",
			static_cast<unsigned long long>(time.request.requestId), unsigned(time.request.action),
			static_cast<unsigned long long>(time.request.sessionEpoch), static_cast<unsigned long long>(time.request.controlRevision),
			static_cast<unsigned long long>(time.controlRevision), unsigned(time.outcome));
	else std::fputs("null", stdout);
	if (ready)
		std::printf(",\"session\":%llu,\"control_revision\":%llu,\"groups_revision\":%llu,\"decision\":%llu,"
			"\"selected\":[%u,%u],\"destination\":[%u,%u],\"enabled\":%s,"
			"\"time_lead_armed\":%s",
			static_cast<unsigned long long>(controls.sessionEpoch), static_cast<unsigned long long>(controls.controlRevision),
			static_cast<unsigned long long>(controls.groupsRevision), static_cast<unsigned long long>(controls.decision),
			unsigned(controls.selected.slot), unsigned(controls.selected.incarnation),
			0u, 0u, controls.enabled ? "true" : "false",
			controls.timeLeadArmed ? "true" : "false");
	std::fputs("}", stdout); FlushReply();
}

void PrintAsciiField(const char* name, const wchar_t* text) noexcept;

// Stock's message box as the last frame drew it: over the tactical view
// (11.24) the YES/NO box of the return, the hand-over and auto-bandage, or the
// OK box of a refusal; over the map or the tactical view a campaign decision's
// (11.25). "button" is OK, YES or SKIP, "button_no" NO.
void PrintBox(const FullEngineCoopClientMapAssignDrawn& drawn) noexcept
{
	std::printf(",\"box\":{\"shown\":%s,\"rect\":[%d,%d,%d,%d],\"button_count\":%u,\"button\":[%d,%d,%d,%d],"
		"\"button_no\":[%d,%d,%d,%d],\"pressed\":%d",
		drawn.message ? "true" : "false", static_cast<int>(drawn.messageX), static_cast<int>(drawn.messageY),
		static_cast<int>(drawn.messageWidth), static_cast<int>(drawn.messageHeight), unsigned(drawn.buttonCount),
		static_cast<int>(drawn.buttonX[0]), static_cast<int>(drawn.buttonY[0]), static_cast<int>(drawn.buttonWidth),
		static_cast<int>(drawn.buttonHeight), static_cast<int>(drawn.buttonX[1]), static_cast<int>(drawn.buttonY[1]),
		static_cast<int>(drawn.buttonCount > 1 ? drawn.buttonWidth : 0),
		static_cast<int>(drawn.buttonCount > 1 ? drawn.buttonHeight : 0), static_cast<int>(drawn.pressed));
	PrintAsciiField("text", drawn.message ? drawn.text.data() : L"");
	PrintAsciiField("label", drawn.message ? drawn.labels[0].data() : L"");
	PrintAsciiField("label_no", drawn.message ? drawn.labels[1].data() : L"");
	std::printf("}");
}

// The tactical confirmations' box (11.24) and the campaign decisions' (11.25).
void PrintTacticalBox() noexcept { PrintBox(GetFullEngineCoopClientMapAssignDrawn()); }
void PrintCampaignBox() noexcept { PrintBox(GetFullEngineCoopClientCampaignMessageDrawn()); }

// Stock's item box and what opens from it (CoopClientItemBox.h), with the middle of all
// that can be clicked, and its question with the answers.
void PrintItemBox(const CoopClientItemBoxControls& box) noexcept
{
	using Point = CoopClientItemBoxControls::Point;
	const auto points = [](const char* name, const std::vector<Point>& list) {
		std::printf(",\"%s\":[", name);
		for (std::size_t index = 0; index < list.size(); ++index)
			std::printf("%s[%d,%d]", index ? "," : "", int(list[index].x), int(list[index].y));
		std::fputs("]", stdout);
	};
	static constexpr const char* Kinds[] = {"none", "box", "stack", "ring"};
	std::printf(",\"item_box\":{\"kind\":\"%s\",\"slot\":%u,\"object\":%u,\"item\":%u,\"inside\":%u,\"tab\":%u,\"menu\":%s,"
		"\"rect\":[%d,%d,%d,%d],\"ammunition\":[%d,%d]", Kinds[static_cast<std::size_t>(box.kind)], unsigned(box.slot),
		unsigned(box.object), unsigned(box.item), unsigned(box.inside), unsigned(box.tab), box.menu ? "true" : "false", int(box.left),
		int(box.top), int(box.width), int(box.height), int(box.ammunition.x), int(box.ammunition.y));
	points("places", box.places);
	points("tabs", box.tabs);
	points("cells", box.cells);
	points("answers", box.answers);
	std::printf(",\"asks\":%s", box.asks ? "true" : "false");
	PrintAsciiField("question", box.question.c_str());
	std::fputs("}", stdout);
}

// Stock's money box over the merc's panel: the slot being split (65535 for the
// account), the amounts, its corner and the middle of $1000, $100, $10 and Done.
// "pixels" is a checksum of the finished frame where the box stands, or last
// stood: a box that something else paints over reads like no box at all.
void PrintMoneyBox(const CoopClientItemBoxControls& box) noexcept
{
	static std::array<std::int32_t, 4> place{{-1, -1, 0, 0}};
	if (box.money) place = {box.left, box.top, box.width, box.height};
	std::uint64_t pixels = 0;
	UINT32 pitch = 0;
	if (place[0] >= 0 && place[1] >= 0 && place[0] + place[2] <= SCREEN_WIDTH && place[1] + place[3] <= SCREEN_HEIGHT)
		if (const BYTE* const frame = LockVideoSurface(FRAME_BUFFER, &pitch))
		{
			pixels = 1469598103934665603ull;
			for (std::int32_t y = 0; y < place[3]; ++y)
			{
				const BYTE* const row = frame + static_cast<std::size_t>(place[1] + y) * pitch +
					static_cast<std::size_t>(place[0]) * sizeof(PIXEL);
				for (std::size_t index = 0; index < static_cast<std::size_t>(place[2]) * sizeof(PIXEL); ++index)
					pixels = (pixels ^ row[index]) * 1099511628211ull;
			}
			UnLockVideoSurface(FRAME_BUFFER);
		}
	std::printf(",\"money_box\":{\"shown\":%s,\"source\":%u,\"remaining\":%u,\"removing\":%u,\"corner\":[%d,%d],\"buttons\":[",
		box.money ? "true" : "false", box.slot == NoItemBoxSlot ? 0xffffu : unsigned(box.slot), unsigned(box.remaining),
		unsigned(box.removing), int(box.left), int(box.top));
	for (std::size_t index = 0; index < box.moneyButtons.size(); ++index)
		std::printf("%s[%d,%d]", index ? "," : "", int(box.moneyButtons[index].x), int(box.moneyButtons[index].y));
	std::printf("],\"pixels\":\"%llx\"}", static_cast<unsigned long long>(pixels));
}

// Stock's pickup menu (the things in the pile, a page of lines with item, count,
// chosen and middle, and the buttons OK, up, all, down and cancel).
void PrintItemLists() noexcept
{
	const FullEngineCoopClientItemListControls lists = CaptureFullEngineCoopClientItemListControls();
	std::printf(",\"item_lists\":{\"pile\":%u,\"lines\":[", unsigned(lists.pile));
	bool first = true;
	for (const auto& line : lists.lines)
	{
		if (line.item == 0) continue;
		std::printf("%s[%u,%u,%s,%d,%d]", first ? "" : ",", unsigned(line.item), unsigned(line.count),
			line.chosen ? "true" : "false", int(line.at[0]), int(line.at[1]));
		first = false;
	}
	std::fputs("],\"buttons\":[", stdout);
	for (std::size_t index = 0; lists.pile != 0 && index < lists.buttons.size(); ++index)
		std::printf("%s[%d,%d]", index ? "," : "", int(lists.buttons[index][0]), int(lists.buttons[index][1]));
	std::fputs("]}", stdout);
}

// One bounded native keyboard pair through the shipping screen input owner.
// The test cannot nominate a request ID/revision for the wire or invoke native
// gameplay. Every parameter identifies the exact currently displayed choice.
void ReplyMeanwhileUi(std::uint64_t request) noexcept
{
	FullEngineCoopClientMeanwhileControls c;
	const bool ready = CaptureFullEngineCoopClientMeanwhileControls(c);
	std::printf("%s{\"request\":%llu,\"kind\":\"meanwhile_ui\",\"ready\":%s", ReplyPrefix,
		static_cast<unsigned long long>(request), ready ? "true" : "false");
	if (ready) std::printf(",\"session\":%llu,\"control_revision\":%llu,\"groups_revision\":%llu,\"notice\":%llu,\"enabled\":%s,\"pending\":%s",
		static_cast<unsigned long long>(c.sessionEpoch), static_cast<unsigned long long>(c.controlRevision),
		static_cast<unsigned long long>(c.groupsRevision), static_cast<unsigned long long>(c.notice),
		c.enabled ? "true" : "false", c.pending ? "true" : "false");
	if (ready) std::printf(",\"scene\":%u", c.scene);
	if (ready) PrintCampaignBox();
	std::fputs("}", stdout); FlushReply();
}

void ReplyMeanwhileInput(std::uint64_t request, const std::array<std::uint64_t, 5>& values, unsigned& count) noexcept
{
	FullEngineCoopClientMeanwhileControls c;
	if (count >= MaximumCampaignUiInputs || (GetCurrentScreen() != INIT_SCREEN && GetCurrentScreen() != GAME_SCREEN) ||
		!CaptureFullEngineCoopClientMeanwhileControls(c) || !c.enabled || c.pending || GetInputQueueStatistics().queued ||
		c.sessionEpoch != values[0] || c.controlRevision != values[1] || c.groupsRevision != values[2] ||
		c.notice != values[3] || !values[4] || values[4] > 4)
	{ ReplyError(request, "meanwhile input requires the exact visible scene and an idle input queue"); return; }
	// Stock's message-box keys: the first two are the scene's OK, the others its SKIP.
	constexpr std::array<UINT32, 4> keys{{ENTER, 'o', ESC, 'n'}};
	++count;
	const auto before = GetInputQueueStatistics();
	QueueEvent(KEY_DOWN, keys[values[4] - 1], 0); QueueEvent(KEY_UP, keys[values[4] - 1], 0);
	const auto after = GetInputQueueStatistics();
	if (after.accepted - before.accepted != 2 || after.queued != 2 || after.dropped != before.dropped || after.evictedForRelease != before.evictedForRelease)
	{ ReplyError(request, "meanwhile key pair was not queued completely; input budget consumed"); return; }
	std::printf("%s{\"request\":%llu,\"kind\":\"meanwhile_input\",\"queued\":true,\"key\":%u,\"queued_events\":2,\"input_count\":%u}",
		ReplyPrefix, static_cast<unsigned long long>(request), static_cast<unsigned>(values[4]), count);
	FlushReply();
}

void ReplyBattleNoticeUi(std::uint64_t request) noexcept
{
	FullEngineCoopClientBattleNoticeControls c;
	const bool ready = CaptureFullEngineCoopClientBattleNoticeControls(c);
	std::printf("%s{\"request\":%llu,\"kind\":\"battle_notice_ui\",\"ready\":%s", ReplyPrefix,
		static_cast<unsigned long long>(request), ready ? "true" : "false");
	if (ready) std::printf(",\"session\":%llu,\"control_revision\":%llu,\"groups_revision\":%llu,\"notice\":%llu,\"enabled\":%s,\"pending\":%s",
		static_cast<unsigned long long>(c.sessionEpoch), static_cast<unsigned long long>(c.controlRevision),
		static_cast<unsigned long long>(c.groupsRevision), static_cast<unsigned long long>(c.notice),
		c.enabled ? "true" : "false", c.pending ? "true" : "false");
	if (ready) std::printf(",\"outcome\":%u,\"x\":%u,\"y\":%u,\"z\":%u,\"sector_control_lost\":%s,\"militia_lost\":%u,\"enemies_killed\":%u",
		c.kind, c.x, c.y, c.z, c.sectorControlLost ? "true" : "false", c.militiaLost, c.enemiesKilled);
	if (ready) PrintCampaignBox();
	std::fputs("}", stdout); FlushReply();
}

void ReplyBattleNoticeInput(std::uint64_t request, const std::array<std::uint64_t, 5>& values, unsigned& count) noexcept
{
	FullEngineCoopClientBattleNoticeControls c;
	if (count >= MaximumCampaignUiInputs || (GetCurrentScreen() != INIT_SCREEN && GetCurrentScreen() != GAME_SCREEN) ||
		!CaptureFullEngineCoopClientBattleNoticeControls(c) || !c.enabled || c.pending || GetInputQueueStatistics().queued ||
		c.sessionEpoch != values[0] || c.controlRevision != values[1] || c.groupsRevision != values[2] ||
		c.notice != values[3] || !values[4] || values[4] > 4)
	{ ReplyError(request, "battle_notice input requires the exact visible battle notice and an idle input queue"); return; }
	// Stock's OK-box keys: Enter, O, Esc and N each answer OK.
	constexpr std::array<UINT32, 4> keys{{ENTER, 'o', ESC, 'n'}};
	++count;
	const auto before = GetInputQueueStatistics();
	QueueEvent(KEY_DOWN, keys[values[4] - 1], 0); QueueEvent(KEY_UP, keys[values[4] - 1], 0);
	const auto after = GetInputQueueStatistics();
	if (after.accepted - before.accepted != 2 || after.queued != 2 || after.dropped != before.dropped || after.evictedForRelease != before.evictedForRelease)
	{ ReplyError(request, "battle_notice key pair was not queued completely; input budget consumed"); return; }
	std::printf("%s{\"request\":%llu,\"kind\":\"battle_notice_input\",\"queued\":true,\"key\":%u,\"queued_events\":2,\"input_count\":%u}",
		ReplyPrefix, static_cast<unsigned long long>(request), static_cast<unsigned>(values[4]), count);
	FlushReply();
}


// One ASCII word of the exit menu as a JSON string.
void PrintMenuWord(const std::array<char, 24>& word) noexcept
{
	std::printf("\"");
	for (const char character : word)
	{
		if (character == '\0') break;
		if (character == '"' || character == '\\') std::printf("\\%c", character);
		else if (character >= 32 && character < 127) std::printf("%c", character);
	}
	std::printf("\"");
}

// Stock's "Exiting Sector" menu as the last frame drew it (11.26): "ok" and
// "cancel" are its buttons, "options" the selected merc's, the squad's and the
// load's words with their states; "exit_tile" the exit tile it opened for (-1
// for a map edge) and "exit_walking" an OK waiting for the merc's walk there.
void PrintExitMenu(const FullEngineCoopClientReturnToMapControls& c) noexcept
{
	std::printf(",\"menu\":{\"shown\":%s,\"rect\":[%d,%d,%d,%d],\"ok\":[%d,%d,%d,%d],\"cancel\":[%d,%d,%d,%d],\"labels\":[",
		c.menuShown ? "true" : "false", int(c.menuBox[0]), int(c.menuBox[1]), int(c.menuBox[2]), int(c.menuBox[3]),
		int(c.menuButtons[0][0]), int(c.menuButtons[0][1]), int(c.menuButtons[0][2]), int(c.menuButtons[0][3]),
		int(c.menuButtons[1][0]), int(c.menuButtons[1][1]), int(c.menuButtons[1][2]), int(c.menuButtons[1][3]));
	PrintMenuWord(c.menuLabels[0]); std::printf(","); PrintMenuWord(c.menuLabels[1]);
	std::printf("],\"options\":[");
	for (std::size_t option = 0; option < c.menuOptions.size(); ++option)
	{
		std::printf(option ? ",[" : "[");
		PrintMenuWord(c.menuOptions[option]);
		std::printf(",%s,%s]", c.menuOn[option] ? "true" : "false", c.menuEnabled[option] ? "true" : "false");
	}
	std::printf("]},\"exit_tile\":%d,\"exit_walking\":%s", int(c.exitTile), c.exitWalking ? "true" : "false");
}

// The exits of a secured sector, or (`battle`) of a battle the squad may walk
// out of: the same Screen state, reported apart.
void ReplyReturnMapUi(std::uint64_t request, bool battle) noexcept
{
	FullEngineCoopClientReturnToMapControls c;
	const bool ready = CaptureFullEngineCoopClientReturnToMapControls(c) && (c.battle != 0) == battle;
	std::printf("%s{\"request\":%llu,\"kind\":\"%s\",\"ready\":%s", ReplyPrefix,
		static_cast<unsigned long long>(request), battle ? "retreat_ui" : "return_map_ui", ready ? "true" : "false");
	if (ready && battle) std::printf(",\"battle\":%llu", static_cast<unsigned long long>(c.battle));
	if (ready) std::printf(",\"session\":%llu,\"control_revision\":%llu,\"groups_revision\":%llu,\"sector\":%u,\"armed\":%s,\"exit_armed\":%s,\"exit_group\":[%u,%u],\"edge_armed\":%s,\"edge\":[%u,%u],\"bandage_armed\":%s,\"enabled\":%s,\"pending\":%s",
		static_cast<unsigned long long>(c.sessionEpoch), static_cast<unsigned long long>(c.controlRevision),
		static_cast<unsigned long long>(c.groupsRevision), static_cast<unsigned>(c.securedSector),
		c.armed ? "true" : "false", c.exitArmed ? "true" : "false", unsigned(c.exitGroup.slot), unsigned(c.exitGroup.incarnation),
		c.edgeArmed ? "true" : "false", unsigned(c.edgeX), unsigned(c.edgeY), c.bandageArmed ? "true" : "false",
		c.enabled ? "true" : "false", c.pending ? "true" : "false");
	if (ready) std::printf(",\"map_view\":%s,\"map_panel\":%s", c.mapView ? "true" : "false", c.mapPanel ? "true" : "false");
	if (ready)
	{
		std::printf(",\"ui_message\":{\"shown\":%s,\"box\":[%d,%d,%d,%d],\"text\":\"",
			c.uiMessageShown ? "true" : "false", int(c.uiMessageBox[0]), int(c.uiMessageBox[1]), int(c.uiMessageBox[2]),
			int(c.uiMessageBox[3]));
		for (const char character : c.uiMessage)
		{
			if (character == '\0') break;
			if (character == '"' || character == '\\') std::printf("\\%c", character);
			else if (character >= 32 && character < 127) std::printf("%c", character);
		}
		std::printf("\"}");
		PrintTacticalBox();
		const CoopClientItemBoxControls itemBox = CaptureCoopClientItemBoxControls();
		PrintItemBox(itemBox);
		PrintMoneyBox(itemBox);
		PrintItemLists();
		PrintExitMenu(c);
	}
	std::fputs("}", stdout); FlushReply();
}

// Queues one shipping Screen key pair: 1 = m (stock's map key: this player's map over
// the loaded sector, and back), 2 = Enter (YES), 3 = Esc (NO), 4 = - (stock's slower
// time: over a won sector every time key first asks to leave for the map, which arms
// the return, and this one runs no time afterwards). An exit grid is armed and taken by
// clicking it
// (stock's exit arrows, 11.5), a map edge by clicking its exit arrow (1.3).
// `armed` is the confirmation mask: 1 return and 8 auto-bandage (stock's
// Alt+A, sent with TACTICAL_KEY ALT_A), each asked in stock's YES/NO box
// (11.24), 2 exit grid, 4 map edge.
void ReplyReturnMapInput(std::uint64_t request, const std::array<std::uint64_t, 6>& values, unsigned& count) noexcept
{
	FullEngineCoopClientReturnToMapControls c;
	if (count >= MaximumCampaignUiInputs || (GetCurrentScreen() != INIT_SCREEN && GetCurrentScreen() != GAME_SCREEN) ||
		!CaptureFullEngineCoopClientReturnToMapControls(c) || !c.enabled || c.pending || GetInputQueueStatistics().queued ||
		c.battle || c.sessionEpoch != values[0] || c.controlRevision != values[1] || c.groupsRevision != values[2] ||
		c.securedSector != values[3] ||
		((c.armed ? 1u : 0u) | (c.exitArmed ? 2u : 0u) | (c.edgeArmed ? 4u : 0u) | (c.bandageArmed ? 8u : 0u)) != values[4] ||
		!values[5] || values[5] > 4)
	{ ReplyError(request, "return-to-map input requires the exact visible secured sector/confirmation and an idle input queue"); return; }
	constexpr std::array<UINT32, 4> keys{{'m', ENTER, ESC, '-'}};
	++count;
	const auto before = GetInputQueueStatistics();
	QueueEvent(KEY_DOWN, keys[values[5] - 1], 0); QueueEvent(KEY_UP, keys[values[5] - 1], 0);
	const auto after = GetInputQueueStatistics();
	if (after.accepted - before.accepted != 2 || after.queued != 2 || after.dropped != before.dropped || after.evictedForRelease != before.evictedForRelease)
	{ ReplyError(request, "return-to-map key pair was not queued completely; input budget consumed"); return; }
	std::printf("%s{\"request\":%llu,\"kind\":\"return_map_input\",\"queued\":true,\"key\":%u,\"queued_events\":2,\"input_count\":%u}",
		ReplyPrefix, static_cast<unsigned long long>(request), static_cast<unsigned>(values[5]), count);
	FlushReply();
}

void ReplyHandOverUi(std::uint64_t request) noexcept
{
	FullEngineCoopClientHandOverControls c;
	const bool ready = CaptureFullEngineCoopClientHandOverControls(c);
	std::printf("%s{\"request\":%llu,\"kind\":\"hand_over_ui\",\"ready\":%s", ReplyPrefix,
		static_cast<unsigned long long>(request), ready ? "true" : "false");
	if (ready) std::printf(",\"session\":%llu,\"selected\":[%u,%u],\"armed\":[%u,%u],\"enabled\":%s,\"pending\":%s",
		static_cast<unsigned long long>(c.sessionEpoch), unsigned(c.selected.slot), unsigned(c.selected.incarnation),
		unsigned(c.armed.slot), unsigned(c.armed.incarnation), c.enabled ? "true" : "false", c.pending ? "true" : "false");
	if (ready) PrintTacticalBox();
	std::fputs("}", stdout); FlushReply();
}

// Queues one shipping Screen key pair: 1 = Alt+J (arm the hand-over of the
// selected merc; plain J climbs), 2 = Enter (confirm), 3 = Esc. `selected` and `armed` must match what the
// Screen shows, so a key never applies to another merc.
void ReplyHandOverInput(std::uint64_t request, const std::array<std::uint64_t, 6>& values, unsigned& count) noexcept
{
	FullEngineCoopClientHandOverControls c;
	if (count >= MaximumCampaignUiInputs || (GetCurrentScreen() != INIT_SCREEN && GetCurrentScreen() != GAME_SCREEN) ||
		!CaptureFullEngineCoopClientHandOverControls(c) || !c.enabled || c.pending || GetInputQueueStatistics().queued ||
		c.sessionEpoch != values[0] || c.selected.slot != values[1] || c.selected.incarnation != values[2] ||
		c.armed.slot != (values[3] & 0xFFFFu) || c.armed.incarnation != (values[3] >> 16) || !values[5] || values[5] > 3 ||
		values[4])
	{ ReplyError(request, "hand-over input requires the exact visible selection/confirmation and an idle input queue"); return; }
	constexpr std::array<UINT32, 3> keys{{'j', ENTER, ESC}};
	++count;
	const auto before = GetInputQueueStatistics();
	// The queue stamps each event with the current modifier state.
	const UINT16 alt = gfAltState;
	if (values[5] == 1) gfAltState = ALT_DOWN;
	QueueEvent(KEY_DOWN, keys[values[5] - 1], 0);
	gfAltState = alt;
	QueueEvent(KEY_UP, keys[values[5] - 1], 0);
	const auto after = GetInputQueueStatistics();
	if (after.accepted - before.accepted != 2 || after.queued != 2 || after.dropped != before.dropped || after.evictedForRelease != before.evictedForRelease)
	{ ReplyError(request, "hand-over key pair was not queued completely; input budget consumed"); return; }
	std::printf("%s{\"request\":%llu,\"kind\":\"hand_over_input\",\"queued\":true,\"key\":%u,\"queued_events\":2,\"input_count\":%u}",
		ReplyPrefix, static_cast<unsigned long long>(request), static_cast<unsigned>(values[5]), count);
	FlushReply();
}

// One [left, top, right, bottom] box as JSON.
void PrintCornerBox(const std::array<std::int32_t, 4>& box) noexcept
{
	std::printf("[%d,%d,%d,%d]", int(box[0]), int(box[1]), int(box[2]), int(box[3]));
}

// Stock's talk panel as the last frame drew it (11.27a): "panel" with its box,
// the NPC's name, the big face's file, the busy shade, the six rows (word,
// box, enabled, lit), Done and the subtitle box. Boxes include both corners,
// as stock's mouse regions do.
void PrintTalkPanel() noexcept
{
	FullEngineCoopClientTalkPanelControls panel;
	if (!CaptureFullEngineCoopClientTalkPanel(panel)) return;
	std::printf(",\"panel\":{\"shown\":%s", panel.shown ? "true" : "false");
	if (panel.shown)
	{
		std::fputs(",\"box\":", stdout); PrintCornerBox(panel.panel);
		std::fputs(",\"name\":", stdout);
		std::array<char, 24> word{};
		for (std::size_t i = 0; i + 1 < word.size() && panel.name[i] != '\0'; ++i) word[i] = panel.name[i];
		PrintMenuWord(word);
		std::printf(",\"face\":\"");
		for (const char character : panel.face)
		{
			if (character == '\0') break;
			if (character == '\\') std::fputs("\\\\", stdout);
			else if (character >= 32 && character < 127 && character != '"') std::printf("%c", character);
		}
		std::printf("\",\"shaded\":%s,\"rows\":[", panel.shaded ? "true" : "false");
		for (std::size_t row = 0; row < panel.rows.size(); ++row)
		{
			std::printf("%s{\"word\":", row ? "," : "");
			PrintMenuWord(panel.words[row]);
			std::fputs(",\"box\":", stdout); PrintCornerBox(panel.rows[row]);
			std::printf(",\"enabled\":%s,\"lit\":%s}", panel.rowEnabled[row] ? "true" : "false",
				panel.rowLit[row] ? "true" : "false");
		}
		std::fputs("],\"done\":{\"word\":", stdout);
		PrintMenuWord(panel.doneWord);
		std::fputs(",\"box\":", stdout); PrintCornerBox(panel.done);
		std::printf(",\"enabled\":%s,\"lit\":%s,\"pressed\":%s},\"subtitle\":{\"shown\":%s",
			panel.doneEnabled ? "true" : "false", panel.doneLit ? "true" : "false",
			panel.donePressed ? "true" : "false", panel.subtitleShown ? "true" : "false");
		if (panel.subtitleShown) { std::fputs(",\"box\":", stdout); PrintCornerBox(panel.subtitle); }
		std::fputs("}", stdout);
	}
	std::fputs("}", stdout);
}

void ReplyConversation(std::uint64_t request) noexcept
{
	CoopSession::CoopConversation c;
	const bool ready = GetFullEngineCoopClientRuntime().conversation(c);
	std::printf("%s{\"request\":%llu,\"kind\":\"conversation\",\"ready\":%s", ReplyPrefix,
		static_cast<unsigned long long>(request), ready ? "true" : "false");
	if (ready)
	{
		std::printf(",\"revision\":%llu,\"conversation\":%u,\"npc_profile\":%u,\"merc_profile\":%u,"
			"\"npc\":[%u,%u],\"merc\":[%u,%u],\"speaking\":%s,\"quote\":[",
			static_cast<unsigned long long>(c.revision), static_cast<unsigned>(c.conversation), unsigned(c.npcProfile),
			unsigned(c.mercProfile), unsigned(c.npc.slot), unsigned(c.npc.incarnation), unsigned(c.merc.slot),
			unsigned(c.merc.incarnation), c.speaking ? "true" : "false");
		for (std::size_t i = 0; i < c.quoteLength; ++i) std::printf("%s%u", i ? "," : "", unsigned(c.quote[i]));
		std::fputs("]", stdout);
		const TacticalEntityId selected = GetFullEngineCoopClientSelectedActor();
		const TacticalEntityId target = GetFullEngineCoopClientTalkTarget();
		std::printf(",\"answerable\":%s,\"npc_source\":%s,\"selected\":[%u,%u],\"talk_target\":[%u,%u]",
			GetFullEngineCoopClientRuntime().conversationUse(c) != CoopSession::CoopConversationUse::None ? "true" : "false",
			c.npcSource ? "true" : "false",
			unsigned(selected.slot), unsigned(selected.incarnation), unsigned(target.slot), unsigned(target.incarnation));
		FullEngineCoopClientPresentationView view;
		if (GetFullEngineCoopClientRuntime().presentationView(view))
		{
			std::printf(",\"outstanding\":%llu,\"receipt\":", static_cast<unsigned long long>(view.outstandingCommandId));
			if (view.hasLastReceipt)
				std::printf("{\"command\":%llu,\"status\":%u,\"reason\":%u}",
					static_cast<unsigned long long>(view.lastReceipt.commandId),
					unsigned(view.lastReceipt.status), unsigned(view.lastReceipt.reason));
			else std::fputs("null", stdout);
		}
		PrintTalkPanel();
	}
	std::fputs("}", stdout); FlushReply();
}

// The client's view of the server's live exit-grid table: bound only while it
// speaks for the committed world, when the Screen's exit lookup reads it.
void ReplyExitGrids(std::uint64_t request) noexcept
{
	FullEngineCoopClientPresentationView view;
	const bool ready = GetFullEngineCoopClientRuntime().presentationView(view);
	const CoopSession::CoopExitGrids* const exits = ready ? view.exitGrids : nullptr;
	std::printf("%s{\"request\":%llu,\"kind\":\"exit_grids\",\"ready\":%s,\"bound\":%s", ReplyPrefix,
		static_cast<unsigned long long>(request), ready ? "true" : "false", exits ? "true" : "false");
	if (exits)
	{
		std::printf(",\"revision\":%llu,\"world\":%llu,\"sector\":[%d,%d,%d],\"exits\":[",
			static_cast<unsigned long long>(exits->revision), static_cast<unsigned long long>(exits->worldGeneration),
			int(exits->sectorX), int(exits->sectorY), int(exits->sectorZ));
		for (std::size_t i = 0; i < exits->count; ++i)
		{
			const CoopSession::CoopExitGrid& exit = exits->entries[i];
			std::printf("%s[%d,%d,%u,%u,%u]", i ? "," : "", int(exit.grid), int(exit.destinationGrid),
				unsigned(exit.sectorX), unsigned(exit.sectorY), unsigned(exit.sectorZ));
		}
		std::fputs("]", stdout);
	}
	std::fputs("}", stdout); FlushReply();
}

// SHADES: writes how bright the client's drawn map is to shades.json in its run
// root, and answers how many lamps the server says burn there.
void ReplyShades(std::uint64_t request) noexcept
{
	FullEngineCoopClientPresentationView view;
	const bool ready = GetFullEngineCoopClientRuntime().presentationView(view) && IsWorldPreparedForStaticPresentation();
	const unsigned lamps = ready && view.lamps ? unsigned(view.lamps->count) : 0;
	bool written = false;
	try { written = ready && WriteInstalledShades("shades.json", lamps); }
	catch (...) {}
	std::printf("%s{\"request\":%llu,\"kind\":\"shades\",\"ready\":%s,\"bound\":%s,\"lamps\":%u}", ReplyPrefix,
		static_cast<unsigned long long>(request), written ? "true" : "false",
		ready && view.lamps ? "true" : "false", lamps);
	FlushReply();
}

// The rooms of the client's drawn map: number, tiles, roof pieces drawn over
// them, roof pieces taken off, and up to five of the room's tiles.
void ReplyRooms(std::uint64_t request) noexcept
{
	struct Room { unsigned tiles = 0, drawn = 0, taken = 0; std::vector<INT32> grids; };
	FullEngineCoopClientPresentationView view;
	const bool ready = GetFullEngineCoopClientRuntime().presentationView(view) && gusWorldRoomInfo != nullptr &&
		IsWorldPreparedForStaticPresentation();
	std::printf("%s{\"request\":%llu,\"kind\":\"rooms\",\"ready\":%s,\"bound\":%s", ReplyPrefix,
		static_cast<unsigned long long>(request), ready ? "true" : "false",
		ready && view.revealedRooms ? "true" : "false");
	if (ready)
	{
		std::fputs(",\"seen\":[", stdout);
		for (std::size_t i = 0; view.revealedRooms && i < view.revealedRooms->count; ++i)
			std::printf("%s%u", i ? "," : "", unsigned(view.revealedRooms->rooms[i]));
		std::map<unsigned, Room> rooms;
		for (INT32 grid = 0; grid < WORLD_MAX; ++grid)
		{
			if (!gusWorldRoomInfo[grid]) continue;
			Room& room = rooms[gusWorldRoomInfo[grid]];
			++room.tiles;
			room.grids.push_back(grid);
			for (const LEVELNODE* node = GetMapElement(grid).pRoofHead; node != nullptr; node = node->pNext)
				if ((node->uiFlags & LEVELNODE_WIREFRAME) == 0) ++((node->uiFlags & LEVELNODE_HIDDEN) ? room.taken : room.drawn);
		}
		std::fputs("],\"rooms\":[", stdout);
		bool first = true;
		for (const auto& entry : rooms)
		{
			const Room& room = entry.second;
			std::printf("%s[%u,%u,%u,%u,[", first ? "" : ",", entry.first, room.tiles, room.drawn, room.taken);
			for (std::size_t i = 0; i < 5 && i < room.grids.size(); ++i)
				std::printf("%s%d", i ? "," : "", int(room.grids[(2 * i + 1) * room.grids.size() / 10]));
			std::fputs("]]", stdout);
			first = false;
		}
		std::fputs("]", stdout);
	}
	std::fputs("}", stdout); FlushReply();
}

// The two YES/NO questions the players share: the enemy's surrender offer, and
// what somebody in the sector asks the squad.
struct SharedQuestion
{
	std::uint64_t sessionEpoch = 0, controlRevision = 0, groupsRevision = 0, id = 0;
	bool enabled = false, pending = false;
};
bool CaptureSharedQuestion(bool npc, SharedQuestion& output) noexcept
{
	FullEngineCoopClientSurrenderControls offer;
	FullEngineCoopClientNpcQuestionControls question;
	if (npc ? !CaptureFullEngineCoopClientNpcQuestionControls(question) : !CaptureFullEngineCoopClientSurrenderControls(offer))
		return false;
	output = npc ? SharedQuestion{question.sessionEpoch, question.controlRevision, question.groupsRevision, question.question,
			question.enabled, question.pending}
		: SharedQuestion{offer.sessionEpoch, offer.controlRevision, offer.groupsRevision, offer.offer, offer.enabled, offer.pending};
	return true;
}

void ReplySharedQuestionUi(std::uint64_t request, bool npc) noexcept
{
	SharedQuestion c;
	const bool ready = CaptureSharedQuestion(npc, c);
	std::printf("%s{\"request\":%llu,\"kind\":\"%s_ui\",\"ready\":%s", ReplyPrefix,
		static_cast<unsigned long long>(request), npc ? "question" : "surrender", ready ? "true" : "false");
	if (ready) std::printf(",\"session\":%llu,\"control_revision\":%llu,\"groups_revision\":%llu,\"%s\":%llu,\"enabled\":%s,\"pending\":%s",
		static_cast<unsigned long long>(c.sessionEpoch), static_cast<unsigned long long>(c.controlRevision),
		static_cast<unsigned long long>(c.groupsRevision), npc ? "question" : "offer", static_cast<unsigned long long>(c.id),
		c.enabled ? "true" : "false", c.pending ? "true" : "false");
	if (ready) PrintCampaignBox();
	std::fputs("}", stdout); FlushReply();
}

void ReplySharedQuestionInput(std::uint64_t request, bool npc, const std::array<std::uint64_t, 5>& values, unsigned& count) noexcept
{
	SharedQuestion c;
	if (count >= MaximumCampaignUiInputs || (GetCurrentScreen() != INIT_SCREEN && GetCurrentScreen() != GAME_SCREEN) ||
		!CaptureSharedQuestion(npc, c) || !c.enabled || c.pending || GetInputQueueStatistics().queued ||
		c.sessionEpoch != values[0] || c.controlRevision != values[1] || c.groupsRevision != values[2] ||
		c.id != values[3] || !values[4] || values[4] > 4)
	{ ReplyError(request, "the answer requires the exact visible question and an idle input queue"); return; }
	// Stock's YES/NO-box keys: N and Esc answer NO (fight on), Y and Enter YES.
	constexpr std::array<UINT32, 4> keys{{'n', 'y', ENTER, ESC}};
	++count;
	const auto before = GetInputQueueStatistics();
	QueueEvent(KEY_DOWN, keys[values[4] - 1], 0); QueueEvent(KEY_UP, keys[values[4] - 1], 0);
	const auto after = GetInputQueueStatistics();
	if (after.accepted - before.accepted != 2 || after.queued != 2 || after.dropped != before.dropped || after.evictedForRelease != before.evictedForRelease)
	{ ReplyError(request, "the answer's key pair was not queued completely; input budget consumed"); return; }
	std::printf("%s{\"request\":%llu,\"kind\":\"%s_input\",\"queued\":true,\"key\":%u,\"queued_events\":2,\"input_count\":%u}",
		ReplyPrefix, static_cast<unsigned long long>(request), npc ? "question" : "surrender", static_cast<unsigned>(values[4]), count);
	FlushReply();
}

void ReplyCampaignInput(std::uint64_t request, const CampaignInputArguments& values, unsigned& count) noexcept
{
	FullEngineCoopClientCampaignControls controls;
	if (count >= MaximumCampaignUiInputs)
	{ ReplyError(request, "campaign input budget exhausted for this client process"); return; }
	if (GetCurrentScreen() != INIT_SCREEN ||
		!CaptureFullEngineCoopClientCampaignControls(controls) || !controls.enabled || GetInputQueueStatistics().queued ||
		controls.sessionEpoch != values[0] || controls.controlRevision != values[1] || controls.groupsRevision != values[2] ||
		controls.decision != values[3] || controls.selected.slot != values[4] || controls.selected.incarnation != values[5] ||
		values[6] != 0 || values[7] != 0 ||
		(controls.timeLeadArmed ? 32u : 0u) != values[8])
	{ ReplyError(request, "campaign input requires exact current strategic screen choices and an idle input queue"); return; }
	// Key 17, 'o', no longer arms an assignment mode (S2f: stock's assignment
	// menu on the list gives every order); stock's OK box still answers it.
	// Key 18 was 'c', the contract keys the list's contract column retired
	// (S2b); the later keys keep their numbers. Key 22 is stock's Space on the
	// map (S3's time toggle). Keys 11 and 12 were 'e' and 'r', a battle's
	// entry and retreat, which stock's pre-battle panel answers now (S4a).
	// Keys 20 and 21, 'y' and 'n', answer stock's YES/NO boxes, as stock's
	// message box takes them (S4b's reinforcement question, S2e's fee).
	// Keys 13 to 16 were 'p', '1', '2' and '3', the time keys stock's time
	// controls under the map replaced (S5a: MAP_KEY SPACE, PLUS and MINUS).
	// Keys 1 to 6 were Tab, [ and the arrows, the group keys and the
	// destination cursor that Enter confirmed: travel is the mouse's on
	// stock's map (S1), and stock's arrows pick mercs and scroll the message
	// list (S5b: MAP_KEY LEFT, RIGHT, UP, DOWN). The destination values stay
	// 0 so the command keeps its shape. Keys 9 and 10 were 'a' and 's', a
	// squad's notice's acknowledgment and stop, which stock's OK or
	// Continue/Stop box answers now (S4c; Enter and Esc, keys 7 and 8, are
	// its keys). Key 19 was 't', which armed the time-lead hand-over that
	// Enter confirmed: stock's boxes on the time controls replaced it (S5d,
	// a click on them or the leader's right click on the clock), and T is
	// stock's Teams key on the map.
	constexpr std::array<UINT32, 22> keys{{0, 0, 0, 0, 0, 0,
		ENTER, ESC, 0, 0, 0, 0, 0, 0, 0, 0, 'o', 0, 0, 'y', 'n', SPACE}};
	const auto key = static_cast<unsigned>(values[9]);
	if (!key || key > keys.size() || !keys[key - 1]) { ReplyError(request, "unknown campaign screen key"); return; }
	if (key == 22)
	{
		CoopSession::CoopCampaignStatus status; bool leader = false;
		if (!GetFullEngineCoopClientRuntime().campaignStatus(status, leader) || !leader || status.arrival.decision)
		{ ReplyError(request, "campaign time input requires the current time leader without an arrival hold"); return; }
	}
	++count;
	const auto before = GetInputQueueStatistics();
	QueueEvent(KEY_DOWN, keys[key - 1], 0);
	QueueEvent(KEY_UP, keys[key - 1], 0);
	const auto after = GetInputQueueStatistics();
	if (after.accepted - before.accepted != 2 || after.queued != 2 || after.dropped != before.dropped ||
		after.evictedForRelease != before.evictedForRelease)
	{ ReplyError(request, "campaign keyboard pair was not completely queued; input budget consumed"); return; }
	std::printf("%s{\"request\":%llu,\"kind\":\"campaign_input\",\"queued\":true,\"key\":%u,\"queued_events\":2,\"input_count\":%u}",
		ReplyPrefix, static_cast<unsigned long long>(request), key, count);
	FlushReply();
}

void ReplyCampaignCapture(std::uint64_t request, std::uint64_t epoch, std::uint64_t decision, bool& captured) noexcept
{
	CoopSession::CoopCampaignStatus status; bool localLeader = false;
	if (captured || GetCurrentScreen() != INIT_SCREEN || !GetFullEngineCoopClientRuntime().campaignStatus(status, localLeader) ||
		status.sessionEpoch != epoch || !decision || status.arrival.decision != decision)
	{ ReplyError(request, "campaign capture requires the exact pending arrival screen; no retry"); return; }
	struct stat info{};
	const int directory = lstat("Screenshots", &info);
	if ((directory == 0 && !S_ISDIR(info.st_mode)) || (directory != 0 && errno != ENOENT) ||
		lstat(InventoryScreenshot, &info) == 0 || errno != ENOENT)
	{ ReplyError(request, "campaign capture requires a fresh private native screenshot path"); return; }
	captured = true;
	PrintScreen();
	std::printf("%s{\"request\":%llu,\"kind\":\"campaign_capture\",\"queued\":true,\"session\":%llu,\"decision\":%llu,\"screenshot\":\"%s\"}",
		ReplyPrefix, static_cast<unsigned long long>(request), static_cast<unsigned long long>(epoch),
		static_cast<unsigned long long>(decision), InventoryScreenshot);
	FlushReply();
}

void ReplyGroups(std::uint64_t request) noexcept
{
	CoopSession::CoopCampaignGroups groups;
	const bool ready = GetFullEngineCoopClientRuntime().campaignGroups(groups);
	std::printf("%s{\"request\":%llu,\"kind\":\"groups\",\"ready\":%s", ReplyPrefix,
		static_cast<unsigned long long>(request), ready ? "true" : "false");
	if (ready)
	{
		std::printf(",\"session\":%llu,\"revision\":%llu,\"available\":%s,\"groups\":[",
			static_cast<unsigned long long>(groups.sessionEpoch), static_cast<unsigned long long>(groups.revision),
			groups.available ? "true" : "false");
		for (std::size_t i = 0; i < groups.groupCount; ++i)
		{
			const auto& g = groups.groups[i];
			std::printf("%s{\"slot\":%u,\"inc\":%u,\"x\":%u,\"y\":%u,\"z\":%u,\"between\":%s,\"vehicle\":%s,"
				"\"next_x\":%u,\"next_y\":%u,\"transport\":%u,\"destination_x\":%u,\"destination_y\":%u,"
				"\"arrival_minutes\":%u,\"traverse_minutes\":%u,\"members\":[",
				i ? "," : "", unsigned(g.id.slot), unsigned(g.id.incarnation), unsigned(g.x), unsigned(g.y), unsigned(g.z),
				g.betweenSectors ? "true" : "false", g.vehicle ? "true" : "false", unsigned(g.nextX), unsigned(g.nextY),
				unsigned(g.transportationMask), unsigned(g.destinationX), unsigned(g.destinationY), unsigned(g.arrivalMinutes), unsigned(g.traverseMinutes));
			for (std::size_t j = 0; j < g.memberCount; ++j)
			{
				const auto& member = groups.members[g.firstMember + j];
				std::printf("%s{\"slot\":%u,\"inc\":%u,\"profile\":%u,\"assignment\":%d}", j ? "," : "",
					unsigned(member.actor.slot), unsigned(member.actor.incarnation), unsigned(member.profile), int(member.assignment));
			}
			std::fputs("]}", stdout);
		}
		std::fputs("]", stdout);
	}
	std::fputs("}", stdout); FlushReply();
}

void ReplyMove(std::uint64_t request, TacticalEntityId actor,
	std::int32_t destination, FullEngineCoopClientController& controller)
	noexcept
{
	FullEngineCoopClientRuntime& runtime =
		GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView presentation;
	if (!runtime.presentationView(presentation) ||
		presentation.snapshot == nullptr)
	{
		ReplyControllerRejected(request);
		return;
	}

	FullEngineCoopClientControllerView view = ControllerView(presentation);
	controller.synchronize(view);
	const FullEngineCoopClientPresentationInteractionResult selected =
		DispatchFullEngineCoopClientPresentationClick(controller, view,
			FullEngineCoopClientPresentationClick{
				FullEngineCoopClientPresentationClickKind::RosterActor,
				actor, -1});
	if (selected.kind !=
		FullEngineCoopClientPresentationInteractionKind::ActorSelected)
	{
		ReplyControllerRejected(request);
		return;
	}
	const FullEngineCoopClientPresentationInteractionResult move =
		DispatchFullEngineCoopClientPresentationClick(controller, view,
			FullEngineCoopClientPresentationClick{
				FullEngineCoopClientPresentationClickKind::WorldGrid,
				{}, destination});
	if (move.kind != FullEngineCoopClientPresentationInteractionKind::IntentReady ||
		!move.intent)
	{
		ReplyControllerRejected(request);
		return;
	}

	const CoopSession::FullEngineCoopClientResult result =
		runtime.sendIntent(move.intent.actor, move.intent.payload);
	std::uint64_t command = 0;
	FullEngineCoopClientPresentationView refreshed;
	if (result == CoopSession::FullEngineCoopClientResult::Success &&
		runtime.presentationView(refreshed))
		command = refreshed.outstandingCommandId;
	std::printf(
		"%s{\"request\":%llu,\"kind\":\"move\","
		"\"submitted\":%s,\"result\":%u,\"command\":%llu}",
		ReplyPrefix, static_cast<unsigned long long>(request),
		result == CoopSession::FullEngineCoopClientResult::Success
			? "true" : "false",
		static_cast<unsigned>(result),
		static_cast<unsigned long long>(command));
	FlushReply();
}

void ReplyFire(std::uint64_t request, TacticalEntityId shooter,
	TacticalEntityId target, std::uint8_t aim, FullEngineCoopClientController& controller)
	noexcept
{
	// The test driver requests a fresh targeting interaction each time. Clear
	// a failed attempt too, so a subsequent MOVE cannot become target selection.
	controller.cancelAttackTargeting();
	FullEngineCoopClientRuntime& runtime =
		GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView presentation;
	if (!runtime.presentationView(presentation) ||
		presentation.snapshot == nullptr)
	{
		ReplyControllerRejected(request, "fire");
		return;
	}

	const FullEngineCoopClientControllerView view = ControllerView(presentation);
	controller.synchronize(view);
	if (!controller.selectActor(view, shooter) ||
		!controller.beginAttackTargeting(view) ||
		!controller.selectAttackTarget(view, target) ||
		(controller.attackAimTime() != aim &&
		 !controller.adjustAttackAim(static_cast<int>(aim) - static_cast<int>(controller.attackAimTime()))))
	{
		controller.cancelAttackTargeting();
		ReplyControllerRejected(request, "fire");
		return;
	}
	const FullEngineCoopClientIntentRequest fire =
		controller.submitAimedFirearmAttack(view);
	controller.cancelAttackTargeting();
	if (!fire)
	{
		ReplyControllerRejected(request, "fire");
		return;
	}

	const CoopSession::FullEngineCoopClientResult result =
		runtime.sendIntent(fire.actor, fire.payload);
	std::uint64_t command = 0;
	FullEngineCoopClientPresentationView refreshed;
	if (result == CoopSession::FullEngineCoopClientResult::Success &&
		runtime.presentationView(refreshed))
		command = refreshed.outstandingCommandId;
	std::printf(
		"%s{\"request\":%llu,\"kind\":\"fire\","
		"\"submitted\":%s,\"result\":%u,\"command\":%llu}",
		ReplyPrefix, static_cast<unsigned long long>(request),
		result == CoopSession::FullEngineCoopClientResult::Success
			? "true" : "false",
		static_cast<unsigned>(result),
		static_cast<unsigned long long>(command));
	FlushReply();
}

void ReplyStop(std::uint64_t request, TacticalEntityId actor,
	FullEngineCoopClientController& controller) noexcept
{
	// Exercise the ordinary controller/authority path. This neither normalizes
	// native state directly nor claims queued shipping-screen keyboard input.
	controller.closeInventory();
	controller.cancelAttackTargeting();
	controller.cancelDestinationEntry();
	controller.cancelDoorSelection();
	auto& runtime = GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView presentation;
	auto result = CoopSession::FullEngineCoopClientResult::InvalidState;
	std::uint64_t command = 0;
	if (runtime.presentationView(presentation) && presentation.snapshot)
	{
		const auto view = ControllerView(presentation);
		controller.synchronize(view);
		if (controller.selectActor(view, actor))
		{
			const auto action = controller.stop(view);
			if (action && action.actor == actor &&
				std::holds_alternative<CoopSession::StopTacticalIntent>(action.payload))
			{
				result = runtime.sendIntent(action.actor, action.payload);
				FullEngineCoopClientPresentationView refreshed;
				if (result == CoopSession::FullEngineCoopClientResult::Success &&
					runtime.presentationView(refreshed))
					command = refreshed.outstandingCommandId;
			}
		}
	}
	std::printf("%s{\"request\":%llu,\"kind\":\"stop\",\"submitted\":%s,\"result\":%u,\"command\":%llu}",
		ReplyPrefix, static_cast<unsigned long long>(request),
		result == CoopSession::FullEngineCoopClientResult::Success ? "true" : "false",
		static_cast<unsigned>(result), static_cast<unsigned long long>(command));
	FlushReply();
}

void ReplyAid(std::uint64_t request, TacticalEntityId medic, TacticalEntityId patient,
	FullEngineCoopClientController& controller) noexcept
{
	// Independent test-controller path, not a claim about shipping Screen aid
	// input. It cannot equip a kit, reposition either actor or invent a wound.
	controller.closeInventory();
	controller.cancelAttackTargeting();
	controller.cancelDestinationEntry();
	controller.cancelDoorSelection();
	auto& runtime = GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView presentation;
	auto result = CoopSession::FullEngineCoopClientResult::InvalidState;
	std::uint64_t command = 0;
	if (runtime.presentationView(presentation) && presentation.snapshot)
	{
		const auto view = ControllerView(presentation);
		controller.synchronize(view);
		if (controller.selectActor(view, medic))
		{
			const auto action = controller.beginFirstAid(view, patient);
			const auto* aid = std::get_if<CoopSession::BeginFirstAidTacticalIntent>(&action.payload);
			if (action && action.actor == medic && aid && aid->target == patient)
			{
				result = runtime.sendIntent(action.actor, action.payload);
				FullEngineCoopClientPresentationView refreshed;
				if (result == CoopSession::FullEngineCoopClientResult::Success && runtime.presentationView(refreshed))
					command = refreshed.outstandingCommandId;
			}
		}
	}
	std::printf("%s{\"request\":%llu,\"kind\":\"aid\",\"submitted\":%s,\"result\":%u,\"command\":%llu}",
		ReplyPrefix, static_cast<unsigned long long>(request),
		result == CoopSession::FullEngineCoopClientResult::Success ? "true" : "false",
		static_cast<unsigned>(result), static_cast<unsigned long long>(command));
	FlushReply();
}

void ReplyStand(std::uint64_t request, TacticalEntityId actor,
	FullEngineCoopClientController& controller) noexcept
{
	controller.closeInventory();
	controller.cancelAttackTargeting();
	controller.cancelDestinationEntry();
	controller.cancelDoorSelection();
	auto& runtime = GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView presentation;
	if (!runtime.presentationView(presentation) || !presentation.snapshot)
	{
		ReplyControllerRejected(request, "stand");
		return;
	}
	const auto view = ControllerView(presentation);
	controller.synchronize(view);
	if (!controller.selectActor(view, actor))
	{
		ReplyControllerRejected(request, "stand");
		return;
	}
	const auto action = controller.stance(view, CoopSession::TacticalIntentStance::Standing);
	const auto* stance = std::get_if<CoopSession::StanceTacticalIntent>(&action.payload);
	if (!action || action.actor != actor || !stance || stance->stance != CoopSession::TacticalIntentStance::Standing)
	{
		ReplyControllerRejected(request, "stand");
		return;
	}
	const auto result = runtime.sendIntent(action.actor, action.payload);
	std::uint64_t command = 0;
	FullEngineCoopClientPresentationView refreshed;
	if (result == CoopSession::FullEngineCoopClientResult::Success && runtime.presentationView(refreshed))
		command = refreshed.outstandingCommandId;
	std::printf("%s{\"request\":%llu,\"kind\":\"stand\",\"submitted\":%s,\"result\":%u,\"command\":%llu}",
		ReplyPrefix, static_cast<unsigned long long>(request),
		result == CoopSession::FullEngineCoopClientResult::Success ? "true" : "false",
		static_cast<unsigned>(result), static_cast<unsigned long long>(command));
	FlushReply();
}

void ReplyCrouch(std::uint64_t request, TacticalEntityId actor,
	FullEngineCoopClientController& controller) noexcept
{
	FullEngineCoopClientMedicalControls medical;
	if (GetCurrentScreen() != GAME_SCREEN || !GetFullEngineCoopClientPresentationReadiness().ready() ||
		GetInputQueueStatistics().queued != 0 || !CaptureFullEngineCoopClientMedicalControls(medical) || medical.selecting)
	{
		ReplyControllerRejected(request, "crouch"); return;
	}
	controller.closeInventory();
	controller.cancelAttackTargeting();
	controller.cancelDestinationEntry();
	controller.cancelDoorSelection();
	auto& runtime = GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView presentation;
	if (!runtime.presentationView(presentation) || !presentation.snapshot)
	{
		ReplyControllerRejected(request, "crouch");
		return;
	}
	const auto view = ControllerView(presentation);
	controller.synchronize(view);
	if (!controller.selectActor(view, actor))
	{
		ReplyControllerRejected(request, "crouch");
		return;
	}
	const auto action = controller.stance(view, CoopSession::TacticalIntentStance::Crouched);
	const auto* stance = std::get_if<CoopSession::StanceTacticalIntent>(&action.payload);
	if (!action || action.actor != actor || !stance || stance->stance != CoopSession::TacticalIntentStance::Crouched)
	{
		ReplyControllerRejected(request, "crouch");
		return;
	}
	const auto result = runtime.sendIntent(action.actor, action.payload);
	std::uint64_t command = 0;
	FullEngineCoopClientPresentationView refreshed;
	if (result == CoopSession::FullEngineCoopClientResult::Success && runtime.presentationView(refreshed))
		command = refreshed.outstandingCommandId;
	std::printf("%s{\"request\":%llu,\"kind\":\"crouch\",\"submitted\":%s,\"result\":%u,\"command\":%llu}",
		ReplyPrefix, static_cast<unsigned long long>(request),
		result == CoopSession::FullEngineCoopClientResult::Success ? "true" : "false",
		static_cast<unsigned>(result), static_cast<unsigned long long>(command));
	FlushReply();
}

void ReplyReload(std::uint64_t request, TacticalEntityId actor,
	FullEngineCoopClientController& controller) noexcept
{
	// Reload is a fresh selected-actor action, never a continuation of a
	// previous targeting or destination-entry interaction.
	controller.cancelAttackTargeting();
	controller.cancelDestinationEntry();
	controller.cancelDoorSelection();
	FullEngineCoopClientRuntime& runtime =
		GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView presentation;
	if (!runtime.presentationView(presentation) ||
		presentation.snapshot == nullptr)
	{
		ReplyControllerRejected(request, "reload");
		return;
	}

	const FullEngineCoopClientControllerView view = ControllerView(presentation);
	controller.synchronize(view);
	if (!controller.selectActor(view, actor))
	{
		ReplyControllerRejected(request, "reload");
		return;
	}
	// The normal controller sends only actor identity. The authoritative
	// native reload policy chooses the weapon and reserve ammunition.
	const FullEngineCoopClientIntentRequest reload = controller.reload(view);
	if (!reload || reload.actor != actor)
	{
		ReplyControllerRejected(request, "reload");
		return;
	}

	const CoopSession::FullEngineCoopClientResult result =
		runtime.sendIntent(reload.actor, reload.payload);
	std::uint64_t command = 0;
	FullEngineCoopClientPresentationView refreshed;
	if (result == CoopSession::FullEngineCoopClientResult::Success &&
		runtime.presentationView(refreshed))
		command = refreshed.outstandingCommandId;
	std::printf(
		"%s{\"request\":%llu,\"kind\":\"reload\","
		"\"submitted\":%s,\"result\":%u,\"command\":%llu}",
		ReplyPrefix, static_cast<unsigned long long>(request),
		result == CoopSession::FullEngineCoopClientResult::Success
			? "true" : "false",
		static_cast<unsigned>(result),
		static_cast<unsigned long long>(command));
	FlushReply();
}

void ReplySwap(std::uint64_t request, TacticalEntityId actor,
	std::uint16_t source, std::uint16_t destination, std::uint64_t expectedRevision,
	FullEngineCoopClientController& controller) noexcept
{
	controller.closeInventory();
	controller.cancelAttackTargeting();
	controller.cancelDestinationEntry();
	controller.cancelDoorSelection();
	FullEngineCoopClientRuntime& runtime = GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView presentation;
	if (!runtime.presentationView(presentation) || !presentation.snapshot)
	{
		ReplyControllerRejected(request, "swap");
		return;
	}
	const auto view = ControllerView(presentation);
	controller.synchronize(view);
	const auto* inventory = view.inventoryFor(actor);
	if (!inventory || inventory->inventoryRevision != expectedRevision ||
		!controller.selectActor(view, actor) || !controller.openInventory(view) ||
		!controller.selectInventorySource(view, source))
	{
		controller.closeInventory();
		ReplyControllerRejected(request, "swap");
		return;
	}
	const auto action = controller.inventorySwap(view, destination);
	controller.closeInventory();
	const auto* swap = std::get_if<CoopSession::SwapInventorySlotsTacticalIntent>(&action.payload);
	if (!action || action.actor != actor || !swap || swap->sourceSlot != source ||
		swap->destinationSlot != destination || swap->expectedInventoryRevision != expectedRevision)
	{
		ReplyControllerRejected(request, "swap");
		return;
	}
	const auto result = runtime.sendIntent(action.actor, action.payload);
	std::uint64_t command = 0;
	FullEngineCoopClientPresentationView refreshed;
	if (result == CoopSession::FullEngineCoopClientResult::Success && runtime.presentationView(refreshed))
		command = refreshed.outstandingCommandId;
	std::printf("%s{\"request\":%llu,\"kind\":\"swap\",\"submitted\":%s,\"result\":%u,"
		"\"command\":%llu,\"inventory_revision\":%llu}", ReplyPrefix,
		static_cast<unsigned long long>(request), result == CoopSession::FullEngineCoopClientResult::Success ? "true" : "false",
		static_cast<unsigned>(result), static_cast<unsigned long long>(command),
		static_cast<unsigned long long>(expectedRevision));
	FlushReply();
}

void ReplyTransfer(std::uint64_t request, TacticalEntityId actor, TacticalEntityId target,
	std::uint16_t source, std::uint16_t destination, std::uint64_t expectedRevision,
	std::uint64_t expectedTargetRevision, FullEngineCoopClientController& controller) noexcept
{
	controller.closeInventory();
	controller.cancelAttackTargeting();
	controller.cancelDestinationEntry();
	controller.cancelDoorSelection();
	auto& runtime = GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView presentation;
	if (!runtime.presentationView(presentation) || !presentation.snapshot)
	{
		ReplyControllerRejected(request, "transfer");
		return;
	}
	const auto view = ControllerView(presentation);
	controller.synchronize(view);
	const auto* inventory = view.inventoryFor(actor);
	const auto* recipient = view.inventoryFor(target);
	if (!inventory || !recipient || inventory->inventoryRevision != expectedRevision ||
		recipient->inventoryRevision != expectedTargetRevision ||
		!controller.selectActor(view, actor) || !controller.openInventory(view) ||
		!controller.selectInventorySource(view, source) ||
		!controller.selectInventoryRecipient(view, target))
	{
		controller.closeInventory();
		ReplyControllerRejected(request, "transfer");
		return;
	}
	const auto action = controller.inventoryTransfer(view, target, destination);
	controller.closeInventory();
	const auto* transfer = std::get_if<CoopSession::TransferInventoryItemTacticalIntent>(&action.payload);
	if (!action || action.actor != actor || !transfer || transfer->target != target ||
		transfer->sourceSlot != source || transfer->destinationSlot != destination ||
		transfer->expectedInventoryRevision != expectedRevision ||
		transfer->expectedTargetInventoryRevision != expectedTargetRevision)
	{
		ReplyControllerRejected(request, "transfer");
		return;
	}
	const auto result = runtime.sendIntent(action.actor, action.payload);
	std::uint64_t command = 0;
	FullEngineCoopClientPresentationView refreshed;
	if (result == CoopSession::FullEngineCoopClientResult::Success && runtime.presentationView(refreshed))
		command = refreshed.outstandingCommandId;
	std::printf("%s{\"request\":%llu,\"kind\":\"transfer\",\"submitted\":%s,\"result\":%u,"
		"\"command\":%llu,\"inventory_revision\":%llu,\"target_inventory_revision\":%llu}", ReplyPrefix,
		static_cast<unsigned long long>(request), result == CoopSession::FullEngineCoopClientResult::Success ? "true" : "false",
		static_cast<unsigned>(result), static_cast<unsigned long long>(command),
		static_cast<unsigned long long>(expectedRevision), static_cast<unsigned long long>(expectedTargetRevision));
	FlushReply();
}

void ReplyDrop(std::uint64_t request, TacticalEntityId actor, std::uint16_t source,
	std::uint64_t expectedRevision, FullEngineCoopClientController& controller) noexcept
{
	controller.closeInventory();
	controller.cancelAttackTargeting();
	controller.cancelDestinationEntry();
	controller.cancelDoorSelection();
	auto& runtime = GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView presentation;
	if (!runtime.presentationView(presentation) || !presentation.snapshot)
	{
		ReplyControllerRejected(request, "drop");
		return;
	}
	const auto view = ControllerView(presentation);
	controller.synchronize(view);
	const auto* inventory = view.inventoryFor(actor);
	if (!inventory || inventory->inventoryRevision != expectedRevision ||
		!controller.selectActor(view, actor) || !controller.openInventory(view) ||
		!controller.selectInventorySource(view, source))
	{
		controller.closeInventory();
		ReplyControllerRejected(request, "drop");
		return;
	}
	const auto action = controller.dropHeldItem(view);
	controller.closeInventory();
	const auto* drop = std::get_if<CoopSession::DropInventoryItemTacticalIntent>(&action.payload);
	if (!action || action.actor != actor || !drop || drop->sourceSlot != source ||
		drop->expectedInventoryRevision != expectedRevision)
	{
		ReplyControllerRejected(request, "drop");
		return;
	}
	const auto result = runtime.sendIntent(action.actor, action.payload);
	std::uint64_t command = 0;
	FullEngineCoopClientPresentationView refreshed;
	if (result == CoopSession::FullEngineCoopClientResult::Success && runtime.presentationView(refreshed))
		command = refreshed.outstandingCommandId;
	std::printf("%s{\"request\":%llu,\"kind\":\"drop\",\"submitted\":%s,\"result\":%u,"
		"\"command\":%llu,\"inventory_revision\":%llu}", ReplyPrefix,
		static_cast<unsigned long long>(request), result == CoopSession::FullEngineCoopClientResult::Success ? "true" : "false",
		static_cast<unsigned>(result), static_cast<unsigned long long>(command),
		static_cast<unsigned long long>(expectedRevision));
	FlushReply();
}

void ReplyPickup(std::uint64_t request, TacticalEntityId actor, TacticalWorldItemId item,
	std::uint16_t destination, std::uint64_t expectedRevision,
	FullEngineCoopClientController& controller) noexcept
{
	controller.closeInventory();
	controller.cancelAttackTargeting();
	controller.cancelDestinationEntry();
	controller.cancelDoorSelection();
	auto& runtime = GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView presentation;
	if (!runtime.presentationView(presentation) || !presentation.snapshot)
	{
		ReplyControllerRejected(request, "pickup");
		return;
	}
	const auto view = ControllerView(presentation);
	controller.synchronize(view);
	const auto* inventory = view.inventoryFor(actor);
	if (!inventory || inventory->inventoryRevision != expectedRevision ||
		!controller.selectActor(view, actor) || !controller.openInventory(view) ||
		!controller.selectInventoryGroundItem(view, item))
	{
		controller.closeInventory();
		ReplyControllerRejected(request, "pickup");
		return;
	}
	const auto action = controller.inventoryPickup(view, destination);
	controller.closeInventory();
	const auto* pickup = std::get_if<CoopSession::PickupWorldItemTacticalIntent>(&action.payload);
	if (!action || action.actor != actor || !pickup || pickup->item != item ||
		pickup->destinationSlot != destination || pickup->expectedInventoryRevision != expectedRevision)
	{
		ReplyControllerRejected(request, "pickup");
		return;
	}
	const auto result = runtime.sendIntent(action.actor, action.payload);
	std::uint64_t command = 0;
	FullEngineCoopClientPresentationView refreshed;
	if (result == CoopSession::FullEngineCoopClientResult::Success && runtime.presentationView(refreshed))
		command = refreshed.outstandingCommandId;
	std::printf("%s{\"request\":%llu,\"kind\":\"pickup\",\"submitted\":%s,\"result\":%u,"
		"\"command\":%llu,\"inventory_revision\":%llu}", ReplyPrefix,
		static_cast<unsigned long long>(request), result == CoopSession::FullEngineCoopClientResult::Success ? "true" : "false",
		static_cast<unsigned>(result), static_cast<unsigned long long>(command),
		static_cast<unsigned long long>(expectedRevision));
	FlushReply();
}

// One stock door-menu action through the shipping controller: select the
// actor, enter door selection, select the exact door, press the action.
void ReplyDoorAction(std::uint64_t request, TacticalEntityId actor, std::int32_t grid, std::uint8_t action,
	FullEngineCoopClientController& controller) noexcept
{
	controller.closeInventory();
	controller.cancelAttackTargeting();
	controller.cancelDestinationEntry();
	controller.cancelDoorSelection();
	auto& runtime = GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView presentation;
	if (!runtime.presentationView(presentation) || !presentation.snapshot)
	{ ReplyControllerRejected(request, "door_action"); return; }
	const auto view = ControllerView(presentation);
	controller.synchronize(view);
	if (!controller.selectActor(view, actor) || !controller.beginDoorSelection(view) || !controller.selectDoor(view, grid))
	{ controller.cancelDoorSelection(); ReplyControllerRejected(request, "door_action"); return; }
	const auto intent = controller.submitDoorAction(view, action);
	const auto* payload = std::get_if<CoopSession::DoorActionTacticalIntent>(&intent.payload);
	if (!intent || intent.actor != actor || !payload || payload->baseGrid != grid || payload->action != action)
	{ ReplyControllerRejected(request, "door_action"); return; }
	const auto result = runtime.sendIntent(intent.actor, intent.payload);
	std::uint64_t command = 0;
	FullEngineCoopClientPresentationView refreshed;
	if (result == CoopSession::FullEngineCoopClientResult::Success && runtime.presentationView(refreshed))
		command = refreshed.outstandingCommandId;
	std::printf("%s{\"request\":%llu,\"kind\":\"door_action\",\"submitted\":%s,\"result\":%u,\"command\":%llu,\"structure\":%u}",
		ReplyPrefix, static_cast<unsigned long long>(request),
		result == CoopSession::FullEngineCoopClientResult::Success ? "true" : "false", static_cast<unsigned>(result),
		static_cast<unsigned long long>(command), unsigned(payload->structureId));
	FlushReply();
}

// The click on a door in sight: the server walks the merc up to it, or opens or closes it.
void ReplyDoor(std::uint64_t request, TacticalEntityId actor, std::int32_t grid, FullEngineCoopClientController& controller) noexcept
{
	controller.closeInventory();
	controller.cancelAttackTargeting();
	controller.cancelDestinationEntry();
	controller.cancelDoorSelection();
	auto& runtime = GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView presentation;
	if (!runtime.presentationView(presentation) || !presentation.snapshot) { ReplyControllerRejected(request, "door"); return; }
	const auto view = ControllerView(presentation);
	controller.synchronize(view);
	if (!controller.selectActor(view, actor)) { ReplyControllerRejected(request, "door"); return; }
	const auto intent = controller.clickDoor(view, grid);
	const auto* payload = std::get_if<CoopSession::DoorOpenCloseTacticalIntent>(&intent.payload);
	if (!intent || intent.actor != actor || !payload || payload->baseGrid != grid) { ReplyControllerRejected(request, "door"); return; }
	const auto result = runtime.sendIntent(intent.actor, intent.payload);
	std::uint64_t command = 0;
	FullEngineCoopClientPresentationView refreshed;
	if (result == CoopSession::FullEngineCoopClientResult::Success && runtime.presentationView(refreshed))
		command = refreshed.outstandingCommandId;
	std::printf("%s{\"request\":%llu,\"kind\":\"door\",\"submitted\":%s,\"result\":%u,\"command\":%llu}", ReplyPrefix,
		static_cast<unsigned long long>(request), result == CoopSession::FullEngineCoopClientResult::Success ? "true" : "false",
		static_cast<unsigned>(result), static_cast<unsigned long long>(command));
	FlushReply();
}

// One stock throw at a grid through the shipping controller.
void ReplyThrow(std::uint64_t request, TacticalEntityId actor, std::int32_t grid, FullEngineCoopClientController& controller) noexcept
{
	auto& runtime = GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView presentation;
	if (!runtime.presentationView(presentation) || !presentation.snapshot)
	{ ReplyControllerRejected(request, "throw"); return; }
	const auto view = ControllerView(presentation);
	controller.synchronize(view);
	if (!controller.selectActor(view, actor)) { ReplyControllerRejected(request, "throw"); return; }
	const auto intent = controller.throwAt(view, grid, 0);
	const auto* payload = std::get_if<CoopSession::ThrowItemTacticalIntent>(&intent.payload);
	if (!intent || intent.actor != actor || !payload || payload->targetGrid != grid)
	{ ReplyControllerRejected(request, "throw"); return; }
	const auto result = runtime.sendIntent(intent.actor, intent.payload);
	std::uint64_t command = 0;
	FullEngineCoopClientPresentationView refreshed;
	if (result == CoopSession::FullEngineCoopClientResult::Success && runtime.presentationView(refreshed))
		command = refreshed.outstandingCommandId;
	std::printf("%s{\"request\":%llu,\"kind\":\"throw\",\"submitted\":%s,\"result\":%u,\"command\":%llu}",
		ReplyPrefix, static_cast<unsigned long long>(request),
		result == CoopSession::FullEngineCoopClientResult::Success ? "true" : "false", static_cast<unsigned>(result),
		static_cast<unsigned long long>(command));
	FlushReply();
}

// The stock weapon-mode cycle through the shipping controller.
void ReplyWeaponMode(std::uint64_t request, TacticalEntityId actor, FullEngineCoopClientController& controller) noexcept
{
	auto& runtime = GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView presentation;
	if (!runtime.presentationView(presentation) || !presentation.snapshot)
	{ ReplyControllerRejected(request, "weapon_mode"); return; }
	const auto view = ControllerView(presentation);
	controller.synchronize(view);
	if (!controller.selectActor(view, actor)) { ReplyControllerRejected(request, "weapon_mode"); return; }
	const auto intent = controller.cycleWeaponMode(view);
	const auto* payload = std::get_if<CoopSession::CycleWeaponModeTacticalIntent>(&intent.payload);
	if (!intent || intent.actor != actor || !payload) { ReplyControllerRejected(request, "weapon_mode"); return; }
	const auto result = runtime.sendIntent(intent.actor, intent.payload);
	std::uint64_t command = 0;
	FullEngineCoopClientPresentationView refreshed;
	if (result == CoopSession::FullEngineCoopClientResult::Success && runtime.presentationView(refreshed))
		command = refreshed.outstandingCommandId;
	std::printf("%s{\"request\":%llu,\"kind\":\"weapon_mode\",\"submitted\":%s,\"result\":%u,\"command\":%llu,\"expected_mode\":%u}",
		ReplyPrefix, static_cast<unsigned long long>(request),
		result == CoopSession::FullEngineCoopClientResult::Success ? "true" : "false", static_cast<unsigned>(result),
		static_cast<unsigned long long>(command), unsigned(payload->expectedWeaponMode));
	FlushReply();
}

void ReplyTurn(std::uint64_t request, TacticalEntityId actor,
	std::uint64_t interruptSerial,
	FullEngineCoopClientController& controller) noexcept
{
	const bool passInterrupt = interruptSerial != 0;
	const char* const kind = passInterrupt ? "pass_interrupt" : "endturn";
	controller.cancelAttackTargeting();
	controller.cancelDestinationEntry();
	controller.cancelDoorSelection();
	FullEngineCoopClientRuntime& runtime = GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView presentation;
	if (!runtime.presentationView(presentation) || presentation.snapshot == nullptr)
	{
		ReplyControllerRejected(request, kind);
		return;
	}
	const TacticalTurnSnapshot& turn = presentation.snapshot->turn();
	// ENDTURN must never silently become a pass vote. A pass is explicitly
	// bound to the observed grant, through the same controller as normal input.
	if ((passInterrupt && (turn.interruptPhase != TacticalInterruptPhase::Active ||
		turn.interruptSerial != interruptSerial)) ||
		(!passInterrupt && turn.interruptPhase != TacticalInterruptPhase::None))
	{
		ReplyControllerRejected(request, kind);
		return;
	}
	const FullEngineCoopClientControllerView view = ControllerView(presentation);
	controller.synchronize(view);
	if (!controller.selectActor(view, actor))
	{
		ReplyControllerRejected(request, kind);
		return;
	}
	const FullEngineCoopClientIntentRequest action = controller.endTurn(view);
	const auto* const pass =
		std::get_if<CoopSession::PassInterruptTacticalIntent>(&action.payload);
	if (!action || action.actor != actor ||
		(passInterrupt ? (pass == nullptr || pass->interruptSerial != interruptSerial) :
			!std::holds_alternative<CoopSession::EndTurnTacticalIntent>(action.payload)))
	{
		ReplyControllerRejected(request, kind);
		return;
	}
	const auto result = runtime.sendIntent(action.actor, action.payload);
	std::uint64_t command = 0;
	FullEngineCoopClientPresentationView refreshed;
	if (result == CoopSession::FullEngineCoopClientResult::Success &&
		runtime.presentationView(refreshed))
		command = refreshed.outstandingCommandId;
	std::printf(
		"%s{\"request\":%llu,\"kind\":\"%s\",\"submitted\":%s,"
		"\"result\":%u,\"command\":%llu}",
		ReplyPrefix, static_cast<unsigned long long>(request), kind,
		result == CoopSession::FullEngineCoopClientResult::Success ? "true" : "false",
		static_cast<unsigned>(result), static_cast<unsigned long long>(command));
	FlushReply();
}

bool QueueInventoryUiPair(bool mouseClick, UINT32 value, std::uint64_t& accepted) noexcept;

// CAMERA: the tactical view's render centre (world units).
void ReplyCamera(std::uint64_t request) noexcept
{
	const bool ready = GetCurrentScreen() == GAME_SCREEN &&
		GetFullEngineCoopClientPresentationReadiness().ready();
	std::printf("%s{\"request\":%llu,\"kind\":\"camera\",\"ready\":%s,\"center\":[%d,%d],\"level\":%d}",
		ReplyPrefix, static_cast<unsigned long long>(request), ready ? "true" : "false",
		static_cast<int>(gsRenderCenterX), static_cast<int>(gsRenderCenterY), int(FullEngineCoopClientPresentationViewLevel()));
	FlushReply();
}

// RADAR: where stock's radar is on the screen, whether it has its picture, and
// whether it is night and the overhead map is open.
void ReplyRadar(std::uint64_t request) noexcept
{
	const bool ready = GetCurrentScreen() == GAME_SCREEN &&
		GetFullEngineCoopClientPresentationReadiness().ready();
	std::printf("%s{\"request\":%llu,\"kind\":\"radar\",\"ready\":%s,\"box\":[%d,%d,%d,%d],\"picture\":%s,"
		"\"night\":%s,\"overhead\":%s}", ReplyPrefix, static_cast<unsigned long long>(request), ready ? "true" : "false",
		int(RADAR_WINDOW_TM_X), int(RADAR_WINDOW_TM_Y), int(RADAR_WINDOW_WIDTH), int(RADAR_WINDOW_HEIGHT),
		GetRadarScreenBitmap() != 0 ? "true" : "false", CoopClientNight() ? "true" : "false",
		CoopClientOverheadMapOpen() ? "true" : "false");
	FlushReply();
}

// TACTICAL_KEY UP|DOWN|LEFT|RIGHT|HOME: one key press queued for the tactical
// Screen, as a player's keyboard would.
void ReplyTacticalKey(std::uint64_t request, std::string_view name) noexcept
{
	UINT32 key = 0;
	// Stock's tactical keys (11.3).
	if (name == "UP") key = UPARROW;
	else if (name == "DOWN") key = DNARROW;
	else if (name == "LEFT") key = LEFTARROW;
	else if (name == "RIGHT") key = RIGHTARROW;
	else if (name == "SLASH") key = '/';
	else if (name == "ESC") key = ESC;
	else if (name == "ENTER") key = ENTER;
	else if (name == "SPACE") key = SPACE;
	else if (name == "TAB") key = TAB;
	else if (name == "PGUP") key = PGUP;
	else if (name == "PGDN") key = PGDN;
	else if (name == "INSERT") key = INSERT;
	else if (name == "F12" || name == "CTRL_F12") key = F12;
	else if (name == "ALT_A") key = 'a';
	// Y and N: stock's message-box letters (11.24).
	else if (name.size() == 1 && std::string_view("RZSCPDWJBLYN").find(name[0]) != std::string_view::npos)
		key = static_cast<UINT32>(name[0] - 'A' + 'a');
	if (key == 0 || GetCurrentScreen() != GAME_SCREEN)
	{
		char message[260];
		std::snprintf(message, sizeof(message),
			"TACTICAL_KEY needs UP, DOWN, LEFT, RIGHT, SLASH, ESC, ENTER, SPACE, TAB, PGUP, PGDN, INSERT, F12, CTRL_F12, ALT_A, R, Z, S, C, P, D, W, J, B, L, Y or N "
			"on the tactical screen (key %u, screen %u)",
			static_cast<unsigned>(key), static_cast<unsigned>(GetCurrentScreen()));
		ReplyError(request, message);
		return;
	}
	std::uint64_t accepted = 0;
	// ALT_A: the pair is queued with Alt held, as a player's Alt+A.
	const UINT16 alt = gfAltState, control = gfCtrlState;
	if (name == "ALT_A") gfAltState = ALT_DOWN;
	if (name == "CTRL_F12") gfCtrlState = CTRL_DOWN;
	const bool queued = QueueInventoryUiPair(false, key, accepted);
	gfAltState = alt;
	gfCtrlState = control;
	std::printf("%s{\"request\":%llu,\"kind\":\"tactical_key\",\"queued\":%s}",
		ReplyPrefix, static_cast<unsigned long long>(request), queued ? "true" : "false");
	FlushReply();
}

// CURSOR: the cursor the tactical view chose last (FullEngineCoopClientCursor).
// MAP x y: the strategic map (S1): whether the client shows it, the route
// plot's state, sector (x, y)'s centre on the screen, the Screen's cursor,
// the route the plot asks for with the mouse where it is, and what the
// renderer last drew (frames with the map; the plot's route in stock's arrows).
// `"name":"text"` with the printable ASCII of a wide string (quotes and
// backslashes escaped; anything else dropped).
void PrintAsciiField(const char* name, const wchar_t* text) noexcept
{
	std::printf(",\"%s\":\"", name);
	for (std::size_t index = 0; text != nullptr && text[index] != L'\0' && index < 256; ++index)
	{
		const wchar_t character = text[index];
		if (character == L'"' || character == L'\\') std::printf("\\%c", static_cast<char>(character));
		else if (character >= 32 && character < 127) std::printf("%c", static_cast<char>(character));
	}
	std::printf("\"");
}

void PrintTeamRect(const FullEngineCoopClientMapTeamRect& rect) noexcept
{
	std::printf("[%d,%d,%d,%d]", static_cast<int>(rect.x), static_cast<int>(rect.y), static_cast<int>(rect.width),
		static_cast<int>(rect.height));
}

// The MAP reply's country (Multiplayer/CoopCampaignKnowledge.h): whether the
// server's page is here and how much it tells, what it says of sector (x, y),
// what the map last drew of it, and stock's sector information box, open or
// not, with its lines (a yellow label and a white value).
void PrintMapCountry(std::size_t sector, bool inMap) noexcept
{
	const CoopSession::CoopCampaignKnowledge* const country = CoopClientCountry();
	unsigned visited = 0, somebody = 0, counted = 0, towns = 0;
	if (country != nullptr)
	{
		for (const auto& entry : country->sectors)
		{
			visited += entry.visited ? 1u : 0u;
			somebody += entry.enemies == CoopSession::CoopCampaignEnemyKnowledge::Somebody ? 1u : 0u;
			counted += entry.enemies == CoopSession::CoopCampaignEnemyKnowledge::Counted ? 1u : 0u;
		}
		for (const auto& entry : country->towns) towns += entry.known ? 1u : 0u;
	}
	const auto yes = [](bool value) { return value ? "true" : "false"; };
	std::printf(",\"country\":{\"known\":%s,\"landing\":[%u,%u],\"just_started\":%s,\"visited\":%u,\"somebody\":%u,"
		"\"counted\":%u,\"towns\":%u,\"mines\":%u,\"sams\":%u", yes(country != nullptr),
		country != nullptr ? unsigned(country->landingX) : 0u, country != nullptr ? unsigned(country->landingY) : 0u,
		yes(country != nullptr && country->justStarted), visited, somebody, counted, towns,
		country != nullptr ? unsigned(country->mineCount) : 0u, country != nullptr ? unsigned(country->samCount) : 0u);
	const CoopSession::CoopCampaignKnowledgeSector here =
		country != nullptr && inMap ? country->sectors[sector] : CoopSession::CoopCampaignKnowledgeSector{};
	std::printf(",\"sector\":{\"visited\":%s,\"air_ours\":%s,\"air_theirs\":%s,\"enemies\":%u,\"enemy_count\":%u,"
		"\"items\":%u,\"landform\":%u}", yes(here.visited), yes(here.airOurs), yes(here.airTheirs),
		static_cast<unsigned>(here.enemies), unsigned(here.enemyCount), unsigned(here.items), unsigned(here.landform));
	const FullEngineCoopClientMapKnowledgeDrawn& drawn = GetFullEngineCoopClientMapKnowledgeDrawn();
	unsigned shaded = 0;
	for (std::size_t shade = 1; shade < drawn.shades.size(); ++shade) shaded += drawn.shades[shade];
	std::printf(",\"drawn\":{\"shaded\":%u,\"town_icons\":%u,\"site_names\":%u,\"mine_icons\":%u,\"mine_texts\":%u,"
		"\"enemy_boxes\":%u,\"enemy_tanks\":%u,\"unknown_enemies\":%u,\"arrows\":%u,\"items\":%u,\"landing\":[%u,%u],"
		"\"helicopter\":%s,\"intel_symbols\":%u}", shaded, unsigned(drawn.townIcons), unsigned(drawn.siteNames), unsigned(drawn.mineIcons),
		unsigned(drawn.mineTexts), unsigned(drawn.enemyBoxes), unsigned(drawn.enemyTanks), unsigned(drawn.unknownEnemies),
		unsigned(drawn.arrows), unsigned(drawn.items), drawn.landing ? unsigned(drawn.landingX) : 0u,
		drawn.landing ? unsigned(drawn.landingY) : 0u, yes(drawn.helicopter), unsigned(CoopClientMapIntelMarks()));
	const FullEngineCoopClientMapSectorBoxDrawn& box = GetFullEngineCoopClientMapSectorBoxDrawn();
	std::printf(",\"box\":{\"shown\":%s,\"sector\":[%u,%u],\"rect\":[%d,%d,%d,%d],\"exit\":[%d,%d,%d,%d],\"lines\":[",
		yes(box.shown), unsigned(box.sectorX), unsigned(box.sectorY), static_cast<int>(box.x), static_cast<int>(box.y),
		static_cast<int>(box.width), static_cast<int>(box.height), static_cast<int>(box.exitX), static_cast<int>(box.exitY),
		static_cast<int>(box.exitWidth), static_cast<int>(box.exitHeight));
	bool first = true;
	if (box.shown)
		for (const auto& line : GetFullEngineCoopClientMapSectorBoxLines())
		{
			std::printf("%s{\"kind\":\"line\"", first ? "" : ",");
			PrintAsciiField("label", line.label.c_str());
			PrintAsciiField("value", line.value.c_str());
			std::printf("}");
			first = false;
		}
	std::printf("]}}");
}

// The MAP reply's team list (S2a): the list's order and selection, the
// replicated team it lists (in the team's order), the rows the panel drew
// last, and where its parts are (the sort buttons; the cells of the first two
// rows shown, a row's pitch apart; the list; the status text's box).
void PrintMapTeam() noexcept
{
	const FullEngineCoopClientMapTeam* team = GetFullEngineCoopClientMapTeam();
	const FullEngineCoopClientMapTeamDrawn& listed = GetFullEngineCoopClientMapTeamDrawn();
	const FullEngineCoopClientMapTeam::Sector chosen = team != nullptr ? team->selectedSector()
		: FullEngineCoopClientMapTeam::Sector{};
	std::printf(",\"team\":{\"shown\":%s,\"frames\":%llu,\"count\":%llu,\"first\":%llu,\"shown_rows\":%llu,"
		"\"method\":%u,\"ascending\":%s,\"selected_row\":%d,\"selected_sector\":[%u,%u,%u],\"hovered\":%d,"
		"\"destination_line\":%d,\"glow\":%d,\"drawn_glow\":%d,\"sleep_line\":%d,\"contract_line\":%d,"
		"\"drawn_sleep_glow\":%d,\"drawn_contract_glow\":%d,\"assign_line\":%d,\"drawn_assign_glow\":%d,\"order\":[",
		team != nullptr ? "true" : "false", static_cast<unsigned long long>(listed.frames),
		static_cast<unsigned long long>(team != nullptr ? team->count() : 0),
		static_cast<unsigned long long>(team != nullptr ? team->first() : 0),
		static_cast<unsigned long long>(FullEngineCoopClientMapTeamShown()),
		static_cast<unsigned>(team != nullptr ? team->method() : FullEngineCoopClientMapTeam::Sort::Name),
		team != nullptr && team->ascending() ? "true" : "false", static_cast<int>(team != nullptr ? team->selectedRow() : -1),
		unsigned(chosen.x), unsigned(chosen.y), unsigned(chosen.z), static_cast<int>(team != nullptr ? team->hovered() : -1),
		static_cast<int>(team != nullptr ? team->destinationLine() : -1), static_cast<int>(team != nullptr ? team->glow() : -1),
		static_cast<int>(listed.glow), static_cast<int>(team != nullptr ? team->sleepLine() : -1),
		static_cast<int>(team != nullptr ? team->contractLine() : -1), static_cast<int>(listed.sleepGlow),
		static_cast<int>(listed.contractGlow), static_cast<int>(team != nullptr ? team->assignLine() : -1),
		static_cast<int>(listed.assignGlow));
	for (std::size_t row = 0; team != nullptr && row < team->count(); ++row)
		std::printf("%s[%u,%u]", row ? "," : "", unsigned(team->actor(row).slot), unsigned(team->actor(row).incarnation));
	std::printf("],\"members\":[");
	FullEngineCoopClientRuntime& runtime = GetFullEngineCoopClientRuntime();
	static CoopSession::CoopCampaignTeam replica;
	const bool haveTeam = runtime.campaignTeam(replica) && replica.available;
	for (std::size_t index = 0; haveTeam && index < replica.memberCount && index < replica.members.size(); ++index)
	{
		const CoopSession::CoopCampaignTeamMember& member = replica.members[index];
		std::array<wchar_t, 32> name{};
		(void)FullEngineCoopClientMapTeamName(runtime, member, name);
		std::printf("%s{\"actor\":[%u,%u],\"profile\":%u", index ? "," : "", unsigned(member.actor.slot),
			unsigned(member.actor.incarnation), unsigned(member.profile));
		PrintAsciiField("name", name.data());
		std::printf(",\"assignment\":%d,\"sector\":[%u,%u,%u],\"between\":%s,\"destination\":[%u,%u],"
			"\"from_path\":%s,\"asleep\":%s,\"sleep_changeable\":%s,\"life\":%u,\"vehicle\":%u,"
			"\"contract_end\":%d,\"contract_sort_timed\":%s,\"timed_contract\":%s,\"assignment_done\":%s,"
			"\"progress\":[%u,%u],\"aim\":%s,\"passengers\":%s,\"salary\":[%u,%u,%u],\"epc\":%s,"
			"\"assign_menu\":%u,\"trainable\":%u,\"squad_join\":[",
			static_cast<int>(member.assignment), unsigned(member.x), unsigned(member.y), unsigned(member.z),
			member.betweenSectors ? "true" : "false", unsigned(member.destinationX), unsigned(member.destinationY),
			member.destinationFromPath ? "true" : "false", member.asleep ? "true" : "false",
			member.sleepChangeable ? "true" : "false", unsigned(member.life), unsigned(member.vehicle),
			static_cast<int>(member.contractEnd), member.contractSortTimed ? "true" : "false",
			member.timedContract ? "true" : "false", member.assignmentDone ? "true" : "false",
			unsigned(member.progress), unsigned(member.progressMax), member.aimMerc ? "true" : "false",
			member.vehiclePassengers ? "true" : "false", unsigned(member.salary[0]), unsigned(member.salary[1]),
			unsigned(member.salary[2]), member.epc ? "true" : "false", unsigned(member.assignMenu),
			unsigned(member.trainable));
		// The squad box's results for the squads it lists (S2d).
		for (std::size_t squad = 0; squad < replica.squadLines && squad < member.squadJoin.size(); ++squad)
			std::printf("%s%u", squad ? "," : "", unsigned(member.squadJoin[squad]));
		// The militia box's reason, its number and the fee (S2e).
		std::printf("],\"militia\":[%u,%u,%u]}", unsigned(member.militiaRefusal), unsigned(member.militiaValue),
			unsigned(member.militiaFee));
	}
	std::printf("],\"squad_size\":%u,\"squad_lines\":%u,\"squad_counts\":[", haveTeam ? unsigned(replica.squadSize) : 0u,
		haveTeam ? unsigned(replica.squadLines) : 0u);
	for (std::size_t squad = 0; haveTeam && squad < replica.squadLines && squad < replica.squadCount.size(); ++squad)
		std::printf("%s%u", squad ? "," : "", unsigned(replica.squadCount[squad]));
	std::printf("],\"rows\":[");
	for (std::size_t index = 0; index < listed.rowCount && index < listed.rows.size(); ++index)
	{
		const FullEngineCoopClientMapTeamDrawnRow& row = listed.rows[index];
		std::printf("%s{\"row\":%u", index ? "," : "", unsigned(index));
		PrintAsciiField("name", row.name.data());
		PrintAsciiField("assignment", row.assignment.data());
		PrintAsciiField("location", row.location.data());
		PrintAsciiField("destination", row.destination.data());
		PrintAsciiField("departure", row.departure.data());
		std::printf(",\"colour\":%u,\"assignment_colour\":%u,\"departure_colour\":%u,\"asleep\":%s,\"arrow\":%s,"
			"\"glow\":%s,\"sleep_glow\":%s,\"contract_glow\":%s,\"assign_glow\":%s,\"bar\":%d}", unsigned(row.colour),
			unsigned(row.assignmentColour), unsigned(row.departureColour), row.asleep ? "true" : "false",
			row.arrow ? "true" : "false", row.glow ? "true" : "false", row.sleepGlow ? "true" : "false",
			row.contractGlow ? "true" : "false", row.assignGlow ? "true" : "false", static_cast<int>(row.bar));
	}
	std::printf("],\"sort_frames\":[");
	for (std::size_t button = 0; button < listed.sortFrames.size(); ++button)
		std::printf("%s%u", button ? "," : "", unsigned(listed.sortFrames[button]));
	std::printf("],\"sort_rects\":[");
	for (std::uint8_t button = 0; button < FullEngineCoopClientMapTeam::SortButtons; ++button)
	{
		FullEngineCoopClientMapTeamRect rect;
		if (!FullEngineCoopClientMapTeamSortButton(button, rect)) rect = {};
		std::printf("%s", button ? "," : "");
		PrintTeamRect(rect);
	}
	using Part = FullEngineCoopClientMapTeamPart;
	std::printf("],\"cells\":[");
	for (std::size_t row = 0; row < 2; ++row)
	{
		std::printf("%s[", row ? "," : "");
		const Part parts[] = {Part::Name, Part::Assignment, Part::Sleep, Part::Location, Part::Destination, Part::Departure};
		for (std::size_t index = 0; index < std::size(parts); ++index)
		{
			FullEngineCoopClientMapTeamRect rect;
			if (!FullEngineCoopClientMapTeamCell(parts[index], row, rect)) rect = {};
			std::printf("%s", index ? "," : "");
			PrintTeamRect(rect);
		}
		std::printf("]");
	}
	FullEngineCoopClientMapTeamRect region, box;
	if (!FullEngineCoopClientMapTeamRegion(region)) region = {};
	if (!FullEngineCoopClientMapTeamStatusBox(box)) box = {};
	std::printf("],\"region\":");
	PrintTeamRect(region);
	std::printf(",\"status_box\":");
	PrintTeamRect(box);
	std::printf("}");
}

void PrintMapBattleText(const char* name, const wchar_t* text) noexcept
{
	std::printf("%s\"", name);
	for (const wchar_t* at = text; *at != L'\0'; ++at)
		std::putchar(*at >= 32 && *at < 127 && *at != L'"' && *at != L'\\' ? static_cast<char>(*at) : '?');
	std::printf("\"");
}

void PrintMapBattleRows(const char* name,
	const std::array<std::array<std::array<wchar_t, 32>, 5>, FullEngineCoopClientMapBattleMostRows>& rows,
	std::size_t count) noexcept
{
	std::printf(",\"%s\":[", name);
	for (std::size_t row = 0; row < count && row < rows.size(); ++row)
	{
		std::printf("%s[", row ? "," : "");
		for (std::size_t column = 0; column < rows[row].size(); ++column)
			PrintMapBattleText(column ? "," : "", rows[row][column].data());
		std::printf("]");
	}
	std::printf("]");
}

// The MAP reply's pre-battle panel (S4a): what the last frame drew (the
// header and its colour, the sector, the three counts, the two lists' rows,
// "None", each button's frame, shading and hilite) and where the panel's
// blanket and buttons are.
void PrintMapBattle() noexcept
{
	namespace Battle = FullEngineCoopClientMapBattle;
	const FullEngineCoopClientMapBattleDrawn& drawn = GetFullEngineCoopClientMapBattleDrawn();
	// While the panel grows out of its sector it takes no input yet.
	std::printf(",\"battle\":{\"shown\":%s,\"frames\":%llu,\"header_colour\":%u",
		drawn.shown && !CoopClientMapBattleGrowing() ? "true" : "false",
		static_cast<unsigned long long>(drawn.frames), unsigned(drawn.headerColour));
	PrintMapBattleText(",\"header\":", drawn.header.data());
	PrintMapBattleText(",\"sector\":", drawn.sector.data());
	PrintMapBattleText(",\"enemies\":", drawn.enemies.data());
	PrintMapBattleText(",\"mercs\":", drawn.mercs.data());
	PrintMapBattleText(",\"militia\":", drawn.militia.data());
	PrintMapBattleRows("involved", drawn.involved, drawn.involvedCount);
	PrintMapBattleRows("uninvolved", drawn.uninvolved, drawn.uninvolvedCount);
	std::printf(",\"none\":%s,\"buttons\":[", drawn.none ? "true" : "false");
	for (std::size_t button = 0; button < Battle::Buttons; ++button)
	{
		FullEngineCoopClientMapBattleRect rect;
		const bool placed = FullEngineCoopClientMapBattleButtonRect(static_cast<Battle::Button>(button), rect);
		std::printf("%s{\"frame\":%u,\"shaded\":%s,\"hilited\":%s,\"rect\":", button ? "," : "",
			unsigned(drawn.buttonFrames[button]), drawn.buttonShaded[button] ? "true" : "false",
			drawn.buttonHilited[button] ? "true" : "false");
		if (placed) std::printf("[%d,%d,%d,%d]}", static_cast<int>(rect.x), static_cast<int>(rect.y),
			static_cast<int>(rect.width), static_cast<int>(rect.height));
		else std::printf("null}");
	}
	FullEngineCoopClientMapBattleRect panel;
	if (FullEngineCoopClientMapBattlePanelRect(panel))
		std::printf("],\"rect\":[%d,%d,%d,%d]}", static_cast<int>(panel.x), static_cast<int>(panel.y),
			static_cast<int>(panel.width), static_cast<int>(panel.height));
	else std::printf("],\"rect\":null}");
}

void PrintWindowButton(std::size_t index, const CoopClientRect& rect, bool enabled, bool down) noexcept
{
	std::printf("%s{\"rect\":[%d,%d,%d,%d],\"enabled\":%s,\"down\":%s}", index ? "," : "", static_cast<int>(rect.x), static_cast<int>(rect.y),
		static_cast<int>(rect.width), static_cast<int>(rect.height), enabled ? "true" : "false", down ? "true" : "false");
}

// The MAP reply's two windows over the map, as the last frame drew them: stock's
// placement of the squad and its autoresolve.
void PrintBattleWindows() noexcept
{
	const CoopClientPlacementDrawn& placement = GetCoopClientPlacementDrawn();
	std::printf(",\"placement\":{\"shown\":%s,\"battle\":%llu,\"picture\":%s,\"box\":%s,\"selected\":%d,\"faces\":%d,"
		"\"view\":[%d,%d,%d,%d],\"buttons\":[", placement.shown ? "true" : "false", static_cast<unsigned long long>(placement.battle),
		placement.picture ? "true" : "false", placement.box ? "true" : "false", placement.selected, placement.faces,
		static_cast<int>(placement.view.x), static_cast<int>(placement.view.y),
		static_cast<int>(placement.view.width), static_cast<int>(placement.view.height));
	for (std::size_t i = 0; i < placement.buttons.size(); ++i)
		PrintWindowButton(i, placement.buttons[i], placement.enabled[i], false);
	const CoopClientAutoResolveDrawn& fight = GetCoopClientAutoResolveDrawn();
	std::printf("]},\"autoresolve\":{\"shown\":%s,\"fight\":%llu,\"box\":%s,\"buttons\":[", fight.shown ? "true" : "false",
		static_cast<unsigned long long>(fight.fight), fight.box ? "true" : "false");
	for (std::size_t i = 0; i < fight.buttons.size(); ++i)
		PrintWindowButton(i, fight.buttons[i], fight.states[i].shown && fight.states[i].enabled, fight.states[i].down);
	std::printf("]}");
}

// MAP_BOXES [HOLD|ANSWER]: the boxes of the shared book (Ja2/CoopClientMapBoxes.h) as the
// last frame drew them, and how many this client has answered. A probe that is not about
// them would stand still behind one, so the test client answers by itself: OK, the gear
// stays where the merc is, time stays stopped, and a contract menu that opened by itself
// closes. HOLD leaves them to the probe.
bool MapBoxesHeld = false;
std::uint64_t MapBoxesAnswered = 0;
std::wstring LastMapBoxText;
TacticalEntityId ClosedContractEnd;

void ReplyMapBoxes(std::uint64_t request) noexcept
{
	const CoopClientMapBoxesDrawn& drawn = GetCoopClientMapBoxesDrawn();
	std::printf("%s{\"request\":%llu,\"kind\":\"map_boxes\",\"held\":%s,\"box\":%u,\"number\":%u,\"mercs\":%u", ReplyPrefix,
		static_cast<unsigned long long>(request), MapBoxesHeld ? "true" : "false", unsigned(drawn.kind), unsigned(drawn.number),
		unsigned(drawn.mercs));
	PrintMapBattleText(",\"text\":", drawn.text.c_str());
	std::printf(",\"buttons\":[");
	for (std::size_t index = 0; index < drawn.buttons && index < drawn.button.size(); ++index)
		std::printf("%s[%d,%d,%d,%d]", index ? "," : "", static_cast<int>(drawn.button[index].x), static_cast<int>(drawn.button[index].y),
			static_cast<int>(drawn.button[index].width), static_cast<int>(drawn.button[index].height));
	std::printf("],\"flashing\":[%u,%u],\"retreat\":[%u,%u,%u,%u]", unsigned(drawn.flashing.x), unsigned(drawn.flashing.y),
		unsigned(drawn.retreat[0]), unsigned(drawn.retreat[1]), unsigned(drawn.retreat[2]), unsigned(drawn.retreat[3]));
	PrintMapBattleText(",\"help\":", drawn.help.c_str());
	std::printf(",\"contract_end\":[%u,%u],\"answered\":%llu", unsigned(drawn.contractEnd.slot),
		unsigned(drawn.contractEnd.incarnation), static_cast<unsigned long long>(MapBoxesAnswered));
	PrintMapBattleText(",\"last_text\":", LastMapBoxText.c_str());
	std::printf("}");
	FlushReply();
}

// After the frame's commands, and only on an idle input queue: no command's own click or key is disturbed.
void AnswerMapBoxes() noexcept
{
	using Kind = CoopClientMapBoxesDrawn::Kind;
	if (MapBoxesHeld || GetInputQueueStatistics().queued) return;
	const CoopClientMapBoxesDrawn& drawn = GetCoopClientMapBoxesDrawn();
	if (drawn.kind == Kind::None)
	{
		const FullEngineCoopClientMapContract* const contract = GetFullEngineCoopClientMapContract();
		if (contract == nullptr || contract->state() != FullEngineCoopClientMapContract::State::Menu || !drawn.contractEnd.valid() ||
			contract->merc() != drawn.contractEnd || ClosedContractEnd == drawn.contractEnd) return;
		ClosedContractEnd = drawn.contractEnd;
		QueueEvent(KEY_DOWN, ESC, 0);
		QueueEvent(KEY_UP, ESC, 0);
		return;
	}
	if (drawn.kind == Kind::Gear && drawn.buttons > 1)
	{
		const auto& button = drawn.button[0];
		const UINT32 position = (static_cast<UINT32>(button.y + button.height / 2) << 16) |
			static_cast<UINT32>(button.x + button.width / 2);
		QueueEvent(LEFT_BUTTON_DOWN, 0, position);
		QueueEvent(LEFT_BUTTON_UP, 0, position);
	}
	else
	{
		const UINT32 key = drawn.kind == Kind::Update ? ESC : ENTER;
		QueueEvent(KEY_DOWN, key, 0);
		QueueEvent(KEY_UP, key, 0);
	}
	++MapBoxesAnswered;
	LastMapBoxText = drawn.text;
}

// The MAP reply's contract menu (S2b): the model's state and merc, and what
// the menu and its "Are you sure?" drew last (where their lines and buttons are).
void PrintMapContract() noexcept
{
	const FullEngineCoopClientMapContract* contract = GetFullEngineCoopClientMapContract();
	const FullEngineCoopClientMapContractDrawn& drawn = GetFullEngineCoopClientMapContractDrawn();
	const TacticalEntityId merc = contract != nullptr ? contract->merc() : TacticalEntityId{};
	std::printf(",\"contract\":{\"state\":%u,\"merc\":[%u,%u],\"highlight\":%d,\"frames\":%llu,\"menu\":%s,"
		"\"menu_rect\":[%d,%d,%d,%d],\"line_top\":%d,\"line_height\":%d,\"shaded\":%u,\"drawn_highlight\":%d,\"lines\":[",
		unsigned(contract != nullptr ? static_cast<unsigned>(contract->state()) : 0u), unsigned(merc.slot),
		unsigned(merc.incarnation), static_cast<int>(contract != nullptr ? contract->highlight() : -1),
		static_cast<unsigned long long>(drawn.frames), drawn.menu ? "true" : "false", static_cast<int>(drawn.menuX),
		static_cast<int>(drawn.menuY), static_cast<int>(drawn.menuWidth), static_cast<int>(drawn.menuHeight),
		static_cast<int>(drawn.lineTop), static_cast<int>(drawn.lineHeight), unsigned(drawn.shaded),
		static_cast<int>(drawn.highlight));
	for (std::size_t line = 0; line < drawn.lines.size(); ++line)
	{
		std::printf("%s\"", line ? "," : "");
		for (const wchar_t* at = drawn.lines[line].data(); *at != L'\0'; ++at)
			std::putchar(*at >= 32 && *at < 127 && *at != L'"' && *at != L'\\' ? static_cast<char>(*at) : '?');
		std::printf("\"");
	}
	std::printf("],\"question\":%s,\"question_rect\":[%d,%d,%d,%d],\"buttons\":[[%d,%d,%d,%d],[%d,%d,%d,%d]],"
		"\"pressed\":%d}", drawn.question ? "true" : "false", static_cast<int>(drawn.questionX),
		static_cast<int>(drawn.questionY), static_cast<int>(drawn.questionWidth), static_cast<int>(drawn.questionHeight),
		static_cast<int>(drawn.buttonX[0]), static_cast<int>(drawn.buttonY[0]), static_cast<int>(drawn.buttonWidth),
		static_cast<int>(drawn.buttonHeight), static_cast<int>(drawn.buttonX[1]), static_cast<int>(drawn.buttonY[1]),
		static_cast<int>(drawn.buttonWidth), static_cast<int>(drawn.buttonHeight), static_cast<int>(drawn.pressed));
}

// The MAP reply's assignment menu (S2c): the model's boxes, merc and
// message, and what the boxes and the OK box drew last (where their lines
// and the button are, each line's text and shading). A box the server's menu
// opened (CoopClientAssignments.h) is known by what is drawn in its column.
void PrintMapAssign() noexcept
{
	using Assign = FullEngineCoopClientMapAssign;
	const Assign* assign = GetFullEngineCoopClientMapAssign();
	const FullEngineCoopClientMapAssignDrawn& drawn = GetFullEngineCoopClientMapAssignDrawn();
	const TacticalEntityId merc = assign != nullptr ? assign->merc() : TacticalEntityId{};
	const Assign::Box second = assign == nullptr || assign->first() == Assign::Box::None ? Assign::Box::None :
		assign->second() != Assign::Box::None ? assign->second() : drawn.boxes[1].kind;
	const bool attribute = assign != nullptr && (assign->attribute() || (assign->first() != Assign::Box::None &&
		drawn.boxes[2].kind == Assign::Box::Attribute));
	std::printf(",\"assign\":{\"first\":%u,\"second\":%u,\"attribute\":%s,\"message\":%u,\"message_squad\":%u,"
		"\"message_value\":%u,\"message_fee\":%u,\"merc\":[%u,%u],\"frames\":%llu,\"boxes\":[",
		unsigned(assign != nullptr ? static_cast<unsigned>(assign->first()) : 0u),
		static_cast<unsigned>(second), attribute ? "true" : "false",
		unsigned(assign != nullptr ? static_cast<unsigned>(assign->message()) : 0u),
		unsigned(assign != nullptr ? assign->messageSquad() : 0u),
		unsigned(assign != nullptr ? assign->messageValue() : 0u),
		unsigned(assign != nullptr ? assign->messageFee() : 0u), unsigned(merc.slot),
		unsigned(merc.incarnation), static_cast<unsigned long long>(drawn.frames));
	for (std::size_t column = 0; column < drawn.boxes.size(); ++column)
	{
		const FullEngineCoopClientMapAssignDrawnBox& box = drawn.boxes[column];
		std::printf("%s{\"kind\":%u,\"rect\":[%d,%d,%d,%d],\"line_top\":%d,\"line_height\":%d,\"shaded\":%llu,"
			"\"secondary\":%llu,\"highlight\":%d,\"lines\":[", column ? "," : "", static_cast<unsigned>(box.kind),
			static_cast<int>(box.x), static_cast<int>(box.y), static_cast<int>(box.width), static_cast<int>(box.height),
			static_cast<int>(box.lineTop), static_cast<int>(box.lineHeight), static_cast<unsigned long long>(box.shaded),
			static_cast<unsigned long long>(box.secondary), static_cast<int>(box.highlight));
		for (std::size_t line = 0; line < box.lineCount && line < box.lines.size(); ++line)
		{
			std::printf("%s\"", line ? "," : "");
			for (const wchar_t* at = box.lines[line].data(); *at != L'\0'; ++at)
				std::putchar(*at >= 32 && *at < 127 && *at != L'"' && *at != L'\\' ? static_cast<char>(*at) : '?');
			std::printf("\"");
		}
		std::printf("]}");
	}
	// "button" is OK or YES, "button_no" NO (S2e's question).
	std::printf("],\"message_shown\":%s,\"message_rect\":[%d,%d,%d,%d],\"button_count\":%u,\"button\":[%d,%d,%d,%d],"
		"\"button_no\":[%d,%d,%d,%d],\"pressed\":%d",
		drawn.message ? "true" : "false", static_cast<int>(drawn.messageX), static_cast<int>(drawn.messageY),
		static_cast<int>(drawn.messageWidth), static_cast<int>(drawn.messageHeight), unsigned(drawn.buttonCount),
		static_cast<int>(drawn.buttonX[0]), static_cast<int>(drawn.buttonY[0]), static_cast<int>(drawn.buttonWidth),
		static_cast<int>(drawn.buttonHeight), static_cast<int>(drawn.buttonX[1]), static_cast<int>(drawn.buttonY[1]),
		static_cast<int>(drawn.buttonCount > 1 ? drawn.buttonWidth : 0),
		static_cast<int>(drawn.buttonCount > 1 ? drawn.buttonHeight : 0), static_cast<int>(drawn.pressed));
	PrintAsciiField("text", drawn.text.data());
	// The buttons' words as drawn (S4c: OK, or Continue and Stop).
	PrintAsciiField("label", drawn.labels[0].data());
	PrintAsciiField("label_no", drawn.labels[1].data());
	// A question of stock's about assignments (CoopClientAssignments.h), over the map or the sector.
	const CoopClientAskDrawn& ask = GetCoopClientAssignmentAskDrawn();
	std::printf(",\"ask\":{\"shown\":%s,\"rect\":[%d,%d,%d,%d],\"buttons\":[", ask.shown ? "true" : "false",
		static_cast<int>(ask.x), static_cast<int>(ask.y), static_cast<int>(ask.width), static_cast<int>(ask.height));
	for (std::size_t button = 0; button < ask.buttons && button < ask.buttonX.size(); ++button)
		std::printf("%s[%d,%d,%d,%d]", button ? "," : "", static_cast<int>(ask.buttonX[button]), static_cast<int>(ask.buttonY),
			static_cast<int>(ask.buttonWidth), static_cast<int>(ask.buttonHeight));
	std::printf("],\"list\":[%d,%d,%d,%d]}}", static_cast<int>(ask.listX), static_cast<int>(ask.listY),
		static_cast<int>(ask.listWidth), static_cast<int>(ask.rows));
}

// Stock's move box and militia box on the map (slice 20) as last drawn: every line, the
// squad and the merc behind it, the militia of the open town, and the box over them. With
// them who the server lets this player send, and the ways of the squads.
void PrintRouteBoxes() noexcept
{
	try
	{
		using Kind = FullEngineCoopClientMoveBox::LineKind;
		const auto drawn = GetFullEngineCoopClientMapRoutesDrawn();
		const FullEngineCoopClientMoveBox& move = GetFullEngineCoopClientMoveBox();
		std::printf(",\"route_box\":{\"move\":%s,\"militia\":%s,\"busy\":%s,\"waiting\":%s,\"lines\":[",
			drawn.move ? "true" : "false", drawn.militia ? "true" : "false", FullEngineCoopClientMapRoutesBusy() ? "true" : "false",
			FullEngineCoopClientMapRoutesWaiting() ? "true" : "false");
		for (std::size_t index = 0; index < drawn.lines.size(); ++index)
		{
			const auto& line = drawn.lines[index];
			const char* const kinds[] = {"title", "blank", "all", "squad", "merc", "others", "other", "plot", "cancel"};
			const FullEngineCoopClientMoveBox::Person* person = nullptr;
			if ((line.kind == Kind::Merc || line.kind == Kind::OtherMerc) && line.index < move.people().size())
				person = &move.people()[line.index];
			for (const auto& candidate : move.people())
				if (line.kind == Kind::Squad && !person && line.index < move.squads().size() &&
					candidate.squad == move.squads()[line.index].number) person = &candidate;
			std::printf("%s{\"kind\":\"%s\",\"at\":[%d,%d],\"marked\":%s,\"group\":[%u,%u],\"actor\":[%u,%u]}", index ? "," : "",
				kinds[static_cast<std::size_t>(line.kind)], static_cast<int>(line.x), static_cast<int>(line.y),
				line.marked ? "true" : "false", person ? unsigned(person->group.slot) : 0u,
				person ? unsigned(person->group.incarnation) : 0u, person ? unsigned(person->actor.slot) : 0u,
				person ? unsigned(person->actor.incarnation) : 0u);
		}
		std::printf("],\"buttons\":[");
		for (std::size_t index = 0; index < drawn.buttons && index < 2; ++index)
			std::printf("%s[%d,%d]", index ? "," : "", static_cast<int>(drawn.buttonX[index]), static_cast<int>(drawn.buttonY[index]));
		std::printf("]");
		PrintAsciiField("message", drawn.message ? drawn.message : L"");
		const FullEngineCoopClientMilitiaBox& box = GetFullEngineCoopClientMilitiaBox();
		if (box.isOpen())
		{
			using Part = FullEngineCoopClientMilitiaBoxHit::Part;
			std::printf(",\"town\":%u,\"selected\":%d,\"cursor\":[%u,%u,%u],\"sectors\":[", unsigned(box.town()),
				static_cast<int>(box.selected()), box.cursor()[0], box.cursor()[1], box.cursor()[2]);
			bool first = true;
			for (std::int32_t region = 0; region < FullEngineCoopClientMilitiaBox::Regions; ++region)
			{
				const std::int32_t index = box.indexAt(region);
				std::int32_t x = -1, y = -1;
				if (index < 0) continue;
				const auto& sector = box.sector(static_cast<std::size_t>(index));
				const auto& count = box.counts(static_cast<std::size_t>(index));
				(void)FullEngineCoopClientMilitiaBoxPlace(box, {Part::Region, region}, x, y);
				std::printf("%s{\"sector\":[%u,%u],\"region\":%d,\"at\":[%d,%d],\"count\":[%u,%u,%u]}", first ? "" : ",",
					unsigned(sector.sector.x), unsigned(sector.sector.y), static_cast<int>(region), static_cast<int>(x),
					static_cast<int>(y), count[0], count[1], count[2]);
				first = false;
			}
			std::printf("]");
			const struct { const char* name; FullEngineCoopClientMilitiaBoxHit part; } parts[] = {
				{"green", {Part::Rank, 0}}, {"regular", {Part::Rank, 1}}, {"elite", {Part::Rank, 2}},
				{"unassign", {Part::UnassignAll, -1}}, {"auto", {Part::Auto, -1}}, {"done", {Part::Done, -1}}};
			for (const auto& part : parts)
			{
				std::int32_t x = -1, y = -1;
				(void)FullEngineCoopClientMilitiaBoxPlace(box, part.part, x, y);
				std::printf(",\"%s\":[%d,%d]", part.name, static_cast<int>(x), static_cast<int>(y));
			}
		}
		std::printf(",\"squads\":[");
		if (const auto* const routes = FullEngineCoopClientRoutesOnMap())
			for (std::size_t index = 0; index < routes->squads.size(); ++index)
			{
				const auto& squad = routes->squads[index];
				std::printf("%s{\"group\":[%u,%u],\"may_order\":%s,\"way\":[", index ? "," : "", unsigned(squad.group.slot),
					unsigned(squad.group.incarnation), squad.mayOrder ? "true" : "false");
				for (std::size_t leg = 0; leg < squad.way.size(); ++leg)
					std::printf("%s[%u,%u,%u]", leg ? "," : "", unsigned(squad.way[leg].sector.x), unsigned(squad.way[leg].sector.y),
						unsigned(squad.way[leg].minutes));
				std::printf("]}");
			}
		std::printf("]}");
	}
	catch (...) {}
}

void ReplyMap(std::uint64_t request, std::uint64_t x, std::uint64_t y) noexcept
{
	using Sector = FullEngineCoopClientMapPlot::Sector;
	const FullEngineCoopClientMapPlot* const plot = GetFullEngineCoopClientMapPlot();
	std::int32_t centreX = -1, centreY = -1;
	if (plot == nullptr || x > 16 || y > 16 || !FullEngineCoopClientMapSectorCentre(
		Sector{static_cast<std::uint8_t>(x), static_cast<std::uint8_t>(y)}, centreX, centreY))
		centreX = centreY = -1;
	Sector hovered;
	(void)FullEngineCoopClientMapSectorAt(gusMouseXPos, gusMouseYPos, hovered);
	const Sector end = plot != nullptr ? plot->routeEnd(hovered) : Sector{};
	// The whole route: the way the plot has, then the client's estimate to where it ends.
	FullEngineCoopClientMapRoute route, further;
	for (std::size_t index = 0; plot != nullptr && index < plot->wayCount(); ++index)
		route.indices[route.count++] = plot->way()[index].sector.x + 18u * plot->way()[index].sector.y;
	if (plot != nullptr && end.valid() && FullEngineCoopClientMapRouteBetween(plot->end(), end, further))
		for (std::size_t index = 1; index < further.count && route.count < route.indices.size(); ++index)
			route.indices[route.count++] = further.indices[index];
	if (route.count < 2) route.count = 0;
	const Sector from = plot != nullptr ? plot->from() : Sector{};
	const Sector destination = plot != nullptr ? plot->destination() : Sector{};
	const StrategicGroupId group = plot != nullptr ? plot->group() : StrategicGroupId{};
	std::printf("%s{\"request\":%llu,\"kind\":\"map\",\"shown\":%s,\"plotting\":%s,\"confirming\":%s,"
		"\"group\":[%u,%u],\"from\":[%u,%u],\"destination\":[%u,%u],\"hovered\":[%u,%u],\"centre\":[%d,%d],"
		"\"cursor\":%u,\"route\":[",
		ReplyPrefix, static_cast<unsigned long long>(request), plot != nullptr ? "true" : "false",
		plot != nullptr && plot->plotting() ? "true" : "false", plot != nullptr && plot->confirming() ? "true" : "false",
		unsigned(group.slot), unsigned(group.incarnation), unsigned(from.x), unsigned(from.y),
		unsigned(destination.x), unsigned(destination.y), unsigned(hovered.x), unsigned(hovered.y),
		static_cast<int>(centreX), static_cast<int>(centreY), static_cast<unsigned>(GetFullEngineCoopClientCursorChoice()));
	for (std::size_t index = 0; index < route.count; ++index)
		std::printf("%s[%u,%u]", index ? "," : "", unsigned(route.indices[index] % 18), unsigned(route.indices[index] / 18));
	// The part of it the server has planned, with the minutes of every step.
	std::printf("],\"way\":[");
	for (std::size_t index = 0; plot != nullptr && index < plot->wayCount(); ++index)
		std::printf("%s[%u,%u,%u]", index ? "," : "", unsigned(plot->way()[index].sector.x), unsigned(plot->way()[index].sector.y),
			unsigned(plot->way()[index].minutes));
	const FullEngineCoopClientMapDrawn& drawn = GetFullEngineCoopClientMapDrawn();
	std::printf("],\"drawn_frames\":%llu,\"drawn_route\":[", static_cast<unsigned long long>(drawn.frames));
	for (std::size_t index = 0; index < drawn.plotRoute.count; ++index)
		std::printf("%s[%u,%u]", index ? "," : "", unsigned(drawn.plotRoute.indices[index] % 18),
			unsigned(drawn.plotRoute.indices[index] / 18));
	std::printf("],\"prompt\":{\"shown\":%s,\"x\":%d,\"y\":%d}", drawn.prompt ? "true" : "false",
		static_cast<int>(drawn.promptX), static_cast<int>(drawn.promptY));
	// Stock's "Game Paused" box (S5c) as last drawn: its rectangle and stock's text.
	std::printf(",\"paused\":{\"shown\":%s,\"rect\":[%d,%d,%d,%d]", drawn.paused ? "true" : "false",
		static_cast<int>(drawn.pausedX), static_cast<int>(drawn.pausedY), static_cast<int>(drawn.pausedWidth),
		static_cast<int>(drawn.pausedHeight));
	PrintAsciiField("text", drawn.pausedText.data());
	std::printf("}");
	// The team list's selected sector as the map last drew it (S2a): stock's yellow box.
	std::printf(",\"selected\":{\"shown\":%s,\"x\":%u,\"y\":%u,\"yellow\":%s}", drawn.selected ? "true" : "false",
		unsigned(drawn.selectedX), unsigned(drawn.selectedY), drawn.selectedYellow ? "true" : "false");
	// Stock's map filters (S6a): each filter's state (airspace: 0 normal, 1
	// airspace, 2 coloured SAM sites) and the layers the map last drew.
	const FullEngineCoopClientMapFilters* const filters = GetFullEngineCoopClientMapFilters();
	using Filter = FullEngineCoopClientMapFilter;
	const auto filterOn = [filters](Filter filter) { return filters != nullptr && filters->on(filter) ? "true" : "false"; };
	std::printf(",\"filters\":{\"towns\":%s,\"mines\":%s,\"teams\":%s,\"militia\":%s,\"items\":%s,"
		"\"disease\":%s,\"weather\":%s,\"intel\":%s,\"airspace\":%u},\"drawn_boxes\":%u,\"drawn_arrows\":%u,\"drawn_routes\":%u,\"town_labels\":%u",
		filterOn(Filter::Towns), filterOn(Filter::Mines), filterOn(Filter::Teams), filterOn(Filter::Militia),
		filterOn(Filter::Items), filterOn(Filter::Disease), filterOn(Filter::Weather), filterOn(Filter::Intel),
		filters != nullptr && filters->on(Filter::Airspace) ? static_cast<unsigned>(filters->colour()) : 0u,
		unsigned(drawn.boxes), unsigned(drawn.arrows), unsigned(drawn.routes), unsigned(drawn.townLabels));
	// Stock's three box colours (F2): on duty, assigned, vehicles.
	std::printf(",\"drawn_box_kinds\":[%u,%u,%u]", unsigned(drawn.boxKinds[0]), unsigned(drawn.boxKinds[1]),
		unsigned(drawn.boxKinds[2]));
	// Stock's militia on the map (M1b): the server's map record (known: one
	// exists and is available; its revision; stock's two flags; sector (x, y)'s
	// green, regular and elite counts; the totals per rank and the sectors
	// holding any), the militia boxes the map last drew (all, by rank, and in
	// sector (x, y)), and Militia's note as last drawn and how it last ended.
	// Counts only, not the record's tables.
	static CoopSession::CoopCampaignMap militia;
	const bool haveMilitia = GetFullEngineCoopClientRuntime().campaignMap(militia);
	const bool inMap = x >= 1 && x <= 16 && y >= 1 && y <= 16;
	const std::size_t querySector = inMap
		? CoopSession::CoopCampaignMapSector(static_cast<std::uint8_t>(x), static_cast<std::uint8_t>(y)) : 0;
	unsigned long long militiaTotals[CoopSession::CoopCampaignMilitiaRanks] = {};
	unsigned militiaHeld = 0;
	for (const auto& ranks : militia.militia)
	{
		for (std::size_t rank = 0; rank < ranks.size(); ++rank) militiaTotals[rank] += ranks[rank];
		if (ranks[0] || ranks[1] || ranks[2]) ++militiaHeld;
	}
	const auto& here = militia.militia[querySector];
	using NoteEnd = FullEngineCoopClientMapNoteEnd;
	std::printf(",\"militia\":{\"known\":%s,\"revision\":%llu,\"any\":%s,\"training\":%s,\"sector\":[%u,%u,%u],"
		"\"totals\":[%llu,%llu,%llu],\"held\":%u,\"drawn\":%u,\"drawn_kinds\":[%u,%u,%u],\"drawn_sector\":%u,"
		"\"note\":{\"shown\":%s,\"x\":%d,\"y\":%d,\"ended\":\"%s\"",
		haveMilitia && militia.available ? "true" : "false",
		static_cast<unsigned long long>(haveMilitia ? militia.revision : 0), militia.anyMilitia ? "true" : "false",
		militia.militiaTraining ? "true" : "false", inMap ? unsigned(here[0]) : 0u, inMap ? unsigned(here[1]) : 0u,
		inMap ? unsigned(here[2]) : 0u, militiaTotals[0], militiaTotals[1], militiaTotals[2], militiaHeld,
		unsigned(drawn.militiaBoxes), unsigned(drawn.militiaKinds[0]), unsigned(drawn.militiaKinds[1]),
		unsigned(drawn.militiaKinds[2]), inMap ? unsigned(drawn.militiaPlaces[querySector]) : 0u,
		drawn.note ? "true" : "false", static_cast<int>(drawn.noteX), static_cast<int>(drawn.noteY),
		drawn.noteEnd == NoteEnd::Input ? "input" : drawn.noteEnd == NoteEnd::Timeout ? "timeout"
		: drawn.noteEnd == NoteEnd::Hidden ? "hidden" : "none");
	PrintAsciiField("text", drawn.note ? drawn.noteText.data() : L"");
	std::printf("}}");
	PrintMapCountry(querySector, inMap);
	PrintRouteBoxes();
	// Stock's ETA box (map E1): as last drawn while plotting (the minutes it
	// read, its picture's frame and rectangle), whose route the map drew, and
	// the model behind it: the server's answer for the route's end.
	const FullEngineCoopClientMapEta* const eta = GetFullEngineCoopClientMapEta();
	const bool etaShown = plot != nullptr && plot->plotting() && drawn.etaShown;
	std::printf(",\"drawn_source\":\"%s\",\"eta\":{\"shown\":%s,\"minutes\":%u,\"frame\":%u,"
		"\"rect\":[%d,%d,%d,%d],\"plotting\":%s,\"pending\":%s,\"answered\":%s,\"outcome\":%u,"
		"\"model_minutes\":%u,\"end\":[%u,%u],\"route\":[",
		drawn.plotRouteFromServer ? "server" : "estimate", etaShown ? "true" : "false",
		etaShown ? unsigned(drawn.etaMinutes) : 0u, unsigned(drawn.etaFrame), static_cast<int>(drawn.etaX),
		static_cast<int>(drawn.etaY), static_cast<int>(drawn.etaWidth), static_cast<int>(drawn.etaHeight),
		eta != nullptr && eta->plotting() ? "true" : "false", eta != nullptr && eta->pending() ? "true" : "false",
		eta != nullptr && eta->answered() ? "true" : "false", eta != nullptr ? unsigned(eta->outcome()) : 0u,
		eta != nullptr ? unsigned(eta->minutes()) : 0u, eta != nullptr ? unsigned(eta->end().x) : 0u,
		eta != nullptr ? unsigned(eta->end().y) : 0u);
	const std::size_t etaCount = eta != nullptr ? eta->routeCount() : 0;
	for (std::size_t index = 0; index < etaCount; ++index)
		std::printf("%s[%u,%u]", index ? "," : "", unsigned(eta->route()[index].x), unsigned(eta->route()[index].y));
	std::printf("],\"legs\":[");
	for (std::size_t index = 1; index < etaCount; ++index)
		std::printf("%s%u", index > 1 ? "," : "", unsigned(eta->legMinutes()[index]));
	std::printf("]}");
	// Stock's bottom panel (S3): what the renderer last drew, and where its controls are.
	const FullEngineCoopClientMapPanelDrawn& panel = GetFullEngineCoopClientMapPanelDrawn();
	std::printf(",\"panel\":{\"frames\":%llu", static_cast<unsigned long long>(panel.frames));
	PrintAsciiField("clock", panel.clock.data());
	PrintAsciiField("speed", panel.speed.data());
	PrintAsciiField("balance", panel.balance.data());
	std::printf(",\"faster_frame\":%u,\"slower_frame\":%u", unsigned(panel.fasterFrame), unsigned(panel.slowerFrame));
	std::printf(",\"up_frame\":%u,\"down_frame\":%u,\"slider_y\":%d", unsigned(panel.upFrame),
		unsigned(panel.downFrame), static_cast<int>(panel.sliderY));
	// Stock's exit buttons (S3e), Laptop, Tactical and Options: the frames
	// drawn and whether each was hatched (disabled).
	std::printf(",\"exit_frames\":[%u,%u,%u],\"exit_hatched\":[%s,%s,%s]", unsigned(panel.exitFrames[0]),
		unsigned(panel.exitFrames[1]), unsigned(panel.exitFrames[2]), panel.exitHatched[0] ? "true" : "false",
		panel.exitHatched[1] ? "true" : "false", panel.exitHatched[2] ? "true" : "false");
	// The filter buttons (S6a), Towns, Mines, Teams, Militia, Airspace, Items,
	// Disease, Weather, Intel (one that is not there in this campaign has frame 0):
	// the frames drawn and whether each was hatched.
	std::printf(",\"filter_frames\":[");
	for (std::size_t index = 0; index < FullEngineCoopClientMapFilterCount; ++index)
		std::printf("%s%u", index ? "," : "", unsigned(panel.filterFrames[index]));
	std::printf("],\"filter_hatched\":[");
	for (std::size_t index = 0; index < FullEngineCoopClientMapFilterCount; ++index)
		std::printf("%s%s", index ? "," : "", panel.filterHatched[index] ? "true" : "false");
	std::printf("]");
	// The message list (S3d): the history's lines, the list's wrapped rows,
	// its top row, and the rows drawn.
	const FullEngineCoopClientMapMessages* list = GetFullEngineCoopClientMapMessages();
	const CoopSession::CoopMessageHistory* history = GetFullEngineCoopClientRuntime().messageHistory();
	std::printf(",\"history_lines\":%llu,\"rows\":%llu,\"first\":%llu,\"messages\":[",
		static_cast<unsigned long long>(history ? history->size() : 0),
		static_cast<unsigned long long>(list ? list->rows() : 0), static_cast<unsigned long long>(list ? list->first() : 0));
	for (std::size_t index = 0; index < panel.messageCount && index < panel.messages.size(); ++index)
	{
		std::printf("%s\"", index ? "," : "");
		for (const wchar_t character : panel.messages[index])
		{
			if (character == L'\0') break;
			if (character == L'"' || character == L'\\') std::printf("\\%c", static_cast<char>(character));
			else if (character >= 32 && character < 127) std::printf("%c", static_cast<char>(character));
		}
		std::printf("\"");
	}
	std::printf("]");
	// Each drawn row's width in the list's font, and the width a row shows in.
	std::printf(",\"text_width\":%d,\"row_widths\":[", static_cast<int>(FullEngineCoopClientMapPanelMessageWidth()));
	for (std::size_t index = 0; index < panel.messageCount && index < panel.messages.size(); ++index)
	{
		const auto& row = panel.messages[index];
		std::size_t length = 0;
		while (length < row.size() && row[length] != L'\0') ++length;
		std::printf("%s%d", index ? "," : "", static_cast<int>(FullEngineCoopClientMapPanelTextWidth(row.data(), length)));
	}
	std::printf("]");
	std::int32_t barTop = 0, barHeight = 0, slider = 0;
	if (!FullEngineCoopClientMapPanelMessageBar(barTop, barHeight, slider)) barTop = barHeight = slider = 0;
	std::printf(",\"bar\":[%d,%d,%d]", static_cast<int>(barTop), static_cast<int>(barHeight), static_cast<int>(slider));
	using Hit = FullEngineCoopClientMapPanelHit;
	const std::pair<const char*, Hit> parts[] = {{"panel_rect", Hit::Panel}, {"faster_rect", Hit::Faster},
		{"slower_rect", Hit::Slower}, {"speed_rect", Hit::Speed}, {"up_rect", Hit::MessageUp},
		{"down_rect", Hit::MessageDown}, {"bar_rect", Hit::MessageBar}, {"list_rect", Hit::MessageList},
		{"laptop_rect", Hit::Laptop}, {"tactical_rect", Hit::Tactical}, {"options_rect", Hit::Options},
		{"clock_rect", Hit::Clock}, {"towns_rect", Hit::Towns}, {"mines_rect", Hit::Mines},
		{"teams_rect", Hit::Teams}, {"militia_rect", Hit::Militia}, {"airspace_rect", Hit::Airspace},
		{"items_rect", Hit::Items}, {"weather_rect", Hit::Weather}, {"intel_rect", Hit::Intel}};
	for (const auto& part : parts)
	{
		FullEngineCoopClientMapPanelRect rect;
		if (!FullEngineCoopClientMapPanelRegion(part.second, rect)) rect = {};
		std::printf(",\"%s\":[%d,%d,%d,%d]", part.first, static_cast<int>(rect.x), static_cast<int>(rect.y),
			static_cast<int>(rect.width), static_cast<int>(rect.height));
	}
	std::printf("}");
	PrintMapTeam();
	PrintMapContract();
	PrintMapAssign();
	PrintMapBattle();
	PrintBattleWindows();
	std::printf("}");
	FlushReply();
}

// MAP_KEY name: one of stock's strategic-map keys, queued as a key press
// while the client shows the map: the time keys (S3) SPACE, PLUS, EQUALS,
// MINUS, UNDERSCORE, stock's PAUSE (S5a), the message list's (S3d) HOME,
// END, SHIFT_PGUP, SHIFT_PGDN, ESC (M1b: it ends stock's map note, or a
// route plot), and stock's merc and line keys (S5b): LEFT, RIGHT (the
// previous and next merc), UP, DOWN (the message list by a line), PGUP and
// PGDN (the first and last merc), and the filter keys (S6a) T, W, M, Z, A,
// I, Q and R (queued lower case, as stock binds them), and ENTER for a box's OK.
// Over the pre-battle panel A, E and R are its buttons.
void ReplyMapKey(std::uint64_t request, std::string_view name) noexcept
{
	const std::pair<std::string_view, UINT32> keys[] = {{"SPACE", SPACE}, {"PLUS", '+'}, {"EQUALS", '='},
		{"MINUS", '-'}, {"UNDERSCORE", '_'}, {"PAUSE", PAUSE}, {"HOME", HOME}, {"END", END}, {"ESC", ESC},
		{"ENTER", ENTER}, {"E", 'e'}, {"R", 'r'},
		{"SHIFT_PGUP", SHIFT_PGUP}, {"SHIFT_PGDN", SHIFT_PGDN}, {"LEFT", LEFTARROW}, {"RIGHT", RIGHTARROW},
		{"UP", UPARROW}, {"DOWN", DNARROW}, {"PGUP", PGUP}, {"PGDN", PGDN}, {"T", 't'}, {"W", 'w'},
		{"M", 'm'}, {"Z", 'z'}, {"A", 'a'}, {"I", 'i'}, {"Q", 'q'}};
	UINT32 key = 0;
	for (const auto& entry : keys) if (entry.first == name) key = entry.second;
	if (key == 0 || GetCurrentScreen() != INIT_SCREEN || GetFullEngineCoopClientMapPlot() == nullptr ||
		GetInputQueueStatistics().queued)
	{ ReplyError(request, "MAP_KEY needs a stock map key name, the map shown and an idle input queue"); return; }
	const auto before = GetInputQueueStatistics();
	QueueEvent(KEY_DOWN, key, 0);
	QueueEvent(KEY_UP, key, 0);
	const auto after = GetInputQueueStatistics();
	if (after.accepted - before.accepted != 2 || after.queued != 2 || after.dropped != before.dropped)
	{ ReplyError(request, "map key pair was not queued completely"); return; }
	std::printf("%s{\"request\":%llu,\"kind\":\"map_key\",\"queued\":true,\"key\":%u}", ReplyPrefix,
		static_cast<unsigned long long>(request), static_cast<unsigned>(key));
	FlushReply();
}

// LAPTOP_UI: stock's own laptop (CoopClientStockScreens.h): the page, everything on it
// that a click presses, and per section of the copied campaign how many bytes are not
// the server's: those of the campaign, and those a visit may leave (coop_laptop_watch.h).
void ReplyLaptopUi(std::uint64_t request) noexcept
{
	const bool open = CoopClientStockScreenOpen();
	std::printf("%s{\"request\":%llu,\"kind\":\"laptop_ui\",\"open\":%s,\"complete\":%s,\"mode\":%u,\"shown_mode\":%u,"
		"\"loading\":%s,\"box\":%s,\"help\":%s,\"merc\":%u,\"imp_page\":%d,\"screen\":[%d,%d],\"spots\":[", ReplyPrefix,
		static_cast<unsigned long long>(request), open ? "true" : "false", CoopClientMirrorComplete() ? "true" : "false",
		unsigned(guiCurrentLaptopMode), unsigned(guiPreviousLaptopMode), fLoadPendingFlag ? "true" : "false",
		gfInMsgBox ? "true" : "false", (gHelpScreen.uiFlags & HELP_SCREEN_ACTIVE) ? "true" : "false",
		unsigned(gbCurrentSoldier), int(iCurrentProfileMode), int(SCREEN_WIDTH), int(SCREEN_HEIGHT));
	try
	{
		const char* comma = "";
		if (open)
			for (const LaptopSpot& spot : LaptopSpots(static_cast<INT16>(SCREEN_WIDTH), static_cast<INT16>(SCREEN_HEIGHT)))
			{
				const MOUSE_REGION& region = *spot.region;
				std::printf("%s{\"rect\":[%d,%d,%d,%d],\"point\":[%d,%d],\"button\":%s,\"works\":%s", comma, int(region.RegionTopLeftX),
					int(region.RegionTopLeftY), region.RegionBottomRightX - region.RegionTopLeftX,
					region.RegionBottomRightY - region.RegionTopLeftY, int(spot.x), int(spot.y), spot.button ? "true" : "false",
					!spot.button || (spot.button->uiFlags & BUTTON_ENABLED) ? "true" : "false");
				PrintAsciiField("text", spot.button && spot.button->string ? spot.button->string : L"");
				std::printf("}");
				comma = ",";
			}
		std::printf("],\"copy\":[");
		comma = "";
		std::vector<std::uint8_t> server;
		for (std::size_t i = 0; open && i < CoopSession::CoopCampaignSectionCount; ++i)
		{
			const auto section = static_cast<CoopSession::CoopCampaignSection>(i);
			if (!CoopClientMirrorSection(section, server)) continue;
			const LaptopCopyDifference difference = CompareLaptopCopy(section, server);
			if (difference.none()) continue;
			std::printf("%s{\"section\":%u,\"campaign\":%u,\"visit\":%u}", comma, unsigned(i), unsigned(difference.campaign),
				unsigned(difference.visit));
			comma = ",";
		}
	}
	catch (...) {} // Not a complete line: the probe refuses it.
	std::printf("]}");
	FlushReply();
}

// LAPTOP_SITE bookmark: what a click on one of stock's bookmarks does.
// LAPTOP_GO page index: what a link to a page does, for the page about one merc of
// A.I.M. (the place in A.I.M.'s list) or the step of I.M.P. with the index.
void ReplyLaptopGo(std::uint64_t request, bool site, std::uint64_t page, std::uint64_t index) noexcept
{
	if (!CoopClientStockScreenOpen() || gfInMsgBox || page >= (site ? std::uint64_t{TEXT_NUM_LAPTOP_BOOKMARKS} : std::uint64_t{LAPTOP_MODE_MAX}) ||
		index > 254)
	{ ReplyError(request, "LAPTOP_SITE and LAPTOP_GO need stock's laptop open without a box, and a page"); return; }
	if (site) GoToWebPage(static_cast<INT32>(page));
	else
	{
		if (page == LAPTOP_MODE_AIM_MEMBERS) gbCurrentIndex = static_cast<UINT8>(index);
		if (page == LAPTOP_MODE_CHAR_PROFILE) iCurrentProfileMode = static_cast<INT32>(index);
		guiCurrentLaptopMode = static_cast<UINT32>(page);
	}
	std::printf("%s{\"request\":%llu,\"kind\":\"laptop_go\",\"queued\":true}", ReplyPrefix, static_cast<unsigned long long>(request));
	FlushReply();
}

// LAPTOP_KEY code: a key press with that character (13 = Enter, 27 = Esc).
void ReplyLaptopKey(std::uint64_t request, std::uint64_t key) noexcept
{
	if (!CoopClientStockScreenOpen() || !key || key > 255 || GetInputQueueStatistics().queued)
	{ ReplyError(request, "LAPTOP_KEY needs a key, stock's laptop open and an idle input queue"); return; }
	QueueEvent(KEY_DOWN, static_cast<UINT32>(key), 0);
	QueueEvent(KEY_UP, static_cast<UINT32>(key), 0);
	std::printf("%s{\"request\":%llu,\"kind\":\"laptop_key\",\"queued\":true}", ReplyPrefix, static_cast<unsigned long long>(request));
	FlushReply();
}

void ReplyCursor(std::uint64_t request) noexcept
{
	// The Screen's selected merc too: what a player's keys act on.
	const TacticalEntityId selected = GetFullEngineCoopClientSelectedActor();
	// Stock's item cursor (11.19): the external picture the cursor draws and
	// the held item's own picture, for the probe to compare.
	std::uint16_t held = 0;
	FullEngineCoopClientPresentationInventoryControls panel;
	FullEngineCoopClientPresentationView view;
	if (CaptureFullEngineCoopClientPresentationInventoryControls(panel) && panel.open &&
		GetFullEngineCoopClientRuntime().presentationView(view) && view.snapshot != nullptr)
	{
		if (panel.transferSource.valid()) held = panel.transferItem;
		else if (const auto* owner = view.inventoryFor(selected))
			for (const auto& summary : owner->slots)
				if (summary.slot == panel.selectedSourceSlot) held = summary.item;
	}
	std::uint32_t picture = 0;
	std::uint16_t frame = 0;
	if (held == 0 || !FullEngineCoopClientItemCursorGraphic(held, picture, frame)) picture = frame = 0;
	std::printf("%s{\"request\":%llu,\"kind\":\"cursor\",\"cursor\":%u,\"mouse\":[%d,%d],"
		"\"screen\":[%d,%d],\"viewport_bottom\":%d,\"selected\":[%u,%u],\"held_item\":%u,"
		"\"held_picture\":[%u,%u],\"extern_picture\":[%u,%u],\"action_menu\":%s",
		ReplyPrefix, static_cast<unsigned long long>(request),
		static_cast<unsigned>(GetFullEngineCoopClientCursorChoice()),
		static_cast<int>(gusMouseXPos), static_cast<int>(gusMouseYPos),
		static_cast<int>(SCREEN_WIDTH), static_cast<int>(SCREEN_HEIGHT), static_cast<int>(gsVIEWPORT_WINDOW_END_Y),
		static_cast<unsigned>(selected.slot), static_cast<unsigned>(selected.incarnation), unsigned(held),
		unsigned(picture), unsigned(frame), unsigned(guiExternVo), unsigned(gusExternVoSubIndex),
		CoopClientActionMenuOpen() ? "true" : "false");
	// Stock's AP number and chance bar on the cursor (slice 8): what the
	// policy composed and what sgp reported drawing.
	FullEngineCoopClientCursorDecorationRecord decoration;
	GetFullEngineCoopClientCursorDecoration(decoration);
	const FullEngineCoopClientCursorDecoration& composed = decoration.composed;
	std::printf(",\"decoration\":{\"box\":");
	if (decoration.boxKnown)
		std::printf("[%d,%d,%u,%u]", int(decoration.hotX), int(decoration.hotY), unsigned(decoration.width),
			unsigned(decoration.height));
	else std::printf("null");
	std::printf(",\"number\":{\"shown\":%s,\"value\":%d,\"invalid\":%s,\"flash_ms\":%llu,\"color\":%u,"
		"\"centred\":%s,\"point\":[%d,%d],\"drawn\":%s,\"at\":[%d,%d]}",
		composed.number ? "true" : "false", int(composed.value), composed.invalid ? "true" : "false",
		static_cast<unsigned long long>(composed.flashMs), unsigned(composed.color),
		composed.centred ? "true" : "false", int(composed.x), int(composed.y),
		decoration.numberDrawn ? "true" : "false", int(decoration.numberX), int(decoration.numberY));
	std::printf(",\"rounds\":{\"shown\":%s,\"value\":%u,\"last\":%s,\"drawn\":%s},"
		"\"body_part\":{\"shown\":%s,\"drawn\":%s}",
		composed.rounds ? "true" : "false", unsigned(composed.roundsValue), composed.roundsLast ? "true" : "false",
		decoration.roundsDrawn ? "true" : "false", composed.bodyPart ? "true" : "false",
		decoration.bodyPartDrawn ? "true" : "false");
	std::printf(",\"bar\":{\"shown\":%s,\"option\":%s,\"chance\":%u,\"value\":%u,\"drawn\":%s,"
		"\"left\":%d,\"top\":%d,\"interior\":%u,\"fill\":%u}}}",
		composed.bar ? "true" : "false", decoration.option ? "true" : "false", unsigned(composed.chance),
		unsigned(composed.shown), decoration.barDrawn ? "true" : "false", int(decoration.barLeft),
		int(decoration.barTop), unsigned(decoration.barInterior), unsigned(decoration.barFill));
	FlushReply();
}

// MOUSE_AT x y: the mouse moves there (what an SDL motion event sets).
void ReplyMouseAt(std::uint64_t request, std::uint64_t x, std::uint64_t y) noexcept
{
	if (x >= static_cast<std::uint64_t>(SCREEN_WIDTH) || y >= static_cast<std::uint64_t>(SCREEN_HEIGHT))
	{
		ReplyError(request, "MOUSE_AT is outside the screen");
		return;
	}
	gusMouseXPos = static_cast<INT16>(x);
	gusMouseYPos = static_cast<INT16>(y);
	std::printf("%s{\"request\":%llu,\"kind\":\"mouse_at\",\"mouse\":[%d,%d]}",
		ReplyPrefix, static_cast<unsigned long long>(request),
		static_cast<int>(gusMouseXPos), static_cast<int>(gusMouseYPos));
	FlushReply();
}

// CLICK x y LEFT|RIGHT [ALT]: the pointer moved to (x, y) and one button
// press and release queued there for the tactical Screen, as a player's mouse
// would, with Alt held when asked (the team list's Alt+name sort, S2a).
// MAP_HOLD x y LEFT|RIGHT n: a button held on the strategic map at (x, y)
// for n of the input system's repeat events, then released there (S3d).
void ReplyMapHold(std::uint64_t request, std::uint64_t x, std::uint64_t y, bool right, std::uint64_t repeats) noexcept
{
	if (x >= static_cast<std::uint64_t>(SCREEN_WIDTH) || y >= static_cast<std::uint64_t>(SCREEN_HEIGHT) ||
		repeats == 0 || repeats > 8 || GetCurrentScreen() != INIT_SCREEN || GetFullEngineCoopClientMapPlot() == nullptr ||
		GetInputQueueStatistics().queued)
	{
		ReplyError(request, "MAP_HOLD needs a point, 1 to 8 repeats, the strategic map shown and an idle input queue");
		return;
	}
	gusMouseXPos = static_cast<INT16>(x);
	gusMouseYPos = static_cast<INT16>(y);
	const auto before = GetInputQueueStatistics();
	const UINT32 position = (static_cast<UINT32>(y) << 16) | static_cast<UINT32>(x);
	QueueEvent(right ? RIGHT_BUTTON_DOWN : LEFT_BUTTON_DOWN, 0, position);
	for (std::uint64_t repeat = 0; repeat < repeats; ++repeat)
		QueueEvent(right ? RIGHT_BUTTON_REPEAT : LEFT_BUTTON_REPEAT, 0, position);
	QueueEvent(right ? RIGHT_BUTTON_UP : LEFT_BUTTON_UP, 0, position);
	const auto after = GetInputQueueStatistics();
	const bool queued = after.accepted - before.accepted == repeats + 2 && after.dropped == before.dropped;
	std::printf("%s{\"request\":%llu,\"kind\":\"map_hold\",\"queued\":%s,\"repeats\":%llu}", ReplyPrefix,
		static_cast<unsigned long long>(request), queued ? "true" : "false", static_cast<unsigned long long>(repeats));
	FlushReply();
}

void ReplyClick(std::uint64_t request, std::uint64_t x, std::uint64_t y, bool right, bool alt) noexcept
{
	// The tactical view, or the strategic map the client's INIT shell draws (S1).
	const bool strategicMap = GetCurrentScreen() == INIT_SCREEN &&
		(GetFullEngineCoopClientMapPlot() != nullptr || CoopClientStockScreenOpen());
	if (x >= static_cast<std::uint64_t>(SCREEN_WIDTH) || y >= static_cast<std::uint64_t>(SCREEN_HEIGHT) ||
		(GetCurrentScreen() != GAME_SCREEN && !strategicMap))
	{
		ReplyError(request, "CLICK needs a point on the screen while the tactical view or the strategic map is shown");
		return;
	}
	gusMouseXPos = static_cast<INT16>(x);
	gusMouseYPos = static_cast<INT16>(y);
	const auto before = GetInputQueueStatistics();
	const UINT32 position = (static_cast<UINT32>(y) << 16) | static_cast<UINT32>(x);
	const UINT16 held = gfAltState;
	if (alt) gfAltState = ALT_DOWN;
	QueueEvent(right ? RIGHT_BUTTON_DOWN : LEFT_BUTTON_DOWN, 0, position);
	QueueEvent(right ? RIGHT_BUTTON_UP : LEFT_BUTTON_UP, 0, position);
	gfAltState = held;
	const auto after = GetInputQueueStatistics();
	const bool queued = after.accepted - before.accepted >= 2 && after.dropped == before.dropped;
	std::printf("%s{\"request\":%llu,\"kind\":\"click\",\"queued\":%s,\"button\":\"%s\",\"at\":[%d,%d]}",
		ReplyPrefix, static_cast<unsigned long long>(request), queued ? "true" : "false", right ? "right" : "left",
		static_cast<int>(x), static_cast<int>(y));
	FlushReply();
}

// WHEEL x y UP|DOWN [ALT]: the pointer moved to (x, y) and one mouse-wheel
// step queued there for the tactical Screen, with Alt held when asked.
void ReplyWheel(std::uint64_t request, std::uint64_t x, std::uint64_t y, bool up, bool alt) noexcept
{
	// The tactical view, or the strategic map the client's INIT shell draws (S3d).
	const bool strategicMap = GetCurrentScreen() == INIT_SCREEN && GetFullEngineCoopClientMapPlot() != nullptr;
	if (x >= static_cast<std::uint64_t>(SCREEN_WIDTH) || y >= static_cast<std::uint64_t>(SCREEN_HEIGHT) ||
		(GetCurrentScreen() != GAME_SCREEN && !strategicMap))
	{
		ReplyError(request, "WHEEL needs a point on the screen while the tactical view or the strategic map is shown");
		return;
	}
	gusMouseXPos = static_cast<INT16>(x);
	gusMouseYPos = static_cast<INT16>(y);
	const auto before = GetInputQueueStatistics();
	const UINT16 held = gfAltState;
	if (alt) gfAltState = ALT_DOWN;
	QueueEvent(up ? MOUSE_WHEEL_UP : MOUSE_WHEEL_DOWN, 0, (static_cast<UINT32>(y) << 16) | static_cast<UINT32>(x));
	gfAltState = held;
	const auto after = GetInputQueueStatistics();
	const bool queued = after.accepted - before.accepted >= 1 && after.dropped == before.dropped;
	std::printf("%s{\"request\":%llu,\"kind\":\"wheel\",\"queued\":%s,\"up\":%s,\"alt\":%s}", ReplyPrefix,
		static_cast<unsigned long long>(request), queued ? "true" : "false", up ? "true" : "false", alt ? "true" : "false");
	FlushReply();
}

// TURN_UI: whose turn stock's bar at the top names, and the panel's button that ends it.
// The numbers are the ones of the tests: 0 no bar, 1 the players, 2 another team, 3 an
// interrupt of this player, 4 of another player, 5 the server works something out.
void ReplyTurnUi(std::uint64_t request) noexcept
{
	CoopClientPanelButton done;
	if (GetCurrentScreen() != GAME_SCREEN || !CoopClientStockPanelsShown() ||
		!CoopClientStockPanelButton(TacticalPanelAction::EndTurn, done))
	{
		std::printf("%s{\"request\":%llu,\"kind\":\"turn_ui\",\"ready\":false}",
			ReplyPrefix, static_cast<unsigned long long>(request));
		FlushReply();
		return;
	}
	const CoopClientPanelTurn turn = CoopClientStockPanelsTurn();
	unsigned state = 0;
	switch (turn.bar)
	{
		case CoopClientTurnBar::None: break;
		case CoopClientTurnBar::Players: state = 1; break;
		case CoopClientTurnBar::Others: state = 2; break;
		case CoopClientTurnBar::Interrupt: state = 3; break;
		case CoopClientTurnBar::TeamInterrupt: state = 4; break;
		case CoopClientTurnBar::Keep: state = 5; break;
	}
	std::printf("%s{\"request\":%llu,\"kind\":\"turn_ui\",\"ready\":true,\"state\":%u,"
		"\"active_team\":%u,\"end_turn\":%s,\"button\":[%d,%d,%d,%d]}",
		ReplyPrefix, static_cast<unsigned long long>(request), state, static_cast<unsigned>(turn.team),
		state != 0 && done.enabled ? "true" : "false", int(done.left), int(done.top), int(done.right), int(done.bottom));
	FlushReply();
}

// STOCK_PANEL: whether stock's own panel is on the screen, which one, from where down it
// reaches, and the place of the radar in it, which the client draws itself.
void ReplyStockPanel(std::uint64_t request) noexcept
{
	const bool shown = GetCurrentScreen() == GAME_SCREEN && CoopClientStockPanelsShown();
	const bool merc = shown && CoopClientMercPanelShown();
	std::printf("%s{\"request\":%llu,\"kind\":\"stock_panel\",\"shown\":%s,\"merc\":%s,\"top\":%d,\"size\":[%d,%d],"
		"\"radar\":[%d,%d,%d,%d]}", ReplyPrefix, static_cast<unsigned long long>(request), shown ? "true" : "false",
		merc ? "true" : "false", int(gsVIEWPORT_WINDOW_END_Y), int(SCREEN_WIDTH), int(SCREEN_HEIGHT),
		int(merc ? RADAR_WINDOW_SM_X : RADAR_WINDOW_TM_X), int(merc ? RADAR_WINDOW_SM_Y : RADAR_WINDOW_TM_Y),
		int(RADAR_WINDOW_WIDTH), int(RADAR_WINDOW_HEIGHT));
	FlushReply();
}

// SHOP: stock's shop screen as it stands on this client: the goods of the first page, both
// offers and the customer's pockets with where to click them, what hangs on the mouse, and
// the box that asks something. Boxes include both corners, as stock's mouse regions do.
void PrintRegion(const MOUSE_REGION& region) noexcept
{
	std::printf("[%d,%d,%d,%d]", int(region.RegionTopLeftX), int(region.RegionTopLeftY), int(region.RegionBottomRightX),
		int(region.RegionBottomRightY));
}
void PrintShopButton(const char* name, UINT32 button) noexcept
{
	std::printf(",\"%s\":", name);
	if (button < MAX_BUTTONS && ButtonList[button]) PrintRegion(ButtonList[button]->Area);
	else std::fputs("null", stdout);
}
// How many boxes there are depends on the size of the screen.
void PrintShopSlots(const char* name, const INVENTORY_IN_SLOT* slots, std::size_t count, const MOUSE_REGION* regions) noexcept
{
	std::printf(",\"%s\":[", name);
	bool first = true;
	for (std::size_t slot = 0; slot < count && (regions[slot].uiFlags & MSYS_REGION_EXISTS); ++slot)
	{
		if (!slots[slot].fActive || slots[slot].sItemIndex <= 0) continue;
		std::printf("%s{\"slot\":%zu,\"item\":%d,\"count\":%d,\"price\":%u,\"box\":", first ? "" : ",", slot, int(slots[slot].sItemIndex),
			int(slots[slot].ItemObject.ubNumberOfObjects), unsigned(slots[slot].uiItemPrice));
		PrintRegion(regions[slot]);
		std::printf("}");
		first = false;
	}
	std::fputs("]", stdout);
}
void ReplyShop(std::uint64_t request) noexcept
{
	constexpr std::size_t MostBoxes = 500; // SKI_NUM_TRADING_INV_SLOTS
	const CoopClientShopView shop = CaptureCoopClientShop();
	const TacticalActor* const customer = ResolveJa2TacticalEntity(CoopClientShopCustomer());
	std::printf("%s{\"request\":%llu,\"kind\":\"shop\",\"shop\":%u,\"shown\":%s,\"asks\":%s,\"held\":%u,\"waiting\":%zu",
		ReplyPrefix, static_cast<unsigned long long>(request), unsigned(shop.shop), shop.shown ? "true" : "false",
		shop.box ? "true" : "false", unsigned(shop.held), shop.waiting);
	if (shop.shown && customer)
	{
		const TacticalEntityId merc = CoopClientShopCustomer();
		std::printf(",\"customer\":[%u,%u],\"money\":%d", unsigned(merc.slot), unsigned(merc.incarnation),
			gpShopScreenHost && gpShopScreenHost->money ? int(gpShopScreenHost->money(FALSE)) : -1);
		PrintShopSlots("goods", gpTempDealersInventory.data(), (std::min)(gpTempDealersInventory.size(), MostBoxes),
			gDealersInventoryMouseRegions);
		PrintShopSlots("dealers_offer", ArmsDealerOfferArea, MostBoxes, gDealersOfferSlotsMouseRegions);
		PrintShopSlots("players_offer", PlayersOfferArea, MostBoxes, gPlayersOfferSlotsMouseRegions);
		std::printf(",\"pockets\":[");
		bool first = true;
		for (std::size_t slot = 0; slot < customer->inventory().size(); ++slot)
		{
			const OBJECTTYPE& object = customer->inventory()[slot];
			if (!object.exists() || !(gSMInvRegion[slot].uiFlags & MSYS_REGION_EXISTS)) continue;
			std::printf("%s{\"slot\":%zu,\"item\":%u,\"count\":%u,\"box\":", first ? "" : ",", slot, unsigned(object.usItem),
				unsigned(object.ubNumberOfObjects));
			PrintRegion(gSMInvRegion[slot]);
			std::printf("}");
			first = false;
		}
		std::fputs("]", stdout);
		PrintShopButton("transaction", guiSKI_TransactionButton);
		PrintShopButton("done", guiSKI_DoneButton);
		if (shop.box)
		{
			const bool choice = gMsgBox.usFlags & MSG_BOX_FLAG_YESNO;
			PrintShopButton(choice ? "yes" : "ok", choice ? gMsgBox.uiYESButton : gMsgBox.uiOKButton);
			if (choice) PrintShopButton("no", gMsgBox.uiNOButton);
		}
	}
	std::printf("}");
	FlushReply();
}

// MESSAGES: the server's stock message lines this client received (oldest
// first: sequence, stock colour, priority and UTF-16 text units), the
// sequences its tactical view shows now, and stock's UI message.
void ReplyMessages(std::uint64_t request) noexcept
{
	const CoopSession::CoopMessageHistory* history = GetFullEngineCoopClientRuntime().messageHistory();
	FullEngineCoopClientMessageView visible;
	const bool shown = GetCurrentScreen() == GAME_SCREEN && CaptureFullEngineCoopClientPresentationMessages(visible);
	std::printf("%s{\"request\":%llu,\"kind\":\"messages\",\"session\":%llu,\"last\":%llu,\"missed\":%llu,"
		"\"history\":[", ReplyPrefix, static_cast<unsigned long long>(request),
		static_cast<unsigned long long>(history ? history->sessionEpoch() : 0),
		static_cast<unsigned long long>(history ? history->lastSequence() : 0),
		static_cast<unsigned long long>(history ? history->missed() : 0));
	for (std::size_t index = 0; history && index < history->size(); ++index)
	{
		const CoopSession::CoopMessageHistoryEntry& entry = history->at(index);
		std::printf("%s{\"seq\":%llu,\"color\":%u,\"priority\":%u,\"text\":[", index ? "," : "",
			static_cast<unsigned long long>(entry.sequence), unsigned(entry.line.color), unsigned(entry.line.priority));
		for (std::size_t unit = 0; unit < entry.line.length; ++unit)
			std::printf("%s%u", unit ? "," : "", unsigned(entry.line.text[unit]));
		std::printf("]}");
	}
	std::printf("],\"shown\":%s,\"visible\":[", shown ? "true" : "false");
	for (std::size_t index = 0; shown && index < visible.count; ++index)
		std::printf("%s%llu", index ? "," : "", static_cast<unsigned long long>(visible.sequences[index]));
	// The drawn lines themselves, the client's own (sequence 0) included.
	std::printf("],\"lines\":[");
	for (std::size_t index = 0; shown && index < visible.count; ++index)
	{
		const CoopSession::CoopMessageLine& line = visible.lines[index];
		std::printf("%s{\"seq\":%llu,\"color\":%u,\"priority\":%u,\"text\":[", index ? "," : "",
			static_cast<unsigned long long>(visible.sequences[index]), unsigned(line.color), unsigned(line.priority));
		for (std::size_t unit = 0; unit < line.length; ++unit)
			std::printf("%s%u", unit ? "," : "", unsigned(line.text[unit]));
		std::printf("]}");
	}
	// Stock's centred UI message as the last frame drew it: map-edge refusals
	// and, since slice 8 part 5, the refusals a player can act on.
	FullEngineCoopClientUiMessageView message;
	CaptureFullEngineCoopClientUiMessage(message);
	std::printf("],\"ui_message\":{\"shown\":%s,\"box\":[%d,%d,%d,%d],\"text\":\"",
		message.shown ? "true" : "false", int(message.box[0]), int(message.box[1]), int(message.box[2]),
		int(message.box[3]));
	for (const char character : message.text)
	{
		if (character == '\0') break;
		if (character == '"' || character == '\\') std::printf("\\%c", character);
		else if (character >= 32 && character < 127) std::printf("%c", character);
	}
	std::printf("\"}}");
	FlushReply();
}

// HOVER: the label the tactical view drew over the actor under the mouse
// (actor, UTF-16 name units, life and its maximum, hostile, body box).
// Whether this client can show a map at all: the installed file, parsed and
// built the way a battle builds it, without a server loading it first. Only
// while no sector is on the screen.
void ReplyMapCheck(std::uint64_t request, std::string_view key) noexcept
{
	if (GetCurrentScreen() == GAME_SCREEN)
	{
		ReplyError(request, "MAPCHECK needs a client with no sector on its screen");
		return;
	}
	std::array<char, 80> name{}, path{};
	TacticalSectorSnapshot sector{1, 1, 0, true, {}};
	if (key.size() >= name.size())
	{
		ReplyError(request, "MAPCHECK was given no map file's name");
		return;
	}
	std::memcpy(name.data(), key.data(), key.size());
	if (!AssignTacticalMapAssetKey(sector.mapAssetKey, name.data(), name.size()))
	{
		ReplyError(request, "MAPCHECK was given no map file's name");
		return;
	}
	std::snprintf(path.data(), path.size(), "MAPS\\%s", name.data());
	std::array<std::uint8_t, FullEngineCoopClientSizedMapHeaderBytes> bytes{};
	UINT32 received = 0;
	bool read = false;
	if (const HWFILE file = FileOpen(path.data(), FILE_ACCESS_READ))
	{
		read = FileRead(file, bytes.data(), bytes.size(), &received) && received == bytes.size();
		FileClose(file);
	}
	if (!read)
	{
		std::printf("%s{\"request\":%llu,\"kind\":\"map_check\",\"exists\":false}", ReplyPrefix,
			static_cast<unsigned long long>(request));
		FlushReply();
		return;
	}
	FullEngineCoopClientPresentationMapHeader header;
	(void)InspectFullEngineCoopClientPresentationMapHeader(bytes.data(), bytes.size(), header);
	FullEngineCoopClientPresentationMapPlan plan;
	const auto parsed = ReadFullEngineCoopClientPresentationMapAsset(sector, header.dimensions, plan);
	const char* built = "not tried";
	std::uint32_t leftOut = 0;
	if (parsed == FullEngineCoopClientPresentationMapPlanResult::Success)
	{
		FullEngineCoopClientPresentationStaticGeometry geometry;
		built = FullEngineCoopClientPresentationStaticGeometryResultName(geometry.load(plan, {}));
		leftOut = geometry.structuresLeftOut();
	}
	std::printf("%s{\"request\":%llu,\"kind\":\"map_check\",\"exists\":true,\"rows\":%u,\"columns\":%u,"
		"\"tileset\":%d,\"parsed\":\"%s\",\"built\":\"%s\",\"left_out\":%u}", ReplyPrefix, static_cast<unsigned long long>(request),
		unsigned(header.dimensions.rows), unsigned(header.dimensions.columns), int(plan.tilesetId()),
		FullEngineCoopClientPresentationMapPlanResultName(parsed), built, unsigned(leftOut));
	FlushReply();
}

void ReplyHover(std::uint64_t request) noexcept
{
	FullEngineCoopClientHoverLabel hover;
	const bool ready = GetCurrentScreen() == GAME_SCREEN && CaptureFullEngineCoopClientPresentationHover(hover);
	std::printf("%s{\"request\":%llu,\"kind\":\"hover\",\"ready\":%s", ReplyPrefix,
		static_cast<unsigned long long>(request), ready ? "true" : "false");
	if (ready && hover.actor.valid())
	{
		std::printf(",\"actor\":[%u,%u],\"hostile\":%s,\"life\":%d,\"max\":%d,\"box\":[%d,%d,%d,%d],\"name\":[",
			unsigned(hover.actor.slot), unsigned(hover.actor.incarnation), hover.hostile ? "true" : "false",
			int(hover.life), int(hover.maximumLife), hover.body.left, hover.body.top, hover.body.right,
			hover.body.bottom);
		for (std::size_t unit = 0; unit < hover.nameLength && unit < hover.name.size(); ++unit)
			std::printf("%s%u", unit ? "," : "", unsigned(hover.name[unit]));
		std::printf("]");
	}
	else std::printf(",\"actor\":null");
	std::printf("}");
	FlushReply();
}

// AIM_PREVIEW: the Screen's aim (shooter, target, aim) and the authority's
// numbers its feedback holds for exactly that shot (10.8). The cursor shows
// them (CURSOR's "decoration", slice 8).
void ReplyAimPreview(std::uint64_t request) noexcept
{
	FullEngineCoopClientPresentationView presentation;
	FullEngineCoopClientPresentationControlFeedbackInput feedback;
	const bool ready = GetCurrentScreen() == GAME_SCREEN &&
		GetFullEngineCoopClientRuntime().presentationView(presentation) &&
		CaptureFullEngineCoopClientPresentationControlFeedback(presentation.state.worldGeneration,
			presentation.assignedActors.data(), presentation.assignedActorCount, feedback);
	const bool aiming = ready && feedback.mode == FullEngineCoopClientPresentationControlMode::Attack &&
		feedback.attackTarget.valid();
	std::printf("%s{\"request\":%llu,\"kind\":\"aim_preview\",\"aiming\":%s", ReplyPrefix,
		static_cast<unsigned long long>(request), aiming ? "true" : "false");
	if (aiming)
	{
		const FullEngineCoopClientPresentationShotPreview& preview = feedback.shotPreview;
		std::printf(",\"shooter\":[%u,%u],\"target\":[%u,%u],\"aim\":%u,\"preview\":{\"ready\":%s,"
			"\"possible\":%s,\"chance\":%u,\"max_aim\":%u,\"ap\":%d,\"available\":%d,"
			"\"rounds\":%u,\"more\":%u,\"last\":%s,\"fewer\":%u,\"loaded\":%u,\"chances\":[",
			unsigned(feedback.selectedActor.slot), unsigned(feedback.selectedActor.incarnation),
			unsigned(feedback.attackTarget.slot), unsigned(feedback.attackTarget.incarnation),
			unsigned(feedback.attackAimTime), preview.ready ? "true" : "false", preview.possible ? "true" : "false",
			unsigned(preview.chance), unsigned(preview.maximumAim), int(preview.actionPoints),
			int(preview.availablePoints), unsigned(preview.rounds), unsigned(preview.moreRounds),
			preview.moreIsLast ? "true" : "false", unsigned(preview.fewerRounds), unsigned(preview.loadedRounds));
		for (std::size_t bar = 0; bar < preview.chanceCount && bar < preview.chances.size(); ++bar)
			std::printf("%s%u", bar == 0 ? "" : ",", unsigned(preview.chances[bar]));
		std::printf("]}");
	}
	std::printf("}");
	FlushReply();
}

// CHANCE shooter target aim: ask the server for that shot's chance and cost, as
// the aim cursor does when a player points at the target. CHANCE_ANSWER returns
// the answer to the latest question once it has come.
std::uint64_t chanceAsked = 0;

void ReplyChance(std::uint64_t request, TacticalEntityId shooter, TacticalEntityId target, std::uint8_t aim) noexcept
{
	FullEngineCoopClientRuntime& runtime = GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView presentation;
	CoopSession::CoopTacticalPreviewRequest question, pending;
	CoopSession::CoopTacticalPreviewResult answered;
	chanceAsked = 0;
	if (runtime.presentationView(presentation))
	{
		question.worldGeneration = presentation.state.worldGeneration;
		question.shooter = shooter;
		question.target = target;
		question.aim = aim;
		if (runtime.requestTacticalPreview(question) == CoopSession::FullEngineCoopClientResult::Success &&
			runtime.tacticalPreview(answered, pending))
			chanceAsked = pending.requestId;
	}
	std::printf("%s{\"request\":%llu,\"kind\":\"chance\",\"asked\":%s}", ReplyPrefix,
		static_cast<unsigned long long>(request), chanceAsked ? "true" : "false");
	FlushReply();
}

void ReplyChanceAnswer(std::uint64_t request) noexcept
{
	CoopSession::CoopTacticalPreviewRequest pending;
	CoopSession::CoopTacticalPreviewResult answered;
	const bool ready = chanceAsked && GetFullEngineCoopClientRuntime().tacticalPreview(answered, pending) &&
		answered.request.requestId == chanceAsked;
	std::printf("%s{\"request\":%llu,\"kind\":\"chance_answer\",\"ready\":%s,\"outcome\":%u,\"computed\":%s,"
		"\"chance\":%u,\"max_aim\":%u,\"ap\":%d,\"available\":%d}", ReplyPrefix,
		static_cast<unsigned long long>(request), ready ? "true" : "false", ready ? unsigned(answered.outcome) : 0,
		ready && answered.computed ? "true" : "false", ready ? unsigned(answered.chance) : 0,
		ready ? unsigned(answered.maximumAim) : 0, ready ? int(answered.actionPoints) : 0,
		ready ? int(answered.availablePoints) : 0);
	FlushReply();
}

// PORTRAIT_POINT slot inc: the centre of that actor's face in the TEAM panel's
// current page, where a player clicks or right-clicks his portrait (11.10).
void ReplyPortraitPoint(std::uint64_t request, TacticalEntityId actor) noexcept
{
	std::int32_t x = 0, y = 0;
	const bool found = GetCurrentScreen() == GAME_SCREEN &&
		CoopClientStockPanelMercPoint(actor, x, y);
	std::printf("%s{\"request\":%llu,\"kind\":\"portrait_point\",\"found\":%s", ReplyPrefix,
		static_cast<unsigned long long>(request), found ? "true" : "false");
	if (found) std::printf(",\"point\":[%d,%d]", int(x), int(y));
	std::printf("}");
	FlushReply();
}

// MOVE_PREVIEW: the move cursor's preview (10.10): the authority's price its
// feedback holds for a move of the selected merc to the tile under the mouse,
// and whether the move is armed (11.20). The cursor shows the price (CURSOR's
// "decoration", slice 8).
void ReplyMovePreview(std::uint64_t request) noexcept
{
	FullEngineCoopClientPresentationView presentation;
	FullEngineCoopClientPresentationControlFeedbackInput feedback;
	const bool ready = GetCurrentScreen() == GAME_SCREEN &&
		GetFullEngineCoopClientRuntime().presentationView(presentation) &&
		CaptureFullEngineCoopClientPresentationControlFeedback(presentation.state.worldGeneration,
			presentation.assignedActors.data(), presentation.assignedActorCount, feedback);
	const bool moving = ready && feedback.mode == FullEngineCoopClientPresentationControlMode::None &&
		feedback.movePreview.ready;
	std::printf("%s{\"request\":%llu,\"kind\":\"move_preview\",\"moving\":%s", ReplyPrefix,
		static_cast<unsigned long long>(request), moving ? "true" : "false");
	if (moving)
	{
		const FullEngineCoopClientPresentationMovePreview& preview = feedback.movePreview;
		std::printf(",\"mover\":[%u,%u],\"preview\":{\"possible\":%s,\"grid\":%d,\"ap\":%d,\"available\":%d,"
			"\"armed\":%s}",
			unsigned(feedback.selectedActor.slot), unsigned(feedback.selectedActor.incarnation),
			preview.possible ? "true" : "false", int(preview.grid), int(preview.actionPoints),
			int(preview.availablePoints), preview.armed ? "true" : "false");
	}
	std::printf("}");
	FlushReply();
}

// GRID_POINT grid: a screen point on the map view that a click resolves to
// this tile and that no drawn body covers (the centre of all such points,
// scanned every 4 pixels), as a player points at the tile beside a soldier
// standing on it; found false when no such point is on the view.
// A screen point that a click resolves to `grid` and no drawn body covers
// (the sampled point nearest the centre of all such points), optionally kept
// off the open inventory panel; `samples` counts the qualifying points.
bool FindUncoveredGridPoint(std::uint64_t grid, bool offInventoryPanel, std::array<std::int32_t, 2>& output,
	std::int64_t& samples) noexcept
{
	std::int64_t sumX = 0, sumY = 0, count = 0;
	std::vector<std::array<std::int32_t, 2>> points;
	std::vector<FullEngineCoopClientActorScreenBox> bodies;
	FullEngineCoopClientPresentationView presentation;
	if (GetCurrentScreen() == GAME_SCREEN && GetFullEngineCoopClientRuntime().presentationView(presentation) &&
		presentation.snapshot != nullptr)
		for (const TacticalActorSnapshot& actor : presentation.snapshot->actors())
		{
			FullEngineCoopClientActorScreenBox body;
			std::array<std::uint16_t, TacticalActorDisplayNameCodeUnits> name{};
			if (ProjectFullEngineCoopClientPresentationActor(actor.id, body, name)) bodies.push_back(body);
		}
	// A closed door is clicked on its picture, wherever that lies.
	const STRUCTURE* const door = IsWorldPreparedForStaticPresentation() && grid <= static_cast<std::uint64_t>(INT32_MAX) &&
		!TileIsOutOfBounds(static_cast<INT32>(grid)) ? FindStructure(static_cast<INT32>(grid), STRUCTURE_ANYDOOR) : nullptr;
	const bool closedDoor = door != nullptr && (door->fFlags & STRUCTURE_OPEN) == 0;
	if (GetCurrentScreen() == GAME_SCREEN && grid <= static_cast<std::uint64_t>(INT32_MAX))
		for (std::int32_t y = 0; y < gsVIEWPORT_WINDOW_END_Y; y += 4)
			for (std::int32_t x = 0; x < SCREEN_WIDTH; x += 4)
			{
				bool covered = false;
				for (const FullEngineCoopClientActorScreenBox& body : bodies)
					covered = covered || body.contains(x, y);
				FullEngineCoopClientPresentationClick click;
				if (!covered && ResolveFullEngineCoopClientPresentationClick(x, y, click) &&
					click.kind == FullEngineCoopClientPresentationClickKind::WorldGrid &&
					(closedDoor ? FullEngineCoopClientDoorPictureAt(static_cast<std::int32_t>(grid), x, y) >= 0
						: click.grid == static_cast<std::int32_t>(grid)))
				{
					FullEngineCoopClientPresentationInventoryClick panel;
					if (offInventoryPanel && ResolveFullEngineCoopClientPresentationInventoryClick(x, y, panel) &&
						panel.consumed)
						continue;
					sumX += x;
					sumY += y;
					++count;
					points.push_back({x, y});
				}
			}
	// The sampled point nearest the centre: the centre itself may lie under a
	// body when the uncovered part of the tile surrounds it.
	std::array<std::int32_t, 2> best{};
	std::int64_t bestDistance = -1;
	for (const auto& point : points)
	{
		const std::int64_t dx = point[0] - (count ? sumX / count : 0);
		const std::int64_t dy = point[1] - (count ? sumY / count : 0);
		if (bestDistance < 0 || dx * dx + dy * dy < bestDistance)
		{
			bestDistance = dx * dx + dy * dy;
			best = point;
		}
	}
	output = best;
	samples = count;
	return count != 0;
}

// DOOR_MENU: stock's locked-door menu as the tactical view shows it now: its
// door and each row's HANDLE_DOOR_* action (0 = Cancel) and rectangle.
void ReplyDoorMenu(std::uint64_t request) noexcept
{
	FullEngineCoopClientDoorMenuView menu;
	FullEngineCoopClientDoorMenuGeometry geometry;
	const bool open = GetCurrentScreen() == GAME_SCREEN && CaptureFullEngineCoopClientPresentationDoorMenu(menu) &&
		BuildFullEngineCoopClientDoorMenuGeometry(menu, geometry);
	std::printf("%s{\"request\":%llu,\"kind\":\"door_menu\",\"open\":%s", ReplyPrefix,
		static_cast<unsigned long long>(request), open ? "true" : "false");
	if (open)
	{
		std::printf(",\"door\":%d,\"availability_known\":%s,\"rows\":[", menu.doorGrid,
			menu.availabilityKnown ? "true" : "false");
		for (std::size_t row = 0; row < FullEngineCoopClientDoorMenuRows; ++row)
		{
			const FullEngineCoopClientDoorMenuRect& rect = geometry.rows[row];
			std::printf("%s[%u,%d,%d,%d,%d,%u,%u]", row ? "," : "", unsigned(FullEngineCoopClientDoorMenuActions[row]),
				rect.left, rect.top, rect.right, rect.bottom, unsigned(menu.labelLengths[row]),
				menu.disabled[row] ? 1u : 0u);
		}
		std::printf("]");
	}
	std::printf("}");
	FlushReply();
}

// DAMAGE_UI: the damage numbers the tactical view floats now (actor, the
// life lost while the number shows, where its text starts).
void ReplyDamageUi(std::uint64_t request) noexcept
{
	FullEngineCoopClientPassiveDamageNumbers damage;
	const bool ready = GetCurrentScreen() == GAME_SCREEN && CaptureFullEngineCoopClientPresentationDamage(damage);
	std::printf("%s{\"request\":%llu,\"kind\":\"damage_ui\",\"ready\":%s,\"numbers\":[", ReplyPrefix,
		static_cast<unsigned long long>(request), ready ? "true" : "false");
	for (std::size_t index = 0; ready && index < damage.count && index < damage.numbers.size(); ++index)
	{
		const FullEngineCoopClientPassiveDamageNumber& number = damage.numbers[index];
		std::printf("%s{\"actor\":[%u,%u],\"damage\":%d,\"at\":[%d,%d]}", index ? "," : "",
			unsigned(number.actor.slot), unsigned(number.actor.incarnation), int(number.damage), number.x, number.y);
	}
	std::printf("]}");
	FlushReply();
}

// ACTOR_SCREEN slot inc: where one drawn actor's body is on screen now, the
// tile a click at the feet means (-1 for none) and its display name (UTF-16
// units), from the same projection the label uses.
void ReplyActorScreen(std::uint64_t request, TacticalEntityId actor) noexcept
{
	FullEngineCoopClientActorScreenBox body;
	std::array<std::uint16_t, TacticalActorDisplayNameCodeUnits> name{};
	const bool found = GetCurrentScreen() == GAME_SCREEN &&
		ProjectFullEngineCoopClientPresentationActor(actor, body, name);
	std::printf("%s{\"request\":%llu,\"kind\":\"actor_screen\",\"found\":%s", ReplyPrefix,
		static_cast<unsigned long long>(request), found ? "true" : "false");
	if (found)
	{
		// The tile a click at the actor's feet means (-1: none).
		FullEngineCoopClientPresentationClick click;
		const bool onMap = ResolveFullEngineCoopClientPresentationClick(body.footX, body.footY, click) &&
			click.kind == FullEngineCoopClientPresentationClickKind::WorldGrid;
		std::printf(",\"box\":[%d,%d,%d,%d],\"foot\":[%d,%d],\"tile\":%d,\"name\":[", body.left, body.top, body.right,
			body.bottom, body.footX, body.footY, onMap ? int(click.grid) : -1);
		bool first = true;
		for (const std::uint16_t unit : name)
		{
			if (!unit) break;
			std::printf("%s%u", first ? "" : ",", unsigned(unit));
			first = false;
		}
		std::printf("]");
	}
	std::printf("}");
	FlushReply();
}

// END_TURN_CLICK: one physical left click on the panel's button that ends the turn
// (only while stock has it enabled), queued like a player's click.
void ReplyEndTurnClick(std::uint64_t request) noexcept
{
	CoopClientPanelButton done;
	if (GetCurrentScreen() != GAME_SCREEN || !CoopClientStockPanelsShown() ||
		CoopClientStockPanelsTurn().bar == CoopClientTurnBar::None ||
		!CoopClientStockPanelButton(TacticalPanelAction::EndTurn, done) || !done.enabled)
	{
		ReplyError(request, "stock's panel offers no button that ends the turn");
		return;
	}
	const std::int32_t x = (done.left + done.right) / 2;
	const std::int32_t y = (done.top + done.bottom) / 2;
	std::uint64_t accepted = 0;
	const bool queued = QueueInventoryUiPair(true,
		(static_cast<UINT32>(y) << 16) | static_cast<UINT32>(x), accepted);
	std::printf("%s{\"request\":%llu,\"kind\":\"end_turn_click\",\"queued\":%s,\"x\":%d,\"y\":%d}",
		ReplyPrefix, static_cast<unsigned long long>(request), queued ? "true" : "false", x, y);
	FlushReply();
}

void ReplyLootUi(std::uint64_t request) noexcept
{
	FullEngineCoopClientPresentationLootModel model;
	const bool ready = CaptureFullEngineCoopClientPresentationLoot(model);
	if (!ready)
	{
		std::printf("%s{\"request\":%llu,\"kind\":\"loot_ui\",\"ready\":false}",
			ReplyPrefix, static_cast<unsigned long long>(request));
		FlushReply();
		return;
	}
	const auto& context = model.context;
	std::printf("%s{\"request\":%llu,\"kind\":\"loot_ui\",\"ready\":true,"
		"\"actor\":[%u,%u],\"session\":%llu,\"world\":%llu,\"baseline\":%llu,"
		"\"inventory_revision\":%llu,\"origin_grid\":%d,\"origin_level\":%d,"
		"\"viewport\":[%d,%d,%d,%d],\"available\":%zu,\"count\":%zu,"
		"\"truncated\":%s,\"hovered\":%d,\"markers\":[",
		ReplyPrefix, static_cast<unsigned long long>(request),
		static_cast<unsigned>(context.actor.slot), static_cast<unsigned>(context.actor.incarnation),
		static_cast<unsigned long long>(context.sessionEpoch),
		static_cast<unsigned long long>(context.worldGeneration),
		static_cast<unsigned long long>(context.baselineId),
		static_cast<unsigned long long>(context.inventoryRevision),
		context.originGrid, static_cast<int>(context.originLevel),
		model.viewport.left, model.viewport.top, model.viewport.right, model.viewport.bottom,
		model.availableCount, model.count, model.truncated ? "true" : "false", model.hovered);
	for (std::size_t index = 0; index < model.count; ++index)
	{
		const auto& marker = model.markers[index];
		// The ground tile under the marker: another one when it floats on furniture.
		FullEngineCoopClientPresentationClick under;
		const std::int32_t floor = ResolveFullEngineCoopClientPresentationClick(marker.x, marker.y, under) ? under.grid : -1;
		std::printf("%s{\"grid\":%d,\"level\":%d,\"medical\":%s,\"x\":%d,\"y\":%d,\"in_reach\":%s,\"floor\":%d,"
			"\"picture\":[",
			index ? "," : "", marker.grid, static_cast<int>(marker.level),
			marker.hasMedicalKit ? "true" : "false", marker.x, marker.y, marker.inReach ? "true" : "false", floor);
		// Points on the furniture's picture, off every marker and over another tile.
		unsigned points = 0;
		for (std::int32_t dy = -40; dy <= 40; dy += 5)
			for (std::int32_t dx = -40; dx <= 40 && points < 24; dx += 5)
			{
				const std::int32_t x = marker.x + dx, y = marker.y + dy;
				if (FullEngineCoopClientFurniturePictureAt(marker.grid, x, y) &&
					ResolveFullEngineCoopClientPresentationClick(x, y, under) && !under.hasLoot && under.grid != marker.grid &&
					under.kind == FullEngineCoopClientPresentationClickKind::WorldGrid)
					std::printf("%s[%d,%d]", points++ ? "," : "", x, y);
			}
		std::printf("]}");
	}
	std::fputs("]}", stdout);
	FlushReply();
}

// The crate, locker or cupboard on this tile as the client draws it: open or
// not, which picture, and points on it over another ground tile (of a door: any off the people).
void ReplyPicture(std::uint64_t request, std::int32_t grid) noexcept
{
	const STRUCTURE* const box = IsWorldPreparedForStaticPresentation() && !TileIsOutOfBounds(grid) ?
		FindStructure(grid, STRUCTURE_OPENABLE | STRUCTURE_ANYDOOR) : nullptr;
	const LEVELNODE* const node = box ? FindLevelNodeBasedOnStructure(grid, const_cast<STRUCTURE*>(box)) : nullptr;
	std::printf("%s{\"request\":%llu,\"kind\":\"picture\",\"found\":%s,\"open\":%s,\"image\":%d,\"points\":[", ReplyPrefix,
		static_cast<unsigned long long>(request), node ? "true" : "false",
		box && (box->fFlags & STRUCTURE_OPEN) != 0 ? "true" : "false", node ? static_cast<int>(node->usIndex) : -1);
	const bool door = box && (box->fFlags & STRUCTURE_ANYDOOR) != 0;
	std::vector<FullEngineCoopClientActorScreenBox> bodies;
	FullEngineCoopClientPresentationView presentation;
	if (door && GetFullEngineCoopClientRuntime().presentationView(presentation) && presentation.snapshot != nullptr)
		for (const TacticalActorSnapshot& actor : presentation.snapshot->actors())
		{
			FullEngineCoopClientActorScreenBox body;
			std::array<std::uint16_t, TacticalActorDisplayNameCodeUnits> name{};
			if (ProjectFullEngineCoopClientPresentationActor(actor.id, body, name)) bodies.push_back(body);
		}
	const auto uncovered = [&](std::int32_t x, std::int32_t y) {
		return std::none_of(bodies.begin(), bodies.end(), [&](const auto& body) { return body.contains(x, y); }); };
	unsigned points = 0;
	FullEngineCoopClientPresentationClick under;
	for (std::int32_t y = gsVIEWPORT_WINDOW_START_Y; node && y < gsVIEWPORT_WINDOW_END_Y && points < 24; y += 5)
		for (std::int32_t x = gsVIEWPORT_START_X; x < gsVIEWPORT_END_X && points < 24; x += 5)
			if ((door ? FullEngineCoopClientDoorPictureAt(grid, x, y) >= 0 && uncovered(x, y) :
					FullEngineCoopClientFurniturePictureAt(grid, x, y)) &&
				ResolveFullEngineCoopClientPresentationClick(x, y, under) && !under.hasLoot && (door || under.grid != grid) &&
				under.kind == FullEngineCoopClientPresentationClickKind::WorldGrid)
				std::printf("%s[%d,%d]", points++ ? "," : "", x, y);
	std::fputs("]}", stdout);
	FlushReply();
}

struct InventoryUiObservation
{
	FullEngineCoopClientPresentationView presentation;
	FullEngineCoopClientPresentationInventoryControls controls;
	TacticalEntityId actor;
	const CoopSession::CoopOwnerInventorySnapshot* owner = nullptr;
};

bool ObserveInventoryUi(InventoryUiObservation& observation) noexcept
{
	auto& runtime = GetFullEngineCoopClientRuntime();
	if (!runtime.presentationView(observation.presentation) || !observation.presentation.snapshot ||
		observation.presentation.resynchronizing || !GetFullEngineCoopClientPresentationReadiness().ready() ||
		!CaptureFullEngineCoopClientPresentationInventoryControls(observation.controls)) return false;
	observation.actor = GetFullEngineCoopClientSelectedActor();
	observation.owner = observation.presentation.inventoryFor(observation.actor);
	return observation.actor.valid() && observation.owner &&
		(!observation.controls.open || (observation.controls.actor == observation.actor &&
		 observation.controls.worldGeneration == observation.owner->worldGeneration));
}

void ReplyGridPoint(std::uint64_t request, std::uint64_t grid) noexcept
{
	std::array<std::int32_t, 2> best{};
	std::int64_t count = 0;
	// With the merc's panel open a point under it is no point on the map.
	InventoryUiObservation observation;
	const bool found = FindUncoveredGridPoint(grid, ObserveInventoryUi(observation) && observation.controls.open,
		best, count);
	std::printf("%s{\"request\":%llu,\"kind\":\"grid_point\",\"found\":%s", ReplyPrefix,
		static_cast<unsigned long long>(request), found ? "true" : "false");
	if (found)
		std::printf(",\"point\":[%d,%d],\"samples\":%lld", best[0], best[1], static_cast<long long>(count));
	std::printf("}");
	FlushReply();
}

// SLOT_POINT slot: the middle of that slot on the merc's open panel.
void ReplySlotPoint(std::uint64_t request, std::uint64_t slot) noexcept
{
	InventoryUiObservation observation;
	FullEngineCoopClientPresentationInventoryLayout layout;
	const bool found = ObserveInventoryUi(observation) && observation.controls.open &&
		INTERFACE_WIDTH >= 0 && INTERFACE_WIDTH <= UINT16_MAX &&
		BuildFullEngineCoopClientPresentationInventoryLayout(SCREEN_WIDTH, SCREEN_HEIGHT,
			static_cast<std::uint16_t>(INTERFACE_WIDTH), observation.owner->usesNewInventory, layout) &&
		slot < layout.slots.size() && layout.slots[slot].valid();
	std::printf("%s{\"request\":%llu,\"kind\":\"slot_point\",\"found\":%s", ReplyPrefix,
		static_cast<unsigned long long>(request), found ? "true" : "false");
	if (found) std::printf(",\"point\":[%d,%d]", int(layout.slots[slot].left + layout.slots[slot].right) / 2,
		int(layout.slots[slot].top + layout.slots[slot].bottom) / 2);
	std::printf("}");
	FlushReply();
}

// Stock's item cursor over another merc's panel (11.14): the panel shows the
// teammate (controls.actor) while the item stays on the selected holder.
bool InventoryGiveModeShown(const InventoryUiObservation& observation) noexcept
{
	const auto& controls = observation.controls;
	return controls.open && observation.actor.valid() && controls.transferSource == observation.actor &&
		controls.actor.valid() && controls.actor != observation.actor &&
		observation.presentation.snapshot != nullptr && observation.presentation.inventoryFor(controls.actor) != nullptr;
}

void ReplyInventoryUi(std::uint64_t request) noexcept
{
	InventoryUiObservation observation;
	const bool ready = ObserveInventoryUi(observation);
	const auto* owner = ready ? observation.owner : nullptr;
	const bool giving = InventoryGiveModeShown(observation);
	const TacticalEntityId shown = observation.controls.open ? observation.controls.actor : observation.actor;
	std::printf("%s{\"request\":%llu,\"kind\":\"inventory_ui\",\"ready\":%s,\"open\":%s,"
		"\"actor\":[%u,%u],\"session\":%llu,\"world\":%llu,\"baseline\":%llu,\"inventory_revision\":%llu,"
		"\"source\":%u,\"inspected\":%u,\"actions_enabled\":%s,\"width\":%u,\"height\":%u,"
		"\"revision\":%llu,\"outstanding\":%llu,\"giving\":%s,\"shown\":[%u,%u]",
		ReplyPrefix, static_cast<unsigned long long>(request), ready ? "true" : "false",
		ready && observation.controls.open ? "true" : "false",
		static_cast<unsigned>(observation.actor.slot), static_cast<unsigned>(observation.actor.incarnation),
		static_cast<unsigned long long>(owner ? owner->sessionEpoch : 0),
		static_cast<unsigned long long>(owner ? owner->worldGeneration : 0),
		static_cast<unsigned long long>(owner ? owner->baselineId : 0),
		static_cast<unsigned long long>(owner ? owner->inventoryRevision : 0),
		static_cast<unsigned>(ready ? observation.controls.selectedSourceSlot : FullEngineCoopClientInventoryNoSlot),
		static_cast<unsigned>(ready ? observation.controls.inspectedSlot : FullEngineCoopClientInventoryNoSlot),
		ready && observation.controls.actionsEnabled ? "true" : "false",
		static_cast<unsigned>(SCREEN_WIDTH), static_cast<unsigned>(SCREEN_HEIGHT),
		static_cast<unsigned long long>(ready ? observation.presentation.state.revision : 0),
		static_cast<unsigned long long>(ready ? observation.presentation.outstandingCommandId : 0),
		giving ? "true" : "false", static_cast<unsigned>(shown.slot), static_cast<unsigned>(shown.incarnation));
	// The middle of stock's Talk button, and whether its cursor is up.
	CoopClientPanelButton talk;
	if (ready && observation.controls.open)
		std::printf(",\"talk_cursor\":%s", observation.controls.talkCursor ? "true" : "false");
	if (ready && observation.controls.open && CoopClientStockPanelButton(TacticalPanelAction::Talk, talk))
		std::printf(",\"talk\":[%d,%d]", int(talk.left + talk.right) / 2, int(talk.top + talk.bottom) / 2);
	std::fputs(",\"receipt\":", stdout);
	if (ready && observation.presentation.hasLastReceipt)
	{
		const auto& receipt = observation.presentation.lastReceipt;
		std::printf("{\"command\":%llu,\"status\":%u,\"reason\":%u,\"revision\":%llu}",
			static_cast<unsigned long long>(receipt.commandId),
			static_cast<unsigned>(receipt.status), static_cast<unsigned>(receipt.reason),
			static_cast<unsigned long long>(receipt.state.revision));
	}
	else std::fputs("null", stdout);
	std::fputc('}', stdout);
	FlushReply();
}

bool InventoryUiScopeMatches(const InventoryUiObservation& observation,
	const InventoryUiArguments& values) noexcept
{
	return observation.actor == TacticalEntityId{static_cast<std::uint16_t>(values[0]),
		static_cast<std::uint32_t>(values[1])} &&
		observation.owner->sessionEpoch == values[4] &&
		observation.owner->worldGeneration == values[5] &&
		observation.owner->baselineId == values[6] &&
		observation.owner->inventoryRevision == values[7];
}

bool QueueInventoryUiPair(bool mouseClick, UINT32 value, std::uint64_t& accepted) noexcept
{
	const auto before = GetInputQueueStatistics();
	if (mouseClick)
	{
		// With Shift the click takes the whole stack, as in stock.
		const UINT16 shift = gfShiftState;
		gfShiftState = SHIFT_DOWN;
		QueueEvent(LEFT_BUTTON_DOWN, 0, value);
		QueueEvent(LEFT_BUTTON_UP, 0, value);
		gfShiftState = shift;
	}
	else
	{
		QueueEvent(KEY_DOWN, value, 0);
		QueueEvent(KEY_UP, value, 0);
	}
	const auto after = GetInputQueueStatistics();
	accepted = after.accepted - before.accepted;
	return before.queued == 0 && accepted >= 2 && accepted <= (mouseClick ? 3u : 2u) &&
		after.dropped == before.dropped && after.evictedForRelease == before.evictedForRelease &&
		after.queued == accepted;
}


// MEDICAL_INPUT step key medic-slot incarnation patient-slot incarnation
//               session world baseline inventory-revision selecting
// key: 1=B, 2=Tab, 3=Up, 4=Down, 5=Enter, 6=Esc, 7=Space.
using MedicalUiArguments = std::array<std::uint64_t, 11>;
void ReplyMedicalUi(std::uint64_t request, unsigned step, bool aidAttempted) noexcept
{
	FullEngineCoopClientMedicalControls controls;
	FullEngineCoopClientPresentationView presentation;
	const bool ready = GetCurrentScreen() == GAME_SCREEN &&
		GetFullEngineCoopClientPresentationReadiness().ready() &&
		CaptureFullEngineCoopClientMedicalControls(controls) &&
		GetFullEngineCoopClientRuntime().presentationView(presentation);
	std::printf("%s{\"request\":%llu,\"kind\":\"medical_ui\",\"ready\":%s,\"selecting\":%s,"
		"\"medic\":[%u,%u],\"patient\":[%u,%u],\"session\":%llu,\"world\":%llu,\"baseline\":%llu,"
		"\"inventory_revision\":%llu,\"revision\":%llu,\"outstanding\":%llu,\"actions_enabled\":%s,"
		"\"step\":%u,\"aid_attempted\":%s,\"queued_events\":%u,\"receipt\":",
		ReplyPrefix, static_cast<unsigned long long>(request), ready ? "true" : "false",
		ready && controls.selecting ? "true" : "false", unsigned(controls.medic.slot), unsigned(controls.medic.incarnation),
		unsigned(controls.patient.slot), unsigned(controls.patient.incarnation),
		static_cast<unsigned long long>(controls.sessionEpoch), static_cast<unsigned long long>(controls.worldGeneration),
		static_cast<unsigned long long>(controls.baselineId), static_cast<unsigned long long>(controls.inventoryRevision),
		static_cast<unsigned long long>(controls.publicRevision), static_cast<unsigned long long>(controls.outstandingCommandId),
		ready && controls.actionsEnabled ? "true" : "false", step, aidAttempted ? "true" : "false",
		unsigned(GetInputQueueStatistics().queued));
	if (ready && presentation.hasLastReceipt)
		std::printf("{\"command\":%llu,\"status\":%u,\"reason\":%u,\"revision\":%llu}",
			static_cast<unsigned long long>(presentation.lastReceipt.commandId), unsigned(presentation.lastReceipt.status),
			unsigned(presentation.lastReceipt.reason), static_cast<unsigned long long>(presentation.lastReceipt.state.revision));
	else std::fputs("null", stdout);
	std::fputc('}', stdout); FlushReply();
}
void ReplyMedicalInput(std::uint64_t request, const MedicalUiArguments& values,
	unsigned& step, bool& aidAttempted) noexcept
{
	FullEngineCoopClientMedicalControls controls;
	FullEngineCoopClientPresentationView presentation;
	FullEngineCoopClientMeanwhileControls scene;
	FullEngineCoopClientBattleNoticeControls notice;
	FullEngineCoopClientSurrenderControls surrender;
	if (step >= 32 || values[0] != step + 1 || GetCurrentScreen() != GAME_SCREEN ||
		!GetFullEngineCoopClientPresentationReadiness().ready() ||
		GetInputQueueStatistics().queued != 0 ||
		CaptureFullEngineCoopClientMeanwhileControls(scene) || CaptureFullEngineCoopClientBattleNoticeControls(notice) ||
		CaptureFullEngineCoopClientSurrenderControls(surrender) ||
		!CaptureFullEngineCoopClientMedicalControls(controls) || !controls.actionsEnabled || controls.outstandingCommandId != 0 ||
		!GetFullEngineCoopClientRuntime().presentationView(presentation) || !presentation.snapshot ||
		controls.medic != TacticalEntityId{static_cast<std::uint16_t>(values[2]), static_cast<std::uint32_t>(values[3])} ||
		controls.patient != TacticalEntityId{static_cast<std::uint16_t>(values[4]), static_cast<std::uint32_t>(values[5])} ||
		controls.sessionEpoch != values[6] || controls.worldGeneration != values[7] ||
		controls.baselineId != values[8] || controls.inventoryRevision != values[9] || controls.selecting != (values[10] != 0))
	{
		ReplyError(request, "medical scope, modal owner, step or queue is not ready; no replay"); return;
	}
	FullEngineCoopClientPresentationInventoryControls inventoryControls;
	FullEngineCoopClientPresentationControlFeedbackInput feedback;
	if (!CaptureFullEngineCoopClientPresentationInventoryControls(inventoryControls) || inventoryControls.open ||
		!CaptureFullEngineCoopClientPresentationControlFeedback(presentation.state.worldGeneration,
			presentation.assignedActors.data(), presentation.assignedActorCount, feedback) ||
		feedback.mode != FullEngineCoopClientPresentationControlMode::None)
	{
		ReplyError(request, "another tactical or inventory modal owns the medical key"); return;
	}
	const auto key = values[1];
	const auto* medic = presentation.snapshot->find(controls.medic);
	const bool stoppingService = key == 7 && !controls.selecting && medic && medic->medicalService.providing;
	if ((key == 1 && controls.selecting) || (key != 1 && !controls.selecting && !stoppingService) ||
		(key == 5 && aidAttempted))
	{
		ReplyError(request, "medical key is not valid for the observed mode or aid was already attempted"); return;
	}
	static constexpr UINT32 keys[] = {'B', TAB, UPARROW, DNARROW, ENTER, ESC, SPACE};
	// Consume before queueing: an ambiguous/partial pair must never be retried.
	++step;
	if (key == 5) aidAttempted = true;
	std::uint64_t accepted = 0;
	const bool queued = QueueInventoryUiPair(false, keys[key - 1], accepted);
	std::printf("%s{\"request\":%llu,\"kind\":\"medical_input\",\"queued\":%s,\"step\":%u,\"key\":%llu,"
		"\"session\":%llu,\"world\":%llu,\"baseline\":%llu,\"inventory_revision\":%llu,"
		"\"medic\":[%u,%u],\"patient\":[%u,%u],\"revision\":%llu,\"queued_events\":%llu}",
		ReplyPrefix, static_cast<unsigned long long>(request), queued ? "true" : "false", step,
		static_cast<unsigned long long>(key), static_cast<unsigned long long>(controls.sessionEpoch),
		static_cast<unsigned long long>(controls.worldGeneration), static_cast<unsigned long long>(controls.baselineId),
		static_cast<unsigned long long>(controls.inventoryRevision), unsigned(controls.medic.slot), unsigned(controls.medic.incarnation),
		unsigned(controls.patient.slot), unsigned(controls.patient.incarnation), static_cast<unsigned long long>(controls.publicRevision),
		static_cast<unsigned long long>(accepted));
	FlushReply();
}

void ReplyDropInputUi(std::uint64_t request, const DropInputSequence& sequence) noexcept
{
	InventoryUiObservation observation;
	FullEngineCoopClientPresentationInventoryModel model;
	const bool ready = GetCurrentScreen() == GAME_SCREEN && ObserveInventoryUi(observation) &&
		(!observation.controls.open || BuildFullEngineCoopClientPresentationInventoryModel(
			*observation.presentation.snapshot, *observation.owner, observation.controls, model));
	if (!ready)
	{
		std::printf("%s{\"request\":%llu,\"kind\":\"drop_input_ui\",\"ready\":false}",
			ReplyPrefix, static_cast<unsigned long long>(request));
		FlushReply();
		return;
	}
	const auto& owner = *observation.owner;
	const auto& controls = observation.controls;
	std::printf("%s{\"request\":%llu,\"kind\":\"drop_input_ui\",\"ready\":true,"
		"\"open\":%s,\"actor\":[%u,%u],\"session\":%llu,\"world\":%llu,\"baseline\":%llu,"
		"\"inventory_revision\":%llu,\"source\":%u,\"pickup_open\":%s,"
		"\"ground_item\":[%u,%u],\"ground_count\":%zu,\"ground_truncated\":%s,"
		"\"actions_enabled\":%s,\"step\":%u,\"queued_events\":%u,\"revision\":%llu,"
		"\"outstanding\":%llu,\"receipt\":",
		ReplyPrefix, static_cast<unsigned long long>(request), controls.open ? "true" : "false",
		static_cast<unsigned>(observation.actor.slot), static_cast<unsigned>(observation.actor.incarnation),
		static_cast<unsigned long long>(owner.sessionEpoch), static_cast<unsigned long long>(owner.worldGeneration),
		static_cast<unsigned long long>(owner.baselineId), static_cast<unsigned long long>(owner.inventoryRevision),
		static_cast<unsigned>(controls.selectedSourceSlot),
		controls.pickupOpen ? "true" : "false", static_cast<unsigned>(model.groundItem.slot),
		static_cast<unsigned>(model.groundItem.incarnation), model.groundItemCount,
		model.groundItemsTruncated ? "true" : "false", controls.actionsEnabled ? "true" : "false",
		sequence.step, static_cast<unsigned>(GetInputQueueStatistics().queued),
		static_cast<unsigned long long>(observation.presentation.state.revision),
		static_cast<unsigned long long>(observation.presentation.outstandingCommandId));
	if (observation.presentation.hasLastReceipt)
	{
		const auto& receipt = observation.presentation.lastReceipt;
		std::printf("{\"command\":%llu,\"status\":%u,\"reason\":%u,\"revision\":%llu}",
			static_cast<unsigned long long>(receipt.commandId), static_cast<unsigned>(receipt.status),
			static_cast<unsigned>(receipt.reason), static_cast<unsigned long long>(receipt.state.revision));
	}
	else std::fputs("null", stdout);
	std::fputc('}', stdout);
	FlushReply();
}

// DROP_INPUT step actor-slot incarnation source item-slot item-incarnation
//            session world baseline inventory-revision
// Stock's item cursor (11.11): 1 `, 2 source click (held), 3 source click
// again (put back), 4 source click (held), 5 a click on the merc's tile or one
// beside him above the panel (dropped), 6 a click on the merc's own tile
// (stock's hand: picked up again with stock's auto placement, 11.17), 7 Esc
// close. Only the shipping Screen drain submits.
void ReplyDropInput(std::uint64_t request, const DropInputArguments& values,
	DropInputSequence& sequence) noexcept
{
	const auto step = static_cast<unsigned>(values[0]);
	const TacticalEntityId actor{static_cast<std::uint16_t>(values[1]), static_cast<std::uint32_t>(values[2])};
	const auto source = static_cast<std::uint16_t>(values[3]);
	const TacticalWorldItemId item{static_cast<std::uint32_t>(values[4]), static_cast<std::uint32_t>(values[5])};
	InventoryUiObservation observation;
	if (step != sequence.step + 1 || step > 7 || GetCurrentScreen() != GAME_SCREEN ||
		!ObserveInventoryUi(observation) || observation.actor != actor ||
		observation.owner->sessionEpoch != values[6] || observation.owner->worldGeneration != values[7] ||
		observation.owner->baselineId != values[8] || observation.owner->inventoryRevision != values[9] ||
		observation.owner->slots.size() != 55 || source < 14 || source >= 55 ||
		observation.presentation.outstandingCommandId != 0 || GetInputQueueStatistics().queued != 0)
	{
		ReplyError(request, "drop input step, scope, ownership or queue is not ready; no replay");
		return;
	}
	const auto& owner = *observation.owner;
	const auto& presentation = observation.presentation;
	const auto& controls = observation.controls;
	if ((presentation.hasLastReceipt &&
		(presentation.lastReceipt.status != CoopSession::CoopTacticalIntentReceiptStatus::Applied ||
		 presentation.lastReceipt.reason != CoopSession::CoopTacticalIntentReceiptReason::None)) ||
		(step > 1 && (sequence.owner != owner.owner || sequence.assignmentCount != presentation.assignedActorCount ||
		 sequence.assignments != presentation.assignedActors ||
		 sequence.initial[1] != values[1] || sequence.initial[2] != values[2] || sequence.initial[3] != values[3] ||
		 sequence.initial[6] != values[6] || sequence.initial[7] != values[7] || sequence.initial[8] != values[8])))
	{
		ReplyError(request, "drop input crossed a receipt or retained owner/assignment scope; no replay");
		return;
	}
	if (step <= 5)
	{
		if (item.valid() || values[4] != 0 || values[5] != 0 || owner.groundGrid < 0 || owner.groundLevel != 0 ||
			owner.groundItemsTruncated || !owner.groundItems.empty() ||
			owner.slots[source].support != CoopSession::CoopInventorySlotSupport::OrdinarySwappable ||
			!owner.slots[source].item || !owner.slots[source].count ||
			(step > 1 && (values[9] != sequence.initial[9] || owner.slots[source] != sequence.original)))
		{
			ReplyError(request, "drop input lost its original ordinary pocket stack or exact empty ground scope");
			return;
		}
	}
	else
	{
		if (!item.valid() || (step > 6 && item != sequence.droppedItem))
		{
			ReplyError(request, "drop recovery input lost its exact newly exposed ground identity");
			return;
		}
		if (step < 7)
		{
			auto expected = sequence.original;
			expected.slot = 0;
			if (owner.groundItems.size() != 1 || owner.groundItemsTruncated || owner.groundItems[0].id != item ||
				owner.groundItems[0].summary != expected || owner.slots[source].support != CoopSession::CoopInventorySlotSupport::Empty ||
				values[9] <= sequence.initial[9])
			{
				ReplyError(request, "drop recovery requires the one conserved stack and original empty pocket");
				return;
			}
		}
		else if (values[9] <= sequence.droppedRevision ||
			CarriedCount(owner, sequence.original.item) != sequence.originalTotal ||
			!owner.groundItems.empty() || owner.groundItemsTruncated)
		{
			ReplyError(request, "drop recovery did not take the whole stack back and retire the ground entry");
			return;
		}
	}
	const bool sourceClick = step == 2 || step == 3 || step == 4;
	const bool mapClick = step == 5;
	const bool feetClick = step == 6;
	const bool click = sourceClick;
	const auto expectedSource = (step == 3 || step == 5) ? source : FullEngineCoopClientInventoryNoSlot;
	if (controls.open != (step != 1) || controls.pickupOpen ||
		controls.transferSource.valid() || controls.selectedSourceSlot != expectedSource ||
		(step != 1 && step != 7 && !controls.actionsEnabled))
	{
		ReplyError(request, "drop input shipping modal/source state does not match the next step; no replay");
		return;
	}
	UINT32 position = 0;
	if (click)
	{
		FullEngineCoopClientPresentationInventoryModel model;
		FullEngineCoopClientPresentationInventoryLayout layout;
		if (!BuildFullEngineCoopClientPresentationInventoryModel(*presentation.snapshot, owner, controls, model) ||
			INTERFACE_WIDTH < 0 || INTERFACE_WIDTH > UINT16_MAX ||
			!BuildFullEngineCoopClientPresentationInventoryLayout(SCREEN_WIDTH, SCREEN_HEIGHT,
				static_cast<std::uint16_t>(INTERFACE_WIDTH), model.newInventory, layout) ||
			source >= model.slotCount || !layout.slots[source].valid() ||
			model.slots[source].kind != FullEngineCoopClientInventorySlotKind::Ordinary)
		{
			ReplyError(request, "drop input source/recovery does not match the copied rendered inventory model");
			return;
		}
		const auto& rect = layout.slots[source];
		const auto x = (rect.left + rect.right) / 2, y = (rect.top + rect.bottom) / 2;
		FullEngineCoopClientPresentationInventoryClick hit;
		if (!ResolveFullEngineCoopClientPresentationInventoryClick(x, y, hit) || !hit.consumed || hit.slot != source)
		{
			ReplyError(request, "drop input hit resolver did not return the exact original pocket");
			return;
		}
		position = (static_cast<UINT32>(y) << 16) | static_cast<UINT32>(x);
	}
	if (mapClick)
	{
		// The merc's own tile or one beside him, above the open panel.
		const TacticalActorSnapshot* const merc = presentation.snapshot->find(actor);
		const std::int32_t columns = presentation.snapshot->dimensions().columns;
		bool found = false;
		std::array<std::int32_t, 2> point{};
		std::int64_t samples = 0;
		for (std::int32_t dr = -1; merc != nullptr && columns > 0 && dr <= 1 && !found; ++dr)
			for (std::int32_t dc = -1; dc <= 1 && !found; ++dc)
			{
				const std::int32_t row = merc->grid / columns + dr, column = merc->grid % columns + dc;
				const std::int32_t grid = row * columns + column;
				found = column >= 0 && column < columns && presentation.snapshot->dimensions().contains(grid) &&
					FindUncoveredGridPoint(static_cast<std::uint64_t>(grid), true, point, samples);
			}
		if (!found)
		{
			ReplyError(request, "no tile beside the merc shows above the open inventory panel; centre the camera");
			return;
		}
		position = (static_cast<UINT32>(point[1]) << 16) | static_cast<UINT32>(point[0]);
	}
	if (feetClick)
	{
		// Stock's hand over the item at the merc's feet, above the open panel.
		const TacticalActorSnapshot* const merc = presentation.snapshot->find(actor);
		std::array<std::int32_t, 2> point{};
		std::int64_t samples = 0;
		if (merc == nullptr || !FindUncoveredGridPoint(static_cast<std::uint64_t>(merc->grid), true, point, samples))
		{
			ReplyError(request, "the merc's own tile shows no uncovered point above the open panel; centre the camera");
			return;
		}
		gusMouseXPos = static_cast<INT16>(point[0]);
		gusMouseYPos = static_cast<INT16>(point[1]);
		position = (static_cast<UINT32>(point[1]) << 16) | static_cast<UINT32>(point[0]);
	}
	if (step == 1)
	{
		sequence.initial = values;
		sequence.owner = owner.owner;
		sequence.assignments = presentation.assignedActors;
		sequence.assignmentCount = presentation.assignedActorCount;
		sequence.original = owner.slots[source];
		sequence.originalTotal = CarriedCount(owner, owner.slots[source].item);
	}
	if (step == 6)
	{
		sequence.droppedItem = item;
		sequence.droppedRevision = values[9];
	}
	sequence.step = step; // Spend before any possibly partial queue publication.
	const auto before = GetInputQueueStatistics();
	if (click || mapClick || feetClick)
	{
		// With Shift a click on a pocket takes the whole stack, as in stock.
		const UINT16 shift = gfShiftState;
		if (click) gfShiftState = SHIFT_DOWN;
		QueueEvent(LEFT_BUTTON_DOWN, 0, position);
		QueueEvent(LEFT_BUTTON_UP, 0, position);
		gfShiftState = shift;
	}
	else
	{
		const auto key = step == 1 ? '`' : ESC;
		QueueEvent(KEY_DOWN, key, 0);
		QueueEvent(KEY_UP, key, 0);
	}
	const auto after = GetInputQueueStatistics();
	const auto accepted = after.accepted - before.accepted;
	const unsigned expected = 2u;
	const bool queued = accepted >= expected && accepted <= expected + (click || mapClick || feetClick ? 1u : 0u) &&
		after.dropped == before.dropped && after.evictedForRelease == before.evictedForRelease && after.queued == accepted;
	std::printf("%s{\"request\":%llu,\"kind\":\"drop_input\",\"queued\":%s,\"step\":%u,"
		"\"actor\":[%u,%u],\"source\":%u,\"item\":[%u,%u],\"session\":%llu,\"world\":%llu,"
		"\"baseline\":%llu,\"inventory_revision\":%llu,\"revision\":%llu,\"outstanding\":%llu,"
		"\"previous_command\":%llu,\"previous_status\":%u,\"previous_reason\":%u,\"queued_events\":%llu}",
		ReplyPrefix, static_cast<unsigned long long>(request), queued ? "true" : "false", step,
		static_cast<unsigned>(actor.slot), static_cast<unsigned>(actor.incarnation), static_cast<unsigned>(source),
		static_cast<unsigned>(item.slot), static_cast<unsigned>(item.incarnation),
		static_cast<unsigned long long>(values[6]), static_cast<unsigned long long>(values[7]),
		static_cast<unsigned long long>(values[8]), static_cast<unsigned long long>(values[9]),
		static_cast<unsigned long long>(presentation.state.revision),
		static_cast<unsigned long long>(presentation.outstandingCommandId),
		static_cast<unsigned long long>(presentation.hasLastReceipt ? presentation.lastReceipt.commandId : 0),
		presentation.hasLastReceipt ? static_cast<unsigned>(presentation.lastReceipt.status) : 0u,
		presentation.hasLastReceipt ? static_cast<unsigned>(presentation.lastReceipt.reason) : 0u,
		static_cast<unsigned long long>(accepted));
	FlushReply();
}

// INVENTORY_SWAP_CLICK actor-slot incarnation source destination
//                      session world baseline inventory-revision
// This explicit mutating input seam never calls a controller setter, constructs
// an intent or sends it. Only the next shipping screen event drain can do so.
void ReplyInventorySwapClick(std::uint64_t request, const InventoryUiArguments& values,
	std::array<InventoryUiArguments, MaximumInventoryUiSwapClicks>& consumed,
	unsigned& attempts) noexcept
{
	InventoryUiObservation observation;
	if (attempts >= MaximumInventoryUiSwapClicks || !ObserveInventoryUi(observation) ||
		!InventoryUiScopeMatches(observation, values) || !observation.controls.open ||
		!observation.controls.actionsEnabled || observation.presentation.outstandingCommandId != 0 ||
		observation.controls.selectedSourceSlot != values[2] ||
		GetInputQueueStatistics().queued != 0)
	{
		ReplyError(request, "inventory swap-click scope, source or queue is not ready; no replay");
		return;
	}
	for (unsigned index = 0; index < attempts; ++index)
		if (consumed[index] == values)
		{
			ReplyError(request, "inventory swap-click context was already consumed; no replay");
			return;
		}
	const auto supported = [](std::uint64_t slot)
	{
		return slot == 5 || slot == 6 || (slot >= 14 && slot < 55);
	};
	const auto source = static_cast<std::uint16_t>(values[2]);
	const auto destination = static_cast<std::uint16_t>(values[3]);
	FullEngineCoopClientPresentationInventoryModel model;
	FullEngineCoopClientPresentationInventoryLayout layout;
	if (source == destination || !supported(source) || !supported(destination) ||
		!BuildFullEngineCoopClientPresentationInventoryModel(*observation.presentation.snapshot,
			*observation.owner, observation.controls, model) ||
		INTERFACE_WIDTH < 0 || INTERFACE_WIDTH > UINT16_MAX ||
		!BuildFullEngineCoopClientPresentationInventoryLayout(SCREEN_WIDTH, SCREEN_HEIGHT,
			static_cast<std::uint16_t>(INTERFACE_WIDTH), model.newInventory, layout) ||
		source >= model.slotCount || destination >= model.slotCount ||
		!layout.slots[source].valid() || !layout.slots[destination].valid() ||
		model.slots[source].kind != FullEngineCoopClientInventorySlotKind::Ordinary ||
		!model.slots[source].item || !model.slots[source].count ||
		model.slots[destination].kind == FullEngineCoopClientInventorySlotKind::Unsupported)
	{
		ReplyError(request, "inventory swap-click does not name an ordinary rendered source and destination");
		return;
	}
	const auto& rect = layout.slots[destination];
	const auto x = (rect.left + rect.right) / 2, y = (rect.top + rect.bottom) / 2;
	FullEngineCoopClientPresentationInventoryClick hit;
	if (!ResolveFullEngineCoopClientPresentationInventoryClick(x, y, hit) ||
		!hit.consumed || hit.slot != destination)
	{
		ReplyError(request, "inventory swap-click hit resolver did not return the exact destination");
		return;
	}
	// Consume before enqueueing: a partial/ambiguous queue result cannot be
	// replayed, and at most two destination-click attempts exist per process.
	consumed[attempts++] = values;
	std::uint64_t accepted = 0;
	const bool queued = QueueInventoryUiPair(true,
		(static_cast<UINT32>(y) << 16) | static_cast<UINT32>(x), accepted);
	const auto& presentation = observation.presentation;
	std::printf("%s{\"request\":%llu,\"kind\":\"inventory_swap_click\",\"queued\":%s,"
		"\"actor\":[%llu,%llu],\"source\":%u,\"destination\":%u,\"session\":%llu,"
		"\"world\":%llu,\"baseline\":%llu,\"inventory_revision\":%llu,\"revision\":%llu,"
		"\"outstanding\":%llu,\"previous_command\":%llu,\"previous_status\":%u,"
		"\"previous_reason\":%u,\"attempt\":%u,\"queued_events\":%llu}",
		ReplyPrefix, static_cast<unsigned long long>(request), queued ? "true" : "false",
		static_cast<unsigned long long>(values[0]), static_cast<unsigned long long>(values[1]),
		static_cast<unsigned>(source), static_cast<unsigned>(destination),
		static_cast<unsigned long long>(values[4]), static_cast<unsigned long long>(values[5]),
		static_cast<unsigned long long>(values[6]), static_cast<unsigned long long>(values[7]),
		static_cast<unsigned long long>(presentation.state.revision),
		static_cast<unsigned long long>(presentation.outstandingCommandId),
		static_cast<unsigned long long>(presentation.hasLastReceipt ? presentation.lastReceipt.commandId : 0),
		presentation.hasLastReceipt ? static_cast<unsigned>(presentation.lastReceipt.status) : 0u,
		presentation.hasLastReceipt ? static_cast<unsigned>(presentation.lastReceipt.reason) : 0u,
		attempts, static_cast<unsigned long long>(accepted));
	FlushReply();
}

// INVENTORY_SELECT_NEXT current-slot incarnation target-slot incarnation
//                       session world baseline current-inventory-revision
// Target is the desired final owned actor; exactly one normal Tab is queued.
void ReplyInventorySelectNext(std::uint64_t request, const InventoryUiArguments& values,
	unsigned& actorKeys) noexcept
{
	FullEngineCoopClientMedicalControls medical;
	if (CaptureFullEngineCoopClientMedicalControls(medical) && medical.selecting)
	{
		ReplyError(request, "medical selection is open; actor-cycle was not queued"); return;
	}
	InventoryUiObservation observation;
	if (actorKeys >= MaximumInventoryUiActorKeys || !ObserveInventoryUi(observation) ||
		!InventoryUiScopeMatches(observation, values) || observation.controls.open ||
		observation.presentation.outstandingCommandId != 0 || GetInputQueueStatistics().queued != 0)
	{
		ReplyError(request, "inventory actor-cycle scope or queue is not ready; no replay");
		return;
	}
	const TacticalEntityId target{static_cast<std::uint16_t>(values[2]),
		static_cast<std::uint32_t>(values[3])};
	const auto& presentation = observation.presentation;
	const auto* targetOwner = presentation.inventoryFor(target);
	FullEngineCoopClientPresentationControlFeedbackInput feedback;
	if (target == observation.actor || !presentation.snapshot->find(target) || !targetOwner ||
		targetOwner->sessionEpoch != values[4] || targetOwner->worldGeneration != values[5] ||
		targetOwner->baselineId != values[6] ||
		!CaptureFullEngineCoopClientPresentationControlFeedback(presentation.state.worldGeneration,
			presentation.assignedActors.data(), presentation.assignedActorCount, feedback) ||
		feedback.selectedActor != observation.actor ||
		feedback.mode != FullEngineCoopClientPresentationControlMode::None)
	{
		ReplyError(request, "inventory actor-cycle target is not owned/present or a modal owns the keys");
		return;
	}
	std::size_t currentIndex = presentation.assignedActorCount;
	for (std::size_t index = 0; index < presentation.assignedActorCount; ++index)
		if (presentation.assignedActors[index] == observation.actor) currentIndex = index;
	TacticalEntityId next;
	if (currentIndex < presentation.assignedActorCount)
		for (std::size_t offset = 1; offset <= presentation.assignedActorCount; ++offset)
		{
			const auto candidate = presentation.assignedActors[
				(currentIndex + offset) % presentation.assignedActorCount];
			if (!presentation.snapshot->find(candidate)) continue;
			next = candidate;
			break;
		}
	if (!next.valid() || next == observation.actor || !presentation.inventoryFor(next))
	{
		ReplyError(request, "inventory actor-cycle has no distinct observable next owned actor");
		return;
	}
	++actorKeys;
	std::uint64_t accepted = 0;
	// Stock's Space selects the next merc (Turn Based Input.cpp, 11.3a).
	const bool queued = QueueInventoryUiPair(false, SPACE, accepted);
	std::printf("%s{\"request\":%llu,\"kind\":\"inventory_select_next\",\"queued\":%s,"
		"\"current\":[%u,%u],\"target\":[%u,%u],\"expected_next\":[%u,%u],"
		"\"session\":%llu,\"world\":%llu,\"baseline\":%llu,\"inventory_revision\":%llu,"
		"\"key_count\":%u,\"queued_events\":%llu}",
		ReplyPrefix, static_cast<unsigned long long>(request), queued ? "true" : "false",
		static_cast<unsigned>(observation.actor.slot), static_cast<unsigned>(observation.actor.incarnation),
		static_cast<unsigned>(target.slot), static_cast<unsigned>(target.incarnation),
		static_cast<unsigned>(next.slot), static_cast<unsigned>(next.incarnation),
		static_cast<unsigned long long>(values[4]), static_cast<unsigned long long>(values[5]),
		static_cast<unsigned long long>(values[6]), static_cast<unsigned long long>(values[7]),
		actorKeys, static_cast<unsigned long long>(accepted));
	FlushReply();
}

void ReplyInventoryInput(std::uint64_t request, unsigned action, TacticalEntityId actor,
	std::uint16_t slot, std::uint64_t expectedRevision, unsigned& inputs, bool& captured) noexcept
{
	InventoryUiObservation observation;
	if (inputs >= MaximumInventoryUiInputs || !ObserveInventoryUi(observation) ||
		observation.actor != actor || observation.owner->inventoryRevision != expectedRevision ||
		GetInputQueueStatistics().queued != 0)
	{
		ReplyError(request, "inventory input scope or queue is not ready; no retry");
		return;
	}
	const auto& controls = observation.controls;
	UINT32 position = 0;
	if (action == 1 || action == 4)
	{
		if (slot != FullEngineCoopClientInventoryNoSlot || controls.open != (action == 4))
		{
			ReplyError(request, "inventory open/close precondition failed; no toggle retry");
			return;
		}
	}
	else if (action == 2 || action == 3)
	{
		FullEngineCoopClientPresentationInventoryModel model;
		FullEngineCoopClientPresentationInventoryLayout layout;
		if (!controls.open || !BuildFullEngineCoopClientPresentationInventoryModel(
				*observation.presentation.snapshot, *observation.owner, controls, model) ||
			INTERFACE_WIDTH < 0 || INTERFACE_WIDTH > UINT16_MAX ||
			!BuildFullEngineCoopClientPresentationInventoryLayout(SCREEN_WIDTH, SCREEN_HEIGHT,
				static_cast<std::uint16_t>(INTERFACE_WIDTH), model.newInventory, layout) ||
			slot >= model.slotCount || !model.slots[slot].item || !layout.slots[slot].valid())
		{
			ReplyError(request, "inventory item is not rendered by the checked native layout");
			return;
		}
		if (action == 2)
		{
			// The shipping inventory swaps every slot. An inspection-only click
			// must never target one as a destination while another live source
			// is selected.
			if (controls.selectedSourceSlot != FullEngineCoopClientInventoryNoSlot &&
				controls.selectedSourceSlot != slot &&
				model.slots[slot].kind != FullEngineCoopClientInventorySlotKind::Unsupported)
			{
				ReplyError(request, "inspection click could swap ordinary items; refused");
				return;
			}
			const auto& rect = layout.slots[slot];
			const auto x = (rect.left + rect.right) / 2, y = (rect.top + rect.bottom) / 2;
			FullEngineCoopClientPresentationInventoryClick hit;
			if (!ResolveFullEngineCoopClientPresentationInventoryClick(x, y, hit) ||
				!hit.consumed || hit.slot != slot)
			{
				ReplyError(request, "native inventory hit resolver did not return the exact slot");
				return;
			}
			position = (static_cast<UINT32>(y) << 16) | static_cast<UINT32>(x);
		}
		else if (captured || controls.inspectedSlot != slot ||
			access(InventoryScreenshot, F_OK) == 0 || errno != ENOENT)
		{
			ReplyError(request, "screenshot requires the inspected item and a fresh fixed output path");
			return;
		}
	}
	else
	{
		ReplyError(request, "unknown bounded inventory input");
		return;
	}
	++inputs;
	bool queued = true;
	if (action == 3)
	{
		captured = true;
		PrintScreen(); // One bounded image on the next real RefreshScreen.
	}
	else
	{
		const auto before = GetInputQueueStatistics();
		if (action == 2)
		{
			QueueEvent(LEFT_BUTTON_DOWN, 0, position);
			QueueEvent(LEFT_BUTTON_UP, 0, position);
		}
		else
		{
			// Stock's ` opens the merc's panel (11.10); Esc closes it.
			QueueEvent(KEY_DOWN, action == 1 ? '`' : ESC, 0);
			QueueEvent(KEY_UP, action == 1 ? '`' : ESC, 0);
		}
		const auto after = GetInputQueueStatistics();
		// A rapid native mouse release can append one LEFT_BUTTON_DBL_CLK.
		// The shipping screen ignores it; do not call an already queued click
		// ambiguous merely because the real input manager recognized it.
		const auto accepted = after.accepted - before.accepted;
		queued = accepted >= 2 && accepted <= (action == 2 ? 3u : 2u) &&
			after.dropped == before.dropped && after.evictedForRelease == before.evictedForRelease &&
			after.queued == accepted;
	}
	std::printf("%s{\"request\":%llu,\"kind\":\"inventory_input\",\"action\":%u,\"queued\":%s,"
		"\"screenshot\":\"%s\"}", ReplyPrefix, static_cast<unsigned long long>(request), action,
		queued ? "true" : "false", action == 3 ? InventoryScreenshot : "");
	FlushReply();
}

// Queues the shipping Screen's Tab (select the next owned merc) while no
// conversation, inventory or other modal input is open.
void ReplySelectNextInput(std::uint64_t request, unsigned& inputs) noexcept
{
	InventoryUiObservation observation;
	CoopSession::CoopConversation c;
	const bool talking = GetFullEngineCoopClientRuntime().conversation(c) && c.conversation;
	if (inputs >= MaximumInventoryUiInputs || GetCurrentScreen() != GAME_SCREEN || !ObserveInventoryUi(observation) ||
		observation.controls.open || talking || GetInputQueueStatistics().queued != 0)
	{
		ReplyError(request, "select-next input requires an idle tactical screen; no retry");
		return;
	}
	++inputs;
	std::uint64_t accepted = 0;
	const bool queued = QueueInventoryUiPair(false, SPACE, accepted);
	std::printf("%s{\"request\":%llu,\"kind\":\"select_next_input\",\"queued\":%s}", ReplyPrefix,
		static_cast<unsigned long long>(request), queued ? "true" : "false");
	FlushReply();
}

// Queues stock's item-cursor click on the nearest NPC in reach (give the held
// item, 11.12) only while the exact actor, source slot and inventory revision
// show.
void ReplyGiveInput(std::uint64_t request, const std::array<std::uint64_t, 4>& values, unsigned& inputs) noexcept
{
	InventoryUiObservation observation;
	const TacticalEntityId actor{static_cast<std::uint16_t>(values[0]), static_cast<std::uint32_t>(values[1])};
	if (inputs >= MaximumInventoryUiInputs || GetCurrentScreen() != GAME_SCREEN || !ObserveInventoryUi(observation) ||
		observation.actor != actor || !observation.controls.open || !observation.controls.actionsEnabled ||
		observation.controls.selectedSourceSlot != values[2] || observation.owner->inventoryRevision != values[3] ||
		observation.presentation.outstandingCommandId != 0 || GetInputQueueStatistics().queued != 0 ||
		!GetFullEngineCoopClientTalkTarget().valid())
	{
		ReplyError(request, "give input requires the open inventory, exact source and an NPC in reach; no retry");
		return;
	}
	// Stock's item cursor over the NPC (11.12): the pointer on his body, where
	// no other body is drawn and above the open panel, and one click there.
	const TacticalEntityId target = GetFullEngineCoopClientTalkTarget();
	std::vector<FullEngineCoopClientActorScreenBox> others;
	FullEngineCoopClientActorScreenBox body;
	bool projected = false;
	for (const TacticalActorSnapshot& candidate : observation.presentation.snapshot->actors())
	{
		FullEngineCoopClientActorScreenBox box;
		std::array<std::uint16_t, TacticalActorDisplayNameCodeUnits> name{};
		if (!ProjectFullEngineCoopClientPresentationActor(candidate.id, box, name)) continue;
		if (candidate.id == target) { body = box; projected = true; }
		else others.push_back(box);
	}
	std::int32_t x = -1, y = -1;
	for (std::int32_t py = body.top; projected && x < 0 && py < body.bottom; py += 2)
		for (std::int32_t px = body.left; px < body.right; px += 2)
		{
			bool covered = false;
			for (const auto& other : others) covered = covered || other.contains(px, py);
			FullEngineCoopClientPresentationInventoryClick panel;
			if (covered || (ResolveFullEngineCoopClientPresentationInventoryClick(px, py, panel) && panel.consumed))
				continue;
			x = px; y = py;
			break;
		}
	if (x < 0)
	{
		ReplyError(request, "the NPC shows no free point above the open panel; centre the camera; no retry");
		return;
	}
	++inputs;
	gusMouseXPos = static_cast<INT16>(x);
	gusMouseYPos = static_cast<INT16>(y);
	std::uint64_t accepted = 0;
	const bool queued = QueueInventoryUiPair(true, (static_cast<UINT32>(y) << 16) | static_cast<UINT32>(x), accepted);
	std::printf("%s{\"request\":%llu,\"kind\":\"give_input\",\"queued\":%s,\"target\":[%u,%u],\"at\":[%d,%d]}",
		ReplyPrefix, static_cast<unsigned long long>(request), queued ? "true" : "false",
		unsigned(target.slot), unsigned(target.incarnation), int(x), int(y));
	FlushReply();
}

// ATTACH_INPUT actor-slot incarnation source target inventory-revision:
// stock's item cursor (11.13). With the source held, one click on the
// rendered target pocket whose item the held one fits onto (item data only);
// the shipping Screen turns that click into the attach.
void ReplyAttachInput(std::uint64_t request, const std::array<std::uint64_t, 5>& values, unsigned& inputs) noexcept
{
	InventoryUiObservation observation;
	const TacticalEntityId actor{static_cast<std::uint16_t>(values[0]), static_cast<std::uint32_t>(values[1])};
	const auto source = static_cast<std::uint16_t>(values[2]);
	const auto target = static_cast<std::uint16_t>(values[3]);
	FullEngineCoopClientPresentationInventoryModel model;
	FullEngineCoopClientPresentationInventoryLayout layout;
	if (inputs >= MaximumInventoryUiInputs || GetCurrentScreen() != GAME_SCREEN || !ObserveInventoryUi(observation) ||
		observation.actor != actor || !observation.controls.open || !observation.controls.actionsEnabled ||
		source == target || observation.controls.selectedSourceSlot != source ||
		observation.owner->inventoryRevision != values[4] ||
		observation.presentation.outstandingCommandId != 0 || GetInputQueueStatistics().queued != 0 ||
		!BuildFullEngineCoopClientPresentationInventoryModel(*observation.presentation.snapshot, *observation.owner,
			observation.controls, model) ||
		INTERFACE_WIDTH < 0 || INTERFACE_WIDTH > UINT16_MAX ||
		!BuildFullEngineCoopClientPresentationInventoryLayout(SCREEN_WIDTH, SCREEN_HEIGHT,
			static_cast<std::uint16_t>(INTERFACE_WIDTH), model.newInventory, layout) ||
		source >= model.slotCount || target >= model.slotCount || !layout.slots[target].valid() ||
		!FullEngineCoopClientItemFitsOnto(model.slots[source].item, model.slots[target].item))
	{
		ReplyError(request, "attach input requires the held source and a rendered item it fits onto; no retry");
		return;
	}
	const auto& rect = layout.slots[target];
	const auto x = (rect.left + rect.right) / 2, y = (rect.top + rect.bottom) / 2;
	FullEngineCoopClientPresentationInventoryClick hit;
	if (!ResolveFullEngineCoopClientPresentationInventoryClick(x, y, hit) || !hit.consumed || hit.slot != target)
	{
		ReplyError(request, "native inventory hit resolver did not return the exact target slot");
		return;
	}
	++inputs;
	gusMouseXPos = static_cast<INT16>(x);
	gusMouseYPos = static_cast<INT16>(y);
	std::uint64_t accepted = 0;
	const bool queued = QueueInventoryUiPair(true, (static_cast<UINT32>(y) << 16) | static_cast<UINT32>(x), accepted);
	std::printf("%s{\"request\":%llu,\"kind\":\"attach_input\",\"queued\":%s,\"source\":%u,\"target\":%u,"
		"\"held_item\":%u,\"target_item\":%u,\"at\":[%d,%d]}",
		ReplyPrefix, static_cast<unsigned long long>(request), queued ? "true" : "false", unsigned(source),
		unsigned(target), unsigned(model.slots[source].item), unsigned(model.slots[target].item), int(x), int(y));
	FlushReply();
}

// PANEL_NEXT_INPUT holder-slot incarnation: stock's Space with the merc panel
// up (11.14). The panel shows the next merc, or with an item held the next
// teammate in reach; allowed in the holder's own panel and in give mode.
void ReplyPanelNextInput(std::uint64_t request, TacticalEntityId holder, unsigned& inputs) noexcept
{
	InventoryUiObservation observation;
	const bool observed = ObserveInventoryUi(observation);
	const bool giving = InventoryGiveModeShown(observation);
	const auto& controls = observation.controls;
	if (inputs >= MaximumInventoryUiInputs || GetCurrentScreen() != GAME_SCREEN || !(observed || giving) ||
		observation.actor != holder || !controls.open || observation.presentation.outstandingCommandId != 0 ||
		GetInputQueueStatistics().queued != 0)
	{
		ReplyError(request, "panel-next input requires the holder's open panel and an idle queue; no retry");
		return;
	}
	++inputs;
	std::uint64_t accepted = 0;
	const bool queued = QueueInventoryUiPair(false, SPACE, accepted);
	std::printf("%s{\"request\":%llu,\"kind\":\"panel_next_input\",\"queued\":%s,\"giving\":%s,"
		"\"shown\":[%u,%u],\"source\":%u}", ReplyPrefix, static_cast<unsigned long long>(request),
		queued ? "true" : "false", giving ? "true" : "false", unsigned(controls.actor.slot),
		unsigned(controls.actor.incarnation), unsigned(controls.selectedSourceSlot));
	FlushReply();
}

// PASS_INPUT holder-slot incarnation recipient-slot incarnation destination:
// with the item held and the panel showing the teammate (11.14), one click on
// his rendered empty pocket; the shipping Screen sends the transfer.
void ReplyPassInput(std::uint64_t request, const std::array<std::uint64_t, 5>& values, unsigned& inputs) noexcept
{
	InventoryUiObservation observation;
	(void)ObserveInventoryUi(observation);
	const auto& controls = observation.controls;
	const TacticalEntityId holder{static_cast<std::uint16_t>(values[0]), static_cast<std::uint32_t>(values[1])};
	const TacticalEntityId recipient{static_cast<std::uint16_t>(values[2]), static_cast<std::uint32_t>(values[3])};
	const auto destination = static_cast<std::uint16_t>(values[4]);
	const auto* shown = observation.presentation.snapshot ? observation.presentation.inventoryFor(recipient) : nullptr;
	FullEngineCoopClientPresentationInventoryModel model;
	FullEngineCoopClientPresentationInventoryLayout layout;
	if (inputs >= MaximumInventoryUiInputs || GetCurrentScreen() != GAME_SCREEN ||
		!InventoryGiveModeShown(observation) || observation.actor != holder || controls.actor != recipient ||
		!controls.actionsEnabled || shown == nullptr || observation.presentation.outstandingCommandId != 0 ||
		GetInputQueueStatistics().queued != 0 ||
		!BuildFullEngineCoopClientPresentationInventoryModel(*observation.presentation.snapshot, *shown, controls, model) ||
		INTERFACE_WIDTH < 0 || INTERFACE_WIDTH > UINT16_MAX ||
		!BuildFullEngineCoopClientPresentationInventoryLayout(SCREEN_WIDTH, SCREEN_HEIGHT,
			static_cast<std::uint16_t>(INTERFACE_WIDTH), model.newInventory, layout) ||
		destination >= model.slotCount || model.slots[destination].item != 0 || !layout.slots[destination].valid())
	{
		ReplyError(request, "pass input requires the teammate's shown panel and his rendered empty pocket; no retry");
		return;
	}
	const auto& rect = layout.slots[destination];
	const auto x = (rect.left + rect.right) / 2, y = (rect.top + rect.bottom) / 2;
	FullEngineCoopClientPresentationInventoryClick hit;
	if (!ResolveFullEngineCoopClientPresentationInventoryClick(x, y, hit) || !hit.consumed || hit.slot != destination)
	{
		ReplyError(request, "native inventory hit resolver did not return the exact destination slot");
		return;
	}
	++inputs;
	gusMouseXPos = static_cast<INT16>(x);
	gusMouseYPos = static_cast<INT16>(y);
	std::uint64_t accepted = 0;
	const bool queued = QueueInventoryUiPair(true, (static_cast<UINT32>(y) << 16) | static_cast<UINT32>(x), accepted);
	// Give mode shows the held stack as transferItem/Count (the panel is the
	// teammate's, so no slot of his is marked as the source).
	std::printf("%s{\"request\":%llu,\"kind\":\"pass_input\",\"queued\":%s,\"holder\":[%u,%u],"
		"\"recipient\":[%u,%u],\"item\":%u,\"count\":%u,\"destination\":%u,\"at\":[%d,%d]}",
		ReplyPrefix, static_cast<unsigned long long>(request), queued ? "true" : "false",
		unsigned(holder.slot), unsigned(holder.incarnation), unsigned(recipient.slot), unsigned(recipient.incarnation),
		unsigned(controls.transferItem), unsigned(controls.transferCount), unsigned(destination), int(x), int(y));
	FlushReply();
}

// USE_INPUT actor-slot incarnation source inventory-revision: stock's item
// cursor over the merc's body in his panel (11.15). With the source held, one
// click on the centre of the rendered body region; the Screen sends the use.
// MONEY_INPUT with the same values: the click on stock's money button, after
// which the Screen asks whether the money goes into the account, or with
// nothing held (source 65535) opens stock's money box for the account.
void ReplyUseInput(std::uint64_t request, const std::array<std::uint64_t, 4>& values, unsigned& inputs, bool pay) noexcept
{
	InventoryUiObservation observation;
	const TacticalEntityId actor{static_cast<std::uint16_t>(values[0]), static_cast<std::uint32_t>(values[1])};
	const auto source = static_cast<std::uint16_t>(values[2]);
	FullEngineCoopClientPresentationInventoryLayout layout;
	if (inputs >= MaximumInventoryUiInputs || GetCurrentScreen() != GAME_SCREEN || !ObserveInventoryUi(observation) ||
		observation.actor != actor || !observation.controls.open || !observation.controls.actionsEnabled ||
		observation.controls.selectedSourceSlot != source || observation.owner->inventoryRevision != values[3] ||
		observation.presentation.outstandingCommandId != 0 || GetInputQueueStatistics().queued != 0 ||
		INTERFACE_WIDTH < 0 || INTERFACE_WIDTH > UINT16_MAX ||
		!BuildFullEngineCoopClientPresentationInventoryLayout(SCREEN_WIDTH, SCREEN_HEIGHT,
			static_cast<std::uint16_t>(INTERFACE_WIDTH), observation.owner->usesNewInventory, layout) ||
		!(pay ? layout.money : layout.body).valid())
	{
		ReplyError(request, "use input requires the held source and the rendered region; no retry");
		return;
	}
	const auto& region = pay ? layout.money : layout.body;
	const auto x = (region.left + region.right) / 2, y = (region.top + region.bottom) / 2;
	FullEngineCoopClientPresentationInventoryClick hit;
	if (!ResolveFullEngineCoopClientPresentationInventoryClick(x, y, hit) || !hit.consumed || hit.body == pay ||
		hit.money != pay || hit.slot != FullEngineCoopClientInventoryNoSlot)
	{
		ReplyError(request, "native inventory hit resolver did not return the body region or the money button");
		return;
	}
	++inputs;
	gusMouseXPos = static_cast<INT16>(x);
	gusMouseYPos = static_cast<INT16>(y);
	std::uint64_t accepted = 0;
	const bool queued = QueueInventoryUiPair(true, (static_cast<UINT32>(y) << 16) | static_cast<UINT32>(x), accepted);
	std::printf("%s{\"request\":%llu,\"kind\":\"%s\",\"queued\":%s,\"source\":%u,\"at\":[%d,%d]}",
		ReplyPrefix, static_cast<unsigned long long>(request), pay ? "money_input" : "use_input", queued ? "true" : "false", unsigned(source),
		int(x), int(y));
	FlushReply();
}

// SPLIT_INPUT actor-slot incarnation slot inventory-revision: with nothing held,
// one right-click on the rendered middle of that slot in the merc's panel, which
// opens stock's money box when it holds money.
void ReplySplitInput(std::uint64_t request, const std::array<std::uint64_t, 4>& values, unsigned& inputs) noexcept
{
	InventoryUiObservation observation;
	const TacticalEntityId actor{static_cast<std::uint16_t>(values[0]), static_cast<std::uint32_t>(values[1])};
	FullEngineCoopClientPresentationInventoryLayout layout;
	if (inputs >= MaximumInventoryUiInputs || GetCurrentScreen() != GAME_SCREEN || !ObserveInventoryUi(observation) ||
		observation.actor != actor || !observation.controls.open || !observation.controls.actionsEnabled ||
		observation.controls.selectedSourceSlot != FullEngineCoopClientInventoryNoSlot ||
		observation.owner->inventoryRevision != values[3] || observation.presentation.outstandingCommandId != 0 ||
		GetInputQueueStatistics().queued != 0 || INTERFACE_WIDTH < 0 || INTERFACE_WIDTH > UINT16_MAX ||
		!BuildFullEngineCoopClientPresentationInventoryLayout(SCREEN_WIDTH, SCREEN_HEIGHT,
			static_cast<std::uint16_t>(INTERFACE_WIDTH), observation.owner->usesNewInventory, layout) ||
		values[2] >= layout.slots.size() || !layout.slots[static_cast<std::size_t>(values[2])].valid())
	{
		ReplyError(request, "split input requires the open panel with nothing held and the rendered slot; no retry");
		return;
	}
	const auto& region = layout.slots[static_cast<std::size_t>(values[2])];
	const auto x = (region.left + region.right) / 2, y = (region.top + region.bottom) / 2;
	FullEngineCoopClientPresentationInventoryClick hit;
	if (!ResolveFullEngineCoopClientPresentationInventoryClick(x, y, hit) || !hit.consumed || hit.slot != values[2])
	{
		ReplyError(request, "native inventory hit resolver did not return the slot");
		return;
	}
	++inputs;
	gusMouseXPos = static_cast<INT16>(x);
	gusMouseYPos = static_cast<INT16>(y);
	const UINT32 position = (static_cast<UINT32>(y) << 16) | static_cast<UINT32>(x);
	const auto before = GetInputQueueStatistics();
	QueueEvent(RIGHT_BUTTON_DOWN, 0, position);
	QueueEvent(RIGHT_BUTTON_UP, 0, position);
	const auto after = GetInputQueueStatistics();
	std::printf("%s{\"request\":%llu,\"kind\":\"split_input\",\"queued\":%s,\"at\":[%d,%d]}", ReplyPrefix,
		static_cast<unsigned long long>(request),
		after.accepted - before.accepted >= 2 && after.dropped == before.dropped ? "true" : "false", int(x), int(y));
	FlushReply();
}

// FEET_CLICK actor-slot incarnation inventory-revision: stock's hand over the
// items at the merc's feet (11.16). One click on a point of the selected
// merc's own tile that no body covers (above the panel when it is up); the
// shipping Screen sends the pickup with stock's auto placement.
void ReplyFeetClick(std::uint64_t request, const std::array<std::uint64_t, 3>& values, unsigned& inputs) noexcept
{
	InventoryUiObservation observation;
	const TacticalEntityId actor{static_cast<std::uint16_t>(values[0]), static_cast<std::uint32_t>(values[1])};
	const TacticalActorSnapshot* merc = nullptr;
	if (inputs >= MaximumInventoryUiInputs || GetCurrentScreen() != GAME_SCREEN || !ObserveInventoryUi(observation) ||
		observation.actor != actor || observation.owner->inventoryRevision != values[2] ||
		observation.presentation.outstandingCommandId != 0 || GetInputQueueStatistics().queued != 0 ||
		(merc = observation.presentation.snapshot->find(actor)) == nullptr ||
		observation.owner->groundGrid != merc->grid || observation.owner->groundLevel != merc->level ||
		observation.owner->groundItems.empty())
	{
		ReplyError(request, "feet click requires the selected merc with items at his feet; no retry");
		return;
	}
	std::array<std::int32_t, 2> point{};
	std::int64_t samples = 0;
	if (!FindUncoveredGridPoint(static_cast<std::uint64_t>(merc->grid), observation.controls.open, point, samples))
	{
		ReplyError(request, "no uncovered point of the merc's tile is on screen; centre the camera");
		return;
	}
	++inputs;
	gusMouseXPos = static_cast<INT16>(point[0]);
	gusMouseYPos = static_cast<INT16>(point[1]);
	std::uint64_t accepted = 0;
	const bool queued = QueueInventoryUiPair(true,
		(static_cast<UINT32>(point[1]) << 16) | static_cast<UINT32>(point[0]), accepted);
	const auto top = observation.owner->groundItems.front().id;
	std::printf("%s{\"request\":%llu,\"kind\":\"feet_click\",\"queued\":%s,\"grid\":%d,\"top\":[%u,%u],"
		"\"ground_count\":%u,\"at\":[%d,%d]}", ReplyPrefix, static_cast<unsigned long long>(request),
		queued ? "true" : "false", int(merc->grid), unsigned(top.slot), unsigned(top.incarnation),
		unsigned(observation.owner->groundItems.size()), int(point[0]), int(point[1]));
	FlushReply();
}

// UNLOAD_INPUT actor-slot incarnation gun-slot inventory-revision: stock's
// Shift+right-click on a gun in the merc's panel with nothing held (11.18).
// One right press and release at the rendered pocket with Shift held.
void ReplyUnloadInput(std::uint64_t request, const std::array<std::uint64_t, 4>& values, unsigned& inputs) noexcept
{
	InventoryUiObservation observation;
	const TacticalEntityId actor{static_cast<std::uint16_t>(values[0]), static_cast<std::uint32_t>(values[1])};
	const auto slot = static_cast<std::uint16_t>(values[2]);
	FullEngineCoopClientPresentationInventoryModel model;
	FullEngineCoopClientPresentationInventoryLayout layout;
	if (inputs >= MaximumInventoryUiInputs || GetCurrentScreen() != GAME_SCREEN || !ObserveInventoryUi(observation) ||
		observation.actor != actor || !observation.controls.open || !observation.controls.actionsEnabled ||
		observation.controls.selectedSourceSlot != FullEngineCoopClientInventoryNoSlot ||
		observation.owner->inventoryRevision != values[3] ||
		observation.presentation.outstandingCommandId != 0 || GetInputQueueStatistics().queued != 0 ||
		!BuildFullEngineCoopClientPresentationInventoryModel(*observation.presentation.snapshot, *observation.owner,
			observation.controls, model) ||
		INTERFACE_WIDTH < 0 || INTERFACE_WIDTH > UINT16_MAX ||
		!BuildFullEngineCoopClientPresentationInventoryLayout(SCREEN_WIDTH, SCREEN_HEIGHT,
			static_cast<std::uint16_t>(INTERFACE_WIDTH), model.newInventory, layout) ||
		slot >= model.slotCount || !layout.slots[slot].valid() ||
		!FullEngineCoopClientItemIsGun(model.slots[slot].item))
	{
		ReplyError(request, "unload input requires the open panel, nothing held and a rendered gun; no retry");
		return;
	}
	const auto& rect = layout.slots[slot];
	const auto x = (rect.left + rect.right) / 2, y = (rect.top + rect.bottom) / 2;
	FullEngineCoopClientPresentationInventoryClick hit;
	if (!ResolveFullEngineCoopClientPresentationInventoryClick(x, y, hit) || !hit.consumed || hit.slot != slot)
	{
		ReplyError(request, "native inventory hit resolver did not return the exact gun pocket");
		return;
	}
	++inputs;
	gusMouseXPos = static_cast<INT16>(x);
	gusMouseYPos = static_cast<INT16>(y);
	const auto before = GetInputQueueStatistics();
	const UINT16 shift = gfShiftState;
	gfShiftState = SHIFT_DOWN;
	const UINT32 position = (static_cast<UINT32>(y) << 16) | static_cast<UINT32>(x);
	QueueEvent(RIGHT_BUTTON_DOWN, 0, position);
	QueueEvent(RIGHT_BUTTON_UP, 0, position);
	gfShiftState = shift;
	const auto after = GetInputQueueStatistics();
	const auto accepted = after.accepted - before.accepted;
	const bool queued = before.queued == 0 && accepted >= 2 && accepted <= 3 && after.dropped == before.dropped &&
		after.evictedForRelease == before.evictedForRelease && after.queued == accepted;
	std::printf("%s{\"request\":%llu,\"kind\":\"unload_input\",\"queued\":%s,\"slot\":%u,\"item\":%u,"
		"\"at\":[%d,%d]}", ReplyPrefix, static_cast<unsigned long long>(request), queued ? "true" : "false",
		unsigned(slot), unsigned(model.slots[slot].item), int(x), int(y));
	FlushReply();
}

// PASS_CLICK holder-slot incarnation teammate-slot incarnation source
//            inventory-revision: stock's item cursor over a teammate in the
// world (11.21). With the source held, one click on a point of the teammate's
// body that no other body covers, above the open panel; the shipping Screen
// sends the pass.
void ReplyPassClick(std::uint64_t request, const std::array<std::uint64_t, 6>& values, unsigned& inputs) noexcept
{
	InventoryUiObservation observation;
	const TacticalEntityId holder{static_cast<std::uint16_t>(values[0]), static_cast<std::uint32_t>(values[1])};
	const TacticalEntityId teammate{static_cast<std::uint16_t>(values[2]), static_cast<std::uint32_t>(values[3])};
	if (inputs >= MaximumInventoryUiInputs || GetCurrentScreen() != GAME_SCREEN || !ObserveInventoryUi(observation) ||
		observation.actor != holder || teammate == holder || !observation.controls.open ||
		!observation.controls.actionsEnabled || observation.controls.selectedSourceSlot != values[4] ||
		observation.owner->inventoryRevision != values[5] || observation.presentation.inventoryFor(teammate) == nullptr ||
		observation.presentation.outstandingCommandId != 0 || GetInputQueueStatistics().queued != 0)
	{
		ReplyError(request, "pass click requires the held source and an owned teammate; no retry");
		return;
	}
	std::vector<FullEngineCoopClientActorScreenBox> others;
	FullEngineCoopClientActorScreenBox body;
	bool projected = false;
	for (const TacticalActorSnapshot& candidate : observation.presentation.snapshot->actors())
	{
		FullEngineCoopClientActorScreenBox box;
		std::array<std::uint16_t, TacticalActorDisplayNameCodeUnits> name{};
		if (!ProjectFullEngineCoopClientPresentationActor(candidate.id, box, name)) continue;
		if (candidate.id == teammate) { body = box; projected = true; }
		else others.push_back(box);
	}
	std::int32_t x = -1, y = -1;
	for (std::int32_t py = body.top; projected && x < 0 && py < body.bottom; py += 2)
		for (std::int32_t px = body.left; px < body.right; px += 2)
		{
			bool covered = false;
			for (const auto& other : others) covered = covered || other.contains(px, py);
			FullEngineCoopClientPresentationInventoryClick panel;
			if (covered || (ResolveFullEngineCoopClientPresentationInventoryClick(px, py, panel) && panel.consumed))
				continue;
			x = px; y = py;
			break;
		}
	if (x < 0)
	{
		ReplyError(request, "the teammate shows no free point above the open panel; centre the camera; no retry");
		return;
	}
	++inputs;
	gusMouseXPos = static_cast<INT16>(x);
	gusMouseYPos = static_cast<INT16>(y);
	std::uint64_t accepted = 0;
	const bool queued = QueueInventoryUiPair(true, (static_cast<UINT32>(y) << 16) | static_cast<UINT32>(x), accepted);
	std::printf("%s{\"request\":%llu,\"kind\":\"pass_click\",\"queued\":%s,\"teammate\":[%u,%u],\"at\":[%d,%d]}",
		ReplyPrefix, static_cast<unsigned long long>(request), queued ? "true" : "false",
		unsigned(teammate.slot), unsigned(teammate.incarnation), int(x), int(y));
	FlushReply();
}

void ReplyRosterCapture(std::uint64_t request, const std::array<std::uint64_t, 6>& values,
	bool priorCapture, bool& captured) noexcept
{
	InventoryUiObservation observation;
	const TacticalEntityId actor{static_cast<std::uint16_t>(values[0]),
		static_cast<std::uint32_t>(values[1])};
	if (captured || GetCurrentScreen() != GAME_SCREEN || !ObserveInventoryUi(observation) ||
		observation.actor != actor || observation.controls.open ||
		observation.presentation.outstandingCommandId != 0 ||
		observation.presentation.snapshot->turn().commandsBlocked ||
		observation.owner->sessionEpoch != values[2] || observation.owner->worldGeneration != values[3] ||
		observation.owner->baselineId != values[4] || observation.owner->inventoryRevision != values[5] ||
		GetInputQueueStatistics().queued != 0)
	{
		ReplyError(request, "roster capture requires an exact closed, unlocked current game view; no retry");
		return;
	}
	// The test controls no arbitrary path. Match the native lowest-unused PNG
	// sequence, without following an existing screenshot or directory symlink.
	struct stat info{};
	const int directoryStatus = lstat("Screenshots", &info);
	if ((directoryStatus == 0 && !S_ISDIR(info.st_mode)) ||
		(directoryStatus != 0 && errno != ENOENT))
	{
		ReplyError(request, "roster screenshot directory is not private regular storage");
		return;
	}
	if (priorCapture && (lstat(InventoryScreenshot, &info) != 0 || !S_ISREG(info.st_mode)))
	{
		ReplyError(request, "earlier screenshot is missing or redirected");
		return;
	}
	const char* const path = priorCapture ? RosterAfterInventoryScreenshot : InventoryScreenshot;
	if (lstat(path, &info) == 0 || errno != ENOENT)
	{
		ReplyError(request, "roster capture refuses an existing or redirected artifact");
		return;
	}
	captured = true; // Consume this single attempt before requesting the native frame.
	PrintScreen();
	std::printf("%s{\"request\":%llu,\"kind\":\"roster_capture\",\"queued\":true,"
		"\"actor\":[%u,%u],\"session\":%llu,\"world\":%llu,\"baseline\":%llu,"
		"\"inventory_revision\":%llu,\"width\":%u,\"height\":%u,\"screenshot\":\"%s\"}",
		ReplyPrefix, static_cast<unsigned long long>(request), static_cast<unsigned>(actor.slot),
		static_cast<unsigned>(actor.incarnation), static_cast<unsigned long long>(values[2]),
		static_cast<unsigned long long>(values[3]), static_cast<unsigned long long>(values[4]),
		static_cast<unsigned long long>(values[5]), static_cast<unsigned>(SCREEN_WIDTH),
		static_cast<unsigned>(SCREEN_HEIGHT), path);
	FlushReply();
}

class InstalledClientDriver final
{
public:
	void pump() noexcept
	{
		if (disabled_ || !IsFullEngineCoopClientProcess()) return;
		if (!initialized_ && !initialize()) return;

		unsigned commands = 0;
		processLines(commands);
		if (commands < MaximumCommandsPerFrame && !disabled_)
		{
			readInput();
			processLines(commands);
		}
		if (!disabled_) AnswerMapBoxes();
	}

private:
	bool initialize() noexcept
	{
		initialized_ = true;
		// The older probes hire through the text panel; LAPTOP_STOCK turns to the player's laptop.
		UseFullEngineCoopClientHiringPanel(true);
		const int flags = fcntl(STDIN_FILENO, F_GETFL, 0);
		if (flags < 0 || fcntl(STDIN_FILENO, F_SETFL, flags | O_NONBLOCK) < 0)
		{
			ReplyError(0, "stdin nonblocking setup failed");
			disabled_ = true;
			return false;
		}
		return true;
	}

	void readInput() noexcept
	{
		if (discardingOversizedLine_)
		{
			std::array<char, MaximumInputBytes> discard{};
			const ssize_t count =
				read(STDIN_FILENO, discard.data(), discard.size());
			if (count == 0)
			{
				disabled_ = true;
				return;
			}
			if (count < 0)
			{
				if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)
					return;
				ReplyError(0, "stdin read failed");
				disabled_ = true;
				return;
			}
			const void* newline =
				std::memchr(discard.data(), '\n', static_cast<std::size_t>(count));
			if (newline == nullptr) return;
			discardingOversizedLine_ = false;
			const char* const after = static_cast<const char*>(newline) + 1;
			const std::size_t remaining = static_cast<std::size_t>(
				discard.data() + count - after);
			if (remaining != 0)
			{
				std::memcpy(buffer_.data(), after, remaining);
				buffered_ = remaining;
			}
			return;
		}

		if (buffered_ == buffer_.size())
		{
			ReplyError(0, "input line exceeds 1023 bytes");
			buffered_ = 0;
			discardingOversizedLine_ = true;
			return;
		}
		const ssize_t count = read(STDIN_FILENO, buffer_.data() + buffered_,
			buffer_.size() - buffered_);
		if (count == 0)
		{
			if (buffered_ != 0)
				ReplyError(0, "unterminated command at stdin EOF");
			buffered_ = 0;
			disabled_ = true;
			return;
		}
		if (count < 0)
		{
			if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)
				return;
			ReplyError(0, "stdin read failed");
			disabled_ = true;
			return;
		}
		buffered_ += static_cast<std::size_t>(count);
		if (buffered_ == buffer_.size() &&
			std::memchr(buffer_.data(), '\n', buffered_) == nullptr)
		{
			ReplyError(0, "input line exceeds 1023 bytes");
			buffered_ = 0;
			discardingOversizedLine_ = true;
		}
	}

	void processLines(unsigned& commands) noexcept
	{
		while (commands < MaximumCommandsPerFrame)
		{
			const void* found =
				std::memchr(buffer_.data(), '\n', buffered_);
			if (found == nullptr) return;
			const char* const newline = static_cast<const char*>(found);
			std::size_t length = static_cast<std::size_t>(
				newline - buffer_.data());
			if (length != 0 && buffer_[length - 1] == '\r') --length;
			handle(std::string_view(buffer_.data(), length));
			++commands;

			const std::size_t consumed = static_cast<std::size_t>(
				newline - buffer_.data()) + 1;
			buffered_ -= consumed;
			if (buffered_ != 0)
				std::memmove(buffer_.data(), buffer_.data() + consumed,
					buffered_);
		}
	}

	void handle(std::string_view line) noexcept
	{
		TokenCursor cursor{line};
		std::string_view operation;
		std::string_view requestToken;
		std::uint64_t request = 0;
		if (!cursor.next(operation) || !cursor.next(requestToken) ||
			!ParseInteger(requestToken, request) || request == 0)
		{
			ReplyError(0, "malformed command header");
			return;
		}
		if (InstalledGallery::View(operation, request, {cursor.remaining})) return;
		if (operation == "STATE")
		{
			if (!cursor.exhausted())
			{
				ReplyError(request, "STATE takes only a request id");
				return;
			}
			ReplyState(request);
			return;
		}
		if (operation == "CAMPAIGN")
		{
			if (!cursor.exhausted()) ReplyError(request, "CAMPAIGN takes only a request id");
			else ReplyCampaign(request);
			return;
		}
		if (operation == "CAMPAIGN_CAPTURE")
		{
			std::string_view epochToken, decisionToken; std::uint64_t epoch = 0, decision = 0;
			if (!cursor.next(epochToken) || !cursor.next(decisionToken) || !cursor.exhausted() ||
				!ParseInteger(epochToken, epoch) || !epoch || !ParseInteger(decisionToken, decision) || !decision)
				ReplyError(request, "CAMPAIGN_CAPTURE requires exact session and decision IDs");
			else ReplyCampaignCapture(request, epoch, decision, campaignCaptured_);
			return;
		}
		if (operation == "MEANWHILE_UI")
		{
			if (!cursor.exhausted()) ReplyError(request, "MEANWHILE_UI takes only a request id");
			else ReplyMeanwhileUi(request);
			return;
		}
		if (operation == "MEANWHILE_INPUT")
		{
			std::array<std::uint64_t, 5> values{}; bool parsed = true;
			for (auto& value : values)
			{
				std::string_view token;
				if (!cursor.next(token) || !ParseInteger(token, value)) { parsed = false; break; }
			}
			if (!parsed || !cursor.exhausted()) ReplyError(request, "MEANWHILE_INPUT needs session/control/groups/notice/key");
			else ReplyMeanwhileInput(request, values, campaignUiInputs_);
			return;
		}
		if (operation == "BATTLE_NOTICE_UI")
		{
			if (!cursor.exhausted()) ReplyError(request, "BATTLE_NOTICE_UI takes only a request id");
			else ReplyBattleNoticeUi(request);
			return;
		}
		if (operation == "BATTLE_NOTICE_INPUT")
		{
			std::array<std::uint64_t, 5> values{}; bool parsed = true;
			for (auto& value : values)
			{
				std::string_view token;
				if (!cursor.next(token) || !ParseInteger(token, value)) { parsed = false; break; }
			}
			if (!parsed || !cursor.exhausted()) ReplyError(request, "BATTLE_NOTICE_INPUT needs session/control/groups/notice/key");
			else ReplyBattleNoticeInput(request, values, campaignUiInputs_);
			return;
		}
		if (operation == "RETURN_MAP_UI" || operation == "RETREAT_UI")
		{
			if (!cursor.exhausted()) ReplyError(request, "RETURN_MAP_UI and RETREAT_UI take only a request id");
			else ReplyReturnMapUi(request, operation == "RETREAT_UI");
			return;
		}
		if (operation == "RETURN_MAP_INPUT")
		{
			std::array<std::uint64_t, 6> values{}; bool parsed = true;
			for (auto& value : values)
			{
				std::string_view token;
				if (!cursor.next(token) || !ParseInteger(token, value)) { parsed = false; break; }
			}
			if (!parsed || !cursor.exhausted()) ReplyError(request, "RETURN_MAP_INPUT needs session/control/groups/sector/armed/key");
			else ReplyReturnMapInput(request, values, campaignUiInputs_);
			return;
		}
		if (operation == "FIRE_TILE")
		{
			std::uint64_t values[4]{};
			bool valid = true;
			for (auto& value : values)
			{
				std::string_view token;
				valid = valid && cursor.next(token) && ParseInteger(token, value);
			}
			FullEngineCoopClientRuntime& runtime = GetFullEngineCoopClientRuntime();
			FullEngineCoopClientPresentationView presentation;
			if (!valid || !cursor.exhausted() || values[0] >= UINT16_MAX || values[1] == 0 || values[1] > UINT32_MAX ||
				values[2] > INT32_MAX || values[3] > CoopSession::MaximumTacticalFirearmAimTime ||
				!runtime.presentationView(presentation))
			{ ReplyError(request, "FIRE_TILE needs the slot/incarnation of an owned merc, a tile and an aim level"); return; }
			FullEngineCoopClientControllerView view = ControllerView(presentation);
			controller_.synchronize(view);
			controller_.cancelAttackTargeting();
			const TacticalEntityId actor{static_cast<std::uint16_t>(values[0]), static_cast<std::uint32_t>(values[1])};
			// The shipping path: F (fire targeting), a click on the tile, +/- aim, Enter.
			bool ready = controller_.selectActor(view, actor) && controller_.beginAttackTargeting(view) &&
				controller_.selectAttackTile(view, static_cast<std::int32_t>(values[2]), view.snapshot->find(actor)->level);
			const int delta = static_cast<int>(values[3]) - static_cast<int>(controller_.attackAimTime());
			if (ready && delta != 0) ready = controller_.adjustAttackAim(delta);
			const auto intent = ready ? controller_.submitFireAtTile(view) : FullEngineCoopClientIntentRequest{};
			controller_.cancelAttackTargeting();
			std::uint64_t command = 0;
			const bool submitted = intent && runtime.sendIntent(intent.actor, intent.payload) ==
				CoopSession::FullEngineCoopClientResult::Success;
			FullEngineCoopClientPresentationView refreshed;
			if (submitted && runtime.presentationView(refreshed)) command = refreshed.outstandingCommandId;
			std::printf("%s{\"request\":%llu,\"kind\":\"fire_tile\",\"submitted\":%s,\"command\":%llu}", ReplyPrefix,
				static_cast<unsigned long long>(request), submitted ? "true" : "false", static_cast<unsigned long long>(command));
			FlushReply();
			return;
		}
		if (operation == "STEALTH")
		{
			std::uint64_t values[2]{};
			bool valid = true;
			for (auto& value : values)
			{
				std::string_view token;
				valid = valid && cursor.next(token) && ParseInteger(token, value);
			}
			FullEngineCoopClientRuntime& runtime = GetFullEngineCoopClientRuntime();
			FullEngineCoopClientPresentationView presentation;
			if (!valid || !cursor.exhausted() || values[0] >= UINT16_MAX || values[1] == 0 || values[1] > UINT32_MAX ||
				!runtime.presentationView(presentation))
			{ ReplyError(request, "STEALTH needs the slot/incarnation of a visible owned merc"); return; }
			FullEngineCoopClientControllerView view = ControllerView(presentation);
			controller_.synchronize(view);
			const TacticalEntityId actor{static_cast<std::uint16_t>(values[0]), static_cast<std::uint32_t>(values[1])};
			const auto intent = controller_.selectActor(view, actor) ? controller_.toggleStealth(view) : FullEngineCoopClientIntentRequest{};
			std::uint64_t command = 0;
			const bool submitted = intent && runtime.sendIntent(intent.actor, intent.payload) ==
				CoopSession::FullEngineCoopClientResult::Success;
			FullEngineCoopClientPresentationView refreshed;
			if (submitted && runtime.presentationView(refreshed)) command = refreshed.outstandingCommandId;
			std::printf("%s{\"request\":%llu,\"kind\":\"stealth\",\"submitted\":%s,\"command\":%llu}", ReplyPrefix,
				static_cast<unsigned long long>(request), submitted ? "true" : "false", static_cast<unsigned long long>(command));
			FlushReply();
			return;
		}
		if (operation == "MELEE")
		{
			std::uint64_t values[4]{};
			bool valid = true;
			for (auto& value : values)
			{
				std::string_view token;
				valid = valid && cursor.next(token) && ParseInteger(token, value);
			}
			FullEngineCoopClientRuntime& runtime = GetFullEngineCoopClientRuntime();
			FullEngineCoopClientPresentationView presentation;
			if (!valid || !cursor.exhausted() || values[0] >= UINT16_MAX || values[1] == 0 || values[1] > UINT32_MAX ||
				values[2] >= UINT16_MAX || values[3] == 0 || values[3] > UINT32_MAX || !runtime.presentationView(presentation))
			{ ReplyError(request, "MELEE needs the slot/incarnation of an owned merc and of a hostile on its level"); return; }
			FullEngineCoopClientControllerView view = ControllerView(presentation);
			controller_.synchronize(view);
			controller_.cancelAttackTargeting();
			const TacticalEntityId actor{static_cast<std::uint16_t>(values[0]), static_cast<std::uint32_t>(values[1])};
			const TacticalEntityId target{static_cast<std::uint16_t>(values[2]), static_cast<std::uint32_t>(values[3])};
			// The Screen's own choice (ActionCursorForSelected) picks melee targeting.
			const TacticalActorSnapshot* const attacker = view.snapshot ? view.snapshot->find(actor) : nullptr;
			const bool melee = attacker &&
				FullEngineCoopClientHandActionKind(attacker->loadout.primaryHand.item, attacker->weaponMode) == 2;
			const auto intent = melee && controller_.selectActor(view, actor) &&
				controller_.beginAttackTargeting(view, true) && controller_.selectAttackTarget(view, target)
				? controller_.submitMeleeAttack(view) : FullEngineCoopClientIntentRequest{};
			controller_.cancelAttackTargeting();
			std::uint64_t command = 0;
			const bool submitted = intent && runtime.sendIntent(intent.actor, intent.payload) ==
				CoopSession::FullEngineCoopClientResult::Success;
			FullEngineCoopClientPresentationView refreshed;
			if (submitted && runtime.presentationView(refreshed)) command = refreshed.outstandingCommandId;
			std::printf("%s{\"request\":%llu,\"kind\":\"melee\",\"melee_hand\":%s,\"submitted\":%s,\"command\":%llu}",
				ReplyPrefix, static_cast<unsigned long long>(request), melee ? "true" : "false",
				submitted ? "true" : "false", static_cast<unsigned long long>(command));
			FlushReply();
			return;
		}
		if (operation == "TRAVERSE")
		{
			std::uint64_t values[3]{};
			bool valid = true;
			for (auto& value : values)
			{
				std::string_view token;
				valid = valid && cursor.next(token) && ParseInteger(token, value);
			}
			FullEngineCoopClientRuntime& runtime = GetFullEngineCoopClientRuntime();
			FullEngineCoopClientPresentationView presentation;
			if (!valid || !cursor.exhausted() || values[0] >= UINT16_MAX || values[1] == 0 || values[1] > UINT32_MAX ||
				values[2] > 1 || !runtime.presentationView(presentation))
			{ ReplyError(request, "TRAVERSE needs the slot/incarnation of a visible owned merc and 0 (J) or 1 (Shift+J)"); return; }
			FullEngineCoopClientControllerView view = ControllerView(presentation);
			controller_.synchronize(view);
			const TacticalEntityId actor{static_cast<std::uint16_t>(values[0]), static_cast<std::uint32_t>(values[1])};
			const auto intent = controller_.selectActor(view, actor) ? controller_.traverse(view, values[2] != 0)
				: FullEngineCoopClientIntentRequest{};
			std::uint64_t command = 0;
			const bool submitted = intent && runtime.sendIntent(intent.actor, intent.payload) ==
				CoopSession::FullEngineCoopClientResult::Success;
			FullEngineCoopClientPresentationView refreshed;
			if (submitted && runtime.presentationView(refreshed)) command = refreshed.outstandingCommandId;
			std::printf("%s{\"request\":%llu,\"kind\":\"traverse\",\"submitted\":%s,\"command\":%llu}", ReplyPrefix,
				static_cast<unsigned long long>(request), submitted ? "true" : "false", static_cast<unsigned long long>(command));
			FlushReply();
			return;
		}
		if (operation == "RUN_TOGGLE")
		{
			if (!cursor.exhausted()) { ReplyError(request, "RUN_TOGGLE takes only a request id"); return; }
			controller_.toggleRunning();
			std::printf("%s{\"request\":%llu,\"kind\":\"run_toggle\",\"running\":%s}", ReplyPrefix,
				static_cast<unsigned long long>(request), controller_.running() ? "true" : "false");
			FlushReply();
			return;
		}
		if (operation == "HAND_OVER_UI")
		{
			if (!cursor.exhausted()) ReplyError(request, "HAND_OVER_UI takes only a request id");
			else ReplyHandOverUi(request);
			return;
		}
		if (operation == "HAND_OVER_INPUT")
		{
			std::array<std::uint64_t, 6> values{}; bool parsed = true;
			for (auto& value : values)
			{
				std::string_view token;
				if (!cursor.next(token) || !ParseInteger(token, value)) { parsed = false; break; }
			}
			if (!parsed || !cursor.exhausted()) ReplyError(request, "HAND_OVER_INPUT needs session/selected slot/inc/armed/0/key");
			else ReplyHandOverInput(request, values, campaignUiInputs_);
			return;
		}
		if (operation == "SELECT_NEXT_INPUT")
		{
			if (!cursor.exhausted()) ReplyError(request, "SELECT_NEXT_INPUT takes only a request id");
			else ReplySelectNextInput(request, inventoryUiInputs_);
			return;
		}
		if (operation == "GIVE_INPUT")
		{
			std::array<std::uint64_t, 4> values{}; bool parsed = true;
			for (auto& value : values)
			{
				std::string_view token;
				if (!cursor.next(token) || !ParseInteger(token, value)) { parsed = false; break; }
			}
			if (!parsed || !cursor.exhausted() || values[0] > UINT16_MAX || values[1] == 0 || values[1] > UINT32_MAX ||
				values[2] > UINT16_MAX || values[3] == 0)
				ReplyError(request, "GIVE_INPUT needs actor slot, incarnation, source slot and inventory revision");
			else ReplyGiveInput(request, values, inventoryUiInputs_);
			return;
		}
		if (operation == "PANEL_NEXT_INPUT")
		{
			std::array<std::uint64_t, 2> values{}; bool parsed = true;
			for (auto& value : values)
			{
				std::string_view token;
				if (!cursor.next(token) || !ParseInteger(token, value)) { parsed = false; break; }
			}
			if (!parsed || !cursor.exhausted() || values[0] > UINT16_MAX || values[1] == 0 || values[1] > UINT32_MAX)
				ReplyError(request, "PANEL_NEXT_INPUT needs the holder's slot and incarnation");
			else ReplyPanelNextInput(request, TacticalEntityId{static_cast<std::uint16_t>(values[0]),
				static_cast<std::uint32_t>(values[1])}, inventoryUiInputs_);
			return;
		}
		if (operation == "PASS_INPUT")
		{
			std::array<std::uint64_t, 5> values{}; bool parsed = true;
			for (auto& value : values)
			{
				std::string_view token;
				if (!cursor.next(token) || !ParseInteger(token, value)) { parsed = false; break; }
			}
			if (!parsed || !cursor.exhausted() || values[0] > UINT16_MAX || values[1] == 0 || values[1] > UINT32_MAX ||
				values[2] > UINT16_MAX || values[3] == 0 || values[3] > UINT32_MAX || values[4] > UINT16_MAX)
				ReplyError(request, "PASS_INPUT needs holder slot/incarnation, recipient slot/incarnation and a pocket");
			else ReplyPassInput(request, values, inventoryUiInputs_);
			return;
		}
		if (operation == "PASS_CLICK")
		{
			std::array<std::uint64_t, 6> values{}; bool parsed = true;
			for (auto& value : values)
			{
				std::string_view token;
				if (!cursor.next(token) || !ParseInteger(token, value)) { parsed = false; break; }
			}
			if (!parsed || !cursor.exhausted() || values[0] > UINT16_MAX || values[1] == 0 || values[1] > UINT32_MAX ||
				values[2] > UINT16_MAX || values[3] == 0 || values[3] > UINT32_MAX || values[4] > UINT16_MAX ||
				values[5] == 0)
				ReplyError(request, "PASS_CLICK needs holder and teammate slot/incarnation, source and inventory revision");
			else ReplyPassClick(request, values, inventoryUiInputs_);
			return;
		}
		if (operation == "UNLOAD_INPUT")
		{
			std::array<std::uint64_t, 4> values{}; bool parsed = true;
			for (auto& value : values)
			{
				std::string_view token;
				if (!cursor.next(token) || !ParseInteger(token, value)) { parsed = false; break; }
			}
			if (!parsed || !cursor.exhausted() || values[0] > UINT16_MAX || values[1] == 0 || values[1] > UINT32_MAX ||
				values[2] > UINT16_MAX || values[3] == 0)
				ReplyError(request, "UNLOAD_INPUT needs the merc's slot, incarnation, gun slot and inventory revision");
			else ReplyUnloadInput(request, values, inventoryUiInputs_);
			return;
		}
		if (operation == "FEET_CLICK")
		{
			std::array<std::uint64_t, 3> values{}; bool parsed = true;
			for (auto& value : values)
			{
				std::string_view token;
				if (!cursor.next(token) || !ParseInteger(token, value)) { parsed = false; break; }
			}
			if (!parsed || !cursor.exhausted() || values[0] > UINT16_MAX || values[1] == 0 || values[1] > UINT32_MAX ||
				values[2] == 0)
				ReplyError(request, "FEET_CLICK needs the merc's slot, incarnation and inventory revision");
			else ReplyFeetClick(request, values, inventoryUiInputs_);
			return;
		}
		if (operation == "USE_INPUT" || operation == "MONEY_INPUT" || operation == "SPLIT_INPUT")
		{
			std::array<std::uint64_t, 4> values{}; bool parsed = true;
			for (auto& value : values)
			{
				std::string_view token;
				if (!cursor.next(token) || !ParseInteger(token, value)) { parsed = false; break; }
			}
			if (!parsed || !cursor.exhausted() || values[0] > UINT16_MAX || values[1] == 0 || values[1] > UINT32_MAX ||
				values[2] > UINT16_MAX || values[3] == 0)
				ReplyError(request, "USE_INPUT, MONEY_INPUT and SPLIT_INPUT need actor slot, incarnation, source and inventory revision");
			else if (operation == "SPLIT_INPUT") ReplySplitInput(request, values, inventoryUiInputs_);
			else ReplyUseInput(request, values, inventoryUiInputs_, operation == "MONEY_INPUT");
			return;
		}
		if (operation == "ATTACH_INPUT")
		{
			std::array<std::uint64_t, 5> values{}; bool parsed = true;
			for (auto& value : values)
			{
				std::string_view token;
				if (!cursor.next(token) || !ParseInteger(token, value)) { parsed = false; break; }
			}
			if (!parsed || !cursor.exhausted() || values[0] > UINT16_MAX || values[1] == 0 || values[1] > UINT32_MAX ||
				values[2] > UINT16_MAX || values[3] > UINT16_MAX || values[4] == 0)
				ReplyError(request, "ATTACH_INPUT needs actor slot, incarnation, source, target and inventory revision");
			else ReplyAttachInput(request, values, inventoryUiInputs_);
			return;
		}
		if (operation == "CONVERSATION")
		{
			if (!cursor.exhausted()) ReplyError(request, "CONVERSATION takes only a request id");
			else ReplyConversation(request);
			return;
		}
		if (operation == "SURRENDER_UI" || operation == "QUESTION_UI")
		{
			if (!cursor.exhausted()) ReplyError(request, "SURRENDER_UI and QUESTION_UI take only a request id");
			else ReplySharedQuestionUi(request, operation == "QUESTION_UI");
			return;
		}
		if (operation == "SURRENDER_INPUT" || operation == "QUESTION_INPUT")
		{
			std::array<std::uint64_t, 5> values{}; bool parsed = true;
			for (auto& value : values)
			{
				std::string_view token;
				if (!cursor.next(token) || !ParseInteger(token, value)) { parsed = false; break; }
			}
			if (!parsed || !cursor.exhausted()) ReplyError(request, "SURRENDER_INPUT and QUESTION_INPUT need session/control/groups/id/key");
			else ReplySharedQuestionInput(request, operation == "QUESTION_INPUT", values, campaignUiInputs_);
			return;
		}
		if (operation == "CAMPAIGN_UI")
		{
			if (!cursor.exhausted()) ReplyError(request, "CAMPAIGN_UI takes only a request id");
			else ReplyCampaignUi(request);
			return;
		}
		if (operation == "ECONOMY" || operation == "AIM_QUOTES" || operation == "AIM_UI")
		{
			if (!cursor.exhausted()) ReplyError(request,"economic observation commands take only a request id");
			else if (operation == "ECONOMY") ReplyEconomy(request);
			else if (operation == "AIM_QUOTES") ReplyAimQuotes(request);
			else ReplyAimUi(request);
			return;
		}
		if (operation == "AIM_INPUT" || operation == "AIM_CAPTURE")
		{
			AimInputArguments values{}; bool parsed = true;
			const auto count = operation == "AIM_INPUT" ? values.size() : values.size() - 1;
			for (std::size_t i = 0; i < count; ++i)
			{
				std::string_view token;
				if (!cursor.next(token) || !ParseInteger(token,values[i])) { parsed = false; break; }
			}
			if (!parsed || !cursor.exhausted() || !values[0] || !values[1] || !values[2] || !values[3] || values[4] > UINT16_MAX ||
				(values[5] != 1 && values[5] != 7 && values[5] != 14) || values[6] > 1 || values[7] > 1 || values[8] > 1 ||
				(operation == "AIM_INPUT" && (!values[9] || values[9] > 9)))
				ReplyError(request,"AIM command requires exact session/control/economy/quote/profile/days/open/armed/gear state and INPUT key 1..9");
			else if (operation == "AIM_INPUT") ReplyAimInput(request,values,aimUiInputs_);
			else ReplyAimCapture(request,values,campaignCaptured_);
			return;
		}
		if (operation == "CAMPAIGN_INPUT")
		{
			CampaignInputArguments values{};
			bool parsed = true;
			for (auto& value : values)
			{
				std::string_view token;
				if (!cursor.next(token) || !ParseInteger(token, value)) { parsed = false; break; }
			}
			if (!parsed || !cursor.exhausted() || !values[0] || !values[1] || !values[2] ||
				values[4] > 255 || values[5] > UINT32_MAX || values[6] > 16 || values[7] > 16 || values[8] > 255 ||
				!values[9] || values[9] > 22)
				ReplyError(request, "CAMPAIGN_INPUT requires exact session/control/groups/decision/group/destination/retreat state and key 1..22");
			else ReplyCampaignInput(request, values, campaignUiInputs_);
			return;
		}
		if (operation == "EXIT_GRIDS")
		{
			if (!cursor.exhausted()) ReplyError(request, "EXIT_GRIDS takes only a request id");
			else ReplyExitGrids(request);
			return;
		}
		if (operation == "SHADES")
		{
			if (!cursor.exhausted()) ReplyError(request, "SHADES takes only a request id");
			else ReplyShades(request);
			return;
		}
		if (operation == "ROOMS")
		{
			if (!cursor.exhausted()) ReplyError(request, "ROOMS takes only a request id");
			else ReplyRooms(request);
			return;
		}
		if (operation == "GROUPS")
		{
			if (!cursor.exhausted()) ReplyError(request, "GROUPS takes only a request id");
			else ReplyGroups(request);
			return;
		}
		if (operation == "MEDICAL_UI")
		{
			if (!cursor.exhausted()) ReplyError(request, "MEDICAL_UI takes only a request id");
			else ReplyMedicalUi(request, medicalUiSteps_, aidAttempted_);
			return;
		}
		if (operation == "MEDICAL_INPUT")
		{
			MedicalUiArguments values{}; bool valid = true;
			for (auto& value : values)
			{
				std::string_view token;
				valid = valid && cursor.next(token) && ParseInteger(token, value);
			}
			if (!valid || !cursor.exhausted() || values[0] < 1 || values[0] > 32 || values[1] < 1 || values[1] > 7 ||
				values[2] >= UINT16_MAX || values[3] == 0 || values[3] > UINT32_MAX || values[10] > 1 ||
				(values[10] ? (values[4] >= UINT16_MAX || values[5] == 0 || values[5] > UINT32_MAX) :
					(values[4] != UINT16_MAX || values[5] != 0)) || !values[6] || !values[7] || !values[8] || !values[9])
				ReplyError(request, "malformed exact-scope MEDICAL_INPUT arguments");
			else ReplyMedicalInput(request, values, medicalUiSteps_, aidAttempted_);
			return;
		}
		if (operation == "INVENTORY_UI")
		{
			if (!cursor.exhausted()) ReplyError(request, "INVENTORY_UI takes only a request id");
			else ReplyInventoryUi(request);
			return;
		}
		if (operation == "DROP_INPUT_UI")
		{
			if (!cursor.exhausted()) ReplyError(request, "DROP_INPUT_UI takes only a request id");
			else ReplyDropInputUi(request, dropInputSequence_);
			return;
		}
		if (operation == "DROP_INPUT")
		{
			DropInputArguments values{};
			bool valid = true;
			for (auto& value : values)
			{
				std::string_view token;
				valid = valid && cursor.next(token) && ParseInteger(token, value);
			}
			if (!valid || !cursor.exhausted() || values[0] < 1 || values[0] > 8 ||
				values[1] > UINT16_MAX || values[2] == 0 || values[2] > UINT32_MAX ||
				values[3] < 14 || values[3] >= 55 || values[4] > UINT32_MAX || values[5] > UINT32_MAX ||
				values[6] == 0 || values[7] == 0 || values[8] == 0 || values[9] == 0)
			{
				ReplyError(request, "malformed scoped DROP_INPUT arguments");
				return;
			}
			ReplyDropInput(request, values, dropInputSequence_);
			return;
		}
		if (operation == "LAPTOP_STOCK" || operation == "LAPTOP_UI")
		{
			if (!cursor.exhausted()) { ReplyError(request, "LAPTOP_STOCK and LAPTOP_UI take only a request id"); return; }
			if (operation == "LAPTOP_STOCK") UseFullEngineCoopClientHiringPanel(false);
			ReplyLaptopUi(request);
			return;
		}
		if (operation == "LAPTOP_SITE" || operation == "LAPTOP_GO")
		{
			const bool site = operation == "LAPTOP_SITE";
			std::string_view token;
			std::uint64_t page = 0, index = 0;
			if (!cursor.next(token) || !ParseInteger(token, page) ||
				(!site && (!cursor.next(token) || !ParseInteger(token, index))) || !cursor.exhausted())
				ReplyError(request, "LAPTOP_SITE takes a bookmark, LAPTOP_GO a page and an index");
			else ReplyLaptopGo(request, site, page, index);
			return;
		}
		if (operation == "LAPTOP_KEY")
		{
			std::string_view token;
			std::uint64_t key = 0;
			if (!cursor.next(token) || !ParseInteger(token, key) || !cursor.exhausted()) ReplyError(request, "LAPTOP_KEY takes a character");
			else ReplyLaptopKey(request, key);
			return;
		}
		if (operation == "CURSOR")
		{
			if (!cursor.exhausted()) ReplyError(request, "CURSOR takes only a request id");
			else ReplyCursor(request);
			return;
		}
		if (operation == "SCREENSHOT")
		{
			// The engine's own screenshot (PrintScreen): the next presented
			// frame goes to Screenshots/SCREENnnnnn.png in the client's run root.
			if (!cursor.exhausted()) ReplyError(request, "SCREENSHOT takes only a request id");
			else
			{
				PrintScreen();
				std::printf("%s{\"request\":%llu,\"kind\":\"screenshot\",\"requested\":true}", ReplyPrefix,
					static_cast<unsigned long long>(request));
				FlushReply();
			}
			return;
		}
		if (operation == "MAP")
		{
			std::array<std::uint64_t, 2> values{};
			std::string_view token;
			bool valid = true;
			for (auto& value : values) valid = valid && cursor.next(token) && ParseInteger(token, value);
			if (!valid || !cursor.exhausted()) ReplyError(request, "MAP takes a sector's x and y");
			else ReplyMap(request, values[0], values[1]);
			return;
		}
		if (operation == "MAP_HOLD")
		{
			std::array<std::uint64_t, 3> values{};
			std::string_view token, button;
			bool valid = cursor.next(token) && ParseInteger(token, values[0]) && cursor.next(token) &&
				ParseInteger(token, values[1]) && cursor.next(button) && (button == "LEFT" || button == "RIGHT") &&
				cursor.next(token) && ParseInteger(token, values[2]) && cursor.exhausted();
			if (!valid) ReplyError(request, "MAP_HOLD takes x, y, LEFT or RIGHT and a repeat count");
			else ReplyMapHold(request, values[0], values[1], button == "RIGHT", values[2]);
			return;
		}
		if (operation == "MAP_BOXES")
		{
			std::string_view token;
			const bool word = cursor.next(token);
			if (word && token != "HOLD" && token != "ANSWER") ReplyError(request, "MAP_BOXES takes HOLD, ANSWER or nothing");
			else
			{
				if (word) MapBoxesHeld = token == "HOLD";
				ReplyMapBoxes(request);
			}
			return;
		}
		if (operation == "MAP_KEY")
		{
			std::string_view token;
			if (!cursor.next(token) || !cursor.exhausted()) ReplyError(request, "MAP_KEY takes a key name");
			else ReplyMapKey(request, token);
			return;
		}
		if (operation == "MOUSE_AT")
		{
			std::array<std::uint64_t, 2> values{};
			std::string_view token;
			bool valid = true;
			for (auto& value : values) valid = valid && cursor.next(token) && ParseInteger(token, value);
			if (!valid || !cursor.exhausted()) ReplyError(request, "MOUSE_AT takes x and y");
			else ReplyMouseAt(request, values[0], values[1]);
			return;
		}
		if (operation == "CAMERA")
		{
			if (!cursor.exhausted()) ReplyError(request, "CAMERA takes only a request id");
			else ReplyCamera(request);
			return;
		}
		if (operation == "RADAR")
		{
			if (!cursor.exhausted()) ReplyError(request, "RADAR takes only a request id");
			else ReplyRadar(request);
			return;
		}
		if (operation == "TACTICAL_KEY")
		{
			std::string_view name;
			if (!cursor.next(name) || !cursor.exhausted()) ReplyError(request, "TACTICAL_KEY takes one key name");
			else ReplyTacticalKey(request, name);
			return;
		}
		if (operation == "TURN_UI" || operation == "END_TURN_CLICK")
		{
			if (!cursor.exhausted()) ReplyError(request, "turn banner verbs take only a request id");
			else if (operation == "TURN_UI") ReplyTurnUi(request);
			else ReplyEndTurnClick(request);
			return;
		}
		if (operation == "SHOP")
		{
			if (!cursor.exhausted()) ReplyError(request, "SHOP takes only a request id");
			else ReplyShop(request);
			return;
		}
		if (operation == "STOCK_PANEL")
		{
			if (!cursor.exhausted()) ReplyError(request, "STOCK_PANEL takes only a request id");
			else ReplyStockPanel(request);
			return;
		}
		if (operation == "AIM_PREVIEW")
		{
			if (!cursor.exhausted()) ReplyError(request, "AIM_PREVIEW takes only a request id");
			else ReplyAimPreview(request);
			return;
		}
		if (operation == "CHANCE")
		{
			std::array<std::uint64_t, 5> values{};
			bool valid = true;
			for (std::uint64_t& value : values)
			{
				std::string_view token;
				valid = valid && cursor.next(token) && ParseInteger(token, value);
			}
			if (!valid || !cursor.exhausted() || values[0] >= UINT16_MAX || values[2] >= UINT16_MAX || !values[1] || !values[3] ||
				values[1] > UINT32_MAX || values[3] > UINT32_MAX || values[4] > CoopSession::MaximumTacticalFirearmAimTime)
				ReplyError(request, "CHANCE takes a shooter, a target and an aim level");
			else
				ReplyChance(request, TacticalEntityId{static_cast<std::uint16_t>(values[0]), static_cast<std::uint32_t>(values[1])},
					TacticalEntityId{static_cast<std::uint16_t>(values[2]), static_cast<std::uint32_t>(values[3])},
					static_cast<std::uint8_t>(values[4]));
			return;
		}
		if (operation == "CHANCE_ANSWER")
		{
			if (!cursor.exhausted()) ReplyError(request, "CHANCE_ANSWER takes only a request id");
			else ReplyChanceAnswer(request);
			return;
		}
		if (operation == "PORTRAIT_POINT")
		{
			std::string_view token;
			std::uint64_t slot = 0, incarnation = 0;
			if (!cursor.next(token) || !ParseInteger(token, slot) || slot > UINT16_MAX || !cursor.next(token) ||
				!ParseInteger(token, incarnation) || incarnation == 0 || incarnation > UINT32_MAX || !cursor.exhausted())
				ReplyError(request, "PORTRAIT_POINT takes an actor slot and incarnation");
			else
				ReplyPortraitPoint(request, TacticalEntityId{static_cast<std::uint16_t>(slot),
					static_cast<std::uint32_t>(incarnation)});
			return;
		}
		if (operation == "SLOT_POINT")
		{
			std::string_view token;
			std::uint64_t slot = 0;
			if (!cursor.next(token) || !ParseInteger(token, slot) || !cursor.exhausted())
				ReplyError(request, "SLOT_POINT takes an inventory slot");
			else
				ReplySlotPoint(request, slot);
			return;
		}
		if (operation == "MOVE_PREVIEW")
		{
			if (!cursor.exhausted()) ReplyError(request, "MOVE_PREVIEW takes only a request id");
			else ReplyMovePreview(request);
			return;
		}
		if (operation == "DAMAGE_UI")
		{
			if (!cursor.exhausted()) ReplyError(request, "DAMAGE_UI takes only a request id");
			else ReplyDamageUi(request);
			return;
		}
		if (operation == "GRID_POINT")
		{
			std::string_view token;
			std::uint64_t grid = 0;
			if (!cursor.next(token) || !ParseInteger(token, grid) || !cursor.exhausted())
				ReplyError(request, "GRID_POINT takes a grid");
			else ReplyGridPoint(request, grid);
			return;
		}
		if (operation == "DOOR_MENU")
		{
			if (!cursor.exhausted()) ReplyError(request, "DOOR_MENU takes no arguments");
			else ReplyDoorMenu(request);
			return;
		}
		if (operation == "CENTER")
		{
			// Test plumbing: a player scrolls (arrows) or clicks the radar there.
			std::string_view token;
			std::uint64_t grid = 0;
			FullEngineCoopClientPresentationView presentation;
			const bool valid = cursor.next(token) && ParseInteger(token, grid) && cursor.exhausted() &&
				grid <= static_cast<std::uint64_t>((std::numeric_limits<std::int32_t>::max)());
			const bool centred = valid && GetFullEngineCoopClientRuntime().presentationView(presentation) &&
				CenterFullEngineCoopClientPresentationCameraAtGrid(presentation.state.worldGeneration,
					static_cast<std::int32_t>(grid));
			if (!valid) ReplyError(request, "CENTER takes a grid");
			else
			{
				std::printf("%s{\"request\":%llu,\"kind\":\"center\",\"centred\":%s}", ReplyPrefix,
					static_cast<unsigned long long>(request), centred ? "true" : "false");
				FlushReply();
			}
			return;
		}
		if (operation == "WHEEL")
		{
			std::array<std::uint64_t, 2> values{};
			std::string_view direction, modifier;
			bool valid = true;
			for (auto& value : values)
			{
				std::string_view token;
				valid = valid && cursor.next(token) && ParseInteger(token, value);
			}
			valid = valid && cursor.next(direction) && (direction == "UP" || direction == "DOWN");
			const bool alt = valid && cursor.next(modifier);
			valid = valid && (!alt || modifier == "ALT") && cursor.exhausted();
			if (!valid) ReplyError(request, "WHEEL takes x, y, UP or DOWN and optionally ALT");
			else ReplyWheel(request, values[0], values[1], direction == "UP", alt);
			return;
		}
		if (operation == "CLICK")
		{
			std::array<std::uint64_t, 2> values{};
			std::string_view button;
			bool valid = true;
			for (auto& value : values)
			{
				std::string_view token;
				valid = valid && cursor.next(token) && ParseInteger(token, value);
			}
			std::string_view modifier;
			valid = valid && cursor.next(button) && (button == "LEFT" || button == "RIGHT");
			const bool alt = valid && cursor.next(modifier);
			valid = valid && (!alt || modifier == "ALT") && cursor.exhausted();
			if (!valid) ReplyError(request, "CLICK takes x, y, LEFT or RIGHT and optionally ALT");
			else ReplyClick(request, values[0], values[1], button == "RIGHT", alt);
			return;
		}
		if (operation == "MAPCHECK")
		{
			std::string_view key;
			if (!cursor.next(key) || !cursor.exhausted()) ReplyError(request, "MAPCHECK takes a map file's name");
			else ReplyMapCheck(request, key);
			return;
		}
		if (operation == "HOVER")
		{
			if (!cursor.exhausted()) ReplyError(request, "HOVER takes only a request id");
			else ReplyHover(request);
			return;
		}
		if (operation == "ACTOR_SCREEN")
		{
			std::array<std::uint64_t, 2> values{};
			bool valid = true;
			for (auto& value : values)
			{
				std::string_view token;
				valid = valid && cursor.next(token) && ParseInteger(token, value);
			}
			if (!valid || !cursor.exhausted() || values[0] > UINT16_MAX || values[1] == 0 || values[1] > UINT32_MAX)
				ReplyError(request, "ACTOR_SCREEN takes an actor slot and incarnation");
			else ReplyActorScreen(request, TacticalEntityId{static_cast<std::uint16_t>(values[0]),
				static_cast<std::uint32_t>(values[1])});
			return;
		}
		if (operation == "MESSAGES")
		{
			if (!cursor.exhausted()) ReplyError(request, "MESSAGES takes only a request id");
			else ReplyMessages(request);
			return;
		}
		if (operation == "LOOT_UI")
		{
			if (!cursor.exhausted()) ReplyError(request, "LOOT_UI takes only a request id");
			else ReplyLootUi(request);
			return;
		}
		if (operation == "PICTURE")
		{
			std::string_view token;
			std::uint64_t grid = 0;
			if (!cursor.next(token) || !ParseInteger(token, grid) || !cursor.exhausted() || grid > 0x7fffffff)
				ReplyError(request, "PICTURE takes a grid");
			else ReplyPicture(request, static_cast<std::int32_t>(grid));
			return;
		}
		if (operation == "ROSTER_CAPTURE")
		{
			std::array<std::uint64_t, 6> values{};
			bool valid = true;
			for (auto& value : values)
			{
				std::string_view token;
				valid = valid && cursor.next(token) && ParseInteger(token, value);
			}
			if (!valid || !cursor.exhausted() || values[0] > UINT16_MAX ||
				values[1] == 0 || values[1] > UINT32_MAX || values[2] == 0 ||
				values[3] == 0 || values[4] == 0 || values[5] == 0)
			{
				ReplyError(request, "malformed scoped ROSTER_CAPTURE arguments");
				return;
			}
			ReplyRosterCapture(request, values, inventoryCaptured_ || campaignCaptured_, rosterCaptured_);
			return;
		}
		if (operation == "INVENTORY_SWAP_CLICK" || operation == "INVENTORY_SELECT_NEXT")
		{
			InventoryUiArguments values{};
			bool valid = true;
			for (auto& value : values)
			{
				std::string_view token;
				valid = valid && cursor.next(token) && ParseInteger(token, value);
			}
			const bool swapClick = operation == "INVENTORY_SWAP_CLICK";
			if (!valid || !cursor.exhausted() || values[0] > UINT16_MAX ||
				values[1] == 0 || values[1] > UINT32_MAX || values[2] > UINT16_MAX ||
				(swapClick ? values[3] > UINT16_MAX : (values[3] == 0 || values[3] > UINT32_MAX)) ||
				values[4] == 0 || values[5] == 0 || values[6] == 0 || values[7] == 0)
			{
				ReplyError(request, "malformed scoped inventory UI arguments");
				return;
			}
			if (swapClick)
				ReplyInventorySwapClick(request, values, inventorySwapContexts_, inventorySwapClicks_);
			else ReplyInventorySelectNext(request, values, inventoryActorKeys_);
			return;
		}
		if (operation == "INVENTORY_INPUT")
		{
			std::array<std::uint64_t, 5> values{};
			bool valid = true;
			for (auto& value : values)
			{
				std::string_view token;
				valid = valid && cursor.next(token) && ParseInteger(token, value);
			}
			if (!valid || !cursor.exhausted() || values[0] < 1 || values[0] > 4 ||
				values[1] > UINT16_MAX || values[2] == 0 || values[2] > UINT32_MAX ||
				values[3] > UINT16_MAX || values[4] == 0)
			{
				ReplyError(request, "malformed INVENTORY_INPUT arguments");
				return;
			}
			ReplyInventoryInput(request, static_cast<unsigned>(values[0]),
				TacticalEntityId{static_cast<std::uint16_t>(values[1]), static_cast<std::uint32_t>(values[2])},
				static_cast<std::uint16_t>(values[3]), values[4], inventoryUiInputs_, inventoryCaptured_);
			return;
		}
		if (operation == "SWAP")
		{
			std::array<std::uint64_t, 5> values{};
			bool valid = true;
			for (auto& value : values)
			{
				std::string_view token;
				valid = valid && cursor.next(token) && ParseInteger(token, value);
			}
			if (!valid || !cursor.exhausted() || values[0] > UINT16_MAX || values[1] == 0 ||
				values[1] > UINT32_MAX || values[2] > UINT16_MAX || values[3] > UINT16_MAX || values[4] == 0)
			{
				ReplyError(request, "malformed SWAP arguments");
				return;
			}
			ReplySwap(request, TacticalEntityId{static_cast<std::uint16_t>(values[0]), static_cast<std::uint32_t>(values[1])},
				static_cast<std::uint16_t>(values[2]), static_cast<std::uint16_t>(values[3]), values[4], controller_);
			return;
		}
		if (operation == "TRANSFER")
		{
			std::uint64_t values[8]{};
			bool valid = true;
			for (auto& value : values)
			{
				std::string_view token;
				valid = valid && cursor.next(token) && ParseInteger(token, value);
			}
			if (!valid || !cursor.exhausted() || values[0] >= UINT16_MAX ||
				values[1] == 0 || values[1] > UINT32_MAX || values[2] >= UINT16_MAX ||
				values[3] == 0 || values[3] > UINT32_MAX || values[4] > UINT16_MAX ||
				values[5] > UINT16_MAX || values[6] == 0 || values[7] == 0)
			{
				ReplyError(request, "malformed TRANSFER arguments");
				return;
			}
			ReplyTransfer(request,
				TacticalEntityId{static_cast<std::uint16_t>(values[0]), static_cast<std::uint32_t>(values[1])},
				TacticalEntityId{static_cast<std::uint16_t>(values[2]), static_cast<std::uint32_t>(values[3])},
				static_cast<std::uint16_t>(values[4]), static_cast<std::uint16_t>(values[5]),
				values[6], values[7], controller_);
			return;
		}
		if (operation == "DROP")
		{
			std::uint64_t values[4]{};
			bool valid = true;
			for (auto& value : values)
			{
				std::string_view token;
				valid = valid && cursor.next(token) && ParseInteger(token, value);
			}
			if (!valid || !cursor.exhausted() || values[0] >= UINT16_MAX ||
				values[1] == 0 || values[1] > UINT32_MAX || values[2] < 14 || values[2] > 54 || values[3] == 0)
			{
				ReplyError(request, "malformed DROP arguments");
				return;
			}
			ReplyDrop(request,
				TacticalEntityId{static_cast<std::uint16_t>(values[0]), static_cast<std::uint32_t>(values[1])},
				static_cast<std::uint16_t>(values[2]), values[3], controller_);
			return;
		}
		if (operation == "THROW")
		{
			std::uint64_t values[3]{};
			bool valid = true;
			for (auto& value : values)
			{
				std::string_view token;
				valid = valid && cursor.next(token) && ParseInteger(token, value);
			}
			if (!valid || !cursor.exhausted() || values[0] >= UINT16_MAX || values[1] == 0 || values[1] > UINT32_MAX ||
				values[2] > static_cast<std::uint64_t>(INT32_MAX))
			{
				ReplyError(request, "malformed THROW arguments");
				return;
			}
			ReplyThrow(request, TacticalEntityId{static_cast<std::uint16_t>(values[0]), static_cast<std::uint32_t>(values[1])},
				static_cast<std::int32_t>(values[2]), controller_);
			return;
		}
		if (operation == "WEAPON_MODE")
		{
			std::uint64_t values[2]{};
			bool valid = true;
			for (auto& value : values)
			{
				std::string_view token;
				valid = valid && cursor.next(token) && ParseInteger(token, value);
			}
			if (!valid || !cursor.exhausted() || values[0] >= UINT16_MAX || values[1] == 0 || values[1] > UINT32_MAX)
			{
				ReplyError(request, "malformed WEAPON_MODE arguments");
				return;
			}
			ReplyWeaponMode(request, TacticalEntityId{static_cast<std::uint16_t>(values[0]), static_cast<std::uint32_t>(values[1])},
				controller_);
			return;
		}
		if (operation == "DOOR")
		{
			std::uint64_t values[3]{};
			bool valid = true;
			for (auto& value : values)
			{
				std::string_view token;
				valid = valid && cursor.next(token) && ParseInteger(token, value);
			}
			if (!valid || !cursor.exhausted() || values[0] >= UINT16_MAX || values[1] == 0 || values[1] > UINT32_MAX ||
				values[2] > static_cast<std::uint64_t>(INT32_MAX))
			{
				ReplyError(request, "malformed DOOR arguments");
				return;
			}
			ReplyDoor(request, TacticalEntityId{static_cast<std::uint16_t>(values[0]), static_cast<std::uint32_t>(values[1])},
				static_cast<std::int32_t>(values[2]), controller_);
			return;
		}
		if (operation == "DOOR_ACTION")
		{
			std::uint64_t values[4]{};
			bool valid = true;
			for (auto& value : values)
			{
				std::string_view token;
				valid = valid && cursor.next(token) && ParseInteger(token, value);
			}
			if (!valid || !cursor.exhausted() || values[0] >= UINT16_MAX || values[1] == 0 || values[1] > UINT32_MAX ||
				values[2] > static_cast<std::uint64_t>(INT32_MAX) || values[3] > 255 ||
				!CoopSession::IsSupportedTacticalDoorAction(static_cast<std::uint8_t>(values[3])))
			{
				ReplyError(request, "malformed DOOR_ACTION arguments");
				return;
			}
			ReplyDoorAction(request, TacticalEntityId{static_cast<std::uint16_t>(values[0]), static_cast<std::uint32_t>(values[1])},
				static_cast<std::int32_t>(values[2]), static_cast<std::uint8_t>(values[3]), controller_);
			return;
		}
		if (operation == "PICKUP")
		{
			std::uint64_t values[6]{};
			bool valid = true;
			for (auto& value : values)
			{
				std::string_view token;
				valid = valid && cursor.next(token) && ParseInteger(token, value);
			}
			if (!valid || !cursor.exhausted() || values[0] >= UINT16_MAX ||
				values[1] == 0 || values[1] > UINT32_MAX || values[2] >= UINT32_MAX ||
				values[3] == 0 || values[3] > UINT32_MAX || values[4] < 14 || values[4] > 54 || values[5] == 0)
			{
				ReplyError(request, "malformed PICKUP arguments");
				return;
			}
			ReplyPickup(request,
				TacticalEntityId{static_cast<std::uint16_t>(values[0]), static_cast<std::uint32_t>(values[1])},
				TacticalWorldItemId{static_cast<std::uint32_t>(values[2]), static_cast<std::uint32_t>(values[3])},
				static_cast<std::uint16_t>(values[4]), values[5], controller_);
			return;
		}
		if (operation == "STOP")
		{
			std::array<std::uint64_t, 2> values{};
			bool valid = true;
			for (auto& value : values)
			{
				std::string_view token;
				valid = valid && cursor.next(token) && ParseInteger(token, value);
			}
			if (!valid || !cursor.exhausted() || values[0] >= UINT16_MAX ||
				values[1] == 0 || values[1] > UINT32_MAX)
			{
				ReplyError(request, "malformed STOP arguments");
				return;
			}
			ReplyStop(request,
				TacticalEntityId{static_cast<std::uint16_t>(values[0]), static_cast<std::uint32_t>(values[1])},
				controller_);
			return;
		}
		if (operation == "AID")
		{
			std::array<std::uint64_t, 4> values{};
			bool valid = true;
			for (auto& value : values)
			{
				std::string_view token;
				valid = valid && cursor.next(token) && ParseInteger(token, value);
			}
			if (!valid || !cursor.exhausted() || values[0] >= UINT16_MAX || values[2] >= UINT16_MAX ||
				values[1] == 0 || values[1] > UINT32_MAX || values[3] == 0 || values[3] > UINT32_MAX ||
				aidAttempted_) // the medic may be its own patient (self-aid)
			{
				ReplyError(request, "malformed or repeated AID request; no replay");
				return;
			}
			aidAttempted_ = true;
			ReplyAid(request,
				TacticalEntityId{static_cast<std::uint16_t>(values[0]), static_cast<std::uint32_t>(values[1])},
				TacticalEntityId{static_cast<std::uint16_t>(values[2]), static_cast<std::uint32_t>(values[3])}, controller_);
			return;
		}
		if (operation == "FIRE")
		{
			std::string_view shooterSlotToken;
			std::string_view shooterIncarnationToken;
			std::string_view targetSlotToken;
			std::string_view targetIncarnationToken;
			std::uint64_t shooterSlot = 0;
			std::uint64_t shooterIncarnation = 0;
			std::uint64_t targetSlot = 0;
			std::uint64_t targetIncarnation = 0;
			// An optional fifth value is the aim level; without it the shot is unaimed.
			std::string_view aimToken;
			std::uint64_t aim = 0;
			if (!cursor.next(shooterSlotToken) ||
				!cursor.next(shooterIncarnationToken) ||
				!cursor.next(targetSlotToken) ||
				!cursor.next(targetIncarnationToken) ||
				(cursor.next(aimToken) && (!ParseInteger(aimToken, aim) ||
					aim > CoopSession::MaximumTacticalFirearmAimTime)) || !cursor.exhausted() ||
				!ParseInteger(shooterSlotToken, shooterSlot) ||
				!ParseInteger(shooterIncarnationToken, shooterIncarnation) ||
				!ParseInteger(targetSlotToken, targetSlot) ||
				!ParseInteger(targetIncarnationToken, targetIncarnation) ||
				shooterSlot > (std::numeric_limits<std::uint16_t>::max)() ||
				targetSlot > (std::numeric_limits<std::uint16_t>::max)() ||
				shooterIncarnation == 0 || targetIncarnation == 0 ||
				shooterIncarnation > (std::numeric_limits<std::uint32_t>::max)() ||
				targetIncarnation > (std::numeric_limits<std::uint32_t>::max)())
			{
				ReplyError(request, "malformed FIRE arguments");
				return;
			}
			ReplyFire(request,
				TacticalEntityId{static_cast<std::uint16_t>(shooterSlot),
					static_cast<std::uint32_t>(shooterIncarnation)},
				TacticalEntityId{static_cast<std::uint16_t>(targetSlot),
					static_cast<std::uint32_t>(targetIncarnation)},
				static_cast<std::uint8_t>(aim), controller_);
			return;
		}
		if (operation == "STAND")
		{
			std::string_view slotToken, incarnationToken;
			std::uint64_t slot = 0, incarnation = 0;
			if (!cursor.next(slotToken) || !cursor.next(incarnationToken) || !cursor.exhausted() ||
				!ParseInteger(slotToken, slot) || !ParseInteger(incarnationToken, incarnation) ||
				slot >= UINT16_MAX || !incarnation || incarnation > UINT32_MAX)
			{
				ReplyError(request, "malformed STAND arguments");
				return;
			}
			ReplyStand(request, TacticalEntityId{static_cast<std::uint16_t>(slot),
				static_cast<std::uint32_t>(incarnation)}, controller_);
			return;
		}
		if (operation == "CROUCH")
		{
			std::string_view slotToken, incarnationToken;
			std::uint64_t slot = 0, incarnation = 0;
			if (!cursor.next(slotToken) || !cursor.next(incarnationToken) || !cursor.exhausted() ||
				!ParseInteger(slotToken, slot) || !ParseInteger(incarnationToken, incarnation) ||
				slot >= UINT16_MAX || !incarnation || incarnation > UINT32_MAX)
			{
				ReplyError(request, "malformed CROUCH arguments");
				return;
			}
			ReplyCrouch(request, TacticalEntityId{static_cast<std::uint16_t>(slot),
				static_cast<std::uint32_t>(incarnation)}, controller_);
			return;
		}
		if (operation == "RELOAD")
		{
			std::string_view slotToken;
			std::string_view incarnationToken;
			std::uint64_t slot = 0;
			std::uint64_t incarnation = 0;
			if (!cursor.next(slotToken) || !cursor.next(incarnationToken) ||
				!cursor.exhausted() || !ParseInteger(slotToken, slot) ||
				!ParseInteger(incarnationToken, incarnation) ||
				slot > (std::numeric_limits<std::uint16_t>::max)() ||
				incarnation == 0 ||
				incarnation > (std::numeric_limits<std::uint32_t>::max)())
			{
				ReplyError(request, "malformed RELOAD arguments");
				return;
			}
			ReplyReload(request,
				TacticalEntityId{static_cast<std::uint16_t>(slot),
					static_cast<std::uint32_t>(incarnation)}, controller_);
			return;
		}
		if (operation == "ENDTURN" || operation == "PASS_INTERRUPT")
		{
			std::string_view slotToken, incarnationToken, serialToken;
			std::uint64_t slot = 0, incarnation = 0, serial = 0;
			const bool pass = operation == "PASS_INTERRUPT";
			if (!cursor.next(slotToken) || !cursor.next(incarnationToken) ||
				(pass && (!cursor.next(serialToken) ||
					!ParseInteger(serialToken, serial) || serial == 0)) ||
				!cursor.exhausted() || !ParseInteger(slotToken, slot) ||
				!ParseInteger(incarnationToken, incarnation) ||
				slot > (std::numeric_limits<std::uint16_t>::max)() ||
				incarnation == 0 ||
				incarnation > (std::numeric_limits<std::uint32_t>::max)())
			{
				ReplyError(request, "malformed turn command arguments");
				return;
			}
			ReplyTurn(request,
				TacticalEntityId{static_cast<std::uint16_t>(slot),
					static_cast<std::uint32_t>(incarnation)}, serial, controller_);
			return;
		}
		if (operation != "MOVE")
		{
			ReplyError(request, "unknown command");
			return;
		}

		std::string_view slotToken;
		std::string_view incarnationToken;
		std::string_view gridToken;
		std::uint64_t slot = 0;
		std::uint64_t incarnation = 0;
		std::int64_t grid = 0;
		if (!cursor.next(slotToken) || !cursor.next(incarnationToken) ||
			!cursor.next(gridToken) || !cursor.exhausted() ||
			!ParseInteger(slotToken, slot) ||
			!ParseInteger(incarnationToken, incarnation) ||
			!ParseInteger(gridToken, grid) ||
			slot > (std::numeric_limits<std::uint16_t>::max)() ||
			incarnation == 0 ||
			incarnation > (std::numeric_limits<std::uint32_t>::max)() ||
			grid < (std::numeric_limits<std::int32_t>::min)() ||
			grid > (std::numeric_limits<std::int32_t>::max)())
		{
			ReplyError(request, "malformed MOVE arguments");
			return;
		}
		ReplyMove(request,
			TacticalEntityId{static_cast<std::uint16_t>(slot),
				static_cast<std::uint32_t>(incarnation)},
			static_cast<std::int32_t>(grid), controller_);
	}

	FullEngineCoopClientController controller_;
	std::array<char, MaximumInputBytes> buffer_{};
	std::size_t buffered_ = 0;
	bool initialized_ = false;
	bool disabled_ = false;
	bool discardingOversizedLine_ = false;
	unsigned inventoryUiInputs_ = 0;
	unsigned campaignUiInputs_ = 0;
	unsigned aimUiInputs_ = 0;
	bool inventoryCaptured_ = false;
	bool rosterCaptured_ = false;
	bool campaignCaptured_ = false;
	unsigned inventoryActorKeys_ = 0;
	unsigned inventorySwapClicks_ = 0;
	std::array<InventoryUiArguments, MaximumInventoryUiSwapClicks> inventorySwapContexts_{};
	DropInputSequence dropInputSequence_;
	unsigned medicalUiSteps_ = 0;
	bool aidAttempted_ = false;
};
}

// sgp.cpp is compiled for the installed-data test executable only with the
// token-local definition GameLoop=FullEngineCoopInstalledTestGameLoop. This
// translation unit is deliberately compiled without that definition: the
// wrapper advances the real production loop before observing or submitting.
void FullEngineCoopInstalledTestGameLoop()
{
	GameLoop();
	static InstalledClientDriver driver;
	driver.pump();
	InstalledGallery::ViewFrame();
}
