#include "FullEngineCoopClientScreen.h"
#include "CoopClientAssignments.h"
#include "CoopClientAtmosphere.h"
#include "CoopClientAtmospherePolicy.h"
#include "CoopClientBattleMenus.h"
#include "CoopClientAutoResolve.h"
#include "CoopClientPlacement.h"
#include "CoopClientBook.h"
#include "CoopClientMirror.h"
#include "CoopClientStockScreens.h"
#include "CoopClientScenes.h"
#include "CoopClientVehicles.h"
#include "CoopClientVehicleSeats.h"
#include "CoopClientMessages.h"
#include "CoopClientOverheadMap.h"
#include "CoopClientPages.h"
#include "CoopClientMapDetails.h"
#include "CoopClientRadar.h"
#include "CoopClientCountry.h"
#include "CoopClientSquadOrders.h"
#include "CoopClientSkills.h"
#include "CoopClientShop.h"
#include "CoopClientItemGesturePlan.h"
#include "CoopClientItemGestures.h"
#include "CoopClientTacticalKeys.h"
#include "CoopClientWorldUse.h"
#include "CoopClientWorldUsePolicy.h"
#include "CoopClientSpeech.h"
#include "CoopClientTalkTarget.h"

#include "FullEngineCoopClientController.h"
#include "FullEngineCoopClientCursorDecoration.h"
#include "FullEngineCoopClientCursorPolicy.h"
#include "FullEngineCoopClientDoorMenuPolicy.h"
#include "FullEngineCoopClientEdgeScroll.h"
#include "FullEngineCoopClientItemWalk.h"
#include "FullEngineCoopClientAidWalk.h"
#include "FullEngineCoopClientFirstAidPolicy.h"
#include "FullEngineCoopClientHandItemBox.h"
#include "FullEngineCoopClientHandItemOrder.h"
#include "FullEngineCoopClientHoverPolicy.h"
#include "FullEngineCoopClientMedicalInput.h"
#include "FullEngineCoopClientMessageLogPolicy.h"
#include "FullEngineCoopClientCampaignActionInput.h"
#include "FullEngineCoopClientSurrenderInput.h"
#include "FullEngineCoopClientNpcQuestionInput.h"
#include "FullEngineCoopClientBattleNoticeInput.h"
#include "FullEngineCoopClientReturnToMapInput.h"
#include "FullEngineCoopClientHandOverInput.h"
#include "FullEngineCoopClientMovementMode.h"
#include "FullEngineCoopClientOrderRefusal.h"
#include "FullEngineCoopClientMeanwhileInput.h"
#include "FullEngineCoopClientCampaignHireInput.h"
#include "FullEngineCoopClientCampaignStatusText.h"
#include "FullEngineCoopClientCampaignTimeInput.h"
#include "FullEngineCoopClientMapMessages.h"
#include "FullEngineCoopClientMapPanel.h"
#include "FullEngineCoopClientMapRoutes.h"
#include "FullEngineCoopClientMapContract.h"
#include "FullEngineCoopClientMapContractPanel.h"
#include "FullEngineCoopClientMapAssign.h"
#include "FullEngineCoopClientMapAssignPanel.h"
#include "FullEngineCoopClientMapBoxes.h"
#include "FullEngineCoopClientMapBattlePanel.h"
#include "FullEngineCoopClientMapTeamPanel.h"
#include "FullEngineCoopClientMapTime.h"
#include "FullEngineCoopClientMapTimeLead.h"
#include "CoopClientCampaignStart.h"
#include "FullEngineCoopClientMapTravelRefusal.h"
#include "FullEngineCoopClientMapView.h"
#include "FullEngineCoopClientMapLanding.h"
#include "FullEngineCoopClientMapSectorBox.h"
#include "FullEngineCoopClientStrategicMap.h"
#include "FullEngineCoopClientMapMilitiaBoxes.h"
#include "FullEngineCoopClientTextWrap.h"
#include "FullEngineCoopClientPresentationCommandFeedback.h"
#include "FullEngineCoopClientPresentationInput.h"
#include "FullEngineCoopClientPresentationInteraction.h"
#include "FullEngineCoopClientPresentationInventory.h"
#include "FullEngineCoopClientPresentationMapPlan.h"
#include "FullEngineCoopClientPresentationRuntime.h"
#include "FullEngineCoopClientPresentationStaticGeometry.h"
#include "FullEngineCoopClientRefusalWords.h"
#include "FullEngineCoopClientRuntime.h"
#include "FullEngineCoopClientSectorExit.h"
#include "FullEngineCoopClientItemListsPanel.h"
#include "FullEngineCoopClientTalkPanel.h"
#include "CoopClientItemBox.h"
#include "CoopClientMercPicks.h"
#include "CoopClientPanelOrders.h"
#include "CoopClientMercRecords.h"
#include "CoopClientStockPanels.h"
#include "CoopClientBattleView.h"
#include "CoopClientMapBoxes.h"
#include "CoopClientMapCharacter.h"
#include "CoopClientMapColours.h"
#include "CoopClientMapInventory.h"
#include "CoopClientMapGroup.h"
#include "CoopClientMapKeys.h"
#include "CoopClientMapLevels.h"
#include "CoopClientMapNotes.h"
#include "CoopClientMapPeople.h"
#include "CoopClientMapTips.h"

#include "Cursor Control.h"
#include "Cursors.h"
#include "CursorStateModel.h"
#include "Font Control.h"
#include "MercTextBox.h"
#include "message.h"
#include "GameSettings.h"
#include "Interface.h"
#include "Text.h"
#include "Render Dirty.h"
#include "english.h"
#include "input.h"
#include "renderworld.h"
#include "local.h"
#include "sgp.h"
#include "strategicmap.h"
#include "Strategic Movement.h"
#include "Campaign Types.h"
#include "Overhead Types.h"
#include "Animation Control.h"
#include "Animation Data.h"
#include "Auto Bandage.h"
#include "Assignments.h"
#include "Map Screen Interface.h"
#include "Map Screen Interface Map.h"
#include "Vehicles.h"
#include "Weapons.h"
#include "Soldier Components.h"

#include <Engine/Adapters/JA2/TacticalWorldSnapshot.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <array>
#include <cstdarg>
#include <cwchar>
#include <iterator>
#include <limits>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

// Stock's Continue and Stop button words (S4c's notice box), declared where
// they are used, as MessageBoxScreen.cpp and Map Screen Interface.cpp do:
// Text.h's legacy externs are a closed cohort.
extern STR16 pUpdatePanelButtons[];
// Stock's words about the landing zone, as mapscreen.cpp declares them.
extern STR16 pBullseyeStrings[];

namespace
{
FullEngineCoopClientController Controller;
CoopSession::FullEngineCoopClientResult LastSendResult =
	CoopSession::FullEngineCoopClientResult::Success;
bool HaveSendResult = false;
std::uint64_t LastSendWorldGeneration = 0;
FullEngineCoopClientRetirementConfirmation RetirementConfirmation;
FullEngineCoopClientCampaignActionInput CampaignActionInput;
// The stock strategic map's route plot (S1), and whether this frame drew the map.
FullEngineCoopClientMapPlot MapPlot;
bool MapShown = false;
// The squads the plotted route is for, the plot's own first: stock's move box may send more.
std::vector<StrategicGroupId> MapPlotGroups;
// Stock's ETA box while a route is plotted (map E1), from the server's travel preview.
FullEngineCoopClientMapEta MapEta;
// Stock's map filters (S6a): this player's own view, kept for the session.
FullEngineCoopClientMapFilters MapFilters;
// Stock's map bottom panel (S3): shown with the map; its time controls; the
// control a button press latched (released over it, it acts) and whether the
// right button pressed it; the message list (S3d) and its next held step.
bool MapPanelShown = false;
FullEngineCoopClientMapTime MapTime;
FullEngineCoopClientMapPanelHit MapPanelPressed = FullEngineCoopClientMapPanelHit::None;
bool MapPanelPressedRight = false;
FullEngineCoopClientMapMessages MapMessages;
std::uint64_t MapMessageRepeatAt = 0;
// Stock's team list beside the map (S2a): its order and selection; whether
// the map was open last frame (opening it rebuilds the list, as stock's map
// screen entry does) and whether this frame shows the list; the session it
// follows; the sort button a press latched; the replicated team and its
// names this frame; and the texts the rows draw.
FullEngineCoopClientMapTeam MapTeam;
bool MapTeamOpen = false, MapTeamShown = false, MapTeamKnown = false;
// Stock's character panel left of the map: whether its people changed this frame, the
// button of it that is held down, and what of the client's own lines the player was told.
bool MapPeopleChanged = false;
CoopClientMapCharacterPart MapCharacterPressed = CoopClientMapCharacterPart::None;
CoopClientMapNotes MapNotes;
bool MapNotesTold = false;
// Until when Esc does not leave the map: the other player may answer a box just before it.
std::uint64_t MapEscapeRests = 0;
// Stock's pre-battle panel over the map (S4a), and the button held down on it.
bool MapBattleShown = false;
std::size_t MapBattlePressed = FullEngineCoopClientMapBattle::Buttons;
// Stock's reinforcement question in its YES/NO box (S4b), the button held
// down on it, and its text.
bool MapReinforcementShown = false;
std::int32_t MapReinforcementPressed = -1;
// Stock's boxes on the time controls (S5d) and the button held down on one.
FullEngineCoopClientMapTimeLead MapTimeLead;
std::int32_t MapTimeLeadPressed = -1;
// Stock's OK box that says why a squad may not travel, and its pressed button.
FullEngineCoopClientMapTravelRefusal MapTravelRefusal;
std::int32_t MapTravelRefusalPressed = -1;
CHAR16 MapTravelRefusalText[256] = {};
CHAR16 MapReinforcementText[256] = {};
// Stock's question whether squads attack together (wall 2) in the same box,
// the button held down on it, and its text (stock's own size).
bool MapCoordinationShown = false;
std::int32_t MapCoordinationPressed = -1;
CHAR16 MapCoordinationText[255] = {};
// Stock's notice that a squad has noticed someone (S4c) in the same box, the
// button held down on it, and its text.
bool MapNoticeShown = false;
// Stock's "Game Paused" box (S5c): shown while the player's pause stands.
bool MapPausedShown = false;
std::int32_t MapNoticePressed = -1;
CHAR16 MapNoticeText[256] = {};
std::uint64_t MapTeamSession = 0;
std::int32_t MapTeamPressed = -1;
CoopSession::CoopCampaignTeam MapTeamReplica;
FullEngineCoopClientMapTeam::Names MapTeamNames{};
// The server's map record this frame (M1b: stock's militia boxes and the
// answers behind Militia's note), and whether it is known for the session.
bool MapMilitiaKnown = false;
CoopSession::CoopCampaignMap MapMilitiaReplica;
// What the team knows of the country this frame (its shading, enemies, mines,
// sites, items and landing zone), or null while the server has not said.
const CoopSession::CoopCampaignKnowledge* MapKnowledge = nullptr;
// Stock's two clicks on the landing zone, and the sector whose information
// box is open (none: no box) with its Exit button held down.
FullEngineCoopClientMapLanding MapLanding;
FullEngineCoopClientMapPlot::Sector MapSectorBox;
bool MapSectorBoxExitPressed = false, MapSectorBoxInventoryPressed = false;
// The sector the tactical view last showed: stock's map screen opens on the
// loaded sector, and the server unloads it before the client's map opens.
FullEngineCoopClientMapTeam::Sector MapTeamTacticalSector{};
struct MapTeamRowText
{
	std::array<wchar_t, 32> name{}, assignment{}, location{}, destination{}, departure{};
};
std::array<MapTeamRowText, FullEngineCoopClientMapTeamMostRows> MapTeamTexts{};
// Stock's contract menu from the list's contract column (S2b), the YES or NO
// button its "Are you sure?" holds down, the menu's texts this frame, and the
// y of its merc's row when it opened (the menu moves with the row).
FullEngineCoopClientMapContract MapContract;
std::int32_t MapContractPressed = -1;
std::int32_t MapContractRowY = 0;
std::array<std::array<wchar_t, 64>, FullEngineCoopClientMapContractLines> MapContractTexts{};
// Stock's assignment menu from the list's Assignment column (S2c), the OK
// button its message holds down, the On Duty line and message this frame,
// and where its first box sits this frame.
FullEngineCoopClientMapAssign MapAssign;
std::int32_t MapAssignPressed = -1;
std::array<wchar_t, 64> MapAssignOnDuty{};
// The squad box's lines this frame (S2d), a squad each.
std::array<std::array<wchar_t, 64>, CoopSession::CoopCampaignSquads> MapAssignSquadTexts{};
std::array<wchar_t, 160> MapAssignText{};
std::int32_t MapAssignX = 0, MapAssignY = 0;
// The same menu stands beside a merc in a loaded sector (the right button held on them).
bool SectorAssign = false;
FullEngineCoopClientSurrenderInput SurrenderInput;
FullEngineCoopClientNpcQuestionInput NpcQuestionInput;
FullEngineCoopClientBattleNoticeInput BattleNoticeInput;
FullEngineCoopClientReturnToMapInput ReturnToMapInput;
FullEngineCoopClientHandOverInput HandOverInput;
FullEngineCoopClientMeanwhileInput MeanwhileInput;
FullEngineCoopClientCampaignHireInput CampaignHireInput;
// Only the installed probes still hire through the text panel; players have stock's laptop.
bool TextHiringPanel = false;
std::uint64_t ScreenFrame = 0;
bool PreviousPresentationReady = false;

FullEngineCoopClientCampaignHireKey CampaignHireKey(UINT32 key) noexcept
{
	using Key = FullEngineCoopClientCampaignHireKey;
	switch (key)
	{
		case TAB: case ']': case DNARROW: return Key::Next;
		case '[': case UPARROW: return Key::Previous;
		case '1': return Key::OneDay;
		case '2': return Key::SevenDays;
		case '3': return Key::FourteenDays;
		case 'g': case 'G': return Key::Equipment;
		case ENTER: return Key::Confirm;
		case ESC: return Key::Cancel;
	}
	return Key::None;
}

// CoopTacticalIntent deliberately carries the authority's raw JA2 movement
// animation ID. These are the stable non-fast defaults from AnimationStates;
// the server still validates them against the live assigned actor.

const wchar_t* SendResultName(
	CoopSession::FullEngineCoopClientResult result) noexcept
{
	switch (result)
	{
		case CoopSession::FullEngineCoopClientResult::Success:
			return L"sent";
		case CoopSession::FullEngineCoopClientResult::InvalidConfiguration:
			return L"invalid configuration";
		case CoopSession::FullEngineCoopClientResult::InvalidState:
			return L"client not ready";
		case CoopSession::FullEngineCoopClientResult::InvalidMessage:
			return L"invalid message";
		case CoopSession::FullEngineCoopClientResult::CompatibilityMismatch:
			return L"compatibility mismatch";
		case CoopSession::FullEngineCoopClientResult::AdmissionRejected:
			return L"admission rejected";
		case CoopSession::FullEngineCoopClientResult::WireFailure:
			return L"network write failed";
		case CoopSession::FullEngineCoopClientResult::ResyncRequired:
			return L"resync required";
		case CoopSession::FullEngineCoopClientResult::IntentOutstanding:
			return L"command already pending";
		case CoopSession::FullEngineCoopClientResult::ActorNotAssigned:
			return L"actor is not assigned";
		case CoopSession::FullEngineCoopClientResult::InvalidIntent:
			return L"invalid command";
		case CoopSession::FullEngineCoopClientResult::SequenceExhausted:
			return L"command sequence exhausted";
		case CoopSession::FullEngineCoopClientResult::AllocationFailure:
			return L"allocation failure";
		case CoopSession::FullEngineCoopClientResult::CredentialStorageFailure:
			return L"credential storage failed";
		case CoopSession::FullEngineCoopClientResult::CredentialRetirementPending:
			return L"leave is committing";
		case CoopSession::FullEngineCoopClientResult::SelfRetirementRejected:
			return L"server retirement capacity reached";
		case CoopSession::FullEngineCoopClientResult::CredentialRetired:
			return L"left server";
	}
	return L"unknown result";
}

FullEngineCoopClientPresentationLocalFailure LocalFailureFor(
	CoopSession::FullEngineCoopClientResult result) noexcept
{
	using Failure = FullEngineCoopClientPresentationLocalFailure;
	switch (result)
	{
		case CoopSession::FullEngineCoopClientResult::Success:
			return Failure::None;
		case CoopSession::FullEngineCoopClientResult::InvalidConfiguration:
			return Failure::InvalidConfiguration;
		case CoopSession::FullEngineCoopClientResult::InvalidState:
			return Failure::InvalidState;
		case CoopSession::FullEngineCoopClientResult::InvalidMessage:
			return Failure::InvalidMessage;
		case CoopSession::FullEngineCoopClientResult::CompatibilityMismatch:
			return Failure::CompatibilityMismatch;
		case CoopSession::FullEngineCoopClientResult::AdmissionRejected:
			return Failure::AdmissionRejected;
		case CoopSession::FullEngineCoopClientResult::WireFailure:
			return Failure::WireFailure;
		case CoopSession::FullEngineCoopClientResult::ResyncRequired:
			return Failure::ResyncRequired;
		case CoopSession::FullEngineCoopClientResult::IntentOutstanding:
			return Failure::IntentOutstanding;
		case CoopSession::FullEngineCoopClientResult::ActorNotAssigned:
			return Failure::ActorNotAssigned;
		case CoopSession::FullEngineCoopClientResult::InvalidIntent:
			return Failure::InvalidIntent;
		case CoopSession::FullEngineCoopClientResult::SequenceExhausted:
			return Failure::SequenceExhausted;
		case CoopSession::FullEngineCoopClientResult::AllocationFailure:
			return Failure::AllocationFailure;
		case CoopSession::FullEngineCoopClientResult::CredentialStorageFailure:
			return Failure::CredentialStorageFailure;
		case CoopSession::FullEngineCoopClientResult::
			CredentialRetirementPending:
			return Failure::CredentialRetirementPending;
		case CoopSession::FullEngineCoopClientResult::SelfRetirementRejected:
			return Failure::SelfRetirementRejected;
		case CoopSession::FullEngineCoopClientResult::CredentialRetired:
			return Failure::CredentialRetired;
	}
	return Failure::None;
}

FullEngineCoopClientControllerView ControllerView(
	const FullEngineCoopClientPresentationView& view) noexcept
{
	return FullEngineCoopClientControllerView{
		view.snapshot, view.assignedActors.data(), view.assignedActorCount,
		view.outstandingCommandId, view.resynchronizing, view.ownerInventories.data()};
}

std::uint16_t MovementModeFor(const TacticalActorSnapshot& actor,
	bool& valid) noexcept
{
	std::uint16_t mode = Ja2WalkingMovementMode;
	valid = FullEngineCoopClientMovementModeFor(actor, Controller.running(), mode);
	return mode;
}

// The refusal the lane showed last (RefreshReceiptRefusal).
FullEngineCoopClientReceiptLaneMark ReceiptLaneShown;

bool SayWhyNoOrder(const FullEngineCoopClientControllerView&, bool = false) noexcept;

bool Submit(FullEngineCoopClientIntentRequest request,
	FullEngineCoopClientControllerView& view) noexcept
{
	if (!request)
	{
		(void)SayWhyNoOrder(view);
		return false;
	}
	// Whoever drives has their feet on the pedals: an open pack holds only people on foot.
	if (std::holds_alternative<CoopSession::MoveTacticalIntent>(request.payload) && view.snapshot != nullptr &&
		CoopClientRideOf(request.actor) == CoopClientRide::OnFoot &&
		CoopClientPackHoldsTheMerc(*view.snapshot, request.actor)) return false;
	// Any command sent ends stock's turn-based confirm mode (11.20).
	Controller.disarmMove();
	LastSendResult = GetFullEngineCoopClientRuntime().sendIntent(
		request.actor, request.payload);
	HaveSendResult = LastSendResult !=
		CoopSession::FullEngineCoopClientResult::Success;
	LastSendWorldGeneration = HaveSendResult && view.snapshot != nullptr
		? view.snapshot->epoch() : 0;
	if (LastSendResult != CoopSession::FullEngineCoopClientResult::Success)
	{
		// A failed send may retire the core's borrowed private cache. Never let
		// another queued input atom use a pointer from before that reset.
		view.ownerInventories = nullptr;
		Controller.closeInventory();
		return false;
	}
	if (const auto* move = std::get_if<CoopSession::MoveTacticalIntent>(&request.payload); move && view.snapshot)
		if (const TacticalActorSnapshot* const merc = view.snapshot->find(request.actor); merc &&
			CoopClientAnswersMove(merc->grid, move->destinationGrid, view.snapshot->dimensions().columns))
			SayCoopClientOk(merc->profile, merc->presentation.bodyType, merc->grid);
	// And to the vehicle they are to get into (VehicleSelection::Functions).
	if (const auto* ride = std::get_if<CoopSession::UseVehicleTacticalIntent>(&request.payload);
		ride && ride->use == CoopSession::VehicleUse::Enter && view.snapshot)
		if (const TacticalActorSnapshot* const merc = view.snapshot->find(request.actor))
			SayCoopClientOk(merc->profile, merc->presentation.bodyType, merc->grid);
	// The core acquires the one-command lock synchronously. Mirror it in this
	// frame's borrowed controller view so queued key events cannot submit again.
	FullEngineCoopClientPresentationView refreshed;
	view.outstandingCommandId =
		GetFullEngineCoopClientRuntime().presentationView(refreshed)
		? refreshed.outstandingCommandId : 1;
	// The number of an order that got lost is used again: its refusal may show.
	if (!refreshed.hasLastReceipt) ReceiptLaneShown = {};
	return true;
}

// An order that goes by itself once a merc has arrived somewhere. One that cannot
// go yet is tried again a little later without a word: nobody clicked just now.
bool SubmitOnArrival(const FullEngineCoopClientIntentRequest& request,
	FullEngineCoopClientControllerView& view) noexcept
{
	return request && Submit(request, view);
}

bool RequestSelfRetirement() noexcept
{
	FullEngineCoopClientRuntime& runtime = GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView presentation;
	const std::uint64_t attemptedWorldGeneration =
		runtime.presentationView(presentation) && presentation.snapshot != nullptr
			? presentation.state.worldGeneration : 0;
	LastSendResult = runtime.requestSelfRetirement();
	HaveSendResult = LastSendResult !=
		CoopSession::FullEngineCoopClientResult::Success;
	LastSendWorldGeneration = HaveSendResult ? attemptedWorldGeneration : 0;
	return LastSendResult == CoopSession::FullEngineCoopClientResult::Success;
}

// Stock auto-bandage (5.6) runs in this secured sector (the server's status).
bool AutoBandageRunning() noexcept
{
	CoopSession::CoopCampaignStatus status;
	bool leader = false;
	return GetFullEngineCoopClientRuntime().campaignStatus(status, leader) && status.autoBandage;
}

void ScreenFeedback(const wchar_t*, const wchar_t*) noexcept;

static_assert(FullEngineCoopClientOwnTeam == OUR_TEAM && FullEngineCoopClientMilitiaTeam == MILITIA_TEAM,
	"the client's own people are stock's");

// Feedback that names somebody.
void ActorFeedback(const wchar_t* format, const TacticalActorSnapshot& actor) noexcept
{
	std::array<wchar_t, TacticalActorDisplayNameCodeUnits + 1> name{};
	for (std::size_t index = 0; index < TacticalActorDisplayNameCodeUnits; ++index)
		name[index] = static_cast<wchar_t>(actor.presentation.displayNameUtf16[index]);
	ScreenFeedback(format, name.data());
}

// After a click or a key that gave no order: says why the selected merc takes
// none now, where the reason is not on the screen already. True when it did.
bool SayWhyNoOrder(const FullEngineCoopClientControllerView& view, bool needsPoints) noexcept
{
	using Refusal = FullEngineCoopClientOrderRefusal;
	const TacticalEntityId selected = Controller.selectedActor();
	const Refusal refusal = FullEngineCoopClientWhyNoOrder(view, selected, needsPoints);
	if (refusal == Refusal::None) return false;
	// The line at the top of the screen says that first aid is under way.
	if (refusal == Refusal::ShotRunning && AutoBandageRunning()) return true;
	if (refusal == Refusal::NoPoints) ScreenFeedback(TacticalStr[NOT_ENOUGH_APS_STR], nullptr);
	else if (refusal == Refusal::Unavailable)
		ActorFeedback(TacticalStr[MERC_IS_UNAVAILABLE_STR], *view.snapshot->find(selected));
	else ScreenFeedback(FullEngineCoopClientOrderRefusalWords(refusal), nullptr);
	return true;
}

// The replicated strategic group of the selected merc, or nullptr.
const CoopSession::CoopCampaignGroup* SelectedMercGroup(const CoopSession::CoopCampaignGroups& groups) noexcept
{
	const TacticalEntityId selected = Controller.selectedActor();
	if (!selected.valid() || groups.groupCount > groups.groups.size()) return nullptr;
	for (std::size_t g = 0; g < groups.groupCount; ++g)
		for (std::size_t m = 0; m < groups.groups[g].memberCount; ++m)
		{
			const std::size_t index = groups.groups[g].firstMember + m;
			if (index < groups.memberCount && groups.members[index].actor == selected) return &groups.groups[g];
		}
	return nullptr;
}

std::uint64_t BattleToWalkOutOf(const CoopSession::CoopCampaignStatus& status) noexcept;
void OpenedMapTimeLead(bool opened) noexcept;

// Stock's map screen over a sector that stays loaded, for this player alone.
FullEngineCoopClientMapView MapView;

// What time or an order on the map needs asks for the shared return from a
// secured sector, and a separate Enter confirms it; a click on an exit grid (stock's exit arrows, 11.5)
// or on stock's exit arrow at a map edge (1.3: ArmEdge names the sector
// across that edge) opens stock's exit menu, whose OK takes it (11.26), out of
// a battle too. True when a request went to the server.
bool HandleReturnToMapInput(FullEngineCoopClientReturnToMapInput::Key mapped, UINT32 eventKind,
	std::uint8_t edgeX = 0, std::uint8_t edgeY = 0, std::uint8_t edge = 0) noexcept
{
	auto& runtime = GetFullEngineCoopClientRuntime();
	CoopSession::CoopCampaignStatus status; CoopSession::CoopCampaignGroups groups;
	CoopSession::CoopCampaignActionResult action; CoopSession::CoopCampaignTimeResult time; CoopSession::CoopCampaignHireResult hire;
	bool leader = false, actionPending = false, timePending = false, hirePending = false;
	const bool observed = runtime.campaignStatus(status, leader) && runtime.campaignGroups(groups);
	(void)runtime.campaignActionFeedback(action, actionPending); (void)runtime.campaignTimeFeedback(time, timePending);
	(void)runtime.campaignHireFeedback(hire, hirePending);
	// The exit takes the replicated strategic group of the selected merc.
	const CoopSession::CoopCampaignGroup* const group = observed ? SelectedMercGroup(groups) : nullptr;
	const StrategicGroupId selectedGroup = group != nullptr ? group->id : StrategicGroupId{};
	const auto request = ReturnToMapInput.handle(mapped, eventKind == KEY_DOWN, eventKind == KEY_UP,
		observed ? &status : nullptr, observed ? &groups : nullptr,
		!runtime.selfRetirementPending() && !runtime.retired(), actionPending || timePending || hirePending, selectedGroup,
		edgeX, edgeY, edge, observed ? BattleToWalkOutOf(status) : 0);
	if (eventKind == KEY_DOWN && mapped == FullEngineCoopClientReturnToMapInput::Key::Cancel) MapView.stay();
	if (!request) return false;
	// An exit goes with the menu's choices.
	if (request->action == CoopSession::CoopCampaignAction::TakeExitGrid ||
		request->action == CoopSession::CoopCampaignAction::ExitSector ||
		request->action == CoopSession::CoopCampaignAction::RetreatFromSector)
		return LeaveThroughCoopClientSectorExit();
	LastSendResult = runtime.requestCampaignAction(*request);
	HaveSendResult = LastSendResult != CoopSession::FullEngineCoopClientResult::Success;
	LastSendWorldGeneration = 0;
	if (request->action == CoopSession::CoopCampaignAction::ReturnToMap)
	{
		if (HaveSendResult) MapView.stay();
		else MapView.go(FullEngineCoopClientMessageClock());
	}
	return !HaveSendResult;
}

void HandleReturnToMapKey(UINT32 key, UINT32 eventKind) noexcept
{
	using Key = FullEngineCoopClientReturnToMapInput::Key;
	HandleReturnToMapInput(key == ENTER ? Key::Confirm : key == ESC ? Key::Cancel : Key::None, eventKind);
}

// Whether this player controls the selected merc in the current world.
bool SelectedActorControlled(TacticalEntityId& selected) noexcept
{
	selected = Controller.selectedActor();
	FullEngineCoopClientPresentationView view;
	if (!selected.valid() || !GetFullEngineCoopClientRuntime().presentationView(view)) return false;
	for (std::size_t i = 0; i < view.assignedActorCount && i < view.assignedActors.size(); ++i)
		if (view.assignedActors[i] == selected) return true;
	return false;
}

bool CampaignRequestPending(FullEngineCoopClientRuntime& runtime) noexcept
{
	CoopSession::CoopCampaignActionResult action; CoopSession::CoopCampaignTimeResult time; CoopSession::CoopCampaignHireResult hire;
	bool actionPending = false, timePending = false, hirePending = false;
	(void)runtime.campaignActionFeedback(action, actionPending); (void)runtime.campaignTimeFeedback(time, timePending);
	(void)runtime.campaignHireFeedback(hire, hirePending);
	return actionPending || timePending || hirePending;
}

// Alt+J arms giving the selected merc to a teammate (plain J climbs or
// jumps, as in stock) and stock's YES/NO box asks (11.24).
void HandleHandOverInput(FullEngineCoopClientHandOverInput::Key mapped, UINT32 eventKind) noexcept
{
	auto& runtime = GetFullEngineCoopClientRuntime();
	CoopSession::CoopCampaignStatus status; bool leader = false;
	const bool observed = runtime.campaignStatus(status, leader);
	TacticalEntityId selected{};
	const bool controlled = SelectedActorControlled(selected);
	const auto request = HandOverInput.handle(mapped, eventKind == KEY_DOWN, eventKind == KEY_UP,
		observed ? &status : nullptr, selected, controlled,
		!runtime.selfRetirementPending() && !runtime.retired(), CampaignRequestPending(runtime));
	if (!request) return;
	LastSendResult = runtime.requestCampaignAction(*request);
	HaveSendResult = LastSendResult != CoopSession::FullEngineCoopClientResult::Success;
	LastSendWorldGeneration = 0;
}

void HandleHandOverKey(UINT32 key, UINT32 eventKind) noexcept
{
	using Key = FullEngineCoopClientHandOverInput::Key;
	HandleHandOverInput(key == 'j' || key == 'J' ? Key::Arm : key == ENTER ? Key::Confirm : key == ESC ? Key::Cancel :
		Key::None, eventKind);
}

// Stock's message boxes over the tactical view (11.24). Stock asks
// BeginAutoBandage's "Apply first aid automatically?" in DoMessageBox's
// YES/NO box and answers a refusal in its OK box; the co-op's own shared
// questions, the return to the map (stock's m) and a merc's hand-over
// (Alt+J), take the same YES/NO box. DoMessageBox without a centring rect
// centres it on the whole screen. While one stands it takes every key and
// click, as MSG_BOX_SCREEN does: Enter or Y answers YES (OK), Esc or N NO
// (OK), and O answers OK. The inputs keep deciding what a YES sends and close
// their box once what it asks about changes. A click on stock's exit arrow at
// a map edge or on an exit tile opens stock's "Exiting Sector" menu instead
// (11.26), which takes only Enter (OK) and Esc (Cancel), as RenderSectorExitMenu does.
// A mine under its blue flag and an item with a booby trap ask here before a
// merc touches them, as stock's boxes do; the answer goes with the order.
// Stock's questions about the item in hand (a bomb's delay, what to do with a
// body) have boxes of their own with more buttons (FullEngineCoopClientHandItemBox).
enum class TacticalBox : std::uint8_t { None, Notice, Bandage, ReturnToMap, ExitMenu, HandOver, Deposit, Mine, Trap, HandItem, AttackOwn, Merge, Pickup };
const wchar_t* TacticalNotice = nullptr;  // stock's refusal, in an OK box
std::uint64_t TacticalNoticeSession = 0, TacticalNoticeSector = 0;
// Stock's question at the money button: the amount asked about, 0 without one.
std::uint32_t DepositAsked = 0;
wchar_t DepositQuestion[512] = {};
// Stock's question whether to make one thing of the held item and the one in this slot.
std::uint16_t MergeAsked = FullEngineCoopClientInventoryNoSlot;
// Stock's question before a shot at one of the players' own people: whom, and the last
// one the player said yes about, whom it asks about no more (ubLastRequesterTargetID).
TacticalEntityId AttackOwnAsked{}, AttackOwnAgreed{};
wchar_t AttackOwnQuestion[200] = {};
// Stock's pickup menu over a pile.
FullEngineCoopClientPickupMenu PickupMenu;
FullEngineCoopClientPickupButton PickupPressed = FullEngineCoopClientPickupButton::None;
bool PickupMayTake = false;               // no shot or order under way
std::uint32_t PickupSteal = 0;            // stock's same menu over the pockets of somebody a merc holds: the question's number
std::int32_t PickupHelpOver = -1;         // a line, or six and up for a button
std::uint64_t PickupHelpSince = 0;
std::int32_t TacticalBoxPressed = -1;
bool TacticalBoxDrawn = false;
// Stock's box with what a merc can do with a mine (ExtendedDisarmMessageBox):
// the tile asked about (-1 without one), whose hands, and its price in a battle.
FullEngineCoopClientMapChoice MineBox;
std::int32_t MineAsked = -1;
TacticalEntityId MineAskedMerc;
std::uint8_t MineAskedPoints = 0;  // 0: stock names no price outside a battle
bool MineBoxDrawn = false;
bool TrapAsked = false;            // the controller's question about a trapped item

// Stock's "Exiting Sector" menu (11.26): the exit tile it opened for (-1 for
// a map edge), and stock's confirm arrows (gfUIConfirmExitArrows) after an
// edge's click until the mouse moves. Its choices are CoopClientSectorExit's.
FullEngineCoopClientSectorExitMenu ExitMenu;
std::int32_t ExitMenuTile = -1;
bool ExitMenuDrawn = false;
bool ExitConfirmArrows = false;
std::int32_t ExitConfirmX = 0, ExitConfirmY = 0;
FullEngineCoopClientSectorExitMenuView ExitMenuShown;

// The item in hand from the click to the work: stock's question, the walk there
// and the order once more on arrival (RefreshHandItemOrder).
FullEngineCoopClientHandItemOrder HandItemOrder;
bool HandItemBoxDrawn = false;
void ScreenFeedback(const wchar_t* format, const wchar_t* name) noexcept;

TacticalBox CurrentTacticalBox() noexcept
{
	if (TacticalNotice != nullptr) return TacticalBox::Notice;
	if (ReturnToMapInput.bandageArmed()) return TacticalBox::Bandage;
	if (ReturnToMapInput.armed()) return TacticalBox::ReturnToMap;
	if (ReturnToMapInput.exitArmed() || ReturnToMapInput.edgeArmed()) return TacticalBox::ExitMenu;
	if (HandOverInput.armed()) return TacticalBox::HandOver;
	if (DepositAsked != 0) return TacticalBox::Deposit;
	if (MineAsked >= 0) return TacticalBox::Mine;
	// Cutters at a known wire: the same words and the same buttons.
	if (TrapAsked || HandItemOrder.question() == HandItemQuestion::DisarmTripwire) return TacticalBox::Trap;
	if (HandItemOrder.question() != HandItemQuestion::None) return TacticalBox::HandItem;
	if (AttackOwnAsked.valid()) return TacticalBox::AttackOwn;
	if (MergeAsked != FullEngineCoopClientInventoryNoSlot) return TacticalBox::Merge;
	if (PickupMenu.isOpen()) return TacticalBox::Pickup;
	return TacticalBox::None;
}

// Stock's own pictures instead of the message box.
bool DrawsItself(TacticalBox box) noexcept
{
	return box == TacticalBox::HandItem || box == TacticalBox::Pickup;
}

// The questions of stock's item box hold everything else back as well; that box draws and
// answers them itself (CoopClientItemBox.h).
bool TacticalBoxShown() noexcept
{
	return CurrentTacticalBox() != TacticalBox::None || CoopClientItemBoxAsks();
}

void OpenTacticalNotice(const wchar_t* text, const CoopSession::CoopCampaignStatus& status) noexcept
{
	TacticalNotice = text;
	TacticalNoticeSession = status.sessionEpoch;
	TacticalNoticeSector = status.securedSector;
	TacticalBoxPressed = -1;
}

// Stock's money button with money on the item cursor (SMInvMoneyButtonCallback).
void AskForDeposit(std::uint32_t amount) noexcept
{
	try
	{
		const std::wstring money = FormatMoney(static_cast<INT32>(amount));
		swprintf(DepositQuestion, gzMoneyWithdrawMessageText[CONFIRMATION_TO_DEPOSIT_MONEY_TO_ACCOUNT], money.c_str());
		DepositAsked = amount;
		TacticalBoxPressed = -1;
	}
	catch (...) { DepositAsked = 0; }
}

// The gun stays locked on their tile while the question stands, and fires on yes.
void AskAboutOwnPerson(const TacticalActorSnapshot& person) noexcept
{
	std::array<wchar_t, TacticalActorDisplayNameCodeUnits + 1> name{};
	for (std::size_t index = 0; index < TacticalActorDisplayNameCodeUnits; ++index)
		name[index] = static_cast<wchar_t>(person.presentation.displayNameUtf16[index]);
	sgp_swprintf(AttackOwnQuestion, std::size(AttackOwnQuestion), TacticalStr[ATTACK_OWN_GUY_PROMPT], name.data());
	AttackOwnAsked = person.id;
	TacticalBoxPressed = -1;
}

void AnswerAttackOwn(bool yes, FullEngineCoopClientControllerView& view) noexcept
{
	const TacticalEntityId person = AttackOwnAsked;
	AttackOwnAsked = {};
	TacticalBoxPressed = -1;
	if (!yes) return;
	AttackOwnAgreed = person;
	(void)Submit(Controller.submitFireAtTile(view), view);
}

// The question stands only while that money is still held.
void SynchronizeDeposit(const FullEngineCoopClientControllerView& view) noexcept
{
	std::uint32_t amount = 0;
	if (DepositAsked != 0 && (!Controller.heldMoney(view, amount) || amount != DepositAsked)) DepositAsked = 0;
}

// The account both players share, 0 while it is not known or overdrawn.
std::uint32_t AccountMoney() noexcept
{
	CoopSession::CoopCampaignEconomy economy;
	return GetFullEngineCoopClientRuntime().campaignEconomy(economy) && economy.available && economy.balance > 0
		? static_cast<std::uint32_t>(economy.balance) : 0;
}

bool TurnBasedCombat(const FullEngineCoopClientPresentationView& presentation) noexcept;

void ClosePickupMenu() noexcept
{
	PickupMenu.close();
	PickupSteal = 0;
	PickupPressed = FullEngineCoopClientPickupButton::None;
	PickupHelpOver = -1;
}

// The things a click there could take, as the server told them.
std::size_t PileThere(const FullEngineCoopClientControllerView& view, std::int32_t grid,
	FullEngineCoopClientPickupMenu::Items& items) noexcept
{
	std::array<std::uint8_t, CoopSession::MaximumCoopGroundItems> entries{};
	const std::size_t count = Controller.pileAt(view, grid, entries);
	const auto* const owner = view.inventoryFor(Controller.selectedActor());
	for (std::size_t index = 0; index < count && index < items.size(); ++index)
	{
		const auto& lies = owner->groundItems[entries[index]];
		const auto& summary = lies.summary;
		FullEngineCoopClientListedItem& listed = items[index];
		listed.item = summary.item;
		listed.count = summary.count;
		if (summary.statusKind == CoopSession::CoopInventoryStatusKind::Money) listed.money = summary.resourceTotal;
		else if (summary.statusKind != CoopSession::CoopInventoryStatusKind::AmmoRounds && summary.item < MAXITEMS &&
			(Item[summary.item].usItemClass & (IC_AMMO | IC_KEY)) == 0)
		{
			listed.hasCondition = true;
			listed.condition = static_cast<std::uint8_t>((std::max)(0, (std::min)(static_cast<int>(summary.firstCondition), 100)));
		}
		listed.number = entries[index];
		listed.thing = static_cast<std::uint64_t>(lies.id.slot) << 32 | lies.id.incarnation;
	}
	return count;
}

// The hand's click on what lies there: one thing is picked up, and of a pile
// stock's menu asks which (Handle Items.cpp, HandleSoldierPickupItem).
// `arrived`: the merc walked there for it, so nothing is said when no order goes out.
// True also when a known trap on the one thing there asks first.
bool TakeFromPile(FullEngineCoopClientControllerView& view, std::int32_t grid, bool arrived = false) noexcept
{
	FullEngineCoopClientPickupFrames frames;
	FullEngineCoopClientPickupMenu::Items items{};
	const std::size_t count = PileThere(view, grid, items);
	if (count < 2 || !FullEngineCoopClientPickupMenuReady(frames))
	{
		const FullEngineCoopClientIntentRequest order = Controller.pickUpAtFeet(view, grid);
		return (arrived ? SubmitOnArrival(order, view) : Submit(order, view)) || Controller.trapQuestion(view);
	}
	ClosePickupMenu();
	PickupMenu.open(Controller.selectedActor(), view.snapshot->epoch(),
		view.inventoryFor(Controller.selectedActor())->inventoryRevision, grid, items, count,
		static_cast<std::int32_t>(gusMouseXPos), static_cast<std::int32_t>(gusMouseYPos));
	PickupMayTake = Controller.itemsAtFeet(view, grid);
	return PickupMenu.isOpen();
}

// Stock's list of what a thief finds in somebody's pockets (InitializeStealItemPickupMenu).
// The server asks it; it stands until it is answered or the two part.
void OpenStealList(const FullEngineCoopClientControllerView& view) noexcept
{
	const CoopSession::CoopStealQuestion* const asked = TacticalBoxShown() || view.snapshot == nullptr ? nullptr : CoopClientStealAsked();
	FullEngineCoopClientPickupFrames frames;
	if (asked == nullptr) return;
	if (!FullEngineCoopClientPickupMenuReady(frames))
	{
		AnswerCoopClientSteal(*asked, {});
		return;
	}
	const TacticalActorSnapshot* const victim = view.snapshot->find(asked->victim);
	FullEngineCoopClientPickupMenu::Items items{};
	const std::size_t count = (std::min)(asked->items.size(), items.size());
	for (std::size_t index = 0; index < count; ++index)
	{
		const CoopSession::CoopStolenItem& found = asked->items[index];
		FullEngineCoopClientListedItem& listed = items[index];
		listed.item = found.item;
		listed.count = found.count;
		listed.money = found.money;
		listed.hasCondition = found.money == 0 && found.item < MAXITEMS && (Item[found.item].usItemClass & (IC_AMMO | IC_KEY)) == 0;
		listed.condition = found.status;
		listed.number = static_cast<std::uint8_t>(index);
		listed.thing = std::uint64_t{found.slot} + 1;
	}
	ClosePickupMenu();
	PickupMenu.open(asked->thief, view.snapshot->epoch(), asked->number, victim != nullptr ? victim->grid : 0, items, count,
		static_cast<std::int32_t>(gusMouseXPos), static_cast<std::int32_t>(gusMouseYPos));
	if (PickupMenu.isOpen()) PickupSteal = asked->number;
}

// The Take of that list, or with `take` off its Cancel: the thief lets go.
void AnswerStealList(bool take) noexcept
{
	const CoopSession::CoopStealQuestion* const asked = CoopClientStealAsked(PickupSteal);
	try
	{
		std::vector<std::uint8_t> slots;
		const std::uint64_t choice = take ? PickupMenu.choice() : 0;
		if (asked != nullptr)
		{
			for (std::size_t index = 0; index < asked->items.size() && index < 64; ++index)
				if ((choice >> index) & 1u) slots.push_back(asked->items[index].slot);
			AnswerCoopClientSteal(*asked, slots);
		}
	}
	catch (...) {}
	ClosePickupMenu();
}

// The menu stands while what lies there is in reach of the merc who opened it. A
// teammate's shot does not close it: OK waits, grey, until the shot is over.
void SynchronizePickupMenu(const FullEngineCoopClientControllerView& view) noexcept
{
	if (!PickupMenu.isOpen()) return;
	if (PickupSteal != 0)
	{
		PickupMayTake = view.outstandingCommandId == 0;
		if (CoopClientStealAsked(PickupSteal) == nullptr) ClosePickupMenu();
		return;
	}
	const auto* const owner = view.inventoryFor(PickupMenu.merc());
	if (owner == nullptr || Controller.selectedActor() != PickupMenu.merc() || view.snapshot == nullptr ||
		view.snapshot->epoch() != PickupMenu.world() || !Controller.pileInReach(view, PickupMenu.grid()))
	{
		ClosePickupMenu();
		return;
	}
	PickupMayTake = Controller.itemsAtFeet(view, PickupMenu.grid());
	if (owner->inventoryRevision == PickupMenu.revision()) return;
	FullEngineCoopClientPickupMenu::Items items{};
	const std::size_t count = PileThere(view, PickupMenu.grid(), items);
	PickupMenu.refresh(owner->inventoryRevision, items, count);
}

bool PickupMenuPlace(FullEngineCoopClientPickupLayout& place) noexcept
{
	FullEngineCoopClientPickupFrames frames;
	if (!PickupMenu.isOpen() || !FullEngineCoopClientPickupMenuReady(frames)) return false;
	place = FullEngineCoopClientPickupLayout::At(PickupMenu.mouseX(), PickupMenu.mouseY(), PickupMenu.size(), frames,
		static_cast<std::int32_t>(SCREEN_WIDTH), gsVIEWPORT_WINDOW_START_Y, gsVIEWPORT_WINDOW_END_Y);
	return true;
}

bool PickupButtonWorks(FullEngineCoopClientPickupButton button) noexcept
{
	switch (button)
	{
	case FullEngineCoopClientPickupButton::Ok: return PickupMayTake && PickupMenu.canTake();
	case FullEngineCoopClientPickupButton::Up: return PickupMenu.canPageUp();
	case FullEngineCoopClientPickupButton::Down: return PickupMenu.canPageDown();
	case FullEngineCoopClientPickupButton::All:
	case FullEngineCoopClientPickupButton::Cancel: return true;
	default: return false;
	}
}

// Whether the mouse has rested on it for as long as stock's help waits.
bool PickupHelpDue(std::int32_t over) noexcept
{
	constexpr std::uint64_t HelpWaitMs = 600;
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	if (over != PickupHelpOver)
	{
		PickupHelpOver = over;
		PickupHelpSince = now;
	}
	return over >= 0 && now - PickupHelpSince >= HelpWaitMs;
}

void RenderPickupMenu() noexcept
{
	FullEngineCoopClientPickupMenuView menu;
	if (!PickupMenuPlace(menu.layout) || !GetFullEngineCoopClientPresentationReadiness().ready())
	{
		ClosePickupMenu();
		RenderFullEngineCoopClientPickupMenu(nullptr);
		return;
	}
	try
	{
		const std::int32_t x = static_cast<std::int32_t>(gusMouseXPos), y = static_cast<std::int32_t>(gusMouseYPos);
		const auto button = menu.layout.buttonAt(x, y);
		menu.under = menu.layout.lineAt(x, y);
		std::array<std::wstring, static_cast<std::size_t>(FullEngineCoopClientPickupLayout::Lines)> money;
		for (std::size_t line = 0; line < menu.lines.size(); ++line)
		{
			const auto* const listed = PickupMenu.line(line);
			if (listed == nullptr || listed->item >= MAXITEMS) continue;
			auto& shown = menu.lines[line];
			shown.item = listed->item;
			shown.count = listed->count;
			shown.chosen = PickupMenu.chosen(line);
			shown.name = ShortItemNames[listed->item];
			if (listed->money == 0) continue;
			money[line] = std::wstring(ItemNames[listed->item]) + L" (" + FormatMoney(static_cast<INT32>(listed->money)) + L")";
			shown.name = money[line].c_str();
		}
		for (std::size_t index = 0; index < menu.enabled.size(); ++index)
			menu.enabled[index] = PickupButtonWorks(static_cast<FullEngineCoopClientPickupButton>(index));
		menu.pressed = PickupPressed == button ? static_cast<std::int32_t>(PickupPressed) : -1;
		// Stock's help: what a button does, or the state the thing is in.
		const auto* const listed = menu.under >= 0 ? PickupMenu.line(static_cast<std::size_t>(menu.under)) : nullptr;
		std::wstring condition;
		const bool overButton = button != FullEngineCoopClientPickupButton::None;
		if (PickupHelpDue(overButton ? FullEngineCoopClientPickupLayout::Lines + static_cast<std::int32_t>(button) :
				listed != nullptr && listed->hasCondition ? menu.under : -1))
		{
			if (overButton)
			{
				const auto at = menu.layout.button(button);
				menu.help = ItemPickupHelpPopup[static_cast<std::size_t>(button)];
				menu.helpX = at.x;
				menu.helpY = at.y;
			}
			else
			{
				condition = std::to_wstring(static_cast<int>(listed->condition)) + L"%";
				menu.help = condition.c_str();
				menu.helpX = menu.layout.left;
				menu.helpY = menu.layout.top + menu.layout.PictureY + menu.under * menu.layout.LineHeight;
			}
		}
		RenderFullEngineCoopClientPickupMenu(&menu);
	}
	catch (...) { RenderFullEngineCoopClientPickupMenu(nullptr); }
	// A menu that cannot be drawn may not take the clicks.
	if (!GetFullEngineCoopClientItemListsDrawn().menu) ClosePickupMenu();
}

// Closes a box whose question went stale: the inputs disarm themselves
// (another session, sector, group or control revision, a request in flight,
// a battle notice, a surrender offer, a Meanwhile scene), and an open
// conversation closes them all.
void SynchronizeTacticalBox() noexcept
{
	auto& runtime = GetFullEngineCoopClientRuntime();
	CoopSession::CoopCampaignStatus status; bool leader = false;
	const bool observed = runtime.campaignStatus(status, leader);
	CoopSession::CoopConversation conversation;
	const bool talking = runtime.conversation(conversation) && conversation.conversation;
	FullEngineCoopClientReturnToMapControls returnControls;
	FullEngineCoopClientHandOverControls handOverControls;
	if (talking || !CaptureFullEngineCoopClientReturnToMapControls(returnControls))
		ReturnToMapInput.synchronize(nullptr, nullptr, false, false);
	if (talking || !CaptureFullEngineCoopClientHandOverControls(handOverControls))
		HandOverInput.synchronize(nullptr, {}, false, false, false);
	if (talking || !Controller.inventoryShown())
	{
		DepositAsked = 0;
		// On the map the box belongs to the inventories there.
		if (!MapShown && (CoopClientItemBoxOpen() || CoopClientItemBoxAsks())) CloseCoopClientItemBox();
	}
	if (talking && HandItemOrder.question() != HandItemQuestion::None) HandItemOrder.disarm();
	if (AttackOwnAsked.valid() && (talking || !Controller.attackTileSelected())) AttackOwnAsked = {};
	if (talking || !Controller.inventoryShown() || Controller.inventorySourceSlot() == FullEngineCoopClientInventoryNoSlot)
		MergeAsked = FullEngineCoopClientInventoryNoSlot;
	if (talking) ClosePickupMenu();
	if (TacticalNotice != nullptr && (talking || !observed || status.phase != CoopSession::CoopCampaignPhase::Tactical ||
		status.sessionEpoch != TacticalNoticeSession || status.securedSector != TacticalNoticeSector))
		TacticalNotice = nullptr;
	// A mine that went off or lost its flag, an item somebody took, or a merc who
	// moved or cannot act: nothing is left to ask.
	FullEngineCoopClientPresentationView presentation;
	const bool shown = !talking && runtime.presentationView(presentation) && presentation.snapshot != nullptr;
	const FullEngineCoopClientControllerView view = ControllerView(presentation);
	if (MineAsked >= 0 && (!shown || Controller.selectedActor() != MineAskedMerc ||
		!Controller.flaggedMineInReach(view, MineAsked)))
		MineAsked = -1;
	const auto* const owner = MineAsked >= 0 ? view.inventoryFor(MineAskedMerc) : nullptr;
	MineAskedPoints = owner != nullptr && TurnBasedCombat(presentation) ? owner->disarmPoints : 0;
	TrapAsked = shown && Controller.trapQuestion(view);
}

// Stock's question to the selected merc about the mine there (HandleSoldierPickupItem).
void AskAboutMine(std::int32_t grid) noexcept
{
	MineAsked = grid;
	MineAskedMerc = Controller.selectedActor();
	TacticalBoxPressed = -1;
}

// ExtendedDisarmMessageBox: disarm, inspect, remove the flag, blow up; in a
// battle each with its price.
bool RenderMineBox() noexcept
{
	bool drawn = false;
	try
	{
		static constexpr int Words[FullEngineCoopClientMapChoices] = {DISARM_DIALOG_DISARM, DISARM_DIALOG_INSPECT,
			DISARM_DIALOG_REMOVE_BLUEFLAG, DISARM_DIALOG_BLOWUP};
		static constexpr unsigned Share[FullEngineCoopClientMapChoices] = {1, 2, 2, 4};
		std::array<std::wstring, FullEngineCoopClientMapChoices> words;
		FullEngineCoopClientMapChoiceView box;
		box.text = TacticalStr[DISARM_BOOBYTRAP_PROMPT];
		for (std::size_t button = 0; button < words.size(); ++button)
		{
			words[button] = TacticalStr[Words[button]];
			if (MineAskedPoints != 0) words[button] += L" " + std::to_wstring(MineAskedPoints / Share[button]);
			box.buttons[button] = words[button].c_str();
		}
		box.pressed = TacticalBoxPressed;
		if (FullEngineCoopClientMapAssignReady()) MineBox.render(&box);
		drawn = MineBox.drawn().shown;
	}
	catch (...) {}
	MineBoxDrawn = MineBoxDrawn || drawn;
	return drawn;
}

void ReleaseMineBox() noexcept
{
	if (!MineBoxDrawn) return;
	MineBox.render(nullptr);
	SetRenderFlags(RENDER_FLAG_FULL);
	MineBoxDrawn = false;
}

// The name of a merc in the loaded sector, empty for one who is not there.
std::wstring TacticalNameOf(TacticalEntityId actor)
{
	FullEngineCoopClientPresentationView presentation;
	const TacticalActorSnapshot* const merc = GetFullEngineCoopClientRuntime().presentationView(presentation) &&
		presentation.snapshot != nullptr ? presentation.snapshot->find(actor) : nullptr;
	std::wstring name;
	if (merc != nullptr)
		for (std::size_t index = 0; index < TacticalActorDisplayNameCodeUnits && merc->presentation.displayNameUtf16[index]; ++index)
			name += static_cast<wchar_t>(merc->presentation.displayNameUtf16[index]);
	return name;
}

// The help text stock hangs on each line of the menu, also on one that is grey.
std::wstring ExitMenuHelp(std::int32_t option)
{
	using Help = CoopSession::CoopSectorExitMenu::Help;
	const FullEngineCoopClientSectorExit& exit = CoopClientSectorExit();
	const CoopSession::CoopSectorExitMenu& menu = exit.menu();
	const bool female = menu.facts().female;
	const auto words = [&](int text) {
		return CoopClientExitWords(pExitingSectorHelpText[text], TacticalNameOf(exit.wish().merc), exit.escorted());
	};
	switch (option == 0 ? menu.singleHelp() : option == 1 ? menu.wholeHelp() : option == 2 ? menu.loadHelp() : Help::None)
	{
		case Help::None: break;
		case Help::LoadAdjacent: return words(EXIT_GUI_LOAD_ADJACENT_SECTOR_HELPTEXT);
		case Help::GoToMap: return words(EXIT_GUI_GOTO_MAPSCREEN_HELPTEXT);
		case Help::MustLoadAdjacent: return words(EXIT_GUI_MUST_LOAD_ADJACENT_SECTOR_HELPTEXT);
		case Help::MustGoToMap: return words(EXIT_GUI_MUST_GOTO_MAPSCREEN_HELPTEXT);
		case Help::CannotLeaveHostile: return words(EXIT_GUI_CANT_LEAVE_HOSTILE_SECTOR_HELPTEXT);
		case Help::WillSeparate: return words(EXIT_GUI_SINGLE_TRAVERSAL_WILL_SEPARATE_SQUADS_HELPTEXT);
		case Help::MustBeEscorted: return words(EXIT_GUI_ESCORTED_CHARACTERS_MUST_BE_ESCORTED_HELPTEXT);
		case Help::CannotIsolate: return words(female ? EXIT_GUI_MERC_CANT_ISOLATE_EPC_HELPTEXT_FEMALE_SINGULAR
			: EXIT_GUI_MERC_CANT_ISOLATE_EPC_HELPTEXT_MALE_SINGULAR);
		case Help::CannotIsolateMany: return words(female ? EXIT_GUI_MERC_CANT_ISOLATE_EPC_HELPTEXT_FEMALE_PLURAL
			: EXIT_GUI_MERC_CANT_ISOLATE_EPC_HELPTEXT_MALE_PLURAL);
		case Help::MovesSquad: return words(EXIT_GUI_ALL_TRAVERSAL_WILL_MOVE_CURRENT_SQUAD_HELPTEXT);
		case Help::MustBeTogether: return words(EXIT_GUI_ALL_MERCS_MUST_BE_TOGETHER_TO_ALLOW_HELPTEXT);
		case Help::UncontrolledRobot: return gzLateLocalizedString[1];
	}
	return {};
}

// Stock's "Exiting Sector" menu (InternalInitSectorExitMenu), with the choices the
// server says stock offers there.
bool RenderExitMenu() noexcept
{
	if (!FullEngineCoopClientMapAssignReady()) return false;
	const CoopSession::CoopSectorExitMenu& choices = CoopClientSectorExit().menu();
	FullEngineCoopClientSectorExitMenuView& menu = ExitMenuShown;
	menu = {};
	menu.title = TacticalStr[EXIT_GUI_TITLE_STR];
	menu.options = {TacticalStr[EXIT_GUI_SELECTED_MERC_STR], TacticalStr[EXIT_GUI_ALL_MERCS_IN_SQUAD_STR],
		TacticalStr[choices.instant() ? EXIT_GUI_GOTO_SECTOR_STR : EXIT_GUI_GOTO_MAP_STR]};
	menu.on = {choices.single(), choices.whole(), choices.load()};
	menu.enabled = {choices.singleEnabled(), choices.wholeEnabled(), choices.loadEnabled()};
	// AllRegionMoveCallback: a line's words light while the mouse is in its region.
	const std::int32_t under = ExitMenu.optionAt(static_cast<std::int32_t>(gusMouseXPos),
		static_cast<std::int32_t>(gusMouseYPos));
	menu.highlight = under >= 0 && menu.enabled[static_cast<std::size_t>(under)] ? under : -1;
	menu.buttons = {TacticalStr[OK_BUTTON_TEXT_STR], TacticalStr[CANCEL_BUTTON_TEXT_STR]};
	menu.pressed = TacticalBoxPressed;
	ExitMenu.render(&menu);
	const bool wasDrawn = ExitMenuDrawn;
	ExitMenuDrawn = ExitMenu.drawn().shown;
	if (wasDrawn && !ExitMenuDrawn) SetRenderFlags(RENDER_FLAG_FULL);
	static bool helped = false;
	const bool help = CoopClientSectorExit().help(ExitMenuDrawn ? under : -1, FullEngineCoopClientMessageClock());
	if (help)
	{
		try { DrawCoopClientExitHelp(ExitMenuHelp(under).c_str(), gusMouseXPos, gusMouseYPos); }
		catch (...) {}
	}
	// The text may lie over the world beside the menu.
	if (helped && !help) SetRenderFlags(RENDER_FLAG_FULL);
	helped = help;
	return ExitMenuDrawn;
}

// Release only the menu this view drew, and redraw the world under it.
void ReleaseExitMenu() noexcept
{
	if (!ExitMenuDrawn) return;
	ExitMenu.render(nullptr);
	SetRenderFlags(RENDER_FLAG_FULL);
	ExitMenuDrawn = false;
}

// Stock's words for a question about the item in hand (Handle Items.cpp,
// StartCorpseMessageBox and StartBombMessageBox).
const wchar_t* HandItemQuestionText(HandItemQuestion question) noexcept
{
	switch (question)
	{
		case HandItemQuestion::CorpseUse: return TacticalStr[CORPSE_SELECTION_STR];
		case HandItemQuestion::Timer: return TacticalStr[CHOOSE_TIMER_STR];
		case HandItemQuestion::RemoteFrequency: return TacticalStr[CHOOSE_REMOTE_FREQUENCY_STR];
		case HandItemQuestion::TriggerFrequency: return TacticalStr[CHOOSE_BOMB_OR_DEFUSE_FREQUENCY_STR];
		case HandItemQuestion::TimerAndDefuse: return TacticalStr[CHOOSE_DETONATE_AND_REMOTE_DEFUSE_FREQUENCY_STR];
		case HandItemQuestion::RemoteAndDefuse: return TacticalStr[CHOOSE_REMOTE_DETONATE_AND_REMOTE_DEFUSE_FREQUENCY_STR];
		case HandItemQuestion::TripwireNetwork: return TacticalStr[CHOOSE_TRIPWIRE_NETWORK];
		case HandItemQuestion::DisarmTripwire: return TacticalStr[DISARM_BOOBYTRAP_PROMPT];
		case HandItemQuestion::None: break;
	}
	return L"";
}

bool RenderHandItemBox() noexcept
{
	const HandItemQuestion question = HandItemOrder.question();
	FullEngineCoopClientHandItemBoxView view;
	view.question = question;
	view.text = HandItemQuestionText(question);
	view.pressed = TacticalBoxPressed;
	std::array<std::array<wchar_t, 4>, FullEngineCoopClientHandItemBoxMostButtons> labels{};
	for (std::size_t button = 0; button < HandItemQuestionButtons(question) && button < labels.size(); ++button)
	{
		labels[button] = FullEngineCoopClientHandItemBoxLabel(question, button);
		view.buttons[button] = labels[button].data();
	}
	if (question == HandItemQuestion::CorpseUse)
	{
		view.buttons[0] = TacticalStr[DECAPITATE_STR];
		view.buttons[1] = TacticalStr[GUT_STR];
		view.buttons[2] = TacticalStr[TAKE_CLOTHES_STR];
		view.buttons[3] = TacticalStr[TAKE_BODY_STR];
	}
	HandItemBoxDrawn = RenderFullEngineCoopClientHandItemBox(&view);
	return HandItemBoxDrawn;
}

// Release only the box this view drew, and redraw the world under it.
void ReleaseHandItemBox() noexcept
{
	if (!HandItemBoxDrawn) return;
	(void)RenderFullEngineCoopClientHandItemBox(nullptr);
	SetRenderFlags(RENDER_FLAG_FULL);
	HandItemBoxDrawn = false;
}

void RenderTacticalBox() noexcept
{
	SynchronizeTacticalBox();
	RenderPickupMenu();
	const TacticalBox box = CurrentTacticalBox();
	if (box != TacticalBox::ExitMenu) ReleaseExitMenu();
	if (box != TacticalBox::Mine) ReleaseMineBox();
	if (box != TacticalBox::HandItem) ReleaseHandItemBox();
	else if (!RenderHandItemBox())
	{
		// Nothing may stand invisibly over the input, or end without a word.
		ReleaseHandItemBox();
		HandItemOrder.disarm();
		ScreenFeedback(L"The question about the item in hand could not be shown.", nullptr);
	}
	if ((box == TacticalBox::ExitMenu && RenderExitMenu()) || (box == TacticalBox::Mine && RenderMineBox()))
	{
		if (TacticalBoxDrawn)
		{
			RenderFullEngineCoopClientMapAssignMessage(nullptr);
			SetRenderFlags(RENDER_FLAG_FULL);
			TacticalBoxDrawn = false;
		}
		return;
	}
	if (box != TacticalBox::None && box != TacticalBox::ExitMenu && box != TacticalBox::Mine && !DrawsItself(box) &&
		FullEngineCoopClientMapAssignReady())
	{
		const bool question = box != TacticalBox::Notice;
		FullEngineCoopClientMapAssignMessageView message;
		message.text = box == TacticalBox::Notice ? TacticalNotice :
			box == TacticalBox::Bandage ? TacticalStr[BEGIN_AUTOBANDAGE_PROMPT_STR] :
			box == TacticalBox::Deposit ? DepositQuestion :
			box == TacticalBox::Trap ? TacticalStr[DISARM_BOOBYTRAP_PROMPT] :
			box == TacticalBox::AttackOwn ? AttackOwnQuestion :
			box == TacticalBox::Merge ? Message[STR_MERGE_ITEMS] :
			box == TacticalBox::ReturnToMap ? L"Go back to the map? Every player leaves this sector." :
			L"Give this merc to your teammate?";
		message.ok = pMessageStrings[question ? MSG_YES : MSG_OK];
		message.no = question ? pMessageStrings[MSG_NO] : nullptr;
		message.pressed = TacticalBoxPressed;
		message.wholeScreen = !MapView.open();
		RenderFullEngineCoopClientMapAssignMessage(&message);
		if (GetFullEngineCoopClientMapAssignDrawn().message)
		{
			TacticalBoxDrawn = true;
			return;
		}
	}
	// No box, or one that cannot be drawn (logged once by the pictures' loader):
	// nothing may stand invisibly over the input.
	if (box != TacticalBox::None && !DrawsItself(box))
	{
		ReturnToMapInput.synchronize(nullptr, nullptr, false, false);
		HandOverInput.synchronize(nullptr, {}, false, false, false);
		TacticalNotice = nullptr;
		DepositAsked = 0;
		ReleaseMineBox();
		MineAsked = -1;
		Controller.dropTrapQuestion();
		TrapAsked = false;
		if (box == TacticalBox::Trap && HandItemOrder.question() != HandItemQuestion::None) HandItemOrder.disarm();
		AttackOwnAsked = {};
		MergeAsked = FullEngineCoopClientInventoryNoSlot;
	}
	TacticalBoxPressed = -1;
	if (!TacticalBoxDrawn) return;
	// Release only the box this view drew, and redraw the world under it.
	RenderFullEngineCoopClientMapAssignMessage(nullptr);
	SetRenderFlags(RENDER_FLAG_FULL);
	TacticalBoxDrawn = false;
}

// The letter of stock's Alt+A auto-bandage (5.6), its only use: stock binds
// no attach key.
bool BandageLetter(UINT32 key) noexcept
{
	return key == 'a' || key == 'A';
}

// Every release reaches the inputs, a box standing or not: a release never
// submits, and a lost one would read as a held key the next time.
void ReleaseTacticalBoxKey(UINT32 key) noexcept
{
	using ReturnKey = FullEngineCoopClientReturnToMapInput::Key;
	if (key == ENTER || key == ESC) HandleReturnToMapKey(key, KEY_UP);
	if (BandageLetter(key)) HandleReturnToMapInput(ReturnKey::ArmBandage, KEY_UP);
	if (key == ESC) HandleReturnToMapInput(ReturnKey::StopBandage, KEY_UP);
	if (key == 'j' || key == 'J' || key == ENTER || key == ESC) HandleHandOverKey(key, KEY_UP);
}

// A button or letter answers as one press and release of the input's own key.
void AnswerTacticalBox(TacticalBox box, bool yes) noexcept
{
	TacticalBoxPressed = -1;
	if (box == TacticalBox::Notice)
	{
		TacticalNotice = nullptr;
		return;
	}
	if (box == TacticalBox::HandOver)
	{
		using Key = FullEngineCoopClientHandOverInput::Key;
		HandleHandOverInput(yes ? Key::Confirm : Key::Cancel, KEY_DOWN);
		HandleHandOverInput(yes ? Key::Confirm : Key::Cancel, KEY_UP);
		return;
	}
	using Key = FullEngineCoopClientReturnToMapInput::Key;
	HandleReturnToMapInput(yes ? Key::Confirm : Key::Cancel, KEY_DOWN);
	HandleReturnToMapInput(yes ? Key::Confirm : Key::Cancel, KEY_UP);
}

void AnswerExitMenu(bool ok, const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view) noexcept;

CoopClientItemView ItemView(const FullEngineCoopClientPresentationView& presentation,
	const FullEngineCoopClientControllerView& view) noexcept;

void AnswerHandItemBox(std::uint8_t button, const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view) noexcept;

void AnswerDeposit(bool yes, FullEngineCoopClientControllerView& view) noexcept
{
	SynchronizeDeposit(view);
	const bool asked = DepositAsked != 0;
	DepositAsked = 0;
	TacticalBoxPressed = -1;
	// After a no the money stays on the item cursor, as in stock.
	if (asked && yes) (void)Submit(Controller.depositHeldMoney(view), view);
}

// NO puts the item down as any other (MergeMessageBoxCallBack).
void AnswerMerge(bool yes, const FullEngineCoopClientPresentationView& presentation,
	const FullEngineCoopClientControllerView& view) noexcept
{
	const std::uint16_t slot = MergeAsked;
	MergeAsked = FullEngineCoopClientInventoryNoSlot;
	TacticalBoxPressed = -1;
	if (slot != FullEngineCoopClientInventoryNoSlot) MergeCoopClientHeldItem(ItemView(presentation, view), slot, yes);
}

// YES has the merc try to disarm the trap; NO leaves the item where it lies. The
// wire under the cutters is a use of the item in hand, whose yes is its one button.
void AnswerTrap(bool yes, const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view) noexcept
{
	if (!TrapAsked)
	{
		AnswerHandItemBox(yes ? 1 : 0, presentation, view);
		return;
	}
	TrapAsked = false;
	TacticalBoxPressed = -1;
	(void)Submit(Controller.answerTrapQuestion(view, yes), view);
}

// Stock's box for a mine: Esc and N close it, a button answers when released
// where it was pressed.
void HandleMineBoxInput(const InputAtom& event, FullEngineCoopClientControllerView& view) noexcept
{
	if (event.usEvent == KEY_DOWN)
	{
		if (event.usParam == ESC || event.usParam == 'n') MineAsked = -1;
		return;
	}
	const std::int32_t button = MineBox.buttonAt(static_cast<std::int32_t>(_EvMouseX(&event)),
		static_cast<std::int32_t>(_EvMouseY(&event)));
	if (event.usEvent == LEFT_BUTTON_DOWN) TacticalBoxPressed = button;
	if (event.usEvent != LEFT_BUTTON_UP) return;
	const bool answered = button >= 0 && button == TacticalBoxPressed;
	TacticalBoxPressed = -1;
	if (!answered) return;
	static constexpr std::uint8_t Answers[FullEngineCoopClientMapChoices] = {CoopSession::TrapAnswerDisarm,
		CoopSession::TrapAnswerInspect, CoopSession::TrapAnswerRemoveFlag, CoopSession::TrapAnswerBlowUp};
	const std::int32_t mine = MineAsked;
	MineAsked = -1;
	(void)Submit(Controller.answerMine(view, mine, Answers[button]), view);
}

void InventorySlotClick(const FullEngineCoopClientPresentationView& presentation, FullEngineCoopClientControllerView& view,
	std::uint16_t slot, UINT32 keys) noexcept;

// The box about the item in hand: a button answers when released where it was
// pressed, and so does the number or the letter on it. Esc leaves everything as
// it is, for nothing has happened yet.
void HandleHandItemBoxInput(const InputAtom& event, const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view) noexcept
{
	const std::int32_t button = FullEngineCoopClientHandItemBoxButtonAt(static_cast<std::int32_t>(_EvMouseX(&event)),
		static_cast<std::int32_t>(_EvMouseY(&event)));
	switch (event.usEvent)
	{
		case KEY_DOWN:
		{
			const std::uint8_t chosen = FullEngineCoopClientHandItemBoxKey(HandItemOrder.question(), event.usParam);
			if (chosen != 0 || event.usParam == ESC) AnswerHandItemBox(chosen, presentation, view);
			break;
		}
		case LEFT_BUTTON_DOWN:
			TacticalBoxPressed = button;
			break;
		case LEFT_BUTTON_UP:
		{
			const std::int32_t pressed = TacticalBoxPressed;
			TacticalBoxPressed = -1;
			if (button >= 0 && button == pressed)
				AnswerHandItemBox(static_cast<std::uint8_t>(button + 1), presentation, view);
			break;
		}
		default:
			break;
	}
}

// Stock's pickup menu: a click on a line chooses the thing or not, its buttons
// answer when released where they were pressed. Esc is its Cancel.
void HandlePickupMenuInput(const InputAtom& event, FullEngineCoopClientControllerView& view) noexcept
{
	using Button = FullEngineCoopClientPickupButton;
	SynchronizePickupMenu(view);
	FullEngineCoopClientPickupLayout place;
	if (!PickupMenuPlace(place)) return;
	if (event.usEvent == KEY_DOWN)
	{
		if (event.usParam == ESC && PickupSteal != 0) AnswerStealList(false);
		else if (event.usParam == ESC) ClosePickupMenu();
		return;
	}
	const std::int32_t x = static_cast<std::int32_t>(_EvMouseX(&event)), y = static_cast<std::int32_t>(_EvMouseY(&event));
	const Button button = place.buttonAt(x, y);
	if (event.usEvent == LEFT_BUTTON_DOWN)
	{
		PickupPressed = button;
		return;
	}
	if (event.usEvent != LEFT_BUTTON_UP) return;
	const bool same = button == PickupPressed;
	PickupPressed = Button::None;
	if (!same) return;
	if (button == Button::None)
	{
		const std::int32_t line = place.lineAt(x, y);
		if (line >= 0) PickupMenu.toggle(static_cast<std::size_t>(line));
		return;
	}
	if (!PickupButtonWorks(button)) return;
	if (PickupSteal != 0 && (button == Button::Ok || button == Button::Cancel))
	{
		AnswerStealList(button == Button::Ok);
		return;
	}
	switch (button)
	{
	case Button::Up:
	case Button::Down:
		PickupMenu.page(button == Button::Down);
		break;
	case Button::All:
		PickupMenu.toggleAll();
		break;
	case Button::Ok:
		// One order for everything chosen.
		if (const auto order = Controller.pickUpPile(view, PickupMenu.grid(), PickupMenu.revision(), PickupMenu.choice()))
		{
			ClosePickupMenu();
			(void)Submit(order, view);
		}
		// Only a thing with a known booby trap was chosen: that box comes instead.
		else if (Controller.trapQuestion(view)) ClosePickupMenu();
		break;
	default:
		ClosePickupMenu();
		break;
	}
}

// The standing box takes the event (true), as MSG_BOX_SCREEN takes them all.
bool HandleTacticalBoxInput(const InputAtom& event, const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view) noexcept
{
	SynchronizeTacticalBox();
	const TacticalBox box = CurrentTacticalBox();
	if (box == TacticalBox::None) return false;
	const bool question = box != TacticalBox::Notice;
	const auto answer = [&](bool yes) noexcept {
		if (box == TacticalBox::Deposit) AnswerDeposit(yes, view);
		else if (box == TacticalBox::Trap) AnswerTrap(yes, presentation, view);
		else if (box == TacticalBox::AttackOwn) AnswerAttackOwn(yes, view);
		else if (box == TacticalBox::Merge) AnswerMerge(yes, presentation, view);
		else AnswerTacticalBox(box, yes);
	};
	const UINT32 key = event.usParam;
	if (event.usEvent == KEY_UP)
	{
		ReleaseTacticalBoxKey(key);
		return true;
	}
	if (box == TacticalBox::Mine)
	{
		HandleMineBoxInput(event, view);
		return true;
	}
	if (box == TacticalBox::HandItem)
	{
		HandleHandItemBoxInput(event, presentation, view);
		return true;
	}
	if (box == TacticalBox::Pickup)
	{
		HandlePickupMenuInput(event, view);
		return true;
	}
	if (box == TacticalBox::ExitMenu)
	{
		// RenderSectorExitMenu takes every key and answers Enter and Esc alone;
		// OK and Cancel answer when released where they were pressed. A click on
		// a line's words or button chooses it.
		if (event.usEvent == KEY_DOWN)
		{
			if (key == ENTER || key == ESC) AnswerExitMenu(key == ENTER, presentation, view);
			return true;
		}
		const std::int32_t button = ExitMenu.buttonAt(static_cast<std::int32_t>(_EvMouseX(&event)),
			static_cast<std::int32_t>(_EvMouseY(&event)));
		switch (event.usEvent)
		{
		case LEFT_BUTTON_DOWN:
			TacticalBoxPressed = button;
			break;
		case LEFT_BUTTON_UP:
			if (button >= 0 && button == TacticalBoxPressed) AnswerExitMenu(button == 0, presentation, view);
			else if (button < 0 && TacticalBoxPressed < 0)
			{
				CoopSession::CoopSectorExitMenu& choices = CoopClientSectorExit().menu();
				switch (ExitMenu.optionAt(static_cast<std::int32_t>(_EvMouseX(&event)), static_cast<std::int32_t>(_EvMouseY(&event))))
				{
					case 0: choices.chooseSingle(); break;
					case 1: choices.chooseWhole(); break;
					case 2: choices.toggleLoad(); break;
					default: break;
				}
			}
			TacticalBoxPressed = -1;
			break;
		default:
			break;
		}
		return true;
	}
	if (event.usEvent == KEY_DOWN)
	{
		// Enter and Esc go through the inputs' own keys, whose releases follow.
		if (key == ENTER || key == ESC)
		{
			if (box == TacticalBox::Notice) TacticalNotice = nullptr;
			else if (box == TacticalBox::HandOver) HandleHandOverKey(key, KEY_DOWN);
			else if (box == TacticalBox::Deposit) answer(key == ENTER);
			else if (box == TacticalBox::Trap) answer(key == ENTER);
			else if (box == TacticalBox::AttackOwn) answer(key == ENTER);
			else if (box == TacticalBox::Merge) answer(key == ENTER);
			else HandleReturnToMapKey(key, KEY_DOWN);
			TacticalBoxPressed = -1;
		}
		else if (question && key == 'y') answer(true);
		else if (key == 'n' || (!question && key == 'o')) answer(!question);
		return true;
	}
	// A button answers when released where it was pressed, as stock's do.
	const std::int32_t button = FullEngineCoopClientMapAssignMessageButtonAt(
		static_cast<std::int32_t>(_EvMouseX(&event)), static_cast<std::int32_t>(_EvMouseY(&event)));
	switch (event.usEvent)
	{
	case LEFT_BUTTON_DOWN:
		TacticalBoxPressed = button;
		break;
	case LEFT_BUTTON_UP:
		if (button >= 0 && button == TacticalBoxPressed) answer(button == 0);
		TacticalBoxPressed = -1;
		break;
	default:
		break;
	}
	return true;
}

// Somebody the merc can talk to (stock's IsValidTalkableNPC for the talk
// cursor): a friendly, conscious actor of another team on the merc's level who
// stands still and has a name or a line to say, at any distance. A click beyond
// the talk radius has the authority walk the merc up first, as stock's does
// (11.8). A public preflight only; the authority rechecks everything.
bool Talkable(const TacticalWorldSnapshot& snapshot, const TacticalActorSnapshot& merc,
	const TacticalActorSnapshot& actor, bool escorted = false, bool hostile = false) noexcept
{
	return snapshot.dimensions().columns > 0 && actor.id != merc.id && (actor.team != merc.team || escorted) &&
		(CoopClientHasName(actor) || CoopClientSaysALine(actor) || (hostile && CoopClientMayGiveUp(actor))) &&
		!CoopClientWalksBy(actor, snapshot.turn().inCombat) &&
		(!actor.hostileToPlayerTeam || hostile) && actor.active && actor.inSector && actor.life >= 15 && actor.level == merc.level;
}

// A talkable NPC with a name within four tiles of the merc (stock's talk radius, where a
// talk or a give needs no walk); the squared distance.
bool TalkCandidate(const TacticalWorldSnapshot& snapshot, const TacticalActorSnapshot& merc,
	const TacticalActorSnapshot& actor, std::int64_t& distance) noexcept
{
	if (!Talkable(snapshot, merc, actor)) return false;
	if (!CoopClientHasName(actor)) return false;
	const std::int64_t columns = snapshot.dimensions().columns;
	const std::int64_t dx = actor.grid % columns - merc.grid % columns;
	const std::int64_t dy = actor.grid / columns - merc.grid / columns;
	distance = dx * dx + dy * dy;
	return distance <= 16;
}

// The nearest talkable NPC within the talk radius of the selected merc.
TacticalEntityId NearestTalkTarget(const FullEngineCoopClientControllerView& view) noexcept
{
	if (!view.snapshot) return {};
	const auto* merc = view.snapshot->find(Controller.selectedActor());
	if (!merc) return {};
	TacticalEntityId best{};
	std::int64_t bestDistance = 0;
	for (const auto& actor : view.snapshot->actors())
	{
		std::int64_t distance = 0;
		if (!TalkCandidate(*view.snapshot, *merc, actor, distance) ||
			(best.valid() && distance >= bestDistance)) continue;
		best = actor.id; bestDistance = distance;
	}
	return best;
}

// Stock's talk panel (11.27a). While the authority's conversation is open it
// stands for every player, centred where the NPC stood on this player's
// screen when it opened (InitTalkingMenu) and kept there while the camera
// moves; conversationUse decides who may use it (TalkPanelStateFor).
// It takes every key and click, as stock's ScreenRegion and
// HandleTalkingMenuKeys do.
FullEngineCoopClientTalkPanel TalkPanel;
std::uint32_t TalkPanelConversation = 0;  // the conversation the anchor was fixed for
TalkPanelPoint TalkPanelAnchor{};
bool TalkPanelDonePressed = false;        // the left button went down on Done
// Stock's Give row (not a dealer): the panel closes, then the merc's
// inventory panel opens (gfSwitchPanel to SM_PANEL).
std::uint32_t TalkPanelGiveConversation = 0;
TacticalEntityId TalkPanelGiveMerc{};
bool TalkPanelGiveDue = false;
bool TalkPanelDrawn = false;
FullEngineCoopClientTalkPanelView TalkPanelShown;
std::array<wchar_t, 32> TalkPanelName{};

CoopSession::CoopConversation TalkPanelLast; // as it stood while the server had it open
bool TalkPanelLinePressed = false;           // the left button went down on the panel while it talked

// The authority's conversation. Its lines run at each player's own pace, so the
// panel talks as long as a line of it is said here, and stands until the last one
// is through even when the authority has closed it.
bool OpenConversation(CoopSession::CoopConversation& conversation) noexcept
{
	const bool talking = CoopClientPanelTalks();
	const bool known = GetFullEngineCoopClientRuntime().conversation(conversation);
	if (known && conversation.conversation != 0)
	{
		TalkPanelLast = conversation;
		conversation.speaking = conversation.speaking || talking;
		return true;
	}
	if (!known || conversation.question || !talking) TalkPanelLast = {};
	if (!TalkPanelLast.conversation) return false;
	conversation = TalkPanelLast;
	conversation.speaking = true;
	return true;
}

// Follows the authority's conversation; true while one is open. A new one
// fixes the panel's anchor once the tactical view is up: the NPC's tile, its
// merc's when this player does not see the NPC, else the view's centre. As
// InternalInitTalkingMenu's EraseInterfaceMenus, it also closes the door menu
// and any half-made order. When a panel closes after stock's Give row, the
// merc's inventory panel is due.
bool SynchronizeTalkPanel(const FullEngineCoopClientPresentationView* presentation) noexcept
{
	CoopSession::CoopConversation conversation;
	const bool open = OpenConversation(conversation);
	if (TalkPanelConversation != 0 && (!open || conversation.conversation != TalkPanelConversation))
	{
		TalkPanelGiveDue = !open && TalkPanelGiveConversation == TalkPanelConversation;
		TalkPanelConversation = 0;
		TalkPanelDonePressed = TalkPanelLinePressed = false;
	}
	if (!open)
	{
		TalkPanelGiveConversation = 0;
		return false;
	}
	TalkPanelGiveDue = false;
	if (TalkPanelConversation == conversation.conversation) return true;
	if (presentation == nullptr || !GetFullEngineCoopClientPresentationReadiness().ready()) return true;
	TalkPanelPoint anchor{(gsVIEWPORT_START_X + gsVIEWPORT_END_X) / 2,
		(gsVIEWPORT_WINDOW_START_Y + gsVIEWPORT_WINDOW_END_Y) / 2};
	const TacticalActorSnapshot* at = nullptr;
	if (presentation->snapshot != nullptr)
	{
		at = presentation->snapshot->find(conversation.npc);
		if (at == nullptr) at = presentation->snapshot->find(conversation.merc);
	}
	if (at != nullptr) (void)FullEngineCoopClientTalkPanel::anchorAt(at->grid, anchor);
	TalkPanelConversation = conversation.conversation;
	TalkPanelAnchor = anchor;
	TalkPanelDonePressed = false;
	if (Controller.selectingDoor()) Controller.cancelDoorSelection();
	if (Controller.targetingAttack() ||
		Controller.actionCursor() != FullEngineCoopClientController::ActionCursor::None)
		Controller.cancelActionCursor();
	if (Controller.selectingFirstAid()) Controller.cancelFirstAidSelection();
	if (Controller.enteringDestination()) Controller.cancelDestinationEntry();
	return true;
}

// One answer to the open conversation, as the panel's row or Done sends it.
// Any answer but Give drops a Give that did not close the panel.
void AnswerTalkPanel(const CoopSession::CoopConversation& conversation, std::uint8_t approach,
	FullEngineCoopClientControllerView& view, bool give = false) noexcept
{
	TalkPanelGiveConversation = give ? conversation.conversation : 0;
	TalkPanelGiveMerc = give ? conversation.merc : TacticalEntityId{};
	FullEngineCoopClientIntentRequest request;
	// A panel this player may only close is closed with one of their own mercs.
	request.actor = GetFullEngineCoopClientRuntime().conversationUse(conversation) ==
		CoopSession::CoopConversationUse::Answer ? conversation.merc : Controller.selectedActor();
	request.payload = CoopSession::ConverseTacticalIntent{conversation.conversation, approach};
	request.valid = view.outstandingCommandId == 0;
	(void)Submit(request, view);
}

// While a conversation is open the panel takes every event. Esc leaves when
// released, as HandleTalkingMenuEscape (stock acts on KEY_UP). A row answers
// when the left button is released over it: MSYS sends LBUTTON_UP to the
// region under the mouse, wherever the press was; the name asks who they are.
// Done leaves when released where it was pressed, as stock's buttons do. Row 4
// is stock's Give for an NPC who deals in nothing: the panel closes, the NPC
// waits and the merc's inventory panel opens. A dealer's row says Buy/Sell or
// Repair there and opens the shop, which has that panel itself. While the panel
// talks, a click on it or on its words ends the line
// (TalkPanelBaseRegionClickCallback, TextRegionClickCallback).
bool HandleTalkPanelInput(const InputAtom& event, FullEngineCoopClientControllerView& view) noexcept
{
	CoopSession::CoopConversation conversation;
	if (!OpenConversation(conversation)) return false;
	const auto use = GetFullEngineCoopClientRuntime().conversationUse(conversation);
	const TalkPanelState state = TalkPanelStateFor(use != CoopSession::CoopConversationUse::None,
		conversation.speaking, use == CoopSession::CoopConversationUse::Leave);
	const std::int32_t x = static_cast<std::int32_t>(_EvMouseX(&event));
	const std::int32_t y = static_cast<std::int32_t>(_EvMouseY(&event));
	switch (event.usEvent)
	{
	case KEY_UP:
		if (event.usParam == ESC && state.doneEnabled)
			AnswerTalkPanel(conversation, CoopSession::TacticalConverseLeave, view);
		break;
	case LEFT_BUTTON_DOWN:
		TalkPanelDonePressed = state.doneEnabled && TalkPanel.doneAt(x, y);
		TalkPanelLinePressed = CoopClientPanelTalks() && TalkPanel.over(x, y);
		break;
	case LEFT_BUTTON_UP:
	{
		const std::int32_t row = TalkPanel.rowAt(x, y);
		if (TalkPanelLinePressed && TalkPanel.over(x, y)) (void)EndCoopClientLine();
		else if (state.rowsEnabled && row >= 0)
		{
			if (static_cast<std::size_t>(row) == TalkPanelGiveRow)
				AnswerTalkPanel(conversation, CoopSession::TacticalConverseGive, view, CoopClientShopWord(conversation.npc) == nullptr);
			else AnswerTalkPanel(conversation, TalkPanelRowApproaches[static_cast<std::size_t>(row)], view);
		}
		else if (state.rowsEnabled && TalkPanel.nameAt(x, y))
			AnswerTalkPanel(conversation, CoopSession::TacticalConverseWhoAreYou, view);
		else if (TalkPanelDonePressed && state.doneEnabled && TalkPanel.doneAt(x, y))
			AnswerTalkPanel(conversation, CoopSession::TacticalConverseLeave, view);
		TalkPanelDonePressed = TalkPanelLinePressed = false;
		break;
	}
	default:
		break;
	}
	return true;
}

// The one preview asked of the authority at a time. While a gun is aimed at an
// actor, the shot preview the aim feedback shows (10.8): the authority's
// numbers for exactly this shooter, target and aim are kept current, asked
// again when the aim, the target, the shooter's points or the target's tile
// change, or when an answer is overdue (a dropped request). Otherwise, in
// turn-based combat with the move cursor, the price of a move to the tile
// under the mouse (10.10; `aim` holds the movement mode, `targetGrid` the tile).
struct ShotPreviewKey
{
	std::uint64_t worldGeneration = 0;
	TacticalEntityId shooter;
	TacticalEntityId target;
	std::uint8_t aim = 0;
	std::int16_t shooterPoints = 0;
	std::int32_t targetGrid = -1;
	CoopSession::CoopTacticalPreviewKind kind = CoopSession::CoopTacticalPreviewKind::AimedFire;
	// First aid (slice 10): the patient's life and bleeding, so a changed
	// patient is asked about again. A move and a pointer: where the merc stands.
	std::int32_t targetState = 0;
	// The rest of a shot: the wanted rounds of full auto, the aimed body part and
	// the level of a tile; and what else the numbers hang on, the gun with its
	// fire mode and sight and the stance of the merc who holds it.
	std::uint8_t rounds = 0;
	std::uint8_t bodyPart = 0;
	std::int8_t level = 0;
	TacticalHandItemSnapshot weapon;
	std::uint8_t weaponMode = 0;
	std::uint8_t sight = 0;
	TacticalStance stance = TacticalStance::Standing;

	bool valid() const noexcept
	{
		return worldGeneration != 0 && shooter.valid() &&
			(CoopSession::CoopTacticalPreviewNamesTile(kind) ||
				(kind == CoopSession::CoopTacticalPreviewKind::AimedFire && !target.valid())
					? targetGrid >= 0 : target.valid());
	}
	bool operator==(const ShotPreviewKey& other) const noexcept
	{
		return worldGeneration == other.worldGeneration && shooter == other.shooter && target == other.target &&
			aim == other.aim && shooterPoints == other.shooterPoints && targetGrid == other.targetGrid &&
			kind == other.kind && targetState == other.targetState && rounds == other.rounds &&
			bodyPart == other.bodyPart && level == other.level && weapon == other.weapon &&
			weaponMode == other.weaponMode && sight == other.sight && stance == other.stance;
	}
};
ShotPreviewKey CurrentMovePreviewKey(const FullEngineCoopClientPresentationView& presentation) noexcept;
ShotPreviewKey MovePreviewKeyTo(const FullEngineCoopClientPresentationView& presentation,
	const TacticalActorSnapshot* merc, std::int32_t grid) noexcept;
ShotPreviewKey CurrentFirstAidPreviewKey(const FullEngineCoopClientPresentationView& presentation) noexcept;
ShotPreviewKey AidWithoutPrice; // the last first aid the authority left to the click (a surgery)
ShotPreviewKey CurrentHandItemPreviewKey(const FullEngineCoopClientPresentationView& presentation) noexcept;
bool TurnBasedCombat(const FullEngineCoopClientPresentationView& presentation) noexcept;

// What else the mouse points at: a door, a pile, somebody to talk to or to strike, a shot
// not locked on anybody. The cursor of the last picture says which (ShowBattleCursor).
ShotPreviewKey PointerPreviewWanted;
ShotPreviewKey CurrentPointerPreviewKey(const FullEngineCoopClientPresentationView& presentation) noexcept
{
	return presentation.snapshot != nullptr &&
		PointerPreviewWanted.worldGeneration == presentation.state.worldGeneration ? PointerPreviewWanted : ShotPreviewKey{};
}

// Stock's door menu (11.22): while it is open, which rows the selected merc can
// use, asked of the authority for exactly that merc, door and points.
ShotPreviewKey CurrentDoorMenuPreviewKey(const FullEngineCoopClientPresentationView& presentation) noexcept
{
	ShotPreviewKey key;
	if (presentation.snapshot == nullptr || !Controller.selectingDoor()) return key;
	const TacticalActorSnapshot* const merc = presentation.snapshot->find(Controller.selectedActor());
	if (merc == nullptr || Controller.selectedDoorBaseGrid() < 0) return key;
	key.worldGeneration = presentation.state.worldGeneration;
	key.shooter = merc->id;
	key.shooterPoints = merc->actionPoints;
	key.targetGrid = Controller.selectedDoorBaseGrid();
	key.kind = CoopSession::CoopTacticalPreviewKind::DoorMenu;
	return key;
}
ShotPreviewKey ShotPreviewAsked;
std::uint64_t ShotPreviewAskedId = 0;
std::uint64_t ShotPreviewAskedAt = 0;
constexpr std::uint64_t ShotPreviewOverdueMs = 1000;
// One still on its way: nothing gets lost on the line, a slow one only takes
// longer. The server drops a request it cannot answer, so ask again in the end.
constexpr std::uint64_t ShotPreviewUnansweredMs = 5000;
constexpr std::uint64_t ShotPreviewSpacingMs = 100;

// Whether the server has answered exactly this question, and found something there.
bool PreviewAnswered(const ShotPreviewKey& question, bool& found) noexcept
{
	CoopSession::CoopTacticalPreviewResult answered;
	CoopSession::CoopTacticalPreviewRequest pending;
	if (!question.valid() || ShotPreviewAskedId == 0 || !(ShotPreviewAsked == question) ||
		!GetFullEngineCoopClientRuntime().tacticalPreview(answered, pending) || answered.request.requestId != ShotPreviewAskedId)
		return false;
	found = answered.computed;
	return true;
}

// What the server last said about the question the mouse asks now: the price from the
// preview, the way there and what is in it from the book.
const CoopClientStandingAnswer<ShotPreviewKey>& StandingPointerAnswer(const ShotPreviewKey& question) noexcept
{
	static CoopClientStandingAnswer<ShotPreviewKey> standing;
	CoopSession::CoopTacticalPreviewResult answered;
	CoopSession::CoopTacticalPreviewRequest pending;
	const bool asked = question.valid() && question == ShotPreviewAsked;
	const bool answer = asked && GetFullEngineCoopClientRuntime().tacticalPreview(answered, pending);
	try
	{
		standing.refresh(question, asked ? ShotPreviewAskedId : 0, answer ? &answered : nullptr,
			asked ? CoopClientBattlePointerAnswer() : nullptr);
	}
	catch (...) {} // no room for a path: `said` is off, the price stands
	return standing;
}

// Stock's option "start at maximum aim" (HandleActivatedTargetCursor): a gun's new shot in
// turn-based combat starts at the highest aim the merc can pay, a thrown knife's never.
bool ShotStartsAimed(const FullEngineCoopClientPresentationView& presentation, const TacticalActorSnapshot& shooter) noexcept
{
	return Controller.attackAimStarting() && gGameSettings.fOptions[TOPTION_ALT_START_AIM] && TurnBasedCombat(presentation) &&
		!CoopClientBattleThrowingKnife(shooter.loadout.primaryHand.item);
}

// The shot aimed now: the controller's live state, never a copy taken earlier
// in the frame (a key handled since then may have changed the aim).
ShotPreviewKey CurrentShotPreviewKey(const FullEngineCoopClientPresentationView& presentation) noexcept
{
	ShotPreviewKey key;
	if (presentation.snapshot == nullptr || !Controller.targetingAttack()) return key;
	const TacticalActorSnapshot* const shooter = presentation.snapshot->find(Controller.selectedActor());
	if (shooter == nullptr) return key;
	const bool spread = Controller.spreading();
	const bool atTile = spread || Controller.attackTileSelected();
	const TacticalActorSnapshot* const target = !atTile && Controller.attackTarget().valid()
		? presentation.snapshot->find(Controller.attackTarget()) : nullptr;
	if (!atTile && target == nullptr) return key;
	key.worldGeneration = presentation.state.worldGeneration;
	key.shooter = shooter->id;
	key.aim = ShotStartsAimed(presentation, *shooter) ? CoopSession::CoopTacticalPreviewHighestAim : Controller.attackAimTime();
	key.shooterPoints = shooter->actionPoints;
	key.weapon = shooter->loadout.primaryHand;
	key.weaponMode = shooter->weaponMode;
	key.sight = shooter->sight;
	key.stance = shooter->stance;
	if (FireControlModel::FullAutoMode(shooter->weaponMode))
	{
		key.rounds = Controller.attackRounds();
		// Stock raises the count to a round for every tile of the drag; the
		// authority lowers it again to what the merc can pay.
		if (spread)
		{
			const std::size_t first = key.rounds != 0 ? key.rounds
				: TurnBasedCombat(presentation) ? 1 : FireControlModel::RealTimeRounds;
			key.rounds = static_cast<std::uint8_t>((std::max)(first, Controller.spreadCount()));
		}
	}
	if (atTile)
	{
		key.targetGrid = spread ? Controller.spreadGrid() : Controller.attackTileGrid();
		key.level = spread ? Controller.spreadLevel() : Controller.attackTileLevel();
	}
	else
	{
		key.target = target->id;
		key.targetGrid = target->grid;
		key.bodyPart = Controller.attackBodyPart();
	}
	return key;
}

// Whether the authority still has to say at which aim the locked shot starts.
bool StartingAimOpen(const FullEngineCoopClientPresentationView& presentation) noexcept
{
	return CurrentShotPreviewKey(presentation).aim == CoopSession::CoopTacticalPreviewHighestAim;
}

void RefreshShotPreview(const FullEngineCoopClientPresentationView& presentation) noexcept
{
	ShotPreviewKey wanted = CurrentShotPreviewKey(presentation);
	if (!wanted.valid()) wanted = CurrentDoorMenuPreviewKey(presentation);
	if (!wanted.valid()) wanted = CurrentFirstAidPreviewKey(presentation);
	if (!wanted.valid()) wanted = CurrentHandItemPreviewKey(presentation);
	if (!wanted.valid()) wanted = CurrentPointerPreviewKey(presentation);
	if (!wanted.valid()) wanted = CurrentMovePreviewKey(presentation);
	if (!wanted.valid()) return;
	FullEngineCoopClientRuntime& runtime = GetFullEngineCoopClientRuntime();
	CoopSession::CoopTacticalPreviewResult answered;
	CoopSession::CoopTacticalPreviewRequest pending;
	if (!runtime.tacticalPreview(answered, pending)) return;
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	if (wanted == ShotPreviewAsked && ShotPreviewAskedId != 0)
	{
		// A usable answer stands; one without numbers is asked again after a second.
		const bool here = answered.request.requestId == ShotPreviewAskedId;
		if (here && answered.computed) return;
		if (here && wanted.kind == CoopSession::CoopTacticalPreviewKind::FirstAid) AidWithoutPrice = wanted;
		if (now - ShotPreviewAskedAt < (here ? ShotPreviewOverdueMs : ShotPreviewUnansweredMs)) return;
	}
	if (ShotPreviewAskedAt != 0 && now - ShotPreviewAskedAt < ShotPreviewSpacingMs) return;
	CoopSession::CoopTacticalPreviewRequest request;
	request.worldGeneration = wanted.worldGeneration;
	request.shooter = wanted.shooter;
	request.target = wanted.target;
	request.aim = wanted.aim;
	request.kind = wanted.kind;
	if (CoopSession::CoopTacticalPreviewNamesTile(wanted.kind) ||
		(wanted.kind == CoopSession::CoopTacticalPreviewKind::AimedFire && !wanted.target.valid()))
		request.destination = wanted.targetGrid;
	if (wanted.kind == CoopSession::CoopTacticalPreviewKind::AimedFire)
	{
		request.rounds = wanted.rounds;
		request.bodyPart = wanted.bodyPart;
		request.level = static_cast<std::uint8_t>(wanted.level);
	}
	if (runtime.requestTacticalPreview(request) != CoopSession::FullEngineCoopClientResult::Success ||
		!runtime.tacticalPreview(answered, pending) || pending.requestId == 0)
		return;
	ShotPreviewAsked = wanted;
	ShotPreviewAskedId = pending.requestId;
	ShotPreviewAskedAt = now;
}

// The answered preview for exactly the shot aimed now, or not ready.
FullEngineCoopClientPresentationShotPreview CurrentShotPreview() noexcept
{
	FullEngineCoopClientPresentationShotPreview preview;
	FullEngineCoopClientRuntime& runtime = GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView presentation;
	CoopSession::CoopTacticalPreviewResult answered;
	CoopSession::CoopTacticalPreviewRequest pending;
	if (ShotPreviewAskedId == 0 || !ShotPreviewAsked.valid() || !runtime.presentationView(presentation) ||
		!(CurrentShotPreviewKey(presentation) == ShotPreviewAsked) ||
		!runtime.tacticalPreview(answered, pending) ||
		answered.request.requestId != ShotPreviewAskedId || !answered.computed)
		return preview;
	preview.ready = true;
	preview.possible = answered.outcome == CoopSession::CoopTacticalPreviewOutcome::Ready;
	preview.chance = answered.chance;
	preview.maximumAim = answered.maximumAim;
	preview.actionPoints = answered.actionPoints;
	preview.availablePoints = answered.availablePoints;
	preview.rounds = answered.rounds;
	preview.moreRounds = answered.moreRounds;
	preview.moreIsLast = answered.moreIsLast;
	preview.fewerRounds = answered.fewerRounds;
	preview.loadedRounds = answered.loadedRounds;
	preview.chanceCount = answered.chanceCount;
	preview.chances = answered.chances;
	return preview;
}

// The authority's answer to a shot that starts at the highest aim says which aim that is,
// and in full auto the rounds with it. From then on it is a shot like any other, and this
// was the answer to it. One the authority cannot work out starts unaimed.
void TakeStartingAim(const FullEngineCoopClientPresentationView& presentation) noexcept
{
	CoopSession::CoopTacticalPreviewResult answered;
	CoopSession::CoopTacticalPreviewRequest pending;
	if (!StartingAimOpen(presentation) || !(CurrentShotPreviewKey(presentation) == ShotPreviewAsked) ||
		!GetFullEngineCoopClientRuntime().tacticalPreview(answered, pending) ||
		answered.request.requestId != ShotPreviewAskedId)
		return;
	Controller.startAttackAim(answered.aim);
	if (answered.moreRounds != 0) Controller.takeAttackRounds(answered.rounds);
	ShotPreviewAsked = CurrentShotPreviewKey(presentation);
}

// Stock's tactical mouse (11.1; Turn Based Input.cpp, Real Time Input.cpp,
// Handle UI.cpp, UI Cursors.cpp): the right button turns the move cursor into
// the action cursor for the hand item and back, and pointing at a seen enemy
// turns it into the action cursor by itself until the mouse leaves. In
// turn-based combat the gun cursor locks onto the enemy under it (stock's
// automatic confirm), each right-click on a lock adds one aim level up to the
// shot's limit and then starts over, and a left-click fires; with nothing
// locked the first left-click locks (a tile, or a blade's or fist's target)
// and the second fires or strikes. Out of combat one left-click acts at the
// first aim level. A grenade or launcher throws at the soldier under the
// mouse, or else at the clicked tile, and a medical kit treats the clicked
// merc, each on one left-click.
using ActionCursor = FullEngineCoopClientController::ActionCursor;

ActionCursor ActionCursorForSelected(const FullEngineCoopClientPresentationView& presentation) noexcept
{
	const TacticalActorSnapshot* const actor = presentation.snapshot != nullptr
		? presentation.snapshot->find(Controller.selectedActor()) : nullptr;
	if (actor == nullptr) return ActionCursor::None;
	switch (FullEngineCoopClientHandActionKind(actor->loadout.primaryHand.item, actor->weaponMode))
	{
		case 1: return ActionCursor::Fire;
		case 2: return ActionCursor::Melee;
		case 3: return ActionCursor::Throw;
		case 4: return ActionCursor::Aid;
		case 5: return ActionCursor::Use;
		// Stock's crossed-out cursor, which still finds a computer or a tap.
		default: return actor->loadout.primaryHand.item != 0 ? ActionCursor::Use : ActionCursor::None;
	}
}

// The item in the selected merc's hand can be used on nothing.
bool HandHasNoUse(const TacticalWorldSnapshot* snapshot) noexcept
{
	const TacticalActorSnapshot* const merc = snapshot != nullptr ? snapshot->find(Controller.selectedActor()) : nullptr;
	return merc != nullptr && merc->loadout.primaryHand.item != 0 &&
		FullEngineCoopClientHandActionKind(merc->loadout.primaryHand.item, merc->weaponMode) == 0;
}

// Stock's IsJa2TacticalTurnBasedCombat: turn-based mode and in combat.
bool TurnBasedCombat(const FullEngineCoopClientPresentationView& presentation) noexcept
{
	return presentation.snapshot != nullptr && presentation.snapshot->turn().turnBased &&
		presentation.snapshot->turn().inCombat;
}

// The actor under the mouse now (the frontmost drawn body), or false when
// the view cannot tell this frame.
bool HoveredActor(TacticalEntityId& actor) noexcept
{
	FullEngineCoopClientHoverLabel hover;
	if (!ResolveFullEngineCoopClientPresentationHover(hover)) return false;
	actor = hover.actor;
	return true;
}

// Whether the view shows the level the selected merc stands on. On another one
// (stock's Tab) the mouse finds nothing the merc could walk to, use or take.
bool ViewOnMercLevel(const TacticalWorldSnapshot* snapshot) noexcept
{
	const TacticalActorSnapshot* const merc = snapshot != nullptr ? snapshot->find(Controller.selectedActor()) : nullptr;
	return merc == nullptr || merc->level == FullEngineCoopClientPresentationViewLevel();
}

// True when a drawn actor is under the mouse (stock's gfUIFullTargetFound).
bool ActorUnderMouse() noexcept
{
	TacticalEntityId hovered;
	return HoveredActor(hovered) && hovered.valid();
}

// Stock's talk cursor (the panel's Talk button, TALKCURSOR_MODE): the way to
// talk to somebody the squad escorts, whom an ordinary click selects. A click
// on somebody the merc can talk to talks and ends it; the button, a right-click
// and Esc put it away. It works with the merc's panel up, as in stock.
bool TalkCursor = false;
TacticalEntityId TalkCursorActor{};
// Who was last told to talk, and to whom: a refusal may come when another merc is selected.
TacticalEntityId TalkAskedMerc{}, TalkAskedPerson{};

// Nothing hangs on the cursor and no item is being passed or taken.
bool NothingOnTheCursor() noexcept
{
	return Controller.inventorySourceSlot() == FullEngineCoopClientInventoryNoSlot &&
		!Controller.transferringInventory() && !Controller.pickingUpInventory();
}

// Stock's hand cursor (the panel's Hand button and the hand of the right-button menu,
// HANDCURSOR_MODE): a click uses only what lies or stands there and never walks. The
// button, a right-click and Esc put it away.
bool HandCursor = false;
TacticalEntityId HandCursorActor{};
bool HandCursorByKey = false; // Ctrl is down, and it goes with the key

bool HandCursorUp() noexcept
{
	if (HandCursor && (HandCursorActor != Controller.selectedActor() || Controller.actionCursor() != ActionCursor::None ||
			!NothingOnTheCursor() || Controller.selectingDoor() || Controller.selectingFirstAid() ||
			CoopClientRideOf(HandCursorActor) != CoopClientRide::OnFoot)) // nobody reaches out of a car
		HandCursor = false;
	return HandCursor;
}

// Stock's menus over the battle hold the mouse: no hover picks a cursor under them.
bool BattleMenuOpen() noexcept { return CoopClientActionMenuOpen() || SectorAssign; }
bool LookCursorUp() noexcept;

bool TalkCursorUp() noexcept
{
	if (TalkCursor && (TalkCursorActor != Controller.selectedActor() ||
			Controller.actionCursor() != FullEngineCoopClientController::ActionCursor::None ||
			Controller.inventorySourceSlot() != FullEngineCoopClientInventoryNoSlot || Controller.transferringInventory() ||
			Controller.pickingUpInventory() || Controller.selectingDoor() || Controller.selectingFirstAid()))
		TalkCursor = false;
	return TalkCursor;
}

// Stock's merc panel stays up while the player plays on beside it: it takes the mouse over
// itself, and an item on the cursor takes it everywhere.
void PutMercPanelAside(bool mouseOnPanel) noexcept
{
	Controller.setInventoryAside(CoopClientMercPanelShown() && NothingOnTheCursor() && !mouseOnPanel);
}

// Somebody the squad escorts (stock's AM_AN_EPC), as the team record says.
bool Escorted(TacticalEntityId person) noexcept
{
	CoopSession::CoopCampaignTeam team;
	if (!GetFullEngineCoopClientRuntime().campaignTeam(team) || !team.available) return false;
	const auto* const member = CoopSession::FindCoopCampaignTeamMember(team, person);
	return member != nullptr && member->epc;
}

// Stock's talk cursor (Real Time Input.cpp, T_CHANGE_TO_TALKING): the NPC
// under the mouse when the merc can talk to him, near or far. Somebody escorted
// is one only for the talk cursor of the Talk button (IsValidTalkableNPC).
TacticalEntityId TalkTargetUnderMouse(const FullEngineCoopClientControllerView& view) noexcept
{
	TacticalEntityId hovered;
	if (view.snapshot == nullptr || !Controller.actionsEnabled(view) || !HoveredActor(hovered) ||
		!hovered.valid())
		return {};
	const TacticalActorSnapshot* const merc = view.snapshot->find(Controller.selectedActor());
	const TacticalActorSnapshot* const npc = view.snapshot->find(hovered);
	return merc != nullptr && npc != nullptr && Talkable(*view.snapshot, *merc, *npc,
		TalkCursorUp() && Escorted(hovered), TalkCursorUp()) ? hovered : TacticalEntityId{};
}

// One of the team under the Talk button's cursor (HandleTalkInit's "if our own guy").
TacticalEntityId TeammateToTalkTo(const FullEngineCoopClientControllerView& view) noexcept
{
	TacticalEntityId hovered;
	if (!TalkCursorUp() || view.snapshot == nullptr || !Controller.actionsEnabled(view) || !HoveredActor(hovered) ||
		!hovered.valid() || Escorted(hovered)) return {};
	const TacticalActorSnapshot* const merc = view.snapshot->find(Controller.selectedActor());
	const TacticalActorSnapshot* const other = view.snapshot->find(hovered);
	return merc != nullptr && other != nullptr && CoopClientTeammateTalks(*merc, *other, view.snapshot->turn().inCombat)
		? hovered : TacticalEntityId{};
}

// A click with a talk cursor: the merc talks to whom it points at, and the Talk
// button's cursor goes. False, and it stays, when that is nobody.
bool TalkToTargetUnderMouse(FullEngineCoopClientControllerView& view) noexcept
{
	if (const TacticalEntityId teammate = TeammateToTalkTo(view); teammate.valid())
	{
		TalkCursor = false;
		(void)SendCoopClientTalkToTeammate(Controller.selectedActor(), teammate);
		return true;
	}
	const TacticalEntityId npc = TalkTargetUnderMouse(view);
	if (!npc.valid()) return false;
	TalkCursor = false;
	// Stock's click on somebody without a name takes the last box away first
	// (HandleTalkInit), and only the next one makes them talk.
	const auto* const person = view.snapshot->find(npc);
	if (person != nullptr && !CoopClientHasName(*person) && EndCoopClientBox(true)) return true;
	if (person != nullptr && CoopClientDealerBusy(npc))
	{
		if (person->presentation.displayNameUtf16[0] != 0) ActorFeedback(L"%s is busy with another customer.", *person);
		else ScreenFeedback(L"This dealer is busy with another customer.", nullptr);
		return true;
	}
	FullEngineCoopClientIntentRequest request;
	request.actor = TalkAskedMerc = Controller.selectedActor();
	TalkAskedPerson = npc;
	request.payload = CoopSession::TalkTacticalIntent{npc};
	request.valid = true;
	(void)Submit(request, view);
	return true;
}

CoopClientUseView UseView(const FullEngineCoopClientPresentationView& presentation,
	const FullEngineCoopClientControllerView& view) noexcept;
std::int32_t GridUnderMouse() noexcept;

// Stock's computers, taps and machines: the action cursor finds them with an empty hand, or
// with something in it that has no use of its own (GetActionModeCursor). 0: none here.
std::uint8_t PlaceUnderMouse(const TacticalWorldSnapshot* snapshot) noexcept
{
	const ActionCursor cursor = Controller.actionCursor();
	const TacticalActorSnapshot* const merc = snapshot != nullptr ? snapshot->find(Controller.selectedActor()) : nullptr;
	if (merc == nullptr || merc->level != 0 || (cursor != ActionCursor::Melee && cursor != ActionCursor::Use) ||
		(merc->loadout.primaryHand.item != 0 && !HandHasNoUse(snapshot)) || !ViewOnMercLevel(snapshot) || ActorUnderMouse())
		return 0;
	return CoopClientPlaceAt(GridUnderMouse());
}

// The move mode with nothing else on the mouse.
bool OnlyMoving(const FullEngineCoopClientControllerView& view) noexcept
{
	return view.snapshot != nullptr && Controller.actionsEnabled(view) && Controller.actionCursor() == ActionCursor::None &&
		!Controller.inventoryOpen() && !Controller.enteringDestination() && !Controller.selectingDoor() &&
		!Controller.selectingFirstAid() && !LookCursorUp() && !TalkCursorUp() && !HandCursorUp() && !CoopClientMilitiaPicksTile();
}

// Stock's cursor over a bystander or militia right beside the merc: changing places and
// talking in turn, a second each. The server knows whether the two see each other.
bool ExchangeUnderMouse(const CoopClientSquadView& squad, const FullEngineCoopClientControllerView& view) noexcept
{
	static TacticalEntityId over;
	static std::uint64_t since = 0;
	static bool refused = false; // something stands between the two
	TacticalEntityId hovered;
	const TacticalActorSnapshot* const other = OnlyMoving(view) && !gGameSettings.fOptions[TOPTION_DISABLE_CURSOR_SWAP] &&
		HoveredActor(hovered) && hovered.valid() ? view.snapshot->find(hovered) : nullptr;
	const bool bystander = other != nullptr && (other->team == CIV_TEAM || other->team == MILITIA_TEAM) &&
		other->presentation.bodyType != CROW && other->presentation.bodyType != COW && CoopClientMayExchange(squad, hovered);
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	if (!bystander || !(over == hovered))
	{
		since = now;
		refused = false;
	}
	over = bystander ? hovered : TacticalEntityId{};
	bool possible = true;
	if (bystander && PointerPreviewWanted.aim == static_cast<std::uint8_t>(CoopSession::CoopPointerAsk::Exchange) &&
		PointerPreviewWanted.targetGrid == other->grid && PreviewAnswered(PointerPreviewWanted, possible) && !possible) refused = true;
	return bystander && !refused && CoopClientOffersExchange(now, since);
}

// Says that the item in the merc's pocket stays where it is, if it does.
bool SayItemStays(const FullEngineCoopClientControllerView& view, std::uint16_t slot) noexcept
{
	if (!Controller.actionsEnabled(view) ||
		!FullEngineCoopClientItemStays(view.inventoryFor(Controller.selectedActor()), slot)) return false;
	ScreenFeedback(L"That item cannot be moved in co-op yet.", nullptr);
	return true;
}

// The merc's panel did not open: what the merc carries has not arrived yet.
void SayWhyNoPanel(const FullEngineCoopClientControllerView& view) noexcept
{
	if (Controller.inventoryShown() || !Controller.selectedActor().valid() || SayWhyNoOrder(view)) return;
	ScreenFeedback(FullEngineCoopClientOrderRefusalWords(FullEngineCoopClientOrderRefusal::CatchingUp), nullptr);
}

// Another player's merc, chosen in the team panel or by the face.
void SayAnotherPlayersMerc(const FullEngineCoopClientControllerView& view, TacticalEntityId actor) noexcept
{
	const TacticalActorSnapshot* const merc = view.snapshot != nullptr ? view.snapshot->find(actor) : nullptr;
	if (merc != nullptr && merc->team == OUR_TEAM) ActorFeedback(L"%s takes orders from another player.", *merc);
}

// A click on a pocket of the panel, with an item on the cursor or without (stock's
// SMInvClickCallback; CoopClientItemGesturePlan.h). An item the held one fits onto (an
// attachment onto a gun, a grenade into a launcher) takes it as an attachment.
void InventorySlotClick(const FullEngineCoopClientPresentationView& presentation, FullEngineCoopClientControllerView& view,
	std::uint16_t slot, UINT32 keys) noexcept
{
	const bool shift = (keys & SHIFT_DOWN) != 0;
	if (Controller.pickingUpInventory())
	{
		(void)Submit(Controller.clickInventorySlot(view, slot, shift), view);
		return;
	}
	const std::uint16_t held = Controller.inventorySourceSlot();
	const CoopClientItemView item = ItemView(presentation, view);
	switch (ClickCoopClientPocket(item, slot, (keys & CTRL_DOWN) != 0, (keys & ALT_DOWN) != 0, shift))
	{
		case CoopClientPocketClick::Nothing:
		case CoopClientPocketClick::Done: break;
		case CoopClientPocketClick::NoOrder: (void)SayWhyNoOrder(view); break;
		case CoopClientPocketClick::FitOnto:
			if (const auto fitted = Controller.heldItemOrdinary(view) ? Controller.attachInventoryItem(view, held, slot)
				: FullEngineCoopClientIntentRequest{}) (void)Submit(fitted, view);
			else AttachCoopClientHeldItem(item, slot);
			break;
	}
}

// So many tiles from the selected merc to somebody, as stock counts them for its item cursor.
bool WithinReach(const FullEngineCoopClientPresentationView& presentation, const TacticalActorSnapshot& person) noexcept
{
	const TacticalActorSnapshot* const merc = presentation.snapshot != nullptr
		? presentation.snapshot->find(Controller.selectedActor()) : nullptr;
	return merc != nullptr && CoopClientItemPlan::TilesAway(merc->grid, person.grid,
		presentation.snapshot->dimensions().columns) <= CoopClientItemPlan::PassingDistance;
}

// Stock's exit grid (Handle UI.cpp, gfUIShowExitExitGrid): an exit tile of
// the loaded world, for a selected merc on the ground floor. The server's live
// table answers when it is bound to this world, so exits added or removed in
// play count (the hideout trapdoor); else the map file's own table.
bool ExitGridAt(const FullEngineCoopClientPresentationView& presentation, std::int32_t grid) noexcept
{
	if (presentation.mapPlan == nullptr || presentation.snapshot == nullptr || grid < 0) return false;
	const TacticalActorSnapshot* const merc = presentation.snapshot->find(Controller.selectedActor());
	return merc != nullptr && merc->level == 0 && (presentation.exitGrids != nullptr
		? CoopSession::CoopExitGridAt(*presentation.exitGrids, grid)
		: presentation.mapPlan->exitGridAt(grid));
}

// Stock's exit arrows at a map edge (1.3). renderworld's ApplyScrolling raises
// gfUIShowExit* when the mouse sits on a screen edge the view cannot scroll
// past, and Handle UI.cpp shows OKForSectorExit's verdict there in the move
// mode. The selected merc must stand in stock's band near that edge
// (GridNoNearSectorExitEdge, which SoldierOKForSectorExit uses); the edge of
// the world and a barrier cannot be crossed on foot (the static SectorInfo
// every process loads at start, read as stock's GetSectorMvtTimeForGroup
// does). In a battle it is the players' own turn (or real time). The server
// decides, and says who else may come along.
struct EdgeExit
{
	FullEngineCoopClientEdge edge = FullEngineCoopClientEdge::None;
	std::uint8_t direction = 0;    // stock's NORTH, EAST, SOUTH or WEST
	bool allowed = false, impassable = false, selectedNear = false;
	std::uint8_t x = 0, y = 0;     // the sector across that edge
};

// The world of the battle a squad may walk out of now, or 0: the sector is not
// won, and it is the players' turn or real time.
std::uint64_t BattleToWalkOutOf(const CoopSession::CoopCampaignStatus& status) noexcept
{
	FullEngineCoopClientPresentationView view;
	if (status.phase != CoopSession::CoopCampaignPhase::Tactical || status.securedSector ||
		!GetFullEngineCoopClientRuntime().presentationView(view) || view.snapshot == nullptr) return 0;
	const TacticalActorSnapshot* const merc = view.snapshot->find(Controller.selectedActor());
	const TacticalTurnSnapshot& turn = view.snapshot->turn();
	if (merc == nullptr || turn.interruptPhase != TacticalInterruptPhase::None ||
		(turn.turnBased && turn.inCombat && turn.activeTeam != merc->team)) return 0;
	return view.state.worldGeneration;
}

EdgeExit EdgeExitAt(std::int32_t mouseX, std::int32_t mouseY) noexcept
{
	EdgeExit result;
	FullEngineCoopClientPresentationView presentation;
	if (!GetFullEngineCoopClientPresentationReadiness().ready() ||
		!GetFullEngineCoopClientRuntime().presentationView(presentation) || presentation.snapshot == nullptr)
		return result;
	// Stock tests east, west, north, then south; the last one wins at a corner.
	struct Side { FullEngineCoopClientEdge edge; std::uint8_t direction; bool onScreenEdge; int deltaRow, deltaColumn; };
	const Side sides[] = {
		{FullEngineCoopClientEdge::East, EAST, mouseX >= static_cast<std::int32_t>(SCREEN_WIDTH) - 1, -1, 1},
		{FullEngineCoopClientEdge::West, WEST, mouseX <= 0, 1, -1},
		{FullEngineCoopClientEdge::North, NORTH, mouseY <= 0, -1, -1},
		{FullEngineCoopClientEdge::South, SOUTH, mouseY >= static_cast<std::int32_t>(SCREEN_HEIGHT) - 1, 1, 1}};
	for (const Side& side : sides)
		if (side.onScreenEdge && FullEngineCoopClientPresentationCameraAtEdge(
				presentation.state.worldGeneration, side.deltaRow, side.deltaColumn))
		{
			result.edge = side.edge;
			result.direction = side.direction;
		}
	if (result.edge == FullEngineCoopClientEdge::None) return result;
	auto& runtime = GetFullEngineCoopClientRuntime();
	CoopSession::CoopCampaignStatus status; CoopSession::CoopCampaignGroups groups;
	bool leader = false;
	if (!runtime.campaignStatus(status, leader) || !runtime.campaignGroups(groups)) return {};
	const bool retreats = FullEngineCoopClientReturnToMapInput::retreatAvailable(&status, &groups, BattleToWalkOutOf(status));
	if (!retreats && !FullEngineCoopClientReturnToMapInput::available(&status, &groups)) return {};
	const CoopSession::CoopCampaignGroup* const group = SelectedMercGroup(groups);
	if (group == nullptr || group->betweenSectors || (group->vehicle && CoopClientRideOf(Controller.selectedActor()) == CoopClientRide::OnFoot))
		return result;
	const std::uint8_t move = result.direction == NORTH ? NORTH_STRATEGIC_MOVE : result.direction == EAST ?
		EAST_STRATEGIC_MOVE : result.direction == SOUTH ? SOUTH_STRATEGIC_MOVE : WEST_STRATEGIC_MOVE;
	const int x = group->x + (move == EAST_STRATEGIC_MOVE ? 1 : move == WEST_STRATEGIC_MOVE ? -1 : 0);
	const int y = group->y + (move == SOUTH_STRATEGIC_MOVE ? 1 : move == NORTH_STRATEGIC_MOVE ? -1 : 0);
	const bool onMap = group->x >= 1 && group->x <= 16 && group->y >= 1 && group->y <= 16 &&
		x >= 1 && x <= 16 && y >= 1 && y <= 16;
	if (group->z == 0)
	{
		const UINT8 terrain = onMap ? SectorInfo[SECTOR(group->x, group->y)].ubTraversability[move] : EDGEOFWORLD;
		result.impassable = !onMap || terrain == EDGEOFWORLD || terrain == GROUNDBARRIER ||
			(group->vehicle && !CoopClientVehicleMayCross(group->transportationMask, SECTOR(group->x, group->y), move));
	}
	else
	{
		// Underground the next sector lies right behind any side with an entry
		// point, and the squad walks straight on, as through a town.
		static_assert(NORTH_STRATEGIC_MOVE == 0 && EAST_STRATEGIC_MOVE == 1 && SOUTH_STRATEGIC_MOVE == 2 &&
			WEST_STRATEGIC_MOVE == 3, "the map plan counts its sides in this order");
		result.impassable = !onMap || presentation.mapPlan == nullptr || !presentation.mapPlan->entryPointOn(move);
	}
	result.x = onMap ? static_cast<std::uint8_t>(x) : 0;
	result.y = onMap ? static_cast<std::uint8_t>(y) : 0;
	const TacticalActorSnapshot* const merc = presentation.snapshot->find(Controller.selectedActor());
	result.selectedNear = merc != nullptr && merc->level == 0 && GridNoNearSectorExitEdge(merc->grid, static_cast<INT8>(move));
	result.allowed = !result.impassable && result.selectedNear;
	return result;
}

// Stock's tactical UI message (BeginUIMessage, RenderUIMessage; ended by
// RenderTopmostTacticalInterface after CalcUIMessageDuration): the text in a
// merc popup box with the stop icon on a shaded backing, centred across the
// screen 150 px from its top. A new message replaces the one shown.
struct UiMessageState
{
	std::array<wchar_t, CoopSession::CoopMessageLogLineUnits + 1> text{};
	INT32 box = -1;
	UINT16 width = 0, height = 0;
	std::int32_t x = 0, y = 0;
	std::uint64_t started = 0;
	bool shown = false, drawn = false;
};
UiMessageState UiMessage;

void EndUiMessage() noexcept
{
	if (UiMessage.box != -1) RemoveMercPopupBoxFromIndex(static_cast<UINT32>(UiMessage.box));
	UiMessage.box = -1;
	UiMessage.shown = UiMessage.drawn = false;
}

void BeginUiMessage(const wchar_t* text) noexcept
{
	EndUiMessage();
	UiMessage.text = {};
	for (std::size_t i = 0; text != nullptr && text[i] != L'\0' && i + 1 < UiMessage.text.size(); ++i)
		UiMessage.text[i] = text[i];
	UiMessage.started = FullEngineCoopClientMessageClock();
	UiMessage.shown = UiMessage.text[0] != L'\0';
}

// CalcUIMessageDuration: 1000 ms and 50 more per character.
std::uint64_t UiMessageDuration() noexcept
{
	return 1000 + 50 * static_cast<std::uint64_t>(std::wcslen(UiMessage.text.data()));
}

// Shown until stock's time runs out, even when no tactical frame drew it since.
bool UiMessageUp() noexcept
{
	return UiMessage.shown && FullEngineCoopClientMessageClock() - UiMessage.started <= UiMessageDuration();
}

void RenderUiMessage() noexcept
{
	UiMessage.drawn = false;
	if (!UiMessage.shown) return;
	if (!UiMessageUp())
	{
		EndUiMessage();
		return;
	}
	if (UiMessage.box == -1)
	{
		// As InternalBeginUIMessage prepares it without the skull icon.
		SetPrepareMercPopupFlags(MERC_POPUP_PREPARE_FLAGS_MARGINS | MERC_POPUP_PREPARE_FLAGS_STOPICON);
		UiMessage.box = PrepareMercPopupBox(-1, BASIC_MERC_POPUP_BACKGROUND, BASIC_MERC_POPUP_BORDER,
			UiMessage.text.data(), 200, 10, 0, 0, &UiMessage.width, &UiMessage.height);
		if (UiMessage.box == -1)
		{
			UiMessage.shown = false;
			return;
		}
		UiMessage.x = (static_cast<std::int32_t>(SCREEN_WIDTH) - UiMessage.width) / 2;
		UiMessage.y = 150;
	}
	// RenderUIMessage: shade the area first, then the box.
	ShadowVideoSurfaceRect(FRAME_BUFFER, UiMessage.x, UiMessage.y, UiMessage.x + UiMessage.width - 2,
		UiMessage.y + UiMessage.height - 2);
	if (!RenderMercPopUpBoxFromIndex(UiMessage.box, static_cast<INT16>(UiMessage.x), static_cast<INT16>(UiMessage.y),
		FRAME_BUFFER))
	{
		// Another screen cleared the popup boxes: prepare it again next frame.
		UiMessage.box = -1;
		return;
	}
	UiMessage.drawn = true;
}

// Stock's ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, ...) for a click the
// client answers by itself, such as a no-exit arrow's
// (HandleCheckForExitArrowsInput). In tactical, stock's TacticalScreenMsg adds
// it to the message lines and MapScreenMessage shows it as the UI message:
// here a line in the lane with the server's lines and the same box. Stock's
// own text; its %s becomes the merc's name.
void ScreenFeedback(const wchar_t* format, const wchar_t* name) noexcept
{
	std::array<wchar_t, CoopSession::CoopMessageLogLineUnits + 1> text{};
	std::size_t out = 0;
	for (const wchar_t* at = format; at != nullptr && *at != L'\0' && out + 1 < text.size(); ++at)
	{
		if (at[0] == L'%' && at[1] == L's' && name != nullptr)
		{
			for (const wchar_t* n = name; *n != L'\0' && out + 1 < text.size(); ++n) text[out++] = *n;
			++at;
			continue;
		}
		text[out++] = *at;
	}
	(void)GetFullEngineCoopClientRuntime().addLocalMessage(
		FullEngineCoopClientLocalLine(text.data(), FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK));
	BeginUiMessage(text.data());
}

// The interrupt of a teammate who is here but has done nothing for a minute, as
// the server sees it (interruptUnanswered); otherwise 0.
std::uint64_t IdleTeammatesInterrupt(const FullEngineCoopClientControllerView& view) noexcept
{
	auto& runtime = GetFullEngineCoopClientRuntime();
	CoopSession::CoopCampaignStatus status;
	bool leader = false;
	return runtime.campaignStatus(status, leader) && status.interruptUnanswered && !runtime.selfRetirementPending() &&
		!runtime.retired() ? Controller.teammatesInterrupt(view) : 0;
}

// Says once per interrupt that D now ends the wait.
std::uint64_t IdleInterruptTold = 0;
void AnnounceIdleInterrupt(const FullEngineCoopClientControllerView& view) noexcept
{
	const std::uint64_t serial = IdleTeammatesInterrupt(view);
	if (serial == 0 || serial == IdleInterruptTold) return;
	IdleInterruptTold = serial;
	ScreenFeedback(L"Your teammate has done nothing with this interrupt for a minute. Press D to let it pass.", nullptr);
}

// The server sends something at least every five seconds. Twice that without a
// word means the line is down or very bad, and every order would only wait: said
// once, and again when the server is back. After a while longer the client hangs
// up and connects again by itself.
bool SilentServerTold = false;
void AnnounceSilentServer() noexcept
{
	const auto& runtime = GetFullEngineCoopClientRuntime();
	if (runtime.connectionPhase() != FullEngineCoopClientConnectionPhase::Ready &&
		runtime.connectionPhase() != FullEngineCoopClientConnectionPhase::AwaitingBaseline)
	{
		SilentServerTold = false;
		return;
	}
	const bool silent = runtime.serverSilentMilliseconds() >= 11000;
	if (silent == SilentServerTold) return;
	SilentServerTold = silent;
	ScreenFeedback(silent ? L"No word from the server for ten seconds. Orders wait until the line is back."
		: L"The server is back.", nullptr);
}

// The turn or the interrupt is over for this player: stock goes back to the team panel
// (UIHandleEndTurn).
void TurnGivenAway() noexcept
{
	if (gGameExternalOptions.fAutoCollapseInventoryOnTurnEnd) Controller.closeInventory();
}

// Stock's D and its End Turn button: the players' turn, this player's
// interrupt or, after that minute, the teammate's.
void EndTurnOrInterrupt(FullEngineCoopClientControllerView& view) noexcept
{
	auto& runtime = GetFullEngineCoopClientRuntime();
	const std::uint64_t serial = IdleTeammatesInterrupt(view);
	if (serial == 0 || CampaignRequestPending(runtime))
	{
		if (Submit(Controller.endTurn(view), view)) TurnGivenAway();
		return;
	}
	CoopSession::CoopCampaignActionRequest request;
	request.action = CoopSession::CoopCampaignAction::PassIdleInterrupt;
	request.decision = serial;
	LastSendResult = runtime.requestCampaignAction(request);
	HaveSendResult = LastSendResult != CoopSession::FullEngineCoopClientResult::Success;
	LastSendWorldGeneration = 0;
}

// Slice 8, part 5 (D2 c): with the strip gone, a refusal the player can act
// on shows once through ScreenFeedback, where stock shows its own refusals.
// The pure line decides which receipts and words; the mark keeps it once.

// A refusal stock puts in its OK box; without a campaign to stand in, a line.
void SayInNoticeBox(const wchar_t* text) noexcept
{
	CoopSession::CoopCampaignStatus status;
	bool leader = false;
	if (GetFullEngineCoopClientRuntime().campaignStatus(status, leader)) OpenTacticalNotice(text, status);
	else ScreenFeedback(text, nullptr);
}

// The command number of the last walk to a pool: a refused one says why in
// stock's words, and the walk itself forgets the number with the refusal.
std::uint64_t LootWalkCommand = 0;

// HandleTalkInit's words for a person the merc cannot see; one whose name nobody knows
// yet stays "this person".
void SayNoSightToTalk(const TacticalWorldSnapshot* snapshot) noexcept
{
	std::array<wchar_t, TacticalActorDisplayNameCodeUnits + 1> merc{}, person{};
	const auto find = [&](TacticalEntityId who, auto& name) {
		const TacticalActorSnapshot* const actor = snapshot != nullptr ? snapshot->find(who) : nullptr;
		for (std::size_t index = 0; actor != nullptr && index < TacticalActorDisplayNameCodeUnits; ++index)
			name[index] = static_cast<wchar_t>(actor->presentation.displayNameUtf16[index]);
		return actor;
	};
	(void)find(TalkAskedMerc, merc);
	const TacticalActorSnapshot* const other = find(TalkAskedPerson, person);
	if (other == nullptr || !CoopClientHasName(*other) || zHiddenNames[other->profile].Hidden)
		return ScreenFeedback(gzLateLocalizedString[45], merc.data());
	CHAR16 text[CoopSession::CoopMessageLogLineUnits + 1] = {};
	swprintf(text, TacticalStr[NO_LOS_TO_TALK_TARGET], merc.data(), person.data());
	ScreenFeedback(text, nullptr);
}

// The last thing passed to a teammate, for stock's words when they have no room.
struct PassedItem
{
	std::uint64_t command = 0;
	std::uint16_t item = 0;
	TacticalEntityId teammate{};
} LastPass;

void PassHeldItem(FullEngineCoopClientControllerView& view, TacticalEntityId teammate) noexcept
{
	const auto* const owner = view.inventoryFor(Controller.selectedActor());
	const std::uint16_t slot = Controller.inventorySourceSlot();
	const std::uint16_t item = owner != nullptr && slot < owner->slots.size() ? owner->slots[slot].item : 0;
	if (Submit(Controller.passHeldItem(view, teammate), view)) LastPass = {view.outstandingCommandId, item, teammate};
}

// Stock's line for it, "No room to pass %s to %s." False: it was no pass.
bool NoRoomToPass(const FullEngineCoopClientPresentationView& presentation) noexcept
{
	const TacticalActorSnapshot* const teammate = presentation.snapshot != nullptr
		? presentation.snapshot->find(LastPass.teammate) : nullptr;
	if (LastPass.command == 0 || presentation.lastReceipt.commandId != LastPass.command || teammate == nullptr ||
		LastPass.item == 0 || LastPass.item >= gMAXITEMS_READ) return false;
	std::array<wchar_t, TacticalActorDisplayNameCodeUnits + 1> name{};
	for (std::size_t index = 0; index < TacticalActorDisplayNameCodeUnits; ++index)
		name[index] = static_cast<wchar_t>(teammate->presentation.displayNameUtf16[index]);
	try
	{
		// The item first; ScreenFeedback puts the name in the other place.
		std::wstring line = pMessageStrings[MSG_NO_ROOM_TO_PASS_ITEM];
		const std::size_t at = line.find(L"%s");
		if (at == std::wstring::npos) return false;
		line.replace(at, 2, ShortItemNames[LastPass.item]);
		ScreenFeedback(line.c_str(), name.data());
		return true;
	}
	catch (...) { return false; }
}

// Stock IsValidAmmoToReloadRobot's line, with the calibre of the robot's gun.
void RobotNeedsOtherAmmunition(const FullEngineCoopClientPresentationView& presentation) noexcept
{
	std::uint16_t gun = 0;
	if (presentation.snapshot != nullptr)
		for (const TacticalActorSnapshot& actor : presentation.snapshot->actors())
			if (actor.presentation.bodyType == ROBOTNOWEAPON && !actor.hostileToPlayerTeam && actor.loadout.primaryHand.item != 0 &&
				actor.loadout.primaryHand.item < gMAXITEMS_READ)
				gun = actor.loadout.primaryHand.item;
	ScreenFeedback(TacticalStr[ROBOT_NEEDS_GIVEN_CALIBER_STR], AmmoCaliber[Weapon[gun].ubCalibre]);
}

void RefreshReceiptRefusal(const FullEngineCoopClientPresentationView& presentation) noexcept
{
	FullEngineCoopClientReceiptLaneOrder order;
	order.lootWalk = LootWalkCommand;
	order.endsTurn = presentation.lastOrderEndsTurn;
	if (presentation.lastOrder != nullptr) order.words = FullEngineCoopClientRefusalWords(*presentation.lastOrder);
	order.shotRunning = presentation.snapshot != nullptr && presentation.snapshot->turn().commandsBlocked;
	const TacticalActorSnapshot* const selected = presentation.snapshot != nullptr
		? presentation.snapshot->find(Controller.selectedActor()) : nullptr;
	order.mercDown = selected != nullptr && selected->life < OKLIFE;
	FullEngineCoopClientReceiptLaneLine line;
	if (!BuildFullEngineCoopClientReceiptLaneLine(presentation.state, presentation.hasLastReceipt,
			presentation.lastReceipt, ReceiptLaneShown, order, line))
		return;
	ReceiptLaneShown = line.mark;
	Controller.orderRefused();
	if (line.stock == FullEngineCoopClientReceiptStockLine::NotEnoughPoints)
		return ScreenFeedback(TacticalStr[NOT_ENOUGH_APS_STR], nullptr);
	if (line.stock == FullEngineCoopClientReceiptStockLine::NoStanceChange)
	{
		const TacticalActorSnapshot* const merc = presentation.snapshot != nullptr
			? presentation.snapshot->find(Controller.selectedActor()) : nullptr;
		std::array<wchar_t, TacticalActorDisplayNameCodeUnits + 1> name{};
		for (std::size_t index = 0; merc != nullptr && index < TacticalActorDisplayNameCodeUnits; ++index)
			name[index] = static_cast<wchar_t>(merc->presentation.displayNameUtf16[index]);
		return ScreenFeedback(TacticalStr[CANNOT_STANCE_CHANGE_STR], name.data());
	}
	if (line.stock == FullEngineCoopClientReceiptStockLine::Unavailable && selected != nullptr)
		return ActorFeedback(TacticalStr[MERC_IS_UNAVAILABLE_STR], *selected);
	if (line.stock == FullEngineCoopClientReceiptStockLine::NoPath)
		return ScreenFeedback(TacticalStr[NO_PATH], nullptr);
	if (line.stock == FullEngineCoopClientReceiptStockLine::NoSightToTalk)
		return SayNoSightToTalk(presentation.snapshot);
	if (line.stock == FullEngineCoopClientReceiptStockLine::NoRoomToFire)
		return ScreenFeedback(pMessageStrings[MSG_CANT_FIRE_HERE], nullptr);
	if (line.stock == FullEngineCoopClientReceiptStockLine::HandItemNothingThere)
		return ScreenFeedback(L"There is nothing here to use that on.", nullptr);
	if (line.stock == FullEngineCoopClientReceiptStockLine::HandItemRefused)
		return ScreenFeedback(L"That cannot be done here.", nullptr);
	if (line.stock == FullEngineCoopClientReceiptStockLine::HandItemBroken)
		return ScreenFeedback(L"That is broken.", nullptr);
	if (line.stock == FullEngineCoopClientReceiptStockLine::HandItemNoBuilding)
		return ScreenFeedback(New113Message[MSG113_CANNOT_BUILD], nullptr);
	if (line.stock == FullEngineCoopClientReceiptStockLine::ItemDoesNotFit)
		return ScreenFeedback(L"These do not go together.", nullptr);
	if (line.stock == FullEngineCoopClientReceiptStockLine::ItemNotInBattle)
		return ScreenFeedback(L"There is no time for that in a battle.", nullptr);
	if (line.stock == FullEngineCoopClientReceiptStockLine::HandItemNoDetonator)
		return SayInNoticeBox(TacticalStr[ARM_MESSAGE_NO_DETONATOR]);
	if (line.stock == FullEngineCoopClientReceiptStockLine::HandItemAlreadyArmed)
		return SayInNoticeBox(TacticalStr[ARM_MESSAGE_ALREADY_ARMED]);
	if (line.stock == FullEngineCoopClientReceiptStockLine::NoRoom)
	{
		if (!NoRoomToPass(presentation)) ScreenFeedback(L"There is no room for it.", nullptr);
		return;
	}
	if (line.stock == FullEngineCoopClientReceiptStockLine::WrongAmmunition)
		return RobotNeedsOtherAmmunition(presentation);
	std::array<wchar_t, FullEngineCoopClientPresentationCommandFeedbackTextCapacity> text{};
	for (std::size_t index = 0; index < line.length && index + 1 < text.size(); ++index)
		text[index] = static_cast<wchar_t>(static_cast<unsigned char>(line.text[index]));
	ScreenFeedback(text.data(), nullptr);
}

// Stock BeginAutoBandage's OK boxes when it cannot start, from the server's
// refusal detail (Auto Bandage.h, AUTOBANDAGE_REFUSED_*), once per request.
void NoteAutoBandageRefusal(const CoopSession::CoopCampaignStatus& status) noexcept
{
	static std::uint64_t shown = 0;
	CoopSession::CoopCampaignActionResult result;
	bool pending = false;
	if (!GetFullEngineCoopClientRuntime().campaignActionFeedback(result, pending) || pending ||
		result.request.action != CoopSession::CoopCampaignAction::AutoBandage ||
		result.outcome != CoopSession::CoopCampaignActionOutcome::NativeRejected || result.request.requestId == shown)
		return;
	shown = result.request.requestId;
	const wchar_t* const text = result.nativeDetail == AUTOBANDAGE_REFUSED_NOT_CLEARED ? Message[STR_SECTOR_NOT_CLEARED] :
		result.nativeDetail == AUTOBANDAGE_REFUSED_NOT_NEEDED ? TacticalStr[AUTOBANDAGE_NOT_NEEDED] :
		result.nativeDetail == AUTOBANDAGE_REFUSED_NO_KIT ? gzLateLocalizedString[9] :
		result.nativeDetail == AUTOBANDAGE_REFUSED_CANNOT ? TacticalStr[CANT_AUTOBANDAGE_PROMPT] : nullptr;
	if (text != nullptr) OpenTacticalNotice(text, status);
}

// An order to leave, or to hand a merc over, that the server refused: the map
// says so in its own place, the tactical view here, once per request, in a
// battle as well as in a sector that is won.
void NoteLeaveRefusal() noexcept
{
	static std::uint64_t shown = 0;
	CoopSession::CoopCampaignActionResult result;
	bool pending = false;
	if (!GetFullEngineCoopClientRuntime().campaignActionFeedback(result, pending) || pending ||
		result.request.requestId == shown) return;
	shown = result.request.requestId;
	if (const wchar_t* const text = FullEngineCoopClientSectorOrderRefusalText(result)) ScreenFeedback(text, nullptr);
}

// Alt+A is for a sector that is won. Before that it answers in stock's OK box
// (BeginAutoBandage).
void RefuseAidBeforeTheSectorIsWon() noexcept
{
	CoopSession::CoopCampaignStatus status;
	bool leader = false;
	if (!GetFullEngineCoopClientRuntime().campaignStatus(status, leader) ||
		!ReturnToMapInput.refusedBeforeWon(FullEngineCoopClientReturnToMapInput::Key::ArmBandage, status)) return;
	OpenTacticalNotice(Message[STR_SECTOR_NOT_CLEARED], status);
}

// A click on an exit. The server says whether the merc may leave there; its answer
// opens stock's menu, or says why not (ServeSectorExit).
void AskSectorExit(CoopSession::CoopSectorExitWay way, std::int32_t tile, FullEngineCoopClientSectorExit::Place place) noexcept
{
	if (CoopClientSectorExit().waiting()) return; // the wait cursor stands
	FullEngineCoopClientPresentationView presentation;
	CoopSession::CoopSectorExitOrder wish;
	if (GetFullEngineCoopClientRuntime().presentationView(presentation)) wish.world = presentation.state.worldGeneration;
	wish.merc = Controller.selectedActor();
	wish.way = way;
	wish.tile = tile;
	if (!wish.world || !wish.merc.valid() || !AskCoopClientSectorExit(wish, place))
		ScreenFeedback(L"That is not possible right now.", nullptr);
}

// Why the merc does not leave, in stock's words where stock has them.
void SayNoSectorExit(const FullEngineCoopClientSectorExit::Refused& refused)
{
	using Why = CoopSession::CoopSectorExitRefusal;
	const wchar_t* words = nullptr;
	switch (refused.why)
	{
		case Why::None:
		case Why::Count: return;
		case Why::TooFar: words = TacticalStr[MERC_IS_TOO_FAR_AWAY_STR]; break;
		case Why::Impassable: words = TacticalStr[CANNOT_LEAVE_SECTOR_FROM_SIDE_STR]; break;
		case Why::Robot: words = gzLateLocalizedString[1]; break;
		case Why::Escorted: words = pExitingSectorHelpText[EXIT_GUI_ESCORTED_CHARACTERS_CANT_LEAVE_SECTOR_ALONE_STR]; break;
		case Why::Isolates: words = pExitingSectorHelpText[refused.female ? EXIT_GUI_MERC_CANT_ISOLATE_EPC_HELPTEXT_FEMALE_SINGULAR
			: EXIT_GUI_MERC_CANT_ISOLATE_EPC_HELPTEXT_MALE_SINGULAR]; break;
		case Why::IsolatesMany: words = pExitingSectorHelpText[refused.female ? EXIT_GUI_MERC_CANT_ISOLATE_EPC_HELPTEXT_FEMALE_PLURAL
			: EXIT_GUI_MERC_CANT_ISOLATE_EPC_HELPTEXT_MALE_PLURAL]; break;
		case Why::TurnMode: words = TacticalStr[CANNOT_LEAVE_IN_TURN_MODE_STR]; break;
		case Why::NotNow: words = L"%s can only leave on the players' own turn."; break;
		case Why::Leaving: words = L"Somebody is leaving already. Try again in a moment."; break;
		case Why::Vehicle: words = L"%s has to get out of the vehicle first."; break;
		case Why::NoSquad: words = L"%s cannot leave alone: every squad is taken."; break;
		case Why::MilitiaFight: words = L"The militia still fights here. Your last mercs cannot leave this way now."; break;
		case Why::Unavailable: words = L"%s cannot leave the sector right now."; break;
	}
	ScreenFeedback(CoopClientExitWords(words, TacticalNameOf(CoopClientSectorExit().wish().merc), refused.escorted).c_str(), nullptr);
}

// A click on stock's exit arrow asks for stock's "Exiting Sector" menu for
// leaving across that edge (InitSectorExitMenu; 11.26); a click on the
// no-exit arrow sends nothing and says why, as stock's
// HandleCheckForExitArrowsInput does.
void HandleEdgeExitClick(const EdgeExit& edge, std::int32_t mouseX, std::int32_t mouseY) noexcept
{
	if (!edge.allowed)
	{
		if (edge.impassable)
		{
			ScreenFeedback(TacticalStr[CANNOT_LEAVE_SECTOR_FROM_SIDE_STR], nullptr);
			return;
		}
		ScreenFeedback(TacticalStr[MERC_IS_TOO_FAR_AWAY_STR], TacticalNameOf(Controller.selectedActor()).c_str());
		return;
	}
	using Way = CoopSession::CoopSectorExitWay;
	AskSectorExit(edge.direction == NORTH ? Way::North : edge.direction == EAST ? Way::East : edge.direction == SOUTH
		? Way::South : Way::West, -1, {edge.direction, edge.x, edge.y});
	ExitConfirmArrows = true;
	ExitConfirmX = mouseX;
	ExitConfirmY = mouseY;
}

// The world tile under the mouse, or -1 off the map view.
std::int32_t GridUnderMouse() noexcept
{
	FullEngineCoopClientPresentationClick under;
	return ResolveFullEngineCoopClientPresentationClick(static_cast<std::int32_t>(gusMouseXPos),
			static_cast<std::int32_t>(gusMouseYPos), under) &&
		under.kind == FullEngineCoopClientPresentationClickKind::WorldGrid ? under.grid : -1;
}

// The merc took a step a moment ago: they are on their way.
bool MercUnderWay(const FullEngineCoopClientPresentationView& presentation, const TacticalActorSnapshot& merc) noexcept
{
	static std::uint64_t world = 0, steppedAt = 0;
	static TacticalEntityId walker;
	static std::int32_t grid = -1;
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	if (world != presentation.state.worldGeneration || !(walker == merc.id)) steppedAt = 0;
	else if (grid != merc.grid) steppedAt = now;
	world = presentation.state.worldGeneration;
	walker = merc.id;
	grid = merc.grid;
	return steppedAt != 0 && now - steppedAt < 600;
}

// Stock's move cursor cost (10.10): with the move cursor and nothing open, a
// move of the selected merc to the tile under the mouse in the mode a click
// would use. In real time there is no cost, only the way there, and none while
// the merc walks (stock erases the path then).
// Stock's Alt with the move cursor (GetPolledKeyboardInput): the merc goes backwards. A car
// does not.
bool WalksBackwards() noexcept
{
	return _KeyDown(ALT) != FALSE && CoopClientRideOf(Controller.selectedActor()) == CoopClientRide::OnFoot;
}

ShotPreviewKey CurrentMovePreviewKey(const FullEngineCoopClientPresentationView& presentation) noexcept
{
	if (presentation.snapshot == nullptr ||
		Controller.actionCursor() != ActionCursor::None || Controller.inventoryOpen() ||
		Controller.enteringDestination() || Controller.selectingDoor() || Controller.selectingFirstAid())
		return {};
	const std::int32_t grid = ViewOnMercLevel(presentation.snapshot) ? GridUnderMouse() : -1;
	return MovePreviewKeyTo(presentation, presentation.snapshot->find(Controller.selectedActor()), grid);
}

ShotPreviewKey MovePreviewKeyTo(const FullEngineCoopClientPresentationView& presentation,
	const TacticalActorSnapshot* merc, std::int32_t grid) noexcept
{
	ShotPreviewKey key;
	bool validMode = false;
	const std::uint16_t mode = merc != nullptr ? MovementModeFor(*merc, validMode) : 0;
	if (merc == nullptr || !validMode || grid < 0 || grid == merc->grid ||
		mode >= CoopSession::CoopMoveBackwards ||
		(!TurnBasedCombat(presentation) && MercUnderWay(presentation, *merc)))
		return key;
	key.worldGeneration = presentation.state.worldGeneration;
	key.shooter = merc->id;
	key.aim = static_cast<std::uint8_t>(mode | (WalksBackwards() ? CoopSession::CoopMoveBackwards : 0));
	key.shooterPoints = merc->actionPoints;
	key.targetGrid = grid;
	key.targetState = merc->grid;
	key.kind = CoopSession::CoopTacticalPreviewKind::Move;
	return key;
}

// Stock's 'cont' (CheckForMercContMove): in a fight the face of the selected merc who
// stopped on the way goes on with it. The question about that way while the mouse is on
// the face there, and whose face says so in the last picture.
TacticalEntityId GoesOnShown{};
ShotPreviewKey GoesOnKey(const FullEngineCoopClientPresentationView& presentation, std::int32_t x, std::int32_t y) noexcept
{
	CoopClientPanelPart part{};
	const TacticalEntityId merc = CoopClientStockPanelMercAt(x, y, part);
	if (!merc.valid() || part != CoopClientPanelPart::Face || merc != Controller.selectedActor() ||
		presentation.snapshot == nullptr || !TurnBasedCombat(presentation) || !NothingOnTheCursor() ||
		CoopClientOverheadMapOpen() || !Controller.actionsEnabled(ControllerView(presentation)))
		return {};
	const CoopSession::CoopMercSheet* const sheet = GetCoopClientMercRecords().sheet(merc);
	return sheet != nullptr && presentation.snapshot->dimensions().contains(sheet->wayOn)
		? MovePreviewKeyTo(presentation, presentation.snapshot->find(merc), sheet->wayOn) : ShotPreviewKey{};
}

// The way there lies in the world for as long as the mouse is on the face.
void PointAtGoesOn(const FullEngineCoopClientPresentationView& presentation, CoopClientBattlePointer& pointer) noexcept
{
	const ShotPreviewKey key = GoesOnKey(presentation, static_cast<std::int32_t>(gusMouseXPos), static_cast<std::int32_t>(gusMouseYPos));
	if (!key.valid()) return;
	PointerPreviewWanted = key;
	const auto& answer = StandingPointerAnswer(key);
	if (!answer.said || !CoopClientMayGoOn(answer.view)) return;
	try { pointer.answer = answer.view; }
	catch (...) { return; }
	pointer.worldGeneration = presentation.snapshot->epoch();
	pointer.selected = key.shooter;
	pointer.path = true;
	GoesOnShown = key.shooter;
}

// The answered move preview for exactly the move under the mouse now.
FullEngineCoopClientPresentationMovePreview CurrentMovePreview() noexcept
{
	FullEngineCoopClientPresentationMovePreview preview;
	FullEngineCoopClientRuntime& runtime = GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView presentation;
	CoopSession::CoopTacticalPreviewResult answered;
	CoopSession::CoopTacticalPreviewRequest pending;
	if (runtime.presentationView(presentation) && presentation.snapshot != nullptr)
		preview.armed = Controller.moveArmed(ControllerView(presentation));
	if (ShotPreviewAskedId == 0 || ShotPreviewAsked.kind != CoopSession::CoopTacticalPreviewKind::Move ||
		!runtime.presentationView(presentation) || !(CurrentMovePreviewKey(presentation) == ShotPreviewAsked) ||
		!runtime.tacticalPreview(answered, pending) || answered.request.requestId != ShotPreviewAskedId ||
		!answered.computed || !TurnBasedCombat(presentation))
		return preview;
	preview.ready = true;
	preview.possible = answered.outcome == CoopSession::CoopTacticalPreviewOutcome::Ready;
	preview.grid = ShotPreviewAsked.targetGrid;
	preview.actionPoints = answered.actionPoints;
	preview.availablePoints = answered.availablePoints;
	return preview;
}

// Stock's first-aid cursor (slice 10): with the medical kit's cursor up and a
// merc of the medic's team under the mouse on its level (the medic itself for
// self-aid), the number stock's cursor shows there and the refusal stock's
// click meets first, asked of the authority for exactly that medic, patient
// and their state. Asked in both modes; the number shows only in turn-based
// combat.
ShotPreviewKey CurrentFirstAidPreviewKey(const FullEngineCoopClientPresentationView& presentation) noexcept
{
	ShotPreviewKey key;
	TacticalEntityId hovered;
	if (presentation.snapshot == nullptr || Controller.actionCursor() != ActionCursor::Aid ||
		Controller.inventoryOpen() || !HoveredActor(hovered) || !hovered.valid())
		return key;
	const TacticalActorSnapshot* const medic = presentation.snapshot->find(Controller.selectedActor());
	const TacticalActorSnapshot* const patient = presentation.snapshot->find(hovered);
	if (medic == nullptr || patient == nullptr || !patient->active || !patient->inSector || patient->life <= 0 ||
		patient->hostileToPlayerTeam || patient->team != medic->team || patient->level != medic->level)
		return key;
	key.worldGeneration = presentation.state.worldGeneration;
	key.shooter = medic->id;
	key.target = patient->id;
	key.shooterPoints = medic->actionPoints;
	key.targetGrid = patient->grid;
	key.targetState = static_cast<std::int32_t>((static_cast<std::uint32_t>(static_cast<std::uint16_t>(patient->life)) << 16) |
		static_cast<std::uint16_t>(patient->bleeding));
	key.kind = CoopSession::CoopTacticalPreviewKind::FirstAid;
	return key == AidWithoutPrice ? ShotPreviewKey{} : key;
}

// Whether the click with first aid in hand goes by the book's order, which can ask back.
bool AidNeedsAnswer(const FullEngineCoopClientPresentationView& presentation,
	const FullEngineCoopClientControllerView& view, TacticalEntityId patientId) noexcept
{
	const TacticalActorSnapshot* const medic = view.snapshot->find(Controller.selectedActor());
	const TacticalActorSnapshot* const patient = patientId.valid() ? view.snapshot->find(patientId) : nullptr;
	if (medic == nullptr || patient == nullptr || patient == medic || patient->life <= 0 || patient->level != medic->level) return false;
	return patient->team != medic->team || (AidWithoutPrice.valid() && AidWithoutPrice.shooter == medic->id &&
		AidWithoutPrice.target == patientId && !CurrentFirstAidPreviewKey(presentation).valid());
}

// The answered first-aid preview for exactly the medic, patient and state
// under the mouse now.
struct FirstAidPreviewAnswer
{
	bool ready = false;
	bool priced = false;             // stock's tile beside the patient exists
	TacticalEntityId patient;
	std::uint8_t refusal = 0;        // CoopTacticalFirstAidRefusal
	std::int16_t actionPoints = 0;
	std::int16_t availablePoints = 0;
};

FirstAidPreviewAnswer CurrentFirstAidPreview() noexcept
{
	FirstAidPreviewAnswer preview;
	FullEngineCoopClientRuntime& runtime = GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView presentation;
	CoopSession::CoopTacticalPreviewResult answered;
	CoopSession::CoopTacticalPreviewRequest pending;
	if (ShotPreviewAskedId == 0 || ShotPreviewAsked.kind != CoopSession::CoopTacticalPreviewKind::FirstAid ||
		!runtime.presentationView(presentation) || !(CurrentFirstAidPreviewKey(presentation) == ShotPreviewAsked) ||
		!runtime.tacticalPreview(answered, pending) || answered.request.requestId != ShotPreviewAskedId ||
		!answered.computed)
		return preview;
	preview.ready = true;
	preview.priced = answered.outcome == CoopSession::CoopTacticalPreviewOutcome::Ready;
	preview.patient = ShotPreviewAsked.target;
	preview.refusal = answered.chance;
	preview.actionPoints = answered.actionPoints;
	preview.availablePoints = answered.availablePoints;
	return preview;
}

// The client's refusals are the wire's, and its OKLIFE stock's.
static_assert(static_cast<int>(FullEngineCoopClientFirstAidRefusal::CannotTreat) ==
		static_cast<int>(CoopSession::CoopTacticalFirstAidRefusal::CannotTreat) &&
	static_cast<int>(FullEngineCoopClientFirstAidRefusal::NoMedicalSkill) ==
		static_cast<int>(CoopSession::CoopTacticalFirstAidRefusal::NoMedicalSkill) &&
	static_cast<int>(FullEngineCoopClientFirstAidRefusal::NeedsRest) ==
		static_cast<int>(CoopSession::CoopTacticalFirstAidRefusal::NeedsRest) &&
	static_cast<int>(FullEngineCoopClientFirstAidRefusal::NoNeed) ==
		static_cast<int>(CoopSession::CoopTacticalFirstAidRefusal::NoNeed) &&
	static_cast<int>(FullEngineCoopClientFirstAidRefusal::NoWay) ==
		static_cast<int>(CoopSession::CoopTacticalFirstAidRefusal::NoWay) &&
	static_cast<int>(FullEngineCoopClientFirstAidRefusal::TooFewPoints) ==
		static_cast<int>(CoopSession::CoopTacticalFirstAidRefusal::TooFewPoints) &&
	FullEngineCoopClientFirstAidOkLife == OKLIFE, "the client's first-aid refusals and OKLIFE are stock's");

// Stock's first-aid click (slice 10; UIMouseOnValidAttackLocation's medkit
// branch, then HandleItem): the refusal it meets first shows stock's own line
// where stock shows it (ScreenFeedback), and nothing is sent. The authority's
// preview for exactly this medic and patient decides; before it answers,
// what the snapshot shows. True when the click is refused.
bool RefuseFirstAidClick(const FullEngineCoopClientControllerView& view, TacticalEntityId patientId) noexcept
{
	const TacticalActorSnapshot* const medic = view.snapshot->find(Controller.selectedActor());
	const TacticalActorSnapshot* const patient = patientId.valid() ? view.snapshot->find(patientId) : nullptr;
	if (medic == nullptr || patient == nullptr || !patient->active || !patient->inSector || patient->life <= 0 ||
		patient->level != medic->level)
		return false;
	FullEngineCoopClientFirstAidClick click;
	const FirstAidPreviewAnswer answer = CurrentFirstAidPreview();
	click.answered = answer.ready && answer.patient == patientId;
	click.answeredRefusal = answer.refusal;
	click.vehicleOrRobot = patient->presentation.bodyType >= ROBOTNOWEAPON &&
		patient->presentation.bodyType < TOTALBODYTYPES;
	click.life = patient->life;
	click.maximumLife = patient->maximumLife;
	click.bleeding = patient->bleeding;
	using Refusal = FullEngineCoopClientFirstAidRefusal;
	const Refusal refusal = ChooseFullEngineCoopClientFirstAidRefusal(click);
	if (refusal == Refusal::None) return false;
	std::array<wchar_t, TacticalActorDisplayNameCodeUnits + 1> name{};
	const TacticalActorSnapshot* const named =
		FullEngineCoopClientFirstAidRefusalName(refusal) == FullEngineCoopClientFirstAidLineName::Medic ? medic : patient;
	for (std::size_t index = 0; index < TacticalActorDisplayNameCodeUnits; ++index)
		name[index] = static_cast<wchar_t>(named->presentation.displayNameUtf16[index]);
	switch (refusal)
	{
		case Refusal::CannotTreat: ScreenFeedback(TacticalStr[CANNOT_DO_FIRST_AID_STR], name.data()); break;
		case Refusal::NoMedicalSkill: ScreenFeedback(pMessageStrings[MSG_MERC_HAS_NO_MEDSKILL], name.data()); break;
		case Refusal::NeedsRest: ScreenFeedback(gzLateLocalizedString[19], name.data()); break;
		case Refusal::NoNeed: ScreenFeedback(TacticalStr[CANNOT_NO_NEED_FIRST_AID_STR], name.data()); break;
		case Refusal::TooFewPoints: ScreenFeedback(TacticalStr[NOT_ENOUGH_APS_STR], nullptr); break;
		// No tile beside the patient: stock is silent here, and the player clicks on.
		case Refusal::NoWay: ScreenFeedback(TacticalStr[NO_PATH], nullptr); break;
		default: break;
	}
	return true;
}

// Why the aid click on somebody in need did nothing.
void SayWhyNoAid(const FullEngineCoopClientControllerView& view, TacticalEntityId patientId) noexcept
{
	const TacticalActorSnapshot* const medic = view.snapshot->find(Controller.selectedActor());
	const TacticalActorSnapshot* const patient = view.snapshot->find(patientId);
	if (medic == nullptr || patient == nullptr || patient->life <= 0) return;
	using Refusal = FullEngineCoopClientAidRefusal;
	switch (FullEngineCoopClientWhyNoAid(*medic, *patient))
	{
		case Refusal::None: break;
		case Refusal::Unavailable: ActorFeedback(TacticalStr[MERC_IS_UNAVAILABLE_STR], *medic); break;
		case Refusal::MedicBusy: ActorFeedback(L"%s is busy with first aid already.", *medic); break;
		case Refusal::PatientBusy: ActorFeedback(L"%s is busy with first aid already.", *patient); break;
		case Refusal::NoWay: ScreenFeedback(TacticalStr[NO_PATH], nullptr); break;
		case Refusal::NotOurs: ScreenFeedback(L"In co-op first aid is only for the players' mercs.", nullptr); break;
		case Refusal::NoBandages: ActorFeedback(TacticalStr[MERC_IS_OUT_OF_BANDAGES_STR], *medic); break;
	}
}

// The hostile the mouse means, as stock's FindSoldierFromMouse: the hovered
// body when it is hostile, else a hostile standing on the tile.
TacticalEntityId HostileUnderMouse(const FullEngineCoopClientControllerView& view, TacticalEntityId hovered,
	std::int32_t grid) noexcept
{
	if (hovered.valid())
	{
		const TacticalActorSnapshot* const actor = view.snapshot->find(hovered);
		if (actor != nullptr && actor->hostileToPlayerTeam) return hovered;
	}
	TacticalEntityId target;
	return grid >= 0 && ResolveFullEngineCoopClientHostileActorAtGrid(*view.snapshot, Controller.selectedActor(),
		TacticalEntityId{}, grid, FullEngineCoopClientPresentationViewLevel(), target) ? target : TacticalEntityId{};
}

// Anybody the mouse means who is no hostile: the hovered body, else whoever
// stands on the tile.
const TacticalActorSnapshot* OtherPersonUnderMouse(const FullEngineCoopClientControllerView& view, TacticalEntityId hovered,
	std::int32_t grid) noexcept
{
	return view.snapshot == nullptr ? nullptr
		: FullEngineCoopClientPersonMeant(*view.snapshot, hovered, grid, FullEngineCoopClientPresentationViewLevel());
}

// Where a click with the item in hand works: at whoever the mouse means, where
// they stand, else on the clicked tile of the level in view.
bool HandItemTarget(const FullEngineCoopClientControllerView& view, std::int32_t clicked, std::int32_t& grid,
	std::int8_t& level) noexcept
{
	TacticalEntityId hovered;
	(void)HoveredActor(hovered);
	grid = clicked;
	level = FullEngineCoopClientPresentationViewLevel();
	if (const TacticalActorSnapshot* const person = OtherPersonUnderMouse(view, hovered, clicked))
	{
		grid = person->grid;
		level = person->level;
	}
	return grid >= 0;
}

// Stock's cursor for the item in hand: whether there is something to use it on
// under the mouse, and the points it takes, asked of the authority for exactly
// that merc, item and tile.
ShotPreviewKey CurrentHandItemPreviewKey(const FullEngineCoopClientPresentationView& presentation) noexcept
{
	ShotPreviewKey key;
	if (presentation.snapshot == nullptr || Controller.actionCursor() != ActionCursor::Use ||
		Controller.inventoryOpen() || HandHasNoUse(presentation.snapshot))
		return key;
	const TacticalActorSnapshot* const merc = presentation.snapshot->find(Controller.selectedActor());
	std::int32_t grid = -1;
	std::int8_t level = 0;
	if (merc == nullptr || !HandItemTarget(ControllerView(presentation), GridUnderMouse(), grid, level)) return key;
	key.worldGeneration = presentation.state.worldGeneration;
	key.shooter = merc->id;
	key.aim = level != 0 ? 1 : 0;
	key.shooterPoints = merc->actionPoints;
	key.targetGrid = grid;
	key.targetState = merc->loadout.primaryHand.item;
	key.kind = CoopSession::CoopTacticalPreviewKind::HandItem;
	return key;
}

struct HandItemPreviewAnswer
{
	bool useful = false;             // there is something to use it on
	std::int16_t actionPoints = 0;
	std::int16_t availablePoints = 0;
};

HandItemPreviewAnswer CurrentHandItemPreview() noexcept
{
	HandItemPreviewAnswer preview;
	FullEngineCoopClientRuntime& runtime = GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView presentation;
	CoopSession::CoopTacticalPreviewResult answered;
	CoopSession::CoopTacticalPreviewRequest pending;
	if (ShotPreviewAskedId == 0 || ShotPreviewAsked.kind != CoopSession::CoopTacticalPreviewKind::HandItem ||
		!runtime.presentationView(presentation) || !(CurrentHandItemPreviewKey(presentation) == ShotPreviewAsked) ||
		!runtime.tacticalPreview(answered, pending) || answered.request.requestId != ShotPreviewAskedId ||
		answered.outcome != CoopSession::CoopTacticalPreviewOutcome::Ready)
		return preview;
	preview.useful = true;
	preview.actionPoints = answered.actionPoints;
	preview.availablePoints = answered.availablePoints;
	return preview;
}

// The shot's aim limit from the authority's preview, or the protocol's.
// The limit does not depend on the aim, the rounds or the body part, so
// between two right-clicks the last answer for this shot stands: the next one
// is still on its way.
std::uint8_t ShotAimLimit() noexcept
{
	static ShotPreviewKey known;
	static std::uint16_t knownWeapon = 0;
	static std::uint8_t limit = 0;
	FullEngineCoopClientPresentationView presentation;
	if (!GetFullEngineCoopClientRuntime().presentationView(presentation) || presentation.snapshot == nullptr)
		return static_cast<std::uint8_t>(CoopSession::MaximumTacticalFirearmAimTime);
	ShotPreviewKey shot = CurrentShotPreviewKey(presentation);
	shot.aim = 0;
	shot.rounds = 0;
	shot.bodyPart = 0;
	const TacticalActorSnapshot* const shooter = presentation.snapshot->find(shot.shooter);
	const std::uint16_t weapon = shooter != nullptr ? shooter->loadout.primaryHand.item : 0;
	const FullEngineCoopClientPresentationShotPreview preview = CurrentShotPreview();
	if (preview.ready)
	{
		known = shot;
		knownWeapon = weapon;
		limit = preview.maximumAim;
		return limit;
	}
	return shot.valid() && shot == known && weapon == knownWeapon ? limit
		: static_cast<std::uint8_t>(CoopSession::MaximumTacticalFirearmAimTime);
}

// The clicks that count the rounds of full auto. Only the authority knows what
// one more point buys, so a click waits for its answer about the shot as it
// stands; several clicks are counted one after the other, none is lost. They
// belong to the shot that was locked when they were made.
enum class RoundsClick : std::uint8_t { Next, More, Fewer };
std::array<RoundsClick, 8> RoundsClicks{};
std::size_t RoundsClickCount = 0;
ShotPreviewKey RoundsClickShot;

ShotPreviewKey LockedShot(const FullEngineCoopClientPresentationView& presentation) noexcept
{
	ShotPreviewKey shot = CurrentShotPreviewKey(presentation);
	shot.aim = 0;
	shot.rounds = 0;
	shot.bodyPart = 0;
	return shot;
}

void ApplyRoundsClicks(const FullEngineCoopClientPresentationView& presentation) noexcept
{
	if (RoundsClickCount == 0) return;
	if (!Controller.attackLocked() || Controller.spreadHeld() || !(LockedShot(presentation) == RoundsClickShot))
	{
		RoundsClickCount = 0;
		return;
	}
	while (RoundsClickCount != 0)
	{
		const FullEngineCoopClientPresentationShotPreview preview = CurrentShotPreview();
		if (!preview.ready) return;
		const FullEngineCoopClientController::AttackRoundsSteps steps{preview.moreRounds, preview.moreIsLast,
			preview.fewerRounds};
		(void)(RoundsClicks[0] == RoundsClick::Next ? Controller.cycleAttackRounds(steps)
			: Controller.stepAttackRounds(RoundsClicks[0] == RoundsClick::More ? 1 : -1, steps));
		for (std::size_t index = 1; index < RoundsClickCount; ++index) RoundsClicks[index - 1] = RoundsClicks[index];
		--RoundsClickCount;
	}
}

void CountRounds(const FullEngineCoopClientPresentationView& presentation, RoundsClick click) noexcept
{
	const ShotPreviewKey shot = LockedShot(presentation);
	if (!(shot == RoundsClickShot)) RoundsClickCount = 0;
	RoundsClickShot = shot;
	if (RoundsClickCount < RoundsClicks.size()) RoundsClicks[RoundsClickCount++] = click;
	ApplyRoundsClicks(presentation);
}

// A click on a shot whose starting aim is still on its way fires once it is here, or
// unaimed after a second: never at another aim than the cursor shows.
struct FireOnceAimed
{
	ShotPreviewKey shot;
	std::int32_t grid = -1;
	std::uint64_t since = 0;
};
FireOnceAimed FireWaiting;
constexpr std::uint64_t FireWaitingMs = 1000;

// Whether the click that fires has to wait.
bool FireWaitsForAim(const FullEngineCoopClientPresentationView& presentation, std::int32_t grid) noexcept
{
	const FireOnceAimed waited = FireWaiting;
	FireWaiting = {};
	if (!StartingAimOpen(presentation)) return false;
	const ShotPreviewKey shot = LockedShot(presentation);
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	const std::uint64_t since = waited.shot.valid() && waited.shot == shot ? waited.since : now;
	if (now - since >= FireWaitingMs) return false;
	FireWaiting = {shot, grid, since};
	return true;
}

const TacticalActorSnapshot* SelectedShooter(const FullEngineCoopClientPresentationView& presentation) noexcept
{
	return presentation.snapshot != nullptr ? presentation.snapshot->find(Controller.selectedActor()) : nullptr;
}

// Stock's yellow ring: one right-click more at the highest aim, or the highest the merc can
// pay, before the aim starts over.
struct AimRing
{
	TacticalEntityId target;
	std::int32_t tile = -1;
	std::uint8_t aim = 0;
	bool full = false;
};
AimRing AimRingShown;

AimRing AimRingNow(bool full) noexcept
{
	return {Controller.attackTarget(), Controller.attackTileSelected() ? Controller.attackTileGrid() : -1,
		Controller.attackAimTime(), full};
}

bool AimRingFull() noexcept
{
	const AimRing now = AimRingNow(true);
	return AimRingShown.full && Controller.attackLocked() && AimRingShown.target == now.target &&
		AimRingShown.tile == now.tile && AimRingShown.aim == now.aim;
}

// Whether the merc cannot pay one aim more, as the server said about the locked shot or blow.
bool NextAimTooDear(const FullEngineCoopClientPresentationView& presentation) noexcept
{
	const ShotPreviewKey shot = CurrentShotPreviewKey(presentation);
	if (!shot.valid()) return false;
	const auto& answer = StandingPointerAnswer(shot);
	return answer.said && answer.view.has(CoopSession::CoopPointerNextAimTooDear);
}

// Whether the ring takes this right-click, or the aim starts over with it; else there is
// one aim more to take.
bool AimRingTookClick(const FullEngineCoopClientPresentationView& presentation) noexcept
{
	const CoopClientAimClick click = CoopClientAimClickAt(Controller.attackAimTime(), ShotAimLimit(),
		NextAimTooDear(presentation), AimRingFull());
	AimRingShown = click == CoopClientAimClick::Ring ? AimRingNow(true) : AimRing{};
	// At its own limit the aim goes back to none (a blow without one has none to lose).
	if (click == CoopClientAimClick::Again && Controller.attackAimTime() != 0)
		(void)Controller.cycleAttackAim(Controller.attackAimTime());
	return click != CoopClientAimClick::More;
}

// Stock's right-click on a locked shot (HandleRightClickAdjustCursor): more
// rounds in full auto, more aim for anything else; a burst can be aimed only
// with USE_AIMED_BURST. The comma aims full auto too.
void AdjustLockedShot(const FullEngineCoopClientPresentationView& presentation, bool comma) noexcept
{
	const TacticalActorSnapshot* const shooter = SelectedShooter(presentation);
	const int mode = shooter != nullptr ? shooter->weaponMode : 0;
	const bool aimedBurst = gGameExternalOptions.bAimedBurstEnabled != FALSE;
	if (!Controller.meleeTargeting())
	{
		if (FireControlModel::BurstMode(mode) && !aimedBurst) return;
		if (FireControlModel::FullAutoMode(mode) && !(comma && aimedBurst))
		{
			CountRounds(presentation, RoundsClick::Next);
			return;
		}
	}
	if (StartingAimOpen(presentation) || AimRingTookClick(presentation)) return;
	(void)Controller.cycleAttackAim(ShotAimLimit());
}

// Stock's wheel on a locked shot (HandleWheelAdjustCursor and, without
// USE_AIMED_BURST, HandleWheelAdjustCursorWOAB): aim, or the rounds of full
// auto, with Alt or after L where a burst can be aimed.
void WheelOnLockedShot(const FullEngineCoopClientPresentationView& presentation, bool up, bool alt) noexcept
{
	const TacticalActorSnapshot* const shooter = SelectedShooter(presentation);
	const int mode = shooter != nullptr ? shooter->weaponMode : 0;
	const bool aimedBurst = gGameExternalOptions.bAimedBurstEnabled != FALSE;
	if (!Controller.meleeTargeting())
	{
		if (FireControlModel::BurstMode(mode) && !aimedBurst) return;
		if (FireControlModel::FullAutoMode(mode) && (!aimedBurst || alt || Controller.wheelRounds()))
		{
			CountRounds(presentation, up ? RoundsClick::Fewer : RoundsClick::More);
			return;
		}
	}
	// No aim the merc cannot pay.
	if (StartingAimOpen(presentation) || (!up && NextAimTooDear(presentation))) return;
	(void)Controller.stepAttackAim(up ? -1 : 1, ShotAimLimit());
}

// Stock's DetermineCursorBodyLocation: the part of the locked target under the
// mouse. Its body box here is as tall as its stance, so only people have one;
// a crow has legs, and nobody else a part.
void AimAtBodyPartUnderMouse(const FullEngineCoopClientControllerView& view) noexcept
{
	const TacticalEntityId target = Controller.attackTarget();
	const TacticalActorSnapshot* const actor = target.valid() ? view.snapshot->find(target) : nullptr;
	FullEngineCoopClientHoverLabel hover;
	int part = AIM_SHOT_RANDOM;
	if (actor != nullptr && ResolveFullEngineCoopClientPresentationHover(hover) && hover.actor == target)
	{
		if (actor->presentation.bodyType == CROW) part = AIM_SHOT_LEGS;
		else if (actor->presentation.bodyType <= REGFEMALE)
			part = static_cast<int>(FireControlModel::AimedBodyPart(
				actor->stance == TacticalStance::Standing ? ANIM_STAND
					: actor->stance == TacticalStance::Crouched ? ANIM_CROUCH : ANIM_PRONE,
				static_cast<int>(gusMouseYPos), hover.body.top, hover.body.bottom));
	}
	Controller.aimAtBodyPart(static_cast<std::uint8_t>(part));
}

// Every frame, before the frame's clicks. Stock's mouse over a seen enemy
// (Handle UI.cpp): the move cursor becomes the hand item's action cursor and
// goes back when the mouse leaves (a medical kit's does not: it treats
// teammates). Stock's automatic confirm (UI Cursors.cpp): the gun cursor
// locks onto the enemy under it; off it an actor lock ends, and a tile lock
// ends when the mouse leaves the tile. A frame whose view cannot tell (it is
// resynchronizing) keeps the cursor and the lock.
void RefreshActionCursor(const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view) noexcept
{
	if (view.snapshot == nullptr) return;
	if (BattleMenuOpen() || AttackOwnAsked.valid() || LookCursorUp() || HandCursorUp()) return;
	TacticalEntityId hovered;
	if (!HoveredActor(hovered)) return;
	const std::int32_t grid = GridUnderMouse();
	// The left button is down on a burst: the shot is being drawn over the
	// tiles, whatever the mouse passes.
	if (Controller.spreadHeld())
	{
		Controller.dragSpread(view, grid);
		return;
	}
	const TacticalEntityId target = HostileUnderMouse(view, hovered, grid);
	ActionCursor cursor = Controller.actionCursor();
	if (cursor == ActionCursor::None)
	{
		const ActionCursor kind = ActionCursorForSelected(presentation);
		if (!target.valid() || kind == ActionCursor::None || kind == ActionCursor::Aid ||
			Controller.inventoryOpen() || Controller.enteringDestination() || Controller.selectingDoor() ||
			Controller.selectingFirstAid() || TalkCursorUp() || HandCursorUp() ||
			!Controller.beginActionCursor(view, kind, true))
			return;
		cursor = kind;
	}
	else if (Controller.actionCursorByHover() && !target.valid())
	{
		Controller.cancelActionCursor();
		return;
	}
	if (cursor == ActionCursor::Melee && Controller.attackLocked())
	{
		// A blow's lock ends too when the mouse leaves whom it is meant for.
		if (target == Controller.attackTarget()) AimAtBodyPartUnderMouse(view);
		else Controller.clearAttackLock();
		return;
	}
	if (cursor != ActionCursor::Fire) return;
	if (target.valid() && Controller.lockAttackTarget(view, target))
	{
		AimAtBodyPartUnderMouse(view);
		return;
	}
	const TacticalActorSnapshot* const other = OtherPersonUnderMouse(view, hovered, grid);
	const std::int32_t tile = other != nullptr ? other->grid : grid;
	const std::int8_t level = other != nullptr ? other->level : FullEngineCoopClientPresentationViewLevel();
	if (Controller.attackTarget().valid() ||
		(Controller.attackTileSelected() && (tile != Controller.attackTileGrid() || level != Controller.attackTileLevel())))
		Controller.clearAttackLock();
}

void HandleActionRightClick(const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view) noexcept
{
	const ActionCursor current = Controller.actionCursor();
	if (current == ActionCursor::None)
	{
		(void)Controller.beginActionCursor(view, ActionCursorForSelected(presentation));
		if (Controller.actionCursor() == ActionCursor::None) (void)SayWhyNoOrder(view);
		return;
	}
	// Stock's right button during a drag gives the spread up.
	if (!Controller.spreadHeld() && (current == ActionCursor::Fire || current == ActionCursor::Melee) &&
		Controller.attackLocked() && TurnBasedCombat(presentation))
	{
		AdjustLockedShot(presentation, _KeyDown(COMMA) != FALSE);
		return;
	}
	Controller.cancelActionCursor();
}

// A click on a vehicle with the move cursor up: stock's wheel brings the merc to its
// door, its right button opens the menu of seats. A player's own merc inside is selected
// first, as stock's click on somebody of theirs does. False: it was about no vehicle.
bool ClickVehicleUnderMouse(FullEngineCoopClientControllerView& view, bool right, std::int32_t x, std::int32_t y) noexcept
{
	TacticalEntityId hovered;
	const TacticalEntityId merc = Controller.selectedActor();
	if (view.snapshot == nullptr || !ViewOnMercLevel(view.snapshot) || !HoveredActor(hovered) || !hovered.valid()) return false;
	TacticalEntityId rider = right ? TacticalEntityId{} : CoopClientRiderAt(hovered, 0);
	for (std::size_t next = 1; rider.valid(); rider = CoopClientRiderAt(hovered, next++))
		if (rider == merc || Controller.selectActor(view, rider)) return true;
	FullEngineCoopClientIntentRequest request;
	if (!ClickCoopClientVehicle(*view.snapshot, merc, hovered, right, x, y, request)) return false;
	if (request) (void)Submit(request, view);
	return true;
}

// Stock's first-aid click on a patient the medic does not stand beside
// (slice 10): the authority walks the medic to its action tile; once the
// medic has stood still beside the patient for a moment, the click goes again,
// now as the aid itself, once (FullEngineCoopClientAidWalk, RefreshAidWalk).
FullEngineCoopClientAidWalk AidWalk;

// The order itself: the click, the click with the answer of stock's box, and
// the click once more where the merc arrived. False when nothing went out.
bool SendHandItemOrder(const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view, FullEngineCoopClientHandItemOrder::Order order) noexcept
{
	const TacticalActorSnapshot* const merc =
		view.snapshot != nullptr ? view.snapshot->find(Controller.selectedActor()) : nullptr;
	if (merc == nullptr || order.item == 0 || merc->loadout.primaryHand.item != order.item) return false;
	const TacticalEntityId worker = merc->id;
	const std::int32_t from = merc->grid;
	const bool fighting = TurnBasedCombat(presentation);
	if (!Submit(Controller.useHandItem(view, order.grid, order.level, order.question, order.answer), view)) return false;
	HandItemOrder.arm(presentation.state.worldGeneration, worker, from, fighting, order, view.outstandingCommandId);
	return true;
}

// Stock's click with the item in hand (UIHandleMercAttack, then HandleItem).
void UseHandItemAt(const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view, std::int32_t clicked) noexcept
{
	const TacticalActorSnapshot* const merc =
		view.snapshot != nullptr ? view.snapshot->find(Controller.selectedActor()) : nullptr;
	FullEngineCoopClientHandItemOrder::Order order;
	if (merc == nullptr || !HandItemTarget(view, clicked, order.grid, order.level)) return;
	order.item = merc->loadout.primaryHand.item;
	if (SendHandItemOrder(presentation, view, order)) Controller.cancelActionCursor();
}

void AnswerHandItemBox(std::uint8_t button, const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view) noexcept
{
	TacticalBoxPressed = -1;
	if (!HandItemOrder.answered(button))
	{
		HandItemOrder.disarm();
		return;
	}
	if (SendHandItemOrder(presentation, view, HandItemOrder.order())) return;
	HandItemOrder.disarm();
	ScreenFeedback(L"That is not possible now. Try again.", nullptr);
}

// The answer to that click: stock's box, the walk and the click again on
// arrival, or the work (FullEngineCoopClientHandItemOrder).
void RefreshHandItemOrder(const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view) noexcept
{
	if (!HandItemOrder.armed()) return;
	using Answer = FullEngineCoopClientHandItemOrder::Answer;
	using Step = FullEngineCoopClientHandItemOrder::Step;
	using Status = CoopSession::CoopTacticalIntentReceiptStatus;
	FullEngineCoopClientHandItemOrder::Seen seen;
	seen.world = presentation.state.worldGeneration;
	seen.selected = Controller.selectedActor();
	seen.outstanding = view.outstandingCommandId;
	if (presentation.hasLastReceipt && presentation.lastReceipt.commandId == HandItemOrder.command())
	{
		const Status status = presentation.lastReceipt.status;
		seen.order = status == Status::Queued ? Answer::Queued
			: status == Status::Applied ? Answer::Applied : Answer::Refused;
		if (status == Status::Rejected) seen.asked = CoopSession::HandItemQuestionAsked(presentation.lastReceipt.reason);
	}
	const TacticalActorSnapshot* const merc =
		presentation.snapshot != nullptr ? presentation.snapshot->find(seen.selected) : nullptr;
	seen.mercPresent = merc != nullptr && merc->active && merc->inSector && merc->life > 0;
	seen.mercGrid = merc != nullptr ? merc->grid : -1;
	seen.columns = presentation.snapshot != nullptr ? presentation.snapshot->dimensions().columns : 0;
	seen.handItem = merc != nullptr ? merc->loadout.primaryHand.item : 0;
	seen.settled = seen.mercPresent && Controller.mercSettled(view);
	seen.fighting = TurnBasedCombat(presentation);
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	switch (HandItemOrder.update(seen, now))
	{
		case Step::Ask:
			// Its box opens with the next frame; the arrow goes back to the walk.
			TacticalBoxPressed = -1;
			Controller.cancelActionCursor();
			break;
		case Step::Send:
			if (!SendHandItemOrder(presentation, view, HandItemOrder.order()) && !HandItemOrder.refused(now))
				ScreenFeedback(L"That is not possible now. Try again.", nullptr);
			break;
		case Step::Stopped:
		{
			std::array<wchar_t, TacticalActorDisplayNameCodeUnits + 1> name{};
			for (std::size_t index = 0; index < TacticalActorDisplayNameCodeUnits; ++index)
				name[index] = static_cast<wchar_t>(merc->presentation.displayNameUtf16[index]);
			ScreenFeedback(L"%s stopped on the way. Click again to go on.", name.data());
			break;
		}
		case Step::Nothing: break;
	}
}

// Stock's left button held on a burst or on full auto, on a locked shot or, out
// of combat, anywhere: dragged over other tiles it spreads the rounds over them.
std::uint64_t SpreadHeldSince = 0;

void BeginSpread(const FullEngineCoopClientPresentationView& presentation,
	const FullEngineCoopClientControllerView& view) noexcept
{
	// A drag whose button came up unseen does not go on with this one.
	Controller.cancelSpread();
	const std::int32_t grid = GridUnderMouse();
	if (Controller.actionCursor() != ActionCursor::Fire || grid < 0 ||
		(TurnBasedCombat(presentation) && !Controller.attackLocked()))
		return;
	// The count the cursor shows is where the drag starts from.
	const FullEngineCoopClientPresentationShotPreview preview = CurrentShotPreview();
	if (preview.ready && preview.moreRounds != 0) Controller.takeAttackRounds(preview.rounds);
	if (Controller.beginSpread(view, grid, FullEngineCoopClientPresentationViewLevel()))
		SpreadHeldSince = FullEngineCoopClientMessageClock();
}

// The button came up. True when it was a spread: held for stock's 300 ms
// (LMOUSECLICK_DELAY) and let go on another tile. Else it is a plain click.
bool ReleaseSpread(FullEngineCoopClientControllerView& view, bool overWorld) noexcept
{
	if (!Controller.spreadHeld()) return false;
	Controller.dragSpread(view, GridUnderMouse());
	const bool moved = Controller.spreading();
	if (!overWorld || !moved || FullEngineCoopClientMessageClock() - SpreadHeldSince < 300)
	{
		Controller.cancelSpread();
		// Let go over a panel, stock drops the spread and the click with it.
		return moved && !overWorld;
	}
	const FullEngineCoopClientPresentationShotPreview preview = CurrentShotPreview();
	(void)Submit(Controller.submitSpread(view, preview.ready ? preview.rounds : std::uint8_t{0}), view);
	// Also when nothing could be ordered: the button is up.
	Controller.cancelSpread();
	return true;
}

void HandleActionLeftClick(const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view, std::int32_t grid) noexcept
{
	if (view.snapshot == nullptr) return;
	if (PlaceUnderMouse(presentation.snapshot) != 0)
	{
		if (OrderCoopClientPlace(UseView(presentation, view), grid, 0)) Controller.cancelActionCursor();
		else (void)SayWhyNoOrder(view);
		return;
	}
	const bool turnBased = TurnBasedCombat(presentation);
	switch (Controller.actionCursor())
	{
		case ActionCursor::Fire:
		case ActionCursor::Melee:
		{
			const bool melee = Controller.actionCursor() == ActionCursor::Melee;
			TacticalEntityId hovered;
			(void)HoveredActor(hovered);
			const TacticalEntityId target = HostileUnderMouse(view, hovered, grid);
			const auto fire = [&]() {
				// What the cursor shows is what is ordered: the part under the
				// mouse, and in full auto the rounds the price is for.
				if (target.valid()) AimAtBodyPartUnderMouse(view);
				if (FireWaitsForAim(presentation, grid)) return;
				const FullEngineCoopClientPresentationShotPreview preview = CurrentShotPreview();
				if (preview.ready && preview.moreRounds != 0) Controller.takeAttackRounds(preview.rounds);
				(void)Submit(melee ? Controller.submitMeleeAttack(view)
					: Controller.attackTileSelected() ? Controller.submitFireAtTile(view)
					: Controller.submitAimedFirearmAttack(view), view);
			};
			if (target.valid())
			{
				const bool locked = Controller.attackTarget() == target;
				if (!Controller.lockAttackTarget(view, target))
				{
					// Only a fist or a blade meets one it cannot take: on another level.
					if (!SayWhyNoOrder(view)) ScreenFeedback(TacticalStr[NO_PATH], nullptr);
					return;
				}
				if (locked || !turnBased) fire();
				return;
			}
			using Click = FullEngineCoopClientAttackClick;
			const TacticalActorSnapshot* const other = OtherPersonUnderMouse(view, hovered, grid);
			const Click click = ChooseFullEngineCoopClientAttackClick(other,
				Controller.selectedActor(), melee, grid, FullEngineCoopClientPresentationViewLevel());
			if (click.kind == Click::Kind::OnlyEnemies)
				ScreenFeedback(L"In co-op a fist or a blade can only be used on an enemy.", nullptr);
			// Stock's blade on a tile: a body to take the head or the clothes of.
			if (melee && click.kind == Click::Kind::Nothing) UseHandItemAt(presentation, view, grid);
			if (click.kind != Click::Kind::Tile && click.kind != Click::Kind::OwnPeople) return;
			const bool locked = Controller.attackTileSelected() && Controller.attackTileGrid() == click.grid &&
				Controller.attackTileLevel() == click.level;
			if (!Controller.lockAttackTile(view, click.grid, click.level)) return;
			if (!locked && turnBased) return;
			// Stock asks first about the players' own people.
			if (click.kind == Click::Kind::OwnPeople && other->id != AttackOwnAgreed) AskAboutOwnPerson(*other);
			else fire();
			return;
		}
		case ActionCursor::Throw:
		{
			// Stock's UIHandleMercAttack: a soldier under the cursor is the target,
			// on the soldier's own level; else the clicked tile on the level in view.
			TacticalEntityId hovered;
			const TacticalActorSnapshot* const under = HoveredActor(hovered) && hovered.valid()
				? view.snapshot->find(hovered) : nullptr;
			const FullEngineCoopClientIntentRequest thrown = under != nullptr
				? Controller.throwAt(view, under->grid, under->level)
				: Controller.throwAt(view, grid, FullEngineCoopClientPresentationViewLevel());
			if (thrown)
			{
				Controller.cancelActionCursor();
				(void)Submit(thrown, view);
			}
			// The merc's own tile, when a throw could go at all.
			else if (!SayWhyNoOrder(view) && Controller.actionsEnabled(view))
				ScreenFeedback(TacticalStr[CANNOT_THROW_TO_DEST_STR], nullptr);
			return;
		}
		case ActionCursor::Use:
			if (!HandHasNoUse(presentation.snapshot)) UseHandItemAt(presentation, view, grid);
			return;
		case ActionCursor::Aid:
		{
			// The hovered merc, else the one on the clicked tile (an ambiguous
			// shared tile picks nobody).
			TacticalEntityId patient;
			(void)HoveredActor(patient);
			// Slice 10: stock's click refuses first, in stock's order, with
			// stock's own line, and then nothing leaves.
			TacticalEntityId clicked = patient;
			std::size_t onTile = 0;
			if (!clicked.valid())
				for (const TacticalActorSnapshot& candidate : view.snapshot->actors())
					if (candidate.grid == grid && candidate.level == FullEngineCoopClientPresentationViewLevel() &&
						candidate.active && candidate.inSector && candidate.life > 0)
					{
						clicked = candidate.id;
						++onTile;
					}
			if (onTile > 1) clicked = {};
			// Somebody of no team of ours, or a surgery stock asks about first: the server
			// says which question there is, and why not when there is none.
			if (AidNeedsAnswer(presentation, view, clicked))
			{
				if (OrderCoopClientAid(UseView(presentation, view), clicked)) Controller.cancelActionCursor();
				else (void)SayWhyNoOrder(view);
				return;
			}
			if (RefuseFirstAidClick(view, clicked)) return;
			FullEngineCoopClientIntentRequest aid = patient.valid()
				? Controller.beginFirstAid(view, patient) : FullEngineCoopClientIntentRequest{};
			if (!aid)
				for (const TacticalActorSnapshot& candidate : view.snapshot->actors())
				{
					if (candidate.grid != grid || candidate.level != FullEngineCoopClientPresentationViewLevel()) continue;
					const FullEngineCoopClientIntentRequest request = Controller.beginFirstAid(view, candidate.id);
					if (!request) continue;
					if (aid) return;
					aid = request;
				}
			if (aid)
			{
				Controller.cancelActionCursor();
				// A patient the medic does not stand beside: the authority walks
				// the medic there first, and the aid goes again on arrival
				// (slice 10, RefreshAidWalk). Beside someone lying down only the
				// authority knows which it was; an aid that begins ends the wait.
				const auto* target = std::get_if<CoopSession::BeginFirstAidTacticalIntent>(&aid.payload);
				if (Submit(aid, view) && target != nullptr)
					AidWalk.arm(presentation.state.worldGeneration, aid.actor, target->target, view.outstandingCommandId);
			}
			else if (clicked.valid() && !SayWhyNoOrder(view)) SayWhyNoAid(view, clicked);
			return;
		}
		case ActionCursor::None:
			return;
	}
}

// The click goes again while the mouse stays on what it was meant for.
void RefreshWaitingShot(const FullEngineCoopClientPresentationView& presentation, FullEngineCoopClientControllerView& view) noexcept
{
	TakeStartingAim(presentation);
	if (!FireWaiting.shot.valid()) return;
	if (Controller.attackLocked() && LockedShot(presentation) == FireWaiting.shot)
		HandleActionLeftClick(presentation, view, FireWaiting.grid);
	else FireWaiting = {};
}

// Stock's / (LocateSoldier): the camera back on the selected merc.
constexpr UINT32 StockCentreKey = '/';

// Stock's look cursor (L, LOOKCURSOR_MODE): a click turns the selected merc
// toward the clicked tile (LC_LOOK); a right-click or Esc ends it. It belongs
// to the merc it was raised for.
bool LookCursor = false;
TacticalEntityId LookCursorActor{};

bool LookCursorUp() noexcept
{
	if (LookCursor && (LookCursorActor != Controller.selectedActor() ||
			Controller.actionCursor() != FullEngineCoopClientController::ActionCursor::None ||
			(Controller.inventoryShown() && !(CoopClientMercPanelShown() && NothingOnTheCursor())) ||
			Controller.selectingDoor() || Controller.selectingFirstAid()))
		LookCursor = false;
	return LookCursor;
}

// Stock's direction from one tile to another (N = 0, clockwise), for W.
bool DirectionToward(const TacticalWorldSnapshot& snapshot, std::int32_t from, std::int32_t to,
	std::uint8_t& direction) noexcept
{
	const TacticalWorldDimensions dimensions = snapshot.dimensions();
	if (!dimensions.contains(from) || !dimensions.contains(to) || from == to) return false;
	const double dx = static_cast<double>(to % dimensions.columns - from % dimensions.columns);
	const double dy = static_cast<double>(to / dimensions.columns - from / dimensions.columns);
	const double degrees = std::atan2(dy, dx) * 180.0 / 3.14159265358979323846;
	direction = static_cast<std::uint8_t>(static_cast<int>(std::lround((degrees + 90.0) / 45.0) + 8) % 8);
	return true;
}

// Stock's door click and door menu (11.2; Handle Doors.cpp, Interface.cpp).
// A click on a door the selected merc stands at opens it, or closes it when
// open. When the authority answers that the door is locked, stock's door menu
// opens beside the click; its choice is the co-op door action. A click on a
// door farther away walks the merc to it first (11.9, Handle UI.cpp): the
// authority applies that walk, and once he has stood still by the door for a
// moment the click is sent again, now as the door click above.
struct PendingDoorClick
{
	std::uint64_t command = 0;
	std::uint64_t world = 0;
	std::int32_t grid = -1;
	std::int32_t x = 0;
	std::int32_t y = 0;
	bool approach = false;
	bool walking = false;
	bool desiredOpen = false;
	TacticalEntityId merc;
	std::int32_t lastGrid = -1;
	std::uint64_t stillSince = 0;
	unsigned sendFailures = 0;
};
constexpr std::uint64_t DoorArrivalStillMs = 500;
constexpr unsigned DoorArrivalSendAttempts = 3;
constexpr std::uint64_t DoorArrivalGiveUpMs = 10000;
PendingDoorClick PendingDoor;
std::int32_t DoorMenuAnchorX = 0;
std::int32_t DoorMenuAnchorY = 0;

FullEngineCoopClientDoorMenuView CurrentDoorMenu() noexcept
{
	FullEngineCoopClientDoorMenuView menu;
	if (!Controller.selectingDoor()) return menu;
	menu.open = true;
	// Stock greys what the merc cannot try (11.22): the authority's answer for
	// exactly this merc, door and points.
	{
		FullEngineCoopClientRuntime& runtime = GetFullEngineCoopClientRuntime();
		FullEngineCoopClientPresentationView presentation;
		CoopSession::CoopTacticalPreviewResult answered;
		CoopSession::CoopTacticalPreviewRequest pending;
		if (ShotPreviewAskedId != 0 && ShotPreviewAsked.kind == CoopSession::CoopTacticalPreviewKind::DoorMenu &&
			runtime.presentationView(presentation) && CurrentDoorMenuPreviewKey(presentation) == ShotPreviewAsked &&
			runtime.tacticalPreview(answered, pending) && answered.request.requestId == ShotPreviewAskedId &&
			answered.computed)
		{
			menu.availabilityKnown = true;
			for (std::size_t row = 0; row < FullEngineCoopClientDoorMenuRows; ++row)
				menu.disabled[row] = FullEngineCoopClientDoorMenuRowDisabled(
					FullEngineCoopClientDoorMenuActions[row], answered.chance);
		}
	}
	menu.doorGrid = Controller.selectedDoorBaseGrid();
	menu.viewRight = SCREEN_WIDTH;
	menu.viewBottom = gsVIEWPORT_WINDOW_END_Y;
	menu.anchorX = DoorMenuAnchorX;
	menu.anchorY = DoorMenuAnchorY;
	// Stock's place: over the merc.
	const TacticalEntityId merc = Controller.selectedActor();
	FullEngineCoopClientActorScreenBox body;
	std::array<std::uint16_t, TacticalActorDisplayNameCodeUnits> bodyName{};
	if (ProjectFullEngineCoopClientPresentationActor(merc, body, bodyName))
	{
		const CoopBattleMenu::Place place = CoopBattleMenu::DoorMenuPlace(body.left, body.top, body.right - body.left,
			body.bottom - body.top, menu.viewRight, menu.viewBottom);
		menu.anchorX = place.x;
		menu.anchorY = place.y;
	}
	// What each choice costs, which stock names in a turn of the battle.
	FullEngineCoopClientPresentationView shown;
	const TacticalActorSnapshot* const actor = GetFullEngineCoopClientRuntime().presentationView(shown) &&
		shown.snapshot != nullptr ? shown.snapshot->find(merc) : nullptr;
	const CoopSession::CoopBattleMenuMerc* const costs =
		actor != nullptr && TurnBasedCombat(shown) ? CoopClientBattleMenuMerc(merc) : nullptr;
	// Stock's button texts, by the HANDLE_DOOR_* code each row sends.
	for (std::size_t row = 0; row < FullEngineCoopClientDoorMenuRows; ++row)
	{
		int icon = CANCEL_ICON;
		const std::uint8_t action = FullEngineCoopClientDoorMenuActions[row];
		switch (action)
		{
			case 1: icon = OPEN_DOOR_ICON; break;
			case 6: icon = USE_KEYRING_ICON; break;
			case 9: icon = USE_CROWBAR_ICON; break;
			case 3: icon = LOCKPICK_DOOR_ICON; break;
			case 7: icon = EXPLOSIVE_DOOR_ICON; break;
			case 2: icon = EXAMINE_DOOR_ICON; break;
			case 4: icon = BOOT_DOOR_ICON; break;
			case 8: icon = UNTRAP_DOOR_ICON; break;
			default: break;
		}
		const CHAR16* const text = pTacticalPopupButtonStrings[icon];
		std::size_t length = 0;
		// '|' marks stock's hotkey underline; it is not drawn.
		for (std::size_t unit = 0; text != nullptr && text[unit] != 0 &&
				length < FullEngineCoopClientDoorMenuLabelUnits; ++unit)
			if (text[unit] != L'|') menu.labels[row][length++] = static_cast<std::uint16_t>(text[unit]);
		if (costs != nullptr && action != FullEngineCoopClientDoorMenuCancel)
		{
			const std::int32_t cost = costs->doorCost(action);
			if (action == 1) menu.disabled[row] = FullEngineCoopClientDoorMenuOpenDisabled(true, actor->actionPoints, cost);
			wchar_t points[16];
			sgp_swprintf(points, std::size(points), L" ( %d )", cost);
			for (std::size_t unit = 0; points[unit] != 0 && length < FullEngineCoopClientDoorMenuLabelUnits; ++unit)
				menu.labels[row][length++] = static_cast<std::uint16_t>(points[unit]);
		}
		menu.labelLengths[row] = static_cast<std::uint8_t>(length);
	}
	return menu;
}

// The walk to a far door (11.9): once the merc that walked has stood still by
// the door for a moment, the door click goes again. Any other command, another
// selection, the door already as wanted or a stop away from it ends the wait.
// A door out of sight on the way is still the door he goes to, as in stock.
void RefreshDoorArrival(const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view) noexcept
{
	const TacticalActorSnapshot* const merc =
		presentation.snapshot != nullptr ? presentation.snapshot->find(PendingDoor.merc) : nullptr;
	const TacticalDoorSnapshot* const door =
		presentation.snapshot != nullptr ? presentation.snapshot->findDoor(PendingDoor.grid) : nullptr;
	if (presentation.state.worldGeneration != PendingDoor.world || merc == nullptr ||
		(door != nullptr && door->open == PendingDoor.desiredOpen) || Controller.selectedActor() != PendingDoor.merc ||
		view.outstandingCommandId != 0)
	{
		PendingDoor = {};
		return;
	}
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	if (merc->grid != PendingDoor.lastGrid)
	{
		PendingDoor.lastGrid = merc->grid;
		PendingDoor.stillSince = now;
		return;
	}
	if (now - PendingDoor.stillSince < DoorArrivalStillMs) return;
	if (!Controller.doorUsable(view, PendingDoor.grid))
	{
		// He stopped short of the door (no points left, or another way).
		if (now - PendingDoor.stillSince >= DoorArrivalGiveUpMs) PendingDoor = {};
		return;
	}
	// A send the client core refuses for a moment is tried again a little later.
	const PendingDoorClick arrived = PendingDoor;
	if (SubmitOnArrival(Controller.clickDoor(view, arrived.grid), view))
		PendingDoor = {view.outstandingCommandId, arrived.world, arrived.grid, arrived.x, arrived.y};
	else if (++PendingDoor.sendFailures >= DoorArrivalSendAttempts)
	{
		PendingDoor = {};
		(void)SayWhyNoOrder(view);
	}
	else
		PendingDoor.stillSince = now;
}

// The door click's answer: a locked door opens stock's menu on that door; a
// far door's walk waits for the merc to arrive (RefreshDoorArrival).
void RefreshDoorMenu(const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view) noexcept
{
	if (PendingDoor.walking)
	{
		RefreshDoorArrival(presentation, view);
		return;
	}
	if (PendingDoor.command == 0) return;
	if (presentation.state.worldGeneration != PendingDoor.world)
	{
		PendingDoor = {};
		return;
	}
	if (!presentation.hasLastReceipt || presentation.lastReceipt.commandId != PendingDoor.command) return;
	const CoopSession::CoopTacticalIntentReceipt& receipt = presentation.lastReceipt;
	// Queued is not an answer yet: the walk (or the door) is applied later.
	if (receipt.status == CoopSession::CoopTacticalIntentReceiptStatus::Queued) return;
	if (receipt.status == CoopSession::CoopTacticalIntentReceiptStatus::Rejected &&
		receipt.reason == CoopSession::CoopTacticalIntentReceiptReason::DoorLocked &&
		Controller.openDoorMenu(view, PendingDoor.grid))
	{
		DoorMenuAnchorX = PendingDoor.x;
		DoorMenuAnchorY = PendingDoor.y;
	}
	else if (receipt.status == CoopSession::CoopTacticalIntentReceiptStatus::Applied && PendingDoor.approach)
	{
		PendingDoor.walking = true;
		PendingDoor.command = 0;
		PendingDoor.lastGrid = -1;
		return;
	}
	PendingDoor = {};
}

// Stock's hand over items farther away (11.23; Handle UI.cpp): the mouse
// resting on a pool the merc can walk to switches the move cursor to the hand
// (FullEngineCoopClientItemHover); the hand click walks him there and he picks
// the top item up on arrival (FullEngineCoopClientItemWalk).
FullEngineCoopClientItemHover ItemHover;
FullEngineCoopClientItemWalk ItemWalk;

// The tile a click at x, y means when it is about loot, for the cursor, the
// hover and every click alike: a drawn loot marker first, then the crate,
// locker or table with items under the mouse, else the ground tile.
std::int32_t LootTileMeant(const FullEngineCoopClientControllerView& view,
	const FullEngineCoopClientPresentationClick& click, std::int32_t x, std::int32_t y) noexcept
{
	if (click.kind != FullEngineCoopClientPresentationClickKind::WorldGrid || view.snapshot == nullptr ||
		!ViewOnMercLevel(view.snapshot)) return -1;
	if (click.hasLoot && Controller.nearbyLootHitCurrent(view, click.loot)) return click.loot.grid;
	const auto* const owner = view.inventoryFor(Controller.selectedActor());
	const std::int32_t columns = view.snapshot->dimensions().columns;
	if (columns <= 0 || click.grid < 0) return click.grid;
	// Furniture reaches over the tiles behind it, three at most.
	constexpr std::int32_t Reach = 3;
	std::int32_t meant = click.grid, nearest = (Reach + 1) * (Reach + 1) * 2;
	const auto consider = [&](std::int32_t grid) noexcept {
		const std::int32_t rows = grid / columns - click.grid / columns;
		const std::int32_t cols = grid % columns - click.grid % columns;
		const std::int32_t distance = rows * rows + cols * cols;
		if (rows < -Reach || rows > Reach || cols < -Reach || cols > Reach || distance >= nearest ||
			!FullEngineCoopClientFurniturePictureAt(grid, x, y)) return;
		nearest = distance;
		meant = grid;
	};
	if (owner != nullptr)
		for (const auto& marker : owner->nearbyLoot)
			if (marker.level == 0 && (marker.height != 0 || marker.inContainer)) consider(marker.grid);
	// Stock's mouse finds doors and furniture on the ground only.
	for (const TacticalDoorSnapshot& door : view.snapshot->doors())
		if (door.furniture() && FullEngineCoopClientPresentationViewLevel() == 0) consider(door.baseGrid);
	return meant;
}

// The door, crate or switch that a point at x, y means, or -1: a crate or switch is `loot`, a
// door the front one whose picture is there, wherever it stands (LogMouseOverInteractiveTile).
// As in stock an open door is only for the hand cursor, so that a click walks through it, and
// so is every door without the option that snaps the cursor to them (RefineLogicOnStruct).
std::int32_t DoorTileMeant(const FullEngineCoopClientControllerView& view,
	std::int32_t loot, std::int32_t x, std::int32_t y, bool hand) noexcept
{
	if (view.snapshot == nullptr || !ViewOnMercLevel(view.snapshot)) return -1;
	const TacticalDoorSnapshot* const furniture = loot >= 0 ? view.snapshot->findDoor(loot) : nullptr;
	if (furniture != nullptr && furniture->furniture()) return loot;
	if (FullEngineCoopClientPresentationViewLevel() != 0) return -1;
	std::int32_t meant = -1, front = -1;
	for (const TacticalDoorSnapshot& door : view.snapshot->doors())
	{
		if (door.furniture() || (!hand && (door.open || gGameSettings.fOptions[TOPTION_SNAP_CURSOR_TO_DOOR] == FALSE))) continue;
		const std::int32_t bottom = FullEngineCoopClientDoorPictureAt(door.baseGrid, x, y);
		if (bottom <= front) continue;
		front = bottom;
		meant = door.baseGrid;
	}
	return meant;
}

// The same for the mouse; -1 off the map view or over a soldier.
std::int32_t LootTileUnderMouse(const FullEngineCoopClientControllerView& view) noexcept
{
	const std::int32_t x = static_cast<std::int32_t>(gusMouseXPos), y = static_cast<std::int32_t>(gusMouseYPos);
	FullEngineCoopClientPresentationClick under;
	if (ActorUnderMouse() || !ResolveFullEngineCoopClientPresentationClick(x, y, under)) return -1;
	return LootTileMeant(view, under, x, y);
}

// The tile under a blue flag a click at x, y means: the flag's picture reaches
// over the tiles behind it, as furniture does. -1 without one.
std::int32_t MineTileMeant(const FullEngineCoopClientPresentationView& presentation,
	const FullEngineCoopClientPresentationClick& click, std::int32_t x, std::int32_t y) noexcept
{
	if (click.kind != FullEngineCoopClientPresentationClickKind::WorldGrid || presentation.snapshot == nullptr ||
		presentation.mineFlags == nullptr || !ViewOnMercLevel(presentation.snapshot) ||
		FullEngineCoopClientPresentationViewLevel() != 0) return -1;
	const std::int32_t columns = presentation.snapshot->dimensions().columns;
	if (columns <= 0 || click.grid < 0) return -1;
	constexpr std::int32_t Reach = 3;
	const std::int32_t column = click.grid % columns, row = click.grid / columns;
	std::int32_t meant = -1, nearest = (Reach + 1) * (Reach + 1) * 2;
	for (std::size_t index = 0; index < presentation.mineFlags->count; ++index)
	{
		const auto& flag = presentation.mineFlags->flags[index];
		const std::int32_t rows = flag.row - row, cols = flag.column - column;
		const std::int32_t distance = rows * rows + cols * cols, grid = flag.row * columns + flag.column;
		if (rows < -Reach || rows > Reach || cols < -Reach || cols > Reach || distance >= nearest ||
			(distance != 0 && !FullEngineCoopClientFurniturePictureAt(grid, x, y))) continue;
		nearest = distance;
		meant = grid;
	}
	return meant;
}

std::int32_t MineTileUnderMouse(const FullEngineCoopClientPresentationView& presentation) noexcept
{
	const std::int32_t x = static_cast<std::int32_t>(gusMouseXPos), y = static_cast<std::int32_t>(gusMouseYPos);
	FullEngineCoopClientPresentationClick under;
	if (ActorUnderMouse() || !ResolveFullEngineCoopClientPresentationClick(x, y, under)) return -1;
	return MineTileMeant(presentation, under, x, y);
}

// The pool farther away the mouse means; -1 for none.
std::int32_t PoolUnderMouse(const FullEngineCoopClientControllerView& view) noexcept
{
	const std::int32_t grid = LootTileUnderMouse(view);
	return Controller.itemsNearby(view, grid) ? grid : -1;
}

// An escorted person takes nothing: stock says so and does nothing else
// (Turn Based Input.cpp, HandleMoveModeInteractiveClick).
bool EscortedPersonRefusesLoot() noexcept
{
	if (!Escorted(Controller.selectedActor())) return false;
	ScreenFeedback(TacticalStr[EPC_CANNOT_DO_THAT], nullptr);
	return true;
}


// The hand mode needs the move cursor: nothing open, no other cursor up.
void RefreshItemHover(const FullEngineCoopClientPresentationView& presentation,
	const FullEngineCoopClientControllerView& view) noexcept
{
	const bool moveCursor = !Controller.inventoryOpen() && Controller.actionCursor() == ActionCursor::None &&
		!Controller.targetingAttack() && !Controller.throwTargeting() && !Controller.useTargeting() &&
		!LookCursorUp() && !TalkCursorUp() &&
		!Controller.enteringDestination() && !Controller.selectingDoor() && !Controller.selectingFirstAid() &&
		!Controller.aidTargeting();
	const std::int32_t pool = moveCursor ? PoolUnderMouse(view) : -1;
	(void)ItemHover.update(presentation.state.worldGeneration, pool,
		FullEngineCoopClientMessageClock(), Controller.itemsOnFurniture(view, pool));
}

// The hand click on a pool farther away: the walk there, an ordinary move in
// the merc's mode (stock's hand click needs no turn-based confirm), with the
// pickup waiting for his arrival.
void WalkToItems(const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view, std::int32_t pool) noexcept
{
	const TacticalEntityId walker = Controller.selectedActor();
	const TacticalActorSnapshot* const merc =
		presentation.snapshot != nullptr ? presentation.snapshot->find(walker) : nullptr;
	if (merc == nullptr || SayWhyNoOrder(view, true)) return;
	bool validMode = false;
	const std::uint16_t movementMode = MovementModeFor(*merc, validMode);
	if (validMode && Submit(Controller.moveToGrid(view, pool, movementMode), view))
	{
		ItemWalk.arm(presentation.state.worldGeneration, walker, pool, view.outstandingCommandId);
		LootWalkCommand = view.outstandingCommandId;
	}
}

// The hand click on a flagged mine: from beside it the box comes up, else the
// merc walks there first and it comes up on arrival (RefreshMineWalk).
FullEngineCoopClientItemWalk MineWalk;

void WalkToMine(const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view, std::int32_t mine) noexcept
{
	const TacticalEntityId walker = Controller.selectedActor();
	const TacticalActorSnapshot* const merc =
		presentation.snapshot != nullptr ? presentation.snapshot->find(walker) : nullptr;
	if (merc == nullptr) return;
	bool validMode = false;
	const std::uint16_t movementMode = MovementModeFor(*merc, validMode);
	if (validMode && Submit(Controller.moveToGrid(view, mine, movementMode), view))
	{
		MineWalk.arm(presentation.state.worldGeneration, walker, mine, view.outstandingCommandId);
		LootWalkCommand = view.outstandingCommandId;
	}
}

void ClickMine(const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view, std::int32_t mine) noexcept
{
	if (EscortedPersonRefusesLoot()) return;
	if (Controller.flaggedMineInReach(view, mine)) AskAboutMine(mine);
	else WalkToMine(presentation, view, mine);
}

// Once the merc who walked has stood still beside the mine, stock's box; any
// other box ends the wait.
void RefreshMineWalk(const FullEngineCoopClientPresentationView& presentation,
	const FullEngineCoopClientControllerView& view) noexcept
{
	if (!MineWalk.armed()) return;
	if (TacticalBoxShown())
	{
		MineWalk.disarm();
		return;
	}
	using Answer = FullEngineCoopClientItemWalk::Answer;
	using Status = CoopSession::CoopTacticalIntentReceiptStatus;
	FullEngineCoopClientItemWalk::Seen seen;
	seen.world = presentation.state.worldGeneration;
	seen.selected = Controller.selectedActor();
	seen.outstanding = view.outstandingCommandId;
	if (!MineWalk.walking() && presentation.hasLastReceipt &&
		presentation.lastReceipt.commandId == MineWalk.command())
	{
		const Status status = presentation.lastReceipt.status;
		seen.move = status == Status::Queued ? Answer::Queued
			: status == Status::Applied ? Answer::Applied : Answer::Refused;
	}
	const TacticalActorSnapshot* const merc =
		presentation.snapshot != nullptr ? presentation.snapshot->find(seen.selected) : nullptr;
	seen.mercPresent = merc != nullptr && merc->active && merc->inSector && merc->life > 0;
	seen.mercGrid = merc != nullptr ? merc->grid : -1;
	seen.goalReached = seen.mercPresent && Controller.flaggedMineInReach(view, MineWalk.grid());
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	if (!MineWalk.update(seen, now)) return;
	AskAboutMine(MineWalk.grid());
	MineWalk.sent(true, now);
}

// Stock's click with ammunition on the robot from afar: the authority walks the
// merc beside it, and the click goes again there, once, with the magazine out of the
// same pocket.
FullEngineCoopClientItemWalk RobotWalk;
struct RobotLoad
{
	CoopSession::ReloadRobotTacticalIntent order{};
	CoopSession::CoopInventorySlotSummary pocket{};
};
RobotLoad RobotLoading;

void LoadRobot(const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view, TacticalEntityId robot) noexcept
{
	const TacticalEntityId loader = Controller.selectedActor();
	const TacticalActorSnapshot* const target = view.snapshot != nullptr ? view.snapshot->find(robot) : nullptr;
	const auto* const inventory = view.inventoryFor(loader);
	RobotLoad load;
	if (inventory != nullptr && Controller.inventorySourceSlot() < inventory->slots.size())
		load.pocket = inventory->slots[Controller.inventorySourceSlot()];
	const FullEngineCoopClientIntentRequest order = Controller.reloadRobot(view, robot);
	if (const auto* const reload = std::get_if<CoopSession::ReloadRobotTacticalIntent>(&order.payload))
		load.order = *reload;
	const bool beside = Controller.firstAidAdjacent(view, robot);
	if (!Submit(order, view) || beside || target == nullptr) return;
	RobotLoading = load;
	RobotWalk.arm(presentation.state.worldGeneration, loader, target->grid, view.outstandingCommandId);
}

void RefreshRobotWalk(const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view) noexcept
{
	if (!RobotWalk.armed()) return;
	using Answer = FullEngineCoopClientItemWalk::Answer;
	using Status = CoopSession::CoopTacticalIntentReceiptStatus;
	FullEngineCoopClientItemWalk::Seen seen;
	seen.world = presentation.state.worldGeneration;
	seen.selected = Controller.selectedActor();
	seen.outstanding = view.outstandingCommandId;
	if (!RobotWalk.walking() && presentation.hasLastReceipt &&
		presentation.lastReceipt.commandId == RobotWalk.command())
	{
		const Status status = presentation.lastReceipt.status;
		seen.move = status == Status::Queued ? Answer::Queued
			: status == Status::Applied ? Answer::Applied : Answer::Refused;
	}
	const TacticalActorSnapshot* const merc =
		presentation.snapshot != nullptr ? presentation.snapshot->find(seen.selected) : nullptr;
	seen.mercPresent = merc != nullptr && merc->active && merc->inSector && merc->life > 0;
	seen.mercGrid = merc != nullptr ? merc->grid : -1;
	// Stock's tiles for first aid beside a person are those beside the robot too.
	seen.goalReached = seen.mercPresent && Controller.firstAidAdjacent(view, RobotLoading.order.target) &&
		Controller.mercSettled(view);
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	if (!RobotWalk.update(seen, now)) return;
	const bool sent = SubmitOnArrival(Controller.reloadRobotAgain(view, RobotLoading.order, RobotLoading.pocket), view);
	RobotWalk.sent(sent, now);
	if (!sent && !RobotWalk.armed()) (void)SayWhyNoOrder(view);
}

// Once the merc who walked has stood still on the pool for a moment, stock's
// hand click there picks the top item up (11.16), once.
void RefreshItemWalk(const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view) noexcept
{
	if (!ItemWalk.armed()) return;
	using Answer = FullEngineCoopClientItemWalk::Answer;
	using Status = CoopSession::CoopTacticalIntentReceiptStatus;
	FullEngineCoopClientItemWalk::Seen seen;
	seen.world = presentation.state.worldGeneration;
	seen.selected = Controller.selectedActor();
	seen.outstanding = view.outstandingCommandId;
	if (!ItemWalk.walking() && presentation.hasLastReceipt &&
		presentation.lastReceipt.commandId == ItemWalk.command())
	{
		const Status status = presentation.lastReceipt.status;
		seen.move = status == Status::Queued ? Answer::Queued
			: status == Status::Applied ? Answer::Applied : Answer::Refused;
	}
	const TacticalActorSnapshot* const merc =
		presentation.snapshot != nullptr ? presentation.snapshot->find(seen.selected) : nullptr;
	seen.mercPresent = merc != nullptr && merc->active && merc->inSector && merc->life > 0;
	seen.mercGrid = merc != nullptr ? merc->grid : -1;
	seen.goalReached = seen.mercPresent && Controller.itemsAtFeet(view, ItemWalk.grid());
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	if (!ItemWalk.update(seen, now)) return;
	// An item with a known booby trap asks first (TacticalBox::Trap); of a pile
	// stock's menu asks which things.
	const bool sent = TakeFromPile(view, ItemWalk.grid(), true);
	ItemWalk.sent(sent, now);
	if (!sent && !ItemWalk.armed()) (void)SayWhyNoOrder(view);
}

// Once the medic who walked has stood still beside the patient for a moment,
// its walk finished and both settled, the aid click goes again, now as the aid
// itself, once.
void RefreshAidWalk(const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view) noexcept
{
	if (!AidWalk.armed()) return;
	using Answer = FullEngineCoopClientAidWalk::Answer;
	using Status = CoopSession::CoopTacticalIntentReceiptStatus;
	FullEngineCoopClientAidWalk::Seen seen;
	seen.world = presentation.state.worldGeneration;
	seen.selected = Controller.selectedActor();
	seen.outstanding = view.outstandingCommandId;
	if (!AidWalk.walking() && presentation.hasLastReceipt &&
		presentation.lastReceipt.commandId == AidWalk.command())
	{
		const Status status = presentation.lastReceipt.status;
		seen.walk = status == Status::Queued ? Answer::Queued
			: status == Status::Applied ? Answer::Applied : Answer::Refused;
	}
	const TacticalActorSnapshot* const medic =
		presentation.snapshot != nullptr ? presentation.snapshot->find(seen.selected) : nullptr;
	const TacticalActorSnapshot* const patient =
		presentation.snapshot != nullptr ? presentation.snapshot->find(AidWalk.patient()) : nullptr;
	seen.medicPresent = medic != nullptr && medic->active && medic->inSector && medic->life > 0;
	seen.medicGrid = medic != nullptr ? medic->grid : -1;
	seen.patientInNeed = medic != nullptr && patient != nullptr && patient->active && patient->inSector &&
		patient->life > 0 && patient->level == medic->level &&
		FullEngineCoopClientFirstAidPatientInNeed(patient->life, patient->maximumLife, patient->bleeding);
	seen.treating = medic != nullptr && medic->medicalService.providing;
	seen.besidePatient = seen.medicPresent && Controller.firstAidAdjacent(view, AidWalk.patient());
	seen.settled = seen.medicPresent && Controller.firstAidPosesSettled(view, AidWalk.patient());
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	if (!AidWalk.update(seen, now)) return;
	const bool sent = SubmitOnArrival(Controller.beginFirstAid(view, AidWalk.patient()), view);
	AidWalk.sent(sent, now);
	if (!sent && !AidWalk.armed()) (void)SayWhyNoOrder(view);
}

// Stock's OK on the exit menu for an exit tile the merc does not stand on
// walks the squad there first (JumpIntoAdjacentSector, then
// AllMercsWalkedToExitGrid; 11.26). Here the selected merc walks onto the
// tile the menu opened for, and once the merc has stood still on an exit
// tile the exit is taken for the merc's squad, once; the same wait as the hand's walk
// (FullEngineCoopClientItemWalk). Any box, the menu again included, ends it.
FullEngineCoopClientItemWalk ExitWalk;

// The exit for the selected merc's squad without the menu: the menu's OK
// already answered.
bool TakeExitForSquad() noexcept
{
	using ExitKey = FullEngineCoopClientReturnToMapInput::Key;
	HandleReturnToMapInput(ExitKey::ArmExit, KEY_DOWN);
	HandleReturnToMapInput(ExitKey::ArmExit, KEY_UP);
	if (!ReturnToMapInput.exitArmed()) return false;
	const bool sent = HandleReturnToMapInput(ExitKey::Confirm, KEY_DOWN);
	HandleReturnToMapInput(ExitKey::Confirm, KEY_UP);
	if (ReturnToMapInput.exitArmed())
	{
		HandleReturnToMapInput(ExitKey::Cancel, KEY_DOWN);
		HandleReturnToMapInput(ExitKey::Cancel, KEY_UP);
	}
	return sent;
}

void RefreshExitWalk(const FullEngineCoopClientPresentationView& presentation) noexcept
{
	if (!ExitWalk.armed()) return;
	if (TacticalBoxShown())
	{
		ExitWalk.disarm();
		return;
	}
	using Answer = FullEngineCoopClientItemWalk::Answer;
	using Status = CoopSession::CoopTacticalIntentReceiptStatus;
	FullEngineCoopClientItemWalk::Seen seen;
	seen.world = presentation.state.worldGeneration;
	seen.selected = Controller.selectedActor();
	seen.outstanding = presentation.outstandingCommandId;
	if (!ExitWalk.walking() && presentation.hasLastReceipt &&
		presentation.lastReceipt.commandId == ExitWalk.command())
	{
		const Status status = presentation.lastReceipt.status;
		seen.move = status == Status::Queued ? Answer::Queued
			: status == Status::Applied ? Answer::Applied : Answer::Refused;
	}
	const TacticalActorSnapshot* const merc =
		presentation.snapshot != nullptr ? presentation.snapshot->find(seen.selected) : nullptr;
	seen.mercPresent = merc != nullptr && merc->active && merc->inSector && merc->life > 0;
	seen.mercGrid = merc != nullptr ? merc->grid : -1;
	seen.goalReached = seen.mercPresent && seen.mercGrid == ExitWalk.grid() && ExitGridAt(presentation, seen.mercGrid);
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	if (ExitWalk.update(seen, now)) ExitWalk.sent(TakeExitForSquad(), now);
}

// The menu's OK (Enter) or Cancel (Esc). OK on an exit tile the selected merc
// does not stand on walks the merc there first, on stock's exit-walk route
// (11.26b: any other route stops before an exit tile); any other answer goes
// to the input as its own key.
void AnswerExitMenu(bool ok, const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view) noexcept
{
	using ExitKey = FullEngineCoopClientReturnToMapInput::Key;
	TacticalBoxPressed = -1;
	const TacticalEntityId walker = Controller.selectedActor();
	const TacticalActorSnapshot* const merc =
		presentation.snapshot != nullptr ? presentation.snapshot->find(walker) : nullptr;
	const bool walk = ok && ReturnToMapInput.exitArmed() && ExitMenuTile >= 0 && merc != nullptr &&
		!ExitGridAt(presentation, merc->grid);
	const std::int32_t tile = ExitMenuTile;
	if (walk) CoopClientSectorExit().walk();
	HandleReturnToMapInput(ok && !walk ? ExitKey::Confirm : ExitKey::Cancel, KEY_DOWN);
	HandleReturnToMapInput(ok && !walk ? ExitKey::Confirm : ExitKey::Cancel, KEY_UP);
	if (ok && !walk && CoopClientSectorExit().stage() == FullEngineCoopClientSectorExit::Stage::Menu)
		ScreenFeedback(L"That is not possible right now.", nullptr);
	if (!walk || SayWhyNoOrder(view, true)) return;
	bool validMode = false;
	const std::uint16_t movementMode = MovementModeFor(*merc, validMode);
	if (validMode && Submit(Controller.walkToExitGrid(view, tile, movementMode), view))
		ExitWalk.arm(presentation.state.worldGeneration, walker, tile, view.outstandingCommandId);
}

FullEngineCoopClientCursorInput CurrentCursorInput() noexcept;

// Stock's way to the map from a loaded sector (m and the panel's Map button): this
// player's screen alone changes. As in stock, not with something on the item cursor or
// while somebody talks; also not while a question stands in the sector.
bool OpenMapView() noexcept
{
	auto& runtime = GetFullEngineCoopClientRuntime();
	CoopSession::CoopCampaignStatus status;
	CoopSession::CoopConversation conversation;
	FullEngineCoopClientPresentationView presentation;
	bool leader = false;
	if (MapView.open() || !GetFullEngineCoopClientPresentationReadiness().ready() ||
		!runtime.presentationView(presentation) || presentation.snapshot == nullptr ||
		!runtime.campaignStatus(status, leader) || runtime.selfRetirementPending() || runtime.retired() ||
		(runtime.conversation(conversation) && conversation.conversation) || CurrentCursorInput().heldItem != 0) return false;
	const TacticalSectorSnapshot& sector = presentation.snapshot->sector();
	if (!sector.loaded || sector.x < 1 || sector.x > 16 || sector.y < 1 || sector.y > 16 || sector.z < 0 ||
		!MapView.show(status, presentation.state.worldGeneration, {static_cast<std::uint8_t>(sector.x),
			static_cast<std::uint8_t>(sector.y), static_cast<std::uint8_t>(sector.z)})) return false;
	ReturnToMapInput.reset();
	HandOverInput.reset();
	TacticalNotice = nullptr;
	// Stock leaves no box of the panel open behind the map.
	CloseCoopClientItemBox();
	// Stock takes its team or merc panel down before another screen comes; the sector puts it
	// up again. Its faces would go on blinking over the map.
	CloseCoopClientStockPanels();
	return true;
}

// Back in the sector, whose world is drawn anew.
void CloseMapView() noexcept
{
	MapView.hide();
	SetRenderFlags(RENDER_FLAG_FULL);
}

// Every frame: the view ends with its sector, and when the sector needs this player,
// for a question, a conversation, an interrupt of their own merc, or an enemy who offers
// terms: what they say stands over them, and the map does not draw them.
void SynchronizeMapView(const FullEngineCoopClientPresentationView* presentation) noexcept
{
	if (!MapView.open()) return;
	auto& runtime = GetFullEngineCoopClientRuntime();
	CoopSession::CoopCampaignStatus status;
	CoopSession::CoopConversation conversation;
	bool leader = false;
	const bool observed = runtime.campaignStatus(status, leader);
	MapView.synchronize(observed ? &status : nullptr, presentation != nullptr ? presentation->state.worldGeneration : 0);
	bool wanted = Controller.interruptFocusDue();
	wanted = wanted || (observed && status.surrenderOffer != 0);
	if (presentation != nullptr && runtime.conversation(conversation) && conversation.conversation)
		for (std::size_t index = 0; index < presentation->assignedActorCount && index < presentation->assignedActors.size(); ++index)
			wanted = wanted || presentation->assignedActors[index] == conversation.merc;
	if (wanted || CoopClientTrades() || !MapView.open()) CloseMapView();
}

// Every frame in the loaded sector: the server's answer opens the menu or is told, and
// the map opens once the mercs are out, where stock would show it.
void ServeSectorExit(const FullEngineCoopClientPresentationView& presentation) noexcept
{
	using ExitKey = FullEngineCoopClientReturnToMapInput::Key;
	using Stage = FullEngineCoopClientSectorExit::Stage;
	FullEngineCoopClientSectorExit& exit = CoopClientSectorExit();
	try { SayNoSectorExit(exit.refused()); }
	catch (...) {}
	const CoopSession::CoopSectorExitOrder& wish = exit.wish();
	if (presentation.snapshot == nullptr || wish.world != presentation.state.worldGeneration)
	{
		exit.reset();
		return;
	}
	const bool chosen = wish.merc == Controller.selectedActor() && !MapView.open();
	const auto menuStands = [] { return ReturnToMapInput.exitArmed() || ReturnToMapInput.edgeArmed(); };
	switch (exit.stage())
	{
		case Stage::Answered:
			if (chosen && wish.way == CoopSession::CoopSectorExitWay::Grid)
			{
				HandleReturnToMapInput(ExitKey::ArmExit, KEY_DOWN);
				HandleReturnToMapInput(ExitKey::ArmExit, KEY_UP);
				if (ReturnToMapInput.exitArmed()) ExitMenuTile = wish.tile;
				ExitConfirmArrows = false;
			}
			else if (chosen)
			{
				const FullEngineCoopClientSectorExit::Place edge = exit.place();
				HandleReturnToMapInput(ExitKey::ArmEdge, KEY_DOWN, edge.x, edge.y, edge.edge);
				HandleReturnToMapInput(ExitKey::ArmEdge, KEY_UP, edge.x, edge.y, edge.edge);
				ExitMenuTile = -1;
			}
			if (chosen && menuStands()) exit.open();
			else exit.reset();
			break;
		case Stage::Menu:
			// The question went stale, or the merc is not the chosen one any more.
			if (chosen && menuStands()) break;
			if (menuStands())
			{
				HandleReturnToMapInput(ExitKey::Cancel, KEY_DOWN);
				HandleReturnToMapInput(ExitKey::Cancel, KEY_UP);
			}
			exit.reset();
			break;
		case Stage::Walking:
			if (!ExitWalk.armed()) exit.reset();
			break;
		default:
			break;
	}
	const auto here = [&](TacticalEntityId actor) {
		const TacticalActorSnapshot* const merc = presentation.snapshot->find(actor);
		return merc != nullptr && merc->active && merc->inSector && merc->life > 0;
	};
	bool any = false;
	for (std::size_t index = 0; index < presentation.assignedActorCount && index < presentation.assignedActors.size(); ++index)
		any = any || here(presentation.assignedActors[index]);
	if (exit.goesToMap(!here(wish.merc), any, FullEngineCoopClientMessageClock())) (void)OpenMapView();
}

// A left-click while the door menu is open: a row acts (Cancel closes it),
// and a click off the menu closes it, as stock's popup does.
void HandleDoorMenuClick(FullEngineCoopClientControllerView& view, std::int32_t x, std::int32_t y) noexcept
{
	FullEngineCoopClientDoorMenuGeometry geometry;
	std::uint8_t action = FullEngineCoopClientDoorMenuCancel;
	bool inside = false;
	const FullEngineCoopClientDoorMenuView menu = CurrentDoorMenu();
	// Beside the buttons stock's menu closes, on its own rim too (DoorMenuBackregionCallback).
	if (!BuildFullEngineCoopClientDoorMenuGeometry(menu, geometry) ||
		!HitTestFullEngineCoopClientDoorMenu(geometry, x, y, action, inside))
	{
		Controller.cancelDoorSelection();
		return;
	}
	// Stock's greyed button does nothing; the menu stays (11.22).
	for (std::size_t row = 0; row < FullEngineCoopClientDoorMenuRows; ++row)
		if (FullEngineCoopClientDoorMenuActions[row] == action && menu.disabled[row]) return;
	if (action == FullEngineCoopClientDoorMenuCancel) Controller.cancelDoorSelection();
	else (void)Submit(Controller.submitDoorAction(view, action), view);
}

// Stock's right button held over the battle opens a menu (Turn Based Input.cpp,
// QueryTBRightButton): the assignment menu over one of the team's mercs, else the menu of
// ways to move and act; let go sooner it is a click. The left button held on the selected
// merc and drawn up or down shows arrows and changes the stance, or climbs.
CoopBattleMenu::RightButton RightHold;
CoopBattleMenu::StanceDrag StanceArrows;
bool HandleMapAssignInput(FullEngineCoopClientRuntime& runtime, const InputAtom& event) noexcept;
bool OpenSectorAssign(TacticalEntityId merc) noexcept;
bool OpenWorkingMercAssign(const FullEngineCoopClientControllerView& view) noexcept;
void RenderSectorAssign() noexcept;
void CloseMapAssign() noexcept;

bool OverViewport(std::int32_t x, std::int32_t y) noexcept
{
	return x >= gsVIEWPORT_START_X && x < gsVIEWPORT_END_X && y >= gsVIEWPORT_WINDOW_START_Y && y < gsVIEWPORT_WINDOW_END_Y;
}

bool VehicleBody(const TacticalActorSnapshot& actor) noexcept
{
	return actor.presentation.bodyType >= HUMVEE && actor.presentation.bodyType < TOTALBODYTYPES;
}

// One of the team's mercs, awake and no vehicle, under the mouse.
const TacticalActorSnapshot* TeamMercUnderMouse(const FullEngineCoopClientControllerView& view) noexcept
{
	TacticalEntityId hovered;
	if (view.snapshot == nullptr || !HoveredActor(hovered) || !hovered.valid()) return nullptr;
	const TacticalActorSnapshot* const merc = view.snapshot->find(hovered);
	return merc != nullptr && merc->team == OUR_TEAM && merc->life >= OKLIFE && !VehicleBody(*merc) ? merc : nullptr;
}

// The overhead map and the boxes of the map, of skills and of militia hold the mouse themselves.
bool OtherBoxOverBattle() noexcept
{
	return CoopClientOverheadMapOpen() || CoopClientSkillBoxUp() || CoopClientItemMenuUp() || CoopClientMilitiaMenuUp() || CoopClientMilitiaPicksTile() ||
		CoopClientGamePaused() || CoopClientMapBoxShown() || CoopClientVehicleBoxShown() || CoopClientSeatMenuOpen();
}

void CloseBattleMenus() noexcept
{
	CloseCoopClientActionMenu();
	if (SectorAssign) CloseMapAssign();
	StanceArrows.cancel();
	RightHold.reset();
}

// Every frame, before its clicks: the held button's menu, and menus whose merc is gone.
void RefreshBattleMenus(const FullEngineCoopClientPresentationView& presentation,
	const FullEngineCoopClientControllerView& view) noexcept
{
	CoopSession::CoopConversation conversation;
	if (TacticalBoxShown() || presentation.snapshot == nullptr || OtherBoxOverBattle() ||
		(GetFullEngineCoopClientRuntime().conversation(conversation) && conversation.conversation))
	{
		// The assignment menu's own box asks and tells while the menu stands.
		CloseBattleMenus();
		return;
	}
	if (CoopClientActionMenuOpen() && (CoopClientActionMenuMerc() != Controller.selectedActor() || !Controller.ready(view)))
		CloseCoopClientActionMenu();
	if (StanceArrows.active())
	{
		const TacticalActorSnapshot* const merc = presentation.snapshot->find(Controller.selectedActor());
		if (merc == nullptr || Controller.actionCursor() != ActionCursor::None || !Controller.ready(view)) StanceArrows.cancel();
		else StanceArrows.move(static_cast<std::int32_t>(gusMouseYPos));
	}
	if (view.outstandingCommandId != 0 || !RightHold.held(FullEngineCoopClientMessageClock())) return;
	// Stock's menus do not open over a shot or a walk that waits for its second click.
	if (!BattleMenuOpen() && !Controller.attackLocked() && !Controller.moveArmed(view))
	{
		const TacticalActorSnapshot* const merc = TeamMercUnderMouse(view);
		if (merc != nullptr && OpenSectorAssign(merc->id)) return;
		if (Controller.actionsEnabled(view) && OpenCoopClientActionMenu(Controller.selectedActor(),
				static_cast<std::int32_t>(gusMouseXPos), static_cast<std::int32_t>(gusMouseYPos)))
			return;
	}
	RightHold.refuse();
}

// Stock's A_CHANGE_TO_MOVE: whatever cursor was up goes.
void BackToMoving() noexcept
{
	LookCursor = TalkCursor = HandCursor = false;
	Controller.cancelActionCursor();
}

// A button of the action menu (Handle UI.cpp, UIHandleMovementMenu): each is an order or
// a cursor that is there without the menu too.
void PickBattleMenuEntry(CoopBattleMenu::Entry entry, const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view) noexcept
{
	using Entry = CoopBattleMenu::Entry;
	using Stance = CoopSession::TacticalIntentStance;
	const TacticalActorSnapshot* const merc =
		presentation.snapshot != nullptr ? presentation.snapshot->find(Controller.selectedActor()) : nullptr;
	if (merc == nullptr) return;
	const auto raise = [&](bool& cursor, TacticalEntityId& owner) noexcept {
		Controller.cancelActionCursor();
		LookCursor = TalkCursor = HandCursor = false;
		cursor = true;
		owner = merc->id;
	};
	switch (entry)
	{
		case Entry::Look: raise(LookCursor, LookCursorActor); return;
		case Entry::Hand: raise(HandCursor, HandCursorActor); return;
		case Entry::Talk: raise(TalkCursor, TalkCursorActor); return;
		case Entry::Action:
		{
			LookCursor = TalkCursor = HandCursor = false;
			const ActionCursor cursor = ActionCursorForSelected(presentation);
			if (cursor == ActionCursor::None) ScreenFeedback(L"That item has no use like this in co-op yet.", nullptr);
			else (void)Controller.beginActionCursor(view, cursor);
			return;
		}
		case Entry::Run:
		case Entry::Walk:
			if (Controller.running() != (entry == Entry::Run)) Controller.toggleRunning();
			if (merc->stance != TacticalStance::Standing) (void)Submit(Controller.stance(view, Stance::Standing), view);
			break;
		case Entry::Sneak:
			if (merc->stance != TacticalStance::Crouched) (void)Submit(Controller.stance(view, Stance::Crouched), view);
			break;
		case Entry::Crawl:
			if (merc->stance != TacticalStance::Prone) (void)Submit(Controller.stance(view, Stance::Prone), view);
			break;
		case Entry::Count: return;
	}
	BackToMoving();
}

// What the two buttons mean to stock's menus over the battle; false: somebody else's event.
bool HandleBattleMenuInput(const InputAtom& event, const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view) noexcept
{
	const std::int32_t x = static_cast<std::int32_t>(_EvMouseX(&event)), y = static_cast<std::int32_t>(_EvMouseY(&event));
	// Letting go of the button that opened a menu is no click.
	if (event.usEvent == RIGHT_BUTTON_UP && !RightHold.release()) return true;
	if (SectorAssign) return HandleMapAssignInput(GetFullEngineCoopClientRuntime(), event);
	if (CoopClientActionMenuOpen())
	{
		if (event.usEvent == KEY_UP) return false;
		const TacticalActorSnapshot* const merc =
			presentation.snapshot != nullptr ? presentation.snapshot->find(CoopClientActionMenuMerc()) : nullptr;
		const CoopClientActionPick pick = HandleCoopClientActionMenuInput(event,
			merc != nullptr ? CoopClientHandUse(merc->loadout.primaryHand.item) : CoopBattleMenu::HandUse::None);
		if (pick.picked) PickBattleMenuEntry(pick.entry, presentation, view);
		else if (pick.moves) BackToMoving();
		return true;
	}
	if (Controller.selectingDoor())
	{
		// The menu acts when the button is let go (HandleDoorMenuClick).
		if (event.usEvent != LEFT_BUTTON_DOWN && event.usEvent != LEFT_BUTTON_UP) return false;
		if (event.usEvent == LEFT_BUTTON_DOWN) PressCoopClientDoorMenu(CurrentDoorMenu(), x, y);
		else ReleaseCoopClientDoorMenu();
		return false;
	}
	if (Controller.enteringDestination() || Controller.selectingFirstAid() || Controller.transferringInventory() ||
		Controller.inventorySourceSlot() != FullEngineCoopClientInventoryNoSlot || OtherBoxOverBattle())
		return false;
	// With the left button down too it is a group's order (CoopClientSquadOrders.h).
	if (event.usEvent == RIGHT_BUTTON_DOWN && OverViewport(x, y) && !StanceArrows.active() && !_LeftButtonDown &&
		(event.usKeyState & (ALT_DOWN | CTRL_DOWN | SHIFT_DOWN)) == 0)
	{
		RightHold.press(FullEngineCoopClientMessageClock());
		return false;
	}
	if (event.usEvent == LEFT_BUTTON_DOWN && OverViewport(x, y) && Controller.actionCursor() == ActionCursor::None &&
		!UiMessageUp() && !Controller.moveArmed(view) && !LookCursorUp() && !TalkCursorUp() && !HandCursorUp())
	{
		const TacticalActorSnapshot* const merc = TeamMercUnderMouse(view);
		if (merc == nullptr || merc->id != Controller.selectedActor() || !Controller.actionsEnabled(view)) return false;
		using Drag = CoopBattleMenu::StanceDrag;
		const CoopSession::CoopBattleMenuMerc* const climbs = CoopClientBattleMenuMerc(merc->id);
		StanceArrows.begin(y, merc->stance == TacticalStance::Prone ? Drag::Prone :
			merc->stance == TacticalStance::Crouched ? Drag::Crouched : Drag::Standing,
			climbs != nullptr && climbs->climbUp, climbs != nullptr && climbs->climbDown);
		return false;
	}
	if (event.usEvent == LEFT_BUTTON_UP && StanceArrows.active())
	{
		StanceArrows.move(y);
		const CoopBattleMenu::StanceDrag::Order order = StanceArrows.release();
		if (order.climb != 0) (void)Submit(Controller.traverse(view, false), view);
		else if (order.stance)
			(void)Submit(Controller.stance(view, order.height == CoopBattleMenu::StanceDrag::Prone
				? CoopSession::TacticalIntentStance::Prone : order.height == CoopBattleMenu::StanceDrag::Crouched
				? CoopSession::TacticalIntentStance::Crouched : CoopSession::TacticalIntentStance::Standing), view);
		// Pulled too little it changes nothing, and is no click on whatever the mouse is over now.
		return true;
	}
	return false;
}

// Stock's tooltips of the right-button menu (Interface.cpp, PopupMovementMenu).
const wchar_t* BattleMenuHelp(CoopBattleMenu::Entry entry, CoopBattleMenu::HandUse hand) noexcept
{
	using Entry = CoopBattleMenu::Entry;
	using Hand = CoopBattleMenu::HandUse;
	switch (entry)
	{
		case Entry::Walk: return pTacticalPopupButtonStrings[WALK_ICON];
		case Entry::Sneak: return pTacticalPopupButtonStrings[SNEAK_ICON];
		case Entry::Run: return pTacticalPopupButtonStrings[RUN_ICON];
		case Entry::Crawl: return pTacticalPopupButtonStrings[CRAWL_ICON];
		case Entry::Look: return TacticalStr[LOOK_CURSOR_POPUPTEXT];
		case Entry::Talk: return pTacticalPopupButtonStrings[TALK_ICON];
		case Entry::Hand: return pTacticalPopupButtonStrings[HAND_ICON];
		case Entry::Action:
			return TacticalStr[hand == Hand::Punch ? USE_HANDTOHAND_POPUPTEXT : hand == Hand::Gun ? USE_FIREARM_POPUPTEXT :
				hand == Hand::Blade ? USE_BLADE_POPUPTEXT : hand == Hand::Explosive ? USE_EXPLOSIVE_POPUPTEXT :
				hand == Hand::Medkit ? USE_MEDKIT_POPUPTEXT : NOT_APPLICABLE_POPUPTEXT];
		case Entry::Count: break;
	}
	return pTacticalPopupButtonStrings[CANCEL_ICON];
}

// Stock's arrows beside the selected merc under the mouse, who can be drawn up or down
// there: standing still, or out of points in a turn (Handle UI.cpp, UIHandleMOnTerrain).
bool ArrowsBeside(const FullEngineCoopClientPresentationView& presentation, const TacticalActorSnapshot& merc) noexcept
{
	static TacticalEntityId who{};
	static std::int32_t x = 0, y = 0;
	static std::uint64_t since = 0;
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	if (merc.id != who || merc.presentation.worldXQ8 != x || merc.presentation.worldYQ8 != y)
	{
		who = merc.id;
		x = merc.presentation.worldXQ8;
		y = merc.presentation.worldYQ8;
		since = now;
	}
	constexpr std::uint64_t StandsStillMs = 250;
	return now - since >= StandsStillMs || (TurnBasedCombat(presentation) && merc.actionPoints <= 0);
}

void RenderBattleMenus() noexcept
{
	CoopClientBattleMenusView menus;
	FullEngineCoopClientPresentationView presentation;
	const bool shown = GetFullEngineCoopClientPresentationReadiness().ready() &&
		GetFullEngineCoopClientRuntime().presentationView(presentation) && presentation.snapshot != nullptr;
	const TacticalActorSnapshot* const merc = shown ? presentation.snapshot->find(Controller.selectedActor()) : nullptr;
	if (!shown) CloseBattleMenus();
	// With all their mercs at work a player commands nobody, and the assignment menu is
	// the only way to call one back: that one stays.
	else if (merc == nullptr)
	{
		CloseCoopClientActionMenu();
		StanceArrows.cancel();
	}
	if (merc != nullptr)
	{
		menus.hand = CoopClientHandUse(merc->loadout.primaryHand.item);
		for (std::size_t button = 0; button < menus.actionHelp.size(); ++button)
			menus.actionHelp[button] = BattleMenuHelp(CoopBattleMenu::ActionButtons[button], menus.hand);
		menus.door = CurrentDoorMenu();
	}
	TacticalEntityId hovered;
	if (merc != nullptr && !BattleMenuOpen() && !menus.door.open && !TacticalBoxShown() && !OtherBoxOverBattle() && HoveredActor(hovered))
	{
		FullEngineCoopClientActorScreenBox body;
		std::array<std::uint16_t, TacticalActorDisplayNameCodeUnits> name{};
		if (StanceArrows.active()) menus.arrows = StanceArrows.arrows();
		else if (hovered == merc->id && merc->life >= OKLIFE && !VehicleBody(*merc) &&
			Controller.actionCursor() == ActionCursor::None && !LookCursorUp() && !TalkCursorUp() && !HandCursorUp() &&
			!Controller.selectingFirstAid() && !Controller.enteringDestination() &&
			Controller.inventorySourceSlot() == FullEngineCoopClientInventoryNoSlot && ArrowsBeside(presentation, *merc))
			menus.arrows = CoopBattleMenu::UpBeside | CoopBattleMenu::DownBeside;
		if (menus.arrows != 0 && ProjectFullEngineCoopClientPresentationActor(merc->id, body, name))
		{
			menus.footX = body.footX;
			menus.footY = body.footY;
		}
		else menus.arrows = 0;
		if (_KeyDown(ALT) && hovered.valid() &&
			gGameSettings.fOptions[TOPTION_ALLOW_SOLDIER_TOOLTIPS] != FALSE)
		{
			menus.looker = merc->id;
			menus.person = hovered;
		}
	}
	RenderCoopClientBattleMenus(menus);
	RenderSectorAssign();
}

// Stock's mouse scrolling (renderworld.cpp, ScrollWorld; 10.4): the mouse
// resting on a screen edge scrolls the view that way after stock's start
// wait, until the view stands at the map's limit, where stock's exit arrows
// take over (1.3). Each edge of a corner scrolls on its own, so a view at one
// limit still slides along it. Stock ignores it with Alt or Ctrl down, under
// its popups (gfIgnoreScrolling: the door menu, the talk panel) and when
// DISABLE_MOUSE_SCROLLING is set.
FullEngineCoopClientEdgeScroll MouseEdgeScroll;

void RefreshMouseEdgeScroll(const FullEngineCoopClientPresentationView& presentation) noexcept
{
	CoopSession::CoopConversation conversation;
	const bool blocked = iDisableMouseScrolling != 0 || _KeyDown(ALT) || _KeyDown(CTRL) ||
		!GetFullEngineCoopClientPresentationReadiness().ready() || Controller.selectingDoor() || TacticalBoxShown() ||
		CoopClientOverheadMapOpen() || CoopClientSkillBoxUp() || CoopClientItemMenuUp() || BattleMenuOpen() || StanceArrows.active() || CoopClientBandUp() ||
		(GetFullEngineCoopClientRuntime().conversation(conversation) && conversation.conversation);
	const unsigned edges = MouseEdgeScroll.update(FullEngineCoopClientMouseEdges(gusMouseXPos, gusMouseYPos,
		static_cast<std::int32_t>(SCREEN_WIDTH), static_cast<std::int32_t>(SCREEN_HEIGHT)), blocked,
		FullEngineCoopClientEdgeScroll::Clock::now());
	// Screen up is world (-1,-1), down (1,1), left (1,-1), right (-1,1).
	struct Step { unsigned edge; int deltaRow, deltaColumn; };
	static constexpr Step Steps[] = {
		{FullEngineCoopClientScreenEdgeUp, -1, -1}, {FullEngineCoopClientScreenEdgeDown, 1, 1},
		{FullEngineCoopClientScreenEdgeLeft, 1, -1}, {FullEngineCoopClientScreenEdgeRight, -1, 1}};
	const std::uint64_t generation = presentation.state.worldGeneration;
	for (const Step& step : Steps)
		if ((edges & step.edge) != 0 &&
			!FullEngineCoopClientPresentationCameraAtEdge(generation, step.deltaRow, step.deltaColumn))
			(void)ScrollFullEngineCoopClientPresentationCamera(generation, step.deltaRow, step.deltaColumn);
}

// Stock's words in the bar at the top of the screen (TeamTurns.cpp, AddTopMessage). The
// interrupt of a teammate's merc names who may act, as stock's message line does.
const wchar_t* StockTurnWords(CoopClientTurnBar bar, std::uint8_t team)
{
	FullEngineCoopClientPresentationView presentation;
	const TacticalWorldSnapshot* const snapshot =
		GetFullEngineCoopClientRuntime().presentationView(presentation) ? presentation.snapshot : nullptr;
	switch (bar)
	{
		case CoopClientTurnBar::Players: return TeamTurnString[OUR_TEAM];
		case CoopClientTurnBar::Interrupt: return Message[STR_INTERRUPT];
		case CoopClientTurnBar::TeamInterrupt:
		{
			static std::array<wchar_t, 96> text;
			std::size_t out = 0;
			const auto say = [&out](wchar_t unit) { if (out + 1 < text.size()) text[out++] = unit; };
			for (const wchar_t* at = Message[STR_INTERRUPT_FOR]; *at != L'\0'; ++at) say(*at);
			bool first = true;
			if (snapshot != nullptr)
				for (const TacticalActorSnapshot& actor : snapshot->actors())
				{
					if (!actor.interruptActionEligible || actor.team != OUR_TEAM) continue;
					if (!first) { say(L','); say(L' '); }
					first = false;
					for (const std::uint16_t unit : actor.presentation.displayNameUtf16)
					{
						if (unit == 0) break;
						say(static_cast<wchar_t>(unit));
					}
				}
			text[out] = L'\0';
			return text.data();
		}
		case CoopClientTurnBar::Others:
			if (team == CREATURE_TEAM && snapshot != nullptr)
				for (const TacticalActorSnapshot& actor : snapshot->actors())
					if (actor.team == CREATURE_TEAM && actor.active && actor.inSector &&
						actor.presentation.bodyType == BLOODCAT)
						return Message[STR_BLOODCATS_TURN];
			return TeamTurnString[team <= CIV_TEAM ? team : ENEMY_TEAM];
		default: return nullptr;
	}
}

// What there is to say about an item that was not given or taken goes to the message
// lines: stock's panel has no place for words.
void TellPanelNotice(bool again) noexcept
{
	static const char* told = "";
	const char* const notice = Controller.inventoryShown() ? Controller.inventoryNotice() : "";
	if (!again && std::strcmp(notice, told) == 0) return;
	told = notice;
	if (!CoopClientMercPanelShown() || *notice == '\0') return;
	std::array<wchar_t, 128> text{};
	for (std::size_t index = 0; index + 1 < text.size() && notice[index] != '\0'; ++index)
		text[index] = static_cast<wchar_t>(static_cast<unsigned char>(notice[index]));
	ScreenFeedback(text.data(), nullptr);
}

// What the player asked for in stock's item box and what opens from it (CoopClientItemBox.h).
void ServeItemBox(const FullEngineCoopClientPresentationView& presentation, FullEngineCoopClientControllerView& view) noexcept
{
	using Wish = CoopClientItemBoxWish::Kind;
	CoopClientItemBoxWish wish;
	while (TakeCoopClientItemBoxWish(wish))
	{
		if (wish.merc != Controller.selectedActor())
		{
			// A click into a teammate's stack puts the held thing there; what is theirs stays.
			if ((wish.kind == Wish::Lift || wish.kind == Wish::Place) && wish.merc == Controller.inventoryDisplayActor() &&
				!SayWhyNoOrder(view)) MergeCoopClientHeldItem(ItemView(presentation, view), wish.slot, false);
			continue;
		}
		switch (wish.kind)
		{
			case Wish::None: break;
			case Wish::Order:
				if (Submit(Controller.itemBoxOrder(view, wish.order, wish.arrives, wish.arriving), view) && !wish.words.empty())
					ScreenFeedback(wish.words.c_str(), nullptr);
				break;
			case Wish::TakeMoney:
				(void)Submit(Controller.takeMoney(view, wish.slot == NoItemBoxSlot ? CoopSession::TakeMoneyFromAccount
					: std::uint16_t{wish.slot}, wish.amount), view);
				break;
			case Wish::Lift:
				if (!SayWhyNoOrder(view))
					(void)Controller.holdItem(view, wish.slot, wish.object == AnyItemBoxObject ? 0 : 1, wish.object);
				break;
			case Wish::Place:
				// Its question about one thing of the two was answered with no, or there was none.
				if (wish.slot == Controller.inventorySourceSlot()) Controller.letGoOfHeldItem();
				else if (!SayWhyNoOrder(view)) MergeCoopClientHeldItem(ItemView(presentation, view), wish.slot, false);
				break;
			case Wish::Tell: ScreenFeedback(wish.words.c_str(), nullptr); break;
		}
	}
}

// Stock's keys for the thing in the merc's hand, and k for the key ring.
bool HandleItemBoxKey(const InputAtom& event, const FullEngineCoopClientControllerView& view) noexcept
{
	if (event.usEvent != KEY_DOWN || (event.usKeyState & (ALT_DOWN | CTRL_DOWN)) != 0 || TacticalBoxShown() || BattleMenuOpen() ||
		OtherBoxOverBattle() || Controller.enteringDestination() || Controller.selectingDoor()) return false;
	CoopClientHandChange change;
	switch (event.usParam)
	{
		case 'O': change = CoopClientHandChange::Scope; break;
		case 'P': change = CoopClientHandChange::Stock; break;
		case 'L': change = CoopClientHandChange::Light; break;
		case 'Y': change = CoopClientHandChange::Laser; break;
		case 'T': change = CoopClientHandChange::Item; break;
		case 'k':
			if (!CoopClientMercPanelShown()) return false;
			if (!CoopClientItemBoxOpen()) (void)OpenCoopClientKeyRing(Controller.inventoryDisplayActor());
			return true;
		default: return false;
	}
	if (!SayWhyNoOrder(view)) ChangeCoopClientHandItem(Controller.selectedActor(), change);
	return true;
}

// A button of stock's panel does what the key for it does. True when the map took the
// place of the sector: what was pressed after that is not for the sector any more.
bool HandleStockPanelPress(const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view, const CoopClientPanelPress& press, bool shift) noexcept
{
	using Order = CoopClientPanelOrder;
	ServeItemBox(presentation, view);
	if (press.action == TacticalPanelAction::None) return false;
	const TacticalEntityId merc = Controller.selectedActor();
	const auto answer = DispatchCoopClientPanelPress(Controller, view, press);
	const bool talk = TalkCursorUp(), look = LookCursorUp(), hand = HandCursorUp();
	// The mouse is on the panel, and the panel holds back no order of its own button.
	PutMercPanelAside(false);
	switch (answer.order)
	{
		case Order::None: break;
		case Order::Request: (void)Submit(answer.request, view); break;
		case Order::EndTurn: EndTurnOrInterrupt(view); break;
		case Order::Map: return OpenMapView();
		case Order::Options:
			(void)OpenCoopClientPage(CoopClientPage::Options, true);
			break;
		case Order::Pause: AskCoopClientPause(); break;
		// One of the three cursors is up at a time; its own button puts it away.
		case Order::Look:
		case Order::Talk:
		case Order::Hand:
			LookCursor = answer.order == Order::Look && !look;
			TalkCursor = answer.order == Order::Talk && !talk;
			HandCursor = answer.order == Order::Hand && !hand;
			LookCursorActor = TalkCursorActor = HandCursorActor = merc;
			if (Controller.actionCursor() != ActionCursor::None) Controller.cancelActionCursor();
			break;
		case Order::ViewLevel: (void)ToggleFullEngineCoopClientPresentationViewLevel(); break;
		case Order::Mute: (void)SendCoopClientMercMute(merc, !CoopClientMercMuted(merc)); break;
		case Order::SquadList: ToggleCoopClientSquadList(); break;
		case Order::Selected:
			HoldFullEngineCoopClientPresentationCamera(Controller.selectedActor());
			(void)ShowFullEngineCoopClientPresentationPerson(presentation.state.worldGeneration, Controller.selectedActor(), false);
			break;
		case Order::Picked: HoldFullEngineCoopClientPresentationCamera(Controller.selectedActor()); break;
		case Order::Pack:
		case Order::Zipper: PressCoopClientPack(ItemView(presentation, view), answer.order == Order::Zipper, shift); break;
	}
	return false;
}

CoopClientMercPickView MercPickView(const FullEngineCoopClientPresentationView& presentation) noexcept
{
	return {presentation.resynchronizing ? nullptr : presentation.snapshot, presentation.state.worldGeneration, Controller.selectedActor()};
}

void AttachMercPicks() noexcept
{
	CoopClientMercPickHands hands;
	hands.select = [](TacticalEntityId merc) {
		FullEngineCoopClientPresentationView shown;
		return GetFullEngineCoopClientRuntime().presentationView(shown) && Controller.selectActor(ControllerView(shown), merc);
	};
	hands.squadShown = [](std::int16_t squad) {
		std::array<wchar_t, 128> text{};
		// Stock's lines (Turn Based Input.cpp, Shift+Space).
		if (gGameExternalOptions.fUseXMLSquadNames && static_cast<std::size_t>(squad) <
			(std::min)(static_cast<std::size_t>(ON_DUTY), gSquadNameVector.size()))
			(void)sgp_swprintf(text.data(), text.size(), pMessageStrings[MSG_SQUAD_ACTIVE_STRING],
				gSquadNameVector[static_cast<std::size_t>(squad)].c_str());
		else (void)sgp_swprintf(text.data(), text.size(), pMessageStrings[MSG_SQUAD_ACTIVE], static_cast<int>(squad) + 1);
		(void)GetFullEngineCoopClientRuntime().addLocalMessage(FullEngineCoopClientLocalLine(text.data(), FONT_MCOLOR_LTYELLOW, MSG_INTERFACE));
	};
	hands.someoneElses = [](TacticalEntityId merc) {
		FullEngineCoopClientPresentationView shown;
		if (GetFullEngineCoopClientRuntime().presentationView(shown)) SayAnotherPlayersMerc(ControllerView(shown), merc);
	};
	AttachCoopClientMercPicks(hands);
}

// A click on a picture of stock's panel with nothing on the cursor; false when it was on
// none of them that is for this one.
bool HandleStockPanelClick(const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view, std::int32_t x, std::int32_t y, bool right, bool alt) noexcept
{
	CoopClientPanelPart part{};
	const TacticalEntityId merc = CoopClientStockPanelMercAt(x, y, part);
	if (!merc.valid() || !NothingOnTheCursor()) return false;
	if (!right && part == CoopClientPanelPart::Face && merc == GoesOnShown)
		if (const ShotPreviewKey way = GoesOnKey(presentation, x, y); way.valid())
		{
			GoesOnShown = {};
			(void)Submit(GoOnCoopClientMerc(Controller, view, way.targetGrid, way.aim), view);
			return true;
		}
	if (CoopClientMercPanelShown())
	{
		// Stock's SelectedMercButtonCallback: back to the team panel, or where the merc is.
		if (right) Controller.closeInventory();
		else (void)ClickCoopClientMerc(MercPickView(presentation), merc, part, alt);
		return true;
	}
	if (part == CoopClientPanelPart::Enemies && !right)
	{
		(void)ClickCoopClientMerc(MercPickView(presentation), merc, part, alt);
		return true;
	}
	if (part == CoopClientPanelPart::Face || part == CoopClientPanelPart::Enemies) return false;
	// A rider's second hand is stock's way out of the vehicle, and no hand to swap.
	if (part == CoopClientPanelPart::SecondHand && CoopClientRideOf(merc) != CoopClientRide::OnFoot)
	{
		const auto* const last = view.assignedActors + view.assignedActorCount;
		if (right) return true;
		if (std::find(view.assignedActors, last, merc) == last) SayAnotherPlayersMerc(view, merc);
		else (void)Submit(LeaveCoopClientVehicle(merc), view);
		return true;
	}
	if (right)
	{
		// Stock's TMClickFirstHandInvCallback: what is in one hand goes to the other, and
		// whoever is selected stays selected.
		const TacticalEntityId before = Controller.selectedActor();
		if (Controller.selectActor(view, merc))
		{
			const auto swap = SwapCoopClientHands(Controller, view);
			if (before != merc) (void)Controller.selectActor(view, before);
			(void)Submit(swap, view);
		}
		else SayAnotherPlayersMerc(view, merc);
	}
	// A hand is the way to the action cursor; the other one takes the slung weapon out.
	else if (part == CoopClientPanelPart::FirstHand)
	{
		if (Controller.actionCursor() == ActionCursor::None)
			(void)Controller.beginActionCursor(view, ActionCursorForSelected(presentation));
	}
	else if (view.inventoryFor(merc) == nullptr) SayAnotherPlayersMerc(view, merc);
	else SwapCoopClientSling(ItemView(presentation, view), merc);
	return true;
}

// What the group orders need to know of this screen (CoopClientSquadOrders.h).
CoopClientSquadView SquadView(const FullEngineCoopClientPresentationView& presentation,
	const FullEngineCoopClientControllerView& view) noexcept
{
	CoopClientSquadView squad;
	squad.snapshot = view.resynchronizing ? nullptr : view.snapshot;
	squad.own = view.assignedActors;
	squad.ownCount = view.assignedActorCount;
	squad.world = presentation.state.worldGeneration;
	squad.selected = Controller.selectedActor();
	squad.mayAct = Controller.actionsEnabled(view);
	squad.keys = squad.snapshot != nullptr && NothingOnTheCursor() && !Controller.enteringDestination() &&
		!Controller.selectingDoor() && !Controller.selectingFirstAid() && !TacticalBoxShown() && !AutoBandageRunning() &&
		!CoopClientOverheadMapOpen() && !CoopClientSkillBoxUp() && !CoopClientItemMenuUp() && !BattleMenuOpen();
	squad.look = LookCursorUp();
	squad.talk = TalkCursorUp();
	squad.moveMode = squad.keys && !squad.look && !squad.talk && !HandCursorUp() && Controller.actionCursor() == ActionCursor::None;
	squad.running = Controller.running();
	squad.turnBased = TurnBasedCombat(presentation);
	squad.formation = gGameSettings.fOptions[TOPTION_MERCENARY_FORMATIONS] != FALSE;
	return squad;
}

void AttachSquadOrders() noexcept
{
	CoopClientSquadWords words;
	words.pathBlocked = TacticalStr[NO_PATH_FOR_MERC];
	words.tooFewPoints = TacticalStr[NOT_ENOUGH_APS_STR];
	words.noSuchStance = TacticalStr[CANNOT_STANCE_CHANGE_STR];
	words.cannotMoveThere = TacticalStr[CANT_MOVE_THERE_STR];
	words.refusesToMove = gzLateLocalizedString[3];
	words.personRefuses = TacticalStr[REFUSE_EXCHANGE_PLACES];
	words.noPath = TacticalStr[NO_PATH];
	words.doesNotSee = gzLateLocalizedString[45];
	words.cannotSpeak = gzLateLocalizedString[21];
	words.squadSneaks = pMessageStrings[MSG_SQUAD_ON_STEALTHMODE];
	words.squadWalks = pMessageStrings[MSG_SQUAD_OFF_STEALTHMODE];
	words.noEnemies = New113Message[MSG113_RTM_NO_ENEMIES];
	words.sneakingOff = New113Message[MSG113_RTM_SNEAKING_OFF];
	words.militiaLines = pMilitiaControlMenuStrings;
	CoopClientSquadHands hands;
	hands.select = [](TacticalEntityId merc) {
		FullEngineCoopClientPresentationView shown;
		return GetFullEngineCoopClientRuntime().presentationView(shown) && Controller.selectActor(ControllerView(shown), merc);
	};
	hands.toggleRunning = [] { Controller.toggleRunning(); };
	hands.putCursorAway = [] { LookCursor = TalkCursor = false; };
	hands.turnGivenAway = &TurnGivenAway;
	hands.tell = [](const wchar_t* text) { ScreenFeedback(text, nullptr); };
	AttachCoopClientSquadOrders(words, hands);
}

// The grenade or bomb the mouse is about to place, for stock's display of the chance to
// hit (CalculateWeapondata): the one in the merc's hand, or the one in their launcher.
std::uint16_t ExplosiveAtMouse(const FullEngineCoopClientControllerView& view, const TacticalActorSnapshot& merc) noexcept
{
	const std::uint16_t hand = merc.loadout.primaryHand.item;
	if (hand == 0 || hand >= gMAXITEMS_READ) return 0;
	const auto cursor = Controller.actionCursor();
	const auto mode = static_cast<WeaponMode>(merc.weaponMode);
	const bool attached = mode == WM_ATTACHED_GL || mode == WM_ATTACHED_GL_BURST || mode == WM_ATTACHED_GL_AUTO;
	if (cursor == ActionCursor::Use || (cursor == ActionCursor::Throw && (Item[hand].usItemClass & IC_LAUNCHER) == 0))
		return (Item[hand].usItemClass & IC_EXPLOSV) != 0 ? hand : 0;
	if (cursor != ActionCursor::Throw && !(cursor == ActionCursor::Fire && attached)) return 0;
	const auto* const owner = view.inventoryFor(merc.id);
	if (owner == nullptr) return 0;
	const auto inHand = [&](auto&& wanted) noexcept -> std::uint16_t {
		for (const auto& one : owner->attachments)
			if (one.slot == HANDPOS && one.object == 0 && one.item < gMAXITEMS_READ && wanted(one.item)) return one.item;
		return 0;
	};
	const std::uint16_t launcher = attached
		? inHand([](std::uint16_t item) noexcept { return (Item[item].usItemClass & IC_LAUNCHER) != 0; }) : hand;
	return launcher == 0 ? 0 : inHand([launcher](std::uint16_t item) noexcept {
		return (Item[item].usItemClass & IC_EXPLOSV) != 0 && ValidLaunchable(item, launcher) != FALSE;
	});
}

// What the skills menu and the displays need to know of this screen (CoopClientSkills.h).
CoopClientSkillView SkillView(const FullEngineCoopClientPresentationView& presentation,
	const FullEngineCoopClientControllerView& view) noexcept
{
	CoopClientSkillView skill;
	skill.snapshot = view.resynchronizing ? nullptr : view.snapshot;
	skill.world = presentation.state.worldGeneration;
	skill.selected = Controller.selectedActor();
	skill.mayAct = Controller.actionsEnabled(view);
	skill.keys = skill.snapshot != nullptr && NothingOnTheCursor() && !Controller.enteringDestination() &&
		!Controller.selectingDoor() && !Controller.selectingFirstAid() && !TacticalBoxShown() && !AutoBandageRunning() &&
		!CoopClientOverheadMapOpen() && !CoopClientItemMenuUp() && !CoopClientMilitiaMenuUp() && !CoopClientMilitiaPicksTile() &&
		!BattleMenuOpen();
	if (Controller.targetingAttack() && !Controller.meleeTargeting()) skill.aim = Controller.attackAimTime();
	const TacticalActorSnapshot* const merc = skill.snapshot != nullptr ? skill.snapshot->find(skill.selected) : nullptr;
	if (const std::uint16_t explosive = merc != nullptr ? ExplosiveAtMouse(view, *merc) : 0; explosive != 0)
	{
		const EXPLOSIVETYPE& blast = Explosive[Item[explosive].ubClassIndex];
		skill.blastTile = GridUnderMouse();
		skill.explosion = blast.ubRadius;
		skill.splinters = blast.ubFragRange / 10; // ten to a tile
	}
	return skill;
}

// What the item cursor and stock's item keys need to know of it (CoopClientItemGestures.h).
CoopClientItemView ItemView(const FullEngineCoopClientPresentationView& presentation,
	const FullEngineCoopClientControllerView& view) noexcept
{
	CoopClientItemView item;
	item.snapshot = view.resynchronizing ? nullptr : view.snapshot;
	item.world = presentation.state.worldGeneration;
	item.selected = Controller.selectedActor();
	if (Controller.inventoryShown()) item.shown = Controller.inventoryDisplayActor();
	if (!Controller.pickingUpInventory())
	{
		item.heldSlot = Controller.inventorySourceSlot();
		item.heldCount = Controller.inventoryHeldCount();
		item.heldObject = Controller.inventoryHeldObject();
	}
	item.mayAct = Controller.actionsEnabled(view);
	item.keys = item.snapshot != nullptr && NothingOnTheCursor() && !Controller.enteringDestination() &&
		!Controller.selectingDoor() && !Controller.selectingFirstAid() && !TacticalBoxShown() && !AutoBandageRunning() &&
		!CoopClientOverheadMapOpen() && !CoopClientSkillBoxUp() && !CoopClientMilitiaMenuUp() && !CoopClientMilitiaPicksTile() &&
		!BattleMenuOpen();
	item.turnBased = TurnBasedCombat(presentation);
	item.level = static_cast<std::int8_t>(FullEngineCoopClientPresentationViewLevel());
	return item;
}

void AttachItemGestures() noexcept
{
	CoopClientItemHands hands;
	hands.tell = [](const wchar_t* text) { ScreenFeedback(text, nullptr); };
	hands.hold = [](const CoopClientItemHold& held) {
		FullEngineCoopClientPresentationView shown;
		if (!GetFullEngineCoopClientRuntime().presentationView(shown)) return false;
		const FullEngineCoopClientControllerView view = ControllerView(shown);
		// The records and the pockets come by two ways; both must tell the same.
		const auto* const owner = view.inventoryFor(held.merc);
		if (owner == nullptr || held.place >= owner->slots.size() || owner->slots[held.place].item != held.item ||
			owner->slots[held.place].count != held.there) return false;
		if (Controller.selectedActor() != held.merc && !Controller.selectActor(view, held.merc)) return false;
		if ((!Controller.inventoryShown() && !Controller.openInventory(view)) ||
			!Controller.holdItem(view, held.place, held.count, held.object, held.item)) return false;
		if (held.shown.valid() && held.shown != held.merc) (void)Controller.selectInventoryRecipient(view, held.shown);
		return true;
	};
	hands.letGo = [] { Controller.letGoOfHeldItem(); };
	hands.show = [](TacticalEntityId merc) {
		FullEngineCoopClientPresentationView shown;
		if (!GetFullEngineCoopClientRuntime().presentationView(shown)) return;
		const FullEngineCoopClientControllerView view = ControllerView(shown);
		if (Controller.selectActor(view, merc)) (void)Controller.openInventory(view);
	};
	hands.askMerge = [](std::uint16_t slot) {
		MergeAsked = slot;
		TacticalBoxPressed = -1;
	};
	hands.reloadSquad = [] {
		FullEngineCoopClientPresentationView shown;
		if (GetFullEngineCoopClientRuntime().presentationView(shown)) ReloadCoopClientSquad(SquadView(shown, ControllerView(shown)));
	};
	hands.whyNoOrder = [] {
		FullEngineCoopClientPresentationView shown;
		if (GetFullEngineCoopClientRuntime().presentationView(shown)) (void)SayWhyNoOrder(ControllerView(shown));
	};
	hands.escorted = [](TacticalEntityId person) { return Escorted(person); };
	hands.notYet = FullEngineCoopClientOrderRefusalWords(FullEngineCoopClientOrderRefusal::CatchingUp);
	hands.drop = pMessageStrings[MSG_DROP];
	hands.throwIt = pMessageStrings[MSG_THROW];
	hands.packOpen = NewInvMessage[NIV_ZIPPER_NO_MOVE];
	AttachCoopClientItemGestures(hands);
}

// Somebody stock's item cursor gives something to: a person with a name.
bool TakesGifts(const FullEngineCoopClientControllerView& view) noexcept
{
	const TacticalEntityId npc = TalkTargetUnderMouse(view);
	const TacticalActorSnapshot* const person = npc.valid() ? view.snapshot->find(npc) : nullptr;
	return person != nullptr && CoopClientHasName(*person);
}

// And what the use of the world around the merc needs (CoopClientWorldUse.h).
CoopClientUseView UseView(const FullEngineCoopClientPresentationView& presentation,
	const FullEngineCoopClientControllerView& view) noexcept
{
	const CoopClientSkillView skill = SkillView(presentation, view);
	return {skill.snapshot, skill.world, skill.selected, skill.mayAct, skill.keys};
}

FullEngineCoopClientPresentationMovePreview CurrentPointerPreview() noexcept;
std::int32_t ActingState(const TacticalActorSnapshot& merc, bool facing) noexcept;

// Whom stock's hand cursor goes for: an enemy on their feet, or a teammate who lets the merc.
const TacticalActorSnapshot* VictimUnderMouse(const FullEngineCoopClientControllerView& view) noexcept
{
	TacticalEntityId hovered;
	if (view.snapshot == nullptr || !HandCursorUp() || !HoveredActor(hovered) || !hovered.valid()) return nullptr;
	const TacticalActorSnapshot* const thief = view.snapshot->find(Controller.selectedActor());
	const TacticalActorSnapshot* const victim = view.snapshot->find(hovered);
	if (thief == nullptr || victim == nullptr || victim == thief || victim->level != thief->level) return nullptr;
	if (victim->hostileToPlayerTeam) return victim->life >= OKLIFE ? victim : nullptr;
	return victim->team == thief->team && PointerPreviewWanted.targetGrid == victim->grid &&
		PointerPreviewWanted.aim == static_cast<std::uint8_t>(CoopSession::CoopPointerAsk::Steal) &&
		CurrentPointerPreview().ready ? victim : nullptr;
}

// Stock's jump to the tile under the mouse (IsValidJumpLocation). The server says whether
// the merc can; until it has, and when they cannot, the click walks.
struct
{
	ShotPreviewKey asked;
	bool known = false, possible = false;
} JumpSpot;

void RefreshJumpSpot(const FullEngineCoopClientPresentationView& presentation,
	const FullEngineCoopClientControllerView& view) noexcept
{
	ShotPreviewKey key;
	const TacticalActorSnapshot* const merc = OnlyMoving(view) ? view.snapshot->find(Controller.selectedActor()) : nullptr;
	const std::int32_t grid = GridUnderMouse();
	const CoopClientJump meant = merc == nullptr ? CoopClientJump::None : CoopClientJumpMeant(*view.snapshot, *merc, grid,
		FullEngineCoopClientPresentationViewLevel(), _KeyDown(SHIFT) && _KeyDown(ALT));
	if (meant != CoopClientJump::None)
	{
		key.worldGeneration = presentation.state.worldGeneration;
		key.shooter = merc->id;
		key.aim = static_cast<std::uint8_t>(meant == CoopClientJump::Held ? CoopSession::CoopPointerAsk::JumpHeld
			: CoopSession::CoopPointerAsk::Jump);
		key.shooterPoints = merc->actionPoints;
		key.targetGrid = grid;
		key.targetState = ActingState(*merc, false);
		key.kind = CoopSession::CoopTacticalPreviewKind::Pointer;
	}
	if (!(key == JumpSpot.asked))
	{
		JumpSpot.asked = key;
		JumpSpot.known = JumpSpot.possible = false;
	}
	if (!JumpSpot.known) JumpSpot.known = PreviewAnswered(key, JumpSpot.possible);
}

bool JumpUnderMouse(const FullEngineCoopClientPresentationView& presentation,
	const FullEngineCoopClientControllerView& view) noexcept
{
	RefreshJumpSpot(presentation, view);
	return JumpSpot.known && JumpSpot.possible;
}

// Stock's Ctrl (GetPolledKeyboardInput): the hand cursor for as long as it is down.
void RefreshHandKey(const FullEngineCoopClientPresentationView& presentation,
	const FullEngineCoopClientControllerView& view) noexcept
{
	const bool down = _KeyDown(CTRL) != FALSE && SkillView(presentation, view).keys && !CoopClientSkillBoxUp() &&
		!CoopClientMilitiaPicksTile() && Controller.selectedActor().valid();
	if (down)
	{
		Controller.cancelActionCursor();
		LookCursor = TalkCursor = false;
		HandCursor = HandCursorByKey = true;
		HandCursorActor = Controller.selectedActor();
	}
	else if (HandCursorByKey) HandCursor = HandCursorByKey = false;
}

// Stock's hand on somebody (HandleHandCursorClick): it goes for their pockets. False when
// the merc may not, and the click means what lies there.
bool RobPersonUnderMouse(const FullEngineCoopClientPresentationView& presentation,
	const FullEngineCoopClientControllerView& view) noexcept
{
	const TacticalActorSnapshot* const victim = VictimUnderMouse(view);
	if (victim == nullptr) return false;
	HandCursor = false;
	if (!OrderCoopClientSteal(UseView(presentation, view), victim->id)) (void)SayWhyNoOrder(view);
	return true;
}

// The item in the cursor on a robot: loaded or built in by the server (it has no pockets
// a player could open).
bool GiveRobotHeldItem(const FullEngineCoopClientPresentationView& presentation,
	const FullEngineCoopClientControllerView& view, TacticalEntityId person) noexcept
{
	const auto* const owner = view.inventoryFor(Controller.selectedActor());
	if (owner == nullptr) return false;
	for (const auto& item : owner->slots)
		if (item.slot == Controller.inventorySourceSlot())
			return GiveCoopClientRobot(SkillView(presentation, view), person, item.slot, item.item);
	return false;
}

void AttachSkills() noexcept
{
	CoopClientSkillHands hands;
	hands.tell = [](const wchar_t* text) { ScreenFeedback(text, nullptr); };
	hands.bandage = [] {
		using ReturnKey = FullEngineCoopClientReturnToMapInput::Key;
		HandOverInput.reset();
		HandleReturnToMapInput(ReturnKey::ArmBandage, KEY_DOWN);
		HandleReturnToMapInput(ReturnKey::ArmBandage, KEY_UP);
	};
	hands.robotAmmunition = [] {
		FullEngineCoopClientPresentationView presentation;
		if (GetFullEngineCoopClientRuntime().presentationView(presentation)) RobotNeedsOtherAmmunition(presentation);
	};
	hands.ok = pMessageStrings[MSG_OK];
	AttachCoopClientSkills(hands);
}

void AttachWorldUse() noexcept
{
	CoopClientUseWords words;
	words.yes = pMessageStrings[MSG_YES];
	words.no = pMessageStrings[MSG_NO];
	words.functions = TacticalStr[FUNCTION_SELECTION_STR];
	words.canteens = TacticalStr[FILL_CANTEEN_STR];
	words.takeOffClothes = TacticalStr[TAKE_OFF_CLOTHES_STR];
	words.takeOffDisguise = TacticalStr[TAKE_OFF_DISGUISE_STR];
	words.improveGear = TacticalStr[IMPROVEGEARBUTTON_STR];
	words.militiaDrop = TacticalStr[MILITIA_DROP_EQ_STR];
	words.militiaPickUp = TacticalStr[MILITIA_PICK_UP_EQ_STR];
	words.testDisguise = TacticalStr[SPY_SELFTEST_STR];
	words.unused = TacticalStr[UNUSED_STR];
	words.surrender = TacticalStr[PRISONER_OFFER_SURRENDER];
	words.demand = TacticalStr[PRISONER_DEMAND_SURRENDER_STR];
	words.giveUp = TacticalStr[PRISONER_OFFER_SURRENDER_STR];
	words.distract = TacticalStr[PRISONER_DISTRACT_STR];
	words.recruit = TacticalStr[PRISONER_RECRUIT_TURNCOAT_STR];
	words.talk = TacticalStr[PRISONER_TALK_STR];
	words.abandonFight = Message[STR_ABANDON_FIGHT];
	words.surgery = New113Message[MSG113_DO_WE_WANT_SURGERY];
	words.surgeryFirst = New113Message[MSG113_DO_WE_WANT_SURGERY_FIRST];
	words.surgeryBlood = New113Message[MSG113_DO_WE_WANT_SURGERY_BLOODBAG];
	words.surgeryBloodFirst = New113Message[MSG113_DO_WE_WANT_SURGERY_FIRST_BLOODBAG];
	words.withBlood = New113Message[MSG113_BLOODBAGOPTIONS_YESSTAR];
	words.withoutBlood = New113Message[MSG113_BLOODBAGOPTIONS_YES];
	words.noSurgery = New113Message[MSG113_BLOODBAGOPTIONS_NO];
	words.needsRest = gzLateLocalizedString[19];
	words.noNeed = TacticalStr[CANNOT_NO_NEED_FIRST_AID_STR];
	words.cannotTreat = TacticalStr[CANNOT_DO_FIRST_AID_STR];
	words.noMedicalSkill = pMessageStrings[MSG_MERC_HAS_NO_MEDSKILL];
	words.tooFewPoints = TacticalStr[NOT_ENOUGH_APS_STR];
	words.noPath = TacticalStr[NO_PATH];
	words.escorted = TacticalStr[EPC_CANNOT_DO_THAT];
	words.unavailable = TacticalStr[MERC_IS_UNAVAILABLE_STR];
	words.tile = pUpdateMapInfoText[19];
	CoopClientUseHands hands;
	hands.tell = [](const wchar_t* text) { ScreenFeedback(text, nullptr); };
	hands.recruit = [](TacticalEntityId merc, std::int32_t tile, std::uint8_t level) {
		FullEngineCoopClientPresentationView shown;
		if (GetFullEngineCoopClientRuntime().presentationView(shown) && Controller.selectActor(ControllerView(shown), merc))
			AskCoopClientRecruit(merc, tile, level);
	};
	AttachCoopClientWorldUse(words, hands);
}

// The keys that only change the picture (CoopClientTacticalKeys.h): the lines for off and on.
void AttachTacticalKeys() noexcept
{
	CoopClientKeyWords words;
	words.noEnemies = TacticalStr[NO_ENEMIES_IN_SIGHT_STR];
	words.treeTops[0] = TacticalStr[REMOVING_TREETOPS_STR];
	words.treeTops[1] = TacticalStr[SHOWING_TREETOPS_STR];
	words.tooltips[0] = pMessageStrings[MSG_SOLDIER_TOOLTIPS_OFF];
	words.tooltips[1] = pMessageStrings[MSG_SOLDIER_TOOLTIPS_ON];
	words.tracking[0] = pMessageStrings[MSG_TRACKING_MODE_OFF];
	words.tracking[1] = pMessageStrings[MSG_TRACKING_MODE_ON];
	words.formation[0] = pMessageStrings[MSG_FORMATIONS_OFF];
	words.formation[1] = pMessageStrings[MSG_FORMATIONS_ON];
	words.wireFrames[0] = pMessageStrings[MSG_WIREFRAMES_REMOVED];
	words.wireFrames[1] = pMessageStrings[MSG_WIREFRAMES_ADDED];
	words.raisedCursor[0] = pMessageStrings[MSG_3DCURSOR_OFF];
	words.raisedCursor[1] = pMessageStrings[MSG_3DCURSOR_ON];
	words.mercLights[0] = pMessageStrings[MSG_MERC_CASTS_LIGHT_OFF];
	words.mercLights[1] = pMessageStrings[MSG_MERC_CASTS_LIGHT_ON];
	AttachCoopClientTacticalKeys(words, [](const wchar_t* text) { ScreenFeedback(text, nullptr); });
}

// Stock's words for the questions of its item box.
void AttachItemBox() noexcept
{
	CoopClientItemBoxWords words;
	words.permanent = Message[STR_PERMANENT_ATTACHMENT];
	words.merge = Message[STR_MERGE_ITEMS];
	words.wholeStack = gzTransformationMessage[5];
	words.disarm = TacticalStr[DISARM_BOOBYTRAP_PROMPT];
	words.tooMuchMoney = gzMoneyWithdrawMessageText[MONEY_TEXT_WITHDRAW_MORE_THEN_MAXIMUM];
	words.moneyWithHeld = New113Message[MSG113_UNABLETOSPLITMONEY];
	words.yes = pMessageStrings[MSG_YES];
	words.no = pMessageStrings[MSG_NO];
	words.ok = pMessageStrings[MSG_OK];
	words.bomb = HandItemQuestionText;
	AttachCoopClientItemBox(words);
}

// And for the inventories on the map.
void AttachMapInventory() noexcept
{
	CoopClientMapInventoryWords words;
	words.notReachable = gzLateLocalizedString[38];
	words.notThatMerc = pMapInventoryErrorString[1];
	words.notThereToTake = pMapInventoryErrorString[2];
	words.notThereToDrop = pMapInventoryErrorString[5];
	words.battleTake = pMapInventoryErrorString[3];
	words.battleDrop = pMapInventoryErrorString[4];
	words.battleBox = New113HAMMessage[22];
	words.battleAttach = New113HAMMessage[23];
	words.battleMerge = New113HAMMessage[24];
	words.robotWeaponStays = szRobotText[0];
	words.robotAttachments = szRobotText[1];
	words.trash = pTrashItemText[1];
	words.sellAll = NewInvMessage[NIV_SELL_ALL];
	words.deleteAll = NewInvMessage[NIV_DELETE_ALL];
	words.boxOpen = gzLateLocalizedString[64];
	words.timeStands = gzLateLocalizedString[55];
	words.yes = pMessageStrings[MSG_YES];
	words.no = pMessageStrings[MSG_NO];
	words.gearName = szGearTemplateText[0];
	words.gearBattle = szGearTemplateText[1];
	words.gearElsewhere = szGearTemplateText[2];
	words.gearMore = pSkillMenuStrings[SKILLMENU_MORE];
	words.gearCancel = pSkillMenuStrings[SKILLMENU_CANCEL];
	AttachCoopClientMapInventory(words);
}

// Esc ends a spoken line when it has nothing else to end; Backspace always does,
// as in stock (Turn Based Input.cpp).
bool EscapeEndsALine() noexcept
{
	CoopSession::CoopConversation conversation;
	if (OpenConversation(conversation)) return true;
	return NothingOnTheCursor() && Controller.actionCursor() == ActionCursor::None &&
		!Controller.targetingAttack() && !Controller.throwTargeting() && !Controller.enteringDestination() &&
		!Controller.selectingDoor() && !Controller.selectingFirstAid() && !Controller.aidTargeting() &&
		!LookCursorUp() && !TalkCursorUp() && !HandCursorUp() && !BattleMenuOpen() && !AutoBandageRunning() && !HandOverInput.armed() &&
		!CoopClientOverheadMapOpen() && !CoopClientSkillBoxUp() && !CoopClientItemMenuUp() && !CoopClientMilitiaMenuUp() &&
		!RetirementConfirmation.pending();
}

// Stock's other mouse buttons over the map mean keys of the same screen
// (HandleMouseTBMButton, HandleMouseTBX1Button, HandleMouseTBX2Button).
void ReadOtherMouseButtons(InputAtom& event, const FullEngineCoopClientPresentationView& presentation,
	const FullEngineCoopClientControllerView& view) noexcept
{
	if ((event.usEvent != MIDDLE_BUTTON_UP && event.usEvent != X1_BUTTON_UP && event.usEvent != X2_BUTTON_UP) ||
		!OverViewport(static_cast<std::int32_t>(gusMouseXPos), static_cast<std::int32_t>(gusMouseYPos)) ||
		!SkillView(presentation, view).keys) return;
	const bool alt = _KeyDown(ALT) != FALSE, shift = _KeyDown(SHIFT) != FALSE;
	const auto means = [&event](UINT32 key, UINT16 state) {
		event.usEvent = KEY_DOWN;
		event.usParam = key;
		event.usKeyState = state;
	};
	if (event.usEvent == MIDDLE_BUTTON_UP) means(alt ? 'b' : 'l', 0);
	else if (event.usEvent == X1_BUTTON_UP) means(shift ? 'J' : alt ? 'j' : TAB, shift ? SHIFT_DOWN : 0);
	else means(alt ? 'r' : 'z', ALT_DOWN);
}

void HandleInput(const FullEngineCoopClientPresentationView& presentation,
	FullEngineCoopClientControllerView& view,
	bool retirementEligible, bool medicalModal) noexcept
{
	SynchronizeDeposit(view);
	ServeItemBox(presentation, view);
	SynchronizePickupMenu(view);
	InputAtom event;
	// This screen is the complete passive input consumer. Drain every queued
	// atom so an ignored mouse event can never pin keyboard commands behind it.
	while (DequeueEvent(&event))
	{
		ReadOtherMouseButtons(event, presentation, view);
		const bool release = event.usEvent == LEFT_BUTTON_UP || event.usEvent == RIGHT_BUTTON_UP;
		CoopClientPanelPress press;
		if (HandleCoopClientMapBoxInput(event))
		{
			RetirementConfirmation.cancel();
			// A button of the panel that was down when the box came is not down any more.
			if (release) (void)HandleCoopClientStockPanelsInput(event, press);
			continue;
		}
		if (HandleTacticalBoxInput(event, presentation, view))
		{
			RetirementConfirmation.cancel();
			// A button of the panel that was down when the question came is not down any more.
			if (release) (void)HandleCoopClientStockPanelsInput(event, press);
			continue;
		}
		if (HandleCoopClientItemBoxInput(event))
		{
			RetirementConfirmation.cancel();
			if (event.usEvent == KEY_UP) ReleaseTacticalBoxKey(event.usParam);
			if (release) (void)HandleCoopClientStockPanelsInput(event, press);
			ServeItemBox(presentation, view);
			continue;
		}
		if (HandleCoopClientSpeechInput(event, EscapeEndsALine()))
		{
			if (release) (void)HandleCoopClientStockPanelsInput(event, press);
			continue;
		}
		if (HandleTalkPanelInput(event, view))
		{
			RetirementConfirmation.cancel();
			if (release) (void)HandleCoopClientStockPanelsInput(event, press);
			continue;
		}
		if (FullEngineCoopClientIntentRequest seat; HandleCoopClientSeatMenu(event, seat))
		{
			RetirementConfirmation.cancel();
			if (seat) (void)Submit(seat, view);
			if (release) (void)HandleCoopClientStockPanelsInput(event, press);
			continue;
		}
		// The door menu and the held button's menu cover the panel's buttons, and stock
		// shuts them off under the overhead map and beside the boxes of skills and militia.
		const bool covered = Controller.selectingDoor() || BattleMenuOpen() || OtherBoxOverBattle();
		const bool panelButton = (release || !covered) && HandleCoopClientStockPanelsInput(event, press);
		if (panelButton && !covered)
		{
			RetirementConfirmation.cancel();
			if (HandleStockPanelPress(presentation, view, press, (event.usKeyState & SHIFT_DOWN) != 0)) return;
			continue;
		}
		PutMercPanelAside((release || event.usEvent == LEFT_BUTTON_DOWN || event.usEvent == RIGHT_BUTTON_DOWN ||
				event.usEvent == LEFT_BUTTON_REPEAT || event.usEvent == RIGHT_BUTTON_REPEAT) &&
			CoopClientStockPanelsAt(static_cast<std::int32_t>(_EvMouseX(&event)), static_cast<std::int32_t>(_EvMouseY(&event))));
		// Stock's radar and overhead map, and F12 for its message lines.
		if (HandleCoopClientRadarInput(event, presentation, Controller.selectingDoor() || BattleMenuOpen()))
		{
			// Stock goes back to the team panel when it opens the map.
			if (CoopClientOverheadMapOpen() && Controller.inventoryShown()) Controller.closeInventory();
			RetirementConfirmation.cancel();
			continue;
		}
		if (HandleBattleMenuInput(event, presentation, view))
		{
			RetirementConfirmation.cancel();
			continue;
		}
		const auto medical = RouteFullEngineCoopClientMedicalInput(Controller, view, event, medicalModal);
		medicalModal = medicalModal || Controller.selectingFirstAid();
		if (medical.consumed)
		{
			RetirementConfirmation.cancel();
			if (medical.request) (void)Submit(medical.request, view);
			continue;
		}
		if (HandleItemBoxKey(event, view))
		{
			RetirementConfirmation.cancel();
			ServeItemBox(presentation, view);
			continue;
		}
		// Stock's Shift+C is a display, so the skills come before the group's stances.
		// Its Shift+S sorts what lies about, and is no stance either.
		if (HandleCoopClientWorldUseInput(event, UseView(presentation, view)) ||
			HandleCoopClientTacticalKey(event, UseView(presentation, view), TurnBasedCombat(presentation) &&
				presentation.snapshot->turn().activeTeam == OUR_TEAM) ||
			HandleCoopClientSkillInput(event, SkillView(presentation, view)) ||
			HandleCoopClientItemInput(event, ItemView(presentation, view)) ||
			HandleCoopClientSquadInput(event, SquadView(presentation, view)) || HandleCoopClientSettingsKey(event))
		{
			RetirementConfirmation.cancel();
			continue;
		}
		const UINT32 key = event.usParam;
		// Stock Alt+X leaves the game; here it leaves the co-op session.
		const bool leaveKey = (key == 'x' || key == 'X') &&
			(event.usEvent == KEY_UP || (event.usKeyState & ALT_DOWN) != 0);
		if (event.usEvent == KEY_DOWN && Controller.actionCursor() != ActionCursor::None &&
			FullEngineCoopClientKeyWorksOverCursor(key, (event.usKeyState & ALT_DOWN) != 0))
			Controller.cancelActionCursor();
		// A cursor that came up only because the mouse is over an enemy holds no key back.
		const bool modal = (Controller.targetingAttack() && !Controller.actionCursorByHover()) ||
			Controller.enteringDestination() || Controller.selectingDoor() || Controller.inventoryOpen() || Controller.selectingFirstAid();
		if (modal) RetirementConfirmation.cancel();
		if (modal) ReturnToMapInput.reset();
		if (modal) HandOverInput.reset();
		// Stock's keys for its options, help, saves and chat. A merc's open panel holds them
		// back only while an item is in the hand.
		const bool onlyPanel = Controller.inventoryOpen() && !Controller.enteringDestination() && !Controller.selectingDoor() &&
			!Controller.selectingFirstAid() && !Controller.targetingAttack() && !Controller.transferringInventory() &&
			Controller.inventorySourceSlot() == FullEngineCoopClientInventoryNoSlot;
		if ((!modal || onlyPanel) && TakeCoopClientPageKey(event, true))
		{
			RetirementConfirmation.cancel();
			continue;
		}
		// Alt+J arms a hand-over; plain J and Shift+J climb or jump (stock keys).
		// A J release always reaches the hand-over input (a release never submits).
		const bool handOverKey = (key == 'j' || key == 'J') &&
			(event.usEvent == KEY_UP || (event.usKeyState & ALT_DOWN) != 0);
		if (event.usEvent == KEY_UP && (key == ENTER || key == ESC) && !HandOverInput.armed())
			HandleHandOverKey(key, event.usEvent);
		if (!modal && (event.usEvent == KEY_DOWN || event.usEvent == KEY_UP) &&
			(handOverKey || (HandOverInput.armed() && (key == ENTER || key == ESC))))
		{
			RetirementConfirmation.cancel();
			ReturnToMapInput.reset();
			HandleHandOverKey(key, event.usEvent);
			continue;
		}
		// Stock's m goes to the map (Turn Based Input.cpp), for this player alone;
		// its M (Shift) gathers items and is taken above (CoopClientItemGestures.h).
		if (key == 'm' && event.usEvent == KEY_DOWN && (event.usKeyState & (ALT_DOWN | CTRL_DOWN)) == 0)
		{
			RetirementConfirmation.cancel();
			if (OpenMapView()) return;
			continue;
		}
		// Stock's Alt+A (auto-bandage, 5.6) arms the shared order and Enter
		// answers stock's "Apply first aid automatically?"; while it runs, Esc
		// stops it (stock's Esc and Stop button). Every A and Esc release reaches
		// the input (a release never submits).
		using ReturnKey = FullEngineCoopClientReturnToMapInput::Key;
		const bool bandageLetter = BandageLetter(key); // only ever with Alt: stock binds no attach key
		if (event.usEvent == KEY_UP && bandageLetter) HandleReturnToMapInput(ReturnKey::ArmBandage, KEY_UP);
		if (event.usEvent == KEY_UP && key == ESC) HandleReturnToMapInput(ReturnKey::StopBandage, KEY_UP);
		const bool bandageKey = bandageLetter && (event.usKeyState & ALT_DOWN) != 0;
		if (!modal && event.usEvent == KEY_DOWN && (bandageKey || (key == ESC && AutoBandageRunning())))
		{
			RetirementConfirmation.cancel();
			HandOverInput.reset();
			if (bandageKey) RefuseAidBeforeTheSectorIsWon();
			HandleReturnToMapInput(bandageKey ? ReturnKey::ArmBandage : ReturnKey::StopBandage, KEY_DOWN);
			continue;
		}
		// Releases always reach the input, even after a confirmation disarmed
		// it; otherwise a later Enter would look like a held-key repeat. A
		// release never submits, so it is not consumed here.
		if (event.usEvent == KEY_UP && (key == ENTER || key == ESC) &&
			!ReturnToMapInput.armed() && !ReturnToMapInput.exitArmed() && !ReturnToMapInput.edgeArmed() &&
			!ReturnToMapInput.bandageArmed())
			HandleReturnToMapKey(key, event.usEvent);
		if (!modal && (event.usEvent == KEY_DOWN || event.usEvent == KEY_UP) &&
			(ReturnToMapInput.armed() || ReturnToMapInput.exitArmed() || ReturnToMapInput.edgeArmed() ||
				ReturnToMapInput.bandageArmed()) && (key == ENTER || key == ESC))
		{
			RetirementConfirmation.cancel();
			HandleReturnToMapKey(key, event.usEvent);
			continue;
		}
		if (leaveKey && !modal && retirementEligible)
		{
			if (event.usEvent == KEY_UP)
				RetirementConfirmation.releaseLeave(ScreenFrame);
			else if (event.usEvent == KEY_DOWN &&
				RetirementConfirmation.pressLeave(ScreenFrame) &&
				RequestSelfRetirement())
				retirementEligible = false;
			continue;
		}
		// A right-click puts the look, hand and talk cursors away (stock: back to moving), but
		// the merc's panel keeps its own right-clicks: with Ctrl, which is the hand cursor as
		// well, one opens the box of a stack.
		if (event.usEvent == RIGHT_BUTTON_UP && (LookCursorUp() || HandCursorUp() || TalkCursorUp()))
		{
			FullEngineCoopClientPresentationInventoryClick panelClick;
			if (!Controller.inventoryOpen() || !ResolveFullEngineCoopClientPresentationInventoryClick(
					static_cast<std::int32_t>(_EvMouseX(&event)), static_cast<std::int32_t>(_EvMouseY(&event)), panelClick) ||
				!panelClick.consumed)
			{
				LookCursor = HandCursor = TalkCursor = false;
				continue;
			}
		}
		// Stock's Shift+right-click on a gun in the merc's panel with nothing
		// held unloads it (Interface Panels.cpp, SMInvClickCallback:
		// EmptyWeaponMagazine; 11.18). The authority checks the rest.
		if (event.usEvent == RIGHT_BUTTON_UP && Controller.inventoryOpen() && (event.usKeyState & SHIFT_DOWN) != 0)
		{
			RetirementConfirmation.cancel();
			FullEngineCoopClientPresentationInventoryClick gunClick;
			const auto* owner = view.inventoryFor(Controller.selectedActor());
			if (owner != nullptr && Controller.inventorySourceSlot() == FullEngineCoopClientInventoryNoSlot &&
				!Controller.transferringInventory() &&
				ResolveFullEngineCoopClientPresentationInventoryClick(static_cast<std::int32_t>(_EvMouseX(&event)),
					static_cast<std::int32_t>(_EvMouseY(&event)), gunClick) &&
				gunClick.consumed && gunClick.slot != FullEngineCoopClientInventoryNoSlot)
			{
				std::uint16_t item = 0;
				for (const auto& summary : owner->slots)
					if (summary.slot == gunClick.slot) item = summary.item;
				if (CoopClientPocketGunLoaded(Controller.selectedActor(), static_cast<std::uint8_t>(gunClick.slot)))
				{
					if (FullEngineCoopClientItemIsGun(item) && !SayItemStays(view, gunClick.slot))
						(void)Submit(Controller.unloadInventoryGun(view, gunClick.slot), view);
					continue;
				}
			}
		}
		if (event.usEvent == RIGHT_BUTTON_UP)
		{
			RetirementConfirmation.cancel();
			// Stock's right-click on a pocket: a stack opens its popup, anything else (and with
			// Ctrl a stack too) stock's item box.
			FullEngineCoopClientPresentationInventoryClick pocket;
			if (Controller.inventoryOpen() &&
				ResolveFullEngineCoopClientPresentationInventoryClick(static_cast<std::int32_t>(_EvMouseX(&event)),
					static_cast<std::int32_t>(_EvMouseY(&event)), pocket) &&
				pocket.consumed && pocket.slot < NoItemBoxSlot &&
				OpenCoopClientItemPocket(Controller.inventoryDisplayActor(), static_cast<std::uint8_t>(pocket.slot),
					(event.usKeyState & CTRL_DOWN) != 0, Controller.inventoryDisplayActor() == Controller.selectedActor()))
			{
				ServeItemBox(presentation, view);
				continue;
			}
			// Stock: a right-click on a merc's face in the TEAM panel opens that
			// merc's panel (Interface Panels.cpp, gbNewPanel = SM_PANEL).
			FullEngineCoopClientPresentationClick portrait;
			if (!Controller.selectingDoor() && HandleStockPanelClick(presentation, view, static_cast<std::int32_t>(_EvMouseX(&event)),
					static_cast<std::int32_t>(_EvMouseY(&event)), true, (event.usKeyState & ALT_DOWN) != 0))
				continue;
			if (!Controller.inventoryOpen() && !Controller.selectingDoor() &&
				ResolveFullEngineCoopClientPresentationClick(static_cast<std::int32_t>(_EvMouseX(&event)),
					static_cast<std::int32_t>(_EvMouseY(&event)), portrait) &&
				portrait.kind == FullEngineCoopClientPresentationClickKind::RosterActor)
			{
				// Stock has no panel for somebody the squad escorts, nor for a vehicle.
				if (CoopClientMercPanelRefused(portrait.actor)) continue;
				if (Controller.selectedActor() == portrait.actor || Controller.selectActor(view, portrait.actor))
				{
					(void)Controller.openInventory(view);
					SayWhyNoPanel(view);
				}
				else SayAnotherPlayersMerc(view, portrait.actor);
				continue;
			}
			// A right-click in stock's turn-based confirm mode returns to the
			// move mode (A_CHANGE_TO_MOVE), not to the action cursor (11.20).
			if (Controller.moveArmed(view))
			{
				Controller.disarmMove();
				continue;
			}
			if (!Controller.inventoryOpen() && !Controller.enteringDestination() && !Controller.selectingDoor() &&
				!Controller.selectingFirstAid() && Controller.actionCursor() == ActionCursor::None && !LookCursorUp() &&
				!TalkCursorUp() && ClickVehicleUnderMouse(view, true, static_cast<std::int32_t>(_EvMouseX(&event)),
					static_cast<std::int32_t>(_EvMouseY(&event)))) continue;
			// A right-click closes stock's door menu.
			if (Controller.selectingDoor()) Controller.cancelDoorSelection();
			else if (!Controller.inventoryOpen() && !Controller.enteringDestination() &&
				!Controller.selectingFirstAid())
				HandleActionRightClick(presentation, view);
			continue;
		}
		if (event.usEvent == LEFT_BUTTON_DOWN)
		{
			FullEngineCoopClientPresentationClick pressed;
			if (!Controller.inventoryOpen() && !Controller.selectingDoor() && !UiMessageUp() &&
				ResolveFullEngineCoopClientPresentationClick(static_cast<std::int32_t>(_EvMouseX(&event)),
					static_cast<std::int32_t>(_EvMouseY(&event)), pressed) &&
				pressed.kind == FullEngineCoopClientPresentationClickKind::WorldGrid)
				BeginSpread(presentation, view);
			continue;
		}
		if (event.usEvent == LEFT_BUTTON_UP)
		{
			RetirementConfirmation.cancel();
			if (Controller.spreadHeld())
			{
				FullEngineCoopClientPresentationClick released;
				if (ReleaseSpread(view, ResolveFullEngineCoopClientPresentationClick(
							static_cast<std::int32_t>(_EvMouseX(&event)),
							static_cast<std::int32_t>(_EvMouseY(&event)), released) &&
						released.kind == FullEngineCoopClientPresentationClickKind::WorldGrid))
					continue;
			}
			if (!Controller.selectingDoor() && HandleStockPanelClick(presentation, view, static_cast<std::int32_t>(_EvMouseX(&event)),
					static_cast<std::int32_t>(_EvMouseY(&event)), false, (event.usKeyState & ALT_DOWN) != 0))
				continue;
			if (Controller.inventoryOpen())
			{
				FullEngineCoopClientPresentationInventoryClick inventoryClick;
				const std::int32_t x = static_cast<std::int32_t>(_EvMouseX(&event));
				const std::int32_t y = static_cast<std::int32_t>(_EvMouseY(&event));
				const bool onPanel = ResolveFullEngineCoopClientPresentationInventoryClick(x, y, inventoryClick) &&
					inventoryClick.consumed;
				// Stock's item cursor over what the held thing can be attached to or merged with.
				if (onPanel && inventoryClick.slot < NoItemBoxSlot && (event.usKeyState & (CTRL_DOWN | ALT_DOWN)) == 0 &&
					Controller.actionsEnabled(view) && !CoopClientItemsBusy() &&
					OfferCoopClientItemBox(Controller.selectedActor(), static_cast<std::uint8_t>(inventoryClick.slot)))
					ServeItemBox(presentation, view);
				else if (onPanel && inventoryClick.slot != FullEngineCoopClientInventoryNoSlot)
				{
					InventorySlotClick(presentation, view, inventoryClick.slot, event.usKeyState);
					TellPanelNotice(true);
					// Stock's item cursor takes the place of the one that was up.
					if (!NothingOnTheCursor() && Controller.actionCursor() != ActionCursor::None)
						Controller.cancelActionCursor();
				}
				else if (!onPanel && TalkCursorUp())
				{
					if (!SayWhyNoOrder(view)) (void)TalkToTargetUnderMouse(view);
				}
				// Stock's item cursor over the merc's body (SMInvClickCamoCallback,
				// 11.15): the held item is used on him.
				else if (onPanel && inventoryClick.body &&
					Controller.inventorySourceSlot() != FullEngineCoopClientInventoryNoSlot)
				{
					// What the plain order does not know, and on a teammate, goes by the other.
					if (Controller.heldItemOrdinary(view)) (void)Submit(Controller.useHeldItem(view), view);
					else UseCoopClientHeldItem(ItemView(presentation, view));
				}
				// Stock's item cursor over the money button: its question comes first.
				// Anything but money does nothing there, and with nothing held stock's
				// money box opens for the account.
				else if (std::uint32_t amount = 0; onPanel && inventoryClick.money)
				{
					if (Controller.heldMoney(view, amount)) AskForDeposit(amount);
					else if (Controller.moneyBoxAllowed(view)) (void)OpenCoopClientMoneyBox(Controller.selectedActor(), AccountMoney);
				}
				// Stock's item cursor (Interface Items.cpp, HandleItemPointerClick):
				// with an object held, a click on an NPC gives it to him (11.12), a
				// click beside the merc drops it and one farther away throws it. A
				// missed slot never becomes movement.
				else if (!onPanel && Controller.inventorySourceSlot() != FullEngineCoopClientInventoryNoSlot)
				{
					// A teammate within reach takes it as stock's pass (11.21), or
					// else catches it; an NPC is given it. Ammunition on the robot
					// goes into its gun.
					TacticalEntityId hovered;
					const TacticalActorSnapshot* const under = HoveredActor(hovered) && presentation.snapshot != nullptr
						? presentation.snapshot->find(hovered) : nullptr;
					const bool robot = under != nullptr && under->presentation.bodyType == ROBOTNOWEAPON &&
						!under->hostileToPlayerTeam && under->team == 0;
					const bool plain = Controller.heldItemOrdinary(view);
					const bool teammate = under != nullptr && plain && Controller.passTarget(view, hovered) &&
						WithinReach(presentation, *under);
					const TacticalEntityId npc = teammate || !plain ? TacticalEntityId{} : TalkTargetUnderMouse(view);
					FullEngineCoopClientPresentationClick click;
					if (robot && Controller.heldAmmunition(view)) LoadRobot(presentation, view, hovered);
					// Anything else is built in, or refused in stock's words; it leaves the
					// cursor when the server says that it left the pocket.
					else if (GiveRobotHeldItem(presentation, view, hovered)) {}
					else if (teammate)
						PassHeldItem(view, hovered);
					else if (const auto* const person = npc.valid() ? view.snapshot->find(npc) : nullptr;
						person != nullptr && CoopClientHasName(*person))
						(void)Submit(Controller.giveHeldItem(view, npc), view);
					// Everything else one order does: laid down, thrown, caught, handed over.
					else if ((under != nullptr || (ResolveFullEngineCoopClientPresentationClick(x, y, click) &&
							click.kind == FullEngineCoopClientPresentationClickKind::WorldGrid)) && !SayWhyNoOrder(view, true))
						HandCoopClientHeldItem(ItemView(presentation, view), hovered, under != nullptr ? under->grid : click.grid);
				}
				// With nothing held, stock's hand over the items at the merc's feet
				// still picks the top one up with the panel up (11.16).
				else if (!onPanel && !ActorUnderMouse())
				{
					FullEngineCoopClientPresentationClick click;
					if (ResolveFullEngineCoopClientPresentationClick(x, y, click) &&
						click.kind == FullEngineCoopClientPresentationClickKind::WorldGrid)
					{
						const std::int32_t loot = LootTileMeant(view, click, x, y);
						const std::int32_t mine = MineTileMeant(presentation, click, x, y);
						if (Controller.flaggedMineInReach(view, mine)) ClickMine(presentation, view, mine);
						else if (Controller.itemsAtFeet(view, loot) && !EscortedPersonRefusesLoot())
							(void)TakeFromPile(view, loot);
					}
				}
				continue;
			}
			if (Controller.selectingDoor())
			{
				HandleDoorMenuClick(view, static_cast<std::int32_t>(_EvMouseX(&event)),
					static_cast<std::int32_t>(_EvMouseY(&event)));
				continue;
			}
			// Stock's real-time click on the world while a UI message shows only
			// removes the message (Real Time Input.cpp, before the exit arrows).
			if (UiMessageUp() && _EvMouseX(&event) >= gsVIEWPORT_START_X && _EvMouseX(&event) < gsVIEWPORT_END_X &&
				_EvMouseY(&event) >= gsVIEWPORT_WINDOW_START_Y && _EvMouseY(&event) < gsVIEWPORT_WINDOW_END_Y)
			{
				EndUiMessage();
				continue;
			}
			// Stock's exit arrows at a map edge (HandleCheckForExitArrowsInput,
			// first in the move mode; 1.3).
			if (Controller.actionCursor() == ActionCursor::None && !LookCursorUp() && !TalkCursorUp() && !HandCursorUp() &&
				!Controller.enteringDestination() && !Controller.selectingFirstAid())
			{
				const EdgeExit edge = EdgeExitAt(static_cast<std::int32_t>(_EvMouseX(&event)),
					static_cast<std::int32_t>(_EvMouseY(&event)));
				if (edge.edge != FullEngineCoopClientEdge::None)
				{
					HandleEdgeExitClick(edge, static_cast<std::int32_t>(_EvMouseX(&event)),
						static_cast<std::int32_t>(_EvMouseY(&event)));
					continue;
				}
			}
			FullEngineCoopClientPresentationClick click;
			if (!ResolveFullEngineCoopClientPresentationClick(
					static_cast<std::int32_t>(_EvMouseX(&event)),
					static_cast<std::int32_t>(_EvMouseY(&event)), click))
				continue;
			if (click.kind ==
				FullEngineCoopClientPresentationClickKind::RadarGrid)
				continue; // the press moved the view, as stock's radar does
			if (HandleCoopClientSquadClick(event, click, SquadView(presentation, view))) continue;
			// Stock's look cursor: a click turns the merc toward the tile.
			if (LookCursorUp() && click.kind == FullEngineCoopClientPresentationClickKind::WorldGrid)
			{
				LookCursor = false;
				const TacticalActorSnapshot* const actor = presentation.snapshot != nullptr
					? presentation.snapshot->find(Controller.selectedActor()) : nullptr;
				std::uint8_t direction = 0;
				if (actor != nullptr && DirectionToward(*presentation.snapshot, actor->grid, click.grid, direction))
					(void)Submit(Controller.face(view, direction), view);
				continue;
			}
			// A face selects the merc, or shows where the merc is; the cursor is for moving again.
			if (click.kind == FullEngineCoopClientPresentationClickKind::RosterActor)
			{
				if (Controller.actionCursor() != ActionCursor::None) Controller.cancelActionCursor();
				HandCursor = false;
				(void)ClickCoopClientMerc(MercPickView(presentation), click.actor, CoopClientPanelPart::Face,
					(event.usKeyState & ALT_DOWN) != 0);
				continue;
			}
			// The action cursor owns world clicks; a portrait still selects
			// (and, as in stock, returns to the move cursor).
			if (Controller.actionCursor() != ActionCursor::None)
			{
				if (click.kind == FullEngineCoopClientPresentationClickKind::WorldGrid)
				{
					HandleActionLeftClick(presentation, view, click.grid);
					continue;
				}
				Controller.cancelActionCursor();
			}
			// Stock's hand cursor finds things to use, nobody to talk to or to select.
			const bool hand = HandCursorUp() && click.kind == FullEngineCoopClientPresentationClickKind::WorldGrid;
			if (hand && RobPersonUnderMouse(presentation, view)) continue;
			const bool person = !hand && ActorUnderMouse();
			// Stock's move mode looks for a jump before anything else.
			if (!hand && click.kind == FullEngineCoopClientPresentationClickKind::WorldGrid && JumpUnderMouse(presentation, view) &&
				OrderCoopClientJump(UseView(presentation, view), JumpSpot.asked.targetGrid,
					FullEngineCoopClientPresentationViewLevel() > 0 ? 1 : 0,
					JumpSpot.asked.aim == static_cast<std::uint8_t>(CoopSession::CoopPointerAsk::JumpHeld)))
			{
				Controller.disarmMove();
				continue;
			}
			if (!hand && ExchangeUnderMouse(SquadView(presentation, view), view))
			{
				TacticalEntityId other;
				if (HoveredActor(other) && ExchangeCoopClientPlaces(SquadView(presentation, view), other)) continue;
			}
			// Stock's talk cursor: a click on an NPC the merc can talk to talks.
			if (!hand && click.kind == FullEngineCoopClientPresentationClickKind::WorldGrid)
			{
				// With the Talk button's cursor a click on nobody does nothing.
				const bool talkCursor = TalkCursorUp();
				if (talkCursor) (void)SayWhyNoOrder(view);
				if (TalkToTargetUnderMouse(view) || talkCursor) continue;
				// Stock's click on one of the player's own mercs, wherever on the
				// body, selects that merc (I_SELECT_MERC).
				TacticalEntityId own;
				if (HoveredActor(own) && own.valid() && own != Controller.selectedActor() &&
					Controller.selectActor(view, own))
				{
					HoldFullEngineCoopClientPresentationCamera(own);
					continue;
				}
				if (ClickVehicleUnderMouse(view, false, static_cast<std::int32_t>(_EvMouseX(&event)),
						static_cast<std::int32_t>(_EvMouseY(&event)))) continue;
				// One who works on something is nobody's to select: stock opens the
				// assignment menu instead (QueryRTLeftButton, QueryTBLeftButton).
				if (OpenWorkingMercAssign(view)) continue;
				// Whoever drives sends the vehicle; doors and things on the ground are for
				// people on foot. A passenger's click does nothing.
				const CoopClientRide ride = CoopClientRideOf(Controller.selectedActor());
				if (ride == CoopClientRide::Passenger) continue;
				if (ride == CoopClientRide::Driver)
				{
					const auto drive = DispatchFullEngineCoopClientPresentationClick(Controller, view, click);
					if (drive.kind == FullEngineCoopClientPresentationInteractionKind::IntentReady) (void)Submit(drive.intent, view);
					continue;
				}
			}
			// Stock's click on a mine under its blue flag asks what to do with it,
			// before anything else that lies there (HandleSoldierPickupItem).
			if (!person)
			{
				const std::int32_t mine = MineTileMeant(presentation, click, static_cast<std::int32_t>(_EvMouseX(&event)),
					static_cast<std::int32_t>(_EvMouseY(&event)));
				if (mine >= 0)
				{
					HandCursor = false;
					ClickMine(presentation, view, mine);
					continue;
				}
			}
			// Stock's hand over items farther away (11.23): once the hand shows
			// over a pool (the mouse rested there), a click walks the merc to it
			// and he picks the top item up on arrival (RefreshItemWalk). Before
			// that a click there is an ordinary move, as in stock.
			// The hand shows over an exit tile too, and wins there, as in stock's
			// hand mode.
			const std::int32_t loot = click.kind == FullEngineCoopClientPresentationClickKind::WorldGrid && !person
				? LootTileMeant(view, click, static_cast<std::int32_t>(_EvMouseX(&event)),
					static_cast<std::int32_t>(_EvMouseY(&event))) : -1;
			HandCursor = false;
			if (Controller.itemsNearby(view, loot) &&
				(hand || Controller.itemsOnFurniture(view, loot) ||
				 ItemHover.handOver(presentation.state.worldGeneration, loot)))
			{
				HandCursor = false;
				if (!EscortedPersonRefusesLoot()) WalkToItems(presentation, view, loot);
				continue;
			}
			// Stock's exit arrows on an exit tile (HandleCheckForExitArrowsInput):
			// the click asks for stock's "Exiting Sector" menu (11.26).
			// Furniture with loot in front of the exit tile is meant first.
			if (!hand && click.kind == FullEngineCoopClientPresentationClickKind::WorldGrid && !ActorUnderMouse() &&
				loot == click.grid && ExitGridAt(presentation, click.grid))
			{
				AskSectorExit(CoopSession::CoopSectorExitWay::Grid, click.grid, {});
				continue;
			}
			// Stock's hand over the items at the merc's feet, or beside it on a
			// table or in an open container (11.16): the click picks one thing
			// up, the authority placing it as stock's AutoPlaceObject does, or
			// opens stock's menu for a pile. Stock looks for items before doors.
			if (Controller.itemsAtFeet(view, loot))
			{
				if (!EscortedPersonRefusesLoot()) (void)TakeFromPile(view, loot);
				continue;
			}
			// Stock's door click: a door the merc stands at opens or closes; a
			// locked one answers with the door menu (RefreshDoorMenu); a far one
			// walks him there first (RefreshDoorArrival). A soldier under the
			// mouse comes first, as in stock. A crate, locker or cupboard is one
			// too, by its picture, and so is a switch on a wall.
			const std::int32_t doorTile = DoorTileMeant(view, loot, static_cast<std::int32_t>(_EvMouseX(&event)),
				static_cast<std::int32_t>(_EvMouseY(&event)), hand);
			if (click.kind == FullEngineCoopClientPresentationClickKind::WorldGrid &&
				!person && Controller.doorReachable(view, doorTile))
			{
				HandCursor = false;
				const bool atDoor = Controller.doorUsable(view, doorTile);
				const TacticalDoorSnapshot door = *view.snapshot->findDoor(doorTile);
				const bool desiredOpen = !door.open;
				// Stock works a switch from one side of its wall only, so the authority
				// may walk the merc round to it from the next tile as well.
				const bool walks = !atDoor || door.wallSwitch;
				const TacticalEntityId merc = Controller.selectedActor();
				// Stock takes what shows in an open container instead of closing it.
				if (door.contents == TacticalContainerContents::NotForCoop)
				{
					ScreenFeedback(L"What is in there can't be taken in co-op yet.", nullptr);
					continue;
				}
				if (door.contents == TacticalContainerContents::Takeable && EscortedPersonRefusesLoot()) continue;
				if (Submit(Controller.clickDoor(view, doorTile), view))
				{
					// Only the walk to a crate or a switch can fail for want of a way there.
					if (door.furniture() && walks) LootWalkCommand = view.outstandingCommandId;
					// Too far away to see what is in it: the merc walks there and
					// takes the top item (RefreshItemWalk).
					if (door.contents == TacticalContainerContents::Takeable)
					{
						ItemWalk.arm(presentation.state.worldGeneration, merc, doorTile, view.outstandingCommandId);
						continue;
					}
					PendingDoor = {view.outstandingCommandId, presentation.state.worldGeneration, doorTile,
						static_cast<std::int32_t>(_EvMouseX(&event)), static_cast<std::int32_t>(_EvMouseY(&event))};
					PendingDoor.approach = walks;
					PendingDoor.desiredOpen = desiredOpen;
					PendingDoor.merc = merc;
				}
				continue;
			}
			// Nothing to see there: the merc goes and feels for something hidden.
			if (hand)
			{
				if (!OrderCoopClientSearch(UseView(presentation, view), click.grid, FullEngineCoopClientPresentationViewLevel() > 0 ? 1 : 0))
					(void)SayWhyNoOrder(view);
				continue;
			}
			if (HandleCoopClientSquadMove(event, click, SquadView(presentation, view))) continue;
			auto interaction =
				DispatchFullEngineCoopClientPresentationClick(
					Controller, view, click);
			if (auto* const walk = std::get_if<CoopSession::MoveTacticalIntent>(&interaction.intent.payload))
				walk->reverse = WalksBackwards();
			if (interaction.kind == FullEngineCoopClientPresentationInteractionKind::OtherLevel)
				ScreenFeedback(TacticalStr[NO_PATH], nullptr);
			// The click gave nothing: no order can go, or no point is left for a step.
			if (interaction.kind == FullEngineCoopClientPresentationInteractionKind::Ignored)
				(void)SayWhyNoOrder(view, true);
			if (interaction.kind ==
				FullEngineCoopClientPresentationInteractionKind::IntentReady)
				(void)Submit(interaction.intent, view);
			continue;
		}
		// Stock's mouse wheel (Turn Based Input.cpp, HandleMouseTBWheel): in the
		// move cursor up selects the previous merc and down the next, centring
		// on him, and with Alt steps the stance down or up; on a locked
		// turn-based shot down adds aim and up takes it (no wrap).
		if (event.usEvent == MOUSE_WHEEL_UP || event.usEvent == MOUSE_WHEEL_DOWN)
		{
			const bool up = event.usEvent == MOUSE_WHEEL_UP;
			RetirementConfirmation.cancel();
			if (Controller.inventoryOpen() || Controller.enteringDestination() || Controller.selectingDoor() ||
				Controller.selectingFirstAid())
				continue;
			if ((Controller.actionCursor() == ActionCursor::Fire || Controller.actionCursor() == ActionCursor::Melee) &&
				Controller.attackLocked() && !Controller.spreadHeld() && TurnBasedCombat(presentation))
			{
				WheelOnLockedShot(presentation, up, (event.usKeyState & ALT_DOWN) != 0);
				continue;
			}
			if (Controller.actionCursor() != ActionCursor::None) continue;
			if ((event.usKeyState & ALT_DOWN) != 0)
			{
				const TacticalActorSnapshot* const actor = presentation.snapshot != nullptr
					? presentation.snapshot->find(Controller.selectedActor()) : nullptr;
				CoopSession::TacticalIntentStance stance{};
				if (actor != nullptr && CoopClientSteppedStance(actor->stance, !up, stance))
					(void)Submit(Controller.stance(view, stance), view);
				continue;
			}
			StepCoopClientMerc(MercPickView(presentation), !up);
			continue;
		}
		if (event.usEvent != KEY_DOWN) continue;
		if (RetirementConfirmation.pending())
			RetirementConfirmation.cancel();
		// Stock's ` switches between the TEAM panel and the selected merc's
		// panel (ToggleTacticalPanels); the merc's panel is his inventory.
		if (key == '`')
		{
			if (Controller.inventoryShown()) Controller.closeInventory();
			else if (!CoopClientMercPanelRefused(Controller.selectedActor()))
			{
				(void)Controller.openInventory(view);
				SayWhyNoPanel(view);
			}
			continue;
		}
		if (key == ESC && TalkCursorUp())
		{
			TalkCursor = false;
			continue;
		}
		// Stock's Tab shows the roofs, or the ground again; not with an item on
		// the cursor.
		if (key == TAB)
		{
			if (!Controller.enteringDestination() && !Controller.selectingDoor() && !Controller.selectingFirstAid() &&
				Controller.inventorySourceSlot() == FullEngineCoopClientInventoryNoSlot && !Controller.transferringInventory())
				(void)ToggleFullEngineCoopClientPresentationViewLevel();
			continue;
		}
		if (Controller.inventoryOpen())
		{
			// Stock's Space with the merc panel up: the next merc's panel; with
			// an item held, the next teammate in reach (11.14).
			if (key == SPACE)
			{
				(void)Controller.cycleInventoryPanel(view);
				continue;
			}
			if (key == ESC)
			{
				// The item goes back where it was, and stock's panel stays.
				if (!NothingOnTheCursor() && !Controller.pickingUpInventory()) Controller.letGoOfHeldItem();
				else Controller.closeInventory();
			}
			continue;
		}
		// Stock / centres the camera on the selected merc.
		if (key == StockCentreKey)
		{
			(void)RecenterFullEngineCoopClientPresentationCameraOnSelectedActor(
				presentation.state.worldGeneration);
			continue;
		}
		if (key == ESC && LookCursorUp())
		{
			LookCursor = false;
			continue;
		}
		if (key == ESC && HandCursorUp())
		{
			HandCursor = false;
			continue;
		}
		// Stock Esc ends the action cursor; the mouse does the rest.
		if (Controller.actionCursor() != ActionCursor::None && key == ESC)
		{
			Controller.cancelActionCursor();
			continue;
		}
		if (Controller.enteringDestination())
		{
			if (key >= '0' && key <= '9')
			{
				if (Controller.appendDestinationDigit(
					static_cast<unsigned>(key - '0'))) PlayCoopClientTyping(false);
				continue;
			}
			switch (key)
			{
				case BACKSPACE:
					if (Controller.eraseDestinationDigit()) PlayCoopClientTyping(true);
					break;
				case ESC:
					Controller.cancelDestinationEntry();
					break;
				case 'r':
				case 'R':
					Controller.toggleReverse();
					break;
				case ENTER:
				{
					const TacticalActorSnapshot* const actor =
						presentation.snapshot != nullptr
						? presentation.snapshot->find(
							Controller.selectedActor()) : nullptr;
					bool validMode = false;
					const std::uint16_t movementMode = actor != nullptr
						? MovementModeFor(*actor, validMode) : 0;
					if (validMode)
						(void)Submit(Controller.submitMove(
							view, movementMode), view);
					break;
				}
			}
			continue;
		}
		// Stock's door menu takes the mouse; Esc closes it.
		if (Controller.selectingDoor())
		{
			if (key == ESC) Controller.cancelDoorSelection();
			continue;
		}

		// Stock's keys from merc to merc and from squad to squad.
		if (HandleCoopClientMercKey(event, MercPickView(presentation))) continue;
		// Stock's tactical keys (Turn Based Input.cpp, 11.3).
		switch (key)
		{
			// Stock Esc closes what is open; with nothing open it stops the
			// selected merc's move or treatment here.
			case ESC:
				Controller.disarmMove();
				// Stock's last meaning of it: a body dragged along or a raised gun goes down.
				if (Controller.mercSettled(view) && OrderCoopClientPutAway(UseView(presentation, view))) break;
				(void)Submit(Controller.stop(view), view);
				break;
			// Stock arrow keys scroll the map (screen up, down, left, right);
			// moving stays a click. / recentres.
			case UPARROW:
				(void)ScrollFullEngineCoopClientPresentationCamera(presentation.state.worldGeneration, -1, -1);
				break;
			case DNARROW:
				(void)ScrollFullEngineCoopClientPresentationCamera(presentation.state.worldGeneration, 1, 1);
				break;
			case LEFTARROW:
				(void)ScrollFullEngineCoopClientPresentationCamera(presentation.state.worldGeneration, 1, -1);
				break;
			case RIGHTARROW:
				(void)ScrollFullEngineCoopClientPresentationCamera(presentation.state.worldGeneration, -1, 1);
				break;
			// Stock L raises the look cursor: the next click turns the merc.
			case 'l':
			case 'L':
				// On a locked shot it turns the wheel from aim to rounds and back
				// (HandleTBLook in CONFIRM_ACTION_MODE).
				if (Controller.attackLocked() && TurnBasedCombat(presentation)) Controller.toggleWheelRounds();
				else if (Controller.actionsEnabled(view) && Controller.actionCursor() == ActionCursor::None)
				{
					LookCursor = true;
					LookCursorActor = Controller.selectedActor();
				}
				else (void)SayWhyNoOrder(view);
				break;
			// Stock W turns the merc to face the mouse.
			case 'w':
			case 'W':
			{
				const TacticalActorSnapshot* const actor = presentation.snapshot != nullptr
					? presentation.snapshot->find(Controller.selectedActor()) : nullptr;
				std::uint8_t direction = 0;
				if (actor != nullptr && DirectionToward(*presentation.snapshot, actor->grid, GridUnderMouse(), direction))
					(void)Submit(Controller.face(view, direction), view);
				break;
			}
			// Stock S, C and P stand, crouch and go prone; PgUp and PgDn step
			// the stance up and down.
			case 's':
			case 'S':
				(void)Submit(Controller.stance(view, CoopSession::TacticalIntentStance::Standing), view);
				break;
			case 'c':
			case 'C':
				(void)Submit(Controller.stance(view, CoopSession::TacticalIntentStance::Crouched), view);
				break;
			case 'p':
			case 'P':
				(void)Submit(Controller.stance(view, CoopSession::TacticalIntentStance::Prone), view);
				break;
			case PGUP:
			case PGDN:
			{
				const TacticalActorSnapshot* const actor = presentation.snapshot != nullptr
					? presentation.snapshot->find(Controller.selectedActor()) : nullptr;
				CoopSession::TacticalIntentStance stance{};
				if (actor != nullptr && CoopClientSteppedStance(actor->stance, key == PGUP, stance))
					(void)Submit(Controller.stance(view, stance), view);
				break;
			}
			// Stock R makes later moves run; Alt+R reloads.
			case 'r':
			case 'R':
				if ((event.usKeyState & ALT_DOWN) != 0) (void)Submit(Controller.reload(view), view);
				else Controller.toggleRunning();
				break;
			// Stock U turns the move cursor into the action cursor.
			case 'u':
			case 'U':
				if (Controller.actionCursor() == ActionCursor::None)
					(void)Controller.beginActionCursor(view, ActionCursorForSelected(presentation));
				if (Controller.actionCursor() == ActionCursor::None) (void)SayWhyNoOrder(view);
				break;
			// Stock B cycles the gun's fire mode (single, burst, auto).
			case 'b':
			case 'B':
				(void)Submit(Controller.cycleWeaponMode(view), view);
				break;
			// Stock . and Q step the sights of the gun in hand (SetScopeMode).
			case '.':
			case 'q':
				if ((event.usKeyState & (ALT_DOWN | CTRL_DOWN)) == 0) (void)Submit(Controller.cycleScopeMode(view), view);
				break;
			// Stock's comma aims a locked shot without a mouse wheel, full auto too.
			case ',':
				if (Controller.attackLocked() && !Controller.spreadHeld() && TurnBasedCombat(presentation) &&
					gGameExternalOptions.bAimedBurstEnabled)
					AdjustLockedShot(presentation, true);
				break;
			// Stock Z toggles the selected merc's stealth.
			case 'z':
			case 'Z':
				(void)Submit(Controller.toggleStealth(view), view);
				break;
			// Stock D ends the players' turn, or passes this player's interrupt.
			case 'd':
			case 'D':
				if ((event.usKeyState & SHIFT_DOWN) == 0) EndTurnOrInterrupt(view);
				break;
			case 'j':
			case 'J':
				// Stock J climbs a roof, jumps a fence or climbs a wall; Shift+J
				// jumps through a window. Face the obstacle first (W turns).
				(void)Submit(Controller.traverse(view,
					key == 'J' || (event.usKeyState & SHIFT_DOWN) != 0), view);
				break;
		}
	}
}

std::array<wchar_t,32> CampaignProfileLabel(const FullEngineCoopClientRuntime& runtime, std::uint16_t profile) noexcept
{
	std::array<wchar_t,32> label{};
	if (!runtime.campaignProfileNickname(profile,label)) (std::swprintf)(label.data(),label.size(),L"Profile %u",unsigned(profile));
	return label;
}

void RenderCampaignHiring(const FullEngineCoopClientRuntime& runtime, const CoopSession::CoopCampaignStatus& status,
	const CoopSession::CoopCampaignEconomy* economy, const CoopSession::CoopCampaignAimQuotes* quotes,
	const CoopSession::CoopCampaignHireResult* result, bool pending) noexcept
{
	SetFont(FONT10ARIAL); SetFontForeground(FONT_MCOLOR_LTGRAY);
	if (!economy || !quotes || !economy->available || !quotes->available)
	{
		mprintf(24,190,L"AIM: waiting for current campaign balance and offers. Esc: close");
		return;
	}
	mprintf(24,184,L"AIM | Shared funds: $%d | Mercenaries: %u / %u",int(economy->balance),unsigned(economy->mercenaryCount),unsigned(economy->mercenaryLimit));
	mprintf(24,200,L"Up / Down: select mercenary   Esc: close AIM");
	const auto* selected = CampaignHireInput.selectedQuote(*quotes);
	const auto selectedIndex = selected ? static_cast<std::size_t>(selected - quotes->quotes.data()) : 0;
	const auto first = (selectedIndex / 6) * 6;
	for (std::size_t index = first; index < quotes->quoteCount && index < first + 6; ++index)
	{
		const auto& offer = quotes->quotes[index]; const auto label = CampaignProfileLabel(runtime,offer.profile);
		SetFontForeground(index == selectedIndex ? FONT_MCOLOR_LTYELLOW : FONT_MCOLOR_LTGRAY);
		mprintf(24,218 + static_cast<int>(index - first) * 16,L"%lc %ls (#%u): %ls",index == selectedIndex ? L'>' : L' ',
			label.data(),unsigned(offer.profile),FullEngineCoopClientCampaignAimQuoteText(offer.status));
	}
	SetFontForeground(FONT_MCOLOR_LTGRAY);
	if (!selected) { mprintf(24,320,L"The server has no current AIM offers."); return; }
	const auto label = CampaignProfileLabel(runtime,selected->profile);
	mprintf(24,320,L"%ls: %u-day contract",label.data(),unsigned(CampaignHireInput.days()));
	mprintf(24,338,L"1: one day   2: seven days   3: fourteen days");
	if (selected->status == CoopSession::CoopCampaignAimQuoteStatus::Available)
	{
		const auto choice = CoopSession::CoopCampaignHireChoiceIndex(CampaignHireInput.days(),CampaignHireInput.buyGear());
		mprintf(24,356,L"Salary: $%d   Medical deposit: $%d   Equipment: $%d   Total: $%d",int(selected->salary[choice / 2]),int(selected->medicalDeposit),
			CampaignHireInput.buyGear() ? int(selected->gearCost) : 0,int(selected->total[choice]));
		mprintf(24,374,L"%ls  Arrival: day %u %02u:%02u at %lc%u",
			selected->gearAvailable ? (CampaignHireInput.buyGear() ? L"G: remove equipment." : L"G: add starting equipment.") : L"Starting equipment unavailable.", quotes->arrivalMinutes / 1440u,
			(quotes->arrivalMinutes / 60u) % 24u,quotes->arrivalMinutes % 60u,static_cast<wint_t>(L'A' + quotes->landingY - 1),unsigned(quotes->landingX));
		if (CampaignHireInput.armed())
		{
			SetFontForeground(FONT_MCOLOR_LTYELLOW);
			mprintf(24,396,L"Hire %ls %ls for $%d? Release Enter, then press Enter to confirm.",label.data(),
				CampaignHireInput.buyGear() ? L"with equipment" : L"without equipment",int(selected->total[choice]));
			mprintf(24,414,L"Esc: cancel this confirmation");
		}
		else if (!pending && CampaignHireInput.canHire(status,*economy,*quotes)) mprintf(24,396,L"Enter: review and confirm this hire   Esc: close AIM");
		else if (!pending && economy->balance < selected->total[choice]) mprintf(24,396,
			CampaignHireInput.buyGear() && economy->balance >= selected->total[choice - 1] ?
				L"The shared balance covers this contract only without the equipment." : L"The shared balance cannot cover this contract.");
		else if (!pending) mprintf(24,396,L"Hiring is unavailable while another campaign request is pending.");
	}
	else mprintf(24,356,L"%ls",FullEngineCoopClientCampaignAimQuoteText(selected->status));
	if (pending) mprintf(24,436,L"Waiting for the server's hire result...");
	else if (result) mprintf(24,436,L"%ls",FullEngineCoopClientCampaignHireOutcomeText(result->outcome));
}

// Stock's message box over the campaign's shared decisions (11.25): a
// Meanwhile scene (stock's BringupMeanwhileBox asks "Meanwhile....." with OK
// and SKIP; co-op cannot play the scene, so its one button skips it), a
// battle's notice in an OK box, the enemy's surrender offer in stock's
// "Surrender?" YES/NO box, and what somebody in the sector asks the squad in
// that same box, with the server's words. Over the map it stands where DoMapMessageBox puts
// it, over the tactical view where DoMessageBox does. Either player answers;
// the box closes on the answer, as stock's does, and on the other screen once
// the authority applies it. It is its own box, apart from the one the map's
// menus and the tactical confirmations share.
enum class CampaignBox : std::uint8_t { None, Meanwhile, Notice, Surrender, NpcQuestion };
CampaignBox CampaignBoxKind = CampaignBox::None;
std::uint64_t CampaignBoxDecision = 0;
std::int32_t CampaignBoxPressed = -1;
bool CampaignBoxDrawn = false, CampaignBoxWholeScreen = false;

// A press belongs to the box it was made on: another decision forgets it.
void KeepCampaignBoxPress(CampaignBox box, std::uint64_t decision) noexcept
{
	if (box == CampaignBoxKind && decision == CampaignBoxDecision) return;
	CampaignBoxKind = box;
	CampaignBoxDecision = decision;
	CampaignBoxPressed = -1;
}

// Stock shows what the enemy says first and asks when that box is gone
// (ShutDownQuoteBox). The words come on another page than the offer, so the
// question gives them a moment, but never more than LongestWait: the battle
// stands still for the answer. Once it stands, nothing takes it away again.
std::uint64_t SurrenderSeen = 0, SurrenderSeenAt = 0, SurrenderAsked = 0;
bool SurrenderStillSpoken(std::uint64_t offer) noexcept
{
	constexpr std::uint64_t WordsMayCome = 400, LongestWait = 20000;
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	if (offer != SurrenderSeen)
	{
		SurrenderSeen = offer;
		SurrenderSeenAt = now;
	}
	if (offer == SurrenderAsked) return false;
	const std::uint64_t waited = now - SurrenderSeenAt;
	if (waited < WordsMayCome || (waited < LongestWait && CoopClientBoxTalks())) return true;
	SurrenderAsked = offer;
	return false;
}

// The decision that stands, in the order the input takes them: the scene,
// then a battle's notice, then the surrender offer, then somebody's question.
CampaignBox StandingCampaignBox(std::uint64_t& decision, bool& pending) noexcept
{
	decision = 0;
	pending = false;
	FullEngineCoopClientMeanwhileControls scene;
	if (CaptureFullEngineCoopClientMeanwhileControls(scene))
	{
		decision = scene.notice;
		pending = scene.pending;
		return CampaignBox::Meanwhile;
	}
	FullEngineCoopClientBattleNoticeControls notice;
	if (CaptureFullEngineCoopClientBattleNoticeControls(notice))
	{
		decision = notice.notice;
		pending = notice.pending;
		return CampaignBox::Notice;
	}
	FullEngineCoopClientSurrenderControls surrender;
	if (CaptureFullEngineCoopClientSurrenderControls(surrender))
	{
		if (SurrenderStillSpoken(surrender.offer)) return CampaignBox::None;
		decision = surrender.offer;
		pending = surrender.pending;
		return CampaignBox::Surrender;
	}
	FullEngineCoopClientNpcQuestionControls question;
	if (CaptureFullEngineCoopClientNpcQuestionControls(question))
	{
		decision = question.question;
		pending = question.pending;
		return CampaignBox::NpcQuestion;
	}
	return CampaignBox::None;
}

// Stock's words about an army that has reached one of the players' sectors
// (NotifyPlayerOfInvasionByEnemyForces), as a whole sentence.
void MapInvasionWords(std::uint8_t x, std::uint8_t y, CHAR16 (&output)[256]) noexcept
{
	const auto sectorX = static_cast<INT16>(x), sectorY = static_cast<INT16>(y);
	CHAR16 sector[128] = {};
	const bool sam = IsThisSectorASAMSector(sectorX, sectorY, 0) != FALSE;
	const bool town = !sam && GetTownIdForSector(sectorX, sectorY) != BLANK_SECTOR;
	if (town) GetSectorIDString(sectorX, sectorY, 0, sector, TRUE);
	else GetShortSectorString(sectorX, sectorY, sector);
	swprintf(output, pMapErrorString[sam ? 22 : town ? 23 : 24], sector);
	const std::size_t length = std::wcslen(output);
	if (length && length + 1 < std::size(output) && output[length - 1] != L'.')
	{
		output[length] = L'.';
		output[length + 1] = L'\0';
	}
}

// Stock's words for a sector the enemy has taken: the server's own (the mine
// with its lost income, the SAM site, the town), or those for any sector.
void MapSectorLossWords(std::uint8_t x, std::uint8_t y, CHAR16 (&output)[256]) noexcept
{
	if (const wchar_t* const words = CoopClientSectorLossWords(x, y))
	{
		const std::size_t length = (std::min)(std::wcslen(words), std::size(output) - 1);
		std::copy(words, words + length, output);
		output[length] = L'\0';
		return;
	}
	CHAR16 sector[128] = {};
	GetSectorIDString(static_cast<INT16>(x), static_cast<INT16>(y), 0, sector, TRUE);
	swprintf(output, pMapErrorString[25], sector);
}

// The box's words: stock's where stock has the box ("Meanwhile",
// "Surrender?", a defeat, a capture, a lost sector), the co-op's own for what
// stock tells another way.
const wchar_t* CampaignBoxText(CampaignBox box, const CoopSession::CoopCampaignStatus& status) noexcept
{
	static std::array<wchar_t, 640> text{};
	text.fill(L'\0');
	using Kind = CoopSession::CoopCampaignBattleNoticeKind;
	const auto& notice = status.battleNotice;
	CHAR16 lost[256] = {};
	if (box == CampaignBox::Notice && (notice.sectorControlLost || notice.kind == Kind::SectorLost))
		MapSectorLossWords(notice.x, notice.y, lost);
	const wchar_t* const space = lost[0] ? L" " : L"";
	int written = 0;
	if (box == CampaignBox::NpcQuestion)
	{
		CoopSession::CoopConversation asked;
		static_assert(CoopSession::CoopConversationQuoteUnits < text.size(), "the box holds the whole question");
		if (GetFullEngineCoopClientRuntime().conversation(asked) && asked.question)
			for (std::size_t i = 0; i < asked.quoteLength; ++i) text[i] = static_cast<wchar_t>(asked.quote[i]);
		return text.data();
	}
	if (box == CampaignBox::Meanwhile)
		written = (std::swprintf)(text.data(), text.size(), L"%ls..... %ls. Co-op skips the scene; its effects still apply.",
			pMessageStrings[MSG_MEANWHILE], FullEngineCoopClientMeanwhileTitle(status.meanwhile.scene));
	else if (box == CampaignBox::Surrender)
		written = (std::swprintf)(text.data(), text.size(), L"%ls", Message[STR_SURRENDER]);
	else if (notice.kind == Kind::SectorLost)
		written = (std::swprintf)(text.data(), text.size(), L"%ls", lost);
	else if (notice.kind == Kind::MercsKilled || notice.kind == Kind::MercsCaptured)
	{
		// Stock's box about the attack, then what came of it.
		CHAR16 sector[128] = {}, attack[256] = {};
		GetSectorIDString(static_cast<INT16>(notice.x), static_cast<INT16>(notice.y), 0, sector, TRUE);
		swprintf(attack, gpStrategicString[STR_DIALOG_ENEMIES_ATTACK_UNCONCIOUSMERCS], sector);
		written = (std::swprintf)(text.data(), text.size(), L"%ls %ls%ls%ls", attack,
			notice.kind == Kind::MercsKilled ? L"They were killed." : L"They were captured.", space, lost);
	}
	else if (CoopSession::IsCoopCampaignMilitiaBattleNotice(notice.kind))
	{
		// Stock's box about the invasion, then what its battle window shows.
		CHAR16 invasion[256] = {};
		MapInvasionWords(notice.x, notice.y, invasion);
		written = (std::swprintf)(text.data(), text.size(), L"%ls %ls %u militia lost, %u enemies killed.%ls%ls", invasion,
			notice.kind == Kind::MilitiaHeld ? L"The militia held:" : L"The militia were defeated:",
			unsigned(notice.militiaLost), unsigned(notice.enemiesKilled), space, lost);
	}
	else
		// Stock's boxes at the end of a lost battle (CheckForEndOfBattle); the
		// sector flashes on the map.
		written = (std::swprintf)(text.data(), text.size(), L"%ls%ls%ls",
			LargeTacticalStr[notice.kind == Kind::Defeated ? static_cast<int>(LARGESTR_NOONE_LEFT_CAPABLE_OF_BATTLE_STR) :
				notice.kind == Kind::DefeatedByCreatures ? static_cast<int>(LARGESTR_NOONE_LEFT_CAPABLE_OF_BATTLE_AGAINST_CREATURES_STR) :
				notice.kind == Kind::Captured ? static_cast<int>(LARGESTR_HAVE_BEEN_CAPTURED) : 3], space, lost);
	if (written < 0) text.back() = L'\0';
	return text.data();
}

// Draws the standing decision's box, or releases the one drawn before. While
// this player's answer is on its way the box is down, as stock's closes on
// the answer; a refused answer leaves the decision standing, and its box
// returns.
void RenderCampaignBox(bool wholeScreen) noexcept
{
	std::uint64_t decision = 0;
	bool pending = false;
	const CampaignBox box = StandingCampaignBox(decision, pending);
	KeepCampaignBoxPress(box, decision);
	CoopSession::CoopCampaignStatus status;
	bool leader = false;
	const CoopClientSceneBox scene = box == CampaignBox::Meanwhile ? CoopClientSceneBoxFor(decision) : CoopClientSceneBox::Text;
	if (box != CampaignBox::None && scene != CoopClientSceneBox::Wait && !pending &&
		GetFullEngineCoopClientRuntime().campaignStatus(status, leader) &&
		FullEngineCoopClientMapAssignReady())
	{
		FullEngineCoopClientMapAssignMessageView message;
		message.text = CampaignBoxText(box, status);
		const bool question = box == CampaignBox::Surrender || box == CampaignBox::NpcQuestion;
		message.ok = pMessageStrings[box == CampaignBox::Meanwhile ? MSG_SKIP : question ? MSG_YES : MSG_OK];
		message.no = question ? pMessageStrings[MSG_NO] : nullptr;
		static std::array<wchar_t, 64> meanwhile{};
		if (scene == CoopClientSceneBox::Ask)
		{
			// BeginMeanwhile's box.
			if ((std::swprintf)(meanwhile.data(), meanwhile.size(), L"%ls.....", pMessageStrings[MSG_MEANWHILE]) < 0) meanwhile.back() = L'\0';
			message.text = meanwhile.data();
			message.ok = pMessageStrings[MSG_OK];
			message.no = pMessageStrings[MSG_SKIP];
		}
		else if (scene == CoopClientSceneBox::OthersWatch) message.text = L"The other player is still watching.";
		message.pressed = CampaignBoxPressed;
		message.wholeScreen = wholeScreen;
		RenderFullEngineCoopClientCampaignMessage(&message);
		if (GetFullEngineCoopClientCampaignMessageDrawn().message)
		{
			CampaignBoxDrawn = true;
			CampaignBoxWholeScreen = wholeScreen;
			return;
		}
	}
	CampaignBoxPressed = -1;
	// The windows of a battle cover these two, and they wait behind.
	if (wholeScreen || !(ServeCoopClientAutoResolve() || ServeCoopClientPlacement()))
	{
		RenderCoopClientAssignmentAsk(wholeScreen, pMessageStrings[MSG_OK], pMessageStrings[MSG_YES], pMessageStrings[MSG_NO]);
		RenderCoopClientVehicleBox(wholeScreen); // on top: it takes the input first
	}
	if (!CampaignBoxDrawn) return;
	// Release the box, and redraw the tactical world it stood over.
	RenderFullEngineCoopClientCampaignMessage(nullptr);
	if (CampaignBoxWholeScreen) SetRenderFlags(RENDER_FLAG_FULL);
	CampaignBoxDrawn = false;
}

// The boxes of the shared book (Ja2/CoopClientMapBoxes.h), over everything but
// a campaign decision's box; and the help text of a button over all.
void RenderMapBoxes(CoopClientBoxPlace place) noexcept
{
	std::uint64_t decision = 0;
	bool pending = false;
	if (StandingCampaignBox(decision, pending) != CampaignBox::None) place = CoopClientBoxPlace::None;
	CoopClientMapBoxTexts texts;
	texts.ok = pMessageStrings[MSG_OK];
	texts.rehire = pMessageStrings[MSG_REHIRE];
	texts.updateReasons = pUpdateMercStrings;
	texts.updateQuestion = gzLateLocalizedString[49];
	texts.updateButtons = {pUpdatePanelButtons[0], pUpdatePanelButtons[1]};
	texts.updateHelp = {gzLateLocalizedString[51], gzLateLocalizedString[52]};
	RenderCoopClientMapBoxes(place, texts);
	RenderCoopClientHelp();
}

// One event against the standing box, as MSG_BOX_SCREEN reads it: Enter or Y
// answers YES, Esc or N NO; on a box of one button Enter, Esc, N and O answer
// it. A button answers when released where it was pressed. A key's release
// comes back as a release, so the inputs' held keys clear; a click as a press
// with its release.
struct CampaignBoxEvent
{
	bool answer = false, yes = false, down = false, up = false;
};

CampaignBoxEvent ReadCampaignBoxEvent(const InputAtom& event, bool question) noexcept
{
	CampaignBoxEvent read;
	const UINT32 key = event.usParam;
	if (event.usEvent == KEY_DOWN || event.usEvent == KEY_UP)
	{
		const bool yes = key == ENTER || (question ? key == 'y' : key == 'o');
		if (!yes && key != ESC && key != 'n') return read;
		read.answer = true;
		read.yes = yes || !question;
		read.down = event.usEvent == KEY_DOWN;
		read.up = !read.down;
		CampaignBoxPressed = -1;
		return read;
	}
	const std::int32_t button = FullEngineCoopClientCampaignMessageButtonAt(
		static_cast<std::int32_t>(_EvMouseX(&event)), static_cast<std::int32_t>(_EvMouseY(&event)));
	switch (event.usEvent)
	{
	case LEFT_BUTTON_DOWN:
		CampaignBoxPressed = button;
		break;
	case LEFT_BUTTON_UP:
		if (button >= 0 && button == CampaignBoxPressed)
		{
			read.answer = true;
			read.yes = button == 0;
			read.down = read.up = true;
		}
		CampaignBoxPressed = -1;
		break;
	default:
		break;
	}
	return read;
}

// Hands a read event to the decision's input: a press, a release, or a click
// as a press and its release.
template <typename Input>
std::optional<CoopSession::CoopCampaignActionRequest> FeedCampaignBox(Input& input, typename Input::Key key,
	const CampaignBoxEvent& read, const CoopSession::CoopCampaignStatus* status,
	const CoopSession::CoopCampaignGroups* groups, bool enabled, bool pending) noexcept
{
	if (!read.answer) return {};
	const auto answer = input.handle(key, read.down, read.up && !read.down, status, groups, enabled, pending);
	if (read.down && read.up) (void)input.handle(key, false, true, status, groups, enabled, pending);
	return answer;
}

bool RenderCampaignComplete(const FullEngineCoopClientRuntime& runtime) noexcept
{
	CoopSession::CoopCampaignStatus status; bool leader = false;
	if (!runtime.campaignStatus(status, leader) || !status.campaignComplete) return false;
	ColorFillVideoSurfaceArea(FRAME_BUFFER, 12, 190, std::min(620, static_cast<int>(SCREEN_WIDTH) - 12), 240, 0);
	SetFontBackground(FONT_MCOLOR_BLACK); SetFontShadow(FONT_MCOLOR_BLACK);
	SetFont(FONT14ARIAL); SetFontForeground(FONT_MCOLOR_LTYELLOW);
	mprintf(24, 200, L"Deidranna is dead. The campaign is won!");
	SetFont(FONT12ARIAL); SetFontForeground(FONT_MCOLOR_WHITE);
	mprintf(24, 222, L"The campaign clock has stopped. Thank you for playing.");
	return true;
}

// The campaign as the map's rules read it: as it is, or with the map open over a loaded
// sector as FullEngineCoopClientMapView shows it.
bool MapCampaignStatus(const FullEngineCoopClientRuntime& runtime, CoopSession::CoopCampaignStatus& campaign,
	bool& localLeader) noexcept
{
	if (!runtime.campaignStatus(campaign, localLeader)) return false;
	if (!MapView.open()) return true;
	static CoopSession::CoopCampaignTeam team; // off the stack
	static CoopSession::CoopCampaignMap map;
	const bool haveTeam = runtime.campaignTeam(team) && team.sessionEpoch == campaign.sessionEpoch;
	const bool haveMap = runtime.campaignMap(map) && map.sessionEpoch == campaign.sessionEpoch;
	MapView.asMap(campaign, haveTeam ? &team : nullptr, haveMap ? &map : nullptr);
	return true;
}

void CancelMapPlot() noexcept;
void CloseMapContract() noexcept;
void CloseMapAssign() noexcept;

// Stock's OK box over the map of a loaded sector.
void OpenMapViewNotice(const wchar_t* text) noexcept
{
	CoopSession::CoopCampaignStatus status;
	bool leader = false;
	if (GetFullEngineCoopClientRuntime().campaignStatus(status, leader)) OpenTacticalNotice(text, status);
}

// Time, and what takes the last of the team out of the won sector, needs everybody out of
// it: "Go back to the map?", and after the yes what the player wanted goes out from there
// (ServeMapWish).
void AskToLeaveForMap(const FullEngineCoopClientMapView::Wish* wish) noexcept
{
	using Key = FullEngineCoopClientReturnToMapInput::Key;
	MapView.stay();
	if (wish != nullptr) MapView.want(*wish);
	CancelMapPlot();
	CloseMapContract();
	CloseMapAssign();
	HandleReturnToMapInput(Key::Arm, KEY_DOWN);
	HandleReturnToMapInput(Key::Arm, KEY_UP);
	if (!ReturnToMapInput.armed()) OpenMapViewNotice(L"That is not possible right now.");
}

void AskToLeaveForMapOrder(const CoopSession::CoopCampaignActionRequest& order) noexcept
{
	FullEngineCoopClientMapView::Wish wish;
	wish.kind = FullEngineCoopClientMapView::Wish::Kind::Order;
	wish.order = order;
	AskToLeaveForMap(&wish);
}

void AskToLeaveForMapRoute(const FullEngineCoopClientMapPlot::Click& route) noexcept
{
	FullEngineCoopClientMapView::Wish wish;
	wish.kind = FullEngineCoopClientMapView::Wish::Kind::Route;
	wish.route = route;
	wish.squadCount = (std::min)(MapPlotGroups.size(), wish.squads.size());
	std::copy_n(MapPlotGroups.begin(), wish.squadCount, wish.squads.begin());
	AskToLeaveForMap(&wish);
}

// The map takes clicks while a travel order could go out: the strategic map, over a loaded
// sector too, with no arrival decision, Meanwhile scene, or campaign request in flight.
bool MapPlotEnabled(const FullEngineCoopClientRuntime& runtime, const CoopSession::CoopCampaignStatus& campaign) noexcept
{
	CoopSession::CoopCampaignActionResult action;
	CoopSession::CoopCampaignTimeResult time;
	CoopSession::CoopCampaignHireResult hire;
	bool actionPending = false, timePending = false, hirePending = false;
	(void)runtime.campaignActionFeedback(action, actionPending);
	(void)runtime.campaignTimeFeedback(time, timePending);
	(void)runtime.campaignHireFeedback(hire, hirePending);
	return MapShown && campaign.phase == CoopSession::CoopCampaignPhase::Strategic && !campaign.arrival.decision &&
		!campaign.meanwhile.id && !campaign.battleNotice.id && !campaign.surrenderOffer && !campaign.campaignComplete &&
		!actionPending && !timePending && !hirePending && !CampaignHireInput.open() &&
		!runtime.selfRetirementPending() && !runtime.retired() && !RetirementConfirmation.pending();
}

// Stock's contract menu (S2b) shows only on the strategic map with no arrival
// decision, battle notice, surrender offer or Meanwhile scene (stock's
// InitPreBattleInterface hides it, HideAllBoxes and fShowContractMenu =
// FALSE), and only while the player is still in the campaign. A request in
// flight does not close it: a choice that cannot go out keeps it open.
bool MapContractAllowed(const FullEngineCoopClientRuntime& runtime) noexcept
{
	CoopSession::CoopCampaignStatus campaign;
	bool leader = false;
	return MapTeamShown && MapCampaignStatus(runtime, campaign, leader) &&
		campaign.phase == CoopSession::CoopCampaignPhase::Strategic && !campaign.arrival.decision &&
		!campaign.meanwhile.id && !campaign.battleNotice.id && !campaign.surrenderOffer && !campaign.campaignComplete &&
		!CampaignHireInput.open() && !runtime.selfRetirementPending() && !runtime.retired() &&
		!RetirementConfirmation.pending();
}

// Stock's words for the vehicles and Skyrider, which only this file may name.
const CoopClientVehicleWords& VehicleWords() noexcept
{
	static CoopClientVehicleWords words;
	words.ok = pMessageStrings[MSG_OK];
	words.yes = pMessageStrings[MSG_YES];
	words.no = pMessageStrings[MSG_NO];
	words.figures = {pHelicopterEtaStrings[STR_HELI_ETA_TOTAL_DISTANCE], pHelicopterEtaStrings[STR_HELI_ETA_SAFE],
		pHelicopterEtaStrings[STR_HELI_ETA_UNSAFE], pHelicopterEtaStrings[STR_HELI_ETA_TOTAL_COST],
		pHelicopterEtaStrings[STR_HELI_ETA_ETA], pHelicopterEtaStrings[STR_HELI_ETA_PASSENGERS],
		pHelicopterEtaStrings[STR_HELI_ETA_REMAINING_FUEL], pHelicopterEtaStrings[STR_HELI_ETA_DISTANCE_TO_REFUEL_SITE]};
	words.kickOut = pHelicopterEtaStrings[STR_HELI_ETA_KICK_OUT_PASSENGERS_PROMPT];
	words.repairOffer = pHelicopterRepairRefuelStrings[STR_HELI_RR_REPAIR_PROMPT];
	words.repairing = pHelicopterRepairRefuelStrings[STR_HELI_RR_REPAIR_IN_PROGRESS];
	words.outOfRange = pHelicopterRepairRefuelStrings[STR_HELI_TOOFAR_ERROR];
	words.emptyHelp = pSkyriderText[6];
	words.clickAgain = pMapPlotStrings[0];
	words.unchanged = pMapPlotStrings[2];
	words.canceled = pMapPlotStrings[3];
	words.shortened = pMapPlotStrings[4];
	words.which = pHelicopterEtaStrings[STR_HELI_ETA_SELECT_SKYRIDER_OR_ARRIVALS];
	words.skyrider = pHelicopterEtaStrings[STR_HELI_ETA_SKYRIDER];
	words.arrivals = pHelicopterEtaStrings[STR_HELI_ETA_ARRIVALS];
	words.money = &FormatMoney;
	return words;
}

// Closes the contract menu and its question, and forgets a pressed button.
void CloseMapContract() noexcept
{
	MapContract.close();
	MapContractPressed = -1;
}

// Closes the assignment menu and its OK box, and forgets a pressed button.
void CloseMapAssign() noexcept
{
	MapAssign.close();
	MapAssignPressed = -1;
	CloseCoopClientAssignments();
	SectorAssign = false;
}

// Nobody is given other work while there may be enemies about: the server refuses it. Only
// a merc who was at work when they came can be called back to a squad then.
bool SectorAssignAllowed(const FullEngineCoopClientRuntime& runtime, TacticalEntityId merc) noexcept
{
	CoopSession::CoopCampaignStatus campaign;
	bool leader = false;
	if (!runtime.campaignStatus(campaign, leader) || campaign.phase != CoopSession::CoopCampaignPhase::Tactical ||
		campaign.autoBandage || campaign.arrival.decision || campaign.meanwhile.id || campaign.battleNotice.id ||
		campaign.surrenderOffer || campaign.campaignComplete || runtime.selfRetirementPending() || runtime.retired()) return false;
	if (campaign.securedSector != 0) return true;
	const auto* const member = MapTeamKnown ? CoopSession::FindCoopCampaignTeamMember(MapTeamReplica, merc) : nullptr;
	return member != nullptr && member->assignment >= ON_DUTY;
}

// Stock's assignment menu (S2c) shows where its contract menu does: stock
// hides both with the same HideAllBoxes.
bool MapAssignAllowed(const FullEngineCoopClientRuntime& runtime) noexcept
{
	if (SectorAssign) return SectorAssignAllowed(runtime, MapAssign.merc());
	return MapContractAllowed(runtime);
}

// Stock's team list (S2a): the replicated team's names, for its sort and rows.
// The shared balance stock's contract menu weighs its prices against
// (LaptopSaveInfo.iCurrentBalance); false while the economy is not known.
bool MapContractBalance(const FullEngineCoopClientRuntime& runtime, std::int32_t& balance) noexcept
{
	CoopSession::CoopCampaignEconomy economy;
	if (!runtime.campaignEconomy(economy) || !economy.available) return false;
	balance = economy.balance;
	return true;
}

void ReadMapTeamNames(const FullEngineCoopClientRuntime& runtime) noexcept
{
	for (std::size_t index = 0; index < MapTeamReplica.memberCount && index < MapTeamNames.size(); ++index)
		(void)FullEngineCoopClientMapTeamName(runtime, MapTeamReplica.members[index], MapTeamNames[index]);
}

// The list follows the replicated team while the map shows. The map opening
// rebuilds it and selects the sector as stock's map screen entry does; a new
// session starts it over.
void SynchronizeMapTeam(const FullEngineCoopClientRuntime& runtime, const CoopSession::CoopCampaignStatus* campaign) noexcept
{
	bool opened = MapShown && !MapTeamOpen;
	MapTeamOpen = MapShown;
	// Stock's pre-battle panel covers the list (and InitPreBattleInterface
	// disables its panels) while a prepared battle waits.
	MapTeamShown = MapShown && !MapBattleShown && FullEngineCoopClientMapTeamReady();
	if (!MapTeamShown) MapTeamPressed = -1;
	if (!MapShown || campaign == nullptr)
	{
		MapTeamKnown = false;
		return;
	}
	if (campaign->sessionEpoch != MapTeamSession)
	{
		MapTeam.reset();
		MapTeamSession = campaign->sessionEpoch;
		opened = true;
	}
	MapTeamKnown = runtime.campaignTeam(MapTeamReplica) && MapTeamReplica.available &&
		MapTeamReplica.sessionEpoch == campaign->sessionEpoch;
	if (MapTeamKnown) ReadMapTeamNames(runtime);
	if (MapTeamKnown) MapView.involve(MapTeamReplica);
	MapTeam.synchronize(MapTeamKnown ? &MapTeamReplica : nullptr, MapTeamNames, opened);
	if (opened)
	{
		// Stock's map screen entry (AnyMercsHired: any active player soldier).
		MapTeam.enterMap(MapTeamTacticalSector,
			{gGameExternalOptions.ubDefaultArrivalSectorX, gGameExternalOptions.ubDefaultArrivalSectorY, 0},
			!MapTeamKnown || MapTeamReplica.memberCount != 0);
		MapTeamTacticalSector = {};
	}
	// InitPreBattleInterface selects the battle's sector as its panel comes up.
	static bool battleSelected = false;
	if (MapBattleShown && !battleSelected)
		MapTeam.selectSector({campaign->arrival.x, campaign->arrival.y, campaign->arrival.z}, MapPlot.plotting());
	battleSelected = MapBattleShown;
	MapTeam.show(MapTeamShown ? FullEngineCoopClientMapTeamShown() : 0);
}

bool MapUncovered() noexcept;

// Stock's inventories over the list and the map: the selected merc's, and that of the
// sector the player opened. While a sector's is open stock changes no selected sector.
void FollowMapInventory(const CoopSession::CoopCampaignStatus* campaign) noexcept
{
	CoopClientMapInventoryView view;
	view.shown = campaign != nullptr;
	if (campaign != nullptr)
	{
		if (const CoopClientMapInventoryControls open = CaptureCoopClientMapInventoryControls(); open.sector)
			MapTeam.selectSector({open.where.x, open.where.y, open.where.z}, false);
		view.changed = MapPeopleChanged;
		view.covered = MapBattleShown;
		view.mouseElsewhere = !MapUncovered();
		view.session = campaign->sessionEpoch;
		view.worldSeconds = campaign->worldSeconds;
		view.merc = MapTeam.selected();
		const FullEngineCoopClientMapTeam::Sector sector = MapTeam.selectedSector();
		if (sector.valid()) view.sector = {sector.x, sector.y, sector.z};
		view.mouseX = gusMouseXPos;
		view.mouseY = gusMouseYPos;
	}
	FollowCoopClientMapInventory(view);
}

// Stock's people behind the list: the character panel shows the selected one, and an order
// goes to all the selected.
void ShowMapPeople(const CoopSession::CoopCampaignStatus* campaign) noexcept
{
	const bool known = MapShown && MapTeamKnown && campaign != nullptr;
	FollowCoopClientMapGroup(known ? &MapTeam : nullptr);
	if (known)
	{
		MapPeopleChanged = ShowCoopClientMapPeople({&MapTeamReplica, &MapTeam, campaign->worldSeconds, nullptr, MapView.open()});
		FollowMapInventory(campaign);
		return;
	}
	MapPeopleChanged = false;
	FollowMapInventory(nullptr);
	MapCharacterPressed = CoopClientMapCharacterPart::None;
	CloseCoopClientMapPeople();
}

// The squad a merc travels with.
bool MapTeamSquadOf(const CoopSession::CoopCampaignGroups* groups, TacticalEntityId actor, StrategicGroupId& group) noexcept
{
	if (groups == nullptr || !groups->available || actor == TacticalEntityId{}) return false;
	for (std::size_t index = 0; index < groups->groupCount && index < groups->groups.size(); ++index)
	{
		const auto& squad = groups->groups[index];
		for (std::size_t member = squad.firstMember; member < std::size_t(squad.firstMember) + squad.memberCount &&
			member < groups->memberCount && member < groups->members.size(); ++member)
			if (groups->members[member].actor == actor)
			{
				group = squad.id;
				return true;
			}
	}
	return false;
}

// The Tactical button's squad follows the list's selected merc.
void SelectMapTeamSquad(const CoopSession::CoopCampaignGroups* groups) noexcept
{
	StrategicGroupId group{};
	if (MapTeamSquadOf(groups, MapTeam.selected(), group)) CampaignActionInput.select(group);
}

// A route plot is over: the map's note says in stock's words what became of the
// route, in the place of any older one (EndConfirmMapMoveMode, MapScreenMessage).
void EndMapPlotWith(const wchar_t* note) noexcept
{
	EndFullEngineCoopClientMapNote(FullEngineCoopClientMapNoteEnd::Input);
	BeginFullEngineCoopClientMapNote(note, FullEngineCoopClientMessageClock());
}

// Stock's AbortMovementPlottingMode: the route being plotted ends, and the
// note says that the destination is unchanged. Without a plot an older note
// stays: leaving the map ends it when the map goes (EndMapScreen;
// UpdateFullEngineCoopClientMapNote's Hidden).
void CancelMapPlot() noexcept
{
	const bool plotting = MapPlot.plotting();
	CancelCoopClientHelicopterPlot();
	MapPlot.cancel();
	if (plotting) EndMapPlotWith(pMapPlotStrings[2]);
}

// The plot ends when the map may not be used or its squad can no longer be
// sent (FullEngineCoopClientMapPlot::synchronize): it reached the next sector,
// say, while the player was still choosing. That end is stock's abort too, with
// its note, unless the map itself is gone, which ends the note as hidden.
void SynchronizeMapPlot(const CoopSession::CoopCampaignGroups* groups, bool enabled) noexcept
{
	const bool plotting = MapPlot.plotting();
	MapPlot.synchronize(groups, enabled);
	if (!enabled) CancelCoopClientHelicopterPlot(MapShown);
	if (plotting && !MapPlot.plotting() && MapShown) EndMapPlotWith(pMapPlotStrings[2]);
}

// Stock's merc keys on the map (S5b): Left, Right, PgUp and PgDn select a
// merc in the team list (FullEngineCoopClientMapTeam::stepped). A route plot
// ends (AbortMovementPlottingMode); the selected sector stays, as
// ChangeSelectedInfoChar leaves it. Not while an item's box is open.
void StepMapTeam(FullEngineCoopClientMapTeam::Step step, const CoopSession::CoopCampaignGroups* groups) noexcept
{
	if (MapTeamShown && CoopClientItemBoxOpen()) return;
	CancelMapPlot();
	const std::int32_t row = MapTeamKnown ? MapTeam.stepped(step, &CoopClientMapInventoryMayShow) : -1;
	if (row < 0) return;
	MapTeam.choose(row);
	SelectMapTeamSquad(groups);
}

// A route plot starts for these squads, from the end of the way the first of them has
// already. False: that squad cannot be sent now.
bool StartMapPlot(const CoopSession::CoopCampaignGroups* groups, std::vector<StrategicGroupId> squads, bool enabled) noexcept
{
	if (squads.empty()) return false;
	const auto* const routes = FullEngineCoopClientRoutesOnMap();
	if (MapPlot.start(groups, squads.front(), enabled, routes ? routes->squad(squads.front()) : nullptr) !=
		FullEngineCoopClientMapPlot::Answer::Started) return false;
	MapPlotGroups = std::move(squads);
	return true;
}

// Stock's move box closed on "Plot Travel Route" (HandleSettingTheSelectedListOfMercs):
// the first merc who goes becomes the selected merc and that merc's destination glows.
void MapTeamPlotStarted(TacticalEntityId leader) noexcept
{
	for (std::size_t row = 0; row < MapTeam.count(); ++row)
	{
		if (MapTeam.actor(row) != leader) continue;
		MapTeam.choose(static_cast<std::int32_t>(row));
		MapTeam.plotStarted(static_cast<std::int32_t>(row));
		CampaignActionInput.select(MapPlot.group());
		return;
	}
}

// The list's column texts, from stock's tables as stock's mapscreen.cpp
// GetMapscreenMerc*String build them, cut to the 32 characters stock's rows hold.
using MapTeamText = std::array<wchar_t, 32>;

void MapTeamCopy(MapTeamText& out, const wchar_t* text) noexcept
{
	out.fill(L'\0');
	for (std::size_t index = 0; text != nullptr && index + 1 < out.size() && text[index] != L'\0'; ++index)
		out[index] = text[index];
}

template <typename... Arguments>
void MapTeamFormat(MapTeamText& out, const wchar_t* format, Arguments... arguments) noexcept
{
	out.fill(L'\0');
	if ((std::swprintf)(out.data(), out.size(), format, arguments...) < 0) out.back() = L'\0';
}

// Stock's sector name parts; pMapDepthIndex names levels 0 to 3.
const wchar_t* MapTeamRowName(std::uint8_t y) noexcept { return pMapVertIndex[y <= 16 ? y : 0]; }
const wchar_t* MapTeamColumnName(std::uint8_t x) noexcept { return pMapHortIndex[x <= 16 ? x : 0]; }
const wchar_t* MapTeamLevelName(int z) noexcept { return z >= 0 && z <= 3 ? pMapDepthIndex[z] : L""; }

// GetMapscreenMercAssignmentString.
void MapTeamAssignmentText(const CoopSession::CoopCampaignTeamMember& member, MapTeamText& out) noexcept
{
	const int assignment = member.assignment;
	if (assignment == VEHICLE)
		MapTeamCopy(out, member.vehicle != 0 && member.vehicleType < NUM_PROFILES
			? gNewVehicle[member.vehicleType].NewShortVehicleStrings : nullptr);
	else if (gGameExternalOptions.fUseXMLSquadNames && assignment >= 0 &&
		static_cast<std::size_t>(assignment) < (std::min)(static_cast<std::size_t>(ON_DUTY), gSquadNameVector.size()))
		MapTeamFormat(out, L" %ls", gSquadNameVector[static_cast<std::size_t>(assignment)].c_str());
	else if (member.tacticalVehicle && assignment == ASSIGNMENT_DEAD) MapTeamCopy(out, L"Wrecked");
	else MapTeamCopy(out, assignment >= 0 && assignment < NUM_ASSIGNMENTS ? pAssignmentStrings[assignment] : nullptr);
	// At a facility, stock adds an asterisk.
	const std::size_t length = std::wcslen(out.data());
	if (member.facility && length + 1 < out.size()) out[length] = L'*';
}

// GetMapscreenMercLocationString.
void MapTeamLocationText(const CoopSession::CoopCampaignTeamMember& member, MapTeamText& out) noexcept
{
	const int assignment = member.assignment;
	const wchar_t* row = MapTeamRowName(member.y);
	const wchar_t* column = MapTeamColumnName(member.x);
	if (assignment == IN_TRANSIT) MapTeamCopy(out, L"--");
	else if ((assignment == ASSIGNMENT_POW && !member.powLocationKnown) || assignment == ASSIGNMENT_MINIEVENT)
		MapTeamCopy(out, pPOWStrings[1]);
	else if (assignment == ASSIGNMENT_REBELCOMMAND) MapTeamFormat(out, L"%ls%ls*", row, column);
	else if (SPY_LOCATION(assignment))
		MapTeamFormat(out, L"%ls%ls%ls*", row, column, MapTeamLevelName((std::max)(0, member.z - 10)));
	else MapTeamFormat(out, member.betweenSectors ? L"(%ls%ls%ls)" : L"%ls%ls%ls", row, column, MapTeamLevelName(member.z));
}

// GetMapscreenMercDestinationString: the server sends the sector, or none.
void MapTeamDestinationText(const CoopSession::CoopCampaignTeamMember& member, MapTeamText& out) noexcept
{
	out.fill(L'\0');
	if (CoopSession::ValidCoopCampaignTeamSector(member.destinationX, member.destinationY))
		MapTeamFormat(out, L"%ls%ls", MapTeamRowName(member.destinationY), MapTeamColumnName(member.destinationX));
}

// GetMapscreenMercDepartureString's text.
void MapTeamDepartureText(const FullEngineCoopClientMapTeam::Departure& departure, MapTeamText& out) noexcept
{
	using Kind = FullEngineCoopClientMapTeam::Departure::Kind;
	if (departure.kind == Kind::Days)
		MapTeamFormat(out, L"%d%ls", static_cast<int>(departure.value), gpStrategicString[STR_PB_DAYS_ABBREVIATION]);
	else if (departure.kind == Kind::Hours)
		MapTeamFormat(out, L"%d%ls", static_cast<int>(departure.value), gpStrategicString[STR_PB_HOURS_ABBREVIATION]);
	else MapTeamFormat(out, L"%ls", gpStrategicString[STR_PB_NOTAPPLICABLE_ABBREVIATION]);
}

// Stock's team list beside the map (S2a), drawn from the list's top row in
// stock's texts and colours (DisplayCharacterList), with the training bars,
// the sleep icons, the selected arrows and the destination glow. Once the
// list scrolls, stock mixes shown and list rows in its highlights; the client
// keeps to list rows.
void RenderMapTeam(const CoopSession::CoopCampaignStatus& campaign, const CoopSession::CoopCampaignGroups* groups) noexcept
{
	if (!MapTeamShown) return;
	using Part = FullEngineCoopClientMapTeamPart;
	using List = FullEngineCoopClientMapTeam;
	// Stock's contract and assignment menus and their message boxes hold the
	// mouse (S2b, S2c): no row lights under them and no cell glows (the menus'
	// screen mask takes the mouse from the list, and stock's
	// HandleChangeOfHighLightedLine then clears the cells' glows a frame
	// after a menu opens). Nor does one under stock's inventories.
	const bool menus = MapContract.state() != FullEngineCoopClientMapContract::State::Closed || MapAssign.active() ||
		CoopClientMapInventoryCovers(gusMouseXPos, gusMouseYPos);
	const auto hit = FullEngineCoopClientMapTeamAt(gusMouseXPos, gusMouseYPos);
	const bool cell = !menus && hit.part != Part::None && hit.part != Part::List && hit.part != Part::Sort;
	const std::size_t hoveredRow = MapTeam.first() + hit.row;
	const bool overRow = cell && hoveredRow < MapTeam.count();
	MapTeam.hover(overRow ? static_cast<std::int32_t>(hoveredRow) : -1,
		overRow && hit.part == Part::Destination ? static_cast<std::int32_t>(hoveredRow) : -1, MapPlot.plotting());
	std::int32_t sleepRow = -1, contractRow = -1, assignRow = -1;
	if (overRow && MapTeamKnown)
	{
		const CoopSession::CoopCampaignTeamMember* member = MapTeam.member(MapTeamReplica, hoveredRow);
		if (member != nullptr && hit.part == Part::Sleep && member->sleepChangeable)
			sleepRow = static_cast<std::int32_t>(hoveredRow);
		if (member != nullptr && hit.part == Part::Departure && FullEngineCoopClientMapContract::Available(*member))
			contractRow = static_cast<std::int32_t>(hoveredRow);
		if (member != nullptr && hit.part == Part::Assignment && !member->vehicleActor)
			assignRow = static_cast<std::int32_t>(hoveredRow);
	}
	MapTeam.glowCells(sleepRow, contractRow, assignRow);
	const std::int32_t destinationRow = overRow && hit.part == Part::Destination ? static_cast<std::int32_t>(hoveredRow) : -1;
	CoopClientMapGlow(sleepRow >= 0 ? sleepRow * 4 : contractRow >= 0 ? contractRow * 4 + 1 :
		assignRow >= 0 ? assignRow * 4 + 2 : destinationRow >= 0 ? destinationRow * 4 + 3 : -1);
	bool anyDone = false;
	for (std::size_t index = 0; MapTeamKnown && index < MapTeamReplica.memberCount; ++index)
		anyDone = anyDone || MapTeamReplica.members[index].assignmentDone;
	MapTeam.tick(FullEngineCoopClientMessageClock(), anyDone);
	const StrategicGroupId plot = MapPlot.plotting() ? MapPlot.group() : StrategicGroupId{};
	const List::Sector sector = MapTeam.selectedSector();
	const std::uint32_t minutes = campaign.worldSeconds / 60;
	FullEngineCoopClientMapTeamView view;
	view.pressedSort = MapTeamPressed;
	view.glow = MapTeam.glow();
	view.sleepGlow = MapTeam.sleepGlow();
	view.contractGlow = MapTeam.contractGlow();
	view.assignGlow = MapTeam.assignGlow();
	const std::size_t shown = (std::min)(FullEngineCoopClientMapTeamShown(), view.rows.size());
	for (std::size_t index = 0; MapTeamKnown && index < shown; ++index)
	{
		const std::size_t row = MapTeam.first() + index;
		const CoopSession::CoopCampaignTeamMember* member = MapTeam.member(MapTeamReplica, row);
		if (member == nullptr) break;
		MapTeamRowText& text = MapTeamTexts[index];
		MapTeamCopy(text.name, MapTeamNames[static_cast<std::size_t>(member - MapTeamReplica.members.data())].data());
		MapTeamAssignmentText(*member, text.assignment);
		MapTeamLocationText(*member, text.location);
		MapTeamDestinationText(*member, text.destination);
		const List::Departure departure = List::DepartureOf(*member, minutes, MapTeam.contractFlash());
		MapTeamDepartureText(departure, text.departure);
		const bool plotted = MapTeam.plotted(row, groups, plot);
		FullEngineCoopClientMapTeamRow& line = view.rows[index];
		line.name = text.name.data();
		line.assignment = text.assignment.data();
		line.location = text.location.data();
		line.destination = text.destination.data();
		line.departure = text.departure.data();
		line.colour = List::RowColour(*member, MapTeam.hovered() == static_cast<std::int32_t>(row), plotted, sector);
		line.assignmentRed = MapTeam.assignmentFlash() && member->assignmentDone;
		line.departureShade = departure.shade;
		line.asleep = member->asleep && member->sleepChangeable;
		line.arrow = MapTeam.arrow(row, groups, plot);
		line.glow = plotted;
		line.sleepGlow = MapTeam.sleepLine() == static_cast<std::int32_t>(row);
		line.contractGlow = MapTeam.contractLine() == static_cast<std::int32_t>(row);
		line.assignGlow = MapTeam.assignLine() == static_cast<std::int32_t>(row);
		line.progress = member->progress;
		line.progressMax = member->progressMax;
		view.rowCount = index + 1;
	}
	RenderFullEngineCoopClientMapTeam(view);
}

// The y of a merc's row in the list this frame, false when the list does
// not show the merc. The menus beside the list keep to their merc's row:
// stock works the assignment box's y out from the row every frame, and here
// the list re-sorts and grows under a menu as other players hire, dismiss or
// reassign, so a menu must never sit beside another merc's row.
bool MapTeamRowY(TacticalEntityId actor, std::int32_t& y) noexcept
{
	const std::int32_t shown = MapTeamShown ? MapTeam.shownRow(actor) : -1;
	FullEngineCoopClientMapTeamRect cell{};
	if (shown < 0 || !FullEngineCoopClientMapTeamCell(FullEngineCoopClientMapTeamPart::Assignment,
		static_cast<std::size_t>(shown), cell)) return false;
	y = cell.y;
	return true;
}

// Stock's contract menu and its "Are you sure?" over the map (S2b), in
// stock's texts: CreateContractBox's lines with the merc's prices (0 for
// anyone but an AIM merc), shaded and highlighted as stock does. The menu
// moves with its merc's row and closes once the list no longer shows the merc.
void RenderMapContract(const FullEngineCoopClientRuntime& runtime) noexcept
{
	using Contract = FullEngineCoopClientMapContract;
	const CoopSession::CoopCampaignTeamMember* member = nullptr;
	if (!MapContractAllowed(runtime)) CloseMapContract();
	else member = MapContract.follow(MapTeamKnown ? &MapTeamReplica : nullptr);
	std::int32_t rowY = 0;
	if (MapContract.open() && member != nullptr && !MapTeamRowY(MapContract.merc(), rowY))
	{
		CloseMapContract();
		member = nullptr;
	}
	if (MapContract.open() && member != nullptr)
	{
		member = MapContract.together(MapTeamReplica, MapTeam, *member);
		std::int32_t balance = 0;
		const bool known = MapContractBalance(runtime, balance);
		MapContract.hover(FullEngineCoopClientMapContractMenuLineAt(gusMouseXPos, gusMouseYPos), *member, known, balance);
		FullEngineCoopClientMapContractMenuView view;
		for (std::size_t line = 0; line < MapContractTexts.size(); ++line)
		{
			auto& text = MapContractTexts[line];
			text.fill(L'\0');
			if (line >= Contract::Day && line <= Contract::TwoWeeks)
			{
				const std::wstring money = FormatMoney(static_cast<INT32>(member->salary[line - Contract::Day]));
				if ((std::swprintf)(text.data(), text.size(), L"%ls ( %ls )", pContractStrings[line], money.c_str()) < 0)
					text.back() = L'\0';
			}
			else
				for (std::size_t at = 0; pContractStrings[line] != nullptr && at + 1 < text.size() &&
					pContractStrings[line][at] != L'\0'; ++at) text[at] = pContractStrings[line][at];
			view.lines[line] = text.data();
			if (MapContract.shaded(*member, static_cast<std::uint8_t>(line), known, balance))
				view.shaded = static_cast<std::uint8_t>(view.shaded | (1u << line));
		}
		view.highlight = MapContract.highlight();
		view.x = MapContract.x();
		view.y = MapContract.y() + rowY - MapContractRowY;
		RenderFullEngineCoopClientMapContractMenu(&view);
		// A menu that could not be drawn must not take the mouse.
		if (!GetFullEngineCoopClientMapContractDrawn().menu) CloseMapContract();
	}
	else RenderFullEngineCoopClientMapContractMenu(nullptr);
	if (MapContract.confirming())
	{
		FullEngineCoopClientMapContractQuestionView question;
		question.text = gzLateLocalizedString[48];
		question.yes = pMessageStrings[MSG_YES];
		question.no = pMessageStrings[MSG_NO];
		question.pressed = MapContractPressed;
		RenderFullEngineCoopClientMapContractQuestion(&question);
		// Nor a question nobody can see (its box could not be prepared): no merc
		// is dismissed by a key without it on the screen.
		if (!GetFullEngineCoopClientMapContractDrawn().question) CloseMapContract();
	}
	else
	{
		MapContractPressed = -1;
		RenderFullEngineCoopClientMapContractQuestion(nullptr);
	}
}

// The On Duty line of stock's assignment box (CreateAssignmentsBox): a merc
// on a squad shows its number, or with XML squad names its name (stock
// names squad 1 for every squad there, the client the merc's own).
const wchar_t* MapAssignOnDutyText(const CoopSession::CoopCampaignTeamMember& member) noexcept
{
	const int squad = member.assignment;
	MapAssignOnDuty.fill(L'\0');
	if (squad < 0 || squad >= ON_DUTY) return pAssignMenuStrings[ASSIGN_MENU_ON_DUTY];
	if (gGameExternalOptions.fUseXMLSquadNames && static_cast<std::size_t>(squad) < gSquadNameVector.size())
	{
		if ((std::swprintf)(MapAssignOnDuty.data(), MapAssignOnDuty.size(), L"%ls(%ls)", pAssignMenuStrings[ASSIGN_MENU_ON_DUTY],
				gSquadNameVector[static_cast<std::size_t>(squad)].c_str()) < 0)
			MapAssignOnDuty.back() = L'\0';
	}
	else if ((std::swprintf)(MapAssignOnDuty.data(), MapAssignOnDuty.size(), L"%ls(%d)", pAssignMenuStrings[ASSIGN_MENU_ON_DUTY],
			squad + 1) < 0)
		MapAssignOnDuty.back() = L'\0';
	return MapAssignOnDuty.data();
}

// A squad's name as stock's squad box (pSquadMenuStrings) and its messages
// (pLongAssignmentStrings) print it, or with XML squad names its own.
const wchar_t* MapSquadName(std::uint8_t squad, bool messages) noexcept
{
	if (gGameExternalOptions.fUseXMLSquadNames && squad < gSquadNameVector.size()) return gSquadNameVector[squad].c_str();
	return messages ? pLongAssignmentStrings[squad] : pSquadMenuStrings[squad];
}

// A line of stock's assignment boxes (CreateAssignmentsBox, CreateEPCBox,
// CreateMercRemoveAssignBox, CreateTrainingBox, CreateAttributeBox,
// CreateRepairBox's Items and Cancel, CreateSquadBox: each listed squad
// with its headcount of stock's squad size, then Cancel; DisplayMilitiaMenu's
// Train and Cancel).
const wchar_t* MapAssignLine(FullEngineCoopClientMapAssign::Box box, std::uint8_t line,
	const CoopSession::CoopCampaignTeamMember& member) noexcept
{
	using Assign = FullEngineCoopClientMapAssign;
	static_assert(Assign::LineCount == MAX_ASSIGN_STRING_COUNT && Assign::Cancel == ASSIGN_MENU_CANCEL &&
		Assign::Doctor == ASSIGN_MENU_DOCTOR && Assign::Patient == ASSIGN_MENU_PATIENT && Assign::Repair == ASSIGN_MENU_REPAIR &&
		Assign::Train == ASSIGN_MENU_TRAIN && Assign::Militia == ASSIGN_MENU_MILITIA, "stock's assignment box lines");
	static_assert(Assign::EpcLineCount == MAX_EPC_MENU_STRING_COUNT && Assign::EpcPatient == EPC_MENU_PATIENT &&
		Assign::EpcUnescort == EPC_MENU_REMOVE && Assign::EpcCancel == EPC_MENU_CANCEL, "stock's EPC box lines");
	static_assert(Assign::RemoveLineCount == MAX_REMOVE_MERC_COUNT && Assign::RemoveCancel == REMOVE_MERC_CANCEL,
		"stock's Remove Merc box lines");
	static_assert(Assign::TrainLineCount == MAX_TRAIN_STRING_COUNT && Assign::TrainSelf == TRAIN_MENU_SELF &&
		Assign::TrainCancel == TRAIN_MENU_CANCEL, "stock's training box lines");
	static_assert(Assign::AttributeLineCount == MAX_ATTRIBUTE_STRING_COUNT && Assign::AttributeCancel == ATTRIB_MENU_CANCEL,
		"stock's attribute box lines");
	static_assert(Assign::EpcOnDuty == EPC_MENU_ON_DUTY && Assign::OnDuty == ASSIGN_MENU_ON_DUTY &&
		CoopSession::CoopCampaignSquads == NUMBER_OF_SQUADS, "stock's On Duty lines and squads");
	switch (box)
	{
		case Assign::Box::Squad:
		{
			if (line >= Assign::SquadLines(member)) return pSquadMenuStrings[NUMBER_OF_SQUADS];
			auto& text = MapAssignSquadTexts[line];
			text.fill(L'\0');
			const int count = MapTeamKnown ? MapTeamReplica.squadCount[line] : 0;
			const int size = MapTeamKnown ? MapTeamReplica.squadSize : 0;
			if ((std::swprintf)(text.data(), text.size(), L"%ls ( %d/%d )", MapSquadName(line, false), count, size) < 0)
				text.back() = L'\0';
			return text.data();
		}
		case Assign::Box::Main: return line == Assign::OnDuty ? MapAssignOnDutyText(member) : pAssignMenuStrings[line];
		case Assign::Box::Epc: return pEpcMenuStrings[line];
		case Assign::Box::Remove: return pRemoveMercStrings[line];
		case Assign::Box::Training: return pTrainingMenuStrings[line];
		case Assign::Box::Attribute: return pAttributeMenuStrings[line];
		// pRepairStrings: 0 Items, 2 Cancel.
		case Assign::Box::RepairItems: return pRepairStrings[line == Assign::RepairItems ? 0 : 2];
		// szMilitiaText: MILITIA_MENU_TRAIN 0, MILITIA_MENU_CANCEL 3 (Assignments.cpp's own enum).
		case Assign::Box::Militia: return szMilitiaText[line == Assign::MilitiaTrain ? 0 : 3];
		default: return L"";
	}
}

// Stock's assignment menu and its OK box over the map (S2c), in stock's
// texts: the first box beside the list at the merc's row this frame
// (POP_UP_BOX_X, giBoxY; closed once the list no longer shows the merc), its
// submenus beside it (DetermineBoxPositions), every line shaded from the
// server's checks as stock's shading functions do.
void RenderMapAssign(const FullEngineCoopClientRuntime& runtime) noexcept
{
	using Assign = FullEngineCoopClientMapAssign;
	const CoopSession::CoopCampaignTeamMember* member = nullptr;
	FollowCoopClientAssignments(MapAssign);
	if (!MapAssignAllowed(runtime)) CloseMapAssign();
	else member = MapAssign.follow(MapTeamKnown ? &MapTeamReplica : nullptr, SectorAssign ? nullptr : &MapTeam);
	FullEngineCoopClientMapTeamRect list{};
	if (MapAssign.open() && member != nullptr && !SectorAssign)
	{
		if (FullEngineCoopClientMapTeamRegion(list) && MapTeamRowY(MapAssign.merc(), MapAssignY)) MapAssignX = list.x + 120;
		else
		{
			CloseMapAssign();
			member = nullptr;
		}
	}
	if (MapAssign.open() && member != nullptr)
	{
		const FullEngineCoopClientMapAssignHit hit = FullEngineCoopClientMapAssignAt(gusMouseXPos, gusMouseYPos);
		MapAssign.hover(hit.box, hit.line, *member);
		FullEngineCoopClientMapAssignView view;
		view.x = MapAssignX;
		view.y = MapAssignY;
		const auto fill = [&](FullEngineCoopClientMapAssignBoxView& out, Assign::Box box) noexcept {
			out.kind = box;
			out.lineCount = Assign::LineCountOf(box, *member);
			for (std::uint8_t line = 0; line < out.lineCount; ++line)
			{
				out.lines[line] = MapAssignLine(box, line, *member);
				const Assign::Shade shade = Assign::ShadeOf(box, *member, line);
				if (shade == Assign::Shade::Gray) out.shaded |= std::uint64_t{1} << line;
				else if (shade == Assign::Shade::Yellow) out.secondary |= std::uint64_t{1} << line;
			}
			out.highlight = MapAssign.highlight(box);
		};
		fill(view.boxes[0], MapAssign.first());
		if (MapAssign.second() != Assign::Box::None) fill(view.boxes[1], MapAssign.second());
		if (MapAssign.attribute()) fill(view.boxes[2], Assign::Box::Attribute);
		// The squad box hangs from On Duty, the first line of the main and EPC
		// boxes; the militia box from Militia (DetermineBoxPositions).
		view.parentLine = MapAssign.second() == Assign::Box::RepairItems ? Assign::Repair
			: MapAssign.second() == Assign::Box::Squad ? Assign::OnDuty
			: MapAssign.second() == Assign::Box::Militia ? Assign::Militia : Assign::Train;
		ShowCoopClientAssignments(MapAssign, hit, view);
		RenderFullEngineCoopClientMapAssign(&view);
		ShowCoopClientAssignmentTip(hit);
		// Boxes that could not be drawn must not take the mouse.
		if (GetFullEngineCoopClientMapAssignDrawn().boxes[0].kind == Assign::Box::None) CloseMapAssign();
	}
	else RenderFullEngineCoopClientMapAssign(nullptr);
	if (MapAssign.message() != Assign::Message::None && member != nullptr)
	{
		// Stock's boxes: pMapErrorString[41], zMarksMapScreenText[19] and
		// [18] with the merc's name for their %s; the squad box's
		// (SquadMenuBtnCallback) with the merc's name, then the squad's; the
		// militia box's (CanCharacterTrainMilitiaWithErrorReport) with the
		// merc's name, the town (a sector without one by its short name) or
		// the trainer slots; the fee's question as stock builds it
		// ("%s%d. %s"), or for several sectors with how many and what they cost
		// together, and its "can't afford" box with the fee.
		const std::uint8_t squad = MapAssign.messageSquad();
		const wchar_t* const name = MapTeamNames[static_cast<std::size_t>(member - MapTeamReplica.members.data())].data();
		std::array<wchar_t, 16> number{}, sectors{};
		std::array<wchar_t, 64> place{};
		const auto count = [&number](std::uint32_t value) noexcept {
			if ((std::swprintf)(number.data(), number.size(), L"%u", unsigned(value)) < 0) number[0] = L'\0';
			return number.data();
		};
		const wchar_t* format = L"";
		std::array<const wchar_t*, 3> args{};
		switch (MapAssign.message())
		{
			case Assign::Message::OnTheMove: format = pMapErrorString[41]; args = {name}; break;
			case Assign::Message::NoMedKit: format = zMarksMapScreenText[19]; args = {name}; break;
			case Assign::Message::NoRepairKit: format = zMarksMapScreenText[18]; args = {name}; break;
			case Assign::Message::SquadMoving: format = pMapErrorString[36]; args = {name, MapSquadName(squad, true)}; break;
			case Assign::Message::SquadVehicle: format = pMapErrorString[37]; args = {name}; break;
			case Assign::Message::SquadTooFar: format = pMapErrorString[20]; args = {name, MapSquadName(squad, true)}; break;
			case Assign::Message::SquadFull: format = pMapErrorString[19]; args = {name, MapSquadName(squad, true)}; break;
			case Assign::Message::SquadCannot: format = pMapErrorString[38]; args = {name, pLongAssignmentStrings[squad]}; break;
			case Assign::Message::MilitiaEnemies: format = New113HAMMessage[5]; break;
			case Assign::Message::MilitiaNoVolunteers: format = szSMilitiaResourceText[4]; break;
			case Assign::Message::MilitiaNoGuns: format = szSMilitiaResourceText[5]; break;
			case Assign::Message::MilitiaLeadership: format = New113HAMMessage[6]; args = {name}; break;
			case Assign::Message::MilitiaLoyalty: format = zMarksMapScreenText[20]; break;
			case Assign::Message::MilitiaFull:
				format = zMarksMapScreenText[21];
				if (MapAssign.messageValue() > BLANK_SECTOR && MapAssign.messageValue() < MAX_TOWNS)
					args = {pTownNames[MapAssign.messageValue()]};
				else
				{
					// GetShortSectorString's "A9" (its buffer is stock's 128-character string).
					std::array<CHAR16, 128> sector{};
					GetShortSectorString(member->x, member->y, sector.data());
					for (std::size_t at = 0; at + 1 < place.size() && sector[at] != L'\0'; ++at) place[at] = sector[at];
					args = {place.data()};
				}
				break;
			case Assign::Message::MilitiaTrainers: format = gzLateLocalizedString[47]; args = {count(MapAssign.messageValue())}; break;
			case Assign::Message::MilitiaFee:
				format = L"%s%d. %s";
				args = {pMilitiaConfirmStrings[0], count(MapAssign.messageFee()), pMilitiaConfirmStrings[1]};
				if (MapAssign.messageSectors() < 2) break;
				format = pMilitiaConfirmStrings[7];
				if ((std::swprintf)(sectors.data(), sectors.size(), L"%u", unsigned(MapAssign.messageSectors())) < 0) sectors[0] = L'\0';
				args[0] = sectors.data();
				break;
			case Assign::Message::MilitiaCantAfford: format = pMilitiaConfirmStrings[8]; args = {count(MapAssign.messageFee())}; break;
			default: break;
		}
		// Each %s and %d takes the next argument, as stock's swprintf calls do.
		std::size_t out = 0, used = 0;
		for (const wchar_t* at = format; at != nullptr && *at != L'\0' && out + 1 < MapAssignText.size(); ++at)
		{
			if (at[0] == L'%' && (at[1] == L's' || at[1] == L'd'))
			{
				const wchar_t* arg = used < args.size() && args[used] != nullptr ? args[used] : L"";
				++used;
				for (const wchar_t* n = arg; *n != L'\0' && out + 1 < MapAssignText.size(); ++n) MapAssignText[out++] = *n;
				++at;
				continue;
			}
			MapAssignText[out++] = *at;
		}
		MapAssignText[out] = L'\0';
		FullEngineCoopClientMapAssignMessageView message;
		message.text = MapAssignText.data();
		message.ok = pMessageStrings[MapAssign.question() ? MSG_YES : MSG_OK];
		message.no = MapAssign.question() ? pMessageStrings[MSG_NO] : nullptr;
		message.pressed = MapAssignPressed;
		message.wholeScreen = SectorAssign;
		RenderFullEngineCoopClientMapAssignMessage(&message);
		// Nor a box nobody can see.
		if (!GetFullEngineCoopClientMapAssignDrawn().message) CloseMapAssign();
	}
	else
	{
		MapAssignPressed = -1;
		// The reinforcement question (S4b), the coordination question (wall
		// 2), a squad's notice (S4c) and the boxes on the time controls (S5d)
		// draw in the same box.
		if (!MapReinforcementShown && !MapCoordinationShown && !MapNoticeShown && !MapTimeLead.shown() && !MapTravelRefusal.shown() &&
			CoopClientMapStart().box() == FullEngineCoopClientMapStart::Box::None)
			RenderFullEngineCoopClientMapAssignMessage(nullptr);
	}
}

// Stock's reinforcement question (S4b): MilitiaHelpFromAdjacentSectors'
// text with the battle's sector, in DoScreenIndependantMessageBox's YES/NO
// box on the map, the box the assignment menu's question uses (S2e).
void RenderMapReinforcement(const CoopSession::CoopCampaignStatus* campaign) noexcept
{
	if (!MapReinforcementShown || campaign == nullptr) return;
	CHAR16 sector[128] = {};
	GetSectorIDString(static_cast<INT16>(campaign->arrival.x), static_cast<INT16>(campaign->arrival.y), 0, sector, FALSE);
	swprintf(MapReinforcementText, gzCWStrings[0], sector);
	FullEngineCoopClientMapAssignMessageView message;
	message.text = MapReinforcementText;
	message.ok = pMessageStrings[MSG_YES];
	message.no = pMessageStrings[MSG_NO];
	message.pressed = MapReinforcementPressed;
	RenderFullEngineCoopClientMapAssignMessage(&message);
}

// Stock's question whether squads attack together (wall 2):
// PossibleToCoordinateSimultaneousGroupArrivals' text, with the enemy's kind,
// the sector and one or several other squads, in the same YES/NO box.
void RenderMapCoordination(const CoopSession::CoopCampaignStatus* campaign) noexcept
{
	if (!MapCoordinationShown || campaign == nullptr) return;
	const CoopSession::CoopCampaignArrival& arrival = campaign->arrival;
	swprintf(MapCoordinationText, gpStrategicString[arrival.severalSquads ? STR_DETECTED_PLURAL : STR_DETECTED_SINGULAR],
		gpStrategicString[arrival.encounterCode == CoopSession::CoopCampaignBloodcatLairCode ? STR_PB_BLOODCATS : STR_PB_ENEMIES],
		'A' + arrival.y - 1, static_cast<int>(arrival.x));
	wcscat(MapCoordinationText, L"  ");
	wcscat(MapCoordinationText, gpStrategicString[STR_COORDINATE]);
	FullEngineCoopClientMapAssignMessageView message;
	message.text = MapCoordinationText;
	message.ok = pMessageStrings[MSG_YES];
	message.no = pMessageStrings[MSG_NO];
	message.pressed = MapCoordinationPressed;
	RenderFullEngineCoopClientMapAssignMessage(&message);
}

// Stock's notice that a squad has noticed someone (S4c):
// HandlePlayerGroupEnteringSectorToCheckForNPCsOfNote's text with the squad
// and the sector, in DoScreenIndependantMessageBox's box on the map: OK where
// the route ends (MSG_BOX_FLAG_OK), Continue and Stop on the way
// (MSG_BOX_FLAG_CONTINUESTOP's buttons, where YES and NO stand).
void RenderMapNotice(const CoopSession::CoopCampaignStatus* campaign) noexcept
{
	if (!MapNoticeShown || campaign == nullptr) return;
	const CoopSession::CoopCampaignArrival& arrival = campaign->arrival;
	CHAR16 sector[128] = {};
	GetSectorIDString(static_cast<INT16>(arrival.x), static_cast<INT16>(arrival.y), 0, sector, FALSE);
	const std::size_t squad = arrival.squad;
	if (gGameExternalOptions.fUseXMLSquadNames && squad < (std::min)(static_cast<std::size_t>(ON_DUTY), gSquadNameVector.size()))
		swprintf(MapNoticeText, pLandMarkInSectorString[1], gSquadNameVector[squad].c_str(), sector);
	else swprintf(MapNoticeText, pLandMarkInSectorString[0], static_cast<int>(squad) + 1, sector);
	FullEngineCoopClientMapAssignMessageView message;
	message.text = MapNoticeText;
	message.ok = arrival.finalDestination ? pMessageStrings[MSG_OK] : pUpdatePanelButtons[0];
	message.no = arrival.finalDestination ? nullptr : pUpdatePanelButtons[1];
	message.pressed = MapNoticePressed;
	RenderFullEngineCoopClientMapAssignMessage(&message);
}

// Stock's boxes on the time controls (S5d), in the box the assignment
// menu's question uses: who holds them, in an OK box as stock's
// TellPlayerWhyHeCantCompressTime explains why time cannot run, or a YES/NO
// question to take them over or hand them on. A refusal of the server for one
// of stock's own reasons shows stock's own sentence.
void RenderMapTimeLead() noexcept
{
	if (!MapTimeLead.shown()) return;
	using Box = FullEngineCoopClientMapTimeLead::Box;
	FullEngineCoopClientMapAssignMessageView message;
	message.text = MapTimeLead.box() == Box::Held ? L"The other player holds the time controls."
		: MapTimeLead.box() == Box::TakeOver ? L"The player holding the time controls is offline. Take them over?"
		: MapTimeLead.box() == Box::TakeOverIdle
			? L"The player holding the time controls has done nothing for a minute. Take them over?"
		: MapTimeLead.box() == Box::NoMercs && CoopClientMapState() && !CoopClientMapState()->everHired
			? pMapScreenJustStartedHelpText[0]
		: MapTimeLead.box() == Box::NoMercs ? pMapErrorString[39]
		: MapTimeLead.box() == Box::InfestedMine ? gzLateLocalizedString[28]
		: L"Hand the time controls to the other player?";
	message.ok = pMessageStrings[MapTimeLead.question() ? MSG_YES : MSG_OK];
	message.no = MapTimeLead.question() ? pMessageStrings[MSG_NO] : nullptr;
	message.pressed = MapTimeLeadPressed;
	RenderFullEngineCoopClientMapAssignMessage(&message);
	// Nor a box nobody can see.
	if (!GetFullEngineCoopClientMapAssignDrawn().message) MapTimeLead.close();
}

// Stock's box that says why a squad may not travel (ReportMapScreenMovementError),
// with the merc's name where the sentence has one.
void RenderMapTravelRefusal() noexcept
{
	if (!MapTravelRefusal.shown()) return;
	const wchar_t* name = nullptr;
	for (std::size_t index = 0; index < MapTeamReplica.memberCount && index < MapTeamNames.size(); ++index)
		if (MapTeamReplica.members[index].actor == MapTravelRefusal.actor()) name = MapTeamNames[index].data();
	if (name == nullptr)
	{
		MapTravelRefusal.close();
		RenderFullEngineCoopClientMapAssignMessage(nullptr);
		return;
	}
	const std::uint8_t sentence = MapTravelRefusal.sentence();
	// "needs an escort to move..." follows the name; one sentence names the
	// country; the others name the merc or nobody.
	if (sentence == 6 || sentence == 7) swprintf(MapTravelRefusalText, L"%s %s", name, pMapErrorString[sentence]);
	else swprintf(MapTravelRefusalText, pMapErrorString[sentence], sentence == 8 ? pCountryNames[COUNTRY_NAME] : name);
	FullEngineCoopClientMapAssignMessageView message;
	message.text = MapTravelRefusalText;
	message.ok = pMessageStrings[MSG_OK];
	message.pressed = MapTravelRefusalPressed;
	RenderFullEngineCoopClientMapAssignMessage(&message);
	// Nor a box nobody can see.
	if (!GetFullEngineCoopClientMapAssignDrawn().message) MapTravelRefusal.close();
}

// Whether this player may answer stock's boxes on the time controls (S5d):
// the panel is up, no campaign request is in flight, no hiring screen is
// open and the player is not leaving.
bool MapTimeLeadUsable(const FullEngineCoopClientRuntime& runtime) noexcept
{
	CoopSession::CoopCampaignTimeResult time; CoopSession::CoopCampaignActionResult action;
	CoopSession::CoopCampaignHireResult hire;
	bool timePending = false, actionPending = false, hirePending = false;
	(void)runtime.campaignTimeFeedback(time, timePending);
	(void)runtime.campaignActionFeedback(action, actionPending);
	(void)runtime.campaignHireFeedback(hire, hirePending);
	return MapPanelShown && !timePending && !actionPending && !hirePending && !CampaignHireInput.open() &&
		!runtime.selfRetirementPending() && !runtime.retired() && !RetirementConfirmation.pending();
}

// Stock's words about the landing zone in the map's note (pBullseyeStrings).
void ShowMapLandingNote(FullEngineCoopClientMapLanding::Note note, FullEngineCoopClientMapPlot::Sector from,
	FullEngineCoopClientMapPlot::Sector to) noexcept
{
	using Note = FullEngineCoopClientMapLanding::Note;
	if (note == Note::None) return;
	CHAR16 old[128] = {}, place[128] = {}, text[512] = {};
	if (from.valid()) GetSectorIDString(from.x, from.y, 0, old, FALSE);
	if (to.valid()) GetSectorIDString(to.x, to.y, 0, place, FALSE);
	switch (note)
	{
		case Note::Choose: swprintf(text, L"%s", pBullseyeStrings[0]); break;
		case Note::Moved: swprintf(text, pBullseyeStrings[1], place); break;
		case Note::EnemyAirspace: swprintf(text, L"%s", pBullseyeStrings[2]); break;
		case Note::Unchanged: swprintf(text, L"%s", pBullseyeStrings[3]); break;
		case Note::MovedAway: swprintf(text, pBullseyeStrings[4], old, place); break;
		case Note::None: return;
	}
	BeginFullEngineCoopClientMapNote(text, FullEngineCoopClientMessageClock());
}

// The landing zone and the sector's information box follow the server's
// record: a zone that moved and an order it refused have their words here, and
// neither outlives the map, its airspace colours or another box on it.
void SynchronizeMapKnowledge() noexcept
{
	// Read in a sector too: stock names places by what the team knows.
	const CoopSession::CoopCampaignKnowledge* const country = CoopClientCountry();
	(void)CoopClientMapDetails();
	MapKnowledge = MapShown ? country : nullptr;
	const bool boxed = MapBattleShown || MapReinforcementShown || MapCoordinationShown || MapNoticeShown ||
		MapTimeLead.shown() || MapTravelRefusal.shown() ||
		CoopClientMapStart().box() != FullEngineCoopClientMapStart::Box::None;
	if (MapKnowledge == nullptr || boxed)
	{
		MapSectorBox = {};
		MapSectorBoxExitPressed = MapSectorBoxInventoryPressed = false;
	}
	if (!MapShown || boxed || MapPlot.plotting() || CoopClientHelicopterPlotting() ||
		!MapFilters.on(FullEngineCoopClientMapFilter::Airspace)) MapLanding.drop();
	CoopSession::CoopBookAnswer answer;
	const bool answered = CoopClientCountryAnswer(answer);
	if (!MapShown) return;
	if (answered) ShowMapLandingNote(FullEngineCoopClientMapLanding::answered(answer), {}, {});
	const auto moved = MapLanding.observe(MapKnowledge);
	ShowMapLandingNote(moved.note, moved.from, moved.to);
}

// What the team knows of a sector below the ground, or null: they have not been there.
const CoopSession::CoopUndergroundSector* MapUndergroundAt(std::uint8_t x, std::uint8_t y, std::uint8_t level) noexcept
{
	const auto* const known = CoopClientUnderground();
	return known == nullptr ? nullptr :
		CoopSession::FindCoopUnderground(*known, level, CoopSession::CoopCampaignMapSector(x, y));
}

// Stock's sector information box over the map (DisplayTownInfo).
void RenderMapSectorBox() noexcept
{
	static std::array<const wchar_t*, MAX_TOWNS> towns{};
	for (std::size_t town = 0; town < towns.size(); ++town) towns[town] = pTownNames[town];
	FullEngineCoopClientMapSectorBoxView view;
	if (MapShown && MapKnowledge != nullptr) view.sector = MapSectorBox;
	view.knowledge = MapKnowledge;
	// Below the ground stock opens it only where the team has been.
	view.level = MapTeam.selectedSector().z;
	if (view.level && view.sector.valid())
	{
		const CoopSession::CoopUndergroundSector* const below = MapUndergroundAt(view.sector.x, view.sector.y, view.level);
		if (below != nullptr) view.items = below->items;
		else view.sector = {};
	}
	view.campaignMap = MapMilitiaKnown ? &MapMilitiaReplica : nullptr;
	view.mines = MapFilters.on(FullEngineCoopClientMapFilter::Mines);
	if (view.sector.valid() && !view.level)
		try { view.intel = CoopClientMapIntelLines(CoopSession::CoopCampaignMapSector(view.sector.x, view.sector.y)); } catch (...) {}
	view.exitPressed = MapSectorBoxExitPressed;
	view.inventoryPressed = MapSectorBoxInventoryPressed;
	view.texts.towns = towns.data();
	view.texts.townCount = towns.size();
	view.texts.land = pLandTypeStrings;
	view.texts.town = pwTownInfoStrings;
	view.texts.mine = pwMineStrings;
	view.texts.sector = pwMiscSectorStrings;
	view.texts.noFacilities = sFacilitiesStrings[0];
	view.texts.noTraining = New113HAMMessage[19];
	view.texts.inventory = pMapPopUpInventoryText[0];
	view.texts.exit = pMapPopUpInventoryText[1];
	view.texts.money = &FormatMoney;
	RenderFullEngineCoopClientMapSectorBox(view);
	// Nor a box nobody can see.
	if (!GetFullEngineCoopClientMapSectorBoxDrawn().shown) MapSectorBox = {};
}

// The same for the box before the first landing (CoopClientCampaignStart), which
// also leaves every other box and menu on the map alone.
bool MapStartUsable(const FullEngineCoopClientRuntime& runtime) noexcept
{
	return MapTimeLeadUsable(runtime) && !MapReinforcementShown && !MapCoordinationShown && !MapNoticeShown &&
		!MapTimeLead.shown() && !MapTravelRefusal.shown() && !MapPausedShown && !MapAssign.active() &&
		MapContract.state() == FullEngineCoopClientMapContract::State::Closed;
}

// Stock's ETA box (map E1): the plot's route end, stock's 200 ms wait on the
// client's clock, and the server's travel preview for the plotted squad (any
// squad: travel orders are shared too). The model decides when to ask.
void RefreshMapEta(const CoopSession::CoopCampaignStatus& campaign, const CoopSession::CoopCampaignGroups* groups,
	FullEngineCoopClientMapPlot::Sector hovered) noexcept
{
	FullEngineCoopClientRuntime& runtime = GetFullEngineCoopClientRuntime();
	CoopSession::CoopCampaignTravelPreviewResult answered;
	CoopSession::CoopCampaignTravelPreviewRequest pending;
	const bool ready = runtime.travelPreview(answered, pending);
	FullEngineCoopClientMapEta::Frame frame;
	frame.nowMs = FullEngineCoopClientMessageClock();
	frame.sessionEpoch = campaign.sessionEpoch;
	frame.groupsRevision = groups != nullptr ? groups->revision : 0;
	frame.teamRevision = MapTeamKnown ? MapTeamReplica.revision : 0;
	frame.plotting = MapPlot.plotting() && groups != nullptr;
	frame.group = MapPlot.group();
	frame.start = MapPlot.segmentStart();
	frame.wayMinutes = MapPlot.minutes(campaign.worldSeconds / 60);
	frame.end = MapPlot.routeEnd(hovered);
	frame.offMap = !hovered.valid();
	CoopSession::CoopCampaignTravelPreviewRequest ask;
	const bool due = MapEta.update(frame, answered, ask);
	// The server's way to a clicked sector becomes a part of the route; where none
	// leads, stock's words say that the route stays as it was.
	if (MapPlot.pending() && MapEta.end() == frame.end && MapEta.answered())
	{
		if (MapEta.routeKnown()) MapPlot.segment(MapEta.route().data(), MapEta.legMinutes().data(), MapEta.routeCount());
		else
		{
			MapPlot.segmentRefused();
			BeginFullEngineCoopClientMapNote(pMapPlotStrings[2], frame.nowMs);
		}
		return;
	}
	if (!due || !ready ||
		runtime.requestTravelPreview(ask) != CoopSession::FullEngineCoopClientResult::Success ||
		!runtime.travelPreview(answered, pending) || pending.requestId == 0)
		return;
	MapEta.asked(pending.requestId, pending.groupsRevision, frame.teamRevision, frame.nowMs);
}

// Whether the strategic map belongs on the screen now, unless a page lies over it.
bool MapExpected(const FullEngineCoopClientRuntime& runtime, const CoopSession::CoopCampaignStatus* campaign) noexcept
{
	using Phase = FullEngineCoopClientConnectionPhase;
	const Phase phase = runtime.connectionPhase();
	return campaign != nullptr && campaign->phase == CoopSession::CoopCampaignPhase::Strategic &&
		!campaign->meanwhile.id && (phase == Phase::AwaitingBaseline || phase == Phase::Ready) &&
		!runtime.retired() && FullEngineCoopClientStrategicMapReady();
}

// What stock says before a battle with bloodcats (NotifyPlayerOfBloodcatBattle);
// null for any other battle.
const wchar_t* MapBloodcatWords(const CoopSession::CoopCampaignStatus& campaign) noexcept
{
	namespace Code = FullEngineCoopClientMapBattle::Code;
	const auto& arrival = campaign.arrival;
	const bool ambush = arrival.encounterCode == Code::BloodcatAmbush;
	if (!ambush && arrival.encounterCode != Code::EnteringBloodcatLair) return nullptr;
	static CHAR16 words[256];
	CHAR16 sector[128] = {};
	GetSectorIDString(static_cast<INT16>(arrival.x), static_cast<INT16>(arrival.y), 0, sector, ambush ? TRUE : FALSE);
	swprintf(words, pMapErrorString[ambush ? 12 : 13], sector);
	return words;
}

bool MapAutoResolveReady(const CoopSession::CoopCampaignStatus* campaign, bool usable, bool pending) noexcept
{
	return FullEngineCoopClientMapBattle::Shown(campaign) && usable && !pending && campaign->arrival.pendingCount == 1 &&
		CoopClientAutoResolveReady(campaign);
}

// Whether this player may press the panel's buttons, and whether a request is under way.
void CaptureMapBattleUse(const FullEngineCoopClientRuntime& runtime, bool& usable, bool& pending) noexcept;

// What flashes on the map: the battle's sector under the pre-battle panel, or
// the one the campaign's box is about; and, with the mouse in a working
// Retreat button, the ways the squads would go (gfDisplayPotentialRetreatPaths).
CoopClientMapMarks MapMarks(const FullEngineCoopClientRuntime& runtime, const CoopSession::CoopCampaignStatus& campaign,
	const CoopSession::CoopCampaignGroups* groups) noexcept
{
	namespace Battle = FullEngineCoopClientMapBattle;
	CoopClientMapMarks marks;
	marks.groups = groups;
	if (campaign.battleNotice.id && !campaign.battleNotice.z) marks.notice = {campaign.battleNotice.x, campaign.battleNotice.y};
	if (!MapBattleShown || campaign.arrival.z) return marks;
	marks.battle = {campaign.arrival.x, campaign.arrival.y};
	bool usable = false, pending = false;
	CaptureMapBattleUse(runtime, usable, pending);
	const auto retreat = static_cast<std::size_t>(Battle::Button::Retreat);
	marks.retreat = !CoopClientMapBattleGrowing() && Battle::Enabled(&campaign, usable, pending)[retreat] &&
		FullEngineCoopClientMapBattleButtonAt(gusMouseXPos, gusMouseYPos) == retreat;
	return marks;
}

// A merc whose contract is over: stock has them say so and opens their
// contract menu by itself, once. So it does after the gear box's Rehire.
void OpenEndedMapContract(const FullEngineCoopClientRuntime& runtime) noexcept
{
	if (!MapTeamShown || !MapTeamKnown || CoopClientMapBoxShown() || CoopClientVehicleBoxShown() || MapPlot.plotting() ||
		CoopClientHelicopterPlotting() || MapAssign.active() || MapPausedShown ||
		MapTimeLead.shown() || MapTravelRefusal.shown() || MapContract.state() != FullEngineCoopClientMapContract::State::Closed ||
		!MapContractAllowed(runtime) || !FullEngineCoopClientMapContractReady()) return;
	const TacticalEntityId merc = NextCoopClientContractEnd(MapTeamReplica);
	const CoopSession::CoopCampaignTeamMember* const member =
		merc.valid() ? CoopSession::FindCoopCampaignTeamMember(MapTeamReplica, merc) : nullptr;
	if (member == nullptr) return;
	OpenedCoopClientContractEnd(merc);
	for (std::size_t row = 0; row < MapTeam.count(); ++row)
		if (MapTeam.actor(row) == merc) MapTeam.choose(static_cast<std::int32_t>(row));
	FullEngineCoopClientMapTeamRect list{};
	if (FullEngineCoopClientMapTeamRegion(list) && MapTeamRowY(merc, MapContractRowY))
		(void)MapContract.openFor(*member, list.x + list.width, MapContractRowY);
}

void PressMapFilter(FullEngineCoopClientMapFilter filter) noexcept;

const wchar_t* MapTeamNameOf(const TacticalEntityId& merc) noexcept;

// Over a loaded sector the server refuses work stock's menu still offers: where there may
// be enemies stock has not counted, while everybody is on the way out, and for the other
// player's mercs. Told once for each order.
void TellMapWorkRefusal(const FullEngineCoopClientRuntime& runtime) noexcept
{
	static std::uint64_t session = 0, request = 0;
	CoopSession::CoopCampaignActionResult result;
	bool pending = false;
	if (!runtime.campaignActionFeedback(result, pending) || pending ||
		(result.request.sessionEpoch == session && result.request.requestId == request)) return;
	session = result.request.sessionEpoch;
	request = result.request.requestId;
	// Two of the server's DedicatedCoopAssignmentCode.
	constexpr std::uint16_t WorldLoaded = 2, OthersMerc = 11;
	if (!MapView.open() || result.request.action != CoopSession::CoopCampaignAction::SetAssignment ||
		result.outcome != CoopSession::CoopCampaignActionOutcome::NativeRejected) return;
	if (result.nativeDetail == WorldLoaded)
		TellCoopClientMapBox(MapView.battle() ? L"Not while there may be enemies in this sector." : L"That is not possible right now.");
	else if (result.nativeDetail == OthersMerc)
	{
		CHAR16 words[128] = {};
		(std::swprintf)(words, std::size(words), L"%ls belongs to another player.",
			MapTeamNameOf({static_cast<std::uint16_t>(result.request.decision & 0xFFFFu),
				static_cast<std::uint32_t>(result.request.decision >> 16)}));
		TellCoopClientMapBox(words);
	}
}

// The stock strategic map for the map phase (S1): drawn from the replicated
// groups, with the plot's route under the mouse.
bool RenderStrategicMap(const FullEngineCoopClientRuntime& runtime, const CoopSession::CoopCampaignStatus* campaign,
	bool localLeader) noexcept
{
	MapShown = MapExpected(runtime, campaign) && !CampaignHireInput.open();
	CoopSession::CoopCampaignGroups groups;
	const bool haveGroups = MapShown && runtime.campaignGroups(groups) && CoopSession::ValidCoopCampaignGroups(groups) &&
		groups.sessionEpoch == campaign->sessionEpoch;
	SynchronizeMapPlot(haveGroups ? &groups : nullptr, MapShown && MapPlotEnabled(runtime, *campaign));
	if (campaign != nullptr) MapFilters.synchronize(campaign->sessionEpoch);
	// Stock's pre-battle panel (S4a) stands over the map's left side while a
	// prepared battle waits for the players; it turns Teams on as it opens.
	const bool battleWasShown = MapBattleShown;
	MapBattleShown = MapShown && FullEngineCoopClientMapBattle::Shown(campaign) && FullEngineCoopClientMapBattleReady();
	// Stock's box about bloodcats comes before the panel.
	if (HoldCoopClientMapBattle(MapBattleShown ? campaign->arrival.decision : 0, MapBattleShown ? MapBloodcatWords(*campaign) : nullptr))
		MapBattleShown = false;
	if (MapBattleShown && !battleWasShown) MapFilters.battleShown();
	// And the battle's sector is selected, the level below the ground too (InitPreBattleInterface).
	if (MapBattleShown && !battleWasShown)
		MapTeam.selectSector({campaign->arrival.x, campaign->arrival.y, campaign->arrival.z}, false);
	if (!MapBattleShown) MapBattlePressed = FullEngineCoopClientMapBattle::Buttons;
	// Stock's reinforcement question (S4b) asks in a box over the map before
	// the battle is prepared. It is the only box while it stands: the
	// contract and assignment menus close under it.
	MapReinforcementShown = MapShown && FullEngineCoopClientMapBattle::Asking(campaign) && FullEngineCoopClientMapAssignReady();
	if (MapReinforcementShown)
	{
		CloseMapContract();
		CloseMapAssign();
	}
	else MapReinforcementPressed = -1;
	// Stock's question whether squads attack together (wall 2) stands the same way.
	MapCoordinationShown = MapShown && FullEngineCoopClientMapBattle::Coordinating(campaign) && FullEngineCoopClientMapAssignReady();
	if (MapCoordinationShown)
	{
		CloseMapContract();
		CloseMapAssign();
	}
	else MapCoordinationPressed = -1;
	// Stock's notice that a squad has noticed someone (S4c) stands the same way.
	MapNoticeShown = MapShown && FullEngineCoopClientMapBattle::Noticing(campaign) && FullEngineCoopClientMapAssignReady();
	if (MapNoticeShown)
	{
		CloseMapContract();
		CloseMapAssign();
	}
	else MapNoticePressed = -1;
	// Stock's boxes on the time controls (S5d) stand the same way, until what
	// they ask about changes.
	MapTimeLead.synchronize(MapShown ? campaign : nullptr, localLeader, MapTimeLeadUsable(runtime));
	{
		CoopSession::CoopCampaignTimeResult answered;
		bool timePending = false;
		const bool haveTime = runtime.campaignTimeFeedback(answered, timePending);
		OpenedMapTimeLead(MapTimeLead.refused(haveTime ? &answered : nullptr, MapShown ? campaign : nullptr, localLeader,
			MapTimeLeadUsable(runtime) && !MapReinforcementShown && !MapCoordinationShown && !MapNoticeShown));
	}
	if (!FullEngineCoopClientMapAssignReady()) MapTimeLead.close();
	if (MapTimeLead.shown())
	{
		CloseMapContract();
		CloseMapAssign();
	}
	else MapTimeLeadPressed = -1;
	// Stock's box on a travel order the server refused stands the same way, when
	// no other box does.
	{
		CoopSession::CoopCampaignActionResult action;
		bool actionPending = false;
		const bool haveAction = runtime.campaignActionFeedback(action, actionPending);
		MapTravelRefusal.synchronize(haveAction ? &action : nullptr, haveGroups ? &groups : nullptr,
			MapShown && !MapReinforcementShown && !MapCoordinationShown && !MapNoticeShown && !MapTimeLead.shown() &&
				!campaign->meanwhile.id && !campaign->battleNotice.id && !campaign->arrival.decision &&
				FullEngineCoopClientMapAssignReady());
	}
	if (MapTravelRefusal.shown())
	{
		CloseMapContract();
		CloseMapAssign();
	}
	else MapTravelRefusalPressed = -1;
	TellMapWorkRefusal(runtime);
	// Stock's "Game Paused" box (S5c) shows to both players while the time
	// leader's pause stands.
	MapPausedShown = MapShown && campaign->playerPaused;
	ServeCoopClientCampaignStart(MapShown && MapStartUsable(runtime));
	SynchronizeMapTeam(runtime, campaign);
	ShowMapPeople(campaign);
	SendCoopClientMapWays(haveGroups ? &groups : nullptr);
	OpenEndedMapContract(runtime);
	// Stock's militia come from the server's map record (M1b), once it is known for the session.
	MapMilitiaKnown = MapShown && runtime.campaignMap(MapMilitiaReplica) && MapMilitiaReplica.available &&
		MapMilitiaReplica.sessionEpoch == campaign->sessionEpoch;
	SynchronizeMapKnowledge();
	// Stock's move box and militia box, and the squads that box sends off.
	{
		FullEngineCoopClientMapRoutesFrame boxes;
		boxes.shown = MapShown;
		boxes.usable = MapShown && MapContractAllowed(runtime) && !MapReinforcementShown && !MapCoordinationShown &&
			!MapNoticeShown && !MapTimeLead.shown() && !MapTravelRefusal.shown();
		boxes.militia = MapFilters.on(FullEngineCoopClientMapFilter::Militia);
		boxes.groups = haveGroups ? &groups : nullptr;
		boxes.team = MapTeamKnown ? &MapTeamReplica : nullptr;
		boxes.list = &MapTeam;
		boxes.names = &MapTeamNames;
		boxes.ok = pMessageStrings[MSG_OK];
		boxes.yes = pMessageStrings[MSG_YES];
		boxes.no = pMessageStrings[MSG_NO];
		boxes.country = pCountryNames[COUNTRY_NAME];
		SynchronizeFullEngineCoopClientMapRoutes(boxes);
		FullEngineCoopClientMapRoutesStart start;
		// Stock looks once more whether everybody in those squads can travel: the box does
		// not list who lies unconscious (HandleSettingTheSelectedListOfMercs).
		if (TakeFullEngineCoopClientMapRoutesStart(start) &&
			std::all_of(start.groups.begin(), start.groups.end(),
				[](StrategicGroupId squad) { return FullEngineCoopClientMayTravel(squad); }) &&
			StartMapPlot(haveGroups ? &groups : nullptr, std::move(start.groups), MapPlotEnabled(runtime, *campaign)))
		{
			// Stock's map click turns Teams on as the box opens.
			MapFilters.plotStartedOnMap();
			MapTeamPlotStarted(start.leader);
		}
	}
	if (!MapShown)
	{
		MapEta = FullEngineCoopClientMapEta{};
		return false;
	}
	FullEngineCoopClientMapPlot::Sector hovered;
	(void)FullEngineCoopClientMapSectorAt(gusMouseXPos, gusMouseYPos, hovered);
	// Whoever goes below the ground with Airspace on presses it once more, whatever sent
	// them there (ChangeSelectedMapSector).
	if (MapTeam.selectedSector().z && MapFilters.on(FullEngineCoopClientMapFilter::Airspace))
		PressMapFilter(FullEngineCoopClientMapFilter::Airspace);
	// The list's selected sector, flashing under the mouse (S2a).
	const FullEngineCoopClientMapTeam::Sector chosen = MapTeam.selectedSector();
	const FullEngineCoopClientMapPlot::Sector selected{chosen.x, chosen.y};
	const bool yellow = MapPlot.plotting() ||
		MapTeam.sectorYellow(FullEngineCoopClientMessageClock(), hovered.valid() && hovered == selected);
	// The filters' layers (S6a), with stock's town names.
	std::array<const wchar_t*, MAX_TOWNS> townNames{};
	for (std::size_t town = 0; town < townNames.size(); ++town) townNames[town] = pTownNames[town];
	FullEngineCoopClientMapLayers layers;
	layers.teams = MapFilters.on(FullEngineCoopClientMapFilter::Teams);
	layers.towns = MapFilters.on(FullEngineCoopClientMapFilter::Towns);
	layers.townNames = townNames.data();
	layers.townNameCount = townNames.size();
	// The squad boxes come from the team (F2), once it is known for the session.
	layers.team = MapTeamKnown ? &MapTeamReplica : nullptr;
	// Stock's militia boxes with Militia on (M1b), from the session's map record.
	layers.militia = MapFilters.on(FullEngineCoopClientMapFilter::Militia);
	layers.campaignMap = MapMilitiaKnown ? &MapMilitiaReplica : nullptr;
	// And what the team knows of the country, once that record is here.
	layers.country.knowledge = MapKnowledge;
	layers.country.colour = MapFilters.colour();
	layers.country.teams = layers.teams;
	layers.country.militia = layers.militia;
	layers.country.mines = MapFilters.on(FullEngineCoopClientMapFilter::Mines);
	layers.country.items = MapFilters.on(FullEngineCoopClientMapFilter::Items);
	layers.country.movingLanding = MapLanding.choosing();
	layers.country.texts.towns = townNames.data();
	layers.country.texts.townCount = townNames.size();
	layers.country.texts.loyalty = gsLoyalString[0];
	layers.country.texts.samSite = pLandTypeStrings[SAM_SITE];
	layers.country.texts.refuelSite = pLandTypeStrings[REFUEL_SITE];
	layers.country.texts.mineEmpty = pwMineStrings[5];
	layers.country.texts.mineShutDown = pwMineStrings[6];
	layers.country.texts.mineRunningOut = pwMineStrings[7];
	layers.country.texts.money = &FormatMoney;
	layers.routes = FullEngineCoopClientRoutesOnMap();
	layers.levels = {chosen.z, CoopClientUnderground(), layers.country.items, sMapLevelString[0]};
	RefreshMapEta(*campaign, haveGroups ? &groups : nullptr, hovered);
	const CoopClientMapMarks marks = MapMarks(runtime, *campaign, haveGroups ? &groups : nullptr);
	if (marks.retreat) layers.emptied = {marks.battle.x, marks.battle.y};
	RenderFullEngineCoopClientStrategicMap(haveGroups ? &groups : nullptr, MapPlot, hovered, selected, yellow, layers,
		&MapEta);
	// His helicopter and the marks are the surface's.
	if (!chosen.z)
	{
		std::int32_t balance = 0;
		const bool haveBalance = MapContractBalance(runtime, balance);
		RenderCoopClientHelicopter(hovered, MapFilters.on(FullEngineCoopClientMapFilter::Airspace), haveBalance ? &balance : nullptr);
		RenderCoopClientMapMarks(marks);
	}
	return true;
}

// The filter buttons that work (S6a): Towns and Teams, Militia once the
// server's map record is known for the session (M1b), disease, weather and
// intel once their page is, and Mines, Airspace and Items once its record of what
// the team knows is. Until then they are hatched and their keys do nothing. A
// lost record hatches them again and keeps the filter as the player left it;
// all but Militia can always be turned off, as some keep a squad from being
// sent.
bool MapFilterEnabled(FullEngineCoopClientMapFilter filter) noexcept
{
	if (FullEngineCoopClientMapFilters::coloursTheMap(filter))
		return CoopClientMapFilterOffered(filter) && (CoopClientMapColours() != nullptr || MapFilters.on(filter));
	return filter == FullEngineCoopClientMapFilter::Towns || filter == FullEngineCoopClientMapFilter::Teams ||
		(filter == FullEngineCoopClientMapFilter::Militia ? MapMilitiaKnown : MapKnowledge != nullptr || MapFilters.on(filter));
}

void SelectMapLevel(std::int32_t level) noexcept
{
	const FullEngineCoopClientMapTeam::Sector at = MapTeam.selectedSector();
	level = std::clamp<std::int32_t>(level, 0, CoopSession::CoopUndergroundLevels);
	MapTeam.selectSector({at.x, at.y, static_cast<std::uint8_t>(level)}, false);
}

// JumpToLevel: Insert and Delete, and the four places beside the filters. A route being
// plotted ends with it, and over the pre-battle panel the battle's level stays.
void ShowMapLevel(std::int32_t level) noexcept
{
	if (!MapShown || MapBattleShown) return;
	CancelMapPlot();
	SelectMapLevel(level);
}

// A press on a filter's button or key, with stock's rules; a filter stock
// ends a plot with (airspace on, Items on, Militia on) ends the one being
// plotted. Militia on puts up stock's note (ToggleShowMilitiaMode) without
// militia: the training line while someone trains town militia, else the
// no-militia line. Not after ending a plot: stock's abort takes its place in
// the same frame (CheckIfPlottingForCharacterWhileAirCraft), so the note says
// that the destination is unchanged.
void PressMapFilter(FullEngineCoopClientMapFilter filter) noexcept
{
	if (!MapFilterEnabled(filter)) return;
	const bool endedPlot = MapFilters.press(filter) && MapPlot.plotting();
	if (endedPlot) CancelMapPlot();
	// Airspace off, by its own button or another one's, also ends Skyrider's plot (ToggleAirspaceMode).
	if (!MapFilters.on(FullEngineCoopClientMapFilter::Airspace)) CancelCoopClientHelicopterPlot();
	// Airspace on or off, Items and the three other maps on also put the landing zone back
	// (ToggleAirspaceMode, TurnOnAirSpaceMode, TurnOnItemFilterMode, TurnOnWeatherFilterMode).
	if (filter == FullEngineCoopClientMapFilter::Airspace || (MapFilters.on(filter) &&
		(filter == FullEngineCoopClientMapFilter::Items || FullEngineCoopClientMapFilters::coloursTheMap(filter)))) MapLanding.drop();
	// Airspace on shows the surface (TurnOnAirSpaceMode).
	if (filter == FullEngineCoopClientMapFilter::Airspace && MapFilters.on(filter)) SelectMapLevel(0);
	// What the colours mean stock says the first time.
	if (FullEngineCoopClientMapFilters::coloursTheMap(filter) && MapFilters.on(filter))
	{
		static std::array<bool, FullEngineCoopClientMapFilterCount> said{};
		if (!std::exchange(said[static_cast<std::size_t>(filter)], true))
			BeginFullEngineCoopClientMapNote(zMarksMapScreenText[filter == FullEngineCoopClientMapFilter::Disease ? 25
				: filter == FullEngineCoopClientMapFilter::Weather ? 26 : 27], FullEngineCoopClientMessageClock());
	}
	if (endedPlot || filter != FullEngineCoopClientMapFilter::Militia || !MapFilters.on(filter)) return;
	using Note = FullEngineCoopClientMapMilitiaBoxes::Note;
	const Note note = FullEngineCoopClientMapMilitiaBoxes::note(MapMilitiaKnown ? &MapMilitiaReplica : nullptr);
	if (note != Note::None)
		BeginFullEngineCoopClientMapNote(note == Note::Training ? pMapErrorString[28] : zMarksMapScreenText[1],
			FullEngineCoopClientMessageClock());
}

// Stock ends its map message on a filter button's press, Esc or a release
// over the map, but not while a route waits for its confirming click
// (CommonBtnCallbackBtnDownChecks, the map screen's Esc,
// PollLeftButtonInMapView, PollRightButtonInMapView). True when it ended one.
bool EndMapNote() noexcept
{
	if (CoopClientHelicopterConfirming()) return false;
	if (MapPlot.confirming() || !FullEngineCoopClientMapNoteShown(FullEngineCoopClientMessageClock())) return false;
	EndFullEngineCoopClientMapNote(FullEngineCoopClientMapNoteEnd::Input);
	return true;
}

// A left click on the airspace map takes the landing zone on the cursor or
// puts it down (FullEngineCoopClientMapLanding). True when it did.
bool HandleMapLandingClick(FullEngineCoopClientMapPlot::Sector sector) noexcept
{
	const bool open = MapKnowledge != nullptr && IsTheCursorAllowedToHighLightThisSector(sector.x, sector.y) &&
		MapKnowledge->sectors[CoopSession::CoopCampaignMapSector(sector.x, sector.y)].landform != GROUNDBARRIER;
	const auto answer = MapLanding.click(MapKnowledge, sector,
		MapFilters.on(FullEngineCoopClientMapFilter::Airspace) && !MapPlot.plotting() && !MapBattleShown, open);
	ShowMapLandingNote(answer.note, answer.from, answer.to);
	// An order that could not leave moves nothing.
	if (answer.send && !OrderCoopClientLandingZone({answer.from.x, answer.from.y, answer.to.x, answer.to.y}))
		ShowMapLandingNote(FullEngineCoopClientMapLanding::Note::Unchanged, {}, {});
	return answer.taken;
}

// Stock's right click on the map (PollRightButtonInMapView): it selects the
// sector and opens its information box. With Militia on it is the militia box
// (HandleMapClick).
void OpenMapSectorBox(FullEngineCoopClientMapPlot::Sector sector) noexcept
{
	if (MapKnowledge == nullptr || MapKnowledge->justStarted || MapBattleShown ||
		MapFilters.on(FullEngineCoopClientMapFilter::Militia) ||
		!IsTheCursorAllowedToHighLightThisSector(sector.x, sector.y)) return;
	const std::uint8_t level = MapTeam.selectedSector().z;
	MapTeam.selectSector({sector.x, sector.y, level}, false);
	if (level && MapUndergroundAt(sector.x, sector.y, level) == nullptr) return;
	MapSectorBox = sector;
}

// While the box is open stock's screen mask takes every click: Exit, any
// other click and Esc close it, and nothing else happens
// (AssignmentScreenMaskBtnCallback, MapTownMineExitButtonCallBack).
bool HandleMapSectorBoxInput(const InputAtom& event) noexcept
{
	const auto& drawn = GetFullEngineCoopClientMapSectorBoxDrawn();
	if (!MapSectorBox.valid() || !drawn.shown) return false;
	const std::uint16_t kind = event.usEvent;
	const bool release = kind == LEFT_BUTTON_UP || kind == RIGHT_BUTTON_UP;
	const bool escape = kind == KEY_DOWN && event.usParam == ESC;
	const auto x = static_cast<std::int32_t>(_EvMouseX(&event)), y = static_cast<std::int32_t>(_EvMouseY(&event));
	if (kind == LEFT_BUTTON_DOWN)
	{
		MapSectorBoxExitPressed = drawn.onExit(x, y);
		MapSectorBoxInventoryPressed = drawn.onInventory(x, y);
	}
	else if (release || escape)
	{
		// MapTownMineInventoryButtonCallBack.
		if (kind == LEFT_BUTTON_UP && MapSectorBoxInventoryPressed && drawn.onInventory(x, y))
			(void)OpenCoopClientSectorInventory({MapSectorBox.x, MapSectorBox.y, MapTeam.selectedSector().z});
		MapSectorBox = {};
		MapSectorBoxExitPressed = MapSectorBoxInventoryPressed = false;
	}
	return release || escape || kind == LEFT_BUTTON_DOWN || kind == RIGHT_BUTTON_DOWN;
}

// Stock's answer to a route (RandomAwakeSelectedMercConfirmsStrategicMove): somebody of
// the squad who is awake.
void AnswerMapRoute(const CoopSession::CoopCampaignGroups* groups, StrategicGroupId squad) noexcept
{
	static std::array<std::uint16_t, CoopSession::MaximumCoopCampaignTeamMembers> awake;
	std::size_t count = 0;
	for (std::size_t index = 0; MapTeamKnown && index < MapTeamReplica.memberCount && count < awake.size(); ++index)
	{
		const CoopSession::CoopCampaignTeamMember& member = MapTeamReplica.members[index];
		StrategicGroupId group{};
		if (member.life >= OKLIFE && !member.asleep && !member.vehicleActor && !member.epc &&
			MapTeamSquadOf(groups, member.actor, group) && group == squad) awake[count++] = member.profile;
	}
	SayCoopClientOkOnMap(awake.data(), count);
}

// Stock's right click while a route is plotted (CancelOrShortenPlottedPath): on the
// squad's own sector the route ends, on a sector of it the rest is cut off, and
// elsewhere the squad keeps the route it had.
void HandleMapPlotRightClick(FullEngineCoopClientMapPlot::Sector sector) noexcept
{
	using Answer = FullEngineCoopClientMapPlot::Answer;
	// The end of a route is an order: it waits for the answer to the last one.
	if (sector == MapPlot.from() && FullEngineCoopClientMapRoutesWaiting()) return;
	const auto click = MapPlot.rightClick(sector);
	if (click.answer == Answer::Cleared && click.hadRoute && !SendFullEngineCoopClientMapRoute(click, MapPlotGroups))
	{
		// The server never hears of it: the squad keeps its route.
		EndMapPlotWith(pMapPlotStrings[2]);
		return;
	}
	EndMapPlotWith(pMapPlotStrings[click.answer == Answer::Cleared ? 3 : click.answer == Answer::Shortened ? 4 : 2]);
}

// AnyMovableCharsInOrBetweenThisSector, for a sector below the ground: who sleeps or lies
// unconscious there counts too.
bool MapHasMovers(FullEngineCoopClientMapPlot::Sector sector, std::uint8_t level) noexcept
{
	if (!MapTeamKnown) return false;
	for (std::size_t row = 0; row < MapTeam.count(); ++row)
	{
		const CoopSession::CoopCampaignTeamMember* const member = MapTeam.member(MapTeamReplica, row);
		if (member != nullptr && member->x == sector.x && member->y == sector.y && member->z == level && member->life &&
			!member->vehicleActor && member->assignment != IN_TRANSIT && member->assignment != ASSIGNMENT_POW &&
			member->assignment != ASSIGNMENT_MINIEVENT && member->assignment != ASSIGNMENT_REBELCOMMAND) return true;
	}
	return false;
}

// Stock's map clicks (S1): the first left click on a sector selects it, the next opens
// the move box there; while a route is plotted a left click adds to it and confirms, a
// right click shortens or cancels. The confirming click sends one squad that stood there
// with the campaign's travel order, and every other route with an order of its own.
void HandleMapClick(FullEngineCoopClientRuntime& runtime, const InputAtom& event,
	const CoopSession::CoopCampaignStatus* campaign, const CoopSession::CoopCampaignGroups* groups) noexcept
{
	if (!MapShown || campaign == nullptr) return;
	FullEngineCoopClientMapPlot::Sector clicked;
	const bool overMap = FullEngineCoopClientMapSectorAt(static_cast<std::int32_t>(_EvMouseX(&event)),
		static_cast<std::int32_t>(_EvMouseY(&event)), clicked);
	// A right click first puts back the landing zone on the cursor, in stock's words.
	if (overMap && event.usEvent == RIGHT_BUTTON_UP && MapLanding.choosing())
	{
		ShowMapLandingNote(MapLanding.cancel(), {}, {});
		return;
	}
	// A release over the map ends stock's map message and does nothing else
	// (M1b), unless it puts the landing zone down.
	if (overMap && EndMapNote() && !MapLanding.choosing()) return;
	// The landing zone right under Skyrider: stock asks which of the two was meant. Below the
	// ground neither of them is there.
	const bool airspace = MapFilters.on(FullEngineCoopClientMapFilter::Airspace) && !MapTeam.selectedSector().z;
	if (overMap && event.usEvent != RIGHT_BUTTON_UP && !MapLanding.choosing() && !MapPlot.plotting() && MapPlotEnabled(runtime, *campaign) &&
		airspace && FullEngineCoopClientMapLanding::movable(MapKnowledge, clicked) &&
		AskCoopClientHelicopterOrLanding(clicked)) return;
	// While Skyrider is plotted for, the map's clicks are his; with the airspace
	// shown a click on his helicopter starts that.
	if (overMap && !MapLanding.choosing() && MapPlotEnabled(runtime, *campaign) && ClickCoopClientHelicopter(clicked,
		event.usEvent == RIGHT_BUTTON_UP, airspace && !MapPlot.plotting())) return;
	// Off the map a right click only ends the plot, and the note with it (M1b).
	if (event.usEvent == RIGHT_BUTTON_UP && !overMap)
	{
		CancelMapPlot();
		return;
	}
	if (!overMap) return;
	const FullEngineCoopClientMapPlot::Sector sector = clicked;
	// The landing zone's two clicks do not select a sector.
	if (event.usEvent != RIGHT_BUTTON_UP && HandleMapLandingClick(sector)) return;
	const bool sameSession = groups != nullptr && CoopSession::ValidCoopCampaignGroups(*groups) &&
		groups->sessionEpoch == campaign->sessionEpoch;
	// Stock's click on a sector selects it (its yellow box), unless a route is being plotted (S2a).
	const FullEngineCoopClientMapTeam::Sector before = MapTeam.selectedSector();
	const bool wasSelected = before.x == sector.x && before.y == sector.y;
	const bool allowed = IsTheCursorAllowedToHighLightThisSector(sector.x, sector.y);
	// With an item on the cursor every click opens the inventory of the sector it is in.
	const CoopSession::CoopPoolSector owner = CoopClientMapInventoryHeldFrom();
	if (event.usEvent != RIGHT_BUTTON_UP && allowed && !MapPlot.plotting() && owner.any())
	{
		if (!MapFilters.on(FullEngineCoopClientMapFilter::Items)) PressMapFilter(FullEngineCoopClientMapFilter::Items);
		(void)OpenCoopClientSectorInventory(owner);
		return;
	}
	if (!MapPlot.plotting() && allowed) MapTeam.selectSector({sector.x, sector.y, before.z}, false);
	// A plot that can no longer go ends through the Screen's helper, not inside the click.
	SynchronizeMapPlot(sameSession ? groups : nullptr, MapPlotEnabled(runtime, *campaign));
	if (event.usEvent == RIGHT_BUTTON_UP)
	{
		// Without a route stock's right click opens the militia of the town with Militia on,
		// and else what the team knows of the sector.
		if (MapPlot.plotting()) HandleMapPlotRightClick(sector);
		else if (before.z && MapFilters.on(FullEngineCoopClientMapFilter::Militia)) return;
		else if (MapFilters.on(FullEngineCoopClientMapFilter::Militia)) (void)OpenFullEngineCoopClientMilitiaBox(sector);
		else OpenMapSectorBox(sector);
		return;
	}
	// With Items on stock's click opens what lies there.
	if (!MapPlot.plotting() && allowed && MapFilters.on(FullEngineCoopClientMapFilter::Items))
	{
		(void)OpenCoopClientSectorInventory({sector.x, sector.y, before.z});
		return;
	}
	// With Items or Militia on, or in airspace, stock's click on the map does
	// something else than start a merc's route (S6a).
	if (!MapPlot.plotting() && !MapFilters.mapClickMayPlot()) return;
	if (!MapPlot.plotting() && before.z)
	{
		// Nobody travels from under the ground.
		if (wasSelected && MapHasMovers(sector, before.z)) TellCoopClientMapBox(pMapErrorString[1]);
		return;
	}
	if (!MapPlot.plotting())
	{
		// A click on the battle shows stock's small panel.
		if (MapView.battle() && MapView.here(sector.x, sector.y, 0))
		{
			MapView.openPanel();
			return;
		}
		if (wasSelected && MapPlotEnabled(runtime, *campaign) && OpenFullEngineCoopClientMoveBox(sector,
			static_cast<std::int32_t>(_EvMouseX(&event)), static_cast<std::int32_t>(_EvMouseY(&event))))
			MapFilters.plotStartedOnMap();
		return;
	}
	// The confirming click is an order: it waits for the answer to the last one.
	if (MapPlot.confirms(sector) && FullEngineCoopClientMapRoutesWaiting()) return;
	const auto click = MapPlot.leftClick(sameSession ? groups : nullptr, sector, MapPlotEnabled(runtime, *campaign));
	if (click.answer != FullEngineCoopClientMapPlot::Answer::Send) return;
	if (sameSession && MapTeamKnown && MapView.emptiedBy(*groups, MapTeamReplica, MapPlotGroups.data(), MapPlotGroups.size()))
	{
		AskToLeaveForMapRoute(click);
		return;
	}
	EndMapPlotWith(pMapPlotStrings[1]);
	// The campaign's travel order is for a map without a sector.
	if (MapView.open() || !click.simple || MapPlotGroups.size() > 1)
	{
		if (SendFullEngineCoopClientMapRoute(click, MapPlotGroups)) AnswerMapRoute(groups, click.group);
		else EndMapPlotWith(pMapPlotStrings[2]);
		return;
	}
	CoopSession::CoopCampaignActionRequest request;
	request.action = CoopSession::CoopCampaignAction::Travel;
	request.group = click.group;
	request.destinationX = click.destination.x;
	request.destinationY = click.destination.y;
	LastSendResult = runtime.requestCampaignAction(request);
	HaveSendResult = LastSendResult != CoopSession::FullEngineCoopClientResult::Success;
	LastSendWorldGeneration = 0;
	if (!HaveSendResult) AnswerMapRoute(groups, click.group);
}

// Whether an order of this player on the map still waits for its answer.
bool MapOrderPending(const FullEngineCoopClientRuntime& runtime) noexcept
{
	CoopSession::CoopCampaignTimeResult time; CoopSession::CoopCampaignActionResult action;
	CoopSession::CoopCampaignHireResult hire;
	bool timePending = false, actionPending = false, hirePending = false;
	(void)runtime.campaignTimeFeedback(time, timePending);
	(void)runtime.campaignActionFeedback(action, actionPending);
	(void)runtime.campaignHireFeedback(hire, hirePending);
	return timePending || actionPending || hirePending;
}

// Whether the local player may use the map's time controls now: the ready
// time leader with nothing holding the clock (FullEngineCoopClientMapTimeAllowed),
// no campaign request in flight, and, as stock's AllowedToTimeCompress, no
// open menu or prompt and no route being plotted.
bool MapTimeAllowed(const FullEngineCoopClientRuntime& runtime, const CoopSession::CoopCampaignStatus& campaign,
	bool localLeader) noexcept
{
	return MapPanelShown && FullEngineCoopClientMapTimeAllowed(campaign, localLeader,
			MapOrderPending(runtime), MapPlot.plotting() || CoopClientHelicopterPlotting()) &&
		!CampaignHireInput.open() && !MapTimeLead.shown() && !MapTravelRefusal.shown() && !FullEngineCoopClientMapRoutesBusy() &&
		MapContract.state() == FullEngineCoopClientMapContract::State::Closed && !MapAssign.active() &&
		!runtime.selfRetirementPending() &&
		!runtime.retired() && !RetirementConfirmation.pending();
}

bool MapTimeControlEnabled(FullEngineCoopClientMapPanelHit control, const CoopSession::CoopCampaignStatus& campaign,
	bool allowed) noexcept
{
	switch (control)
	{
		case FullEngineCoopClientMapPanelHit::Faster: return FullEngineCoopClientMapTime::fasterEnabled(campaign, allowed);
		case FullEngineCoopClientMapPanelHit::Slower: return FullEngineCoopClientMapTime::slowerEnabled(campaign, allowed);
		case FullEngineCoopClientMapPanelHit::Speed: return allowed;
		// Stock's clock region pauses and unpauses (PauseOfClockBtnCallback).
		case FullEngineCoopClientMapPanelHit::Clock: return allowed;
		default: return false;
	}
}

// What stock's exit buttons under the map (S3e) act on: the campaign's
// groups, economy and AIM offers, whether this player may act at all, and
// whether a campaign request is in flight.
struct MapExitInputs
{
	CoopSession::CoopCampaignGroups groups;
	CoopSession::CoopCampaignEconomy economy;
	CoopSession::CoopCampaignAimQuotes quotes;
	bool haveGroups = false, haveEconomy = false, haveQuotes = false, usable = false, pending = false;
};

MapExitInputs CaptureMapExitInputs(const FullEngineCoopClientRuntime& runtime) noexcept
{
	MapExitInputs inputs;
	inputs.haveGroups = runtime.campaignGroups(inputs.groups);
	inputs.haveEconomy = runtime.campaignEconomy(inputs.economy);
	inputs.haveQuotes = runtime.campaignAimQuotes(inputs.quotes);
	CoopSession::CoopCampaignTimeResult time; CoopSession::CoopCampaignActionResult action;
	CoopSession::CoopCampaignHireResult hire;
	bool timePending = false, actionPending = false, hirePending = false;
	(void)runtime.campaignTimeFeedback(time, timePending);
	(void)runtime.campaignActionFeedback(action, actionPending);
	(void)runtime.campaignHireFeedback(hire, hirePending);
	inputs.usable = !runtime.selfRetirementPending() && !runtime.retired() && !RetirementConfirmation.pending();
	inputs.pending = timePending || actionPending || hirePending;
	return inputs;
}

// Whether the player may be in the laptop: nothing else asks for them. What
// closes it is what opens over stock's laptop, or takes the player out of it.
bool LaptopMayShow(const FullEngineCoopClientRuntime& runtime, const CoopSession::CoopCampaignStatus& campaign) noexcept
{
	return campaign.phase == CoopSession::CoopCampaignPhase::Strategic && !campaign.arrival.decision &&
		!CoopClientPlayerWanted(campaign) && !campaign.campaignComplete && !runtime.selfRetirementPending() &&
		!runtime.retired();
}

// Stock's own laptop has the screen and the input while it is open
// (CoopClientStockScreens.h), over a loaded sector too as long as its map view stays open.
// False: the map, or the battle, goes on.
bool RunStockLaptop(const FullEngineCoopClientRuntime& runtime) noexcept
{
	if (!CoopClientStockScreenOpen()) return false;
	CoopSession::CoopCampaignStatus status;
	bool leader = false;
	// The view over a sector leaves the questions out of what the map sees. Nor while a box of
	// the co-op pages waits: whether to go back to an older save.
	if (!MapView.laptop() || CoopClientPageOpen() || !runtime.campaignStatus(status, leader) || CoopClientPlayerWanted(status) ||
		!MapCampaignStatus(runtime, status, leader) || !LaptopMayShow(runtime, status))
	{
		CloseCoopClientStockScreen();
		return false;
	}
	MapCharacterPressed = CoopClientMapCharacterPart::None;
	// The Esc that ends the laptop is not for the map behind it, which it would leave.
	MapEscapeRests = FullEngineCoopClientMessageClock() + 1000;
	// Several squads that were stopped still stop one after the other.
	CoopSession::CoopCampaignGroups groups;
	SendCoopClientMapWays(runtime.campaignGroups(groups) ? &groups : nullptr);
	return RunCoopClientStockScreen();
}

// Over a loaded sector: the map's yellow box is on it, or on none yet.
bool LoadedSectorSelected() noexcept
{
	const FullEngineCoopClientMapTeam::Sector selected = MapTeam.selectedSector();
	return !selected.x || MapView.here(selected.x, selected.y, selected.z);
}

// Whether each exit button works now. Laptop opens stock's laptop and
// Tactical has the server load the selected squad's sector, for any ready
// player, as the server allows; Options opens stock's own screen
// (CoopClientPages.h). Stock disables an exit the same way when it may not
// leave the map (AllowedToExitFromMapscreenTo).
std::array<bool, FullEngineCoopClientMapExitCount> MapExitsEnabled(const FullEngineCoopClientRuntime& runtime,
	const CoopSession::CoopCampaignStatus& campaign) noexcept
{
	std::array<bool, FullEngineCoopClientMapExitCount> enabled{};
	MapExitInputs inputs = CaptureMapExitInputs(runtime);
	const bool laptop = inputs.usable && MapView.laptop() && LaptopMayShow(runtime, campaign) && CoopClientMirrorComplete();
	// Over a loaded sector Tactical goes back to it, and Laptop and Options open as anywhere.
	// The rest first leaves the sector, which a battle does not allow: stock's button is dead
	// then with another sector selected.
	if (MapView.open())
	{
		enabled[static_cast<std::size_t>(FullEngineCoopClientMapExit::Laptop)] = laptop && (!TextHiringPanel || !inputs.pending);
		enabled[static_cast<std::size_t>(FullEngineCoopClientMapExit::Tactical)] = LoadedSectorSelected() ||
			(!MapView.battle() && CampaignActionInput.tacticalAvailable(
				&campaign, inputs.haveGroups ? &inputs.groups : nullptr, inputs.usable, inputs.pending));
		enabled[static_cast<std::size_t>(FullEngineCoopClientMapExit::Options)] = inputs.usable &&
			CoopClientPageAllowed(CoopClientPage::Options);
		return enabled;
	}
	enabled[static_cast<std::size_t>(FullEngineCoopClientMapExit::Laptop)] = TextHiringPanel
		? CampaignHireInput.laptopAvailable(&campaign, inputs.haveEconomy ? &inputs.economy : nullptr,
			inputs.haveQuotes ? &inputs.quotes : nullptr, inputs.usable, inputs.pending)
		: laptop;
	enabled[static_cast<std::size_t>(FullEngineCoopClientMapExit::Tactical)] = CampaignActionInput.tacticalAvailable(
		&campaign, inputs.haveGroups ? &inputs.groups : nullptr, inputs.usable && !CampaignHireInput.open(), inputs.pending);
	enabled[static_cast<std::size_t>(FullEngineCoopClientMapExit::Options)] = inputs.usable && !CampaignHireInput.open() &&
		CoopClientPageAllowed(CoopClientPage::Options);
	return enabled;
}

void CaptureMapBattleUse(const FullEngineCoopClientRuntime& runtime, bool& usable, bool& pending) noexcept
{
	const MapExitInputs inputs = CaptureMapExitInputs(runtime);
	usable = inputs.usable;
	pending = inputs.pending;
}

std::size_t MapExitIndex(FullEngineCoopClientMapPanelHit hit) noexcept
{
	using Hit = FullEngineCoopClientMapPanelHit;
	return hit == Hit::Laptop ? 0 : hit == Hit::Tactical ? 1 : hit == Hit::Options ? 2 : FullEngineCoopClientMapExitCount;
}

// Stock's exits end what was begun on the map.
void EndMapMenus() noexcept
{
	CancelMapPlot();
	CloseMapContract();
	CloseMapAssign();
	// The landing zone on the cursor and the sector's information box go without a word.
	MapLanding.drop();
	MapSectorBox = {};
	MapSectorBoxExitPressed = false;
}

void OpenMapLaptop() noexcept
{
	if (OpenCoopClientLaptop()) EndMapMenus();
}

// An exit button released over the button it was pressed on (S3e), as
// stock's BtnLaptopCallback and BtnTacticalCallback act on the release.
// Leaving the map ends a route being plotted, as in stock. Without a plot
// the map's note stays until the map goes (M1b): stock's exit buttons leave
// the message to EndMapScreen, so a Tactical request the server refuses
// keeps it.
void HandleMapExit(FullEngineCoopClientRuntime& runtime, FullEngineCoopClientMapPanelHit exit,
	const CoopSession::CoopCampaignStatus& campaign) noexcept
{
	MapExitInputs inputs = CaptureMapExitInputs(runtime);
	if (MapView.open())
	{
		const std::size_t button = MapExitIndex(exit);
		if (button >= FullEngineCoopClientMapExitCount || !MapExitsEnabled(runtime, campaign)[button]) return;
		if (exit == FullEngineCoopClientMapPanelHit::Laptop)
		{
			// The hiring panel of the older checks lies on the campaign's own map only.
			const FullEngineCoopClientMapView::Wish laptop{};
			if (TextHiringPanel) AskToLeaveForMap(&laptop);
			else OpenMapLaptop();
			return;
		}
		if (exit == FullEngineCoopClientMapPanelHit::Options)
		{
			(void)OpenCoopClientPage(CoopClientPage::Options, false);
			return;
		}
		const auto other = LoadedSectorSelected()
			? std::nullopt : CampaignActionInput.tactical(&campaign, inputs.haveGroups ? &inputs.groups : nullptr,
				inputs.usable, inputs.pending);
		if (other) AskToLeaveForMapOrder(*other);
		else CloseMapView();
		return;
	}
	if (exit == FullEngineCoopClientMapPanelHit::Laptop)
	{
		if (!MapExitsEnabled(runtime, campaign)[static_cast<std::size_t>(FullEngineCoopClientMapExit::Laptop)]) return;
		if (!TextHiringPanel) OpenMapLaptop();
		else if (CampaignHireInput.laptop(&campaign, inputs.haveEconomy ? &inputs.economy : nullptr,
			inputs.haveQuotes ? &inputs.quotes : nullptr, inputs.usable, inputs.pending)) EndMapMenus();
		return;
	}
	if (exit == FullEngineCoopClientMapPanelHit::Options)
	{
		(void)OpenCoopClientPage(CoopClientPage::Options, false);
		return;
	}
	if (exit != FullEngineCoopClientMapPanelHit::Tactical) return;
	const auto request = CampaignActionInput.tactical(&campaign, inputs.haveGroups ? &inputs.groups : nullptr,
		inputs.usable && !CampaignHireInput.open(), inputs.pending);
	if (!request) return;
	CancelMapPlot();
	LastSendResult = runtime.requestCampaignAction(*request);
	HaveSendResult = LastSendResult != CoopSession::FullEngineCoopClientResult::Success;
	LastSendWorldGeneration = 0;
}

// Stock's pre-battle panel (S4a): RenderPBHeader's header for the encounter,
// the battle's sector and counts, the two merc lists in stock's texts
// (GetSoldierConditionInfo's condition and percentages for the mercs in the
// battle; the team list's columns for the others), and the three buttons.
std::array<MapTeamRowText, FullEngineCoopClientMapBattleMostRows> MapBattleInvolvedTexts{}, MapBattleUninvolvedTexts{};

const wchar_t* MapBattleHeaderText(FullEngineCoopClientMapBattle::Header header) noexcept
{
	using Header = FullEngineCoopClientMapBattle::Header;
	switch (header)
	{
		case Header::Invasion: return gpStrategicString[STR_PB_ENEMYINVASION_HEADER];
		case Header::Encounter: return gpStrategicString[STR_PB_ENEMYENCOUNTER_HEADER];
		case Header::Ambush: return gpStrategicString[STR_PB_ENEMYAMBUSH_HEADER];
		case Header::EnteringEnemySector: return gpStrategicString[STR_PB_ENTERINGENEMYSECTOR_HEADER];
		case Header::CreatureAttack: return gpStrategicString[STR_PB_CREATUREATTACK_HEADER];
		case Header::BloodcatAmbush: return gpStrategicString[STR_PB_BLOODCATAMBUSH_HEADER];
		case Header::EnteringBloodcatLair: return gpStrategicString[STR_PB_ENTERINGBLOODCATLAIR_HEADER];
		case Header::InvasionAirdrop: return gpStrategicString[STR_PB_ENEMYINVASION_AIRDROP_HEADER];
		case Header::BloodcatRaid: return gpStrategicString[STR_PB_BLOODCATRAID_HEADER];
		case Header::ZombieRaid: return gpStrategicString[STR_PB_ZOMBIERAID_HEADER];
		case Header::BanditRaid: return gpStrategicString[STR_PB_BANDITRAID_HEADER];
		case Header::None: break;
	}
	return L"";
}

const wchar_t* MapBattleFoesText(FullEngineCoopClientMapBattle::Foes foes) noexcept
{
	using Foes = FullEngineCoopClientMapBattle::Foes;
	switch (foes)
	{
		case Foes::Creatures: return gpStrategicString[STR_PB_CREATURES];
		case Foes::Bloodcats: return gpStrategicString[STR_PB_BLOODCATS];
		case Foes::Zombies: return gpStrategicString[STR_PB_ZOMBIES];
		case Foes::Bandits: return gpStrategicString[STR_PB_BANDITS];
		case Foes::Enemies: break;
	}
	return gpStrategicString[STR_PB_ENEMIES];
}

// Stock's help for the panel's buttons (PrepareNativePreBattleActions).
const wchar_t* MapBattleHelpText(FullEngineCoopClientMapBattle::Button button, const CoopSession::CoopCampaignStatus& campaign,
	const MapExitInputs& inputs) noexcept
{
	namespace Battle = FullEngineCoopClientMapBattle;
	const auto& arrival = campaign.arrival;
	// Over a battle under way stock has other sentences for them.
	if (MapView.panel() && button != Battle::Button::AutoResolve)
		return gzNonPersistantPBIText[button == Battle::Button::Retreat ? 0 : 1];
	if (MapView.panel()) return gpStrategicString[STR_PB_DISABLED_AUTORESOLVE_FASTHELP];
	if (button == Battle::Button::GoToSector) return gpStrategicString[STR_PB_GOTOSECTOR_FASTHELP];
	if (button == Battle::Button::AutoResolve)
		switch (Battle::AutoResolveHelpOf(arrival.encounterCode))
		{
			case Battle::AutoResolveHelp::Disabled: return gpStrategicString[STR_PB_DISABLED_AUTORESOLVE_FASTHELP];
			case Battle::AutoResolveHelp::NotInAmbush: return gzNonPersistantPBIText[3];
			case Battle::AutoResolveHelp::Works: return gpStrategicString[STR_PB_AUTORESOLVE_FASTHELP];
		}
	if (!arrival.nativeRetreat) return gzNonPersistantPBIText[9];
	std::size_t squads = 0;
	for (std::size_t index = 0; inputs.haveGroups && index < inputs.groups.groupCount && index < inputs.groups.groups.size(); ++index)
	{
		const auto& group = inputs.groups.groups[index];
		if (!group.betweenSectors && group.x == arrival.x && group.y == arrival.y && group.z == arrival.z) ++squads;
	}
	return gpStrategicString[squads > 1 ? STR_BP_RETREATPLURAL_FASTHELP : STR_BP_RETREATSINGLE_FASTHELP];
}

// The panel's buttons that work. Over a battle under way only the way back to it does: it
// asks nobody, and stock lets nobody retreat from the map then. Nor does the server take a
// battle out of the players' hands that they are fighting.
std::array<bool, FullEngineCoopClientMapBattle::Buttons> MapBattleEnabled(const CoopSession::CoopCampaignStatus* campaign,
	const MapExitInputs& inputs) noexcept
{
	namespace Battle = FullEngineCoopClientMapBattle;
	if (MapView.panel()) return {false, true, false};
	auto enabled = Battle::Enabled(campaign, inputs.usable, inputs.pending);
	enabled[static_cast<std::size_t>(Battle::Button::AutoResolve)] = MapAutoResolveReady(campaign, inputs.usable, inputs.pending);
	return enabled;
}

// Stock's name of the battle's sector. The client has stock's name tables and its script
// for the sectors under the ground, but not the campaign's visited flags.
void MapBattleSectorName(const CoopSession::CoopCampaignArrival& arrival, CHAR16 (&name)[128]) noexcept
{
	try { GetSectorIDString(arrival.x, arrival.y, static_cast<INT8>(arrival.z), name, std::size(name), TRUE); }
	catch (...) { name[0] = L'\0'; }
	if (!name[0]) (std::swprintf)(name, std::size(name), L"%ls%ls%ls", MapTeamRowName(arrival.y), MapTeamColumnName(arrival.x),
		MapTeamLevelName(arrival.z));
}

void RenderMapBattle(const FullEngineCoopClientRuntime& runtime, const CoopSession::CoopCampaignStatus* campaign) noexcept
{
	namespace Battle = FullEngineCoopClientMapBattle;
	using List = FullEngineCoopClientMapTeam;
	if (!MapBattleShown || !Battle::Shown(campaign))
	{
		(void)BeginCoopClientMapBattle(0, {}, {});
		RenderFullEngineCoopClientMapBattle(nullptr);
		return;
	}
	const auto& arrival = campaign->arrival;
	// Stock's panel grows out of the battle's sector when it comes up.
	FullEngineCoopClientMapBattleRect room;
	(void)FullEngineCoopClientMapBattlePanelRect(room);
	const bool growing = BeginCoopClientMapBattle(arrival.decision, {arrival.x, arrival.y},
		{room.x + room.width - 1 - Battle::Width, room.y, Battle::Width, room.height - 1});
	static FullEngineCoopClientMapBattleView view;
	view = {};
	const Battle::Header header = Battle::HeaderOf(arrival.encounterCode);
	// Over the battle itself it is stock's panel for one that is under way.
	view.header = MapView.panel() ? gzNonPersistantPBIText[8] : MapBattleHeaderText(header);
	view.blink = MapView.panel() || Battle::Blinks(header);
	view.blinkWhite = Battle::BlinkWhite(FullEngineCoopClientMessageClock());
	view.location = gpStrategicString[STR_PB_LOCATION];
	view.foes = MapBattleFoesText(Battle::FoesOf(arrival.encounterCode));
	view.mercs = gpStrategicString[STR_PB_MERCS];
	view.militia = gpStrategicString[STR_PB_MILITIA];
	view.none = gpStrategicString[STR_PB_NONE];
	view.buttonText = {gpStrategicString[STR_PB_AUTORESOLVE_BTN], gpStrategicString[STR_PB_GOTOSECTOR_BTN],
		gpStrategicString[STR_PB_RETREATMERCS_BTN]};
	// "Sector" and stock's detailed sector name.
	static wchar_t sector[160];
	CHAR16 name[128] = {};
	MapBattleSectorName(arrival, name);
	(std::swprintf)(sector, 160, L"%ls %ls", gpStrategicString[STR_PB_SECTOR], name);
	view.sector = sector;
	view.enemiesKnown = arrival.enemiesKnown;
	view.enemies = arrival.enemies;
	view.involvedMercs = arrival.involvedMercs;
	view.militiaCount = arrival.militia;
	const Battle::Lists lists = Battle::ListsOf(campaign, MapTeamKnown ? &MapTeamReplica : nullptr);
	view.listsKnown = lists.known;
	const std::uint32_t minutes = campaign->worldSeconds / 60;
	view.involvedCount = (std::min)(lists.involvedCount, view.involved.size());
	for (std::size_t row = 0; row < view.involvedCount; ++row)
	{
		const std::size_t index = lists.involved[row];
		const auto& member = MapTeamReplica.members[index];
		MapTeamRowText& text = MapBattleInvolvedTexts[row];
		MapTeamCopy(text.name, MapTeamNames[index].data());
		MapTeamAssignmentText(member, text.assignment);
		auto& line = view.involved[row];
		line.name = text.name.data();
		line.assignment = text.assignment.data();
		line.condition = member.condition <= CoopSession::CoopCampaignMostCondition ? pConditionStrings[member.condition] : L"";
		line.health = Battle::HealthPercent(member);
		line.breath = member.breath;
	}
	view.uninvolvedCount = (std::min)(lists.uninvolvedCount, view.uninvolved.size());
	for (std::size_t row = 0; row < view.uninvolvedCount; ++row)
	{
		const std::size_t index = lists.uninvolved[row];
		const auto& member = MapTeamReplica.members[index];
		MapTeamRowText& text = MapBattleUninvolvedTexts[row];
		MapTeamCopy(text.name, MapTeamNames[index].data());
		MapTeamAssignmentText(member, text.assignment);
		MapTeamLocationText(member, text.location);
		MapTeamDestinationText(member, text.destination);
		MapTeamDepartureText(List::DepartureOf(member, minutes, MapTeam.contractFlash()), text.departure);
		auto& line = view.uninvolved[row];
		line.name = text.name.data();
		line.assignment = text.assignment.data();
		line.location = text.location.data();
		line.destination = text.destination.data();
		line.departure = text.departure.data();
	}
	const MapExitInputs inputs = CaptureMapExitInputs(runtime);
	view.enabled = MapBattleEnabled(campaign, inputs);
	for (std::size_t button = 0; button < Battle::Buttons; ++button) view.pressed[button] = MapBattlePressed == button;
	view.scroll = CoopClientMapBattleScroll().offset(Battle::WantedListHeight(view.involvedCount, view.uninvolvedCount),
		FullEngineCoopClientMapBattleListRoom());
	RenderFullEngineCoopClientMapBattle(&view);
	EndCoopClientMapBattle();
	const std::size_t over = FullEngineCoopClientMapBattleButtonAt(gusMouseXPos, gusMouseYPos);
	FullEngineCoopClientMapBattleRect button;
	if (!growing && over < Battle::Buttons && FullEngineCoopClientMapBattleButtonRect(static_cast<Battle::Button>(over), button))
		WantCoopClientHelp(MapBattleHelpText(static_cast<Battle::Button>(over), *campaign, inputs), button.x, button.y);
}

// A press of a panel's button, with the mouse or with stock's key for it.
void PressMapBattle(FullEngineCoopClientRuntime& runtime, std::size_t pressed, const CoopSession::CoopCampaignStatus* campaign,
	const MapExitInputs& inputs) noexcept
{
	namespace Battle = FullEngineCoopClientMapBattle;
	if (MapView.panel())
	{
		// The battle this player only looked away from: nothing goes to the server.
		if (pressed == static_cast<std::size_t>(Battle::Button::GoToSector)) CloseMapView();
		return;
	}
	if (pressed == static_cast<std::size_t>(Battle::Button::AutoResolve))
	{
		if (MapAutoResolveReady(campaign, inputs.usable, inputs.pending)) BeginCoopClientAutoResolve(*campaign);
		return;
	}
	const auto request = Battle::Press(static_cast<Battle::Button>(pressed), campaign, inputs.usable, inputs.pending);
	if (!request) return;
	// Where stock lets the player place the squad, the sector waits for that.
	if (request->action == CoopSession::CoopCampaignAction::EnterArrivalSpread)
	{
		BeginCoopPlacement(request->decision);
		return;
	}
	LastSendResult = runtime.requestCampaignAction(*request);
	HaveSendResult = LastSendResult != CoopSession::FullEngineCoopClientResult::Success;
	LastSendWorldGeneration = 0;
}

// Stock's keys over the panel: A, E and R press its buttons, Page Up and Page
// Down scroll the lists. The other keys stay the map's.
bool HandleMapBattleKey(FullEngineCoopClientRuntime& runtime, const InputAtom& event,
	const CoopSession::CoopCampaignStatus* campaign) noexcept
{
	namespace Battle = FullEngineCoopClientMapBattle;
	if (event.usEvent != KEY_DOWN || !Battle::Shown(campaign)) return false;
	if (event.usParam == PGUP || event.usParam == PGDN)
	{
		const Battle::Lists lists = Battle::ListsOf(campaign, MapTeamKnown ? &MapTeamReplica : nullptr);
		CoopClientMapBattleScroll().page(event.usParam == PGUP, Battle::WantedListHeight(lists.involvedCount, lists.uninvolvedCount),
			FullEngineCoopClientMapBattleListRoom());
		return true;
	}
	Battle::Button button = Battle::Button::Retreat;
	switch (event.usParam)
	{
		case 'a':
			if ((event.usKeyState & (ALT_DOWN | CTRL_DOWN)) != 0) return false;
			button = Battle::Button::AutoResolve;
			break;
		case 'e': button = Battle::Button::GoToSector; break;
		case 'r': break;
		default: return false;
	}
	PressMapBattle(runtime, static_cast<std::size_t>(button), campaign, CaptureMapExitInputs(runtime));
	return true;
}

// The panel's mouse (S4a): a working button presses on button-down and acts
// on release over it, as stock's buttons; the blanket takes every other
// click over the panel, and the map takes none while it stands (stock's
// fDisableMapInterfaceDueToBattle). The bottom panel's message list still
// scrolls; its time controls and exits are disabled during the battle.
bool HandleMapBattleMouse(FullEngineCoopClientRuntime& runtime, const InputAtom& event,
	const CoopSession::CoopCampaignStatus* campaign) noexcept
{
	namespace Battle = FullEngineCoopClientMapBattle;
	const std::uint16_t kind = event.usEvent;
	// Stock takes no input while the panel grows.
	if (CoopClientMapBattleGrowing()) return kind != KEY_UP;
	if (HandleMapBattleKey(runtime, event, campaign)) return true;
	if (kind != LEFT_BUTTON_DOWN && kind != LEFT_BUTTON_UP && kind != LEFT_BUTTON_REPEAT && kind != RIGHT_BUTTON_DOWN &&
		kind != RIGHT_BUTTON_UP && kind != RIGHT_BUTTON_REPEAT && kind != MOUSE_WHEEL_UP && kind != MOUSE_WHEEL_DOWN)
		return false;
	const auto x = static_cast<std::int32_t>(_EvMouseX(&event)), y = static_cast<std::int32_t>(_EvMouseY(&event));
	const std::size_t button = FullEngineCoopClientMapBattleButtonAt(x, y);
	const MapExitInputs inputs = CaptureMapExitInputs(runtime);
	const auto enabled = MapBattleEnabled(campaign, inputs);
	if (kind == LEFT_BUTTON_DOWN && button < Battle::Buttons)
	{
		MapBattlePressed = enabled[button] ? button : Battle::Buttons;
		return true;
	}
	if (kind == LEFT_BUTTON_UP && MapBattlePressed < Battle::Buttons)
	{
		const std::size_t pressed = MapBattlePressed;
		MapBattlePressed = Battle::Buttons;
		if (pressed == button) PressMapBattle(runtime, pressed, campaign, inputs);
		return true;
	}
	if (FullEngineCoopClientMapBattleOver(x, y)) return true;
	return FullEngineCoopClientMapPanelAt(x, y) == FullEngineCoopClientMapPanelHit::None;
}

// A YES/NO box's keys and mouse, as stock's message box takes them: Y or
// Enter answers YES, N or Esc NO, and a button acts on release over the
// button it pressed on. 0 is YES, 1 NO, -1 no answer yet.
std::int32_t MapYesNoAnswer(const InputAtom& event, std::int32_t& held) noexcept
{
	const std::uint16_t kind = event.usEvent;
	const auto x = static_cast<std::int32_t>(_EvMouseX(&event)), y = static_cast<std::int32_t>(_EvMouseY(&event));
	if (kind == KEY_DOWN && (event.usParam == ENTER || event.usParam == 'y')) return 0;
	if (kind == KEY_DOWN && (event.usParam == ESC || event.usParam == 'n')) return 1;
	if (kind == LEFT_BUTTON_DOWN) held = FullEngineCoopClientMapAssignMessageButtonAt(x, y);
	else if (kind == LEFT_BUTTON_UP)
	{
		const std::int32_t pressed = held;
		held = -1;
		if (pressed >= 0 && pressed == FullEngineCoopClientMapAssignMessageButtonAt(x, y)) return pressed;
	}
	return -1;
}

// The reinforcement question's answer (S4b). The box takes every other key
// and click while it stands. Either player may answer; the server takes the
// first answer.
bool HandleMapReinforcementInput(FullEngineCoopClientRuntime& runtime, const InputAtom& event,
	const CoopSession::CoopCampaignStatus* campaign) noexcept
{
	if (!MapReinforcementShown || !GetFullEngineCoopClientMapAssignDrawn().message) return false;
	const std::int32_t answer = MapYesNoAnswer(event, MapReinforcementPressed);
	if (answer < 0) return true;
	const MapExitInputs inputs = CaptureMapExitInputs(runtime);
	const auto request = FullEngineCoopClientMapBattle::Answer(answer == 0, campaign, inputs.usable, inputs.pending);
	if (request)
	{
		LastSendResult = runtime.requestCampaignAction(*request);
		HaveSendResult = LastSendResult != CoopSession::FullEngineCoopClientResult::Success;
		LastSendWorldGeneration = 0;
	}
	return true;
}

// The coordination question's answer (wall 2), taken the same way.
bool HandleMapCoordinationInput(FullEngineCoopClientRuntime& runtime, const InputAtom& event,
	const CoopSession::CoopCampaignStatus* campaign) noexcept
{
	if (!MapCoordinationShown || !GetFullEngineCoopClientMapAssignDrawn().message) return false;
	const std::int32_t answer = MapYesNoAnswer(event, MapCoordinationPressed);
	if (answer < 0) return true;
	const MapExitInputs inputs = CaptureMapExitInputs(runtime);
	const auto request = FullEngineCoopClientMapBattle::Coordinate(answer == 0, campaign, inputs.usable, inputs.pending);
	if (request)
	{
		LastSendResult = runtime.requestCampaignAction(*request);
		HaveSendResult = LastSendResult != CoopSession::FullEngineCoopClientResult::Success;
		LastSendWorldGeneration = 0;
	}
	return true;
}

// Stock's notice box (S4c) takes the keys stock's message box gives it: on
// the OK box Enter, Esc, n and o answer OK; on the Continue/Stop box Enter
// continues and only a click stops. A button acts on release over the button
// it pressed on. The box takes every other key and click while it stands.
// Either player may answer; the server takes the first answer.
bool HandleMapNoticeInput(FullEngineCoopClientRuntime& runtime, const InputAtom& event,
	const CoopSession::CoopCampaignStatus* campaign) noexcept
{
	if (!MapNoticeShown || campaign == nullptr || !GetFullEngineCoopClientMapAssignDrawn().message) return false;
	const std::uint16_t kind = event.usEvent;
	const auto x = static_cast<std::int32_t>(_EvMouseX(&event)), y = static_cast<std::int32_t>(_EvMouseY(&event));
	const bool end = campaign->arrival.finalDestination;
	std::int32_t answer = -1;  // 0 OK or Continue, 1 Stop
	if (kind == KEY_DOWN && (event.usParam == ENTER ||
		(end && (event.usParam == ESC || event.usParam == 'n' || event.usParam == 'o')))) answer = 0;
	else if (kind == LEFT_BUTTON_DOWN) MapNoticePressed = FullEngineCoopClientMapAssignMessageButtonAt(x, y);
	else if (kind == LEFT_BUTTON_UP)
	{
		const std::int32_t pressed = MapNoticePressed;
		MapNoticePressed = -1;
		if (pressed >= 0 && pressed == FullEngineCoopClientMapAssignMessageButtonAt(x, y)) answer = pressed;
	}
	if (answer < 0) return true;
	const MapExitInputs inputs = CaptureMapExitInputs(runtime);
	const auto request = FullEngineCoopClientMapBattle::Notice(answer == 0, campaign, inputs.usable, inputs.pending);
	if (request)
	{
		LastSendResult = runtime.requestCampaignAction(*request);
		HaveSendResult = LastSendResult != CoopSession::FullEngineCoopClientResult::Success;
		LastSendWorldGeneration = 0;
		// Stock's Stop also selects the sector the squad stops in (the
		// callback's ChangeSelectedMapSector, under its highlight rule).
		const auto& arrival = campaign->arrival;
		if (answer == 1 && !HaveSendResult && IsTheCursorAllowedToHighLightThisSector(arrival.x, arrival.y))
			MapTeam.selectSector({arrival.x, arrival.y, arrival.z}, MapPlot.plotting());
	}
	return true;
}

// One of stock's map time controls: the arrows, the speed text, Space, + and
// -. As stock's CommonTimeCompressionChecks, while a route is being plotted
// the control only cancels the plot.
void HandleMapTime(FullEngineCoopClientRuntime& runtime, FullEngineCoopClientMapTime::Control control,
	const CoopSession::CoopCampaignStatus& campaign, bool localLeader) noexcept
{
	if (MapPlot.plotting() || CoopClientHelicopterPlotting())
	{
		CancelMapPlot();
		return;
	}
	// Stock starts no time over an open sector inventory; time that runs can always be stopped.
	if (!FullEngineCoopClientMapTime::running(campaign) && CoopClientMapInventoryHoldsTime()) return;
	// Before the first landing letting time run is what lands the team, as in stock.
	if (PressCoopClientMapStart(control, MapStartUsable(runtime))) return;
	if (MapView.open())
	{
		// Time only runs with nobody in a sector: stock shows the battle that is under
		// way, and out of a won sector everybody leaves first.
		FullEngineCoopClientMapView::Wish wish;
		wish.kind = FullEngineCoopClientMapView::Wish::Kind::Time;
		wish.control = control;
		if (MapView.battle()) MapView.openPanel();
		else AskToLeaveForMap(localLeader ? &wish : nullptr);
		return;
	}
	MapTime.dropStop();
	if (localLeader && MapOrderPending(runtime))
	{
		MapTime.keepStop(control, campaign);
		return;
	}
	const auto request = MapTime.request(control, campaign, MapTimeAllowed(runtime, campaign, localLeader));
	if (!request) return;
	LastSendResult = runtime.requestCampaignTime(*request);
	HaveSendResult = LastSendResult != CoopSession::FullEngineCoopClientResult::Success;
	LastSendWorldGeneration = 0;
}

// Every frame: a stop that had to wait for the answer to an earlier order.
void SendKeptMapStop(FullEngineCoopClientRuntime& runtime) noexcept
{
	CoopSession::CoopCampaignStatus campaign;
	bool localLeader = false;
	if (!runtime.campaignStatus(campaign, localLeader) || !localLeader ||
		campaign.phase != CoopSession::CoopCampaignPhase::Strategic)
	{
		MapTime.dropStop();
		return;
	}
	const bool pending = MapOrderPending(runtime);
	const auto request = MapTime.keptStop(campaign, !pending && MapTimeAllowed(runtime, campaign, localLeader), pending);
	if (!request) return;
	LastSendResult = runtime.requestCampaignTime(*request);
	HaveSendResult = LastSendResult != CoopSession::FullEngineCoopClientResult::Success;
	LastSendWorldGeneration = 0;
}

// Every frame until it has happened: stock begins a campaign at the laptop.
void OpenMapStartLaptop(FullEngineCoopClientRuntime& runtime) noexcept
{
	CoopSession::CoopCampaignStatus campaign;
	bool localLeader = false;
	if (!CoopClientMapStart().wantsLaptop() || !MapStartUsable(runtime) || !runtime.campaignStatus(campaign, localLeader))
		return;
	HandleMapExit(runtime, FullEngineCoopClientMapPanelHit::Laptop, campaign);
	if (CampaignHireInput.open() || CoopClientStockScreenOpen()) CoopClientMapStartLaptopOpened();
}

// Every frame: a hire the server refused only because something else had changed.
void RepeatRefusedHire(FullEngineCoopClientRuntime& runtime) noexcept
{
	CoopSession::CoopCampaignStatus campaign; CoopSession::CoopCampaignEconomy economy; CoopSession::CoopCampaignAimQuotes quotes;
	CoopSession::CoopCampaignHireResult result;
	bool localLeader = false, hirePending = false;
	const bool haveCampaign = runtime.campaignStatus(campaign, localLeader);
	const bool haveEconomy = runtime.campaignEconomy(economy), haveQuotes = runtime.campaignAimQuotes(quotes);
	const bool haveResult = runtime.campaignHireFeedback(result, hirePending);
	const auto hire = CampaignHireInput.again(haveResult ? &result : nullptr, haveCampaign ? &campaign : nullptr,
		haveEconomy ? &economy : nullptr, haveQuotes ? &quotes : nullptr,
		!runtime.selfRetirementPending() && !runtime.retired() && !RetirementConfirmation.pending(), MapOrderPending(runtime));
	if (!hire) return;
	LastSendResult = runtime.requestCampaignHire(hire->profile, hire->days, hire->buyGear);
	HaveSendResult = LastSendResult != CoopSession::FullEngineCoopClientResult::Success;
	LastSendWorldGeneration = 0;
}

bool SendMapTeamAction(FullEngineCoopClientRuntime& runtime, const CoopSession::CoopCampaignActionRequest& request) noexcept;

// The route that had to wait until everybody was on the map.
void SendMapWishRoute(const FullEngineCoopClientRuntime& runtime, const FullEngineCoopClientMapWish& wish) noexcept
{
	bool sent = false;
	try
	{
		sent = SendFullEngineCoopClientMapRoute(wish.route,
			std::vector<StrategicGroupId>(wish.squads.begin(), wish.squads.begin() + wish.squadCount));
	}
	catch (...) {}
	EndMapPlotWith(pMapPlotStrings[sent ? 1 : 2]);
	static CoopSession::CoopCampaignGroups groups; // off the stack
	if (sent && runtime.campaignGroups(groups)) AnswerMapRoute(&groups, wish.route.group);
}

// Every frame on the map: what the player wanted there while a sector still had to be
// left (AskToLeaveForMap), once the map can take it.
void ServeMapWish(FullEngineCoopClientRuntime& runtime) noexcept
{
	using Wish = FullEngineCoopClientMapView::Wish;
	if (!MapView.going() || !MapView.wish()) return;
	CoopSession::CoopCampaignActionResult answer;
	bool pending = false, localLeader = false;
	if (runtime.campaignActionFeedback(answer, pending) && !pending &&
		answer.request.action == CoopSession::CoopCampaignAction::ReturnToMap &&
		answer.outcome != CoopSession::CoopCampaignActionOutcome::Applied)
	{
		// Nobody leaves; the map's status says why.
		MapView.stay();
		return;
	}
	CoopSession::CoopCampaignStatus campaign;
	const Wish::Kind kind = MapView.wish()->kind;
	const bool ready = !MapView.open() && runtime.campaignStatus(campaign, localLeader) && MapPanelShown &&
		(kind == Wish::Kind::Time ? MapTimeAllowed(runtime, campaign, localLeader) : kind != Wish::Kind::Laptop
			? MapPlotEnabled(runtime, campaign) : MapExitsEnabled(runtime, campaign)[MapExitIndex(FullEngineCoopClientMapPanelHit::Laptop)]);
	const std::optional<Wish> wish = MapView.take(ready, FullEngineCoopClientMessageClock());
	if (!wish) return;
	if (kind == Wish::Kind::Time) HandleMapTime(runtime, wish->control, campaign, localLeader);
	else if (kind == Wish::Kind::Laptop) HandleMapExit(runtime, FullEngineCoopClientMapPanelHit::Laptop, campaign);
	else if (kind == Wish::Kind::Route) SendMapWishRoute(runtime, *wish);
	else (void)SendMapTeamAction(runtime, wish->order);
}

// Stock's paused game (S5c): while the time leader's pause stands, that
// player's every key unpauses (GetMapKeyboardInput's first check) and the
// screen mask takes every click, a left button's release unpausing
// (ScreenMaskForGamePauseBtnCallBack). Key releases go on, as in stock. The
// other player sees the box but keeps the map: only the leader runs time.
bool HandleMapPausedInput(FullEngineCoopClientRuntime& runtime, const InputAtom& event,
	const CoopSession::CoopCampaignStatus* campaign, bool localLeader) noexcept
{
	if (!MapPausedShown || campaign == nullptr || !campaign->playerPaused || !localLeader || event.usEvent == KEY_UP)
		return false;
	if (event.usEvent == KEY_DOWN || event.usEvent == LEFT_BUTTON_UP)
		HandleMapTime(runtime, FullEngineCoopClientMapTime::Control::Pause, *campaign, localLeader);
	return true;
}

// A box on the time controls opened (S5d): as stock's message box, it ends
// the map's route plot and stock's menus.
void OpenedMapTimeLead(bool opened) noexcept
{
	if (!opened) return;
	MapTimeLeadPressed = -1;
	CancelMapPlot();
	CloseMapContract();
	CloseMapAssign();
}

// Stock's boxes on the time controls (S5d) take every key and click while
// they stand, as stock's message box does: Enter or Y answers YES and Esc or
// N answers NO; on the OK box Enter, Esc, N and O all answer OK. A button
// acts on release over the button it pressed on. Only YES sends anything:
// the time-lead transfer, which the server decides.
bool HandleMapTimeLeadInput(FullEngineCoopClientRuntime& runtime, const InputAtom& event,
	const CoopSession::CoopCampaignStatus* campaign, bool localLeader) noexcept
{
	if (!MapTimeLead.shown() || !GetFullEngineCoopClientMapAssignDrawn().message) return false;
	const std::uint16_t kind = event.usEvent;
	const auto x = static_cast<std::int32_t>(_EvMouseX(&event)), y = static_cast<std::int32_t>(_EvMouseY(&event));
	const bool question = MapTimeLead.question();
	std::int32_t answer = -1;  // 0 YES or OK, 1 NO
	if (kind == KEY_DOWN && (event.usParam == ENTER || (question && event.usParam == 'y'))) answer = 0;
	else if (kind == KEY_DOWN && (event.usParam == ESC || event.usParam == 'n' || (!question && event.usParam == 'o')))
		answer = question ? 1 : 0;
	else if (kind == LEFT_BUTTON_DOWN) MapTimeLeadPressed = FullEngineCoopClientMapAssignMessageButtonAt(x, y);
	else if (kind == LEFT_BUTTON_UP)
	{
		const std::int32_t pressed = MapTimeLeadPressed;
		MapTimeLeadPressed = -1;
		if (pressed >= 0 && pressed == FullEngineCoopClientMapAssignMessageButtonAt(x, y)) answer = pressed;
	}
	if (answer < 0) return true;
	MapTimeLeadPressed = -1;
	const auto request = MapTimeLead.answer(answer == 0, campaign, localLeader, MapTimeLeadUsable(runtime));
	if (request)
	{
		LastSendResult = runtime.requestCampaignAction(*request);
		HaveSendResult = LastSendResult != CoopSession::FullEngineCoopClientResult::Success;
		LastSendWorldGeneration = 0;
	}
	return true;
}

// Stock's box on a refused travel order takes every key and click while it
// stands: Enter, Esc, N and O answer OK, as does a click on its button.
bool HandleMapTravelRefusalInput(const InputAtom& event) noexcept
{
	if (!MapTravelRefusal.shown() || !GetFullEngineCoopClientMapAssignDrawn().message) return false;
	const std::uint16_t kind = event.usEvent;
	const auto x = static_cast<std::int32_t>(_EvMouseX(&event)), y = static_cast<std::int32_t>(_EvMouseY(&event));
	bool ok = kind == KEY_DOWN &&
		(event.usParam == ENTER || event.usParam == ESC || event.usParam == 'n' || event.usParam == 'o');
	if (kind == LEFT_BUTTON_DOWN) MapTravelRefusalPressed = FullEngineCoopClientMapAssignMessageButtonAt(x, y);
	else if (kind == LEFT_BUTTON_UP)
	{
		ok = MapTravelRefusalPressed >= 0 && MapTravelRefusalPressed == FullEngineCoopClientMapAssignMessageButtonAt(x, y);
		MapTravelRefusalPressed = -1;
	}
	if (ok) MapTravelRefusal.close();
	return true;
}

// The tactical view replaces the strategic map: a plot, a pressed time
// control or the map's prompt never outlives it.
void LeaveMapForTactical(const TacticalWorldSnapshot* snapshot) noexcept
{
	MapShown = false;
	MapPlot.cancel();
	MapPanelShown = false;
	MapPanelPressed = FullEngineCoopClientMapPanelHit::None;
	RenderFullEngineCoopClientMapPrompt(nullptr, {}, 0);
	EndFullEngineCoopClientMapNote(FullEngineCoopClientMapNoteEnd::Hidden);
	// The team list rebuilds when the map opens again, as stock's map screen entry does.
	MapTeamOpen = MapTeamShown = false;
	MapTeamPressed = -1;
	ShowMapPeople(nullptr);
	MapNotesTold = false;
	// Stock's contract and assignment menus and their boxes close with the map (S2b, S2c).
	CloseMapContract();
	RenderFullEngineCoopClientMapContractMenu(nullptr);
	RenderFullEngineCoopClientMapContractQuestion(nullptr);
	// The assignment menu of a loaded sector is the same one and stays (SectorAssign).
	if (!SectorAssign)
	{
		CloseMapAssign();
		RenderFullEngineCoopClientMapAssign(nullptr);
		// The tactical view's own box (11.24) is stock's same message box, which
		// it releases itself; this runs every tactical frame.
		if (!TacticalBoxDrawn) RenderFullEngineCoopClientMapAssignMessage(nullptr);
	}
	SynchronizeFullEngineCoopClientMapRoutes({});
	RenderFullEngineCoopClientMapRoutes();
	MapPausedShown = false;
	RenderFullEngineCoopClientMapPaused(false);
	MapTimeLead.close();
	MapTimeLeadPressed = -1;
	MapTravelRefusal.close();
	MapTravelRefusalPressed = -1;
	// So do the landing zone's click and the sector's information box.
	MapLanding.drop();
	MapSectorBox = {};
	MapSectorBoxExitPressed = false;
	RenderFullEngineCoopClientMapSectorBox({});
	(void)HoldCoopClientMapBattle(0, nullptr);
	if (snapshot == nullptr) return;
	const TacticalSectorSnapshot& sector = snapshot->sector();
	if (sector.loaded && sector.x >= 1 && sector.x <= 16 && sector.y >= 1 && sector.y <= 16 && sector.z >= 0)
		MapTeamTacticalSector = {static_cast<std::uint8_t>(sector.x), static_cast<std::uint8_t>(sector.y),
			static_cast<std::uint8_t>(sector.z)};
}

// A merc packed as the campaign actions address him.
std::uint64_t MapTeamDecision(TacticalEntityId merc) noexcept
{
	return static_cast<std::uint64_t>(merc.slot) | (static_cast<std::uint64_t>(merc.incarnation) << 16);
}

// Stock's map takes these with a sector loaded too, and so does the server
// (CoopCampaignActionWorksOverASector).
bool SendMapTeamAction(FullEngineCoopClientRuntime& runtime, const CoopSession::CoopCampaignActionRequest& request) noexcept
{
	LastSendResult = runtime.requestCampaignAction(request);
	HaveSendResult = LastSendResult != CoopSession::FullEngineCoopClientResult::Success;
	LastSendWorldGeneration = 0;
	return !HaveSendResult;
}

// A contract menu choice; the server checks it again
// (ExtendDedicatedCoopContract, DismissDedicatedCoopMerc). False when the
// choice should have gone out and did not (a request still in flight).
bool SendMapContract(FullEngineCoopClientRuntime& runtime, const FullEngineCoopClientMapContract::Choice& choice) noexcept
{
	if (!choice.send) return true;
	// Stock asks where the gear goes before the merc leaves: the server puts that question to
	// this player next (Ja2/CoopClientMapBoxes.h).
	if (choice.dismiss && CoopClientMapState()) return AskCoopClientDismissal(choice.merc);
	if (!choice.dismiss)
	{
		const CoopClientMapGroupSent group = SendCoopClientMapGroupContract(choice.merc, choice.length, MapTeamReplica);
		if (group != CoopClientMapGroupSent::Alone) return group == CoopClientMapGroupSent::Sent;
	}
	CoopSession::CoopCampaignActionRequest request;
	request.action = choice.dismiss ? CoopSession::CoopCampaignAction::DismissMerc
		: CoopSession::CoopCampaignAction::ExtendContract;
	request.decision = MapTeamDecision(choice.merc);
	request.destinationX = choice.dismiss ? 0 : choice.length;
	return SendMapTeamAction(runtime, request);
}

// The menu's or the question's answer: one the client could not send (its
// result line says why) leaves the menu or the question up for another try.
void AnswerMapContract(FullEngineCoopClientRuntime& runtime, const FullEngineCoopClientMapContract& before,
	const FullEngineCoopClientMapContract::Choice& choice) noexcept
{
	if (!SendMapContract(runtime, choice)) MapContract = before;
}

// The name the team list shows for a merc.
const wchar_t* MapTeamNameOf(const TacticalEntityId& merc) noexcept
{
	for (std::size_t index = 0; index < MapTeamReplica.memberCount && index < MapTeamNames.size(); ++index)
		if (MapTeamReplica.members[index].actor == merc) return MapTeamNames[index].data();
	return L"";
}

// Stock's box about a merc who cannot go to sleep or get up just now
// (CanCharacterSleep, CanCharacterBeAwakened); null when a click works.
const wchar_t* MapSleepRefusalText(const CoopSession::CoopCampaignTeamMember& member) noexcept
{
	using Why = CoopSession::CoopMapSleepRefusal;
	const CoopSession::CoopMapState* const map = CoopClientMapState();
	const CoopSession::CoopMapSleeper* const sleeper = map ? map->sleeper(member.actor) : nullptr;
	if (sleeper == nullptr) return nullptr;
	if (sleeper->why == Why::EnemiesInSector) return Message[STR_SECTOR_NOT_CLEARED];
	static CHAR16 words[256];
	swprintf(words, zMarksMapScreenText[sleeper->why == Why::NotTired ? 4 : sleeper->why == Why::OnTheMove ? 5
		: sleeper->why == Why::TooTired ? 6 : 7], MapTeamNameOf(member.actor));
	return words;
}

// Stock's click in the sleep column (TeamListSleepRegionBtnCallBack): a merc
// whose sleep can change goes to sleep or wakes up, and so do the others who are
// selected with them, also when this one says why not (the co-op assignment codes
// 7 rest and 8 wake; the server runs stock's SetMercAsleep or SetMercAwake,
// after its own rule that nobody between sectors changes assignment, which
// also holds a passenger of a moving vehicle stock would let sleep).
void SendMapSleep(FullEngineCoopClientRuntime& runtime, const CoopSession::CoopCampaignTeamMember& member) noexcept
{
	constexpr std::uint8_t Rest = 7, Wake = 8;
	const wchar_t* const why = MapSleepRefusalText(member);
	if (why != nullptr) TellCoopClientMapBox(why);
	else if (!member.sleepChangeable) return;
	if (SendCoopClientMapGroupAssignment(member.actor, member.asleep ? Wake : Rest, 0) != CoopClientMapGroupSent::Alone || why != nullptr)
		return;
	CoopSession::CoopCampaignActionRequest request;
	request.action = CoopSession::CoopCampaignAction::SetAssignment;
	request.decision = MapTeamDecision(member.actor);
	request.destinationX = member.asleep ? Wake : Rest;
	SendMapTeamAction(runtime, request);
}

// The same choice in a loaded sector, where the campaign's own assignment order does not
// reach: an order of the battle menus' chapter.
bool SendSectorAssign(const FullEngineCoopClientMapAssign::Choice& choice) noexcept
{
	// The dead are dismissed from the map.
	if (choice.kind == FullEngineCoopClientMapAssign::Kind::Remove) return true;
	try
	{
		CoopSession::CoopBookWriter order;
		CoopSession::WriteCoopSectorAssign(order, {choice.merc, static_cast<std::uint8_t>(choice.kind), choice.stat});
		return SendCoopClientBookOrder(CoopSession::CoopSectorAssignOrder, order);
	}
	catch (...) { return false; }
}

// An assignment menu choice (the co-op assignment codes: 1 squad with the
// squad + 1, 2 doctor, 3 patient, 4 repair, 5 train self with stock's stat +
// 1, 6 train militia with 1 for the player's yes to the fee, 9 unescort); the
// server checks it again (DedicatedCoopAssignment). False when the choice should
// have gone out and did not (a request still in flight).
bool SendMapAssign(FullEngineCoopClientRuntime& runtime, const FullEngineCoopClientMapAssign::Choice& choice) noexcept
{
	if (!choice.send()) return true;
	if (SectorAssign) return SendSectorAssign(choice);
	CoopSession::CoopCampaignActionRequest request;
	request.decision = MapTeamDecision(choice.merc);
	if (choice.kind == FullEngineCoopClientMapAssign::Kind::Remove)
	{
		request.action = CoopSession::CoopCampaignAction::DismissMerc;
		return SendMapTeamAction(runtime, request);
	}
	const CoopClientMapGroupSent group =
		SendCoopClientMapGroupAssignment(choice.merc, static_cast<std::uint8_t>(choice.kind), choice.stat);
	if (group != CoopClientMapGroupSent::Alone) return group == CoopClientMapGroupSent::Sent;
	request.action = CoopSession::CoopCampaignAction::SetAssignment;
	request.destinationX = static_cast<std::uint8_t>(choice.kind);
	request.destinationY = choice.stat;
	return SendMapTeamAction(runtime, request);
}

// Stock's contract menu (S2b) sits over everything. Its "Are you sure?" takes
// all input, as stock's message box screen does: Enter or y answers YES, Esc
// or n NO, and a button acts on release over the button it was pressed on.
// The menu takes every click and the wheel (ContractMenuBtnCallback on its
// lines, the screen mask's AssignmentScreenMaskBtnCallback elsewhere), and
// Esc closes it.
bool HandleMapContractInput(FullEngineCoopClientRuntime& runtime, const InputAtom& event) noexcept
{
	const std::uint16_t kind = event.usEvent;
	const auto x = static_cast<std::int32_t>(_EvMouseX(&event)), y = static_cast<std::int32_t>(_EvMouseY(&event));
	if (MapContract.state() == FullEngineCoopClientMapContract::State::Closed) return false;
	if (!MapContractAllowed(runtime))
	{
		CloseMapContract();
		return false;
	}
	const FullEngineCoopClientMapContract before = MapContract;
	if (MapContract.confirming())
	{
		if (kind == KEY_DOWN && (event.usParam == ESC || event.usParam == 'n')) (void)MapContract.answer(false);
		else if (kind == KEY_DOWN && (event.usParam == ENTER || event.usParam == 'y'))
			AnswerMapContract(runtime, before, MapContract.answer(true));
		else if (kind == LEFT_BUTTON_DOWN) MapContractPressed = FullEngineCoopClientMapContractQuestionButtonAt(x, y);
		else if (kind == LEFT_BUTTON_UP)
		{
			const std::int32_t pressed = MapContractPressed;
			MapContractPressed = -1;
			if (pressed >= 0 && pressed == FullEngineCoopClientMapContractQuestionButtonAt(x, y))
				AnswerMapContract(runtime, before, MapContract.answer(pressed == 0));
		}
		if (!MapContract.confirming()) MapContractPressed = -1;
		return true;
	}
	if (!MapContract.open()) return false;
	if (kind == KEY_DOWN && event.usParam == ESC)
	{
		MapContract.close();
		return true;
	}
	if (kind == MOUSE_WHEEL_UP || kind == MOUSE_WHEEL_DOWN) return true;
	if (kind != LEFT_BUTTON_DOWN && kind != LEFT_BUTTON_UP && kind != RIGHT_BUTTON_DOWN && kind != RIGHT_BUTTON_UP)
		return false;
	if (kind == LEFT_BUTTON_UP || kind == RIGHT_BUTTON_UP)
	{
		const CoopSession::CoopCampaignTeamMember* member = MapContract.follow(MapTeamKnown ? &MapTeamReplica : nullptr);
		std::int32_t balance = 0;
		const bool known = MapContractBalance(runtime, balance);
		if (member != nullptr) member = MapContract.together(MapTeamReplica, MapTeam, *member);
		if (member != nullptr)
			AnswerMapContract(runtime, before, MapContract.release(FullEngineCoopClientMapContractMenuLineAt(x, y),
				kind == RIGHT_BUTTON_UP, *member, known, balance));
	}
	return true;
}

// Stock's assignment menu (S2c) sits over everything, like the contract
// menu. Its OK box takes all input, as stock's message box screen does:
// Enter, Esc, n or o close it, and OK acts on release over the button; the
// militia fee's question (S2e) answers YES to Enter or y, NO to Esc or n,
// and a button on release over the button it was pressed on. The boxes take
// every click and the wheel (their line callbacks, the screen mask's
// AssignmentScreenMaskBtnCallback elsewhere), and Esc closes them. A choice
// that cannot go out leaves the menu (or the question) as it was for another
// try.
bool HandleMapAssignInput(FullEngineCoopClientRuntime& runtime, const InputAtom& event) noexcept
{
	using Assign = FullEngineCoopClientMapAssign;
	const std::uint16_t kind = event.usEvent;
	const auto x = static_cast<std::int32_t>(_EvMouseX(&event)), y = static_cast<std::int32_t>(_EvMouseY(&event));
	if (!MapAssign.active()) return false;
	const CoopSession::CoopCampaignTeamMember* member =
		MapAssignAllowed(runtime) ? MapAssign.follow(MapTeamKnown ? &MapTeamReplica : nullptr, SectorAssign ? nullptr : &MapTeam) : nullptr;
	if (member == nullptr)
	{
		CloseMapAssign();
		return false;
	}
	if (MapAssign.message() != Assign::Message::None)
	{
		const Assign before = MapAssign;
		const auto answer = [&](bool yes) noexcept {
			if (!SendMapAssign(runtime, MapAssign.answer(yes))) MapAssign = before;
		};
		if (MapAssign.question())
		{
			if (kind == KEY_DOWN && (event.usParam == ESC || event.usParam == 'n')) answer(false);
			else if (kind == KEY_DOWN && (event.usParam == ENTER || event.usParam == 'y')) answer(true);
		}
		else if (kind == KEY_DOWN && (event.usParam == ESC || event.usParam == ENTER || event.usParam == 'n' || event.usParam == 'o'))
			answer(true);
		if (kind == LEFT_BUTTON_DOWN) MapAssignPressed = FullEngineCoopClientMapAssignMessageButtonAt(x, y);
		else if (kind == LEFT_BUTTON_UP)
		{
			const std::int32_t pressed = MapAssignPressed;
			MapAssignPressed = -1;
			if (pressed >= 0 && pressed == FullEngineCoopClientMapAssignMessageButtonAt(x, y)) answer(pressed == 0);
		}
		if (MapAssign.message() == Assign::Message::None) MapAssignPressed = -1;
		return true;
	}
	if (!MapAssign.open()) return false;
	if (kind == KEY_DOWN && event.usParam == ESC)
	{
		CloseMapAssign();
		return true;
	}
	if (kind == MOUSE_WHEEL_UP || kind == MOUSE_WHEEL_DOWN) return true;
	if (kind != LEFT_BUTTON_DOWN && kind != LEFT_BUTTON_UP && kind != RIGHT_BUTTON_DOWN && kind != RIGHT_BUTTON_UP)
		return false;
	if (kind == LEFT_BUTTON_UP || kind == RIGHT_BUTTON_UP)
	{
		const Assign before = MapAssign;
		const FullEngineCoopClientMapAssignHit hit = FullEngineCoopClientMapAssignAt(x, y);
		// Stock's Cancel also leaves only the panel's merc selected.
		if (hit.box == Assign::Box::Main && hit.line == Assign::Cancel && kind == LEFT_BUTTON_UP && !SectorAssign) MapTeam.chooseAlone();
		Assign::Choice choice;
		if (ClickCoopClientAssignments(MapAssign, hit, kind == RIGHT_BUTTON_UP, choice))
		{
			if (choice.send() && SendMapAssign(runtime, choice)) CloseMapAssign();
			return true;
		}
		std::int32_t balance = 0;
		const bool known = MapContractBalance(runtime, balance);
		if (!SendMapAssign(runtime, MapAssign.release(hit.box, hit.line, kind == RIGHT_BUTTON_UP, *member, known, balance)))
			MapAssign = before;
	}
	return true;
}

// The replicated team while no map shows it.
bool ReadSectorTeam() noexcept
{
	const FullEngineCoopClientRuntime& runtime = GetFullEngineCoopClientRuntime();
	CoopSession::CoopCampaignStatus campaign;
	bool leader = false;
	MapTeamKnown = runtime.campaignStatus(campaign, leader) && runtime.campaignTeam(MapTeamReplica) &&
		MapTeamReplica.available && MapTeamReplica.sessionEpoch == campaign.sessionEpoch;
	if (MapTeamKnown) ReadMapTeamNames(runtime);
	return MapTeamKnown;
}

// Stock's assignment menu in a sector (Turn Based Input.cpp, PopupAssignmentMenuInTactical):
// for a merc of this player, or one who works on something and so is nobody's to command.
bool OpenSectorAssign(TacticalEntityId merc) noexcept
{
	const FullEngineCoopClientRuntime& runtime = GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView presentation;
	FullEngineCoopClientActorScreenBox body;
	std::array<std::uint16_t, TacticalActorDisplayNameCodeUnits> name{};
	if (!FullEngineCoopClientMapAssignReady() || !runtime.presentationView(presentation) ||
		!ProjectFullEngineCoopClientPresentationActor(merc, body, name) || !ReadSectorTeam() ||
		!SectorAssignAllowed(runtime, merc)) return false;
	const CoopSession::CoopCampaignTeamMember* const member = CoopSession::FindCoopCampaignTeamMember(MapTeamReplica, merc);
	const FullEngineCoopClientControllerView view = ControllerView(presentation);
	bool mine = false;
	for (std::size_t index = 0; index < view.assignedActorCount; ++index) mine = mine || view.assignedActors[index] == merc;
	if (member == nullptr || (!mine && member->assignment < ON_DUTY)) return false;
	CloseMapAssign();
	SectorAssign = MapAssign.openFor(*member);
	const CoopBattleMenu::Place place = CoopBattleMenu::SectorAssignPlace(body.left, body.top, SCREEN_WIDTH, SCREEN_HEIGHT);
	MapAssignX = place.x;
	MapAssignY = place.y;
	return SectorAssign;
}

// The mouse is over one of the team's mercs who works on something in the sector.
bool OpenWorkingMercAssign(const FullEngineCoopClientControllerView& view) noexcept
{
	const TacticalActorSnapshot* const merc = TeamMercUnderMouse(view);
	if (merc == nullptr || merc->id == Controller.selectedActor() || !ReadSectorTeam()) return false;
	const CoopSession::CoopCampaignTeamMember* const member = CoopSession::FindCoopCampaignTeamMember(MapTeamReplica, merc->id);
	return member != nullptr && member->assignment >= ON_DUTY && OpenSectorAssign(merc->id);
}

void RenderSectorAssign() noexcept
{
	static bool drawn = false;
	if (SectorAssign && !MapAssign.active()) CloseMapAssign();
	if (SectorAssign)
	{
		(void)ReadSectorTeam();
		RenderMapAssign(GetFullEngineCoopClientRuntime());
	}
	if (SectorAssign)
	{
		std::int32_t right = 0, bottom = 0;
		for (const FullEngineCoopClientMapAssignDrawnBox& box : GetFullEngineCoopClientMapAssignDrawn().boxes)
			if (box.kind != FullEngineCoopClientMapAssign::Box::None)
			{
				right = (std::max)(right, box.x + box.width);
				bottom = (std::max)(bottom, box.y + box.height);
			}
		const CoopBattleMenu::Place place =
			CoopBattleMenu::KeepAssignBoxesInView({MapAssignX, MapAssignY}, right, bottom, SCREEN_WIDTH, SCREEN_HEIGHT);
		MapAssignX = place.x;
		MapAssignY = place.y;
	}
	// The world is painted bit by bit: whatever moved or went leaves its picture behind.
	if (drawn || SectorAssign) SetRenderFlags(RENDER_FLAG_FULL);
	drawn = SectorAssign;
}

void OpenMapAssign(const FullEngineCoopClientRuntime& runtime, std::size_t row) noexcept;

// The squads of the selected mercs who are where this squad is, this squad first: a merc
// never travels without the squad (SelectUnselectedMercsWhoMustMoveWithThisGuy).
std::vector<StrategicGroupId> MapTeamSquadsWith(const CoopSession::CoopCampaignGroups* groups, StrategicGroupId squad) noexcept
{
	std::vector<StrategicGroupId> squads;
	try
	{
		squads.push_back(squad);
		const auto find = [groups](StrategicGroupId id) noexcept {
			const CoopSession::CoopCampaignGroup* found = nullptr;
			for (std::size_t index = 0; index < groups->groupCount && index < groups->groups.size(); ++index)
				if (groups->groups[index].id == id) found = &groups->groups[index];
			return found;
		};
		const CoopSession::CoopCampaignGroup* const first = groups != nullptr ? find(squad) : nullptr;
		for (std::size_t row = 0; first != nullptr && row < MapTeam.count(); ++row)
		{
			StrategicGroupId other{};
			if (!MapTeam.chosen(MapTeam.actor(row)) || !MapTeamSquadOf(groups, MapTeam.actor(row), other) ||
				std::find(squads.begin(), squads.end(), other) != squads.end()) continue;
			const CoopSession::CoopCampaignGroup* const at = find(other);
			if (at != nullptr && at->x == first->x && at->y == first->y && at->z == first->z &&
				at->betweenSectors == first->betweenSectors) squads.push_back(other);
		}
	}
	catch (...) {}
	return squads;
}

// Stock's team list under the mouse (S2a). A sort button presses on
// button-down and sorts on release over it (Alt on the name button: by
// soldier id), ending a route plot (ChangeCharacterListSortMethod). A row's
// release (stock's TeamList*RegionBtnCallBack): on the name or location it
// selects the merc and his sector (the right button the merc); on the
// destination it starts his squad's route plot, and the right button ends
// the plot and takes away the route the squad has; on the sleep column it
// selects the merc and turns his sleep,
// on the contract column it selects him and opens stock's contract menu
// (S2b), and the right button there only ends a plot; on the assignment
// column it selects the merc and opens stock's assignment menu (S2c; the
// right button selects the merc's whole squad). Each but the plot's
// start ends a plot first, as stock's do; on an empty row it only ends it.
// Ctrl adds the merc to the selected ones or takes them out, Shift selects
// everybody from the panel's merc to this one, both on any column; with the
// right button on an assignment they do so with everybody who does the same.
// A click that acts on all the selected keeps them when its merc is among
// them. The keys' squad and merc follow the selection. True when the event is
// the list's.
bool HandleMapTeamMouse(FullEngineCoopClientRuntime& runtime, const InputAtom& event,
	const CoopSession::CoopCampaignStatus* campaign, const CoopSession::CoopCampaignGroups* groups) noexcept
{
	using Part = FullEngineCoopClientMapTeamPart;
	const std::uint16_t kind = event.usEvent;
	const bool leftPress = kind == LEFT_BUTTON_DOWN, leftRelease = kind == LEFT_BUTTON_UP;
	const bool rightRelease = kind == RIGHT_BUTTON_UP;
	if (!MapTeamShown || (!leftPress && !leftRelease && !rightRelease && kind != RIGHT_BUTTON_DOWN)) return false;
	const auto hit = FullEngineCoopClientMapTeamAt(static_cast<std::int32_t>(_EvMouseX(&event)),
		static_cast<std::int32_t>(_EvMouseY(&event)));
	const std::int32_t pressed = MapTeamPressed;
	if (leftPress || leftRelease) MapTeamPressed = -1;
	if (hit.part == Part::Sort)
	{
		if (leftPress) MapTeamPressed = hit.button;
		else if (leftRelease && pressed == hit.button)
		{
			CancelMapPlot();
			MapTeam.sortBy(hit.button, (event.usKeyState & ALT_DOWN) != 0, MapTeamKnown ? &MapTeamReplica : nullptr,
				MapTeamNames);
		}
		return true;
	}
	if (hit.part == Part::None) return (leftPress || leftRelease) && pressed >= 0;
	if (hit.part == Part::List || (!leftRelease && !rightRelease)) return true;
	const bool sameSession = campaign != nullptr && groups != nullptr && CoopSession::ValidCoopCampaignGroups(*groups) &&
		groups->sessionEpoch == campaign->sessionEpoch;
	const CoopSession::CoopCampaignGroups* squads = sameSession ? groups : nullptr;
	const std::size_t row = MapTeam.first() + hit.row;
	if (!MapTeamKnown || row >= MapTeam.count())
	{
		CancelMapPlot();
		return true;
	}
	// Nobody is selected who could not be given the item on the cursor.
	if (!CoopClientMapInventoryMayPass(MapTeam.actor(row))) return true;
	const bool control = (event.usKeyState & CTRL_DOWN) != 0, shift = (event.usKeyState & SHIFT_DOWN) != 0;
	if ((control || shift) && (leftRelease || hit.part == Part::Assignment))
	{
		if (!leftRelease) MapTeam.toggleAlike(MapTeamReplica, row, &CoopClientMapAbout);
		else if (control) MapTeam.toggle(row, &CoopClientMapMine);
		else MapTeam.chooseTo(row, &CoopClientMapMine);
		return true;
	}
	const auto at = static_cast<std::int32_t>(row);
	// No routes over a sector's inventory.
	if (hit.part == Part::Destination && CoopClientSectorInventoryShown()) return true;
	if (hit.part == Part::Destination && leftRelease)
	{
		MapTeam.chooseAmong(at);
		MapTeam.keepWhoTravelsWith(MapTeamReplica, row, &CoopClientMapAbout);
		SelectMapTeamSquad(squads);
		StrategicGroupId group{};
		const bool enabled = campaign != nullptr && MapPlotEnabled(runtime, *campaign);
		// Nobody travels from under the ground.
		const CoopSession::CoopCampaignTeamMember* const member = MapTeam.member(MapTeamReplica, row);
		if (enabled && member != nullptr && member->z && !member->betweenSectors)
		{
			CancelMapPlot();
			TellCoopClientMapBox(pMapErrorString[1]);
			return true;
		}
		// A plot that can no longer go ends through the Screen's helper, not inside the start.
		SynchronizeMapPlot(squads, enabled);
		// Somebody aboard the helicopter plots for Skyrider, on the airspace map.
		CancelCoopClientHelicopterPlot();
		if (enabled && CoopClientHelicopterCarries(MapTeam.actor(row)))
		{
			CancelMapPlot();
			(void)StartCoopClientHelicopterPlot(MapTeam.actor(row));
			if (MapFilterEnabled(FullEngineCoopClientMapFilter::Airspace) && !MapFilters.on(FullEngineCoopClientMapFilter::Airspace))
				(void)MapFilters.press(FullEngineCoopClientMapFilter::Airspace);
			SelectMapLevel(0);
			return true;
		}
		// Stock says at this click why somebody cannot travel (CanEntireMovementGroupMercIsInMove).
		std::vector<StrategicGroupId> others;
		if (enabled && MapTeamSquadOf(squads, MapTeam.actor(row), group) && FullEngineCoopClientMayTravel(group) &&
			(others = MapTeamSquadsWith(squads, group), std::all_of(others.begin(), others.end(),
				[group](StrategicGroupId squad) { return squad == group || FullEngineCoopClientMayTravel(squad); })) &&
			StartMapPlot(squads, std::move(others), enabled))
		{
			// Stock's MakeMapModesSuitableForDestPlotting: Teams on, airspace off.
			MapFilters.plotStartedFromList();
			MapTeam.plotStarted(at);
			// And the surface, where they walk (stock's JumpToLevel there).
			SelectMapLevel(0);
		}
		return true;
	}
	CancelMapPlot();
	// The destination column's right button takes the squad's route away, and those of all
	// the others selected with it, wherever they are (TeamListDestinationRegionBtnCallBack,
	// CancelPathsOfAllSelectedCharacters).
	if (hit.part == Part::Destination)
	{
		MapTeam.chooseAmong(at);
		SelectMapTeamSquad(squads);
		StrategicGroupId group{};
		if (campaign == nullptr || squads == nullptr || !MapPlotEnabled(runtime, *campaign) || FullEngineCoopClientMapRoutesWaiting())
			return true;
		// Somebody aboard the helicopter ends Skyrider's. The others' end too when this one
		// goes nowhere.
		if (!EndCoopClientHelicopterWay(MapTeam.actor(row)) && MapTeamSquadOf(squads, MapTeam.actor(row), group) &&
			FullEngineCoopClientMayTravel(group, true) && StartMapPlot(squads, {group}, true))
		{
			const auto click = MapPlot.rightClick(MapPlot.from());
			if (click.hadRoute) EndMapPlotWith(pMapPlotStrings[SendFullEngineCoopClientMapRoute(click, MapPlotGroups) ? 3 : 2]);
		}
		EndCoopClientMapWays(MapTeam.actor(row), group, *squads);
		return true;
	}
	// The sleep and contract columns (S2b): a right click only resets the
	// list's modes (ResetAllSelectedCharacterModes); a left click selects the
	// merc, then acts (TeamListSleepRegionBtnCallBack, TeamListContractRegionBtnCallBack).
	if (hit.part == Part::Sleep || hit.part == Part::Departure)
	{
		if (!leftRelease) return true;
		MapTeam.chooseAmong(at);
		SelectMapTeamSquad(squads);
		const CoopSession::CoopCampaignTeamMember* member = MapTeam.member(MapTeamReplica, row);
		if (member == nullptr || !MapContractAllowed(runtime)) return true;
		if (hit.part == Part::Sleep) SendMapSleep(runtime, *member);
		else if (FullEngineCoopClientMapContractReady() && MapTeamRowY(member->actor, MapContractRowY))
			(void)MapContract.openFor(*member, static_cast<std::int32_t>(_EvMouseX(&event)), static_cast<std::int32_t>(_EvMouseY(&event)));
		return true;
	}
	// The assignment column (S2c): a left click selects the merc, then opens
	// stock's assignment menu beside the list at the merc's row, or for a
	// merc on the move stock's "can't reassign" box (TeamListAssignmentRegionBtnCallBack).
	if (hit.part == Part::Assignment && leftRelease)
	{
		MapTeam.chooseAmong(at);
		SelectMapTeamSquad(squads);
		OpenMapAssign(runtime, row);
		return true;
	}
	if (hit.part == Part::Name || hit.part == Part::Location)
	{
		if (leftRelease && !CoopClientMapInventoryMayShow(MapTeam.actor(row))) return true;
		if (leftRelease) MapTeam.clickName(MapTeamReplica, row, false);
		else MapTeam.rightClickName(MapTeamReplica, row, false);
		// In the wide layout the inventory is always there.
		if (rightRelease && hit.part == Part::Name && !isWidescreenUI()) (void)ToggleCoopClientMapInventory(MapTeam.selected());
	}
	else MapTeam.chooseSquadOf(MapTeamReplica, row, &CoopClientMapAbout);
	SelectMapTeamSquad(squads);
	return true;
}

void OpenMapAssign(const FullEngineCoopClientRuntime& runtime, std::size_t row) noexcept
{
	const CoopSession::CoopCampaignTeamMember* const member = MapTeamKnown ? MapTeam.member(MapTeamReplica, row) : nullptr;
	FullEngineCoopClientMapTeamRect list{};
	std::int32_t rowY = 0;
	if (member == nullptr || !MapAssignAllowed(runtime) || !FullEngineCoopClientMapAssignReady() ||
		!FullEngineCoopClientMapTeamRegion(list) || !MapTeamRowY(member->actor, rowY))
		return;
	// RenderMapAssign keeps the first box at the merc's row from here on.
	MapAssignX = list.x + 120;
	MapAssignY = rowY;
	(void)MapAssign.openFor(*member);
}

// The contract button of the character panel and the key C (RequestContractMenu): the
// panel's merc alone, who is asked beside the mouse.
void RequestMapContract(const FullEngineCoopClientRuntime& runtime) noexcept
{
	CancelMapPlot();
	MapTeam.chooseAlone();
	const std::int32_t row = MapTeamKnown ? MapTeam.selectedRow() : -1;
	const CoopSession::CoopCampaignTeamMember* const member =
		row >= 0 ? MapTeam.member(MapTeamReplica, static_cast<std::size_t>(row)) : nullptr;
	if (member != nullptr && MapContractAllowed(runtime) && FullEngineCoopClientMapContractReady() &&
		MapTeamRowY(member->actor, MapContractRowY))
		(void)MapContract.openFor(*member, gusMouseXPos, gusMouseYPos);
}

// Stock's inventories over the map. Whoever opens the sector's plots no route any more and
// puts no landing zone down (stock's key U).
bool HandleMapInventoryInput(const InputAtom& event) noexcept
{
	const bool before = CoopClientSectorInventoryShown();
	if (!HandleCoopClientMapInventoryInput(event)) return false;
	if (!before && CoopClientSectorInventoryShown())
	{
		CancelMapPlot();
		if (MapLanding.choosing()) ShowMapLandingNote(MapLanding.cancel(), {}, {});
	}
	return true;
}

// Nothing lies over the map that has the mouse and the keys.
bool MapUncovered() noexcept
{
	std::uint64_t decision = 0;
	bool pending = false;
	return MapShown && !MapReinforcementShown && !MapCoordinationShown && !MapNoticeShown && !MapTimeLead.shown() &&
		!MapTravelRefusal.shown() && !MapPausedShown && !MapSectorBox.valid() && !MapAssign.active() &&
		MapContract.state() == FullEngineCoopClientMapContract::State::Closed && !CoopClientMapBoxShown() && !CoopClientVehicleBoxShown() &&
		!CoopClientMapInventoryAsks() && !CoopClientAssignmentAsks() && CoopClientMapStart().box() == FullEngineCoopClientMapStart::Box::None &&
		!FullEngineCoopClientMapRoutesBusy() && StandingCampaignBox(decision, pending) == CampaignBox::None &&
		!(MapView.open() && TacticalBoxShown());
}

// Stock's character panel under the mouse. The contract button and the arrows from merc to
// merc act on release over the button they were pressed on; a click on the face ends what
// is said, and a right click there, as either button on the item in the hand, opens the
// merc's inventory. The panel takes its own clicks.
bool HandleMapCharacterMouse(const FullEngineCoopClientRuntime& runtime, const InputAtom& event,
	const CoopSession::CoopCampaignGroups* groups) noexcept
{
	using Part = CoopClientMapCharacterPart;
	const std::uint16_t kind = event.usEvent;
	const bool left = kind == LEFT_BUTTON_DOWN || kind == LEFT_BUTTON_UP;
	const bool release = kind == LEFT_BUTTON_UP || kind == RIGHT_BUTTON_UP;
	if (!CoopClientMapCharacterShown() || (!left && kind != RIGHT_BUTTON_DOWN && kind != RIGHT_BUTTON_UP)) return false;
	const Part part = CoopClientMapCharacterAt(static_cast<std::int32_t>(_EvMouseX(&event)), static_cast<std::int32_t>(_EvMouseY(&event)));
	const Part pressed = MapCharacterPressed;
	if (left) MapCharacterPressed = Part::None;
	const bool button = part == Part::Contract || part == Part::Previous || part == Part::Next;
	if (button && kind == LEFT_BUTTON_DOWN) MapCharacterPressed = part;
	else if (button && kind == LEFT_BUTTON_UP && part == pressed)
	{
		if (part == Part::Contract) RequestMapContract(runtime);
		else if (MapTeam.count() >= 2)
			StepMapTeam(part == Part::Previous ? FullEngineCoopClientMapTeam::Step::Previous : FullEngineCoopClientMapTeam::Step::Next, groups);
	}
	else if (part == Part::Face && kind == LEFT_BUTTON_UP) (void)EndCoopClientLine();
	else if (release && (part == Part::Hand || part == Part::Face)) (void)ToggleCoopClientMapInventory(MapTeam.selected());
	return part != Part::None || (left && pressed != Part::None);
}

// The wheel over the team list or the character panel: the next or the previous merc
// (PollWheelInMapView).
bool HandleMapTeamWheel(const InputAtom& event, const CoopSession::CoopCampaignGroups* groups) noexcept
{
	if (!MapTeamShown || (event.usEvent != MOUSE_WHEEL_UP && event.usEvent != MOUSE_WHEEL_DOWN)) return false;
	const auto x = static_cast<std::int32_t>(_EvMouseX(&event)), y = static_cast<std::int32_t>(_EvMouseY(&event));
	if (FullEngineCoopClientMapTeamAt(x, y).part == FullEngineCoopClientMapTeamPart::None &&
		CoopClientMapCharacterAt(x, y) == CoopClientMapCharacterPart::None) return false;
	const bool back = (event.usEvent == MOUSE_WHEEL_UP) != (gGameSettings.fOptions[TOPTION_INVERT_WHEEL] != FALSE);
	StepMapTeam(back ? FullEngineCoopClientMapTeam::Step::Previous : FullEngineCoopClientMapTeam::Step::Next, groups);
	return true;
}

// Stock's keys for the list and the panel (CoopClientMapKeys.h). Alt+A takes the merc whose
// row is lit, else the panel's.
bool HandleMapTeamKey(const FullEngineCoopClientRuntime& runtime, const InputAtom& event,
	const CoopSession::CoopCampaignGroups* groups) noexcept
{
	using Does = CoopClientMapKey::Does;
	if (!MapTeamShown || event.usEvent != KEY_DOWN || CampaignHireInput.open()) return false;
	const bool alt = (event.usKeyState & ALT_DOWN) != 0;
	const CoopClientMapKey key = CoopClientMapKeyOf(event.usParam, alt);
	switch (key.does)
	{
		case Does::Nothing: return false;
		case Does::Sort:
			CancelMapPlot();
			MapTeam.sortBy(key.which, alt, MapTeamKnown ? &MapTeamReplica : nullptr, MapTeamNames);
			break;
		case Does::Assign:
		{
			const std::int32_t row = MapTeam.hovered() >= 0 ? MapTeam.hovered() : MapTeam.selectedRow();
			if (row < 0) break;
			CancelMapPlot();
			MapTeam.chooseAmong(row);
			SelectMapTeamSquad(groups);
			OpenMapAssign(runtime, static_cast<std::size_t>(row));
			break;
		}
		case Does::Contract:
			RequestMapContract(runtime);
			break;
		case Does::Squad:
			if (MapTeamKnown && MapTeam.chooseSquad(MapTeamReplica, static_cast<std::int8_t>(key.which), &CoopClientMapAbout,
				MapPlot.plotting() || CoopClientHelicopterPlotting())) SelectMapTeamSquad(groups);
			break;
		case Does::Up:
			ShowMapLevel(MapTeam.selectedSector().z - 1);
			break;
		case Does::Down:
			ShowMapLevel(MapTeam.selectedSector().z + 1);
			break;
	}
	return true;
}

// The end of stock's Esc chain: of several selected mercs only the panel's stays selected,
// and with nothing left to close the map gives way to the sector, as the Tactical button does.
// Over a loaded sector that is the one behind the map, whatever sector is selected.
bool HandleMapEscape(FullEngineCoopClientRuntime& runtime, const InputAtom& event,
	const CoopSession::CoopCampaignStatus* campaign) noexcept
{
	if (event.usEvent != KEY_DOWN || event.usParam != ESC || campaign == nullptr || !MapPanelShown || MapBattleShown ||
		MapPlot.plotting() || CoopClientHelicopterPlotting() || CampaignHireInput.open() ||
		RetirementConfirmation.pending() || !MapUncovered()) return false;
	if (MapTeam.several()) MapTeam.chooseAlone();
	else if (FullEngineCoopClientMessageClock() < MapEscapeRests) return true;
	else if (MapView.open()) CloseMapView();
	else if (MapExitsEnabled(runtime, *campaign)[static_cast<std::size_t>(FullEngineCoopClientMapExit::Tactical)])
		HandleMapExit(runtime, FullEngineCoopClientMapPanelHit::Tactical, *campaign);
	return true;
}

// Stock's character panel in this frame. False: its place is the text column's.
bool RenderMapCharacter(const FullEngineCoopClientRuntime& runtime) noexcept
{
	const CoopSession::CoopCampaignTeamMember* const member =
		MapTeamKnown ? CoopSession::FindCoopCampaignTeamMember(MapTeamReplica, MapTeam.selected()) : nullptr;
	CoopClientMapCharacterView view;
	view.changed = MapPeopleChanged;
	view.contract = member != nullptr && MapContractAllowed(runtime) && FullEngineCoopClientMapContract::Available(*member);
	view.step = MapTeam.count() >= 2;
	view.covered = MapBattleShown;
	view.mouseElsewhere = !MapUncovered();
	view.pressed = CoopClientMapCharacterAt(gusMouseXPos, gusMouseYPos) == MapCharacterPressed ? MapCharacterPressed
		: CoopClientMapCharacterPart::None;
	view.mouseX = gusMouseXPos;
	view.mouseY = gusMouseYPos;
	return RenderCoopClientMapCharacter(view);
}

// The map's message list rows (S3d): stock wraps each message at the list's
// width in its font before listing it (MapScreenMessage's LineWrap). Rebuilt
// only when the history or the width changes.
struct MapMessageRow
{
	std::wstring text;
	std::uint8_t color = 0;
};
std::vector<MapMessageRow> MapMessageRowList;
std::uint64_t MapMessageRowSession = 0, MapMessageRowLast = 0;
std::size_t MapMessageRowLines = SIZE_MAX;
std::int32_t MapMessageRowWidth = -1;

const std::vector<MapMessageRow>& MapMessageRows(const CoopSession::CoopMessageHistory* history) noexcept
{
	const std::int32_t width = FullEngineCoopClientMapPanelMessageWidth();
	const std::uint64_t session = history ? history->sessionEpoch() : 0;
	const std::uint64_t last = history ? history->changes() : 0;
	const std::size_t lines = history ? history->size() : 0;
	if (session == MapMessageRowSession && last == MapMessageRowLast && lines == MapMessageRowLines &&
		width == MapMessageRowWidth)
		return MapMessageRowList;
	MapMessageRowSession = session;
	MapMessageRowLast = last;
	MapMessageRowLines = lines;
	MapMessageRowWidth = width;
	MapMessageRowList.clear();
	const auto measure = [](const wchar_t* text, std::size_t count) {
		return static_cast<int>(FullEngineCoopClientMapPanelTextWidth(text, count));
	};
	try
	{
		for (std::size_t index = 0; index < lines; ++index)
		{
			// Each UTF-16 unit as a CHAR16, as the tactical list draws them.
			const CoopSession::CoopMessageLine& line = history->at(index).line;
			const std::size_t length = std::min<std::size_t>(line.length, line.text.size());
			const std::wstring text(line.text.begin(), line.text.begin() + length);
			std::size_t begin = 0;
			while (begin < text.size())
			{
				const std::size_t count = width > 0
					? FullEngineCoopClientWrapCount(text.c_str() + begin, text.size() - begin, width, measure)
					: text.size() - begin;
				MapMessageRowList.push_back({text.substr(begin, count), line.color});
				begin += count;
				while (begin < text.size() && text[begin] == L' ') ++begin;
			}
		}
	}
	catch (...)
	{
		MapMessageRowList.clear();
	}
	return MapMessageRowList;
}

// One step of a message arrow: a line, or a page for the right button.
void StepMapMessages(FullEngineCoopClientMapPanelHit arrow, bool page) noexcept
{
	const std::size_t lines = page ? FullEngineCoopClientMapPanelMessageShown() : 1;
	if (arrow == FullEngineCoopClientMapPanelHit::MessageUp) MapMessages.up(lines);
	else MapMessages.down(lines);
}

// A press in the slider bar at screen row y (MapScreenMessageScrollBarCallBack).
void PressMapMessageBar(std::int32_t y) noexcept
{
	std::int32_t top = 0, height = 0, slider = 0;
	if (FullEngineCoopClientMapPanelMessageBar(top, height, slider)) MapMessages.barAt(y - top, height, slider);
}

// The panel's message list under the mouse (S3d), as stock's: an arrow
// presses on button-down and steps on release over it (a line, or a page for
// the right button), and while held over it again every 100 ms
// (MESSAGE_BTN_SCROLL_TIME), the first held step at once; a grayed arrow does
// nothing. The slider bar jumps where it is pressed or held. The wheel steps
// a line over the list or its bar (PollWheelInMapView), reversed by the
// invert-wheel option. The panel takes its right clicks: stock cancels a
// route plot only on a right click over the map. True when the event is taken.
bool HandleMapMessageMouse(const InputAtom& event) noexcept
{
	using Hit = FullEngineCoopClientMapPanelHit;
	const std::uint16_t kind = event.usEvent;
	const bool wheel = kind == MOUSE_WHEEL_UP || kind == MOUSE_WHEEL_DOWN;
	const bool press = kind == LEFT_BUTTON_DOWN || kind == RIGHT_BUTTON_DOWN;
	const bool release = kind == LEFT_BUTTON_UP || kind == RIGHT_BUTTON_UP;
	const bool held = kind == LEFT_BUTTON_REPEAT || kind == RIGHT_BUTTON_REPEAT;
	if (!wheel && !press && !release && !held) return false;
	const std::int32_t y = static_cast<std::int32_t>(_EvMouseY(&event));
	const Hit hit = FullEngineCoopClientMapPanelAt(static_cast<std::int32_t>(_EvMouseX(&event)), y);
	const bool arrow = hit == Hit::MessageUp || hit == Hit::MessageDown;
	const bool latched = MapPanelPressed == Hit::MessageUp || MapPanelPressed == Hit::MessageDown;
	const bool right = kind == RIGHT_BUTTON_DOWN || kind == RIGHT_BUTTON_UP || kind == RIGHT_BUTTON_REPEAT;
	if (wheel)
	{
		if (hit != Hit::MessageList && hit != Hit::MessageBar) return false;
		if ((kind == MOUSE_WHEEL_UP) != (gGameSettings.fOptions[TOPTION_INVERT_WHEEL] != FALSE)) MapMessages.up(1);
		else MapMessages.down(1);
		return true;
	}
	if (press)
	{
		if (arrow)
		{
			const bool enabled = hit == Hit::MessageUp ? MapMessages.upEnabled() : MapMessages.downEnabled();
			MapPanelPressed = enabled ? hit : Hit::None;
			MapPanelPressedRight = right;
			MapMessageRepeatAt = 0;
			return true;
		}
		if (hit == Hit::MessageBar && !right)
		{
			PressMapMessageBar(y);
			return true;
		}
		return right && hit != Hit::None;
	}
	if (release)
	{
		if (latched)
		{
			if (right != MapPanelPressedRight) return true;
			const Hit pressed = MapPanelPressed;
			MapPanelPressed = Hit::None;
			if (hit == pressed) StepMapMessages(pressed, right);
			return true;
		}
		if (right) return hit != Hit::None;
		// A time control's release goes to its own handler, which clears its latch.
		return MapPanelPressed == Hit::None && (arrow || hit == Hit::MessageBar);
	}
	if (latched)
	{
		const std::uint64_t now = FullEngineCoopClientMessageClock();
		if (hit == MapPanelPressed && right == MapPanelPressedRight && now >= MapMessageRepeatAt)
		{
			StepMapMessages(MapPanelPressed, right);
			MapMessageRepeatAt = now + 100;
		}
		return true;
	}
	if (hit == Hit::MessageBar && !right)
	{
		PressMapMessageBar(y);
		return true;
	}
	return false;
}

// The panel's balance text for this frame (stock's FormatMoney).
std::wstring MapPanelBalance;

// The selected sector for its name and its radar picture under the map.
CoopClientMapPlace MapPlace() noexcept
{
	const FullEngineCoopClientMapTeam::Sector at = MapTeam.selectedSector();
	CoopClientMapPlace place;
	if (!CoopSession::ValidCoopCampaignSector(at.x, at.y)) return place;
	place.x = at.x;
	place.y = at.y;
	place.z = at.z;
	place.night = CoopClientNight();
	const std::size_t sector = CoopSession::CoopCampaignMapSector(at.x, at.y);
	if (const auto* const below = at.z ? MapUndergroundAt(at.x, at.y, at.z) : nullptr)
	{
		place.visited = true;
		place.lair = below->lair;
	}
	else if (!at.z && MapKnowledge != nullptr)
	{
		place.visited = MapKnowledge->sectors[sector].visited;
		place.samFound = FullEngineCoopClientMapKnowledge::samAt(*MapKnowledge, sector) != nullptr;
	}
	const CoopSession::CoopMapDetails* const details = CoopClientMapDetails();
	place.otherMap = details != nullptr && place.z < details->otherMap.size() && details->otherMap[place.z][sector];
	return place;
}

FullEngineCoopClientMapPanelView MapPanelView(const FullEngineCoopClientRuntime& runtime,
	const CoopSession::CoopCampaignStatus& campaign, bool localLeader) noexcept
{
	FullEngineCoopClientMapPanelView view;
	// During a battle stock greys them; a click then shows its small panel (HandleMapTime).
	const bool allowed = MapTimeAllowed(runtime, campaign, localLeader) && !MapView.battle();
	view.worldSeconds = campaign.worldSeconds;
	view.playerPaused = campaign.playerPaused;
	view.speedText = FullEngineCoopClientMapTime::speedText(campaign);
	view.speedWhite = FullEngineCoopClientMapTime::speedTextWhite(campaign, FullEngineCoopClientMessageClock());
	view.fasterEnabled = FullEngineCoopClientMapTime::fasterEnabled(campaign, allowed) || CoopClientMapStart().fasterEnabled();
	view.slowerEnabled = FullEngineCoopClientMapTime::slowerEnabled(campaign, allowed) || CoopClientMapStart().slowerEnabled();
	view.fasterPressed = MapPanelPressed == FullEngineCoopClientMapPanelHit::Faster;
	view.slowerPressed = MapPanelPressed == FullEngineCoopClientMapPanelHit::Slower;
	// The message list (S3d): the history's rows from the list's top row.
	const CoopSession::CoopMessageHistory* history = runtime.messageHistory();
	const std::vector<MapMessageRow>& rows = MapMessageRows(history);
	MapMessages.observe(history ? history->sessionEpoch() : 0, history ? history->changes() : 0, rows.size(),
		FullEngineCoopClientMapPanelMessageShown());
	view.messageCount = std::min(MapMessages.count(), view.messages.size());
	for (std::size_t index = 0; index < view.messageCount; ++index)
		view.messages[index] = {rows[MapMessages.first() + index].text.c_str(), rows[MapMessages.first() + index].color};
	view.upEnabled = MapMessages.upEnabled();
	view.downEnabled = MapMessages.downEnabled();
	view.upPressed = view.upEnabled && MapPanelPressed == FullEngineCoopClientMapPanelHit::MessageUp;
	view.downPressed = view.downEnabled && MapPanelPressed == FullEngineCoopClientMapPanelHit::MessageDown;
	std::int32_t barTop = 0, barHeight = 0, slider = 0;
	view.sliderOffset = FullEngineCoopClientMapPanelMessageBar(barTop, barHeight, slider)
		? MapMessages.sliderOffset(barHeight - slider) : -1;
	CoopSession::CoopCampaignEconomy economy;
	MapPanelBalance.clear();
	if (runtime.campaignEconomy(economy) && economy.available)
	{
		try { MapPanelBalance = FormatMoney(economy.balance); } catch (...) { MapPanelBalance.clear(); }
	}
	view.balanceTitle = pMapScreenBottomText[0];
	view.balance = MapPanelBalance.c_str();
	// Stock's exit buttons (S3e): pressed while held over a working one.
	view.exitEnabled = MapExitsEnabled(runtime, campaign);
	for (std::size_t exit = 0; exit < FullEngineCoopClientMapExitCount; ++exit)
		view.exitPressed[exit] = view.exitEnabled[exit] && MapExitIndex(MapPanelPressed) == exit;
	// Two thirds of every second, as stock.
	view.newMail = CoopClientNewMail() && FullEngineCoopClientMessageClock() % 1000 < 667;
	// Stock's filter buttons (S6a): each filter's state, the unusable ones hatched.
	for (std::size_t index = 0; index < FullEngineCoopClientMapFilterCount; ++index)
	{
		const auto filter = static_cast<FullEngineCoopClientMapFilter>(index);
		view.filterOn[index] = MapFilters.on(filter);
		view.filterEnabled[index] = MapFilterEnabled(filter);
	}
	return view;
}

// The status text in the column left of the stock map (the whole width
// without it): every line wraps at the column's right edge, in the current
// font and colour, and the next line starts below it. `row` is the line's row
// in the old fixed layout; a jump of more than one row leaves a small gap.
// With stock's character panel in that place there is no column: what the
// player must know goes to the message list under the map, once
// (CoopClientMapNotes), and what stock's own screen shows is left out.
class StatusColumn
{
public:
	StatusColumn(std::int32_t left, std::int32_t top, std::int32_t right, std::int32_t bottom = SCREEN_HEIGHT) noexcept
		: left_(left), y_(top), right_(right), bottom_(bottom) {}
	void tell(CoopClientMapNotes& notes) noexcept { notes_ = &notes; }
	// Something that is so, as long as it is printed.
	template <typename... Arguments>
	void print(std::int32_t row, const wchar_t* format, Arguments... arguments) noexcept
	{
		const Text text = Words(format, arguments...);
		if (notes_ == nullptr) write(row, text);
		else tellIf([&] { return notes_->state(row, text.data()); }, text);
	}
	// What only the column says: the panel and the map show it, or nothing is wrong.
	template <typename... Arguments>
	void only(std::int32_t row, const wchar_t* format, Arguments... arguments) noexcept
	{
		if (notes_ == nullptr) write(row, Words(format, arguments...));
	}
	// How something is done here, which stock cannot tell.
	void hint(std::int32_t row, const wchar_t* words) noexcept
	{
		const Text text = Words(L"%ls", words);
		if (notes_ == nullptr) write(row, text);
		else tellIf([&] { return notes_->hint(text.data()); }, text);
	}
	// What the server said to a request.
	template <typename... Arguments>
	void answer(std::int32_t row, std::uint64_t request, const wchar_t* format, Arguments... arguments) noexcept
	{
		const Text text = Words(format, arguments...);
		if (notes_ == nullptr) write(row, text);
		else tellIf([&] { return notes_->answer(row, request); }, text);
	}
	// Nothing more is written from here on.
	void stop() noexcept { bottom_ = 0; }

private:
	using Text = std::array<wchar_t, 512>;

	template <typename... Arguments>
	static Text Words(const wchar_t* format, Arguments... arguments) noexcept
	{
		Text text{};
		if ((std::swprintf)(text.data(), text.size(), format, arguments...) < 0) text.back() = L'\0';
		return text;
	}
	template <typename News>
	static void tellIf(News news, const Text& text) noexcept
	{
		try
		{
			if (news()) (void)GetFullEngineCoopClientRuntime().addLocalMessage(
				FullEngineCoopClientLocalLine(text.data(), FONT_MCOLOR_LTYELLOW, MSG_INTERFACE));
		}
		catch (...) {}
	}
	void write(std::int32_t row, const Text& text) noexcept
	{
		if (row - row_ > 20 && row_ >= 0) y_ += 6;
		row_ = row;
		const INT32 font = FontDefault;
		const std::int32_t lineHeight = static_cast<std::int32_t>(GetFontHeight(font)) + 2;
		const auto measure = [font](const wchar_t* piece, std::size_t count) noexcept
		{
			std::array<wchar_t, 512> prefix{};
			const std::size_t used = count < prefix.size() - 1 ? count : prefix.size() - 1;
			std::copy(piece, piece + used, prefix.begin());
			return static_cast<int>(StringPixLength(prefix.data(), font));
		};
		const std::size_t length = std::wcslen(text.data());
		std::size_t start = 0;
		while (start < length && y_ + lineHeight <= bottom_)
		{
			const std::size_t count = FullEngineCoopClientWrapCount(text.data() + start, length - start,
				right_ - left_, measure);
			if (count == 0) break;
			std::array<wchar_t, 512> line{};
			std::copy(text.data() + start, text.data() + start + count, line.begin());
			mprintf(left_, y_, L"%ls", line.data());
			y_ += lineHeight;
			start += count;
			while (start < length && text[start] == L' ') ++start;
		}
	}

	std::int32_t left_, y_, right_, bottom_, row_ = -1;
	CoopClientMapNotes* notes_ = nullptr;
};

struct FontDestinationRestore
{
	~FontDestinationRestore() { SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE); }
};

void RenderWaiting(const FullEngineCoopClientRuntime& runtime) noexcept
{
	const CoopClientMapStage stage;
	CoopSession::CoopCampaignStatus campaign;
	bool localLeader = false;
	const bool haveCampaign = MapCampaignStatus(runtime, campaign, localLeader);
	const FullEngineCoopClientConnectionPhase phase = runtime.connectionPhase();
	// The stock strategic map on the right (S1); the status text keeps to the
	// column left of it.
	const FontDestinationRestore restoreFontDestination;
	std::int32_t mapLeft = SCREEN_WIDTH, mapRight = SCREEN_WIDTH, mapBottom = 0;
	const bool mapShown = RenderStrategicMap(runtime, haveCampaign ? &campaign : nullptr, localLeader) &&
		FullEngineCoopClientMapFrame(mapLeft, mapRight, mapBottom);
	if (mapShown) CoopClientMapShown();
	else (void)DrawCoopClientScene();
	// Stock's prompt for the confirming click, in stock's place in the map.
	RenderFullEngineCoopClientMapPrompt(mapShown && MapPlot.asking() ? pMapPlotStrings[0] : nullptr, MapPlot.destination(),
		FullEngineCoopClientMessageClock());
	// Stock's map note (M1b): it ends with the map and after its time, which
	// stands still while the player's pause stands.
	UpdateFullEngineCoopClientMapNote(mapShown, MapPausedShown, FullEngineCoopClientMessageClock());
	BeepForCoopClientMapMessages(mapShown);
	// Stock's bottom panel under the map (S3): clock, time controls, balance.
	MapPanelShown = mapShown && FullEngineCoopClientMapPanelReady();
	if (!MapPanelShown) MapPanelPressed = FullEngineCoopClientMapPanelHit::None;
	FullEngineCoopClientMapPanelRect panel;
	std::int32_t columnBottom = SCREEN_HEIGHT;
	if (MapPanelShown)
	{
		RenderFullEngineCoopClientMapPanel(MapPanelView(runtime, campaign, localLeader));
		RenderCoopClientMapMoney({zMarksMapScreenText[2], New113HAMMessage[20], &FormatMoney});
		DrawCoopClientMapPlace(MapPlace());
		if (FullEngineCoopClientMapPanelRegion(FullEngineCoopClientMapPanelHit::Panel, panel)) columnBottom = panel.y - 2;
	}
	// Stock's team list beside the map (S2a).
	if (mapShown && MapTeamShown && haveCampaign)
	{
		CoopSession::CoopCampaignGroups teamGroups;
		const bool sameGroups = runtime.campaignGroups(teamGroups) && CoopSession::ValidCoopCampaignGroups(teamGroups) &&
			teamGroups.sessionEpoch == campaign.sessionEpoch;
		RenderMapTeam(campaign, sameGroups ? &teamGroups : nullptr);
	}
	// With the list there, the status text keeps to stock's character panel
	// box (in the wide layout with the empty inventory box under it), in its
	// short form: the clock, the balance and the usual hints are on the map's
	// panel and list. That box is the character panel's; the text stays only
	// where the panel's pictures are missing.
	FullEngineCoopClientMapTeamRect statusBox;
	const bool compact = mapShown && (MapTeamShown || MapBattleShown) && FullEngineCoopClientMapTeamStatusBox(statusBox);
	if (compact) columnBottom = (std::min)(columnBottom, statusBox.y + statusBox.height - 2);
	if (compact) SetFontDestBuffer(FRAME_BUFFER, statusBox.x, statusBox.y, statusBox.x + statusBox.width, columnBottom, FALSE);
	else if (mapShown) SetFontDestBuffer(FRAME_BUFFER, 0, 0, mapLeft - 2, columnBottom, FALSE);
	StatusColumn Column(compact ? statusBox.x + 8 : 24, compact ? statusBox.y + 8 : 24,
		compact ? statusBox.x + statusBox.width - 8 : mapShown ? mapLeft - 4 : SCREEN_WIDTH - 24, columnBottom);
	// Between the map and the sectors stock's picture speaks for itself.
	const bool quiet = !mapShown && CoopClientSceneQuiet();
	const bool character = compact && haveCampaign && RenderMapCharacter(runtime);
	if (character)
	{
		try
		{
			MapNotes.begin(campaign.sessionEpoch, !MapNotesTold);
			Column.tell(MapNotes);
		}
		catch (...) { Column.stop(); }
	}
	MapNotesTold = character;
	SetFont(FONT12ARIAL);
	SetFontForeground(FONT_MCOLOR_LTYELLOW);
	if (RetirementConfirmation.pending())
		Column.print(58, RetirementConfirmation.armed()
			? L"Press Alt+X again to permanently leave this server, or Esc to cancel."
			: L"Release X, then press Alt+X again to confirm leaving this server.");
	else if (runtime.retired())
		Column.print(58, L"This client state directory permanently left. A different client state directory may take the seat.");
	else if (runtime.selfRetirementPending())
		Column.print(58, L"Leaving the server at its next committed boundary...");
	else if (phase == FullEngineCoopClientConnectionPhase::Failed)
	{
		SetFontForeground(FONT_MCOLOR_LTRED);
		Column.print(58, L"The server session failed. See the client log for details.");
	}
	else if (quiet) {}
	else if (phase == FullEngineCoopClientConnectionPhase::Reconnecting)
	{
		SetFontForeground(FONT_MCOLOR_LTRED);
		Column.print(58, L"Connection unavailable. Reconnecting to the server automatically...");
	}
	else if (phase == FullEngineCoopClientConnectionPhase::OpeningSession)
		Column.print(58, L"Opening the server session...");
	else if (phase == FullEngineCoopClientConnectionPhase::SynchronizingCampaign)
		Column.print(58, L"Waiting for the campaign from the server...");
	else if (haveCampaign && campaign.arrival.decision)
	{
		// The short form shows the arrival itself; see below.
		if (!compact) Column.print(58, L"The campaign is paused for a server arrival decision.");
	}
	else if (haveCampaign && campaign.phase == CoopSession::CoopCampaignPhase::Strategic)
	{
		if (!compact) Column.print(58, L"Strategic campaign: either player can order shared travel and arrival actions.");
	}
	if (quiet) Column.stop();
	// A retained command result is historical feedback. It must never replace
	// the current connection/recovery phase while presentation is unavailable.
	if (HaveSendResult)
	{
		SetFontForeground(FONT_MCOLOR_LTRED);
		Column.print(118, L"Last command: %ls", SendResultName(LastSendResult));
	}
	if (haveCampaign)
	{
		const auto text = BuildFullEngineCoopClientCampaignStatusText(&campaign, localLeader);
		SetFont(FONT10ARIAL);
		SetFontForeground(FONT_MCOLOR_LTGRAY);
		if (!compact) Column.print(150, L"%ls", text.clock.data());
		// In stock's small character panel box the prompts and results come
		// first: the leader line and the held-time note go last, where the
		// box's foot drops them when nothing else is left to show.
		if (!compact) Column.print(164, L"%ls", text.leader.data());
		CoopSession::CoopCampaignEconomy economy; CoopSession::CoopCampaignAimQuotes quotes;
		CoopSession::CoopCampaignHireResult hireResult; CoopSession::CoopCampaignActionResult heldAction; CoopSession::CoopCampaignTimeResult heldTime;
		bool hirePending = false, heldActionPending = false, heldTimePending = false;
		const bool haveEconomy = runtime.campaignEconomy(economy), haveQuotes = runtime.campaignAimQuotes(quotes);
		const bool haveHireResult = runtime.campaignHireFeedback(hireResult,hirePending);
		(void)runtime.campaignActionFeedback(heldAction,heldActionPending); (void)runtime.campaignTimeFeedback(heldTime,heldTimePending);
		CampaignHireInput.synchronize(&campaign,haveEconomy ? &economy : nullptr,haveQuotes ? &quotes : nullptr,
			!runtime.selfRetirementPending() && !runtime.retired() && !RetirementConfirmation.pending(),hirePending || heldActionPending || heldTimePending);
		if (CampaignHireInput.open())
		{
			RenderCampaignHiring(runtime,campaign,haveEconomy ? &economy : nullptr,haveQuotes ? &quotes : nullptr,haveHireResult ? &hireResult : nullptr,hirePending);
			RenderMapContract(runtime);
			RenderMapAssign(runtime);
			RenderFullEngineCoopClientMapPaused(false);
			return;
		}
		if (campaign.arrival.decision && !compact)
			Column.print(190, L"Time is held until a player resolves this arrival.");
		if (campaign.phase == CoopSession::CoopCampaignPhase::Strategic)
		{
			if (!campaign.arrival.decision && !(compact && MapPanelShown))
				Column.print(190, !localLeader ? L"Strategic time is controlled by the designated leader."
				: MapPanelShown ? L"Time: the arrows under the map, Space to start or stop, + and - for the speed."
				: L"Stock's time controls could not be shown; see the client log.");
			CoopSession::CoopCampaignTimeResult result;
			bool pending = false;
			const bool haveResult = runtime.campaignTimeFeedback(result, pending);
			using TimeOutcome = CoopSession::CoopCampaignTimeOutcome;
			// Stock's boxes have said the last three.
			const bool said = result.outcome == TimeOutcome::Applied || result.outcome == TimeOutcome::NotLeader ||
				result.outcome == TimeOutcome::NoUsableMercs || result.outcome == TimeOutcome::InfestedMine;
			const wchar_t* const words = FullEngineCoopClientCampaignTimeOutcomeText(result.outcome);
			if (pending) Column.only(210, L"Waiting for the server's time-control result...");
			else if (haveResult && said) Column.only(210, L"Last time request: %ls", words);
			else if (haveResult) Column.answer(210, result.request.requestId, L"%ls", words);
		}
		if (campaign.arrival.decision && !MapView.open())
		{
			SetFontForeground(FONT_MCOLOR_LTYELLOW);
			using Stage = CoopSession::CoopCampaignArrivalStage;
			Column.only(236, L"%ls", text.arrival.data());
			if (campaign.arrival.stage == Stage::Failed || campaign.arrival.stage == Stage::Unsupported)
				Column.print(252, L"%ls", text.arrivalDetail.data());
			else Column.only(252, L"%ls", text.arrivalDetail.data());
		}
		CoopSession::CoopCampaignGroups groups;
		CoopSession::CoopCampaignActionResult actionResult;
		CoopSession::CoopCampaignTimeResult currentTimeResult;
		bool actionPending = false, timePending = false;
		const bool haveGroups = runtime.campaignGroups(groups);
		const bool haveActionResult = runtime.campaignActionFeedback(actionResult, actionPending);
		(void)runtime.campaignTimeFeedback(currentTimeResult, timePending);
		CampaignActionInput.synchronize(&campaign, haveGroups ? &groups : nullptr,
			!runtime.selfRetirementPending() && !runtime.retired() && !RetirementConfirmation.pending(), actionPending || timePending || hirePending);
		if (campaign.phase == CoopSession::CoopCampaignPhase::Strategic)
		{
			SetFontForeground(FONT_MCOLOR_LTGRAY);
			using Kind = CoopSession::CoopCampaignArrivalKind;
			using Stage = CoopSession::CoopCampaignArrivalStage;
			const auto& arrival = campaign.arrival;
			if (MapView.open())
				Column.print(282, MapView.battle() ? L"The battle goes on. Esc or M goes back to it."
					: L"The sector stays loaded. Esc or M goes back to it.");
			else if (arrival.decision)
			{
				if (arrival.kind == Kind::WildernessNpc && arrival.stage == Stage::Pending)
				{
					// Stock's OK or Continue/Stop box over the map answers it (S4c).
					if (!MapNoticeShown) Column.print(282, L"Stock's notice could not be shown; see the client log.");
				}
				else if (arrival.kind == Kind::Battle && arrival.stage == Stage::Prepared)
				{
					// Stock's pre-battle panel over the map answers it (S4a).
					if (!MapBattleShown) Column.print(282, L"Stock's pre-battle panel could not be shown; see the client log.");
				}
				else if (arrival.kind == Kind::Battle && arrival.stage == Stage::ReinforcementsRequired)
				{
					// Stock's YES/NO box over the map asks it (S4b).
					if (!MapReinforcementShown) Column.print(282, L"Stock's reinforcement question could not be shown; see the client log.");
				}
				else if (arrival.kind == Kind::CoordinateAttack && arrival.stage == Stage::Pending)
				{
					// Stock's YES/NO box over the map asks it (wall 2).
					if (!MapCoordinationShown) Column.print(282, L"Stock's coordination question could not be shown; see the client log.");
				}
				else Column.print(282, L"No supported remote choice is available for this arrival.");
			}
			else if (const auto* group = haveGroups ? CampaignActionInput.selectedGroup(groups) : nullptr)
			{
				// The list shows the selected merc; the keys' squad is that merc's.
				if (!compact)
				{
					Column.print(236, L"Selected group %u:%u at %lc%u (level %u) | %u mercs",
						static_cast<unsigned>(group->id.slot), static_cast<unsigned>(group->id.incarnation),
						static_cast<wint_t>(L'A' + group->y - 1), static_cast<unsigned>(group->x),
						static_cast<unsigned>(group->z), static_cast<unsigned>(group->memberCount));
				}
				if (group->betweenSectors)
					Column.only(282, L"On the way to %lc%u, there on day %u at %02u:%02u. It can be sent on from there.",
						static_cast<wint_t>(L'A' + group->nextY - 1), static_cast<unsigned>(group->nextX),
						group->arrivalMinutes / 1440u, (group->arrivalMinutes / 60u) % 24u, group->arrivalMinutes % 60u);
				else if (group->vehicle || group->z)
					Column.only(282, group->vehicle ? L"This squad cannot be sent from the map right now."
						: L"The Tactical button under the map enters this sector.");
				else Column.only(282, L"To travel, click the squad's sector twice, say who goes, then click the destination twice.");
				// The leader hands the time controls on from stock's clock (S5d).
				if (localLeader && campaign.timeLeaderReady && campaign.readyPeers >= 2 && !actionPending)
					Column.hint(336, L"Right-click the clock to hand the time controls to the other player.");
				if (campaign.contractsDue)
				{
					SetFontForeground(FONT_MCOLOR_LTYELLOW);
					Column.print(318, L"%u contract(s) have ended: time is held until each is extended or dismissed (contract column).",
						static_cast<unsigned>(campaign.contractsDue));
					SetFontForeground(FONT_MCOLOR_LTGRAY);
				}
			}
			else if (haveGroups) Column.hint(236, FullEngineCoopClientNoSquadText(&groups));
			else Column.only(236, L"%ls", FullEngineCoopClientNoSquadText(nullptr));
			if (actionPending) Column.only(336, L"Waiting for the server's campaign-action result...");
			else if (haveActionResult && !MapTravelRefusal.told(actionResult))
			{
				const wchar_t* const renewal = actionResult.request.action == CoopSession::CoopCampaignAction::ExtendContract &&
					actionResult.outcome == CoopSession::CoopCampaignActionOutcome::NativeRejected
					? CoopClientContractRefusal(actionResult.nativeDetail) : nullptr;
				const wchar_t* const words = FullEngineCoopClientCampaignActionOutcomeText(actionResult.outcome);
				if (renewal != nullptr) Column.answer(336, actionResult.request.requestId, L"%ls", renewal);
				else if (actionResult.outcome == CoopSession::CoopCampaignActionOutcome::Applied)
					Column.only(336, L"Last campaign action: %ls", words);
				else Column.answer(336, actionResult.request.requestId, L"%ls", words);
			}
			if (!campaign.arrival.decision)
			{
				if (haveEconomy && economy.available)
				{
					if (!compact) Column.only(358, L"Shared funds: $%d",int(economy.balance));
				}
				else Column.only(358, L"Waiting for the server's campaign balance and AIM offers...");
				const wchar_t* const hired = FullEngineCoopClientCampaignHireOutcomeText(hireResult.outcome);
				if (hirePending) Column.only(380, L"Waiting for the server's hire result...");
				else if (haveHireResult && hireResult.outcome == CoopSession::CoopCampaignHireOutcome::Applied)
					Column.only(380, L"Last hire: %ls", hired);
				else if (haveHireResult) Column.answer(380, hireResult.request.requestId, L"%ls", hired);
			}
		}
		if (compact)
		{
			SetFont(FONT10ARIAL);
			SetFontForeground(FONT_MCOLOR_LTGRAY);
			if (!character) Column.print(400, L"%ls", text.leader.data());
			// Stock's clock and speed show the rest of that line.
			else if (!CoopSession::IsZero(campaign.timeLeader)) Column.print(400, L"%ls", localLeader ? L"You have the time controls."
				: campaign.timeLeaderReady ? L"The other player has the time controls."
				: L"The player who has the time controls is offline.");
			if (campaign.arrival.decision && !MapView.open()) Column.only(418, L"Time is held until a player resolves this arrival.");
		}
	}
	if (character) MapNotes.end();
	// Stock's pre-battle panel over the status text (S4a), then stock's
	// contract and assignment menus and their boxes over everything else
	// (S2b, S2c).
	SetFontDestBuffer(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, FALSE);
	if (mapShown) RenderCoopClientMapInventory();
	RenderMapBattle(runtime, haveCampaign ? &campaign : nullptr);
	RenderMapContract(runtime);
	RenderMapAssign(runtime);
	RenderMapSectorBox();
	RenderFullEngineCoopClientMapRoutes();
	// Stock's map note over the panel and menus, as its overlay draws (M1b).
	RenderFullEngineCoopClientMapNote();
	// The inventories' questions lie under the boxes that take the click before them: one of
	// those may come while a question stands, and nobody may answer what they do not see.
	RenderCoopClientMapInventoryQuestion();
	RenderMapReinforcement(haveCampaign ? &campaign : nullptr);
	RenderMapCoordination(haveCampaign ? &campaign : nullptr);
	RenderMapNotice(haveCampaign ? &campaign : nullptr);
	RenderMapTimeLead();
	RenderMapTravelRefusal();
	RenderCoopClientMapStart({pMapScreenJustStartedHelpText[0], pMessageStrings[MSG_OK], pMessageStrings[MSG_YES],
		pMessageStrings[MSG_NO]});
	// Stock's "Game Paused" box over everything (S5c), except a box on the
	// time controls (S5d), until it is answered, and a campaign decision's box
	// (11.25).
	RenderFullEngineCoopClientMapPaused(MapPausedShown && !MapTimeLead.shown() && !MapTravelRefusal.shown() &&
		!(haveCampaign && (campaign.meanwhile.id || campaign.battleNotice.id || campaign.surrenderOffer)));
	if (!MapUncovered()) MapEscapeRests = FullEngineCoopClientMessageClock() + 1000;
	else if (!CoopClientMapInventoryCovers(gusMouseXPos, gusMouseYPos))
		WantCoopClientMapTip({MapTeamShown ? &MapTeam : nullptr, MapTeamKnown ? &MapTeamReplica : nullptr, MapPanelShown,
			haveCampaign && campaign.playerPaused, gusMouseXPos, gusMouseYPos});
	// The questions and refusals of the map over a loaded sector.
	if (MapView.open()) RenderTacticalBox();
	RenderMapBoxes(!MapShown ? CoopClientBoxPlace::None
		: campaign.arrival.decision ? CoopClientBoxPlace::MapInBattle : CoopClientBoxPlace::Map);
}

// The sector is not drawn yet: the way to it and stock's loading picture, with what the
// player must know. The keys go on working, so that Alt+X leaves a sector that cannot
// be drawn.
void RenderPresentation(const FullEngineCoopClientPresentationView& view) noexcept
{
	(void)DrawCoopClientScene();
	using Result = FullEngineCoopClientPresentationWorldResult;
	const Result result = GetFullEngineCoopClientPresentationResult();
	StatusColumn Column(24, 24, SCREEN_WIDTH - 24);
	SetFont(FONT12ARIAL);
	SetFontForeground(FONT_MCOLOR_LTYELLOW);
	if (RetirementConfirmation.pending())
		Column.print(58, RetirementConfirmation.armed()
			? L"Press Alt+X again to permanently leave this server, or Esc to cancel."
			: L"Release X, then press Alt+X again to confirm leaving this server.");
	else if (HaveSendResult && LastSendWorldGeneration == view.state.worldGeneration)
	{
		SetFontForeground(FONT_MCOLOR_LTRED);
		Column.print(58, L"Last command: %ls", SendResultName(LastSendResult));
	}
	else if (result != Result::Waiting && result != Result::Ready)
	{
		SetFontForeground(FONT_MCOLOR_LTRED);
		Column.print(58, L"This sector cannot be shown. See the client log for details.");
	}
}
}

namespace
{
FullEngineCoopClientCursor LastCursorChoice = FullEngineCoopClientCursor::Normal;

// Stock's AP number and chance bar on the cursor (slice 8).
FullEngineCoopClientCursorDecorator CursorDecorator;
FullEngineCoopClientCursorDecorationRecord LastCursorDecoration;
std::uint64_t CursorDecorationSession = 0;
std::uint64_t CursorDecorationWorld = 0;
static_assert(FullEngineCoopClientCursorNumberWhite == FONT_MCOLOR_WHITE,
	"the cursor number's colour must be stock's FONT_MCOLOR_WHITE");
static_assert(FullEngineCoopClientCursorNumberDark == FONT_NEARBLACK,
	"the cursor number's flash colour must be stock's FONT_NEARBLACK");

bool FitsInt16(int value) noexcept
{
	return value >= (std::numeric_limits<INT16>::min)() && value <= (std::numeric_limits<INT16>::max)();
}

constexpr std::uint64_t WaitCursorMs = 400;

// Stock's cursor on the screen now (UICursorDefines), or CoopClientOwnCursor.
std::uint16_t BattleCursorShown = CoopClientOwnCursor;

// What another action under the mouse costs (CurrentPointerPreviewKey), or not ready.
FullEngineCoopClientPresentationMovePreview CurrentPointerPreview() noexcept
{
	FullEngineCoopClientPresentationMovePreview preview;
	FullEngineCoopClientRuntime& runtime = GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView presentation;
	CoopSession::CoopTacticalPreviewResult answered;
	CoopSession::CoopTacticalPreviewRequest pending;
	if (ShotPreviewAskedId == 0 || ShotPreviewAsked.kind != CoopSession::CoopTacticalPreviewKind::Pointer ||
		!runtime.presentationView(presentation) || !(CurrentPointerPreviewKey(presentation) == ShotPreviewAsked) ||
		!runtime.tacticalPreview(answered, pending) || answered.request.requestId != ShotPreviewAskedId ||
		!answered.computed)
		return preview;
	preview.ready = true;
	preview.possible = answered.outcome == CoopSession::CoopTacticalPreviewOutcome::Ready;
	preview.grid = ShotPreviewAsked.targetGrid;
	preview.actionPoints = answered.actionPoints;
	preview.availablePoints = answered.availablePoints;
	return preview;
}

// The policy chooses from the authority's previews; sgp draws into the
// cursor's box as stock's DrawMouseText and DrawChanceToHitBars do. A failed
// decoration never fails the cursor: its plain picture is already drawn.
void DecorateCursor(FullEngineCoopClientCursor choice) noexcept
{
	FullEngineCoopClientCursorDecorationRecord record;
	FullEngineCoopClientPresentationView presentation;
	if (!GetFullEngineCoopClientRuntime().presentationView(presentation) || presentation.snapshot == nullptr)
	{
		LastCursorDecoration = record;
		return;
	}
	// Another session or world starts stock's smoothing and flash afresh.
	if (presentation.state.sessionEpoch != CursorDecorationSession ||
		presentation.state.worldGeneration != CursorDecorationWorld)
	{
		CursorDecorator.reset();
		CursorDecorationSession = presentation.state.sessionEpoch;
		CursorDecorationWorld = presentation.state.worldGeneration;
	}
	FullEngineCoopClientCursorDecorationInput input;
	input.cursor = choice;
	input.turnBasedCombat = TurnBasedCombat(presentation);
	const FullEngineCoopClientPresentationMovePreview move = CurrentMovePreview();
	input.movePriced = move.ready;
	input.moveCost = move.actionPoints;
	input.movePoints = move.availablePoints;
	const FullEngineCoopClientPresentationShotPreview shot = CurrentShotPreview();
	input.shotPriced = shot.ready;
	input.shotCost = shot.actionPoints;
	input.shotPoints = shot.availablePoints;
	input.shotChanceCount = shot.chanceCount;
	input.shotChances = shot.chances;
	const FirstAidPreviewAnswer aid = CurrentFirstAidPreview();
	input.aidPriced = aid.ready && aid.priced;
	input.aidCost = aid.actionPoints;
	input.aidPoints = aid.availablePoints;
	const HandItemPreviewAnswer hand = CurrentHandItemPreview();
	input.handPriced = hand.useful;
	input.handCost = hand.actionPoints;
	input.handPoints = hand.availablePoints;
	// The price is for an unaimed blow or shot; an empty gun nobody can load has none.
	const FullEngineCoopClientPresentationMovePreview other = CurrentPointerPreview();
	input.pointerPriced = other.ready && choice != FullEngineCoopClientCursor::Exchange && Controller.attackAimTime() == 0 && BattleCursorShown != BAD_RELOAD_UICURSOR;
	input.pointerCost = other.actionPoints;
	input.pointerPoints = other.availablePoints;
	input.pointerPossible = other.possible;
	const CoopClientNumberPlace place = CoopClientCursorNumberPlace(BattleCursorShown);
	if (BattleCursorShown != CoopClientOwnCursor)
	{
		input.movePriced = input.movePriced && BattleCursorShown != CANNOT_MOVE_UICURSOR &&
			BattleCursorShown != FLOATING_X_UICURSOR && BattleCursorShown != NO_UICURSOR;
		input.placed = true;
		input.placedCentred = place.centred;
		input.placedX = place.x;
		input.placedY = place.y;
	}
	const TacticalActorSnapshot* const shooter = presentation.snapshot->find(Controller.selectedActor());
	const int fireMode = shooter != nullptr ? shooter->weaponMode : WM_NORMAL;
	input.fullAuto = FireControlModel::FullAutoMode(fireMode);
	input.singleShot = shooter != nullptr && !input.fullAuto && !FireControlModel::BurstMode(fireMode);
	input.shotRounds = shot.rounds;
	input.shotLastStep = Controller.attackRoundsLast();
	input.shotLoaded = shot.loadedRounds;
	input.shotSpread = Controller.spreading();
	input.bodyPart = Controller.attackLocked() && Controller.attackBodyPart() != AIM_SHOT_RANDOM;
	input.chanceCursorOption = gGameSettings.fOptions[TOPTION_CTH_CURSOR] != FALSE;
	record.option = input.chanceCursorOption;
	record.composed = CursorDecorator.compose(input, FullEngineCoopClientMessageClock());
	if (record.composed.number && BattleCursorShown != CoopClientOwnCursor && place.onTile)
	{
		// A confirmed move's number stands on its tile, not on the mouse.
		ShowCoopClientBattleTileNumber(record.composed.value,
			record.composed.color == FullEngineCoopClientCursorNumberDark);
		record.numberDrawn = true;
	}
	PresentationCursorBox box;
	if ((!record.composed.number && !record.composed.bar && !record.composed.rounds && !record.composed.bodyPart) ||
		!GetPresentationCursorBox(box))
	{
		LastCursorDecoration = record;
		return;
	}
	record.boxKnown = true;
	record.hotX = box.hotX;
	record.hotY = box.hotY;
	record.width = box.width;
	record.height = box.height;
	PresentationCursorDecoration decoration;
	if (record.composed.number)
	{
		// Stock's %d in TINYFONT1 over no background, with the default shadow.
		decoration.text.font = TINYFONT1;
		swprintf(decoration.text.text, L"%d", static_cast<int>(record.composed.value));
		decoration.text.foreground = record.composed.color;
		decoration.text.background = FONT_MCOLOR_BLACK;
		decoration.text.shadow = DEFAULT_SHADOW;
		decoration.text.centred = record.composed.centred ? TRUE : FALSE;
		decoration.text.x = record.composed.x;
		decoration.text.y = record.composed.y;
	}
	// Stock's DrawMouseText: the other lines in TINYFONT1 around the centre. The
	// part of the body stands below the number, the rounds of full auto above
	// it, or beside its two bars; without those bars the loaded rounds show too.
	const auto note = [&decoration](std::size_t index, UINT8 colour, INT16 shiftY) -> PresentationCursorText&
	{
		PresentationCursorText& line = decoration.notes[index];
		line.font = TINYFONT1;
		line.foreground = colour;
		line.background = FONT_MCOLOR_BLACK;
		line.shadow = DEFAULT_SHADOW;
		line.centred = TRUE;
		line.shiftY = shiftY;
		return line;
	};
	const INT16 lineHeight = static_cast<INT16>(GetFontHeight(TINYFONT1));
	if (record.composed.bodyPart)
	{
		const TacticalActorSnapshot* const target = presentation.snapshot->find(Controller.attackTarget());
		const STR16 name = target != nullptr && target->presentation.bodyType == CROW ? TacticalStr[CROW_HIT_LOCATION_STR]
			: Controller.attackBodyPart() == AIM_SHOT_LEGS ? TacticalStr[LEGS_HIT_LOCATION_STR]
			: Controller.attackBodyPart() == AIM_SHOT_TORSO ? TacticalStr[TORSO_HIT_LOCATION_STR]
			: choice == FullEngineCoopClientCursor::Knife ? TacticalStr[NECK_HIT_LOCATION_STR]
			: TacticalStr[HEAD_HIT_LOCATION_STR];
		swprintf(note(0, FONT_MCOLOR_WHITE, 12).text, L"%ls", name);
	}
	if (record.composed.rounds)
	{
		const bool besideBars = !record.composed.loaded;
		PresentationCursorText& count = note(1, record.composed.roundsLast ? FONT_ORANGE : FONT_MCOLOR_LTYELLOW,
			static_cast<INT16>((besideBars ? -15 : -10) - lineHeight));
		if (besideBars) count.column = 46;
		swprintf(count.text, L"%d", static_cast<int>(record.composed.roundsValue));
		if (record.composed.loaded)
			swprintf(note(2, record.composed.roundsLast ? FONT_ORANGE : FONT_MCOLOR_LTYELLOW,
				static_cast<INT16>(7 + lineHeight)).text, L"%d", static_cast<int>(record.composed.loadedValue));
	}
	// Stock's bars (DrawChanceToHitBars): the geometry, fill and colours of one
	// bar for a single shot; more than one stand higher, all in the first's colours.
	for (std::size_t row = 0; row < record.composed.barCount && row < std::size(decoration.bars); ++row)
	{
		const CursorStateModel::ChanceBarGeometry geometry = CursorStateModel::ComputeChanceBarGeometry(
			box.hotX, box.hotY, box.width, box.height, record.composed.barCount > 1, row);
		if (geometry.drawable() && FitsInt16(geometry.left) && FitsInt16(geometry.right) &&
			FitsInt16(geometry.top) && FitsInt16(geometry.top + 3))
		{
			const CursorStateModel::ChanceBarPalette colours =
				CursorStateModel::ChanceBarColors(record.composed.shown);
			const auto rgb = [](CursorStateModel::ChanceBarRgb colour)
			{ return FROMRGB(colour.red, colour.green, colour.blue); };
			PresentationCursorBar& bar = decoration.bars[decoration.barCount++];
			bar.left = static_cast<INT16>(geometry.left);
			bar.right = static_cast<INT16>(geometry.right);
			bar.top = static_cast<INT16>(geometry.top);
			bar.interior = static_cast<UINT16>(geometry.interiorPixels);
			bar.fill = static_cast<UINT16>(CursorStateModel::ChanceBarFillPixels(
				static_cast<std::size_t>(geometry.interiorPixels), record.composed.bars[row]));
			bar.borderTop = rgb(colours.borderTop);
			bar.borderBottom = rgb(colours.borderBottom);
			bar.bar = rgb(colours.bar);
			bar.background = rgb(colours.background);
			bar.lowerBar = rgb(colours.lowerBar);
			bar.lowerBackground = rgb(colours.lowerBackground);
			if (row != 0) continue;
			record.barLeft = bar.left;
			record.barTop = bar.top;
			record.barInterior = bar.interior;
			record.barFill = bar.fill;
		}
	}
	PresentationCursorDecorated drawn;
	(void)DecoratePresentationCursor(decoration, &drawn);
	record.numberDrawn = drawn.text != FALSE;
	record.numberX = drawn.textX;
	record.numberY = drawn.textY;
	record.barDrawn = drawn.bars != 0;
	record.bodyPartDrawn = (drawn.notes & 1u) != 0;
	record.roundsDrawn = (drawn.notes & 2u) != 0;
	LastCursorDecoration = record;
}

// Stock's cursor picture for the item in the selected merc's hand.
UINT32 HandItemCursorIndex(bool useful) noexcept
{
	FullEngineCoopClientPresentationView presentation;
	const TacticalActorSnapshot* const merc = GetFullEngineCoopClientRuntime().presentationView(presentation) &&
		presentation.snapshot != nullptr ? presentation.snapshot->find(Controller.selectedActor()) : nullptr;
	return merc != nullptr
		? FullEngineCoopClientHandItemCursor(merc->loadout.primaryHand.item, useful, ActorUnderMouse()) : CURSOR_NORMAL;
}

UINT32 CursorIndexFor(FullEngineCoopClientCursor cursor) noexcept
{
	using Cursor = FullEngineCoopClientCursor;
	// SetUpCursorForStrategicMap.
	if (cursor == Cursor::MapFoot && CoopClientHelicopterPlotting()) return CURSOR_CHOPPER;
	if (cursor == Cursor::MapFoot && MapPlot.drives()) return CURSOR_STRATEGIC_VEHICLE;
	if (cursor == Cursor::Walk || cursor == Cursor::Run || cursor == Cursor::Door || cursor == Cursor::Pickup ||
		cursor == Cursor::PickupCombat || cursor == Cursor::ExitGrid)
	{
		FullEngineCoopClientPresentationView shown;
		TacticalEntityId hovered;
		(void)HoveredActor(hovered);
		if (const UINT32 vehicle = CoopClientVehicleCursor(Controller.selectedActor(), hovered,
				GetFullEngineCoopClientRuntime().presentationView(shown) && TurnBasedCombat(shown))) return vehicle;
	}
	switch (cursor)
	{
		case Cursor::Walk: return CURSOR_WALK1;
		case Cursor::Run: return CURSOR_RUN1;
		case Cursor::Target: return CURSOR_TARGET;
		case Cursor::Punch: return CURSOR_PUNCHRED;
		case Cursor::Knife: return CURSOR_KNIFE_REG;
		case Cursor::Throw: return CURSOR_GOOD_THROW;
		case Cursor::Door: return CURSOR_HANDGRAB;
		case Cursor::Aid: return CURSOR_CROSS_REG;
		case Cursor::AidActive: return CURSOR_CROSS_ACTIVE;
		// TALK_A_UICURSOR over somebody, TALK_NA_UICURSOR over nobody.
		case Cursor::Talk: return CURSOR_REDTALK;
		case Cursor::TalkNobody: return CURSOR_TALK;
		case Cursor::Waiting: return CURSOR_WAIT_NODELAY;
		case Cursor::ExitGrid: return CURSOR_EXIT_GRID;
		case Cursor::Look: return CURSOR_LOOK;
		case Cursor::MilitiaTile: return CURSOR_REMOTE_GRAY;
		case Cursor::Pickup: return CURSOR_NORMGRAB;
		case Cursor::PickupCombat: return CURSOR_HANDGRAB;
		case Cursor::ExitNorth: return CURSOR_EXIT_NORTH;
		case Cursor::ExitEast: return CURSOR_EXIT_EAST;
		case Cursor::ExitSouth: return CURSOR_EXIT_SOUTH;
		case Cursor::ExitWest: return CURSOR_EXIT_WEST;
		case Cursor::NoExitNorth: return CURSOR_NOEXIT_NORTH;
		case Cursor::NoExitEast: return CURSOR_NOEXIT_EAST;
		case Cursor::NoExitSouth: return CURSOR_NOEXIT_SOUTH;
		case Cursor::NoExitWest: return CURSOR_NOEXIT_WEST;
		case Cursor::ConfirmExitNorth: return CURSOR_CONEXIT_NORTH;
		case Cursor::ConfirmExitEast: return CURSOR_CONEXIT_EAST;
		case Cursor::ConfirmExitSouth: return CURSOR_CONEXIT_SOUTH;
		case Cursor::ConfirmExitWest: return CURSOR_CONEXIT_WEST;
		case Cursor::MapFoot: return CURSOR_STRATEGIC_FOOT;
		case Cursor::MapConfirm: return CURSOR_CHECKMARK;
		case Cursor::HandItem: return HandItemCursorIndex(true);
		case Cursor::HandItemIdle: return HandItemCursorIndex(false);
		case Cursor::Jump: return CURSOR_JUMP_OVER;
		case Cursor::Place:
		case Cursor::NoUse: return CURSOR_INVALID_ACTION;
		case Cursor::Exchange: return CURSOR_EXCHANGE_PLACES;
		case Cursor::MapBullseye: return CURSOR_STRATEGIC_BULLSEYE;
		case Cursor::HeldItem: // drawn from the item's picture, not the database
		case Cursor::Hidden: // no picture at all
		case Cursor::Normal: break;
	}
	return CURSOR_NORMAL;
}

// The item on stock's item cursor (11.19), also over a teammate's panel (11.14),
// where the panel names it as the passed item; 0 with nothing held.
std::uint16_t HeldItemShown() noexcept
{
	FullEngineCoopClientPresentationInventoryControls panel;
	if (!Controller.inventoryOpen() || !CaptureFullEngineCoopClientPresentationInventoryControls(panel)) return 0;
	if (panel.transferSource.valid()) return panel.transferItem;
	if (panel.selectedSourceSlot == FullEngineCoopClientInventoryNoSlot) return 0;
	FullEngineCoopClientPresentationView held;
	const auto* owner = GetFullEngineCoopClientRuntime().presentationView(held) && held.snapshot != nullptr
		? held.inventoryFor(Controller.selectedActor()) : nullptr;
	if (owner != nullptr)
		for (const auto& summary : owner->slots)
			if (summary.slot == panel.selectedSourceSlot) return summary.item;
	return 0;
}

FullEngineCoopClientCursorInput CurrentCursorInput() noexcept
{
	FullEngineCoopClientCursorInput input;
	if (CoopClientSceneShown()) return input;
	// Stock's plain arrow over a message box (11.24, 11.25).
	if (TacticalBoxShown() || CampaignBoxDrawn) return input;
	if (CoopClientVehicleBoxShown() || CoopClientSeatMenuOpen()) return input;
	if (CoopClientGamePaused() || CoopClientMilitiaMenuUp() || CoopClientSkillBoxUp() || CoopClientItemMenuUp() ||
		CoopClientMapBoxShown() || CoopClientMapInventoryAsks()) return input;
	// And under its menus.
	if (BattleMenuOpen()) return input;
	// And everywhere while the talk panel is up (11.27a).
	CoopSession::CoopConversation conversation;
	if (OpenConversation(conversation)) return input;
	// Stock's plain arrow on its overhead map too.
	if (CoopClientOverheadMapOpen()) return input;
	// And over the boxes people speak in.
	if (OverCoopClientSpeech(gusMouseXPos, gusMouseYPos)) return input;
	// The tactical presentation is ready only while the tactical view is
	// shown (the world unloads for the map).
	input.ready = GetFullEngineCoopClientPresentationReadiness().ready() && !MapView.open();
	// The strategic map's plot (S1): stock's foot over the map, the checkmark
	// over the destination a second click confirms (mapscreen.cpp).
	FullEngineCoopClientMapPlot::Sector overMap;
	if (!input.ready && MapShown && MapPlot.plotting() &&
		FullEngineCoopClientMapSectorAt(gusMouseXPos, gusMouseYPos, overMap))
	{
		input.mapPlotting = true;
		input.overPlotEnd = MapPlot.confirms(overMap);
	}
	if (!input.ready && MapShown && CoopClientHelicopterPlotting() &&
		FullEngineCoopClientMapSectorAt(gusMouseXPos, gusMouseYPos, overMap))
	{
		input.mapPlotting = true;
		input.overPlotEnd = CoopClientHelicopterConfirming() && overMap == CoopClientHelicopterEnd();
	}
	// Stock's bullseye over the map while the landing zone is moved.
	input.mapLanding = !input.ready && MapShown && MapLanding.choosing() &&
		FullEngineCoopClientMapSectorAt(gusMouseXPos, gusMouseYPos, overMap);
	input.overViewport = gusMouseXPos >= gsVIEWPORT_START_X && gusMouseXPos < gsVIEWPORT_END_X &&
		gusMouseYPos >= gsVIEWPORT_WINDOW_START_Y && gusMouseYPos < gsVIEWPORT_WINDOW_END_Y;
	input.inventoryOpen = Controller.inventoryOpen();
	input.heldItem = HeldItemShown();
	if (!input.ready && MapShown)
	{
		input.heldItem = CoopClientMapInventoryHeld();
		input.heldOnMap = input.heldItem != 0;
	}
	input.targetingAttack = Controller.targetingAttack();
	input.meleeTargeting = Controller.meleeTargeting();
	input.throwTargeting = Controller.throwTargeting();
	input.useTargeting = Controller.useTargeting();
	input.handItemUseful = input.useTargeting && CurrentHandItemPreview().useful;
	input.selectingDoor = Controller.selectingDoor();
	input.lookCursor = LookCursorUp();
	input.militiaTile = CoopClientMilitiaPicksTile();
	input.talkCursor = TalkCursorUp();
	input.handCursor = HandCursorUp();
	input.changingStance = StanceArrows.active();
	FullEngineCoopClientPresentationView doorPresentation;
	if (input.overViewport && GetFullEngineCoopClientRuntime().presentationView(doorPresentation) &&
		doorPresentation.snapshot != nullptr)
	{
		const FullEngineCoopClientControllerView doorView = ControllerView(doorPresentation);
		const std::int32_t loot = LootTileUnderMouse(doorView);
		input.noUse = HandHasNoUse(doorPresentation.snapshot);
		input.overPlace = PlaceUnderMouse(doorPresentation.snapshot) != 0;
		input.overVictim = VictimUnderMouse(doorView) != nullptr;
		input.overJump = JumpUnderMouse(doorPresentation, doorView);
		input.overExchange = ExchangeUnderMouse(SquadView(doorPresentation, doorView), doorView);
		input.overUsableDoor = !ActorUnderMouse() &&
			Controller.doorReachable(doorView, DoorTileMeant(doorView, loot, static_cast<std::int32_t>(gusMouseXPos),
				static_cast<std::int32_t>(gusMouseYPos), input.handCursor));
		input.overTalkTarget = TalkTargetUnderMouse(doorView).valid() || TeammateToTalkTo(doorView).valid();
		input.overExitGrid = !ActorUnderMouse() && loot >= 0 && loot == GridUnderMouse() && ExitGridAt(doorPresentation, loot);
		input.overItemsAtFeet = Controller.itemsAtFeet(doorView, loot);
		input.handOverItems = Controller.itemsNearby(doorView, loot) &&
			(input.handCursor || ItemHover.handOver(doorPresentation.state.worldGeneration, loot));
		// The same hand over a flagged mine, at once as over a table.
		const std::int32_t mine = MineTileUnderMouse(doorPresentation);
		if (mine >= 0 && Controller.flaggedMineInReach(doorView, mine)) input.overItemsAtFeet = true;
		else if (mine >= 0) input.handOverItems = true;
		input.turnBasedCombat = TurnBasedCombat(doorPresentation);
	}
	input.selectingFirstAid = Controller.selectingFirstAid() || Controller.aidTargeting();
	FullEngineCoopClientPresentationView medicView;
	if (input.selectingFirstAid && input.overViewport && ActorUnderMouse() &&
		GetFullEngineCoopClientRuntime().presentationView(medicView) && medicView.snapshot != nullptr)
	{
		const TacticalActorSnapshot* const medic = medicView.snapshot->find(Controller.selectedActor());
		input.aidOverActor = medic != nullptr && medic->level == FullEngineCoopClientPresentationViewLevel();
	}
	input.enteringDestination = Controller.enteringDestination();
	input.hasSelection = Controller.selectedActor().valid();
	if (input.ready && !input.inventoryOpen && Controller.actionCursor() == ActionCursor::None)
	{
		const EdgeExit edge = EdgeExitAt(static_cast<std::int32_t>(gusMouseXPos), static_cast<std::int32_t>(gusMouseYPos));
		input.edge = edge.edge;
		input.edgeAllowed = edge.allowed;
		// Stock's gfUIConfirmExitArrows: set by the click that opened the menu,
		// cleared once the mouse moves (UIHandleMOnTerrain).
		if (ExitConfirmArrows && (static_cast<std::int32_t>(gusMouseXPos) != ExitConfirmX ||
				static_cast<std::int32_t>(gusMouseYPos) != ExitConfirmY))
			ExitConfirmArrows = false;
		input.edgeArmed = edge.allowed && ExitConfirmArrows;
	}
	input.running = (Controller.running() || CoopClientWholeSquadRuns()) && !WalksBackwards();
	FullEngineCoopClientPresentationView presentation;
	const bool shown = GetFullEngineCoopClientRuntime().presentationView(presentation);
	// On a good line the answer is here before anybody could notice.
	static std::uint64_t unanswered = 0, unansweredSince = 0;
	// An exit's question and its OK wait for the server too.
	const std::uint64_t order = !input.ready ? (MapShown && FullEngineCoopClientMapRoutesWaiting() ? 1 : 0) :
		!shown ? 0 : CoopClientSectorExit().waiting() ? UINT64_MAX : presentation.outstandingCommandId;
	if (order != unanswered)
	{
		unanswered = order;
		unansweredSince = FullEngineCoopClientMessageClock();
	}
	input.waiting = order != 0 && FullEngineCoopClientMessageClock() - unansweredSince >= WaitCursorMs;
	if (input.meleeTargeting && shown && presentation.snapshot != nullptr)
	{
		const TacticalActorSnapshot* const actor = presentation.snapshot->find(Controller.selectedActor());
		input.emptyHand = actor != nullptr && actor->loadout.primaryHand.item == 0;
	}
	return input;
}
}

namespace
{
// What an action's price hangs on beside the merc's points: where they stand, how, and what
// they hold (in real time loading a gun costs no points). A turn also: where they look.
std::int32_t ActingState(const TacticalActorSnapshot& merc, bool facing) noexcept
{
	const TacticalHandItemSnapshot& hand = merc.loadout.primaryHand;
	std::uint32_t state = static_cast<std::uint32_t>(merc.grid);
	for (const std::uint32_t part : {static_cast<std::uint32_t>(hand.item), static_cast<std::uint32_t>(hand.ammunitionCount),
			static_cast<std::uint32_t>(hand.chambered ? 1 : 0), static_cast<std::uint32_t>(merc.loadout.secondaryHand.item),
			static_cast<std::uint32_t>(merc.weaponMode), static_cast<std::uint32_t>(merc.stance),
			static_cast<std::uint32_t>(facing ? merc.direction + 1 : 0)})
		state = (state ^ part) * 16777619u;
	return static_cast<std::int32_t>(state);
}

// What the cursor asks the server about, beside a locked shot, a patient and a move.
ShotPreviewKey PointerPreviewKeyFor(FullEngineCoopClientCursor choice,
	const FullEngineCoopClientPresentationView& presentation, const TacticalActorSnapshot& merc,
	std::int32_t grid, bool roof, CoopSession::CoopPointerAsk hand) noexcept
{
	using Cursor = FullEngineCoopClientCursor;
	using Ask = CoopSession::CoopPointerAsk;
	ShotPreviewKey key;
	Ask ask{};
	switch (choice)
	{
		case Cursor::Pickup: case Cursor::PickupCombat: ask = hand; break;
		case Cursor::Place: ask = Ask::Place; break;
		case Cursor::Exchange: ask = Ask::Exchange; break;
		// Whom the preview of first aid says nothing about.
		case Cursor::AidActive: ask = Ask::Aid; break;
		case Cursor::Door: ask = Ask::Door; break;
		// Stock shows what talking costs with nobody there too.
		case Cursor::Talk: case Cursor::TalkNobody: ask = Ask::Talk; break;
		case Cursor::Look: ask = Ask::Look; break;
		case Cursor::Punch: case Cursor::Knife: ask = Ask::Strike; break;
		case Cursor::Target:
			// A locked shot and a drag have a price of their own.
			if (Controller.attackLocked() || Controller.spreadHeld()) return key;
			ask = roof ? Ask::ShotRoof : Ask::ShotGround;
			break;
		default: return key;
	}
	if (grid < 0) return key;
	key.worldGeneration = presentation.state.worldGeneration;
	key.shooter = merc.id;
	key.aim = static_cast<std::uint8_t>(ask);
	key.shooterPoints = merc.actionPoints;
	key.targetGrid = grid;
	key.targetState = ActingState(merc, ask == Ask::Look);
	key.kind = CoopSession::CoopTacticalPreviewKind::Pointer;
	return key;
}

CoopClientGait GaitOf(const TacticalActorSnapshot& merc) noexcept
{
	if (merc.presentation.bodyType >= HUMVEE && merc.presentation.bodyType <= COMBAT_JEEP) return CoopClientGait::Vehicle;
	bool valid = false;
	switch (MovementModeFor(merc, valid))
	{
		case Ja2RunningMovementMode: return WalksBackwards() ? CoopClientGait::Walk : CoopClientGait::Run;
		case Ja2CrouchedMovementMode: return CoopClientGait::Swat;
		case Ja2ProneMovementMode: return CoopClientGait::Prone;
		default: return CoopClientGait::Walk;
	}
}

// Stock's cursor for what the policy chose, with what the last answer says about it, and
// the marks that go with it in the world (CoopClientBattleView.h). False: the policy's
// own picture is still to be drawn.
bool ShowBattleCursor(FullEngineCoopClientCursor choice) noexcept
{
	using Cursor = FullEngineCoopClientCursor;
	BattleCursorShown = CoopClientOwnCursor;
	PointerPreviewWanted = {};
	GoesOnShown = {};
	CoopClientBattlePointer pointer;
	FullEngineCoopClientPresentationView presentation;
	const TacticalActorSnapshot* const merc = choice != Cursor::Normal && choice != Cursor::Waiting && choice != Cursor::Hidden &&
		GetFullEngineCoopClientPresentationReadiness().ready() &&
		GetFullEngineCoopClientRuntime().presentationView(presentation) && presentation.snapshot != nullptr &&
		!presentation.resynchronizing ? presentation.snapshot->find(Controller.selectedActor()) : nullptr;
	if (merc == nullptr)
	{
		if (choice == Cursor::Normal && !TacticalBoxShown() && !CampaignBoxDrawn && !BattleMenuOpen() && !CoopClientGamePaused() &&
			GetFullEngineCoopClientPresentationReadiness().ready() &&
			GetFullEngineCoopClientRuntime().presentationView(presentation) && !presentation.resynchronizing)
			PointAtGoesOn(presentation, pointer);
		(void)ShowCoopClientBattlePointer(pointer);
		return false;
	}
	const FullEngineCoopClientControllerView view = ControllerView(presentation);
	const TacticalWorldSnapshot& world = *presentation.snapshot;
	const bool turnBased = TurnBasedCombat(presentation);
	const TacticalActorSnapshot* const under = HoveredActor(pointer.hovered) && pointer.hovered.valid()
		? world.find(pointer.hovered) : nullptr;
	pointer.worldGeneration = world.epoch();
	pointer.selected = merc->id;
	pointer.stealth = merc->stealth;
	pointer.roofView = FullEngineCoopClientPresentationViewLevel() > 0;
	if (choice == Cursor::HeldItem || (turnBased && world.turn().activeTeam != merc->team))
	{
		// With an item on the mouse stock says over people what a click does with it.
		if (choice == Cursor::HeldItem && under != nullptr)
			pointer.offer = CoopClientItemOffer(ItemView(presentation, view), under->id, TakesGifts(view));
		(void)ShowCoopClientBattlePointer(pointer);
		return false;
	}

	const bool moves = choice == Cursor::Walk || choice == Cursor::Run;
	const bool melee = choice == Cursor::Punch || choice == Cursor::Knife;
	const std::int32_t loot = LootTileUnderMouse(view);
	std::int32_t grid = under != nullptr ? under->grid : GridUnderMouse();
	// What stock's hand cursor would do here: somebody's pockets, what lies there, a door,
	// else a search of the tile.
	const std::int32_t door = DoorTileMeant(view, loot, static_cast<std::int32_t>(gusMouseXPos),
		static_cast<std::int32_t>(gusMouseYPos), HandCursorUp());
	using Ask = CoopSession::CoopPointerAsk;
	Ask hand = Ask::Pickup;
	if ((choice == Cursor::Pickup || choice == Cursor::PickupCombat) && HandCursorUp())
		hand = under != nullptr && under != merc && (under->hostileToPlayerTeam || under->team == merc->team) ? Ask::Steal
			: Controller.itemsAtFeet(view, loot) || Controller.itemsNearby(view, loot) || MineTileUnderMouse(presentation) >= 0 ? Ask::Pickup
			: Controller.doorReachable(view, door) ? Ask::Door : Ask::Search;
	if (hand == Ask::Door) grid = door;
	else if (hand == Ask::Search) grid = GridUnderMouse();
	else if (hand != Ask::Steal && (choice == Cursor::Pickup || choice == Cursor::PickupCombat)) grid = loot;
	else if (choice == Cursor::Jump) grid = GridUnderMouse();
	else if (choice == Cursor::Door) grid = door;
	else if (choice == Cursor::Target && Controller.spreading()) grid = Controller.spreadGrid();
	else if (choice == Cursor::Target && Controller.attackTileSelected()) grid = Controller.attackTileGrid();
	else if (const TacticalActorSnapshot* const struck = melee && Controller.attackTarget().valid()
		? world.find(Controller.attackTarget()) : nullptr) grid = struck->grid;
	pointer.grid = grid;
	const bool otherLevel = !ViewOnMercLevel(presentation.snapshot);
	if (!melee || (!otherLevel && under != merc && (under != nullptr || Controller.attackTarget().valid())))
		PointerPreviewWanted = PointerPreviewKeyFor(choice, presentation, *merc, grid, choice == Cursor::Target &&
			(Controller.attackTileSelected() ? Controller.attackTileLevel() : under != nullptr ? under->level
				: FullEngineCoopClientPresentationViewLevel()) > 0, hand);
	if (choice == Cursor::AidActive && (under == nullptr || under == merc)) PointerPreviewWanted = {};
	// Whether a jump is possible is asked before the price of the walk.
	if (JumpSpot.asked.valid() && (choice == Cursor::Jump || !JumpSpot.known) && !otherLevel) PointerPreviewWanted = JumpSpot.asked;
	const TacticalDoorSnapshot* const crate = loot >= 0 ? world.findDoor(loot) : nullptr;
	if (choice == Cursor::Door) pointer.interactive = grid;
	else if ((choice == Cursor::Pickup || choice == Cursor::PickupCombat) && crate != nullptr && crate->container)
		pointer.interactive = loot;

	// The question about exactly this, and its answer: the preview has the price, the book
	// the way there and what is in it.
	ShotPreviewKey asked = CurrentShotPreviewKey(presentation);
	if (!asked.valid()) asked = CurrentFirstAidPreviewKey(presentation);
	if (!asked.valid()) asked = CurrentPointerPreviewKey(presentation);
	if (!asked.valid() && moves) asked = CurrentMovePreviewKey(presentation);
	const auto& answer = StandingPointerAnswer(asked);
	const bool priced = answer.priced, here = answer.said;
	const CoopSession::CoopTacticalPreviewResult& answered = answer.price;
	const CoopSession::CoopBattlePointer& said = answer.view;
	// A price that lets itself be waited for shows as stock's hourglass, never as a number
	// that may be wrong.
	static ShotPreviewKey waitingFor;
	static std::uint64_t waitingSince = 0;
	const std::uint64_t now = FullEngineCoopClientMessageClock();
	if (!(asked == waitingFor))
	{
		waitingFor = asked;
		waitingSince = now;
	}
	if (turnBased && asked.valid() && !priced && now - waitingSince >= WaitCursorMs)
	{
		(void)ShowCoopClientBattlePointer(pointer);
		return SetPresentationCursorFromDatabase(CURSOR_WAIT_NODELAY) != FALSE;
	}

	CoopClientBattleCursorInput input;
	input.choice = choice;
	input.turnBased = turnBased;
	// What is in the way of a shot does not change with its aim: no flicker at each click.
	static ShotPreviewKey aimedAt;
	static std::uint8_t aimedFlags = 0;
	ShotPreviewKey anyAim = asked;
	anyAim.aim = 0;
	anyAim.rounds = 0;
	anyAim.bodyPart = 0;
	if (here && asked.kind == CoopSession::CoopTacticalPreviewKind::AimedFire)
	{
		aimedAt = anyAim;
		aimedFlags = static_cast<std::uint8_t>(said.flags & (CoopSession::CoopPointerBlocked |
			CoopSession::CoopPointerOutOfRange | CoopSession::CoopPointerEmpty | CoopSession::CoopPointerReload));
	}
	const bool steady = !here && asked.valid() && aimedAt == anyAim;
	input.answered = here || steady;
	input.flags = here ? said.flags : steady ? aimedFlags : 0;
	input.gait = GaitOf(*merc);
	// In real time a click walks at once, and stock shows it while the button is down.
	input.armed = choice == Cursor::ExitGrid ? ReturnToMapInput.exitArmed() && ExitMenuTile >= 0
		: turnBased && moves ? Controller.moveArmed(view) : gfLeftButtonState != FALSE;
	input.place = choice == Cursor::Place ? CoopClientPlaceAt(grid) : std::uint8_t{0};
	input.placeKnown = CoopClientKnowsPlace(merc->id, input.place);
	input.overPerson = under != nullptr;
	input.overFriend = under != nullptr && !under->hostileToPlayerTeam;
	input.overSelf = under == merc;
	input.otherLevel = otherLevel;
	input.otherHeight = moves && under == nullptr && CoopClientBattleHeightsDiffer(merc->grid, grid);
	input.locked = turnBased && Controller.attackLocked() && !StartingAimOpen(presentation);
	input.aim = Controller.attackAimTime();
	input.burst = FireControlModel::FullAutoMode(merc->weaponMode) || FireControlModel::BurstMode(merc->weaponMode);
	input.spread = Controller.spreading();
	input.throwingKnife = CoopClientBattleThrowingKnife(merc->loadout.primaryHand.item);
	input.fullRing = AimRingFull();
	input.inTalkRange = CoopClientBattleInTalkRange(merc->grid, grid);
	input.exitAllowed = !turnBased || gGameExternalOptions.fGridExitInTurnBased;
	pointer.cursor = ChooseCoopClientBattleCursor(input);

	if (moves && under != nullptr && !under->hostileToPlayerTeam)
	{
		const auto* const first = presentation.assignedActors.data();
		const bool own = std::find(first, first + presentation.assignedActorCount, under->id) !=
			first + presentation.assignedActorCount;
		// A merc of the side who lies unconscious has a name and no ring (UIHandleOnMerc).
		pointer.ring = under->team == merc->team && under->life < OKLIFE ? CoopClientRing::None
			: own && under != merc ? CoopClientRing::Other : CoopClientRing::Chosen;
	}
	pointer.noPoints = moves && (otherLevel || (turnBased && priced && (!answered.computed ||
		answered.actionPoints <= 0 || answered.actionPoints > answered.availablePoints)));
	// Looking marks the tile the merc faces already (UIHandleLCOnTerrain).
	pointer.path = here && (choice == Cursor::Look || (!otherLevel && !(moves && input.overFriend) &&
		(turnBased || ((gGameSettings.fOptions[TOPTION_ALWAYS_SHOW_MOVEMENT_PATH] || _KeyDown(SHIFT)) &&
			!MercUnderWay(presentation, *merc)))));
	try { if (here) pointer.answer = said; }
	catch (...) { pointer.path = false; }
	pointer.actionLocked = melee && input.locked;
	pointer.aimed = choice == Cursor::Target && input.locked && !(input.aim == 0 && input.has(CoopSession::CoopPointerTooDear));
	pointer.blocked = input.has(CoopSession::CoopPointerBlocked);
	pointer.outOfRange = input.has(CoopSession::CoopPointerOutOfRange);
	if (!ShowCoopClientBattlePointer(pointer)) return false;
	BattleCursorShown = pointer.cursor;
	return true;
}
}

FullEngineCoopClientCursor GetFullEngineCoopClientCursorChoice() noexcept
{
	return LastCursorChoice;
}

void GetFullEngineCoopClientCursorDecoration(FullEngineCoopClientCursorDecorationRecord& record) noexcept
{
	record = LastCursorDecoration;
}

const FullEngineCoopClientMapPlot* GetFullEngineCoopClientMapPlot() noexcept
{
	return MapShown ? &MapPlot : nullptr;
}

const FullEngineCoopClientMapEta* GetFullEngineCoopClientMapEta() noexcept
{
	return MapShown ? &MapEta : nullptr;
}

const FullEngineCoopClientMapFilters* GetFullEngineCoopClientMapFilters() noexcept
{
	return MapShown ? &MapFilters : nullptr;
}

const FullEngineCoopClientMapMessages* GetFullEngineCoopClientMapMessages() noexcept
{
	return MapPanelShown ? &MapMessages : nullptr;
}

bool FullEngineCoopClientMapTeamName(const FullEngineCoopClientRuntime& runtime,
	const CoopSession::CoopCampaignTeamMember& member, std::array<wchar_t, 32>& output) noexcept
{
	if (!member.vehicleActor || member.profile >= NUM_PROFILES) return runtime.campaignTeamNickname(member.profile, output);
	// A vehicle's soldier is named after its type, cut to a soldier's name
	// (SetVehicleValuesIntoSoldierType); its profile is that type.
	const wchar_t* const vehicle = gNewVehicle[member.profile].NewVehicleName;
	const std::size_t most = (std::min)(output.size() - 1, std::size_t(SOLDIER_NAME_LENGTH - 1));
	const std::size_t length = static_cast<std::size_t>(std::find(vehicle, vehicle + most, L'\0') - vehicle);
	output = {};
	std::copy(vehicle, vehicle + length, output.begin());
	return true;
}

const FullEngineCoopClientMapTeam* GetFullEngineCoopClientMapTeam() noexcept
{
	return MapTeamShown ? &MapTeam : nullptr;
}

const FullEngineCoopClientMapContract* GetFullEngineCoopClientMapContract() noexcept
{
	return MapTeamShown ? &MapContract : nullptr;
}

const FullEngineCoopClientMapAssign* GetFullEngineCoopClientMapAssign() noexcept
{
	return MapTeamShown || SectorAssign ? &MapAssign : nullptr;
}

bool RefreshFullEngineCoopClientCursor() noexcept
{
	try
	{
		// Stock's own page, or the laptop's, has set the cursor for what is under the mouse.
		if (CoopClientPageOpen() || CoopClientStockScreenOpen()) return true;
		if (CoopClientShopOpen()) return RefreshCoopClientShopCursor();
		const std::int32_t placing = CoopClientPlacementCursor();
		// Stock has no pointer over its films and credits, nor while the map zooms; a box over
		// the map needs one, and so does the placement screen, which has its own.
		if ((CoopClientSceneHidesCursor() && SetCurrentCursorFromDatabase(VIDEO_NO_CURSOR)) ||
			(placing >= 0 ? SetPresentationCursorFromDatabase(static_cast<UINT32>(placing))
				: !CampaignBoxDrawn && HideCoopClientPointer()))
		{
			LastCursorChoice = FullEngineCoopClientCursor::Normal;
			LastCursorDecoration = {};
			return true;
		}
		// The stock cursor for what a click would do; the plain arrow if that
		// cursor cannot be drawn here.
		const FullEngineCoopClientCursorInput input = CurrentCursorInput();
		const FullEngineCoopClientCursor choice = ChooseFullEngineCoopClientCursor(input);
		const bool stock = ShowBattleCursor(choice);
		if (choice == FullEngineCoopClientCursor::HeldItem)
		{
			// Over the world the item as it lies there, with what a click does.
			FullEngineCoopClientPresentationView presentation;
			TacticalEntityId person;
			if (input.overViewport && GetFullEngineCoopClientRuntime().presentationView(presentation) &&
				presentation.snapshot != nullptr && !presentation.resynchronizing)
			{
				const FullEngineCoopClientControllerView view = ControllerView(presentation);
				(void)HoveredActor(person);
				if (ShowCoopClientItemCursor(ItemView(presentation, view), person, person.valid() && TakesGifts(view), GridUnderMouse()))
				{
					LastCursorChoice = choice;
					LastCursorDecoration = {};
					return true;
				}
			}
			// Stock's item cursor: the held item's picture (11.19).
			std::uint32_t picture = 0;
			std::uint16_t frame = 0;
			if (FullEngineCoopClientItemCursorGraphic(input.heldItem, picture, frame) &&
				SetPresentationItemCursor(picture, frame))
			{
				LastCursorChoice = choice;
				LastCursorDecoration = {};
				return true;
			}
		}
		else if (choice == FullEngineCoopClientCursor::Hidden)
		{
			if (HidePresentationCursor())
			{
				LastCursorChoice = choice;
				LastCursorDecoration = {};
				return true;
			}
		}
		else if (stock)
		{
			LastCursorChoice = choice;
			DecorateCursor(choice);
			return true;
		}
		else if (SetPresentationCursorFromDatabase(CursorIndexFor(choice)))
		{
			LastCursorChoice = choice;
			// Stock's AP number and chance bar on this cursor (slice 8).
			DecorateCursor(choice);
			return true;
		}
		if (SetPresentationCursorFromDatabase(CURSOR_NORMAL))
		{
			LastCursorChoice = FullEngineCoopClientCursor::Normal;
			LastCursorDecoration = {};
			return true;
		}
	}
	catch (...) {}
	std::fputs("[co-op client] game cursor could not be rendered; stopping client to prevent blind input\n",
		stderr);
	std::fflush(stderr);
	return false;
}

// Whose breath bar stock paints on gold: the selected merc's, while they may act
// (DrawBreathUIBarEx).
TacticalEntityId ActingMerc() noexcept
{
	FullEngineCoopClientPresentationView presentation;
	if (!GetFullEngineCoopClientRuntime().presentationView(presentation) || presentation.snapshot == nullptr) return {};
	const TacticalActorSnapshot* const merc = presentation.snapshot->find(Controller.selectedActor());
	const auto& turn = presentation.snapshot->turn();
	return merc != nullptr && turn.activeTeam == merc->team &&
		(turn.interruptPhase != TacticalInterruptPhase::Active || merc->interruptActionEligible) ? merc->id : TacticalEntityId{};
}

namespace
{
// What the client's pictures between the map and the sectors go by.
void AdvanceScene(const FullEngineCoopClientRuntime& runtime) noexcept
{
	FullEngineCoopClientPresentationView presentation;
	const bool sector = runtime.presentationView(presentation);
	CoopSession::CoopCampaignStatus campaign;
	bool localLeader = false;
	const bool known = runtime.campaignStatus(campaign, localLeader);
	using Phase = CoopSession::CoopCampaignPhase;
	CoopClientSceneInput scene;
	scene.campaign = sector || known;
	const FullEngineCoopClientConnectionPhase phase = runtime.connectionPhase();
	scene.returning = phase != FullEngineCoopClientConnectionPhase::Failed && phase != FullEngineCoopClientConnectionPhase::Retired;
	const bool laptop = CampaignHireInput.open() || CoopClientStockScreenOpen();
	// One player's map over a loaded sector is the map, and so is their laptop on it.
	scene.map = MapView.open() || (!sector && (CampaignHireInput.open() || MapExpected(runtime, known ? &campaign : nullptr)));
	scene.entering = sector || (known && (campaign.phase == Phase::Starting || campaign.phase == Phase::Tactical));
	scene.laptop = laptop && (!sector || MapView.open());
	// The map does not zoom out of the options, nor a loaded sector out of the laptop.
	if (CoopClientPageOpen() || (CoopClientStockScreenOpen() && MapView.open())) CoopClientSceneCovered();
	AdvanceCoopClientScene(scene);
}
}

void HandleFullEngineCoopClientScreen() noexcept
{
	AdvanceScene(GetFullEngineCoopClientRuntime());
	// Under stock's laptop, or another page of stock's, nothing else is drawn: they only draw
	// what changed.
	if (CoopClientStockScreenOpen() || CoopClientPageOpen())
	{
		const bool laptop = CoopClientStockScreenOpen();
		HandleFullEngineCoopClientInput();
		// A question to all players closes the laptop and lies over the map, which is drawn first.
		if (CoopClientStockScreenOpen() || (CoopClientPageOpen() && !laptop)) return;
	}
	ColorFillVideoSurfaceArea(
		FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0);
	SetFontBackground(FONT_MCOLOR_BLACK);
	SetFontShadow(FONT_MCOLOR_BLACK);
	if (!CoopClientPageOpen()) HandleFullEngineCoopClientInput();

	FullEngineCoopClientRuntime& runtime =
		GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView presentation;
	const bool presentationReady = runtime.presentationView(presentation);
	if (!presentationReady || MapView.open())
	{
		RenderWaiting(runtime);
		RenderCoopClientSpeech(true, {});
		RenderCoopClientAutoResolve();
		RenderCoopClientPlacement();
		(void)RenderCampaignComplete(runtime);
		RenderCampaignBox(false);
		// The sector behind this player's map is put away after a visit to the laptop.
		if (MapView.open()) RenderCoopClientPauseBox();
		InvalidateScreen();
		return;
	}

	LeaveMapForTactical(presentation.snapshot);
	LeaveCoopClientPlacement();
	FullEngineCoopClientControllerView view = ControllerView(presentation);
	Controller.synchronize(view);
	RenderPresentation(presentation);
	RenderCoopClientSpeech(false, ActingMerc());
	(void)RenderCampaignComplete(runtime);
	RenderCampaignBox(true);
	RenderMapBoxes(CoopClientBoxPlace::Tactical);
	InvalidateScreen();
}

bool OpenFullEngineCoopClientMapView() noexcept
{
	return OpenMapView();
}

bool FullEngineCoopClientMapViewOpen() noexcept
{
	return MapView.open();
}

bool RenderFullEngineCoopClientMapView() noexcept
{
	if (!MapView.open()) return false;
	const FullEngineCoopClientRuntime& runtime = GetFullEngineCoopClientRuntime();
	ColorFillVideoSurfaceArea(FRAME_BUFFER, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0);
	SetFontBackground(FONT_MCOLOR_BLACK);
	SetFontShadow(FONT_MCOLOR_BLACK);
	RenderWaiting(runtime);
	RenderCoopClientSpeech(true, {});
	(void)RenderCampaignComplete(runtime);
	RenderCampaignBox(false);
	RenderCoopClientPauseBox();
	InvalidateScreen();
	return true;
}

// Stock's talk panel over the tactical view while a conversation is open
// (RenderTalkingMenu). The Screen chooses the words (stock's own, from
// Text.h), the NPC's nickname and face, and who may use the panel; the
// renderer draws it. True while a conversation is open.
bool RenderTalkPanel() noexcept
{
	auto& runtime = GetFullEngineCoopClientRuntime();
	FullEngineCoopClientPresentationView presentation;
	const bool havePresentation = runtime.presentationView(presentation);
	CoopSession::CoopConversation conversation;
	const bool open = SynchronizeTalkPanel(havePresentation ? &presentation : nullptr) &&
		OpenConversation(conversation) && conversation.conversation == TalkPanelConversation;
	if (!open)
	{
		if (TalkPanelDrawn) TalkPanel.render(nullptr);
		TalkPanelDrawn = false;
		return OpenConversation(conversation);
	}
	TalkPanelShown = {};
	TalkPanelShown.anchor = TalkPanelAnchor;
	TalkPanelName = {};
	if (!runtime.conversationNpcNickname(conversation, TalkPanelName) && havePresentation &&
		presentation.snapshot != nullptr)
		if (const auto* npc = presentation.snapshot->find(conversation.npc))
			for (std::size_t i = 0; i < TacticalActorDisplayNameCodeUnits && i + 1 < TalkPanelName.size(); ++i)
				TalkPanelName[i] = static_cast<wchar_t>(npc->presentation.displayNameUtf16[i]);
	TalkPanelShown.name = TalkPanelName.data();
	for (std::size_t row = 0; row < TalkPanelRows; ++row) TalkPanelShown.words[row] = zTalkMenuStrings[row];
	if (const wchar_t* const trade = CoopClientShopWord(conversation.npc)) TalkPanelShown.words[TalkPanelGiveRow] = trade;
	TalkPanelShown.done = zDialogActions[0];
	// The line said here now: its words beside the panel, and the face that says it.
	// The last words of a panel that closed may still be heard under the next one; they are
	// not this person's.
	const CoopClientPanelSpeech said = CoopClientPanelLine();
	const bool theirs = !said.speaker.valid() || said.speaker == conversation.npc;
	TalkPanelShown.quote = theirs ? said.text : nullptr;
	TalkPanelShown.speaking = TalkPanelShown.quote != nullptr;
	const auto use = runtime.conversationUse(conversation);
	TalkPanelShown.state = TalkPanelStateFor(use != CoopSession::CoopConversationUse::None,
		conversation.speaking, use == CoopSession::CoopConversationUse::Leave);
	// The mouse lights the row or Done under it (TalkPanelMoveCallback).
	const std::int32_t mouseX = gusMouseXPos, mouseY = gusMouseYPos;
	TalkPanelShown.litRow = TalkPanel.rowAt(mouseX, mouseY);
	TalkPanelShown.doneLit = TalkPanel.doneAt(mouseX, mouseY);
	TalkPanelShown.donePressed = TalkPanelDonePressed && TalkPanelShown.doneLit;
	TalkPanelShown.nameLit = TalkPanelShown.state.rowsEnabled && TalkPanel.nameAt(mouseX, mouseY);
	if (havePresentation && presentation.snapshot != nullptr)
		if (const auto* npc = presentation.snapshot->find(conversation.npc))
			TalkPanelShown.face = npc->presentation.portrait;
	if (said.face.family && said.speaker == conversation.npc)
	{
		TalkPanelShown.face.family = static_cast<TacticalPortraitFamily>(said.face.family);
		TalkPanelShown.face.faceIndex = said.face.index;
		TalkPanelShown.variant = said.face.variant;
		TalkPanelShown.spots = said.face.bigSpots;
		TalkPanelShown.frames = said.frames;
	}
	TalkPanel.render(&TalkPanelShown);
	TalkPanelDrawn = TalkPanel.drawn().shown;
	return true;
}

void RenderFullEngineCoopClientCampaignStatus() noexcept
{
	CoopSession::CoopCampaignStatus status;
	bool localLeader = false;
	const bool available = GetFullEngineCoopClientRuntime().campaignStatus(status, localLeader);
	// What the server answered; the panel shows the clock and the turn.
	if (available && status.phase == CoopSession::CoopCampaignPhase::Tactical) NoteLeaveRefusal();
	if (available && status.phase == CoopSession::CoopCampaignPhase::Tactical && status.securedSector &&
		!status.surrenderOffer && !status.battleNotice.id && !status.meanwhile.id && !status.npcQuestion)
	{
		// Stock's answer when auto-bandage cannot start (BeginAutoBandage's boxes).
		NoteAutoBandageRefusal(status);
	}
	// Stock's own box has a button to stop it; here Esc does (5.6).
	static bool bandaging = false;
	const bool now = available && status.autoBandage;
	if (now && !bandaging) ScreenFeedback(L"Applying first aid automatically. Esc stops it.", nullptr);
	bandaging = now;
	(void)RenderTalkPanel();
	RenderUiMessage();
}

void RenderFullEngineCoopClientBoxes() noexcept
{
	// A shared decision's box takes every click.
	if (CampaignBoxDrawn) CloseBattleMenus();
	RenderBattleMenus();
	RenderCoopClientSpeech(false, ActingMerc());
	(void)RenderCampaignComplete(GetFullEngineCoopClientRuntime());
	RenderCampaignBox(true);
	RenderCoopClientSkills();
	RenderCoopClientItemGestures();
	// Under the other questions: a trap or a refusal may come while it stands, and is answered first.
	RenderCoopClientItemBoxQuestion(true);
	RenderCoopClientWorldUse();
	RenderTacticalBox();
	RenderCoopClientSeatMenu(Controller.inventoryOpen() ? TacticalEntityId{} : Controller.selectedActor(),
		pSkillMenuStrings[SKILLMENU_CANCEL]);
	RenderMapBoxes(TacticalBoxShown() ? CoopClientBoxPlace::None : CoopClientBoxPlace::Tactical);
	RenderCoopClientSquadOrders();
}

bool FullEngineCoopClientBattleCovered() noexcept
{
	const TacticalBox box = CurrentTacticalBox();
	// One player's map stands before the whole sector: no rain falls on it. Under stock's menus (skills, militia, seats)
	// the battle is on the screen, and it rains on. The inventory menu (Ctrl+v) is one of stock's message boxes.
	// The shop keeps the drops beside it, as in stock; a box over the shop has none.
	return MapView.open() || CoopClientPageOpen() || CoopClientStockScreenOpen() ||
		(box != TacticalBox::None && !DrawsItself(box)) || CoopClientItemBoxAsks() || CampaignBoxDrawn || CoopClientOverheadMapOpen() ||
		CoopClientSkillQuestionUp() || CoopClientItemMenuUp() || CoopClientGamePaused() || CoopClientMapBoxShown() ||
		CoopClientVehicleBoxShown() || CoopClientShopBoxUp();
}

std::size_t FullEngineCoopClientDryBoxes(SGPRect (&places)[FullEngineCoopClientDryPlaces]) noexcept
{
	SGPRect speech[CoopClientSpeechPlaces];
	static_assert(FullEngineCoopClientDryPlaces == CoopClientSpeechPlaces + 2);
	const std::size_t spoken = CoopClientSpeechBoxes(speech);
	std::size_t count = 0;
	const auto add = [&](const TalkPanelPoint& at, std::int32_t width, std::int32_t height) {
		SGPRect& place = places[count++];
		place.iLeft = at.x;
		place.iTop = at.y;
		place.iRight = at.x + width;
		place.iBottom = at.y + height;
	};
	const FullEngineCoopClientTalkPanelDrawn& panel = TalkPanel.drawn();
	if (TalkPanelDrawn && panel.shown) add(panel.panel, panel.width, panel.height);
	if (TalkPanelDrawn && panel.subtitleShown) add(panel.subtitle, panel.subtitleWidth, panel.subtitleHeight);
	for (std::size_t i = 0; i < spoken; ++i) places[count++] = speech[i];
	return count;
}

// Stock's words for the scenes, which do not look into Text.h themselves.
CoopClientSceneWords SceneWords() noexcept
{
	CoopClientSceneWords words;
	for (std::size_t row = 0; row < words.talk.size(); ++row) words.talk[row] = zTalkMenuStrings[row];
	words.done = zDialogActions[0];
	words.question = TacticalStr[YESNOLIE_STR];
	words.yes = pMessageStrings[MSG_YES];
	words.no = pMessageStrings[MSG_NO];
	words.lie = pMessageStrings[MSG_LIE];
	return words;
}

// Whatever lies open over the battle, closed for a shop: it would stay on the picture behind it.
static void ClearBattleForShop() noexcept
{
	CloseBattleMenus();
	CloseCoopClientSkillBoxes();
	CloseCoopClientSeatMenu();
	ClosePickupMenu();
	if (CoopClientOverheadMapOpen()) CloseCoopClientOverheadMap();
	ServeCoopClientSquadOrders(nullptr);
	ServeCoopClientItemGestures(nullptr);
}

void HandleFullEngineCoopClientInput() noexcept
{
	const CoopClientShopTurn shopTurn;
	const bool medicalAtFrameStart = Controller.selectingFirstAid();
	FullEngineCoopClientRuntime& runtime =
		GetFullEngineCoopClientRuntime();
	bool retirementEligible =
		!runtime.selfRetirementPending() && !runtime.retired();
	if (ScreenFrame != UINT64_MAX) ++ScreenFrame;
	RetirementConfirmation.advance(ScreenFrame);

	FullEngineCoopClientPresentationView presentation;
	const bool presentationReady = runtime.presentationView(presentation);
	if (presentationReady && HaveSendResult &&
		LastSendWorldGeneration != 0 &&
		LastSendWorldGeneration != presentation.state.worldGeneration)
	{
		LastSendResult = CoopSession::FullEngineCoopClientResult::Success;
		HaveSendResult = false;
		LastSendWorldGeneration = 0;
	}
	if (presentationReady != PreviousPresentationReady ||
		runtime.selfRetirementPending() || runtime.retired())
		RetirementConfirmation.cancel();
	PreviousPresentationReady = presentationReady;
	// The map's kept speed follows the server's clock in every frame, the
	// tactical view's included (S3); this hook runs in both.
	{
		CoopSession::CoopCampaignStatus status;
		bool leader = false;
		if (runtime.campaignStatus(status, leader)) MapTime.observe(status);
	}
	AnnounceSilentServer();
	AttachSquadOrders();
	AttachSkills();
	AttachItemGestures();
	AttachWorldUse();
	AttachTacticalKeys();
	AttachItemBox();
	AttachMapInventory();
	AttachMercPicks();
	SetCoopClientAutoResolve({CoopAutoResolveOffered, BeginCoopAutoResolve});
	ServeCoopClientBook([](const wchar_t* text) { ScreenFeedback(text, nullptr); });
	WatchCoopClientScenes(SceneWords());
	ServeCoopClientVehicles(VehicleWords());
	if (TakeCoopClientAirspaceWish() && MapShown && !MapFilters.on(FullEngineCoopClientMapFilter::Airspace))
		PressMapFilter(FullEngineCoopClientMapFilter::Airspace);
	if (TakeCoopClientLandingWish() && MapShown && MapKnowledge != nullptr)
		(void)HandleMapLandingClick({MapKnowledge->landingX, MapKnowledge->landingY});
	SeatCoopClientRiders(presentationReady && GetFullEngineCoopClientPresentationReadiness().ready() ? presentation.snapshot : nullptr);
	ServeCoopClientSpeech();
	FollowCoopClientMapBoxes();
	SynchronizeMapView(presentationReady ? &presentation : nullptr);
	if (presentationReady && !MapView.open()) LeaveMapForTactical(presentation.snapshot);
	else CloseBattleMenus();
	if (presentationReady) ServeSectorExit(presentation);
	// A shared question ends the skills menu and its boxes, behind an open page too. An offer
	// to surrender ends them at once, though its question waits for the enemy's words.
	{
		std::uint64_t decision = 0;
		bool pending = false;
		FullEngineCoopClientSurrenderControls offer;
		if (StandingCampaignBox(decision, pending) != CampaignBox::None || CaptureFullEngineCoopClientSurrenderControls(offer))
			CloseCoopClientSkillBoxes();
	}
	// Stock's options, help, saves and chat (CoopClientPages.h) have the screen
	// and the input while one is open.
	if (ServeCoopClientPages(presentationReady, [](const wchar_t* text) { ScreenFeedback(text, nullptr); }))
	{
		RetirementConfirmation.cancel(); CampaignHireInput.reset(); CampaignActionInput.reset(); ReturnToMapInput.reset(); CancelMapPlot(); CloseMapContract(); CloseMapAssign();
		// The page gets the release of a button that was held: no menu may wait for it.
		CloseBattleMenus();
		MapCharacterPressed = CoopClientMapCharacterPart::None;
		MapEscapeRests = FullEngineCoopClientMessageClock() + 1000;
		CloseCoopClientSkillBoxes();
		CoverCoopClientPlacement();
		if (!presentationReady) CoverCoopClientAutoResolve();
		(void)ConsumeFullEngineCoopClientMedicalOwnerChange(Controller, medicalAtFrameStart);
		// The merc's panel is still there when the page is closed.
		const bool panelOpen = Controller.inventoryShown();
		const FullEngineCoopClientControllerView behind = presentationReady ? ControllerView(presentation) : FullEngineCoopClientControllerView{};
		Controller.hold(behind);
		if (panelOpen) (void)Controller.openInventory(behind);
		return;
	}
	// The pages' own records (chat, saves, names) are served under the laptop too.
	if (RunStockLaptop(runtime)) return;
	FullEngineCoopClientMeanwhileControls sceneControls;
	if (CaptureFullEngineCoopClientMeanwhileControls(sceneControls))
	{
		BattleNoticeInput.reset(); SurrenderInput.reset(); NpcQuestionInput.reset(); RetirementConfirmation.cancel(); CampaignHireInput.reset(); CampaignActionInput.reset(); ReturnToMapInput.reset(); CancelMapPlot(); CloseMapContract(); CloseMapAssign();
		const bool medicalFrame = ConsumeFullEngineCoopClientMedicalOwnerChange(Controller, medicalAtFrameStart);
		Controller.hold(presentationReady ? ControllerView(presentation) : FullEngineCoopClientControllerView{});
		if (medicalFrame) return;
		InputAtom event;
		while (DequeueEvent(&event))
		{
			CoopSession::CoopCampaignStatus status; CoopSession::CoopCampaignGroups groups; bool leader = false;
			const bool observed = runtime.campaignStatus(status, leader) && runtime.campaignGroups(groups);
			(void)CaptureFullEngineCoopClientMeanwhileControls(sceneControls);
			if (HandleCoopClientSpeechInput(event, false)) continue;
			KeepCampaignBoxPress(CampaignBox::Meanwhile, sceneControls.notice);
			const CoopClientSceneBox scene = CoopClientSceneBoxFor(sceneControls.notice);
			const CampaignBoxEvent read = ReadCampaignBoxEvent(event, scene == CoopClientSceneBox::Ask);
			if (scene == CoopClientSceneBox::Wait) continue;
			// OK looks at the scene; SKIP is the campaign's shared answer, as on the text alone.
			if (scene == CoopClientSceneBox::Ask && read.answer && read.yes)
			{
				if (read.down) (void)PlayCoopClientScene();
				continue;
			}
			if (scene == CoopClientSceneBox::Broken)
			{
				if (read.answer && read.down) LeaveCoopClientScene();
				continue;
			}
			const auto answer = FeedCampaignBox(MeanwhileInput, FullEngineCoopClientMeanwhileInput::Key::Skip, read,
				observed ? &status : nullptr, observed ? &groups : nullptr, sceneControls.enabled, sceneControls.pending);
			if (answer)
			{
				LastSendResult = runtime.requestCampaignAction(*answer);
				HaveSendResult = LastSendResult != CoopSession::FullEngineCoopClientResult::Success;
				LastSendWorldGeneration = 0;
			}
		}
		return;
	}
	MeanwhileInput.reset();
	FullEngineCoopClientBattleNoticeControls notice;
	if (CaptureFullEngineCoopClientBattleNoticeControls(notice))
	{
		SurrenderInput.reset(); NpcQuestionInput.reset(); RetirementConfirmation.cancel(); CampaignHireInput.reset(); CampaignActionInput.reset(); ReturnToMapInput.reset(); CancelMapPlot(); CloseMapContract(); CloseMapAssign();
		const bool medicalFrame = ConsumeFullEngineCoopClientMedicalOwnerChange(Controller, medicalAtFrameStart);
		Controller.hold(presentationReady ? ControllerView(presentation) : FullEngineCoopClientControllerView{});
		if (medicalFrame) return;
		InputAtom event;
		while (DequeueEvent(&event))
		{
			CoopSession::CoopCampaignStatus status; CoopSession::CoopCampaignGroups groups; bool leader = false;
			const bool observed = runtime.campaignStatus(status, leader) && runtime.campaignGroups(groups);
			(void)CaptureFullEngineCoopClientBattleNoticeControls(notice);
			KeepCampaignBoxPress(CampaignBox::Notice, notice.notice);
			const CampaignBoxEvent read = ReadCampaignBoxEvent(event, false);
			const auto answer = FeedCampaignBox(BattleNoticeInput, FullEngineCoopClientBattleNoticeInput::Key::Continue, read,
				observed ? &status : nullptr, observed ? &groups : nullptr, notice.enabled, notice.pending);
			if (answer)
			{
				LastSendResult = runtime.requestCampaignAction(*answer);
				HaveSendResult = LastSendResult != CoopSession::FullEngineCoopClientResult::Success;
				LastSendWorldGeneration = 0;
			}
		}
		return;
	}
	BattleNoticeInput.reset();
	FullEngineCoopClientSurrenderControls surrender;
	if (CaptureFullEngineCoopClientSurrenderControls(surrender))
	{
		NpcQuestionInput.reset(); RetirementConfirmation.cancel(); CampaignHireInput.reset(); CampaignActionInput.reset(); ReturnToMapInput.reset(); CancelMapPlot(); CloseMapContract(); CloseMapAssign();
		CloseBattleMenus();
		const bool medicalFrame = ConsumeFullEngineCoopClientMedicalOwnerChange(Controller, medicalAtFrameStart);
		Controller.hold(presentationReady ? ControllerView(presentation) : FullEngineCoopClientControllerView{});
		if (medicalFrame) return;
		InputAtom event;
		while (DequeueEvent(&event))
		{
			CoopSession::CoopCampaignStatus status; CoopSession::CoopCampaignGroups groups; bool leader = false;
			const bool observed = runtime.campaignStatus(status, leader) && runtime.campaignGroups(groups);
			(void)CaptureFullEngineCoopClientSurrenderControls(surrender);
			if (SurrenderStillSpoken(surrender.offer))
			{
				// A click on the enemy's words takes them away, and the question comes.
				(void)HandleCoopClientSpeechInput(event, false);
				continue;
			}
			KeepCampaignBoxPress(CampaignBox::Surrender, surrender.offer);
			const CampaignBoxEvent read = ReadCampaignBoxEvent(event, true);
			using Key = FullEngineCoopClientSurrenderInput::Key;
			const auto answer = FeedCampaignBox(SurrenderInput, read.yes ? Key::Surrender : Key::Fight, read,
				observed ? &status : nullptr, observed ? &groups : nullptr, surrender.enabled, surrender.pending);
			if (answer)
			{
				LastSendResult = runtime.requestCampaignAction(*answer);
				HaveSendResult = LastSendResult != CoopSession::FullEngineCoopClientResult::Success;
				LastSendWorldGeneration = 0;
			}
		}
		return;
	}
	SurrenderInput.reset();
	FullEngineCoopClientNpcQuestionControls question;
	if (CaptureFullEngineCoopClientNpcQuestionControls(question))
	{
		RetirementConfirmation.cancel(); CampaignHireInput.reset(); CampaignActionInput.reset(); ReturnToMapInput.reset(); CancelMapPlot(); CloseMapContract(); CloseMapAssign();
		const bool medicalFrame = ConsumeFullEngineCoopClientMedicalOwnerChange(Controller, medicalAtFrameStart);
		Controller.hold(presentationReady ? ControllerView(presentation) : FullEngineCoopClientControllerView{});
		if (medicalFrame) return;
		InputAtom event;
		while (DequeueEvent(&event))
		{
			CoopSession::CoopCampaignStatus status; CoopSession::CoopCampaignGroups groups; bool leader = false;
			const bool observed = runtime.campaignStatus(status, leader) && runtime.campaignGroups(groups);
			(void)CaptureFullEngineCoopClientNpcQuestionControls(question);
			KeepCampaignBoxPress(CampaignBox::NpcQuestion, question.question);
			const CampaignBoxEvent read = ReadCampaignBoxEvent(event, true);
			using Key = FullEngineCoopClientNpcQuestionInput::Key;
			const auto answer = FeedCampaignBox(NpcQuestionInput, read.yes ? Key::Yes : Key::No, read,
				observed ? &status : nullptr, observed ? &groups : nullptr, question.enabled, question.pending);
			if (answer)
			{
				LastSendResult = runtime.requestCampaignAction(*answer);
				HaveSendResult = LastSendResult != CoopSession::FullEngineCoopClientResult::Success;
				LastSendWorldGeneration = 0;
			}
		}
		return;
	}
	NpcQuestionInput.reset();
	// Stock's box about the helicopter (CoopClientVehicles.h); it waits behind the windows of a battle.
	if (CoopClientVehicleBoxShown() && (presentationReady || !(ServeCoopClientAutoResolve() || ServeCoopClientPlacement())))
	{
		RetirementConfirmation.cancel(); CampaignHireInput.reset(); CampaignActionInput.reset(); ReturnToMapInput.reset(); CancelMapPlot(); CloseMapContract(); CloseMapAssign();
		const bool medicalFrame = ConsumeFullEngineCoopClientMedicalOwnerChange(Controller, medicalAtFrameStart);
		Controller.hold(presentationReady ? ControllerView(presentation) : FullEngineCoopClientControllerView{});
		if (medicalFrame) return;
		InputAtom event;
		while (DequeueEvent(&event)) AnswerCoopClientVehicleBox(event);
		return;
	}
	// Stock's questions about assignments (CoopClientAssignments.h); the menu under one stays.
	// The windows of a battle cover them, and they wait behind.
	if (CoopClientAssignmentAsks() && (presentationReady || !(ServeCoopClientAutoResolve() || ServeCoopClientPlacement())))
	{
		RetirementConfirmation.cancel(); CampaignHireInput.reset(); CampaignActionInput.reset(); ReturnToMapInput.reset(); CancelMapPlot(); CloseMapContract();
		const bool medicalFrame = ConsumeFullEngineCoopClientMedicalOwnerChange(Controller, medicalAtFrameStart);
		Controller.hold(presentationReady ? ControllerView(presentation) : FullEngineCoopClientControllerView{});
		if (medicalFrame) return;
		InputAtom event;
		while (DequeueEvent(&event)) AnswerCoopClientAssignmentAsk(event);
		return;
	}
	// Stock's paused game, for both players: a key or a click of either goes on.
	if (presentationReady && CoopClientGamePaused())
	{
		RetirementConfirmation.cancel(); ReturnToMapInput.reset(); HandOverInput.reset();
		const bool medicalFrame = ConsumeFullEngineCoopClientMedicalOwnerChange(Controller, medicalAtFrameStart);
		const FullEngineCoopClientControllerView held = ControllerView(presentation);
		Controller.hold(held);
		if (!medicalFrame) HandleCoopClientPausedInput();
		const CoopClientSquadView squad = SquadView(presentation, held);
		ServeCoopClientSquadOrders(MapView.open() ? nullptr : &squad);
		return;
	}
	// Stock's shop, while a merc of this player trades. Stock keeps the battle's last picture
	// behind it: one without a talk panel, somebody's words or a box.
	if (presentationReady && !MapView.open())
	{
		const CoopClientSpeechView spoken = CaptureCoopClientSpeech();
		if (CoopClientTrades()) ClearBattleForShop();
		const bool clear = !TalkPanelDrawn && !TacticalBoxShown() && !spoken.faceShown && !spoken.textShown && !spoken.boxShown;
		if (ServeCoopClientShop(clear, [](const wchar_t* text) { ScreenFeedback(text, nullptr); }, [] { (void)RequestSelfRetirement(); }))
		{
			RetirementConfirmation.cancel(); CampaignHireInput.reset(); CampaignActionInput.reset(); ReturnToMapInput.reset(); CancelMapPlot(); CloseMapContract(); CloseMapAssign(); HandOverInput.reset();
			(void)ConsumeFullEngineCoopClientMedicalOwnerChange(Controller, medicalAtFrameStart);
			// Stock leaves the panel of whoever traded last on the screen.
			const FullEngineCoopClientControllerView behind = ControllerView(presentation);
			Controller.hold(behind);
			(void)Controller.selectActor(behind, CoopClientShopCustomer());
			(void)Controller.openInventory(behind);
			return;
		}
	}
	if (!presentationReady || MapView.open())
	{
		if (ConsumeFullEngineCoopClientMedicalOwnerChange(Controller, medicalAtFrameStart)) return;
		// Stock's autoresolve window has the screen to itself.
		if (ServeCoopClientAutoResolve())
		{
			// Esc pressed in there is not for the map behind it, which it would leave.
			MapCharacterPressed = CoopClientMapCharacterPart::None;
			MapEscapeRests = FullEngineCoopClientMessageClock() + 1000;
			RetirementConfirmation.cancel(); CampaignHireInput.reset(); CampaignActionInput.reset(); CancelMapPlot(); CloseMapContract(); CloseMapAssign();
			for (InputAtom event; DequeueEvent(&event);) HandleCoopClientAutoResolveInput(event);
			return;
		}
		if (ServeCoopClientPlacement())
		{
			// Esc pressed in there is not for the map behind it, which it would leave.
			MapCharacterPressed = CoopClientMapCharacterPart::None;
			MapEscapeRests = FullEngineCoopClientMessageClock() + 1000;
			RetirementConfirmation.cancel(); CampaignHireInput.reset(); CampaignActionInput.reset(); CancelMapPlot(); CloseMapContract(); CloseMapAssign();
			for (InputAtom event; DequeueEvent(&event);) HandleCoopClientPlacementInput(event);
			return;
		}
		const bool overSector = MapView.open();
		FullEngineCoopClientControllerView sectorView = overSector && presentationReady ? ControllerView(presentation)
			: FullEngineCoopClientControllerView{};
		if (overSector) Controller.hold(sectorView);
		else Controller.synchronize(FullEngineCoopClientControllerView{});
		if (overSector && presentationReady) RefreshExitWalk(presentation);
		ServeCoopClientSquadOrders(nullptr);
		ServeCoopClientSkills(nullptr);
		ServeCoopClientItemGestures(nullptr);
		ServeCoopClientWorldUse(nullptr);
		SendKeptMapStop(runtime);
		OpenMapStartLaptop(runtime);
		RepeatRefusedHire(runtime);
		ServeMapWish(runtime);
		// Over a loaded sector stock's code finds the map's people from here on.
		const CoopClientMapStage stage;
		InputAtom event;
		// Back in the sector, what is still in the queue is the tactical view's.
		while (MapView.open() == overSector && DequeueEvent(&event))
		{
			CoopSession::CoopCampaignStatus campaign;
			CoopSession::CoopCampaignGroups groups;
			CoopSession::CoopCampaignActionResult actionResult;
			CoopSession::CoopCampaignTimeResult timeResult;
			CoopSession::CoopCampaignHireResult hireResult;
			CoopSession::CoopCampaignEconomy economy;
			CoopSession::CoopCampaignAimQuotes quotes;
			bool localLeader = false, pending = false, actionPending = false;
			bool hirePending = false;
			// The boxes over a loaded sector's map come first.
			if (overSector && HandleTacticalBoxInput(event, presentation, sectorView)) continue;
			const bool haveCampaign = MapCampaignStatus(runtime, campaign, localLeader);
			const bool haveGroups = runtime.campaignGroups(groups);
			(void)runtime.campaignActionFeedback(actionResult, actionPending);
			(void)runtime.campaignTimeFeedback(timeResult, pending);
			(void)runtime.campaignHireFeedback(hireResult, hirePending);
			const bool haveEconomy = runtime.campaignEconomy(economy), haveQuotes = runtime.campaignAimQuotes(quotes);
			// Stock's reinforcement question first (S4b), the coordination
			// question (wall 2) and a squad's notice (S4c): their box takes
			// every key and click. Then stock's
			// pre-battle panel (S4a): while it stands it takes the map's clicks.
			if (HandleCoopClientMapBoxInput(event)) continue;
			if (HandleMapReinforcementInput(runtime, event, haveCampaign ? &campaign : nullptr)) continue;
			if (HandleMapCoordinationInput(runtime, event, haveCampaign ? &campaign : nullptr)) continue;
			if (HandleMapNoticeInput(runtime, event, haveCampaign ? &campaign : nullptr)) continue;
			// Stock's boxes on the time controls (S5d) take every key and click too.
			if (HandleMapTimeLeadInput(runtime, event, haveCampaign ? &campaign : nullptr, localLeader)) continue;
			if (HandleMapTravelRefusalInput(event)) continue;
			if (HandleCoopClientMapStartInput(event)) continue;
			// Stock's move box, militia box and the messages over them.
			if (HandleFullEngineCoopClientMapRoutesInput(event)) continue;
			// Stock's paused game (S5c): the time leader's keys and clicks only unpause.
			if (HandleMapPausedInput(runtime, event, haveCampaign ? &campaign : nullptr, localLeader)) continue;
			// Stock's Esc closes the panel of a battle under way first.
			if (MapView.panel() && event.usEvent == KEY_DOWN && event.usParam == ESC)
			{
				MapView.closePanel();
				continue;
			}
			if (MapBattleShown && HandleMapBattleMouse(runtime, event, haveCampaign ? &campaign : nullptr)) continue;
			// Stock's Esc first puts back the landing zone on the cursor.
			if (event.usEvent == KEY_DOWN && event.usParam == ESC && MapLanding.choosing())
			{
				ShowMapLandingNote(MapLanding.cancel(), {}, {});
				RetirementConfirmation.cancel();
				continue;
			}
			// Esc ends stock's map message first and does nothing else, unless a
			// route waits for its confirming click (M1b). Stock's Esc chain takes
			// the message before it closes the assignment or contract menu; their
			// YES/NO and OK boxes take the key before it, as stock's message box
			// screen does. As any other key, it also cancels a pending
			// leave-server confirmation.
			if (event.usEvent == KEY_DOWN && event.usParam == ESC && !MapContract.confirming() &&
				MapAssign.message() == FullEngineCoopClientMapAssign::Message::None && EndMapNote())
			{
				RetirementConfirmation.cancel();
				continue;
			}
			// Then a line somebody says: Esc and Backspace end it, and so does a click
			// on its box, which lies over the map.
			if (HandleCoopClientSpeechInput(event, !MapContract.confirming() &&
				MapAssign.message() == FullEngineCoopClientMapAssign::Message::None))
			{
				RetirementConfirmation.cancel();
				continue;
			}
			// The sector's information box takes every click while it is open.
			if (HandleMapSectorBoxInput(event)) continue;
			// Stock's contract menu and its question next (S2b): they sit over everything else.
			if (HandleMapContractInput(runtime, event)) continue;
			if (HandleMapAssignInput(runtime, event)) continue;
			// Stock's inventories over the map and the list, and the item's box in them. Esc
			// ends a plotted route and the question about leaving before it closes them.
			if (!CampaignHireInput.open() && !(event.usEvent == KEY_DOWN && event.usParam == ESC &&
					(MapPlot.plotting() || RetirementConfirmation.pending())) &&
				HandleMapInventoryInput(event)) continue;
			// The leader's right click on stock's clock offers the time controls
			// to the other player in stock's YES/NO box (S5d); stock's clock
			// takes only the left button.
			if (MapPanelShown && haveCampaign && localLeader &&
				(event.usEvent == RIGHT_BUTTON_DOWN || event.usEvent == RIGHT_BUTTON_UP) &&
				FullEngineCoopClientMapPanelAt(static_cast<std::int32_t>(_EvMouseX(&event)),
					static_cast<std::int32_t>(_EvMouseY(&event))) == FullEngineCoopClientMapPanelHit::Clock)
			{
				if (event.usEvent == RIGHT_BUTTON_UP)
					OpenedMapTimeLead(MapTimeLead.clickClock(campaign, localLeader, MapTimeLeadUsable(runtime)));
				continue;
			}
			// The panel's message list next (S3d): its arrows, slider bar and wheel.
			if (MapPanelShown && HandleMapMessageMouse(event)) continue;
			const CoopSession::CoopCampaignGroups* const squads = haveCampaign && haveGroups &&
				CoopSession::ValidCoopCampaignGroups(groups) && groups.sessionEpoch == campaign.sessionEpoch ? &groups : nullptr;
			if (HandleMapTeamWheel(event, squads)) continue;
			// A right click on a filter button does nothing there (S6a): stock's
			// button takes it, and it reaches no map click.
			if (MapPanelShown && (event.usEvent == RIGHT_BUTTON_DOWN || event.usEvent == RIGHT_BUTTON_UP))
			{
				FullEngineCoopClientMapFilter filter = FullEngineCoopClientMapFilter::Count;
				if (FullEngineCoopClientMapPanelFilterOf(FullEngineCoopClientMapPanelAt(static_cast<std::int32_t>(_EvMouseX(&event)),
					static_cast<std::int32_t>(_EvMouseY(&event))), filter))
				{
					// Stock's button checks end the map's message on the press (M1b).
					if (event.usEvent == RIGHT_BUTTON_DOWN) (void)EndMapNote();
					continue;
				}
			}
			// Stock's four level places beside the filters act on the release.
			if (MapPanelShown && (event.usEvent == LEFT_BUTTON_DOWN || event.usEvent == LEFT_BUTTON_UP))
			{
				const std::int32_t level = CoopClientMapLevelAt(static_cast<std::int32_t>(_EvMouseX(&event)),
					static_cast<std::int32_t>(_EvMouseY(&event)));
				if (level >= 0)
				{
					MapPanelPressed = FullEngineCoopClientMapPanelHit::None;
					if (event.usEvent == LEFT_BUTTON_UP) ShowMapLevel(level);
					continue;
				}
			}
			// Stock's map bottom panel (S3): an arrow, the speed text or the
			// clock presses on button-down and acts on release over the same
			// control; the panel takes its own clicks. Space, +, - and stock's
			// Pause key work the same controls.
			if (MapPanelShown && (event.usEvent == LEFT_BUTTON_DOWN || event.usEvent == LEFT_BUTTON_UP))
			{
				using Hit = FullEngineCoopClientMapPanelHit;
				const Hit hit = FullEngineCoopClientMapPanelAt(static_cast<std::int32_t>(_EvMouseX(&event)),
					static_cast<std::int32_t>(_EvMouseY(&event)));
				const Hit pressed = MapPanelPressed;
				MapPanelPressed = Hit::None;
				// Stock's filter buttons (S6a) act on the press; the release does nothing.
				FullEngineCoopClientMapFilter filter = FullEngineCoopClientMapFilter::Count;
				if (FullEngineCoopClientMapPanelFilterOf(hit, filter))
				{
					// Stock's button checks end the map's message first (M1b,
					// CommonBtnCallbackBtnDownChecks), hatched buttons too; then
					// the toggle, so Militia on again starts a fresh note.
					if (event.usEvent == LEFT_BUTTON_DOWN) (void)EndMapNote();
					if (event.usEvent == LEFT_BUTTON_DOWN && MapFilterEnabled(filter)) PlayCoopClientClick();
					if (event.usEvent == LEFT_BUTTON_DOWN) PressMapFilter(filter);
					continue;
				}
				const bool control = hit == Hit::Faster || hit == Hit::Slower || hit == Hit::Speed || hit == Hit::Clock;
				// Stock's exit buttons (S3e) press and act the same way.
				const std::size_t exit = MapExitIndex(hit);
				// Before the first landing either player says with them when to land.
				const bool start = control && hit != Hit::Clock && CoopClientMapStart().choosing();
				if (event.usEvent == LEFT_BUTTON_DOWN && start) MapPanelPressed = hit;
				else if (event.usEvent == LEFT_BUTTON_DOWN && control && haveCampaign && (localLeader || overSector))
				{
					// While plotting, a press on a compression control only cancels
					// the plot (stock's CommonTimeCompressionChecks); the clock's
					// region does not check.
					if (CoopClientHelicopterPlotting() && hit != Hit::Clock) CancelCoopClientHelicopterPlot();
					else if (MapPlot.plotting() && hit != Hit::Clock) CancelMapPlot();
					else if (overSector || MapTimeControlEnabled(hit, campaign, MapTimeAllowed(runtime, campaign, localLeader)))
						MapPanelPressed = hit;
				}
				else if (event.usEvent == LEFT_BUTTON_UP && control && hit == pressed && haveCampaign)
					HandleMapTime(runtime, hit == Hit::Faster ? FullEngineCoopClientMapTime::Control::Faster
						: hit == Hit::Slower ? FullEngineCoopClientMapTime::Control::Slower
						: hit == Hit::Clock ? FullEngineCoopClientMapTime::Control::Pause
						: FullEngineCoopClientMapTime::Control::Toggle, campaign, localLeader);
				// Another player's click lands on stock's mask over the time
				// controls, whose release says why time is not theirs to run
				// (CompressMaskClickCallback, TellPlayerWhyHeCantCompressTime): who
				// holds them, or, with that player offline, whether to take them (S5d).
				else if (event.usEvent == LEFT_BUTTON_UP && control && pressed == Hit::None && haveCampaign && !localLeader)
					OpenedMapTimeLead(MapTimeLead.clickControl(campaign, localLeader, MapTimeLeadUsable(runtime)));
				else if (event.usEvent == LEFT_BUTTON_DOWN && exit < FullEngineCoopClientMapExitCount && haveCampaign &&
					MapExitsEnabled(runtime, campaign)[exit])
					MapPanelPressed = hit;
				else if (event.usEvent == LEFT_BUTTON_UP && exit < FullEngineCoopClientMapExitCount && hit == pressed &&
					haveCampaign)
					HandleMapExit(runtime, hit, campaign);
				if (hit != Hit::None || pressed != Hit::None) continue;
			}
			// Stock's team list beside the map (S2a): its sort buttons and rows.
			if (MapTeamShown && HandleMapTeamMouse(runtime, event, haveCampaign ? &campaign : nullptr,
				haveGroups ? &groups : nullptr)) continue;
			// And the character panel under or beside it.
			if (HandleMapCharacterMouse(runtime, event, squads)) continue;
			if (MapPanelShown && haveCampaign && event.usEvent == KEY_DOWN && !CampaignHireInput.open() &&
				(event.usParam == SPACE || event.usParam == '+' || event.usParam == '=' || event.usParam == '-' ||
				 event.usParam == '_' || event.usParam == PAUSE))
			{
				const bool plotting = MapPlot.plotting() || CoopClientHelicopterPlotting();
				HandleMapTime(runtime, event.usParam == SPACE ? FullEngineCoopClientMapTime::Control::Toggle
					: event.usParam == '+' || event.usParam == '=' ? FullEngineCoopClientMapTime::Control::Faster
					: event.usParam == PAUSE ? FullEngineCoopClientMapTime::Control::Pause
					: FullEngineCoopClientMapTime::Control::Slower, campaign, localLeader);
				// Another player's key says why time does not run, as their click does:
				// stock's keys and buttons end in the same TellPlayerWhyHeCantCompressTime.
				if (!localLeader && !plotting)
					OpenedMapTimeLead(MapTimeLead.clickControl(campaign, localLeader, MapTimeLeadUsable(runtime)));
				continue;
			}
			// Stock's message-list keys (S3d): Home and End jump to its ends,
			// Shift+PgUp and Shift+PgDn step a page, and (S5b) the Up and Down
			// arrows a line, as stock's map keys scroll its list by one.
			if (MapPanelShown && event.usEvent == KEY_DOWN && !CampaignHireInput.open() &&
				(event.usParam == HOME || event.usParam == END || event.usParam == SHIFT_PGUP ||
				 event.usParam == SHIFT_PGDN || event.usParam == UPARROW || event.usParam == DNARROW))
			{
				if (event.usParam == HOME) MapMessages.top();
				else if (event.usParam == END) MapMessages.bottom();
				else StepMapMessages(event.usParam == SHIFT_PGUP || event.usParam == UPARROW
					? FullEngineCoopClientMapPanelHit::MessageUp : FullEngineCoopClientMapPanelHit::MessageDown,
					event.usParam == SHIFT_PGUP || event.usParam == SHIFT_PGDN);
				continue;
			}
			// Stock's keys for its options, help, saves and chat.
			if (MapPanelShown && haveCampaign && !CampaignHireInput.open() && TakeCoopClientPageKey(event, false))
			{
				RetirementConfirmation.cancel();
				continue;
			}
			// Stock's merc keys (S5b): Left and Right the previous or next merc
			// in the team list, PgUp and PgDn the first or last. Over the
			// pre-battle panel they scroll its lists instead (HandleMapBattleKey
			// took them). As in
			// stock's key handler, an open contract or assignment menu does not
			// stop them (the menu keeps the merc it opened for); their YES/NO
			// and OK boxes took every key above, as stock's message box does.
			if (MapTeamShown && event.usEvent == KEY_DOWN && !CampaignHireInput.open() &&
				(event.usParam == LEFTARROW || event.usParam == RIGHTARROW || event.usParam == PGUP ||
				 event.usParam == PGDN))
			{
				const bool page = event.usParam == PGUP || event.usParam == PGDN;
				if (!page || !MapBattleShown)
				{
					const bool sameSession = haveCampaign && haveGroups && CoopSession::ValidCoopCampaignGroups(groups) &&
						groups.sessionEpoch == campaign.sessionEpoch;
					using Step = FullEngineCoopClientMapTeam::Step;
					StepMapTeam(event.usParam == LEFTARROW ? Step::Previous : event.usParam == RIGHTARROW ? Step::Next
						: event.usParam == PGUP ? Step::First : Step::Last, sameSession ? &groups : nullptr);
				}
				continue;
			}
			if (HandleMapTeamKey(runtime, event, squads)) continue;
			// The key that opened the map over the sector closes it again.
			if (overSector && event.usEvent == KEY_DOWN && event.usParam == 'm' &&
				(event.usKeyState & (ALT_DOWN | CTRL_DOWN)) == 0)
			{
				RetirementConfirmation.cancel();
				CloseMapView();
				continue;
			}
			// Stock's filter keys (S6a): lower-case t, w, m, z, a, i, q and r on the
			// press, with stock's modifier rules; a hatched filter's key does nothing.
			FullEngineCoopClientMapFilter filterKey = FullEngineCoopClientMapFilter::Count;
			if (MapPanelShown && event.usEvent == KEY_DOWN && !CampaignHireInput.open() &&
				FullEngineCoopClientMapFilters::key(event.usParam, (event.usKeyState & ALT_DOWN) != 0,
					(event.usKeyState & CTRL_DOWN) != 0, MapBattleShown, filterKey))
			{
				PressMapFilter(filterKey);
				continue;
			}
			if (MapPanelShown && !CampaignHireInput.open() && HandleCoopClientSettingsKey(event)) continue;
			// The stock strategic map's route plot (S1): left clicks plot and
			// confirm; a right click or Esc cancels.
			if (event.usEvent == LEFT_BUTTON_UP || event.usEvent == RIGHT_BUTTON_UP)
			{
				HandleMapClick(runtime, event, haveCampaign ? &campaign : nullptr, haveGroups ? &groups : nullptr);
				continue;
			}
			if (HandleMapEscape(runtime, event, haveCampaign ? &campaign : nullptr)) continue;
			// Also where the map's panel is missing: nobody stays on the map over a sector.
			if (overSector && event.usEvent == KEY_DOWN && event.usParam == ESC && !MapPlot.plotting() &&
				!CoopClientHelicopterPlotting() && !RetirementConfirmation.pending())
			{
				CloseMapView();
				continue;
			}
			if (event.usEvent == KEY_DOWN && event.usParam == ESC) CancelMapPlot();
			// Stock's key for the laptop (GetMapKeyboardInput).
			if (MapPanelShown && haveCampaign && event.usEvent == KEY_DOWN && event.usParam == 'l' &&
				!(event.usKeyState & (ALT_DOWN | CTRL_DOWN)) && !CampaignHireInput.open())
			{
				HandleMapExit(runtime, FullEngineCoopClientMapPanelHit::Laptop, campaign);
				continue;
			}
			const bool hireWasOpen = CampaignHireInput.open();
			const auto hire = CampaignHireInput.handle(CampaignHireKey(event.usParam),event.usEvent == KEY_DOWN,event.usEvent == KEY_UP,
				haveCampaign ? &campaign : nullptr,haveEconomy ? &economy : nullptr,haveQuotes ? &quotes : nullptr,
				!runtime.selfRetirementPending() && !runtime.retired() && !RetirementConfirmation.pending(),pending || actionPending || hirePending);
			const bool hireOwnsKey = hireWasOpen || CampaignHireInput.open();
			if (hire)
			{
				LastSendResult = runtime.requestCampaignHire(hire->profile,hire->days,hire->buyGear);
				HaveSendResult = LastSendResult != CoopSession::FullEngineCoopClientResult::Success; LastSendWorldGeneration = 0;
			}
			// Time runs from stock's controls under the map (S3): its arrows,
			// Space, + and -. The P, 1, 2 and 3 keys are gone (S5a).
			if (hireOwnsKey) { RetirementConfirmation.cancel(); continue; }
			const bool leaveKey = (event.usParam == 'x' || event.usParam == 'X') &&
				(event.usEvent == KEY_UP || (event.usKeyState & ALT_DOWN) != 0);
			if (retirementEligible && leaveKey && event.usEvent == KEY_UP)
				RetirementConfirmation.releaseLeave(ScreenFrame);
			else if (retirementEligible && leaveKey && event.usEvent == KEY_DOWN)
			{
				if (RetirementConfirmation.pressLeave(ScreenFrame) &&
					RequestSelfRetirement())
					retirementEligible = false;
			}
			else if (event.usEvent == KEY_DOWN)
				RetirementConfirmation.cancel();
		}
		return;
	}

	// Tactical input owns key releases while its presentation is active. Do not
	// retain a strategic key latch across that different input owner.
	CampaignActionInput.reset();
	CampaignHireInput.reset();
	FullEngineCoopClientControllerView view = ControllerView(presentation);
	Controller.synchronize(view);
	if (Controller.interruptFocusDue() &&
		RecenterFullEngineCoopClientPresentationCameraOnSelectedActor(
			presentation.state.worldGeneration))
		Controller.interruptFocusDone();
	// Stock's merc panel: gone when stock has none for the merc who is selected now or none
	// is on the screen (what is clicked there would do things nobody sees), and out of the
	// way while the mouse is off it.
	if (Controller.inventoryShown() &&
		(CoopClientMercPanelMissing() || CoopClientMercPanelRefused(Controller.selectedActor())))
		Controller.closeInventory();
	TellPanelNotice(false);
	const auto aside = []() noexcept {
		PutMercPanelAside(CoopClientStockPanelsAt(static_cast<std::int32_t>(gusMouseXPos),
			static_cast<std::int32_t>(gusMouseYPos)));
	};
	aside();
	// Stock's talk panel holds the mouse while it is up (11.27a): no hover
	// picks a cursor, a lock, an item label or a preview under it. Once a
	// panel closed after its Give row, the merc's inventory panel opens.
	const bool talking = SynchronizeTalkPanel(&presentation);
	if (!talking && TalkPanelGiveDue)
	{
		TalkPanelGiveDue = false;
		if (Controller.selectActor(view, TalkPanelGiveMerc)) (void)Controller.openInventory(view);
		TalkPanelGiveMerc = {};
	}
	// Whatever takes the mouse away from the sector ends a drag: the button would
	// come up there, and the spread would wait for the next click.
	if (talking || TacticalBoxShown() || Controller.inventoryOpen() || Controller.selectingDoor()) Controller.cancelSpread();
	// The mouse over an enemy picks the action cursor and locks the gun before
	// this frame's clicks, and the locked shot's preview is asked for (11.1, 10.8).
	if (!talking) RefreshHandKey(presentation, view);
	if (!talking) RefreshActionCursor(presentation, view);
	if (!talking) RefreshWaitingShot(presentation, view);
	RefreshDoorMenu(presentation, view);
	RefreshReceiptRefusal(presentation);
	AnnounceIdleInterrupt(ControllerView(presentation));
	RefreshItemWalk(presentation, view);
	RefreshMineWalk(presentation, view);
	RefreshRobotWalk(presentation, view);
	RefreshAidWalk(presentation, view);
	RefreshHandItemOrder(presentation, view);
	RefreshExitWalk(presentation);
	if (!talking) RefreshItemHover(presentation, view);
	if (!talking) ApplyRoundsClicks(presentation);
	if (!talking) RefreshShotPreview(presentation);
	RefreshBattleMenus(presentation, view);
	RefreshMouseEdgeScroll(presentation);
	const CoopClientSkillView skill = SkillView(presentation, view);
	ServeCoopClientSkills(&skill);
	const CoopClientItemView item = ItemView(presentation, view);
	ServeCoopClientItemGestures(&item);
	const CoopClientUseView use = UseView(presentation, view);
	ServeCoopClientWorldUse(&use);
	FollowCoopClientWalk(use);
	OpenStealList(view);
	const CoopClientSquadView squad = SquadView(presentation, view);
	ServeCoopClientSquadOrders(&squad);
	RefreshCoopClientRadar(presentation, talking || Controller.selectingDoor() || TacticalBoxShown() || CoopClientMilitiaMenuUp() ||
		CoopClientSkillBoxUp() || CoopClientItemMenuUp() || BattleMenuOpen());
	HandleInput(presentation, view, retirementEligible, medicalAtFrameStart);
	aside();
}

bool CaptureFullEngineCoopClientMedicalControls(FullEngineCoopClientMedicalControls& output) noexcept
{
	output = {};
	FullEngineCoopClientPresentationView presentation;
	if (!GetFullEngineCoopClientRuntime().presentationView(presentation) ||
		!presentation.snapshot || presentation.resynchronizing) return false;
	const auto view = ControllerView(presentation);
	if (!Controller.ready(view)) return false;
	const auto* owner = view.inventoryFor(Controller.selectedActor());
	if (!owner || (Controller.selectingFirstAid() && !Controller.firstAidSelectionCurrent(view))) return false;
	output.sessionEpoch = owner->sessionEpoch;
	output.worldGeneration = owner->worldGeneration;
	output.publicRevision = presentation.state.revision;
	output.baselineId = owner->baselineId;
	output.inventoryRevision = owner->inventoryRevision;
	output.outstandingCommandId = view.outstandingCommandId;
	output.medic = Controller.selectedActor();
	output.selecting = Controller.selectingFirstAid();
	output.patient = Controller.firstAidPatient();
	output.actionsEnabled = Controller.actionsEnabled(view);
	return true;
}

TacticalEntityId GetFullEngineCoopClientSelectedActor() noexcept
{
	return Controller.selectedActor();
}

TacticalEntityId GetFullEngineCoopClientTalkTarget() noexcept
{
	FullEngineCoopClientPresentationView presentation;
	if (!GetFullEngineCoopClientRuntime().presentationView(presentation) ||
		!presentation.snapshot || presentation.resynchronizing) return {};
	const auto view = ControllerView(presentation);
	return Controller.ready(view) ? NearestTalkTarget(view) : TacticalEntityId{};
}

bool CaptureFullEngineCoopClientMeanwhileControls(FullEngineCoopClientMeanwhileControls& output) noexcept
{
	output = {};
	auto& runtime = GetFullEngineCoopClientRuntime();
	CoopSession::CoopCampaignStatus status; CoopSession::CoopCampaignGroups groups;
	CoopSession::CoopCampaignActionResult action; CoopSession::CoopCampaignTimeResult time; CoopSession::CoopCampaignHireResult hire;
	bool leader = false, actionPending = false, timePending = false, hirePending = false;
	if (!runtime.campaignStatus(status, leader) || !runtime.campaignGroups(groups) || !status.meanwhile.id) return false;
	(void)runtime.campaignActionFeedback(action, actionPending); (void)runtime.campaignTimeFeedback(time, timePending);
	(void)runtime.campaignHireFeedback(hire, hirePending);
	output.pending = actionPending || timePending || hirePending;
	MeanwhileInput.synchronize(&status, &groups, !runtime.selfRetirementPending() && !runtime.retired(), output.pending);
	output.sessionEpoch = status.sessionEpoch; output.controlRevision = status.timeControlRevision;
	output.groupsRevision = groups.revision; output.notice = status.meanwhile.id;
	output.scene = unsigned(status.meanwhile.scene);
	output.enabled = MeanwhileInput.enabled();
	return true;
}

bool CaptureFullEngineCoopClientBattleNoticeControls(FullEngineCoopClientBattleNoticeControls& output) noexcept
{
	output = {};
	auto& runtime = GetFullEngineCoopClientRuntime();
	CoopSession::CoopCampaignStatus status; CoopSession::CoopCampaignGroups groups;
	CoopSession::CoopCampaignActionResult action; CoopSession::CoopCampaignTimeResult time; CoopSession::CoopCampaignHireResult hire;
	bool leader = false, actionPending = false, timePending = false, hirePending = false;
	if (!runtime.campaignStatus(status, leader) || !runtime.campaignGroups(groups) || !status.battleNotice.id) return false;
	(void)runtime.campaignActionFeedback(action, actionPending); (void)runtime.campaignTimeFeedback(time, timePending);
	(void)runtime.campaignHireFeedback(hire, hirePending);
	output.pending = actionPending || timePending || hirePending;
	BattleNoticeInput.synchronize(&status, &groups, !runtime.selfRetirementPending() && !runtime.retired(), output.pending);
	output.sessionEpoch = status.sessionEpoch; output.controlRevision = status.timeControlRevision;
	output.groupsRevision = groups.revision; output.notice = status.battleNotice.id;
	output.sectorControlLost = status.battleNotice.sectorControlLost;
	output.kind = unsigned(status.battleNotice.kind); output.x = status.battleNotice.x; output.y = status.battleNotice.y; output.z = status.battleNotice.z;
	output.militiaLost = status.battleNotice.militiaLost; output.enemiesKilled = status.battleNotice.enemiesKilled;
	output.enabled = BattleNoticeInput.enabled();
	return true;
}

void CaptureFullEngineCoopClientUiMessage(FullEngineCoopClientUiMessageView& output) noexcept
{
	output = {};
	output.shown = UiMessage.shown && UiMessage.drawn;
	if (!output.shown) return;
	output.box = {UiMessage.x, UiMessage.y, UiMessage.width, UiMessage.height};
	for (std::size_t i = 0; UiMessage.text[i] != L'\0' && i + 1 < output.text.size(); ++i)
		output.text[i] = UiMessage.text[i] < 128 ? static_cast<char>(UiMessage.text[i]) : '?';
}

bool CaptureFullEngineCoopClientReturnToMapControls(FullEngineCoopClientReturnToMapControls& output) noexcept
{
	output = {};
	output.mapView = MapView.open();
	output.mapPanel = MapView.panel() && MapBattleShown;
	auto& runtime = GetFullEngineCoopClientRuntime();
	CoopSession::CoopCampaignStatus status; CoopSession::CoopCampaignGroups groups;
	CoopSession::CoopCampaignActionResult action; CoopSession::CoopCampaignTimeResult time; CoopSession::CoopCampaignHireResult hire;
	bool leader = false, actionPending = false, timePending = false, hirePending = false;
	if (!runtime.campaignStatus(status, leader) || !runtime.campaignGroups(groups)) return false;
	const std::uint64_t battle = BattleToWalkOutOf(status);
	const bool retreats = FullEngineCoopClientReturnToMapInput::retreatAvailable(&status, &groups, battle);
	if (!retreats && !FullEngineCoopClientReturnToMapInput::available(&status, &groups)) return false;
	output.battle = retreats ? battle : 0;
	(void)runtime.campaignActionFeedback(action, actionPending); (void)runtime.campaignTimeFeedback(time, timePending);
	(void)runtime.campaignHireFeedback(hire, hirePending);
	output.pending = actionPending || timePending || hirePending;
	ReturnToMapInput.synchronize(&status, &groups, !runtime.selfRetirementPending() && !runtime.retired(), output.pending, battle);
	output.sessionEpoch = status.sessionEpoch; output.controlRevision = status.timeControlRevision;
	output.groupsRevision = groups.revision; output.securedSector = status.securedSector;
	output.armed = ReturnToMapInput.armed(); output.enabled = ReturnToMapInput.enabled();
	output.exitArmed = ReturnToMapInput.exitArmed(); output.exitGroup = ReturnToMapInput.exitGroup();
	output.edgeArmed = ReturnToMapInput.edgeArmed();
	output.edgeX = ReturnToMapInput.edgeX(); output.edgeY = ReturnToMapInput.edgeY();
	output.bandageArmed = ReturnToMapInput.bandageArmed();
	FullEngineCoopClientUiMessageView message;
	CaptureFullEngineCoopClientUiMessage(message);
	output.uiMessageShown = message.shown;
	output.uiMessageBox = message.box;
	output.uiMessage = message.text;
	const FullEngineCoopClientSectorExitMenuDrawn& menu = ExitMenu.drawn();
	output.menuShown = ExitMenuDrawn && menu.shown;
	if (output.menuShown)
	{
		output.menuBox = {menu.x, menu.y, menu.width, menu.height};
		for (std::size_t button = 0; button < output.menuButtons.size(); ++button)
			output.menuButtons[button] = {menu.buttonX[button], menu.buttonY[button], menu.buttonWidth, menu.buttonHeight};
		const auto ascii = [](const wchar_t* text, std::array<char, 24>& out) noexcept
		{
			for (std::size_t i = 0; text != nullptr && text[i] != L'\0' && i + 1 < out.size(); ++i)
				out[i] = text[i] < 128 ? static_cast<char>(text[i]) : '?';
		};
		for (std::size_t button = 0; button < output.menuLabels.size(); ++button)
			ascii(ExitMenuShown.buttons[button], output.menuLabels[button]);
		for (std::size_t option = 0; option < output.menuOptions.size(); ++option)
		{
			ascii(ExitMenuShown.options[option], output.menuOptions[option]);
			output.menuOn[option] = ExitMenuShown.on[option];
			output.menuEnabled[option] = ExitMenuShown.enabled[option];
		}
	}
	output.exitTile = output.exitArmed ? ExitMenuTile : -1;
	output.exitWalking = ExitWalk.armed();
	return true;
}

bool CaptureFullEngineCoopClientTalkPanel(FullEngineCoopClientTalkPanelControls& output) noexcept
{
	output = {};
	CoopSession::CoopConversation conversation;
	if (!OpenConversation(conversation)) return false;
	output.conversation = conversation.conversation;
	const FullEngineCoopClientTalkPanelDrawn& drawn = TalkPanel.drawn();
	output.shown = TalkPanelDrawn && drawn.shown && TalkPanelConversation == conversation.conversation;
	if (!output.shown) return true;
	const auto box = [](const TalkPanelRegion& region) noexcept
	{
		return std::array<std::int32_t, 4>{region.left, region.top, region.right, region.bottom};
	};
	const auto ascii = [](const wchar_t* text, auto& out) noexcept
	{
		for (std::size_t i = 0; text != nullptr && text[i] != L'\0' && i + 1 < out.size(); ++i)
			out[i] = text[i] < 128 ? static_cast<char>(text[i]) : '?';
	};
	output.panel = box(TalkPanelBackRegion(drawn.panel, drawn.width, drawn.height));
	ascii(TalkPanelShown.name, output.name);
	for (std::size_t i = 0; i < drawn.face.size() && drawn.face[i] != '\0' && i + 1 < output.face.size(); ++i)
		output.face[i] = drawn.face[i];
	output.shaded = drawn.state.shaded;
	for (std::size_t row = 0; row < TalkPanelRows; ++row)
	{
		output.rows[row] = box(TalkPanelRowRegion(drawn.panel, row));
		ascii(TalkPanelShown.words[row], output.words[row]);
		output.rowEnabled[row] = drawn.state.rowsEnabled;
		output.rowLit[row] = drawn.litRow == static_cast<std::int32_t>(row);
	}
	output.done = box(TalkPanelDoneRegion(drawn.panel, drawn.doneWidth, drawn.doneHeight));
	ascii(TalkPanelShown.done, output.doneWord);
	output.doneEnabled = drawn.state.doneEnabled;
	output.doneLit = drawn.doneLit;
	output.donePressed = drawn.donePressed;
	output.subtitleShown = drawn.subtitleShown;
	if (drawn.subtitleShown)
		output.subtitle = {drawn.subtitle.x, drawn.subtitle.y, drawn.subtitle.x + drawn.subtitleWidth,
			drawn.subtitle.y + drawn.subtitleHeight};
	return true;
}

bool CaptureFullEngineCoopClientHandOverControls(FullEngineCoopClientHandOverControls& output) noexcept
{
	output = {};
	auto& runtime = GetFullEngineCoopClientRuntime();
	CoopSession::CoopCampaignStatus status; bool leader = false;
	if (!runtime.campaignStatus(status, leader) || !FullEngineCoopClientHandOverInput::available(&status)) return false;
	TacticalEntityId selected{};
	const bool controlled = SelectedActorControlled(selected);
	output.pending = CampaignRequestPending(runtime);
	HandOverInput.synchronize(&status, selected, controlled, !runtime.selfRetirementPending() && !runtime.retired(), output.pending);
	output.sessionEpoch = status.sessionEpoch;
	output.selected = HandOverInput.selected();
	output.armed = HandOverInput.armedActor();
	output.enabled = HandOverInput.enabled();
	return true;
}

bool CaptureFullEngineCoopClientSurrenderControls(FullEngineCoopClientSurrenderControls& output) noexcept
{
	output = {};
	auto& runtime = GetFullEngineCoopClientRuntime();
	CoopSession::CoopCampaignStatus status; CoopSession::CoopCampaignGroups groups;
	CoopSession::CoopCampaignActionResult action; CoopSession::CoopCampaignTimeResult time; CoopSession::CoopCampaignHireResult hire;
	bool leader = false, actionPending = false, timePending = false, hirePending = false;
	if (!runtime.campaignStatus(status, leader) || !runtime.campaignGroups(groups) || !status.surrenderOffer) return false;
	(void)runtime.campaignActionFeedback(action, actionPending); (void)runtime.campaignTimeFeedback(time, timePending);
	(void)runtime.campaignHireFeedback(hire, hirePending);
	output.pending = actionPending || timePending || hirePending;
	SurrenderInput.synchronize(&status, &groups, !runtime.selfRetirementPending() && !runtime.retired(), output.pending);
	output.sessionEpoch = status.sessionEpoch; output.controlRevision = status.timeControlRevision;
	output.groupsRevision = groups.revision; output.offer = status.surrenderOffer;
	output.enabled = SurrenderInput.enabled() && !SurrenderStillSpoken(output.offer);
	return true;
}

bool CaptureFullEngineCoopClientNpcQuestionControls(FullEngineCoopClientNpcQuestionControls& output) noexcept
{
	output = {};
	auto& runtime = GetFullEngineCoopClientRuntime();
	CoopSession::CoopCampaignStatus status; CoopSession::CoopCampaignGroups groups; CoopSession::CoopConversation conversation;
	bool leader = false;
	if (!runtime.campaignStatus(status, leader) || !runtime.campaignGroups(groups) || !runtime.conversation(conversation)) return false;
	const auto question = FullEngineCoopClientNpcQuestionInput::standing(&status, &conversation);
	if (!question) return false;
	output.pending = CampaignRequestPending(runtime);
	NpcQuestionInput.ask(question);
	NpcQuestionInput.synchronize(&status, &groups, !runtime.selfRetirementPending() && !runtime.retired(), output.pending);
	output.sessionEpoch = status.sessionEpoch; output.controlRevision = status.timeControlRevision;
	output.groupsRevision = groups.revision; output.question = question;
	output.enabled = NpcQuestionInput.enabled();
	return true;
}

bool CaptureFullEngineCoopClientCampaignControls(FullEngineCoopClientCampaignControls& output) noexcept
{
	output = {};
	auto& runtime = GetFullEngineCoopClientRuntime();
	CoopSession::CoopCampaignStatus status;
	CoopSession::CoopCampaignGroups groups;
	CoopSession::CoopCampaignActionResult actionResult;
	CoopSession::CoopCampaignTimeResult timeResult;
	CoopSession::CoopCampaignHireResult hireResult;
	bool localLeader = false, actionPending = false, timePending = false, hirePending = false;
	if (!runtime.campaignStatus(status, localLeader) || !runtime.campaignGroups(groups) ||
		status.phase != CoopSession::CoopCampaignPhase::Strategic || groups.sessionEpoch != status.sessionEpoch ||
		!CoopSession::ValidCoopCampaignStatus(status) || !CoopSession::ValidCoopCampaignGroups(groups)) return false;
	(void)runtime.campaignActionFeedback(actionResult, actionPending);
	(void)runtime.campaignTimeFeedback(timeResult, timePending);
	(void)runtime.campaignHireFeedback(hireResult, hirePending);
	const bool eligible = !status.meanwhile.id && !runtime.selfRetirementPending() && !runtime.retired() && !RetirementConfirmation.pending() && !CampaignHireInput.open();
	CampaignActionInput.synchronize(&status, &groups, eligible, actionPending || timePending || hirePending);
	output.sessionEpoch = status.sessionEpoch; output.controlRevision = status.timeControlRevision;
	output.groupsRevision = groups.revision; output.decision = status.arrival.decision;
	output.selected = CampaignActionInput.selected();
	// Stock's YES/NO box asks about the time controls (S5d): it takes every key.
	output.timeLeadArmed = MapTimeLead.question();
	output.enabled = eligible && !actionPending && !timePending && !hirePending;
	return true;
}

void UseFullEngineCoopClientHiringPanel(bool text) noexcept { TextHiringPanel = text; }

bool CaptureFullEngineCoopClientCampaignHireControls(FullEngineCoopClientCampaignHireControls& output) noexcept
{
	output = {};
	auto& runtime = GetFullEngineCoopClientRuntime();
	CoopSession::CoopCampaignStatus status; CoopSession::CoopCampaignEconomy economy; CoopSession::CoopCampaignAimQuotes quotes;
	CoopSession::CoopCampaignHireResult hire; CoopSession::CoopCampaignActionResult action; CoopSession::CoopCampaignTimeResult time;
	bool leader = false, hirePending = false, actionPending = false, timePending = false;
	if (!runtime.campaignStatus(status,leader) || !runtime.campaignEconomy(economy) || !runtime.campaignAimQuotes(quotes) ||
		status.phase != CoopSession::CoopCampaignPhase::Strategic || status.arrival.decision || status.meanwhile.id) return false;
	(void)runtime.campaignHireFeedback(hire,hirePending); (void)runtime.campaignActionFeedback(action,actionPending); (void)runtime.campaignTimeFeedback(time,timePending);
	CampaignHireInput.synchronize(&status,&economy,&quotes,!runtime.selfRetirementPending() && !runtime.retired() && !RetirementConfirmation.pending(),
		hirePending || actionPending || timePending);
	output.sessionEpoch = status.sessionEpoch; output.controlRevision = status.timeControlRevision;
	output.economyRevision = economy.revision; output.quoteRevision = quotes.revision; output.profile = CampaignHireInput.profile(); output.days = CampaignHireInput.days();
	output.open = CampaignHireInput.open(); output.armed = CampaignHireInput.armed(); output.enabled = CampaignHireInput.enabled();
	output.canHire = CampaignHireInput.canHire(status,economy,quotes); output.buyGear = CampaignHireInput.buyGear();
	return true;
}

bool CaptureCoopClientStockPanelsView(CoopClientStockPanelsView& output) noexcept
{
	// The list of this player's mercs is in it.
	static FullEngineCoopClientPresentationView presentation;
	auto& runtime = GetFullEngineCoopClientRuntime();
	if (!runtime.presentationView(presentation) || presentation.snapshot == nullptr || presentation.resynchronizing)
		return false;
	CoopSession::CoopCampaignStatus status;
	bool leader = false;
	output = {};
	output.snapshot = presentation.snapshot;
	output.world = presentation.state.worldGeneration;
	output.revision = presentation.state.revision;
	output.own = presentation.assignedActors.data();
	output.ownCount = presentation.assignedActorCount;
	output.selected = Controller.selectedActor();
	if (Controller.inventoryShown() && Controller.activeModalWorldMatches(presentation.state.worldGeneration))
	{
		output.merc = Controller.inventoryDisplayActor();
		if (!Controller.pickingUpInventory())
		{
			output.heldSlot = Controller.inventorySourceSlot();
			output.holder = Controller.selectedActor();
			output.heldCount = Controller.inventoryHeldCount();
			output.heldObject = Controller.inventoryHeldObject();
		}
	}
	if (runtime.campaignStatus(status, leader)) output.worldSeconds = status.worldSeconds;
	output.cursor = TalkCursorUp() ? TacticalPanelAction::Talk : LookCursorUp() ? TacticalPanelAction::Look :
		HandCursorUp() ? TacticalPanelAction::HandCursor : TacticalPanelAction::None;
	output.turnWords = StockTurnWords;
	output.goesOn = GoesOnShown;
	output.goesOnWord = TacticalStr[CONTINUE_OVER_FACE_STR];
	(void)HoveredActor(output.underMouse);
	if (const auto* const page = CoopClientBookPage(CoopSession::CoopBookChapter::TurnBar))
		(void)ReadCoopTurnProgress(page->bytes, output.progress);
	output.paused = CoopClientGamePaused();
	// Stock shuts the panel's buttons off under these two (DisableTacticalTeamPanelButtons).
	output.covered = CoopClientOverheadMapOpen() || PickupMenu.isOpen();
	return true;
}

bool CaptureFullEngineCoopClientPresentationInventoryControls(
	FullEngineCoopClientPresentationInventoryControls& output) noexcept
{
	FullEngineCoopClientPresentationInventoryControls candidate;
	FullEngineCoopClientPresentationView presentation;
	if (!GetFullEngineCoopClientRuntime().presentationView(presentation)) return false;
	const auto view = ControllerView(presentation);
	Controller.synchronize(view);
	if (Controller.inventoryShown() && view.inventoryFor(Controller.selectedActor()) &&
		Controller.activeModalWorldMatches(presentation.state.worldGeneration))
	{
		candidate.open = true;
		candidate.actor = Controller.inventoryDisplayActor();
		candidate.worldGeneration = presentation.state.worldGeneration;
		candidate.selectedSourceSlot = Controller.inventorySourceSlot();
		candidate.heldCount = Controller.inventoryHeldCount();
		candidate.inspectedSlot = Controller.inventoryInspectedSlot();
		candidate.actionsEnabled = Controller.actionsEnabled(view);
		candidate.pickupOpen = Controller.pickingUpInventory();
		candidate.groundItem = Controller.inventoryGroundItem();
		candidate.talkCursor = TalkCursorUp();
		if (candidate.pickupOpen) candidate.actionsEnabled = Controller.inventoryPickupActionsEnabled(view);
		if (Controller.transferringInventory())
		{
			candidate.transferSource = Controller.selectedActor();
			const auto* inventory = view.inventoryFor(candidate.transferSource);
			const auto& item = inventory->slots[Controller.inventorySourceSlot()];
			candidate.transferItem = item.item;
			candidate.transferCount = Controller.inventoryHeldCount();
			candidate.heldCount = 0;
			candidate.selectedSourceSlot = FullEngineCoopClientInventoryNoSlot;
			candidate.inspectedSlot = FullEngineCoopClientInventoryNoSlot;
		}
	}
	output = candidate;
	return true;
}

FullEngineCoopClientItemListControls CaptureFullEngineCoopClientItemListControls() noexcept
{
	FullEngineCoopClientItemListControls controls;
	const auto& drawn = GetFullEngineCoopClientItemListsDrawn();
	if (drawn.menu && PickupMenu.isOpen())
	{
		const auto& place = drawn.menuLayout;
		controls.pile = static_cast<std::uint32_t>(PickupMenu.size());
		for (std::size_t line = 0; line < controls.lines.size(); ++line)
			if (const auto* const listed = PickupMenu.line(line))
				controls.lines[line] = {listed->item, listed->count, PickupMenu.chosen(line),
					{place.left + place.width / 2, place.top + place.PictureY + static_cast<std::int32_t>(line) * place.LineHeight +
						place.LineHeight / 2}};
		for (std::size_t index = 0; index < controls.buttons.size(); ++index)
		{
			const auto at = place.button(static_cast<FullEngineCoopClientPickupButton>(index));
			controls.buttons[index] = {at.x + place.frames.buttons[index].x / 2, at.y + place.frames.buttons[index].y / 2};
		}
	}
	return controls;
}

bool CaptureFullEngineCoopClientPresentationDoorMenu(FullEngineCoopClientDoorMenuView& output) noexcept
{
	output = CurrentDoorMenu();
	return true;
}

bool CaptureFullEngineCoopClientPresentationControlFeedback(
	std::uint64_t worldGeneration,
	const TacticalEntityId* assignedActors,
	std::size_t assignedActorCount,
	FullEngineCoopClientPresentationControlFeedbackInput& output) noexcept
{
	FullEngineCoopClientPresentationControlFeedbackInput candidate;
	if (worldGeneration == 0 ||
		assignedActorCount > candidate.assignedActors.size() ||
		(assignedActorCount != 0 && assignedActors == nullptr) ||
		!Controller.activeModalWorldMatches(worldGeneration))
		return false;
	candidate.currentWorldGeneration = worldGeneration;
	for (std::size_t index = 0; index < assignedActorCount; ++index)
		candidate.assignedActors[index] = assignedActors[index];
	candidate.assignedActorCount = assignedActorCount;
	candidate.selectedActor = Controller.selectedActor();

	const unsigned activeModes =
		(Controller.enteringDestination() ? 1u : 0u) +
		(Controller.targetingAttack() ? 1u : 0u) +
		(Controller.selectingDoor() ? 1u : 0u);
	if (activeModes > 1) return false;
	if (Controller.enteringDestination())
	{
		candidate.mode =
			FullEngineCoopClientPresentationControlMode::Destination;
		const char* const source = Controller.destinationText();
		std::size_t length = 0;
		while (length < candidate.destination.size() &&
			source[length] != '\0')
		{
			candidate.destination[length] = source[length];
			++length;
		}
		if (length >= candidate.destination.size()) return false;
		candidate.destinationLength = static_cast<std::uint8_t>(length);
		candidate.reverse = Controller.reverse();
	}
	else if (Controller.targetingAttack())
	{
		candidate.mode = FullEngineCoopClientPresentationControlMode::Attack;
		candidate.attackTarget = Controller.attackTarget();
		candidate.attackAimTime = Controller.attackAimTime();
		candidate.attackTileGrid = Controller.attackTileSelected() ? Controller.attackTileGrid() : -1;
		// Numbers for the shown aim only: those of a starting shot come with its aim.
		FullEngineCoopClientPresentationView shown;
		if (!GetFullEngineCoopClientRuntime().presentationView(shown) || !StartingAimOpen(shown))
			candidate.shotPreview = CurrentShotPreview();
	}
	else if (Controller.selectingDoor())
	{
		candidate.mode = FullEngineCoopClientPresentationControlMode::Door;
		candidate.doorBaseGrid = Controller.selectedDoorBaseGrid();
		candidate.doorStructureId = Controller.selectedDoorStructureId();
		candidate.doorOpen = Controller.selectedDoorOpen();
	}
	else if (Controller.throwTargeting())
		candidate.mode = FullEngineCoopClientPresentationControlMode::Throw;
	else if (Controller.aidTargeting())
		candidate.mode = FullEngineCoopClientPresentationControlMode::Aid;
	else if (Controller.useTargeting())
		candidate.mode = FullEngineCoopClientPresentationControlMode::Use;
	else
		candidate.movePreview = CurrentMovePreview();
	output = candidate;
	return true;
}

bool CaptureFullEngineCoopClientPresentationLocalFailure(
	std::uint64_t& worldGeneration,
	FullEngineCoopClientPresentationLocalFailure& failure) noexcept
{
	if (!HaveSendResult || LastSendWorldGeneration == 0) return false;
	const FullEngineCoopClientPresentationLocalFailure candidate =
		LocalFailureFor(LastSendResult);
	if (candidate == FullEngineCoopClientPresentationLocalFailure::None)
		return false;
	worldGeneration = LastSendWorldGeneration;
	failure = candidate;
	return true;
}

std::uint32_t GetFullEngineCoopClientHeldControl() noexcept
{
	using Hit = FullEngineCoopClientMapPanelHit;
	// The clock and the speed text are no buttons: stock presses them in silence.
	const bool panel = MapPanelPressed != Hit::None && MapPanelPressed != Hit::Clock && MapPanelPressed != Hit::Speed;
	const std::int32_t buttons[] = {
		panel ? static_cast<std::int32_t>(MapPanelPressed) : -1,
		MapBattlePressed < FullEngineCoopClientMapBattle::Buttons ? static_cast<std::int32_t>(MapBattlePressed) : -1,
		CoopClientItemBoxPressed(), TalkPanelDonePressed ? 0 : -1,
		MapTeamPressed, MapContractPressed, MapAssignPressed, MapReinforcementPressed, MapCoordinationPressed,
		MapNoticePressed, MapTimeLeadPressed, MapTravelRefusalPressed, TacticalBoxPressed, CampaignBoxPressed};
	for (std::size_t box = 0; box < std::size(buttons); ++box)
		if (buttons[box] >= 0) return static_cast<std::uint32_t>(box * 256 + static_cast<std::size_t>(buttons[box]) + 1);
	return 0;
}
