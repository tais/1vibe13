// Opt-in, disposable installed-data fixture. This target (never a shipped app)
// seeds two hired actors and a hostile A10 encounter after normal engine boot.
// Native-only modes test preparation/entry/placement. The travel mode leaves
// an A9 squad in the shipping runtime for the two-client campaign input runner.
// The fixture never qualifies physical input or full campaign completion.
#include "message.h"
#include "types.h"
#include "DedicatedCoopArrival.h"
#include "DedicatedCoopAssignment.h"
#include "DedicatedCoopRuntime.h"
#include "DedicatedCoopMissionBootstrap.h"
#include "Exit Grids.h"
#include "TacticalActorInteractions.h"
#include "NPC.h"
#include "ai.h"
#include "interface Dialogue.h"
#include "Isometric Utils.h"
#include "DedicatedServerOptions.h"
#include "DedicatedCoopCampaignGroups.h"
#include "DedicatedCoopCampaignEconomy.h"
#include "DedicatedCoopBattleNotice.h"
#include "DedicatedCoopSurrender.h"
#include "CampaignEventAdapter.h"
#include "CampaignClockAdapter.h"
#include "Game Clock.h"
#include "Creature Spreading.h"
#include "Game Event Hook.h"
#include "Game Events.h"
#include "Meanwhile.h"
#include "GameSettings.h"
#include "PreBattle Interface.h"
#include "Strategic Movement.h"
#include "StrategicGroupHost.h"
#include "Strategic AI.h"
#include "strategic.h"
#include "strategicmap.h"
#include "Squads.h"
#include "Assignments.h"
#include "Item Types.h"
#include "TacticalActor.h"
#include "TacticalActorAnimationTransitions.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "Scheduling.h"
#include "Animation Control.h"
#include "Reinforcement.h"
#include "TacticalBattleCheckpointPolicy.h"
#include "TacticalInterruptHost.h"
#include "DedicatedCampaignSaveBridge.h"
#include "SoldierRepository.h"
#include "TacticalActorStateFlags.h"
#include "Interface Panels.h"
#include "Dialogue Control.h"
#include "Strategic Status.h"
#include "Quests.h"
#include "screenids.h"
#include "Soldier Profile.h"
#include "Soldier Ani.h"
#include "Soldier Create.h"
#include "Queen Command.h"
#include "Town Militia.h"
#include "Player Command.h"
#include "Keys.h"
#include "TacticalActorRouteExecution.h"
#include "End Game.h"
#include "Explosion Control.h"
#include "physics.h"
#include "TacticalActorDamageResolution.h"
#include "World Items.h"
#include "Items.h"
#include "Tactical Placement GUI.h"
#include "Overhead.h"
#include "PATHAI.H"
#include "Render Fun.h"
#include "Handle Items.h"
#include "Timer Control.h"
#include "Action Items.h"
#include "TacticalActorVisibility.h"
#include "LOS.h"
#include "Simulation Commands.h"
#include "structure.h"
#include "opplist.h"
#include "worldman.h"
#include "soldier tile.h"
#include "LaptopSave.h"
#include "Arms Dealer Init.h"
#include "BobbyRMailOrder.h"
#include "PostalService.h"
#include "finances.h"
#include "Tactical Save.h"
#include "mapscreen.h"
#include "Strategic Town Loyalty.h"
#include "DedicatedCoopExitGrid.h"
#include "DedicatedCoopTravel.h"
#include "TacticalActorEmploymentTypes.h"
#include "Points.h"
#include "TacticalActorMedicalSession.h"
#include "TacticalActorDamageResolution.h"
#include "Soldier macros.h"
#include "opplist.h"
#include "TacticalActorOrientation.h"
#include "Soldier Profile Constants.h"
#include "Isometric Utils.h"
#include "Map Information.h"
#include "Grid Direction.h"
#include "gameloop.h"
#include "random.h"
#include "FileMan.h"
#include "CampaignAimHire.h"
#include "CampaignLedger.h"
#include "Merc Contract.h"
#include "Merc Hiring.h"
#include "LightEffects.h"
#include "lighting.h"
#include "full_engine_coop_installed_shades.h"
#include "installed_gallery.h"
#include <Engine/Core/SimulationRandom.h>
#include <algorithm>
#include <array>
#include <map>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
extern BOOLEAN gfCreatureMeanwhileScenePlayed;
extern WorldItems gAllWorldItems;
extern CPostalService gPostalService;
extern UINT32 guiArrived;
extern UINT32 guiMilitiaArrived;

extern BOOLEAN gfProgramIsRunning, gfDedicatedServerProcessFailed;
extern BOOLEAN fInMapMode, gfProcessingGameEvents, gfInMsgBox;
// NPC.cpp's quote table and loader (not exported by NPC.h); fixture-only reads.
extern NPCQuoteInfo* gpNPCQuoteInfoArray[NUM_PROFILES];
BOOLEAN EnsureQuoteFileLoaded(UINT8 ubNPC);
void ClearPreviousAIGroupAssignment(GROUP* pGroup); // Strategic AI.cpp, not exported
// Strategic Movement.cpp's wilderness rule (not exported); fixture-only check.
BOOLEAN WildernessSectorWithAllProfiledNPCsNotSpokenWith(INT16 sSectorX, INT16 sSectorY, INT8 bSectorZ);

// Who becomes hostile or says something once the dialogue queue is empty (opplist.cpp).
extern UINT8 gubNumShouldBecomeHostileOrSayQuote;

namespace
{
CoopSession::CoopCampaignGroups preparedObservation;
bool observing = false;
bool cohortSeeded = false;
enum class ControlledBattle { None, Defeat, Capture, Victory, StarterVictory };
ControlledBattle controlledBattle = ControlledBattle::None;
bool controlledBattleSeeded = false;
std::chrono::steady_clock::time_point cohortSeedTime;
void Finish(bool passed, const char* detail)
{
	std::printf("[co-op entry test] %s: %s\n", passed ? "PASS" : "FAIL", detail);
	std::fflush(stdout);
	if (!passed) gfDedicatedServerProcessFailed = TRUE;
	gfProgramIsRunning = FALSE;
}

void SeedColdCohort(bool capture)
{
	// Deliberately separate persistence qualification from battle qualification.
	// This test-only executable changes a disposable, already-qualified hire
	// checkpoint through native death cleanup/capture. It never fabricates a
	// combat result, action receipt, victory, sector loss or battle history row.
	CoopSession::CoopCampaignEconomy before;
	CoopSession::CoopCampaignGroups groups;
	if (IsJa2TacticalWorldLoaded() || DedicatedCoopArrivalDecisionPending() || !GamePaused() ||
		CaptureDedicatedCoopCampaignEconomy(before) || CaptureDedicatedCoopCampaignGroups(groups) ||
		before.rosterCount != 5 || before.mercenaryCount != 5 || groups.groupCount != 1 || groups.memberCount != 4 ||
		groups.groups[0].x != 9 || groups.groups[0].y != 1 || groups.groups[0].betweenSectors ||
		gStrategicStatus.ubNumCapturedForRescue || gubQuest[QUEST_HELD_IN_ALMA] != QUESTNOTSTARTED ||
		InspectDedicatedCoopStarterCampaign() != DedicatedCoopStarterCampaignState::EstablishedStrategicCold)
	{ Finish(false, "cohort fixture requires the paused four-mercenary squad and one paid pending hire"); return; }
	std::vector<std::size_t> ordinary;
	unsigned pendingCount = 0;
	for (std::size_t i = 0; i < before.rosterCount; ++i)
	{
		const auto& row = before.roster[i];
		if (row.pendingHire)
		{
			if (row.profile != 6 || row.assignment != IN_TRANSIT || row.group.valid())
			{ Finish(false, "cohort fixture pending hire is not the qualified Grunty flight"); return; }
			++pendingCount;
		}
		else
		{
			if (row.assignment != FIRST_SQUAD || row.x != 9 || row.y != 1 || row.z || !row.group.valid())
			{ Finish(false, "cohort fixture ordinary roster is not the qualified A9 squad"); return; }
			ordinary.push_back(i);
		}
	}
	if (pendingCount != 1 || ordinary.size() != 4)
	{ Finish(false, "cohort fixture roster partition is invalid"); return; }
	// Record the exact native flight, which neither death nor capture may retire.
	std::vector<std::pair<CampaignEventId, CampaignEventSnapshot>> flights;
	const auto captureFlights = [&]() {
		std::vector<std::pair<CampaignEventId, CampaignEventSnapshot>> result;
		for (auto* event = GetJa2CampaignEventQueue().head(); event; event = event->next)
			if (event->callbackId == EVENT_DELAYED_HIRING_OF_MERC) result.emplace_back(event->id, event->snapshot());
		return result;
	};
	flights = captureFlights();
	if (flights.size() != 1) { Finish(false, "cohort fixture requires one exact delayed-hire event"); return; }
	const auto clock = GetWorldTotalSeconds();
	const auto pendingScreen = GetPendingNewScreen();
	SetPendingNewScreen(MAINMENU_SCREEN); // Suppress only local panel selection refresh.
	CoopSession::CoopCampaignEconomy expected = before;
	const auto deadCount = capture ? 2u : 4u;
	for (std::size_t i = 0; i < deadCount; ++i)
	{
		auto& row = expected.roster[ordinary[i]];
		auto* actor = ResolveJa2TacticalEntity(row.actor);
		if (!actor) { Finish(false, "cohort fixture lost an exact actor identity"); return; }
		actor->vitals().health() = 0;
		actor->status().flags() |= SOLDIER_DEAD;
		actor->uiPresentation().queueDeadMercUi();
		FinishAnySkullPanelAnimations();
		row.assignment = ASSIGNMENT_DEAD; row.group = {}; row.inSector = false;
	}
	if (capture)
	{
		SetJa2TacticalWorldSector(9, 1, 0); // Native quest history records the capture location.
		BeginCaptureSquence();
		for (std::size_t i = deadCount; i < ordinary.size(); ++i)
		{
			auto& row = expected.roster[ordinary[i]];
			auto* actor = ResolveJa2TacticalEntity(row.actor);
			if (!actor) { Finish(false, "cohort fixture lost an exact prisoner identity"); return; }
			EnemyCapturesPlayerSoldier(actor);
			row.assignment = ASSIGNMENT_POW; row.group = {}; row.inSector = false;
			row.x = gModSettings.ubInitialPOWSectorX; row.y = gModSettings.ubInitialPOWSectorY; row.z = 0;
		}
		EndCaptureSequence();
		ClearJa2TacticalWorldSector();
	}
	SetPendingNewScreen(pendingScreen);
	StopTimeCompression(); UnLockPauseState(); PauseGame();
	CoopSession::CoopCampaignEconomy after;
	if (CaptureDedicatedCoopCampaignEconomy(after) || !CoopSession::SameCoopCampaignEconomyContent(expected, after) ||
		GetWorldTotalSeconds() != clock || captureFlights() != flights ||
		InspectDedicatedCoopStarterCampaign() != DedicatedCoopStarterCampaignState::EstablishedStrategicCold)
	{ Finish(false, "native cohort transition changed a contract, pending flight, ledger, clock or required roster state"); return; }
	std::printf("[co-op cohort seed] mode=%s world_seconds=%u deaths=%u prisoners=%u\n",
		capture ? "capture" : "death", clock, deadCount, capture ? 2u : 0u);
	std::fflush(stdout);
	cohortSeeded = true;
	cohortSeedTime = std::chrono::steady_clock::now();
}

// Who stock's strategic layer counts in a sector (NumHostilesInSector), and where they come from.
void ReportHostiles(const char* when, int x, int y)
{
	const SECTORINFO& sector = SectorInfo[SECTOR(x, y)];
	std::printf("[co-op entry test] hostiles %s: sector=%d,%d total=%u garrison=%u/%u/%u robots=%u jeeps=%u tanks=%u creatures=%u", when, x, y,
		unsigned(NumHostilesInSector(INT16(x), INT16(y), 0)), unsigned(sector.ubNumAdmins), unsigned(sector.ubNumTroops), unsigned(sector.ubNumElites),
		unsigned(sector.ubNumRobots), unsigned(sector.ubNumJeeps), unsigned(sector.ubNumTanks), unsigned(sector.ubNumCreatures));
	for (const GROUP* group = gpGroupList; group; group = group->next)
		if (group->usGroupTeam != OUR_TEAM && group->usGroupTeam != MILITIA_TEAM && !group->fVehicle && group->ubSectorX == x && group->ubSectorY == y)
		{
			std::printf("; group %u team=%u size=%u between=%d from=%u,%u to=%u,%u", unsigned(group->ubGroupID), unsigned(group->usGroupTeam),
				unsigned(group->ubGroupSize), int(group->fBetweenSectors), unsigned(group->ubPrevX), unsigned(group->ubPrevY), unsigned(group->ubNextX), unsigned(group->ubNextY));
			if (const auto* army = group->pEnemyGroup)
				std::printf(" army=%u/%u/%u robots=%u jeeps=%u tanks=%u fighting=%u/%u/%u/%u/%u/%u intention=%u", unsigned(army->ubNumAdmins), unsigned(army->ubNumTroops),
					unsigned(army->ubNumElites), unsigned(army->ubNumRobots), unsigned(army->ubNumJeeps), unsigned(army->ubNumTanks),
					unsigned(army->ubAdminsInBattle), unsigned(army->ubTroopsInBattle), unsigned(army->ubElitesInBattle), unsigned(army->ubRobotsInBattle),
					unsigned(army->ubJeepsInBattle), unsigned(army->ubTanksInBattle), unsigned(army->ubIntention));
		}
	std::printf("\n");
	std::fflush(stdout);
}

// Read-only map facts for exit-grid probes: once per newly loaded world, the
// first exit-grid tile per destination in that sector.
// Armed mines and traps lying in the world, which stock lets a merc walk onto unseen:
// reported whenever their number changes in a loaded world (JA2_COOP_ENTRY_BOMBS=1).
void ReportWorldBombs()
{
	if (!gfProgramIsRunning || !std::getenv("JA2_COOP_ENTRY_BOMBS")) return;
	static std::uint64_t reportedWorld = 0;
	static std::size_t reportedItems = 0, reportedArmed = 0, reports = 0;
	const auto world = CaptureJa2TacticalWorld();
	if (!world.loaded) return;
	std::string bombs;
	std::map<unsigned, std::size_t> kinds;
	std::size_t armed = 0, items = 0;
	for (UINT32 index = 0; index < guiNumWorldItems && index < gWorldItems.size(); ++index)
		if (gWorldItems[index].fExists && ++items && (gWorldItems[index].usFlags & WORLD_ITEM_ARMED_BOMB))
		{
			const OBJECTTYPE& bomb = gWorldItems[index].object;
			++kinds[bomb.usItem * 1000u + (bomb.usItem == ACTION_ITEM ? static_cast<UINT8>(bomb[0]->data.misc.bActionValue) : 0u)];
			if (++armed <= 48) bombs += (bombs.empty() ? "" : ",") + std::to_string(gWorldItems[index].sGridNo);
		}
	if (world.worldGeneration == reportedWorld && items == reportedItems && armed == reportedArmed) return;
	if (world.worldGeneration != reportedWorld) reports = 0;
	reportedWorld = world.worldGeneration; reportedItems = items; reportedArmed = armed;
	if (++reports > 12) return;
	std::string kindText;
	for (const auto& [item, count] : kinds) kindText += (kindText.empty() ? "" : ",") + std::to_string(item / 1000) + ":" + std::to_string(item % 1000) + "x" + std::to_string(count);
	std::printf("[co-op entry test] world=%llu items=%zu armed bombs=%zu kinds=%s grids=%s\n", static_cast<unsigned long long>(world.worldGeneration), items, armed, kindText.c_str(), bombs.c_str());
}

// The ground-floor tiles a person standing on `start` can walk to by stock's movement costs
// (doors, open or closed, count as passable; walls, obstacles and exit grids do not).
std::vector<INT32> GroundRegion(INT32 start)
{
	std::vector<UINT8> seen(static_cast<std::size_t>(WORLD_MAX), 0);
	std::vector<INT32> region;
	if (TileIsOutOfBounds(start)) return region;
	region.push_back(start);
	seen[start] = 1;
	for (std::size_t head = 0; head < region.size(); ++head)
		for (UINT8 direction = 0; direction < 8; ++direction)
		{
			const INT32 next = NewGridNo(region[head], DirectionInc(direction));
			if (next == region[head] || seen[next] || gubWorldMovementCosts[next][direction][0] >= TRAVELCOST_BLOCKED) continue;
			seen[next] = 1;
			region.push_back(next);
		}
	return region;
}

// Finale (JA2_COOP_ENTRY_OPEN_PALACE=1): the army groups in the palace sector whenever they change (stock adds
// the pending ones to a battle there by where each came from or goes to), and the sector of her profile.
void ReportPalaceGroups()
{
	if (!std::getenv("JA2_COOP_ENTRY_OPEN_PALACE") || !gfProgramIsRunning) return;
	static std::string last;
	std::string groups;
	for (GROUP* group = gpGroupList; group; group = group->next)
		if (group->usGroupTeam == ENEMY_TEAM && group->ubSectorX == 3 && group->ubSectorY == 16 && group->ubSectorZ == 0)
			groups += " id=" + std::to_string(group->ubGroupID) + " size=" + std::to_string(group->ubGroupSize) +
				" prev=" + std::to_string(group->ubPrevX) + "," + std::to_string(group->ubPrevY) +
				" next=" + std::to_string(group->ubNextX) + "," + std::to_string(group->ubNextY) +
				" between=" + std::to_string(int(group->fBetweenSectors)) + " vehicle=" + std::to_string(int(group->fVehicle)) +
				" intention=" + std::to_string(group->pEnemyGroup ? int(group->pEnemyGroup->ubIntention) : -1) +
				" move=" + std::to_string(group->ubMoveType) + ";";
	if (groups != last)
	{
		last = groups;
		std::printf("[co-op entry test] palace groups%s\n", groups.c_str());
	}
	// Where her profile is: a hostile Deidranna flees down her stairs, as in stock.
	static std::string lastQueen;
	const MERCPROFILESTRUCT& queen = gMercProfiles[QUEEN];
	const std::string where = std::to_string(queen.sSectorX) + "," + std::to_string(queen.sSectorY) + "," +
		std::to_string(queen.bSectorZ) + " life=" + std::to_string(queen.bLife);
	if (where != lastQueen)
	{
		lastQueen = where;
		std::printf("[co-op entry test] queen profile sector=%s\n", where.c_str());
	}
	std::fflush(stdout);
}


// A merc walking onto an exit tile (JA2_COOP_ENTRY_BOMBS=1): the path, the wait and stock's checks on the tile,
// whenever they change, so a walk that ends short of stairs shows why.
void ReportExitWalks()
{
	if (!std::getenv("JA2_COOP_ENTRY_BOMBS") || !gfProgramIsRunning || !IsJa2TacticalWorldLoaded()) return;
	static std::string last;
	static std::size_t reports = 0;
	if (reports > 80) return;
	std::string walks;
	for (SoldierID id = gTacticalStatus.Team[OUR_TEAM].bFirstID; id <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++id)
	{
		TacticalActor* const merc = GetJa2SoldierRepository().resolve(id);
		if (!merc || !merc->roster().active() || !merc->roster().inSector() || merc->vitals().health() <= 0) continue;
		const INT32 final = merc->pathing().finalDestinationGrid();
		EXITGRID exit{};
		if (TileIsOutOfBounds(final) || !GetExitGrid(final, &exit)) continue;
		const INT32 here = merc->position().gridNo();
		INT8 cost = -1;
		for (UINT8 direction = 0; direction < 8; ++direction)
			if (NewGridNo(here, DirectionInc(direction)) == final) cost = INT8(gubWorldMovementCosts[final][direction][0]);
		walks += " merc=" + std::to_string(id.i) + " grid=" + std::to_string(here) + " final=" + std::to_string(final) +
			" path=" + std::to_string(merc->pathing().pathIndex()) + "/" + std::to_string(merc->pathing().pathSize()) +
			" delayed=" + std::to_string(int(merc->movement().delayed())) + "/" + std::to_string(int(merc->movement().delayCounter())) +
			" cause=" + std::to_string(merc->movement().delayedCauseGrid()) + " wait=" + std::to_string(int(merc->movement().waitAction())) +
			" anim=" + std::to_string(int(merc->animationPlayback().state())) + " cost=" + std::to_string(int(UINT8(cost))) +
			" ok=" + std::to_string(int(NewOKDestination(merc, final, FALSE, 0))) +
			" blocks=" + std::to_string(FindStructure(final, STRUCTURE_BLOCKSMOVES) != nullptr) + ";";
	}
	if (walks == last) return;
	last = walks;
	if (walks.empty()) return;
	++reports;
	std::printf("[co-op entry test] exit walk%s\n", walks.c_str());
	std::fflush(stdout);
}

// Finale diagnostic (JA2_COOP_ENTRY_OPEN_PALACE=1 with JA2_COOP_ENTRY_BOMBS=1): in the palace's basement, every
// two seconds, its doors (tile, lock, trap, open, seen by the team), the tiles the team has flagged as mined, and
// for each merc whether her tile is in the merc's ground region (doors count as passable there) and whether stock's
// player path reaches a tile next to her; printed whenever it changes.
void ReportPalaceBasement()
{
	if (!std::getenv("JA2_COOP_ENTRY_OPEN_PALACE") || !std::getenv("JA2_COOP_ENTRY_BOMBS") || !gfProgramIsRunning) return;
	static auto next = std::chrono::steady_clock::now();
	static std::string last;
	static std::size_t reports = 0;
	const auto now = std::chrono::steady_clock::now();
	if (now < next || reports > 40) return;
	next = now + std::chrono::seconds(2);
	const auto world = CaptureJa2TacticalWorld();
	if (!world.loaded || world.sector.x != 3 || world.sector.y != 16 || world.sector.z != 1 || world.turn.pendingCombatActions)
		return;
	std::string text;
	for (UINT8 index = 0; DoorTable != nullptr && index < gubNumDoors; ++index)
	{
		const INT32 tile = DoorTable[index].sGridNo;
		STRUCTURE* const found = TileIsOutOfBounds(tile) ? nullptr : FindStructure(tile, STRUCTURE_ANYDOOR);
		STRUCTURE* const base = found ? FindBaseStructure(found) : nullptr;
		text += " door=" + std::to_string(tile) + "/" + std::to_string(int(DoorTable[index].fLocked)) + "/" +
			std::to_string(int(DoorTable[index].ubTrapID)) + "/" +
			std::to_string(base ? int((base->fFlags & STRUCTURE_OPEN) != 0) : -1) + "/" +
			std::to_string(int(IsJa2TacticalDoorVisibleToPlayerTeam(tile)));
	}
	std::size_t flagged = 0;
	for (INT32 tile = 0; tile < WORLD_MAX; ++tile)
		flagged += (gpWorldLevelData[tile].uiFlags & MAPELEMENT_PLAYER_MINE_PRESENT) ? 1u : 0u;
	text += " flagged=" + std::to_string(flagged);
	INT32 queen = NOWHERE;
	std::vector<TacticalActor*> squad;
	for (std::size_t slot = 0; slot < Ja2ActiveTacticalActorSlotCount(); ++slot)
		if (TacticalActor* actor = ResolveJa2ActiveTacticalActorSlot(slot); actor && actor->roster().inSector())
		{
			if (actor->identity().profile() == QUEEN && actor->vitals().health() > 0) queen = actor->position().gridNo();
			else if (actor->roster().team() == OUR_TEAM && actor->vitals().health() >= OKLIFE &&
				!TileIsOutOfBounds(actor->position().gridNo()))
				squad.push_back(actor);
		}
	text += " queen=" + std::to_string(queen);
	if (queen != NOWHERE)
	{
		const std::vector<INT32> region = GroundRegion(queen);
		for (TacticalActor* merc : squad)
		{
			bool reach = false;
			for (UINT8 direction = 0; direction < 8 && !reach; direction += 2)
			{
				const INT32 beside = NewGridNo(queen, DirectionInc(direction));
				reach = beside != queen && NewOKDestination(merc, beside, TRUE, 0) &&
					FindBestPath(merc, beside, 0, WALKING, NO_COPYROUTE, 0) != 0;
			}
			const bool joined = std::find(region.begin(), region.end(), merc->position().gridNo()) != region.end();
			text += " merc=" + std::to_string(merc->position().gridNo()) + "/joined=" + std::to_string(int(joined)) +
				"/reach=" + std::to_string(int(reach));
		}
	}
	if (text == last) return;
	last = text;
	++reports;
	std::printf("[co-op entry test] palace basement map%s\n", text.c_str());
	std::fflush(stdout);
}

// Fixture-only (JA2_COOP_ENTRY_OPEN_PALACE=1, the probes' --finale): the palace's basement (P3, level 1), where
// she flees, is held by the army's elite in the dark, and Elliot, in her service, turns on intruders after his line.
// The test players fight battles out, but not these: they saw two of fourteen soldiers in thirty-three turns and lost
// the squad, and Elliot's first turn took two mercs before they moved. As the probes' seeded victories do for every
// other battle, the fixture puts down everyone there who stands against the players, whenever no shot is under way,
// except her: finding and shooting her, and everything after, is the players' and the game's. She is a psycho with a
// marksman's eye (90) and comes down armed (or arms herself there), and her bursts took the whole squad in two turns;
// at those times the fixture also takes every weapon and explosive she carries, so that she flees, unarmed.
void PollPalaceBasement()
{
	if (!std::getenv("JA2_COOP_ENTRY_OPEN_PALACE") || !gfProgramIsRunning) return;
	const auto world = CaptureJa2TacticalWorld();
	if (!world.loaded || world.sector.x != 3 || world.sector.y != 16 || world.sector.z != 1 || world.turn.pendingCombatActions)
		return;
	std::vector<TacticalActor*> hostiles;
	TacticalActor* queen = nullptr;
	bool squad = false;
	for (std::size_t slot = 0; slot < Ja2ActiveTacticalActorSlotCount(); ++slot)
		if (TacticalActor* actor = ResolveJa2ActiveTacticalActorSlot(slot); actor && actor->roster().inSector())
		{
			if (actor->roster().team() == OUR_TEAM) squad = squad || actor->vitals().health() >= OKLIFE;
			else if (actor->identity().profile() == QUEEN) queen = actor->vitals().health() > 0 ? actor : nullptr;
			else if (actor->vitals().health() >= OKLIFE && !actor->aiBehavior().neutral() && actor->roster().side() != OUR_TEAM)
				hostiles.push_back(actor);
		}
	if (!squad) return;
	if (queen)
	{
		std::string taken;
		for (std::size_t index = 0; index < queen->inventory().size(); ++index)
		{
			OBJECTTYPE& object = queen->inventory()[index];
			if (!object.exists() || !(Item[object.usItem].usItemClass & (IC_WEAPON | IC_EXPLOSV))) continue;
			taken += " " + std::to_string(unsigned(object.usItem)) + "@" + std::to_string(index);
			DeleteObj(&object);
		}
		if (!taken.empty())
		{
			std::printf("[co-op entry test] palace basement: her weapons taken:%s\n", taken.c_str());
			std::fflush(stdout);
		}
	}
	if (hostiles.empty()) return;
	std::string who;
	for (TacticalActor* hostile : hostiles)
	{
		hostile->vitals().health() = 1;
		hostile->vitals().bleeding() = 0;
		who += " " + std::to_string(int(hostile->roster().team())) + "/" + std::to_string(int(hostile->identity().profile()));
	}
	const bool ended = CheckForEndOfBattle(FALSE) != FALSE;
	std::printf("[co-op entry test] palace basement: down=%zu (team/profile%s) ended=%d combat=%d\n", hostiles.size(),
		who.c_str(), int(ended), int(IsJa2TacticalCombatActive()));
	std::fflush(stdout);
}

// Fixture-only (JA2_COOP_ENTRY_OPEN_PALACE=1, the probes' --finale): the palace (P3) is mined by
// its map, 207 blow-up action items a merc walks onto unseen, its doors are locked, and
// Deidranna's rooms are closed to the grounds by walls and obstacles: stock's movement costs
// join them to the rest of the map by no tile, only by their stairs down (a player gets in over
// a roof or through a wall blown open, which the test players cannot). Out of a battle the
// fixture clears the mines and unlocks and disarms the doors there, as a squad's demolitions
// expert and locksmith would (kicks and picks are proven elsewhere); once no enemy is left it
// sets each merc down in her rooms, at least three tiles from her, where stock's player path
// (a closed door is an obstacle to it) reaches a tile next to her. Every other sector and
// everything else, her and the shot at her included, is the game's. Her basement (level 1), where
// she flees, is the same: 26 mines, and seven locked doors between its stairs and her, which stock's
// player path does not cross; out of a battle the fixture clears and opens it too.
void PollOpenedPalace()
{
	if (!std::getenv("JA2_COOP_ENTRY_OPEN_PALACE") || !gfProgramIsRunning) return;
	static std::uint64_t openedWorld = 0, enteredWorld = 0;
	const auto world = CaptureJa2TacticalWorld();
	if (!world.loaded || world.turn.inCombat || world.sector.x != 3 || world.sector.y != 16 || world.sector.z > 1)
		return;
	if (world.worldGeneration != openedWorld)
	{
		openedWorld = world.worldGeneration;
		std::size_t cleared = 0, unlocked = 0;
		for (UINT32 index = 0; index < guiNumWorldItems && index < gWorldItems.size(); ++index)
		{
			const WORLDITEM& item = gWorldItems[index];
			if (item.fExists && (item.usFlags & WORLD_ITEM_ARMED_BOMB) && item.object.usItem == ACTION_ITEM &&
				item.object[0]->data.misc.bActionValue == ACTION_ITEM_BLOW_UP &&
				RemoveItemFromPool(item.sGridNo, static_cast<INT32>(index), item.ubLevel))
				++cleared;
		}
		for (UINT8 index = 0; DoorTable != nullptr && index < gubNumDoors; ++index)
			if (DoorTable[index].fLocked || DoorTable[index].ubTrapID != NO_TRAP || DoorTable[index].ubTrapLevel != 0)
			{
				DoorTable[index].fLocked = FALSE;
				DoorTable[index].ubTrapID = NO_TRAP;
				DoorTable[index].ubTrapLevel = 0;
				++unlocked;
			}
		std::printf("[co-op entry test] palace opened: mines cleared=%zu doors unlocked=%zu level=%d\n", cleared, unlocked,
			int(world.sector.z));
		std::fflush(stdout);
	}
	if (world.sector.z != 0) return;
	if (world.worldGeneration == enteredWorld)
	{
		// Each closed door next to a merc, with the server's checks for opening it, whenever they change
		// (JA2_COOP_ENTRY_BOMBS=1): where stock wants the merc, whether the team sees the door, and the order.
		static std::string lastDoors;
		static std::size_t doorReports = 0;
		if (!std::getenv("JA2_COOP_ENTRY_BOMBS") || doorReports > 40) return;
		std::string doors;
		for (std::size_t slot = 0; slot < Ja2ActiveTacticalActorSlotCount(); ++slot)
		{
			TacticalActor* const merc = ResolveJa2ActiveTacticalActorSlot(slot);
			if (!merc || !merc->roster().inSector() || merc->roster().team() != OUR_TEAM ||
				merc->vitals().health() < OKLIFE || TileIsOutOfBounds(merc->position().gridNo())) continue;
			for (INT32 dy = -2; dy <= 2; ++dy)
				for (INT32 dx = -2; dx <= 2; ++dx)
				{
					const INT32 tile = merc->position().gridNo() + dy * WORLD_COLS + dx;
					if (TileIsOutOfBounds(tile)) continue;
					STRUCTURE* const found = FindStructure(tile, STRUCTURE_ANYDOOR);
					STRUCTURE* const base = found ? FindBaseStructure(found) : nullptr;
					if (!base || base->sGridNo != tile || (base->fFlags & STRUCTURE_OPEN)) continue;
					UINT8 direction = 0;
					const INT32 stand = FindAdjacentGridEx(merc, tile, &direction, nullptr, FALSE, TRUE);
					const DOOR* const door = FindDoorInfoAtGridNo(tile);
					const DOOR_STATUS* const status = GetDoorStatus(tile);
					AuthoritativeDoorOpenCloseCommand order{};
					const bool prepared = PrepareAuthoritativeDoorOpenCloseCommand(
						TacticalEntityId{static_cast<std::uint16_t>(slot), merc->identity().incarnation()},
						TacticalWorldObjectId{tile, base->usStructureID}, true, order);
					doors += " merc=" + std::to_string(merc->position().gridNo()) + " door=" + std::to_string(tile) +
						"/" + std::to_string(base->usStructureID) + " stand=" + std::to_string(stand) +
						" dir=" + std::to_string(direction) + " seen=" + std::to_string(IsJa2TacticalDoorVisibleToPlayerTeam(tile)) +
						" lock=" + std::to_string(door ? int(door->fLocked) : -1) + " trap=" +
						std::to_string(door ? int(door->ubTrapID) : -1) + "/" + std::to_string(door ? int(door->ubTrapLevel) : -1) +
						" status=" + std::to_string(status ? int(status->ubFlags) : -1) +
						" ap=" + std::to_string(GetAPsToOpenDoor(merc)) + "/" + std::to_string(int(merc->actionPoints().current())) +
						" anim=" + std::to_string(int(merc->animationPlayback().state())) +
						" order=" + std::to_string(prepared) + ";";
				}
		}
		if (doors == lastDoors) return;
		lastDoors = doors;
		++doorReports;
		std::printf("[co-op entry test] palace doors%s\n", doors.c_str());
		std::fflush(stdout);
		return;
	}
	INT32 queen = NOWHERE;
	std::vector<TacticalActor*> squad;
	for (std::size_t slot = 0; slot < Ja2ActiveTacticalActorSlotCount(); ++slot)
		if (TacticalActor* actor = ResolveJa2ActiveTacticalActorSlot(slot); actor && actor->roster().inSector())
		{
			if (actor->roster().team() == ENEMY_TEAM && actor->vitals().health() > 0) return;   // the battle first
			if (actor->identity().profile() == QUEEN && actor->vitals().health() > 0) queen = actor->position().gridNo();
			else if (actor->roster().team() == OUR_TEAM && actor->vitals().health() >= OKLIFE &&
				!TileIsOutOfBounds(actor->position().gridNo()) && actor->position().level() == 0)
				squad.push_back(actor);
		}
	if (queen == NOWHERE || squad.empty()) return;
	enteredWorld = world.worldGeneration;
	const std::vector<INT32> rooms = GroundRegion(queen);
	// A tile next to her that stock's player pathing (closed doors are obstacles) can end on.
	const auto reachesHer = [queen](TacticalActor* merc) {
		for (UINT8 direction = 0; direction < 8; direction += 2)
		{
			const INT32 next = NewGridNo(queen, DirectionInc(direction));
			if (next != queen && NewOKDestination(merc, next, TRUE, 0) && FindBestPath(merc, next, 0, WALKING, NO_COPYROUTE, 0) != 0)
				return true;
		}
		return false;
	};
	std::size_t moved = 0;
	for (TacticalActor* merc : squad)
	{
		if (reachesHer(merc)) continue;
		INT32 site = NOWHERE;
		std::size_t tried = 0;
		for (INT32 grid : rooms)   // nearest first: the flood fill grows outwards from her
		{
			const INT32 rows = std::abs(grid / WORLD_COLS - queen / WORLD_COLS), columns = std::abs(grid % WORLD_COLS - queen % WORLD_COLS);
			if ((std::max)(rows, columns) < 3 || TERRAIN_IS_WATER(GetTerrainType(grid)) || !NewOKDestination(merc, grid, TRUE, 0))
				continue;
			if (++tried > 200) break;
			if (TeleportSoldier(merc, grid, TRUE) && reachesHer(merc))
			{
				site = grid;
				break;
			}
		}
		moved += site != NOWHERE ? 1u : 0u;
		std::printf("[co-op entry test] palace squad: profile=%u grid=%d %s\n", unsigned(merc->identity().profile()),
			int(merc->position().gridNo()), site != NOWHERE ? "set down in her room" : "refused");
	}
	std::printf("[co-op entry test] palace entered: queen=%d rooms=%zu moved=%zu\n", queen, rooms.size(), moved);
	std::fflush(stdout);
}

void ReportLoadedWorldExitGrids()
{
	if (controlledBattle != ControlledBattle::StarterVictory || !gfProgramIsRunning) return;
	static std::uint64_t reportedWorld = 0;
	const auto world = CaptureJa2TacticalWorld();
	if (!world.loaded || world.worldGeneration == reportedWorld) return;
	reportedWorld = world.worldGeneration;
	std::vector<std::array<int, 5>> exits;
	for (INT32 grid = 0; grid < MAX_MAP_POS && exits.size() < 8; ++grid)
	{
		EXITGRID exit;
		if (!GetExitGrid(static_cast<UINT32>(grid), &exit)) continue;
		const bool known = std::any_of(exits.begin(), exits.end(), [&](const std::array<int, 5>& value) {
			return value[1] == exit.ubGotoSectorX && value[2] == exit.ubGotoSectorY && value[3] == exit.ubGotoSectorZ; });
		if (!known) exits.push_back({grid, exit.ubGotoSectorX, exit.ubGotoSectorY, exit.ubGotoSectorZ, exit.usGridNo});
	}
	std::printf("[co-op entry test] world=%llu sector=%d,%d,%d exits=%zu\n", static_cast<unsigned long long>(world.worldGeneration),
		world.sector.x, world.sector.y, world.sector.z, exits.size());
	// Every slot up to the highest one used, those that hold somebody now, and those of them that name a living record.
	std::array<std::size_t, MAXTEAMS> teams{};
	std::size_t named = 0;
	for (std::size_t slot = 0; slot < Ja2ActiveTacticalActorSlotCount(); ++slot)
		if (const TacticalActor* actor = ResolveJa2ActiveTacticalActorSlot(slot))
			{ ++named; if (actor->roster().team() < MAXTEAMS) ++teams[actor->roster().team()]; }
	std::printf("[co-op entry test] people slots=%zu held=%zu named=%zu ours=%zu enemies=%zu creatures=%zu militia=%zu civilians=%zu\n",
		Ja2ActiveTacticalActorSlotCount(), Ja2ActiveTacticalActorCount(), named, teams[OUR_TEAM], teams[ENEMY_TEAM], teams[CREATURE_TEAM], teams[MILITIA_TEAM], teams[CIV_TEAM]);
	if (world.sector.z == 0) ReportHostiles("on entry", world.sector.x, world.sector.y);
	for (const auto& exit : exits)
		std::printf("[co-op entry test] exit-grid source=%d destination=%d,%d,%d grid=%d\n",
			exit[0], exit[1], exit[2], exit[3], exit[4]);
	// Map-edge probes (1.3): sittable tiles of the visible map inside stock's
	// band near each edge (GridNoNearSectorExitEdge, as SoldierOKForSectorExit
	// checks), at most 64 per edge spread along it, for a probe to walk to.
	static const char* const edges[] = {"north", "east", "south", "west"};
	for (INT8 move = NORTH_STRATEGIC_MOVE; move <= WEST_STRATEGIC_MOVE; ++move)
	{
		std::vector<INT32> band;
		for (INT32 grid = 0; grid < MAX_MAP_POS; ++grid)
			if (GridNoOnVisibleWorldTile(grid) && GridNoNearSectorExitEdge(grid, move) && IsLocationSittable(grid, FALSE))
				band.push_back(grid);
		std::printf("[co-op entry test] edge-band %s sector=%d,%d,%d count=%zu grids=", edges[move],
			world.sector.x, world.sector.y, world.sector.z, band.size());
		const std::size_t step = band.size() > 64 ? band.size() / 64 : 1;
		for (std::size_t i = 0, n = 0; i < band.size() && n < 64; i += step, ++n)
			std::printf("%s%d", n ? "," : "", static_cast<int>(band[i]));
		std::printf("\n");
	}
	std::fflush(stdout);
}

// Read-only, any mode (also after a plain resume): once per newly loaded world
// of the hideout's surface sector (A10), whether stock's crate still stands on
// the trapdoor tile or has moved to its final tile, and whether the trapdoor
// shows: DoneFadeOutActionBasement's edits, replayed from A10's map temp file.
void ReportHideoutSurface()
{
	if (!gfProgramIsRunning) return;
	static std::uint64_t reportedWorld = 0;
	const auto world = CaptureJa2TacticalWorld();
	if (!world.loaded || world.worldGeneration == reportedWorld) return;
	reportedWorld = world.worldGeneration;
	if (world.sector.x != gModSettings.ubHideoutSurfaceX || world.sector.y != gModSettings.ubHideoutSurfaceY ||
		world.sector.z != gModSettings.ubHideoutSurfaceZ) return;
	const auto inStructLayer = [](INT32 grid, UINT16 index) {
		if (grid < 0 || grid >= WORLD_MAX) return false;
		for (const LEVELNODE* node = gpWorldLevelData[grid].pStructHead; node != nullptr; node = node->pNext)
			if (node->usIndex == index) return true;
		return false;
	};
	std::printf("[co-op entry test] hideout surface world=%llu entry=%d crate-at-entry=%d crate-at-final=%d trapdoor=%d\n",
		static_cast<unsigned long long>(world.worldGeneration), int(gModSettings.iHideoutEntryGrid),
		inStructLayer(gModSettings.iHideoutEntryGrid, gModSettings.usCrateTileDef) ? 1 : 0,
		inStructLayer(gModSettings.iFinalCrateGrid, gModSettings.usCrateTileDef) ? 1 : 0,
		inStructLayer(gModSettings.iHideoutEntryGrid, gModSettings.usTrapdoorTileDef) ? 1 : 0);
	std::fflush(stdout);
}

// Fixture-only observation (starter-victory mode): log where every profiled
// non-player NPC stands whenever that changes, so a probe can walk toward one
// the player team has not seen yet, and log the native talk-panel state on
// each change. Never opens, advances or closes a conversation.
void PollConversationExperiment()
{
	if (controlledBattle != ControlledBattle::StarterVictory || !gfProgramIsRunning) return;
	static auto nextPoll = std::chrono::steady_clock::now();
	const auto now = std::chrono::steady_clock::now();
	if (now >= nextPoll && CaptureJa2TacticalWorld().loaded)
	{
		nextPoll = now + std::chrono::milliseconds(200);
		static std::array<std::int32_t, 256> reported{};
		static bool initialized = false;
		static std::uint64_t reportedWorld = 0;
		const std::uint64_t world = CaptureJa2TacticalWorld().worldGeneration;
		if (!initialized || reportedWorld != world) { reported.fill(-1); initialized = true; reportedWorld = world; }
		for (SoldierID id = 0; id < TOTAL_SOLDIERS; ++id)
		{
			const auto* npc = GetJa2SoldierRepository().resolve(id);
			if (!npc || !npc->roster().active() || !npc->roster().inSector() || npc->roster().team() == OUR_TEAM) continue;
			const unsigned profile = npc->identity().profile();
			if (profile == NO_PROFILE || profile >= reported.size()) continue;
			const std::int32_t where = npc->position().gridNo() * 2 + (npc->position().level() ? 1 : 0);
			if (profile == 101)
			{
				// Fatima's scripted lead: pending record, its action and the
				// nearest merc, on change (fixture-only diagnostics).
				static std::string lastLead;
				INT32 distance = -1;
				TacticalActor* const mutableNpc = GetJa2SoldierRepository().resolve(id);
				const INT32 closest = mutableNpc ? ClosestPC(mutableNpc, &distance) : -1;
				char lead[200];
				std::snprintf(lead, sizeof(lead), "grid=%d record=%d action=%d every-frame=%d closest=%d distance=%d",
					int(npc->position().gridNo()), int(npc->dialogue().quoteRecord()), int(npc->dialogue().quoteActionId()),
					int((npc->aiBehavior().flags() & AI_HANDLE_EVERY_FRAME) != 0), int(closest), int(distance));
				if (lastLead != lead) { lastLead = lead; std::printf("[co-op entry test] npc-lead 101 %s\n", lead); std::fflush(stdout); }
			}
			if (reported[profile] == where) continue;
			reported[profile] = where;
			std::printf("[co-op entry test] npc profile=%u grid=%d level=%d team=%d life=%d world=%llu\n", unsigned(profile),
				int(npc->position().gridNo()), int(npc->position().level()), int(npc->roster().team()), int(npc->vitals().health()),
				static_cast<unsigned long long>(world));
			// From where a merc sees Fatima in her hut and still has to walk up to talk to her.
			if (TacticalActor* const watched = profile == 101 ? GetJa2SoldierRepository().resolve(id) : nullptr)
			{
				std::string tiles;
				for (INT32 row = -7; row <= 7; ++row)
					for (INT32 column = -7; column <= 7; ++column)
					{
						const INT32 tile = npc->position().gridNo() + row * WORLD_COLS + column;
						const INT32 away = TileIsOutOfBounds(tile) ? 0 : PythSpacesAway(tile, npc->position().gridNo());
						if (away >= 5 && away <= 7 && NewOKDestination(watched, tile, FALSE, npc->position().level()) &&
							SoldierToVirtualSoldierLineOfSightTest(watched, tile, npc->position().level(), ANIM_STAND, TRUE) != 0)
							tiles += (tiles.empty() ? "" : ",") + std::to_string(tile);
					}
				std::printf("[co-op entry test] npc-view profile=%u grid=%d tiles=%s\n", unsigned(profile),
					int(npc->position().gridNo()), tiles.c_str());
			}
			std::fflush(stdout);
		}
	}
	// One-shot dump of Fatima's quote records (waypoints, required grids, facts,
	// actions) so probes can follow her scripted lead. Fixture-only.
	static bool dumped = false;
	if (!dumped && CaptureJa2TacticalWorld().loaded && EnsureQuoteFileLoaded(101) && gpNPCQuoteInfoArray[101])
	{
		dumped = true;
		for (unsigned r = 0; r < NUM_NPC_QUOTE_RECORDS; ++r)
		{
			const NPCQuoteInfo& q = gpNPCQuoteInfoArray[101][r];
			if (!q.ubQuoteNum && !q.ubNumQuotes && !q.sActionData && !q.usGoToGridNo) continue;
			std::printf("[co-op entry test] npc-record 101#%u flags=%u reqItem=%d reqGrid=%d factTrue=%u factFalse=%u approach=%u "
				"quote=%u+%u trigger=%u#%u setFact=%u gift=%u goto=%d action=%d\n", r, unsigned(q.fFlags), int(q.sRequiredItem),
				int(q.sRequiredGridNo), unsigned(q.usFactMustBeTrue), unsigned(q.usFactMustBeFalse), unsigned(q.ubApproachRequired),
				unsigned(q.ubQuoteNum), unsigned(q.ubNumQuotes), unsigned(q.ubTriggerNPC), unsigned(q.ubTriggerNPCRec),
				unsigned(q.usSetFactTrue), unsigned(q.usGiftItem), int(q.usGoToGridNo), int(q.sActionData));
		}
		std::fflush(stdout);
	}
	// Omerta opening facts on change (letter, lead, basement, Miguel), fixture-only.
	{
		static std::string lastFacts;
		std::string facts;
		for (const unsigned fact : {13u, 14u, 15u, 16u, 19u, 20u, 22u, 23u, 25u})
			facts += " " + std::to_string(fact) + "=" + std::to_string(gubFact[fact] ? 1 : 0);
		if (facts != lastFacts) { lastFacts = facts; std::printf("[co-op entry test] facts%s\n", facts.c_str()); std::fflush(stdout); }
	}
	static std::string last;
	char line[700];
	char quote[200] = {};
	std::snprintf(quote, sizeof(quote), "%ls", gTalkPanel.zQuoteStr);
	std::snprintf(line, sizeof(line), "panel=%u dialogue=%u queue-empty=%u engaged=%u paused=%u char=%u quote=%.120s",
		gfInTalkPanel, DialogueActive(), DialogueQueueIsEmpty(), (gTacticalStatus.uiFlags & ENGAGED_IN_CONV) != 0,
		GamePaused(), gTalkPanel.ubCharNum, quote);
	if (last != line) { last = line; std::printf("[co-op talk test] %s\n", line); std::fflush(stdout); }
}

// Fixture-only (JA2_COOP_ENTRY_MILITIA_ATTACK=held|promoted|defeated|army, starter-victory
// mode): once the players are back on the worldless map, B9 becomes a player-
// held wilderness sector that only militia defend and an army group sets out
// from C9 to attack it. The ordinary clock and arrival rules do the rest.
// Fixture-only: "knockout-trigger.txt" (written by the probe, "<slot>
// <incarnation>") knocks that merc unconscious through the stock damage path,
// as blood loss would, and logs its health. One trigger per run.
void PollKnockOutTrigger()
{
	static bool done = false;
	const std::filesystem::path trigger("knockout-trigger.txt");
	if (done || !gfProgramIsRunning || !IsJa2TacticalWorldLoaded() || !std::filesystem::exists(trigger)) return;
	done = true;
	unsigned slot = 0, incarnation = 0;
	bool parsed = false; // slot 0 is a real merc slot
	if (FILE* file = std::fopen("knockout-trigger.txt", "r"))
	{
		parsed = std::fscanf(file, "%u %u", &slot, &incarnation) == 2;
		std::fclose(file);
	}
	std::error_code ignored;
	std::filesystem::rename(trigger, "knockout-trigger.consumed", ignored);
	TacticalActor* merc = parsed ? ResolveJa2TacticalEntity(TacticalEntityId{static_cast<std::uint16_t>(slot), static_cast<std::uint32_t>(incarnation)}) : nullptr;
	if (!merc || merc->vitals().health() < OKLIFE)
	{
		std::printf("[co-op entry test] knock-out refused: actor=%u:%u\n", slot, incarnation);
		std::fflush(stdout);
		return;
	}
	const INT16 loss = INT16(merc->vitals().health() - (OKLIFE - 1));
	(void)TacticalActorDamageResolution::takeDamage(*merc, 0, loss, 0, TAKE_DAMAGE_BLOODLOSS, NOBODY,
		merc->position().gridNo(), 0, false);
	std::printf("[co-op entry test] knocked out: actor=%u:%u; health=%d\n", slot, incarnation,
		int(merc->vitals().health()));
	std::fflush(stdout);
}

// Fixture-only: "climb-trigger.txt" ("<slot> <incarnation>") moves that merc
// (on the ground, in a calm sector) to the nearest free tile where the stock
// roof search finds a roof to climb, and logs it. The climb itself is the
// player's J through the shipping controller. One trigger per run.
void PollClimbTrigger()
{
	static bool done = false;
	const std::filesystem::path trigger("climb-trigger.txt");
	if (done || !gfProgramIsRunning || !IsJa2TacticalWorldLoaded() || !std::filesystem::exists(trigger)) return;
	done = true;
	unsigned slot = 0, incarnation = 0;
	bool parsed = false; // slot 0 is a real merc slot
	if (FILE* file = std::fopen("climb-trigger.txt", "r"))
	{
		parsed = std::fscanf(file, "%u %u", &slot, &incarnation) == 2;
		std::fclose(file);
	}
	std::error_code ignored;
	std::filesystem::rename(trigger, "climb-trigger.consumed", ignored);
	TacticalActor* merc = parsed ? ResolveJa2TacticalEntity(TacticalEntityId{static_cast<std::uint16_t>(slot), static_cast<std::uint32_t>(incarnation)}) : nullptr;
	INT32 site = NOWHERE;
	if (merc && merc->position().level() == 0 && !IsJa2TacticalCombatActive())
	{
		const INT32 origin = merc->position().gridNo();
		const INT32 columns = WORLD_COLS;
		for (INT32 radius = 1; radius <= 40 && site == NOWHERE; ++radius)
			for (INT32 dy = -radius; dy <= radius && site == NOWHERE; ++dy)
				for (INT32 dx = -radius; dx <= radius && site == NOWHERE; ++dx)
				{
					if (std::abs(dx) != radius && std::abs(dy) != radius) continue;
					const INT32 row = origin / columns + dy, column = origin % columns + dx;
					if (row < 0 || column < 0 || row >= WORLD_ROWS || column >= columns) continue;
					const INT32 grid = row * columns + column;
					INT8 direction = 0;
					if (!TileIsOutOfBounds(grid) && NewOKDestination(merc, grid, TRUE, 0) &&
						FindHeigherLevel(merc, grid, merc->position().direction(), &direction))
						site = grid;
				}
	}
	if (site == NOWHERE || !TeleportSoldier(merc, site, TRUE))
	{
		std::printf("[co-op entry test] climb site refused: actor=%u:%u; found=%d; grid=%d; level=%d; combat=%d\n",
			slot, incarnation, int(site), merc ? int(merc->position().gridNo()) : -1,
			merc ? int(merc->position().level()) : -1, IsJa2TacticalCombatActive() ? 1 : 0);
		std::fflush(stdout);
		return;
	}
	std::printf("[co-op entry test] climb site: actor=%u:%u; grid=%d\n", slot, incarnation, int(site));
	std::fflush(stdout);
}

// Fixture-only: "melee-trigger.txt" ("<slot> <incarnation> fist|knife [far]"),
// in the player's turn of a battle: that merc's hand is emptied (fist) or given
// a knife from the game data (its old hand item is set aside), the merc is put
// on a free tile next to the nearest enemy (with "far": two or three tiles
// from an enemy it then sees, where stock's melee walks it up first and the
// walk and strike are affordable), facing it, and looks. The stab or punch is
// the player's through the shipping client.
void PollMeleeTrigger()
{
	static bool done = false;
	const std::filesystem::path trigger("melee-trigger.txt");
	if (done || !gfProgramIsRunning || !IsJa2TacticalWorldLoaded() || !std::filesystem::exists(trigger)) return;
	done = true;
	unsigned slot = 0, incarnation = 0;
	char mode[16] = {};
	char reach[16] = {};
	bool parsed = false; // slot 0 is a real merc slot
	if (FILE* file = std::fopen("melee-trigger.txt", "r"))
	{
		const int fields = std::fscanf(file, "%u %u %15s %15s", &slot, &incarnation, mode, reach);
		parsed = fields == 3 || (fields == 4 && std::strcmp(reach, "far") == 0);
		std::fclose(file);
	}
	std::error_code ignored;
	std::filesystem::rename(trigger, "melee-trigger.consumed", ignored);
	const bool knife = std::strcmp(mode, "knife") == 0;
	const bool walkUp = std::strcmp(reach, "far") == 0;
	TacticalActor* merc = parsed ? ResolveJa2TacticalEntity(TacticalEntityId{static_cast<std::uint16_t>(slot), static_cast<std::uint32_t>(incarnation)}) : nullptr;
	const auto refuse = [&](const char* why) {
		std::printf("[co-op entry test] melee placement refused: actor=%u:%u; %s\n", slot, incarnation, why);
		std::fflush(stdout);
	};
	if (!merc || (!knife && std::strcmp(mode, "fist") != 0)) { refuse("bad trigger"); return; }
	if (!IsJa2TacticalCombatActive() || GetJa2TacticalCurrentTeam() != OUR_TEAM) { refuse("not the player's turn"); return; }
	UINT16 blade = NOTHING;
	if (knife)
		for (UINT16 item = 1; item < MAXITEMS && blade == NOTHING; ++item)
			if (Item[item].usItemClass == IC_BLADE) blade = item; // throwing knives are their own class
	if (knife && blade == NOTHING) { refuse("no knife in the game data"); return; }
	// The nearest enemy with a free neighbouring tile the stock action-grid
	// search accepts as the attacker's own.
	INT32 site = NOWHERE;
	TacticalActor* enemy = nullptr;
	INT32 nearest = INT32_MAX;
	const INT32 origin = merc->position().gridNo();
	for (SoldierID id = gTacticalStatus.Team[ENEMY_TEAM].bFirstID; id <= gTacticalStatus.Team[ENEMY_TEAM].bLastID; ++id)
	{
		auto* candidate = GetJa2SoldierRepository().resolve(id);
		if (!candidate || OK_ENEMY_MERC(candidate) == FALSE || candidate->position().level() != 0) continue;
		const INT32 distance = PythSpacesAway(origin, candidate->position().gridNo());
		if (distance >= nearest) continue;
		for (UINT8 direction = 0; direction < NUM_WORLD_DIRECTIONS; ++direction)
		{
			const INT32 grid = NewGridNo(candidate->position().gridNo(), DirectionInc(direction));
			if (grid == candidate->position().gridNo() || TileIsOutOfBounds(grid) ||
				(grid != origin && !NewOKDestination(merc, grid, TRUE, 0)))
				continue;
			nearest = distance;
			enemy = candidate;
			site = grid;
			break;
		}
	}
	if (!walkUp && (!enemy || (site != origin && !TeleportSoldier(merc, site, TRUE)))) { refuse("no free tile next to an enemy"); return; }
	OBJECTTYPE& hand = merc->inventory()[HANDPOS];
	if (hand.exists())
	{
		// Set the old hand item aside on the floor so the hand is free.
		AddItemToPool(merc->position().gridNo(), &hand, VISIBLE, merc->position().level(), 0, -1);
		DeleteObj(&hand);
	}
	if (knife)
	{
		OBJECTTYPE object;
		if (!CreateItem(blade, 100, &object)) { refuse("could not create the knife"); return; }
		hand = object;
	}
	// Stock's HandleItem search: a punch from the four straight neighbours, a
	// blade from all eight.
	const auto actionGrid = [&](TacticalActor& foe) {
		UINT8 found = 0;
		INT32 adjusted = NOWHERE;
		return knife ? FindAdjacentGridEx(merc, foe.position().gridNo(), &found, &adjusted, TRUE, FALSE, true)
			: FindAdjacentGridEx(merc, foe.position().gridNo(), &found, &adjusted, TRUE, FALSE);
	};
	const auto look = [&](TacticalActor& foe) {
		// Facing it at rest, as stock's paired direction events leave a merc:
		// a half-finished turn would hold every later move. (Stock's
		// GetDirectionToGridNoFromGridNo(a, b) points from a to b.)
		const UINT8 facing = GetDirectionFromGridNo(foe.position().gridNo(), merc);
		(void)TacticalActorOrientation::setDirection(*merc, facing);
		(void)TacticalActorOrientation::setDesiredDirection(*merc, facing);
		HandleSight(merc, SIGHT_LOOK);
		// Stock's melee cursor takes any hostile the team sees.
		return merc->awareness().opponentKnowledge()[foe.identity().id()] == SEEN_CURRENTLY ||
			gbPublicOpplist[OUR_TEAM][foe.identity().id()] == SEEN_CURRENTLY;
	};
	if (walkUp)
	{
		// The free tiles two or three steps from the enemies, those the team
		// sees now first, then nearest the merc's own tile; the first the
		// enemy is seen from (walls hide many), whose walk-up and strike the
		// merc can afford, is the site.
		const auto searchStart = std::chrono::steady_clock::now();
		enemy = nullptr;
		std::vector<std::pair<INT32, std::pair<INT32, TacticalActor*>>> sites;
		for (SoldierID id = gTacticalStatus.Team[ENEMY_TEAM].bFirstID; id <= gTacticalStatus.Team[ENEMY_TEAM].bLastID; ++id)
		{
			auto* candidate = GetJa2SoldierRepository().resolve(id);
			if (!candidate || OK_ENEMY_MERC(candidate) == FALSE || candidate->position().level() != 0) continue;
			INT16 x = 0, y = 0;
			ConvertGridNoToXY(candidate->position().gridNo(), &x, &y);
			for (INT16 dy = -3; dy <= 3; ++dy)
				for (INT16 dx = -3; dx <= 3; ++dx)
				{
					if (x + dx < 0 || y + dy < 0 || x + dx >= WORLD_COLS || y + dy >= WORLD_ROWS) continue;
					const INT32 grid = MAPROWCOLTOPOS(y + dy, x + dx);
					const INT32 steps = PythSpacesAway(grid, candidate->position().gridNo());
					if (steps < 2 || steps > 3 || (grid != origin && !NewOKDestination(merc, grid, TRUE, 0))) continue;
					const bool seenNow = gbPublicOpplist[OUR_TEAM][candidate->identity().id()] == SEEN_CURRENTLY;
					sites.push_back({(seenNow ? 0 : 1000) + PythSpacesAway(origin, grid), {grid, candidate}});
				}
		}
		std::stable_sort(sites.begin(), sites.end(),
			[](const auto& left, const auto& right) { return left.first < right.first; });
		std::size_t tried = 0;
		unsigned moved = 0, unseen = 0, unreachable = 0, beside = 0, unaffordable = 0;
		for (; tried < sites.size() && tried < 400 && !enemy; ++tried)
		{
			TacticalActor& foe = *sites[tried].second.second;
			const INT32 grid = sites[tried].second.first;
			if (grid != merc->position().gridNo() && !TeleportSoldier(merc, grid, TRUE)) continue;
			++moved;
			const bool seen = look(foe);
			const INT32 action = actionGrid(foe);
			const INT16 cost = CalcTotalAPsToAttack(merc, foe.position().gridNo(), TRUE, 0);
			if (!seen) ++unseen;
			else if (action == NOWHERE) ++unreachable;
			else if (action == grid) ++beside;
			else if (cost <= 0 || cost > merc->actionPoints().current()) ++unaffordable;
			else enemy = &foe;
		}
		std::printf("[co-op entry test] melee walk-up search: sites=%zu; tried=%zu; moved=%u; unseen=%u; "
			"unreachable=%u; beside=%u; unaffordable=%u; ms=%lld\n", sites.size(), tried, moved, unseen, unreachable,
			beside, unaffordable, static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(
				std::chrono::steady_clock::now() - searchStart).count()));
		if (!enemy) { refuse("no tile two or three steps from an enemy to walk up from"); return; }
	}
	const bool sees = look(*enemy);
	const INT32 action = actionGrid(*enemy);
	const INT16 cost = CalcTotalAPsToAttack(merc, enemy->position().gridNo(), TRUE, 0);
	const TacticalEntityId target = GetJa2TacticalEntityId(*enemy);
	std::printf("[co-op entry test] melee placed: actor=%u:%u; target=%u:%u; grid=%d; target-grid=%d; hand=%u; "
		"action-grid=%d; sees=%d; cost=%d; ap=%d\n", slot, incarnation, unsigned(target.slot),
		unsigned(target.incarnation), int(merc->position().gridNo()), int(enemy->position().gridNo()),
		unsigned(merc->inventory()[HANDPOS].exists() ? merc->inventory()[HANDPOS].usItem : NOTHING), int(action),
		sees ? 1 : 0, int(cost), int(merc->actionPoints().current()));
	std::fflush(stdout);
}

TacticalEntityId attachedLauncherHolder; // until the launcher attached for the shot below is empty

// Puts another weapon in this merc's hand for the shot below: "knife" three
// throwing knives, "rocket" a launcher of one shot, "loaded" one that takes
// rockets, with one in it, "attached" a gun with a loaded grenade launcher
// attached and chosen. Returns null, or what went wrong.
const char* GiveAimedWeapon(TacticalActor& merc, const char* kind)
{
	if (std::strcmp(kind, "attached") == 0)
	{
		for (UINT16 gun = 1; gun < gMAXITEMS_READ; ++gun)
		{
			if (Item[gun].usItemClass != IC_GUN || Weapon[Item[gun].ubClassIndex].NoSemiAuto || EXPLOSIVE_GUN(gun) ||
				!DefaultMagazine(gun)) continue;
			for (UINT16 launcher = 1; launcher < gMAXITEMS_READ; ++launcher)
			{
				if (Item[launcher].usItemClass != IC_LAUNCHER || !ItemIsGrenadeLauncher(launcher) ||
					!ValidAttachment(launcher, gun)) continue;
				for (UINT16 grenade = 1; grenade < gMAXITEMS_READ; ++grenade)
				{
					OBJECTTYPE weapon, tube, round;
					if (Item[grenade].usItemClass != IC_GRENADE || !ValidLaunchable(grenade, launcher) ||
						Explosive[Item[grenade].ubClassIndex].ubType != EXPLOSV_NORMAL) continue;
					if (!CreateItem(gun, 100, &weapon) || !CreateItem(launcher, 100, &tube) ||
						!CreateItem(grenade, 100, &round) || !weapon.AttachObject(&merc, &tube, FALSE) ||
						!weapon.AttachObject(&merc, &round, FALSE)) continue;
					merc.inventory()[HANDPOS] = weapon;
					DeleteObj(&merc.inventory()[SECONDHANDPOS]);
					merc.attackSelection().weaponMode() = WM_NORMAL;
					for (int step = 0; step < NUM_WEAPON_MODES && merc.attackSelection().weaponMode() != WM_ATTACHED_GL; ++step)
						ChangeWeaponMode(&merc);
					if (merc.attackSelection().weaponMode() != WM_ATTACHED_GL || !EnoughAmmo(&merc, FALSE, HANDPOS))
						return "the attached launcher is not ready";
					attachedLauncherHolder = GetJa2TacticalEntityId(merc);
					std::printf("[co-op entry test] weapon given: actor=%u:%u; kind=attached; item=%u; count=1; discarded=0\n",
						unsigned(GetJa2TacticalEntityId(merc).slot), unsigned(GetJa2TacticalEntityId(merc).incarnation), unsigned(gun));
					return nullptr;
				}
			}
		}
		return "no gun takes a loaded launcher";
	}
	const bool knife = std::strcmp(kind, "knife") == 0, loaded = std::strcmp(kind, "loaded") == 0;
	if (!knife && !loaded && std::strcmp(kind, "rocket") != 0) return "unknown weapon";
	OBJECTTYPE weapon;
	for (UINT16 item = 1; item < gMAXITEMS_READ && !weapon.exists(); ++item)
	{
		if (Item[item].ubCursor != TARGETCURS) continue;
		if (knife)
		{
			if (Item[item].usItemClass == IC_THROWING_KNIFE && !CreateItems(item, 100, 3, &weapon)) return "no knives";
			continue;
		}
		if (Item[item].usItemClass != IC_LAUNCHER || !ItemIsRocketLauncher(item) ||
			(ItemIsSingleShotRocketLauncher(item) != FALSE) == loaded) continue;
		if (!CreateItem(item, 100, &weapon)) return "no launcher";
		for (UINT16 rocket = 1; loaded && rocket < gMAXITEMS_READ; ++rocket)
		{
			OBJECTTYPE round;
			if (!ValidLaunchable(rocket, item)) continue;
			if (!CreateItem(rocket, 100, &round) || !weapon.AttachObject(&merc, &round, FALSE)) return "no rocket in it";
			break;
		}
	}
	if (!weapon.exists()) return "no such weapon in the game data";
	merc.inventory()[HANDPOS] = weapon;
	DeleteObj(&merc.inventory()[SECONDHANDPOS]);
	if (!EnoughAmmo(&merc, FALSE, HANDPOS)) return "the weapon is not loaded";
	// Stock takes 25 off the chance with a rocket launcher from anyone who is not
	// trained with it, which leaves a poor shot none at night.
	if (!knife && merc.identity().profile() < NUM_PROFILES)
		gMercProfiles[merc.identity().profile()].bMarksmanship = merc.statistics().marksmanship() = 95;
	std::printf("[co-op entry test] weapon given: actor=%u:%u; kind=%s; item=%u; count=%u; discarded=%u\n",
		unsigned(GetJa2TacticalEntityId(merc).slot), unsigned(GetJa2TacticalEntityId(merc).incarnation), kind,
		unsigned(weapon.usItem), unsigned(weapon.ubNumberOfObjects), unsigned(Item[weapon.usItem].discardedlauncheritem));
	return nullptr;
}

// Puts a tank of the queen's eight tiles from this merc, as stock's own cheat for
// placing an enemy does. South of the merc: the squad lands near the north edge,
// where the camera cannot go.
TacticalActor* PlaceTank(const TacticalActor& merc)
{
	const INT32 origin = merc.position().gridNo();
	INT32 site = NOWHERE;
	for (INT32 grid = WORLD_MAX - 1; grid >= 0 && site == NOWHERE; --grid)
		if (PythSpacesAway(origin, grid) == 8 && IsLocationSittable(grid, 0)) site = grid;
	TacticalActor* const tank = site == NOWHERE ? nullptr : TacticalCreateEnemyTank();
	if (!tank) return nullptr;
	auto& sector = SectorInfo[SECTOR(gWorldSectorX, gWorldSectorY)];
	++sector.ubNumTanks; ++sector.ubTanksInBattle;
	tank->deployment().strategicInsertionCode() = INSERTION_CODE_GRIDNO;
	tank->deployment().strategicInsertionData() = site;
	UpdateMercInSector(tank, gWorldSectorX, gWorldSectorY, gbWorldSectorZ);
	AllTeamsLookForAll(NO_INTERRUPTS);
	return tank;
}

// Fixture-only: "shot-trigger.txt" ("<slot> <incarnation> [knife|rocket|
// loaded|attached [tank]]"), in the player's turn of a battle: that merc, holding a gun in
// single-shot mode or the weapon named, is put on a free tile three to five tiles
// from an enemy it then sees (six to nine with a rocket), facing it, where an aimed
// shot is affordable, so the server's preview gives a real chance for the cursor's
// chance bar (slice 8). With "tank" that enemy is a tank put there first. Aiming and
// the shot are the player's through the shipping client.
void PollShotTrigger()
{
	static bool done = false;
	if (attachedLauncherHolder.valid() && IsJa2TacticalWorldLoaded())
	{
		TacticalActor* const holder = ResolveJa2TacticalEntity(attachedLauncherHolder);
		OBJECTTYPE* const gun = holder ? &holder->inventory()[HANDPOS] : nullptr;
		if (!gun || !FindLaunchableAttachment(gun, GetAttachedGrenadeLauncher(gun)))
		{
			attachedLauncherHolder = {};
			std::printf("[co-op entry test] the attached launcher is %s\n", holder ? "empty" : "gone");
			std::fflush(stdout);
		}
	}
	const std::filesystem::path trigger("shot-trigger.txt");
	if (done || !gfProgramIsRunning || !IsJa2TacticalWorldLoaded() || !std::filesystem::exists(trigger)) return;
	done = true;
	unsigned slot = 0, incarnation = 0;
	char kind[16] = {}, foes[16] = {};
	bool parsed = false; // slot 0 is a real merc slot
	if (FILE* file = std::fopen("shot-trigger.txt", "r"))
	{
		parsed = std::fscanf(file, "%u %u %15s %15s", &slot, &incarnation, kind, foes) >= 2;
		std::fclose(file);
	}
	std::error_code ignored;
	std::filesystem::rename(trigger, "shot-trigger.consumed", ignored);
	TacticalActor* merc = parsed ? ResolveJa2TacticalEntity(TacticalEntityId{static_cast<std::uint16_t>(slot), static_cast<std::uint32_t>(incarnation)}) : nullptr;
	const auto refuse = [&](const char* why) {
		std::printf("[co-op entry test] shot placement refused: actor=%u:%u; %s\n", slot, incarnation, why);
		std::fflush(stdout);
	};
	if (!merc) { refuse("bad trigger"); return; }
	if (!IsJa2TacticalCombatActive() || GetJa2TacticalCurrentTeam() != OUR_TEAM) { refuse("not the player's turn"); return; }
	if (*kind)
		if (const char* const why = GiveAimedWeapon(*merc, kind)) { refuse(why); return; }
	const bool attached = std::strcmp(kind, "attached") == 0;
	const OBJECTTYPE& hand = merc->inventory()[HANDPOS];
	if (!hand.exists() || hand.usItem >= MAXITEMS || (!*kind && Item[hand.usItem].usItemClass != IC_GUN) ||
		merc->attackSelection().weaponMode() != (attached ? WM_ATTACHED_GL : WM_NORMAL))
	{ refuse("no gun in single-shot mode in the hand"); return; }
	const TacticalActor* const tank = std::strcmp(foes, "tank") == 0 ? PlaceTank(*merc) : nullptr;
	if (*foes && !tank) { refuse("no tank"); return; }
	const bool rocket = attached || Item[hand.usItem].usItemClass == IC_LAUNCHER;
	const INT16 nearest = rocket ? 6 : 3, farthest = rocket ? 9 : 5;
	const INT32 origin = merc->position().gridNo();
	// The free tiles at that distance from the enemies, those the team sees now
	// first, then nearest the merc's own tile.
	std::vector<std::pair<INT32, std::pair<INT32, TacticalActor*>>> sites;
	for (SoldierID id = gTacticalStatus.Team[ENEMY_TEAM].bFirstID; id <= gTacticalStatus.Team[ENEMY_TEAM].bLastID; ++id)
	{
		auto* candidate = GetJa2SoldierRepository().resolve(id);
		if (!candidate || OK_ENEMY_MERC(candidate) == FALSE || candidate->position().level() != 0 ||
			(tank && candidate != tank)) continue;
		INT16 x = 0, y = 0;
		ConvertGridNoToXY(candidate->position().gridNo(), &x, &y);
		for (INT16 dy = -farthest; dy <= farthest; ++dy)
			for (INT16 dx = -farthest; dx <= farthest; ++dx)
			{
				if (x + dx < 0 || y + dy < 0 || x + dx >= WORLD_COLS || y + dy >= WORLD_ROWS) continue;
				const INT32 grid = MAPROWCOLTOPOS(y + dy, x + dx);
				const INT32 steps = PythSpacesAway(grid, candidate->position().gridNo());
				if (steps < nearest || steps > farthest || (grid != origin && !NewOKDestination(merc, grid, TRUE, 0))) continue;
				const bool seenNow = gbPublicOpplist[OUR_TEAM][candidate->identity().id()] == SEEN_CURRENTLY;
				sites.push_back({(seenNow ? 0 : 1000) + (rocket ? 100 * steps : 0) + PythSpacesAway(origin, grid),
					{grid, candidate}});
			}
	}
	std::stable_sort(sites.begin(), sites.end(),
		[](const auto& left, const auto& right) { return left.first < right.first; });
	const auto look = [&](TacticalActor& foe) {
		// Facing it at rest, as the melee placement does.
		const UINT8 facing = GetDirectionFromGridNo(foe.position().gridNo(), merc);
		(void)TacticalActorOrientation::setDirection(*merc, facing);
		(void)TacticalActorOrientation::setDesiredDirection(*merc, facing);
		// Reported to the team, as after a step: both players are shown whom the team sees.
		HandleSight(merc, SIGHT_LOOK | SIGHT_RADIO);
		return merc->awareness().opponentKnowledge()[foe.identity().id()] == SEEN_CURRENTLY;
	};
	TacticalActor* enemy = nullptr;
	std::size_t tried = 0;
	INT16 cost = 0;
	for (; tried < sites.size() && tried < 400 && !enemy; ++tried)
	{
		TacticalActor& foe = *sites[tried].second.second;
		const INT32 grid = sites[tried].second.first;
		if (grid != merc->position().gridNo() && !TeleportSoldier(merc, grid, TRUE)) continue;
		if (!look(foe)) continue;
		cost = CalcTotalAPsToAttack(merc, foe.position().gridNo(), TRUE, 0);
		if (cost > 0 && cost <= merc->actionPoints().current()) enemy = &foe;
	}
	if (!enemy) { refuse("no tile at that distance from an enemy it sees"); return; }
	const TacticalEntityId target = GetJa2TacticalEntityId(*enemy);
	std::printf("[co-op entry test] shot placed: actor=%u:%u; target=%u:%u; grid=%d; target-grid=%d; distance=%d; "
		"cost=%d; ap=%d; tried=%zu\n", slot, incarnation, unsigned(target.slot), unsigned(target.incarnation),
		int(merc->position().gridNo()), int(enemy->position().gridNo()),
		int(PythSpacesAway(merc->position().gridNo(), enemy->position().gridNo())), int(cost),
		int(merc->actionPoints().current()), tried);
	std::fflush(stdout);
}

// Fixture-only: "wound-trigger.txt" ("<slot> <incarnation>") wounds that merc
// through the stock damage path (gunfire, so it bleeds), sets its hand item
// aside and gives it a first-aid kit from the game data. Treating the wound is
// the player's. Each trigger file wounds once (it is consumed); a later one
// wounds again.
void PollWoundTrigger()
{
	const std::filesystem::path trigger("wound-trigger.txt");
	if (!gfProgramIsRunning || !IsJa2TacticalWorldLoaded() || !std::filesystem::exists(trigger)) return;
	unsigned slot = 0, incarnation = 0;
	bool parsed = false; // slot 0 is a real merc slot
	if (FILE* file = std::fopen("wound-trigger.txt", "r"))
	{
		parsed = std::fscanf(file, "%u %u", &slot, &incarnation) == 2;
		std::fclose(file);
	}
	std::error_code ignored;
	std::filesystem::rename(trigger, "wound-trigger.consumed", ignored);
	TacticalActor* merc = parsed ? ResolveJa2TacticalEntity(TacticalEntityId{static_cast<std::uint16_t>(slot), static_cast<std::uint32_t>(incarnation)}) : nullptr;
	UINT16 kit = NOTHING;
	for (UINT16 item = 1; item < MAXITEMS && kit == NOTHING; ++item)
		if (Item[item].usItemClass == IC_MEDKIT && ItemIsFirstAidKit(item)) kit = item;
	OBJECTTYPE object;
	if (!merc || merc->vitals().health() < 40 || kit == NOTHING || !CreateItem(kit, 100, &object))
	{
		std::printf("[co-op entry test] wound refused: actor=%u:%u\n", slot, incarnation);
		std::fflush(stdout);
		return;
	}
	(void)TacticalActorDamageResolution::takeDamage(*merc, 0, 15, 0, TAKE_DAMAGE_GUNFIRE, NOBODY,
		merc->position().gridNo(), 0, false);
	OBJECTTYPE& hand = merc->inventory()[HANDPOS];
	if (hand.exists())
	{
		AddItemToPool(merc->position().gridNo(), &hand, VISIBLE, merc->position().level(), 0, -1);
		DeleteObj(&hand);
	}
	hand = object;
	std::printf("[co-op entry test] wounded: actor=%u:%u; health=%d; bleeding=%d; kit=%u\n", slot, incarnation,
		int(merc->vitals().health()), int(merc->vitals().bleeding()), unsigned(kit));
	std::fflush(stdout);
}

// Fixture-only: "retreat-trigger.txt" ("all", "split" or "fallen", then the four
// mercs as "<slot> <inc>"), in the starter battle in A9 with its enemies alive.
// "all" puts the four on free tiles beside each other near the east edge. The
// others begin the players' turn of a fight and shoot the third down there; in
// "split" the fourth stays elsewhere, in a squad of their own.
// Everything after that is the players' through the shipping client.
TacticalEntityId retreatWatched{};
// Once each: the first merc is between sectors, and then A9 is no longer loaded.
void ReportRetreat()
{
	static int told = 0;
	const TacticalActor* const merc = retreatWatched.valid() && told < 2 ? ResolveJa2TacticalEntity(retreatWatched) : nullptr;
	if (!merc || (told == 0 && !merc->deployment().isBetweenSectors()) || (told == 1 && IsJa2TacticalWorldLoaded())) return;
	std::printf("[co-op entry test] retreat %s: loaded=%d; enemies=%u; held=%d; between=%d; retreated=%u; minute=%u\n",
		told ? "over" : "under way", int(IsJa2TacticalWorldLoaded()), unsigned(NumEnemiesInAnySector(9, 1, 0)),
		int(StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 1)].fEnemyControlled), int(merc->deployment().isBetweenSectors()),
		unsigned(gMercProfiles[merc->identity().profile()].records.usBattlesRetreated), unsigned(GetWorldTotalMin()));
	std::fflush(stdout);
	++told;
}

void PollRetreatTrigger()
{
	ReportRetreat();
	const std::filesystem::path trigger("retreat-trigger.txt");
	if (!gfProgramIsRunning || !IsJa2TacticalWorldLoaded() || !std::filesystem::exists(trigger)) return;
	char mode[16] = {};
	std::array<TacticalActor*, 4> mercs{};
	bool parsed = false;
	if (FILE* file = std::fopen("retreat-trigger.txt", "r"))
	{
		parsed = std::fscanf(file, "%15s", mode) == 1;
		for (auto& merc : mercs)
		{
			unsigned slot = 0, incarnation = 0;
			parsed = parsed && std::fscanf(file, "%u %u", &slot, &incarnation) == 2;
			merc = parsed ? ResolveJa2TacticalEntity(TacticalEntityId{static_cast<std::uint16_t>(slot), static_cast<std::uint32_t>(incarnation)}) : nullptr;
			parsed = parsed && merc && merc->roster().team() == OUR_TEAM && merc->roster().inSector() && merc->vitals().health() >= OKLIFE;
		}
		std::fclose(file);
	}
	std::error_code ignored;
	std::filesystem::rename(trigger, "retreat-trigger.consumed", ignored);
	const bool split = std::strcmp(mode, "split") == 0, fallen = split || std::strcmp(mode, "fallen") == 0;
	if (!parsed || (!fallen && std::strcmp(mode, "all") != 0) || gWorldSectorX != 9 || gWorldSectorY != 1 || gbWorldSectorZ ||
		!NumEnemiesInAnySector(9, 1, 0) || (IsJa2TacticalTurnBasedCombat() && GetJa2TacticalCurrentTeam() != OUR_TEAM))
	{ Finish(false, "retreat fixture needs four mercs and living enemies in A9, not in the enemies' turn"); return; }
	std::vector<INT32> band;
	for (INT32 grid = 0; grid < MAX_MAP_POS; ++grid)
		if (GridNoOnVisibleWorldTile(grid) && GridNoNearSectorExitEdge(grid, EAST_STRATEGIC_MOVE) && IsLocationSittable(grid, FALSE) &&
			WhoIsThere2(grid, 0) == NOBODY) band.push_back(grid);
	// The first tile with room beside it for the rest.
	const std::size_t leaving = split ? 3 : 4;
	std::vector<INT32> places;
	for (const INT32 first : band)
	{
		places.clear();
		for (const INT32 grid : band)
			if (places.size() < leaving && PythSpacesAway(first, grid) <= 6) places.push_back(grid);
		if (places.size() == leaving) break;
	}
	if (places.size() != leaving) { Finish(false, "retreat fixture found no room near A9's east edge"); return; }
	if (split && (AddCharacterToUniqueSquad(mercs[3]) < 0 ||
		mercs[3]->deployment().groupId() == mercs[0]->deployment().groupId() ||
		mercs[1]->deployment().groupId() != mercs[0]->deployment().groupId() ||
		mercs[2]->deployment().groupId() != mercs[0]->deployment().groupId()))
	{ Finish(false, "retreat fixture could not give the fourth merc a squad of their own"); return; }
	for (std::size_t i = 0; i < leaving; ++i)
		if (!TeleportSoldier(mercs[i], places[i], TRUE)) { Finish(false, "retreat fixture could not place a merc"); return; }
	if (fallen)
	{
		if (!IsJa2TacticalCombatActive()) EnterCombatMode(OUR_TEAM);
		(void)TacticalActorDamageResolution::takeDamage(*mercs[2], 0, static_cast<INT16>(mercs[2]->vitals().health() - 10), 0,
			TAKE_DAMAGE_GUNFIRE, NOBODY, mercs[2]->position().gridNo(), 0, false);
		mercs[2]->vitals().bleeding() = 0;
	}
	retreatWatched = GetJa2TacticalEntityId(*mercs[0]);
	std::printf("[co-op entry test] retreat seeded: mode=%s; enemies=%u; combat=%d; turns=%d; squad=%u", mode,
		unsigned(NumEnemiesInAnySector(9, 1, 0)), int(IsJa2TacticalCombatActive()), int(IsJa2TacticalTurnBasedCombat()),
		unsigned(mercs[0]->deployment().groupId()));
	for (const auto* const merc : mercs)
		std::printf("; %u:%u grid=%d life=%d squad=%u", unsigned(GetJa2TacticalEntityId(*merc).slot),
			unsigned(GetJa2TacticalEntityId(*merc).incarnation), int(merc->position().gridNo()), int(merc->vitals().health()),
			unsigned(merc->deployment().groupId()));
	std::printf("; minute=%u\n", unsigned(GetWorldTotalMin()));
	std::fflush(stdout);
}

// Fixture-only: "aid-trigger.txt" ("<medic slot> <inc> <patient slot> <inc>")
// wounds the patient through the stock damage path (gunfire, so it bleeds),
// sets the medic's hand item aside and gives the medic a first-aid kit from
// the game data (slice 10: the walk-up to a patient). Walking over and
// treating are the player's. It reports how far apart the two stand. Each
// trigger file seeds once (it is consumed).
void PollAidTrigger()
{
	const std::filesystem::path trigger("aid-trigger.txt");
	if (!gfProgramIsRunning || !IsJa2TacticalWorldLoaded() || !std::filesystem::exists(trigger)) return;
	unsigned medicSlot = 0, medicIncarnation = 0, patientSlot = 0, patientIncarnation = 0;
	bool parsed = false; // slot 0 is a real merc slot
	if (FILE* file = std::fopen("aid-trigger.txt", "r"))
	{
		parsed = std::fscanf(file, "%u %u %u %u", &medicSlot, &medicIncarnation, &patientSlot,
			&patientIncarnation) == 4;
		std::fclose(file);
	}
	std::error_code ignored;
	std::filesystem::rename(trigger, "aid-trigger.consumed", ignored);
	TacticalActor* medic = parsed ? ResolveJa2TacticalEntity(TacticalEntityId{static_cast<std::uint16_t>(medicSlot),
		static_cast<std::uint32_t>(medicIncarnation)}) : nullptr;
	TacticalActor* patient = parsed ? ResolveJa2TacticalEntity(TacticalEntityId{
		static_cast<std::uint16_t>(patientSlot), static_cast<std::uint32_t>(patientIncarnation)}) : nullptr;
	UINT16 kit = NOTHING;
	for (UINT16 item = 1; item < MAXITEMS && kit == NOTHING; ++item)
		if (Item[item].usItemClass == IC_MEDKIT && ItemIsFirstAidKit(item)) kit = item;
	OBJECTTYPE object;
	if (!medic || !patient || medic == patient || patient->vitals().health() < 40 || kit == NOTHING ||
		!CreateItem(kit, 100, &object))
	{
		std::printf("[co-op entry test] aid refused: medic=%u:%u; patient=%u:%u\n", medicSlot, medicIncarnation,
			patientSlot, patientIncarnation);
		std::fflush(stdout);
		return;
	}
	(void)TacticalActorDamageResolution::takeDamage(*patient, 0, 15, 0, TAKE_DAMAGE_GUNFIRE, NOBODY,
		patient->position().gridNo(), 0, false);
	OBJECTTYPE& hand = medic->inventory()[HANDPOS];
	if (hand.exists())
	{
		AddItemToPool(medic->position().gridNo(), &hand, VISIBLE, medic->position().level(), 0, -1);
		DeleteObj(&hand);
	}
	hand = object;
	// Part B: stock's first-aid cursor number is the begin, the walk and a
	// turn of one look or none; the probe checks it against these.
	std::printf("[co-op entry test] aid seeded: medic=%u:%u; patient=%u:%u; medic-grid=%d; patient-grid=%d; "
		"distance=%d; health=%d; bleeding=%d; kit=%u; begin=%d; look=%d\n", medicSlot, medicIncarnation,
		patientSlot, patientIncarnation, int(medic->position().gridNo()), int(patient->position().gridNo()),
		int(PythSpacesAway(medic->position().gridNo(), patient->position().gridNo())),
		int(patient->vitals().health()), int(patient->vitals().bleeding()), unsigned(kit),
		int(TacticalActorMedicalSession::beginActionPointCost(*medic)), int(GetAPsToLook(medic)));
	std::fflush(stdout);
}

// Fixture-only: "drink-trigger.txt" ("<slot> <incarnation>") tires that merc
// through the stock breath cost (DeductPoints), sets its hand item aside and
// gives it a full canteen from the game data. Drinking is the player's (U in
// the inventory). One trigger per run.
void PollDrinkTrigger()
{
	static bool done = false;
	const std::filesystem::path trigger("drink-trigger.txt");
	if (done || !gfProgramIsRunning || !IsJa2TacticalWorldLoaded() || !std::filesystem::exists(trigger)) return;
	done = true;
	unsigned slot = 0, incarnation = 0;
	bool parsed = false; // slot 0 is a real merc slot
	if (FILE* file = std::fopen("drink-trigger.txt", "r"))
	{
		parsed = std::fscanf(file, "%u %u", &slot, &incarnation) == 2;
		std::fclose(file);
	}
	std::error_code ignored;
	std::filesystem::rename(trigger, "drink-trigger.consumed", ignored);
	TacticalActor* merc = parsed ? ResolveJa2TacticalEntity(TacticalEntityId{static_cast<std::uint16_t>(slot), static_cast<std::uint32_t>(incarnation)}) : nullptr;
	UINT16 canteen = NOTHING;
	for (UINT16 item = 1; item < MAXITEMS && canteen == NOTHING; ++item)
		if (ItemIsCanteen(item) && (Item[item].usItemClass & (IC_KIT | IC_MISC))) canteen = item;
	OBJECTTYPE object;
	if (!merc || canteen == NOTHING || !CreateItem(canteen, 100, &object))
	{
		std::printf("[co-op entry test] drink refused: actor=%u:%u\n", slot, incarnation);
		std::fflush(stdout);
		return;
	}
	DeductPoints(merc, 0, 4000);
	OBJECTTYPE& hand = merc->inventory()[HANDPOS];
	if (hand.exists())
	{
		AddItemToPool(merc->position().gridNo(), &hand, VISIBLE, merc->position().level(), 0, -1);
		DeleteObj(&hand);
	}
	hand = object;
	std::printf("[co-op entry test] thirsty: actor=%u:%u; breath=%d; canteen=%u\n", slot, incarnation,
		int(merc->vitals().breath()), unsigned(canteen));
	std::fflush(stdout);
}

// Fixture-only, for the shop probe. "shop-trigger.txt" with "dealer <profile> <slot> <incarnation>"
// brings that dealer to that merc in the loaded, quiet sector, the way stock brings whoever has
// come there meanwhile (AddProfilesUsingProfileInsertionData); the goods are those the campaign
// began with. With "count <profile> <slot> <incarnation>" it says what the merc carries, how
// much money the players have and how many things the dealer has.
void PollShopTrigger()
{
	const std::filesystem::path trigger("shop-trigger.txt");
	if (!gfProgramIsRunning || !IsJa2TacticalWorldLoaded() || IsJa2TacticalCombatActive() || !std::filesystem::exists(trigger)) return;
	std::string what;
	unsigned profile = NO_PROFILE, slot = 0, incarnation = 0;
	bool parsed = false;
	{
		std::ifstream input(trigger);
		parsed = static_cast<bool>(input >> what >> profile >> slot >> incarnation);
	}
	std::error_code ignored;
	std::filesystem::rename(trigger, "shop-trigger.consumed", ignored);
	TacticalActor* const merc = parsed ? ResolveJa2TacticalEntity(TacticalEntityId{static_cast<std::uint16_t>(slot), static_cast<std::uint32_t>(incarnation)}) : nullptr;
	const INT8 dealer = parsed && profile < NUM_PROFILES ? GetArmsDealerIDFromMercID(static_cast<UINT8>(profile)) : INT8(-1);
	if (!merc || dealer < 0 || (what != "dealer" && what != "count")) { Finish(false, "bad shop trigger"); return; }
	if (what == "count")
	{
		std::map<UINT16, unsigned> carried;
		for (std::size_t pocket = 0; pocket < merc->inventory().size(); ++pocket)
			if (const OBJECTTYPE& object = merc->inventory()[pocket]; object.exists()) carried[object.usItem] += object.ubNumberOfObjects;
		unsigned goods = 0;
		for (const DEALER_SPECIAL_ITEM& stock : gArmsDealersInventory[dealer]) goods += stock.object.ubNumberOfObjects;
		std::printf("[co-op entry test] shop count: balance=%d goods=%u items=", int(LaptopSaveInfo.iCurrentBalance), goods);
		const char* between = "";
		for (const auto& item : carried)
		{
			std::printf("%s%u:%u", between, unsigned(item.first), item.second);
			between = ",";
		}
		std::printf("\n");
		std::fflush(stdout);
		return;
	}
	auto& person = gMercProfiles[profile];
	person.sSectorX = gWorldSectorX;
	person.sSectorY = gWorldSectorY;
	person.bSectorZ = gbWorldSectorZ;
	if (person.bLife <= 0) person.bLife = person.bLifeMax;
	SOLDIERCREATE_STRUCT create;
	create.initialize();
	create.bTeam = CIV_TEAM;
	create.ubProfile = static_cast<UINT8>(profile);
	create.sSectorX = gWorldSectorX;
	create.sSectorY = gWorldSectorY;
	create.bSectorZ = gbWorldSectorZ;
	SoldierID id;
	TacticalActor* const keeper = TacticalCreateSoldier(&create, &id);
	if (!keeper) { Finish(false, "the shop's dealer could not be made"); return; }
	keeper->deployment().strategicInsertionCode() = INSERTION_CODE_GRIDNO;
	keeper->deployment().strategicInsertionData() = merc->position().gridNo();
	UpdateMercInSector(keeper, gWorldSectorX, gWorldSectorY, gbWorldSectorZ);
	const TacticalEntityId identity = GetJa2TacticalEntityId(*keeper);
	std::printf("[co-op entry test] shop dealer: profile=%u dealer=%d actor=%u:%u grid=%d\n", profile, int(dealer),
		unsigned(identity.slot), unsigned(identity.incarnation), int(keeper->position().gridNo()));
	std::fflush(stdout);
}

// Fixture-only: "contract-trigger.txt" ("<slot> <incarnation>") moves that AIM
// merc's contract end to one game minute from now, so it ends while the
// players are in the sector (a week of play compressed into a minute).
void PollContractTrigger()
{
	static bool done = false;
	const std::filesystem::path trigger("contract-trigger.txt");
	if (done || !gfProgramIsRunning || !std::filesystem::exists(trigger)) return;
	done = true;
	unsigned slot = 0, incarnation = 0;
	bool parsed = false; // slot 0 is a real merc slot
	if (FILE* file = std::fopen("contract-trigger.txt", "r"))
	{
		parsed = std::fscanf(file, "%u %u", &slot, &incarnation) == 2;
		std::fclose(file);
	}
	std::error_code ignored;
	std::filesystem::rename(trigger, "contract-trigger.consumed", ignored);
	TacticalActor* merc = parsed ? ResolveJa2TacticalEntity(TacticalEntityId{static_cast<std::uint16_t>(slot), static_cast<std::uint32_t>(incarnation)}) : nullptr;
	if (!merc || merc->employment().mercenaryType() != MERC_TYPE__AIM_MERC)
	{
		std::printf("[co-op entry test] contract refused: actor=%u:%u\n", slot, incarnation);
		std::fflush(stdout);
		return;
	}
	merc->employment().endTime() = static_cast<INT32>(GetWorldTotalMin()) + 1;
	std::printf("[co-op entry test] contract ends soon: actor=%u:%u; end=%d; now=%u\n", slot, incarnation,
		int(merc->employment().endTime()), unsigned(GetWorldTotalMin()));
	std::fflush(stdout);
}

// Drassen (B13-D13, a militia-training town in the 1.13 data) becomes
// player-held through the stock liberation call, loyal and with volunteers.
void LiberateDrassen()
{
	for (UINT8 row = 2; row <= 4; ++row)
	{
		auto& info = SectorInfo[SECTOR(13, row)];
		info.ubGarrisonID = NO_GARRISON;
		info.ubNumAdmins = info.ubNumTroops = info.ubNumElites = info.ubNumTanks = info.ubNumJeeps = info.ubNumRobots = 0;
		StrategicMap[CALCULATE_STRATEGIC_INDEX(13, row)].fEnemyControlled = FALSE;
		SetThisSectorAsPlayerControlled(13, row, 0, TRUE);
	}
	SetTownLoyalty(DRASSEN, 100);
	if (GetVolunteerPool() < 20) AddVolunteers(20.0f);
}

// Fixture-only (JA2_COOP_ENTRY_DRASSEN=1, starter-victory mode): once the
// players are back on the worldless map, Drassen (B13-D13, a militia-training
// town in the 1.13 data) becomes player-held through the stock liberation call
// with full loyalty and some volunteers, the largest squad is moved to D13, and
// its first merc gets the leadership the stock militia gate asks for. Training
// militia there (and paying for it) is then the players'.
void PollDrassenSeed()
{
	static bool seeded = false;
	static int lastMilitia = -1;
	if (seeded && std::getenv("JA2_COOP_ENTRY_DRASSEN"))
	{
		// Observation only: Drassen D13's militia, as the stock training adds them.
		const int militia = int(MilitiaInSectorOfRank(13, 4, GREEN_MILITIA) + MilitiaInSectorOfRank(13, 4, REGULAR_MILITIA) +
			MilitiaInSectorOfRank(13, 4, ELITE_MILITIA));
		if (militia != lastMilitia)
		{
			std::printf("[co-op entry test] drassen militia: %d; clock=%u\n", militia, GetWorldTotalSeconds());
			std::fflush(stdout);
			lastMilitia = militia;
		}
		return;
	}
	if (seeded || !std::getenv("JA2_COOP_ENTRY_DRASSEN") || !gfProgramIsRunning ||
		!GetDedicatedCoopRuntime().campaignEntered() || !IsDedicatedCoopStarterMissionMapReady() ||
		IsJa2TacticalWorldLoaded() || DedicatedCoopArrivalDecisionPending() ||
		StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 1)].fEnemyControlled || NumEnemiesInAnySector(9, 1, 0)) return;
	seeded = true;
	LiberateDrassen();
	// A session nearly done, so the first training hour completes it (the
	// stock completion runs then; patrols get no time to arrive).
	SectorInfo[SECTOR(13, 4)].ubMilitiaTrainingPercentDone = 95;
	GROUP* group = nullptr;
	for (SoldierID slot = gTacticalStatus.Team[OUR_TEAM].bFirstID; slot <= gTacticalStatus.Team[OUR_TEAM].bLastID && !group; ++slot)
	{
		auto* merc = GetJa2SoldierRepository().resolve(slot);
		if (merc && merc->roster().active() && merc->vitals().health() >= OKLIFE && merc->deployment().groupId() &&
			merc->deployment().sectorX() == 9 && merc->deployment().sectorY() == 1)
			group = GetGroup(merc->deployment().groupId());
	}
	TacticalActor* const leader = group && group->pPlayerList ? ResolvePlayerGroupMember(group->pPlayerList) : nullptr;
	if (!group || group->usGroupTeam != OUR_TEAM || group->fBetweenSectors || !leader)
	{ Finish(false, "drassen fixture found no squad on the map"); return; }
	SetGroupSectorValue(13, 4, 0, group->ubGroupID);
	if (leader->statistics().leadership() < 70) leader->statistics().leadership() = 70;
	const TacticalEntityId id = GetJa2TacticalEntityId(*leader);
	std::printf("[co-op entry test] drassen seeded: group=%u; leader=%u:%u; loyalty=%u; volunteers=%d; balance=%d\n",
		unsigned(group->ubGroupID), unsigned(id.slot), unsigned(id.incarnation),
		unsigned(gTownLoyalty[DRASSEN].ubRating), int(GetVolunteerPool()), int(LaptopSaveInfo.iCurrentBalance));
	std::fflush(stdout);
	// The militia box probe (S2e, JA2_COOP_ENTRY_MILITIA_BOX=1): the squad's
	// second merc gets no leadership, so stock's militia box shows that merc's
	// Train yellow with stock's leadership box; and the leader's training
	// order without the player's yes to the unpaid fee (parameter 0) must be
	// refused before anything is charged. Stock's menu never sends an order
	// its gates refuse (S2f), so the fixture also sends the leaderless merc's
	// training with the yes: the server's own stock gate must refuse it, again
	// before anything is charged.
	if (!std::getenv("JA2_COOP_ENTRY_MILITIA_BOX")) return;
	TacticalActor* const second = group->pPlayerList->next ? ResolvePlayerGroupMember(group->pPlayerList->next) : nullptr;
	if (!second) { Finish(false, "militia box fixture found no second merc in the squad"); return; }
	second->statistics().leadership() = 0;
	const TacticalEntityId leaderless = GetJa2TacticalEntityId(*second);
	const INT32 before = LaptopSaveInfo.iCurrentBalance;
	constexpr auto TrainMilitia = static_cast<std::uint8_t>(DedicatedCoopAssignmentKind::TrainMilitia);
	const auto unagreed = ApplyDedicatedCoopAssignment(id, TrainMilitia, 0);
	const auto refused = ApplyDedicatedCoopAssignment(leaderless, TrainMilitia, 1);
	std::printf("[co-op entry test] militia box seeded: leaderless=%u:%u; unagreed=%u; assignment=%d; charged=%d; fee=%d; "
		"refused=%u; refused_assignment=%d\n",
		unsigned(leaderless.slot), unsigned(leaderless.incarnation), unsigned(unagreed), int(leader->assignment().current()),
		int(before - LaptopSaveInfo.iCurrentBalance), int(DedicatedCoopMilitiaTrainingCost(leader)), unsigned(refused),
		int(second->assignment().current()));
	std::fflush(stdout);
}

// Fixture-only (JA2_COOP_ENTRY_HURT_MERC=1, starter-victory mode): once the
// players are back on the worldless map, the last merc of A9's squad lies
// unconscious, as after a battle that went badly: stock refuses to let the
// squad travel with them.
void PollHurtMercSeed()
{
	static bool seeded = false;
	if (seeded || !std::getenv("JA2_COOP_ENTRY_HURT_MERC") || !gfProgramIsRunning ||
		!GetDedicatedCoopRuntime().campaignEntered() || !IsDedicatedCoopStarterMissionMapReady() ||
		IsJa2TacticalWorldLoaded() || DedicatedCoopArrivalDecisionPending() ||
		StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 1)].fEnemyControlled || NumEnemiesInAnySector(9, 1, 0)) return;
	for (GROUP* group = gpGroupList; group; group = group->next)
	{
		if (group->usGroupTeam != OUR_TEAM || group->fVehicle || group->ubSectorX != 9 || group->ubSectorY != 1 ||
			group->ubGroupSize < 2) continue;
		PLAYERGROUP* last = group->pPlayerList;
		while (last && last->next) last = last->next;
		TacticalActor* const actor = last ? ResolvePlayerGroupMember(last) : nullptr;
		if (!actor) continue;
		seeded = true;
		actor->vitals().health() = OKLIFE - 5;
		actor->vitals().bleeding() = 0;
		const TacticalEntityId id = GetJa2TacticalEntityId(*actor);
		std::printf("[co-op entry test] hurt merc seeded: actor=%u:%u; life=%d; squad=%u\n", unsigned(id.slot),
			unsigned(id.incarnation), int(actor->vitals().health()), unsigned(group->ubGroupSize));
		std::fflush(stdout);
		return;
	}
}

// Fixture-only (JA2_COOP_ENTRY_SHOP=1, starter-victory mode): once the players
// are back on the worldless map, Bobby Ray's site is open as after the airport
// was taken, and one parcel with the first thing of his shelf is on its way to
// the first place in the country.
void PollShopSeed()
{
	static bool seeded = false;
	if (seeded || !std::getenv("JA2_COOP_ENTRY_SHOP") || !gfProgramIsRunning ||
		!GetDedicatedCoopRuntime().campaignEntered() || !IsDedicatedCoopStarterMissionMapReady() ||
		IsJa2TacticalWorldLoaded() || DedicatedCoopArrivalDecisionPending() ||
		StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 1)].fEnemyControlled || NumEnemiesInAnySector(9, 1, 0)) return;
	seeded = true;
	LaptopSaveInfo.fBobbyRSiteCanBeAccessed = TRUE;
	std::vector<BobbyRayPurchaseStruct> cart(BobbyRayCommerceModel::PurchaseCapacity);
	for (UINT16 place = 0; place < LaptopSaveInfo.usInventoryListLength[BOBBY_RAY_NEW] && !cart[0].ubNumberPurchased; ++place)
		if (LaptopSaveInfo.BobbyRayInventory[place].ubQtyOnHand)
		{
			cart[0].usItemIndex = LaptopSaveInfo.BobbyRayInventory[place].usItemIndex;
			cart[0].usBobbyItemIndex = place;
			cart[0].ubNumberPurchased = 1;
			cart[0].bItemQuality = 100;
		}
	UINT16 home = 0;
	for (const DestinationStruct& destination : gPostalService.LookupDestinationList())
		if (!home && destination.ubMapX && destination.ubMapY) home = destination.usID;
	if (!cart[0].ubNumberPurchased || !home || !AddNewBobbyRShipment(cart.data(), home, 0, TRUE, 0))
	{ Finish(false, "shop fixture sent no parcel"); return; }
	std::printf("[co-op entry test] shop seeded: item=%u; to=%u; new=%u; used=%u; balance=%d\n",
		unsigned(cart[0].usItemIndex), unsigned(home), unsigned(LaptopSaveInfo.usInventoryListLength[BOBBY_RAY_NEW]),
		unsigned(LaptopSaveInfo.usInventoryListLength[BOBBY_RAY_USED]), int(LaptopSaveInfo.iCurrentBalance));
	std::fflush(stdout);
}

// Fixture-only (JA2_COOP_ENTRY_REPAIR=1, starter-victory mode): once the
// players are back on the worldless map, the first healthy A9 merc with a gun
// in hand gets a toolkit, the mechanical skill the stock repair rate wants and
// a slightly worn gun, so a players' Repair order finishes within a few game
// hours and the stock "assignment done" update follows.
void PollRepairSeed()
{
	static bool seeded = false;
	if (seeded || !std::getenv("JA2_COOP_ENTRY_REPAIR") || !gfProgramIsRunning ||
		!GetDedicatedCoopRuntime().campaignEntered() || !IsDedicatedCoopStarterMissionMapReady() ||
		IsJa2TacticalWorldLoaded() || DedicatedCoopArrivalDecisionPending() ||
		StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 1)].fEnemyControlled || NumEnemiesInAnySector(9, 1, 0)) return;
	// Prefer a merc with a free second hand, where the toolkit always fits.
	TacticalActor* merc = nullptr;
	for (int pass = 0; pass < 2 && !merc; ++pass)
		for (SoldierID slot = gTacticalStatus.Team[OUR_TEAM].bFirstID; slot <= gTacticalStatus.Team[OUR_TEAM].bLastID && !merc; ++slot)
		{
			auto* actor = GetJa2SoldierRepository().resolve(slot);
			if (actor && actor->roster().active() && actor->vitals().health() >= OKLIFE &&
				actor->deployment().sectorX() == 9 && actor->deployment().sectorY() == 1 &&
				actor->inventory()[HANDPOS].exists() && (Item[actor->inventory()[HANDPOS].usItem].usItemClass & IC_GUN) &&
				(pass == 1 || !actor->inventory()[SECONDHANDPOS].exists()))
				merc = actor;
		}
	if (!merc) return;
	seeded = true;
	OBJECTTYPE kit;
	if (!CreateItem(TOOLKIT, 100, &kit)) { Finish(false, "repair fixture could not create a toolkit"); return; }
	// Starter mercs carry no load-bearing gear, so the second hand is the only
	// free spot: whatever it holds goes to A9's stock sector stash first.
	if (merc->inventory()[SECONDHANDPOS].exists() &&
		!AddItemsToUnLoadedSector(9, 1, 0, merc->position().gridNo(), 1, &merc->inventory()[SECONDHANDPOS], 0,
			WORLD_ITEM_REACHABLE, 0, VISIBLE, FALSE))
	{ Finish(false, "repair fixture could not stash the second-hand item"); return; }
	merc->inventory()[SECONDHANDPOS] = kit;
	if (merc->statistics().mechanical() < 60) merc->statistics().mechanical() = 60;
	merc->inventory()[HANDPOS][0]->data.objectStatus = 85;
	const TacticalEntityId id = GetJa2TacticalEntityId(*merc);
	std::printf("[co-op entry test] repair seeded: actor=%u:%u; gun=%u; status=%d; toolkit=%d\n",
		unsigned(id.slot), unsigned(id.incarnation), unsigned(merc->inventory()[HANDPOS].usItem),
		int(merc->inventory()[HANDPOS][0]->data.objectStatus), int(FindToolkit(merc)));
	std::fflush(stdout);
}

// Fixture-only (JA2_COOP_ENTRY_AIM_LANDING=map|beside|battle|battle-pending;
// starter-victory mode, battle-pending in any): a hired AIM merc's landing
// comes due while players are in a sector (wall 4). The hire is seeded; the
// hiring probe proves the players' hire.
//   map:    hired on the worldless map after the starter victory, landing in
//           A9. Once A9 is loaded again and quiet for five seconds, the landing
//           moves to the next game minute, and the pending contract end with it
//           as stock's HireMerc computes it (a day to arrive, then the days,
//           ending at the landing's hour).
//   beside: the same, with the landing zone in a quiet sector next to A9 that
//           is first made friendly, so the merc lands beside the loaded A9.
//   battle: hired during the starter battle with stock's HireMerc (no laptop
//           in a battle), landing in A9, due at the next clock second: the
//           battle runs the campaign clock only in real time, until a sighting
//           turns it turn-based.
//   battle-pending: hired as in battle, also once the battle has begun, but due
//           a day later: the merc is still on the way when the server stops in
//           the battle and saves it (the battle resume probe's --pending-hire).
// The balance and both ledgers are reported at the hire, each time the server
// books the landing again (a wait), and once the merc has landed together with
// their values just before the landing could come due: neither a wait nor the
// landing itself may change any of them.
void PollAimLandingSeed()
{
	static int stage = 0;
	static TacticalEntityId hired{};
	static std::chrono::steady_clock::time_point calmSince{};
	const char* const mode = std::getenv("JA2_COOP_ENTRY_AIM_LANDING");
	if (!mode || stage < 0 || stage > 2 || !gfProgramIsRunning || !GetDedicatedCoopRuntime().campaignEntered()) return;
	// "battle-pending": hired the same way, to land a day later, so the merc is
	// still on the way when the battle is stopped and saved.
	const bool pending = std::strcmp(mode, "battle-pending") == 0;
	const bool battle = pending || std::strcmp(mode, "battle") == 0, beside = std::strcmp(mode, "beside") == 0;
	if (!battle && !beside && std::strcmp(mode, "map") != 0)
	{ stage = -1; Finish(false, "unknown aim landing mode"); return; }
	const auto ledgers = [](std::uint32_t& finance, std::uint32_t& history) {
		CampaignLedgerSnapshot financeLedger, historyLedger;
		const bool read = InspectFinanceLedger(financeLedger) == CampaignLedgerError::None &&
			InspectHistoryLedger(historyLedger) == CampaignLedgerError::None;
		finance = financeLedger.recordCount; history = historyLedger.recordCount;
		return read;
	};
	const auto delayedHires = [](UINT32 slot) {
		unsigned count = 0;
		for (const STRATEGICEVENT* event = GetStrategicEventListHead(); event; event = event->next)
			count += event->ubCallbackID == EVENT_DELAYED_HIRING_OF_MERC && event->uiParam == slot;
		return count;
	};
	std::uint32_t finance = 0, history = 0;
	// The ledgers just before the landing can come due: at the hire, again when
	// the host moves the landing, and again each time the server books it again
	// (after a battle, whose own history line comes before the map wait).
	static std::int32_t beforeBalance = 0;
	static std::uint32_t beforeFinance = 0, beforeHistory = 0;
	static bool beforeRead = false;
	static UINT32 bookedMinute = 0;
	const auto takeBefore = [&]() {
		beforeRead = ledgers(beforeFinance, beforeHistory);
		beforeBalance = LaptopSaveInfo.iCurrentBalance;
	};
	if (stage == 0)
	{
		const bool ready = battle ?
			IsJa2TacticalWorldLoaded() && gWorldSectorX == 9 && gWorldSectorY == 1 && !gbWorldSectorZ &&
				gTacticalStatus.fEnemyInSector && (pending || !IsJa2TacticalCombatActive()) && !DidGameJustStart() &&
				UsesCheckedDedicatedCoopAimArrivals() && GetCurrentScreen() == GAME_SCREEN :
			IsDedicatedCoopStarterMissionMapReady() && !IsJa2TacticalWorldLoaded() &&
				!DedicatedCoopArrivalDecisionPending() && UsesCheckedDedicatedCoopAimArrivals() &&
				!StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 1)].fEnemyControlled && !NumEnemiesInAnySector(9, 1, 0);
		if (!ready) return;
		stage = 1;
		if (beside)
		{
			// A quiet land sector next to A9, made friendly so stock keeps it as
			// the landing zone (all sectors start enemy-held).
			static const INT16 neighbours[][2] = {{9, 2}, {8, 1}, {10, 2}, {8, 2}};
			bool found = false;
			for (const auto& sector : neighbours)
				if (!NumEnemiesInAnySector(sector[0], sector[1], 0) && !SectorIsImpassable(SECTOR(sector[0], sector[1])))
				{
					StrategicMap[CALCULATE_STRATEGIC_INDEX(sector[0], sector[1])].fEnemyControlled = FALSE;
					gsMercArriveSectorX = sector[0]; gsMercArriveSectorY = sector[1];
					found = true;
					break;
				}
			if (!found) { stage = -1; Finish(false, "aim landing fixture found no quiet sector next to A9"); return; }
		}
		TacticalActor* actor = nullptr;
		UINT32 profile = 0;
		if (battle)
		{
			for (; profile < NUM_PROFILES; ++profile)
			{
				const auto& candidate = gMercProfiles[profile];
				bool held = false;
				for (SoldierID slot = gTacticalStatus.Team[OUR_TEAM].bFirstID; slot <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++slot)
				{
					const auto* other = GetJa2SoldierRepository().resolve(slot);
					held = held || (other && other->roster().active() && other->identity().profile() == profile);
				}
				if (candidate.Type == PROFILETYPE_AIM && profile != JOHN_MERC && candidate.bMercStatus == MERC_OK &&
					candidate.ubBodyType <= REGFEMALE && IsMercHireable(static_cast<UINT8>(profile)) && !held)
					break;
			}
			MERC_HIRE_STRUCT hire{};
			hire.ubProfileID = static_cast<UINT8>(profile);
			hire.iTotalContractLength = 7;
			hire.sSectorX = gsMercArriveSectorX; hire.sSectorY = gsMercArriveSectorY;
			hire.fUseLandingZoneForArrival = TRUE;
			hire.ubInsertionCode = INSERTION_CODE_ARRIVING_GAME;
			// Due at the next clock second: the battle runs the campaign clock
			// only in real time, until a sighting turns it turn-based.
			hire.uiTimeTillMercArrives = GetWorldTotalMin() + (pending ? 24 * 60 : 0);
			if (profile >= NUM_PROFILES || HireMerc(&hire) != MERC_HIRE_OK)
			{ stage = -1; Finish(false, "aim landing fixture could not hire during the battle"); return; }
			for (SoldierID slot = gTacticalStatus.Team[OUR_TEAM].bFirstID; slot <= gTacticalStatus.Team[OUR_TEAM].bLastID && !actor; ++slot)
			{
				auto* candidate = GetJa2SoldierRepository().resolve(slot);
				if (candidate && candidate->roster().active() && candidate->identity().profile() == profile) actor = candidate;
			}
		}
		else
		{
			CampaignAimHirePlan plan;
			for (; profile < 40; ++profile)
				if (PrepareCampaignAimHire({profile, 7, false}, plan) == CampaignAimHireError::None) break;
			const auto result = profile < 40 ? HireAimMercChecked({profile, 7, false}) : CampaignAimHireResult{};
			actor = result ? ResolveJa2TacticalEntity(result.actor) : nullptr;
		}
		if (!actor) { stage = -1; Finish(false, "aim landing fixture hire failed"); return; }
		hired = GetJa2TacticalEntityId(*actor);
		bookedMinute = actor->deployment().arrivalTime();
		takeBefore();
		const bool read = ledgers(finance, history);
		std::printf("[co-op entry test] aim landing hired: path=%s; actor=%u:%u; profile=%u; arrival=%u; landing=%d,%d; "
			"contract-end=%d; minute=%u; world=%d,%d,%d; enemies=%u; balance=%d; finance=%u; history=%u; ledgers=%u\n", mode,
			unsigned(hired.slot), unsigned(hired.incarnation), unsigned(profile), unsigned(actor->deployment().arrivalTime()),
			int(gsMercArriveSectorX), int(gsMercArriveSectorY), int(actor->employment().endTime()), unsigned(GetWorldTotalMin()),
			int(gWorldSectorX), int(gWorldSectorY), int(gbWorldSectorZ), unsigned(gTacticalStatus.fEnemyInSector != FALSE),
			int(LaptopSaveInfo.iCurrentBalance), unsigned(finance), unsigned(history), unsigned(read));
		std::fflush(stdout);
		if (battle) stage = pending ? 3 : 2;
		return;
	}
	TacticalActor* const actor = ResolveJa2TacticalEntity(hired);
	if (!actor) { stage = -1; Finish(false, "aim landing fixture lost the hired merc"); return; }
	if (battle && IsJa2TacticalWorldLoaded() && (IsJa2TacticalCombatActive() || gTacticalStatus.fEnemyInSector))
	{
		// Evidence only: whether the battle runs the campaign clock.
		static unsigned clockLines = 0;
		static std::chrono::steady_clock::time_point lastClockLine{};
		const auto now = std::chrono::steady_clock::now();
		if (clockLines < 12 && now - lastClockLine >= std::chrono::seconds(5))
		{
			lastClockLine = now;
			++clockLines;
			std::printf("[co-op entry test] aim landing battle clock: second=%u; paused=%u; turn-based=%u; combat=%u; "
				"enemies=%u\n", unsigned(GetWorldTotalSeconds()), unsigned(GamePaused() != FALSE),
				unsigned(IsJa2TacticalTurnBasedCombat()), unsigned(IsJa2TacticalCombatActive()),
				unsigned(gTacticalStatus.fEnemyInSector != FALSE));
			std::fflush(stdout);
		}
	}
	if (stage == 1)
	{
		// Back in the peaceful A9 for a few seconds, as a player would be.
		if (!IsJa2TacticalWorldLoaded() || gWorldSectorX != 9 || gWorldSectorY != 1 || gbWorldSectorZ ||
			IsJa2TacticalCombatActive() || gTacticalStatus.fEnemyInSector || GetCurrentScreen() != GAME_SCREEN)
		{ calmSince = {}; return; }
		const auto now = std::chrono::steady_clock::now();
		if (calmSince == std::chrono::steady_clock::time_point{}) calmSince = now;
		if (now - calmSince < std::chrono::seconds(5)) return;
		stage = 2;
		const UINT32 slot = actor->identity().id().i;
		const UINT32 before = actor->deployment().arrivalTime();
		const UINT32 when = GetWorldTotalMin() + 1;
		DeleteStrategicEvent(EVENT_DELAYED_HIRING_OF_MERC, slot);
		actor->deployment().arrivalTime() = when;
		actor->employment().endTime() = GetMidnightOfFutureDayInMinutes(1 + actor->employment().totalLength()) +
			GetHourWhenContractDone(actor) * 60;
		const BOOLEAN added = AddStrategicEvent(EVENT_DELAYED_HIRING_OF_MERC, when, slot);
		bookedMinute = when;
		takeBefore();
		std::printf("[co-op entry test] aim landing moved: path=%s; actor=%u:%u; arrival=%u->%u; contract-end=%d; added=%u; "
			"events=%u; world=%d,%d,%d\n", mode, unsigned(hired.slot), unsigned(hired.incarnation), unsigned(before),
			unsigned(when), int(actor->employment().endTime()), unsigned(added), delayedHires(slot), int(gWorldSectorX),
			int(gWorldSectorY), int(gbWorldSectorZ));
		std::fflush(stdout);
		return;
	}
	// The server booked the landing again (it waits). Read without the map
	// wait's own query, which settles its flag: the runtime must do that.
	if (gMercProfiles[actor->identity().profile()].bMercStatus == MERC_HIRED_BUT_NOT_ARRIVED_YET &&
		actor->deployment().arrivalTime() != bookedMinute)
	{
		bookedMinute = actor->deployment().arrivalTime();
		takeBefore();
		const bool loaded = IsJa2TacticalWorldLoaded();
		std::printf("[co-op entry test] aim landing rebooked: path=%s; actor=%u:%u; arrival=%u; minute=%u; "
			"balance=%d; finance=%u; history=%u; ledgers=%u; world=%d,%d,%d; battle=%u\n", mode,
			unsigned(hired.slot), unsigned(hired.incarnation), unsigned(bookedMinute), unsigned(GetWorldTotalMin()),
			int(beforeBalance), unsigned(beforeFinance), unsigned(beforeHistory), unsigned(beforeRead),
			loaded ? int(gWorldSectorX) : 0, loaded ? int(gWorldSectorY) : 0, loaded ? int(gbWorldSectorZ) : -1,
			unsigned(loaded && (IsJa2TacticalCombatActive() || gTacticalStatus.fEnemyInSector)));
		std::fflush(stdout);
	}
	// JA2_COOP_ENTRY_AIM_LANDING_OVERDUE=1: once the landing waits on the quiet
	// map, the clock jumps past it without running events, as at the end of
	// stock's auto-bandage. A stop then saves the landing overdue.
	static bool overdue = false;
	if (!overdue && std::getenv("JA2_COOP_ENTRY_AIM_LANDING_OVERDUE") && !battle && !beside &&
		gMercProfiles[actor->identity().profile()].bMercStatus == MERC_HIRED_BUT_NOT_ARRIVED_YET &&
		actor->deployment().arrivalTime() == bookedMinute && bookedMinute > GetWorldTotalMin() &&
		!IsJa2TacticalWorldLoaded() && IsDedicatedCoopStarterMissionMapReady() && GamePaused() &&
		delayedHires(actor->identity().id().i) == 1)
	{
		overdue = true;
		const UINT32 before = GetWorldTotalMin();
		WarpGameTime((bookedMinute + 3) * NUM_SEC_IN_MIN - GetWorldTotalSeconds(), WARPTIME_NO_PROCESSING_OF_EVENTS);
		std::printf("[co-op entry test] aim landing overdue: actor=%u:%u; arrival=%u; minute=%u->%u; events=%u\n",
			unsigned(hired.slot), unsigned(hired.incarnation), unsigned(bookedMinute), unsigned(before),
			unsigned(GetWorldTotalMin()), delayedHires(actor->identity().id().i));
		std::fflush(stdout);
	}
	// Landed: out of transit, in a squad and a group, with stock's contract.
	if (actor->assignment().current() >= ON_DUTY || !actor->deployment().groupId() ||
		gMercProfiles[actor->identity().profile()].bMercStatus == MERC_HIRED_BUT_NOT_ARRIVED_YET) return;
	stage = 3;
	const bool read = ledgers(finance, history);
	std::printf("[co-op entry test] aim landing settled: path=%s; actor=%u:%u; squad=%d; group=%u; sector=%d,%d,%d; "
		"in-sector=%u; contract-end=%d; arrived-minute=%u; minute=%u; balance=%d; finance=%u; history=%u; ledgers=%u; "
		"delayed-hire-events=%u; world=%d,%d,%d; before=%d,%u,%u,%u\n", mode, unsigned(hired.slot), unsigned(hired.incarnation),
		int(actor->assignment().current()), unsigned(actor->deployment().groupId()), int(actor->deployment().sectorX()),
		int(actor->deployment().sectorY()), int(actor->deployment().sectorZ()), unsigned(actor->roster().inSector() != FALSE),
		int(actor->employment().endTime()), unsigned(actor->employment().lastContractUpdateTime()), unsigned(GetWorldTotalMin()),
		int(LaptopSaveInfo.iCurrentBalance), unsigned(finance), unsigned(history), unsigned(read),
		delayedHires(actor->identity().id().i), int(gWorldSectorX), int(gWorldSectorY), int(gbWorldSectorZ),
		int(beforeBalance), unsigned(beforeFinance), unsigned(beforeHistory), unsigned(beforeRead));
	std::fflush(stdout);
}

// Fixture-only (JA2_COOP_ENTRY_SECTOR_MARKER): "place" drops a marker item at a
// merc's feet once A9 is secured; "find:<grid>:<item>" reports, once A9 is
// loaded again (after a stop, a resume and a re-entry), whether it is still
// there. Proves the sector's own changes survive a stop in a secured sector.
void PollSectorMarker()
{
	static bool done = false;
	static std::chrono::steady_clock::time_point calmSince{};
	const char* mode = std::getenv("JA2_COOP_ENTRY_SECTOR_MARKER");
	if (done || !mode || !gfProgramIsRunning) return;
	if (!IsJa2TacticalWorldLoaded() || gWorldSectorX != 9 || gWorldSectorY != 1 || gbWorldSectorZ ||
		NumEnemiesInAnySector(9, 1, 0) || IsJa2TacticalCombatActive())
	{ calmSince = {}; return; }
	if (std::strcmp(mode, "place") == 0)
	{
		// Only once the won sector has settled into peaceful play.
		const auto now = std::chrono::steady_clock::now();
		if (calmSince == std::chrono::steady_clock::time_point{}) { calmSince = now; return; }
		if (now - calmSince < std::chrono::seconds(3)) return;
		TacticalActor* merc = nullptr;
		for (SoldierID slot = gTacticalStatus.Team[OUR_TEAM].bFirstID; slot <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++slot)
		{
			auto* actor = GetJa2SoldierRepository().resolve(slot);
			if (actor && actor->roster().active() && actor->roster().inSector() && actor->vitals().health() >= OKLIFE)
			{ merc = actor; break; }
		}
		const UINT16 marker = FIRSTAIDKIT;
		OBJECTTYPE object;
		if (!merc || !marker || !CreateItem(marker, 100, &object)) return;
		done = true;
		const INT32 grid = merc->position().gridNo();
		AddItemToPool(grid, &object, VISIBLE, merc->position().level(), 0, -1);
		std::printf("[co-op entry test] sector marker placed: grid=%d; item=%u\n", int(grid), unsigned(marker));
		std::fflush(stdout);
		return;
	}
	unsigned grid = 0, marker = 0;
	done = true;
	if (std::sscanf(mode, "find:%u:%u", &grid, &marker) != 2) return;
	bool found = false;
	for (UINT32 i = 0; i < guiNumWorldItems && !found; ++i)
		found = gWorldItems[i].fExists && gWorldItems[i].sGridNo == INT32(grid) && gWorldItems[i].object.usItem == marker;
	std::printf("[co-op entry test] sector marker %s: grid=%u; item=%u\n", found ? "found" : "missing", grid, marker);
	std::fflush(stdout);
}

// Fixture-only (JA2_COOP_ENTRY_QUEEN_DEATH=1, starter-victory mode): once A9 is
// secured for peaceful play, run the stock death handling of Deidranna as if a
// player merc had just killed her there (the finale itself is not seeded).
// Fixture-only: once the probe writes messages-trigger.txt (a line count N)
// with the players on the worldless map and readmitted after its checkpoint,
// one long line and then N short ones go through stock's ScreenMsg, one every
// 150 ms so each reaches the clients' history (the replicated log carries
// only the newest lines). The map's message list then holds more rows than it
// shows and wraps a message (S3d).
void PollMessageSeed()
{
	static int lines = -1, sent = 0;
	static std::chrono::steady_clock::time_point next{};
	if (!gfProgramIsRunning || (lines >= 0 && sent > lines)) return;
	if (lines < 0)
	{
		const std::filesystem::path trigger("messages-trigger.txt");
		if (!std::filesystem::exists(trigger) || !GetDedicatedCoopRuntime().campaignEntered() ||
			!IsDedicatedCoopStarterMissionMapReady() || IsJa2TacticalWorldLoaded() || DedicatedCoopArrivalDecisionPending())
			return;
		int count = 0;
		if (FILE* file = std::fopen("messages-trigger.txt", "r"))
		{
			if (std::fscanf(file, "%d", &count) != 1) count = 0;
			std::fclose(file);
		}
		lines = std::max(1, std::min(count, 30));
	}
	const auto now = std::chrono::steady_clock::now();
	if (now < next) return;
	next = now + std::chrono::milliseconds(150);
	if (sent == 0)
		ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"Co-op test long line: the map's message list wraps a message "
			L"wider than its column into rows, as stock's MapScreenMessage does, so this one, long enough at every "
			L"resolution, takes more than one row.");
	else
		ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_INTERFACE, L"Co-op test line %d of %d", sent, lines);
	if (++sent > lines)
	{
		std::printf("[co-op entry test] messages seeded: %d\n", lines);
		std::fflush(stdout);
	}
}

void PollQueenDeathSeed()
{
	static bool seeded = false;
	static std::chrono::steady_clock::time_point calmSince{};
	if (seeded || !std::getenv("JA2_COOP_ENTRY_QUEEN_DEATH") || !gfProgramIsRunning) return;
	if (!IsJa2TacticalWorldLoaded() || gWorldSectorX != 9 || gWorldSectorY != 1 || gbWorldSectorZ ||
		NumEnemiesInAnySector(9, 1, 0) || IsJa2TacticalCombatActive())
	{ calmSince = {}; return; }
	const auto now = std::chrono::steady_clock::now();
	if (calmSince == std::chrono::steady_clock::time_point{}) { calmSince = now; return; }
	if (now - calmSince < std::chrono::seconds(3)) return;
	TacticalActor* merc = nullptr;
	for (SoldierID slot = gTacticalStatus.Team[OUR_TEAM].bFirstID; slot <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++slot)
	{
		auto* actor = GetJa2SoldierRepository().resolve(slot);
		if (actor && actor->roster().active() && actor->roster().inSector() && actor->vitals().health() >= OKLIFE)
		{ merc = actor; break; }
	}
	if (!merc) return;
	seeded = true;
	// As the stock NPC death handling does before it calls the end-game hook.
	gMercProfiles[QUEEN].bMercStatus = MERC_IS_DEAD;
	BeginHandleDeidrannaDeath(merc, merc->position().gridNo(), merc->position().level());
	std::printf("[co-op entry test] queen death seeded\n");
	std::fflush(stdout);
}

// Fixture-only (JA2_COOP_ENTRY_CLEAR_ROUTE=1, starter-victory mode): once the
// players are back on the worldless map, B9 and C9 hold no enemies, so a
// two-leg route A9 -> B9 -> C9 meets no battle.
void PollClearRouteSeed()
{
	static bool seeded = false;
	if (seeded || !std::getenv("JA2_COOP_ENTRY_CLEAR_ROUTE") || !gfProgramIsRunning ||
		!GetDedicatedCoopRuntime().campaignEntered() || !IsDedicatedCoopStarterMissionMapReady() || IsJa2TacticalWorldLoaded() ||
		DedicatedCoopArrivalDecisionPending() || StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 1)].fEnemyControlled ||
		NumEnemiesInAnySector(9, 1, 0)) return;
	seeded = true;
	for (const UINT8 y : {UINT8(2), UINT8(3)})
	{
		auto& info = SectorInfo[SECTOR(9, y)];
		info.ubGarrisonID = NO_GARRISON;
		info.ubNumAdmins = info.ubNumTroops = info.ubNumElites = info.ubNumTanks = info.ubNumJeeps = info.ubNumRobots = 0;
		for (GROUP* group = gpGroupList; group;)
		{
			GROUP* next = group->next;
			if (group->usGroupTeam == ENEMY_TEAM && group->ubSectorX == 9 && group->ubSectorY == y) RemoveGroup(group->ubGroupID);
			group = next;
		}
	}
	std::printf("[co-op entry test] route seeded: B9 enemies=%u; C9 enemies=%u\n", unsigned(NumEnemiesInAnySector(9, 2, 0)),
		unsigned(NumEnemiesInAnySector(9, 3, 0)));
	std::fflush(stdout);
}

// Fixture-only (JA2_COOP_ENTRY_WILDERNESS_NPC=1, with JA2_COOP_ENTRY_CLEAR_ROUTE
// in starter-victory mode): once the route is clear, Gabby stands in B9 and
// Madame in C9, neither spoken to, so a squad arriving in either wilderness
// sector meets stock's "has noticed someone" notice. The line reports stock's
// own rule for both sectors (WildernessSectorWithAllProfiledNPCsNotSpokenWith,
// a blank map name, no SAM site).
void PollWildernessNpcSeed()
{
	static bool seeded = false;
	if (seeded || !std::getenv("JA2_COOP_ENTRY_WILDERNESS_NPC") || !gfProgramIsRunning ||
		!GetDedicatedCoopRuntime().campaignEntered() || !IsDedicatedCoopStarterMissionMapReady() || IsJa2TacticalWorldLoaded() ||
		DedicatedCoopArrivalDecisionPending() || NumEnemiesInAnySector(9, 2, 0) || NumEnemiesInAnySector(9, 3, 0)) return;
	seeded = true;
	const UINT8 profiles[2] = {GABBY, MADAME};
	unsigned noticed[2] = {};
	for (UINT8 y = 2; y <= 3; ++y)
	{
		MERCPROFILESTRUCT& npc = gMercProfiles[profiles[y - 2]];
		npc.sSectorX = 9; npc.sSectorY = y; npc.bSectorZ = 0;
		npc.ubLastDateSpokenTo = 0;
		npc.ubMiscFlags &= ~(PROFILE_MISC_FLAG_RECRUITED | PROFILE_MISC_FLAG_EPCACTIVE);
	}
	for (UINT8 y = 2; y <= 3; ++y)
		noticed[y - 2] = WildernessSectorWithAllProfiledNPCsNotSpokenWith(9, y, 0) &&
			StrategicMap[CALCULATE_STRATEGIC_INDEX(9, y)].bNameId == BLANK_SECTOR && !IsThisSectorASAMSector(9, y, 0) ? 1u : 0u;
	std::printf("[co-op entry test] wilderness NPCs seeded: B9 noticed=%u; C9 noticed=%u; profiles=%u,%u\n",
		noticed[0], noticed[1], unsigned(profiles[0]), unsigned(profiles[1]));
	std::fflush(stdout);
}

// Fixture-only (JA2_COOP_ENTRY_THROW_ITEM=1, starter-victory mode): once A9 is
// secured for peaceful play, put a stack of three harmless thrown items from
// the game data in the first player merc's hand and pick a walkable target four
// rows away; then report when such an item lies near the target.
void PollThrowItemSeed()
{
	static bool seeded = false, landed = false;
	static UINT16 thrownItem = 0;
	static INT32 target = -1;
	static std::chrono::steady_clock::time_point calmSince{};
	if (!std::getenv("JA2_COOP_ENTRY_THROW_ITEM") || !gfProgramIsRunning) return;
	if (seeded)
	{
		if (landed || !IsJa2TacticalWorldLoaded()) return;
		for (UINT32 i = 0; i < guiNumWorldItems; ++i)
		{
			const auto& item = gWorldItems[i];
			if (item.fExists && item.object.usItem == thrownItem && PythSpacesAway(item.sGridNo, target) <= 4)
			{
				landed = true;
				std::printf("[co-op entry test] thrown item landed: grid=%d; distance=%d\n", int(item.sGridNo),
					int(PythSpacesAway(item.sGridNo, target)));
				std::fflush(stdout);
				return;
			}
		}
		return;
	}
	if (!IsJa2TacticalWorldLoaded() || gWorldSectorX != 9 || gWorldSectorY != 1 || gbWorldSectorZ ||
		NumEnemiesInAnySector(9, 1, 0) || IsJa2TacticalCombatActive())
	{ calmSince = {}; return; }
	const auto now = std::chrono::steady_clock::now();
	if (calmSince == std::chrono::steady_clock::time_point{}) { calmSince = now; return; }
	if (now - calmSince < std::chrono::seconds(3)) return;
	TacticalActor* merc = nullptr;
	for (SoldierID slot = gTacticalStatus.Team[OUR_TEAM].bFirstID; slot <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++slot)
	{
		auto* actor = GetJa2SoldierRepository().resolve(slot);
		if (actor && actor->roster().active() && actor->roster().inSector() && actor->vitals().health() >= OKLIFE &&
			!actor->position().level()) { merc = actor; break; }
	}
	if (!merc) return;
	seeded = true;
	for (UINT16 item = 1; item < MAXITEMS && !thrownItem; ++item)
		if (Item[item].usItemClass == IC_THROWN && Item[item].ubCursor == TOSSCURS) thrownItem = item;
	for (const int rows : {4, -4})
		for (const int columns : {0, 4, -4})
		{
			const INT32 candidate = merc->position().gridNo() + rows * WORLD_COLS + columns;
			if (target < 0 && candidate >= 0 && candidate < WORLD_MAX && GridNoOnVisibleWorldTile(candidate)) target = candidate;
		}
	OBJECTTYPE object;
	if (!thrownItem || target < 0 || !CreateItems(thrownItem, 100, 3, &object))
	{ Finish(false, "throw fixture found no thrown item or target"); return; }
	merc->inventory()[HANDPOS] = object;
	const auto id = GetJa2TacticalEntityId(*merc);
	std::printf("[co-op entry test] throw seeded: actor=%u:%u; item=%u; count=%u; target=%d\n", unsigned(id.slot),
		unsigned(id.incarnation), unsigned(thrownItem), unsigned(merc->inventory()[HANDPOS].ubNumberOfObjects), int(target));
	std::fflush(stdout);
}

// Fixture-only (JA2_COOP_ENTRY_BURST_WEAPON=1, starter-victory mode): once A9
// is secured for peaceful play, put a burst-capable gun from the game data in
// the first player merc's hand, so the stock weapon-mode cycle has modes to
// cycle through.
void PollBurstWeaponSeed()
{
	static bool seeded = false;
	static std::chrono::steady_clock::time_point calmSince{};
	if (seeded || !std::getenv("JA2_COOP_ENTRY_BURST_WEAPON") || !gfProgramIsRunning) return;
	if (!IsJa2TacticalWorldLoaded() || gWorldSectorX != 9 || gWorldSectorY != 1 || gbWorldSectorZ ||
		NumEnemiesInAnySector(9, 1, 0) || IsJa2TacticalCombatActive())
	{ calmSince = {}; return; }
	const auto now = std::chrono::steady_clock::now();
	if (calmSince == std::chrono::steady_clock::time_point{}) { calmSince = now; return; }
	if (now - calmSince < std::chrono::seconds(3)) return;
	TacticalActor* merc = nullptr;
	for (SoldierID slot = gTacticalStatus.Team[OUR_TEAM].bFirstID; slot <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++slot)
	{
		auto* actor = GetJa2SoldierRepository().resolve(slot);
		if (actor && actor->roster().active() && actor->roster().inSector() && actor->vitals().health() >= OKLIFE)
		{ merc = actor; break; }
	}
	if (!merc) return;
	seeded = true;
	UINT16 gun = 0;
	for (UINT16 item = 1; item < MAXITEMS && !gun; ++item)
		if (Item[item].usItemClass == IC_GUN && Weapon[Item[item].ubClassIndex].ubShotsPerBurst > 0 &&
			!Weapon[Item[item].ubClassIndex].NoSemiAuto) gun = item;
	OBJECTTYPE object;
	if (!gun || !CreateItem(gun, 100, &object)) { Finish(false, "burst weapon fixture found no burst-capable gun"); return; }
	merc->inventory()[HANDPOS] = object;
	merc->attackSelection().weaponMode() = WM_NORMAL;
	const auto id = GetJa2TacticalEntityId(*merc);
	std::printf("[co-op entry test] burst weapon seeded: actor=%u:%u; item=%u\n", unsigned(id.slot), unsigned(id.incarnation),
		unsigned(gun));
	std::fflush(stdout);
}

// Fixture-only (JA2_COOP_ENTRY_COMBAT_BURST=1, starter-victory mode): in the
// untouched starter battle, once the four player mercs are in A9 with enemies
// present, put a loaded burst-capable gun from the game data in every player
// merc's hand, set to burst. A burst spends a fixed number of rounds whether it
// hits or not, so the probe can require exactly that many on both clients.
void PollCombatBurstSeed()
{
	static bool seeded = false;
	static std::chrono::steady_clock::time_point since{};
	if (seeded || !std::getenv("JA2_COOP_ENTRY_COMBAT_BURST") || !gfProgramIsRunning) return;
	if (!IsJa2TacticalWorldLoaded() || gWorldSectorX != 9 || gWorldSectorY != 1 || gbWorldSectorZ ||
		!NumEnemiesInAnySector(9, 1, 0))
	{ since = {}; return; }
	std::vector<TacticalActor*> mercs;
	for (SoldierID slot = gTacticalStatus.Team[OUR_TEAM].bFirstID; slot <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++slot)
	{
		auto* actor = GetJa2SoldierRepository().resolve(slot);
		if (actor && actor->roster().active() && actor->roster().inSector() && actor->vitals().health() >= OKLIFE)
			mercs.push_back(actor);
	}
	if (mercs.size() < 4) { since = {}; return; }
	const auto now = std::chrono::steady_clock::now();
	if (since == std::chrono::steady_clock::time_point{}) { since = now; return; }
	if (now - since < std::chrono::seconds(2)) return;
	seeded = true;
	UINT16 gun = 0;
	for (UINT16 item = 1; item < MAXITEMS && !gun; ++item)
		if (Item[item].usItemClass == IC_GUN && Weapon[Item[item].ubClassIndex].ubShotsPerBurst > 1 &&
			!Weapon[Item[item].ubClassIndex].NoSemiAuto && !EXPLOSIVE_GUN(item) && DefaultMagazine(item)) gun = item;
	if (!gun) { Finish(false, "combat burst fixture found no burst-capable gun"); return; }
	for (auto* merc : mercs)
	{
		OBJECTTYPE object;
		if (!CreateItem(gun, 100, &object)) { Finish(false, "combat burst fixture could not create the gun"); return; }
		merc->inventory()[HANDPOS] = object;
		// Through the stock mode change, which also arms the burst counter.
		merc->attackSelection().weaponMode() = WM_NORMAL;
		for (int step = 0; step < 6 && merc->attackSelection().weaponMode() != WM_BURST; ++step) ChangeWeaponMode(merc);
		if (merc->attackSelection().weaponMode() != WM_BURST)
		{ Finish(false, "combat burst fixture: the stock mode change never reached burst"); return; }
	}
	std::printf("[co-op entry test] combat burst seeded: mercs=%zu; item=%u; burst=%u; magazine=%u\n", mercs.size(),
		unsigned(gun), unsigned(GetShotsPerBurst(&mercs[0]->inventory()[HANDPOS])),
		unsigned(mercs[0]->inventory()[HANDPOS][0]->data.gun.ubGunShotsLeft));
	std::fflush(stdout);
}

// Fixture-only (JA2_COOP_ENTRY_COMBAT_BAYONET=1, starter-victory mode): in the
// untouched starter battle, once the four player mercs are in A9 with enemies
// present and the player's turn has come, put a loaded gun from the game data
// with a blade from the game data fitted as its bayonet (stock ValidAttachment
// and AttachObject) in every player merc's hand, set to the bayonet mode
// through the stock mode change. Then put the first merc two tiles from the
// nearest enemy, with the tile between them free: the blade's walk-up there
// is affordable, so only the mode can stop a stab from two tiles away.
void PollCombatBayonetSeed()
{
	static bool seeded = false;
	static std::chrono::steady_clock::time_point since{};
	if (seeded || !std::getenv("JA2_COOP_ENTRY_COMBAT_BAYONET") || !gfProgramIsRunning) return;
	if (!IsJa2TacticalWorldLoaded() || gWorldSectorX != 9 || gWorldSectorY != 1 || gbWorldSectorZ ||
		!NumEnemiesInAnySector(9, 1, 0) || !IsJa2TacticalCombatActive() || GetJa2TacticalCurrentTeam() != OUR_TEAM)
	{ since = {}; return; }
	std::vector<TacticalActor*> mercs;
	for (SoldierID slot = gTacticalStatus.Team[OUR_TEAM].bFirstID; slot <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++slot)
	{
		auto* actor = GetJa2SoldierRepository().resolve(slot);
		if (actor && actor->roster().active() && actor->roster().inSector() && actor->vitals().health() >= OKLIFE)
			mercs.push_back(actor);
	}
	if (mercs.size() < 4) { since = {}; return; }
	const auto now = std::chrono::steady_clock::now();
	if (since == std::chrono::steady_clock::time_point{}) { since = now; return; }
	if (now - since < std::chrono::seconds(2)) return;
	seeded = true;
	UINT16 gun = 0, bayonet = 0;
	for (UINT16 item = 1; item < MAXITEMS && !bayonet; ++item)
	{
		if (Item[item].usItemClass != IC_GUN || Weapon[Item[item].ubClassIndex].NoSemiAuto || EXPLOSIVE_GUN(item) ||
			!DefaultMagazine(item)) continue;
		for (UINT16 blade = 1; blade < MAXITEMS && !bayonet; ++blade)
			if (Item[blade].usItemClass == IC_BLADE && ValidAttachment(blade, item)) { gun = item; bayonet = blade; }
	}
	if (!bayonet) { Finish(false, "combat bayonet fixture found no gun that takes a blade"); return; }
	for (auto* merc : mercs)
	{
		OBJECTTYPE object, blade;
		if (!CreateItem(gun, 100, &object) || !CreateItem(bayonet, 100, &blade))
		{ Finish(false, "combat bayonet fixture could not create the gun and blade"); return; }
		if (!object.AttachObject(nullptr, &blade, FALSE) || !IsWeaponAttached(&object, IC_BLADE))
		{ Finish(false, "combat bayonet fixture: the stock attach refused the blade"); return; }
		merc->inventory()[HANDPOS] = object;
		merc->attackSelection().weaponMode() = WM_NORMAL;
		for (int step = 0; step < NUM_WEAPON_MODES && merc->attackSelection().weaponMode() != WM_ATTACHED_BAYONET; ++step)
			ChangeWeaponMode(merc);
		if (merc->attackSelection().weaponMode() != WM_ATTACHED_BAYONET)
		{ Finish(false, "combat bayonet fixture: the stock mode change never reached the bayonet"); return; }
	}
	TacticalActor* const merc = mercs[0];
	const INT32 origin = merc->position().gridNo();
	TacticalActor* enemy = nullptr;
	INT32 site = NOWHERE;
	INT32 nearest = INT32_MAX;
	for (SoldierID id = gTacticalStatus.Team[ENEMY_TEAM].bFirstID; id <= gTacticalStatus.Team[ENEMY_TEAM].bLastID; ++id)
	{
		auto* candidate = GetJa2SoldierRepository().resolve(id);
		if (!candidate || OK_ENEMY_MERC(candidate) == FALSE || candidate->position().level() != 0) continue;
		const INT32 distance = PythSpacesAway(origin, candidate->position().gridNo());
		if (distance >= nearest) continue;
		for (UINT8 direction = 0; direction < NUM_WORLD_DIRECTIONS; ++direction)
		{
			const INT32 between = NewGridNo(candidate->position().gridNo(), DirectionInc(direction));
			const INT32 grid = NewGridNo(between, DirectionInc(direction));
			if (between == candidate->position().gridNo() || grid == between || TileIsOutOfBounds(between) ||
				TileIsOutOfBounds(grid) || !NewOKDestination(merc, between, TRUE, 0) ||
				(grid != origin && !NewOKDestination(merc, grid, TRUE, 0)))
				continue;
			nearest = distance;
			enemy = candidate;
			site = grid;
			break;
		}
	}
	if (!enemy || (site != origin && !TeleportSoldier(merc, site, TRUE)))
	{ Finish(false, "combat bayonet fixture found no free tile two tiles from an enemy"); return; }
	std::printf("[co-op entry test] combat bayonet seeded: mercs=%zu; gun=%u; bayonet=%u; mode=%d; magazine=%u\n",
		mercs.size(), unsigned(gun), unsigned(bayonet), int(merc->attackSelection().weaponMode()),
		unsigned(merc->inventory()[HANDPOS][0]->data.gun.ubGunShotsLeft));
	const auto mercId = GetJa2TacticalEntityId(*merc);
	const auto enemyId = GetJa2TacticalEntityId(*enemy);
	std::printf("[co-op entry test] combat bayonet placed: actor=%u:%u; grid=%d; enemy=%u:%u; enemy-grid=%d\n",
		unsigned(mercId.slot), unsigned(mercId.incarnation), merc->position().gridNo(), unsigned(enemyId.slot),
		unsigned(enemyId.incarnation), enemy->position().gridNo());
	std::fflush(stdout);
}

// Fixture-only (JA2_COOP_ENTRY_COMBAT_GRENADE=1, starter-victory mode): in the
// untouched starter battle, once the four player mercs are in A9 with enemies
// present, put two fragmentation grenades from the game data in every player
// merc's hand. Then report where the first one in flight was aimed (the
// thrower's stock target grid and level) and its first explosion in the world.
void PollCombatGrenadeSeed()
{
	static bool seeded = false, aimed = false, exploded = false;
	static UINT16 grenade = 0;
	static std::chrono::steady_clock::time_point since{};
	if (!std::getenv("JA2_COOP_ENTRY_COMBAT_GRENADE") || !gfProgramIsRunning) return;
	if (seeded)
	{
		if (exploded || !IsJa2TacticalWorldLoaded()) return;
		for (UINT32 slot = 0; !aimed && slot < guiNumObjectSlots && slot < NUM_OBJECT_SLOTS; ++slot)
		{
			const REAL_OBJECT& flying = ObjectSlots[slot];
			const TacticalActor* const thrower = flying.fAllocated && flying.Obj.usItem == grenade
				? GetJa2SoldierRepository().resolve(flying.ubOwner) : nullptr;
			if (thrower == nullptr) continue;
			aimed = true;
			std::printf("[co-op entry test] grenade aimed: thrower=%u; grid=%d; level=%d\n",
				unsigned(UINT16(flying.ubOwner)), int(thrower->targeting().gridNo()), int(thrower->targeting().level()));
			std::fflush(stdout);
		}
		for (const auto& explosion : gExplosionData)
			if (explosion.fAllocated && explosion.Params.usItem == grenade)
			{
				exploded = true;
				std::printf("[co-op entry test] grenade exploded: item=%u; grid=%d\n", unsigned(grenade),
					int(explosion.Params.sGridNo));
				std::fflush(stdout);
				return;
			}
		return;
	}
	if (!IsJa2TacticalWorldLoaded() || gWorldSectorX != 9 || gWorldSectorY != 1 || gbWorldSectorZ ||
		!NumEnemiesInAnySector(9, 1, 0))
	{ since = {}; return; }
	std::vector<TacticalActor*> mercs;
	for (SoldierID slot = gTacticalStatus.Team[OUR_TEAM].bFirstID; slot <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++slot)
	{
		auto* actor = GetJa2SoldierRepository().resolve(slot);
		if (actor && actor->roster().active() && actor->roster().inSector() && actor->vitals().health() >= OKLIFE)
			mercs.push_back(actor);
	}
	if (mercs.size() < 4) { since = {}; return; }
	const auto now = std::chrono::steady_clock::now();
	if (since == std::chrono::steady_clock::time_point{}) { since = now; return; }
	if (now - since < std::chrono::seconds(2)) return;
	seeded = true;
	// "launcher": a grenade launcher from the game data loaded (stock
	// AttachObject) with a launchable fragmentation grenade instead.
	const bool launcher = std::strcmp(std::getenv("JA2_COOP_ENTRY_COMBAT_GRENADE"), "launcher") == 0;
	UINT16 gun = 0;
	for (UINT16 item = 1; item < MAXITEMS && !grenade; ++item)
	{
		if (Item[item].usItemClass != IC_GRENADE || Explosive[Item[item].ubClassIndex].ubType != EXPLOSV_NORMAL ||
			Explosive[Item[item].ubClassIndex].ubDamage == 0)
			continue;
		if (!launcher)
		{
			if (Item[item].ubCursor == TOSSCURS) grenade = item;
			continue;
		}
		for (UINT16 candidate = 1; candidate < MAXITEMS && !gun; ++candidate)
			if (Item[candidate].usItemClass == IC_LAUNCHER && Item[candidate].ubCursor == TRAJECTORYCURS &&
				ItemIsGrenadeLauncher(candidate) && ValidLaunchable(item, candidate))
				gun = candidate;
		if (gun) grenade = item;
	}
	if (!grenade) { Finish(false, "combat grenade fixture found no fragmentation grenade (or launcher)"); return; }
	for (auto* merc : mercs)
	{
		OBJECTTYPE object;
		if (launcher)
		{
			OBJECTTYPE round;
			if (!CreateItem(gun, 100, &object) || !CreateItem(grenade, 100, &round) ||
				!object.AttachObject(merc, &round, FALSE))
			{ Finish(false, "combat grenade fixture could not load the launcher"); return; }
		}
		else if (!CreateItems(grenade, 100, 2, &object)) { Finish(false, "combat grenade fixture could not create grenades"); return; }
		merc->inventory()[HANDPOS] = object;
		if (launcher && EnoughAmmo(merc, FALSE, HANDPOS) == FALSE)
		{ Finish(false, "combat grenade fixture: the loaded launcher has no stock ammunition"); return; }
	}
	if (launcher)
	{
		std::printf("[co-op entry test] combat launcher seeded: mercs=%zu; launcher=%u; item=%u\n", mercs.size(),
			unsigned(gun), unsigned(grenade));
		std::fflush(stdout);
		return;
	}
	std::printf("[co-op entry test] combat grenade seeded: mercs=%zu; item=%u; count=%u\n", mercs.size(),
		unsigned(grenade), unsigned(mercs[0]->inventory()[HANDPOS].ubNumberOfObjects));
	std::fflush(stdout);
}

// Fixture-only (JA2_COOP_ENTRY_COMPLEX_ITEMS=1, starter-victory mode): once A9
// is secured for peaceful play, give the first player merc campaign loot the
// co-op inventory used to refuse: a gun from the game data with an attachment
// fitted through the stock AttachObject, a key and a grenade (stock
// AutoPlaceObject), and drop a second grenade at the merc's feet. With
// JA2_COOP_ENTRY_COMPLEX_ITEMS=walk (11.23) the second grenade lies three to
// six steps away instead, for stock's hand to walk him over.
void PollComplexItemsSeed()
{
	static bool seeded = false;
	static std::chrono::steady_clock::time_point calmSince{};
	const char* const complexItems = std::getenv("JA2_COOP_ENTRY_COMPLEX_ITEMS");
	if (seeded || !complexItems || !gfProgramIsRunning) return;
	const bool walkUp = std::strcmp(complexItems, "walk") == 0;
	if (!IsJa2TacticalWorldLoaded() || gWorldSectorX != 9 || gWorldSectorY != 1 || gbWorldSectorZ ||
		NumEnemiesInAnySector(9, 1, 0) || IsJa2TacticalCombatActive())
	{ calmSince = {}; return; }
	const auto now = std::chrono::steady_clock::now();
	if (calmSince == std::chrono::steady_clock::time_point{}) { calmSince = now; return; }
	if (now - calmSince < std::chrono::seconds(3)) return;
	TacticalActor* merc = nullptr;
	for (SoldierID slot = gTacticalStatus.Team[OUR_TEAM].bFirstID; slot <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++slot)
	{
		auto* actor = GetJa2SoldierRepository().resolve(slot);
		if (actor && actor->roster().active() && actor->roster().inSector() && actor->vitals().health() >= OKLIFE)
		{ merc = actor; break; }
	}
	if (!merc) return;
	seeded = true;
	UINT16 gunItem = 0, attachmentItem = 0;
	for (UINT16 gun = 1; gun < MAXITEMS && !attachmentItem; ++gun)
	{
		if (Item[gun].usItemClass != IC_GUN || EXPLOSIVE_GUN(gun) || !DefaultMagazine(gun)) continue;
		for (UINT16 attachment = 1; attachment < MAXITEMS && !attachmentItem; ++attachment)
			if (Item[attachment].usItemClass == IC_MISC && ValidAttachment(attachment, gun))
			{ gunItem = gun; attachmentItem = attachment; }
	}
	UINT16 keyItem = 0, grenadeItem = 0;
	for (UINT16 item = 1; item < MAXITEMS && (!keyItem || !grenadeItem); ++item)
	{
		if (!keyItem && Item[item].usItemClass == IC_KEY) keyItem = item;
		if (!grenadeItem && Item[item].usItemClass == IC_GRENADE && Item[item].ubCursor == TOSSCURS) grenadeItem = item;
	}
	OBJECTTYPE gun, attachment, key, grenade, ground;
	if (!gunItem || !keyItem || !grenadeItem || !CreateItem(gunItem, 100, &gun) || !CreateItem(attachmentItem, 100, &attachment) ||
		!CreateItem(keyItem, 100, &key) || !CreateItem(grenadeItem, 100, &grenade) || !CreateItem(grenadeItem, 100, &ground))
	{ Finish(false, "complex items fixture found no gun/attachment/key/grenade"); return; }
	key[0]->data.key.ubKeyID = 1;
	if (!gun.AttachObject(nullptr, &attachment, FALSE))
	{ Finish(false, "complex items fixture: the stock attach refused"); return; }
	unsigned attached = 0;
	for (const auto& fitted : gun[0]->attachments) if (fitted.exists()) ++attached;
	if (!attached) { Finish(false, "complex items fixture: nothing was attached"); return; }
	// The starter mercs' pockets are well filled: the stock auto-place first,
	// then any empty pocket the stock fit rule accepts.
	const auto place = [&](OBJECTTYPE& object) {
		if (AutoPlaceObject(merc, &object, FALSE)) return true;
		for (INT8 slot = BIGPOCK1POS; slot < static_cast<INT8>(merc->inventory().size()); ++slot)
			if (!merc->inventory()[slot].exists() && CanItemFitInPosition(merc, &object, slot, FALSE) &&
				PlaceObject(merc, slot, &object)) return true;
		return false;
	};
	// The fitted gun goes to the hand, as in the burst fixture; pockets that fit
	// a long gun need worn gear the starter mercs may not have.
	merc->inventory()[HANDPOS] = gun;
	for (auto* object : {&key, &grenade})
		if (!place(*object))
		{
			std::printf("[co-op entry test] complex items fixture could not place item %u\n", unsigned(object->usItem));
			Finish(false, "complex items fixture could not place the items");
			return;
		}
	// The empty pocket the stock fit rule accepts for the grounded grenade.
	int pocket = -1;
	for (INT8 slot = BIGPOCK1POS; slot < static_cast<INT8>(merc->inventory().size()) && pocket < 0; ++slot)
		if (!merc->inventory()[slot].exists() && CanItemFitInPosition(merc, &ground, slot, FALSE)) pocket = slot;
	// The walk mode's tile: empty, on his level and height, one he can walk to
	// and stand on (stock's AdjustGridNoForItemPlacement keeps it), and no exit
	// grid (a click there would be stock's exit arrow).
	const INT32 origin = merc->position().gridNo();
	const INT8 level = merc->position().level();
	INT32 groundGrid = origin;
	if (walkUp)
	{
		groundGrid = NOWHERE;
		for (INT32 steps = 3; steps <= 6 && groundGrid == NOWHERE; ++steps)
			for (INT32 dy = -steps; dy <= steps && groundGrid == NOWHERE; ++dy)
				for (INT32 dx = -steps; dx <= steps && groundGrid == NOWHERE; ++dx)
				{
					const INT32 row = origin / WORLD_COLS + dy, column = origin % WORLD_COLS + dx;
					if (std::max(std::abs(dx), std::abs(dy)) != steps || row < 0 || row >= WORLD_ROWS ||
						column < 0 || column >= WORLD_COLS) continue;
					const INT32 grid = row * WORLD_COLS + column;
					ITEM_POOL* pool = nullptr;
					EXITGRID exit;
					INT16 cost = 0;
					if (gpWorldLevelData[grid].sHeight != gpWorldLevelData[origin].sHeight ||
						GetItemPool(grid, &pool, level) || GetExitGrid(static_cast<UINT32>(grid), &exit) ||
						WhoIsThere2(grid, level) != NOBODY || !NewOKDestination(merc, grid, TRUE, level) ||
						AdjustGridNoForItemPlacement(merc, grid) != grid ||
						!PreviewPlotPathCost(*merc, grid, WALKING, cost) || cost <= 0) continue;
					groundGrid = grid;
				}
		if (groundGrid == NOWHERE)
		{ Finish(false, "complex items fixture found no tile for the grenade a few steps away"); return; }
	}
	AddItemToPool(groundGrid, &ground, VISIBLE, level, 0, -1);
	const auto id = GetJa2TacticalEntityId(*merc);
	std::printf("[co-op entry test] complex items seeded: actor=%u:%u; gun=%u; attachment=%u; attached=%u; key=%u; grenade=%u; "
		"pocket=%d; grid=%d; ground-grid=%d\n", unsigned(id.slot), unsigned(id.incarnation), unsigned(gunItem),
		unsigned(attachmentItem), attached, unsigned(keyItem), unsigned(grenadeItem), pocket, origin, groundGrid);
	std::fflush(stdout);
}

// Fixture-only (JA2_COOP_ENTRY_ATTACH=1, starter-victory mode): once A9 is
// secured for peaceful play, put a gun from the game data in the first player
// merc's hand and an attachment it accepts (stock ValidAttachment) in a pocket
// the stock fit rule allows; then report when the gun really carries it.
void PollAttachSeed()
{
	static bool seeded = false, fitted = false;
	static TacticalEntityId mercId{};
	static UINT16 gunItem = 0, attachmentItem = 0;
	static std::chrono::steady_clock::time_point calmSince{};
	if (!std::getenv("JA2_COOP_ENTRY_ATTACH") || !gfProgramIsRunning) return;
	if (seeded)
	{
		TacticalActor* merc = fitted || !IsJa2TacticalWorldLoaded() ? nullptr : ResolveJa2TacticalEntity(mercId);
		if (!merc || merc->inventory()[HANDPOS].usItem != gunItem) return;
		for (const auto& attached : merc->inventory()[HANDPOS][0]->attachments)
			if (attached.exists() && attached.usItem == attachmentItem)
			{
				fitted = true;
				std::printf("[co-op entry test] attachment fitted: gun=%u; attachment=%u; ap=%d\n", unsigned(gunItem),
					unsigned(attachmentItem), int(merc->actionPoints().current()));
				std::fflush(stdout);
				return;
			}
		return;
	}
	if (!IsJa2TacticalWorldLoaded() || gWorldSectorX != 9 || gWorldSectorY != 1 || gbWorldSectorZ ||
		NumEnemiesInAnySector(9, 1, 0) || IsJa2TacticalCombatActive())
	{ calmSince = {}; return; }
	const auto now = std::chrono::steady_clock::now();
	if (calmSince == std::chrono::steady_clock::time_point{}) { calmSince = now; return; }
	if (now - calmSince < std::chrono::seconds(3)) return;
	TacticalActor* merc = nullptr;
	for (SoldierID slot = gTacticalStatus.Team[OUR_TEAM].bFirstID; slot <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++slot)
	{
		auto* actor = GetJa2SoldierRepository().resolve(slot);
		if (actor && actor->roster().active() && actor->roster().inSector() && actor->vitals().health() >= OKLIFE)
		{ merc = actor; break; }
	}
	if (!merc) return;
	seeded = true;
	for (UINT16 gun = 1; gun < MAXITEMS && !attachmentItem; ++gun)
	{
		if (Item[gun].usItemClass != IC_GUN || EXPLOSIVE_GUN(gun) || !DefaultMagazine(gun)) continue;
		for (UINT16 attachment = 1; attachment < MAXITEMS && !attachmentItem; ++attachment)
			if (Item[attachment].usItemClass == IC_MISC && ValidAttachment(attachment, gun))
			{ gunItem = gun; attachmentItem = attachment; }
	}
	OBJECTTYPE gun, attachment;
	if (!attachmentItem || !CreateItem(gunItem, 100, &gun) || !CreateItem(attachmentItem, 100, &attachment))
	{ Finish(false, "attach fixture found no gun and attachment"); return; }
	merc->inventory()[HANDPOS] = gun;
	int pocket = -1;
	for (INT8 slot = BIGPOCK1POS; slot < static_cast<INT8>(merc->inventory().size()) && pocket < 0; ++slot)
		if (!merc->inventory()[slot].exists() && CanItemFitInPosition(merc, &attachment, slot, FALSE) &&
			PlaceObject(merc, slot, &attachment)) pocket = slot;
	if (pocket < 0) { Finish(false, "attach fixture could not pocket the attachment"); return; }
	mercId = GetJa2TacticalEntityId(*merc);
	std::printf("[co-op entry test] attach seeded: actor=%u:%u; gun=%u; attachment=%u; pocket=%d; hand=%u\n", unsigned(mercId.slot),
		unsigned(mercId.incarnation), unsigned(gunItem), unsigned(attachmentItem), pocket, unsigned(merc->inventory()[HANDPOS].usItem));
	std::fflush(stdout);
}

// Diagnostic-only (JA2_COOP_ENTRY_BATTLE_SAVE_DIAGNOSTIC=1, starter-victory
// mode): Phase 8.2. At an ordinary player turn of the untouched starter battle
// (turn-based combat, no pending combat action, no interrupt), digest the
// native battle, save it through the native dedicated saver (slot B scratch),
// load it back through the native loader, digest again and report every line
// that differs. Changes no production policy; ends the test host afterwards.
std::vector<std::string> NativeBattleDigest()
{
	std::vector<std::string> lines;
	char line[512];
	std::snprintf(line, sizeof line, "turn team=%d combat=%d turn-based=%d pending=%u world=%u sector=%d,%d,%d",
		int(GetJa2TacticalCurrentTeam()), int(IsJa2TacticalCombatActive()), int(IsJa2TacticalTurnBasedCombat()),
		unsigned(GetJa2PendingTacticalCombatActions()), unsigned(IsJa2TacticalWorldLoaded()), int(gWorldSectorX),
		int(gWorldSectorY), int(gbWorldSectorZ));
	lines.emplace_back(line);
	const auto rng = GetGameSimulationRandomSource()->checkpoint();
	std::snprintf(line, sizeof line, "rng state=%llu raw=%llu", static_cast<unsigned long long>(rng.state),
		static_cast<unsigned long long>(rng.rawValuesGenerated));
	lines.emplace_back(line);
	std::snprintf(line, sizeof line, "clock seconds=%u", unsigned(GetWorldTotalSeconds()));
	lines.emplace_back(line);
	std::snprintf(line, sizeof line, "reinforcements turn=%u enemy=%u/%u militia=%u/%u", unsigned(guiTurnCnt),
		unsigned(guiReinforceTurn), unsigned(guiArrived), unsigned(guiMilitiaReinforceTurn), unsigned(guiMilitiaArrived));
	lines.emplace_back(line);
	unsigned schedules = 0, temporary = 0;
	for (const SCHEDULENODE* schedule = gpScheduleList; schedule; schedule = schedule->next)
	{
		++schedules;
		if (schedule->usFlags & SCHEDULE_FLAGS_TEMPORARY) ++temporary;
	}
	std::snprintf(line, sizeof line, "schedules total=%u temporary=%u", schedules, temporary);
	lines.emplace_back(line);
	for (UINT32 slot = 0; slot < GetJa2SoldierRepository().capacity(); ++slot)
	{
		const TacticalActor* actor = GetJa2SoldierRepository().resolve(slot);
		if (!actor || !actor->roster().active() || !actor->roster().inSector()) continue;
		std::snprintf(line, sizeof line, "actor %u profile=%u team=%u grid=%d level=%d life=%d breath=%d ap=%d anim=%u dir=%u",
			unsigned(slot), unsigned(actor->identity().profile()), unsigned(actor->roster().team()),
			int(actor->position().gridNo()), int(actor->position().level()), int(actor->vitals().health()),
			int(actor->vitals().breath()), int(actor->actionPoints().current()), unsigned(actor->animationPlayback().state()),
			unsigned(actor->position().direction()));
		lines.emplace_back(line);
		// Exact motion: a merc halted mid-stride (stock fNoAPToFinishMove after a
		// sighting or interrupt) must come back on the same frame and spot.
		std::snprintf(line, sizeof line, "  actor %u motion frame=%u code=%u x=%.4f y=%.4f halted=%d path=%u/%u final=%d",
			unsigned(slot), unsigned(actor->animationPlayback().frame()), unsigned(actor->animationPlayback().code()),
			double(actor->position().worldX()), double(actor->position().worldY()), int(actor->movement().outOfActionPoints()),
			unsigned(actor->pathing().pathIndex()), unsigned(actor->pathing().pathSize()),
			int(actor->pathing().finalDestinationGrid()));
		lines.emplace_back(line);
		// The AI plan object is a stateless wrapper rebuilt on demand, not state.
		std::snprintf(line, sizeof line, "  actor %u ai inProgress=%d action=%d next=%d",
			unsigned(slot), int(actor->aiPlanning().hasActionInProgress()), int(actor->aiPlanning().action()),
			int(actor->aiPlanning().nextAction()));
		lines.emplace_back(line);
		for (std::size_t index = 0; index < actor->inventory().size(); ++index)
		{
			const OBJECTTYPE& object = actor->inventory()[index];
			if (!object.exists()) continue;
			std::snprintf(line, sizeof line, "  actor %u slot %u item=%u count=%u status=%d shots=%u",
				unsigned(slot), unsigned(index), unsigned(object.usItem), unsigned(object.ubNumberOfObjects),
				int(object[0]->data.objectStatus), unsigned(Item[object.usItem].usItemClass == IC_GUN ? object[0]->data.gun.ubGunShotsLeft : 0));
			lines.emplace_back(line);
		}
	}
	unsigned items = 0;
	for (UINT32 i = 0; i < guiNumWorldItems; ++i)
		if (gWorldItems[i].fExists)
		{
			++items;
			std::snprintf(line, sizeof line, "ground grid=%d item=%u count=%u", int(gWorldItems[i].sGridNo),
				unsigned(gWorldItems[i].object.usItem), unsigned(gWorldItems[i].object.ubNumberOfObjects));
			lines.emplace_back(line);
		}
	std::snprintf(line, sizeof line, "ground items=%u", items);
	lines.emplace_back(line);
	return lines;
}

void PollBattleSaveDiagnostic()
{
	static bool done = false;
	static std::chrono::steady_clock::time_point since{};
	const char* const mode = std::getenv("JA2_COOP_ENTRY_BATTLE_SAVE_DIAGNOSTIC");
	if (done || !mode || !gfProgramIsRunning) return;
	// "after-halt": wait for a player merc halted mid-stride (moving animation,
	// stock no-AP-to-finish flag, no route left) before the policy decides.
	if (std::strcmp(mode, "after-halt") == 0)
	{
		bool halted = false;
		for (UINT32 slot = 0; slot < GetJa2SoldierRepository().capacity() && !halted; ++slot)
		{
			const TacticalActor* actor = GetJa2SoldierRepository().resolve(slot);
			halted = actor && actor->roster().active() && actor->roster().inSector() &&
				actor->roster().team() == gbPlayerNum && actor->movement().outOfActionPoints() &&
				(gAnimControl[actor->animationPlayback().state()].uiFlags & ANIM_MOVING) != 0 &&
				actor->pathing().pathIndex() >= actor->pathing().pathSize();
		}
		if (!halted) { since = {}; return; }
	}
	// The Phase 8.3 policy over the native readiness evidence decides when.
	static Ja2TacticalBattleCheckpointReason lastReason = Ja2TacticalBattleCheckpointReason::NotObserved;
	const auto readiness = CaptureJa2TacticalCheckpointReadiness();
	const auto reason = EvaluateJa2TacticalBattleCheckpoint(readiness);
	static std::uint32_t lastHazards = 0;
	static std::uint16_t lastBusy = UINT16_MAX;
	if ((reason != lastReason || readiness.actors.hazards != lastHazards || readiness.actors.firstBusySlot != lastBusy) &&
		IsJa2TacticalWorldLoaded())
	{
		lastReason = reason; lastHazards = readiness.actors.hazards; lastBusy = readiness.actors.firstBusySlot;
		const TacticalActor* busy = readiness.actors.firstBusySlot != UINT16_MAX
			? GetJa2SoldierRepository().resolve(readiness.actors.firstBusySlot) : nullptr;
		if (busy)
			std::printf("[co-op entry test] battle save diagnostic: ai of %u: inProgress=%d action=%d next=%d plan=%d\n",
				unsigned(readiness.actors.firstBusySlot), int(busy->aiPlanning().hasActionInProgress()),
				int(busy->aiPlanning().action()), int(busy->aiPlanning().nextAction()), int(busy->aiPlan().hasPlan()));
		std::printf("[co-op entry test] battle save diagnostic: readiness %s; team=%d; busy=%u (of %u) first=%u team=%d anim=%u; hazards=0x%x\n",
			Ja2TacticalBattleCheckpointReasonName(reason), int(readiness.turn.currentTeam), unsigned(readiness.actors.busyActors),
			unsigned(readiness.actors.inSectorActors), unsigned(readiness.actors.firstBusySlot),
			busy ? int(busy->roster().team()) : -1, busy ? unsigned(busy->animationPlayback().state()) : 0u,
			unsigned(readiness.actors.hazards));
		std::fflush(stdout);
	}
	if (reason != Ja2TacticalBattleCheckpointReason::None) { since = {}; return; }
	const auto now = std::chrono::steady_clock::now();
	if (since == std::chrono::steady_clock::time_point{}) { since = now; return; }
	if (now - since < std::chrono::seconds(3)) return;
	done = true;
	const auto before = NativeBattleDigest();
	std::printf("[co-op entry test] battle save diagnostic: digest before has %zu lines\n", before.size());
	const bool saved = SaveDedicatedCampaignGame(DedicatedCampaignSlot::B);
	const auto afterSave = NativeBattleDigest();
	const bool loaded = saved && LoadDedicatedCampaignGame(DedicatedCampaignSlot::B);
	const auto after = loaded ? NativeBattleDigest() : std::vector<std::string>{};
	std::printf("[co-op entry test] battle save diagnostic: saved=%d loaded=%d\n", int(saved), int(loaded));
	const auto report = [](const char* label, const std::vector<std::string>& left, const std::vector<std::string>& right) {
		unsigned differences = 0;
		for (std::size_t i = 0; i < std::max(left.size(), right.size()); ++i)
		{
			const std::string a = i < left.size() ? left[i] : "<none>";
			const std::string b = i < right.size() ? right[i] : "<none>";
			if (a == b) continue;
			if (differences++ < 40)
				std::printf("[co-op entry test] battle save diagnostic %s: - %s | + %s\n", label, a.c_str(), b.c_str());
		}
		std::printf("[co-op entry test] battle save diagnostic %s: %u differing lines\n", label, differences);
		return differences;
	};
	const unsigned saveChanges = report("save", before, afterSave);
	const unsigned loadChanges = loaded ? report("load", before, after) : 1;
	std::fflush(stdout);
	Finish(saved && loaded && saveChanges == 0 && loadChanges == 0,
		saved && loaded ? "battle save diagnostic compared the digests" : "battle save diagnostic could not save or load");
}

// Reports every change of the lock a fixture put on `grid`.
void ReportSeededLock(std::int32_t grid)
{
	static int lastLocked = -1;
	const DOOR* door = grid >= 0 ? FindDoorInfoAtGridNo(grid) : nullptr;
	const int locked = door ? (door->fLocked ? 1 : 0) : -1;
	if (locked == lastLocked) return;
	std::printf("[co-op entry test] seeded door locked=%d\n", locked);
	std::fflush(stdout);
	lastLocked = locked;
}

// Gives `merc` a locksmith's kit and the skill to use it, and returns the
// easiest ordinary lock in the game data: the stock lockpick roll still decides,
// but the probe need not retry for long. The kit's item number, or 0.
UINT16 EquipLocksmith(TacticalActor& merc, UINT8& lock)
{
	UINT16 kit = 0;
	for (UINT16 item = 1; item < MAXITEMS && !kit; ++item)
		if (ItemIsLocksmithKit(item)) kit = item;
	OBJECTTYPE object;
	if (!kit || !CreateItem(kit, 100, &object) || !AutoPlaceObject(&merc, &object, TRUE)) return 0;
	UINT8 difficulty = 255;
	for (UINT16 id = 0; id < NUM_LOCKS; ++id)
		if (id != LOCK_UNOPENABLE && (LockTable[id].ubLockType == LOCK_REGULAR || LockTable[id].ubLockType == LOCK_PADLOCK) &&
			LockTable[id].ubPickDifficulty < difficulty) { lock = static_cast<UINT8>(id); difficulty = LockTable[id].ubPickDifficulty; }
	// Stock's roll counts all three; with an ordinary merc ten misses in a row happen.
	merc.statistics().mechanical() = merc.statistics().wisdom() = merc.statistics().dexterity() = 100;
	std::printf("[co-op entry test] seeded lock id=%u; pick difficulty=%u\n", unsigned(lock), unsigned(difficulty));
	return kit;
}

// Fixture-only (JA2_COOP_ENTRY_LOCKED_DOOR=1, starter-victory mode): once A9
// is secured for peaceful play, lock the closed door nearest a player merc and
// give that merc a locksmith kit; log the door and the tile to stand on. The
// probe walks there and picks the lock through the shipping controller. Then
// report every change of that door's lock.
void PollLockedDoorSeed()
{
	static bool seeded = false;
	static std::int32_t doorGrid = -1;
	static std::chrono::steady_clock::time_point calmSince{};
	if (!std::getenv("JA2_COOP_ENTRY_LOCKED_DOOR") || !gfProgramIsRunning) return;
	if (seeded) { ReportSeededLock(doorGrid); return; }
	if (!IsJa2TacticalWorldLoaded() || gWorldSectorX != 9 || gWorldSectorY != 1 || gbWorldSectorZ ||
		NumEnemiesInAnySector(9, 1, 0) || IsJa2TacticalCombatActive())
	{ calmSince = {}; return; }
	const auto now = std::chrono::steady_clock::now();
	if (calmSince == std::chrono::steady_clock::time_point{}) { calmSince = now; return; }
	if (now - calmSince < std::chrono::seconds(3)) return;
	TacticalActor* merc = nullptr;
	for (SoldierID slot = gTacticalStatus.Team[OUR_TEAM].bFirstID; slot <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++slot)
	{
		auto* actor = GetJa2SoldierRepository().resolve(slot);
		if (actor && actor->roster().active() && actor->roster().inSector() && actor->vitals().health() >= OKLIFE &&
			!actor->position().level()) { merc = actor; break; }
	}
	if (!merc) return;
	seeded = true;
	DOOR* best = nullptr; INT32 bestStand = -1; INT16 bestDistance = 32767;
	for (UINT8 i = 0; i < gubNumDoors; ++i)
	{
		DOOR* door = &DoorTable[i];
		STRUCTURE* structure = FindStructure(door->sGridNo, STRUCTURE_ANYDOOR);
		STRUCTURE* base = structure ? FindBaseStructure(structure) : nullptr;
		if (!base || base->sGridNo != door->sGridNo || (base->fFlags & STRUCTURE_OPEN)) continue;
		UINT8 direction = 0;
		const INT32 stand = FindAdjacentGridEx(merc, door->sGridNo, &direction, nullptr, FALSE, TRUE);
		if (stand < 0 || stand >= WORLD_MAX) continue;
		const INT16 distance = PythSpacesAway(merc->position().gridNo(), stand);
		if (distance < bestDistance) { best = door; bestStand = stand; bestDistance = distance; }
	}
	UINT8 lock = 0;
	const UINT16 kit = best ? EquipLocksmith(*merc, lock) : 0;
	if (!kit) { Finish(false, "locked door fixture found no door, kit or inventory room"); return; }
	best->fLocked = TRUE;
	best->ubLockID = lock;
	best->ubTrapID = NO_TRAP;
	best->ubTrapLevel = 0;
	doorGrid = best->sGridNo;
	STRUCTURE* structure = FindBaseStructure(FindStructure(best->sGridNo, STRUCTURE_ANYDOOR));
	const auto id = GetJa2TacticalEntityId(*merc);
	std::printf("[co-op entry test] locked door seeded: actor=%u:%u; door=%d; structure=%u; stand=%d; distance=%d; kit=%u\n",
		unsigned(id.slot), unsigned(id.incarnation), int(best->sGridNo), structure ? unsigned(structure->usStructureID) : 0u,
		int(bestStand), int(bestDistance), unsigned(kit));
	std::fflush(stdout);
}

// JA2_COOP_ENTRY_LOOT=owned: reports the theft check that waits a second, and
// what the owner does about it.
void ReportOwner(SoldierID owner)
{
	static bool waiting = false, reacted = false;
	if (reacted) return;
	const auto* const person = GetJa2SoldierRepository().resolve(owner);
	if (!person) return;
	if (!waiting && gpCustomizableTimerCallback != nullptr)
	{
		waiting = true;
		std::printf("[co-op entry test] owner's check waits\n");
	}
	if (gubNumShouldBecomeHostileOrSayQuote || !person->aiBehavior().neutral() ||
		(gMercProfiles[person->identity().profile()].ubMiscFlags3 & PROFILE_MISC_FLAG3_NPC_PISSED_OFF))
	{
		reacted = true;
		std::printf("[co-op entry test] owner reacted: profile=%u; waited=%d; listed=%u; neutral=%d\n",
			unsigned(person->identity().profile()), int(waiting), unsigned(gubNumShouldBecomeHostileOrSayQuote),
			int(person->aiBehavior().neutral()));
	}
	std::fflush(stdout);
}

// Fixture-only (JA2_COOP_ENTRY_LOOT=table, open, closed or locked, starter-victory mode): once
// A9 is secured, a first-aid kit and a knife lie on the nearest table a merc can
// get beside, or in the cupboard that stands open in A9's room 28. Stock's own
// AddItemToPool lays them, so the height and the flags are the game's. The line
// says where stock has the merc stand to take them.
void PollFurnitureLootSeed()
{
	static bool seeded = false;
	static std::int32_t lockedCrate = -1;
	static SoldierID owner = NOBODY;
	static std::chrono::steady_clock::time_point calmSince{};
	const char* const mode = std::getenv("JA2_COOP_ENTRY_LOOT");
	if (lockedCrate >= 0) ReportSeededLock(lockedCrate);
	if (owner != NOBODY) ReportOwner(owner);
	if (seeded || !mode || !gfProgramIsRunning) return;
	if (!IsJa2TacticalWorldLoaded() || gWorldSectorX != 9 || gWorldSectorY != 1 || gbWorldSectorZ ||
		NumEnemiesInAnySector(9, 1, 0) || IsJa2TacticalCombatActive())
	{ calmSince = {}; return; }
	const auto now = std::chrono::steady_clock::now();
	if (calmSince == std::chrono::steady_clock::time_point{}) { calmSince = now; return; }
	if (now - calmSince < std::chrono::seconds(3)) return;
	TacticalActor* merc = nullptr;
	for (SoldierID slot = gTacticalStatus.Team[OUR_TEAM].bFirstID; slot <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++slot)
	{
		auto* actor = GetJa2SoldierRepository().resolve(slot);
		if (actor && actor->roster().active() && actor->roster().inSector() && actor->vitals().health() >= OKLIFE &&
			!actor->position().level()) { merc = actor; break; }
	}
	if (!merc) return;
	seeded = true;
	// A closed crate, locker or cupboard: stock hides what is laid in it. `near`
	// is a tile in its room from where the merc has yet to walk up to it. "locked":
	// the same with a lock on it, and a merc with a kit who can pick it.
	const bool lockIt = std::strcmp(mode, "locked") == 0;
	if (lockIt || std::strcmp(mode, "closed") == 0)
	{
		std::vector<std::pair<INT32, INT32>> boxes;
		for (INT32 grid = 0; grid < WORLD_MAX; ++grid)
		{
			const STRUCTURE* const box = FindStructure(grid, STRUCTURE_OPENABLE);
			const DOOR* const lock = FindDoorInfoAtGridNo(grid);
			if (box && box->sGridNo == grid && IsWorkingContainer(box) && !StructureStandsOpen(box) &&
				!(lock && lock->fLocked))
				boxes.emplace_back(PythSpacesAway(merc->position().gridNo(), grid), grid);
		}
		std::sort(boxes.begin(), boxes.end());
		for (const auto& [distance, box] : boxes)
		{
			UINT8 direction = 0;
			INT32 walk = 0, near_ = NOWHERE;
			const INT32 action = FindDoorActionGrid(*merc, box, direction, walk);
			std::printf("[co-op entry test] closed crate: tile=%d distance=%d action=%d walk=%d room=%u merc=%d\n", int(box),
				int(distance), int(action), int(walk), unsigned(gusWorldRoomInfo[box]), int(merc->position().gridNo()));
			if (TileIsOutOfBounds(action) || SpacesAway(action, box) != 1) continue;
			for (INT32 row = -4; row <= 4 && near_ == NOWHERE; ++row)
				for (INT32 column = -4; column <= 4 && near_ == NOWHERE; ++column)
				{
					const INT32 tile = box + row * WORLD_COLS + column;
					if (!TileIsOutOfBounds(tile) && SpacesAway(tile, box) >= 3 &&
						gusWorldRoomInfo[tile] == gusWorldRoomInfo[box] && WhoIsThere2(tile, 0) == NOBODY &&
						TacticalActorRouteExecution::canBeginMoveToGrid(*merc, tile, WALKING, false)) near_ = tile;
				}
			if (near_ == NOWHERE) continue;
			// What the map put in it goes, so that the count at the end is exact.
			for (ITEM_POOL* pool = nullptr; GetItemPool(box, &pool, 0);)
			{
				const INT32 old = pool->iItemIndex;
				std::printf("[co-op entry test] closed crate: held item %u, visible %d\n", unsigned(gWorldItems[old].object.usItem),
					int(gWorldItems[old].bVisible));
				if (!RemoveItemFromPool(box, old, 0)) { Finish(false, "closed crate fixture could not empty the crate"); return; }
			}
			const std::array<UINT16, 2> kinds{FIRSTAIDKIT, COMBAT_KNIFE};
			for (const UINT16 kind : kinds)
			{
				OBJECTTYPE object;
				INT32 item = -1;
				if (!CreateItem(kind, 100, &object) || !AddItemToPoolAndGetIndex(box, &object, HIDDEN_IN_OBJECT, 0,
					WORLD_ITEM_REACHABLE, 0, NOBODY, &item) || item < 0 || gWorldItems[item].bVisible == VISIBLE)
				{ Finish(false, "closed crate fixture could not hide an item in the crate"); return; }
			}
			if (lockIt)
			{
				DOOR lock{};
				lock.sGridNo = box;
				lock.fLocked = TRUE;
				lock.ubTrapID = NO_TRAP;
				if (!EquipLocksmith(*merc, lock.ubLockID))
				{ Finish(false, "locked crate fixture found no kit or inventory room"); return; }
				AddDoorInfoToTable(&lock);
				lockedCrate = box;
			}
			const auto id = GetJa2TacticalEntityId(*merc);
			std::printf("[co-op entry test] furniture loot seeded: mode=%s; actor=%u:%u; tile=%d; action=%d; height=0; "
				"items=%u,%u; near=%d; room=%u; distance=%d\n", mode, unsigned(id.slot), unsigned(id.incarnation), int(box), int(action),
				unsigned(kinds[0]), unsigned(kinds[1]), int(near_), unsigned(gusWorldRoomInfo[box]), int(distance));
			std::fflush(stdout);
			return;
		}
		std::fflush(stdout);
		Finish(false, "closed crate fixture found no crate a merc can walk to");
		return;
	}
	// "owned": a table where somebody with a name can see the merc take things,
	// and stock's marker says that they are theirs.
	const bool owned = std::strcmp(mode, "owned") == 0;
	std::vector<SoldierID> people;
	for (SoldierID slot = gTacticalStatus.Team[CIV_TEAM].bFirstID; owned && slot <= gTacticalStatus.Team[CIV_TEAM].bLastID; ++slot)
	{
		const auto* const person = GetJa2SoldierRepository().resolve(slot);
		if (!person || !person->roster().active() || !person->roster().inSector() || person->vitals().health() < OKLIFE ||
			person->identity().profile() == NO_PROFILE || !person->aiBehavior().neutral()) continue;
		people.push_back(slot);
		std::printf("[co-op entry test] possible owner: profile=%u; grid=%d; level=%d\n", unsigned(person->identity().profile()),
			int(person->position().gridNo()), int(person->position().level()));
	}
	const bool cupboard = std::strcmp(mode, "open") == 0;
	// "money": two piles of it, which a merc carries as one.
	const bool money = std::strcmp(mode, "money") == 0;
	constexpr std::array<UINT32, 2> amounts{450, 300};
	constexpr INT32 OpenCupboard = 18143;
	std::vector<std::pair<INT32, INT32>> places;
	for (INT32 grid = 0; grid < WORLD_MAX; ++grid)
	{
		if (cupboard && grid != OpenCupboard) continue;
		const STRUCTURE* const furniture = FindStructure(grid, STRUCTURE_GENERIC);
		ITEM_POOL* pool = nullptr;
		if (!furniture || (furniture->fFlags & STRUCTURE_PASSABLE) || furniture->sCubeOffset != STRUCTURE_ON_GROUND ||
			((furniture->fFlags & STRUCTURE_OPENABLE) != 0) != cupboard ||
			(cupboard && !(furniture->fFlags & STRUCTURE_OPEN)) || (GetItemPool(grid, &pool, 0) && !cupboard)) continue;
		places.emplace_back(PythSpacesAway(merc->position().gridNo(), grid), grid);
	}
	std::sort(places.begin(), places.end());
	for (const auto& place : places)
	{
		std::array<INT32, 2> laid{-1, -1};
		const std::array<UINT16, 2> kinds{static_cast<UINT16>(money ? MONEY : FIRSTAIDKIT),
			static_cast<UINT16>(money ? MONEY : COMBAT_KNIFE)};
		INT32 tile = place.second, action = NOWHERE;
		int height = 0;
		bool usable = true;
		for (std::size_t index = 0; index < kinds.size() && usable; ++index)
		{
			OBJECTTYPE object;
			usable = (money ? CreateMoney(amounts[index], &object) : CreateItem(kinds[index], 100, &object)) &&
				AddItemToPoolAndGetIndex(place.second, &object, VISIBLE, 0,
				WORLD_ITEM_REACHABLE, 0, NOBODY, &laid[index]) != nullptr && laid[index] >= 0;
			if (!usable) break;
			tile = gWorldItems[laid[index]].sGridNo;
			ITEM_POOL* pool = nullptr;
			if (GetItemPool(tile, &pool, 0)) height = GetLargestZLevelOfItemPool(pool);
			UINT16 cost = 0;
			usable = height > 0 && FindItemPickupAction(*merc, tile, action, cost) && action != tile &&
				SpacesAway(action, tile) == 1 && action != merc->position().gridNo();
		}
		SoldierID seenBy = NOBODY;
		for (const SoldierID person : people)
			if (usable && seenBy == NOBODY && SoldierToVirtualSoldierLineOfSightTest(
				GetJa2SoldierRepository().resolve(person), action, 0, ANIM_STAND, TRUE)) seenBy = person;
		if (owned && seenBy == NOBODY) usable = false;
		if (owned && usable)
		{
			OBJECTTYPE mark;
			INT32 item = -1;
			if (!CreateItem(OWNERSHIP, 100, &mark))
			{ Finish(false, "furniture loot fixture could not make the owner's marker"); return; }
			mark[0]->data.owner.ubOwnerProfile = GetJa2SoldierRepository().resolve(seenBy)->identity().profile();
			mark[0]->data.owner.ubOwnerCivGroup = NON_CIV_GROUP;
			if (!AddItemToPoolAndGetIndex(place.second, &mark, HIDDEN_ITEM, 0, WORLD_ITEM_REACHABLE, 0, NOBODY, &item) || item < 0)
			{ Finish(false, "furniture loot fixture could not lay the owner's marker"); return; }
			owner = seenBy;
		}
		if (!usable)
		{
			for (const INT32 item : laid)
				if (item >= 0 && gWorldItems[item].fExists) (void)RemoveItemFromPool(gWorldItems[item].sGridNo, item, 0);
			continue;
		}
		const auto id = GetJa2TacticalEntityId(*merc);
		std::printf("[co-op entry test] furniture loot seeded: mode=%s; actor=%u:%u; tile=%d; action=%d; height=%d; items=%u,%u\n",
			mode, unsigned(id.slot), unsigned(id.incarnation), int(tile), int(action), height, unsigned(kinds[0]), unsigned(kinds[1]));
		std::fflush(stdout);
		return;
	}
	Finish(false, "furniture loot fixture found no table or open cupboard a merc can take from");
}

// Fixture-only (JA2_COOP_ENTRY_QUESTION=1, starter-victory mode): once A9 is
// secured, the villager with a name who stands nearest asks the squad to be
// escorted, through stock's own NPC action: twice, the second time once the first
// box is closed. The lines say what came of each.
void PollQuestionSeed()
{
	static unsigned asked = 0, closed = 0;
	static UINT8 profile = NO_PROFILE;
	static std::chrono::steady_clock::time_point calmSince{};
	if (!std::getenv("JA2_COOP_ENTRY_QUESTION") || !gfProgramIsRunning || closed == 2) return;
	if (!IsJa2TacticalWorldLoaded() || gWorldSectorX != 9 || gWorldSectorY != 1 || gbWorldSectorZ ||
		NumEnemiesInAnySector(9, 1, 0) || IsJa2TacticalCombatActive() || gfInMsgBox || DialogueActive() || !DialogueQueueIsEmpty())
	{ calmSince = {}; return; }
	const auto now = std::chrono::steady_clock::now();
	if (calmSince == std::chrono::steady_clock::time_point{}) { calmSince = now; return; }
	if (now - calmSince < std::chrono::seconds(3)) return;
	calmSince = {};
	if (asked > closed)
	{
		const auto* const person = FindSoldierByProfileID(profile, FALSE);
		if (!person) { Finish(false, "question fixture lost the person who asked"); return; }
		const auto id = GetJa2TacticalEntityId(*person);
		closed = asked;
		std::printf("[co-op entry test] question %u closed: escorted=%d; actor=%u:%u; squad=%d\n", closed,
			int(person->roster().team() == OUR_TEAM && person->employment().mercenaryType() == MERC_TYPE__EPC), unsigned(id.slot),
			unsigned(id.incarnation), int(person->assignment().current()));
		std::fflush(stdout);
		return;
	}
	TacticalActor *merc = nullptr, *person = nullptr;
	for (SoldierID slot = gTacticalStatus.Team[OUR_TEAM].bFirstID; slot <= gTacticalStatus.Team[OUR_TEAM].bLastID && !merc; ++slot)
	{
		auto* actor = GetJa2SoldierRepository().resolve(slot);
		if (actor && actor->roster().active() && actor->roster().inSector() && actor->vitals().health() >= OKLIFE &&
			!actor->position().level()) merc = actor;
	}
	for (SoldierID slot = gTacticalStatus.Team[CIV_TEAM].bFirstID; merc && slot <= gTacticalStatus.Team[CIV_TEAM].bLastID; ++slot)
	{
		auto* actor = GetJa2SoldierRepository().resolve(slot);
		if (!actor || !actor->roster().active() || !actor->roster().inSector() || actor->vitals().health() < OKLIFE ||
			actor->identity().profile() == NO_PROFILE || !actor->aiBehavior().neutral() || actor->position().level()) continue;
		if (!person || PythSpacesAway(merc->position().gridNo(), actor->position().gridNo()) <
			PythSpacesAway(merc->position().gridNo(), person->position().gridNo())) person = actor;
	}
	if (!merc || !person || !SetDialogueDestinationSoldier(GetJa2TacticalEntityId(*person)))
	{ Finish(false, "question fixture found nobody to ask the squad"); return; }
	profile = person->identity().profile();
	HandleNPCDoAction(profile, NPC_ACTION_ASK_ABOUT_ESCORTING_EPC, 0);
	std::printf("[co-op entry test] question %u asked: profile=%u; grid=%d; open=%d; name=%ls\n", ++asked, unsigned(profile),
		int(person->position().gridNo()), int(gfInMsgBox != FALSE), gMercProfiles[profile].zNickname);
	std::fflush(stdout);
}

// Fixture-only (JA2_COOP_ENTRY_REINFORCEMENT_BATTLE=1, starter-victory mode):
// once the players are back on the worldless map, militia hold A9 and an army
// garrison holds B9, so the squad's arrival in B9 asks the stock militia
// reinforcement question. Reinforcements are a difficulty setting; force it on.
void PollReinforcementBattleSeed()
{
	static bool seeded = false;
	if (seeded || !std::getenv("JA2_COOP_ENTRY_REINFORCEMENT_BATTLE") || !gfProgramIsRunning ||
		!GetDedicatedCoopRuntime().campaignEntered() || !IsDedicatedCoopStarterMissionMapReady() || IsJa2TacticalWorldLoaded() ||
		DedicatedCoopArrivalDecisionPending() || StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 1)].fEnemyControlled ||
		NumEnemiesInAnySector(9, 1, 0)) return;
	seeded = true;
	gGameExternalOptions.gfAllowReinforcements = TRUE;
	StrategicAddMilitiaToSector(9, 1, REGULAR_MILITIA, 6);
	auto& battle = SectorInfo[SECTOR(9, 2)];
	battle.ubGarrisonID = NO_GARRISON;
	battle.ubNumAdmins = battle.ubNumElites = battle.ubNumTanks = battle.ubNumJeeps = battle.ubNumRobots = 0;
	battle.ubNumTroops = 3;
	StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 2)].fEnemyControlled = TRUE;
	std::printf("[co-op entry test] reinforcement battle seeded: militia_a9=%u; enemies_b9=%u; clock=%u\n",
		unsigned(NumNonPlayerTeamMembersInSector(9, 1, MILITIA_TEAM)), unsigned(NumEnemiesInAnySector(9, 2, 0)), GetWorldTotalSeconds());
	std::fflush(stdout);
}

// Puts half of the A9 squad (or its last `count` mercs) in squad 2, through
// co-op's own assignment.
bool SplitA9Squad(GROUP*& squad, GROUP*& other, std::size_t count = 0)
{
	squad = other = nullptr;
	for (GROUP* group = gpGroupList; group && !squad; group = group->next)
		if (group->usGroupTeam == OUR_TEAM && !group->fVehicle && group->pPlayerList && !group->fBetweenSectors &&
			group->ubSectorX == 9 && group->ubSectorY == 1 && !group->ubSectorZ) squad = group;
	std::vector<TacticalEntityId> members;
	for (PLAYERGROUP* member = squad ? squad->pPlayerList : nullptr; member; member = member->next)
		if (TacticalActor* actor = ResolvePlayerGroupMember(member)) members.push_back(GetJa2TacticalEntityId(*actor));
	for (std::size_t i = count && count < members.size() ? members.size() - count : members.size() / 2; i < members.size(); ++i)
		if (ApplyDedicatedCoopAssignment(members[i], static_cast<std::uint8_t>(DedicatedCoopAssignmentKind::Squad), 2) ==
			DedicatedCoopAssignmentCode::Applied)
			if (TacticalActor* actor = ResolveJa2TacticalEntity(members[i])) other = GetGroup(actor->deployment().groupId());
	return members.size() >= 2 && other && other != squad;
}

// Fixture-only (JA2_COOP_ENTRY_ROAD_OVERDUE=1): once two or more of the players'
// squads wait on the road for the same minute (the coordinated arrival after
// YES) on the paused map, the clock jumps three minutes past it without running
// events, as at the end of stock's auto-bandage. A stop then saves the arrival
// overdue (the coordination probe's --overdue).
void PollRoadOverdue()
{
	static bool done = false;
	if (done || !std::getenv("JA2_COOP_ENTRY_ROAD_OVERDUE") || !gfProgramIsRunning ||
		!GetDedicatedCoopRuntime().campaignEntered() || !IsDedicatedCoopStarterMissionMapReady() ||
		IsJa2TacticalWorldLoaded() || DedicatedCoopArrivalDecisionPending() || !GamePaused()) return;
	unsigned waiting = 0;
	UINT32 arrival = 0;
	for (const GROUP* group = gpGroupList; group; group = group->next)
	{
		if (group->usGroupTeam != OUR_TEAM || group->fVehicle || !group->fBetweenSectors) continue;
		if (waiting++ && group->uiArrivalTime != arrival) return;
		arrival = group->uiArrivalTime;
	}
	if (waiting < 2 || arrival <= GetWorldTotalMin()) return;
	done = true;
	const UINT32 before = GetWorldTotalMin();
	WarpGameTime((arrival + 3) * NUM_SEC_IN_MIN - GetWorldTotalSeconds(), WARPTIME_NO_PROCESSING_OF_EVENTS);
	std::printf("[co-op entry test] road arrival overdue: groups=%u; arrival=%u; minute=%u->%u\n",
		waiting, unsigned(arrival), unsigned(before), unsigned(GetWorldTotalMin()));
	std::fflush(stdout);
}

// Fixture-only (JA2_COOP_ENTRY_COORDINATION=together|alone, starter-victory
// mode): once the players are back on the worldless map, an army garrison
// holds B9 and half of the A9 squad is put in squad 2 (co-op's own
// assignment), so the players can send two squads there one after the other
// and stock asks whether they attack together (wall 2). "alone" also puts
// militia in A9: stock does not ask about them after NO.
void PollCoordinationSeed()
{
	static bool seeded = false;
	const char* mode = std::getenv("JA2_COOP_ENTRY_COORDINATION");
	if (seeded || !mode || !gfProgramIsRunning ||
		!GetDedicatedCoopRuntime().campaignEntered() || !IsDedicatedCoopStarterMissionMapReady() || IsJa2TacticalWorldLoaded() ||
		DedicatedCoopArrivalDecisionPending() || StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 1)].fEnemyControlled ||
		NumEnemiesInAnySector(9, 1, 0)) return;
	seeded = true;
	GROUP *squad = nullptr, *other = nullptr;
	if (!SplitA9Squad(squad, other)) { Finish(false, "coordination fixture could not make two squads"); return; }
	const bool militia = std::strcmp(mode, "alone") == 0;
	if (militia)
	{
		gGameExternalOptions.gfAllowReinforcements = TRUE;
		StrategicAddMilitiaToSector(9, 1, REGULAR_MILITIA, 6);
	}
	auto& battle = SectorInfo[SECTOR(9, 2)];
	battle.ubGarrisonID = NO_GARRISON;
	battle.ubNumAdmins = battle.ubNumElites = battle.ubNumTanks = battle.ubNumJeeps = battle.ubNumRobots = 0;
	battle.ubNumTroops = 3;
	StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 2)].fEnemyControlled = TRUE;
	// JA2_COOP_ENTRY_AMBUSH=1: stock's auto-ambush switch instead of its chance roll.
	// It needs an army on the move that outnumbers the squads, not a garrison.
	if (std::getenv("JA2_COOP_ENTRY_AMBUSH")) gfAutoAmbush = TRUE;
	const auto one = GetJa2StrategicGroupId(squad->ubGroupID), two = GetJa2StrategicGroupId(other->ubGroupID);
	std::printf("[co-op entry test] coordination seeded: mode=%s; first=%u:%u (%u mercs); second=%u:%u (%u mercs); "
		"militia_a9=%u; enemies_b9=%u; minute=%u\n", mode, unsigned(one.slot), unsigned(one.incarnation), unsigned(squad->ubGroupSize),
		unsigned(two.slot), unsigned(two.incarnation), unsigned(other->ubGroupSize),
		unsigned(NumNonPlayerTeamMembersInSector(9, 1, MILITIA_TEAM)), unsigned(NumEnemiesInAnySector(9, 2, 0)), GetWorldTotalMin());
	std::fflush(stdout);
}

// Empties a sector of the army: its garrison and the groups that stand there.
void ClearArmyFrom(UINT8 x, UINT8 y)
{
	auto& info = SectorInfo[SECTOR(x, y)];
	info.ubGarrisonID = NO_GARRISON;
	info.ubNumAdmins = info.ubNumTroops = info.ubNumElites = info.ubNumTanks = info.ubNumJeeps = info.ubNumRobots = 0;
	for (GROUP* group = gpGroupList; group;)
	{
		GROUP* const following = group->next;
		if (group->usGroupTeam == ENEMY_TEAM && !group->ubSectorZ && group->ubSectorX == x && group->ubSectorY == y)
		{
			RemoveGroupFromStrategicAILists(group->ubGroupID);
			RemovePGroup(group);
		}
		group = following;
	}
}

// Fixture-only (JA2_COOP_ENTRY_JOINING_SQUAD=1, starter-victory mode): a squad
// of ours walks into the sector the others play in. On the worldless map half
// of the A9 squad is put in squad 2 and B9 is emptied; the players send squad 1
// to B9 and back. Once the others have been in a quiet A9 for five seconds, its
// walk home is cut to two game minutes (the sector runs the clock at 1x).
void PollJoiningSquadSeed()
{
	static int stage = 0;
	static StrategicGroupId walking{};
	static std::chrono::steady_clock::time_point calmSince{};
	if (stage > 1 || !std::getenv("JA2_COOP_ENTRY_JOINING_SQUAD") || !gfProgramIsRunning ||
		!GetDedicatedCoopRuntime().campaignEntered() || DedicatedCoopArrivalDecisionPending() ||
		StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 1)].fEnemyControlled || NumEnemiesInAnySector(9, 1, 0)) return;
	if (stage == 0)
	{
		if (!IsDedicatedCoopStarterMissionMapReady() || IsJa2TacticalWorldLoaded()) return;
		stage = 1;
		GROUP *squad = nullptr, *other = nullptr;
		if (!SplitA9Squad(squad, other)) { stage = 2; Finish(false, "joining squad fixture could not make two squads"); return; }
		ClearArmyFrom(9, 2);
		StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 2)].fEnemyControlled = FALSE;
		// The first squad walks: a click on their shared sector plots for it.
		walking = GetJa2StrategicGroupId(squad->ubGroupID);
		const auto staying = GetJa2StrategicGroupId(other->ubGroupID);
		std::printf("[co-op entry test] joining squad seeded: staying=%u:%u (%u mercs); walking=%u:%u (%u mercs); minute=%u\n",
			unsigned(staying.slot), unsigned(staying.incarnation), unsigned(other->ubGroupSize), unsigned(walking.slot),
			unsigned(walking.incarnation), unsigned(squad->ubGroupSize), GetWorldTotalMin());
		std::fflush(stdout);
		return;
	}
	GROUP* const group = GetJa2StrategicGroupId(walking.slot) == walking ? GetGroup(walking.slot) : nullptr;
	if (!group || !group->fBetweenSectors || group->ubNextX != 9 || group->ubNextY != 1 || !IsJa2TacticalWorldLoaded() ||
		gWorldSectorX != 9 || gWorldSectorY != 1 || gbWorldSectorZ != 0 || gTacticalStatus.fEnemyInSector)
	{ calmSince = {}; return; }
	const auto now = std::chrono::steady_clock::now();
	if (calmSince == std::chrono::steady_clock::time_point{}) { calmSince = now; return; }
	if (now - calmSince < std::chrono::seconds(5)) return;
	stage = 2;
	DeleteStrategicEvent(EVENT_GROUP_ABOUT_TO_ARRIVE, group->ubGroupID);
	DeleteStrategicEvent(EVENT_GROUP_ARRIVAL, group->ubGroupID);
	SetGroupArrivalTime(group, GetWorldTotalMin() + 2);
	if (!AddStrategicEvent(EVENT_GROUP_ARRIVAL, group->uiArrivalTime, group->ubGroupID))
	{ Finish(false, "joining squad fixture could not reschedule the walk"); return; }
	std::printf("[co-op entry test] joining squad nears A9: group=%u:%u; arrival=%u; minute=%u\n", unsigned(walking.slot),
		unsigned(walking.incarnation), unsigned(group->uiArrivalTime), GetWorldTotalMin());
	std::fflush(stdout);
}

// Fixture-only (JA2_COOP_ENTRY_LOADED_ATTACK=militia|alone, starter-victory
// mode): an army group comes for the very sector the players stand in (walls
// 3/3n). Once the won A9 has been quiet for five seconds, three soldiers set
// out from A8 and arrive two game minutes later. "militia" puts six militia in
// B9, so stock has a reinforcement question; "alone" leaves nobody next door.
void PollLoadedAttackSeed()
{
	static bool seeded = false;
	static std::chrono::steady_clock::time_point calmSince{};
	const char* const mode = std::getenv("JA2_COOP_ENTRY_LOADED_ATTACK");
	if (seeded || !mode || !gfProgramIsRunning || !GetDedicatedCoopRuntime().campaignEntered() ||
		DedicatedCoopArrivalDecisionPending() ||
		StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 1)].fEnemyControlled || NumEnemiesInAnySector(9, 1, 0)) return;
	if (!IsJa2TacticalWorldLoaded() || gWorldSectorX != 9 || gWorldSectorY != 1 || gbWorldSectorZ != 0 ||
		IsJa2TacticalCombatActive() || gTacticalStatus.fEnemyInSector)
	{ calmSince = {}; return; }
	const auto now = std::chrono::steady_clock::now();
	if (calmSince == std::chrono::steady_clock::time_point{}) { calmSince = now; return; }
	if (now - calmSince < std::chrono::seconds(5)) return;
	seeded = true;
	const bool militia = std::strcmp(mode, "militia") == 0;
	if (!militia && std::strcmp(mode, "alone") != 0) { Finish(false, "unknown loaded attack mode"); return; }
	gGameExternalOptions.gfAllowReinforcements = TRUE;
	// Nobody else next door: neither a garrison nor one of the army's groups.
	ClearArmyFrom(8, 1);
	ClearArmyFrom(9, 2);
	if (militia)
	{
		StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 2)].fEnemyControlled = FALSE;
		StrategicAddMilitiaToSector(9, 2, REGULAR_MILITIA, 6);
	}
	GROUP* attacker = CreateNewEnemyGroupDepartingFromSector(SECTOR(8, 1), 0, 3, 0, 0, 0, 0);
	if (!attacker) { Finish(false, "loaded attack fixture could not create the attackers"); return; }
	MoveSAIGroupToSector(&attacker, SECTOR(9, 1), DIRECT, ASSAULT);
	if (!attacker || attacker->ubNextX != 9 || attacker->ubNextY != 1)
	{ Finish(false, "loaded attack fixture's attackers did not set out for A9"); return; }
	// The stock way to move an arrival (DelayEnemyGroupsIfPathsCross).
	DeleteStrategicEvent(EVENT_GROUP_ARRIVAL, attacker->ubGroupID);
	SetGroupArrivalTime(attacker, GetWorldTotalMin() + 2);
	if (!AddStrategicEvent(EVENT_GROUP_ARRIVAL, attacker->uiArrivalTime, attacker->ubGroupID))
	{ Finish(false, "loaded attack fixture could not reschedule the attackers"); return; }
	std::printf("[co-op entry test] loaded-sector attack seeded: mode=%s; group=%u; attackers=%u; militia_b9=%u; enemies_b9=%u; "
		"arrival=%u; minute=%u\n", mode, unsigned(attacker->ubGroupID), unsigned(attacker->ubGroupSize),
		unsigned(NumNonPlayerTeamMembersInSector(9, 2, MILITIA_TEAM)), unsigned(NumEnemiesInAnySector(9, 2, 0)),
		unsigned(attacker->uiArrivalTime), unsigned(GetWorldTotalMin()));
	std::fflush(stdout);
}

// Fixture-only (JA2_COOP_ENTRY_TRAINER_ATTACK=squad|alone, starter-victory
// mode): the army comes for a town where a merc trains militia (wall 1). On the
// worldless map Drassen is player-held, and half of the A9 squad ("squad") or
// one merc ("alone", who landed there: no way back of their own) stands in D13.
// The players order the training and run the clock; once the stock training
// has made progress, three soldiers set out from D14, two game minutes away.
void PollTrainerAttackSeed()
{
	static int stage = 0;
	static TacticalEntityId trainer{};
	static StrategicGroupId army{};
	static std::string last;
	const char* const mode = std::getenv("JA2_COOP_ENTRY_TRAINER_ATTACK");
	if (!mode || !gfProgramIsRunning || !GetDedicatedCoopRuntime().campaignEntered()) return;
	const auto& sector = SectorInfo[SECTOR(13, 4)];
	if (stage == 0)
	{
		if (!IsDedicatedCoopStarterMissionMapReady() || IsJa2TacticalWorldLoaded() || DedicatedCoopArrivalDecisionPending() ||
			StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 1)].fEnemyControlled || NumEnemiesInAnySector(9, 1, 0)) return;
		stage = 1;
		const bool alone = std::strcmp(mode, "alone") == 0;
		if (!alone && std::strcmp(mode, "squad") != 0) { stage = 3; Finish(false, "unknown trainer attack mode"); return; }
		LiberateDrassen();
		ClearArmyFrom(14, 4);
		GROUP *squad = nullptr, *town = nullptr;
		if (!SplitA9Squad(squad, town, alone ? 1 : 0)) { stage = 3; Finish(false, "trainer attack fixture could not make two squads"); return; }
		SetGroupSectorValue(13, 4, 0, town->ubGroupID);
		TacticalActor* const leader = ResolvePlayerGroupMember(town->pPlayerList);
		for (PLAYERGROUP* member = town->pPlayerList; member; member = member->next)
			if (TacticalActor* actor = ResolvePlayerGroupMember(member))
				actor->deployment().previousSectorId() = alone ? 255 : SECTOR(13, 3);
		town->ubPrevX = alone ? 16 : 13; town->ubPrevY = alone ? 16 : 3;
		if (!leader) { stage = 3; Finish(false, "trainer attack fixture has no trainer"); return; }
		// Good enough for stock's militia gate, slow enough to be at it for days.
		if (leader->statistics().leadership() < 70) leader->statistics().leadership() = 70;
		if (leader->statistics().wisdom() > 20) leader->statistics().wisdom() = 20;
		trainer = GetJa2TacticalEntityId(*leader);
		const auto group = GetJa2StrategicGroupId(town->ubGroupID);
		std::printf("[co-op entry test] trainer attack seeded: mode=%s; trainer=%u:%u; group=%u:%u (%u mercs); minute=%u\n", mode,
			unsigned(trainer.slot), unsigned(trainer.incarnation), unsigned(group.slot), unsigned(group.incarnation),
			unsigned(town->ubGroupSize), GetWorldTotalMin());
		std::fflush(stdout);
	}
	if (stage > 2) return;
	// Observation only: the trainer, the stock training session and where the army stands and goes.
	const TacticalActor* const merc = ResolveJa2TacticalEntity(trainer);
	if (!merc) return;
	const GROUP* const soldiers = army.valid() ? ResolveJa2StrategicGroup(army) : nullptr;
	char text[240];
	std::snprintf(text, sizeof text, "assignment=%d; group=%u; sector=%d,%d; between=%u; percent=%u; paid=%u; enemy-held=%u; army=%u,%u>%u,%u",
		int(merc->assignment().current()), unsigned(merc->deployment().groupId()), int(merc->deployment().sectorX()),
		int(merc->deployment().sectorY()), unsigned(merc->deployment().isBetweenSectors()), unsigned(sector.ubMilitiaTrainingPercentDone),
		unsigned(sector.fMilitiaTrainingPaid), unsigned(StrategicMap[CALCULATE_STRATEGIC_INDEX(13, 4)].fEnemyControlled),
		soldiers ? unsigned(soldiers->ubSectorX) : 0u, soldiers ? unsigned(soldiers->ubSectorY) : 0u,
		soldiers && soldiers->fBetweenSectors ? unsigned(soldiers->ubNextX) : 0u,
		soldiers && soldiers->fBetweenSectors ? unsigned(soldiers->ubNextY) : 0u);
	if (last != text)
	{
		last = text;
		std::printf("[co-op entry test] trainer: %s; minute=%u\n", text, GetWorldTotalMin());
		std::fflush(stdout);
	}
	if (stage != 1 || IsJa2TacticalWorldLoaded() || DedicatedCoopArrivalDecisionPending() ||
		merc->assignment().current() != TRAIN_TOWN || !sector.ubMilitiaTrainingPercentDone) return;
	stage = 2;
	GROUP* attacker = CreateNewEnemyGroupDepartingFromSector(SECTOR(14, 4), 0, 3, 0, 0, 0, 0);
	if (!attacker) { stage = 3; Finish(false, "trainer attack fixture could not create the attackers"); return; }
	MoveSAIGroupToSector(&attacker, SECTOR(13, 4), DIRECT, ASSAULT);
	if (!attacker || attacker->ubNextX != 13 || attacker->ubNextY != 4)
	{ stage = 3; Finish(false, "trainer attack fixture's attackers did not set out for D13"); return; }
	// The stock way to move an arrival (DelayEnemyGroupsIfPathsCross).
	DeleteStrategicEvent(EVENT_GROUP_ARRIVAL, attacker->ubGroupID);
	SetGroupArrivalTime(attacker, GetWorldTotalMin() + 2);
	if (!AddStrategicEvent(EVENT_GROUP_ARRIVAL, attacker->uiArrivalTime, attacker->ubGroupID))
	{ stage = 3; Finish(false, "trainer attack fixture could not reschedule the attackers"); return; }
	army = GetJa2StrategicGroupId(attacker->ubGroupID);
	std::printf("[co-op entry test] trainer attackers set out: group=%u; attackers=%u; arrival=%u; minute=%u\n",
		unsigned(attacker->ubGroupID), unsigned(attacker->ubGroupSize), unsigned(attacker->uiArrivalTime), unsigned(GetWorldTotalMin()));
	std::fflush(stdout);
}

// A cutaway scene comes due in the same minute as what the probe arranges, as its
// event would start it. The flowers scene has no effect on the campaign.
void BeginSceneInTheSameMinute()
{
	MEANWHILE_DEFINITION scene{3, 16, 0, FLOWERS, QUEEN};
	ScheduleMeanwhileEvent(&scene, GetWorldTotalMin());
	DeleteStrategicEvent(EVENT_MEANWHILE, FLOWERS);
	BeginMeanwhile(FLOWERS);
	std::printf("[co-op entry test] a scene comes due at minute %u\n", GetWorldTotalMin());
	std::fflush(stdout);
}

// Fixture-only: "scene-trigger.txt" (the peaceful-clock probe's --scene) starts
// the flowers scene in the loaded, won sector, as its event would: the scene a
// player then skips there. Each trigger file starts one scene.
void PollSecuredSceneTrigger()
{
	const std::filesystem::path trigger("scene-trigger.txt");
	if (!gfProgramIsRunning || !IsJa2TacticalWorldLoaded() || IsJa2TacticalCombatActive() ||
		!std::filesystem::exists(trigger)) return;
	std::error_code ignored;
	std::filesystem::rename(trigger, "scene-trigger.consumed", ignored);
	BeginSceneInTheSameMinute();
}

std::chrono::steady_clock::time_point takenAt{};
bool takenApplied = false;
// The unconscious mercs of the mercs-* cases, and what was last seen of each.
std::vector<std::pair<TacticalEntityId, std::string>> attackedMercs;

void PollMilitiaAttackSeed()
{
	static bool seeded = false;
	if (seeded && takenAt != std::chrono::steady_clock::time_point{} && !takenApplied &&
		std::chrono::steady_clock::now() - takenAt > std::chrono::seconds(3) && !IsJa2TacticalWorldLoaded())
	{
		takenApplied = true;
		const bool scene = std::getenv("JA2_COOP_ENTRY_SCENE") != nullptr;
		if (scene) BeginSceneInTheSameMinute();
		const BOOLEAN lost = SetThisSectorAsEnemyControlled(10, 1, 0, TRUE);
		// Within one frame, as when both are events: the notice stops the next one.
		if (scene) CheckForMeanwhileOKStart();
		std::printf("[co-op entry test] town taken by the stock strategic call: result=%u\n", unsigned(lost));
		std::fflush(stdout);
	}
	static int lastControl = -1, lastPending = -1;
	const char* mode = std::getenv("JA2_COOP_ENTRY_MILITIA_ATTACK");
	if (seeded && mode)
	{
		// Observation only: who holds the attacked sector, and whether a native
		// message box is waiting on the server.
		const bool town = std::strncmp(mode, "town-", 5) == 0;
		const INT16 x = town ? 10 : 9, y = town ? 1 : 2;
		for (auto& merc : attackedMercs)
			if (const TacticalActor* actor = ResolveJa2TacticalEntity(merc.first))
			{
				char text[96];
				std::snprintf(text, sizeof text, "life=%d; dead=%d; prisoner=%d; sector=%d,%d", int(actor->vitals().health()),
					int(actor->assignment().current() == ASSIGNMENT_DEAD), int(actor->assignment().current() == ASSIGNMENT_POW),
					int(actor->deployment().sectorX()), int(actor->deployment().sectorY()));
				if (merc.second == text) continue;
				merc.second = text;
				std::printf("[co-op entry test] unconscious merc %u:%u: %s; minute=%u\n", unsigned(merc.first.slot),
					unsigned(merc.first.incarnation), text, GetWorldTotalMin());
				std::fflush(stdout);
			}
		const int control = StrategicMap[CALCULATE_STRATEGIC_INDEX(x, y)].fEnemyControlled ? 1 : 0;
		const int pending = GetPendingNewScreen() == MSG_BOX_SCREEN || GetCurrentScreen() == MSG_BOX_SCREEN ? 1 : 0;
		if (control != lastControl || pending != lastPending)
		{
			std::printf("[co-op entry test] militia target enemy-controlled=%d; message-box=%d; clock=%u\n",
				control, pending, GetWorldTotalSeconds());
			std::fflush(stdout);
			lastControl = control; lastPending = pending;
		}
	}
	// held-loaded: the held battle, seeded while the players are still in the
	// won A9 (world loaded, clock running); the attackers arrive two game
	// minutes later, elsewhere.
	const bool whileLoaded = mode && std::strcmp(mode, "held-loaded") == 0;
	static std::chrono::steady_clock::time_point calmSince{};
	if (seeded || !mode || !gfProgramIsRunning || !GetDedicatedCoopRuntime().campaignEntered() ||
		DedicatedCoopArrivalDecisionPending() ||
		StrategicMap[CALCULATE_STRATEGIC_INDEX(9, 1)].fEnemyControlled || NumEnemiesInAnySector(9, 1, 0)) return;
	if (whileLoaded)
	{
		if (!IsJa2TacticalWorldLoaded() || gWorldSectorX != 9 || gWorldSectorY != 1 || gbWorldSectorZ != 0 ||
			IsJa2TacticalCombatActive() || gTacticalStatus.fEnemyInSector)
		{ calmSince = {}; return; }
		const auto now = std::chrono::steady_clock::now();
		if (calmSince == std::chrono::steady_clock::time_point{}) { calmSince = now; return; }
		if (now - calmSince < std::chrono::seconds(5)) return;
	}
	else if (!IsDedicatedCoopStarterMissionMapReady() || IsJa2TacticalWorldLoaded()) return;
	// mercs-killed|mercs-captured|mercs-held: one or two of our mercs lie
	// unconscious in B9; the third case has militia with them. Stock takes
	// prisoners from the fourth day on, so that case waits for it. mercs-arrive:
	// a merc passes out on the road from A9 and walks into the garrison of B9.
	const bool mercsCaptured = std::strcmp(mode, "mercs-captured") == 0, mercsHeld = std::strcmp(mode, "mercs-held") == 0;
	const bool mercsArrive = std::strcmp(mode, "mercs-arrive") == 0;
	const bool mercs = mercsCaptured || mercsHeld || mercsArrive || std::strcmp(mode, "mercs-killed") == 0;
	if (mercsCaptured && GetWorldDay() < STARTDAY_ALLOW_PLAYER_CAPTURE_FOR_RESCUE) return;
	seeded = true;
	// promoted: the held battle fought by green militia, whose kills earn the
	// stock "militia promoted" box on the map. Twelve of them may lose it.
	const bool promoted = std::strcmp(mode, "promoted") == 0;
	const bool held = promoted || whileLoaded || mercsHeld || std::strcmp(mode, "held") == 0;
	// town-defeated: Omerta (A10, a town) instead of wilderness B9, attacked from A11.
	// town-taken: undefended Omerta retaken without a battle, through the stock
	// call the strategic AI uses (no militia, no attacker).
	const bool taken = std::strcmp(mode, "town-taken") == 0;
	const bool town = taken || std::strcmp(mode, "town-defeated") == 0;
	// army: more attackers than a loaded sector has places for (64). An army group is
	// twenty at most, so four more wait where the attackers come from.
	const bool army = std::strcmp(mode, "army") == 0;
	if (!held && !town && !mercs && !army && std::strcmp(mode, "defeated") != 0) { Finish(false, "unknown militia attack mode"); return; }
	const UINT8 targetX = town ? 10 : 9, targetY = town ? 1 : 2, fromX = town ? 11 : 9, fromY = town ? 1 : 3;
	for (const auto sector : {SECTOR(targetX, targetY), SECTOR(fromX, fromY)})
	{
		auto& info = SectorInfo[sector];
		info.ubGarrisonID = NO_GARRISON;
		info.ubNumAdmins = info.ubNumTroops = info.ubNumElites = info.ubNumTanks = info.ubNumJeeps = info.ubNumRobots = 0;
	}
	StrategicMap[CALCULATE_STRATEGIC_INDEX(targetX, targetY)].fEnemyControlled = FALSE;
	// A town only counts as held through the stock liberation path.
	if (town) SetThisSectorAsPlayerControlled(targetX, targetY, 0, TRUE);
	if (taken)
	{
		std::printf("[co-op entry test] militia attack seeded: mode=%s; militia=0; attackers=0; group=0; clock=%u\n", mode,
			GetWorldTotalSeconds());
		std::fflush(stdout);
		takenAt = std::chrono::steady_clock::now();
		return;
	}
	if (mercs)
	{
		GROUP *squad = nullptr, *down = nullptr;
		if (!SplitA9Squad(squad, down, mercsCaptured ? 2 : 1)) { Finish(false, "fixture could not leave mercs in B9"); return; }
		if (mercsArrive)
		{
			SectorInfo[SECTOR(targetX, targetY)].ubNumTroops = 8;
			StrategicMap[CALCULATE_STRATEGIC_INDEX(targetX, targetY)].fEnemyControlled = TRUE;
			const auto started = StartDedicatedCoopTravel(GetJa2StrategicGroupId(down->ubGroupID), targetX, targetY);
			if (started.code != DedicatedCoopTravelStartCode::Started || !down->fBetweenSectors)
			{ Finish(false, "fixture squad did not set out for B9"); return; }
		}
		else
		{
			SetGroupSectorValue(targetX, targetY, 0, down->ubGroupID);
			down->ubPrevX = 9; down->ubPrevY = 1;
		}
		for (PLAYERGROUP* member = down->pPlayerList; member; member = member->next)
			if (TacticalActor* actor = ResolvePlayerGroupMember(member))
			{
				if (!mercsArrive) actor->deployment().previousSectorId() = SECTOR(9, 1);
				actor->vitals().health() = OKLIFE - 5;
				actor->vitals().bleeding() = 0;
				attackedMercs.emplace_back(GetJa2TacticalEntityId(*actor), std::string());
			}
		if (mercsArrive)
		{
			std::printf("[co-op entry test] militia attack seeded: mode=%s; militia=0; attackers=%u; group=%u; clock=%u\n", mode,
				unsigned(NumNonPlayerTeamMembersInSector(targetX, targetY, ENEMY_TEAM)), unsigned(down->ubGroupID), GetWorldTotalSeconds());
			std::fflush(stdout);
			return;
		}
	}
	if (held || !mercs) StrategicAddMilitiaToSector(targetX, targetY, held && !promoted ? ELITE_MILITIA : GREEN_MILITIA, promoted ? 20 : held ? 12 : 1);
	GROUP* attacker = CreateNewEnemyGroupDepartingFromSector(SECTOR(fromX, fromY), 0, held ? 3 : 0, army ? 20 : held ? 0 : 8, 0, 0, 0);
	for (int more = 0; army && more < 4; ++more)
		if (!CreateNewEnemyGroupDepartingFromSector(SECTOR(fromX, fromY), 0, 0, 20, 0, 0, 0)) attacker = nullptr;
	if (!attacker) { Finish(false, "fixture militia attacker creation failed"); return; }
	MoveSAIGroupToSector(&attacker, SECTOR(targetX, targetY), DIRECT, ASSAULT);
	if (!attacker || attacker->ubNextX != targetX || attacker->ubNextY != targetY)
	{ Finish(false, "fixture militia attacker did not set out for its target"); return; }
	if (whileLoaded)
	{
		// The stock way to move an arrival (DelayEnemyGroupsIfPathsCross).
		DeleteStrategicEvent(EVENT_GROUP_ARRIVAL, attacker->ubGroupID);
		SetGroupArrivalTime(attacker, GetWorldTotalMin() + 2);
		if (!AddStrategicEvent(EVENT_GROUP_ARRIVAL, attacker->uiArrivalTime, attacker->ubGroupID))
		{ Finish(false, "fixture could not reschedule the attackers' arrival"); return; }
	}
	std::printf("[co-op entry test] militia attack seeded: mode=%s; militia=%u; attackers=%u; group=%u; clock=%u\n", mode,
		unsigned(NumNonPlayerTeamMembersInSector(targetX, targetY, MILITIA_TEAM)), unsigned(attacker->ubGroupSize), unsigned(attacker->ubGroupID),
		GetWorldTotalSeconds());
	std::fflush(stdout);
}

// What a probe arranges so it need not walk for an hour, asked by a file:
//   visit X Y [N]  the single player's teleport (Ctrl+T on the map): the first
//                squad arrives at once, and stock's own arrival decides what waits
//                there; with N, at most N soldiers on the surface and on each level
//                below it, none of the queen's mobile reserves (ninety wait in the
//                palace) and no help from next door; a further 1 makes bloodcats
//                attack there and from then on, if they ever do in that sector
//                (gfAutoAmbush, stock's own cheat); and one more 1 starts a cutaway
//                scene in the same minute;
//   stand GRID SLOT  that merc stands on that tile of the secured sector;
//   queen-flees  the queen leaves the palace by the stairs, as when her turn's
//                action is AI_ACTION_TRAVERSE_DOWN;
//   kill PROFILE a merc's hit kills that person, as stock's attack code does;
//   shot-ducking a bullet kills the first merc in the half second in which they
//                duck down to cower;
//   doctor       on the map, every merc who lives is as fit as on the first day
//                (a long tour has no week to lie in bed);
//   faint        on the map, every merc who lives passes out;
//   contracts N  on the map, every AIM merc's contract ends in N minutes;
//   items X Y    on the map, what lies on the surface of that sector is counted;
//   quits HOW    on the map, the next merc on duty goes home soon without being asked:
//                1 a local recruit who has had no pay for two days (leaves at midnight),
//                2 the same, out cold by then, 3 one who can't stand a colleague in the
//                sector any longer (leaves within the hour); quits HOW M in M
//                minutes, also in a loaded quiet sector;
//   beset        on the map, a garrison of six and two army groups of five
//                soldiers and five elites stand in the squad's own sector, as
//                if they had come while nobody looked.
//   country N    on the map, every town but Tixa, Orta and Meduna and the SAM sites
//                D15, I8 and D2 become the players' through stock's own change of
//                control, with N militia in each sector, and the creature quest
//                begins; a sector where a patrol stands is left as it is. Five million
//                dollars pay the militia and the contracts for weeks.
// Looked at again while the campaign is busy.
void PollScenarioTrigger()
{
	const std::filesystem::path trigger("scenario-trigger.txt");
	if (controlledBattle != ControlledBattle::StarterVictory || !std::filesystem::exists(trigger)) return;
	std::string magic, what;
	int first = 0, second = 0, garrison = 0, ambush = 0, scene = 0;
	std::ifstream input(trigger);
	if (!(input >> magic >> what) || magic != "JA2_COOP_SCENARIO_V1") { Finish(false, "invalid scenario trigger"); return; }
	input >> first >> second >> garrison >> ambush >> scene;
	input.close();
	const bool doctor = what == "doctor", faint = what == "faint", beset = what == "beset", visit = what == "visit";
	const bool contracts = what == "contracts", items = what == "items", quits = what == "quits", clock = what == "clock";
	const bool infest = what == "infest", country = what == "country";
	// Contracts end and people quit in a loaded quiet sector as well.
	const bool onMap = doctor || faint || beset || visit || clock || country || ((contracts || items || quits || infest) && !IsJa2TacticalWorldLoaded());
	if (DedicatedCoopArrivalDecisionPending() || DedicatedCoopBattleNoticePending()) return;
	if (onMap ? IsJa2TacticalWorldLoaded() || GetCurrentScreen() != MAP_SCREEN || IsHeadlessPreBattleActive()
			: !IsJa2TacticalWorldLoaded() || GetCurrentScreen() != GAME_SCREEN || GetJa2PendingTacticalCombatActions() != 0) return;
	TacticalActor* merc = nullptr;
	for (SoldierID id = gTacticalStatus.Team[OUR_TEAM].bFirstID; id <= gTacticalStatus.Team[OUR_TEAM].bLastID && !merc; ++id)
	{
		auto* const actor = GetJa2SoldierRepository().resolve(id);
		if (actor && actor->roster().active() && actor->vitals().health() >= OKLIFE && actor->assignment().current() < ON_DUTY &&
			!actor->deployment().isBetweenSectors() && actor->deployment().groupId() && (onMap || actor->roster().inSector()))
			merc = actor;
	}
	static unsigned consumed = 0;
	std::filesystem::rename(trigger, "scenario-trigger.consumed." + std::to_string(++consumed));
	if (contracts || items)
	{
		unsigned found = 0, nowhere = 0;
		for (SoldierID id = gTacticalStatus.Team[OUR_TEAM].bFirstID; contracts && id <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++id)
		{
			auto* const actor = GetJa2SoldierRepository().resolve(id);
			if (!actor || !actor->roster().active() || !actor->vitals().health() || actor->assignment().current() == IN_TRANSIT ||
				actor->employment().mercenaryType() != MERC_TYPE__AIM_MERC) continue;
			actor->employment().endTime() = static_cast<INT32>(GetWorldTotalMin()) + first;
			++found;
		}
		if (const INT32 sector = items ? FindWorldItemSector(static_cast<INT16>(first), static_cast<INT16>(second), 0) : -1; sector != -1)
			for (const auto& item : gAllWorldItems.Items[sector])
				if (item.fExists)
				{
					found += item.object.ubNumberOfObjects;
					nowhere += TileIsOutOfBounds(item.sGridNo) != FALSE;
				}
		std::printf("[co-op entry test] %s %d,%d: found=%u nowhere=%u\n", what.c_str(), first, second, found, nowhere);
		std::fflush(stdout);
		return;
	}
	if (doctor || faint)
	{
		if (merc) ReportHostiles("on the map", merc->deployment().sectorX(), merc->deployment().sectorY());
		unsigned treated = 0;
		for (SoldierID id = gTacticalStatus.Team[OUR_TEAM].bFirstID; id <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++id)
		{
			auto* const actor = GetJa2SoldierRepository().resolve(id);
			if (!actor || !actor->roster().active() || !actor->vitals().health() || (actor->status().flags() & SOLDIER_VEHICLE) ||
				actor->assignment().current() == IN_TRANSIT || actor->assignment().current() == ASSIGNMENT_POW) continue;
			const INT8 health = faint ? static_cast<INT8>(OKLIFE - 1) : actor->vitals().maximumHealth();
			treated += actor->vitals().health() != health || actor->vitals().bleeding();
			actor->vitals().health() = health;
			actor->vitals().bleeding() = 0;
		}
		std::printf("[co-op entry test] %s %u: treated=%u\n", what.c_str(), consumed, treated);
		std::fflush(stdout);
		return;
	}
	if (clock)
	{
		// On to the next time it is so late, with everything that happens until then.
		const UINT32 now = GetWorldTotalMin(), day = 24 * 60, late = static_cast<UINT32>(first * 60 + second) % day;
		WarpGameTime(((late + day - now % day) % day) * NUM_SEC_IN_MIN, WARPTIME_PROCESS_EVENTS_NORMALLY);
		std::printf("[co-op entry test] scenario %u: clock %u:%02u\n", consumed, unsigned(GetWorldTotalMin() % day / 60),
			unsigned(GetWorldTotalMin() % 60));
		std::fflush(stdout);
		return;
	}
	if (country)
	{
		unsigned held = 0, refused = 0;
		for (INT16 y = 1; y <= 16; ++y)
			for (INT16 x = 1; x <= 16; ++x)
			{
				const UINT8 town = GetTownIdForSector(x, y);
				const bool sam = (x == 15 && y == 4) || (x == 8 && y == 9) || (x == 2 && y == 4);
				if (!sam && (town < FIRST_TOWN || town >= NUM_TOWNS || town == TIXA || town == ORTA || town == MEDUNA)) continue;
				auto& sector = SectorInfo[SECTOR(x, y)];
				sector.ubNumElites = sector.ubNumTroops = sector.ubNumAdmins = sector.ubNumTanks = sector.ubNumJeeps = sector.ubNumRobots = 0;
				if (StrategicMap[CALCULATE_STRATEGIC_INDEX(x, y)].fEnemyControlled) SetThisSectorAsPlayerControlled(x, y, 0, TRUE);
				if (StrategicMap[CALCULATE_STRATEGIC_INDEX(x, y)].fEnemyControlled) { ++refused; continue; }
				if (first > 0) StrategicAddMilitiaToSector(x, y, REGULAR_MILITIA, static_cast<UINT8>(first));
				++held;
			}
		InitCreatureQuest();
		// The mines pay nothing until somebody talks to their head miners: weeks of wages for so many militia.
		AddTransactionToPlayersBook(ANONYMOUS_DEPOSIT, 0, GetWorldTotalMin(), 5000000);
		std::printf("[co-op entry test] scenario %u: country sectors=%u refused=%u militia=%d lair=%d\n", consumed, held, refused, first,
			int(giLairID));
		std::fflush(stdout);
		return;
	}
	if (infest)
	{
		// Drassen is the players', with `first` militia in each of its sectors, and the creatures have a lair under it.
		// They attack the mine's sector in `second` minutes, through stock's own event.
		for (INT16 row = 2; row <= 4; ++row)
		{
			auto& sector = SectorInfo[SECTOR(13, row)];
			sector.ubNumElites = sector.ubNumTroops = sector.ubNumAdmins = sector.ubNumTanks = sector.ubNumJeeps = sector.ubNumRobots = 0;
			StrategicMap[CALCULATE_STRATEGIC_INDEX(13, row)].fEnemyControlled = FALSE;
			if (first > 0) StrategicAddMilitiaToSector(13, row, REGULAR_MILITIA, static_cast<UINT8>(first));
		}
		gfCreatureMeanwhileScenePlayed = TRUE;
		InitCreatureQuest();
		if (giLairID < 1 || gCreaturePlacements[giLairID].sAttackSourceX != 13 || gCreaturePlacements[giLairID].sAttackSourceY != 4)
		{ Finish(false, "the creatures did not settle under Drassen"); return; }
		if (auto* const mine = FindUnderGroundSector(13, 4, 1)) mine->ubNumCreatures = 0;	// stock then sends five, to the mine's sector
		if (!AddStrategicEvent(EVENT_CREATURE_ATTACK, GetWorldTotalMin() + second, SECTOR(13, 4)))
		{ Finish(false, "no event for the creatures"); return; }
		std::printf("[co-op entry test] scenario %u: infest lair=%d militia=%d at=%u\n", consumed, int(giLairID), first,
			unsigned(GetWorldTotalMin() + second));
		std::fflush(stdout);
		return;
	}
	if (what == "feeble")
	{
		// Every creature here goes down at the first bullet that hits.
		unsigned weakened = 0;
		auto& repository = GetJa2SoldierRepository();
		for (std::size_t slot = 0; slot < repository.capacity(); ++slot)
		{
			auto* const creature = repository.resolve(slot);
			if (!creature || !creature->roster().active() || !creature->roster().inSector() || creature->roster().team() != CREATURE_TEAM ||
				creature->vitals().health() <= OKLIFE) continue;
			creature->vitals().health() = OKLIFE;
			++weakened;
		}
		std::printf("[co-op entry test] scenario %u: feeble creatures=%u\n", consumed, weakened);
		std::fflush(stdout);
		return;
	}
	if (what == "shades")
	{
		unsigned lamps = 0;
		for (const LIGHT_SPRITE& light : LightSprites)
			lamps += (light.uiFlags & LIGHT_SPR_ACTIVE) && (light.uiFlags & LIGHT_SPR_ON) && !(light.uiFlags & (MERC_LIGHT | LIGHT_FLASH));
		const std::string name = "shades-" + std::to_string(consumed) + ".json";
		if (!WriteInstalledShades(name.c_str(), lamps)) { Finish(false, "the shades cannot be written"); return; }
		return;
	}
	if (!merc) { Finish(false, "no merc for the scenario"); return; }
	if (quits)
	{
		TacticalActor* colleague = nullptr;
		for (SoldierID id = gTacticalStatus.Team[OUR_TEAM].bFirstID; id <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++id)
		{
			auto* const actor = GetJa2SoldierRepository().resolve(id);
			if (actor && actor != merc && actor->roster().active() && actor->assignment().current() < ON_DUTY &&
				actor->deployment().sectorX() == merc->deployment().sectorX() &&
				actor->deployment().sectorY() == merc->deployment().sectorY()) colleague = actor;
		}
		auto& profile = gMercProfiles[merc->identity().profile()];
		merc->employment().mercenaryType() = MERC_TYPE__NPC;
		profile.Type = PROFILETYPE_RPC;
		profile.sSalary = first == 3 ? 0 : 20000;
		profile.iBalance = first == 3 ? 0 : -2 * 20000;
		if (first == 2) merc->vitals().health() = CONSCIOUSNESS - 1;
		if (first == 3 && colleague)
		{
			profile.bHated[0] = static_cast<INT16>(colleague->identity().profile());
			profile.bHatedTime[0] = 10;
			profile.bHatedCount[0] = 1;
		}
		if (first < 1 || first > 3 || (first == 3 && !colleague) || (first != 3 && LaptopSaveInfo.iCurrentBalance >= 3 * 20000))
		{ Finish(false, "nobody can quit as asked"); return; }
		// Soon, for a sector where the clock runs at the tactical rate.
		if (second > 0 && !AddStrategicEvent(first == 3 ? EVENT_HOURLY_UPDATE : EVENT_MERC_DAILY_UPDATE, GetWorldTotalMin() + second, 0))
		{ Finish(false, "no event for the one who quits"); return; }
		std::printf("[co-op entry test] quits %d,%d: found=%u nowhere=0\n", first, second, unsigned(merc->identity().id()));
		std::fflush(stdout);
		return;
	}
	if (beset)
	{
		const INT16 x = merc->deployment().sectorX(), y = merc->deployment().sectorY();
		SectorInfo[SECTOR(x, y)].ubNumTroops = 6;
		for (int group = 0; group < 2; ++group)
			if (!CreateNewEnemyGroupDepartingFromSector(SECTOR(x, y), 0, 5, 5, 0, 0, 0)) { Finish(false, "no army group for the scenario"); return; }
		gGameExternalOptions.gfAllowReinforcements = FALSE;
		ReportHostiles("beset", x, y);
	}
	else if (visit)
	{
		if (first < 1 || first > 16 || second < 1 || second > 16) { Finish(false, "invalid sector to visit"); return; }
		const INT16 x = static_cast<INT16>(first), y = static_cast<INT16>(second);
		char map[50]{};
		GetMapFileName(x, y, 0, map, FALSE, TRUE);
		const bool exists = MapExists(reinterpret_cast<UINT8*>(map)) != FALSE;
		const auto thin = [garrison](auto& sector) {
			int left = garrison;
			for (auto* const count : {&sector.ubNumElites, &sector.ubNumTroops, &sector.ubNumAdmins})
			{
				if (*count > left) *count = static_cast<std::remove_reference_t<decltype(*count)>>(left);
				left -= *count;
			}
			sector.ubNumTanks = 0; sector.ubNumJeeps = 0; sector.ubNumRobots = 0;
		};
		if (garrison > 0)
		{
			thin(SectorInfo[SECTOR(x, y)]);
			for (UINT8 z = 1; z <= 3; ++z)
				if (auto* const below = FindUnderGroundSector(x, y, z)) thin(*below);
			for (GROUP* group = gpGroupList; group;)
			{
				GROUP* const next = group->next;
				if (group->usGroupTeam == ENEMY_TEAM && group->ubSectorX == x && group->ubSectorY == y)
				{
					ClearPreviousAIGroupAssignment(group);
					RemovePGroup(group);
				}
				group = next;
			}
			gGameExternalOptions.gfAllowReinforcements = FALSE;
		}
		// It stays on: the waiting decision remembers it.
		if (ambush) gfAutoAmbush = TRUE;
		if (scene) BeginSceneInTheSameMinute();
		// From a side one can travel in from: west of D2, say, is only sea.
		INT16 fromX = static_cast<INT16>(x > 1 ? x - 1 : x + 1), fromY = y;
		for (const auto [side, dx, dy] : {std::array<int, 3>{WEST_STRATEGIC_MOVE, -1, 0}, {EAST_STRATEGIC_MOVE, 1, 0},
				{NORTH_STRATEGIC_MOVE, 0, -1}, {SOUTH_STRATEGIC_MOVE, 0, 1}})
		{
			if (SectorIsImpassable(static_cast<INT16>(SECTOR(x, y)), static_cast<UINT8>(side))) continue;
			fromX = static_cast<INT16>(x + dx); fromY = static_cast<INT16>(y + dy);
			break;
		}
		if (exists) PlaceGroupInSector(merc->deployment().groupId(), fromX, fromY, x, y, 0, TRUE);
		std::printf("[co-op entry test] visit %u: sector=%d,%d map=%s exists=%u enemies=%u decision=%u\n", consumed, x, y, map,
			exists ? 1u : 0u, static_cast<unsigned>(NumNonPlayerTeamMembersInSector(x, y, ENEMY_TEAM)),
			DedicatedCoopArrivalDecisionPending() ? 1u : 0u);
	}
	else if (what == "stand")
	{
		auto* const walker = second >= 0 && second < TOTAL_SOLDIERS ? GetJa2SoldierRepository().resolve(SoldierID(static_cast<UINT16>(second))) : nullptr;
		const bool stands = walker && walker->roster().active() && walker->roster().inSector() && walker->roster().team() == OUR_TEAM &&
			(walker->position().gridNo() == first || TeleportSoldier(walker, first, TRUE) != FALSE);
		std::printf("[co-op entry test] scenario %u: stand grid=%d merc=%d done=%u\n", consumed, first, second, stands ? 1u : 0u);
	}
	else if (what == "flare")
	{
		// As a break light that has just landed there: tile, minutes, radius.
		const INT32 light = first > 0 && first < WORLD_MAX ? NewLightEffect(first, static_cast<UINT8>(second), static_cast<UINT8>(garrison)) : -1;
		std::printf("[co-op entry test] scenario %u: flare grid=%d burns=%u\n", consumed, first, light != -1 ? 1u : 0u);
	}
	else if (what == "shot-ducking")
	{
		// The next bullet of a burst finds a merc who has just ducked down to cower.
		merc->animationActivity().nonInterruptible() = FALSE;
		const UINT16 duck = gAnimControl[merc->animationPlayback().state()].ubEndHeight == ANIM_STAND ? UINT16(START_COWER) : UINT16(START_COWER_CROUCHED);
		const bool ducks = TacticalActorAnimationTransitions::changeState(*merc, duck, 0, TRUE) &&
			merc->animationPlayback().state() == duck && merc->animationActivity().nonInterruptible();
		TacticalActorDamageResolution::applyHit(*merc, GLOCK_17, 10000, 0, merc->position().direction(), 320, NOBODY,
			FIRE_WEAPON_NO_SPECIAL, AIM_SHOT_TORSO, 0, NOWHERE);
		std::printf("[co-op entry test] scenario %u: shot while ducking merc=%u ducked=%u health=%d\n", consumed,
			unsigned(merc->identity().id()), ducks ? 1u : 0u, int(merc->vitals().health()));
	}
	else if (what == "queen-flees" || what == "kill")
	{
		const UINT8 profile = what == "kill" ? static_cast<UINT8>(first) : static_cast<UINT8>(QUEEN);
		TacticalActor* const person = FindSoldierByProfileID(profile, FALSE);
		const bool here = person && person->roster().active() && person->roster().inSector() && person->vitals().health() > 0;
		if (here && what == "kill")
			TacticalActorDamageResolution::applyHit(*person, 0, 10000, 0, person->position().direction(), 320,
				merc->identity().id(), FIRE_WEAPON_NO_SPECIAL, person->attackSelection().shotLocation(), 0, NOWHERE);
		else if (here)
		{
			gMercProfiles[profile].bSectorZ++;
			gMercProfiles[profile].fUseProfileInsertionInfo = FALSE;
			TacticalRemoveSoldier(person->identity().id());
			CheckForEndOfBattle(TRUE);
		}
		std::printf("[co-op entry test] scenario %u: %s profile=%u here=%u level=%d\n", consumed, what.c_str(), unsigned(profile),
			here ? 1u : 0u, int(gMercProfiles[profile].bSectorZ));
	}
	else { Finish(false, "unknown scenario"); return; }
	std::fflush(stdout);
}

// Fixture-only (JA2_COOP_ENTRY_TOUGH=1): two clients play out one battle after the other,
// which four starters with pistols don't live through. In each battle the mercs get a good
// rifle and a veteran's skills, and at the start of each of their turns whoever lives is fit
// again, with a full magazine. Between the turns nobody runs out of breath on the way to the
// next enemy: that takes most of an hour to come back. Everything else is the game's.
void PollToughSquad()
{
	if (!std::getenv("JA2_COOP_ENTRY_TOUGH") || !gfProgramIsRunning) return;
	static std::uint64_t lastWorld = 0, lastTurn = 0;
	const auto world = CaptureJa2TacticalWorld();
	if (world.loaded && !world.turn.inCombat)
		for (SoldierID id = gTacticalStatus.Team[OUR_TEAM].bFirstID; id <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++id)
			if (auto* const merc = GetJa2SoldierRepository().resolve(id); merc && merc->roster().active() &&
				merc->roster().inSector() && merc->vitals().health() >= OKLIFE && merc->vitals().breath() < 40)
			{
				merc->vitals().breath() = merc->vitals().maximumBreath();
				merc->vitals().breathReduction() = 0;
			}
	if (!world.loaded || !world.turn.inCombat || world.turn.currentTeam != OUR_TEAM || world.turn.pendingCombatActions ||
		(world.worldGeneration == lastWorld && world.turnSerial == lastTurn)) return;
	const bool first = world.worldGeneration != lastWorld;
	lastWorld = world.worldGeneration; lastTurn = world.turnSerial;
	for (SoldierID id = gTacticalStatus.Team[OUR_TEAM].bFirstID; id <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++id)
	{
		auto* const merc = GetJa2SoldierRepository().resolve(id);
		if (!merc || !merc->roster().active() || !merc->roster().inSector() || merc->vitals().health() <= 0 ||
			(merc->status().flags() & (SOLDIER_DEAD | SOLDIER_VEHICLE))) continue;
		auto& gun = merc->inventory()[HANDPOS];
		// Stock makes a hit merc drop the gun now and then; the test players do not pick it
		// up again, so an empty hand gets a fresh rifle at the start of the players' turn.
		const bool dropped = !first && !gun.exists();
		if (OBJECTTYPE rifle; ((first && gun.usItem != FNFAL) || dropped) && CreateItem(FNFAL, 100, &rifle))
		{
			if (dropped) std::printf("[co-op entry test] re-armed: slot=%u\n", static_cast<unsigned>(id.i));
			DeleteObj(&merc->inventory()[SECONDHANDPOS]);
			gun = rifle;
			merc->statistics().marksmanship() = merc->statistics().agility() = merc->statistics().dexterity() =
				merc->statistics().mechanical() = merc->statistics().explosives() = 95;
			merc->statistics().experienceLevel() = 8;
		}
		// Some doors hold against every kick; a player then picks the lock, so each
		// merc of the test squad carries a locksmith's kit as a player's would.
		if (OBJECTTYPE kit; first && FindLocksmithKit(merc) == NO_SLOT && CreateItem(LOCKSMITHKIT, 100, &kit))
			AutoPlaceObject(merc, &kit, FALSE);
		if (gun.exists() && Item[gun.usItem].usItemClass == IC_GUN)
		{
			gun[0]->data.gun.ubGunShotsLeft = GetMagSize(&gun);
			gun[0]->data.gun.bGunStatus = gun[0]->data.gun.bGunAmmoStatus = 100;
		}
		merc->vitals().health() = merc->vitals().maximumHealth();
		merc->vitals().bleeding() = 0;
		// As stock's own full restore: the breath spent is kept apart and every stock
		// deduction recomputes breath from it, so it must be cleared too.
		merc->vitals().breath() = merc->vitals().maximumBreath();
		merc->vitals().breathReduction() = 0;
	}
}

// Same mode: when nobody has fought for a while, where the enemies are who are left, and
// whether a merc could walk to them as the doors stand. The log then tells a poor search
// from an enemy no player can get at.
void ReportHiddenEnemies()
{
	if (!std::getenv("JA2_COOP_ENTRY_TOUGH") || !gfProgramIsRunning) return;
	static auto next = std::chrono::steady_clock::now();
	const auto now = std::chrono::steady_clock::now();
	const auto world = CaptureJa2TacticalWorld();
	if (!world.loaded || world.turn.inCombat) { next = now + std::chrono::seconds(60); return; }
	if (now < next) return;
	next = now + std::chrono::seconds(60);
	TacticalActor* walker = nullptr;
	for (SoldierID id = gTacticalStatus.Team[OUR_TEAM].bFirstID; id <= gTacticalStatus.Team[OUR_TEAM].bLastID && !walker; ++id)
		if (auto* const merc = GetJa2SoldierRepository().resolve(id); merc && merc->roster().active() &&
			merc->roster().inSector() && merc->vitals().health() >= OKLIFE && merc->position().level() == 0) walker = merc;
	for (SoldierID id = gTacticalStatus.Team[ENEMY_TEAM].bFirstID; walker && id <= gTacticalStatus.Team[ENEMY_TEAM].bLastID; ++id)
	{
		auto* const enemy = GetJa2SoldierRepository().resolve(id);
		if (!enemy || !enemy->roster().active() || !enemy->roster().inSector() || enemy->vitals().health() <= 0) continue;
		UINT8 direction = 0;
		const INT32 grid = enemy->position().gridNo();
		const bool path = enemy->position().level() == 0 &&
			FindBestPathForMoveAdmission(*walker, grid, 0, WALKING, direction, nullptr, false);
		std::printf("[co-op entry test] still hidden: slot=%u grid=%d x=%d y=%d level=%d life=%d room=%u path=%d from=%d\n",
			unsigned(id.i), grid, grid % WORLD_COLS, grid / WORLD_COLS, enemy->position().level(), enemy->vitals().health(),
			unsigned(gusWorldRoomInfo[grid]), int(path), walker->position().gridNo());
		std::fflush(stdout);
	}
}

void PollControlledBattleTrigger()
{
	if (controlledBattle == ControlledBattle::None || controlledBattleSeeded || !gfProgramIsRunning) return;
	static auto nextPoll = std::chrono::steady_clock::now();
	const auto now = std::chrono::steady_clock::now();
	if (now < nextPoll) return;
	nextPoll = now + std::chrono::milliseconds(25);
	PollScenarioTrigger();
	const std::filesystem::path trigger("controlled-battle-trigger.txt");
	if (!std::filesystem::exists(trigger)) return;
	if (controlledBattle == ControlledBattle::StarterVictory)
	{
		// A newly created campaign's starter battle, with no pinned cohort. Seed
		// only enemy incapacitation; native end-of-battle processing decides the
		// victory, history and sector control, and the runtime owns the rest.
		std::string magic, requestedOutcome, extra;
		std::uint64_t requestedWorld = 0, requestedTurn = 0;
		std::ifstream input(trigger);
		if (std::filesystem::is_symlink(trigger) || !std::filesystem::is_regular_file(trigger) ||
			!(input >> magic >> requestedOutcome >> requestedWorld >> requestedTurn) || (input >> extra) ||
			magic != "JA2_COOP_CONTROLLED_BATTLE_V1" ||
			(requestedOutcome != "starter-victory" && requestedOutcome != "starter-defeat") ||
			!requestedWorld || !requestedTurn)
		{ Finish(false, "invalid starter victory trigger"); return; }
		input.close();
		// One seeded victory per turn of a loaded battle world; each trigger is
		// consumed under its own name and can never be replayed. A later turn of
		// the same world is stock's second wave: when the last enemy falls and
		// the army knows of the mercs, troops from next door come at once.
		static std::uint64_t lastSeededWorld = 0, lastSeededTurn = 0;
		static unsigned consumed = 0;
		// A shot, a fall or a line of fire still under way ends by itself: look
		// again then. One that never ends is refused by name below.
		static auto busySince = std::chrono::steady_clock::time_point{};
		if (const auto busy = CaptureJa2TacticalWorld(); busy.loaded && busy.worldGeneration == requestedWorld &&
			busy.turnSerial == requestedTurn && busy.turn.pendingCombatActions)
		{
			if (busySince == std::chrono::steady_clock::time_point{}) busySince = now;
			if (now - busySince < std::chrono::seconds(30)) return;
		}
		busySince = {};
		// Nobody bleeds out in a tank: a shell hits each one first, and the rest
		// follows once the wrecks have burnt out.
		static unsigned shells = 0;
		if (requestedOutcome == "starter-victory" && shells < 200)
		{
			auto& people = GetJa2SoldierRepository();
			TacticalActor* gunner = nullptr;
			std::vector<TacticalActor*> tanks;
			for (std::size_t slot = 0; slot < people.capacity(); ++slot)
			{
				auto* const actor = people.resolve(slot);
				if (!actor || !actor->roster().active() || !actor->roster().inSector() || actor->vitals().health() <= 0) continue;
				if (actor->roster().team() == OUR_TEAM) gunner = gunner ? gunner : actor;
				else if (actor->roster().team() == ENEMY_TEAM && ARMED_VEHICLE(actor)) tanks.push_back(actor);
			}
			if (gunner && !tanks.empty())
			{
				for (auto* const tank : tanks)
					DamageSoldierFromBlast(tank->identity().id(), gunner->identity().id(), tank->position().gridNo(), 1000, 1000, 0, TANK_SHELL, 0);
				shells += static_cast<unsigned>(tanks.size());
				std::printf("[co-op entry test] a shell hits %zu tank(s)\n", tanks.size());
				std::fflush(stdout);
				return;
			}
		}
		std::filesystem::rename(trigger, "controlled-battle-trigger.consumed." + std::to_string(++consumed));
		// The same turn again: reinforcements came in at once, as when the sector could
		// not hold them all. Without living enemies the win is refused below.
		if (requestedWorld < lastSeededWorld || (requestedWorld == lastSeededWorld && requestedTurn < lastSeededTurn))
		{ Finish(false, "starter victory trigger for an earlier turn"); return; }
		const auto world = CaptureJa2TacticalWorld();
		// The turn changed while the trigger was under way, as when a merc gets
		// an interrupt just then. Nothing is seeded; the probe asks again.
		if (world.loaded && world.worldGeneration == requestedWorld && (world.turnSerial > requestedTurn ||
			(world.turn.inCombat && world.turn.currentTeam != OUR_TEAM)))
		{
			std::printf("[co-op entry test] seeded win came too late: turn %llu, now %llu\n",
				static_cast<unsigned long long>(requestedTurn), static_cast<unsigned long long>(world.turnSerial));
			std::fflush(stdout);
			return;
		}
		lastSeededWorld = requestedWorld; lastSeededTurn = requestedTurn;
		const char* const notIdle =
			!world.loaded ? "no world loaded" :
			world.worldGeneration != requestedWorld ? "another world" :
			world.turnSerial != requestedTurn ? "another turn" :
			world.turn.pendingCombatActions ? "combat actions pending" :
			(world.turn.inCombat && world.turn.currentTeam != OUR_TEAM) ? "not the players' turn" :
			DedicatedCoopArrivalDecisionPending() ? "arrival decision pending" :
			DedicatedCoopSurrenderPending() ? "surrender pending" :
			DedicatedCoopBattleNoticePending() ? "battle notice pending" : nullptr;
		if (notIdle != nullptr)
		{
			std::printf("[co-op entry test] starter victory refused: %s\n", notIdle);
			Finish(false, "starter victory lacks an idle native starter battle with enemies");
			return;
		}
		if (requestedOutcome == "starter-defeat")
		{
			// The squad is wiped out: all but one die at once, the last one goes
			// down, and stock's end of the battle does the rest (the losers' fate,
			// history, the lost sector and the notice).
			std::vector<TacticalActor*> squad;
			for (SoldierID id = gTacticalStatus.Team[OUR_TEAM].bFirstID; id <= gTacticalStatus.Team[OUR_TEAM].bLastID; ++id)
			{
				auto* merc = GetJa2SoldierRepository().resolve(id);
				if (merc && merc->roster().active() && merc->roster().inSector() && merc->vitals().health() > 0 &&
					!(merc->status().flags() & SOLDIER_DEAD)) squad.push_back(merc);
			}
			if (squad.empty()) { Finish(false, "starter defeat has no mercs"); return; }
			for (auto* merc : squad)
			{
				merc->vitals().health() = merc == squad.back() ? 1 : 0;
				merc->vitals().bleeding() = 0;
				BOOLEAN madeCorpse = FALSE;
				if (merc != squad.back()) HandleSoldierDeath(merc, &madeCorpse);
			}
			if (!CheckForEndOfBattle(FALSE) || IsJa2TacticalCombatActive() || gTacticalStatus.fLastBattleWon ||
				!DedicatedCoopBattleNoticePending())
			{ Finish(false, "native starter defeat did not produce its battle notice"); return; }
			FinishAnySkullPanelAnimations();
			std::printf("[co-op controlled battle] seeded outcome=starter-defeat world=%llu turn=%llu mercs=%zu; awaiting native return\n",
				static_cast<unsigned long long>(world.worldGeneration), static_cast<unsigned long long>(world.turnSerial), squad.size());
			std::fflush(stdout);
			return;
		}
		// Bloodcats nobody has seen yet: the battle begins as if one had seen a merc.
		if (NumEnemyInSector() == 0 && HostileBloodcatsPresent())
		{
			MakeBloodcatsHostile();
			if (!IsJa2TacticalCombatActive()) EnterCombatMode(OUR_TEAM);
		}
		std::vector<TacticalActor*> enemies;
		auto& repository = GetJa2SoldierRepository();
		for (std::size_t slot = 0; slot < repository.capacity(); ++slot)
		{
			auto* enemy = repository.resolve(slot);
			if (!enemy || !enemy->roster().active() || !enemy->roster().inSector() ||
				enemy->roster().team() == OUR_TEAM || (enemy->status().flags() & SOLDIER_DEAD)) continue;
			// Stock's battle also goes on while other hostiles stand: bloodcats
			// beside the soldiers, say.
			if (enemy->roster().team() != ENEMY_TEAM)
			{
				if (enemy->vitals().health() > 0 && !enemy->aiBehavior().neutral() && enemy->roster().side() != OUR_TEAM)
					enemies.push_back(enemy);
				continue;
			}
			if (enemy->vitals().health() <= 0 || enemy->aiBehavior().neutral() || enemy->roster().side() == OUR_TEAM)
			{ Finish(false, "starter victory contains an unsupported enemy death or allegiance"); return; }
			enemies.push_back(enemy);
		}
		if (enemies.empty()) { Finish(false, "starter victory has no native enemies"); return; }
		for (auto* enemy : enemies) { enemy->vitals().health() = 1; enemy->vitals().bleeding() = 0; }
		const bool ended = CheckForEndOfBattle(FALSE) != FALSE;
		// The next group may join as the last enemy falls; the battle then goes on against that
		// group, and the probe asks again (win_every_wave).
		const bool nextWave = ended && IsJa2TacticalCombatActive() && NumCapableEnemyInSector() > 0 &&
			!DedicatedCoopBattleNoticePending();
		if (!nextWave && (!ended || IsJa2TacticalCombatActive() || !gTacticalStatus.fLastBattleWon ||
			DedicatedCoopBattleNoticePending()))
		{
			std::printf("[co-op entry test] the battle goes on: ended=%d pending-actions=%d combat=%d won=%d notice=%d killed=%zu capable=%d waiting=%d\n",
				int(ended), int(GetJa2PendingTacticalCombatActions()), int(IsJa2TacticalCombatActive()), int(gTacticalStatus.fLastBattleWon),
				int(DedicatedCoopBattleNoticePending()), enemies.size(), int(NumCapableEnemyInSector()), int(gfPendingNonPlayerTeam[ENEMY_TEAM]));
			Finish(false, "native starter victory failed to resolve"); return;
		}
		std::printf("[co-op controlled battle] seeded outcome=starter-victory world=%llu turn=%llu enemies=%zu; awaiting native return\n",
			static_cast<unsigned long long>(world.worldGeneration), static_cast<unsigned long long>(world.turnSerial), enemies.size());
		if (nextWave) std::printf("[co-op entry test] the next group joined at once: capable=%d\n", int(NumCapableEnemyInSector()));
		std::fflush(stdout);
		if (world.sector.z == 0 && !nextWave) ReportHostiles("after the seeded win", world.sector.x, world.sector.y);
		return;
	}
	const bool capture = controlledBattle == ControlledBattle::Capture;
	const bool victory = controlledBattle == ControlledBattle::Victory;
	const char* outcome = victory ? "victory" : capture ? "capture" : "defeat";
	std::string magic, requestedOutcome, extra;
	std::uint64_t requestedWorld = 0, requestedTurn = 0;
	std::ifstream input(trigger);
	if (std::filesystem::is_symlink(trigger) || !std::filesystem::is_regular_file(trigger) ||
		!(input >> magic >> requestedOutcome >> requestedWorld >> requestedTurn) || (input >> extra) ||
		magic != "JA2_COOP_CONTROLLED_BATTLE_V1" || requestedOutcome != outcome || !requestedWorld || !requestedTurn ||
		std::filesystem::exists("controlled-battle-trigger.consumed"))
	{ Finish(false, "invalid or repeated controlled battle trigger"); return; }
	input.close();
	std::filesystem::rename(trigger, "controlled-battle-trigger.consumed");
	controlledBattleSeeded = true; // A native partial transition is never replayed.
	const auto world = CaptureJa2TacticalWorld();
	CoopSession::CoopCampaignEconomy before;
	if (!world.loaded || world.worldGeneration != requestedWorld || world.turnSerial != requestedTurn ||
		!(world.sector == (TacticalWorldSession::Sector{9, 1, 0})) || world.turn.pendingCombatActions ||
		(world.turn.inCombat && world.turn.currentTeam != OUR_TEAM) ||
		DedicatedCoopArrivalDecisionPending() || DedicatedCoopSurrenderPending() || DedicatedCoopBattleNoticePending() ||
		CaptureDedicatedCoopCampaignEconomy(before) || before.rosterCount != 5 || before.mercenaryCount != 5 ||
		before.balance != 13640 || gStrategicStatus.ubNumCapturedForRescue ||
		gubQuest[QUEST_HELD_IN_ALMA] != QUESTNOTSTARTED || GetTacticalTeamMenInSector(ENEMY_TEAM) <= 0)
	{ Finish(false, "controlled loss lacks its exact idle native A9 battle and pending-hire cohort"); return; }
	std::vector<std::size_t> ordinary;
	unsigned pendingCount = 0;
	for (std::size_t i = 0; i < before.rosterCount; ++i)
	{
		const auto& row = before.roster[i];
		auto* actor = ResolveJa2TacticalEntity(row.actor);
		if (!actor || row.vehicle || row.betweenSectors)
		{ Finish(false, "controlled loss contains an unresolved or unsupported actor"); return; }
		if (row.pendingHire)
		{
			if (row.profile != 6 || row.assignment != IN_TRANSIT || row.inSector || row.group.valid() ||
				row.arrivalMinutes != 2250 || row.contractEndMinutes != 13740)
			{ Finish(false, "controlled loss changed the independent pending hire"); return; }
			++pendingCount;
		}
		else
		{
			if (row.assignment != FIRST_SQUAD || row.x != 9 || row.y != 1 || row.z || !row.inSector ||
				!row.group.valid() || actor->vitals().health() < OKLIFE || (actor->status().flags() & SOLDIER_DEAD))
			{ Finish(false, "controlled loss needs four healthy, placed ordinary defenders"); return; }
			ordinary.push_back(i);
		}
	}
	if (pendingCount != 1 || ordinary.size() != 4)
	{ Finish(false, "controlled loss has an invalid roster partition"); return; }
	const auto flights = []() {
		std::vector<std::pair<CampaignEventId, CampaignEventSnapshot>> result;
		for (auto* event = GetJa2CampaignEventQueue().head(); event; event = event->next)
			if (event->callbackId == EVENT_DELAYED_HIRING_OF_MERC) result.emplace_back(event->id, event->snapshot());
		return result;
	};
	const auto beforeFlights = flights();
	if (beforeFlights.size() != 1) { Finish(false, "controlled loss lost its exact pending flight"); return; }
	const auto clock = GetWorldTotalSeconds();
	if (victory)
	{
		// Seed incapacitation only in this disposable host. Native end-of-battle
		// processing applies the actual blood-loss damage, enemy group deaths,
		// history, morale and sector control; the runtime owns drain/checkpoint.
		// Never declare a win, delete a group or write a campaign flag here.
		std::vector<TacticalActor*> enemies;
		auto& repository = GetJa2SoldierRepository();
		for (std::size_t slot = 0; slot < repository.capacity(); ++slot)
		{
			auto* enemy = repository.resolve(slot);
			if (!enemy || !enemy->roster().active() || !enemy->roster().inSector() ||
				enemy->roster().team() != ENEMY_TEAM || (enemy->status().flags() & SOLDIER_DEAD)) continue;
			if (enemy->vitals().health() <= 0 || enemy->aiBehavior().neutral() || enemy->roster().side() == OUR_TEAM)
			{ Finish(false, "controlled victory contains an unsupported enemy death or allegiance"); return; }
			enemies.push_back(enemy);
		}
		if (enemies.empty()) { Finish(false, "controlled victory has no native enemies"); return; }
		for (auto* enemy : enemies)
		{
			enemy->vitals().health() = 1;
			enemy->vitals().bleeding() = 0;
		}
		CoopSession::CoopCampaignEconomy after;
		if (!CheckForEndOfBattle(FALSE) || IsJa2TacticalCombatActive() || !gTacticalStatus.fLastBattleWon ||
			DedicatedCoopBattleNoticePending() || CaptureDedicatedCoopCampaignEconomy(after) ||
			!CoopSession::SameCoopCampaignEconomyContent(before, after) ||
			GetWorldTotalSeconds() != clock || flights() != beforeFlights)
		{ Finish(false, "native controlled victory changed the cohort, pending flight or failed to resolve"); return; }
		std::printf("[co-op controlled battle] seeded outcome=victory world=%llu turn=%llu clock=%u enemies=%zu; awaiting native return\n",
			static_cast<unsigned long long>(world.worldGeneration), static_cast<unsigned long long>(world.turnSerial), clock, enemies.size());
		std::fflush(stdout);
		return;
	}
	// Only the opt-in fixture writes these health preconditions. Native death
	// handling removes graphics/inventory; CheckForEndOfBattle decides whether
	// the remaining incapacitated merc(s) die or are captured, publishes history
	// and sector loss, and invokes the real timer/notice path. Never call a notice,
	// acknowledgement, unload or checkpoint function on behalf of the clients.
	const auto initialDeaths = capture ? 2u : 3u;
	for (std::size_t i = 0; i < ordinary.size(); ++i)
	{
		auto* actor = ResolveJa2TacticalEntity(before.roster[ordinary[i]].actor);
		actor->vitals().health() = i < initialDeaths ? 0 : 1;
		actor->vitals().bleeding() = 0;
	}
	for (std::size_t i = 0; i < initialDeaths; ++i)
	{
		BOOLEAN madeCorpse = FALSE;
		HandleSoldierDeath(ResolveJa2TacticalEntity(before.roster[ordinary[i]].actor), &madeCorpse);
	}
	if (!CheckForEndOfBattle(FALSE) || IsJa2TacticalCombatActive() || gTacticalStatus.fLastBattleWon ||
		!DedicatedCoopBattleNoticePending())
	{ Finish(false, "native loss did not produce its held battle notice"); return; }
	FinishAnySkullPanelAnimations();
	CoopSession::CoopCampaignEconomy expected = before, after;
	for (std::size_t i = 0; i < ordinary.size(); ++i)
	{
		auto& row = expected.roster[ordinary[i]];
		const bool prisoner = capture && i >= initialDeaths;
		row.assignment = prisoner ? ASSIGNMENT_POW : ASSIGNMENT_DEAD;
		row.group = {};
		if (prisoner)
		{
			row.inSector = false;
			row.x = gModSettings.ubInitialPOWSectorX; row.y = gModSettings.ubInitialPOWSectorY; row.z = 0;
		}
	}
	if (CaptureDedicatedCoopCampaignEconomy(after) || !CoopSession::SameCoopCampaignEconomyContent(expected, after) ||
		GetWorldTotalSeconds() != clock || flights() != beforeFlights || !GamePaused())
	{ Finish(false, "native loss changed a contract, pending flight, clock or expected death/prisoner partition"); return; }
	std::printf("[co-op controlled battle] seeded outcome=%s world=%llu turn=%llu clock=%u; awaiting real player acknowledgement\n",
		outcome, static_cast<unsigned long long>(world.worldGeneration), static_cast<unsigned long long>(world.turnSerial), clock);
	std::fflush(stdout);
}

void RunEntryFixture()
{
	const char* mode = std::getenv("JA2_COOP_ENTRY_TEST_MODE");
	if (!mode) mode = "spread";
	const bool forced = std::strcmp(mode, "forced") == 0;
	const bool ambushSpread = std::strcmp(mode, "ambush-spread") == 0;
	const bool failedLoad = std::strcmp(mode, "failed-load") == 0;
	const bool observe = std::strcmp(mode, "observe") == 0;
	const bool retreat = std::strcmp(mode, "retreat") == 0;
	const bool travel = std::strcmp(mode, "travel-seed") == 0;
	if (!forced && !ambushSpread && !failedLoad && !observe && !retreat && !travel && std::strcmp(mode, "spread") != 0)
	{ Finish(false, "unknown fixture mode"); return; }
	if (IsJa2TacticalWorldLoaded() || DedicatedCoopArrivalDecisionPending())
	{ Finish(false, "fixture requires a fresh worldless campaign"); return; }
	// Native reinforcement creation forbids a player-occupied source sector.
	// Create the hostile group before placing fixture mercs; otherwise it queues
	// an invariant-warning dialog which makes the later battle context invalid.
	auto& sector = SectorInfo[SECTOR(10, 1)];
	sector.ubGarrisonID = NO_GARRISON;
	sector.ubNumAdmins = sector.ubNumTroops = sector.ubNumElites = 0;
	if (!CreateNewEnemyGroupDepartingFromSector(SECTOR(10, 1), 0, 7, 0, 0, 0, 0))
	{ Finish(false, "fixture enemy group creation failed"); return; }

	// Explicit fixture setup only. These are not shipping travel/arrival calls.
	std::vector<TacticalEntityId> actors(travel ? DedicatedCoopStarterRosterSize : 2);
	std::size_t count = 0;
	for (SoldierID slot = gTacticalStatus.Team[OUR_TEAM].bFirstID;
		slot <= gTacticalStatus.Team[OUR_TEAM].bLastID && count < actors.size(); ++slot)
	{
		auto* actor = GetJa2SoldierRepository().resolve(slot);
		if (!actor || !actor->roster().active() || actor->assignment().current() != IN_TRANSIT) continue;
		actor->deployment().setSector(travel ? 9 : 10, 1, 0);
		if (retreat) actor->deployment().previousSectorId() = SECTOR(9, 1);
		actor->deployment().strategicInsertionCode() = INSERTION_CODE_WEST;
		actor->statistics().leadership() = ambushSpread ? 95 : 0;
		actor->statistics().experienceLevel() = ambushSpread ? 10 : 1;
		if (!AddCharacterToSquad(actor, FIRST_SQUAD)) { Finish(false, "native fixture squad assignment failed"); return; }
		actors[count++] = GetJa2TacticalEntityId(*actor);
	}
	if (count != actors.size()) { Finish(false, "fixture needs two initialized hired actors"); return; }
	auto* first = ResolveJa2TacticalEntity(actors[0]);
	auto* group = GetGroup(first->deployment().groupId());
	if (!group) { Finish(false, "fixture group missing"); return; }
	group->ubPrevX = 9; group->ubPrevY = 1;
	group->uiFlags &= ~GROUPFLAG_JUST_RETREATED_FROM_BATTLE;
	// Preserve the trait system used when native profiles and actors were loaded.
	// Changing it here writes incompatible trait IDs into the cold seed.
	if (!travel) gGameOptions.fNewTraitSystem = FALSE;
	gGameExternalOptions.gfAllowReinforcements = FALSE;
	// Exercise native encirclement rather than depending on installed options
	// or whether an enemy's original map placement happens to need relocation.
	if (forced || ambushSpread) gGameExternalOptions.uAmbushEnemyEncircle = 2;
	gfHighPotentialForAmbush = gfCantRetreatInPBI = FALSE;
	gfAutoAmbush = forced || ambushSpread;
	SetEnemyEncounterCode(ENEMY_ENCOUNTER_CODE);
	CoopSession::CoopCampaignGroups captured;
	if (const char* error = CaptureDedicatedCoopCampaignGroups(captured)) { Finish(false, error); return; }
	if (travel)
	{
		// Create a disposable established cold checkpoint, then let a new normal
		// runtime classify it on resume. Never alter the shipping bootstrap state
		// machine or retain a partial starter roster with pending hiring arrivals.
		DeleteAllStrategicEventsOfType(EVENT_DELAYED_HIRING_OF_MERC);
		for (const auto id : actors)
		{
			auto* actor = ResolveJa2TacticalEntity(id);
			const int traitLimit = gGameOptions.fNewTraitSystem ? NUM_SKILLTRAITS_NT : NUM_SKILLTRAITS_OT;
			for (unsigned index = 0; index < 30; ++index)
			{
				const int profileTrait = gMercProfiles[actor->identity().profile()].bSkillTraits[index];
				const int actorTrait = actor->statistics().skillTrait(index);
				if (profileTrait < 0 || profileTrait >= traitLimit || actorTrait < 0 || actorTrait >= traitLimit)
				{ Finish(false, "cold seed trait IDs do not match the native campaign options"); return; }
			}
			gMercProfiles[actor->identity().profile()].bMercStatus = static_cast<INT8>(actor->employment().totalLength());
		}
		gTacticalStatus.fDidGameJustStart = FALSE;
		RestoreJa2CampaignClock(111600, 111600);
		auto& origin = SectorInfo[SECTOR(9, 1)];
		origin.ubNumAdmins = origin.ubNumTroops = origin.ubNumElites = 0;
		origin.ubNumRobots = origin.ubNumTanks = origin.ubNumJeeps = 0;
		origin.ubGarrisonID = NO_GARRISON;
		for (auto* enemy = gpGroupList; enemy;)
		{
			auto* next = enemy->next;
			if (enemy->usGroupTeam == ENEMY_TEAM && !enemy->fBetweenSectors && enemy->ubSectorX == 9 && enemy->ubSectorY == 1)
				RemoveGroup(enemy->ubGroupID);
			enemy = next;
		}
		StopTimeCompression(); PauseGame();
		if (group->ubSectorX != 9 || group->ubSectorY != 1 || group->fBetweenSectors ||
			group->ubGroupSize != actors.size() || !GamePaused() || NumEnemiesInAnySector(9, 1, 0) ||
			InspectDedicatedCoopStarterCampaign() != DedicatedCoopStarterCampaignState::EstablishedCold)
		{ Finish(false, "travel fixture requires a paused idle A9 squad"); return; }
		Finish(true, "installed campaign travel seed checkpoint; no remote gameplay");
		return;
	}
	const auto seconds = GetWorldTotalSeconds();
	if (!DeferDedicatedCoopArrival(DedicatedCoopArrivalKind::Battle, group, group))
	{ Finish(false, "fixture encounter was not captured"); return; }
	NativePreBattlePreparation preparation;
	std::printf("[co-op entry test] preparing mode=%s\n", mode); std::fflush(stdout);
	if (PrepareDedicatedCoopArrivalBattle(1, preparation) != DedicatedCoopArrivalPrepareResult::Prepared)
	{ Finish(false, "native preparation failed"); return; }
	const auto expected = forced ? ENEMY_AMBUSH_CODE : ambushSpread ? ENEMY_AMBUSH_DEPLOYMENT_CODE : ENEMY_ENCOUNTER_CODE;
	if (preparation.encounterCode != expected || preparation.actions.tacticalPlacement == forced)
	{ std::printf("encounter=%u expected=%u\n", preparation.encounterCode, expected); Finish(false, "unexpected native encounter/deployment"); return; }
	if (observe)
	{
		// Stay in the real runtime pump for independent clients to observe this
		// exact native preparation. This fixture does not authorize/submit entry.
		observing = true;
		(void)CaptureDedicatedCoopCampaignGroups(preparedObservation);
		std::printf("[co-op entry test] observing pending battle id=1\n"); std::fflush(stdout);
		return;
	}
	const auto before = GetGameSimulationRandomSource()->checkpoint();
	if (retreat)
	{
		const auto result = RetreatFromDedicatedCoopArrivalBattle(1);
		std::printf("[co-op entry test] retreat-context: result=%u; pending=%u; active=%u; world=%u; paused=%u; clock=%u; healthy=%u; moving=%u; next=%u,%u; flags=%u\n",
			static_cast<unsigned>(result), DedicatedCoopArrivalDecisionPending(), IsHeadlessPreBattleActive(), IsJa2TacticalWorldLoaded(),
			GamePaused(), GetWorldTotalSeconds(), GetGameSimulationRandomSource()->healthy(), group->fBetweenSectors,
			group->ubNextX, group->ubNextY, group->uiFlags);
		if (result != DedicatedCoopArrivalRetreatResult::Retreated || DedicatedCoopArrivalDecisionPending() ||
			IsHeadlessPreBattleActive() || IsJa2TacticalWorldLoaded() || !GamePaused() ||
			GetWorldTotalSeconds() != seconds || !GetGameSimulationRandomSource()->healthy() ||
			!group->fBetweenSectors || group->ubNextX != 9 || group->ubNextY != 1 ||
			!(group->uiFlags & GROUPFLAG_JUST_RETREATED_FROM_BATTLE))
		{ std::printf("retreat-result=%u\n", static_cast<unsigned>(result)); Finish(false, "native retreat postcondition failed"); return; }
		for (const auto id : actors)
		{
			const auto* actor = ResolveJa2TacticalEntity(id);
			if (!actor || !actor->deployment().isBetweenSectors() || actor->roster().inSector() || !actor->strategicPath().empty())
			{ Finish(false, "native retreat participant was not moved into transit"); return; }
		}
		CoopSession::CoopCampaignGroups moving;
		if (const char* error = CaptureDedicatedCoopCampaignGroups(moving)) { Finish(false, error); return; }
		const auto committed = GetGameSimulationRandomSource()->checkpoint();
		const auto events = GetJa2CampaignEventQueue().size();
		for (unsigned retry = 0; retry < 100; ++retry)
			if (RetreatFromDedicatedCoopArrivalBattle(1) != DedicatedCoopArrivalRetreatResult::NotPending ||
				GetGameSimulationRandomSource()->checkpoint() != committed || GetJa2CampaignEventQueue().size() != events)
			{ Finish(false, "duplicate native retreat repeated gameplay/events"); return; }
		std::printf("[co-op entry test] retreat: from=A10; to=A9; arrival=%u; events=%zu; clock=%u\n", group->uiArrivalTime, events, seconds);
		Finish(true, "installed native retreat and enemy response; seeded fixture, no remote decision/travel claim");
		return;
	}
	const auto choice = forced ? NativePreBattleDeployment::Forced : NativePreBattleDeployment::Spread;
	std::printf("[co-op entry test] entering mode=%s\n", mode); std::fflush(stdout);
	if (failedLoad)
	{
		// Empty override in the campaign's private writable VFS profile. Exists
		// for preflight, but the actual native loader rejects its zero length.
		const HWFILE file = FileOpen("MAPS\\A10.DAT", FILE_ACCESS_WRITE | FILE_CREATE_ALWAYS);
		if (!file) { Finish(false, "cannot create private failed-load fixture"); return; }
		FileClose(file);
	}
	const auto result = EnterDedicatedCoopArrivalBattle(1, choice);
	if (failedLoad)
	{
		if (result != DedicatedCoopArrivalEnterResult::Failed || !DedicatedCoopArrivalDecisionPending() ||
			!GamePaused() || IsHeadlessPreBattleEntryInProgress() || IsJa2TacticalWorldLoaded() ||
			gWorldSectorX != 10 || gWorldSectorY != 1 || GetWorldTotalSeconds() != seconds)
		{ Finish(false, "native load failure was not latched/paused after mutation began"); return; }
		const auto failedRng = GetGameSimulationRandomSource()->checkpoint();
		for (unsigned retry = 0; retry < 100; ++retry)
			if (EnterDedicatedCoopArrivalBattle(1, choice) != DedicatedCoopArrivalEnterResult::Failed ||
				GetGameSimulationRandomSource()->checkpoint() != failedRng)
			{ Finish(false, "partial native load failure was replayed"); return; }
		Finish(true, "native partial-load failure latched; no retry/decision consumption");
		return;
	}
	if (result != DedicatedCoopArrivalEnterResult::Entered)
	{ std::printf("entry-result=%u\n", static_cast<unsigned>(result)); Finish(false, "native world entry failed"); return; }
	if (!IsJa2TacticalWorldLoaded() || gWorldSectorX != 10 || gWorldSectorY != 1 || gbWorldSectorZ != 0 ||
		IsHeadlessPreBattleActive() || IsHeadlessPreBattleEntryInProgress() || gfPreBattleInterfaceActive ||
		gfEnterTacticalPlacementGUI || gfTacticalPlacementGUIActive || DedicatedCoopArrivalDecisionPending() ||
		GetWorldTotalSeconds() != seconds || !GetGameSimulationRandomSource()->healthy() ||
		GetGameSimulationRandomSource()->checkpoint() == before)
	{ Finish(false, "native world/clock/GUI/RNG postcondition failed"); return; }
	for (const auto id : actors)
	{
		const auto* actor = ResolveJa2TacticalEntity(id);
		if (!actor || !actor->roster().inSector() || TileIsOutOfBounds(actor->position().gridNo()) ||
			static_cast<UINT8>(actor->position().direction()) >= NUM_WORLD_DIRECTIONS ||
			static_cast<UINT8>(actor->pathing().desiredDirection()) >= NUM_WORLD_DIRECTIONS)
		{ Finish(false, "native participant placement missing"); return; }
		std::printf("[co-op entry test] actor=%u:%u grid=%d direction=%u\n", id.slot, id.incarnation,
			actor->position().gridNo(), actor->position().direction());
	}
	unsigned enemies = 0;
	for (SoldierID slot = gTacticalStatus.Team[ENEMY_TEAM].bFirstID; slot <= gTacticalStatus.Team[ENEMY_TEAM].bLastID; ++slot)
	{
		const auto* actor = GetJa2SoldierRepository().resolve(slot);
		if (!actor || !actor->roster().active() || !actor->roster().inSector() || TileIsOutOfBounds(actor->position().gridNo())) continue;
		if (static_cast<UINT8>(actor->position().direction()) >= NUM_WORLD_DIRECTIONS ||
			static_cast<UINT8>(actor->pathing().desiredDirection()) >= NUM_WORLD_DIRECTIONS ||
			static_cast<UINT8>(actor->aiPlanning().dominantDirection()) >= NUM_WORLD_DIRECTIONS ||
			actor->deployment().insertionDirection() >= NUM_WORLD_DIRECTIONS || !actor->renderBindings().levelNode())
		{ Finish(false, "native enemy facing/footprint invalid after insertion"); return; }
		if ((forced || ambushSpread) && actor->aiPlanning().dominantDirection() !=
			GetDirectionToGridNoFromGridNo(actor->deployment().insertionGrid(), gMapInformation.sCenterGridNo))
		{ Finish(false, "native encirclement lost inward-facing direction"); return; }
		++enemies;
	}
	if (enemies != 7) { Finish(false, "native enemy population incomplete"); return; }
	const auto committed = GetGameSimulationRandomSource()->checkpoint();
	for (unsigned retry = 0; retry < 100; ++retry)
		if (EnterDedicatedCoopArrivalBattle(1, choice) != DedicatedCoopArrivalEnterResult::NotPending ||
			GetGameSimulationRandomSource()->checkpoint() != committed)
		{ Finish(false, "duplicate entry repeated native side effects"); return; }
	std::printf("[co-op entry test] mode=%s enemies=%u map=A10 clock=%u\n", mode, enemies, seconds);
	Finish(true, "installed native entry; seeded fixture, no travel/peers/physical input claim");
}
}

void FullEngineCoopInstalledTestGameLoop()
{
	GameLoop();
	ReportLoadedWorldExitGrids();
	ReportWorldBombs();
	PollOpenedPalace();
	PollPalaceBasement();
	ReportPalaceBasement();
	ReportPalaceGroups();
	ReportExitWalks();
	ReportHideoutSurface();
	PollConversationExperiment();
	PollToughSquad();
	ReportHiddenEnemies();
	PollControlledBattleTrigger();
	PollMilitiaAttackSeed();
	PollReinforcementBattleSeed();
	PollCoordinationSeed();
	PollRoadOverdue();
	PollLoadedAttackSeed();
	PollJoiningSquadSeed();
	PollTrainerAttackSeed();
	PollLockedDoorSeed();
	PollFurnitureLootSeed();
	PollQuestionSeed();
	PollBurstWeaponSeed();
	PollThrowItemSeed();
	PollClearRouteSeed();
	PollWildernessNpcSeed();
	PollQueenDeathSeed();
	PollMessageSeed();
	PollSectorMarker();
	PollKnockOutTrigger();
	PollClimbTrigger();
	PollMeleeTrigger();
	PollShotTrigger();
	PollWoundTrigger();
	PollRetreatTrigger();
	PollSecuredSceneTrigger();
	PollAidTrigger();
	PollDrinkTrigger();
	PollContractTrigger();
	PollShopTrigger();
	PollDrassenSeed();
	PollRepairSeed();
	PollHurtMercSeed();
	PollShopSeed();
	PollCombatBurstSeed();
	PollCombatBayonetSeed();
	PollCombatGrenadeSeed();
	PollComplexItemsSeed();
	PollAttachSeed();
	PollBattleSaveDiagnostic();
	PollAimLandingSeed();
	if (std::getenv("JA2_INSTALLED_GALLERY")) InstalledGallery::StageFrame(false);
	if (cohortSeeded && gfProgramIsRunning)
	{
		if (!DialogueActive() && DialogueQueueIsEmpty())
		{ Finish(true, "native cold cohort seed; no combat or battle-return qualification"); return; }
		if (std::chrono::steady_clock::now() - cohortSeedTime > std::chrono::seconds(30))
		{ Finish(false, "native cohort dialogue did not drain"); return; }
		return;
	}
	static unsigned observationChecks = 0;
	if (observing && gfProgramIsRunning && observationChecks++ < 2)
	{
		CoopSession::CoopCampaignGroups current;
		const auto* diagnostic = CaptureDedicatedCoopCampaignGroups(current);
		NativePreBattlePreparation prepared;
		const auto result = PrepareDedicatedCoopArrivalBattle(1, prepared);
		std::printf("[co-op entry test] observation-context: result=%u; screen=%u; map=%u; event=%u; active=%u; group=%u; encounter=%u; clock=%u; groups-same=%u; diagnostic=%s\n",
			static_cast<unsigned>(result), GetCurrentScreen(), fInMapMode, gfProcessingGameEvents,
			IsHeadlessPreBattleActive(), ResolvePreBattleGroup() != nullptr, GetEnemyEncounterCode(), GetWorldTotalSeconds(),
			CoopSession::SameCoopCampaignGroups(current, preparedObservation), diagnostic ? diagnostic : "none");
		std::fflush(stdout);
		if (result != DedicatedCoopArrivalPrepareResult::Prepared || diagnostic ||
			!CoopSession::SameCoopCampaignGroups(current, preparedObservation))
		{ Finish(false, "prepared native context did not survive a normal runtime frame"); return; }
		if (observationChecks == 2)
		{ std::printf("[co-op entry test] pending native context stable\n"); std::fflush(stdout); }
	}
	static bool ran = false;
	if (ran || !gfProgramIsRunning || !GetDedicatedCoopRuntime().campaignEntered() || !IsDedicatedCoopStarterMissionMapReady()) return;
	ran = true;
	const char* mode = std::getenv("JA2_COOP_ENTRY_TEST_MODE");
	if (mode && (std::strcmp(mode, "battle-return-defeat") == 0 || std::strcmp(mode, "battle-return-capture") == 0 ||
		std::strcmp(mode, "battle-return-victory") == 0) &&
		GetDedicatedServerOptions().campaignAction == DedicatedCampaignAction::Resume)
	{
		controlledBattle = std::strcmp(mode, "battle-return-victory") == 0 ? ControlledBattle::Victory :
			std::strcmp(mode, "battle-return-capture") == 0 ? ControlledBattle::Capture : ControlledBattle::Defeat;
		std::printf("[co-op controlled battle] armed; ordinary Resume, time control and battle entry required\n");
		std::fflush(stdout);
		return;
	}
	if (mode && ((std::strcmp(mode, "starter-victory") == 0 &&
			GetDedicatedServerOptions().campaignAction == DedicatedCampaignAction::Create) ||
		(std::strcmp(mode, "resumed-victory") == 0 &&
			GetDedicatedServerOptions().campaignAction == DedicatedCampaignAction::Resume)))
	{
		// Leave the shipping starter mission, or the resumed campaign, untouched
		// until the trigger arrives.
		controlledBattle = ControlledBattle::StarterVictory;
		std::printf("[co-op controlled battle] armed; starter battle victory trigger required\n");
		std::fflush(stdout);
		return;
	}
	if (mode && (std::strcmp(mode, "cohort-death") == 0 || std::strcmp(mode, "cohort-capture") == 0) &&
		GetDedicatedServerOptions().campaignAction == DedicatedCampaignAction::Resume)
	{
		SeedColdCohort(std::strcmp(mode, "cohort-capture") == 0);
		return;
	}
	if (mode && std::strcmp(mode, "travel") == 0 && GetDedicatedServerOptions().campaignAction == DedicatedCampaignAction::Resume)
	{
		CoopSession::CoopCampaignGroups groups;
		if (CaptureDedicatedCoopCampaignGroups(groups) || groups.groupCount != 1 || groups.memberCount != DedicatedCoopStarterRosterSize ||
			groups.groups[0].x != 9 || groups.groups[0].y != 1 || groups.groups[0].betweenSectors ||
			NumEnemiesInAnySector(9, 1, 0) || !NumEnemiesInAnySector(10, 1, 0))
		{ Finish(false, "resumed campaign travel seed is invalid"); return; }
		// No seed mutation on resume: the usual readiness/established-sector logic
		// must expose the peaceful cold campaign before any remote travel request.
		std::printf("[co-op entry test] travel fixture ready A9 -> A10\n"); std::fflush(stdout);
		return;
	}
	if (mode && std::strcmp(mode, "plain-resume") == 0 && GetDedicatedServerOptions().campaignAction == DedicatedCampaignAction::Resume)
	{
		// No seed mutation: the resumed campaign plays as shipped; only the
		// read-only observers (e.g. JA2_COOP_ENTRY_SECTOR_MARKER=find) run.
		std::printf("[co-op entry test] plain resume; no seed\n"); std::fflush(stdout);
		for (const GROUP* group = gpGroupList; group; group = group->next)
			if (group->usGroupTeam == OUR_TEAM && group->ubGroupSize && !group->fBetweenSectors && group->ubSectorZ == 0)
				ReportHostiles("on resume", group->ubSectorX, group->ubSectorY);
		return;
	}
	if (GetDedicatedServerOptions().campaignAction != DedicatedCampaignAction::Create)
	{ Finish(false, "only disposable newly created campaigns are supported"); return; }
	RunEntryFixture();
}
