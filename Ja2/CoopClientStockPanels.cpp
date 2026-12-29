#include "CoopClientStockPanels.h"

#include "CoopClientBook.h"
#include "CoopClientItemBox.h"
#include "CoopClientMercRecords.h"
#include "CoopClientOverheadMap.h"

#include "Animation Data.h"
#include "Assignments.h"
#include "Button System.h"
#include "Cursors.h"
#include "faces.h"
#include "FileMan.h"
#include "Game Clock.h"
#include "GameSettings.h"
#include "Handle UI.h"
#include "input.h"
#include "Interface Items.h"
#include "Interface Panels.h"
#include "Interface.h"
#include "local.h"
#include "mapscreen.h"
#include "mousesystem.h"
#include "Overhead.h"
#include "Radar Screen.h"
#include "Render Dirty.h"
#include "renderworld.h"
#include "Soldier macros.h"
#include "Soldier Profile.h"
#include "SoldierRepository.h"
#include "Sys Globals.h"
#include "sysutil.h"
#include "TacticalActor.h"
#include "TacticalActorAnimationState.h"
#include "TacticalActorEmploymentTypes.h"
#include "TacticalActorStateFlags.h"
#include "TacticalEntityHost.h"
#include "TacticalInventoryUiHost.h"
#include "TacticalInventoryUiLegacy.h"
#include "TacticalWorldAdapter.h"
#include "TeamTurns.h"
#include "TextCatalog.h"
#include "Timer Control.h"
#include "Vehicles.h"
#include "vsurface.h"

#include <Multiplayer/CoopTurnProgress.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cwchar>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

// Stock keeps these to its own files.
extern BOOLEAN gfRenderFullThisFrame;
extern BOOLEAN gfTopMessageDirty;
extern INT32 iSMPanelButtons[NUM_SM_BUTTONS];
extern INT32 iTEAMPanelButtons[NUM_TEAM_BUTTONS];
extern INT32 giSMStealthButton;
extern MOUSE_REGION gSM_SELMERCPanelRegion;
extern MOUSE_REGION gSM_SELMERCEnemyIndicatorRegion;
extern MOUSE_REGION gTEAM_EnemyIndicator[];
extern MOUSE_REGION gTEAM_FaceRegions[];
extern MOUSE_REGION gTEAM_BarsRegions[];
extern MOUSE_REGION gTEAM_LeftBarsRegions[];
extern MOUSE_REGION gTEAM_FirstHandInv[];
extern MOUSE_REGION gTEAM_SecondHandInv[];
extern BOOLEAN gfDisableTacticalPanelButtons;
extern BOOLEAN gfSMDisableForItems;
extern INT32 iLastHandPos;
extern void UpdateEnemyUIBar( );
extern BOOLEAN InternalHandleCompatibleAmmoUI( TacticalActor *pSoldier, OBJECTTYPE *pTestObject, BOOLEAN fOn );

namespace
{
using CoopSession::CoopMercSheet;

// Stock's skull takes two seconds; a merc whose skull hangs is gone all the same.
constexpr UINT32 SkullMs = 5000;

enum class Panel : std::uint8_t { None, Team, Merc };

struct Dying
{
	TacticalEntityId merc{};
	UINT32 since = 0;
};

struct Host
{
	bool bound = false;
	bool shown = false;
	// A picture is missing here: no panel, for good.
	bool broken = false;
	// A merc's panel was asked for, and stock has none.
	bool missing = false;
	bool dirty = true;
	bool laidOut = false;
	Panel panel = Panel::None;
	CoopClientPanelPicture picture;
	std::uint16_t heldSlot = 65535;
	TacticalEntityId holder{};
	std::uint8_t heldCount = 0, heldObject = 255;
	bool outOfReach = false;
	std::vector<CoopClientPanelMember> team;
	std::vector<TacticalEntityId> vehicles;
	std::vector<TacticalEntityId> faces;
	TacticalEntityId underMouse{};
	// The places this player gave to mercs, and the squads of the list in the radar's place.
	std::vector<std::pair<TacticalEntityId, std::int32_t>> places;
	std::vector<std::int16_t> squads;
	bool squadList = false;
	bool covered = false, paused = false;
	std::vector<Dying> dying;
	std::vector<TacticalEntityId> dead;
	TacticalEntityId merc{};
	std::uint64_t world = 0, revision = 0;
	std::uint64_t rules = 0;
	// The stealth button shows the stance, too: stock makes it anew when that changes.
	std::uint32_t stance = 0;
	CoopClientTurnBar bar = CoopClientTurnBar::None;
	std::uint8_t barTeam = 0;
	CoopSession::CoopTurnProgress progress;
	bool leftDown = false, rightDown = false;
	std::vector<CoopClientPanelPress> presses;
	UINT32 clock = 0;
	UINT32 frame = 0;
	// What is put back at the end.
	TacticalWorldSession::Snapshot session;
	UINT16 outOfTurn = 0;
	bool realTime = false;
	UI_MODE mode = MOVE_MODE;
	INT16 windowEnd = 0;
	BOOLEAN buttonsOff = FALSE;
};

Host& Panels()
{
	static Host* const host = new Host;
	return *host;
}

TacticalActor* SoldierOf(TacticalEntityId merc) noexcept
{
	auto& repository = GetJa2SoldierRepository();
	if (!merc.valid() || merc.slot >= repository.capacity()) return nullptr;
	TacticalActor* const soldier = repository.resolve(merc.slot);
	return soldier && soldier->roster().active() && soldier->identity().incarnation() == merc.incarnation ? soldier : nullptr;
}

void Pressed(TacticalPanelAction action, TacticalActor* soldier)
{
	Panels().presses.push_back({action, soldier ? TacticalEntityId{static_cast<std::uint16_t>(soldier->identity().id()),
		soldier->identity().incarnation()} : TacticalEntityId{}});
}

BOOLEAN Says(TacticalPanelFact fact, const TacticalActor& soldier)
{
	const CoopMercSheet* const sheet = CoopClientMercSheet({static_cast<std::uint16_t>(soldier.identity().id()),
		soldier.identity().incarnation()});
	if (!sheet) return FALSE;
	switch (fact)
	{
		case TacticalPanelFact::CanClimb: return (sheet->can & CoopMercSheet::Climb) != 0;
		case TacticalPanelFact::CanGoLower: return (sheet->can & CoopMercSheet::LowerStance) != 0;
		case TacticalPanelFact::LeftPack: return sheet->packLeft;
	}
	return FALSE;
}

// The vehicle here that the merc of this sheet sits in, or nobody.
TacticalEntityId VehicleOf(const Host& host, const CoopMercSheet* rider) noexcept
{
	if (rider && rider->vehicle >= 0 && (rider->status & (SOLDIER_DRIVER | SOLDIER_PASSENGER)))
		for (const TacticalEntityId vehicle : host.vehicles)
			if (const CoopMercSheet* const sheet = CoopClientMercSheet(vehicle); sheet && sheet->vehicle == rider->vehicle) return vehicle;
	return {};
}

const CHAR16* Seat(const TacticalActor& soldier)
{
	const CoopMercSheet* const sheet = CoopClientMercSheet({static_cast<std::uint16_t>(soldier.identity().id()),
		soldier.identity().incarnation()});
	if (!VehicleOf(Panels(), sheet).valid() || sheet->vehicleType >= std::size(gNewVehicle)) return nullptr;
	const auto& seats = gNewVehicle[sheet->vehicleType].VehicleSeats;
	return sheet->seat >= 0 && sheet->seat < static_cast<int>(std::size(seats)) && seats[sheet->seat].zSeatName[0]
		? seats[sheet->seat].zSeatName : nullptr;
}

const TacticalPanelHost StockHost{Pressed, Says, Seat};

bool Exists(const char* file)
{
	SGPFILENAME name{};
	std::snprintf(name, sizeof(name), "%s", file);
	return GraphicFileExists(name) != FALSE;
}

// Stock's panels ask for no permission: a picture that is missing would leave them half made.
bool PicturesExist()
{
	const bool lowest = iResolution < _800x600, middle = !lowest && iResolution < _1024x768;
	const char* const merc = lowest ? "INTERFACE\\inventory_bottom_panel.STI" :
		middle ? "INTERFACE\\inventory_bottom_panel_800x600.STI" : "INTERFACE\\inventory_bottom_panel_1024x768.STI";
	const int places = gGameOptions.ubSquadSize;
	const char* const team = lowest ? "INTERFACE\\bottom_bar.sti" :
		iResolution < _1280x720 ? (places > 6 ? "INTERFACE\\bottom_bar_8_800x600.sti" : "INTERFACE\\bottom_bar_800x600.sti") :
		places > 8 ? "INTERFACE\\bottom_bar_10_1024x768.sti" :
		places > 6 ? "INTERFACE\\bottom_bar_8_1024x768.sti" : "INTERFACE\\bottom_bar_1024x768.sti";
	for (const char* const file : {merc, team, "INTERFACE\\inventory_gold_front.sti", "INTERFACE\\inv_frn.sti",
		"INTERFACE\\secondary_gun_hidden.sti", "INTERFACE\\Bars.sti", "INTERFACE\\inventory_buttons.sti",
		"INTERFACE\\gold_front.sti", "INTERFACE\\bottom_bar_buttons.sti", "INTERFACE\\inventory_figure_large_male.sti",
		"INTERFACE\\inventory_normal_male.sti",
		"INTERFACE\\invadd-ons.sti", "INTERFACE\\inventory_buttons_2.sti"})
		if (!Exists(file)) return false;
	// The bar at the top of the screen (Interface.cpp, CreateTopMessage).
	const bool thin = gGameExternalOptions.fSmallSizeProgressBar != FALSE;
	const std::string size = lowest ? (thin ? "_Thin" : "") : middle ? (thin ? "_800x600Thin" : "_800x600") :
		thin ? "_1024x768Thin" : "_1024x768";
	for (const char* const file : {"rect", "timebargreen", "timebaryellow"})
		if (!Exists(("INTERFACE\\" + (file + size) + ".sti").c_str())) return false;
	return !UsingNewInventorySystem() || Exists("INTERFACE\\backpack_buttons.sti");
}

// Eight and ten faces need stock's wider screens, ten also fit on 1024x768 (Ja2/local.h, SaveLoadGame.cpp);
// stock's own option is turned down on the smaller ones too.
void FitSquadToScreen() noexcept
{
	if (gGameOptions.ubSquadSize > 8 && iResolution < _1280x720) gGameOptions.ubSquadSize = 8;
	if (gGameOptions.ubSquadSize > 6 && iResolution < _800x600) gGameOptions.ubSquadSize = 6;
}

// Where everything is depends on the inventory and on the size of a squad (as after stock's
// loading of a game, SaveLoadGame.cpp).
void LayOut()
{
	FitSquadToScreen();
	initMapViewAndBorderCoordinates();
	if (UsingNewInventorySystem())
	{
		InitInventoryNew();
		InitNewInventorySystem();
		InitializeSMPanelCoordsNew();
		InitializeInvPanelCoordsNew();
	}
	else
	{
		InitInventoryOld();
		InitOldInventorySystem();
		InitializeSMPanelCoordsOld();
		InitializeInvPanelCoordsOld();
	}
	InitializeTEAMPanelCoords();
}

bool TakeRules(Host& host)
{
	const std::uint64_t changes = CoopClientBookChanges(CoopSession::CoopBookChapter::CampaignRules);
	if (changes == host.rules) return false;
	host.rules = changes;
	const CoopSession::CoopBookPage* const page = CoopClientBookPage(CoopSession::CoopBookChapter::CampaignRules);
	CoopSession::CoopCampaignRules rules;
	return page && ReadCoopCampaignRules(page->bytes, rules) && ApplyCoopCampaignRules(rules);
}

// The panel's regions must not take part in the choice of the cursor: the client makes that
// one itself, every frame. Stock's region under all others belongs to the whole program.
class QuietCursors
{
public:
	QuietCursors() noexcept
	{
		// The radar's clicks and drags are the client's own.
		MSYS_DisableRegion(&gRadarRegion);
		for (MOUSE_REGION* region = get_first_entry_in_MSYS_RegList(); region; region = get_next_entry_in_MSYS_RegList(region))
			if (region->IDNumber == MSYS_ID_SYSTEM)
			{
				base_ = region;
				cursor_ = region->Cursor;
				region->Cursor = MSYS_NO_CURSOR;
			}
			else region->Cursor = MSYS_NO_CURSOR;
	}
	~QuietCursors()
	{
		if (base_) base_->Cursor = cursor_;
	}
	QuietCursors(const QuietCursors&) = delete;
	QuietCursors& operator=(const QuietCursors&) = delete;

private:
	MOUSE_REGION* base_ = nullptr;
	decltype(MOUSE_REGION::Cursor) cursor_ = 0;
};

bool Inside(const MOUSE_REGION& region, std::int32_t x, std::int32_t y) noexcept
{
	return x >= region.RegionTopLeftX && x <= region.RegionBottomRightX && y >= region.RegionTopLeftY &&
		y <= region.RegionBottomRightY;
}

bool OverButton(std::int32_t x, std::int32_t y) noexcept
{
	for (const GUI_BUTTON* const button : ButtonList)
		if (button && Inside(button->Area, x, y)) return true;
	return false;
}

bool OverSquadList(const Host& host, std::int32_t x, std::int32_t y) noexcept
{
	return host.squadList && x >= RADAR_WINDOW_TM_X && x < RADAR_WINDOW_TM_X + RADAR_WINDOW_WIDTH &&
		y >= RADAR_WINDOW_TM_Y && y < SCREEN_HEIGHT;
}

int SquadRowAt(const Host& host, std::int32_t x, std::int32_t y) noexcept
{
	return OverSquadList(host, x, y)
		? SquadListRowForStaticPresentation(static_cast<INT16>(host.squads.size()), static_cast<INT16>(x), static_cast<INT16>(y)) : -1;
}

// Who is shown when a squad is chosen by its row; one who can act, if there is any.
TacticalEntityId LeaderOf(const Host& host, std::int16_t squad)
{
	const TacticalEntityId ready = FirstCoopClientPanelMerc(host.team, squad);
	if (ready.valid()) return ready;
	for (const CoopClientPanelMember& member : host.team)
		if (member.own && member.alive && member.squad == squad) return member.merc;
	return {};
}

// Stock's callbacks take the merc of the panel for granted.
bool MouseWelcome(const Host& host) noexcept
{
	return host.shown && (host.panel == Panel::Team || (host.panel == Panel::Merc && GetSMCurrentMerc() != nullptr));
}

void Bind(Host& host)
{
	if (host.bound) return;
	host.bound = true;
	host.session = CaptureJa2TacticalWorld();
	host.outOfTurn = gubOutOfTurnPersons;
	host.realTime = (gTacticalStatus.uiFlags & REALTIME) != 0;
	host.mode = gCurrentUIMode;
	host.windowEnd = gsVIEWPORT_WINDOW_END_Y;
	host.buttonsOff = gfDisableTacticalPanelButtons;
	host.clock = GetJA2Clock();
	host.dirty = true;
	BindTacticalPanelHost(&StockHost);
}

void ShutPanel(Host& host)
{
	if (host.panel == Panel::None) return;
	// It asks for the soldier and the panel it lies on.
	CloseCoopClientItemBox();
	host.panel = Panel::None;
	host.merc = {};
	SetAllAutoFacesInactive();
	RemoveMouseRegionForPauseOfClock();
	ShutdownCurrentPanel();
	ClearSMCurrentMerc();
	SetRenderFlags(RENDER_FLAG_FULL);
}

void EndBar(Host& host)
{
	if (host.bar == CoopClientTurnBar::None) return;
	host.bar = CoopClientTurnBar::None;
	EndTopMessage();
}

void Unbind(Host& host)
{
	if (!host.bound) return;
	EndBar(host);
	ShutPanel(host);
	host.bound = false;
	host.shown = false;
	host.presses.clear();
	host.leftDown = host.rightDown = false;
	host.team.clear();
	host.vehicles.clear();
	host.faces.clear();
	host.dying.clear();
	host.dead.clear();
	host.squadList = false;
	host.squads.clear();
	host.world = host.revision = 0;
	host.picture = {};
	for (auto& place : gTeamPanel)
	{
		place.fOccupied = FALSE;
		place.ubID = NOBODY;
	}
	GetJa2TacticalEntityDirectory().reset();
	RestoreJa2TacticalWorldSession(host.session);
	gubOutOfTurnPersons = host.outOfTurn;
	if (host.realTime) gTacticalStatus.uiFlags |= REALTIME;
	gCurrentUIMode = host.mode;
	gsVIEWPORT_WINDOW_END_Y = host.windowEnd;
	gfDisableTacticalPanelButtons = host.buttonsOff;
	BindTacticalPanelHost(nullptr);
}

// The soldiers under the identities stock looks them up by. Nobody lives in this program
// but the ones of the server's picture.
void PutIntoDirectory(const TacticalWorldSnapshot& snapshot)
{
	auto& directory = GetJa2TacticalEntityDirectory();
	directory.reset();
	for (const TacticalActorSnapshot& actor : snapshot.actors())
		if (actor.id.slot < directory.maximumSlots() && SoldierOf(actor.id)) (void)directory.activate(actor.id);
}

bool Own(const CoopClientStockPanelsView& view, TacticalEntityId merc) noexcept
{
	for (std::size_t index = 0; index < view.ownCount; ++index)
		if (view.own[index] == merc) return true;
	return false;
}

// A merc who dies here gets stock's skull, and then the place in the panel is free.
bool Gone(Host& host, const TacticalActorSnapshot& actor, bool newWorld)
{
	if (actor.life > 0) return false;
	if (std::find(host.dead.begin(), host.dead.end(), actor.id) != host.dead.end()) return true;
	TacticalActor* const soldier = SoldierOf(actor.id);
	for (std::size_t index = 0; index < host.dying.size(); ++index)
	{
		if (host.dying[index].merc != actor.id) continue;
		const auto& skull = soldier->uiPresentation();
		if (GetJA2Clock() - host.dying[index].since < SkullMs &&
			(skull.deadMercUiPending() || skull.panelClosing() || skull.deadPanelShowing()))
			return false;
		host.dying.erase(host.dying.begin() + static_cast<std::ptrdiff_t>(index));
		host.dead.push_back(actor.id);
		return true;
	}
	// Dead when this player came in, or never in the panel: there is nothing to show.
	if (newWorld || std::find(host.faces.begin(), host.faces.end(), actor.id) == host.faces.end())
	{
		host.dead.push_back(actor.id);
		return true;
	}
	host.dying.push_back({actor.id, GetJA2Clock()});
	soldier->uiPresentation().deadMercUiPendingState() = TRUE;
	return false;
}

// Stock has a panel for a merc alone, and for a robot or somebody the squad escorts none.
bool Refused(const TacticalActor& soldier) noexcept
{
	return !IS_MERC_BODY_TYPE((&soldier)) || soldier.employment().mercenaryType() == MERC_TYPE__EPC;
}

std::vector<CoopClientPanelMember> TeamHere(Host& host, const CoopClientStockPanelsView& view, const CoopClientPanelTurn& turn,
	bool newWorld)
{
	std::vector<CoopClientPanelMember> team;
	host.vehicles.clear();
	for (const TacticalActorSnapshot& actor : view.snapshot->actors())
		if (actor.active && actor.inSector && actor.team == gbPlayerNum && actor.life > 0)
			if (const CoopMercSheet* const sheet = CoopClientMercSheet(actor.id); sheet && (sheet->status & SOLDIER_VEHICLE))
				host.vehicles.push_back(actor.id);
	for (const TacticalActorSnapshot& actor : view.snapshot->actors())
	{
		const TacticalActor* const soldier = SoldierOf(actor.id);
		if (!actor.active || !actor.inSector || actor.team != gbPlayerNum || !soldier) continue;
		if (Gone(host, actor, newWorld)) continue;
		// Stock draws no place without a face.
		if (GetCoopClientMercRecords().face(actor.id) < 0) continue;
		const CoopMercSheet* const sheet = CoopClientMercSheet(actor.id);
		// Whoever rides stands in the vehicle's squad (AddPassangersToTeamPanel).
		const TacticalEntityId vehicle = VehicleOf(host, sheet);
		const CoopMercSheet* const led = vehicle.valid() ? CoopClientMercSheet(vehicle) : sheet;
		const bool inSquad = led && led->assignment >= 0 && led->assignment < ON_DUTY;
		std::int16_t squad = static_cast<std::int16_t>(inSquad ? led->assignment : -1);
		// The server takes a dead merc out of the squad at once; the skull hangs in the old place.
		if (actor.life <= 0)
			for (const CoopClientPanelMember& before : host.team)
				if (before.merc == actor.id) squad = before.squad;
		CoopClientPanelMember member{actor.id, squad, Own(view, actor.id)};
		member.alive = actor.life > 0;
		// While this player has an interrupt, only whoever may act (stock's OK_INTERRUPT_MERC).
		member.ready = actor.life >= OKLIFE && !soldier->skillState().hasCooldown(SOLDIER_COOLDOWN_CRYO) &&
			(turn.bar != CoopClientTurnBar::Interrupt || actor.interruptActionEligible);
		member.regular = !Refused(*soldier);
		// Right after it, by their seats.
		if (vehicle.valid()) member.place = vehicle.slot + 1 + (std::max<std::int32_t>)(sheet->seat, 0);
		for (const auto& place : host.places)
			if (place.first == actor.id) member.place = place.second;
		team.push_back(member);
	}
	return team;
}

CoopClientPanelTurn PutTurn(const CoopClientStockPanelsView& view)
{
	bool ownMayAct = false;
	for (const TacticalActorSnapshot& actor : view.snapshot->actors())
		ownMayAct = ownMayAct || (actor.interruptActionEligible && Own(view, actor.id));
	const CoopClientPanelTurn turn = ReadCoopClientPanelTurn(view.snapshot->turn(), ownMayAct);
	SetJa2TacticalTurnBasedMode(turn.turnBased);
	SetJa2TacticalCombatMode(turn.inCombat);
	SetJa2TacticalCurrentTeam(turn.team);
	if (turn.turnBased) gTacticalStatus.uiFlags &= ~REALTIME;
	gubOutOfTurnPersons = turn.interrupted ? 1 : 0;
	for (const TacticalActorSnapshot& actor : view.snapshot->actors())
		if (actor.team == gbPlayerNum)
			if (TacticalActor* const soldier = SoldierOf(actor.id))
				soldier->turnState().moved() = turn.interrupted && !actor.interruptActionEligible ? TRUE : FALSE;
	return turn;
}

void PutClock(std::uint32_t worldSeconds)
{
	const auto day = i18n::GetCompiledTextPack().text(i18n::TextKey::GameClockDay);
	const std::uint32_t minutes = worldSeconds / 60, hour = minutes / 60 % 24, minute = minutes % 60;
	const std::wstring text = std::wstring(day.data(), day.size()) + L" " + std::to_wstring(minutes / 1440) +
		(hour < 10 ? L", 0" : L", ") + std::to_wstring(hour) + (minute < 10 ? L":0" : L":") + std::to_wstring(minute);
	std::size_t at = 0;
	for (; at + 1 < std::size(WORLDTIMESTR) && at < text.size(); ++at) WORLDTIMESTR[at] = static_cast<CHAR16>(text[at]);
	for (; at < std::size(WORLDTIMESTR); ++at) WORLDTIMESTR[at] = 0;
}

void PutMode(TacticalPanelAction cursor) noexcept
{
	gCurrentUIMode = cursor == TacticalPanelAction::HandCursor ? HANDCURSOR_MODE :
		cursor == TacticalPanelAction::Talk ? TALKCURSOR_MODE :
		cursor == TacticalPanelAction::Look ? LOOKCURSOR_MODE : MOVE_MODE;
}

// The soldiers' own clocks run in stock only for the ones on its list of the active.
void RunFaceClocks(Host& host)
{
	const UINT32 now = GetJA2Clock();
	const INT32 passed = static_cast<INT32>((std::min<UINT32>)(now - host.clock, 1000));
	host.clock = now;
	using Timer = SoldierTimingComponent::Timer;
	for (const TacticalEntityId merc : host.faces)
		if (TacticalActor* const soldier = SoldierOf(merc))
			for (const Timer timer : {Timer::PortraitFlash, Timer::PanelAnimation})
			{
				auto& left = soldier->timing().counter(timer);
				left = left > passed ? left - passed : 0;
			}
}

bool ShowPanel(Host& host, Panel panel, TacticalEntityId merc, bool layOut)
{
	if (host.panel != panel || layOut)
	{
		ShutPanel(host);
		if (layOut || !host.laidOut) LayOut();
		host.laidOut = true;
		if (!PicturesExist())
		{
			host.broken = true;
			std::fprintf(stderr, "[co-op client] a picture of stock's panels is missing: the battle has no panel\n");
			return false;
		}
		SetCurrentInterfacePanel(panel == Panel::Merc ? SM_PANEL : TEAM_PANEL);
		host.panel = panel;
		host.merc = {};
		host.stance = 0;
		host.dirty = true;
		host.leftDown = host.rightDown = false;
		ColorFillVideoSurfaceArea(guiSAVEBUFFER, 0, gsVIEWPORT_WINDOW_END_Y, SCREEN_WIDTH, SCREEN_HEIGHT, 0);
		SetRenderFlags(RENDER_FLAG_FULL);
	}
	if (panel == Panel::Merc && host.merc != merc)
	{
		CloseCoopClientItemBox();
		host.merc = merc;
		SetCurrentTacticalPanelCurrentMerc(SoldierID{merc.slot});
		host.dirty = true;
	}
	return true;
}

void ShowSquad(Host& host, const std::vector<TacticalEntityId>& faces)
{
	if (host.faces == faces) return;
	host.faces = faces;
	for (std::size_t place = 0; place < std::size(gTeamPanel); ++place)
	{
		gTeamPanel[place].fOccupied = place < faces.size() ? TRUE : FALSE;
		gTeamPanel[place].ubID = NOBODY;
		if (place < faces.size()) gTeamPanel[place].ubID = SoldierID{faces[place].slot};
	}
	SetAllAutoFacesInactive();
	host.dirty = true;
}

void ShowBar(Host& host, const CoopClientPanelTurn& turn, const CoopClientStockPanelsView& view)
{
	if (turn.bar == CoopClientTurnBar::Keep || (turn.bar == host.bar && turn.team == host.barTeam)) return;
	if (turn.bar == CoopClientTurnBar::None || !view.turnWords)
	{
		EndBar(host);
		return;
	}
	const wchar_t* const words = view.turnWords(turn.bar, turn.team);
	std::array<CHAR16, 96> text{};
	for (std::size_t at = 0; words && at + 1 < text.size() && words[at]; ++at) text[at] = static_cast<CHAR16>(words[at]);
	if (host.bar == CoopClientTurnBar::None) SetRenderFlags(RENDER_FLAG_FULL);
	host.bar = turn.bar;
	host.barTeam = turn.team;
	// The bar of the others stands still until the server tells how far they are.
	InitEnemyUIBar(1, 0);
	host.progress = {};
	// Nobody ends a co-op turn by the clock.
	const BOOLEAN limit = gGameOptions.fTurnTimeLimit;
	gGameOptions.fTurnTimeLimit = FALSE;
	AddTopMessage(turn.bar == CoopClientTurnBar::Players ? PLAYER_TURN_MESSAGE :
		turn.bar == CoopClientTurnBar::Interrupt ? PLAYER_INTERRUPT_MESSAGE :
		turn.bar == CoopClientTurnBar::TeamInterrupt ? MILITIA_INTERRUPT_MESSAGE : COMPUTER_TURN_MESSAGE, text.data());
	gGameOptions.fTurnTimeLimit = limit;
}

// Stock moves the bar on when the next of them begins, and lets it creep there by itself.
void MoveBar(Host& host, const CoopSession::CoopTurnProgress& progress)
{
	if (host.bar != CoopClientTurnBar::Others || !progress.valid() || progress == host.progress) return;
	host.progress = progress;
	const UINT16 done = progress.begun != 0 ? static_cast<UINT16>(progress.begun - 1) : UINT16{0};
	InitEnemyUIBar(static_cast<UINT16>(progress.all - done), done);
	if (progress.begun != 0) UpdateEnemyUIBar();
}

// Stock's word over the face (HandleMouseOverSoldierFaceForContMove).
void ShowGoesOn(TacticalEntityId before, TacticalEntityId now, const wchar_t* word) noexcept
{
	const auto faceOf = [](TacticalEntityId merc) -> FACETYPE* {
		TacticalActor* const soldier = SoldierOf(merc);
		const INT32 face = soldier ? soldier->renderBindings().faceIndex() : -1;
		return face >= 0 && face < NUM_FACE_SLOTS ? &gFacesData[face] : nullptr;
	};
	if (before != now)
		if (FACETYPE* const face = faceOf(before)) face->fDisplayTextOver = FACE_ERASE_TEXT_OVER;
	FACETYPE* const face = word ? faceOf(now) : nullptr;
	if (!face) return;
	std::size_t at = 0;
	for (; at + 1 < std::size(face->zDisplayText) && word[at]; ++at) face->zDisplayText[at] = word[at];
	face->zDisplayText[at] = 0;
	face->fDisplayTextOver = FACE_DRAW_TEXT_OVER;
}

void DrawBar()
{
	if (!gTacticalStatus.combatUI.fInTopMessage) return;
	const BOOLEAN limit = gGameOptions.fTurnTimeLimit;
	gGameOptions.fTurnTimeLimit = FALSE;
	HandleTopMessages();
	gGameOptions.fTurnTimeLimit = limit;
}

// Stock's own answer (CheckForDisabledForGiveItem), asked for this one moment.
bool OutOfReach(const Host& host)
{
	if (host.heldSlot == 65535 || !host.holder.valid() || host.holder == host.merc) return false;
	TacticalActor* const holder = SoldierOf(host.holder);
	if (!holder || host.heldSlot >= holder->inventory().size() || !SetItemPointerSoldier(host.holder)) return true;
	OBJECTTYPE* const pointer = gpItemPointer;
	const BOOLEAN disabled = gfSMDisableForItems;
	gpItemPointer = &holder->inventory()[host.heldSlot];
	CheckForDisabledForGiveItem();
	const bool tooDistant = gfSMDisableForItems != FALSE;
	gpItemPointer = pointer;
	gfSMDisableForItems = disabled;
	ClearItemPointerSoldier();
	return tooDistant;
}

// Stock's mouse, for the panel and for what lies over it. A click there may open or close a
// box, which waits until the mouse is through.
void RunMouse(std::uint16_t event, std::int32_t x, std::int32_t y)
{
	{
		const CoopClientItemBoxHands hands;
		MouseSystemHook(event, static_cast<UINT16>(x), static_cast<UINT16>(y), _LeftButtonDown, _RightButtonDown);
	}
	SettleCoopClientItemBox();
	if (CoopClientItemBoxChanged()) Panels().dirty = true;
}

// The box knows only what comes out of a pocket of the merc it lies over, or what a shop
// says is in hand.
CoopClientItemBoxHeld HeldBy(const Host& host, const CoopClientStockPanelsView& view) noexcept
{
	CoopClientItemBoxHeld held;
	if (view.heldElsewhere)
	{
		held.item = view.heldElsewhere;
		held.slot = view.heldElsewhereSlot;
		return held;
	}
	if (host.heldSlot >= NoItemBoxSlot || host.holder != host.merc) return held;
	held.slot = static_cast<std::uint8_t>(host.heldSlot);
	held.object = host.heldObject;
	held.count = host.heldCount;
	return held;
}

bool Prepare(Host& host, const CoopClientStockPanelsView& view)
{
	const bool rules = TakeRules(host);
	const bool records = SynchronizeCoopClientMercRecords();
	Bind(host);
	PumpJA2Clock();
	// The frames of another screen lay between: nothing of the panel is left.
	if (host.frame + 1 != guiGameCycleCounter) host.dirty = true;
	host.frame = guiGameCycleCounter;
	const bool newWorld = host.world != view.world;
	if (newWorld)
	{
		host.dying.clear();
		host.dead.clear();
	}
	const bool newSoldiers = newWorld || host.revision != view.revision;
	if (newSoldiers) PutIntoDirectory(*view.snapshot);
	host.world = view.world;
	host.revision = view.revision;

	const auto& sector = view.snapshot->sector();
	const auto& there = CaptureJa2TacticalWorld().sector;
	if (there.x != sector.x || there.y != sector.y || there.z != sector.z)
	{
		SetJa2TacticalWorldSector(sector.x, sector.y, sector.z);
		host.dirty = true;
	}
	const CoopClientPanelTurn turn = PutTurn(view);
	PutClock(view.worldSeconds);
	PutMode(view.cursor);

	host.team = TeamHere(host, view, turn, newWorld);
	const TacticalActor* const open = SoldierOf(view.merc);
	const bool merc = open && !Refused(*open) && open->renderBindings().faceIndex() >= 0 && ResolveJa2TacticalEntity(view.merc);
	host.missing = view.merc.valid() && !merc;
	if (!ShowPanel(host, merc ? Panel::Merc : Panel::Team, merc ? view.merc : TacticalEntityId{}, rules)) return false;
	ShowSquad(host, ChooseCoopClientPanelSquad(host.team, view.selected,
		(std::min<std::size_t>)(gGameOptions.ubSquadSize, std::size(gTeamPanel))).mercs);
	RunFaceClocks(host);
	DegradeNewlyAddedItems();
	host.squads = CoopClientPanelSquadsHere(host.team);
	if (merc || host.squads.empty() || CoopClientOverheadMapOpen()) host.squadList = false;
	host.covered = view.covered;
	host.paused = view.paused;
	host.underMouse = view.underMouse;

	if (merc)
	{
		const TacticalActorSnapshot* const actor = view.snapshot->find(view.merc);
		const std::uint32_t stance = 1u | (actor ? static_cast<std::uint32_t>(actor->stance) : 0u) << 1 |
			(open->movement().stealthMode() ? 1u << 10 : 0u) | (open->inventory().zipperFlag() ? 1u << 11 : 0u) |
			(open->inventory().dropPackFlag() ? 1u << 12 : 0u);
		if (stance != host.stance) gfUIStanceDifferent = TRUE;
		host.stance = stance;
	}
	host.heldSlot = merc ? view.heldSlot : 65535;
	host.holder = view.holder.valid() ? view.holder : view.merc;
	host.heldCount = view.heldCount;
	host.heldObject = view.heldObject;
	host.outOfReach = OutOfReach(host);
	CoopClientPanelPicture picture;
	picture.world = view.world;
	picture.selected = view.selected;
	picture.merc = merc ? view.merc : TacticalEntityId{};
	picture.turn = turn;
	for (const TacticalEntityId face : host.faces)
		if (const TacticalActorSnapshot* const actor = view.snapshot->find(face))
			picture.faces.push_back(ReadCoopClientPanelFace(*actor));
	// The points under a driver's wheel are the vehicle's.
	for (const TacticalEntityId vehicle : host.vehicles)
		if (const TacticalActorSnapshot* const actor = view.snapshot->find(vehicle))
			picture.faces.push_back(ReadCoopClientPanelFace(*actor));
	picture.heldSlot = host.heldSlot;
	if (host.heldSlot != 65535)
	{
		picture.holder = host.holder;
		picture.heldCount = host.heldCount;
		picture.heldObject = host.heldObject;
		picture.outOfReach = host.outOfReach;
	}
	picture.cursor = static_cast<std::uint8_t>(view.cursor);
	picture.level = static_cast<std::int8_t>(gsInterfaceLevel);
	picture.paused = host.paused;
	picture.covered = host.covered;
	picture.squadList = host.squadList;
	picture.goesOn = std::find(host.faces.begin(), host.faces.end(), view.goesOn) != host.faces.end() ? view.goesOn : TacticalEntityId{};
	ShowGoesOn(host.picture.goesOn, picture.goesOn, view.goesOnWord);
	if (records || picture != host.picture) host.dirty = true;
	host.picture = std::move(picture);
	FollowCoopClientItemBox(merc ? view.merc : TacticalEntityId{}, HeldBy(host, view));
	if (CoopClientItemBoxChanged()) host.dirty = true;
	ShowBar(host, turn, view);
	MoveBar(host, view.progress);

	host.shown = true;
	if (MouseWelcome(host))
	{
		const QuietCursors quiet;
		RunMouse(MOUSE_POS, gusMouseXPos, gusMouseYPos);
	}
	return true;
}

struct KeepHelpText
{
	KeepHelpText() noexcept { gfKeepSameFastHelpText = TRUE; }
	~KeepHelpText() { gfKeepSameFastHelpText = FALSE; }
	KeepHelpText(const KeepHelpText&) = delete;
	KeepHelpText& operator=(const KeepHelpText&) = delete;
};

// The item that hangs on the cursor is out of its slot, and is stock's item pointer, while
// stock draws the merc. Stock hatches the pockets it does not fit into, writes into the
// others how many go in, lights up what goes with it, and hatches everything when the merc
// is too far from who holds it.
class LiftedItem
{
public:
	LiftedItem(const Host& host, bool whole) : shown_(SoldierOf(host.merc)), slot_(host.heldSlot), marks_(whole)
	{
		TacticalActor* const holder = slot_ != 65535 ? SoldierOf(host.holder) : nullptr;
		if (!shown_ || !holder || slot_ >= holder->inventory().size() || !holder->inventory()[slot_].exists() ||
			!SetItemPointerSoldier(host.holder)) return;
		holder_ = holder;
		OBJECTTYPE& there = holder_->inventory()[slot_];
		const bool part = host.heldCount && host.heldCount < there.ubNumberOfObjects;
		// The copy first: a list that cannot grow must leave the slot as it is.
		if (part) rest_ = there;
		std::swap(whole_, there);
		if (part)
		{
			if (host.heldObject < rest_.ubNumberOfObjects)
				rest_.objectStack.splice(rest_.objectStack.begin(), rest_.objectStack,
					std::next(rest_.objectStack.begin(), host.heldObject));
			(void)rest_.MoveThisObjectTo(held_, host.heldCount, nullptr, STACK_SIZE_LIMIT, MAX_OBJECTS_PER_SLOT);
			std::swap(rest_, there);
		}
		pointer_ = gpItemPointer;
		last_ = iLastHandPos;
		disabled_ = gfSMDisableForItems;
		gpItemPointer = held_.exists() ? &held_ : &whole_;
		iLastHandPos = slot_;
		gfSMDisableForItems = host.outOfReach ? TRUE : FALSE;
		if (marks_ && !host.outOfReach) mark(true);
	}
	~LiftedItem()
	{
		if (!holder_) return;
		if (marks_) mark(false);
		gpItemPointer = pointer_;
		iLastHandPos = last_;
		gfSMDisableForItems = disabled_;
		ClearItemPointerSoldier();
		std::swap(whole_, holder_->inventory()[slot_]);
	}
	LiftedItem(const LiftedItem&) = delete;
	LiftedItem& operator=(const LiftedItem&) = delete;

private:
	void mark(bool on)
	{
		// Stock asks for a whole new panel with it; whoever draws knows that already.
		const auto dirty = fInterfacePanelDirty;
		ReevaluateItemHatches(shown_, on ? FALSE : TRUE);
		(void)InternalHandleCompatibleAmmoUI(shown_, gpItemPointer, on ? TRUE : FALSE);
		fInterfacePanelDirty = dirty;
	}

	TacticalActor* shown_;
	TacticalActor* holder_ = nullptr;
	std::uint16_t slot_;
	bool marks_;
	OBJECTTYPE whole_, rest_, held_;
	OBJECTTYPE* pointer_ = nullptr;
	INT32 last_ = -1;
	BOOLEAN disabled_ = FALSE;
};

void DrawMercPanel(const Host& host, bool whole)
{
	const LiftedItem lifted(host, whole);
	{
		const CoopClientItemBoxHands hands;
		RenderSMPanel(&fInterfacePanelDirty);
	}
	if (host.covered)
		for (const int button : {SM_DONE_BUTTON, OPTIONS_BUTTON, SM_MAP_SCREEN_BUTTON}) DisableButton(iSMPanelButtons[button]);
	// The other two stock asks about each time itself.
	else if (whole) EnableButton(iSMPanelButtons[OPTIONS_BUTTON]);
}

// Only while stock draws: what else asks for these must find them as they were.
class StockSwitches
{
public:
	explicit StockSwitches(const Host& host) noexcept : pause_(gfPauseDueToPlayerGamePause), radar_(fRenderRadarScreen)
	{
		gfPauseDueToPlayerGamePause = host.paused ? TRUE : FALSE;
		// Without the radar stock draws no clock: the squad list lies over it.
		fRenderRadarScreen = host.squadList ? FALSE : TRUE;
	}
	~StockSwitches()
	{
		gfPauseDueToPlayerGamePause = pause_;
		fRenderRadarScreen = radar_;
	}
	StockSwitches(const StockSwitches&) = delete;
	StockSwitches& operator=(const StockSwitches&) = delete;

private:
	BOOLEAN pause_, radar_;
};

// While stock draws the faces, the ones who ride have stock's marks for it and the vehicles
// their numbers: the wheel, the bars and the words beside a driver are asked of the vehicle.
// Without a vehicle here nobody rides, and stock shows the hands.
class SeatedRiders
{
public:
	explicit SeatedRiders(const Host& host)
	{
		constexpr UINT32 Rides = SOLDIER_DRIVER | SOLDIER_PASSENGER;
		kept_.reserve(host.faces.size() + host.vehicles.size());
		for (const TacticalEntityId vehicle : host.vehicles)
		{
			TacticalActor* const soldier = SoldierOf(vehicle);
			const CoopMercSheet* const sheet = CoopClientMercSheet(vehicle);
			if (!soldier || !sheet) continue;
			keep(*soldier);
			soldier->status().set(SOLDIER_VEHICLE);
			soldier->vehicleState().tacticalVehicleId() = static_cast<INT8>(sheet->vehicle);
		}
		for (const TacticalEntityId face : host.faces)
		{
			TacticalActor* const soldier = SoldierOf(face);
			const CoopMercSheet* const sheet = CoopClientMercSheet(face);
			if (!soldier || !sheet || (sheet->status & SOLDIER_VEHICLE)) continue;
			keep(*soldier);
			soldier->status().clear(Rides);
			if (!SoldierOf(VehicleOf(host, sheet))) continue;
			soldier->status().set(sheet->status & Rides);
			soldier->deployment().vehicleId() = sheet->vehicle;
		}
	}
	~SeatedRiders()
	{
		for (const Kept& one : kept_)
		{
			one.soldier->status().flags() = one.status;
			one.soldier->deployment().vehicleId() = one.rides;
			one.soldier->vehicleState().tacticalVehicleId() = one.own;
		}
	}
	SeatedRiders(const SeatedRiders&) = delete;
	SeatedRiders& operator=(const SeatedRiders&) = delete;

private:
	struct Kept { TacticalActor* soldier; UINT32 status; INT32 rides; INT8 own; };
	void keep(TacticalActor& soldier)
	{
		kept_.push_back({&soldier, soldier.status().flags(), soldier.deployment().vehicleId(), soldier.vehicleState().tacticalVehicleId()});
	}
	std::vector<Kept> kept_;
};

void DrawFaces(const Host& host)
{
	const BOOLEAN above = gfUIHandleSelectionAboveGuy;
	const SoldierID guy = gsSelectedGuy;
	gfUIHandleSelectionAboveGuy = host.underMouse.valid() ? TRUE : FALSE;
	gsSelectedGuy = host.underMouse.valid() ? SoldierID{host.underMouse.slot} : NOBODY;
	HandleAutoFaces();
	gfUIHandleSelectionAboveGuy = above;
	gsSelectedGuy = guy;
}

bool Draw(Host& host)
{
	const bool whole = host.dirty || gfRenderFullThisFrame;
	host.dirty = false;
	fInterfacePanelDirty = whole ? DIRTYLEVEL2 : DIRTYLEVEL0;
	if (whole) gfTopMessageDirty = TRUE;
	// The world is drawn anew with every word from the server, and the panel with it.
	const KeepHelpText keep;
	const SeatedRiders riders(host);
	DisableTacticalTeamPanelButtons(host.covered ? TRUE : FALSE);
	{
		const StockSwitches switches(host);
		if (host.panel == Panel::Merc)
		{
			DrawMercPanel(host, whole);
			if (!GetSMCurrentMerc()) return false;
		}
		else RenderTEAMPanel(fInterfacePanelDirty);
	}
	if (whole && host.squadList) (void)BlitSquadListPanel();
	DrawFaces(host);
	for (const TacticalEntityId merc : host.faces)
		if (TacticalActor* const soldier = SoldierOf(merc))
			if (soldier->renderBindings().faceIndex() >= 0) HandlePanelFaceAnimations(soldier);
	if (whole) MarkButtonsDirty();
	RenderButtons();
	DrawCoopClientItemBox(whole);
	fInterfacePanelDirty = DIRTYLEVEL0;
	DrawBar();
	// The client draws the radar itself, from its bitmap, on every frame, or the squad list.
	const bool merc = host.panel == Panel::Merc;
	if (!host.squadList)
		RestoreExternBackgroundRect(merc ? RADAR_WINDOW_SM_X : RADAR_WINDOW_TM_X, merc ? RADAR_WINDOW_SM_Y : RADAR_WINDOW_TM_Y,
			RADAR_WINDOW_WIDTH, RADAR_WINDOW_HEIGHT);
	// What a tooltip covers is put back from here on the next frame: as in stock, after
	// the panel (MainGameScreenHandle).
	if (whole) SaveBackgroundRects();
	return true;
}
}

void PrepareCoopClientStockPanels(const CoopClientStockPanelsView& view) noexcept
{
	Host& host = Panels();
	try
	{
		if (!host.broken && view.snapshot && Prepare(host, view)) return;
	}
	catch (...) {}
	CloseCoopClientStockPanels();
}

bool CoopClientStockPanelsStay() noexcept
{
	const Host& host = Panels();
	return host.shown && !host.dirty && !gfRenderFullThisFrame;
}

bool RenderCoopClientStockPanels() noexcept
{
	Host& host = Panels();
	if (!host.shown) return false;
	try
	{
		if (Draw(host)) return true;
	}
	catch (...) {}
	CloseCoopClientStockPanels();
	return false;
}

void RenderCoopClientStockPanelTips() noexcept
{
	if (!MouseWelcome(Panels())) return;
	try { RenderButtonsFastHelp(); }
	catch (...) {}
}

void CloseCoopClientStockPanels() noexcept
{
	try { Unbind(Panels()); }
	catch (...) {}
	Panels().shown = false;
}

void ReleaseCoopClientStockPanels() noexcept
{
	// On the map it stands without a panel, and its copies have packs of their own.
	CloseCoopClientItemBox();
	CloseCoopClientStockPanels();
	ForgetCoopClientMercRecords();
	Panels().rules = 0;
	Panels().laidOut = false;
}

void CoopClientStockPanelsDirty() noexcept { Panels().dirty = true; }
void CoopClientStockPanelsLayOutAgain() noexcept { Panels().laidOut = false; }

bool HandleCoopClientStockPanelsInput(const InputAtom& event, CoopClientPanelPress& press) noexcept
{
	press = {};
	Host& host = Panels();
	const bool left = event.usEvent == LEFT_BUTTON_DOWN || event.usEvent == LEFT_BUTTON_UP || event.usEvent == LEFT_BUTTON_REPEAT;
	const bool right = event.usEvent == RIGHT_BUTTON_DOWN || event.usEvent == RIGHT_BUTTON_UP || event.usEvent == RIGHT_BUTTON_REPEAT;
	if ((!left && !right) || !MouseWelcome(host)) return false;
	try
	{
		const auto x = _EvMouseX(&event), y = _EvMouseY(&event);
		const bool list = OverSquadList(host, x, y), over = list || OverButton(x, y) || CoopClientItemBoxTakes(x, y);
		bool& down = left ? host.leftDown : host.rightDown;
		host.presses.clear();
		{
			const QuietCursors quiet;
			RunMouse(event.usEvent, x, y);
		}
		if (event.usEvent == LEFT_BUTTON_DOWN || event.usEvent == RIGHT_BUTTON_DOWN)
		{
			down = over;
			return over;
		}
		if (event.usEvent != LEFT_BUTTON_UP && event.usEvent != RIGHT_BUTTON_UP) return over;
		const bool began = std::exchange(down, false);
		if (!host.presses.empty()) press = host.presses.front();
		else if (const int row = left && list && !host.covered ? SquadRowAt(host, x, y) : -1; row >= 0)
		{
			press.action = TacticalPanelAction::Squads;
			press.target = LeaderOf(host, host.squads[static_cast<std::size_t>(row)]);
			// Stock takes the list away with the choice.
			host.squadList = false;
			host.dirty = true;
			return true;
		}
		if (press.action == TacticalPanelAction::PreviousMerc || press.action == TacticalPanelAction::NextMerc)
			press.target = StepCoopClientPanelMerc(host.team, press.merc, press.action == TacticalPanelAction::NextMerc);
		// A click that began on a button and slid off it is no click on what is there now.
		return !host.presses.empty() || over || began;
	}
	catch (...) { return false; }
}

bool CoopClientStockPanelsShown() noexcept { return Panels().shown; }
bool CoopClientMercPanelShown() noexcept { return Panels().shown && Panels().panel == Panel::Merc; }

bool CoopClientMercPanelInReach() noexcept { return !Panels().outOfReach; }

bool CoopClientMercPanelRefused(TacticalEntityId merc) noexcept
{
	const TacticalActor* const soldier = SoldierOf(merc);
	return soldier && Refused(*soldier);
}

bool CoopClientMercPanelMissing() noexcept
{
	const Host& host = Panels();
	return host.broken || (host.shown && host.missing);
}

bool CoopClientStockPanelsAt(std::int32_t x, std::int32_t y) noexcept
{
	const Host& host = Panels();
	if (!host.shown || x < 0 || x >= SCREEN_WIDTH || y < gsVIEWPORT_WINDOW_END_Y || y >= SCREEN_HEIGHT) return false;
	if (host.squadList) return true;
	const bool merc = host.panel == Panel::Merc;
	const std::int32_t left = merc ? RADAR_WINDOW_SM_X : RADAR_WINDOW_TM_X, top = merc ? RADAR_WINDOW_SM_Y : RADAR_WINDOW_TM_Y;
	return x < left || x >= left + RADAR_WINDOW_WIDTH || y < top || y >= top + RADAR_WINDOW_HEIGHT;
}

TacticalEntityId CoopClientStockPanelMercAt(std::int32_t x, std::int32_t y, CoopClientPanelPart& part) noexcept
{
	const Host& host = Panels();
	part = CoopClientPanelPart::Face;
	if (!host.shown) return {};
	// Stock's number of enemies in the corner of a face; without one it is part of the face.
	const auto sees = [](TacticalEntityId merc) {
		const TacticalActor* const soldier = SoldierOf(merc);
		return soldier && soldier->awareness().opponentCount() > 0;
	};
	if (host.panel == Panel::Merc)
	{
		if (!Inside(gSM_SELMERCPanelRegion, x, y)) return {};
		if (Inside(gSM_SELMERCEnemyIndicatorRegion, x, y) && sees(host.merc)) part = CoopClientPanelPart::Enemies;
		return host.merc;
	}
	for (std::size_t place = 0; place < host.faces.size(); ++place)
	{
		if (Inside(gTEAM_FirstHandInv[place], x, y)) part = CoopClientPanelPart::FirstHand;
		else if (Inside(gTEAM_SecondHandInv[place], x, y)) part = CoopClientPanelPart::SecondHand;
		else if (!Inside(gTEAM_FaceRegions[place], x, y) && !Inside(gTEAM_BarsRegions[place], x, y) &&
			!Inside(gTEAM_LeftBarsRegions[place], x, y))
			continue;
		else if (Inside(gTEAM_EnemyIndicator[place], x, y) && sees(host.faces[place])) part = CoopClientPanelPart::Enemies;
		return host.faces[place];
	}
	return {};
}

bool CoopClientStockPanelMercPoint(TacticalEntityId merc, std::int32_t& x, std::int32_t& y) noexcept
{
	const Host& host = Panels();
	if (!host.shown || !merc.valid()) return false;
	const MOUSE_REGION* region = nullptr;
	if (host.panel == Panel::Merc)
	{
		if (host.merc == merc) region = &gSM_SELMERCPanelRegion;
	}
	else
		for (std::size_t place = 0; place < host.faces.size(); ++place)
			if (host.faces[place] == merc) region = &gTEAM_FaceRegions[place];
	if (!region) return false;
	x = (region->RegionTopLeftX + region->RegionBottomRightX) / 2;
	y = (region->RegionTopLeftY + region->RegionBottomRightY) / 2;
	return true;
}

bool CoopClientStockPanelButton(TacticalPanelAction action, CoopClientPanelButton& button) noexcept
{
	const Host& host = Panels();
	if (!host.shown) return false;
	INT32 number = -1;
	using Action = TacticalPanelAction;
	if (host.panel == Panel::Team)
		number = action == Action::EndTurn ? iTEAMPanelButtons[TEAM_DONE_BUTTON] :
			action == Action::Map ? iTEAMPanelButtons[TEAM_MAP_SCREEN_BUTTON] :
			action == Action::Squads ? iTEAMPanelButtons[CHANGE_SQUAD_BUTTON] : -1;
	else
		switch (action)
		{
			case Action::EndTurn: number = iSMPanelButtons[SM_DONE_BUTTON]; break;
			case Action::Map: number = iSMPanelButtons[SM_MAP_SCREEN_BUTTON]; break;
			case Action::Options: number = iSMPanelButtons[OPTIONS_BUTTON]; break;
			case Action::StanceUp: number = iSMPanelButtons[STANCEUP_BUTTON]; break;
			case Action::StanceDown: number = iSMPanelButtons[STANCEDOWN_BUTTON]; break;
			case Action::Climb: number = iSMPanelButtons[CLIMB_BUTTON]; break;
			case Action::Stealth: number = giSMStealthButton; break;
			case Action::FireMode: number = iSMPanelButtons[BURSTMODE_BUTTON]; break;
			case Action::Look: number = iSMPanelButtons[LOOK_BUTTON]; break;
			case Action::HandCursor: number = iSMPanelButtons[HANDCURSOR_BUTTON]; break;
			case Action::Talk: number = iSMPanelButtons[TALK_BUTTON]; break;
			case Action::Mute: number = iSMPanelButtons[MUTE_BUTTON]; break;
			case Action::ViewLevel: number = iSMPanelButtons[UPDOWN_BUTTON]; break;
			case Action::PreviousMerc: number = iSMPanelButtons[PREVMERC_BUTTON]; break;
			case Action::NextMerc: number = iSMPanelButtons[NEXTMERC_BUTTON]; break;
			default: break;
		}
	const GUI_BUTTON* const found = number >= 0 && static_cast<std::size_t>(number) < ButtonList.size() ? ButtonList[number] : nullptr;
	if (!found) return false;
	button = {found->Area.RegionTopLeftX, found->Area.RegionTopLeftY, found->Area.RegionBottomRightX,
		found->Area.RegionBottomRightY, (found->uiFlags & BUTTON_ENABLED) != 0};
	return true;
}

void ToggleCoopClientSquadList() noexcept
{
	Host& host = Panels();
	if (!host.shown || host.panel != Panel::Team || (!host.squadList && host.squads.empty())) return;
	host.squadList = !host.squadList;
	host.dirty = true;
}

void RenderCoopClientSquadList() noexcept
{
	const Host& host = Panels();
	if (!CoopClientSquadListShown() || host.squads.empty()) return;
	try
	{
		RenderSquadListForStaticPresentation(host.squads.data(), static_cast<INT16>(host.squads.size()),
			CoopClientStockPanelsSquadOf(host.picture.selected), static_cast<INT16>(SquadRowAt(host, gusMouseXPos, gusMouseYPos)));
	}
	catch (...) {}
}

bool CoopClientSquadListShown() noexcept { return Panels().shown && Panels().squadList; }

TacticalEntityId CoopClientStockPanelsNextSquad() noexcept
{
	const Host& host = Panels();
	try { return host.shown ? NextCoopClientPanelSquadMerc(host.team, host.picture.selected) : TacticalEntityId{}; }
	catch (...) { return {}; }
}

TacticalEntityId CoopClientStockPanelsStep(TacticalEntityId from, bool forward, bool nextSquad) noexcept
{
	const Host& host = Panels();
	if (!host.shown) return {};
	try
	{
		return forward ? NextCoopClientPanelMerc(host.team, from, nextSquad) : StepCoopClientPanelMerc(host.team, from, false);
	}
	catch (...) { return {}; }
}

TacticalEntityId CoopClientStockPanelsFace(std::size_t place) noexcept
{
	const Host& host = Panels();
	return host.shown && place < host.faces.size() ? host.faces[place] : TacticalEntityId{};
}

TacticalEntityId CoopClientStockPanelsSquadByKey(std::size_t key) noexcept
{
	const Host& host = Panels();
	try { return host.shown ? CoopClientPanelSquadByKey(host.team, key) : TacticalEntityId{}; }
	catch (...) { return {}; }
}

std::int16_t CoopClientStockPanelsSquadOf(TacticalEntityId merc) noexcept
{
	for (const CoopClientPanelMember& member : Panels().team)
		if (member.merc == merc) return member.squad;
	return -1;
}

void MoveCoopClientStockPanelsFace(TacticalEntityId merc, bool right) noexcept
{
	Host& host = Panels();
	// As in stock only in the team panel, and only with a neighbour who is alive.
	if (!host.shown || host.panel != Panel::Team) return;
	const auto at = std::find(host.faces.begin(), host.faces.end(), merc);
	if (at == host.faces.end() || (right ? at + 1 == host.faces.end() : at == host.faces.begin())) return;
	const TacticalEntityId other = right ? *(at + 1) : *(at - 1);
	const CoopClientPanelMember *one = nullptr, *two = nullptr;
	for (const CoopClientPanelMember& member : host.team)
	{
		if (member.merc == merc) one = &member;
		if (member.merc == other) two = &member;
	}
	if (!one || !two || !two->alive) return;
	try
	{
		const std::int32_t first = CoopClientPanelPlace(*one), second = CoopClientPanelPlace(*two);
		const auto put = [&](TacticalEntityId who, std::int32_t place) {
			for (auto& known : host.places)
				if (known.first == who) { known.second = place; return; }
			host.places.push_back({who, place});
		};
		put(merc, second);
		put(other, first);
	}
	catch (...) {}
}

void SortCoopClientStockPanelsFaces(std::int16_t squad) noexcept
{
	Host& host = Panels();
	host.places.erase(std::remove_if(host.places.begin(), host.places.end(),
		[&](const auto& place) { return CoopClientStockPanelsSquadOf(place.first) == squad; }), host.places.end());
}

CoopClientPanelTurn CoopClientStockPanelsTurn() noexcept { return Panels().picture.turn; }
