// Engine-linked exit-grid traversal: read-only planning against a loaded world's
// native exit-grid table, then worldless group relocation with the stock
// exit-grid insertion values. No client command, walk-off animation or dialog.
#include "DedicatedCoopExitGrid.h"
#include "DedicatedCoopSectorExit.h"
#include "DedicatedCoopExitGrids.h"
#include "DedicatedCoopRevealedRooms.h"
#include "DedicatedCoopLamps.h"
#include "DedicatedCoopMineFlags.h"
#include "World Items.h"
#include "TileDat.h"
#include "lighting.h"
#include "Render Fun.h"
#include "GameContext.h"
#include "Strategic Movement.h"
#include "Queen Command.h"
#include "StrategicGroupHost.h"
#include "StrategicSquadHost.h"
#include "Exit Grids.h"
#include "SoldierRepository.h"
#include "TacticalActor.h"
#include "TacticalEntityHost.h"
#include "TacticalWorldAdapter.h"
#include "Isometric Utils.h"
#include "WorldDat.h"
#include "worlddef.h"
#include "strategic.h"
#include "Overhead.h"
#include "screenids.h"
#include "gameloop.h"
#include "random.h"
#include "World Tile Map.h"
#include "strategicmap.h"
#include "Soldier Profile Constants.h"
#include "Campaign Types.h"
#include "renderworld.h"
#include "Animation Data.h"
#include "Assignments.h"
#include "CampaignClockAdapter.h"
#include "CampaignEventAdapter.h"
#include "Game Clock.h"
#include "Game Events.h"
#include "GameSettings.h"
#include "MemMan.h"
#include "Soldier Profile.h"
#include "Squads.h"
#include "Map Information.h"
#include <algorithm>
#include <cstring>
#include <memory>
#include <vector>
#include <Engine/Core/SimulationRandom.h>
#include <cstdio>
#include <cstdlib>

int iWindowedMode = 1;
BOOLEAN gfProgramIsRunning = TRUE, gfDedicatedServer = TRUE;
BOOLEAN gfDedicatedServerProcessFailed = FALSE, gfDontUseDDBlits = FALSE;
bool g_bUseXML_Structures = false;
CHAR8 gzCommandLine[100] = {};
void ShutdownWithErrorBox(const CHAR8* message)
{ std::fprintf(stderr, "ShutdownWithErrorBox: %s\n", message ? message : ""); std::exit(1); }
extern BOOLEAN gfTacticalTraversal;
extern EXITGRID* ExitGridTable;
namespace { int failures = 0; }
#define CHECK(c, m) do { if (!(c)) { ++failures; std::printf("FAIL %d: %s\n", __LINE__, m); } } while (0)

namespace
{
// The lamps that burn: not one that is off, not a merc's own light, not a flash.
void LampsThatBurn()
{
	const auto lamps = std::make_unique<CoopSession::CoopLamps>();
	static CHAR8 names[3][16] = {"Light4", "L-R05.LHT", "Lights/a.LHT"};
	constexpr INT32 First = 20;
	for (INT32 i = 0; i < 3; ++i) pLightNames[First + i] = names[i];
	const auto light = [](int at, INT32 x, INT32 y, INT32 file, UINT32 flags) {
		LightSprites[at] = {}; LightSprites[at].iX = static_cast<INT16>(x); LightSprites[at].iY = static_cast<INT16>(y);
		LightSprites[at].iTemplate = file; LightSprites[at].uiFlags = flags;
	};
	constexpr UINT32 Burns = LIGHT_SPR_ACTIVE | LIGHT_SPR_ON;
	light(0, 5, 3, First, Burns);
	light(1, 4, 3, First + 1, Burns | LIGHT_NIGHTTIME);
	light(2, 4, 3, First + 1, Burns | LIGHT_SPR_ONROOF);
	light(3, 4, 3, First + 1, Burns);             // a second one on the same tile
	light(4, 6, 3, First + 1, LIGHT_SPR_ACTIVE | LIGHT_NIGHTTIME); // off by day
	light(5, 6, 3, First + 1, LIGHT_SPR_ON);      // destroyed
	light(6, 6, 3, First + 1, Burns | MERC_LIGHT);
	light(7, 6, 3, First + 1, Burns | LIGHT_FLASH);
	light(8, WORLD_COLS + 1, WORLD_ROWS + 1, First + 1, Burns); // not placed yet
	light(9, 6, 3, First + 2, Burns);             // a name the wire does not take
	light(10, 6, 3, -1, Burns);
	light(MAX_LIGHT_SPRITES - 1, 0, 9, First + 1, Burns);
	CHECK(CaptureDedicatedCoopLamps(*lamps) == nullptr && lamps->loaded && !lamps->unavailable &&
		lamps->worldGeneration == CaptureJa2TacticalWorld().worldGeneration && lamps->sectorX == 10 && lamps->sectorY == 1,
		"the lamps name their world");
	const CoopSession::CoopLamp burning[] = {{4, 3, 0, false}, {4, 3, 0, true}, {5, 3, 1, false}, {0, 9, 0, false}};
	CHECK(lamps->shapeCount == 2 && std::strcmp(lamps->shapes[0].data(), "L-R05.LHT") == 0 &&
		std::strcmp(lamps->shapes[1].data(), "Light4") == 0 && lamps->count == 4 &&
		std::equal(std::begin(burning), std::end(burning), lamps->lamps.begin()),
		"every lamp that burns, once, by row and column, and the light files by name");
	lamps->sessionEpoch = lamps->revision = 1;
	CHECK(CoopSession::ValidCoopLamps(*lamps), "a valid record");
	for (int i = 0; i <= static_cast<int>(CoopSession::MaximumCoopLamps); ++i) light(i, i % 100, i / 100, First, Burns);
	CHECK(CaptureDedicatedCoopLamps(*lamps) != nullptr && lamps->loaded && lamps->unavailable && !lamps->count &&
		!lamps->shapeCount && lamps->lamps[0] == CoopSession::CoopLamp{} && lamps->shapes[0][0] == 0,
		"more lamps than the record carries: marked unavailable");
	for (LIGHT_SPRITE& sprite : LightSprites) sprite = {};
	CHECK(CaptureDedicatedCoopLamps(*lamps) == nullptr && lamps->loaded && !lamps->count && !lamps->shapeCount,
		"no lamp burns");
	for (INT32 i = 0; i < 3; ++i) pLightNames[First + i] = nullptr;
}

// The flags beside the mines the team found: not a mine nobody has seen, not one
// that has only stock's mark (militia's, the team's own, a flag taken away), and
// nothing where the bomb is gone. A mine on a roof has its flag on the ground below.
void MinesUnderAFlag(INT32 tile)
{
	const auto flags = std::make_unique<CoopSession::CoopMineFlags>();
	auto savedItems = std::move(gWorldItems);
	const UINT32 savedCount = guiNumWorldItems, savedBombs = guiNumWorldBombs;
	WORLDBOMB* const savedBombList = gWorldBombs;
	const INT32 tiles[] = {tile + 7, tile + 2, tile + 3, tile + 4, tile + 5, tile + 7};
	gWorldItems.clear(); gWorldItems.resize(6); guiNumWorldItems = 6;
	std::vector<WORLDBOMB> bombs(6);
	gWorldBombs = bombs.data(); guiNumWorldBombs = 6;
	std::vector<LEVELNODE> flag(6);
	LEVELNODE* saved[6];
	UINT32 savedFlags[6];
	for (int at = 0; at < 6; ++at)
	{
		gWorldItems[at].fExists = TRUE; gWorldItems[at].sGridNo = tiles[at]; gWorldItems[at].ubLevel = 0;
		bombs[at].fExists = TRUE; bombs[at].iItemIndex = at;
		saved[at] = GetMapElement(tiles[at]).pStructHead;
		savedFlags[at] = GetMapElement(tiles[at]).uiFlags;
		flag[at] = {}; flag[at].usIndex = BLUEFLAG_GRAPHIC;
	}
	const auto plant = [&](int at, bool mark, bool graphic) {
		if (mark) GetMapElement(tiles[at]).uiFlags |= MAPELEMENT_PLAYER_MINE_PRESENT;
		if (graphic) GetMapElement(tiles[at]).pStructHead = &flag[at];
	};
	plant(0, true, true); plant(1, true, true); plant(2, true, false); plant(3, true, true); plant(4, false, false);
	gWorldItems[3].ubLevel = 1;
	CHECK(CaptureDedicatedCoopMineFlags(*flags) && flags->count == 3 &&
		CoopSession::CoopMineFlagAt(*flags, tiles[3], static_cast<std::uint16_t>(WORLD_COLS)) &&
		flags->worldGeneration == CaptureJa2TacticalWorld().worldGeneration && flags->sectorX == 10 &&
		CoopSession::CoopMineFlagAt(*flags, tiles[1], static_cast<std::uint16_t>(WORLD_COLS)) &&
		CoopSession::CoopMineFlagAt(*flags, tiles[0], static_cast<std::uint16_t>(WORLD_COLS)),
		"only the found mines, each once, by row and column");
	// The page of the book carries exactly that, for every player.
	using Chapter = CoopSession::CoopBookChapter;
	CoopSession::CoopBookPublisher book;
	CoopSession::CoopBookWriter page;
	CoopSession::WriteCoopMineFlags(*flags, page);
	WriteDedicatedCoopMineFlags({}, book);
	CHECK(CoopSession::ValidCoopMineFlags(*flags) && book.revision(Chapter::MineFlags, 0) == 1 &&
		book.write(Chapter::MineFlags, 0, page.bytes()) && book.revision(Chapter::MineFlags, 0) == 1,
		"the page says the same");
	bombs[1].fExists = bombs[3].fExists = FALSE; gWorldItems[0].fExists = FALSE; bombs[5].iItemIndex = 6;
	WriteDedicatedCoopMineFlags({}, book);
	CHECK(CaptureDedicatedCoopMineFlags(*flags) && !flags->count && book.revision(Chapter::MineFlags, 0) == 2,
		"a flag goes with its mine");
	for (int at = 5; at >= 0; --at)
	{
		GetMapElement(tiles[at]).pStructHead = saved[at];
		GetMapElement(tiles[at]).uiFlags = savedFlags[at];
	}
	gWorldItems = std::move(savedItems); guiNumWorldItems = savedCount;
	gWorldBombs = savedBombList; guiNumWorldBombs = savedBombs;
}

// Stock's exit arrows with enemies in the sector: the squad's conscious mercs
// walk off the edge into stock's own retreat, the rest stay and fight on.
void RetreatOutOfABattle(INT32 atEdge, INT32 alsoAtEdge, INT32 inside)
{
	using Code = DedicatedCoopExitGridCode;
	constexpr UINT32 Minute = 1900;
	auto& repository = GetJa2SoldierRepository();
	gpGroupList = nullptr; ResetJa2StrategicGroupDirectory();
	CHECK(InitializeMemoryManager(), "native allocator starts");
	RestoreJa2CampaignClock(Minute * 60, Minute * 60);
	gGameOptions.fNewTraitSystem = FALSE; gGameOptions.ubSquadSize = 6; gGameOptions.ubDifficultyLevel = DIF_LEVEL_EASY;
	gGameExternalOptions.fDynamicOpinions = FALSE; gGameExternalOptions.fDisease = FALSE;
	gTacticalStatus.fDidGameJustStart = FALSE; gusSelectedSoldier = NOBODY;
	gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{2};
	gTacticalStatus.Team[MILITIA_TEAM].bFirstID = gTacticalStatus.Team[MILITIA_TEAM].bLastID = SoldierID{5};
	InitSquads(); // the native, heap-owned movement groups
	for (unsigned slot = 0; slot < 3; ++slot)
	{
		auto& merc = *repository.resolve(slot);
		merc.identity().id() = SoldierID{static_cast<UINT16>(slot)}; merc.identity().incarnation() = 301 + slot;
		merc.identity().profile() = static_cast<UINT8>(21 + slot); merc.identity().bodyType() = REGMALE;
		merc.roster().active() = merc.roster().inSector() = TRUE; merc.roster().team() = OUR_TEAM; merc.roster().side() = gbPlayerNum;
		merc.deployment().groupId() = 0; merc.deployment().setSector(10, 1, 0);
		merc.assignment().current() = NO_ASSIGNMENT;
		merc.vitals().health() = merc.vitals().maximumHealth() = 100;
		merc.position().level() = 0;
		merc.position().gridNo() = slot == 0 ? atEdge : slot == 1 ? alsoAtEdge : inside;
		CHECK(AdoptJa2TacticalEntity(merc) && AddCharacterToSquad(&merc, slot < 2 ? FIRST_SQUAD : FIRST_SQUAD + 1), "merc joins a native squad");
		gMercProfiles[21 + slot].records.usBattlesRetreated = 0;
	}
	auto& walker = *repository.resolve(0); auto& fallen = *repository.resolve(1); auto& fighter = *repository.resolve(2);
	const StrategicGroupId squad = GetJa2StrategicGroupId(walker.deployment().groupId());
	const StrategicGroupId fighters = GetJa2StrategicGroupId(fighter.deployment().groupId());
	CHECK(squad.valid() && fighters.valid() && squad != fighters && fallen.deployment().groupId() == walker.deployment().groupId(), "two squads");
	SectorInfo[SECTOR(10, 1)].ubTraversability[EAST_STRATEGIC_MOVE] = TOWN;
	SectorInfo[SECTOR(10, 1)].ubNumTroops = 3;
	NotifyJa2TacticalWorldLoaded(3); SetJa2TacticalWorldSector(10, 1, 0);
	DedicatedCoopExitGridPlan plan, untouched;
	gTacticalStatus.fEnemyInSector = FALSE; RestoreJa2TacticalTurnState(0, OUR_TEAM, 0);
	CHECK(PlanDedicatedCoopBattleRetreat(squad, 11, 1, plan) == Code::WorldUnavailable && SameDedicatedCoopExitGridPlan(plan, untouched),
		"without enemies there is no battle to walk out of, and no output");
	auto& townsman = *repository.resolve(6);
	townsman.identity().id() = SoldierID{6}; townsman.roster().active() = townsman.roster().inSector() = TRUE;
	townsman.roster().team() = CIV_TEAM; townsman.roster().side() = 1; townsman.vitals().health() = 60;
	townsman.aiBehavior().neutral() = TRUE;
	CHECK(PlanDedicatedCoopBattleRetreat(squad, 11, 1, plan) == Code::WorldUnavailable, "nor among peaceful townspeople");
	townsman.aiBehavior().neutral() = FALSE;
	CHECK(PlanDedicatedCoopBattleRetreat(squad, 11, 1, plan) == Code::Planned && plan.retreat,
		"a hostile one nobody has met keeps the sector from being won, so the squad may walk out");
	townsman.roster().active() = townsman.roster().inSector() = FALSE;
	gTacticalStatus.fEnemyInSector = TRUE;
	CHECK(PlanDedicatedCoopBattleRetreat(squad, 11, 1, plan) == Code::Planned && plan.memberCount == 2 && !plan.downCount,
		"with enemies about, also before anybody took turns");
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, ENEMY_TEAM, 0);
	DedicatedCoopExitGridPlan refused;
	CHECK(PlanDedicatedCoopBattleRetreat(squad, 11, 1, refused) == Code::WorldUnavailable, "not in the enemies' turn");
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
	CHECK(PlanDedicatedCoopEdgeTraversal(squad, 11, 1, refused) == Code::WorldUnavailable, "the peaceful exit stays closed in a battle");
	CHECK(PlanDedicatedCoopBattleRetreat(squad, 11, 1, plan) == Code::Planned && plan.retreat && plan.edge == EAST && plan.x == 11 &&
		plan.y == 1 && plan.edgeMinutes == 5 && plan.edgeTravel, "the squad leaves by travel, also into a town sector");
	CHECK(PlanDedicatedCoopBattleRetreat(fighters, 11, 1, refused) == Code::NotAtEdge, "a squad inside the sector cannot leave");
	fallen.vitals().health() = 8; fallen.position().gridNo() = inside;
	CHECK(ReplanDedicatedCoopTraversal(plan, refused) == Code::Planned && !SameDedicatedCoopExitGridPlan(refused, plan),
		"a merc who fell since makes it another plan");
	CHECK(PlanDedicatedCoopBattleRetreat(squad, 11, 1, plan) == Code::Planned && plan.memberCount == 1 && plan.downCount == 1 &&
		plan.members[0] == GetJa2TacticalEntityId(walker) && plan.down[0] == GetJa2TacticalEntityId(fallen),
		"the unconscious need not stand at the edge: they stay");
	walker.vitals().health() = 9;
	CHECK(PlanDedicatedCoopBattleRetreat(squad, 11, 1, refused) == Code::GroupUnavailable, "somebody has to be able to walk");
	walker.vitals().health() = 100;

	auto& militia = *repository.resolve(5);
	militia.roster().active() = militia.roster().inSector() = TRUE; militia.roster().team() = MILITIA_TEAM;
	militia.roster().side() = gbPlayerNum; militia.vitals().health() = 10;
	auto left = ObserveDedicatedCoopRetreatRemainder(plan);
	CHECK(left.standing == 1 && left.down == 1 && !left.militia && !left.nobody() && !left.lost(), "the other squad fights on");
	fighter.roster().inSector() = FALSE;
	left = ObserveDedicatedCoopRetreatRemainder(plan);
	CHECK(!left.standing && left.down == 1 && !left.nobody() && left.lost(), "only the fallen would be left");
	militia.vitals().health() = 80;
	left = ObserveDedicatedCoopRetreatRemainder(plan);
	CHECK(left.militia == 1 && !left.nobody() && !left.lost(), "militia who stand fight on");
	fallen.roster().inSector() = FALSE; militia.vitals().health() = 10;
	left = ObserveDedicatedCoopRetreatRemainder(plan);
	CHECK(left.nobody(), "nobody is left who could keep the battle");
	fighter.roster().inSector() = TRUE; fighter.assignment().current() = ASSIGNMENT_POW;
	left = ObserveDedicatedCoopRetreatRemainder(plan);
	CHECK(left.nobody(), "nor does a prisoner in a cell");
	fighter.assignment().current() = FIRST_SQUAD + 1;
	fallen.roster().inSector() = fighter.roster().inSector() = TRUE;
	militia.roster().active() = militia.roster().inSector() = FALSE;

	auto moved = plan; moved.memberCount = 2; moved.members[1] = GetJa2TacticalEntityId(fallen);
	CHECK(ApplyDedicatedCoopBattleRetreat(moved) == Code::Changed && walker.roster().inSector(), "another squad than the planned one stays");
	CHECK(ApplyDedicatedCoopBattleRetreat(plan) == Code::Planned, "stock takes the squad out");
	const GROUP* const gone = ResolveJa2StrategicGroup(squad);
	CHECK(gone && gone->fBetweenSectors && gone->ubSectorX == 10 && gone->ubSectorY == 1 && gone->ubNextX == 11 && gone->ubNextY == 1 &&
		gone->ubGroupSize == 1 && gone->uiArrivalTime == Minute + 5 && (gone->uiFlags & GROUPFLAG_JUST_RETREATED_FROM_BATTLE),
		"it travels to the sector across the edge");
	unsigned arrivals = 0;
	for (const auto* event = GetJa2CampaignEventQueue().head(); event; event = event->next)
		if (event->callbackId == EVENT_GROUP_ARRIVAL && event->parameter == squad.slot && event->scheduledSeconds == (Minute + 5) * 60) ++arrivals;
	CHECK(arrivals == 1, "one arrival is planned");
	CHECK(!walker.roster().inSector() && walker.deployment().isBetweenSectors() && gMercProfiles[21].records.usBattlesRetreated == 1,
		"the walker has left the field, and the record says so");
	CHECK(fallen.roster().inSector() && !fallen.deployment().isBetweenSectors() && fallen.deployment().groupId() &&
		fallen.deployment().groupId() != walker.deployment().groupId() && gMercProfiles[22].records.usBattlesRetreated == 0,
		"the fallen one lies on in a squad of their own");
	CHECK(fighter.roster().inSector() && IsJa2TacticalWorldLoaded() && IsJa2TacticalCombatActive() && gTacticalStatus.fEnemyInSector,
		"the battle goes on for the others");
	CHECK(ApplyDedicatedCoopBattleRetreat(plan) != Code::Planned && gMercProfiles[21].records.usBattlesRetreated == 1, "nobody leaves twice");

	// A scene takes the squad away later on: whoever lies there stays, in a squad of their own.
	SectorInfo[SECTOR(10, 1)].ubNumTroops = 0; gTacticalStatus.fEnemyInSector = FALSE; RestoreJa2TacticalTurnState(0, OUR_TEAM, 0);
	CHECK(AddCharacterToSquad(&fallen, FIRST_SQUAD + 1) && fallen.deployment().groupId() == fighters.slot, "the fallen one joins the other squad");
	const std::int32_t landing[] = {inside};
	DedicatedCoopExitGridPlan scene;
	CHECK(PlanDedicatedCoopScriptedTraversal(fighters, 10, 1, 1, landing, 1, scene) == Code::Planned && scene.memberCount == 1 &&
		scene.downCount == 1 && scene.down[0] == GetJa2TacticalEntityId(fallen), "the scene goes on without them");
	NotifyJa2TacticalWorldUnloaded();
	fallen.roster().inSector() = fighter.roster().inSector() = FALSE;
	StrategicGroupId movedOn{};
	CHECK(ApplyDedicatedCoopExitGridRelocation(scene, movedOn) == Code::Planned && movedOn == fighters &&
		fighter.deployment().sectorZ() == 1 && fighter.deployment().strategicInsertionData() == inside, "the squad is where the scene takes it");
	CHECK(fallen.deployment().sectorX() == 10 && fallen.deployment().sectorY() == 1 && fallen.deployment().sectorZ() == 0 &&
		fallen.deployment().groupId() && fallen.deployment().groupId() != fighter.deployment().groupId(), "the fallen one is not");
}
}

namespace
{
// Stock's exit menu on the server (DedicatedCoopSectorExit.h): what it offers at an edge
// of a quiet sector, who goes with which OK, and that the sector stays for the others.
void LeavingByTheMenu(INT32 atEdge, INT32 alsoAtEdge, INT32 inside)
{
	using Code = DedicatedCoopExitGridCode;
	using CoopSession::CoopBookOutcome;
	using CoopSession::CoopSectorExitMenu;
	using Refusal = CoopSession::CoopSectorExitRefusal;
	using Way = CoopSession::CoopSectorExitWay;
	constexpr UINT32 Minute = 1900;
	auto& repository = GetJa2SoldierRepository();
	gpGroupList = nullptr; ResetJa2StrategicGroupDirectory();
	CHECK(InitializeMemoryManager(), "native allocator starts");
	RestoreJa2CampaignClock(Minute * 60, Minute * 60);
	gGameOptions.fNewTraitSystem = FALSE; gGameOptions.ubSquadSize = 6; gGameOptions.ubDifficultyLevel = DIF_LEVEL_EASY;
	gGameExternalOptions.fDynamicOpinions = FALSE; gGameExternalOptions.fDisease = FALSE;
	gTacticalStatus.fDidGameJustStart = FALSE; gusSelectedSoldier = NOBODY;
	gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{2};
	gTacticalStatus.Team[MILITIA_TEAM].bFirstID = gTacticalStatus.Team[MILITIA_TEAM].bLastID = SoldierID{5};
	InitSquads();
	for (unsigned slot = 0; slot < 3; ++slot)
	{
		auto& merc = *repository.resolve(slot);
		merc.identity().id() = SoldierID{static_cast<UINT16>(slot)}; merc.identity().incarnation() = 401 + slot;
		merc.identity().profile() = static_cast<UINT8>(21 + slot); merc.identity().bodyType() = REGMALE;
		merc.roster().active() = merc.roster().inSector() = TRUE; merc.roster().team() = OUR_TEAM; merc.roster().side() = gbPlayerNum;
		merc.deployment().groupId() = 0; merc.deployment().setSector(10, 1, 0);
		merc.assignment().current() = NO_ASSIGNMENT;
		merc.vitals().health() = merc.vitals().maximumHealth() = 100;
		merc.position().level() = 0;
		merc.position().gridNo() = slot == 0 ? atEdge : slot == 1 ? alsoAtEdge : inside;
		CHECK(AdoptJa2TacticalEntity(merc) && AddCharacterToSquad(&merc, slot < 2 ? FIRST_SQUAD : FIRST_SQUAD + 1), "merc joins a native squad");
		gMercProfiles[21 + slot].records.usBattlesRetreated = 0;
	}
	auto& walker = *repository.resolve(0); auto& mate = *repository.resolve(1); auto& other = *repository.resolve(2);
	SectorInfo[SECTOR(10, 1)].ubTraversability[EAST_STRATEGIC_MOVE] = TOWN;
	SectorInfo[SECTOR(10, 1)].ubTraversability[WEST_STRATEGIC_MOVE] = GROUNDBARRIER;
	SectorInfo[SECTOR(10, 1)].ubNumTroops = SectorInfo[SECTOR(11, 1)].ubNumTroops = 0;
	NotifyJa2TacticalWorldLoaded(3); SetJa2TacticalWorldSector(10, 1, 0);
	gTacticalStatus.fEnemyInSector = FALSE; RestoreJa2TacticalTurnState(0, OUR_TEAM, 0);

	CoopSession::CoopBookView view;
	view.tactical = true; view.securedSector = 4; view.worldGeneration = 77;
	view.mercs = {GetJa2TacticalEntityId(walker), GetJa2TacticalEntityId(mate)};
	CoopSession::CoopSectorExitOrder wish;
	wish.world = 77; wish.merc = view.mercs[0]; wish.way = Way::East;
	const auto order = [&](bool leave) {
		CoopSession::CoopBookWriter bytes;
		CoopSession::WriteCoopSectorExitOrder(wish, leave, bytes);
		CoopSession::CoopBookOrder out;
		out.kind = leave ? CoopSession::CoopSectorExitLeaveOrder : CoopSession::CoopSectorExitAskOrder;
		out.bytes = bytes.bytes();
		return out;
	};
	const auto refusal = [](const CoopSession::CoopBookAnswer& answer) {
		Refusal why = Refusal::None;
		bool female = false;
		return CoopSession::UnpackCoopSectorExitRefusal(answer.detail, why, female) ? why : Refusal::None;
	};
	CoopSession::CoopSectorExitFacts facts, expected;
	expected.squad = expected.instant = expected.others = expected.company = true;
	auto answer = AskDedicatedCoopSectorExit(view, order(false));
	CHECK(answer.outcome == CoopBookOutcome::Applied && CoopSession::UnpackCoopSectorExitFacts(answer.detail, facts) && facts == expected,
		"the squad stands at the edge of a town with another squad in the sector");
	mate.position().gridNo() = inside;
	answer = AskDedicatedCoopSectorExit(view, order(false));
	CHECK(answer.outcome == CoopBookOutcome::Applied && CoopSession::UnpackCoopSectorExitFacts(answer.detail, facts) && !facts.squad &&
		CoopSectorExitMenu::offers(facts, false) && !CoopSectorExitMenu::offers(facts, true), "with one of them elsewhere only the merc may go");
	wish.whole = true;
	CHECK(LeaveDedicatedCoopSector(view, order(true)).outcome == CoopBookOutcome::Stale, "an OK the menu does not offer any more moves nobody");
	wish.whole = false;
	mate.position().gridNo() = alsoAtEdge; walker.position().gridNo() = inside;
	CHECK(refusal(AskDedicatedCoopSectorExit(view, order(false))) == Refusal::TooFar, "the merc has to be there");
	walker.position().gridNo() = atEdge;
	wish.way = Way::West;
	CHECK(refusal(AskDedicatedCoopSectorExit(view, order(false))) == Refusal::Impassable, "nobody walks across a barrier");
	wish.way = Way::East;
	SetDedicatedCoopSectorExitBusy(true);
	answer = AskDedicatedCoopSectorExit(view, order(false));
	CHECK(answer.outcome == CoopBookOutcome::NotNow && refusal(answer) == Refusal::Leaving, "one way out at a time");
	SetDedicatedCoopSectorExitBusy(false);
	auto broken = order(false); broken.bytes.pop_back();
	CHECK(AskDedicatedCoopSectorExit(view, broken).outcome == CoopBookOutcome::Invalid, "a broken order is refused");
	view.worldGeneration = 78;
	CHECK(AskDedicatedCoopSectorExit(view, order(false)).outcome == CoopBookOutcome::Stale, "so is one from an earlier sector");
	view.worldGeneration = 77; wish.merc = GetJa2TacticalEntityId(other);
	CHECK(AskDedicatedCoopSectorExit(view, order(false)).outcome == CoopBookOutcome::Stale, "and one for somebody else's merc");
	wish.merc = view.mercs[0];
	view.securedSector = 0; RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, ENEMY_TEAM, 0);
	CHECK(refusal(AskDedicatedCoopSectorExit(view, order(false))) == Refusal::NotNow, "nobody walks out in the enemies' turn");
	view.securedSector = 4; RestoreJa2TacticalTurnState(0, OUR_TEAM, 0);

	CHECK(DedicatedCoopLoadedSectorHeldWithout(view.mercs.data(), 2), "the other squad would hold the sector");
	other.assignment().current() = ASSIGNMENT_POW;
	CHECK(!DedicatedCoopLoadedSectorHeldWithout(view.mercs.data(), 2) && DedicatedCoopLoadedSectorHeldWithout(view.mercs.data(), 1),
		"a prisoner does not, a squad mate does");
	other.assignment().current() = static_cast<INT8>(FIRST_SQUAD + 1);

	DedicatedCoopSectorLeave leave;
	leave.merc = view.mercs[0]; leave.way = EAST_STRATEGIC_MOVE; leave.whole = leave.load = false;
	DedicatedCoopExitGridPlan plan;
	CHECK(PlanDedicatedCoopSectorLeave(leave, plan) == Code::Planned && plan.menu && plan.alone && plan.memberCount == 1 &&
		plan.members[0] == view.mercs[0] && plan.keepWorld && plan.edgeTravel && !plan.retreat, "alone and without loading: a walk on the map");
	leave.load = true;
	CHECK(PlanDedicatedCoopSectorLeave(leave, plan) == Code::Planned && plan.alone && !plan.keepWorld && !plan.edgeTravel,
		"alone and on into the next sector: this one is put away");
	leave.whole = true; leave.load = false;
	CHECK(PlanDedicatedCoopSectorLeave(leave, plan) == Code::Planned && !plan.alone && plan.memberCount == 2 && plan.keepWorld && plan.edgeTravel,
		"the squad goes and the other squad keeps the sector");
	other.roster().inSector() = FALSE;
	CHECK(PlanDedicatedCoopSectorLeave(leave, plan) == Code::Planned && !plan.keepWorld && !plan.edgeTravel, "nobody is left to keep it");
	other.roster().inSector() = TRUE;
	mate.position().gridNo() = inside;
	CHECK(PlanDedicatedCoopSectorLeave(leave, plan) == Code::NotAtEdge, "a squad goes together or not at all");
	mate.vitals().health() = 8;
	CHECK(PlanDedicatedCoopSectorLeave(leave, plan) == Code::Planned && plan.memberCount == 1 && plan.downCount == 1 && !plan.alone,
		"but the unconscious stay where they lie");
	mate.vitals().health() = 100; mate.position().gridNo() = alsoAtEdge;
	// Every other squad is taken: whoever goes alone, or stays unconscious, needs one.
	for (INT8 squad = 0; squad < NUMBER_OF_SQUADS; ++squad)
	{
		if (!SquadIsEmpty(squad)) continue;
		auto& filler = *repository.resolve(10u + squad);
		filler.identity().id() = SoldierID{static_cast<UINT16>(10 + squad)}; filler.identity().incarnation() = 501 + squad;
		filler.identity().profile() = NO_PROFILE; filler.identity().bodyType() = REGMALE;
		filler.roster().active() = TRUE; filler.roster().team() = OUR_TEAM;
		filler.vitals().health() = filler.vitals().maximumHealth() = 100;
		CHECK(AdoptJa2TacticalEntity(filler) && AddJa2StrategicSquadActor(squad, GetJa2TacticalEntityId(filler)) >= 0, "a squad is taken");
	}
	leave.whole = false;
	CHECK(PlanDedicatedCoopSectorLeave(leave, plan) == Code::NoFreeSquad, "nobody goes alone without a squad to go in");
	leave.whole = true;
	CHECK(PlanDedicatedCoopSectorLeave(leave, plan) == Code::Planned, "the squad needs no other one");
	mate.vitals().health() = 8;
	CHECK(PlanDedicatedCoopSectorLeave(leave, plan) == Code::NoFreeSquad, "unless somebody of it stays behind");
	mate.vitals().health() = 100;
	for (INT8 squad = 0; squad < NUMBER_OF_SQUADS; ++squad)
	{
		auto& filler = *repository.resolve(10u + squad);
		if (!filler.roster().active()) continue;
		CHECK(RemoveJa2StrategicSquadActor(GetJa2TacticalEntityId(filler)) && ReleaseJa2TacticalEntity(filler), "and is free again");
		filler.roster().active() = FALSE;
	}
	leave.battle = leave.load = true;
	SectorInfo[SECTOR(10, 1)].ubNumTroops = 3; gTacticalStatus.fEnemyInSector = TRUE;
	RestoreJa2TacticalTurnState(ACTIVE | TURNBASED | INCOMBAT, OUR_TEAM, 0);
	CHECK(PlanDedicatedCoopSectorLeave(leave, plan) == Code::Planned && plan.retreat && plan.keepWorld && plan.edgeTravel,
		"out of a battle others fight on in nobody loads the next sector");
	SectorInfo[SECTOR(10, 1)].ubNumTroops = 0; gTacticalStatus.fEnemyInSector = FALSE;
	RestoreJa2TacticalTurnState(0, OUR_TEAM, 0);

	const StrategicGroupId squad = GetJa2StrategicGroupId(walker.deployment().groupId());
	CHECK(!TakeDedicatedCoopSectorLeave(plan), "nobody has answered the menu yet");
	answer = LeaveDedicatedCoopSector(view, order(true));
	CHECK(answer.outcome == CoopBookOutcome::Applied && answer.detail == 1, "the merc may go alone, and the sector stays loaded");
	CHECK(refusal(LeaveDedicatedCoopSector(view, order(true))) == Refusal::Leaving, "an accepted OK is done first");
	CHECK(TakeDedicatedCoopSectorLeave(plan) && plan.alone && plan.keepWorld && !TakeDedicatedCoopSectorLeave(plan), "the frame loop takes it once");
	CHECK(walker.roster().inSector() && walker.deployment().groupId() == mate.deployment().groupId(), "so far nobody has moved");
	CHECK(ApplyDedicatedCoopSectorLeave(plan) == Code::Planned, "the merc goes");
	const GROUP* const gone = GetGroup(walker.deployment().groupId());
	CHECK(!walker.roster().inSector() && walker.deployment().isBetweenSectors() && gone && gone->fBetweenSectors && gone->ubNextX == 11 &&
		gone->ubNextY == 1 && gone->ubGroupSize == 1 && !(gone->uiFlags & GROUPFLAG_JUST_RETREATED_FROM_BATTLE),
		"on the road to the next sector, and not as somebody who fled");
	CHECK(mate.roster().inSector() && other.roster().inSector() && GetJa2StrategicGroupId(mate.deployment().groupId()) == squad &&
		mate.deployment().groupId() != walker.deployment().groupId() && IsJa2TacticalWorldLoaded(), "the others play on in the same sector");
	CHECK(walker.assignment().desiredSquad() == FIRST_SQUAD && walker.assignment().mergeTraversalAllowance() == 2 &&
		mate.assignment().current() == FIRST_SQUAD && gMercProfiles[21].records.usBattlesRetreated == 0, "whoever left remembers the squad");
	CHECK(ApplyDedicatedCoopSectorLeave(plan) != Code::Planned, "nobody leaves twice");

	// Down the stairs at once, while the one who is left plays on up here.
	EXITGRID basement; basement.ubGotoSectorX = 10; basement.ubGotoSectorY = 1; basement.ubGotoSectorZ = 1; basement.usGridNo = 12722;
	AddExitGridToWorld(inside, &basement);
	other.position().gridNo() = alsoAtEdge; mate.position().gridNo() = atEdge;
	leave.merc = view.mercs[1]; leave.way = -1; leave.whole = true; leave.battle = leave.load = false;
	CHECK(PlanDedicatedCoopSectorLeave(leave, plan) == Code::NotOnExitGrid, "the merc has to stand on the stairs");
	mate.position().gridNo() = inside;
	leave.load = true;
	CHECK(PlanDedicatedCoopSectorLeave(leave, plan) == Code::Planned && !plan.keepWorld && !plan.edgeTravel, "with the basement loaded everybody sees it");
	leave.load = false;
	CHECK(PlanDedicatedCoopSectorLeave(leave, plan) == Code::Planned && plan.keepWorld && !plan.edgeTravel && !plan.alone &&
		plan.memberCount == 1 && plan.sourceGrid == inside && plan.destinationGrid == 12722 && plan.x == 10 && plan.y == 1 && plan.z == 1,
		"the last of a squad leaves with all of it");
	CHECK(ApplyDedicatedCoopSectorLeave(plan) == Code::Planned, "the merc goes down");
	const GROUP* const down = GetGroup(mate.deployment().groupId());
	CHECK(!mate.roster().inSector() && !mate.deployment().isBetweenSectors() && mate.deployment().sectorX() == 10 &&
		mate.deployment().sectorY() == 1 && mate.deployment().sectorZ() == 1 && down && !down->fBetweenSectors && down->ubSectorZ == 1,
		"and is there without any time passing");
	CHECK(mate.deployment().strategicInsertionCode() == INSERTION_CODE_GRIDNO && mate.deployment().strategicInsertionData() == 12722 &&
		mate.deployment().useExitGridForReentryDirection(), "at the foot of the stairs, for whoever loads the basement later");
	CHECK(other.roster().inSector() && IsJa2TacticalWorldLoaded() && !gfTacticalTraversal, "the sector upstairs stays as it is");
	NotifyJa2TacticalWorldUnloaded();
}
}

int main(int argc, char**)
{
	using Code = DedicatedCoopExitGridCode;
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	CHECK(InstallGameSimulationRandom(20261125) == GameSimulationRandomInstallError::None, "native RNG installed");
	auto& game = GetGameContext();
	CHECK(game.beginInitialization() && game.advancePackagesTo(PackageBootstrapPhase::StartRuntime) && game.markRunning(),
		"native fixture starts");
	if (failures) return 1;
	auto& repository = GetJa2SoldierRepository(); repository.initializeSlots(); ResetJa2TacticalActorRosters();
	gbPlayerNum = OUR_TEAM;
	gTacticalStatus.Team[OUR_TEAM].bFirstID = SoldierID{0}; gTacticalStatus.Team[OUR_TEAM].bLastID = SoldierID{1};
	RestoreJa2TacticalTurnState(0, OUR_TEAM, 0);
	CHECK(AllocateWorldTileMap(static_cast<std::uint32_t>(WORLD_MAX)), "logical map exists");
	NotifyJa2TacticalWorldLoaded(1);
	SetJa2TacticalWorldSector(10, 1, 0);
	[[maybe_unused]] auto screen = OverrideCurrentScreen(GAME_SCREEN);
	GROUP group{}; PLAYERGROUP members[2]{};
	group.ubGroupID = 20; group.usGroupTeam = OUR_TEAM; group.ubGroupSize = 2;
	group.ubSectorX = 10; group.ubSectorY = 1; group.ubSectorZ = 0; group.ubTransportationMask = FOOT;
	CHECK(gpGroupList == nullptr, "movement fixture is isolated");
	gpGroupList = &group; CHECK(AdoptJa2StrategicGroup(group), "native group adopted");
	const auto identity = GetJa2StrategicGroupId(20);
	constexpr INT32 stairs = 12010, otherGrid = 12011, landing = 12722;
	for (unsigned i = 0; i < 2; ++i)
	{
		auto& actor = *repository.resolve(i);
		actor.identity().id() = SoldierID{static_cast<UINT16>(i)}; actor.identity().incarnation() = 201 + i;
		actor.identity().profile() = NO_PROFILE; actor.roster().active() = TRUE; actor.roster().inSector() = TRUE;
		actor.roster().team() = OUR_TEAM; actor.deployment().groupId() = 20; actor.deployment().setSector(10, 1, 0);
		actor.assignment().current() = 0;
		actor.vitals().health() = actor.vitals().maximumHealth() = 100;
		actor.position().gridNo() = i == 0 ? stairs : stairs + 200;
		actor.deployment().strategicInsertionCode() = INSERTION_CODE_NORTH;
		CHECK(AdoptJa2TacticalEntity(actor), "native actor adopted"); members[i].actor = GetJa2TacticalEntityId(actor);
	}
	members[0].next = &members[1]; group.pPlayerList = &members[0];
	auto& first = *repository.resolve(0); auto& second = *repository.resolve(1);

	DedicatedCoopExitGridPlan plan, untouched;
	CHECK(PlanDedicatedCoopExitGridTraversal(identity, plan) == Code::NotOnExitGrid && SameDedicatedCoopExitGridPlan(plan, untouched),
		"no exit grid under any member is refused without output");
	EXITGRID basement; basement.ubGotoSectorX = 10; basement.ubGotoSectorY = 1; basement.ubGotoSectorZ = 1; basement.usGridNo = landing;
	AddExitGridToWorld(stairs, &basement);
	CHECK(PlanDedicatedCoopExitGridTraversal(identity, plan) == Code::Planned && plan.group == identity &&
		plan.sourceGrid == stairs && plan.destinationGrid == landing && plan.x == 10 && plan.y == 1 && plan.z == 1 &&
		plan.originX == 10 && plan.originY == 1 && plan.originZ == 0 && plan.memberCount == 2 &&
		plan.members[0] == members[0].actor && plan.members[1] == members[1].actor,
		"one member on a native exit grid plans the whole group into the exit grid's destination");
	// The queen's bunker, Tixa's dungeon: stairs into enemies, as in stock.
	UNDERGROUND_SECTORINFO below{};
	below.ubSectorX = 10; below.ubSectorY = 1; below.ubSectorZ = 1; below.ubNumTroops = 3;
	gpUndergroundSectorInfoHead = &below;
	DedicatedCoopExitGridPlan intoEnemies;
	CHECK(NumHostilesInSector(10, 1, 1) == 3 && PlanDedicatedCoopExitGridTraversal(identity, intoEnemies) == Code::Planned &&
		SameDedicatedCoopExitGridPlan(intoEnemies, plan), "enemies below the stairs do not stop the squad");
	gpUndergroundSectorInfoHead = nullptr;
	EXITGRID tunnel = basement; tunnel.ubGotoSectorZ = 2;
	AddExitGridToWorld(second.position().gridNo(), &tunnel);
	DedicatedCoopExitGridPlan ambiguous;
	CHECK(PlanDedicatedCoopExitGridTraversal(identity, ambiguous) == Code::AmbiguousExitGrid,
		"members on exit grids to different destinations are refused");
	second.position().gridNo() = otherGrid;
	CHECK(PlanDedicatedCoopExitGridTraversal(identity, ambiguous) == Code::Planned, "a single destination plans again");
	second.vitals().health() = 1;
	CHECK(PlanDedicatedCoopExitGridTraversal(identity, ambiguous) == Code::MemberNotReady,
		"an unconscious member must be handled before the whole group leaves");
	second.vitals().health() = 100;
	EXITGRID same = basement; same.ubGotoSectorZ = 0;
	AddExitGridToWorld(stairs, &same);
	CHECK(PlanDedicatedCoopExitGridTraversal(identity, ambiguous) == Code::InvalidDestination, "an exit grid back to this sector is refused");
	AddExitGridToWorld(stairs, &basement);
	gfTacticalTraversal = TRUE;
	CHECK(PlanDedicatedCoopExitGridTraversal(identity, ambiguous) == Code::WorldUnavailable, "native traversal in progress is refused");
	gfTacticalTraversal = FALSE;
	group.fVehicle = TRUE;
	CHECK(PlanDedicatedCoopExitGridTraversal(identity, ambiguous) == Code::UnsupportedGroup, "vehicle groups are refused");
	group.fVehicle = FALSE;

	// A scripted traversal (the Omerta hideout cutscene) needs no exit-grid
	// tile: the same whole-group readiness, an explicit destination and the
	// stock per-member insertion grids.
	const std::int32_t entries[] = {13362, 13363};
	DedicatedCoopExitGridPlan scripted, scriptedUntouched;
	second.position().gridNo() = otherGrid;
	CHECK(PlanDedicatedCoopScriptedTraversal(identity, 10, 1, 0, entries, 2, scripted) == Code::InvalidDestination &&
		SameDedicatedCoopExitGridPlan(scripted, scriptedUntouched), "a scripted traversal to this sector is refused without output");
	CHECK(PlanDedicatedCoopScriptedTraversal(identity, 10, 1, 1, nullptr, 0, scripted) == Code::InvalidDestination,
		"a scripted traversal needs insertion grids");
	const std::int32_t outside[] = {-5};
	CHECK(PlanDedicatedCoopScriptedTraversal(identity, 10, 1, 1, outside, 1, scripted) == Code::InvalidDestination,
		"out-of-map insertion grids are refused");
	second.vitals().health() = 1;
	DedicatedCoopExitGridPlan without;
	CHECK(PlanDedicatedCoopScriptedTraversal(identity, 10, 1, 1, entries, 2, without) == Code::Planned && without.scripted &&
		without.memberCount == 1 && without.members[0] == members[0].actor && without.downCount == 1 && without.down[0] == members[1].actor,
		"a scene goes on without the unconscious, as stock's does");
	first.vitals().health() = 1;
	CHECK(PlanDedicatedCoopScriptedTraversal(identity, 10, 1, 1, entries, 2, scripted) == Code::GroupUnavailable,
		"but somebody has to be able to walk");
	first.vitals().health() = second.vitals().health() = 100;
	CHECK(PlanDedicatedCoopScriptedTraversal(identity, 10, 1, 1, entries, 2, scripted) == Code::Planned &&
		scripted.scripted && scripted.x == 10 && scripted.y == 1 && scripted.z == 1 && scripted.memberCount == 2 &&
		scripted.insertionGrids[0] == 13362 && scripted.insertionGrids[1] == 13363 && scripted.sourceGrid == -1,
		"a group plans down with one stock insertion grid per member and no exit-grid tile");
	DedicatedCoopExitGridPlan single;
	CHECK(PlanDedicatedCoopScriptedTraversal(identity, 10, 1, 1, entries, 1, single) == Code::Planned &&
		single.insertionGrids[1] == 13362, "members past the grid list reuse its last grid");
	DedicatedCoopExitGridPlan replanned;
	CHECK(ReplanDedicatedCoopTraversal(scripted, replanned) == Code::Planned && SameDedicatedCoopExitGridPlan(replanned, scripted),
		"a scripted plan re-plans to the same scripted plan");
	CHECK(ReplanDedicatedCoopTraversal(plan, replanned) == Code::Planned && !replanned.scripted &&
		SameDedicatedCoopExitGridPlan(replanned, plan), "an exit-grid plan re-plans through the exit-grid rules");
	CHECK(!SameDedicatedCoopExitGridPlan(scripted, plan), "scripted and exit-grid plans never compare equal");

	// 1.3: stock's map-edge exit across one edge of the loaded (10,1,0). The
	// band is stock's screen-space band near that edge (SoldierOKForSectorExit),
	// the crossing stock's GetSectorMvtTimeForGroup over SectorInfo.
	InitRenderParams(0);
	auto& omerta = SectorInfo[SECTOR(10, 1)];
	omerta.ubTraversability[EAST_STRATEGIC_MOVE] = TOWN;
	omerta.ubTraversability[SOUTH_STRATEGIC_MOVE] = PLAINS;
	omerta.ubTraversability[WEST_STRATEGIC_MOVE] = GROUNDBARRIER;
	const auto band = [](INT8 move) {
		std::vector<INT32> grids;
		for (INT32 grid = 0; grid < WORLD_MAX && grids.size() < 2; ++grid)
			if (GridNoOnVisibleWorldTile(grid) && GridNoNearSectorExitEdge(grid, move)) grids.push_back(grid);
		return grids;
	};
	const auto east = band(EAST_STRATEGIC_MOVE), south = band(SOUTH_STRATEGIC_MOVE), west = band(WEST_STRATEGIC_MOVE);
	CHECK(east.size() == 2 && south.size() == 2 && west.size() == 2 &&
		!GridNoNearSectorExitEdge(stairs, EAST_STRATEGIC_MOVE) && !GridNoNearSectorExitEdge(otherGrid, EAST_STRATEGIC_MOVE),
		"stock's bands hold visible tiles; the stairs are near no edge");
	DedicatedCoopExitGridPlan edge, edgeUntouched;
	CHECK(PlanDedicatedCoopEdgeTraversal(identity, 11, 1, edge) == Code::NotAtEdge && SameDedicatedCoopExitGridPlan(edge, edgeUntouched),
		"a squad away from the edge cannot leave across it, without output");
	first.position().gridNo() = east[0];
	CHECK(PlanDedicatedCoopEdgeTraversal(identity, 11, 1, edge) == Code::NotAtEdge,
		"stock's all-squad move needs every member at that edge");
	second.position().gridNo() = east[1];
	CHECK(PlanDedicatedCoopEdgeTraversal(identity, 11, 1, edge) == Code::Planned && edge.group == identity &&
		edge.edge == EAST && edge.edgeMinutes == 5 && !edge.edgeTravel && edge.x == 11 && edge.y == 1 && edge.z == 0 &&
		edge.originX == 10 && edge.originY == 1 && edge.originZ == 0 && edge.memberCount == 2 && !edge.scripted &&
		edge.sourceGrid == -1 && edge.members[0] == members[0].actor && edge.members[1] == members[1].actor,
		"the whole squad at the east edge of a town enters the next town sector at once (stock's five minutes)");
	DedicatedCoopExitGridPlan refused;
	CHECK(PlanDedicatedCoopEdgeTraversal(identity, 12, 1, refused) == Code::InvalidDestination &&
		PlanDedicatedCoopEdgeTraversal(identity, 11, 2, refused) == Code::InvalidDestination &&
		PlanDedicatedCoopEdgeTraversal(identity, 10, 1, refused) == Code::InvalidDestination &&
		PlanDedicatedCoopEdgeTraversal(identity, 10, 0, refused) == Code::InvalidDestination,
		"only the sector across one edge, on the map, is a destination");
	second.position().level() = 1;
	CHECK(PlanDedicatedCoopEdgeTraversal(identity, 11, 1, refused) == Code::NotAtEdge,
		"a member on a roof cannot leave (stock's SoldierOKForSectorExit)");
	second.position().level() = 0;
	SectorInfo[SECTOR(11, 1)].ubNumTroops = 1;
	CHECK(PlanDedicatedCoopEdgeTraversal(identity, 11, 1, refused) == Code::Planned && refused.edgeTravel &&
		refused.edgeMinutes == 5, "a hostile neighbour is reached by travel and its arrival, not entered at once");
	SectorInfo[SECTOR(11, 1)].ubNumTroops = 0;
	first.position().gridNo() = west[0]; second.position().gridNo() = west[1];
	CHECK(PlanDedicatedCoopEdgeTraversal(identity, 9, 1, refused) == Code::ImpassableEdge,
		"a barrier cannot be crossed on foot (stock's gfInvalidTraversal)");
	first.position().gridNo() = south[0]; second.position().gridNo() = south[1];
	DedicatedCoopExitGridPlan travel;
	CHECK(PlanDedicatedCoopEdgeTraversal(identity, 10, 2, travel) == Code::Planned && travel.edge == SOUTH &&
		travel.edgeTravel && travel.edgeMinutes > 5, "a longer crossing travels there on the map");
	DedicatedCoopExitGridPlan again;
	CHECK(ReplanDedicatedCoopTraversal(travel, again) == Code::Planned && SameDedicatedCoopExitGridPlan(again, travel),
		"an edge plan re-plans through the edge rules");
	first.position().gridNo() = stairs;
	CHECK(ReplanDedicatedCoopTraversal(travel, again) == Code::NotAtEdge, "a member who walked away abandons the crossing");
	CHECK(!SameDedicatedCoopExitGridPlan(edge, plan) && !SameDedicatedCoopExitGridPlan(edge, travel),
		"edge, travel and exit-grid plans never compare equal");
	group.ubSectorZ = 1;
	CHECK(PlanDedicatedCoopEdgeTraversal(identity, 11, 1, refused) == Code::GroupUnavailable,
		"a group outside the loaded sector cannot cross its edges");
	// In a mine or a cellar the next sector lies right beside this one, wherever
	// the map has an entry point on that side (stock's UndergroundTacticalTraversalTime).
	SetJa2TacticalWorldSector(10, 1, 1);
	first.position().gridNo() = east[0]; second.position().gridNo() = east[1];
	gMapInformation.sNorthGridNo = gMapInformation.sEastGridNo = gMapInformation.sSouthGridNo = gMapInformation.sWestGridNo = -1;
	CHECK(PlanDedicatedCoopEdgeTraversal(identity, 11, 1, refused) == Code::ImpassableEdge, "a tunnel without an opening on that side ends there");
	gMapInformation.sEastGridNo = east[0];
	DedicatedCoopExitGridPlan tunnelEdge;
	CHECK(PlanDedicatedCoopEdgeTraversal(identity, 11, 1, tunnelEdge) == Code::Planned && tunnelEdge.edge == EAST && tunnelEdge.z == 1 &&
		tunnelEdge.originZ == 1 && !tunnelEdge.edgeTravel && tunnelEdge.edgeMinutes == 0 && tunnelEdge.memberCount == 2,
		"with one the squad walks on under the ground");
	below.ubSectorX = 11; gpUndergroundSectorInfoHead = &below;
	CHECK(NumHostilesInSector(11, 1, 1) == 3 && PlanDedicatedCoopEdgeTraversal(identity, 11, 1, refused) == Code::Planned &&
		SameDedicatedCoopExitGridPlan(refused, tunnelEdge), "into enemies too: nobody travels down there");
	below.ubSectorX = 10; gpUndergroundSectorInfoHead = nullptr;
	second.position().gridNo() = otherGrid;
	CHECK(PlanDedicatedCoopEdgeTraversal(identity, 11, 1, refused) == Code::NotAtEdge, "but everybody has to stand at that side");
	first.position().gridNo() = west[0]; second.position().gridNo() = west[1];
	CHECK(PlanDedicatedCoopEdgeTraversal(identity, 9, 1, refused) == Code::ImpassableEdge, "no opening to the west");
	gMapInformation.sWestGridNo = west[0];
	CHECK(PlanDedicatedCoopEdgeTraversal(identity, 9, 1, refused) == Code::Planned, "the barrier on the surface does not reach down here");
	gTacticalStatus.fEnemyInSector = TRUE;
	CHECK(PlanDedicatedCoopBattleRetreat(identity, 9, 1, refused) == Code::UnsupportedGroup, "a battle down there is left by the stairs only");
	gTacticalStatus.fEnemyInSector = FALSE;
	gMapInformation.sEastGridNo = gMapInformation.sWestGridNo = -1;
	SetJa2TacticalWorldSector(10, 1, 0);
	first.position().gridNo() = stairs;
	group.ubSectorZ = 0;
	second.position().gridNo() = otherGrid;

	// Relocation is worldless only: a live world would be torn down by the
	// native SetGroupSectorValue unload check outside the co-op drain path.
	StrategicGroupId moved{};
	CHECK(ApplyDedicatedCoopExitGridRelocation(plan, moved) == Code::WorldUnavailable && !moved.valid() &&
		group.ubSectorZ == 0 && first.deployment().strategicInsertionCode() == INSERTION_CODE_NORTH,
		"relocation refuses a loaded world without mutation");
	NotifyJa2TacticalWorldUnloaded();
	for (auto* actor : {&first, &second}) actor->roster().inSector() = FALSE;
	auto changed = plan; changed.memberCount = 1;
	CHECK(ApplyDedicatedCoopExitGridRelocation(changed, moved) == Code::Changed && group.ubSectorZ == 0,
		"a group whose membership changed since planning is not relocated");
	auto elsewhere = plan; elsewhere.originX = 9;
	CHECK(ApplyDedicatedCoopExitGridRelocation(elsewhere, moved) == Code::Changed && group.ubSectorZ == 0,
		"a group that already left its origin is not relocated");
	gpUndergroundSectorInfoHead = &below;
	CHECK(ApplyDedicatedCoopExitGridRelocation(scripted, moved) == Code::HostileDestination && group.ubSectorZ == 0,
		"a script does not take the squad to enemies");
	CHECK(ApplyDedicatedCoopExitGridRelocation(plan, moved) == Code::Planned && moved == identity &&
		group.ubSectorX == 10 && group.ubSectorY == 1 && group.ubSectorZ == 1 && !group.fBetweenSectors,
		"the planned group moves to the exit grid's destination sector, enemies and all");
	gpUndergroundSectorInfoHead = nullptr;
	for (auto* actor : {&first, &second})
		CHECK(actor->deployment().sectorZ() == 1 && actor->deployment().strategicInsertionCode() == INSERTION_CODE_GRIDNO &&
			actor->deployment().strategicInsertionData() == landing && actor->deployment().useExitGridForReentryDirection(),
			"every member gets the stock exit-grid insertion at the destination grid");
	CHECK(ApplyDedicatedCoopExitGridRelocation(plan, moved) == Code::Changed && group.ubSectorZ == 1,
		"the same plan cannot be applied twice");
	// The scripted relocation, from where the group now is, one level down.
	auto deeper = scripted; deeper.originZ = 1; deeper.z = 2;
	CHECK(ApplyDedicatedCoopExitGridRelocation(deeper, moved) == Code::Planned && group.ubSectorZ == 2,
		"a scripted plan relocates the whole group");
	CHECK(first.deployment().strategicInsertionData() == 13362 && second.deployment().strategicInsertionData() == 13363 &&
		first.deployment().strategicInsertionCode() == INSERTION_CODE_GRIDNO &&
		!first.deployment().useExitGridForReentryDirection() && !second.deployment().useExitGridForReentryDirection(),
		"each member gets its own stock insertion grid and no exit-grid facing");
	// The map-edge relocation, from where the group now is: stock's own setter
	// gives an east crossing the west edge's insertion code.
	first.deployment().useExitGridForReentryDirection() = TRUE;
	auto across = edge; across.originZ = 2;
	CHECK(ApplyDedicatedCoopExitGridRelocation(across, moved) == Code::Planned && group.ubSectorX == 11 &&
		group.ubSectorY == 1 && group.ubSectorZ == 0, "a map-edge plan relocates the whole group across the edge");
	for (auto* actor : {&first, &second})
		CHECK(actor->deployment().sectorX() == 11 && actor->deployment().strategicInsertionCode() == INSERTION_CODE_WEST &&
			!actor->deployment().useExitGridForReentryDirection(),
			"every member enters from the opposite edge (SetInsertionDataFromAdjacentMoveDirection)");
	SectorInfo[SECTOR(12, 1)].ubNumTroops = 1;
	auto hostile = edge; hostile.originX = 11; hostile.x = 12;
	CHECK(ApplyDedicatedCoopExitGridRelocation(hostile, moved) == Code::HostileDestination && group.ubSectorX == 11,
		"a destination that turned hostile is not entered");
	SectorInfo[SECTOR(12, 1)].ubNumTroops = 0;
	// Under the ground it is, as down a flight of stairs.
	below.ubSectorX = 12; gpUndergroundSectorInfoHead = &below;
	auto onward = tunnelEdge; onward.originX = 11; onward.originZ = 0; onward.x = 12;
	CHECK(NumHostilesInSector(12, 1, 1) == 3 && ApplyDedicatedCoopExitGridRelocation(onward, moved) == Code::Planned &&
		group.ubSectorX == 12 && group.ubSectorZ == 1 && first.deployment().sectorZ() == 1 &&
		first.deployment().strategicInsertionCode() == INSERTION_CODE_WEST, "the squad walks on into whatever waits");
	gpUndergroundSectorInfoHead = nullptr;

	// Runtime exit grids: the capture reads the live table, by ascending grid,
	// skipping RemoveExitGridFromWorld's NOWHERE holes. About 48 KB: static.
	static CoopSession::CoopExitGrids captured;
	captured.count = 7;
	CHECK(CaptureDedicatedCoopExitGrids(captured) == nullptr && !captured.loaded && !captured.worldGeneration &&
		!captured.count, "no world loaded: the capture names no world");
	NotifyJa2TacticalWorldLoaded(2);
	SetJa2TacticalWorldSector(10, 1, 0);
	TrashExitGridTable();
	AddExitGridToWorld(stairs, &basement);
	AddExitGridToWorld(stairs + 200, &tunnel);
	CHECK(CaptureDedicatedCoopExitGrids(captured) == nullptr && captured.loaded && !captured.unavailable &&
		captured.worldGeneration != 0 && captured.worldGeneration == CaptureJa2TacticalWorld().worldGeneration &&
		captured.sectorX == 10 && captured.sectorY == 1 && captured.sectorZ == 0 &&
		captured.columns == guiWorldCols && captured.rows == guiWorldRows && captured.count == 2 &&
		captured.entries[0].grid == stairs && captured.entries[0].destinationGrid == landing &&
		captured.entries[0].sectorX == 10 && captured.entries[0].sectorY == 1 && captured.entries[0].sectorZ == 1 &&
		captured.entries[1].grid == stairs + 200 && captured.entries[1].sectorZ == 2,
		"the capture lists the live exits with their destinations");
	RemoveExitGridFromWorld(stairs);
	CHECK(CaptureDedicatedCoopExitGrids(captured) == nullptr && captured.count == 1 &&
		captured.entries[0].grid == stairs + 200 && captured.entries[1].grid == 0,
		"a removed exit leaves a hole the capture skips");
	AddExitGridToWorld(stairs + 400, &basement);
	CHECK(ExitGridTable[0].iMapIndex == stairs + 400 && CaptureDedicatedCoopExitGrids(captured) == nullptr &&
		captured.count == 2 && captured.entries[0].grid == stairs + 200 && captured.entries[1].grid == stairs + 400,
		"an exit added in play fills the hole out of grid order; the capture still lists by grid");
	const INT32 kept = ExitGridTable[0].iMapIndex;
	ExitGridTable[0].iMapIndex = guiWorldCols * guiWorldRows;
	CHECK(CaptureDedicatedCoopExitGrids(captured) != nullptr && captured.loaded && captured.unavailable &&
		captured.count == 0 && captured.entries[0].grid == 0 && CoopSession::ValidCoopExitGrids([&]() -> const auto& {
			captured.sessionEpoch = captured.revision = 1; return captured; }()),
		"an exit outside the world marks the table unavailable, still a valid record");
	ExitGridTable[0].iMapIndex = kept;

	// The rooms the team has looked into: stock's own flag, cleared by the
	// call that takes the roof off.
	CoopSession::CoopRevealedRooms seen;
	UINT16* const savedRooms = gusWorldRoomInfo;
	std::vector<UINT16> roomOfTile(static_cast<std::size_t>(WORLD_MAX), 0);
	gusWorldRoomInfo = roomOfTile.data();
	std::fill(gubWorldRoomHidden, gubWorldRoomHidden + MAX_ROOMS, static_cast<UINT8>(TRUE));
	gusWorldRoomInfo[stairs] = 12; gusWorldRoomInfo[stairs + 1] = 12; gusWorldRoomInfo[stairs + 5] = 7;
	gusWorldRoomInfo[stairs + 9] = 30;
	CHECK(CaptureDedicatedCoopRevealedRooms(seen) == nullptr && seen.loaded && !seen.unavailable && !seen.count &&
		seen.worldGeneration == CaptureJa2TacticalWorld().worldGeneration && seen.sectorX == 10 && seen.sectorY == 1,
		"a world nobody looked into yet names itself and no room");
	gubWorldRoomHidden[0] = FALSE; // stock clears it for every seen tile outside a room
	RemoveRoomRoof(stairs, 12, nullptr);
	RemoveRoomRoof(stairs + 5, 7, nullptr);
	CHECK(CaptureDedicatedCoopRevealedRooms(seen) == nullptr && seen.count == 2 && seen.rooms[0] == 7 &&
		seen.rooms[1] == 12 && seen.rooms[2] == 0, "both seen rooms by number, not the unseen one and not \"no room\"");
	gubWorldRoomHidden[MAX_ROOMS - 1] = FALSE;
	CHECK(CaptureDedicatedCoopRevealedRooms(seen) == nullptr && seen.count == 3 && seen.rooms[2] == MAX_ROOMS - 1,
		"the last room number is read too");
	std::fill(gubWorldRoomHidden, gubWorldRoomHidden + 1100, static_cast<UINT8>(FALSE));
	CHECK(CaptureDedicatedCoopRevealedRooms(seen) != nullptr && seen.loaded && seen.unavailable && !seen.count &&
		!seen.rooms[0], "more rooms than the record carries: marked unavailable");
	std::fill(gubWorldRoomHidden, gubWorldRoomHidden + MAX_ROOMS, static_cast<UINT8>(TRUE));
	LampsThatBurn();
	MinesUnderAFlag(stairs);
	NotifyJa2TacticalWorldUnloaded();
	CHECK(CaptureDedicatedCoopRevealedRooms(seen) == nullptr && !seen.loaded && !seen.worldGeneration,
		"no world loaded: no rooms");
	const auto dark = std::make_unique<CoopSession::CoopLamps>();
	CHECK(CaptureDedicatedCoopLamps(*dark) == nullptr && !dark->loaded && !dark->worldGeneration, "and no lamps");
	const auto bare = std::make_unique<CoopSession::CoopMineFlags>();
	CoopSession::CoopBookPublisher shut;
	WriteDedicatedCoopMineFlags({}, shut);
	CHECK(!CaptureDedicatedCoopMineFlags(*bare) && !bare->worldGeneration &&
		!shut.revision(CoopSession::CoopBookChapter::MineFlags, 0), "and no flags");
	gusWorldRoomInfo = savedRooms;

	// Each needs the native squads of a fresh process.
	if (argc > 1) LeavingByTheMenu(east[0], east[1], stairs);
	else RetreatOutOfABattle(east[0], east[1], stairs);

	TrashExitGridTable();
	gpGroupList = nullptr; ResetJa2StrategicGroupDirectory();
	ReleaseWorldTileMap();
	std::printf("native co-op exit grid: %s\n", failures ? "FAIL" : "PASS");
	return failures ? 1 : 0;
}
