// Engine-linked exit-grid traversal: read-only planning against a loaded world's
// native exit-grid table, then worldless group relocation with the stock
// exit-grid insertion values. No client command, walk-off animation or dialog.
#include "DedicatedCoopExitGrid.h"
#include "DedicatedCoopExitGrids.h"
#include "DedicatedCoopRevealedRooms.h"
#include "Render Fun.h"
#include "GameContext.h"
#include "Strategic Movement.h"
#include "Queen Command.h"
#include "StrategicGroupHost.h"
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
#include <algorithm>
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

int main()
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
	CHECK(PlanDedicatedCoopScriptedTraversal(identity, 10, 1, 1, entries, 2, scripted) == Code::MemberNotReady,
		"the scripted traversal keeps the whole-group readiness rule");
	second.vitals().health() = 100;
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
	NotifyJa2TacticalWorldUnloaded();
	CHECK(CaptureDedicatedCoopRevealedRooms(seen) == nullptr && !seen.loaded && !seen.worldGeneration,
		"no world loaded: no rooms");
	gusWorldRoomInfo = savedRooms;

	TrashExitGridTable();
	gpGroupList = nullptr; ResetJa2StrategicGroupDirectory();
	ReleaseWorldTileMap();
	std::printf("native co-op exit grid: %s\n", failures ? "FAIL" : "PASS");
	return failures ? 1 : 0;
}
