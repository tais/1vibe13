#include "DedicatedCoopSkills.h"

#include "DedicatedCoopSectorExit.h"
#include "DedicatedCoopTacticalHost.h"
#include "GameContext.h"

#include "Animation Control.h"
#include "Assignments.h"
#include "Dialogue Control.h"
#include "DisplayCover.h"
#include "Food.h"
#include "GameSettings.h"
#include "Handle Items.h"
#include "Handle UI.h"
#include "Interface.h"
#include "Interface Panels.h"
#include "Isometric Utils.h"
#include "Item Types.h"
#include "Items.h"
#include "Overhead.h"
#include "Points.h"
#include "Queen Command.h"
#include "Rotting Corpses.h"
#include "ScreenMessageObserver.h"
#include "Soldier Find.h"
#include "Soldier Profile Constants.h"
#include "Soldier macros.h"
#include "strategicmap.h"
#include "TacticalActor.h"
#include "TacticalActorAnimationTransitions.h"
#include "TacticalActorCovertOps.h"
#include "TacticalActorDragging.h"
#include "TacticalActorFieldOperations.h"
#include "TacticalActorRadio.h"
#include "TacticalActorSkills.h"
#include "TacticalActorStateFlags.h"
#include "TacticalActorTurncoats.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "Weapons.h"
#include "opplist.h"
#include "random.h"
#include "soldier profile type.h"
#include "worlddef.h"
#include "worldman.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace CoopSession;

// Stock's own, without a header.
BOOLEAN CanItemFitInRobot(TacticalActor* robot, OBJECTTYPE* object, INT8 position, BOOLEAN doingPlacement);

static_assert(static_cast<int>(CoopSkill::Artillery) == SKILLS_RADIO_ARTILLERY &&
	static_cast<int>(CoopSkill::Reinforcements) == SKILLS_RADIO_CALLREINFORCEMENTS &&
	static_cast<int>(CoopSkill::RadioTurncoats) == SKILLS_RADIO_LAST &&
	static_cast<int>(CoopSkill::Hide) == SKILLS_INTEL_FIRST && static_cast<int>(CoopSkill::GatherIntel) == SKILLS_INTEL_GATHERINTEL &&
	static_cast<int>(CoopSkill::Recruit) == SKILLS_CREATE_TURNCOAT &&
	static_cast<int>(CoopSkill::ActivateTurncoats) == SKILLS_INTEL_LAST &&
	static_cast<int>(CoopSkill::Disguise) == SKILLS_DISGUISE_FIRST &&
	static_cast<int>(CoopSkill::RemoveClothes) == SKILLS_DISGUISE_LAST &&
	static_cast<int>(CoopSkill::Spotter) == SKILLS_VARIOUS_FIRST && static_cast<int>(CoopSkill::Focus) == SKILLS_FOCUS &&
	static_cast<int>(CoopSkill::Drag) == SKILLS_DRAG && static_cast<int>(CoopSkill::FillCanteens) == SKILLS_FILL_CANTEENS &&
	static_cast<int>(CoopSkill::Count) == SKILLS_MAX, "the skills must keep stock's numbers");

namespace
{
using Clock = std::chrono::steady_clock;

// What one player has open: the menu they asked for and the display they switched on.
struct Desk
{
	std::uint64_t world = 0;
	std::uint32_t looks = 0;
	CoopSkillMenu menu; // number 0: none
	CoopDisplayPage display;
	bool displayChanged = false;
	Clock::time_point next{};
	// The two views of cover and the chances to hit take longer than one frame.
	std::vector<OVERLAY_TILE> cover;
	std::size_t covered = 0;
	bool covering = false;
};
std::map<PeerIdentity, Desk> desks;

// How far around the merc cover is worked out: what a screen shows, and what a frame of
// the server may spend on it. A shot goes in one direction only, and farther.
constexpr INT16 CoverRange = 24, ShotRange = 60;
static_assert(MaximumCoopDisplayAim == TacticalMaximumAimedFirearmAimTime, "a display aims as long as a shot can");
constexpr auto CoverSlice = std::chrono::milliseconds(3);
Clock::time_point coverUntil{};
BOOLEAN CoverGoesOn() { return Clock::now() < coverUntil; }

TacticalActor* InSector(const TacticalEntityId& id) noexcept
{
	TacticalActor* const actor = ResolveJa2TacticalEntity(id);
	return actor && actor->roster().active() && actor->roster().inSector() && actor->vitals().health() >= OKLIFE &&
		!TileIsOutOfBounds(actor->position().gridNo()) ? actor : nullptr;
}

// One of this player's mercs who takes an order now; else what the player hears. The
// moment and the merc are the ones every other tactical order asks for
// (DedicatedCoopTacticalHost): their turn, nothing under way, no question open to
// both players, and nobody who is on an assignment.
TacticalActor* Ready(const CoopBookView& view, const TacticalEntityId& id, CoopBookAnswer& answer)
{
	const DedicatedCoopTacticalJa2LiveState live(GetGameContext());
	DedicatedCoopTacticalTurnState turn;
	if (!view.tactical || !live.captureTurn(turn) || !turn.worldLoaded || turn.sharedDecisionPending ||
		turn.pendingCombatActions != 0 || turn.interruptPending ||
		(turn.turnBased && turn.inCombat && turn.currentTeam != turn.playerTeam))
	{
		answer = MakeCoopBookAnswer(CoopBookOutcome::NotNow);
		return nullptr;
	}
	TacticalActor* const merc = view.controls(id) ? InSector(id) : nullptr;
	DedicatedCoopTacticalActorState state;
	if (!merc || merc->collapseState().tactical() || !live.captureActor(id, state) || !state.exactIdentity || !state.controllable)
	{
		answer = MakeCoopBookAnswer(CoopBookOutcome::Refused);
		return nullptr;
	}
	if (turn.interruptPhase == TacticalInterruptPhase::Active && !state.interruptActionEligible)
	{
		answer = MakeCoopBookAnswer(CoopBookOutcome::NotNow);
		return nullptr;
	}
	return merc;
}

// As every other order wakes whoever sleeps (DedicatedCoopTacticalJa2LiveState::wakeForOrder).
void Wake(TacticalActor& merc)
{
	if (!merc.assignment().isAsleep()) return;
	const UINT16 animation = merc.animationPlayback().state();
	if (animation == SLEEPING || animation == GOTO_SLEEP)
		TacticalActorAnimationTransitions::changeState(merc, STANDING, 1, TRUE);
	WakeMercForOrders(merc);
}

// Stock's functions about the selected merc and the level in view, for one who is not
// selected on the server.
class SelectedMerc
{
public:
	SelectedMerc(TacticalActor& merc, std::uint8_t level) noexcept : before_(gusSelectedSoldier), level_(gsInterfaceLevel),
		event_(guiPendingOverrideEvent)
	{
		gusSelectedSoldier = merc.identity().id();
		gsInterfaceLevel = level;
	}
	~SelectedMerc()
	{
		gusSelectedSoldier = before_;
		gsInterfaceLevel = level_;
		guiPendingOverrideEvent = event_;
	}
	SelectedMerc(const SelectedMerc&) = delete;
	SelectedMerc& operator=(const SelectedMerc&) = delete;
private:
	SoldierID before_;
	INT16 level_;
	UINT32 event_;
};

CoopBookAnswer Refused(const wchar_t* text = nullptr) { return MakeCoopBookAnswer(CoopBookOutcome::Refused, text); }

// Listens to stock while it carries out one order. Its longer lines go to both players by
// themselves, but its short answers ("not enough action points") are a box on the screen
// of whoever clicked: here that is the player who gave the order.
class Heard
{
public:
	Heard() noexcept : lines_(GetScreenMessageCount())
	{
		text_.clear();
		SetScreenFeedbackObserver(&Take);
	}
	~Heard() { SetScreenFeedbackObserver(nullptr); }
	Heard(const Heard&) = delete;
	Heard& operator=(const Heard&) = delete;
	// What came of the order. Only where stock said nothing at all are the words ours.
	CoopBookAnswer answer(bool worked, const wchar_t* silent = nullptr) const
	{
		const CoopBookOutcome outcome = worked ? CoopBookOutcome::Applied : CoopBookOutcome::Refused;
		if (!text_.empty()) return MakeCoopBookAnswer(outcome, text_.c_str());
		if (GetScreenMessageCount() != lines_) return MakeCoopBookAnswer(outcome, nullptr, CoopSkillSaidIt);
		return MakeCoopBookAnswer(outcome, worked ? nullptr : silent);
	}
private:
	static void Take(const CHAR16* text)
	{
		// The last one stands, as the newer box takes the place of the older.
		try { text_ = text; }
		catch (...) {}
	}
	static std::wstring text_;
	UINT32 lines_;
};
std::wstring Heard::text_;

// Filling canteens looks at the screen, which a server has none of (SKILLS_FILL_CANTEENS).
bool MayFillCanteens() noexcept
{
	return !IsJa2TacticalCombatActive() && !gTacticalStatus.fEnemyInSector;
}

bool MayUse(TacticalActor& merc, CoopSkill skill, std::int32_t tile)
{
	// The radio's lines are asked without the tile, as in stock's menu.
	return skill == CoopSkill::FillCanteens ? MayFillCanteens() :
		TacticalActorSkills::canUse(merc, static_cast<std::int32_t>(skill), true, skill <= CoopSkill::RadioTurncoats ? NOWHERE : tile);
}

// The people stock's box to win somebody over opens for (HandleTurncoatAttempt).
TacticalActor* RecruitTarget(TacticalActor& merc, std::int32_t tile, std::uint8_t level)
{
	TacticalActor* const target = TileIsOutOfBounds(tile) ? nullptr : SimpleFindSoldier(tile, level);
	return target && target->roster().team() == ENEMY_TEAM && target->identity().profile() == NO_PROFILE &&
		!(target->featureFlags().secondaryFlags() & SOLDIER_TURNCOAT) && !gTacticalStatus.Team[ENEMY_TEAM].bAwareOfOpposition &&
		!TacticalActorCovertOps::recognizesCombatant(*target, merc.identity().id()) ? target : nullptr;
}

// The sectors beside the merc's, in stock's order.
template <class Take>
void EachNeighbour(const TacticalActor& merc, Take&& take)
{
	static constexpr int Steps[4][2] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}};
	for (const auto& step : Steps)
	{
		const int x = merc.deployment().sectorX() + step[0], y = merc.deployment().sectorY() + step[1];
		if (x >= 1 && x < MAP_WORLD_X - 1 && y >= 1 && y < MAP_WORLD_Y - 1) take(static_cast<std::uint8_t>(x), static_cast<std::uint8_t>(y));
	}
}
bool Neighbour(const TacticalActor& merc, std::uint8_t x, std::uint8_t y)
{
	return std::abs(merc.deployment().sectorX() - x) + std::abs(merc.deployment().sectorY() - y) == 1;
}

void ListDrags(TacticalActor& merc, std::vector<CoopSkillDrag>& drags)
{
	const auto full = [&] { return drags.size() >= MaximumCoopSkillDrags; };
	for (SoldierID id = gTacticalStatus.Team[OUR_TEAM].bFirstID; id <= gTacticalStatus.Team[CIV_TEAM].bLastID && !full(); ++id)
	{
		TacticalActor* const person = id == merc.identity().id() || !TacticalActorDragging::canDragPerson(merc, id)
			? nullptr : ResolveJa2TacticalEntity(GetJa2TacticalEntityId(id.i));
		if (!person) continue;
		CoopSkillDrag row;
		row.kind = CoopDragKind::Person;
		row.what = id.i;
		row.name = person->GetName();
		drags.push_back(std::move(row));
	}
	for (const INT16 corpseId : GetCorpseIDsNearGridNo(merc.position().gridNo(), merc.position().level(), 1))
	{
		const ROTTING_CORPSE* const corpse = corpseId < 0 || full() ? nullptr : GetRottingCorpse(corpseId);
		if (!corpse) continue;
		CoopSkillDrag row;
		row.kind = CoopDragKind::Corpse;
		row.what = corpseId;
		row.name = corpse->name;
		drags.push_back(std::move(row));
	}
	for (UINT8 direction = 0; direction < NUM_WORLD_DIRECTIONS && !full(); ++direction)
	{
		const INT32 tile = NewGridNo(merc.position().gridNo(), DirectionInc(direction));
		UINT32 type = 0;
		UINT16 structure = 0;
		UINT8 hitpoints = 0, decal = 0;
		int entry = -1;
		if (!TacticalActorDragging::canDragStructure(merc, tile) ||
			!IsDragStructurePresent(tile, merc.position().level(), type, structure, hitpoints, decal)) continue;
		GetDragStructureXmlEntry(type, structure, entry);
		if (entry < 0 || entry >= STRUCTURE_MOVEPOSSIBLE_MAX) continue;
		CoopSkillDrag row;
		row.kind = CoopDragKind::Structure;
		row.what = tile;
		row.direction = direction;
		row.structure = static_cast<std::uint16_t>(entry);
		drags.push_back(std::move(row));
	}
}

// The accepted order to go into hiding, until the frame loop takes it.
DedicatedCoopHiding Hiding;
bool HidingAccepted = false;

CoopSkillMenu MenuFor(TacticalActor& merc, const CoopSkillLook& look)
{
	SelectedMerc selected(merc, look.level);
	CoopSkillMenu menu;
	menu.look = look;
	static constexpr std::pair<CoopSkillList, UINT8> Lists[] = {{CoopSkillList::Radio, RADIO_OPERATOR_NT},
		{CoopSkillList::Spy, INTEL}, {CoopSkillList::Disguise, DISGUISE}, {CoopSkillList::Various, VARIOUSSKILLS},
		{CoopSkillList::Bandage, AUTOBANDAGESKILLS}};
	for (const auto& [list, trait] : Lists)
		if (HAS_SKILL_TRAIT(&merc, trait)) menu.lists |= static_cast<std::uint8_t>(1u << static_cast<unsigned>(list));
	for (std::uint8_t i = 0; i < static_cast<std::uint8_t>(CoopSkill::Count); ++i)
	{
		const auto skill = static_cast<CoopSkill>(i);
		if ((skill > CoopSkill::RadioTurncoats || menu.may(CoopSkillList::Radio)) && MayUse(merc, skill, look.tile))
			menu.skills |= CoopSkillBit(skill);
	}
	const INT8 level = merc.deployment().sectorZ();
	if (menu.may(CoopSkill::Artillery))
		EachNeighbour(merc, [&](std::uint8_t x, std::uint8_t y) {
			menu.artillery.push_back({x, y, TacticalActorRadio::isValidArtillerySector(x, y, level, MILITIA_TEAM),
				TacticalActorRadio::isValidArtillerySector(x, y, level, merc.roster().team())});
		});
	if (menu.may(CoopSkill::Reinforcements))
		EachNeighbour(merc, [&](std::uint8_t x, std::uint8_t y) {
			menu.reinforcements.push_back({x, y,
				CanRequestMilitiaReinforcements(merc.deployment().sectorX(), merc.deployment().sectorY(), x, y) != FALSE,
				static_cast<std::uint8_t>((std::min)(int(NumNonPlayerTeamMembersInSector(x, y, MILITIA_TEAM)), 255))});
		});
	if (menu.may(CoopSkill::Drag)) ListDrags(merc, menu.drags);
	if (menu.may(CoopSkill::Recruit))
		if (TacticalActor* const target = RecruitTarget(merc, look.tile, look.level))
			for (const TURNCOAT_APPROACH& approach : GetTurncoatApproaches(&merc, target->identity().id()))
				menu.approaches.push_back({static_cast<std::uint8_t>(approach.sKey),
					static_cast<std::uint16_t>((std::max)(INT32(0), (std::min)(approach.iPrice, INT32(0xFFFF)))),
					(std::min)(approach.ubChance, UINT8(100))});
	return menu;
}

CoopBookAnswer Use(TacticalActor& merc, const CoopSkillUse& use)
{
	const Heard heard;
	const std::int32_t tile = use.look.tile;
	const std::uint8_t level = use.look.level;
	const UINT32 skill = static_cast<UINT32>(use.skill);
	// Stock writes "cannot use this skill" itself, below.
	const bool may = MayUse(merc, use.skill, tile);
	bool result = false;
	switch (use.skill)
	{
		case CoopSkill::Artillery:
		{
			const UINT8 team = use.number ? UINT8(MILITIA_TEAM) : static_cast<UINT8>(merc.roster().team());
			if (!may || merc.deployment().sectorZ() != 0 || !Neighbour(merc, use.x, use.y) ||
				!TacticalActorRadio::isValidArtillerySector(use.x, use.y, 0, team)) return Refused();
			result = TacticalActorRadio::orderArtilleryStrike(merc, SECTOR(use.x, use.y), tile, team);
			break;
		}
		case CoopSkill::Reinforcements:
			if (!may || !Neighbour(merc, use.x, use.y) ||
				!CanRequestMilitiaReinforcements(merc.deployment().sectorX(), merc.deployment().sectorY(), use.x, use.y) ||
				use.number > NumNonPlayerTeamMembersInSector(use.x, use.y, MILITIA_TEAM)) return Refused();
			result = TacticalActorRadio::callReinforcements(merc, SECTOR(use.x, use.y), use.number);
			break;
		case CoopSkill::Hide:
		case CoopSkill::GatherIntel:
			// Stock takes the merc off the map and leaves the sector at once. Here nothing may be
			// half done when that happens.
			if (!may) break;
			if (DedicatedCoopSectorExitBusy() || HidingAccepted)
				return MakeCoopBookAnswer(CoopBookOutcome::NotNow, L"Somebody is on the way out of the sector already.");
			Hiding = {use.look.merc, use.skill};
			HidingAccepted = true;
			return MakeCoopBookAnswer(CoopBookOutcome::Applied);
		case CoopSkill::Recruit:
		{
			TacticalActor* const target = may ? RecruitTarget(merc, tile, level) : nullptr;
			if (!target) return Refused();
			const auto approaches = GetTurncoatApproaches(&merc, target->identity().id());
			if (std::none_of(approaches.begin(), approaches.end(),
				[&](const TURNCOAT_APPROACH& approach) { return approach.sKey == use.number; }))
				return MakeCoopBookAnswer(CoopBookOutcome::Stale);
			ResolveTurncoatAttempt(&merc, target, use.number);
			result = true;
			break;
		}
		case CoopSkill::Drag:
		{
			const bool person = use.drag == CoopDragKind::Person, corpse = use.drag == CoopDragKind::Corpse;
			if (person ? use.what >= NOBODY.i || !TacticalActorDragging::canDragPerson(merc, SoldierID(static_cast<UINT16>(use.what))) :
				corpse ? use.what > 0x7FFF || !TacticalActorDragging::canDragCorpse(merc, static_cast<std::uint16_t>(use.what)) :
				!TacticalActorDragging::canDragStructure(merc, use.what)) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
			result = TacticalActorSkills::use(merc, skill, person || corpse ? NOWHERE : use.what,
				static_cast<std::uint32_t>(person ? use.what : corpse ? use.what + NOBODY.i : 0));
			break;
		}
		case CoopSkill::FillCanteens:
			if (!may) return Refused();
			SectorFillCanteens();
			// Stock's own use of it always ends in "no", and the merc's words go by that.
			(void)AdditionalTacticalCharacterDialogue_CallsLua(&merc, ADE_SKILL_RESULT, skill, false);
			return heard.answer(true);
		default:
			// Stock looks for somebody on the ground only, where its skills look at the level in view.
			result = TacticalActorSkills::use(merc, skill, tile, WhoIsThere2(tile, level));
			// The same tile again ends the focus, and stock calls that no.
			if (may && use.skill == CoopSkill::Focus)
			{
				(void)AdditionalTacticalCharacterDialogue_CallsLua(&merc, ADE_SKILL_RESULT, skill, result);
				return heard.answer(true);
			}
			if (!may) return heard.answer(false);
			break;
	}
	if (!may && !result) return Refused();
	// The merc's own words about it, as after stock's menu.
	(void)AdditionalTacticalCharacterDialogue_CallsLua(&merc, ADE_SKILL_RESULT, skill, result);
	return heard.answer(result);
}

COVER_DRAW_MODE StockMode(CoopDisplay display) noexcept
{
	switch (display)
	{
		case CoopDisplay::EnemyView: return COVER_DRAW_ENEMY_VIEW;
		case CoopDisplay::MercView: return COVER_DRAW_MERC_VIEW;
		case CoopDisplay::Detector: return MINES_DRAW_DETECT_ENEMY;
		case CoopDisplay::Network: return MINES_DRAW_PLAYERTEAM_NETWORKS;
		case CoopDisplay::Colouring: return MINES_DRAW_NETWORKCOLOURING;
		case CoopDisplay::NetA: return MINES_DRAW_NET_A;
		case CoopDisplay::NetB: return MINES_DRAW_NET_B;
		case CoopDisplay::NetC: return MINES_DRAW_NET_C;
		case CoopDisplay::NetD: return MINES_DRAW_NET_D;
		case CoopDisplay::Tracker: return DRAW_MODE_TRACKER_SMELL;
		case CoopDisplay::Plan: return DRAW_MODE_FORTIFY;
		case CoopDisplay::Shots: return DRAW_MODE_WEAPONDATA;
		default: return DRAW_MODE_OFF;
	}
}

// Stock leaves out a tile with nothing to tell unless one beside it has (HasAdjTile).
void DropPlainCover(std::vector<OVERLAY_TILE>& tiles)
{
	const auto tells = [](const OVERLAY_TILE& tile) {
		return tile.bOverlayType != INVALID_COVER && tile.bOverlayType != MAX_COVER && tile.bOverlayType != NO_SEE;
	};
	std::set<std::pair<INT32, bool>> told;
	for (const OVERLAY_TILE& tile : tiles) if (tells(tile)) told.insert({tile.sGridNo, tile.fRoof != FALSE});
	tiles.erase(std::remove_if(tiles.begin(), tiles.end(), [&](const OVERLAY_TILE& tile) {
		if (tile.bOverlayType == INVALID_COVER) return true;
		if (tells(tile)) return false;
		for (INT32 row = -1; row <= 1; ++row)
			for (INT32 column = -1; column <= 1; ++column)
				if (told.count({tile.sGridNo + row * WORLD_COLS + column, tile.fRoof != FALSE})) return false;
		return true;
	}), tiles.end());
}

void PutOnPage(Desk& desk, const std::vector<OVERLAY_TILE>& tiles)
{
	std::vector<CoopDisplayTile> page;
	page.reserve(tiles.size());
	for (const OVERLAY_TILE& tile : tiles)
		page.push_back({tile.sGridNo, OverlayColour(tile.bOverlayType), tile.fRoof != FALSE});
	if (page == desk.display.tiles) return;
	desk.display.tiles = std::move(page);
	desk.displayChanged = true;
}

void ServeDisplay(const CoopBookView& view, Desk& desk)
{
	const CoopDisplay display = desk.display.shown.display;
	if (display == CoopDisplay::Off) return;
	const auto now = Clock::now();
	if (!desk.covering && now < desk.next) return;
	TacticalActor* const merc = view.controls(desk.display.shown.merc) ? InSector(desk.display.shown.merc) : nullptr;
	const COVER_DRAW_MODE mode = StockMode(display);
	std::vector<OVERLAY_TILE> tiles;
	// The game's settings can switch stock's displays off altogether (DisplayCover).
	const bool off = gGameExternalOptions.ubCoverDisplayUpdateWait == UINT16(-1);
	if (off) desk.covering = false;
	else if (merc && (mode == COVER_DRAW_ENEMY_VIEW || mode == COVER_DRAW_MERC_VIEW || mode == DRAW_MODE_WEAPONDATA))
	{
		const bool shots = mode == DRAW_MODE_WEAPONDATA;
		if (!desk.covering)
		{
			if (shots) CollectShotTiles(merc, ShotRange, desk.cover);
			else CollectCoverTiles(merc, CoverRange, desk.cover);
			desk.covered = 0;
			desk.covering = true;
		}
		coverUntil = now + CoverSlice;
		if (shots)
		{
			// Looking never moves the campaign's random numbers.
			const ScopedReconstructionRandom ownRandom;
			desk.covered = CalculateShotsAtTiles(merc, desk.display.shown.aim, desk.cover, desk.covered, &CoverGoesOn);
		}
		else desk.covered = CalculateCoverOfTiles(merc, mode, desk.cover, desk.covered, &CoverGoesOn);
		if (desk.covered < desk.cover.size()) return;
		tiles = std::move(desk.cover);
		desk.cover.clear();
		if (!shots) DropPlainCover(tiles);
		else
			tiles.erase(std::remove_if(tiles.begin(), tiles.end(),
				[](const OVERLAY_TILE& tile) { return tile.bOverlayType == INVALID_COVER; }), tiles.end());
	}
	else if (merc) CollectOverlayTiles(merc, mode, tiles);
	desk.covering = false;
	PutOnPage(desk, tiles);
	// Stock's own pace, but not faster than twice a second for two players.
	const std::uint32_t wait = gGameExternalOptions.ubCoverDisplayUpdateWait;
	desk.next = Clock::now() + std::chrono::milliseconds(off ? 500u : (std::max)(wait, 500u));
}

Desk& DeskOf(const CoopBookView& view)
{
	Desk& desk = desks[view.player];
	if (desk.world != view.worldGeneration)
	{
		const std::uint32_t looks = desk.looks;
		desk = {};
		desk.looks = looks;
		desk.world = view.worldGeneration;
	}
	return desk;
}

template <class Run>
CoopBookAnswer Guarded(Run&& run)
{
	try { return run(); }
	catch (...) { return MakeCoopBookAnswer(CoopBookOutcome::NotNow); }
}
}

void WriteDedicatedCoopSkills(const CoopBookView& view, CoopBookPublisher& book)
{
	try
	{
		const auto found = desks.find(view.player);
		if (found == desks.end()) return;
		Desk& desk = found->second;
		if (!view.tactical || !IsJa2TacticalWorldLoaded() || desk.world != view.worldGeneration)
		{
			// The numbers go on: an answer never finds the menu of another day.
			const std::uint32_t looks = desk.looks;
			desk = {};
			desk.looks = looks;
			book.truncate(CoopBookChapter::Skills, 0);
			return;
		}
		if (desk.menu.number)
		{
			CoopBookWriter page;
			WriteCoopSkillMenu(page, desk.menu);
			(void)book.write(CoopBookChapter::Skills, CoopSkillPage::Menu, page.bytes());
		}
		ServeDisplay(view, desk);
		if (!desk.displayChanged) return;
		desk.displayChanged = false;
		if (desk.display.shown.display == CoopDisplay::Off)
		{
			book.truncate(CoopBookChapter::Skills, CoopSkillPage::Display);
			return;
		}
		CoopBookWriter page;
		WriteCoopDisplayPage(page, desk.display);
		(void)book.write(CoopBookChapter::Skills, CoopSkillPage::Display, page.bytes());
	}
	catch (...) {}
}

CoopBookAnswer LookAtDedicatedCoopSkills(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded([&] {
		CoopSkillLook look;
		if (!ReadCoopSkillLook(order.bytes, look) || TileIsOutOfBounds(look.tile)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		CoopBookAnswer answer;
		TacticalActor* const merc = Ready(view, look.merc, answer);
		if (!merc) return answer;
		Desk& desk = DeskOf(view);
		CoopSkillMenu menu = MenuFor(*merc, look);
		menu.number = ++desk.looks;
		desk.menu = std::move(menu);
		return MakeCoopBookAnswer(CoopBookOutcome::Applied, nullptr, desk.looks);
	});
}

CoopBookAnswer UseDedicatedCoopSkill(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded([&] {
		CoopSkillUse use;
		if (!ReadCoopSkillUse(order.bytes, use) || TileIsOutOfBounds(use.look.tile)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		CoopBookAnswer answer;
		TacticalActor* const merc = Ready(view, use.look.merc, answer);
		if (!merc) return answer;
		// The frame loop looks for them only while the enemies hold the sector.
		if (view.securedSector && (use.skill == CoopSkill::Hide || use.skill == CoopSkill::GatherIntel))
			return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
		Wake(*merc);
		SelectedMerc selected(*merc, use.look.level);
		return Use(*merc, use);
	});
}

bool TakeDedicatedCoopHiding(DedicatedCoopHiding& hiding) noexcept
{
	if (!HidingAccepted) return false;
	HidingAccepted = false;
	hiding = Hiding;
	return true;
}

void DropDedicatedCoopHiding() noexcept { HidingAccepted = false; }
bool DedicatedCoopHidingAccepted() noexcept { return HidingAccepted; }

bool DedicatedCoopMayHide(const DedicatedCoopHiding& hiding) noexcept
{
	try
	{
		TacticalActor* const merc = InSector(hiding.merc);
		return merc && (hiding.skill == CoopSkill::Hide || hiding.skill == CoopSkill::GatherIntel) &&
			MayUse(*merc, hiding.skill, NOWHERE);
	}
	catch (...) { return false; }
}

bool HideDedicatedCoopMerc(const DedicatedCoopHiding& hiding) noexcept
{
	try
	{
		TacticalActor* const merc = InSector(hiding.merc);
		if (!merc || !TacticalActorSkills::use(*merc, static_cast<std::uint32_t>(hiding.skill), NOWHERE, NOBODY.i)) return false;
		// A sector left to the enemies is a battle lost to stock, which waits for its song to
		// end before it leaves the sector. This one is gone already.
		gpCustomizableTimerCallback = nullptr;
		return SPY_LOCATION(merc->assignment().current()) && !IsJa2TacticalWorldLoaded();
	}
	catch (...) { return false; }
}

CoopBookAnswer ShowDedicatedCoopDisplay(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded([&] {
		CoopDisplayOrder shown;
		if (!ReadCoopDisplayOrder(order.bytes, shown)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		if (!view.tactical || !IsJa2TacticalWorldLoaded()) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
		if (shown.display != CoopDisplay::Off && !view.controls(shown.merc)) return Refused();
		Desk& desk = DeskOf(view);
		if (shown.display == CoopDisplay::Off) shown.merc = {};
		// More or less aiming alone: the old colours stay until the new ones are here.
		if (shown.display != CoopDisplay::Shots || desk.display.shown.display != shown.display || desk.display.shown.merc != shown.merc)
			desk.display = {};
		desk.display.shown = shown;
		desk.displayChanged = true;
		desk.next = {};
		desk.cover.clear();
		desk.covering = false;
		return MakeCoopBookAnswer(CoopBookOutcome::Applied);
	});
}

// Stock's Ctrl+A and Ctrl+B. The plan belongs to the sector, so both players see it.
CoopBookAnswer PlanDedicatedCoopFortification(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded([&] {
		CoopPlanOrder plan;
		if (!ReadCoopPlanOrder(order.bytes, plan) || TileIsOutOfBounds(plan.tile) || plan.structure >= STRUCTURE_CONSTRUCT_MAX)
			return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		if (!view.tactical || !IsJa2TacticalWorldLoaded()) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
		if (!view.controls(plan.merc)) return Refused();
		const Heard heard;
		const auto before = GetAllForticationGridNo();
		AddFortificationPlanNode(plan.tile, static_cast<INT8>(plan.level), static_cast<INT16>(plan.structure), plan.index, plan.build);
		// Both who look at it see it at once.
		for (auto& [player, desk] : desks) if (desk.display.shown.display == CoopDisplay::Plan) desk.next = {};
		return heard.answer(GetAllForticationGridNo() != before,
			plan.build ? L"Nothing can be built there." : L"Nothing there is part of the plan.");
	});
}

// Stock's \: break the window ahead with the crowbar, or drag what is there.
CoopBookAnswer ActDedicatedCoopAhead(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded([&] {
		TacticalEntityId id;
		if (!ReadCoopAheadOrder(order.bytes, id)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		CoopBookAnswer answer;
		TacticalActor* const merc = Ready(view, id, answer);
		if (!merc) return answer;
		Wake(*merc);
		SelectedMerc selected(*merc, static_cast<std::uint8_t>(merc->position().level()));
		const Heard heard;
		if (TacticalActorFieldOperations::canBreakWindow(*merc))
			return heard.answer(EnoughPoints(merc, GetAPsToBreakWindow(merc, TRUE), BP_USE_CROWBAR, TRUE) &&
				TacticalActorFieldOperations::breakWindow(*merc));
		if (!TacticalActorDragging::canStart(*merc)) return Refused();
		const INT32 ahead = NewGridNo(merc->position().gridNo(), DirectionInc(merc->position().direction()));
		if (TileIsOutOfBounds(ahead) || ahead == merc->position().gridNo()) return Refused();
		if (!EnoughPoints(merc, GetAPsToStartDrag(merc, ahead), 0, TRUE)) return heard.answer(false);
		TacticalActorDragging::start(*merc);
		return heard.answer(true);
	});
}

// Stock's item cursor over the robot with a part for it, which goes into its slot as on
// the robot's own panel.
CoopBookAnswer EquipDedicatedCoopRobot(const CoopBookView& view, const CoopBookOrder& order)
{
	return Guarded([&] {
		CoopRobotOrder give;
		if (!ReadCoopRobotOrder(order.bytes, give)) return MakeCoopBookAnswer(CoopBookOutcome::Invalid);
		CoopBookAnswer answer;
		TacticalActor* const merc = Ready(view, give.merc, answer);
		if (!merc) return answer;
		TacticalActor* const robot = InSector(give.robot);
		if (!robot || !AM_A_ROBOT(robot) || robot->roster().team() != gbPlayerNum || give.pocket >= merc->inventory().size())
			return Refused();
		OBJECTTYPE& held = merc->inventory()[give.pocket];
		if (!held.exists() || held.usItem != give.item) return MakeCoopBookAnswer(CoopBookOutcome::Stale);
		// A magazine is an order of its own (ReloadRobotTacticalIntent), never built in.
		if (Item[held.usItem].usItemClass & IC_AMMO) return Refused();
		const UINT16 state = merc->animationPlayback().state();
		if (state >= NUMANIMATIONSTATES || !(gAnimControl[state].uiFlags & ANIM_STATIONARY) ||
			merc->pendingItem().hasObject() || merc->pendingAction().active()) return MakeCoopBookAnswer(CoopBookOutcome::NotNow);
		Wake(*merc);
		SelectedMerc selected(*merc, static_cast<std::uint8_t>(merc->position().level()));
		const Heard heard;

		// Its plain pocket is left out: no player can take anything out of the robot yet.
		constexpr std::array<INT8, 3> places{ROBOT_TARGETING_SLOT, ROBOT_CHASSIS_SLOT, ROBOT_UTILITY_SLOT};
		// What is no part of it is taken for the wrong ammunition, as by stock's item cursor.
		if (!gGameExternalOptions.fRobotUpgradeable || std::none_of(places.begin(), places.end(),
				[&](INT8 slot) { return CanItemFitInRobot(robot, &held, slot, TRUE) != FALSE; }))
			return MakeCoopBookAnswer(CoopBookOutcome::Refused, nullptr, CoopSkillRobotNeedsAmmunition);
		// The panel's own rule for something from another merc's hand.
		if (PythSpacesAway(merc->position().gridNo(), robot->position().gridNo()) >
				PASSING_ITEM_DISTANCE_OKLIFE || merc->position().level() != robot->position().level()) return Refused();
		// It asks three points of both and takes two (SMInvClickCallback, UIHandleItemPlacement).
		const bool robotPays = robot->vitals().health() >= CONSCIOUSNESS;
		if (!EnoughPoints(merc, 3, 0, TRUE) || (robotPays && !EnoughPoints(robot, 3, 0, TRUE))) return heard.answer(false);
		for (const INT8 slot : places)
		{
			// An occupied slot stays: stock would put the old part on the item cursor.
			if (robot->inventory()[slot].exists() || !CanItemFitInRobot(robot, &held, slot, TRUE)) continue;
			OBJECTTYPE one = held;
			if (one.ubNumberOfObjects > 1) one.RemoveObjectsFromStack(one.ubNumberOfObjects - 1);
			if (!PlaceObject(robot, slot, &one)) continue;
			held.RemoveObjectsFromStack(1);
			DeductPoints(merc, 2, 0, UNTRIGGERED_INTERRUPT);
			if (robotPays) DeductPoints(robot, 2, 0, UNTRIGGERED_INTERRUPT);
			HandleTacticalEffectsOfEquipmentChange(robot, slot, NOTHING, give.item);
			return heard.answer(true);
		}
		return Refused(L"There is no free place for that on the robot.");
	});
}
